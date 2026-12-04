// The shared no-snap pose blend's hand-over between anim instances (PoseEase.h).
#include "PoseEase.h"
#include "ADPLog.h"

namespace PoseEaseLeft
{
	struct FLeft { TWeakObjectPtr<USkeletalMeshComponent> Body; TArray<FTransform> Pose; uint64 Frame = 0; };
	TArray<FLeft> GLeft;   // (game thread only: anim instances are initialised and let go of there)
}

void FPoseEase::Leave(USkeletalMeshComponent* Body)
{
	if (!IsInGameThread()) return;
	using namespace PoseEaseLeft;
	GLeft.RemoveAll([](const FLeft& L) { return !L.Body.IsValid() || GFrameCounter - L.Frame > 4; });
	if (!Body || !Body->GetSkeletalMeshAsset()) return;
	const TArrayView<const FTransform> Now = Body->GetBoneSpaceTransformsView();
	if (Now.Num() != Body->GetSkeletalMeshAsset()->GetRefSkeleton().GetNum()) return;
	GLeft.RemoveAll([Body](const FLeft& L) { return L.Body.Get() == Body; });
	FLeft& L = GLeft.AddDefaulted_GetRef(); L.Body = Body; L.Pose = TArray<FTransform>(Now.GetData(), Now.Num()); L.Frame = GFrameCounter;
}

void FPoseEase::Take(USkeletalMeshComponent* Body)
{
	if (!IsInGameThread()) return;
	using namespace PoseEaseLeft;
	if (!Body) return;
	const int32 I = GLeft.IndexOfByPredicate([Body](const FLeft& L) { return L.Body.Get() == Body; });
	if (I != INDEX_NONE)
	{
		const bool bFresh = GFrameCounter - GLeft[I].Frame <= 4 && Body->GetSkeletalMeshAsset() && GLeft[I].Pose.Num() == Body->GetSkeletalMeshAsset()->GetRefSkeleton().GetNum();
		if (bFresh) { From = MoveTemp(GLeft[I].Pose); T = 0.f; }
		GLeft.RemoveAtSwap(I);
		if (bFresh) return;
	}
	StartFromBody(Body);
}
