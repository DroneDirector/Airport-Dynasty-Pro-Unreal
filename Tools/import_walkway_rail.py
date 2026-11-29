# The Floor 2 moving walkways' balustrades into the game (after Art/MovingWalkway/make_walkway_rail.py):
# /Game/MovingWalkway/SM_WalkRailRun (the straight 1 m section the game stretches along X) and SM_WalkRailEnd (the
# round newel end, turned 180 degrees for the other end). Slots: Handrail -> the walkways' own black rubber
# (/Game/Materials/MovingWalkway/M_Handrail, else the escalators' handrail), Glass -> the escalators' glass,
# Steel -> the escalators' stainless. Nanite off: they carry glass (as SM_EscBody). Collision: complex as simple.
#   UnrealEditor-Cmd.exe AirportDynastyPro.uproject -ExecutePythonScript="<abs>/Tools/import_walkway_rail.py" -unattended -nullrhi
import glob, os, stat
import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'Art', 'MovingWalkway')
DEST = '/Game/MovingWalkway'
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
TM = '/Game/Terminal/Materials/'
MAP = {'Handrail': ['/Game/Materials/MovingWalkway/M_Handrail', TM + 'MI_T_escHandrail'],
       'Glass': [TM + 'MI_T_escGlass'], 'Steel': [TM + 'MI_T_escStainless']}
def log(*a): unreal.log('ADP_WALKRAIL ' + ' '.join(str(x) for x in a))
# (Git LFS leaves committed .uasset files read-only: the import would fail silently)
for _f in glob.glob(os.path.join(ROOT, 'Content', 'MovingWalkway', '*.uasset')):
    os.chmod(_f, stat.S_IWRITE | stat.S_IREAD)

for name in ('SM_WalkRailRun', 'SM_WalkRailEnd'):
    path = '%s/%s' % (DEST, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    o = unreal.FbxImportUI()
    o.set_editor_property('import_mesh', True); o.set_editor_property('import_as_skeletal', False)
    o.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    o.set_editor_property('import_materials', False); o.set_editor_property('import_textures', False)
    sd = o.get_editor_property('static_mesh_import_data')
    sd.set_editor_property('combine_meshes', True); sd.set_editor_property('generate_lightmap_u_vs', False)
    sd.set_editor_property('auto_generate_collision', False)
    sd.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, name + '.fbx'); t.destination_path = DEST; t.automated = True; t.replace_existing = True; t.save = True
    t.options = o
    AT.import_asset_tasks([t])
    sm = unreal.load_asset(path)
    if not sm: log(name, 'IMPORT FAILED'); continue
    mats = []
    for m in sm.get_editor_property('static_materials'):
        slot = str(m.get_editor_property('material_slot_name'))
        mi = None
        for c in MAP.get(slot, [TM + 'MI_T_escStainless']):
            if EAL.does_asset_exist(c): mi = unreal.load_asset(c); break
        if mi is None: log(name, 'NO MATERIAL for slot', slot)
        m.set_editor_property('material_interface', mi); mats.append(m)
    sm.set_editor_property('static_materials', mats)
    ns = sm.get_editor_property('nanite_settings'); ns.set_editor_property('enabled', False)
    sm.set_editor_property('nanite_settings', ns)
    bs = sm.get_editor_property('body_setup')
    if bs: bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    EAL.save_loaded_asset(sm)
    b = sm.get_bounding_box()
    log(name, 'slots', [(str(m.get_editor_property('material_slot_name')), m.get_editor_property('material_interface').get_name() if m.get_editor_property('material_interface') else None) for m in mats],
        'min', b.min, 'max', b.max)
log('done')
