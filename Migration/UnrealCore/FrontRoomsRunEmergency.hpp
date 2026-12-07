#pragma once

#include "FrontRoomsRunLights.hpp"

namespace frontrooms::migration::run_rooms
{
    // FrontRoomsRunRig.CorridorUnits and BuildUnits, ordinary unframed map room.
    // Points use source metres with x across, y up, z from the entrance.
    struct EmergencyUnit
    {
        AlarmPoint origin;
        int side;
        bool remote;
    };

    inline EmergencyUnit UnitPlacement(const PlainAlarmLayout& layout, int unit)
    {
        const int side = unit % 2 == 0 ? 1 : -1;
        return {{side * PlainAlarmLayout::halfWidth, 2.45f - .0955f, layout.UnitZ(2 * unit)},
            side, unit > 0 && unit < layout.HeadCount() / 2 - 1};
    }

    struct EmergencyHead
    {
        AlarmPoint pivot;
        AlarmPoint aim;
        float sourceIntensity;
        float outerFull;
        float innerFull;
        float range;
        bool goal;
    };

    inline EmergencyHead UnitHead(const PlainAlarmLayout& layout, int head)
    {
        const auto unit = UnitPlacement(layout, head / 2);
        const AlarmPoint pivot = layout.HeadPivot(head);
        const bool plus = pivot.z > unit.origin.z;
        const bool goal = plus && head / 2 == layout.HeadCount() / 2 - 1;
        constexpr float radians = .017453292519943295f;
        if (goal)
        {
            const float run = std::hypot(pivot.x, layout.Length() - pivot.z);
            return {pivot, {0.f, pivot.y - std::tan(13.f * radians) * run, layout.Length()},
                50.f, 44.f, 22.f, 13.f, true};
        }

        const float across = -unit.side * .55f;
        const float horizontal = pivot.y / std::tan(30.f * radians);
        const float diff = across - pivot.x;
        const float along = std::sqrt(std::max(.01f, horizontal * horizontal - diff * diff));
        const bool trimmed = (head / 2 == 0 && plus) || (head / 2 == 1 && !plus);
        return {pivot, {across, 0.f, pivot.z + (plus ? along : -along)},
            trimmed ? 7.7f : 10.f, 100.f, 96.f, 11.f, false};
    }

    struct EmergencyDrive
    {
        float head;
        float pilot;
    };

    inline EmergencyDrive UnitDrive(const PlainAlarmLayout& layout, const PlainAlarmRig& alarm, int head)
    {
        if (alarm.State() == AlarmRigState::Armed) return {0.f, 1.f};
        const float clock = alarm.DisplayTime(layout);
        const bool reduced = alarm.Reduced();
        if (alarm.State() == AlarmRigState::Resetting)
        {
            const float pilot = reduced ? ClampUnit(clock / .5f) : 1.f;
            return {1.f - pilot, pilot};
        }

        const float elapsed = clock - layout.HeadStart(head, reduced);
        const float rising = ClampUnit(elapsed / .18f);
        return {reduced ? run_study::Smooth(elapsed / .5f) : rising * rising,
            reduced ? ClampUnit(1.f - clock / .5f) : 0.f};
    }

    inline float EmergencyCull(const PlainAlarmLayout& layout, AlarmPoint viewer, AlarmPoint light)
    {
        const float dx = std::max(0.f,std::abs(viewer.x) - (PlainAlarmLayout::halfWidth + .08f));
        const float dz = std::max(0.f,std::max(-.08f - viewer.z, viewer.z - (layout.Length() + .08f)));
        const float box = ClampUnit(1.f - std::hypot(dx,dz) / 3.f);
        const float pixel = ClampUnit((16.f - std::hypot(viewer.x - light.x, viewer.z - light.z)) / 3.f);
        return std::max(box,pixel);
    }
}
