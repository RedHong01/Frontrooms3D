#pragma once

#include "FrontRoomsDesktopSettingsRows.h"

/** The CONTROLS tab's LOOK and HAPTICS sections on the desktop. */
namespace FrontRoomsLookSettings
{
    /** The device in hand comes first. Changed runs after every choice, once it is saved. */
    void Append(TSharedRef<FrontRoomsDesktopSettingsRows::FFocus> Focus, FSimpleDelegate Changed, TArray<TSharedRef<SWidget>>& Rows);
}
