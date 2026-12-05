// PaxDeboard.cpp - an arrival at a jetway gate gets off the real A320 cabin: boarding (PaxCabin.cpp, PaxCrew.cpp) in reverse.
// Before the L1 door opens the flight's walkers already sit in free cabin seats (the sitting IK, AADPPeople::SitInCabin)
// and its crew are at their places: the pilots in the CPT / FO seats, the cabin crew where PaxCrew puts them. Once the
// jetway is docked and L1 open (CabinGate) they get off front rows first: one stands only when the aisle beside their row
// is free, and in the aisle nobody passes the one in front. At the aircraft's door each is handed to the jetway way of the
// old arrival walk (ArrWay, EDo::ArrIn). The cabin crew go after the last passenger, the first officer after them, the
// captain last; the crew then go off duty to an unseen spot in the gate's room. Nobody uses the jetway's service stair.
// No cabin found (no A320 model at the jetway): the old SpawnArr walk out of the cab, unchanged.

#include "PaxFlow.h"
#include "ADPLog.h"
#include "People.h"
#include "PeopleLayers.h"
#include "StaffPeople.h"
#include "PaxAnimInstance.h"
#include "PaxNav.h"
#include "BabylonModel.h"
#include "A320Cabin.h"
#include "A320Parts.h"
#include "JetwayRigs.h"
#include "Sim/ADPSim.h"
#include "Sim/ADPSimData.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"

namespace PaxDeboardT
{
	// (a seat's order off: its row, then aisle seats before middle before window; 0 when it is not a numbered seat)
	int32 SeatRank(const FString& Seat)
	{
		if (Seat.Len() < 2 || !FChar::IsDigit(Seat[0])) return 0;
		const TCHAR Ch = FChar::ToUpper(Seat[Seat.Len() - 1]);
		const int32 Pos = (Ch == TEXT('C') || Ch == TEXT('D')) ? 0 : (Ch == TEXT('B') || Ch == TEXT('E')) ? 1 : 2;
		return FCString::Atoi(*Seat.LeftChop(1)) * 10 + Pos;
	}
	// (who goes in which turn: 0 passengers, 1 cabin crew, 2 first officer, 3 captain)
	int32 Tier(uint8 Crew) { return Crew == 3 ? 1 : Crew == 2 ? 2 : Crew == 1 ? 3 : 0; }
	const TCHAR* Role(uint8 Crew) { return Crew == 1 ? TEXT("captain") : Crew == 2 ? TEXT("first officer") : TEXT("cabin crew"); }
	// (the aisle's middle and its floor in aircraft root space, from the seats' own aisle points - as PaxCrew.cpp)
	bool AisleOf(float& OutX, FVector& OutA1, FVector& OutA29)
	{
		FVector R1;
		if (!ADPA320Cabin::SeatPoint(TEXT("1C"), TEXT("AisleStand"), OutA1) || !ADPA320Cabin::SeatPoint(TEXT("1D"), TEXT("AisleStand"), R1)
			|| !ADPA320Cabin::SeatPoint(TEXT("29C"), TEXT("AisleStand"), OutA29)) return false;
		OutX = (OutA1.X + R1.X) * 0.5f;
		return true;
	}
	constexpr float CockpitDoorS = 3.30f, LayoutS0 = 5.18f;
}

#pragma region Seat them
bool APaxFlow::DeboardCabin(int32 Ri)
{
	FRun& R = Runs[Ri];
	if (R.bDeTried && !R.bDeCab) return false;
	if (!R.bDeCab)
	{
		if (R.Jet == INDEX_NONE || R.Reg.IsEmpty() || R.Visible <= 0) { R.bDeTried = true; return false; }
		ABabylonModel* Pl = CabinPlane(R);
		if (!Pl)
		{
			const AJetwayRigs* J = AJetwayRigs::Get(GetWorld());
			if (J && J->State(R.Jet) == AJetwayRigs::EState::Docked)
			{
				R.CabLookT = -1.0; if (CabinPlane(R)) return true;   // (looked for once more, now: the cached look may be 2 s old)
				R.bDeTried = true;
				ADP_LOG(TEXT("PaxFlow: %s at gate %d - no A320 cabin at the jetway: its walkers come out of the cab as before"), *R.Label, R.Gate);
			}
			return false;
		}
		TArray<FString> Free; ADPA320Cabin::SeatNumbers(Free);
		Free.RemoveAll([](const FString& S) { return S.Len() < 2 || !FChar::IsDigit(S[0]); });
		if (Free.Num() < 2) { R.bDeTried = true; ADP_WARN(TEXT("PaxFlow: %s - the A320 cabin has no seat list: its walkers come out of the cab as before"), *R.Label); return false; }
		for (int32 k = Free.Num() - 1; k > 0; --k) Free.Swap(k, Rng.RandRange(0, k));
		Free.SetNum(FMath::Min(Free.Num(), R.Visible));
		R.CabSeats = Free; R.bDeCab = R.bDeTried = true;
		int32 Cabin = 4;
		if (const UADPSim* Sim = UADPSim::Get(this))
			if (const FADPAircraft* Ac = Sim->World.Aircraft.FindByPredicate([&](const FADPAircraft& X) { return X.Reg == R.Reg; }))
				if (Ac->TypeId.Contains(TEXT("319"))) Cabin = 3;
		R.CrewWant = 2 + Cabin; R.CrewMade = R.CrewAboard = 0; R.DeOff = R.DeStuck = 0; R.DeSince = RealT; R.CrewSince = RealT; R.DeNextT = 0.0; R.DeSaidT = RealT;
		R.CrewFace.Reset(); R.CrewLoad.Reset();
		ADP_LOG(TEXT("PaxFlow: %s at gate %d - %d walkers seated in the A320 cabin of %s, %d crew at their places; off front rows first once door L1 is open%s"),
			*R.Label, R.Gate, R.CabSeats.Num(), *R.Reg, R.CrewWant, R.Visible > R.CabSeats.Num() ? *FString::Printf(TEXT(" (%d more out of the cab after them)"), R.Visible - R.CabSeats.Num()) : TEXT(""));
		if (ADPA320::Now(Pl, ADPA320::PL1) > 0.05f) ADP_WARN(TEXT("PaxFlow: %s - door L1 of %s already open while its passengers are seated"), *R.Label, *R.Reg);
	}
	ABabylonModel* Pl = CabinPlane(R);
	if (!Pl || !Pl->GetModelRoot()) return true;   // (looked for again every 2 s; nobody made meanwhile)
	AADPPeople* People = AADPPeople::Get(GetWorld());
	if (!People) return true;
	// the passengers, one a frame at most (the faces loaded ahead: FaceReady)
	if (R.Spawned < R.CabSeats.Num())
	{
		if (SpawnGap > 0.f || !FaceReady()) return true;
		const FString Seat = R.CabSeats[R.Spawned];
		FVector As, Hp, Bk, Hd, Fl, Fr;
		if (!ADPA320Cabin::SeatPoint(Seat, TEXT("AisleStand"), As) || !ADPA320Cabin::SeatPoint(Seat, TEXT("Hips"), Hp) || !ADPA320Cabin::SeatPoint(Seat, TEXT("Back"), Bk))
		{
			ADP_WARN(TEXT("PaxFlow: %s - seat %s has no IK points: dropped from the cabin"), *R.Label, *Seat);
			R.CabSeats.RemoveAt(R.Spawned); return true;
		}
		const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
		const FVector Sf = FVector(Hp - Bk).GetSafeNormal2D();
		const FVector StandW = Rt.TransformPosition(FVector(Hp.X, Hp.Y, As.Z) + Sf * 34.f);   // (where boarding's walk ends in front of the seat)
		const FVector SfW = Rt.TransformVectorNoScale(Sf);
		++R.Spawned; SpawnGap = 0.25f;
		const int32 i = NewPx(); FPx& P = Pax[i];
		P.Run = Ri; P.bArr = true; P.Id = FString::Printf(TEXT("%s-%02d"), *R.Label, R.Spawned);
		P.bArrBag = (R.Spawned - 1) % 5 != 4;
		AActor* A = Body(StandW, SfW.Rotation().Yaw, P);
		if (!A) { P.St = EPx::Gone; FreePx.Add(i); ++R.DeOff; ADP_WARN(TEXT("PaxFlow: %s - no body for seat %s: counted off"), *R.Label, *Seat); return true; }
		A->SetActorLocationAndRotation(StandW, FRotator(0.f, SfW.Rotation().Yaw - 90.f, 0.f));
		FVector HpW, BkW;
		const float FloorW = Rt.TransformPosition(As).Z;
		if (!ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("Hips"), HpW) || !ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("Back"), BkW) || !ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("Head"), Hd)
			|| !ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("FootL"), Fl) || !ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("FootR"), Fr) || !People->SitInCabin(A, HpW, BkW, Hd, Fl, Fr, FloorW))
		{
			ADP_WARN(TEXT("PaxFlow: %s - the sitting step would not take %s in %s: counted off"), *R.Label, *P.Id, *Seat);
			Finish(i, TEXT("could not be seated in the arriving cabin")); ++R.DeOff; return true;
		}
		A->AttachToComponent(Pl->GetModelRoot(), FAttachmentTransformRules::KeepWorldTransform);
		P.CabSeat = Seat; P.CabPh = 10; P.CabPlane = Pl; P.CabS = Hp.Y; P.CabT = 0.f; P.St = EPx::Jetway; P.Do = EDo::None; P.Speed = 0.f;
		P.Stage = FString::Printf(TEXT("seated in %s of the arriving aircraft, waiting to get off"), *Seat);
		if (R.Spawned <= 3 || R.bTest) ADP_LOG(TEXT("PaxFlow: %s (%s) seated in %s of %s before the door opens"), *P.Id, *P.Name, *Seat, *R.Reg);
		if (R.Spawned == R.CabSeats.Num()) ADP_LOG(TEXT("PaxFlow: %s - all %d walkers seated in %s"), *R.Label, R.Spawned, *R.Reg);
		return true;
	}
	// then the crew (their faces from the crew's own roles, loaded ahead)
	if (R.CrewMade >= R.CrewWant) return true;
	if (R.CrewFace.Num() < R.CrewWant)
	{
		R.CrewFace.Reset(); TArray<FSoftObjectPath> Load;
		// (C4d: the crew of a duty day who flew this aircraft out come back on it - the same people)
		FADPCrewDuty* Dd = R.DutyId.IsEmpty() ? DutyForArr(R) : DutyFind(R.DutyId);
		if (Dd && R.DutyId.IsEmpty())
		{
			R.DutyId = Dd->Id; R.DutyLeg = Dd->Leg; Dd->Where = TEXT("back");
			if (Dd->LegState.IsValidIndex(Dd->Leg)) Dd->LegState[Dd->Leg] = 2;
			ADP_LOG(TEXT("PaxFlow: %s brings duty day %s's crew back from flight %d of %d"), *R.Label, *Dd->Id, Dd->Leg + 1, Dd->Legs.Num());
			if (Dd->Faces.Num() != R.CrewWant) ADP_WARN(TEXT("PaxFlow: %s - duty day %s has %d crew, the arrival %d: the others are new faces"), *R.Label, *Dd->Id, Dd->Faces.Num(), R.CrewWant);
		}
		for (int32 k = 0; k < R.CrewWant; ++k)
		{
			FString F;
			if (Dd && Dd->Faces.IsValidIndex(k)) F = Dd->Faces[k];
			else for (int32 t = 0; t < 10; ++t) { F = People->PickRole(k < 2 ? TEXT("pilot") : TEXT("cabin")); if (!R.CrewFace.Contains(F)) break; }
			R.CrewFace.Add(F); Load.Append(ADPLayers::Paths(F));
		}
		if (Load.Num()) R.CrewLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(Load);
	}
	if (R.CrewLoad.IsValid() && !R.CrewLoad->HasLoadCompleted())
	{
		if (RealT - R.CrewSince > 120.0) { ADP_WARN(TEXT("PaxFlow: %s - its crew's bodies still loading after 120 s: no crew aboard"), *R.Label); R.CrewWant = R.CrewMade; }
		return true;
	}
	if (SpawnGap > 0.f) return true;
	const int32 k = R.CrewMade;
	const uint8 Cr = k == 0 ? 1 : k == 1 ? 2 : 3;
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	const TCHAR* Seat = Cr == 1 ? TEXT("CPT") : Cr == 2 ? TEXT("FO") : nullptr;
	FVector As, Hp, Bk; bool bSit = false;
	if (Seat && ADPA320Cabin::SeatPoint(Seat, TEXT("Hips"), Hp) && ADPA320Cabin::SeatPoint(Seat, TEXT("Back"), Bk) && ADPA320Cabin::SeatPoint(Seat, TEXT("Step"), As)) bSit = true;
	FVector At, Face(0, -1, 0);
	if (bSit) { const FVector Sf = FVector(Hp - Bk).GetSafeNormal2D(); At = FVector(Hp.X, Hp.Y, As.Z) + Sf * 34.f; Face = Sf; }
	else if (!CrewPlaceRoot(k, At, Face)) { ADP_WARN(TEXT("PaxFlow: %s - no crew places in the cabin: no crew aboard"), *R.Label); R.CrewWant = R.CrewMade; return true; }
	const FVector AtW = Rt.TransformPosition(At), FaceW = Rt.TransformVectorNoScale(Face);
	++R.CrewMade; SpawnGap = 0.25f;
	AActor* A = People->Spawn(R.CrewFace[k], AtW, FaceW.Rotation().Yaw - 90.f);
	if (!A) { ADP_WARN(TEXT("PaxFlow: %s - %s's body could not be made: one crew fewer"), *R.Label, *R.CrewFace[k]); ++R.CrewAboard; return true; }
	A->SetActorLocationAndRotation(AtW, FRotator(0.f, FaceW.Rotation().Yaw - 90.f, 0.f));
	const int32 i = NewPx(); FPx& P = Pax[i];
	P.Run = Ri; P.bArr = true; P.Crew = Cr; P.CrewK = k;
	P.Id = k == 0 ? FString::Printf(TEXT("%s-CPT"), *R.Label) : k == 1 ? FString::Printf(TEXT("%s-FO"), *R.Label) : FString::Printf(TEXT("%s-CC%d"), *R.Label, k - 1);
	P.Name = R.CrewFace[k]; P.A = A;
	if (AADPPeople::FWho* Wh = People->Find(A)) { P.Body = Wh->Body; P.bFemale = Wh->bFemale; }
	UPaxAnimInstance::Install(P.Body.Get());
	TArray<USkeletalMeshComponent*> Sk; A->GetComponents<USkeletalMeshComponent>(Sk);
	for (USkeletalMeshComponent* S : Sk) { S->bEnableUpdateRateOptimizations = true; S->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered; }
	PaxNav::NoNav(A);
	P.Holder = NewObject<USceneComponent>(this); P.Holder->RegisterComponent(); Holders.Add(P.Holder);
	P.Pace = 132.f; P.Jit = FVector2D::ZeroVector; P.Order = Frame;
	if (bSit)
	{
		FVector HpW, BkW, Hd, Fl, Fr;
		if (ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("Hips"), HpW) && ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("Back"), BkW) && ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("Head"), Hd)
			&& ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("FootL"), Fl) && ADPA320Cabin::SeatPointWorld(Pl, Seat, TEXT("FootR"), Fr)
			&& People->SitInCabin(A, HpW, BkW, Hd, Fl, Fr, AtW.Z))
			P.CabSeat = Seat;
		else ADP_WARN(TEXT("PaxFlow: %s - %s would not sit in the %s seat: stands there"), *R.Label, *P.Id, Seat);
	}
	A->AttachToComponent(Pl->GetModelRoot(), FAttachmentTransformRules::KeepWorldTransform);
	P.CabPh = 10; P.CabPlane = Pl; P.CabS = At.Y; P.CabT = 0.f; P.St = EPx::Jetway; P.Do = EDo::None; P.Speed = 0.f;
	P.Stage = FString::Printf(TEXT("flight crew (%s) - at their place in the arriving aircraft"), PaxDeboardT::Role(Cr));
	ADP_LOG(TEXT("PaxFlow: %s (%s, %s) %s in %s (%d of %d crew)"), *P.Id, PaxDeboardT::Role(Cr), *P.Name, P.CabSeat.IsEmpty() ? TEXT("stands at their place") : *FString::Printf(TEXT("sits in the %s seat"), *P.CabSeat), *R.Reg, R.CrewMade, R.CrewWant);
	return true;
}
#pragma endregion

#pragma region Release
void APaxFlow::DeboardRelease(int32 Ri, ABabylonModel* Pl)
{
	FRun& R = Runs[Ri];
	const double Now = RealT;
	// all seated and the crew in place, the jetway docked, door L1 open
	FString Why;
	if (R.Spawned < R.CabSeats.Num() || R.CrewMade < R.CrewWant) Why = TEXT("its people still being seated");
	else CabinGate(R, Pl, Why);
	if (!Why.IsEmpty())
	{
		if (Now - R.DeSaidT > 30.0) { R.DeSaidT = Now; ADP_LOG(TEXT("PaxFlow: %s at gate %d - nobody off yet: %s"), *R.Label, R.Gate, *Why); }
		return;
	}
	if (Now < R.DeNextT) return;
	// who is still in the cabin, by turn
	int32 InTier[4] = {0, 0, 0, 0}; int32 Best = INDEX_NONE, BestRank = MAX_int32;
	for (int32 k = 0; k < Pax.Num(); ++k)
	{
		const FPx& O = Pax[k];
		if (O.Run != Ri || !O.bArr || O.St == EPx::Gone || O.CabPh < 10 || !O.A.IsValid()) continue;
		++InTier[PaxDeboardT::Tier(O.Crew)];
		if (O.CabPh != 10) continue;
		const int32 Rank = PaxDeboardT::Tier(O.Crew) * 100000 + (O.Crew ? O.CrewK : PaxDeboardT::SeatRank(O.CabSeat));
		if (Rank < BestRank) { BestRank = Rank; Best = k; }
	}
	// (the walkers with no seat: out of the cab as before, after the cabin's passengers and before the crew)
	if (!InTier[0] && R.Spawned < R.Visible)
	{
		if (SpawnGap > 0.f || !FaceReady()) return;
		FVector Mid, Front; AJetwayRigs* Jr = AJetwayRigs::Get(GetWorld());
		if (Jr && R.Jet != INDEX_NONE && Jr->CabView(R.Jet, Mid, Front))
		{
			const FVector Dp = Mid + Front.GetSafeNormal2D() * 55.f;
			for (const FPx& O : Pax) if (const AActor* Oa = O.A.Get()) if (O.St != EPx::Gone && FVector::Dist2D(Oa->GetActorLocation(), Dp) < 100.f) return;
		}
		SpawnArr(Ri); ++R.DeOff;   // (counted off as they come out of the cab)
		R.DeNextT = Now + 3.0; SpawnGap = 0.5f;
		return;
	}
	if (Best == INDEX_NONE) return;
	FPx& P = Pax[Best];
	const int32 T = PaxDeboardT::Tier(P.Crew);
	for (int32 t = 0; t < T; ++t) if (InTier[t]) return;   // (the turn before theirs still aboard)
	if (T >= 1 && R.Spawned < R.Visible) return;   // (the crew after every walker, the ones with no seat too)
	// the aisle beside their row free: nobody standing or walking within 1.1 m of where they step out
	float AisleY = P.CabS;
	FVector As;
	if (!P.Crew && ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("AisleStand"), As)) AisleY = As.Y;
	for (const FPx& O : Pax)
		if (&O != &P && O.bArr && O.St != EPx::Gone && (O.CabPh == 11 || O.CabPh == 12) && O.CabPlane == P.CabPlane && FMath::Abs(O.CabS - AisleY) < 110.f)
			return;
	AActor* A = P.A.Get();
	P.CabOrd = ++CabOrdN; P.CabT = 0.f; P.CabHold = 0.f; P.CabSaid = 30.f; P.Speed = 0.f;
	AADPPeople* People = AADPPeople::Get(GetWorld());
	if (!P.CabSeat.IsEmpty() && People) { People->StandFrom(A); P.CabPh = 11; }
	else if (!DeboardWay(Best)) { P.CabPh = 13; StartFade(P, A); ++R.DeStuck; ADP_WARN(TEXT("PaxFlow: %s - no way to the door in the cabin of %s: faded"), *P.Id, *R.Reg); }
	P.Stage = P.Crew ? FString::Printf(TEXT("flight crew (%s) - getting off the aircraft"), PaxDeboardT::Role(P.Crew)) : FString::Printf(TEXT("standing up from %s, getting off"), *P.CabSeat);
	R.DeNextT = Now + (P.Crew ? 1.5 : 0.6);
	if (P.CabOrd % 20 == 1 || P.Crew || R.bTest) ADP_LOG(TEXT("PaxFlow: %s stands to get off %s (%s)"), *P.Id, *R.Reg, P.Crew ? PaxDeboardT::Role(P.Crew) : *P.CabSeat);
}
#pragma endregion

#pragma region Walk out
bool APaxFlow::DeboardWay(int32 i)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	ABabylonModel* Pl = P.CabPlane.Get();
	const int32 Gi = GateRoom(R.Gate);
	if (!A || !Pl || !Pl->GetModelRoot() || !Gates.IsValidIndex(Gi)) return false;
	float Ax; FVector A1, A29;
	if (!PaxDeboardT::AisleOf(Ax, A1, A29)) return false;
	auto FloorAt = [&](float Y) { return FMath::Lerp(A1.Z, A29.Z, (Y - A1.Y) / FMath::Max(1.f, A29.Y - A1.Y)); };
	auto Pt = [&](float X, float Y) { return FVector(X, Y, FloorAt(Y)); };
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	FVector DoorW, Mid, Ro;
	ArrCab(R, Gates[Gi], DoorW, Mid, Ro);
	const FVector Door = Rt.InverseTransformPosition(DoorW);
	const FVector Here = Rt.InverseTransformPosition(A->GetActorLocation());
	P.CabWay.Reset(); P.CabWi = 0;
	FVector As, Sp;
	if (!P.Crew && ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("AisleStand"), As) && ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("Step"), Sp))
	{
		// (out of the row the way they came in: the step, the row's aisle point, along the aisle to the door's line)
		P.CabWay.Add(Sp); P.CabWay.Add(As); P.CabWay.Add(FVector(As.X, Door.Y, FloorAt(Door.Y)));
		// (past the ones still seated nearer the window in the same row side - none should be; boarding's way if so)
		const FString Mine = P.CabSeat.LeftChop(1) + (FChar::ToUpper(P.CabSeat[P.CabSeat.Len() - 1]) <= TEXT('C') ? TEXT("L") : TEXT("R"));
		int32 Past = 0;
		if (UPrimitiveComponent* Rp = Cast<UPrimitiveComponent>(A->GetRootComponent()))
			for (const FPx& O : Pax)
				if (&O != &P && O.CabPh == 10 && O.CabPlane == P.CabPlane && O.CabSeat.Len() >= 2 && FChar::IsDigit(O.CabSeat[0])
					&& O.CabSeat.LeftChop(1) + (FChar::ToUpper(O.CabSeat[O.CabSeat.Len() - 1]) <= TEXT('C') ? TEXT("L") : TEXT("R")) == Mine)
					if (AActor* Oa = O.A.Get()) { Rp->IgnoreActorWhenMoving(Oa, true); ++Past; }
		if (Past) ADP_LOG(TEXT("PaxFlow: %s steps past %d still seated in row side %s to get off"), *P.Id, Past, *Mine);
	}
	else if (P.Crew == 1 || P.Crew == 2)
	{
		// (the pilots: out of the cockpit seat, through the cockpit door, aft along the aisle to the door's line)
		if (!P.CabSeat.IsEmpty() && ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("Step"), Sp)) P.CabWay.Add(Sp);
		P.CabWay.Add(Pt(Ax, (PaxDeboardT::CockpitDoorS - PaxDeboardT::LayoutS0) * 100.f));
		P.CabWay.Add(Pt(Ax, Door.Y));
	}
	else
	{
		// (the cabin crew: from their place onto the aisle, along it to the door's line)
		if (FMath::Abs(Here.X - Ax) > 20.f) P.CabWay.Add(Pt(Ax, Here.Y));
		P.CabWay.Add(Pt(Ax, Door.Y));
	}
	P.CabWay.Add(Door);
	P.CabPh = 12; P.CabT = 0.f; P.CabHold = 0.f; P.CabSaid = 30.f; P.St = EPx::Jetway;
	return true;
}

void APaxFlow::StepDeboard(int32 i, float Dt)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	if (!A) return;
	ABabylonModel* Pl = P.CabPlane.Get();
	auto Off = [&]() { if (P.Crew) ++R.CrewAboard; else ++R.DeOff; };
	auto Fade = [&](const TCHAR* Why)
	{
		ADP_WARN(TEXT("PaxFlow: %s STUCK getting off %s (%s) - faded and counted off"), *P.Id, *R.Reg, Why);
		P.CabPh = 13; ++R.DeStuck; StartFade(P, A);
	};
	if (P.CabPh == 13)
	{
		if (P.FadeT >= 0.f && StepFade(P, A, Dt)) { Off(); P.CabPh = -1; Finish(i, TEXT("faded in the arriving cabin")); }
		return;
	}
	if (P.CabPh == 10) { if (P.CabSeat.IsEmpty()) Anim(P); return; }   // (seated: the sitting step has them; the crew standing at their place)
	if (!Pl || !Pl->GetModelRoot()) { Fade(TEXT("the aircraft is gone")); return; }
	P.CabT += Dt;
	if (P.CabPh == 11)
	{
		// standing up: once on their feet (the sitting step lets go of them at the spot they sat down from)
		AADPPeople* People = AADPPeople::Get(GetWorld());
		if (People && People->IsHeld(A) && P.CabT < 20.f) return;
		A->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		if (!DeboardWay(i)) Fade(TEXT("no way to the door"));
		return;
	}
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	const FVector L = A->GetActorLocation();
	P.CabS = Rt.InverseTransformPosition(L).Y;
	auto Turn = [&](const FVector& Dir, float Rate) { if (!Dir.IsNearlyZero()) A->SetActorRotation(FMath::RInterpTo(A->GetActorRotation(), FRotator(0.f, Dir.Rotation().Yaw - 90.f, 0.f), Dt, Rate)); };
	const bool bRow = !P.Crew && P.CabWi < 2;   // (still stepping out of their row)
	float Want = bRow ? 45.f : 95.f;
	// the one aisle queue, as boarding: never past nor into whoever got up before them while that one is still in the cabin
	const AActor* By = nullptr; FString ById;
	const float DoorY = P.CabWay.Last().Y;
	const float Fwd = DoorY < P.CabS ? -1.f : 1.f;
	if (!bRow)
		for (const FPx& O : Pax)
			if (&O != &P && O.bArr && O.CabPh == 12 && O.FadeT < 0.f && O.CabPlane == P.CabPlane && O.CabOrd < P.CabOrd)
			{
				const float Gap = (O.CabS - P.CabS) * Fwd;
				if (Gap < -40.f) continue;
				if (Gap < 80.f) { By = O.A.Get(); ById = O.Id; break; }
				Want = FMath::Min(Want, FMath::Max(0.f, O.Speed + (Gap - 100.f) * 1.2f));
			}
	// (the last step, onto the door's spot: only when nobody stands within 95 cm of it - the one before is on into the jetway)
	if (!By && P.CabWi == P.CabWay.Num() - 1)
	{
		const FVector DoorW = Rt.TransformPosition(P.CabWay.Last());
		for (const FPx& O : Pax)
			if (&O != &P && O.St != EPx::Gone && O.CabPh != 10 && O.CabPh != 11)
				if (const AActor* Oa = O.A.Get()) if (FVector::Dist2D(Oa->GetActorLocation(), DoorW) < 95.f) { By = Oa; ById = O.Id; break; }
	}
	if (By)
	{
		P.Speed = FMath::FInterpTo(P.Speed, 0.f, Dt, 6.f); Anim(P);
		P.CabHold += Dt;
		if (P.CabHold >= P.CabSaid) { P.CabSaid += 30.f; ADP_LOG(TEXT("PaxFlow: %s waits %.0f s in the aisle of %s behind %s to get off"), *P.Id, P.CabHold, *R.Reg, *ById); }
		if (P.CabHold > 180.f) Fade(*FString::Printf(TEXT("held 180 s behind %s"), *ById));
		return;
	}
	P.CabHold = 0.f; P.CabSaid = 30.f;
	const FVector To = Rt.TransformPosition(P.CabWay[P.CabWi]);
	const FVector D = To - L; const float Dist = D.Size();
	P.Speed = FMath::Min(FMath::FInterpTo(P.Speed, Want, Dt, 4.f), Want);
	const float Stride = FMath::Min(FMath::Max(P.Speed, 20.f), Want) * Dt;
	A->SetActorLocation(Dist > Stride ? L + D / Dist * Stride : To);
	Turn(D.GetSafeNormal2D(), bRow ? 5.f : 3.f);
	Anim(P);
	if (P.CabT > 240.f) { Fade(TEXT("not at the door in 240 s")); return; }
	if (Dist > Stride + 0.5f) return;
	if (P.CabWi == 1 && !P.Crew)
		if (UPrimitiveComponent* Rp = Cast<UPrimitiveComponent>(A->GetRootComponent())) Rp->ClearMoveIgnoreActors();   // (in the aisle: the ones passed solid again)
	if (P.CabWi < P.CabWay.Num() - 1) { ++P.CabWi; return; }
	DeboardOut(i);
}

void APaxFlow::DeboardOut(int32 i)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	const int32 Gi = GateRoom(R.Gate);
	if (UPrimitiveComponent* Rp = A ? Cast<UPrimitiveComponent>(A->GetRootComponent()) : nullptr) Rp->ClearMoveIgnoreActors();
	if (!A || !Gates.IsValidIndex(Gi)) { P.CabPh = 13; ++R.DeStuck; if (A) StartFade(P, A); return; }
	const FGate& G = Gates[Gi];
	FVector At, Mid, Ro;
	ArrCab(R, G, At, Mid, Ro);
	ArrWay(P, R, G, Mid, Ro);
	P.CabPh = -1; P.St = EPx::Walk; P.CabSeat.Reset(); P.CabWay.Reset();
	if (P.Crew) { ++R.CrewAboard; P.Stage = FString::Printf(TEXT("flight crew (%s) - off the aircraft, along the jetway"), PaxDeboardT::Role(P.Crew)); }
	else { ++R.DeOff; P.Stage = TEXT("off the aircraft, along the jetway"); }
	if (P.Crew || R.DeOff <= 3 || R.DeOff % 20 == 0 || R.bTest)
		ADP_LOG(TEXT("PaxFlow: %s off %s at its door into the jetway of gate %d (%d of %d walkers off, %d of %d crew)"), *P.Id, *R.Reg, R.Gate, R.DeOff, R.Visible, R.CrewAboard, R.CrewWant);
	if (!P.Crew && R.DeOff == R.Visible) ADP_LOG(TEXT("PaxFlow: %s - LAST PASSENGER OFF at gate %d, %.1f min after the first stood (%d faded stuck)"), *R.Label, R.Gate, (RealT - R.DeSince) / 60.0, R.DeStuck);
	if (P.Crew == 1) ADP_LOG(TEXT("PaxFlow: %s - the captain is off: %s empty"), *R.Label, *R.Reg);
}

void APaxFlow::CrewOffDuty(int32 i)
{
	// an arrival's crew member through the gate's door (or a cancelled flight's): off duty on foot along the walk to the F2 staff
	// lobby door, where StaffPeople takes them down through the crew section to their locker and out by the staff entrance (C4c)
	FPx& P = Pax[i]; FRun& R = Runs[P.Run];
	const UStaffPeople* Sp = UStaffPeople::Get(GetWorld());
	AActor* A = P.A.Get();
	if (!A || !Sp || !Sp->FlightRoute())
	{
		ADP_WARN(TEXT("PaxFlow: %s off duty - %s: the old way, out of gate %d's room"), *P.Id, !A ? TEXT("no body") : !Sp ? TEXT("no StaffPeople") : TEXT("the plan has no crew section"), R.Gate);
		CrewOffGate(i); return;
	}
	const FVector To = UStaffPeople::FlightDoor();
	P.Way.Reset(); P.Wi = 0; P.PauseT = 0.f; P.TunA = P.TunB = 0;
	FWp W; W.P = To; P.Way.Add(W);   // (bNav false: Follow makes it a walking-map path)
	P.Do = EDo::CrewHome; P.St = EPx::Walk;
	P.Stage = FString::Printf(TEXT("flight crew (%s) - off duty, to the crew section"), PaxDeboardT::Role(P.Crew));
	ADP_LOG(TEXT("PaxFlow: %s (%s) off duty at gate %d - walks %.0f m through the passenger areas (the walking map, no staff-only rooms) to the F2 staff lobby door"), *P.Id, PaxDeboardT::Role(P.Crew), R.Gate, FVector::Dist2D(A->GetActorLocation(), To) / 100.f);
}

void APaxFlow::CrewHomeIn(int32 i)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run];
	UStaffPeople* Sp = UStaffPeople::Get(GetWorld());
	AActor* A = P.A.Get();
	const TCHAR* CrewRole = P.Crew == 1 ? TEXT("captain") : P.Crew == 2 ? TEXT("fo") : TEXT("fa");
	// (C4d: a duty day's crew - to the crew lounge when another flight of the day is still to come, else to their own locker and home)
	FADPCrewDuty* D = DutyFind(R.DutyId);
	const int32 K = P.CrewK;
	FString Locker;
	if (A && Sp && D && D->Faces.IsValidIndex(K) && D->Faces[K] == P.Name)
	{
		const int32 Nx = DutyNext(*D, R.DutyLeg);
		if (Nx != INDEX_NONE)
		{
			if (Sp->FlightRest(A, D->Id + (P.Crew <= 2 ? TEXT("/crew-pilots") : TEXT("/crew-cabin")), P.Name, CrewRole, P.bFemale, K))
			{
				ADP_LOG(TEXT("PaxFlow: %s (%s) handed to the crew section at the F2 staff lobby door - same body, down to the crew lounge until flight %d of duty day %s"), *P.Id, PaxDeboardT::Role(P.Crew), Nx + 1, *D->Id);
				Finish(i, TEXT("(flight crew) into the crew lounge"), true);
				return;
			}
			ADP_WARN(TEXT("PaxFlow: %s - no place in the crew lounge: off duty early, home (duty day %s)"), *P.Id, *D->Id);
		}
		else if (D->Where != TEXT("done")) { D->Where = TEXT("done"); ADP_LOG(TEXT("PaxFlow: duty day %s is over - its crew change back into civilian clothes and go home"), *D->Id); }
		if (D->Lockers.IsValidIndex(K)) Locker = D->Lockers[K];
	}
	else if (!R.DutyId.IsEmpty()) ADP_WARN(TEXT("PaxFlow: %s - not one of duty day %s's crew (or it is gone): straight home"), *P.Id, *R.DutyId);
	if (A && Sp && Sp->FlightHome(A, P.Id, P.Name, CrewRole, P.bFemale, Locker))
	{
		ADP_LOG(TEXT("PaxFlow: %s (%s) handed to the crew section at the F2 staff lobby door - same body, on to the locker and the staff entrance"), *P.Id, PaxDeboardT::Role(P.Crew));
		Finish(i, TEXT("(flight crew) into the crew section"), true);
		return;
	}
	ADP_WARN(TEXT("PaxFlow: %s - the crew section could not take them at the F2 staff lobby door (%s): the old way, out of gate %d's room"), *P.Id, !A ? TEXT("no body") : !Sp ? TEXT("no StaffPeople") : TEXT("no route or locker, see StaffPeople"), R.Gate);
	CrewOffGate(i);
}

void APaxFlow::CrewOffGate(int32 i)
{
	// the old way: an arrival's crew member through the gate's door, off duty, to an unseen spot in the gate's room, then gone
	FPx& P = Pax[i]; FRun& R = Runs[P.Run];
	const int32 Gi = GateRoom(R.Gate);
	FVector Spot;
	if (!Gates.IsValidIndex(Gi)) { Finish(i, TEXT("(flight crew) off duty")); return; }
	const FGate& G = Gates[Gi];
	const FVector Near = PW(G.Jw.X, G.bF2 ? F2Y : 0.f, G.Jw.Y - 4.f);
	if (!AgentSpot(G, Near, 900.f, Spot) && !AgentSpot(G, Near, 400.f, Spot)) { ADP_LOG(TEXT("PaxFlow: %s off duty at gate %d (no unseen spot - gone at the door)"), *P.Id, R.Gate); Finish(i, TEXT("(flight crew) off duty")); return; }
	P.Way.Reset(); P.Wi = 0; P.PauseT = 0.f; P.TunA = P.TunB = 0;
	FWp W; W.P = Spot; P.Way.Add(W);   // (bNav false: Follow makes it a walking-map path)
	P.Do = EDo::CrewOff; P.St = EPx::Walk;
	P.Stage = FString::Printf(TEXT("flight crew (%s) - off duty, out of the gate's room"), PaxDeboardT::Role(P.Crew));
	ADP_LOG(TEXT("PaxFlow: %s (%s) off duty, walks to a spot %.0f m from gate %d's door"), *P.Id, PaxDeboardT::Role(P.Crew), FVector::Dist2D(Spot, Near) / 100.f, R.Gate);
}
#pragma endregion
