#pragma once

#include "FrontRoomsStructuresSP6Dome.hpp"

#include <string_view>

namespace frontrooms::migration::sp6_dome_b
{
    using sp6_dome::Vec3;
    using sp6_dome::Normal;

    enum class Form { Spot, Point };
    struct Lamp
    {
        std::string_view name;
        int ordinal;
        Form form;
        Vec3 mount,aim,fixtureSize,emission;
        float diameter,outer,inner,intensity,range;
        bool forcedShadow=false,view=false;
    };
    struct Arm { Vec3 lower,upper; };

    inline constexpr Vec3 MetalHalide{.90f,.97f,1.f};
    inline constexpr Vec3 SpotLens{8.6f,9.3f,9.6f}, SoffitLens{7.4f,8.f,8.3f}, CornerLens{6.2f,6.7f,6.9f};
    inline constexpr Vec3 DiffuserCentre{1.5f,7.192f,43.5f}, DiffuserEmission{2.4f,2.55f,2.65f};
    inline constexpr float DiffuserDiameter=1.2f, DiffuserThickness=.004f, RoundLensThickness=.006f;

    // 57 through the A oculus; preserve Grotto 5, Casbah 20 and C8 5 original registrations.
    inline constexpr int FirstBOrdinal=57+5+20+5;
    constexpr bool AWallBox(int Ordinal) { return Ordinal==36 || Ordinal==37; }
    constexpr bool ASoffit(int Ordinal) { return Ordinal==38 || Ordinal==39; }
    constexpr bool SharedDomeLamp(int Ordinal) { return Ordinal>=43 && Ordinal<=56; }

    template<class EmitLamp,class EmitArm>
    void Build(EmitLamp&& Out,EmitArm&& Arms)
    {
        int Ordinal=FirstBOrdinal;
        constexpr Vec3 Down{0.f,-1.f,0.f}, Body{.11f,.11f,.16f};
        const auto Wall=[&](Vec3 Mount,Vec3 Target,Vec3 In,float Outer,float Inner,float Intensity,float Range,bool Forced=false)
        {
            const auto Aim=Normal(Target-Mount);
            Out(Lamp{"compact metal-halide wall spot (B)",Ordinal++,Form::Spot,Mount,Aim,Body,SpotLens,
                .09f,Outer,Inner,Intensity,Range,Forced,false});
            const auto Back=Mount-Aim*Body.z;
            constexpr float T=.0175f;
            if (std::abs(In.z)>.5f)
            {
                const float Face=In.z>0.f?36.15f-.01f:47.85f+.01f;
                Arms(Arm{{Back.x-T,Back.y-T,std::min(Face,Back.z)},{Back.x+T,Back.y+T,std::max(Face,Back.z)}});
            }
            else
            {
                const float Face=In.x>0.f?-2.85f-.01f:8.85f+.01f;
                Arms(Arm{{std::min(Face,Back.x),Back.y-T,Back.z-T},{std::max(Face,Back.x),Back.y+T,Back.z+T}});
            }
        };
        const auto Downlight=[&](std::string_view Name,Vec3 Mount,float Outer,float Inner,float Intensity,float Range,
            Vec3 Size,Vec3 Emission,float Diameter)
        {
            Out(Lamp{Name,Ordinal++,Form::Spot,Mount,Down,Size,Emission,Diameter,Outer,Inner,Intensity,Range});
        };

        Wall({4.5f,2.f,36.4f},{1.8f,-1.8f,38.2f},{0.f,0.f,1.f},76.f,40.f,7.f,9.f,true);
        Wall({-2.6f,2.f,40.5f},{-.6f,-1.8f,41.5f},{1.f,0.f,0.f},80.f,44.f,6.f,9.f);
        Downlight("compact soffit downlight (B)",{1.5f,.99f,46.5f},120.f,64.f,1.8f,6.5f,{.12f,.12f,.06f},SoffitLens,.1f);
        Downlight("compact soffit downlight (B)",{4.5f,.99f,45.f},120.f,64.f,1.8f,6.5f,{.12f,.12f,.06f},SoffitLens,.1f);
        Wall({8.6f,.5f,45.f},{6.3f,-1.8f,44.6f},{-1.f,0.f,0.f},78.f,42.f,3.f,7.f);
        Wall({0.f,.5f,47.6f},{0.f,-1.83f,45.2f},{0.f,0.f,-1.f},78.f,42.f,2.6f,7.f);
        Downlight("recessed downlight (B)",{7.8f,3.6f-.016f,46.8f},90.f,50.f,1.3f,4.f,{.15f,.15f,.04f},CornerLens,.12f);
        Downlight("recessed downlight (B)",{-1.8f,3.6f-.016f,46.8f},90.f,50.f,1.3f,4.f,{.15f,.15f,.04f},CornerLens,.12f);
        Out(Lamp{"oculus lightwell (B)",Ordinal,Form::Point,{1.5f,6.9f,43.5f},Down,{},{},0.f,0.f,0.f,1.1f,2.1f,false,true});
    }
}
