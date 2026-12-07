#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsRunArt
{
    inline constexpr TCHAR EmissionParameter[] = TEXT("FrontRoomsRunEmission");

    inline bool HasEmissionDrive(const FString& Profile)
    {
        return Profile == TEXT("ZL_STRIP_Lens") || Profile == TEXT("ZL_STRIP_Red") || Profile == TEXT("Alarm_LED");
    }

    inline bool HasSP5FixtureDrive(const FString& Profile)
    {
        return Profile == TEXT("ZL_GLOBE_Lens") || Profile == TEXT("ZL_WALLPACK_Lens") || Profile == TEXT("ZL_DOCKARM_Lens");
    }

    inline bool HasFixtureEmissionDrive(const FString& Profile)
    {
        return HasEmissionDrive(Profile) || HasSP5FixtureDrive(Profile);
    }
}
