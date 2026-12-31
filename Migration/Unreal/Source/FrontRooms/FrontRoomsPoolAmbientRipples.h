#pragma once

#if WITH_EDITOR
#include "Containers/UnrealString.h"
#include "UObject/NameTypes.h"

class UMaterial;
class UMaterialExpression;
class UMaterialExpressionCustom;

namespace FrontRoomsPoolAmbientRipples
{
    // The output of Build that leaves out the ripples too quick for the eye: for what the water bends, not for what it mirrors.
    inline const FName SlowNormalPin(TEXT("SlowNormal"));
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
