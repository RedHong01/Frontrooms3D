#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsMapHash.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace frontrooms::migration {

struct WindowUnits final {
    static constexpr float Width = 1.4f, Sill = .35f, Top = 2.0f, PaneDepth = .03f;
    static constexpr float SlabWidth = 1.391f, SlabHeight = 1.642f, SlabDepth = .006f;
    static constexpr float PaneCenterHeight = (Sill + Top) * .5f;
    static constexpr float ExposedHalfWidth = .6835f, ExposedBottom = .3665f, ExposedTop = 1.9835f;
    static constexpr float LatchWidth = .36f, LatchHeight = .14f, LatchDepth = .10f, AimReach = 1.2f;
    static constexpr float Hold = 1.0f, Crack1 = .35f, Crack2 = .70f, PryHold = 4.0f, Slack = 1e-4f;
    static constexpr float Tap = .35f, TapCooldown = .30f;
    static constexpr float VaultReach = .95f, VaultLateral = .45f, VaultExit = .75f;
    static constexpr float VaultSeconds = .60f, VaultLift = .35f, VaultDuck = .55f;
};

enum class WindowTarget : std::uint8_t { None, Pane, Latch, FoiledLatch };
enum class WindowEvent : std::uint8_t { FirstCrack, SecondCrack, FoilTripped, Shattered, Pried };

struct WindowShardRest final {
    std::uint16_t piece = 0;
    std::uint8_t largest = 0;
    std::array<std::int16_t, 3> position{}, rotation{};

    static WindowShardRest Encode(std::uint16_t piece, const std::array<float, 3>& metres,
                                  const std::array<float, 4>& quaternion) {
        WindowShardRest result;
        result.piece = piece;
        float squareLength = 0.f;
        for (const float axis : quaternion) squareLength += axis * axis;
        const auto unit = squareLength > 1e-16f ? quaternion : std::array<float, 4>{0, 0, 0, 1};
        const float inverseLength = squareLength > 1e-16f ? 1.f / std::sqrt(squareLength) : 1.f;
        for (std::uint8_t axis = 1; axis < 4; ++axis)
            if (std::abs(unit[axis]) > std::abs(unit[result.largest])) result.largest = axis;
        const float scale = unit[result.largest] >= 0.f ? inverseLength : -inverseLength;
        std::size_t offset = 0;
        for (std::uint8_t axis = 0; axis < 4; ++axis)
            if (axis != result.largest) result.rotation[offset++] = Quantize(unit[axis] * scale * rotationScale);
        for (std::size_t axis = 0; axis < 3; ++axis) result.position[axis] = Quantize(metres[axis] * positionScale);
        return result;
    }

    std::array<float, 3> Position() const {
        return {position[0] / positionScale, position[1] / positionScale, position[2] / positionScale};
    }

    std::array<float, 4> Rotation() const {
        std::array<float, 4> result{};
        std::size_t offset = 0;
        float smallSquare = 0.f;
        for (std::uint8_t axis = 0; axis < 4; ++axis) {
            if (axis == largest) continue;
            const float value = rotation[offset++] / rotationScale;
            result[axis] = value;
            smallSquare += value * value;
        }
        result[largest] = std::sqrt(std::max(0.f, 1.f - smallSquare));
        return result;
    }

private:
    static constexpr float positionScale = 10000.f, rotationScale = 32767.f / .70710678f;
    static std::int16_t Quantize(float value) {
        return static_cast<std::int16_t>(std::nearbyint(std::clamp(value, -32767.f, 32767.f)));
    }
};

static_assert(sizeof(WindowShardRest) <= 16);

struct WindowRest final {
    float impactAcross = 0.f;
    float impactUp = WindowUnits::PaneCenterHeight;
    float rotation = 0.f;
    float paneHold = 0.f;
    float latchHold = 0.f;
    int strikeSide = 1;
    int stage = 0;
    std::uint32_t seed = 0;
    bool pried = false;
    bool foilTripped = false;
    std::vector<WindowShardRest> settledShards;
    std::uint64_t debrisReleaseOrder = 0;
    std::optional<std::uint32_t> debrisEnvironment;

    bool IsOpen() const { return stage == 3 || pried; }
    bool HasProgress() const { return stage > 0 || paneHold > 0.f || latchHold > 0.f || pried || foilTripped; }
};

inline WindowRest InitialWindowRest(std::int32_t mapSeed, GridCoord a, GridCoord b) {
    // The map builds from the canonical west/south cell a towards b.
    const auto coordinate = [](std::int32_t low, std::int32_t high) {
        return std::bit_cast<std::int32_t>(std::uint32_t(low) * 7919u + std::uint32_t(high));
    };
    WindowRest state;
    state.seed = MapHash::Hash(mapSeed, coordinate(a.x, b.x), coordinate(a.y, b.y), 307);
    state.rotation = MapHash::Unit(state.seed) * 360.f;
    return state;
}

inline void BeginWindowStrike(WindowRest& state, float hitAcross, float hitUp, float fromNormal) {
    if (state.IsOpen()) return;
    if (state.stage == 0 && state.paneHold <= 0.f) {
        constexpr float ImpactMargin = .20f;
        state.impactAcross = std::clamp(hitAcross, -WindowUnits::ExposedHalfWidth + ImpactMargin,
            WindowUnits::ExposedHalfWidth - ImpactMargin);
        state.impactUp = std::clamp(hitUp, WindowUnits::ExposedBottom + ImpactMargin,
            WindowUnits::ExposedTop - ImpactMargin);
    }
    state.strikeSide = fromNormal <= 0.f ? 1 : -1;
}

struct WindowAdvance final {
    float progress = 0.f;
    std::array<WindowEvent, 4> events{};
    std::size_t eventCount = 0;

    void Add(WindowEvent event) { events[eventCount++] = event; }
};

inline WindowAdvance AdvanceWindow(WindowRest& state, WindowTarget target, float seconds,
    bool sashPry, bool foiled)
{
    WindowAdvance result;
    if (state.IsOpen() || target == WindowTarget::None || !(seconds > 0.f)) return result;
    const auto tripFoil = [&]() {
        if (!foiled || state.foilTripped) return;
        state.foilTripped = true;
        result.Add(WindowEvent::FoilTripped);
    };

    if (target != WindowTarget::Pane) {
        if (!sashPry) return result;
        state.latchHold += seconds;
        result.progress = std::min(state.latchHold / WindowUnits::PryHold, 1.f);
        if (state.latchHold + WindowUnits::Slack < WindowUnits::PryHold) return result;
        state.pried = true;
        state.latchHold = 0.f;
        tripFoil();
        result.Add(WindowEvent::Pried);
        return result;
    }

    state.paneHold += seconds;
    result.progress = std::min(state.paneHold / WindowUnits::Hold, 1.f);
    const float reached = result.progress + WindowUnits::Slack;
    if (state.stage == 0 && reached >= WindowUnits::Crack1) {
        state.stage = 1;
        result.Add(WindowEvent::FirstCrack);
    }
    if (state.stage == 1 && reached >= WindowUnits::Crack2) {
        state.stage = 2;
        result.Add(WindowEvent::SecondCrack);
    }
    if (reached >= 1.f) {
        state.stage = 3;
        state.latchHold = 0.f;
        tripFoil();
        result.Add(WindowEvent::Shattered);
    }
    return result;
}

// Aiming owns the current target. Changing target or leaving it clears unspent
// tap credit and the fresh-press arm, while the window keeps its progress.
class WindowInput final {
public:
    float Step(WindowTarget target, bool tapMode, bool pressed, bool held, float seconds, double now) {
        if (target != target_) {
            Release();
            target_ = target;
        }
        if (target == WindowTarget::None) return 0.f;
        if (!tapMode) {
            if (pressed) armed_ = true;
            if (!held) armed_ = false;
            return armed_ ? seconds : 0.f;
        }
        if (pressed && now >= readyAt_) {
            const float hold = target == WindowTarget::Pane ? WindowUnits::Hold : WindowUnits::PryHold;
            credit_ += WindowUnits::Tap * hold / WindowUnits::Hold;
            readyAt_ = now + WindowUnits::TapCooldown;
        }
        const float step = std::min(seconds, credit_);
        credit_ -= step;
        return step;
    }

    void Release() { target_ = WindowTarget::None; armed_ = false; credit_ = 0.f; }

private:
    WindowTarget target_ = WindowTarget::None;
    float credit_ = 0.f;
    double readyAt_ = 0.0;
    bool armed_ = false;
};

struct WindowVaultPose final {
    float blend = 0.f;
    float lift = 0.f;
    float duck = 0.f;
    bool finished = false;
};

inline std::optional<float> WindowVaultEnd(bool isOpen, bool fromPositiveSide, float feetNormal,
    float feetAcross, float moveNormal, float moveAcross)
{
    if (!isOpen) return std::nullopt;
    const float direction = fromPositiveSide ? -1.f : 1.f;
    const float advance = feetNormal * direction;
    const float magnitudeSquared = moveNormal * moveNormal + moveAcross * moveAcross;
    if (magnitudeSquared < .1f || advance < -WindowUnits::VaultReach || advance > 0.f ||
        std::abs(feetAcross) > WindowUnits::VaultLateral || moveNormal * direction / std::sqrt(magnitudeSquared) < .5f)
        return std::nullopt;
    return direction * WindowUnits::VaultExit;
}

inline WindowVaultPose SampleWindowVault(float seconds) {
    const float t = std::clamp(seconds / WindowUnits::VaultSeconds, 0.f, 1.f);
    if (t == 1.f) return {1.f, 0.f, 0.f, true};
    const float arc = std::sin(t * 3.14159265358979323846f);
    return {t * t * (3.f - 2.f * t), arc * WindowUnits::VaultLift, arc * WindowUnits::VaultDuck, false};
}

}  // namespace frontrooms::migration
