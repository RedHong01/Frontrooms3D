#pragma once

#include "FrontRoomsStructuresSP4Stairs.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace frontrooms::structures::sp4
{
struct Step
{
    V edge, direction;
    float width, low, high;
    Flight AsFlight() const
    {
        const int count=std::max(1,static_cast<int>(std::round((high-low)/.15f)));
        V foot=edge-direction*((count-1)*.30f);
        foot.y=low;
        return {foot,direction,width,count,true,(high-low)/count,.30f};
    }
};
struct Ramp { V low,direction; float width,length,rise,thick; Finish finish; };
struct Ledge { V lo,hi,a,b,intoLow; };
struct CarpetEdge { V a,b,intoLow; float floor; };
struct SlabFace { V a,b,outward; float bottom,top; };
struct Storefront { V a,b; float sill,head,floor; };
struct GlassBarrier { V a,b; float sill,head,depth; };
struct PlateBoundary { int level; };
inline AxisBox RampBox(Ramp ramp)
{
    auto box=Between(ramp.low,ramp.low+ramp.direction*ramp.length+Up*ramp.rise,ramp.width,ramp.thick);
    box.center=box.center-box.up*(ramp.thick*.5f);
    return box;
}

enum class CellKind { Outside, Floor, Void, Held };
enum class Side { North, South, East, West };
inline constexpr int Width=10, Depth=8;
inline constexpr float CellSize=3.f, OfficeLid=2.9f, PitFloor=-1.2f, RaisedFloor=.3f;
struct Interval { float from,to; };
struct Cell
{
    CellKind kind=CellKind::Outside;
    float floor=0.f, ceiling=0.f;
    int room=0;
    bool noLid=false, dark=false;
    bool Occupied() const { return kind==CellKind::Floor || kind==CellKind::Held; }
};
struct Edge
{
    bool noWall=false, forceWall=false;
    std::vector<Interval> crossed;
    std::vector<Opening> openings;
};
struct EdgeKey { int axis,line,along; };
inline constexpr EdgeKey Key(int i,int j,Side side)
{
    switch (side)
    {
        case Side::West: return {0,i,j};
        case Side::East: return {0,i+1,j};
        case Side::South: return {1,j,i};
        case Side::North: return {1,j+1,i};
    }
    return {};
}


template<class Out>
void RectangularWallCollision(Wall wall,Out&& out)
{
    const bool alongX=wall.a.z==wall.b.z;
    const auto begin=alongX?wall.a.x:wall.a.z;
    const auto end=alongX?wall.b.x:wall.b.z;
    const auto point=[&](float pos)
    {
        return alongX?V{pos,0.f,wall.a.z}:V{wall.a.x,0.f,pos};
    };
    const auto emit=[&](float a,float b,float low,float high)
    {
        if (high-low<1.e-4f || b-a<1.e-4f) return;
        const V y=Up*((low+high)*.5f);
        out(Between(point(a)+y,point(b)+y,.16f,high-low));
    };
    std::vector<Opening> openings;
    std::vector<float> cuts{begin,end};
    for (int i=0;i<wall.count;++i)
    {
        Opening p=wall.openings[i];
        p.from=std::max(begin,std::min(wall.openings[i].from,wall.openings[i].to));
        p.to=std::min(end,std::max(wall.openings[i].from,wall.openings[i].to));
        if (p.to-p.from<1.e-3f) continue;
        openings.push_back(p);
        cuts.push_back(p.from);
        cuts.push_back(p.to);
    }
    std::sort(cuts.begin(),cuts.end());
    bool run=false;
    float runBegin=begin, runEnd=begin;
    for (std::size_t k=0;k+1<cuts.size();++k)
    {
        const auto a=cuts[k], b=cuts[k+1], mid=(a+b)*.5f;
        if (b-a<1.e-4f) continue;
        std::vector<Interval> gaps;
        for (const Opening& p:openings)
        {
            if (mid<p.from || mid>p.to) continue;
            const float lo=std::max(wall.floor,p.sill), hi=std::min(wall.head,p.head);
            if (hi>lo+1.e-4f) gaps.push_back({lo,hi});
        }
        if (gaps.empty())
        {
            if (!run) { run=true; runBegin=a; }
            runEnd=b;
            continue;
        }
        if (run)
        {
            emit(runBegin,runEnd,wall.floor,wall.head);
            run=false;
        }
        std::sort(gaps.begin(),gaps.end(),[](Interval x,Interval y){return x.from<y.from;});
        float at=wall.floor;
        for (Interval gap:gaps)
        {
            if (gap.from>at+1.e-3f) emit(a,b,at,gap.from);
            at=std::max(at,gap.to);
        }
        if (at<wall.head-1.e-3f) emit(a,b,at,wall.head);
    }
    if (run) emit(runBegin,runEnd,wall.floor,wall.head);
}
inline std::vector<Interval> ClearSpans(const std::vector<Interval>& crossings)
{
    std::vector<Interval> result{{0.f,CellSize}};
    for (const auto pass:crossings)
    {
        std::vector<Interval> keep;
        for (const auto span:result)
        {
            if (pass.to<=span.from || pass.from>=span.to) { keep.push_back(span); continue; }
            if (pass.from>span.from+1.e-4f) keep.push_back({span.from,pass.from});
            if (pass.to<span.to-1.e-4f) keep.push_back({pass.to,span.to});
        }
        result=std::move(keep);
    }
    return result;
}

class OfficePlate
{
    struct Run { EdgeKey key; Interval span; };
    struct WallSegment { float from,to,low,high; std::vector<Opening> openings; };
    std::array<std::array<Cell,Width>,Depth> cells{};
    std::array<std::array<std::array<Edge,Width>,Width+1>,2> edges{};
    std::vector<Run> stairRuns;

    Cell Read(int i,int j) const
    {
        if (i<0 || i>=Width || j<0 || j>=Depth) return {};
        return cells[j][i];
    }
    Edge& At(EdgeKey k) { return edges[k.axis][k.line][k.along]; }
    const Edge& At(EdgeKey k) const { return edges[k.axis][k.line][k.along]; }

    static V Point(EdgeKey k,float along)
    {
        const float mark=k.line*CellSize;
        return k.axis==0?V{mark,0.f,along}:V{along,0.f,mark};
    }
    static std::array<int,4> Neighbours(EdgeKey k)
    {
        if (k.axis==0) return {k.line-1,k.along,k.line,k.along};
        return {k.along,k.line-1,k.along,k.line};
    }
    static V IntoB(EdgeKey key) { return key.axis==0?Right:V{0.f,0.f,1.f}; }

    template<class Out>
    void GuardSpans(Out& out,V start,V tangent,V inside,float floor,const Edge& edge) const
    {
        const V base=start+inside*.08f+Up*floor;
        for (Interval span:ClearSpans(edge.crossed))
            if (span.to-span.from>=.05f)
                out(Rail{base+tangent*span.from,base+tangent*span.to,Guard::Glass});
    }

    template<class Out>
    void BuildEdge(EdgeKey key,Out& out,std::vector<WallSegment>& walls) const
    {
        const auto ij=Neighbours(key);
        const auto a=Read(ij[0],ij[1]), b=Read(ij[2],ij[3]);
        const bool occA=a.Occupied(),occB=b.Occupied();
        const Edge& edge=At(key);
        if ((!occA && !occB) || (edge.noWall && !edge.forceWall)) return;
        const float from=key.along*CellSize,to=from+CellSize;
        const V p0=Point(key,from),p1=Point(key,to),tangent=(p1-p0)*(1.f/CellSize),toB=IntoB(key);
        const bool wall=edge.forceWall || (occA && occB?a.room!=b.room :
            (occA?b.kind:a.kind)==CellKind::Outside);
        if (wall)
        {
            const float low=occA && occB?std::min(a.floor,b.floor):occA?a.floor:b.floor;
            const float high=occA && occB?std::max(a.ceiling,b.ceiling):occA?a.ceiling:b.ceiling;
            WallSegment part{from,to,height+low,height+high,{}};
            for (auto opening:edge.openings)
            {
                opening.from+=from; opening.to+=from;
                opening.sill+=height; opening.head+=height;
                part.openings.push_back(opening);
            }
            walls.push_back(std::move(part));
            return;
        }
        if ((occA && b.kind==CellKind::Void) || (occB && a.kind==CellKind::Void))
        {
            const float floor=height+(occA?a.floor:b.floor);
            const V inside=toB*(occA?-1.f:1.f);
            GuardSpans(out,p0,tangent,inside,floor,edge);
            out(CarpetEdge{p0,p1,inside*-1.f,floor});
            out(SlabFace{p0,p1,inside*-1.f,floor-.05f,floor-.012f});
            return;
        }
        if (!(occA && occB)) return;
        if (std::abs(a.floor-b.floor)>1.e-3f)
        {
            const float lo=height+std::min(a.floor,b.floor),hi=height+std::max(a.floor,b.floor);
            const V intoLow=toB*(a.floor<b.floor?-1.f:1.f);
            for (Interval span:ClearSpans(edge.crossed))
            {
                const V q0=p0+tangent*span.from, q1=p0+tangent*span.to;
                const V f0=q0+intoLow*.1f;
                out(Ledge{{std::min(f0.x,q1.x),lo,std::min(f0.z,q1.z)},
                    {std::max(f0.x,q1.x),hi,std::max(f0.z,q1.z)},q0,q1,intoLow});
            }
            if (hi-lo>.76f) GuardSpans(out,p0,tangent,intoLow*-1.f,hi,edge);
        }
        if (std::abs(a.ceiling-b.ceiling)>1.e-3f)
        {
            V lo=p0-toB*.04f, hi=p1+toB*.04f;
            lo.y=height+std::min(a.ceiling,b.ceiling);
            hi.y=height+std::max(a.ceiling,b.ceiling)+.16f;
            out(Box{lo,hi,Finish::Wall,false});
        }
    }

    template<class Out>
    void BuildWallLine(EdgeKey key,const std::vector<WallSegment>& segments,Out& out) const
    {
        for (std::size_t k=0;k<segments.size();)
        {
            const auto& first=segments[k];
            float to=first.to;
            Wall wall{Point(key,first.from),Point(key,to),first.low,first.high};
            const auto append=[&](const WallSegment& segment)
            {
                for (Opening op:segment.openings) wall.openings.at(wall.count++)=op;
            };
            append(first);
            std::size_t end=k+1;
            while (end<segments.size() && std::abs(segments[end].from-to)<1.e-3f
                && std::abs(segments[end].low-first.low)<1.e-3f
                && std::abs(segments[end].high-first.high)<1.e-3f)
            {
                to=segments[end].to;
                append(segments[end]);
                ++end;
            }
            const bool before=k>0 && std::abs(segments[k-1].to-first.from)<1.e-3f;
            const bool after=end<segments.size() && std::abs(segments[end].from-to)<1.e-3f;
            wall.a=Point(key,first.from-(before?0.f:.08f));
            wall.b=Point(key,to+(after?0.f:.08f));
            out(wall);
            k=end;
        }
    }

public:
    const float height;
    explicit OfficePlate(float y) : height(y) {}
    void Fill(int i0,int j0,int i1,int j1,CellKind kind,float floor,float ceiling,int room)
    {
        for (int j=j0;j<=j1;++j)
            for (int i=i0;i<=i1;++i)
                cells[j][i]={kind,floor,ceiling,room};
    }
    void Dark(int i0,int j0,int i1,int j1)
    {
        for (int j=j0;j<=j1;++j)
            for (int i=i0;i<=i1;++i) cells[j][i].dark=true;
    }
    void NoLid(int i0,int j0,int i1,int j1)
    {
        for (int j=j0;j<=j1;++j)
            for (int i=i0;i<=i1;++i) cells[j][i].noLid=true;
    }
    void ForceWall(int i,int j,Side side) { At(Key(i,j,side)).forceWall=true; }
    void NoWall(int i,int j,Side side) { At(Key(i,j,side)).noWall=true; }
    void Open(int i,int j,Side side,float from,float to,float sill,float head)
    {
        At(Key(i,j,side)).openings.push_back({from,to,sill,head});
    }
    void Crossed(int i,int j,Side side,float from,float to)
    {
        At(Key(i,j,side)).crossed.push_back({from,to});
    }
    void AddRun(int i,int j,Side side,float from,float to)
    {
        Crossed(i,j,side,from,to);
        stairRuns.push_back({Key(i,j,side),{from,to}});
    }

    template<class Out>
    void Build(Out& out) const
    {
        for (int j=0;j<Depth;++j)
            for (int i=0;i<Width;++i)
            {
                const Cell c=cells[j][i];
                if (c.kind!=CellKind::Floor) continue;
                const float x=i*CellSize,z=j*CellSize,y=height+c.floor,lid=height+c.ceiling;
                out(Shell{lid,y});
                out(Box{{x,y-.05f,z},{x+CellSize,y,z+CellSize},Finish::Carpet});
                if (c.noLid || c.ceiling<=c.floor+.5f) continue;
                out(Box{{x,lid,z},{x+CellSize,lid+.16f,z+CellSize},Finish::Ceiling});
                if (!c.dark) out(Troffer{{x+1.5f,lid,z+1.5f+.30f},true,true,1.f,10.f});
            }
        std::array<std::array<std::vector<WallSegment>,Width+1>,2> walls;
        for (int axis=0;axis<=1;++axis)
        {
            const int lines=axis==0?Width+1:Depth+1, count=axis==0?Depth:Width;
            for (int line=0;line<lines;++line)
                for (int along=0;along<count;++along)
                    BuildEdge({axis,line,along},out,walls[axis][line]);
        }
        for (int axis=0;axis<=1;++axis)
            for (int line=0;line<=Width;++line)
                BuildWallLine({axis,line,0},walls[axis][line],out);
        for (const Run& run:stairRuns)
        {
            const auto ij=Neighbours(run.key);
            const auto a=Read(ij[0],ij[1]), b=Read(ij[2],ij[3]);
            if (std::abs(a.floor-b.floor)<1.e-3f) continue;
            const V center=Point(run.key,run.key.along*CellSize+(run.span.from+run.span.to)*.5f);
            out(Step{center,IntoB(run.key)*(b.floor>a.floor?1.f:-1.f),run.span.to-run.span.from,
                height+std::min(a.floor,b.floor),height+std::max(a.floor,b.floor)});
        }
    }
};

inline OfficePlate PlanPlate(int level)
{
    using K=CellKind;
    using S=Side;
    constexpr int Walk=1,Slot=2,Gallery=3,Boardroom=4,North=5;
    OfficePlate p(level*S1);
    if (level==0)
    {
        p.Fill(0,0,5,0,K::Floor,0.f,OfficeLid,Walk);
        p.Fill(0,1,0,4,K::Floor,0.f,OfficeLid,Walk);
        p.Fill(0,5,9,5,K::Floor,0.f,OfficeLid,Walk);
        p.Fill(1,1,5,4,K::Floor,PitFloor,OfficeLid,Walk);
        p.Fill(6,1,9,4,K::Floor,RaisedFloor,OfficeLid,Walk);
        p.Fill(9,3,9,4,K::Held,RaisedFloor,OfficeLid,Walk);
        p.Fill(6,0,9,0,K::Held,0.f,OfficeLid,Walk);
        p.Fill(0,6,5,7,K::Floor,0.f,L2,Slot);
        p.NoLid(1,1,5,4);
        p.Dark(0,6,5,7);
        for (int i=6;i<=9;++i)
        {
            p.ForceWall(i,4,S::North);
            p.ForceWall(i,0,S::North);
        }
        p.Open(6,4,S::North,.6f,2.4f,0.f,RaisedFloor+2.2f);
        p.AddRun(6,4,S::North,.6f,2.4f);
        p.Open(9,4,S::North,1.7f,2.9f,0.f,2.2f);
        p.Open(9,0,S::North,.6f,2.4f,RaisedFloor,RaisedFloor+2.2f);
        p.AddRun(0,4,S::East,.6f,3.f);
        p.AddRun(5,0,S::North,.6f,3.f);
        for (int i=0;i<=5;++i) p.NoWall(i,6,S::South);
        p.NoWall(5,6,S::East);
    }
    else if (level==1)
    {
        p.Fill(0,1,0,4,K::Floor,0.f,OfficeLid,Gallery);
        p.Fill(0,5,7,5,K::Floor,0.f,OfficeLid,Gallery);
        p.Fill(4,6,5,6,K::Floor,0.f,L2-S1,Gallery);
        p.Fill(5,7,5,7,K::Floor,0.f,L2-S1,Gallery);
        p.Fill(1,1,5,4,K::Void,0.f,0.f,-1);
        p.Fill(0,6,3,6,K::Void,0.f,0.f,-1);
        p.Fill(0,7,4,7,K::Void,0.f,0.f,-1);
        p.Fill(6,2,6,4,K::Floor,0.f,OfficeLid,Boardroom);
        p.Fill(7,2,7,4,K::Floor,.3f,OfficeLid,Boardroom);
        p.Fill(8,2,8,4,K::Floor,.6f,OfficeLid,Boardroom);
        for (int j=2;j<=4;++j)
        {
            p.AddRun(6,j,S::East,0.f,3.f);
            p.AddRun(7,j,S::East,0.f,3.f);
        }
        for (int j=2;j<=4;++j)
        {
            p.ForceWall(6,j,S::West);
            p.Open(6,j,S::West,.04f,2.96f,1.07f,OfficeLid-.02f);
        }
        p.Open(6,4,S::North,.8f,2.2f,0.f,2.2f);
        p.NoLid(4,6,5,6);
        p.NoLid(5,7,5,7);
        p.NoWall(5,6,S::East);
        p.NoWall(5,7,S::East);
        p.NoWall(5,7,S::North);
        p.Crossed(4,6,S::West,.05f,1.9f);
        p.Crossed(5,7,S::West,1.1f,2.95f);
    }
    else
    {
        p.Fill(0,5,7,5,K::Floor,0.f,OfficeLid,North);
        p.Fill(6,1,7,4,K::Floor,0.f,OfficeLid,North);
        p.Fill(0,6,0,6,K::Floor,0.f,L2-S2,North);
        p.Fill(0,7,1,7,K::Floor,0.f,L2-S2,North);
        p.Fill(1,1,5,4,K::Void,0.f,0.f,-1);
        p.Fill(1,6,5,6,K::Void,0.f,0.f,-1);
        p.Fill(2,7,5,7,K::Void,0.f,0.f,-1);
        p.NoLid(0,6,0,6);
        p.NoLid(0,7,1,7);
        p.NoWall(0,6,S::West);
        p.NoWall(0,7,S::West);
        p.NoWall(0,7,S::North);
        p.NoWall(1,7,S::North);
        p.Crossed(1,7,S::East,1.1f,2.95f);
    }
    // The separate B3 core owns this shared boundary on all storeys.
    p.NoWall(6,5,S::North);
    p.NoWall(7,5,S::North);
    return p;
}

// Source BuildStack: three enclosed faces and the finished edges between every open office plate.
inline constexpr std::array<Box,10> AtriumStackFaces{{
    {{3.f,OfficeLid,2.92f},{18.f,L2,3.08f},Finish::Wall},
    {{2.92f,S1+OfficeLid,3.f},{3.08f,L2,15.f},Finish::Wall},
    {{17.92f,OfficeLid,3.f},{18.08f,S1+OfficeLid,6.f},Finish::Wall},
    {{2.8f,OfficeLid,3.f},{3.f,S1,15.f},Finish::Wall},
    {{3.f,OfficeLid,15.f},{18.f,S1,15.2f},Finish::Wall},
    {{3.f,S1+OfficeLid,15.f},{18.f,S2,15.2f},Finish::Wall},
    {{18.f,OfficeLid,6.f},{18.2f,S1,15.f},Finish::Wall},
    {{18.f,S1+OfficeLid,3.f},{18.2f,S2,15.f},Finish::Wall},
    {{0.f,OfficeLid,17.8f},{18.f,S1,18.f},Finish::Wall},
    {{0.f,S1+OfficeLid,17.8f},{18.f,S2,18.f},Finish::Wall}
}};

template<class Out>
void FullPlates(Out&& out)
{
    out(PlateBoundary{0});
    PlanPlate(0).Build(out);
    for (int i=0;i<=5;++i)
        for (int j=6;j<=7;++j)
            out(Troffer{{3.f*i+1.5f,L2,3.f*j+1.5f+.30f},true,true,3.f,20.f});
    out(Box{{18.f,OfficeLid,0.f},{30.f,OfficeLid+.16f,3.f},Finish::Ceiling});
    for (int i=6;i<=9;++i) out(Troffer{{3.f*i+1.5f,OfficeLid,1.5f+.30f},false,true,1.f,10.f});
    out(Box{{27.f,OfficeLid,9.f},{30.f,OfficeLid+.16f,15.f},Finish::Ceiling});
    for (float z:{10.5f,13.5f}) out(Troffer{{28.5f,OfficeLid,z+.30f},false,true,1.f,10.f});

    out(PlateBoundary{1});
    PlanPlate(1).Build(out);
    for (int j=2;j<=4;++j)
        out(Storefront{{18.f,0.f,3.f*j+.04f},{18.f,0.f,3.f*j+2.96f},S1+1.07f,S1+OfficeLid-.02f,S1});
    out(GlassBarrier{{18.f,0.f,6.f},{18.f,0.f,15.f},S1+1.07f,S1+OfficeLid-.02f,.012f});
    out(Box{{12.f,S1-.3f,18.f},{18.f,S1-.05f,21.f},Finish::Slab});
    out(Box{{15.f,S1-.3f,21.f},{18.f,S1-.05f,24.f},Finish::Slab});

    out(PlateBoundary{2});
    PlanPlate(2).Build(out);
    out(Box{{0.f,S2-.3f,21.f},{6.f,S2-.05f,24.f},Finish::Slab});
    out(Box{{0.f,S2-.3f,18.f},{3.f,S2-.05f,21.f},Finish::Slab});
    for (const auto& Face:AtriumStackFaces) out(Face);
}

template<class Out>
void PitAndRaisedWays(Out&& out)
{
    out(Rail{{5.4f,PitFloor,12.55f},{3.f,0.f,12.55f},Guard::RakingGlass});
    out(Rail{{15.55f,PitFloor,5.4f},{15.55f,0.f,3.f},Guard::RakingGlass});
    out(Box{{27.f,0.f,9.f},{28.7f,RaisedFloor,15.f},Finish::Carpet});
    out(Box{{28.7f,0.f,9.f},{29.92f,RaisedFloor,9.88f},Finish::Carpet});
    out(Box{{28.7f,-.05f,13.48f},{29.92f,0.f,15.f},Finish::Carpet});
    out(Ramp{{29.31f,0.f,13.48f},{0.f,0.f,-1.f},1.22f,3.6f,RaisedFloor,.15f,Finish::Carpet});
    out(Box{{28.62f,RaisedFloor,9.88f},{28.7f,RaisedFloor+.1f,15.f},Finish::Carpet});
    out(Prism{{28.66f,0.f,9.9f},{28.66f,0.f,15.f},RaisedFloor+.86f,RaisedFloor+.9f,.04f,Finish::Stainless,false});
    for (float z:{10.2f,12.f,13.8f,14.8f})
        out(Prism{{28.66f,0.f,z-.02f},{28.66f,0.f,z+.02f},RaisedFloor,RaisedFloor+.9f,.04f,Finish::Stainless,false});
    out(Ramp{{18.f,0.f,1.5f},Right,3.f,9.f,RaisedFloor,.15f,Finish::Carpet});
    out(Box{{27.f,0.f,0.f},{30.f,RaisedFloor,3.f},Finish::Carpet});
}

struct OfficeStop { const char* name; Stop pose; };
inline constexpr std::array<OfficeStop,16> OfficeStops{{
    {"到达点：南边走道的栏板",{0,{4.5f,0.f,2.2f},{15.f,5.f,13.5f},30.f}},
    {"坑底：隔着隔板看交叉口",{1,{4.6f,PitFloor,8.15f},{10.05f,PitFloor+1.5f,8.15f},30.f}},
    {"坑底：隔着 1.35 米隔板看替身",{2,{5.f,PitFloor,3.6f},{10.05f,PitFloor+1.5f,8.15f},30.f}},
    {"坑底：隔着 1.52 米隔板看替身",{3,{15.1f,PitFloor,3.6f},{10.05f,PitFloor+1.5f,8.15f},30.f}},
    {"坑底：隔着 1.65 米隔板看替身",{4,{15.1f,PitFloor,12.7f},{10.05f,PitFloor+1.5f,8.15f},30.f}},
    {"坑底：隔着 2.16 米隔板看替身",{5,{5.8f,PitFloor,12.3f},{10.05f,PitFloor+1.5f,8.15f},30.f}},
    {"抬高地板",{6,{23.6f,RaisedFloor,9.f},{10.05f,PitFloor+1.2f,8.15f},30.f}},
    {"缓坡起点",{7,{18.6f,0.f,1.5f},{29.f,1.62f,1.5f},30.f}},
    {"二楼：玻璃会议室最高一级",{8,{25.6f,S1+.6f,10.5f},{14.f,S1+1.2f,10.5f},30.f}},
    {"二楼：西边画廊",{9,{1.5f,S1,9.f},{15.f,S1+.8f,9.f},30.f}},
    {"三楼：北边走廊看隔板阵",{10,{21.f,S2,17.2f},{21.f,S2+1.f,9.f},30.f}},
    {"窄长楼梯厅",StairStops[0]},
    {"三楼：往下看坑底的替身",{12,{10.5f,S2,16.2f},{10.05f,PitFloor,8.15f},70.f}},
    {"B7 缓坡脚下往上看",{13,{29.3f,0.f,14.6f},{29.3f,1.9f,9.5f},30.f}},
    {"B1 拱门里的两级台阶",{14,{19.5f,0.f,16.8f},{19.5f,1.4f,12.f},30.f}},
    {"B3 楼梯间，往上看第一段",StairStops[1]},
}};
}

