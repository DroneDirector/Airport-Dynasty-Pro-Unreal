# To-do 405, step A: the gap rooms N1-N5 and N7 on the terminal plan (Data/terminal-plan.json and the game's copy in
# Content/Data), both floors, as 'empty' until step B gives them their stair, lifts and doors (then their own kind).
# Again and again the same: rooms already there are replaced.  python Tools/terminal_gaprooms_plan.py
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'Art', 'TerminalAnnex'))
import make_gap_rooms as G
# N7 on Floor 1 is the bus gate for the remote stands: gate 17 (ADPBoards::GateFor sends the remote stands there as soon
# as it has its doors to the apron and a way in - step B; until then they keep the old ground gates 5-8)
BUS_GATE = 'F1-GATE-17'
for path in (os.path.join(ROOT, 'Data', 'terminal-plan.json'), os.path.join(ROOT, 'Content', 'Data', 'terminal-plan.json')):
    P = json.load(open(path, encoding='utf-8'))
    P['rooms'] = [r for r in P['rooms'] if '-GAP-' not in r['id'] and r['id'] != BUS_GATE]
    for n, (x0, x1) in G.GAPS.items():
        for f in (1, 2):
            bus = f == 1 and n == 'N7'
            P['rooms'].append({'id': BUS_GATE if bus else 'F%d-GAP-%s' % (f, n), 'f': f,
                               'name': 'Gate 17 (bus gate for the remote stands, gap room N7)' if bus else 'Gap room %s (Floor %d)' % (n, f),
                               'x0': round(x0, 2), 'z0': G.ZB, 'x1': round(x1, 2), 'z1': G.ZG if f == 1 else G.ZV,
                               'kind': 'busgate' if bus else 'empty', 'glass': 'n'})
    # step B3: their doors (make_gap_rooms.doors: the shells' openings and the layout's door nodes come from the same table),
    # and gates 10 and 12's own apron doors (in the model since the gates were built, never on the plan: their passengers
    # could not reach their stands through them)
    P['doors'] = [d for d in P['doors'] if '-GAP-' not in d['id'] and 'GATE-17' not in d['id']
                  and not d['id'].startswith(('D-F1-GATE-10-', 'D-F1-GATE-12-'))]
    for n, (x0, x1) in G.GAPS.items():
        room = {1: BUS_GATE if n == 'N7' else 'F1-GAP-%s' % n, 2: 'F2-GAP-%s' % n}
        for k, d in enumerate(G.doors(n)):
            wall, c, w, h, y, typ, other, f = d
            did = ('D-F1-GATE-17-%d' if n == 'N7' and f == 1 else 'D-F%d-GAP-%s-%%d' % (f, n)) % (k + 1)
            x, z, along = ((x0 if wall == 'L' else x1), c, 'z') if wall in 'LR' else (c, G.ZB if wall == 'B' else G.ZG, 'x')
            P['doors'].append({'id': did, 'f': f, 'a': room[f], 'b': other, 'type': typ, 'w': w, 'h': h,
                               'x': round(x, 3), 'z': round(z, 3), 'along': along})
    for g, gx0 in ((10, -205.7), (12, -125.15)):
        for k, dx in enumerate((8.0, 32.0)):
            P['doors'].append({'id': 'D-F1-GATE-%d-%d' % (g, k + 1), 'f': 1, 'a': 'F1-GATE-%d' % g, 'b': 'APRON', 'type': 'slide',
                               'w': 2.4, 'x': round(gx0 + dx, 2), 'z': 82, 'along': 'x'})
    # the old F2 -> F1 gate stairs at gates 5-7 are gone (the gap rooms' spiral stairs and lifts instead; their slab holes
    # closed, Tools/terminal_gaprooms_edit.py); S-G4 at gate 8 stays
    P['stairs'] = [st for st in P['stairs'] if st.get('id') not in ('S-G1', 'S-G2', 'S-G3')]
    json.dump(P, open(path, 'w', encoding='utf-8'), indent=1)
    print('plan:', path, len(P['rooms']), 'rooms')
