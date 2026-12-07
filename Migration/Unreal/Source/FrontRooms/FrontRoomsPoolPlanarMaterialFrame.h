#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class UMaterialInstanceDynamic;
class UTexture;
class UTexture2D;
#if WITH_EDITOR
class UMaterial;
class UMaterialExpression;
class UMaterialExpressionCustom;
#endif

namespace FrontRoomsPoolPlanarCapture
{
    struct FPublishedPlane;
    struct FWaterSheet;
}

namespace FrontRoomsPoolPlanarMaterial
{
#if WITH_EDITOR
    // Ambient output 2 carries signed covariance in source (east, north) axes.
    void AddWaterGraph(UMaterial& Material, UMaterialExpression& WorldPositionCm,
        UMaterialExpressionCustom& Ambient, UTexture2D& Blank);
#endif

    // Used exclusively by the route's separately baked experimental water instances.
    class FFrame final
    {
    public:
        FFrame();
        ~FFrame();
        bool Bind(UMaterialInstanceDynamic& Material, UTexture& Blank);
        bool Update(TConstArrayView<FrontRoomsPoolPlanarCapture::FPublishedPlane> Planes,
            TConstArrayView<FrontRoomsPoolPlanarCapture::FWaterSheet> Sheets);
        void Reset();

    private:
        TStrongObjectPtr<UTexture2D> Atlas;
        TWeakObjectPtr<UTexture> BlankTexture;
        TArray<TWeakObjectPtr<UMaterialInstanceDynamic>, TInlineAllocator<3>> BoundMaterials;
        bool bPreviouslyActive = false;
    };
}
