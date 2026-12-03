# One proof render of the pilot sunglasses on a real pilot head (to-do 399 head fit): front 3/4 + side, side by side.
# Uses the placement from Art/Sunglasses/fit.json (fit_check.py) and the head mesh F:/ADP-Work/skin2/night/<pilot>.json.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/Sunglasses/render_fit.py -- MH_060_pilot
# Head = the face mesh only (no eyes, brows, lashes or hair: those are separate grooms/meshes in the game).
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__))
name = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else 'MH_060_pilot'
fit = {r['name']: r for r in json.load(open(os.path.join(HERE, 'fit.json')))['pilots']}[name]
bpy.ops.wm.read_factory_settings(use_empty=True); scn = bpy.context.scene

with bpy.data.libraries.load(os.path.join(HERE, 'Sunglasses.blend')) as (src, dst):
    dst.objects = [n for n in src.objects]
for o in dst.objects: scn.collection.objects.link(o)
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

w = bpy.data.worlds.new('W'); scn.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (0.03, 0.03, 0.035, 1)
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
out.pixels = px.ravel(); out.filepath_raw = os.path.join(HERE, 'Sunglasses-Fit-Render.png'); out.file_format = 'PNG'; out.save()
print('FIT_RENDERED', name)
