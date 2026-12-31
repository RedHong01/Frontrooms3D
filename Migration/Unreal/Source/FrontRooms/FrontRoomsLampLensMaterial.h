#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Materials/Material.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#endif

namespace FrontRoomsLampLens
{
    constexpr int32 ColorChannels = 3;

    // FrontRooms uses ShaderLab HDR Color property blocks in a linear project. Convert the
    // completed authored drive, after temperaments, tints and the minimum off glow are applied.
    inline FLinearColor LinearPropertyBlockEmission(FLinearColor Drive)
    {
        const auto Linear = [](float Value)
        {
            if (Value <= .04045f) return Value / 12.92f;
            if (Value < 1.f) return FMath::Pow((Value + .055f) / 1.055f, 2.4f);
            return FMath::Pow(Value, 2.2f);
        };
        return FLinearColor(Linear(Drive.R), Linear(Drive.G), Linear(Drive.B));
    }

#if WITH_EDITOR
    inline bool IsFixtureProfile(const FString& Name)
    {
        // The pool's metre-UV boxes use the original shared lens coating, distinct from the imported L03 optics.
        return Name == TEXT("Troffer_Lens") || Name == TEXT("Troffer_L03_Lens") || Name == TEXT("Troffer_L11_Lens") ||
            Name == TEXT("ZL_PEND_Lens") || Name == TEXT("ZL_WrapLens_R1");
    }

    inline UMaterialExpression* AddEmissiveDrive(UMaterial& Material, const FLinearColor& Default)
    {
        auto* InstanceColor = NewObject<UMaterialExpressionPerInstanceCustomData3Vector>(&Material);
        InstanceColor->Material = &Material;
        InstanceColor->MaterialExpressionEditorX = -1050;
        InstanceColor->MaterialExpressionEditorY = 1340;
        InstanceColor->DataIndex = 0;
        InstanceColor->ConstDefaultValue = Default;
        Material.GetExpressionCollection().AddExpression(InstanceColor);

        auto* Interpolator = NewObject<UMaterialExpressionVertexInterpolator>(&Material);
        Interpolator->Material = &Material;
        Interpolator->MaterialExpressionEditorX = -840;
        Interpolator->MaterialExpressionEditorY = 1340;
        Interpolator->Input.Connect(0, InstanceColor);
        Material.GetExpressionCollection().AddExpression(Interpolator);
        return Interpolator;
    }
#endif
}
