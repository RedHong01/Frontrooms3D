#pragma once

#include "FrontRoomsWayfinding.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace frontrooms::migration::way_cue {

inline constexpr float CrossFade = .07f;
inline constexpr float WallSettleCapSeconds = 2.f;
inline constexpr std::array<float, 3> StageTurnAt{.20f, .50f, .80f};
inline constexpr float TurnBackStep = .15f;
inline constexpr float WaveSpeed = 8.f;
inline constexpr float WaveTurnStep = .12f;
inline constexpr float FlowClick = .25f;
inline constexpr float RetractWindow = 2.f;
inline constexpr float PressureRefreshSeconds = .25f;
inline constexpr float UnreachedWaveFactor = 1.4f;
inline constexpr int TurnStates = static_cast<int>(StageTurnAt.size());
inline constexpr int FlowLoop = 6;
inline constexpr float Never = std::numeric_limits<float>::infinity();
inline constexpr int RelayClearCells = 2;
inline constexpr int Slots = wayfinding::Slots;

struct Texel final {
    std::uint8_t from = 0, to = 0, blend = 0, alpha = 0;
    bool operator==(const Texel&) const = default;
};

struct RelaySample final {
    std::optional<GridCoord> cell;
    std::optional<CellRect> room;

    bool Near(GridCoord at) const {
        if (!cell) return false;
        const auto dx = static_cast<std::int64_t>(at.x) - cell->x;
        const auto dy = static_cast<std::int64_t>(at.y) - cell->y;
        return (std::max(std::abs(dx), std::abs(dy)) <= RelayClearCells) ||
            (room && room->Contains(at.x, at.y));
    }
};

struct WarningView final {
    std::optional<GridCoord> player;
    std::span<const GridCoord> room;
    RelaySample relay;
    int revision = 0;
    int buildRadius = wayfinding::MaxBuildRadius;
    bool fieldRebuilt = false;
    // Route returns -1 or the Unity +X/+Z/-X/-Z direction index. The room and Relay room
    // are read from already-generated cells. A field rebuild can reassign a toroidal slot.
    std::function<int(GridCoord)> route;
    std::function<GridCoord(int)> cellAtSlot;
    std::function<bool(GridCoord)> isBuilt;
    // The topology adapter applies ChaseRoute (pressure when it reaches the player, calm elsewhere)
    // and StepAllowed. Only physically open passages propagate the initial chase wave.
    std::function<int(GridCoord)> chaseRoute;
    std::function<bool(GridCoord, int)> stepAllowed;
    std::function<bool(GridCoord, GridCoord)> openWay;
    std::function<bool()> pressureValid;
    std::function<void(GridCoord, GridCoord)> buildPressure;
    bool turnOnly = false;
    bool usePressureRoute = true;
    bool wallOnK00 = true;
};

// FrontRoomsWayCueDriver's warning and chase timing; route topology and rendering are external.
class WarningState final {
public:
    int Stage() const { return stage_; }
    float Clock() const { return clock_; }
    bool Frozen() const { return frozen_; }
    bool WaveActive() const { return wave_; }
    int WaveId() const { return waveId_; }
    bool Paused() const { return paused_; }
    bool WaitingForK00() const { return waitingForK00_; }
    bool ReachedK00Cap() const { return reachedK00Cap_; }
    bool Enabled() const { return !tooWide_; }
    bool HoldPrint() const { return activeCount_ > 0 && Enabled(); }
    int ActiveCells() const { return activeCount_; }
    std::span<const GridCoord> Room() const { return room_; }
    std::span<const Texel, Slots> Texels() const { return texels_; }
    Texel TexelOf(GridCoord c) const { return texels_[Slot(c)]; }

    int StateOf(GridCoord c) const {
        const auto& s = cells_[Slot(c)];
        return s.used && s.cell == c ? s.to : 0;
    }

    int TurnedDir(GridCoord c) const {
        const auto& s = cells_[Slot(c)];
        return s.used && s.cell == c && s.mode != Mode::Idle ? s.dir : -1;
    }

    float RetractAt(GridCoord c) const {
        const auto& s = cells_[Slot(c)];
        return s.used && s.cell == c ? s.retractAt : Never;
    }

    bool Stepping(GridCoord c) const {
        const auto& s = cells_[Slot(c)];
        return s.used && s.cell == c && s.mode == Mode::Flow;
    }

    int WaveStepsFor(GridCoord c) const {
        const auto& s = cells_[Slot(c)];
        return s.used && s.cell == c && waveId_ > 0 && s.waveTag == waveId_ ? s.waveDistance : -1;
    }

    void StartRun(const WarningView& view, int stage = 0) {
        clock_ = 0.f;
        relayAt_ = -1.f;
        paused_ = false;
        tooWide_ = false;
        reachedK00Cap_ = false;
        ResetForFloor(view, stage);
    }

    void ResetForFloor(const WarningView& view, int stage = 0) {
        ResetCells(view);
        stage_ = std::clamp(stage, 0, 2);
        frozen_ = false;
    }

    void Park(const WarningView& view) {
        if (frozen_) return;
        ResetCells(view);
        stage_ = 0;
    }

    void Catch() { frozen_ = true; }
    void SetPaused(bool paused) { paused_ = paused; }

    void SetStage(int value, const WarningView& view) {
        const int previous = stage_;
        stage_ = std::clamp(value, 0, 2);
        if (frozen_ || wave_) return;
        if (previous == 0 && stage_ >= 1) {
            excluded_.fill({});
            UpdateRoom(view);
            for (const auto c : room_) TryTurn(c, false, view);
        } else if (previous >= 1 && stage_ == 0) {
            excluded_.fill({});
            for (int i = 0; i < activeCount_; ++i) {
                auto& s = cells_[active_[i]];
                if (s.retractAt == Never) StartBack(s, clock_);
            }
        }
    }

    bool StartChase(const WarningView& view) {
        if (frozen_ || wave_) return false;
        wave_ = true;
        ++waveId_;
        UpdateRoom(view);
        UpdatePressure(view, true);
        const GridCoord player = view.player.value_or(GridCoord{});
        const auto distances = WaveDistances(view, player);
        for (int slot = 0; slot < Slots; ++slot) {
            const auto c = FieldCell(view, slot);
            if (WaveDir(view, c) < 0) continue;
            int d = distances[slot];
            if (d < 0) {
                const float dx = static_cast<float>(static_cast<std::int64_t>(c.x) - player.x);
                const float dy = static_cast<float>(static_cast<std::int64_t>(c.y) - player.y);
                d = RoundEven(std::sqrt(dx * dx + dy * dy) * UnreachedWaveFactor);
            }
            const int claim = Claim(c);
            if (claim < 0) continue;
            auto& s = cells_[claim];
            s.waveTag = waveId_;
            s.waveDistance = d;
            s.arrive = clock_ + static_cast<float>(d) * MapConstants::CellSizeMeters / WaveSpeed;
            s.retractAt = Never;
            s.retract = Retract::None;
            Activate(claim);
        }
        return true;
    }

    bool EndChase(const WarningView& view) {
        if (frozen_ || !wave_) return false;
        wave_ = false;
        int farthest = 1;
        for (int i = 0; i < activeCount_; ++i) {
            const auto& s = cells_[active_[i]];
            if (s.waveTag == waveId_ && s.arrive == Never && s.mode != Mode::Idle)
                farthest = std::max(farthest, s.waveDistance);
        }
        for (int i = 0; i < activeCount_; ++i) {
            auto& s = cells_[active_[i]];
            if (s.waveTag != waveId_) continue;
            if (s.arrive < Never) { s.arrive = Never; continue; }
            if (s.mode == Mode::Idle) continue;
            if (s.mode == Mode::Back) {
                if (s.pending && s.pendingKind == Turn::Wave) s.pending = false;
                continue;
            }
            s.retractAt = clock_ + (1.f - static_cast<float>(s.waveDistance) / static_cast<float>(farthest)) * RetractWindow;
            s.retract = Retract::Stage;
        }
        for (int i = 0; i < activeCount_; ++i) {
            auto& s = cells_[active_[i]];
            if (s.waveTag == waveId_ || s.retractAt < Never) continue;
            if (stage_ == 0 || !InRoom(s.cell)) StartBack(s, clock_);
        }
        if (stage_ >= 1) {
            excluded_.fill({});
            UpdateRoom(view);
            for (const auto c : room_) TryTurn(c, false, view);
        }
        return true;
    }

    void Tick(float dt, const WarningView& view) {
        if (!paused_) Step(std::min(dt, .1f), view);
    }

    void Step(float dt, const WarningView& view) {
        if (!WaitForK00(dt, view)) clock_ += std::max(0.f, dt);
        tooWide_ = view.buildRadius > wayfinding::MaxBuildRadius;
        if (view.fieldRebuilt) FieldRebuilt(view);
        if (!frozen_) {
            UpdateRoom(view);
            if (wave_) UpdatePressure(view, false);
        }
        for (int i = 0; i < activeCount_;) {
            const int slot = active_[i];
            auto& s = cells_[slot];
            if (!frozen_) AdvanceCell(s, view);
            WriteTexel(slot, view);
            if (s.mode == Mode::Idle && s.arrive == Never && s.retractAt == Never &&
                (s.from == s.to || clock_ - s.fadeAt >= CrossFade)) {
                s.active = false;
                active_[i] = active_[--activeCount_];
            } else {
                ++i;
            }
        }
    }

private:
    enum class Mode : std::uint8_t { Idle, Up, Held, Flow, Back };
    enum class Turn : std::uint8_t { Stage, Wave };
    enum class Retract : std::uint8_t { None, Back, Stage };

    struct Cell final {
        GridCoord cell;
        float fadeAt = -std::numeric_limits<float>::infinity();
        float baseAt = 0.f, next = 0.f, arrive = Never, retractAt = Never;
        int flowClicks = 0, waveTag = 0, waveDistance = 0;
        Mode mode = Mode::Idle;
        Turn kind = Turn::Stage, pendingKind = Turn::Stage;
        Retract retract = Retract::None;
        std::uint8_t from = 0, to = 0, clicks = 0, dir = 0, pendingDir = 0;
        bool used = false, active = false, pending = false, flowAfter = false, pendingFlow = false;
    };

    std::array<Cell, Slots> cells_{};
    std::array<Texel, Slots> texels_{};
    std::array<int, Slots> active_{};
    std::array<std::optional<GridCoord>, Slots> excluded_{}, roomCells_{};
    std::vector<GridCoord> room_, oldRoom_;
    int activeCount_ = 0, stage_ = 0, roomRevision_ = 0, waveId_ = 0, pressureRevision_ = -1;
    float clock_ = 0.f, relayAt_ = -1.f, pressureAt_ = -Never;
    GridCoord pressureRelay_, pressurePlayer_;
    std::optional<GridCoord> roomFor_;
    RelaySample relay_;
    bool frozen_ = false, paused_ = false, tooWide_ = false, wave_ = false;
    float k00Wait_ = 0.f;
    bool waitingForK00_ = false, reachedK00Cap_ = false;

    bool WaitForK00(float dt, const WarningView& view) {
        waitingForK00_ = false;
        bool atRest = activeCount_ > 0 && !tooWide_ && !frozen_ && !view.wallOnK00;
        for (int i = 0; atRest && i < activeCount_; ++i) {
            const auto& cell = cells_[active_[i]];
            atRest = cell.from == 0 && cell.to == 0;
        }
        if (!atRest) {
            k00Wait_ = 0.f;
            return false;
        }
        if (k00Wait_ >= WallSettleCapSeconds) {
            reachedK00Cap_ = true;
            return false;
        }
        k00Wait_ += std::max(0.f, dt);
        waitingForK00_ = true;
        return true;
    }

    static int Slot(GridCoord c) { return wayfinding::CalmRoute::Slot(c); }
    static int Route(const WarningView& view, GridCoord c) { return view.route ? view.route(c) : -1; }
    static GridCoord FieldCell(const WarningView& view, int slot) {
        return view.cellAtSlot ? view.cellAtSlot(slot) : GridCoord{slot % wayfinding::Side, slot / wayfinding::Side};
    }

    static std::uint8_t RestAlpha(const WarningView& view, int slot) {
        const int dir = Route(view, FieldCell(view, slot));
        return dir < 0 ? 0 : static_cast<std::uint8_t>(dir + 4);
    }

    // The driver's two uses of Mathf.RoundToInt take nonnegative inputs.
    static int RoundEven(float value) {
        const int integral = static_cast<int>(value);
        const float fraction = value - static_cast<float>(integral);
        return integral + (fraction > .5f || (fraction == .5f && (integral & 1)));
    }

    void WriteTexel(int slot, const WarningView& view) {
        const auto& s = cells_[slot];
        const float k = s.from == s.to ? 1.f : std::clamp((clock_ - s.fadeAt) / CrossFade, 0.f, 1.f);
        const auto a = s.mode == Mode::Idle && s.to == 0 && (s.from == 0 || k >= 1.f) ?
            RestAlpha(view, slot) : static_cast<std::uint8_t>(s.dir + 4);
        texels_[slot] = s.to == 0 && k >= 1.f ? Texel{0, 0, 0, a} : Texel{s.from, s.to, static_cast<std::uint8_t>(RoundEven(k * 255.f)), a};
    }

    void ResetCells(const WarningView& view) {
        k00Wait_ = 0.f;
        waitingForK00_ = false;
        for (int slot = 0; slot < Slots; ++slot) {
            cells_[slot] = {};
            cells_[slot].cell = FieldCell(view, slot);
            cells_[slot].used = true;
            texels_[slot] = {0, 0, 0, RestAlpha(view, slot)};
        }
        activeCount_ = 0;
        wave_ = false;
        pressureRevision_ = -1;
        pressureAt_ = -Never;
        excluded_.fill({});
        roomCells_.fill({});
        room_.clear();
        oldRoom_.clear();
        roomFor_.reset();
    }

    bool NearRelay(GridCoord c, const WarningView& view) {
        if (relayAt_ != clock_) {
            relayAt_ = clock_;
            relay_ = view.relay;
        }
        return relay_.Near(c);
    }

    int Claim(GridCoord c) {
        const int slot = Slot(c);
        auto& s = cells_[slot];
        if (s.used && s.cell == c) return slot;
        if (s.used && (s.mode != Mode::Idle || s.arrive < Never || s.retractAt < Never)) return -1;
        const bool active = s.active;
        s = {};
        s.cell = c;
        s.used = true;
        s.active = active;
        return slot;
    }

    void Activate(int slot) {
        auto& s = cells_[slot];
        if (s.active) return;
        s.active = true;
        active_[activeCount_++] = slot;
    }

    static void Click(Cell& s, int state, float t) {
        s.from = s.to;
        s.to = static_cast<std::uint8_t>(state);
        s.fadeAt = t;
    }

    static void StartUp(Cell& s, int dir, Turn kind, float t, bool flow) {
        s.mode = Mode::Up;
        s.dir = static_cast<std::uint8_t>(dir);
        s.kind = kind;
        s.baseAt = t;
        s.clicks = 0;
        s.flowAfter = flow;
    }

    static void StartBack(Cell& s, float t) {
        s.pending = false;
        if (s.mode == Mode::Idle || s.mode == Mode::Back) return;
        if (s.mode == Mode::Flow) {
            s.retractAt = std::min(s.retractAt, t);
            s.retract = Retract::Back;
            return;
        }
        s.flowAfter = false;
        if (s.to == 0) {
            s.mode = Mode::Idle;
            return;
        }
        s.mode = Mode::Back;
        s.next = t;
    }

    void Order(int slot, int dir, float t, Turn kind = Turn::Stage, bool flow = false) {
        auto& s = cells_[slot];
        if (s.mode != Mode::Idle && s.mode != Mode::Back) {
            if (s.dir == dir) {
                if (flow) s.flowAfter = true;
                return;
            }
            StartBack(s, t);
        }
        if (s.mode == Mode::Idle) StartUp(s, dir, kind, t, flow);
        else {
            s.pending = true;
            s.pendingKind = kind;
            s.pendingDir = static_cast<std::uint8_t>(dir);
            s.pendingFlow = flow;
        }
        Activate(slot);
    }

    void TryTurn(GridCoord c, bool retry, const WarningView& view) {
        const int slot = Slot(c);
        if (retry && excluded_[slot] == c) return;
        const int dir = Route(view, c);
        if (dir < 0) return;
        if (NearRelay(c, view)) {
            excluded_[slot] = c;
            return;
        }
        const int claim = Claim(c);
        if (claim >= 0 && cells_[claim].retractAt == Never) Order(claim, dir, clock_);
    }

    void StartPending(Cell& s, float t, const WarningView& view) {
        s.pending = false;
        if (s.pendingKind == Turn::Wave) {
            if (wave_) StartUp(s, s.pendingDir, Turn::Wave, t, s.pendingFlow);
            return;
        }
        if (stage_ == 0 || wave_) return;
        const int dir = Route(view, s.cell);
        if (dir < 0) return;
        if (NearRelay(s.cell, view)) {
            excluded_[Slot(s.cell)] = s.cell;
            return;
        }
        StartUp(s, dir, Turn::Stage, t, false);
    }

    void AdvanceCell(Cell& s, const WarningView& view) {
        for (int guard = 0; guard < 64; ++guard) {
            if (s.arrive <= clock_) {
                const float t = s.arrive;
                s.arrive = Never;
                WaveArrive(s, t, view);
                continue;
            }
            switch (s.mode) {
            case Mode::Up: {
                const float t = s.baseAt + (s.kind == Turn::Stage ? StageTurnAt[s.clicks] :
                    static_cast<float>(s.clicks) * WaveTurnStep);
                if (t > clock_) return;
                Click(s, ++s.clicks, t);
                if (s.clicks < TurnStates) continue;
                if (s.flowAfter && wave_ && StepOk(view, s.cell, s.dir)) {
                    s.mode = Mode::Flow;
                    s.flowClicks = 0;
                    s.next = t + WaveTurnStep;
                } else {
                    s.mode = Mode::Held;
                    s.next = t;
                }
                break;
            }
            case Mode::Held:
                if (s.retractAt > clock_) return;
                Resolve(s, std::max(s.retractAt, s.next), view);
                break;
            case Mode::Flow: {
                const float t = s.next;
                if (t > clock_) return;
                if (s.flowClicks % FlowLoop == 0 && t >= s.retractAt) {
                    Resolve(s, t, view);
                    break;
                }
                // During retract a row finishes its loop even if the pressure route changes.
                if (view.turnOnly || (wave_ && !StepOk(view, s.cell, s.dir))) {
                    if (s.to != TurnStates) Click(s, TurnStates, t);
                    s.flowClicks = 0;
                    s.mode = Mode::Held;
                    s.next = t;
                    break;
                }
                Click(s, TurnStates + (++s.flowClicks % FlowLoop), t);
                s.next = t + FlowClick;
                break;
            }
            case Mode::Back: {
                const float t = s.next;
                if (t > clock_) return;
                if (s.to != 0) {
                    Click(s, s.to - 1, t);
                    s.next = t + TurnBackStep;
                    if (s.to > 0 || (s.pending && s.pendingKind == Turn::Wave)) continue;
                }
                s.mode = Mode::Idle;
                if (s.pending) StartPending(s, t, view);
                break;
            }
            default:
                return;
            }
        }
    }

    static int WaveDir(const WarningView& view, GridCoord c) {
        return view.usePressureRoute && view.chaseRoute ? view.chaseRoute(c) : Route(view, c);
    }

    static bool StepOk(const WarningView& view, GridCoord c, int dir) {
        return !view.turnOnly && view.stepAllowed && view.stepAllowed(c, dir);
    }

    void WaveArrive(Cell& s, float t, const WarningView& view) {
        const int dir = WaveDir(view, s.cell);
        if (dir < 0) return;
        const bool flow = StepOk(view, s.cell, dir);
        if (s.mode == Mode::Idle) {
            StartUp(s, dir, Turn::Wave, t, flow);
            return;
        }
        if (s.mode == Mode::Flow) return;
        if ((s.mode == Mode::Held || s.mode == Mode::Up) && s.dir == dir) {
            if (s.mode == Mode::Held && flow) {
                s.mode = Mode::Flow;
                s.flowClicks = 0;
                s.next = t;
            }
            s.flowAfter = flow;
            return;
        }
        Order(Slot(s.cell), dir, t, Turn::Wave, flow);
    }

    void Resolve(Cell& s, float t, const WarningView& view) {
        const bool stageLanding = s.retract == Retract::Stage && stage_ >= 1 && !wave_ && InRoom(s.cell);
        s.retract = Retract::None;
        s.retractAt = Never;
        s.flowAfter = false;
        s.flowClicks = 0;
        const int dir = stageLanding ? Route(view, s.cell) : -1;
        s.next = t;
        if (dir == s.dir) {
            s.mode = Mode::Held;
            return;
        }
        s.mode = Mode::Back;
        s.pending = dir >= 0;
        s.pendingKind = Turn::Stage;
    }

    bool InRoom(GridCoord c) const { return roomCells_[Slot(c)] == c; }

    void UpdatePressure(const WarningView& view, bool force) {
        if (!view.usePressureRoute || !view.relay.cell || !view.buildPressure) return;
        const bool valid = view.pressureValid ? view.pressureValid() : pressureAt_ != -Never;
        force = force || !valid;
        if (!force && clock_ - pressureAt_ < PressureRefreshSeconds) return;
        const auto relay = *view.relay.cell;
        const auto player = view.player.value_or(relay);
        if (!force && valid && relay == pressureRelay_ && player == pressurePlayer_ && view.revision == pressureRevision_) return;
        view.buildPressure(relay, player);
        pressureAt_ = clock_;
        pressureRelay_ = relay;
        pressurePlayer_ = player;
        pressureRevision_ = view.revision;
    }

    std::array<int, Slots> WaveDistances(const WarningView& view, GridCoord player) const {
        std::array<int, Slots> distances;
        distances.fill(-1);
        std::array<int, Slots> queue{};
        int head = 0, tail = 0;
        const auto inWindow = [&](GridCoord c) { return c == FieldCell(view, Slot(c)); };
        const auto enqueue = [&](GridCoord c, int d) {
            const int slot = Slot(c);
            if (distances[slot] >= 0) return;
            distances[slot] = d;
            queue[tail++] = slot;
        };

        if (!room_.empty()) {
            for (const auto c : room_) if (inWindow(c)) enqueue(c, 0);
        } else if (inWindow(player) && view.isBuilt && view.isBuilt(player)) {
            enqueue(player, 0);
        }
        while (head < tail && view.openWay && view.isBuilt) {
            const int slot = queue[head++];
            const auto c = FieldCell(view, slot);
            for (const auto dir : wayfinding::Directions) {
                const GridCoord next{c.x + dir.x, c.y + dir.y};
                if (!inWindow(next) || distances[Slot(next)] >= 0 || !view.isBuilt(next) || !view.openWay(c, next)) continue;
                enqueue(next, distances[slot] + 1);
            }
        }
        return distances;
    }

    void FieldRebuilt(const WarningView& view) {
        for (int slot = 0; slot < Slots; ++slot) {
            auto& s = cells_[slot];
            const auto c = FieldCell(view, slot);
            if (s.active || s.mode != Mode::Idle) {
                if (s.cell != c || (view.isBuilt && !view.isBuilt(c))) {
                    const bool active = s.active;
                    s = {};
                    s.active = active;
                    s.cell = c;
                    s.used = true;
                }
            } else {
                s.used = true;
                s.cell = c;
            }
            if (!s.active) WriteTexel(slot, view);
        }
        roomFor_.reset();
        if (stage_ == 0 || frozen_ || wave_) return;

        for (const auto c : room_) {
            const int slot = Slot(c);
            auto& s = cells_[slot];
            if (!s.used || s.cell != c || s.retractAt < Never || (s.mode != Mode::Up && s.mode != Mode::Held)) continue;
            const int dir = Route(view, c);
            if (dir < 0) StartBack(s, clock_);
            else if (dir != s.dir) Order(slot, dir, clock_);
        }
    }

    void UpdateRoom(const WarningView& view) {
        if (!view.player || (roomFor_ == view.player && roomRevision_ == view.revision)) return;
        roomFor_ = view.player;
        roomRevision_ = view.revision;
        room_.swap(oldRoom_);
        room_.assign(view.room.begin(), view.room.end());
        roomCells_.fill({});
        for (const auto c : room_) roomCells_[Slot(c)] = c;

        for (const auto c : oldRoom_) {
            const int slot = Slot(c);
            if (roomCells_[slot] == c) continue;
            if (excluded_[slot] == c) excluded_[slot].reset();
            auto& s = cells_[slot];
            if (stage_ != 0 && !frozen_ && !wave_ && s.used && s.cell == c && s.retractAt == Never) StartBack(s, clock_);
        }
        if (stage_ != 0 && !frozen_ && !wave_)
            for (const auto c : room_) TryTurn(c, true, view);
    }
};

} // namespace frontrooms::migration::way_cue
