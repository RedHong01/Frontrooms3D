#include "FrontRoomsPoolRouteWorld.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsPoolRingRuntime.hpp"

namespace
{
    namespace Rings = frontrooms::migration::pool_rings;
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::pool::CellTerrain;
    using frontrooms::migration::pool::Connector;
    using FrontRoomsPoolRoute::FCell;

    constexpr double CellCm = 300.;
    constexpr float DeltaSeconds = .025f;
    const FName RippleMotionOverride(TEXT("FrontRooms.PoolRouteRippleContact"));

    struct FShore
    {
        FIntPoint DryCell;
        FIntPoint WetCell;
        FVector Feet;
        FVector Direction;
    };

    bool IsFlat(const CellTerrain& Terrain)
    {
        return Terrain.connector == Connector::None && FMath::IsNearlyZero(Terrain.slopeX) &&
            FMath::IsNearlyZero(Terrain.slopeZ);
    }

    TOptional<FShore> FindShore(AFrontRoomsPoolRouteWorld& Route, const AFrontRoomsPoolRouteWalker& Walker)
    {
        const auto* Plan = Route.CurrentPlan();
        const auto* Collision = FindObjectFast<UDynamicMeshComponent>(
            &Route, TEXT("RouteWalkableCollision"));
        for (const auto& Edge : Plan->Edges)
        {
            if (Edge.Kind != EdgeKind::Open) continue;
            const FCell* Dry = Plan->FindCell(Edge.A);
            const FCell* Wet = Plan->FindCell(Edge.B);
            if (!Dry || !Wet || Dry->Terrain.HasWater() == Wet->Terrain.HasWater()) continue;
            if (Dry->Terrain.HasWater()) Swap(Dry, Wet);
            if (!IsFlat(Dry->Terrain) || !IsFlat(Wet->Terrain)) continue;
            const float Depth = Wet->Terrain.waterY - Wet->Terrain.floorY;
            const float Drop = Dry->Terrain.floorY - Wet->Terrain.floorY;
            if (Depth < .08f || Depth >= .45f || Drop < 0.f || Drop > .25f) continue;

            const FVector Travel(static_cast<double>(Wet->Coord.Y - Dry->Coord.Y),
                static_cast<double>(Wet->Coord.X - Dry->Coord.X), 0.);
            // Seed only the dry starting mark. The possessed walker crosses the physical floor through its movement tick.
            const FVector LocalStart((Dry->Coord.Y + .5) * CellCm, (Dry->Coord.X + .5) * CellCm,
                Dry->Terrain.floorY * 100.);
            const FTransform& Transform = Route.GetActorTransform();
            const FVector Start = Transform.TransformPosition(LocalStart + Travel * 85.);
            FHitResult Hit;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(Scene4RippleShore), false, &Walker);
            if (Route.GetWorld()->LineTraceSingleByChannel(Hit, Start + FVector::UpVector * 14.,
                    Start - FVector::UpVector * 14., ECC_Pawn, Query) &&
                Hit.GetComponent() == Collision && Hit.ImpactPoint.Equals(Start, 1.))
                return FShore{Dry->Coord, Wet->Coord, Hit.ImpactPoint, Transform.TransformVectorNoScale(Travel)};
        }
        return {};
    }

    class FRunPoolRippleContact final : public IAutomationLatentCommand
    {
    public:
        FRunPoolRippleContact(FAutomationTestBase& InTest, UWorld& InWorld, UGameInstance& InGame,
            AFrontRoomsPoolRouteWorld& InRoute, APlayerController& InController, AFrontRoomsPoolRouteWalker& InWalker,
            IConsoleVariable& InMotion, FShore InShore)
            : Test(InTest), World(InWorld), Game(InGame), Route(InRoute), Controller(InController), Walker(InWalker),
            Motion(InMotion), Shore(InShore)
        {
            Motion.Set(1.f, ECVF_SetByConsole, RippleMotionOverride);
        }

        ~FRunPoolRippleContact() override
        {
            Motion.Unset(ECVF_SetByConsole, RippleMotionOverride);
            World.EndPlay(EEndPlayReason::Quit);
            Game.Shutdown();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            NextFrame = GFrameCounter + 1;
            if (Phase == EPhase::Walk) Walker.AddMovementInput(Shore.Direction, 1.f, true);
            World.Tick(LEVELTICK_All, DeltaSeconds);
            ++Frames;

            const auto* State = Route.CurrentWaterRipples();
            if (!Test.TestNotNull(TEXT("The directly ticked route owns the real water contact state"), State)) return true;
            switch (Phase)
            {
            case EPhase::Prime:
                if (Frames < 8) return false;
                if (!CheckBodies(*State, true) ||
                    !Test.TestTrue(TEXT("Standing on the traced dry shore produces no ring"), State->Slots().empty())) return true;
                Go(EPhase::Walk);
                return false;

            case EPhase::Walk:
                for (const auto& Slot : State->Slots())
                    if (Slot.agitation > 0.f && Slot.age < .08f)
                    {
                        Direct = Slot;
                        Walker.GetCharacterMovement()->StopMovementImmediately();
                        const FVector Feet = Walker.GetActorLocation() - FVector::UpVector *
                            Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                        const FVector Local = Route.GetActorTransform().InverseTransformPosition(Feet);
                        const FIntPoint Cell(FMath::FloorToInt(Local.Y / CellCm), FMath::FloorToInt(Local.X / CellCm));
                        const auto* Body = BodyAt(*State, Slot.waterId);
                        if (!Test.TestTrue(TEXT("Walking the physical shore emits a shallow ring in the authored wet cell"),
                            Body && Cell == Shore.WetCell && Slot.radius == .04f && Slot.volume > 0.f &&
                            FMath::Abs(Feet.Y * .01 - Slot.x) < .16 && FMath::Abs(Feet.X * .01 - Slot.z) < .16 &&
                            Feet.Z * .01 < Body->surfaceY)) return true;
                        Go(EPhase::Echo);
                        return false;
                    }
                if (Frames < 95) return false;
                Test.AddError(FString::Printf(TEXT("No walking ripple from shore %s into %s at pawn %s."),
                    *Shore.DryCell.ToString(), *Shore.WetCell.ToString(), *Walker.GetActorLocation().ToString()));
                return true;

            case EPhase::Echo:
                if (const auto* Body = BodyAt(*State, Direct.waterId))
                    for (const auto& Slot : State->Slots())
                        if (IsEcho(Slot, *Body))
                        {
                            Test.AddInfo(FString::Printf(TEXT("Wet cell %s: direct %.4f,%.4f, wall echo %.4f,%.4f at %.3f s."),
                                *Shore.WetCell.ToString(), Direct.x, Direct.z, Slot.x, Slot.z, Slot.age));
                            const auto* Original = FindDirect(*State);
                            if (!Test.TestNotNull(TEXT("The original ring remains present when its echo reaches the cell"), Original))
                                return true;
                            BeforeFreeze = *Original;
                            FrozenClock = State->ClockSeconds();
                            Motion.Set(0.f, ECVF_SetByConsole, RippleMotionOverride);
                            Go(EPhase::Freeze);
                            return false;
                        }
                if (Frames < 90) return false;
                Test.AddError(TEXT("The real walking ripple never acquired its source wall echo."));
                return true;

            case EPhase::Freeze:
                if (Frames == 10)
                {
                    const auto* Frozen = FindDirect(*State);
                    if (!Test.TestTrue(TEXT("Reduce Motion freezes the true route clock and fades ring volume in place"),
                        State->ClockSeconds() == FrozenClock && Frozen && Frozen->age == BeforeFreeze.age &&
                        FMath::IsNearlyEqual(Frozen->volume, BeforeFreeze.volume * .75f, 1e-7f))) return true;
                }
                if (Frames < 42) return false;
                if (!Test.TestTrue(TEXT("Frozen ripples clear after a second while the clock stays fixed"),
                    State->ClockSeconds() == FrozenClock && State->Slots().empty())) return true;
                Motion.Set(1.f, ECVF_SetByConsole, RippleMotionOverride);
                Go(EPhase::Resume);
                return false;

            case EPhase::Resume:
                if (!State->Slots().empty())
                {
                    Test.TestTrue(TEXT("The real ripple clock resumes after restoring motion"), State->ClockSeconds() > FrozenClock);
                    const double Clock = State->ClockSeconds();
                    Route.ChangeVariant(Controller);
                    const auto* Changed = Route.CurrentWaterRipples();
                    if (!Test.TestTrue(TEXT("The normal A/B route switch clears prior sheets and waves and preserves the clock"),
                        Route.CurrentPlan() && Route.CurrentPlan()->Variant == 1 && Changed &&
                        Changed->SelectedBodies().empty() && Changed->Slots().empty() && Changed->ClockSeconds() == Clock))
                        return true;
                    Go(EPhase::Variant);
                    return false;
                }
                if (Frames < 150) return false;
                Test.AddError(TEXT("The possessed player did not disturb the shallow water again after thaw."));
                return true;

            case EPhase::Variant:
                CheckBodies(*State, false);
                Test.TestTrue(TEXT("Variant B registers its own sheets without a leftover wave"), State->Slots().empty());
                return true;
            }
            return true;
        }

    private:
        enum class EPhase { Prime, Walk, Echo, Freeze, Resume, Variant };

        void Go(EPhase To)
        {
            Phase = To;
            Frames = 0;
        }

        bool CheckBodies(const Rings::RouteState& State, bool bCheckShore)
        {
            const auto Active = State.SelectedBodies();
            if (!Test.TestEqual(TEXT("The real route keeps twelve selected optical water cells"),
                static_cast<int32>(Active.size()), static_cast<int32>(Rings::BodyLimit))) return false;
            bool bShoreSelected = !bCheckShore;
            const auto& Transform = Route.GetActorTransform();
            const auto* Plan = Route.CurrentPlan();
            for (const auto& Body : Active)
            {
                const FVector WorldMin(Body.minZ * 100., Body.minX * 100., Body.surfaceY * 100.);
                const FVector LocalMin = Transform.InverseTransformPosition(WorldMin);
                const FIntPoint Coord(FMath::RoundToInt(LocalMin.Y / CellCm), FMath::RoundToInt(LocalMin.X / CellCm));
                const FCell* Cell = Plan->FindCell(Coord);
                if (!Test.TestTrue(TEXT("Selected rectangles match native planned horizontal water"),
                    Cell && Cell->Terrain.HasWater() &&
                    FMath::IsNearlyEqual(Body.maxX - Body.minX, 3.f, .0001f) &&
                    FMath::IsNearlyEqual(Body.maxZ - Body.minZ, 3.f, .0001f) &&
                    FMath::IsNearlyEqual(LocalMin.Z, Cell->Terrain.waterY * 100., .001))) return false;
                bShoreSelected |= Coord == Shore.WetCell;
            }
            return Test.TestTrue(TEXT("The nearby source shore is selected"), bShoreSelected);
        }

        static const Rings::WaterBody* BodyAt(const Rings::RouteState& State, int32 Id)
        {
            for (const auto& Body : State.SelectedBodies())
                if (Body.id == Id) return &Body;
            return nullptr;
        }

        const Rings::Slot* FindDirect(const Rings::RouteState& State) const
        {
            for (const auto& Slot : State.Slots())
                if (Slot.waterId == Direct.waterId && Slot.agitation > 0.f && Slot.x == Direct.x && Slot.z == Direct.z)
                    return &Slot;
            return nullptr;
        }

        bool IsEcho(const Rings::Slot& Slot, const Rings::WaterBody& Body) const
        {
            if (Slot.waterId != Direct.waterId || Slot.agitation != 0.f || Slot.age <= Direct.age ||
                !FMath::IsNearlyEqual(Slot.volume, Direct.volume * .85f, 1e-7f)) return false;
            const auto Reflected = [](float Original, float Echo, float Low, float High)
            {
                return FMath::IsNearlyEqual(Original + Echo, 2.f * Low, .0001f) ||
                    FMath::IsNearlyEqual(Original + Echo, 2.f * High, .0001f);
            };
            return (Slot.z == Direct.z && Reflected(Direct.x, Slot.x, Body.minX, Body.maxX)) ||
                (Slot.x == Direct.x && Reflected(Direct.z, Slot.z, Body.minZ, Body.maxZ));
        }

        FAutomationTestBase& Test;
        UWorld& World;
        UGameInstance& Game;
        AFrontRoomsPoolRouteWorld& Route;
        APlayerController& Controller;
        AFrontRoomsPoolRouteWalker& Walker;
        IConsoleVariable& Motion;
        const FShore Shore;
        uint64 NextFrame = GFrameCounter + 1;
        EPhase Phase = EPhase::Prime;
        int32 Frames = 0;
        Rings::Slot Direct{}, BeforeFreeze{};
        double FrozenClock = 0.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolRouteRippleContactTest, "FrontRooms.Structures.PoolRouteRippleContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolRouteRippleContactTest::RunTest(const FString&)
{
    FString Package = TEXT("/Game/FrontRooms/PoolRoute/Scene4_Live");
    FParse::Value(FCommandLine::Get(), TEXT("PoolRouteMap="), Package);
    const FString Path = Package + TEXT(".") + FPackageName::GetShortName(Package);
    const auto* SourceWorld = LoadObject<UWorld>(nullptr, *Path, nullptr, LOAD_NoWarn);
    if (!TestNotNull(TEXT("The existing Scene 4 map loads for the ripple fixture"), SourceWorld) ||
        !SourceWorld->PersistentLevel) return false;
    AFrontRoomsPoolRouteWorld* Template = nullptr;
    for (AActor* Actor : SourceWorld->PersistentLevel->Actors)
        if (auto* SavedRoute = Cast<AFrontRoomsPoolRouteWorld>(Actor))
        {
            Template = SavedRoute;
            break;
        }
    if (!TestNotNull(TEXT("The saved map supplies the actual A/B route actor"), Template)) return false;

    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("The route's motion setting exists"), Motion)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A separate game world was created"), World)) return false;
    auto* Game = NewObject<UGameInstance>(GEngine);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.OwningGameInstance = Game;
    Context.SetCurrentWorld(World);
    World->SetGameInstance(Game);
    Game->Init();
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            World->EndPlay(EEndPlayReason::Quit);
            Game->Shutdown();
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    FActorSpawnParameters Params;
    Params.Template = Template;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Route = World->SpawnActor<AFrontRoomsPoolRouteWorld>(AFrontRoomsPoolRouteWorld::StaticClass(),
        Template->GetActorTransform(), Params);
    if (!TestNotNull(TEXT("The authentic route is instantiated in the separate game world"), Route)) return false;
    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsPoolRouteGameMode::StaticClass();
    const FURL URL;
    World->SetGameMode(URL);
    auto* Mode = World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>();
    if (!TestNotNull(TEXT("The normal Scene 4 GameMode starts"), Mode)) return false;
    World->InitializeActorsForPlay(URL);
    if (!TestTrue(TEXT("Normal GameMode startup builds route A"), Route->CurrentPlan() && Route->CurrentPlan()->Variant == 0))
        return false;
    World->BeginPlay();
    auto* Player = NewObject<ULocalPlayer>(GEngine, GEngine->LocalPlayerClass);
    if (!TestTrue(TEXT("The isolated route has a real local player"),
        Player && Game->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0)) != INDEX_NONE)) return false;
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!TestNotNull(TEXT("The real player controller exists"), Controller)) return false;
    Controller->SetPlayer(Player);
    Mode->RestartPlayer(Controller);
    auto* Walker = Cast<AFrontRoomsPoolRouteWalker>(Controller->GetPawn());
    if (!TestTrue(TEXT("The local controller possesses the production route walker"),
        Walker && Walker->IsLocallyControlled())) return false;
    const auto Shore = FindShore(*Route, *Walker);
    if (!TestTrue(TEXT("An original open walkable shore was found"), Shore.IsSet())) return false;

    const double HalfHeight = Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const auto Direction = Shore->Direction.Rotation();
    if (!TestTrue(TEXT("The walker is placed on the traced dry start mark"), Walker->TeleportTo(
        Shore->Feet + FVector::UpVector * (HalfHeight + 2.5), Direction, false, true))) return false;
    Walker->GetCharacterMovement()->StopMovementImmediately();
    Controller->SetControlRotation(Direction);
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FRunPoolRippleContact>(*this, *World, *Game, *Route, *Controller, *Walker, *Motion, *Shore));
    bHandedOff = true;
    return true;
}

#endif
