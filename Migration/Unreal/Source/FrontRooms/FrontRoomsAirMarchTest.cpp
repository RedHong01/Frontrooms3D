#include "FrontRoomsHighAirView.h"
#include "FrontRoomsAirAnalytic.h"
#include "FrontRoomsAirAnalyticMaterial.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "../../../UnrealCore/FrontRoomsAirMarchTransport.hpp"
#include "../../../UnrealCore/FrontRoomsAirMoteMath.hpp"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/VolumeTexture.h"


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

    UVolumeTexture* AirNoise(const frontrooms::migration::air::NoiseVolume& Voxels)
    {
        return FrontRoomsAirAnalytic::CreateMarchNoiseTexture(MakeArrayView(Voxels.data(), Voxels.size()));
    }
    class FProbeAirRender final : public IAutomationLatentCommand
    {
    public:
        FProbeAirRender(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UMaterialInstanceDynamic& InAmbient, UTexture2D& InTone, UTexture2D& InOutside, UTexture2D& InSlots,
            UTexture2D& InClear, UTexture2D& InBlocked, UTexture2D& InDead, UTexture2D& InLit,
            UVolumeTexture& InThin, UVolumeTexture& InThick, UVolumeTexture& InActual,
            UTexture2D& InTitleOpen, UTexture2D& InTitleShut, UTexture2D& InTitleLamp)
            : Test(InTest), World(InWorld), Capture(InCapture), Ambient(&InAmbient),
              View(FSceneViewExtensions::NewExtension<FrontRoomsAirRenderer::FHighView>(&World)),
              Tone(&InTone), Outside(&InOutside), Slots(&InSlots), Clear(&InClear), Blocked(&InBlocked), Dead(&InDead),
              Lit(&InLit), TitleOpen(&InTitleOpen), TitleShut(&InTitleShut), TitleLamp(&InTitleLamp),
              Thin(&InThin), Thick(&InThick), Actual(&InActual), NextFrame(GFrameCounter + 2) {}

        ~FProbeAirRender() override
        {
            View->Clear();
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
            FrontRoomsAirRenderer::FInputs Inputs;
            const bool bTitle = Pass >= TitleDark;
            Inputs.RoomTone = bTitle || Pass == Passthrough || Pass == AmbientOnly ? Outside.Get() : Tone.Get();
            Inputs.WallRows = bTitle || Pass == ClosedWall ? Blocked.Get() : Clear.Get();
            Inputs.LampTable = Pass == Fixture || Pass == ClosedWall ? Lit.Get() :
                Pass == TitlePass || Pass == TitleBlock ? TitleLamp.Get() : Dead.Get();
            if (bTitle) Inputs.TitleGate = Pass == TitleBlock ? TitleShut.Get() : TitleOpen.Get();
            Inputs.CellTable = Slots.Get();
            Inputs.DensityNoise = Pass == ThinAbsorption ? Thin.Get() :
                Pass == NoiseStationary || Pass == NoiseDrift ? Actual.Get() : Thick.Get();
            Inputs.AmbientBeforeAir = Pass == AmbientOnly || Pass == AmbientThenAir ? Ambient.Get() : nullptr;
            Inputs.ToneGrid = FVector4f(0.f, 0.f, 4.f, 4.f);
            Inputs.LampGrid = FVector4f(0.f, 0.f, 4.f, 512.f);
            Inputs.WorldSeconds = Pass == NoiseDrift ? 13.f : 0.f;
            if (Pass == TitleTone) Inputs.Sky = FVector3f(0.f, 0.f, 1.f);
            if (!Test.TestTrue(TEXT("Frame enters the actual world's high-air render view"), View->Publish(Inputs)))
                return true;
            Primed = 0;
            NextFrame = GFrameCounter + 2;
            return false;
        }

    private:
        enum EPass : uint8
        {
            Baseline, Passthrough, ThinAbsorption, ThickAbsorption, NoiseStationary, NoiseDrift,
            Fixture, ClosedWall, AmbientOnly, AmbientThenAir, TitleDark, TitlePass, TitleBlock, TitleTone, PassCount
        };
        inline static const TCHAR* Names[] = {
            TEXT("Baseline"), TEXT("Outside map"), TEXT("Thin uniform medium"), TEXT("Thick uniform medium"),
            TEXT("Source noise at 0s"), TEXT("Source noise at 13s"), TEXT("Open view"), TEXT("Closed row"),
            TEXT("Upstream ambient only"), TEXT("Upstream ambient with thick medium"),
            TEXT("Title unlit control"), TEXT("Title open aperture"), TEXT("Title latched aperture"), TEXT("Title ambient in-scatter")
        };
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UMaterialInstanceDynamic> Ambient;
        TSharedRef<FrontRoomsAirRenderer::FHighView, ESPMode::ThreadSafe> View;
        TStrongObjectPtr<UTexture2D> Tone, Outside, Slots, Clear, Blocked, Dead, Lit, TitleOpen, TitleShut, TitleLamp;
        TStrongObjectPtr<UVolumeTexture> Thin, Thick, Actual;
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
            const auto Viewport = FrontRoomsAirRenderer::FHighView::MarchExtent(FIntPoint(ViewSize, ViewSize));
            Test.TestEqual(TEXT("High air uses the .35 times extent at the actual 96px source"),
                Viewport, FIntPoint(34, 34));
            const float ThinT = static_cast<float>(std::exp(-MarchSigmaS(0.) / Albedo * TargetDepthCm * .01));
            const float ThickT = static_cast<float>(std::exp(-MarchSigmaS(1.) / Albedo * TargetDepthCm * .01));
            Test.TestTrue(TEXT("Real 6m depth and volume noise modulate the resolved alpha extinction"),
                FMath::IsNearlyEqual(Samples[ThinAbsorption].R, Base.R * ThinT, .00045f) &&
                FMath::IsNearlyEqual(Samples[ThickAbsorption].R, Base.R * ThickT, .00045f));
            Test.TestTrue(TEXT("Source seeded noise stays inside the uniform bounds and drifts on the scene clock"),
                Samples[NoiseStationary].R > Samples[ThickAbsorption].R &&
                Samples[NoiseStationary].R < Samples[ThinAbsorption].R &&
                FMath::Abs(Samples[NoiseStationary].R - Samples[NoiseDrift].R) > .00004f);
            Test.TestTrue(TEXT("A red lens in slot 40 lights RGB independently of RGBA extinction"),
                Samples[Fixture].R > Samples[ThickAbsorption].R + .001f &&
                FMath::IsNearlyEqual(Samples[Fixture].B, Samples[ThickAbsorption].B, .0003f));
            Test.TestTrue(TEXT("The shared wall-row buffer stops the red light past the closed partition"),
                FMath::IsNearlyEqual(Samples[ClosedWall].R, Samples[ThickAbsorption].R, .00045f));
            const float AmbientGain = Samples[AmbientOnly].R - Base.R;
            const float CompositedGain = Samples[AmbientThenAir].R - Samples[ThickAbsorption].R;
            Test.TestTrue(TEXT("The native map ambient brightens this pixel upstream and is attenuated by thick air"),
                AmbientGain > .02f && CompositedGain < AmbientGain - .0004f &&
                FMath::IsNearlyEqual(CompositedGain, AmbientGain * ThickT, .0006f));
            Test.TestTrue(TEXT("A title spot crosses the open aperture with the map rows fully blocked and no map tone"),
                Samples[TitlePass].R > Samples[TitleDark].R + .001f &&
                FMath::IsNearlyEqual(Samples[TitlePass].B, Samples[TitleDark].B, .0004f));
            Test.TestTrue(TEXT("Latching just that title door removes the other room's in-scatter"),
                Samples[TitleBlock].Equals(Samples[TitleDark], .0005f));
            Test.TestTrue(TEXT("Title room tone contributes ambient blue without a map cell"),
                Samples[TitleTone].B > Samples[TitleDark].B + .002f &&
                FMath::IsNearlyEqual(Samples[TitleTone].R, Samples[TitleDark].R, .0004f));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsAirMarchRender, "FrontRooms.Air.MarchRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsAirMarchRender::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Air pixel readback requires D3D12."));
        return true;
    }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("High air fixture world"), World)) return false;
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
    auto* Ambient = FrontRoomsAmbientToneMaterial::Bind(*Volume, FrontRoomsAmbientToneMaterial::ERegion::Map);
    if (!TestNotNull(TEXT("Actual native map ambient upstream material"), Ambient)) return false;

    TArray<FLinearColor> TonePixels, CellPixels, ClearPixels, BlockedPixels;
    TonePixels.Init(FLinearColor(0.f, 0.f, 0.f, 1.f), 4 * 4);
    CellPixels.Init(FLinearColor(-1.f, -1.f, -1.f, -1.f), 16 * 4);
    for (int32 Y = 0; Y < 4; ++Y)
        for (int32 X = 0; X < 4; ++X)
            CellPixels[(Y * 4 + X) * 4].R = 40.f;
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
    ClearPixels.Init(FLinearColor(9999.f, 9999.f, 0.f, 0.f), 512 * 96);
    BlockedPixels.Init(FLinearColor(0.f, 9999.f, 0.f, 0.f), 512 * 96);
    auto* Clear = AirTexture(512, 96, ClearPixels);
    auto* Closed = AirTexture(512, 96, BlockedPixels);
    TArray<FLinearColor> LampPixels;
    LampPixels.Init(FLinearColor::Transparent, 4 * 96);
    FMemory::Memcpy(LampPixels.GetData() + 40 * 4, DeadPixels, sizeof(DeadPixels));
    auto* Dead = AirTexture(4, 96, LampPixels);
    FMemory::Memcpy(LampPixels.GetData() + 40 * 4, LivePixels, sizeof(LivePixels));
    auto* Live = AirTexture(4, 96, LampPixels);

    // The opaque target is 6 m forward. A title light sits 1.3 m beyond it,
    // on the other side of a door, with a well-defined aperture and color control.
    LampPixels[40 * 4] = FLinearColor(1.5f, 2.6f, 8.8f, 10.f);
    LampPixels[40 * 4 + 1] = FLinearColor(48.f, 0.f, 0.f, -1.f);
    auto* TitleLamp = AirTexture(4, 96, LampPixels);
    TArray<FLinearColor> TitlePixels;
    TitlePixels.Init(FLinearColor::Transparent, 18);
    TitlePixels[0] = FLinearColor(1.5f, -4.f, 2.f, 0.f);
    TitlePixels[1] = FLinearColor(.3f, 1.f, 0.f, 0.f);
    TitlePixels[2].R = -4.f;
    TitlePixels[3] = FLinearColor(8.f, 1.f, 0.f, 0.f);
    TitlePixels[4].R = 20.f;
    TitlePixels[13] = FLinearColor(1.f, 0.f, 0.f, 1.f);
    TitlePixels[14] = TitlePixels[13];
    auto* TitleOpen = AirTexture(18, 1, TitlePixels);
    TitlePixels[3].G = 0.f;
    auto* TitleShut = AirTexture(18, 1, TitlePixels);
    if (!TestTrue(TEXT("Synthetic rows, cell texture and lens inputs are real RHI textures"),
        Tone && Outside && Slots && Clear && Closed && Dead && Live && TitleOpen && TitleShut && TitleLamp)) return false;

    TArray<FLinearColor> BrightCells;
    BrightCells.Init(FLinearColor(1.f, 1.f, 1.f, 1.f), 32 * 32);
    auto* LightCells = AirTexture(32, 32, BrightCells);
    FrontRoomsAmbientToneMaterial::UpdateMap(*Ambient, LightCells, FVector2D::ZeroVector,
        FVector2D(1. / 300., 0.), FVector2D(0., 1. / 300.));
    FrontRoomsAmbientToneMaterial::UpdateProbe(*Ambient, FLinearColor(2., 2., 2.),
        FLinearColor::Transparent, FLinearColor::Transparent);
    frontrooms::migration::air::NoiseVolume Constant{};
    auto* Thin = AirNoise(Constant);
    Constant.fill(255);
    auto* Thick = AirNoise(Constant);
    auto* Actual = AirNoise(frontrooms::migration::air::MakeMarchNoise());
    if (!TestTrue(TEXT("R8 volumes and bright ambient source uploaded"), Thin && Thick && Actual && LightCells))
        return false;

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
        *this, *World, *Capture, *Ambient, *Tone, *Outside, *Slots, *Clear, *Closed, *Dead, *Live, *Thin, *Thick, *Actual,
        *TitleOpen, *TitleShut, *TitleLamp));
    bHandedOff = true;
    return true;
}


namespace
{
    constexpr int32 MoteViewSize = 97;

    class FReadWorldMotes final : public IAutomationLatentCommand
    {
    public:
        FReadWorldMotes(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InWall, FVector FixturePose, UTexture2D& InTone, UTexture2D& InLamps,
            UTexture2D& InRows, UTexture2D& InCells, UVolumeTexture& InNoise,
            FrontRoomsAirRenderer::EHaze InHaze, FrontRoomsAirAnalyticMaterial::FPasses InLow)
            : Test(InTest), World(InWorld), Capture(InCapture), Wall(InWall), At(FixturePose),
              View(FSceneViewExtensions::NewExtension<FrontRoomsAirRenderer::FHighView>(&World)),
              Tone(&InTone), Lamps(&InLamps), Rows(&InRows), Cells(&InCells), Noise(&InNoise),
              Haze(InHaze), Low(InLow), NextFrame(GFrameCounter + 2) {}

        ~FReadWorldMotes() override
        {
            View->Clear();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            if (Frames == 0 && !Stage()) return true;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("World mote render target"), Target)) return true;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            if (++Frames < 5)
            {
                TArray<FColor> Fence;
                Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                NextFrame = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Image;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read actual world-mote DX12 image"),
                Target->ReadLinearColorPixels(Image, Flags) && Image.Num() == MoteViewSize * MoteViewSize)) return true;
            Samples[Pass] = Image[(MoteViewSize / 2) * MoteViewSize + MoteViewSize / 2];
            const auto Color = Samples[Pass];
            Test.AddInfo(FString::Printf(TEXT("%s RGB (%.6f, %.6f, %.6f)"), Names[Pass], Color.R, Color.G, Color.B));
            if (++Pass == Total)
            {
                Verify();
                return true;
            }
            Frames = 0;
            NextFrame = GFrameCounter + 2;
            return false;
        }

    private:
        enum EProbe : uint8 { Base, Visible, SoftEdge, BehindWall, NearBaseline, NearFaded, Total };
        inline static const TCHAR* Names[] = {
            TEXT("No particles"), TEXT("Visible red mote"), TEXT("Mote 2.5cm in front of depth"),
            TEXT("Mote behind opaque depth"), TEXT("Close camera without motes"), TEXT("Within near fade")
        };
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Wall;
        FVector At;
        TSharedRef<FrontRoomsAirRenderer::FHighView, ESPMode::ThreadSafe> View;
        TStrongObjectPtr<UTexture2D> Tone, Lamps, Rows, Cells;
        TStrongObjectPtr<UVolumeTexture> Noise;
        FrontRoomsAirRenderer::EHaze Haze;
        FrontRoomsAirAnalyticMaterial::FPasses Low;
        uint64 NextFrame = 0;
        int32 Pass = Base;
        int32 Frames = 0;
        FLinearColor Samples[Total]{};

        bool Stage()
        {
            const bool bNear = Pass == NearBaseline || Pass == NearFaded;
            const FVector Eye = At - FVector(bNear ? 15. : 150., 0., 0.);
            Capture.SetWorldLocation(Eye);
            const double AfterMoteCm = Pass == SoftEdge ? 2.5 : Pass == BehindWall ? -2. : 20.;
            Wall.SetWorldLocation(At + FVector(AfterMoteCm, 0., 0.));
            FrontRoomsAirRenderer::FInputs Inputs;
            Inputs.RoomTone = Tone.Get();
            Inputs.LampTable = Lamps.Get();
            Inputs.WallRows = Rows.Get();
            Inputs.CellTable = Cells.Get();
            Inputs.DensityNoise = Noise.Get();
            Inputs.ToneGrid = FVector4f(0., 0., 4., 4.);
            Inputs.LampGrid = FVector4f(0., 0., 4., 512.);
            Inputs.MoteCount = Pass == Base || Pass == NearBaseline ? 0 : 1;
            Inputs.Haze = Haze;
            Inputs.LowWriter = Low.Radiance;
            Inputs.LowComposite = Low.Composite;
            if (Haze == FrontRoomsAirRenderer::EHaze::Off && Inputs.MoteCount == 0)
            {
                View->Clear();
                return true;
            }
            Inputs.bMoteGlints = false;
            return Test.TestTrue(TEXT("Publish a registered view with the same world-mote raster as High"), View->Publish(Inputs));
        }

        void Verify()
        {
            const FLinearColor Plain = Samples[Base];
            const float Full = Samples[Visible].R - Plain.R;
            const float Soft = Samples[SoftEdge].R - Plain.R;
            Test.TestTrue(TEXT("The world mote adds visible red above the same wall"),
                Full > .003f && FMath::IsNearlyEqual(Samples[Visible].B, Plain.B, .0005f));
            Test.TestTrue(TEXT("2.5 cm of depth softness transmits half of the same mote"),
                Soft > .001f && FMath::IsNearlyEqual(Soft, Full * .5f, .0009f));
            Test.TestTrue(TEXT("The opaque wall rejects the mote behind it"),
                Samples[BehindWall].Equals(Plain, .0005f));
            Test.TestTrue(TEXT("A position inside the minimum camera range is fully faded"),
                Samples[NearBaseline].R > .02f && Samples[NearFaded].Equals(Samples[NearBaseline], .0005f));
        }
    };
}

static bool RunWorldMoteFixture(FAutomationTestBase& Test, FrontRoomsAirRenderer::EHaze Haze)
{
    using namespace frontrooms::migration::air;
    if (!FApp::CanEverRender()) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!Test.TestNotNull(TEXT("World-mote fixture scene"), World)) return false;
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
    if (World->GetFeatureLevel() < ERHIFeatureLevel::SM6) return true;

    auto* Owner = World->SpawnActor<AActor>();
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!Test.TestTrue(TEXT("Fixture components and opaque mesh"), Owner && Plane)) return false;
    auto* Wall = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Wall);
    Wall->SetStaticMesh(Plane);
    Wall->SetWorldRotation(FQuat::FindBetweenNormals(FVector::UpVector, -FVector::ForwardVector));
    Wall->SetWorldScale3D(FVector(4., 4., 1.));
    Wall->RegisterComponent();
    auto* Key = NewObject<UDirectionalLightComponent>(Owner);
    Key->SetWorldRotation(FRotator::ZeroRotator);
    Key->SetMobility(EComponentMobility::Movable);
    Key->SetIntensity(3.f);
    Key->SetCastShadows(false);
    Key->SetIndirectLightingIntensity(0.f);
    Key->RegisterComponent();

    const auto Pose = SampleMote(0, 0., {5., 1., 5.}, 0., false).Position;
    const FVector At(Pose[2] * 100., Pose[0] * 100., Pose[1] * 100.);
    TArray<FLinearColor> Outside, Slots, ClearRows;
    Outside.Init(FLinearColor::Transparent, 4 * 4);
    Slots.Init(FLinearColor(-1.f, -1.f, -1.f, -1.f), 16 * 4);
    for (int32 Cell = 0; Cell < 16; ++Cell) Slots[Cell * 4].R = 0.f;
    ClearRows.Init(FLinearColor(9999.f, 9999.f, 0.f, 0.f), 512);
    const FLinearColor Lens[] = {
        FLinearColor(Pose[0], 2.5, Pose[2], 10.), FLinearColor(5.f, 0.f, 0.f),
        FLinearColor(0.f, -1.f, 0.f, .66913f), FLinearColor(.30f, .60f, .22918f, .15643f)
    };
    auto* Tone = AirTexture(4, 4, Outside);
    auto* Rows = AirTexture(512, 1, ClearRows);
    auto* Lamps = AirTexture(4, 1, Lens);
    auto* Cells = AirTexture(16, 4, Slots);
    auto* Noise = AirNoise(MakeMarchNoise());
    if (!Test.TestTrue(TEXT("World-mote light and depth resources"), Tone && Rows && Lamps && Cells && Noise)) return false;
    FrontRoomsAirAnalyticMaterial::FPasses Low;
    if (Haze == FrontRoomsAirRenderer::EHaze::Analytic)
    {
        auto* Volume = NewObject<UPostProcessComponent>(Owner);
        Volume->bUnbound = true;
        Volume->bEnabled = false;
        Volume->RegisterComponent();
        Low = FrontRoomsAirAnalyticMaterial::Bind(*Volume, true);
        if (!Test.TestTrue(TEXT("Both independently verified Low shader assets resolved"), Low.IsValid())) return false;
        FrontRoomsAirAnalyticMaterial::SetGrid(Low, FTransform::Identity, *Tone, FIntPoint::ZeroValue);
        FrontRoomsAirAnalyticMaterial::SetLights(Low, *Rows, *Lamps, *Cells, FIntPoint::ZeroValue);
    }
    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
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
    Capture->TextureTarget->InitCustomFormat(MoteViewSize, MoteViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadWorldMotes>(
        Test, *World, *Capture, *Wall, At, *Tone, *Lamps, *Rows, *Cells, *Noise, Haze, Low));
    bHandedOff = true;
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWorldMotesRender, "FrontRooms.Air.WorldMotesRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWorldMotesRender::RunTest(const FString& Parameters)
{
    return RunWorldMoteFixture(*this, FrontRoomsAirRenderer::EHaze::March);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWorldMotesLow, "FrontRooms.Air.WorldMotesLow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWorldMotesLow::RunTest(const FString& Parameters)
{
    return RunWorldMoteFixture(*this, FrontRoomsAirRenderer::EHaze::Analytic);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWorldMotesOff, "FrontRooms.Air.WorldMotesOff",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWorldMotesOff::RunTest(const FString& Parameters)
{
    return RunWorldMoteFixture(*this, FrontRoomsAirRenderer::EHaze::Off);
}
#endif
