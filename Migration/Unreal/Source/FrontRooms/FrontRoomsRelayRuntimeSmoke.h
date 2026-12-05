#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class UWorld;

namespace FrontRoomsRelayRuntimeSmoke
{
    /** Builds a temporary, out-of-the-way collision and acoustics fixture inside the supplied test world. */
    bool Run(UWorld& World, FString& Error);
}
#endif
