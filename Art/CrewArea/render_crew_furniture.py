"""To-do 406 C2 check renders: the crew section's shells + its furniture where crew_furnish.py puts it, lit by the
ceiling lamps only (Eevee), cameras standing in the rooms at eye height ->
F:/ADP-Export/crewarea/build-lockers.png, build-showers.png, build-security.png
   F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/render_crew_furniture.py"""
import bpy, math, os, sys
from mathutils import Matrix
HERE = os.path.dirname(os.path.abspath(__file__)); ANNEX = os.path.join(os.path.dirname(HERE), 'TerminalAnnex')
sys.path.insert(0, HERE); import crew_geom as C, crew_furnish as FU
OUT = 'F:/ADP-Export/crewarea'
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def load(n):
    bpy.ops.import_scene.fbx(filepath=os.path.join(ANNEX, n + '.fbx'))
    o = bpy.context.selected_objects[0]; o.name = n
    return o


for n in ('crew_solid', 'crew_glass', 'crew_lifts', 'tf_shell_solid', 'tf_floor'):
    o = load(n)
    if n == 'crew_lifts': o.location = (-C.LIFT_X1, -C.LIFT_Z, 0.0)
PROTO = {}


def place(it, M, top):
    x, y, z = it['p'] if top else it['l']
    T = Matrix.Translation((-x, -z, y) if top else (x, y, z)) @ Matrix.Rotation(math.radians(it.get('yaw', 0)), 4, 'Z')
    M = T if top else M @ T
    a = it.get('asset')
    if a:
        if a not in PROTO: PROTO[a] = load(a); PROTO[a].hide_render = True; PROTO[a].hide_set(True)
        p = PROTO[a]; o = bpy.data.objects.new(a, p.data); sc.collection.objects.link(o); o.matrix_world = M @ p.matrix_world
    for k in it.get('kids', []): place(k, M, False)


for room, items in FU.all_rooms():
    for it in items: place(it, None, True)

RULES = [('crewPaintClay', (0.40, 0.17, 0.10), 0.0, 0.85), ('crewPaintDeep', (0.04, 0.05, 0.07), 0.0, 0.85),
         ('crewPaint', (0.62, 0.55, 0.44), 0.0, 0.85), ('crewVinyl', (0.25, 0.23, 0.2), 0.0, 0.5), ('walnut', (0.12, 0.06, 0.03), 0.0, 0.45),
         ('leatherBlack', (0.02, 0.02, 0.02), 0.0, 0.45), ('leather', (0.28, 0.13, 0.06), 0.0, 0.45), ('fabricBlue', (0.05, 0.09, 0.2), 0.0, 0.9),
         ('fabricTeal', (0.03, 0.15, 0.15), 0.0, 0.9), ('fabricRust', (0.35, 0.1, 0.04), 0.0, 0.9), ('carpetBlue', (0.04, 0.06, 0.13), 0.0, 1.0),
         ('carpetGrey', (0.14, 0.14, 0.15), 0.0, 1.0), ('yellow', (0.8, 0.6, 0.02), 0.0, 0.5), ('plant', (0.05, 0.2, 0.04), 0.0, 0.6),
         ('soil', (0.06, 0.04, 0.03), 0.0, 1.0), ('WoodFloor', (0.35, 0.2, 0.1), 0.0, 0.4), ('l_FF', (1.0, 0.8, 0.5), 0.0, 0.5),
         ('glass', (0.75, 0.85, 0.9), 0.0, 0.05), ('chrome', (0.9, 0.9, 0.9), 1.0, 0.08), ('liftMirror', (0.95, 0.95, 0.95), 1.0, 0.02),
         ('steel', (0.62, 0.63, 0.65), 1.0, 0.35), ('brass', (0.85, 0.65, 0.3), 1.0, 0.25), ('navy', (0.04, 0.07, 0.18), 0.3, 0.4),
         ('offwhite', (0.82, 0.82, 0.8), 0.0, 0.4), ('tileDark', (0.2, 0.2, 0.22), 0.0, 0.3), ('tile', (0.62, 0.63, 0.63), 0.0, 0.2),
         ('oak', (0.55, 0.37, 0.2), 0.0, 0.5), ('marbleDark', (0.1, 0.1, 0.11), 0.0, 0.15), ('whiteGloss', (0.95, 0.95, 0.95), 0.0, 0.1),
         ('rubber', (0.03, 0.03, 0.03), 0.0, 0.8), ('dark', (0.06, 0.06, 0.07), 0.0, 0.5), ('black', (0.01, 0.01, 0.01), 0.0, 0.5),
         ('screenBlack', (0.01, 0.01, 0.015), 0.0, 0.1), ('signGreen', (0.1, 0.8, 0.2), 0.0, 0.4), ('signRed', (0.8, 0.05, 0.05), 0.0, 0.4),
         ('fabricGrey', (0.25, 0.25, 0.27), 0.0, 0.9), ('terrazzo', (0.72, 0.7, 0.66), 0.0, 0.3), ('concrete', (0.55, 0.55, 0.55), 0.0, 0.8),
         ('plaster', (0.6, 0.58, 0.54), 0.0, 0.8), ('white', (0.65, 0.65, 0.65), 0.0, 0.6), ('carpet', (0.3, 0.32, 0.38), 0.0, 1.0)]
for m in bpy.data.materials:
    m.use_nodes = True; b = m.node_tree.nodes.get('Principled BSDF')
    if not b: continue
    for k, c, met, rough in RULES:
        if k.lower() in m.name.lower():
            b.inputs['Base Color'].default_value = c + (1.0,); b.inputs['Metallic'].default_value = met; b.inputs['Roughness'].default_value = rough
            if k == 'glass': b.inputs['Alpha'].default_value = 0.18; m.surface_render_method = 'BLENDED'
            if k == 'l_FF': b.inputs['Emission Color'].default_value = (1.0, 0.8, 0.5, 1.0); b.inputs['Emission Strength'].default_value = 4.0
            if k == 'tile':          # 300 mm tiles with grey joints (the boxes carry metre UVs)
                nt = m.node_tree; bt = nt.nodes.new('ShaderNodeTexBrick'); bt.offset = 0.0
                bt.inputs['Color1'].default_value = c + (1.0,); bt.inputs['Color2'].default_value = tuple(v * 0.96 for v in c) + (1.0,)
                bt.inputs['Mortar'].default_value = (0.3, 0.3, 0.3, 1.0); bt.inputs['Scale'].default_value = 1.0
                bt.inputs['Mortar Size'].default_value = 0.003; bt.inputs['Brick Width'].default_value = 0.3; bt.inputs['Row Height'].default_value = 0.3
                nt.links.new(bt.outputs['Color'], b.inputs['Base Color'])
            break

for room, pts in [('CHG-%d' % k, [((a + b) / 2, z) for z in (10.5, 15.5)]) for k, (a, b) in enumerate(C.changing(k) for k in range(6))] + \
        [(r, [(x, z) for x in [r0 + (r1 - r0) * (i + 0.5) / max(1, round((r1 - r0) / 4.5)) for i in range(max(1, round((r1 - r0) / 4.5)))]
                 for z in [q0 + (q1 - q0) * (j + 0.5) / max(1, round((q1 - q0) / 4.5)) for j in range(max(1, round((q1 - q0) / 4.5)))]])
         for r, r0, q0, r1, q1 in [('LOUNGE', C.XS1, C.ZC1, C.XK, C.ZN), ('KITCHEN', C.XK, C.ZC1, C.XR, C.ZN), ('BRIEF', C.XW, C.ZC1, C.XS0, C.ZK),
                                   ('REST', C.XR, C.ZL, C.XE, C.ZN), ('CORR', C.XW, C.ZC0, C.XE, C.ZC1)]] +         [('ENTRY', [(C.XW + (C.XC - C.XW) * (i + 0.5) / 3, C.ZS + (C.ZC0 - C.ZS) * (j + 0.5) / 2) for i in range(3) for j in range(2)])]:
    for x, z in pts:
        L = bpy.data.lights.new('lamp', 'AREA'); L.size, L.size_y, L.shape = 1.2, 0.6, 'RECTANGLE'; L.energy = 120 if room == 'REST' else 170; L.color = (1.0, 0.93, 0.82)
        o = bpy.data.objects.new('lamp', L); sc.collection.objects.link(o); o.location = (-x, -z, 3.12 if room == 'REST' else 5.30)
sc.world = bpy.data.worlds.new('w'); sc.world.color = (0.02, 0.02, 0.025)
sc.render.engine = 'BLENDER_EEVEE_NEXT'; sc.eevee.taa_render_samples = 48
try: sc.eevee.use_raytracing = True
except Exception: pass
sc.view_settings.view_transform = 'AgX'; sc.view_settings.exposure = -0.4
sc.render.resolution_x, sc.render.resolution_y = 1800, 1100
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.lens = 16; cam.data.clip_start = 0.05; cam.data.clip_end = 120
x0, x1 = C.changing(0)
for name, (px, py, pz), pitch, yaw in [('build-lockers', (x0 + 4.2, 1.65, 16.9), 84, 8),
                                       ('build-showers', (x0 + 2.6, 1.6, 10.0), 86, 125),
                                       ('build-security', (-229.6, 1.7, 9.2), 86, -133),
                                       ('build-lockers-close', (x0 + 1.2, 1.45, 9.9), 78, 28),
                                       ('build-wc', (x0 + 3.6, 1.6, 13.6), 86, -128),
                                       ('build-lockers-finished', (x0 + 4.2, 1.65, 16.9), 84, 8),
                                       ('build-lounge', (-199.5, 1.7, 23.0), 84, -140),
                                       ('build-kitchen', (-196.6, 1.6, 33.0), 84, 140),
                                       ('build-briefing', (-234.0, 1.7, 37.6), 80, -40),
                                       ('build-rest', (-185.1, 1.6, 25.0), 86, 180)]:
    if len(sys.argv) > 1 and sys.argv[-1] == 'build-c3' and name not in ('build-lockers-finished', 'build-lounge', 'build-kitchen', 'build-briefing', 'build-rest'): continue
    if len(sys.argv) > 1 and sys.argv[-1].startswith('build-') and name != sys.argv[-1] and sys.argv[-1] not in ('build-extra', 'build-c3'): continue
    if sys.argv[-1] == 'build-extra' and name in ('build-lockers', 'build-showers', 'build-security'): continue
    cam.location = (-px, -pz, py); cam.rotation_euler = (math.radians(pitch), 0, math.radians(yaw))
    sc.render.filepath = '%s/%s.png' % (OUT, name); bpy.ops.render.render(write_still=True)
    print('ADP_RENDER', name)
