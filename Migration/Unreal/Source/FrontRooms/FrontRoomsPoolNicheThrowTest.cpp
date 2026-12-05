#include "FrontRoomsPoolNicheThrow.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRoutePlan.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsNicheThrowBodyTest, "FrontRooms.Pool.NicheThrowBodies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsNicheThrowBodyTest::RunTest(const FString&)
{
    using FrontRoomsPoolNicheThrow::PlanBodies;
    using frontrooms::migration::pool::Water;
    FrontRoomsPoolRoute::FPlan Pool;
    auto& Room = Pool.Rooms.AddDefaulted_GetRef();
    Room.Index = 0;
    Room.Origin = {-2, 3};
    Room.Width = 3;
    Room.Depth = 2;
    Room.CeilingY = 4.f;

    const auto Add = [&Pool](FIntPoint At, float Height, Water Kind)
    {
        auto& Cell = Pool.Cells.AddDefaulted_GetRef();
        Cell.Coord = At;
        Cell.Room = 0;
        Cell.Terrain.water = Kind;
        Cell.Terrain.waterY = Height;
    };
    Add({-2, 3}, -.2f, Water::Wade);
    Add({-1, 3}, -.2f, Water::Wade);
    Add({0, 3}, .4f, Water::Wade);
    Add({-2, 4}, -.2f, Water::Wade);
    Add({-1, 4}, 0.f, Water::Dry);
    Add({0, 4}, .4f, Water::Ankle);

    const auto Bodies = PlanBodies(Pool);
    if (!TestEqual(TEXT("An L-shaped basin splits without wetting the deck or merging a higher level"), Bodies.Num(), 3))
        return false;
    TestTrue(TEXT("The two lower-basin shapes preserve the authored wet footprint"),
        Bodies[0].Water.Min == FVector2D(-6., 9.) && Bodies[0].Water.Max == FVector2D(0., 12.)
        && Bodies[2].Water.Min == FVector2D(-6., 12.) && Bodies[2].Water.Max == FVector2D(-3., 15.)
        && FMath::IsNearlyEqual(Bodies[0].Height, -.2, .0001) && FMath::IsNearlyEqual(Bodies[2].Height, -.2, .0001));
    TestTrue(TEXT("The higher connected surface shares a plane while preserving room and ceiling gates"),
        Bodies[1].Water.Min == FVector2D(0., 9.) && Bodies[1].Water.Max == FVector2D(3., 15.)
        && Bodies[1].RoomBounds.Min == FVector2D(-6., 9.) && Bodies[1].RoomBounds.Max == FVector2D(3., 15.)
        && FMath::IsNearlyEqual(Bodies[1].Height, .4, .0001) && Bodies[1].Ceiling == 4.);
    return true;
}

#endif
