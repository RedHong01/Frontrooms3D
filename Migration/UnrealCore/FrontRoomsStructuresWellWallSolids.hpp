#pragma once

#include "FrontRoomsStructuresWellCore.hpp"
#include "FrontRoomsStructuresWellEdges.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace frontrooms::migration::structures_well
{
    struct WallSolid
    {
        Point min, max;
    };

    // The openings are in absolute district metres. Cut their union from
    // each longitudinal band, preserving the piers, sills and lintels.
    template<class Emit>
    void EmitWallSolids(const Wall& WallRun, Emit&& Out)
    {
        const auto Solid = [&](float From,float To,float Bottom,float Top)
        {
            if (Top <= Bottom) return;
            const float Half=WallRun.thickness*.5f;
            if (WallRun.axis==0)
                Out(WallSolid{{WallRun.at-Half,Bottom,From},{WallRun.at+Half,Top,To}});
            else
                Out(WallSolid{{From,Bottom,WallRun.at-Half},{To,Top,WallRun.at+Half}});
        };

        std::vector<float> Cuts{WallRun.from,WallRun.to};
        for (const auto& Opening : WallRun.openings)
        {
            Cuts.push_back(std::clamp(Opening.from,WallRun.from,WallRun.to));
            Cuts.push_back(std::clamp(Opening.to,WallRun.from,WallRun.to));
        }
        std::sort(Cuts.begin(),Cuts.end());
        Cuts.erase(std::unique(Cuts.begin(),Cuts.end()),Cuts.end());
        for (std::size_t Band=0;Band+1<Cuts.size();++Band)
        {
            const float From=Cuts[Band],To=Cuts[Band+1];
            std::vector<std::pair<float,float>> Voids;
            for (const auto& Opening:WallRun.openings)
                if (Opening.from<=From && Opening.to>=To && Opening.top>WallRun.bottom && Opening.bottom<WallRun.top)
                    Voids.emplace_back(std::max(Opening.bottom,WallRun.bottom),std::min(Opening.top,WallRun.top));
            std::sort(Voids.begin(),Voids.end(),[](const auto& Left,const auto& Right){return Left.first<Right.first;});
            float Bottom=WallRun.bottom;
            for (const auto& Void:Voids)
            {
                Solid(From,To,Bottom,Void.first);
                Bottom=std::max(Bottom,Void.second);
            }
            Solid(From,To,Bottom,WallRun.top);
        }
    }

    template<class Emit>
    void EmitWallSolids(const PlateWall& Source, Emit&& Out)
    {
        std::vector<Door> Doors;
        Doors.reserve(Source.openings.size());
        for (const auto& Hole:Source.openings)
            Doors.push_back({Source.from+Hole.from,Source.from+Hole.to,Hole.low,Hole.high});
        EmitWallSolids(Wall{Source.axis,Source.at,Source.from,Source.to,Source.low,Source.high,.16f,
            Finish::Concrete,Doors},std::forward<Emit>(Out));
    }
}
