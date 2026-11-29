// Late passengers paged by name (owner 2026-11-29): real PaxFlow walkers, always simulated, seen or not. On Floor 2 a few of
// a flight's passengers go to a real place airside - the tax-free shop, the bar, the food court, the toilets - or doze off
// on a chair at their gate. The announcer pages them by name (AADPHUD::Announce, Chatterbox); they react - a brisk walk
// and a sheepish word when the gate is near, a real run when it is far, out of the toilets in a hurry - and at the gate
// either apologise and board, or, the gate closed, hear why from the agent and walk to their airline's desk downstairs.
// The unfit and heavy stop half way to get their breath (bent, hands above the knees); a heavy body sways as it runs.
// Lines: Data/dialogue-late.json, many per situation; nobody near says one heard there in the last ten minutes.

#include "PaxFlow.h"
#include "ADPLog.h"
#include "Engine/World.h"
#include "People.h"
#include "Seats.h"
#include "PaxNav.h"
#include "PaxAnimInstance.h"
#include "CrewVoice.h"
#include "Turnaround.h"
#include "Sim/ADPSim.h"
#include "Sim/ADPSimData.h"
#include "UI/ADPHUD.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace PaxLateT
{
	enum ESpot : uint8 { SpNone, SpTaxFree, SpBar, SpFood, SpToilet, SpAsleep, SpAtGate };
	const TCHAR* SpotName(uint8 S)
	{
		static const TCHAR* N[] = {TEXT("-"), TEXT("in the tax-free shop"), TEXT("at the bar"), TEXT("in the food court"), TEXT("in the toilets"), TEXT("asleep on a chair at the gate"), TEXT("at the gate, not listening")};
		return N[FMath::Min<uint8>(S, 6)];
	}
	/** The walking map's place a plan point is in, the smallest (as PaxFlow.cpp's own). */
	int32 PlaceAt(const FWalkMap& M, const FVector& Plan)
	{
		int32 Best = INDEX_NONE; float Ba = MAX_flt;
		for (int32 k = 0; k < M.Places.Num(); ++k)
		{
			const FWalkMap::FPlace& Pl = M.Places[k];
			if (Pl.bOutside || FMath::Abs(Pl.Y - Plan.Y) > 1.f) continue;
			if (Plan.X < Pl.X0 || Plan.X > Pl.X1 || Plan.Z < Pl.Z0 || Plan.Z > Pl.Z1) continue;
			const float Ar = (Pl.X1 - Pl.X0) * (Pl.Z1 - Pl.Z0);
			if (Ar < Ba) { Ba = Ar; Best = k; }
		}
		return Best;
	}
	/** A passenger's name for the calls, the same every time for the same walker, and of their own sex. */
	FString DisplayName(uint32 Seed, bool bWoman)
	{
		static const TCHAR* Women[] = {TEXT("Anna"), TEXT("Sophie"), TEXT("Emma"), TEXT("Maria"), TEXT("Sarah"), TEXT("Laura"), TEXT("Camille"), TEXT("Julia"), TEXT("Nadia"), TEXT("Charlotte"), TEXT("Olivia"), TEXT("Giulia"), TEXT("Elena"), TEXT("Lea"), TEXT("Chloe"), TEXT("Ines")};
		static const TCHAR* Men[] = {TEXT("Luca"), TEXT("Peter"), TEXT("Michael"), TEXT("David"), TEXT("Thomas"), TEXT("Andreas"), TEXT("James"), TEXT("Lukas"), TEXT("Nicolas"), TEXT("Oliver"), TEXT("Daniel"), TEXT("Julien"), TEXT("Marco"), TEXT("Samuel"), TEXT("Patrick"), TEXT("Simon")};
		static const TCHAR* Last[] = {TEXT("Favre"), TEXT("Rochat"), TEXT("Keller"), TEXT("Meier"), TEXT("Smith"), TEXT("Johnson"), TEXT("Mueller"), TEXT("Dubois"), TEXT("Bernasconi"), TEXT("Brown"), TEXT("Rossi"), TEXT("Schmid"), TEXT("Davies"), TEXT("Girard"), TEXT("Weber"), TEXT("Moreau")};
		return FString::Printf(TEXT("%s %s %s"), bWoman ? TEXT("Ms") : TEXT("Mr"), bWoman ? Women[(Seed >> 3) % 16] : Men[(Seed >> 3) % 16], Last[(Seed >> 9) % 16]);
	}
	/** The page for late ones by name (one or several, already joined). */
	FString PageWords(const FString& Called, const FString& Flight, int32 Gate)
	{
		return FString::Printf(TEXT("This is a passenger call for %s, travelling on flight %s. Please proceed immediately to gate %d, where your flight is ready to depart."), *Called, *Flight, Gate);
	}
	USoundAttenuation* Near()
	{
		static USoundAttenuation* At = nullptr;
		if (!At)
		{
			At = NewObject<USoundAttenuation>(GetTransientPackage()); At->AddToRoot();
			At->Attenuation.bAttenuate = true; At->Attenuation.bSpatialize = true;
			At->Attenuation.AttenuationShapeExtents = FVector(150.f); At->Attenuation.FalloffDistance = 1500.f;   // (heard within about 15 m)
		}
		return At;
	}
}

FString APaxFlow::LateLine(const FString& Kind, const FVector& At, const FRun& R)
{
	if (!bLateLoaded)
	{
		bLateLoaded = true;
		FString Text; TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/dialogue-late.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid())
			for (const TPair<FString, TSharedPtr<FJsonValue>>& F : Root->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
				if (F.Value->TryGetArray(Arr)) { TArray<FString>& L = LateLines.Add(F.Key); for (const TSharedPtr<FJsonValue>& V : *Arr) L.Add(V->AsString()); }
			}
		if (!LateLines.Num()) ADP_WARN(TEXT("PaxLate: no lines in Data/dialogue-late.json - the late ones say nothing"));
	}
	const TArray<FString>* L = LateLines.Find(Kind);
	if (!L || !L->Num()) return FString();
	// (a line said near here in the last ten minutes is not said again; when all have been, the one said longest ago)
	const double Now = RealT;
	LateSaid.RemoveAll([Now](const FLateSaid& S) { return Now - S.T > 600.0; });
	TArray<int32> Can; int32 Oldest = 0; double OldT = 1e18;
	for (int32 k = 0; k < L->Num(); ++k)
	{
		const FLateSaid* S = LateSaid.FindByPredicate([&](const FLateSaid& X) { return X.Line == (*L)[k] && FVector::Dist(X.At, At) < 4000.f; });
		if (!S) Can.Add(k); else if (S->T < OldT) { OldT = S->T; Oldest = k; }
	}
	const int32 Pick = Can.Num() ? Can[Rng.RandRange(0, Can.Num() - 1)] : Oldest;
	LateSaid.Add({(*L)[Pick], At, Now});
	FString Out = (*L)[Pick];
	FString Airline = TEXT("airline");
	if (const UADPSim* Sim = UADPSim::Get(GetWorld()))
		if (const FADPAirline* Al = Sim->World.Airlines.FindByPredicate([&](const FADPAirline& X) { return X.Id == R.AirlineId; })) Airline = Al->Name;
	Out.ReplaceInline(TEXT("{gate}"), *FString::FromInt(R.Gate));
	Out.ReplaceInline(TEXT("{flight}"), *R.Label);
	Out.ReplaceInline(TEXT("{airline}"), *Airline);
	return Out;
}

void APaxFlow::LateSay(AActor* A, const FString& Words, const FString& Voice, float Ex)
{
	if (!A || Words.IsEmpty()) return;
	ADPCrewVoice::Say(A, Words, Voice, Ex);
}

bool APaxFlow::LateClosed(const FRun& R, int32& Why) const
{
	// (the real reason: the aircraft gone or pushing back, its doors shut, or the boarding given up on the missing ones)
	Why = 0;
	const ADPTurnaround::FTurn* T = R.Reg.IsEmpty() ? nullptr : ADPTurnaround::All().FindByPredicate([&](const ADPTurnaround::FTurn& X) { return X.Reg == R.Reg; });
	if (T && T->PlanId == R.PlanId)
	{
		for (const ADPTurnaround::FTask& K : T->Tasks) if (K.Id == TEXT("push") && K.bStarted) { Why = 1; return true; }
		if (ADPTurnaround::Done(*T, TEXT("doors"))) { Why = 2; return true; }
	}
	else if (!R.bTest && (R.bGone || R.bNoShowGo)) { Why = 1; return true; }   // (its turnaround is over: the aircraft has left)
	if (R.bGone || R.bNoShowGo || R.bOff) { Why = 3; return true; }
	return false;
}

bool APaxFlow::LateChoose(int32 i)
{
	FPx& P = Pax[i];
	FRun& R = Runs[P.Run];
	AActor* A = P.A.Get();
	if (!A || P.bArr || R.bArr || R.bTest || R.bCalled || P.Late) return false;
	if (Clock(R) > R.DepT - 25.0 * 60.0) return false;   // (only those with time to spare wander off)
	if (R.LateWant < 0) { const uint32 H = GetTypeHash(R.Key) % 100u; R.LateWant = H < 45u ? 1 : H < 60u ? 2 : 0; }
	if (R.LateN >= R.LateWant || Rng.FRand() > 0.35f) return false;
	LateWho(P);
	const float Roll = Rng.FRand();
	const uint8 Spot = Roll < 0.25f ? PaxLateT::SpTaxFree : Roll < 0.45f ? PaxLateT::SpBar : Roll < 0.65f ? PaxLateT::SpFood : Roll < 0.8f ? PaxLateT::SpToilet : PaxLateT::SpAsleep;
	if (Spot == PaxLateT::SpAsleep)
	{
		// (a chair at their gate, as every waiting passenger chooses; no chair free: standing or leaning there, not listening)
		const bool bOk = WayToWait(P);
		P.Late = 1; P.LateSpot = P.Do == EDo::AtSeat ? PaxLateT::SpAsleep : PaxLateT::SpAtGate; ++R.LateN;
		P.St = bOk ? EPx::Walk : EPx::Wait;
		ADP_LOG(TEXT("PaxLate: %s (%s, %s) of %s will be late - %s"), *P.Who, *P.Id, *P.Name, *R.Label, PaxLateT::SpotName(P.LateSpot));
		return true;
	}
	return LateGoTo(i, Spot);
}

void APaxFlow::LateWho(FPx& P)
{
	// who they are (the roster: as Tools/make_metahumans.py made the body)
	if (const uint32* Lk = Looks.Find(P.Name)) { P.bFemale = (*Lk & 1u) != 0; P.Age = int32((*Lk >> 1) & 127u); P.Build = uint8((*Lk >> 8) & 7u); }
	P.Who = PaxLateT::DisplayName(GetTypeHash(P.Id) ^ 0x2545F491u, P.bFemale);
}

bool APaxFlow::LateGoTo(int32 i, uint8 Spot)
{
	FPx& P = Pax[i];
	FRun& R = Runs[P.Run];
	AActor* A = P.A.Get(); if (!A) return false;
	const FVector Here = PlanOf(A->GetActorLocation());
	const FVector HerePlan(Here.X, F2Y, Here.Z);
	const TCHAR* Room = Spot == PaxLateT::SpTaxFree ? TEXT("F2-TAXFREE") : Spot == PaxLateT::SpBar ? TEXT("F2-BAR") : Spot == PaxLateT::SpFood ? TEXT("F2-FOOD") : P.bFemale ? TEXT("F2-WC-F") : TEXT("F2-WC-M");
	const int32 Ri = Map.Find(Room);
	const int32 From = PaxLateT::PlaceAt(Map, HerePlan);
	if (Ri == INDEX_NONE || From == INDEX_NONE) return false;
	const FWalkMap::FPlace& Pl = Map.Places[Ri];
	for (int32 Try = 0; Try < 8; ++Try)
	{
		// (a free point inside the room, on the navmesh, with a whole way to it there and on the walking map: never through a wall)
		const float M = 1.2f;
		if (Pl.X1 - Pl.X0 < 2.f * M || Pl.Z1 - Pl.Z0 < 2.f * M) break;
		const FVector Want = PW(Rng.FRandRange(Pl.X0 + M, Pl.X1 - M), F2Y, Rng.FRandRange(Pl.Z0 + M, Pl.Z1 - M));
		FVector On; TArray<FVector> Pts;
		if (!PaxNav::Nearest(GetWorld(), Want, 120.f, On)) continue;
		const FVector OnPlan(PlanOf(On).X, F2Y, PlanOf(On).Z);
		if (PaxLateT::PlaceAt(Map, OnPlan) != Ri) continue;
		{   // (11-29: the walking map passes under a counter's overhang - the spot needs a person's room at body height, 40 cm round)
			FCollisionQueryParams Qc(SCENE_QUERY_STAT(PaxLateSpot), false, A);
			if (GetWorld()->OverlapBlockingTestByChannel(On + FVector(0, 0, 100.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(40.f, 55.f), Qc) || GetWorld()->OverlapAnyTestByObjectType(On + FVector(0, 0, 100.f), FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), FCollisionShape::MakeCapsule(40.f, 55.f), Qc)) continue;   // (what holds a person: the pawn channel, and every static thing)
		}
		if (PaxNav::Path(GetWorld(), A->GetActorLocation(), On, Pts) != PaxNav::Full) continue;
		TArray<FVector> MapPts;
		if (!Map.Way(From, HerePlan, Ri, OnPlan, MapPts)) continue;
		bool bTaken = false;   // (not where someone else stands)
		for (const FPx& O : Pax) if (&O != &P && O.St != EPx::Gone && O.A.IsValid() && FVector::Dist2D(O.A->GetActorLocation(), On) < 90.f) { bTaken = true; break; }
		if (bTaken) continue;
		P.Way.Reset(); P.Wi = 0; P.PauseT = 0.f;
		AddPlanWay(P, From, HerePlan, Ri, OnPlan);
		P.Do = EDo::LateSpot; P.St = EPx::Walk; P.Late = 1; P.LateSpot = Spot; ++R.LateN;
		P.Stage = FString::Printf(TEXT("going %s, with time to spare"), PaxLateT::SpotName(Spot));
		ADP_LOG(TEXT("PaxLate: %s (%s, %s) of %s will be late - %s (%.0f, %.0f)"), *P.Who, *P.Id, *P.Name, *R.Label, PaxLateT::SpotName(Spot), OnPlan.X, OnPlan.Z);
		return true;
	}
	return false;
}

void APaxFlow::LatePage(int32 Ri)
{
	FRun& R = Runs[Ri];
	if (R.bLatePaged || !R.bCalled || R.LateN <= 0) return;
	if (Clock(R) < R.CallT + 45.0 + R.BoardSpanS * 0.5) return;
	R.bLatePaged = true; R.LatePageT = RealT;
	TArray<FString> Who;
	for (FPx& P : Pax)
	{
		if (P.Run != Ri || P.Late != 1 || P.St == EPx::Gone || !P.A.IsValid()) continue;
		Who.Add(P.Who);
		// (most hear it at once; some only later - the second call, a glance at the board; a few far too late. The toilets: a minute)
		const float Q = Rng.FRand(); const bool bSleep = P.LateSpot == PaxLateT::SpAsleep;
		float In = Q < (bSleep ? 0.4f : 0.6f) ? Rng.FRandRange(3.f, 10.f) : Q < (bSleep ? 0.7f : 0.85f) ? Rng.FRandRange(90.f, 300.f) : Rng.FRandRange(900.f, 1500.f);
		if (P.LateSpot == PaxLateT::SpToilet) In = FMath::Max(In, Rng.FRandRange(20.f, 60.f));
		P.LateReact = P.T + In;
	}
	if (!Who.Num()) return;
	FString Called = Who[0];
	for (int32 k = 1; k < Who.Num(); ++k) Called += (k == Who.Num() - 1 ? TEXT(" and ") : TEXT(", ")) + Who[k];
	AADPHUD::Announce(PaxLateT::PageWords(Called, R.Label, R.Gate), 2);
	ADP_LOG(TEXT("PaxLate: %s paged for %s at gate %d"), *Called, *R.Label, R.Gate);
}

void APaxFlow::LateReact(int32 i)
{
	FPx& P = Pax[i];
	FRun& R = Runs[P.Run];
	AActor* A = P.A.Get(); if (!A) return;
	const int32 Gi = WaitRoom(R.Gate); if (!Gates.IsValidIndex(Gi)) { P.Late = 0; return; }
	const FGate& G = Gates[Gi];
	const FVector Here = PlanOf(A->GetActorLocation());
	const FVector HerePlan(Here.X, F2Y, Here.Z);
	const FVector GatePlan(G.Jw.X + float(P.Jit.X) / 50.f, F2Y, G.Jw.Y - 3.f);
	const float Dist = FVector2D::Distance(FVector2D(HerePlan.X, HerePlan.Z), FVector2D(GatePlan.X, GatePlan.Z));   // (metres, on the plan)
	const bool bFar = Dist > 70.f && P.LateSpot != PaxLateT::SpAsleep && P.LateSpot != PaxLateT::SpAtGate;
	const bool bUnfit = P.Build >= 3 || P.Age >= 60 || (P.Build == 2 && P.Age >= 45);
	// what they say (the line fits where they were and how far the gate is)
	const FString Kind = P.LateSpot == PaxLateT::SpToilet ? TEXT("page_toilet") : P.LateSpot == PaxLateT::SpAsleep ? TEXT("page_asleep") : bFar ? TEXT("page_far") : TEXT("page_near");
	LateSay(A, LateLine(Kind, A->GetActorLocation(), R), ADPCrewVoice::VoiceFor(P.Id, P.bFemale, P.Age, P.Name), bFar ? 0.8f : P.LateSpot == PaxLateT::SpToilet ? 0.65f : 0.5f);
	P.bLateRan = bFar;
	P.LateSpeed = !bFar ? 185.f : P.Build >= 4 ? 220.f : P.Build == 3 ? 240.f : bUnfit ? 290.f : 340.f;   // (cm/s: a brisk walk; a run - heavier, slower)
	P.Way.Reset(); P.Wi = 0; P.PauseT = 0.f;
	AddPlanWay(P, INDEX_NONE, HerePlan, G.Place, GatePlan);
	if (bFar && bUnfit && Dist > 90.f && P.Way.Num() > 2)
	{
		// (half way, out of breath: a stop to get it back - the point nearest the middle of the way)
		float Len = 0.f; for (int32 k = 1; k < P.Way.Num(); ++k) Len += FVector::Dist(P.Way[k - 1].P, P.Way[k].P);
		float Run = 0.f; int32 Mid = 1;
		for (int32 k = 1; k < P.Way.Num() - 1; ++k) { Run += FVector::Dist(P.Way[k - 1].P, P.Way[k].P); Mid = k; if (Run >= Len * 0.5f) break; }
		P.Way[Mid].Pause = P.Build >= 3 ? Rng.FRandRange(5.f, 8.f) : Rng.FRandRange(3.5f, 5.5f);
	}
	P.Do = EDo::AtGateSpot; P.St = EPx::Walk; P.Late = 2; P.LateStep = 0; P.LateT = 0.f; P.bLateBreathed = false;
	P.Stage = bFar ? TEXT("paged - running to the gate") : TEXT("paged - hurrying to the gate");
	ADP_LOG(TEXT("PaxLate: %s heard the call %s, %.0f m from gate %d - %s (%.0f cm/s%s)"), *P.Who, PaxLateT::SpotName(P.LateSpot), Dist, R.Gate, bFar ? TEXT("runs") : TEXT("hurries"), P.LateSpeed, bUnfit ? TEXT(", unfit") : TEXT(""));
}

void APaxFlow::LateToDesk(int32 i)
{
	// (sent to their airline's desk downstairs: the way home as far as the foot of the arrivals escalators, then to the desk)
	FPx& P = Pax[i];
	FRun& R = Runs[P.Run];
	GoHome(i, TEXT("missed the flight - to the airline desk"));
	P.Late = 4; P.LateStep = 9;
	int32 Ride = INDEX_NONE;
	for (int32 k = 0; k < P.Way.Num(); ++k) if (P.Way[k].Mode == 2) { Ride = k; break; }
	if (Ride == INDEX_NONE || Ride + 1 >= P.Way.Num()) { P.Late = 6; return; }
	const int32 Desk = R.Desks.Num() ? R.Desks[0] : P.Desk;
	int32 Nth = 0; for (const FPx& O : Pax) if (&O != &P && O.Late >= 4 && O.Late <= 5 && O.St != EPx::Gone) ++Nth;
	const FVector D = PlanOf(DeskSpot(Desk, 3 + Nth));
	const FVector Foot = PlanOf(P.Way[Ride + 1].P);
	const FVector FootPlan(Foot.X, 0.f, Foot.Z), DeskPlan(D.X, 0.f, D.Z);
	const int32 Fp = PaxLateT::PlaceAt(Map, FootPlan), Dp = PaxLateT::PlaceAt(Map, DeskPlan);
	TArray<FVector> Pts;
	if (Fp == INDEX_NONE || Dp == INDEX_NONE || !Map.Way(Fp, FootPlan, Dp, DeskPlan, Pts))
	{
		P.Late = 6;
		ADP_WARN(TEXT("PaxLate: %s - no way on the walking map to the %s desk %d: straight out instead"), *P.Who, *R.Label, Desk);
		return;
	}
	P.Way.SetNum(Ride + 2);
	AddPlanWay(P, Fp, FootPlan, Dp, DeskPlan);
	P.Do = EDo::LateDesk; P.St = EPx::Walk;
	P.Stage = TEXT("missed the flight - walking to the airline desk");
	ADP_LOG(TEXT("PaxLate: %s walks to desk %d to be rebooked off %s"), *P.Who, Desk, *R.Label);
}

bool APaxFlow::StepLate(int32 i, float Dt)
{
	FPx& P = Pax[i];
	FRun& R = Runs[P.Run];
	AActor* A = P.A.Get(); if (!A) return false;
	if (P.Late == 3 || P.Late >= 6) return false;   // (in time, or on the way out: as everyone)
	AADPPeople* People = AADPPeople::Get(GetWorld());
	if (R.bOff && P.Late <= 2)
	{
		if (P.St == EPx::Seated && People) { People->StandFrom(A); P.St = EPx::Wait; return true; }
		if (People && People->IsHeld(A)) return true;
		P.Late = 6; GoHome(i, TEXT("the flight is off")); return true;
	}
	const bool bStill = P.St == EPx::Wait || P.St == EPx::Seated || P.St == EPx::Lean;
	if (!bStill)
	{
		// (11-29: paged while still on the way to the shop - they hear it walking, turn and go: before, only once they had stood there)
		if (P.Late == 1 && P.St == EPx::Walk && P.Do == EDo::LateSpot && P.LateReact >= 0.f && P.T >= P.LateReact)
		{
			ADP_LOG(TEXT("PaxLate: %s hears the call on the way and turns back"), *P.Who);
			LateReact(i); return true;
		}
		return false;   // (walking, riding: as everyone - the late ones' speed is in Follow)
	}
	P.LateT += Dt;
	switch (P.Late)
	{
	case 1:
	{
		// at their place, not watching the time; paged, they react (never paged - the flight went first: they notice in the end)
		if (P.LateReact < 0.f && (R.bGone || R.bNoShowGo)) P.LateReact = P.T + Rng.FRandRange(30.f, 120.f);
		const bool bGo = P.LateReact >= 0.f && P.T >= P.LateReact;
		if (P.St == EPx::Seated)
		{
			if (bGo && People) { People->StandFrom(A); P.St = EPx::Wait; P.LateStep = 1; }
			return true;
		}
		if (P.St == EPx::Lean)
		{
			if (!bGo) { P.Speed = FMath::FInterpTo(P.Speed, 0.f, Dt, 5.f); Anim(P); return true; }
			A->SetActorRotation(FRotator(0.f, P.LeanYaw - 90.f, 0.f));
			LeanSpots.RemoveAll([&](const FVector& L) { return FVector::Dist2D(L, A->GetActorLocation()) < 60.f; });
			P.St = EPx::Wait;
		}
		if (People && People->IsHeld(A)) return true;   // (still getting up)
		if (!bGo && P.LateStep != 1) { Idle(P, A, Dt); return true; }
		if (P.Seat != INDEX_NONE) { ASeats::Release(A); P.Seat = INDEX_NONE; }
		LateReact(i);
		return true;
	}
	case 2:
	{
		// at the gate: their breath first if they ran, then a word to the agent - or the gate is closed
		// (turned to your gate agent at the desk when one stands there - PaxGate.cpp)
		const AActor* GateAg = AgentActor(AgentAt(R.Gate));
		const FVector ToAg = GateAg ? (GateAg->GetActorLocation() - A->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
		Idle(P, A, Dt, GateAg && !ToAg.IsNearlyZero() ? &ToAg : nullptr);
		if (P.LateStep == 0)
		{
			P.LateStep = 1; P.LateT = 0.f;
			const bool bUnfit = P.Build >= 3 || P.Age >= 60 || (P.Build == 2 && P.Age >= 45);
			if (P.bLateRan && (bUnfit || Rng.FRand() < 0.4f))
			{
				if (UPaxAnimInstance* Pa = P.Body.IsValid() ? Cast<UPaxAnimInstance>(P.Body->GetAnimInstance()) : nullptr) Pa->PlayFidget(EPaxFidget::CatchBreath, bUnfit ? 4.f : 2.5f);
				if (USoundBase* S = LoadObject<USoundBase>(nullptr, P.bFemale ? TEXT("/Game/Player/Sounds/BreathAfterF.BreathAfterF") : TEXT("/Game/Player/Sounds/BreathAfterM.BreathAfterM")))
					UGameplayStatics::PlaySoundAtLocation(this, S, A->GetActorLocation(), FRotator::ZeroRotator, P.Build >= 3 ? 0.9f : 0.6f, 1.f, 0.f, PaxLateT::Near());
			}
			else P.LateT = 3.f;
			return true;
		}
		if (P.LateT < 3.5f) return true;
		int32 Why = 0;
		bool bShut = P.bLateMissed;   // (the voice test: the gate closed for them)
		if (bShut) Why = 3; else bShut = LateClosed(R, Why);
		if (bShut)
		{
			P.Late = 4; P.LateStep = 0; P.LateT = 0.f; P.LateSpeed = float(Why);
			ADP_LOG(TEXT("PaxLate: %s at gate %d too late for %s - %s"), *P.Who, R.Gate, *R.Label, Why == 1 ? TEXT("it has pushed back") : Why == 2 ? TEXT("its doors are closed") : TEXT("boarding is closed"));
			return true;
		}
		AgentLook(R.Gate, A, 6.f);   // (the agent looks at them while they say it)
		if (i == LateTestI || Rng.FRand() < 0.85f) LateSay(A, LateLine(P.bLateRan ? TEXT("apologise_breathless") : TEXT("apologise"), A->GetActorLocation(), R), ADPCrewVoice::VoiceFor(P.Id, P.bFemale, P.Age, P.Name), 0.5f);
		P.Late = 3; P.St = EPx::Wait;
		if (P.BoardAt < 0.0 || P.BoardAt > Clock(R) + 3.0) P.BoardAt = Clock(R) + 3.0;
		P.Stage = TEXT("made it - boarding");
		ADP_LOG(TEXT("PaxLate: %s made it to gate %d for %s"), *P.Who, R.Gate, *R.Label);
		return false;
	}
	case 4:
	{
		// too late: the agent at the gate says why and sends them to the desk; their answer; then they go
		// (your gate agent at the desk says it, in their own voice, and stays calm whatever comes back; the two face each
		//  other. Nobody of yours there: the words come from the gate, at the passenger, as before - PaxGate.cpp)
		const FAgent* Ag = AgentAt(R.Gate);
		const AActor* GateAg = AgentActor(Ag);
		const FVector ToAg = GateAg ? (GateAg->GetActorLocation() - A->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
		Idle(P, A, Dt, GateAg && !ToAg.IsNearlyZero() ? &ToAg : nullptr);
		if (GateAg) AgentLook(R.Gate, A, 4.f);
		const int32 Why = int32(P.LateSpeed);
		if (P.LateStep == 0)
		{
			P.LateStep = 1;
			const FString Kind = Why == 1 ? TEXT("agent_pushback") : Why == 2 ? TEXT("agent_doors") : TEXT("agent_closed");
			const FString AgLine = LateLine(Kind, A->GetActorLocation(), R);
			if (Ag && GateAg) AgentSay(Ag, A, AgLine);
			else
			{
				const bool bAgentF = (GetTypeHash(R.Label) & 1u) != 0;
				LateSay(A, AgLine, ADPCrewVoice::VoiceFor(FString::Printf(TEXT("GateAgent%d"), R.Gate), bAgentF), 0.45f);
				ADP_LOG(TEXT("PaxLate: no gate agent of yours at gate %d - the gate's words come from where %s stands"), R.Gate, *P.Who);
			}
		}
		else if (P.LateStep == 1 && P.LateT > 0.6f)
		{
			// (owner 11-29: the talk flows like it really happens - the answer is made while the agent still speaks and comes
			//  right after: a breath when they take it in, at once when angry, cutting in when they shout - CrewVoice Reply)
			const AActor* Sp = GateAg && Ag ? GateAg : A;
			P.LateStep = 2;
			const float Q = P.LateForce == 0 ? 0.1f : P.LateForce == 1 ? 0.6f : P.LateForce == 2 ? 0.9f : Rng.FRand();   // (the voice test gives the answer)
			const FString Kind = Q < 0.55f ? TEXT("react_understanding") : Q < 0.8f ? TEXT("react_self_angry") : TEXT("react_agent_angry");
			// (understanding: calm and low; angry at themselves: angry; shouting at the agent: furious - CrewVoice.h EMood)
			const FString Vo = ADPCrewVoice::VoiceFor(P.Id, P.bFemale, P.Age, P.Name), Said = LateLine(Kind, A->GetActorLocation(), R);
			if (Said.IsEmpty()) {}
			else if (Q < 0.55f) ADPCrewVoice::Reply(A, Sp, Said, Vo, 0.45f, 0.8f);
			else ADPCrewVoice::Reply(A, Sp, Said, Vo, Q < 0.8f ? ADPCrewVoice::EMood::Angry : ADPCrewVoice::EMood::Furious, Q < 0.8f ? 0.35f : 0.15f);
			ADP_LOG(TEXT("PaxLate: %s - %s"), *P.Who, Q < 0.55f ? TEXT("takes it calmly") : Q < 0.8f ? TEXT("angry at themselves") : TEXT("shouts at the agent"));
		}
		else if (P.LateStep == 2 && P.LateT > 2.f)
		{
			// (they go once their answer has been said, not after a fixed wait)
			bool bW = false; double End = 0.0; ADPCrewVoice::SpeechOf(A, bW, End);
			if ((!bW && FPlatformTime::Seconds() > End + 0.7) || P.LateT > 25.f) LateToDesk(i);
		}
		return true;
	}
	case 5:
		// at the desk, being rebooked a while; then out, the way everyone leaves
		Idle(P, A, Dt);
		if (P.LateReact < 1e8f) { P.LateReact = 1e9f; P.LateT = -Rng.FRandRange(60.f, 150.f); }
		if (P.LateT >= 0.f) { P.Late = 6; GoHome(i, TEXT("rebooked at the airline desk")); }
		return true;
	default: return false;
	}
}

void APaxFlow::LateAfter(int32 i, float Dt)
{
	// running late: heavy breathing heard as the unfit and heavy run; their stop half way bent over, hands above the knees;
	// a heavy body's run sways from side to side
	FPx& P = Pax[i];
	AActor* A = P.A.Get(); if (!A || !P.bLateRan || P.St != EPx::Walk) return;
	const bool bUnfit = P.Build >= 3 || P.Age >= 60 || (P.Build == 2 && P.Age >= 45);
	if (P.PauseT > 0.f && !P.bLateBreathed)
	{
		P.bLateBreathed = true;
		if (UPaxAnimInstance* Pa = P.Body.IsValid() ? Cast<UPaxAnimInstance>(P.Body->GetAnimInstance()) : nullptr) Pa->PlayFidget(EPaxFidget::CatchBreath, FMath::Max(1.f, P.PauseT - 0.5f));
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, P.bFemale ? TEXT("/Game/Player/Sounds/BreathAfterF.BreathAfterF") : TEXT("/Game/Player/Sounds/BreathAfterM.BreathAfterM")))
			UGameplayStatics::PlaySoundAtLocation(this, S, A->GetActorLocation(), FRotator::ZeroRotator, 0.9f, 1.f, 0.f, PaxLateT::Near());
		if (Rng.FRand() < 0.6f && Runs.IsValidIndex(P.Run)) LateSay(A, LateLine(TEXT("catch_breath"), A->GetActorLocation(), Runs[P.Run]), ADPCrewVoice::VoiceFor(P.Id, P.bFemale, P.Age, P.Name), 0.4f);
	}
	if (P.PauseT <= 0.f) P.bLateBreathed = false;
	if (P.Speed > 150.f && bUnfit && (P.LateT -= Dt) <= 0.f)
	{
		P.LateT = P.Build >= 3 ? 3.5f : 5.f;
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, P.bFemale ? TEXT("/Game/Player/Sounds/BreathSprintF.BreathSprintF") : TEXT("/Game/Player/Sounds/BreathSprintM.BreathSprintM")))
			UGameplayStatics::PlaySoundAtLocation(this, S, A->GetActorLocation(), FRotator::ZeroRotator, P.Build >= 3 ? 0.85f : 0.6f, 1.f, Rng.FRandRange(0.f, 2.f), PaxLateT::Near());
	}
	if (P.Build >= 3 && P.Speed > 150.f)
	{
		FRotator Rot = A->GetActorRotation();
		Rot.Roll = (P.Build >= 4 ? 5.f : 3.5f) * FMath::Sin(P.T * 2.f * PI * 1.5f);   // (each stride to one side)
		A->SetActorRotation(Rot);
	}
}

// ---- the voice test (Tools/views/voice-test.txt, PerfViews "late", "missed", "pa late") ----

bool APaxFlow::TestLate(int32 Gate, bool bFar, int32 Missed, FString& Who, FString& Why)
{
	// one real waiting passenger of that gate's flight goes off to a shop, near or far from the gate, the ordinary late way
	// (they walk there along the walking map; nobody is moved): a real flight first, a test one if there is no other
	int32 Best = INDEX_NONE; double BestAt = -1e18; bool bBestReal = false;
	for (int32 i = 0; i < Pax.Num(); ++i)
	{
		const FPx& P = Pax[i];
		if (P.St != EPx::Wait || P.Late || P.bAgent || P.bArr || P.Do == EDo::Aboard || !P.A.IsValid() || !Runs.IsValidIndex(P.Run)) continue;
		const FRun& R = Runs[P.Run];
		if (R.bArr || R.Gate != Gate || R.bGone || R.bOff || R.bNoShowGo) continue;
		if (PlanOf(P.A->GetActorLocation()).Y < F2Y * 0.5f) continue;   // (up on Floor 2, by the gates)
		const bool bReal = !R.bTest;
		if (bBestReal && !bReal) continue;
		const double At = P.BoardAt < 0.0 ? 1e9 : P.BoardAt;   // (the last to board: the one least missed)
		if ((bReal && !bBestReal) || At > BestAt) { Best = i; BestAt = At; bBestReal = bReal; }
	}
	if (Best == INDEX_NONE) { Why = FString::Printf(TEXT("nobody waiting on Floor 2 for a flight at gate %d"), Gate); return false; }
	const int32 Gi = WaitRoom(Gate);
	if (!Gates.IsValidIndex(Gi)) { Why = TEXT("no waiting room for that gate"); return false; }
	const FVector2D GateAt(Gates[Gi].Jw.X, Gates[Gi].Jw.Y);
	const uint8 Spots[3] = { PaxLateT::SpTaxFree, PaxLateT::SpBar, PaxLateT::SpFood };
	const TCHAR* Rooms[3] = { TEXT("F2-TAXFREE"), TEXT("F2-BAR"), TEXT("F2-FOOD") };
	TArray<TPair<float, uint8>> Cand;
	for (int32 k = 0; k < 3; ++k)
	{
		const int32 Ri = Map.Find(Rooms[k]); if (Ri == INDEX_NONE) continue;
		const FWalkMap::FPlace& Pl = Map.Places[Ri];
		const float D = FVector2D::Distance(FVector2D((Pl.X0 + Pl.X1) * 0.5f, (Pl.Z0 + Pl.Z1) * 0.5f), GateAt);
		Cand.Add(TPair<float, uint8>(D, Spots[k]));
	}
	if (!Cand.Num()) { Why = TEXT("no shop, bar or food court on the walking map"); return false; }
	// near: the nearest place under 70 m (the walk); far: the farthest (the run)
	Cand.Sort([bFar](const TPair<float, uint8>& X, const TPair<float, uint8>& Y) { return bFar ? X.Key > Y.Key : X.Key < Y.Key; });
	FPx& P = Pax[Best];
	FRun& R = Runs[P.Run];
	LateWho(P);
	bool bGone = false;
	for (const TPair<float, uint8>& C : Cand) if (LateGoTo(Best, C.Value)) { bGone = true; break; }
	if (!bGone) { Why = TEXT("no free way to a shop, bar or food court"); return false; }
	if (P.Seat != INDEX_NONE) { ASeats::Release(P.A.Get()); P.Seat = INDEX_NONE; }
	R.bLatePaged = true;   // (paged by the test, not by the flight's own call)
	LateTestI = Best;
	if (Missed >= 0) { P.bLateMissed = true; P.LateForce = int8(Missed); P.LateReact = P.T + 2.f; }
	Who = P.Who;
	ADP_LOG(TEXT("PaxLate: test - %s (%s) of %s at gate %d goes %s (%s)%s"), *P.Who, *P.Id, *R.Label, Gate, PaxLateT::SpotName(P.LateSpot), bFar ? TEXT("far") : TEXT("near"),
		Missed < 0 ? TEXT("") : Missed == 0 ? TEXT(", will miss it and take it calmly") : Missed == 1 ? TEXT(", will miss it and be angry at themselves") : TEXT(", will miss it and shout"));
	return true;
}

bool APaxFlow::TestPage(int32 Gate, FString& Who)
{
	// the page now for the test's late ones of that gate (each hears it a few seconds later and goes)
	TArray<FString> Paged; FString Flight;
	for (FPx& P : Pax)
	{
		if (P.Late != 1 || P.St == EPx::Gone || !P.A.IsValid() || P.LateReact >= 0.f || P.bLateMissed || !Runs.IsValidIndex(P.Run)) continue;
		const FRun& R = Runs[P.Run];
		if (R.Gate != Gate || R.bArr) continue;
		Paged.Add(P.Who); Flight = R.Label;
		P.LateReact = P.T + Rng.FRandRange(3.f, 6.f);
	}
	if (!Paged.Num()) return false;
	Who = Paged[0];
	for (int32 k = 1; k < Paged.Num(); ++k) Who += (k == Paged.Num() - 1 ? TEXT(" and ") : TEXT(", ")) + Paged[k];
	AADPHUD::Announce(PaxLateT::PageWords(Who, Flight, Gate), 2);
	ADP_LOG(TEXT("PaxLate: test - %s paged for %s at gate %d"), *Who, *Flight, Gate);
	return true;
}

AActor* APaxFlow::TestLateActor(FString& Who) const
{
	if (!Pax.IsValidIndex(LateTestI)) return nullptr;
	const FPx& P = Pax[LateTestI];
	if (P.Late < 1 || P.Late > 4 || !P.A.IsValid()) return nullptr;   // (on the way, at the gate, made it or too late: still the one to film)
	Who = P.Who;
	return P.A.Get();
}

#pragma region VoiceTestArrival
// (the voice test, owner 2026-11-29: the late aircraft rolls in to gate 4 - the agent's line, the waiting passengers cheer,
//  then they board through the docked jetway; PerfViews "cheer", "boardgo", "gatewin")
int32 APaxFlow::TestBoardGo(int32 Gate, float Gap)
{
	int32 k = 0;
	for (FPx& P : Pax)
	{
		if (P.St == EPx::Gone || P.bArr || !Runs.IsValidIndex(P.Run)) continue;
		const FRun& R = Runs[P.Run];
		if (!R.bTest || R.Gate != Gate || !R.Key.StartsWith(TEXT("T:VIEW")) || P.St == EPx::Jetway || P.St == EPx::Call) continue;
		P.BoardAt = RealT + 1.0 + (k++) * FMath::Max(Gap, 0.5f);
	}
	ADP_LOG(TEXT("PaxFlow: %d waiting passengers at gate %d go to board, one every %.1f s (through the jetway once docked)"), k, Gate, FMath::Max(Gap, 0.5f));
	return k;
}

bool APaxFlow::TestCheer(int32 Gate, const FString& Words, const TArray<FString>& Cheers, FString& Why)
{
	const FAgent* Ag = AgentAt(Gate); AActor* AgA = AgentActor(Ag);
	if (!Ag || !AgA) { Why = FString::Printf(TEXT("no gate agent of yours at gate %d"), Gate); return false; }
	AgentSay(Ag, AgA, Words);
	const FVector From = AgA->GetActorLocation();
	TArray<TPair<double, int32>> Near;
	for (int32 i = 0; i < Pax.Num(); ++i)
	{
		const FPx& P = Pax[i];
		if (P.St == EPx::Gone || P.bArr || P.Late || !P.A.IsValid() || P.A->IsHidden() || !Runs.IsValidIndex(P.Run) || Runs[P.Run].Gate != Gate) continue;
		if (P.St != EPx::Wait && P.St != EPx::Seated && P.St != EPx::Lean && P.St != EPx::Call) continue;
		Near.Add(TPair<double, int32>(FVector::DistSquared(P.A->GetActorLocation(), From), i));
	}
	Near.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
	int32 Said = 0;
	for (int32 k = 0; k < Cheers.Num() && k < Near.Num(); ++k)
	{
		const FPx& P = Pax[Near[k].Value];
		// (glad: lively, not shouting; the first a breath after the agent, each next one a little later - they overlap)
		ADPCrewVoice::Reply(P.A.Get(), AgA, Cheers[k], ADPCrewVoice::VoiceFor(P.Id, P.bFemale, P.Age, P.Name), 0.7f, 0.25f + 0.55f * k);
		ADP_LOG(TEXT("PaxGate: %s, waiting at gate %d, cheers: %s"), *P.Name, Gate, *Cheers[k]);
		++Said;
	}
	if (Said < Cheers.Num()) Why = FString::Printf(TEXT("only %d waiting passengers to cheer"), Said);
	return true;
}

bool APaxFlow::TestGateSpots(int32 Gate, TArray<FVector>& Cams, FVector& Out) const
{
	const int32 Gi = GateRoom(Gate);
	if (!Gates.IsValidIndex(Gi) || Gates[Gi].N != Gate) return false;
	const FGate& G = Gates[Gi]; const float H = (G.bF2 ? F2Y : 0.f) + 1.75f;
	Out = (PW(G.Jw.X, H, G.Jw.Y + 10.f) - PW(G.Jw.X, H, G.Jw.Y)).GetSafeNormal2D();   // (plan z up: out to the apron)
	// (behind the passengers TestBoard puts in rows from 5 m before the door: 10 - 15 m back, a little to one side)
	for (float Dz : {11.5f, 13.f, 10.f, 15.f}) for (float Dx : {2.5f, -2.5f, 4.f, -4.f, 0.f})
	{
		const FVector C = PW(G.Jw.X + Dx, H, G.Jw.Y - Dz);
		if (!G.Box.bIsValid || G.Box.IsInside(FVector2D(C.X, C.Y))) Cams.Add(C);
	}
	return Cams.Num() > 0;
}
#pragma endregion
