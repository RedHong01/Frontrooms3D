#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWireMeshUv, "FrontRooms.Materials.WireMeshUv",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWireMeshUv::RunTest(const FString&)
{
    constexpr const TCHAR* Path=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_WireMesh.M_Prop_WireMesh");
    auto* Material=LoadObject<UMaterial>(nullptr,Path);
    if (!TestNotNull(TEXT("The original managed wire mesh material was baked"),Material)) return false;

    const UMaterialExpressionTextureSample* Colour=nullptr;
    const UMaterialExpressionTextureSample* Normal=nullptr;
    for (const UMaterialExpression* Expression:Material->GetExpressions())
    {
        const auto* Sample=Cast<UMaterialExpressionTextureSample>(Expression);
        if (!Sample || !Sample->Texture) continue;
        if (Sample->Texture->GetFName()==TEXT("WireMesh_A")) Colour=Sample;
        if (Sample->Texture->GetFName()==TEXT("WireMesh_N")) Normal=Sample;
    }
    if (!TestTrue(TEXT("The original alpha colour and tangent normal are still connected"),Colour && Normal)) return false;

    const auto ReadTransform=[](const UMaterialExpressionTextureSample& Sample, FVector4f& Transform)
    {
        const auto* Add=Cast<UMaterialExpressionAdd>(Sample.Coordinates.Expression);
        if (!Add) return false;
        const auto* Scale=Cast<UMaterialExpressionTextureCoordinate>(Add->A.Expression);
        const auto* Offset=Cast<UMaterialExpressionConstant2Vector>(Add->B.Expression);
        if (!Scale || !Offset || Scale->CoordinateIndex!=0) return false;
        Transform=FVector4f(Scale->UTiling,Scale->VTiling,Offset->R,Offset->G);
        return true;
    };

    FVector4f ColourUv=FVector4f::Zero(),NormalUv=FVector4f::Zero();
    if (!TestTrue(TEXT("Both baked samplers use explicit mesh metre ST"),
        ReadTransform(*Colour,ColourUv) && ReadTransform(*Normal,NormalUv))) return false;

    constexpr float Period=6.5617f;
    const FVector4f SourceUv(Period,Period,0.f,1.f-Period);
    bool bOk=TestTrue(TEXT("Both graph STs match Unity Lit BaseMap including the imported V offset"),
        ColourUv.Equals(SourceUv,1.e-5f) && NormalUv.Equals(ColourUv,1.e-6f));
    bOk &= TestTrue(TEXT("The material keeps the original cutout, 0.5 alpha threshold and linear normal texture"),
        Material->GetBlendMode()==BLEND_Masked && FMath::IsNearlyEqual(Material->GetOpacityMaskClipValue(),.5f) &&
        Normal->Texture->IsNormalMap() && !Normal->Texture->SRGB);
    return bOk;
}

#endif
