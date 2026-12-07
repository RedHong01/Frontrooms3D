#pragma once

#include "CoreMinimal.h"
#include "Engine/BlendableInterface.h"
#include "FrontRoomsAmbientToneMaterial.generated.h"

class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UTexture2D;

namespace frontrooms::migration { struct TitleLightGate; }

/** Retains dynamic textures when installing the post-process material on a view. */
UCLASS(NotBlueprintable)
class UFrontRoomsAmbientToneBlendable : public UObject, public IBlendableInterface
{
    GENERATED_BODY()

public:
    void Bind(UMaterialInstanceDynamic& InMaterial);
    void OverrideBlendableSettings(FSceneView& View, float Weight) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Material;
};

namespace FrontRoomsAmbientToneMaterial
{
    enum class ERegion : uint8 { Title, Map, MapRun };

    UMaterialInstanceDynamic* Bind(UPostProcessComponent& Volume, ERegion Region);
    void UpdateTitle(UMaterialInstanceDynamic& Material, const frontrooms::migration::TitleLightGate& Gate, bool bMaskOnly = false);
    void UpdateMap(UMaterialInstanceDynamic& Material, UTexture2D* Cells, FVector2D WorldOriginCm,
        FVector2D WorldCmToCellX, FVector2D WorldCmToCellY);
    void UpdateRun(UMaterialInstanceDynamic& Material, FLinearColor Weights);
    void UpdateProbe(UMaterialInstanceDynamic& Material, FLinearColor Constant,
        FLinearColor Vertical, FLinearColor Quadratic);

#if WITH_EDITOR
    bool Generate();
    bool GenerateRunD9();
#endif
}
