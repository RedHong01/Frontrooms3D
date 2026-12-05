#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsOfficeRoomLayout.hpp"
#include "../../../UnrealCore/FrontRoomsOfficeTerminalSetup.hpp"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

struct FFrontRoomsOfficeTerminalGeometry final
{
    UStaticMeshComponent* Monitor = nullptr;
    FTransform StandBox = FTransform::Identity;
    FVector HalfExtents = FVector::ZeroVector;
    int32 StationNode = INDEX_NONE;
};

// The wall-fixture planner consumes these in Unity's furnishing order.
struct FFrontRoomsOfficeFixtureEvent
{
    enum class EKind : uint8 { Obstacle, Desk, PodFeed };
    EKind Kind;
    FBox Box = FBox(ForceInit);
    FVector Position = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;
};

/** Instantiates the original room layout under the streaming chunk's owner. */
FFrontRoomsOfficeTerminalGeometry AddFrontRoomsOfficeDressing(AActor& Owner, USceneComponent& Root, const FVector& ChunkOffset,
    const frontrooms::migration::RoomFurnishingPlan& Room, TArray<TObjectPtr<UStaticMeshComponent>>& Components,
    const frontrooms::migration::OfficeTerminalRoom* TerminalRoom = nullptr,
    TArray<FFrontRoomsOfficeFixtureEvent>* FixtureEvents = nullptr);
