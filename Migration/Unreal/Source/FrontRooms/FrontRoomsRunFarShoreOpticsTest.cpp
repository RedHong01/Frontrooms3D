#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunFarShorePresentation.h"

#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFarShoreOpticsAssets,"FrontRooms.RunStudy.FarShore.OpticsAssets",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFarShoreOpticsAssets::RunTest(const FString&)
{
    using namespace FrontRoomsRunFarShore;
    const auto Load=[](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr,*MaterialPath(Name)); };
    auto* Texture=LoadObject<UTexture2D>(nullptr,*MaterialPath(TEXT("T_FarShoreCageCookie")));
    auto* Cookie=Load(TEXT("M_FarShoreCageCookie"));
    auto* Ambient=Load(TEXT("M_FarShoreGapAmbient"));
    if (!TestNotNull(TEXT("The generated linear cage cookie exists"),Texture) ||
        !TestNotNull(TEXT("The generated light-function material exists"),Cookie) ||
        !TestNotNull(TEXT("The generated warm probe material exists"),Ambient)) return false;
    TestTrue(TEXT("Source cookie takes the native light-function and warm probe paths"),
        Cookie->GetMaterial()->MaterialDomain==MD_LightFunction &&
        Ambient->GetMaterial()->MaterialDomain==MD_PostProcess);
    TestTrue(TEXT("Cookie uses linear, resident, clamped, filtered, no-mip data"),
        !Texture->SRGB && Texture->NeverStream && !Texture->CompressionNoAlpha &&
        Texture->Filter==TF_Bilinear && Texture->AddressX==TA_Clamp &&
        Texture->AddressY==TA_Clamp && Texture->MipGenSettings==TMGS_NoMipmaps);
    FImage Mip;
    constexpr int32 Size=Source::CookieSize;
    if (!TestTrue(TEXT("The cooked source recipe retains one original RGBA byte per channel"),
        Texture->Source.GetNumMips()==1 && Texture->Source.GetMipImage(Mip,0) &&
        Mip.Format==ERawImageFormat::BGRA8 && Mip.SizeX==Size && Mip.SizeY==Size && Mip.NumSlices==1)) return false;
    const auto Native=static_cast<const FImage&>(Mip).AsBGRA8();
    const auto Author=Source::CageCookie();
    int32 Differences=0;
    for (int32 Y=0;Y<Size;++Y)
        for (int32 X=0;X<Size;++X)
        {
            const uint8 C=Author[(Size-1-Y)*Size+X];
            Differences+=Native[Y*Size+X]!=FColor(C,C,C,C);
        }
    TestEqual(TEXT("The top-origin UE asset matches all source cage texels"),Differences,0);

    for (const TCHAR* Name : {TEXT("RunB_Floor"),TEXT("RunB_FloorAccent"),TEXT("RunB_FloorLane"),
        TEXT("RunB_BlockLower"),TEXT("RunB_BlockUpper"),TEXT("RunB_Soffit")})
    {
        auto* Fixed=LoadFinish(Name,TEXT("Fixed"));
        auto* Moving=LoadFinish(Name,TEXT("Moving"));
        if (!TestNotNull(FString::Printf(TEXT("%s fixed authored profile"),Name),Fixed) ||
            !TestNotNull(FString::Printf(TEXT("%s carried authored profile"),Name),Moving)) continue;
        float Drive=0.f;
        FLinearColor Datum;
        TestTrue(TEXT("Only the island profile exposes the source tone/dirt scale and both use the world datum"),
            Moving->GetScalarParameterValue(FMaterialParameterInfo(MacroScale),Drive) && Drive==1.f &&
            !Fixed->GetScalarParameterValue(FMaterialParameterInfo(MacroScale),Drive) &&
            Moving->GetVectorParameterValue(FMaterialParameterInfo(ProjectOffset),Datum) &&
            Fixed->GetVectorParameterValue(FMaterialParameterInfo(ProjectOffset),Datum));
    }
    return true;
}
#endif
