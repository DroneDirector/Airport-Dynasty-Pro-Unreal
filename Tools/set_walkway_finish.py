# The moving walkways' tread and handrail (owner's pictures 2026-11-29, Art/MovingWalkway/make_walkway_textures.py):
# M_WalkTread (ribbed aluminium pallets, ribs along the walkway, world X) and M_Handrail (black rubber, a soft satin:
# the light lies on it gently, never white - owner 2026-11-29). Both laid by world position, no stretching on 70 m.
# Put on the walkways' own parts by ABabylonModel::FinishWalkways (the glass keeps its own).
#   UnrealEditor-Cmd.exe AirportDynastyPro.uproject -ExecutePythonScript="Tools/set_walkway_finish.py" -unattended -nullrhi
import os
import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, 'Art', 'MovingWalkway')
DEST = '/Game/Materials/MovingWalkway'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
_c = mel.connect_material_expressions
def _checked(a, ao, b, bi):
    ok = _c(a, ao, b, bi)
    if not ok: unreal.log_warning('ADP_WALKWAY: no link %s.%s -> %s.%s' % (a.get_class().get_name(), ao, b.get_class().get_name(), bi))
    return ok
at = unreal.AssetToolsHelpers.get_asset_tools()

def tex(name, srgb, comp):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(ART, name + '.png'); task.destination_path = DEST
    task.automated = True; task.replace_existing = True; task.save = False
    at.import_asset_tasks([task])
    t = unreal.load_asset(DEST + '/' + name)
    t.set_editor_property('srgb', srgb); t.set_editor_property('compression_settings', comp)
    eal.save_loaded_asset(t, only_if_is_dirty=False)
    return t

def material(name):
    path = DEST + '/' + name
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path); mel.delete_all_material_expressions(m)
    else:
        m = at.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    return m

def build(m, D, N, top_u, side_v, base_k, metal, rough, spec, flat_sides, scroll=False):
    """UV by world position: on faces looking up (U = world X / top_u... see below), on side faces world Z for V"""
    E = lambda cls, x, y: mel.create_material_expression(m, cls, x, y)
    def mask(src, ch, x, y):
        k = E(unreal.MaterialExpressionComponentMask, x, y)
        for c in 'rgba': k.set_editor_property(c, c == ch)
        _checked(src, '', k, ''); return k
    def div(a, v, x, y):
        d = E(unreal.MaterialExpressionDivide, x, y); d.set_editor_property('const_b', v)
        _checked(a, '', d, 'A'); return d
    wp = E(unreal.MaterialExpressionWorldPosition, -1500, 0)
    wx, wy, wz = mask(wp, 'r', -1300, -100), mask(wp, 'g', -1300, 0), mask(wp, 'b', -1300, 100)
    vn = E(unreal.MaterialExpressionVertexNormalWS, -1500, 300)
    nz = mask(vn, 'b', -1300, 300)
    ab = E(unreal.MaterialExpressionAbs, -1150, 300); _checked(nz, '', ab, '')
    up = E(unreal.MaterialExpressionSmoothStep, -1000, 300); up.set_editor_property('const_min', 0.6); up.set_editor_property('const_max', 0.8)
    _checked(ab, '', up, 'Value')
    tu, tv = top_u
    uv_top = E(unreal.MaterialExpressionAppendVector, -900, -80)
    ua, va = (tu[0] == 'x' and wx or wy), (tv[0] == 'x' and wx or wy)
    if scroll:   # AlongY = 1: this walkway runs along world Y, so its ribs and its motion go that way (set per walkway in C++)
        ay = E(unreal.MaterialExpressionScalarParameter, -1500, -330); ay.set_editor_property('parameter_name', 'AlongY'); ay.set_editor_property('default_value', 0.0)
        lu = E(unreal.MaterialExpressionLinearInterpolate, -1250, -330)
        _checked(ua, '', lu, 'A'); _checked(va, '', lu, 'B'); _checked(ay, '', lu, 'Alpha')
        lv = E(unreal.MaterialExpressionLinearInterpolate, -1250, -280)
        _checked(va, '', lv, 'A'); _checked(ua, '', lv, 'B'); _checked(ay, '', lv, 'Alpha')
        ua, va = lu, lv
    if scroll:   # the pallets run along the belt: on U, the axis the ribs lie along (on V they ran across, owner 2026-11-29)
        tm = E(unreal.MaterialExpressionTime, -1500, -260)
        sp = E(unreal.MaterialExpressionScalarParameter, -1500, -200); sp.set_editor_property('parameter_name', 'Speed'); sp.set_editor_property('default_value', 0.0)
        ts = E(unreal.MaterialExpressionMultiply, -1300, -230); _checked(tm, '', ts, 'A'); _checked(sp, '', ts, 'B')
        sb = E(unreal.MaterialExpressionSubtract, -1200, -200); _checked(ua, '', sb, 'A'); _checked(ts, '', sb, 'B')
        ua = sb
    _checked(div(ua, tu[1], -1100, -120), '', uv_top, 'A')
    _checked(div(va, tv[1], -1100, -40), '', uv_top, 'B')
    uv_side = E(unreal.MaterialExpressionAppendVector, -900, 80)
    _checked(div(wx, side_v[0], -1100, 40), '', uv_side, 'A')
    _checked(div(wz, side_v[1], -1100, 120), '', uv_side, 'B')
    rnd = E(unreal.MaterialExpressionRound, -900, 300); _checked(up, '', rnd, '')
    uv = E(unreal.MaterialExpressionLinearInterpolate, -750, 0)
    _checked(uv_side, '', uv, 'A'); _checked(uv_top, '', uv, 'B'); _checked(rnd, '', uv, 'Alpha')
    sd = E(unreal.MaterialExpressionTextureSample, -550, -200); sd.set_editor_property('texture', D)
    sn = E(unreal.MaterialExpressionTextureSample, -550, 100); sn.set_editor_property('texture', N); sn.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    if flat_sides: uv = uv_top   # (the tread: its walking face's lay everywhere - the face test put the ribs across, 2026-11-29)
    _checked(uv, '', sd, 'UVs'); _checked(uv, '', sn, 'UVs')
    bc = E(unreal.MaterialExpressionMultiply, -350, -200); bc.set_editor_property('const_b', base_k)
    _checked(sd, 'RGB', bc, 'A')
    if flat_sides:   # (the tread's 12 cm sides: plain dark aluminium, not the ribs drawn on end)
        side = E(unreal.MaterialExpressionConstant3Vector, -350, -320); side.set_editor_property('constant', unreal.LinearColor(0.09, 0.09, 0.095, 1))
        l = E(unreal.MaterialExpressionLinearInterpolate, -200, -250)
        _checked(side, '', l, 'A'); _checked(bc, '', l, 'B'); _checked(up, '', l, 'Alpha')
        bc = l
    mel.connect_material_property(bc, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(sn, 'RGB', unreal.MaterialProperty.MP_NORMAL)
    for prop, v, y in ((unreal.MaterialProperty.MP_METALLIC, metal, 250), (unreal.MaterialProperty.MP_ROUGHNESS, rough, 330), (unreal.MaterialProperty.MP_SPECULAR, spec, 410)):
        c = E(unreal.MaterialExpressionConstant, -200, y); c.set_editor_property('r', v)
        mel.connect_material_property(c, '', prop)
    m.set_editor_property('used_with_instanced_static_meshes', True)
    m.set_editor_property('used_with_nanite', True)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)

TD = tex('T_WalkTread_D', True, unreal.TextureCompressionSettings.TC_DEFAULT)
TN = tex('T_WalkTread_N', False, unreal.TextureCompressionSettings.TC_NORMALMAP)
HD = tex('T_Handrail_D', True, unreal.TextureCompressionSettings.TC_DEFAULT)
HN = tex('T_Handrail_N', False, unreal.TextureCompressionSettings.TC_NORMALMAP)
# the tread: one tile 1.94 m across (world Y) by two 0.4 m pallets along (world X); brushed aluminium, satin
build(material('M_WalkTread'), TD, TN, (('y', 193.9), ('x', 80.0)), (80.0, 80.0), 1.25, 0.7, 0.42, 0.5, True, scroll=True)
# the handrail: 1 m by 0.5 m of rubber; matte-satin, low specular: soft light, no white glint (owner 2026-11-29)
build(material('M_Handrail'), HD, HN, (('x', 100.0), ('y', 50.0)), (100.0, 50.0), 1.0, 0.0, 0.62, 0.3, False)
unreal.log('ADP_WALKWAY: tread and handrail materials made')
unreal.SystemLibrary.quit_editor()
