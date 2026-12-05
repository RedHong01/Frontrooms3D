#pragma once

#include "CoreMinimal.h"

class ULightComponent;
class UMaterialInterface;

namespace frontrooms::migration { struct TitleLightGate; }

namespace FrontRoomsTitleLightMaterial
{
    UMaterialInterface* Load();
    void Bind(ULightComponent& Light, UMaterialInterface* Source);
    void Update(ULightComponent& Light, const frontrooms::migration::TitleLightGate& Gate);

#if WITH_EDITOR
    bool Generate();
#endif
}
