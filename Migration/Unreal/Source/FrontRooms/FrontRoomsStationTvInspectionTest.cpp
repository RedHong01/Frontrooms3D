#include "FrontRoomsStationTvInspection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationTvWatchFramingTest, "FrontRooms.Station.WatchFraming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationTvWatchFramingTest::RunTest(const FString& Parameters)
{
    using namespace FrontRoomsStationTvInspection;
    const FFace Face{FVector(0., 0., 235.), FQuat(FVector::RightVector, FMath::DegreesToRadians(20.)), FVector2D(41., 31.)};
    const FVector EyeAt(100., 0., 162.);
    const FVector Ray = Face.Centre - EyeAt;
    const FTransform Eye(Ray.Rotation(), EyeAt);
    TestTrue(TEXT("The player can aim at the decoded area within reach"), AimDistance(Face, EyeAt, Ray, false).IsSet());
    TestFalse(TEXT("The cabinet grille does not count as the screen face"),
        AimDistance(Face, EyeAt, Ray + FVector(0., 0., -45.), false).IsSet());
    const FVector Far(200., 0., 124.);
    TestFalse(TEXT("A screen beyond 1.6m is not actionable"), AimDistance(Face, Far, Face.Centre - Far, false).IsSet());
    const FVector Side(10., 120., 162.);
    TestFalse(TEXT("The player cannot aim from behind the permitted approach angle"),
        AimDistance(Face, Side, Face.Centre - Side, false).IsSet());

    const auto Empty = [](FVector, double) { return false; };
    const auto Clear = [](FVector, FVector, double) { return false; };
    const auto Pose = Solve(Face, Eye, 0., 108.5f, 16. / 9., 16. / 9., 6., Clear, Empty);
    if (!TestTrue(TEXT("The high authored TV can be framed from the floor"), Pose.IsSet())) return false;
    TestTrue(TEXT("The high shot respects the player's eye band"), Pose->Location.Z <= EyeAt.Z + 10.5);
    TestTrue(TEXT("The flat read shot narrows the native camera lens"), Pose->HorizontalFov < 108.5f);
    TestTrue(TEXT("Near travel uses the authored .40 second minimum"), FMath::IsNearlyEqual(Pose->EnterSeconds, .40f));

    const auto BlockCentre = [](FVector, FVector End, double) { return FMath::Abs(End.Y) < 2.; };
    const auto Alternate = Solve(Face, Eye, 0., 108.5f, 16. / 9., 16. / 9., 6., BlockCentre, Empty);
    TestTrue(TEXT("The real geometry solver falls back around a blocked direct path"),
        Alternate && FMath::Abs(Alternate->Location.Y) >= 2.);
    const auto Blocked = [](FVector, FVector, double) { return true; };
    TestFalse(TEXT("The watch interaction cannot cut through a blocked room"),
        Solve(Face, Eye, 0., 108.5f, 16. / 9., 16. / 9., 6., Blocked, Empty).IsSet());

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Live station watch test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Controller = World->SpawnActor<APlayerController>();
    auto* Actor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Watch owns only its local controller locks"), Controller) ||
        !TestNotNull(TEXT("Native camera owner"), Actor)) return false;
    Controller->SetAsLocalPlayerController();
    auto* Camera = NewObject<UCameraComponent>(Actor);
    Actor->SetRootComponent(Camera);
    Camera->RegisterComponent();
    Camera->SetWorldTransform(Eye);
    Camera->SetFieldOfView(108.5f);

    FFrontRoomsStationTvWatch Watch;
    if (!TestTrue(TEXT("The live close-up opens"), Watch.Open(*Camera, *Controller, Pose.GetValue()))) return false;
    TestTrue(TEXT("Look and movement are held without pausing the world"),
        Controller->IsLookInputIgnored() && Controller->IsMoveInputIgnored() && !World->IsPaused());
    TestTrue(TEXT("Early closes are consumed while the close-up stays open"), Watch.TryClose() && Watch.IsWatching());
    Watch.Tick(.20f);
    TestTrue(TEXT("E, S or Escape may return after .20 seconds"), Watch.MayClose());
    TestTrue(TEXT("Live return restores input immediately (including held S)"), Watch.TryClose() &&
        !Watch.IsWatching() && Watch.IsFraming() && !Controller->IsLookInputIgnored() && !Controller->IsMoveInputIgnored());
    Watch.Tick(.20f);
    Watch.Tick(.20f);
    TestTrue(TEXT("The .40 second return restores the camera pose and FOV"), !Watch.IsFraming() &&
        Camera->GetComponentTransform().Equals(Eye, .01) && FMath::IsNearlyEqual(Camera->FieldOfView, 108.5f));
    return true;
}

#endif
