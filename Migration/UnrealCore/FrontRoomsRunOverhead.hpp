#pragma once

#include "FrontRoomsRunDressing.hpp"
#include "FrontRoomsRunEmergency.hpp"
#include <cmath>
#include <vector>

namespace frontrooms::migration::run_overhead
{
    using run_rooms::AlarmPoint;
    using run_rooms::PlainAlarmLayout;

    enum class PartKind : std::uint8_t
    {
        SprinklerMain, SprinklerHead, PipeHanger, CableTray, TrayStrut, TrayRod,
        Conduit, ConduitStrap, JunctionBox, Duct, DuctHanger, DuctAngles,
        DuctStub, DuctCap, DuctCapSlip, DuctCapCleat, Count
    };

    struct Part
    {
        PartKind kind;
        AlarmPoint position;
        AlarmPoint forward{0.f,0.f,1.f};
        AlarmPoint up{0.f,1.f,0.f};
        AlarmPoint scale{1.f,1.f,1.f};
        AlarmPoint size{};
    };

    struct DuctRun
    {
        float x = 0.f, y = 0.f, start = 0.f, end = 0.f;
        bool wallStart = false, wallEnd = false;
        bool Valid() const { return end > start; }
    };

    struct Plan
    {
        DuctRun duct;
        std::vector<Part> parts;
    };

    constexpr float Height = 2.9f, WallHalf = .08f;
    constexpr float DuctHalfWidth = .3048f, DuctHalfHeight = .1524f;
    constexpr float DuctHangerToSoffit = .3024f;

    inline DuctRun SelectDuct(const PlainAlarmLayout& layout, bool entranceDoor)
    {
        const float x = PlainAlarmLayout::halfWidth - .425f;
        const float y = Height - DuctHangerToSoffit;
        const auto ClearsOpening = [x,y](float half,float top)
        {
            return y-.1904f >= top+.08f || std::abs(x)-.3428f >= half+.08f;
        };
        const bool passStart = ClearsOpening(entranceDoor ? .50f : .70f,entranceDoor ? 2.1f : 2.2f);
        const bool passEnd = ClearsOpening(.50f,2.1f);
        const float firstFace = WallHalf;
        const float lastFace = layout.Length()-WallHalf;
        float from = passStart ? firstFace : firstFace+.10f;
        bool fromWall = passStart;
        DuctRun result;
        const auto Candidate = [&](float to,bool toWall)
        {
            if (to-from > result.end-result.start && to-from >= 6.f)
                result = {x,y,from,to,fromWall,toWall};
        };

        for (int unit = 0; unit < layout.HeadCount()/2; ++unit)
        {
            const auto placement = run_rooms::UnitPlacement(layout,unit);
            if (placement.side < 0) continue;
            // Mono evaluates the two clearances before the float endpoints are stored.
            // Keeping that rounding matters for two otherwise equal runs at 11 cells.
            constexpr float cabinetClearance = .173f + .45f;
            const float cutStart = placement.origin.z-cabinetClearance;
            const float cutEnd = placement.origin.z+cabinetClearance;
            Candidate(std::min(cutStart,lastFace-.10f),false);
            if (cutEnd > from)
            {
                from = cutEnd;
                fromWall = false;
            }
        }
        Candidate(passEnd ? lastFace : lastFace-.10f,passEnd);
        return result;
    }

    namespace detail
    {
        inline int RoundToInt(float value)
        {
            const int whole = static_cast<int>(value);
            const float half = value-whole;
            return whole + (half > .5f || (half == .5f && (whole & 1)));
        }

        inline void Slab(std::vector<Part>& parts,PartKind kind,AlarmPoint at,AlarmPoint size)
        {
            Part item{kind,at};
            item.size = size;
            parts.push_back(item);
        }

        inline void FinishDuctEnd(std::vector<Part>& parts, const DuctRun& duct, float z, float outward, bool onWall)
        {
            if (onWall)
            {
                parts.push_back({PartKind::DuctAngles,{duct.x,duct.y,z-outward*.003f},{0.f,0.f,-outward}});
                return;
            }

            const bool flanges = outward < 0.f;
            constexpr float sheet = .0016f, joint = .025f;
            const float cap = z + (flanges ? outward : -outward)*sheet*.5f;
            Slab(parts,PartKind::DuctCap,{duct.x,duct.y,cap},{DuctHalfWidth*2.f,DuctHalfHeight*2.f,sheet});
            if (flanges)
            {
                const float v = z-outward*(joint*.5f-sheet);
                for (const float side : {-1.f,1.f})
                {
                    Slab(parts,PartKind::DuctCapSlip,{duct.x,duct.y+side*(DuctHalfHeight+.0021f),v},
                        {DuctHalfWidth*2.f-.006f,.0042f,joint});
                    Slab(parts,PartKind::DuctCapCleat,{duct.x+side*(DuctHalfWidth+.0016f),duct.y,v},
                        {.0032f,DuctHalfHeight*2.f+.006f,joint});
                }
            }

            const float face = PlainAlarmLayout::halfWidth;
            const float inner = duct.x+DuctHalfWidth;
            const float deep = face+std::min(.09f,WallHalf*2.f*.6f);
            const float stubZ = z-outward*(DuctHalfWidth+.0062f);
            parts.push_back({PartKind::DuctStub,{deep,duct.y,stubZ},{-1.f,0.f,0.f},{0.f,1.f,0.f},
                {1.f,1.f,std::abs(deep-inner)/.50f}});
            parts.push_back({PartKind::DuctAngles,{face-.003f,duct.y,stubZ},{-1.f,0.f,0.f}});
        }
    }

    inline Plan Build(const PlainAlarmLayout& layout, bool productionServices = true, bool entranceDoor = false)
    {
        using detail::RoundToInt;
        using detail::Slab;
        Plan result;
        if (layout.cells < 7 || layout.cells > 14) return result;
        auto& parts = result.parts;
        constexpr float mainX = .55f, mainY = 2.62f, trayX = -.60f, trayY = 2.70f;
        constexpr float emtWall = -PlainAlarmLayout::halfWidth;
        constexpr AlarmPoint turnAlong{1.f,0.f,0.f};
        const float length = layout.Length();
        for (float z = 0.f; z < length-.01f; z += 3.f)
        {
            parts.push_back({PartKind::SprinklerMain,{mainX,mainY,z},turnAlong});
            parts.push_back({PartKind::SprinklerHead,{mainX,mainY+.05f,z+1.5f}});
            parts.push_back({PartKind::PipeHanger,{mainX,mainY,z+.5f},turnAlong});
            parts.push_back({PartKind::CableTray,{trayX,trayY,z},turnAlong});
            const float holder = z+.4f;
            Slab(parts,PartKind::TrayStrut,{trayX,trayY-.0105f,holder},{.42f,.021f,.041f});
            const float top = Height+.02f, bottom = trayY-.021f;
            for (const float side : {-1.f,1.f})
                Slab(parts,PartKind::TrayRod,{trayX+side*.19f,(top+bottom)*.5f,holder},
                    {.0095f,top-bottom,.0095f});
        }

        const AlarmPoint runUp{0.f,0.f,1.f};
        for (const float y : {2.72f,2.76f,2.80f})
        {
            for (int k = 0; k < static_cast<int>(std::floor(length+.001f)); ++k)
                parts.push_back({PartKind::Conduit,{emtWall,y,float(k)},turnAlong,runUp});
            for (float z = .75f; z < length; z += 1.5f)
                parts.push_back({PartKind::ConduitStrap,{emtWall,y,z},turnAlong,runUp});
        }
        for (float z = 1.5f; z < length; z += 3.f)
            parts.push_back({PartKind::JunctionBox,{emtWall,2.72f-.113f,z},turnAlong});

        if (!productionServices) return result;
        result.duct = SelectDuct(layout,entranceDoor);
        const auto& duct = result.duct;
        if (!duct.Valid()) return result;
        const float start = duct.start-(duct.wallStart ? std::min(.09f,WallHalf) : 0.f);
        const float end = duct.end+(duct.wallEnd ? std::min(.09f,WallHalf) : 0.f);
        const int count = std::max(1,RoundToInt((end-start)/3.f));
        const float section = (end-start)/count;
        for (int i = 0; i < count; ++i)
            parts.push_back({PartKind::Duct,{duct.x,duct.y,start+section*i},{0.f,0.f,1.f},{0.f,1.f,0.f},{1.f,1.f,section/3.f}});
        detail::FinishDuctEnd(parts,duct,duct.start,-1.f,duct.wallStart);
        detail::FinishDuctEnd(parts,duct,duct.end,1.f,duct.wallEnd);
        const int hangers = std::max(1,RoundToInt((duct.end-duct.start)/2.4f));
        for (int i = 0; i < hangers; ++i)
            parts.push_back({PartKind::DuctHanger,{duct.x,duct.y,duct.start+(duct.end-duct.start)*(i+.5f)/hangers}});
        return result;
    }
}
