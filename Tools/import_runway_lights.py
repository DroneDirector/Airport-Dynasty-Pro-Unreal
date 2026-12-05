# The runway + approach lights into the game (after Art/AirfieldLights/make_runway_lights.py): /Game/AirfieldLights/
# SM_RwyInset_<F><B>, SM_RwyInsetS_<F><B>, SM_RwyEdge_<F><B> (F = colour of the lens facing the mesh +Y, B = the other
# way, 0 = no lens), SM_ApprBar, SM_ApprMast, SM_ApprBase, SM_ApprFlash, SM_PapiBox, SM_PapiLens_R / _W. Nanite, drawn
# as instances by AirfieldLights.cpp. Metal = the jetways' own; lenses = the fire trucks' lens (M_TruckLens, lit per
# copy by its PerInstanceCustomData 0) in ICAO aviation white, yellow, red and green; concrete = the bus charger's.
#   UnrealEditor-Cmd.exe AirportDynastyPro.uproject -ExecutePythonScript="<abs>/Tools/import_runway_lights.py" -unattended -nullrhi
import os, glob, stat
import unreal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'Art', 'AirfieldLights'); DEST = '/Game/AirfieldLights'
EAL = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); MEL = unreal.MaterialEditingLibrary
def log(*a): unreal.log('ADP_RWYL ' + ' '.join(str(x) for x in a))
for _f in glob.glob(os.path.join(ROOT, 'Content', 'AirfieldLights', '*.uasset')): os.chmod(_f, stat.S_IWRITE | stat.S_IREAD)
if not EAL.does_directory_exist(DEST): EAL.make_directory(DEST)

def lens(name, col, glow):
    pth = DEST + '/' + name
    if EAL.does_asset_exist(pth): EAL.delete_asset(pth)
    mi = AT.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, unreal.load_asset('/Game/Truck/M_TruckLens'))
    MEL.set_material_instance_vector_parameter_value(mi, 'BC', unreal.LinearColor(*col))
    MEL.set_material_instance_scalar_parameter_value(mi, 'Glow', glow)
    EAL.save_loaded_asset(mi); return pth
LENS = {
    'W': lens('MI_RwyLensWhite', (1.0, 0.93, 0.78, 1.0), 110.0),    # (aviation white: a warm incandescent white)
    'Y': lens('MI_RwyLensYellow', (1.0, 0.62, 0.05, 1.0), 90.0),
    'R': lens('MI_RwyLensRed', (1.0, 0.04, 0.02, 1.0), 80.0),
    'G': lens('MI_RwyLensGreen', (0.05, 1.0, 0.3, 1.0), 80.0),
}
APPR = lens('MI_ApprLensWhite', (1.0, 0.94, 0.82, 1.0), 160.0)
FLASH = lens('MI_ApprFlashLens', (0.85, 0.92, 1.0, 1.0), 900.0)    # (xenon blue-white; dark between flashes)
PAPI_W = lens('MI_PapiLensWhite', (1.0, 0.95, 0.85, 1.0), 220.0)
PAPI_R = lens('MI_PapiLensRed', (1.0, 0.03, 0.02, 1.0), 180.0)
STEEL, DARK = '/Game/Terminal/Materials/MI_T_jwAluB', '/Game/Terminal/Materials/MI_T_jwDark'
CONCRETE = '/Game/Babylon/BusCharger/buscharger/Materials/BC_Concrete'
if not EAL.does_asset_exist(CONCRETE): log('MISSING concrete', CONCRETE, '- dark metal instead'); CONCRETE = DARK
BASE = {'JwBcnSteel': STEEL, 'JwBcnDark': DARK, 'Concrete': CONCRETE}

def imp(fbx, name, lensF=None, lensB=None):
    m = dict(BASE); m['LensF'] = lensF or DARK; m['LensB'] = lensB or DARK
    path = DEST + '/' + name
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    o = unreal.FbxImportUI()
    o.set_editor_property('import_mesh', True); o.set_editor_property('import_as_skeletal', False)
    o.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    o.set_editor_property('import_materials', False); o.set_editor_property('import_textures', False)
    sd = o.get_editor_property('static_mesh_import_data')
    sd.set_editor_property('combine_meshes', True); sd.set_editor_property('generate_lightmap_u_vs', False)
    sd.set_editor_property('auto_generate_collision', False)
    sd.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    t = unreal.AssetImportTask(); t.filename = os.path.join(SRC, fbx + '.fbx'); t.destination_path = DEST
    t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = True; t.options = o
    AT.import_asset_tasks([t])
    sm = unreal.load_asset(path)
    if not sm: log('FAILED', name); return
    mats = []
    for s in sm.get_editor_property('static_materials'):
        slot = str(s.get_editor_property('material_slot_name'))
        mi = unreal.load_asset(m.get(slot, STEEL))
        if slot not in m: log('UNKNOWN slot', slot, 'in', name)
        if not mi: log('MISSING material for', slot, 'in', name)
        s.set_editor_property('material_interface', mi); mats.append(s)
    sm.set_editor_property('static_materials', mats)
    ns = sm.get_editor_property('nanite_settings'); ns.set_editor_property('enabled', True); sm.set_editor_property('nanite_settings', ns)
    EAL.save_loaded_asset(sm)
    empty = [str(s.get_editor_property('material_slot_name')) for s in mats if not s.get_editor_property('material_interface')]
    log(name, 'slots', len(mats), 'EMPTY' if empty else 'ok', empty, 'bounds', sm.get_bounds().box_extent)

def pair(fbx, combos):
    for c in combos: imp(fbx, '%s_%s' % (fbx, c), LENS.get(c[0]), LENS.get(c[1]))
# (the game looks for "<F><B>" and else "<B><F>" turned round, so each unordered pair once)
pair('SM_RwyInset', ['WW', 'WY', 'WR', 'YY', 'YR', 'RR', 'G0', 'R0', 'W0', 'GR'])   # edge at taxiway joins, threshold, end
pair('SM_RwyInsetS', ['WW', 'WR', 'RR', 'W0'])                                       # centreline, touchdown zone, inset approach
pair('SM_RwyEdge', ['WW', 'WY', 'WR', 'YY', 'YR', 'RR'])                             # elevated edge lights
imp('SM_ApprBar', 'SM_ApprBar', APPR)
imp('SM_ApprMast', 'SM_ApprMast')
imp('SM_ApprBase', 'SM_ApprBase')
imp('SM_ApprFlash', 'SM_ApprFlash', FLASH)
imp('SM_PapiBox', 'SM_PapiBox')
imp('SM_PapiLens', 'SM_PapiLens_R', PAPI_R)
imp('SM_PapiLens', 'SM_PapiLens_W', PAPI_W)
log('done')
unreal.SystemLibrary.quit_editor()
