#pragma once

#include "Animation/AnimInstance.h"
#include "CoreMinimal.h"
#include "FrontRoomsRelayAnimation.generated.h"

/**
 * The pursuer's animation: the pose its body has worked out, on an ordinary skeletal mesh. Anything the engine can lay
 * over a pose, such as a montage or a physics asset, can be laid over this one.
 */
UCLASS(Transient, NotBlueprintable)
class FRONTROOMS_API UFrontRoomsRelayAnimation final : public UAnimInstance
{
    GENERATED_BODY()

public:
    /** Every bone of the mesh, relative to its parent. */
    TArray<FTransform> Pose;

protected:
    FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
