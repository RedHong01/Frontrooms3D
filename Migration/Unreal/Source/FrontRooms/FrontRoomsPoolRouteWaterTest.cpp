#include "FrontRoomsPoolRouteWater.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionSingleLayerWaterMaterialOutput.h"
#include "Misc/AutomationTest.h"

namespace
{
    const TCHAR GrayboxTexture[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/T_RouteWaterGrayboxNormal.T_RouteWaterGrayboxNormal");
    const TCHAR CausticTexture[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/T_RouteWaterCausticNet.T_RouteWaterCausticNet");

    FColor Texel(const TArray64<uint8>& BGRA, int32 X, int32 Y)
    {
        const int64 Index = (Y * 256 + X) * 4;
        return FColor(BGRA[Index + 2], BGRA[Index + 1], BGRA[Index], BGRA[Index + 3]);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolRouteWaterMaterialsTest, "FrontRooms.Pool.RouteWaterMaterials",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolRouteWaterMaterialsTest::RunTest(const FString&)
{
    using namespace FrontRoomsPoolRouteWater;

    struct FExpected { EKind Kind; float GameplayScale; float Opacity; };
    const FExpected Expected[] = {
        {EKind::Level, 4.f, .36f}, {EKind::Club, 1.f, .22f}, {EKind::Dark, 3.f, .36f}
    };
    for (const FExpected& Zone : Expected)
    {
        auto* Optical = Cast<UMaterial>(LoadSurface(Zone.Kind));
        auto* Graybox = Cast<UMaterial>(LoadSurface(Zone.Kind, true));
        if (!TestTrue(TEXT("The route has both native and original translucent materials for each pool zone"),
            Optical && Graybox)) return false;
        TestTrue(TEXT("Horizontal pool water integrates optical depth in the native water pass"),
            Optical->GetShadingModels().HasShadingModel(MSM_SingleLayerWater) && Optical->GetBlendMode() == BLEND_Opaque);
        TestTrue(TEXT("The original thin water sheet is premultiplied and lit"),
            Graybox->GetShadingModels().HasShadingModel(MSM_DefaultLit) && Graybox->GetBlendMode() == BLEND_AlphaComposite);

        const UMaterialExpressionConstant3Vector* Absorption = nullptr;
        for (const UMaterialExpression* Expression : Optical->GetExpressions())
            if (const auto* Water = Cast<UMaterialExpressionSingleLayerWaterMaterialOutput>(Expression))
                Absorption = Cast<UMaterialExpressionConstant3Vector>(Water->AbsorptionCoefficients.Expression);
        TestEqual(TEXT("The unoverridden zone retains its gameplay absorption profile"),
            Look(Zone.Kind).AbsorptionScale, Zone.GameplayScale);
        TestTrue(TEXT("The saved Scene 4 Turquoise graph uses four times the source absorption in every zone"),
            Absorption && FVector3f(Absorption->Constant.R, Absorption->Constant.G, Absorption->Constant.B)
                .Equals(FVector3f(.0116f, .00192f, .00024f), .000001f));
        const auto* Opacity = Cast<UMaterialExpressionConstant>(Graybox->GetEditorOnlyData()->Opacity.Expression);
        TestTrue(TEXT("The saved premultiplied graph uses the original zone opacity"),
            Opacity && Opacity->R == Zone.Opacity);
        float Motion = 0.f;
        TestTrue(TEXT("The optical water material retains a runtime motion control"),
            Optical->GetScalarParameterValue(FMaterialParameterInfo(RippleMotionParameter), Motion) && Motion == 1.f);
    }

    auto* Common = LoadCeilingCaustics(EKind::Level);
    auto* Dark = LoadCeilingCaustics(EKind::Dark);
    if (!TestTrue(TEXT("Club and Level use the common additive net, while Dark uses a distinct brighter variant"),
        Common && Dark && Common != Dark && LoadCeilingCaustics(EKind::Club) == Common)) return false;
    for (auto* Overlay : {Common, Dark})
    {
        float Motion = 0.f;
        TestTrue(TEXT("The ceiling layer is additive, unlit and exposes its clock control"),
            Overlay->GetBlendMode() == BLEND_Additive && Overlay->GetShadingModels().IsUnlit() &&
            Overlay->GetScalarParameterValue(FMaterialParameterInfo(CausticMotionParameter), Motion) && Motion == 1.f);
    }

    const auto* Gutter = Cast<UMaterial>(LoadGutter());
    if (!TestTrue(TEXT("The route gutter installs as an opaque material"), Gutter && Gutter->GetBlendMode() == BLEND_Opaque))
        return false;
    const auto* GutterColor = Cast<UMaterialExpressionConstant3Vector>(Gutter->GetEditorOnlyData()->BaseColor.Expression);
    const auto* GutterRoughness = Cast<UMaterialExpressionConstant>(Gutter->GetEditorOnlyData()->Roughness.Expression);
    TestTrue(TEXT("The gutter graph preserves its dark authored color and smoothness"),
        GutterColor && GutterColor->Constant.Equals(FLinearColor(.10f, .12f, .13f), .000001f) &&
        GutterRoughness && GutterRoughness->R == .8f);

    const auto CheckTexture = [this](const TCHAR* Path, bool bSRGB, FColor Origin, FColor Bright, FColor Cell)
    {
        auto* Texture = LoadObject<UTexture2D>(nullptr, Path);
        TArray64<uint8> Pixels;
        if (TestTrue(TEXT("The baked 256-square procedural input has the source colour-space, wrap and BGRA layout"),
            Texture && Texture->SRGB == bSRGB && Texture->AddressX == TA_Wrap && Texture->AddressY == TA_Wrap &&
            Texture->Source.GetSizeX() == 256 && Texture->Source.GetSizeY() == 256 &&
            Texture->Source.GetFormat() == TSF_BGRA8 && Texture->Source.GetMipData(Pixels, 0) &&
            Pixels.Num() == 256 * 256 * 4))
        {
            TestEqual(TEXT("Pinned source pixel at the texture seam"), Texel(Pixels, 0, 0), Origin);
            TestEqual(TEXT("Pinned source pixel near a caustic edge"), Texel(Pixels, 180, 60), Bright);
            TestEqual(TEXT("Pinned source pixel in the cell interior"), Texel(Pixels, 14, 16), Cell);
        }
    };
    CheckTexture(GrayboxTexture, false, FColor(104, 124, 252), FColor(198, 114, 232), FColor(113, 152, 251));
    CheckTexture(CausticTexture, true, FColor(12, 12, 12), FColor(118, 118, 118), FColor(0, 0, 0));
    TestEqual(TEXT("The authoring offset is 8 mm below the ceiling"), CausticCeilingOffsetCm, .8f);
    return true;
}

#endif
