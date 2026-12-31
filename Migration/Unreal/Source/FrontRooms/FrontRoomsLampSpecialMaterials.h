#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;

namespace FrontRoomsLampSpecialMaterials
{
    enum class EPart : uint8 { PendantGlow, WallBoxGlow, TrofferSoil, SquareSoil };

    UStaticMesh* LoadMesh(EPart Part);
    UMaterialInterface* LoadMaterial(EPart Part);
    int32 FindSlot(const UStaticMesh& Mesh, EPart Part);

    /** Scale the per-instance RGB channels or the standalone MID by its material's authored default RGB. */
    FLinearColor RelativeGlowDrive(EPart Part, FLinearColor FixtureEmission);
    void SetGlowDrive(UMaterialInstanceDynamic& Material, EPart Part, FLinearColor FixtureEmission);
    float GlowWeight(EPart Part, FVector2D ImportedUv);

    constexpr float TrofferSoilCullCm = 1200.f;

#if WITH_EDITOR
    bool Generate();
    bool GenerateSquareSoil();
#endif
}