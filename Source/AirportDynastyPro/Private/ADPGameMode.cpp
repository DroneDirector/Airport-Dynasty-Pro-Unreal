// Sets up the terminal test when play starts: sun, sky, fog, the grey-box terminal, the crowd test and
// the player standing at the plan's spawn point.
#include "ADPGameMode.h"
class UWorld; namespace ADPBilingual { void Apply(UWorld* W); }
#include "HAL/IConsoleManager.h"
#include "SiteTrees.h"
#include "Flags.h"
#include "SimTraffic.h"
#include "Site.h"
#include "Pets.h"
#include "ADPLog.h"
#include "Containers/Ticker.h"
#include "Escalators.h"
#include "JetwayRigs.h"
#include "GroundDecals.h"
#include "AirfieldLights.h"
#include "GroundQuality.h"
#include "Adverts.h"
#include "BaggageBelts.h"
#include "TerminalLift.h"
#include "RollerDoor.h"
#include "Misc/PackageName.h"
#include "SunClock.h"
#include "ADPWalker.h"
#include "UI/ADPHUD.h"
#include "TerminalBuilder.h"
#include "TerminalDoors.h"
#include "TerminalFittings.h"
#include "TerminalLifts.h"
#include "TerminalJetways.h"
#include "TerminalScreens.h"
#include "TerminalCrowd.h"
#include "TerminalCctv.h"
#include "Airfield.h"
#include "GrassField.h"
#include "AirTraffic.h"
#include "Globe.h"
#include "PhotoTour.h"
#include "BabylonModel.h"
#include "LightMasts.h"
#include "WindSocks.h"
#include "Puddles.h"
#include "Offices.h"
#include "FireStation.h"
#include "TownBuildings.h"
#include "ParkedAircraft.h"
#include "GateSigns.h"
#include "Effects.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "RoadSigns.h"
#include "SoffitLights.h"
#include "StreetLights.h"
#include "TowerADC.h"
#include "Hangar.h"
#include "RoadNetwork.h"
#include "LandCorridor.h"
#include "TerminalProps.h"
#include "Misc/Paths.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"

#pragma region Setup

AADPGameMode::AADPGameMode()
{
	DefaultPawnClass = AADPWalker::StaticClass();
	HUDClass = AADPHUD::StaticClass();
}

void AADPGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	ADPSite::Begin(Options);   // (which airport: Iceland or Chablais - Site.h)
	UWorld* W = GetWorld();
	if (!W) return;

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (!UGameplayStatics::GetActorOfClass(W, ADirectionalLight::StaticClass())) SpawnSkyAndLight();

	// the terminal is the Babylon edition's own model when it has been imported (Content/Babylon/Terminal, placed in
	// the map): then Unreal's stand-in pieces and moving aircraft step aside, and the airfield keeps only what lies
	// beyond the model's own site
	// (asked of the asset registry, not the disk: in a release build the model is inside the game's pak files)
	// (the true-Unreal terminal, /Game/Terminal, since 2026-11-14; the Babylon-exported set only in the editor, to compare)
	const bool bBabylon = FPackageName::DoesPackageExist(TEXT("/Game/Terminal/Meshes/terminal_mesh_0")) || FPackageName::DoesPackageExist(TEXT("/Game/Babylon/Terminal/terminal/StaticMeshes/terminal_mesh_0"));
	FTerminalPlan Plan;
	if (!Plan.Load()) return;
	{
		// the Babylon model, placed as it is
		if (bBabylon)
			if (ABabylonModel* Model = W->SpawnActor<ABabylonModel>(FVector::ZeroVector, FRotator::ZeroRotator, P))
			{
				Model->Place(TEXT("Terminal"));
				ADPBilingual::Apply(W);   // (French first, English under it at a French-speaking site: to-do 170)
			}
		// the works of the model's own revolving doors: the passengers (and you) ride round in their compartments
		if (bBabylon) if (ATerminalDoors* Doors = W->SpawnActor<ATerminalDoors>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Doors->BuildRevolving(Plan);
		// the new gates' signs (16 gates, 2026-11-17): today's are in the model
		if (bBabylon && !FParse::Param(FCommandLine::Get(), TEXT("NoGateSigns"))) ADPGateSigns::Place(W, Plan);   // (-NoGateSigns: test)
		// his jetways, rebuilt for the stands 12 m out (owner, 2026-11-13), as their own model in the terminal's place
		if (bBabylon && FPackageName::DoesPackageExist(TEXT("/Game/Babylon/Jetways/jetways/StaticMeshes/jetways_mesh_0")))
			if (ABabylonModel* Jw = W->SpawnActor<ABabylonModel>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Jw->Place(TEXT("Jetways"));
			// the old offices' things in the terminal's offices (yours with your pet, as chosen in the game)
			{ FString Pet = TEXT("dog"); GConfig->GetString(TEXT("ADP.Office"), TEXT("Pet"), Pet, GGameUserSettingsIni); ADPOffices::Place(W, Pet); }
			// the airport fire station, its training tower and its two crash tenders (FireStation.h)
			ADPFireStation::Place(W);
		if (!bBabylon)
		{
			if (ATerminalBuilder* Terminal = W->SpawnActor<ATerminalBuilder>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Terminal->Build();
			if (ATerminalDoors* Doors = W->SpawnActor<ATerminalDoors>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Doors->Build(Plan);
			if (ATerminalFittings* Fittings = W->SpawnActor<ATerminalFittings>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Fittings->Build(Plan);
			if (ATerminalLifts* Lifts = W->SpawnActor<ATerminalLifts>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Lifts->Build(Plan);
			if (ATerminalJetways* Jetways = W->SpawnActor<ATerminalJetways>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Jetways->Build(Plan);
			if (ATerminalScreens* Screens = W->SpawnActor<ATerminalScreens>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Screens->Build(Plan);
		}
		// the terminal's placed props from data: the self check-in kiosk... (TerminalProps.h)
		if (ATerminalProps* Props = W->SpawnActor<ATerminalProps>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Props->Build();
		// the LED advert screens on the terminal's walls (Adverts.h)
		if (AAdverts* Ads = W->SpawnActor<AAdverts>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Ads->Build(Plan);
		// the terminal's 96 CCTV cameras on their walls, and the one feed the CCTV app watches (TerminalCctv.h)
		if (ATerminalCctv* Cctv = W->SpawnActor<ATerminalCctv>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Cctv->Build(Plan);
		// the control tower (ADC) at site A, west of the pier: walked into, its lift, doors and desk flap moving
		if (!FParse::Param(FCommandLine::Get(), TEXT("NoTower")))   // (-NoTower: test)
		if (ATowerADC* Tower = W->SpawnActor<ATowerADC>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Tower->Build();
		// the apron light masts, one in front of each gate and two in front of each hangar
		if (ALightMasts* MastsA = W->SpawnActor<ALightMasts>(FVector::ZeroVector, FRotator::ZeroRotator, P)) MastsA->Build();
		// the light under the terminal's wave roof: the sky's by day, its downlights' by night
		if (ASoffitLights* Soffit = W->SpawnActor<ASoffitLights>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Soffit->Build();
		// a windsock near each runway end, turning into the wind
		if (AWindSocks* Socks = W->SpawnActor<AWindSocks>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Socks->Build();
		// the airfield round the terminal, and its traffic
		if (AAirfield* Field = W->SpawnActor<AAirfield>(FVector::ZeroVector, FRotator::ZeroRotator, P); Field && Field->Build(bBabylon))
		{
			// the hangars on the hangar apron, each on its own lead-in line (Data/airfield.json "hangars")
			if (!FParse::Param(FCommandLine::Get(), TEXT("NoHangars")))   // (-NoHangars: measuring, to-do 149)
			for (const FAirfieldData::FHangarSite& H : Field->Data().Hangars)
				if (AHangar* Hg = W->SpawnActor<AHangar>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Hg->Build(H.Size, H.X, H.Y, H.bOpen);
			// his A320 on the terminal's stands, nose tyres on their stop bars (ParkedAircraft.h)
			if (bBabylon) { if (ADPParked::TrafficTestCount() > 0) ADPParked::Place(W, Field->Data()); ADPParked::StartLive(W, Field->Data()); ASimTraffic::Start(W, Field->Data()); }   // (owner 2026-11-21: no static aircraft - only the game's own: yours, leased, other airlines' - ParkedAircraft's StartLive; the static fill only for the -TrafficTest stress test)   // (the simulation's own once a career runs, parked and moving: to-do 191)
			// the traffic stress test only (-TrafficTest=N): every stand full, the rest moving (to-do 74)
			if (bBabylon && ADPParked::TrafficTestCount() > 0) ADPParked::TrafficTest(W, Field->Data(), ADPParked::TrafficTestCount());
			// marks on the paving: stand stains, touchdown rubber, apron patches (GroundDecals.h)
			if (AGroundDecals* GD = W->SpawnActor<AGroundDecals>()) GD->Place(Field->Data());
			// the taxiway lights: blue edges, green centrelines (AirfieldLights.h)
			if (AAirfieldLights* AL = W->SpawnActor<AAirfieldLights>()) AL->Place(Field->Data());
			ADPEffects::Apply(W);   // (Settings > Effects: each one on or off, and its quality)
			ADPGroundQuality::Apply(W);   // (the "Airport ground" setting, GroundQuality.h)
			// the road network (forecourt, the road to town, the town's streets), the town's buildings on the land the roads
			// shaped, our own land along the roads, and the posts and signs set down on it: built later, one road a frame,
			// when you first go into the 3D world (or behind a new career's loading screen) - the title screen used to wait
			// 40 s for all of it (ADPLateWorld in ADPGameMode.h; owner, 2026-11-15)
			ADPLateWorld::Prepare(W);
			{
				FTimerHandle Th;
				W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([W]()
				{
					// your pet, lying in its bed in your office (Pets.h)
					ADPPets::PlaceHome(W);
					// the escalators in the new escalator room (Escalators.h): their foot at the Grand Hall's side, rising
					// west to the Floor 2 landing (their top combs on its edge, x 16 since 2026-11-21: Security v3 moved them 5 m
					// west, the landing 5 m shorter), the pair in the guardrail's gap
					if (FPackageName::DoesPackageExist(TEXT("/Game/Escalator/SM_EscStep")) && !FParse::Param(FCommandLine::Get(), TEXT("NoEscalators")))
					{
						FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
						const float Foot = 16.f + AEscalatorPair::LengthAlong();
						// two pairs (owner 2026-11-16: the pair copied beside itself with 50 cm between them): each pair 3.22 m
						// across its outsides (two escalators 1.60 m wide, 1.62 m centre to centre), so the second pair's
						// origin is 3.72 m along; all four centred on the landing (plan z 15 = Unreal y -15)
						for (const float Y : { -12.33f, -16.05f })
							if (AEscalatorPair* E = W->SpawnActor<AEscalatorPair>(FVector(Foot * 100.f, Y * 100.f, 1.2f), FRotator(0.f, -90.f, 0.f), Sp)) E->Build();
						// the arrivals escalators (to-do 72): at the claim hall's west end, their foot at plan z 37.46, rising north
						// 6 m to the Floor 2 landing at the gate walkway's doorway; ends past the combs a third as long
						if (AEscalatorPair* E = W->SpawnActor<AEscalatorPair>(FVector(-78.8f * 100.f, -37.46f * 100.f, 1.2f), FRotator::ZeroRotator, Sp)) { E->Build(0.5f, true); E->AddFixedStair(-75.1f, 38.36f, 0.38f, 0.2f, 30); }   // (and the stair beside them: Art/TerminalAnnex/make_arrivals_wing.py's x -76.1..-74.1, 30 steps up to the landing)
						// the arrivals lift in its glass shaft beside them, its door on the west side
						// the baggage claim's belts and the conveyors that feed them (BaggageBelts.h)
						if (ABaggageBelts* Bb = W->SpawnActor<ABaggageBelts>(FVector::ZeroVector, FRotator::ZeroRotator, Sp)) Bb->Build();
						if (ATerminalLift* La = W->SpawnActor<ATerminalLift>(FVector::ZeroVector, FRotator::ZeroRotator, Sp)) La->Build(-71.0f, -68.6f, 49.6f, 51.8f, 50.15f, 51.35f);
						// the staff lift up to the offices (TerminalLift.h): its car in the shaft in the staff entrance hall
						if (ATerminalLift* Lf = W->SpawnActor<ATerminalLift>(FVector::ZeroVector, FRotator::ZeroRotator, Sp)) Lf->Build(152.6f, 155.6f, 47.8f, 51.2f, 48.9f, 50.1f);
						// the gap rooms' lifts (to-do 405 B1): two per room in the shafts of Art/TerminalAnnex/make_gap_stairs.py -
						// N1-N5 side by side at the corridor wall's east corner, doors to the room (north); N7 along its east wall,
						// doors to the stair (west). Same lift as the staff lift, turned and placed (ATerminalLift::Place).
						{
							const float GapX1[5] = {-153.23f, -72.68f, 7.87f, 88.42f, 168.97f};
							auto GapLift = [&](float X, float Z, float Yaw, float D)
							{
								if (ATerminalLift* G = W->SpawnActor<ATerminalLift>(FVector::ZeroVector, FRotator::ZeroRotator, Sp))
								{ G->Place(X, Z, Yaw, 0.022f, 6.01f); G->Build(-D / 2.f + 0.305f, D / 2.f - 0.16f, -1.14f, 1.14f, -0.5f, 0.5f); }
							};
							for (float X1 : GapX1) { GapLift(X1 - 4.3f, 69.8f, 90.f, 2.8f); GapLift(X1 - 1.5f, 69.8f, 90.f, 2.8f); }
							GapLift(335.12f - 1.5f, 69.7f, 0.f, 2.6f); GapLift(335.12f - 1.5f, 72.5f, 0.f, 2.6f);
							// to-do 406 C1: the crew section's two lifts (F1 crew core -> the F2 staff lobby, doors south onto the core;
							// Art/CrewArea/crew_geom.py LIFT_CARS, their shaft is the crew_lifts piece)
							GapLift(-237.6f, 50.3f, -90.f, 2.8f); GapLift(-234.8f, 50.3f, -90.f, 2.8f);
						}
						// the roller doors (owner 2026-11-21, Departure-Baggage-v2): the departure baggage block's 8 m door onto the
						// baggage hall, and ramp services 13's two 4 m doors (the departures vehicle passage) - RollerDoor.h
						if (!FParse::Param(FCommandLine::Get(), TEXT("NoRollerDoors")))
						{
							ARollerDoor::Place(W, TEXT("BAG-BLOCK"), 127.9f, 135.7f, 51.78f, 4.f);
							ARollerDoor::Place(W, TEXT("RAMP-13-HALL"), 267.4f, 271.4f, 68.22f, 4.f);
							ARollerDoor::Place(W, TEXT("RAMP-13-APRON"), 267.4f, 271.4f, 81.72f, 4.f);
						}
					}
					AJetwayRigs::Get(W);   // (his jetways rigged to move, JetwayRigs.h)
				}), 1.0f, false);
			}
			if (!bBabylon)
				if (AAirTraffic* Traffic = W->SpawnActor<AAirTraffic>(FVector::ZeroVector, FRotator::ZeroRotator, P))
					Traffic->Start(Field->Data());
			// the globe round the airport
			if (AGlobe* Globe = W->SpawnActor<AGlobe>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Globe->Build(Field->Data());
			// the grass on the airfield and the lawns: real blades, from your feet to the far edge of the field
			if (!FParse::Param(FCommandLine::Get(), TEXT("NoGrass")))   // (-NoGrass: measuring, to-do 149)
			if (AGrassField* Grass = W->SpawnActor<AGrassField>(FVector::ZeroVector, FRotator::ZeroRotator, P))
			{ const auto& B = Field->Data().Boundary; Grass->Start(B.X0, B.Y0, B.X1, B.Y1); }
			// the real sun over the airport, for the date and the time of day
			// the puddles and wet ground (the ground's own material, one global wetness: Tools/set_puddles.py)
			W->SpawnActor<APuddles>(FVector::ZeroVector, FRotator::ZeroRotator, P);
			if (ASunClock* Sun = W->SpawnActor<ASunClock>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Sun->Setup(Field->Data().Lat, Field->Data().Lon, Field->Data().Heading);
		}
		// the passengers are switched off for now (owner, 2026-11-09); -Crowd brings them back
		if (FParse::Param(FCommandLine::Get(), TEXT("Crowd")))
			if (ATerminalCrowd* Crowd = W->SpawnActor<ATerminalCrowd>(FVector::ZeroVector, FRotator::ZeroRotator, P))
				Crowd->Start(Plan, CrowdSize);
		// photo mode, for screenshots of the airport
		if (FParse::Param(FCommandLine::Get(), TEXT("PhotoTour"))) W->SpawnActor<APhotoTour>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		if (!UGameplayStatics::GetActorOfClass(W, APlayerStart::StaticClass()))
			W->SpawnActor<APlayerStart>(FTerminalPlan::ToWorld(Plan.Spawn.X, 1.0f, Plan.Spawn.Z), FRotator(0, -90.f, 0), P); // facing airside
	}
}

#pragma endregion

#pragma region Sky and light

void AADPGameMode::SpawnSkyAndLight()
{
	UWorld* W = GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(FVector(0, 0, 5000), FRotator(-35.f, 40.f, 0), P))
	{
		Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			L->SetAtmosphereSunLight(true);
			L->SetIntensity(10.f);
		}
	}
	W->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, P);

	FTransform At(FVector(0, 0, 1000));
	if (ASkyLight* Sky = W->SpawnActorDeferred<ASkyLight>(ASkyLight::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Sky->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		Sky->FinishSpawning(At);
		// (after the spawn, through its setter: the flag alone, set on a component already registered, left its render proxy
		// without the sky - the sky light gave no light at all until 2026-11-23)
		Sky->GetLightComponent()->SetRealTimeCapture(true);
		// (to-do 195: the sky light's real-time capture redrew the sky and its clouds into the lighting every frame - spread
		// over several frames instead; the sky changes slowly, so it looks the same and the clouds cost less)
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SkyLight.RealTimeReflectionCapture.TimeSlice"))) V->Set(1, ECVF_SetByGameSetting);
	}
	W->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	// the weather: volumetric clouds over the airport (the shared world's real weather drives them later)
	if (!FParse::Param(FCommandLine::Get(), TEXT("NoClouds")))   // (-NoClouds: measuring their cost, to-do 149)
		W->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, P);

	if (APostProcessVolume* PP = W->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, P))
	{
		PP->bUnbound = true;
		PP->Settings.bOverride_AutoExposureMinBrightness = true;
		PP->Settings.AutoExposureMinBrightness = -1.f;   // (the night's; by day SunClock.cpp lets it go lower: a shaded valley at dusk)
		PP->Settings.bOverride_AutoExposureMaxBrightness = true;
		PP->Settings.AutoExposureMaxBrightness = 12.f;
		// the darkest shadows lifted a little, nothing brighter touched (owner, 2026-11-11: nowhere pitch black; there is
		// always some light from the sky or the moon): only the deepest tones get a small lift (LightMasts tints it cool
		// by night)
		PP->Settings.bOverride_ColorCorrectionShadowsMax = true;
		PP->Settings.ColorCorrectionShadowsMax = 0.05f;
		PP->Settings.bOverride_ColorOffsetShadows = true;
		PP->Settings.ColorOffsetShadows = FVector4(0.f, 0.f, 0.f, 0.0045f);
	}
}

#pragma endregion


// ---- the world's late part: roads, town, land along the roads (see InitGame) ----
namespace ADPLateWorld
{
	static TWeakObjectPtr<UWorld> World;
	static TWeakObjectPtr<ARoadNetwork> Roads;
	static bool bGo = false, bDone = false;
	static int32 Stage = 0;
	static FTSTicker::FDelegateHandle Tick;

	void Prepare(UWorld* W)
	{
		World = W; bGo = false; bDone = false; Stage = 0;
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ARoadNetwork* R = W->SpawnActor<ARoadNetwork>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		Roads = R;
		if (R) R->Build();
		// (built when New game, Continue or Load game opens the loading screen, or when you first go into the 3D world;
		// test runs, the photo tour and -LateWorldNow straight away: they show the world from the start)
		const TCHAR* C = FCommandLine::Get();
		if ((FParse::Param(C, TEXT("UIShot")) && !FParse::Param(C, TEXT("UIContinueShots"))) || FParse::Param(C, TEXT("PhotoTour")) || FParse::Param(C, TEXT("LateWorldNow"))) Go();
	}

	void Go()
	{
		if (bGo || bDone) return;
		bGo = true;
		ADP_LOG(TEXT("World: building the roads, the town and the land along the roads"));
		Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			UWorld* W = World.Get();
			if (!W) { bDone = true; return false; }
			switch (Stage)
			{
			case 0: if (!Roads.IsValid() || Roads->BuildSome(0.25)) Stage = 1; return true;   // (saved roads: many a frame; a road built from scratch: one)
			case 1: ADPTown::Place(W); Stage = 2; return true;
			case 2:
			{
				FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (ALandCorridor* Land = W->SpawnActor<ALandCorridor>(FVector::ZeroVector, FRotator::ZeroRotator, P)) Land->Build();
				Stage = 3; return true;
			}
			case 3:
			{
				// the real trees round the airport (to-do 200: from the surface model and the 10 cm photo; another site only)
				FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				W->SpawnActor<ASiteTrees>(FVector::ZeroVector, FRotator::ZeroRotator, P);
				AFlags::Place(W);   // (the Swiss flags, real cloth in the real wind: to-do 168)
				Stage = 4; return true;   // (and a frame for the land's collision)
			}
			default:
				for (TActorIterator<AStreetLights> It(W); It; ++It) It->Resettle();
				for (TActorIterator<ARoadSigns> It(W); It; ++It) It->Resettle();
				bDone = true;
				ADP_LOG(TEXT("World: roads, town and land are in"));
				return false;
			}
		}), 0.f);
	}

	bool Done() { return bDone; }
	bool Started() { return bGo; }
	float Progress() { return bDone ? 1.f : Roads.IsValid() ? 0.9f * Roads->Progress() + 0.1f * Stage / 4.f : 1.f; }
	float RoadsProgress() { return bDone || Stage > 0 ? 1.f : Roads.IsValid() ? Roads->Progress() : 1.f; }
	float LandProgress() { return bDone ? 1.f : Stage / 4.f; }
}
