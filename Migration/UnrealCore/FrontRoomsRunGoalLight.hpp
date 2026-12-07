#pragma once

#include "FrontRoomsRunAlarm.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace frontrooms::migration::run_goal_light
{
    using run_rooms::AlarmPoint;
    using run_rooms::PlainCorridor;
    using run_rooms::PlainRoomFrame;

    inline constexpr float NoLamp = -1.f;
    inline constexpr float WallHalf = .08f;
    inline constexpr float RangeMetres = 8.f;
    inline constexpr float OuterDegrees = 120.f;
    inline constexpr float InnerDegrees = 80.f;
    inline constexpr float PitchDownDegrees = 32.f;
    inline constexpr float MapLightRadius = 16.f;
    inline constexpr float MapLightFade = 3.f;

    struct Emitter
    {
        AlarmPoint position, direction;
        std::array<float,3> typedColor;
        float sourceIntensity;
    };

    inline Emitter Plan(const PlainRoomFrame& frame, ZoneTheme farTheme, ZoneHeight farHeight, bool lightLead = true)
    {
        const bool office = farTheme == ZoneTheme::Office;
        const float height = std::min(2.2f,MapConstants::CeilingMeters(farHeight)-.25f);
        const float pitch = PitchDownDegrees * (3.14159265358979323846f / 180.f);
        const float forward = std::cos(pitch);
        return {frame.ToMap({0.f,height,frame.Length()+WallHalf+.45f}),
            {frame.axis.x*forward,-std::sin(pitch),frame.axis.y*forward},
            {office && lightLead ? .90f : 1.f,.96f,office && lightLead ? 1.f : .88f},
            office ? (lightLead ? 6.f : 5.5f) : 5.f};
    }

    inline std::array<GridCoord,2> FarCells(const PlainCorridor& corridor)
    {
        return {corridor.beyond,GridCoord{corridor.beyond.x+corridor.axis.x,corridor.beyond.y+corridor.axis.y}};
    }

    inline AlarmPoint FixturePoint(GridCoord cell)
    {
        constexpr float cellSize = MapConstants::CellSizeMeters;
        constexpr float trofferOffsetZ = .3f;
        return {(cell.x+.5f)*cellSize,0.f,(cell.y+.5f)*cellSize+trofferOffsetZ};
    }

    inline float DistanceFade(float radius, float horizontalDistance)
    {
        return std::clamp((radius-horizontalDistance)/MapLightFade,0.f,1.f);
    }

    inline float FarLampLevel(const PlainCorridor& corridor, AlarmPoint viewer,
        const std::array<float,2>& lampLevels, float radius = MapLightRadius)
    {
        const auto cells = FarCells(corridor);
        float brightest = NoLamp;
        for (std::size_t i = 0; i < cells.size(); ++i)
        {
            if (lampLevels[i] == NoLamp) continue;
            const auto fixture = FixturePoint(cells[i]);
            const float x = fixture.x-viewer.x, z = fixture.z-viewer.z;
            const float fade = DistanceFade(radius,std::sqrt(x*x+z*z));
            brightest = std::max(brightest,std::clamp(lampLevels[i],0.f,1.f)*fade);
        }
        return brightest;
    }

    /** farLamp < 0 is an absent fixture. No bound farLamp value uses Unity's standalone estimate. */
    inline float Weight(const PlainRoomFrame& frame, std::optional<AlarmPoint> viewer,
        std::optional<float> farLamp, float radius = MapLightRadius)
    {
        if (!viewer) return 1.f;
        const auto local = frame.ToLocal(*viewer);
        const float beforeGoal = frame.Length()-local.z;
        const float flat = std::sqrt(local.x*local.x+beforeGoal*beforeGoal);
        if (beforeGoal < WallHalf || flat > 40.f) return 0.f;
        const float pastEstimatedLamp = beforeGoal+1.8f;
        const float level = farLamp.value_or(DistanceFade(radius,std::sqrt(local.x*local.x+pastEstimatedLamp*pastEstimatedLamp)));
        return level >= 0.f ? 1.f-std::clamp(level,0.f,1.f) : std::clamp((flat-2.5f)/(6.f-2.5f),0.f,1.f);
    }
}
