# One proof render of the pilot sunglasses on a real pilot head (to-do 399 head fit): front 3/4 + side, side by side.
# Uses the placement from Art/Sunglasses/fit.json (fit_check.py) and the head mesh F:/ADP-Work/skin2/night/<pilot>.json.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/Sunglasses/render_fit.py -- MH_060_pilot
# Head = the face mesh only (no eyes, brows, lashes or hair: those are separate grooms/meshes in the game).
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
name = args[0] if args else 'MH_060_pilot'
label = ('-' + args[1]) if len(args) > 1 else ''      # e.g. Male -> Sunglasses-Fit-Render-Male.png
fit = {r['name']: r for r in json.load(open(os.path.join(HERE, 'fit.json')))['pilots']}[name]
bpy.ops.wm.read_factory_settings(use_empty=True); scn = bpy.context.scene

with bpy.data.libraries.load(os.path.join(HERE, 'Sunglasses.blend')) as (src, dst):
    dst.objects = [n for n in src.objects]
for o in dst.objects: scn.collection.objects.link(o)
sys.path.insert(0, HERE)
from sunglasses_dims import temple_path, HINGE
bpy.context.view_layer.update()
def bend_mesh(o, side, b):
    # ear-root bend from fit.json, exactly as fit_check.bend(): everything behind the bend start turns down about x over
    # zone_mm in 6 steps; done in set mm (closed temple), before the end-piece pitch and spread rotations
    s = 1 if side == 'R' else -1; p, L = temple_path(s)
    C = np.array(p) + np.array([s * HINGE[0], HINGE[1], HINGE[2]]); yb = b['point_mm'][1]; n = 6
    def cpt(y):
        i = int(np.clip(np.searchsorted(-C[:, 1], -y), 1, len(C) - 1)); f = (C[i - 1, 1] - y) / (C[i - 1, 1] - C[i, 1] + 1e-12)
        return C[i - 1] + f * (C[i] - C[i - 1])
    M = np.array(o.matrix_world); V = np.array([tuple(v.co) + (1.0,) for v in o.data.vertices]) @ M.T
    v = V[:, :3] * 1000.0; ys = [yb - i * b['zone_mm'] / n for i in range(n)]
    cs = np.array([cpt(y) for y in ys]); oy = np.concatenate([v[:, 1], cs[:, 1]]); P = np.vstack([v, cs])
    a = math.radians(b['angle_deg'] / n); R = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    for i, y in enumerate(ys):
        m = oy < y - 1e-9; c = P[len(v) + i].copy(); P[m] = (P[m] - c) @ R.T + c
    W = np.hstack([P[:len(v)] / 1000.0, np.ones((len(v), 1))]) @ np.linalg.inv(M).T
    for vv, co in zip(o.data.vertices, W[:, :3]): vv.co = tuple(co)
for sd, b in fit.get('temple_bend', {}).items():
    if b.get('angle_deg'):
        for o in dst.objects:
            if o.name in ('Temple_' + sd, 'TempleTip_' + sd): o.data = o.data.copy(); bend_mesh(o, sd, b)
rig = bpy.data.objects.new('GlassesFit', None); scn.collection.objects.link(rig)
rig.location = Vector(fit['location_cm']) * 0.01; rig.rotation_euler = (math.radians(-fit['tilt_deg']), 0, 0)
for o in dst.objects:
    if o.parent is None: o.parent = rig
    for sd, sg in (('R', 1), ('L', -1)):   # pitch first, then spread (XYZ euler), as in fit_check.py
        if o.name == 'Temple_' + sd:
            o.rotation_euler.x = math.radians(fit.get('temple_pitch_deg', {}).get(sd, 0.0))
            o.rotation_euler.z = sg * math.radians(fit['temple_spread_deg'][sd])

f = json.load(open('F:/ADP-Work/skin2/night/%s.json' % name))['face']
me = bpy.data.meshes.new('Head'); me.from_pydata([tuple(c * 0.01 for c in v) for v in f['v']], [], [tuple(t) for t in f['t']])
for p in me.polygons: p.use_smooth = True
skin = bpy.data.materials.new('Skin'); skin.use_nodes = True; b = skin.node_tree.nodes['Principled BSDF']
b.inputs['Base Color'].default_value = (0.55, 0.38, 0.30, 1); b.inputs['Roughness'].default_value = 0.5
me.materials.append(skin); head = bpy.data.objects.new('Head', me); scn.collection.objects.link(head)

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
