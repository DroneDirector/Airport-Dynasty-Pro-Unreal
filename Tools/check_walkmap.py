"""Offline check of the walking map (stop-note item 7): no game run.

Builds the same room/door/stair graph as FWalkMap (Source/.../WalkMap.cpp) from Data/terminal-plan.json
and checks:
  1. every gate (gate1, gate2, busgate incl. 17) is reached from check-in (F1-HALL) and security (F1-SECURITY)
     - strict: passengers only (no secure/roller door, no staff room, no staff stair)
     - badge:  the PaxFlow fallback (secure doors allowed, staff rooms never)
  2. every crew room is reached from the staff entrance (OUTSIDE via D-F1-CREW-ENTRY), staff walking
  3. the crew route reaches Floor 2's walk through D-F2-CREW-LOBBY (via the crew stair)
  4. passengers never enter a staff-only room (in either passenger mode)
  5. every walk stair and lift links a Floor 1 room to a Floor 2 room, its ends inside them
Prints one line per check, 'GATE 17 + CREW + STAIRS: PASS|FAIL' and 'WALKMAP CHECK: PASS|FAIL' (every check).  Exit code 0 only on PASS.
"""
import json, os, sys
from collections import deque

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLAN = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'Data', 'terminal-plan.json')
p = json.load(open(PLAN, encoding='utf-8'))
rooms = {r['id']: r for r in p['rooms']}
OUTSIDE = ['KERB', 'OUTSIDE', 'APRON', 'J-1', 'J-2', 'J-3', 'J-4', 'J-9', 'J-11',
           'J-13A', 'J-13B', 'J-13C', 'J-14A', 'J-14B', 'J-15A', 'J-15B', 'J-16A', 'J-16B']
places = set(rooms) | set(OUTSIDE)


def staff_room(i): return i.startswith('F1-CREW-') or i.startswith('F2-CREW-') or rooms.get(i, {}).get('staffOnly', False)


portals = []   # (a, b, label, badge)
for d in p['doors']:
    if d['a'] in places and d['b'] in places:
        portals.append((d['a'], d['b'], d['id'], d['type'] in ('secure', 'roller')))
for s in p['stairs']:
    if s['from'] in places and s['to'] in places:
        portals.append((s['from'], s['to'], s['id'], False))
for s in p.get('walkStairs', []):
    if s.get('kind') != 'lift' and len(s.get('path', [])) >= 2 and s['from'] in places and s['to'] in places:
        portals.append((s['from'], s['to'], s['id'], bool(s.get('staff'))))
# the departures escalators: PaxFlow walks them as their own legs (Escalators.cpp), not FWalkMap portals
for l in p['lifts']:
    if l['id'] == 'E-01': portals.append((l['from'], l['to'], 'E-01 escalators', False))
adj = {x: [] for x in places}
for a, b, lab, badge in portals:
    adj[a].append((b, lab, badge)); adj[b].append((a, lab, badge))


def reach(start, who):
    """who: pax | badge | staff -> {place: (prev, portal)}"""
    seen = {start: None}; q = deque([start])
    while q:
        u = q.popleft()
        if u != start and u in OUTSIDE: continue   # never through an outside area (as FWalkMap: the apron is no way between gates)
        for v, lab, badge in adj[u]:
            if v in seen: continue
            if who != 'staff' and staff_room(v): continue
            if who == 'pax' and badge: continue
            seen[v] = (u, lab); q.append(v)
    return seen


def route(seen, t):
    out = []
    while seen.get(t):
        u, lab = seen[t]; out.append(lab); t = u
    return out[::-1]


fails = []; lines = []
gates = sorted(i for i, r in rooms.items() if r.get('kind') in ('gate1', 'gate2', 'busgate'))
for src in ('F1-HALL', 'F1-SECURITY'):
    for who in ('pax', 'badge'):
        R = reach(src, who)
        miss = [g for g in gates if g not in R]
        lines.append('1 gates from %s (%s): %d/%d%s' % (src, who, len(gates) - len(miss), len(gates), ('  MISSING ' + ', '.join(miss)) if miss else ''))
        if miss: fails.append('gates unreachable from %s (%s): %s' % (src, who, miss))
        if who == 'pax' and miss: lines.append('  (in the game PaxFlow then falls back to badge doors with a warning: passengers through staff doors)')
R17 = reach('F1-SECURITY', 'pax')
lines.append('  gate 17 route: ' + (' > '.join(route(R17, 'F1-GATE-17')) if 'F1-GATE-17' in R17 else 'NONE'))
if 'F1-GATE-17' not in R17: fails.append('gate 17 not reached by passengers without badge doors')

crew = sorted(i for i in rooms if staff_room(i))
RS = reach('OUTSIDE', 'staff')
miss = [c for c in crew if c not in RS]
lines.append('2 crew rooms from staff entrance: %d/%d%s' % (len(crew) - len(miss), len(crew), ('  MISSING ' + ', '.join(miss)) if miss else ''))
if miss: fails.append('crew rooms unreachable: %s' % miss)
if 'F1-CREW-ENTRY' in RS: lines.append('  entry route: ' + ' > '.join(route(RS, 'F1-CREW-ENTRY')))

RC = reach('F1-CREW-ENTRY', 'staff')
# the crew way up must use the crew stair and the lobby door, not the passenger side
adj_bak = adj
adj = {k: [(v, l, b) for v, l, b in vs if not (not staff_room(k) and not staff_room(v))] for k, vs in adj_bak.items()}
RC2 = reach('F1-CREW-ENTRY', 'staff'); adj = adj_bak
r3 = route(RC2, 'F2-WALK') if 'F2-WALK' in RC2 else []
ok3 = 'S-CREW' in r3 and 'D-F2-CREW-LOBBY' in r3
lines.append('3 crew route to Floor 2 walk: %s  [%s]' % ('OK' if ok3 else 'FAIL', ' > '.join(r3)))
if not ok3: fails.append('crew route does not reach D-F2-CREW-LOBBY via S-CREW')

bad = set()
for i, r in rooms.items():
    if staff_room(i): continue
    for who in ('pax', 'badge'):
        bad |= {x for x in reach(i, who) if staff_room(x)}
lines.append('4 staff rooms entered by passengers: %d' % len(bad))
if bad: fails.append('passengers enter staff rooms: %s' % sorted(bad))
open_into_staff = [d['id'] for d in p['doors'] if staff_room(d['a']) != staff_room(d['b']) and d['type'] not in ('secure', 'roller')]
lines.append('  doors from public into staff rooms that are not badge doors: %d %s' % (len(open_into_staff), open_into_staff or ''))
if open_into_staff: fails.append('non-badge doors into staff rooms: %s' % open_into_staff)


def inside(pt, r, m=0.05):
    return r['x0'] - m <= pt[0] <= r['x1'] + m and r['z0'] - m <= pt[2] <= r['z1'] + m


ws = p.get('walkStairs', [])
nst = sum(1 for s in ws if s['kind'] == 'stair'); nl = sum(1 for s in ws if s['kind'] == 'lift')
bads = []
for s in ws:
    a, b = rooms.get(s['from']), rooms.get(s['to'])
    if not a or not b or a['f'] != 1 or b['f'] != 2: bads.append(s['id'] + ' floors'); continue
    P = s['path']
    if not (inside(P[0], a) and abs(P[0][1]) < 0.1): bads.append(s['id'] + ' foot')
    if not (inside(P[-1], b) and abs(P[-1][1] - p['F2Y']) < 0.1): bads.append(s['id'] + ' top')
    if any(not (inside(q, a) or inside(q, b)) for q in P): bads.append(s['id'] + ' path leaves its rooms')
    if any(P[k + 1][1] < P[k][1] - 1e-6 for k in range(len(P) - 1)): bads.append(s['id'] + ' path goes down')
lines.append('5 walk stairs %d + lifts %d linking Floor 1 and 2: %d bad %s' % (nst, nl, len(bads), bads or ''))
if bads: fails.append('walk stair/lift faults: %s' % bads)
dead = [s['id'] for s in ws if s['kind'] == 'stair' and not s['staff'] and
        not any(v != s['from'] for v, l, bd in adj[s['to']] if l != s['id'] and not bd)]
lines.append('  spiral stairs whose Floor 2 room has no passenger door onward: %d %s' % (len(dead), dead or ''))

g17 = not [f for f in fails if 'gates unreachable' not in f] and 'F1-GATE-17' in R17
lines.append('GATE 17 + CREW + STAIRS: ' + ('PASS' if g17 else 'FAIL'))
for l in lines: print(l)
print('WALKMAP CHECK: ' + ('PASS' if not fails else 'FAIL'))
for f in fails: print('  fail: ' + f)
sys.exit(0 if not fails else 1)
