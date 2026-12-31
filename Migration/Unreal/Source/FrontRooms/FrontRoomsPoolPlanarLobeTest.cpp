#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRouteWater.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/BoxReflectionCaptureComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/MapBuildDataRegistry.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneDepthWithoutWater.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Misc/AutomationTest.h"
#include "RenderingThread.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    constexpr int32 ImageSide = 96;
    const FName CoverageName(TEXT("FRTestsPlanarCoverage"));

    template <class T>
    T* Expr(UMaterial& Material)
    {
        auto* E = NewObject<T>(&Material);
        Material.GetExpressionCollection().AddExpression(E);
        return E;
    }

    void Input(UMaterialExpressionCustom& Expression, const TCHAR* Name, UMaterialExpression& InputExpression)
    {
        auto& Parameter = Expression.Inputs.AddDefaulted_GetRef();
        Parameter.InputName = FName(Name);
        Parameter.Input.Connect(0, &InputExpression);
    }

    UMaterial* ReplacementProof(UMaterial& Base)
    {
        auto* Material = DuplicateObject<UMaterial>(&Base, GetTransientPackage());
        auto* Coverage = Expr<UMaterialExpressionScalarParameter>(*Material);
        Coverage->ParameterName = CoverageName;
        Coverage->DefaultValue = 0.f;
        auto* Planar = Expr<UMaterialExpressionCustom>(*Material);
        Planar->OutputType = CMOT_Float3;
        Input(*Planar, TEXT("C"), *Coverage);
        Input(*Planar, TEXT("View"), *Expr<UMaterialExpressionCameraVectorWS>(*Material));
        Input(*Planar, TEXT("Normal"), *Expr<UMaterialExpressionPixelNormalWS>(*Material));
        Input(*Planar, TEXT("BehindDepth"), *Expr<UMaterialExpressionSceneDepthWithoutWater>(*Material));
        Input(*Planar, TEXT("WaterDepth"), *Expr<UMaterialExpressionPixelDepth>(*Material));
        Planar->Code = TEXT(R"FRSLW(
float v = saturate(dot(normalize(View), normalize(Normal)));
const float ior = 1.333;
float g = sqrt(ior * ior - 1.0 + v * v);
float a = (g - v) / (g + v);
float b = (v * (g + v) - 1.0) / (v * (g - v) + 1.0);
float fresnel = saturate(0.5 * (a * a + b * b));
float shore = saturate((BehindDepth - WaterDepth) * 0.02);
// Independent calibrated red HDR radiance stands in for a sampled mirror texture in this lobe test.
return float3(4.0, 0.0, 0.0) * (fresnel * shore * saturate(C));
)FRSLW");
        auto& Graph = *Material->GetEditorOnlyData();
        // Keep raw Specular fixed: stock SLW derives refraction IOR from it separately from the reflection's derived F0.
        Graph.Metallic.Connect(0, Coverage);
        Graph.EmissiveColor.Connect(0, Planar);
        Material->PostEditChange();
        return Material;
    }

    UMaterial* GreenTransmissionCard()
    {
        auto* Material = NewObject<UMaterial>(GetTransientPackage());
        Material->SetShadingModel(MSM_Unlit);
        auto* Checker = Expr<UMaterialExpressionCustom>(*Material);
        Checker->OutputType = CMOT_Float3;
        Input(*Checker, TEXT("UV"), *Expr<UMaterialExpressionTextureCoordinate>(*Material));
        Checker->Code = TEXT(R"FRGREEN(
float2 v = floor(UV * 12.0);
return float3(0.0, lerp(0.08, 2.0, frac(0.5 * (v.x + v.y)) * 2.0), 0.0);
)FRGREEN");
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Checker);
        Material->PostEditChange();
        return Material;
    }

    UBoxReflectionCaptureComponent* InstallBlueProbe(AActor& Owner)
    {
        ULevel* Level = Owner.GetLevel();
        if (!Level || Level->MapBuildData || !Owner.GetWorld()) return nullptr;
        auto* Registry = NewObject<UMapBuildDataRegistry>(Level, NAME_None, RF_Transient);
        Level->MapBuildData = Registry;
        auto* Capture = NewObject<UBoxReflectionCaptureComponent>(&Owner, NAME_None, RF_Transient);
        Capture->ReflectionSourceType = EReflectionSourceType::SpecifiedCubemap;
        Capture->MapBuildDataId = FGuid::NewGuid();
        Capture->SetWorldLocation(FVector(0., 0., 150.));
        Capture->SetWorldScale3D(FVector(450., 450., 165.));
        Capture->BoxTransitionDistance = 1.f;
        constexpr float Blue = 4.f;
        const FFloat16Color BlueTexel(FLinearColor(0.f, 0.f, Blue, 1.f));
        const int32 ProbeSize = UReflectionCaptureComponent::GetReflectionCaptureSize();
        auto& Data = Registry->AllocateReflectionCaptureBuildData(Capture->MapBuildDataId, false);
        Data.CubemapSize = ProbeSize;
        Data.AverageBrightness = FLinearColor(0.f, 0.f, Blue).GetLuminance();
        for (int32 MipSide = ProbeSize; MipSide > 0; MipSide >>= 1)
        {
            const int32 Texels = MipSide * MipSide * 6;
            const int32 Offset = Data.FullHDRCapturedData.AddUninitialized(Texels * static_cast<int32>(sizeof(FFloat16Color)));
            auto* Mip = reinterpret_cast<FFloat16Color*>(Data.FullHDRCapturedData.GetData() + Offset);
            for (int32 N = 0; N < Texels; ++N) Mip[N] = BlueTexel;
        }
        Data.FinalizeLoad();
        Owner.AddInstanceComponent(Capture);
        Capture->RegisterComponent();
        Capture->MarkDirtyForRecaptureOrUpload();
        return Capture;
    }

    UStaticMeshComponent* Plane(AActor& Owner, UStaticMesh& Mesh, UMaterialInterface& Material, double Height)
    {
        auto* Item = NewObject<UStaticMeshComponent>(&Owner);
        Owner.AddInstanceComponent(Item);
        Item->SetStaticMesh(&Mesh);
        Item->SetWorldScale3D(FVector(8., 8., 1.));
        Item->SetWorldLocation(FVector(0., 0., Height));
        Item->SetMaterial(0, &Material);
        Item->RegisterComponent();
        return Item;
    }

    class FLobeReadback final : public IAutomationLatentCommand
    {
    public:
        FLobeReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCamera,
            UBoxReflectionCaptureComponent& InBox, UStaticMeshComponent& InWater, UStaticMeshComponent& InCard,
            UMaterialInstanceDynamic& InReplacement)
            : Test(InTest), World(InWorld), Camera(InCamera), Probe(InBox), Water(InWater), Card(InCard), Replacement(InReplacement)
        {}
        ~FLobeReadback() override
        {
            if (auto* Owner = Probe.GetOwner()) Owner->RemoveInstanceComponent(&Probe);
            Probe.DestroyComponent();
            World.PersistentLevel->ReleaseRenderingResources();
            FlushRenderingCommands();
            World.PersistentLevel->MapBuildData = nullptr;
            World.PersistentLevel->InitializeRenderingResources();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Ready(Water) || !Ready(Card))
            {
                if (World.GetRealTimeSeconds() < 10.) return false;
                Test.AddError(TEXT("The water and transmission checker did not complete their draw states."));
                return true;
            }
            UReflectionCaptureComponent::UpdateReflectionCaptureContents(&World, TEXT("Pool planar replacement proof"));
            Camera.CaptureScene();
            auto* Target = Camera.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(TEXT("A floating-point SLW output image is available"), Target &&
                Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ImageSide * ImageSide))
                return true;
            if (++Warmup < 5) return false;
            Warmup = 0;

            FLinearColor Mean = FLinearColor::Transparent;
            constexpr int32 Pad = 30;
            constexpr int32 Count = FMath::Square(ImageSide - Pad * 2);
            float CheckError = 0.f, CheckContrast = 0.f;
            for (int32 Y = Pad; Y < ImageSide - Pad; ++Y)
            for (int32 X = Pad; X < ImageSide - Pad; ++X)
            {
                const int32 Index = Y * ImageSide + X;
                const auto& Pixel = Pixels[Index];
                Mean += Pixel / static_cast<float>(Count);
                CheckContrast += FMath::Abs(Pixel.G - Pixels[Index - 1].G) / Count;
                if (Phase) CheckError += FMath::Abs(Pixel.G - Control[Index].G) / Count;
            }
            Test.AddInfo(FString::Printf(TEXT("SLW proof stage %d raw RGB %.6f %.6f %.6f, checker contrast %.6f / error %.6f"),
                Phase, Mean.R, Mean.G, Mean.B, CheckContrast, CheckError));
            if (Phase > 0)
                Test.TestTrue(TEXT("Below-water textured green remains visible with the same view and raw Specular IOR"),
                    CheckError < .005f && Mean.G > .015f && CheckContrast > .003f);
            switch (Phase++)
            {
            case 0:
                if (!Test.TestTrue(TEXT("Stock native water has a measurable blue HDR probe and submerged green checker"),
                    Mean.B > .015f && Mean.G > .015f && CheckContrast > .003f)) return true;
                Baseline = Mean;
                Control = MoveTemp(Pixels);
                Water.SetMaterial(0, &Replacement);
                return false;
            case 1:
                Test.TestTrue(TEXT("Zero planar coverage is the stock reflection and water transmission"),
                    FMath::Abs(Mean.B - Baseline.B) < .001f && FMath::Abs(Mean.R - Baseline.R) < .001f);
                Replacement.SetScalarParameterValue(CoverageName, 1.f);
                return false;
            case 2:
                RedPlanar = Mean.R;
                Test.TestTrue(TEXT("Full coverage replaces the blue native lobe with independently red planar radiance"),
                    Mean.R > Baseline.R + .015f && Mean.B < Baseline.B * .025f + .0005f);
                Replacement.SetScalarParameterValue(CoverageName, .5f);
                return false;
            default:
                Test.TestTrue(TEXT("Feather weights the two radiance sources within the derived F0 saturation bound"),
                    FMath::Abs(Mean.B / Baseline.B - .5f) < .035f &&
                    FMath::Abs((Mean.R - Baseline.R) / (RedPlanar - Baseline.R) - .5f) < .025f);
                return true;
            }
        }

    private:
        static bool Ready(const UStaticMeshComponent& Comp)
        {
            return Comp.GetSceneProxy() && !FStaticMeshSceneProxyDesc(&Comp).UsePSOPrecacheFallbackMaterial();
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Camera;
        UBoxReflectionCaptureComponent& Probe;
        UStaticMeshComponent& Water;
        UStaticMeshComponent& Card;
        UMaterialInstanceDynamic& Replacement;
        TArray<FLinearColor> Control;
        FLinearColor Baseline = FLinearColor::Transparent;
        float RedPlanar = 0.f;
        int32 Phase = 0, Warmup = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolPlanarLobeTest, "FrontRooms.Pool.PlanarLobeReplacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolPlanarLobeTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Capturing the water lobe requires rendered pixels."));
        return true;
    }
    using namespace FrontRoomsPoolRouteWater;
    auto* Stock = LoadSurface(EKind::Club);
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Production Scene4 optical water"), Stock) ||
        !TestNotNull(TEXT("Native two-plane water and transmission fixture"), Mesh)) return false;
    auto* Alternative = ReplacementProof(*Stock->GetMaterial());
    auto* CardMaterial = GreenTransmissionCard();
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Stock) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Alternative) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *CardMaterial)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Private SLW proof world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Owner = World->SpawnActor<AActor>();
    auto* Box = InstallBlueProbe(*Owner);
    if (!TestNotNull(TEXT("Stock reflection capture with calibrated blue HDR data"), Box))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }
    // The ripples bend the checker below them. They stand still here, because the stages are compared pixel by pixel.
    auto* Native = UMaterialInstanceDynamic::Create(Stock, Owner);
    Native->SetScalarParameterValue(RippleMotionParameter, 0.f);
    auto* Water = Plane(*Owner, *Mesh, *Native, 0.);
    auto* Card = Plane(*Owner, *Mesh, *CardMaterial, -55.);
    auto* Mid = UMaterialInstanceDynamic::Create(Alternative, Water);
    Mid->SetScalarParameterValue(RippleMotionParameter, 0.f);

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->bCaptureEveryFrame = Capture->bCaptureOnMovement = false;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->ShowFlags.SetLumenReflections(false);
    Capture->SetWorldLocationAndRotation(FVector(-250., 0., 130.), FRotator(-27.47, 0., 0.));
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ImageSide, ImageSide, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FLobeReadback>(*this, *World, *Capture, *Box, *Water, *Card, *Mid));
    return true;
}

#endif
