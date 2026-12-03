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
};
