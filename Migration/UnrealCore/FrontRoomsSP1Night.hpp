#pragma once

#include "FrontRoomsSP1Slide.hpp"

#include <array>

namespace frontrooms::migration::sp1_night {
using sp1_slide::Path;
using sp1_slide::Vec3;

inline constexpr float HallNightScale = .2f;
inline constexpr int HallWallCount = 8;
inline constexpr int HallDownCount = 8;
inline constexpr int LineCount = 12;
inline constexpr float LineIntensity = .8f;
inline constexpr float LineRange = 3.f;
inline constexpr Vec3 LineColor{.30f, 1.f, .95f};

// FrontRoomsStructuresSlide.BuildGrid, followed by StructuresKit.Troffer's
// source lamp child offset. Grid indices 2 and 7 render dead and emit no light.
inline constexpr std::array<Vec3, 8> TrofferMounts{
    Vec3{-3.f, 5.4f, 19.5f + .3f}, Vec3{0.f, 5.4f, 19.5f + .3f},
    Vec3{3.f, 5.4f, 19.5f + .3f}, Vec3{6.f, 5.4f, 19.5f + .3f},
    Vec3{9.f, 5.4f, 19.5f + .3f}, Vec3{9.f, 5.4f, 10.5f + .3f},
    Vec3{9.f, 5.4f, 13.5f + .3f}, Vec3{9.f, 5.4f, 16.5f + .3f},
};
inline constexpr bool IsLiveTroffer(int index) { return index != 2 && index != 7; }
inline constexpr int LiveTrofferCount = 6;
inline constexpr Vec3 TrofferEmitter(Vec3 mount) { return mount + Vec3{0.f, -.06f, 0.f}; }
inline constexpr Vec3 TrofferColor{1.f, .96f, .88f};
inline constexpr float TrofferIntensity = 5.f;
inline constexpr float TrofferRange = 8.f;

// The three bare bounce emitters are 5 cm above their source Lamp origins.
inline constexpr std::array<Vec3, 3> BounceOrigins{
    Vec3{-3.f, 3.f, 19.5f}, Vec3{3.f, 3.4f, 19.5f}, Vec3{9.f, 4.f, 13.5f},
};
inline constexpr Vec3 BounceEmitter(Vec3 origin) { return origin + Vec3{0.f, .05f, 0.f}; }
inline constexpr Vec3 BounceColor{1.f, .93f, .80f};
inline constexpr float BounceIntensity = 2.2f;
inline constexpr float BounceRange = 5.f;
inline constexpr int HallCount = HallWallCount + HallDownCount + LiveTrofferCount + static_cast<int>(BounceOrigins.size());

template <class Emit>
void ForEachLine(const Path& path, Emit emit)
{
    int index = 0;
    for (const auto& piece : path.Pieces()) {
        if (piece.style != sp1_slide::Style::SLA) continue;
        const auto& mid = path.Frames()[(piece.first + piece.last) / 2];
        // BuildLamps places the lamp root at P[mid] + U[mid] * .6 m.
        // StructuresKit.Lamp adds a child 5 cm along its downward forward.
        emit(index++, mid.point + mid.up * .6f + Vec3{0.f, -.05f, 0.f});
    }
}
} // namespace frontrooms::migration::sp1_night
