#pragma once

#include "FrontRoomsStructuresWellPlates.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace frontrooms::migration::structures_well
{
    enum class GuardStyle : std::uint8_t { None, HalfWall, TileWall, Glass, Rail, Mesh };

    struct PlateOpening
    {
        float from, to, low, high;
    };

    struct PlateWall
    {
        Level level;
        int axis;
        float at, from, to, low, high;
        std::vector<PlateOpening> openings;
    };

    struct PlateGuard
    {
        Level level;
        GuardStyle style;
        int axis;
        float at, from, to, floor;
    };

    struct PlateStepRun
    {
        Level level;
        int axis, upSign;
        float at, centre, width, low, high;
    };

    namespace edges
    {
        struct Span { float from, to; };

        struct Rule
        {
            bool openEdge = false;
            bool wall = false;
            bool step = false;
            GuardStyle guard = GuardStyle::None;
            std::vector<PlateOpening> openings;
            std::vector<Span> crossings;
        };

        constexpr int RuleStride = (Width + 1) * (Depth + 1);

        using Rules = std::array<Rule, 2 * RuleStride>;

        constexpr int Index(int axis, int line, int cell)
        {
            return axis * RuleStride + line * (Width > Depth ? Width : Depth) + cell;
        }

        inline Rule& On(Rules& Ruleset, int i, int j, char side)
        {
            const bool northSouth = side == 'N' || side == 'S';
            const int line = northSouth ? j + (side == 'N') : i + (side == 'E');
            return Ruleset[Index(northSouth, line, northSouth ? i : j)];
        }

        inline Rules SourceRules(Level Storey)
        {
            Rules Result{};
            const auto Wall = [&](int i, int j, char side) { On(Result,i,j,side).wall = true; };
            const auto Hole = [&](int i, int j, char side, float from, float to, float low, float high)
            {
                On(Result,i,j,side).openings.push_back({from,to,low,high});
            };
            for (int j = 3; j <= 5; ++j) On(Result,6,j,'E').openEdge = true;
            if (Storey == Level::Service)
            {
                On(Result,7,6,'S').openEdge = true;
                for (int j = 3; j <= 5; ++j) Wall(1,j,'E');
                for (int i = 2; i <= 4; ++i) { Wall(i,2,'N'); Wall(i,6,'S'); }
                Hole(3,2,'N',0.f,3.f,0.f,.3f);
                Hole(2,6,'S',1.5f,3.f,1.f,2.1f);
                Hole(3,6,'S',0.f,3.f,1.f,2.1f);
                Hole(4,6,'S',0.f,1.5f,1.f,2.1f);
                Hole(1,5,'N',1.f,2.f,0.f,2.1f);
                Hole(2,2,'W',1.f,2.f,0.f,2.1f);
            }
            else if (Storey == Level::Office)
            {
                for (int j = 3; j <= 5; ++j) Wall(5,j,'W');
                for (int i = 2; i <= 4; ++i)
                {
                    Wall(i,2,'N');
                    Hole(i,2,'N',.15f,2.85f,.1f,2.6f);
                }
                Hole(5,3,'W',.15f,2.85f,.1f,2.6f);
                Hole(5,4,'W',.15f,.6f,.1f,2.6f);
                Hole(5,4,'W',.75f,2.25f,0.f,2.2f);
                Hole(5,4,'W',2.4f,2.85f,.1f,2.6f);
                Hole(5,5,'W',.15f,2.85f,.1f,2.6f);
                for (char side : {'W','E'})
                {
                    auto& Edge = On(Result,3,6,side);
                    Edge.step = true;
                    Edge.crossings.push_back({0.f,3.f});
                }
                On(Result,1,4,'E').crossings.push_back({.75f,2.25f});
                Hole(4,1,'E',1.f,2.f,0.f,2.1f);
                Hole(4,6,'E',1.f,2.f,0.f,2.1f);
            }
            else
            {
                On(Result,7,2,'N').openEdge = true;
                On(Result,7,6,'S').openEdge = true;
                On(Result,3,2,'N').guard = GuardStyle::Glass;
                for (int j = 3; j <= 5; ++j)
                {
                    Wall(1,j,'E');
                    Hole(1,j,'E',.6f,2.4f,1.f,2.1f);
                }
                for (int i = 2; i <= 4; ++i) Wall(i,6,'S');
                for (const auto& Door : std::array{
                    std::array{3,6,int('S')}, std::array{2,2,int('W')}, std::array{2,2,int('S')},
                    std::array{3,1,int('S')}, std::array{5,1,int('E')}, std::array{6,3,int('N')},
                    std::array{5,5,int('N')}, std::array{0,3,int('S')}, std::array{0,4,int('N')},
                    std::array{0,5,int('N')}, std::array{1,6,int('E')}, std::array{4,6,int('E')}
                })
                    Hole(Door[0],Door[1],static_cast<char>(Door[2]),1.f,2.f,0.f,2.1f);
            }
            return Result;
        }

        inline bool Occupied(Cell Value)
        {
            return Value.kind == Kind::Floor || Value.kind == Kind::Held;
        }

        inline Cell At(const Plate& Layout, int i, int j)
        {
            return i >= 0 && i < Width && j >= 0 && j < Depth ? Layout.At(i,j) : Cell{};
        }

        inline std::vector<Span> Spans(const std::vector<Span>& Crossings)
        {
            std::vector<Span> spans{{0.f,CellSize}};
            for (const Span& Crossing : Crossings)
            {
                std::vector<Span> Remaining;
                for (const auto& Value : spans)
                {
                    if (Crossing.to <= Value.from || Crossing.from >= Value.to)
                        Remaining.push_back(Value);
                    else
                    {
                        if (Crossing.from > Value.from) Remaining.push_back({Value.from,Crossing.from});
                        if (Crossing.to < Value.to) Remaining.push_back({Crossing.to,Value.to});
                    }
                }
                spans = std::move(Remaining);
            }
            return spans;
        }

        struct WallSegment
        {
            float from, to, low, high;
            std::vector<PlateOpening> openings;
        };
    }

    template<class Emit>
    void EmitPlateEdges(const Storey& Story, Emit&& Out)
    {
        using namespace edges;
        constexpr float Tol = .001f, HalfWall = .08f;
        const auto& P = Story.plate;
        const auto Ruleset = SourceRules(Story.level);
        const auto DefaultGuard = Story.level == Level::Office ? GuardStyle::Glass :
            Story.level == Level::Level0 ? GuardStyle::HalfWall : GuardStyle::None;
        std::vector<PlateWall> Walls;
        std::vector<PlateStepRun> Steps;
        for (int Axis = 0; Axis < 2; ++Axis)
        {
            const int LineCount = 1 + (Axis == 0 ? Width : Depth);
            const int CellCount = Axis == 0 ? Depth : Width;
            for (int Line = 0; Line < LineCount; ++Line)
            {
                const float AtLine = Line * CellSize;
                std::vector<WallSegment> Segments;
                for (int Along = 0; Along < CellCount; ++Along)
                {
                    const Cell A = Axis == 0 ? At(P,Line-1,Along) : At(P,Along,Line-1);
                    const Cell B = Axis == 0 ? At(P,Line,Along) : At(P,Along,Line);
                    const bool OkA = Occupied(A), OkB = Occupied(B);
                    if (!OkA && !OkB) continue;
                    const Rule& RuleHere = Ruleset[Index(Axis,Line,Along)];
                    if (RuleHere.openEdge && !RuleHere.wall) continue;
                    const float From = Along * CellSize;
                    const bool bWall = RuleHere.wall || (OkA && OkB ? A.room != B.room :
                        (OkA ? B.kind : A.kind) == Kind::Outside);
                    if (bWall)
                    {
                        const float Low = OkA && OkB ? std::min(A.floor,B.floor) : (OkA ? A.floor : B.floor);
                        const float High = OkA && OkB ? std::max(A.ceiling,B.ceiling) : (OkA ? A.ceiling : B.ceiling);
                        WallSegment Value{From,From + CellSize,P.elevation + Low,P.elevation + High,{}};
                        for (const auto& Hole : RuleHere.openings)
                            Value.openings.push_back({From + Hole.from,From + Hole.to,P.elevation + Hole.low,P.elevation + Hole.high});
                        Segments.push_back(std::move(Value));
                    }
                    else if ((OkA && B.kind == Kind::Void) || (OkB && A.kind == Kind::Void))
                    {
                        const auto Style = RuleHere.guard == GuardStyle::None ? DefaultGuard : RuleHere.guard;
                        if (Style == GuardStyle::None) continue;
                        const float Floor = P.elevation + (OkA ? A.floor : B.floor);
                        const float Inset = AtLine + (OkA ? -HalfWall : HalfWall);
                        for (const auto& Span : Spans(RuleHere.crossings))
                            if (Span.to - Span.from >= .05f)
                                Out(PlateGuard{Story.level,Style,Axis,Inset,From + Span.from,From + Span.to,Floor});
                    }
                    else if (RuleHere.step && OkA && OkB && std::abs(A.floor - B.floor) >= Tol)
                    {
                        const Span Crossing = RuleHere.crossings.front();
                        Steps.push_back({Story.level,Axis,B.floor > A.floor ? 1 : -1,AtLine,
                            From + (Crossing.from + Crossing.to)*.5f,Crossing.to - Crossing.from,
                            P.elevation + std::min(A.floor,B.floor),P.elevation + std::max(A.floor,B.floor)});
                    }
                }

                for (std::size_t First = 0; First < Segments.size();)
                {
                    auto& Start = Segments[First];
                    float To = Start.to;
                    std::size_t Next = First + 1;
                    while (Next < Segments.size())
                    {
                        const auto& S = Segments[Next];
                        if (std::abs(S.from - To) >= Tol || std::abs(S.low - Start.low) >= Tol ||
                            std::abs(S.high - Start.high) >= Tol) break;
                        To = S.to;
                        ++Next;
                    }
                    const bool Before = First > 0 && std::abs(Segments[First - 1].to - Start.from) < Tol;
                    const bool After = Next < Segments.size() && std::abs(Segments[Next].from - To) < Tol;
                    const float From = Before ? Start.from : Start.from - HalfWall;
                    PlateWall Wall{Story.level,Axis,AtLine,From,After ? To : To + HalfWall,Start.low,Start.high,{}};
                    for (std::size_t i = First; i < Next; ++i)
                        for (const auto& Hole : Segments[i].openings)
                            Wall.openings.push_back({Hole.from - From,Hole.to - From,Hole.low,Hole.high});
                    Walls.push_back(std::move(Wall));
                    First = Next;
                }
            }
        }

        for (const auto& Wall : Walls) Out(Wall);
        for (const auto& Step : Steps) Out(Step);
    }
}
