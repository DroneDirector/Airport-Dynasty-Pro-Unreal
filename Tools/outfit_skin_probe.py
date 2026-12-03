# The skin-under-cloth probe (12-02, the cabin probe's lost script made again, now with the body too): dumps a built
# person's HEAD (face mesh), BODY and fitted OUTFIT meshes - LOD0 in bind pose, positions in cm, triangles, UV0 per
# vertex - as one json for Tools/outfit_skin_mask.py. Optionally also saves Epic's default-garment body mask as PNG
# (the base the outfit's own body mask is darkened onto). Run in UnrealEditor-Cmd:
#   -ExecutePythonScript="Tools/outfit_skin_probe.py MH_009_passenger F:/ADP-Work/skin/MH_009.json [epic_mask.png]"
import json, sys
import unreal

args = [a for a in sys.argv[1:] if not a.startswith('-')]
# several people in one session: names joined by commas, OUT a folder (each written as <OUT>/<name>.json)
NAMES = args[0].split(',')
eal = unreal.EditorAssetLibrary


def log(m):
    unreal.log('ADP_PROBE: ' + m)


def dump(path):
    a = unreal.load_asset(path)
    if a is None:
        log('%s: not found' % path); return None
    s = unreal.ADPClothTools.dump_mesh_lod0(a)
    if not s:
        log('%s (%s): no mesh' % (path, a.get_class().get_name())); return None
    m = json.loads(s)
    log('%s: %d vertices, %d triangles' % (path.rsplit('/', 1)[1], len(m['v']), len(m['t'])))
    return m


for NAME in NAMES:
    base = '/Game/People/Built/' + NAME
    OUT = args[1] if len(NAMES) == 1 else '%s/%s.json' % (args[1].rstrip('/'), NAME)
    try:
        out = {'name': NAME,
               'face': dump('%s/Face/SKM_%s_FaceMesh' % (base, NAME)),
               'body': dump('%s/Body/SKM_%s_BodyMesh' % (base, NAME))}
        cloth = [p.split('.')[0] for p in eal.list_assets(base + '/Clothing', recursive=False, include_folder=False)
                 if p.split('.')[0].endswith('_Outfits')]
        out['cloth'] = dump(cloth[0]) if cloth else None
        with open(OUT, 'w') as f:
            json.dump(out, f)
        log('written %s (face %s, body %s, cloth %s)' % (OUT, bool(out['face']), bool(out['body']), bool(out['cloth'])))
        if len(args) > 2:
            tex = unreal.load_asset('/MetaHumanCharacter/Optional/Clothing/DefaultGarment/ClothAssets/bodyShapeA/Textures/DG_BodyShapeA_BodyMask')
            t = unreal.AssetExportTask()
            t.object = tex; t.filename = args[2]; t.automated = True; t.replace_identical = True; t.prompt = False
            t.exporter = unreal.TextureExporterPNG()
            log('epic body mask exported: %s' % unreal.Exporter.run_asset_export_task(t))
    except Exception as e:
        unreal.log_error('ADP_PROBE: %s' % e)
log('DONE')
unreal.SystemLibrary.quit_editor()
