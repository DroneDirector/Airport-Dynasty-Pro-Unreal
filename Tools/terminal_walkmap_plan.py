"""Walk stairs + lifts for the walking map (stop-note item 7, to-do 405/406).

Adds "walkStairs" to Data/terminal-plan.json and Content/Data/terminal-plan.json:
  - the spiral stairs in the gap rooms N1-N5 and N7 (gate 17), as a walk line along r 1.75 m
    on the stair's own pitch (same numbers as Art/TerminalAnnex/make_gap_stairs.py);
  - the crew dog-leg stair F1-CREW-CORE -> F2-CREW-LOBBY (staff only; numbers as StaffShift.cpp);
  - the lifts (kind "lift", data only: nobody rides a lift yet).
These are NOT the plan's "stairs"/"lifts" (those build geometry); only FWalkMap/PaxNav read them.
Idempotent: the list is rebuilt every run.  Run Tools/backup.sh on both plan copies first.
"""
import json, math, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAP_X = {'N1': (-165.62, -153.23), 'N2': (-85.07, -72.68), 'N3': (-4.52, 7.87),
         'N4': (76.03, 88.42), 'N5': (156.58, 168.97), 'N7': (323.48, 335.12)}
F1, F2 = 0.0, 6.0
NR = 38; RISE = (F2 - F1) / NR; STEP = math.radians(8.6)
A_START = -(NR - 1) * STEP          # = make_gap_stairs.A_START: treads 0..36 climb anticlockwise to 0 deg


def r3(v): return round(v, 3)


def spiral(cx, cz):
    def P(r, a, y): return [r3(cx + r * math.cos(a)), r3(y), r3(cz + r * math.sin(a))]
    pts = [P(4.0, math.radians(35), F1), P(1.9, math.radians(42), F1)]
    n = int(math.ceil((0.0 - A_START) / math.radians(30)))
    for k in range(n + 1):
        a = A_START + (0.0 - A_START) * k / n
        i = min(NR - 2, max(0, int((a - A_START) / STEP)))
        pts.append(P(1.75, a, F1 + (i + 1) * RISE))      # the tread top under the walk line
    pts += [P(1.9, math.radians(15), F2), P(4.2, math.radians(20), F2)]
    return pts


def entries():
    out = []
    for n, (x0, x1) in GAP_X.items():
        cx, cz = (x0 + 3.5, 73.1) if n == 'N7' else (x0 + 3.75, 73.5)
        lo = 'F1-GATE-17' if n == 'N7' else 'F1-GAP-' + n
        hi = 'F2-GAP-' + n
        out.append({'id': 'S-' + n, 'kind': 'stair', 'from': lo, 'to': hi, 'staff': False, 'path': spiral(cx, cz)})
        lifts = [(x1 - 1.5, 69.7), (x1 - 1.5, 72.5)]     # (all six along the east wall since 2026-12-05)
        for j, (x, z) in enumerate(lifts):
            out.append({'id': 'L-%s-%d' % (n, j + 1), 'kind': 'lift', 'from': lo, 'to': hi, 'staff': False,
                        'path': [[r3(x), F1, r3(z)], [r3(x), F2, r3(z)]]})
    out.append({'id': 'S-CREW', 'kind': 'stair', 'from': 'F1-CREW-CORE', 'to': 'F2-CREW-LOBBY', 'staff': True,
                'path': [[-233.8, 0.0, 40.65], [-239.4, 3.0, 40.65], [-240.2, 3.0, 40.65],
                         [-240.2, 3.0, 39.3], [-239.4, 3.0, 39.3], [-234.5, 6.0, 39.3]]})
    for j, x in enumerate((-237.6, -234.8)):
        out.append({'id': 'L-CREW-%d' % (j + 1), 'kind': 'lift', 'from': 'F1-CREW-CORE', 'to': 'F2-CREW-LOBBY',
                    'staff': True, 'path': [[x, F1, 50.3], [x, F2, 50.3]]})
    return out


# the crew section's open passages (no door leaf, so not in crew_geom.DOORS): the walking map's openings between rooms.
# type "open" = TerminalDoors.cpp spawns nothing; ids "W-" so Tools/terminal_crew_plan.py (D-F*-CREW-*) leaves them.
OPENINGS = [  # id, x, z, along, w, a, b
    ('W-F1-CREW-SEC', -233.6, 18.0, 'x', 1.0, 'F1-CREW-ENTRY', 'F1-CREW-CORRIDOR'),       # the badge gate's lane (StaffShift CsGateX)
    ('W-F1-CREW-SPINE', -231.6, 21.0, 'x', 2.8, 'F1-CREW-CORRIDOR', 'F1-CREW-SPINE'),
    ('W-F1-CREW-CORE', -233.1, 40.65, 'z', 2.6, 'F1-CREW-SPINE', 'F1-CREW-CORE'),          # to the dog-leg stair's foot
    ('W-F1-CREW-KITCHEN-1', -197.1, 30.0, 'z', 4.0, 'F1-CREW-DINING', 'F1-CREW-KITCHEN'),
    ('W-F1-CREW-KITCHEN-2', -197.1, 45.0, 'z', 4.0, 'F1-CREW-LOUNGE', 'F1-CREW-KITCHEN'),
    ('W-F1-CREW-REST', -183.1, 24.0, 'x', 4.0, 'F1-CREW-REST-ENTRY', 'F1-CREW-REST'),
]


def main():
    for rel in ('Data/terminal-plan.json', 'Content/Data/terminal-plan.json'):
        f = os.path.join(ROOT, rel)
        if not os.path.exists(f):
            continue
        txt = open(f, encoding='utf-8', newline='').read()
        p = json.loads(txt)
        ids = {r['id'] for r in p['rooms']}
        ws = entries()
        for w in ws:
            assert w['from'] in ids and w['to'] in ids, (rel, w['id'])
        p['walkStairs'] = ws
        p['doors'] = [d for d in p['doors'] if not d['id'].startswith('W-')] + [
            {'id': i, 'f': 1, 'a': a, 'b': b, 'type': 'open', 'w': w, 'h': 2.25, 'x': x, 'z': z, 'along': al}
            for i, x, z, al, w, a, b in OPENINGS]
        # the 16-gate pods on Floor 2 (9, 11, 13-16) had no opening onto the walk on the plan: theirs is 8 m at x0 + 12
        # (GateSigns.cpp hangs the gate sign over it), the same as gates 1-4's D-F2-GATE-n-1
        to_walk = {d['a'] for d in p['doors'] if d['b'] == 'F2-WALK'} | {d['b'] for d in p['doors'] if d['a'] == 'F2-WALK'}
        for r in p['rooms']:
            if r.get('kind') == 'gate2' and r['f'] == 2 and r['id'] not in to_walk:
                p['doors'].append({'id': 'W-' + r['id'], 'f': 2, 'a': r['id'], 'b': 'F2-WALK', 'type': 'open', 'w': 8,
                                   'h': 2.5, 'x': r3(r['x0'] + 12.0), 'z': r['z0'], 'along': 'x'})
        nl = '\r\n' if '\r\n' in txt[:200] else '\n'
        with open(f, 'w', encoding='utf-8', newline=nl) as o:      # the plan's own style: 1-space indent
            o.write(json.dumps(p, indent=1, ensure_ascii=False) + ('\n' if txt.endswith('\n') else ''))
        print(rel, 'walkStairs', len(ws))


if __name__ == '__main__':
    main()
