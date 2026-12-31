#pragma once

#include "FrontRoomsWayCueToward.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

// The black and white round the Relay (FrontRoomsWarnLook): whole squares of floor, wall and ceiling lose their colour round it, one after
// another and in bursts; the screen of a player who stands wholly in them grows old; near the Relay the picture bulges. This is all of the
// look but its lamps (FrontRoomsWarnLookLamps.hpp) and the picture itself, which reads one Record. How far a square is from the Relay is
// RelayWay's to say, which squares are black and white WarnSquares'. Places are metres from the map's corner, x east and z north; the sides
// of a square are 0 +x, 1 -x, 2 +z, 3 -z. The source computes an expression in double and rounds it as it stores, and so does this.
namespace frontrooms::migration::warn_look {

// Metres of way from which on a square is the real place.
constexpr float Far = 40.f;

// FrontRoomsWarnTuning: every number of the look that may be tuned, by its own name, so that the sets of the source's tools fit. A change
// shows at once. The rules read the spreading, the beat, the age's times, the bulge, the bend and the Relay's light; the rest is the picture's.
struct Tuning final {
    // How long one square takes to turn, its strip to come to rest and the square to turn back, in seconds; how fast it spreads, in m/s.
    float squareSeconds = 1.f, spreadSpeed = 16.f, settleSeconds = .8f, leaveSeconds = 1.f;
    // WarnSquares has these fixed, so nobody can set them here either.
    static constexpr float roomStep = way_cue::WarnSquares::StepMetres, holdSeconds = way_cue::WarnSquares::HoldSeconds,
        reach = way_cue::WarnSquares::Reach;
    // Its beat: halts, bursts and slow stretches instead of one even speed.
    float beatPause = .35f, beatEvery = .45f, beatSurge = .55f, beatRush = 0.f, beatJumble = .25f, beatBack = 0.f, beatSteps = 0.f,
        beatTogether = 1.f, beatScreen = .6f;
    // The strip between the real place and the black and white one.
    float stripWidth = 1.04f, wander = .32f, turnWander = 1.05f, coastSize = 1.15f, ownShare = .34f, colourShare = .33f, redraw = 1.f;
    // The pixels on the surfaces.
    float pixelSize = 40.f, printContrast = 2.f, bwContrast = .35f, grille = 1.f, relief = .2f, shine = 1.f, glow = .02f, breath = 1.f;
    // The screen growing old.
    float ageDelay = .4f, ageClimb = .65f, ageLife = .65f, ageWander = .28f, agePixel = 11.f, ageStrength = 1.f, ageColour = 1.f,
        ageRelief = 1.f, ageOne = 1.f, ageBw = .6f, ageGrille = .2f, ageDead = .003f, ageKeep = .85f, ageBack = 2.f;
    // The black and white picture, and the Relay's own light in it.
    float bwBlack = 0.f, bwMid = 1.f, bwWhite = 1.f, arrowWhite = .82f, printWhite = .22f, snow = .05f, snowSize = 1.f, snowRate = 30.f,
        bareBlack = 1.f, lines = .01f, linesGap = 12.f, relayGlow = 1.f;
    // The old screen at rest.
    float ageRest = .045f, ageLine = 4.f, tubeNoise = .07f;
    // The Relay coming near: the bulge, the pane it lies on, the bend of the lines.
    float bulgeMax = .8f, bulgeFar = 18.f, bulgeNear = 3.f, paneVig = .3f, paneGlass = .11f, paneMirror = 1.2f, paneCorner = .22f,
        paneBow = .05f, paneMargin = .045f, paneRim = .22f, paneShadow = .2f, bend = .007f;

    // False: there is no such value to set.
    bool Set(std::string_view name, float value);
};

// The values that can be set by name, with the ends of their sliders in the source's tools. A set may go beyond them.
struct Setting final {
    std::string_view name;
    float Tuning::*value;
    float low, high;
};

inline constexpr Setting Settings[] = {
    {"squareSeconds", &Tuning::squareSeconds, .4f, 6.f}, {"spreadSpeed", &Tuning::spreadSpeed, 1.5f, 30.f},
    {"settleSeconds", &Tuning::settleSeconds, .1f, 8.f}, {"leaveSeconds", &Tuning::leaveSeconds, .4f, 6.f},
    {"beatPause", &Tuning::beatPause, 0.f, 3.f}, {"beatEvery", &Tuning::beatEvery, .1f, 4.f}, {"beatSurge", &Tuning::beatSurge, 0.f, 1.f},
    {"beatRush", &Tuning::beatRush, -1.f, 1.f}, {"beatJumble", &Tuning::beatJumble, 0.f, 1.f}, {"beatBack", &Tuning::beatBack, 0.f, 1.f},
    {"beatSteps", &Tuning::beatSteps, 0.f, 15.f}, {"beatTogether", &Tuning::beatTogether, 0.f, 1.f},
    {"beatScreen", &Tuning::beatScreen, 0.f, 1.f},
    {"stripWidth", &Tuning::stripWidth, .12f, 3.f}, {"wander", &Tuning::wander, 0.f, 1.2f}, {"turnWander", &Tuning::turnWander, 0.f, 2.2f},
    {"coastSize", &Tuning::coastSize, .2f, 4.f}, {"ownShare", &Tuning::ownShare, .02f, .9f},
    {"colourShare", &Tuning::colourShare, .02f, .9f}, {"redraw", &Tuning::redraw, 0.f, 4.f},
    {"pixelSize", &Tuning::pixelSize, 20.f, 100.f}, {"printContrast", &Tuning::printContrast, 0.f, 5.f},
    {"bwContrast", &Tuning::bwContrast, 0.f, 1.f}, {"grille", &Tuning::grille, 0.f, 2.5f}, {"relief", &Tuning::relief, 0.f, .5f},
    {"shine", &Tuning::shine, 0.f, 4.f}, {"glow", &Tuning::glow, 0.f, .1f}, {"breath", &Tuning::breath, 0.f, 4.f},
    {"ageDelay", &Tuning::ageDelay, 0.f, 3.f}, {"ageClimb", &Tuning::ageClimb, 0.f, 8.f}, {"ageLife", &Tuning::ageLife, .3f, 8.f},
    {"ageWander", &Tuning::ageWander, 0.f, 1.2f}, {"agePixel", &Tuning::agePixel, 5.f, 30.f},
    {"ageStrength", &Tuning::ageStrength, 0.f, 1.f}, {"ageColour", &Tuning::ageColour, 0.f, 1.f},
    {"ageRelief", &Tuning::ageRelief, 0.f, 1.5f}, {"ageOne", &Tuning::ageOne, 0.f, 1.f}, {"ageBw", &Tuning::ageBw, 0.f, 1.f},
    {"ageGrille", &Tuning::ageGrille, .01f, .5f}, {"ageDead", &Tuning::ageDead, 0.f, .05f}, {"ageKeep", &Tuning::ageKeep, 0.f, 1.f},
    {"ageBack", &Tuning::ageBack, .25f, 6.f},
    {"bwBlack", &Tuning::bwBlack, -.15f, .3f}, {"bwMid", &Tuning::bwMid, .4f, 2.5f}, {"bwWhite", &Tuning::bwWhite, .5f, 1.6f},
    {"arrowWhite", &Tuning::arrowWhite, .1f, 1.f}, {"printWhite", &Tuning::printWhite, .02f, .35f}, {"snow", &Tuning::snow, 0.f, .2f},
    {"snowSize", &Tuning::snowSize, 1.f, 8.f}, {"snowRate", &Tuning::snowRate, 5.f, 30.f}, {"bareBlack", &Tuning::bareBlack, 0.f, 1.f},
    {"lines", &Tuning::lines, 0.f, .05f}, {"linesGap", &Tuning::linesGap, 6.f, 60.f}, {"relayGlow", &Tuning::relayGlow, .5f, 3.f},
    {"ageRest", &Tuning::ageRest, 0.f, .2f}, {"ageLine", &Tuning::ageLine, 2.f, 8.f}, {"tubeNoise", &Tuning::tubeNoise, 0.f, .4f},
    {"bulgeMax", &Tuning::bulgeMax, 0.f, 1.f}, {"bulgeFar", &Tuning::bulgeFar, 6.f, 30.f}, {"bulgeNear", &Tuning::bulgeNear, 1.f, 10.f},
    {"paneVig", &Tuning::paneVig, 0.f, .8f}, {"paneGlass", &Tuning::paneGlass, 0.f, .3f}, {"paneMirror", &Tuning::paneMirror, 0.f, 4.f},
    {"paneCorner", &Tuning::paneCorner, 0.f, .6f}, {"paneBow", &Tuning::paneBow, 0.f, .15f},
    {"paneMargin", &Tuning::paneMargin, 0.f, .15f}, {"paneRim", &Tuning::paneRim, 0.f, .8f},
    {"paneShadow", &Tuning::paneShadow, 0.f, .6f}, {"bend", &Tuning::bend, 0.f, .03f},
};

inline bool Tuning::Set(std::string_view name, float value) {
    for (const auto& setting : Settings) {
        if (setting.name != name) continue;
        this->*setting.value = value;
        return true;
    }
    return false;
}

// How long the screen takes to grow old, in seconds. Reduce Flashing has a slower set of its own, which no tuning changes.
inline float AgeSeconds(const Tuning& tune, bool reduceFlashing) {
    const double climb = reduceFlashing ? .6f : tune.ageClimb, life = reduceFlashing ? 1.6f : tune.ageLife,
        wander = reduceFlashing ? .1f : tune.ageWander;
    return static_cast<float>(.15f + climb + 1.15f * life + 1.34f * wander + .35f);
}

// Integers as in the source, so that a square turns at the same moment in both games.
inline std::uint32_t Seed(GridCoord cell, std::uint32_t salt) {
    const auto x = static_cast<std::uint32_t>(cell.x), y = static_cast<std::uint32_t>(cell.y);
    std::uint32_t hash = x * 1597334673u ^ y * 3812015801u ^ salt * 2798796415u;
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    hash *= 0x846ca68bu;
    hash ^= hash >> 16;
    return hash | 1u;
}

inline float Draw(std::uint32_t& rng) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return static_cast<float>(rng & 0xFFFFFFu) / 16777216.f;
}

// A number of a square's own, 0 .. 1, always the same.
inline float Own(GridCoord cell, std::uint32_t salt) {
    std::uint32_t rng = Seed(cell, salt);
    return Draw(rng);
}

inline float Toward(float from, float to, double by) {
    const float step = static_cast<float>(by);
    return std::abs(to - from) <= step ? to : to > from ? from + step : from - step;
}

inline float Smooth(float low, float high, double at) {
    const double t = std::clamp((static_cast<float>(at) - static_cast<double>(low)) / (static_cast<double>(high) - low), 0., 1.);
    return static_cast<float>(t * t * (3. - 2. * t));
}

// How the turning runs on: bursts, each at a pace of its own, and halts between them.
struct Beat final {
    std::uint32_t rng = 0;
    float run = 0.f, pace = 0.f;  // What is left of this burst, in seconds of an even turning, and how much faster than even it goes.
    float hold = 0.f, held = 0.f; // What is left of the halt after it, in seconds, and how long it is.

    // As a share of the even speed: 0 while it halts.
    float Pace() const { return hold > 0.f ? 0.f : run > 0.f ? pace : 1.f; }

    // How long an even turning would have to run to be where this one is after so many seconds.
    float Run(float seconds, const Tuning& tune) {
        if (tune.beatPause <= 0.f && tune.beatSurge <= 0.f) {
            run = hold = 0.f;
            return seconds;
        }
        float got = 0.f;
        for (int i = 0; i < 16 && seconds > 1e-6f; ++i) {
            if (hold > 0.f) {
                const float rest = std::min(seconds, hold);
                hold -= rest;
                seconds -= rest;
                continue;
            }
            if (run <= 0.f) {
                if (rng == 0) rng = 1;
                run = static_cast<float>(std::max(.05f, tune.beatEvery) * (.4f + 1.2f * static_cast<double>(Draw(rng))));
                pace = static_cast<float>(std::pow(2., static_cast<float>(1.6f * static_cast<double>(tune.beatSurge) * (2. * Draw(rng) - 1.))));
            }
            const float go = std::min(seconds * pace, run);
            got += go;
            run -= go;
            seconds = static_cast<float>(seconds - static_cast<double>(go) / pace);
            if (run > 1e-5f) continue;
            run = 0.f;
            hold = held = static_cast<float>(tune.beatPause * (.3f + 1.4f * static_cast<double>(Draw(rng))));
        }
        return got;
    }
};

// A doorway in one side of a square: where its middle lies along the side, counted from the square's own middle toward +x or +z, and how
// wide it is built. A door has no width of its own here and may leave it 0. Metres.
struct Opening final {
    float along = 0.f, width = 0.f;
};

// The map as it stands now.
struct Map final {
    std::function<bool(GridCoord)> built;                                   // Loaded, and not a place the Relay never enters.
    std::function<relay::AcousticPassage(GridCoord, GridCoord)> passage;    // What lies between two of these squares, and what it costs the way.
    std::function<Opening(GridCoord, int)> opening;                         // Of a doorway or a door on this side.
    std::function<float(GridCoord)> ceiling;                                // Metres above the map's floor.
    std::function<bool(GridCoord)> printed;                                 // Its walls carry Level 0's paper.
    std::function<float(GridCoord)> lampShare;                              // What the look leaves of its lamp's light; 1 where it takes none.
    std::function<bool(GridCoord)> station;                                 // Asked only while a warden is staged.
    // The distances the world keeps for its lamps, up to date. Without it, and while it has none, the look builds its own.
    std::function<const relay::RelayWay*()> way;
};

// What the host knows in a frame.
struct Input final {
    float seconds = 0.f;                                                    // 0 in a pause: nothing moves.
    std::optional<relay::Point> relayAt;                                    // Its feet, while it is on the map or staged.
    relay::Point heading;
    bool walking = false;
    bool staged = false;                                                    // Floor 1's warden: how it walks is read from its places.
    bool hasBody = true;                                                    // Something there that can carry its light.
    float ownLamp = 0.f;                                                    // How bright its own square's lamp is, 0 without one.
    relay::Point playerAt;
    float phoneRaise = 0.f;                                                 // 0 .. 1
    bool reduceFlashing = false, reduceMotion = false;
    int revision = 0;                                                       // Another number whenever a chunk, a door or a window changed.
    bool lampsFail = false;                                                 // Some lamp still shows the Relay, so the look goes on.
};

// One square of the table, laid out as the picture's shader reads it.
struct Square final {
    static constexpr std::uint32_t Paper = 1u << 16, InUse = 1u << 17;

    float number = Far;                                                     // Reach + 4 .. reach - 4 the turn; then its strip, to reach - 7.
    float turn = 0.f;                                                       // The host's: how far the wall's arrow is out.
    std::uint32_t arrow = 0;                                                // The host's, a byte each: from, to, blend, message << 2 | direction.
    std::uint32_t sides = 0;                                                // 0-7 two bits a side, 8-11 open, 12-15 a wall drawn, Paper, InUse.
    std::uint32_t lossDark = 0;                                             // 2 x 16 bits: colour it has lost, its lamps out.
    std::uint32_t lampCeiling = 0;                                          // 2 x 16 bits: how bright its lamps are, the host's; ceiling / 8 m.
    std::uint32_t middle = 0x80808080u;                                     // The openings' middles, a byte a side: 0 .. 1 is -1.5 .. 1.5 m.
    std::uint32_t halfWidth = 0x80808080u;                                  // And half their widths: 0 .. 1 is 0 .. 1.5 m.
    GridCoord cell{std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::min()};
};
static_assert(sizeof(Square) == 40 && offsetof(Square, sides) == 12 && offsetof(Square, cell) == 32, "The shader reads 40 bytes a square");

inline std::uint32_t Share16(double share) { return static_cast<std::uint32_t>(std::nearbyint(std::clamp(share, 0., 1.) * 65535.)); }

// Everything of a frame that the picture and the others may read.
struct Record final {
    std::vector<Square> squares = std::vector<Square>(wayfinding::Slots);   // By slot, 64 x 64.
    int inUse = 0;                                                          // None of them: only the screen is left to draw, or nothing.
    GridCoord middle;                                                       // The player's square; the table reaches 31 round it.
    float clock = 0.f;                                                      // Seconds, begins again at 600.
    float relayLoss = 0.f;                                                  // Of the square the Relay stands on: its own pixels go by it.
    float relayLight = 0.f;                                                 // The cool light at its lens in the dark it makes, in Unity's units.
    float age = 0.f, ageSeconds = AgeSeconds({}, false);                    // 0: the screen is new; ageSeconds: all of it is old.
    float tube = 0.f, bend = 0.f;                                           // The bulge and the bend as drawn: a raised phone flattens both.
    std::vector<way_cue::TowardArrow> arrows;                               // The walls' arrows that point at the Relay, for TowardLayer::Tell.

    bool HasScreen() const { return age > 0.f || tube > 0.f || bend > 0.f; }
};

class WarnLook final {
public:
    static constexpr int Window = wayfinding::Side / 2 - 1;                 // Squares each way round the player that the table holds.
    static constexpr int ReadsAFrame = 96;                                  // How many squares are asked of the map in a frame at most.
    static constexpr float RelayLight = 1.6f;

    // A square of the table.
    struct State final {
        GridCoord cell;
        float path = Far;                                                   // Its real distance, eased.
        float even = Far, number = Far;                                     // How far it has turned, and what is shown of that.
        float loss = 0.f, dark = 0.f;
        bool inUse = false;
        bool grey = false;                                                  // Black and white, or on its way there.
        std::uint8_t kinds = 0;                                             // Two bits a side.
        std::int8_t toward = -1;                                            // Which way its arrow was last told to point.
        std::uint32_t building = 0;                                         // The bits of Square::sides that only building changes.
        Beat beat;                                                          // Its own, for a set in which not all halt together.
    };

    // When a square begins to turn, there or back, by the look's clock and by the shared beat's.
    struct Turn final {
        int step = -1;                                                      // How many squares from where the grey went on; -1 not told.
        float clock = -std::numeric_limits<float>::infinity(), march = clock;
    };

    // Rows from south to north, each from west to east.
    struct RowOrder final {
        bool operator()(GridCoord a, GridCoord b) const { return a.y != b.y ? a.y < b.y : a.x < b.x; }
    };

    Tuning tuning;

    explicit WarnLook(Map map) : map_(std::move(map)) {}

    // A run begins: the clock too.
    void Begin() {
        clock_ = 0.f;
        Clear();
    }

    // A new floor: its squares are other squares, so everything is the real place at once, the record too. The clock runs on.
    void Clear() {
        own_.Clear();
        builtAt_.reset();
        lastAt_.reset();
        speed_ = 0.f;
        squares_.Clear();
        chosenAt_.reset();
        turns_.clear();
        shared_ = {};
        march_ = marched_ = slide_ = 0.f;
        states_.assign(wayfinding::Slots, {});
        list_.clear();
        readAt_ = -1;
        arrowsAt_ = 0.f;
        relayDark_ = 0.f;
        ageing_ = false;
        age_ = tube_ = bend_ = severity_ = severeUntil_ = insideFor_ = outsideFor_ = 0.f;
        record_ = {};
        record_.ageSeconds = AgeSeconds(tuning, false);
        TellClock();
    }

    // One frame, after the Relay has moved and before the lamps and the walls' arrows, which go by it.
    const Record& Tick(const Input& in) {
        if (in.seconds <= 0.f) return record_;
        clock_ += in.seconds;
        TellClock();
        const bool walking = ReadWalk(in);
        if (!in.relayAt) {
            own_.Clear();
            builtAt_.reset();
            if (!Busy() && !in.lampsFail) {
                Rest();
                return record_;
            }
        } else if (map_.way && map_.way()) {
            builtAt_.reset();
        } else if (!builtAt_ || builtFor_ != in.revision || builtWalking_ != walking || Flat(*in.relayAt, *builtAt_) > .25f) {
            own_.Build(*in.relayAt, walking, heading_, map_.built, map_.passage);
            builtAt_ = in.relayAt;
            builtFor_ = in.revision;
            builtWalking_ = walking;
            ++fieldBuilds_;
        }
        marched_ = shared_.Run(in.seconds, tuning);
        march_ += marched_;
        slide_ = in.relayAt ? Way().Slide(*in.relayAt) : 0.f;
        record_.middle = CellOf(in.playerAt);
        const bool readAnew = ReadAgain(in.revision);
        ChooseSquares(in.relayAt, readAnew);
        TickTable(in);
        ChooseArrows(in);
        TickRelayLight(in);
        TickScreen(in);
        return record_;
    }

    const Record& Now() const { return record_; }

    // Anything of it still to be seen or easing back. The lamps are the host's to add.
    bool Busy() const {
        return !list_.empty() || squares_.Size() > 0 || age_ > 0.f || tube_ > 0.f || bend_ > 0.f || severity_ > 0.f;
    }

    // The number a place goes by, as the line on the surfaces does: from middle to middle where the way is open, flat toward a wall.
    float NumberAt(relay::Point at) const {
        return Between(at, [this](GridCoord cell) {
            const State* state = Find(cell);
            return state ? state->number : Far;
        });
    }
    // The Relay's own way to a place, nothing of where it is heading, and Far for all beyond.
    float BodyAt(relay::Point at) const {
        const relay::RelayWay& way = Way();
        return Between(at, [&way](GridCoord cell) { return std::min(way.Body(cell), Far); });
    }
    // Black and white to its middle.
    bool IsGrey(GridCoord cell) const {
        const State* state = Find(cell);
        return state && state->number < Tuning::reach;
    }

    // How many squares are black and white or on their way there, which they are, and whether this is one.
    int Squares() const { return static_cast<int>(squares_.Size()); }
    const way_cue::WarnSquares& Set() const { return squares_; }
    bool IsChosen(GridCoord cell) const { return squares_.Contains(cell); }
    // How fast the turning runs now, as a share of its even speed: 0 while all of it halts. The sound listens to this.
    float Pace() const { return shared_.Pace(); }

    // The distances of this frame, and how far their lean has slid since they were built: RelayWay::Ahead(cell, Slide()) is what the squares
    // go by. The lamps take no slide.
    const relay::RelayWay& Way() const {
        const relay::RelayWay* const kept = map_.way ? map_.way() : nullptr;
        return kept ? *kept : own_;
    }
    float Slide() const { return slide_; }

    // The table's entry for a square, or null: it is the real place.
    const State* Find(GridCoord cell) const {
        const State& state = states_[SlotOf(cell)];
        return state.inUse && state.cell == cell ? &state : nullptr;
    }
    template <class Visit> void ForEach(Visit&& visit) const { for (const int slot : list_) visit(states_[slot]); }
    static int SlotOf(GridCoord cell) { return wayfinding::CalmRoute::Slot(cell); }

    // What the look has worked out on the way, for tests and measuring.
    const std::map<GridCoord, Turn, RowOrder>& Turns() const { return turns_; }
    float Clock() const { return clock_; }
    float March() const { return march_; }
    float Marched() const { return marched_; }
    float Severity() const { return severity_; }
    bool Ageing() const { return ageing_; }
    int FieldBuilds() const { return fieldBuilds_; }
    int Choices() const { return choices_; }

private:
    enum Kind : int { Closed, Open, Arch, Door };

    static constexpr std::array<GridCoord, 4> Sides{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
    static constexpr int TakeRing = 13;                                     // Squares: the distances reach no farther.
    static constexpr float DoorWidth = 1.f;

    static GridCoord CellOf(relay::Point at) {
        return {static_cast<int>(std::floor(at.x / relay::OrthogonalMetres)), static_cast<int>(std::floor(at.z / relay::OrthogonalMetres))};
    }
    static GridCoord Beside(GridCoord cell, int side) { return {cell.x + Sides[side].x, cell.y + Sides[side].y}; }
    static float Flat(relay::Point a, relay::Point b) {
        const double x = a.x - b.x, z = a.z - b.z;
        return static_cast<float>(std::sqrt(x * x + z * z));
    }
    std::uint32_t Moment() const { return static_cast<std::uint32_t>(clock_ * 60.); }
    void TellClock() { record_.clock = std::fmod(clock_, 600.f); }

    // The Relay says itself which way it walks. A staged warden is only put from place to place.
    bool ReadWalk(const Input& in) {
        if (!in.relayAt) speed_ = 0.f;
        bool walking = in.relayAt && in.walking;
        if (in.relayAt && in.staged) {
            if (lastAt_) {
                const float metres = Flat(*in.relayAt, *lastAt_);
                speed_ += (std::min(metres / in.seconds, 8.f) - speed_) * (1.f - std::exp(-in.seconds / .2f));
                if (metres > .001f) stagedHeading_ = {(in.relayAt->x - lastAt_->x) / metres, 0.f, (in.relayAt->z - lastAt_->z) / metres};
            }
            walking = speed_ > .3f;
        }
        heading_ = in.staged ? stagedHeading_ : in.heading;
        lastAt_ = in.relayAt;
        return walking;
    }

    // Nothing of it anywhere.
    void Rest() {
        turns_.clear();
        record_.arrows.clear();
        relayDark_ = record_.relayLight = record_.relayLoss = 0.f;
    }

    // What lies on a side: as the table has it, or as it is now.
    int KindOf(GridCoord cell, int side) const {
        const State* state = Find(cell);
        return state ? state->kinds >> 2 * side & 3 : KindNow(cell, side);
    }
    int KindNow(GridCoord cell, int side) const {
        const GridCoord next = Beside(cell, side);
        if (!map_.built(cell) || !map_.built(next)) return Closed;
        switch (map_.passage(cell, next).kind) {
        case EdgeKind::Open: return Open;
        case EdgeKind::Arch: return Arch;
        case EdgeKind::Door: return Door;
        default: return Closed;
        }
    }
    // Whether the Relay could go there: through a door in any state, but through no window.
    bool Passable(GridCoord from, GridCoord to) const {
        if (!map_.built(to)) return false;
        const EdgeKind edge = map_.passage(from, to).kind;
        return edge != EdgeKind::Wall && edge != EdgeKind::Window;
    }

    // ---- which square turns when

    void ChooseSquares(const std::optional<relay::Point>& relayAt, bool readAnew) {
        if (!relayAt) {
            Leave(Chosen());
            squares_.Clear();
            MarkGrey();
            chosenAt_.reset();
            return;
        }
        const bool moved = !chosenAt_ || Flat(*relayAt, *chosenAt_) > Tuning::roomStep;
        if (!moved && !readAnew) return;
        if (moved) {
            chosenAt_ = relayAt;
            ++choices_;
        }
        const std::vector<GridCoord> before = Chosen();
        squares_.Refresh(*relayAt, Way().AheadCell(), readAnew, clock_, map_.built, map_.passage);
        const GridCoord root = CellOf(*chosenAt_);
        if (moved && map_.built(root)) Order(before, root);
        MarkGrey();
    }

    // The new squares turn one after another, those next to the old ones first.
    void Order(const std::vector<GridCoord>& before, GridCoord root) {
        std::map<GridCoord, int, RowOrder> steps;
        std::vector<GridCoord> queue;
        for (const auto cell : before)
            if (squares_.Contains(cell)) {
                steps[cell] = 0;
                queue.push_back(cell);
            }
        if (queue.empty()) { // It begins here, with a beat of its own.
            steps[root] = 0;
            queue.push_back(root);
            shared_ = {};
            shared_.rng = Seed(root, Moment());
        }
        for (std::size_t i = 0; i < queue.size(); ++i) {
            const GridCoord cell = queue[i];
            for (int side = 0; side < 4; ++side) {
                const GridCoord next = Beside(cell, side);
                if (steps.count(next) || !squares_.Contains(next)) continue;
                steps[next] = steps[cell] + 1;
                queue.push_back(next);
            }
        }
        for (const auto& [cell, step] : steps) {
            turns_[cell].step = step;
            if (!std::binary_search(before.begin(), before.end(), cell, RowOrder{})) Start(cell, step);
        }
        std::vector<GridCoord> gone;
        for (const auto cell : before) if (!squares_.Contains(cell)) gone.push_back(cell);
        Leave(gone);
    }

    // The farthest turn back first.
    void Leave(const std::vector<GridCoord>& cells) {
        const auto stepOf = [this](GridCoord cell) {
            const auto found = turns_.find(cell);
            return found == turns_.end() ? -1 : found->second.step;
        };
        int last = 0;
        for (const auto cell : cells) last = std::max(last, stepOf(cell));
        for (const auto cell : cells) {
            const int step = stepOf(cell);
            Start(cell, step < 0 ? 0 : last - step);
        }
    }

    // One after another; with beatRush slowly at first and in a rush at the end (five squares take as long), with beatJumble a little out of
    // their order.
    void Start(GridCoord cell, int order) {
        float place = static_cast<float>(order);
        if (order > 0 && std::abs(tuning.beatRush) > .01f) {
            const float share = static_cast<float>(std::pow(2., -.75f * tuning.beatRush));
            place = std::min(3.f * order, static_cast<float>(5. * (1. - std::pow(share, order)) / (1. - std::pow(share, 5))));
        }
        if (order > 0 && tuning.beatJumble > 0.f)
            place = std::max(0.f, static_cast<float>(place + 1.8f * static_cast<double>(tuning.beatJumble) * (2. * Own(cell, 3) - 1.)));
        const double wait = static_cast<double>(relay::OrthogonalMetres / std::max(.5f, tuning.spreadSpeed)) * place;
        Turn& turn = turns_[cell];
        turn.clock = static_cast<float>(clock_ + wait);
        turn.march = static_cast<float>(march_ + wait);
    }

    std::vector<GridCoord> Chosen() const {
        std::vector<GridCoord> cells;
        squares_.ForEach([&](GridCoord cell) { cells.push_back(cell); });
        std::sort(cells.begin(), cells.end(), RowOrder{});
        return cells;
    }
    void MarkGrey() { for (const int slot : list_) states_[slot].grey = squares_.Contains(states_[slot].cell); }

    // ---- the table

    // After a change of the building every square is read anew, some a frame. True in the frame in which the last of them has been.
    bool ReadAgain(int revision) {
        reads_ = ReadsAFrame;
        const int live = static_cast<int>(list_.size());
        if (readFor_ != revision) {
            readFor_ = revision;
            readAt_ = live - 1;
        }
        if (readAt_ < 0) return false;
        for (readAt_ = std::min(readAt_, live - 1); readAt_ >= 0 && reads_ > 0; --readAt_, --reads_)
            if (map_.built(states_[list_[readAt_]].cell)) Read(list_[readAt_]);
        return readAt_ < 0;
    }

    // Everything of a square that only building changes.
    void Read(int slot) {
        State& state = states_[slot];
        Square& square = record_.squares[slot];
        square.cell = state.cell;
        square.middle = square.halfWidth = 0x80808080u;
        state.kinds = 0;
        state.building = Square::InUse | (map_.printed(state.cell) ? Square::Paper : 0u);
        for (int side = 0; side < 4; ++side) {
            const int kind = KindNow(state.cell, side);
            state.kinds = static_cast<std::uint8_t>(state.kinds | kind << 2 * side);
            if (kind != Closed) state.building |= 1u << (8 + side);
            if (kind != Open) state.building |= 1u << (12 + side);
            if (kind != Arch && kind != Door) continue;
            const Opening opening = map_.opening(state.cell, side);
            PutByte(square.middle, side, opening.along / 3. + .5);
            PutByte(square.halfWidth, side, (opening.width > 0.f ? opening.width : DoorWidth) / 3.);
        }
        square.lampCeiling = Share16(map_.ceiling(state.cell) / 8.) << 16;
    }
    static void PutByte(std::uint32_t& bytes, int side, double share) {
        const float value = static_cast<float>(share * 255.); // Half a step goes to the even one, as Mathf.RoundToInt has it.
        const auto byte = static_cast<std::uint32_t>(std::clamp(std::nearbyint(value), 0.f, 255.f));
        bytes = (bytes & ~(0xFFu << 8 * side)) | byte << 8 * side;
    }

    bool InWindow(GridCoord cell) const {
        return std::abs(cell.x - record_.middle.x) <= Window && std::abs(cell.y - record_.middle.y) <= Window;
    }

    void Use(GridCoord cell) {
        const int slot = SlotOf(cell);
        // The slot may still be another square's, 192 m away. With no reads left this one comes in the next frame.
        if (states_[slot].inUse || reads_ <= 0 || !InWindow(cell) || !map_.built(cell)) return;
        --reads_;
        State& state = states_[slot];
        state = {};
        state.cell = cell;
        state.inUse = true;
        state.grey = squares_.Contains(cell);
        state.beat.rng = Seed(cell, Moment());
        Read(slot);
        list_.push_back(slot);
    }

    void Take(GridCoord round, const relay::RelayWay& way) {
        for (int y = -TakeRing; y <= TakeRing; ++y)
            for (int x = -TakeRing; x <= TakeRing && reads_ > 0; ++x) {
                const GridCoord cell{round.x + x, round.y + y};
                if (!states_[SlotOf(cell)].inUse && way.Ahead(cell, slide_) < Far) Use(cell);
            }
    }

    void Drop(std::size_t i) {
        states_[list_[i]] = {};
        record_.squares[list_[i]] = {};
        list_[i] = list_.back();
        list_.pop_back();
    }

    void TickTable(const Input& in) {
        // One whose chunk has gone, or that lies too far from the player, is gone at once and comes back as a new one.
        for (std::size_t i = list_.size(); i-- > 0;)
            if (const GridCoord cell = states_[list_[i]].cell; !InWindow(cell) || !map_.built(cell)) Drop(i);
        const relay::RelayWay& way = Way();
        if (in.relayAt && way.Found()) {
            Take(CellOf(builtAt_ ? *builtAt_ : *in.relayAt), way);
            if (const auto ahead = way.AheadCell()) Take(*ahead, way);
        }
        squares_.ForEach([this](GridCoord cell) { Use(cell); });

        const double dt = in.seconds;
        for (const int slot : list_) {
            State& state = states_[slot];
            // It comes as fast as it must and goes back unhurried: a Relay that only stops for a moment does not whip it about.
            const float want = in.relayAt ? std::min(way.Ahead(state.cell, slide_), Far) : Far;
            const double gap = static_cast<double>(want) - state.path;
            state.path = Toward(state.path, want, (gap < 0. ? std::max(7., -3. * gap) : std::max(3., .5 * gap)) * dt);
            state.even = Even(state, in.seconds);
            state.number = Shown(state, in);
            // The colour it has lost, for the curve of the greys, and its lamps out: the print glows. Neither goes with a lamp's flicker.
            float metres = in.relayAt ? way.Ahead(state.cell) : relay::Unreachable;
            if (state.number < metres && (in.relayAt || state.number < Tuning::reach)) metres = state.number;
            const float loss = std::isinf(metres) ? 0.f : Smooth(0.f, 1.f, (30. - metres) / 22.5);
            const double dark = in.relayAt ? std::clamp((.35f - static_cast<double>(map_.lampShare(state.cell))) / .25f, 0., 1.) : 0.;
            state.loss = Toward(state.loss, loss, 1.5 * dt);
            state.dark = Toward(state.dark, static_cast<float>(dark), 1.5 * dt);
        }
        for (std::size_t i = list_.size(); i-- > 0;) {
            const State& state = states_[list_[i]];
            if (state.path >= Far - .01f && state.number >= Far - .01f && state.loss <= 0.f && state.dark <= 0.f && !state.grey) Drop(i);
        }
        for (const int slot : list_) {
            const State& state = states_[slot];
            Square& square = record_.squares[slot];
            square.number = state.number;
            square.sides = SidesOf(state) | state.building;
            square.lossDark = Share16(state.loss) | Share16(state.dark) << 16;
        }
        record_.inUse = static_cast<int>(list_.size());
        const State* const under = in.relayAt && way.Found() ? Find(CellOf(*in.relayAt)) : nullptr;
        record_.relayLoss = under ? under->loss : 0.f;
    }

    bool SharesBeat(GridCoord cell) const { return tuning.beatTogether >= 1.f || Own(cell, 7) < tuning.beatTogether; }

    // A whole square at a time. From four above the reach to four below it runs the turn, every pixel at a moment of its own; the last three
    // are the strip's, which runs out of the openings and comes to rest. Leaving, the strip draws back first.
    float Even(State& state, float seconds) {
        constexpr float reach = Tuning::reach;
        const float goal = state.grey ? std::min(state.path, reach - 7.f) : std::max(state.path, reach + 4.f);
        float was = state.even;
        if (!(was < Far - .01f)) was = state.grey ? reach + 4.f : goal;
        if (!state.grey) was = std::max(was, reach - 7.f);
        const bool ours = SharesBeat(state.cell);
        if ((was < reach) != state.grey) {
            const auto turn = turns_.find(state.cell);
            if (turn != turns_.end() && (ours ? march_ < turn->second.march : clock_ < turn->second.clock)) return was;
        }
        const bool settles = state.grey ? was <= reach - 4.f : was < reach - 4.f;
        double speed = settles ? 3. / std::max(.05f, tuning.settleSeconds)
                               : 8. / std::max(.05f, state.grey ? tuning.squareSeconds : tuning.leaveSeconds);
        if (was > reach + 4.01f || was < reach - 7.01f) speed = std::max(speed, 3. * std::abs(static_cast<double>(goal) - was));
        else seconds = ours ? marched_ : state.beat.Run(seconds, tuning); // On its way it goes by its beat.
        return Toward(was, goal, speed * seconds);
    }

    // With beatBack it gives way a little while it halts half way, with beatSteps it only shows how far it was at so many moments a second.
    float Shown(const State& state, const Input& in) const {
        constexpr float reach = Tuning::reach;
        if ((tuning.beatBack <= 0.f && tuning.beatSteps < .5f) || in.reduceFlashing) return state.even;
        double now = state.even;
        if (now > reach + 3.99f || now < reach - 6.99f) return state.even;
        const bool ours = SharesBeat(state.cell);
        const Beat& beat = ours ? shared_ : state.beat;
        if (tuning.beatBack > 0.f && beat.hold > 0.f && beat.held > 0.f) {
            const double most = (state.grey ? 1.6f : -1.6f) * static_cast<double>(tuning.beatBack);
            now += most * std::sin(3.14159274f * (1. - static_cast<double>(beat.hold) / beat.held)) *
                std::clamp((reach + 4. - now) / 1.5, 0., 1.) * std::clamp((now - reach + 4.) / 1.5, 0., 1.);
        }
        if (tuning.beatSteps >= .5f && state.number < reach + 4.01f) {
            const float own = ours ? 0.f : Own(state.cell, 13);
            const auto stepAt = [&](double clock) { return std::floor(static_cast<float>(clock * tuning.beatSteps + own)); };
            if (stepAt(clock_) == stepAt(static_cast<double>(clock_) - in.seconds)) return state.number;
        }
        return static_cast<float>(now);
    }

    // Black and white, or still on its way: until it is wholly the real place its openings toward the others keep their strip.
    bool IsOn(const State& state) const { return state.grey || state.number < Tuning::reach + 3.99f; }
    bool IsOn(GridCoord cell) const {
        const State* state = Find(cell);
        return state ? IsOn(*state) : squares_.Contains(cell);
    }

    // Two bits a side: 0 flat, a wall; 1 the field runs on; 2 the line lies in this opening, 3 in this doorway or door.
    std::uint32_t SidesOf(const State& state) const {
        std::uint32_t code = 0;
        const bool mine = IsOn(state);
        for (int side = 0; side < 4; ++side) {
            const int kind = state.kinds >> 2 * side & 3;
            if (kind == Closed) continue;
            const bool split = mine != IsOn(Beside(state.cell, side));
            code |= (split ? (kind == Open ? 2u : 3u) : 1u) << 2 * side;
        }
        return code;
    }

    template <class Of>
    float Between(relay::Point at, Of&& of) const {
        const GridCoord cell = CellOf(at);
        const double x = std::clamp((at.x - (cell.x + .5) * relay::OrthogonalMetres) / relay::OrthogonalMetres, -.5, .5);
        const double z = std::clamp((at.z - (cell.y + .5) * relay::OrthogonalMetres) / relay::OrthogonalMetres, -.5, .5);
        const int sideX = x >= 0. ? 0 : 1, sideZ = z >= 0. ? 2 : 3;
        const bool openX = KindOf(cell, sideX) != Closed, openZ = KindOf(cell, sideZ) != Closed;
        const GridCoord nextX = Beside(cell, sideX), nextZ = Beside(cell, sideZ);
        const double here = of(cell), byX = openX ? of(nextX) : here, byZ = openZ ? of(nextZ) : here;
        double corner = byX + byZ - here;
        if (openX && openZ && (KindOf(nextX, sideZ) != Closed || KindOf(nextZ, sideX) != Closed)) corner = of(Beside(nextX, sideZ));
        const double low = here + (byX - here) * std::abs(x), high = byZ + (corner - byZ) * std::abs(x);
        return static_cast<float>(low + (high - low) * std::abs(z));
    }

    // ---- the arrows, its light, the screen

    // Where the squares are black and white, not only chosen to be, and wherever the Relay's way is within Near: one step along its way to it.
    // A way that still leads down is kept, so two equal ones never flicker.
    void ChooseArrows(const Input& in) {
        if (clock_ < arrowsAt_) return;
        arrowsAt_ = clock_ + way_cue::TowardLayer::EverySeconds;
        record_.arrows.clear();
        const relay::RelayWay& way = Way();
        for (const int slot : list_) {
            State& state = states_[slot];
            const int last = std::exchange(state.toward, std::int8_t{-1});
            if (!in.relayAt || (state.number >= Tuning::reach && way.Ahead(state.cell) > relay::RelayWay::Near)) continue;
            if (state.cell == CellOf(*in.relayAt) || (in.staged && map_.station(state.cell))) continue;
            const float metres = way.Body(state.cell);
            if (std::isinf(metres)) continue;
            double nearest = static_cast<double>(metres) - .01f;
            int best = -1;
            const auto leads = [&](int dir) {
                const GridCoord next = wayfinding::Next(state.cell, dir);
                const float there = way.Body(next);
                if (!(there < nearest) || !Passable(state.cell, next)) return;
                nearest = there;
                best = dir;
            };
            if (last >= 0) leads(last);
            for (int dir = 0, kept = best; dir < 4 && kept < 0; ++dir) leads(dir);
            if (best < 0) continue;
            state.toward = static_cast<std::int8_t>(best);
            record_.arrows.push_back({state.cell, best});
        }
    }

    // In the dark it makes a cool light at its lens keeps it to be seen: darkness is never cover.
    void TickRelayLight(const Input& in) {
        if (!in.relayAt || !in.hasBody) {
            relayDark_ = record_.relayLight = 0.f;
            return;
        }
        const double dark = 1. - std::clamp(static_cast<double>(in.ownLamp) / .5, 0., 1.);
        relayDark_ = static_cast<float>(relayDark_ + (dark - relayDark_) * (1. - std::exp(-static_cast<double>(in.seconds))));
        record_.relayLight = relayDark_ > .01f ? RelayLight * relayDark_ * std::max(.5f, tuning.relayGlow) : 0.f;
    }

    void TickScreen(const Input& in) {
        constexpr float reach = Tuning::reach;
        const double dt = in.seconds;
        const float number = NumberAt(in.playerAt);
        const float seconds = AgeSeconds(tuning, in.reduceFlashing);
        // A moment of rest after the grey has gone over the player.
        insideFor_ = number < reach - 1.f ? insideFor_ + in.seconds : 0.f;
        outsideFor_ = number > reach + .5f ? outsideFor_ + in.seconds : 0.f;
        if (!ageing_ && insideFor_ >= tuning.ageDelay) ageing_ = true;
        else if (ageing_ && outsideFor_ >= .5f) ageing_ = false;
        const double beat = in.reduceFlashing ? dt : dt + (marched_ - dt) * std::clamp(tuning.beatScreen, 0.f, 1.f);
        if (ageing_) age_ = std::min(seconds, static_cast<float>(age_ + beat));
        else if (tube_ < .05f) age_ = std::max(0.f, static_cast<float>(age_ - tuning.ageBack * beat)); // The glass lies flat first.

        const float body = in.relayAt ? BodyAt(in.playerAt) : Far;
        const double bulge = in.reduceMotion ? 0. : static_cast<double>(tuning.bulgeMax) *
            Smooth(0.f, 1.f, (static_cast<double>(tuning.bulgeFar) - body) / std::max(.5f, tuning.bulgeFar - tuning.bulgeNear)) *
            (1. - Smooth(reach - 1.5f, reach + .5f, number)) * Smooth(.72f, 1.f, static_cast<double>(age_) / seconds);
        tube_ = Toward(tube_, static_cast<float>(bulge), (static_cast<float>(bulge) > tube_ ? .5f : .9f) * dt);
        if (tube_ < 1e-4f) tube_ = 0.f;

        // The bend goes by the straight distance, stays three seconds at its highest and never takes less than four for all of it.
        const float felt = in.relayAt ? Smooth(0.f, 1.f, (34. - Flat(*in.relayAt, in.playerAt)) / 31.) : 0.f;
        const auto ease = [&](double tau) {
            severity_ = static_cast<float>(severity_ + (static_cast<double>(felt) - severity_) * (1. - std::exp(-dt / tau)));
        };
        if (felt > severity_) {
            ease(.6);
            severeUntil_ = clock_ + 3.f;
        } else if (clock_ >= severeUntil_) {
            ease(1.2);
            if (felt <= 0.f && severity_ < 1e-3f) severity_ = 0.f;
        }
        if (in.reduceFlashing || in.reduceMotion) bend_ = 0.f;
        else bend_ = Toward(bend_, tuning.bend * Smooth(.45f, 1.f, severity_), std::max(tuning.bend, .002f) / 4. * dt);

        // While the phone is in hand the picture lies flat: the phone is a layer of its own over it and would slide against its frame.
        const float flat = 1.f - Smooth(0.f, 1.f, in.phoneRaise);
        record_.age = age_;
        record_.ageSeconds = seconds;
        record_.tube = tube_ * flat;
        record_.bend = bend_ * flat;
    }

    Map map_;
    float clock_ = 0.f; // 32 bits, as the source has it: the beats are seeded from it.

    relay::RelayWay own_;
    std::optional<relay::Point> builtAt_, lastAt_;
    int builtFor_ = 0;
    bool builtWalking_ = false;
    relay::Point heading_, stagedHeading_{0.f, 0.f, 1.f};
    float speed_ = 0.f, slide_ = 0.f;

    way_cue::WarnSquares squares_;
    std::optional<relay::Point> chosenAt_;
    std::map<GridCoord, Turn, RowOrder> turns_;
    Beat shared_;
    float march_ = 0.f, marched_ = 0.f; // The shared beat's clock, in seconds of an even turning, and how far it came in this frame.

    std::vector<State> states_ = std::vector<State>(wayfinding::Slots);
    std::vector<int> list_; // The slots in use.
    int readFor_ = 0, readAt_ = -1, reads_ = 0;

    float arrowsAt_ = 0.f, relayDark_ = 0.f;
    bool ageing_ = false;
    float age_ = 0.f, tube_ = 0.f, bend_ = 0.f, severity_ = 0.f, severeUntil_ = 0.f, insideFor_ = 0.f, outsideFor_ = 0.f;
    int fieldBuilds_ = 0, choices_ = 0;
    Record record_;
};

} // namespace frontrooms::migration::warn_look
