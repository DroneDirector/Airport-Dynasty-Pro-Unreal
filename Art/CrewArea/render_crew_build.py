"""To-do 406 C1 check: the crew section's built pieces with the shells around them (tax free, pier extension) ->
F:/ADP-Export/crewarea/crew_check.glb (find_zfight), build-overview.png (cut-away top view at 3.1 m), build-corridor.png.
   F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/render_crew_build.py"""
import bpy, math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ANNEX = os.path.join(os.path.dirname(HERE), 'TerminalAnnex')
sys.path.insert(0, HERE); import crew_geom as C
OUT = 'F:/ADP-Export/crewarea'
bpy.ops.wm.read_factory_settings(use_empty=True)
for n in ('crew_solid', 'crew_glass', 'crew_lifts', 'tf_shell_solid', 'tf_floor', 'pier_ext_solid', 'pier_ext_glass'):
    bpy.ops.import_scene.fbx(filepath=os.path.join(ANNEX, n + '.fbx'))
    o = bpy.context.selected_objects[0]; o.name = n
    if n == 'crew_lifts': o.location = (-C.LIFT_X1, -C.LIFT_Z, 0.0)
    print('CHK', n, tuple(round(v, 1) for v in o.dimensions))
COL = {'glass': (0.6, 0.8, 0.9, 0.3), 'tile': (0.85, 0.88, 0.9, 1), 'navy': (0.1, 0.12, 0.25, 1), 'carpetBlue': (0.15, 0.2, 0.4, 1),
       'Wood': (0.55, 0.38, 0.22, 1), 'terrazzo': (0.75, 0.73, 0.7, 1), 'tileDark': (0.25, 0.25, 0.27, 1), 'carpetGrey': (0.45, 0.45, 0.48, 1),
       'liftClad': (0.6, 0.62, 0.65, 1), 'concrete': (0.55, 0.55, 0.55, 1), 'epoxy': (0.5, 0.55, 0.5, 1), 'cedar': (0.6, 0.35, 0.2, 1)}
for m in bpy.data.materials:
    for k, c in COL.items():
        if k.lower() in m.name.lower(): m.diffuse_color = c
for o in bpy.context.scene.objects: o.select_set(o.type == 'MESH')
bpy.ops.export_scene.gltf(filepath=OUT + '/crew_check.glb', use_selection=True, export_format='GLB')
sc = bpy.context.scene; sc.render.engine = 'BLENDER_WORKBENCH'
sh = sc.display.shading; sh.light = 'STUDIO'; sh.color_type = 'MATERIAL'; sh.show_cavity = True; sh.show_xray = False
sc.render.resolution_x, sc.render.resolution_y = 1800, 1300
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
# 2) down the crew corridor, eastward, from its west end (before the cut)
cam.data.type = 'PERSP'; cam.data.lens = 18; cam.data.clip_end = 200
cam.location = (240.3, -19.5, 1.7); cam.rotation_euler = (math.radians(88), 0, math.radians(90))
sc.render.filepath = OUT + '/build-corridor.png'; bpy.ops.render.render(write_still=True)
# 3) the core: the stair and the lifts from the spine
cam.location = (231.0, -40.0, 1.7); cam.rotation_euler = (math.radians(88), 0, math.radians(-125))
sc.render.filepath = OUT + '/build-core.png'; bpy.ops.render.render(write_still=True)
# 1) the cut-away: everything over 3.1 m gone, seen from the south at 35 degrees (north up, east right)
import bmesh
for o in [o for o in sc.objects if o.type == 'MESH']:
    bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 3.1), plane_no=(0, 0, 1), clear_outer=True)
    bm.transform(o.matrix_world.inverted()); bm.to_mesh(o.data); bm.free()
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 68.0; cam.data.clip_start = 0.01; cam.data.clip_end = 300
t = math.radians(35); cam.rotation_euler = (t, 0, math.pi)
cam.location = (210.1, -30.0 + 80 * math.sin(t), 80 * math.cos(t))
sh.show_backface_culling = False
sc.render.filepath = OUT + '/build-overview.png'; bpy.ops.render.render(write_still=True)
print('RENDER done')
