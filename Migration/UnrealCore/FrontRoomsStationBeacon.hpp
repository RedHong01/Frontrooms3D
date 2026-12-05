#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::stationBeacon {

inline constexpr float handheldFarFrom = 15.f;

inline float GainDb(float metres, int doors, bool handheld = false) {
    constexpr std::array<float, 5> dist{6.f, 15.f, 30.f, 60.f, 90.f};
    constexpr std::array<float, 5> levels{-15.56f, -16.f, -16.5f, -18.f, -19.5f};
    const float p = std::max(1.f, metres);
    float db = -20.f * std::log10(p);
    if (p > dist[0]) {
        std::size_t i = 1;
        while (i < dist.size() - 1 && p > dist[i]) ++i;
        const float t = std::clamp(std::log(p / dist[i - 1]) / std::log(dist[i] / dist[i - 1]), 0.f, 1.f);
        db = std::lerp(levels[i - 1], levels[i], t);
    }
    db -= 5.f * static_cast<float>(std::max(0, doors));
    if (handheld && metres >= handheldFarFrom) db += 4.f;
    if (metres > 90.f) db -= 74.f * std::clamp((metres - 90.f) / 10.f, 0.f, 1.f);
    return std::clamp(db, -80.f, 0.f);
}

inline float CutoffHz(float metres, int doors, bool handheld = false) {
    constexpr std::array<float, 6> dist{0.f, 6.f, 15.f, 30.f, 60.f, 90.f};
    constexpr std::array<float, 6> hz{8000.f, 6000.f, 2500.f, 800.f, 350.f, 250.f};
    const float p = std::max(0.f, metres);
    std::size_t i = 1;
    while (i < dist.size() - 1 && p > dist[i]) ++i;
    const float t = std::clamp((p - dist[i - 1]) / (dist[i] - dist[i - 1]), 0.f, 1.f);
    float cutoff = std::exp(std::lerp(std::log(hz[i - 1]), std::log(hz[i]), t)) *
        std::pow(.60f, static_cast<float>(std::max(0, doors)));
    if (handheld && metres >= handheldFarFrom) cutoff = std::max(cutoff, 600.f);
    return std::clamp(cutoff, 100.f, 22000.f);
}

} // namespace frontrooms::migration::stationBeacon
