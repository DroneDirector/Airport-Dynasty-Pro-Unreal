#include "ADPProcedures.h"
#include "ADPLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FProcFix { FString Id; float Along = 0.f, Side = 0.f, Alt = 0.f; };
	struct FProc { FString Name; float FinalM = 18520.f; TArray<FProcFix> Fixes; };
	struct FProcEnd { int32 Rwy = 1; FString End; TArray<FProc> Arr, Dep; };
	struct FProcData { bool bRead = false; float TurnR = 1500.f; TArray<FProcEnd> Ends; };

	const FProcData& ProcData()
	{
		static FProcData D;
		if (D.bRead) return D;
		D.bRead = true;
		FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/procedures.json"));
		if (!FPaths::FileExists(Path)) Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/procedures.json"));
		FString Text; TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			ADP_WARN(TEXT("Procedures: %s could not be read - straight-in approaches and straight-out departures"), *Path);
			return D;
		}
		double Tr = 1500.0; Root->TryGetNumberField(TEXT("turn_r"), Tr); D.TurnR = float(Tr);
		const TArray<TSharedPtr<FJsonValue>>* Ends = nullptr;
		if (Root->TryGetArrayField(TEXT("ends"), Ends))
			for (const TSharedPtr<FJsonValue>& EV : *Ends)
			{
				const TSharedPtr<FJsonObject> E = EV->AsObject(); if (!E) continue;
				FProcEnd PE; double R = 1; E->TryGetNumberField(TEXT("rwy"), R); PE.Rwy = int32(R); E->TryGetStringField(TEXT("end"), PE.End);
				auto ReadList = [&](const TCHAR* Key, TArray<FProc>& Out)
				{
					const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
					if (!E->TryGetArrayField(Key, L)) return;
					for (const TSharedPtr<FJsonValue>& PV : *L)
					{
						const TSharedPtr<FJsonObject> P = PV->AsObject(); if (!P) continue;
						FProc Pr; P->TryGetStringField(TEXT("name"), Pr.Name); double Fm = 18520.0; P->TryGetNumberField(TEXT("final_m"), Fm); Pr.FinalM = float(Fm);
						const TArray<TSharedPtr<FJsonValue>>* Fx = nullptr;
						if (P->TryGetArrayField(TEXT("fixes"), Fx))
							for (const TSharedPtr<FJsonValue>& XV : *Fx)
							{
								const TSharedPtr<FJsonObject> X = XV->AsObject(); if (!X) continue;
								FProcFix Fi; double A = 0, S = 0, H = 0; X->TryGetStringField(TEXT("id"), Fi.Id);
								X->TryGetNumberField(TEXT("along"), A); X->TryGetNumberField(TEXT("side"), S); X->TryGetNumberField(TEXT("alt"), H);
								Fi.Along = float(A); Fi.Side = float(S); Fi.Alt = float(H); Pr.Fixes.Add(Fi);
							}
						Out.Add(Pr);
					}
				};
				ReadList(TEXT("arrivals"), PE.Arr); ReadList(TEXT("departures"), PE.Dep);
				D.Ends.Add(PE);
			}
		ADP_LOG(TEXT("Procedures: %d runway ends read from %s"), D.Ends.Num(), *Path);
		return D;
	}

	const FProcEnd* ProcEndFor(int32 Rwy, const FString& Name)
	{
		for (const FProcEnd& E : ProcData().Ends) if (E.Rwy == Rwy + 1 && E.End == Name) return &E;
		return nullptr;
	}

	// each corner a true arc of radius R (as flown: a constant-rate turn), points about every 2 degrees; the ends stay exact
	void ProcFillet(TArray<FVector2f>& P, TArray<float>* Alt, float R)
	{
		if (P.Num() < 3) return;
		TArray<FVector2f> O; TArray<float> OA;
		O.Add(P[0]); if (Alt) OA.Add((*Alt)[0]);
		for (int32 i = 1; i < P.Num() - 1; ++i)
		{
			const FVector2f A = P[i - 1], B = P[i], C = P[i + 1];
			const float L1 = FVector2f::Distance(A, B), L2 = FVector2f::Distance(B, C);
			const FVector2f U1 = (B - A) / FMath::Max(L1, 1.f), U2 = (C - B) / FMath::Max(L2, 1.f);
			const float Th = FMath::Acos(FMath::Clamp(FVector2f::DotProduct(U1, U2), -1.f, 1.f));
			if (Th < FMath::DegreesToRadians(1.f) || L1 < 1.f || L2 < 1.f) { O.Add(B); if (Alt) OA.Add((*Alt)[i]); continue; }
			const float T = FMath::Min3(R * FMath::Tan(Th * 0.5f), 0.45f * L1, 0.45f * L2), Rr = T / FMath::Tan(Th * 0.5f);
			const FVector2f S = B - U1 * T;
			const float Cross = U1.X * U2.Y - U1.Y * U2.X;   // (+: a left turn in the plan)
			const FVector2f N = Cross >= 0.f ? FVector2f(-U1.Y, U1.X) : FVector2f(U1.Y, -U1.X);
			const FVector2f Ctr = S + N * Rr;
			const int32 Steps = FMath::Clamp(FMath::CeilToInt(FMath::RadiansToDegrees(Th) / 2.f), 2, 90);
			const float HA = Alt ? FMath::Lerp((*Alt)[i - 1], (*Alt)[i], 1.f - T / L1) : 0.f, HB = Alt ? FMath::Lerp((*Alt)[i], (*Alt)[i + 1], T / L2) : 0.f;
			for (int32 k = 0; k <= Steps; ++k)
			{
				const float Ang = Th * k / Steps * (Cross >= 0.f ? 1.f : -1.f);
				const FVector2f V = S - Ctr;
				O.Add(Ctr + FVector2f(V.X * FMath::Cos(Ang) - V.Y * FMath::Sin(Ang), V.X * FMath::Sin(Ang) + V.Y * FMath::Cos(Ang)));
				if (Alt) OA.Add(FMath::Lerp(HA, HB, float(k) / Steps));
			}
		}
		O.Add(P.Last()); if (Alt) OA.Add(Alt->Last());
		P = MoveTemp(O); if (Alt) *Alt = MoveTemp(OA);
	}
}

namespace ADPProcedures
{
	FAirfieldData::FRunway Runway(const FAirfieldData& F, int32 Rwy)
	{
		if (F.Runways.IsValidIndex(Rwy)) return F.Runways[Rwy];
		FAirfieldData::FRunway R; R.Id = TEXT("RWY 1"); R.X0 = F.RwyX0; R.X1 = F.RwyX1; R.Y = F.RwyY; R.W = F.RwyW;
		return R;
	}

	FString EndName(const FAirfieldData& F, int32 Rwy, bool bToX1)
	{
		const FAirfieldData::FRunway R = Runway(F, Rwy);
		return bToX1 ? R.End0 : R.End1;
	}

	FString Spoken(const FString& End)
	{
		static const TCHAR* Dg[] = {TEXT("zero"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("niner")};
		FString Out;
		for (const TCHAR C : End)
		{
			if (FChar::IsDigit(C)) Out += (Out.IsEmpty() ? TEXT("") : TEXT(" ")) + FString(Dg[C - '0']);
			else if (C == 'L') Out += TEXT(" left");
			else if (C == 'R') Out += TEXT(" right");
			else if (C == 'C') Out += TEXT(" centre");
		}
		return Out;
	}

	float Length(const TArray<FVector2f>& Pts)
	{
		float L = 0.f;
		for (int32 i = 1; i < Pts.Num(); ++i) L += FVector2f::Distance(Pts[i - 1], Pts[i]);
		return L;
	}

	bool Arrival(const FAirfieldData& F, int32 Rwy, bool bToX1, float TdAlong, float GlideDeg, TArray<FVector2f>& Pts, TArray<float>& Alt, FString& Name)
	{
		Pts.Reset(); Alt.Reset();
		const FAirfieldData::FRunway R = Runway(F, Rwy);
		const FProcEnd* E = ProcEndFor(Rwy, EndName(F, Rwy, bToX1));
		if (!E || !E->Arr.Num() || !E->Arr[0].Fixes.Num()) { ADP_WARN(TEXT("Procedures: no arrival for runway %s"), *EndName(F, Rwy, bToX1)); return false; }
		const FProc& P = E->Arr[0]; Name = P.Name;
		const float Dir = bToX1 ? 1.f : -1.f, Thr = bToX1 ? R.X0 : R.X1, Tg = FMath::Tan(FMath::DegreesToRadians(GlideDeg));
		auto At = [&](float Along, float Side) { return FVector2f(Thr + Dir * Along, R.Y + Dir * Side); };   // (left of +x is +y)
		for (const FProcFix& X : P.Fixes) { Pts.Add(At(X.Along, X.Side)); Alt.Add(X.Alt); }
		// the final approach fix on the glide path, then the touchdown
		Pts.Add(At(-P.FinalM, 0.f)); Alt.Add((P.FinalM + TdAlong) * Tg);
		Pts.Add(At(TdAlong, 0.f)); Alt.Add(0.f);
		// (never above the glide path's own height there: the glide slope intercepted from below)
		for (int32 i = 0; i < Pts.Num() - 2; ++i) if (Alt[i] < Alt[Pts.Num() - 2]) ADP_WARN(TEXT("Procedures: %s fix %d below the final approach fix - it would climb"), *Name, i);
		// (the turns rounded; the final approach fix and the touchdown stay exact: the last leg is the straight final)
		TArray<FVector2f> Head(Pts.GetData(), Pts.Num() - 1); TArray<float> HeadAlt(Alt.GetData(), Alt.Num() - 1);
		const FProcData& D = ProcData();
		ProcFillet(Head, &HeadAlt, D.TurnR);
		Head.Add(Pts.Last()); HeadAlt.Add(0.f);
		Pts = MoveTemp(Head); Alt = MoveTemp(HeadAlt);
		return true;
	}

	bool Departure(const FAirfieldData& F, int32 Rwy, bool bToX1, TArray<FVector2f>& Pts, FString& Name)
	{
		Pts.Reset();
		const FAirfieldData::FRunway R = Runway(F, Rwy);
		const FProcEnd* E = ProcEndFor(Rwy, EndName(F, Rwy, bToX1));
		if (!E || !E->Dep.Num() || !E->Dep[0].Fixes.Num()) { ADP_WARN(TEXT("Procedures: no departure for runway %s"), *EndName(F, Rwy, bToX1)); return false; }
		const FProc& P = E->Dep[0]; Name = P.Name;
		const float Dir = bToX1 ? 1.f : -1.f, Thr = bToX1 ? R.X0 : R.X1;
		Pts.Add(FVector2f(Thr + Dir * FMath::Abs(R.X1 - R.X0), R.Y));   // (the runway's far end: straight ahead to there first)
		for (const FProcFix& X : P.Fixes) Pts.Add(FVector2f(Thr + Dir * X.Along, R.Y + Dir * X.Side));
		ProcFillet(Pts, nullptr, ProcData().TurnR * 1.4f);   // (faster in the climb: a wider arc for the same rate)
		Pts.RemoveAt(0);
		return true;
	}
}
