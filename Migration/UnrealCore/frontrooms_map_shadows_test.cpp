#include "FrontRoomsMapShadows.hpp"

#include <array>
#include <cassert>
#include <cmath>

using frontrooms::migration::map_shadows::Picker;
using frontrooms::migration::map_shadows::Sample;
using frontrooms::migration::map_shadows::Settings;
using frontrooms::migration::map_shadows::SplitIntensity;

int main() {
    // Split the original direct power while following URP attenuation at every share.
    for (const float share : {0.f, .1f, .25f, .5f, .75f, 1.f}) {
        constexpr float total = 1843.5f;
        const auto parts = SplitIntensity(total, share);
        assert(std::abs(parts.bare + parts.shadowed - total) < .001f);
        for (const float visibility : {0.f, .1f, .5f, .8f, 1.f}) {
            const float unreal = parts.bare + visibility * parts.shadowed;
            const float unity = total * (1.f - share + share * visibility);
            assert(std::abs(unreal - unity) < .001f);
        }
    }
    assert(SplitIntensity(1600.f, 0.f).shadowed == 0.f);
    assert(SplitIntensity(1600.f, 1.f).bare == 0.f);

    // Equidistant candidates use x, then y; a departed light returns as a new instance.
    Picker ties;
    std::array tieLamps{Sample{1, {1, -4}, 5.f, true}, Sample{2, {-1, 0}, 5.f, true},
        Sample{3, {-1, -3}, 5.f, true}};
    const Settings one{1, 9.f};
    ties.Tick(0.f, tieLamps, one);
    assert(ties.Find(3)->wanted && ties.Find(3)->strength == 1.f);
    tieLamps[1].distanceMetres = 3.75f;
    ties.Tick(.125f, tieLamps, one);
    assert(ties.Find(3)->wanted && !ties.Find(2)->wanted);
    tieLamps[1].distanceMetres = 3.25f;
    ties.Tick(.125f, tieLamps, one);
    assert(ties.Find(2)->wanted && ties.Find(2)->strength == .25f);
    assert(!ties.Find(3)->wanted && ties.Find(3)->strength == .75f);
    ties.Tick(.125f, std::span{tieLamps}.first(2), one);
    assert(ties.Find(3) == nullptr);

    // Only 16 ranked lamps plus 4 outgoing lamps may hold shares, even in a wholesale swap.
    Picker budget;
    std::array<Sample, 33> lamps{};
    for (int i = 0; i < 32; ++i)
        lamps[i] = {static_cast<unsigned>(i + 1), {i, 0}, i < 16 ? 4.f : 10.f, true};
    lamps[32] = {33, {32, 0}, 14.f, true, true, true};
    budget.Tick(0.f, lamps);
    assert(budget.Find(16)->wanted && !budget.Find(17)->wanted);
    for (int i = 0; i < 32; ++i) lamps[i].distanceMetres = i < 16 ? 8.f : 1.f;
    budget.Tick(.125f, lamps);
    for (unsigned i = 1; i <= 32; ++i) {
        const auto& selected = *budget.Find(i);
        assert(selected.wanted == (i >= 17));
        assert(selected.share == (i >= 17 ? .25f : i <= 4 ? .75f : 0.f));
    }
    assert(budget.Find(33)->castsShadow && !budget.Find(33)->wanted && budget.Find(33)->strength == 1.f);
    budget.Tick(.375f, lamps);
    assert(!budget.Find(4)->castsShadow && budget.Find(17)->strength == 1.f);

    // A blackout keeps its slot strictly before .75 s, relights with its full picked share.
    Picker blackout;
    std::array pair{Sample{1, {0, 0}, 4.f, true}, Sample{2, {1, 0}, 5.f, true}};
    blackout.Tick(0.f, pair, one);
    pair[0].lit = false;
    blackout.Tick(.5f, pair, one);
    assert(blackout.Find(1)->wanted && !blackout.Find(1)->castsShadow);
    pair[0].lit = true;
    blackout.Tick(.125f, pair, one);
    assert(blackout.Find(1)->castsShadow && blackout.Find(1)->strength == 1.f);
    pair[0].lit = false;
    blackout.Tick(.625f, pair, one);
    assert(blackout.Find(1)->wanted);
    blackout.Tick(.125f, pair, one);
    assert(!blackout.Find(1)->wanted && blackout.Find(1)->share == 0.f && blackout.Find(2)->strength == .25f);
    pair[0].lit = true;
    pair[0].distanceMetres = 9.f;
    blackout.Tick(.125f, pair, one);
    assert(!blackout.Find(1)->wanted && !blackout.Find(1)->castsShadow);

    // Forced stairs cast independently. Losing the designation fades out a still-lit caster.
    pair[0].forced = true;
    blackout.Tick(.125f, pair, one);
    assert(blackout.Find(1)->castsShadow && blackout.Find(1)->strength == 1.f && blackout.Find(1)->share == 0.f);
    pair[0].forced = false;
    blackout.Tick(.125f, pair, one);
    assert(blackout.Find(1)->castsShadow && blackout.Find(1)->strength == .75f);
    pair[0].visited = false;
    blackout.Tick(.125f, pair, one);
    assert(!blackout.Find(1)->castsShadow && blackout.Find(1)->share == 0.f);

    // A destroyed light clears its reservation without making another renderer write.
    pair[0].visited = true;
    pair[0].forced = true;
    blackout.Tick(.125f, pair, one);
    pair[0].forced = false;
    blackout.Tick(.125f, pair, one);
    assert(blackout.Find(1)->strength == .75f);
    pair[0].hasLight = false;
    blackout.Tick(.125f, pair, one);
    assert(blackout.Find(1)->share == 0.f && blackout.Find(1)->strength == .75f);
}
