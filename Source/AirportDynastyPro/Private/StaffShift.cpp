// Airport Dynasty Pro - the hired staff's way on and off duty through the crew section (to-do 406 C4a): part of
// UStaffPeople (StaffPeople.h), not a system of its own.
//
// In the real order: the staff entrance (badge), the badge gate (a hand on its reader, the glass flaps open), the
// corridor to their changing room (badge), their own locker (the door opened by hand, changed behind it, shut by hand),
// then the briefing room (pilots and cabin crew) or the crew door onto the baggage hall and their ramp room's door
// (badge) - from there the ramp room's own way out (StaffPeople.cpp WayOut). Off duty the same, backwards.
// Everyone changes there from civilian clothes - pilots and cabin crew too, once at the start of their duty day and back
// at its end; between two flights of the day they wait in the crew lounge (C4d, owner 12-05). Passengers never come in
// here (FPlanRoom::bStaffOnly - PaxNav).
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
#include "PeopleLayers.h"
#include "PaxProps.h"
#include "PilotKit.h"
#include "Animation/BlendSpace.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Misc/PackageName.h"
#include "PaxNav.h"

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
	// the stair + lift core (crew_geom.py: dog-leg stair, 2 x 17 risers, mid landing 3.0 m by the west wall; flight 1 up
	// westward in z 40.0-41.3 from x -234.7, flight 2 up eastward in z 38.6-39.95 to Floor 2 at 6.0) and the F2 staff lobby's
	// door D-F2-CREW-LOBBY (x -240.0 in its north wall z 52.0) onto the Floor 2 walk; the lift core x -238.92..-233.4, z 48.88..51.9
	const float CsF2 = 6.f, CsLand = 3.f;
	const float CsSt1Z = 40.65f, CsSt2Z = 39.3f, CsStFootX = -234.5f, CsStLandX = -239.4f, CsLandX = -240.2f;
	const float CsLobX = -240.f, CsLobZ = 52.f;
	FVector CsPlanAt(float X, float Y, float Z) { return FTerminalPlan::ToWorld(X, Y, Z); }
	// their own civilian clothes (owner 12-02, only assigned clothes): the outfits he gave the PASSENGERS
	// (Tools/make_metahumans.py ROLE_OUTFITS['passenger']) - worn by a built copy of the face, <face>_civ, made with that
	// outfit's hidden-face masks (OUTFIT_MASKS); pilots and cabin crew the same (ce7c55d3: CIV_ROLES has pilot and cabin)
	const TCHAR* CsMove = TEXT("/Game/People/Anims/BS_Idle_Walk_Run_MH.BS_Idle_Walk_Run_MH");   // (the staff's walk, as StaffPeople.cpp)
	USkeletalMeshComponent* CsBodyOf(AActor* A) { AADPPeople* P = A ? AADPPeople::Get(A->GetWorld()) : nullptr; AADPPeople::FWho* W = P ? P->Find(A) : nullptr; return W ? W->Body : nullptr; }
	void CsWalkAnim(AActor* A) { if (USkeletalMeshComponent* B = CsBodyOf(A)) if (UBlendSpace* Mv = LoadObject<UBlendSpace>(nullptr, CsMove)) { B->SetAnimationMode(EAnimationMode::AnimationSingleNode); B->SetAnimation(Mv); B->Play(true); UPaxAnimInstance::Install(B); } }
	const TCHAR* const CsCivOutfits[] = { TEXT("/Game/Outfits/techwearOutfit/WI_OA_techwearOutfit") };
	// lockers per changing room (crew_furnish.py: 19 along the south wall; the cabin crew's rooms 12 more on the west wall)
	int32 CsLockers(const FString& Room) { return Room.Contains(TEXT("-CABIN-")) ? 31 : 19; }
	bool CsBriefed(const FString& Role) { return Role == TEXT("captain") || Role == TEXT("fo") || Role == TEXT("fa"); }
	FString CsRoomOf(const FString& Locker) { FString L, R; return Locker.Split(TEXT("/"), &L, &R) ? L : Locker; }
	// the crew lounge between two flights (C4d; crew_geom.py / crew_furnish.py lounge_items): from the corridor through the
	// crew hall's sliding door D-F1-CREW-HALL (x -212.6 in z 21), up the hall (x -214.1..-211.1), in by the open doorway
	// D-F1-CREW-LOUNGE-1 (x -211.1, z 40.5); a lane at z 44.3 between the tables' chairs (z 41.2 +- 0.9) and the sofa
	// (z 46.6 north, facing the TV); places to stand: 7 along z 43.0 west of the third table, 8 east of the sofa
	const float CsHallX = -212.6f, CsLngDoorZ = 40.5f, CsLngInX = -210.f, CsLngLaneZ = 44.3f;
	constexpr int32 CsRestSpots = 15;
	FVector2f CsRestAt(int32 N) { N = FMath::Clamp(N, 0, CsRestSpots - 1); return N < 7 ? FVector2f(-209.8f + 1.4f * N, 43.f) : FVector2f(N % 2 ? -198.8f : -200.2f, 45.2f + 1.4f * float((N - 7) / 2)); }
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
		if (P.AirlineId != UADPSim::Me() || P.Base != Here) continue;
		if (P.Civvies.IsEmpty())
		{
			// (one fixed civilian outfit each, kept in their record: of those the owner gave the passengers)
			P.Civvies = CsCivOutfits[GetTypeHash(P.Id) % UE_ARRAY_COUNT(CsCivOutfits)];
			ADP_LOG(TEXT("StaffPeople: %s (%s) comes to work in %s"), *P.Name, *P.Role, *FPackageName::GetShortName(P.Civvies));
		}
		if (!P.Locker.IsEmpty()) continue;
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
	static const FRoom NoRoomL;
	const FRoom& R = Rooms.IsValidIndex(S.Room) ? Rooms[S.Room] : NoRoomL;   // (a flight crew member has no ramp room)
	auto Up = [&S](float X, float Y, float Z, bool bBadge = false, float Bx = 0.f, float Bz = 0.f)
	{ FLeg G; G.At = CsPlanAt(X, Y, Z); G.bFeet = true; if (bBadge) G.Badge = CsPlanAt(Bx, CsF2, Bz); S.Way.Add(G); };   // (on the stair and Floor 2: their height from the leg)
	const float Wx = -237.5f + float(S.FlightK % 3) * 1.4f, Wz = 43.6f + float(S.FlightK / 3 % 3) * 1.5f;   // (each their own place to wait in the F2 lobby)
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
	case 6:   // (flight crews: out of the briefing room, up the spine to the core, up the dog-leg stair to the F2 staff lobby; wait there)
		Add(CsBriefX - 1.6f, CsBriefZ); Add(CsSpineX, CsBriefZ, true, CsBriefX, CsBriefZ);
		Add(CsSpineX, CsSt1Z); Up(CsStFootX, 0.f, CsSt1Z); Up(CsStLandX, CsLand, CsSt1Z); Up(CsLandX, CsLand, CsSt1Z); Up(CsLandX, CsLand, CsSt2Z);
		Up(CsStLandX, CsLand, CsSt2Z); Up(CsStFootX, CsF2, CsSt2Z); Up(-234.f, CsF2, CsSt2Z); Up(-234.f, CsF2, 42.5f); Up(Wx, CsF2, Wz);
		break;
	case 7:   // (from their place in the lobby out through its badge door onto the Floor 2 walk)
		Up(CsLobX, CsF2, Wz); Up(CsLobX, CsF2, 50.9f); Up(CsLobX, CsF2, CsLobZ + 1.4f, true, CsLobX, CsLobZ);
		break;
	case 17:   // (flight crews after the flight: in from the walk, down the stair, along the spine and corridor to their locker)
		Up(CsLobX, CsF2, 50.9f, true, CsLobX, CsLobZ); Up(CsLobX, CsF2, 42.5f); Up(-234.f, CsF2, 42.5f); Up(-234.f, CsF2, CsSt2Z);
		Up(CsStFootX, CsF2, CsSt2Z); Up(CsStLandX, CsLand, CsSt2Z); Up(CsLandX, CsLand, CsSt2Z); Up(CsLandX, CsLand, CsSt1Z);
		Up(CsStLandX, CsLand, CsSt1Z); Up(CsStFootX, 0.f, CsSt1Z); Add(CsSpineX, CsSt1Z); Add(CsSpineX, CsCorrZ);
		LockerLegs(S, true);
		break;
	case 18:   // (C4d, between two flights: in from the walk, down the stair, the spine, the corridor east, the crew hall, the lounge)
	{
		const FVector2f Sp = CsRestAt(S.RestSpot);
		Up(CsLobX, CsF2, 50.9f, true, CsLobX, CsLobZ); Up(CsLobX, CsF2, 42.5f); Up(-234.f, CsF2, 42.5f); Up(-234.f, CsF2, CsSt2Z);
		Up(CsStFootX, CsF2, CsSt2Z); Up(CsStLandX, CsLand, CsSt2Z); Up(CsLandX, CsLand, CsSt2Z); Up(CsLandX, CsLand, CsSt1Z);
		Up(CsStLandX, CsLand, CsSt1Z); Up(CsStFootX, 0.f, CsSt1Z); Add(CsSpineX, CsSt1Z); Add(CsSpineX, CsCorrZ);
		Add(CsHallX, CsCorrZ); Add(CsHallX, 22.2f); Add(CsHallX, CsLngDoorZ); Add(CsLngInX, CsLngDoorZ); Add(CsLngInX, CsLngLaneZ);
		Add(FMath::Min(Sp.X, -201.4f), CsLngLaneZ); Add(Sp.X, Sp.Y);
		break;
	}
	case 19:   // (C4d, the next flight: from the lounge back the same way, up the stair and straight out of the F2 lobby's badge door)
	{
		const FVector2f Sp = CsRestAt(S.RestSpot);
		Add(FMath::Min(Sp.X, -201.4f), CsLngLaneZ); Add(CsLngInX, CsLngLaneZ); Add(CsLngInX, CsLngDoorZ); Add(CsHallX, CsLngDoorZ);
		Add(CsHallX, 22.2f); Add(CsHallX, CsCorrZ); Add(CsSpineX, CsCorrZ); Add(CsSpineX, CsSt1Z);
		Up(CsStFootX, 0.f, CsSt1Z); Up(CsStLandX, CsLand, CsSt1Z); Up(CsLandX, CsLand, CsSt1Z); Up(CsLandX, CsLand, CsSt2Z);
		Up(CsStLandX, CsLand, CsSt2Z); Up(CsStFootX, CsF2, CsSt2Z); Up(-234.f, CsF2, CsSt2Z); Up(-234.f, CsF2, 42.5f); Up(CsLobX, CsF2, 42.5f);
		Up(CsLobX, CsF2, 50.9f); Up(CsLobX, CsF2, CsLobZ + 1.4f, true, CsLobX, CsLobZ);
		break;
	}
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
		// (into the other body behind the open door: the work outfit / uniform on duty, their civilian clothes off duty)
		if (!S.Civvies.IsEmpty() && S.bCiv != bOff)
		{
			if (!SwapBody(S, bOff)) { if (S.CrewT < 20.f) return false; ADP_WARN(TEXT("StaffPeople: %s's change at locker %s did not happen in 15 s (%s) - goes on as they are"), *S.Name, *S.Locker, *S.Civvies); }
		}
		ADP_LOG(TEXT("StaffPeople: %s %s at locker %s"), *S.Name,
			bFlight ? (bOff ? TEXT("changes out of the uniform into civilian clothes - the duty day is over") : TEXT("changes from civilian clothes into the uniform for the duty day"))
			: (bOff ? TEXT("changes out of the work outfit into civilian clothes") : TEXT("changes from civilian clothes into the work outfit")), *S.Locker);
		if (S.Civvies.IsEmpty()) CivviesOf(S.Face, S.Role);   // (none built: they wear the work outfit on the way in and out - said once per face)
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
		if (S.Sub == 1) { if ((S.CrewT += Dt) < 20.f) return false; S.Sub = 2; CrewLegs(S, S.Flight.IsEmpty() ? 4 : 6); return false; }
		if (!S.Flight.IsEmpty()) { ADP_LOG(TEXT("StaffPeople: %s (flight crew %s) is briefed and waits in the Floor 2 staff lobby"), *S.Name, *S.Flight); return true; }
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

#pragma region CivilianClothes
FString UStaffPeople::CivviesOf(const FString& Face, const FString& Role) const
{
	// (a built copy of the same person: /Game/People/Built/<face>_civ/BP_<same>, made by Tools/make_metahumans.py with the
	//  passengers' outfit and its masks - pilots and cabin crew too, MH_040..075_civ: Tools/flightcrew_civ_chain.sh)
	const FString Name = Face + TEXT("_civ");
	static TMap<FString, bool> Known;
	const bool* Is = Known.Find(Name);
	if (!Is) Is = &Known.Add(Name, FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/People/Built/%s/BP_%s"), *Name, *Name)));
	if (*Is) return Name;
	CrewSay(TEXT("nocivvies ") + Face, FString::Printf(TEXT("StaffPeople: no civilian copy %s is built (the passengers' %s with its masks) - %s wears the work outfit on the way in and out"), *Name, *FPackageName::GetShortName(CsCivOutfits[0]), *Face));
	return FString();
}

bool UStaffPeople::SwapBody(FStaff& S, bool bToCiv)
{
	AActor* Old = S.A.Get(); AADPPeople* P = AADPPeople::Get(GetWorld());
	if (!Old || !P) return true;
	const FString To = bToCiv ? S.Civvies : S.Face;
	if (!S.SwapLoad.IsValid()) { S.SwapLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(ADPLayers::Paths(To)); if (!S.SwapLoad.IsValid()) { ADP_WARN(TEXT("StaffPeople: %s's body %s could not be asked for"), *S.Name, *To); return true; } }
	if (!S.SwapLoad->HasLoadCompleted()) return false;
	S.SwapLoad.Reset();
	// (the same place and way, behind the open locker door: the other clothes, nobody moved)
	const FVector At = Old->GetActorLocation(); const float Yaw = Old->GetActorRotation().Yaw + 90.f;
	AActor* A = P->Spawn(To, At, Yaw);
	if (!A) { ADP_WARN(TEXT("StaffPeople: %s could not change into %s at locker %s - stays as they are"), *S.Name, *To, *S.Locker); return true; }
	A->SetActorLocation(At);
	Dress(A, S.Look);
	if (APaxProps::ApronRole(S.Role) && !bToCiv) APaxProps::Headset(A, CsBodyOf(A));
	if (AADPPeople::FWho* W = P->Find(A)) { FString First, Rest; W->First = S.Name.Split(TEXT(" "), &First, &Rest) ? First : S.Name; }
	if (!bToCiv) UADPPilotKit::ShowName(A, S.Name);   // (the name badge belongs to the uniform)
	CsWalkAnim(A);
	PaxNav::NoNav(A);
	Old->Destroy();
	S.A = A; S.bCiv = bToCiv;
	ADP_LOG(TEXT("StaffPeople: %s is in %s now (%s)"), *S.Name, bToCiv ? TEXT("civilian clothes") : CsBriefed(S.Role) ? TEXT("uniform") : TEXT("the work outfit"), *To);
	return true;
}
#pragma endregion

#pragma region FlightCrews
FVector UStaffPeople::FlightDoor() { return CsPlanAt(CsLobX, CsF2, CsLobZ + 1.4f); }

bool UStaffPeople::FlightIn(const FString& Key, const FString& Face, const FString& Role, bool bWoman, int32 K, FString* InOutLocker)
{
	if (!FlightRoute()) return false;
	// a CABIN locker of their own for the day: one no hired person and no other flight crew member has
	const FString Room = LockerRoom(Role, bWoman);
	if (!ChgX.Contains(Room)) { CrewSay(TEXT("noroom ") + Room, FString::Printf(TEXT("StaffPeople: no changing room %s - flight crew %s go the old way"), *Room, *Key)); return false; }
	TSet<FString> Used;
	if (const UADPSim* Sim = UADPSim::Get(GetWorld())) for (const FADPPerson& P : Sim->World.People) if (!P.Locker.IsEmpty()) Used.Add(P.Locker);
	for (const FStaff& O : Flights) Used.Add(O.Locker);
	FStaff S; S.Id = S.Flight = Key; S.Name = Key; S.Role = Role; S.Face = Face; S.bWoman = bWoman; S.FlightK = int8(K); S.bWanted = true;
	if (InOutLocker && !InOutLocker->IsEmpty() && CsRoomOf(*InOutLocker) == Room && !Used.Contains(*InOutLocker)) S.Locker = *InOutLocker;   // (the duty's own, saved)
	for (int32 n = CsLockers(Room); n >= 1 && S.Locker.IsEmpty(); --n)   // (from the far end: the hired staff take theirs from the first)
	{ const FString L = FString::Printf(TEXT("%s/LOCKER-%02d"), *Room, n); if (!Used.Contains(L)) S.Locker = L; }
	if (S.Locker.IsEmpty()) { CrewSay(TEXT("full ") + Room, FString::Printf(TEXT("StaffPeople: changing room %s is full - flight crew %s go the old way"), *Room, *Key)); return false; }
	if (InOutLocker) *InOutLocker = S.Locker;
	S.Civvies = CivviesOf(Face, Role);
	TArray<FSoftObjectPath> Want = ADPLayers::Paths(S.Civvies.IsEmpty() ? Face : S.Civvies); Want.Add(FSoftObjectPath(CsMove));
	S.Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Want);
	S.State = EState::Load;
	ADP_LOG(TEXT("StaffPeople: flight crew %s (%s, %s) comes in through the crew section - locker %s%s"), *Key, *Role, *Face, *S.Locker, S.Civvies.IsEmpty() ? TEXT(", already in uniform (no civilian copy built)") : TEXT(", in civilian clothes - the uniform goes on at the locker"));
	Flights.Add(MoveTemp(S));
	return true;
}

void UStaffPeople::FlightGo(const FString& Key) { for (FStaff& S : Flights) if (S.Flight == Key && !S.bGo) { S.bGo = true; ADP_LOG(TEXT("StaffPeople: flight crew %s may go to the gate"), *Key); } }

AActor* UStaffPeople::FlightTake(const FString& Key, bool& bGone, int32* OutK)
{
	bGone = true;
	for (FStaff& S : Flights)
	{
		if (S.Flight != Key || S.Role.IsEmpty() || S.Crew >= 11) continue;
		bGone = false;
		if (S.State != EState::Ready || !S.A.IsValid()) return nullptr;
		AActor* A = S.A.Get();
		ADP_LOG(TEXT("StaffPeople: flight crew %s (%s) is out on the Floor 2 walk - handed to the gate"), *S.Name, *S.Face);
		if (OutK) *OutK = S.FlightK;
		S.A = nullptr; S.Role.Reset();   // (the body lives on with PaxFlow)
		return A;
	}
	return nullptr;
}

bool UStaffPeople::FlightHome(AActor* A, const FString& Key, const FString& Face, const FString& Role, bool bWoman, const FString& Locker)
{
	if (!A || !FlightRoute()) return false;
	const FString Room = LockerRoom(Role, bWoman);
	TSet<FString> Used;
	if (const UADPSim* Sim = UADPSim::Get(GetWorld())) for (const FADPPerson& P : Sim->World.People) if (!P.Locker.IsEmpty()) Used.Add(P.Locker);
	for (const FStaff& O : Flights) Used.Add(O.Locker);
	FStaff S; S.Id = S.Flight = Key; S.Name = Key; S.Role = Role; S.Face = Face; S.bWoman = bWoman;
	if (!Locker.IsEmpty() && CsRoomOf(Locker) == Room && ChgX.Contains(Room) && !Used.Contains(Locker)) S.Locker = Locker;   // (their own of the morning: their clothes are in it)
	else if (!Locker.IsEmpty()) ADP_WARN(TEXT("StaffPeople: flight crew %s - their locker %s of the morning is not free or not in %s: another one"), *Key, *Locker, *Room);
	for (int32 n = CsLockers(Room); n >= 1 && S.Locker.IsEmpty() && ChgX.Contains(Room); --n) { const FString L = FString::Printf(TEXT("%s/LOCKER-%02d"), *Room, n); if (!Used.Contains(L)) S.Locker = L; }
	if (S.Locker.IsEmpty()) { ADP_WARN(TEXT("StaffPeople: flight crew %s off duty - no free locker in %s; PaxFlow lets them go the old way"), *Key, *Room); return false; }
	S.Civvies = CivviesOf(Face, Role);
	S.A = A; S.State = EState::Leave; S.bCiv = false; S.Crew = 12;
	CsWalkAnim(A);
	A->SetActorRotation(FRotator(0.f, A->GetActorRotation().Yaw, 0.f));
	CrewLegs(S, 17);
	ADP_LOG(TEXT("StaffPeople: flight crew %s (%s) in at the Floor 2 staff lobby after the flight - down to locker %s, then out by the staff entrance (%d legs)"), *Key, *Role, *S.Locker, S.Way.Num());
	Flights.Add(MoveTemp(S));
	return true;
}

bool UStaffPeople::FlightRest(AActor* A, const FString& Key, const FString& Face, const FString& Role, bool bWoman, int32 K)
{
	if (!A || !FlightRoute()) return false;
	TSet<int32> Taken; for (const FStaff& O : Flights) if (O.bRest && !O.Role.IsEmpty()) Taken.Add(O.RestSpot);
	int32 Spot = INDEX_NONE; for (int32 n = 0; n < CsRestSpots && Spot == INDEX_NONE; ++n) if (!Taken.Contains(n)) Spot = n;
	if (Spot == INDEX_NONE) { ADP_WARN(TEXT("StaffPeople: flight crew %s (%s) - all %d places in the crew lounge taken: PaxFlow sends them home"), *Key, *Face, CsRestSpots); return false; }
	FStaff S; S.Id = S.Flight = Key; S.Name = Key; S.Role = Role; S.Face = Face; S.bWoman = bWoman; S.FlightK = int8(K);
	S.A = A; S.State = EState::Out; S.bRest = true; S.RestSpot = int8(Spot); S.bCiv = false; S.Crew = 0;
	CsWalkAnim(A);
	A->SetActorRotation(FRotator(0.f, A->GetActorRotation().Yaw, 0.f));
	CrewLegs(S, 18);
	ADP_LOG(TEXT("StaffPeople: flight crew %s (%s, %s) in at the Floor 2 staff lobby between two flights - down to the crew lounge, place %d (%d legs)"), *Key, *Role, *Face, Spot, S.Way.Num());
	Flights.Add(MoveTemp(S));
	return true;
}

uint16 UStaffPeople::FlightResting(const FString& Prefix) const
{
	uint16 B = 0;
	for (const FStaff& S : Flights) if (S.bRest && !S.Role.IsEmpty() && S.Flight.StartsWith(Prefix) && S.FlightK >= 0 && S.FlightK < 16) B |= uint16(1 << S.FlightK);
	return B;
}

void UStaffPeople::StepFlight(FStaff& S, float Dt)
{
	if (S.Role.IsEmpty()) return;
	if (S.State == EState::Load)
	{
		if (!S.Handle.IsValid() || !S.Handle->HasLoadCompleted()) return;
		const FVector At = CrewSpawn();
		if (!LandUnseen(At)) return;
		AADPPeople* P = AADPPeople::Get(GetWorld()); if (!P || P->AnyoneNear(At, 120.f)) return;
		const FString Who = S.Civvies.IsEmpty() ? S.Face : S.Civvies;
		AActor* A = P->Spawn(Who, At, FVector(0.f, -1.f, 0.f).Rotation().Yaw);
		if (!A) { ADP_WARN(TEXT("StaffPeople: flight crew %s's body %s could not be made at the staff entrance - PaxFlow makes it the old way"), *S.Name, *Who); S.Role.Reset(); return; }
		A->SetActorLocation(At);
		if (S.Civvies.IsEmpty()) UADPPilotKit::ShowName(A, S.Name);   // (the name badge on the uniform only)
		CsWalkAnim(A);
		PaxNav::NoNav(A);
		S.A = A; S.bCiv = !S.Civvies.IsEmpty(); S.State = EState::Out; S.Crew = 1; S.Handle.Reset();
		CrewLegs(S, 1);
		ADP_LOG(TEXT("StaffPeople: flight crew %s (%s) arrives at the staff entrance for the duty day%s"), *S.Name, *S.Role, S.bCiv ? TEXT(" in civilian clothes") : TEXT(" in uniform"));
		return;
	}
	if (!S.A.IsValid()) { ADP_WARN(TEXT("StaffPeople: flight crew %s lost their body at crew-section step %d - dropped"), *S.Name, int32(S.Crew)); S.Role.Reset(); return; }
	if (S.Crew > 0)
	{
		if (!CrewStep(S, Dt)) return;
		if (S.Crew >= 11) { Gone(S); return; }   // (home by the staff entrance)
		S.Crew = 0; S.Sub = 0; S.State = EState::Wait;   // (in the F2 lobby, waiting for their aircraft)
		return;
	}
	if (S.State == EState::Out && S.bRest)   // (C4d: on the way down to the crew lounge)
	{
		if (!Walk(S, Dt)) return;
		S.State = EState::Wait; S.Speed = 0.f;
		ADP_LOG(TEXT("StaffPeople: flight crew %s (%s) waits in the crew lounge (place %d) for the next flight of the duty day"), *S.Name, *S.Face, int32(S.RestSpot));
		return;
	}
	if (S.State == EState::Wait)
	{
		Turn(S, FVector(0.f, -1.f, 0.f).Rotation().Yaw, Dt);   // (the F2 lobby's door; in the lounge the TV - both north)
		if (!S.bGo) return;
		CrewLegs(S, S.bRest ? 19 : 7); S.State = EState::Back;
		if (S.bRest) ADP_LOG(TEXT("StaffPeople: flight crew %s (%s) leaves the crew lounge for the next flight - up to the Floor 2 walk (%d legs)"), *S.Name, *S.Face, S.Way.Num());
		return;
	}
	if (S.State == EState::Back && Walk(S, Dt)) { S.State = EState::Ready; S.Speed = 0.f; }
}
#pragma endregion
