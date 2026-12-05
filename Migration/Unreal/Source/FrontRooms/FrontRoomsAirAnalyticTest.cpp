#include "FrontRoomsAirAnalyticMaterial.h"
#include "../../../UnrealCore/FrontRoomsAirTransport.hpp"

#if WITH_DEV_AUTOMATION_TESTS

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
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsAirOpticalReference, "FrontRooms.Air.AnalyticOptics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsAirOpticalReference::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration::air;
    TestEqual(TEXT("No optical loss before the surface"), Transmittance(0.), 1.);
    TestEqual(TEXT("Extinction stops at the source 40m limit"), Transmittance(120.), .875173319, 1.e-8);
    TestEqual(TEXT("The lit haze's ambient integrand follows the source albedo"), AmbientPath(20.), .058043713, 1.e-8);
    TestTrue(TEXT("The two-lobe source is forward-biased"), Phase(1.) > Phase(0.) && Phase(0.) > Phase(-1.));
    TestEqual(TEXT("The representative lens point has a closed-form segment integral"),
        LensIntegral(-1., 1., 0., 1.), .5 * Pi, 1.e-12);
    TestEqual(TEXT("A sample below the opening head sees the fixture"),
        ApertureVisibility(9., 2., 2.1, .2, 4., 2.4, 1.), 1.);
    TestEqual(TEXT("A sample over the opening head cannot see the fixture"),
        ApertureVisibility(9., 2., 2.1, .2, 4., 2.4, 2.6), 0.);
    TestEqual(TEXT("A shut wall row rejects air beyond the partition"),
        ApertureVisibility(2., 9., 2.1, .2, 4., 2.4, 1.), 0.);
    return true;
}

namespace
{
    constexpr int32 ViewSize = 96;
    constexpr double TargetDepthCm = 600.;

    UTexture2D* AirTexture(int32 Width, int32 Height, TConstArrayView<FLinearColor> Pixels)
    {
        auto* Texture = UTexture2D::CreateTransient(Width, Height, PF_A32B32G32R32F, NAME_None,
            TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FLinearColor)));
        if (!Texture) return nullptr;
        Texture->SRGB = false;
        Texture->NeverStream = true;
        Texture->Filter = TF_Nearest;
        Texture->AddressX = TA_Clamp;
        Texture->AddressY = TA_Clamp;
        Texture->UpdateResource();
        return Texture;
    }

    class FProbeAirRender final : public IAutomationLatentCommand
    {
    public:
        FProbeAirRender(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UPostProcessComponent& InVolume, FrontRoomsAirAnalyticMaterial::FPasses InPasses,
            UTexture2D& InTone, UTexture2D& InOutside, UTexture2D& InSlots, UTexture2D& InClear, UTexture2D& InBlocked,
            UTexture2D& InDead, UTexture2D& InLit)
            : Test(InTest), World(InWorld), Capture(InCapture), Volume(InVolume), Passes(InPasses),
              Tone(&InTone), Outside(&InOutside), Slots(&InSlots), Clear(&InClear), Blocked(&InBlocked), Dead(&InDead), Lit(&InLit),
              NextFrame(GFrameCounter + 2) {}

        ~FProbeAirRender() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            if (Primed < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource())
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++Primed;
                NextFrame = GFrameCounter + 1;
                return false;
            }
            if (!Read()) return true;
            if (++Pass == PassCount)
            {
                Verify();
                return true;
            }
            Volume.bEnabled = true;
            FrontRoomsAirAnalyticMaterial::SetGrid(Passes, FTransform::Identity,
                Pass == Passthrough ? *Outside : *Tone, FIntPoint::ZeroValue);
            FrontRoomsAirAnalyticMaterial::SetLights(Passes, Pass == ClosedWall ? *Blocked : *Clear,
                Pass == Fixture || Pass == ClosedWall ? *Lit : *Dead, *Slots, FIntPoint::ZeroValue);
            Primed = 0;
            NextFrame = GFrameCounter + 2;
            return false;
        }

    private:
        enum EPass : uint8 { Baseline, Passthrough, Absorption, Fixture, ClosedWall, PassCount };
        inline static const TCHAR* Names[] = {
            TEXT("Baseline"), TEXT("Both outside map"), TEXT("Beer-Lambert"), TEXT("Open view"), TEXT("Closed row")
        };
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UPostProcessComponent& Volume;
        FrontRoomsAirAnalyticMaterial::FPasses Passes;
        TStrongObjectPtr<UTexture2D> Tone, Outside, Slots, Clear, Blocked, Dead, Lit;
        uint64 NextFrame;
        int32 Pass = Baseline;
        int32 Primed = 0;
        FLinearColor Samples[PassCount]{};

        bool Read()
        {
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Target || !Target->ReadLinearColorPixels(Pixels, Flags) || Pixels.Num() != ViewSize * ViewSize)
                return Test.TestTrue(TEXT("Read the actual D3D12 transport image"), false);
            FLinearColor Result = FLinearColor::Black;
            for (int32 DY = -1; DY <= 1; ++DY)
                for (int32 DX = -1; DX <= 1; ++DX)
                    Result += Pixels[(ViewSize / 2 + DY) * ViewSize + ViewSize / 2 + DX] * (1.f / 9.f);
            Samples[Pass] = Result;
            Test.AddInfo(FString::Printf(TEXT("%s RGB: (%.6f, %.6f, %.6f)"),
                Names[Pass], Result.R, Result.G, Result.B));
            return true;
        }

        void Verify()
        {
            using namespace frontrooms::migration::air;
            const auto Base = Samples[Baseline];
            if (!Test.TestTrue(TEXT("Primed baseline sees the actual lit wall"), Base.R > .02f && Base.B > .02f)) return;
            Test.TestTrue(TEXT("The air materials pass through untouched scene color outside the map"),
                Samples[Passthrough].Equals(Base, .0003f));
            const float ExpectedLoss = Base.R * static_cast<float>(1. - Transmittance(TargetDepthCm * .01));
            Test.TestTrue(TEXT("Opaque depth limits the screen ray to the real 6m wall"),
                FMath::IsNearlyEqual(Base.R - Samples[Absorption].R, ExpectedLoss, .00035f));
            Test.TestTrue(TEXT("A live red lens contributes real lit haze"),
                Samples[Fixture].R > Samples[Absorption].R + .001f &&
                FMath::IsNearlyEqual(Samples[Fixture].B, Samples[Absorption].B, .0003f));
            Test.TestTrue(TEXT("The same wall-row buffer stops the red light past the closed partition"),
                FMath::IsNearlyEqual(Samples[ClosedWall].R, Samples[Absorption].R, .00035f));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsAirAnalyticRender, "FrontRooms.Air.AnalyticRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsAirAnalyticRender::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Air pixel readback requires D3D12."));
        return true;
    }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Analytic air fixture world"), World)) return false;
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
    if (!TestNotNull(TEXT("Opaque wall mesh"), Plane) || !TestNotNull(TEXT("Air fixture owner"), Actor)) return false;
    const FVector Eye(150., 150., 162.);
    auto* Wall = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Wall);
    Wall->SetStaticMesh(Plane);
    Wall->SetWorldLocationAndRotation(Eye + FVector(TargetDepthCm, 0., 0.),
        FQuat::FindBetweenNormals(FVector::UpVector, -FVector::ForwardVector));
    Wall->SetWorldScale3D(FVector(8., 8., 1.));
    Wall->RegisterComponent();
    auto* Key = NewObject<UDirectionalLightComponent>(Actor);
    Key->SetWorldRotation(FRotator::ZeroRotator);
    Key->SetMobility(EComponentMobility::Movable);
    Key->SetIntensity(3.f);
    Key->SetCastShadows(false);
    Key->SetIndirectLightingIntensity(0.f);
    Key->RegisterComponent();

    auto* Volume = NewObject<UPostProcessComponent>(Actor);
    Volume->bUnbound = true;
    Volume->bEnabled = false;
    Volume->RegisterComponent();
    const auto Passes = FrontRoomsAirAnalyticMaterial::Bind(*Volume, true);
    if (!TestTrue(TEXT("Both generated air passes have the active raster shaders"), Passes.IsValid())) return false;

    TArray<FLinearColor> TonePixels, CellPixels, ClearPixels, BlockedPixels;
    TonePixels.Init(FLinearColor(0.f, 0.f, 0.f, 1.f), 4 * 4);
    CellPixels.Init(FLinearColor(-1.f, -1.f, -1.f, -1.f), 16 * 4);
    for (int32 Y = 0; Y < 4; ++Y)
        for (int32 X = 0; X < 4; ++X)
            CellPixels[(Y * 4 + X) * 4].R = 0.f;
    ClearPixels.Init(FLinearColor(9999.f, 9999.f, 0.f, 0.f), 512);
    BlockedPixels.Init(FLinearColor(0.f, 9999.f, 0.f, 0.f), 512);
    const FLinearColor DeadPixels[] = {
        FLinearColor(2.4f, 2.6f, 4.5f, 10.f), FLinearColor::Transparent,
        FLinearColor(0.f, -1.f, 0.f, .66913f), FLinearColor(.3f, .6f, .22918f, .15643f)
    };
    const FLinearColor LivePixels[] = {
        DeadPixels[0], FLinearColor(8.f, 0.f, 0.f, 0.f), DeadPixels[2], DeadPixels[3]
    };
    auto* Tone = AirTexture(4, 4, TonePixels);
    TonePixels.Init(FLinearColor::Transparent, 4 * 4);
    auto* Outside = AirTexture(4, 4, TonePixels);
    auto* Slots = AirTexture(16, 4, CellPixels);
    auto* Clear = AirTexture(512, 1, ClearPixels);
    auto* Closed = AirTexture(512, 1, BlockedPixels);
    auto* Dead = AirTexture(4, 1, DeadPixels);
    auto* Live = AirTexture(4, 1, LivePixels);
    if (!TestTrue(TEXT("Synthetic rows, cell texture and lens inputs are real RHI textures"),
        Tone && Outside && Slots && Clear && Closed && Dead && Live)) return false;

    FrontRoomsAirAnalyticMaterial::SetGrid(Passes, FTransform::Identity, *Tone, FIntPoint::ZeroValue);
    FrontRoomsAirAnalyticMaterial::SetLights(Passes, *Clear, *Dead, *Slots, FIntPoint::ZeroValue);
    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Capture->SetWorldLocationAndRotation(Eye, FRotator::ZeroRotator);
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    Capture->FOVAngle = 35.f;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FProbeAirRender>(
        *this, *World, *Capture, *Volume, Passes, *Tone, *Outside, *Slots, *Clear, *Closed, *Dead, *Live));
    bHandedOff = true;
    return true;
}

#endif
