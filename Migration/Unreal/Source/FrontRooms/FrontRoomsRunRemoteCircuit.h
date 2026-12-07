#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunRemoteCircuit.hpp"

class AActor;
class USceneComponent;

namespace FrontRoomsRunRemoteCircuit
{
    inline constexpr TCHAR TileTag[] = TEXT("FrontRooms.Run.RemoteEMT.Tile");
    inline constexpr TCHAR StrapTag[] = TEXT("FrontRooms.Run.RemoteEMT.Strap");
    inline constexpr TCHAR BendTag[] = TEXT("FrontRooms.Run.RemoteEMT.Bend");

    bool Mount(AActor& Owner, USceneComponent& Parent,
        const frontrooms::migration::run_rooms::PlainRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts);
}
