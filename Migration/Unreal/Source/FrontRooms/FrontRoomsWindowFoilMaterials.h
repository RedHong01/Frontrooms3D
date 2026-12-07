#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

namespace FrontRoomsWindowFoilMaterials
{
    enum class ELeadFinish : uint8 { Pvc, Copper, SlotInk, TapeOnBlock };

    UMaterialInterface* Load(ELeadFinish Finish);

#if WITH_EDITOR
    bool Generate();
    bool GenerateHardware();
#endif
}
