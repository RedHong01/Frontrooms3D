#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP3Mode.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3V4LampFrameClockTest, "FrontRooms.Structures.SP3.V4LampFrameClock",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3V4LampFrameClockTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Isolated native SP3 game world"), World)) return false;
    auto* Game = NewObject<UGameInstance>(GEngine);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.OwningGameInstance = Game;
    Context.SetCurrentWorld(World);
    World->SetGameInstance(Game);
    Game->Init();
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        Game->Shutdown();
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsStructuresSP3Mode::StaticClass();
    const FURL URL;
    if (!TestTrue(TEXT("Native SP3 mode starts through the normal world path"), World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode = World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>();
    if (!TestNotNull(TEXT("Native SP3 mode available"), Mode)) return false;
    const auto& Plate = Mode->GetDistrict();
    if (!TestTrue(TEXT("Native authored fixture plate built"), Plate.Lighting.IsValid()))
    {
        AddError(Plate.Error);
        return false;
    }
    World->BeginPlay();
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!TestNotNull(TEXT("Native SP3 controller"), Controller)) return false;
    Mode->RestartPlayer(Controller);
    auto* Walker = Cast<AFrontRoomsSP3Walker>(Controller->GetPawn());
    if (!TestNotNull(TEXT("Native SP3 walker"), Walker)) return false;
    Mode->Step(*Walker, 4);
    if (!TestEqual(TEXT("The real SP3 walker is parked at Unity stop 04"), Mode->GetStop(), 4)) return false;

    const UInstancedStaticMeshComponent* Lens = nullptr;
    for (const auto& Component : Plate.Components)
    {
        const auto* Batch = Cast<UInstancedStaticMeshComponent>(Component.Get());
        if (Batch && Batch->GetStaticMesh() && Batch->GetStaticMesh()->GetFName() == TEXT("Troffer_L03_Lens"))
        {
            Lens = Batch;
            break;
        }
    }
    if (!TestNotNull(TEXT("Real imported L03 lens instances"), Lens)) return false;
    struct FViewLamp
    {
        const USpotLightComponent* Spot = nullptr;
        int32 LensIndex = INDEX_NONE;
        float Peak = 0.f;
    };
    const auto FindLamp = [&](FVector Position)
    {
        FViewLamp Lamp;
        for (const auto& Component : Plate.Components)
        {
            const auto* Spot = Cast<USpotLightComponent>(Component.Get());
            if (Spot && Spot->GetComponentLocation().Equals(Position, .02))
            {
                Lamp.Spot = Spot;
                Lamp.Peak = Spot->Intensity;
                break;
            }
        }
        for (int32 Index = 0; Index < Lens->GetInstanceCount(); ++Index)
        {
            FTransform Pose;
            if (Lens->GetInstanceTransform(Index, Pose, true) &&
                FVector::DistSquared2D(Pose.GetLocation(), Position) < .02 * .02 &&
                FMath::Abs(Pose.GetLocation().Z - Position.Z) < 7.)
            {
                Lamp.LensIndex = Index;
                break;
            }
        }
        return Lamp;
    };
    const auto Late = FindLamp(FVector(1380, 4350, 1454));
    const auto Early = FindLamp(FVector(1680, 4350, 1454));
    const auto Steady = FindLamp(FVector(1680, 4050, 1454));
    for (const auto& Lamp : {Late, Early, Steady})
        if (!TestTrue(TEXT("Original V4 fixture and its mounted lens share the authored location"),
            Lamp.Spot && Lamp.Peak > 0.f && Lamp.LensIndex != INDEX_NONE &&
            Lens->PerInstanceSMCustomData.IsValidIndex(3 * Lamp.LensIndex + 2))) return false;

    const auto LensEmission = [&](const FViewLamp& Lamp)
    {
        const int32 Index = 3 * Lamp.LensIndex;
        return FVector(Lens->PerInstanceSMCustomData[Index], Lens->PerInstanceSMCustomData[Index + 1],
            Lens->PerInstanceSMCustomData[Index + 2]);
    };
    const auto IsDark = [&](const FViewLamp& Lamp)
    {
        return !Lamp.Spot->IsVisible() && LensEmission(Lamp).IsNearlyZero(.0001);
    };
    const auto IsStrike = [&](const FViewLamp& Lamp)
    {
        const FVector Emission = LensEmission(Lamp);
        return Lamp.Spot->IsVisible() && FMath::IsNearlyEqual(Lamp.Spot->Intensity / Lamp.Peak, .8f, .001f) &&
            Emission.X > 0. && Emission.Y > 0. && Emission.Z > 0.;
    };

    // The pinned Unity 6000.6.3f1 stop-04 frame held the original view for fifteen 60 Hz updates.
    // Advance the real game mode at that cadence without consulting a wall clock or ticking physics.
    constexpr float StepSeconds = 1.f / 60.f;
    const double InitialWorldSeconds = World->GetTimeSeconds();
    const bool bReduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
    int32 Frame = 0;
    const auto AdvanceTo = [&](int32 Target)
    {
        while (Frame < Target)
        {
            Mode->Tick(StepSeconds);
            ++Frame;
        }
    };
    AdvanceTo(15);
    const double SteadyGain = Steady.Spot->Intensity / Steady.Peak;
    TestTrue(TEXT("Source photograph at 0.25 s has two dark V4 lamps and an illuminated steady control"),
        IsDark(Late) && IsDark(Early) && Steady.Spot->IsVisible() && LensEmission(Steady).X > 0. &&
        FMath::IsNearlyEqual(SteadyGain, .999335, .001));
    AddInfo(FString::Printf(TEXT("SP3 stop 04 at %.3f s, world %.6f s: ordinal 180 direct %d lens %s, "
        "ordinal 181 direct %d lens %s, steady direct gain %.5f"),
        double(Frame * StepSeconds), World->GetTimeSeconds(), Late.Spot->IsVisible(), *LensEmission(Late).ToString(),
        Early.Spot->IsVisible(), *LensEmission(Early).ToString(), SteadyGain));

    AdvanceTo(246);
    TestTrue(TEXT("Both original Dead fixtures stay dark just before 4.10982 s"), IsDark(Late) && IsDark(Early));
    AdvanceTo(247);
    TestTrue(TEXT("Ordinal 181 strikes at the first eligible frame and ordinal 180 stays dark"),
        IsDark(Late) && (bReduceFlashing ? IsDark(Early) : IsStrike(Early)));
    AdvanceTo(270);
    TestTrue(TEXT("The two authored strikes have a dark interval"), IsDark(Late) && IsDark(Early));
    AdvanceTo(274);
    TestTrue(TEXT("Ordinal 180 strikes at the first frame after 4.55702 s"),
        IsDark(Early) && (bReduceFlashing ? IsDark(Late) : IsStrike(Late)));
    TestTrue(TEXT("The steady lamp's original phase advances even when flashes are suppressed"),
        FMath::Abs(Steady.Spot->Intensity / Steady.Peak - SteadyGain) > .01);
    TestEqual(TEXT("Fixture time advanced from the frame deltas alone"), World->GetTimeSeconds(), InitialWorldSeconds);
    return true;
}

#endif
