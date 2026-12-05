#include "FrontRoomsRelayRuntimeSmoke.h"

#if WITH_EDITOR
#include "FrontRoomsRelayRuntime.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"

namespace FrontRoomsRelayRuntimeSmoke
{
    bool Run(UWorld& World, FString& Error)
    {
        using namespace frontrooms::migration;
        namespace Relay = frontrooms::migration::relay;

        TArray<AActor*> Actors;
        ON_SCOPE_EXIT
        {
            for (int32 Index = Actors.Num() - 1; Index >= 0; --Index)
                if (IsValid(Actors[Index])) Actors[Index]->Destroy();
        };
        const auto Spawn = [&](FVector Position)
        {
            FActorSpawnParameters Params;
            Params.ObjectFlags |= RF_Transient;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Actor = World.SpawnActor<AActor>(Position, FRotator::ZeroRotator, Params);
            if (!Actor) return Actor;
            Actors.Add(Actor);
            auto* Root = NewObject<USceneComponent>(Actor, NAME_None, RF_Transient);
            Actor->AddInstanceComponent(Root);
            Actor->SetRootComponent(Root);
            Root->RegisterComponent();
            Actor->SetActorLocation(Position);
            return Actor;
        };
        const auto Fail = [&](const TCHAR* Message)
        {
            Error = Message;
            return false;
        };

        const FVector Origin(700000.0, 700000.0, 1000.0);
        AActor* Map = Spawn(Origin);
        AActor* Player = Spawn(Origin + FVector(150.0, 150.0, 0.0));
        AActor* Body = Spawn(Origin + FVector(150.0, 750.0, 0.0));
        AActor* Occluder = Spawn(Origin + FVector(150.0, 450.0, 160.0));
        if (!Map || !Player || !Body || !Occluder) return Fail(TEXT("Could not create Relay runtime test actors."));

        auto* Wall = NewObject<UBoxComponent>(Occluder, NAME_None, RF_Transient);
        Occluder->AddInstanceComponent(Wall);
        Wall->SetupAttachment(Occluder->GetRootComponent());
        Wall->SetBoxExtent(FVector(110.0, 1.0, 120.0), false);
        Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
        Wall->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        Wall->SetGenerateOverlapEvents(false);
        Wall->RegisterComponent();

        auto* Runtime = NewObject<UFrontRoomsRelayRuntimeComponent>(Map, NAME_None, RF_Transient);
        Map->AddInstanceComponent(Runtime);
        Runtime->RegisterComponent();

        float DoorCost = Relay::ShutOpening;
        bool bPlayerCanSeeThroughLite = false;
        bool bExitTest = false;
        FFrontRoomsRelayMapQueries Queries;
        Queries.IsLoaded = [](FIntPoint Cell) { return Cell.Y == 0 && Cell.X >= 0 && Cell.X <= 2; };
        Queries.Passage = [&](FIntPoint A, FIntPoint B)
        {
            if (A.Y != 0 || B.Y != 0 || FMath::Abs(A.X - B.X) != 1) return Relay::AcousticPassage{};
            return (A.X == 0 || B.X == 0) ? Relay::AcousticPassage{EdgeKind::Door, DoorCost}
                : Relay::AcousticPassage{EdgeKind::Open, 0.f};
        };
        Queries.LampLevel = [](FIntPoint Cell) { return Cell == FIntPoint(2, 0) ? .2f : 0.f; };
        Queries.IsPlayerSightLite = [&](const FHitResult& Hit) { return bPlayerCanSeeThroughLite && Hit.GetComponent() == Wall; };
        Queries.ExitLine = [&](FIntPoint Cell) -> TOptional<FFrontRoomsRelayExitLine>
        {
            if (!bExitTest || Cell != FIntPoint(0, 0)) return {};
            return FFrontRoomsRelayExitLine{FIntPoint(1, 0), Player->GetActorLocation(), FVector::RightVector};
        };

        Runtime->BindMap(Map, MoveTemp(Queries));
        Runtime->ArmFloor(1, true);
        int32 Heard = 0, Parked = 0, Called = 0;
        Runtime->OnNoiseHeard.AddLambda([&](const FFrontRoomsRelayNoise&) { ++Heard; });
        Runtime->OnRigParked.AddLambda([&](AActor* Actor) { if (Actor == Body) ++Parked; });
        Runtime->OnPolicyEvent.AddLambda([&](const Relay::Event& Event) { if (Event.kind == Relay::EventKind::Called) ++Called; });
        ON_SCOPE_EXIT
        {
            Runtime->OnNoiseHeard.Clear();
            Runtime->OnRigParked.Clear();
            Runtime->OnPolicyEvent.Clear();
            Runtime->BindMap(nullptr, {});
        };

        FFrontRoomsRelayRigFrame Rig;
        Rig.Feet = Body->GetActorLocation();
        Rig.HeadForward = Rig.BodyForward = -FVector::RightVector;
        if (Runtime->CommitPlacement(Body, Rig) || Runtime->ReportDevice(Player->GetActorLocation(), TEXT("test")) ||
            !Runtime->ReadDirector().hasQueuedDevice) return Fail(TEXT("Relay materialized or dispatched before the station gate."));
        Runtime->HoldFirstCall(false);
        if (!Runtime->CommitPlacement(Body, Rig) || Called != 1 || !Body->IsHidden() || Body->GetActorEnableCollision() ||
            Runtime->IsReleased() || Runtime->ReportNoise(Player->GetActorLocation(), Relay::NoiseKind::Glass).Hearing.result != Relay::Hearing::Deaf)
            return Fail(TEXT("An Arrive rig escaped its concealed, deaf state."));

        Rig.State = EFrontRoomsRelayRigState::Listen;
        if (!Runtime->UpdateRig(Rig) || Body->IsHidden() || !Body->GetActorEnableCollision())
            return Fail(TEXT("An arrived Relay did not enable its rig and body."));
        FFrontRoomsRelayPlayerFrame View;
        View.Actor = Player;
        View.Feet = Player->GetActorLocation();
        View.Eye = View.Feet + FVector::UpVector * 160.0;
        View.Forward = FVector::RightVector;
        View.ReferenceFarCm = 2500.0;
        Runtime->Advance(.11f, 1, View);
        if (!Runtime->ReadSight().bRelaySeesPlayer || !Runtime->ReadSight().IsPerceived() || Runtime->ReadDirector().pressure <= 0.f)
            return Fail(TEXT("Clear real-sight rays did not produce Relay sight and the player's lit perception."));

        Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Runtime->Advance(.11f, 1, View);
        if (Runtime->ReadSight().bRelaySeesPlayer || Runtime->ReadSight().bPlayerSeesRelay)
            return Fail(TEXT("A registered visibility obstacle did not block both view directions."));
        bPlayerCanSeeThroughLite = true;
        Runtime->Advance(.11f, 1, View);
        if (Runtime->ReadSight().bRelaySeesPlayer || !Runtime->ReadSight().bPlayerSeesRelay)
            return Fail(TEXT("The player's lite pass-through must not grant Relay sight through that leaf."));

        const FVector Noise = Player->GetActorLocation();
        const auto Closed = Runtime->ReportNoise(Noise, Relay::NoiseKind::Ease).Hearing;
        if (Closed.result != Relay::Hearing::OutOfRange || Closed.route.metres != 15.f || Heard != 0)
            return Fail(TEXT("A shut streamed edge did not apply its original nine-metre opening cost."));
        DoorCost = 0.f;
        const auto Open = Runtime->ReportNoise(Noise, Relay::NoiseKind::Ease).Hearing;
        if (Open.result != Relay::Hearing::Heard || Open.route.metres != 6.f || Heard != 1)
            return Fail(TEXT("The reopened streamed edge was not re-read for the next noise."));

        bExitTest = true;
        if (Runtime->ReportNoise(Noise + FVector::RightVector * 6.0, Relay::NoiseKind::Glass).Hearing.result != Relay::Hearing::Deaf ||
            Runtime->ReportNoise(Noise + FVector::RightVector * 5.0, Relay::NoiseKind::Ease).Hearing.result != Relay::Hearing::Heard)
            return Fail(TEXT("Relay hearing did not respect the EXIT door's original five-centimetre threshold."));

        Runtime->Park();
        if (Runtime->ReadDirector().phase != Relay::Phase::Dormant || Runtime->IsReleased() ||
            Parked != 1 || !Body->IsHidden() || Body->GetActorEnableCollision())
            return Fail(TEXT("Parking did not disarm the floor or detach and hide its Relay rig."));
        return true;
    }
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayRuntimeTest, "FrontRooms.Relay.Runtime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayRuntimeTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    FString Error;
    if (FrontRoomsRelayRuntimeSmoke::Run(*World, Error)) return true;
    AddError(Error);
    return false;
}
#endif
