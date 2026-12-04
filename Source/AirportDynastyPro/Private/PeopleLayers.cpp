#include "PeopleLayers.h"
#include "Materials/MaterialInstance.h"
#include "ADPLog.h"
#include "PerfLog.h"
#include "GroomComponent.h"
#include "GroomAsset.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LODSyncComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "SceneInterface.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
	constexpr float FullTo = 4000.f;      // (cm: whole people up to here, the light mesh from here on; owner 12-02: 40 m)
	constexpr float MakeAt = 6000.f;      // (their parts are made from here on, one a frame)
	constexpr float DropAt = 8500.f;      // (and let go from here on)
	const FName LightTag(TEXT("PersonLight"));

	struct FOne
	{
		TWeakObjectPtr<AActor> A; TWeakObjectPtr<USkeletalMeshComponent> Body, Light; TWeakObjectPtr<ULODSyncComponent> Sync;
		TArray<TWeakObjectPtr<UPrimitiveComponent>> Parts;
		float Full = 0.f;                 // (the distance set on all of it; 1: only the light one is drawn)
		bool bFade = false, bFar = false, bWholeSeen = false, bSharp = false, bClose = false;
	};
	TArray<FOne> Ones;

	FString LightPath(const FString& Name) { return FString::Printf(TEXT("/Game/People/Layers/%s/SKM_%s_Layer"), *Name, *Name); }
	FString LightObject(const FString& Name) { return FString::Printf(TEXT("%s.SKM_%s_Layer"), *LightPath(Name), *Name); }
	bool HasLight(const FString& Name)
	{
		static TMap<FString, bool> Known;
		if (const bool* K = Known.Find(Name)) return *K;
		static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("NoPeopleLayers"));   // (to compare)
		return Known.Add(Name, !bOff && FPackageName::DoesPackageExist(LightPath(Name)));
	}
	USkeletalMesh* LightOf(const FString& Name) { return HasLight(Name) ? FindObject<USkeletalMesh>(nullptr, *LightObject(Name)) : nullptr; }
	bool IsPartOf(const UActorComponent* C) { return C && (C->IsA<USkeletalMeshComponent>() || C->IsA<UGroomComponent>()) && !C->GetName().StartsWith(TEXT("Body")) && !C->ComponentHasTag(LightTag); }
	void Reach(UPrimitiveComponent* P, float Min, float Max)
	{
		if (!P) return;
		P->MinDrawDistance = Min;
		P->SetCachedMaxDrawDistance(Max);
		if (P->IsRegistered() && P->GetScene()) P->GetScene()->UpdatePrimitiveDrawDistance(P, Min, Max, P->GetVirtualTextureMainPassMaxDrawDistance());
	}
	bool Missing(const UPrimitiveComponent* P)
	{
		if (!P || P->IsRegistered()) return false;
		if (const UGroomComponent* G = Cast<UGroomComponent>(P)) return G->GroomAsset != nullptr;
		const USkeletalMeshComponent* S = Cast<USkeletalMeshComponent>(P);
		return S && S->GetSkeletalMeshAsset();
	}
	// (owner 12-02: security wear a copy of the police uniform without the cap; the copy's cap material is masked out,
	//  but the cap was still drawn, so its sections are switched off here. Only the copy's: police keep theirs)
	void NoCap(USkeletalMeshComponent* S)
	{
		USkeletalMesh* M = S ? S->GetSkeletalMeshAsset() : nullptr;
		FSkeletalMeshRenderData* R = M ? M->GetResourceForRendering() : nullptr;
		if (!R) return;
		int32 N = 0;
		for (int32 k = 0; k < S->GetNumMaterials(); ++k)
		{
			const UMaterialInterface* Mi = S->GetMaterial(k);
			if (!Mi || !Mi->GetPathName().Contains(TEXT("outfit_67_Security")) || !Mi->GetName().StartsWith(TEXT("Headwear"))) continue;
			for (int32 Lod = 0; Lod < R->LODRenderData.Num(); ++Lod)
				for (int32 j = 0; j < R->LODRenderData[Lod].RenderSections.Num(); ++j)
					if (R->LODRenderData[Lod].RenderSections[j].MaterialIndex == k) { S->ShowMaterialSection(k, j, false, Lod); ++N; }
		}
		// (owner 12-02: airport fire crews in navy turnout gear with black boots; the builder's swap did not stay in the
		//  saved outfits, so the navy copies are put on here, near and far alike)
		static const TCHAR* const Fire[][2] = {{TEXT("M_Jacket_Fire"), TEXT("M_Jacket_Fire_Navy")}, {TEXT("M_Pants_Fire"), TEXT("M_Pants_Fire_Navy")}, {TEXT("M_Boots_Fire"), TEXT("M_Boots_Fire_Black")}};
		int32 NFire = 0;
		for (int32 k = 0; k < S->GetNumMaterials(); ++k)
			if (const UMaterialInterface* Mi = S->GetMaterial(k))
				for (const auto& F : Fire)
					if (Mi->GetFName() == F[0] && Mi->GetPathName().Contains(TEXT("FireFighter_Cloth")))
					{
						const FString To = FString::Printf(TEXT("/Game/Outfits/FireFighter_Cloth/FireFighter_Cloth/Materials/%s.%s"), F[1], F[1]);
						if (UMaterialInterface* Nm = LoadObject<UMaterialInterface>(nullptr, *To)) { S->SetMaterial(k, Nm); ++NFire; }
						else ADP_WARN(TEXT("People: fire colour %s missing"), *To);
					}
		if (NFire) ADP_LOG(TEXT("People: %s %s - fire gear navy (%d)"), *GetNameSafe(S->GetOwner()), *S->GetName(), NFire);
		if (N) ADP_LOG(TEXT("People: %s %s - the security cap off (%d sections%s)"), *GetNameSafe(S->GetOwner()), *S->GetName(), N, M->IsNaniteEnabled() ? TEXT(", Nanite") : TEXT(""));
	}
	void MakePart(FOne& O, UPrimitiveComponent* P)
	{
		// (its parents first: the hair sits on the face)
		if (UPrimitiveComponent* Up = Cast<UPrimitiveComponent>(P->GetAttachParent()); Up && !Up->IsRegistered()) { MakePart(O, Up); return; }
		ADP_PERF_SCOPE("people: one part of a person made", 4.f);
		if (O.Light.IsValid()) { P->bUseAttachParentBound = true; P->SetCachedMaxDrawDistance(O.Full); }
		if (USkeletalMeshComponent* S = Cast<USkeletalMeshComponent>(P)) S->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		P->RegisterComponent();
		NoCap(Cast<USkeletalMeshComponent>(P));
		// (owner 11-30: the light one's clothes were another colour than the real ones - the light mesh keeps the materials
		//  as baked, the clothes may wear their own made at run time. The light mesh's section takes the material the real
		//  part wears whenever it comes from the same one, so far and near wear the same)
		USkeletalMeshComponent* L = O.Light.Get(); USkeletalMeshComponent* S = Cast<USkeletalMeshComponent>(P);
		if (L && S && !S->GetName().StartsWith(TEXT("Face")))
			for (int32 k = 0; k < S->GetNumMaterials(); ++k)
				if (UMaterialInterface* Cur = S->GetMaterial(k))
					for (int32 j = 0; j < L->GetNumMaterials(); ++j)
					{
						const UMaterialInterface* Lm = L->GetMaterial(j); if (!Lm || Lm == Cur) continue;
						for (const UMaterialInterface* Up = Cur; Up; Up = Cast<UMaterialInstance>(Up) ? Cast<UMaterialInstance>(Up)->Parent.Get() : nullptr)
							if (Up != Cur && Up == Lm) { L->SetMaterial(j, Cur); break; }
							else if (Up == Cur && Up->GetFName() == Lm->GetFName()) { L->SetMaterial(j, Cur); break; }
					}
	}
	void SetFull(FOne& O, float Full)
	{
		if (FMath::IsNearlyEqual(O.Full, Full, 1.f)) return;
		O.Full = Full;
		Reach(O.Light.Get(), Full > 1.f ? Full : 0.f, 0.f);
		Reach(O.Body.Get(), 0.f, Full);
		for (const TWeakObjectPtr<UPrimitiveComponent>& P : O.Parts) Reach(P.Get(), 0.f, Full);
	}
}

TArray<FSoftObjectPath> ADPLayers::Paths(const FString& Name)
{
	TArray<FSoftObjectPath> Out;
	Out.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/People/Built/%s/BP_%s.BP_%s_C"), *Name, *Name, *Name)));
	if (HasLight(Name)) Out.Add(FSoftObjectPath(LightObject(Name)));
	return Out;
}

ADPLayers::FBodyOnly::FBodyOnly(UClass* C, const FString& Name)
{
	if (!LightOf(Name)) return;
	for (UBlueprintGeneratedClass* B = Cast<UBlueprintGeneratedClass>(C); B; B = Cast<UBlueprintGeneratedClass>(B->GetSuperClass()))
		if (B->SimpleConstructionScript)
			for (USCS_Node* N : B->SimpleConstructionScript->GetAllNodes())
				if (N && IsPartOf(N->ComponentTemplate) && N->ComponentTemplate->bAutoRegister) { N->ComponentTemplate->bAutoRegister = false; Off.Add(N->ComponentTemplate.Get()); }
}

ADPLayers::FBodyOnly::~FBodyOnly() { for (const TWeakObjectPtr<UActorComponent>& T : Off) if (T.IsValid()) T->bAutoRegister = true; }

bool ADPLayers::IsLight(const UActorComponent* C) { return C && C->ComponentHasTag(LightTag); }

void ADPLayers::Add(AActor* A, USkeletalMeshComponent* Body, const FString& Name)
{
	if (!A || !Body || Ones.ContainsByPredicate([A](const FOne& O) { return O.A == A; })) return;
	FOne O; O.A = A; O.Body = Body; O.Sync = A->FindComponentByClass<ULODSyncComponent>();
	TInlineComponentArray<UPrimitiveComponent*> All(A);
	for (int32 Round = 0; Round < 3; ++Round)   // (the face, the clothes, the hair)
		for (UPrimitiveComponent* P : All)
			if (IsPartOf(P) && (P->IsA<UGroomComponent>() ? 2 : P->GetName().StartsWith(TEXT("Face")) ? 0 : 1) == Round) O.Parts.Add(P);
	for (const TWeakObjectPtr<UPrimitiveComponent>& P : O.Parts) if (P.IsValid() && P->IsRegistered()) NoCap(Cast<USkeletalMeshComponent>(P.Get()));
	USkeletalMesh* M = LightOf(Name);
	if (!M && HasLight(Name))
	{
		ADP_LOG(TEXT("People: %s came before their light mesh was in memory"), *Name);
		M = LoadObject<USkeletalMesh>(nullptr, *LightObject(Name));
	}
	if (M)
	{
		USkeletalMeshComponent* S = NewObject<USkeletalMeshComponent>(A, TEXT("PersonLight"));
		S->ComponentTags.Add(LightTag);
		S->SetupAttachment(Body);
		S->SetSkeletalMeshAsset(M);
		S->SetLeaderPoseComponent(Body);
		S->bUseAttachParentBound = true;
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCanEverAffectNavigation(false); S->SetGenerateOverlapEvents(false);
		S->bEnableUpdateRateOptimizations = true; S->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		S->SetReceivesDecals(false);
		S->RegisterComponent();
		NoCap(S);
		O.Light = S;
		for (const TWeakObjectPtr<UPrimitiveComponent>& P : O.Parts) if (P.IsValid() && P->IsRegistered()) { P->bUseAttachParentBound = true; P->UpdateBounds(); }
		// (nothing but the light mesh until the parts are all there: Tick)
		SetFull(O, 1.f);
	}
	Ones.Add(MoveTemp(O));
}

void ADPLayers::Whole(AActor* A)
{
	for (FOne& O : Ones) if (O.A == A)
		for (const TWeakObjectPtr<UPrimitiveComponent>& P : O.Parts) for (int32 k = 0; k < 4 && Missing(P.Get()); ++k) MakePart(O, P.Get());
}

void ADPLayers::Tick(UWorld* W, float Dt)
{
	ADP_PERF_SCOPE("people: their layers (each frame)", 1.f);
	const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	// (a camera cut - or a jump of over 10 m in one frame: everyone near the new view is made whole in this very frame,
	//  however long it takes - a hitch hidden by the cut beats seeing them change look in the first moment of the shot)
	static FVector LastCam = FVector::ZeroVector;
	const bool bCut = PC->PlayerCameraManager->bGameCameraCutThisFrame || FVector::DistSquared(Cam, LastCam) > FMath::Square(1000.f);
	LastCam = Cam;
	const double Budget = bCut ? 0.060 : 0.006;
	// (zoomed in they are as near as they look; and the settings' view distance would stretch every distance)
	static const IConsoleVariable* Vd = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ViewDistanceScale"));
	const float Fov = FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 5.f, 120.f);
	const float Zoom = FMath::RoundToFloat(4.f * FMath::Clamp(FMath::Tan(FMath::DegreesToRadians(35.f)) / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f)), 1.f, 12.f)) * 0.25f;
	const float Full = FullTo * Zoom / FMath::Max(Vd ? Vd->GetFloat() : 1.f, 0.1f);
	// (owner 11-30, to-do 393 try 3: the hair "jumping" was the person swapping between the light mesh - its own baked
	//  hair and clothes - and the whole person, back and forth while their parts were made one a frame for the whole
	//  crowd. Now everyone near who is missing parts is made whole within a few frames, nearest first, in a time budget)
	TArray<TPair<float, FOne*>> Make;
	FOne* DropO = nullptr; float DropD = 0.f;
	const double Now = W->GetTimeSeconds();
	Ones.RemoveAllSwap([](const FOne& O) { return !O.A.IsValid() || !O.Body.IsValid(); });
	for (FOne& O : Ones)
	{
		AActor* A = O.A.Get();
		USkeletalMeshComponent* Body = O.Body.Get(); USkeletalMeshComponent* Light = O.Light.Get();
		if (O.bFade || A->IsHidden()) continue;
		// (boarding: the light rising over them takes over all their parts)
		if (Body->GetOverlayMaterial() || (Light && Light->GetOverlayMaterial())) { O.bFade = true; continue; }
		const float D = float(FVector::Dist(Cam, A->GetActorLocation())) / Zoom;
		UPrimitiveComponent* Gap = nullptr; bool bAny = false;
		for (const TWeakObjectPtr<UPrimitiveComponent>& P : O.Parts)
			if (P.IsValid()) { if (P->IsRegistered()) bAny = true; else if (!Gap && Missing(P.Get())) Gap = P.Get(); }
		if (Gap && (D < MakeAt || !Light)) Make.Emplace(D, &O);
		// (owner 11-30, to-do 393 try 4: frame by frame the hair slid back off the forehead and caught up every second or
		//  third frame - the update-rate saving let a near person's bones skip frames, and the hair bound to the face went
		//  with the skipped ones. Near the camera every one of their meshes is posed every frame; far away the saving again)
		// (owner 12-04: the jumping came back - PaxGate/PaxDeboard/PaxCrew/PaxFlow/StaffPeople switch the saving on again
		//  when they take a person over, and a person already near kept it: so near people are held to it every frame)
		if (const bool bSharp = D < Full * 1.25f; bSharp != O.bSharp || bSharp)
		{
			const bool bChanged = bSharp != O.bSharp;
			O.bSharp = bSharp;
			TInlineComponentArray<USkeletalMeshComponent*> Sks(A);
			for (USkeletalMeshComponent* S : Sks)
				if (S != Light && S->bEnableUpdateRateOptimizations == bSharp)
				{
					static int32 Told = 0;
					if (!bChanged && Told++ < 40) ADP_WARN(TEXT("PeopleLayers: %s %s had the update-rate saving switched on again while near - off again (hair stays on the head)"), *A->GetName(), *S->GetName());
					S->bEnableUpdateRateOptimizations = !bSharp;
				}
		}
		// close up (owner 12-02: no jagged chin or jaw line): within a few metres face, body and clothes keep their finest
		// model whatever the screen size says, so the outline stays round; let go again beyond it (crowds stay cheap)
		if (const bool bClose = D < 600.f; bClose != O.bClose)
		{
			O.bClose = bClose;
			TInlineComponentArray<USkeletalMeshComponent*> Sks(A);
			for (USkeletalMeshComponent* S : Sks) if (S != Light && (S != Body || !O.bFar)) S->SetForcedLOD(bClose ? 1 : 0);
		}
		if (!Light) continue;
		// (let go only when far and not seen for a while: a camera cut back to them must not show the light one close up)
		const double Seen = FMath::Max(Light->GetLastRenderTimeOnScreen(), Body->GetLastRenderTimeOnScreen());
		if (bAny && D > DropAt && D > DropD && Now - Seen > 10.0) { DropO = &O; DropD = D; }
		SetFull(O, Gap ? 1.f : Full);
		// (a swap the camera can see - light to whole or back, near and on screen - is logged: it is what looks like jumping)
		if (const bool bW = !Gap && D < Full; bW != O.bWholeSeen)
		{
			O.bWholeSeen = bW;
			if (D < Full * 1.2f && Now - FMath::Max(Light->GetLastRenderTimeOnScreen(), Body->GetLastRenderTimeOnScreen()) < 0.5)
				ADP_LOG(TEXT("People: %s seen swapping %s at %.1f m"), *A->GetName(), bW ? TEXT("light -> whole") : TEXT("whole -> light"), D / 100.f);
		}
		// far away: the body does not keep the close-up's bones going, and its pose is wanted as long as the light one is seen
		const bool bFar = Gap || D > FullTo * 1.1f;
		if (bFar != O.bFar)
		{
			O.bFar = bFar;
			if (O.Sync.IsValid()) O.Sync->SetComponentTickEnabled(!bFar);
			if (bFar) Body->SetForcedLOD(FMath::Min(3, Body->GetNumLODs()));
			else if (!O.Sync.IsValid()) Body->SetForcedLOD(0);
		}
		if (const float T = Light->GetLastRenderTimeOnScreen(); T > Body->GetLastRenderTimeOnScreen()) Body->SetLastRenderTime(T);
	}
	if (Make.Num())
	{
		Make.Sort([](const TPair<float, FOne*>& X, const TPair<float, FOne*>& Y) { return X.Key < Y.Key; });
		const double T0 = FPlatformTime::Seconds(); int32 Made = 0;
		for (const TPair<float, FOne*>& M : Make)
		{
			// (near ones: up to ~6 ms of making a frame; beyond the whole-person distance one part a frame as before)
			if (Made && (M.Key > Full || FPlatformTime::Seconds() - T0 > Budget)) break;
			for (const TWeakObjectPtr<UPrimitiveComponent>& P : M.Value->Parts)
			{
				if (!Missing(P.Get())) continue;
				MakePart(*M.Value, P.Get()); ++Made;
				if (M.Key > Full || FPlatformTime::Seconds() - T0 > Budget) break;
			}
			// (all there now: whole from this frame on, not one frame later)
			bool bGap = false; for (const TWeakObjectPtr<UPrimitiveComponent>& P : M.Value->Parts) if (P.IsValid() && Missing(P.Get())) { bGap = true; break; }
			if (!bGap && M.Value->Light.IsValid()) SetFull(*M.Value, Full);
		}
	}
	else if (DropO)
		for (int32 i = DropO->Parts.Num() - 1; i >= 0; --i)
			if (UPrimitiveComponent* P = DropO->Parts[i].Get(); P && P->IsRegistered()) { P->UnregisterComponent(); break; }
}

FString ADPLayers::Counts()
{
	int32 Both = 0, Lit = 0, None = 0, Parts = 0;
	for (const FOne& O : Ones)
	{
		if (!O.Light.IsValid()) ++None; else if (O.Full > 1.f) ++Both; else ++Lit;
		for (const TWeakObjectPtr<UPrimitiveComponent>& P : O.Parts) if (P.IsValid() && P->IsRegistered()) ++Parts;
	}
	return FString::Printf(TEXT("%d people whole when near, %d light only, %d without a light mesh, %d parts there"), Both, Lit, None, Parts);
}
