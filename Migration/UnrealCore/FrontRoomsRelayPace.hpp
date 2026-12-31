#pragma once

#include "FrontRoomsRelaySweep.hpp"

namespace frontrooms::migration::relay {

// The run's first meetings are gentle. The window opens at the first placement and closes for good at the second warning
// after it, or 240 s after it.
class LearningWindow final {
public:
    enum class Closed : std::uint8_t { No, Episodes, Seconds };
    static constexpr int CloseEpisodes = 2;
    static constexpr float CloseSeconds = 240.f;

    bool HasOpened() const { return opened_; }
    bool IsOpen() const { return opened_ && closed_ == Closed::No; }
    Closed ClosedBy() const { return closed_; }
    int Episodes() const { return episodes_; }

    bool Open() {
        if (opened_) return false;
        opened_ = true;
        openedAt_ = clock_;
        return true;
    }

    // Every frame of play, armed or not. The stage is 0 unless the Relay is on the map. True when it closes now.
    bool Tick(float seconds, int stage) {
        if (seconds > 0.f) clock_ += seconds;
        if (!IsOpen()) return false;
        stage = std::max(0, stage);
        const bool episode = stage >= 1 && lastStage_ == 0;
        lastStage_ = stage;
        if (episode && ++episodes_ >= CloseEpisodes) closed_ = Closed::Episodes;
        else if (clock_ - openedAt_ >= CloseSeconds) closed_ = Closed::Seconds;
        return closed_ != Closed::No;
    }

private:
    bool opened_ = false;
    Closed closed_ = Closed::No;
    int episodes_ = 0, lastStage_ = 0;
    float clock_ = 0.f, openedAt_ = 0.f;
};

// The rules a run is played by, each with its own switch. All off is the pace of 37b356f8.
struct PaceRules final {
    bool encounterPace = false, guarantee = false, learningWindow = false;

    Rules Numbers() const { return encounterPace ? Rules::Paced() : Rules{}; }
    // Floor 1 holds its first call this long, or until 150 cells are explored.
    float FirstSendSeconds() const { return encounterPace ? 60.f : 180.f; }
    float CalmSightMetres() const { return encounterPace ? 15.f : 12.f; }
    float GateWarningSeconds() const { return encounterPace ? 2.f : 3.f; }
    float GateStage2Seconds() const { return encounterPace ? .5f : 1.f; }
};

// The Relay on the map in one frame, as the director is told of it.
struct PaceFrame final {
    bool released = false, chasing = false, breakingDoor = false, lockedOn = false, perceived = false;
    int warningStage = 0;
    float spotting = 0.f;
};

// What lasts a whole run, across its floors: the learning window, and what the director counts of each visit.
class RunPace final {
public:
    void Begin(Director& director, PaceRules rules) {
        *this = {};
        rules_ = rules;
        director.BeginRun(rules.Numbers(), rules.guarantee);
    }

    const PaceRules& ReadRules() const { return rules_; }
    const LearningWindow& Window() const { return window_; }
    bool Chasing() const { return chasing_; }

    SweepRules Sweep(const Director& director) const {
        return SweepRules::Of(rules_.encounterPace, director.SweepStep(), window_.IsOpen());
    }

    // Every frame of play before anything else, armed or not.
    void Tick(Director& director, float seconds, const PaceFrame& frame) {
        const bool out = director.Read().armed && frame.released;
        if (window_.Tick(seconds, out ? frame.warningStage : 0)) director.SetLearningWindow(false);
    }

    // The run's first placement opens the learning window.
    void Placed(Director& director) {
        if (rules_.learningWindow && window_.Open()) director.SetLearningWindow(true);
    }

    // Stage, sight and chase of the frame, in the order the source reports them. Only the first perception of a visit is kept.
    void Observe(Director& director, const PaceFrame& frame) {
        if (frame.released) {
            const bool almost = frame.spotting >= .5f;
            director.NotifyStage(frame.lockedOn ? 3 : frame.warningStage);
            director.NotifyAlmostSeen(almost);
            director.NotifyPlayerPerceivesRelay(frame.perceived);
            if (rules_.guarantee)
                director.NotePerceived(frame.warningStage >= 2 ? Noticed::Stage2 : frame.perceived ? Noticed::Seen :
                    frame.lockedOn ? Noticed::LockOn : almost ? Noticed::Almost : Noticed::None);
        }
        const bool chasing = frame.released && (frame.chasing || (frame.breakingDoor && chasing_));
        if (chasing && !chasing_) {
            if (rules_.guarantee) director.NotePerceived(Noticed::Chase);
            director.NotifyChaseStarted();
        } else if (!chasing && chasing_) {
            director.NotifyChaseEnded();
        }
        chasing_ = chasing;
    }

    // The visit is over, or its Relay was put away: no chase goes on.
    void EndVisit() { chasing_ = false; }

private:
    PaceRules rules_;
    LearningWindow window_;
    bool chasing_ = false;
};

} // namespace frontrooms::migration::relay
