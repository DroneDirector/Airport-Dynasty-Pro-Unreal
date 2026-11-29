# The second floor's wood floor (the owner's planks, made seamless by Tools/make_wood_floor.py): the maps imported,
# the material M_WoodFloor built, and every second-floor floor surface given it: the long walkway, the link, the
# landing by the stairs, the food court, the bar, the family room, tax-free, the gate rooms and their view areas, and
# the eateries (their floors; their tiled walls keep a dark tile colour). The stairs are their own meshes and keep
# theirs; the slab's underside (the ground floor's ceiling) is another mesh and is not touched; the toilets keep tiles.
# The wood is laid by world position (no stretching anywhere), exactly as the owner's office floor: 2.4 m tile, planks
# across the building, roughness 0.35 (owner 2026-11-29: 'use the wooden floor in my office' on every second-floor wood floor).
#   UnrealEditor-Cmd.exe AirportDynastyPro.uproject -ExecutePythonScript="Tools/set_wood_floor.py" -unattended -nullrhi
import os
import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, 'Art', 'WoodFloor')
DEST = '/Game/Materials/WoodFloor'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()

def tex(name, srgb, comp):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(ART, name + '.png')
    task.destination_path = DEST
    task.automated = True
    task.replace_existing = True
    task.save = False
    at.import_asset_tasks([task])
    t = unreal.load_asset(DEST + '/' + name)
    t.set_editor_property('srgb', srgb)
    t.set_editor_property('compression_settings', comp)
    eal.save_loaded_asset(t, only_if_is_dirty=False)
    return t

D = tex('T_WoodFloor_D', True, unreal.TextureCompressionSettings.TC_DEFAULT)
N = tex('T_WoodFloor_N', False, unreal.TextureCompressionSettings.TC_NORMALMAP)
R = tex('T_WoodFloor_R', False, unreal.TextureCompressionSettings.TC_GRAYSCALE)
DN = tex('T_WoodDetail_N', False, unreal.TextureCompressionSettings.TC_NORMALMAP)

path = DEST + '/M_WoodFloor'
if eal.does_asset_exist(path):
    m = unreal.load_asset(path)          # rebuilt in place (the floors keep using it)
    mel.delete_all_material_expressions(m)
else:
    m = at.create_asset('M_WoodFloor', DEST, unreal.Material, unreal.MaterialFactoryNew())
E = lambda cls, x, y: mel.create_material_expression(m, cls, x, y)

# the planks by world position, laid as in the owner's office (Art/OwnerOffice/make_owneroffice.py OO_Floor, the
# render's floor): one tile 2.4 m square, the planks running across the building (the plan's z), owner 2026-11-29
wp = E(unreal.MaterialExpressionWorldPosition, -1400, 0)
mx = E(unreal.MaterialExpressionComponentMask, -1200, -60); mx.set_editor_property('r', True); mx.set_editor_property('g', False); mx.set_editor_property('b', False); mx.set_editor_property('a', False)
my = E(unreal.MaterialExpressionComponentMask, -1200, 60); my.set_editor_property('r', False); my.set_editor_property('g', True); my.set_editor_property('b', False); my.set_editor_property('a', False)
mel.connect_material_expressions(wp, '', mx, '')
mel.connect_material_expressions(wp, '', my, '')
sx = E(unreal.MaterialExpressionScalarParameter, -1200, -160); sx.set_editor_property('parameter_name', 'TileAlong'); sx.set_editor_property('default_value', 240.0)
sy = E(unreal.MaterialExpressionScalarParameter, -1200, 160); sy.set_editor_property('parameter_name', 'TileAcross'); sy.set_editor_property('default_value', -240.0)
dx = E(unreal.MaterialExpressionDivide, -1000, -60); mel.connect_material_expressions(mx, '', dx, 'A'); mel.connect_material_expressions(sx, '', dx, 'B')
dy = E(unreal.MaterialExpressionDivide, -1000, 60); mel.connect_material_expressions(my, '', dy, 'A'); mel.connect_material_expressions(sy, '', dy, 'B')
uv = E(unreal.MaterialExpressionAppendVector, -850, 0)
mel.connect_material_expressions(dx, '', uv, 'A')
mel.connect_material_expressions(dy, '', uv, 'B')

def sample(t, x, y, kind):
    s = E(unreal.MaterialExpressionTextureSample, x, y)
    s.set_editor_property('texture', t)
    s.set_editor_property('sampler_type', kind)
    return s

sd = sample(D, -600, -300, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
sn = sample(N, -600, 0, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
sr = sample(R, -600, 300, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
for s in (sd, sn, sr):
    mel.connect_material_expressions(uv, '', s, 'UVs')
nn = E(unreal.MaterialExpressionNormalize, -120, 50)
mel.connect_material_expressions(sn, '', nn, '')

# only the faces that look up are wood; any other face of the same mesh (an eatery's tiled wall) a plain tile colour
vn = E(unreal.MaterialExpressionVertexNormalWS, -600, -520)
vz = E(unreal.MaterialExpressionComponentMask, -450, -520); vz.set_editor_property('r', False); vz.set_editor_property('g', False); vz.set_editor_property('b', True); vz.set_editor_property('a', False)
mel.connect_material_expressions(vn, '', vz, '')
# (either way up: the imported model's instances are mirrored, which turns the normal over)
vabs = E(unreal.MaterialExpressionAbs, -380, -520)
mel.connect_material_expressions(vz, '', vabs, '')
up = E(unreal.MaterialExpressionSmoothStep, -300, -520)
mel.connect_material_expressions(vabs, '', up, 'Value')
up.set_editor_property('const_min', 0.6); up.set_editor_property('const_max', 0.8)
side = E(unreal.MaterialExpressionVectorParameter, -450, -420); side.set_editor_property('parameter_name', 'SideColor'); side.set_editor_property('default_value', unreal.LinearColor(0.05, 0.05, 0.055, 1))
# a touch of colour control (the owner may want it lighter or darker later)
tint = E(unreal.MaterialExpressionScalarParameter, -450, -300); tint.set_editor_property('parameter_name', 'Brightness'); tint.set_editor_property('default_value', 1.0)
bc = E(unreal.MaterialExpressionMultiply, -300, -300)
mel.connect_material_expressions(sd, 'RGB', bc, 'A'); mel.connect_material_expressions(tint, '', bc, 'B')
lerp = E(unreal.MaterialExpressionLinearInterpolate, -120, -400)
side3 = E(unreal.MaterialExpressionComponentMask, -300, -420); side3.set_editor_property('r', True); side3.set_editor_property('g', True); side3.set_editor_property('b', True); side3.set_editor_property('a', False)
mel.connect_material_expressions(side, '', side3, '')
mel.connect_material_expressions(side3, '', lerp, 'A'); mel.connect_material_expressions(bc, '', lerp, 'B'); mel.connect_material_expressions(up, '', lerp, 'Alpha')
mel.connect_material_property(lerp, '', unreal.MaterialProperty.MP_BASE_COLOR)
# never the floor's pattern on a wall: any face that isn't the floor (looking up) gets a flat normal and a plain satin
# finish (owner, 2026-11-09: 'the wall should not have the same stuff as the floor, ever')
flat = E(unreal.MaterialExpressionConstant3Vector, -120, 160); flat.set_editor_property('constant', unreal.LinearColor(0, 0, 1, 0))
nup = E(unreal.MaterialExpressionLinearInterpolate, 0, 80)
mel.connect_material_expressions(flat, '', nup, 'A'); mel.connect_material_expressions(nn, '', nup, 'B'); mel.connect_material_expressions(up, '', nup, 'Alpha')
mel.connect_material_property(nup, '', unreal.MaterialProperty.MP_NORMAL)
# the office's finish: roughness 0.35, satin (owner 2026-11-29: the office's floor everywhere on the second floor)
ra = E(unreal.MaterialExpressionConstant, -180, 300); ra.set_editor_property('r', 0.35)
rside = E(unreal.MaterialExpressionConstant, -120, 300); rside.set_editor_property('r', 0.6)
rup = E(unreal.MaterialExpressionLinearInterpolate, 0, 300)
mel.connect_material_expressions(rside, '', rup, 'A'); mel.connect_material_expressions(ra, '', rup, 'B'); mel.connect_material_expressions(up, '', rup, 'Alpha')
mel.connect_material_property(rup, '', unreal.MaterialProperty.MP_ROUGHNESS)
spec = E(unreal.MaterialExpressionConstant, -120, 380); spec.set_editor_property('r', 0.5)
mel.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
# (owner, 2026-11-29) the slots cut where the moving walkways' bands roll down into the floor: a list of rectangles
# (world x0, y0, x1, y1, a texel each, made by the game in BabylonModel.cpp FinishWalkways); no list = no cut
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
cuts = E(unreal.MaterialExpressionTextureObjectParameter, -600, 600); cuts.set_editor_property('parameter_name', 'Cuts'); cuts.set_editor_property('texture', R)
cnt = E(unreal.MaterialExpressionScalarParameter, -600, 700); cnt.set_editor_property('parameter_name', 'CutCount'); cnt.set_editor_property('default_value', 0.0)
cwp = E(unreal.MaterialExpressionWorldPosition, -600, 800)
cus = E(unreal.MaterialExpressionCustom, -300, 650)
cus.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
cus.set_editor_property('code', 'float m = 1; int n = (int)Count; for (int i = 0; i < n; i++) { float4 r = Cuts.Load(int3(i, 0, 0)); if (P.x > r.x && P.x < r.z && P.y > r.y && P.y < r.w) m = 0; } return m;')
ins = []
for nm in ('Cuts', 'Count', 'P'):
    ci = unreal.CustomInput(); ci.set_editor_property('input_name', nm); ins.append(ci)
cus.set_editor_property('inputs', ins)
for a, b in ((cuts, 'Cuts'), (cnt, 'Count'), (cwp, 'P')):
    if not mel.connect_material_expressions(a, '', cus, b): unreal.log_warning('ADP_WOOD: no link to ' + b)
mel.connect_material_property(cus, '', unreal.MaterialProperty.MP_OPACITY_MASK)
m.set_editor_property('used_with_instanced_static_meshes', True)
mel.recompile_material(m)
eal.save_loaded_asset(m, only_if_is_dirty=False)

# every second-floor floor (by the mesh that holds it)
FLOORS = [758, 776, 886, 768,                           # link, landing, long walkway, food court (terrazzo)
          925, 944, 963, 982, 933, 952, 971, 990,       # gate rooms 1-4 and their view areas (blue carpet)
          819, 804, 786,                                # bar (herringbone), family room (carpet), tax-free (tiles)
          892, 898, 904, 910, 916]                      # the eateries 1-5 (dark tiles)
done = 0
for i in FLOORS:
    p = '/Game/Babylon/Terminal/terminal/StaticMeshes/terminal_mesh_%d' % i
    if not eal.does_asset_exist(p):
        unreal.log_warning('ADP_WOOD: no mesh %d' % i); continue
    sm = unreal.load_asset(p)
    for k in range(len(sm.get_editor_property('static_materials'))):
        sm.set_material(k, m)
    sm.modify()
    eal.save_loaded_asset(sm, only_if_is_dirty=False)
    if sm.get_material(0) == m: done += 1
    else: unreal.log_warning('ADP_WOOD: mesh %d kept %s' % (i, sm.get_material(0).get_name()))
unreal.log('ADP_WOOD: wood floor on %d second-floor floors' % done)
unreal.SystemLibrary.quit_editor()
