#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsWalkableStair.hpp"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsWalkableStairLighting.h"
#include "FrontRoomsStairReceptacle.h"

class AActor;
class AFrontRoomsStreamedDoor;
class UBoxComponent;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

struct FFrontRoomsWalkableStairScene
{
    bool Build(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube, const FTransform& Threshold, float FarCeiling, int32 DepartingFloor = 1);
    void Destroy(AActor& Owner);
    void SealUpperExit(AActor& Owner);
    FVector Rebase();
    /** After the change of floor, the far door wall's corridor side takes that floor's paper, ceiling height and lamps. */
    void JoinNextFloor(float CeilingMetres, UMaterialInterface* Paper);
    void HoldFarDoor();
    void OpenFarDoor();
    void CloseFarDoor();
    bool FarDoorLatched() const;
    bool FarDoorPassable() const;
    void SetLampLevel(float Level) { Lighting.SetLevel(Level); }
    AFrontRoomsStreamedDoor* GetFarDoor() const { return FarDoor.Get(); }
    frontrooms::migration::StairPoint ToShell(FVector World) const;
    FVector ToWorld(frontrooms::migration::StairPoint Local) const;

private:
    TWeakObjectPtr<USceneComponent> Shell;
    TWeakObjectPtr<UBoxComponent> ReentryBlocker;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> FarDoor;
    TWeakObjectPtr<UStaticMeshComponent> UpperSealedLeaf;
    TWeakObjectPtr<UStaticMeshComponent> UpperExitPlate;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> CorridorSide;
    FFrontRoomsExitEnvironment PortArt;
    FFrontRoomsWalkableStairLighting Lighting;
    FFrontRoomsStairReceptacle Receptacle;
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
};
