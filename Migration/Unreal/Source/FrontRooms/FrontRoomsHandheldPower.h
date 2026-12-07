#pragma once

#include "HAL/Platform.h"

class UGameUserSettings;

namespace FrontRoomsHandheldPower
{
    bool SupportsSystemLowPower();
    bool SupportsProMotion();
    int32 ReadPolicy();
    void WritePolicy(int32 Index);
    int32 RequestedFrameRate(const UGameUserSettings* Settings);
    int32 EffectiveFrameRate(const UGameUserSettings* Settings);
}