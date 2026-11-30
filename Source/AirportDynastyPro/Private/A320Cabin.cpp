// The A320's cabin in every placed A320, and its seats' IK points (A320Cabin.h).
#include "A320Cabin.h"
#include "BabylonModel.h"
#include "ADPLog.h"
#include "Engine/World.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// seat number -> point name -> place in the model's root space (cm); read once
	TMap<FString, TMap<FString, FVector>> GCabinIKSeats;
	bool bCabinIKRead = false;

	void ReadCabinIK()
	{
		if (bCabinIKRead) return;
		bCabinIKRead = true;
		FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/a320-cabin-ik.json"));
		if (!FPaths::FileExists(Path)) Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/a320-cabin-ik.json"));
		FString Text; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J)
		{
			ADP_WARN(TEXT("A320 cabin: %s missing or unreadable - no seat IK points"), *Path);
			return;
		}
		const TSharedPtr<FJsonObject>* SeatsObj = nullptr;
		if (!J->TryGetObjectField(TEXT("seats"), SeatsObj) || !SeatsObj) { ADP_WARN(TEXT("A320 cabin: %s has no \"seats\""), *Path); return; }
		for (const TPair<FString, TSharedPtr<FJsonValue>>& S : (*SeatsObj)->Values)
		{
			const TSharedPtr<FJsonObject>* PtsObj = nullptr;
			if (!S.Value.IsValid() || !S.Value->TryGetObject(PtsObj) || !PtsObj) continue;
			TMap<FString, FVector>& Pts = GCabinIKSeats.Add(S.Key.ToUpper());
			for (const TPair<FString, TSharedPtr<FJsonValue>>& P : (*PtsObj)->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
				if (!P.Value.IsValid() || !P.Value->TryGetArray(A) || !A || A->Num() != 3) continue;
				// Blender's (x, y, z) metres -> the model's root space, as the imported parts are (BabylonModel.h)
				Pts.Add(P.Key, FVector((*A)[0]->AsNumber(), -(*A)[1]->AsNumber(), (*A)[2]->AsNumber()) * 100.0);
			}
		}
		ADP_LOG(TEXT("A320 cabin: IK points of %d seats read"), GCabinIKSeats.Num());
	}
}

ABabylonModel* ADPA320Cabin::Fit(ABabylonModel* Plane)
{
	if (!Plane || !Plane->GetWorld() || Plane->Cabin) return Plane ? Plane->Cabin.Get() : nullptr;
	FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABabylonModel* C = Plane->GetWorld()->SpawnActor<ABabylonModel>(ABabylonModel::StaticClass(), FTransform::Identity, Sp);
	if (!C || !C->Place(TEXT("A320Cabin")))
	{
		if (C) C->Destroy();
		ADP_WARN(TEXT("A320 cabin: model A320Cabin missing (Tools/import_model.py - Art/A320/Cabin/a320cabin.glb A320Cabin) - the old lining stays"));
		return nullptr;
	}
	// its root onto the aircraft's root (both carry Place's half turn: the same frame), then it follows the aircraft
	C->AttachToActor(Plane, FAttachmentTransformRules::SnapToTargetIncludingScale);
	C->SetActorHiddenInGame(Plane->IsHidden());
	Plane->Cabin = C;
	// (owner 11-30: "make sure there is actual light in the cabin ... well lit, not washed out white, natural") - the cabin's
	//  own ceiling light, as a powered A320 at the gate: a soft warm-neutral line down the aisle, one lamp every 2.2 m under
	//  the ceiling (2 m over the floor), stretched along the aisle, no shadows; not dimmed by day (the cabin is shaded
	//  inside whatever the sun does), gone beyond 40 m. Root space as the seat points: Blender (x, -y, z) metres x 100
	{
		const float FloorZ = 346.f, Y0 = 60.f, Y1 = 2230.f;
		int32 N = 0;
		for (float Y = Y0; Y <= Y1; Y += 220.f)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(C);
			L->SetupAttachment(C->GetModelRoot());
			L->SetRelativeLocation(FVector(0.f, Y, FloorZ + 200.f));
			L->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));   // (its length along the aisle)
			L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(85.f);
			L->SetLightColor(FLinearColor(1.f, 0.93f, 0.84f));
			L->SetAttenuationRadius(420.f); L->SetSourceRadius(35.f); L->SetSourceLength(160.f);
			L->SetCastShadows(false);
			L->MaxDrawDistance = 4000.f; L->MaxDistanceFadeRange = 1000.f;
			L->RegisterComponent(); C->AddInstanceComponent(L); ++N;
		}
		ADP_LOG(TEXT("A320 cabin: %d ceiling lamps on along the aisle"), N);
	}
	// the FlightGear lining inside the cut windows: hidden while the cabin shows (never deleted from the model)
	TArray<TTuple<UInstancedStaticMeshComponent*, int32, FString>> Shell;
	Plane->InstancesNamed(TEXT("CabinShellFG"), false, Shell);
	TMap<UInstancedStaticMeshComponent*, int32> PerList;
	for (const auto& S : Shell) if (S.Get<0>()) PerList.FindOrAdd(S.Get<0>())++;
	for (const auto& S : Shell)
	{
		UInstancedStaticMeshComponent* K = S.Get<0>(); if (!K) continue;
		if (PerList[K] >= K->GetInstanceCount()) { K->SetVisibility(false); K->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		else { FTransform T; K->GetInstanceTransform(S.Get<1>(), T, false); T.SetScale3D(FVector::ZeroVector); K->UpdateInstanceTransform(S.Get<1>(), T, false, true); }
	}
	if (!Shell.Num()) ADP_WARN(TEXT("A320 cabin: the A320 has no CabinShellFG part (re-import Art/A320/A320.glb) - its old lining may show through the cabin"));
	return C;
}

bool ADPA320Cabin::IsA320(const FString& TypeId)
{
	return TypeId.Equals(TEXT("A320"), ESearchCase::IgnoreCase) || TypeId.Equals(TEXT("A20N"), ESearchCase::IgnoreCase);
}

ABabylonModel* ADPA320Cabin::FitIf(ABabylonModel* Plane, const FString& TypeId)
{
	return IsA320(TypeId) ? Fit(Plane) : nullptr;
}

bool ADPA320Cabin::SeatPoint(const FString& Seat, const FString& Point, FVector& OutRoot)
{
	ReadCabinIK();
	const TMap<FString, FVector>* Pts = GCabinIKSeats.Find(Seat.ToUpper());
	const FVector* P = Pts ? Pts->Find(Point) : nullptr;
	if (!P) return false;
	OutRoot = *P;
	return true;
}

bool ADPA320Cabin::SeatPointWorld(const ABabylonModel* Plane, const FString& Seat, const FString& Point, FVector& OutWorld)
{
	FVector R;
	if (!Plane || !Plane->GetModelRoot() || !SeatPoint(Seat, Point, R)) return false;
	OutWorld = Plane->GetModelRoot()->GetComponentTransform().TransformPosition(R);
	return true;
}

void ADPA320Cabin::SeatNumbers(TArray<FString>& Out)
{
	ReadCabinIK();
	GCabinIKSeats.GetKeys(Out);
	// (passenger seats only: the pilots' seats "CPT" / "FO" are in the same file for the flight crew, PaxCrew.cpp)
	Out.RemoveAll([](const FString& Sn) { return Sn.IsEmpty() || !FChar::IsDigit(Sn[0]); });
}
