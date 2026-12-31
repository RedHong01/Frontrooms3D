#pragma once

#include "FrontRoomsDesktopSettingsRows.h"

/**
 * The rows for a screen in HDR. They sit under DISPLAY and act at once, and the engine keeps their values. HDR belongs to the
 * screen, so neither a graphics level nor RESET GRAPHICS touches it.
 */
namespace FrontRoomsHdrSettings
{
    /** The peak that the screen itself reports. */
    constexpr int32 AutoPeak = 0;

    /** Whether the screen that the game is on is in HDR now. Windows switches that, not the game. */
    bool IsScreenInHdr();
    /** Whether the game sends HDR now. Without such a screen it does not, but the player's wish stays saved. */
    bool IsOn();
    void SetOn(bool bOn);
    int32 Peak();
    void SetPeak(int32 Nits);
    int32 PaperWhite();
    void SetPaperWhite(int32 Nits);

    void AppendRows(TSharedRef<FrontRoomsDesktopSettingsRows::FFocus> Focus, TArray<TSharedRef<SWidget>>& Rows);

#if WITH_DEV_AUTOMATION_TESTS
    /** What IsScreenInHdr says, whatever the computer has. Without a value, the computer's own answer again. */
    void SetScreenForTest(TOptional<bool> bInHdr);
#endif
}
