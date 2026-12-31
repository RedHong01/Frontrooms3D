#pragma once

#include "FrontRoomsGlassDebris.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// What a struck and broken door sheds, after the original's FrontRoomsDoorBreakVfx: sifting dust, grit, crumbs, chips, thin
// haze and the dust that stays on the floor. Emitters, counts, sizes, speeds, keyed random numbers and the 1/120 s steps are
// the original's, so a door sheds the same grains in both engines, and a phone shows the first part of the same lists.
// Nothing here is heard, seen by the pursuer or collided with.
// Frame: the doorway, x to the side the leaf bursts to, y up, z along the shut leaf from the hinge. Metres and seconds.
namespace frontrooms::migration::door_dust {

using Vec = GlassMotionVector;
using Quat = GlassMotionTurn;
inline float Mix(float a, float b, float t) { return a + (b - a) * t; }
inline constexpr float Pi = 3.14159265358979f, Radians = GlassMotionTurn::Radians;

enum class Emitter : std::uint8_t {
    HeadSift = 1, SplitBreath, SplitThrough, SlotOpen, SlotTrickle, NotchBurst, NotchTrickle, PivotTear, EdgeShake, FrameJoint,
    SteelFlakes, SteelSeam, SteelAnchors
};
enum Tone : std::uint8_t { Core, Stile, Face, Frame, Metal, Gypsum, Settled, Glue, ToneCount };
inline constexpr int Shades = 8;
enum class Matter : std::uint8_t { Core, Stile, Face };
enum class HazeTone : std::uint8_t { Wood, Settled, Gypsum, Core };

struct Grain final {
    Vec at, velocity;
    float size = 0.f, fall = 1.f, age = 0.f, rested = 0.f, fading = 0.f, sway = 0.f, swayRate = 0.f, swayPhase = 0.f;
    Vec colour;                   // linear
    float roll = 0.f;             // 0..1, this grain's own number
    enum class State : std::uint8_t { Flying, Resting, Sinking, Gone } state = State::Flying;
};

struct Piece final {
    Vec at, velocity, spin;
    Quat turn;
    Vec stretch;
    float size = 0.f, age = 0.f, roll = 0.f;
    std::uint8_t shape = 0, shade = 0;
    Matter matter = Matter::Core;
    bool sliver = false, resting = false;
    Vec Extent() const { return sliver ? Vec{stretch.x * size, stretch.y * size, size} : stretch * size; }
};

struct Wisp final {
    Vec at, start, drift, gust;
    float from = 0.f, to = 0.f, age = 0.f, life = 1.f, depth = 0.f, aspect = 1.f, roll = 0.f;
    std::uint8_t frame = 0;
    HazeTone tone = HazeTone::Wood;
    float Size() const { return from + (to - from) * (1.f - std::exp(-age / .5f)); }
    Vec Seen() const { return start * std::exp(-age / .15f) + Vec{0.f, age > .4f ? -.08f : 0.f, 0.f}; }
    float Eroded() const { const float u = age / life; return std::clamp(u * u * 1.15f, 0.f, 1.f); }
    float Shown() const { return std::clamp(age / .06f, 0.f, 1.f); }
};

struct Setup final {
    static constexpr float LeafTop = 2.098f;
    std::uint32_t seed = 0;
    bool phone = false, hardFloor = false, steel = false, woodFrame = true;
    float leafTop = LeafTop;
    std::vector<float> splitHeight, splitAcross;       // where the split runs, one entry per height
    std::array<Vec, ToneCount * Shades> tones{};       // linear colours, eight per tone
    float dentHeight = 1.08f, dentAcross = .745f;      // the pursuer's dent in a steel leaf
    float seamLow = .60f, seamHigh = .855f;            // a steel leaf's opened edge
    float throwSeconds = .12f, bounceSeconds = .18f, breakAfterLast = .10f, throwDegrees = 105.f, restDegrees = 80.f;
    // How far one gets over the floor from the middle of the doorway before furniture or a wall stands in the way, by direction:
    // the first along z, then turning towards x. 0 where nothing stands. The original lets small things pass through a table.
    static constexpr int Ways = 32;
    static constexpr float WayFrom = .9f;              // the leaf's own sweep is always free
    std::array<float, Ways> ways{};
};

// The pile of fine dust on the floor under the door: one density per 16 mm.
struct FloorDust final {
    static constexpr int Width = 128, Depth = 100;
    static constexpr float Texel = .016f, X0 = -.648f, Z0 = -.30f;
    std::vector<float> density;
    bool changed = false;

    void Land(Vec at, float size, float weight) {
        const float fx = (at.x - X0) / Texel - .5f, fz = (at.z - Z0) / Texel - .5f;
        const int x = static_cast<int>(std::floor(fx)), z = static_cast<int>(std::floor(fz));
        if (x < 0 || z < 0 || x >= Width - 1 || z >= Depth - 1) return;
        if (density.empty()) density.assign(Width * Depth, 0.f);
        const float u = fx - x, v = fz - z;
        const float m = weight * std::min(.08f, size * size / (Texel * Texel) * 900.f);
        float* cell = density.data() + z * Width + x;
        cell[0] += m * (1.f - u) * (1.f - v);
        cell[1] += m * u * (1.f - v);
        cell[Width] += m * (1.f - u) * v;
        cell[Width + 1] += m * u * v;
        changed = true;
    }
};

class Dust final {
public:
    static constexpr float Step = 1.f / 120.f;
    static constexpr float LeafHalf = .022f, LeafEnd = .995f, HingeAcross = .036f, WallHalf = .08f, OpeningEnd = .998f;
    static constexpr int GrainCap = 6144, PieceCap = 1200, WispCap = 64;
    static constexpr int PhoneGrainCap = 1536, PhonePieceCap = 400, PhoneWispCap = 24;
    static constexpr int Beats = 6;                    // the stages 0..4 and the break

    struct Count final { int grains = 0, pieces = 0, wisps = 0; };

    explicit Dust(Setup setup) : set(std::move(setup)), lift(set.leafTop - Setup::LeafTop) {
        grains.reserve(set.phone ? PhoneGrainCap : GrainCap);
        pieces.reserve(set.phone ? PhonePieceCap : PieceCap);
        wisps.reserve(set.phone ? PhoneWispCap : WispCap);
    }

    // One blow. Stage 0 only shakes the door, 1..3 split it further, 4 tears the lock out. struckBefore counts every earlier
    // blow; a blow that shows no new stage sheds only what every blow shakes loose.
    void Blow(int stage, int struckBefore, bool newStage) {
        const int beat = std::clamp(stage, 0, 4);
        HeadSift(beat, struckBefore);
        if (beat >= 1) FrameJoint(beat, struckBefore);
        if (!newStage) return;
        if (set.steel) { SteelBeat(beat); return; }
        switch (beat) {
        case 1: Split(Emitter::SplitBreath, beat, .85f, 1.15f, N(300, 75), N(24, 8), N(10, 3), N(4, 2), .5f, 1.5f, 0.f); break;
        case 2: Split(Emitter::SplitThrough, beat, .78f, 1.24f, N(700, 175), N(60, 20), N(30, 10), N(6, 3), .8f, 2.f, .15f); break;
        case 3:
            Split(Emitter::SlotOpen, beat, .62f, 1.42f, N(600, 150), N(120, 40), N(30, 10), N(8, 3), 1.f, 2.5f, .1f);
            trickles.push_back({Emitter::SlotTrickle, beat, clock, 1.f, .64f, 1.f, N(300, 75), 0});
            break;
        case 4:
            lastBlow = clock;
            Notch(beat);
            trickles.push_back({Emitter::NotchTrickle, beat, clock, 1.2f, .74f, 1.20f, N(500, 125), 0});
            break;
        default: break;
        }
    }

    // The leaf leaves its frame: the top pivot tears out of the head, and the edges shake when the leaf meets its stop.
    void Break() {
        if (broken >= 0.f) return;
        broken = clock;
        if (lastBlow < 0.f) lastBlow = clock - .10f;
        constexpr Emitter e = Emitter::PivotTear;
        constexpr int beat = 5;
        const int grit = N(500, 125), crumbs = N(40, 13), haze = N(6, 2);
        for (int i = 0; i < grit; ++i) {
            const Vec at{R(e, beat, i, 0, -.03f, .06f), R(e, beat, i, 1, 2.08f, 2.12f) + lift, R(e, beat, i, 2, 0.f, .10f)};
            const Vec v{R(e, beat, i, 3, -.1f, .25f), -R(e, beat, i, 4, .2f, 1.f), R(e, beat, i, 5, -.1f, .15f)};
            const float r = R(e, beat, i, 6);
            Shed(e, beat, i, at, v, r < .45f ? Gypsum : r < .70f ? Frame : Settled);
        }
        for (int i = 0; i < crumbs; ++i) {
            const Vec at{R(e, beat, i, 10, -.02f, .05f), R(e, beat, i, 11, 2.06f, 2.11f) + lift, R(e, beat, i, 12, 0.f, .08f)};
            const Vec v{R(e, beat, i, 13, -.2f, .5f), -R(e, beat, i, 14, .1f, .6f), R(e, beat, i, 15, -.2f, .3f)};
            Throw(e, beat, i, at, v, false, set.steel || R(e, beat, i, 16) < .5f ? Matter::Stile : Matter::Core);
        }
        for (int i = 0; i < haze; ++i)
            Breathe(e, beat, i, {R(e, beat, i, 20, -.04f, .1f), R(e, beat, i, 21, 1.95f, 2.10f) + lift, R(e, beat, i, 22, 0.f, .10f)},
                {R(e, beat, i, 23, -.05f, .15f), -R(e, beat, i, 24, .1f, .4f), 0.f}, .10f, .40f, .08f, 3.f, 1.6f, 2.5f, HazeTone::Gypsum);
        Note(beat, grit, crumbs, haze);
        shakeAt = clock + set.throwSeconds;
    }

    // leafDegrees: the drawn leaf's turn towards the burst side. leaned: 0..1, how far it has sunk into its broken pose.
    void Tick(float seconds, float leafDegrees, float leaned) {
        constexpr int Most = 24;
        int steps = 0;
        for (float left = owed + seconds; left >= Step - 1.e-6f && steps < Most; left -= Step) ++steps;
        seen0 = seen1.time < 0.f ? Seen{leafDegrees, leaned, clock} : seen1;
        seen1 = {leafDegrees, leaned, clock + steps * Step};
        owed += seconds;
        for (int i = 0; i < steps; ++i, owed -= Step) Advance(Step);
        if (steps == Most) owed = 0.f;
    }

    // For a door that was broken before the player came back: everything it shed, at rest.
    void Settle(float leafDegrees, float leaned, float limitSeconds = 14.f) {
        for (float spent = 0.f; spent < limitSeconds && !Quiet(); spent += .1f) Tick(.1f, leafDegrees, leaned);
    }

    bool Quiet() const {
        if (!grains.empty() || !wisps.empty() || shakeAt >= 0.f) return false;
        for (const auto& t : trickles) if (t.done < t.total) return false;
        return PiecesResting();
    }
    bool PiecesResting() const { return std::all_of(pieces.begin(), pieces.end(), [](const Piece& p) { return p.resting; }); }

    const std::vector<Grain>& Grains() const { return grains; }
    const std::vector<Piece>& Pieces() const { return pieces; }
    const std::vector<Wisp>& Wisps() const { return wisps; }
    const FloorDust& Floor() const { return floor; }
    void FloorDrawn() { floor.changed = false; }
    const Setup& Made() const { return set; }
    const std::array<Count, Beats>& Emitted() const { return emitted; }
    float Clock() const { return clock; }

private:
    struct Trickle final { Emitter e; int beat; float start, seconds, low, high; int total, done; };
    struct Seen final { float degrees = 0.f, leaned = 0.f, time = -1.f; };

    Setup set;
    float lift = 0.f;                                  // the leaf's top above a 2.1 m leaf's
    std::vector<Grain> grains;
    std::vector<Piece> pieces;
    std::vector<Wisp> wisps;
    std::vector<Trickle> trickles;
    std::array<Count, Beats> emitted{};
    FloorDust floor;
    float clock = 0.f, owed = 0.f, lastBlow = -1.f, broken = -1.f, shakeAt = -1.f;
    Seen seen0, seen1;
    bool posed = false;
    Quat pose, poseNext;
    float degreesNext = 0.f;

    int N(int desk, int phone) const { return set.phone ? phone : desk; }
    void Note(int beat, int g, int p, int w) { auto& c = emitted[beat]; c.grains += g; c.pieces += p; c.wisps += w; }
    float R(Emitter e, int beat, int i, int j) const {
        return GlassLookRoll(set.seed, static_cast<unsigned>(e) * 128u + j, beat, i);
    }
    float R(Emitter e, int beat, int i, int j, float a, float b) const { return a + (b - a) * R(e, beat, i, j); }

    float SplitAt(float height) const {
        const auto &h = set.splitHeight, &z = set.splitAcross;
        if (h.size() < 2 || z.size() < h.size()) return .919f;
        const float k = (height - h[0]) / (h[1] - h[0]);
        const int i = std::clamp(static_cast<int>(std::floor(k)), 0, static_cast<int>(h.size()) - 2);
        return Mix(z[i], z[i + 1], std::clamp(k - i, 0.f, 1.f));
    }

    // How fast a wooden grain of this size falls through air; gypsum falls faster, lint slower.
    static float FallSpeed(float size, Tone tone) {
        constexpr float D[] = {.00005f, .0001f, .0002f, .0003f, .0005f, .001f, .002f, .005f};
        constexpr float V[] = {.03f, .11f, .34f, .60f, 1.10f, 2.2f, 3.f, 4.f};
        float v = size < D[0] ? V[0] : V[7];
        for (int i = 1; i < 8 && size >= D[0]; ++i)
            if (size <= D[i]) { v = Mix(V[i - 1], V[i], (size - D[i - 1]) / (D[i] - D[i - 1])); break; }
        return tone == Gypsum ? v * 1.6f : tone == Settled ? v * .8f : v;
    }

    // ---- the leaf the dust meets: shut until the last blow, on the baked throw until the break, then the drawn leaf

    float ThrownTo(float sinceLast) const {
        const float u = sinceLast - set.breakAfterLast;
        if (u <= 0.f) return 0.f;
        if (u <= set.throwSeconds) return set.throwDegrees * u / set.throwSeconds;
        const float v = std::min(1.f, (u - set.throwSeconds) / set.bounceSeconds);
        return Mix(set.throwDegrees, set.restDegrees, 1.f - (1.f - v) * (1.f - v));
    }
    float Between(float a, float b, float t) const {
        const float span = seen1.time - seen0.time;
        if (span <= 1.e-6f || t >= seen1.time) return b;
        return t <= seen0.time ? a : a + (b - a) * ((t - seen0.time) / span);
    }
    float Ahead(float a, float b, float t, float h) const {
        const float span = seen1.time - seen0.time;
        return Between(a, b, t) + (span > 1.e-6f && t <= seen1.time + 1.e-4f ? (b - a) / span * h : 0.f);
    }
    float Degrees() const {
        return lastBlow < 0.f ? 0.f : broken < 0.f ? ThrownTo(clock - lastBlow) : Between(seen0.degrees, seen1.degrees, clock);
    }
    float DegreesAfter(float h) const {
        return lastBlow < 0.f ? 0.f : broken < 0.f ? ThrownTo(clock - lastBlow + h) : Ahead(seen0.degrees, seen1.degrees, clock, h);
    }

    static Vec Swing(Vec p, float degrees) {
        if (degrees <= 0.f) return p;
        const float s = std::sin(degrees * Radians), c = std::cos(degrees * Radians), along = p.z - HingeAcross;
        return {along * s + p.x * c, p.y, HingeAcross + along * c - p.x * s};
    }
    static Vec SwingWay(Vec d, float degrees) {
        if (degrees <= 0.f) return d;
        const float s = std::sin(degrees * Radians), c = std::cos(degrees * Radians);
        return {d.z * s + d.x * c, d.y, d.z * c - d.x * s};
    }
    static Vec Unswing(Vec p, float degrees) {
        if (degrees <= 0.f) return p;
        const float s = std::sin(degrees * Radians), c = std::cos(degrees * Radians), dz = p.z - HingeAcross;
        return {p.x * c - dz * s, p.y, HingeAcross + p.x * s + dz * c};
    }
    // The broken leaf leans 3 degrees about its lower pivot and sags .6 in its plane.
    static constexpr Vec Foot{0.f, .015f, HingeAcross};
    static Vec About(Vec p, Quat q) { return Foot + q * (p - Foot); }
    Vec Posed(Vec p) const { return posed ? About(p, pose) : p; }
    Vec PosedWay(Vec d) const { return posed ? pose * d : d; }
    void TakePose(float h) {
        posed = false;
        if (broken < 0.f) return;
        const float now = std::clamp(Between(seen0.leaned, seen1.leaned, clock), 0.f, 1.f);
        if (now <= 0.f) return;
        const float next = std::clamp(Ahead(seen0.leaned, seen1.leaned, clock, h), 0.f, 1.f);
        const auto Lean = [](float u) { return Quat::About({0, 0, 1}, 3.f * u * Radians) * Quat::About({1, 0, 0}, .6f * u * Radians); };
        pose = Lean(now);
        poseNext = Lean(next);
        degreesNext = DegreesAfter(h);
        posed = true;
    }

    // ---- emitters

    void HeadSift(int beat, int blow) {
        constexpr Emitter e = Emitter::HeadSift;
        const int desk = RoundEven(260.f * std::pow(.6f, static_cast<float>(std::max(0, blow))));
        const int count = N(desk, RoundEven(desk * .25f)), haze = blow == 0 ? N(3, 1) : N(2, 1);
        const float degrees = Degrees();
        for (int i = 0; i < count; ++i) {
            const float side = R(e, blow, i, 0) < .65f ? 1.f : -1.f;
            const Vec at{side * R(e, blow, i, 1, LeafHalf, LeafHalf + .01f),
                R(e, blow, i, 2, Setup::LeafTop - .002f, Setup::LeafTop + .004f) + lift, R(e, blow, i, 3, .05f, .95f)};
            const Vec v{side * R(e, blow, i, 4, .05f, .3f), R(e, blow, i, 5, -.05f, .05f), R(e, blow, i, 6, -.04f, .04f)};
            const float r = R(e, blow, i, 7);
            Shed(e, blow, i, Swing(at, degrees), v,
                r < .70f ? Settled : r < .85f ? (set.steel ? Settled : Core) : beat >= 2 ? Gypsum : Settled);
        }
        for (int i = 0; i < haze; ++i) {
            const float side = R(e, blow, i, 30) < .65f ? 1.f : -1.f;
            const Vec at{side * R(e, blow, i, 31, .03f, .08f), R(e, blow, i, 32, 1.92f, 2.06f) + lift, R(e, blow, i, 33, .1f, .9f)};
            Breathe(e, blow, i, Swing(at, degrees), {side * .06f, -.18f, 0.f}, .06f, .25f, .05f, 3.f, 1.2f, 2.2f, HazeTone::Settled);
        }
        Note(beat, count, 0, haze);
    }

    // Gypsum and settled dust out of the joint between frame and wall.
    void FrameJoint(int beat, int blow) {
        constexpr Emitter e = Emitter::FrameJoint;
        constexpr int Desk[] = {0, 40, 70, 110, 180};
        const int desk = RoundEven(Desk[beat] * (set.woodFrame ? 1.f : .6f));
        const int count = N(desk, RoundEven(desk * .25f)), haze = beat >= 3 ? 1 : 0;
        for (int i = 0; i < count; ++i) {
            const bool jamb = beat >= 3 && R(e, blow, i, 0) < .30f;
            const float side = jamb || R(e, blow, i, 7) < .70f ? 1.f : -1.f;
            const float out = side * R(e, blow, i, 1, .082f, .099f);
            const Vec at = jamb ? Vec{out, R(e, blow, i, 2, .85f, 1.15f), R(e, blow, i, 3, 1.f, 1.048f)}
                : Vec{out, R(e, blow, i, 2, 2.10f, 2.15f) + lift, R(e, blow, i, 3, .02f, .98f)};
            const Vec v{side * R(e, blow, i, 4, 0.f, .15f), R(e, blow, i, 5, -.05f, .02f),
                jamb ? R(e, blow, i, 6, -.05f, .03f) : R(e, blow, i, 6, -.03f, .03f)};
            const float r = R(e, blow, i, 8);
            Shed(e, blow, i, at, v, r < .55f ? Gypsum : r < (set.woodFrame ? .85f : 1.f) ? Settled : Frame);
        }
        for (int i = 0; i < haze; ++i)
            Breathe(e, blow, i, {R(e, blow, i, 20, .10f, .14f), R(e, blow, i, 21, 2.02f, 2.12f) + lift, R(e, blow, i, 22, .1f, .9f)},
                {.04f, -.12f, 0.f}, .06f, .22f, .04f, 3.f, 1.2f, 2.f, HazeTone::Gypsum);
        Note(beat, count, 0, haze);
    }

    Vec Fan(Emitter e, int beat, int i, float side, float slow, float fast, float coneDegrees) const {
        const float speed = R(e, beat, i, 50, slow, fast), around = R(e, beat, i, 51, 0.f, 2.f * Pi);
        const float wide = std::tan(coneDegrees * Radians) * std::sqrt(R(e, beat, i, 52));
        return Vec{side, wide * std::sin(around), wide * std::cos(around)}.Unit() * speed;
    }

    // Along the split: mostly out of the burst face, a tenth out of the face that was struck.
    void Split(Emitter e, int beat, float low, float high, int grit, int crumbs, int chips, int haze, float slow, float fast, float limp) {
        for (int i = 0; i < grit; ++i) {
            const float y = R(e, beat, i, 0, low, high), side = R(e, beat, i, 1) < .10f ? -1.f : 1.f;
            const Vec at{side * (LeafHalf + .001f), y, SplitAt(y) + R(e, beat, i, 2, -.004f, .004f)};
            const Vec v = R(e, beat, i, 3) < limp
                ? Vec{side * R(e, beat, i, 4, 0.f, .2f), R(e, beat, i, 5, -.05f, .05f), R(e, beat, i, 6, -.05f, .05f)}
                : Fan(e, beat, i, side, slow, fast, 35.f);
            const float r = R(e, beat, i, 9);
            Tone tone = r < .005f ? Glue : r < .705f ? Core : r < .905f ? Stile : Face;
            if (e == Emitter::SlotOpen && R(e, beat, i, 10) < .10f) tone = Core;
            Shed(e, beat, i, at, v, tone);
        }
        for (int i = 0; i < crumbs; ++i) {
            const float y = R(e, beat, i, 20, low, high), side = R(e, beat, i, 21) < .10f ? -1.f : 1.f;
            const float r = R(e, beat, i, 23);
            Throw(e, beat, i, {side * (LeafHalf + .002f), y, SplitAt(y) + R(e, beat, i, 22, -.004f, .006f)},
                Fan(e, beat, i + 7919, side, slow * .6f, fast * .7f, 40.f), false,
                r < .70f ? Matter::Core : r < .90f ? Matter::Stile : Matter::Face);
        }
        for (int i = 0; i < chips; ++i) {
            const float y = R(e, beat, i, 30, low, high);
            Throw(e, beat, i + 1000, {LeafHalf + .002f, y, SplitAt(y) + R(e, beat, i, 31, -.002f, .004f)},
                Fan(e, beat, i + 15013, 1.f, slow, fast * 1.1f, 30.f), true, R(e, beat, i, 32) < 1.f / 6.f ? Matter::Face : Matter::Stile);
        }
        for (int i = 0; i < haze; ++i) {
            const float y = Mix(low, high, (i + R(e, beat, i, 40)) / std::max(1, haze));
            Breathe(e, beat, i, {LeafHalf + .02f, y, SplitAt(y)},
                {R(e, beat, i, 41, .4f, 1.f), R(e, beat, i, 42, -.05f, .1f), R(e, beat, i, 43, -.15f, .15f)},
                .03f, .15f, .08f, 2.f, 1.f, 1.8f, HazeTone::Wood);
        }
        Note(beat, grit, crumbs + chips, haze);
    }

    static constexpr float NotchZ = .905f, NotchLow = .72f, NotchHigh = 1.38f;
    static Vec NotchEdge(float s) {
        constexpr float h = NotchHigh - NotchLow, w = LeafEnd - NotchZ;
        if (s < h) return {0.f, NotchLow + s, NotchZ};
        if ((s -= h) < w) return {0.f, NotchHigh, NotchZ + s};
        if ((s -= w) < h) return {0.f, NotchHigh - s, LeafEnd};
        return {0.f, NotchLow, LeafEnd - std::min(s - h, w)};
    }

    // The last blow tears the lock and the wood round it out of a wooden leaf.
    void Notch(int beat) {
        constexpr Emitter e = Emitter::NotchBurst;
        constexpr float round = 2.f * ((LeafEnd - NotchZ) + (NotchHigh - NotchLow));
        const int grit = N(1800, 450), crumbs = N(300, 100), chips = N(120, 40), haze = N(14, 6);
        for (int i = 0; i < grit; ++i) {
            Vec at = NotchEdge(R(e, beat, i, 0) * round);
            at.x = R(e, beat, i, 1, -LeafHalf, LeafHalf + .004f);
            Vec v = Fan(e, beat, i, 1.f, 1.5f, 4.f, 40.f);
            v.z += R(e, beat, i, 2, -.3f, .6f);
            const float r = R(e, beat, i, 3);
            Shed(e, beat, i, at, v, r < .55f ? Core : r < .85f ? Stile : r < .95f ? Face : Frame);
        }
        for (int i = 0; i < crumbs; ++i) {
            Vec at = NotchEdge(R(e, beat, i, 10) * round);
            at.x = R(e, beat, i, 11, -LeafHalf, LeafHalf);
            const float r = R(e, beat, i, 12);
            Throw(e, beat, i, at, Fan(e, beat, i + 7919, 1.f, .8f, 2.6f, 45.f), false,
                r < .60f ? Matter::Core : r < .90f ? Matter::Stile : Matter::Face);
        }
        for (int i = 0; i < chips; ++i) {
            Vec at = NotchEdge(R(e, beat, i, 20) * round);
            at.x = R(e, beat, i, 21, 0.f, LeafHalf + .002f);
            Throw(e, beat, i + 1000, at, Fan(e, beat, i + 15013, 1.f, 1.5f, 4.2f, 35.f), true,
                R(e, beat, i, 22) < 1.f / 6.f ? Matter::Face : Matter::Stile);
        }
        for (int i = 0; i < haze; ++i) {
            const float y = Mix(NotchLow, NotchHigh, (i + R(e, beat, i, 30)) / haze);
            Breathe(e, beat, i, {R(e, beat, i, 31, .02f, .07f), y, R(e, beat, i, 32, .90f, 1.f)},
                {R(e, beat, i, 33, .6f, 1.4f), R(e, beat, i, 34, -.05f, .15f), R(e, beat, i, 35, -.1f, .3f)},
                .08f, .35f, .12f, 1.6f, 1.6f, 2.6f, HazeTone::Wood);
        }
        Note(beat, grit, crumbs + chips, haze);
    }

    // The leaf meets its stop: the dust on its top and its free edge jumps off.
    void EdgeShake() {
        constexpr Emitter e = Emitter::EdgeShake;
        constexpr int beat = 6;
        const float degrees = Degrees();
        const int count = N(300, 75), haze = N(2, 1);
        for (int i = 0; i < count; ++i) {
            const bool top = R(e, beat, i, 0) < .5f;
            const float x = R(e, beat, i, 1, -LeafHalf, LeafHalf);
            const Vec at = top ? Vec{x, Setup::LeafTop + lift, R(e, beat, i, 2, .05f, .95f)}
                : Vec{x, R(e, beat, i, 3, .2f, 2.f + lift), LeafEnd};
            const Vec v{R(e, beat, i, 4, -.5f, .5f), R(e, beat, i, 5, -.1f, .2f), top ? 0.f : R(e, beat, i, 6, .1f, .5f)};
            const float r = R(e, beat, i, 7);
            Shed(e, beat, i, Swing(Posed(at), degrees), SwingWay(PosedWay(v), degrees), r < .70f ? Settled : r < .85f ? Core : Gypsum);
        }
        for (int i = 0; i < haze; ++i)
            Breathe(e, beat, i, Swing(Posed({.04f, R(e, beat, i, 10, 1.4f, 2.f) + lift, .9f}), degrees), {},
                .1f, .3f, .05f, 2.f, 1.2f, 2.f, HazeTone::Settled);
        Note(5, count, 0, haze);
    }

    // A hollow steel leaf has no wood to lose: paint flakes, then paper from its core, then gypsum behind the strike.
    void SteelBeat(int beat) {
        switch (beat) {
        case 1: Flakes(beat, N(40, 13), N(200, 50), .60f, N(2, 1)); break;
        case 2: Flakes(beat, N(80, 27), N(300, 75), .45f, N(2, 1)); break;
        case 3:
            Flakes(beat, N(40, 13), N(120, 30), .30f, 0);
            Seam(beat, N(60, 20), N(200, 50), N(3, 1));
            break;
        case 4:
            lastBlow = clock;
            Flakes(beat, N(40, 13), N(100, 25), .20f, 0);
            Anchors(beat, N(60, 20), N(800, 200), N(6, 3));
            break;
        default: break;
        }
    }

    void Flakes(int beat, int flakes, int grit, float struckShare, int haze) {
        constexpr Emitter e = Emitter::SteelFlakes;
        for (int i = 0; i < flakes + grit; ++i) {
            const bool struck = R(e, beat, i, 0) < struckShare;
            const Vec at = struck ? Vec{-(LeafHalf + .0015f), set.dentHeight + R(e, beat, i, 1, -.07f, .07f),
                    set.dentAcross + R(e, beat, i, 2, -.07f, .07f)}
                : Vec{LeafHalf + .0015f, R(e, beat, i, 1, .85f, 1.15f), R(e, beat, i, 2, .93f, .99f)};
            const Vec v = struck ? Vec{-R(e, beat, i, 3, .08f, .45f), R(e, beat, i, 4, -.10f, .20f), R(e, beat, i, 5, -.15f, .15f)}
                : Vec{R(e, beat, i, 3, .10f, .60f), R(e, beat, i, 4, -.10f, .30f), R(e, beat, i, 5, -.20f, .20f)};
            if (i >= flakes) Shed(e, beat, i, at, v, R(e, beat, i, 9) < .70f ? Face : Settled);
            else if (Piece* flake = Throw(e, beat, i, at, v, false, Matter::Face)) {
                flake->size = R(e, beat, i, 6, .001f, .006f);
                flake->stretch = {R(e, beat, i, 7, 1.f, 1.4f), .07f, R(e, beat, i, 8, .6f, 1.f)};
            }
        }
        for (int i = 0; i < haze; ++i) {
            const bool struck = i % 2 == 0 && struckShare > .4f;
            const Vec at = struck ? Vec{-(LeafHalf + .03f), set.dentHeight, set.dentAcross}
                : Vec{LeafHalf + .03f, R(e, beat, i, 40, .9f, 1.1f), .96f};
            Breathe(e, beat, i, at, {struck ? -.25f : .25f, -.05f, 0.f}, .04f, .14f, .05f, 2.f, .9f, 1.5f, HazeTone::Settled);
        }
        Note(beat, grit, flakes, haze);
    }

    void Seam(int beat, int bits, int grit, int haze) {
        constexpr Emitter e = Emitter::SteelSeam;
        for (int i = 0; i < bits + grit; ++i) {
            const Vec at{R(e, beat, i, 0, 0.f, .02f), R(e, beat, i, 1, set.seamLow, set.seamHigh), R(e, beat, i, 2, .985f, .996f)};
            const Vec v{R(e, beat, i, 3, .10f, .55f), R(e, beat, i, 4, -.20f, .20f), R(e, beat, i, 5, 0.f, .30f)};
            if (i >= bits) Shed(e, beat, i, at, v, R(e, beat, i, 9) < .70f ? Core : Face);
            else if (Piece* paper = Throw(e, beat, i, at, v, false, Matter::Core)) {
                paper->size = R(e, beat, i, 6, .001f, .004f);
                paper->stretch = {R(e, beat, i, 7, 1.f, 1.6f), .10f, R(e, beat, i, 8, .4f, .8f)};
            }
        }
        for (int i = 0; i < haze; ++i)
            Breathe(e, beat, i, {.03f, Mix(set.seamLow, set.seamHigh, (i + R(e, beat, i, 40)) / std::max(1, haze)), .99f},
                {R(e, beat, i, 41, .3f, .7f), -.02f, R(e, beat, i, 42, 0.f, .2f)}, .03f, .12f, .06f, 2.f, 1.f, 1.6f, HazeTone::Wood);
        Note(beat, grit, bits, haze);
    }

    void Anchors(int beat, int crumbs, int grit, int haze) {
        constexpr Emitter e = Emitter::SteelAnchors;
        for (int i = 0; i < crumbs + grit; ++i) {
            const Vec at{R(e, beat, i, 0, 0.f, .06f), R(e, beat, i, 1, .85f, 1.10f), R(e, beat, i, 2, .995f, 1.f)};
            Vec v = Fan(e, beat, i, 1.f, .5f, 2.f, 40.f);
            v.z -= R(e, beat, i, 3, 0.f, .6f);
            const float r = R(e, beat, i, 4);
            if (i < crumbs) Throw(e, beat, i, at, v, false, Matter::Stile);
            else Shed(e, beat, i, at, v, r < .60f ? Gypsum : r < .85f ? Face : Settled);
        }
        for (int i = 0; i < haze; ++i)
            Breathe(e, beat, i, {R(e, beat, i, 31, .02f, .06f), Mix(.82f, 1.14f, (i + R(e, beat, i, 30)) / std::max(1, haze)),
                    R(e, beat, i, 32, .95f, 1.f)},
                {R(e, beat, i, 33, .5f, 1.1f), R(e, beat, i, 34, -.05f, .1f), R(e, beat, i, 35, -.2f, .1f)},
                .06f, .28f, .10f, 1.6f, 1.4f, 2.4f, HazeTone::Gypsum);
        Note(beat, grit, crumbs, haze);
    }

    // The crumbled core pours out of the slot, then out of the notch, quickly at first.
    void Pour(Trickle& t) {
        constexpr float Tau = .35f;
        const float share = (1.f - std::exp(-std::min(clock - t.start, t.seconds) / Tau)) / (1.f - std::exp(-t.seconds / Tau));
        const int want = std::min(t.total, static_cast<int>(std::floor(t.total * share + 1.e-4f)));
        const float degrees = Degrees();
        const bool notch = t.e == Emitter::NotchTrickle;
        for (int i = t.done; i < want; ++i) {
            const float y = R(t.e, t.beat, i, 0, t.low, t.high);
            const float z = notch ? R(t.e, t.beat, i, 1, .885f, .905f) : SplitAt(y) + R(t.e, t.beat, i, 1, -.004f, .004f);
            const float x = notch ? R(t.e, t.beat, i, 2, -.015f, .02f) : R(t.e, t.beat, i, 2, .008f, LeafHalf + .002f);
            const Vec v{R(t.e, t.beat, i, 3, 0.f, .12f), R(t.e, t.beat, i, 4, -.08f, 0.f), R(t.e, t.beat, i, 5, -.03f, .03f)};
            Shed(t.e, t.beat, i, Swing(Posed({x, y, z}), degrees), SwingWay(PosedWay(v), degrees),
                R(t.e, t.beat, i, 6) < (notch ? .85f : .80f) ? Core : Stile);
        }
        emitted[t.beat].grains += std::max(0, want - t.done);
        t.done = std::max(t.done, want);
    }

    // Mathf.RoundToInt: ties go to the even number.
    static int RoundEven(float x) { return static_cast<int>(std::nearbyint(x)); }

    // ---- one more grain, solid piece or wisp

    void Shed(Emitter e, int beat, int i, Vec at, Vec velocity, Tone tone) {
        // 45 % fine dust of .1 to .3 mm, the rest grit of .3 to 2 mm
        const float u = R(e, beat, i, 61);
        const float size = R(e, beat, i, 60) < .45f ? .0001f * std::pow(3.f, u) : .0003f * std::pow(2.f / .3f, u);
        Grain g;
        g.at = at;
        g.velocity = velocity;
        g.size = size;
        g.fall = FallSpeed(size, tone);
        const float shade = (1.f + (R(e, beat, i, 63) - .5f) * .24f) * (size <= .0005f ? 1.15f : 1.f);
        g.colour = set.tones[tone * Shades + std::clamp(static_cast<int>(R(e, beat, i, 62) * 8.f), 0, 7)] * shade;
        g.roll = R(e, beat, i, 64);
        g.sway = size >= .001f ? R(e, beat, i, 65, .05f, .15f) : 0.f;
        g.swayRate = R(e, beat, i, 66, 3.f, 6.f);
        g.swayPhase = R(e, beat, i, 67, 0.f, 6.283f);
        if (static_cast<int>(grains.size()) < (set.phone ? PhoneGrainCap : GrainCap)) { grains.push_back(g); return; }
        const auto Worth = [](const Grain& old) { return old.size * 1.e4f - old.age * .1f; };
        *std::min_element(grains.begin(), grains.end(), [&](const Grain& a, const Grain& b) { return Worth(a) < Worth(b); }) = g;
    }

    Piece* Throw(Emitter e, int beat, int i, Vec at, Vec velocity, bool sliver, Matter matter) {
        if (static_cast<int>(pieces.size()) >= (set.phone ? PhonePieceCap : PieceCap)) return nullptr;
        Piece p;
        p.at = at;
        p.velocity = velocity;
        p.sliver = sliver;
        p.matter = matter;
        p.spin = {R(e, beat, i, 70, -25.f, 25.f), R(e, beat, i, 71, -25.f, 25.f), R(e, beat, i, 72, -25.f, 25.f)};
        p.turn = Quat::Euler(R(e, beat, i, 73, 0.f, 360.f), R(e, beat, i, 74, 0.f, 360.f), R(e, beat, i, 75, 0.f, 360.f));
        p.shape = static_cast<std::uint8_t>(std::clamp(static_cast<int>(R(e, beat, i, 76) * 8.f), 0, 7));
        p.roll = R(e, beat, i, 77);
        p.shade = static_cast<std::uint8_t>(std::clamp(static_cast<int>(R(e, beat, i, 78) * 8.f), 0, 7));
        if (sliver) {
            const float width = R(e, beat, i, 80, .0025f, .006f);
            p.size = R(e, beat, i, 79, .006f, .05f);
            p.stretch = {width / p.size, std::max(.0008f, width * .3f) / p.size, 1.f};
            // A sliver leaves along the grain of the wood, which stands upright in a door.
            p.turn = Quat::Look({R(e, beat, i, 84, -.3f, .3f), 1.f, R(e, beat, i, 85, -.3f, .3f)}, {1.f, 0.f, 0.f});
            p.spin = p.spin * .6f;
        } else {
            p.size = R(e, beat, i, 79, .002f, .006f);
            p.stretch = R(e, beat, i, 80) < .4f ? Vec{1.25f, .2f, .5f}
                : Vec{R(e, beat, i, 81, .7f, 1.1f), R(e, beat, i, 82, .6f, 1.f), R(e, beat, i, 83, .7f, 1.1f)};
        }
        pieces.push_back(p);
        return &pieces.back();
    }

    void Breathe(Emitter e, int beat, int i, Vec at, Vec velocity, float from, float to, float depth, float aspect,
        float shortest, float longest, HazeTone tone) {
        if (static_cast<int>(wisps.size()) >= (set.phone ? PhoneWispCap : WispCap)) return;
        Wisp w;
        w.life = R(e, beat, i, 90, shortest, longest);
        // The air is clear again three seconds after the break.
        if (broken >= 0.f) w.life = std::min(w.life, broken + 3.f - clock - .01f);
        else if (lastBlow >= 0.f) w.life = std::min(w.life, lastBlow + .10f + 3.f - clock - .01f);
        if (w.life <= .05f) return;
        w.at = at;
        w.start = velocity;
        w.from = from;
        w.to = to;
        w.depth = depth;
        w.aspect = aspect;
        w.tone = tone;
        w.frame = static_cast<std::uint8_t>(std::clamp(static_cast<int>(R(e, beat, i, 91) * 8.f), 0, 7));
        w.roll = R(e, beat, i, 92, -.6f, .6f);
        w.drift = Vec{R(e, beat, i, 93, -1.f, 1.f), R(e, beat, i, 94, -.5f, .5f), R(e, beat, i, 95, -1.f, 1.f)} * .05f;
        wisps.push_back(w);
    }

    // ---- motion

    void Advance(float h) {
        clock += h;
        TakePose(h);
        if (shakeAt >= 0.f && clock >= shakeAt) { shakeAt = -1.f; EdgeShake(); }
        for (auto& t : trickles) if (t.done < t.total) Pour(t);
        const float degrees = Degrees();
        const float omega = lastBlow >= 0.f ? (DegreesAfter(h) - degrees) / h * Radians : 0.f;
        const float gust = broken >= 0.f && clock - broken < .85f ? std::exp(-std::max(0.f, clock - broken - .25f) / .2f) : 0.f;
        MoveGrains(h, degrees, omega, gust);
        MovePieces(h, degrees, omega);
        MoveWisps(h, degrees, omega, gust);
    }

    static float Side(float x) { return x < 0.f ? -1.f : 1.f; }
    bool InWall(Vec p) const { return std::abs(p.x) < WallHalf && (p.z < 0.f || p.z > OpeningEnd) && p.y < 2.2f + lift; }

    void MeetLeaf(Vec& p, Vec& v, Vec before, float degrees, float omega, float radius) const {
        const float reach = LeafHalf + radius, top = 2.1f + lift;
        if (lastBlow < 0.f || degrees <= .01f) {
            if (p.y < 0.f || p.y > top || p.z < 0.f || p.z > LeafEnd || std::abs(p.x) >= reach) return;
            if (!set.steel && lastBlow >= 0.f && p.z > .90f && p.y > .70f && p.y < 1.40f) return;
            const float side = Side(before.x);
            p.x = side * reach;
            if (v.x * side < 0.f) v.x = -v.x * .2f;
            return;
        }
        const Quat back = pose.Back();
        const auto Shut = [&](Vec q) { q = Unswing(q, degrees); return posed ? About(q, back) : q; };
        Vec l = Shut(p);
        if (l.z < HingeAcross || l.z > LeafEnd || l.y < 0.f || l.y > top) return;
        if (!set.steel && l.z > NotchZ && l.y > NotchLow && l.y < NotchHigh) return;
        const float side = Side(Shut(before).x);
        if (std::abs(l.x) >= reach && Side(l.x) == side) return;
        l.x = side * reach;
        p = Swing(Posed(l), degrees);
        const Vec n = SwingWay(PosedWay({1.f, 0.f, 0.f}), degrees);
        // The grain takes the speed of the face that caught it.
        const Vec face = posed ? (Swing(About(l, poseNext), degreesNext) - p) * (1.f / Step) : n * (omega * (l.z - HingeAcross));
        const float into = Dot(v - face, n);
        if (into * side < 0.f) v -= n * into;
    }

    // Furniture in the way: it stops there and falls down in front of it.
    void MeetFurniture(Vec& p, Vec& v) const {
        const float along = p.z - .5f, square = p.x * p.x + along * along;
        if (square < Setup::WayFrom * Setup::WayFrom) return;
        const float turn = std::atan2(p.x, along) / (2.f * Pi) * Setup::Ways;
        const float end = set.ways[(static_cast<int>(std::floor(turn + .5f)) + Setup::Ways) % Setup::Ways];
        if (end <= 0.f || square <= end * end) return;
        const float share = end / std::sqrt(square);
        const Vec out = Vec{p.x, 0.f, along}.Unit();
        p.x *= share;
        p.z = .5f + along * share;
        const float into = Dot(v, out);
        if (into > 0.f) v -= out * (into * 1.2f);
    }

    // Air pushed ahead of the thrown leaf.
    static void Push(Vec& v, Vec p, float degrees, float omega, float gust, float h) {
        if (p.x <= 0.f || degrees <= 0.f) return;
        const float r = std::hypot(p.x, p.z - HingeAcross), at = std::atan2(p.x, p.z - HingeAcross) / Radians;
        if (r > 1.f || at < 0.f || at > degrees + 8.f) return;
        const Vec n{std::cos(degrees * Radians), 0.f, -std::sin(degrees * Radians)};
        const float want = .25f * std::abs(omega) * r * gust, along = Dot(v, n);
        if (along < want) v += n * ((want - along) * std::min(1.f, h / .03f));
    }

    void MoveGrains(float h, float degrees, float omega, float gust) {
        using State = Grain::State;
        for (std::size_t i = grains.size(); i-- > 0;) {
            Grain& g = grains[i];
            g.age += h;
            if (g.state == State::Sinking) {
                if ((g.fading += h) >= .15f) g.state = State::Gone;
            } else if (g.state == State::Resting) {
                if ((g.rested += h) >= 2.f) { floor.Land(g.at, g.size, 1.f); g.state = State::Gone; }
            } else {
                const Vec before = g.at;
                const float drag = 9.81f / (g.fall * g.fall) * g.velocity.Length() * h;
                g.velocity = g.velocity + Vec{0.f, -9.81f * h, 0.f} - g.velocity * drag;
                if (g.sway > 0.f) {
                    const float s = g.sway * std::sin(g.age * g.swayRate * 6.283f + g.swayPhase) * h * .7f;
                    g.at.x += s;
                    g.at.z += s * std::cos(g.swayPhase);
                }
                if (gust > 0.f && g.size < .0005f) Push(g.velocity, g.at, degrees, omega, gust, h);
                g.at += g.velocity * h;
                if (InWall(g.at)) { g.at.x = Side(before.x) * WallHalf; g.velocity.x *= -.25f; }
                MeetLeaf(g.at, g.velocity, before, degrees, omega, g.size * .5f);
                MeetFurniture(g.at, g.velocity);
                if (g.at.y <= 0.f) {
                    g.at.y = 0.f;
                    // Fine dust sinks into a carpet at once; everything else bounces, rests and then joins the film.
                    if (!set.hardFloor && g.size < .001f) { g.state = State::Sinking; floor.Land(g.at, g.size, 1.f); }
                    else if (g.velocity.y < -.3f) g.velocity = {g.velocity.x * .4f, g.velocity.y * -.25f, g.velocity.z * .4f};
                    else { g.state = State::Resting; g.velocity = {}; g.rested = 0.f; }
                }
                if (g.age > 7.f) { floor.Land(g.at, g.size, .5f); g.state = State::Gone; }
            }
            if (g.state == State::Gone) { g = grains.back(); grains.pop_back(); }
        }
    }

    void MovePieces(float h, float degrees, float omega) {
        const float bounce = set.hardFloor ? .25f : .15f, slide = set.hardFloor ? .4f : .25f;
        for (Piece& p : pieces) {
            if (p.resting) continue;
            p.age += h;
            const Vec before = p.at;
            const bool flat = p.stretch.y < .3f;
            const float fall = p.sliver ? 3.f : flat ? 2.5f : 4.f;
            const float drag = 9.81f / (fall * fall) * p.velocity.Length() * h;
            p.velocity = p.velocity + Vec{0.f, -9.81f * h, 0.f} - p.velocity * drag;
            if (flat || p.sliver) p.velocity.x += .3f * h * std::sin(p.age * 4.5f * 6.283f + p.roll * 6.283f);
            p.at += p.velocity * h;
            if (InWall(p.at)) { p.at.x = Side(before.x) * WallHalf; p.velocity.x *= -.3f; }
            MeetLeaf(p.at, p.velocity, before, degrees, omega, p.size * .3f);
            MeetFurniture(p.at, p.velocity);
            p.turn = p.turn.Spun(p.spin, h);
            const float clear = p.size * (p.sliver ? std::max(p.stretch.x, p.stretch.y) * .5f : .3f);
            if (p.at.y >= clear) continue;
            p.at.y = clear;
            p.velocity = {p.velocity.x * slide, p.velocity.y * -bounce, p.velocity.z * slide};
            p.spin = p.spin * .35f;
            if (Dot(p.velocity, p.velocity) >= .0025f) continue;
            // It comes to lie on its broad side and keeps its heading.
            p.resting = true;
            p.velocity = p.spin = {};
            const Vec heading = p.turn * Vec{0.f, 0.f, 1.f};
            const bool upright = heading.x * heading.x + heading.z * heading.z < 1.e-4f;
            p.turn = Quat::About({0.f, 1.f, 0.f}, upright ? 0.f : std::atan2(heading.x, heading.z));
            p.at.y = p.size * p.stretch.y * .5f;
        }
    }

    void MoveWisps(float h, float degrees, float omega, float gust) {
        for (std::size_t i = wisps.size(); i-- > 0;) {
            Wisp& w = wisps[i];
            if ((w.age += h) >= w.life) { w = wisps.back(); wisps.pop_back(); continue; }
            if (gust > 0.f) Push(w.gust, w.at, degrees, omega, gust, h);
            w.gust = w.gust * std::exp(-h / .2f);
            const float sink = w.age > .4f ? -.08f * std::min(1.f, (w.age - .4f) / .4f) : 0.f;
            const Vec curl = Vec{std::sin(w.age * 1.7f + w.roll * 5.f), 0.f, std::cos(w.age * 1.3f + w.roll * 7.f)} * .05f;
            w.at += (w.start * std::exp(-w.age / .15f) + Vec{0.f, sink, 0.f} + curl + w.drift + w.gust) * h;
            w.at.y = std::max(w.at.y, .05f);
        }
    }
};

}  // namespace frontrooms::migration::door_dust
