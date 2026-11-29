# the owner's trash can (to-do 391): by pillars and walls, beside every check-in desk and gate. The owner's Meshy model (Art/TrashCan/source), at real size (0.95 m tall), reduced only where nobody notices
# (Art/MeshyProps/meshy_prop.py). Its front looks along +y (the game's loader: ABabylonModel's face).
#   python Tools/import_model.py Art/TrashCan/make_trashcan.py Art/TrashCan/trashcan.glb TrashCan
import os, sys, bpy
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'MeshyProps'))
import meshy_prop as MP
bpy.ops.wm.read_factory_settings(use_empty=True)
o = MP.load('F:/ADP-Meshy/TrashCan_Meshy_2026-11-28/*/*.obj', 0.95, front='+y')
o.name = 'TrashCan'
print('FACES', MP.reduce(o))
MP.finish(o, rough=0.55)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'TrashCan.blend'))
MP.only(o)
bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, 'trashcan.glb'), export_format='GLB', use_selection=True, export_apply=True)
print('DONE')
