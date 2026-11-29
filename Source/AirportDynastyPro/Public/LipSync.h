// Lip sync for everyone who speaks (owner STANDING 2026-11-29: mouth, jaw and lips move with the words, every NPC now and
// later). Hooked only where every voice is played (CrewVoice.cpp Play): any speaker gets it by itself. The words become
// visemes (G2P.h's phonemes, or spelling rules if the dictionary is not there), spread over the speech in the voice's own
// sound (its 10 ms loudness: pauses and silences closed, louder = wider jaw), eased into each other (~70 ms), the mouth
// closed at rest. They drive the MetaHuman face's own controls (CTRL_expressions_jawOpen, mouthLipsTogether..., mouthLipsPurse...,
// mouthFunnel..., mouthCornerPull..., mouthStretch..., mouthLowerLipBite..., mouthUpperLipRaise..., mouthLowerLipDepress...,
// mouthLipsPress..., mouthCornerNarrow..., tongueOut, tongueTipUp) through the face animation TalkLook.h shares; a face
// without them: its jaw bone, if it has one (logged once). Only speakers tick; nothing scans the world.
#pragma once
#include "CoreMinimal.h"

class AActor;
class UAudioComponent;
struct FBlendedCurve;

namespace ADPLipSync
{
	constexpr int32 NumMouth = 14;
	/** A piece of voice starts now on this speaker: its words, its sound (mono int16), how much louder it is played. */
	void Start(AActor* Speaker, const TArray<int16>& Pcm, int32 Rate, const FString& Words, float Gain, UAudioComponent* Sound);
	/** The speaker's mouth eases shut (it stops by itself when the sound ends or the speaker goes). */
	void Stop(const AActor* Speaker);
	/** The face animation's proxy (worker thread): the mouth channels onto the face's controls. */
	void SetCurves(FBlendedCurve& Curve, const float* Mouth);
	/** Line by line as Chatterbox cuts it (". ", "! ", "? "): the words of piece Idx, or all of them. */
	FString PieceWords(const FString& Words, int32 Idx);
}
