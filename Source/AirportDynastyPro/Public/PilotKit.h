#pragma once
// The pilots' uniform add-ons (owner 12-03): epaulettes with shoulder loop + button (captain 4 gold bars, first officer
// 3), clip-on black tie with tie bar, collar closure under the knot, gold wings, name badge and crew ID card. Each is its
// own static mesh (Art/PilotUniform/make_pilot_uniform.py, shaped to that pilot's shirt) put on the body's bone at run
// time from Content/Data/pilot-uniform.json (Tools/pilot_uniform_unreal.py writes it), so a change to a part needs no
// MetaHuman rebuild. The shirt and black trousers are the outfit itself (/Game/Outfits/PilotOutfit).
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PilotKit.generated.h"

class USkeletalMeshComponent;

UCLASS()
class AIRPORTDYNASTYPRO_API UADPPilotKit : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Puts this built pilot's uniform parts on their body (Name = MH_0xx_pilot); returns how many are on. Once per actor. */
	static int32 Wear(AActor* A, USkeletalMeshComponent* Body, const FString& Name);

	/** The pilot's own name on their name badge (engraved gold letters on the black enamel face), the name the player sees
	 *  for them: a hired person's staff name, otherwise the first name they give when you talk to them. Again = renamed. */
	static void ShowName(AActor* A, const FString& Who);

	/** The same for a placed built person (the headless check: Tools/pilot_uniform_unreal.py). */
	UFUNCTION(BlueprintCallable, Category = "ADP")
	static int32 WearOn(AActor* Person);

	/** "captain" or "first_officer" for a built pilot, empty if none. */
	static FString Rank(const FString& Name);
	/** Fit for sunglasses (worn only outside walking; no sunglasses model exists yet). */
	static bool SunglassesFit(const FString& Name);
};
