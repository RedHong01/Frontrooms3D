#include "FrontRoomsRelaySafeDoor.hpp"

#include "FrontRoomsRelayPursuit.hpp"
#include "FrontRoomsVestibuleTransition.hpp"

#include <cassert>
#include <iostream>

using namespace frontrooms::migration;
using namespace frontrooms::migration::relay;

int main() {
    SafeDoorBeat door;
    assert(!door.Active());
    assert(door.TickHunt(true, true) == SafeDoorEvent::None);
    door.Begin();
    assert(door.Active() && door.Phase() == SafeDoorPhase::Approach);
    door.Advance(.25f);
    assert(door.TickHunt(false, false) == SafeDoorEvent::None);
    assert(door.TickHunt(true, false) == SafeDoorEvent::Stopped);
    assert(door.TickHunt(true, false) == SafeDoorEvent::None);
    door.Advance(1.19f);
    assert(door.TickHunt(false, false) == SafeDoorEvent::None);
    door.Advance(.02f);
    assert(door.TickHunt(false, false) == SafeDoorEvent::Left);
    assert(door.TickHunt(false, false) == SafeDoorEvent::None);
    door.MovedFromStop(3.99f);
    assert(door.Active());
    door.MovedFromStop(4.f);
    assert(!door.Active());

    door.Begin();
    door.Advance(8.f);
    assert(door.Active());
    door.Advance(.01f);
    assert(!door.Active() && door.TickHunt(true, true) == SafeDoorEvent::None);
    door.Begin();
    assert(door.TickHunt(false, true) == SafeDoorEvent::Stopped);
    door.Clear();
    assert(door.TickHunt(true, false) == SafeDoorEvent::None);

    Pursuit relay;
    PursuitFrame input;
    input.seconds = .2f;
    input.motion = PursuitMotion::Hunt;
    input.sees = input.released = input.built = true;
    input.eyeMetres = input.straightMetres = input.flatMetres = input.pathMetres = 10.f;
    int almost = 0;
    for (int frame = 0; frame != 4; ++frame) {
        const auto& state = relay.BeginFrame(input);
        almost += state.events.almost;
    }
    assert(almost == 1);
    relay.ResetVisit();
    input.atSafeDoor = true;
    for (int frame = 0; frame != 4; ++frame)
        assert(!relay.BeginFrame(input).events.almost);

    WalkableStairTransition stair;
    VestibuleTransition vestibule;
    const auto CanSeal = [&](bool chasing) {
        const bool allowed = !door.HoldsExitSeal(chasing);
        constexpr float depth = WalkableStairGeometry::SealDepth + .05f;
        const bool walkable = stair.CanSeal(allowed, true, depth, .7f);
        assert(walkable == vestibule.CanSeal(allowed, true, depth, .7f));
        return walkable;
    };
    assert(CanSeal(false));
    auto quietStair = stair;
    auto quietVestibule = vestibule;
    quietStair.OnSealRequested(true);
    quietVestibule.OnSealRequested(true);
    quietStair.OnExitLatched();
    quietVestibule.OnExitLatched();
    assert(quietStair.TickExit(.30f, true) == StairEvent::ChangeFloor);
    assert(quietVestibule.TickExit(.30f) == StairEvent::ChangeFloor);

    relay.ResetVisit();
    input = {};
    input.seconds = .25f;
    input.motion = PursuitMotion::Listen;
    input.released = input.built = input.clearTouch = true;
    input.eyeMetres = input.straightMetres = input.flatMetres = 1.2f;
    assert(relay.BeginFrame(input).events.acquired);
    input.seconds = 1.7f;
    assert(relay.BeginFrame(input).events.chaseStarted);
    assert(!CanSeal(relay.Read().inChase)); // Floor update runs before the pursuer's next tick.
    input.motion = PursuitMotion::Chase;
    input.seconds = .1f;
    input.sanctuary = input.exitArea = true;
    assert(relay.BeginFrame(input).events.exitApproach);
    door.Begin();
    assert(door.TickHunt(true, false) == SafeDoorEvent::Stopped && !CanSeal(false));
    door.Advance(1.21f);
    assert(door.TickHunt(false, false) == SafeDoorEvent::Left && !CanSeal(false));
    door.MovedFromStop(4.f);
    assert(CanSeal(false));
    stair.OnSealRequested(true);
    vestibule.OnSealRequested(true);
    stair.OnExitLatched();
    vestibule.OnExitLatched();
    assert(stair.TickExit(.30f, true) == StairEvent::ChangeFloor);
    assert(vestibule.TickExit(.30f) == StairEvent::ChangeFloor);

    assert(HeardFootCaption(FootCue::AlmostSeen, false, .55f) == FootCaption::None);
    assert(HeardFootCaption(FootCue::AlmostSeen, true, .55f) == FootCaption::StopsAndTurns);
    assert(HeardFootCaption(FootCue::SafeDoorStop, true, .55f) == FootCaption::None);
    assert(HeardFootCaption(FootCue::Step, true, .20f) == FootCaption::HeavySteps);
    assert(HeardFootCaption(FootCue::Step, true, .21f) == FootCaption::MuffledHeavySteps);
    std::cout << "Relay approach, stop, give-up, leave, and audible scuff captions match\n";
}
