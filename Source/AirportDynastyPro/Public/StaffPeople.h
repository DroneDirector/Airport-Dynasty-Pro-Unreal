// Your hired staff are the people in the 3D airport (to-do 206, docs/Hired-Crew-Plan.md): everyone you employ in a ground
// role whose shift is on is their own MetaHuman - their name, always the same face, their role and shift - coming out of
// a ramp room's staff door at the start of it, standing by at the gates between jobs, and back in through the door when
// it ends. Part 1: the people and the pool the vehicles' crew code asks (FindFree / Claim / Release / Missing). On
// by default since part 2b (adp.HiredCrew 1); 0: nothing here does anything, the fixed ground team works as before.
// Who is hired, their shift and their face live in the simulation's person records (FADPPerson: Id, Shift, Face), so a
// saved career brings the same people back; what they are doing this moment is not kept.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "StaffPeople.generated.h"

struct FStreamableHandle;
struct FADPPerson;
struct FADPWorld;
class ATugs;

/** What a ground crew member can do. The simulation has one ramp role, "ground", for all of it. */
enum class EStaffDuty : uint8 { TugDriver, PushbackHandler, WingWalker, GpuHandler, TractorDriver, BaggageHandler, LoaderOperator, CleanDriver, Cleaner, FuelDriver, CaterDriver, CaterLoader, WaterDriver, StairsDriver, StairsHelper, DeicerDriver, DeicerOperator, AmbuDriver, AmbuHelper, TaxiDriver, BusDriver, Mechanic };
/** The jobs of a turn-round that need ground crew. */
enum class EStaffTask : uint8 { Gpu, BagsOut, BagsIn, Loader, Pushback, Bags, Relief, Chocks, Cleaning, CleanRelief, Fuel, Catering, CaterRelief, Water, Toilet, Stairs, Deice, Ambulift, PushHelp, PushDriver, Taxi, ApronBus, BusCharge, DeiceRelief, Maint };   // (Bags: a train and its belt loader together; Relief: one for somebody who vanished at work)

UCLASS()
class AIRPORTDYNASTYPRO_API UStaffPeople : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UStaffPeople* Get(const UWorld* W);
	/** adp.HiredCrew: your hired people do the ground work (off: the fixed stand-in team, as before). */
	static bool On();
	/** On, and you employ enough ground crew here for the smallest job (2): your own flights are theirs. Fewer (a new game): the
	 *  handling agent's stand-ins work them, said in the log. */
	bool Hires() const { return HiresRole(TEXT("ground")); }
	/** You employ the smallest team of a role here (2; the taxi bus: its 1 driver). */
	bool HiresRole(const TCHAR* Role) const;
	int32 OnDuty(const FString& Role) const;
	static constexpr int32 NumDuties = int32(EStaffDuty::Mechanic) + 1;
	static constexpr int32 NumTasks = int32(EStaffTask::Maint) + 1;
	/** How many of a role can do every job of it: 1 for a bus, the taxi bus, fuel, water; 2 for the others. */
	static int32 LeastOf(const FString& Role);
	/** The built people of a sex the hired ones can look like (to-do 301). */
	static int32 NumFaces(bool bWoman);
	/** The task that asks for one person to take over from somebody of this role. */
	static EStaffTask ReliefOf(const FString& Role);

	// ---- the pool
	struct FNeed { EStaffDuty Duty; int32 Min = 1, Full = 1; };   // (Min: without them the job can't start; Full: the real team)
	static void Needs(EStaffTask Task, TArray<FNeed>& Out);
	/** The simulation's role that does a duty. */
	static const TCHAR* RoleOf(EStaffDuty Duty);
	static const TCHAR* DutyName(EStaffDuty Duty);
	static const TCHAR* TaskName(EStaffTask Task);
	/** The nearest person free for a duty (their staff id; empty: nobody). */
	FString FindFree(EStaffDuty Duty, const FVector& Near) const;
	struct FTaken { EStaffDuty Duty = EStaffDuty::TugDriver; FString Id; TWeakObjectPtr<AActor> A; };
	/** How much longer a team's timed work takes (to-do 301; 1: nobody of it is a beginner). */
	static float SlowOf(const UWorld* W, const TArray<FTaken>& Team);
	static float SlowOf(const UWorld* W, const FString& StaffId);
	/** The queue (part 2): asks for a task's smallest team, all of it or nobody - claimed and given in Out when it is this
	 *  job's turn (the earliest departure first) and they are free; false: it waits (ask again every couple of seconds; a job
	 *  not asked for 10 s is out of the queue). Near: where they are needed; What: "LX 123 pushback". */
	bool AskTeam(const FString& Key, EStaffTask Task, const FDateTime& When, const FVector& Near, const FString& What, TArray<FTaken>& Out);
	/** One more person for a job (a wing walker): only somebody no waiting job needs. */
	bool AskExtra(EStaffDuty Duty, const FVector& Near, const FString& What, FTaken& Out);
	/** Why a job waits now ("1 pushback handler (none on shift)"); empty: it isn't waiting. */
	FString WaitsFor(const FString& Key) const;
	/** Every job that waits for people, as the missing-staff text. */
	FString Waiting() const;
	/** The faces your ground staff wear (given now if they have none yet): the stand-ins take others. */
	void Faces(TSet<FString>& Out);
	/** Takes a person for a job: from now on the caller moves and poses them, until Release. Null: not free (any more). */
	AActor* Claim(const FString& StaffId, const FString& Job);
	/** Done (or given up): back to their place by the gates, or home if their shift is over. Called with the person outdoors
	 *  on the apron, on their feet, out of any vehicle. */
	void Release(const FString& StaffId);
	/** Still on shift (false: their shift is over - finish and go home; unknown people too). */
	bool OnShift(const FString& StaffId) const;
	int32 NumFree(EStaffDuty Duty) const;
	/** Who is missing to start a task now ("1 pushback handler (none on shift)"); empty: enough people are free. */
	FString Missing(EStaffTask Task) const;
	/** A person's name; their actor (null: not in 3D now); the person an actor is (empty: none of them). */
	FString NameOf(const FString& StaffId) const;
	AActor* ActorOf(const FString& StaffId) const;
	FString IdOf(const AActor* A) const;
	/** Called into your office (owner 11-26, OfficeCall.h): taken off their job if free (false: busy or unknown) - their body at
	 *  their place hidden until CallOver; Face and Name for the one who walks to your office (Visitor: it, for IdOf). */
	bool CallIn(const FString& StaffId, FString& Face, FString& Name);
	void Visitor(const FString& StaffId, AActor* V);
	void CallOver(const FString& StaffId);
	/** What they are doing and where, for the Crew screen; false: not in 3D now (off shift). */
	bool Status(const FString& StaffId, FString& Doing, FString& Where) const;
	/** Their face (one of the built people of their sex, kept in their record; given now if they have none) - for the people of yours
	 *  that come in 3D outside the ramp: the gate agents, PaxGate.cpp. False when there is no such person or no face. */
	bool FaceFor(const FString& StaffId, FString& Face);
	/** Their look on a body made from their face (FaceFor): call right after spawning it, before its parts are made. */
	void DressAs(AActor* A, const FString& StaffId) const;

	// ---- faces on the hire card = faces in 3D (owner 12-01)
	/** Everyone looking for work and everyone of yours gets a face now (kept in their record, saved): one nobody on your staff
	 *  wears while the job's built people last (its own: pilot, cabin, security, fire; the ground people for the other jobs),
	 *  then a worn one with another look (Look). No two of yours or of the candidates ever share face and look. Called before
	 *  the Crew screen lists them, so the card shows the face the person then has in 3D. StandIns: faces the handling
	 *  agent's stand-ins wear now (avoided while others are left). */
	static void FaceEveryone(FADPWorld& W, const TSet<FString>& StandIns);
	/** Hiring: keeps the face on their card; another look only if one of yours already wears that very face and look. */
	static void FaceOnHire(FADPWorld& W, FADPPerson& P);
	/** A look on a body: 0 as built; more: hair a shade lighter or darker, the beard off (if they have one), clothes lighter
	 *  or darker (hi-vis stays hi-vis). The same look always looks the same. */
	static void Dress(AActor* A, int32 Look);
	/** What a look changes, for the card ("darker hair, clean-shaven, lighter clothes"); empty: as built. */
	static FString LookText(int32 Look);
	/** The ready-made portrait of a face (one 512x512 PNG per built person, Content/Data/Portraits/<face>.png, made by
	 *  Tools/make_portraits.py and shipped as a plain file); empty: none yet (the card shows the initials). It shows the face as
	 *  built - a Look (hair, beard, clothes shade) is not in it. */
	static FString PortraitFile(const FString& Face);
	/** The faces the handling agent's stand-ins wear now. */
	void StandInFaces(TSet<FString>& Out) const;
	/** Everyone hired: shift, face, place, job - into the log (adp.CrewList). */
	void Dump() const;

	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UStaffPeople, STATGROUP_Tickables); }
	virtual void Deinitialize() override;
	/** The ramp-level door nearest a stand (its room, X0 its west end; INDEX_NONE: none), taken whole while a wheelchair goes through it. */
	int32 RampNear(float StandX, float& X0) const;
	bool RampTake(int32 R);
	void RampFree(int32 R);
	bool RampSeen(int32 R) const;
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }

private:
	enum class EState : uint8 { Load, Wait, Out, Back, Ready, Busy, Leave };   // loading the body; waiting for the room; out of the door; walking back after a job; free; at a job; going home
	struct FLeg { FVector At; bool bDoor = false; bool bFeet = false; FVector Badge = FVector::ZeroVector; };   // (Badge: a crew-section card-reader door on the way to this point - its middle; opened by their badge, walked through once it stands open)   // (bDoor: the way to this point goes through the ramp room's door)
	struct FStaff
	{
		FString Id, Name, Role, Face, Shift, Job;
		int32 Look = 0;   // (their face varied: FADPPerson::Look)
		bool bCalledIn = false, bWanted = true, bInRoom = false, bOvertime = false, bBeginner = false;
		bool bLand = false;   // (the landside crew - the taxi bus driver: from the car park over the crossing to the kerb, no ramp room)
		EState State = EState::Load;
		TSharedPtr<FStreamableHandle> Handle;
		TWeakObjectPtr<AActor> A;
		TWeakObjectPtr<AActor> Visit;   // (called into your office: the body walking to it - OfficeCall.h)
		TArray<FLeg> Way;
		int32 Room = INDEX_NONE, Slot = INDEX_NONE; int32 Idle = 0;   // (Idle: claimed but at no job, looked at every 2 s)
		float Speed = 0.f, BlockedT = 0.f, SideT = 0.f; FVector SideDir = FVector::ZeroVector;
		// the crew section (to-do 406 C4a, StaffShift.cpp): their locker, where they are in the shift-start / shift-end chain
		// (0: not in it), a step within that place (the locker door, the badge gate), its timer and the reaching hand's weight
		FString Locker; int8 Crew = 0, Sub = 0; float CrewT = 0.f, CrewK = 0.f, HandW = 0.f;
		// (C4b: Civvies - the built copy of their face in civilian clothes (<face>_civ), empty when none is built; bCiv - wearing
		//  it now; Flight - a flight crew member of PaxFlow (its key), not a hired worker; C4d: bRest - between two flights of
		//  their duty day, in the crew lounge at place RestSpot)
		FString Civvies, Flight; bool bCiv = false, bGo = false, bWoman = false, bRest = false; int8 FlightK = 0, RestSpot = -1; TSharedPtr<FStreamableHandle> SwapLoad;
	};
	struct FRoom { float BagX = 0.f; int32 Gate = 0; float X0 = 0.f; int8 Dir = 0; int32 Inside = 0; float NextSpawn = 0.f; bool bNoDoor = false; };   // Dir: people going out (1) / in (2) through its one door now
	TArray<FStaff> Staff;
	struct FAsk { FString Key, What, Role, Why; EStaffTask Task = EStaffTask::Gpu; int32 Need = 0; FDateTime When, Since; double Last = 0.0; };
	TArray<FAsk> Asks;                       // the jobs that wait, the earliest departure first
	struct FExtra { int32 Need = 0; double Last = 0.0, Raised = 0.0; };
	TMap<FString, FExtra> Extras;            // role -> one more wanted on duty: an extra hand nobody free for (AskExtra) - Roster calls in the next off shift
	void DropOldAsks();
	void CheckClaims();
	mutable TMap<FString, bool> SaidHires;
	/** Free to be given a job: standing by, or on the way back from the last one. */
	bool IsFree(const FStaff& S, const FString& Role) const;
	/** The way along the terminal (under the jetways' fixed corridors, clear of their columns) when it is far. */
	void AlongWall(FStaff& S, const FVector& To) const;
	TArray<FRoom> Rooms;
	bool bRolesChecked = false; TSet<FString> SaidNever;
	void CheckRoles() const; void NeverCame(const FADPPerson& P, const TCHAR* Why);
	bool bRooms = false, bSaidReuse = false, bSaidNoDoor = false;
	float Poll = 0.f, NextBody = 0.f;
	mutable double NextLook = 0.0;
	TWeakObjectPtr<ATugs> Tugs;

	void FindRooms();
	// the crew section (to-do 406 C4a, StaffShift.cpp): one locker each, kept in their record; on and off duty through the
	// staff entrance, the badge gate, their changing room and locker (its door by hand) - then the briefing room or the job
	bool bCrew = false;                      // the plan has the crew section (its entrance and its apron door)
	TMap<FString, float> ChgX;               // changing room (F1-CREW-CHG-<name>) -> its door's x off the corridor
	mutable TSet<FString> SaidCrew;                // (warnings said once)
	void GiveLockers(FADPWorld& W);
	// the flight crews through the crew section (C4b): PaxFlow hands their faces in, they come in at the staff entrance,
	// leave their coat at a CABIN locker, are briefed and wait in the Floor 2 staff lobby until PaxFlow lets them go out
	// onto the Floor 2 walk (FlightGo) and takes their body there (FlightTake); after the flight the other way (FlightHome)
	TArray<FStaff> Flights;
public:   // (PaxFlow hands its flight crews in and takes them back, C4c)
	bool FlightRoute() const { return bCrew && ChgX.Num() > 0; }
	/** In at the staff entrance in civilian clothes, the uniform on at the locker (InOutLocker: the duty's locker, kept for the day). */
	bool FlightIn(const FString& Key, const FString& Face, const FString& Role, bool bWoman, int32 K, FString* InOutLocker = nullptr);
	void FlightGo(const FString& Key);
	/** Their body once out on the Floor 2 walk (then no longer here); null while on the way. bGone: not here at all. */
	AActor* FlightTake(const FString& Key, bool& bGone, int32* OutK = nullptr);
	bool FlightHome(AActor* A, const FString& Key, const FString& Face, const FString& Role, bool bWoman, const FString& Locker = FString());
	/** Between two flights of a duty day (C4d): from the F2 staff lobby door down to a free place in the crew lounge; there
	 *  until FlightGo, then back up and out onto the walk (FlightTake as after the briefing). */
	bool FlightRest(AActor* A, const FString& Key, const FString& Face, const FString& Role, bool bWoman, int32 K);
	/** Which members (bits by K) of the keys starting with Prefix rest in (or walk to) the crew lounge. */
	uint16 FlightResting(const FString& Prefix) const;
	/** Outside the F2 staff lobby's door on the walk, where PaxFlow hands them over both ways. */
	static FVector FlightDoor();
private:
	void StepFlight(FStaff& S, float Dt);
	/** The built civilian copy of a face (its name), empty and said once when none. */
	FString CivviesOf(const FString& Face, const FString& Role) const;
	/** Changes them into the other body behind the open locker door (the work outfit or the civilian clothes); false while it loads. */
	bool SwapBody(FStaff& S, bool bToCiv);
	static FString LockerRoom(const FString& Role, bool bWoman);
	bool CrewOn(const FStaff& S) const;
	FVector CrewSpawn() const;
	/** One step of their way through the crew section; true when that part of the chain is over (on duty: at their ramp
	 *  room, ready for its way out; off duty: gone home). */
	bool CrewStep(FStaff& S, float Dt);
	bool AtLocker(FStaff& S, float Dt);
	bool AtGate(FStaff& S, float Dt);
	void CrewHand(FStaff& S, float Dt, bool bOn, const FVector& At, const FVector& Palm, const FVector& Fingers);
	void LockerLegs(FStaff& S, bool bIn) const;
	void CrewLegs(FStaff& S, int32 Part) const;
	void CrewSay(const FString& Key, const FString& Text) const;
	void Roster(FADPWorld& W, const FDateTime& Now);
	void GiveShift(FADPWorld& W, const FString& Id) const;
	void GiveFace(FADPWorld& W, const FString& Id);
	void StepOne(FStaff& S, float Dt);
	void Body(FStaff& S);
	void WayOut(FStaff& S) const;
	void WayIn(FStaff& S) const;
	/** One step along the way; true when it is walked. */
	bool Walk(FStaff& S, float Dt);
	void Turn(FStaff& S, float Yaw, float Dt) const;
	bool Blocked(const FVector& At) const;
	bool PlayerInRoom(const FRoom& R) const;
	bool EnterDoor(FStaff& S, int8 Dir);
	void LeaveDoor(FStaff& S);
	void Gone(FStaff& S);
	FVector SpotOf(const FStaff& S) const;
	// the landside crew (to-do 239b): arrive at the car park like the passengers, over the zebra crossing at x 48, along the
	// pavement to their place behind the taxi bus; home the same way
	FVector LandSpot(const FStaff& S) const;
	void LandWayOut(FStaff& S) const;
	void LandWayIn(FStaff& S) const;
	bool LandUnseen(const FVector& At) const;
	FVector DoorOf(const FRoom& R) const;
	const FStaff* Find(const FString& Id) const;
	FStaff* Find(const FString& Id) { return const_cast<FStaff*>(const_cast<const UStaffPeople*>(this)->Find(Id)); }
	static const TCHAR* StateName(EState S);
};
