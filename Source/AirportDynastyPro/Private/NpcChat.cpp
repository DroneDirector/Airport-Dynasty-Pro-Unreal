// The short conversations between people (NpcChat.h).
#include "NpcChat.h"
#include "ADPLog.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "People.h"
#include "PerfLog.h"
#include "TalkLook.h"
#include "CrewVoice.h"
#include "Chatterbox.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	constexpr int32 ChatMost = 3;            // (never more at once: the voices are not flooded)
	constexpr float ChatNear = 250.f;        // (cm between the two of them to begin)
	constexpr float ChatPart = 400.f;        // (further apart than this and it is over)
	constexpr double ChatLookIn = 3.0;       // (how often a new pair is looked for, real s)
	constexpr int32 ChatSeen = 40;           // (how many people near you are weighed at a time)
	constexpr double ChatAgainAfter = 45.0;  // (a person who just talked waits this long before the next conversation, real s)
	constexpr double ScriptOwnFor = 900.0;   // (a person never has the same conversation twice within 15 minutes)
	constexpr double ScriptHeardFor = 240.0; // (nor does anyone near you have it again within 4 minutes)

	/** Who is talking: two passengers, a passenger and a member of staff (the passenger starts), two of the staff. */
	enum class EChatKind : uint8 { PaxPax = 0, PaxStaff = 1, StaffStaff = 2 };

	/** A conversation as it is said, line by line, the two of them taking turns (the first line is the first one's). */
	struct FChatScript { EChatKind Kind; int32 Num; const TCHAR* L[6]; };

	// Everyday small talk only - nothing about you, nothing a person could not know, nothing tied to a season or to a
	// place in the terminal that may not be there. Each one a real exchange: a question gets its answer, a remark its reply.
	const FChatScript ChatScripts[] = {
		// passenger <-> passenger
		{EChatKind::PaxPax, 2, {TEXT("Have you looked at the board? Ours is still on time."), TEXT("Good. I hate running for a gate.")}},
		{EChatKind::PaxPax, 4, {TEXT("The queue at security was long this morning."), TEXT("Twenty minutes for me."), TEXT("At least it keeps moving."), TEXT("It usually does here.")}},
		{EChatKind::PaxPax, 4, {TEXT("Do you know anywhere decent for a coffee?"), TEXT("There is a cafe past the shops, I think."), TEXT("Thank you, I have an hour to fill."), TEXT("So have I. Better than sitting at the gate.")}},
		{EChatKind::PaxPax, 4, {TEXT("Did you see the mountains on the way in?"), TEXT("Yes, the whole valley was clear."), TEXT("It is my first time here."), TEXT("You picked a good day for it.")}},
		{EChatKind::PaxPax, 3, {TEXT("Did you check a bag in?"), TEXT("Only hand luggage. Never again with a big suitcase."), TEXT("Very sensible.")}},
		{EChatKind::PaxPax, 3, {TEXT("My son is meeting me at the other end."), TEXT("That is something to look forward to."), TEXT("It is. I have not seen him since the spring.")}},
		{EChatKind::PaxPax, 3, {TEXT("It is warm in here."), TEXT("They always have the heating too high."), TEXT("I will take my coat off, then.")}},
		{EChatKind::PaxPax, 3, {TEXT("Any idea which gate it is?"), TEXT("They have not put it up yet."), TEXT("Half an hour to go and still nothing.")}},
		{EChatKind::PaxPax, 2, {TEXT("Shall we sit down over there?"), TEXT("Yes, my feet have had enough.")}},
		{EChatKind::PaxPax, 5, {TEXT("Were you here for work?"), TEXT("Three days of meetings, and I saw nothing but a hotel."), TEXT("That is a shame, it is beautiful outside."), TEXT("Next time I will stay the weekend."), TEXT("You should.")}},
		// passenger <-> staff (the passenger speaks first)
		{EChatKind::PaxStaff, 4, {TEXT("Excuse me, which way are the gates?"), TEXT("Follow the signs, it is not far."), TEXT("Thank you very much."), TEXT("Enjoy your flight.")}},
		{EChatKind::PaxStaff, 3, {TEXT("Do you know if the flight is delayed?"), TEXT("Nothing on my screen, so it should go on time."), TEXT("That is a relief.")}},
		{EChatKind::PaxStaff, 3, {TEXT("Where can I fill a water bottle?"), TEXT("By the toilets, there is a tap on the wall."), TEXT("Perfect, thank you.")}},
		{EChatKind::PaxStaff, 4, {TEXT("Busy day for you?"), TEXT("Three departures in the next hour, so yes."), TEXT("I will keep out of your way, then."), TEXT("You are no trouble at all.")}},
		{EChatKind::PaxStaff, 2, {TEXT("Is it always this cold outside?"), TEXT("Up here in the mountains, yes. You get used to it.")}},
		// staff <-> staff
		{EChatKind::StaffStaff, 3, {TEXT("How is your shift going?"), TEXT("Quiet so far. The afternoon will be worse."), TEXT("It always is.")}},
		{EChatKind::StaffStaff, 3, {TEXT("Did the catering truck turn up?"), TEXT("Ten minutes late, but it is loading now."), TEXT("Good, we still have time.")}},
		{EChatKind::StaffStaff, 3, {TEXT("Coffee when you are finished?"), TEXT("If the turn-round holds, yes."), TEXT("I will keep one warm for you.")}},
		{EChatKind::StaffStaff, 4, {TEXT("The wind is picking up out there."), TEXT("They said it would by three."), TEXT("I will get the cones in."), TEXT("Thanks.")}},
		{EChatKind::StaffStaff, 2, {TEXT("Is the stand clear for the next one?"), TEXT("Chocks and cones are away already.")}},
		{EChatKind::StaffStaff, 3, {TEXT("Who is on the late shift with you?"), TEXT("Nobody yet. They are still working it out."), TEXT("Good luck with that.")}},
	};

	// Breaking off (owner 12-01: their schedule wins - when one of them has to go, they say so politely and the other
	// lets them go): what the one leaving says, and the other's answer.
	const TCHAR* PartPax[] = {TEXT("Sorry, I have to go now."), TEXT("Oh, I must be off. Nice talking to you."), TEXT("Excuse me, I need to get going.")};
	const TCHAR* PartStaff[] = {TEXT("Sorry, I am needed. Talk later."), TEXT("That is me called away. See you."), TEXT("I have to get back to work, excuse me.")};
	const TCHAR* LetPax[] = {TEXT("Of course. Have a good trip."), TEXT("Go ahead. Safe travels."), TEXT("No problem. Take care.")};
	const TCHAR* LetStaff[] = {TEXT("Of course, see you later."), TEXT("No problem, go ahead."), TEXT("Sure. Off you go.")};

	/** A conversation going on: the two of them, which lines, how far it has got, the line now on its way. */
	struct FChatNow
	{
		TWeakObjectPtr<AActor> Who[2];
		TWeakObjectPtr<USkeletalMeshComponent> Body[2];
		bool bStaff[2] = {false, false};
		int32 Seated[2] = {0, 0};
		const FChatScript* Script = nullptr;
		int32 At = 0;              // the next line of the script
		// the last line asked: who, what, when, and whether it has begun to play (its speaker's end time moved on)
		int32 Cur = -1; FString CurLine; double CurAsked = 0.0, CurEnd0 = 0.0, CurEnd = 0.0; bool bCurOn = false;
		double NextTry = 0.0, StuckSince = 0.0;
		int32 Leaver = -1;         // breaking off: who has to go (-1 not)
		int32 PartStep = 0;        // 0 their goodbye still to say, 1 the other's answer still to say, 2 all said
	};
	TArray<FChatNow> GChats;
	double GLookAt = 0.0;          // (the next look for a pair, real s; 0 = set on the first tick)
	FRandomStream GRng(0x6ea7);

	/** What a person has said lately (never the same conversation twice soon, never the same goodbye twice running). */
	struct FChatMemory { double LastChat = -1e9; TMap<const FChatScript*, double> Had; const TCHAR* LastPart = nullptr; };
	TMap<TWeakObjectPtr<const AActor>, FChatMemory> GChatMem;
	struct FHeardChat { const FChatScript* S; double T; };
	TArray<FHeardChat> GChatHeard;

	FChatMemory& MemOf(const AActor* A)
	{
		if (GChatMem.Num() > 256) for (auto It = GChatMem.CreateIterator(); It; ++It) if (!It->Key.IsValid()) It.RemoveCurrent();
		return GChatMem.FindOrAdd(TWeakObjectPtr<const AActor>(A));
	}

	bool InAChat(const AActor* A)
	{
		for (const FChatNow& C : GChats)
			if (C.Who[0].Get() == A || C.Who[1].Get() == A) return true;
		return false;
	}

	/** The way a person faces (a MetaHuman faces along its actor's +Y). */
	FVector FacingOf(const AActor* A)
	{
		FVector F = A->GetActorRightVector(); F.Z = 0.f;
		return F.GetSafeNormal();
	}

	/** Turns a person towards the other one, never a snap - a seated one keeps their seat and only turns the head. */
	void TurnToOther(AADPPeople* P, AActor* A, const AActor* At, float Dt, bool bSeated)
	{
		if (!P || !A || !At || bSeated) return;
		FVector Want = At->GetActorLocation() - A->GetActorLocation(); Want.Z = 0.f;
		if (!Want.Normalize()) return;
		const FVector Now = FacingOf(A);
		const FVector D = Now.IsNearlyZero() ? Want : FMath::VInterpNormalRotationTo(Now, Want, Dt, 150.f);
		P->TurnTo(A, A->GetActorLocation() + D * 200.f);
	}

	void EndChat(int32 I, const TCHAR* Why)
	{
		if (!GChats.IsValidIndex(I)) return;
		FChatNow& C = GChats[I];
		const double Tn = FPlatformTime::Seconds();
		for (int32 K = 0; K < 2; ++K) if (AActor* A = C.Who[K].Get()) { ADPTalkLook::Unpair(A); MemOf(A).LastChat = Tn; }
		ADP_LOG(TEXT("NpcChat: a conversation ends (%s), %d still going"), Why, GChats.Num() - 1);
		GChats.RemoveAt(I);
	}

	/** Asks Chatterbox to make line N of the chat ahead (nothing if pre-made or already made). */
	void PrepareAt(AADPPeople* P, const FChatNow& C, int32 N)
	{
		if (!C.Script || N < 0 || N >= C.Script->Num) return;
		AActor* B = C.Who[N % 2].Get();
		AADPPeople::FWho* WB = B ? P->Find(B) : nullptr;
		if (WB) ADPCrewVoice::PrepareLine(B, C.Script->L[N], ADPCrewVoice::VoiceFor(WB->Name, WB->bFemale, WB->Age), ADPCrewVoice::EMood::Calm, false);
	}

	/** Says a line as this person in a conversation (Chatterbox only, after the other one's line - CrewVoice SayChat). */
	bool AskLine(AADPPeople* P, FChatNow& C, int32 K, const FString& Line, double Tn)
	{
		AActor* A = C.Who[K].Get();
		AADPPeople::FWho* W = A ? P->Find(A) : nullptr;
		if (!W) return false;
		const AActor* After = C.Cur >= 0 ? C.Who[C.Cur].Get() : nullptr;
		if (After == A) After = nullptr;   // (their own line before: only asked once it has ended - see Tick)
		// the gap a person leaves before answering (quick after a question, a beat longer after a remark)
		const bool bQuestion = C.CurLine.EndsWith(TEXT("?"));
		const float Gap = bQuestion ? GRng.FRandRange(0.2f, 0.45f) : GRng.FRandRange(0.35f, 0.7f);
		const FString Voice = ADPCrewVoice::VoiceFor(W->Name, W->bFemale, W->Age);
		bool bW = false; double End0 = 0.0; ADPCrewVoice::SpeechOf(A, bW, End0);
		if (!ADPCrewVoice::SayChat(A, After, Line, Voice, ADPCrewVoice::EMood::Calm, Gap)) return false;
		ADP_LOG(TEXT("People: %s says (calm, conversation): %s"), *W->First, *Line);
		C.Cur = K; C.CurLine = Line; C.CurAsked = Tn; C.CurEnd0 = End0; C.CurEnd = End0; C.bCurOn = false; C.StuckSince = 0.0;
		PrepareAt(P, C, C.At + 1);   // (owner 12-01: the next line is made while this one plays)
		return true;
	}

	/** The subtitle of a conversation line, from when its voice begins until it ends (only what you could hear). */
	void ShowLine(AADPPeople* P, const FChatNow& C, double Tn)
	{
		AActor* A = C.Who[C.Cur].Get();
		if (!A || P->MenuOpen() || !P->CanHear(A->GetActorLocation())) return;
		const AADPPeople::FWho* W = P->Find(A);
		P->SubWho = !W ? FString(TEXT("?")) : W->Role == TEXT("police") ? FString(TEXT("Police")) : W->Role == TEXT("security") ? FString(TEXT("Security")) : W->First;
		P->SubLine = C.CurLine; P->SubTone = AADPPeople::ETone::Calm;
		P->SubT = FMath::Max(float(C.CurEnd - Tn) + 0.4f, 1.f);
	}

	/** Follows the line now on its way: begun (subtitle on), played out, or dropped by the voice. */
	enum class EChatLine : uint8 { NoLine, Waiting, Playing, Over, Dropped };
	EChatLine FollowLine(AADPPeople* P, FChatNow& C, double Tn)
	{
		if (C.Cur < 0) return EChatLine::NoLine;
		AActor* A = C.Who[C.Cur].Get();
		if (!A) return EChatLine::Dropped;
		bool bW = false; double End = 0.0; ADPCrewVoice::SpeechOf(A, bW, End);
		C.CurEnd = End;
		if (!C.bCurOn && End > C.CurEnd0 + 1e-3) { C.bCurOn = true; ShowLine(P, C, Tn); }
		if (C.bCurOn && P->SubLine == C.CurLine && (bW || Tn < End)) P->SubT = FMath::Max(P->SubT, float(End - Tn) + 0.4f);
		if (!C.bCurOn)
		{
			if ((!bW && Tn - C.CurAsked > 0.5) || Tn - C.CurAsked > 25.0) return EChatLine::Dropped;   // (no voice for it)
			return EChatLine::Waiting;
		}
		return bW || Tn < End ? EChatLine::Playing : EChatLine::Over;
	}

	/** A conversation for these two: of their kind, not had by either of them lately, not heard near you lately. */
	const FChatScript* PickScript(EChatKind Kind, const AActor* A, const AActor* B, double Tn)
	{
		GChatHeard.RemoveAll([Tn](const FHeardChat& H) { return Tn - H.T > ScriptHeardFor; });
		const FChatMemory& Ma = MemOf(A); const FChatMemory& Mb = MemOf(B);
		TArray<const FChatScript*, TInlineAllocator<24>> Fits;
		for (const FChatScript& S : ChatScripts)
		{
			if (S.Kind != Kind) continue;
			const double* Ta = Ma.Had.Find(&S); const double* Tb = Mb.Had.Find(&S);
			if ((Ta && Tn - *Ta < ScriptOwnFor) || (Tb && Tn - *Tb < ScriptOwnFor)) continue;
			if (GChatHeard.ContainsByPredicate([&S](const FHeardChat& H) { return H.S == &S; })) continue;
			Fits.Add(&S);
		}
		return Fits.Num() ? Fits[GRng.RandRange(0, Fits.Num() - 1)] : nullptr;
	}

	/** A goodbye not said by this person last time. */
	const TCHAR* PickPart(const TCHAR* const* Lines, int32 N, const AActor* A)
	{
		FChatMemory& M = MemOf(A);
		int32 I = GRng.RandRange(0, N - 1);
		if (Lines[I] == M.LastPart) I = (I + 1) % N;
		M.LastPart = Lines[I];
		return Lines[I];
	}

	/** A pair that could talk: on their feet or seated, close, roughly facing, on the same floor, both free. */
	void FindPair(AADPPeople* P, double Tn)
	{
		const TArray<AADPPeople::FWho>& All = P->Everyone();
		struct FCand { AActor* A; USkeletalMeshComponent* Body; FVector At; bool bStaff; int32 Seated; };
		TArray<FCand, TInlineAllocator<ChatSeen>> Cand;
		const int32 N = All.Num();
		if (N < 2) return;
		const int32 From = GRng.RandRange(0, N - 1);
		for (int32 K = 0; K < N && Cand.Num() < ChatSeen; ++K)
		{
			const AADPPeople::FWho& W = All[(From + K) % N];
			AActor* A = W.A.Get();
			if (!A || !W.Body || W.bUnruly || InAChat(A)) continue;
			const FVector At = A->GetActorLocation();
			if (!P->CanHear(At)) continue;             // (only what you could hear)
			const FChatMemory* M = GChatMem.Find(TWeakObjectPtr<const AActor>(A));
			if (M && Tn - M->LastChat < ChatAgainAfter) continue;   // (they just talked with somebody)
			const int32 St = P->ChatState(A);
			if (St == 0) continue;
			Cand.Add({A, W.Body, At, W.Role != TEXT("passenger"), St == 2 ? 1 : 0});
		}
		for (int32 I = 0; I < Cand.Num(); ++I)
			for (int32 J = I + 1; J < Cand.Num(); ++J)
			{
				const FCand& X = Cand[I]; const FCand& Y = Cand[J];
				if (FMath::Abs(X.At.Z - Y.At.Z) > 120.f) continue;                 // (the same floor)
				const float D = FVector::Dist2D(X.At, Y.At);
				if (D > ChatNear || D < 55.f) continue;
				// roughly facing: whoever is on their feet has the other one in front of them (a seated one turns the head)
				FVector XY = Y.At - X.At; XY.Z = 0.f; XY.Normalize();
				if (!X.Seated && FVector::DotProduct(FacingOf(X.A), XY) < 0.f) continue;
				if (!Y.Seated && FVector::DotProduct(FacingOf(Y.A), -XY) < 0.f) continue;
				// who is talking, and a conversation of that kind neither of them had lately
				const EChatKind Kind = X.bStaff && Y.bStaff ? EChatKind::StaffStaff : (X.bStaff != Y.bStaff ? EChatKind::PaxStaff : EChatKind::PaxPax);
				const FChatScript* S = PickScript(Kind, X.A, Y.A, Tn);
				if (!S) continue;
				// a passenger starts the one with a member of staff (they are the one with the question)
				const bool bSwap = Kind == EChatKind::PaxStaff ? X.bStaff : GRng.FRand() < 0.5f;
				const FCand& A1 = bSwap ? Y : X; const FCand& A2 = bSwap ? X : Y;
				FChatNow C;
				C.Who[0] = A1.A; C.Who[1] = A2.A; C.Body[0] = A1.Body; C.Body[1] = A2.Body;
				C.bStaff[0] = A1.bStaff; C.bStaff[1] = A2.bStaff;
				C.Seated[0] = A1.Seated; C.Seated[1] = A2.Seated;
				C.Script = S; C.At = 0; C.NextTry = Tn + GRng.FRandRange(0.2f, 0.8f);
				GChats.Add(C);
				PrepareAt(P, C, 0);   // (owner 12-01: nobody opens their mouth before their line is there)
				MemOf(A1.A).Had.Add(S, Tn); MemOf(A2.A).Had.Add(S, Tn);
				GChatHeard.Add({S, Tn});
				ADPTalkLook::Pair(A1.A, A1.Body, A2.A, A2.Body);
				ADPTalkLook::Pair(A2.A, A2.Body, A1.A, A1.Body);
				ADP_LOG(TEXT("NpcChat: two people start talking (kind %d, %d lines), %d going now"), (int32)Kind, S->Num, GChats.Num());
				return;
			}
	}

	/** One of them has to go (their flight, their job): the goodbye, the other's answer, then it is over. */
	void StepParting(AADPPeople* P, int32 I, double Tn)
	{
		FChatNow& C = GChats[I];
		const EChatLine Ln = FollowLine(P, C, Tn);
		const int32 Lv = C.Leaver, Ot = 1 - C.Leaver;
		if (C.PartStep == 0)
		{
			// the goodbye comes after the line now being said (their own one is said to its end first)
			if (C.Cur == Lv && (Ln == EChatLine::Waiting || Ln == EChatLine::Playing)) return;
			if (C.Cur == Ot && Ln == EChatLine::Waiting) return;
			if (Tn < C.NextTry) return;
			const TCHAR* Bye = C.bStaff[Lv] ? PickPart(PartStaff, UE_ARRAY_COUNT(PartStaff), C.Who[Lv].Get()) : PickPart(PartPax, UE_ARRAY_COUNT(PartPax), C.Who[Lv].Get());
			if (C.Cur == Lv) C.Cur = -1;   // (their own line is over: nothing to wait for)
			if (AskLine(P, C, Lv, Bye, Tn)) { C.PartStep = 1; return; }
			if (C.StuckSince <= 0.0) C.StuckSince = Tn;
			C.NextTry = Tn + 0.4;
			if (Tn - C.StuckSince > 3.0) EndChat(I, TEXT("one of them had to go; no voice free for the goodbye"));
			return;
		}
		if (C.PartStep == 1)
		{
			if (Ln == EChatLine::Waiting) return;
			AActor* O = C.Who[Ot].Get();
			if (Ln == EChatLine::Dropped || !O || P->ChatState(O) == 0) { EndChat(I, TEXT("one of them had to go")); return; }
			const TCHAR* Let = C.bStaff[Lv] ? PickPart(LetStaff, UE_ARRAY_COUNT(LetStaff), O) : PickPart(LetPax, UE_ARRAY_COUNT(LetPax), O);
			if (AskLine(P, C, Ot, Let, Tn)) { C.PartStep = 2; return; }
			if (C.StuckSince <= 0.0) C.StuckSince = Tn;
			if (Tn - C.StuckSince > 3.0) EndChat(I, TEXT("one of them had to go; no voice free for the answer"));
			return;
		}
		if (Ln == EChatLine::Waiting || Ln == EChatLine::Playing) return;
		EndChat(I, TEXT("one of them had to go and said goodbye"));
	}
}

namespace ADPNpcChat
{
int32 Running() { return GChats.Num(); }

bool Busy(const AActor* Who)
{
	if (!Who) return false;
	for (const FChatNow& C : GChats)   // (breaking off: nobody is held - the one leaving goes, the other is free)
		if ((C.Who[0].Get() == Who || C.Who[1].Get() == Who) && C.Leaver < 0) return true;
	return false;
}

void Drop()
{
	for (const FChatNow& C : GChats)
		for (int32 K = 0; K < 2; ++K) if (const AActor* A = C.Who[K].Get()) ADPTalkLook::Unpair(A);
	GChats.Reset();
	GChatMem.Reset(); GChatHeard.Reset();
	GLookAt = 0.0;
}

void Tick(UWorld* W, float Dt)
{
	AADPPeople* P = W ? AADPPeople::Get(W) : nullptr;
	if (!P) return;
	// the conversations keep real time (owner 12-01: one speaks, the other answers when that line has ended) - the
	// game's speed never hurries a voice
	const double Tn = FPlatformTime::Seconds();
	if (GLookAt <= 0.0) GLookAt = Tn + 5.0;   // (nothing in the first seconds of the airport)
	// the conversations going on (a handful at most, no scanning here)
	for (int32 I = GChats.Num() - 1; I >= 0; --I)
	{
		FChatNow& C = GChats[I];
		AActor* A = C.Who[0].Get(); AActor* B = C.Who[1].Get();
		if (!A || !B || !C.Body[0].IsValid() || !C.Body[1].IsValid()) { EndChat(I, TEXT("one of them is gone")); continue; }
		const FVector Mid = (A->GetActorLocation() + B->GetActorLocation()) * 0.5f;
		if (!P->CanHear(Mid)) { EndChat(I, TEXT("you are out of earshot")); continue; }   // (no voice is spent on it)
		if (C.Leaver >= 0) { StepParting(P, I, Tn); continue; }
		// still free? You talking to one of them or the conduct scene ends it at once; anything else (their flight,
		// their job) is their schedule: it wins, and they break off politely (owner 12-01)
		int32 Gone = -1;
		for (int32 K = 0; K < 2; ++K)
		{
			AActor* X = C.Who[K].Get();
			if (P->TalksToYou(X) || P->SceneOn()) { Gone = -2; break; }
			const int32 St = P->ChatState(X);
			if (St == 0) { if (Gone < 0) Gone = K; }
			else C.Seated[K] = St == 2 ? 1 : 0;
		}
		if (Gone == -2) { EndChat(I, TEXT("you talk to one of them")); continue; }
		if (Gone < 0 && FVector::Dist2D(A->GetActorLocation(), B->GetActorLocation()) > ChatPart) Gone = 1;   // (pulled apart)
		if (Gone >= 0)
		{
			C.Leaver = Gone; C.PartStep = 0; C.NextTry = Tn; C.StuckSince = 0.0;
			ADPTalkLook::Unpair(C.Who[Gone].Get());   // (the one leaving looks where they go)
			ADP_LOG(TEXT("NpcChat: %s has to go - the conversation breaks off politely"), *C.Who[Gone]->GetName());
			StepParting(P, I, Tn);
			continue;
		}
		TurnToOther(P, A, B, Dt, C.Seated[0] != 0);
		TurnToOther(P, B, A, Dt, C.Seated[1] != 0);
		const EChatLine Ln = FollowLine(P, C, Tn);
		if (Ln == EChatLine::Dropped) { EndChat(I, TEXT("a line could not be voiced (Chatterbox only)")); continue; }
		if (P->MenuOpen() || P->SceneOn()) continue;   // (your own talk keeps the subtitle to itself; they stay as they are)
		if (!C.Script || C.At >= C.Script->Num)
		{
			if (Ln == EChatLine::Over || Ln == EChatLine::NoLine) EndChat(I, TEXT("they said what they had to say"));
			continue;
		}
		// strict turns: the next line is asked once the last one has begun - it is made while that one plays and starts
		// a short breath after it has ended (CrewVoice SayChat); never two lines of one person on top of each other
		if (Ln == EChatLine::Waiting || Tn < C.NextTry) continue;
		const int32 Turn = C.At % 2;
		if (C.Cur == Turn && Ln == EChatLine::Playing) continue;
		if (AskLine(P, C, Turn, C.Script->L[C.At], Tn)) { ++C.At; continue; }
		// Chatterbox has no room just now (nearer speakers first): try again shortly; give up after a while
		if (C.StuckSince <= 0.0) C.StuckSince = Tn;
		C.NextTry = Tn + 0.4;
		if (Tn - C.StuckSince > 8.0) EndChat(I, TEXT("no voice free for them"));
	}
	// now and then: a new pair, if there is room for one and the voices are Chatterbox (owner 11-29: never Kokoro)
	if (Tn < GLookAt) return;
	GLookAt = Tn + ChatLookIn;
	if (GChats.Num() >= ChatMost || P->MenuOpen() || P->SceneOn()) return;
	if (!ADPChatterbox::IsReady() && ADPChatterbox::IsFailed()) return;   // (pre-made lines still play while it loads)
	ADP_PERF_SCOPE("npc chat: looking for two people to talk (every 3 s)", 2.f);
	FindPair(P, Tn);
}
}
