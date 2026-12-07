#pragma once

#include "FrontRoomsRunEndDreamRunGeometry.hpp"

#include <array>

namespace frontrooms::migration::dream_run {

enum class Piece { Floor, Trim, NearPlate, FarPlate, NearComb, FarComb };
enum class Finish { Field, Lane, Accent, Galvanized, SafetyYellow, Plenum, Stainless };

using Point = std::array<float,3>;

struct Hardware {
    template<class Sink>
    static void Generate(std::span<const Band> bands, float floorStart, float floorEnd, bool dress, Sink& sink) {
        if (bands.empty()) return;
        const float west=bands.front().west;
        const float east=bands.back().east;
        const float base=dress ? 0.f : .002f;
        if (dress) {
            for (const auto& band : bands) {
                const auto finish=static_cast<Finish>(band.finish);
                sink.Box(Piece::Floor,finish,{band.west,-.02f,floorStart},{band.east,0.f,StaticNear});
                sink.Box(Piece::Floor,finish,{band.west,-.02f,StaticFar},{band.east,0.f,floorEnd});
            }
        }

        sink.Box(Piece::Trim,Finish::Plenum,{west-.006f,-.07f,StaticNear},{east+.006f,-.025f,StaticFar});
        sink.Box(Piece::Trim,Finish::Galvanized,{west-.03f,base,Near-.06f},{west,base+.002f,Far+.06f});
        sink.Box(Piece::Trim,Finish::Galvanized,{east,base,Near-.06f},{east+.03f,base+.002f,Far+.06f});
        for (float z=Near+.3f; z<Far-.1f; z+=.6f)
            for (const float x : {west-.03f*.5f,east+.03f*.5f})
                sink.Box(Piece::Trim,Finish::Stainless,{x-.004f,base+.002f,z-.004f},{x+.004f,base+.002f+.0006f,z+.004f});

        constexpr float low=.003f, nose=.03f, paint=.06f;
        sink.Box(Piece::NearPlate,Finish::Galvanized,{-PlateHalf,-.07f,NearPlate},{PlateHalf,low,NearPlate+nose});
        const Point a{-PlateHalf,low,NearPlate},b{PlateHalf,low,NearPlate};
        const Point c{PlateHalf,CombTop,NearPlate+nose},d{-PlateHalf,CombTop,NearPlate+nose};
        const Point al{-PlateHalf,low,NearPlate+nose},bl{PlateHalf,low,NearPlate+nose};
        sink.Quad(Piece::NearPlate,Finish::Galvanized,{a,b,c,d},{0.f,nose,-(CombTop-low)});
        sink.Quad(Piece::NearPlate,Finish::Galvanized,{a,d,al,al},{-1.f,0.f,0.f});
        sink.Quad(Piece::NearPlate,Finish::Galvanized,{b,bl,c,c},{1.f,0.f,0.f});
        sink.Box(Piece::NearPlate,Finish::Galvanized,{-PlateHalf,-.07f,NearPlate+nose},{PlateHalf,CombTop,NearHinge});
        sink.Box(Piece::NearPlate,Finish::Galvanized,{-PlateHalf,-.07f,NearHinge},{west-.0005f,CombTop,NearTip});
        sink.Box(Piece::NearPlate,Finish::Galvanized,{east+.0005f,-.07f,NearHinge},{PlateHalf,CombTop,NearTip});
        sink.Box(Piece::NearPlate,Finish::SafetyYellow,{-PlateHalf,CombTop,NearHinge-paint},{PlateHalf,CombTop+.0006f,NearHinge});
        Detail(sink,Piece::NearPlate,NearPlate+nose,NearHinge-paint);
        sink.Collision(Piece::NearPlate,{0.f,(CombTop-.02f)*.5f,(NearPlate+NearTip)*.5f},
            {2.f*PlateHalf,CombTop+.02f,NearTip-NearPlate});

        sink.Box(Piece::FarPlate,Finish::Galvanized,{-PlateHalf,-.07f,FarHinge},{PlateHalf,CombTop,FarPlate});
        sink.Box(Piece::FarPlate,Finish::Galvanized,{-PlateHalf,-.07f,FarTip},{west-.0005f,CombTop,FarHinge});
        sink.Box(Piece::FarPlate,Finish::Galvanized,{east+.0005f,-.07f,FarTip},{PlateHalf,CombTop,FarHinge});
        sink.Box(Piece::FarPlate,Finish::SafetyYellow,{-PlateHalf,CombTop,FarHinge},{PlateHalf,CombTop+.0006f,FarHinge+paint});
        Detail(sink,Piece::FarPlate,FarHinge+paint,FarPlate);
        sink.Collision(Piece::FarPlate,{0.f,(CombTop-.02f)*.5f,(FarTip+FarPlate)*.5f},
            {2.f*PlateHalf,CombTop+.02f,FarPlate-FarTip});

        Comb(sink,Piece::NearComb,NearHinge,1.f,west,east);
        Comb(sink,Piece::FarComb,FarHinge,-1.f,west,east);
    }

    template<class Sink>
    static void Detail(Sink& sink,Piece piece,float start,float end) {
        for (const float x : {-.47f,.47f})
            sink.Box(piece,Finish::Plenum,{x-.0015f,CombTop,start+.004f},{x+.0015f,CombTop+.0005f,end-.004f});
        constexpr std::array across{-1.32f,-1.02f,-.70f,-.24f,.24f,.70f,1.02f,1.32f};
        for (const float z : {start+.05f,end-.05f})
            for (const float x : across)
                sink.Box(piece,Finish::Stainless,{x-.007f,CombTop,z-.007f},{x+.007f,CombTop+.0015f,z+.007f});
    }

    template<class Sink>
    static void Comb(Sink& sink,Piece piece,float hinge,float direction,float west,float east) {
        constexpr float root=.0065f,tip=.0035f,pitch=.025f;
        constexpr float bottom=.014f,tipTop=.018f;
        const float front=hinge+direction*.08f;
        const float end=front+direction*.10f;
        sink.Pivot(piece,{0.f,CombTop,hinge});
        sink.Box(piece,Finish::SafetyYellow,{west,-.03f,std::min(hinge,front)},{east,CombTop,std::max(hinge,front)});
        const int count=std::max(1,static_cast<int>(std::floor((east-west-2.f*root)/pitch))+1);
        float x=(west+east)*.5f-static_cast<float>(count-1)*.5f*pitch;
        for (int tooth=0; tooth<count; ++tooth,x+=pitch) {
            const Point rw{x-root,bottom,front},re{x+root,bottom,front};
            const Point tw{x-tip,bottom,end},te{x+tip,bottom,end};
            const Point rwT{x-root,CombTop,front},reT{x+root,CombTop,front};
            const Point twT{x-tip,tipTop,end},teT{x+tip,tipTop,end};
            sink.Quad(piece,Finish::SafetyYellow,{rwT,twT,teT,reT},{0.f,1.f,0.f});
            sink.Quad(piece,Finish::SafetyYellow,{rw,tw,twT,rwT},{-1.f,0.f,0.f});
            sink.Quad(piece,Finish::SafetyYellow,{re,reT,teT,te},{1.f,0.f,0.f});
            sink.Quad(piece,Finish::SafetyYellow,{tw,te,teT,twT},{0.f,0.f,direction});
        }
    }
};

}
