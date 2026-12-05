# To-do 406 C3: the crew rooms' finishes (MI_T_white copies with their own base colour): warm wall paint, a clay accent,
# the rest room's deep blue-grey, a warm grey vinyl floor.  UnrealEditor-Cmd -ExecutePythonScript=Tools/make_crew_materials.py -nullrhi
import os, glob, stat
import unreal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EAL = unreal.EditorAssetLibrary; MEL = unreal.MaterialEditingLibrary
M = '/Game/Terminal/Materials/'
def log(*a): unreal.log('ADP_CREWMAT ' + ' '.join(str(x) for x in a))
for f in glob.glob(os.path.join(ROOT, 'Content', 'Terminal', 'Materials', 'MI_T_crew*.uasset')): os.chmod(f, stat.S_IWRITE | stat.S_IREAD)
def hexc(h): return unreal.LinearColor(*(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)), 1.0)
SURF = {'crewPaint': ('D8CDB8', 0.9), 'crewPaintClay': ('A86E55', 0.9), 'crewPaintDeep': ('39414E', 0.85), 'crewVinyl': ('8E877C', 0.55)}
for name, (h, r) in SURF.items():
    p = M + 'MI_T_' + name
    m = unreal.load_asset(p) if EAL.does_asset_exist(p) else EAL.duplicate_asset(M + 'MI_T_white', p)
    MEL.set_material_instance_vector_parameter_value(m, 'BC', hexc(h))
    MEL.set_material_instance_scalar_parameter_value(m, 'R', r)
    MEL.update_material_instance(m); EAL.save_loaded_asset(m, only_if_is_dirty=False); log(name, h)
log('done')
unreal.SystemLibrary.quit_editor()
