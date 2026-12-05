#pragma once

#include "CoreMinimal.h"

class USpotLightComponent;

namespace FrontRoomsStationTvLightMaterial
{
    void Bind(USpotLightComponent& Light);

#if WITH_EDITOR
    bool Generate();
#endif
}
