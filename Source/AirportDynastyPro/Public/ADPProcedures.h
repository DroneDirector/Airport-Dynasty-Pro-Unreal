// The standard arrivals and departures of both parallel runways, both ends (Data/procedures.json): the fixes as data,
// flown as plan-metre routes whose turns are arcs. SimTraffic picks the runway per flight and flies these.
#pragma once

#include "CoreMinimal.h"
#include "Airfield.h"

namespace ADPProcedures
{
	/** The runway Rwy (index into FAirfieldData::Runways; RWY 1 from the old fields when the list is empty). */
	AIRPORTDYNASTYPRO_API FAirfieldData::FRunway Runway(const FAirfieldData& F, int32 Rwy);
	/** Its end in use, by name ("33R"): the one landed on / taken off from (bToX1: from x0 towards x1). */
	AIRPORTDYNASTYPRO_API FString EndName(const FAirfieldData& F, int32 Rwy, bool bToX1);
	/** "three three right" (the end's digits spoken, L/R/C as left/right/centre). */
	AIRPORTDYNASTYPRO_API FString Spoken(const FString& End);
	/** The arrival to runway Rwy, landing towards x1 (bToX1): its points from the first fix to the touchdown (TdAlong metres
	 *  past the threshold, the last point), the height above the field at each (level at the fixes' heights, the glide path
	 *  intercepted from below at the final approach fix, Glide degrees down to the touchdown). False: no data (logged). */
	AIRPORTDYNASTYPRO_API bool Arrival(const FAirfieldData& F, int32 Rwy, bool bToX1, float TdAlong, float GlideDeg, TArray<FVector2f>& Pts, TArray<float>& Alt, FString& Name);
	/** The departure from runway Rwy taking off towards x1: its points from the first fix ahead of the runway to the last. */
	AIRPORTDYNASTYPRO_API bool Departure(const FAirfieldData& F, int32 Rwy, bool bToX1, TArray<FVector2f>& Pts, FString& Name);
	/** Metres along a route. */
	AIRPORTDYNASTYPRO_API float Length(const TArray<FVector2f>& Pts);
}
