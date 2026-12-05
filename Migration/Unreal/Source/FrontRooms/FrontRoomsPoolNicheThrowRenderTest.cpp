#include "FrontRoomsPoolNicheThrow.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolNicheScene.h"
#include "FrontRoomsPoolRouteMaterials.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/StaticArray.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2DArray.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif

namespace
{
    constexpr int32 ViewSize = 128;
    constexpr float ViewWidth = 430.f;

    struct FReceiver
    {
        const TCHAR* Name;
        FVector Position;
    };
    const FReceiver Receivers[] = {
        {TEXT("above water inside room"), FVector(105., 140., 45.)},
        {TEXT("below the same water plane"), FVector(105., 250., -14.)},
        {TEXT("above water outside room"), FVector(105., -45., 45.)}
    };
    using FReadback = TStaticArray<FLinearColor, UE_ARRAY_COUNT(Receivers)>;

    FrontRoomsPoolRoute::FPlan WetRoom()
    {
        using frontrooms::migration::ZoneTheme;
        using frontrooms::migration::pool::LampKit;
        using frontrooms::migration::pool::Water;

        FrontRoomsPoolRoute::FPlan Plan;
        Plan.Seed = 20261001;
        auto& Room = Plan.Rooms.AddDefaulted_GetRef();
        Room.Index = 0;
        Room.Id = TEXT("PC_Hall");
        Room.Width = 2;
        Room.Depth = 2;
        Room.LampKit = LampKit::Rig;
        Room.Theme = ZoneTheme::PoolClub;
        Room.CeilingY = 3.2f;
        auto& Cell = Plan.Cells.AddDefaulted_GetRef();
        Cell.Room = Room.Index;
        Cell.Terrain.water = Water::Wade;
        Cell.Terrain.floorY = -1.2f;
        return Plan;
    }

    class FReadNicheThrow final : public IAutomationLatentCommand
    {
    public:
        FReadNicheThrow(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UTextureRenderTarget2D& InEnabledOutput, TUniquePtr<FrontRoomsPoolNicheScene::FState> InNiches,
            TUniquePtr<FrontRoomsPoolNicheThrow::FState> InThrow)
            : Test(InTest), World(InWorld), Capture(InCapture), EnabledOutput(&InEnabledOutput),
              Niches(MoveTemp(InNiches)), Throw(MoveTemp(InThrow)), ReadyAt(GFrameCounter + 2) {}

        ~FReadNicheThrow() override
        {
            Throw.Reset();
            Niches.Reset();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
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

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("HDR capture shows the native niche fixture scene"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ViewSize * ViewSize))
                return true;

            FReadback Samples(InPlace, FLinearColor::Transparent);
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Receivers); ++Index)
            {
                const auto& Receiver = Receivers[Index];
                const FVector Relative = Receiver.Position - Capture.GetComponentLocation();
                const double U = .5 + FVector::DotProduct(Relative, Capture.GetRightVector()) / ViewWidth;
                const double V = .5 - FVector::DotProduct(Relative, Capture.GetUpVector()) / ViewWidth;
                const int32 X = FMath::FloorToInt32(U * ViewSize), Y = FMath::FloorToInt32(V * ViewSize);
                if (!Test.TestTrue(Receiver.Name, X > 1 && X < ViewSize - 2 && Y > 1 && Y < ViewSize - 2)) return true;
                auto& Value = Samples[Index];
                for (int32 DY = -1; DY <= 1; ++DY)
                    for (int32 DX = -1; DX <= 1; ++DX)
                        Value += Pixels[(Y + DY) * ViewSize + X + DX] * (1.f / 9.f);
                Test.AddInfo(FString::Printf(TEXT("Niche throw %s, %s [%d,%d], linear RGB (%.6f, %.6f, %.6f)"),
                    bActive ? TEXT("enabled") : TEXT("disabled"), Receiver.Name, X, Y, Value.R, Value.G, Value.B));
            }

            if (!bActive)
            {
                Base = Samples;
                for (const auto& Value : Base)
                    if (!Test.TestTrue(TEXT("Each control is a visible lit tile in the baseline"),
                        Value.R > .004f && Value.G > .004f && Value.B > .004f))
                        return true;
                bActive = true;
                Capture.TextureTarget = EnabledOutput.Get();
                // Leave the physical lamp and its direct light unchanged. Only add the transmitted water radiance.
                Throw->Tick(0.f, true, Receivers[0].Position, Niches->GetFixtures());
                Warmup = 0;
                ReadyAt = GFrameCounter + 2;
                return false;
            }

            const FLinearColor Wet = Samples[0] - Base[0];
            constexpr float MinVisible = .002f;
            constexpr float ControlTolerance = .00075f;
            Test.TestTrue(TEXT("The refracted water path adds visible cyan radiation to the tile above the basin"),
                Wet.B > MinVisible && Wet.B > Wet.R + MinVisible && Wet.G > Wet.R + MinVisible);
            const auto Distance = [](FLinearColor A, FLinearColor B)
            {
                return FVector3f(A.R - B.R, A.G - B.G, A.B - B.B).GetAbsMax();
            };
            Test.TestTrue(TEXT("The above-water effect adds no light below the basin surface"),
                Distance(Samples[1], Base[1]) <= ControlTolerance);
            Test.TestTrue(TEXT("The above-water effect adds no light beyond the room face"),
                Distance(Samples[2], Base[2]) <= ControlTolerance);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UTextureRenderTarget2D> EnabledOutput;
        TUniquePtr<FrontRoomsPoolNicheScene::FState> Niches;
        TUniquePtr<FrontRoomsPoolNicheThrow::FState> Throw;
        FReadback Base{InPlace, FLinearColor::Transparent};
        uint64 ReadyAt;
        int32 Warmup = 0;
        bool bActive = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolNicheThrowRenderTest, "FrontRooms.Pool.NicheThrowRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolNicheThrowRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("HDR niche throw readback requires the graphics renderer."));
        return true;
    }

    constexpr TCHAR CausticPath[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/T_RouteNicheLongCaustic.T_RouteNicheLongCaustic");
    auto* Caustic = LoadObject<UTexture2DArray>(nullptr, CausticPath);
    if (!TestNotNull(TEXT("Generated long-wave caustic texture array"), Caustic)) return false;
#if WITH_EDITOR
    AddInfo(FString::Printf(TEXT("Caustic source: %lld x %lld, %d slices, %d mips. Initial checkerboard proxy: %d."),
        Caustic->Source.GetSizeX(), Caustic->Source.GetSizeY(), Caustic->Source.GetNumSlices(),
        Caustic->Source.GetNumMips(), Caustic->IsDefaultTexture()));
    FTextureCompilingManager::Get().FinishCompilation({Caustic});
    if (!TestFalse(TEXT("The caustic array finished and released its checkerboard proxy"), Caustic->IsDefaultTexture()))
        return false;
#endif
    AddInfo(FString::Printf(TEXT("Caustic RHI: %d x %d, %d slices, %d mips, sRGB %d."),
        Caustic->GetSizeX(), Caustic->GetSizeY(), Caustic->GetArraySize(), Caustic->GetNumMips(), Caustic->SRGB));
    if (!TestTrue(TEXT("The actual long ripple has 128 linear 128-pixel frames and a full eight-level mip chain"),
        Caustic->GetSizeX() == 128 && Caustic->GetSizeY() == 128 && Caustic->GetArraySize() == 128
        && Caustic->GetNumMips() == 8 && !Caustic->SRGB)) return false;

    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Tile = FrontRoomsPoolRouteMaterials::Load(FrontRoomsPoolRouteMaterials::EFinish::Field);
    if (!TestTrue(TEXT("The fixture uses the actual decoded pool tiles"), Plane && Tile)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Niche render fixture world"), World)) return false;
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
    if (!TestNotNull(TEXT("Niche render fixture actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    for (const auto& Receiver : Receivers)
    {
        auto* Surface = NewObject<UStaticMeshComponent>(Owner);
        Surface->SetupAttachment(Root);
        Surface->SetStaticMesh(Plane);
        Surface->SetMaterial(0, Tile);
        Surface->SetCastShadow(false);
        Surface->SetRelativeTransform(FTransform(FRotator(180., 0., 0.), Receiver.Position, FVector(.57, .57, 1.)));
        Surface->RegisterComponent();
    }

    // A fixed grazing light keeps all three test receivers visibly nonblack even with the water effect disabled.
    auto* Fixed = NewObject<UDirectionalLightComponent>(Owner);
    Fixed->SetupAttachment(Root);
    Fixed->SetMobility(EComponentMobility::Movable);
    Fixed->SetRelativeRotation(FRotator(63., 0., 0.));
    Fixed->SetIntensity(2.5f);
    Fixed->SetCastShadows(false);
    Fixed->SetIndirectLightingIntensity(0.f);
    Fixed->RegisterComponent();

    const auto Pool = WetRoom();
    auto Niches = MakeUnique<FrontRoomsPoolNicheScene::FState>();
    auto Throw = MakeUnique<FrontRoomsPoolNicheThrow::FState>();
    if (!TestTrue(TEXT("The fixture mounts two actual P2-A kit lamps and binds the generated niche throw pass"),
        Niches->Build(*Root, Pool, 1) && Niches->GetFixtures().Num() == 2 && Throw->Build(*Root, Pool)))
        return false;

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->SetRelativeLocationAndRotation(FVector(105., 105., -210.), FRotator(90., 0., 0.));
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
        Output->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
        Output->ClearColor = FLinearColor::Black;
        Output->UpdateResourceImmediate(true);
        return Output;
    };
    Capture->TextureTarget = MakeOutput();
    auto* EnabledOutput = MakeOutput();
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadNicheThrow>(*this, *World, *Capture, *EnabledOutput, MoveTemp(Niches), MoveTemp(Throw)));
    bHandedOff = true;
    return true;
}

#endif
