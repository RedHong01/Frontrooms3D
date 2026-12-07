#pragma once

#include "FrontRoomsStructuresSP3LightingPolicy.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace frontrooms::structures::sp4::laylight {

namespace policy = frontrooms::migration::structures_sp3::lighting;
using Position = policy::Position;

inline constexpr int District = 4;
inline constexpr std::size_t SeatCount = 12;
inline constexpr std::size_t BayCount = 20;
inline constexpr float SourceIntensity = 28.f;
inline constexpr float ConeOuterDegrees = 140.f;
inline constexpr float ConeInnerDegrees = 100.f;
inline constexpr float RangeMetres = 22.f;
inline constexpr float PeakLens = .9f;
inline constexpr Position Tint{.95f, .98f, 1.f};
inline constexpr Position Site{384.f, 0.f, -768.f};
inline constexpr bool ViewLamp = true;
inline constexpr bool NoShadow = true;
inline constexpr bool SteadyOnly = true;
inline constexpr bool ReflectionProxy = false; // Office preset is not in StructuresLook.PoolLamp.

constexpr Position Mount(std::size_t index)
{
    return {4.875f + static_cast<float>(index / 3) * 3.75f, 10.7f - .08f,
        5.f + static_cast<float>(index % 3) * 4.f};
}

constexpr Position Emitter(std::size_t index)
{
    const auto p = Mount(index);
    // Kit.Lamp mounts the Light child five centimetres along its down-facing local +Z.
    return {p.x, p.y - .05f, p.z};
}

inline std::size_t NearestDriver(Position bay)
{
    std::size_t best = 0;
    float bestDistance = 1.e30f;
    const float x = Site.x + bay.x, z = Site.z + bay.z;
    for (std::size_t i = 0; i < SeatCount; ++i) {
        const auto p = Emitter(i);
        const float dx = (Site.x + p.x) - x, dz = (Site.z + p.z) - z;
        const float distance = dx * dx + dz * dz;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

constexpr Position GammaDrive(float level)
{
    const float k = PeakLens * (level > 0.f ? level : 0.f);
    return {Tint.x * k, Tint.y * k, Tint.z * k};
}

struct DriverReading {
    float fraction = 1.f; // Actual visible intensity divided by the native calibrated full intensity.
    bool enabled = true;
};

struct Diffuser {
    float shown = -1.f;

    bool Sample(DriverReading source, bool current)
    {
        if (!current) return false;
        const float level = source.enabled ? std::clamp(source.fraction, 0.f, 1.f) : 0.f;
        const float change = std::abs(level - shown);
        const bool ends = (level <= .001f || level >= .999f) && change > 1.e-4f;
        if (shown >= 0.f && change < .05f && !ends) return false;
        shown = level;
        return true;
    }
};

struct Frame {
    float deltaSeconds = 0.f;
    bool current = true, probeCapture = false, reduceFlashing = false, gameModes = true;
};

struct State {
    std::array<policy::Fixture, SeatCount> lamps{};
    policy::Clock clock{};
    bool lastCapture = false;

    State()
    {
        for (std::size_t i = 0; i < SeatCount; ++i) {
            const auto p = Emitter(i);
            auto& lamp = lamps[i];
            lamp.mode = policy::Roll({Site.x + p.x, Site.y + p.y, Site.z + p.z}, SteadyOnly, District);
            lamp.spec.view = ViewLamp;
            lamp.spec.noShadow = NoShadow;
            lamp.spec.hasLens = false; // Original AddLamp did not receive a Lens renderer.
        }
    }

    void SetScale(std::size_t seat, float scale)
    {
        lamps.at(seat).spec.scale = std::max(0.f, scale);
        clock.remaining = 0.f;
    }

    void Advance(Frame frame)
    {
        // StructuresLook starts and restores a forced capture before its 10 Hz budget.
        // Entered only schedules a capture, so entering a district does not itself reset that clock.
        const bool capture = frame.current && frame.probeCapture;
        const bool refresh = capture != lastCapture;
        lastCapture = capture;
        const bool budget = clock.BudgetDue(frame.deltaSeconds, refresh);
        for (auto& lamp : lamps) {
            // These are all view lamps. Camera distance cannot change their original budget.
            if (budget) lamp.RefreshBudget(0.f, frame.current, capture);
            lamp.TickMode(frame.deltaSeconds, frame.current, true, frame.reduceFlashing, frame.gameModes);
        }
    }
};

} // namespace frontrooms::structures::sp4::laylight
