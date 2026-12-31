#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsUnlockShot.hpp"
#include "FrontRoomsUnlockShot.generated.h"

class AFrontRoomsStreamedDoor;
class APawn;
class APlayerController;
class UStaticMeshComponent;
struct FMinimalViewInfo;

/**
 * What the player sees while a key turns: the head dips to the lock, and the key goes in, turns and comes out. The
 * exit's and the reception's components own the rules, the locks on the controls and the clock; this only draws.
 * Without Camera Motion the head stays where it is.
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsUnlockShot final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    using ELock = frontrooms::unlock_shot::Lock;

    /** Copies the look of a key that was just picked up, for the lock it opens. */
    static void Remember(const UWorld* World, ELock Lock, const USceneComponent* Key);
    static void Begin(APlayerController* Player, AFrontRoomsStreamedDoor& Door, ELock Lock, FVector Keyway);
    static void Advance(const UWorld* World, float Seconds);
    /** The rules let go of the shot. Unless it was over, the head comes back at once. */
    static void Finish(const UWorld* World);
    /** The pursuer has found the player, or is about to: a key in the lock gives the controls back. */
    static bool IsThreatened(const AActor* Map);

    /** Leans Viewer's drawn view to the lock and puts the key where the hand has it. */
    static void Apply(const APawn& Viewer, FMinimalViewInfo& View);

    bool IsShown() const { return bShown; }
    /** The key's blank while it is drawn. */
    const UStaticMeshComponent* GetKey() const;

    void Deinitialize() override;

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    struct FLock { FVector At, Into, Cuts; };

    /** The blank, the ring and the tag of each lock's key. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> KeyParts;

    TWeakObjectPtr<const APawn> Viewer;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
    ELock Lock = ELock::Door;
    TOptional<FLock> PulledFrom;
    FVector Keyway = FVector::ZeroVector;
    FVector DipAt = FVector::ZeroVector;
    FVector KeyWas = FVector::ZeroVector;
    float Travel = .5f;
    float Clock = 0.f;
    double ReleasedAt = -1.;
    bool bShown = false;

    void Stop();
    TOptional<FLock> ReadLock();
    void PlaceKey(const FMinimalViewInfo& View, float Released);
};
