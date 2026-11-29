// The NPCs' voice engine (owner 2026-11-29: "Chatterbox 100% for all NPC voices; Kokoro only terminal announcements"):
// Chatterbox TTS (Resemble AI, MIT; the ONNX build onnx-community/chatterbox-ONNX, MIT) run natively in Unreal through NNE.
// A port of Tools/chatterbox_ref.py: the plain BPE tokenizer, embed_tokens + language_model_q4 with its key/value cache on
// the processor, the conditional_decoder on the graphics card (DirectML) when it runs there, else on the processor.
// Loaded once in the background after the loading screen; until then (or if it fails) CrewVoice.cpp uses Kokoro.
// Files: Content/Voice/Chatterbox/{embed_tokens,language_model_q4,conditional_decoder}.onnx, tokenizer.json,
// voices/<name>.bin (+ voices.json). Each sentence's sound is kept in Saved/VoiceCache (same words, voice, exaggeration:
// instant the next time).
#pragma once
#include "CoreMinimal.h"

namespace ADPChatterbox
{
	/** Starts loading the models on a low-priority thread (game thread; once; never blocks). */
	void Start();
	/** True once the three models are loaded and ran their first line. */
	bool IsReady();
	/** True when loading failed (files missing, a model that can't run here): Kokoro for good. */
	bool IsFailed();

	/** The player's choice in Settings - Sound (owner 2026-11-29; default Chatterbox for both): Chatterbox or Kokoro for the
	 *  people's voices and for the announcer. Kokoro = that side never asks Chatterbox; both Kokoro = it is not started. */
	bool ForPeople();
	bool ForAnnouncer();
	/** Saves the choice (GameUserSettings, [ADP.Voices]) and applies it at once (starts Chatterbox if one side wants it). */
	void SetUse(bool bPeople, bool bAnnouncer);
	/** One line for the Sound card from this PC's processor, memory and graphics card (a suggestion; never applied). */
	FString SpecsHint();

	/** A voices.json voice name for this voice: a Chatterbox name as is; a Kokoro name (bm_george...) -> a Chatterbox
	 *  voice of the same gender, always the same one for it. Empty if there are no Chatterbox voices. */
	FString Resolve(const FString& Voice);
	/** The Kokoro voice to fall back on for this voice (a Kokoro name as is; a Chatterbox one by its gender). */
	FString KokoroFallback(const FString& Voice);
	/** A Chatterbox voice by gender, picked by the key (always the same for it); empty if voices.json is missing. */
	FString VoiceByGender(const FString& Key, bool bFemale);

	/** One voice of voices.json as the people's voices use it (CrewVoice.cpp picks by these). Pitch: semitones (-1.5..+1.5),
	 *  Pace: a speed (0.94..1.06), ShoutMax: the highest exaggeration that passed its quality gate. */
	struct FVoiceInfo { FString Name, AgeBand, Group; bool bFemale = false; float Pitch = 0.f, Pace = 1.f, ShoutMax = 0.9f; };
	/** All the voices people may speak with (the announcer's ljspeech left out); empty if voices.json is missing. */
	TArray<FVoiceInfo> PeopleVoices();
	/** One voice's entry (a Chatterbox name; a "name|seed" person voice as well); false for a Kokoro name. */
	bool VoiceInfo(const FString& Voice, FVoiceInfo& Out);

	/** Queues a line (game thread). Distance = from the listener, cm: the nearest speaker is said first; at most 2 lines
	 *  wait. Each sentence's sound comes back on the game thread (OnPiece: 24 kHz mono 16-bit), then OnDone(bOk, pieces).
	 *  Returns false (nothing queued, nothing will be called) when not ready or the queue is full of nearer speakers. */
	bool Enqueue(const FString& Text, const FString& Voice, float Exaggeration, float Distance,
		TFunction<void(TArray<int16>&&)> OnPiece, TFunction<void(bool, int32)> OnDone);

	/** The test (commandlet, game thread): loads synchronously, says one line, returns its sound; Stats = timings. */
	bool SpeakBlocking(const FString& Text, const FString& Voice, float Exaggeration, TArray<int16>& Pcm, FString& Stats, bool bUseCache = false);
	/** The test: load result and timings. */
	bool LoadBlocking(FString& Stats);
	/** The tokenizer only (the test compares it with the HF tokenizer's ids). */
	TArray<int64> Tokenize(const FString& Text);
}
