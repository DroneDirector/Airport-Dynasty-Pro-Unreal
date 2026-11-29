#include "ChatterboxTestCommandlet.h"
#include "Chatterbox.h"
#include "ADPLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static void CbTestWriteWav(const FString& Path, const TArray<int16>& Pcm)
{
	TArray<uint8> W;
	auto U32 = [&W](uint32 V) { W.Append(reinterpret_cast<const uint8*>(&V), 4); };
	auto U16 = [&W](uint16 V) { W.Append(reinterpret_cast<const uint8*>(&V), 2); };
	const uint32 Bytes = uint32(Pcm.Num()) * 2;
	W.Append(reinterpret_cast<const uint8*>("RIFF"), 4); U32(36 + Bytes); W.Append(reinterpret_cast<const uint8*>("WAVEfmt "), 8);
	U32(16); U16(1); U16(1); U32(24000); U32(48000); U16(2); U16(16);
	W.Append(reinterpret_cast<const uint8*>("data"), 4); U32(Bytes);
	W.Append(reinterpret_cast<const uint8*>(Pcm.GetData()), Bytes);
	FFileHelper::SaveArrayToFile(W, *Path);
}

int32 UChatterboxTestCommandlet::Main(const FString& Params)
{
	// the tokenizer first (compared with Tools/chatterbox_ref.py's ids by the test script)
	for (const TCHAR* T : {TEXT("Good morning, welcome aboard flight AD 214 to Geneva."), TEXT("Ma'am, your gate has changed to B12 - it's a five-minute walk."), TEXT("[sigh] I suppose we will miss the connection.")})
	{
		TArray<FString> S; for (const int64 I : ADPChatterbox::Tokenize(T)) S.Add(FString::Printf(TEXT("%lld"), I));
		ADP_LOG(TEXT("CBTEST tok %s"), *FString::Join(S, TEXT(",")));
	}
	FString St;
	const double T0 = FPlatformTime::Seconds();
	if (!ADPChatterbox::LoadBlocking(St)) { ADP_ERROR(TEXT("CBTEST load FAILED after %.1f s"), FPlatformTime::Seconds() - T0); return 1; }
	ADP_LOG(TEXT("CBTEST loaded: %s"), *St);
	struct FL { const TCHAR* Text; const TCHAR* Voice; float Ex; };
	const FL Lines[] = {
		{TEXT("Pushback complete, brakes set. You are clear to start engines."), TEXT("vctk_p232"), 0.5f},
		{TEXT("Excuse me, I have been standing here for an hour and nobody has told us anything!"), TEXT("vctk_p294"), 0.9f},
		{TEXT("Fuel truck is on its way. It will be with you in two minutes."), TEXT("bf_alice"), 0.5f},   // (a Kokoro name: resolved by gender)
	};
	const FString Out = FPaths::ProjectSavedDir() / TEXT("ChatterboxTest");
	IFileManager::Get().MakeDirectory(*Out, true);
	int32 Bad = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
	{
		TArray<int16> Pcm;
		const bool bOk = ADPChatterbox::SpeakBlocking(Lines[i].Text, Lines[i].Voice, Lines[i].Ex, Pcm, St, false);
		ADP_LOG(TEXT("CBTEST line %d %s (%s): %s"), i, bOk ? TEXT("ok") : TEXT("FAILED"), *ADPChatterbox::Resolve(Lines[i].Voice), *St);
		if (bOk) CbTestWriteWav(Out / FString::Printf(TEXT("line%d.wav"), i), Pcm); else ++Bad;
	}
	// the cache: the first line again, from Saved/VoiceCache
	TArray<int16> Again;
	ADPChatterbox::SpeakBlocking(Lines[0].Text, Lines[0].Voice, Lines[0].Ex, Again, St, true);
	ADP_LOG(TEXT("CBTEST cached repeat: %s"), *St);
	ADP_LOG(TEXT("CBTEST done, %d failed"), Bad);
	return Bad ? 1 : 0;
}
