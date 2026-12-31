#include "FrontRoomsRelayAnimation.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"

namespace
{
    struct FRelayAnimationProxy final : FAnimInstanceProxy
    {
        explicit FRelayAnimationProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

        void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
        {
            FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
            Pose = CastChecked<UFrontRoomsRelayAnimation>(Instance)->Pose;
        }

        bool Evaluate(FPoseContext& Output) override
        {
            Output.ResetToRefPose();
            const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
            for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
            {
                const int32 Index = Bones.MakeMeshPoseIndex(Bone).GetInt();
                if (Pose.IsValidIndex(Index)) Output.Pose[Bone] = Pose[Index];
            }
            return true;
        }

        TArray<FTransform> Pose;
    };
}

FAnimInstanceProxy* UFrontRoomsRelayAnimation::CreateAnimInstanceProxy()
{
    return new FRelayAnimationProxy(this);
}
