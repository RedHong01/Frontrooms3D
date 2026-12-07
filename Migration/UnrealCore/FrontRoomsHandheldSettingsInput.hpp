#pragma once

namespace frontrooms::migration::handheldSettingsInput
{
    inline constexpr double TapSlop = 8.0;

    constexpr bool ShadeTapKept(bool outsideSheet, double deltaX, double deltaY)
    {
        return outsideSheet && deltaX * deltaX + deltaY * deltaY <= 4.0 * TapSlop * TapSlop;
    }
}
