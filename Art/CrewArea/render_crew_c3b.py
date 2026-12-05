"""To-do 406 C3b check renders (Eevee, lit by crew_geom.LAMPS under the suspended ceilings; rest + sleep dim and warm):
F:/ADP-Export/crewarea/c3b-lounge.png, c3b-ops.png, c3b-rest.png, c3b-sleep.png, c3b-quiet.png, c3b-fitness.png and
c3b-overview.png (top-down, cut at 2.6 m, room names on it).
   F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/render_crew_c3b.py [-- name]"""
import os, sys, math
HERE = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(HERE, 'render_crew_furniture.py'), encoding='utf-8').read()
exec(_src[:_src.index('for m in bpy.data.materials:')])
RULES.insert(0, ('fids', (0.05, 0.12, 0.35), 0.0, 0.3))
exec(_src[_src.index('for m in bpy.data.materials:'):_src.index('for room, pts in')])
for m in bpy.data.materials:
    if 'fids' in m.name.lower():
        b = m.node_tree.nodes.get('Principled BSDF'); b.inputs['Emission Color'].default_value = (0.25, 0.45, 0.9, 1.0)
        b.inputs['Emission Strength'].default_value = 1.5
for room, f, y, pts in C.LAMPS:
    if f != 1: continue
    dim = room in C.DIM_ROOMS
    for x, z in pts:
        L = bpy.data.lights.new('lamp', 'AREA'); L.size, L.size_y, L.shape = 1.2, 0.6, 'RECTANGLE'
        L.energy = 70 if dim else 140; L.color = (1.0, 0.78, 0.55) if dim else (1.0, 0.95, 0.88)
        o = bpy.data.objects.new('lamp', L); sc.collection.objects.link(o); o.location = (-x, -z, y - 0.03)
# the ceiling panels themselves (in the game BabylonModel.cpp makes them from the box#lamp nodes)
pm = bpy.data.materials.new('panel'); pm.use_nodes = True; pb = pm.node_tree.nodes.get('Principled BSDF')
pb.inputs['Emission Color'].default_value = (1.0, 0.95, 0.88, 1.0); pb.inputs['Emission Strength'].default_value = 6.0
for room, f, y, pts in C.LAMPS:
    if f != 1: continue
    for x, z in pts:
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(-x, -z, y - 0.016)); o = bpy.context.active_object
        o.scale = (1.2, 0.6, 1); o.rotation_euler = (math.pi, 0, 0); o.data.materials.append(pm)
        if room in C.DIM_ROOMS: o.active_material = pm
sc.world = bpy.data.worlds.new('w'); sc.world.color = (0.02, 0.02, 0.025)
sc.render.engine = 'BLENDER_EEVEE_NEXT'; sc.eevee.taa_render_samples = 48
try: sc.eevee.use_raytracing = True
except Exception: pass
sc.view_settings.view_transform = 'AgX'; sc.view_settings.exposure = -0.2
sc.render.resolution_x, sc.render.resolution_y = 1800, 1100
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.lens = 15; cam.data.clip_start = 0.05; cam.data.clip_end = 120
ONLY = sys.argv[-1] if sys.argv[-1].startswith('c3b-') else None
for name, (px, py, pz), pitch, yaw in [('c3b-lounge', (-197.6, 1.65, 38.6), 84, -142),
                                       ('c3b-ops', (-214.7, 1.65, 21.6), 84, -128),
                                       ('c3b-rest', (-185.1, 1.6, 24.6), 84, 180),
                                       ('c3b-sleep', (-190.5, 1.6, 38.6), 82, 128),
                                       ('c3b-quiet', (-229.5, 1.6, 33.6), 82, -140 + 270),
                                       ('c3b-fitness', (-214.7, 1.65, 42.6), 82, -128)]:
    if ONLY and name != ONLY: continue
    cam.location = (-px, -pz, py); cam.rotation_euler = (math.radians(pitch), 0, math.radians(yaw))
    sc.render.filepath = '%s/%s.png' % (OUT, name); bpy.ops.render.render(write_still=True)
    print('ADP_RENDER', name)
if ONLY and ONLY != 'c3b-overview': raise SystemExit
# overview: everything over 2.6 m cut away, top-down, north up, the room names
import bmesh
for o in [o for o in sc.objects if o.type == 'MESH']:
    if o.hide_render: continue
    if o.data.users > 1: o.data = o.data.copy()
    bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 2.6), plane_no=(0, 0, 1), clear_outer=True)
    bm.transform(o.matrix_world.inverted()); bm.to_mesh(o.data); bm.free()
txt = bpy.data.materials.new('label'); txt.use_nodes = True
tb = txt.node_tree.nodes.get('Principled BSDF'); tb.inputs['Base Color'].default_value = (1, 1, 0.2, 1)
tb.inputs['Emission Color'].default_value = (1, 1, 0.2, 1); tb.inputs['Emission Strength'].default_value = 3.0
for (rid, f, name, x0, z0, x1, z1, *_r) in C.ROOMS:
    if f != 1 or x1 < -243 or z0 < 7: continue
    w, d = x1 - x0, z1 - z0
    lab = rid.replace('F1-CREW-', '').replace('CHG-', '') + '\n%.0f x %.0f m' % (w, d)
    cu = bpy.data.curves.new('t', 'FONT'); cu.body = lab; cu.align_x = 'CENTER'; cu.align_y = 'CENTER'
    cu.size = 0.75 if min(w, d) > 6 else 0.42
    t = bpy.data.objects.new('t', cu); sc.collection.objects.link(t); t.data.materials.append(txt)
    t.location = (-(x0 + x1) / 2, -(z0 + z1) / 2, 2.7); t.rotation_euler = (0, 0, math.pi)
sun = bpy.data.lights.new('sun', 'SUN'); sun.energy = 2.0; so = bpy.data.objects.new('sun', sun); sc.collection.objects.link(so)
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 70.0; cam.data.clip_start = 0.01; cam.data.clip_end = 300
cam.location = (210.0, -30.5, 60.0); cam.rotation_euler = (0, 0, math.pi)
sc.render.resolution_x, sc.render.resolution_y = 1800, 1300
sc.render.filepath = OUT + '/c3b-overview.png'; bpy.ops.render.render(write_still=True)
print('ADP_RENDER c3b-overview')
