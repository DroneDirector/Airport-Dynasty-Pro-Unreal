// Photo mode: set views of the airport, each a picture without the interface, then the game closes.
#include "PhotoTour.h"
#include "TerminalPlan.h"
#include "Sim/ADPSim.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "ShaderCompiler.h"
#include "People.h"
#include "PaxProps.h"
#include "ADPLog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/GameViewportClient.h"
#include "HighResScreenshot.h"
#include "Airfield.h"
#include "ParkedAircraft.h"
#include "BabylonModel.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "SunClock.h"
#include "RoadNetwork.h"
#include "CollisionQueryParams.h"

#pragma region Views
namespace
{
	struct FView { const TCHAR* Name; FVector From, To; }; // plan metres: x, height, z
	const FView Views[] = {
		{TEXT("Terminal_Back"),  FVector(300, 110, 330), FVector(80, 5, 60)},
		{TEXT("Terminal_Front"), FVector(-90, 75, -170), FVector(75, 8, 15)},
		{TEXT("Jetways"),        FVector(58, 12, 120),   FVector(28, 4, 95)},
	};
	// -AerialShots: the airfield from above, both runways (RWY 1 at plan y 646, RWY 2 at y 1681), the links and the cargo area
	const FView Aerial[] = {
		{TEXT("Aerial_Both"),      FVector(150, 1100, -700),  FVector(-100, 0, 1250)},
		{TEXT("Aerial_Top"),       FVector(-200, 2600, 900),  FVector(-200, 0, 1250)},
		{TEXT("Aerial_RWY2_West"), FVector(-2500, 380, 1550), FVector(-900, 0, 1681)},
		{TEXT("Aerial_RWY2_East"), FVector(1250, 420, 1950),  FVector(-150, 0, 1650)},
		{TEXT("Aerial_Links"),     FVector(-600, 520, 1150),  FVector(-150, 0, 1650)},
		{TEXT("Aerial_Cargo"),     FVector(500, 300, 2420),   FVector(-300, 0, 2000)},
	};
	constexpr float Settle = 25.f, Each = 6.f;
	// the people pictures (owner 12-02: outside on the apron, airliners and the terminal behind): a person on the apron
	// behind the tails of stands 10 and 11, halfway between their centre lines (airfield plan x, y; the stands' boxes
	// end at y 164.5, taxilane T's edge is at 205.5), clear of both A320s' tailplanes (14 m to either side) and of the
	// jetways (at the noses, y 120); the camera on the taxilane side looking back at the terminal, so the two aircraft
	// and the terminal between them fill the background. Each gets 10 s (clothes, hair and textures follow a frame at a
	// time), the full-length picture at 6 s, the face at 9 s.
	const FVector2f PersonAt(-164.1f, 172.f);
	const TCHAR* const PhotoStands[] = {TEXT("STAND-9"), TEXT("STAND-10"), TEXT("STAND-11"), TEXT("STAND-12")};
	constexpr float PhotoFullBack = 6.0f, PhotoCamUp = 1.05f, PhotoFaceBack = 0.95f;   // (m: the camera's distance and height)   (12-04: 6 m + a 40 degree lens, not 3.4 m + 65: the wide lens stretched heads at the top of the frame - owner saw "too big heads")
	constexpr float PhotoSwingMax = 30.f;   // (degrees the camera may swing round the person towards the sun, the terminal still behind)
	constexpr float PersonEach = 16.5f, FullAt = 6.f, FaceAt = 9.f, MidAt = 12.5f, FarAt = 16.f;   // (owner 12-02: a bit of everything - close, full, a medium one from the side, far)
	// passengers (owner 12-02 evening) stand outside on the passenger side instead: in the car park just behind the
	// forecourt's zebra crossing by the main entrance, the camera behind them looking straight at the terminal, so
	// the crossing and the whole main block with its curved roof are behind them (framed per shot in PeopleTick). At
	// 13:00 the sun stands behind the terminal from there; the fill beside the camera lights the faces.
	const FVector2f PaxAt(75.f, -56.f);   // (only when no crossing is found)
	constexpr float PaxMidTurn = 20.f;   // (the passengers' medium shot turns less, the terminal still square behind)
	constexpr float PhotoFarBack = 9.f, PhotoFarUp = 1.6f, PhotoMidBack = 6.f, PhotoMidUp = 1.3f, PhotoMidTurn = 40.f;
}
#pragma endregion

#pragma region Taking the pictures

APhotoTour::APhotoTour()
{
	PrimaryActorTick.bCanEverTick = true;
}

void APhotoTour::Tick(float Dt)
{
	Super::Tick(Dt);
	// (owner 12-04: in a picture run he wants to see the subject, never his own character - it is hidden from the first
	//  frame, also while the world and shaders still load)
	if (APlayerController* Own = UGameplayStatics::GetPlayerController(this, 0))
		if (APawn* Me = Own->GetPawn(); Me && !Me->IsHidden()) { Me->SetActorHiddenInGame(true); ADP_LOG(TEXT("PhotoTour: own character %s hidden for the pictures"), *Me->GetName()); }
	// wait until every material's shaders are compiled (new materials show a grey stand-in until then)
	if (Shot < 0 && GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) { Clock = 0; return; }
	Clock += Dt;
	if (Shot < 0 && !Who.Num())
	{
		FString List;
		if (FParse::Value(FCommandLine::Get(), TEXT("PeopleShots="), List, false)) List.ParseIntoArray(Who, TEXT(","), true);
		if (Who.Num()) ADP_LOG(TEXT("PhotoTour: pictures of %d people"), Who.Num());
	}
	// daylight for every picture (owner 12-02: dark at 18:00 in December, the person must be clearly seen): the sun held at
	// 13:00 site time unless -SunHour= says otherwise
	if (!bSunSet)
	{
		bSunSet = true;
		// (-ShotHour=, as the cinematic test takes it, or -SunHour=: never the PC's own clock - owner 12-04, evening pictures were dark)
		float H = 13.f; if (!FParse::Value(FCommandLine::Get(), TEXT("ShotHour="), H)) FParse::Value(FCommandLine::Get(), TEXT("SunHour="), H);
		ASunClock::HourOverride = FMath::Clamp(H, 0.f, 23.99f); ASunClock::Refresh();
		{ const UADPSim* Sim = UADPSim::Get(this); const FDateTime N = Sim ? Sim->Now() : FDateTime::UtcNow();
		  ADP_LOG(TEXT("PhotoTour: the sun held at %.2f h (sim clock %s UTC, speed %.1f; sun %.1f deg)"), ASunClock::HourOverride, *N.ToString(TEXT("%H:%M")), Sim ? Sim->Speed() : -1.0, ASunClock::SunElevation); }
		// bright midday for the people (owner 12-04): the weather held at few clouds, not the live report of the PC's hour
		ASunClock::HoldTheme(1);
	}
	if (Who.Num()) { PeopleTick(); return; }
	const int32 Want = Clock < Settle ? -1 : FMath::FloorToInt((Clock - Settle) / Each);
	if (Want == Shot) return;
	Shot = Want;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;
	const bool bAerial = FParse::Param(FCommandLine::Get(), TEXT("AerialShots"));
	const int32 NumViews = bAerial ? UE_ARRAY_COUNT(Aerial) : UE_ARRAY_COUNT(Views);
	if (Shot >= NumViews) { FGenericPlatformMisc::RequestExit(false); return; }
	// the camera at this view
	const FView& V = bAerial ? Aerial[Shot] : Views[Shot];
	const FVector From = FTerminalPlan::ToWorld(V.From.X, V.From.Y, V.From.Z), To = FTerminalPlan::ToWorld(V.To.X, V.To.Y, V.To.Z);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ACameraActor* ViewCam = GetWorld()->SpawnActor<ACameraActor>(From, (To - From).Rotation(), P))
	{
		PC->SetViewTargetWithBlend(ViewCam, 0.f);
		// the picture a moment later, once the view has rendered (lighting and streaming settled)
		FTimerHandle T;
		const FString Name = V.Name;
		GetWorldTimerManager().SetTimer(T, [Name]() { FScreenshotRequest::RequestScreenshot(Name, false, false); }, Each * 0.6f, false);
	}
}

#pragma endregion

#pragma region People pictures

// a 16:9 4K picture whatever the window's shape (his screen is 32:9; the window is 1920x1080, rendered at twice that)
void APhotoTour::Shoot(const FString& Name)
{
	FHighResScreenshotConfig& C = GetHighResScreenshotConfig();
	C.SetResolution(3840, 2160);
	C.SetFilename(FPaths::ScreenShotDir() / Name);
	C.bCaptureHDR = false;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) GEngine->GameViewport->Viewport->TakeHighResScreenShot();
	else FScreenshotRequest::RequestScreenshot(Name, false, false);
}

void APhotoTour::PeopleTick()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AADPPeople* People = AADPPeople::Get(GetWorld());
	// the airliners behind the person: no career runs here, so the stands stand empty; his A320 parked on stands 9 to 12
	// the way the game parks it (ParkedAircraft: nose tyre on the stop bar), once the airfield is built, any stand that
	// already has one left out (as the Views test's "park"). The settle clock starts again so their shaders and
	// textures are in before the first picture.
	if (!bParked)
	{
		TActorIterator<AAirfield> F(GetWorld());
		if (!F) return;
		bParked = true;
		TSet<FName> Taken;
		for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It) Taken.Append(It->Tags);
		FAirfieldData Some = F->Data();
		Some.Stands.RemoveAll([&](const FAirfieldData::FStand& St)
		{
			bool bWanted = false;
			for (const TCHAR* Id : PhotoStands) bWanted |= St.Id == Id;
			return !bWanted || Taken.Contains(FName(*(St.Id + TEXT("/A320"))));
		});
		const int32 N = ADPParked::Place(GetWorld(), Some);
		ADP_LOG(TEXT("PhotoTour: %d A320s parked behind the people's spot (%d stands free of %d)"), N, Some.Stands.Num(), int32(UE_ARRAY_COUNT(PhotoStands)));
		if (N < Some.Stands.Num()) ADP_WARN(TEXT("PhotoTour: only %d of %d aircraft parked (model missing?): the background shows empty stands"), N, Some.Stands.Num());
		Clock = 0.f;
		return;
	}
	if (!PC || !People || Clock < Settle) return;
	const float T = Clock - Settle;
	const int32 I = FMath::FloorToInt(T / PersonEach);
	const float In = T - I * PersonEach;
	if (I >= Who.Num()) { ADP_LOG(TEXT("PhotoTour: people pictures done")); FGenericPlatformMisc::RequestExit(false); return; }
	const FString Name = Who[I].TrimStartAndEnd();
	FString JobName; Name.Split(TEXT("_"), nullptr, &JobName, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	const bool bPax = JobName.Equals(TEXT("passenger"), ESearchCase::IgnoreCase);
	if (I != Shot)
	{
		Shot = I;
		if (AActor* Old = Standing.Get()) Old->Destroy();
		// the ground's own surface under the spot (a look straight down; the grade where nothing is met): crew on the
		// apron, passengers in the landside car park
		FVector2f At = bPax ? PaxAt : PersonAt;
		if (bPax)
		{
			// owner 12-02 evening: in the car park right behind the forecourt's zebra crossing, the crossing and the whole
			// terminal behind them: the crossing nearest the main entrance, its car-park end (the larger world y; a
			// crossing over a median is two parts, the one furthest out wins), then 2.5 m on into the car park
			const FVector Main = FTerminalPlan::ToWorld(75.f, 0.f, -47.f);
			const TPair<FVector, FVector>* Near = nullptr; double NearD = 1e12;
			for (const TPair<FVector, FVector>& Z : ARoadNetwork::ZebraCrossings)
			{
				const double D = FVector::Dist2D((Z.Key + Z.Value) * 0.5, Main);
				if (D < NearD) { NearD = D; Near = &Z; }
			}
			if (Near && NearD < 6000.0)
			{
				const double MidX = (Near->Key.X + Near->Value.X) * 0.5;
				FVector End = Near->Key.Y > Near->Value.Y ? Near->Key : Near->Value;
				for (const TPair<FVector, FVector>& Z : ARoadNetwork::ZebraCrossings)
					if (FMath::Abs((Z.Key.X + Z.Value.X) * 0.5 - MidX) < 800.0)
					{
						if (Z.Key.Y > End.Y) End = Z.Key;
						if (Z.Value.Y > End.Y) End = Z.Value;
					}
				At = FVector2f(float(End.X) / 100.f, -float(End.Y) / 100.f - 2.5f);   // (plan z is minus world y)
				ADP_LOG(TEXT("PhotoTour: the crossing's car-park end at plan (%.1f, %.1f)"), End.X / 100.0, -End.Y / 100.0);
			}
			else { At = FVector2f(75.f, -56.f); ADP_WARN(TEXT("PhotoTour: no zebra crossing near the main entrance (%d known), the spot by the plan"), ARoadNetwork::ZebraCrossings.Num()); }
		}
		const float H = AAirfield::SurfaceAt(GetWorld(), At.X, At.Y);
		Spot = FTerminalPlan::ToWorld(At.X, H, At.Y);
		ADP_LOG(TEXT("PhotoTour: %s spot plan (%.1f, %.1f), ground %.2f m"), bPax ? TEXT("car park") : TEXT("apron"), At.X, At.Y, H);
		// the camera's side: crew from the taxilane towards the terminal (plan +y is world -y); passengers from the
		// car park with the terminal's middle straight behind them; then swung round towards the sun (30 degrees on the
		// apron, 45 in the car park) so the sun lights the face and clothes rather than the back
		// passengers: the camera in the car park looking straight across the crossing at the terminal (world -y), no
		// swing - the terminal and its roof stay square behind them
		CamWay = bPax ? FVector(0.f, 1.f, 0.f) : FVector(0.f, -1.f, 0.f);
		const float SwingMax = PhotoSwingMax;
		ADirectionalLight* SunNow = Cast<ADirectionalLight>(UGameplayStatics::GetActorOfClass(this, ADirectionalLight::StaticClass()));
		if (SunNow && !bPax)
		{
			const FVector ToSun = (-SunNow->GetActorForwardVector()).GetSafeNormal2D();
			if (!ToSun.IsNearlyZero())
			{
				const float Turn = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(CamWay, ToSun).Z, FVector::DotProduct(CamWay, ToSun)));
				CamWay = CamWay.RotateAngleAxis(FMath::Clamp(Turn, -SwingMax, SwingMax), FVector::UpVector);
				ADP_LOG(TEXT("PhotoTour: the sun %.0f degrees off the camera's line before the swing, %.0f after"), FMath::Abs(Turn), FMath::Max(FMath::Abs(Turn) - SwingMax, 0.f));
			}
		}
		// facing the camera
		Standing = People->Spawn(Name, Spot, CamWay.Rotation().Yaw);
		if (!Standing.IsValid()) { ADP_WARN(TEXT("PhotoTour: %s could not be placed, skipped"), *Name); return; }
		ADP_LOG(TEXT("PhotoTour: %s standing %s, camera looking at yaw %.0f"), *Name, bPax ? TEXT("in the car park in front of the terminal") : TEXT("on the apron behind stands 10 and 11"), (-CamWay).Rotation().Yaw);
		// apron roles wear their radio headset in the pictures too, as on duty (StaffPeople, TugCrew): the role is the
		// name's last part (MH_080_ground)
		{
			if (APaxProps::ApronRole(JobName))
			{
				AADPPeople::FWho* Hw = People->Find(Standing.Get());
				if (Hw && Hw->Body) APaxProps::Headset(Standing.Get(), Hw->Body);
				else ADP_WARN(TEXT("PhotoTour: %s has no body to fit the headset to"), *Name);
			}
		}
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (!Cam) Cam = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (Cam)
		{
			PC->SetViewTargetWithBlend(Cam, 0.f);
			UCameraComponent* CC = Cam->GetCameraComponent();
			CC->bConstrainAspectRatio = false;
			// daylight, not washed out (owner 12-02): the exposure held in a narrow band round noon sunshine (our sun is
			// 10 lux, noon in sunshine about +2 EV100: SunClock.cpp), a little darker than the auto value and settling
			// fast, so the bright apron and sky neither push the person into shadow nor burn the clothes white
			FPostProcessSettings& PPS = CC->PostProcessSettings;
			CC->PostProcessBlendWeight = 1.f;
			PPS.bOverride_AutoExposureMethod = true; PPS.AutoExposureMethod = AEM_Histogram;
			PPS.bOverride_AutoExposureMinBrightness = true; PPS.AutoExposureMinBrightness = 1.5f;
			PPS.bOverride_AutoExposureMaxBrightness = true; PPS.AutoExposureMaxBrightness = 3.f;
			PPS.bOverride_AutoExposureBias = true; PPS.AutoExposureBias = -0.3f;
			PPS.bOverride_AutoExposureSpeedUp = true; PPS.AutoExposureSpeedUp = 10.f;
			PPS.bOverride_AutoExposureSpeedDown = true; PPS.AutoExposureSpeedDown = 10.f;
		}
		// the sun is the light; one soft fill beside the camera only lifts the shadowed side of the face (set each frame
		// against the sun's own strength: a few tenths of it, more when the sun is behind the person), no shadows. The
		// indoor key (450 cd) and fill (300 cd) are gone: at a metre they were 30 to 45 times our 10 lux sun.
		if (!Fill)
		{
			Fill = GetWorld()->SpawnActor<APointLight>(FVector::ZeroVector, FRotator::ZeroRotator, P);
			if (UPointLightComponent* L = Fill ? Fill->PointLightComponent : nullptr)
			{
				L->SetMobility(EComponentMobility::Movable);
				L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0.f);
				L->SetSourceRadius(80.f); L->SetAttenuationRadius(800.f); L->SetCastShadows(false);
				L->SetLightColor(FLinearColor(1.f, 0.97f, 0.93f));
			}
		}
		SunLux = 10.f; SunOnFace = 0.f; MidSide = 1.f;
		if (SunNow && SunNow->GetLightComponent())
		{
			SunLux = FMath::Max(SunNow->GetLightComponent()->Intensity, 0.f);
			SunOnFace = FVector::DotProduct(-SunNow->GetActorForwardVector(), CamWay);   // (1: the sun straight on the face)
			// the three-quarter view from the side the sun is on, so the face stays in the light
			const FVector ToSun2 = (-SunNow->GetActorForwardVector()).GetSafeNormal2D();
			if (bPax && FVector::CrossProduct(CamWay, ToSun2).Z < 0.f) MidSide = -1.f;
		}
		// the terminal's main block as seen from the car park, measured once by looks straight down along plan z 10
		// (x -20..170): where it stands taller than 8 m, and the curved roof's highest point
		if (bPax && !bTermMeasured)
		{
			bTermMeasured = true;
			FCollisionQueryParams Q(TEXT("PhotoTerminal"), false, Standing.Get());
			float X0 = 1e6f, X1 = -1e6f; TermTop = FVector::ZeroVector;
			for (float X = -20.f; X <= 170.f; X += 3.f)
			{
				FHitResult Hit;
				const FVector A = FTerminalPlan::ToWorld(X, 120.f, 10.f), B = FTerminalPlan::ToWorld(X, -20.f, 10.f);
				if (!GetWorld()->LineTraceSingleByChannel(Hit, A, B, ECC_Visibility, Q)) continue;
				if (Hit.ImpactPoint.Z - Spot.Z > 800.f) { X0 = FMath::Min(X0, X); X1 = FMath::Max(X1, X); }
				if (TermTop.IsZero() || Hit.ImpactPoint.Z > TermTop.Z) TermTop = Hit.ImpactPoint;
			}
			if (X1 < X0) { X0 = 0.f; X1 = 156.f; }
			if (TermTop.IsZero() || TermTop.Z - Spot.Z < 800.f) TermTop = FTerminalPlan::ToWorld(78.f, 18.f, 10.f) + FVector(0, 0, Spot.Z);
			TermL = FTerminalPlan::ToWorld(X0, 0.f, -2.f); TermR = FTerminalPlan::ToWorld(X1, 0.f, -2.f);
			TermL.Z = TermR.Z = Spot.Z + 800.f;
			ADP_LOG(TEXT("PhotoTour: the terminal from x %.0f to %.0f, its roof %.1f m above the car park at x %.0f"), X0, X1, (TermTop.Z - Spot.Z) / 100.f, TermTop.X / 100.f);
		}
		// the head's height from the skeleton (people are 1.55 to 1.95 m tall)
		HeadZ = 160.f;
		TArray<USkeletalMeshComponent*> Meshes; Standing->GetComponents(Meshes);
		for (USkeletalMeshComponent* M : Meshes)
			if (M && M->GetBoneIndex(TEXT("head")) != INDEX_NONE) { HeadZ = M->GetBoneLocation(TEXT("head")).Z - Spot.Z + 5.f; break; }
		ADP_LOG(TEXT("PhotoTour: %s head at %.0f cm"), *Name, HeadZ);
	}
	if (!Cam || !Standing.IsValid()) return;
	// the head measured again every frame until the face picture: right after the person is placed the skeleton is not
	// yet in its standing pose (MH_144_police's face shot was framed on the chest, 12-01); the highest head bone wins
	if (In < FaceAt)
	{
		TArray<USkeletalMeshComponent*> Meshes; Standing->GetComponents(Meshes);
		float Best = -1.f;
		for (USkeletalMeshComponent* M : Meshes)
			if (M && M->GetBoneIndex(TEXT("head")) != INDEX_NONE) Best = FMath::Max(Best, float(M->GetBoneLocation(TEXT("head")).Z - Spot.Z + 5.f));
		if (Best > 100.f && Best < 220.f && !FMath::IsNearlyEqual(Best, HeadZ, 1.f))
		{
			if (In >= FullAt) ADP_LOG(TEXT("PhotoTour: %s head now at %.0f cm (was %.0f)"), *Name, Best, HeadZ);
			HeadZ = Best;
		}
	}
	// the camera: full length (head to shoes, a little floor) first, then face and shoulders
	const bool bFar = In >= MidAt + 0.5f, bMid = !bFar && In >= FaceAt + 0.5f, bFace = !bFar && !bMid && In >= FullAt + 0.5f;
	const FVector Way = bMid ? CamWay.RotateAngleAxis((bPax ? PaxMidTurn : PhotoMidTurn) * MidSide, FVector::UpVector) : CamWay;   // (the medium one from three-quarters)
	FVector From = Spot + Way * ((bFar ? PhotoFarBack : bMid ? PhotoMidBack : bFace ? PhotoFaceBack : PhotoFullBack) * 100.f) + FVector(0, 0, (bFar ? PhotoFarUp : bMid ? PhotoMidUp : PhotoCamUp) * 100.f);
	if (bFace) From.Z = Spot.Z + HeadZ + 5.f;   // eye height (the head bone sits at the jaw), looking at the face
	const FVector Look = Spot + FVector(0, 0, bFace ? HeadZ - 2.f : 95.f);   // (face: head and shoulders; full length: shoes to the top of the head)
	if (Fill)
	{
		const FVector LightAt = From + FVector(0, 0, 60.f) + CamWay * 30.f;
		Fill->SetActorLocation(LightAt);
		// the light wanted on the face: 0.15 of the sun's when the sun lights the face, up to 0.4 when it is behind
		const float WantLux = SunLux * FMath::Lerp(bPax ? 0.5f : 0.4f, 0.15f, FMath::Clamp(SunOnFace * 0.5f + 0.5f, 0.f, 1.f));
		const float Metres = float(FVector::Dist(LightAt, Spot + FVector(0, 0, HeadZ))) / 100.f;
		if (UPointLightComponent* L = Fill->PointLightComponent) L->SetIntensity(WantLux * Metres * Metres);
	}
	float Fov = bFar || bMid ? 50.f : bFace ? 55.f : 40.f;
	FRotator Aim = (Look - From).Rotation();
	if (bPax)
	{
		// the person and the whole terminal with its curved roof (owner 12-02 evening): the angles of the person (feet
		// to the top of the head; the face shot chin up) and of the terminal (both ends, the roof's top) from the
		// camera, the aim at their middle and the field of view wide enough for all of them, a margin round them
		const FVector Fw = FVector(Aim.Vector().X, Aim.Vector().Y, 0.f).GetSafeNormal(), Rt(-Fw.Y, Fw.X, 0.f);
		TArray<FVector, TInlineAllocator<6>> Pts;
		Pts.Add(Spot + FVector(0, 0, HeadZ + 15.f)); Pts.Add(TermTop);
		Pts.Add(bFace ? Spot + FVector(0, 0, HeadZ - 30.f) : Spot);
		if (!bFace) { Pts.Add(TermL); Pts.Add(TermR); }
		float H0 = 1e3f, H1 = -1e3f, V0 = 1e3f, V1 = -1e3f;
		for (const FVector& Pt : Pts)
		{
			const FVector D = Pt - From;
			const float Ahead = FMath::Max(float(FVector::DotProduct(D, Fw)), 1.f), Side = float(FVector::DotProduct(D, Rt));
			const float Ah = FMath::RadiansToDegrees(FMath::Atan2(Side, Ahead));
			const float Av = FMath::RadiansToDegrees(FMath::Atan2(float(D.Z), FMath::Sqrt(Ahead * Ahead + Side * Side)));
			H0 = FMath::Min(H0, Ah); H1 = FMath::Max(H1, Ah); V0 = FMath::Min(V0, Av); V1 = FMath::Max(V1, Av);
		}
		Aim = FRotator((V0 + V1) * 0.5f, Fw.Rotation().Yaw + (H0 + H1) * 0.5f, 0.f);
		const float VHalf = FMath::DegreesToRadians((V1 - V0) * 0.5f * 1.12f);
		const float FromV = 2.f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(VHalf) * 16.f / 9.f));
		Fov = FMath::Clamp(FMath::Max3(Fov, FromV, (H1 - H0) * 1.08f), 30.f, 100.f);
		static int32 Said = -1;
		const int32 Key = I * 4 + (bFar ? 3 : bMid ? 2 : bFace ? 1 : 0);
		if (Said != Key) { Said = Key; ADP_LOG(TEXT("PhotoTour: %s framed with the terminal: pitch %.1f, field of view %.0f"), *Name, Aim.Pitch, Fov); }
	}
	Cam->SetActorLocationAndRotation(From, Aim);
	Cam->GetCameraComponent()->SetFieldOfView(Fov);   // (40: 2.4 m of height at 6 m - the tallest, 1.95 m, whole)
	static int32 Taken = -1;
	const int32 Pic = In < FullAt ? -1 : I * 4 + (In >= FarAt ? 3 : In >= MidAt ? 2 : In >= FaceAt ? 1 : 0);
	static const TCHAR* const Kind[] = {TEXT("_full"), TEXT("_face"), TEXT("_medium"), TEXT("_far")};
	if (Pic >= 0 && Pic != Taken) { Taken = Pic; Shoot(Name + Kind[Pic % 4]); }
}

#pragma endregion
