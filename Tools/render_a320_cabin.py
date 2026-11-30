# Progress renders of the A320 cabin work (Cycles, CPU). Loads the given .glb files (model frame: Blender import of
# Art/A320/A320.glb - y forward, z up, metres) and shoots the named views into Blueprints/Aircraft/A320-Cabin/Renders/.
#   python Tools/render_a320_cabin.py --glb a.glb [--glb b.glb ...] --views windows-out,windows-in [--samples 32] [--res 1280x720]
#     [--hide CabinShellFG,...]  (parts left out of the picture; FlightGear's plain cabin shell by default)
# #region ── Setup ──
import bpy, math, os, sys
from mathutils import Vector
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'Blueprints', 'Aircraft', 'A320-Cabin', 'Renders'); os.makedirs(OUT, exist_ok=True)
args = sys.argv
GLBS = [args[i + 1] for i, a in enumerate(args) if a == '--glb']
VIEWS = (args[args.index('--views') + 1] if '--views' in args else 'windows-out').split(',')
SAMPLES = int(args[args.index('--samples') + 1]) if '--samples' in args else 32
RX, RY = map(int, (args[args.index('--res') + 1] if '--res' in args else '1280x720').split('x'))
PREFIX = args[args.index('--prefix') + 1] if '--prefix' in args else 'A320'
bpy.ops.wm.read_factory_settings(use_empty=True)
for g in GLBS: bpy.ops.import_scene.gltf(filepath=g)
HIDE = (args[args.index('--hide') + 1] if '--hide' in args else 'CabinShellFG').split(',')
for o in bpy.data.objects:
    if o.name.split('.')[0] in HIDE or any(h.endswith('*') and o.name.startswith(h[:-1]) for h in HIDE): o.hide_render = True
S = lambda s: 5.16 - s          # station (m aft of the nose) -> model y
# #endregion

# #region ── Light, sky, ground ──
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = SAMPLES; sc.cycles.use_denoising = True
sc.cycles.device = 'CPU'; sc.render.resolution_x, sc.render.resolution_y = RX, RY
sc.view_settings.view_transform = 'AgX'; sc.view_settings.exposure = 0.0
w = bpy.data.worlds.new('sky'); sc.world = w; w.use_nodes = True; nt = w.node_tree
bg = nt.nodes['Background']; sky = nt.nodes.new('ShaderNodeTexSky')
try: sky.sky_type = 'NISHITA'; sky.sun_elevation = math.radians(28); sky.sun_rotation = math.radians(200)
except Exception: pass
nt.links.new(sky.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = 0.35
bpy.ops.mesh.primitive_plane_add(size=400, location=(0, -10, 0)); gnd = bpy.context.object
gm = bpy.data.materials.new('apron'); gm.use_nodes = True; gm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.18, 0.18, 0.18, 1)
gm.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = 0.9; gnd.data.materials.append(gm)
sun = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN')); sc.collection.objects.link(sun)
sun.data.energy = 3.2; sun.rotation_euler = (math.radians(55), 0, math.radians(160))
for o in bpy.data.objects:                      # glass reads as glass in Cycles
    for m in (o.data.materials if o.type == 'MESH' else []):
        if m and m.use_nodes and m.node_tree.nodes.get('Principled BSDF'):
            b = m.node_tree.nodes['Principled BSDF']
            if 'Pane' in m.name or 'Glass' in m.name:
                b.inputs['Alpha'].default_value = 0.15; b.inputs['Roughness'].default_value = 0.02
if '--cull' in args:                            # draw one side of every face, as the game does (back faces see-through)
    for m in bpy.data.materials:
        if not (m.use_nodes and m.node_tree.nodes.get('Material Output')) or not m.use_backface_culling: continue   # glTF doubleSided parts stay two-sided
        nt_ = m.node_tree; out = nt_.nodes['Material Output']; src = out.inputs['Surface'].links[0].from_socket if out.inputs['Surface'].links else None
        if src is None: continue
        geo = nt_.nodes.new('ShaderNodeNewGeometry'); tr = nt_.nodes.new('ShaderNodeBsdfTransparent'); mx = nt_.nodes.new('ShaderNodeMixShader')
        nt_.links.new(geo.outputs['Backfacing'], mx.inputs[0]); nt_.links.new(src, mx.inputs[1]); nt_.links.new(tr.outputs[0], mx.inputs[2])
        nt_.links.new(mx.outputs[0], out.inputs['Surface'])
# #endregion

# #region ── Cabin lights (for inside views) ──
def cabin_lights(s0=6.0, s1=28.0, z=5.55):
    for s in range(int(s0), int(s1) + 1, 2):
        L = bpy.data.lights.new('cab', 'AREA'); L.size = 0.6; L.size_y = 1.9; L.shape = 'RECTANGLE'; L.energy = 70; L.color = (1.0, 0.95, 0.88)
        o = bpy.data.objects.new('cab', L); o.location = (0, S(s), z); sc.collection.objects.link(o)
# #endregion

# #region ── Views ──
def shoot(name, loc, at, lens=24):
    cam = bpy.data.objects.new(name, bpy.data.cameras.new(name)); sc.collection.objects.link(cam)
    cam.data.lens = lens; cam.data.clip_start = 0.02; cam.location = loc
    d = Vector(at) - Vector(loc); cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler(); sc.camera = cam
    sc.render.filepath = os.path.join(OUT, f'{PREFIX}-{name}.png'); bpy.ops.render.render(write_still=True); print('rendered', name, flush=True)
VIEWS_DEF = {
    'windows-out': ((-4.6, S(8.6), 4.9), (-1.9, S(10.6), 4.45), 40),      # outside, left side, a row of windows close
    'windows-close': ((-2.75, S(9.3), 4.55), (-1.95, S(9.85), 4.50), 50),  # one window very close
    'windows-in': ((0.9, S(9.5), 4.65), (-1.9, S(11.5), 4.40), 26),        # inside, looking at the cut from the cabin
    'cabin-aft': ((0.0, S(6.3), 4.85), (0.0, S(20.0), 4.30), 18),          # down the aisle from the front
    'cabin-fwd': ((0.0, S(27.0), 4.95), (0.0, S(8.0), 4.35), 18),          # down the aisle from the back
    'seat-row': ((0.20, S(13.0), 4.75), (-1.30, S(11.2), 3.95), 22),        # seat rows from the aisle
    'placards': ((0.35, S(10.6), 4.70), (-1.00, S(11.9), 5.02), 30),        # row numbers on the bin lips
    'window-seat': ((-1.40, S(10.25), 4.63), (-1.95, S(9.55), 4.42), 18),   # a passenger's view from a window seat (10A)
    'galley-fwd': ((0.15, S(6.55), 4.95), (-0.35, S(3.7), 4.25), 18),       # the forward galley, lav and cockpit door
    'galley-aft': ((0.0, S(26.6), 4.95), (0.0, S(30.6), 4.3), 18),         # aft galley and lavs
    'window-macro': ((-1.40, -4.35, 4.62), (-1.96, -4.664, 4.47), 32),   # one window from close inside (seats hidden)  # one window from close inside, at an angle
    'junction-fwd': ((0.6, S(7.4), 4.9), (-1.2, S(5.6), 5.45), 20),        # where the bins and ceiling meet the door-1 area
    'junction-aft': ((0.6, S(26.6), 4.95), (-1.2, S(28.9), 5.5), 20),      # the same at the back
}
if any(v.startswith(('cabin', 'seat', 'galley', 'windows-in', 'placards', 'window-seat', 'window-macro', 'junction')) for v in VIEWS): cabin_lights()
for v in VIEWS:
    loc, at, lens = VIEWS_DEF[v]; shoot(v, loc, at, lens)
# #endregion
