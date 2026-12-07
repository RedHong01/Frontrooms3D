#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::run_study
{
    struct StripLevels
    {
        float white = 0.f, red = 0.f;
    };

    inline float Smooth(float value)
    {
        value = std::clamp(value, 0.f, 1.f);
        return value * value * (3.f - 2.f * value);
    }

    // Scene 4 SP7's B look. There is no pulse before the end has seated.
    inline StripLevels LookB(int cell, int revealed, float clock, float strike, float finalSeat, bool reduce=false)
    {
        if (cell >= revealed) return {};
        if (clock < 0.f) return {1.f, 0.f};

        const float front = .15f * cell;
        const float redStart = .35f + front;
        if (reduce)
        {
            constexpr float Envelope=.5f;
            if (cell>=9)
                return {0.f,strike>=0.f ? Smooth((clock-std::max(redStart,strike))/Envelope) : 0.f};
            const float blend=Smooth((clock-front)/Envelope);
            return {1.f-blend,blend};
        }

        StripLevels levels;
        if (cell >= 9)
        {
            if (strike >= 0.f) levels.red = Smooth((clock - std::max(redStart, strike)) / .40f);
        }
        else
        {
            levels.white = std::clamp(1.f - (clock - front) / .06f, 0.f, 1.f);
            if (clock >= redStart) levels.red = .35f + .65f * Smooth((clock - redStart) / .40f);
        }

        if (levels.red == 0.f || finalSeat < 0.f) return levels;
        const float first = std::max(3.f, finalSeat + 1.f);
        for (int pulse = 0; pulse < 12; ++pulse)
        {
            const float elapsed = clock - (first + 2.5f * pulse + front);
            if (elapsed < 0.f) break;
            if (elapsed < .06f) levels.red *= 1.f - .65f * (elapsed / .06f);
            else if (elapsed < .16f) levels.red *= .35f;
            else if (elapsed < .56f) levels.red *= .35f + .65f * Smooth((elapsed - .16f) / .40f);
        }
        return levels;
    }

    struct RunPoint
    {
        float across, up, travel;
    };

    struct EmergencyUnit
    {
        RunPoint origin;
        float yaw;
        int cell;
        bool remote;
        bool carried;
    };

    // Scene 4 SP7. The second listed run at 9.2 m ends at the north face of FD1.
    constexpr float EmergencyUnitTravel[] = {3.f, 9.2f, 15.f, 22.5f, 28.5f, 34.5f, 40.5f};
    constexpr int EmergencyWallUnits = 7;
    constexpr int EmergencyUnits = 8;

    inline EmergencyUnit EmergencyPlacement(int unit)
    {
        constexpr float cabinetFloor = 2.45f - .0955f;
        if (unit == EmergencyWallUnits) return {{0.f, cabinetFloor, -1.2f}, 180.f, -1, false, true};
        if (unit == 1) return {{-.5f, cabinetFloor, 9.f + .08f}, 0.f, 3, true, false};
        const float side = unit % 2 == 0 ? 1.f : -1.f;
        const float travel = EmergencyUnitTravel[unit];
        return {{side * 1.42f, cabinetFloor, travel}, -90.f * side, static_cast<int>((travel + .01f) / 3.f), unit > 0, false};
    }

    struct EmergencyOptic
    {
        RunPoint pivot, target;
        float intensity, outerFull, innerFull, range;
    };

    inline EmergencyOptic EmergencyHead(int unitIndex, int head)
    {
        const EmergencyUnit unit = EmergencyPlacement(unitIndex);
        // Actual kit sidecar's mount_l/mount_r, followed by the yoke's 85 mm trunnion.
        const float mountAcross = head == 0 ? .112f : -.112f;
        constexpr float mountForward = .05928f;
        RunPoint pivot = unit.origin;
        pivot.up += .201f + .085f;
        if (unit.yaw == 0.f)
        {
            pivot.across += mountAcross;
            pivot.travel += mountForward;
        }
        else if (unit.carried)
        {
            pivot.across -= mountAcross;
            pivot.travel -= mountForward;
        }
        else
        {
            const float side = unit.yaw < 0.f ? 1.f : -1.f;
            pivot.across -= side * mountForward;
            pivot.travel += side * mountAcross;
        }

        if (unit.carried)
            return {pivot, {0.f, head == 0 ? 1.15f : 0.f, head == 0 ? -.05f : -.7f},
                head == 0 ? 7.f : 3.5f, head == 0 ? 70.f : 90.f, head == 0 ? 44.f : 60.f, head == 0 ? 7.f : 6.f};
        if (unitIndex == 1) return {pivot, {head == 0 ? -.55f : .55f, 0.f, 13.6f}, 10.f, 100.f, 96.f, 11.f};

        const float targetAcross = unit.yaw < 0.f ? -.55f : .55f;
        const float difference = targetAcross - pivot.across;
        const float throwDistance = pivot.up / std::tan(30.f * .017453292519943295f);
        const bool plus = pivot.travel > unit.origin.travel;
        const float along = plus && unitIndex >= 5 ? 1.1f : std::sqrt(std::max(.01f, throwDistance * throwDistance - difference * difference));
        const float intensity = unitIndex == 0 && plus ? 7.7f : 10.f;
        return {pivot, {targetAcross, 0.f, pivot.travel + (plus ? along : -along)}, intensity, 100.f, 96.f, 11.f};
    }

    inline float EmergencyHeadLevel(bool carried, bool open, bool reduceFlashing, float clock,
        float headTravel, float endLine, float revealAt)
    {
        if (!open || clock < 0.f) return 0.f;
        const float start = carried
            ? (reduceFlashing ? .25f : .35f + .004f * endLine)
            : std::max(.35f + headTravel / 20.f, revealAt);
        if (reduceFlashing) return Smooth((clock - start) / .5f);
        const float rising = std::clamp((clock - start) / .18f, 0.f, 1.f);
        return rising * rising;
    }
}
