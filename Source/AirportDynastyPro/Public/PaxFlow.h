// The passengers' trips (owner 2026-11-21: "all the passengers that are going to travel with the airline that I make or
// other airplanes - for now they spawn at the big parking lot behind the terminal - just until the driving mechanism for
// civilian cars and buses is in"). Every step walked and animated, nobody appears or vanishes in sight of a public place:
//   DEPARTING: out of a car in the big landside car park (where the cars would have brought them) -> the pavement, over
//   the forecourt at a zebra crossing -> the main entrance -> the Grand Hall -> the queue at one of their airline's desks
//   (1..20) -> their own bag, carried by its handle, set on the desk's weigh belt (ADepartureBelts: it rides the belts to
//   the make-up carousels) -> a walk-through between the desks -> a security door -> a lane: things on the X-ray belt,
//   through the arch, picked up again -> the airside lobby -> up the stairs, or along the new airside corridor and up the
//   escalators -> Floor 2 -> waiting until their flight is called: on a chair at their own gate, a free chair out on the
//   gate walkway, or leaning on a wall (all with the sitting IK step / the lean) -> the boarding call (the announcer, as
//   the turnaround's "board" task starts) -> at the real boarding rate (Airbus AC 5-2: about 12 a minute at one door) up,
//   to the gate door, through the jetway's rotunda and tunnel to its cab end, aboard (no cabin yet: counted aboard).
//   ARRIVING: as the turnaround's "deplane" starts (the jetway docked) they come off one by one at the cab end (about 20
//   a minute), through the jetway into the gate area, the gate walkway west, down the arrivals escalators into the claim
//   hall, to their flight's claim belt (ABaggageBelts), their own bag taken off when it comes round (tagged with their
//   id), then out through the arrivals doors, over the forecourt at a crossing to the car park, where a car would pick
//   them up.
// The real numbers stay in the simulation (passengers-real-count: never a slider - the schedule decides); of each flight
// a share walks in 3D (up to VisibleDep / VisibleArr), the rest is data. MetaHumans from Content/People/Built (role
// passenger), their walk blend space as AADPPeople's; far away their animation updates only when seen and less often.
// Test: -PaxFlowTest - a departure and an arrival right after the start, so one combined test sees the whole chain both
// ways; WatchPoints() gives the tracking camera its subject (one passenger followed from start to end, then the next).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WalkMap.h"
#include "PaxFlow.generated.h"

class USkeletalMeshComponent;
struct FADPCrewDuty;

UCLASS()
class AIRPORTDYNASTYPRO_API APaxFlow : public AActor
{
	GENERATED_BODY()
public:
	APaxFlow();
	/** The manager (made once, when the airport has loaded - AADPPeople::StartWanderers). */
	static APaxFlow* Get(UWorld* W);
	static APaxFlow* Find(const UWorld* W);
	/** The town hub (TownHub.h): a passenger it brought, off the coach with their own bag in hand - on as before (the check-in
	 *  bag, the way in, desks, security, gates). False: not one of the hub's. */
	bool FromCoach(AActor* A);
	/** The town hub: a passenger who missed every coach in time - gone home (unseen, their body taken away). */
	void HubGone(AActor* A, const TCHAR* Why);
	/** To-do 373: one of the town hub's people walks to To on the walking map (navmesh paths, held/stuck logic - never a
	 *  straight line through things); HubAt says when they stand there. False: not one of them. */
	bool HubWalk(AActor* A, const FVector& To);
	bool HubAt(AActor* A) const;
	FString HubWhyNot(AActor* A) const;   // (why HubWalk refuses someone: for the log)
	/** The coach's riders take them over now: PaxFlow lets go (its bag in hand handed over - the riders give the same model). */
	void HubRelease(AActor* A);
	/** The model kind (0..3) of the bag they carry to / from the coach. */
	int32 HubKindOf(AActor* A) const;
	/** An arriving one off the town coach at the hub: their bag (Kind, the same model) in hand, they walk to Out on the
	 *  walking map and are gone there once nobody sees it. */
	void HubExit(AActor* A, const FVector& Out, bool bBag, int32 Kind);
	/** The flight's (run label's) departure time now, delays included (sim s). */
	bool DepOf(const FString& Label, double& DepT) const;
	double SimNow() const { return SimT; }
	/** True when this flight's departing passengers walk here: the boarding call is made by the passenger flow (at the
	 *  turnaround's board task), not by the announcer's 40-minute rule - never called twice. */
	static bool CallsBoarding(const UWorld* W, const FString& Flight);
	/** Where this passenger flies to (or came from: bArr), from their own flight; false when not known. */
	static bool TripOf(UWorld* W, const AActor* Who, FString& Place, bool& bArr);
	/** What is known of this passenger and their flight, for the talk card (PaxCard.cpp); false: no flight of theirs. */
	static bool CardOf(UWorld* W, const AActor* Who, struct FTalkCard& C);
	/** How far that flight (by its planned leg) is: -1 nobody walks for it, 0 not called yet, 1 boarding, 2 the final call made,
	 *  3 everyone aboard or it goes without the missing ones (to-do 288: the calls, the boards and the gate agree). */
	static int32 CallsState(const UWorld* W, const FString& PlanId);
	/** May the aircraft Reg close its doors and leave? True when every passenger walking for its departure is aboard (or
	 *  nobody walks for it). A passenger missing: the flight waits up to 15 minutes from the first ask, then goes without
	 *  them (a no-show, logged). The jetway and the push wait on this (SimTraffic.cpp). */
	static bool BoardingDone(const UWorld* W, const FString& Reg);
	/** Is everyone off the aircraft Reg that came on blocks then: the last of its walkers through the gate's door (those without a
	 *  walker: by the turnaround's time). Asked once that time is over; from then at most 15 minutes, then it goes on, logged as a
	 *  problem. Why: who is still inside, in words. */
	static bool DeplaneDone(const UWorld* W, const FString& Reg, const FDateTime& OnBlocks, int32 ArrPax, FString& Why);
	virtual void Tick(float Dt) override;

	/** Tests: what must be in view now - the passenger being followed (feet, head, its bag), and the side to look from.
	 *  False when nobody is walking yet. */
	bool WatchPoints(TArray<FVector>& Pts, FVector& Side) const;
	/** Tests: who is followed and what they are doing (for a caption / the log). */
	FString WatchWhat() const;
	bool IsTest() const { return bTest; }
	/** Tests: both test flights are through (the departure all aboard, the arrival all out at the car park). */
	bool TestDone() const;
	/** The fixed-views run (PerfViews "board"): N passengers on free floor a few metres in front of the gate's jetway door,
	 *  boarding called at once, one every Gap seconds through the door once the jetway is docked. False and Why if not. */
	bool TestBoard(int32 Gate, int32 N, float Gap, FString& Why);
	/** The voice test (owner 2026-11-29): TestBoard's passengers with Gap < 0 wait at the gate, called but held; TestBoardGo
	 *  lets the gate's views-run passengers go one every Gap seconds (through the jetway once it is docked). Returns how many. */
	int32 TestBoardGo(int32 Gate, float Gap);
	/** The voice test: the gate's agent says Words, and up to Cheers.Num() of that gate's waiting passengers nearest the desk
	 *  answer cheerfully right after (CrewVoice Reply, each a little later, overlapping). False and Why if no agent is there. */
	bool TestCheer(int32 Gate, const FString& Words, const TArray<FString>& Cheers, FString& Why);
	/** The voice test: camera spots inside the gate room behind its waiting passengers (world, eye height, best first) and the
	 *  way out through its window to the apron (a world direction). False: no such gate. */
	bool TestGateSpots(int32 Gate, TArray<FVector>& Cams, FVector& Out) const;
	/** The fixed-views run (PerfViews "coach out ... pax"): one passenger for a test coach run (Trip), made at At out of sight,
	 *  handed to the town hub the usual way (St Coach, HubKind) - null while their body is still loading or none can be made. */
	AActor* TestCoachPax(const FVector& At, float Yaw, int32 Trip, bool bBag, bool bShelter = false);   // (bShelter: waiting at the town hub's shelter, not seated)
	/** Why TestCoachPax makes nobody just now (empty: it can). */
	FString TestPaxWhy() const;
	/** The gate's jetway (INDEX_NONE: none) and its jetway door in the world (false: no such gate). */
	int32 GateJetway(int32 Gate) const { return JetwayFor(GateRoom(Gate)); }
	/** The gates are known (read from the terminal plan a moment after the flow is made): GateJetway / GateDoor work. */
	bool GatesReady() const { return Gates.Num() > 0; }
	bool GateDoor(int32 Gate, FVector& Door) const;
	/** The voice test (PerfViews "late" / "missed", Tools/views/voice-test.txt): one passenger of the departure walking for
	 *  that gate (a real flight first, else the views run's own from "board"), standing there, made one of its late ones -
	 *  sent to a real place airside near the gate (bFar false: the nearest of the tax-free shop, the bar, the food court,
	 *  under 70 m, so they hurry) or far from it (bFar: the farthest, so they run), the PaxLate way. Missed 0..2: they come
	 *  back at once and find the gate closed, and answer the agent understanding / angry at themselves / furious; -1: a
	 *  late one paged by TestPage. Who: their name as called. False and Why when nobody can be. */
	bool TestLate(int32 Gate, bool bFar, int32 Missed, FString& Who, FString& Why);
	/** The voice test (PerfViews "pa late"): the gate's late ones not yet paged, paged by name now, as LatePage does;
	 *  they react within a few seconds. False: none at that gate. */
	bool TestPage(int32 Gate, FString& Who);
	/** The voice test: the late one made last by TestLate while still on their way (null once at the gate or gone). */
	AActor* TestLateActor(FString& Who) const;
	/** The voice test: your gate agent at that gate's desk (null: none there). */
	AActor* TestAgentActor(int32 Gate) const { return AgentActor(AgentAt(Gate)); }
	/** How many are walking now, and how many have gone aboard / out so far. */
	int32 Walking() const;
	/** One flight's passengers in numbers (the functional test, the tracking map): its label; false when nobody walks for it. */
	struct FCount { FString Label; bool bArr = false; int32 Pax = 0, Walkers = 0, Spawned = 0, Bags = 0, Desk = 0, Lane = 0, F2 = 0, Aboard = 0, Bag = 0, Out = 0, Late = 0, Home = 0, About = 0; bool bCalled = false, bOff = false; float CallBefore = -1.f; int32 Jetway = 0, Jet = -1, Gate = 0; bool bCrewIn = false; FString Stages; int32 Off = 0, CrewOff = 0, CrewWant = 0; bool bCrewOff = true, bCabinOff = false; };   // (Off: arrivals off the aircraft; CrewOff/bCrewOff: their flight crew off - PaxDeboard.cpp)   // (CallBefore: the boarding call, minutes before its departure as expected then)
	void Counts(TArray<FCount>& Out) const;
	float Floor2Z() const { return F2Z; }
	int32 StuckInJetways() const { return StuckJet; }
	int32 StuckElsewhere() const { return StuckElse; }
	/** What is going on, for the tests' camera director (ChainCam.cpp): who, where, which step (Kind: 0 walking in, 1 the desk, 2 security,
	 *  3 up, 4 waiting at the gate, 5 boarding, 6 off the aircraft, 7 down to the claim, 8 the belt, 9 walking out; 20+ aircraft), News: how
	 *  lately it began. Jet: in that jetway. */
	struct FScene { FString Id, Line; FVector At = FVector::ZeroVector, Face = FVector(1, 0, 0); int32 Kind = 0, Jet = -1, Gate = 0; double News = 0.0; TWeakObjectPtr<const AActor> Who; };
	void Scenes(TArray<FScene>& Out) const;
	/** The aircraft with a cabin where most passengers sit now (Seated: how many; null when nobody) - the cabin pictures. */
	class ABabylonModel* CabinBusiest(int32& Seated, int32 OnlyGate = 0) const;
	/** The measured inside of a docked jetway (the latest flight at it): its floor's middle, from the aircraft's door to the gate's. */
	void JetwayLine(int32 Jet, TArray<FVector>& Out) const;

	enum : int32 { VisibleDep = 36, VisibleArr = 30 };

private:
	enum class EPx : uint8 { Walk, DeskQ, Desk, LaneQ, Wait, Seated, Lean, Call, Jetway, Apron, DoorLine, ClaimWait, ToBag, Revolve, Gone, Coach };   // (Coach stays LAST: the 30 s count in APaxFlow::Tick is sized from it) (Coach: at the town hub / on its coach - ATownHub has them until FromCoach)   // (Revolve: at / in a revolving door - waiting, stepping in, riding round, stepping out)
	enum class EDo : uint8 { None, JoinDesk, JoinLane, Screened, Upstairs, AtSeat, AtWall, AtGateSpot, Aboard, AtClaim, OutCarPark, ArrIn, ToTaxi, ApronOut, LateSpot, LateDesk, CrewOff, CrewToGate, CrewHome };   // (CrewToGate: from the crew section to their gate; CrewHome: off duty to the F2 staff lobby door)
	struct FWp { FVector P = FVector::ZeroVector; float Pause = 0.f; FVector Face = FVector::ZeroVector; uint8 Mode = 0; bool bGround = false; bool bNav = false; bool bSnap = false; int8 Rev = -1, RevSide = 0; };   // Mode 0 walk, 1 slow, 2 ride, 3 a revolving door (Rev: ATerminalDoors' revolving door, RevSide: the side they come from, +-1 along its axis; P: the queue's head spot); bNav: the leg to it already walked out on the navmesh
	struct FPx
	{
		TWeakObjectPtr<AActor> A; TWeakObjectPtr<USkeletalMeshComponent> Body; USceneComponent* Holder = nullptr;
		int32 Run = 0; FString Id, Name; bool bArr = false;
		EPx St = EPx::Walk; EDo Do = EDo::None;
		TArray<FWp> Way; int32 Wi = 0; float PauseT = 0.f, Speed = 0.f, Pace = 130.f, Acc = 0.f, T = 0.f;
		FVector PrevLoc = FVector::ZeroVector; double PrevTime = -1.0; float MoveDir = 0.f, MoveSpd = 0.f; bool bRideNow = false;   // (the real motion: legs follow it)
		float TurnYaw = 0.f, YieldT = 0.f; FVector YieldOff = FVector::ZeroVector, YieldWant = FVector::ZeroVector;   // (passing people: the shoulder turn, the step aside)
		FVector2D Jit = FVector2D::ZeroVector;
		int32 Bag = INDEX_NONE; bool bBagDown = false, bHasBag = false, bArrBag = false; FVector Handle = FVector::ZeroVector;
		int32 Desk = 0, Lane = -1, Seat = INDEX_NONE, Order = 0;
		float LeanYaw = 0.f, Fidget = 0.f; double BoardAt = -1.0; bool bEsc = false, bPriority = false;
		FString Stage;   // (in words, for the tests' caption)
		float DevIn = -1.f, DevFor = 0.f; uint8 Dev = 0;   // (waiting at the gate: the phone / tablet out - APaxProps; in how long, for how long, which)
		int32 Rev = INDEX_NONE, RevComp = INDEX_NONE, RevPhase = 0, RevSide = 0; float RevT = 0.f; FVector RevFrom = FVector::ZeroVector; TArray<FWp> RevAfter;   // (a revolving door: which, the compartment, 0 waiting 1 stepping in 2 riding 3 stepping out; the way on after it)
		int32 TunA = 0, TunB = 0;    // (the way points inside the jetway: [TunA, TunB) - held within its walls, APaxFlow::FSlice)
		FVector StuckAt = FVector::ZeroVector; float StuckT = 0.f, ReplanT = 0.f, CornerT = 0.f; bool bQueued = false, bDoorWait = false; FString HeldBy; FVector HeldAt = FVector::ZeroVector; int32 HeldN = 0; float HoldT = 0.f; TArray<int32> NoSeat; float SeatBlockT = 0.f; FVector SeatBlockAt = FVector::ZeroVector; int32 LineK = -1; int32 BoardOrd = 0;   // (LineK: their place in the line at the jetway door)   // (HoldT: held behind someone in a jetway, how long) (not getting on: where, how long; behind someone - a queue, not stuck; what held them)
		FVector LooseFrom = FVector::ZeroVector, LooseTo = FVector::ZeroVector; float LooseT = -1.f;       // (truly held by geometry: eased back to the nearest free point)
		int32 Hide = INDEX_NONE, HideTries = 0; float HideIn = 0.f;   // (leaving, to-do 294: the unseen place they walk to - ADPUnseen; how many were seen when they got there)
		bool bHome = false;          // (on the way home: too late, or their flight is off)
		// (late ones paged by name, PaxLate.cpp. Late: 1 at their place airside, 2 on the way to the gate, 3 there in time,
		//  4 too late - told at the gate, 5 at the airline desk downstairs. LateSpot: ELateSpot. Build: 0 slim .. 4 obese, roster)
		uint8 Late = 0, LateSpot = 0, Build = 1, LateStep = 0; bool bFemale = false, bLateRan = false, bLateBreathed = false; int32 Age = 40;
		float LateSpeed = 0.f, LateT = 0.f, LateReact = -1.f; FString Who;
		int8 LateForce = -1; bool bLateMissed = false;   // (the voice test, TestLate: the answer at the closed gate given; the gate closed for them)
		bool bAgent = false;          // (a hired gate agent of yours (PaxGate.cpp): walked by StepAgent, no run (Run -1))
		bool bHubBag = false;        // (came by the town coach with a suitcase: it becomes their check-in bag at FromCoach)
		bool bHubWalk = false, bHubAt = false, bHubOut = false;   // (walking for the town hub / standing at its point / arrived, walking out of view)
		int32 HubKind = 1; USceneComponent* HubBagC = nullptr;   // (the bag's model kind; its mesh in hand while PaxFlow walks them for the hub)
		float FadeT = -1.f; int32 FadeFrom = INDEX_NONE; bool bFadeSwap = false; TWeakObjectPtr<class UMaterialInstanceDynamic> FadeMid;   // (boarding: faded away halfway along the jetway)
		// (boarding into an A320's cabin, PaxCabin.cpp: their seat ("12A"); the walk inside - -1 not in it, 0 the aisle, 1 stowing
		//  at their row, 2 stepping into it; its points in the aircraft's root space; their place in the one aisle queue)
		FString CabSeat; int8 CabPh = -1; int32 CabWi = 0, CabOrd = 0; TArray<FVector> CabWay; TWeakObjectPtr<class ABabylonModel> CabPlane;
		float CabT = 0.f, CabStow = 3.f, CabS = 0.f, CabHold = 0.f, CabSaid = 30.f, GateWait = 0.f, GateSaid = 0.f;
		uint8 Crew = 0; int32 CrewK = -1;   // (the flight crew, PaxCrew.cpp: 0 a passenger, 1 the captain, 2 the first officer, 3 cabin crew; CrewK their boarding order 0..)
	};
	/** The inside of a docked jetway as it stands now, cut every 40 cm from the aircraft's door to the gate: its middle on the floor,
	 *  the way across, and how far to each side a body's middle may be (the walls and whatever stands in, less a body). */
	struct FSlice { FVector C = FVector::ZeroVector, Rt = FVector(0, 1, 0); float Lim = 0.f; };
	struct FRun
	{
		TArray<FSlice> Walk; bool bMeasured = false;
		FString Key, Label, AirlineId, Reg, PlanId;   // (PlanId: its planned leg - Sim/ADPSchedule.h)
		bool bArr = false, bTest = false, bPlayer = false, bDockNoted = false;
		int32 Gate = 2, Jet = INDEX_NONE;
		double DepT = 0.0;          // departure (seconds on the run's clock: the simulation's, the test's own)
		int32 Pax = 0, Visible = 0, Spawned = 0, Aboard = 0, Out = 0, Late = 0, Home = 0;   // (Late: too late to check in; Home: gone home - late, or the flight is off)
		FString Stand; uint8 Way = 0;   // (its stand; EADPPaxWay: jetway, by foot, by bus)
		bool bOff = false, bGone = false, bHideWait = false;   // (cancelled; left; its next one waits for a place nobody sees)
		int32 NBags = 0, NDesk = 0, NLane = 0, NF2 = 0, NBag = 0;   // (how many have a bag to check in, have checked it in, been screened, come up to Floor 2; taken their bag)
		TArray<double> SpawnAt;     // (departures: when each walker gets out of their car; arrivals: off the aircraft)
		TArray<int32> Desks;
		TArray<int32> HubRun; TArray<uint8> HubBag;   // (departures, beside SpawnAt: the town coach run each is booked on (INDEX_NONE: the airport, as before), a suitcase)
		bool bCalled = false, bFinal = false, bClosed = false, bAllLogged = false, bDeplaning = false, bBagsTagged = false;
		float CallBefore = -1.f;
		TArray<int32> Line; TArray<FVector> Slots; double DoorNext = 0.0; double LineSortAt = 0.0, DoorWhyAt = 0.0; int32 LineMax = -1;   // (the line at the gate's jetway door: who, in order; the next one through not before DoorNext; how many places fit)
		double CallT = 0.0, BoardSpanS = 0.0, ArrStart = -1.0, NextArr = 0.0, HoldSince = -1.0, SaidAt = -1.0e9; bool bNoShowGo = false, bLateTun = false;   // (arrivals: HoldSince, bNoShowGo - the wait for the last ones off, given up)
		int32 InTunnel = 0, AtDoor = 0; float DoorT = 0.f, DoorSaid = 30.f;   // (counted four times a second: in the jetway or on their way through the gate's door; waiting at that door shut)
		float DockWait = 0.f;
		TArray<FString> CabSeats; TWeakObjectPtr<class ABabylonModel> CabPlane; double CabLookT = -1.0;   // (departures: each walker's seat, by spawn; the aircraft with a cabin at its jetway - PaxCabin.cpp)
		int32 LateWant = -1, LateN = 0; bool bLatePaged = false; double LatePageT = 0.0;   // (PaxLate.cpp: how many late ones it has, chosen, paged)
		int32 CrewWant = -1, CrewMade = 0, CrewAboard = 0; double CrewNextT = 0.0, CrewSince = -1.0, CrewWaitSaid = -100.0; bool bCrewHeldSaid = false; TArray<FString> CrewFace; TSharedPtr<struct FStreamableHandle> CrewLoad;
		// (C4c: the flight crew through the crew section - StaffPeople walks them in; still in there (bits by CrewK), made (bits), women (bits); sent out: pilots / cabin)
		bool bCrewSec = false, bCrewSecTried = false, bCrewGoP = false, bCrewGoC = false, bCrewSecLate = false; uint16 CrewSecIn = 0, CrewDone = 0, CrewFem = 0; double CrewSecT = -1.0;
		// (C4d: the duty day its crew work - FADPCrewDuty::Id in the career, which of its flights this is; -1 none: crew of their own)
		FString DutyId; int32 DutyLeg = -1;
		bool bDeCab = false, bDeTried = false; int32 DeOff = 0, DeStuck = 0; double DeNextT = 0.0, DeSaidT = 0.0, DeSince = -1.0;   // (arrivals, PaxDeboard.cpp: seated in the cabin and off front rows first; Crew* above: their crew - made, off)   // (PaxCrew.cpp: the flight crew board first - how many, made, aboard; -1 not decided: passengers held)
	};
	struct FGate { int32 N = 0; FString Room; FBox2D Box; FVector2f Jw = FVector2f::ZeroVector; int32 Place = INDEX_NONE; bool bF2 = true;
		FVector2f Desk = FVector2f::ZeroVector; FVector4f Plan = FVector4f(0, 0, 0, 0); };   // (Desk: where its agent stands behind the gate desk, plan x z - TerminalFittings::Gate; Plan: the room x0 z0 x1 z1)
	struct FLine { TArray<int32> Who; };

	TArray<FPx> Pax; TArray<int32> FreePx;
	TArray<FRun> Runs;
	TArray<FGate> Gates;
	FLine DeskLines[20], LaneLines[6];
	TArray<FLine> RevLines;   // (the short queues outside the revolving doors' openings: door x 2 + side)
	FWalkMap Map;
	TArray<FString> Names;
	FString NextFace; TMap<FString, TSharedPtr<struct FStreamableHandle>> FaceLoads; double NextFaceAt = 0.0;   // (the next passenger's body, loaded in the background before they come)
	bool FaceReady();
	TArray<TPair<FVector2f, float>> NoLean;   // (plan points with their keep-out radius: doors, stairs, escalators)
	TArray<FVector> LeanSpots;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Holders;

	bool bReady = false, bTest = false, bTestMade = false;
	TWeakObjectPtr<AActor> DoorsActor, SeatsActor;   // (ignored by the walkers' wall look: doors open for them, chairs are sat on)
	int32 NavBudget = 0; float NavSweepIn = 0.f; TSet<uint64> NoWayLogged; TSet<FString> SeamLogged;   // (the navmesh ways: a few new legs a frame; moving things kept off it; each missing way logged once)
	int32 NAppear = 0, NWaited = 0, NVanish = 0, NWalkOn = 0, NDropped = 0; float HideRetry = 0.f;   // (to-do 294)
	float ReadyIn = 2.f, PollIn = 0.f, SayIn = 20.f, SpawnGap = 0.f, StuckLog = 0.f;
	double RealT = 0.0, SimT = 0.0;
	float F2Z = 600.f, F2Y = 6.f;
	int32 StuckJet = 0, StuckElse = 0;   // (how often someone was truly held, in a jetway / elsewhere: each a fault to be found)
	float SlowDesk = 1.f, SlowLane = 1.f; TMap<int32, float> LaneT;   // (beginners at the desks and the lanes: to-do 301)
	int32 StaffDesk = 99, StaffLane = 99, StaffGate = 99;   // (your passenger service agents / security officers / gate agents on shift)
	int32 Frame = 0, Watched = INDEX_NONE, TotalAboard = 0, TotalOut = 0;
	int32 PhoneWho = INDEX_NONE, PhoneReturn = INDEX_NONE; float PhoneShowIn = -1.f; bool bPhoneShown = false;   // (tests: the camera on someone using a phone at the gate, a while)
	float HallIn = 0.f, HallQuiet = 99.f;   // (passengers on the Grand Hall's ground floor: next count, how long there were none - the security doors)
	bool bRevShown = false; int32 RevReturn = INDEX_NONE; float RevReturnIn = -1.f;   // (tests: the camera shows one revolving door ride, then goes back)
	FRandomStream Rng;

	// setting up and the flights
	bool Prepare();
	void Poll();
	void MakeTestRuns();
	double Clock(const FRun& R) const { return R.bTest ? RealT : SimT; }
	int32 GateRoom(int32 Gate) const;
	int32 WaitRoom(int32 Gate) const { return GateRoom(Gate >= 5 && Gate <= 8 ? Gate - 4 : Gate); }   // (a ground gate's: the room over it, down its stairs when called)
	// ---- by foot or by bus to the aircraft and up the passenger stairs (PaxApron.cpp, to-do 277)
	TMap<int32, TSharedPtr<struct FPaxOut>> Outs;      // (by passenger)
	TMap<FString, TSharedPtr<struct FRunOut>> RunOuts; // (by FRun::Key)
	static int32 PaxGate(const FString& Stand, const FString& Reg);
	void SetStand(FRun& R, const FString& Stand);
	bool ApronCall(int32 i);
	void ApronArrived(int32 i);
	void StepApron(int32 i, float Dt);
	void ApronTick(float Dt);
	struct FPaxOut* ApronNew(int32 i);
	void ApronPose(int32 i, const struct FDriverPose& W);
	void ApronUnpose(int32 i);
	void ApronBus(int32 Ri, struct FRunOut& O, float Dt);
	void ApronGone(int32 i);
	int32 ApronCount(int32 Ri, int32 From, int32 To, int32 Door = -1) const;
	bool ApronStairs(struct FRunOut& O) const;
	FVector ApronQueue(const struct FRunOut& O, int32 k) const;
	FVector ApronDoorSpot(const struct FRunOut& O, int32 Door, float Out) const;
	class AGSE* ApronG = nullptr;
	void ApronWalk(FPx& P, const FVector& To);
	void ApronBack(int32 i);
	// (arriving)
	int32 ApronInside(int32 Ri) const;
	bool ApronCan(int32 Ri, FString& Why) const; bool ApronHolds(int32 Ri) const;
	bool ApronMay(int32 Ri, bool bAgain = false);
	int32 ApronOff(int32 i);
	void ApronIn(int32 i);
	int32 JetwayFor(int32 GateIx) const;
	void ChooseDesks(FRun& R);
	void StepRun(int32 Ri, float Dt);
	void CallBoarding(int32 Ri);

	// people
	int32 SpawnDep(int32 Ri, const FVector& At, bool bTerminalSide);
	int32 SpawnGate(int32 Ri);   // (-ChainGate: straight into the gate's room, the chain test from the gate)
	int32 SpawnHub(int32 Ri, const FVector& At, int32 Trip, bool bBag);   // (to-do 373: at the town hub's shelter, for their coach run)
	void StepAppear(int32 Ri, double Now);   // (to-do 294: the next departing passenger, at a landside place no camera sees)
	int32 SpawnArr(int32 Ri);
	int32 NewPx();
	AActor* Body(const FVector& At, float Yaw, FPx& P);
	void StepPx(int32 i, float Dt);
	bool Follow(FPx& P, AActor* A, float Dt);
	void Idle(FPx& P, AActor* A, float Dt, const FVector* Face = nullptr);
	void Anim(FPx& P);
	void Arrive(int32 i);
	void Finish(int32 i, const TCHAR* Why, bool bKeepBody = false);   // (bKeepBody: handed over alive - the taxi bus, AGSE::TaxiBoard)
	void CarryBag(FPx& P, AActor* A);
	void HubBag(FPx& P, bool bOn);
	bool OutToCoach(int32 i);
	void StepHub(int32 i, float Dt);
	void StartFade(FPx& P, AActor* A);
	// the revolving doors (ATerminalDoors): waiting for an empty compartment, the ride round, out at the far side
	class ATerminalDoors* Doors() const;
	FLine& RevLine(int32 Rev, int32 Side);
	void StartRevolve(int32 i);
	void StepRevolve(int32 i, float Dt);
	void EndRevolve(FPx& P, bool bThrough);
	bool StepFade(FPx& P, AActor* A, float Dt);

	// ways (world points)
	void WayToHall(FPx& P, bool bTerminalSide, int32 RevDoor = INDEX_NONE);
	void LeaveWay(FPx& P, const FVector& From, bool bTerminalSide, float NearX);   // (to-do 294: on to a landside place no camera sees)
	bool LeftUnseen(int32 i);   // (they vanish here: nobody can see it)
	void WayFromHall(FPx& P, const FVector& From);
	bool OutToTaxi(FPx& P);   // (to-do 239b piece 4: instead of WayFromHall, now and then - the taxi bus at the kerb)
	void WayToDesk(FPx& P, int32 Spot);
	void KioskStop(FPx& P);   // (to-do 392: a self check-in kiosk on the way to the desk)
	TArray<double> KioskUntil;   // (each kiosk: busy until then, world seconds)
	void WayToSecurity(FPx& P);
	void WayScreening(FPx& P);
	void WayUpstairs(FPx& P);
	bool WayToWait(FPx& P);
	// (owner 11-30: a gate is a flight's only once its aircraft is in and the arriving passengers are off it, out of the jetway and
	//  out through the gate - true and why while it is still theirs; nobody ever waits in another flight's gate)
	bool ArrHolds(const FRun& R, const FGate& G, FString& Why) const;
	bool InOtherGate(const FVector2D& At, const FGate& Own) const;
	bool ReSeat(FPx& P);
	void BlockedSeat(FPx& P, const TCHAR* Why);
	void StepDoorLine(int32 i, float Dt);   // (boarding: the line at the gate's jetway door, one through at a time)
	void BuildLine(FRun& R);   // (the queue at the jetway door: straight back, round what is in the way, on the walking map)
	FVector LineSlot(const FRun& R, int32 k) const;   // (the way to their chair blocked: another chair, else they stand where they are)
	bool bSeatOnly = false;
	int32 BoardSeq = 0;   // (the order boarders went through the gate's jetway door: FPx::BoardOrd)   // (WayToWait: chairs only)
	void WayToJetway(FPx& P);
	void WayArrivals(FPx& P);
	/** Measures the jetway's inside (once docked; traces across it against the real parts); false: no jetway there. */
	bool Measure(FRun& R);
	int32 SliceAt(const FRun& R, const FVector& At) const;
	bool PastDoor(const FPx& P) const;            // (beyond the gate's jetway door)
	int32 Inside(int32 Ri) const;                 // (an arrival's walkers not yet through the gate's door, the ones still aboard with them)
	#pragma region Cabin
	// Boarding into an A320 with its cabin (PaxCabin.cpp, 2026-11-30): through the door, along the one aisle queue to their
	// row, a pause to stow, a step into the row and down into their own seat (AADPPeople::SitInCabin); sat, they stay with
	// the aircraft at the gate. Only through a docked jetway and the open L1 door - else they wait in the jetway, logged.
	struct FCabSat { TWeakObjectPtr<AActor> A; TWeakObjectPtr<class ABabylonModel> Plane; FString Reg, Seat; FVector At = FVector::ZeroVector; FTransform Rel; };
	TArray<FCabSat> CabSat; int32 CabOrdN = 0; float CabKeepIn = 0.f;
	void CabinSeats(FRun& R);
	class ABabylonModel* CabinPlane(FRun& R);
	bool CabinGate(const FRun& R, class ABabylonModel* Pl, FString& Why) const;
	bool EnterCabin(int32 i);
	void StepCabin(int32 i, float Dt);
	void CabinKeep(float Dt);
	// The flight crew board first (PaxCrew.cpp, owner 2026-11-30): captain, first officer, then the cabin crew, through the same
	// door line and jetway as the passengers; the passengers are held until the last of them is aboard.
	void CrewStart(int32 Ri);                     // (at the boarding call: how many crew walk)
	void StepCrew(int32 Ri);                      // (made one after another at an unseen place in the gate room)
	bool CrewBoarded(const FRun& R) const { return R.CrewWant == 0 || (R.CrewWant > 0 && R.CrewAboard >= R.CrewWant); }
	bool CrewCabin(int32 i);                      // (into the cabin: the way to their place)
	void StepCrewCabin(int32 i, float Dt);
	void CrewArrived(int32 i, const TCHAR* How, bool bKeepBody);
	bool CrewPlaceRoot(int32 K, FVector& At, FVector& Face) const;   // (a crew member's own place in the cabin, aircraft root space)
	// Deboarding at a jetway gate (PaxDeboard.cpp, owner 2026-11-30): boarding in reverse - the arrival's walkers and crew sit
	// or stand in the A320's cabin before its door opens, get off front rows first, one stands when the aisle by their row is
	// free, never past the one ahead; crew last, captain last; at the door on along the jetway (EDo::ArrIn, ArrWay).
	bool DeboardCabin(int32 Ri);                 // (true while the run is the cabin's: seats them, then lets them off)
	void DeboardRelease(int32 Ri, class ABabylonModel* Pl);
	void StepDeboard(int32 i, float Dt);
	bool DeboardWay(int32 i);
	void DeboardOut(int32 i);
	void CrewOffDuty(int32 i);
	void CrewOffGate(int32 i);                    // (the old way off duty: to an unseen spot in the gate room)
	void CrewHomeIn(int32 i);                     // (at the F2 staff lobby door: handed to StaffPeople, else the old way)
	void CrewSection(int32 Ri);                   // (departures: in through the crew section, out to the gate in good time - PaxCrew.cpp)
	// The duty day (C4d, owner 12-05, PaxCrew.cpp): 2-4 of the planned flights per crew, saved in the career (FADPWorld::CrewDuties);
	// in the morning they change at the locker, between flights they wait in the F1 crew lounge, at the end they change back.
	void DutyRoster();
	FADPCrewDuty* DutyFind(const FString& Id);
	FADPCrewDuty* DutyForDep(FRun& R);
	FADPCrewDuty* DutyForArr(const FRun& R);
	int32 DutyNext(FADPCrewDuty& D, int32 From);   // (the next flight of the day still to fly, or INDEX_NONE: the day is over)
	static FString CrewKey(const FRun& R, int32 g);
	double DutyRosterT = -1e9;
	void CrewBody(int32 Ri, int32 k, class AActor* A, bool bWalked);
	bool ArrCab(const FRun& R, const FGate& G, FVector& At, FVector& Mid, FVector& Ro);
	void ArrWay(FPx& P, FRun& R, const FGate& G, const FVector& Mid, const FVector& Ro);
	#pragma endregion
	void GateDoors(float Dt);                     // (which gates' jetway doors stand open for passengers now - to-do 234)
	bool PlaneAtJetway(const class AJetwayRigs* J, int32 Jet, const FString& Reg) const;   // (the flight's aircraft at that jetway's stand)
	float GateDoorsIn = 0.f;
	void GoHome(int32 i, const TCHAR* Why);
	/** Late passengers paged by name (PaxLate.cpp): chosen on Floor 2, at a real place airside; paged, they hurry or run to
	 *  the gate, apologise - or, the gate closed, hear why from the agent and walk to their airline's desk downstairs. */
	TMap<FString, uint32> Looks;   // (the roster by body: bit 0 female, bits 1-7 age, bits 8-10 build)
	TMap<FString, TArray<FString>> LateLines;   // (Data/dialogue-late.json)
	struct FLateSaid { FString Line; FVector At; double T; };
	TArray<FLateSaid> LateSaid;    // (the lines said lately, and where: nobody near repeats one)
	bool bLateLoaded = false;
	bool LateChoose(int32 i);
	void LateWho(FPx& P);                          // (their sex, age, build and name as called, from the roster)
	bool LateGoTo(int32 i, uint8 Spot);            // (to a free point in that place airside, a whole way there; Late 1)
	int32 LateTestI = INDEX_NONE;                  // (the voice test's newest late one)
	bool StepLate(int32 i, float Dt);
	void LatePage(int32 Ri);
	void LateReact(int32 i);
	void LateAfter(int32 i, float Dt);
	void LateToDesk(int32 i);
	FString LateLine(const FString& Kind, const FVector& At, const FRun& R);
	void LateSay(AActor* A, const FString& Words, const FString& Voice, float Ex);
	bool LateClosed(const FRun& R, int32& Why) const;
	/** Hired gate agents (PaxGate.cpp, to-do 206): one of your gate agents on shift walks to the desk of every gate that boards,
	 *  stands behind it facing the queue and talks to the late ones; leaves once the flight is closed and they are seen to. */
	struct FAgent
	{
		FString Id, Name, Face; bool bWoman = false;
		int32 Gi = INDEX_NONE, Px = INDEX_NONE; uint8 Phase = 0;   // (0 the body loading, 1 walking to the desk, 2 at it, 3 walking away)
		TSharedPtr<struct FStreamableHandle> Load; double NeedT = 0.0, LookUntil = 0.0, RetryT = 0.0; TWeakObjectPtr<const AActor> LookAt;
	};
	TArray<FAgent> Agents; float AgentsIn = 0.f; TSet<FString> AgentSaid;
	void AgentsTick(float Dt);
	void StepAgent(int32 i, float Dt);
	bool AgentSpot(const FGate& G, const FVector& Away, float MinCm, FVector& Out) const;
	/** The agent standing at a gate's desk now (null: none there). */
	const FAgent* AgentAt(int32 Gate) const;
	AActor* AgentActor(const FAgent* Ag) const { return Ag && Pax.IsValidIndex(Ag->Px) ? Pax[Ag->Px].A.Get() : nullptr; }
	/** The agent at that gate turns to someone for a while (talking to them). */
	void AgentLook(int32 Gate, const AActor* Who, float Seconds);
	void AgentSay(const FAgent* Ag, AActor* Fallback, const FString& Words);
public:
	/** For the Crew screen: a gate agent's work now; false: not at a gate. */
	static bool AgentStatus(const UWorld* W, const FString& StaffId, FString& Doing, FString& Where);
private:
	void Held(int32 i, float Dt);
	void AddPlanWay(FPx& P, int32 FromPlace, const FVector& FromPlan, int32 ToPlace, const FVector& ToPlan, bool bJit = true);
	void Crossing(FPx& P, bool bToTerminal, float NearX);
	FVector DeskSpot(int32 Desk, int32 K) const;
	FVector LaneSpot(int32 Lane, int32 K) const;
	bool WallSpot(const FPx& P, const FBox2D& Region, FVector& Out, float& Yaw);
	/** A road, pavement or car park over that point (up to a person's height) outside: its height there (to-do 287). */
	bool RoadAbove(const FVector& Feet, float& Z) const;
	FVector CarParkSpot();
	FVector PlanOf(const FVector& W) const { return FVector(W.X / 100.f, W.Z / 100.f, -W.Y / 100.f); }
	static FVector PW(float X, float H, float Z);
	float GroundZ(float PlanX, float PlanZ) const;
	FVector Jit(const FPx& P, const FVector& W) const { return W + FVector(P.Jit.X, P.Jit.Y, 0.f); }
};
