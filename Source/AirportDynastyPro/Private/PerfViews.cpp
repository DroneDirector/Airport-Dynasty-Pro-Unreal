// The fixed-views performance run (to-do 269): a text file, one step a line, so a new run needs no compile:
//   view <x> <height> <z> <yaw> <pitch>   the camera there, held (plan metres and degrees as in ADP-Perf.log)
//   fly <x> <height> <z> <yaw> <pitch> <seconds>   the camera moved there in that time, measured while it moves
//   cmd <console command>
//   hideui                 the interface and the engine's screen messages hidden (clean recordings and pictures)
//   wait <seconds>
//   day <of the year, 1-365; the summer day if not given>, hour <0-24>, weather <0 clear .. 2 broken, 3 overcast .. 7 snow>
//   measure <seconds> <name>              frame, game, render and graphics-card times into ADP.log ("Views: ...")
//   gpu                                   every pass of one frame into the log (ProfileGPU; not in the packaged game)
//   census                                instances in the distance field scene, by mesh
//   shot <name>
//   hmi <jetway> [tab]  /  hmi close      the jetway's screen used (its camera page: hmi 0 cam; g4: gate 4 jetway)
//   eat <MB>                              so much graphics memory taken and used every frame, as another program would
//   speed <career> <world>                the career's clock and the world's (1 1: as played)
//   follow <seconds> <name>               beside a walking passenger with most people around, clear of walls and people, measured
//   people <n> <seconds>                  waits until n people are about; if they don't come, the run ends there, as failed
//   look <metres, 0: the whole of it> <side, degrees from its front> <camera height over its foot> <name>   the nearest shown one of that
//                                         name, with a free line of sight, held; if there is none the next pictures are left out
//      names: a vehicle's ("Apron bus 1", spare, charging, broken, dirty, washed), its model's (PushbackTug), seated, person, person:apron (landside, hall,
//      upstairs), person@<name> (beside it), aboard@<name> (on or in it), mast, jetway, tower, an actor's, or a mesh's (its nearest instance)
//   rel <forward> <left> <up> <yaw, + left> <pitch> <name>   the camera in its frame (inside the bus), held
//   until <seconds> <name>                waits until it is there
//   flight takeoff|land|taxiout a320 [s]  a test A320 (HB-TOFF lined up / HB-LAND s seconds before touchdown / HB-TAXI on the
//                                         taxilane by a free stand, taxiing out to the holding point); SimTraffic::TestMove
//   flightwait <seconds> <reg> <phase>[|..]  waits until it is at that phase: taxi hold lineup roll climb away final rollout
//                                         vacate taxiin stand (SimTraffic::TestPhase)
//   shot4k <name>                         3840 x 2160 into Saved/Screenshots/run/<name>.png, left out if the subject was missing
//   talk / talkend                        a talk with the nearest person, by E as the player's
//   lives                                 what is true now, into the log
//   weather live                          the real weather again (hour live: the real time)
// The camera never stands in or goes through anything: a view in something solid is left out, a flight ends before it.
//   park / parkoff                        an A320 on every free narrow-body stand at the terminal, for a picture; away again
// (2026-11-28, the owner's whole visual test in one start, Tools/views/full-test-1128.txt:)
//   framegen on|off                       our own frame generation switched live (ADPFrameGen::SetActive); its state into the log
//   shots <file> / shotcam <name>         named camera shots (Tools/views/camera-shots-1128.txt: "<name> <any step line>"),
//                                         the named one run as the next step
//   jetway <gate> untildocked [s=60]      the script waits until that jetway is docked
//   jetway <gate> park|dock               the gate's jetway driven home quickly / to its aircraft at the real speed (JetwayRigs)
//   jetway <gate> cam wide|side|cab|cabin|console|gate [seconds]   a camera by the jetway (cab: in the bridge towards the gate; cabin: in the cab towards the aircraft door; console: at its screen)
//   jetway <gate> state / jetway beacons auto|on|flash     its state and beacons into the log / the beacons as usual,
//                                         held lit, or all flashing (JetwayRigs::BeaconForce, bBeaconTest)
//   board <gate> <n> [gap]                n passengers on free floor before the gate's jetway door, boarding at once (PaxFlow)
//   fire doors open|shut / fire lights on|off   the bay doors (their own motors) / every truck's blue lights and beams
//   fire drive / fire park                the first truck taken from its door, out along the UIDrive route at 30 km/h in its
//                                         chase view; stopped and left again (camera steps are left out while in it)
//   fire crew / fire out / firewait <s>    each truck's own crew member to its door (only unseen) / doors up, lights on, the
//                                         crews climb in and the trucks drive out in turn to the taxiway A hold, turn on the
//                                         taxiway and stand back on the forecourt / the steps held until all are back
//   hangar <plan x> open|shut [speed]     the hangar nearest that x, its doors sent; speed: how many times the real 10 min
//   coach town|terminal                   every coach sent to the town hub / back to its own stand (Coaches::SendOnRoute)
//   coach board <pax>                     every coach parked at the town hub takes a run of <pax> from the shelter (TownHub::TestTownRun)
//   coachwait <s> boarded                 until every test town run has boarded and left the hub
//   coach out <m> <gap> [pax]            every coach out on the way in, m short of its stand; pax: that many seated passengers
//                                         each (TownHub::TestFill) who get off at its stand and walk into the Grand Hall
//   coachwait <seconds> hub|home|near <m> waits until no coach is on its way / one is that near its stand
//   coachwait <seconds> unload           waits until the first test-filled coach to park has its first passenger off
//   coachdoor                            the camera beside that coach's front door, 2.5 m up, looking at the door
//   quit
// (2026-11-29, the voice test, Tools/views/voice-test.txt, bash Tools/voice_test.sh video|watch:)
//   pa boarding|final|gate|delay|bag|security [gate] [words]   one call now, worded from a real departure on the boards
//                                         (AADPHUD::TestCall; bag: words = where); pa late <gate>: the page by name for the
//                                         test's late ones there, who hear it and go (PaxFlow::TestPage)
//   late <gate> near|far                  a real waiting passenger of that gate's flight walks off to the nearest / farthest
//                                         shop, bar or food court, the PaxLate way, and waits there for the page
//   missed <gate> [understanding|self|furious]   the same, but the gate is closed when they come: the agent says so and they
//                                         answer that way (without a word: the three in turn)
//   say <calm|frustrated|angry|furious>[:n] <words>   the nearest (n-th nearest) shown person says it in that mood
//   chase <metres> <height> <name>        the camera behind them along their way (name late: the test's late passenger)
//   agents <n>                            n gate agents of yours on duty here now, hired if fewer (PaxGate sends them to the desks)
// (2026-11-29, the voice test's late aircraft at gate 4, owner: "Hollywood cinematic" - no shot longer than its action:)
//   flight land a320 <s> gate <n>         HB-LAND s seconds before touchdown, taxiing in to gate n's own stand (a parked one
//                                         there is hidden first); on blocks it counts as parked there: the jetway docks to it
//   flightwait ... near<m>                also done once the test aircraft is within m metres of its stand's stop
//   board <gate> <n> hold                 as board, but they wait (called, held) until boardgo
//   boardgo <gate> [gap s=3]              the gate's views-run passengers board, one every gap s, through the docked jetway
//   cheer <gate> <agent's words> | <cheer> | <cheer> ...   the gate's agent says it; that many waiting passengers nearest
//                                         the desk answer gladly right after, each a little later (CrewVoice Reply: lip sync)
//   gatewin <gate> [s]                    the camera inside the gate room behind its waiting passengers, looking out through
//                                         the window to the stand (the aircraft at it if there)
// (owner 11-29) no camera step cuts away from the one in the close-up while they still speak (held up to 15 s); talkcuts
//   cuts to the next speaker just before they speak (their reply made, the one before finished), never in the middle of a line.
// (2026-11-28, the airplane test, Tools/views/airplane-test.txt, bash Tools/airplane_test.sh video|photos:)
//   orbit <metres> <from> <to> <height> <seconds> <name>   the camera on a circle round it in its own heading frame (degrees
//                                         from its nose, + its right), swept from..to in that time and held there, following it
//                                         through turns, climbs and the test jump; height over its foot, g<m>: over the ground
//   sound record <name> / sound stop      the game's own sound mix to F:/ADP-Export/airplane-test/<name>.wav (-RecordAudio;
//                                         -RecordAudioDir=<dir>); a quit stops it and waits 5 s for the file
//   -ViewsNoShots                         shot4k keeps its holds but takes no picture (the video run)
//   flight takeoff|land waits up to 120 s for the runway to be free; flightwait phases high / turn: after the 10,000 ft jump
// Save points (owner 2026-11-28): "# ===== <tag> <name>" lines divide the file into sections (tag: 1, 5b, coaches, end).
//   -UIPerfViewsFrom=<tag or a word of the name, _ for a space> starts at that section (perf_views.sh --from <..>);
//   -UIPerfViewsResume starts at the one after the last finished, from Saved/Logs/Views-Progress.txt (--resume), which
//   is written each time a section ends ("finished <section>", "next <tag>"; "next end" once all are done).
//   What the later sections need is kept the simple way: the lines before the first section always run; of the skipped
//   sections only the setup lines are run, the last of each kind (cmd <var>, framegen, speed, day, hour, weather, eat,
//   shots, park/parkoff, jetway <gate> park|dock, jetway beacons, fire doors|lights, hangar <x>, coach), no cameras,
//   waits, measures, pictures, people, flights or fire drives. A last "coach terminal" is dropped (the coaches start on
//   their stands); a hangar door is sent at 60x so it stands as the full run leaves it.
// The player's own character (its body, clothes, shadow and anything attached) is hidden for the whole run, put back at
//   the end. Each step is named in ADP-Perf.log (---- lines), so a STALL there (-StallWatch) says which step it was in.
#include "PerfViews.h"
#include "ADPSpringCam.h"
#include "GroomComponent.h"
#include "PeopleLayers.h"
#include "RoadNetwork.h"
#include "MetaRoadActor.h"
#include "People.h"
#include "PaxAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "ADPLog.h"
#include "Containers/Ticker.h"
#include "Misc/FileHelper.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "InteractOutline.h"
#include "RHI.h"
#include "RenderCore.h"
#include "RenderTargetPool.h"
#include "RenderingThread.h"
#include "UnrealClient.h"
#include "ADPFrameGen.h"
#include "SunClock.h"
#include "PaxFlow.h"
#include "FireTruck.h"
#include "Hangar.h"
#include "Coaches.h"
#include "TownHub.h"
#include "CrewVoice.h"
#include "Sim/ADPStaff.h"
#include "GraphicsMemory.h"
#include "Sim/ADPSim.h"
#include "Kismet/GameplayStatics.h"
#include "JetwayHmi.h"
#include "UI/ADPHUD.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/UObjectIterator.h"
#include "UObject/StrongObjectPtr.h"
#include "BabylonModel.h"
#include "Airfield.h"
#include "ParkedAircraft.h"
#include "GSE.h"
#include "BusCharge.h"
#include "GlassRain.h"
#include "JetwayRigs.h"
#include "LightMasts.h"
#include "StaffPeople.h"
#include "TerminalPlan.h"
#include "TowerADC.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Sim/ADPBoards.h"
#include "Sim/ADPSimData.h"
#include "Globe.h"
#include "SimTraffic.h"
#include "Coaches.h"
#include "VehicleRiders.h"
#include "PerfLog.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Unseen.h"
#include "Tickable.h"
#include "Misc/App.h"
#include "AudioMixerBlueprintLibrary.h"
#include "HAL/FileManager.h"

namespace ADPPerfViewsInternal
{
	TArray<FString> Steps; int32 At = 0;
	bool bHeld = false; FVector Want = FVector::ZeroVector, From = FVector::ZeroVector; FRotator Rot = FRotator::ZeroRotator, RotFrom = FRotator::ZeroRotator;
	TMap<FString, FString> Shots; TWeakObjectPtr<AFireTruck> FireT; double FireEnterAt = 0.0, FireRouteAt = 0.0, FireExitAt = 0.0;
	// the turnout (fire crew / fire out / firewait): each truck's own crew member comes to its door, climbs in, and the trucks
	// drive out in turn to the taxiway A hold, turn on the taxiway and come back to the forecourt (FireTruckCrew.cpp)
	struct FFireGo { TWeakObjectPtr<AFireTruck> T; TWeakObjectPtr<AActor> Crew; int32 Stage = 0; FVector2D Bay = FVector2D::ZeroVector; double At = 0.0; FString Why; };
	TArray<FFireGo> FireGo; bool bFireGo = false; double FireGoAt = 0.0, FireWaitEnd = 0.0;
	TArray<FVector> CoachHome; int32 CoachMode = 0; float CoachNear = 0.f; double CoachEnd = 0.0;
	TArray<int32> CoachSend; TMap<int32, FString> CoachWhy; bool bCoachLed = false; bool bCoachSendTown = false; double CoachSendEnd = 0.0; int32 CoachSent = 0;   // (coaches waiting for their drivers before they are sent)
	int32 JetTries = 0;   // (a jetway step waiting for the passenger flow to know its gates - it is made by the step itself)
	double Until = 0.0, FlyStart = 0.0, FlyLen = 0.0; FString Name; TArray<float> Fr, Gp, Rn, Gm; uint64 Shown0 = 0, Made0 = 0; double MStart = 0.0;

	TArray<TStrongObjectPtr<UTextureRenderTarget2D>> Eaten;
	TArray<TWeakObjectPtr<ABabylonModel>> ForPicture;   // (park)

	// ---- save points: the sections ("# ===== <tag> <name>"), the one running written down as each ends
	FString CurSec;
	bool IsSec(const FString& L) { return L.TrimStart().StartsWith(TEXT("# =====")); }
	FString SecId(const FString& L) { FString T = L.TrimStartAndEnd(); T.RemoveFromStart(TEXT("#")); T.TrimStartInline(); while (T.RemoveFromStart(TEXT("="))) {} return T.TrimStartAndEnd(); }
	FString SecTag(const FString& Id) { FString F, R; return Id.Split(TEXT(" "), &F, &R) ? F : Id; }
	FString ProgressFile() { return FPaths::ProjectSavedDir() / TEXT("Logs/Views-Progress.txt"); }
	void Progress(const FString& Done, const FString& Next)
	{
		FFileHelper::SaveStringToFile(FString::Printf(TEXT("finished %s\nnext %s\nat %s\n"), *Done, *Next, *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S"))), *ProgressFile());
		ADP_LOG(TEXT("Views: section %s finished (next %s)"), *Done, *Next);
	}
	/** The kind of setup a line is (the last of each kind is kept from skipped sections); "" if it is no setup. */
	FString SetupKey(const FString& L)
	{
		FString K, A; if (!L.Split(TEXT(" "), &K, &A)) K = L;
		TArray<FString> V; A.ParseIntoArrayWS(V);
		if (K == TEXT("framegen") || K == TEXT("speed") || K == TEXT("day") || K == TEXT("hour") || K == TEXT("weather") || K == TEXT("eat")) return K;
		if (K == TEXT("park") || K == TEXT("parkoff")) return TEXT("park");
		if (K == TEXT("cmd") && V.Num()) return K + TEXT(" ") + V[0];
		if (K == TEXT("shots") && V.Num()) return K + TEXT(" ") + V[0];
		if (K == TEXT("jetway") && V.Num() && V[0] == TEXT("beacons")) return TEXT("jetway beacons");
		if (K == TEXT("jetway") && V.Num() > 1 && (V[1] == TEXT("park") || V[1] == TEXT("dock"))) return K + TEXT(" ") + V[0];
		if (K == TEXT("fire") && V.Num() && (V[0] == TEXT("doors") || V[0] == TEXT("lights"))) return K + TEXT(" ") + V[0];
		if (K == TEXT("hangar") && V.Num() > 1) return K + TEXT(" ") + V[0];
		if (K == TEXT("coach") && V.Num()) return K;
		return FString();
	}
	/** The steps from that section on, after the lines before the first section and the skipped sections' setup. */
	bool SkipTo(const FString& StartAt)
	{
		int32 First = INDEX_NONE, Go = INDEX_NONE;
		for (int32 i = 0; i < Steps.Num(); ++i) if (IsSec(Steps[i]))
		{
			if (First == INDEX_NONE) First = i;
			if (Go == INDEX_NONE && SecTag(SecId(Steps[i])).Equals(StartAt, ESearchCase::IgnoreCase)) Go = i;
		}
		if (Go == INDEX_NONE) for (int32 i = 0; i < Steps.Num(); ++i) if (IsSec(Steps[i]) && SecId(Steps[i]).Contains(StartAt)) { Go = i; break; }
		if (Go == INDEX_NONE) { ADP_ERROR(TEXT("Views: FAILED - no section \"%s\" in the steps"), *StartAt); return false; }
		TArray<FString> Keys, Lines;
		for (int32 i = First; i < Go; ++i)
		{
			const FString L = Steps[i].TrimStartAndEnd(), Ky = SetupKey(L);
			if (Ky.IsEmpty()) continue;
			const int32 Ix = Keys.Find(Ky);
			if (Ix == INDEX_NONE) { Keys.Add(Ky); Lines.Add(L); } else Lines[Ix] = L;
		}
		TArray<FString> Out; for (int32 i = 0; i < First; ++i) Out.Add(Steps[i]);
		int32 Kept = 0;
		for (int32 i = 0; i < Keys.Num(); ++i)
		{
			FString L = Lines[i];
			if (Keys[i] == TEXT("coach") && L.EndsWith(TEXT(" terminal"))) continue;   // (they start on their own stands)
			if (Keys[i].StartsWith(TEXT("hangar "))) { TArray<FString> V; L.ParseIntoArrayWS(V); L = FString::Printf(TEXT("hangar %s %s 60"), *V[1], *V[2]); }
			Out.Add(L); ++Kept; ADP_LOG(TEXT("Views: setup kept from the skipped sections: %s"), *L);
		}
		ADP_LOG(TEXT("Views: starting at section %s (%d setup steps of the skipped sections run first)"), *SecId(Steps[Go]), Kept);
		for (int32 i = Go; i < Steps.Num(); ++i) Out.Add(Steps[i]);
		Steps = MoveTemp(Out); return true;
	}

	// ---- the player's own character hidden for the run (body, clothes, its shadow, anything attached), put back at the end
	TWeakObjectPtr<APawn> ViewsMe; TMap<TWeakObjectPtr<UPrimitiveComponent>, uint8> ViewsMeWas;
	void HideMe(APlayerController* PC)
	{
		if (!ViewsMe.IsValid())
		{
			ACharacter* C = Cast<ACharacter>(PC->GetPawn()); if (!C) return;
			ViewsMe = C; ADP_LOG(TEXT("Views: the player's own %s hidden for the run"), *C->GetName());
		}
		TArray<AActor*> All; ViewsMe->GetAttachedActors(All, true, true); All.Add(ViewsMe.Get());
		for (AActor* A : All)
		{
			if (!A || (A == PC->GetPawn() && A != ViewsMe.Get())) continue;   // (never the vehicle it drives)
			TArray<UPrimitiveComponent*> Ps; A->GetComponents<UPrimitiveComponent>(Ps);
			for (UPrimitiveComponent* P : Ps)
			{
				if (!ViewsMeWas.Contains(P)) ViewsMeWas.Add(P, uint8(P->bHiddenInGame ? 1 : 0) | uint8(P->CastShadow ? 2 : 0));
				if (!P->bHiddenInGame) P->SetHiddenInGame(true);
				if (P->CastShadow) P->SetCastShadow(false);   // (hidden parts cast none either; some keep bCastHiddenShadow)
			}
		}
	}
	// (11-29: the views' own camera, set exactly where the shot wants it each frame - the player's camera hangs on a spring arm
	//  that shortens whenever somebody walks between it and the character, and that was the shake seen on screen)
	TWeakObjectPtr<ACameraActor> ViewCam; float FovDeg = 90.f; bool bFovSet = false;
	void ShowMe()
	{
		if (ACameraActor* C = ViewCam.Get())
		{
			if (UWorld* Wd = C->GetWorld()) if (APlayerController* PC = Wd->GetFirstPlayerController()) if (PC->GetPawn() && PC->GetViewTarget() == C) PC->SetViewTarget(PC->GetPawn());
			C->Destroy(); ViewCam.Reset(); ADP_LOG(TEXT("Views: the views' own camera handed back to the player's"));
		}
		AInteractOutline::bOn = true;
		for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, uint8>& E : ViewsMeWas) if (UPrimitiveComponent* P = E.Key.Get()) { P->SetHiddenInGame((E.Value & 1) != 0); P->SetCastShadow((E.Value & 2) != 0); }
		if (ViewsMe.IsValid()) ADP_LOG(TEXT("Views: the player's own character shown again (%d parts)"), ViewsMeWas.Num());
		ViewsMeWas.Reset(); ViewsMe.Reset();
	}
	bool bSoundRec = false; FString SoundName;   // (sound record: the game's own mix, -RecordAudio only)
	UWorld* ViewsWorld();
	FString SoundDir() { FString D; if (!FParse::Value(FCommandLine::Get(), TEXT("RecordAudioDir="), D)) D = TEXT("F:/ADP-Export/airplane-test"); return D; }
	void StopSound(UWorld* W)
	{
		if (!bSoundRec) return;
		bSoundRec = false; IFileManager::Get().MakeDirectory(*SoundDir(), true);
		UAudioMixerBlueprintLibrary::StopRecordingOutput(W, EAudioRecordingExportType::WavFile, SoundName, SoundDir(), nullptr, nullptr);
		ADP_LOG(TEXT("Views: SOUND RECORDING STOPS %s at unix ms %lld - written to %s/%s.wav"), *SoundName, (FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond, *SoundDir(), *SoundName);
	}
	/** The run's end, every way: the character back, the save point "end" if all was run. */
	void Finish(bool bAll) { if (bSoundRec) StopSound(ViewsWorld()); ShowMe(); if (bAll) Progress(CurSec.IsEmpty() ? FString(TEXT("all")) : CurSec, TEXT("end")); }

	UWorld* ViewsWorld()
	{
		if (GEngine) for (const FWorldContext& C : GEngine->GetWorldContexts()) if ((C.WorldType == EWorldType::Game || C.WorldType == EWorldType::PIE) && C.World()) return C.World();
		return nullptr;
	}
	// the people about and how fast each goes (looked at twice a second)
	TMap<TWeakObjectPtr<AActor>, FVector> Was; TMap<TWeakObjectPtr<AActor>, FVector> Going; double LookedAt = 0.0;
	ADPSpringCam::FState Arm; bool bCutNow = false;   // (bCutNow: the next Place is a real cut)
	// (the one spring-arm camera every tracking view goes through: follow, look, chase, face, orbit)
	TWeakObjectPtr<AActor> Subject; bool bFollow = false, bCut = false; float Stood = 0.f; int32 Need = 0; float Side = 35.f;
	/** The part of the airport the feet are looked at in (plan metres): landside, hall, apron, upstairs ("" anywhere). */
	FString Where;
	bool Here(const FVector& A)
	{
		const double Z = -A.Y / 100.0, H = A.Z / 100.0;
		return Where.IsEmpty() || (Where == TEXT("landside") ? Z < -5.0 : Where == TEXT("hall") ? Z > -3.0 && Z < 45.0 && H < 2.0 : Where == TEXT("apron") ? Z > 50.0 && H < 2.5 : H > 2.5 && Z > -3.0);
	}
	void LookAtPeople(UWorld* W)
	{
		const double Now = FPlatformTime::Seconds(), D = Now - LookedAt;
		if (D < 0.5) return;
		LookedAt = Now; Going.Reset(); TMap<TWeakObjectPtr<AActor>, FVector> Is;
		if (AADPPeople* P = AADPPeople::Get(W))
			for (const AADPPeople::FWho& Q : P->Everyone())
				if (AActor* A = Q.A.Get(); A && !A->IsHidden())
				{
					Is.Add(A, A->GetActorLocation());
					if (const FVector* L = Was.Find(A)) Going.Add(A, (A->GetActorLocation() - *L) / D); else Going.Add(A, FVector::ZeroVector);
				}
		if (!Where.IsEmpty())   // (the feet's views: the crew and whoever else walks, too)
			for (TObjectIterator<UPaxAnimInstance> It; It; ++It)
				if (const USkeletalMeshComponent* C = It->GetSkelMeshComponent(); C && C->GetWorld() == W)
					if (AActor* A = C->GetOwner(); A && !A->IsHidden() && !A->IsA<APawn>() && !(A->GetAttachParentActor() && A->GetAttachParentActor()->IsA<APawn>()) && !A->GetName().Contains(TEXT("_player_")) && !Is.Contains(A))
					{
						Is.Add(A, A->GetActorLocation());
						if (const FVector* L = Was.Find(A)) Going.Add(A, (A->GetActorLocation() - *L) / D); else Going.Add(A, FVector::ZeroVector);
					}
		Was = MoveTemp(Is);
		// (anybody outside with their feet under a road, a pavement or a car park: to-do 287)
		static double SunkAt = 0.0; if (Now - SunkAt < 2.0) return;
		SunkAt = Now;
		int32 Out = 0, Sunk = 0; FString Who;
		for (const auto& E : Was)
		{
			const AActor* A = E.Key.Get(); if (!A) continue;
			FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsSunk), true, A);
			for (int32 k = 0; k < 4; ++k)
			{
				if (!W->LineTraceSingleByChannel(H, E.Value + FVector(0, 0, 170.f), E.Value - FVector(0, 0, 20.f), ECC_Visibility, Q) || !H.GetActor()) break;
				if (!H.GetActor()->IsA<AMetaRoad>() && !H.GetActor()->IsA<ARoadNetwork>()) { Q.AddIgnoredActor(H.GetActor()); continue; }
				++Out; if (H.ImpactPoint.Z > E.Value.Z + 10.f) { ++Sunk; Who += FString::Printf(TEXT(" %s %.0f cm at %.1f %.1f"), *A->GetName(), H.ImpactPoint.Z - E.Value.Z, E.Value.X / 100.f, -E.Value.Y / 100.f); }
				break;
			}
		}
		if (Sunk) ADP_ERROR(TEXT("Views: %d of %d people on the roads are under them:%s"), Sunk, Out, *Who.Left(300));
		else if (Out) { static int32 Said = 0; if (Said++ % 15 == 0) ADP_LOG(TEXT("Views: %d people on the roads, pavements and crossings, all on top of them"), Out); }
	}
	int32 Around(const FVector& Spot, double R) { int32 N = 0; for (const auto& E : Was) if (FVector::Dist(E.Value, Spot) < R) ++N; return N; }
	bool Solid(UWorld* W, const FVector& Spot, const AActor* Me)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsCam), false, Me);
		return W->OverlapBlockingTestByChannel(Spot, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(22.f), Q) || Around(Spot - FVector(0, 0, 90.f), 70.0) > 0;
	}
	// ---- the ground under (or over) the camera: the camera is never in the mountain or under the ground
	// 0 not ground, 1 terrain (any height counts), 2 made ground (roads, the airfield's surfaces: only just above counts)
	int32 GroundKind(const AActor* A, const FVector& Spot)
	{
		if (!A) return 0;
		const FString C = A->GetClass()->GetName();
		if (C.Contains(TEXT("Cesium")) || C.Contains(TEXT("Landscape")) || C.Contains(TEXT("LandCorridor")) || C.Contains(TEXT("Terrain"))) return AGlobe::InAirfieldCut(Spot) ? 0 : 1;
		if (C.Contains(TEXT("Lights")) || C.Contains(TEXT("Signs")) || C.Contains(TEXT("Decals"))) return 0;
		return C == TEXT("Airfield") || C.Contains(TEXT("MetaRoad")) || C.Contains(TEXT("RoadNetwork")) ? 2 : 0;
	}
	struct FGroundAt { FVector2D Xy; double Z, T; FString What; };
	FGroundAt GroundSeen[8]; int32 GroundNext = 0;
	/** The top of the ground over the point's spot (world z; -1e30: none). Cached briefly for each-frame use. */
	double GroundTop(UWorld* W, const FVector& P, const AActor* Me, FString* What = nullptr, bool bCache = false)
	{
		const double Now = FPlatformTime::Seconds();
		if (bCache) for (const FGroundAt& G : GroundSeen) if (Now - G.T < 0.4 && FVector2D::Distance(G.Xy, FVector2D(P)) < 200.0) { if (What) *What = G.What; return G.Z; }
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsGround), true, Me);
		const FVector Top(P.X, P.Y, P.Z + 400000.0), Bot(P.X, P.Y, P.Z - 3000.0);
		FHitResult H; double Z = -1e30; FString Nm;
		for (int32 k = 0; k < 24 && W->LineTraceSingleByChannel(H, Top, Bot, ECC_Visibility, Q); ++k)
		{
			const AActor* A = H.GetActor(); const int32 Kind = GroundKind(A, H.ImpactPoint);
			if (Kind == 1 || (Kind == 2 && H.ImpactPoint.Z < P.Z + 300.0)) { Z = H.ImpactPoint.Z; Nm = A->GetName(); break; }
			if (Kind == 2 && H.GetComponent()) Q.AddIgnoredComponent(H.GetComponent());   // (a bridge over it)
			else if (A) Q.AddIgnoredActor(A);
			else break;
		}
		GroundSeen[GroundNext] = { FVector2D(P), Z, Now, Nm }; GroundNext = (GroundNext + 1) % UE_ARRAY_COUNT(GroundSeen);
		if (What) *What = Nm;
		return Z;
	}
	TSet<FString> Lifted;
	/** Lifts C to 1.5 m over the ground when it is lower (each correction logged once per label). True when lifted. */
	bool AboveGround(UWorld* W, FVector& C, const AActor* Me, const FString& Label, bool bCache = false)
	{
		FString What; const double G = GroundTop(W, C, Me, &What, bCache);
		if (G < -1e29 || C.Z >= G + 150.0) return false;
		if (!Lifted.Contains(Label))
		{
			Lifted.Add(Label);
			ADP_WARN(TEXT("Views: %s: camera at %.1f %.1f %.1f was %s %s (%.1f m) - lifted to 1.5 m over it"), *Label, C.X / 100.0, C.Z / 100.0, -C.Y / 100.0,
				C.Z < G ? TEXT("under") : TEXT("too near the top of"), *What, (G - C.Z) / 100.0);
		}
		C.Z = G + 150.0; return true;
	}
	// a flight's lift along its way (its samples lifted, filled in when it starts)
	double FlyLift[25] = {};
	void FlyPlan(UWorld* W, const AActor* Me, const FString& Label)
	{
		for (int32 i = 0; i < UE_ARRAY_COUNT(FlyLift); ++i)
		{
			const double T0 = double(i) / (UE_ARRAY_COUNT(FlyLift) - 1), T = T0 * T0 * (3.0 - 2.0 * T0);
			FVector C = FMath::Lerp(From, Want, T); const double Z0 = C.Z;
			AboveGround(W, C, Me, Label + TEXT(" (on the way)")); FlyLift[i] = C.Z - Z0;
		}
	}
	double FlyLiftAt(double T)
	{
		const double F = FMath::Clamp(T, 0.0, 1.0) * (UE_ARRAY_COUNT(FlyLift) - 1); const int32 I = FMath::Min(int32(F), int32(UE_ARRAY_COUNT(FlyLift)) - 2);
		return FMath::Lerp(FlyLift[I], FlyLift[I + 1], F - I);
	}
	bool NextSubject()
	{
		AActor* Best = nullptr; int32 Most = -1;
		// (passengers only - the follow shot went to ground crew or a firefighter, 11-30)
		for (const auto& E : Going) if (AActor* A = E.Key.Get()) if (A != Subject.Get() && E.Value.Size2D() > 30.0 && A->GetClass()->GetName().Contains(TEXT("passenger")) && Here(A->GetActorLocation())) { const int32 N = Around(A->GetActorLocation(), 2500.0); if (N > Most) { Most = N; Best = A; } }
		if (!Best) return false;
		Subject = Best; bCut = true;
		ADP_LOG(TEXT("Views: following %s at %.1f %.1f %.1f, %d people within 25 m"), *Best->GetName(), Best->GetActorLocation().X / 100.f, Best->GetActorLocation().Z / 100.f, -Best->GetActorLocation().Y / 100.f, Most);
		return true;
	}
	/** Beside and behind the one followed, the whole person in view: the first of a ring of places with a free line of sight. */
	bool FollowAt(UWorld* W, const AActor* Me, float Dt)
	{
		AActor* A = Subject.Get();
		const FVector* G = A ? Going.Find(A) : nullptr;
		if (!A || !G) { if (!NextSubject()) return false; A = Subject.Get(); G = Going.Find(A); if (!G) return false; }
		const bool bLow = !Where.IsEmpty();   // (the feet's views: close and low)
		if (bLow && (!Here(A->GetActorLocation()) || (G->Size2D() < 10.0 && (Stood += Dt) > 4.f))) { Stood = 0.f; if (NextSubject()) { A = Subject.Get(); G = Going.Find(A); if (!G) return true; } }
		else if (G->Size2D() >= 10.0) Stood = 0.f;
		const FVector Mid = A->GetActorLocation() + FVector(0, 0, bLow ? 38.f : 110.f), Fw = G->Size2D() > 30.0 ? G->GetSafeNormal2D() : A->GetActorRightVector().GetSafeNormal2D();
		// (the spring-arm camera: the aim glides, the side swings round only after it was blocked a while, the arm is pulled in
		//  before walls - 11-29: the ring of places it hopped between and snapped to was the "jumping like crazy")
		ADPSpringCam::FShot Sh; Sh.AimRaw = Mid;
		Sh.Offset = -Fw.RotateAngleAxis(Side, FVector::UpVector) * (bLow ? 230.0 : 480.0) + FVector(0, 0, bLow ? 12.0 : 70.0);
		for (const double T : { 0.0, -70.0, 40.0, -110.0, 100.0, -30.0, 150.0 }) Sh.Alts.Add(T);
		if (bCut) Arm.Reset();
		if (ADPSpringCam::Step(Arm, W, A, Me, Sh, Dt, Want, Rot)) bCutNow = true;
		bCut = false;
		return true;
	}
	// face (the voice test, 11-29): a close-up on a speaker's face, the talk camera's own picture (TalkCamera.cpp: 85 cm off the
	//  eyes, up to 20 degrees off the face, the head's top to the collarbones 68 % of the height), pushed in slowly
	struct FFaceShot { FVector Eye = FVector::ZeroVector; double Yaw = 0.0, Top = 0.0, Low = 0.0; };
	bool bFaceCam = false; double FaceCamT0 = 0.0, FaceCamSec = 6.0, FaceCamSide = 20.0, FaceCamDist = 85.0, FaceCamFrom = 0.0; FFaceShot FaceCamShot;
	TWeakObjectPtr<AActor> FaceCamWho; TArray<TWeakObjectPtr<AActor>> FacedSoFar; bool bFaceSkip = false;
	TWeakObjectPtr<const AActor> FaceListener;   // (a talk close-up: the one they speak to - the camera keeps to that side, the 180-degree rule)
	// drift: a slow pan or crane from where the camera is (plan metres and degrees, over seconds)
	bool bDriftCam = false; double DriftT0 = 0.0, DriftSec = 1.0; FVector DriftFrom = FVector::ZeroVector, DriftTo = FVector::ZeroVector; FRotator DriftRFrom = FRotator::ZeroRotator, DriftRTo = FRotator::ZeroRotator;
	// waitspeech / untilvoice: the next step waits for the line said, or for somebody to start one
	double SpeechWaitEnd = 0.0, SpeechWaitT = 0.0, SpeechWaitTail = 1.0; bool bSpeechWaitBusy = false; TWeakObjectPtr<AActor> SpeechWaitWho; bool bSpeechWaitAll = true;
	bool bVoiceFresh = false; double VoiceWaitEnd = 0.0, VoiceWaitSec = 0.0; int32 VoiceWaitMark = 0; FString VoiceWaitFor; TWeakObjectPtr<AActor> VoiceWho;
	// the camera cut (frame generation reads View.bCameraCut: no motion smeared across a jump)
	FVector CutLastAt = FVector::ZeroVector, CutLastRef = FVector::ZeroVector; FRotator CutLastRot = FRotator::ZeroRotator; bool bCutPlaced = false; bool bPeopleSoft = false;
	void Place(APlayerController* PC)
	{
		APawn* P = PC->GetPawn(); if (!P || !PC->PlayerCameraManager) return;
		if (ACharacter* Ch = Cast<ACharacter>(P)) { Ch->SetActorEnableCollision(false); if (Ch->GetCharacterMovement()) { Ch->GetCharacterMovement()->StopMovementImmediately(); Ch->GetCharacterMovement()->DisableMovement(); } }
		FVector W = Want; FRotator R = Rot;
		if (FlyLen > 0.0)
		{
			const double T0 = FMath::Clamp((FPlatformTime::Seconds() - FlyStart) / FlyLen, 0.0, 1.0), T = T0 * T0 * (3.0 - 2.0 * T0); W = FMath::Lerp(From, Want, T) + FVector(0, 0, FlyLiftAt(T0)); R = FMath::Lerp(RotFrom, Rot, (float)T);
			FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsCam), false, P);
			const FVector Ahead = W + (Want - From).GetSafeNormal() * 60.0;
			if (P->GetWorld()->SweepSingleByChannel(H, W, Ahead, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(22.f), Q) || Around(Ahead - FVector(0, 0, 90.f), 70.0) > 0)
			{
				if (H.bBlockingHit) ADP_LOG(TEXT("Views: the flight ends before %s"), H.GetActor() ? *H.GetActor()->GetName() : TEXT("something"));
				Want = W; Rot = R; FlyLen = 0.0;   // (it waits there)
			}
		}
		else AboveGround(P->GetWorld(), W, P, TEXT("held"), true);
		ACameraActor* VC = ViewCam.Get();
		if (!VC)
		{
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Sp.ObjectFlags |= RF_Transient;
			VC = P->GetWorld()->SpawnActor<ACameraActor>(W, R, Sp);
			if (VC) { VC->GetCameraComponent()->bConstrainAspectRatio = false; ViewCam = VC; ADP_LOG(TEXT("Views: own camera made - the shot is placed exactly, nothing on a spring arm moves it")); }
			else ADP_WARN(TEXT("Views: own camera could not be made - the player's camera is moved instead"));
		}
		AInteractOutline::bOn = false;   // (no white outlines on the people filmed)
		if (VC)
		{
			VC->SetActorLocationAndRotation(W, R, false, nullptr, ETeleportType::TeleportPhysics);
			const float Fv = bFovSet ? FovDeg : PC->PlayerCameraManager->DefaultFOV;
			if (FMath::Abs(VC->GetCameraComponent()->FieldOfView - Fv) > 0.01f) VC->GetCameraComponent()->SetFieldOfView(Fv);
			if (PC->GetViewTarget() != VC) PC->SetViewTarget(VC);
			P->SetActorLocation(W - FVector(0, 0, P->BaseEyeHeight), false, nullptr, ETeleportType::TeleportPhysics);   // (streaming and the people's "seen" checks go by the character)
		}
		else
		{
			const FVector D = W - PC->PlayerCameraManager->GetCameraLocation();
			P->SetActorLocation(P->GetActorLocation() + D, false, nullptr, ETeleportType::TeleportPhysics);
		}
		PC->SetControlRotation(R);
		// (a jump measured against the subject tracked: a camera gliding beside a fast aircraft is no jump)
		const FVector Ref = Arm.bLive ? Arm.Aim : FVector::ZeroVector;
		const bool bJump = bCutPlaced && (FVector::Dist(W - Ref, CutLastAt - CutLastRef) > 250.0 || FMath::Abs(FRotator::NormalizeAxis(R.Yaw - CutLastRot.Yaw)) > 25.f || FMath::Abs(FRotator::NormalizeAxis(R.Pitch - CutLastRot.Pitch)) > 20.f);
		// (11-29: any jerk without a cut is logged - what moved: the aim, the arm's length, the side)
		if (!bCutNow && !bJump && bCutPlaced)
		{
			const double Dt0 = FMath::Max(1e-3, double(FApp::GetDeltaTime())), Mv = FVector::Dist(W, CutLastAt), Turn = FMath::Abs(FRotator::NormalizeAxis(R.Yaw - CutLastRot.Yaw)) + FMath::Abs(FRotator::NormalizeAxis(R.Pitch - CutLastRot.Pitch));
			static double JerkLogT = 0.0; const double Nw = FPlatformTime::Seconds();
			if ((Mv / Dt0 > 600.0 || Turn / Dt0 > 90.0) && Nw - JerkLogT > 0.25)
			{
				JerkLogT = Nw;
				ADP_WARN(TEXT("Views: camera jerk %.0f cm and %.1f degrees in %.0f ms (aim moved %.0f cm, arm %.0f cm, side %.0f, blocked %.2f s, %s)"), Mv, Turn, Dt0 * 1000.0,
					Arm.bLive ? FVector::Dist(Ref, CutLastRef) : -1.0, Arm.Len, Arm.Alt, Arm.Blocked, bFaceCam ? TEXT("face") : bDriftCam ? TEXT("drift") : TEXT("follow, look, chase or orbit"));
			}
		}
		{
			static FVector LastStep = FVector::ZeroVector; static double ShakeSum = 0.0, FrSum = 0.0; static int32 ShakeN = 0; static double ShakeT = 0.0; static double ShakeMax = 0.0, DtMax = 0.0; static int32 Hitches = 0;
			static double TurnLast = 0.0, PitchLast = 0.0, TurnSum = 0.0, TurnMax = 0.0, OffMax = 0.0;
			// (measured on the camera really drawn last frame, not on the wish: 11-29 the wish was steady while the screen shook)
			static FVector DrawnLast = FVector::ZeroVector; const FVector Drawn = PC->PlayerCameraManager->GetCameraLocation();
			const FVector Step = Drawn - DrawnLast; DrawnLast = Drawn; OffMax = FMath::Max(OffMax, FVector::Dist(Drawn, CutLastAt));
			const double Ty = FRotator::NormalizeAxis(R.Yaw - CutLastRot.Yaw), Tp = FRotator::NormalizeAxis(R.Pitch - CutLastRot.Pitch);
			if (bCutPlaced && !bCutNow && !bJump) { const double Sk = (Step - LastStep).Size(), Df = FApp::GetDeltaTime(), Tk = FMath::Abs(Ty - TurnLast) + FMath::Abs(Tp - PitchLast); ShakeSum += Sk; ShakeMax = FMath::Max(ShakeMax, Sk); TurnSum += Tk; TurnMax = FMath::Max(TurnMax, Tk); FrSum += Df; DtMax = FMath::Max(DtMax, Df); if (ShakeN > 3 && Df > 1.7 * FrSum / (ShakeN + 1)) ++Hitches; ++ShakeN; }
			LastStep = (bCutNow || bJump) ? FVector::ZeroVector : Step; TurnLast = (bCutNow || bJump) ? 0.0 : Ty; PitchLast = (bCutNow || bJump) ? 0.0 : Tp;
			const double Nw = FPlatformTime::Seconds();
			if (Nw - ShakeT > 5.0 && ShakeN > 10)
			{
				ADP_LOG(TEXT("Views: camera steadiness (as drawn): %.1f cm of back-and-forth a frame (worst %.0f cm), turn %.2f degrees (worst %.1f), drawn off the shot by up to %.0f cm, %.0f fps, %d uneven frames (longest %.0f ms) (%s)"), ShakeSum / ShakeN, ShakeMax, TurnSum / ShakeN, TurnMax, OffMax, ShakeN / FMath::Max(FrSum, 1e-3), Hitches, DtMax * 1000.0, bFaceCam ? TEXT("face") : bDriftCam ? TEXT("drift") : TEXT("follow, look, chase or orbit"));
				ShakeT = Nw; ShakeSum = FrSum = ShakeMax = DtMax = TurnSum = TurnMax = OffMax = 0.0; ShakeN = Hitches = 0;
			}
		}
		if (bCutNow || bJump)
		{
			PC->PlayerCameraManager->SetGameCameraCutThisFrame();
			ADP_LOG(TEXT("Views: camera cut (%s) to %.1f %.1f %.1f"), bCutNow ? TEXT("a new view") : TEXT("a jump"), W.X / 100.0, W.Z / 100.0, -W.Y / 100.0);
		}
		bCutNow = false; CutLastAt = W; CutLastRef = Ref; CutLastRot = R; bCutPlaced = true;
	}
	FString Stat(TArray<float> V)
	{
		if (!V.Num()) return TEXT("-");
		V.Sort(); double S = 0; for (float f : V) S += f;
		return FString::Printf(TEXT("%.1f (1%% %.1f, worst %.1f)"), S / V.Num(), V[FMath::Min(V.Num() - 1, int32(V.Num() * 0.99f))], V.Last());
	}
	FString Mem()
	{
		FTextureMemoryStats M; RHIGetTextureMemoryStats(M);
		return FString::Printf(TEXT("textures %lld of %lld MB, %s"), (int64)(M.StreamingMemorySize / 1048576), (int64)(M.TexturePoolSize / 1048576), *ADPGraphicsMemory::Line());
	}
	void Report(const TCHAR* What)
	{
		int32 People = 0;
		People = Was.Num(); int32 Walking = 0; for (const auto& E : Going) if (E.Value.Size2D() > 30.0) ++Walking;
		const APlayerController* Pc = ViewsWorld() ? ViewsWorld()->GetFirstPlayerController() : nullptr;
		const int32 Close = Pc && Pc->PlayerCameraManager ? Around(Pc->PlayerCameraManager->GetCameraLocation(), 3000.0) : 0;
		uint64 S = 0, M = 0; ADPFrameGen::Counts(S, M); const double Sec = FMath::Max(0.1, FPlatformTime::Seconds() - MStart);
		ADP_LOG(TEXT("Views: %-46s frame %s | gpu %s | render %s | game %s | shown %.0f/s (%.0f made) | %d people, %d walking, %d within 30 m | graphics memory %s"), What, *Stat(Fr), *Stat(Gp), *Stat(Rn), *Stat(Gm), (S - Shown0) / Sec, (M - Made0) / Sec, People, Walking, Close, *Mem());
		ADP_LOG(TEXT("Views: layers: %s"), *ADPLayers::Counts());
	}
	void BeginMeasure(double Sec, const FString& N) { Name = N; Fr.Reset(); Gp.Reset(); Rn.Reset(); Gm.Reset(); MStart = FPlatformTime::Seconds(); Until = MStart + Sec; ADPFrameGen::Counts(Shown0, Made0); }

	// ---- the pictures' subjects (look, rel, until)
	struct FSub
	{
		TWeakObjectPtr<AActor> Who;                // (what it belongs to; none: a place only)
		FString Nm; FBox Box = FBox(ForceInit);    // (world)
		FVector Fw = FVector::ForwardVector, Stays = FVector::ZeroVector;
	};
	FSub Sub; bool bSub = false, bMissing = false, bRel = false, bFovLook = false;
	FVector RelAt = FVector::ZeroVector, LookOff = FVector::ZeroVector; FRotator RelRot = FRotator::ZeroRotator;
	FString Waits, Shot; int32 ShotAt = 0, TalkAt = 0; double NextLook = 0.0;
	FString FlightReg; TArray<FString> FlightWords; double FlightEnd = 0.0;   // (flightwait: the test aircraft, the phases waited for, the latest time)
	// orbit (the airplane test, 11-28): the camera on a circle round the subject in its own heading frame, swept from one side
	//  angle to another (degrees from its nose, + to its right) while it follows it - turns, climbs and the 10,000 ft jump too
	bool bOrbit = false, bOrbitGround = false; double OrbitDist = 0.0, OrbitFrom = 0.0, OrbitTo = 0.0, OrbitHigh = 0.0, OrbitSec = 0.0, OrbitT0 = 0.0;
	FVector OrbitLocal = FVector::ZeroVector; double OrbitFoot = 0.0;
	// chase (the voice test, 11-29): the camera behind a walking or running person, along their own way (KeepSub)
	bool bChase = false; double ChaseDist = 0.0, ChaseHigh = 0.0; FVector ChaseDir = FVector::ForwardVector;   // (its box's centre in its own frame; the foot below that centre)
	int32 JetWaitJi = INDEX_NONE; double JetWaitEnd = 0.0;   // (jetway <gate> untildocked [s]: the script goes on once it is docked)
	FString FlightRunway; double FlightRunwayEnd = 0.0;   // (flight takeoff|land: waits up to 120 s for the runway to be free - 11-28: HB-TOFF was refused
	                                                      //  because HB-TAXI was still below 100 ft, and every later step lost its subject)

	FBox PersonBox(const AActor* Pa) { const FVector Foot = Pa->GetActorLocation(); return FBox(Foot - FVector(38, 38, 0), Foot + FVector(38, 38, 182)); }
	void Bodies(UWorld* W, TArray<AActor*>& Out)
	{
		for (const auto& E : Was) if (AActor* Pa = E.Key.Get()) if (!Pa->IsHidden()) Out.AddUnique(Pa);
		if (AADPPeople* Pp = AADPPeople::Get(W)) for (const AADPPeople::FWho& Q : Pp->Everyone()) if (AActor* Pa = Q.A.Get()) if (!Pa->IsHidden()) Out.AddUnique(Pa);
		for (TObjectIterator<UPaxAnimInstance> It; It; ++It)   // (the crew too; never the player's own body)
		{
			const USkeletalMeshComponent* C = It->GetSkelMeshComponent();
			AActor* Pa = C && C->GetWorld() == W ? C->GetOwner() : nullptr;
			if (Pa && !Pa->IsHidden() && !Pa->IsA<APawn>() && !(Pa->GetAttachParentActor() && Pa->GetAttachParentActor()->IsA<APawn>())) Out.AddUnique(Pa);
		}
	}
	/** What of it is seen: the bounds of its shown, registered parts (hidden parts left out: a parked coach's hidden spare body is no subject). */
	FBox VisibleBox(const AActor* A)
	{
		FBox B(ForceInit);
		if (!A) return B;
		A->ForEachComponent<UPrimitiveComponent>(true, [&](const UPrimitiveComponent* C)
		{
			if (C && C->IsRegistered() && C->IsVisible() && !C->bHiddenInGame && C->Bounds.SphereRadius > 0.f) B += C->Bounds.GetBox();
		});
		return B;
	}
	bool FindSub(UWorld* W, const FString& N, const FVector& Close, FSub& Out)
	{
		if (N == TEXT("late"))   // (the voice test's late passenger - PaxFlow::TestLate)
		{
			APaxFlow* Pf = APaxFlow::Get(W); FString Nm; AActor* Pa = Pf ? Pf->TestLateActor(Nm) : nullptr;
			if (!Pa || Pa->IsHidden()) return false;
			Out = FSub(); Out.Who = Pa; Out.Nm = Nm; Out.Box = PersonBox(Pa); Out.Fw = Pa->GetActorRightVector().GetSafeNormal2D(); Out.Stays = Pa->GetActorLocation();
			return true;
		}
		double Best = 1e18; bool bFound = false;
		const auto Offer = [&](AActor* Who, const FString& Nm, const FBox& Box, const FVector& Fw, bool bBody = false)
		{
			if (!Box.IsValid || (Who && Who->IsHidden())) return;
			if (bFaceSkip && Who)   // (face: a new face each time, one of the crowd who can be given a line - say mood:face)
			{
				if (FacedSoFar.ContainsByPredicate([Who](const TWeakObjectPtr<AActor>& Fd) { return Fd.Get() == Who; })) return;
				AADPPeople* Cr = AADPPeople::Get(W);
				if (!Cr || Cr->IsHeld(Who) || !Cr->Everyone().ContainsByPredicate([Who](const AADPPeople::FWho& Q) { return Q.A.Get() == Who; })) return;
			}
			if (!bBody)   // (people stand on floors: the roof over the hall is not their ground - 11-29, person:hall and person:upstairs were never found)
			{ const double G = GroundTop(W, Box.GetCenter(), nullptr, nullptr, true); if (G > -1e29 && Box.Max.Z < G - 100.0) return; }   // (below the ground: nothing to see)
			const double D = FVector::DistSquared(Box.GetCenter(), Close); if (D >= Best) return;
			Best = D; bFound = true; Out = FSub(); Out.Who = Who; Out.Nm = Nm; Out.Box = Box; Out.Fw = Fw.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
			Out.Stays = Who ? Who->GetActorLocation() : Box.GetCenter();
		};
		const auto Person = [&](AActor* Pa) { Offer(Pa, Pa->GetName(), PersonBox(Pa), Pa->GetActorRightVector(), true); };
		FString Kind, Of;
		if (N.Split(TEXT("@"), &Kind, &Of))   // (somebody beside it, or on it)
		{
			FSub To; if (!FindSub(W, Of, Close, To)) return false;
			TArray<AActor*> Ps; Bodies(W, Ps);
			for (AActor* Pa : Ps)
			{
				const FVector Foot = Pa->GetActorLocation();
				const bool bIn = To.Box.IsInsideXY(Foot) && Foot.Z > To.Box.Min.Z + 15.f && Foot.Z < To.Box.Max.Z;
				if (Kind == TEXT("aboard") ? bIn : (!bIn && To.Box.ExpandBy(FVector(400, 400, 100)).IsInside(Foot))) Person(Pa);
			}
			return bFound;
		}
		if (N == TEXT("person") || N.StartsWith(TEXT("person:")))
		{
			const FString Before = Where; Where = N.Mid(7);
			TArray<AActor*> Ps; Bodies(W, Ps);
			for (AActor* Pa : Ps) if (Here(Pa->GetActorLocation())) Person(Pa);
			Where = Before;
			return bFound;
		}
		if (N == TEXT("seated"))
		{
			if (AADPPeople* Pp = AADPPeople::Get(W)) for (const AADPPeople::FWho& Q : Pp->Everyone()) if (AActor* Pa = Q.A.Get()) if (!Pa->IsHidden() && Pp->IsHeld(Pa)) Person(Pa);
			return bFound;
		}
		if (N == TEXT("mast"))
		{
			for (const FVector2D& S : ALightMasts::Spots()) { const FVector Foot = FTerminalPlan::ToWorld(S.X, 0.f, S.Y); Offer(nullptr, N, FBox(Foot - FVector(60, 60, 0), Foot + FVector(60, 60, 1500)), FVector(0, 1, 0)); }
			return bFound;
		}
		if (N == TEXT("jetway"))
		{
			if (const AJetwayRigs* J = AJetwayRigs::Get(W))
				for (int32 i = 0; i < J->Num(); ++i)
				{
					FVector Ro, Dr; if (!J->Frame(i, Ro, Dr)) continue;
					FBox Bj(ForceInit); Bj += Ro; Bj += Dr; Offer(nullptr, J->Name(i), Bj.ExpandBy(FVector(200, 200, 180)), Dr - Ro);
				}
			return bFound;
		}
		if (N == TEXT("tower"))
		{
			const FVector Foot = FTerminalPlan::ToWorld(ATowerADC::AtX, 0.f, ATowerADC::AtZ);
			Offer(nullptr, N, FBox(Foot - FVector(700, 700, 0), Foot + FVector(700, 700, (ATowerADC::CabY + 7.f) * 100.f)), FVector(0, 1, 0));
			return bFound;
		}
		const bool bState = N == TEXT("spare") || N == TEXT("broken") || N == TEXT("charging") || N == TEXT("dirty") || N == TEXT("washed");
		if (const AGSE* Gse = AGSE::Find(W))
			for (const AGSE::FTractor& T : Gse->Vehicles())
			{
				ABabylonModel* M = T.M.Get(); if (!M || M->IsHidden() || T.bAway) continue;
				float Dirt = -1.f; if (const FVehicleDirtState* Ds = T.Dirt.S.Get()) { Dirt = 0.f; for (const float Zn : Ds->Zone) Dirt += Zn / 12.f; }
				const bool bIs = N == TEXT("dirty") ? Dirt > 0.35f : N == TEXT("washed") ? Dirt >= 0.f && Dirt < 0.08f : N == TEXT("spare") ? T.bSpare : N == TEXT("broken") ? T.Brk != 0 : N == TEXT("charging") ? (T.Ch.IsValid() && T.Ch->Plug == FBusCharge::Inlet) : T.Name.Contains(N);
				if (bIs) Offer(M, T.Name, VisibleBox(M), M->GetActorForwardVector());
			}
		if (bFound || bState) return bFound;
		for (TActorIterator<ABabylonModel> It(W); It; ++It) if (!It->IsHidden() && !It->ModelName().EndsWith(TEXT("Cabin")) && (It->ModelName().Contains(N) || It->Tags.ContainsByPredicate([&](const FName& Tg) { return Tg.ToString().EndsWith(TEXT("/") + N); }))) Offer(*It, It->ModelName(), VisibleBox(*It), It->GetActorForwardVector());
		if (bFound) return true;
		for (TActorIterator<AActor> It(W); It; ++It) if (!It->IsHidden() && !It->IsA<APawn>() && (It->GetName().Contains(N) || It->GetClass()->GetName().Contains(N))) Offer(*It, It->GetName(), VisibleBox(*It), It->GetActorForwardVector());
		if (bFound) return true;
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			UStaticMeshComponent* C = *It; const UStaticMesh* Mesh = C->GetWorld() == W && C->IsRegistered() && C->IsVisible() ? C->GetStaticMesh().Get() : nullptr;
			if (!Mesh || !Mesh->GetName().Contains(N)) continue;
			if (const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(C))
			{
				const FBox One = Mesh->GetBoundingBox(); FTransform X;
				for (int32 i = 0; i < Many->GetInstanceCount(); ++i) if (Many->GetInstanceTransform(i, X, true) && X.GetScale3D().GetAbsMax() > 0.01) Offer(C->GetOwner(), Mesh->GetName(), One.TransformBy(X), X.GetUnitAxis(EAxis::X));
			}
			else Offer(C->GetOwner(), Mesh->GetName(), C->Bounds.GetBox(), C->GetForwardVector());
		}
		return bFound;
	}
	void SubLog(const FSub& S) { const FVector Mid = S.Box.GetCenter(); ADP_LOG(TEXT("Views: subject %s at %.1f %.1f %.1f"), *S.Nm, Mid.X / 100.f, S.Box.Min.Z / 100.f, -Mid.Y / 100.f); }
	/** Nothing but the subject itself between the camera and it (its middle and its four sides as seen from there). */
	bool ClearTo(UWorld* W, const AActor* Me, const FSub& S, const FVector& C)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsCam), false, Me);
		if (AActor* Own = S.Who.Get())
			if (Own->GetComponentsBoundingBox(true).GetSize().Size() < S.Box.GetSize().Size() * 3.0)   // (a mesh of something far bigger: that stays in the way)
			{
				TArray<AActor*> Parts; Own->GetAttachedActors(Parts, true, true); Parts.Add(Own); Q.AddIgnoredActors(Parts);
			}
		const FVector Mid = S.Box.GetCenter(), E = S.Box.GetExtent(), Rt = FVector::CrossProduct(FVector::UpVector, Mid - C).GetSafeNormal2D();
		const double Wide = (FMath::Abs(Rt.X) * E.X + FMath::Abs(Rt.Y) * E.Y) * 0.75;
		const FBox By = S.Box.ExpandBy(12.0);
		const FVector Ends[5] = { Mid, Mid + Rt * Wide, Mid - Rt * Wide, Mid + FVector(0, 0, E.Z * 0.8), Mid - FVector(0, 0, E.Z * 0.6) };
		FHitResult H;
		for (const FVector& T : Ends) if (W->LineTraceSingleByChannel(H, C, T, ECC_Visibility, Q) && !By.IsInside(FVector(H.ImpactPoint))) return false;
		return !(W->SweepSingleByChannel(H, C, Mid, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(20.f), Q) && !By.IsInside(FVector(H.ImpactPoint)));
	}
	/** How far off the whole box fits the 16:9 picture, 60 degrees across. */
	double FitOff(const FSub& S, const FVector& Dir)
	{
		const FRotationMatrix M((-Dir).Rotation()); const FVector Ax = M.GetUnitAxis(EAxis::X), Ay = M.GetUnitAxis(EAxis::Y), Az = M.GetUnitAxis(EAxis::Z), E = S.Box.GetExtent();
		const double Tw = FMath::Tan(FMath::DegreesToRadians(30.0)), Th = Tw * 9.0 / 16.0; double Off = 60.0;
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector P((i & 1) ? E.X : -E.X, (i & 2) ? E.Y : -E.Y, (i & 4) ? E.Z : -E.Z);
			Off = FMath::Max(Off, FMath::Max(FMath::Abs(FVector::DotProduct(P, Ay)) / Tw, FMath::Abs(FVector::DotProduct(P, Az)) / Th) * 1.12 - FVector::DotProduct(P, Ax));
		}
		return Off;
	}
	bool LookFrom(UWorld* W, const AActor* Me, const FSub& S, double Dist, double Deg, double High, FVector& Cam)
	{
		const double Turns[] = { 0., 25., -25., 50., -50., 80., -80., 120., -120., 160. }, Further[] = { 1., 1.3, 0.8 }, Ups[] = { 0., 120., 300. };
		const FVector Mid = S.Box.GetCenter();
		for (const double Fu : Further)
		{
			if (Dist <= 0.0 && Fu < 1.0) continue;   // (the whole of it has to fit)
			for (const double Up : Ups) for (const double Tu : Turns)
			{
				const FVector Flat = S.Fw.RotateAngleAxis(Deg + Tu, FVector::UpVector), Rise(0.0, 0.0, S.Box.Min.Z + High * 100.0 + Up - Mid.Z);
				double D = Dist * 100.0;
				if (Dist <= 0.0) { D = 300.0; for (int32 i = 0; i < 4; ++i) D = FitOff(S, (Flat * D + Rise).GetSafeNormal()); }
				FVector C = Mid + Flat * D * Fu + Rise;
				AboveGround(W, C, Me, TEXT("look at ") + S.Nm);
				if (Solid(W, C, Me) || !ClearTo(W, Me, S, C)) continue;
				Cam = C; return true;
			}
		}
		return false;
	}
	/** Each frame: the camera stays with a subject that moves. */
	/** The subject's nose, flat: aircraft (their models' nose is the actor's -Y) and everything else by its look direction. */
	FVector NoseOf(const AActor* A)
	{
		const ABabylonModel* B = Cast<ABabylonModel>(A);
		const bool bPlane = B && (B->ModelName().Contains(TEXT("A320")) || B->Tags.ContainsByPredicate([](const FName& T) { return T.ToString().StartsWith(TEXT("MOVE/")); }));
		return (bPlane ? -A->GetActorRightVector() : Sub.Fw).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	}
	void OrbitCam(UWorld* W, const AActor* Me, const AActor* Own)
	{
		const FTransform X(Own->GetActorRotation(), Own->GetActorLocation());
		const FVector Mid = X.TransformPosition(OrbitLocal);
		const double T = OrbitSec > 0.0 ? FMath::Clamp((FPlatformTime::Seconds() - OrbitT0) / OrbitSec, 0.0, 1.0) : 1.0;
		const double Deg = FMath::Lerp(OrbitFrom, OrbitTo, FMath::SmoothStep(0.0, 1.0, T));
		FVector C = Mid + NoseOf(Own).RotateAngleAxis(Deg, FVector::UpVector) * (OrbitDist * 100.0);
		if (bOrbitGround) { const double G = GroundTop(W, C, Me, nullptr, true); C.Z = (G > -1e29 ? G : Mid.Z + OrbitFoot) + OrbitHigh * 100.0; }
		else C.Z = Mid.Z + OrbitFoot + OrbitHigh * 100.0;
		AboveGround(W, C, Me, TEXT("orbit round ") + Sub.Nm, true);
		// (the spring-arm camera: the aim's speed fed forward, so a fast aircraft is not trailed; a long step - the 10,000 ft
		//  jump - is a cut; high in the air - over 200 m above the ground - there is nothing to sweep into)
		const double G0 = GroundTop(W, C, Me, nullptr, true);
		ADPSpringCam::FShot Sh; Sh.AimRaw = Mid; Sh.Offset = C - Mid; Sh.YawSec = 0.4; Sh.bSweep = !(G0 < -1e29 || C.Z - G0 > 20000.0);
		if (ADPSpringCam::Step(Arm, W, Own, Me, Sh, FApp::GetDeltaTime(), Want, Rot)) bCutNow = true;
		Sub.Stays = Own->GetActorLocation();
	}
	/** Behind them along the way they move (the direction smoothed), at the distance or nearer (1, 0.7, 0.45 of it) where
	 *  the line from their head is free; never moved through anything - a wall between the old and the new spot is a cut. */
	void ChaseCam(UWorld* W, const AActor* Me, const AActor* Own, bool bFirst)
	{
		const FVector Foot = Own->GetActorLocation();
		const FVector Mv = Foot - Sub.Stays; Sub.Stays = Foot;
		// (any actor: a person's box, or a vehicle's own - the arm and the aim height from its size)
		const FBox Sz = ADPSpringCam::SizeOf(Own); Sub.Box = Sz;
		if (bFirst) ChaseDir = Own->GetActorRightVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		else if (Mv.SizeSquared2D() > 4.0) ChaseDir = FMath::Lerp(ChaseDir, Mv.GetSafeNormal2D(), 0.06).GetSafeNormal2D(UE_SMALL_NUMBER, ChaseDir);
		const double AimZ = Sz.GetCenter().Z - Foot.Z, Reach = Sz.GetExtent().Size2D();
		ADPSpringCam::FShot Sh; Sh.AimRaw = Foot + FVector(0, 0, AimZ);
		Sh.Offset = -ChaseDir * FMath::Max(ChaseDist, Reach + 150.0) + FVector(0, 0, ChaseHigh - AimZ);
		for (const double T : { 0.0, 25.0, -25.0, 50.0, -50.0, 80.0, -80.0 }) Sh.Alts.Add(T);
		if (bFirst) Arm.Reset();
		if (ADPSpringCam::Step(Arm, W, Own, Me, Sh, FApp::GetDeltaTime(), Want, Rot)) bCutNow = true;
	}
	/** A person's face as the talk camera finds it (TalkCamera.cpp MeasureFace): the eyes' middle, the face's way, the head's top, the collarbones. */
	static void FaceOf(const AActor* Pa, FFaceShot& O)
	{
		TArray<USkeletalMeshComponent*> Sks; Pa->GetComponents(Sks);
		for (const USkeletalMeshComponent* B : Sks)
		{
			if (!B || B->GetBoneIndex(TEXT("head")) == INDEX_NONE) continue;
			const FVector Hd = B->GetSocketLocation(TEXT("head")); FVector Fwd = B->GetRightVector().GetSafeNormal2D();   // (the body's mesh looks along its own +Y)
			O.Low = Hd.Z - 14.0;
			if (B->GetBoneIndex(TEXT("clavicle_l")) != INDEX_NONE && B->GetBoneIndex(TEXT("clavicle_r")) != INDEX_NONE)
			{
				O.Low = (B->GetSocketLocation(TEXT("clavicle_l")).Z + B->GetSocketLocation(TEXT("clavicle_r")).Z) * 0.5 - 1.0;
				if (B->GetBoneIndex(TEXT("upperarm_l")) != INDEX_NONE && B->GetBoneIndex(TEXT("upperarm_r")) != INDEX_NONE)
				{
					const FVector Left = (B->GetSocketLocation(TEXT("upperarm_l")) - B->GetSocketLocation(TEXT("upperarm_r"))).GetSafeNormal2D();
					if (!Left.IsNearlyZero()) Fwd = (FVector::UpVector ^ Left).GetSafeNormal2D();
				}
			}
			O.Eye = Hd + FVector(0, 0, 7.0) + Fwd * 9.0; O.Yaw = Fwd.Rotation().Yaw; O.Top = Hd.Z + 22.0;
			return;
		}
		const FVector Ft = Pa->GetActorLocation(), Fwd = Pa->GetActorRightVector().GetSafeNormal2D();
		O.Eye = Ft + FVector(0, 0, 160.0) + Fwd * 9.0; O.Yaw = Fwd.Rotation().Yaw; O.Top = Ft.Z + 178.0; O.Low = Ft.Z + 140.0;
	}
	/** The horizontal view angle that gives this vertical one on the window (the video is 32:9). */
	static float HorizFov(float Vd)
	{
		FVector2D Sz(16.0, 9.0); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Sz);
		const double Asp = Sz.Y > 1.0 ? Sz.X / Sz.Y : 16.0 / 9.0;
		return float(FMath::Clamp(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Vd * 0.5)) * Asp)), 20.0, 125.0));
	}
	/** Someone (not the one filmed) in the way: the camera inside them, or they stand between the lens and the face. Each
	 *  person within 6 m is taken as an upright body from their feet to the top of their head (their mesh's bounds), with a
	 *  hand's width spare - people let the camera's collision through, so a close-up once sat inside a passenger's
	 *  head and beard (owner 11-29: "a camera is never able to sit inside of an NPC"). */
	bool PersonInWay(UWorld* W, const FVector& Eye, const FVector& Cam, const AActor* Pa, const AActor* Me, FString* Who = nullptr)
	{
		const FVector Mid = (Eye + Cam) * 0.5; const double Reach = FVector::Dist(Eye, Cam) * 0.5 + 600.0;
		for (TObjectIterator<UPaxAnimInstance> It; It; ++It)
		{
			const USkeletalMeshComponent* C = It->GetSkelMeshComponent(); if (!C || C->GetWorld() != W || !C->IsVisible()) continue;
			const AActor* A = C->GetOwner(); if (!A || A == Pa || A == Me || A->IsHidden()) continue;
			if (A->GetAttachParentActor() == Pa || (Pa && Pa->GetAttachParentActor() == A)) continue;
			const FBox B = C->Bounds.GetBox(); const FVector Cn = B.GetCenter();
			if (FVector::Dist2D(Cn, Mid) > Reach) continue;
			const double R = FMath::Clamp(FMath::Min(B.GetExtent().X, B.GetExtent().Y), 18.0, 34.0) + 9.0 + 8.0;   // (body, the lens, a hand spare)
			FVector P1, P2; FMath::SegmentDistToSegmentSafe(Eye, Cam, FVector(Cn.X, Cn.Y, B.Min.Z + R), FVector(Cn.X, Cn.Y, B.Max.Z), P1, P2);
			// (the first 20 cm from the face are the speaker's own: a listener close before them is not in the way there)
			if (FVector::Dist(P1, P2) < R && FVector::Dist(P1, Eye) > 20.0) { if (Who) *Who = A->GetName(); return true; }
		}
		return false;
	}
	/** The close-up: on the first frame a free place off the face is chosen (as the talk camera tries them), then it pushes in
	 *  a little and swings a little towards the front over FaceCamSec, following the face smoothly; false if no free place. */
	bool FaceCam(UWorld* W, const AActor* Me, const AActor* Pa, bool bFirst, float& Vdeg)
	{
		FFaceShot F; FaceOf(Pa, F);
		const double Dt = FMath::Min(double(FApp::GetDeltaTime()), 0.1);
		if (bFirst) FaceCamShot = F;
		else
		{
			FaceCamShot.Eye = FMath::VInterpTo(FaceCamShot.Eye, F.Eye, float(Dt), 8.f);
			// (11-29 log: 5-7 degrees a frame on a walking face - the head's yaw swings with each step and the camera orbited with
			//  it; now the side follows the face slowly, at most 20 degrees a second, and the camera pans instead)
			FaceCamShot.Yaw += FMath::Clamp(FRotator::NormalizeAxis(F.Yaw - FaceCamShot.Yaw) * FMath::Min(1.0, Dt * 0.4), -20.0 * Dt, 20.0 * Dt);
			FaceCamShot.Top += (F.Top - FaceCamShot.Top) * FMath::Min(1.0, Dt * 4.0); FaceCamShot.Low += (F.Low - FaceCamShot.Low) * FMath::Min(1.0, Dt * 4.0);
		}
		const FFaceShot& S = FaceCamShot;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsCam), false, Me); Q.AddIgnoredActor(Pa); FHitResult H;
		const auto Spot = [&S](double Sd, double Ds) { return S.Eye + FRotator(0.0, S.Yaw + Sd, 0.0).Vector() * Ds; };
		const auto Clear = [&](const FVector& P) { return !W->SweepSingleByChannel(H, S.Eye, P, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(9.f), Q) && !Solid(W, P, Me) && !PersonInWay(W, S.Eye, P, Pa, Me); };
		if (bFirst)
		{
			bool bGot = false;
			for (const double Ds : {85.0, 74.0, 62.0})
			{
				// (a talk: on the listener's side of the face, so the speaker looks past the lens towards them, and every cut
				//  between the two stays on one side of the line between them - owner 11-29 "cinematic where it makes sense")
				double Sg = 1.0;
				if (const AActor* Li = FaceListener.Get()) Sg = FRotator::NormalizeAxis((Li->GetActorLocation() - S.Eye).Rotation().Yaw - S.Yaw) < 0.0 ? -1.0 : 1.0;
				for (const double Sd0 : {28.0, 20.0, 40.0, 0.0, -20.0, -34.0, 52.0, -48.0}) { const double Sd = Sd0 * Sg; if (Clear(Spot(Sd, Ds))) { FaceCamSide = Sd; FaceCamDist = Ds; bGot = true; break; } }
				if (bGot) break;
			}
			if (!bGot) { FaceCamSide = 20.0; FaceCamDist = 85.0; }
			FaceCamFrom = bGot && Clear(Spot(FaceCamSide * 1.4, FaceCamDist + 22.0)) ? 1.0 : 0.0;   // (room for the push-in, or it holds still)
		}
		const double T0 = FMath::Clamp((FPlatformTime::Seconds() - FaceCamT0) / FMath::Max(FaceCamSec, 0.5), 0.0, 1.0), T = T0 * T0 * (3.0 - 2.0 * T0);
		const FVector P = Spot(FaceCamSide * (1.0 + 0.4 * FaceCamFrom * (1.0 - T)), FaceCamDist + 22.0 * FaceCamFrom * (1.0 - T));
		// the middle of the picture: half-way from the head's top to the collarbones, a little behind the eyes, 17 % over the screen's middle
		const FVector Mid = FVector(S.Eye.X, S.Eye.Y, (S.Top + S.Low) * 0.5) - FRotator(0.0, S.Yaw, 0.0).Vector() * 4.0;
		// (the spring-arm camera, kept at the talk camera's distance: pulled in before a wall, never through it, no snap)
		ADPSpringCam::FShot Sh; Sh.AimRaw = S.Eye; Sh.Offset = P - S.Eye; Sh.LookOff = Mid - S.Eye; Sh.Radius = 9.0; Sh.AimSec = 0.6; Sh.RotSec = 0.5; Sh.YawSec = 1.2;   // (the eyes bob as they talk: 11-29 log, 5 degrees a frame - held calm)
		for (const double Tu : { 0.0, 14.0, -14.0, 28.0, -28.0 }) Sh.Alts.Add(Tu);
		if (bFirst) Arm.Reset();
		if (ADPSpringCam::Step(Arm, W, Pa, Me, Sh, float(Dt), Want, Rot)) bCutNow = true;
		// (someone walks into the shot or stands in it: a clean cut to a side where nobody is, looked at 4 times a second)
		static double PersonT = 0.0, PersonIn = 0.0; PersonT += Dt;
		if (bFirst) { PersonT = 0.0; PersonIn = 0.0; }
		else if (PersonT >= 0.25)
		{
			FString Wh;
			if (PersonInWay(W, S.Eye, Want, Pa, Me, &Wh)) PersonIn += PersonT; else PersonIn = 0.0;
			PersonT = 0.0;
			static double PersonCutAt = 0.0;   // (a crowd on every side: one such cut in 2 s at most, never a flicker of cuts)
			if (PersonIn >= 0.25 && FPlatformTime::Seconds() - PersonCutAt > 2.0)
			{
				PersonCutAt = FPlatformTime::Seconds();
				ADP_LOG(TEXT("Views: %s is in the close-up of %s - cut to a side where nobody is"), *Wh, *Pa->GetName());
				PersonIn = 0.0; FaceCamT0 = FPlatformTime::Seconds(); return FaceCam(W, Me, Pa, true, Vdeg) || true;
			}
		}
		const bool bOk = Arm.Len >= Sh.Offset.Size() * 0.6;
		// (owner 11-29: walking close to a wall, the close-up goes to the other side of the face - the same angle, mirrored, away
		//  from the wall; a clean cut, never a swing across the face. Squeezed = the arm held under 80 % of its length for 0.3 s)
		static double FaceSqueezed = 0.0;
		if (bFirst || Arm.Len >= Sh.Offset.Size() * 0.8) FaceSqueezed = 0.0;
		else if ((FaceSqueezed += Dt) > 0.3 && FMath::Abs(FaceCamSide) > 1.0)
		{
			FaceSqueezed = 0.0;
			if (Clear(Spot(-FaceCamSide, FaceCamDist)))
			{
				ADP_LOG(TEXT("Views: a wall beside the close-up - cut to the face's other side (%.0f to %.0f degrees)"), FaceCamSide, -FaceCamSide);
				FaceCamSide = -FaceCamSide; FaceCamFrom = 0.0; Arm.Reset();
				Sh.Offset = Spot(FaceCamSide, FaceCamDist) - S.Eye;
				if (ADPSpringCam::Step(Arm, W, Pa, Me, Sh, float(Dt), Want, Rot)) bCutNow = true;
				bCutNow = true;
			}
		}
		const double Ds = FMath::Max(FVector::Dist(Want, Mid), 20.0), Hh = FMath::Max((S.Top - S.Low) / 0.68, 34.0);
		Vdeg = float(FMath::Clamp(FMath::RadiansToDegrees(2.0 * FMath::Atan(Hh * 0.5 / Ds)), 22.0, 50.0));
		Rot.Pitch -= FMath::RadiansToDegrees(FMath::Atan(0.17 * FMath::Tan(FMath::DegreesToRadians(Vdeg * 0.5)))); Rot.Roll = 0.0;
		return bOk;
	}
	/** untilvoice's speaker: any (but the announcer), agent:<gate> (that gate's agent), near:<gate> (within 15 m of that gate's agent), pa. */
	bool VoiceFits(UWorld* W, const AActor* Wh)
	{
		if (!Wh) return VoiceWaitFor == TEXT("pa");
		if (VoiceWaitFor == TEXT("any")) return true;
		if (VoiceWaitFor == TEXT("late")) { APaxFlow* Pl = APaxFlow::Get(W); FString Ln; return Pl && Pl->TestLateActor(Ln) == Wh; }
		FString Kd, G; if (!VoiceWaitFor.Split(TEXT(":"), &Kd, &G)) return false;
		APaxFlow* Pf = APaxFlow::Get(W); const AActor* Ag = Pf ? Pf->TestAgentActor(FCString::Atoi(*G)) : nullptr;
		if (!Ag) return false;
		return Kd == TEXT("agent") ? Wh == Ag : Kd == TEXT("near") && FVector::Dist(Wh->GetActorLocation(), Ag->GetActorLocation()) < 1500.0;
	}
	/** The drift: eased from where it was to where it goes; it stops before anything solid. */
	void DriftCam(UWorld* W, const AActor* Me)
	{
		const double T0 = FMath::Clamp((FPlatformTime::Seconds() - DriftT0) / DriftSec, 0.0, 1.0), T = T0 * T0 * (3.0 - 2.0 * T0);
		const FVector C = FMath::Lerp(DriftFrom, DriftTo, T);
		if (Solid(W, C, Me)) { ADP_LOG(TEXT("Views: the drift stops before something solid")); bDriftCam = false; return; }
		Want = C; Rot = DriftRFrom + (DriftRTo - DriftRFrom).GetNormalized() * T; Rot.Roll = 0.0;
		if (T0 >= 1.0) bDriftCam = false;
	}
	void KeepSub(UWorld* W, const AActor* Me)
	{
		const AActor* Own = Sub.Who.Get(); if (!Own) return;
		if (bOrbit) { OrbitCam(W, Me, Own); return; }
		if (bChase) { ChaseCam(W, Me, Own, false); return; }
		if (bFaceCam)
		{
			// (the arm squeezed under 60 % of its length for a quarter second: a clean cut to a freer side, never a slide into the face)
			static double FaceBad = 0.0; float Vd = 0.f;
			if (FaceCam(W, Me, Own, false, Vd)) FaceBad = 0.0;
			else if ((FaceBad += FApp::GetDeltaTime()) > 1.0) { FaceBad = 0.0; ADP_LOG(TEXT("Views: the face close-up was squeezed - cut to a freer side")); FaceCam(W, Me, Own, true, Vd); bCutNow = true; }
			return;
		}
		if (bRel)
		{
			const FTransform X(Own->GetActorRotation(), Own->GetActorLocation());
			Want = X.TransformPosition(RelAt); AboveGround(W, Want, Me, TEXT("rel to ") + Sub.Nm, true); Rot = (X.GetRotation() * RelRot.Quaternion()).Rotator(); Rot.Roll = 0.0; return;
		}
		const FVector Mv = Own->GetActorLocation() - Sub.Stays;
		Sub.Stays = Own->GetActorLocation(); Sub.Box = Sub.Box.ShiftBy(Mv);
		// (the spring-arm camera: the box's middle glides, the arm is pulled in before anything between, never frozen then jumping)
		ADPSpringCam::FShot Sh; Sh.AimRaw = Sub.Box.GetCenter(); Sh.Offset = LookOff;
		for (const double T : { 0.0, 30.0, -30.0, 60.0, -60.0, 90.0, -90.0 }) Sh.Alts.Add(T);
		if (ADPSpringCam::Step(Arm, W, Own, Me, Sh, FApp::GetDeltaTime(), Want, Rot)) bCutNow = true;
	}
	void FreeFov(APlayerController* PC) { if (bFovLook) { PC->PlayerCameraManager->UnlockFOV(); bFovLook = false; bFovSet = false; } }
	void LockFov(APlayerController* PC, float Deg);
	/** The talk camera's close-up on one person (the face step; talkcuts on each new speaker). */
	void FaceOn(UWorld* W, APlayerController* PC, AActor* Pa, double PushSec, const FString& Nm, const AActor* Listener = nullptr)
	{
		FaceListener = Listener;
		bOrbit = bChase = bDriftCam = bRel = bFollow = false;
		FSub S; S.Who = Pa; S.Nm = Pa->GetName(); S.Box = PersonBox(Pa); S.Fw = Pa->GetActorRightVector().GetSafeNormal2D(); S.Stays = Pa->GetActorLocation();
		SubLog(S); Sub = S; FaceCamWho = Pa; FacedSoFar.Add(Pa);
		FaceCamSec = PushSec; FaceCamT0 = FPlatformTime::Seconds();
		float Vd = 30.f; const bool bFree = FaceCam(W, PC->GetPawn(), Pa, true, Vd);
		if (!bFree) ADP_WARN(TEXT("Views: face - no free place before the face of %s; the camera waits where it is"), *S.Nm);
		bSub = bHeld = bFaceCam = true; bMissing = false; FlyLen = 0.0; LockFov(PC, HorizFov(Vd)); bCutNow = true;
		ADP_LOG(TEXT("Views: close-up on %s (%s), %.0f cm off the eyes, %.0f degrees off the face, %.0f degrees high"), *S.Nm, *Nm, FaceCamDist, FaceCamSide, Vd);
	}
	// talkcuts: while two (or more) talk, the camera cuts to each one as they start a line (owner 11-29)
	double TalkEnd = 0.0, TalkQuiet = 4.0, TalkLast = 0.0; FString TalkFor; int32 TalkMark = 0, TalkCuts = 0; TArray<TWeakObjectPtr<AActor>> TalkPend; TArray<bool> TalkPendHeard;
	double CamHoldSince = 0.0;   // (a camera step held while the close-up still speaks)
	void LockFov(APlayerController* PC, float Deg) { PC->PlayerCameraManager->SetFOV(Deg); FovDeg = Deg; bFovLook = true; bFovSet = true; }
	/** Where one stands to talk: before them, a step and a half off; false if there is no free place. */
	bool TalkSpot(UWorld* W, const AActor* Me, const AActor* Pa)
	{
		const FVector Head = Pa->GetActorLocation() + FVector(0, 0, 158); FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsCam), false, Me); Q.AddIgnoredActor(Pa);
		for (const double Tu : { 0., 25., -25., 50., -50., 80., -80. })
		{
			const FVector C = Head + Pa->GetActorRightVector().GetSafeNormal2D().RotateAngleAxis(Tu, FVector::UpVector) * 160.0;
			if (W->SweepSingleByChannel(H, Head, C, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(22.f), Q) || Solid(W, C, Me)) continue;
			Want = C; Rot = (Head - FVector(0, 0, 25) - C).Rotation(); return true;
		}
		return false;
	}
	void Lives(UWorld* W)
	{
		const IConsoleVariable* Rain = IConsoleManager::Get().FindConsoleVariable(TEXT("adp.GlassRain"));
		ADP_LOG(TEXT("Views: lives: weather %s%s, rain on the glass %d (filled %.2f, %.3f a second), %d people about"), ASunClock::ThemeName(ASunClock::Theme), ASunClock::bTestHold ? TEXT(" (held)") : TEXT(""),
			Rain ? Rain->GetInt() : -1, UGlassRain::Fill, UGlassRain::FillRate, Was.Num());
		ADP_LOG(TEXT("Views: lives: people %s"), *ADPLayers::Counts());
		for (const bool bArr : { false, true })
		{
			const TArray<FADPBoardRow>& Rows = ADPBoards::Shown(W, bArr); FString Ln;
			for (int32 i = 0; i < FMath::Min(4, Rows.Num()); ++i) Ln += FString::Printf(TEXT(" | %s %s %s %s"), *Rows[i].Time(), *Rows[i].Flight, *Rows[i].Place, *Rows[i].Status);
			ADP_LOG(TEXT("Views: lives: board %s: %d rows, turn %d%s"), bArr ? TEXT("arrivals") : TEXT("departures"), Rows.Num(), ADPBoards::Turn(), *Ln);
		}
		FString Rem; int32 NRem = 0, NAir = 0;
		for (TActorIterator<ABabylonModel> It(W); It; ++It)
			if (!It->IsHidden() && It->ModelName() == TEXT("A320"))
			{
				++NAir; const FVector Foot = It->GetActorLocation();
				if (-Foot.Y > 27000.0 && -Foot.Y < 37000.0 && Foot.Z < 1000.0) { ++NRem; Rem += FString::Printf(TEXT(" at %.0f %.0f"), Foot.X / 100.0, -Foot.Y / 100.0); }
			}
		ADP_LOG(TEXT("Views: lives: aircraft %d, on the remote apron %d%s"), NAir, NRem, *Rem);
		if (const AGSE* Gse = AGSE::Find(W))
		{
			FString Buses, Charge, Spare, Broken; int32 NAll = 0;
			for (const AGSE::FTractor& T : Gse->Vehicles())
			{
				if (!T.M.IsValid()) continue;
				++NAll; const FString Pl = FString::Printf(TEXT(" | %s (%.0f %.0f%s)"), *T.Name, T.At.X / 100.0, -T.At.Y / 100.0, T.bAway ? TEXT(", away") : TEXT(""));
				if (T.Bu.IsValid())
				{
					Buses += Pl + FString::Printf(TEXT(" %.1f m/s"), T.Speed / 100.f);
					if (T.Ch.IsValid()) Buses += FString::Printf(TEXT(", battery %.0f %%"), T.Ch->Soc * 100.f);
				}
				if (T.Ch.IsValid() && (T.Ch->Plug != FBusCharge::Holster || T.Ch->Stage != FBusCharge::Idle || !T.Ch->Why.IsEmpty())) Charge += Pl + FString::Printf(TEXT(" plug %d stage %d %s"), int32(T.Ch->Plug), int32(T.Ch->Stage), *T.Ch->Why);
				if (T.bSpare) Spare += Pl;
				if (T.Brk) Broken += Pl + FString::Printf(TEXT(" stage %d: %s, %s"), int32(T.Brk), *T.BrkFault, T.bBrkFix ? TEXT("can be mended") : TEXT("can not be mended"));
			}
			ADP_LOG(TEXT("Views: lives: %d ground vehicles; buses%s"), NAll, Buses.IsEmpty() ? TEXT(" none") : *Buses);
			ADP_LOG(TEXT("Views: lives: charging%s"), Charge.IsEmpty() ? TEXT(" none") : *Charge);
			ADP_LOG(TEXT("Views: lives: spares%s"), Spare.IsEmpty() ? TEXT(" none") : *Spare);
			ADP_LOG(TEXT("Views: lives: broken%s"), Broken.IsEmpty() ? TEXT(" none") : *Broken);
		}
		else ADP_WARN(TEXT("Views: lives: no ground vehicles"));
		const UADPSim* Sim = UADPSim::Get(W); const UStaffPeople* St = UStaffPeople::Get(W);
		if (Sim && St)
		{
			TMap<FString, int32> All, Work; TMap<FString, TMap<FString, int32>> How;
			for (const FADPPerson& P : Sim->World.People)
			{
				if (P.AirlineId != UADPSim::Me()) continue;
				FString DoingNow, Spot; if (!St->Status(P.Id, DoingNow, Spot)) DoingNow = St->OnShift(P.Id) ? TEXT("on shift, not in 3D") : TEXT("off shift or no job in 3D");
				++All.FindOrAdd(P.Role); if (St->ActorOf(P.Id)) ++Work.FindOrAdd(P.Role);
				++How.FindOrAdd(P.Role).FindOrAdd(DoingNow.Left(50));
			}
			for (const auto& E : All)
			{
				FString Ln; int32 Nth = 0;
				for (const auto& D : How[E.Key]) { if (++Nth > 6) break; Ln += FString::Printf(TEXT(" | %d %s"), D.Value, *D.Key); }
				ADP_LOG(TEXT("Views: lives: hired %s %d, %d there%s"), *E.Key, E.Value, Work.FindRef(E.Key), *Ln);
			}
			if (!All.Num()) ADP_LOG(TEXT("Views: lives: hired nobody"));
			const FString Wt = St->Waiting().Replace(TEXT("\n"), TEXT("; ")).Left(400);
			ADP_LOG(TEXT("Views: lives: jobs wait: %s"), *Wt);
		}
		else ADP_WARN(TEXT("Views: lives: no career, or no staff"));
		ADP_LOG(TEXT("Views: lives: the feet: see the Feet: lines (-FeetCheck)"));
	}

	// the turnout's ways, plan metres: from the bay out onto the fire road's northbound lane to the taxiway A hold; then a
	// wide turn on taxiway A and down the southbound lane to stand on the forecourt, nose to its own bay
	void FireWays(const FVector2D& S, const FVector2D& Bay, bool bBack, TArray<FVector2D>& Out)
	{
		double Rx = -1205.0, Ry = 373.5;   // (ROAD-FIRE-TWY-A: its line and its end at the hold)
		for (const FAirfieldData::FRoad& R : AAirfield::Shared().Roads)
			if (R.Id == TEXT("ROAD-FIRE-TWY-A") && R.Pts.Num() > 1) { Rx = R.Pts[0].X; Ry = R.Pts.Last().Y; }
		const double Half = 2.1;   // (half a lane of the 7 m road: keeping right)
		Out.Reset(); Out.Add(S);
		if (!bBack)
		{
			Out.Add(FVector2D(Bay.X, 26.0)); Out.Add(FVector2D(Bay.X, 34.0)); Out.Add(FVector2D(Rx + Half, 48.0)); Out.Add(FVector2D(Rx + Half, Ry - 12.0));   // (stopped short of the hold: the one turning passes clear of its nose)
			return;
		}
		const FVector2D C(Rx, Ry + 9.5); const double Rr = 11.0;
		Out.Add(FVector2D(Rx + Half, Ry + 0.5)); Out.Add(FVector2D(Rx + 9.0, Ry + 6.5));
		for (int32 k = 0; k <= 8; ++k) { const double A = PI * k / 8.0; Out.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Rr); }
		Out.Add(FVector2D(Rx - 9.0, Ry + 6.5)); Out.Add(FVector2D(Rx - Half, Ry - 1.5));
		Out.Add(FVector2D(Rx - Half, 70.0)); Out.Add(FVector2D(Bay.X, 45.0)); Out.Add(FVector2D(Bay.X, 31.0));
	}
	static FVector2D PlanOf(const AActor* A) { return FVector2D(A->GetActorLocation().X / 100.0, -A->GetActorLocation().Y / 100.0); }
	void FireTurnout(UWorld* W)
	{
		ADP_PERF_SCOPE("views: fire turnout", 0.5f);
		const double Now = FPlatformTime::Seconds();
		AADPPeople* Pp = AADPPeople::Get(W);
		static const TCHAR* const Crews[] = {TEXT("MH_078_ground"), TEXT("MH_080_ground"), TEXT("MH_076_ground"), TEXT("MH_081_ground")};
		for (int32 i = 0; i < FireGo.Num(); ++i)
		{
			FFireGo& F = FireGo[i]; AFireTruck* T = F.T.Get();
			if (F.Stage >= 9) continue;
			if (!T) { F.Stage = 9; ADP_WARN(TEXT("Views: fire out: truck %d gone"), i); continue; }
			TArray<FVector2D> Way;
			switch (F.Stage)
			{
			case 0:   // its crew member comes, only where nobody sees them appear and nobody stands
			{
				if (!Pp) { F.Stage = 9; ADP_WARN(TEXT("Views: fire crew: no people here")); break; }
				const FVector Spot = T->CrewSpot();
				const FString Why = Pp->AnyoneNear(Spot, 80.f) ? TEXT("somebody stands at its door") : !ADPUnseen::May(W, Spot) ? TEXT("its door is in view") : TEXT("");
				if (Why.IsEmpty())
				{
					AActor* D = Pp->Spawn(Crews[i % UE_ARRAY_COUNT(Crews)], Spot + FVector(0, 0, 60.f), float(T->GetActorRotation().Yaw) - 90.f);
					if (!D) { F.Stage = 9; ADP_WARN(TEXT("Views: fire crew: truck %d's crew member could not be made"), i); break; }
					F.Crew = D; F.Stage = 1; ADP_LOG(TEXT("Views: fire crew: %s at truck %s's door"), Crews[i % UE_ARRAY_COUNT(Crews)], *T->GetName());
				}
				else if (Why != F.Why) { F.Why = Why; ADP_LOG(TEXT("Views: fire crew: truck %d waits - %s"), i, *Why); }
				break;
			}
			case 1:   // in turn: the first once the doors are going up, each next once the one before is well on its way
			{
				if (!bFireGo || Now < FireGoAt + 3.0) break;
				if (i > 0) { const FFireGo& Pv = FireGo[i - 1]; if (Pv.Stage < 9 && (Pv.Stage < 3 || !Pv.T.IsValid() || (PlanOf(Pv.T.Get()) - Pv.Bay).Size() < 40.0)) break; }
				AActor* D = F.Crew.Get(); AADPPeople::FWho* Wh = D && Pp ? Pp->Find(D) : nullptr;
				FString Why;
				if (!Wh || !Wh->Body || !T->CrewIn(D, Wh->Body, Why)) { F.Stage = 9; ADP_WARN(TEXT("Views: fire out: truck %s's crew can't get in - %s"), *T->GetName(), Why.IsEmpty() ? TEXT("the person is gone") : *Why); break; }
				F.Stage = 2; ADP_LOG(TEXT("Views: fire out: truck %s's crew climbs in"), *T->GetName());
				break;
			}
			case 2:
				if (!T->CrewSeated()) break;
				T->SetTestLights(true, true);
				FireWays(PlanOf(T), F.Bay, false, Way); T->SetTestRoute(Way, 30.f); F.Stage = 3; F.At = Now;
				ADP_LOG(TEXT("Views: fire out: truck %s drives out to the taxiway A hold"), *T->GetName());
				break;
			case 3:
				if (Now - F.At < 5.0 || T->RouteLeft() > 3.f || T->StoodFor() < 3.f) break;
				FireWays(PlanOf(T), F.Bay, true, Way); T->SetTestRoute(Way, 25.f); F.Stage = 4; F.At = Now;
				ADP_LOG(TEXT("Views: fire out: truck %s turns on taxiway A and comes back"), *T->GetName());
				break;
			case 4:
				if (Now - F.At < 5.0 || T->RouteLeft() > 3.f || T->StoodFor() < 2.f) break;
				F.Stage = 9; ADP_LOG(TEXT("Views: fire out: truck %s back on the forecourt (%.0f s after the call)"), *T->GetName(), Now - FireGoAt);
				break;
			default: break;
			}
		}
	}
	// the views run's own timed actions (fire truck, coach waits); false while a wait holds the steps
	bool Pending(UWorld* W, APlayerController* PC)
	{
		const double Now = FPlatformTime::Seconds();
		if (FireEnterAt > 0.0 && Now >= FireEnterAt)
		{
			FireEnterAt = 0.0;
			if (AFireTruck* T = FireT.Get(); T && PC->GetPawn()) { T->Enter(PC->GetPawn()); FireRouteAt = Now + 5.0; ADP_LOG(TEXT("Views: fire truck %s: in by its door"), *T->GetName()); }
			else ADP_WARN(TEXT("Views: fire truck gone before it could be entered"));
		}
		if (FireRouteAt > 0.0 && Now >= FireRouteAt)
		{
			FireRouteAt = 0.0;
			if (AFireTruck* T = Cast<AFireTruck>(PC->GetPawn()))
			{
				const FVector2D S(T->GetActorLocation().X / 100.0, -T->GetActorLocation().Y / 100.0);
				T->SetTestRoute({S, FVector2D(S.X, 26.0), FVector2D(-1205.0, 40.0), FVector2D(-1205.0, 190.0), FVector2D(-1190.0, 196.0), FVector2D(-420.0, 196.0), FVector2D(-230.0, 196.0)}, 30.f);
				T->SetView(true); ADP_LOG(TEXT("Views: fire drive: out along the route at 30 km/h, chase view"));
			}
			else ADP_WARN(TEXT("Views: fire drive: not in the truck after 5 s (too far from its door?) - it stays"));
		}
		if (FireExitAt > 0.0 && Now >= FireExitAt)
		{
			FireExitAt = 0.0;
			if (AFireTruck* T = Cast<AFireTruck>(PC->GetPawn())) { ADP_LOG(TEXT("Views: fire park: stopped at %.0f km/h, out"), T->SpeedKmh()); T->Exit(); }
		}
		if (FireGo.Num()) FireTurnout(W);
		if (FireWaitEnd > 0.0)
		{
			int32 Home = 0; for (const FFireGo& F : FireGo) Home += F.Stage >= 9;
			if (Home >= FireGo.Num() || Now >= FireWaitEnd)
			{
				if (Home < FireGo.Num()) ADP_WARN(TEXT("Views: firewait: only %d of %d trucks back in time"), Home, FireGo.Num());
				else ADP_LOG(TEXT("Views: firewait: all %d trucks back on the forecourt"), Home);
				FireWaitEnd = 0.0;
			}
			else return false;
		}
		if (CoachSend.Num())
		{
			ACoaches* C = ACoaches::Find();
			if (C) for (int32 i = CoachSend.Num() - 1; i >= 0; --i)
			{
				const int32 c = CoachSend[i]; FString Why;
				if (!C->TestDriver(c, &Why) || (!bCoachSendTown && !C->RouteFree(c, false, &Why)))
				{
					// (each coach's reason said once, and again only when it changes)
					FString& SaidWhy = CoachWhy.FindOrAdd(c);
					if (Why != SaidWhy) { SaidWhy = Why; if (!Why.IsEmpty()) ADP_LOG(TEXT("Views: coach %d waits - %s"), c, *Why); }
					continue;
				}
				if (C->SendOnRoute(c, bCoachSendTown)) ++CoachSent;
				CoachSend.RemoveAt(i); CoachWhy.Remove(c);
			}
			// (the steps held only until the first one is off - the lead: the others behind it wait for it -, so the camera sees
			// it drive in; the rest are sent meanwhile as their way frees, and "coachwait home" waits for them too)
			const bool bOpen = C && CoachSend.Num() && Now < CoachSendEnd;
			if (bOpen && CoachSent == 0) return false;
			if (bOpen) { if (!bCoachLed) { bCoachLed = true; ADP_LOG(TEXT("Views: the first coach is off, %d follow as their way frees"), CoachSend.Num()); } }
			else
			{
			if (CoachSend.Num())
			{
				FString Left; for (const int32 c : CoachSend) { const FString* Wh = CoachWhy.Find(c); Left += FString::Printf(TEXT(" %d (%s)"), c, Wh && !Wh->IsEmpty() ? **Wh : TEXT("?")); }
				ADP_WARN(TEXT("Views: %d coaches still not sent after 3 min:%s"), CoachSend.Num(), *Left);
			}
			CoachWhy.Reset();
			ADP_LOG(TEXT("Views: %d coaches sent %s"), CoachSent, bCoachSendTown ? TEXT("to the town hub") : TEXT("back to their stands"));
			CoachSend.Reset();
			}
		}
		if (CoachMode == 5)   // (every test town run boarded at the hub and left it)
		{
			const ATownHub* Hub = ATownHub::Get(W); int32 Bo = 0, Le = 0; if (Hub) Hub->TestBoarding(Bo, Le);
			bool bDone = false;
			if (!Hub || (Bo == 0 && Le == 0)) { ADP_WARN(TEXT("Views: coachwait boarded - no test town run (coach board first)")); bDone = true; }
			else if (Bo == 0) { ADP_LOG(TEXT("Views: coachwait done (boarded: %d coaches left the town hub)"), Le); bDone = true; }
			else if (Now >= CoachEnd) { ADP_WARN(TEXT("Views: coachwait timed out - %d coaches still boarding, %d left (%s)"), Bo, Le, *Hub->TestWhy()); bDone = true; }
			if (bDone) CoachMode = 0;
			return bDone;
		}
		if (CoachMode == 4)   // (the first test-filled coach to park: its first passenger off)
		{
			const ATownHub* Hub = ATownHub::Get(W); const int32 Ci = Hub ? Hub->TestLead() : INDEX_NONE; int32 Off = 0, Ab = 0;
			bool bDone = false;
			if (Ci != INDEX_NONE && Hub->Unloading(Ci, Off, Ab))
			{
				if (Off >= 1) { ADP_LOG(TEXT("Views: coachwait done (unload: coach %d has %d off, %d still aboard)"), Ci, Off, Ab); bDone = true; }
				else if (Ab == 0) { ADP_WARN(TEXT("Views: coachwait - coach %d parked with nobody aboard"), Ci); bDone = true; }
			}
			// (it always ends, with the reason: a known fault ends it at once, the time limit otherwise)
			const FString Why = Hub ? Hub->TestWhy() : FString(TEXT("no town hub"));
			if (!bDone && Ci == INDEX_NONE && Why.Contains(TEXT("without a driver"))) { ADP_WARN(TEXT("Views: coachwait ended - %s"), *Why); bDone = true; }
			if (!bDone && Now >= CoachEnd) { ADP_WARN(TEXT("Views: coachwait timed out - no test coach unloading (lead %d, %d off, %d aboard; %s)"), Ci, Off, Ab, Why.Len() ? *Why : TEXT("no reason known")); bDone = true; }
			if (bDone) CoachMode = 0;
			return bDone;
		}
		if (CoachMode)
		{
			ACoaches* C = ACoaches::Find(); bool bDone = !C; float Best = 1e9f;
			if (C)
			{
				bool bAny = false;
				for (int32 c = 0; c < C->Num(); ++c)
				{
					bAny |= C->OnRoute(c);
					if (C->ModelOf(c) && CoachHome.IsValidIndex(c)) Best = FMath::Min(Best, float(FVector::Dist2D(C->RootOf(c).GetLocation(), CoachHome[c]) / 100.0));
				}
				bDone = CoachMode == 3 ? Best <= CoachNear : !bAny && !CoachSend.Num();   // (home: the ones still to be sent too)
			}
			if (bDone) ADP_LOG(TEXT("Views: coachwait done (%s; the nearest coach %.0f m from its stand)"), CoachMode == 3 ? TEXT("near") : CoachMode == 1 ? TEXT("at the hub") : TEXT("home"), Best);
			else if (Now >= CoachEnd) { ADP_WARN(TEXT("Views: coachwait timed out - the coaches still on their way (nearest %.0f m from its stand)"), Best); bDone = true; }
			if (bDone) CoachMode = 0;
			return bDone;
		}
		return true;
	}
	// the camera put at To, looking at Aim, held or flown there in Sec
	void AimAt(UWorld* W, APlayerController* PC, const FVector& ToIn, const FVector& Aim, double Sec, const FString& Label)
	{
		bSub = bRel = bMissing = false; FreeFov(PC);
		FVector To = ToIn; AboveGround(W, To, PC->GetPawn(), Label);
		if (Sec <= 0.0 && Solid(W, To, PC->GetPawn())) { ADP_WARN(TEXT("Views: %s is inside something - left out"), *Label); bMissing = true; return; }
		From = PC->PlayerCameraManager->GetCameraLocation(); RotFrom = Rot; Want = To; Rot = (Aim - To).Rotation(); Rot.Roll = 0.f; bHeld = true; FlyLen = 0.0;
		ADP_LOG(TEXT("Views: %s at %.1f %.1f %.1f %.0f %.0f"), *Label, To.X / 100.0, To.Z / 100.0, -To.Y / 100.0, Rot.Yaw, Rot.Pitch);
		if (Sec > 0.0) { FlyLen = Sec; FlyStart = FPlatformTime::Seconds(); FlyPlan(W, PC->GetPawn(), Label); BeginMeasure(Sec, TEXT("fly ") + Label); }
	}
	void JetLog(AJetwayRigs* J, int32 Ji)
	{
		static const TCHAR* St[] = { TEXT("parked"), TEXT("docking"), TEXT("docked"), TEXT("undocking"), TEXT("manual") };
		const int32 S = int32(J->State(Ji));
		ADP_LOG(TEXT("Views: jetway %d %s, beacons %s%s, hour %.1f"), Ji, S >= 0 && S < 5 ? St[S] : TEXT("?"),
			AJetwayRigs::BeaconForce == 1 ? TEXT("held lit") : AJetwayRigs::BeaconForce == 0 ? TEXT("held dark") : TEXT("as usual (flashing while it moves)"),
			AJetwayRigs::bBeaconTest ? TEXT(", all flashing (test)") : TEXT(""), ASunClock::HourOverride);
	}

	// the camera kept on a moving subject and placed: after the world's actors and physics have moved this frame, just
	// before the cameras are worked out (FTickableGameObject::TickObjects runs there), so it never trails a frame behind
	bool GFollowAfterPhysics = false;
	/** The hair of the one tracked (owner 11-29: "hair jumping a little"): once per subject its grooms - binding, socket,
	 *  simulation - and every level-of-detail change of its body and hair while tracked, to find what makes it jump. */
	TWeakObjectPtr<const AActor> HairWho; TMap<TWeakObjectPtr<const UActorComponent>, int32> HairLod;
	void HairWatch()
	{
		const AActor* A = Arm.bLive ? Arm.Who.Get() : nullptr; if (!A) return;
		TArray<USkeletalMeshComponent*> Sks; A->GetComponents(Sks); TArray<UGroomComponent*> Gs; A->GetComponents(Gs);
		if (HairWho.Get() != A)
		{
			HairWho = A; HairLod.Reset();
			for (const UGroomComponent* G : Gs)
				ADP_LOG(TEXT("Views: hair of %s: %s, bound %s, on %s/%s, simulated %d, forced level %d"), *A->GetName(), G->GroomAsset ? *G->GroomAsset->GetName() : TEXT("none"),
					G->BindingAsset ? TEXT("yes") : TEXT("no"), G->GetAttachParent() ? *G->GetAttachParent()->GetName() : TEXT("-"), *G->GetAttachSocketName().ToString(),
					G->GroomAsset ? int32(G->IsSimulationEnable(0, FMath::Max(G->GetForcedLOD(), 0))) : -1, G->GetForcedLOD());
			if (!Gs.Num()) ADP_LOG(TEXT("Views: %s has no groom (hair cards or none)"), *A->GetName());
		}
		const auto Note = [&](const UActorComponent* C, int32 L)
		{
			int32& Lw = HairLod.FindOrAdd(C, L);
			if (Lw != L) { ADP_LOG(TEXT("Views: %s's %s level of detail %d -> %d"), *A->GetName(), *C->GetName(), Lw, L); Lw = L; }
		};
		for (const USkeletalMeshComponent* B : Sks) Note(B, B->GetPredictedLODLevel());
		for (const UGroomComponent* G : Gs) Note(G, G->GetDesiredSyncLOD());
	}
	void Follow(UWorld* W, APlayerController* PC, float Dt)
	{
		HairWatch();
		if (bFollow) FollowAt(W, PC->GetPawn(), Dt);
		else if (bSub && bHeld) KeepSub(W, PC->GetPawn());
		else if (bDriftCam && bHeld) DriftCam(W, PC->GetPawn());
		if (bHeld) Place(PC);
	}
	struct FAfterPhysics : public FTickableGameObject
	{
		virtual void Tick(float Dt) override
		{
			UWorld* W = ViewsWorld(); APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			if (PC && PC->PlayerCameraManager) Follow(W, PC, Dt);
		}
		virtual UWorld* GetTickableGameObjectWorld() const override { return ViewsWorld(); }
		virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Always; }
		virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FADPViewsFollow, STATGROUP_Tickables); }
	};
	bool Tick(float Dt)
	{
		UWorld* W = ViewsWorld(); APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (!PC || !PC->PlayerCameraManager) return true;
		HideMe(PC);
		LookAtPeople(W);
		if (!GFollowAfterPhysics) Follow(W, PC, Dt);
		if (!Pending(W, PC)) return true;
		for (TStrongObjectPtr<UTextureRenderTarget2D>& T : Eaten) UKismetRenderingLibrary::ClearRenderTarget2D(W, T.Get(), FLinearColor::Black);
		if (!Name.IsEmpty()) { Fr.Add(Dt * 1000.f); Gp.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); Rn.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime)); Gm.Add(FPlatformTime::ToMilliseconds(GGameThreadTime)); }
		if (Need > 0)
		{
			if (Was.Num() >= Need) { ADP_LOG(TEXT("Views: %d people are about"), Was.Num()); Need = 0; Until = 0.0; }
			else if (FPlatformTime::Seconds() >= Until && bPeopleSoft) { ADP_WARN(TEXT("Views: only %d people about instead of %d - going on"), Was.Num(), Need); Need = 0; Until = 0.0; }
			else if (FPlatformTime::Seconds() >= Until) { ADP_ERROR(TEXT("Views: FAILED - %d people about instead of %d, the run ends here"), Was.Num(), Need); Finish(false); FPlatformMisc::RequestExit(false); return false; }
		}
		if (JetWaitJi != INDEX_NONE)
		{
			AJetwayRigs* Jw = AJetwayRigs::Get(W); const bool bDk = Jw && Jw->State(JetWaitJi) == AJetwayRigs::EState::Docked;
			if (!bDk && FPlatformTime::Seconds() < JetWaitEnd) return true;
			if (bDk) ADP_LOG(TEXT("Views: jetway %d docked"), JetWaitJi); else { ADP_WARN(TEXT("Views: jetway %d still not docked - going on"), JetWaitJi); bMissing = true; }
			JetWaitJi = INDEX_NONE;
		}
		if (!FlightRunway.IsEmpty())   // (flight takeoff|land held until the runway is free)
		{
			const double Now = FPlatformTime::Seconds();
			if (Now < NextLook) return true;
			NextLook = Now + 0.5;
			if (ASimTraffic::RunwayBusy(W) && Now < FlightRunwayEnd) return true;
			TArray<FString> V; FlightRunway.ParseIntoArrayWS(V);
			const bool bOff = V.Num() > 1 && V[1] == TEXT("takeoff");
			FString Reg; FVector Gro, Gdr; bool bGateNear = false;   // (flight land a320 <s> gate <n>)
			if (!bOff && V.Num() > 5 && V[4] == TEXT("gate")) { APaxFlow* Pg = APaxFlow::Get(W); AJetwayRigs* Jg = AJetwayRigs::Get(W); const int32 Jgi = Pg ? Pg->GateJetway(FCString::Atoi(*V[5])) : INDEX_NONE; bGateNear = Jg && Jgi != INDEX_NONE && Jg->Frame(Jgi, Gro, Gdr); }
			if (ASimTraffic::TestMove(W, bOff, V.Num() > 3 ? FCString::Atof(*V[3]) : 20.f, Reg, bGateNear ? &Gdr : nullptr)) ADP_LOG(TEXT("Views: %s %s (look at it by %s) - spawned after the runway came free"), *Reg, bOff ? TEXT("takes off") : TEXT("on final"), *Reg);
			else { ADP_WARN(TEXT("Views: %s left out (the runway stayed busy for 120 s or the model failed)"), *FlightRunway); bMissing = true; }
			FlightRunway.Reset(); NextLook = 0.0;
		}
		if (!FlightReg.IsEmpty())   // (flightwait: a cheap look at the test aircraft's phase twice a second)
		{
			ADP_PERF_SCOPE("views: flightwait", 1.f);
			const double Now = FPlatformTime::Seconds();
			if (Now < NextLook && Now < FlightEnd) return true;
			NextLook = Now + 0.5;
			const FString Ph = ASimTraffic::TestPhase(W, FlightReg);
			bool bNearIt = false;   // (near<m>: within that of its stand's stop)
			for (const FString& Fw : FlightWords) if (Fw.StartsWith(TEXT("near"))) { const float Ds = ASimTraffic::TestToStand(W, FlightReg); if (Ds >= 0.f && Ds <= FCString::Atof(*Fw.Mid(4)) && (Ph == TEXT("taxiin") || Ph == TEXT("stand"))) bNearIt = true; }
			if (bNearIt) ADP_LOG(TEXT("Views: %s is near its stand (%.0f m)"), *FlightReg, ASimTraffic::TestToStand(W, FlightReg));
			else if (FlightWords.Contains(Ph)) ADP_LOG(TEXT("Views: %s is at %s"), *FlightReg, *Ph);
			else if (Ph == TEXT("gone")) ADP_WARN(TEXT("Views: subject missing: %s is not there (waited for %s)"), *FlightReg, *FString::Join(FlightWords, TEXT("|")));
			else if (Now < FlightEnd) return true;
			else ADP_WARN(TEXT("Views: %s did not reach %s in time - it is at %s"), *FlightReg, *FString::Join(FlightWords, TEXT("|")), *Ph);
			FlightReg.Reset(); NextLook = 0.0;
		}
		if (SpeechWaitEnd > 0.0)   // (waitspeech: the line said, then a breath)
		{
			const double Now = FPlatformTime::Seconds(); const ADPCrewVoice::FSpeechNow Sn = ADPCrewVoice::SpeechNow();
			bool bOpen = Sn.Open > 0; double Ends = Sn.EndsAt; const AActor* Wh = bSpeechWaitAll ? nullptr : SpeechWaitWho.Get();
			if (Wh) ADPCrewVoice::SpeechOf(Wh, bOpen, Ends);
			const bool bBegun = bSpeechWaitBusy || bOpen || Ends > SpeechWaitT;
			if (bBegun && !bOpen && Now > Ends + SpeechWaitTail) ADP_LOG(TEXT("Views: said (%s), %.1f s after the step"), Wh ? *Wh->GetName() : TEXT("all"), Now - SpeechWaitT);
			else if (Now < SpeechWaitEnd) return true;
			else ADP_WARN(TEXT("Views: waitspeech - %s after %.0f s (%s)"), bBegun ? TEXT("still talking") : TEXT("nothing said"), Now - SpeechWaitT, Wh ? *Wh->GetName() : TEXT("all"));
			SpeechWaitEnd = 0.0; Until = 0.0;
		}
		if (TalkEnd > 0.0)   // (talkcuts: a close-up on each new speaker, until all is quiet)
		{
			const double Now = FPlatformTime::Seconds(); AActor* Wh = nullptr; int32 Nn = 0;
			const FString WasFor = VoiceWaitFor; VoiceWaitFor = TalkFor;
			while (ADPCrewVoice::SpeakerAfter(TalkMark, Wh, &Nn))
			{
				TalkMark = Nn;
				if (!Wh || Wh->IsHidden() || !VoiceFits(W, Wh)) continue;
				TalkLast = Now; if (!TalkPend.Contains(Wh)) { TalkPend.Add(Wh); TalkPendHeard.Add(false); }
			}
			VoiceWaitFor = WasFor;
			// (a reply is asked while the other one still speaks - CrewVoice Reply: the cut comes when it is heard, not asked)
			// (owner 11-29: the camera is on the next speaker just BEFORE they speak - their reply made and waiting, the one in the
			//  close-up finished - and never leaves anyone in the middle of a line; one who said it all while another spoke is passed over)
			TalkPendHeard.SetNum(TalkPend.Num());
			bool bCurO = false; double CurEn = 0.0; if (AActor* Cf = FaceCamWho.Get()) ADPCrewVoice::SpeechOf(Cf, bCurO, CurEn);
			const bool bCurTalks = bFaceCam && FaceCamWho.IsValid() && CurEn > Now;
			for (int32 k = 0; k < TalkPend.Num(); ++k)
			{
				AActor* Tp = TalkPend[k].Get(); if (!Tp) { TalkPend.RemoveAt(k); TalkPendHeard.RemoveAt(k); --k; continue; }
				bool bO = false; double En = 0.0; ADPCrewVoice::SpeechOf(Tp, bO, En);
				if (bO) TalkLast = Now;
				const bool bReady = ADPCrewVoice::SpeechReady(Tp), bPlays = En > Now;
				if (bPlays) TalkPendHeard[k] = true;
				if (!bReady && !bPlays) { if (TalkPendHeard[k] && !bO) { TalkPend.RemoveAt(k); TalkPendHeard.RemoveAt(k); --k; } continue; }   // (not made yet / already said)
				if (Tp == FaceCamWho.Get() && bFaceCam) { TalkPend.RemoveAt(k); TalkPendHeard.RemoveAt(k); --k; continue; }
				if (bCurTalks) continue;   // (the one in the close-up still speaks)
				TalkPend.RemoveAt(k); TalkPendHeard.RemoveAt(k); --k;
				{ ++TalkCuts; ADP_LOG(TEXT("Views: talk - %s speaks, the camera cuts to them (cut %d)"), *Tp->GetName(), TalkCuts); FaceOn(W, PC, Tp, 4.5, TEXT("talk"), FaceCamWho.Get()); break; }   // (a slow push-in while they speak; one cut a frame)
			}
			if (AActor* Fc = FaceCamWho.Get()) { bool bO = false; double En = 0.0; ADPCrewVoice::SpeechOf(Fc, bO, En); if (bO || En > Now) TalkLast = Now; }
			if (Now < TalkEnd && Now - TalkLast < TalkQuiet) return true;
			ADP_LOG(TEXT("Views: talk over - %d cuts between the speakers (%s)"), TalkCuts, Now >= TalkEnd ? TEXT("its time is up") : TEXT("all quiet"));
			TalkEnd = 0.0; Until = 0.0;
		}
		if (VoiceWaitEnd > 0.0)   // (untilvoice: somebody starts a line)
		{
			const double Now = FPlatformTime::Seconds(); AActor* Wh = nullptr; int32 Nn = 0; bool bGot = false;
			while (!bGot && ADPCrewVoice::SpeakerAfter(VoiceWaitMark, Wh, &Nn)) { VoiceWaitMark = Nn; bGot = VoiceFits(W, Wh); }
			if (bGot && Wh) { VoiceWho = Wh; bVoiceFresh = true; ADP_LOG(TEXT("Views: %s starts a line (%s), %.1f s after the step"), *Wh->GetName(), *VoiceWaitFor, Now - (VoiceWaitEnd - VoiceWaitSec)); }
			else if (bGot) ADP_LOG(TEXT("Views: the announcer starts a line"));
			else if (Now < VoiceWaitEnd) return true;
			else { VoiceWho.Reset(); ADP_WARN(TEXT("Views: untilvoice - nobody (%s) started a line in time"), *VoiceWaitFor); }
			VoiceWaitEnd = 0.0; Until = 0.0;
		}
		if (!Waits.IsEmpty())   // (until)
		{
			FSub S; const double Now = FPlatformTime::Seconds();
			if (Now < NextLook && Now < Until) return true;
			NextLook = Now + 1.0;
			if (FindSub(W, Waits, bHeld ? Want : PC->PlayerCameraManager->GetCameraLocation(), S)) SubLog(S);
			else if (Now < Until) return true;
			else ADP_WARN(TEXT("Views: %s did not come"), *Waits);
			Waits.Reset(); Until = 0.0;
		}
		if (FPlatformTime::Seconds() < Until) return true;
		if (ShotAt > 0)   // (shot4k: three seconds for the streaming, then the picture, then two more)
		{
			const FString Png = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/run") / (Shot + TEXT(".png")));
			if (ShotAt == 1 && FParse::Param(FCommandLine::Get(), TEXT("ViewsNoShots")))   // (the video run: the same holds, no picture)
			{ ADP_LOG(TEXT("Views: picture %s not taken (video run)"), *Shot); ShotAt = 2; Until = FPlatformTime::Seconds() + 2.0; return true; }
			if (ShotAt == 1)
			{
				// (the window already 4K: the picture straight from the screen. HighResShot draws the scene a second time with
				//  its own 4K buffers - +850 MB at once, and on the 8 GB card that killed the game silently at the town hub 11-28)
				FVector2D Vs(0, 0); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Vs);
				// (and the 4K redraw needs about 2 GB more: with less free than that the picture is the screen's own size -
				//  each 11-28 town-hub death came 2-3 s after a redraw took the 8 GB card to 7.8 GB)
				const ADPGraphicsMemory::FNow VMem = ADPGraphicsMemory::Now();
				const bool bScreen = (Vs.X >= 3840 && Vs.Y >= 2160) || (VMem.bKnown && VMem.BudgetMB - VMem.UsedMB < 2200);
				if (bScreen) FScreenshotRequest::RequestScreenshot(Png, false, false);
				else PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 3840x2160 filename=\"%s\""), *Png));
				ADP_LOG(TEXT("Views: picture %s (%s; %s)"), *Png, bScreen ? (Vs.X >= 3840 && Vs.Y >= 2160 ? TEXT("from the screen") : TEXT("from the screen, its own size: too little graphics memory free for the 4K redraw")) : TEXT("drawn again at 4K"), *ADPGraphicsMemory::Line());
				ShotAt = 2; Until = FPlatformTime::Seconds() + 2.0; return true;
			}
			// (the 4K redraw's buffers stay in Unreal's render-target pool; with the next scene on top the 8 GB card ran out at
			//  the following camera cut - 11-28, five runs. Freed here, before the next shot.)
			ENQUEUE_RENDER_COMMAND(ADPViewsFreeShotTargets)([](FRHICommandListImmediate&) { GRenderTargetPool.FreeUnusedResources(); });
			FlushRenderingCommands();
			ADP_LOG(TEXT("Views: the picture's buffers freed (%s)"), *ADPGraphicsMemory::Line());
			ShotAt = 0; if (!bSub) FreeFov(PC);
			if (!IFileManager::Get().FileExists(*Png)) ADP_WARN(TEXT("Views: the picture %s is not written yet"), *Shot);
		}
		if (TalkAt > 0)   // (they are before you: E)
		{
			TalkAt = 0; AADPPeople* Pp = AADPPeople::Get(W); AADPHUD* Hd = Cast<AADPHUD>(PC->GetHUD());
			FVector Eye; FRotator Lk; PC->GetPlayerViewPoint(Eye, Lk); FHitResult H; const FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsCam), false, PC->GetPawn());
			const bool bHit = W->LineTraceSingleByChannel(H, Eye, Eye + Lk.Vector() * 290.0, ECC_Visibility, Q);
			if (Pp && Hd && ((bHit && Pp->Find(H.GetActor())) || (!bHit && Pp->Beside(PC->GetPawn())))) Hd->Interact();
			if (Pp && Pp->MenuOpen()) { bHeld = false; ADP_LOG(TEXT("Views: talk open with %s"), *Pp->MenuTitle); Until = FPlatformTime::Seconds() + 3.0; return true; }
			bMissing = true; ADP_WARN(TEXT("Views: subject missing: the talk did not open (%s)"), bHit && H.GetActor() ? *H.GetActor()->GetName() : TEXT("nobody before you"));
		}
		if (!Name.IsEmpty()) { Report(*Name); Name.Reset(); bFollow = false; }
		if (At >= Steps.Num()) { Finish(true); return false; }
		const FString L = Steps[At++].TrimStartAndEnd();
		{
			// (owner 11-29: never cut away from the one in the close-up while they still speak - the next camera step waits, 15 s at most)
			FString Kc, Ac; if (!L.Split(TEXT(" "), &Kc, &Ac)) Kc = L;
			const bool bCamStep = Kc == TEXT("view") || Kc == TEXT("fly") || Kc == TEXT("look") || Kc == TEXT("rel") || Kc == TEXT("follow") || Kc == TEXT("chase") || Kc == TEXT("face") || Kc == TEXT("drift") || Kc == TEXT("orbit") || Kc == TEXT("gatewin") || Kc == TEXT("shotcam") || (Kc == TEXT("jetway") && Ac.Contains(TEXT(" cam")));
			const AActor* Fw = FaceCamWho.Get(); const double Nw = FPlatformTime::Seconds();
			bool bFwO = false; double FwEn = 0.0; if (bCamStep && bFaceCam && Fw) ADPCrewVoice::SpeechOf(Fw, bFwO, FwEn);
			if (bCamStep && bFaceCam && Fw && FwEn > Nw && (CamHoldSince <= 0.0 || Nw - CamHoldSince < 15.0))
			{
				if (CamHoldSince <= 0.0) { CamHoldSince = Nw; ADP_LOG(TEXT("Views: %s waits - %s is still speaking (%.1f s left)"), *L, *Fw->GetName(), FwEn - Nw); }
				--At; Until = Nw + 0.05; return true;
			}
			CamHoldSince = 0.0;
		}
		if (IsSec(L))   // (a section begins: the one before is finished)
		{
			const FString Id = SecId(L);
			if (!CurSec.IsEmpty()) Progress(CurSec, SecTag(Id));
			CurSec = Id; ADPPerfLog::Mark(TEXT("Views section ") + Id);
			return true;
		}
		if (!L.IsEmpty() && !L.StartsWith(TEXT("#")) && !L.StartsWith(TEXT("wait"))) ADPPerfLog::Mark(TEXT("Views: ") + L);   // (a STALL then is named by it)
		FString K, A; if (!L.Split(TEXT(" "), &K, &A)) K = L;
		TArray<FString> V; A.ParseIntoArrayWS(V);
		if (Cast<AFireTruck>(PC->GetPawn()) && (K == TEXT("view") || K == TEXT("fly") || K == TEXT("look") || K == TEXT("rel") || K == TEXT("shotcam") || (K == TEXT("jetway") && A.Contains(TEXT(" cam")))))
		{ ADP_WARN(TEXT("Views: %s left out - the camera is in the fire truck (fire park first)"), *L); return true; }
		if (K == TEXT("view") || K == TEXT("fly") || K == TEXT("look") || K == TEXT("rel") || K == TEXT("follow") || K == TEXT("talk") || K == TEXT("coachdoor") || K == TEXT("chase") || K == TEXT("face") || K == TEXT("drift") || K == TEXT("gatewin") || (K == TEXT("jetway") && A.Contains(TEXT(" cam")))) { bOrbit = false; bChase = false; bFaceCam = false; bDriftCam = false; bCutNow = K != TEXT("fly") && K != TEXT("drift") && K != TEXT("follow"); }
		if ((K == TEXT("view") && V.Num() >= 5) || (K == TEXT("fly") && V.Num() >= 6))
		{
			FVector To(FCString::Atof(*V[0]) * 100.f, -FCString::Atof(*V[2]) * 100.f, FCString::Atof(*V[1]) * 100.f);
			bSub = bRel = bMissing = false; FreeFov(PC);
			AboveGround(W, To, PC->GetPawn(), K + TEXT(" ") + A);
			if (K == TEXT("view") && Solid(W, To, PC->GetPawn())) { ADP_WARN(TEXT("Views: %s is inside something - left out"), *A); bMissing = true; return true; }
			From = PC->PlayerCameraManager->GetCameraLocation(); RotFrom = Rot;
			Want = To;
			Rot = FRotator(FCString::Atof(*V[4]), FCString::Atof(*V[3]), 0.f); bHeld = true; FlyLen = 0.0;
			if (K == TEXT("fly")) { FlyLen = FCString::Atof(*V[5]); FlyStart = FPlatformTime::Seconds(); FlyPlan(W, PC->GetPawn(), K + TEXT(" ") + A); BeginMeasure(FlyLen, TEXT("fly to ") + A); }
			else ADP_LOG(TEXT("Views: at %s"), *A);
		}
		else if (K == TEXT("cmd")) { ADP_LOG(TEXT("Views: %s"), *A); PC->ConsoleCommand(A); }
		else if (K == TEXT("hideui")) { if (AADPHUD* H = Cast<AADPHUD>(PC->GetHUD())) H->TestHide(); PC->ConsoleCommand(TEXT("DisableAllScreenMessages")); ADP_LOG(TEXT("Views: interface and screen messages hidden")); }
		else if (K == TEXT("look") && V.Num() > 3)
		{
			const FString Nm = FString::JoinBy(TArrayView<FString>(V).RightChop(3), TEXT(" "), [](const FString& Word) { return Word; });
			bSub = bRel = false; bMissing = true; FreeFov(PC); FVector C; FSub S;
			if (!bHeld) Want = PC->PlayerCameraManager->GetCameraLocation();
			if (!FindSub(W, Nm, Want, S)) ADP_WARN(TEXT("Views: subject missing: %s is not there"), *Nm);
			else if (!LookFrom(W, PC->GetPawn(), S, FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2]), C)) { SubLog(S); ADP_WARN(TEXT("Views: subject missing: no clear view of %s"), *Nm); }
			else
			{
				SubLog(S); Sub = S; Arm.Reset(); LookOff = C - S.Box.GetCenter(); Want = C; Rot = (-LookOff).Rotation(); bSub = bHeld = true; bMissing = bFollow = false; FlyLen = 0.0; LockFov(PC, 60.f);
				ADP_LOG(TEXT("Views: at %.1f %.1f %.1f %.0f %.0f"), C.X / 100.0, C.Z / 100.0, -C.Y / 100.0, Rot.Yaw, Rot.Pitch);
			}
		}
		else if (K == TEXT("rel") && V.Num() > 5)
		{
			const FString Nm = FString::JoinBy(TArrayView<FString>(V).RightChop(5), TEXT(" "), [](const FString& Word) { return Word; });
			bSub = bRel = false; bMissing = true; FreeFov(PC); FSub S;
			if (!bHeld) Want = PC->PlayerCameraManager->GetCameraLocation();
			if (!FindSub(W, Nm, Want, S) || !S.Who.IsValid()) ADP_WARN(TEXT("Views: subject missing: %s is not there"), *Nm);
			else
			{
				const FVector RelTo(FCString::Atof(*V[0]) * 100.0, -FCString::Atof(*V[1]) * 100.0, FCString::Atof(*V[2]) * 100.0);
				const FVector C = FTransform(S.Who->GetActorRotation(), S.Who->GetActorLocation()).TransformPosition(RelTo);
				if (Around(C - FVector(0, 0, 120), 45.0) > 0) ADP_WARN(TEXT("Views: subject missing: somebody is where the camera goes in %s"), *Nm);
				else { SubLog(S); Sub = S; RelAt = RelTo; RelRot = FRotator(FCString::Atof(*V[4]), -FCString::Atof(*V[3]), 0.0); bSub = bRel = bHeld = true; bMissing = bFollow = false; FlyLen = 0.0; KeepSub(W, PC->GetPawn()); LockFov(PC, 90.f); }
			}
		}
		else if (K == TEXT("orbit") && V.Num() > 5)   // orbit <metres> <from deg> <to deg> <height m over its foot, g<m>: over the ground> <seconds> <name>
		{
			const FString Nm = FString::JoinBy(TArrayView<FString>(V).RightChop(5), TEXT(" "), [](const FString& Word) { return Word; });
			bSub = bRel = bOrbit = false; bMissing = true; FreeFov(PC); FSub S;
			if (!bHeld) Want = PC->PlayerCameraManager->GetCameraLocation();
			if (!FindSub(W, Nm, Want, S) || !S.Who.IsValid()) ADP_WARN(TEXT("Views: subject missing: %s is not there"), *Nm);
			else
			{
				const AActor* Own = S.Who.Get(); const FTransform X(Own->GetActorRotation(), Own->GetActorLocation());
				Sub = S; SubLog(S); OrbitLocal = X.InverseTransformPosition(S.Box.GetCenter()); OrbitFoot = S.Box.Min.Z - S.Box.GetCenter().Z;
				OrbitDist = FMath::Max(3.0, FCString::Atod(*V[0])); OrbitFrom = FCString::Atod(*V[1]); OrbitTo = FCString::Atod(*V[2]);
				FString Hs = V[3]; bOrbitGround = Hs.RemoveFromStart(TEXT("g")); OrbitHigh = FCString::Atod(*Hs);
				OrbitSec = FCString::Atod(*V[4]); OrbitT0 = FPlatformTime::Seconds();
				bSub = bHeld = bOrbit = true; bMissing = bFollow = false; FlyLen = 0.0;
				Want = S.Box.GetCenter() + NoseOf(Own).RotateAngleAxis(OrbitFrom, FVector::UpVector) * (OrbitDist * 100.0) + FVector(0, 0, OrbitFoot + OrbitHigh * 100.0);   // (placed at once, then kept clear)
				Arm.Reset(); OrbitCam(W, PC->GetPawn(), Own); LockFov(PC, 60.f);
				ADP_LOG(TEXT("Views: orbit round %s, %.0f m, %.0f to %.0f deg from its nose in %.0f s, %s%.1f m up"), *Nm, OrbitDist, OrbitFrom, OrbitTo, OrbitSec, bOrbitGround ? TEXT("ground + ") : TEXT(""), OrbitHigh);
			}
		}
		else if (K == TEXT("sound") && V.Num())   // sound record <name> / sound stop: the game's own mix to F:/ADP-Export/airplane-test/<name>.wav (-RecordAudio)
		{
			if (!FParse::Param(FCommandLine::Get(), TEXT("RecordAudio"))) ADP_LOG(TEXT("Views: %s - no -RecordAudio, not recorded"), *L);
			else if (V[0] == TEXT("record") && !bSoundRec)
			{
				SoundName = V.Num() > 1 ? V[1] : FString(TEXT("game-sound"));
				UAudioMixerBlueprintLibrary::StartRecordingOutput(W, 3600.f, nullptr); bSoundRec = true;
				ADP_LOG(TEXT("Views: SOUND RECORDING STARTS %s at unix ms %lld"), *SoundName, (FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond);
			}
			else if (V[0] == TEXT("stop")) StopSound(W);
		}
		else if (K == TEXT("until") && V.Num() > 1) { FString Sec; A.Split(TEXT(" "), &Sec, &Waits); Waits.TrimStartAndEndInline(); NextLook = 0.0; Until = FPlatformTime::Seconds() + FCString::Atof(*V[0]); }
		else if (K == TEXT("shot4k") && V.Num())
		{
			if (bMissing) { ADP_WARN(TEXT("Views: picture %s left out, its subject is missing"), *V[0]); return true; }
			Shot = V[0]; ShotAt = 1; Until = FPlatformTime::Seconds() + 3.0;
			const AADPPeople* Pp = AADPPeople::Get(W);
			if (!bSub && !(Pp && Pp->MenuOpen())) LockFov(PC, 80.f);   // (the window's own is as wide as two screens)
		}
		else if (K == TEXT("talk"))
		{
			bSub = bRel = bFollow = false; bMissing = true; FreeFov(PC); FlyLen = 0.0;
			AADPPeople* Pp = AADPPeople::Get(W); const FVector Was1 = Want, You = bHeld ? Want : PC->PlayerCameraManager->GetCameraLocation(); const FRotator Rot1 = Rot;
			TArray<AActor*> By;
			if (Pp)
				for (const AADPPeople::FWho& Q : Pp->Everyone())
				{
					AActor* Pa = Q.A.Get(); if (!Pa || Pa->IsHidden() || Q.bUnruly || Pp->IsHeld(Pa)) continue;
					const FVector* Sp = Going.Find(Pa); if (!Sp || Sp->Size2D() < 10.0) By.Add(Pa);
				}
			By.Sort([&You](const AActor& One, const AActor& Two) { return FVector::DistSquared(One.GetActorLocation(), You) < FVector::DistSquared(Two.GetActorLocation(), You); });
			for (int32 i = 0; i < FMath::Min(8, By.Num()) && !TalkAt; ++i)
				if (TalkSpot(W, PC->GetPawn(), By[i])) { TalkAt = 1; bHeld = true; bMissing = false; Until = FPlatformTime::Seconds() + 1.5; ADP_LOG(TEXT("Views: talk: before %s"), *By[i]->GetName()); }
			if (!TalkAt) { Want = Was1; Rot = Rot1; ADP_WARN(TEXT("Views: subject missing: nobody to talk to (%d stand)"), By.Num()); }
		}
		else if (K == TEXT("talkend"))
		{
			AADPPeople* Pp = AADPPeople::Get(W); AADPHUD* Hd = Cast<AADPHUD>(PC->GetHUD());
			if (Pp && Hd && Pp->MenuOpen()) Hd->Interact();
			if (Pp && Pp->MenuOpen()) { ADP_WARN(TEXT("Views: E did not end the talk")); Pp->Close(); }
			Until = FPlatformTime::Seconds() + 2.5;
		}
		else if (K == TEXT("lives")) Lives(W);
		else if (K == TEXT("weather") && A == TEXT("live")) ASunClock::ReleaseTheme();
		else if (K == TEXT("hour") && A == TEXT("live")) { ASunClock::HourOverride = -1.f; ASunClock::DayOverride = -1; ASunClock::Refresh(); }
		else if (K == TEXT("hour")) { if (ASunClock::DayOverride < 0) ASunClock::DayOverride = 172; ASunClock::HourOverride = FCString::Atof(*A); ASunClock::Refresh(); }
		else if (K == TEXT("day")) { ASunClock::DayOverride = FCString::Atoi(*A); ASunClock::Refresh(); }
		else if (K == TEXT("weather")) { if (!ASunClock::ManualWeatherAllowed()) ADP_WARN(TEXT("Views: the weather is live here, it can not be set")); ASunClock::HoldTheme(FCString::Atoi(*A)); ADP_LOG(TEXT("Views: weather %s"), ASunClock::ThemeName(ASunClock::Theme)); }
		else if (K == TEXT("wait")) Until = FPlatformTime::Seconds() + FCString::Atof(*A);
		else if (K == TEXT("measure") && V.Num()) { FString S, N; const bool bN = A.Split(TEXT(" "), &S, &N); BeginMeasure(FCString::Atof(*V[0]), bN ? N : A); }
		else if (K == TEXT("gpu")) { PC->ConsoleCommand(TEXT("ProfileGPU")); Until = FPlatformTime::Seconds() + 2.0; }
		else if (K == TEXT("hmi") && V.Num())
		{
			AADPHUD* H = Cast<AADPHUD>(PC->GetHUD());
			if (H && V[0] == TEXT("close")) H->EndHmi();
			else if (H) { bHeld = false; APaxFlow* Pg = APaxFlow::Get(W); H->OpenHmi(V[0].StartsWith(TEXT("g")) && Pg ? Pg->GateJetway(FCString::Atoi(*V[0].Mid(1))) : FCString::Atoi(*V[0])); if (AJetwayHmi* M = AJetwayHmi::Get(W); M && V.Num() > 1) M->Command(TEXT("tab:") + V[1]); }
			ADP_LOG(TEXT("Views: hmi %s"), *A);
		}
		else if (K == TEXT("eat"))
		{
			for (int32 Mb = FCString::Atoi(*A); Mb > 0; Mb -= 128)
			{
				UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>(); T->InitCustomFormat(4096, 4096, PF_FloatRGBA, true); T->UpdateResourceImmediate(true);
				Eaten.Add(TStrongObjectPtr<UTextureRenderTarget2D>(T));
			}
			ADP_LOG(TEXT("Views: %s MB taken; %s"), *A, *ADPGraphicsMemory::Line());
		}
		else if (K == TEXT("speed") && V.Num())
		{
			if (UADPSim* S = UADPSim::Get(W)) S->SetSpeed(FCString::Atof(*V[0]));
			UGameplayStatics::SetGlobalTimeDilation(W, V.Num() > 1 ? FCString::Atof(*V[1]) : 1.f); ADP_LOG(TEXT("Views: speed %s"), *A);
		}
		else if (K == TEXT("part") && V.Num() > 1)
		{
			// (one part of everyone off or on: what it costs - all, face, body, hair, shadow, clothes)
			const bool bOn = FCString::Atoi(*V[1]) != 0; const FString Wh = V[0]; int32 N = 0;
			if (AADPPeople* P = AADPPeople::Get(W)) for (const AADPPeople::FWho& Q : P->Everyone()) if (AActor* Pa = Q.A.Get())
			{
				TArray<UPrimitiveComponent*> Ps; Pa->GetComponents<UPrimitiveComponent>(Ps);
				for (UPrimitiveComponent* C : Ps)
				{
					const FString Cn = C->GetName(), Cl = C->GetClass()->GetName();
					const bool bHair = Cl.Contains(TEXT("Groom")), bFace = Cn.StartsWith(TEXT("Face")), bBody = Cn.StartsWith(TEXT("Body"));
					if (Wh == TEXT("shadow")) { C->SetCastShadow(bOn); ++N; }
					else if (Wh == TEXT("all") || (Wh == TEXT("hair") && bHair) || (Wh == TEXT("face") && bFace) || (Wh == TEXT("body") && bBody) || (Wh == TEXT("clothes") && !bHair && !bFace && !bBody)) { C->SetHiddenInGame(!bOn); ++N; }
				}
			}
			ADP_LOG(TEXT("Views: part %s %d (%d parts)"), *Wh, bOn ? 1 : 0, N);
		}
		else if (K == TEXT("people") && V.Num() > 1) { Need = FCString::Atoi(*V[0]); Until = FPlatformTime::Seconds() + FCString::Atof(*V[1]); bPeopleSoft = V.Num() > 2 && V[2] == TEXT("soft"); }   // (soft: fewer only warns)
		else if ((K == TEXT("follow") || K == TEXT("feet")) && V.Num() > (K == TEXT("feet") ? 1 : 0))
		{
			Where = K == TEXT("feet") ? FString(*V[1]) : FString();   // (feet <seconds> <landside, hall, apron, upstairs> <name>)
			FString S2, N2; const bool bN = A.Split(TEXT(" "), &S2, &N2);
			bSub = bRel = false; FreeFov(PC);
			if (!NextSubject()) ADP_WARN(TEXT("Views: nobody walks (%d people)"), Was.Num());
			if (Subject.IsValid() || !Where.IsEmpty()) { Want = PC->PlayerCameraManager->GetCameraLocation(); bHeld = bFollow = true; FlyLen = 0.0; }
			BeginMeasure(FCString::Atof(*V[0]), bN ? N2 : A);
		}
		else if (K == TEXT("textures"))
		{
			// how sharp the textures of these kit materials are just now (to-do 248)
			for (const FString& N : V)
				if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/Kit/MI_%s.MI_%s"), *N, *N)))
				{
					TArray<UTexture*> Tx; M->GetUsedTextures(Tx); FString Ln;
					for (UTexture* T : Tx) if (UTexture2D* T2 = Cast<UTexture2D>(T)) Ln += FString::Printf(TEXT(" %s %d of %d%s"), *T2->GetName(), T2->GetSizeX() >> FMath::Max(0, T2->GetNumMips() - T2->GetNumResidentMips()), T2->GetSizeX(), T2->IsStreamable() ? TEXT("") : TEXT(" (always)"));
					ADP_LOG(TEXT("Views: textures of %s:%s"), *N, *Ln);
				}
				else ADP_WARN(TEXT("Views: MI_%s is missing"), *N);
		}
		else if (K == TEXT("census"))
		{
			// how many instances of each mesh are in the distance field scene (its buffers are sized by them)
			TMap<FString, FIntPoint> By; int64 All = 0, Df = 0, Tiny = 0;
			for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
			{
				UStaticMeshComponent* C = *It;
				if (C->GetWorld() != W || !C->IsRegistered() || !C->IsVisible() || !C->GetStaticMesh()) continue;
				const UInstancedStaticMeshComponent* I = Cast<UInstancedStaticMeshComponent>(C);
				const int32 Nn = I ? I->GetInstanceCount() : 1; All += Nn;
				if (!C->bAffectDistanceFieldLighting) continue;
				const float Rad = C->GetStaticMesh()->GetBounds().SphereRadius;
				Df += Nn; if (Rad < 15.f) Tiny += Nn;
				FIntPoint& E = By.FindOrAdd(FString::Printf(TEXT("%s / %s %s r=%.0f"), C->GetOwner() ? *C->GetOwner()->GetClass()->GetName() : TEXT("-"), *C->GetStaticMesh()->GetName(), C->bAffectDynamicIndirectLighting ? TEXT("lumen") : TEXT("-"), Rad));
				E.X += Nn; ++E.Y;
			}
			By.ValueSort([](const FIntPoint& P, const FIntPoint& Q) { return P.X > Q.X; });
			ADP_LOG(TEXT("Views: census %lld instances, %lld in the distance fields (%lld under 15 cm)"), All, Df, Tiny);
			int32 k = 0; for (const auto& E : By) { if (++k > 40) break; ADP_LOG(TEXT("Views: census %7d in %4d  %s"), E.Value.X, E.Value.Y, *E.Key); }
		}
		else if (K == TEXT("shot")) FScreenshotRequest::RequestScreenshot(A, false, false);
		else if (K == TEXT("shotui")) FScreenshotRequest::RequestScreenshot(A, true, false);   // (with the stats on it)
		else if (K == TEXT("park"))
		{
			TActorIterator<AAirfield> F(W);
			if (!F) { ADP_WARN(TEXT("Views: no airfield, nothing parked")); return true; }
			TSet<FName> Taken; TSet<ABabylonModel*> Before;
			for (TActorIterator<ABabylonModel> It(W); It; ++It) { Before.Add(*It); Taken.Append(It->Tags); }
			FAirfieldData Free = F->Data();
			Free.Stands.RemoveAll([&](const FAirfieldData::FStand& St) { return St.bRemote || Taken.Contains(FName(*(St.Id + TEXT("/A320")))); });
			const int32 N = ADPParked::Place(W, Free);
			for (TActorIterator<ABabylonModel> It(W); It; ++It) if (!Before.Contains(*It)) ForPicture.Add(*It);
			ADP_LOG(TEXT("Views: %d aircraft parked for the picture"), N);
		}
		else if (K == TEXT("parkoff")) { for (const auto& M : ForPicture) if (M.IsValid()) M->Destroy(); ForPicture.Reset(); }
		else if (K == TEXT("framegen"))
		{
			const bool bOn = A != TEXT("off");
			if (ADPFrameGen::Installed()) ADPFrameGen::SetActive(bOn); else ADP_WARN(TEXT("Views: framegen: not in place this start (AMD frame generation chosen?) - not switched"));
			ADP_LOG(TEXT("Views: frame generation asked %s - in place %d, on %d, %d shown per frame drawn"), bOn ? TEXT("ON") : TEXT("OFF"), ADPFrameGen::Installed() ? 1 : 0, ADPFrameGen::Enabled() ? 1 : 0, ADPFrameGen::Multiplier());
		}
		else if (K == TEXT("shots") || (K == TEXT("shotcam") && !Shots.Num()))
		{
			const FString F = FPaths::ProjectDir() / (K == TEXT("shots") ? A : FString(TEXT("Tools/views/camera-shots-1128.txt")));
			TArray<FString> Ls; FFileHelper::LoadFileToStringArray(Ls, *F); Shots.Reset();
			for (const FString& X : Ls) { FString Nm, Do; const FString T = X.TrimStartAndEnd(); if (!T.StartsWith(TEXT("#")) && T.Split(TEXT(" "), &Nm, &Do)) Shots.Add(Nm, Do.TrimStartAndEnd()); }
			ADP_LOG(TEXT("Views: %d camera shots from %s"), Shots.Num(), *F);
			if (K == TEXT("shotcam") && Shots.Num()) --At;   // (and the shot itself now)
			else if (K == TEXT("shotcam")) { ADP_WARN(TEXT("Views: no camera shots - %s left out"), *A); bMissing = true; }
		}
		else if (K == TEXT("shotcam"))
		{
			if (const FString* Do = Shots.Find(A)) { ADP_LOG(TEXT("Views: shot %s"), *A); Steps.Insert(*Do, At); }
			else { ADP_WARN(TEXT("Views: no camera shot called %s"), *A); bMissing = true; }
		}
		else if (K == TEXT("jetway") && V.Num() > 1)
		{
			AJetwayRigs* J = AJetwayRigs::Get(W); APaxFlow* Pf = APaxFlow::Get(W);
			if (V[0] == TEXT("beacons")) { AJetwayRigs::BeaconForce = V[1] == TEXT("on") ? 1 : -1; AJetwayRigs::bBeaconTest = V[1] == TEXT("flash"); ADP_LOG(TEXT("Views: jetway beacons %s"), *V[1]); return true; }
			// (the flow reads its gates a moment after it is made - 2026-11-28 gate4-area came too early: "no jetway here")
			if (Pf && !Pf->GatesReady() && JetTries < 40) { ++JetTries; --At; Until = FPlatformTime::Seconds() + 0.25; return true; }
			JetTries = 0;
			const int32 Ji = Pf ? Pf->GateJetway(FCString::Atoi(*V[0])) : INDEX_NONE;
			FVector Ro, Dr;
			if (!J || Ji == INDEX_NONE || !J->Frame(Ji, Ro, Dr)) { ADP_WARN(TEXT("Views: gate %s has no jetway here%s"), *V[0], Pf ? TEXT("") : TEXT(" (no passenger flow)")); bMissing = true; return true; }
			if (V[1] == TEXT("park")) { AJetwayRigs::Speed = 12.f; if (J->Undock(Ji)) ADP_LOG(TEXT("Views: jetway %d driving home"), Ji); else ADP_LOG(TEXT("Views: jetway %d not sent home: %s"), Ji, *AJetwayRigs::LastNote); }
			else if (V[1] == TEXT("untildocked")) { JetWaitJi = Ji; JetWaitEnd = FPlatformTime::Seconds() + (V.Num() > 2 ? FCString::Atof(*V[2]) : 60.0); }
			else if (V[1] == TEXT("dock")) { AJetwayRigs::Speed = 1.f; if (J->Dock(Ji)) ADP_LOG(TEXT("Views: jetway %d docking from rest, real speed"), Ji); else ADP_WARN(TEXT("Views: jetway %d does not dock: %s"), Ji, *AJetwayRigs::LastNote); }
			else if (V[1] == TEXT("cam") && V.Num() > 2)
			{
				const FVector Dir = (Dr - Ro).GetSafeNormal2D(), Perp(-Dir.Y, Dir.X, 0.f), Mj = (Ro + Dr) / 2.f; const double Sec = V.Num() > 3 ? FCString::Atof(*V[3]) : 0.0;
				const FString Lb = FString::Printf(TEXT("jetway %d %s"), Ji, *V[2]);
				if (V[2] == TEXT("wide")) { AimAt(W, PC, Mj + Perp * 3300.f + Dir * 1700.f + FVector(0, 0, 900), Mj + Dir * 1100.f - FVector(0, 0, 200), Sec, Lb); LockFov(PC, 55.f); }
				else if (V[2] == TEXT("side")) AimAt(W, PC, Mj + Perp * 1600.f + FVector(0, 0, 250), Mj, Sec, Lb);
				else if (V[2] == TEXT("cab") || V[2] == TEXT("cabin") || V[2] == TEXT("console"))
				{
					// (2026-11-28: the bridge and cab cameras stood in the passengers' path - "inside something". Now off to one side
					//  of the walk's own middle line, under the roof, the first spot that is clear and inside the tunnel)
					ADP_PERF_SCOPE("views: jetway camera spot (once a step)", 1.f);
					APawn* Me = PC->GetPawn(); FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewsJet), false, Me); FHitResult H;
					auto Floor = [&](FVector P) { if (W->LineTraceSingleByChannel(H, P + FVector(0, 0, 100.f), P - FVector(0, 0, 400.f), ECC_Visibility, Q)) P.Z = H.ImpactPoint.Z; return P; };
					auto Try = [&](const FVector& Base, const FVector& C) { return !Solid(W, C, Me) && !W->SweepSingleByChannel(H, Base, C, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(15.f), Q); };
					FVector Cam, Aim; bool bGot = false;
					if (V[2] == TEXT("console"))
					{
						FVector SM, N, Up; FVector2D Sz;
						if (J->ScreenView(Ji, SM, N, Up, Sz))
						{
							const FVector Rt = FVector::CrossProduct(Up, N).GetSafeNormal(); Aim = SM - Up * 25.f;   // (the screen and the hands on the controls below it)
							for (float D : {200.f, 160.f, 240.f, 130.f}) for (float Sd : {0.f, 60.f, -60.f}) if (!bGot) { const FVector C = SM + N * D + Up * 40.f + Rt * Sd; if (Try(SM + N * 30.f, C)) { Cam = C; bGot = true; } }
						}
					}
					else
					{
						TArray<FVector> Wl; Pf->JetwayLine(Ji, Wl); FVector Mid, Fw;
						if (Wl.Num() < 5 && J->CabView(Ji, Mid, Fw)) { Wl.Reset(); for (int32 k = 0; k <= 24; ++k) Wl.Add(Floor(FMath::Lerp(Mid + Fw.GetSafeNormal2D() * 95.f, FVector(Ro.X, Ro.Y, Mid.Z), k / 24.f))); }
						if (Wl.Num() >= 5)
						{
							int32 Km = 0, Kr = Wl.Num() - 1;   // (the line runs from the aircraft's door to the gate: the cab's middle, the rotunda)
							if (J->CabView(Ji, Mid, Fw)) for (int32 k = 0; k < Wl.Num(); ++k) { if (FVector::Dist2D(Wl[k], Mid) < FVector::Dist2D(Wl[Km], Mid)) Km = k; if (FVector::Dist2D(Wl[k], Ro) < FVector::Dist2D(Wl[Kr], Ro)) Kr = k; }
							const bool bBridge = V[2] == TEXT("cab");   // ("cab": along the bridge towards the gate, the walkers coming; "cabin": in the cab, after them into the door)
							const int32 B = bBridge ? Km + FMath::Max(2, int32((Kr - Km) * 0.3f)) : Km + 6;
							Aim = bBridge ? Wl[FMath::Min(B + 25, Wl.Num() - 1)] + FVector(0, 0, 110.f) : Wl[0] + FVector(0, 0, 100.f);
							for (int32 Sh : {0, 2, -2, 4}) for (float Sd : {70.f, -70.f, 55.f, -55.f, 40.f, -40.f}) for (float Hh : {205.f, 190.f, 220.f})
							{
								if (bGot) break;
								const int32 i = FMath::Clamp(B + Sh, 1, Wl.Num() - 2); const FVector Ln = (Wl[i + 1] - Wl[i - 1]).GetSafeNormal2D(), Rt(-Ln.Y, Ln.X, 0.f);
								const FVector F = Floor(Wl[i]), C = F + Rt * Sd + FVector(0, 0, Hh);
								if (Try(F + FVector(0, 0, Hh), C)) { Cam = C; bGot = true; }
							}
						}
					}
					if (bGot) AimAt(W, PC, Cam, Aim, 0.0, Lb);
					else { ADP_WARN(TEXT("Views: %s - no clear spot inside the jetway"), *Lb); bMissing = true; }
				}
				else if (V[2] == TEXT("gate")) { FVector D; if (Pf->GateDoor(FCString::Atoi(*V[0]), D)) AimAt(W, PC, D + FVector(0, 1000, 260), D + FVector(0, 0, 120), Sec, Lb); else { ADP_WARN(TEXT("Views: gate %s has no door"), *V[0]); bMissing = true; } }
				else ADP_WARN(TEXT("Views: jetway camera %s not known"), *V[2]);
			}
			JetLog(J, Ji);
		}
		else if (K == TEXT("chase") && V.Num() > 2)   // chase <metres> <height m over the foot> <name>
		{
			const FString Nm = FString::JoinBy(TArrayView<FString>(V).RightChop(2), TEXT(" "), [](const FString& Word) { return Word; });
			bSub = bRel = false; bMissing = true; FreeFov(PC); FSub S;
			if (!bHeld) Want = PC->PlayerCameraManager->GetCameraLocation();
			if (!FindSub(W, Nm, Want, S) || !S.Who.IsValid()) ADP_WARN(TEXT("Views: subject missing: %s is not there"), *Nm);
			else
			{
				SubLog(S); Sub = S; ChaseDist = FCString::Atof(*V[0]) * 100.0; ChaseHigh = FCString::Atof(*V[1]) * 100.0;
				const FVector Before = Want; ChaseCam(W, PC->GetPawn(), S.Who.Get(), true);
				if (Want.Equals(Before, 1.0)) ADP_WARN(TEXT("Views: chase - no free place behind %s yet; the camera waits where it is"), *S.Nm);
				bSub = bHeld = bChase = true; bMissing = bFollow = false; FlyLen = 0.0; LockFov(PC, 60.f);
				ADP_LOG(TEXT("Views: chasing %s, %.1f m behind, %.1f m up"), *S.Nm, ChaseDist / 100.0, ChaseHigh / 100.0);
			}
		}
		else if (K == TEXT("face") && V.Num() > 1)   // face <seconds of the push-in> <speaker|agent:<gate>|late|person:<where>|...>: the talk camera's close-up
		{
			const FString Nm = FString::JoinBy(TArrayView<FString>(V).RightChop(1), TEXT(" "), [](const FString& Word) { return Word; });
			bSub = bRel = bFollow = false; bMissing = true; FreeFov(PC); FSub S; AActor* Pa = nullptr;
			if (!bHeld) Want = PC->PlayerCameraManager->GetCameraLocation();
			if (Nm == TEXT("speaker")) Pa = VoiceWho.Get();
			else if (Nm.StartsWith(TEXT("agent:"))) { APaxFlow* Pf = APaxFlow::Get(W); Pa = Pf ? Pf->TestAgentActor(FCString::Atoi(*Nm.Mid(6))) : nullptr; }
			else { bFaceSkip = Nm.StartsWith(TEXT("person")); if (FindSub(W, Nm, Want, S)) Pa = S.Who.Get(); bFaceSkip = false; }
			if (!Pa || Pa->IsHidden()) ADP_WARN(TEXT("Views: subject missing: %s is not there - no close-up"), *Nm);
			else FaceOn(W, PC, Pa, FCString::Atof(*V[0]) > 0.f ? FCString::Atof(*V[0]) : 6.0, Nm);
		}
		else if (K == TEXT("drift") && V.Num() >= 6)   // drift <dx> <dh> <dz> <dyaw> <dpitch> <seconds>: a slow pan or crane (plan metres, degrees)
		{
			if (!bHeld) { Want = PC->PlayerCameraManager->GetCameraLocation(); Rot = PC->PlayerCameraManager->GetCameraRotation(); }
			DriftFrom = Want; DriftRFrom = Rot;
			DriftTo = Want + FVector(FCString::Atof(*V[0]) * 100.0, -FCString::Atof(*V[2]) * 100.0, FCString::Atof(*V[1]) * 100.0);
			DriftRTo = Rot + FRotator(FCString::Atof(*V[4]), FCString::Atof(*V[3]), 0.0);
			DriftSec = FMath::Max(0.1, double(FCString::Atof(*V[5]))); DriftT0 = FPlatformTime::Seconds();
			bDriftCam = bHeld = true; bSub = bFollow = false; FlyLen = 0.0;
			ADP_LOG(TEXT("Views: drift %s"), *A);
		}
		else if (K == TEXT("waitspeech"))   // waitspeech [max s=25] [tail s=1] [all]: until the faced speaker's line (or every line) is said, plus the tail
		{
			const ADPCrewVoice::FSpeechNow Sn = ADPCrewVoice::SpeechNow(); const double Now = FPlatformTime::Seconds();
			bSpeechWaitAll = !bFaceCam || !FaceCamWho.IsValid() || (V.Num() > 2 && V[2] == TEXT("all")); SpeechWaitWho = FaceCamWho;
			SpeechWaitT = Now; SpeechWaitEnd = Now + (V.Num() > 0 ? FCString::Atof(*V[0]) : 25.0); SpeechWaitTail = V.Num() > 1 ? FCString::Atof(*V[1]) : 1.0;
			bool bOpen = Sn.Open > 0; double Ends = Sn.EndsAt; if (!bSpeechWaitAll) ADPCrewVoice::SpeechOf(FaceCamWho.Get(), bOpen, Ends);
			bSpeechWaitBusy = bOpen || Ends > Now || (bVoiceFresh && !bSpeechWaitAll && VoiceWho.Get() == FaceCamWho.Get()); bVoiceFresh = false;   // (untilvoice found their line: it is theirs to finish)
		}
		else if (K == TEXT("talkcuts") && V.Num() > 2)   // talkcuts <max s> <quiet s> <near:<gate>|any|...>: cut to each speaker as they start, until quiet that long
		{
			const double Now = FPlatformTime::Seconds(); TalkFor = V[2]; TalkEnd = Now + FCString::Atof(*V[0]); TalkQuiet = FMath::Max(1.0, double(FCString::Atof(*V[1]))); TalkLast = Now; TalkCuts = 0; TalkPend.Reset(); TalkPendHeard.Reset();
			TalkMark = VoiceWaitMark;   // (from the line untilvoice found: that one is already in the close-up)
			ADP_LOG(TEXT("Views: talkcuts - the camera goes to whoever speaks (%s), up to %.0f s"), *TalkFor, FCString::Atof(*V[0]));
		}
		else if (K == TEXT("untilvoice") && V.Num() > 1)   // untilvoice <max s> <any|agent:<gate>|near:<gate>|pa>: until such a speaker starts a line (face speaker then)
		{
			VoiceWaitFor = V[1]; VoiceWaitSec = FCString::Atof(*V[0]); VoiceWaitEnd = FPlatformTime::Seconds() + VoiceWaitSec; VoiceWho.Reset();
		}
		else if (K == TEXT("pa") && V.Num())   // pa boarding|final|gate|delay|bag|security|late [gate] [words]
		{
			const int32 G = V.Num() > 1 ? FCString::Atoi(*V[1]) : 0;
			const FString Extra = V.Num() > 2 ? FString::JoinBy(TArrayView<FString>(V).RightChop(2), TEXT(" "), [](const FString& Word) { return Word; }) : FString();
			FString Said; bool bOk = false;
			if (V[0] == TEXT("late")) { APaxFlow* Pf = APaxFlow::Get(W); bOk = Pf && Pf->TestPage(G, Said); if (!bOk) Said = TEXT("no test late passenger waiting at that gate (late <gate> near|far first)"); }
			else if (AADPHUD* Hd = Cast<AADPHUD>(PC->GetHUD())) bOk = Hd->TestCall(V[0], G, Extra, Said);
			else Said = TEXT("no HUD");
			if (bOk) ADP_LOG(TEXT("Views: pa %s - %s"), *V[0], *Said); else ADP_WARN(TEXT("Views: pa %s left out - %s"), *V[0], *Said);
		}
		else if ((K == TEXT("late") || K == TEXT("missed")) && V.Num())   // late <gate> near|far / missed <gate> [understanding|self|furious]
		{
			static int32 MissedN = 0;
			int32 Missed = -1;
			if (K == TEXT("missed"))
			{
				const FString How = V.Num() > 1 ? V[1] : FString();
				Missed = How == TEXT("understanding") ? 0 : How == TEXT("self") ? 1 : How == TEXT("furious") ? 2 : (MissedN++ % 3);
			}
			const bool bFar = K == TEXT("late") && V.Num() > 1 && V[1] == TEXT("far");
			APaxFlow* Pf = APaxFlow::Get(W); FString Who, Why;
			if (!Pf) ADP_WARN(TEXT("Views: %s: no passenger flow here"), *K);
			else if (!Pf->TestLate(FCString::Atoi(*V[0]), bFar, Missed, Who, Why)) ADP_WARN(TEXT("Views: %s left out - %s"), *K, *Why);
			else { ADP_LOG(TEXT("Views: %s - %s of gate %s"), *K, *Who, *V[0]); VoiceWaitMark = ADPCrewVoice::SpeechNow().Asked; }
		}
		else if (K == TEXT("say") && V.Num() > 1)   // say <calm|frustrated|angry|furious>[:n] <words>: the n-th nearest shown person says it
		{
			FString MoodW = V[0], Nth; int32 Nn = 0;
			if (V[0].Split(TEXT(":"), &MoodW, &Nth)) Nn = FMath::Max(0, FCString::Atoi(*Nth));
			const ADPCrewVoice::EMood Mood = MoodW == TEXT("furious") ? ADPCrewVoice::EMood::Furious : MoodW == TEXT("angry") ? ADPCrewVoice::EMood::Angry : MoodW == TEXT("frustrated") ? ADPCrewVoice::EMood::Frustrated : ADPCrewVoice::EMood::Calm;
			const FString Words = FString::JoinBy(TArrayView<FString>(V).RightChop(1), TEXT(" "), [](const FString& Word) { return Word; });
			const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
			AADPPeople* Pp = AADPPeople::Get(W);
			TArray<TPair<double, int32>> Near;
			if (Pp) for (int32 k = 0; k < Pp->Everyone().Num(); ++k)
			{
				const AADPPeople::FWho& Q = Pp->Everyone()[k]; AActor* Pa = Q.A.Get();
				if (!Pa || Pa->IsHidden() || Pp->IsHeld(Pa)) continue;
				Near.Add(TPair<double, int32>(Nth == TEXT("face") && Pa == FaceCamWho.Get() ? -1.0 : FVector::DistSquared(Pa->GetActorLocation(), Cam), k));   // (face: the one in the close-up)
			}
			Near.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
			if (!Near.IsValidIndex(Nn)) ADP_WARN(TEXT("Views: say left out - only %d people about"), Near.Num());
			else
			{
				const AADPPeople::FWho& Q = Pp->Everyone()[Near[Nn].Value];
				if (Nth == TEXT("face") && Near[Nn].Key >= 0.0) ADP_WARN(TEXT("Views: say - the face in the close-up is not one of the crowd; the nearest speaks"));
				ADPCrewVoice::Say(Q.A.Get(), Words, ADPCrewVoice::VoiceFor(Q.Name, Q.bFemale, Q.Age), Mood);
				ADP_LOG(TEXT("Views: say (%s) - %s, %.0f m away"), *MoodW, *Q.Name, FMath::Sqrt(Near[Nn].Key) / 100.0);
			}
		}
		else if (K == TEXT("agents") && V.Num())   // agents <n>: n gate agents of yours here, on duty now (hired if fewer) - PaxGate sends them to the boarding desks
		{
			UADPSim* Sim = UADPSim::Get(W);
			if (!Sim || !Sim->IsRunning()) ADP_WARN(TEXT("Views: agents left out - the simulation is not running"));
			else
			{
				const FString AtIcao = ADPBoards::HereIcao(); const int32 WantN = FCString::Atoi(*V[0]); int32 Have = 0, Hired = 0;
				for (const FADPPerson& Pq : Sim->World.People) if (Pq.AirlineId == UADPSim::Me() && Pq.Role == TEXT("gate") && Pq.Base == AtIcao && Pq.Status == TEXT("on")) ++Have;
				FRandomStream Rs(1129); const FString Country = ADPStaff::CountryOf(Sim->World, UADPSim::Me());
				for (int32 k = Have; k < WantN; ++k)
				{
					const FADPPerson Fp = ADPStaff::MakePerson(TEXT("gate"), Country, Rs); Sim->World.People.Add(Fp);
					if (ADPStaff::Hire(Sim->World, Fp.Id, UADPSim::Me(), AtIcao, Sim->Now())) ++Hired;
				}
				int32 On = 0;
				for (FADPPerson& Pq : Sim->World.People) if (Pq.AirlineId == UADPSim::Me() && Pq.Role == TEXT("gate") && Pq.Base == AtIcao && Pq.Status == TEXT("on")) { Pq.Shift.Empty(); Pq.OffUntil = FDateTime(); ++On; }   // (on duty all day for the test)
				ADP_LOG(TEXT("Views: agents - %d gate agents on duty at %s (%d hired for the test)"), On, *AtIcao, Hired);
			}
		}
		else if (K == TEXT("boardgo") && V.Num())   // boardgo <gate> [gap s]: the held views-run passengers board
		{
			APaxFlow* Pf = APaxFlow::Get(W);
			if (!Pf) ADP_WARN(TEXT("Views: boardgo: no passenger flow here"));
			else if (!Pf->TestBoardGo(FCString::Atoi(*V[0]), V.Num() > 1 ? FCString::Atof(*V[1]) : 3.f)) ADP_WARN(TEXT("Views: boardgo: nobody waiting at gate %s"), *V[0]);
		}
		else if (K == TEXT("cheer") && V.Num() > 1)   // cheer <gate> <agent's words> | <cheer> | ...
		{
			APaxFlow* Pf = APaxFlow::Get(W); FString Why, Rest = A; Rest.Split(TEXT(" "), nullptr, &Rest);
			TArray<FString> Parts; Rest.ParseIntoArray(Parts, TEXT("|")); for (FString& Pt : Parts) Pt.TrimStartAndEndInline();
			if (!Pf || !Parts.Num()) ADP_WARN(TEXT("Views: cheer left out - %s"), Pf ? TEXT("no words") : TEXT("no passenger flow"));
			else
			{
				const FString AgW = Parts[0]; Parts.RemoveAt(0);
				if (!Pf->TestCheer(FCString::Atoi(*V[0]), AgW, Parts, Why)) { ADP_WARN(TEXT("Views: cheer left out - %s"), *Why); bMissing = true; }
				else ADP_LOG(TEXT("Views: cheer at gate %s - the agent and %d glad answers%s%s"), *V[0], Parts.Num(), Why.IsEmpty() ? TEXT("") : TEXT(" - "), *Why);
				// (the agent is the one speaking now: face speaker / talkcuts follow them)
				if (AActor* Ag = Pf->TestAgentActor(FCString::Atoi(*V[0]))) VoiceWho = Ag;
			}
		}
		else if (K == TEXT("gatewin") && V.Num())   // gatewin <gate> [s]: inside the gate room behind the waiting passengers, out through the window
		{
			APaxFlow* Pf = APaxFlow::Get(W); TArray<FVector> Cams; FVector Out;
			bSub = bRel = false; FreeFov(PC);
			if (!Pf || !Pf->TestGateSpots(FCString::Atoi(*V[0]), Cams, Out)) { ADP_WARN(TEXT("Views: subject missing: gate %s has no room here"), *V[0]); bMissing = true; return true; }
			FVector Door = Cams[0]; Pf->GateDoor(FCString::Atoi(*V[0]), Door);
			// (the aircraft at the gate if one is near - the test arrival or a parked one - else the stand ahead of the window)
			FVector Aim = Door + Out * 3000.f + FVector(0, 0, 150.f); double Best = 12000.0 * 12000.0;
			for (TActorIterator<ABabylonModel> It(W); It; ++It) if (!It->IsHidden()) { const double D2 = FVector::DistSquared2D(It->GetActorLocation(), Door); if (D2 < Best && FVector::DotProduct(It->GetActorLocation() - Door, Out) > 0.0) { Best = D2; Aim = It->GetActorLocation() + FVector(0, 0, 300.f); } }
			const APawn* Me = PC->GetPawn(); bool bGot = false;
			for (const FVector& C : Cams) if (!bGot && !Solid(W, C, Me)) { AimAt(W, PC, C, FMath::Lerp(Aim, Door + FVector(0, 0, 150.f), 0.25f), V.Num() > 1 ? FCString::Atof(*V[1]) : 0.0, FString::Printf(TEXT("gate %s window"), *V[0])); LockFov(PC, 62.f); bGot = true; }
			if (!bGot) { ADP_WARN(TEXT("Views: gate %s window - every spot behind the passengers is inside something"), *V[0]); bMissing = true; }
			else bMissing = false;
		}
		else if (K == TEXT("board") && V.Num() > 1)
		{
			APaxFlow* Pf = APaxFlow::Get(W); FString Why;
			if (!Pf) ADP_WARN(TEXT("Views: board: no passenger flow here"));
			else if (!Pf->TestBoard(FCString::Atoi(*V[0]), FCString::Atoi(*V[1]), V.Num() > 2 ? (V[2] == TEXT("hold") ? -1.f : FCString::Atof(*V[2])) : 3.f, Why)) ADP_WARN(TEXT("Views: board: nobody - %s"), *Why);
			else ADP_LOG(TEXT("Views: board: passengers at gate %s%s%s"), *V[0], Why.IsEmpty() ? TEXT("") : TEXT(" - "), *Why);
		}
		else if (K == TEXT("fire") && V.Num())
		{
			AFireTruck* T = nullptr; int32 Nt = 0; for (const TWeakObjectPtr<AFireTruck>& X : AFireTruck::All) if (X.IsValid()) { ++Nt; if (!T) T = X.Get(); }
			if (V[0] == TEXT("doors")) { const bool bOpen = A.Contains(TEXT("open")); AFireStationDoors::CommandAll(bOpen); ADP_LOG(TEXT("Views: fire station doors %s"), bOpen ? TEXT("opening") : TEXT("shutting")); }
			else if (!T) ADP_WARN(TEXT("Views: no fire truck here"));
			else if (V[0] == TEXT("lights")) { const bool bOn = A.Contains(TEXT("on")); for (const TWeakObjectPtr<AFireTruck>& X : AFireTruck::All) if (X.IsValid()) X->SetTestLights(bOn, bOn); ADP_LOG(TEXT("Views: %d fire trucks' lights %s"), Nt, bOn ? TEXT("on, blue flashing") : TEXT("off")); }
			else if (V[0] == TEXT("drive"))
			{
				if (APawn* Me = PC->GetPawn())
				{
					bHeld = bSub = bRel = false; FlyLen = 0.0; FreeFov(PC); const FVector D = T->DoorSpot(); const FRotator Face(0.f, (T->GetActorLocation() - D).Rotation().Yaw, 0.f);
					Me->SetActorEnableCollision(true); Me->TeleportTo(D, Face); PC->SetControlRotation(Face);
				}
				FireT = T; FireEnterAt = FPlatformTime::Seconds() + 1.0; ADP_LOG(TEXT("Views: fire drive: at truck %s's door (%d trucks; only this one is driven, the others light up where they stand)"), *T->GetName(), Nt);
			}
			else if (V[0] == TEXT("crew") || V[0] == TEXT("out"))
			{
				bMissing = false;   // (a view left out earlier says nothing about the trucks)
				if (!FireGo.Num())
					for (const TWeakObjectPtr<AFireTruck>& X : AFireTruck::All)
						if (X.IsValid() && !X->HasCrew()) { FFireGo F; F.T = X; F.Bay = PlanOf(X.Get()); FireGo.Add(F); }
				if (V[0] == TEXT("out"))
				{
					bFireGo = true; FireGoAt = FPlatformTime::Seconds(); AFireStationDoors::CommandAll(true);
					for (const TWeakObjectPtr<AFireTruck>& X : AFireTruck::All) if (X.IsValid()) X->SetTestLights(true, true);
					ADP_LOG(TEXT("Views: fire out: doors up, lights on, %d trucks turn out in turn"), FireGo.Num());
				}
				else ADP_LOG(TEXT("Views: fire crew: %d trucks' crew on their way to the doors"), FireGo.Num());
			}
			else if (V[0] == TEXT("park")) { if (AFireTruck* In = Cast<AFireTruck>(PC->GetPawn())) { In->SetTestInput(0.f, 1.f, 0.f); FireExitAt = FPlatformTime::Seconds() + 4.0; ADP_LOG(TEXT("Views: fire park: braking")); } else ADP_WARN(TEXT("Views: fire park: not in a truck")); }
		}
		else if (K == TEXT("hangar") && V.Num() > 1)
		{
			AHangar* Best = nullptr; double Bd = 1e9; const double Hx = FCString::Atof(*V[0]) * 100.0;
			for (TActorIterator<AHangar> It(W); It; ++It) if (FMath::Abs(It->GetActorLocation().X - Hx) < Bd) { Bd = FMath::Abs(It->GetActorLocation().X - Hx); Best = *It; }
			if (!Best) { ADP_WARN(TEXT("Views: no hangar here")); return true; }
			AHangar::DoorSpeed = V.Num() > 2 ? FMath::Max(0.1f, (float)FCString::Atof(*V[2])) : 1.f;
			Best->Command(V[1] == TEXT("open"));
			ADP_LOG(TEXT("Views: hangar %s (%.0f m off) doors %s at %.0fx, now %.0f %% open"), *Best->GetName(), Bd / 100.0, *V[1], AHangar::DoorSpeed, Best->DoorOpen() * 100.f);
		}
		else if (K == TEXT("coach") && V.Num())
		{
			ACoaches* C = ACoaches::Get(W);
			if (!C || !C->Num()) { ADP_WARN(TEXT("Views: no coaches here")); return true; }
			UVehicleRiders::bTownLine = true;   // (their riders on for the test, as the town hub has them)
			if (V[0] == TEXT("out"))   // (all of them out on the way in, V[1] m short of the terminal, their stands empty)
			{
				CoachHome.Reset(); for (int32 c = 0; c < C->Num(); ++c) CoachHome.Add(C->RootOf(c).GetLocation());
				const int32 Out = C->TestOut(V.Num() > 1 ? FCString::Atof(*V[1]) : 500.f, V.Num() > 2 ? FCString::Atof(*V[2]) : 25.f);
				ADP_LOG(TEXT("Views: %d of %d coaches out on the way in"), Out, C->Num());
				const int32 Pax = V.Num() > 3 ? FCString::Atoi(*V[3]) : 0;
				if (Pax > 0)
				{
					int32 Filled = 0; ATownHub* Hub = ATownHub::Get(W);
					for (int32 c = 0; c < C->Num() && Hub; ++c) if (C->IsTestOut(c) && Hub->TestFill(c, Pax)) ++Filled;
					ADP_LOG(TEXT("Views: %d coaches to be filled with %d passengers each"), Filled, Pax);
				}
				return true;
			}
			if (V[0] == TEXT("board"))   // (every coach parked at the town hub takes a run of V[1] passengers from the shelter - the game's stages)
			{
				ATownHub* Hub = ATownHub::Get(W); const int32 Pax = V.Num() > 1 ? FCString::Atoi(*V[1]) : 36; int32 Got = 0;
				for (int32 c = 0; c < C->Num() && Hub; ++c) if (C->HubBay(c) != INDEX_NONE && Hub->TestTownRun(c, Pax)) ++Got;
				if (!Got) { ADP_WARN(TEXT("Views: coach board - no coach parked at the town hub")); bMissing = true; }
				else ADP_LOG(TEXT("Views: %d coaches at the town hub board %d passengers each"), Got, Pax);
				return true;
			}
			const bool bTown = V[0] == TEXT("town");
			if (bTown) { CoachHome.Reset(); for (int32 c = 0; c < C->Num(); ++c) CoachHome.Add(C->RootOf(c).GetLocation()); }
			CoachSend.Reset(); for (int32 c = 0; c < C->Num(); ++c) if (!C->OnRoute(c)) CoachSend.Add(c);
			bCoachSendTown = bTown; CoachSendEnd = FPlatformTime::Seconds() + 180.0; CoachSent = 0; bCoachLed = false; CoachWhy.Reset();
			ADP_LOG(TEXT("Views: %d coaches get their drivers, then go %s"), CoachSend.Num(), bTown ? TEXT("to the town hub") : TEXT("to their stands"));
		}
		else if (K == TEXT("flight") && V.Num() > 1)   // flight takeoff a320 | flight land a320 <seconds before touchdown> | flight taxiout a320
		{
			FString Reg; const bool bOff = V[0] == TEXT("takeoff"), bTaxi = V[0] == TEXT("taxiout"), bGate = V[0] == TEXT("taxiin");
			if (bGate) { if (ASimTraffic::TestTaxiIn(W, Reg)) ADP_LOG(TEXT("Views: %s taxis in to its stand (look at it by %s)"), *Reg, *Reg); else { ADP_WARN(TEXT("Views: %s left out"), *L); bMissing = true; } }   // (flight taxiin a320)
			else if (!bTaxi && ASimTraffic::RunwayBusy(W)) { FlightRunway = L; FlightRunwayEnd = FPlatformTime::Seconds() + 120.0; NextLook = 0.0; ADP_LOG(TEXT("Views: %s waits for the runway to be free (up to 120 s)"), *L); return true; }
			else if (!bOff && !bTaxi && V.Num() > 4 && V[3] == TEXT("gate"))   // (flight land a320 <s> gate <n>: to that gate's own stand)
			{
				APaxFlow* Pg = APaxFlow::Get(W); AJetwayRigs* Jg = AJetwayRigs::Get(W); const int32 Jgi = Pg ? Pg->GateJetway(FCString::Atoi(*V[4])) : INDEX_NONE;
				FVector Gro, Gdr;
				if (!Jg || Jgi == INDEX_NONE || !Jg->Frame(Jgi, Gro, Gdr)) { ADP_WARN(TEXT("Views: %s left out - gate %s has no jetway here"), *L, *V[4]); bMissing = true; }
				else if (ASimTraffic::TestMove(W, false, FCString::Atof(*V[2]), Reg, &Gdr)) ADP_LOG(TEXT("Views: %s on final for gate %s (look at it by %s)"), *Reg, *V[4], *Reg);
				else { ADP_WARN(TEXT("Views: %s left out"), *L); bMissing = true; }
			}
			else if (bTaxi ? ASimTraffic::TestTaxiOut(W, Reg) : ASimTraffic::TestMove(W, bOff, V.Num() > 2 ? FCString::Atof(*V[2]) : 20.f, Reg)) ADP_LOG(TEXT("Views: %s %s (look at it by %s)"), *Reg, bTaxi ? TEXT("taxis out") : bOff ? TEXT("takes off") : TEXT("on final"), *Reg);
			else { ADP_WARN(TEXT("Views: %s left out"), *L); bMissing = true; }
		}
		else if (K == TEXT("flightwait") && V.Num() > 2)   // flightwait <seconds> <reg> <phase>[|<phase>...]
		{
			FlightReg = V[1]; V[2].ParseIntoArray(FlightWords, TEXT("|")); FlightEnd = FPlatformTime::Seconds() + FCString::Atof(*V[0]); NextLook = 0.0;
			ADP_LOG(TEXT("Views: waiting up to %s s for %s to be at %s"), *V[0], *V[1], *V[2]);
		}
		else if (K == TEXT("coachdoor"))   // (beside the unloading coach's front door, 2.5 m up, the door and its steps in the middle)
		{
			ACoaches* C = ACoaches::Find(); const ATownHub* Hub = ATownHub::Get(W);
			int32 Ci = Hub ? Hub->TestLead() : INDEX_NONE;
			if (Ci == INDEX_NONE && C) for (int32 c = 0; c < C->Num(); ++c) if (C->ParkedSquare(c)) { Ci = c; break; }
			bSub = bRel = false; bMissing = true; FreeFov(PC);
			FVector DoorAt, Out;
			if (!C || Ci == INDEX_NONE || !C->DoorSpot(Ci, 0, DoorAt, Out)) { ADP_WARN(TEXT("Views: subject missing: no parked coach for coachdoor")); return true; }
			const FTransform Rt = C->RootOf(Ci); const FVector Fx = Rt.GetUnitAxis(EAxis::X).GetSafeNormal2D();
			FVector SideOut = DoorAt - Rt.GetLocation(); SideOut -= Fx * FVector::DotProduct(SideOut, Fx); SideOut.Z = 0.0; SideOut = SideOut.GetSafeNormal();
			if (SideOut.IsNearlyZero()) SideOut = Out.GetSafeNormal2D();
			const FVector Aim = DoorAt + FVector(0.0, 0.0, 110.0) + SideOut * 120.0;
			static const float Tries[][2] = { {600.f, 250.f}, {500.f, 350.f}, {750.f, 200.f}, {450.f, -250.f}, {650.f, 0.f} };
			for (const auto& Tr : Tries)
			{
				FVector To = DoorAt + SideOut * Tr[0] + Fx * Tr[1]; To.Z = DoorAt.Z + 250.0;
				AboveGround(W, To, PC->GetPawn(), TEXT("coachdoor"));
				if (Solid(W, To, PC->GetPawn())) continue;
				From = PC->PlayerCameraManager->GetCameraLocation(); RotFrom = Rot;
				Want = To; Rot = (Aim - To).Rotation(); bHeld = true; bMissing = false; FlyLen = 0.0;
				ADP_LOG(TEXT("Views: coachdoor - coach %d, camera %.0f m out, %.0f m along (%.1f %.1f %.1f)"), Ci, Tr[0] / 100.f, Tr[1] / 100.f, To.X / 100.0, To.Z / 100.0, -To.Y / 100.0);
				break;
			}
			if (bMissing) ADP_WARN(TEXT("Views: subject missing: every spot beside coach %d's door is inside something"), Ci);
		}
		else if (K == TEXT("firewait") && V.Num())
		{
			FireWaitEnd = FPlatformTime::Seconds() + FCString::Atof(*V[0]); ADP_LOG(TEXT("Views: waiting for the fire trucks to come back (up to %s s)"), *V[0]);
		}
		else if (K == TEXT("coachwait") && V.Num() > 1)
		{
			CoachMode = V[1] == TEXT("near") ? 3 : V[1] == TEXT("hub") ? 1 : V[1] == TEXT("unload") ? 4 : V[1] == TEXT("boarded") ? 5 : 2; CoachNear = V.Num() > 2 ? FCString::Atof(*V[2]) : 0.f;
			CoachEnd = FPlatformTime::Seconds() + FCString::Atof(*V[0]); ADP_LOG(TEXT("Views: waiting for the coaches (%s)"), *A);
		}
		else if (K == TEXT("quit") && bSoundRec) { StopSound(W); --At; Until = FPlatformTime::Seconds() + 5.0; return true; }   // (the wav is written in the background: 5 s, then the quit again)
		else if (K == TEXT("quit")) { ADP_LOG(TEXT("Views: done")); Finish(true); FPlatformMisc::RequestExit(false); return false; }
		else if (!L.IsEmpty() && !L.StartsWith(TEXT("#"))) ADP_WARN(TEXT("Views: not understood: %s"), *L);
		return true;
	}
}

void ADPPerfViews::Begin(const FString& File)
{
	using namespace ADPPerfViewsInternal;
	if (!FFileHelper::LoadFileToStringArray(Steps, *File)) { ADP_ERROR(TEXT("Views: no file %s"), *File); return; }
	At = 0; Until = 0.0; Name.Reset(); CurSec.Reset(); ViewsMeWas.Reset(); ViewsMe.Reset();
	FString StartAt; const TCHAR* Cl = FCommandLine::Get();
	if (FParse::Param(Cl, TEXT("UIPerfViewsResume")))
	{
		TArray<FString> Pl; FFileHelper::LoadFileToStringArray(Pl, *ProgressFile());
		for (const FString& X : Pl) if (X.StartsWith(TEXT("next "))) StartAt = X.Mid(5).TrimStartAndEnd();
		if (StartAt.IsEmpty()) ADP_WARN(TEXT("Views: no save point in %s - from the start"), *ProgressFile());
	}
	else FParse::Value(Cl, TEXT("UIPerfViewsFrom="), StartAt);
	StartAt.ReplaceInline(TEXT("_"), TEXT(" "));
	if (StartAt == TEXT("end")) { ADP_LOG(TEXT("Views: done - the save point says every section was finished")); FPlatformMisc::RequestExit(false); return; }
	if (!StartAt.IsEmpty() && !SkipTo(StartAt)) { FPlatformMisc::RequestExit(false); return; }
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick));
	static FAfterPhysics* AfterPhysics = nullptr;
	if (!AfterPhysics) AfterPhysics = new FAfterPhysics();   // (lives as long as the run)
	GFollowAfterPhysics = true;
	ADP_LOG(TEXT("Views: %d steps from %s"), Steps.Num(), *File);
}
