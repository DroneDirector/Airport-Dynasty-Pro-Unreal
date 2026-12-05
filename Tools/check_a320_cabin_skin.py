# Checks that no A320 cabin part pokes out through the fuselage skin: every point of every cabin part (each vertex and
# each face middle) must lie at least 10 mm inside the outer skin. The outer skin is the fuselage, the four door panels
# and the outer window panes (the cabin's own CabinShellFG is not skin; nor are the window seals: they reach ~35 mm
# into the hole and the reveals meet them there on purpose). A point is measured two ways:
#   - along the ray from the cabin axis out through the point: the nearest outward-facing skin face minus the point's own
#     distance (where that ray meets a seam or cut, the nearer of two rays a hair to either side)
#   - its straight distance to the nearest fuselage/door face (catches a point lying on or just through a sloping skin)
# Prints one line per part (worst margin in mm, points closer than 10 mm) and the total; 0 means every part is inside.
#   blender -b --python Tools/check_a320_cabin_skin.py -- [cabin.glb] [aircraft.glb]
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
CAB = args[0] if len(args) > 0 else os.path.join(ROOT, 'Art', 'A320', 'Cabin', 'a320cabin.glb')
AIR = args[1] if len(args) > 1 else os.path.join(ROOT, 'Art', 'A320', 'A320.glb')
LAY = json.load(open(os.path.join(ROOT, 'Data', 'a320-cabin.json')))
F = LAY['floor']; SLOPE = (F['h_door4'] - F['h_door1']) / (F['s_door4'] - F['s_door1']); HC = LAY['centre_above_floor']
zfloor = lambda s: F['h_door1'] + (s - F['s_door1']) * SLOPE
NEED = 0.010
ONLY = tuple(os.environ.get('ADP_SKIN_ONLY', '').split(',')) # parts to check (name starts), all by default; lists their close points
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=AIR)
SKIN_NAMES = ('Fuselage', 'DoorL1', 'DoorR1', 'DoorL4', 'DoorR4', 'WindowPanesOuter')
def tree(names):
    V, T = [], []
    for o in bpy.data.objects:
        if o.type != 'MESH' or o.name not in names: continue
        me = o.data; me.calc_loop_triangles(); b = len(V)
        V += [o.matrix_world @ v.co for v in me.vertices]; T += [tuple(b + i for i in t.vertices) for t in me.loop_triangles]
    return BVHTree.FromPolygons(V, T)
SKIN = tree(SKIN_NAMES)
SHEET = tree(SKIN_NAMES[:5])     # the straight distance is to the metal skin only: not the panes
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)

def skin_out(s, ang):
    """Nearest outward-facing skin face from the cabin axis at station s, angle ang; where that ray finds none or a far one
    (a seam, a window cut) the nearer of two rays a hair to either side."""
    o = Vector((0, 5.16 - s, zfloor(s) + HC)); rays = []
    for da in (0.0, -0.03, 0.03):
        d = Vector((math.cos(ang + da), 0, math.sin(ang + da))); p = o + d * 0.9; r = None
        for _ in range(12):
            loc, n, i, dist = SKIN.ray_cast(p, d, 2.0)
            if loc is None: break
            if n.dot(d) > 0: r = (loc - o).length; break
            p = loc + d * 0.002
        rays.append(r)
    side = [r for r in rays[1:] if r is not None]; best = rays[0]
    if side and (best is None or best > min(side) + 0.03): best = min(side)
    return best

bpy.ops.import_scene.gltf(filepath=CAB)
total, rows, noskin = 0, [], 0
for o in sorted(bpy.data.objects, key=lambda o: o.name):
    if o.type != 'MESH' or not o.name.startswith(ONLY): continue
    me = o.data; Mw = o.matrix_world
    pts = [Mw @ v.co for v in me.vertices] + [Mw @ p.center for p in me.polygons]
    worst, bad, ns = 9.0, 0, 0
    for p in pts:
        s = 5.16 - p.y; h = p.z - zfloor(s); r = math.hypot(p.x, h - HC)
        if r < 0.9: continue
        ang = math.atan2(h - HC, p.x); rs = skin_out(s, ang)
        if rs is None:                  # the ray leaves through a gap (a window seal ring): judge by the straight distance only
            noskin += 1; ns += 1; loc, n, i, dist = SHEET.find_nearest(p, 0.05)
            m = 0.05 if loc is None else dist
            din = Vector((-p.x, 0, HC - h)).normalized()      # ...and inward: an outer skin face met from outside = the point is out
            loc, n, i, dist = SKIN.ray_cast(p, din, r - 0.5)
            if loc is not None and n.dot(din) < 0: m = -dist
        else: m = rs - r
        if m < 0.05:
            loc, n, i, dist = SHEET.find_nearest(p, 0.05)
            if loc is not None: m = min(m, dist) if m > 0 else m
        worst = min(worst, m)
        if m < NEED:
            bad += 1
            if ONLY != ('',): print('SKINPOINT %s s %.3f h %.3f r %.3f margin %.1f mm skin-ray %s' % (o.name, s, h, r, m * 1000, rs is not None))
    total += bad
    if worst < 0.05 or bad or ns: rows.append((worst, o.name, bad, ns))
for worst, n, bad, ns in sorted(rows):
    print('SKINCHECK %-28s worst %7.1f mm  points closer than 10 mm: %d  no skin on the ray: %d' % (n, worst * 1000, bad, ns), flush=True)
print('SKINCHECK parts within 5 cm of the skin: %d; points with no skin found on their ray: %d' % (len(rows), noskin))
print('SKINCHECK TOTAL points closer than 10 mm to the skin or outside it: %d' % total, flush=True)
