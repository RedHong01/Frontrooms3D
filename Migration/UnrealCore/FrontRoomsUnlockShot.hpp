#pragma once

#include "FrontRoomsReceptionDoor.hpp"

namespace frontrooms::unlock_shot {

// FrontRoomsDoorShot's and FrontRoomsExitUnlockCut's picture, on the clock of the unlock that owns the rules.
// Times are seconds since the key was put to the lock, lengths centimetres, angles degrees.
using migration::reception_door::Clamp01;
using migration::reception_door::Smooth;

enum class Lock { Door, Padlock };

inline constexpr float DipCm = 25.f, StandOffCm = 45.f, HingeYaw = 12.f, FovDelta = -14.f;
inline constexpr float ReturnFrom = 1.15f, ReturnTo = 1.55f;
/// A cancel gives the eye back in this time. After the bolt is drawn it is quicker, so a chased player is free.
inline constexpr float CancelBack = .25f, FreeSnap = .15f;
/// A field of view never changes faster than this.
inline constexpr float FovSeconds = .45f, FovBack = .4f;

inline constexpr float KeyShows = .30f, KeyAtLock = .55f, InsertFrom = .55f, InsertTo = .68f, TurnFrom = .68f;
inline constexpr float InsertCm = 2.5f, StandoffCm = 3.f, OutCm = 6.f, KeyLeaves = .20f, CancelKeyOut = .15f;
/// Where the hand brings the key from: low and right in the view.
inline constexpr float HandX = .85f, HandY = .10f, HandCm = 30.f;

constexpr float Ease(float u) {
    u = Clamp01(u);
    const float back = 2.f - 2.f * u;
    return u < .5f ? 4.f * u * u * u : 1.f - back * back * back * .5f;
}

constexpr float TravelSeconds(float distanceCm) {
    const float seconds = .30f + .0012f * distanceCm;
    return seconds < .35f ? .35f : seconds > .55f ? .55f : seconds;
}

constexpr float Returned(float time) { return Ease((time - ReturnFrom) / (ReturnTo - ReturnFrom)); }
constexpr float Lean(float time, float travel) { return Ease(time / travel) * (1.f - Returned(time)); }
constexpr float Narrow(float time, float travel) {
    return Ease(time / (travel > FovSeconds ? travel : FovSeconds)) * (1.f - Returned(time));
}

/// The head tips a fifth of a degree with the key.
constexpr float Roll(float time) {
    using migration::reception_door::PlugDegrees;
    using migration::reception_door::TurnEnd;
    if (time <= TurnFrom) return 0.f;
    return time < TurnEnd ? .2f * PlugDegrees(time) / 90.f : .2f * (1.f - Ease((time - TurnEnd) / (ReturnFrom - TurnEnd)));
}

/// When the plug is back and the key may leave it, and when the key is clear of it.
constexpr float PullFrom(Lock lock) { return lock == Lock::Padlock ? .92f : 1.f; }
constexpr float PullTo(Lock lock) { return lock == Lock::Padlock ? 1.f : ReturnFrom; }

/// The way from the hand to the lock, 0 to 1, and back to the hand afterwards.
constexpr float Brought(float time) { return Ease((time - KeyShows) / (KeyAtLock - KeyShows)); }
constexpr float Taken(float time, Lock lock) { return Ease((time - PullTo(lock)) / KeyLeaves); }

/// How far the key's shoulder stands out of the keyhole.
constexpr float KeyOut(float time, Lock lock) {
    if (time <= KeyAtLock) return StandoffCm + InsertCm;
    if (time < InsertTo) {
        if (lock == Lock::Padlock) {
            // Five pins, each a small step, and the seat.
            constexpr float Pins[] = {.57f, .59f, .61f, .63f, .65f, .68f};
            float steps = 0.f;
            for (const float pin : Pins) steps += Smooth((time - pin + .012f) / .012f);
            return StandoffCm * (1.f - Smooth((time - KeyAtLock) / .015f)) + InsertCm * (1.f - steps / 6.f);
        }
        // The pins catch for 30 ms at 60 percent.
        constexpr float Catch = .03f, At = .6f, Moving = InsertTo - InsertFrom - Catch, CatchFrom = InsertFrom + At * Moving;
        const float in = time < CatchFrom ? (time - InsertFrom) / Moving
            : time < CatchFrom + Catch ? At : (time - InsertFrom - Catch) / Moving;
        return (StandoffCm + InsertCm) * (1.f - Clamp01(in));
    }
    if (time < PullFrom(lock)) return 0.f;
    return OutCm * Smooth((time - PullFrom(lock)) / (PullTo(lock) - PullFrom(lock)));
}

constexpr bool ShowsKey(float time, Lock lock) { return time >= KeyShows && time < PullTo(lock) + KeyLeaves; }

} // namespace frontrooms::unlock_shot
