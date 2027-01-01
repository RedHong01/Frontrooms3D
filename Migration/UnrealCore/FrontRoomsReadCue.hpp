#pragma once

#include <algorithm>
#include <cmath>

namespace frontrooms::migration::read_cue
{
    // FrontRoomsInspectReadCue (RG4, selected KeyLine) and FrontRooms3DGame.Reception/Phone.
    inline constexpr float CloseUpSeconds = 5.f;
    inline constexpr float LookSeconds = 2.f;
    inline constexpr float DocumentSeconds = 1.f;
    inline constexpr float GrowSeconds = .6f;
    inline constexpr double SheetWidth = 432., SheetHeight = 279.;
    inline constexpr double LineCenter = 254.85, Lift = .2;
    inline constexpr double StripTop = 218.734, StripBottom = 220.097;
    inline constexpr double LineHalfHeight = .5 * (StripBottom - StripTop) * (.5 / .35);

    struct KeyLine
    {
        double left, right;
        static constexpr double U(double x) { return x / SheetWidth; }
        static constexpr double V(double y) { return (1. + 6. * y) / 1676.; }
    };

    constexpr KeyLine LineForSheet(bool locked)
    {
        return locked ? KeyLine{163.49, 248.71} : KeyLine{163.28, 230.04};
    }

    struct Result
    {
        bool readNow = false;
        bool storeMapNow = false;
    };

    struct State
    {
        float closeUp = 0.f, look = 0.f, plan = 0.f, visit = 0.f, age = -1.f;
        bool read = false, stored = false, reduced = false;
        bool hasPhone = true;       // Without one there is nothing to keep a plan on, and its reading does not count.

        void Opened()
        {
            visit = 0.f;
            if (age >= 0.f) age = GrowSeconds;
        }

        bool Closed() const { return visit >= DocumentSeconds; }
        bool IsFired() const { return age >= 0.f; }

        float Drawn() const
        {
            if (!IsFired()) return 0.f;
            if (reduced || age >= GrowSeconds) return 1.f;
            return .5f - .5f * std::cos(age / GrowSeconds * 3.14159265358979323846f);
        }

        Result Tick(bool pendingGate, bool lookOnly, bool open, bool facing, bool hasInspectable,
            bool reduceMotion, float gameDelta, float inspectDelta)
        {
            gameDelta = std::max(0.f, gameDelta);
            inspectDelta = std::max(0.f, inspectDelta);
            if (IsFired() && !reduced) age = std::min(GrowSeconds, age + inspectDelta);
            Result result;
            if (open && hasPhone)
            {
                visit += inspectDelta;
                if (!stored)
                {
                    plan += inspectDelta;
                    result.storeMapNow = stored = plan >= CloseUpSeconds;
                }
            }
            if (!pendingGate || read) return result;
            if (!lookOnly && open)
            {
                closeUp += inspectDelta;
                if (closeUp >= CloseUpSeconds)
                {
                    age = 0.f;
                    reduced = reduceMotion;
                    result.readNow = read = true;
                }
            }
            else if (!open && facing && (lookOnly || !hasInspectable))
            {
                look += gameDelta;
                result.readNow = read = look >= LookSeconds;
            }
            return result;
        }
    };
}
