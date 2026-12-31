#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

namespace FrontRoomsTitleDoor { class FCatalog; }
namespace FrontRoomsTitleVignetteArt { class FCatalog; }

/**
 * Assets that are in memory before the game asks for them.
 * One that is read from disk in the middle of a walk holds up the whole game until it has arrived.
 * The functions that load ahead return at once. What has arrived stays in memory until the game ends.
 */
namespace FrontRoomsRoomAssets
{
    void LoadAhead(TConstArrayView<FSoftObjectPath> Kits);

    /** The same for office kits: also their lower detail levels and the surfaces that fade between the levels. */
    void LoadOfficeAhead(TConstArrayView<FSoftObjectPath> Kits);

    /** Sockets and switches, renovated rooms, and what the next floor puts up at once: its stair or lobby and its EXIT. */
    void LoadBuildingAhead();

    /** Everything a door can turn into under the pursuer's blows. */
    void LoadBrokenDoorsAhead();

    /** Reads the catalogs of the title in the background, while the player still looks at the card of being caught. */
    void ReadTitleAhead();

    /** What ReadTitleAhead has read. Empty when it was not asked for, when it failed, and the second time. */
    TSharedPtr<FrontRoomsTitleDoor::FCatalog> TakeTitleDoors();
    TSharedPtr<FrontRoomsTitleVignetteArt::FCatalog> TakeTitleRooms();

    /** Keeps everything that is loaded now through a change of map. A retry opens the same map and needs it all again. */
    void KeepForRetry();
}
