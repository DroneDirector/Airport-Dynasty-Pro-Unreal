# the owner's self check-in kiosk (to-do 392): the Grand Hall's rows, used by passengers. The owner's Meshy model (Art/SelfCheckin/source), at real size (1.65 m tall), reduced only where nobody notices
# (Art/MeshyProps/meshy_prop.py). Its front looks along +y (the game's loader: ABabylonModel's face).
#   python Tools/import_model.py Art/SelfCheckin/make_selfcheckin.py Art/SelfCheckin/selfcheckin.glb SelfCheckin
import os, sys, bpy
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'MeshyProps'))
import meshy_prop as MP
bpy.ops.wm.read_factory_settings(use_empty=True)
o = MP.load('F:/ADP-Meshy/SelfCheckin_Meshy_2026-11-28/*/*.obj', 1.65, front='+y')
o.name = 'SelfCheckin'
print('FACES', MP.reduce(o))
MP.finish(o, rough=0.5)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'SelfCheckin.blend'))
MP.only(o)
bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, 'selfcheckin.glb'), export_format='GLB', use_selection=True, export_apply=True)
print('DONE')
