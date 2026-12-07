#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;

namespace FrontRoomsRunStudyEntrance
{
    struct FState
    {
        bool Build(AActor& Owner,USceneComponent& Root,UStaticMesh& Cube,bool bDoor);
        void Select(bool bDoor);
        void Close();
        bool Use(UPrimitiveComponent* Hit);

    private:
        struct FPart
        {
            TWeakObjectPtr<UPrimitiveComponent> Component;
            bool bSolid;
        };
        TArray<FPart> ArchParts,DoorParts;
        TWeakObjectPtr<USceneComponent> Hinge;
        TWeakObjectPtr<UBoxComponent> Leaf;
        bool bDoorActive=false,bOpen=false;
    };
}
