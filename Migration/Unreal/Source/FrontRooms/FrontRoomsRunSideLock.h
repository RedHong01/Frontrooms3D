#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunSideLock.hpp"

class AActor;
class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

struct FFrontRoomsRunSideLock
{
    FFrontRoomsRunSideLock(UStaticMeshComponent& Leaf, USceneComponent& LockPoint, USceneComponent& Knob,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts);

    bool Matches(const UPrimitiveComponent* Hit) const;
    bool Try(double Now);
    bool StepContact(double Now, FVector Feet, FVector Step, bool bPress);
    void Advance(float DeltaSeconds);
    FVector LockWorld() const;

private:
    TWeakObjectPtr<UStaticMeshComponent> Leaf;
    TWeakObjectPtr<USceneComponent> Knob, Lock;
    TWeakObjectPtr<UBoxComponent> Box;
    FTransform LeafHome;
    FQuat KnobHome = FQuat::Identity;
    frontrooms::migration::run_rooms::SideLockContact Contact;
    float Elapsed = -1.f;
};
