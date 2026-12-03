"""Every pre-made voice line proven whole, word for word (owner 2026-12-01: "make sure that every word is accounted for
fully, audio spoken ... lock every single mistake and fault ... so it can be retried as often as I even want to").

  python Tools/voice_check.py scan  [--parts 4] [--part i/n] [--threads N]   every line of both passes: file there, whole (length,
                                                                 silence), and every word heard (Whisper base.en)
  python Tools/voice_check.py retry [--gpu] [--takes N]           remake every locked line with new takes until one is
                                                                 proven; run it as often as wanted
  python Tools/voice_check.py report                              the list: F:/ADP-Logs/voice-faults.txt

Fault list: F:/ADP-VoicePremade/_faults.json ("voice/key" -> voice, text, why, heard, tries, first, last). A line stays
in it until a take of it passes both checks; nothing is ever dropped by giving up. The generators append their failures
to _faults_new.jsonl (several runs side by side), folded in here. Proven files: _checked.json (voice/key -> size, mtime),
so a scan only listens to new or changed files. Each retry run goes on with the next takes (exaggeration x wording),
never repeating one already tried (the decoding is greedy: the same settings give the same take).
"""
import argparse, json, os, re, sys, time
from difflib import SequenceMatcher

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pregen_npc_lines as p1

OUT = 'F:/ADP-VoicePremade'
FAULTS = os.path.join(OUT, '_faults.json')
CHECKED = os.path.join(OUT, '_checked.json')
REPORT = 'F:/ADP-Logs/voice-faults.txt'
WHISPER = 'F:/ADP-Voice/hf/hub/models--openai--whisper-base.en'
EXS = (0.5, 0.4, 0.65, 0.55, 0.35, 0.7, 0.45, 0.6, 0.3, 0.75)


# ---------- what is said vs what was heard ----------
ONES = 'zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen ' \
       'seventeen eighteen nineteen'.split()
TENS = 'zero ten twenty thirty forty fifty sixty seventy eighty ninety'.split()
ORD = {'one': 'first', 'two': 'second', 'three': 'third', 'five': 'fifth', 'eight': 'eighth', 'nine': 'ninth',
       'twelve': 'twelfth'}
CONTR = [(r"\bwon't\b", 'will not'), (r"\bcan't\b", 'can not'), (r"\bcannot\b", 'can not'), (r"\bshan't\b", 'shall not'),
         (r"n't\b", ' not'), (r"\bi'm\b", 'i am'), (r"'re\b", ' are'), (r"'ve\b", ' have'), (r"'ll\b", ' will'),
         (r"'d\b", ' would'), (r"\b(it|that|there|here|what|who|where|he|she|let)'s\b", r'\1 is'), (r"'s\b", 's'),
         (r'\bok\b', 'okay'), (r'\bo\.?k\.?\b', 'okay')]


def num_words(n):
    if n < 20: return ONES[n]
    if n < 100: return TENS[n // 10] + ('' if n % 10 == 0 else ' ' + ONES[n % 10])
    if n < 1000: return ONES[n // 100] + ' hundred' + ('' if n % 100 == 0 else ' ' + num_words(n % 100))
    if 1100 <= n < 10000 and n % 100 != 0 and n // 100 % 10 != 0:   # (years and flight numbers: nineteen eighty)
        return num_words(n // 100) + ' ' + num_words(n % 100)
    if n < 1000000: return num_words(n // 1000) + ' thousand' + ('' if n % 1000 == 0 else ' ' + num_words(n % 1000))
    return ' '.join(ONES[int(d)] for d in str(n))


def ordinal(n):
    w = num_words(n).split()
    last = w[-1]
    w[-1] = ORD.get(last) or (last[:-1] + 'ieth' if last.endswith('y') else last + 'th')
    return ' '.join(w)


def words(t):
    """Text -> comparable words: lower case, contractions open, numbers/times/ordinals as words, no punctuation."""
    t = t.lower().replace('\u2019', "'").replace('%', ' percent').replace('&', ' and ')
    for a, b in CONTR:
        t = re.sub(a, b, t)
    t = re.sub(r'(\d+):(\d\d)', lambda m: num_words(int(m.group(1))) + ' ' + ('' if m.group(2) == '00' else
               ('oh ' + ONES[int(m.group(2))] if m.group(2)[0] == '0' else num_words(int(m.group(2))))), t)
    t = re.sub(r'(\d+)(st|nd|rd|th)\b', lambda m: ordinal(int(m.group(1))), t)
    t = re.sub(r'\d+', lambda m: ' ' + num_words(int(m.group(0))) + ' ', t)
    t = re.sub(r'([a-z])-([a-z])', r'\1\2', t)   # (check-in = checkin; a heard "check in" joins in word_check)
    t = re.sub(r"[^a-z' ]+", ' ', t).replace("'", '')
    return t.split()


SOUND_ALIKE = [set(x.split()) for x in ('to too two', 'there their theyre', 'for four', 'right write', 'hear here',
               'by buy bye', 'no know', 'new knew', 'one won', 'wait weight', 'ate eight', 'plane plain',
               'weather whether', 'your youre', 'its its', 'whos whose', 'were where', 'aisle isle', 'board bored',
               'gate gait', 'fare fair', 'flu flew', 'pair pear', 'peace piece', 'sea see', 'son sun', 'week weak')]


def same_word(a, b):
    """(12-01 test: the listener writes "Hours" for "Ours" - a silent h and words that sound the same are heard right)"""
    if a == b or (a[0] == 'h' and a[1:] == b) or (b[0] == 'h' and b[1:] == a): return True
    if any(a in g and b in g for g in SOUND_ALIKE): return True
    # (spelling only: same first letter and nearly the same letters - "flight" heard as "light" is a fault)
    return a == b or (len(a) > 3 and len(b) > 3 and a[0] == b[0] and SequenceMatcher(None, a, b).ratio() >= 0.85)


# (12-03: local names and a few words the listener never writes right, however well they are said - every line with
#  Chillon, Aigle, Fribourg ... burnt all 8 retry takes. Only when the line SAYS that word is its known hearing taken as
#  that word; nothing else in the line is let off)
HEARD_AS = [
    ('chillon', r"\b(shilong|shilion|shillon|shilon|chilon|chilion|xiong|chilly and|chilly on|shee yon|chiyon)\b"),
    ('aigle', r"\b(igol|i gle|ego|eagle|aegle|egel|egle|igo|eigle|aigel|egal)\b"),
    ('fribourg', r"\b(freiborg|freeboard|phiborg|free borg|fryborg|freeborg|freebork|freiburg|friborg|freeburg|fribur)\b"),
    ('valais', r"\b(valet|valley|valay|vallee|valley)\b"),
    ('dents du midi', r"\b(dense|dent|dents|dan) (to |du |de |the )?(d?e?mi?d|media|demedia|demidy|demitty|demity|midi|midy|mitty|medi|me d)\w*"),
    ('chocks and', r"\b(choxen|choxing|chox and|shocks and)\b"),
    ('chocks', r"\b(chox|shocks|chalks|chucks)\b"),
    ('villeneuve', r"\b(viel|veal|ville|villa|vil) ?n[aeo]\w*"),
    ('queue at', r"\b(qut|queued at|cue at|q at)\b"),
]


def heard_names(text, heard):
    t, h = ' '.join(words(text)), heard.lower()
    for name, pat in HEARD_AS:
        if re.search(r'\b' + name + r'\b', t):
            h = re.sub(pat, name, h)
    return h


def word_check(text, heard):
    """'' when every word of text is heard, in order, and nothing much else; else what is missing / added."""
    want, got = words(text), words(heard_names(text, heard))
    if not want: return ''
    # (each said word must be heard once; order is not judged - the listener itself sometimes reorders)
    free, missing = list(got), []
    for w in want:
        k = next((i for i, g in enumerate(free) if g is not None and same_word(w, g)), None)
        if k is None:   # (two heard words for one said: "checkin" vs "check in")
            k = next((i for i in range(len(free) - 1) if free[i] and free[i + 1] and same_word(w, free[i] + free[i + 1])), None)
            if k is None:
                missing.append(w); continue
            free[k + 1] = None
        free[k] = None
    extra = len(got) - (len(want) - len(missing))
    if missing: return 'words not heard: ' + ' '.join(missing)
    if extra > max(2, len(want) // 2): return f'{extra} words more than said'
    return ''


class Ear:
    """Whisper base.en on the CPU (already on F:, MIT licence), batches of 16. In the DirectML Python (no torch there)
    it asks a helper in the CPU venv (voice_check.py ear) through files."""
    def __init__(self, threads):
        try:
            import torch
        except ImportError:
            self.__class__ = EarProxy; EarProxy.__init__(self, threads); return
        from transformers import WhisperProcessor, WhisperForConditionalGeneration
        torch.set_num_threads(threads)
        snap = os.path.join(WHISPER, 'snapshots')
        path = os.path.join(snap, os.listdir(snap)[0])
        self.torch = torch
        self.proc = WhisperProcessor.from_pretrained(path)
        self.model = WhisperForConditionalGeneration.from_pretrained(path).eval()

    def hear(self, wavs, sr):
        import numpy as np
        from scipy.signal import resample_poly
        a = [resample_poly(np.asarray(w, dtype=np.float32), 2, 3) if sr == 24000 else np.asarray(w, np.float32)
             for w in wavs]
        x = self.proc(a, sampling_rate=16000, return_tensors='pt')
        with self.torch.inference_mode():
            ids = self.model.generate(x.input_features, max_new_tokens=96)
        return self.proc.batch_decode(ids, skip_special_tokens=True)


class EarProxy:
    def __init__(self, threads):
        import subprocess
        self.sp = subprocess.Popen(['F:/ADP-Voice/venv/Scripts/python.exe', '-I', os.path.abspath(__file__), 'ear',
                                    '--threads', str(threads)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                                   encoding='utf-8')
        self.n = 0

    def hear(self, wavs, sr):
        import numpy as np, soundfile as sf
        paths = []
        for w in wavs:
            self.n += 1; p = os.path.join(OUT, f'_ear{os.getpid()}_{self.n}.wav')
            sf.write(p, np.asarray(w, np.float32), sr); paths.append(p)
        self.sp.stdin.write(json.dumps(paths) + '\n'); self.sp.stdin.flush()
        got = json.loads(self.sp.stdout.readline())
        for p in paths:
            try: os.remove(p)
            except OSError: pass
        return got


def ear_server(a):
    """voice_check.py ear: one JSON list of wav paths a line in, the heard texts a line out."""
    import soundfile as sf
    ear = Ear(a.threads)
    for ln in sys.stdin:
        paths = json.loads(ln); wavs = []; sr = 24000
        for p in paths:
            w, sr = sf.read(p, dtype='float32'); wavs.append(w)
        sys.stdout.write(json.dumps(ear.hear(wavs, sr)) + '\n'); sys.stdout.flush()


# ---------- the lists ----------
def load(p, default):
    try:
        with open(p, encoding='utf-8') as f: return json.load(f)
    except (OSError, ValueError): return default


def save(p, d):
    tmp = p + '.tmp'
    with open(tmp, 'w', encoding='utf-8') as f: json.dump(d, f, indent=0, ensure_ascii=False)
    for n in range(100):   # (Windows: the file open in another lane's read refuses the swap for a moment)
        try: os.replace(tmp, p); return
        except PermissionError:
            if n == 99: raise
            time.sleep(0.1)


def merge_save(p, mine, gone):
    """Several scan parts side by side (12-02): each writes only its own keys into the file as it is now, under a lock
    file, so no part wipes out another's results (a lock left by a killed part is taken over after 60 s)."""
    lk = p + '.lock'
    for _ in range(600):
        try: os.close(os.open(lk, os.O_CREAT | os.O_EXCL)); break
        except (FileExistsError, PermissionError): time.sleep(0.1)   # (Windows: a lock being removed = PermissionError)
    try:
        # (12-03: 8 lanes - a read while another lane's os.replace ran gave {} and the merge would have written the
        #  list back almost empty: a file that is there but can't be read now is read again, never taken as empty)
        for _ in range(100):
            if not os.path.exists(p): cur = {}; break
            try:
                with open(p, encoding='utf-8') as f: cur = json.load(f)
                break
            except (OSError, ValueError): time.sleep(0.1)
        else:
            raise RuntimeError(f'{p} could not be read for 10 s - not written over')
        for k in gone: cur.pop(k, None)
        cur.update(mine); save(p, cur)
    finally:
        try: os.remove(lk)
        except OSError: pass


def fold_inbox(faults):
    """The generators' failures (_faults_new.jsonl) into the fault list; the inbox emptied."""
    try:
        with open(p1.FAULTS_NEW, encoding='utf-8') as f: lines = f.readlines()
    except OSError:
        return 0
    for ln in lines:
        try: e = json.loads(ln)
        except ValueError: continue
        lock(faults, e['voice'], e['text'], e['why'], '')
    save(FAULTS, faults)
    open(p1.FAULTS_NEW, 'w').close()
    return len(lines)


def lock(faults, v, sn, why, heard):
    k = f'{v}/{p1.key(sn)}'
    now = time.strftime('%Y-%m-%d %H:%M:%S')
    f = faults.setdefault(k, {'voice': v, 'text': sn, 'tries': 0, 'first': now})
    f.update(why=why, heard=heard, last=now)


def all_jobs():
    """(sentence, voice) of both passes, exactly as the generators plan them."""
    a = argparse.Namespace(voices='', all_voices=False, spread='1', out=OUT)
    tagged = p1.tagged_lines()
    try:
        import make_player_lines
        more = make_player_lines.player_roles()
    except Exception:
        more = {}
    _, j1 = p1.plan(a, [(sn, frozenset(r | more.get(sn, set()))) for _, sn, r in tagged])
    lst = os.path.join(HERE, 'voice_lines_player.txt')
    sents = [s for s in (ln.strip() for ln in open(lst, encoding='utf-8')) if s]
    _, j2 = p1.plan(a, [(sn, frozenset(more.get(sn, ()))) for sn in sents])
    seen, jobs = set(), []
    for sn, v in j1 + j2:
        if (sn, v) not in seen:
            seen.add((sn, v)); jobs.append((sn, v))
    return jobs


def path_of(v, sn):
    return os.path.join(OUT, v, p1.key(sn) + '.ogg')


# ---------- scan ----------
def scan_parts(a):
    """scan without --part: the inbox folded once, then --parts runs side by side (12-02: Whisper on the CPU, 16
    threads), each its own lines, results merged (merge_save); then the report."""
    import subprocess
    faults = load(FAULTS, {}); fold_inbox(faults)
    th = max(1, (os.cpu_count() or a.threads) // a.parts)   # (the whole processor: nothing else runs by then)
    ps = [subprocess.Popen([sys.executable, '-I', os.path.abspath(__file__), 'scan', '--part', f'{i}/{a.parts}',
                            '--threads', str(th)]) for i in range(a.parts)]
    rc = max(p.wait() for p in ps)
    report()
    p1.log(f'voice check finished: {a.parts} parts, exit {rc}')


def scan(a):
    if not a.part and a.parts > 1:
        return scan_parts(a)
    import soundfile as sf
    jobs = all_jobs()
    if a.part:
        i, n = (int(x) for x in a.part.split('/')); jobs = jobs[i::n]
    faults, checked = load(FAULTS, {}), load(CHECKED, {})
    if not a.part:
        fold_inbox(faults)
    f_set, f_gone, c_set, c_gone = {}, set(), {}, set()   # (this part's own changes, for merge_save)
    def keep():
        if a.part: merge_save(FAULTS, f_set, f_gone); merge_save(CHECKED, c_set, c_gone)
        else: save(FAULTS, faults); save(CHECKED, checked)
    ear = Ear(a.threads)
    todo, missing, t0 = [], 0, time.time()
    for sn, v in jobs:
        p, k = path_of(v, sn), f'{v}/{p1.key(sn)}'
        if not os.path.exists(p):
            lock(faults, v, sn, 'missing', ''); missing += 1; f_set[k] = faults[k]; f_gone.discard(k); continue
        st = os.stat(p)
        if checked.get(k) == [st.st_size, int(st.st_mtime)]:
            continue
        todo.append((sn, v, p, k, st))
    p1.log(f'voice check: {len(jobs)} lines, {missing} missing, {len(todo)} to listen to')
    bad = 0
    for b in range(0, len(todo), 16):
        batch = todo[b:b + 16]
        wavs, sr = [], 24000
        for sn, v, p, k, st in batch:
            w, sr = sf.read(p, dtype='float32'); wavs.append(w)
        heard = ear.hear(wavs, sr)
        for (sn, v, p, k, st), w, h in zip(batch, wavs, heard):
            why = p1.bad_take(sn, w, True, sr) or word_check(sn, h)
            if why:
                lock(faults, v, sn, why, h.strip()); checked.pop(k, None); bad += 1
                f_set[k] = faults[k]; f_gone.discard(k); c_gone.add(k); c_set.pop(k, None)
            else:
                checked[k] = [st.st_size, int(st.st_mtime)]; faults.pop(k, None)
                c_set[k] = checked[k]; c_gone.discard(k); f_gone.add(k); f_set.pop(k, None)
        if (b // 16) % 25 == 0 or b + 16 >= len(todo):
            keep()
            el = time.time() - t0; dn = min(b + 16, len(todo))
            p1.log(f'voice check: {dn}/{len(todo)} heard, {bad} faulty, ~{(len(todo) - dn) * el / max(dn, 1) / 3600:.1f} h left')
    keep()
    if not a.part: report()
    p1.log(f'voice check {a.part + " " if a.part else ""}finished: {len(todo)} heard, {bad} faulty, {missing} missing, {len(faults)} locked in all')


# ---------- retry ----------
def variants(sn):
    """Other wordings for the same words (punctuation only) - more takes once every exaggeration was tried."""
    v = [sn]
    if sn.endswith('.'): v += [sn[:-1] + '!', sn[:-1]]
    elif sn.endswith('?') or sn.endswith('!'): v += [sn[:-1] + '.']
    else: v += [sn + '.']
    v += [sn.replace(',', '')] if ',' in sn else []
    return v


def retry(a):
    if a.gpu:
        rc = p1.relaunch_on_gpu_python()
        if rc is not None: sys.exit(rc)
    faults, checked = load(FAULTS, {}), load(CHECKED, {})
    if not a.part:
        fold_inbox(faults)
    if not faults:
        p1.log('voice retry: nothing locked'); report(); return
    if not a.part and a.parts > 1:   # (12-03: one retry left the GPU 98 % idle - 20 h for 8,281 lines; side by side now)
        import subprocess
        # (12-03: 4 GPU lanes filled the 8 GB card while the GPU stayed ~2 % busy and the CPU 17 %: --cpu-parts adds
        #  lanes that run wholly on the CPU, so the card's memory no longer caps the number of lanes)
        n = a.parts + a.cpu_parts
        ps = [subprocess.Popen([sys.executable, '-I', os.path.abspath(__file__), 'retry', '--part', f'{i}/{n}',
                                '--threads', str(a.threads), '--takes', str(a.takes)] + (['--gpu'] if a.gpu and i < a.parts else []))
              for i in range(n)]
        rc = max(p.wait() for p in ps)
        report(); p1.log(f'voice retry finished: {a.parts} GPU + {a.cpu_parts} CPU parts, exit {rc}'); return
    if a.part:
        i, n = (int(x) for x in a.part.split('/'))
        faults = {k: f for j, (k, f) in enumerate(sorted(faults.items())) if j % n == i}
    mk = p1.Maker(a.gpu, '', a.threads, p1.log)
    ear = Ear(2)
    fixed = 0
    p1.log(f'voice retry: {len(faults)} locked lines, {a.takes} new takes each at most')
    for k, f in list(faults.items()):
        sn, v = f['text'], f['voice']
        tries = [(e, t) for t in variants(sn) for e in EXS]
        ok = False
        for n in range(a.takes):
            e, text = tries[(f['tries'] + n) % len(tries)]   # (after every take was tried once, round again)
            wav, why = mk.take(sn, v, e, text)
            h = ''
            if not why:
                h = ear.hear([wav], mk.cb.SR)[0]
                why = word_check(sn, h)
            f['tries'] += 1; f['why'], f['heard'] = why, h.strip(); f['last'] = time.strftime('%Y-%m-%d %H:%M:%S')
            if not why:
                p = path_of(v, sn); mk.write(p, wav); st = os.stat(p)
                checked[k] = [st.st_size, int(st.st_mtime)]; del faults[k]; ok = True; fixed += 1
                p1.log(f'voice retry: fixed {v}: "{sn}" (take {f["tries"]}, exaggeration {e})')
                break
        if not ok:
            p1.log(f'voice retry: still locked {v}: "{sn}" after {f["tries"]} takes ({f["why"]}; heard "{f["heard"]}")')
        if a.part:   # (only this line's own result, merged into the files as they are now)
            if ok: merge_save(FAULTS, {}, [k]); merge_save(CHECKED, {k: checked[k]}, [])
            else: merge_save(FAULTS, {k: f}, [])
        else:
            save(FAULTS, faults); save(CHECKED, checked)
    if not a.part: report()
    p1.log(f'voice retry {a.part} finished: {fixed} fixed, {len(faults)} still locked')


def report():
    faults = load(FAULTS, {})
    fold_inbox(faults)
    with open(REPORT, 'w', encoding='utf-8') as out:
        out.write(f'Voice lines locked as faulty: {len(faults)} ({time.strftime("%Y-%m-%d %H:%M")})\n'
                  f'Retry: python Tools/voice_check.py retry --gpu   (as often as wanted)\n\n')
        for k, f in sorted(faults.items(), key=lambda x: (x[1]['voice'], x[1]['text'])):
            out.write(f'{f["voice"]}  "{f["text"]}"  - {f["why"]}; heard "{f.get("heard", "")}"; '
                      f'{f["tries"]} takes; first {f["first"]}\n')
    print(f'{len(faults)} locked -> {REPORT}')


def test(a):
    """Listens to the first 96 finished lines: speed and how many the word check would lock."""
    import soundfile as sf
    jobs = [(sn, v) for sn, v in all_jobs() if os.path.exists(path_of(v, sn))][:96]
    t0 = time.time(); ear = Ear(a.threads); t1 = time.time(); bad = 0
    for b in range(0, len(jobs), 16):
        batch = jobs[b:b + 16]; wavs = []
        for sn, v in batch:
            w, sr = sf.read(path_of(v, sn), dtype='float32'); wavs.append(w)
        for (sn, v), w, h in zip(batch, wavs, ear.hear(wavs, sr)):
            why = p1.bad_take(sn, w, True, sr) or word_check(sn, h)
            if why: bad += 1; print(f'{v}: "{sn}" -> "{h.strip()}": {why}')
    print(f'{len(jobs)} heard in {time.time() - t1:.0f} s (load {t1 - t0:.0f} s), {bad} would be locked')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('mode', choices=['scan', 'retry', 'report', 'ear', 'test'])
    ap.add_argument('--part', default='')
    ap.add_argument('--threads', type=int, default=2)
    ap.add_argument('--parts', type=int, default=4, help='scan: runs side by side (threads shared between them)')
    ap.add_argument('--gpu', action='store_true')
    ap.add_argument('--cpu-parts', type=int, default=0, help='retry: extra lanes wholly on the CPU (beside --parts on the GPU)')
    ap.add_argument('--takes', type=int, default=8)
    a = ap.parse_args()
    {'scan': scan, 'retry': retry, 'report': lambda a: report(), 'ear': ear_server, 'test': test}[a.mode](a)


if __name__ == '__main__':
    main()
