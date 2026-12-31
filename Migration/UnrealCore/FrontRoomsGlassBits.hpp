#pragma once

#include "FrontRoomsGlassDebris.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// The small glass of a struck window, after the original's FrontRoomsGlassVfx: chips off the new cracks, the crushed core
// falling out, powder at the crater, glitter on the sill and at the foot of the wall, and the crumbs every shard sheds as it
// lets go. Counts, sizes, speeds, keyed random numbers and the 1/120 s steps are the original's; a phone sheds fewer.
// Frame: the opening, x along the pane, y up from the floor, z through it. Metres and seconds. Slab points are measured from
// the middle of the pane. Nothing here is heard, seen by the pursuer or collided with.
namespace frontrooms::migration::glass_bits {

using Vec = GlassMotionVector;
using Quat = GlassMotionTurn;

struct SlabPoint final { float x = 0.f, y = 0.f; };
enum class Kind : std::uint8_t { Chip, Crumb, Powder, Glitter };

struct Bit final {
    Vec at, velocity, spin;
    Quat turn;
    float size = 0.f, age = 0.f;
    std::uint8_t shape = 0;
    Kind kind = Kind::Crumb;
    bool resting = false, onFloor = false;
};

struct Budget final {
    int crackPowder = 16, crushed = 12, sill = 10, puff = 30, shed = 150, backward = 50, teeth = 20;
    static constexpr Budget For(bool phone) { return phone ? Budget{6, 4, 4, 10, 21, 24, 5} : Budget{}; }
};

class Bits final {
public:
    static constexpr float Step = 1.f / 120.f;
    static constexpr float SlabCentre = 1.175f, WallHalf = .08f, Sill = .35f, OpeningHalf = .70f, OpeningTop = 2.f;
    static constexpr float SillNoseZ = .113f, SillNoseX = .80f;     // the frame's own sill reaches past the wall
    static constexpr int Shapes = 8, Cap = 2048;

    Bits(std::uint32_t windowSeed, int strikeSide, bool phone)
        : budget(Budget::For(phone)), seed(windowSeed), away(strikeSide > 0 ? 1.f : -1.f) {}

    void FirstCrack(std::span<const SlabPoint> chips, SlabPoint impact, float crater) {
        Chips(chips, 1);
        Powder(impact, crater, budget.crackPowder, 1, .45f);
    }

    // crushed: the middles of the pieces of the crushed core.
    void SecondCrack(std::span<const SlabPoint> chips, std::span<const SlabPoint> crushed) {
        Chips(chips, 2);
        const int each = std::clamp(budget.crushed / 4, 1, 3);
        int out = 0;
        for (const SlabPoint core : crushed) {
            for (int j = 0; j < each && out < budget.crushed; ++j, ++out) {
                const int k = 2000 + out;
                const float side = R(111, k, 0) < .55f ? away : -away;
                Add(Kind::Crumb, {core.x + (R(111, k, 1) - .5f) * .006f, core.y + SlabCentre + (R(111, k, 2) - .5f) * .006f, side * .002f},
                    {(R(112, k, 0) - .5f) * .2f, -.05f, side * Mix(.05f, .35f, R(112, k, 1))}, Size(Kind::Crumb, R(113, k, 0)), k);
            }
        }
        for (int i = 0; i < budget.sill; ++i) {
            const int k = 2500 + i;
            const float side = i % 2 == 0 ? -away : away;
            Add(Kind::Glitter, {Mix(-.62f, .62f, R(114, k, 0)), Mix(.372f, .40f, R(114, k, 1)), side * Mix(.004f, .012f, R(114, k, 2))},
                {(R(115, k, 0) - .5f) * .05f, -.1f, side * Mix(0.f, .06f, R(115, k, 1))}, Size(Kind::Glitter, R(116, k, 0)), k);
        }
    }

    // The pane is gone: powder at the crater, fine bits that fall back to the breaker's side, crumbs off the teeth in the frame.
    void Shatter(SlabPoint impact, float crater, std::span<const SlabPoint> teeth) {
        paneStands = false;
        Powder(impact, crater, budget.puff, 3, .7f);
        for (int i = 0; i < budget.backward; ++i) {
            const int k = 3000 + i;
            Add(Kind::Glitter, {Mix(-.62f, .62f, R(121, k, 0)), Mix(.45f, 1.6f, R(121, k, 1)), -away * .004f},
                {(R(122, k, 0) - .5f) * .3f, Mix(-.05f, .35f, R(122, k, 1)), -away * Mix(.18f, .65f, R(122, k, 2))},
                Size(Kind::Glitter, R(123, k, 0)), k);
        }
        Teeth(teeth, 8);
    }

    // Climbing through snaps the lowest teeth.
    void SnapTeeth(std::span<const SlabPoint> teeth) { Teeth(teeth, 9); }

    // What shard number `index` of `count` sheds from one point of its outline as it lets go.
    void Shed(std::span<const SlabPoint> outline, Vec velocity, int id, int index, int count) {
        if (count <= 0 || outline.empty()) return;
        const int crumbs = budget.shed / count + (index < budget.shed % count ? 1 : 0);
        const SlabPoint from = outline[static_cast<std::size_t>(R(157, id, 0) * outline.size()) % outline.size()];
        for (int i = 0; i < crumbs; ++i) {
            const int k = 4000 + id * 4 + i;
            const Vec jitter = Vec{R(131, k, 0) - .5f, R(131, k, 1) - .5f, R(131, k, 2) - .5f} * .6f;
            Add(Kind::Crumb, {from.x, from.y + SlabCentre, away * .004f}, velocity * Mix(.5f, 1.1f, R(132, k, 0)) + jitter,
                Size(Kind::Crumb, R(133, k, 0)), k);
        }
    }

    bool Tick(float seconds) {
        bool moved = false;
        int steps = 0;
        for (owed += seconds; owed >= Step - 1.e-6f && steps < 8; owed -= Step, ++steps)
            for (Bit& bit : bits) if (!bit.resting) { Move(bit); moved = true; }
        if (steps == 8) owed = 0.f;
        return moved;
    }

    void Settle(float limitSeconds = 6.f) {
        for (float spent = 0.f; spent < limitSeconds && Tick(.05f); spent += .05f) {}
        for (Bit& bit : bits) bit.resting = true;
    }

    bool Quiet() const { return std::all_of(bits.begin(), bits.end(), [](const Bit& bit) { return bit.resting; }); }
    const std::vector<Bit>& All() const { return bits; }
    float Away() const { return away; }

private:
    Budget budget;
    std::uint32_t seed;
    float away, owed = 0.f;
    bool paneStands = true;
    std::vector<Bit> bits;

    static float Mix(float a, float b, float t) { return a + (b - a) * t; }
    static float Sign(float x) { return x < 0.f ? -1.f : 1.f; }
    float R(unsigned salt, int a, int b) const { return GlassLookRoll(seed, salt, a, b); }

    static float Size(Kind kind, float u) {
        switch (kind) {
        case Kind::Chip: return Mix(.003f, .007f, u);
        case Kind::Crumb: return Mix(.002f, .005f, u);
        case Kind::Powder: return Mix(.0006f, .0015f, u);
        default: return Mix(.001f, .0025f, u);
        }
    }

    void Chips(std::span<const SlabPoint> points, int stage) {
        for (std::size_t i = 0; i < points.size(); ++i) {
            const int k = stage * 1000 + static_cast<int>(i);
            Add(Kind::Chip, {points[i].x, points[i].y + SlabCentre, -away * .0035f},
                {(R(91, k, 1) - .5f) * .5f, Mix(-.1f, .35f, R(91, k, 2)), -away * Mix(.25f, .9f, R(91, k, 0))},
                Size(Kind::Chip, R(92, k, 0)), k);
        }
    }

    void Powder(SlabPoint impact, float crater, int count, int salt, float speed) {
        const float wide = std::max(.004f, crater);
        for (int i = 0; i < count; ++i) {
            const int k = salt * 1000 + i;
            const float a = R(101, k, 0) * 6.2831853f, r = wide * std::sqrt(R(101, k, 1));
            const float side = R(101, k, 2) < .8f ? -away : away;
            Add(Kind::Powder, {impact.x + std::cos(a) * r, impact.y + SlabCentre + std::sin(a) * r, side * .0035f},
                Vec{std::cos(a) * .6f, std::sin(a) * .6f + .15f, side}.Unit() * (speed * Mix(.3f, 1.f, R(102, k, 0))),
                Size(Kind::Powder, R(103, k, 0)), k);
        }
    }

    void Teeth(std::span<const SlabPoint> points, int salt) {
        if (points.empty()) return;
        for (int i = 0; i < budget.teeth; ++i) {
            const int k = salt * 1000 + i;
            const SlabPoint from = points[static_cast<std::size_t>(R(141, k, 0) * points.size()) % points.size()];
            const float side = R(141, k, 1) < .5f ? 1.f : -1.f;
            Add(R(143, k, 0) < .5f ? Kind::Crumb : Kind::Glitter, {from.x, from.y + SlabCentre, side * .004f},
                {(R(142, k, 0) - .5f) * .2f, Mix(-.2f, .1f, R(142, k, 1)), side * Mix(.02f, .25f, R(142, k, 2))},
                Size(Kind::Crumb, R(143, k, 1)), k);
        }
    }

    void Add(Kind kind, Vec at, Vec velocity, float size, int key) {
        if (static_cast<int>(bits.size()) >= Cap) return;
        Bit bit;
        bit.at = at;
        bit.velocity = velocity;
        bit.spin = Vec{R(81, key, 0) - .5f, R(81, key, 1) - .5f, R(81, key, 2) - .5f}.Unit()
            * (Mix(6.f, 30.f, R(82, key, 0)) * (kind == Kind::Powder ? .3f : 1.f));
        bit.turn = Quat::Euler(R(83, key, 0) * 360.f, R(83, key, 1) * 360.f, R(83, key, 2) * 360.f);
        bit.size = size;
        bit.shape = static_cast<std::uint8_t>(kind == Kind::Powder ? 4 + key % 4 : key % Shapes);
        bit.kind = kind;
        bits.push_back(bit);
    }

    void Move(Bit& bit) const {
        const bool powder = bit.kind == Kind::Powder;
        const float drag = powder ? 3.5f : bit.kind == Kind::Glitter ? 1.2f : .4f;
        bit.age += Step;
        bit.velocity.y -= 9.81f * Step * (powder ? .5f : 1.f);
        bit.velocity = bit.velocity * (1.f / (1.f + drag * Step));
        const Vec before = bit.at;
        Vec& p = bit.at;
        p += bit.velocity * Step;
        bit.turn = bit.turn.Spun(bit.spin, Step);
        bit.spin = bit.spin * (1.f / (1.f + 2.f * Step));
        const float half = bit.size * .25f;
        const bool inOpening = std::abs(p.x) < OpeningHalf && p.y > Sill && p.y < OpeningTop;
        if (paneStands && inOpening && before.z != 0.f && Sign(before.z) != Sign(p.z)) {
            p.z = Sign(before.z) * .0031f;
            bit.velocity.z *= -.2f;
        }
        const bool ontoSill = before.y >= Sill + half - 1.e-4f && p.y < Sill + half;
        if (std::abs(p.z) >= WallHalf && std::abs(p.z) < SillNoseZ + half && std::abs(p.x) < SillNoseX && ontoSill) {
            p.y = Sill + half;
            Land(bit, false);
            return;
        }
        if (std::abs(p.z) < WallHalf + half && !inOpening) {
            if (std::abs(p.x) < OpeningHalf && ontoSill) {
                p.y = Sill + half;
                Land(bit, false);
                return;
            }
            p.z = (std::abs(before.z) >= WallHalf ? Sign(before.z) : Sign(p.z)) * (WallHalf + half);
            bit.velocity = {bit.velocity.x * .7f, bit.velocity.y * .7f, bit.velocity.z * -.25f};
        }
        if (p.y < half) {
            p.y = half;
            Land(bit, true);
        }
    }

    // One small hop, then it lies flat and keeps its heading.
    static void Land(Bit& bit, bool floor) {
        if (std::abs(bit.velocity.y) > .35f && bit.kind != Kind::Powder) {
            bit.velocity = {bit.velocity.x * .35f, bit.velocity.y * -.18f, bit.velocity.z * .35f};
            bit.spin = bit.spin * .5f;
            return;
        }
        bit.velocity = bit.spin = {};
        bit.resting = true;
        bit.onFloor = floor;
        const Vec heading = bit.turn * Vec{0.f, 0.f, 1.f};
        bit.turn = Quat::About({0.f, 1.f, 0.f}, std::atan2(heading.x, heading.z)) * Quat::About({1.f, 0.f, 0.f}, 1.5707963f);
    }
};

}  // namespace frontrooms::migration::glass_bits
