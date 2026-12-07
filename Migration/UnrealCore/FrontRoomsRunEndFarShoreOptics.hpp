#pragma once

#include "FrontRoomsRunEndFarShoreCatalog.hpp"
#include "FrontRoomsLampPerlin.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration::run_recede::far_shore
{
    inline constexpr Point SourceSite{1921.5f,0.f,-768.f};
    inline constexpr float LampLength=.265f, SwingDamping=.05f;
    inline constexpr float SwingMax=12.f, SwingReduced=4.f;
    inline constexpr int LampCount=5, BounceCount=2;
    inline constexpr int CookieSize=256;

    struct LightDrive
    {
        float swingZ=0.f,swingX=0.f,rateZ=0.f,rateX=0.f;
        float uncoverAt=-1.f,level=0.f;
        bool kicked=false;

        float Intensity() const { return 8.5f*level; }
    };

    class WorkLights
    {
    public:
        void Reset() { Lamps={}; Bounce={}; }

        void Tick(float dt,float time,float mouth,float speed,int lampCount,int bounceCount,bool reduced,bool seat)
        {
            const float w0=std::sqrt(9.81f/LampLength);
            const float maxSwing=reduced?SwingReduced:SwingMax;
            if (seat)
            {
                const float impulse=maxSwing*.3f;
                for (int k=0;k<lampCount;++k)
                    if (Lamps[k].kicked) Lamps[k].rateZ-=impulse*w0*(.7f+.3f*Hash01(k,41));
            }
            dt=std::min(dt,.05f);
            const float drift=(reduced?.12f:.5f)*w0*w0;
            const int steps=std::max(1,static_cast<int>(std::ceil(dt/.01f)));
            const float h=dt/static_cast<float>(steps);
            for (int k=0;k<lampCount;++k)
            {
                auto& lamp=Lamps[k];
                const float open=WorkLampUncover(mouth,WorkHook(k).z);
                if (open>0.f && lamp.uncoverAt<0.f) lamp.uncoverAt=time;
                lamp.level=reduced?(lamp.uncoverAt<0.f?0.f:Smooth((time-lamp.uncoverAt)/.5f)):open;
                if (!lamp.kicked && open>.5f)
                {
                    lamp.kicked=true;
                    const float push=maxSwing*std::clamp(std::abs(speed)/Cruise,0.f,1.f);
                    lamp.rateZ+=push*w0*(.85f+.3f*Hash01(k,43));
                    lamp.rateX+=push*w0*.35f*(Hash01(k,47)-.5f);
                }
                const float seed=Hash01(k,31)*100.f;
                const float nz=(lamps::UnityPerlin(time*.3f,seed)-.5f)*2.f*drift;
                const float nx=(lamps::UnityPerlin(seed,time*.27f)-.5f)*2.f*drift*.6f;
                for (int s=0;s<steps;++s)
                {
                    lamp.rateZ+=(-w0*w0*lamp.swingZ-2.f*SwingDamping*w0*lamp.rateZ+nz)*h;
                    lamp.rateX+=(-w0*w0*lamp.swingX-2.f*SwingDamping*w0*lamp.rateX+nx)*h;
                    lamp.swingZ+=lamp.rateZ*h;
                    lamp.swingX+=lamp.rateX*h;
                }
                lamp.swingZ=std::clamp(lamp.swingZ,-maxSwing*1.15f,maxSwing*1.15f);
                lamp.swingX=std::clamp(lamp.swingX,-maxSwing*.6f,maxSwing*.6f);
            }
            for (int k=0;k<BounceCount;++k)
            {
                float sum=0.f;
                int count=0;
                for (int j=0;j<lampCount;++j)
                {
                    if (std::abs(WorkHook(j).z-BounceLamp(k).origin.z)>3.1f) continue;
                    sum+=Lamps[j].level;
                    ++count;
                }
                Bounce[k]=k<bounceCount && count>0?1.8f*sum/static_cast<float>(count):0.f;
            }
        }

        std::array<LightDrive,LampCount> Lamps;
        std::array<float,BounceCount> Bounce{};
    };

    inline float DeltaAngle(float current,float target)
    {
        const float angle=target-current;
        const float repeat=std::clamp(angle-std::floor(angle/360.f)*360.f,0.f,360.f);
        return repeat>180.f?repeat-360.f:repeat;
    }

    inline std::array<std::uint8_t,CookieSize*CookieSize> CageCookie()
    {
        constexpr float ToRad=std::numbers::pi_v<float>/180.f,ToDeg=180.f/std::numbers::pi_v<float>;
        const float tanEdge=std::tan(70.f*ToRad);
        const float ringR=std::tan(43.6f*ToRad)/tanEdge;
        const float hubR=std::tan(5.3f*ToRad)/tanEdge;
        std::array<std::uint8_t,CookieSize*CookieSize> bytes{};
        for (int y=0;y<CookieSize;++y)
            for (int x=0;x<CookieSize;++x)
            {
                const float u=(x+.5f)/CookieSize-.5f,v=(y+.5f)/CookieSize-.5f;
                const float r=std::sqrt(u*u+v*v)*2.f;
                const float phi=std::atan2(v,u)*ToDeg;
                const float off=std::cos(std::atan(r*tanEdge));
                float level=r>=1.f?0.f:Smooth((1.f-r)/.14f)*(.45f+.55f*off*off);
                float wire=0.f;
                for (int w=0;w<6;++w)
                {
                    const float angle=DeltaAngle(phi,30.f+60.f*w);
                    wire=std::max(wire,std::exp(-(angle*angle)/2.25f));
                }
                wire*=Smooth((r-ringR+.02f)/.05f);
                const float ring=std::exp(-((r-ringR)*(r-ringR))/(.02f*.02f))*.3f;
                float spoke=0.f;
                if (r<ringR+.01f)
                    for (int w=0;w<3;++w)
                    {
                        const float a=(30.f+60.f*w)*ToRad;
                        const float p=std::abs(-u*std::sin(a)+v*std::cos(a))*2.f;
                        spoke=std::max(spoke,std::exp(-(p*p)/(.006f*.006f))*.18f);
                    }
                const float hub=r<hubR?.12f:r<hubR*1.6f?.12f*(1.f-(r-hubR)/(hubR*.6f)):0.f;
                level*=1.f-.5f*wire;
                level*=1.f-std::max(ring,std::max(spoke,hub));
                // Pixel value always non-negative. Implement Unity's ties-to-even
                // without relying on the host floating-point rounding mode.
                const float px=level*255.f,low=std::floor(px);
                const int whole=static_cast<int>(low);
                const float frac=px-low;
                bytes[y*CookieSize+x]=static_cast<std::uint8_t>(std::clamp(
                    whole+(frac>.5f || (frac==.5f && (whole&1))),0,255));
            }
        return bytes;
    }

    struct Colour { float r,g,b; };
    struct GapSH { Colour constant,vertical,quadraticAcross,quadraticUp; };

    inline float GammaRoundTrip(float value)
    {
        const float encoded=value<=.0031308f?12.92f*value:1.055f*std::pow(value,1.f/2.4f)-.055f;
        return encoded<=.04045f?encoded/12.92f:std::pow((encoded+.055f)/1.055f,2.4f);
    }

    inline GapSH GapProbe()
    {
        // Measured Unity 6000.6.3f1 basis from FrontRoomsZoneLook.cs.
        constexpr float basis[3][4]={
            {.166666657f,.272165477f,-.02604167f,-.07812499f},
            {.6666666f,0.f,.05208331f,.156249985f},
            {.166666657f,-.272165477f,-.02604167f,-.07812499f}};
        constexpr float scale[]={.03f,.07f,.11f};
        constexpr float tint[]={1.f,.78f,.55f};
        float coefficients[3][4]{};
        for (int channel=0;channel<3;++channel)
        {
            float sh[4]{};
            for (int i=0;i<3;++i)
            {
                const float value=GammaRoundTrip(tint[channel]*scale[i]);
                for (int k=0;k<4;++k) sh[k]+=value*basis[i][k];
            }
            const float third=3.f*sh[2];
            coefficients[channel][0]=(sh[0]-sh[2])+third;
            coefficients[channel][1]=sh[1];
            coefficients[channel][2]=sh[3]-third;
            coefficients[channel][3]=-sh[3]-third;
        }
        const auto Rgb=[&](int n) { return Colour{coefficients[0][n],coefficients[1][n],coefficients[2][n]}; };
        return {Rgb(0),Rgb(1),Rgb(2),Rgb(3)};
    }

    // UVs metres from the authored SP7 world zero, frozen at the island's rest pose.
    // Macro wear is sampled independently from the live position.
    struct MetreUv { float u,v; };
    inline constexpr MetreUv RestUv(Point p,Point normal)
    {
        p={p.x+SourceSite.x,p.y+SourceSite.y,p.z+SourceSite.z};
        if (normal.y>0.f) return {p.x,-p.z};
        if (normal.y<0.f) return {p.x,p.z};
        if (normal.x>0.f) return {-p.z,p.y};
        if (normal.x<0.f) return {p.z,p.y};
        return {normal.z>0.f?p.x:-p.x,p.y};
    }
}
