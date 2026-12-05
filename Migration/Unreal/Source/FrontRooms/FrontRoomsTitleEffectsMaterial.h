#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class UMaterialInterface;

namespace FrontRoomsTitleEffectsMaterial
{
#if WITH_EDITOR
    UMaterialInterface* Bake(const TSharedPtr<FJsonObject>& Record);
#endif
}
