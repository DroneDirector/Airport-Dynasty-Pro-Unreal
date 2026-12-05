// The flight crew board first (owner 2026-11-30): at the boarding call of a departure through a jetway, the flight crew -
// the captain first, then the first officer, then the cabin crew (4 for an A320, 3 for an A319) - are made one after
// another at a place in the gate's room no camera sees (AgentSpot, as the gate agents), in their uniforms (the roster's
// "pilot" and "cabin" people), and walk the passengers' own way: the door line (BuildLine/StepDoorLine, one through the
// door at a time, never past the one ahead), the jetway (WayToJetway, Follow), the L1 door (CabinGate). No passenger is
// let off their seat for the door line until the last of the crew is aboard (APaxFlow::StepPx: bDue; the Call step).
// In the A320's cabin they walk the aisle to their place (never into the one ahead of them): the pilots to the cockpit
// seats, sitting with the sitting IK on the seats' own points ("CPT" / "FO" in Data/a320-cabin-ik.json) - the A320
// model has NO cockpit seats yet (2026-11-30: no seat part in A320.glb or a320cabin.glb, only CockpitWall / CockpitDoor),
// so until those points exist they stand just aft of the cockpit door, facing it, and that is logged; the purser at the
// L1 door (in front of the forward jump seat, facing the door), the others at the aft doors and galley. Aboard, they stay
// with the aircraft like the seated passengers (CabSat, CabinKeep). Aircraft without the cabin: they fade in its door.

#include "PaxFlow.h"
#include "JetwayRigs.h"
#include "Turnaround.h"
#include "ADPLog.h"
#include "People.h"
#include "PeopleLayers.h"
#include "StaffPeople.h"
#include "PaxNav.h"
#include "PaxAnimInstance.h"
#include "BabylonModel.h"
#include "A320Cabin.h"
#include "Sim/ADPSim.h"
#include "Sim/ADPSimData.h"
#include "Sim/ADPBoards.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"

namespace PaxCrewT
{
	// (their places, in metres of the cabin layout (Data/a320-cabin.json): S aft of its reference, X to the right; facing:
	//  0 the nose, 1 the L1 door (left). The cockpit wall is at s 3.55 with its door between the galley G1 (left) and LAV A
	//  (right), x -0.42..0.42; door 1 s 4.51-5.52; LAV D/E aft walls s 29.12, galley G5 from s 30.22, the aft doors s 29.17-30.13)
	struct FPlace { float S, X; uint8 Face; const TCHAR* What; };
	static const FPlace Places[] = {
		{3.85f, 0.f, 0, TEXT("just aft of the cockpit door")},            // captain (fallback: no cockpit seat points)
		{4.40f, 0.f, 0, TEXT("just aft of the cockpit door, behind the captain")},   // first officer (fallback)
		{4.85f, 0.90f, 1, TEXT("at door L1, in front of the forward jump seat")},   // the purser
		{29.60f, -0.80f, 0, TEXT("at the aft left door (L4)")},
		{29.60f, 0.80f, 0, TEXT("at the aft right door (R4)")},
		{29.95f, 0.f, 0, TEXT("in the aft galley")},
	};
	constexpr float S0 = 5.18f;          // (root Y = (S - S0) * 100: row 1's seat back s 6.76 is IK y -1.58, Blender y = S0 - s)
	const TCHAR* RoleWord(uint8 Crew) { return Crew == 1 ? TEXT("captain") : Crew == 2 ? TEXT("first officer") : TEXT("cabin crew"); }
}

#pragma region Start
void APaxFlow::CrewStart(int32 Ri)
{
	FRun& R = Runs[Ri];
	if (R.bArr || R.CrewWant >= 0) return;
	// (only through a jetway for now: by foot or by bus the crew are not walked yet - PaxApron.cpp)
	if (R.Jet == INDEX_NONE || R.Way) { R.CrewWant = 0; ADP_LOG(TEXT("PaxFlow: flight crew of %s - not walked (%s): the passengers board at once"), *R.Label, R.Way ? TEXT("a remote stand") : TEXT("no jetway")); return; }
	int32 Cabin = 4;   // (Airbus: one per 50 seats - A320 4, A319 3; the A321 would need a fifth place: 4 for now)
	if (const UADPSim* Sim = UADPSim::Get(this))
		if (const FADPAircraft* Ac = Sim->World.Aircraft.FindByPredicate([&](const FADPAircraft& X) { return X.Reg == R.Reg; }))
			if (Ac->TypeId.Contains(TEXT("319"))) Cabin = 3;
	R.CrewWant = 2 + Cabin; R.CrewMade = R.CrewAboard = 0; R.CrewSince = RealT; R.CrewNextT = RealT;
	ADP_LOG(TEXT("PaxFlow: flight crew of %s - %d walk first at gate %d (captain, first officer, %d cabin crew); the passengers wait until they are aboard"), *R.Label, R.CrewWant, R.Gate, Cabin);
}

void APaxFlow::StepCrew(int32 Ri)
{
	FRun& R = Runs[Ri];
	if (R.CrewWant < 0) CrewStart(Ri);
	if (!R.bCrewHeldSaid && !CrewBoarded(R))
		for (const FPx& X : Pax) if (X.St != EPx::Gone && X.Run == Ri && !X.Crew && !X.bArr && Clock(R) >= X.BoardAt)
		{
			R.bCrewHeldSaid = true;
			ADP_LOG(TEXT("PaxFlow: %s's passengers held at gate %d - the flight crew board first (%d of %d aboard)"), *R.Label, R.Gate, R.CrewAboard, R.CrewWant);
			break;
		}
	// (walked in through the crew section: waiting at the gate until the aircraft is ready for them - BoardAt far off)
	bool bHeld = false; for (const FPx& X : Pax) if (X.St != EPx::Gone && X.Run == Ri && X.Crew && !X.bArr && X.BoardAt > 1.0e11) { bHeld = true; break; }
	if (R.CrewWant <= 0 || (R.CrewMade >= R.CrewWant && !bHeld) || RealT < R.CrewNextT || R.bOff || R.bGone || R.bNoShowGo) return;
	// (owner 11-30: nobody boards while others get off the same aircraft - the crew come only when their aircraft is docked at
	//  the jetway and every walker and crew member of the flight before is off it and out of the jetway)
	{
		const AJetwayRigs* Jr = AJetwayRigs::Get(GetWorld());
		const bool bDocked = Jr && R.Jet != INDEX_NONE && Jr->State(R.Jet) == AJetwayRigs::EState::Docked && PlaneAtJetway(Jr, R.Jet, R.Reg);
		int32 Off = 0; FString Who;
		if (R.Jet != INDEX_NONE) for (int32 a = 0; a < Runs.Num(); ++a) if (a != Ri && Runs[a].bArr && !Runs[a].bGone && Runs[a].Jet == R.Jet) if (const int32 n = Inside(a)) { Off += n; Who = Runs[a].Label; }
		// (and time between, as at a real turn-round: the crew change comes 5 minutes after the turnaround's deplaning is done -
		//  the crew before off, the cleaners in; the passengers then wait for the "board" task, after the cleaning)
		bool bGap = true; float GapLeft = 0.f;
		if (const ADPTurnaround::FTurn* Tt = ADPTurnaround::All().FindByPredicate([&](const ADPTurnaround::FTurn& X) { return X.Reg == R.Reg; }))
			if (Tt->bArrival) if (const ADPTurnaround::FTask* Dp = Tt->Tasks.FindByPredicate([](const ADPTurnaround::FTask& K) { return K.Id == TEXT("deplane"); }))
			{
				const float Since = float((ADPTurnaround::LastNow() - Tt->OnBlocks).GetTotalMinutes());
				GapLeft = Dp->Start + Dp->Dur + 5.f - Since;
				bGap = Dp->bDone && GapLeft <= 0.f;
			}
		if (!bDocked || Off > 0 || !bGap)
		{
			if (RealT - R.CrewWaitSaid > 60.0) { R.CrewWaitSaid = RealT; ADP_LOG(TEXT("PaxFlow: flight crew of %s wait at gate %d - %s"), *R.Label, R.Gate, Off > 0 ? *FString::Printf(TEXT("%d of %s still to get off"), Off, *Who) : !bDocked ? TEXT("their aircraft not docked at the jetway yet") : *FString::Printf(TEXT("deplaning done, the crew change about %.0f min from now"), FMath::Max(1.f, GapLeft))); }
			R.CrewNextT = RealT + 2.0; R.CrewSince = RealT; return;
		}
	}
	// (the ones who came through the crew section and wait at the gate: now on to the jetway door, in their order)
	if (bHeld)
		for (FPx& X : Pax) if (X.St != EPx::Gone && X.Run == Ri && X.Crew && !X.bArr && X.BoardAt > 1.0e11)
		{
			X.BoardAt = Clock(R) + 2.0 * X.CrewK;
			ADP_LOG(TEXT("PaxFlow: flight crew of %s: %s %s boards now - the aircraft at gate %d is ready for the crew"), *R.Label, PaxCrewT::RoleWord(X.Crew), *X.Id, R.Gate);
		}
	if (R.CrewMade >= R.CrewWant) return;
	// (the next one not walked in through the crew section and not made yet)
	int32 k = INDEX_NONE;
	for (int32 n = 0; n < R.CrewWant && n < 16; ++n) if (!((R.CrewSecIn | R.CrewDone) & (1 << n))) { k = n; break; }
	if (k == INDEX_NONE) return;   // (the rest are still on their way through the crew section)
	AADPPeople* People = AADPPeople::Get(GetWorld());
	const int32 Gi = GateRoom(R.Gate);
	if (!People || !Gates.IsValidIndex(Gi)) return;
	const FGate& G = Gates[Gi];
	// (never held for ever: nobody can be made in two minutes - the rest are counted aboard, and said so)
	auto GiveUp = [&](const TCHAR* Why)
	{
		ADP_WARN(TEXT("PaxFlow: flight crew of %s - %s for %.0f s: %d of %d made, the rest not walked (the passengers may board)"), *R.Label, Why, RealT - R.CrewSince, R.CrewMade, R.CrewWant);
		R.CrewWant = R.CrewMade;
	};
	// their bodies: the roster's people in uniform, loaded in the background first
	if (R.CrewFace.Num() < R.CrewWant)
	{
		R.CrewFace.Reset(); TArray<FSoftObjectPath> Load;
		for (int32 m = 0; m < R.CrewWant; ++m)
		{
			FString F;
			for (int32 t = 0; t < 10; ++t) { F = People->PickRole(m < 2 ? TEXT("pilot") : TEXT("cabin")); if (!R.CrewFace.Contains(F)) break; }
			if (F.IsEmpty()) { GiveUp(m < 2 ? TEXT("no pilot in the people roster") : TEXT("no cabin crew in the people roster")); return; }
			R.CrewFace.Add(F); Load.Append(ADPLayers::Paths(F));
		}
		if (Load.Num()) R.CrewLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(Load);
	}
	if (R.CrewLoad.IsValid() && !R.CrewLoad->HasLoadCompleted()) { if (RealT - R.CrewSince > 120.0) GiveUp(TEXT("their bodies still loading")); return; }
	const float Fy = G.bF2 ? F2Y : 0.f;
	const FVector Near = PW(G.Jw.X, Fy, G.Jw.Y - 4.f);   // (the room's side of the jetway door, on the walking map)
	FVector At;
	if (!AgentSpot(G, Near, RealT - R.CrewSince < 30.0 ? 900.f : 400.f, At))
	{
		if (RealT - R.CrewSince > 120.0) GiveUp(TEXT("no unseen place in the gate's room"));
		else R.CrewNextT = RealT + 2.0;
		return;
	}
	const FVector Dir = (Near - At).GetSafeNormal2D();
	AActor* A = People->Spawn(R.CrewFace[k], At, Dir.Rotation().Yaw - 90.f);
	if (!A) { R.CrewNextT = RealT + 5.0; if (RealT - R.CrewSince > 120.0) GiveUp(TEXT("their body could not be made")); else ADP_WARN(TEXT("PaxFlow: flight crew of %s - %s's body could not be made"), *R.Label, *R.CrewFace[k]); return; }
	A->SetActorLocation(At);
	if (R.bCrewSec) ADP_WARN(TEXT("PaxFlow: flight crew of %s - %s not through the crew section (its route failed for them, see StaffPeople above): appears at gate %d as before"), *R.Label, *R.CrewFace[k], R.Gate);
	CrewBody(Ri, k, A, false);
	R.CrewNextT = RealT + 2.5;
	ADP_LOG(TEXT("PaxFlow: flight crew of %s: %s (%s) appears unseen %.0f m from gate %d's jetway door (%d of %d)"), *R.Label, PaxCrewT::RoleWord(k == 0 ? 1 : k == 1 ? 2 : 3), *R.CrewFace[k],
		FVector::Dist2D(At, Near) / 100.f, R.Gate, R.CrewMade, R.CrewWant);
}

void APaxFlow::CrewBody(int32 Ri, int32 k, AActor* A, bool bWalked)
{
	FRun& R = Runs[Ri];
	AADPPeople* People = AADPPeople::Get(GetWorld());
	const int32 i = NewPx(); FPx& P = Pax[i];
	P.Run = Ri; P.Crew = k == 0 ? 1 : k == 1 ? 2 : 3; P.CrewK = k;
	P.Id = k == 0 ? FString::Printf(TEXT("%s-CPT"), *R.Label) : k == 1 ? FString::Printf(TEXT("%s-FO"), *R.Label) : FString::Printf(TEXT("%s-CC%d"), *R.Label, k - 1);
	P.Name = R.CrewFace[k]; P.A = A;
	if (AADPPeople::FWho* Wh = People ? People->Find(A) : nullptr) { P.Body = Wh->Body; P.bFemale = Wh->bFemale; }
	UPaxAnimInstance::Install(P.Body.Get());
	TArray<USkeletalMeshComponent*> Sk; A->GetComponents<USkeletalMeshComponent>(Sk);
	for (USkeletalMeshComponent* S : Sk) { S->bEnableUpdateRateOptimizations = true; S->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered; }
	PaxNav::NoNav(A);
	P.Holder = NewObject<USceneComponent>(this); P.Holder->RegisterComponent(); Holders.Add(P.Holder);
	P.Pace = 132.f; P.Jit = FVector2D::ZeroVector; P.Order = Frame; P.BoardAt = Clock(R);
	P.St = EPx::Call; P.Do = EDo::None; P.Stage = FString::Printf(TEXT("flight crew (%s) - to the jetway door before the passengers"), PaxCrewT::RoleWord(P.Crew));
	++R.CrewMade; R.CrewDone |= uint16(1 << k); R.CrewSecIn &= uint16(~(1 << k));
	if (!bWalked) return;
	// (C4c: out of the F2 staff lobby onto the walk - on foot to a place beside their gate's jetway door, waiting there for the aircraft)
	P.BoardAt = 1.0e12;
	const int32 Gi = GateRoom(R.Gate);
	if (R.bOff || R.bGone || R.CrewWant == 0) { ADP_LOG(TEXT("PaxFlow: %s (%s) - %s %s: straight back through the crew section"), *P.Id, PaxCrewT::RoleWord(P.Crew), *R.Label, R.CrewWant == 0 ? TEXT("has no jetway (no walk to a remote stand yet)") : TEXT("is off")); CrewOffDuty(i); return; }
	if (!Gates.IsValidIndex(Gi)) { P.St = EPx::Wait; P.Stage = TEXT("flight crew - no gate room, waiting at the staff lobby"); ADP_WARN(TEXT("PaxFlow: %s - gate %d has no room in the plan: %s waits at the F2 staff lobby door"), *R.Label, R.Gate, *P.Id); return; }
	const FGate& G = Gates[Gi];
	const float Fy = G.bF2 ? F2Y : 0.f;
	FWp W; W.P = PW(G.Jw.X + (k - 2) * 0.9f, Fy, G.Jw.Y - 3.f - (k % 2) * 0.8f);   // (side by side a step off the door, not in the passengers' line)
	P.Way.Reset(); P.Wi = 0; P.Way.Add(W); P.PauseT = 0.f;   // (bNav false: Follow makes it a walking-map path)
	P.St = EPx::Walk; P.Do = EDo::CrewToGate;
	P.Stage = FString::Printf(TEXT("flight crew (%s) - from the crew section to gate %d"), PaxCrewT::RoleWord(P.Crew), R.Gate);
	ADP_LOG(TEXT("PaxFlow: %s (%s, %s) out of the F2 staff lobby onto the walk - to gate %d, %.0f m; %.0f min before departure"), *P.Id, PaxCrewT::RoleWord(P.Crew), *P.Name, R.Gate,
		FVector::Dist2D(A->GetActorLocation(), W.P) / 100.f, (R.DepT - Clock(R)) / 60.0);
}

void APaxFlow::CrewSection(int32 Ri)
{
	FRun& R = Runs[Ri];
	if (R.bArr) return;
	const double Now = Clock(R);
	UStaffPeople* Sp = UStaffPeople::Get(GetWorld());
	DutyRoster();
	// (C4d: the duty day this flight belongs to - its crew are the day's, in the morning from the staff entrance, later from the lounge)
	FADPCrewDuty* D = DutyForDep(R);
	if (D && !R.bCrewSecTried && D->LegState.IsValidIndex(R.DutyLeg) && D->LegState[R.DutyLeg] != 0)
	{ ADP_WARN(TEXT("PaxFlow: %s - leg %d of duty day %s is no longer theirs: a crew of its own"), *R.Label, R.DutyLeg + 1, *D->Id); R.DutyId.Reset(); R.DutyLeg = -1; D = nullptr; }
	const uint16 Rest = (D && R.DutyLeg > 0 && Sp) ? Sp->FlightResting(D->Id + TEXT("/")) : 0;
	// 1) in at the staff entrance: about 100 min before departure (reporting ~90 min, through the badge gate, locker, briefing),
	//    at once when the flight comes later; never when some of them were made at the gate already
	//    (a later flight of a duty day: from the crew lounge once the whole crew rests there, at the latest 45 min before)
	if (!R.bCrewSecTried)
	{
		if (D && R.DutyLeg > 0)
		{
			const uint16 Full = uint16((1 << FMath::Clamp(D->Faces.Num(), 0, 15)) - 1);
			if (!Rest && (R.bOff || R.bGone || D->Where != TEXT("back")))
			{
				if (!R.bOff && !R.bGone && Now < R.DepT - 45.0 * 60.0) return;   // (their aircraft not back yet - still time)
				D->LegState[R.DutyLeg] = 3;
				ADP_WARN(TEXT("PaxFlow: %s - duty day %s's crew %s (%s): a standby crew from the staff entrance instead"), *R.Label, *D->Id, R.bOff || R.bGone ? TEXT("not needed, the flight is off") : TEXT("are not back from their last flight in time"), *D->Where);
				R.DutyId.Reset(); R.DutyLeg = -1; D = nullptr;
			}
			else if (Rest != Full && !R.bOff && !R.bGone && Now < R.DepT - 45.0 * 60.0) return;   // (the rest of them still on their way to the lounge)
		}
		if (!D || R.DutyLeg <= 0) { if (R.bOff || R.bGone || (!R.bCalled && Now < R.DepT - 100.0 * 60.0)) return; }
		else if (!R.bOff && !R.bGone && !R.bCalled && Now < R.DepT - 75.0 * 60.0) return;
		R.bCrewSecTried = true;
		if (R.CrewWant < 0) CrewStart(Ri);
		if (D && (R.bOff || R.bGone)) D->LegState[R.DutyLeg] = 3;
		if (D && R.DutyLeg > 0 && R.CrewWant == 0) { D->LegState[R.DutyLeg] = 3; ADP_WARN(TEXT("PaxFlow: %s - flight %d of duty day %s has no jetway: its crew are not walked to a remote stand yet - they come out of the lounge and go on with the day or home"), *R.Label, R.DutyLeg + 1, *D->Id); }
		if (R.CrewWant <= 0 && !Rest)
		{
			if (D && R.CrewWant == 0) { D->LegState[R.DutyLeg] = 1; D->Leg = R.DutyLeg; D->Where = TEXT("away"); ADP_WARN(TEXT("PaxFlow: %s - duty day %s's first flight has no jetway: its crew are not walked to a remote stand yet, they fly it unseen (back with %s)"), *R.Label, *D->Id, *R.Reg); }
			return;
		}
		if (R.CrewMade > 0) { ADP_LOG(TEXT("PaxFlow: flight crew of %s - %d already made at gate %d: the rest the same way"), *R.Label, R.CrewMade, R.Gate); return; }
		if (!Sp || !Sp->FlightRoute()) { ADP_WARN(TEXT("PaxFlow: flight crew of %s - %s: they appear at gate %d as before"), *R.Label, !Sp ? TEXT("no StaffPeople") : TEXT("the plan has no crew section (entrance, apron door or changing rooms)"), R.Gate); return; }
		AADPPeople* People = AADPPeople::Get(GetWorld());
		if (!People) { ADP_WARN(TEXT("PaxFlow: flight crew of %s - no people system: they appear at gate %d as before"), *R.Label, R.Gate); return; }
		const int32 Want = FMath::Max(R.CrewWant, D ? D->Faces.Num() : 0);
		if (D && D->Faces.Num() != R.CrewWant) ADP_WARN(TEXT("PaxFlow: %s - duty day %s has %d crew, the flight wants %d (another aircraft type?): the gate makes up the difference"), *R.Label, *D->Id, D->Faces.Num(), R.CrewWant);
		R.CrewFace.Reset(); R.CrewFem = 0; TArray<FSoftObjectPath> Load;
		for (int32 k = 0; k < Want && k < 16; ++k)
		{
			FString F; bool bF = false;
			if (D && D->Faces.IsValidIndex(k)) { F = D->Faces[k]; bF = (D->FemBits & (1 << k)) != 0; }
			else for (int32 t = 0; t < 10; ++t) { F = People->PickRole(k < 2 ? TEXT("pilot") : TEXT("cabin"), &bF); if (!R.CrewFace.Contains(F)) break; }
			if (F.IsEmpty()) { ADP_WARN(TEXT("PaxFlow: flight crew of %s - no %s in the people roster: no crew section walk"), *R.Label, k < 2 ? TEXT("pilot") : TEXT("cabin crew")); R.CrewFace.Reset(); return; }
			R.CrewFace.Add(F); if (bF) R.CrewFem |= uint16(1 << k); Load.Append(ADPLayers::Paths(F));
		}
		if (Load.Num()) R.CrewLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(Load);   // (the gate fallback's bodies ready too)
		if (D && R.DutyLeg > 0)
		{
			// (from the crew lounge: those resting there walk; anyone missing appears at the gate as before)
			R.CrewSecIn = uint16(Rest & ((1 << FMath::Min(R.CrewFace.Num(), 16)) - 1));
			for (int32 k = 0; k < R.CrewFace.Num(); ++k)
				if (!(R.CrewSecIn & (1 << k))) ADP_WARN(TEXT("PaxFlow: %s - %s of duty day %s is not in the crew lounge: appears at gate %d"), *R.Label, *R.CrewFace[k], *D->Id, R.Gate);
			ADP_LOG(TEXT("PaxFlow: %s is flight %d of %d of duty day %s - %d of its crew wait in the crew lounge, %.0f min before departure"), *R.Label, R.DutyLeg + 1, D->Legs.Num(), *D->Id, FMath::CountBits(R.CrewSecIn), (R.DepT - Now) / 60.0);
		}
		else
		{
			for (int32 k = 0; k < R.CrewFace.Num(); ++k)
			{
				FString* Lk = (D && D->Lockers.IsValidIndex(k)) ? &D->Lockers[k] : nullptr;
				if (Sp->FlightIn(CrewKey(R, k < 2 ? 0 : 1), R.CrewFace[k], k == 0 ? TEXT("captain") : k == 1 ? TEXT("fo") : TEXT("fa"), (R.CrewFem & (1 << k)) != 0, k, Lk)) R.CrewSecIn |= uint16(1 << k);
				else ADP_WARN(TEXT("PaxFlow: flight crew of %s - %s (%s) not let into the crew section (reason above): appears at gate %d"), *R.Label, *R.CrewFace[k], k < 2 ? TEXT("pilot") : TEXT("cabin crew"), R.Gate);
			}
			if (D) { D->Where = TEXT("in"); D->Leg = 0; }
			ADP_LOG(TEXT("PaxFlow: flight crew of %s (%d) report at the staff entrance %.0f min before departure - %d through the crew section%s"), *R.Label, R.CrewWant, (R.DepT - Now) / 60.0, FMath::CountBits(R.CrewSecIn),
				D ? *FString::Printf(TEXT(" - the start of duty day %s (%d flights)"), *D->Id, D->Legs.Num()) : TEXT(" (a crew for this flight only)"));
		}
		R.bCrewSec = R.CrewSecIn != 0; R.CrewSecT = RealT;
	}
	if (D && R.bGone && D->Where == TEXT("gate") && D->Leg == R.DutyLeg) { D->Where = TEXT("away"); ADP_LOG(TEXT("PaxFlow: %s has left - duty day %s's crew are away on flight %d of %d"), *R.Label, *D->Id, R.DutyLeg + 1, D->Legs.Num()); }
	if (!R.bCrewSec || !R.CrewSecIn || !Sp) return;
	// 2) out of the F2 staff lobby in good time: the pilots 75 min before (at the aircraft ~70), the cabin crew 65 (~60);
	//    at once when the boarding is called earlier (the flight's own timing) or the flight is off (then straight home);
	//    from the crew lounge (a further walk) the pilots 70 min before, the cabin crew 60
	const bool bNow = R.bCalled || R.bOff || R.bGone || R.CrewWant == 0;
	const double GoP = R.DutyLeg > 0 ? 70.0 : 75.0, GoC = R.DutyLeg > 0 ? 60.0 : 65.0;
	if (!R.bCrewGoP && (bNow || Now >= R.DepT - GoP * 60.0)) { R.bCrewGoP = true; Sp->FlightGo(CrewKey(R, 0)); ADP_LOG(TEXT("PaxFlow: %s - the pilots leave the crew section for gate %d, %.0f min before departure"), *R.Label, R.Gate, (R.DepT - Now) / 60.0);
		if (D && D->LegState.IsValidIndex(R.DutyLeg) && D->LegState[R.DutyLeg] == 0) { D->LegState[R.DutyLeg] = 1; D->Leg = R.DutyLeg; D->Where = TEXT("gate"); } }
	if (!R.bCrewGoC && (bNow || Now >= R.DepT - GoC * 60.0)) { R.bCrewGoC = true; Sp->FlightGo(CrewKey(R, 1)); ADP_LOG(TEXT("PaxFlow: %s - the cabin crew leave the crew section for gate %d, %.0f min before departure"), *R.Label, R.Gate, (R.DepT - Now) / 60.0); }
	// 3) their bodies at the lobby door on the walk: handed over (the same body walks on - nobody appears or vanishes)
	for (int32 g = 0; g < 2; ++g)
	{
		if (!(g == 0 ? R.bCrewGoP : R.bCrewGoC)) continue;
		const FString Key = CrewKey(R, g);
		bool bGone = false; int32 K = INDEX_NONE;
		for (int32 n = 0; n < 8; ++n)
		{
			AActor* A = Sp->FlightTake(Key, bGone, &K);
			if (!A) break;
			if (K < 0 || K >= R.CrewFace.Num() || !(R.CrewSecIn & (1 << K))) { ADP_WARN(TEXT("PaxFlow: %s - crew section handed over member %d, not one walking in: sent home"), *R.Label, K); Sp->FlightHome(A, Key + TEXT("/home"), FString(), TEXT("fa"), false); continue; }
			CrewBody(Ri, K, A, true);
		}
		if (bGone)   // (the crew section dropped them - their body could not be made or was lost: the gate the old way)
			for (int32 k = 0; k < R.CrewFace.Num(); ++k)
				if ((R.CrewSecIn & (1 << k)) && (k < 2) == (g == 0)) { R.CrewSecIn &= uint16(~(1 << k)); ADP_WARN(TEXT("PaxFlow: flight crew of %s - %s dropped out of the crew section: appears at gate %d instead"), *R.Label, *R.CrewFace[k], R.Gate); }
	}
	if (R.CrewSecIn && R.bCalled && !R.bCrewSecLate && RealT - R.CrewSecT > 900.0)
	{
		R.bCrewSecLate = true;
		ADP_WARN(TEXT("PaxFlow: flight crew of %s - boarding called, %d still in the crew section after %.0f s (the passengers wait for them)"), *R.Label, FMath::CountBits(R.CrewSecIn), RealT - R.CrewSecT);
	}
}
#pragma endregion

#pragma region Duty
namespace PaxDutyT
{
	// EASA ORO.FTL.205 (acclimatised, best start of the day): 13 h for up to 2 sectors, 30 min less for each further one, never under 9 h
	double DtyMaxFdpH(int32 Sectors) { return FMath::Max(9.0, 13.0 - 0.5 * FMath::Max(0, Sectors - 2)); }
	int32 DtyCabinOf(const FADPWorld& W, const FString& Reg)
	{
		const FADPAircraft* Ac = W.Aircraft.FindByPredicate([&](const FADPAircraft& X) { return X.Reg == Reg; });
		return Ac && Ac->TypeId.Contains(TEXT("319")) ? 3 : 4;
	}
	const FADPPlanned* DtyBackOf(const FADPWorld& W, const FADPPlanned& P, const FString& Here)
	{
		const FADPPlanned* B = nullptr;
		for (const FADPPlanned& X : W.Planned)
			if (X.Reg == P.Reg && X.From == P.To && X.To == Here && X.Est > P.Est && X.State == TEXT("planned") && (!B || X.Est < B->Est)) B = &X;
		return B;
	}
}

FString APaxFlow::CrewKey(const FRun& R, int32 g) { return (R.DutyId.IsEmpty() ? R.Key : R.DutyId) + (g == 0 ? TEXT("/crew-pilots") : TEXT("/crew-cabin")); }

FADPCrewDuty* APaxFlow::DutyFind(const FString& Id)
{
	UADPSim* Sim = Id.IsEmpty() ? nullptr : UADPSim::Get(this);
	return Sim ? Sim->World.CrewDuties.FindByPredicate([&](const FADPCrewDuty& D) { return D.Id == Id; }) : nullptr;
}

FADPCrewDuty* APaxFlow::DutyForDep(FRun& R)
{
	if (!R.DutyId.IsEmpty()) return DutyFind(R.DutyId);
	UADPSim* Sim = R.PlanId.IsEmpty() ? nullptr : UADPSim::Get(this);
	if (!Sim) return nullptr;
	for (FADPCrewDuty& D : Sim->World.CrewDuties)
	{
		const int32 n = D.Legs.IndexOfByKey(R.PlanId);
		if (n == INDEX_NONE || !D.LegState.IsValidIndex(n) || D.LegState[n] != 0) continue;
		R.DutyId = D.Id; R.DutyLeg = n;
		ADP_LOG(TEXT("PaxFlow: %s is flight %d of %d of duty day %s"), *R.Label, n + 1, D.Legs.Num(), *D.Id);
		return &D;
	}
	return nullptr;
}

FADPCrewDuty* APaxFlow::DutyForArr(const FRun& R)
{
	UADPSim* Sim = UADPSim::Get(this);
	if (!Sim || R.Reg.IsEmpty()) return nullptr;
	const FDateTime Now = Sim->Now();
	FADPCrewDuty* Best = nullptr;
	for (FADPCrewDuty& D : Sim->World.CrewDuties)
		if ((D.Where == TEXT("gate") || D.Where == TEXT("away")) && D.LegRegs.IsValidIndex(D.Leg) && D.LegDep.IsValidIndex(D.Leg) && D.LegRegs[D.Leg] == R.Reg
			&& Now > D.LegDep[D.Leg] + FTimespan::FromMinutes(20.0) && (!Best || D.LegDep[D.Leg] > Best->LegDep[Best->Leg])) Best = &D;
	return Best;
}

int32 APaxFlow::DutyNext(FADPCrewDuty& D, int32 From)
{
	UADPSim* Sim = UADPSim::Get(this);
	if (!Sim) return INDEX_NONE;
	const FDateTime Now = Sim->Now();
	for (int32 n = FMath::Max(0, From + 1); n < D.Legs.Num() && n < D.LegState.Num(); ++n)
	{
		if (D.LegState[n] != 0) continue;
		const FADPPlanned* P = Sim->World.Planned.FindByPredicate([&](const FADPPlanned& X) { return X.Id == D.Legs[n]; });
		const double Fdp = P ? (D.LegBack[n] + (P->Est - D.LegDep[n]) - D.ReportAt).GetTotalHours() : 0.0, Max = PaxDutyT::DtyMaxFdpH(2 * (n + 1));
		const TCHAR* Why = !P || P->State != TEXT("planned") ? TEXT("is no longer planned") : P->Est < Now + FTimespan::FromMinutes(30.0) ? TEXT("leaves too soon to reach it")
			: Fdp > Max + 0.5 ? TEXT("would take the duty over its limit") : nullptr;
		if (!Why) { ADP_LOG(TEXT("PaxFlow: duty day %s - next is flight %d of %d (%s, off-blocks %s): the crew wait in the crew lounge"), *D.Id, n + 1, D.Legs.Num(), *D.LegNo[n], *P->Est.ToString(TEXT("%H:%M"))); return n; }
		D.LegState[n] = 3;
		ADP_WARN(TEXT("PaxFlow: duty day %s - flight %d (%s) %s (%.1f h of %.1f h): not theirs any more"), *D.Id, n + 1, D.LegNo.IsValidIndex(n) ? *D.LegNo[n] : TEXT("?"), Why, Fdp, Max);
	}
	return INDEX_NONE;
}

void APaxFlow::DutyRoster()
{
	// (owner 12-05: a crew fly a day of 2-4 of the flights the schedule plans anyway, out and back with the same aircraft or the
	//  next one of their airline at least an hour after they are back, within the duty limit; no second scheduler)
	if (RealT - DutyRosterT < 30.0) return;
	DutyRosterT = RealT;
	UADPSim* Sim = UADPSim::Get(this); AADPPeople* People = AADPPeople::Get(GetWorld());
	if (!Sim || !People) return;
	FADPWorld& W = Sim->World;
	const FDateTime Now = Sim->Now(); const FString Here = ADPBoards::HereIcao();
	const int32 Was = W.CrewDuties.Num();
	W.CrewDuties.RemoveAll([&](const FADPCrewDuty& D) { return D.LegDep.Num() == 0 || (Now - D.LegDep.Last()).GetTotalHours() > 48.0; });
	TSet<FString> DyTaken; for (const FADPCrewDuty& D : W.CrewDuties) for (const FString& L : D.Legs) DyTaken.Add(L);
	TArray<const FADPPlanned*> DyFree;   // (only those whose crew have not set off yet: the first one at least 105 min ahead)
	for (const FADPPlanned& P : W.Planned)
		if (P.From == Here && P.State == TEXT("planned") && !DyTaken.Contains(P.Id) && P.Est >= Now + FTimespan::FromMinutes(105.0) && P.Est <= Now + FTimespan::FromHours(16.0)) DyFree.Add(&P);
	DyFree.Sort([](const FADPPlanned& A, const FADPPlanned& B) { return A.Est < B.Est; });
	TSet<const FADPPlanned*> DyUsed; int32 DyMade = 0;
	for (const FADPPlanned* First : DyFree)
	{
		if (DyUsed.Contains(First)) continue;
		FADPCrewDuty D; D.AirlineId = First->AirlineId; D.ReportAt = First->Est - FTimespan::FromMinutes(60.0);
		const int32 Cab = PaxDutyT::DtyCabinOf(W, First->Reg);
		for (const FADPPlanned* P = First; P && D.Legs.Num() < 4; )
		{
			const FADPPlanned* B = PaxDutyT::DtyBackOf(W, *P, Here);
			const FDateTime Back = B ? B->Est + FTimespan::FromMinutes(B->BlockMin) : P->Est + FTimespan::FromMinutes(P->BlockMin);
			if (D.Legs.Num() > 0 && (!B || (Back - D.ReportAt).GetTotalHours() > PaxDutyT::DtyMaxFdpH(2 * (D.Legs.Num() + 1)))) break;
			D.Legs.Add(P->Id); D.LegNo.Add(P->FlightNo); D.LegRegs.Add(P->Reg); D.LegDep.Add(P->Est); D.LegBack.Add(Back); D.LegState.Add(0); DyUsed.Add(P);
			if (!B) break;   // (no way back planned: their day ends away)
			const FDateTime Ready = Back + FTimespan::FromMinutes(60.0);
			const FADPPlanned* Nx = nullptr;
			for (const FADPPlanned* X : DyFree) if (!DyUsed.Contains(X) && X->AirlineId == D.AirlineId && X->Est >= Ready && PaxDutyT::DtyCabinOf(W, X->Reg) == Cab) { Nx = X; break; }
			P = Nx;
		}
		const int32 Want = 2 + Cab;
		TSet<FString> DyBusy;   // (faces on a duty day at the same time - the same person never flies two at once)
		for (const FADPCrewDuty& O : W.CrewDuties)
			if (O.Where != TEXT("done") && O.LegBack.Num() && O.LegBack.Last() + FTimespan::FromHours(1.0) > D.ReportAt && O.ReportAt < D.LegBack.Last()) DyBusy.Append(O.Faces);
		bool bClash = false;
		for (int32 k = 0; k < Want; ++k)
		{
			FString F; bool bF = false;
			for (int32 t = 0; t < 12; ++t) { bF = false; F = People->PickRole(k < 2 ? TEXT("pilot") : TEXT("cabin"), &bF); if (!F.IsEmpty() && !DyBusy.Contains(F) && !D.Faces.Contains(F)) break; }
			if (F.IsEmpty()) break;
			bClash |= DyBusy.Contains(F) || D.Faces.Contains(F);
			D.Faces.Add(F); if (bF) D.FemBits |= 1 << k; D.Lockers.Add(FString());
		}
		if (D.Faces.Num() < Want) { ADP_WARN(TEXT("PaxFlow: no pilot or cabin crew in the people roster - no duty days; every flight gets a crew of its own")); return; }
		D.Id = FString::Printf(TEXT("DUTY-%s-%s"), *D.ReportAt.ToString(TEXT("%Y%m%d%H%M")), *First->Reg);
		FString List; for (int32 n = 0; n < D.Legs.Num(); ++n) List += FString::Printf(TEXT("%s%s %s-%s"), n ? TEXT(", ") : TEXT(""), *D.LegNo[n], *D.LegDep[n].ToString(TEXT("%H:%M")), *D.LegBack[n].ToString(TEXT("%H:%M")));
		ADP_LOG(TEXT("PaxFlow: duty day %s (%s) - report %s, %d flight(s): %s; flight duty %.1f h of %.1f h allowed; crew %s"), *D.Id, *D.AirlineId, *D.ReportAt.ToString(TEXT("%H:%M")), D.Legs.Num(), *List,
			(D.LegBack.Last() - D.ReportAt).GetTotalHours(), PaxDutyT::DtyMaxFdpH(2 * D.Legs.Num()), *FString::Join(D.Faces, TEXT(" ")));
		if (bClash) ADP_WARN(TEXT("PaxFlow: duty day %s - too few pilots or cabin crew in the roster: someone also has another duty that day"), *D.Id);
		W.CrewDuties.Add(MoveTemp(D)); ++DyMade;
	}
	if (DyMade || W.CrewDuties.Num() != Was + DyMade) ADP_LOG(TEXT("PaxFlow: crew duty days - %d new, %d in the career"), DyMade, W.CrewDuties.Num());
}

#pragma endregion

#pragma region Cabin
bool APaxFlow::CrewCabin(int32 i)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	ABabylonModel* Pl = CabinPlane(R);
	FVector A1, A29, A1R;
	if (!A || !Pl || !Pl->GetModelRoot() || !ADPA320Cabin::SeatPoint(TEXT("1C"), TEXT("AisleStand"), A1) || !ADPA320Cabin::SeatPoint(TEXT("1D"), TEXT("AisleStand"), A1R)
		|| !ADPA320Cabin::SeatPoint(TEXT("29C"), TEXT("AisleStand"), A29)) return false;
	const int32 Pi = FMath::Clamp(P.CrewK, 0, int32(UE_ARRAY_COUNT(PaxCrewT::Places)) - 1);
	const PaxCrewT::FPlace& Pc = PaxCrewT::Places[Pi];
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	const FVector Here = Rt.InverseTransformPosition(A->GetActorLocation());
	// (the aisle's middle and its floor, from the seats' own aisle points: the floor rises 0.24 deg aft)
	const float Ax = (A1.X + A1R.X) * 0.5f;
	auto FloorZ = [&](float Y) { return FMath::Lerp(A1.Z, A29.Z, (Y - A1.Y) / FMath::Max(1.f, A29.Y - A1.Y)); };
	auto Pt = [&](float X, float Y) { return FVector(X, Y, FloorZ(Y)); };
	const float Py = (Pc.S - PaxCrewT::S0) * 100.f, Px = Pc.X * 100.f;
	P.CabWay.Reset(); P.CabSeat.Reset();
	P.CabWay.Add(Pt(Ax, Here.Y));
	// (the pilots: their own seat in the cockpit when its IK points exist - through the cockpit door, a step in front of it)
	FVector Hp, Sp;
	const TCHAR* Seat = P.Crew == 1 ? TEXT("CPT") : P.Crew == 2 ? TEXT("FO") : nullptr;
	if (Seat && ADPA320Cabin::SeatPoint(Seat, TEXT("Hips"), Hp) && ADPA320Cabin::SeatPoint(Seat, TEXT("Step"), Sp))
	{
		P.CabSeat = Seat;
		P.CabWay.Add(Pt(Ax, (3.30f - PaxCrewT::S0) * 100.f));   // (just inside the cockpit door)
		P.CabWay.Add(Sp);
		ADP_LOG(TEXT("PaxFlow: %s (%s) to the cockpit seat %s, its IK points from Data/a320-cabin-ik.json"), *P.Id, PaxCrewT::RoleWord(P.Crew), Seat);
	}
	else
	{
		P.CabWay.Add(Pt(Ax, Py));
		if (FMath::Abs(Px - Ax) > 5.f) P.CabWay.Add(Pt(Px, Py));
		static bool bSaidNoCockpit = false;
		if (Seat && !bSaidNoCockpit) { bSaidNoCockpit = true; ADP_WARN(TEXT("PaxFlow: the A320 has no cockpit seat points (no \"CPT\" / \"FO\" in Data/a320-cabin-ik.json; no cockpit seat part in the model) - the pilots stand just aft of the cockpit door")); }
	}
	P.CabWi = 0; P.CabPh = 0; P.CabT = 0.f; P.CabHold = 0.f; P.CabSaid = 30.f; P.CabOrd = ++CabOrdN; P.CabPlane = Pl; P.CabS = Here.Y;
	P.Stage = FString::Printf(TEXT("flight crew (%s) - in the aircraft, to their place"), PaxCrewT::RoleWord(P.Crew));
	return true;
}

void APaxFlow::StepCrewCabin(int32 i, float Dt)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	if (!A) return;
	ABabylonModel* Pl = P.CabPlane.Get();
	auto Fade = [&](const TCHAR* Why)
	{
		ADP_WARN(TEXT("PaxFlow: %s (%s) STUCK in the cabin of %s (%s) - faded and counted aboard"), *P.Id, PaxCrewT::RoleWord(P.Crew), *R.Reg, Why);
		P.CabPh = 3; StartFade(P, A);   // (the Jetway step runs the fade to Arrive -> CrewArrived)
	};
	if (!Pl || !Pl->GetModelRoot() || !P.CabWay.Num()) { Fade(TEXT("the aircraft is gone")); return; }
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	const FVector L = A->GetActorLocation(), Lr = Rt.InverseTransformPosition(L);
	P.CabS = Lr.Y; P.CabT += Dt;
	auto Turn = [&](const FVector& Dir, float Rate) { if (!Dir.IsNearlyZero()) A->SetActorRotation(FMath::RInterpTo(A->GetActorRotation(), FRotator(0.f, Dir.Rotation().Yaw - 90.f, 0.f), Dt, Rate)); };
	const int32 Pi = FMath::Clamp(P.CrewK, 0, int32(UE_ARRAY_COUNT(PaxCrewT::Places)) - 1);
	// the aisle: never into another of the crew still walking ahead of them, in the way they go (forward or aft)
	const float Sgn = P.CabWay.Last().Y < Lr.Y ? -1.f : 1.f;
	float Want = 95.f; const FPx* By = nullptr;
	for (const FPx& O : Pax)
		if (&O != &P && O.Crew && O.St == EPx::Jetway && O.CabPh == 0 && O.FadeT < 0.f && O.CabPlane == P.CabPlane && O.CabOrd < P.CabOrd)
			if (const AActor* Oa = O.A.Get())
			{
				const FVector Or = Rt.InverseTransformPosition(Oa->GetActorLocation());
				const float Gap = (Or.Y - Lr.Y) * Sgn;
				if (Gap < -40.f || FMath::Abs(Or.X - Lr.X) > 70.f) continue;
				if (Gap < 80.f) { By = &O; break; }
				Want = FMath::Min(Want, FMath::Max(0.f, O.Speed + (Gap - 100.f) * 1.2f));
			}
	if (By)
	{
		P.Speed = FMath::FInterpTo(P.Speed, 0.f, Dt, 6.f); Anim(P);
		P.CabHold += Dt;
		if (P.CabHold >= P.CabSaid) { P.CabSaid += 30.f; ADP_LOG(TEXT("PaxFlow: %s waits %.0f s in the aisle of %s behind %s"), *P.Id, P.CabHold, *R.Reg, *By->Id); }
		if (P.CabHold > 120.f) Fade(*FString::Printf(TEXT("held 120 s behind %s"), *By->Id));
		return;
	}
	P.CabHold = 0.f; P.CabSaid = 30.f;
	const FVector To = Rt.TransformPosition(P.CabWay[P.CabWi]);
	const FVector D = To - L; const float Dist = D.Size();
	P.Speed = FMath::Min(FMath::FInterpTo(P.Speed, Want, Dt, 4.f), Want);
	const float Stride = FMath::Min(FMath::Max(P.Speed, 20.f), Want) * Dt;
	if (Dist > 0.5f) { A->SetActorLocation(Dist > Stride ? L + D / Dist * Stride : To); Turn(D.GetSafeNormal2D(), 3.f); }
	Anim(P);
	if (P.CabT > 120.f) { Fade(TEXT("could not reach their place in 120 s")); return; }
	if (Dist > Stride + 0.5f) return;
	if (P.CabWi < P.CabWay.Num() - 1) { ++P.CabWi; return; }
	// there: the pilots into their seat (sitting IK on its own points), the others turned to their side and standing
	if (!P.CabSeat.IsEmpty())
	{
		FVector Hp, Bk, Hd, Fl, Fr;
		ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("Hips"), Hp); ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("Back"), Bk);
		const FVector Sf = FVector(Hp - Bk).GetSafeNormal2D();
		if (FMath::Abs(FRotator::NormalizeAxis(A->GetActorRotation().Yaw - (Sf.Rotation().Yaw - 90.f))) > 8.f) { Turn(Sf, 5.f); return; }
		AADPPeople* Pe = AADPPeople::Get(GetWorld());
		if (!Pe || !ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("Head"), Hd) || !ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("FootL"), Fl)
			|| !ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("FootR"), Fr) || !Pe->SitInCabin(A, Hp, Bk, Hd, Fl, Fr, To.Z)) { Fade(TEXT("the sitting step would not take them")); return; }
		P.Speed = 0.f; Anim(P);
		CrewArrived(i, *FString::Printf(TEXT("in the cockpit seat %s"), *P.CabSeat), true);
		return;
	}
	const FVector Face = Rt.TransformVector(PaxCrewT::Places[Pi].Face == 1 ? FVector(-1.f, 0.f, 0.f) : FVector(0.f, -1.f, 0.f)).GetSafeNormal2D();
	if (FMath::Abs(FRotator::NormalizeAxis(A->GetActorRotation().Yaw - (Face.Rotation().Yaw - 90.f))) > 8.f) { P.Speed = 0.f; Anim(P); Turn(Face, 4.f); return; }
	P.Speed = 0.f; Anim(P);
	CrewArrived(i, *FString::Printf(TEXT("standing %s%s"), PaxCrewT::Places[Pi].What, P.Crew <= 2 ? TEXT(" - no cockpit seat points") : TEXT("")), true);
}

bool APaxFlow::CrewPlaceRoot(int32 K, FVector& At, FVector& Face) const
{
	// (deboarding, PaxDeboard.cpp: the place the crew member K (0 captain, 1 first officer, 2.. cabin crew) stands at in the
	//  cabin, on the aisle's floor, in aircraft root space; Face the way they look there)
	FVector A1, A29, A1R;
	if (!ADPA320Cabin::SeatPoint(TEXT("1C"), TEXT("AisleStand"), A1) || !ADPA320Cabin::SeatPoint(TEXT("1D"), TEXT("AisleStand"), A1R) || !ADPA320Cabin::SeatPoint(TEXT("29C"), TEXT("AisleStand"), A29)) return false;
	const PaxCrewT::FPlace& Pc = PaxCrewT::Places[FMath::Clamp(K, 0, int32(UE_ARRAY_COUNT(PaxCrewT::Places)) - 1)];
	const float Py = (Pc.S - PaxCrewT::S0) * 100.f;
	At = FVector(Pc.X * 100.f, Py, FMath::Lerp(A1.Z, A29.Z, (Py - A1.Y) / FMath::Max(1.f, A29.Y - A1.Y)));
	if (FMath::Abs(Pc.X) < 0.05f) At.X = (A1.X + A1R.X) * 0.5f;
	Face = Pc.Face == 1 ? FVector(-1.f, 0.f, 0.f) : FVector(0.f, -1.f, 0.f);
	return true;
}

void APaxFlow::CrewArrived(int32 i, const TCHAR* How, bool bKeepBody)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	ABabylonModel* Pl = P.CabPlane.Get();
	if (bKeepBody && A && Pl && Pl->GetModelRoot())
	{
		// (aboard: with the aircraft at the gate and onto the moving one at pushback, as the seated passengers - CabinKeep)
		A->AttachToComponent(Pl->GetModelRoot(), FAttachmentTransformRules::KeepWorldTransform);
		FCabSat& C = CabSat.AddDefaulted_GetRef(); C.A = A; C.Plane = Pl; C.Reg = R.Reg; C.Seat = TEXT("crew-") + P.Id; C.At = Pl->GetActorLocation();
		C.Rel = A->GetActorTransform().GetRelativeTransform(Pl->GetModelRoot()->GetComponentTransform());
	}
	else bKeepBody = false;
	++R.CrewAboard;
	ADP_LOG(TEXT("PaxFlow: flight crew of %s: %s aboard %s (%s; %d of %d)"), *R.Label, PaxCrewT::RoleWord(P.Crew), *R.Reg, How, R.CrewAboard, FMath::Max(R.CrewWant, R.CrewAboard));
	if (CrewBoarded(R)) ADP_LOG(TEXT("PaxFlow: flight crew of %s all aboard - the passengers may come to the jetway door"), *R.Label);
	P.CabPh = -1;
	Finish(i, TEXT("(flight crew) is aboard"), bKeepBody);
}
#pragma endregion
