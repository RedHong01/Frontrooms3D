#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsDoorLeakMaterial
{
    inline constexpr TCHAR ObjectPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_LeakCard.M_Door_LeakCard");
    inline constexpr TCHAR ColorParameter[] = TEXT("LeakColor");

#if WITH_EDITOR
    bool Generate();
#endif
}
