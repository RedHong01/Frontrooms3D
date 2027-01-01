#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsFirstRoom.hpp"

class UFrontRoomsOfficeTerminalComponent;

/** Floor 1's first room while its terminal opens the door: what the visitor has done at the guard's desk. */
struct FFrontRoomsFirstRoom
{
    explicit FFrontRoomsFirstRoom(bool bRaiseSignsIn) : Desk(true, bRaiseSignsIn) {}

    frontrooms::migration::first_room::Desk Desk;
    TWeakObjectPtr<UFrontRoomsOfficeTerminalComponent> Terminal;
    int32 ShownPages = 0;
    /** Use was tried on the terminal before the phone was held up to it: the prompt names the phone from then on. */
    bool bAskedForRaise = false;
    /** The launch's first phone comes up on its map by itself, in the frame after it was taken. */
    bool bRaiseToShow = false;
};
