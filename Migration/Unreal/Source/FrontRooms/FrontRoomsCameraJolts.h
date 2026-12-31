#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsCameraJolt.hpp"
#include "FrontRoomsCameraJolts.generated.h"

/**
 * The view feels blows, breaks and glass near the player. Only the drawn picture turns, by as much as Camera Motion
 * allows: the player's aim, every rule that asks for the view point and the pursuer keep the still eye.
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsCameraJolts final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** How near a door is felt when it is handled, bumped or latched. */
    static constexpr float DoorRangeCm = 360.f;
    /** How near the pursuer's blows are felt. */
    static constexpr float BlowRangeCm = 800.f;

    /** A shake of up to Degrees that dies away over Seconds, for a player within RangeCm of it. */
    static void Shake(const UWorld* World, FVector At, float RangeCm, float Degrees, float Seconds);
    /** One push of the view, down by Degrees at once. */
    static void Kick(const UWorld* World, FVector At, float RangeCm, float Degrees, float Seconds);

    /** What the picture turns by in this frame. */
    FRotator Read() const;

    void Tick(float DeltaSeconds) override;
    TStatId GetStatId() const override;
    void Deinitialize() override;

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    class FPicture;

    static UFrontRoomsCameraJolts* Near(const UWorld* World, FVector At, float RangeCm);
    void Show();

    frontrooms::camera_jolt::State Jolts;
    frontrooms::camera_jolt::Turn Now;
    TSharedPtr<FPicture, ESPMode::ThreadSafe> Picture;
};
