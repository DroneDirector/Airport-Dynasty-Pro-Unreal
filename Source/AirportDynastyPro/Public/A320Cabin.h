// The A320's cabin (2026-11-30, Art/A320/Cabin/a320cabin.glb from Tools/make_a320_cabin.py and Data/a320-cabin.json):
// its own model "A320Cabin" (instanced, Nanite), built in the aircraft's own frame, so it drops in at the aircraft's
// origin. Only aircraft whose real type is the A320 get one (2026-11-30: every type still uses the "A320" model, so the
// callers fit it by type - FitIf - in the parked, traffic and hangar-tow spots; Place no longer does);
// the aircraft's old FlightGear lining (part CabinShellFG) is hidden while the cabin shows.
// The seats' IK points by seat number ("12A", A-C left window to aisle, D-F aisle to right window) come from
// Data/a320-cabin-ik.json: AisleStand, Step, Hips, Back, Head, HandL, HandR, FootL, FootR, Buckle, TrayLatch.
#pragma once

#include "CoreMinimal.h"

class ABabylonModel;

namespace ADPA320Cabin
{
	/** Puts the cabin into a placed A320 (attached at its origin, follows it) and hides its CabinShellFG. Null when the
	 *  cabin model is not imported (the shell then stays). */
	AIRPORTDYNASTYPRO_API ABabylonModel* Fit(ABabylonModel* Plane);
	/** True for the real A320 types ("A320", "A20N"; any case). */
	AIRPORTDYNASTYPRO_API bool IsA320(const FString& TypeId);
	/** Fit, only when TypeId is an A320 (the callers of Place("A320") with the aircraft's real type). */
	AIRPORTDYNASTYPRO_API ABabylonModel* FitIf(ABabylonModel* Plane, const FString& TypeId);
	/** A seat's IK point in the A320 model's root space (cm; Blender (x, y, z) m -> (x, -y, z) * 100, as the parts).
	 *  False when the seat or point is unknown. */
	AIRPORTDYNASTYPRO_API bool SeatPoint(const FString& Seat, const FString& Point, FVector& OutRoot);
	/** The same point in the world, for a placed A320 (or its cabin). */
	AIRPORTDYNASTYPRO_API bool SeatPointWorld(const ABabylonModel* Plane, const FString& Seat, const FString& Point, FVector& OutWorld);
	/** Every passenger seat number in the file ("1A" ... ); the cockpit seats "CPT" / "FO" are left out. */
	AIRPORTDYNASTYPRO_API void SeatNumbers(TArray<FString>& Out);
}
