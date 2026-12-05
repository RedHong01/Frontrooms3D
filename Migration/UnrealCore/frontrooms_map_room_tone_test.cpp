#include "FrontRoomsMapRoomTone.hpp"

#include <array>
#include <cmath>
#include <cstdio>

using namespace frontrooms::migration;

namespace {

int failures = 0;

template<std::size_t Count>
void Check(const char* label, const std::array<float, Count>& actual, const std::array<float, Count>& expected) {
    for (std::size_t index = 0; index < Count; ++index) {
        if (!(std::abs(actual[index] - expected[index]) <= 2.e-6f)) {
            std::fprintf(stderr, "%s [%zu]: got %.9g, expected %.9g\n", label, index, actual[index], expected[index]);
            ++failures;
        }
    }
}

std::array<float, MapRoomToneRowFloatCount> MakeRow(bool patterned) {
    std::array<float, MapRoomToneRowFloatCount> row{};
    for (std::size_t bin = 0; bin < MapRoomToneBinCount; ++bin) {
        const std::size_t offset = bin * 4;
        const bool aperture = patterned && bin % 3 != 0;
        row[offset] = patterned ? 2.95f + static_cast<float>(bin % 29) * .27f : 30.f;
        row[offset + 1] = aperture ? 1.2f + static_cast<float>(bin % 7) * .24f : 10000.f;
        row[offset + 2] = aperture ? 1.55f + static_cast<float>(bin % 11) * .10f : 10000.f;
        row[offset + 3] = aperture ? .95f + static_cast<float>(bin % 5) * .18f : -10000.f;
    }
    if (!patterned) {
        row[1] = 1.52f;
        row[2] = 1.89f;
        row[3] = 0.f;
        row[4 * 128] = 3.f;
        row[4 * 256 + 1] = 1.5f;
        row[4 * 256 + 2] = 2.8f;
        row[4 * 256 + 3] = 1.902f;
        row[4 * 384] = 2.85f;
    }
    return row;
}

} // namespace

int main() {
    // The expected probes and frame fills were recorded from WrBuildFall, ComputeVis,
    // VisAt, Smooth, UpdateFill and SetFill in the pinned Unity WallRows source.
    const auto patterned = MakeRow(true);
    const auto cardinal = ComputeMapRoomToneProbes(MakeRow(false), {0, 0}, 1.5f, 1.5f, 2.8f);
    const auto offCenter = ComputeMapRoomToneProbes(patterned, {-3, 2}, -7.39f, 7.377f, 2.11f);
    const auto centerEpsilon = ComputeMapRoomToneProbes(patterned, {-2, 1}, -4.4998f, 4.5002f, 2.4f);
    Check("wall, head, sill", cardinal, MapRoomToneProbes{
        1, 1, 0, 1, 1,
        1, 1, 0, 1, 1,
        1, .4005996f, 1, .59940624f, 0,
        1, 1, .84375f, 1, 1,
        1, 1, 0, 1, 1});
    Check("offset sampling in a negative cell", offCenter, MapRoomToneProbes{
        1, 0, 0, 0, 0,
        0, 1, 1, 1, 0,
        0, 1, 1, 1, 0,
        0, 1, 1, 1, 0,
        0, 0, 1, 0, 0});
    Check("center epsilon", centerEpsilon, MapRoomToneProbes{
        0, 1, 0, 0, 0,
        0, 0, 0, 1, 0,
        0, 1, 1, 1, 0,
        1, 1, 1, 1, 0,
        0, 1, 1, 0, 0});

    constexpr std::array cells{GridCoord{0, 0}, GridCoord{1, 0}, GridCoord{-2, 1}, GridCoord{-3, 2},
        GridCoord{-2, 2}, GridCoord{-4, 2}, GridCoord{-5, 2}, GridCoord{5, 5}};
    using Frame = std::array<float, cells.size()>;
    Frame retained{};
    const auto update = [&](const char* label, bool activeA, bool activeB, bool activeC,
        float liveA, float baseC, const Frame& expected) {
        Frame sums{};
        const auto add = [&](GridCoord cell, float amount) {
            const auto target = std::find(cells.begin(), cells.end(), cell);
            if (target != cells.end()) sums[static_cast<std::size_t>(target - cells.begin())] += amount;
        };
        if (activeA) AccumulateMapRoomToneLamp({0, 0}, cardinal, liveA, 5.f, add);
        if (activeB) AccumulateMapRoomToneLamp({-3, 2}, offCenter, 4.2f, 3.f, add);
        if (activeC) AccumulateMapRoomToneLamp({-2, 1}, centerEpsilon, 0.f, baseC, add);
        for (std::size_t i = 0; i < cells.size(); ++i)
            retained[i] = RetainMapRoomToneFill(retained[i], MapRoomToneFill(sums[i]));
        Check(label, retained, expected);
    };
    update("mixed lamps and baseline threshold", true, true, true, 3.5f, .0001f,
        {.4375f, .13112012f, 1.f, .9375f, .73437494f, .46875f, 0.f, 0.f});
    update("small update retained, other lamp off", true, true, true, 3.51f, .0002f,
        {.4375f, .13112012f, .4221875f, .625f, .4221875f, .3125f, 0.f, 0.f});
    update("lamp leaves the row table", true, false, false, 3.75f, .0002f,
        {.46875f, .14048584f, .1171875f, 0.f, .1171875f, 0.f, 0.f, 0.f});
    update("cleared cells drop to zero", false, false, false, 0.f, 0.f, {});

    Check("epsilon and endpoint writes", std::array{
        RetainMapRoomToneFill(0.f, .001f), RetainMapRoomToneFill(.001f, 0.f),
        RetainMapRoomToneFill(.999f, 1.f), RetainMapRoomToneFill(1.f, .999f),
        RetainMapRoomToneFill(.5f, .503f), RetainMapRoomToneFill(.5f, .5078125f),
        RetainMapRoomToneFill(.3f, .3f)}, std::array{.001f, 0.f, 1.f, .999f, .5f, .5078125f, .3f});
    Check("unlit Level 0 ambient", MapRoomToneAmbient(0.f, ZoneTheme::Level0), std::array{.315f, .285f, .216f});
    Check("half-lit office ambient", MapRoomToneAmbient(.5f, ZoneTheme::Office), std::array{.598f, .6305f, .65f});
    Check("neutral theme and upper clamp", MapRoomToneAmbient(2.f, ZoneTheme::PoolLevel), std::array{1.f, 1.f, 1.f});
    if (failures != 0) return 1;
    std::puts("Unity map room-tone probes, live fill and ambient multipliers match.");
}
