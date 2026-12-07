#pragma once

#if WITH_EDITOR
#include "Containers/UnrealString.h"

class UMaterial;
class UMaterialExpression;
class UMaterialExpressionCustom;

namespace FrontRoomsPoolAmbientRipples
{
    bool Prepare();
    FString SourceFingerprint();
    UMaterialExpressionCustom* Build(UMaterial& Material, UMaterialExpression& PositionCm,
        UMaterialExpression& RippleClock, UMaterialExpression* Rings = nullptr, bool bPlanarCovariance = false);

    inline UMaterialExpressionCustom* Build(UMaterial& Material, UMaterialExpression& PositionCm,
        UMaterialExpression& RippleClock, UMaterialExpression& Rings)
    {
        return Build(Material, PositionCm, RippleClock, &Rings);
    }
}
#endif
