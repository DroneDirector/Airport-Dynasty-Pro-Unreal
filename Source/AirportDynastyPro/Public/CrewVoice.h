// The voices of the ground crew, pilots and controllers (owner 2026-11-21: the pushback talk "very high quality - we have
// our own voice engine"): each line said with Chatterbox (Chatterbox.cpp; pre-made lines first - Tools/pregen_npc_lines.py) in the speaker's own voice, played where he stands -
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
	/** Says a line: Voice a Chatterbox voice (voices.json name); heard from the speaker (an actor), within about 30 m.
	 *  A pre-made line plays at once; otherwise Chatterbox (Chatterbox.cpp) makes it - answers to the player, shouts and
	 *  replies first in its queue. No retry (owner 12-01: nobody visibly waits): a line that cannot be made now is not said,
	 *  and why is logged. Exaggeration: 0.5 calm, 0.7+ lively, 0.9 angry. */
	void Say(AActor* Speaker, const FString& Words, const FString& Voice, float Exaggeration = 0.5f);
	/** A reply to To (owner 11-29: the talk flows like it really happens): made at once, while To still speaks, and played
	 *  Gap seconds after To's line has ended (short, about 0.3 s; longer only when the speaker thinks first). */
	void Reply(AActor* Speaker, const AActor* To, const FString& Words, const FString& Voice, float Exaggeration, float Gap);
	void Reply(AActor* Speaker, const AActor* To, const FString& Words, const FString& Voice, EMood Mood, float Gap);
	/** A line of a conversation between two people (NpcChat.h; owner 12-01: Chatterbox only, strict turns): Chatterbox
	 *  only; After (may be null) is the one who spoke before - it starts Gap s after their whole line has
	 *  ended. False = its sound is not there yet (owner 12-01:
	 *  a line starts only once made - pre-made, or asked for ahead here): try again shortly, the pause comes before it. A line dropped later leaves the speaker neither waiting nor playing (SpeechOf). */
	bool SayChat(AActor* Speaker, const AActor* After, const FString& Words, const FString& Voice, EMood Mood, float Gap);
	/** The voice for a person (owner 2026-11-29: a voice that fits the person): a Chatterbox voice of their gender, age
	 *  band (Age < 0: any) and accent group - from Country (ISO code) if given, else from the skin tone of their body (Body,
	 *  or Key itself, a built MetaHuman name: Data/people-roster.json "skin"): dark-skinned people get African voices
	 *  (Nigerian, other African), the others British / American / Australian / ... groups. The same Key always gets the
	 *  same voice. Returned as "voice|seed": the seed gives the person their own small pitch (+-4 %) and pace (+-5 %)
	 *  offset on top of the voice's own (voices.json). */
	FString VoiceFor(const FString& Key, bool bFemale, int32 Age = -1, const FString& Body = FString(), const FString& Country = FString());
	/** Asks Chatterbox to make a line ahead (the next chat line while this one plays; bUrgent: a greeting or answer for
	 *  someone the player is about to talk to). True = its sound is already there (pre-made or made). */
	bool PrepareLine(const AActor* Speaker, const FString& Words, const FString& Voice, EMood Mood, bool bUrgent);
	/** A line with live parts (owner 12-01: talking to anyone is instant): Words is the whole line (subtitle, lips),
	 *  Parts the same words cut where a live part sits ("Gate", "twelve"; "To", "Geneva", "- my sister ..."). Already made
	 *  as a whole (pre-made or cached): played as one take. Else joined from each part's pre-made sound in this voice;
	 *  only a missing part is made live, first in the queue. Angry and furious: always made whole (no pre-made take). */
	void SayParts(AActor* Speaker, const FString& Words, const TArray<FString>& Parts, const FString& Voice, EMood Mood);
	/** Warm-up of such a line: each part not pre-made or cached is made ahead (bUrgent: first in the queue). */
	bool PrepareParts(const AActor* Speaker, const FString& Words, const TArray<FString>& Parts, const FString& Voice, EMood Mood, bool bUrgent);
	/** The words a part is said and pre-made with: leading commas, stops and dashes off (Tools/make_player_lines.py). */
	FString SpeakablePart(const FString& Part);
	/** A number in words, as the pre-made pieces have it ("twelve", "forty-five"; 1000 and up digit by digit). */
	FString NumberWords(int32 N);
	/** The player pressed E on Npc: the delay to their first sound is logged (warning above 0.3 s). */
	void TalkPressed(AActor* Npc);

	/** What is being said (the test videos, PerfViews waitspeech / untilvoice - owner 2026-11-29: the next scene comes as
	 *  soon as the line has played). A line asked (Who: the speaker; null: the announcer), made (its sound all there), each
	 *  piece as it starts playing. Game thread only. A line asked but never made counts for 25 s at most. */
	void SpeechAsked(const AActor* Who);
	void SpeechMade(const AActor* Who);
	void SpeechPlays(float Seconds, const AActor* Who = nullptr);
	/** One speaker's state: a line asked and not yet made (bWaiting), and when what they play ends (0 none). */
	void SpeechOf(const AActor* Who, bool& bWaiting, double& EndsAt);
	/** A reply made (its first sentence there) and waiting for the one it answers to finish: it starts in about Gap s. */
	bool SpeechReady(const AActor* Who);
	struct FSpeechNow { int32 Open = 0, Asked = 0, Played = 0; double EndsAt = 0.0; };
	FSpeechNow SpeechNow();
	/** The speaker of the first line asked after line number After (FSpeechNow::Asked), and its number: false if none since; Who null = the announcer. */
	bool SpeakerAfter(int32 After, AActor*& Who, int32* N = nullptr);
}
