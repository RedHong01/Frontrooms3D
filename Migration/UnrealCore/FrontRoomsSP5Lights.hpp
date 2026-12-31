#pragma once

#include "FrontRoomsSP5Dry.hpp"

namespace frontrooms::migration::sp5_lights
{
    using namespace sp5_dry;

    enum class Circuit { Closet, CorridorStrip, DockStrip, DockArm, Battery, Sodium };
    struct Pose { Vec3 at,forward=Ahead,up=Up; };
    struct Lamp
    {
        Circuit circuit;
        Pose mount;
        Vec3 emitter,aim,tint;
        float outer,inner,intensity,range;
        bool view,forceShadow;
        bool twin=false;
    };

    inline constexpr Vec3 RunTint{.90f,.95f,1.f},Flood{1.f,.84f,.64f},Sodium{1.f,.55f,.22f};
    inline constexpr Vec3 DockTint{1.f,.95f,.85f};
    inline constexpr Vec3 RedTubeBounce{.40f,.045f,.05f}, RedTubeLinear{3.f,0.f,.012f};
    inline constexpr Vec3 PilotOn{2.6f,.2f,.1f}, PilotOff{.08f,.02f,.02f};

    constexpr float SoffitAt(float z)
    {
        if (z>=9.f && z<=9.6f) return 2.f;
        if (z>=18.f && z<=18.6f) return .8f;
        return FloorAt(z)+Clear;
    }

    inline Lamp Spot(Circuit circuit,Pose mount,Vec3 at,Vec3 direction,Vec3 tint,
        float outer,float inner,float strength,float range,bool view,bool shadow,bool twin=false)
    {
        // FrontRoomsStructuresKit.Lamp mounts its actual light .05 m forward.
        const Vec3 aim=Unit(direction);
        return {circuit,mount,at+aim*.05f,aim,tint,outer,inner,strength,range,view,shadow,twin};
    }

    inline Lamp Strip(Circuit circuit,Vec3 at,float pitch,float scale,float range,bool view,bool shadow)
    {
        const Vec3 forward{0.f,-std::sin(pitch),std::cos(pitch)};
        const Vec3 up{0.f,std::cos(pitch),std::sin(pitch)};
        return {circuit,{at,forward,up},at-up*.092f,-up,RunTint,172.f,124.f,5.5f*scale,range,view,shadow};
    }

    inline Vec3 HeadDirection(Vec3 aim) { return Unit(Unit(aim)-Up*.55f); }

    struct HeadHardware
    {
        Pose base;
        std::array<Pose,2> yokes,sealedBeams;
        Vec3 pilot;
    };

    inline HeadHardware HeadArt(Vec3 at,Vec3 aim,bool twin)
    {
        // One that hangs from a lid and looks straight down has no side to face: it stands square to the corridor.
        const bool down=aim.x*aim.x+aim.z*aim.z<=1e-6f;
        const Vec3 planar=down?Ahead:Unit(Vec3{aim.x,0.f,aim.z});
        const Vec3 direction=HeadDirection(aim);
        const Vec3 right=Cross(Up,planar);
        const Pose base{twin?at-Up*.1f:at-Up*.286f-planar*(down?0.f:.04f),planar,Up};
        HeadHardware parts{base,{},{},at-Up*.09f+Unit(aim)*.07f};
        for (int i=0;i<2;++i)
        {
            const Vec3 yoke=base.at+right*(i==0?.112f:-.112f)+Up*.201f+planar*.059f;
            parts.yokes[i]={yoke,planar,Up};
            parts.sealedBeams[i]={yoke+Up*.085f,direction,down?planar:Up};
        }
        return parts;
    }

    template<class Out>
    void Layout(Out&& out)
    {
        // BuildHead/ClosetLampNew happens before the two outside wall packs,
        // then BuildLamps emits eight slope strips, twelve dock strips and the heads.
        out(Spot(Circuit::Closet,{{-3.f,2.4f,1.5f}},{-3.f,2.25f,1.5f},-Up,
            RunTint,150.f,110.f,2.f,5.f,false,false));
        for (float x:{1.75f,7.25f})
        {
            const bool west=x<4.5f;
            const Vec3 mount{west?1.65f:7.35f,-3.64f+4.f,43.5f};
            const Vec3 normal=East*(west?1.f:-1.f);
            out(Spot(Circuit::Sodium,{mount,normal,Up},mount+normal*.15f,
                {4.5f-x,-3.2f,-3.5f},Sodium,90.f,60.f,240.f,16.f,true,true));
        }
        for (int k=0;k<9;++k)
        {
            if (k==4) continue;
            const float z=1.8f+3.f*k;
            const float pitch=std::atan((SoffitAt(z-.61f)-SoffitAt(z+.61f))/1.22f);
            out(Strip(Circuit::CorridorStrip,{0.f,SoffitAt(z)-.02f,z},pitch,k==3?.78f:1.f,10.f,true,false));
        }
        for (int i=0;i<3;++i)
            for (int j=0;j<4;++j)
                out(Strip(Circuit::DockStrip,{-1.5f+3.f*i+1.5f,DockCeil-.02f,27.f+3.f*j+1.5f},
                    0.f,1.f,14.f,false,j==3));
        const Vec3 dock{3.f,Dock+2.4f,32.8f+.0572f};
        out(Spot(Circuit::DockArm,{dock},dock+Vec3{.653f,-.118f,.993f},{0.f,-.4226f,.9063f},
            DockTint,60.f,40.f,4.f,10.f,true,false));

        const auto head=[&](Vec3 at,Vec3 aim,bool twin)
        {
            const Vec3 direction=HeadDirection(aim);
            // The mount here is the original authored head and aim, before the
            // two decorative sealed-beam models branch off its cabinet/plate.
            out(Spot(Circuit::Battery,{at,aim,Up},at+direction*.1f,direction,
                Flood,100.f,96.f,10.f,11.f,true,false,twin));
        };
        head({1.38f,FloorAt(3.3f)+2.20f,3.3f},{-1.f,-.45f,0.f},true);
        head({1.38f,-3.f+2.45f,25.8f},{-1.1f,-.2f,1.f},true);
        head({-1.38f,FloorAt(9.2f)+2.45f,9.2f},East,false);
        head({1.38f,FloorAt(15.f)+2.20f,15.f},{-1.f,-.45f,0.f},false);
        head({-1.38f,FloorAt(21.f)+2.45f,21.f},{.6f,0.f,-1.f},false);
        head({1.5f,Dock+2.45f,27.15f},Ahead,true);
        head({4.5f,Dock+2.45f,27.15f},Ahead,true);
        head({7.35f,Bay+2.45f,35.6f},{0.f,-.6f,-1.f},false);
        head({2.2f,Bay+2.45f,34.3f},{-1.f,-.6f,-.2f},false);

        // BuildShaft hangs these before all the others. They stand last so that every other lamp keeps its number.
        out(Strip(Circuit::CorridorStrip,{1.38f,4.2f,13.5f},0.f,5.f,10.f,true,false));
        head({-1.38f,4.3f,13.5f},East,false);
        head({0.f,6.45f,13.5f},-Up,false);
    }

    inline bool CircuitOn(Circuit circuit,const State& state)
    {
        switch (circuit)
        {
            case Circuit::Closet: case Circuit::Sodium: return true;
            case Circuit::Battery: return state.Tripped();
            case Circuit::DockStrip: return state.DockStripPowered();
            case Circuit::CorridorStrip: case Circuit::DockArm: return !state.Tripped();
        }
        return false;
    }
}
