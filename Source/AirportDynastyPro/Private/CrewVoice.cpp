#include "CrewVoice.h"
#include "ADPLog.h"
#include "UI/ADPHUD.h"
#include "Chatterbox.h"
#include "LipSync.h"
#include "TimerManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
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


namespace ADPCrewVoice
{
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
	/** A piece of a speaker's line set to play later (its timer is running): their line ends no sooner than End (real s).
	 *  Booked before it plays, so a reply waiting for them never slips into the 0.18 s between two of their sentences. */
	static void SpeechBooked(const AActor* Who, double End)
	{
		if (!Who) return;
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
	/** Player talk (owner 12-01): when E was pressed on this person - the delay to their first sound is logged in Play. */
	static TWeakObjectPtr<AActor> GTalkWho;
	static double GTalkAt = 0.0;
	static bool GTalkTimed = true;

	static void Play(AActor* Who, const TArray<int16>& Pcm, const FString& Voice, const TCHAR* Engine, EMood M, const FString& Words)
	{
		if (!Who || !Pcm.Num()) return;
		if (!GTalkTimed && GTalkWho.Get() == Who)   // (the first sound after E: warn above 0.3 s)
		{
			GTalkTimed = true;
			const double Ms = (FPlatformTime::Seconds() - GTalkAt) * 1000.0;
			if (Ms > 300.0) ADP_WARN(TEXT("Voice: player talk - %s answered %.0f ms after E (over 0.3 s): \"%s\""), *Who->GetName(), Ms, *Words);
			else ADP_LOG(TEXT("Voice: player talk - %s answered %.0f ms after E"), *Who->GetName(), Ms);
		}
		USoundWaveProcedural* W = NewObject<USoundWaveProcedural>(Who);
		W->SetSampleRate(24000); W->NumChannels = 1; W->Duration = Pcm.Num() / 24000.f; W->SoundGroup = SOUNDGROUP_Voice; W->bLooping = false;
		W->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
		const float Gain = FMath::Pow(10.f, MoodFx[uint8(M) & 3].Db / 20.f);
		UAudioComponent* Ac = UGameplayStatics::SpawnSoundAttached(W, Who->GetRootComponent(), NAME_None, FVector(0, 0, 165.f), EAttachLocation::KeepRelativeOffset, false, Gain, 1.f, 0.f, Att(M), nullptr, true);
		ADPLipSync::Start(Who, Pcm, 24000, Words, Gain, Ac);   // (every speaker's mouth with its words - LipSync.h; the one place every voice plays)
		SpeechPlays(Pcm.Num() / 24000.f, Who);
		ADP_LOG(TEXT("Voice: %s says %.1f s (%s, %s, %s)"), *Who->GetName(), Pcm.Num() / 24000.f, *Voice, Engine, MoodName(M));
	}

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
	 *  the order they came, each after the one before has ended (0.18 s apart, real seconds - the game's speed never
	 *  squeezes a voice). Game thread only, but Got. Total: how many pieces the line has (-1 until Chatterbox is done);
	 *  the speaker counts as still being made (SpeechOf bWaiting) until every piece is set to play (11-30: a reply came
	 *  1 s into the line it answered - "made" was signalled before the last piece had even been shaped). */
	struct FLine { double FreeAt = 0.0; int32 Got = 0, Next = 0, Total = -1; bool bMade = false; TMap<int32, TArray<int16>> Done;
		TWeakObjectPtr<const AActor> After; float Gap = 0.f; double AskedAt = 0.0; bool bTimer = false; };   // (a reply: its first piece waits for After's line)

	/** A timer's delay (game seconds) for a wait of this many real seconds: timers run on the game's dilated clock. */
	static float GameDelay(const UWorld* W, double RealSeconds)
	{
		const AWorldSettings* Ws = W ? W->GetWorldSettings() : nullptr;
		const float Dil = Ws ? FMath::Max(Ws->GetEffectiveTimeDilation(), 0.0001f) : 1.f;
		return FMath::Max(0.001f, float(RealSeconds) * Dil);
	}

	// (a reply made and waiting for the other one to finish - the test camera cuts to them just before they speak, owner 11-29)
	static TMap<TWeakObjectPtr<const AActor>, double> GSpeechReadyOf;
	bool SpeechReady(const AActor* Who)
	{
		const double* T = Who ? GSpeechReadyOf.Find(TWeakObjectPtr<const AActor>(Who)) : nullptr;
		return T && FPlatformTime::Seconds() - *T < 20.0;
	}
	/** The whole line is set to play: the speaker is no longer "being made" (a reply to them now goes by their end). */
	static void LineMade(const TWeakObjectPtr<AActor>& Who, const TSharedRef<FLine>& L)
	{
		if (L->bMade || L->Total < 0 || L->Next < L->Total) return;
		L->bMade = true;
		if (Who.IsValid()) SpeechMade(Who.Get());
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
					W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([Who, L, Voice, Mood, Words]() { L->bTimer = false; PlayInTurn(Who, L, Voice, Mood, Words); }), GameDelay(W, 0.04), false);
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
			const double Now = FPlatformTime::Seconds(), At = FMath::Max(Now, L->FreeAt), Len = Pcm.Num() / 24000.0;
			L->FreeAt = At + Len + 0.18;
			SpeechBooked(A, At + Len);   // (their line runs at least this long: a reply waits for it)
			if (At - Now < 0.02) { Play(A, Pcm, Voice, TEXT("Chatterbox"), Mood, Piece); continue; }
			FTimerHandle Th;
			W->GetTimerManager().SetTimer(Th, FTimerDelegate::CreateLambda([Who, Pcm = MoveTemp(Pcm), Voice, Mood, Piece]() { Play(Who.Get(), Pcm, Voice, TEXT("Chatterbox"), Mood, Piece); }), GameDelay(W, At - Now), false);
		}
		LineMade(Who, L);
	}

	/** A line on its way to Chatterbox (owner 12-01: nobody visibly waits to speak - no retries, no 15 s wait): pre-made
	 *  lines play at once (loaded or not); the rest is made live with its priority. A line that cannot start now is not
	 *  said, and the reason is logged. */
	struct FTry { TWeakObjectPtr<AActor> Who; FString Words, Voice; float Ex = 0.5f; EMood Mood = EMood::Calm;
		TWeakObjectPtr<const AActor> After; float Gap = 0.f; double AskedAt = 0.0; ADPChatterbox::EPri Pri = ADPChatterbox::EPri::Normal; };

	/** Where a line's sound goes once there: shaped off the game thread, then played in turn (PlayInTurn). */
	struct FSinks { TFunction<void(TArray<int16>&&)> OnPiece; TFunction<void(bool, int32)> OnDone; };
	static FSinks MakeSinks(const FTry& T)
	{
		const TWeakObjectPtr<AActor> Who = T.Who;
		const FString Voice = T.Voice, Words = T.Words; const EMood Mood = T.Mood;
		TSharedRef<FLine> L = MakeShared<FLine>();
		L->After = T.After; L->Gap = T.Gap; L->AskedAt = T.AskedAt;
		FSinks K;
		K.OnPiece = [Who, L, Voice, Mood, Words](TArray<int16>&& Pcm0)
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
		K.OnDone = [Who, L, Words](bool bOk, int32 Pieces)
		{
			AsyncTask(ENamedThreads::GameThread, [Who, L, Words, bOk, Pieces]()
			{
				if (!bOk && !Pieces)   // (Chatterbox failed, or made way for a nearer speaker)
				{
					ADP_WARN(TEXT("Voice: %s's line not said - Chatterbox %s: \"%s\""), Who.IsValid() ? *Who->GetName() : TEXT("?"),
						ADPChatterbox::IsReady() ? TEXT("failed or made way for a nearer speaker") : TEXT("stopped"), *Words);
					if (Who.IsValid()) SpeechMade(Who.Get());
					return;
				}
				L->Total = Pieces;   // (pieces still being shaped are counted: made once the last is set to play)
				LineMade(Who, L);
			});
		};
		return K;
	}

	/** Warm-up (owner 12-01: talking to anyone is instant): lines asked ahead for someone the player walks up to, by
	 *  "words|voice" -> when (real s). Only to say why a line was not ready in time. */
	static TMap<FString, double> GWarm;
	static void WarmAsked(const FString& Words, const FString& Cb)
	{
		if (GWarm.Num() > 512) { const double Now = FPlatformTime::Seconds(); for (auto It = GWarm.CreateIterator(); It; ++It) if (Now - It->Value > 300.0) It.RemoveCurrent(); }
		GWarm.FindOrAdd(Words + TEXT("|") + Cb) = FPlatformTime::Seconds();
	}
	static constexpr float CvPremadeMaxEx = 0.75f;   // (Chatterbox.cpp: the pre-made take serves lines up to this exaggeration)
	/** Why a line that has to be made (or read through the queue) was not ready at once. */
	static FString NotReadyWhy(const FString& Words, const FString& Cb, float Ex)
	{
		if (Ex > CvPremadeMaxEx) return FString::Printf(TEXT("too worked up for the pre-made take (exaggeration %.2f) - made live"), Ex);
		if (ADPChatterbox::IsMade(Words, Cb, Ex)) return FString::Printf(TEXT("in the voice cache, read through Chatterbox's queue (%d waiting)"), ADPChatterbox::Waiting());
		if (const double* At = GWarm.Find(Words + TEXT("|") + Cb)) return FString::Printf(TEXT("warm-up asked %.1f s ago, still being made (%d waiting)"), FPlatformTime::Seconds() - *At, ADPChatterbox::Waiting());
		return TEXT("not in the pre-made library and no warm-up asked - made live");
	}

	static bool TryChatterbox(const FTry& T)
	{
		AActor* Speaker = T.Who.Get();
		if (!Speaker || !Speaker->GetWorld()) return false;
		UWorld* W = Speaker->GetWorld();
		const APlayerController* PC = W->GetFirstPlayerController();
		const FVector Ear = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Speaker->GetActorLocation();
		const float Dist = float(FVector::Dist(Ear, Speaker->GetActorLocation()));
		// sentence by sentence: each piece shaped off the game thread, then played in turn
		const FString& Words = T.Words;
		const FString Cb = ADPChatterbox::Resolve(T.Voice);
		TArray<TArray<int16>> Pre;
		if (ADPChatterbox::Premade(Words, Cb, T.Ex, Pre))
		{
			const FSinks K = MakeSinks(T);
			const int32 N = Pre.Num();
			for (TArray<int16>& Pc : Pre) K.OnPiece(MoveTemp(Pc));
			K.OnDone(true, N);
			return true;
		}
		const bool bPlayerTalk = GTalkWho.Get() == Speaker && FPlatformTime::Seconds() - GTalkAt < 60.0;
		if (!ADPChatterbox::IsReady())
		{
			ADP_WARN(TEXT("Voice: %s's line not ready when due%s - not pre-made and Chatterbox %s: \"%s\""), *Speaker->GetName(), bPlayerTalk ? TEXT(" (player talk)") : TEXT(""),
				ADPChatterbox::IsFailed() ? TEXT("could not load") : TEXT("still loading"), *Words);
			return false;
		}
		if (bPlayerTalk) ADP_WARN(TEXT("Voice: player talk - %s's answer not ready in time: %s: \"%s\""), *Speaker->GetName(), *NotReadyWhy(Words, Cb, T.Ex), *Words);
		const FSinks K = MakeSinks(T);
		if (!ADPChatterbox::Enqueue(Words, Cb, T.Ex, Dist, K.OnPiece, K.OnDone, T.Pri))
		{
			ADP_WARN(TEXT("Voice: %s's line not ready when due - Chatterbox's queue is full of nearer speakers (%d waiting): \"%s\""),
				*Speaker->GetName(), ADPChatterbox::Waiting(), *Words);
			return false;
		}
		return true;
	}

	void TalkPressed(AActor* Npc) { GTalkWho = Npc; GTalkAt = FPlatformTime::Seconds(); GTalkTimed = false; }
	static bool TalkingToPlayer(const AActor* A) { return A && GTalkWho.Get() == A && FPlatformTime::Seconds() - GTalkAt < 60.0; }

	static void SayAs(AActor* Speaker, const FString& Words0, const FString& Voice0, float Exaggeration, EMood Mood, const AActor* After, float Gap)
	{
		if (!Speaker || !Speaker->GetWorld()) return;
		SpeechAsked(Speaker);
		const FString Words = Mood >= EMood::Angry ? Shouted(Words0) : Words0;
		const FString Voice = Spread(Speaker, Voice0);
		ADPChatterbox::Start();   // (normally started after the loading screen; here if a line comes first)
		FTry T; T.Who = Speaker; T.Words = Words; T.Voice = Voice; T.Ex = Exaggeration; T.Mood = Mood; T.After = After; T.Gap = Gap;
		T.AskedAt = FPlatformTime::Seconds();
		// answers to the player, shouts and replies go to the front of the queue; everything else by distance
		T.Pri = TalkingToPlayer(Speaker) || Mood >= EMood::Angry || After ? ADPChatterbox::EPri::Urgent : ADPChatterbox::EPri::Normal;
		if (!TryChatterbox(T)) SpeechMade(Speaker);
	}

	bool SayChat(AActor* Speaker, const AActor* After, const FString& Words, const FString& Voice0, EMood Mood, float Gap)
	{
		if (!Speaker || !Speaker->GetWorld()) return false;
		const FString Voice = Spread(Speaker, Voice0);
		const float Ex = MoodExaggeration(Voice, Mood);
		// (owner 12-01) a conversation line starts only once its sound is there (pre-made or made ahead): the pause comes
		// before anyone opens their mouth
		if (!ADPChatterbox::IsMade(Words, ADPChatterbox::Resolve(Voice), Ex))
		{
			ADPChatterbox::Prepare(Words, ADPChatterbox::Resolve(Voice), Ex, false);
			static TMap<FString, double> Told;
			double& At = Told.FindOrAdd(Words);
			if (FPlatformTime::Seconds() - At > 5.0)
			{
				At = FPlatformTime::Seconds();
				ADP_LOG(TEXT("Voice: %s's conversation line not ready yet (%s, %d waiting) - they wait before speaking: \"%s\""), *Speaker->GetName(),
					ADPChatterbox::IsReady() ? TEXT("being made") : ADPChatterbox::IsFailed() ? TEXT("Chatterbox could not load") : TEXT("Chatterbox still loading"),
					ADPChatterbox::Waiting(), *Words);
			}
			return false;
		}
		SpeechAsked(Speaker);
		FTry T; T.Who = Speaker; T.Words = Words; T.Voice = Voice; T.Ex = Ex; T.Mood = Mood; T.After = After; T.Gap = Gap;
		T.AskedAt = FPlatformTime::Seconds(); T.Pri = ADPChatterbox::EPri::Normal;
		if (TryChatterbox(T)) return true;
		SpeechMade(Speaker);   // (nothing was queued: not being made after all)
		return false;
	}

	bool PrepareLine(const AActor* Speaker, const FString& Words, const FString& Voice0, EMood Mood, bool bUrgent)
	{
		if (!Speaker || Words.TrimStartAndEnd().IsEmpty()) return false;
		const FString Voice = Spread(Speaker, Voice0);
		const FString Said = Mood >= EMood::Angry ? Shouted(Words) : Words;
		const FString Cb = ADPChatterbox::Resolve(Voice);
		const bool bMade = ADPChatterbox::Prepare(Said, Cb, MoodExaggeration(Voice, Mood), bUrgent);
		if (!bMade && bUrgent) WarmAsked(Said, Cb);
		return bMade;
	}

#pragma region Lines with live parts
	FString SpeakablePart(const FString& Part)
	{
		// (Tools/make_player_lines.py speakable(): the same rule, or the pre-made pieces are never found)
		const FString R = Part.TrimStartAndEnd();
		int32 i = 0;
		while (i < R.Len() && (R[i] == TEXT(' ') || R[i] == TEXT(',') || R[i] == TEXT('.') || R[i] == TEXT(';') || R[i] == TEXT(':') || R[i] == TEXT('-') || R[i] == TCHAR(0x2013) || R[i] == TCHAR(0x2014))) ++i;
		return R.Mid(i).TrimStartAndEnd();
	}

	FString NumberWords(int32 N)
	{
		static const TCHAR* Ones[] = {TEXT("zero"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine"), TEXT("ten"),
			TEXT("eleven"), TEXT("twelve"), TEXT("thirteen"), TEXT("fourteen"), TEXT("fifteen"), TEXT("sixteen"), TEXT("seventeen"), TEXT("eighteen"), TEXT("nineteen")};
		static const TCHAR* Tens[] = {TEXT(""), TEXT(""), TEXT("twenty"), TEXT("thirty"), TEXT("forty"), TEXT("fifty"), TEXT("sixty"), TEXT("seventy"), TEXT("eighty"), TEXT("ninety")};
		if (N < 0) return FString(TEXT("minus ")) + NumberWords(-N);
		if (N < 20) return Ones[N];
		if (N < 100) return N % 10 ? FString::Printf(TEXT("%s-%s"), Tens[N / 10], Ones[N % 10]) : FString(Tens[N / 10]);
		if (N < 1000) return FString::Printf(TEXT("%s hundred"), Ones[N / 100]) + (N % 100 ? FString(TEXT(" ")) + NumberWords(N % 100) : FString());
		// (flight numbers and the like: digit by digit)
		FString R; const FString D = FString::FromInt(N);
		for (int32 i = 0; i < D.Len(); ++i) { if (i) R += TEXT(" "); R += Ones[D[i] - TEXT('0')]; }
		return R;
	}

	/** A line joined from its parts, the sound of each part as it comes (pre-made at once, the rest through Chatterbox). */
	struct FJoin { TArray<TArray<int16>> Pcm; TArray<bool> bHave; TArray<FString> Parts; int32 Left = 0; bool bFailed = false; FTry T; };

	/** Chatterbox's sound starts and ends in a little silence: trimmed to a short breath (30 ms) so the parts flow. */
	static void TrimEdges(TArray<int16>& P)
	{
		const int32 Pad = 720, Thr = 330;   // (30 ms at 24 kHz; about -40 dBFS)
		int32 A = 0, B = P.Num() - 1;
		while (A < P.Num() && FMath::Abs(int32(P[A])) < Thr) ++A;
		while (B > A && FMath::Abs(int32(P[B])) < Thr) --B;
		if (A >= B) return;
		A = FMath::Max(0, A - Pad); B = FMath::Min(P.Num() - 1, B + Pad);
		P = TArray<int16>(P.GetData() + A, B - A + 1);
	}

	static void PlayJoined(const TSharedRef<FJoin>& J)
	{
		AActor* A = J->T.Who.Get();
		if (!A) return;
		if (J->bFailed)
		{
			ADP_WARN(TEXT("Voice: %s's line not said - a live part could not be made (Chatterbox %s): \"%s\""), *A->GetName(),
				ADPChatterbox::IsReady() ? TEXT("failed or made way") : TEXT("stopped"), *J->T.Words);
			SpeechMade(A);
			return;
		}
		// the parts one after the other: a breath where the words have a stop or a comma, a touch between the others
		TArray<int16> Out;
		for (int32 i = 0; i < J->Pcm.Num(); ++i)
		{
			if (i > 0)
			{
				const FString Prev = J->Parts[i - 1].TrimEnd(), Next = J->Parts[i].TrimStart();
				const TCHAR E = Prev.Len() ? Prev[Prev.Len() - 1] : TEXT(' '), S = Next.Len() ? Next[0] : TEXT(' ');
				const bool bStop = E == TEXT('.') || E == TEXT('!') || E == TEXT('?');
				const bool bComma = S == TEXT(',') || S == TEXT('-') || S == TEXT('.') || S == TCHAR(0x2013) || S == TCHAR(0x2014);
				Out.AddZeroed(int32(24000 * (bStop ? 0.18f : bComma ? 0.14f : 0.04f)));
			}
			Out.Append(J->Pcm[i]);
		}
		ADP_LOG(TEXT("Voice: %s's line joined from %d parts (%.1f s): \"%s\""), *A->GetName(), J->Parts.Num(), Out.Num() / 24000.f, *J->T.Words);
		const FSinks K = MakeSinks(J->T);
		K.OnPiece(MoveTemp(Out));
		K.OnDone(true, 1);
	}

	void SayParts(AActor* Speaker, const FString& Words, const TArray<FString>& Parts0, const FString& Voice0, EMood Mood)
	{
		if (!Speaker || !Speaker->GetWorld()) return;
		const FString Voice = Spread(Speaker, Voice0);
		const float Ex = MoodExaggeration(Voice, Mood);
		const FString Cb = ADPChatterbox::Resolve(Voice);
		TArray<FString> Parts;
		for (const FString& P : Parts0) if (!SpeakablePart(P).IsEmpty()) Parts.Add(P);
		// the whole line already made (pre-made or cached - best: one take), too worked up for the pre-made pieces, or
		// nothing to join: said as a whole line
		if (Parts.Num() < 2 || Ex > CvPremadeMaxEx || ADPChatterbox::IsMade(Words, Cb, Ex)) { SayAs(Speaker, Words, Voice0, Ex, Mood); return; }
		SpeechAsked(Speaker);
		ADPChatterbox::Start();
		TSharedRef<FJoin> J = MakeShared<FJoin>();
		J->Parts = Parts; J->Pcm.SetNum(Parts.Num()); J->bHave.Init(false, Parts.Num());
		J->T.Who = Speaker; J->T.Words = Words; J->T.Voice = Voice; J->T.Ex = Ex; J->T.Mood = Mood; J->T.AskedAt = FPlatformTime::Seconds();
		J->T.Pri = ADPChatterbox::EPri::Urgent;
		const bool bPlayerTalk = GTalkWho.Get() == Speaker && FPlatformTime::Seconds() - GTalkAt < 60.0;
		TArray<int32> Missing;
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			TArray<TArray<int16>> Pre;
			if (ADPChatterbox::Premade(SpeakablePart(Parts[i]), Cb, Ex, Pre))
			{
				for (int32 k = 0; k < Pre.Num(); ++k) { TrimEdges(Pre[k]); if (k) J->Pcm[i].AddZeroed(int32(24000 * 0.18f)); J->Pcm[i].Append(Pre[k]); }
				J->bHave[i] = true;
			}
			else Missing.Add(i);
		}
		if (!Missing.Num()) { PlayJoined(J); return; }
		if (!ADPChatterbox::IsReady())
		{
			ADP_WARN(TEXT("Voice: %s's line not ready when due%s - part \"%s\" not pre-made and Chatterbox %s: \"%s\""), *Speaker->GetName(), bPlayerTalk ? TEXT(" (player talk)") : TEXT(""),
				*SpeakablePart(Parts[Missing[0]]), ADPChatterbox::IsFailed() ? TEXT("could not load") : TEXT("still loading"), *Words);
			SpeechMade(Speaker);
			return;
		}
		// only the missing parts, made live first in the queue (a part is a reusable piece - a name, a place, a number -
		// never a one-off line; lines with digits go to the session cache, Chatterbox.cpp IsOneOff)
		const APlayerController* PC = Speaker->GetWorld()->GetFirstPlayerController();
		const FVector Ear = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Speaker->GetActorLocation();
		const float Dist = float(FVector::Dist(Ear, Speaker->GetActorLocation()));
		J->Left = Missing.Num();
		for (const int32 i : Missing)
		{
			const FString Sp = SpeakablePart(Parts[i]);
			ADP_WARN(TEXT("Voice: %s%s - part \"%s\" of \"%s\" not ready in time: %s"), *Speaker->GetName(), bPlayerTalk ? TEXT(" (player talk)") : TEXT(""), *Sp, *Words, *NotReadyWhy(Sp, Cb, Ex));
			auto OnPiece = [J, i](TArray<int16>&& P) { TrimEdges(P); if (J->Pcm[i].Num()) J->Pcm[i].AddZeroed(int32(24000 * 0.18f)); J->Pcm[i].Append(P); };
			auto OnDone = [J, i](bool bOk, int32 Pieces)
			{
				AsyncTask(ENamedThreads::GameThread, [J, i, bOk, Pieces]()
				{
					if (J->bHave[i]) return;
					J->bHave[i] = true;
					if (!bOk && !Pieces) J->bFailed = true;
					if (--J->Left == 0) PlayJoined(J);
				});
			};
			if (!ADPChatterbox::Enqueue(Sp, Cb, Ex, Dist, OnPiece, OnDone, ADPChatterbox::EPri::Urgent))
			{
				ADP_WARN(TEXT("Voice: %s - Chatterbox would not take part \"%s\" (%d waiting): \"%s\""), *Speaker->GetName(), *Sp, ADPChatterbox::Waiting(), *Words);
				J->bHave[i] = true; J->bFailed = true;
				if (--J->Left == 0) PlayJoined(J);
			}
		}
	}

	bool PrepareParts(const AActor* Speaker, const FString& Words, const TArray<FString>& Parts, const FString& Voice0, EMood Mood, bool bUrgent)
	{
		if (!Speaker) return false;
		const FString Voice = Spread(Speaker, Voice0);
		const float Ex = MoodExaggeration(Voice, Mood);
		const FString Cb = ADPChatterbox::Resolve(Voice);
		if (ADPChatterbox::IsMade(Words, Cb, Ex)) return true;
		if (Ex > CvPremadeMaxEx) return PrepareLine(Speaker, Words, Voice0, Mood, bUrgent);   // (no pre-made pieces at this mood: the whole line)
		bool bAll = true;
		for (const FString& P : Parts)
		{
			const FString Sp = SpeakablePart(P);
			if (Sp.IsEmpty()) continue;
			if (ADPChatterbox::Prepare(Sp, Cb, Ex, bUrgent)) continue;   // (pre-made or cached already)
			bAll = false;
			if (bUrgent) WarmAsked(Sp, Cb);
		}
		return bAll;
	}
#pragma endregion

}
