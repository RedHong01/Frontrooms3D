#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class UMaterial;
class UMaterialExpression;
class UMaterialExpressionCustom;
class UTexture2D;

namespace FrontRoomsPoolTileMaterial
{
    struct FSettings
    {
        bool bEnabled = false;
        FLinearColor Grid{8.f, 8.f, .18f, .004f};
        FLinearColor Joint{3.f, 1.8f, 1.2f, .7f};
        FLinearColor Form{0.f, 0.f, 0.f, 0.f};
        FLinearColor Form2{0.f, .935f, 0.f, 0.f};
        FLinearColor Lot{0.f, .035f, 0.f, 0.f};
        FLinearColor Edge;
        FLinearColor Grout;
        FLinearColor Dirt;
        float Wear = 0.f;
        float Shade = .6f;

        bool UsesFaceMap() const { return Form2.A > .5f; }
    };

    struct FInputs
    {
        UTexture2D& Data;
        UTexture2D& Mask;
        UTexture2D* Normal;
        UTexture2D* Face;
        FLinearColor Glaze;
        FLinearColor TileSpan;
        float Smoothness;
        float Cavity;
        float BumpScale;
        bool bMeshUV;
    };

    namespace Pins
    {
        constexpr int32 Normal = 1;
        constexpr int32 Smoothness = 2;
        constexpr int32 Cavity = 3;
        constexpr int32 LostVariance = 4;
    }

    UMaterialExpressionCustom* Build(UMaterial& Material, const FSettings& Settings,
        const FInputs& Source, UMaterialExpressionCustom& SurfaceUV);

    UMaterialExpressionCustom* FilterRoughness(UMaterial& Material, const FSettings& Settings,
        UMaterialExpressionCustom& Tile, UMaterialExpression& Smoothness, int32 SmoothnessPin,
        UMaterialExpression& WorldNormal, int32 NormalPin);
}
#endif
