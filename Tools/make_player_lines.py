"""Every line a person can say back to the player (owner 12-01: walk up to anyone and talk - the answer is instant),
written to Tools/voice_lines_player.txt for the second pre-made pass (Tools/pregen_player_lines.py) - after the first
(Tools/pregen_npc_lines.py, whose lines are left out here).

In order: the answers (People.cpp PaxAns / StaffAns), refusals, hiring answers, the pieces of the trip answers (cut where
the place sits, as CrewVoice SayParts joins them), the place names, the calm and firm lines of the conduct scenes, then
number words (live parts: gates, times). Angry and furious lines are left out - they are never taken from the pre-made
library (CrewVoice: above 0.75 exaggeration).

  python Tools/make_player_lines.py            (writes the list, prints a count)
"""
import glob, json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pregen_npc_lines as p1   # (sentences, key, lines - the same rules as Chatterbox.cpp)

OUT = os.path.join(HERE, 'voice_lines_player.txt')
PEOPLE = os.path.join(p1.SRC, 'People.cpp')
SITE = os.path.join(p1.SRC, 'Site.cpp')
TEXT_RE = r'TEXT\("((?:[^"\\]|\\.)*)"\)'


def block(src, name):
    """The source of a table: from its name to the closing };"""
    m = re.search(r'\b' + re.escape(name) + r'\[\]', src)
    if not m:
        print('missing table', name); return ''
    return src[m.start():src.index('};', m.start())]


def texts(src, name):
    return [p1.unescape(t) for t in re.findall(TEXT_RE, block(src, name))]


def fl_texts(src, name):
    """An FL table: only the lines not said angry or furious."""
    return [p1.unescape(t) for t, tone in re.findall(TEXT_RE + r'\s*,\s*ETone::(\w+)', block(src, name))
            if tone not in ('Aggressive', 'VeryAggressive')]


def speakable(part):
    """CrewVoice SpeakablePart: leading commas, stops and dashes off, trimmed."""
    return part.lstrip(' ,.;:-–—').strip()


def number_words(n):
    ones = 'zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen'.split()
    tens = ['', '', 'twenty', 'thirty', 'forty', 'fifty', 'sixty', 'seventy', 'eighty', 'ninety']
    if n < 20: return ones[n]
    return tens[n // 10] + ('-' + ones[n % 10] if n % 10 else '')


def places():
    s = open(SITE, encoding='utf-8').read()
    m = re.search(r'Names = \{(.*?)\};', s)
    out = re.findall(TEXT_RE, m.group(1)) if m else []
    for p in glob.glob(os.path.join(p1.ROOT, 'Data', 'Sites', '*', 'site.json')):
        try:
            out += [d[0] for d in json.load(open(p, encoding='utf-8')).get('destinations', []) if isinstance(d, list) and d]
        except Exception as e:
            print('skipped', p, e)
    return out


def tagged_groups():
    """[(roles, lines)] in the list's order. Roles (Tools/voice_roles.py): who says them - People.cpp PpAnswerFor:
    PaxAns passengers, StaffAns everyone else; refusals and hiring answers anyone; the trip answers and the place names
    in them passengers only (only PaxAns has the empty answer that leads to PpTripLine); the conduct scenes Guard* the
    security guard, Cop* the police officer, the rest the passenger; number words anyone and gate agents."""
    src = open(PEOPLE, encoding='utf-8').read()
    groups = []
    groups.append((('passenger',), texts(src, 'PaxAns')))
    groups.append((('staff',), texts(src, 'StaffAns')))
    groups.append((('all',), texts(src, 'Refusals') + texts(src, 'HireNo') + texts(src, 'HireYes')))
    pieces = []
    for t in ('TripWhy', 'TripShort', 'TripGrumpy', 'CameWhy'):
        for line in texts(src, t):
            pieces += [speakable(x) for x in line.split('%s')]
    groups.append((('passenger',), pieces))
    groups.append((('passenger',), places()))
    for name in re.findall(r'const FL (\w+)\[\]', src):
        who = ('security',) if name.startswith('Guard') else ('police',) if name.startswith('Cop') else ('passenger',)
        groups.append((who, fl_texts(src, name)))
    groups.append((('all', 'agent'), [number_words(n) for n in range(100)] + ['hundred', 'Gate', 'Flight']))
    return groups


def player_roles():
    """{sentence: roles} for every sentence of the lists (also those the first pass makes)."""
    out = {}
    for who, g in tagged_groups():
        for line in g:
            line = line.strip()
            if not line or '%' in line or '{' in line:
                continue
            for sn in p1.sentences(line):
                out.setdefault(sn, set()).update(who)
    return out


def main():
    groups = [g for _, g in tagged_groups()]
    first = {sn for _, sn in p1.lines()}   # (made by the first pass already)
    seen, out = set(), []
    for g in groups:
        for line in g:
            line = line.strip()
            if not line or '%' in line or '{' in line:
                continue
            for sn in p1.sentences(line):
                if sn not in first and sn not in seen:
                    seen.add(sn); out.append(sn)
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print(f'{len(out)} sentences -> {OUT} ({len(first)} in the first pass left out)')


if __name__ == '__main__':
    main()
