// Airport Dynasty Pro - the hired staff's way on and off duty through the crew section (to-do 406 C4a): part of
// UStaffPeople (StaffPeople.h), not a system of its own.
//
// In the real order: the staff entrance (badge), the badge gate (a hand on its reader, the glass flaps open), the
// corridor to their changing room (badge), their own locker (the door opened by hand, changed behind it, shut by hand),
// then the briefing room (pilots and cabin crew) or the crew door onto the baggage hall and their ramp room's door
// (badge) - from there the ramp room's own way out (StaffPeople.cpp WayOut). Off duty the same, backwards.
// Pilots and cabin crew arrive in uniform under a civilian coat (the coat comes off at the locker); everyone else
// changes there from civilian clothes. Passengers never come in here (FPlanRoom::bStaffOnly - PaxNav).
// The places: Art/CrewArea/crew_geom.py and crew_furnish.py (plan metres: x east, z north).
#include "StaffPeople.h"
#include "People.h"
#include "PaxAnimInstance.h"
#include "BabylonModel.h"
#include "TerminalPlan.h"
#include "ADPLog.h"
#include "Sim/ADPSim.h"
#include "Sim/ADPBoards.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

#pragma region CrewSectionPlaces
namespace
{
	// (names of their own: this file may share a unity file with StaffPeople.cpp)
	FVector CsPlan(float X, float Z) { return FTerminalPlan::ToWorld(X, 0.f, Z); }   // (the crew section's floor: Floor 1, as the ramp rooms)
	const float CsEntryX = -236.f, CsEntryZ = 8.f;        // D-F1-CREW-ENTRY, from outside
	const float CsGateX = -233.6f, CsGateZ = 12.9f;       // the badge gate's lane between its two posts
	const float CsCorrZ = 19.45f;                         // the corridor (z 18..21) past the changing rooms
	const float CsSpineX = -231.6f;                       // the spine north to the apron door (x -233.1..-230.1)
	const float CsApronZ = 52.f;                          // D-F1-CREW-APRON into the baggage hall
	const float CsBagLaneZ = 53.6f;                       // along the baggage hall's south wall
	const float CsBriefX = -233.1f, CsBriefZ = 30.f;      // D-F1-CREW-BRIEFING (pilots, cabin crew)
	const TCHAR* CsFlapW = TEXT("F1-CREW-ENTRY/BADGE-GATE/POST-W/FLAP-W");
	const TCHAR* CsFlapE = TEXT("F1-CREW-ENTRY/BADGE-GATE/POST-E/FLAP-E");
	// lockers per changing room (crew_furnish.py: 19 along the south wall; the cabin crew's rooms 12 more on the west wall)
	int32 CsLockers(const FString& Room) { return Room.Contains(TEXT("-CABIN-")) ? 31 : 19; }
	bool CsBriefed(const FString& Role) { return Role == TEXT("captain") || Role == TEXT("fo") || Role == TEXT("fa"); }
	FString CsRoomOf(const FString& Locker) { FString L, R; return Locker.Split(TEXT("/"), &L, &R) ? L : Locker; }
}
#pragma endregion

#pragma region Lockers
FString UStaffPeople::LockerRoom(const FString& Role, bool bWoman)
{
	// the cabin crew's rooms for the flight crews, the cleaners' for cleaning, catering and security; the ground crew's for the rest
	const TCHAR* Kind = CsBriefed(Role) ? TEXT("CABIN")
		: (Role == TEXT("cleaning") || Role == TEXT("catering") || Role == TEXT("security")) ? TEXT("CLEAN") : TEXT("GROUND");
	return FString::Printf(TEXT("F1-CREW-CHG-%s-%s"), Kind, bWoman ? TEXT("F") : TEXT("M"));
}

void UStaffPeople::GiveLockers(FADPWorld& W)
{
	if (!bCrew) return;
	const FString Here = ADPBoards::HereIcao();
	TSet<FString> Used;
	for (const FADPPerson& P : W.People) if (P.AirlineId == UADPSim::Me() && P.Base == Here && !P.Locker.IsEmpty()) Used.Add(P.Locker);
	for (FADPPerson& P : W.People)
	{
		if (P.AirlineId != UADPSim::Me() || P.Base != Here || !P.Locker.IsEmpty()) continue;
		const FString Room = LockerRoom(P.Role, P.bWoman);
		if (!ChgX.Contains(Room)) { CrewSay(TEXT("noroom ") + Room, FString::Printf(TEXT("StaffPeople: no changing room %s in the plan - %s (%s) gets no locker"), *Room, *P.Name, *P.Role)); continue; }
		for (int32 n = 1; n <= CsLockers(Room); ++n)
		{
			const FString L = FString::Printf(TEXT("%s/LOCKER-%02d"), *Room, n);
			if (Used.Contains(L)) continue;
			P.Locker = L; Used.Add(L);
			ADP_LOG(TEXT("StaffPeople: %s (%s) gets locker %s"), *P.Name, *P.Role, *L);
			break;
		}
		if (P.Locker.IsEmpty()) CrewSay(TEXT("full ") + Room, FString::Printf(TEXT("StaffPeople: changing room %s is full (%d lockers) - %s (%s) has none and keeps the old way (straight to the ramp room)"), *Room, CsLockers(Room), *P.Name, *P.Role));
	}
}

bool UStaffPeople::CrewOn(const FStaff& S) const
{
	return bCrew && !S.bLand && !S.Locker.IsEmpty() && ChgX.Contains(CsRoomOf(S.Locker)) && Rooms.IsValidIndex(S.Room) && Rooms[S.Room].BagX != 0.f;
}

FVector UStaffPeople::CrewSpawn() const
{
	// just outside the staff entrance; their feet on whatever is there (a downward look for the ground)
	FVector At = CsPlan(CsEntryX, CsEntryZ - 1.4f);
	FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(StaffCrewSpawn), true);
	if (GetWorld() && GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 150.f), At - FVector(0, 0, 150.f), ECC_Visibility, Q) && H.ImpactNormal.Z > 0.6f) At.Z = H.ImpactPoint.Z;
	return At;
}

void UStaffPeople::CrewSay(const FString& Key, const FString& Text) const
{
	if (SaidCrew.Contains(Key)) return;
	SaidCrew.Add(Key);
	ADP_WARN(TEXT("%s"), *Text);
}
#pragma endregion

#pragma region CrewWays
void UStaffPeople::LockerLegs(FStaff& S, bool bIn) const
{
	// in the changing room: from its door down the middle (between the WCs and the showers), round the bench's east end, along
	// in front of the lockers to theirs - and back. Where they stand: half a metre in front of its door, towards the room.
	const FString Room = CsRoomOf(S.Locker);
	const float Dx = ChgX.FindRef(Room), X0 = Dx - 3.2f;
	FVector Hg, H; float K = 0.f;
	FVector Stand = CsPlan(X0 + 3.f, 9.25f);
	if (ABabylonModel::FurnDoor(S.Locker + TEXT("/DOOR"), Hg, H, K))
	{
		FVector Along = H - Hg; Along.Z = 0.f; Along.Normalize();
		FVector N(-Along.Y, Along.X, 0.f);
		const FVector Mid = CsPlan(X0 + 3.17f, 12.5f);
		if (FVector::DotProduct(Mid - Hg, N) < 0.f) N = -N;
		Stand = Hg + Along * 22.f + N * 52.f; Stand.Z = CsPlan(0, 0).Z;
	}
	else CrewSay(TEXT("nolocker ") + S.Locker, FString::Printf(TEXT("StaffPeople: locker %s has no door in the terminal model - %s stands where it should be"), *S.Locker, *S.Name));
	const bool bWest = FTerminalPlan::ToWorld(X0 + 1.3f, 0.f, 0.f).X > Stand.X;   // (the cabin crew's west-wall lockers)
	TArray<FLeg> L;
	auto Add = [&L](const FVector& At, const FVector& Badge = FVector::ZeroVector) { FLeg G; G.At = At; G.Badge = Badge; L.Add(G); };
	Add(CsPlan(Dx, CsCorrZ));
	Add(CsPlan(Dx, 17.f), CsPlan(Dx, 18.f));
	Add(CsPlan(Dx, 11.3f));
	Add(CsPlan(X0 + 4.3f, 11.3f));
	Add(CsPlan(X0 + 4.3f, 9.25f));
	if (bWest) Add(CsPlan(X0 + 1.05f, 9.25f));
	else Add(FVector(Stand.X, CsPlan(0.f, 9.25f).Y, Stand.Z));
	Add(Stand);
	if (!bIn)
	{
		// (backwards, out: each badge on the leg that crosses that door the other way)
		TArray<FLeg> R;
		for (int32 i = L.Num() - 1; i >= 0; --i) { FLeg G = L[i]; G.Badge = FVector::ZeroVector; R.Add(G); }
		for (int32 i = 0; i < R.Num(); ++i) if (R[i].At.Equals(CsPlan(Dx, CsCorrZ), 1.f)) R[i].Badge = CsPlan(Dx, 18.f);
		R.RemoveAt(0);   // (they stand at the locker already)
		S.Way.Append(R);
		return;
	}
	S.Way.Append(L);
}

void UStaffPeople::CrewLegs(FStaff& S, int32 Part) const
{
	auto Add = [&S](float X, float Z, bool bBadge = false, float Bx = 0.f, float Bz = 0.f)
	{ FLeg G; G.At = CsPlan(X, Z); if (bBadge) G.Badge = CsPlan(Bx, Bz); S.Way.Add(G); };
	const FRoom& R = Rooms[S.Room];
	S.Way.Reset();
	switch (Part)
	{
	case 1:   // (on duty: in at the staff entrance, to the badge gate)
		Add(CsEntryX, CsEntryZ + 1.2f, true, CsEntryX, CsEntryZ);
		Add(CsGateX, CsGateZ - 1.f);
		break;
	case 2:   // (through the gate and its walk-through scanner, along the corridor to their changing room and locker)
		Add(CsGateX, CsGateZ + 1.1f); Add(CsGateX, 16.3f); Add(CsGateX, CsCorrZ);
		LockerLegs(S, true);
		break;
	case 3:   // (from the locker: out to the corridor, up the spine - the briefing room first for pilots and cabin crew - to the baggage hall and their ramp room)
		LockerLegs(S, false);
		Add(CsSpineX, CsCorrZ);
		if (CsBriefed(S.Role)) { Add(CsSpineX, CsBriefZ); Add(CsBriefX - 1.6f, CsBriefZ, true, CsBriefX, CsBriefZ); Add(CsBriefX - 2.8f, CsBriefZ + 1.f); }
		else { Add(CsSpineX, CsApronZ - 1.4f); Add(CsSpineX, CsBagLaneZ, true, CsSpineX, CsApronZ); Add(R.BagX, CsBagLaneZ); Add(R.BagX, 66.6f); Add(R.BagX, 69.4f, true, R.BagX, 68.f); Add(R.X0 + 2.2f, 71.f); }
		break;
	case 4:   // (out of the briefing room, on to the job)
		Add(CsBriefX - 1.6f, CsBriefZ); Add(CsSpineX, CsBriefZ, true, CsBriefX, CsBriefZ);
		Add(CsSpineX, CsApronZ - 1.4f); Add(CsSpineX, CsBagLaneZ, true, CsSpineX, CsApronZ); Add(R.BagX, CsBagLaneZ); Add(R.BagX, 66.6f); Add(R.BagX, 69.4f, true, R.BagX, 68.f); Add(R.X0 + 2.2f, 71.f);
		break;
	case 11:   // (off duty: from the ramp room into the baggage hall, to the crew door, down the spine, along the corridor to their locker)
		Add(R.BagX, 69.4f); Add(R.BagX, 66.6f, true, R.BagX, 68.f); Add(R.BagX, CsBagLaneZ); Add(CsSpineX, CsBagLaneZ); Add(CsSpineX, CsApronZ - 1.4f, true, CsSpineX, CsApronZ);
		Add(CsSpineX, CsCorrZ);
		LockerLegs(S, true);   // (from the corridor in front of their changing room's door)
		break;
	case 13:   // (from the locker back to the badge gate's inside)
		LockerLegs(S, false);
		Add(CsGateX, CsCorrZ); Add(CsGateX, 16.3f); Add(CsGateX, CsGateZ + 1.1f);
		break;
	case 15:   // (through the gate, out at the staff entrance)
		Add(CsGateX, CsGateZ - 1.f); Add(CsEntryX, CsEntryZ + 1.2f); Add(CsEntryX, CsEntryZ - 1.4f, true, CsEntryX, CsEntryZ);
		break;
	default: break;
	}
}
#pragma endregion

#pragma region CrewChain
void UStaffPeople::CrewHand(FStaff& S, float Dt, bool bOn, const FVector& At, const FVector& Palm, const FVector& Fingers)
{
	// a hand on the reader or the handle by two-bone IK, eased in and out (as OfficeCall::Hand)
	S.HandW = FMath::FInterpConstantTo(S.HandW, bOn ? 1.f : 0.f, Dt, 3.f);
	AADPPeople* People = AADPPeople::Get(GetWorld());
	AADPPeople::FWho* W = People && S.A.IsValid() ? People->Find(S.A.Get()) : nullptr;
	UPaxAnimInstance* An = W && W->Body ? Cast<UPaxAnimInstance>(W->Body->GetAnimInstance()) : nullptr;
	if (!An) { if (bOn) CrewSay(TEXT("noik ") + S.Face, FString::Printf(TEXT("StaffPeople: %s's body (%s) has no PaxAnimInstance - no hand on the locker door or the reader"), *S.Name, *S.Face)); return; }
	const FVector Me = S.A->GetActorLocation(), F = (At - Me).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, F);
	An->SetReach(FVector::DotProduct(At - Me, Right) >= 0.f ? 1 : 0, At, Palm, Fingers, 0.9f, false, S.HandW);
}

bool UStaffPeople::AtGate(FStaff& S, float Dt)
{
	// their badge on the reader (the east post's top), the flaps open, then through - they stay open while anyone is between them
	FVector HgW, HgE, H; float Kw = -1.f, Ke = -1.f;
	const bool bW = ABabylonModel::FurnDoor(CsFlapW, HgW, H, Kw), bE = ABabylonModel::FurnDoor(CsFlapE, HgE, H, Ke);
	if (!bW && !bE)
	{
		CrewSay(TEXT("nogate"), TEXT("StaffPeople: the crew entrance's badge gate has no flaps in the terminal model - staff walk through its lane"));
		return true;
	}
	S.CrewT += Dt;
	const FVector Reader = (bE ? HgE : HgW) + FVector(0.f, 0.f, 105.f);
	const bool bOut = S.Crew >= 11;
	Turn(S, FVector(0.f, bOut ? 1.f : -1.f, 0.f).Rotation().Yaw, Dt);   // (along the lane: north in, south out)
	const bool bTap = S.Sub == 0 && S.CrewT > 0.3f;
	CrewHand(S, Dt, bTap, Reader, -FVector::UpVector, FVector(0.f, bOut ? 1.f : -1.f, 0.f));
	if (S.Sub == 0 && S.HandW > 0.95f) { S.Sub = 1; ADP_LOG(TEXT("StaffPeople: %s taps the badge gate's reader (%s)"), *S.Name, bOut ? TEXT("on the way out") : TEXT("on the way in")); }
	if (S.Sub == 0 && S.CrewT > 4.f) { S.Sub = 1; ADP_WARN(TEXT("StaffPeople: %s's hand never reached the badge gate's reader in 4 s (weight %.2f) - the flaps open anyway"), *S.Name, S.HandW); }
	if (S.Sub < 1) return false;
	if (bW) Kw = ABabylonModel::FurnDoorOpen(CsFlapW, true);
	if (bE) Ke = ABabylonModel::FurnDoorOpen(CsFlapE, true);
	if (S.HandW > 0.f) return false;   // (the hand back down first)
	return (!bW || Kw >= 0.9f) && (!bE || Ke >= 0.9f);
}

bool UStaffPeople::AtLocker(FStaff& S, float Dt)
{
	const FString Id = S.Locker + TEXT("/DOOR");
	FVector Hg, H; float K = 0.f;
	if (!ABabylonModel::FurnDoor(Id, Hg, H, K))
	{
		CrewSay(TEXT("nolocker ") + S.Locker, FString::Printf(TEXT("StaffPeople: locker %s has no door in the terminal model - %s goes on without it"), *S.Locker, *S.Name));
		return true;
	}
	S.CrewT += Dt;
	const FVector Me = S.A->GetActorLocation();
	FVector Face = Hg - Me; Face.Z = 0.f;
	if (!Face.IsNearlyZero()) Turn(S, Face.Rotation().Yaw, Dt);
	FVector Along = H - Hg; Along.Z = 0.f; Along.Normalize();
	const FVector Palm = -FVector::UpVector, Fing = (Hg - Me).GetSafeNormal2D();
	switch (S.Sub)
	{
	case 0:   // (the hand to the handle, the door opened by it)
	{
		CrewHand(S, Dt, true, H, Palm, Fing);
		float Kn = K;
		if (S.HandW > 0.95f) Kn = FMath::FInterpConstantTo(K, 1.f, Dt, 0.8f);
		if (S.HandW > 0.f) ABabylonModel::FurnDoorHold(Id, Kn);
		if (Kn >= 0.99f) { S.Sub = 1; S.CrewT = 0.f; ADP_LOG(TEXT("StaffPeople: %s opens locker %s"), *S.Name, *S.Locker); }
		else if (S.CrewT > 10.f) { ADP_WARN(TEXT("StaffPeople: %s could not open locker %s in 10 s (door at %.2f, hand %.2f) - changes anyway"), *S.Name, *S.Locker, K, S.HandW); S.Sub = 1; S.CrewT = 0.f; }
		return false;
	}
	case 1:   // (the hand off it; the change behind the open door)
	{
		CrewHand(S, Dt, false, H, Palm, Fing);
		ABabylonModel::FurnDoorHold(Id, FMath::Max(K, 0.99f));   // (it stays open while they change)
		if (S.CrewT < 5.f) return false;
		const bool bFlight = CsBriefed(S.Role), bOff = S.Crew >= 11;
		ADP_LOG(TEXT("StaffPeople: %s %s at locker %s"), *S.Name,
			bFlight ? (bOff ? TEXT("puts the civilian coat back on over the uniform") : TEXT("hangs the civilian coat up (in uniform under it)"))
			: (bOff ? TEXT("changes out of the work outfit into civilian clothes") : TEXT("changes from civilian clothes into the work outfit")), *S.Locker);
		// (no civilian clothes or coat is built for any face yet: the body wears its work outfit all the way)
		CrewSay(TEXT("nocivvies ") + S.Face, FString::Printf(TEXT("StaffPeople: no civilian outfit or coat is built for %s - %s wears the work outfit on the way in and out"), *S.Face, *S.Name));
		S.Sub = 2; S.CrewT = 0.f;
		return false;
	}
	case 2:   // (the hand on the handle again, the door shut by it)
	{
		CrewHand(S, Dt, true, H, Palm, Fing);
		float Kn = K;
		if (S.HandW > 0.95f) Kn = FMath::FInterpConstantTo(K, 0.f, Dt, 0.8f);
		ABabylonModel::FurnDoorHold(Id, Kn);
		if (Kn <= 0.01f) { S.Sub = 3; S.CrewT = 0.f; ADP_LOG(TEXT("StaffPeople: %s shuts locker %s"), *S.Name, *S.Locker); }
		else if (S.CrewT > 10.f) { ADP_WARN(TEXT("StaffPeople: %s could not shut locker %s in 10 s (door at %.2f, hand %.2f) - its closer will"), *S.Name, *S.Locker, K, S.HandW); ABabylonModel::FurnDoorOpen(Id, false); S.Sub = 3; }
		return false;
	}
	default:
		CrewHand(S, Dt, false, H, Palm, Fing);
		return S.HandW <= 0.f;
	}
}

bool UStaffPeople::CrewStep(FStaff& S, float Dt)
{
	if (!S.A.IsValid()) return true;
	auto Next = [&S](int8 C) { S.Crew = C; S.Sub = 0; S.CrewT = 0.f; S.Speed = 0.f; };
	switch (S.Crew)
	{
	// on duty
	case 1: if (Walk(S, Dt)) { Next(2); ADP_LOG(TEXT("StaffPeople: %s is in at the staff entrance, at the badge gate"), *S.Name); } return false;
	case 2: if (AtGate(S, Dt)) { Next(3); CrewLegs(S, 2); } return false;
	case 3: if (Walk(S, Dt)) { Next(4); ADP_LOG(TEXT("StaffPeople: %s is at locker %s"), *S.Name, *S.Locker); } return false;
	case 4: if (AtLocker(S, Dt)) { Next(5); CrewLegs(S, 3); ADP_LOG(TEXT("StaffPeople: %s leaves the changing room for %s"), *S.Name, CsBriefed(S.Role) ? TEXT("the briefing") : TEXT("the ramp room")); } return false;
	case 5:
		if (!Walk(S, Dt)) return false;
		if (CsBriefed(S.Role) && S.CrewT == 0.f && S.Sub == 0) { S.Sub = 1; ADP_LOG(TEXT("StaffPeople: %s is in the briefing"), *S.Name); }
		if (S.Sub == 1) { if ((S.CrewT += Dt) < 20.f) return false; S.Sub = 2; CrewLegs(S, 4); return false; }
		ADP_LOG(TEXT("StaffPeople: %s is through the crew section, in ramp room %d"), *S.Name, Rooms[S.Room].Gate);
		return true;
	// off duty
	case 11:
		if (!Walk(S, Dt)) return false;
		LeaveDoor(S); Next(12); CrewLegs(S, 11);
		ADP_LOG(TEXT("StaffPeople: %s leaves ramp room %d for the crew section"), *S.Name, Rooms[S.Room].Gate);
		return false;
	case 12: if (Walk(S, Dt)) { Next(13); ADP_LOG(TEXT("StaffPeople: %s is at locker %s, off duty"), *S.Name, *S.Locker); } return false;
	case 13: if (AtLocker(S, Dt)) { Next(14); CrewLegs(S, 13); } return false;
	case 14: if (Walk(S, Dt)) Next(15); return false;
	case 15: if (AtGate(S, Dt)) { Next(16); CrewLegs(S, 15); } return false;
	case 16:
		// (out of the staff entrance: gone home once nobody sees it)
		if (!Walk(S, Dt) || !LandUnseen(S.A->GetActorLocation())) return false;
		ADP_LOG(TEXT("StaffPeople: %s leaves by the staff entrance"), *S.Name);
		return true;
	default:
		ADP_ERROR(TEXT("StaffPeople: %s is at an unknown crew-section step %d - goes on as before"), *S.Name, int32(S.Crew));
		return true;
	}
}
#pragma endregion
