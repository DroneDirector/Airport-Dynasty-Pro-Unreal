// The airport's announcements, from the airline game's real departures (its timetable rows, sent over by the menus):
// boarding, delays, the final call, late passengers paged by name, and the gate closing, worded as real airports do.
// The announcer is always a woman; her voice is made by the menus (the game's natural voice, or the PC's own female
// voice) and played here through the loudspeakers: a narrow intercom sound, a little drive, the hall's echo. How loud
// she is depends on where you are: natural and clear in the public areas (the main hall, the long walkway, the gates
// upstairs and the ground-boarding gates below, food, tax-free, the bar), faint in offices, Operations and the crew
// rooms, nothing in the toilets.
//
// Late passengers are AI logic for now (no people are shown yet): at about 25 minutes before departure a flight may
// have one or two passengers not yet at the gate. They are paged by name; on hearing it they set off, walking briskly
// when there is time, running when there isn't; whoever reaches the gate before it closes boards. The calls follow the
// timetable's own status (to-do 288), so they never say anything else than the boards: the final call 15 minutes before
// departure, the gate closed at 10; a flight whose passengers walk here by what really happens at its gate. Passengers
// already waiting at a gate are never late.
#include "Site.h"
#include "Sim/ADPBoards.h"
#include "Sim/ADPSim.h"
#include "UI/ADPHUD.h"
#include "UI/AirportCalls.h"
#include "G2P.h"
#include "Chatterbox.h"
#include "CrewVoice.h"
#include "ADPLog.h"
#include "SWebBrowser.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "Misc/Base64.h"
#include "Internationalization/Regex.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Async/Async.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <sapi.h>
#include <shlwapi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "PaxFlow.h"
#include "PerfLog.h"
#include "ADPKeep.h"
#include "Sound/SoundAttenuation.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

#pragma region Where you are
int32 AADPHUD::ZoneRoom() const
{
	if (bInLounge) return -1;
	const APawn* P = GetOwningPawn();
	if (!P) return -1;
	const FVector L = P->GetActorLocation();
	const float X = L.X / 100.f, Z = -L.Y / 100.f, Feet = (L.Z - P->GetSimpleCollisionHalfHeight()) / 100.f;
	const TCHAR* Floor = Feet > Plan.F2Y * 0.5f ? TEXT("F2-") : TEXT("F1-");
	for (int32 I = 0; I < Plan.Rooms.Num(); ++I)
	{
		const FPlanRoom& R = Plan.Rooms[I];
		if (R.Id.StartsWith(Floor) && X >= R.X0 && X <= R.X1 && Z >= R.Z0 && Z <= R.Z1) return I;
	}
	return -1;   // outside: the kerb, the apron
}

FString AADPHUD::ZoneKind() const
{
	if (bInLounge) return TEXT("lounge");
	if (!GetOwningPawn()) return TEXT("hall");
	const int32 I = ZoneRoom();
	return I >= 0 ? Plan.Rooms[I].Kind : FString();
}

float AADPHUD::ZoneGain() const
{
	const FString K = ZoneKind();
	if (K == TEXT("wc") || K == TEXT("clean")) return 0.f;
	if (K == TEXT("office") || K == TEXT("ops") || K == TEXT("crew") || K == TEXT("academy") || K == TEXT("plant") || K == TEXT("staffentr")) return 0.1f;
	if (K == TEXT("corridor") || K == TEXT("passage")) return 0.2f;
	if (K == TEXT("lounge")) return 0.3f;
	if (K == TEXT("museum")) return 0.6f;
	if (K == TEXT("ramp")) return 0.1f;   // ramp services: staff rooms inside the building
	if (K.IsEmpty()) return 0.f;   // outside the building: not heard at all (owner, 2026-11-09)
	return 1.f;   // the hall, the entrances, security, airside, the walkway, the gates, food, tax-free, the bar…
}

float AADPHUD::ZoneMuffle() const
{
	// through a closed door and a wall only the low part of a voice comes through; in the open it is full and clear
	const FString K = ZoneKind();
	if (K == TEXT("office") || K == TEXT("ops") || K == TEXT("crew") || K == TEXT("academy") || K == TEXT("plant") || K == TEXT("staffentr")) return 700.f;
	if (K == TEXT("corridor") || K == TEXT("passage")) return 1400.f;
	if (K == TEXT("lounge")) return 1800.f;
	if (K == TEXT("museum")) return 4000.f;
	if (K == TEXT("ramp") || K.IsEmpty()) return 700.f;
	return 20000.f;
}
#pragma endregion

#pragma region The loudspeakers
namespace
{
	struct FBiquad
	{
		float B0 = 1, B1 = 0, B2 = 0, A1 = 0, A2 = 0, X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;
		static FBiquad Make(bool bHigh, float Hz, float Rate, float Q = 0.707f)
		{
			FBiquad F;
			const float W = 2 * PI * Hz / Rate, C = FMath::Cos(W), A = FMath::Sin(W) / (2 * Q), N = 1 + A;
			if (bHigh) { F.B0 = (1 + C) / 2 / N; F.B1 = -(1 + C) / N; F.B2 = (1 + C) / 2 / N; }
			else { F.B0 = (1 - C) / 2 / N; F.B1 = (1 - C) / N; F.B2 = (1 - C) / 2 / N; }
			F.A1 = -2 * C / N; F.A2 = (1 - A) / N;
			return F;
		}
		float Run(float X) { const float Y = B0 * X + B1 * X1 + B2 * X2 - A1 * Y1 - A2 * Y2; X2 = X1; X1 = X; Y2 = Y1; Y1 = Y; return Y; }
	};

	/** A voice through a public-address system (owner 2026-11-29, "pa2"): the horn speaker's band (350-4500 Hz) with its
	 *  presence lift, a little drive, and a light short echo of the hall - two far loudspeakers and a short soft tail,
	 *  much less reverb than before. 24 kHz mono in and out, with a tail added for the echo to die away. */
	TArray<int16> Intercom(const TArray<int16>& In, int32 Rate)
	{
		const int32 Tail = Rate * 0.85f, N = In.Num() + Tail;
		TArray<float> X; X.SetNumZeroed(N);
		// 4th-order Butterworth band (two biquads each way), and the horn's 1.8-3.2 kHz presence added at 0.6
		FBiquad H1 = FBiquad::Make(true, 350.f, Rate, 0.5412f), H2 = FBiquad::Make(true, 350.f, Rate, 1.3066f);
		FBiquad L1 = FBiquad::Make(false, 4500.f, Rate, 0.5412f), L2 = FBiquad::Make(false, 4500.f, Rate, 1.3066f);
		FBiquad P1 = FBiquad::Make(true, 1800.f, Rate), P2 = FBiquad::Make(false, 3200.f, Rate);
		float Peak = 1e-4f;
		for (int32 i = 0; i < In.Num(); ++i)
		{
			const float S = In[i] / 32768.f, B = L2.Run(L1.Run(H2.Run(H1.Run(S))));
			X[i] = B + 0.6f * P2.Run(P1.Run(S));
			Peak = FMath::Max(Peak, FMath::Abs(X[i]));
		}
		for (int32 i = 0; i < In.Num(); ++i) X[i] = FMath::Tanh(X[i] / Peak * 2.2f);
		// the hall: direct, 45 ms at 0.30, 130 ms at 0.15, and a soft noise tail from 30 ms dying in 0.8 s (velvet noise)
		TArray<TPair<int32, float>> Taps = {{0, 1.f}, {int32(Rate * 0.045f), 0.3f}, {int32(Rate * 0.13f), 0.15f}};
		FRandomStream Rng(7);
		const float Dens = 1500.f, Amp = FMath::Sqrt(0.01f * Rate / Dens);
		for (float T = 0.03f; T < 0.83f; T += 1.f / Dens)
		{
			const float Tt = T + Rng.FRand() / Dens;
			Taps.Add({int32(Rate * Tt), (Rng.FRand() < 0.5f ? -1.f : 1.f) * Amp * FMath::Exp(-(Tt - 0.03f) * 6.9f / 0.8f)});
		}
		TArray<float> Wet; Wet.SetNumZeroed(N);
		for (const TPair<int32, float>& Tp : Taps)
		{
			const int32 D = Tp.Key; const float G = Tp.Value;
			const int32 Last = FMath::Min(In.Num(), N - D);
			for (int32 i = 0; i < Last; ++i) Wet[i + D] += X[i] * G;
		}
		float WetPeak = 1e-4f; for (const float W : Wet) WetPeak = FMath::Max(WetPeak, FMath::Abs(W));
		TArray<float> Y; Y.SetNumUninitialized(N);
		float YPeak = 1e-4f;
		for (int32 i = 0; i < N; ++i) { Y[i] = 0.85f * X[i] + 0.15f * Wet[i] / WetPeak; YPeak = FMath::Max(YPeak, FMath::Abs(Y[i])); }
		TArray<int16> Out; Out.SetNumUninitialized(N);
		const float G = 0.9f / YPeak;
		for (int32 i = 0; i < N; ++i) Out[i] = int16(FMath::Clamp(Y[i] * G, -1.f, 1.f) * 32767);
		return Out;
	}

	/** The airport's two-tone chime (E then C) and a short breath, put before the announcer's words (pa2). */
	TArray<int16> WithChime(const TArray<int16>& Voice)
	{
		const int32 R = 24000;
		TArray<float> All; All.SetNumZeroed(int32(R * 1.5f) + int32(R * 0.35f) + Voice.Num());
		int32 k = 0;
		for (const float Hz : {659.25f, 523.25f})
		{
			const int32 At = int32(R * 0.55f) * k++;
			for (int32 i = 0; At + i < int32(R * 1.5f); ++i)
			{
				const float T = i / float(R), Env = FMath::Exp(-T * 3.2f) * FMath::Min(1.f, T * 200.f);
				All[At + i] += (FMath::Sin(2 * PI * Hz * T) + 0.3f * FMath::Sin(4 * PI * Hz * T) + 0.1f * FMath::Sin(6 * PI * Hz * T)) * Env * 0.35f;
			}
		}
		int32 VPeak = 1; for (const int16 V : Voice) VPeak = FMath::Max(VPeak, FMath::Abs(int32(V)));
		const int32 Start = int32(R * 1.5f) + int32(R * 0.35f);
		for (int32 i = 0; i < Voice.Num(); ++i) All[Start + i] = Voice[i] / float(VPeak) * 0.85f;
		TArray<int16> Out; Out.SetNumUninitialized(All.Num());
		for (int32 i = 0; i < All.Num(); ++i) Out[i] = int16(FMath::Clamp(All[i], -1.f, 1.f) * 32767);
		return Out;
	}
	/** Windows' own speech (SAPI): a female English voice (British first), 24 kHz 16-bit mono, into memory. */
	TArray<int16> WindowsVoice(const FString& Words)
	{
		TArray<int16> Out;
		if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return Out;
		ISpVoice* Voice = nullptr; ISpObjectTokenCategory* Cat = nullptr; IEnumSpObjectTokens* List = nullptr; ISpObjectToken* Token = nullptr; ISpStream* Stream = nullptr; IStream* Mem = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&Voice)))
		{
			if (SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_ISpObjectTokenCategory, (void**)&Cat)) && SUCCEEDED(Cat->SetId(SPCAT_VOICES, 0)))
			{
				for (const wchar_t* Want : {L"Gender=Female;Language=809", L"Gender=Female;Language=409", L"Gender=Female"})
				{
					if (SUCCEEDED(Cat->EnumTokens(Want, nullptr, &List)) && List && List->Next(1, &Token, nullptr) == S_OK) break;
					if (List) { List->Release(); List = nullptr; }
				}
				if (Token) Voice->SetVoice(Token);
			}
			Voice->SetRate(-1);
			WAVEFORMATEX F = {}; F.wFormatTag = WAVE_FORMAT_PCM; F.nChannels = 1; F.nSamplesPerSec = 24000; F.wBitsPerSample = 16; F.nBlockAlign = 2; F.nAvgBytesPerSec = 48000;
			Mem = SHCreateMemStream(nullptr, 0);
			if (Mem && SUCCEEDED(CoCreateInstance(CLSID_SpStream, nullptr, CLSCTX_ALL, IID_ISpStream, (void**)&Stream)) && SUCCEEDED(Stream->SetBaseStream(Mem, SPDFID_WaveFormatEx, &F)) && SUCCEEDED(Voice->SetOutput(Stream, 1)))
			{
				Voice->Speak(*Words, SPF_DEFAULT, nullptr);
				STATSTG St = {};
				LARGE_INTEGER Zero = {};
				if (SUCCEEDED(Mem->Stat(&St, STATFLAG_NONAME)) && SUCCEEDED(Mem->Seek(Zero, STREAM_SEEK_SET, nullptr)))
				{
					Out.SetNumUninitialized(int32(St.cbSize.QuadPart / 2));
					ULONG Got = 0;
					Mem->Read(Out.GetData(), Out.Num() * 2, &Got);
					Out.SetNum(Got / 2);
				}
			}
		}
		if (Stream) Stream->Release(); if (Mem) Mem->Release(); if (Token) Token->Release(); if (List) List->Release(); if (Cat) Cat->Release(); if (Voice) Voice->Release();
		CoUninitialize();
		return Out;
	}
}

void AADPHUD::SpeechPcm(int32 Id, const FString& B64)
{
	if (Id != SpeechId) return;   // an older line, overtaken
	TArray<uint8> Bytes;
	if (!FBase64::Decode(B64, Bytes) || Bytes.Num() < 4) return;
	TArray<int16> Pcm; Pcm.SetNumUninitialized(Bytes.Num() / 2);
	FMemory::Memcpy(Pcm.GetData(), Bytes.GetData(), Pcm.Num() * 2);
	PlayAnnouncer(Id, Pcm);
}

void AADPHUD::SpeechFallback(int32 Id)
{
	if (Id != SpeechId) return;
	ADP_LOG(TEXT("Announcer: line %d with Windows' voice"), Id);
	const FString Words = SpokenText;
	TWeakObjectPtr<AADPHUD> Me(this);
	Async(EAsyncExecution::Thread, [Me, Id, Words]()
	{
		TArray<int16> Pcm = WindowsVoice(Words);
		ADP_LOG(TEXT("Announcer: Windows' voice made %d samples"), Pcm.Num());
		AsyncTask(ENamedThreads::GameThread, [Me, Id, Pcm = MoveTemp(Pcm)]() { if (Me.IsValid() && Pcm.Num()) Me->PlayAnnouncer(Id, Pcm); });
	});
}

void AADPHUD::PlayAnnouncer(int32 Id, const TArray<int16>& Pcm)
{
	if (Id != SpeechId) return;
	// (Chatterbox's announcer: nothing was played yet - the chime goes in front of her words, all through the speakers)
	const bool bChime = MakingFor > 0;
	ADP_LOG(TEXT("Announcer: %.1f s of voice%s, heard at %.0f%% here (%s)"), Pcm.Num() / 24000.f, bChime ? TEXT(" with the chime") : TEXT(""), CallGain() * 100.f, *ZoneKind());
	TWeakObjectPtr<AADPHUD> Me(this);
	Async(EAsyncExecution::ThreadPool, [Me, Id, Pcm, bChime]()
	{
		TArray<int16> Pa = Intercom(bChime ? WithChime(Pcm) : Pcm, 24000);
		AsyncTask(ENamedThreads::GameThread, [Me, Id, Pa = MoveTemp(Pa)]() { if (Me.IsValid()) Me->PlayPa(Id, Pa); });
	});
}

void AADPHUD::PlayPa(int32 Id, const TArray<int16>& Pa)
{
	if (Id != SpeechId || !Pa.Num()) { MakingFor = 0; return; }
	ADPCrewVoice::SpeechMade(nullptr); ADPCrewVoice::SpeechPlays(Pa.Num() / 24000.f);
	// -UICall: the call as heard in the main hall also written to Saved/Announcer.wav
	if (FParse::Param(FCommandLine::Get(), TEXT("UICall")))
	{
		TArray<uint8> W;
		auto U32 = [&W](uint32 V) { W.Append(reinterpret_cast<uint8*>(&V), 4); };
		auto U16 = [&W](uint16 V) { W.Append(reinterpret_cast<uint8*>(&V), 2); };
		W.Append((const uint8*)"RIFF", 4); U32(36 + Pa.Num() * 2); W.Append((const uint8*)"WAVEfmt ", 8); U32(16); U16(1); U16(1); U32(24000); U32(48000); U16(2); U16(16);
		W.Append((const uint8*)"data", 4); U32(Pa.Num() * 2); W.Append(reinterpret_cast<const uint8*>(Pa.GetData()), Pa.Num() * 2);
		FFileHelper::SaveArrayToFile(W, *(FPaths::ProjectSavedDir() / TEXT("Announcer.wav")));
	}
	// the real loudspeakers: the call comes from the few nearest, in 3D, muffled by the walls between
	if (!bPaBuilt) BuildPaSpeakers();
	if (VoiceOut) { VoiceOut->Stop(); VoiceOut = nullptr; }
	for (FPaVoice& V : PaVoices) { V.bDrop = true; V.Speaker = -1; }   // the last call fades out, never reused
	if (PaSpeakers.Num() && !bInLounge)
	{
		PaPcm = Pa;
		PaStart = FPlatformTime::Seconds();
		PaClock = 0;
		UpdatePaSpeakers(0.f);   // starts the nearest at once, at their full level (no fade-in on the chime)
		CaptionTime = FMath::Max(CaptionTime, Pa.Num() / 24000.f + 1.f);
		MakingFor = 0;
		return;
	}
	// no plan (or the lounge, a place of its own): one flat sound, as heard in the room
	USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(this);
	W->SetSampleRate(24000);
	W->NumChannels = 1;
	W->Duration = Pa.Num() / 24000.f;
	W->SoundGroup = SOUNDGROUP_Voice;
	W->bLooping = false;
	W->QueueAudio(reinterpret_cast<const uint8*>(Pa.GetData()), Pa.Num() * sizeof(int16));
	VoiceOut = UGameplayStatics::CreateSound2D(this, W, 1.f, 1.f, 0.f, nullptr, false, false);
	if (VoiceOut) { VoiceOut->SetVolumeMultiplier(FMath::Max(0.001f, CallGain())); VoiceOut->Play(); }
	CaptionTime = FMath::Max(CaptionTime, W->Duration + 1.f);
	MakingFor = 0;
}

#pragma region The real loudspeakers
namespace
{
	// what the boundaries between your room and a speaker's do: 0 the same space, 1 one wall or shut door,
	// 2 two or more, 3 another floor (owner 2026-11-29: slightly muffled behind one wall, more deeper in or below)
	constexpr float PaHopGain[4] = {1.f, 0.708f, 0.316f, 0.2f};   // 0, -3, -10, -14 dB
	constexpr float PaHopHz[4] = {20000.f, 5000.f, 1500.f, 900.f};
	constexpr int32 PaMaxVoices = 5;
	constexpr float PaSpacing = 13.f;   // metres between speakers in the big rooms
	constexpr float PaSoundSpeed = 343.f;

	bool PaPublic(const FString& K)
	{
		static const TCHAR* Kinds[] = {TEXT("hall"), TEXT("vestibule"), TEXT("airside"), TEXT("security"), TEXT("gate1"), TEXT("gate2"),
			TEXT("view"), TEXT("food"), TEXT("eatery"), TEXT("taxfree"), TEXT("bar"), TEXT("link"), TEXT("landing"), TEXT("walk"),
			TEXT("claim"), TEXT("customs"), TEXT("corridor"), TEXT("museum")};
		for (const TCHAR* Kd : Kinds) if (K == Kd) return true;
		return false;
	}
	int32 PaFloorOf(const FPlanRoom& R) { return R.Id.StartsWith(TEXT("F2-")) ? 2 : 1; }
	float PaOverlap(float A0, float A1, float B0, float B1) { return FMath::Min(A1, B1) - FMath::Max(A0, B0); }
}

void AADPHUD::BuildPaSpeakers()
{
	bPaBuilt = true;
	PaSpeakers.Reset();
	const int32 N = Plan.Rooms.Num();
	if (!N) { ADP_WARN(TEXT("Loudspeakers: no terminal plan rooms, the calls stay one flat sound")); return; }
	// the boundaries between every two rooms: doors (open passages count none, any other door one), shared walls one,
	// stairs and escalators one (the floor above heard through the stairwell)
	TMap<FString, int32> ById;
	for (int32 I = 0; I < N; ++I) ById.Add(Plan.Rooms[I].Id, I);
	TArray<TArray<TPair<int32, uint8>>> Links;
	Links.SetNum(N);
	auto Link = [&Links](int32 A, int32 B, uint8 Cost) { if (A >= 0 && B >= 0 && A != B) { Links[A].Add({B, Cost}); Links[B].Add({A, Cost}); } };
	for (const FPlanDoor& D : Plan.Doors)
	{
		const int32* A = ById.Find(D.A); const int32* B = ById.Find(D.B);
		if (A && B) Link(*A, *B, D.Type == TEXT("open") ? 0 : 1);
	}
	for (const FPlanStair& St : Plan.Stairs)
	{
		const int32* A = ById.Find(St.From); const int32* B = ById.Find(St.To);
		if (A && B) Link(*A, *B, 1);
	}
	for (int32 I = 0; I < N; ++I)
		for (int32 J = I + 1; J < N; ++J)
		{
			const FPlanRoom& A = Plan.Rooms[I]; const FPlanRoom& B = Plan.Rooms[J];
			if (PaFloorOf(A) != PaFloorOf(B)) continue;
			const float Ox = PaOverlap(A.X0, A.X1, B.X0, B.X1), Oz = PaOverlap(A.Z0, A.Z1, B.Z0, B.Z1);
			if (Ox > -0.3f && Oz > -0.3f && (Ox > 0.5f || Oz > 0.5f)) Link(I, J, 1);
		}
	// the fewest boundaries from every room to every other (a small graph: a queue with re-visits), capped at three
	PaHops.Init(3, N * N);
	TArray<uint8> Dist;
	TArray<int32> Queue;
	for (int32 S = 0; S < N; ++S)
	{
		Dist.Init(255, N);
		Dist[S] = 0;
		Queue.Reset();
		Queue.Add(S);
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const int32 U = Queue[Head];
			for (const TPair<int32, uint8>& E : Links[U])
			{
				const int32 Nd = Dist[U] + E.Value;
				if (Nd < Dist[E.Key] && Nd <= 3) { Dist[E.Key] = uint8(Nd); Queue.Add(E.Key); }
			}
		}
		for (int32 T = 0; T < N; ++T)
		{
			const bool bOtherFloor = PaFloorOf(Plan.Rooms[S]) != PaFloorOf(Plan.Rooms[T]);
			const int32 Dd = Dist[T];
			PaHops[S * N + T] = uint8(bOtherFloor ? (Dd <= 1 ? 1 : 3) : FMath::Min(Dd, 2));
		}
	}
	// the speakers: on the ceiling of every public room, about every 13 m, one per corridor stretch
	for (int32 I = 0; I < N; ++I)
	{
		const FPlanRoom& R = Plan.Rooms[I];
		if (!PaPublic(R.Kind)) continue;
		const float W = R.X1 - R.X0, D = R.Z1 - R.Z0;
		if (W <= 0.5f || D <= 0.5f) continue;
		const int32 Nx = FMath::Max(1, FMath::RoundToInt(W / PaSpacing)), Nz = FMath::Max(1, FMath::RoundToInt(D / PaSpacing));
		const int32 Fl = PaFloorOf(R);
		const float Y = Plan.CeilY(Fl) - 0.3f;
		for (int32 Ix = 0; Ix < Nx; ++Ix)
			for (int32 Iz = 0; Iz < Nz; ++Iz)
			{
				FPaSpeaker Sp;
				Sp.At = FTerminalPlan::ToWorld(R.X0 + (Ix + 0.5f) * W / Nx, Y, R.Z0 + (Iz + 0.5f) * D / Nz);
				Sp.Room = I;
				Sp.Floor = Fl;
				PaSpeakers.Add(Sp);
			}
	}
	PaAtt = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& St = PaAtt->Attenuation;
	St.bAttenuate = true; St.bSpatialize = true; St.AttenuationShapeExtents = FVector(400.f); St.FalloffDistance = 4000.f;
	St.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; St.dBAttenuationAtMax = -40.f;
	St.bEnableOcclusion = false;   // the walls are counted from the plan (PaHops), not traced
	ADP_LOG(TEXT("Loudspeakers: %d placed in the public rooms (%d rooms in the plan)"), PaSpeakers.Num(), N);
}

float AADPHUD::PaVol() const
{
	return (bGame ? 0.f : 1.f) * Vol[0] * Vol[FMath::Clamp<int32>(CallKind, 1, 3)] * 0.75f;
}

bool AADPHUD::StartPaVoice(int32 Speaker)
{
	const FPaSpeaker& Sp = PaSpeakers[Speaker];
	FVector Ear = Sp.At;
	if (const APlayerController* PC = GetOwningPlayerController()) if (PC->PlayerCameraManager) Ear = PC->PlayerCameraManager->GetCameraLocation();
	// the sound reaches you a little later from the far speakers
	const double Elapsed = FPlatformTime::Seconds() - PaStart - FVector::Dist(Ear, Sp.At) / 100.0 / PaSoundSpeed;
	const int32 From = int32(Elapsed * 24000.0);
	if (From >= PaPcm.Num() - 2400) return false;   // less than a tenth of a second left
	TArray<int16> Buf;
	if (From < 0) { Buf.AddZeroed(-From); Buf.Append(PaPcm); }
	else Buf.Append(PaPcm.GetData() + From, PaPcm.Num() - From);
	USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(this);
	W->SetSampleRate(24000);
	W->NumChannels = 1;
	W->Duration = Buf.Num() / 24000.f;
	W->SoundGroup = SOUNDGROUP_Voice;
	W->bLooping = false;
	W->QueueAudio(reinterpret_cast<const uint8*>(Buf.GetData()), Buf.Num() * sizeof(int16));
	UAudioComponent* C = UGameplayStatics::SpawnSoundAtLocation(this, W, Sp.At, FRotator::ZeroRotator, 1.f, 1.f, 0.f, PaAtt, nullptr, false);
	if (!C) { ADP_WARN(TEXT("Loudspeakers: speaker %d (room %s) could not play"), Speaker, *Plan.Rooms[Sp.Room].Id); return false; }
	C->ComponentTags.Add(TEXT("NoEar"));   // (the loudspeakers count their rooms' walls from the plan themselves)
	C->SetVolumeMultiplier(0.001f);
	C->SetLowPassFilterEnabled(true);
	C->SetLowPassFilterFrequency(20000.f);
	FPaVoice V;
	V.Speaker = Speaker;
	PaVoices.Add(V);
	PaComps.Add(C);
	return true;
}

void AADPHUD::UpdatePaSpeakers(float Dt)
{
	if (!PaVoices.Num() && PaStart < 0) return;
	ADP_PERF_SCOPE("PA loudspeakers", 0.2f);
	const bool bFirst = Dt <= 0.f;
	const bool bOn = PaStart >= 0 && FPlatformTime::Seconds() - PaStart < PaPcm.Num() / 24000.0 + 0.5;
	if (!bOn) { PaStart = -1; for (FPaVoice& V : PaVoices) V.bDrop = true; }
	// which speakers you hear: the loudest few by distance and walls, chosen four times a second (never all)
	if (bOn && (bFirst || (PaClock += Dt) >= 0.25f))
	{
		PaClock = 0;
		const int32 Here = ZoneRoom(), N = Plan.Rooms.Num();
		FVector Ear = FVector::ZeroVector;
		if (const APawn* P = GetOwningPawn()) Ear = P->GetActorLocation();
		if (const APlayerController* PC = GetOwningPlayerController()) if (PC->PlayerCameraManager) Ear = PC->PlayerCameraManager->GetCameraLocation();
		TArray<TPair<float, int32>> Best;   // (loudness in dB, speaker)
		if (Here >= 0)   // outside the building: not heard (owner 2026-11-09)
			for (int32 S = 0; S < PaSpeakers.Num(); ++S)
			{
				const FPaSpeaker& Sp = PaSpeakers[S];
				const uint8 H = PaHops[Here * N + Sp.Room];
				const float M = FMath::Max(2.f, float(FVector::Dist(Ear, Sp.At)) / 100.f);
				if (M > 44.f) continue;   // past the speakers' reach
				float Db = -20.f * FMath::LogX(10.f, M / 2.f) + 20.f * FMath::LogX(10.f, PaHopGain[H]);
				for (const FPaVoice& V : PaVoices) if (V.Speaker == S && !V.bDrop) { Db += 2.f; break; }   // the playing ones stay: no flicker at a border
				if (Db > -40.f) Best.Add({Db, S});
			}
		Best.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key > B.Key; });
		if (Best.Num() > PaMaxVoices) Best.SetNum(PaMaxVoices);
		for (FPaVoice& V : PaVoices) V.bDrop = true;
		for (const TPair<float, int32>& B : Best)
		{
			const uint8 H = PaHops[Here * N + PaSpeakers[B.Value].Room];
			int32 Found = INDEX_NONE;
			for (int32 I = 0; I < PaVoices.Num(); ++I) if (PaVoices[I].Speaker == B.Value && PaVoices[I].Gain > 0.01f) { Found = I; break; }
			if (Found == INDEX_NONE && StartPaVoice(B.Value))
			{
				Found = PaVoices.Num() - 1;
				if (bFirst) { PaVoices[Found].Gain = PaHopGain[H]; PaVoices[Found].Hz = PaHopHz[H]; }
			}
			if (Found == INDEX_NONE) continue;
			FPaVoice& V = PaVoices[Found];
			V.bDrop = false;
			V.Want = PaHopGain[H];
			V.WantHz = PaHopHz[H];
		}
	}
	// smooth: through a door the walls fade in or out over about half a second, never a jump
	for (int32 I = PaVoices.Num() - 1; I >= 0; --I)
	{
		FPaVoice& V = PaVoices[I];
		UAudioComponent* C = PaComps.IsValidIndex(I) ? PaComps[I].Get() : nullptr;
		if (!bFirst)
		{
			V.Gain = FMath::FInterpTo(V.Gain, V.bDrop ? 0.f : V.Want, Dt, V.bDrop ? 5.f : 3.f);
			V.Hz = FMath::Exp(FMath::FInterpTo(FMath::Loge(V.Hz), FMath::Loge(V.WantHz), Dt, 3.f));
		}
		if (!C || (V.bDrop && V.Gain < 0.01f))   // a call that has ended is dropped by bOn above
		{
			if (C) { C->Stop(); C->DestroyComponent(); }
			PaVoices.RemoveAt(I);
			if (PaComps.IsValidIndex(I)) PaComps.RemoveAt(I);
			continue;
		}
		C->SetVolumeMultiplier(FMath::Max(0.001f, V.Gain * PaVol()));
		C->SetLowPassFilterFrequency(V.Hz);
	}
}
#pragma endregion

bool AADPHUD::CrewIds(int32 Id, const FString& Words)
{
	if (!Browser.IsValid()) return false;
	FString Safe = Words.Replace(TEXT("\\"), TEXT(" ")).Replace(TEXT("'"), TEXT("\\'")).Replace(TEXT("\n"), TEXT(" "));
	Browser->ExecuteJavascript(FString::Printf(TEXT("try { window.__ueCrewIds && window.__ueCrewIds(%d, '%s'); } catch (e) {}"), Id, *Safe));
	return true;
}

void AADPHUD::Speak(const FString& Words)
{
	++SpeechId;
	ADPCrewVoice::SpeechAsked(nullptr);   // (the test videos wait for it - PerfViews waitspeech)
	ADP_LOG(TEXT("Announcer: line %d asked for"), SpeechId);
	// flight numbers as announcers say them: letter by letter, digit by digit (ATN201: "A T N 2 0 1")
	FString Said = Words;
	{
		FRegexMatcher M(FRegexPattern(TEXT("\\b([A-Z]{2,3} ?\\d{1,4})\\b")), Words);
		TArray<FString> Codes;
		while (M.FindNext()) Codes.AddUnique(M.GetCaptureGroup(1));
		for (const FString& C : Codes)
		{
			FString Sp;
			for (const TCHAR Ch : C) if (Ch != TEXT(' ')) { Sp.AppendChar(Ch); Sp.AppendChar(TEXT(' ')); }
			Said = Said.Replace(*C, *Sp.TrimEnd(), ESearchCase::CaseSensitive);
		}
	}
	SpokenText = Said;
	// (owner 2026-11-29) the announcer is Chatterbox's US-1 voice (ljspeech) for every call: made sentence by sentence,
	// a breath between, then played through the loudspeakers; Kokoro only if Chatterbox can't
	if (ADPChatterbox::ForAnnouncer() && ADPChatterbox::IsReady())   // (Settings - Sound: the announcer Kokoro = never asked)
	{
		TWeakObjectPtr<AADPHUD> Me(this); const int32 Id = SpeechId;
		TSharedPtr<TArray<int16>> Acc = MakeShared<TArray<int16>>();
		const bool bQueued = ADPChatterbox::Enqueue(Said, TEXT("ljspeech"), 0.4f, 0.f,
			[Acc](TArray<int16>&& Piece) { if (Acc->Num()) Acc->AddZeroed(int32(24000 * 0.45f)); Acc->Append(Piece); },
			[Me, Id, Acc](bool bOk, int32 Pieces)
			{
				AsyncTask(ENamedThreads::GameThread, [Me, Id, Acc, bOk, Pieces]()
				{
					if (!Me.IsValid()) return;
					if (bOk && Pieces > 0 && Acc->Num()) Me->PlayAnnouncer(Id, *Acc);
					else { ADP_WARN(TEXT("Announcer: Chatterbox made nothing for line %d - Kokoro speaks it"), Id); Me->SpeakKokoro(Id); }
				});
			});
		if (bQueued) return;
		ADP_WARN(TEXT("Announcer: Chatterbox's queue is full - Kokoro speaks line %d"), SpeechId);
	}
	SpeakKokoro(SpeechId);
}

void AADPHUD::SpeakKokoro(int32 Id)
{
	if (Id != SpeechId) return;
	const FString Said = SpokenText;
	// (owner 2026-11-21: the voices in Unreal itself, no web layer - the pronunciation is ours in C++ now, G2P.cpp)
	TWeakObjectPtr<AADPHUD> Me(this);
	Async(EAsyncExecution::Thread, [Me, Id, Said]()
	{
		const TArray<TArray<int64>> S = ADPG2P::Ready() ? ADPG2P::Ids(Said) : TArray<TArray<int64>>();
		FString Json = TEXT("[");
		for (int32 i = 0; i < S.Num(); ++i) { Json += i ? TEXT(",[") : TEXT("["); for (int32 k = 0; k < S[i].Num(); ++k) { if (k) Json += TEXT(","); Json += FString::Printf(TEXT("%lld"), S[i][k]); } Json += TEXT("]"); }
		Json += TEXT("]");
		AsyncTask(ENamedThreads::GameThread, [Me, Id, Json, bOk = S.Num() > 0]() { if (Me.IsValid() && bOk) Me->KokoroSpeak(Id, Json); else if (Me.IsValid()) Me->SpeakWeb(Id); });
	});
}

void AADPHUD::SpeakWeb(int32 Id)
{
	if (Id != SpeechId || !Browser.IsValid()) return;
	const FString Said = SpokenText;
	FString Safe = Said.Replace(TEXT("\\"), TEXT(" ")).Replace(TEXT("'"), TEXT("\\'"));
	// the menus make the voice; if their speech code isn't there (or fails at once), Windows' voice is asked for
	Browser->ExecuteJavascript(FString::Printf(TEXT("try { if (window.__ueSay) window.__ueSay(%d, '%s', %.2f); else window.ue.adp.speechfail(%d); } catch (e) { window.ue.adp.speechfail(%d); }"), SpeechId, *Safe, ZoneGain(), SpeechId, SpeechId));
}
#pragma endregion

#pragma region The calls
namespace
{
	int32 Minutes(const FString& HhMm)
	{
		FString H, M;
		if (!HhMm.Split(TEXT(":"), &H, &M) || !H.IsNumeric()) return -1;
		return FCString::Atoi(*H) * 60 + FCString::Atoi(*M.Left(2));
	}
	FString Clock(int32 Min) { Min = (Min % 1440 + 1440) % 1440; return FString::Printf(TEXT("%02d:%02d"), Min / 60, Min % 60); }

	FString PassengerName(uint32 Seed)
	{
		static const TCHAR* Women[] = {TEXT("Anna"), TEXT("Sophie"), TEXT("Emma"), TEXT("Maria"), TEXT("Sarah"), TEXT("Laura"), TEXT("Camille"), TEXT("Julia"), TEXT("Céline"), TEXT("Charlotte"), TEXT("Olivia"), TEXT("Giulia")};
		static const TCHAR* Men[] = {TEXT("Luca"), TEXT("Peter"), TEXT("Michael"), TEXT("David"), TEXT("Thomas"), TEXT("Andreas"), TEXT("James"), TEXT("Lukas"), TEXT("Nicolas"), TEXT("Oliver"), TEXT("Daniel"), TEXT("Julien")};
		static const TCHAR* Last[] = {TEXT("Favre"), TEXT("Rochat"), TEXT("Keller"), TEXT("Meier"), TEXT("Smith"), TEXT("Johnson"), TEXT("Müller"), TEXT("Dubois"), TEXT("Bernasconi"), TEXT("Brown"), TEXT("Rossi"), TEXT("Schmid"), TEXT("Davies"), TEXT("Martin"), TEXT("Perrin"), TEXT("Weber")};
		const bool bWoman = (Seed & 1) != 0;
		const FString First = bWoman ? Women[(Seed >> 1) % 12] : Men[(Seed >> 1) % 12];
		return FString::Printf(TEXT("%s %s %s"), bWoman ? TEXT("Ms") : TEXT("Mr"), *First, Last[(Seed >> 5) % 16]);
	}
}

/** A flight's gate (1-8): the same little sum the menus use for the gate screens (fids.ts gateOf), so the screen at a
 *  gate and the calls for it always agree. */
static int32 GateOf(const FString& Flight)
{
	uint32 H = 0;
	for (const TCHAR C : Flight) H = H * 31u + uint32(C);
	return int32(H % 8u) + 1;
}

void AADPHUD::OnGameFids(const FString& Json)
{
	if (ADPBoards::Live(this)) return;   // (the simulation's real timetable is called instead: SimCalls)
	TSharedPtr<FJsonObject> O;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O) || !O.IsValid()) return;
	const TArray<TSharedPtr<FJsonValue>>* Dep = nullptr;
	if (!O->TryGetArrayField(TEXT("dep"), Dep)) return;
	const FDateTime Now = FDateTime::Now();
	const int32 NowMin = Now.GetHour() * 60 + Now.GetMinute();
	for (const TSharedPtr<FJsonValue>& V : *Dep)
	{
		const TSharedPtr<FJsonObject>* R = nullptr;
		if (!V.IsValid() || !V->TryGetObject(R)) continue;
		FString Flight, Place, Status;
		(*R)->TryGetStringField(TEXT("flight"), Flight);
		(*R)->TryGetStringField(TEXT("place"), Place);
		(*R)->TryGetStringField(TEXT("status"), Status);
		// the times come as moments (milliseconds since 1970, UTC): the minute of the day here
		double SchedMs = 0, ExpMs = 0;
		if (!(*R)->TryGetNumberField(TEXT("sched"), SchedMs) || Flight.IsEmpty()) continue;
		if (!(*R)->TryGetNumberField(TEXT("exp"), ExpMs)) ExpMs = SchedMs;
		const FTimespan Local = FDateTime::Now() - FDateTime::UtcNow();
		auto MinOf = [&](double Ms) { const FDateTime T = FDateTime(1970, 1, 1) + FTimespan::FromMilliseconds(Ms) + Local; return T.GetHour() * 60 + T.GetMinute(); };
		const FString Sched = Clock(MinOf(SchedMs)), Exp = Clock(MinOf(ExpMs));
		// the place as people say it: "EKCH Copenhagen" is said "Copenhagen"
		{ FString Code, Name; if (Place.Split(TEXT(" "), &Code, &Name) && Code.Len() >= 3 && Code.Len() <= 4 && Code.ToUpper() == Code && !Name.IsEmpty()) Place = Name; }
		const bool bNew = !Departures.Contains(Flight);
		FDeparture& D = Departures.FindOrAdd(Flight);
		D.Flight = Flight; D.Place = Place;
		D.Sched = Minutes(Sched);
		const int32 Was = D.Exp;
		D.Exp = Minutes(Exp) >= 0 ? Minutes(Exp) : D.Sched;
		D.Gate = GateOf(Flight);
		const FString S = Status.ToLower();
		if (bNew)
		{
			// what has already happened isn't called again: only what comes from now on
			const int32 Left = ((D.Exp - NowMin) % 1440 + 2160) % 1440 - 720;
			if (Left <= 35) D.bBoarding = true;
			if (Left <= 25) D.bPaged = true;
			if (Left <= 15) D.bFinal = true;
			if (Left <= 10) D.bClosed = true;
			D.Status = S;
			continue;
		}
		if (S != D.Status)
		{
			if (S.Contains(TEXT("cancel")))
				Announce(FString::Printf(TEXT("%s regrets to announce that flight %s to %s has been cancelled. Passengers are requested to contact the %s service desk in the main hall."), *AirlineName(), *Flight, *Place, *AirlineName()));
			else if (S.Contains(TEXT("delay")) && D.Exp != Was)
				Announce(FString::Printf(TEXT("%s regrets to announce that flight %s to %s is delayed. The new expected departure time is %s. We apologise for any inconvenience."), *AirlineName(), *Flight, *Place, *Clock(D.Exp)));
			D.Status = S;
		}
	}
}

FString AADPHUD::AirlineName() const { return Airline.IsEmpty() ? FString(TEXT("Airport Dynasty")) : Airline; }

void AADPHUD::SimCalls()
{
	const UADPSim* Sim = UADPSim::Get(this);
	if (!Sim || !ADPBoards::Live(this)) return;
	const FDateTime NowL = ADPBoards::Local(Sim->Now());
	const int32 NowMin = NowL.GetHour() * 60 + NowL.GetMinute();
	TSet<FString> Seen;
	for (const FADPBoardRow& R : ADPBoards::Rows(this, false, 64))
	{
		if (R.Status.StartsWith(TEXT("Departed"))) continue;
		// (by its planned leg, not its number: the same number comes again tomorrow, with its calls)
		const FString Key = R.PlanId.IsEmpty() ? R.Flight : R.PlanId;
		Seen.Add(Key);
		const bool bNew = !Departures.Contains(Key);
		FDeparture& D = Departures.FindOrAdd(Key);
		D.Flight = R.Flight; D.PlanId = R.PlanId; D.Place = R.Place; D.Gate = R.Gate;
		D.Sched = R.Sched.GetHour() * 60 + R.Sched.GetMinute();
		D.Exp = R.Expected.GetHour() * 60 + R.Expected.GetMinute();   // (the real one, also once the delayed flight boards)
		for (const FADPAirline& A : Sim->World.Airlines) if (A.Id == R.AirlineId) { D.Who = A.Name; break; }
		if (bNew)
		{
			const int32 Left = ((D.Exp - NowMin) % 1440 + 2160) % 1440 - 720;
			if (Left <= 25) D.bPaged = true;
			D.bBoarding = R.bBoarding || R.Status == TEXT("Gate closed");
			D.bFinal = R.bFinalCall || R.Status == TEXT("Gate closed");
			D.bClosed = R.Status == TEXT("Gate closed");
			D.Status = R.Status;
			continue;
		}
		if (R.Status != D.Status)
		{
			const FString Who = D.Who.IsEmpty() ? AirlineName() : D.Who;
			if (R.Status == TEXT("Cancelled"))
			{
				// (its passengers walk here: the passenger flow has told them, with where they go)
				if (APaxFlow::CallsState(GetWorld(), R.PlanId) < 0)
					Announce(FString::Printf(TEXT("%s regrets to announce that flight %s to %s has been cancelled. Passengers are requested to contact the %s service desk in the main hall."), *Who, *R.Flight, *R.Place, *Who));
			}
			// (delays, gate changes, check-in: ADPCalls::Step)
			ADP_LOG(TEXT("Announcer: %s %s -> %s"), *R.Flight, *D.Status, *R.Status);
			D.Status = R.Status;
		}
	}
	// (gone, or taken out of the timetable: nothing more is called for it)
	for (auto It = Departures.CreateIterator(); It; ++It) if (!Seen.Contains(It->Key)) It.RemoveCurrent();
}

void AADPHUD::SaveNow()
{
	UADPSim* Sim = UADPSim::Get(this);
	if (!Sim || !Sim->IsRunning()) { Hint(TEXT("Nothing to save yet")); return; }
	SavePose();
	FString Slot;
	const FString Name = FString::Printf(TEXT("%s %s"), *ADPSite::Name(ADPSite::Id()), *FDateTime::Now().ToString(TEXT("%d.%m %H.%M")));
	const bool bOk = Sim->SaveNamed(Name, Slot);
	if (Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.__ueSaveGame && window.__ueSaveGame()"));   // (the menus' own career too)
	Hint(bOk ? FString::Printf(TEXT("Saved: %s"), *Name) : FString(TEXT("Couldn't save")));
}

void AADPHUD::SimToPhone()
{
	UADPSim* Sim = UADPSim::Get(this);
	if (!Sim || !Sim->IsRunning() || !Browser.IsValid() || !bMenusReady) return;
	auto Esc = [](const FString& T) { return T.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("'"), TEXT("\\'")).Replace(TEXT("\n"), TEXT("\\n")).Replace(TEXT("\r"), TEXT("")); };
	FString List; int32 N = 0;
	for (FADPNotice& No : Sim->World.Notices)
	{
		if (No.bSent || N >= 20) continue;
		No.bSent = true; ++N;
		FString K = No.Kind;
		if (No.Title == TEXT("Morning briefing")) K = TEXT("brief");
		else if (K == TEXT("cargo") || K == TEXT("charter") || K == TEXT("medical")) K = TEXT("jobs");
		else if (K == TEXT("health")) K = TEXT("staff");
		else if (K == TEXT("revenue") || K == TEXT("capital")) K = TEXT("finance");
		else if (K == TEXT("regional")) K = TEXT("news");
		List += FString::Printf(TEXT("%s{kind:'%s',title:'%s',text:'%s',prio:%d}"), List.IsEmpty() ? TEXT("") : TEXT(","), *Esc(K), *Esc(No.Title), *Esc(No.Text), No.Priority);
	}
	for (FADPNews& Nw : Sim->World.News)
	{
		if (Nw.bSent || N >= 30) continue;
		Nw.bSent = true; ++N;
		List += FString::Printf(TEXT("%s{kind:'news',title:'',text:'%s',prio:0}"), List.IsEmpty() ? TEXT("") : TEXT(","), *Esc(Nw.Headline));
	}
	if (!List.IsEmpty()) Browser->ExecuteJavascript(FString::Printf(TEXT("window.__ueSimMsgs && window.__ueSimMsgs([%s])"), *List));
}

namespace ADPCallText
{
	/** The boarding call (Bus: the apron bus words or empty). */
	FString Boarding(const FString& Who, const FString& F, const FString& Place, int32 Gate, const FString& Bus)
	{
		return FString::Printf(TEXT("Ladies and gentlemen, %s flight %s to %s is now boarding at gate %d.%s Please have your boarding pass and passport ready. Flight %s to %s, now boarding at gate %d."), *Who, *F, *Place, Gate, *Bus, *F, *Place, Gate);
	}
	/** The final call (Names: the late ones not yet there, or empty). */
	FString Final(const FString& Who, const FString& F, const FString& Place, int32 Gate, const FString& Names)
	{
		return FString::Printf(TEXT("This is the final call for %s flight %s to %s. %sWould all remaining passengers please proceed immediately to gate %d. This gate will close in five minutes. I repeat, final call for flight %s to %s, gate %d."),
			*Who, *F, *Place, Names.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("Would passenger %s please make your way to gate %d now. I repeat, passenger %s, to gate %d. "), *Names, Gate, *Names, Gate), Gate, *F, *Place, Gate);
	}
}

void AADPHUD::RunCalls()
{
	SimCalls();
	ADPCalls::Step(this);   // (everything else the airport announces: to-do 289)
	SimToPhone();
	auto Announce2 = [](const FString& W) { Announce(W, 2); };
	const UADPSim* SimNow = UADPSim::Get(this);
	const bool bLive = SimNow && ADPBoards::Live(this);
	const FDateTime Now = bLive ? ADPBoards::Local(SimNow->Now()) : FDateTime::Now();   // (the airport's own time)
	const float NowMin = Now.GetHour() * 60 + Now.GetMinute() + Now.GetSecond() / 60.f;
	// now and then (every 12 to 20 minutes): a passenger or a car's driver asked for, something found, or a notice for everyone
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	static float NextSecurityAt = -1.f;
	if (NextSecurityAt < 0 || NextSecurityAt > T + 3600.f) NextSecurityAt = T + FMath::FRandRange(2.f, 6.f) * 60.f;
	else if (T >= NextSecurityAt) { NextSecurityAt = T + FMath::FRandRange(20.f, 30.f) * 60.f; ADPCalls::Security(this); }
	if (NextInfoAt < 0) NextInfoAt = T + FMath::FRandRange(5.f, 10.f) * 60.f;
	else if (T >= NextInfoAt)
	{
		NextInfoAt = T + FMath::FRandRange(12.f, 20.f) * 60.f;
		// a passenger with plenty of time: their flight leaves an hour or more from now
		FString Place;
		for (const TPair<FString, FDeparture>& It : Departures) { const float L = FMath::Fmod(It.Value.Exp - NowMin + 2160.f, 1440.f) - 720.f; if (L >= 60.f) { Place = It.Value.Place; break; } }
		ADPCalls::Notice(this, Plan, PassengerName(GetTypeHash(Now.ToString()) ^ 0x5bd1e995u), Place);
	}
	for (TPair<FString, FDeparture>& It : Departures)
	{
		FDeparture& D = It.Value;
		const FString& F = D.Flight;
		const FString Who = D.Who.IsEmpty() ? AirlineName() : D.Who;
		float Left = FMath::Fmod(D.Exp - NowMin + 2160.f, 1440.f) - 720.f;
		if (Left < -30.f) continue;
		if (D.Status == TEXT("Cancelled") || D.Status == TEXT("Delayed")) continue;
		// what the boards say; without a career the same minutes by the clock
		const bool bShut = bLive ? D.Status == TEXT("Gate closed") : Left <= 10.f;
		const bool bLast = bShut || (bLive ? D.Status == TEXT("Final call") : Left <= 15.f);
		const bool bBoards = bLast || (bLive ? D.Status == TEXT("Boarding") : Left <= 35.f);
		if (bBoards && bLive && APaxFlow::CallsState(GetWorld(), D.PlanId) >= 0) { D.bBoarding = true; if (bLast) D.bFinal = true; }   // (its passengers walk here: the passenger flow calls its boarding and its final call)
		if (!D.bBoarding && bBoards)
		{
			D.bBoarding = true;
			Announce(ADPCallText::Boarding(Who, F, D.Place, D.Gate, ADPCalls::Bus(this, D.PlanId)));
		}
		if (!D.bPaged && bBoards && bLive && APaxFlow::CallsState(GetWorld(), D.PlanId) >= 0) D.bPaged = true;   // (its passengers walk: the real late ones are paged by name from PaxLate.cpp)
		if (!D.bPaged && bBoards && Left <= 25.f)
		{
			D.bPaged = true;
			// one or two passengers not yet at the gate (some flights have none); the same each time for this flight today
			const uint32 Seed = GetTypeHash(F + Now.ToString(TEXT("%Y%m%d")));
			const int32 Count = Seed % 100 < 45 ? 1 : Seed % 100 < 60 ? 2 : 0;
			for (int32 i = 0; i < Count; ++i)
			{
				FLatePassenger P;
				const uint32 S2 = Seed * 2654435761u + i * 97u;
				P.Name = PassengerName(S2);
				// how far they are from the gate when they hear it: two to sixteen minutes' brisk walk
				const float WalkMin = 2.f + (S2 >> 8) % 1500 / 100.f;
				const float Time = Left - 10.f;   // until the gate closes
				P.bRun = WalkMin > Time * 0.75f;
				P.ArriveAt = NowMin + (P.bRun ? WalkMin * 0.55f : WalkMin);
				D.Late.Add(P);
				Announce2(FString::Printf(TEXT("This is a passenger announcement. Would passenger %s, travelling to %s on %s flight %s, please proceed immediately to gate %d, where your flight is ready to depart. I repeat, passenger %s, to gate %d, please."), *P.Name, *D.Place, *Who, *F, D.Gate, *P.Name, D.Gate));
			}
		}
		for (FLatePassenger& P : D.Late) if (!P.bBoarded && !D.bClosed && NowMin >= P.ArriveAt) P.bBoarded = true;
		if (!D.bFinal && bLast)
		{
			D.bFinal = true;
			FString Names;
			for (const FLatePassenger& P : D.Late) if (!P.bBoarded) Names += (Names.IsEmpty() ? TEXT("") : TEXT(" and ")) + P.Name;
			Announce(ADPCallText::Final(Who, F, D.Place, D.Gate, Names));
		}
		if (!D.bClosed && bShut)
		{
			D.bClosed = true;
			Announce(FString::Printf(TEXT("Ladies and gentlemen, %s flight %s to %s is now closed. Boarding is complete, and the aircraft is preparing for departure. Once again, flight %s to %s is now closed."), *Who, *F, *D.Place, *F, *D.Place));
			for (const FLatePassenger& P : D.Late)
				ADP_LOG(TEXT("Flight %s: %s %s"), *F, *P.Name, P.bBoarded ? (P.bRun ? TEXT("ran to the gate and boarded") : TEXT("walked to the gate and boarded")) : TEXT("did not reach the gate in time"));
		}
	}
}

bool AADPHUD::TestCall(const FString& Event, int32 Gate, const FString& Extra, FString& Said)
{
	// one call now, worded from a real departure on the boards (that gate's first, else the next one with a gate) - the voice test
	const FDeparture* D = nullptr;
	for (const TPair<FString, FDeparture>& It : Departures)
	{
		const FDeparture& X = It.Value;
		if (X.Status == TEXT("Departed") || X.Status == TEXT("Cancelled") || X.Gate <= 0) continue;
		if (X.Gate == Gate) { D = &X; break; }
		if (!D) D = &X;
	}
	static int32 TestN = 0;
	const FString Key = FString::Printf(TEXT("test%d"), ++TestN);   // (each test call heard, never held back as a repeat)
	if (Event == TEXT("security")) { ADPCalls::Security(this); Said = TEXT("the recorded security message"); return true; }
	if (Event == TEXT("bag"))
	{
		const FString Where = Extra.IsEmpty() ? FString(TEXT("the main hall")) : Extra;
		Said = FString::Printf(TEXT("unattended-bag in %s"), *Where);
		return ADPCalls::Say(this, TEXT("unattended-bag"), {{TEXT("where"), Where}}, Key);
	}
	if (!D) { Said = TEXT("no departure with a gate on the boards"); return false; }
	const FString Who = D->Who.IsEmpty() ? AirlineName() : D->Who;
	const int32 G = Gate > 0 ? Gate : D->Gate;
	if (Event == TEXT("boarding")) { Said = ADPCallText::Boarding(Who, D->Flight, D->Place, G, ADPCalls::Bus(this, D->PlanId)); Announce(Said, 1, true); return true; }
	if (Event == TEXT("final")) { Said = ADPCallText::Final(Who, D->Flight, D->Place, G, Extra); Announce(Said, 1, true); return true; }
	if (Event == TEXT("gate"))
	{
		const int32 Old = D->Gate, New = G != Old ? G : Old + 1;
		Said = FString::Printf(TEXT("gate-change %s from %d to %d"), *D->Flight, Old, New);
		return ADPCalls::Say(this, TEXT("gate-change"), {{TEXT("who"), Who}, {TEXT("flight"), D->Flight}, {TEXT("place"), D->Place}, {TEXT("gate"), FString::FromInt(New)}, {TEXT("old"), FString::FromInt(Old)}}, Key);
	}
	if (Event == TEXT("delay"))
	{
		const int32 Min = (D->Exp >= 0 ? D->Exp : D->Sched) + 40;
		const FString Time = FString::Printf(TEXT("%02d:%02d"), (Min / 60) % 24, Min % 60);
		FString Why = ADPCalls::Reason(this, D->PlanId);
		Said = FString::Printf(TEXT("delay %s to %s (%s)"), *D->Flight, *Time, *Why);
		return ADPCalls::Say(this, TEXT("delay"), {{TEXT("who"), Who}, {TEXT("flight"), D->Flight}, {TEXT("place"), D->Place}, {TEXT("time"), Time}, {TEXT("why"), Why}}, Key);
	}
	Said = FString::Printf(TEXT("no such call: %s"), *Event);
	return false;
}
#pragma endregion

#pragma region The preview pack (-UIPack)
// One of each kind of call, made with the announcer's voice and the loudspeakers as heard in the main hall, written to
// Saved/AnnouncementPack.wav (the chime before each, a pause between), for listening to outside the game.
void AADPHUD::WritePreviewPack()
{
	const TCHAR* Lines[] = {
		TEXT("Ladies and gentlemen, Atlantic North flight A T N 2 0 1 to Copenhagen is now boarding at gate 3. Please have your boarding pass and passport ready."),
		TEXT("Atlantic North regrets to announce that flight A T N 5 4 0 to Edinburgh is delayed. The new expected departure time is 14:35. We apologise for any inconvenience."),
		TEXT("This is a passenger announcement. Would passenger Mr Jon Hansen, travelling to Oslo on Atlantic North flight A T N 3 1 8, please proceed immediately to gate 6, where your flight is ready to depart."),
		TEXT("This is the final call for Atlantic North flight A T N 3 1 8 to Oslo. Would Mr Jon Hansen please make your way to gate 6 now. Would all remaining passengers please proceed immediately to gate 6. This gate will close in five minutes."),
		TEXT("Atlantic North flight A T N 3 1 8 to Oslo is now closed. Gate 6 is closed."),
		TEXT("This is a passenger announcement. Would passenger Ms Sophie Favre, travelling to Geneva, please contact the information desk in the main hall. Thank you."),
		TEXT("For safety and security reasons, please do not leave your baggage unattended at any time. Unattended baggage may be removed and destroyed by security."),
	};
	TArray<int16> All;
	for (const TCHAR* L : Lines)
	{
		for (const float Hz : {659.f, 523.f})
			for (int32 i = 0; i < 24000 * 0.8f; ++i)
			{
				const float T = i / 24000.f, Env = FMath::Exp(-T * 3.2f) * FMath::Min(1.f, T * 40.f);
				All.Add(int16((FMath::Sin(2 * PI * Hz * T) + 0.12f * FMath::Sin(4 * PI * Hz * T)) * Env * 0.3f * 32767));
			}
		All.AddZeroed(24000 / 10);
		// Windows' speech runs on a thread of its own (it can't start on the game's thread)
		const FString Line = L;
		All.Append(Intercom(Async(EAsyncExecution::Thread, [Line]() { return WindowsVoice(Line); }).Get(), 24000));
		All.AddZeroed(24000);
	}
	TArray<uint8> W;
	auto U32 = [&W](uint32 V) { W.Append(reinterpret_cast<uint8*>(&V), 4); };
	auto U16 = [&W](uint16 V) { W.Append(reinterpret_cast<uint8*>(&V), 2); };
	W.Append((const uint8*)"RIFF", 4); U32(36 + All.Num() * 2); W.Append((const uint8*)"WAVEfmt ", 8); U32(16); U16(1); U16(1); U32(24000); U32(48000); U16(2); U16(16);
	W.Append((const uint8*)"data", 4); U32(All.Num() * 2); W.Append(reinterpret_cast<const uint8*>(All.GetData()), All.Num() * 2);
	FFileHelper::SaveArrayToFile(W, *(FPaths::ProjectSavedDir() / TEXT("AnnouncementPack.wav")));
	ADP_LOG(TEXT("Announcement pack written: %.0f s"), All.Num() / 24000.f);
}
#pragma endregion
