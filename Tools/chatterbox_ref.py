"""Chatterbox TTS (Resemble AI, MIT; ONNX build onnx-community/chatterbox-ONNX, MIT) - reference for the C++ port.

Step 1 of 4 of moving every NPC voice to Chatterbox (Kokoro stays for terminal announcements). This file is the
pure-numpy reference the Unreal side (NNE, like UI/Kokoro.cpp) must reproduce bit for bit where it can:
  * Tokenizer      - plain-Python BPE from tokenizer.json (no transformers), small enough to port to C++.
  * generate()     - the speech-token loop around four ONNX graphs, with numpy for everything between them.
  * voice files    - the speech_encoder (591 MB) is run ONCE per voice here; the game only reads the .bin.

Models (F:, never in git): F:/ADP-Voice/chatterbox-onnx/single/*.onnx - each graph re-saved with its weights
embedded (one buffer, no .onnx_data), because NNE takes one model buffer:
  embed_tokens.onnx (59 MB fp32), language_model_q4.onnx (338 MB) / language_model_fp16.onnx (993 MB),
  conditional_decoder.onnx (515 MB fp32), speech_encoder.onnx (565 MB fp32; tools only, never shipped).

Generation (from the model card, greedy, no CFG in the ONNX build):
  text -> punc_norm -> ids = [EXAGGERATION 6563, START 255, <bpe>, STOP 0, START_SPEECH 6561, START_SPEECH 6561]
  position_ids = 0 where id >= 6561 else index-1     (so EXAGGERATION and START are 0, the text 1..n)
  embed_tokens(input_ids, position_ids, exaggeration[1] f32) -> inputs_embeds [1,L,1024]
    (exaggeration replaces the [EXAGGERATION] slot: 0.5 calm, 0.7+ expressive, 0.9 angry; higher = faster speech)
  step 0: inputs_embeds = concat(cond_emb (voice), inputs_embeds); past kv = 30 layers x key/value [1,16,0,64]
  language_model(inputs_embeds, attention_mask ones [1,T] i64, past_key_values.{l}.{key|value}) ->
    logits [1,T,8194], present.{l}.{key|value}
  logits[-1] -> repetition penalty 1.2 over all tokens generated so far (incl. START 6561):
    s<0 ? s*1.2 : s/1.2  -> argmax.  Stop on STOP_SPEECH 6562 (or max_new_tokens).
  next step: embed_tokens(input_ids=[[tok]], position_ids=[[i+1]], exaggeration), mask grows by one.
  speech_tokens = concat(prompt_token (voice), generated[1:-1])
  conditional_decoder(speech_tokens i64, speaker_embeddings, speaker_features) -> wav [1,N] f32 at 24 kHz
  (only the new speech; the prompt part is cut inside the decoder). ~25 speech tokens per second of audio.
  The Perth watermark of the python package is NOT applied (python only, optional per the model card).

Voice file format (Content/Voice/Chatterbox/voices/<name>.bin, little-endian), the 4 speech_encoder outputs:
  char[4]  magic "CBV1"
  uint32   tensor count = 4
  per tensor, in this order: cond_emb, prompt_token, ref_x_vector (= speaker_embeddings), prompt_feat
      (= speaker_features):
    uint32 dtype (0 = float32, 1 = int64)
    uint32 rank
    int64  dims[rank]
    data   prod(dims) * 4 or 8 bytes
  <name>.json beside it: {"name","source","licence","credit","speaker","gender","age","accent","region",
                          "tensors":[{"name","dtype","shape"}...], "bytes"}
  Content/Voice/Chatterbox/voices.json: {"voices":[{name, gender M/F, age, age_band young/middle/older/unknown,
    accent, accent_group (West African, British, North American...), region, source, licence}]} - the game picks a
    voice by the person's gender, age, nationality and skin tone. Clips failing clip_qc (clipping, SNR < 25 dB)
    are dropped before encoding.

Usage (venv F:/ADP-Voice/venv):
  python -I Tools/chatterbox_ref.py tokcheck            tokenizer vs the HF tokenizer on 20 sentences
  python -I Tools/chatterbox_ref.py voices              ref clips F:/ADP-Voice/ref-clips/*.wav -> voice .bin/.json
  python -I Tools/chatterbox_ref.py say "text" voice [exaggeration] [q4|fp16] [out.wav]
  python -I Tools/chatterbox_ref.py bench               LM half of the real-time factor, 4 threads, q4/fp16, 0.5/0.9
  python -I Tools/chatterbox_ref.py benchdec            decoder half + wavs F:/ADP-Voice/samples/cb-*.wav + RTF table
"""
import json, os, re, struct, sys, time
import numpy as np

MODEL_DIR = 'F:/ADP-Voice/chatterbox-onnx/single'
TOKENIZER = 'F:/ADP-Voice/chatterbox-onnx/tokenizer.json'
CLIPS = 'F:/ADP-Voice/ref-clips'
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VOICES = os.path.join(REPO, 'Content', 'Voice', 'Chatterbox', 'voices')
SAMPLES = 'F:/ADP-Voice/samples'
SR = 24000
START_SPEECH, STOP_SPEECH, EXAGGERATION_TOKEN, START_TEXT, STOP_TEXT = 6561, 6562, 6563, 255, 0
LAYERS, KV_HEADS, HEAD_DIM = 30, 16, 64
REP_PENALTY = 1.2


# ---------------------------------------------------------------- tokenizer
def punc_norm(text):
    """chatterbox/tts.py punc_norm, unchanged in meaning."""
    if not text:
        return 'You need to add some text for me to talk.'
    if text[0].islower():
        text = text[0].upper() + text[1:]
    text = ' '.join(text.split())
    for a, b in (('...', ', '), ('\u2026', ', '), (':', ','), (' - ', ', '), (';', ', '), ('\u2014', '-'),
                 ('\u2013', '-'), (' ,', ','), ('\u201c', '"'), ('\u201d', '"'), ('\u2018', "'"), ('\u2019', "'")):
        text = text.replace(a, b)
    text = text.rstrip(' ')
    if not text.endswith(('.', '!', '?', '-', ',')):
        text += '.'
    return text


class Tokenizer:
    """tokenizer.json: normalizer Replace(\\s+ -> ' '), NO pre-tokenizer (the whole text is one BPE word, spaces
    are the token ' '), BPE with ranked merges, unk [UNK]=1 per unknown character (no fusing), added tokens
    ([giggle], [sigh]...) matched on the raw text first (longest match), template
    [EXAGGERATION] [START] text [STOP] [START_SPEECH] [START_SPEECH]."""

    def __init__(self, path=TOKENIZER):
        t = json.load(open(path, encoding='utf-8'))
        m = t['model']
        self.vocab = m['vocab']
        self.unk = self.vocab[m['unk_token']]
        self.ranks = {}
        for r, mg in enumerate(m['merges']):
            a, b = mg.split(' ') if isinstance(mg, str) else mg
            self.ranks[(a, b)] = r
        self.added = sorted(((a['content'], a['id']) for a in t['added_tokens']), key=lambda x: -len(x[0]))

    def _bpe(self, s):
        sym = list(s)
        while len(sym) > 1:
            best, bi = None, -1
            for i in range(len(sym) - 1):           # lowest rank, leftmost on ties
                r = self.ranks.get((sym[i], sym[i + 1]))
                if r is not None and (best is None or r < best):
                    best, bi = r, i
            if best is None:
                break
            sym[bi:bi + 2] = [sym[bi] + sym[bi + 1]]
        return [self.vocab.get(x, self.unk) for x in sym]

    def encode_text(self, text):
        ids, i, seg = [], 0, ''
        while i < len(text):
            hit = next(((c, n) for c, n in self.added if text.startswith(c, i)), None)
            if hit:
                if seg:
                    ids += self._bpe(re.sub(r'\s+', ' ', seg))
                    seg = ''
                ids.append(hit[1])
                i += len(hit[0])
            else:
                seg += text[i]
                i += 1
        if seg:
            ids += self._bpe(re.sub(r'\s+', ' ', seg))
        return ids

    def encode(self, text):
        return [EXAGGERATION_TOKEN, START_TEXT] + self.encode_text(text) + [STOP_TEXT, START_SPEECH, START_SPEECH]


TEST_SENTENCES = [
    'Good morning, welcome aboard flight AD 214 to Geneva.',
    'Could you please put your bag in the overhead bin?',
    "I've been waiting here for three hours! This is ridiculous.",
    'Pushback approved, facing south. Brakes released.',
    "Ma'am, your gate has changed to B12 - it's a five-minute walk.",
    'Fuel truck is on its way; ETA two minutes.',
    'Where is the nearest toilet... and the cafe?',
    'Final call for passengers Smith and Müller.',
    '"Thank you," she said, "that was very kind."',
    'The tug driver waved: clear to start engines.',
    'Gear pins removed, 3 of 3, cones collected.',
    '  Multiple   spaces\tand\ttabs\nand newlines.  ',
    '[sigh] I suppose we will miss the connection.',
    'Ha! [laughter] That is the funniest thing I have heard today.',
    'WHY IS NOBODY AT THE DESK?',
    'Ground, Swiss 1234, request taxi via Alpha, Bravo.',
    'Café crème, s\'il vous plaît — et un croissant.',
    'It costs 45.50 CHF (forty-five fifty) / per person.',
    'Okay... okay. I understand. Thanks anyway?',
    'Baggage belt 3: flights from London, Paris & Rome.',
]


def tokcheck():
    from tokenizers import Tokenizer as HF
    hf, mine, bad = HF.from_file(TOKENIZER), Tokenizer(), 0
    for s in TEST_SENTENCES:
        for t in (s, punc_norm(s)):
            a, b = hf.encode(t).ids, mine.encode(t)
            if a != b:
                bad += 1
                print('MISMATCH', repr(t), '\n  hf  ', a, '\n  mine', b)
    print(f'tokenizer: {2 * len(TEST_SENTENCES) - bad}/{2 * len(TEST_SENTENCES)} match the HF tokenizer')
    return bad == 0


# ---------------------------------------------------------------- voices
NAMES = ['cond_emb', 'prompt_token', 'ref_x_vector', 'prompt_feat']


def write_voice(path, tensors):
    with open(path, 'wb') as f:
        f.write(b'CBV1' + struct.pack('<I', len(tensors)))
        for t in tensors:
            t = np.ascontiguousarray(t.astype(np.int64) if t.dtype.kind == 'i' else t.astype(np.float32))
            f.write(struct.pack('<II', 0 if t.dtype == np.float32 else 1, t.ndim))
            f.write(struct.pack('<%dq' % t.ndim, *t.shape))
            f.write(t.tobytes())


def read_voice(path):
    b, out = open(path, 'rb').read(), []
    assert b[:4] == b'CBV1', path
    n, = struct.unpack_from('<I', b, 4)
    o = 8
    for _ in range(n):
        dt, rank = struct.unpack_from('<II', b, o)
        o += 8
        dims = struct.unpack_from('<%dq' % rank, b, o)
        o += 8 * rank
        dtype = np.float32 if dt == 0 else np.int64
        cnt = int(np.prod(dims))
        out.append(np.frombuffer(b, dtype, cnt, o).reshape(dims))
        o += cnt * np.dtype(dtype).itemsize
    return out


SOURCES = {   # clip-name prefix -> (source, licence, credit)
    'vctk': ('CSTR VCTK Corpus 0.92', 'CC BY 4.0',
             'CSTR VCTK Corpus 0.92, Yamagishi, Veaux, MacDonald, University of Edinburgh (CC BY 4.0)'),
    'lj': ('LJ Speech 1.1', 'Public domain', 'The LJ Speech Dataset, Keith Ito and Linda Johnson, 2017'),
    'slr70': ('OpenSLR SLR70 Nigerian English', 'CC BY-SA 4.0',
              'Crowdsourced high-quality Nigerian English speech data set, Google, OpenSLR SLR70 (CC BY-SA 4.0)'),
}
ACCENT_GROUP = {'Nigerian': 'West African', 'SouthAfrican': 'Southern African', 'Indian': 'South Asian',
                'American': 'North American', 'Canadian': 'North American', 'Australian': 'Oceanian',
                'NewZealand': 'Oceanian', 'English': 'British', 'Scottish': 'British', 'Welsh': 'British',
                'NorthernIrish': 'Irish', 'Irish': 'Irish'}


def age_band(age):
    try:
        a = int(age)
    except (TypeError, ValueError):
        return 'unknown'
    return 'young' if a < 30 else 'middle' if a < 55 else 'older'


def clip_qc(a):
    """Machine check of a reference clip: clipping share and a noise-floor SNR from 20 ms frame energies."""
    clip = float(np.mean(np.abs(a) > 0.985))
    fr = a[:len(a) // 480 * 480].reshape(-1, 480)
    db = 10 * np.log10(np.mean(fr ** 2, axis=1) + 1e-10)
    snr = float(np.percentile(db, 95) - np.percentile(db, 10))
    return {'clipping': round(clip, 5), 'snr_db': round(snr, 1), 'ok': clip < 1e-4 and snr > 25}


DROPPED_VOICES = {'vctk_p234', 'vctk_p252', 'vctk_p227', 'vctk_p282', 'vctk_p286'}


def make_voices():
    import librosa
    os.makedirs(VOICES, exist_ok=True)
    enc = session('speech_encoder')
    allv = []
    for fn in sorted(os.listdir(CLIPS)):
        if not fn.endswith('.wav'):
            continue
        name = fn[:-4]
        if name in DROPPED_VOICES:      # owner 11-29: no Scottish / Cumbria / Newcastle accents
            continue
        meta = json.load(open(os.path.join(CLIPS, name + '.json')))['meta']
        a, _ = librosa.load(os.path.join(CLIPS, fn), sr=SR)
        qc = clip_qc(a)
        src = SOURCES[next(k for k in SOURCES if name.startswith(k))]
        v = {'name': name, 'gender': meta['gender'], 'age': meta['age'], 'age_band': age_band(meta['age']),
             'accent': meta['accent'], 'accent_group': ACCENT_GROUP.get(meta['accent'], meta['accent']),
             'region': meta['region'], 'speaker': meta['speaker_id'], 'source': src[0], 'licence': src[1],
             'credit': src[2], 'qc': qc}
        if not qc['ok']:
            print('DROPPED', name, qc)
            continue
        outs = enc.run(None, {'audio_values': a[None].astype(np.float32)})
        write_voice(os.path.join(VOICES, name + '.bin'), outs)
        back = read_voice(os.path.join(VOICES, name + '.bin'))
        assert all(np.array_equal(x, y) for x, y in zip(outs, back))
        v['tensors'] = [{'name': n, 'dtype': 'float32' if t.dtype == np.float32 else 'int64', 'shape': list(t.shape)}
                        for n, t in zip(NAMES, outs)]
        v['bytes'] = os.path.getsize(os.path.join(VOICES, name + '.bin'))
        json.dump(v, open(os.path.join(VOICES, name + '.json'), 'w'), indent=1)
        allv.append(v)
        print(name, v['gender'], v['age_band'], v['accent_group'], qc)
    keep = ('name', 'gender', 'age', 'age_band', 'accent', 'accent_group', 'region', 'source', 'licence')
    json.dump({'voices': [{k: v[k] for k in keep} for v in allv]},
              open(os.path.join(os.path.dirname(VOICES), 'voices.json'), 'w'), indent=1)
    old = os.path.join(VOICES, 'voices.json')
    if os.path.exists(old):
        os.remove(old)


# ---------------------------------------------------------------- generation
_sessions = {}


# the decoder: 'turbo' (12-02: the game's default, Chatterbox.cpp; distilled, few flow steps: 4.3 s against 21.6 s for the
# same 22.9 s of speech on DirectML, same machine-checked word error rate, Tools/chatterbox_compare.py) or 'full'
DECODER = 'turbo'
TURBO = 'F:/ADP-Voice/chatterbox-turbo/single/conditional_decoder_turbo.onnx'


def model_path(name):
    return TURBO if name == 'conditional_decoder_turbo' else os.path.join(MODEL_DIR, name + '.onnx')


def session(name, threads=4):
    import onnxruntime as ort
    key = (name, threads)
    if key not in _sessions:
        so = ort.SessionOptions()
        so.intra_op_num_threads = threads
        so.inter_op_num_threads = 1
        _sessions[key] = ort.InferenceSession(model_path(name), so,
                                              providers=['CPUExecutionProvider'])
    return _sessions[key]


def repetition_penalty(logits, tokens):
    s = logits.copy()
    u = np.unique(tokens)
    v = s[u]
    s[u] = np.where(v < 0, v * REP_PENALTY, v / REP_PENALTY)
    return s


def speech_tokens(text, voice, exaggeration=0.5, lm='q4', threads=4, max_new_tokens=600, tok=None):
    """The language-model half: returns (speech_tokens [1,N] i64 incl. the voice's prompt tokens, stats)."""
    cond_emb, prompt_token = voice[0], voice[1]
    tok = tok or Tokenizer()
    embed, llm = session('embed_tokens', threads), session('language_model_' + lm, threads)
    ftype = {'tensor(float16)': np.float16, 'tensor(float)': np.float32}
    lm_in = {i.name: i for i in llm.get_inputs()}
    emb_t = ftype[lm_in['inputs_embeds'].type]
    kv_t = ftype[lm_in['past_key_values.0.key'].type]
    out_names = [o.name for o in llm.get_outputs()]

    t0 = time.perf_counter()
    ids = np.array([tok.encode(punc_norm(text))], np.int64)
    pos = np.where(ids >= START_SPEECH, 0, np.arange(ids.shape[1])[None] - 1).astype(np.int64)
    ex = np.array([exaggeration], np.float32)
    x = embed.run(None, {'input_ids': ids, 'position_ids': pos, 'exaggeration': ex})[0]
    x = np.concatenate([cond_emb.astype(np.float32), x], axis=1)
    past = {f'past_key_values.{l}.{k}': np.zeros([1, KV_HEADS, 0, HEAD_DIM], kv_t)
            for l in range(LAYERS) for k in ('key', 'value')}
    mask = np.ones((1, x.shape[1]), np.int64)
    gen = [START_SPEECH]
    for i in range(max_new_tokens):
        outs = llm.run(None, {'inputs_embeds': x.astype(emb_t), 'attention_mask': mask, **past})
        logits = outs[0][0, -1].astype(np.float32)
        nxt = int(np.argmax(repetition_penalty(logits, np.array(gen))))
        gen.append(nxt)
        if nxt == STOP_SPEECH:
            break
        for n, v in zip(out_names[1:], outs[1:]):
            past[n.replace('present', 'past_key_values')] = v
        x = embed.run(None, {'input_ids': np.array([[nxt]], np.int64),
                             'position_ids': np.array([[i + 1]], np.int64), 'exaggeration': ex})[0]
        mask = np.concatenate([mask, np.ones((1, 1), np.int64)], axis=1)
    t1 = time.perf_counter()
    body = gen[1:-1] if gen[-1] == STOP_SPEECH else gen[1:]
    speech = np.concatenate([prompt_token.astype(np.int64), np.array([body], np.int64)], axis=1)
    return speech, {'tokens': len(body), 'stopped': gen[-1] == STOP_SPEECH, 'lm_s': t1 - t0,
                    'lm_step_ms': 1000 * (t1 - t0) / len(gen[1:])}


def decode(speech, voice, threads=4):
    """The decoder half: speech tokens -> wav float32 24 kHz (new speech only), seconds taken."""
    t = time.perf_counter()
    turbo = DECODER == 'turbo' and os.path.exists(TURBO)
    if turbo:   # (the turbo decoder wants 3 silence tokens (4299) at the end, its model card; Chatterbox.cpp does the same)
        speech = np.concatenate([speech, np.full((1, 3), 4299, np.int64)], axis=1)
    wav = session('conditional_decoder_turbo' if turbo else 'conditional_decoder', threads).run(None, {
        'speech_tokens': speech.astype(np.int64), 'speaker_embeddings': voice[2].astype(np.float32),
        'speaker_features': voice[3].astype(np.float32)})[0][0]
    return wav, time.perf_counter() - t


def generate(text, voice, exaggeration=0.5, lm='q4', threads=4, max_new_tokens=600, tok=None):
    """Returns (wav float32 24 kHz, stats dict)."""
    speech, st = speech_tokens(text, voice, exaggeration, lm, threads, max_new_tokens, tok)
    wav, st['decoder_s'] = decode(speech, voice, threads)
    st['audio_s'] = len(wav) / SR
    st['rtf'] = (st['lm_s'] + st['decoder_s']) / max(st['audio_s'], 1e-6)
    return wav, st


def load_voice(name):
    return read_voice(os.path.join(VOICES, name + '.bin'))


def say(text, voice, ex=0.5, lm='q4', out=None):
    import soundfile as sf
    wav, st = generate(text, load_voice(voice), ex, lm)
    out = out or os.path.join(SAMPLES, f'cb-{voice}-{lm}-{ex}.wav')
    sf.write(out, wav, SR)
    print(out, {k: round(v, 3) if isinstance(v, float) else v for k, v in st.items()})


BENCH = os.path.join(SAMPLES, 'cb-bench.json')
BENCH_LINES = [('vctk_p232', 'Pushback complete, brakes set. You are clear to start engines, have a good flight.'),
               ('vctk_p294', 'Excuse me, I have been standing here for an hour and nobody has told us anything!')]


def bench():
    """Language-model half (the decoder takes ~3 min just to load on this PC, so it is timed apart: benchdec)."""
    tok, res = Tokenizer(), []
    for lm in ('q4', 'fp16'):
        for ex in (0.5, 0.9):
            for v, t in BENCH_LINES:
                sp, st = speech_tokens(t, load_voice(v), ex, lm, tok=tok)
                res.append({'lm': lm, 'ex': ex, 'voice': v, 'speech': sp[0].tolist(), **st})
                print(lm, ex, v, {k: round(x, 3) if isinstance(x, float) else x for k, x in st.items()}, flush=True)
    json.dump(res, open(BENCH, 'w'))


def benchdec():
    import soundfile as sf
    res = json.load(open(BENCH))      # resumable: the decoder needs ~3 min to load, so a run does a few at a time
    warm = False
    for r in res:
        if 'decoder_s' in r:
            continue
        voice = load_voice(r['voice'])
        if not warm:                          # warm the session up on a short piece, not timed
            decode(np.array([r['speech'][:voice[1].shape[1] + 25]], np.int64), voice)
            warm = True
        wav, r['decoder_s'] = decode(np.array([r['speech']], np.int64), voice)
        r['audio_s'] = len(wav) / SR
        tag = 'calm' if r['ex'] == 0.5 else 'angry'
        sf.write(os.path.join(SAMPLES, f"cb-{r['voice']}-{r['lm']}-{tag}.wav"), wav, SR)
        json.dump(res, open(BENCH, 'w'))
        print(r['lm'], r['ex'], r['voice'], f"decoder {r['decoder_s']:.1f} s for {r['audio_s']:.1f} s", flush=True)
    if any('decoder_s' not in r for r in res):
        return
    for lm in ('q4', 'fp16'):
        for ex in (0.5, 0.9):
            g = [r for r in res if r['lm'] == lm and r['ex'] == ex]
            sec = sum(r['audio_s'] for r in g)
            print(f"RTF {lm} ex={ex}: {(sum(r['lm_s'] + r['decoder_s'] for r in g)) / sec:.2f} s compute per s of"
                  f" speech (LM {sum(r['lm_s'] for r in g) / sec:.2f}, decoder {sum(r['decoder_s'] for r in g) / sec:.2f};"
                  f" {sec:.1f} s audio, LM step {np.mean([r['lm_step_ms'] for r in g]):.0f} ms,"
                  f" all stopped: {all(r['stopped'] for r in g)})")


if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'tokcheck'
    os.makedirs(SAMPLES, exist_ok=True)
    if cmd == 'tokcheck':
        sys.exit(0 if tokcheck() else 1)
    elif cmd == 'voices':
        make_voices()
    elif cmd == 'say':
        a = sys.argv[2:]
        say(a[0], a[1], float(a[2]) if len(a) > 2 else 0.5, a[3] if len(a) > 3 else 'q4', a[4] if len(a) > 4 else None)
    elif cmd == 'bench':
        bench()
    elif cmd == 'benchdec':
        benchdec()
