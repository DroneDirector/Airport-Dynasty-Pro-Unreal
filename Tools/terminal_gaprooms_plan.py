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
    json.dump(P, open(path, 'w', encoding='utf-8'), indent=1)
    print('plan:', path, len(P['rooms']), 'rooms')
