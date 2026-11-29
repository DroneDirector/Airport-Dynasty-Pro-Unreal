"""Full vs turbo Chatterbox decoder, machine checks (word error rate by Whisper base.en, clipping, speaker likeness =
cosine of the speech_encoder's x-vector of the output against the voice's own), on 6 lines (men, women, Nigerian,
calm 0.5 / angry 0.9). The turbo decoder (ResembleAI/chatterbox-turbo-ONNX, MIT) is fed this model's own speech tokens
+ 3 silence tokens 4299. Wavs for listening in F:/ADP-Voice/samples/compare/.
  python -I Tools/chatterbox_compare.py lm                       (F:/ADP-Voice/venv: speech tokens of the 6 lines)
  F:/ADP-Voice/venv-dml/Scripts/python -I Tools/chatterbox_compare.py dec turbo|full   (DirectML, onnxruntime-directml)
  python -I Tools/chatterbox_compare.py quality                  (F:/ADP-Voice/venv, transformers + Whisper on F:)
2026-11-29 result (p232 man, p294 woman, Nigerian man + woman): WER full 0.038 / turbo 0.038, speaker cosine to the
voice 0.862 / 0.885, turbo-vs-full 0.92-0.96, samples > 0.99: 0.066 % / 0.067 % max (the angry p232 line, both);
decoder 3.5 s vs 0.68 s per line on the GPU (python DirectML).
"""
import sys
def cmp_lm():
    import sys, json
    sys.path.insert(0, 'C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal/Tools')
    import chatterbox_ref as cr
    L = [('vctk_p232', 0.5, 'Pushback complete, brakes set. You are clear to start engines, have a good flight.'),
         ('vctk_p232', 0.9, 'Stop the tug right now, the tow bar is not connected!'),
         ('vctk_p294', 0.5, 'Good morning, the fuel truck is on its way to stand twelve.'),
         ('vctk_p294', 0.9, 'Excuse me, I have been standing here for an hour and nobody has told us anything!'),
         ('slr70_ngm_07508', 0.5, 'The baggage loader is in position, we can open the hold door now.'),
         ('slr70_ngf_05223', 0.9, 'Why is the catering van still blocking the stairs? Move it please!')]
    tok, out = cr.Tokenizer(), []
    for v, ex, t in L:
        sp, st = cr.speech_tokens(t, cr.load_voice(v), ex, 'q4', tok=tok)
        out.append({'voice': v, 'ex': ex, 'text': t, 'speech': sp[0].tolist(), **st}); print(v, ex, st, flush=True)
    json.dump(out, open('F:/ADP-Voice/samples/compare/lines.json', 'w'))

def cmp_dec():
    import sys, json, time, os
    sys.path.insert(0, 'C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal/Tools')
    import numpy as np, soundfile as sf, onnxruntime as ort
    import chatterbox_ref as cr
    which = sys.argv[2]   # turbo | full
    f = {'turbo': 'F:/ADP-Voice/chatterbox-turbo/single/conditional_decoder_turbo.onnx', 'full': 'F:/ADP-Voice/chatterbox-onnx/single/conditional_decoder.onnx'}[which]
    so = ort.SessionOptions(); so.enable_mem_pattern = False; so.execution_mode = ort.ExecutionMode.ORT_SEQUENTIAL
    t = time.perf_counter(); s = ort.InferenceSession(f, so, providers=['DmlExecutionProvider']); load = time.perf_counter() - t
    L = json.load(open('F:/ADP-Voice/samples/compare/lines.json')); res = []
    for k, r in enumerate(L):
        v = cr.load_voice(r['voice'])
        sp = np.array([r['speech'] + ([4299] * 3 if which == 'turbo' else [])], np.int64)
        feed = lambda x: {'speech_tokens': x, 'speaker_embeddings': v[2].astype(np.float32), 'speaker_features': v[3].astype(np.float32)}
        if k == 0: s.run(None, feed(sp[:, :v[1].shape[1] + 25]))
        t = time.perf_counter(); w = s.run(None, feed(sp))[0][0].astype(np.float32); dt = time.perf_counter() - t
        tag = 'calm' if r['ex'] == 0.5 else 'angry'
        sf.write(f"F:/ADP-Voice/samples/compare/{k}-{r['voice']}-{tag}-{which}.wav", w, cr.SR)
        res.append({'k': k, 'dec_s': round(dt, 3), 'audio_s': round(len(w) / cr.SR, 2), 'lm_s': round(r['lm_s'], 2)}); print(which, load, res[-1], flush=True)
    json.dump({'load': load, 'res': res}, open(f'F:/ADP-Voice/samples/compare/time-{which}.json', 'w'))

def cmp_q():
    import sys, json, glob, re, os
    sys.path.insert(0, 'C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal/Tools')
    import numpy as np, soundfile as sf, librosa
    import chatterbox_ref as cr
    from transformers import pipeline
    asr = pipeline('automatic-speech-recognition', model='openai/whisper-base.en', device='cpu')
    enc = cr.session('speech_encoder')
    def words(s): return re.sub(r"[^a-z0-9 ]", ' ', s.lower().replace("'", '').replace('push back', 'pushback').replace("you re", 'you are')).split()
    def wer(r, h):
        r, h = words(r), words(h); d = list(range(len(h) + 1))
        for i in range(1, len(r) + 1):
            p, d[0] = d[0], i
            for j in range(1, len(h) + 1):
                p, d[j] = d[j], min(d[j] + 1, d[j - 1] + 1, p + (r[i - 1] != h[j - 1]))
        return d[len(h)] / len(r)
    cos = lambda a, b: float(np.dot(a.ravel(), b.ravel()) / np.linalg.norm(a) / np.linalg.norm(b))
    L = json.load(open('F:/ADP-Voice/samples/compare/lines.json')); rows = []
    for k, r in enumerate(L):
        v = cr.load_voice(r['voice']); xs = {}
        for which in ('full', 'turbo'):
            p = glob.glob(f'F:/ADP-Voice/samples/compare/{k}-*-{which}.wav')[0]
            w, sr = sf.read(p, dtype='float32')
            h = asr({'raw': librosa.resample(w, orig_sr=sr, target_sr=16000), 'sampling_rate': 16000})['text']
            xs[which] = enc.run(None, {'audio_values': w[None]})[2]
            rows.append({'k': k, 'dec': which, 'voice': r['voice'], 'ex': r['ex'], 'wer': round(wer(r['text'], h), 3), 'peak': round(float(np.abs(w).max()), 3),
                         'clip%': round(100 * float((np.abs(w) > 0.99).mean()), 3), 'rms': round(float(np.sqrt((w ** 2).mean())), 4),
                         'spk_cos_ref': round(cos(xs[which], v[2]), 3), 'hyp': h.strip()[:90]})
            print(rows[-1], flush=True)
        print(k, 'turbo-vs-full spk cos', round(cos(xs['full'], xs['turbo']), 3), flush=True)
    json.dump(rows, open('F:/ADP-Voice/samples/compare/quality.json', 'w'), indent=0)
    for d in ('full', 'turbo'):
        g = [x for x in rows if x['dec'] == d]
        print('SUM', d, 'WER', round(np.mean([x['wer'] for x in g]), 3), 'maxpeak', max(x['peak'] for x in g), 'clip%', max(x['clip%'] for x in g), 'spk', round(np.mean([x['spk_cos_ref'] for x in g]), 3))

if __name__ == '__main__':
    {'lm': cmp_lm, 'dec': cmp_dec, 'quality': cmp_q}[sys.argv[1]]()
