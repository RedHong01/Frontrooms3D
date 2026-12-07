#pragma once

#include "CoreMinimal.h"

class AActor;
class UDynamicMeshComponent;
class USceneComponent;

namespace FrontRoomsStructuresSP6B4M
{
    struct FParts
    {
        void SetAssetsToday(bool bToday);
        TWeakObjectPtr<UDynamicMeshComponent> NewDraw;
        TWeakObjectPtr<UDynamicMeshComponent> TodayDraw;
    };

    bool Mount(AActor& Owner,USceneComponent& Root,FParts& Parts);
}
