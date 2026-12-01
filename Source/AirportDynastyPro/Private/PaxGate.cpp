// Your gate agents (the "gate" role, ADPCrew.cpp): a hired person of yours on shift walks to the gate desk of each gate
// that is boarding (or has late passengers still to see), stands behind it facing the queue, speaks to the late ones in
// their own voice and walks away once the flight is closed and the late ones are seen to. Nobody hired or on shift: no
// body - the log says why. They are walkers of APaxFlow (no run: Run -1, bAgent), so they keep to the walking map, step
// round people and never pass through walls; they appear and go only where nobody sees it (ADPUnseen) - the terminal
// has no staff door onto the public side, so this is how they come in, the way the passengers do.
#include "PaxFlow.h"
#include "ADPLog.h"
#include "People.h"
#include "PeopleLayers.h"
#include "PaxNav.h"
#include "PaxAnimInstance.h"
#include "CrewVoice.h"
#include "Unseen.h"
#include "StaffPeople.h"
#include "Sim/ADPSim.h"
#include "Sim/ADPSimData.h"
#include "Sim/ADPCrew.h"
#include "Sim/ADPBoards.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

namespace PaxGateT
{
	constexpr float Every = 0.5f;        // (how often the gates are looked at, s)
	constexpr double Linger = 90.0;      // (after the last need: they stay this long, then go)
	constexpr float AppearAway = 1400.f; // (they appear at least this far from the desk, cm)
	constexpr float LeaveAway = 1500.f;  // (and walk at least this far away before they go)
	FString FirstOf(const FString& Name) { FString L, R; return Name.Split(TEXT(" "), &L, &R) ? L : Name; }
}

bool APaxFlow::AgentSpot(const FGate& G, const FVector& Away, float MinCm, FVector& Out) const
{
	UWorld* W = GetWorld();
	if (!W || !ADPUnseen::Budget()) return false;
	const AADPPeople* People = AADPPeople::Get(W);
	const float H = G.bF2 ? F2Y : 0.f;
	TArray<FVector2f> C;
	if (G.bF2) for (const float Dx : {18.f, -18.f, 26.f, -26.f, 34.f, -34.f, 44.f, -44.f, 56.f, -56.f}) for (const float Z : {60.f, 64.f}) C.Add(FVector2f(G.Desk.X + Dx, Z));   // (out on the walkway)
	for (const float Fx : {0.1f, 0.9f, 0.5f}) for (const float Fz : {0.15f, 0.5f}) C.Add(FVector2f(FMath::Lerp(G.Plan.X, G.Plan.Z, Fx), FMath::Lerp(G.Plan.Y, G.Plan.W, Fz)));   // (the room's far side)
	TArray<FVector> Pts;
	for (const FVector2f& Pc : C)
	{
		FVector N;
		if (!PaxNav::Nearest(W, PW(Pc.X, H, Pc.Y), 150.f, N)) continue;
		if (FVector::Dist2D(N, Away) < MinCm) continue;
		if (People && People->AnyoneNear(N, 140.f)) continue;
		if (!ADPUnseen::May(W, N)) continue;
		Pts.Reset();
		if (PaxNav::Path(W, N, Away, Pts) != PaxNav::Full) continue;   // (a real way on the walking map, or not there)
		Out = N; return true;
	}
	return false;
}

const APaxFlow::FAgent* APaxFlow::AgentAt(int32 Gate) const
{
	const int32 Gi = WaitRoom(Gate);
	return Agents.FindByPredicate([&](const FAgent& Ag) { return Ag.Gi == Gi && Ag.Phase == 2 && AgentActor(&Ag); });
}

void APaxFlow::AgentLook(int32 Gate, const AActor* Who, float Seconds)
{
	const int32 Gi = WaitRoom(Gate);
	for (FAgent& Ag : Agents) if (Ag.Gi == Gi && Ag.Phase == 2) { Ag.LookAt = Who; Ag.LookUntil = FMath::Max(Ag.LookUntil, RealT + Seconds); Ag.NeedT = FMath::Max(Ag.NeedT, RealT); }
}

void APaxFlow::AgentSay(const FAgent* Ag, AActor* Fallback, const FString& Words)
{
	if (!Ag) return;
	AActor* A = AgentActor(Ag);
	// (calm, whatever the passenger says: a low exaggeration, their own voice from their name and sex)
	LateSay(A ? A : Fallback, Words, ADPCrewVoice::VoiceFor(Ag->Name, Ag->bWoman), 0.35f);
	ADP_LOG(TEXT("PaxGate: %s, gate agent, speaks at the desk of %s"), *Ag->Name, Gates.IsValidIndex(Ag->Gi) ? *Gates[Ag->Gi].Room : TEXT("?"));
}

bool APaxFlow::AgentStatus(const UWorld* W, const FString& StaffId, FString& Doing, FString& Where)
{
	const APaxFlow* F = Find(W); if (!F) return false;
	const FAgent* Ag = F->Agents.FindByPredicate([&](const FAgent& X) { return X.Id == StaffId; });
	if (!Ag || !F->Gates.IsValidIndex(Ag->Gi)) return false;
	const int32 N = F->Gates[Ag->Gi].N;
	Doing = Ag->Phase == 0 ? TEXT("coming to the gate") : Ag->Phase == 1 ? TEXT("walking to the gate desk") : Ag->Phase == 2 ? TEXT("at the gate desk") : TEXT("done at the gate, going");
	Where = FString::Printf(TEXT("at gate %d"), N);
	return true;
}

void APaxFlow::StepAgent(int32 i, float Dt)
{
	FPx& P = Pax[i]; AActor* A = P.A.Get(); if (!A) return;
	if (P.bHubWalk)
	{
		if (Follow(P, A, Dt)) { P.bHubWalk = false; P.bHubAt = true; P.Way.Reset(); P.Wi = 0; }
		else Held(i, Dt);
		return;
	}
	const FAgent* Ag = Agents.FindByPredicate([i](const FAgent& X) { return X.Px == i; });
	const AActor* Look = Ag && Ag->LookUntil > RealT ? Ag->LookAt.Get() : nullptr;
	FVector Face = Look ? (Look->GetActorLocation() - A->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (Face.IsNearlyZero()) Face = FVector(0.f, 1.f, 0.f);   // (towards the queue: plan -z, the gate room's side of the desk)
	Idle(P, A, Dt, Ag && Ag->Phase == 2 ? &Face : nullptr);
}

void APaxFlow::AgentsTick(float Dt)
{
	AgentsIn -= Dt; if (AgentsIn > 0.f) return; AgentsIn = PaxGateT::Every;
	UWorld* W = GetWorld(); if (!W) return;
	// (a walk on the walking map's own way, corner by corner - a straight line could cut a wall; no way: they stay)
	auto WalkTo = [&](FPx& P, const FVector& To, bool bDesk) -> bool
	{
		AActor* A = P.A.Get(); if (!A) return false;
		TArray<FVector> Pts;
		if (PaxNav::Path(W, A->GetActorLocation(), To, Pts) != PaxNav::Full || Pts.Num() < 2) return false;
		P.Way.Reset(); P.Wi = 0;
		for (int32 k = 1; k < Pts.Num(); ++k) { FWp Wp; Wp.P = k == Pts.Num() - 1 ? To : Pts[k]; Wp.bNav = true; P.Way.Add(Wp); }
		if (bDesk) P.Way.Last().Face = FVector(0.f, 1.f, 0.f);
		P.bHubWalk = true; P.bHubAt = false; P.StuckAt = A->GetActorLocation(); P.StuckT = 0.f;
		return true;
	};
	// (owner 2026-11-29: the agent stands BEHIND the counter, on the staff side, facing the passengers - the desk as
	//  ATerminalFittings::Gate puts it: 2.6 m wide round x DX, 0.7 deep, its front at z PN-1.95, its back at PN-1.25, the
	//  chair at PN-0.7, the window wall at PN. A walking-map point that slid to the passengers' side is refused; the strip
	//  between the desk's back and the wall is tried along its length, beside the chair)
	auto BehindDesk = [&](const FGate& G, FVector& Out) -> bool
	{
		const float H = G.bF2 ? F2Y : 0.f, DX = G.Desk.X - 0.75f, PN = G.Plan.W, Back = PN - 1.25f;
		for (const float Dz : {0.65f, 0.75f, 0.55f, 0.85f}) for (const float Dx : {0.75f, -0.75f, 0.95f, -0.95f, 0.55f, -0.55f, 1.1f, -1.1f})
		{
			FVector D; if (!PaxNav::Nearest(W, PW(DX + Dx, H, PN - Dz), 35.f, D)) continue;
			const FVector Pl = PlanOf(D);
			if (Pl.Z > Back + 0.1f && Pl.Z < PN && FMath::Abs(Pl.X - DX) < 1.45f) { Out = D; return true; }
		}
		FVector D;
		if (PaxNav::Nearest(W, PW(G.Desk.X, H, G.Desk.Y), 80.f, D))
		{
			const FVector Pl = PlanOf(D);
			ADP_ERROR(TEXT("PaxGate: the walking map has no place behind the desk of %s (its back at z %.2f; the nearest walkable is %.2f %.2f, %s) - the agent stands there"),
				*G.Room, Back, Pl.X, Pl.Z, Pl.Z > Back ? TEXT("behind it") : TEXT("on the passengers' side"));
			Out = D; return true;
		}
		return false;
	};
	// the gate rooms that want their agent: a departure boarding and not yet closed, or late ones on the way / being told
	TMap<int32, int32> Want;
	for (int32 Ri = 0; Ri < Runs.Num(); ++Ri)
	{
		const FRun& R = Runs[Ri];
		if (R.bArr) continue;
		bool bLate = false;
		for (const FPx& X : Pax) if (X.St != EPx::Gone && X.Run == Ri && (X.Late == 2 || X.Late == 4)) { bLate = true; break; }
		int32 Why = 0;
		const bool bOpen = R.bCalled && !R.bOff && !R.bGone && !LateClosed(R, Why);
		if (!bOpen && !bLate) continue;
		const int32 Gi = WaitRoom(R.Gate);
		if (!Gates.IsValidIndex(Gi) || Gates[Gi].Desk.IsZero()) continue;
		if (!Want.Contains(Gi)) Want.Add(Gi, Ri);
	}
	for (FAgent& Ag : Agents) if (Want.Contains(Ag.Gi))
	{
		Ag.NeedT = RealT; Want.Remove(Ag.Gi);
		if (Ag.Phase == 3 && Pax.IsValidIndex(Ag.Px))   // (wanted again on the way out: back to the desk)
		{
			FPx& P = Pax[Ag.Px]; const FGate& G = Gates[Ag.Gi]; FVector D;
			if (P.A.IsValid() && BehindDesk(G, D) && WalkTo(P, D, true)) Ag.Phase = 1;
		}
	}
	// a person for each gate still without one: yours, here, on shift, not at another gate - the longest hired first
	if (Want.Num())
	{
		UADPSim* Sim = UADPSim::Get(this);
		UStaffPeople* Sp = UStaffPeople::Get(W);
		for (const TPair<int32, int32>& Wg : Want)
		{
			const FRun& R = Runs[Wg.Value];
			const FString Said = FString::Printf(TEXT("%d|%s"), Wg.Key, *R.Label);
			auto Why = [&](const TCHAR* Text) { if (!AgentSaid.Contains(Said)) { AgentSaid.Add(Said); ADP_LOG(TEXT("PaxGate: no gate agent at %s for %s - %s"), *Gates[Wg.Key].Room, *R.Label, Text); } };
			if (!Sim || !Sim->IsRunning()) { Why(TEXT("the simulation is not running")); continue; }
			const FDateTime Now = Sim->Now(); const FDateTime Lt = ADPBoards::Local(Now); const float Hr = Lt.GetHour() + Lt.GetMinute() / 60.f;
			const FString Here = ADPBoards::HereIcao();
			const FADPPerson* Best = nullptr; int32 Hired = 0;
			for (const FADPPerson& Pp : Sim->World.People)
			{
				if (Pp.AirlineId != UADPSim::Me() || Pp.Role != TEXT("gate") || Pp.Base != Here) continue;
				++Hired;
				if (Pp.Status != TEXT("on") || Pp.OffUntil > Now) continue;
				if (const ADPCrew::FShift* S = ADPCrew::Shift(Pp.Shift)) if (!ADPCrew::InShift(*S, Hr)) continue;
				if (Agents.ContainsByPredicate([&](const FAgent& X) { return X.Id == Pp.Id; })) continue;
				if (!Best || Pp.HiredAt < Best->HiredAt) Best = &Pp;
			}
			if (!Best) { Why(Hired ? TEXT("every gate agent you have is off shift, away or at another gate") : TEXT("you have hired no gate agent")); continue; }
			FString Face;
			if (!Sp || !Sp->FaceFor(Best->Id, Face) || Face.IsEmpty()) { Why(TEXT("no face could be given to your gate agent")); continue; }
			const TArray<FSoftObjectPath> Load = ADPLayers::Paths(Face);
			if (!Load.Num()) { Why(TEXT("your gate agent's face has no body parts")); continue; }
			FAgent& Ag = Agents.AddDefaulted_GetRef();
			Ag.Id = Best->Id; Ag.Name = Best->Name; Ag.Face = Face; Ag.bWoman = Best->bWoman; Ag.Gi = Wg.Key; Ag.NeedT = RealT;
			Ag.Load = UAssetManager::GetStreamableManager().RequestAsyncLoad(Load);
			ADP_LOG(TEXT("PaxGate: %s, your gate agent, goes to %s for %s"), *Ag.Name, *Gates[Ag.Gi].Room, *R.Label);
		}
	}
	// each agent: made unseen, to the desk, there, away, gone unseen
	for (int32 k = Agents.Num() - 1; k >= 0; --k)
	{
		FAgent& Ag = Agents[k];
		const FGate& G = Gates[Ag.Gi];
		if (Ag.Phase > 0 && (!Pax.IsValidIndex(Ag.Px) || !Pax[Ag.Px].A.IsValid() || !Pax[Ag.Px].bAgent)) { ADP_WARN(TEXT("PaxGate: %s's body is gone - off the gate"), *Ag.Name); Agents.RemoveAt(k); continue; }
		if (Ag.Phase == 0)
		{
			if (RealT - Ag.NeedT > PaxGateT::Linger) { ADP_LOG(TEXT("PaxGate: %s is no longer needed at %s before arriving"), *Ag.Name, *G.Room); Agents.RemoveAt(k); continue; }
			if ((Ag.Load.IsValid() && !Ag.Load->HasLoadCompleted()) || RealT < Ag.RetryT) continue;
			FVector Desk, At;
			if (!BehindDesk(G, Desk)) { Ag.RetryT = RealT + 10.0; ADP_WARN(TEXT("PaxGate: the walking map does not reach behind the desk of %s"), *G.Room); continue; }
			if (!AgentSpot(G, Desk, PaxGateT::AppearAway, At)) { Ag.RetryT = RealT + 3.0; continue; }   // (everywhere seen or taken: a moment later)
			AADPPeople* People = AADPPeople::Get(W); if (!People) continue;
			const FVector Dir = (Desk - At).GetSafeNormal2D();
			AActor* A = People->Spawn(Ag.Face, At, Dir.Rotation().Yaw - 90.f);
			if (!A) { Ag.RetryT = RealT + 10.0; ADP_WARN(TEXT("PaxGate: %s's body could not be made"), *Ag.Name); continue; }
			A->SetActorLocation(At);
			if (UStaffPeople* Sp = UStaffPeople::Get(W)) Sp->DressAs(A, Ag.Id);   // (the hire's own Look: hair, beard, clothes shade)
			const int32 i = NewPx(); FPx& P = Pax[i];
			P.Run = INDEX_NONE; P.bAgent = true; P.St = EPx::Coach; P.Id = FString::Printf(TEXT("agent-%s"), *Ag.Id); P.Name = Ag.Face; P.Who = Ag.Name; P.bFemale = Ag.bWoman;
			P.Stage = TEXT("your gate agent"); P.A = A;
			if (AADPPeople::FWho* Wh = People->Find(A)) { Wh->First = PaxGateT::FirstOf(Ag.Name); P.Body = Wh->Body; }
			UPaxAnimInstance::Install(P.Body.Get());
			TArray<USkeletalMeshComponent*> Sk; A->GetComponents<USkeletalMeshComponent>(Sk);
			for (USkeletalMeshComponent* S : Sk) { S->bEnableUpdateRateOptimizations = true; S->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered; }
			PaxNav::NoNav(A);
			P.Holder = NewObject<USceneComponent>(this); P.Holder->RegisterComponent(); Holders.Add(P.Holder);
			P.Pace = 128.f; P.Jit = FVector2D::ZeroVector; P.Order = Frame;
			if (!WalkTo(P, Desk, true)) { FWp Wp; Wp.P = At; P.Way.Add(Wp); P.bHubWalk = true; ADP_WARN(TEXT("PaxGate: no way from where %s appeared to the desk of %s - stays there"), *Ag.Name, *G.Room); }
			Ag.Px = i; Ag.Phase = 1; Ag.Load.Reset();
			ADP_LOG(TEXT("PaxGate: %s appears unseen %.0f m from the desk of %s and walks to it"), *Ag.Name, FVector::Dist2D(At, Desk) / 100.f, *G.Room);
			continue;
		}
		FPx& P = Pax[Ag.Px];
		if (Ag.Phase == 1 && P.bHubAt)
		{
			Ag.Phase = 2;
			const FVector Pl = P.A.IsValid() ? PlanOf(P.A->GetActorLocation()) : FVector::ZeroVector;
			ADP_LOG(TEXT("PaxGate: %s stands at the desk of %s, plan %.2f %.2f - %s"), *Ag.Name, *G.Room, Pl.X, Pl.Z, Pl.Z > G.Plan.W - 1.25f ? TEXT("behind the counter, facing the passengers") : TEXT("NOT behind the counter"));
		}
		else if (Ag.Phase == 2 && RealT - Ag.NeedT > PaxGateT::Linger && RealT > Ag.LookUntil && RealT >= Ag.RetryT)
		{
			FVector To;
			if (!AgentSpot(G, P.A->GetActorLocation(), PaxGateT::LeaveAway, To) || !WalkTo(P, To, false)) { Ag.RetryT = RealT + 6.0; continue; }
			Ag.Phase = 3;
			ADP_LOG(TEXT("PaxGate: %s is done at %s and walks away"), *Ag.Name, *G.Room);
		}
		else if (Ag.Phase == 3 && P.bHubAt && RealT >= Ag.RetryT && ADPUnseen::Budget())
		{
			if (ADPUnseen::Look(W, P.A->GetActorLocation()) == ADPUnseen::ESee::Seen)
			{
				FVector To; Ag.RetryT = RealT + 6.0;   // (seen there: on, to another place nobody sees)
				if (AgentSpot(G, P.A->GetActorLocation(), 600.f, To)) WalkTo(P, To, false);
				continue;
			}
			ADP_LOG(TEXT("PaxGate: %s leaves %s, unseen"), *Ag.Name, *G.Room);
			Finish(Ag.Px, TEXT("your gate agent - gone, unseen"));
			Agents.RemoveAt(k);
		}
	}
}
