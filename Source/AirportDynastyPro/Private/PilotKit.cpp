#include "PilotKit.h"
#include "ADPLog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "AnimationRuntime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FPart { FString Part, Mesh; FName Bone; FMatrix M; };
	struct FPilot { FString Rank; bool bSun = false; TArray<FPart> Parts; };

	// Content/Data/pilot-uniform.json, read once: each pilot's parts with their place in the body's bind pose
	// (component space, cm; axes = the part's X, Y, Z as columns, its scale included)
	const TMap<FString, FPilot>& Table()
	{
		static TMap<FString, FPilot> T;
		static bool bRead = false;
		if (bRead) return T;
		bRead = true;
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/pilot-uniform.json")))
			&& !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/pilot-uniform.json"))))
		{
			ADP_WARN(TEXT("PilotKit: no Data/pilot-uniform.json (Tools/pilot_uniform_unreal.py) - pilots without epaulettes and tie"));
			return T;
		}
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()) { ADP_WARN(TEXT("PilotKit: pilot-uniform.json unreadable")); return T; }
		auto Vec = [](const TArray<TSharedPtr<FJsonValue>>& A) { return A.Num() >= 3 ? FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()) : FVector::ZeroVector; };
		// (the glTF import gives the mesh its axes with these signs against the Blender numbers the parts were made in)
		FVector Flip(1.0);
		const TArray<TSharedPtr<FJsonValue>>* Ax = nullptr;
		if (Root->TryGetArrayField(TEXT("mesh_axes"), Ax)) Flip = Vec(*Ax);
		const TSharedPtr<FJsonObject>* Ps = nullptr;
		if (!Root->TryGetObjectField(TEXT("pilots"), Ps)) return T;
		for (const auto& KV : (*Ps)->Values)
		{
			const TSharedPtr<FJsonObject> O = KV.Value->AsObject();
			if (!O.IsValid()) continue;
			FPilot P; P.Rank = O->GetStringField(TEXT("rank")); O->TryGetBoolField(TEXT("sunglasses"), P.bSun);
			for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("parts")))
			{
				const TSharedPtr<FJsonObject> Q = V->AsObject();
				FPart R; R.Part = Q->GetStringField(TEXT("part")); R.Mesh = Q->GetStringField(TEXT("mesh")); R.Bone = FName(*Q->GetStringField(TEXT("bone")));
				const TArray<TSharedPtr<FJsonValue>>& C = Q->GetArrayField(TEXT("axes"));
				const FVector X = C.Num() == 3 ? Vec(C[0]->AsArray()) : FVector::XAxisVector, Y = C.Num() == 3 ? Vec(C[1]->AsArray()) : FVector::YAxisVector, Z = C.Num() == 3 ? Vec(C[2]->AsArray()) : FVector::ZAxisVector;
				R.M = FMatrix(X * Flip.X, Y * Flip.Y, Z * Flip.Z, Vec(Q->GetArrayField(TEXT("loc"))));
				P.Parts.Add(R);
			}
			T.Add(KV.Key, MoveTemp(P));
		}
		ADP_LOG(TEXT("PilotKit: uniform parts for %d pilots"), T.Num());
		return T;
	}
}

FString UADPPilotKit::Rank(const FString& Name) { const FPilot* P = Table().Find(Name); return P ? P->Rank : FString(); }
bool UADPPilotKit::SunglassesFit(const FString& Name) { const FPilot* P = Table().Find(Name); return P && P->bSun; }

int32 UADPPilotKit::Wear(AActor* A, USkeletalMeshComponent* Body, const FString& Name)
{
	const FPilot* P = Table().Find(Name);
	if (!A || !Body || !P || !Body->GetSkeletalMeshAsset()) return 0;
	TInlineComponentArray<UStaticMeshComponent*> Have(A);
	for (UStaticMeshComponent* S : Have) if (S->GetName().StartsWith(TEXT("PilotKit_"))) return 0;   // (once)
	const FReferenceSkeleton& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	int32 On = 0;
	for (const FPart& R : P->Parts)
	{
		const int32 Bi = Ref.FindBoneIndex(R.Bone);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *R.Mesh);
		if (Bi == INDEX_NONE || !M) { ADP_WARN(TEXT("PilotKit: %s %s not put on (%s)"), *Name, *R.Part, Bi == INDEX_NONE ? TEXT("no such bone") : TEXT("mesh not imported")); continue; }
		// the part's place in the bind pose, taken relative to its bone's bind pose: on the bone it follows the body
		const FMatrix BoneM = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Bi).ToMatrixWithScale();
		const FTransform Rel(R.M * BoneM.Inverse());
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(A, *FString::Printf(TEXT("PilotKit_%s"), *R.Part));
		S->SetStaticMesh(M);
		S->SetupAttachment(Body, R.Bone);
		S->SetRelativeTransform(Rel);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCanEverAffectNavigation(false); S->SetGenerateOverlapEvents(false);
		S->SetReceivesDecals(false);
		S->RegisterComponent();
		A->AddInstanceComponent(S);
		++On;
	}
	ADP_LOG(TEXT("PilotKit: %s (%s) wears %d of %d uniform parts"), *Name, *P->Rank, On, P->Parts.Num());
	return On;
}

int32 UADPPilotKit::WearOn(AActor* Person)
{
	if (!Person) return 0;
	const FString Path = Person->GetClass()->GetPathName();
	const int32 At = Path.Find(TEXT("/Built/"));
	if (At == INDEX_NONE) return 0;
	FString Name = Path.Mid(At + 7); Name = Name.Left(Name.Find(TEXT("/")));
	TInlineComponentArray<USkeletalMeshComponent*> Skels(Person);
	for (USkeletalMeshComponent* Sk : Skels) if (Sk->GetName().StartsWith(TEXT("Body"))) return Wear(Person, Sk, Name);
	return 0;
}
