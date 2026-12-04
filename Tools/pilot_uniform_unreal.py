# The pilot uniform into Unreal (owner 12-03): run headless in the editor, no person is rebuilt.
#   UnrealEditor-Cmd AirportDynastyPro.uproject -ExecutePythonScript="Tools/pilot_uniform_unreal.py [check=MH_060_pilot]" -unattended -RenderOffscreen -dx12  (check: -nullrhi crashes the MetaHuman spawn; add only=check to skip the import)
# 1. /Game/Outfits/BusinessCasualOutfit copied to /Game/Outfits/PilotOutfit (the original untouched; owner 12-03 18:47:
#    copy, not rename), its wardrobe item named WI_OA_PilotOutfit, the copy's trousers material (MI_Pants) made black.
# 2. The uniform add-ons (Art/PilotUniform/make_pilot_uniform.py -> F:/ADP-Work/pilot-uniform/*.glb, one shape per pilot)
#    imported as separate static meshes into /Game/People/PilotUniform, Nanite on (fine position precision: they lie
#    1-2 mm over the shirt).
# 3. Data/pilot-uniform.json (+ Content/Data copy) written for the game (PilotKit.cpp): per pilot its rank, sunglasses
#    fit and every part with its bone and its place in the bind pose (Art/PilotUniform/fit.json).
# 4. check=<name>: that built pilot placed in the editor world (not saved), the parts put on by UADPPilotKit::WearOn,
#    each listed with its bone and how far it lies from the place fit.json gives it; the actor removed again.
import json, os, stat, struct, sys
import unreal

REPO = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()).rstrip('/')
PLACE_PILOTS = json.load(open(os.path.join(REPO, 'Data', 'pilot-uniform-placement.json'))).get('pilots', {})
SRC, DST = '/Game/Outfits/BusinessCasualOutfit', '/Game/Outfits/PilotOutfit'
WI_SRC, WI = DST + '/WI_OA_BusinessCasualOutfit', DST + '/WI_OA_PilotOutfit'
PARTS = '/Game/People/PilotUniform'
GLB = 'F:/ADP-Work/pilot-uniform'
BLACK = unreal.LinearColor(0.02, 0.02, 0.03, 1.0)   # (the pilots' trouser colour in make_metahumans.py ROLES)
# (owner 12-04: shirt cloth showed through the name badge in the game. The fit is made on the shirt's bind pose (LOD0),
# 1.2-1.8 mm clear; the posed, animated shirt rises higher there. The badge is moved this much further out along its normal.)
OUT_CM = {'NameBadge': 0.25}
# (owner 12-04: the epaulettes lifted off the shoulder at the collar end in the posed body. PilotKit turns each board this many
# degrees round its sleeve end so the collar end comes down onto the shirt.)
TILT_DEG = {'Epaulette_L': -6.0, 'Epaulette_R': -6.0}   # 12-04 (3): flat boards, turned round the collar end (sleeve end down)
SUN_NOT = ('063', '065', '066')                       # (owner 12-03: sunglasses fit 13 pilots, not these three)
eal = unreal.EditorAssetLibrary
ARGS = [a for a in sys.argv[1:]]
CHECK = ([a[6:] for a in ARGS if a.startswith('check=')] or [''])[0]
OUT = []


def log(m):
    OUT.append(m); unreal.log('ADP_PILOT: ' + m)


def copy_outfit():
    if not eal.does_asset_exist(WI):
        if not eal.does_directory_exist(DST):
            ok = eal.duplicate_directory(SRC, DST)
            log('outfit copied to %s: %s' % (DST, ok))
        if eal.does_asset_exist(WI_SRC):
            log('wardrobe item renamed: %s' % eal.rename_asset(WI_SRC, WI))
    else:
        log('PilotOutfit there already')
    # the copy must stand alone: nothing of it may point back into the original
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    opts = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
    back = set()
    for path in eal.list_assets(DST, recursive=True, include_folder=False):
        pkg = path.split('.')[0]
        for d in reg.get_dependencies(pkg, opts) or []:
            if str(d).startswith(SRC + '/'): back.add('%s -> %s' % (pkg.rsplit('/', 1)[1], str(d).rsplit('/', 1)[1]))
    log('copy refers back to the original: %d %s' % (len(back), sorted(back)[:8]))
    # the trousers black: the copy's own MI_Pants
    mi = unreal.load_asset(DST + '/BusinessCasualOutfit/Materials/MI_Pants')
    if mi is None:
        log('MI_Pants of the copy not found'); return
    mel = unreal.MaterialEditingLibrary
    vec = [str(n) for n in mel.get_vector_parameter_names(mi)]
    sca = [str(n) for n in mel.get_scalar_parameter_names(mi)]
    tex = [str(n) for n in mel.get_texture_parameter_names(mi)]
    log('MI_Pants parameters: vector %s scalar %s texture %s' % (vec, sca, tex))
    hit = [n for n in vec if any(k in n.lower() for k in ('color', 'colour', 'tint', 'albedo', 'base'))]
    for n in hit:
        mel.set_material_instance_vector_parameter_value(mi, n, BLACK)
    if hit:
        mel.update_material_instance(mi); eal.save_loaded_asset(mi, False)
    log('trousers black through %s' % (hit or 'NO colour parameter - only the outfit SecondaryColor'))


def glb_bounds(path):
    # POSITION accessor min/max of the first primitive, glTF (Y up) -> Blender (Z up) cm
    with open(path, 'rb') as f:
        f.read(12); n, _ = struct.unpack('<II', f.read(8)); js = json.loads(f.read(n))
    lo, hi = [0] * 3, [0] * 3
    acc = [js['accessors'][p['attributes']['POSITION']] for m in js['meshes'] for p in m['primitives']]
    mn = [min(a['min'][i] for a in acc) for i in range(3)]; mx = [max(a['max'][i] for a in acc) for i in range(3)]
    # Blender (x, y, z) = glTF (x, -z, y)
    return [mn[0] * 100, -mx[2] * 100, mn[1] * 100], [mx[0] * 100, -mn[2] * 100, mx[1] * 100]


def import_parts(fit):
    meshes = sorted({p['mesh'] for e in fit['pilots'].values() for p in e['parts'].values()})
    # parts=<prefix>: only those meshes imported again (12-04: re-importing all ~100 crashed the editor twice)
    only = next((x[6:] for x in ARGS if x.startswith('parts=')), None)
    redo = [m for m in meshes if not only or any(m.startswith(x) for x in only.split(','))]   # (parts=Epaulette,Wings_MH_069: several prefixes)
    # (.uasset read-only after a commit: cleared first, or the old mesh stays without any error)
    root = os.path.join(REPO, 'Content', PARTS[len('/Game/'):])
    if os.path.isdir(root):
        for dp, _, fs in os.walk(root):
            for f in fs: os.chmod(os.path.join(dp, f), stat.S_IWRITE | stat.S_IREAD)
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    for m in redo:
        params = unreal.ImportAssetParameters(); params.is_automated = True
        try: params.replace_existing = True
        except Exception: pass
        manager.import_asset(PARTS, unreal.InterchangeManager.create_source_data('%s/%s.glb' % (GLB, m)), params)
    manager.wait_until_all_tasks_done(False)
    found = {}
    for path in eal.list_assets(PARTS, recursive=True, include_folder=False):
        a = unreal.load_asset(path)
        if isinstance(a, unreal.StaticMesh):
            nm = a.get_name()
            key = next((m for m in meshes if nm == m or nm == 'SM_' + m), None)
            if key is None:   # (named otherwise by the import: its source file tells)
                try:
                    srcf = os.path.basename(a.get_editor_property('asset_import_data').get_first_filename())
                    key = next((m for m in meshes if srcf == m + '.glb'), None)
                except Exception: pass
            if key in found: log('two meshes from %s: %s' % (key, nm))
            if key: found[key] = a
    for m, a in found.items():
        ns = a.get_editor_property('nanite_settings')
        if not ns.enabled or ns.position_precision != 6:
            ns.enabled = True; ns.position_precision = 6   # (1/64 cm)
            a.set_editor_property('nanite_settings', ns); eal.save_loaded_asset(a, False)
        empty = [i for i, s in enumerate(a.get_editor_property('static_materials')) if not s.material_interface]
        if empty: log('%s: EMPTY material slots %s' % (m, empty))
    eal.save_directory(PARTS, only_if_is_dirty=True, recursive=True)   # (save_dirty_packages crashed 12-04)
    log('parts imported: %d of %d meshes, Nanite on (precision 1/64 cm)' % (len(found), len(meshes)))
    missing = [m for m in meshes if m not in found]
    if missing: log('NOT imported: %s' % missing[:10])
    return found


def mesh_axes(found):
    # the glTF import's signs per axis: the collar closure sits in plain component space (identity place), so its box in
    # Unreal against its box in the Blender numbers tells which axis came in mirrored
    a = found.get('CollarFill_MH_060')
    if a is None: return [1, 1, 1]
    lo, hi = glb_bounds('%s/CollarFill_MH_060.glb' % GLB)
    b = a.get_bounding_box(); ulo = [b.min.x, b.min.y, b.min.z]; uhi = [b.max.x, b.max.y, b.max.z]
    ax = []
    for i in range(3):
        same = abs(ulo[i] - lo[i]) + abs(uhi[i] - hi[i]); flip = abs(ulo[i] + hi[i]) + abs(uhi[i] + lo[i])
        ax.append(1 if same <= flip else -1)
    log('axes: blender box %s..%s, unreal box %s..%s -> signs %s' % ([round(v, 2) for v in lo], [round(v, 2) for v in hi],
        [round(v, 2) for v in ulo], [round(v, 2) for v in uhi], ax))
    return ax


def write_json(fit, found, ax):
    out = {'about': 'Pilot uniform parts put on at run time by PilotKit.cpp (Tools/pilot_uniform_unreal.py from '
                    'Art/PilotUniform/fit.json): bind-pose component space cm, axes = part X,Y,Z (scale included)',
           'mesh_axes': ax, 'pilots': {}}
    for name, e in sorted(fit['pilots'].items()):
        pid = name[3:6]
        parts = []
        for part, p in e['parts'].items():
            a = found.get(p['mesh'])
            if a is None: continue
            cols = p.get('matrix_cols') or [[1, 0, 0], [0, 1, 0], [0, 0, 1]]
            sc = p.get('scale') or [1, 1, 1]
            axes = [[c * sc[i] for c in cols[i]] for i in range(3)]
            parts.append({'part': part, 'mesh': a.get_path_name(), 'bone': p['bone'], 'loc': p['location_cm'], 'axes': axes})
            if part in OUT_CM: parts[-1]['out_cm'] = OUT_CM[part]
            own = PLACE_PILOTS.get(name, {}).get(part, {})   # 12-04: one pilot's own lift (Data/pilot-uniform-placement.json 'pilots')
            if 'out_cm' in own: parts[-1]['out_cm'] = float(own['out_cm'])
            if part in TILT_DEG: parts[-1]['tilt_deg'] = TILT_DEG[part]
        out['pilots'][name] = {'rank': e['rank'], 'sunglasses': pid not in SUN_NOT, 'parts': parts}
    txt = json.dumps(out, indent=1)
    for d in ('Data', 'Content/Data'):
        with open(os.path.join(REPO, d, 'pilot-uniform.json'), 'w') as f: f.write(txt)
    log('Data/pilot-uniform.json: %d pilots, %d parts' % (len(out['pilots']), sum(len(v['parts']) for v in out['pilots'].values())))
    return out


def badge_text_material():
    # the pilot's name engraved in the badge (PilotKit.cpp ShowName): lit brushed gold letters cut out of the text plane by
    # the font's distance field (masked, no glow), the colour from the text component (vertex colour)
    path = PARTS + '/M_PU_BadgeText'
    if eal.does_asset_exist(path):
        eal.delete_asset(path); log('M_PU_BadgeText remade')
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_PU_BadgeText', PARTS, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property('opacity_mask_clip_value', 0.5)   # (the glyph edge: lower fills letters together when far
    f = mel.create_material_expression(m, unreal.MaterialExpressionFontSampleParameter, -500, 100)
    f.set_editor_property('parameter_name', 'Font')
    f.set_editor_property('font', unreal.load_asset('/Engine/EngineFonts/RobotoDistanceField'))
    vc = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -500, -150)
    met = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 0); met.set_editor_property('r', 0.4)   # (part metal: bright in any light, clear on the black plate
    rgh = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 60); rgh.set_editor_property('r', 0.4)
    mel.connect_material_property(vc, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(met, '', unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(rgh, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(f, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(m)
    log('M_PU_BadgeText made: %s' % eal.save_asset(path))


def check(name, fit):
    cls = unreal.EditorAssetLibrary.load_blueprint_class('/Game/People/Built/%s/BP_%s' % (name, name))
    if cls is None:
        log('check: %s is not built' % name); return
    # the editor's start-up world crashed a headless spawn (divide by zero in Engine): use an empty unsaved map
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    log('check: empty unsaved map opened')
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    act = sub.spawn_actor_from_class(cls, unreal.Vector(0, 0, 100000), unreal.Rotator(0, 0, 0), transient=True)
    try:
        n = unreal.ADPPilotKit.wear_on(act)
        body = next((c for c in act.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name().startswith('Body')), None)
        bt = body.get_world_transform() if body else None
        want = fit['pilots'][name]['parts']
        log('check %s: %d parts on (rank %s)' % (name, n, fit['pilots'][name]['rank']))
        for c in act.get_components_by_class(unreal.StaticMeshComponent):
            if not c.get_name().startswith('PilotKit_'): continue
            part = c.get_name()[9:]
            cs = bt.inverse_transform_location(c.get_world_location()) if bt else unreal.Vector()
            w = want.get(part, {}).get('location_cm', [0, 0, 0])
            d = ((cs.x - w[0]) ** 2 + (cs.y - w[1]) ** 2 + (cs.z - w[2]) ** 2) ** 0.5
            log('  %-12s on %-10s mesh %-20s off its fitted place by %.2f cm' % (part, c.get_attach_socket_name(),
                c.static_mesh.get_name() if c.static_mesh else 'NONE', d))
    finally:
        sub.destroy_actor(act)


try:
    fit = json.load(open(os.path.join(REPO, 'Art/PilotUniform/fit.json')))
    if 'only=text' in ARGS: badge_text_material()
    elif 'only=check' not in ARGS:
        badge_text_material()
        copy_outfit()
        found = import_parts(fit)
        ax = mesh_axes(found)
        write_json(fit, found, ax)
    if CHECK: check(CHECK, fit)
except Exception as ex:
    import traceback
    log('FAILED: %s %s' % (ex, traceback.format_exc()[-600:]))
with open('F:/ADP-Logs/pilot-uniform-unreal.txt', 'w') as f:
    f.write('\n'.join(OUT) + '\n')
