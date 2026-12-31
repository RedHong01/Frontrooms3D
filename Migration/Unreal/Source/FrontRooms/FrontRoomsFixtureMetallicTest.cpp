#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialShaderPrecompileMode.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshSceneProxyDesc.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    constexpr int32 FrameSize = 224;
    enum EPass : int32 { FlatBase, AuthoredBase, FlatMetal, SourceMetal, AuthoredMetal, FlatDiffuse, AuthoredDiffuse, PassCount };
    struct FFixtureProbe
    {
        const TCHAR* Label;
        const TCHAR* MeshPath;
        const TCHAR* MaterialPath;
        const TCHAR* MaskName;
        FVector View;
        bool bDerivedLens;
    };

    const FFixtureProbe Fixtures[] = {
        {
            TEXT("L03 ceiling troffer housing"),
            TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Housing_L0.Troffer_L03_Housing_L0"),
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_Trim.M_Troffer_Trim"),
            TEXT("Troffer_Trim_S"), FVector(.22, -.30, 1.), false
        },
        {
            TEXT("L11 square lamp housing"),
            TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L11/Troffer_L11_Housing_L0.Troffer_L11_Housing_L0"),
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_Trim.M_Troffer_Trim"),
            TEXT("Troffer_Trim_S"), FVector(.22, -.30, 1.), false
        },
        {
            TEXT("Pool niche driven lens"),
            TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Niche/Models/ZL_NICHE/ZL_NICHE_Lens.ZL_NICHE_Lens"),
            TEXT("/Game/FrontRooms/UnityImported/TitleLenses/M_TitleLens_ZL_NICHE_Lens.M_TitleLens_ZL_NICHE_Lens"),
            TEXT("ZL_NICHE_Lens_S"), FVector(-1., .14, -.09), true
        }
    };

    UMaterial* MakeReadbackMaterial(UObject& Outer, ESceneTextureId Channel)
    {
        auto* Material = NewObject<UMaterial>(&Outer, NAME_None, RF_Transient);
        Material->MaterialDomain = MD_PostProcess;
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendableLocation = BL_SceneColorBeforeDOF;
        auto* Sample = NewObject<UMaterialExpressionSceneTexture>(Material);
        Sample->Material = Material;
        Sample->SceneTextureId = Channel;
        Material->GetExpressionCollection().AddExpression(Sample);

        auto* Read = NewObject<UMaterialExpressionCustom>(Material);
        Read->Material = Material;
        Read->OutputType = CMOT_Float3;
        auto& Input = Read->Inputs.AddDefaulted_GetRef();
        Input.InputName = TEXT("Value");
        Input.Input.Connect(0, Sample);
        // Neutral scalar output keeps the HDR color transform from mixing metallic and diffuse channels.
        // Reserve black so a missing postprocess material cannot be mistaken for zero in the GBuffer.
        Read->Code = Channel == PPI_Metallic
            ? TEXT("return (0.125 + 0.75 * Value.r).xxx;")
            : TEXT("return (0.125 + 0.75 * dot(Value.rgb, float3(.2126, .7152, .0722))).xxx;");
        Material->GetExpressionCollection().AddExpression(Read);
        Read->RebuildOutputs();
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Read);
        Material->PostEditChange();
        Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        return Material;
    }

    class FReadFixtureMetal final : public IAutomationLatentCommand
    {
    public:
        FReadFixtureMetal(FAutomationTestBase& InTest, UWorld& InWorld, UStaticMeshComponent& InMesh,
            USceneCaptureComponent2D& InCapture, UMaterial& InMetal, UMaterial& InDiffuse)
            : Test(InTest), World(InWorld), Mesh(InMesh), Capture(InCapture), MetalReadback(&InMetal), DiffuseReadback(&InDiffuse) {}

        ~FReadFixtureMetal() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (Pass == INDEX_NONE)
            {
                if (!PrepareFixture()) return true;
                SetPass(0);
            }
            if (GFrameCounter < ReadyAt) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Mesh.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Mesh).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < Deadline) return false;
                Test.AddError(TEXT("The imported fixture never received its raster mesh proxy."));
                return true;
            }

            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("Read the fixture's HDR metallic GBuffer target"), Target)) return true;
            Capture.CaptureScene();
            TArray<FColor> Fence;
            Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
            if (++Warmup <= 5)
            {
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the matching fixture's native GBuffer capture"),
                Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == FrameSize * FrameSize)) return true;
            Captures[Pass] = MoveTemp(Pixels);
            if (Pass + 1 < PassCount)
            {
                SetPass(Pass + 1);
                return false;
            }
            Verify();
            if (++Index == UE_ARRAY_COUNT(Fixtures)) return true;
            Pass = INDEX_NONE;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        UStaticMeshComponent& Mesh;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UMaterial> MetalReadback;
        TStrongObjectPtr<UMaterial> DiffuseReadback;
        TStrongObjectPtr<UMaterial> Surface;
        TStrongObjectPtr<UMaterial> FlatControl;
        TStrongObjectPtr<UMaterial> MaskControl;
        TArray<FLinearColor> Captures[PassCount];
        int32 Index = 0;
        int32 Pass = INDEX_NONE;
        int32 MaterialSlot = INDEX_NONE;
        int32 Warmup = 0;
        uint64 ReadyAt = 0;
        double Deadline = 0.;

        bool PrepareFixture()
        {
            const auto& Fixture = Fixtures[Index];
            UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, Fixture.MeshPath);
            Surface.Reset(LoadObject<UMaterial>(nullptr, Fixture.MaterialPath));
            if (!Test.TestTrue(Fixture.Label, Model && Surface.IsValid()) ||
                !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Surface)) return false;
            MaterialSlot = Model->GetStaticMaterials().IndexOfByPredicate([&](const FStaticMaterial& Slot)
            {
                if (!Slot.MaterialInterface) return false;
                const FName Name = Slot.MaterialInterface->GetFName();
                return Fixture.bDerivedLens ? Name == TEXT("M_ZL_NICHE_Lens") : Name == TEXT("M_Troffer_Trim");
            });
            if (!Test.TestTrue(TEXT("The real fixture geometry uses only its originally bound native material slot"),
                Model->GetStaticMaterials().Num() == 1 && MaterialSlot != INDEX_NONE))
                return false;
            if (Fixture.bDerivedLens)
            {
                FLinearColor Drive;
                if (!Test.TestTrue(TEXT("The derived pool lens still exposes its light emission drive"),
                    Surface->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")), Drive)))
                    return false;
            }
            const FName ControlName = MakeUniqueObjectName(&Mesh, UMaterial::StaticClass(), TEXT("FlatMetallicControl"));
            FlatControl.Reset(DuplicateObject<UMaterial>(Surface.Get(), &Mesh, ControlName));
            if (!Test.TestNotNull(TEXT("Identical fixture material with the flat metallic control"), FlatControl.Get()))
                return false;
            FlatControl->ClearFlags(RF_Public | RF_Standalone);
            FlatControl->SetFlags(RF_Transient);
            FlatControl->PreEditChange(nullptr);
            auto& Metal = FlatControl->GetEditorOnlyData()->Metallic;
            Metal = FScalarMaterialInput();
            Metal.UseConstant = true;
            Metal.Constant = 1.f;
            FlatControl->PostEditChange();
            FlatControl->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);

            const FName MaskControlName = MakeUniqueObjectName(&Mesh, UMaterial::StaticClass(), TEXT("FixtureMaskControl"));
            MaskControl.Reset(DuplicateObject<UMaterial>(Surface.Get(), &Mesh, MaskControlName));
            if (!Test.TestNotNull(TEXT("Create a source mask probe on the same native fixture"), MaskControl.Get()))
                return false;
            MaskControl->ClearFlags(RF_Public | RF_Standalone);
            MaskControl->SetFlags(RF_Transient);
            MaskControl->PreEditChange(nullptr);
            UMaterialExpressionTextureSample* Mask = nullptr;
            for (UMaterialExpression* Expression : MaskControl->GetExpressions())
            {
                auto* Sample = Cast<UMaterialExpressionTextureSample>(Expression);
                if (Sample && Sample->Texture && Sample->Texture->GetFName() == Fixture.MaskName)
                {
                    Mask = Sample;
                    break;
                }
            }
            if (!Test.TestTrue(TEXT("The native fixture carries the named source mask as a linear texture"),
                Mask && !Mask->Texture->SRGB)) return false;
            // Render the original B channel through the same GBuffer and camera transform as the production graph.
            auto& SourceMetallic = MaskControl->GetEditorOnlyData()->Metallic;
            SourceMetallic = FScalarMaterialInput();
            SourceMetallic.Connect(3, Mask);
            MaskControl->PostEditChange();
            MaskControl->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);

            Mesh.EmptyOverrideMaterials();
            Mesh.SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Model));
            const FBox Bounds = Model->GetBoundingBox();
            const FVector Direction = Fixture.View.GetSafeNormal();
            const double Width = Bounds.GetSize().GetMax();
            const double Distance = Width + 60.;
            Capture.SetWorldLocationAndRotation(Bounds.GetCenter() - Direction * Distance, Direction.Rotation());
            Capture.FOVAngle = static_cast<float>(FMath::RadiansToDegrees(2. * FMath::Atan(Width * 1.25 / (2. * Distance))));
            return true;
        }

        void SetPass(int32 Next)
        {
            Pass = Next;
            UMaterial* Material = Surface.Get();
            if (Pass == FlatBase || Pass == FlatMetal || Pass == FlatDiffuse)
                Material = FlatControl.Get();
            else if (Pass == SourceMetal)
                Material = MaskControl.Get();
            Mesh.SetMaterial(MaterialSlot, Material);
            Capture.CaptureSource = Pass <= AuthoredBase ? SCS_BaseColor : SCS_FinalColorHDR;
            Capture.PostProcessBlendWeight = Pass <= AuthoredBase ? 0.f : 1.f;
            Capture.PostProcessSettings.AddBlendable(MetalReadback.Get(), Pass == FlatMetal || Pass == SourceMetal || Pass == AuthoredMetal ? 1.f : 0.f);
            Capture.PostProcessSettings.AddBlendable(DiffuseReadback.Get(), Pass == FlatDiffuse || Pass == AuthoredDiffuse ? 1.f : 0.f);
            ReadyAt = GFrameCounter + 2;
            Warmup = 0;
            Deadline = World.GetRealTimeSeconds() + 5.;
        }

        void Verify()
        {
            const auto Visible = [](const FLinearColor& Pixel)
            {
                return FMath::Max3(Pixel.R, Pixel.G, Pixel.B) > .005f;
            };
            const auto Neutral = [](const FLinearColor& Pixel)
            {
                return (Pixel.R + Pixel.G + Pixel.B) / 3.f;
            };
            const auto IsNeutral = [](const FLinearColor& Pixel)
            {
                return FMath::IsFinite(Pixel.R + Pixel.G + Pixel.B) &&
                    FMath::Max3(Pixel.R, Pixel.G, Pixel.B) - FMath::Min3(Pixel.R, Pixel.G, Pixel.B) < .009f;
            };
            int32 Drawn = 0, MatchingCoverage = 0, ReadbackCount = 0, Matte = 0;
            int32 ExpectedGloss = 0, Gloss = 0;
            double OneMean = 0., ZeroMean = 0., AuthoredMean = 0., AuthoredDiffuseMean = 0., BaseDelta = 0., MaskDelta = 0.;
            for (int32 Pixel = 0; Pixel < Captures[0].Num(); ++Pixel)
            {
                if (!Visible(Captures[FlatBase][Pixel])) continue;
                ++Drawn;
                if (!Visible(Captures[AuthoredBase][Pixel])) continue;
                ++MatchingCoverage;
                const auto Delta = Captures[FlatBase][Pixel] - Captures[AuthoredBase][Pixel];
                BaseDelta += FMath::Max3(FMath::Abs(Delta.R), FMath::Abs(Delta.G), FMath::Abs(Delta.B));

                const float One = Neutral(Captures[FlatMetal][Pixel]);
                const float Zero = Neutral(Captures[FlatDiffuse][Pixel]);
                if (!IsNeutral(Captures[FlatMetal][Pixel]) || !IsNeutral(Captures[FlatDiffuse][Pixel]) ||
                    !IsNeutral(Captures[AuthoredMetal][Pixel]) || !IsNeutral(Captures[AuthoredDiffuse][Pixel]) ||
                    One - Zero < .6f) continue;
                ++ReadbackCount;
                const float Authored = (Neutral(Captures[AuthoredMetal][Pixel]) - Zero) / (One - Zero);
                const float Diffuse = (Neutral(Captures[AuthoredDiffuse][Pixel]) - Zero) / (One - Zero);
                const float Source = (Neutral(Captures[SourceMetal][Pixel]) - Zero) / (One - Zero);
                OneMean += One;
                ZeroMean += Zero;
                AuthoredMean += Authored;
                AuthoredDiffuseMean += Diffuse;
                MaskDelta += FMath::Abs(Authored - Source);
                Matte += Authored < .25f;
                ExpectedGloss += Source > .85f;
                Gloss += Source > .85f && Authored > .8f;
            }
            const int32 Count = FMath::Max(ReadbackCount, 1);
            const double BlackMetal = Neutral(Captures[FlatMetal][0]);
            const double BlackDiffuse = Neutral(Captures[FlatDiffuse][0]);
            Test.AddInfo(FString::Printf(
                TEXT("%s: %d/%d BaseColor mesh pixels, delta %.6f, %d neutral GBuffer pixels. Encoded zero/one %.5f/%.5f, background %.5f/%.5f; authored Metallic %.5f, Diffuse %.5f, source-mask error %.5f, %d matte regions and %d/%d source-high-metal pixels."),
                Fixtures[Index].Label, MatchingCoverage, Drawn, BaseDelta / FMath::Max(MatchingCoverage, 1), ReadbackCount,
                ZeroMean / Count, OneMean / Count, BlackMetal, BlackDiffuse, AuthoredMean / Count,
                AuthoredDiffuseMean / Count, MaskDelta / Count, Matte, Gloss, ExpectedGloss));
            Test.TestTrue(TEXT("Both raster captures cover the same real fixture geometry and base color"),
                Drawn > 180 && MatchingCoverage >= Drawn * .99f && BaseDelta / FMath::Max(MatchingCoverage, 1) < .01);
            Test.TestTrue(TEXT("Independent encoded zero on a fully metallic diffuse control agrees with the background, and the one control spans the range"),
                !Visible(Captures[FlatBase][0]) && ReadbackCount >= MatchingCoverage * .99f &&
                FMath::Abs(BlackMetal - BlackDiffuse) < .01 && FMath::Abs(ZeroMean / Count - BlackDiffuse) < .01 &&
                BlackDiffuse > .10 && BlackDiffuse < .16 && (OneMean - ZeroMean) / Count > .70);
            Test.TestTrue(TEXT("Native metallic matches the independently rasterized authored mask including every visible high-metal region"),
                MaskDelta / Count < .035 && Gloss >= ExpectedGloss * .95f);
            Test.TestTrue(TEXT("The authored blue mask preserves the fixture's dielectric and diffuse regions"),
                Matte > 20 && AuthoredMean / Count < .92 && AuthoredDiffuseMean / Count > .01);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFixtureMetallicTest, "FrontRooms.Materials.FixtureMetallicRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFixtureMetallicTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Fixture metallic render world"), World)) return false;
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

    auto* Actor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Native fixture test actor"), Actor)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Mesh);
    Mesh->SetCastShadow(false);
    Mesh->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Actor->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Mesh);
    Capture->CaptureSource = SCS_FinalColorHDR;
    Capture->ProjectionType = ECameraProjectionMode::Perspective;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyComponent(Mesh);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetColorGrading(false);
    Capture->ShowFlags.SetVignette(false);
    Capture->ShowFlags.SetScreenPercentage(false);
    Capture->ShowFlags.SetMotionBlur(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    auto& Exposure = Capture->PostProcessSettings;
    Exposure.bOverride_AutoExposureMethod = true;
    Exposure.AutoExposureMethod = AEM_Manual;
    Exposure.bOverride_AutoExposureBias = true;
    Exposure.AutoExposureBias = 0.f;
    Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Exposure.AutoExposureApplyPhysicalCameraExposure = false;
    Exposure.bOverride_VignetteIntensity = true;
    Exposure.VignetteIntensity = 0.f;
    Exposure.bOverride_ToneCurveAmount = true;
    Exposure.ToneCurveAmount = 0.f;
    Exposure.bOverride_DynamicGlobalIlluminationMethod = true;
    Exposure.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    auto* MetalReadback = MakeReadbackMaterial(*Capture, PPI_Metallic);
    auto* DiffuseReadback = MakeReadbackMaterial(*Capture, PPI_DiffuseColor);
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(FrameSize, FrameSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadFixtureMetal>(*this, *World, *Mesh, *Capture, *MetalReadback, *DiffuseReadback));
    bHandedOff = true;
    return true;
}

#endif
