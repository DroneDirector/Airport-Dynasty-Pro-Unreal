// The Chatterbox test (no game): UnrealEditor-Cmd AirportDynastyPro.uproject -run=ChatterboxTest -nullrhi [-ChatterboxCpuDecoder]
// Loads the engine, says 3 lines to Saved/ChatterboxTest/*.wav and logs the load time and each line's real-time factor.
#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ChatterboxTestCommandlet.generated.h"

UCLASS()
class UChatterboxTestCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};
