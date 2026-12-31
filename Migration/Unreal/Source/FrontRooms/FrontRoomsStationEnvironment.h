#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsPlacardPhosphor.h"
#include "FrontRoomsStationRoomTrim.h"

class AActor;
class FJsonObject;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class UFrontRoomsStationTvComponent;

namespace frontrooms::migration
{
    struct FloorStationPlan;
}

struct FFrontRoomsStationEnvironmentData
{
    FFrontRoomsModuleCatalog Catalog;
    TSharedPtr<FJsonObject> Art;
    TSharedPtr<FJsonObject> Template;
    TMap<FString, TSharedPtr<FJsonObject>> KitRecords;

    bool bReceptionDoors = false;
    bool bReceptionReadGate = false;
    int32 ReceptionReadMode = 0;
    int32 ReceptionReadRepeat = 0;

    bool bFloorBands = false;
    bool bFloorBandStation = false;
    uint8 FloorBandStrength = 3;

    static FString DefaultPath();
    static FString LowerPath();
    static bool Load(const FString& Path, FFrontRoomsStationEnvironmentData& Data, FString& Error, bool bLowerFloor = false);
};

struct FFrontRoomsStationEnvironment
{
    TArray<TWeakObjectPtr<USceneComponent>> Components;
    FTransform PlacardPose = FTransform::Identity;
    FTransform PlacardAnchor = FTransform::Identity;
    FrontRoomsPlacardPhosphor::FState PlacardGlow;
    FrontRoomsStationRoomTrim::FPhases RoomTrim;
    FTransform FloorKeyPose = FTransform::Identity;
    FVector TakePoint(float FloorZ) const
    {
        FVector Point = FloorKeyPose.GetLocation() + FloorKeyPose.GetRotation().GetForwardVector() * 50.0;
        Point.Z = FloorZ;
        return Point;
    }
    TWeakObjectPtr<UPrimitiveComponent> PlacardTarget;
    TWeakObjectPtr<UPrimitiveComponent> KeyTarget;
    TWeakObjectPtr<USceneComponent> KeyPresentation;
    TWeakObjectPtr<USceneComponent> ChargerPresentation;
    TWeakObjectPtr<UStaticMeshComponent> ChargerCard;
    FString ChargerCardLanguage;
    TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<2>> KeyPlates;
    TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<2>> Annunciators;
    TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<2>> WaitingPrints;
    TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<8>> PaperPrints;
    FString PrintLanguage;
    FString PaperDateStamp;
    TArray<TWeakObjectPtr<USceneComponent>, TInlineAllocator<3>> PaperDateOverlays;
    TWeakObjectPtr<UFrontRoomsStationTvComponent> Television;
    FVector ChargerAimPoint = FVector::ZeroVector;
    int32 AuthoredPropsBuilt = 0;
    int32 PropsOmitted = 0;
    int32 PropsMissing = 0;
};

/** Builds room props and the riser on top of the streamed shell, plus native visibility-query targets.
 *  GlassCell is the room's cell with the gallery's window in its outer wall. */
bool BuildFrontRoomsStationEnvironment(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data,
    FIntPoint StationSouthWestCell, FFrontRoomsStationEnvironment& State, bool bStartWithLiner = false,
    TOptional<FIntPoint> GlassCell = {});

bool BuildFrontRoomsLowerStationEnvironment(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data,
    const frontrooms::migration::FloorStationPlan& Plan, FFrontRoomsStationEnvironment& State);

void RefreshFrontRoomsStationPrints(FFrontRoomsStationEnvironment& State);
void DestroyFrontRoomsStationEnvironment(AActor& Owner, FFrontRoomsStationEnvironment& State);
