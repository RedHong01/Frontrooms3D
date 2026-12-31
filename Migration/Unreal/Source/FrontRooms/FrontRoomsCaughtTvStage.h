#pragma once

#include "../../../UnrealCore/FrontRoomsCaughtTv.hpp"

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "UObject/StrongObjectPtr.h"

class FPreviewScene;
class ULightComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

// The set in its dark room, a real lit scene in a small world of its own, filmed by hand one frame at a time. Its own world, because the
// run's is paused at the catch and gone on the way back, and because no zone's light, fog or grade may reach it.
class FFrontRoomsCaughtTvStage final
{
public:
    using FPlan = frontrooms::migration::caughtTv::Plan;

    // The camera of the last frame in the glass's own axes: metres from the middle of its rim, x to the viewer's right, y up, z out of the glass.
    struct FView
    {
        FVector3f Eye = FVector3f::ZeroVector, Forward = FVector3f::ZeroVector;
        FVector3f Right = FVector3f::ZeroVector, Up = FVector3f::ZeroVector;    // each as long as half the frame is wide and high at one metre
        float FloorBelow = 0.f;                                                 // the middle of the glass over the room's floor
    };

    // What the sets are made of, for loading before they are needed.
    static TArray<FSoftObjectPath> Assets();

    // Null when a kit, a surface or the target is missing: the paper card stands in.
    static TUniquePtr<FFrontRoomsCaughtTvStage> Build(const FPlan& Plan, FIntPoint Frame);
    ~FFrontRoomsCaughtTvStage();

    // The window changed: another target. False when there is none.
    bool Resize(FIntPoint Frame);

    void Shoot(const frontrooms::migration::caughtTv::Framing& Framing, const frontrooms::migration::caughtTv::Lights& Light, float Seconds);

    const FPlan& Plan() const { return Set; }
    const FView& View() const { return Seen; }
    UTextureRenderTarget2D* Picture() const { return Target.Get(); }
    float Aspect() const { return Shape; }

    // Where a point of the glass (-1 to 1, to the viewer's right and up) stands in the frame now, 0 to 1 from its top left corner.
    FVector2D OnScreen(FVector2D Glass, float Swell) const;

private:
    FFrontRoomsCaughtTvStage(const FPlan& Plan);

    bool BuildRoom();
    bool BuildKits();
    void BuildLights();
    void BuildCamera();

    FPlan Set;
    FView Seen;
    FTransform SetToRoom;
    float Shape = 16.f / 9.f;
    TUniquePtr<FPreviewScene> Room;
    TStrongObjectPtr<UTextureRenderTarget2D> Target;
    USceneCaptureComponent2D* Camera = nullptr;                 // these belong to the small world
    TStaticArray<ULightComponent*, 4> Lamps{InPlace, nullptr};  // the screen, the screen on its bezel, the room's lamp, the one behind the set
};
