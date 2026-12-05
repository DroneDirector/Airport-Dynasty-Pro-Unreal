// Reads the terminal layout (Data/terminal-plan.json, real metres) shared with the Android edition.
#include "TerminalPlan.h"
#include "ADPLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#pragma region Loading

static float Num(const TSharedPtr<FJsonObject>& O, const TCHAR* K, float Def = 0.f)
{
	double V = Def;
	return O->TryGetNumberField(K, V) ? float(V) : Def;
}

static FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* K)
{
	FString S;
	O->TryGetStringField(K, S);
	return S;
}

bool FTerminalPlan::Load()
{
	// in a packaged game the plan is staged under Content/Data (the build copies Data there); in the editor it is in Data
	FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/terminal-plan.json"));
	if (!FPaths::FileExists(Path)) Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/terminal-plan.json"));
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		ADP_ERROR(TEXT("Terminal plan not found: %s"), *Path);
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		ADP_ERROR(TEXT("Terminal plan could not be read: %s"), *Path);
		return false;
	}

	F2Y = Num(Root, TEXT("F2Y"), 6);
	F1Ceil = Num(Root, TEXT("F1CEIL"), 5.4f);
	F2Ceil = Num(Root, TEXT("F2CEIL"), 11.4f);
	Roof = Num(Root, TEXT("ROOF"), 12);
	bBusGateNavReady = false;
	Root->TryGetBoolField(TEXT("busGateNavReady"), bBusGateNavReady);

	const TSharedPtr<FJsonObject>* Sp;
	if (Root->TryGetObjectField(TEXT("spawn"), Sp))
	{
		Spawn.X = Num(*Sp, TEXT("x"));
		Spawn.Z = Num(*Sp, TEXT("z"));
	}

	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("rooms")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FPlanRoom R;
		R.Id = Str(O, TEXT("id")); R.Name = Str(O, TEXT("name")); R.Kind = Str(O, TEXT("kind")); R.Glass = Str(O, TEXT("glass"));
		R.bStaffOnly = R.Id.StartsWith(TEXT("F1-CREW-")) || R.Id.StartsWith(TEXT("F2-CREW-")) || (O->HasTypedField<EJson::Boolean>(TEXT("staffOnly")) && O->GetBoolField(TEXT("staffOnly")));
		R.Floor = int32(Num(O, TEXT("f"), 1));
		R.X0 = Num(O, TEXT("x0")); R.Z0 = Num(O, TEXT("z0")); R.X1 = Num(O, TEXT("x1")); R.Z1 = Num(O, TEXT("z1"));
		Rooms.Add(R);
	}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("doors")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FPlanDoor D;
		D.Id = Str(O, TEXT("id")); D.Type = Str(O, TEXT("type"));
		D.A = Str(O, TEXT("a")); D.B = Str(O, TEXT("b"));
		D.Floor = int32(Num(O, TEXT("f"), 1));
		D.X = Num(O, TEXT("x")); D.Z = Num(O, TEXT("z")); D.Width = Num(O, TEXT("w"), 2);
		D.H = Num(O, TEXT("h"), 0);
		D.bAlongX = Str(O, TEXT("along")) != TEXT("z");
		Doors.Add(D);
	}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("columns")))
	{
		const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
		if (A.Num() >= 3) Columns.Add({ A[0]->AsString(), float(A[1]->AsNumber()), float(A[2]->AsNumber()) });
	}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("stairs")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FPlanStair S;
		S.Id = Str(O, TEXT("id")); S.Dir = Str(O, TEXT("dir"));
		S.From = Str(O, TEXT("from")); S.To = Str(O, TEXT("to"));
		S.X0 = Num(O, TEXT("x0")); S.Z0 = Num(O, TEXT("z0")); S.X1 = Num(O, TEXT("x1")); S.Z1 = Num(O, TEXT("z1"));
		Stairs.Add(S);
	}
	const TArray<TSharedPtr<FJsonValue>>* Ws = nullptr;
	if (Root->TryGetArrayField(TEXT("walkStairs"), Ws))
		for (const TSharedPtr<FJsonValue>& V : *Ws)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O.IsValid()) continue;
			FPlanStair S;
			S.Id = Str(O, TEXT("id")); S.Kind = Str(O, TEXT("kind")); S.From = Str(O, TEXT("from")); S.To = Str(O, TEXT("to"));
			O->TryGetBoolField(TEXT("staff"), S.bStaff);
			const TArray<TSharedPtr<FJsonValue>>* Pts = nullptr;
			if (O->TryGetArrayField(TEXT("path"), Pts))
				for (const TSharedPtr<FJsonValue>& Pv : *Pts)
				{
					const TArray<TSharedPtr<FJsonValue>>& A = Pv->AsArray();
					if (A.Num() == 3) S.Path.Add(FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()));
				}
			if (S.Path.Num() < 2) { ADP_WARN(TEXT("Terminal plan: walk stair %s has no path (%d points) - left out"), *S.Id, S.Path.Num()); continue; }
			S.X0 = S.X1 = S.Path[0].X; S.Z0 = S.Z1 = S.Path[0].Z;
			for (const FVector& P : S.Path) { S.X0 = FMath::Min(S.X0, float(P.X)); S.X1 = FMath::Max(S.X1, float(P.X)); S.Z0 = FMath::Min(S.Z0, float(P.Z)); S.Z1 = FMath::Max(S.Z1, float(P.Z)); }
			WalkStairs.Add(S);
		}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("lifts")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		Lifts.Add({ Str(O, TEXT("id")), Num(O, TEXT("x")), Num(O, TEXT("z")), Num(O, TEXT("face")) });
	}
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("stands")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		Stands.Add({ Str(O, TEXT("id")), Num(O, TEXT("x")), Num(O, TEXT("nz")) });
	}
	return Rooms.Num() > 0;
}

#pragma endregion
