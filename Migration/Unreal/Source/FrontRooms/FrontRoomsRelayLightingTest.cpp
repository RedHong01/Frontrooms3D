#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "../../../UnrealCore/FrontRoomsRelayLens.hpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayLightingTest, "FrontRooms.Relay.Lighting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayLightingTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration::relay;
    Lens Light;
    Light.Reset();
    const auto Run = [&](LensMotion Motion)
    {
        for (int32 Frame = 0; Frame < 120; ++Frame) Light.Tick(1.f / 60.f, Motion, false);
    };
    Run(LensMotion::Walk);
    TestTrue(TEXT("0ae Walk radius keeps the shadowless source within one metre"),
        Light.LightOn() && FMath::IsNearlyEqual(Light.LightRangeMetres(), 1.f, .01f));
    Run(LensMotion::Run);
    TestTrue(TEXT("Run keeps its three metre radius"),
        Light.LightOn() && FMath::IsNearlyEqual(Light.LightRangeMetres(), 3.f, .01f));
    Run(LensMotion::BreakDoor);
    TestTrue(TEXT("Door break keeps emissive while extinguishing direct light"),
        Light.Level() >= .99f && !Light.LightOn());
    Light.DoorBlow(true, false);
    for (int32 Frame = 0; Frame < 14; ++Frame) Light.Tick(1.f / 60.f, LensMotion::BreakDoor, false);
    TestTrue(TEXT("Final strike dips emissive without lighting the other side of the leaf"),
        Light.Level() < .5f && !Light.LightOn());

    // In the dark it makes itself the lamp of a listening Relay rises to .15 in .8 s and falls back within a second; a walking one keeps its own level.
    Light.Reset();
    const auto Dwell = [&](float Seconds, LensMotion Motion, bool bInDark)
    {
        for (int32 Frame = 0; Frame < FMath::RoundToInt32(Seconds * 100.f); ++Frame) Light.Tick(.01f, Motion, false, true, bInDark);
        return Light.Level();
    };
    TestEqual(TEXT("Listening in the light"), Dwell(1.f, LensMotion::IdleListen, false), Lens::Standby, .001f);
    TestEqual(TEXT("Half way up in the dark"), Dwell(.4f, LensMotion::IdleListen, true), .105f, .005f);
    TestEqual(TEXT("Listening in the dark"), Dwell(.5f, LensMotion::IdleListen, true), Lens::DarkStandby, .001f);
    TestEqual(TEXT("Searching in the dark"), Dwell(1.f, LensMotion::Search, true), Lens::DarkStandby, .001f);
    TestTrue(TEXT("Neither lights anything"), !Light.LightOn());
    TestEqual(TEXT("Walking in the dark"), Dwell(1.f, LensMotion::Walk, true), Lens::WalkLevel, .001f);
    TestEqual(TEXT("Listening in the light again"), Dwell(2.f, LensMotion::IdleListen, false), Lens::Standby, .001f);
    return !HasAnyErrors();
}
#endif
