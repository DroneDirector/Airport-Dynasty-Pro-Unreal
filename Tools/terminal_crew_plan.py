# To-do 406 step C1: the crew section's rooms + badge doors on the plan (Data/ and Content/Data/terminal-plan.json), from
# Art/CrewArea/crew_geom.py.  F1-TAXFREE-UNDER keeps x -179.1..-80.  The crew stair + lifts stay off the plan's stairs/lifts
# lists like the gap rooms' (those lists build/cut their own: TerminalLifts.cpp, TerminalBuilder.cpp); ADPGameMode spawns
# the two lifts.  Re-runnable: the old F*-CREW-* rooms and D-F*-CREW-* doors are replaced.
import json, os, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, 'Art', 'CrewArea')); import crew_geom as C
for f in (os.path.join(R, 'Data', 'terminal-plan.json'), os.path.join(R, 'Content', 'Data', 'terminal-plan.json')):
    if not os.path.exists(f): continue
    P = json.load(open(f))
    P['rooms'] = [r for r in P['rooms'] if not (r['id'].startswith('F1-CREW-') or r['id'].startswith('F2-CREW-'))]
    P['doors'] = [d for d in P['doors'] if not d['id'].startswith(('D-F1-CREW-', 'D-F2-CREW-'))]
    for r in P['rooms']:
        if r['id'] == 'F1-TAXFREE-UNDER': r['x0'] = C.XE
    P['rooms'] += [{'id': i, 'f': fl, 'name': n, 'x0': round(x0, 3), 'z0': z0, 'x1': round(x1, 3), 'z1': z1, 'kind': k}
                   for (i, fl, n, x0, z0, x1, z1, k, _m) in C.ROOMS]
    P['doors'] += [{'id': i, 'f': fl, 'a': a, 'b': b, 'type': t, 'w': w, 'h': h, 'x': round(x, 3), 'z': z, 'along': al}
                   for (i, fl, x, z, al, w, h, t, a, b) in C.DOORS]
    json.dump(P, open(f, 'w'), indent=1)
    print(f, len(P['rooms']), 'rooms', len(P['doors']), 'doors')
