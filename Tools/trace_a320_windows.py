# Traces every cabin window of the FlightGear A320 from its fuselage texture: samples the painted skin on a 3 mm grid
# around each window (ray-cast onto the skin), finds the glass edge at the half-tone between glass and paint, and writes
# the outlines (metres, model frame) to Data/a320-window-cuts.json - the cut line for the holes and the seal rings.
# Run: python Tools/trace_a320_windows.py   (Blender as a Python module)
# #region ── Setup ──
import bpy, mathutils, numpy as np, json, os
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
from skimage import measure
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, 'Art', 'A320', 'A320.glb'))
o = bpy.data.objects['Fuselage']; me = o.data; me.calc_loop_triangles(); M = o.matrix_world
verts = [M @ v.co for v in me.vertices]
bvh = BVHTree.FromPolygons(verts, [t.vertices[:] for t in me.loop_triangles])
uvl = me.uv_layers[0].data
img = [n for n in me.materials[0].node_tree.nodes if n.type == 'TEX_IMAGE'][0].image
W, H = img.size; PX = np.array(img.pixels[:]).reshape(H, W, 4)
# #endregion

# #region ── Sampling the painted skin ──
def sample(y, z, side):
    loc, nor, i, d = bvh.ray_cast(mathutils.Vector((5 * side, y, z)), mathutils.Vector((-side, 0, 0)))
    if loc is None: return None, None
    t = me.loop_triangles[i]; a, b, c = [verts[v] for v in t.vertices]
    ua, ub, uc = [mathutils.Vector((*uvl[l].uv, 0)) for l in t.loops]
    uv = barycentric_transform(loc, a, b, c, ua, ub, uc)
    fx, fy = (uv.x % 1) * W - 0.5, (uv.y % 1) * H - 0.5          # bilinear, sub-pixel
    x0, y0 = int(np.floor(fx)), int(np.floor(fy)); tx, ty = fx - x0, fy - y0
    g = lambda yy, xx: PX[yy % H, xx % W, :3].mean()
    v = (g(y0, x0) * (1 - tx) * (1 - ty) + g(y0, x0 + 1) * tx * (1 - ty) + g(y0 + 1, x0) * (1 - tx) * ty + g(y0 + 1, x0 + 1) * tx * ty)
    return v, loc
def coarse(side):
    ys = np.arange(3.0, -27.0, -0.005); out = []; run = None
    for y in ys:
        zc = 4.46 + (0.08 * (-y - 3) / 20 if y < -3 else 0)
        dark = min((sample(y, zc + dz, side)[0] or 1) for dz in (-0.05, 0, 0.05)) < 0.72
        if dark and run is None: run = [y, y]
        elif dark: run[1] = y
        elif run is not None:
            if run[0] - run[1] > 0.12: out.append(((run[0] + run[1]) / 2, zc))
            run = None
    return out
# #endregion

# #region ── Tracing each window ──
STEP = 0.003
res = {'note': 'Cabin window cut outlines traced from the fuselage texture (Tools/trace_a320_windows.py). Frame: Blender import of Art/A320/A320.glb, metres; y forward, z up; station s = 5.16 - y. Each outline is the half-tone edge between painted glass and paint, as (y, z) points on the skin seen from the side; x is the skin there.', 'windows': []}
for side, nm in ((-1, 'L'), (1, 'R')):
    for k, (yc, zc) in enumerate(coarse(side)):
        ys = np.arange(yc + 0.30, yc - 0.30, -STEP); zs = np.arange(zc - 0.32, zc + 0.32, STEP)
        G = np.ones((len(zs), len(ys))); X = np.zeros_like(G)
        for i, z in enumerate(zs):
            for j, y in enumerate(ys):
                v, loc = sample(y, z, side)
                if v is not None: G[i, j] = v; X[i, j] = loc.x
        glass = np.percentile(G, 5); paint = np.percentile(G, 80); lvl = (glass + paint) / 2
        cs = [c for c in measure.find_contours(G, lvl) if len(c) > 40]
        if not cs: continue
        # the window: the closed contour nearest the middle
        mid = np.array([len(zs) / 2, len(ys) / 2])
        c = min(cs, key=lambda c: np.linalg.norm(c.mean(0) - mid))
        pts = [(round(float(yc + 0.30 - p[1] * STEP), 4), round(float(zc - 0.32 + p[0] * STEP), 4)) for p in c[::2]]
        py = [p[0] for p in pts]; pz = [p[1] for p in pts]
        res['windows'].append(dict(side=nm, index=k, s=round(5.16 - (max(py) + min(py)) / 2, 3), width=round(max(py) - min(py), 3), height=round(max(pz) - min(pz), 3),
                                   x=round(float(np.median(X[X != 0])), 4), glass=round(float(glass), 3), paint=round(float(paint), 3), outline=pts))
        print(nm, k, res['windows'][-1]['s'], res['windows'][-1]['width'], res['windows'][-1]['height'], len(pts), flush=True)
# #region ── Windows the texture paints only in part ──
# On the right side aft (8 windows) the texture's UV seam cuts the painted window's top off, so the model shows a flat-
# topped window there. Those take the matching left window's outline (moved to their own place): the hole is cut to the
# full real shape and removes the half-painted one, so nothing is doubled.
def fix_partial(res):
    L = [w for w in res['windows'] if w['side'] == 'L']
    for w in res['windows']:
        if w['side'] == 'R' and w['height'] < 0.30:
            m = min(L, key=lambda x: abs(x['s'] - w['s']))
            dy = (5.16 - w['s']) - (5.16 - m['s']); top = max(p[1] for p in w['outline']); mtop = max(p[1] for p in m['outline'])
            dz = (min(p[1] for p in w['outline']) - min(p[1] for p in m['outline']))
            w['outline'] = [(round(p[0] + dy, 4), round(p[1] + dz, 4)) for p in m['outline']]
            w['width'], w['height'] = m['width'], m['height']; w['from'] = f"left window at s {m['s']} (texture paints this one only in part)"
fix_partial(res)
# #endregion
json.dump(res, open(os.path.join(ROOT, 'Data', 'a320-window-cuts.json'), 'w'), indent=1)
print('windows', len(res['windows']))
# #endregion
