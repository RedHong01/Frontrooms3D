#include "FrontRoomsAmbientToneMaterial.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsTitleLightGate.hpp"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 Width = 128;
    constexpr float ViewWidth = 3600.f;

    struct FProbe
    {
        const TCHAR* Role;
        FVector Position;
    };

    const FProbe Probes[] = {
        {TEXT("Bright title"), FVector(600., 0., 0.)},
        {TEXT("Dim title"), FVector(1800., 0., 0.)},
        {TEXT("Built map"), FVector(600., 900., 0.)},
        {TEXT("Unbuilt map"), FVector(600., -900., 0.)},
        {TEXT("Outside both"), FVector(2700., 0., 0.)}
    };

    class FReadAmbientTone final : public IAutomationLatentCommand
    {
    public:
        FReadAmbientTone(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UPostProcessComponent& InVolume, UMaterialInstanceDynamic& InTitle, UMaterialInstanceDynamic& InMap,
            UTexture2D& InCells, UTextureRenderTarget2D& InEnabledOutput)
            : Test(InTest), World(InWorld), Capture(InCapture), Volume(InVolume), Title(InTitle), Map(InMap),
              Cells(&InCells), EnabledOutput(&InEnabledOutput), FrameReady(GFrameCounter + 2) {}

        ~FReadAmbientTone() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < FrameReady) return false;
            if (CaptureCount < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource())
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++CaptureCount;
                FrameReady = GFrameCounter + 1;
                return false;
            }
            if (!Read()) return true;
            if (++Pass == PassCount)
            {
                Verify();
                return true;
            }
            UpdateRegion();
            FrameReady = GFrameCounter + 2;
            CaptureCount = 0;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UPostProcessComponent& Volume;
        UMaterialInstanceDynamic& Title;
        UMaterialInstanceDynamic& Map;
        TStrongObjectPtr<UTexture2D> Cells;
        TStrongObjectPtr<UTextureRenderTarget2D> EnabledOutput;
        enum EPass : uint8 { Baseline, Active, FullAtDimPixel, TitleAtMapPixel, PassCount };
        inline static const TCHAR* PassNames[] = {
            TEXT("Disabled"), TEXT("Enabled"), TEXT("Calibrated dim pixel"), TEXT("Calibrated map pixel")
        };
        FLinearColor Samples[PassCount][UE_ARRAY_COUNT(Probes)]{};
        uint64 FrameReady;
        int32 CaptureCount = 0;
        int32 Pass = Baseline;

        void UpdateRegion()
        {
            Volume.bEnabled = true;
            Capture.TextureTarget = EnabledOutput.Get();
            frontrooms::migration::TitleLightGate Gate;
            Gate.count = 2;
            Gate.tone = true;
            Gate.center = Pass == TitleAtMapPixel ? 9.f : 0.f;
            Gate.rooms[0].fill = 1.f;
            Gate.rooms[1].fill = Pass == FullAtDimPixel ? 1.f : 0.f;
            FrontRoomsAmbientToneMaterial::UpdateTitle(Title, Gate);
            FrontRoomsAmbientToneMaterial::UpdateTitle(Map, Gate, true);
        }

        bool Read()
        {
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Target || !Target->ReadLinearColorPixels(Pixels, Flags) || Pixels.Num() != Width * Width)
            {
                Test.AddError(TEXT("Could not read actual D3D12 ambient pixels."));
                return false;
            }
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Probes); ++Index)
            {
                const FVector Relative = Probes[Index].Position - Capture.GetComponentLocation();
                const double U = .5 + FVector::DotProduct(Relative, Capture.GetRightVector()) / ViewWidth;
                const double V = .5 - FVector::DotProduct(Relative, Capture.GetUpVector()) / ViewWidth;
                const int32 X = FMath::Clamp(FMath::FloorToInt32(U * Width), 1, Width - 2);
                const int32 Y = FMath::Clamp(FMath::FloorToInt32(V * Width), 1, Width - 2);
                FLinearColor Average = FLinearColor::Black;
                for (int32 DY = -1; DY <= 1; ++DY)
                    for (int32 DX = -1; DX <= 1; ++DX)
                        Average += Pixels[(Y + DY) * Width + X + DX] * (1.f / 9.f);
                Samples[Pass][Index] = Average;
                Test.AddInfo(FString::Printf(TEXT("%s %s at [%d, %d], linear RGB = (%.6f, %.6f, %.6f)"),
                    PassNames[Pass], Probes[Index].Role, X, Y,
                    Average.R, Average.G, Average.B));
            }
            return true;
        }

        void Verify()
        {
            const auto& Base = Samples[Baseline];
            if (!Test.TestTrue(TEXT("A real baseline frame shows the lit, ungraded test plane"),
                Base[0].R > .002f && Base[1].R > .002f && Base[4].R > .002f))
                return;

            const auto& Current = Samples[Active];
            const FLinearColor Bright = Current[0] - Base[0];
            const FLinearColor Dim = Current[1] - Base[1];
            const FLinearColor MapBuilt = Current[2] - Base[2];
            const FLinearColor DimAtFull = Samples[FullAtDimPixel][1] - Base[1];
            const FLinearColor MapAsTitle = Samples[TitleAtMapPixel][2] - Base[2];
            const FLinearColor Unbuilt = Current[3] - Base[3];
            const FLinearColor Outside = Current[4] - Base[4];

            // These captures sit near .08. PF_FloatRGBA stores them in steps of about 6.1e-5.
            constexpr float Step = 1.f / 16384.f;
            const auto Error = [](FLinearColor A, FLinearColor B)
            {
                return FVector3f(A.R - B.R, A.G - B.G, A.B - B.B).GetAbsMax();
            };
            Test.TestTrue(TEXT("Warm ambient adds a measurable diffuse contribution"),
                Bright.R > 16.f * Step && Bright.R > Bright.G + 2.f * Step && Bright.G > Bright.B + 2.f * Step);
            Test.TestTrue(TEXT("The .30 title tone wins its overlap with a lit map texel"),
                DimAtFull.R > 16.f * Step && Dim.R > 4.f * Step && Error(Dim, DimAtFull * .30f) <= 4.f * Step);
            Test.TestTrue(TEXT("A built map texel brings in the same native ambient as title at the same pixel"),
                MapBuilt.R > 16.f * Step && Error(MapBuilt, MapAsTitle) <= 2.f * Step);
            Test.TestTrue(TEXT("An unbuilt map texel adds no color"), Error(Unbuilt, FLinearColor::Black) <= Step);
            Test.TestTrue(TEXT("Outside both address ranges keeps the existing scene color"),
                Error(Outside, FLinearColor::Black) <= Step);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleAmbientRender, "FrontRooms.Title.AmbientRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleAmbientRender::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Ambient render readback runs under D3D12; NullRHI is geometry-only."));
        return true;
    }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Title ambient test world"), World)) return false;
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

    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Actor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Lit fixture test plane"), Plane) || !TestNotNull(TEXT("Ambient fixture owner"), Actor)) return false;

    auto* Surface = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Surface);
    Surface->SetStaticMesh(Plane);
    Surface->SetWorldLocation(FVector(1200., 0., 0.));
    Surface->SetWorldScale3D(FVector(40., 40., 1.));
    Surface->RegisterComponent();
    auto* FixedLight = NewObject<UDirectionalLightComponent>(Actor);
    FixedLight->SetWorldRotation(FRotator(-90., 0., 0.));
    FixedLight->SetMobility(EComponentMobility::Movable);
    FixedLight->SetIntensity(3.f);
    FixedLight->SetCastShadows(false);
    FixedLight->SetIndirectLightingIntensity(0.f);
    FixedLight->RegisterComponent();
    auto* Volume = NewObject<UPostProcessComponent>(Actor);
    Volume->SetupAttachment(Surface);
    Volume->bUnbound = true;
    Volume->bEnabled = false;
    Volume->RegisterComponent();
    auto* TitleTone = FrontRoomsAmbientToneMaterial::Bind(*Volume, FrontRoomsAmbientToneMaterial::ERegion::Title);
    auto* MapTone = FrontRoomsAmbientToneMaterial::Bind(*Volume, FrontRoomsAmbientToneMaterial::ERegion::Map);
    if (!TestNotNull(TEXT("Generated native title ambient material"), TitleTone) ||
        !TestNotNull(TEXT("Generated native map ambient material"), MapTone)) return false;

    // Only the (+9m east, 6m north) and (0m east, 18m north) cells are built.
    TArray<FFloat16Color> Texels;
    Texels.Init(FFloat16Color(FLinearColor(1.f, 1.f, 1.f, 0.f)), 7 * 7);
    Texels[2 + 6 * 7] = FFloat16Color(FLinearColor::White);
    Texels[6 + 3 * 7] = FFloat16Color(FLinearColor::White);
    const auto Bytes = TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Texels.GetData()),
        Texels.Num() * sizeof(FFloat16Color));
    auto* Texture = UTexture2D::CreateTransient(7, 7, PF_FloatRGBA, NAME_None, Bytes);
    if (!TestNotNull(TEXT("Linear built mask and tint texture"), Texture)) return false;
    Texture->SRGB = false;
    Texture->NeverStream = true;
    Texture->UpdateResource();

    frontrooms::migration::TitleLightGate Gate;
    Gate.count = 2;
    Gate.tone = true;
    Gate.rooms[0].fill = 1.f;
    Gate.rooms[1].fill = 0.f;
    FrontRoomsAmbientToneMaterial::UpdateTitle(*TitleTone, Gate);
    FrontRoomsAmbientToneMaterial::UpdateMap(*MapTone, Texture, FVector2D(-150., -1050.),
        FVector2D(1. / 300., 0.), FVector2D(0., 1. / 300.));
    FrontRoomsAmbientToneMaterial::UpdateTitle(*MapTone, Gate, true);
    AddInfo(FString::Printf(TEXT("Title uniforms %s, bright %s, dim %s; actual linear grid %s"),
        *TitleTone->K2_GetVectorParameterValue(TEXT("TitleArea")).ToString(),
        *TitleTone->K2_GetVectorParameterValue(TEXT("TitleTone0")).ToString(),
        *TitleTone->K2_GetVectorParameterValue(TEXT("TitleTone1")).ToString(),
        *MapTone->K2_GetVectorParameterValue(TEXT("MapGrid")).ToString()));
    TestEqual(TEXT("Map blendable uses the actual half-float texture"), MapTone->K2_GetTextureParameterValue(TEXT("RoomCells")),
        static_cast<UTexture*>(Texture));

    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Capture->SetupAttachment(Surface);
    Capture->SetAbsolute(true, true, true);
    Capture->SetWorldLocationAndRotation(FVector(1200., 0., 1600.), FRotator(-90., 0., 0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = ViewWidth;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    const auto MakeOutput = [Capture]()
    {
        auto* Output = NewObject<UTextureRenderTarget2D>(Capture);
        Output->InitCustomFormat(Width, Width, PF_FloatRGBA, true);
        Output->ClearColor = FLinearColor::Black;
        Output->UpdateResourceImmediate(true);
        return Output;
    };
    Capture->TextureTarget = MakeOutput();
    auto* EnabledOutput = MakeOutput();
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadAmbientTone>(*this, *World, *Capture, *Volume, *TitleTone, *MapTone, *Texture, *EnabledOutput));
    bHandedOff = true;
    return true;
}

#endif
