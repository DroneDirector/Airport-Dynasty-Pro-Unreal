// A hose or cable with a cap on its work per frame. The engine's cable runs one step per 0.01 s of frame time with no
// upper limit, and with collision every step sweeps every point against the world. A slow frame (or 60x game speed)
// meant more steps, a slower next frame, and so on down to 1 fps (2026-11-30: the fuel hoses at the turn-round).
// Here a frame counts for at most 50 ms of hose time: at most 5 steps, whatever happens.
#pragma once
#include "CoreMinimal.h"
#include "CableComponent.h"
#include "ADPCable.generated.h"

UCLASS()
class AIRPORTDYNASTYPRO_API UADPCable : public UCableComponent
{
	GENERATED_BODY()
public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override
	{
		Super::TickComponent(FMath::Min(DeltaTime, 0.05f), TickType, ThisTickFunction);
	}
};
