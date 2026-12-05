#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsMapHash.hpp"

#include <algorithm>
#include <bit>

namespace frontrooms::migration {

struct MapCarveArch final {
    float width = 0.f, center = 0.f;
};

inline MapCarveArch MapArchOpening(std::int32_t seed, GridCoord a, GridCoord b,
    float specifiedWidth = 0.f, float specifiedCenter = 0.f) {
    if (b.x < a.x || b.y < a.y) std::swap(a, b);
    constexpr float cell = MapConstants::CellSizeMeters;
    constexpr float corner = .2f;
    const auto edgeX = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(a.x) * 2u + (b.y > a.y ? 1u : 0u));
    const auto edgeHash = MapHash::Hash(seed, edgeX, a.y, 97);
    const float generated = 1.1f + .7f * MapHash::Unit(edgeHash);
    const float width = specifiedWidth > 0.f ? specifiedWidth : generated;
    const float margin = corner + width * .5f;
    float center = cell * .5f;
    if (specifiedCenter > 0.f) {
        center = std::clamp(specifiedCenter, margin, cell - margin);
    } else if (specifiedWidth <= 0.f) {
        const float t = MapHash::Unit(MapHash::Hash(std::bit_cast<std::int32_t>(edgeHash), 3, 7, 11));
        center = margin + ((cell - margin) - margin) * t;
    }
    return {width, center};
}

} // namespace frontrooms::migration
