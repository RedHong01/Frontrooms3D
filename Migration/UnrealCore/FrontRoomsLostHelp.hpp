#pragma once

#include "FrontRoomsReplanAsk.hpp"

namespace frontrooms::migration {

struct LostGoal final {
    GridCoord cell;
    bool station = false;

    bool operator==(const LostGoal& other) const { return cell == other.cell && station == other.station; }
    bool operator!=(const LostGoal& other) const { return !(*this == other); }
};

struct LostWatchFrame final {
    std::optional<LostGoal> goal;
    GridCoord playerCell;
    float feetX = 0, feetZ = 0;
    float routeMetres = std::numeric_limits<float>::infinity();
    float dt = 0;
    bool goalBuilt = false, inspecting = false, threatened = false;
};

struct LostWatchEvents final {
    bool stageChanged = false;
    bool replanWanted = false;
};

class LostWatch final {
public:
    static constexpr float ProgressMetres = 6, Stage1Walked = 180, Stage2Walked = 360, Stage3Walked = 600;
    static constexpr float GoalNearMetres = 12, ReplanStraightMetres = 90, TeleportMetres = 1.5f;

    void Reset() { goal_.reset(); NewLeg(); }
    const std::optional<LostGoal>& Goal() const { return goal_; }
    std::int32_t Stage() const { return stage_; }
    float Metres() const { return metres_; }
    float Best() const { return best_; }
    float WalkedSinceProgress() const { return walked_; }
    float GoalStraightMetres() const { return straight_; }
    bool GoalBuilt() const { return goalBuilt_; }
    bool Counting() const { return counting_; }

    LostWatchEvents Update(const LostWatchFrame& frame) {
        const auto oldStage = stage_;
        counting_ = false;
        if (goal_ != frame.goal) {
            goal_ = frame.goal;
            NewLeg();
        }
        if (!goal_) return {oldStage != stage_, false};

        metres_ = frame.routeMetres;
        const auto dx = static_cast<float>(frame.playerCell.x) - static_cast<float>(goal_->cell.x);
        const auto dz = static_cast<float>(frame.playerCell.y) - static_cast<float>(goal_->cell.y);
        straight_ = std::sqrt(dx * dx + dz * dz) * MapConstants::CellSizeMeters;
        goalBuilt_ = frame.goalBuilt;

        float step = 0.0f;
        if (lastSet_) {
            const auto x = frame.feetX - lastX_, z = frame.feetZ - lastZ_;
            step = std::sqrt(x * x + z * z);
            if (step > TeleportMetres) step = 0.0f;
        }
        lastX_ = frame.feetX;
        lastZ_ = frame.feetZ;
        lastSet_ = true;

        const auto reached = metres_ != std::numeric_limits<float>::infinity();
        if (reached) {
            if (best_ == std::numeric_limits<float>::infinity()) best_ = metres_;
            else if (metres_ <= best_ - ProgressMetres) {
                best_ = metres_;
                walked_ = 0;
            }
            if (metres_ <= GoalNearMetres) {
                walked_ = 0;
                stage_ = 0;
                return {oldStage != stage_, false};
            }
        }
        counting_ = reached && frame.dt > 0 && !frame.inspecting && !frame.threatened;
        if (counting_) walked_ += step;
        const auto want = walked_ >= Stage3Walked ? 3 : walked_ >= Stage2Walked ? 2 : walked_ >= Stage1Walked ? 1 : 0;
        stage_ = std::max(stage_, want);
        const auto request = stage_ >= 3 && !replanSent_ && !goalBuilt_ && straight_ > ReplanStraightMetres;
        replanSent_ |= request;
        return {oldStage != stage_, request};
    }

private:
    void NewLeg() {
        best_ = metres_ = std::numeric_limits<float>::infinity();
        stage_ = 0;
        walked_ = 0.0f;
        lastSet_ = replanSent_ = false;
    }

    std::optional<LostGoal> goal_;
    std::int32_t stage_ = 0;
    float metres_ = std::numeric_limits<float>::infinity(), best_ = metres_, straight_ = metres_;
    float walked_ = 0, lastX_ = 0, lastZ_ = 0;
    bool lastSet_ = false, replanSent_ = false, goalBuilt_ = false, counting_ = false;
};

constexpr bool LostHelpSwitch(bool profile, bool harness, bool desktopOverrideOn, bool desktopOverrideOff,
                              bool harnessOptIn, bool desktop) {
    if (!desktop) return !harness && profile;
    return !desktopOverrideOff && (harness ? harnessOptIn : profile || desktopOverrideOn);
}

enum class ReplanRefusal : std::uint8_t { None, Disabled, FirstFloor, NoExit, Devices, NoGoal, NoMap };
enum class ReplanHold : std::uint8_t {
    None, NotPlaying, Sealing, Inspecting, Shot, GlassShot, Key, Climb, Threat, NoBuiltCell,
};
enum class ReplanTick : std::uint8_t { None, Cancelled, Waiting, FrameA, FrameB };

struct ReplanEligibility final {
    std::int32_t floor = 1;
    bool enabled = false, hasMap = true, hasExit = false;
    bool runRooms = false, foil = false, alarmDoors = false, pool = false;

    ReplanRefusal Refusal(const std::optional<LostGoal>& goal) const {
        if (!hasMap) return ReplanRefusal::NoMap;
        if (!enabled) return ReplanRefusal::Disabled;
        if (floor <= 1) return ReplanRefusal::FirstFloor;
        if (!hasExit) return ReplanRefusal::NoExit;
        if (runRooms || foil || alarmDoors || pool) return ReplanRefusal::Devices;
        return goal ? ReplanRefusal::None : ReplanRefusal::NoGoal;
    }
};

struct ReplanFrame final {
    std::optional<LostGoal> goal;
    std::int32_t stage = 0;
    float now = 0, dt = 0;
    bool hasMap = true, hasPlayer = true, playing = true, sealing = false, inspecting = false;
    bool shot = false, glassShot = false, key = false, climb = false, threatened = false, playerBuilt = true;

    ReplanHold Hold() const {
        if (!playing) return ReplanHold::NotPlaying;
        if (sealing) return ReplanHold::Sealing;
        if (inspecting) return ReplanHold::Inspecting;
        if (shot) return ReplanHold::Shot;
        if (glassShot) return ReplanHold::GlassShot;
        if (key) return ReplanHold::Key;
        if (climb) return ReplanHold::Climb;
        if (threatened) return ReplanHold::Threat;
        return playerBuilt ? ReplanHold::None : ReplanHold::NoBuiltCell;
    }
};

class ReplanScheduler final {
public:
    static constexpr float TryEvery = .5f, RetrySeconds = 10;
    static constexpr std::int32_t MaxFailures = 3;

    void BeginFloor() { *this = {}; }
    bool Pending() const { return pending_; }
    std::int32_t Count() const { return count_; }
    std::int32_t Failures() const { return failures_; }

    ReplanRefusal Request(const ReplanEligibility& eligibility, std::optional<LostGoal> goal) {
        const auto refused = eligibility.Refusal(goal);
        if (refused != ReplanRefusal::None) return refused;
        goal_ = goal;
        pending_ = true;
        frameB_ = false;
        clock_ = TryEvery;
        retryAt_ = 0;
        failures_ = 0;
        return ReplanRefusal::None;
    }

    void ProposalReady() { frameB_ = pending_; }

    void Failed(float now) {
        if (!pending_) return;
        frameB_ = false;
        if (++failures_ >= MaxFailures) pending_ = false;
        else retryAt_ = now + RetrySeconds;
    }

    void Committed() {
        if (!pending_) return;
        pending_ = frameB_ = false;
        ++count_;
    }

    ReplanTick Update(const ReplanFrame& frame) {
        if (!pending_ || !frame.hasMap || !frame.hasPlayer) return ReplanTick::None;
        if (!frame.goal || frame.goal != goal_ || frame.stage < 3) {
            pending_ = frameB_ = false;
            return ReplanTick::Cancelled;
        }
        if (frameB_) {
            frameB_ = false;
            return frame.Hold() == ReplanHold::None ? ReplanTick::FrameB : ReplanTick::Waiting;
        }
        clock_ += frame.dt;
        if (clock_ < TryEvery || frame.now < retryAt_) return ReplanTick::None;
        clock_ = 0;
        return frame.Hold() == ReplanHold::None ? ReplanTick::FrameA : ReplanTick::Waiting;
    }

private:
    std::optional<LostGoal> goal_;
    bool pending_ = false, frameB_ = false;
    float clock_ = 0, retryAt_ = 0;
    std::int32_t failures_ = 0, count_ = 0;
};

// C's passive evacuation-sheet timing. The scene provides its visibility,
// occlusion, readiness and room/prediction tests from the live geometry.
class LostSheetLatch final {
public:
    static constexpr float SeenMetres = 6;
    static constexpr std::int32_t SeenFrames = 3;

    bool Step(bool ready, bool inView, float metres) {
        if (seen_) return false;
        glimpsed_ |= ready && inView;
        frames_ = ready && inView && metres <= SeenMetres ? frames_ + 1 : 0;
        if (frames_ < SeenFrames) return false;
        seen_ = true;
        return true;
    }

    bool Seen() const { return seen_; }
    bool Glimpsed() const { return glimpsed_; }
    std::int32_t Frames() const { return frames_; }
    bool MayRemove(bool anyVisible, bool behindArchitecture) const {
        return !anyVisible && (!glimpsed_ || behindArchitecture);
    }

    static constexpr bool MoveDue(bool seen, bool withdrawing, std::int32_t moves, float sinceMove,
                                  bool playerInSheetRoom, bool predictionIsSheets) {
        return !seen && !withdrawing && moves < 12 && sinceMove >= 1.5f
            && !playerInSheetRoom && !predictionIsSheets;
    }

private:
    bool seen_ = false, glimpsed_ = false;
    std::int32_t frames_ = 0;
};

class LostSheetCadence final {
public:
    static constexpr float NextSheetWalked = 360;

    void NewLeg() { *this = {}; }
    float Lost() const { return lost_; }
    std::int32_t SeenThisLeg() const { return seen_; }

    void Walk(float walked) {
        const auto current = std::max(0.0f, walked);
        lost_ += current >= lastWalked_ ? current - lastWalked_ : current;
        lastWalked_ = current;
    }

    void Seen() {
        ++seen_;
        lostAtSeen_ = lost_;
    }

    bool Due(std::int32_t stage, bool live) const {
        return stage >= 2 && !live && (seen_ == 0 || lost_ - lostAtSeen_ >= NextSheetWalked);
    }

private:
    float lost_ = 0, lastWalked_ = 0, lostAtSeen_ = 0;
    std::int32_t seen_ = 0;
};

struct LostSheetDocument final {
    std::int32_t floor = 0, sheet = 0;
    std::uint64_t target = 0;

    bool operator==(const LostSheetDocument& other) const {
        return floor == other.floor && sheet == other.sheet && target == other.target;
    }
    bool operator!=(const LostSheetDocument& other) const { return !(*this == other); }

    std::string Id() const { return "plan:" + std::to_string(floor) + ":sheet:" + std::to_string(sheet); }
    std::string NoteUse(bool exitLocked) const {
        return (exitLocked ? "key:stair:" : "stairdoor:") + std::to_string(floor);
    }
};

struct LostSheetPhoneEvents final {
    std::optional<LostSheetDocument> store;
    std::optional<LostSheetDocument> file;
    bool offerPhone = false;
};

// Uses accumulated read time per paper for the phone's Map and one
// uninterrupted close-up for filing. The caller owns the paper snapshot.
class LostSheetPhoneReader final {
public:
    static constexpr float PlanReadSeconds = 5, DocumentReadSeconds = 1, HintQuietSeconds = .3f;

    void NewRun() { *this = {}; }

    LostSheetPhoneEvents Tick(bool phoneRun, bool phonePresent, bool phoneDead,
                              std::optional<LostSheetDocument> closeUp, float dt) {
        LostSheetPhoneEvents events;
        if (!phoneRun) return events;
        if (active_ != closeUp) {
            if (phonePresent && active_ && openAge_ >= DocumentReadSeconds) events.file = active_;
            active_ = closeUp;
            openAge_ = 0;
        }
        if (!active_ || !phonePresent) return events;
        openAge_ += dt;
        auto& paper = papers_[{active_->floor, active_->sheet}];
        paper.seconds += dt;
        if (paper.seconds >= PlanReadSeconds && !paper.stored) {
            events.store = active_;
            paper.stored = true;
        }
        events.offerPhone = paper.stored && !phoneDead;
        return events;
    }

    static constexpr bool MayRaiseMap(bool offerPhone, float inspectionAge, float cancelAfter) {
        return offerPhone && inspectionAge >= cancelAfter;
    }

private:
    struct Paper final {
        float seconds = 0;
        bool stored = false;
    };
    std::map<std::pair<std::int32_t, std::int32_t>, Paper> papers_;
    std::optional<LostSheetDocument> active_;
    float openAge_ = 0;
};

}  // namespace frontrooms::migration
