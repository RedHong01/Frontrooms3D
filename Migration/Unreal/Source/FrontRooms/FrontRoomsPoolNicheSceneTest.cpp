#include "FrontRoomsPoolNicheScene.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRoutePlan.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolNicheLayoutTest, "FrontRooms.Pool.NicheLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolNicheLayoutTest::RunTest(const FString&)
{
    using namespace FrontRoomsPoolNicheScene;
    using frontrooms::migration::ZoneTheme;
    using frontrooms::migration::pool::LampKit;
    using frontrooms::migration::pool::Water;

    FrontRoomsPoolRoute::FPlan Pool;
    auto& Club = Pool.Rooms.AddDefaulted_GetRef();
    Club.Index = 0;
    Club.Origin = {-4, 2};
    Club.Width = 3;
    Club.Depth = 2;
    Club.Theme = ZoneTheme::PoolClub;
    Club.LampKit = LampKit::Rig;
    auto& Dark = Pool.Rooms.AddDefaulted_GetRef();
    Dark.Index = 1;
    Dark.Origin = {5, 9};
    Dark.Width = 1;
    Dark.Depth = 2;
    Dark.Theme = ZoneTheme::PoolDark;
    Dark.LampKit = LampKit::Niche;

    const auto Add = [&Pool](FIntPoint Coord, int32 Room, float Floor, int32 Risers = 0)
    {
        auto& Cell = Pool.Cells.AddDefaulted_GetRef();
        Cell.Coord = Coord;
        Cell.Room = Room;
        Cell.Terrain.water = Water::Wade;
        Cell.Terrain.waterY = .3f;
        Cell.Terrain.floorY = Floor;
        Cell.Terrain.stairRisers = Risers;
        Cell.Terrain.stairRise = .2f;
    };
    Add({-4, 2}, 0, -.85f);
    Add({-4, 3}, 0, -.2f, 3);
    Add({-3, 2}, 0, 0.f);
    Add({5, 9}, 1, -1.2f);

    const auto Fixtures = Plan(Pool);
    if (!TestEqual(TEXT("Only exposed edges deep enough for safe clearance carry niches"), Fixtures.Num(), 4))
        return false;

    const auto& Full = Fixtures[0];
    const auto& Step = Fixtures[1];
    TestTrue(TEXT("The full-size niche is 70 cm below water and aligned to the inner exterior face"),
        !Full.bStep && Full.Salt == 16 && Full.Ring.Equals(FVector(608., -1050., -40.), .01)
        && Full.Source.Equals(FVector(620., -1050., -40.), .01)
        && Full.Aim.Equals(FVector(1., 0., -.22).GetSafeNormal(), .001) && Full.Range == 10.f && Full.Power == 2.4f);
    TestTrue(TEXT("The spa-step niche is 35 cm down and uses its own shorter, weaker mount"),
        Step.bStep && Step.Salt == 17 && Step.Ring.Equals(FVector(1192., -1050., -5.), .01)
        && Step.Source.Equals(FVector(1184., -1050., -5.), .01)
        && Step.Aim.Equals(FVector(-1., 0., -.22).GetSafeNormal(), .001)
        && FMath::IsNearlyEqual(Step.Range, 6.f, .00001f) && FMath::IsNearlyEqual(Step.Power, .96f, .00001f));
    TestTrue(TEXT("The long axis determines which opposite faces host the dark room niches"),
        Fixtures[2].Inward == FVector::RightVector && Fixtures[3].Inward == -FVector::RightVector
        && Fixtures[2].Salt == 16 && Fixtures[3].Salt == 17);
    TestTrue(TEXT("The original cool and warm direct colors remain separate from the water-filtered signal"),
        Full.Tint.Equals(FLinearColor(.55f, .92f, 1.f)) && Fixtures[2].Tint.Equals(FLinearColor(1.f, .82f, .62f))
        && FMath::IsNearlyEqual(Full.Thrown.B, .6f * FMath::Exp(-.006f * 2.4f), .000001f)
        && FMath::IsNearlyEqual(Fixtures[2].Thrown.R, 1.5f * FMath::Exp(-.29f * 2.4f * 3.f), .000001f));
    return true;
}

#endif
