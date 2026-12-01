"""Which Chatterbox voices each kind of speaker can really be heard with (owner 12-01: a pre-made line is made ONLY in the
voices that can say it). A Python copy of CrewVoice.cpp VoiceFor() + Spread(), run over Data/people-roster.json:

  VoiceFor(Key, bFemale, Age, Body): accent groups by skin (no Country is ever passed): dark (>= 0.68) the African
  groups; between (>= 0.42) the Asian / Middle Eastern / Latin American groups or (3 in 10, by the key) the light ones;
  light or unknown British, North American, Oceanian, German-, French-speaking. Among those, the voices of the gender
  at the closest age band (young <= 35 < middle <= 55 < older; a voice of unknown band always fits); the key only picks
  one of them, so every one of them can be heard. Spread(): a voice heard nearby moves to the next voice of the same
  group and gender - first the same age band (SPREAD 'band', the default), only when all of those are in use any band
  (SPREAD 'all': rare, and a missing file is simply made live by the game and kept in its cache).

Roles (the people-roster roles): passenger, cabin, pilot, ground, security, fire, police; 'staff' = all but passenger;
'agent' = a gate agent (PaxGate/PaxLate: hired staff name, no body, no age -> light groups, any age, both sexes);
'all' = passenger + staff.

  python Tools/voice_roles.py            (prints the voices per role)
"""
import json, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VOICES_JSON = os.path.join(ROOT, 'Content', 'Voice', 'Chatterbox', 'voices.json')
ROSTER = os.path.join(ROOT, 'Data', 'people-roster.json')
SPREAD = 1   # (how many voices past a person's own Spread() can move them to; 'band' / 'all': every one)

LIGHT = ('British', 'North American', 'Oceanian', 'German-speaking', 'French-speaking')
MID = ('South Asian', 'Middle Eastern', 'Latin American', 'Southeast Asian', 'East Asian')
AFRICAN = ('West African', 'Southern African', 'East African')
STAFF_ROLES = ('cabin', 'pilot', 'ground', 'security', 'fire', 'police')


def people_voices():
    """Chatterbox.cpp PeopleVoices(): every voice but the announcer's ljspeech, sorted by name."""
    vs = json.load(open(VOICES_JSON, encoding='utf-8'))['voices']
    return sorted(({'name': v['name'], 'female': v['gender'] == 'F', 'band': v.get('age_band', ''),
                    'group': v.get('accent_group', '')} for v in vs if v['name'] != 'ljspeech'), key=lambda v: v['name'])


def _band_rank(b):
    return {'young': 0, 'middle': 1, 'older': 2}.get(b, -1)


def _gather(all_v, female, band, fits):
    best, best_d = [], None
    for v in all_v:
        if v['female'] != female or not fits(v):
            continue
        r = _band_rank(v['band'])
        d = 0 if band < 0 or r < 0 else abs(r - band)
        if best_d is None or d < best_d:
            best_d, best = d, []
        if d == best_d:
            best.append(v)
    return best


def _pick_set(all_v, female, age, groups, dark):
    band = -1 if age < 0 else 0 if age <= 35 else 1 if age <= 55 else 2
    can = _gather(all_v, female, band, lambda v: v['group'] in groups)
    if not can:
        can = _gather(all_v, female, band, lambda v: (v['group'] in AFRICAN) == dark)
    if not can:
        can = _gather(all_v, female, band, lambda v: True)
    return can


def mix_hash(key, salt):
    """CrewVoice.cpp MixHash(): FCrc::StrCrc32 (CRC-32 over each character as 4 little-endian bytes) ^ salt, mixed."""
    import zlib
    h = (zlib.crc32(key.encode('utf-32-le')) ^ salt) & 0xFFFFFFFF
    h ^= h >> 16; h = (h * 0x7feb352d) & 0xFFFFFFFF; h ^= h >> 15; h = (h * 0x846ca68b) & 0xFFFFFFFF; h ^= h >> 16
    return h


def base_voice(all_v, key, female, age, skin):
    """The one voice VoiceFor(key, ...) gives (before Spread), key = the person's key (a roster body name for People)."""
    pick = mix_hash(key, 0x2545F491)
    if skin >= 0.68:
        groups, dark = AFRICAN, True
    elif skin >= 0.42 and ((pick >> 24) % 10) < 7:
        groups, dark = MID, False
    else:
        groups, dark = LIGHT, False
    can = _pick_set(all_v, female, age, groups, dark)
    return can[pick % len(can)]


def spread_of(all_v, b, spread=None):
    """b and the voices Spread() moves b to: the next SPREAD voices of the same group, sex and age band after b
    (Spread walks the group in name order from b and takes the first nobody near used), or 'all'/'band' as above."""
    spread = SPREAD if spread is None else spread
    if spread == 'all' or spread == 'band':
        return {v['name'] for v in all_v if v['group'] == b['group'] and v['female'] == b['female'] and (spread == 'all' or v['band'] == b['band'])}
    grp = [v for v in all_v if v['group'] == b['group'] and v['female'] == b['female']]
    i = next(k for k, v in enumerate(grp) if v['name'] == b['name'])
    out, k = {b['name']}, 1
    while len(out) <= int(spread) and k < len(grp):
        v = grp[(i + k) % len(grp)]; k += 1
        if v['band'] == b['band']:
            out.add(v['name'])
    return out


def voices_for(all_v, female, age, skin, spread=None):
    """Every voice VoiceFor() can give a person of this sex, age and skin (skin < 0: not known), plus Spread()."""
    spread = SPREAD if spread is None else spread
    sets = []
    if skin >= 0.68:
        sets.append((AFRICAN, True))
    elif skin >= 0.42:
        sets += [(MID, False), (LIGHT, False)]
    else:
        sets.append((LIGHT, False))
    base = []
    for groups, dark in sets:
        base += _pick_set(all_v, female, age, groups, dark)
    out = {v['name'] for v in base}
    if spread in ('band', 'all'):
        for b in base:
            out |= spread_of(all_v, b, spread)
    return out


def role_voices(spread=None):
    """{role: set of voice names}. The people of the terminal (AADPPeople: NpcChat, the answers, hiring, the conduct
    scenes) speak with VoiceFor(their body name, ...): ONE voice each (+ Spread) - roles passenger, cabin, pilot,
    ground, security, fire, police, 'staff' (all but passenger), 'all'. 'latepax': a passenger of PaxLate/PaxGate
    (key = their flight id, Body = a roster passenger body: any voice of that body's groups, sex and age band), 'agent': a gate agent (light groups, any age, both sexes)."""
    all_v = people_voices()
    roster = json.load(open(ROSTER, encoding='utf-8'))
    out = {}
    for p in roster:
        b = base_voice(all_v, p['name'], bool(p['female']), int(p.get('age', -1)), float(p.get('skin', -1)))
        out.setdefault(p['role'], set()).update(spread_of(all_v, b, spread))
        if p['role'] == 'passenger':   # (PaxFlow.cpp: flight passengers are the roster's passenger bodies)
            out.setdefault('latepax', set()).update(voices_for(all_v, bool(p['female']), int(p.get('age', -1)), float(p.get('skin', -1)), spread))
    out['staff'] = set().union(*(out.get(r, set()) for r in STAFF_ROLES))
    out['agent'] = voices_for(all_v, False, -1, -1.0, spread) | voices_for(all_v, True, -1, -1.0, spread)
    out['all'] = out['staff'] | out.get('passenger', set())
    return out


def voices_of(roles, rv):
    """The voices of any of these roles (an empty or unknown role list: every voice)."""
    s = set()
    for r in roles or ():
        if r not in rv:
            return None
        s |= rv[r]
    return s or None


if __name__ == '__main__':
    n = len(people_voices())
    for sp in (0, 1, 2, 'band', 'all'):
        rv = role_voices(sp)
        print(f'spread {sp}: ' + ', '.join(f'{r} {len(v)}' for r, v in sorted(rv.items())) + f' (of {n})')
