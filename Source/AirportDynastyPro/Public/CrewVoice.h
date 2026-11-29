// The voices of the ground crew, pilots and controllers (owner 2026-11-21: the pushback talk "very high quality - we have
// our own voice engine"): each line said with Chatterbox (Chatterbox.cpp; Kokoro, UI/Kokoro.cpp, until it is loaded) in the speaker's own voice, played where he stands -
// you hear a crew member in his normal voice when you are near him (the radio itself, with its radio sound, only in the
// ATC tower, controlling a crew member or with the Radio app: later).
#pragma once
#include "CoreMinimal.h"

class AActor;

namespace ADPCrewVoice
{
	/** Says a line: Voice a Chatterbox voice (voices.json name) or a Kokoro one (bm_george ...); heard from the speaker
	 *  (an actor), within about 30 m. Chatterbox (Chatterbox.cpp) says it; while it isn't loaded, its queue is full of
	 *  nearer speakers or it fails, Kokoro in a voice of the same gender. Exaggeration: 0.5 calm, 0.7+ lively, 0.9 angry. */
	void Say(AActor* Speaker, const FString& Words, const FString& Voice, float Exaggeration = 0.5f);
	/** The voice for a person: a Chatterbox voice (a Kokoro one without the Chatterbox files) of the person's gender,
	 *  picked from the name (always the same for them). */
	FString VoiceFor(const FString& Name, bool bFemale);
	/** The line's sound numbers back from the menus (UADPBridge::KokoroCrew). */
	void OnIds(int32 Id, const FString& IdsJson);
}
