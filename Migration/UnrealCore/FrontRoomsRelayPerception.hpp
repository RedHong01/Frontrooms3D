#pragma once

#include "FrontRoomsRelayAcoustics.hpp"
#include "FrontRoomsRelayPursuit.hpp"

namespace frontrooms::migration::relay {

// Serialized in the same order as FrontRoomsRelayHeard.
enum class HeardResponse : std::uint8_t { None, Deaf, OutOfRange, Queued, Linked, Retargeted, Repeat, RepeatHeld, Outweighed, Limited };

struct PerceptionFrame final {
    float clock = 0.f;
    PursuitMotion motion = PursuitMotion::Dormant;
    GridCoord routeCell;
    bool released = false;
    bool lockingOn = false;
    bool seesNow = false;
    bool fading = false;
    bool cautiousSpent = false;
};

struct PerceptionMap final {
    std::function<bool(GridCoord)> built;
    std::function<bool(GridCoord)> allowedEstimate;
    std::function<AcousticPassage(GridCoord, GridCoord)> passage;
    std::function<Point(GridCoord)> center;
    // Use the hunter's original run sequence, shared with its route and search choices.
    std::function<std::uint32_t()> nextRandom;
};

struct NoiseEstimate final {
    GridCoord cell;
    Point point;
};

struct SenseLink final {
    NoiseEstimate estimate;
    int errorCells = 0;
    float margin = 0.f, marginNow = 0.f, age = 0.f;
    int repeats = 0;
    bool cautious = false;
};

struct PerceptionEvents final {
    std::optional<NoiseEstimate> investigate;
    std::optional<Point> listenPoint;
    std::optional<Point> lastKnown;
    bool restartFullSearch = false;
    bool spentCautious = false;
    bool wayOutLook = false;
    // License the actual audible door and note sight history before consuming this noise's acceptance.
    bool audible = false;
    // A door that visibly moved in Chase or during a lock can earn a license, even though the ears stayed deaf.
    bool checkVisibleDoor = false;
};

struct PerceptionState final {
    HeardResponse lastHeard = HeardResponse::None;
    float lastMetres = 0.f, lastRange = 0.f, lastMargin = 0.f;
    int lastErrorCells = 0;
    int links = 0, retargets = 0, totalRetargets = 0;
    bool cautious = false, lastKnownWasHeard = false;
    PerceptionEvents events;
};

class Perception final {
public:
    static constexpr float LinkDecayPerSecond = 1.5f;
    static constexpr float RetargetSeconds = 1.5f;
    static constexpr float RepeatSeconds = 6.f;
    static constexpr int RepeatCells = 2;

    const PerceptionState& Read() const { return state_; }
    bool IsQueued() const { return queued_.has_value(); }

    std::optional<SenseLink> Link(float clock) const {
        if (!estimate_) return {};
        const float age = clock - linkTime_;
        return SenseLink{*estimate_, linkError_, linkMargin_, linkMargin_ - LinkDecayPerSecond * age, age, repeats_, state_.cautious};
    }

    // A normal dispatch begins a new encounter; a handoff keeps its heard counts. Park only clears the link.
    void ClearLink() {
        estimate_.reset();
        queued_.reset();
        linkError_ = repeats_ = 0;
        linkMargin_ = 0.f;
        retargetAt_ = -Unreachable;
        state_.cautious = state_.lastKnownWasHeard = false;
        state_.events = {};
    }

    void BeginDispatch(bool handoff) {
        SightReplacesHearing();
        if (!handoff) state_.links = state_.retargets = 0;
    }

    void SightReplacesHearing() {
        ClearLink();
        heardDoor_.reset();
    }

    void ClearVisit() { SightReplacesHearing(); }

    void NoteHeardDoor(GridCoord a, GridCoord b, float clock, bool sawBefore, bool seesNow) {
        if (sawBefore && !seesNow) heardDoor_ = DoorEvidence{a, b, clock};
    }

    struct DoorEvidence final { GridCoord a, b; float time; };
    const std::optional<DoorEvidence>& HeardDoorSinceSight() const { return heardDoor_; }
    void ClearHeardDoor() { heardDoor_.reset(); }
    void ConsumeHeardLastKnown() { state_.lastKnownWasHeard = false; }

    HeardResponse Hear(const PerceptionFrame& frame, const HearingResult& heard, Point point, const PerceptionMap& map) {
        state_.events = {};
        state_.lastHeard = HeardResponse::Deaf;
        if (!frame.released || !std::isfinite(frame.clock)) return state_.lastHeard;
        if (frame.lockingOn || (frame.motion == PursuitMotion::Chase && frame.seesNow)) {
            state_.events.checkVisibleDoor = true;
            return state_.lastHeard;
        }
        const bool breaking = frame.motion == PursuitMotion::BreakDoor;
        if (!breaking && frame.motion != PursuitMotion::Chase && !MayHear(frame)) return state_.lastHeard;
        if (heard.result == Hearing::OutOfRange) {
            state_.lastHeard = HeardResponse::OutOfRange;
            return state_.lastHeard;
        }
        if (heard.result != Hearing::Heard) return state_.lastHeard;

        state_.lastMetres = heard.route.metres;
        state_.lastRange = heard.range;
        state_.lastMargin = heard.margin;
        state_.lastErrorCells = heard.errorCells;
        state_.events.audible = true;
        const Sample sample{point, heard.sourceCell, heard.otherSideOfOpening, std::clamp(heard.errorCells, 0, 3), heard.margin, frame.clock};
        if (breaking) {
            state_.lastHeard = HeardResponse::Outweighed;
            if (!queued_ || sample.margin >= queued_->margin - LinkDecayPerSecond * (sample.time - queued_->time)) {
                queued_ = sample;
                state_.lastHeard = HeardResponse::Queued;
            }
        } else {
            Take(frame, sample, map);
        }
        return state_.lastHeard;
    }

    HeardResponse Flush(const PerceptionFrame& frame, const PerceptionMap& map) {
        state_.events = {};
        if (!queued_ || frame.motion == PursuitMotion::BreakDoor) return state_.lastHeard;
        const Sample sample = *queued_;
        queued_.reset();
        if (!frame.released) return state_.lastHeard;
        const bool deaf = frame.motion == PursuitMotion::Chase ? frame.seesNow : !MayHear(frame);
        if (!deaf) Take(frame, sample, map);
        return state_.lastHeard;
    }

private:
    struct Sample final {
        Point point;
        GridCoord cell;
        std::optional<GridCoord> opposite;
        int error;
        float margin, time;
    };

    static constexpr float TimeSlack = 1e-4f, SideSlack = .5f;
    PerceptionState state_;
    std::optional<NoiseEstimate> estimate_;
    std::optional<Sample> queued_;
    std::optional<DoorEvidence> heardDoor_;
    PathField earField_;
    int linkError_ = 0, repeats_ = 0;
    float linkMargin_ = 0.f, linkTime_ = 0.f, retargetAt_ = -Unreachable;

    static bool MayHear(const PerceptionFrame& frame) {
        return !((frame.motion == PursuitMotion::Withdraw || frame.fading) && frame.cautiousSpent);
    }

    static int CellsApart(GridCoord a, GridCoord b) {
        return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
    }

    void Upgrade(const PerceptionFrame& frame) {
        if (!state_.cautious) return;
        state_.cautious = false;
        state_.events.restartFullSearch = frame.motion == PursuitMotion::Search && !frame.fading;
    }

    void Take(const PerceptionFrame& frame, const Sample& sample, const PerceptionMap& map) {
        const bool had = estimate_.has_value();
        const float age = had ? std::max(0.f, sample.time - linkTime_) : 0.f;
        const float current = had ? linkMargin_ - LinkDecayPerSecond * age : -Unreachable;
        const bool repeat = had && age <= RepeatSeconds && CellsApart(sample.cell, estimate_->cell) <= RepeatCells;
        const bool limited = had && frame.clock - retargetAt_ + TimeSlack < RetargetSeconds;
        int error = sample.error;
        if (repeat) {
            linkMargin_ = std::max(current, sample.margin);
            linkTime_ = sample.time;
            ++repeats_;
            if (limited) {
                Upgrade(frame);
                state_.lastHeard = HeardResponse::RepeatHeld;
                return;
            }
            error = std::min(linkError_, sample.error) / 2;
            linkError_ = error;
        } else if (had) {
            if (sample.margin < current) {
                state_.lastHeard = HeardResponse::Outweighed;
                return;
            }
            if (limited) {
                state_.lastHeard = HeardResponse::Limited;
                return;
            }
        }
        estimate_ = DrawEstimate(sample, error, frame.routeCell, map);
        if (!repeat) {
            linkMargin_ = sample.margin;
            linkTime_ = sample.time;
            repeats_ = 0;
            linkError_ = error;
        }
        retargetAt_ = frame.clock;
        state_.lastHeard = repeat ? HeardResponse::Repeat : had ? HeardResponse::Retargeted : HeardResponse::Linked;
        ++state_.links;
        if (had) {
            ++state_.retargets;
            ++state_.totalRetargets;
        }
        if (frame.motion == PursuitMotion::Chase) {
            state_.events.lastKnown = estimate_->point;
            state_.lastKnownWasHeard = true;
            return;
        }
        state_.events.wayOutLook = frame.motion == PursuitMotion::Withdraw;
        state_.events.spentCautious = frame.fading || state_.events.wayOutLook;
        state_.cautious = !repeat;
        state_.events.investigate = estimate_;
        state_.events.listenPoint = error <= 0 ? sample.point : estimate_->point;
    }

    NoiseEstimate DrawEstimate(const Sample& sample, int error, GridCoord listener, const PerceptionMap& map) {
        NoiseEstimate estimate{sample.cell, sample.point};
        if ((error <= 0 && !sample.opposite) || !map.built || !map.allowedEstimate || !map.passage || !map.center)
            return estimate;

        earField_.Build(listener, {}, map.built, map.passage);
        if (sample.opposite) {
            const float near = earField_.At(sample.cell).metres;
            const float far = earField_.At(*sample.opposite).metres;
            if (map.allowedEstimate(*sample.opposite) && std::isfinite(far) && (far > near || !std::isfinite(near)))
                estimate.cell = *sample.opposite;
            estimate.point = map.center(estimate.cell);
        }
        if (error <= 0 || !map.nextRandom) return estimate;
        const float side = earField_.At(estimate.cell).openingCost;
        if (!std::isfinite(side)) return estimate;

        struct Step { GridCoord cell; int distance; };
        constexpr GridCoord directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        // Depth <= 3 reaches at most 25 cells in a cardinal BFS in insertion order.
        std::array<Step, 25> frontier{};
        std::array<GridCoord, 24> choices{};
        frontier[0] = {estimate.cell, 0};
        std::size_t tail = 1, choiceCount = 0;
        for (std::size_t head = 0; head < tail; ++head) {
            const auto step = frontier[head];
            if (step.distance >= error) continue;
            for (const auto d : directions) {
                const GridCoord next{step.cell.x + d.x, step.cell.y + d.y};
                if (!map.built(next)) continue;
                const auto end = frontier.begin() + tail;
                if (std::find_if(frontier.begin(), end, [&](const Step& visited) { return visited.cell == next; }) != end)
                    continue;
                const auto edge = map.passage(step.cell, next);
                if (edge.kind == EdgeKind::Wall || (edge.kind == EdgeKind::Window && edge.cost > 0.f)) continue;
                frontier[tail++] = {next, step.distance + 1};
                if (map.allowedEstimate(next) && std::abs(earField_.At(next).openingCost - side) < SideSlack)
                    choices[choiceCount++] = next;
            }
        }
        if (choiceCount) {
            estimate.cell = choices[map.nextRandom() % choiceCount];
            estimate.point = map.center(estimate.cell);
        }
        return estimate;
    }
};

} // namespace frontrooms::migration::relay
