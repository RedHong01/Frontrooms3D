#include "FrontRoomsPlayerBody.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPlayerBodyTest, "FrontRooms.Player.ReflectedBody",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The numbers are those of the original's own test of its reflected body.
bool FFrontRoomsPlayerBodyTest::RunTest(const FString& Parameters)
{
    const auto Pose = [](double Eye, FVector Offset = FVector::ZeroVector, FRotator View = FRotator::ZeroRotator)
    {
        return UFrontRoomsPlayerBody::Pose(FVector(300., 500., 0.), Eye, Offset, View.Quaternion());
    };
    const auto Standing = Pose(162.);
    if (!TestTrue(TEXT("A standing player has a body"), Standing.IsSet())) return false;
    TestTrue(TEXT("The body stands on the player's feet"), Standing->Feet.Equals(FVector(300., 500., 0.)));
    TestEqual(TEXT("It faces where the player looks"), Pose(162., FVector::ZeroVector, FRotator(-17., 90., 0.))->Yaw, 90.f, .01f);
    TestEqual(TEXT("Looking straight down keeps the facing"), Pose(162., FVector::ZeroVector, FRotator(-90., 90., 0.))->Yaw, 90.f, .05f);
    TestEqual(TEXT("A 10 cm knee bend lowers the head to the eye"), Pose(152.)->Height, 152.f / 162.f, .001f);
    TestTrue(TEXT("A drop just inside 20 cm still shows the body"), Pose(142.1).IsSet());
    TestFalse(TEXT("The duck through a window takes the body out"), Pose(107.).IsSet());
    TestFalse(TEXT("The dip at a lock takes the body out"), Pose(137.).IsSet());
    TestEqual(TEXT("An eye far above stretches the body by 15 % at most"), Pose(210.)->Height, 1.15f, .001f);

    TestEqual(TEXT("The body follows a leaning camera by 25 cm at most"),
        FVector::Dist2D(Pose(162., FVector(30., 40., 0.))->Feet, FVector(300., 500., 0.)), 25., .01);
    TestTrue(TEXT("A strike's lunge passes unchanged"), Pose(162., FVector(12., 8., -6.))->Feet.Equals(FVector(312., 508., 0.)));
    TestEqual(TEXT("and lowers the head with it"), Pose(162., FVector(12., 8., -6.))->Height, 156.f / 162.f, .001f);
    TestEqual(TEXT("A rising camera lifts the head by 10 cm at most"), Pose(162., FVector(0., 0., 30.))->Height, 172.f / 162.f, .001f);

    const auto* Body = GetDefault<UFrontRoomsPlayerBody>();
    TestTrue(TEXT("The player's own eye never draws it"), Body->bOwnerNoSee && !Body->bOnlyOwnerSee);
    TestFalse(TEXT("It casts no shadow"), Body->CastShadow != 0);
    TestTrue(TEXT("Nothing collides with it"), Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    return true;
}
#endif
