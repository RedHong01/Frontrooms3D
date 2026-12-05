#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Count.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorCueTest, "FrontRooms.Doors.AuthoredSoundCues",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorCueTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door cue test world"), World)) return false;
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(), FTransform::Identity, Spawn);
    if (!TestNotNull(TEXT("Streamed door"), Door))
    {
        World->DestroyWorld(false);
        return false;
    }

    Door->InitializeDoor({FIntPoint(-5, 1), true}, nullptr, {});
    TArray<FFrontRoomsDoorCue> Actions;
    Door->OnDoorCue.AddLambda([&Actions](const AFrontRoomsStreamedDoor&, const FFrontRoomsDoorCue& Cue)
    {
        if (Cue.Kind != EFrontRoomsDoorCue::Motion && Cue.Kind != EFrontRoomsDoorCue::Quiet) Actions.Add(Cue);
    });
    const auto Count = [&Actions](EFrontRoomsDoorCue Kind)
    {
        return static_cast<int32>(Algo::CountIf(Actions, [Kind](const auto& Cue) { return Cue.Kind == Kind; }));
    };
    const FVector Feet(65, 80, 0);
    const auto Advance = [Door](int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame) Door->AdvanceMotion(1.f / 60.f);
    };

    Door->SetOpeningLock(true);
    TestFalse(TEXT("A locked handle refuses entry"), Door->TryLegacyUse(Feet, false));
    TestFalse(TEXT("Repeating the same press still refuses entry"), Door->TryLegacyUse(Feet, false));
    TestEqual(TEXT("One rattle in one lockout interval"), Count(EFrontRoomsDoorCue::Locked), 1);
    TestTrue(TEXT("Rattle presents the chosen face at hand height"), Actions.Num() == 1 &&
        Actions[0].Position.Y > 0.0 && Actions[0].Position.Z > 80.0 && Actions[0].bPlayerAction);

    Door->SetOpeningLock(false);
    TestTrue(TEXT("A Relay strike mutes the hinge temporarily"), Door->StrikeForRelay(0, 4));
    TestTrue(TEXT("The unlocked door accepts a fast open"), Door->TryLegacyUse(Feet, true));
    TestEqual(TEXT("Lever starts before leaf motion"), Count(EFrontRoomsDoorCue::Handle), 1);
    Door->AdvanceMotion(.09f);
    TestEqual(TEXT("Door reports no swing during the lever hold"), Count(EFrontRoomsDoorCue::OpenStarted), 0);
    Door->AdvanceMotion(.02f);
    TestEqual(TEXT("Actual open reports once, even with hinge audio temporarily suppressed"), Count(EFrontRoomsDoorCue::OpenStarted), 1);
    Advance(120);
    TestTrue(TEXT("Fast leaf hits its real open stop once"), Door->IsPassable() && Count(EFrontRoomsDoorCue::StopLimit) == 1);
    TestTrue(TEXT("Open cue uses the frame centre"), Actions.ContainsByPredicate([](const auto& Cue)
    {
        return Cue.Kind == EFrontRoomsDoorCue::OpenStarted && Cue.bPlayerAction && Cue.bFast &&
            FMath::IsNearlyEqual(Cue.Position.X, 49.5) && FMath::IsNearlyZero(Cue.Position.Y);
    }));

    TestTrue(TEXT("The open door accepts deliberate fast shut"), Door->TryLegacyUse(Feet, true));
    TestEqual(TEXT("Shut starts before the leaf latches"), Count(EFrontRoomsDoorCue::ShutStarted), 1);
    TestEqual(TEXT("No latch before leaf completion"), Count(EFrontRoomsDoorCue::Latched), 0);
    Advance(120);
    TestEqual(TEXT("One latch at the closed frame"), Count(EFrontRoomsDoorCue::Latched), 1);
    TestTrue(TEXT("Latch carries measured closure speed"), Actions.ContainsByPredicate([](const auto& Cue)
    {
        return Cue.Kind == EFrontRoomsDoorCue::Latched && Cue.AngularSpeed > 0.f && Cue.bFast && Cue.Angle <= .5f;
    }));

    Actions.Reset();
    Door->CrackAfterKeyTurn(Feet, true);
    TestTrue(TEXT("Drawing the bolt only cracks the leaf, leaving noise to the next body push"),
        Actions.IsEmpty() && FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), AFrontRoomsStreamedDoor::UnlockDegrees));

    World->DestroyWorld(false);
    return true;
}

#endif
