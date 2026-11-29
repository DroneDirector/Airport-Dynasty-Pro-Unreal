// Lip sync for everyone who speaks (LipSync.h).
#include "LipSync.h"
#include "ADPLog.h"
#include "G2P.h"
#include "PerfLog.h"
#include "TalkLook.h"
#include "Animation/AnimCurveTypes.h"
#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace ADPLipSyncIn
{
	// ------------------------------------------------------------------ the mouth's channels and the visemes
	// (each channel one or more of the MetaHuman face's controls, the same value; names as the face's DNA has them)
	const TCHAR* const LsChNames[ADPLipSync::NumMouth][4] = {
		{TEXT("jawOpen")},
		{TEXT("mouthLipsTogetherUL"), TEXT("mouthLipsTogetherUR"), TEXT("mouthLipsTogetherDL"), TEXT("mouthLipsTogetherDR")},
		{TEXT("mouthLipsPurseUL"), TEXT("mouthLipsPurseUR"), TEXT("mouthLipsPurseDL"), TEXT("mouthLipsPurseDR")},
		{TEXT("mouthFunnelUL"), TEXT("mouthFunnelUR"), TEXT("mouthFunnelDL"), TEXT("mouthFunnelDR")},
		{TEXT("mouthCornerPullL"), TEXT("mouthCornerPullR")},
		{TEXT("mouthStretchL"), TEXT("mouthStretchR")},
		{TEXT("mouthLowerLipBiteL"), TEXT("mouthLowerLipBiteR")},
		{TEXT("mouthUpperLipRaiseL"), TEXT("mouthUpperLipRaiseR")},
		{TEXT("mouthLowerLipDepressL"), TEXT("mouthLowerLipDepressR")},
		{TEXT("tongueOut")},
		{TEXT("tongueTipUp")},
		{TEXT("mouthLipsPressL"), TEXT("mouthLipsPressR")},
		{TEXT("mouthCornerNarrowL"), TEXT("mouthCornerNarrowR")},
		{TEXT("mouthLowerLipRollInL"), TEXT("mouthLowerLipRollInR")}};
	enum EC : uint8 { ChJaw, ChTogether, ChPurse, ChFunnel, ChSmile, ChStretch, ChLowBite, ChUpRaise, ChLowDep, ChTongueOut, ChTongueUp, ChPress, ChNarrow, ChLowRoll };

	enum EV : uint8 { ViRest, ViAA, ViE, ViI, ViO, ViU, ViMBP, ViFV, ViTH, ViL, ViSZ, ViCHSH, ViR, ViWOO, ViDD, ViKK, ViNumV };
	struct FPose { uint8 C; float V; };
	/** Each viseme's shape: the jaw (scaled by the voice's loudness as it is said) and the lips and tongue. */
	const TArray<FPose>& LsShape(uint8 V)
	{
		static const TArray<FPose> T[ViNumV] = {
			{},                                                                                 // Rest: closed, as made
			{{ChJaw, 0.62f}, {ChLowDep, 0.25f}, {ChUpRaise, 0.08f}},                                  // AA  (father, cup, cat)
			{{ChJaw, 0.36f}, {ChSmile, 0.28f}, {ChStretch, 0.22f}, {ChLowDep, 0.18f}},                  // E   (bed, about)
			{{ChJaw, 0.2f}, {ChSmile, 0.48f}, {ChStretch, 0.32f}},                                    // I   (see, sit)
			{{ChJaw, 0.45f}, {ChFunnel, 0.55f}, {ChPurse, 0.15f}, {ChNarrow, 0.2f}},                    // O   (hot, law)
			{{ChJaw, 0.16f}, {ChPurse, 0.62f}, {ChFunnel, 0.32f}, {ChNarrow, 0.35f}},                   // U   (food, put)
			{{ChJaw, 0.02f}, {ChTogether, 0.9f}, {ChPress, 0.35f}, {ChLowRoll, 0.1f}},                  // M B P: closed
			{{ChJaw, 0.07f}, {ChLowBite, 0.65f}, {ChUpRaise, 0.22f}, {ChLowRoll, 0.2f}},                // F V: lip to teeth
			{{ChJaw, 0.15f}, {ChTongueOut, 0.45f}, {ChTongueUp, 0.2f}},                               // TH
			{{ChJaw, 0.3f}, {ChTongueUp, 0.7f}, {ChSmile, 0.1f}},                                     // L
			{{ChJaw, 0.07f}, {ChStretch, 0.28f}, {ChSmile, 0.2f}},                                    // S Z: teeth near
			{{ChJaw, 0.12f}, {ChFunnel, 0.45f}, {ChPurse, 0.22f}, {ChUpRaise, 0.18f}},                  // CH SH J ZH
			{{ChJaw, 0.2f}, {ChPurse, 0.32f}, {ChNarrow, 0.28f}},                                     // R
			{{ChJaw, 0.07f}, {ChPurse, 0.8f}, {ChNarrow, 0.45f}, {ChFunnel, 0.15f}},                    // W OO
			{{ChJaw, 0.17f}, {ChTongueUp, 0.42f}, {ChStretch, 0.1f}},                                 // T D N
			{{ChJaw, 0.24f}, {ChStretch, 0.08f}}};                                                  // K G NG H
		return T[V < ViNumV ? V : 0];
	}

	/** One sound of the words: its viseme and its share of the time; or a pause (punctuation). */
	struct FUnit { uint8 V = ViRest; float W = 0.f; bool bPause = false; };

	void LsAddV(TArray<FUnit>& U, uint8 V, float W) { FUnit X; X.V = V; X.W = W; U.Add(X); }
	void LsAddPause(TArray<FUnit>& U) { if (U.Num() && !U.Last().bPause) { FUnit X; X.bPause = true; U.Add(X); } }
	bool LsIsPause(TCHAR C) { return C == ',' || C == '.' || C == '!' || C == '?' || C == ';' || C == ':' || C == 0x2014 || C == 0x2013; }

	/** misaki's phonemes (G2P.cpp): IPA with A=eI, I=aI, W=aU, Y=oI, O=@U, Q=British oU; length and stress marks. */
	void LsFromPhonemes(const FString& P, TArray<FUnit>& U)
	{
		for (int32 i = 0; i < P.Len(); ++i)
		{
			const TCHAR C = P[i];
			switch (C)
			{
			case 0x02D0: if (U.Num() && !U.Last().bPause) U.Last().W += 0.5f; break;      // (long)
			case 0x02C8: case 0x02CC: break;                                               // (stress)
			case 0x00E6: case 'a': case 0x0251: case 0x028C: case 0x0250: LsAddV(U, ViAA, 1.f); break;
			case 0x0252: case 0x0254: LsAddV(U, ViO, 1.f); break;
			case 0x0259: case 0x1D4A: LsAddV(U, ViE, 0.7f); break;
			case 0x025C: case 0x025B: case 'e': LsAddV(U, ViE, 1.f); break;
			case 0x026A: case 'i': LsAddV(U, ViI, 0.9f); break;
			case 0x028A: case 'u': LsAddV(U, ViU, 0.95f); break;
			case 'A': LsAddV(U, ViE, 0.7f); LsAddV(U, ViI, 0.55f); break;
			case 'I': LsAddV(U, ViAA, 0.75f); LsAddV(U, ViI, 0.55f); break;
			case 'W': LsAddV(U, ViAA, 0.75f); LsAddV(U, ViU, 0.55f); break;
			case 'Y': LsAddV(U, ViO, 0.75f); LsAddV(U, ViI, 0.55f); break;
			case 'O': LsAddV(U, ViE, 0.6f); LsAddV(U, ViU, 0.6f); break;
			case 'Q': LsAddV(U, ViO, 0.65f); LsAddV(U, ViU, 0.6f); break;
			case 'p': case 'b': LsAddV(U, ViMBP, 0.55f); break;
			case 'm': LsAddV(U, ViMBP, 0.65f); break;
			case 'f': case 'v': LsAddV(U, ViFV, 0.75f); break;
			case 0x03B8: case 0x00F0: LsAddV(U, ViTH, 0.7f); break;
			case 'l': LsAddV(U, ViL, 0.65f); break;
			case 's': case 'z': LsAddV(U, ViSZ, 0.8f); break;
			case 0x0283: case 0x0292: case 0x02A7: case 0x02A4: LsAddV(U, ViCHSH, 0.8f); break;
			case 0x0279: case 'r': LsAddV(U, ViR, 0.65f); break;
			case 'w': LsAddV(U, ViWOO, 0.6f); break;
			case 'j': LsAddV(U, ViI, 0.45f); break;
			case 't': case 'd': case 'n': case 0x027E: LsAddV(U, ViDD, 0.55f); break;
			case 'k': case 'g': case 0x0261: case 0x014B: case 'h': case 0x0294: case 'x': LsAddV(U, ViKK, 0.55f); break;
			default: if (LsIsPause(C)) LsAddPause(U); break;   // (spaces, unknown marks: nothing of their own)
			}
		}
	}

	/** No dictionary: the spelling, by simple English letter rules. */
	void LsFromLetters(const FString& Text, TArray<FUnit>& U)
	{
		const FString S = Text.ToLower();
		auto At = [&S](int32 i, const TCHAR* D) { return S.Mid(i, FCString::Strlen(D)) == D; };
		for (int32 i = 0; i < S.Len(); ++i)
		{
			const TCHAR C = S[i];
			if (At(i, TEXT("tch"))) { LsAddV(U, ViCHSH, 0.8f); i += 2; continue; }
			if (At(i, TEXT("th"))) { LsAddV(U, ViTH, 0.7f); ++i; continue; }
			if (At(i, TEXT("sh")) || At(i, TEXT("ch"))) { LsAddV(U, ViCHSH, 0.8f); ++i; continue; }
			if (At(i, TEXT("ph"))) { LsAddV(U, ViFV, 0.75f); ++i; continue; }
			if (At(i, TEXT("wh"))) { LsAddV(U, ViWOO, 0.6f); ++i; continue; }
			if (At(i, TEXT("ng"))) { LsAddV(U, ViKK, 0.55f); ++i; continue; }
			if (At(i, TEXT("oo"))) { LsAddV(U, ViU, 1.2f); ++i; continue; }
			if (At(i, TEXT("ee")) || At(i, TEXT("ea"))) { LsAddV(U, ViI, 1.2f); ++i; continue; }
			if (At(i, TEXT("ou")) || At(i, TEXT("ow"))) { LsAddV(U, ViAA, 0.7f); LsAddV(U, ViU, 0.55f); ++i; continue; }
			if (At(i, TEXT("ai")) || At(i, TEXT("ay"))) { LsAddV(U, ViE, 0.7f); LsAddV(U, ViI, 0.55f); ++i; continue; }
			if (At(i, TEXT("oa")) || At(i, TEXT("oe"))) { LsAddV(U, ViO, 0.7f); LsAddV(U, ViU, 0.55f); ++i; continue; }
			if (i > 0 && S[i] == S[i - 1] && FChar::IsAlpha(C)) continue;   // (double letters: one sound)
			if (C == 'e' && (i + 1 >= S.Len() || !FChar::IsAlpha(S[i + 1])) && i > 0 && FChar::IsAlpha(S[i - 1])) continue;   // (silent end e)
			switch (C)
			{
			case 'a': LsAddV(U, ViAA, 1.f); break;
			case 'e': LsAddV(U, ViE, 0.9f); break;
			case 'i': case 'y': LsAddV(U, ViI, 0.9f); break;
			case 'o': LsAddV(U, ViO, 1.f); break;
			case 'u': LsAddV(U, ViU, 0.9f); break;
			case 'b': case 'p': LsAddV(U, ViMBP, 0.55f); break;
			case 'm': LsAddV(U, ViMBP, 0.65f); break;
			case 'f': case 'v': LsAddV(U, ViFV, 0.75f); break;
			case 'l': LsAddV(U, ViL, 0.65f); break;
			case 'r': LsAddV(U, ViR, 0.65f); break;
			case 'w': LsAddV(U, ViWOO, 0.6f); break;
			case 's': case 'z': case 'c': case 'x': LsAddV(U, ViSZ, 0.8f); break;
			case 'j': LsAddV(U, ViCHSH, 0.75f); break;
			case 't': case 'd': case 'n': LsAddV(U, ViDD, 0.55f); break;
			case 'k': case 'g': case 'q': case 'h': LsAddV(U, ViKK, 0.55f); break;
			default:
				if (FChar::IsDigit(C)) { LsAddV(U, ViE, 0.8f); LsAddV(U, ViDD, 0.5f); LsAddV(U, ViAA, 0.8f); }   // (a number: a word's worth)
				else if (LsIsPause(C)) LsAddPause(U);
				break;
			}
		}
	}

	// ------------------------------------------------------------------ the track: words over the sound
	constexpr int32 LsFps = 100;   // (10 ms frames)

	/** The mouth's channels for each 10 ms of the sound (worker thread). */
	TArray<float> LsMakeTrack(const TArray<int16>& Pcm, int32 Rate, const FString& Words, float Gain)
	{
		const int32 Hop = FMath::Max(1, Rate / LsFps), N = (Pcm.Num() + Hop - 1) / Hop;
		TArray<float> Out; Out.SetNumZeroed(N * ADPLipSync::NumMouth);
		if (N < 3) return Out;
		// the loudness of each 10 ms, against the line's own loud parts (its 90th percentile)
		TArray<float> Env; Env.SetNumZeroed(N);
		for (int32 F = 0; F < N; ++F)
		{
			double Sum = 0.0; const int32 A = F * Hop, B = FMath::Min(Pcm.Num(), A + Hop);
			for (int32 K = A; K < B; ++K) Sum += double(Pcm[K]) * Pcm[K];
			Env[F] = float(FMath::Sqrt(Sum / FMath::Max(1, B - A)));
		}
		TArray<float> Sorted = Env; Sorted.Sort();
		const float Ref = FMath::Max(Sorted[FMath::Clamp(int32(N * 0.9f), 0, N - 1)], 300.f);
		for (float& E : Env) E = FMath::Clamp(E / Ref, 0.f, 1.5f);
		// speech or silence: short gaps (< 60 ms, the stops inside words) bridged, short blips (< 40 ms) dropped
		TArray<bool> Sp; Sp.SetNumZeroed(N);
		for (int32 F = 0; F < N; ++F) Sp[F] = Env[F] > 0.1f;
		for (int32 F = 0; F < N;)
		{
			if (Sp[F]) { ++F; continue; }
			int32 G = F; while (G < N && !Sp[G]) ++G;
			if (F > 0 && G < N && G - F < 6) for (int32 K = F; K < G; ++K) Sp[K] = true;
			F = G;
		}
		for (int32 F = 0; F < N;)
		{
			if (!Sp[F]) { ++F; continue; }
			int32 G = F; while (G < N && Sp[G]) ++G;
			if (G - F < 4) for (int32 K = F; K < G; ++K) Sp[K] = false;
			F = G;
		}
		// the words' sounds, cut at their pauses into phrases
		TArray<FUnit> Units;
		bool bG2P = false;
		if (ADPG2P::Ready())
			for (const FString& Ph : ADPG2P::Phonemize(Words)) { LsFromPhonemes(Ph, Units); LsAddPause(Units); bG2P = true; }
		if (!Units.ContainsByPredicate([](const FUnit& X) { return !X.bPause; })) { Units.Reset(); LsFromLetters(Words, Units); bG2P = false; }
		if (!Units.ContainsByPredicate([](const FUnit& X) { return !X.bPause; }))
		{
			// (no words known: open and shaped by the sound alone, a syllable about every 120 ms)
			Units.Reset(); int32 Nsp = 0; for (const bool B : Sp) Nsp += B;
			static const uint8 Cyc[4] = {ViE, ViAA, ViDD, ViO};
			for (int32 K = 0; K < FMath::Max(1, Nsp / 12); ++K) LsAddV(Units, Cyc[K & 3], 1.f);
		}
		TArray<TArray<FUnit>> TextPh; TextPh.AddDefaulted();
		for (const FUnit& X : Units) { if (X.bPause) { if (TextPh.Last().Num()) TextPh.AddDefaulted(); } else TextPh.Last().Add(X); }
		if (!TextPh.Last().Num()) TextPh.Pop();
		// the sound's phrases: speech parted by silences of 150 ms or more
		TArray<TArray<int32>> AudPh;
		for (int32 F = 0, Quiet = 1000; F < N; ++F)
		{
			if (!Sp[F]) { ++Quiet; continue; }
			if (Quiet >= 15 || !AudPh.Num()) AudPh.AddDefaulted();
			AudPh.Last().Add(F); Quiet = 0;
		}
		if (!AudPh.Num() || !TextPh.Num()) return Out;
		// as many phrases in the words as in the sound: each to its own; else all the words over all the speech
		if (AudPh.Num() != TextPh.Num())
		{
			TArray<FUnit> All; for (const TArray<FUnit>& P : TextPh) All.Append(P);
			TextPh.Reset(); TextPh.Add(MoveTemp(All));
			TArray<int32> Fr; for (const TArray<int32>& P : AudPh) Fr.Append(P);
			AudPh.Reset(); AudPh.Add(MoveTemp(Fr));
		}
		// each speech frame its viseme (the sounds spread by their shares over the frames), the jaw by its loudness
		const float Wide = FMath::Clamp(1.f + 0.2f * FMath::Log2(FMath::Max(1.f, Gain)), 1.f, 1.35f);   // (shouting: wider)
		TArray<float> Raw; Raw.SetNumZeroed(N * ADPLipSync::NumMouth);
		for (int32 P = 0; P < AudPh.Num(); ++P)
		{
			const TArray<FUnit>& Us = TextPh[P]; const TArray<int32>& Fr = AudPh[P];
			float Tw = 0.f; for (const FUnit& X : Us) Tw += X.W;
			if (Tw <= 0.f) continue;
			int32 Ui = 0; float C1 = Us[0].W;
			for (int32 K = 0; K < Fr.Num(); ++K)
			{
				const float At = (K + 0.5f) / Fr.Num() * Tw;
				while (At > C1 && Ui + 1 < Us.Num()) C1 += Us[++Ui].W;
				const int32 F = Fr[K];
				float* V = &Raw[F * ADPLipSync::NumMouth];
				const float Gate = FMath::SmoothStep(0.05f, 0.25f, Env[F]);
				for (const FPose& Ps : LsShape(Us[Ui].V))
					V[Ps.C] = Ps.C == ChJaw ? Ps.V * (0.45f + 0.8f * Env[F]) * Wide * Gate : Ps.V * (Ps.C == ChTogether || Ps.C == ChPress ? 1.f : Gate);
			}
		}
		// eased into each other: about 70 ms of blend either way (a soft window over the frames); silence is the closed mouth
		static const float Kw[7] = {0.06f, 0.12f, 0.2f, 0.24f, 0.2f, 0.12f, 0.06f};
		for (int32 F = 0; F < N; ++F)
			for (int32 C = 0; C < ADPLipSync::NumMouth; ++C)
			{
				float S = 0.f;
				for (int32 K = -3; K <= 3; ++K) { const int32 G = F + K; if (G >= 0 && G < N) S += Kw[K + 3] * Raw[G * ADPLipSync::NumMouth + C]; }
				Out[F * ADPLipSync::NumMouth + C] = FMath::Clamp(S, 0.f, 1.f);
			}
		static bool bSaid = false;
		if (!bSaid) { bSaid = true; ADP_LOG(TEXT("Lip sync: first track %d frames, %d sounds from %s"), N, Units.Num(), bG2P ? TEXT("the dictionary's phonemes") : TEXT("the spelling")); }
		return Out;
	}

	// ------------------------------------------------------------------ the speakers' faces
	struct FTalker
	{
		TWeakObjectPtr<AActor> Who; TWeakObjectPtr<USkeletalMeshComponent> Face; TWeakObjectPtr<UTalkFaceAnim> Anim;
		TWeakObjectPtr<UAudioComponent> Sound;
		FName JawBone; bool bBone = false, bEnding = false;
		double Start = 0.0, Len = 0.0; float Fade = 1.f;
		TSharedPtr<TArray<float>> Track;   // (null until made)
		uint32 Serial = 0;
	};
	TArray<FTalker> GTalk;
	FTSTicker::FDelegateHandle GTick;
	TSet<FName> GWarned;
	uint32 GSerial = 0;

	void LsWarnOnce(const USkeletalMeshComponent* S, const AActor* Who, const TCHAR* Why)
	{
		const FName K = S && S->GetSkeletalMeshAsset() ? S->GetSkeletalMeshAsset()->GetFName() : (Who ? Who->GetClass()->GetFName() : NAME_None);
		if (GWarned.Contains(K)) return;
		GWarned.Add(K);
		ADP_WARN(TEXT("Lip sync: %s (%s) %s"), Who ? *Who->GetName() : TEXT("?"), *K.ToString(), Why);
	}

	/** Usable for us: no animation of its own (or the shared face animation), not posed from another. */
	bool LsFree(const USkeletalMeshComponent* S)
	{
		return S && S->IsRegistered() && S->GetSkeletalMeshAsset() && !S->LeaderPoseComponent.IsValid()
			&& (!S->GetAnimInstance() || Cast<UTalkFaceAnim>(S->GetAnimInstance()));
	}

	/** The speaker's face: on itself or on what rides on it (a built person on a walker). Game thread, one actor's parts. */
	USkeletalMeshComponent* LsFindFace(AActor* Who, FName& OutJaw, bool& bBone)
	{
		TArray<AActor*> Actors; Actors.Add(Who);
		TArray<AActor*> On; Who->GetAttachedActors(On, true, true); Actors.Append(On);
		USkeletalMeshComponent* Busy = nullptr; USkeletalMeshComponent* Any = nullptr;
		for (AActor* A : Actors)
		{
			TInlineComponentArray<USkeletalMeshComponent*> Sk(A);
			for (USkeletalMeshComponent* S : Sk)
				if (S->GetName().StartsWith(TEXT("Face")) && S->GetBoneIndex(TEXT("FACIAL_C_Jaw")) != INDEX_NONE)
				{
					if (!LsFree(S)) { Busy = S; continue; }
					bBone = !S->GetPostProcessInstance();   // (no rig logic to turn the controls into a face: its jaw bone)
					OutJaw = TEXT("FACIAL_C_Jaw");
					return S;
				}
				else if (!Any) Any = S;
		}
		if (Busy) { LsWarnOnce(Busy, Who, TEXT("has a face, but something else animates it - no moving mouth")); return nullptr; }
		static const TCHAR* const Jaws[] = {TEXT("FACIAL_C_Jaw"), TEXT("jaw"), TEXT("Jaw"), TEXT("jaw_01"), TEXT("Jaw_01"), TEXT("mixamorig:Jaw")};
		for (AActor* A : Actors)
		{
			TInlineComponentArray<USkeletalMeshComponent*> Sk(A);
			for (USkeletalMeshComponent* S : Sk)
				for (const TCHAR* J : Jaws)
					if (S->GetBoneIndex(J) != INDEX_NONE)
					{
						if (!LsFree(S)) { LsWarnOnce(S, Who, TEXT("has no mouth controls and its jaw bone is on an animated mesh - no moving mouth")); return nullptr; }
						LsWarnOnce(S, Who, TEXT("has no mouth controls - its jaw bone only"));
						OutJaw = J; bBone = true; return S;
					}
		}
		LsWarnOnce(Any, Who, TEXT("has no face with mouth controls and no jaw bone - no moving mouth"));
		return nullptr;
	}

	/** The face's shared animation on (false: not this frame, it is being animated just now). */
	bool LsTakeOn(FTalker& T)
	{
		USkeletalMeshComponent* S = T.Face.Get();
		if (!S) return false;
		UTalkFaceAnim* A = Cast<UTalkFaceAnim>(S->GetAnimInstance());
		if (!A)
		{
			if (S->GetAnimInstance() || S->IsRunningParallelEvaluation() || S->IsPostEvaluatingAnimation()) return false;
			S->SetAnimInstanceClass(UTalkFaceAnim::StaticClass());
			A = Cast<UTalkFaceAnim>(S->GetAnimInstance());
			if (!A) return false;
		}
		A->Users |= 2; A->JawBone = T.bBone ? T.JawBone : NAME_None;
		T.Anim = A;
		return true;
	}

	/** The mouth closed and the face given back if nobody else uses it (false: try again next frame). */
	bool LsGiveBack(FTalker& T)
	{
		UTalkFaceAnim* A = T.Anim.Get(); USkeletalMeshComponent* S = T.Face.Get();
		if (!A || !S || S->GetAnimInstance() != A) return true;
		FMemory::Memzero(A->Mouth, sizeof(A->Mouth)); A->JawDeg = 0.f; A->JawBone = NAME_None;
		A->Users &= ~uint8(2);
		if (A->Users) return true;   // (the eyes still look: TalkLook gives it back)
		if (S->IsRunningParallelEvaluation() || S->IsPostEvaluatingAnimation()) { A->Users |= 2; return false; }
		S->SetAnimInstanceClass(nullptr);
		return true;
	}

	bool LsStep(float Dt)
	{
		ADP_PERF_SCOPE("lip sync: the speakers' mouths", 1.f);
		for (int32 I = GTalk.Num() - 1; I >= 0; --I)
		{
			FTalker& T = GTalk[I];
			AActor* Who = T.Who.Get();
			if (!Who || !T.Face.IsValid() || !Who->GetWorld()) { GTalk.RemoveAtSwap(I); continue; }   // (the speaker has gone)
			const double Now = Who->GetWorld()->GetAudioTimeSeconds() - T.Start;
			if (!T.Anim.IsValid() || T.Face->GetAnimInstance() != T.Anim.Get())
				if (!LsTakeOn(T)) { if (Now > T.Len + 0.5) GTalk.RemoveAtSwap(I); continue; }   // (not free this frame; given up once the sound is over)
			UTalkFaceAnim* A = T.Anim.Get();
			const UAudioComponent* Ac = T.Sound.Get();
			if (!T.bEnding && (Now > T.Len + 0.05 || (Now > 0.2 && (!Ac || !Ac->IsPlaying())))) T.bEnding = true;   // (the sound has stopped)
			if (T.bEnding) T.Fade = FMath::Max(0.f, T.Fade - Dt / 0.12f);
			float V[ADPLipSync::NumMouth] = {};
			if (T.Track.IsValid() && T.Track->Num() >= ADPLipSync::NumMouth)
			{
				const int32 Nf = T.Track->Num() / ADPLipSync::NumMouth;
				const float Fp = FMath::Clamp(float(Now) * LsFps, 0.f, float(Nf - 1));
				const int32 F0 = int32(Fp), F1 = FMath::Min(F0 + 1, Nf - 1); const float S = Fp - F0;
				const float* P0 = &(*T.Track)[F0 * ADPLipSync::NumMouth]; const float* P1 = &(*T.Track)[F1 * ADPLipSync::NumMouth];
				for (int32 C = 0; C < ADPLipSync::NumMouth; ++C) V[C] = FMath::Lerp(P0[C], P1[C], S) * T.Fade;
			}
			if (T.bBone) { FMemory::Memzero(A->Mouth, sizeof(A->Mouth)); A->JawDeg = V[ChJaw] * 14.f; }   // (about 14 degrees wide open)
			else { FMemory::Memcpy(A->Mouth, V, sizeof(V)); A->JawDeg = 0.f; }
			if (T.bEnding && T.Fade <= 0.f && LsGiveBack(T)) GTalk.RemoveAtSwap(I);
		}
		if (GTalk.Num()) return true;
		GTick.Reset();
		return false;   // (nobody speaks: the ticker goes)
	}
}


namespace ADPLipSync
{
void Start(AActor* Speaker, const TArray<int16>& Pcm, int32 Rate, const FString& Words, float Gain, UAudioComponent* Sound)
{
	using namespace ADPLipSyncIn;
	if (!Speaker || !Speaker->GetWorld() || !Pcm.Num() || Rate <= 0) return;
	FTalker* T = GTalk.FindByPredicate([Speaker](const FTalker& X) { return X.Who.Get() == Speaker; });
	if (T && !T->Face.IsValid()) { GTalk.RemoveAt(T - GTalk.GetData()); T = nullptr; }   // (dressed anew since: its face again)
	if (!T)
	{
		FName Jw; bool bBone = false;
		USkeletalMeshComponent* Face = LsFindFace(Speaker, Jw, bBone);
		if (!Face) return;
		FTalker N; N.Who = Speaker; N.Face = Face; N.JawBone = Jw; N.bBone = bBone;
		T = &GTalk.Add_GetRef(N);
	}
	T->Sound = Sound; T->bEnding = false; T->Fade = 1.f; T->Track.Reset();
	T->Start = Speaker->GetWorld()->GetAudioTimeSeconds(); T->Len = Pcm.Num() / double(Rate);
	const uint32 Serial = T->Serial = ++GSerial;
	if (!GTick.IsValid()) GTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&LsStep));
	// the track made off the game thread (the dictionary may still be loading); the mouth follows from where the sound is by then
	TWeakObjectPtr<AActor> Wk(Speaker);
	Async(EAsyncExecution::ThreadPool, [Wk, Serial, Pcm, Rate, Words, Gain]()
	{
		TSharedPtr<TArray<float>> Tr = MakeShared<TArray<float>>(LsMakeTrack(Pcm, Rate, Words, Gain));
		AsyncTask(ENamedThreads::GameThread, [Wk, Serial, Tr]()
		{
			for (FTalker& X : GTalk) if (X.Serial == Serial && X.Who == Wk) { X.Track = Tr; return; }
		});
	});
}

void Stop(const AActor* Speaker)
{
	using namespace ADPLipSyncIn;
	for (FTalker& T : GTalk) if (T.Who.Get() == Speaker) T.bEnding = true;
}

void SetCurves(FBlendedCurve& Curve, const float* Mouth)
{
	using namespace ADPLipSyncIn;
	static TArray<FName> Nm[NumMouth];
	static bool bMade = [](){ for (int32 C = 0; C < NumMouth; ++C) for (const TCHAR* S : LsChNames[C]) if (S) Nm[C].Add(FName(*(FString(TEXT("CTRL_expressions_")) + S))); return true; }();
	(void)bMade;
	for (int32 C = 0; C < NumMouth; ++C) for (const FName& N : Nm[C]) Curve.Set(N, FMath::Clamp(Mouth[C], 0.f, 1.f));
}

FString PieceWords(const FString& Words, int32 Idx)
{
	using namespace ADPLipSyncIn;
	// (as Chatterbox.cpp Sentences cuts them - keep the same)
	TArray<FString> Out; FString Cur;
	for (int32 i = 0; i < Words.Len(); ++i)
	{
		Cur.AppendChar(Words[i]);
		const TCHAR C = Words[i];
		if ((C == TEXT('.') || C == TEXT('!') || C == TEXT('?')) && (i + 1 >= Words.Len() || FChar::IsWhitespace(Words[i + 1])) && Cur.TrimStartAndEnd().Len() > 1)
		{ Out.Add(Cur.TrimStartAndEnd()); Cur.Reset(); }
	}
	if (Cur.TrimStartAndEnd().Len()) Out.Add(Cur.TrimStartAndEnd());
	return Out.IsValidIndex(Idx) ? Out[Idx] : Words;
}
}
