# To-do 405, step A: the gap rooms N1-N5 and N7 on the terminal plan (Data/terminal-plan.json and the game's copy in
# Content/Data), both floors, as 'empty' until step B gives them their stair, lifts and doors (then their own kind).
# Again and again the same: rooms already there are replaced.  python Tools/terminal_gaprooms_plan.py
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'Art', 'TerminalAnnex'))
import make_gap_rooms as G
for path in (os.path.join(ROOT, 'Data', 'terminal-plan.json'), os.path.join(ROOT, 'Content', 'Data', 'terminal-plan.json')):
    P = json.load(open(path, encoding='utf-8'))
    P['rooms'] = [r for r in P['rooms'] if '-GAP-' not in r['id']]
    for n, (x0, x1) in G.GAPS.items():
        for f in (1, 2):
            P['rooms'].append({'id': 'F%d-GAP-%s' % (f, n), 'f': f, 'name': 'Gap room %s (Floor %d)' % (n, f),
                               'x0': round(x0, 2), 'z0': G.ZB, 'x1': round(x1, 2), 'z1': G.ZG if f == 1 else G.ZV,
                               'kind': 'empty', 'glass': 'n'})
    json.dump(P, open(path, 'w', encoding='utf-8'), indent=1)
    print('plan:', path, len(P['rooms']), 'rooms')
