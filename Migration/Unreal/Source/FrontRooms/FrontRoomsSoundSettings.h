#pragma once

#include "FrontRoomsDesktopSettingsRows.h"
#include "FrontRoomsFmodRuntime.h"

class UWorld;

/** The SOUND section's volumes: saved in percent, heard as the square of it, so that every step sounds alike. */
namespace FrontRoomsSoundSettings
{
    using FrontRoomsFmodRuntime::EVolume;

    int32 Percent(EVolume Which);
    void Save(EVolume Which, int32 Percent);
    /** Hands the saved volumes to the sound engine. A start of the engine that comes later still takes them. */
    void Load();
    void Append(UWorld& World, TSharedRef<FrontRoomsDesktopSettingsRows::FFocus> Focus, TArray<TSharedRef<SWidget>>& Rows);
}
