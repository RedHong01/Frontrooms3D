#pragma once

#include "FrontRoomsTitleProgramme.hpp"

#include <cmath>

namespace frontrooms::migration {

struct TitleGatePoint final { float x = 0.f, y = 0.f, z = 0.f; };
enum class TitleGateDoor : std::uint8_t { Shut, Open, Seam };

struct TitleGateRoomInput final {
    std::int32_t sequence = 0;
    float start = 0.f, end = 0.f;
    TitleFamily family = TitleFamily::Level0;
    TitleGateDoor farDoor = TitleGateDoor::Shut;
    float live = 0.f, steady = 0.f;
    int liveObjects = 0;
    bool standing = false;
    bool builtVignette = false;
};

struct TitleGateFrame final {
    float center = 0.f;
    std::int32_t terminal = std::numeric_limits<std::int32_t>::max();
    bool initialized = false, frozen = false, terminalLocked = false;
    bool gateWanted = true, toneWanted = true;
    float toneFloor = .3f;
    TitleGatePoint tintLevel0{1.05f, .95f, .72f};
    TitleGatePoint tintOffice{.92f, .97f, 1.f};
};

struct TitleGateRoom final {
    std::int32_t sequence = 0;
    float sideGapCenter = 0.f, sideGapHalf = 0.f, sideGapBottom = 0.f, sideGapTop = 0.f;
    float fill = 0.f;
    TitleGatePoint tint{1.f, 1.f, 1.f};
};

struct TitleLightGate final {
    static constexpr float HalfWidth = 5.75f, Length = 12.f, Bottom = -1.70f, Top = 2.9f;
    static constexpr float ApertureHalf = 1.219f, ApertureTop = 2.66f, Sill = 0.f;
    static constexpr float SurfaceNudge = .05f, FeatherHalf = .015f;
    static constexpr float DockGapCenter = 6.f, DockGapHalf = 1.829f, DockGapBottom = -1.2f;

    std::array<TitleGateRoom, 5> rooms{};
    std::array<TitleGateDoor, 6> doors{};
    std::array<float, 6> lines{};
    float center = 0.f, toneFloor = .3f;
    int count = 0, liveObjects = 0;
    std::int32_t breakAfter = std::numeric_limits<std::int32_t>::min();
    bool gate = false, tone = false, outsideAtTerminal = false, lightsGone = false;

    static TitleLightGate Build(const TitleGateFrame& frame, std::span<const TitleGateRoomInput> pool) {
        TitleLightGate result;
        result.center = frame.center;
        result.toneFloor = frame.toneFloor;
        if (!frame.initialized || (!frame.gateWanted && !frame.toneWanted)) return result;
        std::array<const TitleGateRoomInput*, 5> kept{};
        for (const auto& item : pool) {
            if (!item.standing || (frame.frozen && item.sequence > frame.terminal)) continue;
            if (result.count >= static_cast<int>(kept.size())) break;
            int at = result.count++;
            while (at > 0 && kept[at - 1]->sequence > item.sequence) {
                kept[at] = kept[at - 1];
                --at;
            }
            kept[at] = &item;
        }
        if (result.count == 0) return result;
        int contiguous = 1;
        while (contiguous < result.count && kept[contiguous]->sequence == kept[contiguous - 1]->sequence + 1
            && std::abs(kept[contiguous]->start - kept[contiguous - 1]->end) < .01f) ++contiguous;
        if (contiguous < result.count) result.breakAfter = kept[contiguous - 1]->sequence;
        result.count = contiguous;

        result.lines[0] = kept[0]->start;
        result.outsideAtTerminal = frame.frozen;
        for (int k = 1; k < static_cast<int>(result.lines.size()); ++k) {
            if (k <= result.count) {
                const auto& room = *kept[k - 1];
                result.lines[k] = room.end;
                result.doors[k] = room.farDoor;
            } else {
                result.lines[k] = result.lines[0] + static_cast<float>(k) * Length;
            }
        }
        for (int i = 0; i < result.count; ++i) {
            const auto& room = *kept[i];
            auto& output = result.rooms[i];
            output.sequence = room.sequence;
            result.liveObjects += room.liveObjects;
            if (room.family == TitleFamily::Dock && room.builtVignette) {
                output.sideGapCenter = DockGapCenter;
                output.sideGapHalf = DockGapHalf;
                output.sideGapBottom = DockGapBottom;
            }
            switch (room.family) {
            case TitleFamily::Office: output.tint = frame.tintOffice; break;
            case TitleFamily::Run:
            case TitleFamily::RunTail:
            case TitleFamily::Pool:
            case TitleFamily::DarkPool:
            case TitleFamily::Club:
            case TitleFamily::Dock: break;
            default: output.tint = frame.tintLevel0; break;
            }
        }
        int first = 0;
        for (int i = 0; i < result.count; ++i) {
            if (i < result.count - 1 && result.doors[i + 1] == TitleGateDoor::Seam) continue;
            float live = 0.f, steady = 0.f;
            for (int j = first; j <= i; ++j) {
                live += kept[j]->live;
                steady += kept[j]->steady;
            }
            const float fill = steady > 0.f ? std::clamp(live / steady, 0.f, 1.f) : 0.f;
            for (int j = first; j <= i; ++j) result.rooms[j].fill = fill;
            first = i + 1;
        }
        result.lightsGone = frame.frozen && frame.terminalLocked && result.liveObjects == 0;
        result.gate = frame.gateWanted && !result.lightsGone;
        result.tone = frame.toneWanted && !result.lightsGone;
        return result;
    }

    int RoomOf(TitleGatePoint point) const {
        const float u = (point.z - lines[0]) / Length;
        const bool inside = std::abs(point.x - center) < HalfWidth && point.y > Bottom &&
            point.y < Top && u > 0.f && u < static_cast<float>(count);
        return inside ? std::min(static_cast<int>(std::floor(u)), count - 1) : -1;
    }

    float Visibility(TitleGatePoint light, TitleGatePoint surface, TitleGatePoint normal, bool directional = false) const {
        if (!gate || directional) return 1.f;
        const auto point = Add(surface, normal, SurfaceNudge);
        const int lightRoom = RoomOf(light);
        const int surfaceRoom = RoomOf(point);
        if (lightRoom < 0 && surfaceRoom < 0) return 1.f;
        if (lightRoom >= 0 && surfaceRoom >= 0) return Between(light, point, lightRoom, surfaceRoom);
        const auto inner = lightRoom >= 0 ? light : point;
        const auto outer = lightRoom >= 0 ? point : light;
        return Leave(inner, outer, std::max(lightRoom, surfaceRoom));
    }

    std::optional<TitleGatePoint> Tone(TitleGatePoint surface, TitleGatePoint normal) const {
        if (!tone) return {};
        const int index = RoomOf(Add(surface, normal, SurfaceNudge));
        if (index < 0) return {};
        const auto& data = rooms[index];
        const float gain = toneFloor + (1.f - toneFloor) * data.fill;
        auto tint = data.tint;
        if (tint.x * tint.x + tint.y * tint.y + tint.z * tint.z <= 0.f) tint = {1.f, 1.f, 1.f};
        return TitleGatePoint{gain * tint.x, gain * tint.y, gain * tint.z};
    }

private:
    static TitleGatePoint Add(TitleGatePoint a, TitleGatePoint b, float scale) {
        return {a.x + b.x * scale, a.y + b.y * scale, a.z + b.z * scale};
    }

    static TitleGatePoint Delta(TitleGatePoint a, TitleGatePoint b) { return {b.x - a.x, b.y - a.y, b.z - a.z}; }

    static float Smooth(float lo, float hi, float value) {
        const float t = std::clamp((value - lo) / (hi - lo), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }

    static float Aperture(float offset, float half, float height, float low, float high) {
        const float side = 1.f - Smooth(half - FeatherHalf, half + FeatherHalf, std::abs(offset));
        return side * Smooth(low - FeatherHalf, low + FeatherHalf, height)
            * (1.f - Smooth(high - FeatherHalf, high + FeatherHalf, height));
    }

    float Pass(TitleGatePoint a, TitleGatePoint b, int k) const {
        if (doors[k] == TitleGateDoor::Seam) return 1.f;
        if (doors[k] == TitleGateDoor::Shut) return 0.f;
        const auto d = Delta(a, b);
        const float t = (lines[k] - a.z) / (std::abs(d.z) > 1e-6f ? d.z : 1e-6f);
        const auto c = Add(a, d, t);
        return Aperture(c.x - center, ApertureHalf, c.y, Sill, ApertureTop);
    }

    float Between(TitleGatePoint a, TitleGatePoint b, int ra, int rb) const {
        const int lo = std::min(ra, rb), delta = std::max(ra, rb) - lo;
        if (delta == 0) return 1.f;
        if (delta > 2) return 0.f;
        const float near = Pass(a, b, lo + 1);
        return delta == 2 ? near * Pass(a, b, lo + 2) : near;
    }

    float Leave(TitleGatePoint inner, TitleGatePoint outer, int from) const {
        const auto d = Delta(inner, outer);
        const float ox = outer.x - center, z0 = lines[0], z1 = z0 + static_cast<float>(count) * Length;
        const float tx = std::abs(ox) >= HalfWidth ? ((ox > 0.f ? HalfWidth : -HalfWidth) - (inner.x - center)) / d.x : 2.f;
        const float ty = outer.y >= Top ? (Top - inner.y) / d.y : outer.y <= Bottom ? (Bottom - inner.y) / d.y : 2.f;
        const float tz = outer.z >= z1 ? (z1 - inner.z) / d.z : outer.z <= z0 ? (z0 - inner.z) / d.z : 2.f;
        const auto end = Add(inner, d, std::min(tx, std::min(ty, tz)));
        const int exitRoom = std::clamp(static_cast<int>(std::floor((end.z - z0) / Length)), 0, count - 1);
        float value = 0.f;
        if (tx <= ty && tx <= tz) {
            const auto& gap = rooms[exitRoom];
            const float side = ox > 0.f ? 1.f : -1.f;
            if (gap.sideGapHalf * side > 0.f) {
                const float offset = end.z - (z0 + static_cast<float>(exitRoom) * Length) - gap.sideGapCenter;
                value = Aperture(offset, std::abs(gap.sideGapHalf), end.y, gap.sideGapBottom, gap.sideGapTop);
            }
        } else if (tz < ty && outer.z >= z1 && outsideAtTerminal) {
            value = Pass(inner, outer, count);
        }
        return value > 0.f ? value * Between(inner, end, from, exitRoom) : 0.f;
    }
};

} // namespace frontrooms::migration
