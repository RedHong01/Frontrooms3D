#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace frontrooms::migration::unlockAudio {

enum class Track { Reception, Exit };
enum class Place { Keyway, Padlock, ChainAtBar };

struct Cue {
    const char* event;
    Place place = Place::Keyway;
};

struct Beat {
    float at;
    Cue cue;
    bool shotOnly = false;
};

inline constexpr float Commit = .86f;
inline constexpr float Insert = .55f;
inline constexpr float LastExitBeat = .95f;
inline constexpr float BeatTolerance = .00001f;
inline constexpr Cue Withdraw{"event:/Mechanism/Lock/KeyWithdraw"};
inline constexpr Beat ExitShotBar{.92f, {"event:/Mechanism/Door/ExitBar"}, true};

// FrontRoomsDoorShot / FrontRoomsSoundDirector.OnDoorShotBeat.
inline constexpr std::array<Beat, 6> Reception{{
    {Insert, {"event:/Mechanism/Lock/KeyInsert"}},
    {.68f, {"event:/Mechanism/Lock/KeyTurn"}},
    {Commit, {"event:/Mechanism/Lock/BoltRetract"}},
    {.90f, Withdraw},
    {.92f, {"event:/Mechanism/Lock/KnobTurn"}},
    {1.20f, {"event:/Mechanism/Lock/KnobReturn"}},
}};

// FrontRoomsExitUnlockCut.cueTimes and FrontRoomsExitChainFall.RunCue.
// The five insert ticks are one Studio take. ExitBar belongs to the door
// shot, while the dedicated cut continues on its own after a committed skip.
inline constexpr std::array<Beat, 9> Exit{{
    {.57f, {"event:/Mechanism/Lock/PadlockKeyIn", Place::Padlock}},
    {.68f, {"event:/Mechanism/Lock/PadlockKeySeat", Place::Padlock}},
    {.68f, {"event:/Mechanism/Lock/PadlockKeyTurn", Place::Padlock}},
    {Commit, {"event:/Mechanism/Lock/PadlockRelease", Place::Padlock}},
    {.88f, {"event:/Mechanism/Lock/PadlockSwivel", Place::Padlock}},
    ExitShotBar,
    {.92f, {"event:/Mechanism/Lock/KeyWithdraw", Place::Padlock}},
    {.93f, {"event:/Mechanism/Door/ExitChainSlip", Place::Padlock}},
    {LastExitBeat, {"event:/Mechanism/Door/ExitChainRun", Place::ChainAtBar}},
}};

constexpr bool WithdrawOnCancel(float elapsed, bool committed) {
    return !committed && elapsed + BeatTolerance >= Insert;
}

constexpr bool NeedsExitBarForClassicSkip(float elapsed) {
    return elapsed + BeatTolerance < ExitShotBar.at;
}

template <typename Emit>
constexpr void Advance(Track track, std::int32_t& next, float elapsed, bool committed, bool shotLive, Emit emit) {
    const std::span<const Beat> timeline = track == Track::Reception ? std::span<const Beat>(Reception) : std::span<const Beat>(Exit);
    while (static_cast<std::size_t>(next) < timeline.size()) {
        const auto& beat = timeline[static_cast<std::size_t>(next)];
        const float tolerance = beat.at == Commit ? .0001f : BeatTolerance;
        if (elapsed + tolerance < beat.at || (!committed && beat.at >= Commit)) break;
        ++next;
        if (shotLive || !beat.shotOnly) emit(beat.cue);
    }
}

} // namespace frontrooms::migration::unlockAudio
