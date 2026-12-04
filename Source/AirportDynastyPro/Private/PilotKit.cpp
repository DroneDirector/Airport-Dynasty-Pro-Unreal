#include "PilotKit.h"
#include "ADPLog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Font.h"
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
	struct FPart { FString Part, Mesh; FName Bone; FMatrix M; float Out = 0.f, Tilt = 0.f; };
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
				double Out = 0.0; if (Q->TryGetNumberField(TEXT("out_cm"), Out)) R.Out = float(Out);   // (moved further out of the shirt along its own normal)
				double Tilt = 0.0; if (Q->TryGetNumberField(TEXT("tilt_deg"), Tilt)) R.Tilt = float(Tilt);   // (turned down at its -X end round its +X end: epaulettes)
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
	// owner 12-04: no tie for now - open collar as pilots wear it without one (tie, tie bar and the white closure under the knot stay off)
	static const TSet<FString> Off = { TEXT("Tie"), TEXT("TieBar"), TEXT("CollarFill") };
	for (const FPart& R : P->Parts)
	{
		if (Off.Contains(R.Part)) continue;
		const int32 Bi = Ref.FindBoneIndex(R.Bone);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *R.Mesh);
		if (Bi == INDEX_NONE || !M) { ADP_WARN(TEXT("PilotKit: %s %s not put on (%s)"), *Name, *R.Part, Bi == INDEX_NONE ? TEXT("no such bone") : TEXT("mesh not imported")); continue; }
		// the part's place in the bind pose, taken relative to its bone's bind pose: on the bone it follows the body
		const FMatrix BoneM = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Bi).ToMatrixWithScale();
		FMatrix PartM = R.M;
		if (R.Out != 0.f) PartM.SetOrigin(R.M.GetOrigin() + R.M.GetUnitAxis(EAxis::Z) * R.Out);
		if (R.Tilt != 0.f)
		{
			// owner 12-04: the epaulette lifted off the shoulder at its collar end - the fit is made on the shirt's bind pose and
			// the posed shoulder falls away toward the neck. The rigid board is turned round its sleeve end (mesh +X end,
			// underside level) so the collar end comes down onto the shirt; the sleeve end stays where it was.
			// 12-04 (3): the flat board's sleeve end stood off the posed shoulder (the shirt follows the upper arm down there):
			// a negative tilt turns it round its collar end (mesh -X end) so the sleeve end comes down instead.
			const FVector Pv(R.Tilt > 0.f ? M->GetBoundingBox().Max.X : M->GetBoundingBox().Min.X, 0.0, 0.0);
			PartM = FTranslationMatrix(-Pv) * FRotationMatrix(FRotator(R.Tilt, 0.f, 0.f)) * FTranslationMatrix(Pv) * PartM;
		}
		const FTransform Rel(PartM * BoneM.Inverse());
		UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(A, *FString::Printf(TEXT("PilotKit_%s"), *R.Part));
		S->SetStaticMesh(M);
		S->SetupAttachment(Body, R.Bone);
		S->SetRelativeTransform(Rel);
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCanEverAffectNavigation(false); S->SetGenerateOverlapEvents(false);
		S->SetReceivesDecals(false);
		S->RegisterComponent();
		A->AddInstanceComponent(S);
		++On;
		if (R.Part == TEXT("NameBadge"))
		{
			// the name, engraved in the badge's enamel face: a text plane on the face's highest point, square to the badge
			// (reads from the person's right to left = the viewer's left to right, upright on the chest, facing out)
			const FBox B = M->GetBoundingBox();
			const FVector U = PartM.GetUnitAxis(EAxis::X), Up = PartM.GetUnitAxis(EAxis::Y), N = PartM.GetUnitAxis(EAxis::Z);   // (mesh Y is flipped: up)
			const FVector Face = PartM.TransformPosition(FVector(B.GetCenter().X, B.GetCenter().Y, B.Max.Z + 0.012f));
			const FMatrix TextM(N, -U, Up, Face);   // (a text plane faces +X and reads along -Y)
			UTextRenderComponent* T = NewObject<UTextRenderComponent>(A, TEXT("PilotKit_NameText"));
			T->SetupAttachment(Body, R.Bone);
			T->SetRelativeTransform(FTransform(TextM * BoneM.Inverse()));
			static UMaterialInterface* Engr = [] { UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/People/PilotUniform/M_PU_BadgeText.M_PU_BadgeText")); if (Mi) Mi->AddToRoot(); return Mi; }();
			if (Engr) T->SetTextMaterial(Engr); else ADP_WARN(TEXT("PilotKit: M_PU_BadgeText not imported (Tools/pilot_uniform_unreal.py) - %s's badge name in the engine's text material"), *Name);
			T->SetHorizontalAlignment(EHTA_Center); T->SetVerticalAlignment(EVRTA_TextCenter);
			T->SetTextRenderColor(FColor(212, 172, 84));   // (brushed gold, as the badge rim: the material takes it as its colour)
			T->SetCastShadow(false); T->SetCollisionEnabled(ECollisionEnabled::NoCollision); T->SetCanEverAffectNavigation(false); T->SetGenerateOverlapEvents(false);
			T->ComponentTags.Add(FName(*FString::Printf(TEXT("BadgeFace=%.2f,%.2f"), B.GetSize().X - 0.7f, B.GetSize().Y - 0.62f)));   // (room for the letters inside the rim, cm)
			T->SetText(FText::GetEmpty());
			T->RegisterComponent();
			A->AddInstanceComponent(T);
		}
	}
	ADP_LOG(TEXT("PilotKit: %s (%s) wears %d of %d uniform parts"), *Name, *P->Rank, On, P->Parts.Num());
	return On;
}

void UADPPilotKit::ShowName(AActor* A, const FString& Who)
{
	if (!A) return;
	TInlineComponentArray<UTextRenderComponent*> Ts(A);
	UTextRenderComponent* T = nullptr;
	for (UTextRenderComponent* X : Ts) if (X->GetName() == TEXT("PilotKit_NameText")) T = X;
	if (!T) return;   // (no badge: not a pilot, or the part is not imported)
	float W = 6.0f, H = 1.1f;
	for (const FName& Tag : T->ComponentTags) { FString S = Tag.ToString(), L, R; if (S.RemoveFromStart(TEXT("BadgeFace=")) && S.Split(TEXT(","), &L, &R)) { W = FCString::Atof(*L); H = FCString::Atof(*R); } }
	// "L. MARTIN" when the game knows a surname (hired / staff pilots), else the first name; capitals, as engraved badges are
	FString Text = Who.TrimStartAndEnd(), F, L;
	if (Text.Split(TEXT(" "), &F, &L, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && !F.IsEmpty() && !L.IsEmpty()) Text = F.Left(1) + TEXT(". ") + L;
	Text = Text.ToUpper();
	// as big as the plate allows: the line box = the inner height, so the capitals (~0.6 of a Roboto line) are ~60 % of it,
	// centred (Roboto's cap middle sits on the line middle); a long name is narrowed to the plate's width, never made lower
	T->SetWorldSize(H);
	T->SetXScale(1.f);
	T->SetHorizSpacingAdjust(T->Font ? 0.22f * T->Font->GetMaxCharHeight() : 0.f);   // (font units: 22 % of a line)   // (open spacing: far away the font's distance field blurs, close letters run together)
	T->SetText(FText::FromString(Text));
	const FVector Sz = T->GetTextLocalSize();   // (0, width, height) at this size
	const float Wd = float(Sz.Y), Ht = float(Sz.Z);
	const float K = Wd > W && Wd > 0.f ? W / Wd : 1.f;
	T->SetXScale(K);
	ADP_LOG(TEXT("PilotKit: badge of %s reads \"%s\" (%.1f x %.1f mm line, caps ~%.1f mm, inner %.1f x %.1f mm, width x%.2f)"), *A->GetName(), *Text, Wd * K * 10.f, Ht * 10.f, Ht * 6.f, W * 10.f, H * 10.f, K);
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
