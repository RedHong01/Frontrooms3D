#include "FrontRoomsPoolRouteWater.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2DArray.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSingleLayerWaterMaterialOutput.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    constexpr int32 PixelsWide = 96;

    class FReadRippleFootprints final : public IAutomationLatentCommand
    {
    public:
        FReadRippleFootprints(FAutomationTestBase& Report, UWorld& Fixture, USceneCaptureComponent2D& View,
            UStaticMeshComponent& Surface)
            : Test(Report), World(Fixture), Capture(View), Mesh(Surface) {}

        ~FReadRippleFootprints() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Mesh.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Mesh).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < 10.) return false;
                Test.AddError(TEXT("Ripple receiver did not get a native raster mesh."));
                return true;
            }
            Capture.OrthoWidth = bFar ? 640.f : 10.f;
            Capture.CaptureScene();
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the native water outputs before lighting and exposure"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == PixelsWide * PixelsWide)) return true;
            if (++Warmup < 5) return false;
            double Roughness = 0., Slope2 = 0.;
            constexpr int32 Border = 12;
            for (int32 Y = Border; Y < PixelsWide - Border; ++Y)
            for (int32 X = Border; X < PixelsWide - Border; ++X)
            {
                const FLinearColor& P = Pixels[Y * PixelsWide + X];
                Slope2 += FMath::Square((P.R - .5) / 4.) + FMath::Square((P.G - .5) / 4.);
                Roughness += P.B;
            }
            const int32 Count = FMath::Square(PixelsWide - 2 * Border);
            Roughness /= Count;
            const double SlopeRMS = FMath::Sqrt(Slope2 / Count);
            Test.AddInfo(FString::Printf(TEXT("Actual saved water at %.3f mm/pixel: resolved normal RMS %.6f, native perceptual roughness %.6f."),
                Capture.OrthoWidth * 10.f / PixelsWide, SlopeRMS, Roughness));
            if (!bFar)
            {
                if (!Test.TestTrue(TEXT("Submillimetre-to-millimetre footprint retains the authored ripple"),
                    SlopeRMS > .01 && SlopeRMS < .09 && Roughness > .105 && Roughness < .18)) return true;
                NearRoughness = Roughness;
                NearSlope = SlopeRMS;
                Warmup = 0;
                bFar = true;
                return false;
            }
            Test.TestTrue(TEXT("The wide footprint suppresses resolved high-frequency normal variation"), SlopeRMS < NearSlope * .72);
            Test.TestTrue(TEXT("Variance lost to filtering broadens the native water reflection"),
                Roughness > NearRoughness + .018 && Roughness < .27);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Mesh;
        bool bFar = false;
        int32 Warmup = 0;
        double NearSlope = 0., NearRoughness = 0.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolRippleFilterTest, "FrontRooms.Pool.RippleFootprintRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolRippleFilterTest::RunTest(const FString&)
{
    using namespace FrontRoomsPoolRouteWater;
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The native ripple readback needs a rendering device."));
        return true;
    }
    const FString Folder(TEXT("/Game/FrontRooms/PoolRoute/Materials/"));
    for (bool bFine : {true, false})
    {
        const FString Name = bFine ? TEXT("T_RouteRippleFine") : TEXT("T_RouteRippleLong");
        auto* Tex = LoadObject<UTexture2DArray>(nullptr, *(Folder + Name + TEXT(".") + Name));
        if (!TestNotNull(*Name, Tex)) return false;
        Tex->BlockOnAnyAsyncBuild();
        const int32 Size = bFine ? 512 : 128;
        const int32 Slices = bFine ? 64 : 128;
        if (!TestTrue(TEXT("The GPU holds the actual signed slope source as a linear BC5 array with separate mip chains"),
            !Tex->IsDefaultTexture() && Tex->GetSizeX() == Size && Tex->GetSizeY() == Size &&
            Tex->GetArraySize() == Slices && Tex->GetNumMips() == (bFine ? 10 : 8) &&
            Tex->GetPlatformData()->PixelFormat == PF_BC5 && !Tex->SRGB)) return false;
        TArray64<uint8> Raw;
        if (!TestTrue(TEXT("Load original per-slice bytes"), Tex->Source.GetMipData(Raw, 0))) return false;
        const FColor Sample = reinterpret_cast<const FColor*>(Raw.GetData())[(17 * Size + 47) * Size + 31];
        if (!TestTrue(TEXT("Frame 17 has its exact Unity order, orientation and two source slopes"),
            Sample.R == (bFine ? 99 : 119) && Sample.G == (bFine ? 139 : 113))) return false;
    }
    const FString LutName(TEXT("T_RouteRippleFootprint"));
    auto* Lut = LoadObject<UTexture2D>(nullptr, *(Folder + LutName + TEXT(".") + LutName));
    TArray64<uint8> Raw;
    if (!TestTrue(TEXT("Open the native half-float 19 x 19 footprint table"),
        Lut && !Lut->SRGB && Lut->Source.GetFormat() == TSF_RGBA16F && Lut->Source.GetSizeX() == 19 &&
        Lut->Source.GetSizeY() == 19 && Lut->Source.GetMipData(Raw, 0))) return false;
    const FLinearColor Values(reinterpret_cast<const FFloat16Color*>(Raw.GetData())[19 + 3]);
    if (!TestTrue(TEXT("Footprint axes and both cascades preserve the four asymmetric source entries"),
        Values.Equals(FLinearColor(.46784f,.31009f,.62948f,.43888f), .0004f))) return false;

    auto* Water = Cast<UMaterial>(LoadSurface(EKind::Level));
    if (!TestNotNull(TEXT("Saved native horizontal water"), Water)) return false;
    const auto& Original = *Water->GetEditorOnlyData();
    if (!TestTrue(TEXT("Gameplay consumes both normal and roughness from the same native ripple evaluation"),
        Original.Normal.Expression && Original.Normal.Expression == Original.Roughness.Expression &&
        Original.Normal.OutputIndex == 0 && Original.Roughness.OutputIndex == 1)) return false;

    // Copy the saved production graph and route both water outputs through the same GBuffer pixel.
    // The one optical pass normally integrates these into reflections and transmission.
    auto* Diagnostic = DuplicateObject<UMaterial>(Water, GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(),
        UMaterial::StaticClass(), TEXT("RippleFootprintProbe")));
    Diagnostic->SetFlags(RF_Transient);
    Diagnostic->ClearFlags(RF_Public | RF_Standalone);
    Diagnostic->SetShadingModel(MSM_DefaultLit);
    TArray<UMaterialExpression*> OpticalOutputs;
    for (UMaterialExpression* Expression : Diagnostic->GetExpressions())
        if (Cast<UMaterialExpressionSingleLayerWaterMaterialOutput>(Expression)) OpticalOutputs.Add(Expression);
    for (auto* Expression : OpticalOutputs) Diagnostic->GetExpressionCollection().RemoveExpression(Expression);
    auto& Data = *Diagnostic->GetEditorOnlyData();
    auto* Pack = NewObject<UMaterialExpressionCustom>(Diagnostic);
    Pack->Material = Diagnostic;
    Pack->Description = TEXT("Read resolved water normal and roughness");
    Pack->OutputType = CMOT_Float3;
    Pack->Inputs.Reset();
    for (const FName Name : {FName(TEXT("N")), FName(TEXT("R"))})
    {
        auto& Input = Pack->Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(Name == TEXT("N") ? 0 : 1, Data.Normal.Expression);
    }
    Pack->Code = TEXT("return float3(.5 + 4 * N.xy, R);");
    Diagnostic->GetExpressionCollection().AddExpression(Pack);
    Data.BaseColor.Connect(0, Pack);
    Diagnostic->PostEditChange();
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Diagnostic)) return false;

    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Water probe plane"), Plane)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Owner = World->SpawnActor<AActor>();
    auto* Surface = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Surface);
    Owner->AddInstanceComponent(Surface);
    Surface->SetStaticMesh(Plane);
    FRingFrame Clock;
    auto* Material = Clock.Bind(*Diagnostic, *Surface);
    Clock.Update({}, {}, .273f);
    Surface->SetMaterial(0, Material);
    Surface->SetWorldScale3D(FVector(12,12,1));
    Surface->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->bUpdateOrthoPlanes = true;
    Capture->bCaptureEveryFrame = Capture->bCaptureOnMovement = false;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->SetWorldLocationAndRotation(FVector(0,0,210), FRotator(-90,0,0));
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(PixelsWide, PixelsWide, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadRippleFootprints>(*this, *World, *Capture, *Surface));
    return true;
}
#endif
