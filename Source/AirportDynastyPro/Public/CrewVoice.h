// The voices of the ground crew, pilots and controllers (owner 2026-11-21: the pushback talk "very high quality - we have
// our own voice engine"): each line said with Chatterbox (Chatterbox.cpp; Kokoro, UI/Kokoro.cpp, until it is loaded) in the speaker's own voice, played where he stands -
// you hear a crew member in his normal voice when you are near him (the radio itself, with its radio sound, only in the
// ATC tower, controlling a crew member or with the Radio app: later).
#pragma once
#include "CoreMinimal.h"

class AActor;

namespace ADPCrewVoice
{
	/** How worked up the speaker is (owner 2026-11-29: angry people really shout): calm < frustrated < angry < furious.
	 *  Up the scale: more exaggeration (to the voice's own shoutMax), "!" for angry and furious, louder (+0 / +2 / +6 / +9 dB),
	 *  brighter and compressed, and heard farther (28 / 34 / 50 / 70 m). */
	enum class EMood : uint8 { Calm, Frustrated, Angry, Furious };
	/** Says a line in a mood (the exaggeration is the mood's, within the voice's limit). */
	void Say(AActor* Speaker, const FString& Words, const FString& Voice, EMood Mood);
	/** Says a line: Voice a Chatterbox voice (voices.json name) or a Kokoro one (bm_george ...); heard from the speaker
	 *  (an actor), within about 30 m. Chatterbox (Chatterbox.cpp) says it; while it isn't loaded, its queue is full of
	 *  nearer speakers or it fails, Kokoro in a voice of the same gender. Exaggeration: 0.5 calm, 0.7+ lively, 0.9 angry. */
	void Say(AActor* Speaker, const FString& Words, const FString& Voice, float Exaggeration = 0.5f);
	/** The voice for a person (owner 2026-11-29: a voice that fits the person): a Chatterbox voice of their gender, age
	 *  band (Age < 0: any) and accent group - from Country (ISO code) if given, else from the skin tone of their body (Body,
	 *  or Key itself, a built MetaHuman name: Data/people-roster.json "skin"): dark-skinned people get African voices
	 *  (Nigerian, other African), the others British / American / Australian / ... groups. The same Key always gets the
	 *  same voice. Returned as "voice|seed": the seed gives the person their own small pitch (+-4 %) and pace (+-5 %)
	 *  offset on top of the voice's own (voices.json). A Kokoro name without the Chatterbox files. */
	FString VoiceFor(const FString& Key, bool bFemale, int32 Age = -1, const FString& Body = FString(), const FString& Country = FString());
	/** The line's sound numbers back from the menus (UADPBridge::KokoroCrew). */
	void OnIds(int32 Id, const FString& IdsJson);
}
