// MetaHuman proportions (to-do 402, 2026-12-04), called from Tools/make_metahumans.py: the Creator's own Head Scale
// (Face > Head Parameters, the head's size relative to the body, 0.8..1.3; the neck blends into the body by Epic's own
// body-blend mask) is not reachable from Python, nor are the meshes being edited, which the script measures.
#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ADPMetaHumanTools.generated.h"

class UMetaHumanCharacter;
class USkeletalMesh;

UCLASS()
class ADPEDITORTOOLS_API UADPMetaHumanTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** The face (bFace) or body mesh of a character open for editing, as it stands now (bind pose, feet on z 0).
	 *  Owned by the editor: read only. None when the character is not open for editing. */
	UFUNCTION(BlueprintCallable, Category = "ADP|People")
	static USkeletalMesh* EditedMesh(UMetaHumanCharacter* Character, bool bFace);

	/** The character's Head Scale (1 = as the face was made). */
	UFUNCTION(BlueprintCallable, Category = "ADP|People")
	static float GetHeadScale(UMetaHumanCharacter* Character);

	/** Sets the Head Scale as the Creator's slider does (clamped 0.8..1.3). A rigged face is unrigged first, as the
	 *  Creator only lets an unrigged face be reshaped (its joints would no longer match): the caller then asks for
	 *  auto-rigging again. Returns 0 failed, 1 set, 2 set and the face rig removed. */
	UFUNCTION(BlueprintCallable, Category = "ADP|People")
	static int32 SetHeadScale(UMetaHumanCharacter* Character, float Scale);
};
