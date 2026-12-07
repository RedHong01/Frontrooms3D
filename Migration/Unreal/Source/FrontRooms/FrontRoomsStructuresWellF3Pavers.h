#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UDynamicMeshComponent;

namespace FrontRoomsStructuresWellF3Pavers
{
    struct FParts
    {
        TWeakObjectPtr<UDynamicMeshComponent> Draw;
        FString Error;
        bool bPhoneTier=false;
        bool bToday=false;
    };

    // Mount the F3 E7 surface on the existing physical district root.
    bool Build(AActor& Owner, USceneComponent& Root, FParts& Out, bool bPhoneTier=false, bool bToday=false);

#if WITH_EDITOR
    bool GenerateTodayMaterial();
#endif
}
