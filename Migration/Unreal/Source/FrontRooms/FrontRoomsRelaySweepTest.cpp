#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "../../../UnrealCore/FrontRoomsRelaySweep.hpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelaySweepTest, "FrontRooms.Relay.SweepPlan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelaySweepTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    namespace Relay = frontrooms::migration::relay;

    Relay::Director Director;
    Director.Arm();
    for (int32 Second = 0; Second < 300; ++Second) Director.Tick(1.f);
    if (!TestTrue(TEXT("Tier 1 quiet clock requests a real Sweep"), Director.Read().pending &&
        Director.Read().pending->cause == Relay::Cause::Sweep)) return false;

    Relay::PlacementQueries Grid;
    Grid.built = [](GridCoord Cell) { return FMath::Abs(Cell.x) <= 18 && FMath::Abs(Cell.y) <= 18; };
    Grid.sanctuary = [](GridCoord) { return false; };
    Grid.nearStation = [](GridCoord Cell) { return Cell.x == 5 && Cell.y < -1 && Cell.y >= -3; };
    Grid.center = [](GridCoord Cell) { return Relay::Point{3 * Cell.x + 1.5f, 0, 3 * Cell.y + 1.5f}; };
    Grid.passage = [](GridCoord, GridCoord) { return Relay::AcousticPassage{EdgeKind::Open, 0.f}; };
    Grid.fitsUnseen = [](Relay::Point Feet) { return Feet.x > 33.f; };
    const Relay::SweepMap Map{Grid, [](GridCoord Cell) { return GridCoord{Cell.x < 4 ? 0 : 1, Cell.y < -2 ? 0 : 1}; },
        [](GridCoord, GridCoord) { return true; }, [](GridCoord, GridCoord) { return false; }};
    Relay::PlacementRequest Request;
    Request.playerCell = {0, 0};
    Request.playerFeet = Grid.center(Request.playerCell);
    Request.playerForward = {1, 0, 0};
    Relay::PathField Field(Relay::PlayerFieldCap);
    Relay::placement_detail::BuildField(Field, Grid, Request.playerCell);
    const auto Candidates = Relay::SweepFirstCandidates(Map, Request.playerCell, Request.playerFeet,
        {1, 0, 0}, Request.playerForward, Field);
    if (!TestTrue(TEXT("Original zone and heading order begins seven cells ahead"), !Candidates.empty() &&
        Candidates.front().cell == GridCoord{7, 0})) return false;
    uint32 OracleSeed = 20656951;
    const auto Waypoints = Relay::SweepRemaining(Map, Candidates.front().cell, Request.playerFeet, Field, OracleSeed);
    TestTrue(TEXT("Four exact Unity waypoints preserve the picks and RNG"),
        Waypoints == std::vector<GridCoord>{{7, 0}, {12, 3}, {17, 5}, {16, 14}} && OracleSeed == 1088594586u);

    const auto Place = [&](uint32& Seed, GridCoord First, const Relay::placement_detail::Walk* SafeRegion, bool bKeepRoute)
    {
        auto At = Request;
        At.estimateCell = First;
        At.estimate = Grid.center(First);
        At.keepRoute = bKeepRoute;
        if (SafeRegion) At.sweepRegion = [SafeRegion](GridCoord Cell) { return SafeRegion->Find(Cell) != nullptr; };
        return Relay::ChooseArrival(Grid, At, Seed);
    };

    uint32 Seed = 20656951;
    const auto Candidate = Relay::SelectSweep(Map, Request, {1, 0, 0}, Seed,
        [&](GridCoord First, const Relay::placement_detail::Walk* Safe, bool bKeepRoute)
        {
            return Place(Seed, First, Safe, bKeepRoute);
        });
    if (!TestTrue(TEXT("Ordinary native placement is reused with the safe region"),
        Candidate && !Candidate->ruleB && Candidate->placement.warningMetres >= 42.f)) return false;

    const auto SafeLeg = Relay::WalkSweep(Map, Candidate->placement.cell, 64, Relay::SweepDoors::Licensed,
        Field, Request.playerFeet, Candidate->firstLegWarning);
    const auto* Visit = SafeLeg.Find(Candidate->waypoints.front());
    if (!TestNotNull(TEXT("A safe licensed first leg reaches the chosen waypoint"), Visit)) return false;
    while (Visit->steps > 0)
    {
        TestTrue(TEXT("Each step stays outside the 21m warning radius"),
            Relay::placement_detail::WarningAt(Field, Visit->cell, Grid.center(Visit->cell), Request.playerFeet) >= 21.f);
        Visit = &SafeLeg.Visits()[Visit->parent];
    }

    Seed = 20656951;
    const auto Guard = Relay::SelectSweep(Map, Request, {1, 0, 0}, Seed,
        [&](GridCoord First, const Relay::placement_detail::Walk* Safe, bool bKeepRoute) -> std::optional<Relay::Arrival>
        {
            return Safe ? std::nullopt : Place(Seed, First, Safe, bKeepRoute);
        });
    TestTrue(TEXT("When all guarded candidates fail, the original best waypoint gets the Rule B placement"),
        Guard && Guard->ruleB && Guard->tried <= 12 && Guard->waypoints.front() == Candidates.front().cell);
    return !HasAnyErrors();
}

#endif
