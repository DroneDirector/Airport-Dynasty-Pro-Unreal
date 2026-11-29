#include "CrewVoice.h"
#include "ADPLog.h"
#include "UI/ADPHUD.h"
#include "G2P.h"
#include "Chatterbox.h"
#include "LipSync.h"
#include "TimerManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "Async/Async.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool ADPKokoroSay(const TArray<TArray<int64>>& Sentences, const FString& VoiceName, float Speed, TArray<int16>& Pcm);

namespace ADPCrewVoice
{
	struct FAsk { TWeakObjectPtr<AActor> Who; FString Voice, Person; EMood Mood = EMood::Calm; FString Words; };
#pragma region What is being said
	struct FSpeechPend { TWeakObjectPtr<const AActor> Who; bool bPa = false; double T = 0.0; };
	struct FSpeechAsk { TWeakObjectPtr<AActor> Who; bool bPa = false; int32 N = 0; };
	static TArray<FSpeechPend> GSpeechPend;
	static TArray<FSpeechAsk> GSpeechAsks;
	static int32 GSpeechAskN = 0, GSpeechPlayN = 0;
	static double GSpeechEnds = 0.0;
	void SpeechAsked(const AActor* Who)
	{
		++GSpeechAskN;
		FSpeechAsk Ak; Ak.Who = const_cast<AActor*>(Who); Ak.bPa = !Who; Ak.N = GSpeechAskN; GSpeechAsks.Add(Ak);
		if (GSpeechAsks.Num() > 16) GSpeechAsks.RemoveAt(0);
		FSpeechPend Pd; Pd.Who = Who; Pd.bPa = !Who; Pd.T = FPlatformTime::Seconds(); GSpeechPend.Add(Pd);
	}
	void SpeechMade(const AActor* Who)
	{
		const int32 Ix = GSpeechPend.IndexOfByPredicate([Who](const FSpeechPend& Pd) { return Who ? Pd.Who.Get() == Who : Pd.bPa; });
		if (Ix != INDEX_NONE) GSpeechPend.RemoveAt(Ix);
	}
	static TMap<TWeakObjectPtr<const AActor>, double> GSpeechEndOf;
	void SpeechPlays(float Seconds, const AActor* Who)
	{
		++GSpeechPlayN; const double End = FPlatformTime::Seconds() + Seconds; GSpeechEnds = FMath::Max(GSpeechEnds, End);
		if (!Who) return;
		if (GSpeechEndOf.Num() > 64) for (auto It = GSpeechEndOf.CreateIterator(); It; ++It) if (!It->Key.IsValid()) It.RemoveCurrent();
		double& E = GSpeechEndOf.FindOrAdd(TWeakObjectPtr<const AActor>(Who), 0.0); E = FMath::Max(E, End);
	}
	void SpeechOf(const AActor* Who, bool& bWaiting, double& EndsAt)
	{
		const double Now = FPlatformTime::Seconds();
		bWaiting = GSpeechPend.ContainsByPredicate([Who, Now](const FSpeechPend& Pd) { return Now - Pd.T <= 25.0 && (Who ? Pd.Who.Get() == Who : Pd.bPa); });
		const double* E = Who ? GSpeechEndOf.Find(TWeakObjectPtr<const AActor>(Who)) : &GSpeechEnds; EndsAt = E ? *E : 0.0;
	}
	FSpeechNow SpeechNow()
	{
		const double Now = FPlatformTime::Seconds();
		GSpeechPend.RemoveAll([Now](const FSpeechPend& Pd) { return Now - Pd.T > 25.0 || (!Pd.bPa && !Pd.Who.IsValid()); });
		FSpeechNow Sn; Sn.Open = GSpeechPend.Num(); Sn.Asked = GSpeechAskN; Sn.Played = GSpeechPlayN; Sn.EndsAt = GSpeechEnds;
		return Sn;
	}
	bool SpeakerAfter(int32 After, AActor*& Who, int32* N)
	{
		for (int32 k = 0; k < GSpeechAsks.Num(); ++k)   // (a speaker gone is passed over)
			if (GSpeechAsks[k].N > After && (GSpeechAsks[k].bPa || GSpeechAsks[k].Who.IsValid())) { Who = GSpeechAsks[k].Who.Get(); if (N) *N = GSpeechAsks[k].N; return true; }
		return false;
	}
#pragma endregion
	static TMap<int32, FAsk> Asks;
	static int32 NextId = 100000;
	void Speak(const FAsk& Ask, TArray<TArray<int64>>&& Sentences);   // (on a worker thread)

	/** What each mood does to the sound: louder (dB), brighter (the highs over ~1.8 kHz lifted), compressed (ratio), and
	 *  how far it carries (the falloff, cm; the full-volume shape round the head, cm). */
	struct FMoodFx { float Db, Bright, Ratio, Falloff, Extent; };
	static const FMoodFx MoodFx[4] = {
		{0.f, 0.f, 1.f, 2800.f, 120.f},     // calm
		{2.f, 0.15f, 2.f, 3400.f, 150.f},   // frustrated
		{6.f, 0.45f, 3.f, 5000.f, 250.f},   // angry
		{9.f, 0.8f, 4.f, 7000.f, 300.f}};   // furious
	static const TCHAR* MoodName(EMood M) { static const TCHAR* N[] = {TEXT("calm"), TEXT("frustrated"), TEXT("angry"), TEXT("furious")}; return N[uint8(M) & 3]; }

	static USoundAttenuation* Att(EMood M)
	{
		static USoundAttenuation* A[4] = {nullptr, nullptr, nullptr, nullptr};
		USoundAttenuation*& Mine = A[uint8(M) & 3];
		if (!Mine)
		{
			const FMoodFx& Fx = MoodFx[uint8(M) & 3];
			Mine = NewObject<USoundAttenuation>(GetTransientPackage()); Mine->AddToRoot();
			FSoundAttenuationSettings& S = Mine->Attenuation;
			S.bAttenuate = true; S.bSpatialize = true; S.AttenuationShapeExtents = FVector(Fx.Extent); S.FalloffDistance = Fx.Falloff;
			S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; S.dBAttenuationAtMax = -50.f;
			// (a voice through the engines' noise and round the aircraft: muffled behind things - the sound placement rule)
			S.bEnableOcclusion = true; S.OcclusionTraceChannel = ECC_Visibility; S.OcclusionLowPassFilterFrequency = 1800.f; S.OcclusionVolumeAttenuation = 0.5f;
		}
		return Mine;
	}

#pragma region The voice for a person
	/** A stable, well-mixed hash (the same key gives the same voice every run; GateAgent2 and GateAgent3 land far apart). */
	static uint32 MixHash(const FString& Key, uint32 Salt)
	{
		uint32 H = FCrc::StrCrc32(*Key) ^ Salt;
		H ^= H >> 16; H *= 0x7feb352du; H ^= H >> 15; H *= 0x846ca68bu; H ^= H >> 16;
		return H;
	}

	/** Each built MetaHuman's skin tone (u: 0.05 light .. 0.95 dark), from Data/people-roster.json. */
	static float SkinOf(const FString& Body)
	{
		static TMap<FString, float> Skin; static bool bRead = false;
		if (!bRead)
		{
			bRead = true;
			FString Text; TArray<TSharedPtr<FJsonValue>> Rows;
			if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/people-roster.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows))
				for (const TSharedPtr<FJsonValue>& V : Rows)
				{
					const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr; double U = 0.0;
					if (O.IsValid() && O->TryGetNumberField(TEXT("skin"), U)) Skin.Add(O->GetStringField(TEXT("name")), float(U));
				}
			if (!Skin.Num()) ADP_WARN(TEXT("CrewVoice: no skin tones in Data/people-roster.json (Tools/make_people_roster.py) - voices by gender and age only"));
		}
		const float* U = Skin.Find(Body);
		return U ? *U : -1.f;
	}

	/** The accent group of a country (ISO code); empty if none fits. Never Scottish, Irish or Welsh (none in voices.json). */
	static FString GroupOfCountry(const FString& C0)
	{
		const FString C = C0.ToUpper();
		static const TCHAR* Map[][2] = {
			{TEXT("CH"), TEXT("German-speaking")}, {TEXT("DE"), TEXT("German-speaking")}, {TEXT("AT"), TEXT("German-speaking")}, {TEXT("LI"), TEXT("German-speaking")},
			{TEXT("FR"), TEXT("French-speaking")}, {TEXT("BE"), TEXT("French-speaking")}, {TEXT("LU"), TEXT("French-speaking")}, {TEXT("MC"), TEXT("French-speaking")},
			{TEXT("GB"), TEXT("British")}, {TEXT("UK"), TEXT("British")}, {TEXT("US"), TEXT("North American")}, {TEXT("CA"), TEXT("North American")},
			{TEXT("AU"), TEXT("Oceanian")}, {TEXT("NZ"), TEXT("Oceanian")},
			{TEXT("NG"), TEXT("West African")}, {TEXT("GH"), TEXT("West African")}, {TEXT("SN"), TEXT("West African")}, {TEXT("CI"), TEXT("West African")}, {TEXT("CM"), TEXT("West African")},
			{TEXT("ZA"), TEXT("Southern African")}, {TEXT("ZW"), TEXT("Southern African")}, {TEXT("NA"), TEXT("Southern African")}, {TEXT("BW"), TEXT("Southern African")},
			{TEXT("KE"), TEXT("East African")}, {TEXT("TZ"), TEXT("East African")}, {TEXT("UG"), TEXT("East African")}, {TEXT("ET"), TEXT("East African")}, {TEXT("RW"), TEXT("East African")},
			{TEXT("IN"), TEXT("South Asian")}, {TEXT("PK"), TEXT("South Asian")}, {TEXT("BD"), TEXT("South Asian")}, {TEXT("LK"), TEXT("South Asian")}, {TEXT("NP"), TEXT("South Asian")},
			{TEXT("CN"), TEXT("East Asian")}, {TEXT("HK"), TEXT("East Asian")}, {TEXT("TW"), TEXT("East Asian")}, {TEXT("JP"), TEXT("East Asian")}, {TEXT("KR"), TEXT("East Asian")},
			{TEXT("PH"), TEXT("Southeast Asian")}, {TEXT("MY"), TEXT("Southeast Asian")}, {TEXT("SG"), TEXT("Southeast Asian")}, {TEXT("TH"), TEXT("Southeast Asian")}, {TEXT("ID"), TEXT("Southeast Asian")}, {TEXT("VN"), TEXT("Southeast Asian")},
			{TEXT("MX"), TEXT("Latin American")}, {TEXT("BR"), TEXT("Latin American")}, {TEXT("AR"), TEXT("Latin American")}, {TEXT("CO"), TEXT("Latin American")}, {TEXT("CL"), TEXT("Latin American")}, {TEXT("PE"), TEXT("Latin American")},
			{TEXT("AE"), TEXT("Middle Eastern")}, {TEXT("SA"), TEXT("Middle Eastern")}, {TEXT("QA"), TEXT("Middle Eastern")}, {TEXT("EG"), TEXT("Middle Eastern")}, {TEXT("JO"), TEXT("Middle Eastern")}, {TEXT("LB"), TEXT("Middle Eastern")}, {TEXT("TR"), TEXT("Middle Eastern")}, {TEXT("IL"), TEXT("Middle Eastern")}};
		for (const auto& R : Map) if (C == R[0]) return R[1];
		return FString();
	}

	static bool IsAfrican(const FString& G) { return G == TEXT("West African") || G == TEXT("Southern African") || G == TEXT("East African"); }
	static int32 BandRank(const FString& B) { return B == TEXT("young") ? 0 : B == TEXT("middle") ? 1 : B == TEXT("older") ? 2 : -1; }

	FString VoiceFor(const FString& Key, bool bFemale, int32 Age, const FString& Body, const FString& Country)
	{
		const uint32 Pick = MixHash(Key, 0x2545F491u), Seed = MixHash(Key, 0x9E3779B9u);
		const FString Mine = FString::Printf(TEXT("|%08x"), Seed);
		const TArray<ADPChatterbox::FVoiceInfo> All = ADPChatterbox::PeopleVoices();
		if (!All.Num())
		{
			static const TCHAR* KMen[] = {TEXT("bm_george"), TEXT("bm_lewis"), TEXT("bm_daniel"), TEXT("bm_fable"), TEXT("am_michael"), TEXT("am_adam")};
			static const TCHAR* KWomen[] = {TEXT("bf_alice"), TEXT("bf_isabella"), TEXT("bf_lily"), TEXT("af_sarah")};
			return FString(bFemale ? KWomen[Pick % UE_ARRAY_COUNT(KWomen)] : KMen[Pick % UE_ARRAY_COUNT(KMen)]) + Mine;
		}
		// the accent groups that fit: by country; else by skin (dark: African; between: Asian, Middle Eastern, Latin
		// American - or now and then a European / English-speaking one; light or not known: British, American, ...)
		static const TCHAR* LightGroups[] = {TEXT("British"), TEXT("North American"), TEXT("Oceanian"), TEXT("German-speaking"), TEXT("French-speaking")};
		static const TCHAR* MidGroups[] = {TEXT("South Asian"), TEXT("Middle Eastern"), TEXT("Latin American"), TEXT("Southeast Asian"), TEXT("East Asian")};
		TSet<FString> Want;
		const FString ByCountry = Country.IsEmpty() ? FString() : GroupOfCountry(Country);
		float U = SkinOf(Body.IsEmpty() ? Key : Body);
		if (U < 0.f && !Body.IsEmpty()) U = SkinOf(Key);
		const bool bDark = ByCountry.IsEmpty() ? U >= 0.68f : IsAfrican(ByCountry);
		if (!ByCountry.IsEmpty()) Want.Add(ByCountry);
		else if (bDark) { Want.Add(TEXT("West African")); Want.Add(TEXT("Southern African")); Want.Add(TEXT("East African")); }
		else if (U >= 0.42f && ((Pick >> 24) % 10u) < 7u) { for (const TCHAR* Gr : MidGroups) Want.Add(Gr); }
		else { for (const TCHAR* Gr : LightGroups) Want.Add(Gr); }
		const int32 Band = Age < 0 ? -1 : Age <= 35 ? 0 : Age <= 55 ? 1 : 2;
		// the closest age among the fitting groups; no voice of those and the gender: any of the gender (never an African
		// voice for someone who isn't, nor the other way round), then any at all
		auto Gather = [&](TFunctionRef<bool(const ADPChatterbox::FVoiceInfo&)> Fits)
		{
			TArray<const ADPChatterbox::FVoiceInfo*> Best; int32 BestD = MAX_int32;
			for (const ADPChatterbox::FVoiceInfo& V : All)
			{
				if (V.bFemale != bFemale || !Fits(V)) continue;
				const int32 R = BandRank(V.AgeBand);
				const int32 D = (Band < 0 || R < 0) ? 0 : FMath::Abs(R - Band);
				if (D < BestD) { BestD = D; Best.Reset(); }
				if (D == BestD) Best.Add(&V);
			}
			return Best;
		};
		TArray<const ADPChatterbox::FVoiceInfo*> Can = Gather([&](const ADPChatterbox::FVoiceInfo& V) { return Want.Contains(V.Group); });
		if (!Can.Num()) Can = Gather([&](const ADPChatterbox::FVoiceInfo& V) { return IsAfrican(V.Group) == bDark; });
		if (!Can.Num()) Can = Gather([](const ADPChatterbox::FVoiceInfo&) { return true; });
		if (!Can.Num()) return ADPChatterbox::VoiceByGender(Key, bFemale) + Mine;
		return Can[Pick % uint32(Can.Num())]->Name + Mine;
	}
#pragma endregion

#pragma region The sound of a person and their mood
	/** The person's pitch (a ratio) and pace (a speed): the voice's own from voices.json (Chatterbox only), their own small
	 *  offset from the seed, a little quicker when angry. */
	static void PitchPace(const FString& Voice, EMood M, bool bChatterbox, float& Pitch, float& Pace)
	{
		Pitch = 1.f; Pace = 1.f;
		ADPChatterbox::FVoiceInfo I;
		if (bChatterbox && ADPChatterbox::VoiceInfo(Voice, I)) { Pitch = FMath::Pow(2.f, I.Pitch / 12.f); Pace = I.Pace; }
		int32 Bar;
		if (Voice.FindChar(TEXT('|'), Bar))
		{
			const uint32 Sd = FParse::HexNumber(*Voice.Mid(Bar + 1));
			Pitch *= 1.f + 0.08f * ((Sd & 0xFFFFu) / 65535.f - 0.5f);   // (+-4 %)
			Pace *= 1.f + 0.10f * ((Sd >> 16) / 65535.f - 0.5f);        // (+-5 %)
		}
		if (M == EMood::Angry) Pace *= 1.03f; else if (M == EMood::Furious) Pace *= 1.05f;
	}

	/** Longer or shorter by F without changing the pitch (overlap-add of 30 ms pieces, each lined up with the last: WSOLA). */
	static TArray<float> Stretch(const TArray<float>& X0, float F)
	{
		if (FMath::Abs(F - 1.f) < 0.004f || X0.Num() < 4096) return X0;
		constexpr int32 Wn = 720, Hs = Wn / 2, Tol = 120;
		TArray<float> X = X0; X.AddZeroed(Wn * 2);
		const int32 OutN = FMath::RoundToInt(X0.Num() * F);
		TArray<float> Y, Sum; Y.SetNumZeroed(OutN + Wn * 2); Sum.SetNumZeroed(OutN + Wn * 2);
		float Win[Wn];
		for (int32 j = 0; j < Wn; ++j) Win[j] = 0.5f - 0.5f * FMath::Cos(2.f * PI * j / Wn);
		const double Ha = Hs / double(F);
		int32 Prev = 0;
		for (int32 k = 0; ; ++k)
		{
			const int32 OutAt = k * Hs; if (OutAt >= OutN) break;
			const int32 Nominal = FMath::Min(int32(k * Ha + 0.5), X.Num() - Wn);
			int32 Best = Nominal;
			const int32 Nat = Prev + Hs;
			if (k > 0 && Nat + Wn <= X.Num())
			{
				float BestC = -FLT_MAX;
				for (int32 d = -Tol; d <= Tol; d += 2)
				{
					const int32 C = Nominal + d; if (C < 0 || C + Wn > X.Num()) continue;
					float Cr = 0.f; for (int32 j = 0; j < Wn; j += 4) Cr += X[C + j] * X[Nat + j];
					if (Cr > BestC) { BestC = Cr; Best = C; }
				}
			}
			if (Best < 0) break;
			for (int32 j = 0; j < Wn; ++j) { Y[OutAt + j] += X[Best + j] * Win[j]; Sum[OutAt + j] += Win[j]; }
			Prev = Best;
		}
		for (int32 i = 0; i < Y.Num(); ++i) if (Sum[i] > 1e-3f) Y[i] /= FMath::Max(Sum[i], 0.5f);
		Y.SetNum(OutN);
		return Y;
	}

	/** Read R times as fast (the pitch R times higher, R times shorter): cubic between the samples. */
	static TArray<float> Resample(const TArray<float>& X, float R)
	{
		if (FMath::Abs(R - 1.f) < 0.002f || X.Num() < 4) return X;
		const int32 N = int32(X.Num() / R);
		TArray<float> Y; Y.SetNumUninitialized(N);
		auto At = [&X](int32 i) { return X[FMath::Clamp(i, 0, X.Num() - 1)]; };
		for (int32 i = 0; i < N; ++i)
		{
			const double T = i * double(R); const int32 I0 = int32(T); const float Fr = float(T - I0);
			const float Ym = At(I0 - 1), Y0 = At(I0), Y1 = At(I0 + 1), Y2 = At(I0 + 2);
			const float C1 = 0.5f * (Y1 - Ym), C2 = Ym - 2.5f * Y0 + 2.f * Y1 - 0.5f * Y2, C3 = 0.5f * (Y2 - Ym) + 1.5f * (Y0 - Y1);
			Y[i] = ((C3 * Fr + C2) * Fr + C1) * Fr + Y0;
		}
		return Y;
	}

	/** The person's pitch and pace, then the mood's sound (brighter, compressed, made up to near full scale). Any thread. */
	static void Shape(TArray<int16>& Pcm, const FString& Voice, EMood M, bool bChatterbox)
	{
		if (Pcm.Num() < 64) return;
		float Pitch, Pace; PitchPace(Voice, M, bChatterbox, Pitch, Pace);
		TArray<float> X; X.SetNumUninitialized(Pcm.Num());
		for (int32 i = 0; i < Pcm.Num(); ++i) X[i] = Pcm[i] / 32768.f;
		// stretched by Pitch / Pace, then read Pitch times as fast: the pitch times Pitch, the length / Pace
		X = Resample(Stretch(X, Pitch / Pace), Pitch);
		const FMoodFx& Fx = MoodFx[uint8(M) & 3];
		if (M != EMood::Calm)
		{
			const float A = FMath::Exp(-2.f * PI * 1800.f / 24000.f);
			const float Atk = FMath::Exp(-1.f / (0.005f * 24000.f)), Rel = FMath::Exp(-1.f / (0.08f * 24000.f));
			const float Thr = 0.12f;   // (-18 dBFS)
			float Lp = 0.f, Env = 0.f, Peak = 1e-4f;
			for (float& S : X)
			{
				Lp = (1.f - A) * S + A * Lp;
				S = S + Fx.Bright * (S - Lp);
				const float Mag = FMath::Abs(S);
				Env = Mag > Env ? Atk * Env + (1.f - Atk) * Mag : Rel * Env + (1.f - Rel) * Mag;
				if (Env > Thr) S *= Thr * FMath::Pow(Env / Thr, 1.f / Fx.Ratio) / Env;
				Peak = FMath::Max(Peak, FMath::Abs(S));
			}
			const float Up = FMath::Min(0.89f / Peak, 8.f);   // (made up to -1 dBFS)
			for (float& S : X) S *= Up;
		}
		Pcm.SetNumUninitialized(X.Num());
		for (int32 i = 0; i < X.Num(); ++i) Pcm[i] = int16(FMath::Clamp(FMath::RoundToInt(X[i] * 32767.f), -32767, 32767));
	}

	/** Angry and furious lines end their sentences with "!" (Chatterbox says them harder); "Mr." and "..." stay. */
	static FString Shouted(const FString& Words)
	{
		FString R = Words.TrimEnd();
		for (int32 i = 0; i < R.Len(); ++i)
		{
			if (R[i] != TEXT('.') || (i + 1 < R.Len() && !FChar::IsWhitespace(R[i + 1])) || (i > 0 && R[i - 1] == TEXT('.'))) continue;
			int32 W0 = i; while (W0 > 0 && FChar::IsAlpha(R[W0 - 1])) --W0;
			const FString Word = R.Mid(W0, i - W0);
			if (Word == TEXT("Mr") || Word == TEXT("Ms") || Word == TEXT("Mrs") || Word == TEXT("Dr") || Word == TEXT("St")) continue;
			R[i] = TEXT('!');
		}
		if (R.Len() && FChar::IsAlnum(R[R.Len() - 1])) R.AppendChar(TEXT('!'));
		return R;
	}

	/** The exaggeration for a mood, within what the voice passed its quality gate with (voices.json shoutMax). */
	static float MoodExaggeration(const FString& Voice, EMood M)
	{
		ADPChatterbox::FVoiceInfo I; const float Sm = ADPChatterbox::VoiceInfo(Voice, I) ? I.ShoutMax : 0.9f;
		switch (M)
		{
		case EMood::Frustrated: return FMath::Min(0.7f, Sm);
		case EMood::Angry: return FMath::Min(0.7f + 0.6f * FMath::Max(Sm - 0.7f, 0.f), Sm);
		case EMood::Furious: return Sm;
		default: return 0.5f;
		}
	}
#pragma endregion

	/** A finished (shaped) piece of voice, played from the speaker's head: as loud and as far as the mood. */
	static void Play(AActor* Who, const TArray<int16>& Pcm, const FString& Voice, const TCHAR* Engine, EMood M, const FString& Words)
	{
		if (!Who || !Pcm.Num()) return;
		USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(Who);
		W->SetSampleRate(24000); W->NumChannels = 1; W->Duration = Pcm.Num() / 24000.f; W->SoundGroup = SOUNDGROUP_Voice; W->bLooping = false;
		W->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
		const float Gain = FMath::Pow(10.f, MoodFx[uint8(M) & 3].Db / 20.f);
		UAudioComponent* Ac = UGameplayStatics::SpawnSoundAttached(W, Who->GetRootComponent(), NAME_None, FVector(0, 0, 165.f), EAttachLocation::KeepRelativeOffset, false, Gain, 1.f, 0.f, Att(M), nullptr, true);
		ADPLipSync::Start(Who, Pcm, 24000, Words, Gain, Ac);   // (every speaker's mouth with its words - LipSync.h; the one place every voice plays)
		SpeechPlays(Pcm.Num() / 24000.f, Who);
		ADP_LOG(TEXT("Voice: %s says %.1f s (%s, %s, %s)"), *Who->GetName(), Pcm.Num() / 24000.f, *Voice, Engine, MoodName(M));
	}

	static void SayKokoro(AActor* Speaker, const FString& Words, const FString& Voice, const FString& Person, EMood Mood);
	static void SayAs(AActor* Speaker, const FString& Words0, const FString& Voice, float Exaggeration, EMood Mood, const AActor* After = nullptr, float Gap = 0.f);

	void Say(AActor* Speaker, const FString& Words, const FString& Voice, float Exaggeration) { SayAs(Speaker, Words, Voice, Exaggeration, EMood::Calm); }
	void Say(AActor* Speaker, const FString& Words, const FString& Voice, EMood Mood) { SayAs(Speaker, Words, Voice, MoodExaggeration(Voice, Mood), Mood); }
	void Reply(AActor* Speaker, const AActor* To, const FString& Words, const FString& Voice, float Exaggeration, float Gap) { SayAs(Speaker, Words, Voice, Exaggeration, EMood::Calm, To, Gap); }
	void Reply(AActor* Speaker, const AActor* To, const FString& Words, const FString& Voice, EMood Mood, float Gap) { SayAs(Speaker, Words, Voice, MoodExaggeration(Voice, Mood), Mood, To, Gap); }

	// voices spread out nearby (owner 2026-11-29): two people near each other should not sound alike. When a person's
	// voice was heard from someone else within 30 m in the last 2 minutes, they take the next voice of the same group and
	// gender (same age band first) that nobody near used; the choice then stays theirs for the session.
	struct FHeard { FString Base, Person; FVector At; double T = 0.0; };
	static TArray<FHeard> Heard;
	static TMap<FString, FString> Chosen;   // (the person's "voice|seed" from VoiceFor -> the voice they speak with)

	static FString Spread(const AActor* Speaker, const FString& Voice)
	{
		int32 Bar;
		if (!Speaker || !Voice.FindChar(TEXT('|'), Bar)) return Voice;   // (a fixed voice, not a person's: as it is)
		const double Now = FPlatformTime::Seconds();
		const FVector At = Speaker->GetActorLocation();
		Heard.RemoveAll([Now](const FHeard& H) { return Now - H.T > 120.0; });
		FString Out;
		if (const FString* C = Chosen.Find(Voice)) Out = *C;
		else
		{
			Out = Voice;
			const FString Base = Voice.Left(Bar), Seed = Voice.Mid(Bar);
			TSet<FString> Near;   // (the voices others used near here lately)
			for (const FHeard& H : Heard) if (H.Person != Voice && FVector::DistSquared(H.At, At) < 3000.0 * 3000.0) Near.Add(H.Base);
			ADPChatterbox::FVoiceInfo Me;
			if (Near.Contains(Base) && ADPChatterbox::VoiceInfo(Base, Me))
			{
				const TArray<ADPChatterbox::FVoiceInfo> All = ADPChatterbox::PeopleVoices();   // (sorted by name: stable)
				TArray<const ADPChatterbox::FVoiceInfo*> Group;
				int32 From = 0;
				for (const ADPChatterbox::FVoiceInfo& V : All)
				{
					if (V.Group != Me.Group || V.bFemale != Me.bFemale) continue;
					if (V.Name == Base) From = Group.Num();
					Group.Add(&V);
				}
				FString Take;
				for (int32 Pass = 0; Pass < 2 && Take.IsEmpty(); ++Pass)
					for (int32 K = 1; K < Group.Num(); ++K)
					{
						const ADPChatterbox::FVoiceInfo* V = Group[(From + K) % Group.Num()];
						if (Near.Contains(V->Name) || (Pass == 0 && V->AgeBand != Me.AgeBand)) continue;
						Take = V->Name; break;
					}
				if (!Take.IsEmpty())
				{
					Out = Take + Seed;
					ADP_LOG(TEXT("Voice: %s's voice %s was heard nearby from someone else - %s instead"), *Speaker->GetName(), *Base, *Take);
				}
			}
			Chosen.Add(Voice, Out);
		}
		int32 B2; const FString OutBase = Out.FindChar(TEXT('|'), B2) ? Out.Left(B2) : Out;
		Heard.Add({OutBase, Voice, At, Now});
		if (Heard.Num() > 256) Heard.RemoveAt(0, Heard.Num() - 256);
		return Out;
	}

	/** One line's pieces in order: shaped on pool threads (they may finish out of turn), played on the game thread in
	 *  the order they came, each after the one before has ended (0.18 s apart). Game thread only, but Got. */
	struct FLine { double FreeAt = 0.0; int32 Got = 0, Next = 0; TMap<int32, TArray<int16>> Done;
		TWeakObjectPtr<const AActor> After; float Gap = 0.f; double AskedAt = 0.0; bool bTimer = false; };   // (a reply: its first piece waits for After's line)

	// (a reply made and waiting for the other one to finish - the test camera cuts to them just before they speak, owner 11-29)
	static TMap<TWeakObjectPtr<const AActor>, double> GSpeechReadyOf;
	bool SpeechReady(const AActor* Who)
	{
		const double* T = Who ? GSpeechReadyOf.Find(TWeakObjectPtr<const AActor>(Who)) : nullptr;
		return T && FPlatformTime::Seconds() - *T < 20.0;
	}
	static void PlayInTurn(const TWeakObjectPtr<AActor>& Who, const TSharedRef<FLine>& L, const FString& Voice, EMood Mood, const FString& Words)
	{
		AActor* A = Who.Get(); if (!A || !A->GetWorld()) { L->Done.Reset(); return; }
		UWorld* W = A->GetWorld();
		// a reply (owner 11-29: the talk flows, no waiting between the two): made while the other one still speaks, it
		// starts Gap after their line has ended - never on top of it (20 s at most, then it plays anyway)
		if (L->Next == 0 && L->After.IsValid() && L->Done.Contains(0))
		{
			bool bW = false; double End = 0.0; SpeechOf(L->After.Get(), bW, End);
			const double Pn = FPlatformTime::Seconds();
			if ((bW || Pn < End + L->Gap) && Pn - L->AskedAt < 20.0)
			{
				if (!GSpeechReadyOf.Contains(TWeakObjectPtr<const AActor>(A))) { if (GSpeechReadyOf.Num() > 32) for (auto It = GSpeechReadyOf.CreateIterator(); It; ++It) if (!It->Key.IsValid()) It.RemoveCurrent(); GSpeechReadyOf.Add(TWeakObjectPtr<const AActor>(A), Pn); }
				if (!L->bTimer)
				{
					L->bTimer = true; FTimerHandle Th;
					W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([Who, L, Voice, Mood, Words]() { L->bTimer = false; PlayInTurn(Who, L, Voice, Mood, Words); }), 0.04f, false);
				}
				return;
			}
			GSpeechReadyOf.Remove(TWeakObjectPtr<const AActor>(A));
			if (L->AskedAt > 0.0) ADP_LOG(TEXT("Voice: %s replies %.2f s after %s ended (made %.1f s after it was asked)"), *A->GetName(), Pn - End, *L->After->GetName(), Pn - L->AskedAt);
			L->After = nullptr;
		}
		while (TArray<int16>* P = L->Done.Find(L->Next))
		{
			TArray<int16> Pcm = MoveTemp(*P);
			const FString Piece = ADPLipSync::PieceWords(Words, L->Next);   // (this sentence's words)
			L->Done.Remove(L->Next); ++L->Next;
			const double Now = W->GetTimeSeconds(), At = FMath::Max(Now, L->FreeAt);
			L->FreeAt = At + Pcm.Num() / 24000.0 + 0.18;
			if (At - Now < 0.02) { Play(A, Pcm, Voice, TEXT("Chatterbox"), Mood, Piece); continue; }
			FTimerHandle Th;
			W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([Who, Pcm = MoveTemp(Pcm), Voice, Mood, Piece]() { Play(Who.Get(), Pcm, Voice, TEXT("Chatterbox"), Mood, Piece); }), float(At - Now), false);
		}
	}

	static void SayAs(AActor* Speaker, const FString& Words0, const FString& Voice0, float Exaggeration, EMood Mood, const AActor* After, float Gap)
	{
		if (!Speaker || !Speaker->GetWorld()) return;
		SpeechAsked(Speaker);
		const FString Words = Mood >= EMood::Angry ? Shouted(Words0) : Words0;
		const FString Voice = Spread(Speaker, Voice0);
		const FString Kv = ADPChatterbox::KokoroFallback(Voice);
		// (Settings - Sound: Kokoro for the people's voices = Chatterbox is never asked)
		if (!ADPChatterbox::ForPeople()) { SayKokoro(Speaker, Words, Kv, Voice, Mood); return; }
		ADPChatterbox::Start();   // (normally started after the loading screen; here if a line comes first)
		const APlayerController* PC = Speaker->GetWorld()->GetFirstPlayerController();
		if (!ADPChatterbox::IsReady() || !PC) { SayKokoro(Speaker, Words, Kv, Voice, Mood); return; }
		const FVector Ear = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Speaker->GetActorLocation();
		const float Dist = float(FVector::Dist(Ear, Speaker->GetActorLocation()));
		// sentence by sentence: each piece shaped off the game thread, then played in turn
		TWeakObjectPtr<AActor> Who(Speaker);
		TSharedRef<FLine> L = MakeShared<FLine>();
		L->After = After; L->Gap = Gap; L->AskedAt = FPlatformTime::Seconds();
		const FString Cb = ADPChatterbox::Resolve(Voice);
		auto OnPiece = [Who, L, Voice, Mood, Words](TArray<int16>&& Pcm0)
		{
			if (!Who.IsValid()) return;
			const int32 Idx = L->Got++;
			Async(EAsyncExecution::ThreadPool, [Who, L, Voice, Mood, Words, Idx, Pcm = MoveTemp(Pcm0)]() mutable
			{
				Shape(Pcm, Voice, Mood, true);
				AsyncTask(ENamedThreads::GameThread, [Who, L, Voice, Mood, Words, Idx, Pcm = MoveTemp(Pcm)]() mutable
				{
					L->Done.Add(Idx, MoveTemp(Pcm));
					PlayInTurn(Who, L, Voice, Mood, Words);
				});
			});
		};
		auto OnDone = [Who, Words, Kv, Voice, Mood](bool bOk, int32 Pieces)
		{
			if (!bOk && !Pieces && Who.IsValid()) SayKokoro(Who.Get(), Words, Kv, Voice, Mood);   // (Chatterbox failed or made way: Kokoro)
			else AsyncTask(ENamedThreads::GameThread, [Who]() { if (Who.IsValid()) SpeechMade(Who.Get()); });   // (all its pieces made)
		};
		if (!ADPChatterbox::Enqueue(Words, Cb, Exaggeration, Dist, OnPiece, OnDone)) SayKokoro(Speaker, Words, Kv, Voice, Mood);
	}

	static void SayKokoro(AActor* Speaker, const FString& Words, const FString& Voice, const FString& Person, EMood Mood)
	{
		if (!Speaker || !Speaker->GetWorld()) return;
		const APlayerController* PC = Speaker->GetWorld()->GetFirstPlayerController();
		AADPHUD* H = PC ? Cast<AADPHUD>(PC->GetHUD()) : nullptr;
		if (!H) return;
		// (the words to sound numbers in Unreal itself - G2P.cpp; the menus' pronunciation only if ours can't)
		const FAsk Ask{Speaker, Voice, Person, Mood, Words};
		TWeakObjectPtr<AADPHUD> Hw(H);
		Async(EAsyncExecution::Thread, [Ask, Words, Hw]()
		{
			TArray<TArray<int64>> Sn = ADPG2P::Ready() ? ADPG2P::Ids(Words) : TArray<TArray<int64>>();
			if (!Sn.Num()) return;   // (no voice pack: the subtitle only - never the web layer, owner 2026-11-21)
			Speak(Ask, MoveTemp(Sn));
		});
	}

	void OnIds(int32 Id, const FString& IdsJson)
	{
		FAsk Ask0; if (!Asks.RemoveAndCopyValue(Id, Ask0) || !Ask0.Who.IsValid()) return;
		TArray<TSharedPtr<FJsonValue>> Lines;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(IdsJson), Lines) || !Lines.Num()) return;
		TArray<TArray<int64>> Sentences;
		for (const TSharedPtr<FJsonValue>& L : Lines)
		{
			const TArray<TSharedPtr<FJsonValue>>* A; if (!L.IsValid() || !L->TryGetArray(A)) continue;
			TArray<int64>& S = Sentences.AddDefaulted_GetRef(); for (const TSharedPtr<FJsonValue>& V : *A) S.Add(int64(V->AsNumber()));
		}
		Async(EAsyncExecution::Thread, [Ask0, Sentences = MoveTemp(Sentences)]() mutable { Speak(Ask0, MoveTemp(Sentences)); });
	}

	void Speak(const FAsk& Ask, TArray<TArray<int64>>&& Sentences)
	{
		{
			TArray<int16> Pcm;
			const bool bOk = ADPKokoroSay(Sentences, Ask.Voice, 1.0f, Pcm);
			if (bOk) Shape(Pcm, Ask.Person, Ask.Mood, false);   // (the person's own offset and the mood; Kokoro's voices have no voices.json pitch)
			AsyncTask(ENamedThreads::GameThread, [Ask, bOk, Pcm = MoveTemp(Pcm)]()
			{
				AActor* Who = Ask.Who.Get(); if (Who) SpeechMade(Who);
				if (!bOk || !Who || !Pcm.Num()) return;
				Play(Who, Pcm, Ask.Person, TEXT("Kokoro"), Ask.Mood, Ask.Words);
			});
		}
	}
}
