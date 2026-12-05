#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

namespace frontrooms::migration::office_lod {

// FrontRoomsKitImporter uses the campaign's 76-degree reference vertical lens.
inline constexpr float ReferenceTanHalfFov = .78128563f;
inline constexpr float FadeSeconds = .5f;

inline std::vector<float> Heights(std::size_t count, float sizeMetres, std::span<const float> distancesMetres) {
    if (count < 2 || sizeMetres <= 0.f) return {};
    std::vector<float> heights(count);
    if (distancesMetres.size() >= count) {
        for (std::size_t index = 0; index < count; ++index) {
            const float metres = index + 1 == count ? distancesMetres.back() : distancesMetres[index];
            // A non-positive final distance keeps the lowest actual mesh visible.
            if (metres <= 0.f && index + 1 < count) return {};
            heights[index] = metres > 0.f ? sizeMetres / (2.f * metres * ReferenceTanHalfFov) : 0.f;
        }
    } else {
        // The importer overrides the first two heights. Additional defaults depend on the imported LODGroup.
        if (count != 2) return {};
        heights[0] = .10f;
        heights[1] = sizeMetres < .6f ? .03f : .02f;
    }
    if (!std::is_sorted(heights.rbegin(), heights.rend())) return {};
    return heights;
}

// The returned value equals the level count when culled.
inline std::size_t Select(std::span<const float> heights, float sizeMetres, float distanceMetres,
                          float verticalTanHalfFov, float lodBias, float groupScale = 1.f) {
    const float projected = sizeMetres * groupScale * lodBias /
        std::max(2.f * verticalTanHalfFov * distanceMetres, 1e-6f);
    std::size_t index = 0;
    while (index < heights.size() && projected < heights[index]) ++index;
    return index;
}

struct Transition final {
    int from{};
    int to{};
    float progress{1.f};
    bool incomingBelowThreshold{true};

    void Target(int next) {
        if (next == to) return;
        if (next == from && progress < 1.f) {
            std::swap(from, to);
            progress = 1.f - progress;
            incomingBelowThreshold = !incomingBelowThreshold;
            return;
        }
        from = to;
        to = next;
        progress = 0.f;
        incomingBelowThreshold = true;
    }

    void Advance(float seconds) {
        progress = std::min(progress + std::max(seconds, 0.f) / FadeSeconds, 1.f);
    }
};

} // namespace frontrooms::migration::office_lod
