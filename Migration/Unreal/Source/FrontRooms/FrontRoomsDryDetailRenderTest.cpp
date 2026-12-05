#include "FrontRoomsDrySurfaceDetailShader.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialRenderProxy.h"
#include "MeshBatch.h"
#include "StaticMeshSceneProxy.h"
#include "StaticMeshSceneProxyDesc.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialShaderPrecompileMode.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    constexpr int32 DryProbeSize = 128;
    enum class EProbeFace { Wall, Floor, Ceiling };

    struct FDryProbe
    {
        const TCHAR* Name;
        const TCHAR* Asset;
        EProbeFace Face;
        bool bRoughness = true;
        bool bPackedStains = false;
        FVector2D TargetCm = FVector2D::ZeroVector;
        float WidthCm = 120.f;
    };

    const FDryProbe DryProbes[] = {
        { TEXT("Reception drywall"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_Station_Wall.M_Station_Wall"), EProbeFace::Wall },
        { TEXT("Office drywall"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Wall.M_Office_Wall"), EProbeFace::Wall },
        { TEXT("Stairwell painted block"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_Stair_Block.M_Stair_Block"), EProbeFace::Wall },
        { TEXT("Run B lower block"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockLower.M_RunB_BlockLower"), EProbeFace::Wall },
        { TEXT("Reception VCT"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_Station_Floor.M_Station_Floor"), EProbeFace::Floor },
        // Cell (0,-2) contains a lifted corner at source metres (0,-.6).
        { TEXT("Office carpet tile"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Carpet.M_Office_Carpet"),
            EProbeFace::Floor, false, true, FVector2D(63.5, 3.5), 29.f },
        // The broadloom rolls meet at source metres X = -1.37.
        { TEXT("Level 0 broadloom"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Carpet.M_L0_Carpet"),
            EProbeFace::Floor, true, true, FVector2D(20., -137.), 85.f },
        { TEXT("Level 0 suspended ceiling"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Ceiling.M_L0_Ceiling"),
            EProbeFace::Ceiling, false, true },
        { TEXT("Office suspended ceiling"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Ceiling.M_Office_Ceiling"),
            EProbeFace::Ceiling, false, true }
    };

    bool HasAuthoredStains(UMaterialInterface& Surface)
    {
        const auto* Stains = LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Textures/Office_Stains_W.Office_Stains_W"));
        if (!Stains || Stains->SRGB || Stains->IsNormalMap()) return false;
        for (const UMaterialExpression* Expression : Surface.GetMaterial()->GetExpressions())
        {
            const auto* Detail = Cast<UMaterialExpressionCustom>(Expression);
            if (!Detail) continue;
            const auto* Wear = Detail->Inputs.FindByPredicate([](const FCustomInput& Input)
                { return Input.InputName == TEXT("DryWear"); });
            if (!Wear) continue;
            const auto* Texture = Cast<UMaterialExpressionTextureObject>(Wear->Input.Expression);
            return Texture && Texture->Texture == Stains && !Detail->Inputs.ContainsByPredicate([](const FCustomInput& Input)
                { return Input.InputName == TEXT("DryRelief"); });
        }
        return false;
    }

    // Read native roughness before exposure and other post-processing.
    UMaterial* BuildRoughnessProbe(UObject& Outer)
    {
        auto* Material = NewObject<UMaterial>(&Outer, NAME_None, RF_Transient);
        Material->MaterialDomain = MD_PostProcess;
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendableLocation = BL_SceneColorBeforeDOF;
        auto* Input = NewObject<UMaterialExpressionSceneTexture>(Material);
        Input->Material = Material;
        Input->SceneTextureId = PPI_Roughness;
        Material->GetExpressionCollection().AddExpression(Input);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Input);
        Material->PostEditChange();
        Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        return Material;
    }

    class FReadDryDetail final : public IAutomationLatentCommand
    {
    public:
        FReadDryDetail(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InPatch, UMaterialInterface& InRoughness)
            : Test(InTest), World(InWorld), Capture(InCapture), Patch(InPatch), Roughness(&InRoughness) {}

        ~FReadDryDetail() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (Pass == INDEX_NONE)
            {
                if (!PreparePanel()) return true;
                SetPass(0);
            }
            if (GFrameCounter < ReadyAt) return false;
            if (!Patch.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Patch).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < PsoDeadline)
                {
                    World.Tick(LEVELTICK_All, 1.f / 60.f);
                    return false;
                }
                Test.AddError(TEXT("The dry finish fixture never got its authored raster mesh proxy."));
                return true;
            }
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (Warmup < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (Target)
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++Warmup;
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            if (!CheckSubmittedGeometry()) return true;
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Capture the actual native dry-finish GBuffer"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == DryProbeSize * DryProbeSize))
                return true;

            if (!(Pass & 1))
            {
                Baseline = MoveTemp(Pixels);
            }
            else
            {
                Analyze(Pixels);
            }

            const int32 PassCount = DryProbes[Panel].bRoughness ? 6 : 4;
            if (Pass + 1 < PassCount)
            {
                SetPass(Pass + 1);
                return false;
            }
            if (++Panel == UE_ARRAY_COUNT(DryProbes)) return true;
            Pass = INDEX_NONE;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Patch;
        TStrongObjectPtr<UMaterialInterface> Roughness;
        TStrongObjectPtr<UMaterialInstanceDynamic> Active;
        TStrongObjectPtr<UMaterialInstanceDynamic> BaseOnly;
        TArray<FLinearColor> Baseline;
        int32 Panel = 0;
        int32 Pass = INDEX_NONE;
        uint64 ReadyAt = 0;
        int32 Warmup = 0;
        double PsoDeadline = 0.;

        bool PreparePanel()
        {
            const auto& Probe = DryProbes[Panel];
            auto* Surface = LoadObject<UMaterialInterface>(nullptr, Probe.Asset);
            if (!Test.TestNotNull(Probe.Name, Surface) || !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Surface))
                return false;
            if (Probe.bPackedStains && !Test.TestTrue(TEXT("The material binds the source packed stain atlas with no relief input"),
                HasAuthoredStains(*Surface))) return false;
            Active.Reset(UMaterialInstanceDynamic::Create(Surface, &Patch));
            BaseOnly.Reset(UMaterialInstanceDynamic::Create(Surface, &Patch));
            float Enabled = 0.f;
            const auto Parameter = FrontRoomsDrySurfaceDetail::EnabledParameter;
            if (!Test.TestTrue(TEXT("The production surface enables authored detail by default"),
                Active.IsValid() && BaseOnly.IsValid() && Active->GetScalarParameterValue(FMaterialParameterInfo(Parameter), Enabled)
                && Enabled == 1.f)) return false;
            BaseOnly->SetScalarParameterValue(Parameter, 0.f);
            if (!Test.TestTrue(TEXT("The dry detail control overrides the real layer only"),
                BaseOnly->GetScalarParameterValue(FMaterialParameterInfo(Parameter), Enabled) && Enabled == 0.f))
                return false;


            if (Probe.Face == EProbeFace::Wall)
            {
                Patch.SetWorldLocation(FVector(0., 0., 130.));
                Patch.SetWorldScale3D(FVector(.24, 3., 2.6));
                Capture.SetWorldLocationAndRotation(FVector(-280., 48., 82.), FRotator::ZeroRotator);
                Capture.OrthoWidth = 27.f;
            }
            else
            {
                const bool bCeiling = Probe.Face == EProbeFace::Ceiling;
                Patch.SetWorldLocation(FVector(Probe.TargetCm, bCeiling ? 302. : 0.));
                Patch.SetWorldScale3D(FVector(2.6, 2.6, .24));
                Capture.SetWorldLocationAndRotation(FVector(Probe.TargetCm, bCeiling ? 60. : 280.),
                    FRotator(bCeiling ? 90. : -90., 0., 0.));
                Capture.OrthoWidth = Probe.WidthCm;
            }
            return true;
        }

        bool CheckSubmittedGeometry()
        {
            const auto* Primitive = Patch.GetSceneProxy();
            if (!Test.TestTrue(TEXT("The dry finish probe owns a raster mesh"), Primitive && !Primitive->IsNaniteMesh()))
                return false;
            const auto* Scene = static_cast<const FStaticMeshSceneProxy*>(Primitive);
            const auto* Expected = (Pass & 1 ? Active.Get() : BaseOnly.Get())->GetRenderProxy();
            bool bMatchingBatch = false;
            ENQUEUE_RENDER_COMMAND(FrontRoomsDryDetailRasterBinding)(
                [Scene, Expected, &bMatchingBatch](FRHICommandListImmediate&)
                {
                    FMeshBatch Batch;
                    bMatchingBatch = Scene->GetMeshElement(0, 0, 0, SDPG_World, false, false, Batch)
                        && Batch.MaterialRenderProxy == Expected;
                });
            FlushRenderingCommands();
            return Test.TestTrue(TEXT("The GBuffer probe submits the scoped dry-finish material"), bMatchingBatch);
        }

        void SetPass(int32 Next)
        {
            Pass = Next;
            Patch.SetMaterial(0, Pass & 1 ? Active.Get() : BaseOnly.Get());
            Capture.PostProcessBlendWeight = Pass >= 4 ? 1.f : 0.f;
            Capture.CaptureSource = Pass >= 4 ? ESceneCaptureSource::SCS_FinalColorHDR
                : Pass >= 2 ? ESceneCaptureSource::SCS_Normal : ESceneCaptureSource::SCS_BaseColor;
            Capture.PostProcessSettings.AddBlendable(Roughness.Get(), Pass >= 4 ? 1.f : 0.f);
            Warmup = 0;
            ReadyAt = GFrameCounter + 2;
            PsoDeadline = World.GetRealTimeSeconds() + 5.;
        }

        void Analyze(const TArray<FLinearColor>& Pixels)
        {
            constexpr int32 Border = 16;
            constexpr int32 Size = DryProbeSize - 2 * Border;
            double Difference = 0., BaseGreen = 0.;
            for (int32 Y = Border; Y < DryProbeSize - Border; ++Y)
            for (int32 X = Border; X < DryProbeSize - Border; ++X)
            {
                const int32 Id = Y * DryProbeSize + X;
                const auto& Base = Baseline[Id];
                const auto Change = Pixels[Id] - Base;
                Difference += FMath::Max3(FMath::Abs(Change.R), FMath::Abs(Change.G), FMath::Abs(Change.B));
                BaseGreen += FMath::Abs(Base.G);
            }

            Difference /= Size * Size;
            BaseGreen /= Size * Size;
            const TCHAR* Channel = Pass >= 4 ? TEXT("Roughness") : Pass >= 2 ? TEXT("WorldNormal") : TEXT("BaseColor");
            Test.AddInfo(FString::Printf(TEXT("%s %s native detail mean delta %.7f, reference green %.7f."),
                DryProbes[Panel].Name, Channel, Difference, BaseGreen));
            if (Pass == 1 || Pass == 5)
                Test.TestTrue(TEXT("The test control is a visible authored surface"), BaseGreen > .01);
            Test.TestTrue(*FString::Printf(TEXT("%s changes its actual %s with authored detail enabled"), DryProbes[Panel].Name, Channel),
                Difference > .00035);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDryDetailRenderTest, "FrontRooms.Materials.DryDetailRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDryDetailRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The dry detail comparison reads the real graphics GBuffer."));
        return true;
    }

    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Dry finish fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestTrue(TEXT("Dry finish fixture has native solid geometry"), Cube && Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    auto* Patch = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Patch);
    Patch->SetupAttachment(Root);
    Patch->SetStaticMesh(Cube);
    Patch->RegisterComponent();
    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->bUpdateOrthoPlanes = true;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    // UE's post-process material blendables need a view state even for manual captures.
    Capture->bAlwaysPersistRenderingState = true;
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(DryProbeSize, DryProbeSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadDryDetail>(*this, *World, *Capture, *Patch, *BuildRoughnessProbe(*Capture)));
    bHandedOff = true;
    return true;
}

#endif
