#include "ADPMetaHumanTools.h"
#include "MetaHumanCharacter.h"
#include "MetaHumanCharacterEditorSubsystem.h"
#include "Engine/SkeletalMesh.h"

static UMetaHumanCharacterEditorSubsystem* MHEditing(UMetaHumanCharacter* Character)
{
	UMetaHumanCharacterEditorSubsystem* S = UMetaHumanCharacterEditorSubsystem::Get();
	if (!S || !Character || !S->IsObjectAddedForEditing(Character))
	{
		UE_LOG(LogTemp, Warning, TEXT("ADPMetaHumanTools: %s is not open for editing"), Character ? *Character->GetName() : TEXT("(none)"));
		return nullptr;
	}
	return S;
}

USkeletalMesh* UADPMetaHumanTools::EditedMesh(UMetaHumanCharacter* Character, bool bFace)
{
	UMetaHumanCharacterEditorSubsystem* S = MHEditing(Character);
	if (!S) return nullptr;
	FMetaHumanCharacterPreviewAssets Assets;
	if (!S->TryGetCharacterPreviewAssets(Character, Assets)) return nullptr;
	return bFace ? Assets.FaceMesh.Get() : Assets.BodyMesh.Get();
}

float UADPMetaHumanTools::GetHeadScale(UMetaHumanCharacter* Character)
{
	return Character ? Character->FaceEvaluationSettings.HeadScale : 1.0f;
}

int32 UADPMetaHumanTools::SetHeadScale(UMetaHumanCharacter* Character, float Scale)
{
	UMetaHumanCharacterEditorSubsystem* S = MHEditing(Character);
	if (!S) return 0;
	FMetaHumanCharacterFaceEvaluationSettings Settings = Character->FaceEvaluationSettings;
	Settings.HeadScale = FMath::Clamp(Scale, 0.8f, 1.3f);
	if (FMath::IsNearlyEqual(Settings.HeadScale, Character->FaceEvaluationSettings.HeadScale, 1e-4f)) return 1;
	const bool bRigged = Character->HasFaceDNA();
	if (bRigged) S->RemoveFaceRig(Character);
	S->CommitFaceEvaluationSettings(Character, Settings);
	return bRigged ? 2 : 1;
}
