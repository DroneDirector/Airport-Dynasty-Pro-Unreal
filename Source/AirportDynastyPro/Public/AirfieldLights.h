// Taxiway lights (to-do 40e, owner 2026-11-13 / -16): ICAO Annex 14 - blue elevated edge lights on frangible stems
// along every taxiway's edges (at most 60 m apart on straights, closer on curves), tiny green inset centreline lights
// (30 m on straights, 7.5 m on curves); none on the runway, none where another pavement joins. Our own fittings
// (Art/AirfieldLights), each kind one instanced Nanite list. Lit at night and in fog; dim by day.
// Runway lights (ICAO Annex 14 ch. 5.3) on both runways ("runway" + "runway2" in Data/airfield.json), both ends: edge
// lights 60 m (yellow the last 600 m, red before a displaced threshold), green threshold + red end bars, centreline 15 m
// (red/white from 900 m, red the last 300 m), touchdown-zone barrettes 900 m, a CAT I approach system (900 m of
// barrettes on frangible masts every 30 m, crossbar at 300 m, sequenced flashers) and a 4-box PAPI (3 deg) on the left.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AirfieldLights.generated.h"

struct FAirfieldData;

UCLASS()
class AIRPORTDYNASTYPRO_API AAirfieldLights : public AActor
{
	GENERATED_BODY()
public:
	AAirfieldLights();
	void Place(const FAirfieldData& Field);
	virtual void Tick(float Dt) override;
private:
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Edge;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Centre;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Lenses;
	TArray<float> LensGlow;
	float Level = -1.f;

	// the runway part (AirfieldLights.cpp, region Runway lights)
	struct FRwyEnd { FString Id; float X = 0, Dir = 1, Disp = 0; };
	struct FRwy { FString Id; float X0 = 0, X1 = 0, Y = 0, W = 45; TArray<FRwyEnd> Ends; };
	static TArray<FRwy> ReadRunways(const FAirfieldData& F);
	void PlaceRunways(const TArray<FRwy>& Rwys, const TFunctionRef<bool(const FVector2f&)>& JoinsTaxiway);
	class UInstancedStaticMeshComponent* List(const FString& Mesh, const FString& Name);
	float GroundZ(const FVector2f& P, bool* bHit = nullptr) const;
	UPROPERTY() TMap<FString, TObjectPtr<class UInstancedStaticMeshComponent>> RwyLists;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> PapiRed;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> PapiWhite;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Flash;
	UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Lamps;
	TArray<float> LampBase;
	struct FPapi { FVector At; FVector2f Approach; float Angle = 3.f; int32 Red = INDEX_NONE, White = INDEX_NONE; int8 Shown = -1; };
	TArray<FPapi> Papis;
	struct FFlashRun { int32 First = 0, Num = 0; };   // (instances of Flash, outermost first)
	TArray<FFlashRun> FlashRuns;
	TArray<int32> FlashLit;
	double NextSlow = 0, NextPapi = 0;
	void UpdatePapi();
	void UpdateFlashers();
};
