# Looks for holes in the A320 cabin: from many points inside the cabin, rays in every direction; a ray that reaches the
# aircraft itself (its skin, FlightGear's insides) before any cabin part is a gap a passenger could see through. Seen
# through a window pane or into a door's own inner face is fine. Prints the gaps grouped by place; 0 means closed.
#   python Tools/check_a320_cabin_gaps.py [--cabin Art/A320/Cabin/a320cabin.glb]
# #region ── Setup ──
import bpy, math, json, math, os, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CAB = sys.argv[sys.argv.index('--cabin') + 1] if '--cabin' in sys.argv else os.path.join(ROOT, 'Art', 'A320', 'Cabin', 'a320cabin.glb')
LAY = json.load(open(os.path.join(ROOT, 'Data', 'a320-cabin.json')))
F = LAY['floor']; SLOPE = (F['h_door4'] - F['h_door1']) / (F['s_door4'] - F['s_door1'])
zfloor = lambda s: F['h_door1'] + (s - F['s_door1']) * SLOPE
bpy.ops.wm.read_factory_settings(use_empty=True)
RANGES = []
def tree(objs, ranges=None):
    V, T = [], []
    for o in objs:
        me = o.data; me.calc_loop_triangles(); M = o.matrix_world; b = len(V)
        if ranges is not None: ranges.append((len(T), o.name))
        V += [M @ v.co for v in me.vertices]; T += [tuple(b + i for i in t.vertices) for t in me.loop_triangles]
    return BVHTree.FromPolygons(V, T)
def who(ti):
    nm = None
    for st, n in RANGES:
        if st <= ti: nm = n
    return nm
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, 'Art', 'A320', 'A320.glb'))
air = [o for o in bpy.data.objects if o.type == 'MESH' and not o.name.startswith(('CabinShellFG', 'Door', 'WindowPanesOuter'))]
AIR = tree(air, RANGES)
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
bpy.ops.import_scene.gltf(filepath=CAB)
CABT = tree([o for o in bpy.data.objects if o.type == 'MESH'])
DOORT = tree([o for o in bpy.data.objects if o.type == 'MESH' and o.name.startswith('Door')])   # the closed doors
# stray parts: cabin geometry outside the skin (beyond 2.03 m from the cabin's axis) or a wall piece reaching across
stray = {}
for o in bpy.data.objects:
    if o.type != 'MESH': continue
    for v in list(o.data.vertices)[::7]:
        p = o.matrix_world @ v.co; s_ = 5.16 - p.y
        if 3.5 < s_ < 31.0 and math.hypot(p.x, p.z - (zfloor(s_) + 0.525)) > 2.03: stray[o.name] = stray.get(o.name, 0) + 1
    if o.name.startswith('Sidewall'):
        xs = [(o.matrix_world @ v.co).x for v in o.data.vertices]
        if max(xs) - min(xs) > 0.7: stray[o.name + ' (reaches across)'] = 1
print('stray parts:', len(stray), list(stray.items())[:10])
# #endregion

# #region ── Rays ──
k = 600; i = np.arange(k) + 0.5; phi = np.arccos(1 - 2 * i / k); th = math.pi * (1 + 5 ** 0.5) * i
DIRS = [Vector((math.cos(t) * math.sin(p), math.sin(t) * math.sin(p), math.cos(p))) for t, p in zip(th, phi)]
gaps = {}
DOORS = [tuple(LAY['doors'][k]['s']) for k in ('1', '4')]
origins = []
for s in np.arange(3.70, 30.95, 0.20):
    for x in (-0.15, 0.15):
        for h in (0.25, 0.9, 1.5, 1.95): origins.append((x, s, h))
for r in LAY['rows']:                                    # from the window seats' heads too
    for x in (-1.45, 1.45): origins.append((x, r['s'] - 0.25, 1.15))
for (x, s, h) in origins:
    o = Vector((x, 5.16 - s, zfloor(s) + h))
    near, *_ = CABT.find_nearest(o)
    if near is not None and (near - o).length < 0.04: continue
    for d in DIRS:
        la, na, ia, da = AIR.ray_cast(o, d, 4.0)
        lc, nc, ic, dc = CABT.ray_cast(o, d, 4.0)
        if la is None:
            # nothing of the aircraft that way: fine only if a cabin part (a pane, a wall) is met. Otherwise the eye sees
            # straight out through a hole in the skin - the worst kind of gap
            if lc is not None or DOORT.ray_cast(o, d, 4.0)[0] is not None: continue
            far = None                                             # where the ray crosses the skin's line (2 m out)
            for k in range(1, 400):
                q = o + d * (k * 0.01); zc_ = zfloor(5.16 - q.y) + 0.525
                if math.hypot(q.x, q.z - zc_) > 2.0: far = q; break
            if far is None: continue
            hs = 5.16 - far.y; hh_ = far.z - zfloor(hs)
            if not (3.60 < hs < 30.9): continue                     # through the cockpit door or past the aft wall
            if any(d0 - 0.06 <= hs <= d1 + 0.06 for d0, d1 in DOORS) and hh_ < 1.92: continue   # out through a door opening
            key = (round(hs * 4) / 4, round((far.z - zfloor(hs)) * 5) / 5, 'L' if far.x < 0 else 'R', 'OPEN TO OUTSIDE')
            gaps[key] = gaps.get(key, 0) + 1; continue
        if lc is not None and dc <= da + 0.002: continue
        hs = 5.16 - la.y; hh = la.z - zfloor(hs)
        if any(d0 - 0.06 <= hs <= d1 + 0.06 for d0, d1 in DOORS) and hh < 1.92: continue   # the door's own frame, seen in its opening
        key = (round(hs * 4) / 4, round((la.z - zfloor(hs)) * 5) / 5, 'L' if la.x < 0 else 'R', who(ia))
        gaps[key] = gaps.get(key, 0) + 1
print('gap places:', len(gaps), ' rays:', sum(gaps.values()))
for key, n in sorted(gaps.items(), key=lambda kv: -kv[1])[:60]:
    print(f'  s {key[0]:6.2f}  h {key[1]:5.2f}  side {key[2]}  {key[3]:24s} rays {n}')
json.dump([[*k_, n] for k_, n in gaps.items()], open('/tmp/a320_gaps.json', 'w'))
# #endregion
