#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsWalkableStairLighting.h"
#include "FrontRoomsStairReceptacle.h"

class AActor;
class AFrontRoomsStreamedDoor;
class UBoxComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

struct FFrontRoomsVestibuleScene
{
    bool Build(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube, const FTransform& SouthThreshold, int32 DepartingFloor = 1);
    void JoinNextFloor(AActor& Owner, UStaticMesh& Cube, float CeilingMetres, UMaterialInterface* Paper);
    void Destroy(AActor& Owner);
    void SealSouth();
    void SetLampGain(float Gain);
    AFrontRoomsStreamedDoor* NorthDoor() const;
    FVector NorthThreshold() const;
    float SouthDepth(FVector WorldFeet) const;

private:
    TWeakObjectPtr<USceneComponent> Root;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
    TWeakObjectPtr<UStaticMeshComponent> SouthLeaf;
    TWeakObjectPtr<UStaticMeshComponent> SouthExitPlate;
    TWeakObjectPtr<UBoxComponent> SouthCollision;
    FFrontRoomsExitEnvironment PortArt;
    FFrontRoomsWalkableStairLighting Lighting;
    FFrontRoomsStairReceptacle Receptacle;
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
};
