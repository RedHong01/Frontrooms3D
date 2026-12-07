#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <variant>
#include <vector>

namespace frontrooms::migration::kit_row
{
    constexpr int Width=14, Rows=3;
    constexpr float Cell=3.f, Tall=5.4f, PlinthStep=.30f, Tread=.30f, Course=.15f;
    constexpr float WallThickness=.16f, Lid=.16f, GuardHeight=1.07f, GuardDrop=.76f;
    constexpr float Degrees=3.14159265358979323846f/180.f;

    struct Point
    {
        float x{},y{},z{};
        constexpr Point operator+(Point b) const { return {x+b.x,y+b.y,z+b.z}; }
        constexpr Point operator-(Point b) const { return {x-b.x,y-b.y,z-b.z}; }
        constexpr Point operator-() const { return {-x,-y,-z}; }
        constexpr Point operator*(float s) const { return {x*s,y*s,z*s}; }
        constexpr Point operator/(float s) const { return {x/s,y/s,z/s}; }
    };
    constexpr Point Up{0,1,0}, East{1,0,0}, Ahead{0,0,1}, Site{1536.f,0.f,-768.f};
    constexpr float Dot(Point a,Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
    constexpr Point Cross(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    inline float Length(Point p){return std::sqrt(Dot(p,p));}
    inline Point Unit(Point p) { const float l=Length(p); return l>1e-5f ? p/l : Point{}; }
    constexpr Point Min(Point a,Point b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
    constexpr Point Max(Point a,Point b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}

    enum class Hall { Level0=1, Tile=2 };
    enum class Guard { None, HalfWall, TileWall, Glass, Rail, Mesh };
    enum class Surface
    {
        Paper, Carpet, Ceiling, Oak, Concrete, Tile, Nosing, Cap, Trim, Fireproofing, Paint, Steel, Mesh, Glass, Rubber
    };
    enum class Kind { Outside, Floor, Void, Held };
    constexpr float HallZ(Hall h){return h==Hall::Tile?15.f:0.f;}
    constexpr float BelowY(Hall h){return h==Hall::Tile?-4.5f:-3.9f;}
    constexpr bool IsTiled(Hall h) { return h==Hall::Tile; }

    struct CellState { Kind kind{}; float floor{}, ceiling{}; int room=-1; };
    constexpr bool Occupied(CellState a) { return a.kind==Kind::Floor || a.kind==Kind::Held; }
    struct CellSlab { Point corner; float thickness; Surface finish; bool lid=false; };
    struct Lamp { Point position; };
    struct Wall { Point first, second; float floor,top; };
    struct Ledge { Point min,max,first,second,intoLow; };
    struct GuardRun { Point first,second; float floor; Guard style; float extendFirst{},extendSecond{}; };
    struct Section { Point first,second,into; float floor,thickness,depth; };
    struct SectionFace { Point first,second,outward; float bottom,top; };
    struct EdgeBar { Point first,second,outward; float height; };
    struct Flight { Point edge,up; float width,low,high; };
    struct Cheek { Point first,second; float height,lowFirst,lowSecond,thickness; };
    struct RakeGuard { Point first,second; float lowFirst,lowSecond; Guard style; };
    using Op=std::variant<CellSlab,Lamp,Wall,Ledge,GuardRun,Section,SectionFace,EdgeBar,Flight,Cheek,RakeGuard>;

    struct Stop { Point floor; float yaw,pitch; };
    inline Stop Look(Point feet,Point target,float limit=30.f)
    {
        const auto world=Site+feet;
        const auto d=(Site+target)-(world+Up*1.62f);
        const float flat2=d.x*d.x+d.z*d.z, flat=std::sqrt(flat2);
        return {world-Site,flat2>1e-6f?std::atan2(d.x,d.z)/Degrees:0.f,
            flat>1e-3f?std::clamp(-std::atan2(d.y,flat)/Degrees,-limit,limit):0.f};
    }
    inline std::array<Stop,6> Stops()
    {
        return {Look({1.5f,0,2.2f},{30.f,1.2f,7.5f}),Look({16.5f,0,1.2f},{16.5f,1.2f,7.5f}),
            Look({37.5f,0,2.35f},{37.5f,-3.9f,4.5f},60.f),
            Look({1.5f,0,17.2f},{30.f,1.2f,22.5f}),Look({16.5f,0,16.2f},{16.5f,1.2f,22.5f}),
            Look({37.5f,0,17.35f},{37.5f,-4.5f,19.5f},60.f)};
    }

    struct Profile
    {
        Hall hall;
        Guard voidGuard, ledgeGuard;
        Surface wall, floor, lid, cap;
        float depth, thick;
    };
    constexpr Profile Finish(Hall hall)
    {
        if (IsTiled(hall)) return {hall,Guard::Glass,Guard::TileWall,Surface::Tile,Surface::Tile,Surface::Tile,Surface::Cap,1.2f,.2f};
        return {hall,Guard::Rail,Guard::HalfWall,Surface::Paper,Surface::Carpet,Surface::Ceiling,Surface::Oak,1.f,.05f};
    }

    namespace detail
    {
        struct Edge { int axis,line,index; };
        struct Span { float from,to; };
        struct Run { Edge edge; Span pass; };
        struct GuardEdge { Guard style; float floor; Point into; };
        struct Walls { float first,last,low,high; };

        constexpr Edge OnSide(int i,int j,char side)
        {
            switch(side)
            {
            case 'W':return {0,i,j};
            case 'E':return {0,i+1,j};
            case 'S':return {1,j,i};
            default:return {1,j+1,i};
            }
        }

        struct Layout
        {
            const Profile finish;
            std::array<CellState,Width*Rows> cells{};
            std::array<std::array<Guard,(Width+1)*(Rows+1)>,2> style{};
            std::array<std::array<Span,(Width+1)*(Rows+1)>,2> passed{};
            std::vector<Run> runs;
            std::vector<Op> ops;

            explicit Layout(Hall hall):finish(Finish(hall))
            {
                cells.fill({Kind::Floor,0,Tall,1});
                for (int k=1;k<=6;++k)
                {
                    Set(2*k-1,2,{Kind::Floor,PlinthStep*k,Tall,1});
                    if (k<=5) RunAcross(OnSide(2*k-1,2,'S'),{.3f,1.5f});
                }
                Set(10,2,{Kind::Floor,PlinthStep*6,Tall,1});
                RunAcross(OnSide(10,2,'S'),{.3f,1.5f});
                RunAcross(OnSide(10,2,'W'),{1.5f,2.7f});
                Set(12,1,{Kind::Void,0,Tall,1});

                constexpr std::array<Guard,4> Carpet{Guard::HalfWall,Guard::Rail,Guard::Glass,Guard::Mesh};
                constexpr std::array<Guard,4> Tile{Guard::TileWall,Guard::Glass,Guard::Rail,Guard::TileWall};
                for (int k=3;k<=6;++k)
                    for (char side:{'S','W','E'})
                    {
                        if (k==5 && side=='E') continue;
                        const auto e=OnSide(2*k-1,2,side);
                        style[e.axis][Index(e)]=(IsTiled(hall)?Tile:Carpet)[k-3];
                    }
                if (IsTiled(hall))
                    for (int bay:{2,4,6}) Set(bay,2,{Kind::Held,0,Tall,1});
            }

            constexpr static int Index(Edge e) { return e.line*(e.axis==0?Rows+1:Width+1)+e.index; }
            void Set(int i,int j,CellState v){cells[i+j*Width]=v;}
            CellState At(int i,int j) const { return i>=0 && i<Width && j>=0 && j<Rows?cells[i+j*Width]:CellState{}; }
            std::array<CellState,2> Neighbours(Edge e) const
            {
                if (e.axis==0) return {At(e.line-1,e.index),At(e.line,e.index)};
                return {At(e.index,e.line-1),At(e.index,e.line)};
            }
            void RunAcross(Edge e,Span span)
            {
                passed[e.axis][Index(e)]=span;
                runs.push_back({e,span});
            }
            std::array<Point,2> Ends(Edge e) const
            {
                const float z=HallZ(finish.hall);
                Point start=e.axis==0?Point{e.line*Cell,0,z+e.index*Cell}:Point{e.index*Cell,0,z+e.line*Cell};
                return {start,start+(e.axis==0?Ahead:East)*Cell};
            }

            std::vector<Span> Spans(Edge e) const
            {
                const auto [from,to]=passed[e.axis][Index(e)];
                if (from==to) return {{0,Cell}};
                std::vector<Span> out;
                if (from>1e-4f) out.push_back({0,from});
                if (to<Cell-1e-4f) out.push_back({to,Cell});
                return out;
            }

            Guard Pick(Edge e,Guard fallback) const
            {
                const auto g=style[e.axis][Index(e)];
                return g==Guard::None ? fallback : g;
            }

            GuardEdge EdgeGuard(Edge e) const
            {
                if (e.line<0 || e.line>Width || e.index<0 || e.index>=Width) return {};
                const auto [a,b]=Neighbours(e);
                const bool occA=Occupied(a),occB=Occupied(b);
                const auto toB=e.axis==0?East:Ahead;
                if (occA && b.kind==Kind::Void) return {Pick(e,finish.voidGuard),a.floor,-toB};
                if (occB && a.kind==Kind::Void) return {Pick(e,finish.voidGuard),b.floor,toB};
                if (!occA || !occB || std::abs(a.floor-b.floor)<1e-3f || a.room!=b.room) return {};
                const auto g=Pick(e,std::abs(a.floor-b.floor)>GuardDrop?finish.ledgeGuard:Guard::None);
                return {g,std::max(a.floor,b.floor),a.floor<b.floor?toB:-toB};
            }

            static bool PostStyle(Guard g){return g==Guard::Rail || g==Guard::Mesh;}

            GuardEdge From(int gi,int gj,Point dir) const
            {
                const bool x=std::abs(dir.x)>.5f;
                const bool plus=x?dir.x>0.f:dir.z>0.f;
                const Edge e{x?1:0,x?gj:gi,(x?gi:gj)-(plus?0:1)};
                const auto guard=EdgeGuard(e);
                if (!PostStyle(guard.style)) return {};
                for (auto s:Spans(e))
                    if (s.to-s.from>=.05f && (plus?s.from<1e-4f:s.to>Cell-1e-4f)) return guard;
                return {};
            }

            bool Wraps(int gi,int gj,Point u,Point into) const
            {
                auto read=[&](Point p){return At(gi-(p.x<=0),gj-(p.z<=0));};
                const auto a=read(u+into), b=read(into-u), c=read(-u-into);
                return Occupied(b)&&a.room==b.room&&b.room==c.room&&
                    std::abs(b.floor-a.floor)<=1e-3f&&std::abs(b.floor-c.floor)<=1e-3f;
            }

            float Join(Point p,Point u,Point into,float floor) const
            {
                const int gi=int(std::nearbyint(p.x/Cell)),gj=int(std::nearbyint((p.z-HallZ(finish.hall))/Cell));
                const auto a=From(gi,gj,into);
                if (PostStyle(a.style)&&std::abs(a.floor-floor)<1e-3f&&Dot(a.into,u)>.5f) return -.08f;
                const auto b=From(gi,gj,-into);
                if (PostStyle(b.style)&&std::abs(b.floor-floor)<1e-3f&&Dot(b.into,u)<-.5f&&Wraps(gi,gj,u,into)) return .08f;
                return 0.f;
            }

            void Guards(Edge e,const std::array<Point,2>& p)
            {
                const auto [styleHere,floor,into]=EdgeGuard(e);
                if (styleHere==Guard::None) return;
                const auto dir=(p[1]-p[0])/Cell;
                const auto inset=into*(styleHere==Guard::TileWall?.1f:.08f);
                for (auto span:Spans(e))
                {
                    if (span.to-span.from<.05f) continue;
                    const bool join=PostStyle(styleHere);
                    const float a=join&&span.from<1e-4f?Join(p[0],dir,into,floor):0.f;
                    const float b=join&&span.to>Cell-1e-4f?Join(p[1],-dir,into,floor):0.f;
                    ops.emplace_back(GuardRun{p[0]+dir*span.from+inset,p[0]+dir*span.to+inset,floor,styleHere,a,b});
                }
            }

            void EdgesAndWalls()
            {
                std::array<std::array<std::vector<Walls>,Width+1>,2> lines;
                for (int axis=0;axis<2;++axis)
                for (int line=0;line<=(axis==0?Width:Rows);++line)
                for (int index=0;index<(axis==0?Rows:Width);++index)
                {
                    const Edge e{axis,line,index};
                    const auto [a,b]=Neighbours(e);
                    const bool occA=Occupied(a),occB=Occupied(b);
                    if (!occA&&!occB) continue;
                    const auto p=Ends(e);
                    if ((occA&&b.kind==Kind::Outside)||(occB&&a.kind==Kind::Outside))
                    {
                        const auto occupied=occA?a:b;
                        lines[axis][line].push_back({axis==0?p[0].z:p[0].x,axis==0?p[1].z:p[1].x,occupied.floor,occupied.ceiling});
                        continue;
                    }
                    const auto toB=axis==0?East:Ahead;
                    if (a.kind==Kind::Void||b.kind==Kind::Void)
                    {
                        const float floor=occA?a.floor:b.floor;
                        const auto into=occA?-toB:toB;
                        Guards(e,p);
                        if (!IsTiled(finish.hall))
                        {
                            ops.emplace_back(EdgeBar{p[0],p[1],-into,floor});
                            ops.emplace_back(SectionFace{p[0],p[1],-into,floor-finish.thick,floor-.012f});
                        }
                        ops.emplace_back(Section{p[0],p[1],into,floor,finish.thick,finish.depth});
                        continue;
                    }
                    if (std::abs(a.floor-b.floor)<=1e-3f) continue;
                    const auto intoLow=a.floor<b.floor?-toB:toB;
                    const float lo=std::min(a.floor,b.floor),hi=std::max(a.floor,b.floor);
                    const auto dir=(p[1]-p[0])/Cell;
                    for (auto span:Spans(e))
                    {
                        const auto q0=p[0]+dir*span.from,q1=p[0]+dir*span.to;
                        const auto f0=q0+intoLow*.1f;
                        ops.emplace_back(Ledge{Min(f0,q1)+Up*lo,Max(f0,q1)+Up*hi,q0,q1,intoLow});
                    }
                    Guards(e,p);
                }
                for (int axis=0;axis<2;++axis)
                for (int line=0;line<=(axis==0?Width:Rows);++line)
                {
                    const auto& list=lines[axis][line];
                    for (std::size_t i=0;i<list.size();)
                    {
                        auto [first,last,lo,hi]=list[i];
                        std::size_t j=i+1;
                        while (j<list.size() && std::abs(list[j].first-last)<1e-3f && std::abs(list[j].low-lo)<1e-3f &&
                            std::abs(list[j].high-hi)<1e-3f && (std::abs(list[j].low)>.01f)==(std::abs(lo)>.01f))
                            last=list[j++].last;
                        const float f=i>0&&std::abs(list[i-1].last-first)<1e-3f?first:first-WallThickness*.5f;
                        const float t=j<list.size()&&std::abs(list[j].first-last)<1e-3f?last:last+WallThickness*.5f;
                        const float at=(axis==0?0.f:HallZ(finish.hall))+line*Cell;
                        ops.emplace_back(axis==0?Wall{{at,0,f},{at,0,t},lo,hi}:Wall{{f,0,at},{t,0,at},lo,hi});
                        i=j;
                    }
                }
            }

            void BuildFlight(Run r)
            {
                const auto [a,b]=Neighbours(r.edge);
                const auto ends=Ends(r.edge);
                const bool x=r.edge.axis==0;
                const auto along=x?Ahead:East, cross=x?East:Ahead;
                const auto up=b.floor>a.floor?cross:-cross;
                const auto [from,to]=r.pass;
                const float lo=std::min(a.floor,b.floor),hi=std::max(a.floor,b.floor);
                ops.emplace_back(Flight{ends[0]+along*((from+to)*.5f),up,to-from,lo,hi});
                const int n=std::max(1,int(std::nearbyint((hi-lo)/Course)));
                const float riser=(hi-lo)/n;
                const float thick=finish.ledgeGuard==Guard::HalfWall?.16f:.2f;
                const int firstHigh=int(std::floor(GuardDrop/riser+1e-4f))+1;
                for (int side=0;side<2;++side)
                {
                    if (side==0?from<=.05f:to>=Cell-.05f) continue;
                    const float at=side==0?from-thick*.5f-.002f:to+thick*.5f+.002f;
                    auto top=ends[0]+along*at;
                    auto foot=top-up*((n-1)*Tread);
                    foot.y=lo+riser; top.y=hi;
                    ops.emplace_back(Cheek{foot,top,.12f,lo,lo,thick});
                    if (firstHigh>n-1) continue;
                    auto start=top-up*((n-firstHigh)*Tread);
                    start.y=lo+firstHigh*riser;
                    ops.emplace_back(RakeGuard{start,top,start.y+.12f,hi+.12f,finish.ledgeGuard});
                }
            }

            std::vector<Op> Build()
            {
                for (int j=0;j<Rows;++j)
                for (int i=0;i<Width;++i)
                {
                    const auto cell=At(i,j);
                    if (cell.kind!=Kind::Floor) continue;
                    const Point p{i*Cell,cell.floor,HallZ(finish.hall)+j*Cell};
                    ops.emplace_back(CellSlab{p,finish.thick,finish.floor});
                    ops.emplace_back(CellSlab{{p.x,cell.ceiling,p.z},Lid,finish.lid,true});
                    if (!IsTiled(finish.hall)) ops.emplace_back(Lamp{{p.x+Cell*.5f,cell.ceiling,p.z+Cell*.5f+.30f}});
                }
                EdgesAndWalls();
                for (const auto r:runs) BuildFlight(r);
                return std::move(ops);
            }
        };
    }

    inline std::vector<Op> Build(Hall hall) { return detail::Layout(hall).Build(); }
    inline constexpr std::array<int,3> HeldBayColumns{2,4,6};
}