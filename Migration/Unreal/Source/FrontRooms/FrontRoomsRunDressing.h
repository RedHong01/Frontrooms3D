#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsRunSideLock.h"
#include "../../../UnrealCore/FrontRoomsRunDressing.hpp"

class AActor;
class USceneComponent;

namespace FrontRoomsRunDressing
{
    bool Mount(AActor& Owner, USceneComponent& Parent, const frontrooms::migration::run_rooms::PlainRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts, TArray<FFrontRoomsRunSideLock>& SideLocks);
}
