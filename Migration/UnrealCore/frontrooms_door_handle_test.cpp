#include "FrontRoomsDoorHandle.hpp"
#include "FrontRoomsUnlockShot.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using frontrooms::door_handle::Motion;
using frontrooms::door_handle::Pose;
namespace shot = frontrooms::unlock_shot;

namespace {
constexpr float Frame = 1.f / 60.f;

bool Still(const Pose& pose) {
    return std::abs(pose.lever) < 1e-4f && std::abs(pose.latch) < 1e-4f && std::abs(pose.behind) < 1e-4f;
}

void Handles() {
    Motion handle;
    assert(handle.IsStill());

    // A door that opens: down before the leaf moves at 0.10 s, held while it has not left the frame, then home.
    handle.Press();
    float leaf = 0.f, lowest = 0.f;
    int frames = 0;
    for (; !handle.IsStill() && frames < 200; ++frames) {
        const float at = frames * Frame;
        leaf = at < .10f ? 0.f : (at - .10f) * 100.f;
        const Pose pose = handle.Tick(Frame, leaf);
        if (at >= .08f && leaf <= .5f) assert(std::abs(pose.lever - Motion::OpenDegrees) < .1f && pose.latch > .99f);
        assert(pose.lever >= 0.f && pose.lever <= Motion::OpenDegrees + 1e-3f);
        lowest = std::max(lowest, pose.lever);
    }
    assert(lowest > 34.f && frames > 12 && frames < 30);
    assert(Still(handle.Tick(Frame, leaf)));

    // A leaf that never moves is let go after a second and a half.
    handle.Press();
    for (frames = 0; !handle.IsStill() && frames < 200; ++frames) handle.Tick(Frame, 0.f);
    assert(frames > 90 && frames < 110);

    // A locked door gives 20 degrees and is over in 0.4 s. A shoulder yanks it through at once.
    handle.Rattle();
    lowest = 0.f;
    for (frames = 0; !handle.IsStill(); ++frames) lowest = std::max(lowest, handle.Tick(Frame, 0.f).lever);
    assert(std::abs(lowest - 20.f) < .5f && frames >= 23 && frames <= 25);
    handle.Burst();
    lowest = 0.f;
    for (frames = 0; !handle.IsStill(); ++frames) {
        const Pose pose = handle.Tick(Frame, 5.f);
        assert(pose.lever >= 0.f);
        lowest = std::max(lowest, pose.lever);
        if (frames == 1) assert(pose.lever > 34.f);
    }
    assert(lowest <= Motion::OpenDegrees && frames <= 16);

    // The latch clicks home by itself.
    handle.Click();
    const Pose click = handle.Tick(.03f, 0.f);
    assert(click.latch > .99f && click.lever == 0.f);
    handle.Tick(.04f, 0.f);
    assert(handle.IsStill());

    // The unlocked leaf comes from the frame, passes its rest by less than a degree and stands still on it.
    handle.Crack();
    assert(handle.Tick(0.f, 10.f).behind == Motion::CrackDegrees);
    float farthest = 0.f, before = Motion::CrackDegrees;
    for (frames = 0; !handle.IsStill(); ++frames) {
        const float behind = handle.Tick(Frame, 10.f).behind;
        if (frames < 14) assert(behind < before);
        farthest = std::min(farthest, behind);
        before = behind;
    }
    assert(farthest < -.4f && farthest > -1.f && frames <= 37);
    assert(Still(handle.Tick(Frame, 10.f)));
}

void Unlocking() {
    using enum shot::Lock;
    // The head is at the lock before the key is, stays until 1.15 s and is home at 1.55 s.
    const float travel = shot::TravelSeconds(80.f);
    assert(travel > .35f && travel < .55f);
    assert(shot::Lean(0.f, travel) == 0.f && shot::Lean(shot::KeyAtLock, travel) == 1.f);
    assert(shot::Lean(shot::ReturnFrom, travel) == 1.f && shot::Lean(shot::ReturnTo, travel) == 0.f);
    assert(shot::Narrow(1.f, travel) == 1.f && shot::Narrow(shot::ReturnTo, travel) == 0.f);
    for (const auto lock : {Door, Padlock}) {
        assert(!shot::ShowsKey(.29f, lock) && shot::ShowsKey(.31f, lock) && !shot::ShowsKey(1.4f, lock));
        assert(shot::KeyOut(shot::KeyAtLock, lock) == shot::StandoffCm + shot::InsertCm);
        // Seated for the whole turn, and never deeper than the seat.
        for (float at = shot::InsertTo; at < shot::PullFrom(lock); at += Frame) assert(std::abs(shot::KeyOut(at, lock)) < 1e-4f);
        float out = shot::KeyOut(shot::KeyAtLock, lock);
        for (float at = shot::KeyAtLock; at <= shot::InsertTo; at += .001f) {
            assert(shot::KeyOut(at, lock) <= out + 1e-4f && shot::KeyOut(at, lock) >= -1e-4f);
            out = shot::KeyOut(at, lock);
        }
        assert(out < .05f && std::abs(shot::KeyOut(shot::PullTo(lock), lock) - shot::OutCm) < 1e-4f);
        assert(shot::Brought(shot::KeyShows) == 0.f && shot::Brought(shot::KeyAtLock) == 1.f && shot::Taken(shot::PullTo(lock), lock) == 0.f);
    }
}
} // namespace

int main() {
    Handles();
    Unlocking();
    std::cout << "door handle and unlock shot ok\n";
    return 0;
}
