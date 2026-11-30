// How every world sound is heard from where you are (owner, 2026-11-30): fading with distance; every wall between you and
// it muffles it more (one wall muffled, two hardly there, more = gone); another floor is never heard unless there is an
// opening between you (and then still muffled); the muffling eases gradually as you come closer.
// It watches every playing, spatialised sound in the world by itself (looked at twice a second each, the change gliding);
// a sound that should not be heard this way (the terminal's announcements, your own breath) carries the tag "NoEar".
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ADPEar.generated.h"

class UAudioComponent;
class USoundAttenuation;

UCLASS()
class AIRPORTDYNASTYPRO_API UADPEar : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type Kind) const override { return Kind == EWorldType::Game || Kind == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UADPEar, STATGROUP_Tickables); }
	/** The standard fade for a world sound (full within 1.5 m, gone at about 45 m, no built-in occlusion: the ear does it). */
	static USoundAttenuation* WorldAtt();
private:
	struct FHeard { TWeakObjectPtr<UAudioComponent> A; float Next = 0.f, Gain = 1.f, Lp = 20000.f, LpNow = 20000.f; int32 Walls = 0; bool bFloor = false; };
	TArray<FHeard> Heard;
	float FindIn = 0.f, Clock = 0.f;
	void Hear(FHeard& H, const FVector& Ear, const APawn* Me);
};
