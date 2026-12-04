// Owner 2026-12-04 (to-do 404): people never snap back to the neutral pose. One shared pose-snapshot blend for both of our
// body anim instances (UPaxAnimInstance - walking, idle movements, IK; UDriverPoseAnim - every hand-posed action, seats,
// vehicles): when the pose would change in one frame (the body swapped from one instance to the other, the animation
// swapped, a handed pose jumping), the last pose shown is kept and the new one eased in over FPoseEase::Dur seconds.
// Plus the body's yaw: a turn applied in one frame is shown as a smooth turn of the whole body instead.
#pragma once

#include "CoreMinimal.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

struct FPoseEase
{
	static constexpr float Dur = 0.3f;     // seconds the old pose takes to hand over to the new one
	TArray<FTransform> Last;               // the pose shown last frame (local, the mesh's own bone order)
	TArray<FTransform> From;               // the pose being eased away from
	float T = 1.f;                         // seconds since the ease began (>= Dur: none)
	// the body's turn (degrees, about the component's up): shown as YawOff, eased to 0
	float YawFrom = 0.f, YawT = 1.f, YawWas = 0.f; FVector AtWas = FVector::ZeroVector; bool bYawSeen = false;

	float Weight() const { return T >= Dur ? 0.f : 1.f - FMath::SmoothStep(0.f, 1.f, T / Dur); }
	float YawOff() const { return YawT >= Dur ? 0.f : YawFrom * (1.f - FMath::SmoothStep(0.f, 1.f, YawT / Dur)); }

	/** Ease from what was shown last frame (nothing yet: no ease). */
	void StartFromLast() { if (Last.Num()) { From = Last; T = 0.f; } }

	/** Ease from the pose the body has on it now (called as a new anim instance takes the body over, before its first
	 *  evaluation). A body never posed yet (the reference pose: just spawned) gets no ease. */
	void StartFromBody(USkeletalMeshComponent* Body)
	{
		if (!Body || !Body->GetSkeletalMeshAsset()) return;
		const TArrayView<const FTransform> Now = Body->GetBoneSpaceTransformsView();
		const TArray<FTransform>& Ref = Body->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose();
		if (Now.Num() != Ref.Num() || Now.Num() == 0) return;
		int32 Posed = 0;
		for (int32 I = 0; I < Now.Num() && Posed < 6; ++I)
			if (Now[I].GetRotation().AngularDistance(Ref[I].GetRotation()) > FMath::DegreesToRadians(3.f)) ++Posed;
		if (Posed < 6) return;   // (the reference pose: nothing shown yet to ease from)
		From = TArray<FTransform>(Now.GetData(), Now.Num()); T = 0.f;
	}

	/** Hand-over between our instances: the instance letting go of a body keeps the pose it showed (Leave); the next
	 *  one to take the body over (an in-between plain instance or not, within a few frames) eases from it (Take). */
	static void Leave(USkeletalMeshComponent* Body);
	void Take(USkeletalMeshComponent* Body);

	void Tick(float Dt) { if (T < Dur) T += FMath::Max(Dt, 0.f); if (YawT < Dur) YawT += FMath::Max(Dt, 0.f); }

	/** The body's world turn this frame: a jump bigger than a real turn in one frame is shown as a smooth turn instead
	 *  (a jump in place too far to walk - a respawn, a seat - is left alone). */
	void WatchYaw(const USkeletalMeshComponent* Body, float Dt)
	{
		if (!Body) return;
		const float Yaw = Body->GetComponentRotation().Yaw; const FVector At = Body->GetComponentLocation();
		if (bYawSeen && FVector::DistSquared(At, AtWas) < FMath::Square(150.f))
		{
			const float D = FMath::FindDeltaAngleDegrees(YawWas, Yaw);
			if (FMath::Abs(D) > FMath::Max(10.f, 540.f * Dt)) { YawFrom = FMath::Clamp(YawOff() - D, -180.f, 180.f); YawT = 0.f; }
		}
		else YawT = Dur;
		YawWas = Yaw; AtWas = At; bYawSeen = true;
	}

	/** Did the handed pose (mesh order) jump since last frame by more than a body moves in one frame? */
	static bool Jumped(const TArray<FTransform>& Was, const TArray<FTransform>& Now, float Dt)
	{
		if (Was.Num() != Now.Num() || Now.Num() == 0) return Was.Num() > 0 && Now.Num() > 0;
		const float MaxAng = FMath::DegreesToRadians(FMath::Max(15.f, 600.f * Dt)), MaxMove = FMath::Max(8.f, 200.f * Dt);
		for (int32 I = 0; I < Now.Num(); ++I)
			if (Now[I].GetRotation().AngularDistance(Was[I].GetRotation()) > MaxAng || FVector::DistSquared(Now[I].GetTranslation(), Was[I].GetTranslation()) > MaxMove * MaxMove) return true;
		return false;
	}

	/** The yaw onto the root (component space, about up) - before any layer, so the IK goes on top. */
	void ApplyYaw(FCompactPose& Pose) const
	{
		const float Y = YawOff();
		if (FMath::Abs(Y) < 0.05f || Pose.GetNumBones() == 0) return;
		const FQuat Q(FVector::UpVector, FMath::DegreesToRadians(Y));
		FTransform& R = Pose[FCompactPoseBoneIndex(0)];
		R.SetRotation((Q * R.GetRotation()).GetNormalized()); R.SetTranslation(Q.RotateVector(R.GetTranslation()));
	}

	/** Blend the pose from From (eased out) and remember what is shown. */
	void Apply(FCompactPose& Pose)
	{
		const FBoneContainer& BC = Pose.GetBoneContainer();
		const int32 NM = BC.GetReferenceSkeleton().GetNum();
		const float W = Weight();
		if (W > 0.f && From.Num() == NM)
			for (FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
			{
				const int32 M = BC.MakeMeshPoseIndex(I).GetInt();
				if (!From.IsValidIndex(M)) continue;
				FTransform& P = Pose[I]; const FTransform& F = From[M];
				P.SetRotation(FQuat::Slerp(P.GetRotation(), F.GetRotation(), W).GetNormalized());
				P.SetTranslation(FMath::Lerp(P.GetTranslation(), F.GetTranslation(), W));
				P.SetScale3D(FMath::Lerp(P.GetScale3D(), F.GetScale3D(), W));
			}
		else if (W <= 0.f && From.Num()) From.Empty();
		if (Last.Num() != NM) { Last.SetNum(NM); for (int32 M = 0; M < NM; ++M) Last[M] = BC.GetReferenceSkeleton().GetRefBonePose()[M]; }
		for (FCompactPoseBoneIndex I : Pose.ForEachBoneIndex()) { const int32 M = BC.MakeMeshPoseIndex(I).GetInt(); if (Last.IsValidIndex(M)) Last[M] = Pose[I]; }
	}
};
