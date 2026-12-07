#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

namespace FrontRoomsWindowFoilMeshes
{
    enum class EPart : uint8 { Block, ContactSwitch, Magnet, Terminal, Clip };
    UStaticMesh* Load(EPart Part);

#if WITH_EDITOR
    bool Bake(const FString& CaptureFile);
#endif
}
