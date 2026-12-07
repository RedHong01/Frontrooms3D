#pragma once

#include "FrontRoomsRunEmergency.hpp"
#include <array>
#include <vector>

namespace frontrooms::migration::run_rooms::remote_circuit
{
    enum class PartKind { Tile, Strap, Bend };

    struct Part
    {
        PartKind kind;
        AlarmPoint origin, forward, up;
        float lengthScale = 1.f;
    };

    // Measured kit dimensions and authored remote circuit in FrontRoomsRunDress.cs.
    constexpr float pipeRadius = .00895f;
    constexpr float pipeOffset = .0115f;
    constexpr float bendRadius = .114f;
    constexpr float mountFlat = .0499f;
    constexpr float cabinetHalfWidth = .17275f;
    constexpr float attachmentHeight = 2.45f - .0955f + .095f;
    constexpr float wallHalf = .08f;
    constexpr float tangentZ = wallHalf + pipeOffset + bendRadius;
    constexpr float tangentX = PlainAlarmLayout::halfWidth - pipeOffset - bendRadius;
    constexpr float strapEnd = .30f;
    constexpr float strapPitch = 1.50f;
    constexpr float pi = 3.14159265358979323846f;

    inline void AppendRun(std::vector<Part>& parts, AlarmPoint start, AlarmPoint along, AlarmPoint facing, float length)
    {
        const auto add = [&](PartKind kind, float t, float scale = 1.f)
        {
            parts.push_back({kind, {start.x + along.x*t,start.y,start.z + along.z*t}, facing, along, scale});
        };
        const int whole = static_cast<int>(std::floor(length + .0001f));
        for (int i = 0; i < whole; ++i) add(PartKind::Tile,static_cast<float>(i));
        const float remainder = length - whole;
        if (remainder > .002f) add(PartKind::Tile,static_cast<float>(whole),remainder);
        if (length < 2.f*strapEnd)
        {
            add(PartKind::Strap,length*.5f);
            return;
        }
        const float interior = length-2.f*strapEnd;
        const int spans = std::max(1,static_cast<int>(std::ceil(interior/strapPitch)));
        for (int i = 0; i <= spans; ++i)
            add(PartKind::Strap,strapEnd + interior*i/spans);
    }

    inline std::vector<Part> Plan(const PlainAlarmLayout& layout)
    {
        std::vector<Part> result;
        if (layout.cells < 7 || layout.cells > 14) return result;
        const auto source = UnitPlacement(layout,0);
        std::vector<float> opposite;
        float from = source.origin.z + cabinetHalfWidth;
        const auto wall = [&](int side, float start, float end)
        {
            if (end - start >= .01f)
                AppendRun(result,{side*PlainAlarmLayout::halfWidth,attachmentHeight,start}, {0.f,0.f,1.f},
                    {-static_cast<float>(side),0.f,0.f}, end-start);
        };

        for (int i = 1; i < layout.HeadCount()/2; ++i)
        {
            const EmergencyUnit unit = UnitPlacement(layout,i);
            if (!unit.remote) continue;
            if (unit.side != source.side)
            {
                opposite.push_back(unit.origin.z);
                continue;
            }
            if (unit.origin.z <= source.origin.z) continue;
            wall(source.side,from,unit.origin.z - mountFlat);
            from = unit.origin.z + mountFlat;
        }
        if (opposite.empty()) return result;

        const auto bend = [&](int side)
        {
            result.push_back({PartKind::Bend, {side*tangentX,attachmentHeight,tangentZ},
                side > 0 ? AlarmPoint{1.f,0.f,0.f} : AlarmPoint{0.f,0.f,-1.f}, {0.f,1.f,0.f}});
        };
        wall(source.side,tangentZ,source.origin.z - cabinetHalfWidth);
        bend(source.side);
        AppendRun(result,{-tangentX,attachmentHeight,wallHalf},{1.f,0.f,0.f},{0.f,0.f,1.f},2.f*tangentX);
        bend(-source.side);
        from = tangentZ;
        for (float target : opposite)
        {
            wall(-source.side,from,target - mountFlat);
            from = target + mountFlat;
        }
        return result;
    }

    constexpr int axialSegments = 12;
    constexpr int tubeSegments = 12;
    constexpr int bendVertices = (axialSegments + 1)*(tubeSegments + 1);
    constexpr int bendTriangles = axialSegments*tubeSegments*2;

    struct BendVertex
    {
        AlarmPoint position, normal, tangent;
        float u, v;
    };

    inline BendVertex BendPoint(int row, int around)
    {
        const float a = pi*.5f*row/axialSegments;
        const float f = pi*2.f*around/tubeSegments;
        const float x = std::cos(a), z = std::sin(a);
        const float radial = std::cos(f), rise = std::sin(f);
        const AlarmPoint normal{x*radial,rise,z*radial};
        return {{x*bendRadius + normal.x*pipeRadius,normal.y*pipeRadius,z*bendRadius + normal.z*pipeRadius},
            normal,{-z,0.f,x},bendRadius*a,pipeRadius*f};
    }

    inline std::array<int,6> BendQuad(int row, int around)
    {
        const int a = row*(tubeSegments+1) + around;
        const int b = a + tubeSegments + 1;
        // Original C# chooses outward winding from the sum of the two corner normals.
        const auto p = BendPoint(row,around);
        const auto q = BendPoint(row+1,around);
        const auto r = BendPoint(row+1,around+1);
        const AlarmPoint u{q.position.x-p.position.x,q.position.y-p.position.y,q.position.z-p.position.z};
        const AlarmPoint v{r.position.x-p.position.x,r.position.y-p.position.y,r.position.z-p.position.z};
        const AlarmPoint cross{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        const float outward = cross.x*(p.normal.x+r.normal.x) + cross.y*(p.normal.y+r.normal.y) +
            cross.z*(p.normal.z+r.normal.z);
        return outward > 0.f ? std::array<int,6>{a,b,b+1,a,b+1,a+1} : std::array<int,6>{a,b+1,b,a,a+1,b+1};
    }
}
