#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace frontrooms::migration {

// Unity stores RGBA bins as wall distance, opening distance, head and sill, in map-local metres.
inline constexpr std::size_t MapRoomToneBinCount = 512;
inline constexpr std::size_t MapRoomToneRowFloatCount = MapRoomToneBinCount * 4;
inline constexpr int MapRoomToneProbeRadius = 2;
inline constexpr int MapRoomToneProbeSide = MapRoomToneProbeRadius * 2 + 1;
inline constexpr float MapRoomToneFillEpsilon = 1.f / 128.f;
inline constexpr float MapRoomToneAmbientFloor = .3f;
using MapRoomToneProbes = std::array<float, MapRoomToneProbeSide * MapRoomToneProbeSide>;

namespace map_room_tone_detail {

inline float Smooth(float start, float end, float value) {
    const float t = std::clamp((value - start) / (end - start), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

inline float Visibility(std::span<const float, 4> bin, float distance, float lampHeight) {
    constexpr float ProbeHeight = 1.f;
    constexpr float ApertureFeather = .015f;
    const float wall = bin[0], opening = bin[1], head = bin[2], sill = bin[3];
    float visible = 1.f - Smooth(wall - .02f, wall + .06f, distance);
    if (visible > 0.f && distance > opening) {
        const float height = lampHeight + (ProbeHeight - lampHeight) * opening / distance;
        visible *= Smooth(sill - ApertureFeather, sill + ApertureFeather, height)
                 * (1.f - Smooth(head - ApertureFeather, head + ApertureFeather, height));
    }
    return visible;
}

constexpr std::size_t ProbeIndex(int x, int y) {
    return static_cast<std::size_t>((y + MapRoomToneProbeRadius) * MapRoomToneProbeSide + x + MapRoomToneProbeRadius);
}

} // namespace map_room_tone_detail

// Retain these values until the lamp's baked row or position changes.
inline MapRoomToneProbes ComputeMapRoomToneProbes(
    std::span<const float, MapRoomToneRowFloatCount> rawMetreRow,
    GridCoord lampCell, float lampX, float lampZ, float lampHeight) {
    using namespace map_room_tone_detail;
    constexpr float Pi = 3.14159265358979323846f;
    constexpr float BinScale = static_cast<float>(MapRoomToneBinCount) / (2.f * Pi);

    MapRoomToneProbes probes{};
    for (int y = -MapRoomToneProbeRadius; y <= MapRoomToneProbeRadius; ++y) {
        for (int x = -MapRoomToneProbeRadius; x <= MapRoomToneProbeRadius; ++x) {
            const float dx = (static_cast<float>(lampCell.x + x) + .5f) * MapConstants::CellSizeMeters - lampX;
            const float dz = (static_cast<float>(lampCell.y + y) + .5f) * MapConstants::CellSizeMeters - lampZ;
            const float distance = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dz * dz)));
            const std::size_t probe = ProbeIndex(x, y);
            if (distance < 1.e-3f) {
                probes[probe] = 1.f;
                continue;
            }
            float angle = static_cast<float>(std::atan2(static_cast<double>(dz), static_cast<double>(dx)));
            if (angle < 0.f) angle += 2.f * Pi;
            const auto bin = std::clamp(static_cast<int>(angle * BinScale), 0, static_cast<int>(MapRoomToneBinCount) - 1);
            const std::span<const float, 4> entry{rawMetreRow.data() + bin * 4, 4};
            probes[probe] = Visibility(entry, distance, lampHeight);
        }
    }
    return probes;
}

// Visit active baked lamp rows in row-slot order. The caller keeps each built cell's sum and skips absent cells.
template<class AddContribution>
void AccumulateMapRoomToneLamp(GridCoord lampCell, const MapRoomToneProbes& probes,
    float liveIntensity, float baseIntensity, AddContribution&& add) {
    const float share = baseIntensity > 1.e-4f ? std::clamp(liveIntensity / baseIntensity, 0.f, 1.f) : 1.f;
    if (share <= 0.f) return;
    for (int y = -MapRoomToneProbeRadius; y <= MapRoomToneProbeRadius; ++y) {
        for (int x = -MapRoomToneProbeRadius; x <= MapRoomToneProbeRadius; ++x) {
            const float visible = probes[map_room_tone_detail::ProbeIndex(x, y)];
            if (visible <= 0.f) continue;
            const int ring = std::max(std::abs(x), std::abs(y));
            const float falloff = ring == 0 ? 1.f : ring == 1 ? .5f : .25f;
            add(GridCoord{lampCell.x + x, lampCell.y + y}, share * falloff * visible);
        }
    }
}

constexpr float MapRoomToneFill(float sum) {
    return std::clamp(sum / 1.6f, 0.f, 1.f);
}

// Preserve the previous uploaded fill through minor changes. Reaching or leaving an endpoint always writes.
inline float RetainMapRoomToneFill(float previous, float next) {
    const bool endpoint = (previous == 0.f) != (next == 0.f) || (previous == 1.f) != (next == 1.f);
    return endpoint || std::abs(next - previous) >= MapRoomToneFillEpsilon ? next : previous;
}

constexpr std::array<float, 3> MapRoomToneAmbient(float fill, ZoneTheme theme) {
    const float scale = MapRoomToneAmbientFloor + (1.f - MapRoomToneAmbientFloor) * std::clamp(fill, 0.f, 1.f);
    switch (theme) {
    case ZoneTheme::Level0: return {scale * 1.05f, scale * .95f, scale * .72f};
    case ZoneTheme::Office: return {scale * .92f, scale * .97f, scale};
    default: return {scale, scale, scale};
    }
}

} // namespace frontrooms::migration
