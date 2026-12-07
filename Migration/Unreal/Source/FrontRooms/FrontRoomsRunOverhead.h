#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunOverhead.hpp"

class AActor;
class USceneComponent;
namespace FrontRoomsRunOverheadLod { struct FState; }

namespace FrontRoomsRunOverhead
{
    bool Mount(AActor& Owner,USceneComponent& MapRoot,const frontrooms::migration::run_rooms::PlainRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts, FrontRoomsRunOverheadLod::FState* ViewLod = nullptr);
#if WITH_EDITOR
    bool GenerateNylon();
    bool BakeLodMaterials();
#endif
}
