"""Pre-makes every fixed NPC line with Chatterbox (owner 2026-12-01: people never visibly wait to speak).

Lines: the NPC conversations and their partings (Source/.../NpcChat.cpp), the player-talk, security and police lines said
as fixed text (People.cpp, StaffPeople.cpp, PaxLate.cpp: Say/Reply with a literal), and the situation lines in
Data/dialogue-*.json (lines with a {placeholder} are left to the game: made live, then kept in the voice cache).
Each line is split into sentences exactly like Chatterbox.cpp Sentences(); each sentence is made ONLY in the voices that
can say it (owner 12-01): its speakers' roles (tagged_lines) -> their voices (Tools/voice_roles.py, a copy of
CrewVoice.cpp VoiceFor + Spread over Data/people-roster.json; --all-voices: every voice but the announcer ljspeech), at
exaggeration 0.5 (the game uses it for lines up to 0.75), and stored as Ogg Vorbis 24 kHz mono:
<out>/<voice>/<fnv1a64 of the sentence, spaces folded>.ogg (Chatterbox.cpp PremadeKey).
Stop at any moment and start again: finished files are skipped, each file is written to <name>.tmp and renamed only
when whole. Progress: F:/ADP-Logs/pregen.txt.

  python Tools/pregen_npc_lines.py [--estimate] [--out DIR] [--threads N] [--voices a,b] [--all-voices] [--spread N]
                                   [--gpu [--lm fp16|q4]]
--gpu: DirectML (F:/ADP-Voice/venv-dml, onnxruntime-directml; started there by itself from another Python). Nodes DML
cannot run stay on the CPU; a graph that will not load on DML, or a take that fails on it is made on the CPU (q4); a
broken take (never stopped, too long/short, silent) is made again, and each pass ends by checking every file it has. The language model on the GPU is fp16 by default (plain MatMul + GQA, the
DML-friendly variant); q4 (MatMulNBits block 32) is the CPU one - not proven on DML.
"""
import argparse, glob, json, os, re, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'Source', 'AirportDynastyPro', 'Private')
VOICES_JSON = os.path.join(ROOT, 'Content', 'Voice', 'Chatterbox', 'voices.json')
LOG = 'F:/ADP-Logs/pregen.txt'
DML_PY = 'F:/ADP-Voice/venv-dml/Scripts/python.exe'
SENTENCE_LIKE = re.compile(r'^[A-Z"\'].*\s.*[.!?]$')
TEXT_RE = r'TEXT\("((?:[^"\\]|\\.)*)"\)'
ALL = ('all',)   # (who may say it: Tools/voice_roles.py roles; 'all' = every person of the terminal)
# fixed lines said by one kind of person (People.cpp: the guard's and the officer's opening words); any other literal: ALL
SAID_BY = {'Security - everything alright over here?': ('security',), 'Police! Step away from the passenger.': ('police',)}


def sentences(text):
    """Chatterbox.cpp Sentences(): split after . ! ? followed by whitespace or the end."""
    out, cur = [], ''
    for i, c in enumerate(text):
        cur += c
        if c in '.!?' and (i + 1 >= len(text) or text[i + 1].isspace()) and len(cur.strip()) > 1:
            out.append(cur.strip()); cur = ''
    if cur.strip():
        out.append(cur.strip())
    return out


def key(sentence):
    """Chatterbox.cpp PremadeKey(): FNV-1a 64 of the UTF-8, whitespace runs folded to one space, ends trimmed."""
    t = ' '.join(sentence.split())
    h = 1469598103934665603
    for b in t.encode('utf-8'):
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return '%016x' % h


def unescape(s):
    return s.replace('\\"', '"').replace("\\'", "'").replace('\\\\', '\\')


def tagged_lines():
    """(priority, sentence, roles): 0 conversations, 1 player talk / security / police, 2 situation lines. Roles: who
    can say it (NpcChat: PaxPax both passengers, PaxStaff passenger first then staff in turn, StaffStaff staff; the
    partings PartPax / PartStaff by the one leaving, LetPax / LetStaff by either; dialogue-late.json agent_* by a gate
    agent, the rest by a late passenger). A sentence found in more places gets every role."""
    found = []
    nc = open(os.path.join(SRC, 'NpcChat.cpp'), encoding='utf-8').read()
    a = nc.index('ChatScripts[]'); a2 = nc.index('};', a)
    n_chat = 0
    for m in re.finditer(r'\{\s*EChatKind::(\w+)\s*,\s*\d+\s*,\s*\{(.*?)\}\s*\}', nc[a:a2], re.S):
        for i, t in enumerate(re.findall(TEXT_RE, m.group(2))):
            who = ('passenger',) if m.group(1) == 'PaxPax' else ('staff',) if m.group(1) == 'StaffStaff' else \
                  (('passenger',) if i % 2 == 0 else ('staff',))
            found.append((0, unescape(t), who)); n_chat += 1
    if n_chat != len(re.findall(TEXT_RE, nc[a:a2])):
        raise SystemExit(f'NpcChat.cpp ChatScripts: {n_chat} lines tagged of {len(re.findall(TEXT_RE, nc[a:a2]))} - the table changed shape')
    for arr, who in (('PartPax', ('passenger',)), ('PartStaff', ('staff',)), ('LetPax', ALL), ('LetStaff', ALL)):
        m = re.search(r'\b' + arr + r'\[\]\s*=\s*\{(.*?)\};', nc, re.S)
        for t in re.findall(TEXT_RE, m.group(1)) if m else []:
            found.append((0, unescape(t), who))
    for f in ('People.cpp', 'StaffPeople.cpp', 'PaxLate.cpp'):
        p = os.path.join(SRC, f)
        if not os.path.exists(p):
            continue
        s = open(p, encoding='utf-8').read()
        for m in re.finditer(r'(?:Say|Reply|SayLine|Speak)\s*\([^;]*?' + TEXT_RE, s):
            t = unescape(m.group(1))
            found.append((1, t, SAID_BY.get(t, ALL)))
    for p in sorted(glob.glob(os.path.join(ROOT, 'Data', 'dialogue-*.json'))):
        d = json.load(open(p, encoding='utf-8'))
        late = 'late' in os.path.basename(p)
        def walk(v, who):
            if isinstance(v, str):
                found.append((2, v, who or ALL))
            elif isinstance(v, list):
                for x in v: walk(x, who)
            elif isinstance(v, dict):
                for k, x in v.items():
                    if not k.startswith('_'):
                        walk(x, who if who else ('agent',) if k.startswith('agent_') else ('latepax',) if late else ALL)
        walk(d, None)
    roles, out = {}, []
    for pr, ln, who in sorted(found, key=lambda x: x[0]):
        if '{' in ln or '%' in ln or not SENTENCE_LIKE.match(ln.strip()):
            continue
        for sn in sentences(ln):
            if sn not in roles:
                roles[sn] = set(); out.append((pr, sn))
            roles[sn].update(who)
    return [(pr, sn, frozenset(roles[sn])) for pr, sn in out]


def lines():
    """(priority, sentence) - as tagged_lines(), without the roles."""
    return [(pr, sn) for pr, sn, _ in tagged_lines()]


def voice_filter(all_voices, spread=None):
    """roles -> the voices of all_voices that can say a line of those roles (Tools/voice_roles.py; unknown role: all)."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import voice_roles as vr
    rv = vr.role_voices(spread)
    def f(roles):
        s = vr.voices_of(roles, rv)
        return list(all_voices) if s is None else [v for v in all_voices if v in s]
    return f


def log(msg):
    os.makedirs(os.path.dirname(LOG), exist_ok=True)
    with open(LOG, 'a', encoding='utf-8') as f:
        f.write(time.strftime('%Y-%m-%d %H:%M:%S ') + msg + '\n')


def relaunch_on_gpu_python():
    """--gpu from a Python without DirectML: run the same command in venv-dml and return its exit code (None: this
    Python has DirectML, or venv-dml is missing - carry on here, on the CPU if need be)."""
    try:
        import onnxruntime as ort
        if 'DmlExecutionProvider' in ort.get_available_providers():
            return None
    except ImportError:
        pass
    if not os.path.exists(DML_PY) or os.path.normcase(os.path.abspath(sys.executable)) == os.path.normcase(os.path.abspath(DML_PY)):
        return None
    import subprocess
    return subprocess.call([DML_PY, '-I', os.path.abspath(sys.argv[0])] + sys.argv[1:])


def setup_gpu(cb, log_fn):
    """Runs cb's ONNX graphs on DirectML: DmlExecutionProvider first, the CPU for any node DML has no kernel for; memory
    pattern off + sequential (DML needs both - Tools/chatterbox_compare.py). A graph that will not load on DML loads on
    the CPU. Returns a function that puts everything back on the CPU, or None when there is no DirectML here."""
    import onnxruntime as ort
    if 'DmlExecutionProvider' not in ort.get_available_providers():
        log_fn('GPU: no DmlExecutionProvider in this Python - CPU'); return None
    cpu_session = cb.session
    def session(name, threads=4):
        if name.startswith('language_model'):   # (12-01: GroupQueryAttention fails on DirectML - the small model stays on the CPU)
            return cpu_session(name, threads)
        k = ('dml', name)
        if k not in cb._sessions:
            so = ort.SessionOptions(); so.enable_mem_pattern = False; so.execution_mode = ort.ExecutionMode.ORT_SEQUENTIAL
            try:
                cb._sessions[k] = ort.InferenceSession(cb.model_path(name), so,
                                                       providers=['DmlExecutionProvider', 'CPUExecutionProvider'])
                log_fn(f'GPU: {name} on {cb._sessions[k].get_providers()}')
            except Exception as e:
                log_fn(f'GPU: {name} would not load on DirectML ({e!r}) - CPU')
                cb._sessions[k] = cpu_session(name, threads)
        return cb._sessions[k]
    cb.session = session
    def back_to_cpu():
        cb.session = cpu_session
    return back_to_cpu


class Maker:
    """Makes one sentence in one voice into path: written to path.tmp, renamed when whole (a stop at any moment leaves
    no half file under the real name; a stale .tmp is written over next time). On the GPU, a line that fails or never
    stops is made again on the CPU (q4) and the rest of the run stays on the CPU."""
    def __init__(self, gpu, lm, threads, log_fn):
        import chatterbox_ref as cb
        self.cb, self.threads, self.log, self.vcache = cb, threads, log_fn, {}
        self.gpu_off = setup_gpu(cb, log_fn) if gpu else None
        self.lm = lm or 'q4'   # (the language model runs on the CPU; the decoder, the slow part, on the GPU)

    def take(self, sn, v, ex, text=None):
        """One take of sentence sn in voice v -> (wav, why): why is '' for a whole take, else what is broken (an
        error included). A DirectML error makes only this take on the CPU; the run stays on the GPU. text: the words
        actually spoken (a retry may vary the punctuation; the file still belongs to sn)."""
        cb = self.cb
        if v not in self.vcache:
            self.vcache[v] = cb.load_voice(v)
        try:
            wav, st = cb.generate(text or sn, self.vcache[v], ex, self.lm, self.threads)
        except Exception as err:
            # (12-01: an empty take - the model stopped before any sound - fails in the decoder as "Invalid input
            # shape {0}" on any device: a broken take, not a GPU fault)
            wav, st = None, {}
            if self.gpu_off and 'shape: {0}' not in str(err):
                self.log(f'GPU: "{sn}" ({v}) failed on DirectML ({str(err)[:120]}) - this take on the CPU')
                gpu_session = cb.session; self.gpu_off()
                try: wav, st = cb.generate(text or sn, self.vcache[v], ex, 'q4', self.threads)
                except Exception as err2: err = err2
                finally: cb.session = gpu_session
            if wav is None:
                return None, f'error {str(err)[:100]}'
        return wav, bad_take(sn, wav, st.get('stopped', True), cb.SR)

    def write(self, path, wav):
        """wav -> path as Ogg Vorbis, through path.tmp (a stop at any moment leaves no half file under the real name)."""
        import numpy as np, soundfile as sf
        os.makedirs(os.path.dirname(path), exist_ok=True)
        tmp = path + '.tmp'
        try:
            sf.write(tmp, np.clip(wav, -1, 1).astype(np.float32), self.cb.SR, format='OGG', subtype='VORBIS')
            os.replace(tmp, path)
        except BaseException:
            try: os.remove(tmp)
            except OSError: pass
            raise
        return os.path.getsize(path)

    def make(self, sn, v, path, ex=0.5):
        """(owner 12-01: "if a line breaks, recreate it") Every take is checked (bad_take); a broken one is made again
        with another exaggeration (the decoding is greedy, the same settings give the same take). Raises when no take
        is whole; the line is then locked in the fault list (Tools/voice_check.py) until a retry proves it."""
        why = ''
        for n, e in enumerate((ex, 0.4, 0.65, 0.55)):
            wav, why = self.take(sn, v, e)
            if not why:
                return self.write(path, wav)
            self.log(f'REMAKE {v}: "{sn}": take {n + 1} {why}')
        raise RuntimeError(f'no whole take ({why})')


FAULTS_NEW = 'F:/ADP-VoicePremade/_faults_new.jsonl'


def lock_fault(v, sn, why):
    """(owner 12-01: every fault locked so it can be retried as often as he wants) One line appended to the fault
    inbox; Tools/voice_check.py folds it into the fault list, which keeps it until a retry proves the line whole."""
    try:
        with open(FAULTS_NEW, 'a', encoding='utf-8') as f:
            f.write(json.dumps({'voice': v, 'text': sn, 'why': why, 'at': time.strftime('%Y-%m-%d %H:%M:%S')}) + '\n')
    except OSError as e:
        log(f'fault not locked ({e!r}): {v} "{sn}" {why}')


def bad_take(sn, wav, stopped, sr):
    """Why a take is broken, '' when whole: never stopped, far too long (ran on / babble) or too short (cut off) for its
    text (~14 characters a second, measured 12-01), silent, or not a number."""
    import numpy as np
    if wav is None or len(wav) == 0: return 'empty'
    if not np.all(np.isfinite(wav)): return 'NaN in the sound'
    dur, want = len(wav) / sr, len(' '.join(sn.split())) / 14.0
    if not stopped: return f'never stopped ({dur:.1f} s)'
    if dur > 2.5 * want + 2.0: return f'too long ({dur:.1f} s for ~{want:.1f} s)'
    if dur < 0.3 * want and dur < want - 0.5: return f'too short ({dur:.1f} s for ~{want:.1f} s)'
    if float(np.max(np.abs(wav))) < 0.02: return 'silent'
    return ''


def add_common_args(ap):
    ap.add_argument('--estimate', action='store_true', help='count only, make nothing')
    ap.add_argument('--out', default='F:/ADP-VoicePremade')
    ap.add_argument('--threads', type=int, default=4)
    ap.add_argument('--voices', default='', help='comma list (default: every voice but the announcer)')
    ap.add_argument('--all-voices', action='store_true', help='every line in every voice (the old way)')
    ap.add_argument('--spread', default='1', help="voices past a person's own Spread() may take (Tools/voice_roles.py): 0, 1, 2, band, all")
    ap.add_argument('--gpu', action='store_true', help='DirectML (venv-dml), CPU fallback')
    ap.add_argument('--part', default='', help='i/n: make only every n-th file starting at i (several runs side by side)')
    ap.add_argument('--decoder', default='turbo', help="turbo (the game's default, ~5x faster) or full")
    ap.add_argument('--lm', default='', help='language model variant: q4 (CPU default) or fp16 (GPU default)')


def plan(a, tagged):
    """tagged [(sentence, roles)] -> jobs [(sentence, voice)], each line in its own voices before the next line."""
    voices = [v['name'] for v in json.load(open(VOICES_JSON, encoding='utf-8'))['voices'] if v['name'] != 'ljspeech']
    if a.voices:
        voices = [v for v in a.voices.split(',') if v in voices]
    spread = int(a.spread) if a.spread.isdigit() else a.spread
    pick = (lambda roles: voices) if a.all_voices else voice_filter(voices, spread)
    jobs = [(sn, v) for sn, roles in tagged for v in pick(roles)]
    return voices, jobs


def existing(out, jobs):
    return sum(1 for sn, v in jobs if os.path.exists(os.path.join(out, v, key(sn) + '.ogg')))


def run_jobs(a, jobs, tag=''):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    if a.part:   # (12-01: the GPU idles while one run's small model works on the CPU - 3 runs side by side, own files each)
        i, n = (int(x) for x in a.part.split('/'))
        jobs = jobs[i::n]; tag = f'{tag}part {i}/{n} '
    import chatterbox_ref
    chatterbox_ref.DECODER = a.decoder
    mk = Maker(a.gpu, a.lm, a.threads, log)
    done, made, t0, mb = 0, 0, time.time(), 0.0
    log(f'{tag}start: {len(jobs)} files ({"GPU " + mk.lm if mk.gpu_off else "CPU q4"}, decoder {a.decoder}) -> {a.out}')
    for sn, v in jobs:
        done += 1
        path = os.path.join(a.out, v, key(sn) + '.ogg')
        if os.path.exists(path):
            continue
        try:
            mb += mk.make(sn, v, path) / 1048576.0
            made += 1
        except Exception as e:   # (one bad line never stops the rest)
            log(f'{tag}FAILED {v}: "{sn}": {e!r}')
            lock_fault(v, sn, f'made: {e!r}'[:200])
            continue
        if made % 20 == 0:
            el = time.time() - t0
            left = (len(jobs) - done) * el / max(made, 1)
            log(f'{tag}{done}/{len(jobs)} ({100.0 * done / len(jobs):.1f} %), {made} made this run, {mb:.1f} MB, ~{left / 3600:.1f} h left')
    # (owner 12-01: a broken line is made again) every file of this part read back and checked, files made before the
    # take check included; a broken one is deleted and made again, a missing one (FAILED above) gets one more try
    import soundfile as sf
    redo = 0
    for sn, v in jobs:
        path = os.path.join(a.out, v, key(sn) + '.ogg')
        try:
            wav, sr = sf.read(path, dtype='float32') if os.path.exists(path) else (None, 0)
            why = bad_take(sn, wav, True, sr) if wav is not None else 'missing'
        except Exception as e:
            why = f'unreadable ({e!r})'
        if not why:
            continue
        redo += 1
        try:
            if os.path.exists(path): os.remove(path)
            mb += mk.make(sn, v, path) / 1048576.0; made += 1
            log(f'{tag}RECHECK remade {v}: "{sn}" (was {why})')
        except Exception as e:
            log(f'{tag}RECHECK FAILED {v}: "{sn}" (was {why}): {e!r}')
            lock_fault(v, sn, f'recheck: {why}; {e!r}'[:200])
    log(f'{tag}finished: {done}/{len(jobs)}, {made} made this run, {redo} remade in the check, {mb:.1f} MB')


def main():
    ap = argparse.ArgumentParser()
    add_common_args(ap)
    a = ap.parse_args()
    if a.gpu and not a.estimate:
        rc = relaunch_on_gpu_python()
        if rc is not None:
            sys.exit(rc)
    tagged = tagged_lines()
    try:   # (a sentence also said as an answer to the player - left out of the second pass - gets those speakers too)
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import make_player_lines
        more = make_player_lines.player_roles()
        tagged = [(pr, sn, frozenset(roles | more.get(sn, set()))) for pr, sn, roles in tagged]
    except Exception as e:
        print('player-line roles not read:', repr(e))
    voices, jobs = plan(a, [(sn, roles) for _, sn, roles in tagged])
    secs = sum(len(sn) for sn, _ in jobs) / 14.0   # (~14 characters a second of speech; Ogg ~4 KB a second)
    have = existing(a.out, jobs)
    print(f'{len(tagged)} sentences, {len(jobs)} files in the voices that say them (every voice: {len(tagged) * len(voices)}), '
          f'{have} already made, {len(jobs) - have} to make, ~{secs / 3600:.1f} h of speech, ~{secs * 4 / 1024:.0f} MB')
    if a.estimate:
        for pr, sn, roles in tagged[:400]:
            print(pr, '+'.join(sorted(roles)), sn)
        return
    run_jobs(a, jobs)


if __name__ == '__main__':
    main()
