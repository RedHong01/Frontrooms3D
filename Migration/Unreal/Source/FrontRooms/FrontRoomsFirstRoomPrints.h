#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
namespace FrontRoomsFirstRoomPrints
{
    /**
     * New ink for the papers on the first room's counter and for its evacuation plan: <Folder>/<language>/<texture>.png, whole sheets.
     * A language that had no paper of its own gets its texture and its material.
     */
    bool Bake(const FString& Folder);
}
#endif
