#pragma once

class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UTextureCube;

namespace FrontRoomsAuthoredReflection
{
    UMaterialInstanceDynamic* Bind(UPostProcessComponent& Volume,UTextureCube& Environment,float LinearGain);
    void Update(UMaterialInstanceDynamic& Material,UTextureCube& Environment,float LinearGain);

#if WITH_EDITOR
    bool Generate(UTextureCube& Fallback);
#endif
}
