// The camera director of the chain test's window (owner, 2026-11-23: the test's camera shows what is being tested, not the
// player from behind): it cuts between steady views of what happens now - a passenger at the step shown least lately (car park,
// desk, security, escalator, gate, jetway, off the aircraft, belt, walking out), an aircraft moving, a jetway driving out - each
// at least 8 s, slow smooth moves, never through a wall, the interface away but a one-line caption. The view is the player's
// camera's, so streaming and detail come with it. It only looks: nothing of the test changes. Off: -NoChainCam.
// -ChainShots: the pictures of passengers in the jetway (Chain_Jetway_Inside / _Outside), taken at the game's own speed;
// and in the A320's cabin once 12 sit (Chain_Cabin_FromBack / _FromFront, from the aisle at eye height - owner, 11-30).
#include "ChainTest.h"
#include "ADPSpringCam.h"
#include "ADPLog.h"
#include "JetwayRigs.h"
#include "PaxFlow.h"
#include "A320Cabin.h"
#include "BabylonModel.h"
#include "SimTraffic.h"
#include "Tugs.h"
#include "GSE.h"
#include "DepartureBelts.h"
#include "BaggageBelts.h"
#include "TerminalDoors.h"
#include "PaxAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/UObjectIterator.h"
#include "Sim/ADPBoards.h"
#include "Sim/ADPSim.h"
#include "UI/ADPHUD.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "HighResScreenshot.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

// (owner 11-30: the test window is the screen's own size - 3840x1080, all of it seen - and the pictures are rendered apart at
//  3840x2160, whatever the window is)
static struct { TSet<FString> Done; double At = 0.0, LastAc = 0.0, RestoreAt = 0.0, SpeedWas = 1.0; float DilWas = 1.f; bool bSlow = false; FString Id; int32 N = 0, Ac = 0; } GPics;
// (owner 11-30 "for each screenshot ... time-lapse off, screenshot, time-lapse on again, so the image is absolutely sharp":
//  the game's speed and the world's time dilation go to 1x a moment before each picture, and back the moment after)
static void PicSlow(UWorld* W, bool bOn)
{
	if (bOn == GPics.bSlow) return;
	UADPSim* S = UADPSim::Get(W);
	if (bOn) { GPics.SpeedWas = S ? S->Speed() : 1.0; GPics.DilWas = UGameplayStatics::GetGlobalTimeDilation(W); if (S) S->SetSpeed(1.0); UGameplayStatics::SetGlobalTimeDilation(W, 1.f); }
	else { if (S) S->SetSpeed(GPics.SpeedWas); UGameplayStatics::SetGlobalTimeDilation(W, GPics.DilWas); }
	GPics.bSlow = bOn; ADP_LOG(TEXT("CHAIN TEST: time-lapse %s for a picture"), bOn ? TEXT("off") : TEXT("on again"));
}
static void Shot4K(const FString& Name)
{
	// (owner 11-30 "I could see centre lines on the runway, but the screenshots don't capture them": the 4K picture is a new view
	//  at another size, and with the default 4 frames the temporal upscaler had no history yet - thin paint lines dropped out;
	//  32 frames let it settle to what the screen shows. No motion blur in the pictures either: they are sharp.)
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HighResScreenshotDelay"))) V->Set(32, ECVF_SetByCode);
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality"))) V->Set(0, ECVF_SetByCode);
	FHighResScreenshotConfig& C = GetHighResScreenshotConfig();
	C.SetResolution(3840, 2160); C.SetFilename(Name); C.bMaskEnabled = false; C.bCaptureHDR = false;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) GEngine->GameViewport->Viewport->TakeHighResScreenShot();
	else FScreenshotRequest::RequestScreenshot(Name, false, false);
}

namespace
{
	struct FDirector
	{
		TWeakObjectPtr<ACameraActor> Cam; TSharedPtr<STextBlock> Text;
		FString Id, Line; int32 Kind = -1; double Since = 0.0, LostAt = 0.0; FVector Eye = FVector::ZeroVector, Look = FVector::ZeroVector, Drift = FVector::ZeroVector; FRotator Rot = FRotator::ZeroRotator;
		TMap<int32, double> Shown;      // when each kind was last shown
		bool bCut = true; float Fov = 60.f;
		float AcYaw = 0.f, AcSide = 40.f;   // (an aircraft: the eye's bearing from it, eased round with its heading, and its side of the nose)
		ADPSpringCam::FState Arm; FVector ArmOff = FVector::ZeroVector;   // (a moving subject: the spring-arm camera, its offset as chosen)
		double SwingAt = -1e9, LensT = 0.0, LensIn = 0.0;   // (the last swing or cut round something in the way; someone in the lens: checked 4x a second, for how long)
		int32 Shot = 0; double ShotAt = 0.0; FString ShotName; float SpeedWas = 1.f, DilWas = 1.f;
		FVector ShotEye = FVector::ZeroVector, ShotLook = FVector::ZeroVector; int32 Shots = 0;
	};
	FDirector GDir;

	/** Nothing solid between two points (people, bags and glass doors don't count). */
	bool CcClear(UWorld* W, const FVector& A, const FVector& B, const AActor* Who)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ChainCam), false, Who);
		if (AActor* Db = ADepartureBelts::Get(W)) Q.AddIgnoredActor(Db);
		if (AActor* Ab = ABaggageBelts::Get(W)) Q.AddIgnoredActor(Ab);
		FHitResult H;
		return !W->SweepSingleByObjectType(H, A, B, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(14.f), Q);
	}

	/** A place to look from: round the subject, its front first, 3.5 - 6.5 m off at eye height, in plain sight of it. */
	bool CcPlace(UWorld* W, const FVector& Feet, const FVector& Face, const AActor* Who, FVector& Eye)
	{
		const FVector Head = Feet + FVector(0, 0, 140.f);
		const float Angs[] = {35.f, -35.f, 70.f, -70.f, 105.f, -105.f, 10.f, 140.f, -140.f, 180.f}, Ds[] = {560.f, 420.f, 300.f};
		for (const float D : Ds)
			for (const float An : Angs)
			{
				const FVector P = Feet + Face.GetSafeNormal2D().RotateAngleAxis(An, FVector::UpVector) * D + FVector(0, 0, 185.f);
				if (CcClear(W, Head, P, Who)) { Eye = P; return true; }
			}
		return false;
	}

	/** The line from the subject out to the lens is open of walls, glass, the fuselage and jetways: every static and dynamic
	 *  object, not only what blocks the camera channel - glass and the aircraft let ECC_Camera through, and on 11-30 three crew
	 *  pictures were taken from inside them. The subject, what it rides on or carries, and the player's own body don't count. */
	bool CcOpen(UWorld* W, const FVector& From, const FVector& To, const AActor* Who, const AActor* Me, float* HitDist = nullptr)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ChainCamOpen), false, Who);
		if (Me) Q.AddIgnoredActor(Me);
		if (Who) { TArray<AActor*> On; Who->GetAttachedActors(On, true, true); Q.AddIgnoredActors(On); if (AActor* Par = Who->GetAttachParentActor()) Q.AddIgnoredActor(Par); }
		FCollisionObjectQueryParams Ob; Ob.AddObjectTypesToQuery(ECC_WorldStatic); Ob.AddObjectTypesToQuery(ECC_WorldDynamic);
		for (int32 k = 0; k < 4; ++k)
		{
			FHitResult H;
			if (!W->SweepSingleByObjectType(H, From, To, FQuat::Identity, Ob, FCollisionShape::MakeSphere(20.f), Q)) return true;
			// (the sweep starting inside something at the subject's own middle - a cart beside them, a step they stand on: not
			//  in the way of the lens; that one is left out and the line looked at again)
			if (H.bStartPenetrating && H.GetComponent()) { Q.AddIgnoredComponent(H.GetComponent()); continue; }
			if (HitDist) *HitDist = H.Distance;
			return false;
		}
		return true;
	}

	/** Someone other than the one filmed stands between the lens and the subject, or the lens is inside them (owner 11-29: a
	 *  close-up cuts away when someone steps into it; people let the camera's collision through). Each person near the line is
	 *  an upright body from feet to head (their mesh's bounds) with a hand's width spare. */
	bool CcPersonInLens(UWorld* W, const FVector& Eye, const FVector& Subject, const AActor* Who, const AActor* Me, FString* Name = nullptr)
	{
		const FVector Half = (Eye + Subject) * 0.5; const double Reach = FVector::Dist(Eye, Subject) * 0.5 + 600.0;
		for (TObjectIterator<UPaxAnimInstance> It; It; ++It)
		{
			const USkeletalMeshComponent* C = It->GetSkelMeshComponent(); if (!C || C->GetWorld() != W || !C->IsVisible()) continue;
			const AActor* A = C->GetOwner(); if (!A || A == Who || A == Me || A->IsHidden()) continue;
			if (A->GetAttachParentActor() == Who || (Who && Who->GetAttachParentActor() == A)) continue;
			const FBox B = C->Bounds.GetBox(); const FVector Cn = B.GetCenter();
			if (FVector::Dist2D(Cn, Half) > Reach) continue;
			const double R = FMath::Clamp(FMath::Min(B.GetExtent().X, B.GetExtent().Y), 18.0, 34.0) + 9.0 + 8.0;
			FVector P1, P2; FMath::SegmentDistToSegmentSafe(Subject, Eye, FVector(Cn.X, Cn.Y, B.Min.Z + R), FVector(Cn.X, Cn.Y, B.Max.Z), P1, P2);
			// (the first 40 cm from the subject's middle are its own: someone close beside them is in the picture, not in the way)
			if (FVector::Dist(P1, P2) < R && FVector::Dist(P1, Subject) > 40.0) { if (Name) *Name = A->GetName(); return true; }
		}
		return false;
	}

	/** The arm swung round the subject to the nearest bearing whose line is open of solid things and of people, at its length,
	 *  else shortened to 75 % then 55 % of it. Out: the new offset. */
	bool CcSwing(UWorld* W, const FVector& Mid, const FVector& Off, const AActor* Who, const AActor* Me, FVector& OutOff)
	{
		for (const float Sc : { 1.f, 0.75f, 0.55f })
			for (const float Yw : { 40.f, -40.f, 80.f, -80.f, 120.f, -120.f, 160.f, -160.f, 180.f })
			{
				const FVector O = Off.RotateAngleAxis(Yw, FVector::UpVector) * Sc, E = Mid + O;
				if (CcOpen(W, Mid, E, Who, Me) && !CcPersonInLens(W, E, Mid, Who, Me)) { OutOff = O; return true; }
			}
		return false;
	}

	/** Two views of a jetway with people in it. Inside: on the tunnel's middle line as the passengers' flow measured it, ahead of those
	 *  walking, looking along it at their faces. Outside: from the apron, the aircraft's nose and door and the tunnel all in the frame. */
	bool CcJetway(UWorld* W, int32 Jet, bool bInside, int32 Variant, const TArray<APaxFlow::FScene>& All, FVector& Eye, FVector& Look)
	{
		AJetwayRigs* JR = AJetwayRigs::Get(W); const APaxFlow* P = APaxFlow::Find(W);
		FVector Ro, Dr, Mid, Front; if (!JR || !P || !JR->Frame(Jet, Ro, Dr) || !JR->CabView(Jet, Mid, Front)) return false;
		Ro.Z = P->Floor2Z();
		TArray<FVector> Line; P->JetwayLine(Jet, Line);   // (its floor's middle, every 40 cm from the aircraft's door to the gate's)
		if (bInside)
		{
			if (Line.Num() < 12) return false;
			// who walks in it: where along the line, and which way
			int32 Lo = MAX_int32, Hi = -1, Out = 0, In = 0;
			for (const APaxFlow::FScene& S : All)
			{
				if (S.Jet != Jet) continue;
				int32 Bk = 0; float Bd = MAX_flt;
				for (int32 k = 0; k < Line.Num(); ++k) { const float D = FVector::DistSquared2D(Line[k], S.At); if (D < Bd) { Bd = D; Bk = k; } }
				if (Bd > FMath::Square(250.f)) continue;
				Lo = FMath::Min(Lo, Bk); Hi = FMath::Max(Hi, Bk); ++(S.Kind == 5 ? In : Out);
			}
			if (Hi < 0) return false;
			// ahead of the first of them, as far as the tunnel is straight (5 to 9 m): the whole line of people comes towards the camera
			const bool bOut = Out >= In; const int32 Lead = bOut ? Hi : Lo, Step = bOut ? 1 : -1, Last = Line.Num() - 2;
			int32 At = INDEX_NONE;
			for (int32 n = 22; n >= 4 && At == INDEX_NONE; --n)
			{
				const int32 k = Lead + Step * n; if (k < 2 || k > Last) continue;
				if (CcClear(W, Line[k] + FVector(0, 0, 165.f), Line[Lead] + FVector(0, 0, 150.f), nullptr)) At = k;
			}
			if (At == INDEX_NONE)
			{
				// (the first of them at its end already: from just past the middle of them, at those behind)
				const int32 k = FMath::Clamp(Lead, 2, Last), q = FMath::Clamp(Lead - Step * 14, 0, Line.Num() - 1);
				if (FMath::Abs(k - q) < 6 || !CcClear(W, Line[k] + FVector(0, 0, 165.f), Line[q] + FVector(0, 0, 150.f), nullptr)) return false;
				At = k;
			}
			const int32 To = FMath::Clamp(At - Step * 18, 0, Line.Num() - 1);   // (7 m on, along the middle line)
			Eye = Line[At] + FVector(0, 0, 168.f); Look = Line[To] + FVector(0, 0, 125.f);
			return true;
		}
		// the aircraft's nose end (it stands nose in: the end towards the terminal), its door, the tunnel's middle
		const AActor* Ac = JR->AircraftAtStand(Jet);
		FVector Nose = Mid + Front * 500.f; FBox Ab(ForceInit);
		if (Ac) { Ab = Ac->GetComponentsBoundingBox(false); if (Ab.IsValid) Nose = FVector(Ab.GetCenter().X, Ab.Max.Y - 350.f, Mid.Z - 60.f); }
		// (owner's golden rule 11-30: the WHOLE jetway in frame - rotunda, tunnel, cab - with the aircraft's nose and door)
			const FVector Tun = FMath::Lerp(Ro, Mid, 0.45f), Focus = (Nose + Mid + Tun + Ro) / 4.f;
		const float Apron = P->Floor2Z() - 600.f;
		TArray<TPair<float, FVector>> Best;
		for (const float D : {2500.f, 3100.f, 3700.f})
			for (int32 k = 0; k < 24; ++k)
			{
				FVector E = Focus + FRotator(0.f, k * 15.f, 0.f).Vector() * D; E.Z = Apron + 380.f;   // (3.8 m over the apron)
				if (E.Y > Ro.Y - 250.f) continue;                                                    // (out on the apron, never the terminal's side)
				if (Ab.IsValid && Ab.ExpandBy(FVector(250.f, 250.f, 0.f)).IsInsideXY(E)) continue;
				// (the three in one frame, and nothing before them: the last metres towards them are their own)
				float Wide = 0.f; const FVector Pt[4] = {Nose, Mid, Tun, Ro + FVector(0, 0, 150.f)}; bool bOk = true; const FVector Mv = (Focus - E).GetSafeNormal2D();
				for (const FVector& Q : Pt)
				{
					const FVector V = Q - E; Wide = FMath::Max(Wide, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(V.GetSafeNormal2D(), Mv)), -1.f, 1.f))));
					if (!CcClear(W, E, Q - V.GetSafeNormal() * FMath::Min(450.f, V.Size() * 0.3f), nullptr)) { bOk = false; break; }
				}
				if (!bOk || Wide > 24.f) continue;
				// (the tunnel seen from the side rather than end on)
				const float Side = FMath::Abs(FVector::CrossProduct((Mid - Ro).GetSafeNormal2D(), Mv).Z);
				Best.Emplace(Side * 30.f + Wide, E);
			}
		if (!Best.Num()) return false;
		Best.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B2) { return A.Key > B2.Key; });
		Eye = Best[FMath::Min(Variant, Best.Num() - 1)].Value; Look = Focus;
		return true;
	}
}

void ADPChainTest::Camera(UWorld* W, float Dt)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("NoChainCam"));
	static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("ChainShots"));
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; const APaxFlow* P = W ? APaxFlow::Find(W) : nullptr;
	if (bOff || !PC || !P || !StartStage()) return;
	const double Now = FPlatformTime::Seconds();
	if (!GDir.Cam.IsValid())
	{
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GDir.Cam = W->SpawnActor<ACameraActor>(PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector, FRotator::ZeroRotator, Sp);
		if (!GDir.Cam.IsValid()) return;
		GDir.Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		if (AADPHUD* H = Cast<AADPHUD>(PC->GetHUD())) H->TestHide();
		if (GEngine && GEngine->GameViewport)
			GEngine->GameViewport->AddViewportWidgetContent(
				SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(24.f, 0.f, 0.f, 18.f)
				[ SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f)).Padding(FMargin(12.f, 5.f)).Visibility(EVisibility::HitTestInvisible)
					[ SAssignNew(GDir.Text, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13)).ColorAndOpacity(FLinearColor::White) ] ], 90);
	}
	// what happens now
	// (owner 11-30: in the gate test the camera stays with ONE gate - gate 9 unless -ChainFocus=N - its line, its jetway and
	//  its aircraft's cabin, so he always knows where he is looking; nothing of any other gate, nor the traffic)
	static const int32 Focus = [] { int32 F = 0; if (!FParse::Value(FCommandLine::Get(), TEXT("ChainFocus="), F) && FParse::Param(FCommandLine::Get(), TEXT("ChainGate"))) F = 9; return F; }();
	TArray<APaxFlow::FScene> All; P->Scenes(All); if (Focus <= 0) ASimTraffic::Scenes(W, All);
	if (Focus > 0) All.RemoveAll([](const APaxFlow::FScene& S) { return S.Gate != Focus; });
	// (owner 11-30 "always show what's going on, always": with one gate watched, also its aircraft landing, taxiing in and
	//  pushing back, every vehicle on a job at its stand, and every ground crew member at work there - chocks, cones, the
	//  cleaners in the cabin - each a step of its own the director takes turns with)
	if (Focus > 0)
	{
		TArray<APaxFlow::FScene> Tr; ASimTraffic::Scenes(W, Tr, FString::Printf(TEXT("STAND-%d"), Focus));
		for (APaxFlow::FScene& S : Tr) { S.Gate = Focus; All.Add(S); }
		const AJetwayRigs* R = AJetwayRigs::Get(W); const int32 J = P->GateJetway(Focus);
		if (R && J != INDEX_NONE)
		{
			const FVector C = R->Console(J);
			TArray<TPair<TWeakObjectPtr<AActor>, FString>> Near;
			if (ATugs* T = ATugs::Get(W)) T->CrewNear(C, 7000.f, Near);
			const int32 NCrew = Near.Num();
			if (AGSE* G = AGSE::Find(W)) G->VehiclesNear(C, 9000.f, Near);
			for (int32 i = 0; i < Near.Num(); ++i)
			{
				AActor* A = Near[i].Key.Get(); if (!A) continue;
				APaxFlow::FScene S; S.Gate = Focus; S.Who = A; S.At = A->GetActorLocation(); S.Face = A->GetActorForwardVector();
				S.Kind = i < NCrew ? 12 : 13; S.Id = (i < NCrew ? TEXT("CREW ") : TEXT("GSE ")) + Near[i].Value;
				S.Line = i < NCrew ? FString::Printf(TEXT("Gate %d ground crew    %s"), Focus, *Near[i].Value) : FString::Printf(TEXT("Gate %d    %s"), Focus, *Near[i].Value);
				if (i >= NCrew) S.At.Z += 100.f;
				All.Add(S);
			}
		}
	}
	const double Held = Now - GDir.Since;
	const APaxFlow::FScene* Cur = All.FindByPredicate([](const APaxFlow::FScene& S) { return S.Id == GDir.Id; });
	// the pictures asked for: five or more people in a jetway - at the game's own speed, two views
	if (bShots && GDir.Shot == 0 && GDir.Shots < 3 && Now - GDir.ShotAt > 12.0)
	{
		TMap<int32, int32> InJet; for (const APaxFlow::FScene& S : All) if (S.Jet != INDEX_NONE) ++InJet.FindOrAdd(S.Jet);
		for (const auto& K : InJet) if (K.Value >= 5 && CcJetway(W, K.Key, true, GDir.Shots, All, GDir.ShotEye, GDir.ShotLook))
		{
			if (UADPSim* S = UADPSim::Get(W)) { GDir.SpeedWas = S->Speed(); S->SetSpeed(1.0); }
			GDir.DilWas = UGameplayStatics::GetGlobalTimeDilation(W); UGameplayStatics::SetGlobalTimeDilation(W, 1.f);
			// (at the window's own size: a change to 4K did not take while it ran - for 4K the run itself is started with -ResX / -ResY)
			GDir.Shot = 1 + K.Key * 10; GDir.ShotAt = Now; GDir.bCut = true; ADP_LOG(TEXT("CHAIN TEST: camera in jetway %d, %d passengers in it"), K.Key, K.Value); break;
		}
	}
	// the cabin: two views down its aisle (from the last row forward, from the first row back), 4 s each, live on the screen
	//  (owner 11-30: "add a few cabin shots so I can see them seated") - first once 3 sit in one A320, again each time 5 more
	//  have sat (at least 40 s apart); a 4K picture only with -ChainShots, and only the first time
	static int32 CabShots = 0, CabSeen = 0, CabRound = 0; static double CabAt = 0.0, CabLast = -1e9; static TWeakObjectPtr<ABabylonModel> CabPl; static FVector CabEye[2], CabLook[2];
	if (GDir.Shot == 0 && CabAt == 0.0 && Now - CabLast > 40.0)
	{
		int32 Seated = 0; ABabylonModel* Pl = P->CabinBusiest(Seated, Focus);
		if (Seated < FMath::Max(3, CabSeen + 5)) Pl = nullptr;
		TArray<FString> Sn; ADPA320Cabin::SeatNumbers(Sn);
		int32 Lo = 999, Hi = 0; for (const FString& S : Sn) { const int32 Rw = FCString::Atoi(*S); Lo = FMath::Min(Lo, Rw); Hi = FMath::Max(Hi, Rw); }
		FVector A, B;
		if (!GPics.bSlow && Pl && Hi > Lo && ADPA320Cabin::SeatPointWorld(Pl, FString::Printf(TEXT("%dC"), Hi), TEXT("AisleStand"), A) && ADPA320Cabin::SeatPointWorld(Pl, FString::Printf(TEXT("%dC"), Lo), TEXT("AisleStand"), B))
		{
			const FVector Up(0, 0, 160.f), Al = (B - A).GetSafeNormal();
			CabEye[0] = A + Up + Al * 40.f; CabLook[0] = B + FVector(0, 0, 120.f);
			CabEye[1] = B + Up - Al * 40.f; CabLook[1] = A + FVector(0, 0, 120.f);
			CabPl = Pl; CabAt = Now; CabShots = 0; CabSeen = Seated; GDir.bCut = true;
			if (UADPSim* S = UADPSim::Get(W)) { GDir.SpeedWas = S->Speed(); S->SetSpeed(1.0); }
			GDir.DilWas = UGameplayStatics::GetGlobalTimeDilation(W); UGameplayStatics::SetGlobalTimeDilation(W, 1.f);
			ADP_LOG(TEXT("CHAIN TEST: camera in the cabin of %s, %d passengers seated"), *Pl->GetName(), Seated);
		}
	}
	if (CabAt > 0.0)
	{
		const double T = Now - CabAt; const int32 V = T < 4.0 ? 0 : 1;
		if (!CabPl.IsValid()) { CabShots = 2; }
		else
		{
			GDir.Cam->GetCameraComponent()->SetFieldOfView(80.f);
			GDir.Cam->SetActorLocationAndRotation(CabEye[V], (CabLook[V] - CabEye[V]).Rotation());
			if (PC->GetViewTarget() != GDir.Cam.Get()) PC->SetViewTarget(GDir.Cam.Get());
			if (V == 1 && CabShots == 0 && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
			if ((CabShots == 0 && T > 3.0) || (CabShots == 1 && T > 7.0))
			{
				if (bShots) { Shot4K(FString::Printf(TEXT("Chain_Cabin_%d_%s"), CabRound, CabShots == 0 ? TEXT("FromBack") : TEXT("FromFront"))); ADP_LOG(TEXT("CHAIN TEST: cabin picture %d taken"), CabShots + 1); }
				++CabShots;
			}
			if (CabShots < 2 || T < 8.0) return;
		}
		if (UADPSim* S = UADPSim::Get(W)) S->SetSpeed(GDir.SpeedWas);
		UGameplayStatics::SetGlobalTimeDilation(W, GDir.DilWas); GDir.Id.Empty(); GDir.bCut = true;
		CabAt = 0.0; CabLast = Now; ++CabRound;
	}
	// (owner 11-30: "are they moon gliding because of the time lapse?" - in the gate test the jetway is shown at the game's
	//  own speed, so the walk, the legs and the spacing are seen as a player sees them; the rest of the test stays fast)
	{
		static bool bReal = false; static float RSim = 1.f, RDil = 1.f;
		const bool bWant = Focus > 0 && GDir.Shot == 0 && Cur && Cur->Jet != INDEX_NONE;
		if (bWant && !bReal)
		{
			if (UADPSim* S = UADPSim::Get(W)) { RSim = S->Speed(); S->SetSpeed(1.0); }
			RDil = UGameplayStatics::GetGlobalTimeDilation(W); UGameplayStatics::SetGlobalTimeDilation(W, 1.f); bReal = true;
			ADP_LOG(TEXT("CHAIN TEST: camera in gate %d's jetway - real speed (was %.0fx)"), Focus, RDil);
		}
		else if (!bWant && bReal)
		{
			if (UADPSim* S = UADPSim::Get(W)) S->SetSpeed(RSim);
			UGameplayStatics::SetGlobalTimeDilation(W, RDil); bReal = false;
		}
	}
	if (GDir.Shot)
	{
		const int32 St = GDir.Shot % 10, Jet = GDir.Shot / 10; const double T = Now - GDir.ShotAt;
		if (St == 1 && T > 2.5) { GDir.ShotName = FString::Printf(TEXT("Chain_Jetway_Inside_%d"), GDir.Shots + 1); Shot4K(GDir.ShotName); GDir.Shot = 2 + Jet * 10; GDir.ShotAt = Now; }
		else if (St == 2 && T > 1.0) 
		{
			// (no place outside from which all of it is seen: no picture rather than a wrong one)
			const bool bSeen = CcJetway(W, Jet, false, GDir.Shots, All, GDir.ShotEye, GDir.ShotLook);
			if (!bSeen) ADP_LOG(TEXT("CHAIN TEST: no place on the apron sees jetway %d and its aircraft together - no outside picture"), Jet);
			GDir.bCut = true; GDir.Shot = (bSeen ? 3 : 4) + Jet * 10; GDir.ShotAt = Now;
		}
		else if (St == 3 && T > 3.5) { GDir.ShotName = FString::Printf(TEXT("Chain_Jetway_Outside_%d"), GDir.Shots + 1); Shot4K(GDir.ShotName); GDir.Shot = 4 + Jet * 10; GDir.ShotAt = Now; }
		else if (St == 4 && T > 1.0)
		{
			if (UADPSim* S = UADPSim::Get(W)) S->SetSpeed(GDir.SpeedWas);
			UGameplayStatics::SetGlobalTimeDilation(W, GDir.DilWas);
			++GDir.Shots; GDir.Shot = 0; GDir.ShotAt = Now; GDir.Id.Empty(); ADP_LOG(TEXT("CHAIN TEST: jetway pictures %d taken"), GDir.Shots); return;
		}
		GDir.Cam->GetCameraComponent()->SetFieldOfView(St <= 2 ? 72.f : 60.f);
		GDir.Cam->SetActorLocationAndRotation(GDir.ShotEye, (GDir.ShotLook - GDir.ShotEye).Rotation());
		if (PC->GetViewTarget() != GDir.Cam.Get()) PC->SetViewTarget(GDir.Cam.Get());
		return;
	}
	const bool bLost = !Cur || (Cur->Kind != GDir.Kind && Held > 8.0) || (Cur->Kind < 20 && FVector::Dist(GDir.Eye, Cur->At) > 1500.f);
	if (bLost && GDir.LostAt == 0.0) GDir.LostAt = Now;
	if (!bLost) GDir.LostAt = 0.0;
	if (GDir.Id.IsEmpty() || Held > 12.0 || (bLost && Held > 8.0) || (!Cur && Held > 2.0))
	{
		// the step shown least lately that happens now; of it the one with a place to look from
		All.Sort([](const APaxFlow::FScene& A, const APaxFlow::FScene& B)
		{
			const double* X = GDir.Shown.Find(A.Kind); const double* Y = GDir.Shown.Find(B.Kind); const double Xa = X ? *X : 0.0, Yb = Y ? *Y : 0.0;
			return Xa != Yb ? Xa < Yb : A.News > B.News;
		});
		int32 Tried = 0;
		for (const APaxFlow::FScene& S : All)
		{
			if (++Tried > 40) break;
			if (S.Id == GDir.Id && All.Num() > 1) continue;
			FVector Eye, Look = S.At + FVector(0, 0, 110.f);
			if (S.Kind >= 20) { Eye = S.At + S.Face.GetSafeNormal2D().RotateAngleAxis(GDir.Shown.Num() % 2 ? 40.f : -40.f, FVector::UpVector) * 5200.f + FVector(0, 0, 620.f); Look = S.At + FVector(0, 0, 250.f); }
			else if (S.Jet != INDEX_NONE) { if (!CcJetway(W, S.Jet, (int32(Now) / 10) % 2 == 0, 0, All, Eye, Look)) continue; }
			else if (!CcPlace(W, S.At, S.Face, S.Who.Get(), Eye)) continue;
			GDir.Id = S.Id; GDir.Kind = S.Kind; GDir.Since = Now; GDir.LostAt = 0.0; GDir.Eye = Eye; GDir.Look = Look; GDir.Line = S.Line; GDir.bCut = true; GDir.Shown.Add(S.Kind, Now);
			// (owner 11-30 "take some high quality PNG images": with -ChainShots one 3840x2160 picture of each step the first time
			//  it is shown - each ground crew member and vehicle its own - 3 s after the cut, once the camera has settled)
			{ const FString Key = S.Kind == 12 || S.Kind == 13 ? S.Id : FString::FromInt(S.Kind);
			  if (bShots && GPics.N < 400 && !GPics.Done.Contains(Key)) { GPics.Done.Add(Key); GPics.At = Now + 3.0; GPics.Id = S.Id; } }
			GDir.ArmOff = Eye - Look; GDir.Arm.Reset(); GDir.SwingAt = -1e9; GDir.LensIn = GDir.LensT = 0.0; GDir.AcSide = GDir.Shown.Num() % 2 ? 40.f : -40.f;
			GDir.Drift = FVector::CrossProduct((Look - Eye).GetSafeNormal2D(), FVector::UpVector) * (S.Kind >= 20 ? 40.f : 9.f);
			GDir.Fov = S.Jet != INDEX_NONE ? 70.f : S.Kind >= 20 ? 45.f : 58.f;
			break;
		}
		Cur = All.FindByPredicate([](const APaxFlow::FScene& S) { return S.Id == GDir.Id; });
	}
	if (GDir.Id.IsEmpty()) return;
	// (owner 11-30 "plenty ... and some of the airplane itself": while an aircraft is shown, one more picture every 20 s)
	if (bShots && GPics.At == 0.0 && Cur && Cur->Kind >= 20 && GPics.N < 400 && GPics.Ac < 60 && Now - GDir.Since > 4.0 && Now - GPics.LastAc > 20.0)
	{ GPics.At = Now; GPics.Id = GDir.Id; ++GPics.Ac; GPics.LastAc = Now; }
	if (GPics.At > 0.0 && Now >= GPics.At)
	{
		if (GDir.Id != GPics.Id) { GPics.At = 0.0; if (GPics.bSlow) GPics.RestoreAt = Now; }
		else if (!GPics.bSlow) { PicSlow(W, true); GPics.At = Now + 1.5; }   // (1.5 s at 1x: motion and the image history settle)
		else
		{
			FString N = TEXT("Chain_") + FString::Printf(TEXT("%02d_"), ++GPics.N) + GPics.Id; for (TCHAR& C : N) if (!FChar::IsAlnum(C) && C != TEXT('_') && C != TEXT('-')) C = TEXT('_');
			Shot4K(N); ADP_LOG(TEXT("CHAIN TEST: picture %s taken (%s)"), *N, *GDir.Line);
			GPics.At = 0.0; GPics.RestoreAt = Now + 2.0;   // (the 32 frames of the 4K picture are taken at 1x too)
		}
	}
	if (GPics.RestoreAt > 0.0 && Now >= GPics.RestoreAt) { PicSlow(W, false); GPics.RestoreAt = 0.0; }
	// steady: the eye drifts slowly sideways, the look eases after the subject
	if (Cur && !(Cur->Jet != INDEX_NONE && GDir.Fov == 70.f)) { const FVector To = Cur->At + FVector(0, 0, Cur->Kind >= 20 ? 250.f : 110.f); GDir.Look = GDir.bCut ? To : FMath::VInterpTo(GDir.Look, To, Dt, 2.f); GDir.Line = Cur->Line; }
	const AActor* Mover = Cur && Cur->Jet == INDEX_NONE ? Cur->Who.Get() : nullptr;
	if (Mover && Cur->Kind >= 20)
	{
		// an aircraft (owner 11-30: "the camera following it perfectly ... the entire airplane in view all the time"): held at a
		//  fixed 75 m off its middle, 40 deg off the nose, 9 m up, read from where it is THIS frame (the director runs after the
		//  actors' tick) - only the bearing eases round as it turns, so it never jumps and the whole aircraft stays in the frame
		const float Want = Cur->Face.GetSafeNormal2D().Rotation().Yaw + GDir.AcSide;
		GDir.AcYaw = GDir.bCut ? Want : GDir.AcYaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(GDir.AcYaw, Want), -1e3f, 1e3f) * FMath::Min(1.f, Dt * 1.5f);
		// the distance from the aircraft's own shape (owner 11-30 "the entire aircraft's shape in frame all the time"): the 8
		//  corners of its box, as turned now, each kept inside the frame of this window's shape with 10 % to spare
		static TMap<TWeakObjectPtr<const AActor>, FBox> Boxes;
		FBox Bx = Boxes.FindRef(Mover); if (!Bx.IsValid) { Bx = Mover->CalculateComponentsBoundingBoxInLocalSpace(true); Boxes.Add(Mover, Bx); }
		const FTransform Tf = Mover->GetActorTransform(); const FVector Mid = Tf.TransformPosition(Bx.GetCenter());
		const FRotator Dir(-7.f, GDir.AcYaw + 180.f, 0.f); const FVector F = Dir.Vector(), Rt = FRotationMatrix(Dir).GetUnitAxis(EAxis::Y), Up = FRotationMatrix(Dir).GetUnitAxis(EAxis::Z);
		FIntPoint Vs(16, 9); if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) Vs = GEngine->GameViewport->Viewport->GetSizeXY();
		GDir.Fov = 45.f; const float Th = FMath::Tan(FMath::DegreesToRadians(GDir.Fov * 0.5f)), Tv = Th * float(FMath::Max(Vs.Y, 1)) / float(FMath::Max(Vs.X, 1));
		float D = 2000.f;
		for (int32 c = 0; c < 8; ++c)
		{
			const FVector L((c & 1) ? Bx.Max.X : Bx.Min.X, (c & 2) ? Bx.Max.Y : Bx.Min.Y, (c & 4) ? Bx.Max.Z : Bx.Min.Z);
			const FVector Pc = Tf.TransformPosition(L) - Mid; const float X = FVector::DotProduct(Pc, F);
			D = FMath::Max(D, FMath::Max(1.1f * FMath::Abs(FVector::DotProduct(Pc, Rt)) / Th, 1.1f * FMath::Abs(FVector::DotProduct(Pc, Up)) / Tv) - X);
		}
		GDir.Eye = Mid - F * D; GDir.Look = Mid; GDir.Rot = Dir;
	}
	else if (Mover)
	{
		// (owner's golden rule 11-29: anything moving that a camera tracks goes through the spring-arm camera - the eye keeps
		//  its chosen offset from the subject, gliding, pulled in before walls, its slow sideways drift on that offset)
		GDir.ArmOff += GDir.Drift * Dt;
		const APawn* Me = PC->GetPawn();
		// a ground vehicle or the crew member in focus (owner 11-30 "the ground vehicle in frame at all times ... the ground crew
		//  that is in focus in frame at all times"): aimed at the middle of its own box
		const bool bWhole = Cur->Kind == 12 || Cur->Kind == 13;
		static TMap<TWeakObjectPtr<const AActor>, FBox> SubBoxes;
		FBox Bx(ForceInit); const FTransform Tf = Mover->GetActorTransform(); FVector Mid = Cur->At + FVector(0, 0, 110.f);
		if (bWhole)
		{
			Bx = SubBoxes.FindRef(Mover); if (!Bx.IsValid) { Bx = Mover->CalculateComponentsBoundingBoxInLocalSpace(true); SubBoxes.Add(Mover, Bx); }
			if (Bx.IsValid) Mid = Tf.TransformPosition(Bx.GetCenter());
		}
		// the whole subject (all 8 corners of its box, as turned now, inside this window's frame with 15 % to spare): the ARM is
		//  made that long BEFORE the spring runs, so the spring's own length spring eases the eye out to it - never a jump
		//  (12-01: the 11-30 fix set the eye there after the spring, a snap each time a box corner came round)
		if (bWhole && Bx.IsValid && GDir.ArmOff.Size() > 1.f)
		{
			const FVector F = (-GDir.ArmOff).GetSafeNormal(); const FRotator Dir = F.Rotation();
			const FVector Rt = FRotationMatrix(Dir).GetUnitAxis(EAxis::Y), Up = FRotationMatrix(Dir).GetUnitAxis(EAxis::Z);
			FIntPoint Vs(16, 9); if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) Vs = GEngine->GameViewport->Viewport->GetSizeXY();
			const float Th = FMath::Tan(FMath::DegreesToRadians(GDir.Fov * 0.5f)), Tv = Th * float(FMath::Max(Vs.Y, 1)) / float(FMath::Max(Vs.X, 1));
			float D = Cur->Kind == 13 ? 900.f : 450.f;
			for (int32 c = 0; c < 8; ++c)
			{
				const FVector L((c & 1) ? Bx.Max.X : Bx.Min.X, (c & 2) ? Bx.Max.Y : Bx.Min.Y, (c & 4) ? Bx.Max.Z : Bx.Min.Z);
				const FVector Pc = Tf.TransformPosition(L) - Mid; const float X = FVector::DotProduct(Pc, F);
				D = FMath::Max(D, FMath::Max(1.15f * FMath::Abs(FVector::DotProduct(Pc, Rt)) / Th, 1.15f * FMath::Abs(FVector::DotProduct(Pc, Up)) / Tv) - X);
			}
			if (GDir.ArmOff.Size() < D) GDir.ArmOff = GDir.ArmOff.GetSafeNormal() * D;
		}
		// never behind or inside a wall, glass, the fuselage or a jetway, and nobody stepping into the lens of a close-up:
		//  - the arm's wanted spot behind something: the arm swings round to the nearest open bearing; the spring glides it there
		//    when the whole way round is open, else (the eye would pass through it) a clean cut to the open side;
		//  - someone between the lens and the subject for a quarter of a second: a cut to a side where nobody is (owner 11-29);
		//  at most one such swing or cut in 1.5 s, never a flicker of cuts
		bool bLens = false; FString Wh;
		GDir.LensT += Dt;
		if (GDir.LensT >= 0.25) { GDir.LensIn = FVector::Dist(GDir.Eye, Mid) < 800.f && CcPersonInLens(W, GDir.Eye, Mid, Mover, Me, &Wh) ? GDir.LensIn + GDir.LensT : 0.0; GDir.LensT = 0.0; bLens = GDir.LensIn >= 0.25; }
		if (Now - GDir.SwingAt > 1.5)   // (also on a new subject: its first eye, found by the static-only test, may be behind glass)
		{
			const bool bEyeOpen = CcOpen(W, Mid, GDir.Eye, Mover, Me), bWantOpen = CcOpen(W, Mid, Mid + GDir.ArmOff, Mover, Me);
			FVector NewOff;
			if ((bLens || !bWantOpen || !bEyeOpen) && CcSwing(W, Mid, GDir.ArmOff, Mover, Me, NewOff))
			{
				bool bGlide = bEyeOpen && !bLens;
				if (bGlide)
				{
					// (the arc from where the eye is to the new bearing: open at every 15 deg, else the eye would cross the wall)
					const FVector From = GDir.Eye - Mid; const float Turn = FMath::FindDeltaAngleDegrees(From.Rotation().Yaw, NewOff.Rotation().Yaw);
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Turn) / 15.f));
					for (int32 s = 1; s <= Steps && bGlide; ++s)
						bGlide = CcOpen(W, Mid, Mid + From.GetSafeNormal().RotateAngleAxis(Turn * s / Steps, FVector::UpVector) * NewOff.Size(), Mover, Me);
				}
				if (bLens) ADP_LOG(TEXT("CHAIN TEST: %s is in the close-up of %s - cut to a side where nobody is"), *Wh, *Mover->GetName());
				else ADP_LOG(TEXT("CHAIN TEST: camera on %s blocked by a wall/glass/fuselage - %s round it"), *Mover->GetName(), bGlide ? TEXT("swings") : TEXT("cuts"));
				GDir.ArmOff = NewOff; GDir.SwingAt = Now; GDir.LensIn = 0.0;
				if (!bGlide) GDir.Arm.Reset();   // (the spring starts fresh at the open side: Step reports the cut)
			}
		}
		ADPSpringCam::FShot Sh; Sh.AimRaw = Mid; Sh.Offset = GDir.ArmOff; Sh.RotSec = 0.3;
		for (const double T : { 0.0, 30.0, -30.0, 60.0, -60.0 }) Sh.Alts.Add(T);
		if (ADPSpringCam::Step(GDir.Arm, W, Mover, Me, Sh, Dt, GDir.Eye, GDir.Rot)) GDir.bCut = true;
		// last guard: the spring's own probe only sees the camera channel; if glass or the fuselage still stands between the
		//  subject and this frame's eye, the eye stays on the subject's side of it (rare: the swing above has usually moved it)
		float Hd = 0.f;
		if (!CcOpen(W, Mid, GDir.Eye, Mover, Me, &Hd))
		{
			GDir.Eye = Mid + (GDir.Eye - Mid).GetSafeNormal() * FMath::Max(80.f, Hd - 30.f);
			GDir.Rot = (Mid - GDir.Eye).Rotation();
		}
	}
	else
	{
		const FVector Next = GDir.Eye + GDir.Drift * Dt;
		if (GDir.Kind >= 20 || CcClear(W, GDir.Eye, Next, nullptr)) GDir.Eye = Next;
		// a still eye on someone (not a jetway or aircraft view): someone stepping into the lens for a quarter of a second -
		//  a cut to a side round them where nobody is (owner 11-29), at most one in 1.5 s
		if (Cur && Cur->Kind < 20 && Cur->Jet == INDEX_NONE)
		{
			GDir.LensT += Dt;
			if (GDir.LensT >= 0.25)
			{
				FString Wh; const AActor* Sub = Cur->Who.Get();
				GDir.LensIn = CcPersonInLens(W, GDir.Eye, GDir.Look, Sub, PC->GetPawn(), &Wh) ? GDir.LensIn + GDir.LensT : 0.0; GDir.LensT = 0.0;
				FVector NewOff;
				if (GDir.LensIn >= 0.25 && Now - GDir.SwingAt > 1.5 && CcSwing(W, GDir.Look, GDir.Eye - GDir.Look, Sub, PC->GetPawn(), NewOff))
				{
					ADP_LOG(TEXT("CHAIN TEST: %s is in the close-up (%s) - cut to a side where nobody is"), *Wh, *GDir.Line);
					GDir.Eye = GDir.Look + NewOff; GDir.Drift = FVector::CrossProduct(-NewOff.GetSafeNormal2D(), FVector::UpVector) * 9.f;
					GDir.SwingAt = Now; GDir.LensIn = 0.0; GDir.bCut = true;
				}
			}
		}
		const FRotator Want = (GDir.Look - GDir.Eye).Rotation();
		GDir.Rot = GDir.bCut ? Want : FMath::RInterpTo(GDir.Rot, Want, Dt, 2.5f);
	}
	GDir.Cam->GetCameraComponent()->SetFieldOfView(GDir.Fov);
	GDir.Cam->SetActorLocationAndRotation(GDir.Eye, GDir.Rot);
	if (PC->GetViewTarget() != GDir.Cam.Get()) PC->SetViewTarget(GDir.Cam.Get());
	if (GDir.bCut && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	GDir.bCut = false;
	if (GDir.Text.IsValid()) if (const UADPSim* S = UADPSim::Get(W)) GDir.Text->SetText(FText::FromString(FString::Printf(TEXT("%s    %s    x%.0f"), *GDir.Line, *ADPBoards::Local(S->Now()).ToString(TEXT("%H:%M")), S->Speed())));
}
