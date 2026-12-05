#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPoolFixtureScene.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Lights = FrontRoomsPoolFixtureScene;
    namespace Plan = FrontRoomsPoolRoute;
    namespace Pool = frontrooms::migration::pool;
    using frontrooms::migration::ModuleLamp;
    using frontrooms::migration::ZoneTheme;

    constexpr int32 ViewPixels = 64;
    constexpr double FieldWidth = 7.;
    constexpr TCHAR PanelPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_Lens.M_Troffer_Lens");
    constexpr TCHAR OpticPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L03_Lens.M_Troffer_L03_Lens");

    enum class ESample : uint8 { Lit, Off, Moved, SecondPatch, Count };

    float Distance(FLinearColor A, FLinearColor B)
    {
        const auto Difference = A - B;
        return FVector3f(Difference.R, Difference.G, Difference.B).GetAbsMax();
    }

    class FPoolPanelReadback final : public IAutomationLatentCommand
    {
    public:
        FPoolPanelReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneComponent& InRoot,
            USceneCaptureComponent2D& InCapture, UMaterialInterface& InPanel, UMaterialInterface& InOptic)
            : Test(InTest), World(InWorld), Root(InRoot), Capture(InCapture), Panel(InPanel), Optic(InOptic) {}

        ~FPoolPanelReadback() override
        {
            Fixtures.Reset();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            if (!bConfigured && !Setup()) return true;

            auto* Output = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("The pool panel capture has a floating point render surface"), Output)) return true;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();

            TArray<FLinearColor> Values;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the native panel's linear HDR pixels"),
                Output->ReadLinearColorPixels(Values, Flags, FIntRect(18, 18, 46, 46)) && Values.Num() == 28 * 28))
                return true;
            ReadyAt = GFrameCounter + 1;
            if (++Warmup <= 5) return false;

            auto& Mean = Samples[Shape][Sample];
            Mean = FLinearColor::Transparent;
            for (const auto& Value : Values) Mean += Value;
            Mean /= static_cast<float>(Values.Num());
            ++Sample;
            if (Sample == static_cast<int32>(ESample::Count))
            {
                Verify();
                Sample = 0;
                if (++Shape == static_cast<int32>(UE_ARRAY_COUNT(Samples))) return true;
            }
            bConfigured = false;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneComponent& Root;
        USceneCaptureComponent2D& Capture;
        UMaterialInterface& Panel;
        UMaterialInterface& Optic;
        Lights::FState Fixtures;
        FLinearColor Samples[2][static_cast<int32>(ESample::Count)] = {};
        int32 Shape = 0;
        int32 Sample = 0;
        int32 Warmup = 0;
        uint64 ReadyAt = GFrameCounter + 2;
        bool bConfigured = false;

        bool Setup()
        {
            Warmup = 0;
            bConfigured = true;
            const bool bStrip = Shape == 1;
            const auto Phase = static_cast<ESample>(Sample);
            const bool bDead = Phase == ESample::Off;
            const bool bMoved = Phase == ESample::Moved;
            Root.SetWorldLocation(bMoved ? FVector(53., 37., 0.) : FVector::ZeroVector);

            Plan::FPlan Source;
            Source.Seed = 20261001;
            auto& Room = Source.Rooms.AddDefaulted_GetRef();
            Room.Index = 0;
            Room.Theme = bStrip ? ZoneTheme::PoolClub : ZoneTheme::PoolLevel;
            Room.LampKit = bStrip ? Pool::LampKit::Strip : Pool::LampKit::Flush;
            Room.Width = 2;
            Room.Depth = 3;
            Room.CeilingY = 2.9f;
            auto& Cell = Source.Cells.AddDefaulted_GetRef();
            Cell.Room = 0;
            Cell.Lamp = bDead ? ModuleLamp::Dead : ModuleLamp::Steady;

            const auto ControlTemplate = Room;
            auto& ControlRoom = Source.Rooms.Add_GetRef(ControlTemplate);
            ControlRoom.Index = 1;
            ControlRoom.LampKit = Pool::LampKit::Troffer;
            ControlRoom.Origin = {0, 1};
            auto& ControlCell = Source.Cells.AddDefaulted_GetRef();
            ControlCell.Room = 1;
            ControlCell.Coord = ControlRoom.Origin;
            ControlCell.Lamp = ModuleLamp::Steady;
            if (!Test.TestTrue(TEXT("Mount the actual square or twin strip meshes and a true L03 control"),
                Fixtures.Build(Root, Source, 1))) return false;

            const auto Mounted = Fixtures.GetFixtures();
            if (!Test.TestEqual(TEXT("Each source panel and the L03 control is mounted"), Mounted.Num(), bStrip ? 3 : 2))
                return false;
            const int32 PanelCount = Mounted.Num() - 1;
            for (int32 Index = 0; Index < PanelCount; ++Index)
            {
                const auto& Fixture = Mounted[Index];
                const auto* Lens = Fixture.Lens.Get();
                if (!Test.TestTrue(TEXT("The fitted panel reads the legacy metre-UV coating and carries the original power"),
                    Lens && Lens->GetMaterial(0) == &Panel && Lens->IsValidInstance(Fixture.LensInstance) &&
                    Fixture.Placement.Emission.Equals(
                        (bStrip ? FLinearColor(.93f, .97f, 1.f) : FLinearColor(.86f, .96f, 1.f)) * 2.2f) &&
                    (bDead ? Fixture.Intensity == 0.f : Fixture.Intensity > 0.f)))
                    return false;
            }
            const auto* Control = Mounted.Last().Lens.Get();
            if (!Test.TestTrue(TEXT("The separate L03 fixture keeps its own imported diffuser geometry and material"),
                Control && Control->GetMaterial(0) == &Optic && Mounted.Last().Housing.IsValid())) return false;

            // Read only light emitted by the lens itself. Disable the analytic spots after checking the production drive.
            for (const auto& Fixture : Mounted)
                if (auto* Light = Fixture.Light.Get()) Light->SetVisibility(false);

            const auto& Fixture = Mounted[0];
            const FVector& Size = Fixture.Placement.LensSize;
            Capture.ClearShowOnlyComponents();
            Capture.ShowOnlyComponent(Fixture.Lens.Get());
            Capture.SetRelativeLocation(Fixture.Placement.LensPosition +
                FVector(-Size.X * .5 + 20., -Size.Y * .5 + (Phase == ESample::SecondPatch ? 14. : 8.), -100.));
            return true;
        }

        void Verify()
        {
            const auto& ShapeSamples = Samples[Shape];
            const auto At = [&ShapeSamples](ESample State) { return ShapeSamples[static_cast<int32>(State)]; };
            const FLinearColor Lit = At(ESample::Lit);
            const FLinearColor Off = At(ESample::Off);
            const FLinearColor Ratio(Off.R / FMath::Max(Lit.R, .001f), Off.G / FMath::Max(Lit.G, .001f),
                Off.B / FMath::Max(Lit.B, .001f));
            const float PhaseError = Distance(Lit, At(ESample::Moved));
            const float PhaseSignal = Distance(Lit, At(ESample::SecondPatch));
            Test.AddInfo(FString::Printf(TEXT("%s HDR lit %s, off %s, off/lit %s, translation drift %.6f, patch change %.6f."),
                Shape == 0 ? TEXT("Pool square") : TEXT("Locker strip"), *Lit.ToString(), *Off.ToString(),
                *Ratio.ToString(), PhaseError, PhaseSignal));
            // Measured with the original URP material in a linear Unity 6000.6.3f1 HDR capture.
            const FLinearColor UnityLit = Shape == 0 ? FLinearColor(1.07743f, 1.37242f, 1.50137f)
                : FLinearColor(1.27982f, 1.40405f, 1.50136f);
            const FLinearColor UnityRatio = Shape == 0 ? FLinearColor(.0016363f, .0015021f, .0014577f)
                : FLinearColor(.0015386f, .0014906f, .0014577f);
            Test.TestTrue(TEXT("Linear HDR emission matches the original source finish and keeps its faint nonzero off glow"),
                Distance(Lit, UnityLit) < .12f && Off.GetMax() > .001f && Distance(Ratio, UnityRatio) < .00015f);
            Test.TestTrue(TEXT("Moving the fixture preserves its local texture phase while moving within its face changes it"),
                PhaseSignal > .012f && PhaseError < FMath::Min(.006f, PhaseSignal * .15f));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolPanelOpticsTest, "FrontRooms.Pool.PanelOptics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolPanelOpticsTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Pool panel optics requires the graphics renderer."));
        return true;
    }
    auto* Panel = LoadObject<UMaterialInterface>(nullptr, PanelPath);
    auto* Optic = LoadObject<UMaterialInterface>(nullptr, OpticPath);
    if (!TestTrue(TEXT("Load the source panel material and the separate imported L03 optic"),
        Panel && Optic && Panel != Optic)) return false;
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Panel) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Optic)) return false;
    TArray<UTexture*> Textures;
    Panel->GetUsedTextures(Textures, {}, GMaxRHIShaderPlatform);
    for (const FName Expected : {FName(TEXT("TrofferLens_A")), FName(TEXT("TrofferLens_N")), FName(TEXT("TrofferLens_E"))})
        if (!TestTrue(*FString::Printf(TEXT("The square and strip use the original %s texture"), *Expected.ToString()),
            Textures.ContainsByPredicate([Expected](const UTexture* Texture) { return Texture && Texture->GetFName() == Expected; })))
            return false;
    if (!TestFalse(TEXT("The legacy panel does not use any of the L03 texture or roughness sheets"),
        Textures.ContainsByPredicate([](const UTexture* Texture)
        {
            return Texture && Texture->GetName().StartsWith(TEXT("Troffer_L03_Lens"));
        }))) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create the pool panel render world"), World)) return false;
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
    if (!TestNotNull(TEXT("Create the mounted pool panel assembly"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->SetRelativeRotation(FRotator(90., 0., 0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = FieldWidth;
    Capture->bUpdateOrthoPlanes = true;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->ShowFlags.SetAmbientOcclusion(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    auto* Output = NewObject<UTextureRenderTarget2D>(Capture);
    Output->InitCustomFormat(ViewPixels, ViewPixels, PF_FloatRGBA, true);
    Output->ClearColor = FLinearColor::Black;
    Output->UpdateResourceImmediate(true);
    Capture->TextureTarget = Output;
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FPoolPanelReadback>(*this, *World, *Root, *Capture, *Panel, *Optic));
    bHandedOff = true;
    return true;
}

#endif
