// Every voice in the game (owner 2026-12-01: Chatterbox for every voice, the terminal announcements included; Kokoro is gone):
// Chatterbox TTS (Resemble AI, MIT; the ONNX build onnx-community/chatterbox-ONNX, MIT) run natively in Unreal through NNE.
// A port of Tools/chatterbox_ref.py: the plain BPE tokenizer, embed_tokens + language_model_q4 with its key/value cache on
// the processor, the conditional_decoder on the graphics card (DirectML) when it runs there, else on the processor.
// Loaded once in the background after the loading screen. Fixed lines are pre-made per voice (Tools/pregen_npc_lines.py)
// and play at once, loaded or not; the rest is made live.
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
	/** True when loading failed (files missing, a model that can't run here): only pre-made lines can be heard. */
	bool IsFailed();

	/** A voices.json voice name for this voice: a Chatterbox name as is; an old-style name (bm_george...) -> a Chatterbox
	 *  voice of the same gender, always the same one for it. Empty if there are no Chatterbox voices. */
	FString Resolve(const FString& Voice);
	/** A Chatterbox voice by gender, picked by the key (always the same for it); empty if voices.json is missing. */
	FString VoiceByGender(const FString& Key, bool bFemale);

	/** One voice of voices.json as the people's voices use it (CrewVoice.cpp picks by these). Pitch: semitones (-1.5..+1.5),
	 *  Pace: a speed (0.94..1.06), ShoutMax: the highest exaggeration that passed its quality gate. */
	struct FVoiceInfo { FString Name, AgeBand, Group; bool bFemale = false; float Pitch = 0.f, Pace = 1.f, ShoutMax = 0.9f; };
	/** All the voices people may speak with (the announcer's ljspeech left out); empty if voices.json is missing. */
	TArray<FVoiceInfo> PeopleVoices();
	/** One voice's entry (a Chatterbox name; a "name|seed" person voice as well); false for an unknown name. */
	bool VoiceInfo(const FString& Voice, FVoiceInfo& Out);

	/** Who goes first: Urgent (answers to the player, shouts, the announcer), Normal (the nearest first), Ahead (made in
	 *  advance, nothing played: the next line of a conversation, a call before its time). */
	enum class EPri : uint8 { Urgent = 0, Normal = 1, Ahead = 2 };

	/** Queues a line (game thread). Distance = from the listener, cm: within a priority the nearest is said first; at most
	 *  2 Normal lines wait (Urgent never turned away). Each sentence's sound comes back on the game thread (OnPiece:
	 *  24 kHz mono 16-bit), then OnDone(bOk, pieces). Returns false (nothing queued, nothing will be called) when not ready
	 *  or the queue is full of nearer speakers. OnPiece/OnDone may be null (a line made ahead into the cache). */
	bool Enqueue(const FString& Text, const FString& Voice, float Exaggeration, float Distance,
		TFunction<void(TArray<int16>&&)> OnPiece, TFunction<void(bool, int32)> OnDone, EPri Pri = EPri::Normal);

	/** The line's pre-made sound, one piece per sentence (Tools/pregen_npc_lines.py; works before Chatterbox has loaded).
	 *  False unless every sentence is pre-made for this voice (and Exaggeration is calm enough for the pre-made take). */
	bool Premade(const FString& Text, const FString& Voice, float Exaggeration, TArray<TArray<int16>>& Pieces);
	/** True when every sentence is pre-made or already in the voice cache: it would start at once. */
	bool IsMade(const FString& Text, const FString& Voice, float Exaggeration);
	/** Makes the line ahead into the cache (Urgent or Ahead); true when it already is made. Never plays anything. */
	bool Prepare(const FString& Text, const FString& Voice, float Exaggeration, bool bUrgent);
	/** Lines waiting in the queue (logs). */
	int32 Waiting();

	/** The voice cache (lines made live; owner 12-01: capped, Settings > Sound). Cap in MB (default 5 GB; lowering it
	 *  deletes the least recently played lines right away), size in use, free space on its drive (-1 unknown). */
	int32 CacheCapMB();
	void SetCacheCapMB(int32 Mb);
	int64 CacheUsedBytes();
	int64 CacheFreeBytes();
	/** Deletes every kept line (they are made again when needed). */
	void ClearCache();
	/** The folder in use (the default if the picked one's drive is missing), and the default (Saved/VoiceCache). */
	FString CacheFolder();
	FString DefaultCacheFolder();
	/** Moves the cache to Dir (empty = the default): checks it can be written to and has room; bMove false = start empty
	 *  there (the old lines are deleted). False = not changed (Why says why); true with Why = changed, with a remark. */
	bool SetCacheFolder(const FString& Dir, bool bMove, FString& Why);

	/** The test (commandlet, game thread): loads synchronously, says one line, returns its sound; Stats = timings. */
	bool SpeakBlocking(const FString& Text, const FString& Voice, float Exaggeration, TArray<int16>& Pcm, FString& Stats, bool bUseCache = false);
	/** The test: load result and timings. */
	bool LoadBlocking(FString& Stats);
	/** The tokenizer only (the test compares it with the HF tokenizer's ids). */
	TArray<int64> Tokenize(const FString& Text);
}
