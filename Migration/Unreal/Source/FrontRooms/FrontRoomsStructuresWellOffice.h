#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

namespace FrontRoomsStructuresWellOffice
{
    struct FCounts
    {
        int32 East=0;
        int32 South=0;
    };

    bool Build(AActor& Owner,USceneComponent& Root,FCounts& Out);
}
