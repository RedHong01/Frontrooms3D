#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class UMaterialInterface;
class UMaterial;

namespace FrontRoomsTitleDoorMaterials
{
#if WITH_EDITOR
    void BuildReceptionWiredGlass(UMaterial& Material, const TSharedPtr<FJsonObject>& Profile);
    UMaterialInterface* Bake(const TSharedPtr<FJsonObject>& Record, bool bTwoSidedProbe = false, bool bStationEntrance = false);
#endif
}
