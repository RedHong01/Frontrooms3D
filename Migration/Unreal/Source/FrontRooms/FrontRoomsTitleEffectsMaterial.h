#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class UMaterialInterface;

namespace FrontRoomsTitleEffectsMaterial
{
#if WITH_EDITOR
    UMaterialInterface* Bake(const TSharedPtr<FJsonObject>& Record);
    // The title pool's water takes nothing from its record.
    UMaterialInterface* BakeWater();
#endif
}
