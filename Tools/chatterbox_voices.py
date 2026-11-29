"""Chatterbox voice set: one quality gate for every voice (old and new), near-duplicate removal, voices.json.

Sources (licence-clean for a commercial game, no NC):
  * CSTR VCTK 0.92 (CC BY 4.0) - read from the parquet mirror sanchit-gandhi/vctk; ages 18-38.
  * GLOBE (MushanW/GLOBE, CC0 1.0) - Mozilla Common Voice 14 English (CC0) re-processed to 24 kHz, with Common Voice's
    own accent / age / gender tags; gives the older speakers and the accents of a Swiss airport.
  * the 43 voices of step 1 (VCTK, LJ Speech, OpenSLR SLR70 Nigerian English) are re-gated the same way.
  Owner 11-29: no Scottish or Scottish-like accents (also not Cumbria / Newcastle / Northumbria), no Irish, Northern
  Irish or Welsh accents.

Gate (every voice, scores stored in voices.json "qc"):
  reference clip 6-10 s, SNR > 25 dB, clipping < 0.01 %, no mains hum, no long reverb tail, bandwidth >= 9 kHz;
  then a calm (exaggeration 0.5) and an angry (0.9) line through the ORIGINAL LM (language_model_q4, greedy) and the
  TURBO decoder (+3 silence tokens 4299, like the game). Limits = the worst of the step-2 turbo check
  (F:/ADP-Voice/samples/compare/quality.json): WER (Whisper base.en) <= 0.083 per line, samples > 0.99 <= 0.067 %,
  speaker likeness (cosine of the speech_encoder x-vector of the output against the voice's own) >= 0.835 per line.
  Shout: the angry line with exclamation marks at 1.2 / 1.5 / 2.0, rising until one fails; the highest passing level
  is "shoutMax" (0.9 when none passes). The ONNX build is greedy: no CFG or temperature to try.
  Near-duplicates: x-vector cosine > 0.9 between two passed voices -> the one with the lower likeness is dropped.
  Variety: "pitch" (semitones, -1.5..+1.5) and "pace" (0.94..1.06) fixed per voice from its name, applied in step 3.

Usage (venv F:/ADP-Voice/venv):
  python -I Tools/chatterbox_voices.py gate i n     worker i of n over F:/ADP-Voice/ref-clips + ref-new -> F:/ADP-Voice/gate
  python -I Tools/chatterbox_voices.py finish       dedup, write voices/*.bin|json + voices.json, samples
"""
import glob, hashlib, json, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.environ.setdefault('HF_HOME', 'F:/ADP-Voice/hf')
import numpy as np
import chatterbox_ref as cr

CLIP_DIRS = ['F:/ADP-Voice/ref-clips', 'F:/ADP-Voice/ref-new']
GATE = 'F:/ADP-Voice/gate'
TURBO = 'F:/ADP-Voice/chatterbox-turbo/single/conditional_decoder_turbo.onnx'
NEWS = 'F:/ADP-Voice/samples/new-voices'
LIM = {'wer': 0.083, 'clip_pct': 0.067, 'spk': 0.835, 'dup': 0.9}
CALM = 'Good morning. The fuel truck is on its way to our stand, and the catering van will follow soon.'
ANGRY = 'Excuse me, I have been standing here for an hour and nobody has told us anything!'
SHOUT = 'Excuse me! I have been standing here for an hour! Nobody has told us anything!'
SHOUTS = [1.2, 1.5, 2.0]
SCOTTISH = re.compile(r'scot|cumbria|newcastle|northumb|tyne|geordie|glasgow|edinburgh|aberdeen'
                      r'|irish|ireland|welsh|wales|belfast|dublin|cardiff', re.I)   # owner 11-29: no Irish / N. Irish / Welsh either
SOURCES = dict(cr.SOURCES, globe=('GLOBE (Mozilla Common Voice 14 English, re-processed)', 'CC0 1.0',
                                  'GLOBE, Wang et al. 2024 (MushanW/GLOBE), from Mozilla Common Voice 14.0 (CC0 1.0)'))
GROUP = dict(cr.ACCENT_GROUP)


# ---------------------------------------------------------------- reference clip checks
def ref_checks(a):
    from scipy.signal import welch
    sr = cr.SR
    live = a.copy()
    fr = a[:len(a) // 480 * 480].reshape(-1, 480)
    e = 10 * np.log10(np.mean(fr ** 2, axis=1) + 1e-12)
    keep = e > -75                                   # the 0.25 s digital gaps between joined sentences are not noise
    db = e[keep]
    q = {'clipping': round(float(np.mean(np.abs(a) > 0.985)), 5),
         'snr_db': round(float(np.percentile(db, 95) - np.percentile(db, 10)), 1), 'dur_s': round(len(a) / sr, 2)}
    # bandwidth: highest frequency of the loud-frame spectrum within 55 dB of its peak
    f, p = welch(np.concatenate([x for x, k, v in zip(fr, keep, e) if k and v > np.percentile(db, 60)]), sr, nperseg=1024)
    ldb = 10 * np.log10(p + 1e-20)
    q['bandwidth_hz'] = int(f[np.nonzero(ldb > ldb.max() - 55)[0].max()])
    # hum: 50/60 Hz and harmonics in the quiet (non-digital) frames, against +-8..20 Hz around them
    quiet = np.concatenate([x for x, k, v in zip(fr, keep, e) if k and v <= np.percentile(db, 25)])
    f, p = welch(quiet, sr, nperseg=min(8192, len(quiet)))
    pdb = 10 * np.log10(p + 1e-20)
    hum = -99.0
    for base in (50, 60):
        for h in (1, 2, 3):
            c = base * h
            pk = pdb[(f > c - 2.5) & (f < c + 2.5)].max()
            ring = pdb[((f > c - 20) & (f < c - 8)) | ((f > c + 8) & (f < c + 20))]
            hum = max(hum, float(pk - np.median(ring)))
    q['hum_db'] = round(hum, 1)
    # reverb: a room caps how fast the level can fall; steepest 50 ms falls (95th pct) -> implied RT60
    env = e
    falls = [(env[i] - env[i + 5]) / 0.05 for i in range(len(env) - 5)
             if keep[i] and keep[i + 5] and env[i] > np.percentile(db, 95) - 30]
    rate = float(np.percentile(falls, 95)) if falls else 999.0
    q['rt60_est_s'] = round(60 / max(rate, 1e-3), 3)
    q['ref_ok'] = bool(q['clipping'] < 1e-4 and q['snr_db'] > 25 and 6 <= q['dur_s'] <= 10.05
                       and q['bandwidth_hz'] >= 9000 and q['hum_db'] < LIM_REF['hum_db']
                       and q['rt60_est_s'] <= LIM_REF['rt60_s'])
    return q


KEPT_BINS = 'F:/ADP-Backups/2026-11-29_111906/Content/Voice/Chatterbox/voices'   # step-1 set, backed up
LIM_REF = {'hum_db': 15, 'rt60_s': 0.35}


def fit_length(a):
    """Over 10 s: cut at the quietest 50 ms between 8 and 10 s."""
    sr = cr.SR
    if len(a) <= 10 * sr:
        return a
    seg = a[8 * sr:10 * sr]
    e = np.convolve(seg ** 2, np.ones(1200), 'valid')
    return a[:8 * sr + int(np.argmin(e)) + 600]


def words(s):
    s = s.lower().replace("'", '').replace('push back', 'pushback')
    return re.sub(r'[^a-z0-9 ]', ' ', s).split()


def wer(r, h):
    r, h = words(r), words(h)
    d = list(range(len(h) + 1))
    for i in range(1, len(r) + 1):
        p, d[0] = d[0], i
        for j in range(1, len(h) + 1):
            p, d[j] = d[j], min(d[j] + 1, d[j - 1] + 1, p + (r[i - 1] != h[j - 1]))
    return d[len(h)] / len(r)


def cos(a, b):
    return float(np.dot(a.ravel(), b.ravel()) / np.linalg.norm(a) / np.linalg.norm(b))


def meta_of(name, path):
    m = json.load(open(path))['meta']
    src = SOURCES[next(k for k in SOURCES if name.startswith(k))]
    acc = m['accent']
    return {'name': name, 'gender': m['gender'], 'age': m['age'], 'age_band': m.get('age_band') or cr.age_band(m['age']),
            'accent': acc, 'accent_group': m.get('accent_group') or GROUP.get(acc, acc), 'region': m.get('region', ''),
            'speaker': m['speaker_id'], 'source': src[0], 'licence': src[1], 'credit': src[2]}


def candidates():
    out = []
    for d in CLIP_DIRS:
        for p in sorted(glob.glob(d + '/*.wav')):
            name = os.path.basename(p)[:-4]
            if name in cr.DROPPED_VOICES:
                continue
            out.append((name, p))
    return out


# ---------------------------------------------------------------- gate worker
def gate(i, n):
    import librosa, soundfile as sf, onnxruntime as ort
    from transformers import pipeline
    os.makedirs(GATE, exist_ok=True)
    asr = pipeline('automatic-speech-recognition', model='openai/whisper-base.en', device='cpu')
    enc = cr.session('speech_encoder', 4)
    so = ort.SessionOptions(); so.intra_op_num_threads = 4; so.inter_op_num_threads = 1
    dec = ort.InferenceSession(TURBO, so, providers=['CPUExecutionProvider'])
    tok = cr.Tokenizer()
    todo = candidates()[i::n]
    for name, p in todo:
        out = os.path.join(GATE, name + '.json')
        if os.path.exists(out):
            continue
        t0 = time.perf_counter()
        v = meta_of(name, p[:-4] + '.json')
        r = {'meta': v, 'pass': False, 'why': []}
        if SCOTTISH.search(v['accent'] + ' ' + v['region']):
            r['why'].append('scottish-like accent')
            json.dump(r, open(out, 'w'), indent=1); continue
        a, _ = librosa.load(p, sr=cr.SR)
        a = fit_length(a)
        q = ref_checks(a); r['ref'] = q
        if not q['ref_ok']:
            r['why'].append('reference clip')
            json.dump(r, open(out, 'w'), indent=1); print(name, 'REF FAIL', q, flush=True); continue
        voice = [x for x in enc.run(None, {'audio_values': a[None].astype(np.float32)})]
        np.savez(os.path.join(GATE, name + '.npz'), *voice, ref=a)

        def line(text, ex):
            sp, st = cr.speech_tokens(text, voice, ex, 'q4', tok=tok)
            sp = np.concatenate([sp, np.full((1, 3), 4299, np.int64)], axis=1)
            w = dec.run(None, {'speech_tokens': sp, 'speaker_embeddings': voice[2].astype(np.float32),
                               'speaker_features': voice[3].astype(np.float32)})[0][0].astype(np.float32)
            h = asr({'raw': librosa.resample(w, orig_sr=cr.SR, target_sr=16000), 'sampling_rate': 16000})['text']
            xv = enc.run(None, {'audio_values': w[None]})[2]
            res = {'ex': ex, 'wer': round(wer(text, h), 3), 'clip_pct': round(100 * float((np.abs(w) > 0.99).mean()), 3),
                   'peak': round(float(np.abs(w).max()), 3), 'rms': round(float(np.sqrt((w ** 2).mean())), 4),
                   'spk': round(cos(xv, voice[2]), 3), 'stopped': st['stopped'], 'dur_s': round(len(w) / cr.SR, 2),
                   'hyp': h.strip()[:100]}
            res['ok'] = bool(res['wer'] <= LIM['wer'] and res['clip_pct'] <= LIM['clip_pct'] and res['spk'] >= LIM['spk']
                             and st['stopped'])
            return res, w, xv

        calm, wc, xc = line(CALM, 0.5)
        angry, wa, xa = line(ANGRY, 0.9)
        r['calm'], r['angry'] = calm, angry
        r['calm_vs_angry'] = round(cos(xc, xa), 3)
        sf.write(os.path.join(GATE, name + '-calm.wav'), wc, cr.SR)
        sf.write(os.path.join(GATE, name + '-angry.wav'), wa, cr.SR)
        if not calm['ok']: r['why'].append('calm line')
        if not angry['ok']: r['why'].append('angry line')
        r['pass'] = not r['why']
        r['shout'], r['shoutMax'] = [], 0.9
        if r['pass']:
            for ex in SHOUTS:
                s, ws, _ = line(SHOUT, ex)
                r['shout'].append(s)
                if not s['ok']:
                    break
                r['shoutMax'] = ex
                sf.write(os.path.join(GATE, name + '-shout.wav'), ws, cr.SR)
        r['secs'] = round(time.perf_counter() - t0, 1)
        json.dump(r, open(out, 'w'), indent=1)
        print(name, 'PASS' if r['pass'] else 'FAIL ' + ','.join(r['why']), calm['wer'], angry['wer'], calm['spk'],
              angry['spk'], 'shout', r['shoutMax'], r['secs'], 's', flush=True)


# ---------------------------------------------------------------- finish
def variety(name):
    h = hashlib.sha1(name.encode()).digest()
    return round((h[0] / 255 - 0.5) * 3, 2), round(0.94 + h[1] / 255 * 0.12, 3)


def finish():
    import shutil, soundfile as sf
    rs = [json.load(open(p)) for p in sorted(glob.glob(GATE + '/*.json'))]
    for r in rs:
        m = r['meta']
        if SCOTTISH.search(' '.join((m['accent'], m['accent_group'], m['region']))):
            r['pass'], r['why'] = False, ['excluded accent (Scottish-like / Irish / Welsh)']
        elif m['name'].startswith('slr70') and not r['pass']:   # owner 11-29: the Nigerian voices are approved, kept
            r['pass'], r['owner_kept'], r['why'] = True, 'approved by the owner; gate failed: ' + ', '.join(r['why']), []
    ok = [r for r in rs if r['pass']]
    cache = {}

    def tensors(n):
        if n not in cache:
            cache[n] = load_tensors(n)
        return cache[n]

    def load_tensors(n):
        z = os.path.join(GATE, n + '.npz')
        if os.path.exists(z):
            z = np.load(z)
            return [z['arr_%d' % i] for i in range(4)]
        return cr.read_voice(os.path.join(KEPT_BINS, n + '.bin'))   # approved voice whose clip failed: step-1 file
    x = {r['meta']['name']: tensors(r['meta']['name'])[2] for r in ok}
    score = lambda r: min(r.get('calm', {}).get('spk', 0), r.get('angry', {}).get('spk', 0))
    ok.sort(key=lambda r: (not r['meta']['name'].startswith(('vctk', 'slr70', 'lj')), -score(r)))
    kept, dup = [], []
    for r in ok:
        n = r['meta']['name']
        twin = next((k['meta']['name'] for k in kept if cos(x[n], x[k['meta']['name']]) > LIM['dup']), None)
        if twin:
            r['pass'], r['why'] = False, ['near-duplicate of ' + twin]
            dup.append(n); json.dump(r, open(os.path.join(GATE, n + '.json'), 'w'), indent=1)
        else:
            kept.append(r)
    for r in ok:   # read the step-1 files before they are removed
        tensors(r['meta']['name'])
    for p in glob.glob(cr.VOICES + '/*.bin') + glob.glob(cr.VOICES + '/*.json'):
        os.remove(p)
    allv = []
    for r in kept:
        v, n = dict(r['meta']), r['meta']['name']
        t = tensors(n)
        cr.write_voice(os.path.join(cr.VOICES, n + '.bin'), t)
        v['pitch'], v['pace'] = variety(n)
        v['shoutMax'] = r.get('shoutMax', 0.9)
        v['qc'] = {'ref': r.get('ref'), 'calm': {k: r['calm'][k] for k in ('wer', 'clip_pct', 'spk')} if 'calm' in r else None,
                   'angry': {k: r['angry'][k] for k in ('wer', 'clip_pct', 'spk')} if 'angry' in r else None,
                   'calm_vs_angry': r.get('calm_vs_angry'), 'gate': r.get('owner_kept', 'passed')}
        v['tensors'] = [{'name': a, 'dtype': 'float32' if b.dtype == np.float32 else 'int64', 'shape': list(b.shape)}
                        for a, b in zip(cr.NAMES, t)]
        v['bytes'] = os.path.getsize(os.path.join(cr.VOICES, n + '.bin'))
        json.dump(v, open(os.path.join(cr.VOICES, n + '.json'), 'w'), indent=1)
        allv.append(v)
    keep = ('name', 'gender', 'age', 'age_band', 'accent', 'accent_group', 'region', 'source', 'licence', 'pitch',
            'pace', 'shoutMax', 'qc')
    json.dump({'gate': LIM, 'voices': [{k: v[k] for k in keep} for v in allv]},
              open(os.path.join(os.path.dirname(cr.VOICES), 'voices.json'), 'w'), indent=1)
    why = {}
    for r in rs:
        if not r['pass']:
            k = r['why'][0].split(' of ')[0]
            why[k] = why.get(k, 0) + 1
    print('kept', len(allv), 'dropped', why, 'MB', round(sum(v['bytes'] for v in allv) / 1e6, 1))
    # 12 varied new voices: calm + angry, 6 of them shout too
    os.makedirs(NEWS, exist_ok=True)
    new = [v for v in allv if v['source'].startswith('GLOBE')]
    seen, pick = set(), []
    order = sorted(new, key=lambda v: hashlib.sha1(v['name'].encode()).hexdigest())
    for want, n in ((lambda v: v['shoutMax'] > 0.9, 6), (lambda v: True, 12)):   # first 6 have a shout sample
        for v in order:
            k = (v['accent_group'], v['gender'], v['age_band'])
            if want(v) and k not in seen and len(pick) < n:
                seen.add(k); pick.append(v)
    for i, v in enumerate(pick):
        tag = f"{v['name']}-{v['gender']}-{v['age_band']}-{re.sub('[^A-Za-z]', '', v['accent_group'])}"
        for m in ('calm', 'angry') + (('shout',) if i < 6 else ()):
            src = os.path.join(GATE, f"{v['name']}-{m}.wav")
            if os.path.exists(src):
                shutil.copy(src, os.path.join(NEWS, f'{tag}-{m}.wav'))
    print('samples', [v['name'] for v in pick])


if __name__ == '__main__':
    if sys.argv[1] == 'gate':
        gate(int(sys.argv[2]), int(sys.argv[3]))
    else:
        finish()
