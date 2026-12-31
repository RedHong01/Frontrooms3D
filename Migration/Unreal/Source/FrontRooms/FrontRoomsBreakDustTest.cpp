#include "FrontRoomsBreakDust.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsDoorBreakKits.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsStreamedWindow.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CoreDelegates.h"

namespace
{
    using FDust = UFrontRoomsBreakDust;
    using ELayer = FDust::ELayer;

    const FDust* DustOf(const AActor& Owner)
    {
        return Owner.FindComponentByClass<UFrontRoomsBreakDust>();
    }

    bool Shows(const AActor& Owner, ELayer Layer)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Owner);
        return Parts.ContainsByPredicate([Layer](const UStaticMeshComponent* Part)
            { return Part->IsVisible() && Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == FDust::MeshName(Layer); });
    }

    // Where the bodies of a layer lie, in the opening's own frame.
    TArray<FVector> Places(const AActor& Owner, ELayer Layer)
    {
        TArray<FVector> Result;
        if (const auto* Dust = DustOf(Owner))
            for (const auto& Body : Dust->ShownForTest(Layer)) if (Body.A.W > 0.f) Result.Emplace(Body.A.X, Body.A.Y, Body.A.Z);
        return Result;
    }

    // A world of its own: a floor, and a cupboard on the side the leaf or the glass goes to.
    struct FRoom
    {
        UWorld* World = nullptr;

        explicit FRoom(double CupboardFrom, bool bAlongY)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Box(FVector(0., 0., -10.), FVector(600., 600., 10.));
            const FVector Middle(50., CupboardFrom + 30., 60.), Half(90., 30., 60.);
            Box(bAlongY ? Middle : FVector(Middle.Y, 0., Middle.Z), bAlongY ? Half : FVector(Half.Y, Half.X, Half.Z));
            World->InitializeActorsForPlay(FURL{}, false);
            World->GetWorldSettings()->NotifyBeginPlay();        // without a game mode nobody else does, and then no actor ticks
            World->BeginPlay();
        }

        ~FRoom()
        {
            // The engine's buoyancy manager still holds results of this world's physics; it lets go of them only here.
            World->EndPlay(EEndPlayReason::Quit);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        void Box(FVector Middle, FVector Half) const
        {
            auto* Actor = World->SpawnActor<AActor>();
            auto* Shape = NewObject<UBoxComponent>(Actor);
            Actor->SetRootComponent(Shape);
            Shape->SetBoxExtent(Half);
            Shape->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Shape->RegisterComponent();
            Actor->SetActorLocation(Middle);
        }

        // An actor ticks once per engine frame, however often its world does.
        void Tick(float Seconds) const
        {
            World->Tick(LEVELTICK_All, Seconds);
            ++GFrameCounter;
        }

        // Ticks until the actor has nothing left to do; how long that took, or a negative number.
        float Rest(const AActor& Actor, float Limit) const
        {
            constexpr float Step = 1.f / 30.f;
            for (float Clock = 0.f; Clock < Limit; Clock += Step)
            {
                Tick(Step);
                if (!Actor.IsActorTickEnabled()) return Clock;
            }
            return -1.f;
        }

        // What another thread works out needs real time, however many ticks go by.
        bool Wait(TFunctionRef<bool()> Done) const
        {
            for (int32 Try = 0; Try < 500 && !Done(); ++Try)
            {
                FPlatformProcess::Sleep(.01f);
                FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
                Tick(1.f / 60.f);
            }
            return Done();
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorBreakDustTest, "FrontRooms.Doors.BreakDust",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorBreakDustTest::RunTest(const FString& Parameters)
{
    if (!FDust::IsWanted()) { AddInfo(TEXT("This run draws nothing.")); return true; }
    constexpr double Cupboard = 125.;
    FRoom Room(Cupboard, true);
    auto* Door = Room.World->SpawnActor<AFrontRoomsStreamedDoor>();
    Door->InitializeDoor({}, nullptr, {});
    if (!TestTrue(TEXT("The authored lobby door"), Door->HasAuthoredAppearance())) return false;
    const FVector Attacker(50., -120., 0.);                          // the leaf bursts away from here, to the cupboard

    Door->AlignRelaySwing(Attacker);
    for (int32 Blow = 0; Blow < 5; ++Blow)
    {
        TestTrue(TEXT("The blow lands"), Door->StrikeForRelay(Blow, 5));
        for (int32 Frame = 0; Frame < 12; ++Frame) Room.Tick(1.f / 30.f);
        if (Blow == 1) TestTrue(TEXT("The first split sheds grit"), Shows(*Door, ELayer::Grains));
        if (Blow == 3) TestTrue(TEXT("and crumbs of the leaf"), Shows(*Door, ELayer::Crumbs));
    }
    TestTrue(TEXT("The leaf breaks"), Door->BreakForRelay(Attacker));
    for (int32 Frame = 0; Frame < 6; ++Frame) Room.Tick(1.f / 30.f);
    TestTrue(TEXT("Dust hangs in the broken doorway"), Shows(*Door, ELayer::Haze));

    const float Seconds = Room.Rest(*Door, 25.f);
    TestTrue(FString::Printf(TEXT("Everything comes to rest (%.1f s)"), Seconds), Seconds > 0.f);
    TestFalse(TEXT("Nothing is left in the air"), Shows(*Door, ELayer::Grains) || Shows(*Door, ELayer::Haze));
    TestNotNull(TEXT("The grit stays on the floor as a film"), Door->FindComponentByClass<UDecalComponent>());

    for (const ELayer Layer : {ELayer::Crumbs, ELayer::Slivers})
    {
        const auto Resting = Places(*Door, Layer);
        TestTrue(TEXT("Crumbs and slivers stay where they fell"), Resting.Num() > 20);
        for (const FVector& At : Resting)
        {
            const double Ahead = At.Y * Door->GetActorQuat().GetRightVector().Y;
            if (At.Z > -1. && At.Z < 6. && !(Ahead > Cupboard && FMath::Abs(At.X - 50.) < 60.)) continue;
            AddError(FString::Printf(TEXT("A piece rests in the air or inside the cupboard: %s"), *At.ToCompactString()));
            break;
        }
    }

    // The same broken door streamed in again: no show, only what lies there.
    const auto Saved = Door->CaptureStreamedRest();
    Door->Destroy();
    auto* Again = Room.World->SpawnActor<AFrontRoomsStreamedDoor>();
    Again->InitializeDoor({}, nullptr, Saved);
    TestTrue(TEXT("A door that streams in broken has its crumbs"), Room.Wait([&] { return Shows(*Again, ELayer::Crumbs); }));
    TestTrue(TEXT("already at rest"), Room.Rest(*Again, 1.f) >= 0.f);
    TestFalse(TEXT("and without flying grit"), Shows(*Again, ELayer::Grains) || Shows(*Again, ELayer::Haze));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowBitsTest, "FrontRooms.Windows.GlassBits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowBitsTest::RunTest(const FString& Parameters)
{
    if (!FDust::IsWanted()) { AddInfo(TEXT("This run draws nothing.")); return true; }
    FRoom Room(400., false);
    const auto Spawn = [&Room](const FFrontRoomsWindowRest& Rest)
    {
        auto* Window = Room.World->SpawnActor<AFrontRoomsStreamedWindow>();
        Window->InitializeWindow({}, Rest, true, false, false, false);
        return Window;
    };
    FFrontRoomsWindowRest Rest;
    Rest.seed = 4242;
    Rest.rotation = 64.2f;
    auto* Window = Spawn(Rest);
    constexpr auto Pane = EFrontRoomsWindowTarget::Pane;
    TestTrue(TEXT("The pane is struck"), Window->BeginInteraction(Pane, FVector(0., 0., 162.), FVector(-100., 0., 162.), FVector::ForwardVector));
    Window->AdvanceInteraction(Pane, .40f);
    TestTrue(TEXT("The first crack sheds chips"), Room.Wait([&] { return Shows(*Window, ELayer::Glass); }));
    const int32 First = Places(*Window, ELayer::Glass).Num();
    TestEqual(TEXT("11 chips and 16 grains of powder"), First, 27);
    TestTrue(TEXT("They come to rest"), Room.Rest(*Window, 8.f) >= 0.f);
    for (const FVector& At : Places(*Window, ELayer::Glass))
        if (At.Z > 36.) { AddError(TEXT("A chip hangs in the air: ") + At.ToCompactString()); break; }

    // Streamed out and in again: the same chips at the same places.
    auto Places1 = Places(*Window, ELayer::Glass);
    const auto Saved = Window->CaptureStreamedRest();
    Window->Destroy();
    Window = Spawn(Saved);
    TestTrue(TEXT("A cracked pane streams in with its chips"), Room.Wait([&] { return Shows(*Window, ELayer::Glass); }));
    const auto Places2 = Places(*Window, ELayer::Glass);
    TestTrue(TEXT("where they fell"), Places1.Num() == Places2.Num());
    for (int32 Index = 0; Index < FMath::Min(Places1.Num(), Places2.Num()); ++Index)
        if (!Places1[Index].Equals(Places2[Index], .05))
        {
            AddError(FString::Printf(TEXT("A chip has moved: %s, %s"), *Places1[Index].ToCompactString(), *Places2[Index].ToCompactString()));
            break;
        }

    TestTrue(TEXT("The cracked pane is struck again"), Window->BeginInteraction(Pane, FVector(0., 0., 162.), FVector(-100., 0., 162.), FVector::ForwardVector));
    Window->AdvanceInteraction(Pane, .40f);
    for (int32 Frame = 0; Frame < 3; ++Frame) Room.Tick(1.f / 60.f);
    // 18 more chips, 3 crumbs of the crushed middle, 10 glints on the sill
    TestEqual(TEXT("The second crack adds its own"), Places(*Window, ELayer::Glass).Num(), First + 18 + 3 + 10);
    Window->AdvanceInteraction(Pane, .60f);
    if (!TestTrue(TEXT("The pane falls"), Window->IsOpen())) return false;
    TestTrue(TEXT("All of it comes to rest"), Room.Rest(*Window, 12.f) >= 0.f);
    // 30 grains of powder, 50 glints on the breaker's side, 20 off the teeth, 150 off the shards
    TestEqual(TEXT("and every shard has shed its crumbs"), Places(*Window, ELayer::Glass).Num(), First + 31 + 250);
    return true;
}

namespace
{
    // The pursuer breaks a door in the running game: nothing may be read from the disk while the blows fall. First the nearest
    // wooden one, then the nearest of steel, if one stands in the part of the map that is there.
    class FQuietBlows final : public IAutomationLatentCommand
    {
    public:
        explicit FQuietBlows(FAutomationTestBase& InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 150.)
        {
            Handle = FCoreDelegates::OnSyncLoadPackage.AddLambda([this](const FString& Name) { if (bWatching) Loaded.AddUnique(Name); });
        }
        ~FQuietBlows() override { FCoreDelegates::OnSyncLoadPackage.Remove(Handle); }

        bool Update() override
        {
            if (FPlatformTime::Seconds() > Deadline) { Test.AddError(FString::Printf(TEXT("Timed out at step %d."), Step)); return true; }
            UWorld* World = nullptr;
            for (const auto& Context : GEngine->GetWorldContexts())
                if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay()) World = Context.World();
            if (!World || !World->GetGameInstance()) return false;
            if (Step == 0)
            {
                const auto* Player = World->GetFirstPlayerController();
                const FVector Eye = Player && Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : FVector::ZeroVector;
                double Nearest = UE_BIG_NUMBER;
                for (TActorIterator<AFrontRoomsStreamedDoor> It(World); It; ++It)
                {
                    const double Away = FVector::DistSquared2D(It->GetActorLocation(), Eye);
                    if (Away >= Nearest || It->UsesSteelBreakFamily() != bSteel || !It->HasAuthoredAppearance() || !It->RelayMayBreak() || It->IsRunGoal() ||
                        It->GetRelayDamageStage() > 0) continue;
                    Nearest = Away;
                    Door = *It;
                }
                if (!Door.IsValid())
                {
                    if (bSteel) Test.AddInfo(TEXT("No steel door near the start."));
                    return bSteel;
                }
                Step = 1;
                Until = FPlatformTime::Seconds() + 8.;                 // the map is still arriving
                return false;
            }
            auto* Struck = Door.Get();
            if (!Struck) { Test.AddError(TEXT("The door left the map.")); return true; }
            const auto* Kits = World->GetGameInstance()->GetSubsystem<UFrontRoomsDoorBreakKits>();
            if (Step == 1)
            {
                if (FPlatformTime::Seconds() < Until || Kits->IsLoading()) return false;
                Struck->AlignRelaySwing(Struck->GetActorLocation() + Struck->GetActorRightVector() * 150.);
                bWatching = true;
            }
            // One blow a quarter of a second, then the leaf goes.
            if (FPlatformTime::Seconds() < Until) return false;
            Until = FPlatformTime::Seconds() + .25;
            const int32 Blow = Step++ - 1;
            if (Blow < 5) Test.TestTrue(TEXT("The blow lands"), Struck->StrikeForRelay(Blow, 5));
            else if (Blow == 5)
                Test.TestTrue(TEXT("The leaf breaks"), Struck->BreakForRelay(Struck->GetActorLocation() + Struck->GetActorRightVector() * 150.));
            if (Blow < 12) return false;
            bWatching = false;
            if (FDust::IsWanted()) Test.TestTrue(TEXT("The broken leaf shed its dust"), DustOf(*Struck) != nullptr);
            Test.TestEqual(FString(bSteel ? TEXT("Steel") : TEXT("Wooden")) + TEXT(" door, packages read from the disk during the blows: ") +
                FString::Join(Loaded, TEXT(", ")), Loaded.Num(), 0);
            if (bSteel) return true;
            bSteel = true;
            Loaded.Reset();
            Door.Reset();
            Step = 0;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline, Until = 0.;
        FDelegateHandle Handle;
        TArray<FString> Loaded;
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        int32 Step = 0;
        bool bWatching = false, bSteel = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorBreakLoadsTest, "FrontRooms.Doors.Play.BreakLoads",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorBreakLoadsTest::RunTest(const FString& Parameters)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FQuietBlows>(*this));
    return true;
}

#endif
