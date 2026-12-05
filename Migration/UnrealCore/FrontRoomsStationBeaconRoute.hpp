#pragma once

#include "FrontRoomsWayfinding.hpp"

namespace frontrooms::migration::wayfinding
{
    struct BeaconPortal
    {
        GridCoord cell;
        std::optional<GridCoord> across;
    };

    struct BeaconPath
    {
        float metres;
        int shutOpenings;
        std::optional<BeaconPortal> portal;
    };

    // FrontRoomsWayfinding.BeaconPath samples the settled Calm field that also owns the cues.
    inline std::optional<BeaconPath> ReadBeaconPath(const CalmRoute& calm, const Topology& map, GridCoord listener)
    {
        const auto target = calm.Target();
        const auto start = calm.At(listener);
        if (!target || !calm.TargetIsStation() || start.region == Region::None) return {};

        const auto room = RoomSet(map, listener);
        const auto inRoom = [&](GridCoord cell)
        {
            return std::find(room.begin(), room.end(), cell) != room.end();
        };
        BeaconPath path{start.metres, start.openings, {}};
        auto here = listener;
        for (int guard = 0; guard < Slots; ++guard)
        {
            if (here == *target)
            {
                if (!path.portal) path.portal = BeaconPortal{here, {}};
                return path;
            }
            const auto direction = calm.At(here).direction;
            if (direction < 0) return {};
            const auto next = Next(here, direction);
            if (!path.portal && inRoom(here) && !inRoom(next)) path.portal = BeaconPortal{here, next};
            if (calm.At(next).region == Region::None)
                return std::isfinite(path.metres) ? std::optional{path} : std::nullopt;
            here = next;
        }
        return {};
    }
}
