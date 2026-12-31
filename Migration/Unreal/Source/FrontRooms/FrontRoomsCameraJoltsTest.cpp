#include "FrontRoomsCameraJolts.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/CameraTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralWorld.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SceneViewExtension.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCameraJoltsTest, "FrontRooms.Camera.Jolts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCameraJoltsTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world"), World)) return false;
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
    auto* Player = World->SpawnActor<APlayerController>(Spawn);
    auto* Pawn = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Spawn);
    auto* Jolts = World->GetSubsystem<UFrontRoomsCameraJolts>();
    if (!TestTrue(TEXT("A player and the jolts"), Player && Pawn && Jolts)) return false;
    World->AddController(Player);
    Player->Possess(Pawn);

    using FJolts = UFrontRoomsCameraJolts;
    constexpr float Step = 1.f / 60.f;
    const FVector Here = Pawn->GetActorLocation();
    const auto Away = [](const FRotator& Turn) { return FMath::Max3(FMath::Abs(Turn.Pitch), FMath::Abs(Turn.Yaw), FMath::Abs(Turn.Roll)); };
    // What the camera is, and what is drawn of it.
    const auto Eye = [&]
    {
        FMinimalViewInfo View;
        Pawn->CalcCamera(0.f, View);
        return View;
    };
    const auto Drawn = [&]
    {
        FMinimalViewInfo View = Eye();
        FSceneViewExtensionContext Context(World->Scene);
        for (const auto& Extension : GEngine->ViewExtensions->GatherActiveExtensions(Context)) Extension->SetupViewPoint(Player, View);
        return View;
    };
    const auto Turned = [&] { return FMath::RadiansToDegrees(Eye().Rotation.Quaternion().AngularDistance(Drawn().Rotation.Quaternion())); };
    struct FRun { double Most = 0., Picture = 0., Camera = 0.; int32 Moving = 0; };
    const auto Play = [&](int32 Frames)
    {
        FRun Run;
        const FMinimalViewInfo Before = Eye();
        for (int32 Index = 0; Index < Frames; ++Index)
        {
            Jolts->Tick(Step);
            const double Now = Away(Jolts->Read());
            Run.Most = FMath::Max(Run.Most, Now);
            Run.Moving += Now > 0.;
            Run.Picture = FMath::Max(Run.Picture, Turned());
            const FMinimalViewInfo After = Eye();
            Run.Camera = FMath::Max(Run.Camera, FVector::Dist(Before.Location, After.Location) +
                FMath::RadiansToDegrees(Before.Rotation.Quaternion().AngularDistance(After.Rotation.Quaternion())));
        }
        return Run;
    };

    Motion->SetWithCurrentPriority(1.f);
    TestTrue(TEXT("Nothing moves by itself"), Play(10).Moving == 0 && Turned() == 0.);

    // The door breaks two metres away.
    FJolts::Shake(World, Here + FVector(200., 0., 0.), FJolts::BlowRangeCm, 1.f, .3f);
    const FRun Break = Play(30);
    AddInfo(FString::Printf(TEXT("A break: up to %.2f deg on an axis, %.2f deg in the picture, %d frames; the camera itself moved %.5f."),
        Break.Most, Break.Picture, Break.Moving, Break.Camera));
    TestTrue(TEXT("A break is felt, by no more than a degree on an axis"), Break.Most > .25 && Break.Most <= 1.0001);
    TestTrue(TEXT("The drawn picture turns with it"), Break.Picture > .25);
    TestTrue(TEXT("The camera, and with it the aim and every rule that asks for it, stays"), Break.Camera < 1.e-4);
    TestTrue(TEXT("It is over after .3 s"), Break.Moving >= 15 && Break.Moving <= 19 && Turned() == 0.);

    FJolts::Shake(World, Here + FVector(805., 0., 0.), FJolts::BlowRangeCm, .6f, .15f);
    TestEqual(TEXT("A blow more than eight metres away is not felt"), Play(12).Moving, 0);
    FJolts::Kick(World, Here + FVector(0., 100., 0.), FJolts::DoorRangeCm, .45f, .16f);
    const FRun Kick = Play(20);
    TestTrue(TEXT("A door thrown open pushes the view once"), Kick.Most > .2 && Kick.Most <= .4501 && Kick.Moving <= 11);

    // Half as much, and none.
    Motion->SetWithCurrentPriority(.5f);
    FJolts::Kick(World, Here, FJolts::DoorRangeCm, .45f, .16f);
    const FRun Half = Play(20);
    TestTrue(TEXT("Half the Camera Motion is half the push"), FMath::IsNearlyEqual(Half.Most, Kick.Most * .5, .002));
    Motion->SetWithCurrentPriority(0.f);
    FJolts::Shake(World, Here, FJolts::BlowRangeCm, 1.5f, .3f);
    FJolts::Kick(World, Here, FJolts::DoorRangeCm, .45f, .16f);
    const FRun Off = Play(30);
    TestTrue(TEXT("Without Camera Motion the picture is completely still"), Off.Moving == 0 && Off.Picture == 0.);
    return true;
}

#endif
