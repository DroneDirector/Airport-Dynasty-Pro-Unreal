// The clothes pipeline's editor helpers (2026-11-13), called from Tools/make_outfit.py: give a cloth or outfit asset
// its dataflow graph and terminal, set an outfit's sized sources (garment + the body it was made on), and regenerate.
#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ChaosOutfitAsset/SizedOutfitSource.h"
#include "ADPClothTools.generated.h"

UCLASS()
class ADPEDITORTOOLS_API UADPClothTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** The asset (a cloth asset or an outfit asset) made by this dataflow from this terminal node. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static bool SetDataflow(UObject* Asset, UObject* Dataflow, FName Terminal);

	/** An outfit's sizes: each a garment (cloth asset) and the body it was tailored on; then the outfit is made. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static bool SetSizedOutfitSources(UObject* Asset, FName Variable, const TArray<FChaosSizedOutfitSource>& Sources);

	/** Re-run the asset's dataflow (and the assets made from it). */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static bool Regenerate(UObject* Asset);

	/** The asset's variables, as text (to check what the dataflow reads). */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString DescribeDataflow(UObject* Asset);

	/** Any property of an object set from its text form, as the details panel would (2026-12-01: an outfit's body
	 *  hidden-face map lives in a struct Python can't reach). Returns the property's text afterwards, or "" on failure. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString SetPropertyFromText(UObject* Object, FName Property, const FString& Text);

	/** A property's text form ("" when there is none). */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString GetPropertyText(UObject* Object, FName Property);

	/** A mesh's LOD0 in its bind pose as json {"v":[[x,y,z]..],"t":[[a,b,c]..],"uv":[[u,v]..] (per vertex, UV0)}, for the
	 *  skin-under-cloth probe (Tools/outfit_skin_probe.py, 12-02). A skeletal mesh (head, body) or a cloth / outfit
	 *  asset (every piece's LOD0 render mesh, joined). "" when the asset has no mesh. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString DumpMeshLOD0(UObject* Asset);

	/** Skin under an outfit removed from a BUILT person's mesh (12-03): Unreal's own hidden-face removal
	 *  (UE::MetaHuman::GeometryRemoval::RemoveAndShrinkGeometry, the same call the build makes) run on every LOD of the
	 *  saved mesh with this map. SkinSlotsOnly: only the head's skin sections (head_*_shader_shader), as the build does
	 *  for the face. Returns a one-line report per LOD (sections matched, triangles before -> after) or the failure. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString StripHiddenFaces(UObject* Mesh, UTexture2D* Map, float MaxCullValue, float MinKeepValue, float MaxShrinkDistance, bool SkinSlotsOnly);

	/** Head over body at the front of the neck (12-04, women pilots: MH_069's face mesh ended 0.6 cm behind and 0.56 cm above
	 *  the body's top edge at the front centre, so the open V showed a slit). On a BUILT person, after StripHiddenFaces: the face's
	 *  lowest skin at the front of the neck is lowered until it reaches WantOverlap cm below the body's front top edge and brought
	 *  forward to Clear cm in front of the body skin, faded out over Band cm upward and from HalfWidth to 2*HalfWidth cm sideways;
	 *  every LOD. Returns a one-line report. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString OverlapNeckSeam(UObject* FaceMesh, UObject* BodyMesh, float WantOverlap, float Clear, float Band, float HalfWidth);

	/** Rolled sleeves onto the forearm (12-04, owner: "make sure the arm really sits under the sleeve"; MH_069's rolled cuff
	 *  opening was ~6.9 cm in radius round a ~4.5 cm forearm, so the inside of the sleeve showed). On a BUILT person's outfit mesh (a baked skeletal mesh): per arm
	 *  (|x| > MinAbsX), the cloth within Band cm above the sleeve's lowest point is moved in toward the forearm until its
	 *  innermost layer lies Clear cm off the body skin, full at the cuff edge and faded to 0 at Band (layers keep their
	 *  spacing); every LOD. Returns a one-line report. */
	UFUNCTION(BlueprintCallable, Category = "ADP|Clothes")
	static FString TuckCuffs(UObject* OutfitMesh, UObject* BodyMesh, float Band, float Clear, float MinAbsX);
};
