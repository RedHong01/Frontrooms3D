#pragma once

#include "CoreMinimal.h"

class UDynamicMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;

namespace FrontRoomsReadCue
{
    UDynamicMeshComponent* CreateRule(UPrimitiveComponent& Target, const FTransform& PrintFace, UMaterialInterface& Print);
    void DrawRule(UDynamicMeshComponent& Rule, bool bLockedSheet, float Drawn);
}
