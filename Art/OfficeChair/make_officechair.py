# the owner's office chair (to-do 389): in front of every office desk, sittable. The owner's Meshy model (Art/OfficeChair/source), at real size (1.15 m tall), reduced only where nobody notices
# (Art/MeshyProps/meshy_prop.py). Its front looks along +y (the game's loader: ABabylonModel's face).
#   python Tools/import_model.py Art/OfficeChair/make_officechair.py Art/OfficeChair/officechair.glb OfficeChair
import os, sys, bpy, bmesh
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'MeshyProps'))
import meshy_prop as MP
bpy.ops.wm.read_factory_settings(use_empty=True)
o = MP.load('F:/ADP-Meshy/OfficeChair_Meshy_2026-11-28/*/*.obj', 1.15, front='+y', centre_from_below=0.12)
o.name = 'OfficeChair'
print('FACES', MP.reduce(o))
MP.finish(o, rough=0.6)
# its own sit point (the seat's top, middle) and back point, measured on the model: the game seats people there, facing
# away from the back (ABabylonModel::SeatSpots: *SitPoint / *BackIK)
from mathutils import Vector
from mathutils.bvhtree import BVHTree
bm = bmesh.new(); bm.from_mesh(o.data); t = BVHTree.FromBMesh(bm); bm.free()
hits = [t.ray_cast(Vector((0, y, 0.75)), Vector((0, 0, -1)), 0.45)[0] for y in (0.12, 0.06, 0.0)]
seat_z = max(h.z for h in hits if h is not None)
back = t.ray_cast(Vector((0, 0.1, seat_z + 0.25)), Vector((0, -1, 0)), 1.0)[0]
print('CHAIR seat top %.3f, back face y %.3f' % (seat_z, back.y if back else 0))
for nm, loc in (('SitPoint', (0, 0.04, seat_z)), ('BackIK', (0, back.y if back else -0.24, seat_z + 0.25))):
    e = bpy.data.objects.new(nm, None); bpy.context.scene.collection.objects.link(e); e.location = loc; e.parent = o
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'OfficeChair.blend'))
MP.only(o)
for x in o.children: x.select_set(True)
bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, 'officechair.glb'), export_format='GLB', use_selection=True, export_apply=True)
print('DONE')
