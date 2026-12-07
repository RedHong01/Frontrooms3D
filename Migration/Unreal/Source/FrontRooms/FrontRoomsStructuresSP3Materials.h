#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsStructuresSP3Materials
{
    inline constexpr TCHAR WitnessMaterial[]=
        TEXT("/Game/FrontRooms/Structures/SP3/Materials/M_SP3RelayWitness.M_SP3RelayWitness");

#if WITH_EDITOR
    bool BakeEasternWitness();
#endif
}
