#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsAuthoredMovementTest, "FrontRooms.Player.AuthoredMovement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsAuthoredMovementTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    PlayerMovement Movement;
    TestTrue(TEXT("Strafing with sprint held stays at the original walk speed"),
        Movement.Advance({0.f, 1.f, true}, 0.1).speedCm == PlayerMovement::WalkCm);
    TestTrue(TEXT("Small stick tilt stays slow with sprint held"),
        Movement.Advance({0.3f, 0.f, true}, 0.1).speedCm == PlayerMovement::SlowCm);
    TestTrue(TEXT("The phone suppresses sprint and keeps the slow speed"),
        Movement.Advance({1.f, 0.f, true, false, true}, 0.1).speedCm == PlayerMovement::SlowCm);
    TestTrue(TEXT("No stamina was spent on walking or creeping"), Movement.Stamina01() == 1.f);

    TestTrue(TEXT("An almost lateral input cannot start sprint"),
        Movement.Advance({0.05f, 1.f, true}, 0.1).gait == PlayerGait::Walk);
    TestTrue(TEXT("A forward diagonal enters sprint at 550 cm/s"),
        Movement.Advance({1.f, 1.f, true}, 1.0).speedCm == PlayerMovement::RunCm);
    const auto Continued = Movement.Advance({0.05f, 1.f, true}, 4.0);
    TestTrue(TEXT("An already running player stays in Run while the input stays forward"), Continued.gait == PlayerGait::Run);
    TestTrue(TEXT("Sprint empties after five run seconds and becomes winded"),
        Movement.Winded() && Movement.Stamina01() == 0.f && Movement.Segments() == 0 && Movement.MeterVisible());

    TestTrue(TEXT("Holding run at zero stays in Walk during the breather"),
        Movement.Advance({1.f, 0.f, true}, 1.0).gait == PlayerGait::Walk && Movement.Stamina01() == 0.f);
    Movement.Advance({1.f, 0.f, true}, 0.5);
    TestTrue(TEXT("One half-second of recharge lights the first half-threshold without releasing Winded"),
        Movement.Winded() && Movement.Segments() == 1 && FMath::IsNearlyEqual(Movement.Stamina01(), 0.1f));
    Movement.Advance({1.f, 0.f, true, false, false, true, true}, 20.0);
    TestTrue(TEXT("Reading/pausing holds the current stamina"), Movement.Winded() && Movement.Segments() == 1);
    Movement.Advance({1.f, 0.f, true}, 0.5);
    TestFalse(TEXT("One full second of stamina clears winded"), Movement.Winded());
    TestTrue(TEXT("The next held input may sprint again"), Movement.Advance({1.f, 0.f, true}, 0.01).gait == PlayerGait::Run);
    Movement.Advance({}, 7.0);
    TestTrue(TEXT("A fully recovered meter closes"), Movement.Stamina01() == 1.f && !Movement.MeterVisible());
    return true;
}

#endif
