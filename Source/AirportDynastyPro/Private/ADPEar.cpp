// How every world sound is heard from where you are (owner, 2026-11-30) - see ADPEar.h.
#include "ADPEar.h"
#include "ADPLog.h"
#include "ADPKeep.h"
#include "PerfLog.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectHash.h"

USoundAttenuation* UADPEar::WorldAtt()
{
	static USoundAttenuation* A = nullptr;
	if (!A)
	{
		A = ADPKeep(NewObject<USoundAttenuation>(GetTransientPackage()));
		FSoundAttenuationSettings& S = A->Attenuation;
		S.bAttenuate = true; S.bSpatialize = true; S.AttenuationShape = EAttenuationShape::Sphere;
		S.AttenuationShapeExtents = FVector(150.f); S.FalloffDistance = 4500.f;
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; S.dBAttenuationAtMax = -60.f;
		S.bEnableOcclusion = false;   // (the ear counts the walls)
	}
	return A;
}

namespace
{
	// under a roof or a ceiling (a trace straight up meets something that doesn't move within 40 m)
	bool Roofed(UWorld* W, const FVector& P, const FCollisionQueryParams& Q)
	{
		FHitResult H;
		return W->LineTraceSingleByChannel(H, P + FVector(0, 0, 20.f), P + FVector(0, 0, 4000.f), ECC_Visibility, Q);
	}
}

void UADPEar::Tick(float Dt)
{
	ADP_PERF_SCOPE("Ear", 0.5f);
	UWorld* W = GetWorld();
	const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager) return;
	const APawn* Me = PC->GetPawn();
	const FVector Ear = PC->PlayerCameraManager->GetCameraLocation();
	Clock += Dt;

	// every playing sound placed in the world is picked up within a quarter second of starting
	if ((FindIn -= Dt) <= 0.f)
	{
		FindIn = 0.25f;
		TSet<const UAudioComponent*> Known; Known.Reserve(Heard.Num());
		for (const FHeard& H : Heard) if (H.A.IsValid()) Known.Add(H.A.Get());
		// (only the audio components themselves, through the engine's class lookup - not every object in the game)
		ForEachObjectOfClass(UAudioComponent::StaticClass(), [&](UObject* O)
		{
			UAudioComponent* A = static_cast<UAudioComponent*>(O);
			if (!IsValid(A) || A->GetWorld() != W || A->bIsUISound || !A->IsPlaying() || Known.Contains(A) || A->ComponentHasTag(TEXT("NoEar"))) return;
			const AActor* Own = A->GetOwner();
			if (Own && (Own == Me || Own == PC)) return;   // (your own breath, steps, phone)
			const FSoundAttenuationSettings* St = A->GetAttenuationSettingsToApply();
			if (!St || !St->bSpatialize) return;   // (meant to be heard as from nowhere: music, radio, the menus)
			if (St->bEnableOcclusion) { FSoundAttenuationSettings Mine = *St; Mine.bEnableOcclusion = false; A->AdjustAttenuation(Mine); }
			A->SetLowPassFilterEnabled(true);
			FHeard& H = Heard.AddDefaulted_GetRef(); H.A = A; H.Next = 0.f;
			Hear(H, Ear, Me);
			A->AdjustVolume(0.f, FMath::Max(0.001f, H.Gain));   // (no blip at full volume behind a wall)
			A->SetLowPassFilterFrequency(H.LpNow = H.Lp);
		}, true, RF_ClassDefaultObject | RF_ArchetypeObject, EInternalObjectFlags::Garbage);
	}

	int32 Walled = 0, Silent = 0;
	for (int32 i = Heard.Num() - 1; i >= 0; --i)
	{
		FHeard& H = Heard[i];
		UAudioComponent* A = H.A.Get();
		if (!A || !A->IsPlaying()) { Heard.RemoveAtSwap(i); continue; }
		const float Was = H.Gain;
		if (Clock >= H.Next) { H.Next = Clock + 0.5f + FMath::FRand() * 0.05f; Hear(H, Ear, Me); }
		// a fade somebody else started (in or out) is left to finish; the level glides in half a second
		if (H.Gain != Was && A->GetPlayState() == EAudioComponentPlayState::Playing) A->AdjustVolume(0.5f, FMath::Max(0.001f, H.Gain));
		// the muffling glides too (in octaves, so it sounds even)
		const float L0 = FMath::Log2(H.LpNow), L1 = FMath::Log2(H.Lp), L = FMath::FInterpTo(L0, L1, Dt, 4.f);
		if (FMath::Abs(L - L0) > 0.02f) { H.LpNow = FMath::Pow(2.f, L); A->SetLowPassFilterFrequency(H.LpNow); }
		if (H.Gain < 0.01f) ++Silent; else if (H.Lp < 4000.f) ++Walled;
	}
	static float LogIn = 0.f;
	if ((LogIn -= Dt) <= 0.f)
	{
		LogIn = 60.f; ADP_LOG(TEXT("Ear: %d sounds in the world, %d muffled by walls or floors, %d not heard at all from here"), Heard.Num(), Walled, Silent);
		for (const FHeard& H : Heard) if (const UAudioComponent* A = H.A.Get())
			ADP_LOG(TEXT("Ear:   %s (%s) %.0f m, %d walls%s - level %.2f, muffled to %.0f Hz"), A->Sound ? *A->Sound->GetName() : TEXT("?"), A->GetOwner() ? *A->GetOwner()->GetName() : TEXT("-"),
				FVector::Dist(Ear, A->GetComponentLocation()) / 100.f, H.Walls, H.bFloor ? TEXT(", other floor") : TEXT(""), H.Gain, H.Lp);
	}
}

void UADPEar::Hear(FHeard& H, const FVector& Ear, const APawn* Me)
{
	UAudioComponent* A = H.A.Get(); UWorld* W = GetWorld();
	if (!A || !W) return;
	const FVector Src = A->GetComponentLocation();
	const float D = FVector::Dist(Ear, Src);
	// the air alone takes the top off with distance (clear close by, duller far away)
	float Gain = 1.f, Lp = FMath::Lerp(20000.f, 6000.f, FMath::Clamp((D - 300.f) / 4000.f, 0.f, 1.f));
	if (D > 8000.f) { H.Gain = Gain; H.Lp = Lp; return; }   // (the fade has made it silent anyway)

	FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPEar), false);
	if (Me) Q.AddIgnoredActor(Me);
	if (AActor* Own = A->GetOwner()) Q.AddIgnoredActor(Own);   // (the machine's own body is not a wall)
	if (const USceneComponent* P = A->GetAttachParent()) if (AActor* PO = P->GetOwner()) Q.AddIgnoredActor(PO);

	// the walls between you and it: each one passed through counts once; people and vehicles in the way don't
	int32 Walls = 0;
	const FVector Dir = (Src - Ear).GetSafeNormal();
	FVector From = Ear;
	for (int32 Try = 0; Try < 10 && Walls < 4; ++Try)
	{
		FHitResult Hit;
		if (!W->LineTraceSingleByChannel(Hit, From, Src, ECC_Visibility, Q)) break;
		const UPrimitiveComponent* C = Hit.GetComponent();
		if (C && C->Mobility == EComponentMobility::Movable) { if (AActor* HA = Hit.GetActor()) Q.AddIgnoredActor(HA); else Q.AddIgnoredComponent(C); continue; }
		if (!Hit.bStartPenetrating) ++Walls;
		From = (Hit.bStartPenetrating ? From : FVector(Hit.ImpactPoint)) + Dir * 25.f;   // (on through the wall)
		if (FVector::DotProduct(Src - From, Dir) <= 0.f) break;
	}

	// another floor indoors: never heard unless there is an opening between you (the straight line is free), and then muffled
	const bool bOtherFloor = FMath::Abs(Ear.Z - Src.Z) > 300.f && Roofed(W, Src, Q);
	// coming closer, the muffling eases (right by it you hear more of it, even through the wall)
	const float Near = FMath::Clamp(1.f - D / 1000.f, 0.f, 1.f);
	if (bOtherFloor && Walls > 0) { Gain = 0.f; Lp = 300.f; }
	else if (bOtherFloor) { Gain = 0.4f + 0.3f * Near; Lp = FMath::Min(Lp, 2000.f * (1.f + 2.f * Near)); }
	else if (Walls > 0)
	{
		static const float WallGain[5] = {1.f, 0.3f, 0.08f, 0.02f, 0.f}, WallLp[5] = {20000.f, 1500.f, 650.f, 350.f, 200.f};
		Gain = FMath::Min(1.f, WallGain[Walls] * (1.f + Near));
		Lp = FMath::Min(Lp, WallLp[Walls] * (1.f + Near));
	}
	H.Gain = Gain; H.Lp = Lp; H.Walls = Walls; H.bFloor = bOtherFloor;
}
