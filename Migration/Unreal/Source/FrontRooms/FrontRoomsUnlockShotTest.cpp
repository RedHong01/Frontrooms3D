#include "FrontRoomsUnlockShot.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/CameraTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsDoorHandles.h"
#include "FrontRoomsExitChain.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsUnlockShotTest, "FrontRooms.Doors.UnlockShot",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
    constexpr float UnlockFrame = 1.f / 60.f;

    double UpwardFov(const FMinimalViewInfo& View)
    {
        return FMath::RadiansToDegrees(2. * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(View.FOV * .5)) / View.AspectRatio));
    }

    double TurnBetween(const FMinimalViewInfo& A, const FMinimalViewInfo& B)
    {
        return FMath::RadiansToDegrees(A.Rotation.Quaternion().AngularDistance(B.Rotation.Quaternion()));
    }

    bool SameView(const FMinimalViewInfo& A, const FMinimalViewInfo& B)
    {
        return A.Location.Equals(B.Location, .02) && TurnBetween(A, B) < .02 && FMath::IsNearlyEqual(A.FOV, B.FOV, .01f);
    }
}

bool FFrontRoomsUnlockShotTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A campaign world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("The Camera Motion setting"), Motion)) return false;
    const float Kept = Motion->GetFloat();
    ON_SCOPE_EXIT
    {
        Motion->SetWithCurrentPriority(Kept);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>(Spawn);
    auto* Player = World->SpawnActor<APlayerController>(Spawn);
    auto* Pawn = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Spawn);
    if (!Map || !Player || !Pawn) return false;
    World->AddController(Player);
    Player->Possess(Pawn);
    Map->Seed = 20656951;
    Map->bFollowPlayer = false;
    Map->bUseAuthoredModules = Map->bUseReceptionOpening = Map->bUseExitSequence = true;
    if (!TestTrue(TEXT("Build the first floor"),
        Map->PrepareOpening() && Map->RefreshAtWorldLocation(Map->GetPreviewSpawnWorldLocation()))) return false;
    auto* Exit = Map->GetExitInteraction();
    auto* Reception = Map->GetReception();
    auto* Relay = Map->GetRelay();
    const auto* Station = Map->GetOpeningStation();
    const auto* Environment = Map->GetExitEnvironment();
    if (!TestTrue(TEXT("Both locks, their keys and the pursuer's record are there"), Exit && Reception && Relay && Station && Environment &&
        Station->PlacardTarget.IsValid() && Station->KeyTarget.IsValid() && Environment->StairKeyTarget.IsValid())) return false;

    // Read the plan and take both keys with the use a player makes.
    const auto On = [](UPrimitiveComponent& Part, FVector At)
    {
        FHitResult Hit(Part.GetOwner(), &Part, At, FVector::UpVector);
        Hit.bBlockingHit = true;
        return Hit;
    };
    const FVector Down = -FVector::UpVector;
    const auto UseOn = [&](UPrimitiveComponent& Part)
    {
        const FVector At = Part.Bounds.Origin, From = At + FVector::UpVector * 40.;
        return &Part == Environment->StairKeyTarget.Get() ? Exit->HandleUse(nullptr, From, On(Part, At))
            : Reception->HandleUse(nullptr, From, Down, On(Part, At));
    };
    UseOn(*Station->PlacardTarget);
    Reception->TickPlayer(nullptr, FVector::ZeroVector, Down, FHitResult(), 0.f, 5.f);
    UseOn(*Station->PlacardTarget);
    UseOn(*Station->KeyTarget);
    UseOn(*Environment->StairKeyTarget);
    if (!TestTrue(TEXT("Both keys are taken"), Reception->HasKey() && Exit->HasStairKey())) return false;

    namespace RelayRule = frontrooms::migration::relay;
    auto* Threat = World->SpawnActor<AActor>(Spawn);
    FFrontRoomsRelayMapQueries Queries;
    Queries.IsLoaded = [](FIntPoint) { return true; };
    Queries.Passage = [](FIntPoint, FIntPoint) { return RelayRule::AcousticPassage{frontrooms::migration::EdgeKind::Open, 0.f}; };
    Relay->BindMap(Map, MoveTemp(Queries));
    const auto* Shot = World->GetSubsystem<UFrontRoomsUnlockShot>();
    if (!TestNotNull(TEXT("The unlock's picture"), Shot)) return false;

    for (const bool bExit : {false, true})
    {
        const FString Name = bExit ? TEXT("The exit's padlock: ") : TEXT("The reception's door: ");
        const auto Say = [&Name](const TCHAR* What) { return Name + What; };
        auto* Door = Map->FindLoadedDoor(bExit ? Map->GetExitDoorEdge() : Map->GetReceptionEdge(0));
        if (!TestNotNull(Say(TEXT("the door is loaded")), Door)) return false;
        const FTransform Frame = Door->GetActorTransform();
        FTransform Keyhole;
        if (!bExit && !TestTrue(Say(TEXT("it has a keyhole")), Door->GetReceptionKeyhole(Keyhole))) return false;
        const FVector Keyway = bExit ? Frame.TransformPosition(FVector(90.2165, 15.6735, 89.2252)) : Keyhole.GetLocation();
        const double Side = Frame.InverseTransformPosition(Keyway).Y > 0. ? 1. : -1.;
        const FVector Eye = Frame.TransformPosition(FVector(72., Side * 95., 0.)) + FVector::UpVector * 162.;
        const FVector Forward = (Keyway - Eye).GetSafeNormal();
        Pawn->SetActorLocation(Eye - FVector::UpVector * 74.5, false, nullptr, ETeleportType::TeleportPhysics);
        Player->SetControlRotation(Forward.Rotation());
        auto* Leaf = Door->FindComponentByClass<UPrimitiveComponent>();
        FHitResult LockHit = On(*Leaf, Frame.TransformPosition(FVector(90., Side * 3., 100.)));
        LockHit.HitObjectHandle = FActorInstanceHandle(Door);

        const auto Look = [&]
        {
            FMinimalViewInfo View;
            Pawn->CalcCamera(UnlockFrame, View);
            return View;
        };
        const auto Step = [&]
        {
            World->TimeSeconds += UnlockFrame;
            if (bExit) Exit->TickPlayer(Player, UnlockFrame);
            else Reception->TickPlayer(Player, Eye, Forward, FHitResult(), UnlockFrame, UnlockFrame);
            return Look();
        };
        const auto Turns = [&] { return bExit ? Exit->IsUnlockInProgress() : Reception->IsUnlockInProgress(); };
        const auto Locked = [&] { return Door->IsOpeningLocked(); };
        const auto Use = [&]
        {
            const bool bUsed = bExit ? Exit->HandleUse(Player, Eye, LockHit) : Reception->HandleUse(Player, Eye, Forward, LockHit);
            return bUsed && Turns();
        };
        const auto Back = [&] { return bExit ? Exit->HandleBack() : Reception->HandleBack(); };
        const auto Rest = [&]
        {
            for (int32 Index = 0; Index < 40; ++Index) Step();
        };
        const FMinimalViewInfo Still = Look();

        // Camera Motion off: nothing moves, and the key still turns.
        Motion->SetWithCurrentPriority(0.f);
        if (!TestTrue(Say(TEXT("the key turns")), Use())) return false;
        bool bStill = true, bShown = false;
        for (int32 Index = 1; Index <= 45; ++Index)
        {
            bStill &= SameView(Step(), Still);
            bShown |= Shot->GetKey() != nullptr;
        }
        TestTrue(Say(TEXT("without Camera Motion the view stays exactly where it is")), bStill);
        TestTrue(Say(TEXT("without Camera Motion the key is still seen")), bShown);
        Back();
        Rest();
        TestTrue(Say(TEXT("taking the key back leaves it locked")), !Turns() && Locked());

        // Given up by hand before the bolt moves.
        Motion->SetWithCurrentPriority(1.f);
        if (!TestTrue(Say(TEXT("the key turns again")), Use())) return false;
        FMinimalViewInfo Was = Still;
        for (int32 Index = 1; Index <= 36; ++Index) Was = Step();
        TestTrue(Say(TEXT("the head is at the lock")), FVector::Dist(Was.Location, Eye) > 25.);
        Back();
        int32 Frames = 0;
        for (; Frames < 60 && FVector::Dist(Was.Location, Still.Location) > .05; ++Frames) Was = Step();
        TestTrue(FString::Printf(TEXT("%sgiven up, the head is back in a quarter of a second (%d frames)"), *Name, Frames), Frames <= 16);
        Rest();
        TestTrue(Say(TEXT("given up, the view is the player's own and the door is still locked")),
            SameView(Look(), Still) && !Shot->IsShown() && Locked());

        // The pursuer finds the player.
        if (!TestTrue(Say(TEXT("the key turns a third time")), Use())) return false;
        for (int32 Index = 1; Index <= 6; ++Index) Step();
        FFrontRoomsRelayRigFrame Seen;
        Seen.State = EFrontRoomsRelayRigState::Chase;
        Seen.Feet = Eye + Frame.GetUnitAxis(EAxis::Y) * Side * 900.;
        Seen.HeadForward = Seen.BodyForward = -Frame.GetUnitAxis(EAxis::Y) * Side;
        Seen.bLockedOn = true;
        Relay->ArmFloor(1, false);
        if (TestTrue(Say(TEXT("the pursuer is out")), Relay->ForceCall(Seen.Feet, 0, RelayRule::Cause::Device, true) &&
            Relay->CommitPlacement(Threat, Seen) && Relay->IsReleased()))
        {
            Step();
            TestTrue(Say(TEXT("a pursuer that has found the player gives the controls back in the next frame")), !Turns() && Locked());
            TestTrue(Say(TEXT("and the player may look and walk")), !Player->IsMoveInputIgnored() && !Player->IsLookInputIgnored());
        }
        Relay->Park();
        Rest();

        // The whole of it.
        if (!TestTrue(Say(TEXT("the key turns to the end")), Use())) return false;
        Was = Look();
        double Fastest = 0., Off = 0., Seat = 0., Nearest = TNumericLimits<double>::Max(), Farthest = 0., Narrowest = 180.;
        int32 Inside = 0, Shown = 0;
        float ShownFrom = 9.f, ShownTo = 0.f, LockOpens = 0.f, HomeAt = 0.f;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsUnlockShotTest), false, Pawn);
        for (int32 Index = 1; Index <= 130; ++Index)
        {
            const float At = Index * UnlockFrame;
            const FMinimalViewInfo View = Step();
            Fastest = FMath::Max(Fastest, TurnBetween(View, Was) / UnlockFrame);
            if (At > .5f && At < 1.14f)
            {
                Off = FMath::Max(Off, FMath::RadiansToDegrees(FMath::Acos(FMath::Min(1., View.Rotation.Vector() | (Keyway - View.Location).GetSafeNormal()))));
                Nearest = FMath::Min(Nearest, FVector::Dist(View.Location, Keyway));
                Farthest = FMath::Max(Farthest, FVector::Dist(View.Location, Keyway));
                Narrowest = FMath::Min(Narrowest, UpwardFov(View));
            }
            Inside += World->OverlapBlockingTestByChannel(View.Location, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(9.f), Query);
            if (const auto* Key = Shot->GetKey())
            {
                ++Shown;
                ShownFrom = FMath::Min(ShownFrom, At);
                ShownTo = At;
                const auto* Plug = bExit ? FrontRoomsExitChain::Plug(*Door) : nullptr;
                FTransform Hole;
                if (!bExit) Door->GetReceptionKeyhole(Hole);
                const float Leaves = frontrooms::unlock_shot::PullFrom(bExit ? frontrooms::unlock_shot::Lock::Padlock : frontrooms::unlock_shot::Lock::Door);
                if (At > .70f && At < Leaves && (!bExit || Plug))
                    Seat = FMath::Max(Seat, FVector::Dist(Key->GetComponentLocation(), bExit ? Plug->GetComponentLocation() : Hole.GetLocation()));
            }
            if (LockOpens == 0.f && !Locked()) LockOpens = At;
            if (HomeAt == 0.f && At > 1.2f && SameView(View, Still)) HomeAt = At;
            Was = View;
        }
        AddInfo(FString::Printf(TEXT("%seye %.0f-%.0f cm from the lock, %.2f deg off it, %.1f deg high instead of %.1f, turns up to %.0f deg/s, "
            "back at %.2f s; key seen %.2f-%.2f s, seated within %.2f cm; the lock opens at %.2f s"), *Name, Nearest, Farthest, Off,
            Narrowest, UpwardFov(Still), Fastest, HomeAt, ShownFrom, ShownTo, Seat, LockOpens));
        TestTrue(Say(TEXT("the lock fills the view")), Nearest > 40. && Farthest < 75. && Off < 1.);
        TestTrue(Say(TEXT("the view narrows by 14 degrees")), FMath::IsNearlyEqual(UpwardFov(Still) - Narrowest, 14., .3));
        TestTrue(Say(TEXT("the head turns at a head's pace")), Fastest < 300.);
        TestEqual(Say(TEXT("the eye is never inside a wall or a leaf")), Inside, 0);
        TestTrue(Say(TEXT("the key is in the lock while it turns")), Shown > 40 && Seat < .1);
        TestTrue(Say(TEXT("the lock opens at .86 s, as before")), FMath::IsNearlyEqual(LockOpens, .8667f, .017f));
        TestTrue(Say(TEXT("the view is the player's own again at 1.55 s")), HomeAt > 1.4f && HomeAt <= 1.58f && SameView(Look(), Still));
        TestTrue(Say(TEXT("nothing is left behind")), !Shot->IsShown() && !Shot->GetKey());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorHandlesTest, "FrontRooms.Doors.Handles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorHandlesTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A door test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    auto* Handles = World->GetSubsystem<UFrontRoomsDoorHandles>();
    if (!TestTrue(TEXT("A door and what moves its handles"), Door && Handles)) return false;
    Handles->OnWorldBeginPlay(*World);
    Door->InitializeDoor({FIntPoint(-5, 1), true}, nullptr, {});
    Door->OnDoorCue.AddLambda([](const AFrontRoomsStreamedDoor& Of, const FFrontRoomsDoorCue& Cue) { UFrontRoomsDoorHandles::Cue(Of, Cue); });

    const UStaticMeshComponent* Levers[2]{};
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Door);
    for (const auto* Mesh : Meshes)
    {
        if (Mesh->GetFName() == TEXT("LeverS")) Levers[0] = Mesh;
        if (Mesh->GetFName() == TEXT("LeverP")) Levers[1] = Mesh;
    }
    if (!TestTrue(TEXT("The door has a lever on each face"), Levers[0] && Levers[1] && Levers[0]->GetStaticMesh() && Levers[1]->GetStaticMesh()))
        return false;
    const FTransform Rest[2]{Levers[0]->GetRelativeTransform(), Levers[1]->GetRelativeTransform()};
    const auto Height = [&](int32 Side) { return Levers[Side]->Bounds.Origin.Z; };
    const double RestHeight[2]{Height(0), Height(1)};
    const auto LatchAt = [&]() -> const USceneComponent*
    {
        TInlineComponentArray<USceneComponent*> All(Door);
        for (const auto* Part : All)
            if (Part->GetFName() == TEXT("BoredLatch")) return Part;
        return nullptr;
    };

    struct FSeen { double Dropped[2]{}; double Drawn = 0.; int32 Frames = 0; double LeafWhenDown = -1.; };
    const auto Play = [&](int32 Count)
    {
        FSeen Seen;
        const auto* Latch = LatchAt();
        double Home = -1.e9;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Door->AdvanceMotion(UnlockFrame);
            Handles->Tick(UnlockFrame);
            if (!Latch) Latch = LatchAt();
            for (int32 Side = 0; Side < 2; ++Side) Seen.Dropped[Side] = FMath::Max(Seen.Dropped[Side], RestHeight[Side] - Height(Side));
            if (Latch) Home = FMath::Max(Home, Latch->GetRelativeLocation().X);
            if (Latch) Seen.Drawn = FMath::Max(Seen.Drawn, Home - Latch->GetRelativeLocation().X);
            if (Seen.LeafWhenDown < 0. && Seen.Dropped[0] > 1.) Seen.LeafWhenDown = Door->GetDoorOpenAngle();
        }
        return Seen;
    };
    const auto AtRest = [&]
    {
        return Levers[0]->GetRelativeTransform().Equals(Rest[0], 1.e-3) && Levers[1]->GetRelativeTransform().Equals(Rest[1], 1.e-3);
    };

    // A locked door: the lever gives a little.
    const FVector Feet(65., 80., 0.);
    Door->SetOpeningLock(true);
    Door->TryLegacyUse(Feet, false);
    const FSeen Locked = Play(40);
    AddInfo(FString::Printf(TEXT("Locked: the grips drop %.1f and %.1f cm."), Locked.Dropped[0], Locked.Dropped[1]));
    TestTrue(TEXT("Both grips of a locked door go down together, and stay shut"), Locked.Dropped[0] > .8 && Locked.Dropped[1] > .8 &&
        FMath::IsNearlyEqual(Locked.Dropped[0], Locked.Dropped[1], .1) && Door->GetDoorOpenAngle() == 0.f);
    TestTrue(TEXT("They come back to where they were"), AtRest());

    // An open one: the lever goes down before the leaf moves.
    Door->SetOpeningLock(false);
    Door->TryLegacyUse(Feet, false);
    const FSeen Opened = Play(90);
    AddInfo(FString::Printf(TEXT("Opened: the grips drop %.1f and %.1f cm, the latch %.2f cm, with the leaf at %.1f deg."),
        Opened.Dropped[0], Opened.Dropped[1], Opened.Drawn, Opened.LeafWhenDown));
    TestTrue(TEXT("The grips go further down for a door that opens"), Opened.Dropped[0] > Locked.Dropped[0] * 1.3 &&
        FMath::IsNearlyEqual(Opened.Dropped[0], Opened.Dropped[1], .1));
    TestTrue(TEXT("The lever is down before the leaf leaves the frame"), Opened.LeafWhenDown == 0.);
    TestTrue(TEXT("The latch is drawn into the leaf"), Opened.Drawn > .9 && Opened.Drawn < 1.31);
    TestTrue(TEXT("The lever is home again while the door stands open"), AtRest() && Door->IsPassable());

    // Shut: the latch clicks, the lever does not move.
    Door->TryLegacyUse(Feet, false);
    const FSeen Shut = Play(150);
    TestTrue(TEXT("The latch clicks when the door shuts, and the lever stays"), Door->GetDoorOpenAngle() == 0.f &&
        Shut.Drawn > .8 && Shut.Dropped[0] < .05 && AtRest());
    return true;
}

#endif
