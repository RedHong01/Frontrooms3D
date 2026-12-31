#pragma once

#include "Components/StaticMeshComponent.h"
#include "FrontRoomsPlayerBody.generated.h"

// The player's own body, which only reflections show. Without it a window, a polished floor or still water mirrors an empty
// room where the player stands. The mesh, its dark clothes and the pose rules are the original's (FrontRoomsGlassRTBodyProxy):
// one rigid office worker on the player's feet, never drawn for the player's own eye, with no collision.
UCLASS()
class FRONTROOMS_API UFrontRoomsPlayerBody : public UStaticMeshComponent
{
    GENERATED_BODY()

public:
    struct FPose
    {
        FVector Feet = FVector::ZeroVector;
        float Yaw = 0.f;
        float Height = 1.f;
    };

    UFrontRoomsPlayerBody();
    void BeginPlay() override;
    void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

    // Where the body stands under this eye. It follows a drawn camera that leans away from the eye, within limits. Unset while
    // the eye is more than 20 cm below standing: climbing through a window has no honest pose for a rigid body.
    static TOptional<FPose> Pose(FVector Feet, double EyeAboveFeet, FVector CameraOffset, const FQuat& Camera);

private:
    TOptional<FPose> Shown;
};

#if WITH_EDITOR
namespace FrontRoomsPlayerBodyMesh { bool Generate(); }
#endif
