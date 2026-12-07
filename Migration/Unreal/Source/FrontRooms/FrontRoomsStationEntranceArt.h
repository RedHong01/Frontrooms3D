#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStationDoorRattle.hpp"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsStationEntranceArt
{
    struct FLockedLeaf
    {
        TWeakObjectPtr<USceneComponent> Frame;
        TWeakObjectPtr<USceneComponent> LockPoint;
        FVector Center = FVector::ZeroVector;
        FVector HalfExtent = FVector::ZeroVector;
    };

    class FState
    {
    public:
        bool Mount(AActor& Owner, USceneComponent& Root, FVector DoorLine,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned);
        void ReturnToDataWall();
        void RefreshBusinessHours(FStringView Language);
        void SelectDetail(FVector Eye, double VerticalFovDegrees);
        bool StartLockedRattle(int32 LeafIndex, FVector From);
        void TickLockedRattles(float DeltaSeconds);
        bool IsLockedRattling(int32 LeafIndex) const;
        bool IsMounted() const { return StartPlate.IsValid() && DataPlate.IsValid(); }
        TConstArrayView<FLockedLeaf> GetLockedLeaves() const { return LockedLeaves; }

    private:
        struct FLevel
        {
            double Height = 0.;
            TArray<TWeakObjectPtr<UStaticMeshComponent>> Draws;
        };
        struct FLod
        {
            TWeakObjectPtr<USceneComponent> Root;
            FVector Reference = FVector::ZeroVector;
            double Size = 0.;
            int32 Selected = 0;
            TArray<FLevel> Levels;
        };

        struct FLeafRattle
        {
            FTransform Home = FTransform::Identity;
            frontrooms::station_door_rattle::Timeline Timeline;
        };

        TWeakObjectPtr<UStaticMeshComponent> StartPlate;
        TWeakObjectPtr<UStaticMeshComponent> DataPlate;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> DoorDraws;
        TArray<FLod> DoorLods;
        TArray<FLockedLeaf, TInlineAllocator<2>> LockedLeaves;
        FLeafRattle LeafRattles[2];
        bool bReturned = false;
    };
}
