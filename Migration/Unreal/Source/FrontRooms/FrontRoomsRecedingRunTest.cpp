#include "FrontRoomsRecedingRun.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace Run = frontrooms::migration::run_recede;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRecedingRunWorld, "FrontRooms.Run.RecedeRuntime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRecedingRunWorld::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A fresh world for streaming the authored mechanism"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Recede = World->SpawnActor<AFrontRoomsRecedingRun>();
    if (!TestTrue(TEXT("Build the authored head, collision and attachment points"),
        Recede && Recede->Build() && Recede->GetGoalMount() && Recede->GetLampMount())) return false;
    const auto Blocked = [&](double Line, double Across)
    {
        return World->LineTraceTestByChannel(FVector(Line - 20., Across, 100.), FVector(Line + 20., Across, 100.), ECC_Pawn);
    };
    TestTrue(TEXT("The initial moving head blocks both jambs and leaves the exact gap clear"),
        Recede->GetMotion()->Current().phase == Run::Phase::Armed && Blocked(2700., 95.) &&
        Blocked(2700., -95.) && !Blocked(2700., 0.));
    int32 Cues = 0;
    Recede->OnCue.AddLambda([&](Run::Cue, int32, FVector) { ++Cues; });

    Recede->RestoreMotion({Run::Record::Version, Run::Record::Tripped, 0, 255, 0, 0});
    TestTrue(TEXT("A record before the gaze gate keeps the head at the original line"),
        Recede->GetMotion()->Current().phase == Run::Phase::Armed && Blocked(2700., 95.) && Cues == 0);

    Recede->RestoreMotion({Run::Record::Version, Run::Record::Tripped | Run::Record::GateOpen, 1, 255, 0, 0});
    const auto Save = Recede->SaveMotion();
    TestTrue(TEXT("A streamed head restores seated and moves both the real collision and goal mount"),
        Save.flags == (Run::Record::Tripped | Run::Record::GateOpen | Run::Record::Seated) &&
        Save.steps == 4 && Recede->GetMotion()->LiveStrips() == 5 &&
        !Blocked(2700., 95.) && Blocked(4200., 95.) && Blocked(4200., -95.) && !Blocked(4200., 0.) &&
        FMath::IsNearlyEqual(Recede->GetGoalMount()->GetComponentLocation().X, 4200., .1));
    TestEqual(TEXT("Restoring a room emits no new one-shot cues"), Cues, 0);
    return true;
}

#endif
