// The spring-arm camera (owner's golden rule, 2026-11-29): every camera that tracks anything moving - people, vehicles,
// aircraft - goes through this one helper, like UE's USpringArmComponent probe:
//  1. the aim point is the subject's own location (never a bobbing bone), low-passed by a critically damped spring with its
//     speed fed forward, so a steady walker or a fast aircraft is not trailed;
//  2. the camera's spot is the aim point plus the wanted offset, its yaw smoothed; a side is only given up after it has been
//     blocked for longer than 0.6 s, and then the arm swings round smoothly - no hop;
//  3. a sphere sweep (ECC_Camera) from the aim point to that spot pulls the camera in along that line, in front of anything
//     in the way (fast in, slow back out), and a thin probe never lets it be inside a wall;
//  4. the rotation is smoothed by a spring too;
//  5. a real cut only on a new subject, a teleport of the subject, or the subject out of sight for over a second.
#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

namespace ADPSpringCam
{
	/** What is wanted this frame. */
	struct FShot
	{
		FVector AimRaw = FVector::ZeroVector;    // the tracked point (the actor's location + a height), world
		FVector Offset = FVector(-400, 0, 80);   // the wanted camera spot minus the aim point
		FVector LookOff = FVector::ZeroVector;   // the point looked at, minus the aim point
		TArray<double, TInlineAllocator<8>> Alts;   // yaw alternatives (degrees from the offset's yaw) tried when blocked; empty: 0 only
		double AimSec = 0.35, YawSec = 0.8, RotSec = 0.18, InSec = 0.1, OutSec = 0.8, Radius = 20.0;
		bool bSweep = true;                      // false high in the air (nothing to sweep into)
	};
	/** Kept from frame to frame (one per camera). */
	struct FState
	{
		TWeakObjectPtr<const AActor> Who; bool bLive = false;
		FVector Aim = FVector::ZeroVector, AimV = FVector::ZeroVector, RawV = FVector::ZeroVector, LastRaw = FVector::ZeroVector;
		double Yaw = 0.0, YawV = 0.0, Alt = 0.0, Len = 0.0, LenV = 0.0, RYaw = 0.0, RYawV = 0.0, RPitch = 0.0, RPitchV = 0.0;
		double Blocked = 0.0, Lost = 0.0, PrefClear = 0.0, SinceSwap = 99.0;
		void Reset() { bLive = false; }
	};
	/** One frame: the camera's place and rotation; true when this frame is a real cut (new subject, teleport, sight lost > 1 s). */
	AIRPORTDYNASTYPRO_API bool Step(FState& S, UWorld* W, const AActor* Who, const AActor* Me, const FShot& Shot, float Dt, FVector& OutAt, FRotator& OutRot);
	/** The actor's size for the arm: its components' box (attached riders included), or a person's 76 x 182 cm. */
	AIRPORTDYNASTYPRO_API FBox SizeOf(const AActor* A);
	/** A critically damped spring (Game Programming Gems 4, 1.10): Cur moves to To in about Sec, V its speed. */
	AIRPORTDYNASTYPRO_API double Damp(double Cur, double To, double& V, double Sec, double Dt);
	AIRPORTDYNASTYPRO_API FVector Damp(const FVector& Cur, const FVector& To, FVector& V, double Sec, double Dt);
}
