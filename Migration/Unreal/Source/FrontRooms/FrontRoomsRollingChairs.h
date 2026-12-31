#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FrontRoomsRollingChairs.generated.h"

class AFrontRoomsStreamedDoor;
class UStaticMeshComponent;

/**
 * Task chairs on casters roll when the player, the pursuer's legs, a door's leaf or another chair pushes them, and stop at
 * whatever a body stops at. The rule is Unity's (FrontRoomsCasterChair.hpp), without a physics body. A chair stands where it
 * was put up until something touches it, and stays where it was left while its room is streamed out.
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsRollingChairs final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** A chair that has just been put up. If it had been pushed before its room went, it stands there again. */
    static void Place(UStaticMeshComponent& Chair);

    /**
     * How far a door's leaf gets in this frame from one angle toward another. The chairs in its way get out of it first. Only a
     * leaf that is being shut ever waits on one, and after half a second it rests there (bRests).
     */
    static float LimitLeaf(const AFrontRoomsStreamedDoor& Door, float From, float To, bool bShutting, float Seconds, bool& bRests);

    void Tick(float DeltaSeconds) override;
    TStatId GetStatId() const override;
    void Deinitialize() override;

#if WITH_DEV_AUTOMATION_TESTS
    struct FProof
    {
        FVector VelocityCm = FVector::ZeroVector;
        int32 Pushes = 0, Bumps = 0;
        bool bRolls = false, bSettled = true, bPlayerPasses = false;
    };
    FProof ReadForTest(const UStaticMeshComponent& Chair) const;
#endif

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    struct FFloor;
    FFloor& Floor();
    TSharedPtr<FFloor> Known;
};
