#pragma once

#include "FrontRoomsMapData.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <unordered_set>

namespace frontrooms::migration::campaign_stats
{
    struct Summary
    {
        int Floor=1;
        int Seconds=0;
        int ZonesVisited=0;
        int KeysTaken=0;
        int DoorsBroken=0;
    };

    enum class Phase { Title, Playing, LiveInspect, ReadingInspect, PhoneReader, Paused, Caught };

    inline constexpr bool Advances(Phase phase)
    {
        return phase==Phase::Playing || phase==Phase::LiveInspect;
    }

    // ZoneOf uses the cell in front of the departure stair. That stair is still
    // counted as map play. Earlier title/start sanctuaries and the first reception are not.
    inline std::optional<GridCoord> CountedZoneCell(GridCoord at,bool inTitleStart,bool inArrivalStair,
        bool inFirstReception,std::optional<GridCoord> departureFront={})
    {
        if (inTitleStart || inArrivalStair || inFirstReception) return std::nullopt;
        return departureFront.value_or(at);
    }

    class Run final
    {
    public:
        void Reset()
        {
            result={};
            elapsed=0.f;
            floorZones.clear();
            caught=false;
        }

        void EnterFloor(int floor)
        {
            if (!caught) SelectFloor(floor);
        }

        void Update(int floor,float delta,Phase phase,std::optional<GridCoord> rawZone={})
        {
            if (caught || !Advances(phase)) return;
            SelectFloor(floor);
            elapsed+=std::clamp(delta,0.f,.1f);
            if (rawZone && floorZones.insert(Key(*rawZone)).second) ++result.ZonesVisited;
        }

        // World pickups already announce only their first committed collection.
        void KeyTaken() { if (!caught) ++result.KeysTaken; }
        void DoorBroken() { if (!caught) ++result.DoorsBroken; }

        void FreezeAtCatch(int floor)
        {
            if (caught) return;
            SelectFloor(floor);
            caught=true;
        }

        Summary Read() const
        {
            auto stats=result;
            // Unity Mathf.RoundToInt uses nearest-even ties.
            const int lower=static_cast<int>(elapsed);
            const float rem=elapsed-static_cast<float>(lower);
            stats.Seconds=lower+int(rem>.5f || (rem==.5f && lower%2!=0));
            return stats;
        }

    private:
        void SelectFloor(int floor)
        {
            if (result.Floor==floor) return;
            result.Floor=floor;
            floorZones.clear();
        }

        static constexpr std::uint64_t Key(GridCoord zone)
        {
            return (std::uint64_t(std::uint32_t(zone.x))<<32)|std::uint32_t(zone.y);
        }

        Summary result;
        float elapsed=0.f;
        std::unordered_set<std::uint64_t> floorZones;
        bool caught=false;
    };
}
