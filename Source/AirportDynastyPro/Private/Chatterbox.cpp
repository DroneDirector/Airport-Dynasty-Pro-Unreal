// Chatterbox in Unreal: the port of Tools/chatterbox_ref.py (keep the two the same). See Chatterbox.h.
#include "Chatterbox.h"
#include "ADPLog.h"
#include "NNE.h"
#include "NNEModelData.h"
#include "NNERuntimeCPU.h"
#include "NNERuntimeGPU.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "HAL/FileManager.h"
#include "Math/Float16.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CoreDelegates.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformMisc.h"
#include "Async/Async.h"
#include "Tasks/Task.h"
#include "Hash/CityHash.h"
#include "UObject/StrongObjectPtr.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace ADPChatterbox
{
namespace Cb
{
	using namespace UE::NNE;
	static constexpr int64 StartSpeech = 6561, StopSpeech = 6562, ExaggerationTok = 6563, StartText = 255, StopText = 0, SilenceToken = 4299;
	static constexpr int32 KvHeads = 16, HeadDim = 64, MaxNewTokens = 600, SampleRate = 24000;
	static constexpr float RepPenalty = 1.2f;

	static FString Dir() { return FPaths::ProjectContentDir() / TEXT("Voice/Chatterbox"); }
	static FString CacheDir() { return FPaths::ProjectSavedDir() / TEXT("VoiceCache"); }

	// ------------------------------------------------------------------ tokenizer (chatterbox_ref.py Tokenizer)
	// FString keys compare case-insensitively by default; tokens are case-sensitive ("a" 14 vs "A" 277).
	template <typename V>
	struct FCaseKeys : TDefaultMapKeyFuncs<FString, V, false>
	{
		static bool Matches(const FString& A, const FString& B) { return A.Equals(B, ESearchCase::CaseSensitive); }
		static uint32 GetKeyHash(const FString& K) { return FCrc::StrCrc32(*K); }
	};

	struct FTokenizer
	{
		TMap<FString, int64, FDefaultSetAllocator, FCaseKeys<int64>> Vocab;
		TMap<FString, int32, FDefaultSetAllocator, FCaseKeys<int32>> Ranks;           // "a\x1Fb" -> merge rank
		TArray<TPair<FString, int64>> Added;  // longest first
		int64 Unk = 1;
		bool bOk = false;

		bool Load(const FString& Path)
		{
			FString Js;
			TSharedPtr<FJsonObject> Root;
			if (!FFileHelper::LoadFileToString(Js, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Js), Root) || !Root.IsValid())
			{ ADP_WARN(TEXT("Chatterbox: no tokenizer %s"), *Path); return false; }
			const TSharedPtr<FJsonObject>* M;
			if (!Root->TryGetObjectField(TEXT("model"), M)) return false;
			const TSharedPtr<FJsonObject>* V;
			if (!(*M)->TryGetObjectField(TEXT("vocab"), V)) return false;
			// FJsonObject keys are case-insensitive ("a" and "A" collapse), so the vocab is read again from the raw stream.
			{
				const TSharedRef<TJsonReader<>> Rd = TJsonReaderFactory<>::Create(Js);
				EJsonNotation N; int32 Depth = 0, InVocab = -1;
				while (Rd->ReadNext(N))
				{
					if (N == EJsonNotation::ObjectStart) { ++Depth; if (InVocab < 0 && Depth == 3 && Rd->GetIdentifier() == TEXT("vocab")) InVocab = Depth; }
					else if (N == EJsonNotation::ObjectEnd) { if (Depth == InVocab) break; --Depth; }
					else if (N == EJsonNotation::ArrayStart) ++Depth;
					else if (N == EJsonNotation::ArrayEnd) --Depth;
					else if (N == EJsonNotation::Number && Depth == InVocab) Vocab.Add(Rd->GetIdentifier(), int64(Rd->GetValueAsNumber()));
				}
				if (Vocab.Num() < (*V)->Values.Num()) Vocab.Reset();
			}
			FString UnkTok; if ((*M)->TryGetStringField(TEXT("unk_token"), UnkTok)) if (const int64* U = Vocab.Find(UnkTok)) Unk = *U;
			const TArray<TSharedPtr<FJsonValue>>* Merges;
			if ((*M)->TryGetArrayField(TEXT("merges"), Merges))
				for (int32 r = 0; r < Merges->Num(); ++r)
				{
					const TSharedPtr<FJsonValue>& Mg = (*Merges)[r];
					FString A, B;
					if (Mg->Type == EJson::String) { const FString S = Mg->AsString(); int32 Sp; if (!S.FindChar(TEXT(' '), Sp)) continue; A = S.Left(Sp); B = S.Mid(Sp + 1); }
					else { const TArray<TSharedPtr<FJsonValue>>& P = Mg->AsArray(); if (P.Num() != 2) continue; A = P[0]->AsString(); B = P[1]->AsString(); }
					Ranks.Add(A + TEXT("\x1F") + B, r);   // (a repeated pair: the last rank, as the dict in the reference)
				}
			const TArray<TSharedPtr<FJsonValue>>* Add;
			if (Root->TryGetArrayField(TEXT("added_tokens"), Add))
				for (const TSharedPtr<FJsonValue>& A : *Add)
				{
					const TSharedPtr<FJsonObject> O = A->AsObject();
					if (O.IsValid()) Added.Emplace(O->GetStringField(TEXT("content")), int64(O->GetNumberField(TEXT("id"))));
				}
			Added.StableSort([](const TPair<FString, int64>& X, const TPair<FString, int64>& Y) { return X.Key.Len() > Y.Key.Len(); });
			bOk = Vocab.Num() > 0;
			return bOk;
		}

		static FString CollapseWs(const FString& S)
		{
			FString R; R.Reserve(S.Len());
			bool bWs = false;
			for (const TCHAR C : S)
			{
				if (FChar::IsWhitespace(C)) { if (!bWs) R.AppendChar(TEXT(' ')); bWs = true; }
				else { R.AppendChar(C); bWs = false; }
			}
			return R;
		}

		void Bpe(const FString& S, TArray<int64>& Out) const
		{
			TArray<FString> Sym;
			for (const TCHAR C : S) Sym.Add(FString::Chr(C));
			while (Sym.Num() > 1)
			{
				int32 Best = MAX_int32, Bi = -1;
				for (int32 i = 0; i + 1 < Sym.Num(); ++i)            // lowest rank, leftmost on ties
					if (const int32* R = Ranks.Find(Sym[i] + TEXT("\x1F") + Sym[i + 1])) if (*R < Best) { Best = *R; Bi = i; }
				if (Bi < 0) break;
				Sym[Bi] += Sym[Bi + 1];
				Sym.RemoveAt(Bi + 1);
			}
			for (const FString& X : Sym) { const int64* Id = Vocab.Find(X); Out.Add(Id ? *Id : Unk); }
		}

		TArray<int64> EncodeText(const FString& T) const
		{
			TArray<int64> Ids;
			FString Seg;
			int32 i = 0;
			while (i < T.Len())
			{
				const TPair<FString, int64>* Hit = nullptr;
				for (const TPair<FString, int64>& A : Added)
					if (A.Key.Len() && FCString::Strncmp(*T + i, *A.Key, A.Key.Len()) == 0) { Hit = &A; break; }
				if (Hit)
				{
					if (Seg.Len()) { Bpe(CollapseWs(Seg), Ids); Seg.Reset(); }
					Ids.Add(Hit->Value);
					i += Hit->Key.Len();
				}
				else { Seg.AppendChar(T[i]); ++i; }
			}
			if (Seg.Len()) Bpe(CollapseWs(Seg), Ids);
			return Ids;
		}

		TArray<int64> Encode(const FString& T) const
		{
			TArray<int64> Ids = {ExaggerationTok, StartText};
			Ids.Append(EncodeText(T));
			Ids.Append({StopText, StartSpeech, StartSpeech});
			return Ids;
		}
	};

	/** chatterbox/tts.py punc_norm. */
	static FString PuncNorm(FString T)
	{
		if (T.IsEmpty()) return TEXT("You need to add some text for me to talk.");
		if (FChar::IsLower(T[0])) T[0] = FChar::ToUpper(T[0]);
		{   // ' '.join(text.split())
			TArray<FString> W; FString Cur;
			for (const TCHAR C : T) { if (FChar::IsWhitespace(C)) { if (Cur.Len()) { W.Add(Cur); Cur.Reset(); } } else Cur.AppendChar(C); }
			if (Cur.Len()) W.Add(Cur);
			T = FString::Join(W, TEXT(" "));
		}
		static const TCHAR* Rep[][2] = {{TEXT("..."), TEXT(", ")}, {TEXT("…"), TEXT(", ")}, {TEXT(":"), TEXT(",")}, {TEXT(" - "), TEXT(", ")},
			{TEXT(";"), TEXT(", ")}, {TEXT("—"), TEXT("-")}, {TEXT("–"), TEXT("-")}, {TEXT(" ,"), TEXT(",")}, {TEXT("“"), TEXT("\"")},
			{TEXT("”"), TEXT("\"")}, {TEXT("‘"), TEXT("'")}, {TEXT("’"), TEXT("'")}};
		for (const auto& R : Rep) T.ReplaceInline(R[0], R[1], ESearchCase::CaseSensitive);
		while (T.Len() && T[T.Len() - 1] == TEXT(' ')) T.LeftChopInline(1);
		if (!T.Len() || !FCString::Strchr(TEXT(".!?-,"), T[T.Len() - 1])) T += TEXT(".");
		return T;
	}

	/** A line cut into sentences (". ", "! ", "? "), each said and cached on its own. */
	static TArray<FString> Sentences(const FString& Text)
	{
		TArray<FString> Out; FString Cur;
		for (int32 i = 0; i < Text.Len(); ++i)
		{
			Cur.AppendChar(Text[i]);
			const TCHAR C = Text[i];
			if ((C == TEXT('.') || C == TEXT('!') || C == TEXT('?')) && (i + 1 >= Text.Len() || FChar::IsWhitespace(Text[i + 1])) && Cur.TrimStartAndEnd().Len() > 1)
			{ Out.Add(Cur.TrimStartAndEnd()); Cur.Reset(); }
		}
		if (Cur.TrimStartAndEnd().Len()) Out.Add(Cur.TrimStartAndEnd());
		return Out;
	}

	// ------------------------------------------------------------------ tensors and networks
	struct FBlob { TArray<uint32> Shape; TArray<uint8> Data; bool bI64 = false; };

	struct FVoice { FBlob Cond, Prompt, Xvec, Feat; };   // the 4 speech_encoder outputs (chatterbox_ref.py read_voice)

	static bool ReadVoice(const FString& Path, FVoice& V)
	{
		TArray<uint8> B;
		if (!FFileHelper::LoadFileToArray(B, *Path) || B.Num() < 8 || FMemory::Memcmp(B.GetData(), "CBV1", 4)) { ADP_WARN(TEXT("Chatterbox: no voice file %s"), *Path); return false; }
		uint32 N; FMemory::Memcpy(&N, B.GetData() + 4, 4);
		if (N != 4) return false;
		FBlob* T[4] = {&V.Cond, &V.Prompt, &V.Xvec, &V.Feat};
		int64 O = 8;
		for (uint32 t = 0; t < 4; ++t)
		{
			if (O + 8 > B.Num()) return false;
			uint32 Dt, Rank; FMemory::Memcpy(&Dt, B.GetData() + O, 4); FMemory::Memcpy(&Rank, B.GetData() + O + 4, 4); O += 8;
			if (Rank > 8 || O + 8 * Rank > B.Num()) return false;
			int64 Cnt = 1;
			T[t]->Shape.Reset();
			for (uint32 r = 0; r < Rank; ++r) { int64 D; FMemory::Memcpy(&D, B.GetData() + O, 8); O += 8; T[t]->Shape.Add(uint32(D)); Cnt *= D; }
			const int64 Bytes = Cnt * (Dt == 0 ? 4 : 8);
			if (O + Bytes > B.Num()) return false;
			T[t]->bI64 = Dt != 0;
			T[t]->Data.SetNumUninitialized(int32(Bytes));
			FMemory::Memcpy(T[t]->Data.GetData(), B.GetData() + O, Bytes);
			O += Bytes;
		}
		return V.Cond.Shape.Num() == 3 && V.Prompt.bI64 && V.Prompt.Shape.Num() == 2 && !V.Xvec.bI64 && !V.Feat.bI64;
	}

	struct FNet
	{
		FString Name;
		TSharedPtr<IModelInstanceRunSync> M;
		TArray<FTensorDesc> In, Out;
		bool bGpu = false;
		int32 InIdx(const TCHAR* N) const { for (int32 i = 0; i < In.Num(); ++i) if (In[i].GetName() == N) return i; return INDEX_NONE; }
		int32 OutIdx(const TCHAR* N) const { for (int32 i = 0; i < Out.Num(); ++i) if (Out[i].GetName() == N) return i; return INDEX_NONE; }

		/** One run: input shapes + bindings in the model's input order; Outs pre-sized by the caller (bytes), cut to the
		 *  real sizes after; grown and run again once if the model made more than the caller thought. */
		bool Run(const TArray<TArray<uint32>>& Shapes, const TArray<FTensorBindingCPU>& Bind, TArray<TArray<uint8>>& Outs, TArray<TArray<uint32>>* OutShapes = nullptr)
		{
			TArray<FTensorShape> S;
			for (const TArray<uint32>& Sh : Shapes) S.Add(FTensorShape::Make(Sh));
			if (M->SetInputTensorShapes(S) != EResultStatus::Ok) { ADP_WARN(TEXT("Chatterbox: %s refused the input shapes"), *Name); return false; }
			Outs.SetNum(Out.Num());
			for (int32 Try = 0; Try < 2; ++Try)
			{
				TArray<FTensorBindingCPU> OB;
				for (TArray<uint8>& O : Outs) OB.Add({O.Num() ? O.GetData() : nullptr, uint64(O.Num())});
				if (M->RunSync(Bind, OB) != EResultStatus::Ok) { ADP_WARN(TEXT("Chatterbox: %s failed to run"), *Name); return false; }
				const TConstArrayView<FTensorShape> OS = M->GetOutputTensorShapes();
				if (OS.Num() != Out.Num()) { ADP_WARN(TEXT("Chatterbox: %s gave %d outputs, %d expected"), *Name, OS.Num(), Out.Num()); return false; }
				bool bGrow = false;
				for (int32 i = 0; i < OS.Num(); ++i)
				{
					const int64 Need = int64(OS[i].Volume()) * Out[i].GetElementByteSize();
					if (Need > Outs[i].Num()) { Outs[i].SetNumUninitialized(int32(Need)); bGrow = true; }
				}
				if (bGrow) { if (Try == 0) { ADP_LOG(TEXT("Chatterbox: %s output larger than planned, run again"), *Name); continue; } return false; }
				for (int32 i = 0; i < OS.Num(); ++i)
				{
					Outs[i].SetNum(int32(int64(OS[i].Volume()) * Out[i].GetElementByteSize()), EAllowShrinking::No);
					if (OutShapes) { OutShapes->SetNum(OS.Num()); (*OutShapes)[i] = TArray<uint32>(OS[i].GetData().GetData(), OS[i].GetData().Num()); }
				}
				return true;
			}
			return false;
		}
	};

	static float ReadF(const uint8* P, ENNETensorDataType T, int64 i)
	{
		return T == ENNETensorDataType::Half ? float(reinterpret_cast<const FFloat16*>(P)[i]) : reinterpret_cast<const float*>(P)[i];
	}

	static void WriteFloats(const float* Src, int64 N, ENNETensorDataType T, TArray<uint8>& Dst)
	{
		if (T == ENNETensorDataType::Half)
		{
			Dst.SetNumUninitialized(int32(N * 2));
			FFloat16* D = reinterpret_cast<FFloat16*>(Dst.GetData());
			for (int64 i = 0; i < N; ++i) D[i] = FFloat16(Src[i]);
		}
		else { Dst.SetNumUninitialized(int32(N * 4)); FMemory::Memcpy(Dst.GetData(), Src, N * 4); }
	}

	// ------------------------------------------------------------------ the engine state (heap, left alive at exit if busy)
	struct FJob
	{
		FString Text, Voice; float Ex = 0.5f; float Dist = 0.f;
		TFunction<void(TArray<int16>&&)> OnPiece; TFunction<void(bool, int32)> OnDone;
	};

	struct FState
	{
		FCriticalSection Lock;                     // the queue and the voices table
		TArray<FJob> Queue;
		FEvent* Wake = nullptr;
		FEvent* Exited = nullptr;
		FRunnableThread* Thread = nullptr;
		TAtomic<int32> Status{0};                  // 0 not started, 1 loading, 2 ready, -1 failed
		TAtomic<bool> bStop{false};
		FTokenizer Tok;
		FNet Embed, Lm, Dec;
		bool bTurboDec = false;   // Dec is conditional_decoder_turbo (distilled, few flow steps) rather than the full one
		TMap<FString, FVoice> VoiceCache;
		// voices.json (game thread or worker, under Lock)
		bool bVoicesRead = false;
		TArray<FString> Women, Men;
		TMap<FString, bool> Female;
		TMap<FString, FVoiceInfo> Info;             // (each voice's age band, accent group, pitch, pace, shout limit)
		TArray<int32> LmKvIn, LmKvOut;              // past_key_values.{l}.{key,value} / present.* indices, l*2+k
		int32 LmEmbIn = -1, LmMaskIn = -1, LmLogits = -1;
		double LoadSeconds = 0;
	};
	static FState& G() { static FState* S = new FState(); return *S; }

	static void ReadVoicesJson()
	{
		FState& S = G();
		FScopeLock Guard(&S.Lock);
		if (S.bVoicesRead) return;
		S.bVoicesRead = true;
		FString Js; TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Js, *(Dir() / TEXT("voices.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Js), Root) || !Root.IsValid())
		{ ADP_WARN(TEXT("Chatterbox: no voices.json in %s"), *Dir()); return; }
		const TArray<TSharedPtr<FJsonValue>>* Vs;
		if (!Root->TryGetArrayField(TEXT("voices"), Vs)) return;
		for (const TSharedPtr<FJsonValue>& V : *Vs)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O.IsValid()) continue;
			const FString Nm = O->GetStringField(TEXT("name"));
			const bool bF = O->GetStringField(TEXT("gender")) == TEXT("F");
			if (Nm.IsEmpty() || !FPaths::FileExists(Dir() / TEXT("voices") / (Nm + TEXT(".bin")))) continue;
			(bF ? S.Women : S.Men).Add(Nm);
			S.Female.Add(Nm, bF);
			FVoiceInfo& I = S.Info.Add(Nm);
			I.Name = Nm; I.bFemale = bF; I.AgeBand = O->GetStringField(TEXT("age_band")); I.Group = O->GetStringField(TEXT("accent_group"));
			double D = 0.0;
			if (O->TryGetNumberField(TEXT("pitch"), D)) I.Pitch = FMath::Clamp(float(D), -3.f, 3.f);
			if (O->TryGetNumberField(TEXT("pace"), D)) I.Pace = FMath::Clamp(float(D), 0.85f, 1.15f);
			if (O->TryGetNumberField(TEXT("shoutMax"), D)) I.ShoutMax = FMath::Clamp(float(D), 0.5f, 2.f);
		}
	}

	/** One model: the file read here (worker), the model data object made on the game thread, the model built here. */
	static bool LoadNet(FNet& N, const FString& File, bool bTryGpu)
	{
		const double T0 = FPlatformTime::Seconds();
		N.Name = File;
		TSharedRef<TArray64<uint8>> Bytes = MakeShared<TArray64<uint8>>();
		if (!FFileHelper::LoadFileToArray(*Bytes, *(Dir() / (File + TEXT(".onnx"))))) { ADP_WARN(TEXT("Chatterbox: %s.onnx isn't in %s"), *File, *Dir()); return false; }
		TSharedRef<TStrongObjectPtr<UNNEModelData>> Data = MakeShared<TStrongObjectPtr<UNNEModelData>>();
		auto Make = [Bytes, Data]() { UNNEModelData* D = NewObject<UNNEModelData>(); D->Init(TEXT("onnx"), *Bytes); Data->Reset(D); Bytes->Empty(); };
		if (IsInGameThread()) Make();
		else
		{
			FEvent* Done = FPlatformProcess::GetSynchEventFromPool(true);
			TSharedRef<FEvent*> DoneRef = MakeShared<FEvent*>(Done);
			AsyncTask(ENamedThreads::GameThread, [Make, DoneRef]() { Make(); (*DoneRef)->Trigger(); });
			bool bDone = false;
			while (!(bDone = Done->Wait(200)) && !G().bStop) {}
			if (!bDone) return false;   // (exit while waiting: the event is left to the pool's end, the task harmless)
			FPlatformProcess::ReturnSynchEventToPool(Done);
		}
		auto Release = [Data]() { if (IsInGameThread()) Data->Reset(); else AsyncTask(ENamedThreads::GameThread, [Data]() { Data->Reset(); }); };
		if (!Data->IsValid()) return false;
		if (bTryGpu)
		{
			TWeakInterfacePtr<INNERuntimeGPU> Gpu = GetRuntime<INNERuntimeGPU>(TEXT("NNERuntimeORTDml"));
			if (Gpu.IsValid() && Gpu->CanCreateModelGPU(Data->Get()) == EResultStatus::Ok)
				if (TSharedPtr<IModelGPU> Mg = Gpu->CreateModelGPU(Data->Get()))
					if (TSharedPtr<IModelInstanceGPU> I = Mg->CreateModelInstanceGPU()) { N.M = I; N.bGpu = true; }
			if (!N.M.IsValid()) ADP_WARN(TEXT("Chatterbox: %s can't run on the graphics card (DirectML) - on the processor"), *File);
		}
		if (!N.M.IsValid())
		{
			TWeakInterfacePtr<INNERuntimeCPU> Cpu = GetRuntime<INNERuntimeCPU>(TEXT("NNERuntimeORTCpu"));
			if (!Cpu.IsValid()) { ADP_WARN(TEXT("Chatterbox: no ONNX runtime")); Release(); return false; }
			if (Cpu->CanCreateModelCPU(Data->Get()) == EResultStatus::Ok)
				if (TSharedPtr<IModelCPU> Mc = Cpu->CreateModelCPU(Data->Get()))
					N.M = Mc->CreateModelInstanceCPU();
		}
		Release();   // (the raw model bytes: the instance has its own session)
		if (!N.M.IsValid()) { ADP_WARN(TEXT("Chatterbox: %s couldn't be made (an operator this runtime lacks?)"), *File); return false; }
		N.In = TArray<FTensorDesc>(N.M->GetInputTensorDescs().GetData(), N.M->GetInputTensorDescs().Num());
		N.Out = TArray<FTensorDesc>(N.M->GetOutputTensorDescs().GetData(), N.M->GetOutputTensorDescs().Num());
		ADP_LOG(TEXT("Chatterbox: %s loaded on the %s in %.1f s (%d inputs, %d outputs)"), *File, N.bGpu ? TEXT("graphics card") : TEXT("processor"), FPlatformTime::Seconds() - T0, N.In.Num(), N.Out.Num());
		return true;
	}

	static FVoice* GetVoice(const FString& Name)
	{
		FState& S = G();
		if (FVoice* V = S.VoiceCache.Find(Name)) return V;
		FVoice V;
		if (!ReadVoice(Dir() / TEXT("voices") / (Name + TEXT(".bin")), V)) return nullptr;
		return &S.VoiceCache.Add(Name, MoveTemp(V));
	}

	/** embed_tokens(input_ids, position_ids, exaggeration) -> [L,1024] floats. */
	static bool EmbedIds(const TArray<int64>& Ids, const TArray<int64>& Pos, float Ex, TArray<float>& X, int32& Hidden)
	{
		FNet& E = G().Embed;
		TArray<TArray<uint32>> Sh; TArray<FTensorBindingCPU> B;
		for (const FTensorDesc& D : E.In)
		{
			const FString& Nm = D.GetName();
			if (Nm == TEXT("input_ids")) { Sh.Add({1u, uint32(Ids.Num())}); B.Add({(void*)Ids.GetData(), uint64(Ids.Num()) * 8}); }
			else if (Nm == TEXT("position_ids")) { Sh.Add({1u, uint32(Pos.Num())}); B.Add({(void*)Pos.GetData(), uint64(Pos.Num()) * 8}); }
			else { Sh.Add({1u}); B.Add({&Ex, 4}); }
		}
		TArray<TArray<uint8>> O; O.SetNum(E.Out.Num());
		O[0].SetNumUninitialized(Ids.Num() * 1024 * E.Out[0].GetElementByteSize());
		TArray<TArray<uint32>> OS;
		if (!E.Run(Sh, B, O, &OS)) return false;
		Hidden = OS[0].Num() ? int32(OS[0].Last()) : 1024;
		const int64 N = O[0].Num() / E.Out[0].GetElementByteSize();
		X.SetNumUninitialized(int32(N));
		for (int64 i = 0; i < N; ++i) X[i] = ReadF(O[0].GetData(), E.Out[0].GetDataType(), i);
		return true;
	}

	struct FLineStats { int32 Tokens = 0; bool bStopped = false; double LmS = 0, DecS = 0, AudioS = 0; };

	/** chatterbox_ref.py speech_tokens: one sentence to the decoder's speech tokens (voice prompt + new + turbo silence). */
	static bool Generate(const FString& Text, FVoice& V, float Ex, TArray<int64>& Sp, FLineStats& St)
	{
		FState& S = G();
		const double T0 = FPlatformTime::Seconds();
		const TArray<int64> Ids = S.Tok.Encode(PuncNorm(Text));
		TArray<int64> Pos; Pos.SetNum(Ids.Num());
		for (int32 i = 0; i < Ids.Num(); ++i) Pos[i] = Ids[i] >= StartSpeech ? 0 : i - 1;
		TArray<float> E; int32 Hidden = 1024;
		if (!EmbedIds(Ids, Pos, Ex, E, Hidden)) return false;
		// step 0: the voice's conditioning in front of the text
		const int32 CondLen = int32(V.Cond.Shape[1]);
		TArray<float> X; X.SetNumUninitialized(CondLen * Hidden + E.Num());
		FMemory::Memcpy(X.GetData(), V.Cond.Data.GetData(), int64(CondLen) * Hidden * 4);
		FMemory::Memcpy(X.GetData() + CondLen * Hidden, E.GetData(), int64(E.Num()) * 4);

		FNet& L = S.Lm;
		const int32 Layers = S.LmKvIn.Num() / 2;
		const ENNETensorDataType EmbT = L.In[S.LmEmbIn].GetDataType();
		const ENNETensorDataType KvT = L.In[S.LmKvIn[0]].GetDataType();
		const ENNETensorDataType LogT = L.Out[S.LmLogits].GetDataType();
		const int32 KvEl = L.In[S.LmKvIn[0]].GetElementByteSize();
		TArray<TArray<uint8>> Past; Past.SetNum(Layers * 2);
		int32 PastLen = 0;
		TArray<int64> Mask, Gen = {StartSpeech};
		TArray<uint8> EmbBytes;
		static uint8 Dummy[8] = {};
		TArray<TArray<uint8>> Outs;
		TArray<float> Logits;
		TSet<int64> Seen = {StartSpeech};
		// a sentence never runs on: about 0.9 s a word at most (25 tokens a second), then it is cut and made again
		int32 Words = 1; for (const TCHAR Ch : Text.TrimStartAndEnd()) Words += Ch == TEXT(' ');
		const int32 MaxSteps = FMath::Min(MaxNewTokens, Words * 22 + 40);
		for (int32 Step = 0; Step < MaxSteps; ++Step)
		{
			const int32 T = X.Num() / Hidden;
			Mask.Init(1, PastLen + T);
			WriteFloats(X.GetData(), X.Num(), EmbT, EmbBytes);
			TArray<TArray<uint32>> Sh; Sh.SetNum(L.In.Num());
			TArray<FTensorBindingCPU> B; B.SetNum(L.In.Num());
			Sh[S.LmEmbIn] = {1u, uint32(T), uint32(Hidden)}; B[S.LmEmbIn] = {EmbBytes.GetData(), uint64(EmbBytes.Num())};
			Sh[S.LmMaskIn] = {1u, uint32(Mask.Num())}; B[S.LmMaskIn] = {Mask.GetData(), uint64(Mask.Num()) * 8};
			for (int32 k = 0; k < Layers * 2; ++k)
			{
				Sh[S.LmKvIn[k]] = {1u, uint32(KvHeads), uint32(PastLen), uint32(HeadDim)};
				B[S.LmKvIn[k]] = {Past[k].Num() ? Past[k].GetData() : Dummy, uint64(Past[k].Num())};
			}
			Outs.SetNum(L.Out.Num());
			Outs[S.LmLogits].SetNumUninitialized(T * 8194 * L.Out[S.LmLogits].GetElementByteSize(), EAllowShrinking::No);
			for (int32 k = 0; k < Layers * 2; ++k) Outs[S.LmKvOut[k]].SetNumUninitialized((PastLen + T) * KvHeads * HeadDim * KvEl, EAllowShrinking::No);
			TArray<TArray<uint32>> OS;
			if (!L.Run(Sh, B, Outs, &OS)) return false;
			// the last row's logits, repetition penalty 1.2 over every token so far, argmax
			const int32 Vsz = int32(OS[S.LmLogits].Last());
			const int64 Off = (int64(Outs[S.LmLogits].Num()) / L.Out[S.LmLogits].GetElementByteSize()) - Vsz;
			Logits.SetNumUninitialized(Vsz);
			for (int32 i = 0; i < Vsz; ++i) Logits[i] = ReadF(Outs[S.LmLogits].GetData(), LogT, Off + i);
			for (const int64 Tk : Seen) if (Tk >= 0 && Tk < Vsz) { float& Sc = Logits[Tk]; Sc = Sc < 0 ? Sc * RepPenalty : Sc / RepPenalty; }
			int32 Next = 0;
			for (int32 i = 1; i < Vsz; ++i) if (Logits[i] > Logits[Next]) Next = i;
			Gen.Add(Next); Seen.Add(Next);
			if (Next == StopSpeech) break;
			for (int32 k = 0; k < Layers * 2; ++k) Swap(Past[k], Outs[S.LmKvOut[k]]);
			PastLen += T;
			const TArray<int64> NId = {int64(Next)}, NPos = {int64(Step + 1)};
			if (!EmbedIds(NId, NPos, Ex, X, Hidden)) return false;
		}
		(void)KvT;
		const double T1 = FPlatformTime::Seconds();
		St.bStopped = Gen.Last() == StopSpeech;
		const int32 BodyEnd = St.bStopped ? Gen.Num() - 1 : Gen.Num();
		St.Tokens = BodyEnd - 1;
		St.LmS = T1 - T0;
		if (St.Tokens <= 0) { ADP_WARN(TEXT("Chatterbox: no speech for \"%s\""), *Text); return false; }
		// speech_tokens = prompt_token (voice) + the new ones; the decoder cuts the prompt part off itself
		const int32 Np = int32(V.Prompt.Shape[1]);
		Sp.SetNumUninitialized(Np + St.Tokens);
		FMemory::Memcpy(Sp.GetData(), V.Prompt.Data.GetData(), int64(Np) * 8);
		for (int32 i = 0; i < St.Tokens; ++i) Sp[Np + i] = Gen[1 + i];
		// the turbo decoder wants 3 silence tokens at the end (its model card); the full one doesn't
		if (S.bTurboDec) for (int32 i = 0; i < 3; ++i) Sp.Add(SilenceToken);
		return true;
	}

	/** chatterbox_ref.py decode: speech tokens to 24 kHz floats (the decoder model; one call at a time). */
	static bool DecodeTokens(const TArray<int64>& Sp, const FVoice& V, TArray<float>& Wav, FLineStats& St)
	{
		FState& S = G();
		const double T1 = FPlatformTime::Seconds();
		FNet& D = S.Dec;
		TArray<TArray<uint32>> DSh; TArray<FTensorBindingCPU> DB;
		for (const FTensorDesc& Dd : D.In)
		{
			const FString& Nm = Dd.GetName();
			if (Nm == TEXT("speech_tokens")) { DSh.Add({1u, uint32(Sp.Num())}); DB.Add({const_cast<int64*>(Sp.GetData()), uint64(Sp.Num()) * 8}); }
			else if (Nm == TEXT("speaker_embeddings")) { DSh.Add(V.Xvec.Shape); DB.Add({const_cast<uint8*>(V.Xvec.Data.GetData()), uint64(V.Xvec.Data.Num())}); }
			else { DSh.Add(V.Feat.Shape); DB.Add({const_cast<uint8*>(V.Feat.Data.GetData()), uint64(V.Feat.Data.Num())}); }
		}
		TArray<TArray<uint8>> DO; DO.SetNum(D.Out.Num());
		DO[0].SetNumUninitialized((St.Tokens * 1200 + SampleRate) * D.Out[0].GetElementByteSize());
		if (!D.Run(DSh, DB, DO)) return false;
		const int64 Nw = DO[0].Num() / D.Out[0].GetElementByteSize();
		Wav.SetNumUninitialized(int32(Nw));
		for (int64 i = 0; i < Nw; ++i) Wav[i] = ReadF(DO[0].GetData(), D.Out[0].GetDataType(), i);
		St.DecS = FPlatformTime::Seconds() - T1;
		St.AudioS = double(Nw) / SampleRate;
		return Nw > 0;
	}

	static FString CachePath(const FString& Sentence, const FString& Voice, float Ex)
	{
		const FTCHARToUTF8 U(*FString::Printf(TEXT("%s|%s|%.3f|%s"), G().bTurboDec ? TEXT("cb2t") : TEXT("cb1"), *Voice, Ex, *Sentence));
		return CacheDir() / FString::Printf(TEXT("%016llx.pcm"), (unsigned long long)CityHash64(reinterpret_cast<const char*>(U.Get()), uint32(U.Length())));
	}

	static bool ReadCache(const FString& Cp, TArray<int16>& Pcm)
	{
		TArray<uint8> B;
		if (!FFileHelper::LoadFileToArray(B, *Cp, FILEREAD_Silent) || B.Num() < 2) return false;
		Pcm.SetNumUninitialized(B.Num() / 2); FMemory::Memcpy(Pcm.GetData(), B.GetData(), Pcm.Num() * 2);
		return true;
	}

	static void ToPcmAndKeep(const TArray<float>& W, const FString& Cp, TArray<int16>& Pcm)
	{
		Pcm.SetNumUninitialized(W.Num());
		for (int32 i = 0; i < W.Num(); ++i) Pcm[i] = int16(FMath::Clamp(W[i], -1.f, 1.f) * 32767.f);
		IFileManager::Get().MakeDirectory(*CacheDir(), true);
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * 2), *Cp);
	}

	static bool LoadAll()
	{
		FState& S = G();
		const double T0 = FPlatformTime::Seconds();
		ReadVoicesJson();
		if (!S.Tok.Load(Dir() / TEXT("tokenizer.json"))) return false;
		if (!LoadNet(S.Embed, TEXT("embed_tokens"), false) || S.bStop) return false;
		if (!LoadNet(S.Lm, TEXT("language_model_q4"), false) || S.bStop) return false;
		S.LmEmbIn = S.Lm.InIdx(TEXT("inputs_embeds")); S.LmMaskIn = S.Lm.InIdx(TEXT("attention_mask")); S.LmLogits = S.Lm.OutIdx(TEXT("logits"));
		for (int32 l = 0; ; ++l)
		{
			const int32 Ik = S.Lm.InIdx(*FString::Printf(TEXT("past_key_values.%d.key"), l)), Iv = S.Lm.InIdx(*FString::Printf(TEXT("past_key_values.%d.value"), l));
			const int32 Ok = S.Lm.OutIdx(*FString::Printf(TEXT("present.%d.key"), l)), Ov = S.Lm.OutIdx(*FString::Printf(TEXT("present.%d.value"), l));
			if (Ik < 0 || Iv < 0 || Ok < 0 || Ov < 0) break;
			S.LmKvIn.Append({Ik, Iv}); S.LmKvOut.Append({Ok, Ov});
		}
		if (S.LmEmbIn < 0 || S.LmMaskIn < 0 || S.LmLogits < 0 || S.LmKvIn.Num() < 2) { ADP_WARN(TEXT("Chatterbox: the language model's inputs aren't the expected ones")); return false; }
		static const bool bCpuDec = FParse::Param(FCommandLine::Get(), TEXT("ChatterboxCpuDecoder"));
		// Decoder switch: -ChatterboxDecoder=full|turbo. Default turbo: the distilled decoder of chatterbox-turbo-ONNX
		// (Resemble AI, MIT) decodes this model's own speech tokens (emotion dial kept) with the same word error rate and
		// speaker likeness as the full one in Tools/chatterbox_ref.py compare, ~5x faster and loading in seconds.
		// The full decoder stays in the pack and is the fallback when the turbo file is missing or fails to load.
		FString DecPick = TEXT("turbo");
		FParse::Value(FCommandLine::Get(), TEXT("ChatterboxDecoder="), DecPick);
		bool bDec = false;
		if (DecPick != TEXT("full") && FPaths::FileExists(Dir() / TEXT("conditional_decoder_turbo.onnx")))
		{
			bDec = LoadNet(S.Dec, TEXT("conditional_decoder_turbo"), !bCpuDec);
			if (S.bStop) return false;
			S.bTurboDec = bDec;
			if (!bDec) { S.Dec = FNet(); ADP_WARN(TEXT("Chatterbox: the turbo decoder didn't load - the full decoder instead")); }
		}
		if (!bDec && (!LoadNet(S.Dec, TEXT("conditional_decoder"), !bCpuDec) || S.bStop)) return false;
		ADP_LOG(TEXT("Chatterbox: decoder = %s (asked: %s)"), S.bTurboDec ? TEXT("turbo") : TEXT("full"), *DecPick);
		// warm the decoder up once (its first call builds the graphics card's kernels: ~1 s that would land on the first line)
		{
			const FString Wv = S.Men.Num() ? S.Men[0] : (S.Women.Num() ? S.Women[0] : FString());
			if (FVoice* V = Wv.IsEmpty() ? nullptr : GetVoice(Wv))
			{
				const double Tw = FPlatformTime::Seconds();
				const int32 Np = int32(V->Prompt.Shape[1]);
				TArray<int64> Sp; Sp.SetNumUninitialized(Np);
				FMemory::Memcpy(Sp.GetData(), V->Prompt.Data.GetData(), int64(Np) * 8);
				for (int32 i = 0; i < 28; ++i) Sp.Add(SilenceToken);
				TArray<float> W; FLineStats Ws; Ws.Tokens = 28;
				DecodeTokens(Sp, *V, W, Ws);
				ADP_LOG(TEXT("Chatterbox: decoder warmed up in %.2f s"), FPlatformTime::Seconds() - Tw);
			}
		}
		S.LoadSeconds = FPlatformTime::Seconds() - T0;
		ADP_LOG(TEXT("Chatterbox: loaded in %.1f s (%d layers, %d voices; %s decoder on the %s)"), S.LoadSeconds, S.LmKvIn.Num() / 2, S.Female.Num(), S.bTurboDec ? TEXT("turbo") : TEXT("full"), S.Dec.bGpu ? TEXT("graphics card") : TEXT("processor"));
		return true;
	}

	static void ReleaseNets() { FState& S = G(); S.Embed.M.Reset(); S.Lm.M.Reset(); S.Dec.M.Reset(); }

	/** A whole line, sentence by sentence; each piece handed on as it is ready, in order. Pipelined: while the decoder
	 *  (graphics card) decodes sentence i on a task, the language model (processor) already makes sentence i+1; one
	 *  decoder call at a time. Logs the real-time factor (wall clock and summed compute). */
	struct FPiece { TArray<int16> Pcm; FLineStats St; bool bHit = false, bOk = true; FString Cp; TArray<int64> Sp; TArray<float> W; };
	static bool SayLine(const FJob& J, TFunctionRef<void(TArray<int16>&&)> Piece, int32& Pieces, bool bUseCache = true)
	{
		const FString VoiceName = Resolve(J.Voice);
		double Audio = 0, Lm = 0, Dec = 0; int32 Tok = 0, Hits = 0;
		const double T0 = FPlatformTime::Seconds();
		Pieces = 0;
		TArray<TSharedRef<FPiece>> Queue;            // made or being decoded, not yet handed on
		UE::Tasks::TTask<void> DecTask; bool bDecTask = false;
		bool bOk = true;
		auto WaitDecoder = [&]() { if (bDecTask) { DecTask.Wait(); bDecTask = false; } };
		auto Flush = [&](bool bAll)              // hand on, in order, every piece that is ready
		{
			if (bAll) WaitDecoder();
			while (Queue.Num())
			{
				TSharedRef<FPiece> P = Queue[0];
				if (!P->bHit && P->Pcm.Num() == 0)
				{
					// (only the last made piece can still be on the decoder: the one before was waited for)
					if (bDecTask) { if (!DecTask.IsCompleted()) break; WaitDecoder(); }
					if (!P->bOk || P->W.Num() == 0) { bOk = false; return; }
					ToPcmAndKeep(P->W, P->Cp, P->Pcm);
				}
				Queue.RemoveAt(0);
				Audio += P->St.AudioS; Lm += P->St.LmS; Dec += P->St.DecS; Tok += P->St.Tokens; Hits += P->bHit;
				if (!P->bHit && !P->St.bStopped) ADP_WARN(TEXT("Chatterbox: a sentence still ran to %d tokens without its stop"), P->St.Tokens);
				Piece(MoveTemp(P->Pcm)); ++Pieces;
			}
		};
		FVoice* VP = nullptr;
		TSharedPtr<FVoice> VCopy;                    // the decoder task's own copy (the voice map may grow meanwhile)
		for (const FString& Sn : Sentences(J.Text))
		{
			if (G().bStop || !bOk) break;
			TSharedRef<FPiece> P = MakeShared<FPiece>();
			P->Cp = CachePath(Sn, VoiceName, J.Ex);
			if (bUseCache && ReadCache(P->Cp, P->Pcm)) { P->bHit = true; P->St.AudioS = P->Pcm.Num() / double(SampleRate); Queue.Add(P); Flush(false); continue; }
			if (!VP) { VP = GetVoice(VoiceName); if (!VP) { bOk = false; break; } VCopy = MakeShared<FVoice>(*VP); }
			if (!Generate(Sn, *VP, J.Ex, P->Sp, P->St)) { ADP_WARN(TEXT("Chatterbox: \"%s\" (%s) failed"), *Sn, *VoiceName); bOk = false; break; }
			// (owner 2026-11-29: lines that ran on past their words) no stop token in time: made again a little calmer or livelier
			for (const float D : {-0.1f, 0.1f, -0.05f})
			{
				if (P->St.bStopped) break;
				ADP_WARN(TEXT("Chatterbox: \"%s\" (%s) ran on to %d tokens, made again at %.2f"), *Sn, *VoiceName, P->St.Tokens, J.Ex + D);
				TArray<int64> Sp2; FLineStats St2;
				if (Generate(Sn, *VP, FMath::Clamp(J.Ex + D, 0.25f, 2.f), Sp2, St2)) { St2.LmS += P->St.LmS; P->Sp = MoveTemp(Sp2); P->St = St2; }
			}
			WaitDecoder();                           // one decoder call at a time
			Flush(false);
			Queue.Add(P);
			TSharedPtr<FVoice> Vc = VCopy;
			DecTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [P, Vc]() { P->bOk = DecodeTokens(P->Sp, *Vc, P->W, P->St); });
			bDecTask = true;
		}
		Flush(true);
		if (!bOk || G().bStop) { if (!G().bStop) ADP_WARN(TEXT("Chatterbox: line for %s failed"), *VoiceName); return false; }
		const double Wall = FPlatformTime::Seconds() - T0;
		ADP_LOG(TEXT("Chatterbox: %s, %.1f s of voice in %.2f s = real-time factor %.2f (compute %.2f: language model %.2f s, %d tokens, %.0f ms/token; %s decoder %.2f s on the %s, pipelined; %d/%d from the cache)"),
			*VoiceName, Audio, Wall, Wall / FMath::Max(Audio, 1e-3), (Lm + Dec) / FMath::Max(Audio, 1e-3), Lm, Tok, Tok ? 1000.0 * Lm / Tok : 0.0,
			G().bTurboDec ? TEXT("turbo") : TEXT("full"), Dec, G().Dec.bGpu ? TEXT("graphics card") : TEXT("processor"), Hits, Pieces);
		return Pieces > 0;
	}

	class FWorker : public FRunnable
	{
	public:
		virtual uint32 Run() override
		{
			FState& S = G();
			const bool bOk = LoadAll();
			S.Status = bOk ? 2 : -1;
			if (!bOk) { ADP_WARN(TEXT("Chatterbox: not available - the crew speak with Kokoro")); ReleaseNets(); S.Exited->Trigger(); return 0; }
			while (!S.bStop)
			{
				FJob J; bool bHave = false;
				{
					FScopeLock Guard(&S.Lock);
					int32 Best = INDEX_NONE;
					for (int32 i = 0; i < S.Queue.Num(); ++i) if (Best < 0 || S.Queue[i].Dist < S.Queue[Best].Dist) Best = i;
					if (Best >= 0) { J = MoveTemp(S.Queue[Best]); S.Queue.RemoveAt(Best); bHave = true; }
				}
				if (!bHave) { S.Wake->Wait(500); continue; }
				TFunction<void(TArray<int16>&&)> OnPiece = J.OnPiece;
				int32 Pieces = 0;
				const bool bLine = SayLine(J, [&OnPiece](TArray<int16>&& Pcm) { AsyncTask(ENamedThreads::GameThread, [OnPiece, Pcm = MoveTemp(Pcm)]() mutable { OnPiece(MoveTemp(Pcm)); }); }, Pieces);
				TFunction<void(bool, int32)> OnDone = J.OnDone;
				AsyncTask(ENamedThreads::GameThread, [OnDone, bLine, Pieces]() { OnDone(bLine, Pieces); });
			}
			ReleaseNets();
			S.Exited->Trigger();
			return 0;
		}
	};
}

	using namespace Cb;

	void Start()
	{
		FState& S = G();
		if (S.Status != 0 || S.Thread) return;
		if (!ForPeople() && !ForAnnouncer()) return;   // (both Kokoro in Settings: not loaded at all)
		S.Status = 1;
		S.Wake = FPlatformProcess::GetSynchEventFromPool(false);
		S.Exited = FPlatformProcess::GetSynchEventFromPool(true);
		S.Thread = FRunnableThread::Create(new FWorker(), TEXT("ADPChatterbox"), 0, TPri_Lowest);
		if (!S.Thread) { S.Status = -1; ADP_WARN(TEXT("Chatterbox: no thread")); return; }
		// let go of the models before the engine shuts down; if the thread is still deep in a load, leave it (the
		// process ends; waiting for a 3-minute load would hang the exit)
		FCoreDelegates::OnPreExit.AddLambda([]()
		{
			FState& St = G();
			St.bStop = true;
			if (St.Wake) St.Wake->Trigger();
			{
				FScopeLock Guard(&St.Lock);
				St.Queue.Reset();
			}
			if (St.Exited && St.Exited->Wait(3000)) { St.Thread->WaitForCompletion(); delete St.Thread; St.Thread = nullptr; }
		});
	}

	bool IsReady() { return G().Status == 2 && !G().bStop; }
	bool IsFailed() { return G().Status == -1; }

	// (game thread) the Settings choice, read once from GameUserSettings and kept
	static int8 GPeople = -1, GAnnouncer = -1;
	static void ReadUse()
	{
		if (GPeople >= 0) return;
		bool bP = true, bA = true;
		if (GConfig)
		{
			GConfig->GetBool(TEXT("ADP.Voices"), TEXT("PeopleChatterbox"), bP, GGameUserSettingsIni);
			GConfig->GetBool(TEXT("ADP.Voices"), TEXT("AnnouncerChatterbox"), bA, GGameUserSettingsIni);
		}
		GPeople = bP ? 1 : 0; GAnnouncer = bA ? 1 : 0;
	}
	bool ForPeople() { ReadUse(); return GPeople == 1; }
	bool ForAnnouncer() { ReadUse(); return GAnnouncer == 1; }

	void SetUse(bool bPeople, bool bAnnouncer)
	{
		ReadUse();
		GPeople = bPeople ? 1 : 0; GAnnouncer = bAnnouncer ? 1 : 0;
		if (GConfig)
		{
			GConfig->SetBool(TEXT("ADP.Voices"), TEXT("PeopleChatterbox"), bPeople, GGameUserSettingsIni);
			GConfig->SetBool(TEXT("ADP.Voices"), TEXT("AnnouncerChatterbox"), bAnnouncer, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		ADP_LOG(TEXT("Chatterbox: Settings - people %s, announcer %s"), bPeople ? TEXT("Chatterbox") : TEXT("Kokoro"), bAnnouncer ? TEXT("Chatterbox") : TEXT("Kokoro"));
		if (bPeople || bAnnouncer) Start();   // (a model already loaded stays loaded until the game ends: no reload when switched back)
	}

	FString SpecsHint()
	{
		const int32 Cores = FPlatformMisc::NumberOfCores();
		const double RamGB = double(FPlatformMemory::GetConstants().TotalPhysical) / (1024.0 * 1024.0 * 1024.0);
		if (IsFailed()) return TEXT("Suggestion: Chatterbox could not load on this PC, so Kokoro speaks for now - Kokoro for both fits it.");
		if (Cores < 6 || RamGB < 15.0)
			return FString::Printf(TEXT("Suggestion for this PC (%d cores, %.0f GB memory): Kokoro for the people's voices; Chatterbox for the announcer is fine."), Cores, RamGB);
		return FString::Printf(TEXT("Suggestion for this PC (%d cores, %.0f GB memory): Chatterbox for both."), Cores, RamGB);
	}

	FString VoiceByGender(const FString& Key, bool bFemale)
	{
		ReadVoicesJson();
		FState& S = G();
		FScopeLock Guard(&S.Lock);
		const TArray<FString>& L = bFemale ? S.Women : S.Men;
		return L.Num() ? L[GetTypeHash(Key) % uint32(L.Num())] : FString();
	}

	/** A person's voice is "name|seed" (CrewVoice.cpp: their own pitch and pace): the voice name alone. */
	static FString BaseName(const FString& Voice) { int32 Bar; return Voice.FindChar(TEXT('|'), Bar) ? Voice.Left(Bar) : Voice; }

	TArray<FVoiceInfo> PeopleVoices()
	{
		ReadVoicesJson();
		FState& S = G();
		FScopeLock Guard(&S.Lock);
		TArray<FVoiceInfo> R;
		for (const TPair<FString, FVoiceInfo>& P : S.Info) if (P.Key != TEXT("ljspeech")) R.Add(P.Value);   // (the announcer's own voice)
		R.Sort([](const FVoiceInfo& A, const FVoiceInfo& B) { return A.Name < B.Name; });   // (the same order every run: same person, same voice)
		return R;
	}

	bool VoiceInfo(const FString& Voice, FVoiceInfo& Out)
	{
		ReadVoicesJson();
		FState& S = G();
		FScopeLock Guard(&S.Lock);
		const FVoiceInfo* I = S.Info.Find(BaseName(Voice));
		if (I) Out = *I;
		return I != nullptr;
	}

	FString Resolve(const FString& Voice0)
	{
		const FString Voice = BaseName(Voice0);
		ReadVoicesJson();
		{
			FState& S = G();
			FScopeLock Guard(&S.Lock);
			if (S.Female.Contains(Voice)) return Voice;
		}
		// a Kokoro name: af_/bf_ women, am_/bm_ men
		const bool bF = Voice.Len() > 1 && Voice[1] == TEXT('f');
		return VoiceByGender(Voice, bF);
	}

	FString KokoroFallback(const FString& Voice0)
	{
		const FString Voice = BaseName(Voice0);
		ReadVoicesJson();
		bool bF = false;
		{
			FState& S = G();
			FScopeLock Guard(&S.Lock);
			const bool* F = S.Female.Find(Voice);
			if (!F) return Voice;   // already a Kokoro name
			bF = *F;
		}
		static const TCHAR* Men[] = {TEXT("bm_george"), TEXT("bm_lewis"), TEXT("bm_daniel"), TEXT("bm_fable"), TEXT("am_michael"), TEXT("am_adam")};
		static const TCHAR* Women[] = {TEXT("bf_alice"), TEXT("bf_isabella"), TEXT("bf_lily"), TEXT("af_sarah")};
		const uint32 H = GetTypeHash(Voice);
		return bF ? Women[H % UE_ARRAY_COUNT(Women)] : Men[H % UE_ARRAY_COUNT(Men)];
	}

	bool Enqueue(const FString& Text, const FString& Voice, float Exaggeration, float Distance, TFunction<void(TArray<int16>&&)> OnPiece, TFunction<void(bool, int32)> OnDone)
	{
		if (!IsReady() || Text.TrimStartAndEnd().IsEmpty()) return false;
		FState& S = G();
		TFunction<void(bool, int32)> Dropped;
		{
			FScopeLock Guard(&S.Lock);
			if (S.Queue.Num() >= 2)
			{
				int32 Far = 0;
				for (int32 i = 1; i < S.Queue.Num(); ++i) if (S.Queue[i].Dist > S.Queue[Far].Dist) Far = i;
				if (S.Queue[Far].Dist <= Distance) return false;   // (the nearer ones keep their place: this one -> Kokoro)
				Dropped = MoveTemp(S.Queue[Far].OnDone);
				S.Queue.RemoveAt(Far);
			}
			FJob& J = S.Queue.AddDefaulted_GetRef();
			J.Text = Text; J.Voice = Voice; J.Ex = FMath::Clamp(Exaggeration, 0.25f, 2.f); J.Dist = Distance;
			J.OnPiece = MoveTemp(OnPiece); J.OnDone = MoveTemp(OnDone);
		}
		S.Wake->Trigger();
		if (Dropped) Dropped(false, 0);   // (a farther speaker made way: said by Kokoro instead)
		return true;
	}

	bool LoadBlocking(FString& Stats)
	{
		FState& S = G();
		if (S.Status == 0) { S.Status = LoadAll() ? 2 : -1; }
		Stats = FString::Printf(TEXT("load %.1f s, %s decoder on %s"), S.LoadSeconds, S.bTurboDec ? TEXT("turbo") : TEXT("full"), S.Dec.bGpu ? TEXT("GPU") : TEXT("CPU"));
		return S.Status == 2;
	}

	bool SpeakBlocking(const FString& Text, const FString& Voice, float Exaggeration, TArray<int16>& Pcm, FString& Stats, bool bUseCache)
	{
		FString L;
		if (!LoadBlocking(L)) return false;
		FJob J; J.Text = Text; J.Voice = Voice; J.Ex = Exaggeration;
		int32 Pieces = 0;
		const double T0 = FPlatformTime::Seconds();
		const bool bOk = SayLine(J, [&Pcm](TArray<int16>&& P) { Pcm.Append(P); Pcm.AddZeroed(int32(SampleRate * 0.18f)); }, Pieces, bUseCache);
		Stats = FString::Printf(TEXT("%.2f s of voice in %.2f s, RTF %.2f"), Pcm.Num() / double(SampleRate), FPlatformTime::Seconds() - T0, (FPlatformTime::Seconds() - T0) / FMath::Max(Pcm.Num() / double(SampleRate), 1e-3));
		return bOk;
	}

	TArray<int64> Tokenize(const FString& Text)
	{
		FState& S = G();
		if (!S.Tok.bOk) S.Tok.Load(Dir() / TEXT("tokenizer.json"));
		return S.Tok.Encode(PuncNorm(Text));
	}
}
