#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
namespace frontrooms::migration::run_rooms { struct PlainRoomFrame; struct PlainDressing; }

namespace FrontRoomsRunServiceProps
{
    struct FOptions
    {
        int32 EntranceHinge = 0; // 0 for the current arch, -1 or +1 for a host-provided door hinge.
        bool bP20 = true;
        bool bHandheld = PLATFORM_IOS || PLATFORM_ANDROID;
    };

    bool Mount(AActor& Owner, USceneComponent& Parent,
        const frontrooms::migration::run_rooms::PlainRoomFrame& Frame,
        const frontrooms::migration::run_rooms::PlainDressing& Dressing,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts, FOptions Options = {});

#if WITH_EDITOR
    TOptional<bool> BakeAvailableLodMaterials();
    bool BakeLodMaterials();
#endif
}
