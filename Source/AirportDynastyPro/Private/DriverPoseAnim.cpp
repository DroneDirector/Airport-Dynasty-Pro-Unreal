// Your MetaHuman's own body posed by hand (DriverPoseAnim.h).
#include "DriverPoseAnim.h"
#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"

void FDriverPoseProxy::PreUpdate(UAnimInstance* In, float Dt)
{
	FAnimInstanceProxy::PreUpdate(In, Dt);
	Ease.Tick(Dt);
	Look.Update(In->GetSkelMeshComponent(), Dt, true);
	// (a handed pose that jumps further than a body moves in one frame - an action begun or ended at once: eased, PoseEase.h)
	if (const UDriverPoseAnim* A = Cast<UDriverPoseAnim>(In)) { if (FPoseEase::Jumped(Local, A->Local, Dt)) Ease.StartFromLast(); Local = A->Local; }
}

bool FDriverPoseProxy::Evaluate(FPoseContext& Output)
{
	const FBoneContainer& BC = Output.Pose.GetBoneContainer();
	for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
	{
		const int32 M = BC.MakeMeshPoseIndex(I).GetInt();
		Output.Pose[I] = Local.IsValidIndex(M) ? Local[M] : BC.GetRefPoseTransform(I);
	}
	Ease.Apply(Output.Pose);
	Look.Apply(Output.Pose);
	return true;
}

void UDriverPoseAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	GetProxyOnGameThread<FDriverPoseProxy>().Ease.Take(GetSkelMeshComponent());   // (ease from the pose the body had)
}

void UDriverPoseAnim::NativeUninitializeAnimation()
{
	FPoseEase::Leave(GetSkelMeshComponent());
	Super::NativeUninitializeAnimation();
}
