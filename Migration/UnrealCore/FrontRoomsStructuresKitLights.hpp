#pragma once

#include "FrontRoomsStructuresKitRow.hpp"

namespace frontrooms::migration::kit_lights
{
    namespace Row=kit_row;
    using Row::Point;
    using Row::Up;
    using Row::Ahead;

    enum class Kind { L03, WallBox, DownFill };
    enum class Location { Plate, LowerLevel0, Level0Void, LowerTile, TileVoid, TileWalls, TileGrid };

    struct Fixture
    {
        Kind kind;
        Location location;
        Point mount, emitter, aim;
        Point fixtureForward, fixtureUp, body, lens;
        Point size, lensSize;
        Point lightTint, lensTint;
        float intensity, range, outer, inner;
        bool view;

        constexpr bool IsTroffer() const { return kind==Kind::L03; }
    };

    constexpr int District=8, FirstHubOrdinal=40;
    constexpr float LightDrop=.06f, PrimitiveInset=.05f, LensProud=.002f;
    constexpr float HousingL0Metres=16.f, SoilCullMetres=12.f;
    constexpr float TrofferLensScale=1.8f/2.2f;

    constexpr Fixture Troffer(Location where,Point mount,bool view,float scale=1.f,float range=10.f)
    {
        return {Kind::L03,where,mount,mount-Up*LightDrop,-Up,Ahead,Up,{},{},{},{},
            {1.f,.96f,.88f},{2.2f*TrofferLensScale,2.1f*TrofferLensScale,1.8f*TrofferLensScale},
            5.f*scale,range,162.f,96.f,view};
    }

    inline Fixture WallBox(Point wall,Point into)
    {
        constexpr float turn=30.f*Row::Degrees;
        const Point up=-into;
        const Point size{.50f,.28f,.22f};
        const auto mount=wall+into*.14f;
        return {Kind::WallBox,Location::TileWalls,mount,mount+up*(-.16f)+Up*PrimitiveInset,
            Up*std::cos(turn)+into*std::sin(turn),Up,up,mount-Up*(size.z*.5f),mount+Up*LensProud,
            size,{size.x*.86f,size.y*.8f,0.f},{.90f,.97f,1.f},{1.6f,1.7f,1.75f},6.f,10.f,110.f,70.f,true};
    }

    constexpr Fixture DownFill(Location where,Point mount,bool view,float range)
    {
        const Point size{.45f,.45f,.12f};
        return {Kind::DownFill,where,mount,mount-Up*PrimitiveInset,-Up,-Up,Ahead,mount+Up*(size.z*.5f),
            mount-Up*LensProud,size,{size.x*.86f,size.y*.8f,0.f},{.92f,.98f,1.f},{1.4f,1.5f,1.55f},2.2f,range,150.f,110.f,view};
    }

    template<class Emit>
    void Layout(Emit&& Out)
    {
        // KIT builds the Level0 plate, then Below, then the pool plate and its Below, then the hall's wall boxes/grid.
        for (const auto& Op:Row::Build(Row::Hall::Level0))
            if (const auto* Lamp=std::get_if<Row::Lamp>(&Op))
                Out(Troffer(Location::Plate,Lamp->position,true,1.6f,12.f));

        for (const auto Hall:{Row::Hall::Level0,Row::Hall::Tile})
        {
            const bool Tile=Row::IsTiled(Hall);
            const float Z=Row::HallZ(Hall), LowLid=-Row::Finish(Hall).depth-.002f;
            for (int i=0;i<3;++i)
            for (int j=0;j<3;++j)
            {
                if (i==1 && j==1) continue;
                const Point P{33.f+3.f*i+1.5f,LowLid,Z+3.f*j+1.5f};
                if (!Tile) Out(Troffer(Location::LowerLevel0,P+Ahead*.30f,false));
                else if ((i+j)%2==0) Out(DownFill(Location::LowerTile,P-Up*.07f,false,8.f));
            }
            if (Tile) Out(DownFill(Location::TileVoid,{37.5f,Row::Tall-.07f,Z+4.5f},true,11.f));
            else Out(Troffer(Location::Level0Void,{37.5f,Row::Tall,Z+4.5f+.30f},true,1.6f,12.f));
        }

        const float Z=Row::HallZ(Row::Hall::Tile);
        for (float X=3.f;X<Row::Width*3.f;X+=6.f)
        {
            Out(WallBox({X,3.4f,Z+.08f},Ahead));
            Out(WallBox({X+3.f,3.4f,Z+9.f-.08f},-Ahead));
        }
        for (float X=6.f;X<Row::Width*3.f;X+=9.f)
            Out(DownFill(Location::TileGrid,{X,Row::Tall-.07f,Z+3.5f},true,11.f));
    }
}