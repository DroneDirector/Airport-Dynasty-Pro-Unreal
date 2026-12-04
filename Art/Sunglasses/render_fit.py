# One proof render of the pilot sunglasses on a real pilot head (to-do 399 head fit): front 3/4, side R, side L, side by side.
# Uses the placement from Art/Sunglasses/fit.json (fit_check.py) and the head mesh F:/ADP-Work/skin2/night/<pilot>.json.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/Sunglasses/render_fit.py -- MH_060_pilot [Label] [--out4k F:/ADP-Pictures/sunglasses/fit_060.png]
# Head = the face mesh (skin, eyeballs, mouth). The face json also holds the eyelash CARDS (~180 small loose strips round
# the eyes); in the game they are alpha-textured hair cards, here they would render as opaque skin-coloured sheets
# ("pale feathers" at the lens corners), so they are left out of the render. Eyeballs get a plain eye material.
# The temple size (141.7 / 150 / 155 mm), ear-root bend, tip tuck, pitch, spread, tilt and location come from fit.json and are
# applied ONLY by sunglasses_pose.pose_record (the same function fit_check.py checks with). The tip points read back from
# the scene go to F:/ADP-Work/sunglasses/render_tips/<pilot>.json; `python -I fit_check.py --verify` asserts they match.
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
OUT4K = None                                      # --out4k <png>: one 3840x2160 sheet (2x2: front 3/4, side R, side L, back)
if '--out4k' in args: i_ = args.index('--out4k'); OUT4K = args[i_ + 1]; del args[i_:i_ + 2]
name = args[0] if args else 'MH_060_pilot'
label = ('-' + args[1]) if len(args) > 1 else ''      # e.g. Male -> Sunglasses-Fit-Render-Male.png
fit = {r['name']: r for r in json.load(open(os.path.join(HERE, 'fit.json')))['pilots']}[name]
bpy.ops.wm.read_factory_settings(use_empty=True); scn = bpy.context.scene

sys.path.insert(0, HERE)
import sunglasses_pose as SP                       # THE placement shared with fit_check.py (and later Unreal)
from sunglasses_dims import TEMPLE_SIZES
size = fit.get('temple_size', TEMPLE_SIZES[0]); suf = SP.suffix(size)
def keep(n):                       # this pilot's temple size only
    if n.startswith('Temple'): return n.startswith('Temple' + suf + '_') or n.startswith('TempleTip' + suf + '_')
    return True
with bpy.data.libraries.load(os.path.join(HERE, 'Sunglasses.blend')) as (src, dst):
    dst.objects = [n for n in src.objects if keep(n)]
for o in dst.objects: scn.collection.objects.link(o)
bpy.context.view_layer.update()
# set mm of every part as built (the .blend), checked against parts.json (what fit_check.py fits): a stale .blend stops here
PJ = json.load(open('F:/ADP-Work/sunglasses/parts.json')); parts = {}
for o in dst.objects:
    M = np.array(o.matrix_world); v = (np.array([tuple(x.co) + (1.0,) for x in o.data.vertices]) @ M.T)[:, :3] * 1000.0
    d = float(np.abs(v - np.array(PJ[o.name]['v'])).max()); assert d < 0.01, '%s: .blend differs from parts.json by %.3f mm' % (o.name, d)
    parts[o.name] = (v, M[:3, 3] * 1000.0)
posed = SP.pose_record(fit, parts)                 # head mm
for o in dst.objects: o.data = o.data.copy(); o.parent = None
for o in dst.objects:
    o.matrix_world = Matrix.Identity(4)
    for x, co in zip(o.data.vertices, posed[o.name] / 1000.0): x.co = tuple(co)
bpy.context.view_layer.update()
# read the tips back from the scene as it is rendered and keep them for fit_check.py --verify (rendered tip = checked tip)
low = {}
for sd in 'RL':
    o = bpy.data.objects['TempleTip' + suf + '_' + sd]; M = np.array(o.matrix_world)
    w = (np.array([tuple(x.co) + (1.0,) for x in o.data.vertices]) @ M.T)[:, :3] * 1000.0; low[sd] = [float(c) for c in SP.tip_low(w)]
    chk = fit['tips'][sd].get('tip_low_mm')
    if chk: assert np.linalg.norm(np.array(low[sd]) - chk) < 0.1, 'rendered tip %s differs from fit.json' % sd
os.makedirs('F:/ADP-Work/sunglasses/render_tips', exist_ok=True)
json.dump({'fit_key': SP.fit_key(fit), 'tip_low_mm': low}, open('F:/ADP-Work/sunglasses/render_tips/%s.json' % name, 'w'))
print('RENDER_TIPS', name, {k: [round(c, 1) for c in v] for k, v in low.items()})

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
for off, e in (((0.5, 0.6, 0.4), 60), ((-0.6, 0.4, 0.2), 25), ((0.0, -0.6, 0.5), 30), ((-0.5, -0.1, 0.3), 35)):
    ld = bpy.data.lights.new('L', 'AREA'); ld.energy = e; ld.size = 0.4; lo = bpy.data.objects.new('L', ld)
    scn.collection.objects.link(lo); lo.location = aim + Vector(off); lo.rotation_euler = (aim - lo.location).to_track_quat('-Z', 'Y').to_euler()
cd = bpy.data.cameras.new('C'); cd.lens = 85; cam = bpy.data.objects.new('C', cd); scn.collection.objects.link(cam); scn.camera = cam
scn.render.engine = 'CYCLES'; scn.cycles.device = 'CPU'; scn.cycles.samples = 40
W, H = (1920, 1080) if OUT4K else (1200, 900)
scn.render.resolution_x, scn.render.resolution_y = W, H
shots = []
back = aim + Vector((0, -0.03, -0.008))                         # side views aim between the eye and the ear: whole ear in frame
views = ((aim, (0.30, 0.42, 0.06)), (back, (0.50, -0.02, 0.02)), (back, (-0.50, -0.02, 0.02)))   # front 3/4, side R (+x), side L (-x)
if OUT4K: views = views + ((aim + Vector((0, -0.08, -0.01)), (0.0, -0.62, 0.10)),)               # from behind: both tips behind the ears
for i, (tg, off) in enumerate(views):
    cam.location = tg + Vector(off); cam.rotation_euler = (tg - cam.location).to_track_quat('-Z', 'Y').to_euler()
    path = os.path.join('F:/ADP-Work/sunglasses', 'fit_%s_%d.png' % (name, i)); scn.render.filepath = path
    bpy.ops.render.render(write_still=True); shots.append(bpy.data.images.load(path))
if OUT4K:                                                      # 2x2 sheet; Blender pixel rows run bottom-up
    out = bpy.data.images.new('fit', 2 * W, 2 * H); px = np.zeros((2 * H, 2 * W, 4), np.float32)
    for i, im in enumerate(shots):
        r_, c_ = 1 - i // 2, i % 2; px[r_ * H:(r_ + 1) * H, c_ * W:(c_ + 1) * W] = np.array(im.pixels[:], np.float32).reshape(H, W, 4)
    out.pixels = px.ravel(); os.makedirs(os.path.dirname(OUT4K), exist_ok=True); out.filepath_raw = OUT4K; out.file_format = 'PNG'; out.save()
    print('FIT_RENDERED_4K', name, OUT4K); sys.exit(0)
out = bpy.data.images.new('fit', len(shots) * W, H)
px = np.zeros((H, len(shots) * W, 4), np.float32)
for i, im in enumerate(shots):
    a = np.array(im.pixels[:], np.float32).reshape(H, W, 4); px[:, i * W:(i + 1) * W] = a
out.pixels = px.ravel(); out.filepath_raw = os.path.join(HERE, 'Sunglasses-Fit-Render%s.png' % label); out.file_format = 'PNG'; out.save()
print('FIT_RENDERED', name)
