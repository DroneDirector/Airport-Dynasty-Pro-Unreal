# The ground crew's clothes into Unreal (owner 12-04): run headless in the editor, no person is rebuilt.
#   UnrealEditor-Cmd AirportDynastyPro.uproject -ExecutePythonScript="Tools/ground_outfit_unreal.py" -unattended -nullrhi
# 1. /Game/Outfits/PilotOutfit (the pilots' copy of Fab's Business Casual: shirt, black trousers, belt, shoes) copied to
#    /Game/Outfits/GroundOutfit (PilotOutfit untouched), its wardrobe item named WI_OA_GroundOutfit, the copy's shirt
#    (MI_Shirt) dark navy. The trousers stay the pilots' black. The shoes are not worn (the boots are): their slot is
#    drawn with M_ADP_NoShoes (masked, nothing drawn, no shadow) after the build (make_metahumans.py after_build).
# 2. The yellow vest: LevelUp's Material_010 has no texture in its graph (base colour, roughness, metal from material
#    functions with flat values -> the grey-olive vest of 12-04). M_ADP_HiVisVest in /Game/Outfits/V-Y wires the vest's
#    own textures: vest_yellow_lp -> base colour, VEST_n -> normal, VEST_r -> roughness (read linear).
# Log: F:/ADP-Logs/ground-outfit-unreal.txt
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
SRC = '/Game/Outfits/PilotOutfit'
DST = '/Game/Outfits/GroundOutfit'
WI_SRC = DST + '/WI_OA_PilotOutfit'
WI = DST + '/WI_OA_GroundOutfit'
NAVY = unreal.LinearColor(0.03, 0.05, 0.12, 1.0)   # (the ground role's primary colour in make_metahumans.py ROLES)
VY = '/Game/Outfits/V-Y/V-Y'
OUT = []


def log(m):
    OUT.append(str(m)); unreal.log('ADP_GROUND: ' + str(m))


def copy_outfit():
    if not eal.does_asset_exist(WI):
        if not eal.does_directory_exist(DST):
            log('outfit copied to %s: %s' % (DST, eal.duplicate_directory(SRC, DST)))
        if eal.does_asset_exist(WI_SRC):
            log('wardrobe item renamed: %s' % eal.rename_asset(WI_SRC, WI))
    else:
        log('GroundOutfit there already')
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    opts = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
    back = set()
    for path in eal.list_assets(DST, recursive=True, include_folder=False):
        pkg = path.split('.')[0]
        for d in reg.get_dependencies(pkg, opts) or []:
            if str(d).startswith(SRC + '/') or str(d).startswith('/Game/Outfits/BusinessCasualOutfit/'):
                back.add('%s -> %s' % (pkg.rsplit('/', 1)[1], str(d)))
    log('copy refers back to PilotOutfit / BusinessCasual: %d %s' % (len(back), sorted(back)[:8]))
    mi = unreal.load_asset(DST + '/BusinessCasualOutfit/Materials/MI_Shirt')
    if mi is None:
        log('MI_Shirt of the copy not found'); return
    mel.set_material_instance_vector_parameter_value(mi, 'BaseColor', NAVY)
    mel.update_material_instance(mi); eal.save_loaded_asset(mi, False)
    log('shirt BaseColor now %s' % mel.get_material_instance_vector_parameter_value(mi, 'BaseColor'))
    pants = unreal.load_asset(DST + '/BusinessCasualOutfit/Materials/MI_Pants')
    if pants:
        log('trousers: %s' % [(str(n), str(mel.get_material_instance_vector_parameter_value(pants, n))) for n in mel.get_vector_parameter_names(pants)])


def new_material(path):
    pkg, name = path.rsplit('/', 1)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, pkg, unreal.Material, unreal.MaterialFactoryNew())


def no_shoes():
    m = new_material(DST + '/M_ADP_NoShoes')
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property('used_with_skeletal_mesh', True)
    m.set_editor_property('two_sided', False)
    c = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 0)
    c.set_editor_property('r', 0.0)
    mel.connect_material_property(c, '', unreal.MaterialProperty.MP_OPACITY_MASK)
    col = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, -150)
    col.set_editor_property('constant', unreal.LinearColor(0.05, 0.05, 0.05, 1))
    mel.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(m); eal.save_loaded_asset(m, False)
    log('M_ADP_NoShoes made (masked, opacity mask 0)')


def vest_material():
    tex = {}
    for n in ('vest_yellow_lp', 'VEST_n', 'VEST_r'):
        tex[n] = unreal.load_asset(VY + '/Textures/' + n)
        log('%s: %s' % (n, 'found' if tex[n] else 'MISSING'))
    r = tex['VEST_r']
    if r and r.get_editor_property('srgb'):   # (roughness is data, not colour)
        r.set_editor_property('srgb', False); eal.save_loaded_asset(r, False); log('VEST_r read linear (sRGB off)')
    m = new_material('/Game/Outfits/V-Y/M_ADP_HiVisVest')
    m.set_editor_property('used_with_skeletal_mesh', True)
    m.set_editor_property('two_sided', True)   # (a vest: its inside shows at the arm holes and the hem)
    S = unreal.MaterialSamplerType
    plan = (('vest_yellow_lp', S.SAMPLERTYPE_COLOR, unreal.MaterialProperty.MP_BASE_COLOR, -500),
            ('VEST_n', S.SAMPLERTYPE_NORMAL, unreal.MaterialProperty.MP_NORMAL, -150),
            ('VEST_r', S.SAMPLERTYPE_LINEAR_COLOR, unreal.MaterialProperty.MP_ROUGHNESS, 200))
    for n, st, prop, y in plan:
        e = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -500, y)
        e.set_editor_property('texture', tex[n]); e.set_editor_property('sampler_type', st)
        mel.connect_material_property(e, 'R' if prop == unreal.MaterialProperty.MP_ROUGHNESS else 'RGB', prop)
    met = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 450)
    met.set_editor_property('r', 0.0)
    mel.connect_material_property(met, '', unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(m); eal.save_loaded_asset(m, False)
    # read back what feeds each input (verify, not guess)
    for prop in ('MP_BASE_COLOR', 'MP_NORMAL', 'MP_ROUGHNESS', 'MP_METALLIC'):
        nd = mel.get_material_property_input_node(m, getattr(unreal.MaterialProperty, prop))
        t = nd.get_editor_property('texture').get_name() if isinstance(nd, unreal.MaterialExpressionTextureBase) else ''
        log('M_ADP_HiVisVest %s <- %s %s' % (prop, type(nd).__name__ if nd else None, t))
    log('M_ADP_HiVisVest textures used: %s' % [t.get_name() for t in mel.get_used_textures(m)])
    # the colour picture checked: its average colour
    try:
        t = unreal.AssetExportTask(); t.object = tex['vest_yellow_lp']; t.filename = 'F:/ADP-Logs/vest_yellow_lp.tga'
        t.automated = True; t.prompt = False; t.replace_identical = True
        log('vest colour picture exported: %s' % unreal.Exporter.run_asset_export_task(t))
    except Exception as ex:
        log('vest colour picture not exported: %s' % ex)


try:
    copy_outfit()
    no_shoes()
    vest_material()
except Exception as ex:
    import traceback
    log('FAILED: %s %s' % (ex, traceback.format_exc()[-600:]))
with open('F:/ADP-Logs/ground-outfit-unreal.txt', 'w') as f:
    f.write('\n'.join(OUT) + '\n')
