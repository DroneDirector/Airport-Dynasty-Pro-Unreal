"""Security uniform (owner 12-02), editor side, copy only: /Game/outfit_67_Security.
 * Patches_Diffuse + NormalMap__1_ replaced by the SECURITY versions (Tools/security_uniform_patches.py), settings kept
 * the cap hidden: the copy's Headwear material (used only by SKM_Hat_a/b) becomes Masked with opacity 0, so every
   MetaHuman wearing the copy (built outfits point straight at these materials) shows no cap and casts no cap shadow
 * checks: textures read back from the assets, no link from the copy into /Game/outfit_67 (the police set)
Run: UnrealEditor-Cmd AirportDynastyPro.uproject -ExecutePythonScript="Tools/security_uniform_ue.py <work dir>"
"""
import unreal, sys
W = (sys.argv[1] if len(sys.argv) > 1 else 'F:/ADP-Work/security-uniform').rstrip('/') + '/'
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()
C = '/Game/outfit_67_Security'; TX = C + '/outfit_67/textures'
L = open(W + 'ue_result.txt', 'w')
def log(*a):
    L.write(' '.join(str(x) for x in a) + '\n'); L.flush()

for name in ('Patches_Diffuse', 'NormalMap__1_'):
    old = unreal.load_asset(TX + '/' + name)
    keep = {k: old.get_editor_property(k) for k in ('compression_settings', 'srgb', 'lod_group', 'mip_gen_settings')}
    t = unreal.AssetImportTask()
    t.filename = W + 'import/' + name + '.png'; t.destination_path = TX; t.destination_name = name
    t.replace_existing = True; t.replace_existing_settings = False; t.automated = True; t.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    tex = unreal.load_asset(TX + '/' + name)
    for k, v in keep.items(): tex.set_editor_property(k, v)
    eal.save_loaded_asset(tex, False)
    log('imported', name, list(t.imported_object_paths), {k: str(tex.get_editor_property(k)) for k in keep})
    x = unreal.AssetExportTask(); x.object = tex; x.filename = W + 'after/' + name + '.png'; x.automated = True
    x.prompt = False; x.replace_identical = True; x.exporter = unreal.TextureExporterPNG()
    log('  read back', unreal.Exporter.run_asset_export_task(x))

m = unreal.load_asset(C + '/outfit_67/Materials/Headwear')
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
m.set_editor_property('opacity_mask_clip_value', 0.5)
c = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -600, 600)
c.set_editor_property('r', 0.0)
ok = mel.connect_material_property(c, '', unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(m)
eal.save_loaded_asset(m, False)
log('Headwear: opacity mask 0 connected', ok, 'blend', m.get_editor_property('blend_mode'))
for mesh in ('A/SKM_Hat_a', 'B/SKM_Hat_b'):
    sk = unreal.load_asset(C + '/outfit_67/Meshes/' + mesh)
    log(mesh, [s.material_interface.get_path_name() for s in sk.get_editor_property('materials')])
users = [str(r) for r in ar.get_referencers(C + '/outfit_67/Materials/Headwear', unreal.AssetRegistryDependencyOptions()) or []]
log('Headwear used by', users)
bad = []
for a in eal.list_assets(C, recursive=True):
    for d in ar.get_dependencies(a.split('.')[0], unreal.AssetRegistryDependencyOptions()) or []:
        if str(d).startswith('/Game/outfit_67/'): bad.append('%s -> %s' % (a, d))
log('links from the copy into the police set:', len(bad), bad[:5])
L.close()
unreal.SystemLibrary.quit_editor()
