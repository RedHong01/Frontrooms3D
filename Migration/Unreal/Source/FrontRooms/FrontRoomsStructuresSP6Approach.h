#pragma once

#include "CoreMinimal.h"

class USceneComponent;

namespace FrontRoomsStructuresSP6Approach
{
    inline constexpr const TCHAR* MapPackage=TEXT("/Game/FrontRooms/UnityMapped/Structures_SP6_TerrainDry");
    bool ValidateSourceMaterials();
    bool Mount(AActor& Owner,USceneComponent& Root);
}