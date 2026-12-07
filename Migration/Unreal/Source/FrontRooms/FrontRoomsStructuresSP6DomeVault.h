#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresSP6DomeVault
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        TWeakObjectPtr<UDynamicMeshComponent> TodayDraw;
        void SetAssetsToday(bool bToday);
        TWeakObjectPtr<UDynamicMeshComponent> SlabContact;
        FString Error;
    };

    // Mount both render-only D4 forms and the single original planar slab contact on the SP6 root.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out);
}
