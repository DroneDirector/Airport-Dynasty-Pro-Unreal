# The airport's people as MetaHumans (owner, 2026-11-11: bodies for the AI people - passengers, the crews, pilots -
# randomised in how they look, made in Unreal with MetaHumans; only the owner signs in, once, for Epic's cloud rig and
# textures; players never do). Each person starts from one of Epic's preset faces (MetaHuman Creator Core Data) and is
# made their own: the face's shape nudged at random, their own height and build, skin tone, freckles, eye colour, hair,
# brows, beard, and an outfit in their role's colours; then the cloud rig (joints only: crowds) and textures, and the
# optimized game build at a crowd quality. Everything from a seed, so the same list always gives the same people.
#
#   UnrealEditor-Cmd.exe AirportDynastyPro.uproject -ExecutePythonScript="<abs path>/Tools/make_metahumans.py inspect"
#       lists the presets, the wardrobe (hair, brows, beards, outfits) and their colour parameters -> Saved/MetaHumans.json
#   ... "make_metahumans.py build [count] [first]"
#       builds the people (count of them, from number first; already built ones are kept), in /Game/People
#   ... "make_metahumans.py refit [count] [first]"
#       the people already made, put right without Epic's cloud (2026-11-12: one hairstyle instead of the preset's own
#       plus ours, the body's build through the Fat measure, hair colour and grey on the one hair, beards only where
#       meant) and built again at crowd quality; a person whose body is the wrong sex is reported and left for 'build'
#       (delete their asset and Built folder first)
# AFTER ANY BUILD OR REFIT: Tools/make_people_layers.py all (the light mesh beyond 20 m is made from the person; it makes
# only those that are out of date, 3 s each; release_pc.sh stops without it)
import json
import os
import random
import re
import sys
import unreal

args = [a for a in sys.argv[1:] if not a.startswith('-')]
MODE = args[0] if args else 'inspect'
COUNT = int(args[1]) if len(args) > 1 and args[1].isdigit() else 40
FIRST = int(args[2]) if len(args) > 2 and args[2].isdigit() else 0   # (80 people: 0-79)
OUT = '/Game/People'
SAVED = os.path.join(unreal.Paths.project_saved_dir(), 'MetaHumans.json')
ar = unreal.AssetRegistryHelpers.get_asset_registry()
eal = unreal.EditorAssetLibrary
mhs = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)


def log(m):
    unreal.log('ADP_MH: ' + m)


def assets_under(path, cls=None):
    out = []
    for p in eal.list_assets(path, recursive=True, include_folder=False):
        a = unreal.load_asset(p)
        if a is not None and (cls is None or isinstance(a, cls)):
            out.append(a)
    return out


# ---- what the library holds
def inspect():
    info = {'presets': [], 'wardrobe': {}}
    # which of Epic's preset faces are women (the others men; those not sure of are left out of both)
    # (2026-11-12, read from the presets' own bodies, Saved/MetaHumanPresetBodies.json: Aoi is a man, Bo and Cameron too)
    women = ('Ada', 'Aera', 'Asha', 'Celeste', 'Etta', 'Grace', 'Jelena', 'Lani', 'Sook-ja', 'Sunita', 'Tuya', 'Vivian', 'Zuri')
    unsure = ()
    info['female'] = []
    for c in assets_under('/MetaHumanCharacter/Optional/Presets', unreal.MetaHumanCharacter):
        if c.get_name() in unsure:
            continue
        info['presets'].append(c.get_path_name())
        if c.get_name() in women:
            info['female'].append(c.get_path_name())
    for slot, path in (('Hair', 'Grooms/Bindings/Hair'), ('Eyebrows', 'Grooms/Bindings/Eyebrows'), ('Beard', 'Grooms/Bindings/Beards'),
                       ('Mustache', 'Grooms/Bindings/Mustaches'), ('Eyelashes', 'Grooms/Bindings/Eyelashes'), ('Outfits', 'Clothing')):
        items = []
        for p in eal.list_assets('/MetaHumanCharacter/Optional/' + path, recursive=True, include_folder=False):
            if os.path.basename(p).split('.')[0].startswith('WI_'):
                items.append(p.split('.')[0])
        info['wardrobe'][slot] = items
    with open(SAVED, 'w') as f:
        json.dump(info, f, indent=1)
    log('%d presets; wardrobe %s -> %s' % (len(info['presets']), {k: len(v) for k, v in info['wardrobe'].items()}, SAVED))
    return info


# ---- who works and travels at the airport (owner: as in the Babylon edition: passengers, cabin crew, pilots, ground
# crew, security, the fire crew), how many of each in a list of 40, and the colours of what they wear
ROLES = [
    # role, share, outfit colours (primary, secondary)
    ('passenger', 18, None),
    ('cabin', 6, ((0.02, 0.05, 0.16), (0.85, 0.85, 0.88))),       # navy jacket, white blouse / shirt
    ('pilot', 5, ((0.92, 0.93, 0.95), (0.02, 0.02, 0.03))),       # white shirt, black trousers
    ('ground', 5, ((0.03, 0.05, 0.12), (0.05, 0.06, 0.08))),       # navy t-shirt (the yellow vest on top), dark trousers
    ('security', 3, ((0.03, 0.03, 0.035), (0.6, 0.62, 0.66))),     # black, grey
    ('fire', 3, ((0.04, 0.05, 0.09), (0.9, 0.7, 0.05))),           # dark navy, yellow trim
]
PASSENGER_COLOURS = [(0.55, 0.08, 0.06), (0.05, 0.2, 0.45), (0.1, 0.3, 0.12), (0.7, 0.62, 0.45), (0.15, 0.15, 0.17), (0.8, 0.8, 0.78),
                     (0.45, 0.25, 0.1), (0.35, 0.05, 0.3), (0.6, 0.45, 0.05), (0.2, 0.35, 0.5)]


def role_of(i):
    n = i % 40
    for role, share, cols in ROLES:
        if n < share:
            return role, cols
        n -= share
    return 'passenger', None


BALANCE = {13: {'age': 68}, 14: {'age': 66}, 15: {'age': 71}, 16: {'age': 79}, 17: {'age': 81},
           26: {'female': True}, 38: {'female': True},
           # the second forty (owner: double everything, for hiring lots of crew): again 20 women and 20 men, old of both
           50: {'female': False}, 56: {'female': False}, 61: {'female': False}, 70: {'female': False}, 73: {'female': False},
           79: {'female': False}, 51: {'age': 78}, 52: {'age': 84}, 53: {'age': 67}}


def _legacy_person(i):
    """The first 14 (built 2026-11-11/12 before the plan below), as they were made."""
    rng = random.Random(20261111 + i * 7919)
    role, cols = role_of(i)
    female = rng.random() < (0.55 if role == 'cabin' else 0.35 if role in ('pilot', 'ground', 'fire', 'security') else 0.5)
    age = rng.choice([22, 28, 34, 41, 48, 55, 63, 72]) if role == 'passenger' else rng.choice([24, 29, 35, 42, 50, 57])
    # (owner, 2026-11-12: as many women as men, 20 and 20, and old people of both: these set it, the rest stays random)
    o = BALANCE.get(i, {})
    female = o.get('female', female); age = o.get('age', age)
    height = min(181.0, max(152.0, rng.gauss(166, 6.5))) if female else min(196.0, max(162.0, rng.gauss(179, 7)))
    build = rng.choice(['slim', 'average', 'average', 'sturdy', 'heavy'] if role == 'passenger' else ['slim', 'average', 'average', 'sturdy'])
    if not cols:
        cols = (rng.choice(PASSENGER_COLOURS), rng.choice(PASSENGER_COLOURS))
    return {
        'i': i, 'role': role, 'female': female, 'age': age, 'height': round(height, 1), 'build': build,
        'skin_u': round(rng.uniform(0.05, 0.95), 3), 'skin_v': round(rng.uniform(0.15, 0.85), 3),
        'freckles': round(max(0.0, rng.gauss(0.08, 0.12)), 3), 'eyes': rng.choice(['brown', 'brown', 'brown', 'hazel', 'blue', 'green', 'grey']),
        'hair_melanin': round(min(1.0, max(0.0, rng.gauss(0.55, 0.3))), 3), 'grey': round(max(0.0, (age - 40) / 40.0) * rng.uniform(0.4, 1.0), 3),
        'beard': (not female) and rng.random() < 0.35, 'colours': cols, 'face_seed': rng.randrange(1 << 30), 'pick': rng.randrange(1 << 30),
    }


# ---- the 120 (owner, 2026-11-12): crowd quality, 60 women and 60 men; passengers with old people of both sexes; each
# new person the game makes takes one of these and mixes hair colour, grey, skin details, clothes and accessories
LEGACY = 14
ROLE_RANGES = [('passenger', 0, 40), ('cabin', 40, 60), ('pilot', 60, 76), ('ground', 76, 92), ('security', 92, 106), ('fire', 106, 120)]
ROLE_COLS = {r: c for r, _, c in ROLES}
COUNT_ALL = 120
# ---- the extras (owner, 2026-11-12): 7 very overweight passengers (120-126, women among them: today's 'heavy' is only
# a little fuller at the waist) and 10 teenagers (127-136, 14 to 17, women among them: most shorter than adults, two of
# adult size, slim, smooth young skin, no beard, no grey, from the youngest-looking preset faces)
OBESE = (120, 127)
TEENS = (127, 137)
COUNT_ALL = 137
# ---- the police (owner, 2026-12-01): 8 officers (137-144, women and men) in the police outfit; they drive the police
# car, patrol the roads and walk security rounds in the terminal
POLICE = (137, 145)
# ---- the terminal cleaners (owner, 2026-12-01, to-do 394): 8 (145-152, women and men) in the CleanerUniform outfit,
# with the cleaning cart in the terminal; the aircraft cleaners on the ramp stay ground crew (yellow vest)
CLEANERS = (145, 153)
COUNT_ALL = 153
# ---- 50 of each airport job (owner, 2026-12-01: "for now, 50 of each"; hiring as often as he has to): every hire
# candidate is one of these faces, the same on the hire card and in the world. Women and men turn about.
MORE = [('pilot', 34), ('cabin', 30), ('ground', 34), ('security', 36), ('police', 42), ('cleaner', 42), ('fire', 36)]
MORE_RANGES = []
_n = COUNT_ALL
for _r, _c in MORE:
    MORE_RANGES.append((_r, _n, _n + _c)); _n += _c
COUNT_ALL = _n   # 407
MORE_AGES = {'pilot': (26, 60), 'cabin': (21, 55), 'police': (24, 56), 'cleaner': (20, 62)}


def _more_person(i):
    role, a, b = next(x for x in MORE_RANGES if x[1] <= i < x[2])
    rng = random.Random(20261202 + i * 7919)
    female = (i - a) % 2 == 0
    lo, hi = MORE_AGES.get(role, (21, 58))
    age = rng.randint(lo, hi)
    if role == 'cleaner': height = rng.uniform(155, 174) if female else rng.uniform(165, 188)
    elif role in ('police', 'security', 'fire'): height = rng.uniform(162, 178) if female else rng.uniform(172, 192)
    else: height = min(181.0, max(152.0, rng.gauss(166, 6.5))) if female else min(196.0, max(162.0, rng.gauss(179, 7)))
    builds = ['slim', 'average', 'average', 'sturdy', 'sturdy'] if role == 'cleaner' else ['slim', 'average', 'average', 'sturdy']
    cols = ROLE_COLS.get(role) or ((0.03, 0.05, 0.12), (0.03, 0.03, 0.035))
    return {
        'i': i, 'role': role, 'female': female, 'age': age, 'height': round(height, 1), 'build': rng.choice(builds),
        'skin_u': round(rng.uniform(0.05, 0.95), 3), 'skin_v': round(rng.uniform(0.15, 0.85), 3),
        'freckles': round(max(0.0, rng.gauss(0.08, 0.12)), 3), 'eyes': rng.choice(['brown', 'brown', 'brown', 'hazel', 'blue', 'green', 'grey']),
        'hair_melanin': round(min(1.0, max(0.0, rng.gauss(0.55, 0.3))), 3), 'grey': round(min(1.0, max(0.0, (age - 40) / 35.0) * rng.uniform(0.5, 1.0)), 3),
        'beard': (not female) and rng.random() < (0.2 if role in ('police', 'security', 'cleaner') else 0.3), 'colours': cols,
        'face_seed': rng.randrange(1 << 30), 'pick': rng.randrange(1 << 30),
    }
YOUNG_FACES = ('Aera', 'Aoi', 'Etta', 'Zuri', 'Tuya', 'Trey', 'Mateo', 'Orlando', 'Victor', 'Mikel')
# how much fuller each part of a very overweight body is (matched against the body constraints' names)
OBESE_PARTS = (('waist', 1.5), ('belly', 1.5), ('stomach', 1.5), ('hip', 1.35), ('chest', 1.3), ('bust', 1.3), ('thigh', 1.32),
               ('upper_arm', 1.3), ('forearm', 1.15), ('arm', 1.2), ('neck', 1.15), ('calf', 1.18), ('shoulder', 1.08))


def _extra_person(i):
    rng = random.Random(20261112 + i * 7919)
    teen = TEENS[0] <= i < TEENS[1]
    k = i - (TEENS[0] if teen else OBESE[0])
    female = k % 2 == 0   # women and men turn about: 4 of the 7 overweight, 5 of the 10 teenagers
    if teen:
        age = rng.randint(14, 17)
        if k in (7, 9): height = rng.uniform(168, 174) if female else rng.uniform(176, 183)   # the two of adult size
        else: height = rng.uniform(150, 166) if female else rng.uniform(152, 172)
        build = rng.choice(['slim', 'slim', 'average'])
    else:
        age = rng.choice([24, 31, 38, 45, 52, 58, 64])
        height = rng.uniform(156, 172) if female else rng.uniform(166, 184)
        build = 'obese'
    return {
        'i': i, 'role': 'passenger', 'female': female, 'age': age, 'height': round(height, 1), 'build': build, 'teen': teen,
        'skin_u': round(rng.uniform(0.05, 0.95), 3), 'skin_v': round(rng.uniform(0.15, 0.85), 3),
        'freckles': round(max(0.0, rng.gauss(0.15 if teen else 0.08, 0.12)), 3), 'eyes': rng.choice(['brown', 'brown', 'brown', 'hazel', 'blue', 'green', 'grey']),
        'hair_melanin': round(min(1.0, max(0.0, rng.gauss(0.55, 0.3))), 3), 'grey': 0.0 if teen else round(min(1.0, max(0.0, (age - 40) / 35.0) * rng.uniform(0.5, 1.0)), 3),
        'beard': (not female) and (not teen) and rng.random() < 0.35, 'colours': (rng.choice(PASSENGER_COLOURS), rng.choice(PASSENGER_COLOURS)),
        'face_seed': rng.randrange(1 << 30), 'pick': rng.randrange(1 << 30),
    }


def _police_person(i):
    cleaner = CLEANERS[0] <= i < CLEANERS[1]
    rng = random.Random(20261201 + i * 7919)
    female = (i - (CLEANERS[0] if cleaner else POLICE[0])) % 2 == (0 if cleaner else 1)
    age = rng.randint(20, 62) if cleaner else rng.randint(24, 56)
    if cleaner: height = rng.uniform(155, 174) if female else rng.uniform(165, 188)
    else: height = rng.uniform(162, 178) if female else rng.uniform(172, 192)
    return {
        'i': i, 'role': 'cleaner' if cleaner else 'police', 'female': female, 'age': age, 'height': round(height, 1),
        'build': rng.choice(['slim', 'average', 'average', 'sturdy', 'sturdy']) if cleaner else rng.choice(['slim', 'average', 'average', 'sturdy']),
        'skin_u': round(rng.uniform(0.05, 0.95), 3), 'skin_v': round(rng.uniform(0.15, 0.85), 3),
        'freckles': round(max(0.0, rng.gauss(0.08, 0.12)), 3), 'eyes': rng.choice(['brown', 'brown', 'brown', 'hazel', 'blue', 'green', 'grey']),
        'hair_melanin': round(min(1.0, max(0.0, rng.gauss(0.55, 0.3))), 3), 'grey': round(min(1.0, max(0.0, (age - 40) / 35.0) * rng.uniform(0.5, 1.0)), 3),
        'beard': (not female) and rng.random() < 0.2, 'colours': ((0.03, 0.05, 0.12), (0.03, 0.03, 0.035)),
        'face_seed': rng.randrange(1 << 30), 'pick': rng.randrange(1 << 30),
    }


def _plan():
    sex, age = {}, {}
    for role, a, b in ROLE_RANGES:
        old = [_legacy_person(i) for i in range(a, min(b, LEGACY))]
        new = list(range(max(a, LEGACY), b))
        rng = random.Random('plan-' + role)
        rng.shuffle(new)
        need_f = max(0, (b - a) // 2 - sum(1 for o in old if o['female']))
        for k, i in enumerate(new):
            sex[i] = k < need_f
        if role == 'passenger':
            old_f = max(0, 8 - sum(1 for o in old if o['female'] and o['age'] >= 65))
            old_m = max(0, 8 - sum(1 for o in old if not o['female'] and o['age'] >= 65))
            for i in new:
                if sex[i] and old_f > 0: age[i] = rng.randint(66, 79); old_f -= 1
                elif not sex[i] and old_m > 0: age[i] = rng.randint(67, 84); old_m -= 1
                else: age[i] = rng.choice([19, 23, 27, 31, 36, 42, 47, 53, 58, 62])
        else:
            lo, hi = (26, 60) if role == 'pilot' else (21, 58)
            for i in new: age[i] = rng.randint(lo, hi)
    return sex, age


_PLAN = None

# ---- the owner's own character (2026-11-12): a man, built at a closer quality than the crowd (strand hair comes later
# as an option); his face can be changed later by building him again from another preset (4 min)
def player_spec():
    rng = random.Random(777)
    return {
        'i': 900, 'role': 'player', 'female': False, 'age': 38, 'height': 183.0, 'build': 'average',
        # light European skin (owner, 2026-11-12: Caucasian, like him), short dark hair, no beard
        'skin_u': 0.08, 'skin_v': 0.4, 'freckles': 0.0, 'eyes': 'blue', 'hair_melanin': 0.75, 'grey': 0.05,
        'beard': False, 'colours': ((0.08, 0.09, 0.12), (0.9, 0.9, 0.92)), 'face_seed': rng.randrange(1 << 30), 'pick': rng.randrange(1 << 30),
        'preset': 'Cameron', 'quality': 'MEDIUM', 'hair': 'WI_Hair_S_SideSweptFringe',
    }


def person(i):
    """Everything about person i, decided from the seed."""
    global _PLAN
    if i < LEGACY:
        return _legacy_person(i)
    if i >= MORE_RANGES[0][1]:
        return _more_person(i)
    if POLICE[0] <= i < CLEANERS[1]:
        return _police_person(i)   # (the police and the terminal cleaners)
    if i >= OBESE[0]:
        return _extra_person(i)
    if _PLAN is None:
        _PLAN = _plan()
    rng = random.Random(20261112 + i * 7919)
    role = next(r for r, a, b in ROLE_RANGES if a <= i < b)
    cols = ROLE_COLS[role]
    female, age = _PLAN[0][i], _PLAN[1][i]
    height = min(181.0, max(152.0, rng.gauss(166 - max(0, age - 65) * 0.15, 6.5))) if female else min(196.0, max(162.0, rng.gauss(179 - max(0, age - 65) * 0.15, 7)))
    build = rng.choice(['slim', 'average', 'average', 'sturdy', 'heavy'] if role == 'passenger' else ['slim', 'average', 'average', 'sturdy'])
    if not cols:
        cols = (rng.choice(PASSENGER_COLOURS), rng.choice(PASSENGER_COLOURS))
    return {
        'i': i, 'role': role, 'female': female, 'age': age, 'height': round(height, 1), 'build': build,
        'skin_u': round(rng.uniform(0.05, 0.95), 3), 'skin_v': round(rng.uniform(0.15, 0.85), 3),
        'freckles': round(max(0.0, rng.gauss(0.08, 0.12)), 3), 'eyes': rng.choice(['brown', 'brown', 'brown', 'hazel', 'blue', 'green', 'grey']),
        'hair_melanin': round(min(1.0, max(0.0, rng.gauss(0.55, 0.3))), 3), 'grey': round(min(1.0, max(0.0, (age - 40) / 35.0) * rng.uniform(0.5, 1.0)), 3),
        'beard': (not female) and rng.random() < 0.35, 'colours': cols, 'face_seed': rng.randrange(1 << 30), 'pick': rng.randrange(1 << 30),
    }


# ---- the body's build: the parametric body's own measures (Saved/MetaHumanPresetBodies.json lists them all):
# 'Fat' (-2.75 .. 2.75) is the one that makes a person slim or heavy; the waist and hips go with it for the very
# overweight; teenagers a little less muscular; the height as asked
FAT = {'slim': -1.0, 'average': 0.2, 'sturdy': 1.2, 'heavy': 2.2, 'obese': 2.75}   # (2026-11-12 test: 1.5 still looked slim, 2.6 clearly heavy)


def body_shape(ch, cons, spec):
    if 'height' in cons:
        cons['height'].is_active = True; cons['height'].target_measurement = spec['height']
    if 'fat' in cons:
        cons['fat'].is_active = True; cons['fat'].target_measurement = FAT[spec['build']]
    if spec['build'] == 'obese':
        for key, f in (('waist', 1.3), ('hip', 1.18), ('high_hip', 1.25), ('chest', 1.15), ('thigh', 1.2), ('neck', 1.1)):
            if key in cons:
                cons[key].is_active = True; cons[key].target_measurement = cons[key].target_measurement * f
    if spec.get('teen') and 'muscularity' in cons:
        cons['muscularity'].is_active = True; cons['muscularity'].target_measurement = -0.8
    mhs.set_body_constraints(ch, list(cons.values()))
    mhs.commit_body_state(ch)


def masc_fem(ch):
    """The body's own Masculine/Feminine measure (above 0 a woman's body)."""
    for c in mhs.get_body_constraints(ch):
        if str(c.name).lower().startswith('masculine'):
            return float(c.target_measurement)
    return 0.0


# ---- proportions (to-do 402, 12-04): the head in the real range for the person's height, sex and age, and the person as
# tall as planned. The parametric body's height did not carry the face with it: short people kept the preset's adult
# head (MH_130, 158 cm: 6.3 heads tall) and some stood up to 12 cm taller than planned. Now measured on the meshes being
# edited and set with the Creator's own controls: the Height measure (corrected by what came out) and the face's Head
# Scale (Face > Head Parameters; the neck is blended into the body by Epic's body-blend mask; a rigged face is unrigged
# for it and auto-rigged again, as the Creator itself requires). Only heads outside the range are touched.
# Real head length (vertex to chin) at the average height: men 23.2 cm at 176, women 21.8 at 163, +0.5 mm per cm of
# height (short people have relatively bigger heads); teenagers' heads are nearly adult (+0.6 % a year under 18).
# HEAD_PROBE_OFFSET: this probe's chin point lies under the soft chin, ~0.8 cm below the bony chin (probes of 114 people).
HEAD_REAL = {False: (23.2, 176.0), True: (21.8, 163.0)}
HEAD_SLOPE, HEAD_PROBE_OFFSET, HEAD_RANGE, HEAD_AIM = 0.05, 0.8, 0.045, 0.015   # range: about one standard deviation (1.1 cm)


def head_length(v):
    """(top of the head z, head length top to chin) of face-mesh vertices [[x, y, z], ..] (x across, y forward, z up):
    the chin is where the face's middle line, below the chin's most forward point, falls 2 cm back."""
    top = max(p[2] for p in v)
    mid = [p for p in v if abs(p[0]) < 0.8]
    def front(z):
        ys = [p[1] for p in mid if z - 0.5 <= p[2] < z]
        return max(ys) if ys else None
    tips = [y for y in (front(top - 20 - 0.5 * k) for k in range(13)) if y is not None]
    if not tips:
        return top, None
    tip, z = max(tips), top - 20.0
    while z > top - 36:
        y = front(z)
        if y is None or y < tip - 2.0:
            return top, round(top - z + 0.25, 2)
        z -= 0.25
    return top, None


def head_target(spec):
    mean, at = HEAD_REAL[bool(spec['female'])]
    t = mean + HEAD_SLOPE * (spec['height'] - at)
    if spec['age'] < 18:
        t *= 1.0 + 0.006 * (18 - spec['age'])
    return t + HEAD_PROBE_OFFSET


def mesh_vertices(mesh):
    s = unreal.ADPClothTools.dump_mesh_lod0(mesh) if mesh else ''
    return json.loads(s)['v'] if s else None


def measure_edited(ch):
    """(height feet to top of head, head length) of the character being edited, or (None, None)."""
    face = mesh_vertices(unreal.ADPMetaHumanTools.edited_mesh(ch, True))
    body = mesh_vertices(unreal.ADPMetaHumanTools.edited_mesh(ch, False))
    if not face or not body:
        return None, None
    top, hl = head_length(face)
    return top - min(p[2] for p in body), hl


def proportion_line(name, spec, height, hl):
    t = head_target(spec)
    lo, hi = spec['height'] / (t * (1 + HEAD_RANGE)), spec['height'] / (t * (1 - HEAD_RANGE))
    if height is None or not hl:
        return 'WARN %s proportions: not measured' % name
    ratio = height / hl
    ok = lo <= ratio <= hi and abs(height - spec['height']) <= 1.5
    return '%s %s proportions: %.1f cm (planned %.0f), head %.1f cm, %.2f heads tall (real %.2f-%.2f), head scale %.3f' % (
        'OK' if ok else 'WARN', name, height, spec['height'], hl, ratio, lo, hi, spec.get('_head_scale', 1.0))


def fit_proportions(ch, cons, spec, name):
    """Height and head into the real range (see above). True when the face rig was removed (auto-rig again)."""
    rerig = False
    t = head_target(spec)
    h0, hl0 = measure_edited(ch)
    if h0 is not None and hl0:
        log('%s proportions before: %.1f cm (planned %.0f), head %.1f cm (%.2f heads), head scale %.3f' % (name, h0, spec['height'], hl0, h0 / hl0, unreal.ADPMetaHumanTools.get_head_scale(ch)))
    for _ in range(3):
        height, hl = measure_edited(ch)
        if height is None or not hl:
            log('WARN %s proportions: the edited meshes could not be measured; left as they are' % name)
            return rerig
        changed = False
        if abs(height - spec['height']) > 1.0 and 'height' in cons:
            c = cons['height']
            c.is_active = True; c.target_measurement = c.target_measurement + (spec['height'] - height)
            mhs.set_body_constraints(ch, list(cons.values())); mhs.commit_body_state(ch)
            changed = True
        if not (t * (1 - HEAD_RANGE) <= hl <= t * (1 + HEAD_RANGE)):
            now = unreal.ADPMetaHumanTools.get_head_scale(ch)
            want = now * min(max(hl, t * (1 - HEAD_AIM)), t * (1 + HEAD_AIM)) / hl
            r = unreal.ADPMetaHumanTools.set_head_scale(ch, want)
            if r == 0:
                log('WARN %s proportions: head scale could not be set' % name)
            else:
                rerig = rerig or r == 2
                changed = changed or abs(unreal.ADPMetaHumanTools.get_head_scale(ch) - now) > 1e-3
        if not changed:
            break
    spec['_head_scale'] = unreal.ADPMetaHumanTools.get_head_scale(ch)
    height, hl = measure_edited(ch)
    log(proportion_line(name, spec, height, hl))
    return rerig


def check_built(name, spec):
    """After the build: the built face measured again (feet on z 0), logged with OK or WARN."""
    face = mesh_vertices(unreal.load_asset('%s/Built/%s/Face/SKM_%s_FaceMesh' % (OUT, name, name)))
    if not face:
        log('WARN %s built proportions: no built face mesh to measure' % name); return
    top, hl = head_length(face)
    log(proportion_line(name + ' (built)', spec, top, hl))


# ---- what each role wears (owner, 2026-12-01: his Fab MetaHuman outfits, unpacked by Tools/unpack_mhpkg.py into
# Content/Outfits and Content/outfit_67). Each list is one choice per person; a role not listed keeps Epic's default
# garment until its clothes arrive (pilots: the Business Casual outfit; ground crew incl. cleaners and gate agents:
# their own clothes with the LevelUp yellow vest on top). Nobody else wears another role's uniform. Taxi and bus
# drivers are drawn from the passengers.
DEFAULT_GARMENT = '/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment'
JEANS = '/Game/Outfits/Jeans/WI_OA_Jeans'   # coloured as the role's dark trousers
ROLE_OUTFITS = {
    'cabin': ['/Game/Outfits/DW_Vest_Tie_Outfit/WI_DW_Vest_Tie_Outfit'],     # white shirt, dark waistcoat, tie, trousers
    'police': ['/Game/outfit_67/WI_OA_outfit_67'],
    'cleaner': ['/Game/Outfits/CleanerUniform/WI_RelaxedHoodie'],              # (the CleanerUniform's wardrobe item)
    'security': ['/Game/outfit_67_Security/WI_OA_outfit_67'],                 # a copy of the police outfit, his to change
    'passenger': ['/Game/Outfits/techwearOutfit/WI_OA_techwearOutfit'],
    # (owner, 2026-12-01: pilots in Fab's Business Casual Outfit, shoes included; ground crew in the work clothes with
    # boots and LevelUp's yellow vest on top). A tuple = items worn together in the Outfits slot (it takes several).
    # (owner 12-03: pilots in a COPY of it, /Game/Outfits/PilotOutfit, trousers black - Tools/pilot_uniform_unreal.py; the
    #  epaulettes, tie, wings, badge and ID card are separate parts the game puts on their bones: PilotKit.cpp, no rebuild)
    'pilot': ['/Game/Outfits/PilotOutfit/WI_OA_PilotOutfit'],
    # (owner 12-02, no clothing glitches: a person wears ONLY the clothes he assigned, nothing under them; the MetaHuman
    #  default t-shirt + shorts only for a role he has given no clothes. Ground: his boots and yellow vest, no shirt or
    #  trousers for now (he changes it later). Fire: nothing assigned yet -> the default garment alone)
    # (owner 12-04: ground crew in a dark navy t-shirt, BLACK jeans, their boots and the yellow vest. The shirt + black
    #  trousers are /Game/Outfits/GroundOutfit, a copy of the pilots' PilotOutfit (Tools/ground_outfit_unreal.py: shirt
    #  navy, trousers the pilots' black; PilotOutfit untouched). Its shoes are not drawn (the boots are worn): after_build
    #  gives their slot M_ADP_NoShoes. The vest is drawn with M_ADP_HiVisVest, its own yellow textures.)
    'ground': [('/Game/Outfits/GroundOutfit/WI_OA_GroundOutfit', '/Game/Outfits/Boots/WI_OA_Boots', '/Game/Outfits/V-Y/WI_V-Y')],
    'fire': [('/Game/Outfits/FireFighter_Cloth/WI_FireFighter_Cloth',)],   # (owner's own firefighter outfit 12-02, nothing under it)
}


# ---- skin under a uniform removed at build time (hidden-face maps on the outfit's editor pipeline; black = removed,
# grey = pulled in under the cloth's edge). Owner 12-02: the skin of MH_044 (a woman) came through the waistcoat. Its
# BODY was already cut away under the shirt + waistcoat (Tools/outfit_body_masks.py), but the HEAD mesh carries the
# neck and the top of the chest and shoulders down to the collarbones, and the cabin outfit had no head map: that skin
# stayed under the collar and the top of the waistcoat and came out through it (68 points, up to ~2 cm). The head map
# is drawn from the built person's meshes by Tools/cabin_head_mask.py (head UVs are the same for every MetaHuman).
OUTFIT_MASKS = {
    '/Game/Outfits/DW_Vest_Tie_Outfit/WI_DW_Vest_Tie_Outfit': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_CabinHeadMask.png', '/Game/Outfits/DW_Vest_Tie_Outfit/DW_Vest_Tie_Outfit/Textures/T_ADP_CabinHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_CabinBodyMask.png', '/Game/Outfits/DW_Vest_Tie_Outfit/DW_Vest_Tie_Outfit/Textures/T_ADP_CabinBodyMask', 0.0),
    },
    # passengers' techwear (12-02: skin came through the yellow top at the collar, neck and wrists): drawn from MH_009's
    # full meshes by Tools/outfit_skin_probe.py + Tools/outfit_skin_mask.py, pixel for pixel the way Unreal tests a
    # triangle (all pixels it touches must be black); the body map keeps the outfit's own techwear_Body_Mask under it
    '/Game/Outfits/techwearOutfit/WI_OA_techwearOutfit': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_TechwearHeadMask.png', '/Game/Outfits/techwearOutfit/Textures/T_ADP_TechwearHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_TechwearBodyMask.png', '/Game/Outfits/techwearOutfit/Textures/T_ADP_TechwearBodyMask', 0.0),
    },
    # security's outfit_67 copy (12-03: MH_105's forehead came through the cap, 13 points): drawn from MH_105's full
    # meshes + --fit; the head map also takes the scalp under the cap
    '/Game/outfit_67_Security/WI_OA_outfit_67': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_SecurityHeadMask.png', '/Game/outfit_67_Security/Textures/T_ADP_SecurityHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_SecurityBodyMask.png', '/Game/outfit_67_Security/Textures/T_ADP_SecurityBodyMask', 0.0),
    },
    # 12-03 (owner: missing masks are made without asking): ground (ankles through the boot tops, 78-91 points), police
    # (neck, 19), cleaners (neck + MH_152's torso through the hoodie, up to 1353), fire (the whole body through the suit,
    # up to 9150). Drawn from the hair group's probes + --fit; outfits with their own body map keep its removal (the
    # cut person's missing triangles painted black again, Tools/outfit_skin_mask.py --keep-removed)
    '/Game/Outfits/Boots/WI_OA_Boots': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_GroundHeadMask.png', '/Game/Outfits/Boots/Textures/T_ADP_GroundHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_GroundBodyMask.png', '/Game/Outfits/Boots/Textures/T_ADP_GroundBodyMask', 0.0),
    },
    '/Game/outfit_67/WI_OA_outfit_67': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_PoliceHeadMask.png', '/Game/outfit_67/Textures/T_ADP_PoliceHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_PoliceBodyMask.png', '/Game/outfit_67/Textures/T_ADP_PoliceBodyMask', 0.0),
    },
    '/Game/Outfits/CleanerUniform/WI_RelaxedHoodie': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_CleanerHeadMask.png', '/Game/Outfits/CleanerUniform/Textures/T_ADP_CleanerHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_CleanerBodyMask.png', '/Game/Outfits/CleanerUniform/Textures/T_ADP_CleanerBodyMask', 0.0),
    },
    '/Game/Outfits/FireFighter_Cloth/WI_FireFighter_Cloth': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_FireHeadMask.png', '/Game/Outfits/FireFighter_Cloth/Textures/T_ADP_FireHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_FireBodyMask.png', '/Game/Outfits/FireFighter_Cloth/Textures/T_ADP_FireBodyMask', 0.0),
    },
    # pilots' Business Casual (12-03: 64-180 skin points through it at the collar, body and shoe soles - it had no maps):
    # drawn from all 16 pilots' full meshes and merged (darkest wins), then fitted with Tools/outfit_skin_mask.py --fit
    # the pilots' copy of it (12-03): its own maps, at first the same pictures (Art/Outfits/T_ADP_Pilot*Mask.png)
    '/Game/Outfits/PilotOutfit/WI_OA_PilotOutfit': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_PilotHeadMask.png', '/Game/Outfits/PilotOutfit/Textures/T_ADP_PilotHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_PilotBodyMask.png', '/Game/Outfits/PilotOutfit/Textures/T_ADP_PilotBodyMask', 2.0),   # (12-04: kept skin at the open V and cuffs pulled in under the cloth edge, Tools/outfit_skin_mask.py --open-edge)
    },
    # the ground crew's copy (12-04): the pilots' maps (same shirt and trousers), copied with the outfit into its Textures
    # (12-04 evening: own maps T_ADP_GroundShirt*, started as copies of the pilots' and opened only at the wrists and the
    #  neck V for the ground crew - skin_hole_check.py --fix --box; the pilots' maps stay as the owner left them)
    '/Game/Outfits/GroundOutfit/WI_OA_GroundOutfit': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_GroundShirtHeadMask.png', '/Game/Outfits/GroundOutfit/Textures/T_ADP_GroundShirtHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_GroundShirtBodyMask.png', '/Game/Outfits/GroundOutfit/Textures/T_ADP_GroundShirtBodyMask', 2.0),
    },
    '/Game/Outfits/BusinessCasualOutfit/WI_OA_BusinessCasualOutfit': {
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_BusinessCasualHeadMask.png', '/Game/Outfits/BusinessCasualOutfit/Textures/T_ADP_BusinessCasualHeadMask', 2.0),
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_BusinessCasualBodyMask.png', '/Game/Outfits/BusinessCasualOutfit/Textures/T_ADP_BusinessCasualBodyMask', 0.0),
    },
}

# 12-04 women's variants (one map per outfit is shared by everyone wearing it; the wardrobe item carries ONE map, so the
# right one is set on the item before each person is built). The pilots' body map from e206017b keeps the skin at the
# V-neck tip (measured on MH_060, a man); on a woman that UV spot lies under the closed shirt below the collar V and came
# through it in a ~4 cm wedge (MH_069). T_ADP_PilotBodyMaskF = the pilot map with e206017b's 66 V-tip pixels back to
# their earlier values (7d094e61's forearm / rib changes kept); T_ADP_PilotHeadMaskF = the head map with e206017b's 27
# V-tip pixels (z < 140 cm) back as well (its ear fix kept). Men keep T_ADP_PilotBodyMask / HeadMask unchanged.
OUTFIT_MASKS_FEMALE = {
    '/Game/Outfits/PilotOutfit/WI_OA_PilotOutfit': {
        # (owner 12-04 14:00: on Eva the pulled-in skin gave thin forearms below the sleeves and a skin gap behind the
        # button placket - "they weren't like that original". Women go back to the maps they wore before 12-04: the
        # Business Casual ones, read sRGB as fitted, body pull-in 0. The F pictures stay in Art/ for reference.)
        # (the head stays on the women's pilot map: the old Business Casual head map stretched the neck skin into streaks
        #  under the chin on MH_069, 13:14 picture; only the BODY goes back - normal arms, no pull-in)
        'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_PilotHeadMaskF.png', '/Game/Outfits/PilotOutfit/Textures/T_ADP_PilotHeadMaskF', 0.0),   # owner 15:55: nothing on the face is pulled in
        # (15:30: owner wants the arm hidden INSIDE the sleeve. W = that Business Casual body map read linear, plus a grey
        #  band (77) on the forearm skin under the rolled cuff, pulled in 1 cm so the arm sits inside the sleeve; nothing else
        #  pulled. Head F: 8 chin pixels freed 15:30 - the chin skin had been pulled in 2 cm, the notch under her jaw.)
        'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_PilotBodyMaskW.png', '/Game/Outfits/PilotOutfit/Textures/T_ADP_PilotBodyMaskW', 0.0),   # 15:55: arm skin not pulled in; the CUFF is brought onto the forearm (after_build, tuck_cuffs)
    },
}
OUTFIT_MASKS_FEMALE['/Game/Outfits/GroundOutfit/WI_OA_GroundOutfit'] = {   # (12-04: the women pilots' maps, same shirt)
    'HeadHiddenFaceMapTexture': ('Art/Outfits/T_ADP_GroundShirtHeadMaskF.png', '/Game/Outfits/GroundOutfit/Textures/T_ADP_GroundShirtHeadMaskF', 0.0),
    'BodyHiddenFaceMapTexture': ('Art/Outfits/T_ADP_GroundShirtBodyMaskW.png', '/Game/Outfits/GroundOutfit/Textures/T_ADP_GroundShirtBodyMaskW', 0.0),
}
_MASK_FEMALE = [False]   # the sex the outfits' maps were last set for (dress()), read again by strip_head_skin() after the build


def mask_set(item_path, female):
    want = OUTFIT_MASKS.get(item_path, {})
    if female and item_path in OUTFIT_MASKS_FEMALE:
        want = dict(want, **OUTFIT_MASKS_FEMALE[item_path])
    return want


def outfit_masks(item_path, female=False):
    """The outfit's head and body hidden-face maps set (texture imported once from Art/), before the person is built.
    female: a woman's variant of a map (OUTFIT_MASKS_FEMALE) replaces the shared one where there is one."""
    want = mask_set(item_path, female)
    if not want: return
    wi = unreal.load_asset(item_path)
    p = wi.get_editor_property('pipeline') if wi else None
    if p is None:
        log('%s: no pipeline, masks not set' % item_path); return
    ep = p.get_editor_property('editor_pipeline')
    if ep is None:
        ep = unreal.new_object(unreal.MetaHumanOutfitEditorPipeline, outer=p); p.set_editor_property('editor_pipeline', ep)
    changed = False
    for prop, (png, tex, shrink) in want.items():
        src = os.path.join(unreal.Paths.project_dir(), png)
        upk = os.path.join(unreal.Paths.project_content_dir(), tex[len('/Game/'):] + '.uasset')
        if not eal.does_asset_exist(tex) or (os.path.exists(upk) and os.path.getmtime(src) > os.path.getmtime(upk)):   # (a redrawn map is re-imported)
            t = unreal.AssetImportTask()
            t.filename = os.path.join(unreal.Paths.project_dir(), png)
            t.destination_path = tex.rsplit('/', 1)[0]; t.destination_name = tex.rsplit('/', 1)[1]
            t.automated = True; t.save = True; t.replace_existing = True
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        texture = unreal.load_asset(tex)
        if texture is None:
            unreal.log_error('ADP_MH: mask %s could not be imported' % tex); continue
        # 12-04: the removal reads the map through Texture.Source in the texture's own gamma (GetOnePixelLinear .R).
        # A PNG imports as sRGB, so grey 40/77 was read as 0.021/0.074 linear - under the 0.1 cut-off - and every grey
        # 'keep / shrink' pixel was cut like black (the pilot's stepped neck edge, the holes that never closed).
        # The maps are drawn as linear values (Tools/outfit_skin_mask.py): read them linear. (Owner 12-04: pilots only for
        # now - the other outfits' maps were fitted to the sRGB reading and stay exactly as they are.)
        if ('/PilotOutfit/' in tex or '/GroundOutfit/' in tex) and texture.get_editor_property('srgb'):
            texture.set_editor_property('srgb', False)
            eal.save_loaded_asset(texture, False)
            log('%s: read as linear (sRGB off)' % texture.get_name())
        new = '(Texture="%s",Settings=(MaxCullValue=0.100000,MinKeepValue=0.900000,MaxShrinkDistance=%f))' % (texture.get_path_name(), shrink)
        cur = unreal.ADPClothTools.get_property_text(ep, prop)
        if texture.get_name() in cur and ('MaxShrinkDistance=%f' % shrink) in cur:
            continue
        got = unreal.ADPClothTools.set_property_from_text(ep, prop, new)
        log('%s %s: %s' % (item_path.rsplit('/', 1)[1], prop, got or 'NOT SET'))
        changed = changed or bool(got)
    if changed:
        eal.save_loaded_asset(wi, False)


# ---- the wardrobe: one item in a slot (the preset's own replaced, never added to), or the slot emptied
def wear_one(ch, slot, item_path, rng=None):
    if item_path is None:
        try:
            ch.internal_collection.default_instance.set_single_slot_selection(slot_name=slot, item_key=unreal.MetaHumanPaletteItemKey())
        except Exception as e:
            log('%s: could not empty the %s slot: %s' % (ch.get_name(), slot, e))
        return None
    wi = unreal.load_asset(item_path)
    key = ch.internal_collection.try_add_item_from_wardrobe_item(slot, wi)
    ch.internal_collection.default_instance.set_single_slot_selection(slot_name=slot, item_key=key)
    return key


PAX_GREY_MAX, PAX_MELANIN_MIN = 0.55, 0.15
# (owner 12-02) people of African descent wear African-style hair - coils, afro, fades, waves, cornrows, braids - never
# long straight hair, in dark brown to black; some women with a big afro a lighter brown. Who: the darkest skin tones
# (MetaHuman skin u: 0.86-0.9 read as the darkest outdoors, MH_093, MH_002), or a face preset of African descent with
# medium-dark skin (a light skin on those faces does not read as African)
AFRO_SKIN_U = 0.7
AFRO_FACES = ('Ada', 'Isaiah', 'Kelvin', 'Omari', 'Zuri', 'Trey', 'Etta')
AFRO_MEN = ('360waves', 'afrofade', 's_coil', 'coilbuzzcut', 'curlyfade', 'cornrows', 'twistedbraids', 'buzzcut', 'afrocurly', 'baldingstubble')
AFRO_WOMEN = ('afrocurly', 'bobcurly', 'twistedbraids', 'cornrows', 's_coil', 'updobraids', 'afrofade', 'coilbuzzcut', 'updobuns')


def african(spec):
    return spec['skin_u'] >= AFRO_SKIN_U or (spec['skin_u'] >= 0.55 and spec.get('_face') in AFRO_FACES)

def dress(ch, spec, info, rng):
    """Hair, brows, beard (or none), the outfit: one of each, in this person's colours."""
    # (owner 12-02: no passenger with all-white hair, it doesn't look good: grey only part of the way, and no near-white
    #  platinum either; brows and beard follow the same values)
    if spec.get('role') == 'passenger':
        spec = dict(spec, grey=min(spec['grey'], PAX_GREY_MAX), hair_melanin=max(spec['hair_melanin'], PAX_MELANIN_MIN))
    def pick(slot, keyword_ok=None):
        items = [p for p in info['wardrobe'].get(slot, []) if keyword_ok is None or keyword_ok(p.lower())]
        return items[rng.randrange(len(items))] if items else None
    # (12-03: men no longer get bobs, pixies, ponytails, buns or updos - MH_148 wore a woman's bob and several men read
    #  as women in the 12-02 pictures; long hair stays a rare one in ten, loose only)
    WOMENS = ('bob', 'pixie', 'ponytail', 'updo', 'buns', 'sweptup', 'pulledback')
    long_ok = (lambda p: True) if spec['female'] else (lambda p: not any(k in p for k in WOMENS) and ('_l_' not in p or rng.random() < 0.1))
    # under a uniform cap (police, security): men short hair only, women tied up or short (real service rule; long or
    # bob hair stuck out under the cap of MH_137 in the 12-01 pictures). Apron crew too (owner 12-02): the radio headset's
    # band crosses the head, and long hair is tied up near engines and propellers (real ramp safety rule)
    if spec['role'] in ('police', 'security', 'ground'):
        capped = ('_s_', 'lowponytail', 'pulledback', 'updo', 'sweptup') if spec['female'] else ('_s_',)
        long_ok = lambda p: any(k in p for k in capped) and not any(k in p for k in ('bob', 'pixie', 'cornrows', 'ponytail', 'updo')) if not spec['female'] else any(k in p for k in capped) and 'bob' not in p
    # airline grooming rules (cabin crew and pilots, real uniform standards; MH_051 had a mohawk in the 12-01 pictures):
    # long hair always tied up (bun, updo, low ponytail, pulled back) or a neat short bob / pixie; men short and neat;
    # no mohawk, no messy cuts; beards only short and trimmed, moustaches only short and neat
    groomed = spec['role'] in ('cabin', 'pilot')
    beard_ok = None
    if groomed:
        if spec['female']:
            tidy = ('updo', 'buns', 'pulledback', 'lowponytail', 'sweptup', 'pixie', 's_boblayered', 'm_bobslick', 'm_bobstraight')
            long_ok = lambda p: any(k in p for k in tidy)
        else:
            neat = ('360waves', 'afrofade', 'baldingstubble', 'brushcut', 'buzzcut', 's_casual', 's_clean', 's_coil',
                    'curlyfade', 's_sidesweptfringe', 'slickback')
            long_ok = lambda p: any(k in p for k in neat)
        beard_ok = lambda p: any(k in p for k in ('beard_s_full', 'beard_s_stubble'))
    afro = african(spec) and not spec.get('hair')
    if afro:
        styles = AFRO_WOMEN if spec['female'] else AFRO_MEN
        is_afro = lambda p: any(k in p for k in styles)
        role_ok = long_ok
        both = [p for p in info['wardrobe'].get('Hair', []) if is_afro(p.lower()) and role_ok(p.lower())]
        long_ok = (lambda p: is_afro(p) and role_ok(p)) if both else is_afro   # (the role's rule as well where one fits)
    hair_path = next((p for p in info['wardrobe'].get('Hair', []) if p.endswith('/' + spec['hair'])), None) if spec.get('hair') else pick('Hair', long_ok)
    if afro:
        ar = random.Random(spec['pick'] ^ 0xAF20)
        mel = ar.uniform(0.78, 1.0)   # dark brown to black
        if spec['female'] and hair_path and 'afrocurly' in hair_path.lower() and ar.random() < 0.35:
            mel = ar.uniform(0.5, 0.62)   # a big afro in a lighter brown
        spec = dict(spec, hair_melanin=round(mel, 3))
        log('%s: African-style hair %s, melanin %.2f' % (ch.get_name(), os.path.basename(hair_path or '-'), mel))
    hair = wear_one(ch, 'Hair', hair_path)
    brows = wear_one(ch, 'Eyebrows', next((p for p in info['wardrobe'].get('Eyebrows', []) if p.endswith('/' + spec['brows'])), None) if spec.get('brows') else pick('Eyebrows'))
    beard = wear_one(ch, 'Beard', pick('Beard', beard_ok) if spec['beard'] else None)
    # the moustache (owner, 2026-11-13: moustaches too): its own slot in Epic's wardrobe, always emptied before. Drawn
    # from the person's own 'pick' seed, not the plan's random stream, so everyone's face and looks stay as built: half
    # the bearded men add one, about one in eight clean-shaven men wears a moustache alone; a spec may say outright
    mr = random.Random(spec['pick'] ^ 0x6D757374)
    tash = spec.get('mustache')
    if tash is None:
        tash = (not spec['female']) and spec.get('age', 30) >= 18 and mr.random() < (0.5 if spec['beard'] else 0.12)
    tashes = info['wardrobe'].get('Mustache', [])
    if groomed:
        tashes = [p for p in tashes if any(k in p.lower() for k in ('mustache_s_full', 'mustache_s_pencilthin', 'mustache_s_stubble'))]
    if isinstance(tash, str):
        tash = next((p for p in tashes if p.endswith('/' + tash)), None)
    elif tash:
        tash = tashes[mr.randrange(len(tashes))] if tashes else None
    mustache = wear_one(ch, 'Mustache', tash or None)
    wear_role = spec.get('outfit_role') or spec.get('role')   # (a civilian copy: the work role's hair rules, the passengers' clothes)
    own = ROLE_OUTFITS.get(wear_role)
    if own:
        own = [p for p in own if all(eal.does_asset_exist(q) for q in (p if isinstance(p, tuple) else (p,)))]
        if not own: log('%s: no outfit of the %s role found (%s)' % (ch.get_name(), wear_role, ROLE_OUTFITS[wear_role]))
    chosen = own[rng.randrange(len(own))] if own else pick('Outfits')
    layers = chosen if isinstance(chosen, tuple) else (chosen,)
    _MASK_FEMALE[0] = bool(spec['female'])
    for item in layers: outfit_masks(item, _MASK_FEMALE[0])   # (skin under the uniform removed: set on the item before it is worn)
    outfit = wear_one(ch, 'Outfits', layers[0])
    trousers = None
    for extra in layers[1:]:   # trousers, boots, vest: added on top in the same slot
        key = ch.internal_collection.try_add_item_from_wardrobe_item('Outfits', unreal.load_asset(extra))
        sel = unreal.MetaHumanPipelineSlotSelection(); sel.slot_name = 'Outfits'; sel.selected_item = key
        if not ch.internal_collection.default_instance.try_add_slot_selection(sel):
            log('%s: could not add %s on top' % (ch.get_name(), extra))
        if extra == JEANS: trousers = key
    mhs.assemble_for_preview(character=ch)
    def params(key):
        return ch.internal_collection.default_instance.get_instance_parameters(item_path=unreal.MetaHumanPaletteItemPath(item_key=key)) if key else []
    for p in list(params(beard)) + list(params(mustache)):               # facial hair in the same colour and grey as the hair
        if p.name == 'Melanin': p.set_float(value=spec['hair_melanin'])
        if p.name in ('Greyness', 'Grayness', 'GreyAmount'): p.set_float(value=spec['grey'])
    for p in params(brows):   # brows always the hair's colour and grey (12-01 pictures: blond brows under dark hair)
        if p.name == 'Melanin': p.set_float(value=spec['hair_melanin'])
        if p.name in ('Greyness', 'Grayness', 'GreyAmount'): p.set_float(value=spec['grey'])
    for p in params(hair):
        if p.name == 'Melanin': p.set_float(value=spec['hair_melanin'])
        if p.name in ('Greyness', 'Grayness', 'GreyAmount'): p.set_float(value=spec['grey'])
    prim, sec = spec['colours']
    _WORN[ch.get_name()] = (wear_role, spec['colours'], layers)   # (read by after_build)
    if spec.get('female') and (spec.get('role') == 'pilot' or GROUND_OUTFIT in layers): _NECK_SEAM.add(ch.get_name())   # (12-04, after_build; ground: the same shirt)
    log('%s outfit parameters: %s' % (ch.get_name(), ', '.join(str(p.name) for p in params(outfit))))
    for p in params(outfit):
        n = str(p.name).lower()
        if 'primarycolor' in n: p.set_color(value=unreal.LinearColor(prim[0], prim[1], prim[2], 1))
        elif 'secondarycolor' in n: p.set_color(value=unreal.LinearColor(sec[0], sec[1], sec[2], 1))
    for p in params(trousers):
        if 'primarycolor' in str(p.name).lower(): p.set_color(value=unreal.LinearColor(sec[0], sec[1], sec[2], 1))
    sel = [str(d.selection.slot_name) for d in ch.internal_collection.default_instance.get_slot_selection_data()]
    log('%s wears: %s' % (ch.get_name(), ', '.join(sel)))
    if spec.get('role') == 'pilot':   # (their uniform parts are not built in: the game puts them on - PilotKit.cpp)
        try:
            kit = json.load(open(os.path.join(unreal.Paths.project_dir(), 'Data/pilot-uniform.json')))['pilots'].get(ch.get_name(), {})
            log('%s pilot parts the game puts on (%s): %s' % (ch.get_name(), kit.get('rank', '-'), ', '.join(q['part'] for q in kit.get('parts', [])) or 'NONE - run Tools/pilot_uniform_unreal.py'))
        except Exception as e:
            log('%s: no Data/pilot-uniform.json (%s)' % (ch.get_name(), e))


QUALITY = os.environ.get('ADP_MH_QUALITY', 'HIGH')   # owner 12-01/12-02: HIGH for everyone (strand hair), best quality only, never lower


def build_and_save(ch, name):
    bp = unreal.MetaHumanCharacterEditorBuildParameters()
    bp.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
    bp.pipeline_quality = getattr(unreal.MetaHumanQualityLevel, QUALITY)   # crowd quality LOW (owner, 2026-11-12): card hair, lighter textures; the owner's own character closer
    bp.absolute_build_path = OUT + '/Built'
    bp.common_folder_path = OUT + '/Common'
    bp.enable_wardrobe_item_validation = False
    mhs.build_meta_human(character=ch, params=bp)
    eal.save_loaded_asset(ch, False)
    eal.save_directory(OUT + '/Built/' + name, only_if_is_dirty=False, recursive=True)
    eal.save_directory(OUT + '/Common', only_if_is_dirty=False, recursive=True)
    try:
        after_build(name)
    except Exception as e:
        unreal.log_error('ADP_MH: %s after-build fixes failed: %s' % (name, e))



# ---- fixes on the built files (12-02 ground-crew pictures MH_080/085/090):
#  * hair vanished at ~4 m: the HIGH grooms switch LOD 2 and 4 to cards and LOD 6 to meshes, but the build makes cards only
#    for LOD 1 and 3 and helmet meshes only for LOD 5 and 7 (GroomAsset.cpp picks the source whose LODIndex is exactly the
#    LOD; none = nothing drawn). Every level without its own cards or meshes is set to strands: always drawn, never lower.
#  * ground: the V-Y vest is built with the WorldGridMaterial (grey checker) -> the vest's own Material_010 (hi-vis yellow);
#    the default garment's shorts came through the jeans -> the shorts' slot drawn with the jeans' material; the t-shirt's
#    B_diffuse_color_1 kept the garment's light blue -> the role's navy on both colour layers.
_WORN = {}
_NECK_SEAM = set()
VEST = '/Game/Outfits/V-Y/WI_V-Y'
VEST_MATERIAL = '/Game/Outfits/V-Y/M_ADP_HiVisVest'   # (12-04: LevelUp's Material_010 has no texture in its graph -> grey-olive; Tools/ground_outfit_unreal.py)
GROUND_OUTFIT = '/Game/Outfits/GroundOutfit/WI_OA_GroundOutfit'
NO_SHOES = '/Game/Outfits/GroundOutfit/M_ADP_NoShoes'   # (the shirt+trousers outfit's own shoes, not worn under the boots)


def _top_level(text):
    """'((a),(b,(c)))' -> ['a', 'b,(c)']: the items of the outer list, each without its own brackets"""
    out, depth, cur = [], 0, ''
    for c in text:
        if c == '(':
            depth += 1
            if depth == 1: continue
        elif c == ')':
            depth -= 1
            if depth == 0: break
        if depth == 1 and c == ',':
            out.append(cur); cur = ''
        else:
            cur += c
    if cur or out: out.append(cur)
    return [x[1:-1] if x.startswith('(') and x.endswith(')') else x for x in (y.strip() for y in out)]


def fix_hair_lods(groom):
    tools = unreal.ADPClothTools
    have = {}
    for prop, kind in (('HairGroupsCards', 'Cards'), ('HairGroupsMeshes', 'Meshes')):
        for e in _top_level(tools.get_property_text(groom, prop) or ''):
            li = re.search(r'LODIndex=(-?\d+)', e); gi = re.search(r'GroupIndex=(\d+)', e)
            have.setdefault(kind, set()).add((int(gi.group(1)) if gi else 0, int(li.group(1)) if li else 0))
    text = tools.get_property_text(groom, 'HairGroupsLOD') or ''
    groups, changed = [], []
    for g, grp in enumerate(_top_level(text)):
        m = re.match(r'\s*LODs=\((.*)\)\s*$', grp, re.S)
        if not m:
            groups.append(grp); continue
        lods = _top_level('(' + m.group(1) + ')')
        for i, lod in enumerate(lods):
            t = re.search(r'GeometryType=(\w+)', lod)
            if t and t.group(1) in ('Cards', 'Meshes') and (g, i) not in have.get(t.group(1), set()):
                lods[i] = re.sub(r',?GeometryType=\w+', '', lod).lstrip(',')
                changed.append('%d:%d %s' % (g, i, t.group(1)))
        groups.append('LODs=(' + ','.join('(' + l + ')' for l in lods) + ')')
    if changed:
        got = tools.set_property_from_text(groom, 'HairGroupsLOD', '(' + ','.join('(' + x + ')' for x in groups) + ')')
        log('%s: hair levels without their own geometry set to strands: %s%s' % (groom.get_name(), ', '.join(changed), '' if got else ' (NOT TAKEN)'))


# fire (owner 12-02): his firefighter outfit comes in Red / DarkBlue / Black / Bege; its materials have no parameters
# and use Bege. Airport fire services in Switzerland wear dark navy turnout gear: navy copies of the jacket and trousers
# materials (base colour texture swapped) and black boots, made once and put on every firefighter's slots.
FF = '/Game/Outfits/FireFighter_Cloth/FireFighter_Cloth/'
FF_SWAP = {'M_Jacket_Fire': ('T_Jacket_Fire_DarkBlue_BaseColor', 'M_Jacket_Fire_Navy'),
           'M_Pants_Fire': ('T_Pants_Fire_DarkBlue_BaseColor', 'M_Pants_Fire_Navy'),
           'M_Boots_Fire': ('T_Boots_Black_BaseColor', 'M_Boots_Fire_Black')}

def fire_material(src):
    tex, dst = FF_SWAP[src]
    path = FF + 'Materials/' + dst
    if eal.does_asset_exist(path): return unreal.load_asset(path)
    m = eal.duplicate_asset(FF + 'Materials/' + src, path)
    mel = unreal.MaterialEditingLibrary
    node = mel.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR) if m else None
    if not isinstance(node, unreal.MaterialExpressionTextureBase):
        log('fire colour: %s base colour is not a plain texture (%s), kept as it is' % (src, type(node).__name__))
        return None
    node.set_editor_property('texture', unreal.load_asset(FF + 'Textures/' + tex))
    mel.recompile_material(m); eal.save_asset(path)
    log('fire colour: %s made from %s with %s' % (dst, src, tex))
    return m

def fire_colours(name, base):
    for p in eal.list_assets(base + '/Clothing', recursive=False, include_folder=False):
        sk = unreal.load_asset(p.split('.')[0])
        if not isinstance(sk, unreal.SkeletalMesh): continue
        mats, hit = sk.get_editor_property('materials'), []
        for i in range(len(mats)):
            m = mats[i]
            mi = m.get_editor_property('material_interface')
            src = mi.get_name() if mi else ''
            if src in FF_SWAP:
                new = fire_material(src)
                if new: m.set_editor_property('material_interface', new); hit.append(src + ' -> ' + new.get_name())
            mats[i] = m
        if hit:
            sk.set_editor_property('materials', mats)
            log('%s %s: %s' % (name, sk.get_name(), ', '.join(hit)))


def strip_head_skin(name, base, layers):
    """(12-03) The head's skin under an outfit removed on the BUILT face mesh. The build's own removal never touches the
    head at HIGH: it picks the skin sections by Materials[section.MaterialIndex], but after the build strips LOD0 and its
    slots the sections are drawn through the LOD material map and their indices name other slots (the skin, 23860
    triangles, points at teeth_shader_shader; head_LOD1 at the eye-edge's 291), so MH_009's head map removed nothing and
    116 neck/collar points came through the techwear top. UADPClothTools.StripHiddenFaces runs Unreal's same removal
    (RemoveAndShrinkGeometry, same map and settings) on the sections DRAWN with a head skin material, every LOD."""
    face = unreal.load_asset('%s/Face/SKM_%s_FaceMesh' % (base, name))
    if face is None: return
    done = False
    for item in layers:
        head = mask_set(item, _MASK_FEMALE[0]).get('HeadHiddenFaceMapTexture')
        tex = unreal.load_asset(head[1]) if head else None
        if tex is None: continue
        log('%s head skin under %s: %s' % (name, item.rsplit('/', 1)[1], unreal.ADPClothTools.strip_hidden_faces(face, tex, 0.1, 0.9, head[2], True)[-600:]))
        done = True
    if done: eal.save_loaded_asset(face, False)


def after_build(name):
    base = OUT + '/Built/' + name
    for p in eal.list_assets(base + '/Grooms', recursive=True, include_folder=False):
        a = unreal.load_asset(p.split('.')[0])
        if isinstance(a, unreal.GroomAsset):
            fix_hair_lods(a)
    role, cols, layers = _WORN.get(name, (None, None, ()))
    strip_head_skin(name, base, layers)
    if name in _NECK_SEAM:
        # 12-04 women pilots: the face's lowest skin ended behind and above the body's top edge at the front of the neck
        # (MH_069: 0.6 cm behind, 0.56 cm above), a slit in the open V; overlap it 1.5 cm like MH_060's own build
        face = unreal.load_asset('%s/Face/SKM_%s_FaceMesh' % (base, name))
        body = unreal.load_asset('%s/Body/SKM_%s_BodyMesh' % (base, name))
        # (12-04 evening, ground women: MH_076's face already met the body's top edge (121.66 vs 121.74 cm); the 1.5 cm
        #  overlap dropped the face's lowest rim 1.41 cm, 0.5-0.9 cm in front of the shirt at the V (back faces seen, the
        #  hole check's skin specks); without it a slit showed into the collar. Ground: 0.5 cm overlap.)
        if face and body:
            log('%s neck seam: %s' % (name, unreal.ADPClothTools.overlap_neck_seam(face, body, 0.5 if role == 'ground' else 1.5, 0.1, 4.0, 3.0)[-700:]))
            eal.save_loaded_asset(face, False)
        # 12-04 owner: "make sure the arm really sits under the sleeve": the rolled cuff (~6.9 cm radius) stood 2.3 cm off the
        # forearm and the inside of the sleeve showed; the cloth 3 cm above the cuff edge is brought onto the forearm (6 mm off it: the roll keeps its thickness)
        outfit = unreal.load_asset('%s/Clothing/%s_Outfits' % (base, name))
        if outfit and body:
            log('%s cuffs: %s' % (name, unreal.ADPClothTools.tuck_cuffs(outfit, body, 3.0, 0.6, 24.0)[-700:]))
            eal.save_loaded_asset(outfit, False)
    if role == 'fire': fire_colours(name, base)
    if role == 'ground':
        prim = unreal.LinearColor(cols[0][0], cols[0][1], cols[0][2], 1)
        mel = unreal.MaterialEditingLibrary
        mis = {}
        for p in eal.list_assets(base + '/Clothing', recursive=False, include_folder=False):
            a = unreal.load_asset(p.split('.')[0])
            if isinstance(a, unreal.MaterialInstance): mis[a.get_name()] = a
        jeans = next((a for n, a in mis.items() if 'jeans' in n.lower()), None)
        for n, a in mis.items():
            if '_Shirt_' in n:
                keys = ('BaseColor',) if 'MI_Shirt' in n else ('diffuse_color_1', 'B_diffuse_color_1')   # (GroundOutfit shirt / default t-shirt)
                for k in keys: mel.set_material_instance_vector_parameter_value(a, k, prim)
                mel.update_material_instance(a)   # (the call always answers False: read back instead)
                log('%s: t-shirt colour now %s' % (name, [str(mel.get_material_instance_vector_parameter_value(a, k)) for k in keys]))
        vest = unreal.load_asset(VEST_MATERIAL) if VEST in layers else None
        noshoes = unreal.load_asset(NO_SHOES) if GROUND_OUTFIT in layers else None
        for p in eal.list_assets(base + '/Clothing', recursive=False, include_folder=False):
            sk = unreal.load_asset(p.split('.')[0])
            if not isinstance(sk, unreal.SkeletalMesh): continue
            mats, hit = sk.get_editor_property('materials'), []
            for i in range(len(mats)):
                m = mats[i]   # (a copy: written back below)
                mi = m.get_editor_property('material_interface')
                mn = mi.get_name() if mi else ''
                if 'MI_Shoes' in mn and noshoes:
                    m.set_editor_property('material_interface', noshoes); hit.append('shoes -> ' + noshoes.get_name())
                elif 'Material_010' in mn and vest:
                    m.set_editor_property('material_interface', vest); hit.append('vest -> ' + vest.get_name())
                elif '_Short_' in mn and jeans:
                    m.set_editor_property('material_interface', jeans); hit.append('shorts -> ' + jeans.get_name())
                elif (mi is None or mn == 'WorldGridMaterial') and vest:
                    m.set_editor_property('material_interface', vest); hit.append('vest -> ' + vest.get_name())
                mats[i] = m
            if hit:
                sk.set_editor_property('materials', mats)
                # (12-04: setting the materials does not mark the package dirty, so save_directory(only_if_is_dirty) below
                #  never wrote it: every ground person kept the WorldGridMaterial vest on disk. Saved here explicitly.)
                eal.save_loaded_asset(sk, False)
                now = [m.get_editor_property('material_interface') for m in sk.get_editor_property('materials')]
                log('%s: %s; slots now %s' % (sk.get_name(), ', '.join(hit), sorted({x.get_name() if x else 'None' for x in now})))
    eal.save_directory(base, only_if_is_dirty=True, recursive=True)

def refit(spec, info):
    name = 'MH_%03d_%s' % (spec['i'], spec['role'])
    path = OUT + '/' + name
    if not eal.does_asset_exist(path):
        log(name + ' not made yet (build it)')
        return
    ch = unreal.load_asset(path)
    if not mhs.try_add_object_to_edit(ch):
        unreal.log_error('ADP_MH: could not edit ' + name)
        return
    try:
        mf = masc_fem(ch)
        cons = {str(c.name).lower().replace(' ', '_').replace('/', '_'): c for c in mhs.get_body_constraints(ch)}
        # (12-03: these 8 men and 1 woman had the other sex's body - 007, 014, 024, 045, 060, 098, 102, 105, 141 - and
        #  were left as they were; now the body's own Masculine/Feminine measure is set to the planned sex, face kept)
        mismatch = spec['female'] != (mf > -0.3)
        if mismatch:
            key = next((k for k in cons if k.startswith('masculine')), None)
            if key is None:
                log('%s SEX MISMATCH: planned %s, the body says %.1f, no Masculine/Feminine measure to set' % (name, 'woman' if spec['female'] else 'man', mf))
                return
            cons[key].is_active = True; cons[key].target_measurement = 0.8 if spec['female'] else -0.9
        body_shape(ch, cons, spec)
        if mismatch:
            log('%s body sex put right: planned %s, the body said %.1f, now %.1f' % (name, 'woman' if spec['female'] else 'man', mf, masc_fem(ch)))
        rerig = fit_proportions(ch, cons, spec, name)
        if spec['female'] and spec['role'] in ('pilot', 'ground'):   # (ground 12-04: the same open-V shirt)
            # (12-04, PILOTS ONLY: MH_069's open V ended on a grey band - Epic's painted top underwear, on by default in the
            #  skin. Off for women pilots, so the V ends on skin; the rest of the skin settings stay as they were.)
            sk = ch.get_editor_property('skin_settings'); sp = sk.skin
            if sp.show_top_underwear:
                sp.show_top_underwear = False; sk.skin = sp; mhs.commit_skin_settings(ch, sk)
                log('%s: top underwear off (open V ends on skin)' % name)
        dress(ch, spec, info, random.Random(spec['pick'] ^ 0x5A5A))
        if rerig:   # the head was resized: the face is rigged again (joints only, as when made)
            rq = unreal.MetaHumanCharacterAutoRiggingRequestParams(); rq.blocking = True; rq.report_progress = False
            rq.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
            mhs.request_auto_rigging(ch, rq)
            log('%s face rigged again after the head resize' % name)
        # the old build's files go (the preset's hair and beard would stay on disk otherwise)
        if eal.does_directory_exist(OUT + '/Built/' + name): eal.delete_directory(OUT + '/Built/' + name)
        build_and_save(ch, name)
        check_built(name, spec)
        log('%s refitted: %s, %s, %d, %.0f cm, %s' % (name, spec['role'], 'woman' if spec['female'] else 'man', spec['age'], spec['height'], spec['build']))
    except Exception as e:
        unreal.log_error('ADP_MH: %s refit failed: %s' % (name, e))
    finally:
        if mhs.is_object_added_for_editing(ch):
            mhs.remove_object_to_edit(ch)



# ---- civilian copies of the staff who change fully at their locker (to-do 406 C4b, StaffShift.cpp CivviesOf/SwapBody):
# <face>_civ = a copy of the built work character (same face, body, rig, hair, brows, beard, moustache - drawn with the
# work role's own rules and seed, so the same person) wearing ONLY the passengers' techwear outfit (owner 12-02: only
# assigned clothes, nothing under them) with its body + head hidden-face masks (OUTFIT_MASKS). Pilots and cabin crew
# keep their uniform (no coat is assigned): none for them. Run AFTER the person's refit (the copy is taken from it).
#   ... "make_metahumans.py civ 1 <i>"
CIV_ROLES = ('ground', 'security', 'cleaner', 'pilot', 'cabin')   # (catering and cleaning staff are drawn from these faces; pilots + cabin crew too, owner 12-05: they change at the start and end of their duty day)


def civ_copy(spec, info):
    src = 'MH_%03d_%s' % (spec['i'], spec['role'])
    name = src + '_civ'
    if spec['role'] not in CIV_ROLES:
        log('%s not made: %s keep their uniform (no civilian copy)' % (name, spec['role'])); return
    if not eal.does_asset_exist(OUT + '/' + src):
        log('%s not made: %s is not built' % (name, src)); return
    if eal.does_asset_exist(OUT + '/' + name): eal.delete_asset(OUT + '/' + name)
    if eal.does_directory_exist(OUT + '/Built/' + name): eal.delete_directory(OUT + '/Built/' + name)
    eal.duplicate_asset(OUT + '/' + src, OUT + '/' + name)
    ch = unreal.load_asset(OUT + '/' + name)
    if not mhs.try_add_object_to_edit(ch):
        unreal.log_error('ADP_MH: could not edit ' + name); return
    try:
        cr = random.Random(spec['pick'] ^ 0xC1F1)
        cspec = dict(spec, outfit_role='passenger', colours=(cr.choice(PASSENGER_COLOURS), cr.choice(PASSENGER_COLOURS)))
        dress(ch, cspec, info, random.Random(spec['pick'] ^ 0x5A5A))   # (the refit's own seed: the same hair and beard)
        build_and_save(ch, name)
        check_built(name, spec)
        log('%s made: civilian copy of %s in %s' % (name, src, ROLE_OUTFITS['passenger'][0].rsplit('/', 1)[1]))
    except Exception as e:
        unreal.log_error('ADP_MH: %s civilian copy failed: %s' % (name, e))
    finally:
        if mhs.is_object_added_for_editing(ch): mhs.remove_object_to_edit(ch)


# ---- the player in an outfit (2026-11-13): a copy of the player's character wearing a garment from the clothes
# pipeline (Tools/make_outfit.py: /Game/Clothes/<Outfit>/WI_<Outfit>), built as MH_900_player_<Outfit> for the
# wardrobe to swap to. Nothing of the face, skin or hair is redone; the outfit resizes itself to the body.
#   ... "make_metahumans.py outfit <Outfit>"
def player_outfit(outfit):
    name = 'MH_900_player_' + outfit
    path = OUT + '/' + name
    if eal.does_asset_exist(path): eal.delete_asset(path)
    if eal.does_directory_exist(OUT + '/Built/' + name): eal.delete_directory(OUT + '/Built/' + name)
    eal.duplicate_asset(OUT + '/MH_900_player', path)
    ch = unreal.load_asset(path)
    if not mhs.try_add_object_to_edit(ch):
        unreal.log_error('ADP_MH: could not edit ' + name); return
    try:
        wear_one(ch, 'Outfits', '/Game/Clothes/%s/WI_%s' % (outfit, outfit))
        mhs.assemble_for_preview(character=ch)
        sel = [str(d.selection.slot_name) for d in ch.internal_collection.default_instance.get_slot_selection_data()]
        log('%s wears: %s' % (name, ', '.join(sel)))
        build_and_save(ch, name)
        log('%s made' % name)
    except Exception as e:
        unreal.log_error('ADP_MH: %s outfit failed: %s' % (name, e))
    finally:
        if mhs.is_object_added_for_editing(ch): mhs.remove_object_to_edit(ch)


# ---- the woman of "Who are you?" (owner, 2026-11-23, to-do 224: European-looking, a ponytail, real hair): a copy of one of
# the people already made (her face and rig as Epic's cloud made them once: nothing is asked of the cloud again), with
# Epic's low ponytail from the engine's own wardrobe, built as close as the man beside her. (Another skin (u, v) makes
# her skin's textures be asked of the cloud again and the build stops: leave it empty.)
#   ... "make_metahumans.py she [source] [name] [hair melanin] [hair] [skin u] [skin v]"   (made 2026-11-23 from person 049; the wife of
#   the "married" step: MH_071_pilot MH_911_she 0.8 WI_Hair_L_Straight)
def she(source='MH_049_cabin', name='MH_910_she', melanin='0.5', hair='WI_Hair_S_LowPonytail', u='', v=''):
    path = OUT + '/' + name
    if eal.does_asset_exist(path): eal.delete_asset(path)
    if eal.does_directory_exist(OUT + '/Built/' + name): eal.delete_directory(OUT + '/Built/' + name)
    eal.duplicate_asset(OUT + '/' + source, path)
    ch = unreal.load_asset(path)
    if not mhs.try_add_object_to_edit(ch):
        unreal.log_error('ADP_MH: could not edit ' + name); return
    try:
        log('%s rig %s' % (source, mhs.get_rigging_state(ch) if hasattr(mhs, 'get_rigging_state') else '?'))
        if u:
            sk = unreal.MetaHumanCharacterSkinSettings()
            sp = unreal.MetaHumanCharacterSkinProperties(); sp.u = float(u); sp.v = float(v or 0.4); sp.roughness = 0.85
            sk.skin = sp
            fr = unreal.MetaHumanCharacterFrecklesProperties(); fr.density = 0.0; fr.strength = 0.0
            sk.freckles = fr
            mhs.commit_skin_settings(ch, sk)
        # (her body as it was made: changed after the rig, the shirt no longer fits - 2026-11-23, the shoulders came through)
        info['wardrobe']['Beard'] = []; info['wardrobe']['Mustache'] = []
        dress(ch, {'i': 910, 'female': True, 'age': 30, 'beard': False, 'hair': hair, 'brows': 'WI_Eyebrows_M_Unruly', 'hair_melanin': float(melanin), 'grey': 0.0,
                   'colours': ((0.42, 0.50, 0.58), (0.08, 0.09, 0.12)), 'pick': 910, 'mustache': False}, info, random.Random(910))
        build_and_save(ch, name)
        log('%s made from %s' % (name, source))
    except Exception as e:
        unreal.log_error('ADP_MH: %s failed: %s' % (name, e))
    finally:
        if mhs.is_object_added_for_editing(ch): mhs.remove_object_to_edit(ch)


# ---- making one
def make(spec, info):
    name = 'MH_%03d_%s' % (spec['i'], spec['role'])
    path = OUT + '/' + name
    # (made = its character AND its finished build: person 19 had a character but no build, and was skipped as made -
    # 2026-11-15; a half-made one is made again)
    if eal.does_asset_exist(path) and not eal.does_directory_exist('/Game/People/Built/' + name):
        log(name + ' half made (no build): made again'); eal.delete_asset(path)
    if eal.does_asset_exist(path):
        log(name + ' already made')
        return
    rng = random.Random(spec['pick'])
    presets = info['presets']
    if not presets:
        unreal.log_error('ADP_MH: no presets: is MetaHuman Creator Core Data installed?')
        return
    # the starting face: a preset of this person's sex (Saved/MetaHumans.json's 'female' list, filled once from the
    # presets' looks), then made this person's own
    fem = set(info.get('female', []))
    pool = [p for p in presets if (p in fem) == spec['female']] if fem else presets
    if spec.get('teen'):
        pool = [p for p in pool if os.path.basename(p).split('.')[0] in YOUNG_FACES] or pool
    src = (pool or presets)[rng.randrange(len(pool or presets))]
    if spec.get('preset'): src = next((p for p in presets if os.path.basename(p).split('.')[0] == spec['preset']), src)
    ch = eal.duplicate_asset(src, path)
    if ch is None:
        unreal.log_error('ADP_MH: could not copy ' + src)
        return
    if not mhs.try_add_object_to_edit(ch):
        unreal.log_error('ADP_MH: could not edit ' + name)
        return
    try:
        # the face: every landmark moved a little, smoothly (neighbours together), so no two faces are the same
        frng = random.Random(spec['face_seed'])
        lm = mhs.get_face_landmarks(ch)
        if lm:
            # a few smooth waves across the face (each a direction it pushes, a spatial frequency and a phase): nearby
            # landmarks move together, so the face changes shape without going lumpy; a few millimetres at most
            import math
            waves = []
            for _ in range(5):
                waves.append(((frng.uniform(-1, 1), frng.uniform(-1, 1), frng.uniform(-1, 1)),
                              (frng.uniform(-0.25, 0.25), frng.uniform(-0.25, 0.25), frng.uniform(-0.25, 0.25)),
                              frng.uniform(0, 6.283), frng.uniform(0.12, 0.35)))
            deltas = []
            for v in lm:
                dx = dy = dz = 0.0
                for (push, freq, ph, amp) in waves:
                    s = amp * math.sin(v.x * freq[0] + v.y * freq[1] + v.z * freq[2] + ph)
                    dx += push[0] * s; dy += push[1] * s; dz += push[2] * s
                deltas.append(unreal.Vector(dx, dy, dz))
            mhs.translate_face_landmarks(ch, list(range(len(lm))), deltas)
            mhs.commit_face_state(ch)
        # the body: their height and build
        cons = {str(c.name).lower().replace(' ', '_'): c for c in mhs.get_body_constraints(ch)}
        if 'height' in cons:
            cons['height'].is_active = True; cons['height'].target_measurement = spec['height']
        body_shape(ch, cons, spec)
        fit_proportions(ch, cons, spec, name)   # (no rig yet: it is made below)
        # the skin
        sk = unreal.MetaHumanCharacterSkinSettings()
        sp = unreal.MetaHumanCharacterSkinProperties(); sp.u = spec['skin_u']; sp.v = spec['skin_v']; sp.roughness = (0.68 if spec.get('teen') else 0.8) + 0.1 * rng.random()
        sk.skin = sp
        fr = unreal.MetaHumanCharacterFrecklesProperties(); fr.density = spec['freckles']; fr.strength = min(1.0, spec['freckles'] * 3)
        sk.freckles = fr
        mhs.commit_skin_settings(ch, sk)
        # hair, brows, beard (or none), the outfit: one of each in place of the preset's own, in this person's colours
        dress(ch, dict(spec, _face=os.path.basename(src).split('.')[0]), info, rng)
        # Epic's cloud: the face rig (joints only: lighter, for crowds) and the skin textures
        rq = unreal.MetaHumanCharacterAutoRiggingRequestParams(); rq.blocking = True; rq.report_progress = False
        rq.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
        mhs.request_auto_rigging(ch, rq)
        tq = unreal.MetaHumanCharacterTextureRequestParams(); tq.blocking = True; tq.report_progress = False
        mhs.request_texture_sources(ch, tq)
        # the game build: optimized, crowd quality; the person and the shared parts saved to disk
        build_and_save(ch, name)
        check_built(name, spec)
        log('%s made: %s, %s, %d, %.0f cm, %s, from %s' % (name, 'teenager' if spec.get('teen') else spec['role'], ('girl' if spec.get('teen') else 'woman') if spec['female'] else ('boy' if spec.get('teen') else 'man'), spec['age'], spec['height'], spec['build'], os.path.basename(src)))
    except Exception as e:
        unreal.log_error('ADP_MH: %s failed: %s' % (name, e))
    finally:
        if mhs.is_object_added_for_editing(ch):
            mhs.remove_object_to_edit(ch)


def security_copy():
    """The security staff's outfit: a copy of the police one (owner: police keep theirs, the copy is his to change).
    A plain duplicate keeps pointing at the police parts, so the police set is MOVED (a move re-points every link
    inside it) and the shell then unpacks oa_outfit_67.mhpkg again for the police. Content/outfit_67_Security must be a
    junction to F:/ADP-Outfits/outfit_67_Security first. Unreal replaces both junctions with plain folders on C:
    while it moves (seen 2026-12-01): afterwards move Content/outfit_67_Security to F: and mklink /J both again."""
    src, dst = '/Game/outfit_67', '/Game/outfit_67_Security'
    if eal.does_directory_exist(dst):
        eal.delete_directory(dst)
    ok = eal.rename_directory(src, dst)
    eal.save_directory(dst, only_if_is_dirty=False, recursive=True)
    bad = []
    for a in eal.list_assets(dst, recursive=True):
        for d in (ar.get_dependencies(a.split('.')[0], unreal.AssetRegistryDependencyOptions()) or []):
            if str(d).startswith(src + '/'):
                bad.append('%s -> %s' % (a, d))
    log('security outfit moved (%s), links still at the police set: %d %s' % (ok, len(bad), bad[:5]))


try:
    if MODE == 'security_copy':
        security_copy()
        unreal.SystemLibrary.quit_editor()
    info = inspect()
    if MODE == 'build':
        for i in range(FIRST, FIRST + COUNT):
            make(person(i), info)
    if MODE == 'player':
        QUALITY = 'MEDIUM'
        make(player_spec(), info)
    if MODE == 'she':
        QUALITY = 'MEDIUM'
        she(*args[1:])
    if MODE == 'outfit':
        QUALITY = 'MEDIUM'
        player_outfit(args[1])
    if MODE == 'civ':
        for i in range(FIRST, FIRST + COUNT):
            civ_copy(person(i), info)
    if MODE == 'refit':
        for i in range(FIRST, FIRST + COUNT):
            refit(person(i), info)
        with open(os.path.join(unreal.Paths.project_saved_dir(), 'MetaHumanPeople.json'), 'w') as f:
            json.dump([person(i) for i in range(FIRST, FIRST + COUNT)], f, indent=1)
except Exception as e:
    unreal.log_error('ADP_MH: ' + str(e))
unreal.SystemLibrary.quit_editor()
