# Body under the clothes hidden (owner, 2026-12-01: skin showed through the cabin crew's waistcoat at the collar and
# shoulders): each role outfit gets Epic's own default-garment body mask as its body hidden-face map, so the body's
# faces under the cloth are removed at build time and can't poke through. Run in the editor (UnrealEditor-Cmd):
#   -ExecutePythonScript="Tools/outfit_body_masks.py [set]"     (without 'set' it only reports what each outfit has)
import sys
import unreal

MASK = '/MetaHumanCharacter/Optional/Clothing/DefaultGarment/ClothAssets/bodyShapeA/Textures/DG_BodyShapeA_BodyMask'
OUTFITS = [
    '/Game/Outfits/DW_Vest_Tie_Outfit/WI_DW_Vest_Tie_Outfit',
    '/Game/outfit_67/WI_OA_outfit_67',
    '/Game/outfit_67_Security/WI_OA_outfit_67',
    '/Game/Outfits/CleanerUniform/WI_RelaxedHoodie',
    '/Game/Outfits/techwearOutfit/WI_OA_techwearOutfit',
    '/Game/Outfits/BusinessCasualOutfit/WI_OA_BusinessCasualOutfit',
    '/Game/Outfits/PilotOutfit/WI_OA_PilotOutfit',
    '/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment',
]
SET = 'set' in sys.argv[1:]
# outfits whose own mask leaves the body under the cloth (cabin vest: hands/feet only, 12-01 the chest poked through)
# its own mask kept the upper chest, Epic's t-shirt mask keeps the arms: Art/Outfits/T_ADP_CabinBodyMask.png is the two
# combined (darker of both), so under shirt + waistcoat only head, hands and feet stay
CABIN_MASK = '/Game/Outfits/DW_Vest_Tie_Outfit/DW_Vest_Tie_Outfit/Textures/T_ADP_CabinBodyMask'
REPLACE = {'/Game/Outfits/DW_Vest_Tie_Outfit/WI_DW_Vest_Tie_Outfit': CABIN_MASK}


def log(m):
    unreal.log('ADP_MASK: ' + m)


def editor_pipeline(wi):
    """The outfit's pipeline and its editor part (made, Epic's default class, when the item has none yet)."""
    p = wi.get_editor_property('pipeline')
    if p is None: return None, None
    ep = p.get_editor_property('editor_pipeline')
    if ep is None and SET:
        ep = unreal.new_object(unreal.MetaHumanOutfitEditorPipeline, outer=p)
        p.set_editor_property('editor_pipeline', ep)
        log('   editor pipeline made')
    return p, ep


if SET and not unreal.EditorAssetLibrary.does_asset_exist(CABIN_MASK):
    import os
    t = unreal.AssetImportTask()
    t.filename = os.path.join(unreal.Paths.project_dir(), 'Art/Outfits/T_ADP_CabinBodyMask.png')
    t.destination_path = CABIN_MASK.rsplit('/', 1)[0]; t.destination_name = 'T_ADP_CabinBodyMask'
    t.automated = True; t.save = True; t.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    log('cabin mask imported: %s' % unreal.EditorAssetLibrary.does_asset_exist(CABIN_MASK))
mask = unreal.load_asset(MASK)
log('mask %s' % ('found' if mask else 'MISSING'))
for path in OUTFITS:
    wi = unreal.load_asset(path)
    if not wi:
        log('%s: not found' % path); continue
    try:
        p, ep = editor_pipeline(wi)
        log('%s: pipeline %s, editor pipeline %s' % (path, p and p.get_class().get_name(), ep and ep.get_class().get_name()))
        if ep is None: continue
        T = unreal.ADPClothTools   # (Source/ADPEditorTools: the struct is out of Python's reach)
        cur = T.get_property_text(ep, 'BodyHiddenFaceMapTexture')
        log('   body mask now: %s' % cur)
        want = REPLACE.get(path) or (MASK if 'Texture=None' in cur.replace(' ', '') and 'DefaultGarment' not in path else None)
        if SET and mask and want and want.split('/')[-1] not in cur:
            import re
            new = re.sub(r'Texture=("[^"]*"|None)', 'Texture="%s"' % unreal.load_asset(want).get_path_name(), cur, count=1)
            got = T.set_property_from_text(ep, 'BodyHiddenFaceMapTexture', new)
            log('   body mask SET: %s' % got)
            if got: unreal.EditorAssetLibrary.save_loaded_asset(wi, False)
    except Exception as e:
        log('%s: %s' % (path, e))
log('DONE')
