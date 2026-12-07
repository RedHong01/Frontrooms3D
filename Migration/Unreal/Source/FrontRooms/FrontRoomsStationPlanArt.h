#pragma once

#include "Containers/StringView.h"
#include "UObject/SoftObjectPath.h"

class UTexture2D;

namespace FrontRoomsStationPlanArt
{
    enum class ELayer : uint8 { Albedo, Emission };

    FSoftObjectPath EnglishPath(bool bExitLocked, ELayer Layer);
    FSoftObjectPath LocalizedPath(FStringView Locale, bool bExitLocked, ELayer Layer);
    UTexture2D* Load(FStringView Locale, bool bExitLocked, ELayer Layer);
}
