# One proof render of the pilot sunglasses on a real pilot head (to-do 399 head fit): front 3/4 + side, side by side.
# Uses the placement from Art/Sunglasses/fit.json (fit_check.py) and the head mesh F:/ADP-Work/skin2/night/<pilot>.json.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/Sunglasses/render_fit.py -- MH_060_pilot
# Head = the face mesh (skin, eyeballs, mouth). The face json also holds the eyelash CARDS (~180 small loose strips round
# the eyes); in the game they are alpha-textured hair cards, here they would render as opaque skin-coloured sheets
# ("pale feathers" at the lens corners), so they are left out of the render. Eyeballs get a plain eye material.
# The temple size (141.7 / 150 mm) and the ear-root bend + tip tuck come from fit.json.
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
name = args[0] if args else 'MH_060_pilot'
label = ('-' + args[1]) if len(args) > 1 else ''      # e.g. Male -> Sunglasses-Fit-Render-Male.png
fit = {r['name']: r for r in json.load(open(os.path.join(HERE, 'fit.json')))['pilots']}[name]
bpy.ops.wm.read_factory_settings(use_empty=True); scn = bpy.context.scene

sys.path.insert(0, HERE)
from sunglasses_dims import temple_path, HINGE, TEMPLE_SIZES
size = fit.get('temple_size', TEMPLE_SIZES[0]); suf = '' if abs(size - TEMPLE_SIZES[0]) < 1e-6 else '%d' % round(size)
def keep(n):                       # this pilot's temple size only
    if n.startswith('Temple'): return n.startswith('Temple' + suf + '_') or n.startswith('TempleTip' + suf + '_')
    return True
with bpy.data.libraries.load(os.path.join(HERE, 'Sunglasses.blend')) as (src, dst):
    dst.objects = [n for n in src.objects if keep(n)]
for o in dst.objects: scn.collection.objects.link(o)
bpy.context.view_layer.update()
def bend_mesh(o, side, b):
    # ear-root bend from fit.json, exactly as fit_check.bend(): everything behind the bend start turns down about x over
    # zone_mm in 6 steps; done in set mm (closed temple), before the end-piece pitch and spread rotations
    s = 1 if side == 'R' else -1; p, L = temple_path(s, size=size)
    C = np.array(p) + np.array([s * HINGE[0], HINGE[1], HINGE[2]]); yb = b['point_mm'][1]; n = 6
    def cpt(y):
        i = int(np.clip(np.searchsorted(-C[:, 1], -y), 1, len(C) - 1)); f = (C[i - 1, 1] - y) / (C[i - 1, 1] - C[i, 1] + 1e-12)
        return C[i - 1] + f * (C[i] - C[i - 1])
    M = np.array(o.matrix_world); V = np.array([tuple(v.co) + (1.0,) for v in o.data.vertices]) @ M.T
    v = V[:, :3] * 1000.0; ys = [yb - i * b['zone_mm'] / n for i in range(n)]
    cs = np.array([cpt(y) for y in ys]); oy = np.concatenate([v[:, 1], cs[:, 1]]); P = np.vstack([v, cs])
    a = math.radians(b['angle_deg'] / n); R = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    m0 = v[:, 1] < b.get('tuck_point_mm', b['point_mm'])[1] - 1e-9
    for i, y in enumerate(ys):
        m = oy < y - 1e-9; c = P[len(v) + i].copy(); P[m] = (P[m] - c) @ R.T + c
    tk = b.get('tuck_deg', 0.0)
    if tk:                         # tip tuck (fit_check.bend): roll about the wire's direction at the bend start
        c = np.array(b.get('tuck_point_mm', b['point_mm'])); ax = np.array(b['tuck_axis']); ax = ax / np.linalg.norm(ax)
        t = math.radians(-tk if side == 'R' else tk); K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
        Rt = np.eye(3) + math.sin(t) * K + (1 - math.cos(t)) * K @ K
        q = P[:len(v)]; q[m0] = (q[m0] - c) @ Rt.T + c
    W = np.hstack([P[:len(v)] / 1000.0, np.ones((len(v), 1))]) @ np.linalg.inv(M).T
    for vv, co in zip(o.data.vertices, W[:, :3]): vv.co = tuple(co)
for sd, b in fit.get('temple_bend', {}).items():
    if b.get('angle_deg') or b.get('tuck_deg'):
        for o in dst.objects:
            if o.name in ('Temple' + suf + '_' + sd, 'TempleTip' + suf + '_' + sd): o.data = o.data.copy(); bend_mesh(o, sd, b)
rig = bpy.data.objects.new('GlassesFit', None); scn.collection.objects.link(rig)
rig.location = Vector(fit['location_cm']) * 0.01; rig.rotation_euler = (math.radians(-fit['tilt_deg']), 0, 0)
for o in dst.objects:
    if o.parent is None: o.parent = rig
    for sd, sg in (('R', 1), ('L', -1)):   # pitch first, then spread (XYZ euler), as in fit_check.py
        if o.name == 'Temple' + suf + '_' + sd:
            o.rotation_euler.x = math.radians(fit.get('temple_pitch_deg', {}).get(sd, 0.0))
            o.rotation_euler.z = sg * math.radians(fit['temple_spread_deg'][sd])

f = json.load(open('F:/ADP-Work/skin2/night/%s.json' % name))['face']
FV, FT = np.array(f['v'], float), np.array(f['t'], int)
par = np.arange(len(FV))                                     # loose pieces (union-find over the triangle edges)
def root(i):
    while par[i] != i: par[i] = par[par[i]]; i = par[i]
    return i
for a_, b_ in np.vstack([FT[:, [0, 1]], FT[:, [1, 2]]]):
    ra, rb = root(a_), root(b_)
    if ra != rb: par[ra] = rb
lab = np.array([root(i) for i in range(len(FV))]); ids, cnt = np.unique(lab, return_counts=True); skin_id = ids[cnt.argmax()]
kind = {}
for i_, c_ in zip(ids, cnt):
    P = FV[lab == i_]; ext = np.ptp(P, 0)
    kind[i_] = 'skin' if i_ == skin_id else 'eye' if ext.min() > 2.0 else 'lash' if c_ < 150 else 'mouth'
tk_ = np.array([kind[lab[t[0]]] for t in FT]); print('HEAD_PIECES', {k: int(sum(1 for v in kind.values() if v == k)) for k in ('skin', 'eye', 'lash', 'mouth')})
keep_t = FT[tk_ != 'lash']; mat_i = (tk_[tk_ != 'lash'] == 'eye').astype(int)
me = bpy.data.meshes.new('Head'); me.from_pydata([tuple(c * 0.01 for c in v) for v in FV], [], [tuple(t) for t in keep_t])
for p, mi in zip(me.polygons, mat_i): p.use_smooth = True; p.material_index = int(mi)
skin = bpy.data.materials.new('Skin'); skin.use_nodes = True; b = skin.node_tree.nodes['Principled BSDF']
b.inputs['Base Color'].default_value = (0.55, 0.38, 0.30, 1); b.inputs['Roughness'].default_value = 0.5
me.materials.append(skin)
eyem = bpy.data.materials.new('Eye'); eyem.use_nodes = True; b = eyem.node_tree.nodes['Principled BSDF']
b.inputs['Base Color'].default_value = (0.12, 0.10, 0.09, 1); b.inputs['Roughness'].default_value = 0.1; me.materials.append(eyem)
head = bpy.data.objects.new('Head', me); scn.collection.objects.link(head)

w = bpy.data.worlds.new('W'); scn.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (0.0, 0.0, 0.0, 1)   # black background
sel = Vector(fit['sellion_cm']) * 0.01; aim = sel + Vector((0, -0.04, -0.01))
for off, e in (((0.5, 0.6, 0.4), 60), ((-0.6, 0.4, 0.2), 25), ((0.0, -0.6, 0.5), 30)):
    ld = bpy.data.lights.new('L', 'AREA'); ld.energy = e; ld.size = 0.4; lo = bpy.data.objects.new('L', ld)
    scn.collection.objects.link(lo); lo.location = aim + Vector(off); lo.rotation_euler = (aim - lo.location).to_track_quat('-Z', 'Y').to_euler()
cd = bpy.data.cameras.new('C'); cd.lens = 85; cam = bpy.data.objects.new('C', cd); scn.collection.objects.link(cam); scn.camera = cam
scn.render.engine = 'CYCLES'; scn.cycles.device = 'CPU'; scn.cycles.samples = 40
scn.render.resolution_x, scn.render.resolution_y = 1200, 900
shots = []
for i, off in enumerate(((0.30, 0.42, 0.06), (0.52, -0.04, 0.03))):   # front 3/4, side
    cam.location = aim + Vector(off); cam.rotation_euler = (aim - cam.location).to_track_quat('-Z', 'Y').to_euler()
    path = os.path.join('F:/ADP-Work/sunglasses', 'fit_%d.png' % i); scn.render.filepath = path
    bpy.ops.render.render(write_still=True); shots.append(bpy.data.images.load(path))
W, H = 1200, 900; out = bpy.data.images.new('fit', 2 * W, H)
px = np.zeros((H, 2 * W, 4), np.float32)
for i, im in enumerate(shots):
    a = np.array(im.pixels[:], np.float32).reshape(H, W, 4); px[:, i * W:(i + 1) * W] = a
out.pixels = px.ravel(); out.filepath_raw = os.path.join(HERE, 'Sunglasses-Fit-Render%s.png' % label); out.file_format = 'PNG'; out.save()
print('FIT_RENDERED', name)
