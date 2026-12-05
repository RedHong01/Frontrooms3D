#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UTexture2D;

namespace FrontRoomsAirAnalyticMaterial
{
    struct FPasses
    {
        UMaterialInstanceDynamic* Radiance = nullptr;
        UMaterialInstanceDynamic* Composite = nullptr;
        bool IsValid() const { return Radiance && Composite; }
    };

    FPasses Bind(UPostProcessComponent& Volume, bool bWaitForShaders = false);
    void SetGrid(FPasses Passes, const FTransform& ToWorld, UTexture2D& Tone, FIntPoint ToneAnchor, bool bMapTone = true);
    void SetLights(FPasses Passes, UTexture2D& Walls, UTexture2D& Lamps, UTexture2D& CellLamps, FIntPoint LampAnchor);
    void SetTitleGate(FPasses Passes, UTexture2D* TitleGate, UTexture2D& DisabledTexture);

#if WITH_EDITOR
    bool Generate();
#endif
}
