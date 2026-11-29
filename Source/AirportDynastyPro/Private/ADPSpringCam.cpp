// The spring-arm camera (see ADPSpringCam.h).
#include "ADPSpringCam.h"
#include "ADPLog.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "CollisionQueryParams.h"
#include "WorldCollision.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"

namespace ADPSpringCam
{
	double Damp(double Cur, double To, double& V, double Sec, double Dt)
	{
		const double Om = 2.0 / FMath::Max(Sec, 0.01), X = Om * Dt, E = 1.0 / (1.0 + X + 0.48 * X * X + 0.235 * X * X * X);
		const double Ch = Cur - To, Tm = (V + Om * Ch) * Dt;
		V = (V - Om * Tm) * E;
		return To + (Ch + Tm) * E;
	}
	FVector Damp(const FVector& Cur, const FVector& To, FVector& V, double Sec, double Dt)
	{
		return FVector(Damp(Cur.X, To.X, V.X, Sec, Dt), Damp(Cur.Y, To.Y, V.Y, Sec, Dt), Damp(Cur.Z, To.Z, V.Z, Sec, Dt));
	}
	static double DampAngle(double Cur, double To, double& V, double Sec, double Dt)
	{
		return FRotator::NormalizeAxis(Damp(Cur, Cur + FRotator::NormalizeAxis(To - Cur), V, Sec, Dt));
	}
	FBox SizeOf(const AActor* A)
	{
		if (!A) return FBox(ForceInit);
		const FVector Foot = A->GetActorLocation();
		const FBox B = A->GetComponentsBoundingBox(true, true);
		const FVector Ext = B.IsValid ? B.GetExtent() : FVector::ZeroVector;
		if (!B.IsValid || (Ext.Z > 70.0 && Ext.Z < 120.0 && Ext.X < 90.0 && Ext.Y < 90.0)) return FBox(Foot - FVector(38, 38, 0), Foot + FVector(38, 38, 182));   // (a person; a pet or any smaller or bigger thing: its own box)
		return B;
	}
	/** A person (or any walker): their body, capsule or pawn. People walking past are never a wall for the arm (11-29: a
	 *  passer-by between camera and subject pulled the arm in to nothing and let it out again - the "jumping like crazy"). */
	static bool IsPerson(const FHitResult& H)
	{
		const UPrimitiveComponent* C = H.GetComponent(); const AActor* A = H.GetActor();
		return (C && (C->IsA<USkeletalMeshComponent>() || C->IsA<UCapsuleComponent>())) || (A && A->IsA<APawn>());
	}
	/** The first hit that is not a person (up to 6 people passed through). */
	static bool SweepSolid(UWorld* W, FHitResult& H, const FVector& A, const FVector& B, double R, FCollisionQueryParams Q)
	{
		for (int32 k = 0; k < 6; ++k)
		{
			if (!W->SweepSingleByChannel(H, A, B, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(float(R)), Q)) return false;
			if (!IsPerson(H)) return true;
			if (H.GetComponent()) Q.AddIgnoredComponent(H.GetComponent()); if (H.GetActor()) Q.AddIgnoredActor(H.GetActor());
		}
		return false;
	}
	/** The free length along a line from Base (a sphere of R; the whole length when nothing is hit). Starting inside
	 *  something (a sign, a pillar's edge brushing the aim) is retried from 30 cm along, never read as "no room at all". */
	static double Free(UWorld* W, const FVector& Base, const FVector& Dir, double Len, double R, const FCollisionQueryParams& Q)
	{
		if (Len < 1.0) return Len;
		FHitResult H;
		if (!SweepSolid(W, H, Base, Base + Dir * Len, R, Q)) return Len;
		if (!H.bStartPenetrating) return FMath::Max(H.Distance - 2.0, 0.0);
		const double Skip = FMath::Min(30.0, Len * 0.5);
		if (!SweepSolid(W, H, Base + Dir * Skip, Base + Dir * Len, R, Q)) return Len;
		return H.bStartPenetrating ? Len : FMath::Max(Skip + H.Distance - 2.0, 0.0);
	}
	static FVector ArmDir(const FShot& Shot, double Yaw, double& Len)
	{
		const double Hz = Shot.Offset.Size2D();
		const FVector D = FRotator(0.0, Yaw, 0.0).Vector() * Hz + FVector(0, 0, Shot.Offset.Z);
		Len = D.Size();
		return Len > 1.0 ? D / Len : FVector::UpVector;
	}

	bool Step(FState& S, UWorld* W, const AActor* Who, const AActor* Me, const FShot& Shot, float DtIn, FVector& OutAt, FRotator& OutRot)
	{
		if (!W || !Who) return false;
		const double Dt = FMath::Clamp(double(DtIn), 0.0005, 0.1);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ADPSpringCam), false, Me);
		Q.AddIgnoredActor(Who);
		{ TArray<AActor*> On; Who->GetAttachedActors(On, true, true); Q.AddIgnoredActors(On); }   // (riders, attached parts)
		if (AActor* Par = Who->GetAttachParentActor()) Q.AddIgnoredActor(Par);
		const double BaseYaw = Shot.Offset.Size2D() > 1.0 ? Shot.Offset.Rotation().Yaw : S.Yaw;
		static const double Zero[] = { 0.0 };
		const TArrayView<const double> Alts = Shot.Alts.Num() ? TArrayView<const double>(Shot.Alts.GetData(), Shot.Alts.Num()) : TArrayView<const double>(Zero, 1);

		// the subject moved further in one frame than it could: a teleport (the 10,000 ft jump) - a cut
		bool bCut = !S.bLive || S.Who.Get() != Who;
		if (!bCut && FVector::Dist(Shot.AimRaw, S.LastRaw) > 800.0 + S.RawV.Size() * Dt * 4.0)
		{
			ADP_LOG(TEXT("Spring camera: %s moved %.0f m in a frame - a cut"), *Who->GetName(), FVector::Dist(Shot.AimRaw, S.LastRaw) / 100.0);
			bCut = true;
		}
		if (!bCut && S.Lost > 1.0) { ADP_LOG(TEXT("Spring camera: %s out of sight for %.1f s - a cut"), *Who->GetName(), S.Lost); bCut = true; }
		if (bCut)
		{
			S.Who = Who; S.bLive = true; S.Aim = Shot.AimRaw; S.AimV = FVector::ZeroVector; S.RawV = FVector::ZeroVector; S.LastRaw = Shot.AimRaw;
			S.Blocked = S.Lost = S.PrefClear = 0.0; S.SinceSwap = 99.0; S.YawV = S.LenV = S.RYawV = S.RPitchV = 0.0;
			// the first side whose line is free, else the freest
			double Best = -1.0, BestAlt = Alts[0];
			for (const double A : Alts)
			{
				double L = 0.0; const FVector D = ArmDir(Shot, BaseYaw + A, L);
				const double F = Shot.bSweep ? Free(W, S.Aim, D, L, Shot.Radius, Q) : L;
				if (F >= L * 0.95) { BestAlt = A; Best = F; break; }
				if (F > Best) { Best = F; BestAlt = A; }
			}
			S.Alt = BestAlt; S.Yaw = FRotator::NormalizeAxis(BaseYaw + S.Alt);
			double L = 0.0; const FVector D = ArmDir(Shot, S.Yaw, L);
			S.Len = Shot.bSweep ? FMath::Min(Free(W, S.Aim, D, L, Shot.Radius, Q), Free(W, S.Aim, D, L, 6.0, Q)) : L;
		}
		else
		{
			// (1) the aim point: its speed fed forward, so a steady mover is not trailed by the spring
			const FVector V = (Shot.AimRaw - S.LastRaw) / Dt;
			S.RawV = FMath::Lerp(S.RawV, V, FMath::Min(1.0, Dt / 0.3));
			S.Aim = Damp(S.Aim, Shot.AimRaw + S.RawV * Shot.AimSec, S.AimV, Shot.AimSec, Dt);
			S.LastRaw = Shot.AimRaw;
		}
		// the arm's base: the smoothed aim, or - when it cut a corner into something - the free point towards it
		FVector Base = S.Aim;
		if (Shot.bSweep && !bCut)
		{
			FHitResult H;
			if (SweepSolid(W, H, Shot.AimRaw, S.Aim, 8.0, Q)) { Base = H.bStartPenetrating ? Shot.AimRaw : H.Location; S.Aim = Base; S.AimV *= 0.5; }   // (the spring itself held there: no hop back next frame)
		}
		// (2) the side: given up only after it was blocked over 0.6 s; back to the wanted one after it was free 1.5 s
		double L = 0.0, F = 0.0;
		if (!bCut && Shot.bSweep)
		{
			const FVector Dw = ArmDir(Shot, BaseYaw + S.Alt, L);
			F = Free(W, Base, Dw, L, Shot.Radius, Q);
			S.Blocked = F < L * 0.6 ? S.Blocked + Dt : 0.0;
			S.SinceSwap += Dt;
			if (S.Blocked > 0.6 && Alts.Num() > 1 && S.SinceSwap > 2.5)
			{
				TArray<double, TInlineAllocator<8>> Order(Alts.GetData(), Alts.Num());
				const double Cur = S.Alt; Order.Sort([Cur](double A, double B) { const bool Ma = FMath::Abs(A + Cur) < 0.5 && Cur != 0.0, Mb = FMath::Abs(B + Cur) < 0.5 && Cur != 0.0; if (Ma != Mb) return Ma; return FMath::Abs(A - Cur) < FMath::Abs(B - Cur); });   // (owner 11-29: the mirrored side first - away from the wall at the same angle)
				double Best = F, BestAlt = S.Alt;
				for (const double A : Order)
				{
					if (A == S.Alt) continue;
					double La = 0.0; const FVector Da = ArmDir(Shot, BaseYaw + A, La); const double Fa = Free(W, Base, Da, La, Shot.Radius, Q);
					if (Fa >= La * 0.9) { BestAlt = A; break; }
					if (Fa > Best * 1.3) { Best = Fa; BestAlt = A; }
				}
				if (BestAlt != S.Alt) ADP_LOG(TEXT("Spring camera: the side %.0f behind %s was blocked - swinging round to %.0f"), S.Alt, *Who->GetName(), BestAlt);
				if (BestAlt != S.Alt) S.SinceSwap = 0.0;
				S.Alt = BestAlt; S.Blocked = 0.0; S.PrefClear = 0.0;
			}
			if (S.Alt != Alts[0])
			{
				double Lp = 0.0; const FVector Dp = ArmDir(Shot, BaseYaw + Alts[0], Lp);
				S.PrefClear = Free(W, Base, Dp, Lp, Shot.Radius, Q) >= Lp * 0.95 ? S.PrefClear + Dt : 0.0;
				if (S.PrefClear > 1.5 && S.SinceSwap > 2.5) { S.Alt = Alts[0]; S.PrefClear = 0.0; S.SinceSwap = 0.0; }
			}
		}
		if (!bCut)
		{
			// (11-29 watch run: a swing round a blocked side went 55 cm in one long frame - the swing is capped at 40 degrees a second, whatever the frame rate)
			const double Y0 = S.Yaw, Y1 = DampAngle(S.Yaw, BaseYaw + S.Alt, S.YawV, Shot.YawSec, Dt);
			const double Cap = 40.0 * Dt, Dy = FMath::Clamp(FRotator::NormalizeAxis(Y1 - Y0), -Cap, Cap);
			S.Yaw = FRotator::NormalizeAxis(Y0 + Dy); if (FMath::Abs(Dy) >= Cap) S.YawV = FMath::Clamp(S.YawV, -40.0, 40.0);
		}
		// (3) the arm along the smoothed yaw: pulled in before anything (fast), let out slowly; never inside it
		const FVector D = ArmDir(Shot, S.Yaw, L);
		if (!bCut)
		{
			const double Fr = Shot.bSweep ? Free(W, Base, D, L, Shot.Radius, Q) : L;
			{   // (11-29 owner: "is there really any solution?" - the jerks of 24-36 cm came from the arm shrinking 482 -> 259 cm in a
				//  quarter second while the person moved 5 cm. The arm now changes length at most 1.2 m a second in, 0.8 m out, whatever
				//  the frame rate; only the hard probe below may pull in faster, when the camera itself would be inside something)
				const double L0 = S.Len, L1 = Damp(S.Len, Fr, S.LenV, Fr < S.Len ? Shot.InSec : Shot.OutSec, Dt);
				const double Cap = (L1 < L0 ? 120.0 : 80.0) * Dt;
				S.Len = L0 + FMath::Clamp(L1 - L0, -Cap, Cap);
				if (FMath::Abs(L1 - L0) > Cap) S.LenV = FMath::Clamp(S.LenV, -120.0, 80.0);
			}
			// (11-29 log: "jerk 128 cm in 65 ms, aim moved 9 cm" - the old hard probe snapped the arm short the moment a pillar or
			//  a seat crossed the line; now the arm only eases in, and is set hard only when the camera itself would be inside something)
			if (Shot.bSweep)
			{
				FCollisionQueryParams Qo = Q;
				const FVector Cam = Base + D * FMath::Clamp(S.Len, 0.0, L);
				for (int32 k = 0; k < 6; ++k)
				{
					FHitResult Ho;
					if (!W->SweepSingleByChannel(Ho, Cam, Cam + FVector(0, 0, 0.1), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(8.f), Qo) || !Ho.bStartPenetrating) break;
					if (IsPerson(Ho)) { if (Ho.GetComponent()) Qo.AddIgnoredComponent(Ho.GetComponent()); if (Ho.GetActor()) Qo.AddIgnoredActor(Ho.GetActor()); continue; }
					const double Hard = Free(W, Base, D, L, 6.0, Q);
					if (S.Len > Hard) { S.LenV = FMath::Min(S.LenV, 0.0); S.Len = Damp(S.Len, Hard, S.LenV, 0.08, Dt); }   // (11-29 watch run: snapped, it was an 80 cm jump into a face - a quick ease instead)
					break;
				}
			}
			S.Len = FMath::Clamp(S.Len, 0.0, L);
		}
		OutAt = Base + D * S.Len;
		// (4) the rotation: a spring towards the look point
		const FRotator To = (S.Aim + Shot.LookOff - OutAt).Rotation();
		if (bCut) { S.RYaw = To.Yaw; S.RPitch = To.Pitch; }
		else { S.RYaw = DampAngle(S.RYaw, To.Yaw, S.RYawV, Shot.RotSec, Dt); S.RPitch = FMath::Clamp(DampAngle(S.RPitch, To.Pitch, S.RPitchV, Shot.RotSec, Dt), -89.0, 89.0); }
		OutRot = FRotator(S.RPitch, S.RYaw, 0.0);
		// (5) the line of sight to the subject itself
		if (Shot.bSweep)
		{
			FHitResult H;
			bool bHid = false; FCollisionQueryParams Qs = Q;
			for (int32 k = 0; k < 6; ++k)
			{
				if (!W->LineTraceSingleByChannel(H, OutAt, Shot.AimRaw + Shot.LookOff, ECC_Visibility, Qs)) break;
				if (!IsPerson(H)) { bHid = true; break; }
				if (H.GetComponent()) Qs.AddIgnoredComponent(H.GetComponent()); if (H.GetActor()) Qs.AddIgnoredActor(H.GetActor());
			}
			S.Lost = bHid ? S.Lost + Dt : 0.0;
		}
		return bCut;
	}
}
