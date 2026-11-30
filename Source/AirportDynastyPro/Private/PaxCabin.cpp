// Boarding into the A320's cabin (owner, 2026-11-30): in career mode a departing walker has a seat number from the start
// (CabinSeats - letters A-F, rows from Data/a320-cabin.json, never two on one seat). Through a docked jetway and the open
// L1 door they walk on into the aircraft (no fade): to the aisle, along the one aisle queue to their row (behind whoever
// stows ahead), a pause to stow, a step into the row and down into their seat with the sitting IK step on the seat's own
// points (AADPPeople::SitInCabin; A320Cabin.h). Sat, they are counted aboard (BoardingDone) and stay as posed people
// attached to the aircraft; at pushback they go onto the moving model, and are removed once it is far off (unseen,
// inside the fuselage). Aircraft without the cabin keep the fade in the cab's doorway.
// Each row side ("12L": A-C, "12R": D-F) is given to one walker only, so nobody ever climbs over a seated passenger;
// a flight with more walkers than row sides gives the rest no seat (they fade, as before). The data has no groups, so
// families are not seated together yet.

#include "PaxFlow.h"
#include "Components/PrimitiveComponent.h"
#include "ADPLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "People.h"
#include "JetwayRigs.h"
#include "BabylonModel.h"
#include "A320Cabin.h"
#include "A320Parts.h"

#pragma region Seats
void APaxFlow::CabinSeats(FRun& R)
{
	R.CabSeats.Reset();
	if (R.bArr) return;
	TArray<FString> Numbers; ADPA320Cabin::SeatNumbers(Numbers);
	TMap<FString, TArray<FString>> BySide;
	for (const FString& Sn : Numbers)
	{
		if (Sn.Len() < 2) continue;
		const TCHAR Lt = FChar::ToUpper(Sn[Sn.Len() - 1]);
		BySide.FindOrAdd(Sn.LeftChop(1) + (Lt <= TEXT('C') ? TEXT("L") : TEXT("R"))).Add(Sn);
	}
	// (owner 11-30: real seating - any free seat, so rows fill up and a later passenger may have to get past one already
	//  sitting nearer the aisle: they step past them (no collision with the seated one while passing - it comes back once
	//  they sit), one at a time per row side, whoever came first always first)
	TArray<FString> All = Numbers.FilterByPredicate([](const FString& Sn) { return Sn.Len() >= 2; });
	for (int32 k = All.Num() - 1; k > 0; --k) All.Swap(k, Rng.RandRange(0, k));
	int32 Given = 0;
	for (int32 w = 0; w < R.Visible; ++w)
	{
		if (!All.IsValidIndex(w)) { R.CabSeats.Add(FString()); continue; }
		R.CabSeats.Add(All[w]); ++Given;
	}
	if (Numbers.Num()) ADP_LOG(TEXT("PaxFlow: %s - %d of %d walkers given an A320 seat (any free seat; past the seated ones in their row)%s"), *R.Label, Given, R.Visible,
		Given < R.Visible ? TEXT(", the rest fade in the doorway") : TEXT(""));
}
#pragma endregion

#pragma region Aircraft
ABabylonModel* APaxFlow::CabinBusiest(int32& Seated, int32 OnlyGate) const
{
	ABabylonModel* Best = nullptr; Seated = 0;
	for (const FRun& R : Runs) if (!R.bArr && R.CabPlane.IsValid() && (OnlyGate <= 0 || R.Gate == OnlyGate) && R.Aboard > Seated) { Seated = R.Aboard; Best = R.CabPlane.Get(); }
	return Best;
}

ABabylonModel* APaxFlow::CabinPlane(FRun& R)
{
	// (the flight's own aircraft with a cabin, within 40 m of its jetway's door point - looked for every 2 s, not each frame)
	if (R.Reg.IsEmpty() || R.Jet == INDEX_NONE) return nullptr;   // (arrivals too: their walkers get off it - PaxDeboard.cpp)
	if (RealT < R.CabLookT) return R.CabPlane.Get();
	R.CabLookT = RealT + 2.0; R.CabPlane = nullptr;
	const AJetwayRigs* J = AJetwayRigs::Get(GetWorld());
	FVector Ro, Dr; if (!J || !J->Frame(R.Jet, Ro, Dr)) return nullptr;
	const FName Sim(*(TEXT("SIM/") + R.Reg)), Mov(*(TEXT("MOVE/") + R.Reg));
	for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It)
		if ((It->Tags.Contains(Sim) || It->Tags.Contains(Mov)) && It->Cabin && It->GetModelRoot() && FVector::Dist2D(It->GetActorLocation(), Dr) < 4000.f) { R.CabPlane = *It; break; }
	return R.CabPlane.Get();
}

bool APaxFlow::CabinGate(const FRun& R, ABabylonModel* Pl, FString& Why) const
{
	// (owner 2026-11-30: into the cabin only through a jetway docked at it, and with its L1 door open)
	const AJetwayRigs* J = AJetwayRigs::Get(GetWorld());
	if (!J || R.Jet == INDEX_NONE || J->State(R.Jet) != AJetwayRigs::EState::Docked) { Why = TEXT("the jetway is not docked at the aircraft"); return false; }
	const float K = ADPA320::Now(Pl, ADPA320::PL1);
	if (K < 0.95f) { Why = FString::Printf(TEXT("door L1 is not open (%.0f %%)"), K * 100.f); return false; }
	return true;
}
#pragma endregion

#pragma region Walk
bool APaxFlow::EnterCabin(int32 i)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	ABabylonModel* Pl = CabinPlane(R);
	FVector As, Sp, Hp, Bk;
	if (!A || !Pl || P.CabSeat.IsEmpty() || !ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("AisleStand"), As) || !ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("Step"), Sp)
		|| !ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("Hips"), Hp) || !ADPA320Cabin::SeatPoint(P.CabSeat, TEXT("Back"), Bk)) return false;
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	const FVector Here = Rt.InverseTransformPosition(A->GetActorLocation());
	const FVector Sf = FVector(Hp - Bk).GetSafeNormal2D();
	// (root space: the door's own spot on the aisle line, the row's aisle point, the step into the row, and where SitPose stands them)
	P.CabWay.Reset();
	P.CabWay.Add(FVector(As.X, Here.Y, As.Z));
	P.CabWay.Add(As);
	P.CabWay.Add(Sp);
	P.CabWay.Add(FVector(Hp.X, Hp.Y, As.Z) + Sf * 34.f);
	P.CabWi = 0; P.CabPh = 0; P.CabT = 0.f; P.CabHold = 0.f; P.CabSaid = 30.f; P.CabOrd = ++CabOrdN; P.CabPlane = Pl; P.CabS = Here.Y;
	P.CabStow = Rng.FRandRange(2.5f, 5.f);
	P.Stage = FString::Printf(TEXT("boarding - in the aircraft, to seat %s"), *P.CabSeat);
	// (once each: the legs looked along at knee height for anything in the way - seats, galley, a door; a fault if so)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(PaxCabinLegs), false, A);
		for (const FPx& O : Pax) if (AActor* Oa = O.A.Get()) Q.AddIgnoredActor(Oa);
		FVector From = A->GetActorLocation();
		for (int32 k = 0; k < P.CabWay.Num(); ++k)
		{
			const FVector To = Rt.TransformPosition(P.CabWay[k]); FHitResult H;
			if (k < 3 && GetWorld()->LineTraceSingleByChannel(H, From + FVector(0, 0, 50.f), To + FVector(0, 0, 50.f), ECC_Visibility, Q))
				ADP_WARN(TEXT("PaxFlow: %s - the way to seat %s of %s is blocked on leg %d by %s"), *P.Id, *P.CabSeat, *R.Reg, k, H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("something"));
			From = To;
		}
	}
	return true;
}

void APaxFlow::StepCabin(int32 i, float Dt)
{
	FPx& P = Pax[i]; FRun& R = Runs[P.Run]; AActor* A = P.A.Get();
	if (!A) return;
	ABabylonModel* Pl = P.CabPlane.Get();
	auto Fade = [&](const TCHAR* Why)
	{
		ADP_WARN(TEXT("PaxFlow: %s STUCK on the way to seat %s of %s (%s) - faded and counted aboard"), *P.Id, *P.CabSeat, *R.Reg, Why);
		P.CabPh = 3; StartFade(P, A);   // (3: fading - APaxFlow's Jetway step runs it to Arrive)
	};
	if (!Pl || !Pl->GetModelRoot()) { Fade(TEXT("the aircraft is gone")); return; }
	const FTransform Rt = Pl->GetModelRoot()->GetComponentTransform();
	const FVector L = A->GetActorLocation();
	P.CabS = Rt.InverseTransformPosition(L).Y;
	P.CabT += Dt;
	auto Turn = [&](const FVector& Dir, float Rate) { if (!Dir.IsNearlyZero()) A->SetActorRotation(FMath::RInterpTo(A->GetActorRotation(), FRotator(0.f, Dir.Rotation().Yaw - 90.f, 0.f), Dt, Rate)); };
	FVector Hp = A->GetActorLocation(), Bk = Hp; ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("Hips"), Hp); ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("Back"), Bk);
	const FVector Sf = FVector(Hp - Bk).GetSafeNormal2D();
	// at their row: a pause to stow, turned to it
	if (P.CabPh == 1)
	{
		P.Speed = FMath::FInterpTo(P.Speed, 0.f, Dt, 6.f);
		Turn(FVector(Rt.TransformPosition(P.CabWay[2]) - L).GetSafeNormal2D(), 4.f);
		Anim(P);
		if (P.CabT >= P.CabStow)
		{
			// (one at a time into a row side: whoever got there first sits down first, the next steps in after)
			auto Side = [](const FString& Sn) { return Sn.Len() < 2 ? FString() : Sn.LeftChop(1) + (FChar::ToUpper(Sn[Sn.Len() - 1]) <= TEXT('C') ? TEXT("L") : TEXT("R")); };
			const FString Mine = Side(P.CabSeat);
			for (const FPx& O : Pax)
				if (&O != &P && O.St == EPx::Jetway && O.CabPh == 2 && O.FadeT < 0.f && O.CabPlane == P.CabPlane && Side(O.CabSeat) == Mine)
					return;
			P.CabPh = 2; P.CabT = 0.f;
			// (past whoever already sits nearer the aisle in this row: through them, no collision while passing)
			int32 Past = 0;
			for (const FCabSat& C : CabSat) if (C.Plane == P.CabPlane && Side(C.Seat) == Mine) if (AActor* Ca = C.A.Get()) { if (UPrimitiveComponent* Rp = Cast<UPrimitiveComponent>(A->GetRootComponent())) Rp->IgnoreActorWhenMoving(Ca, true); ++Past; }
			if (Past) ADP_LOG(TEXT("PaxFlow: %s steps past %d seated in row %s to %s"), *P.Id, Past, *Mine, *P.CabSeat);
		}
		return;
	}
	// the one aisle queue: never past nor into whoever went in before them while that one is still in the aisle
	const AActor* By = nullptr; FString ById; float Want = P.CabPh == 2 ? 45.f : 95.f;
	if (P.CabPh == 0)
		for (const FPx& O : Pax)
			if (&O != &P && O.St == EPx::Jetway && O.CabPh >= 0 && O.FadeT < 0.f && O.CabPlane == P.CabPlane && O.CabOrd < P.CabOrd
				&& (O.CabPh < 2 || O.CabT < 0.8f) && O.CabS - P.CabS > -40.f)
			{
				const float Gap = O.CabS - P.CabS;
				if (Gap < 80.f) { By = O.A.Get(); ById = O.Id; break; }
				// (owner 11-30: about a metre behind the one in front at their pace, never faster - slower as it closes)
				Want = FMath::Min(Want, FMath::Max(0.f, (O.CabPh == 0 ? O.Speed : 0.f) + (Gap - 100.f) * 1.2f));
			}
	if (By)
	{
		P.Speed = FMath::FInterpTo(P.Speed, 0.f, Dt, 6.f); Anim(P);
		P.CabHold += Dt;
		if (P.CabHold >= P.CabSaid) { P.CabSaid += 30.f; ADP_LOG(TEXT("PaxFlow: %s waits %.0f s in the aisle of %s behind %s (to seat %s)"), *P.Id, P.CabHold, *R.Reg, *ById, *P.CabSeat); }
		if (P.CabHold > 120.f) Fade(*FString::Printf(TEXT("held 120 s behind %s"), *ById));
		return;
	}
	P.CabHold = 0.f; P.CabSaid = 30.f;
	// a step along the way (a slow walk in the aisle, slower still sideways into the row)
	const FVector To = Rt.TransformPosition(P.CabWay[P.CabWi]);
	const FVector D = To - L; const float Dist = D.Size();
	P.Speed = FMath::Min(FMath::FInterpTo(P.Speed, Want, Dt, 4.f), Want);
	const float Stride = FMath::Min(FMath::Max(P.Speed, 20.f), Want) * Dt;
	A->SetActorLocation(Dist > Stride ? L + D / Dist * Stride : To);
	Turn(P.CabWi == 3 ? Sf : D.GetSafeNormal2D(), P.CabPh == 2 ? 5.f : 3.f);
	Anim(P);
	if (P.CabT > 90.f && P.CabPh == 2) { Fade(TEXT("could not reach the seat in 90 s")); return; }
	if (Dist > Stride + 0.5f) return;
	if (P.CabWi == 1) { P.CabWi = 2; P.CabPh = 1; P.CabT = 0.f; return; }   // (at the row: stow)
	if (P.CabWi < P.CabWay.Num() - 1) { ++P.CabWi; return; }
	// there, facing the nose: down into the seat
	if (FMath::Abs(FRotator::NormalizeAxis(A->GetActorRotation().Yaw - (Sf.Rotation().Yaw - 90.f))) > 8.f) return;
	FVector Hd, Fl, Fr;
	AADPPeople* Pe = AADPPeople::Get(GetWorld());
	const float FloorW = Rt.TransformPosition(P.CabWay[1]).Z;
	if (!Pe || !ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("Head"), Hd) || !ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("FootL"), Fl)
		|| !ADPA320Cabin::SeatPointWorld(Pl, P.CabSeat, TEXT("FootR"), Fr) || !Pe->SitInCabin(A, Hp, Bk, Hd, Fl, Fr, FloorW)) { Fade(TEXT("the sitting step would not take them")); return; }
	P.Speed = 0.f; Anim(P);
	if (UPrimitiveComponent* Rp = Cast<UPrimitiveComponent>(A->GetRootComponent())) Rp->ClearMoveIgnoreActors();   // (sat: the ones passed are solid again)
	A->AttachToComponent(Pl->GetModelRoot(), FAttachmentTransformRules::KeepWorldTransform);
	FCabSat& C = CabSat.AddDefaulted_GetRef(); C.A = A; C.Plane = Pl; C.Reg = R.Reg; C.Seat = P.CabSeat; C.At = Pl->GetActorLocation(); C.Rel = A->GetActorTransform().GetRelativeTransform(Pl->GetModelRoot()->GetComponentTransform());
	++R.Aboard; ++TotalAboard;
	ADP_LOG(TEXT("PaxFlow: %s sits in %s of %s (%s; %d of %d walkers aboard)"), *P.Id, *P.CabSeat, *R.Reg, *R.Label, R.Aboard, R.Visible);
	P.CabPh = -1;
	Finish(i, TEXT("is aboard, in their seat"), true);
}
#pragma endregion

#pragma region Seated
void APaxFlow::CabinKeep(float Dt)
{
	// the seated ones: with their aircraft at the gate; onto the moving model that takes the parked one's place at pushback
	// (SimTraffic), at the same seat; removed once it is well away (inside the fuselage, nobody sees it), or if it is gone
	if (!CabSat.Num() || (CabKeepIn -= Dt) > 0.f) return;
	CabKeepIn = 0.5f;
	TMap<FString, ABabylonModel*> Movers; TSet<FString> Told;
	for (int32 k = CabSat.Num() - 1; k >= 0; --k)
	{
		FCabSat& C = CabSat[k]; AActor* A = C.A.Get();
		if (!A) { CabSat.RemoveAt(k); continue; }
		ABabylonModel* Pl = C.Plane.Get();
		if (Pl && !Pl->IsActorBeingDestroyed() && Pl->GetModelRoot())
		{
			if (FVector::Dist(Pl->GetActorLocation(), C.At) > 15000.f)
			{
				if (!Told.Contains(C.Reg)) { Told.Add(C.Reg); ADP_LOG(TEXT("PaxFlow: the seated passengers of %s removed - the aircraft is 150 m from its gate"), *C.Reg); }
				A->Destroy(); CabSat.RemoveAt(k); continue;
			}
			C.Rel = A->GetActorTransform().GetRelativeTransform(Pl->GetModelRoot()->GetComponentTransform());
			continue;
		}
		ABabylonModel** Found = Movers.Find(C.Reg);
		if (!Found)
		{
			ABabylonModel* Best = nullptr; const FName Mov(*(TEXT("MOVE/") + C.Reg));
			for (TActorIterator<ABabylonModel> It(GetWorld()); It; ++It)
				if (It->Tags.Contains(Mov) && It->GetModelRoot() && FVector::Dist(It->GetActorLocation(), C.At) < 1500.f) { Best = *It; break; }
			Found = &Movers.Add(C.Reg, Best);
			ADP_LOG(TEXT("PaxFlow: %s's parked model gone - its seated passengers %s"), *C.Reg, Best ? TEXT("go on with the moving one") : TEXT("removed (no moving one near)"));
		}
		if (ABabylonModel* Nw = *Found)
		{
			A->SetActorTransform(C.Rel * Nw->GetModelRoot()->GetComponentTransform());
			A->AttachToComponent(Nw->GetModelRoot(), FAttachmentTransformRules::KeepWorldTransform);
			C.Plane = Nw;
		}
		else { A->Destroy(); CabSat.RemoveAt(k); }
	}
}
#pragma endregion
