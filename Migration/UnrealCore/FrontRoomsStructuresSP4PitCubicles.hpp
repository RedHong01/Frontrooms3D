#pragma once

#include "FrontRoomsStructuresSP4Stairs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace frontrooms::structures::sp4::pit_cubicles
{
enum class Kit : std::uint8_t
{
    Panel152, Short152, Panel165, Panel135, Short135, Panel216, Short216,
    Post152, Post165, Post135, Post216
};

struct Asset
{
    const char* kit;
    bool lod0;
};

inline constexpr std::array<Asset,11> Assets{{
    {"Kit_CubiclePanel",true},{"Kit_CubiclePanelShort",true},{"Kit_CubiclePanelTall",true},
    {"Kit_CubiclePanel_1350",true},{"Kit_CubiclePanelShort_1350",true},
    {"Kit_CubiclePanel_2160",true},{"Kit_CubiclePanelShort_2160",true},
    {"Kit_PanelPost",false},{"Kit_PanelPostTall",false},{"Kit_PanelPost_1350",true},{"Kit_PanelPost_2160",true}
}};

enum class BodyKind : std::uint8_t { None, SourcePrism, AuthoredKit };
struct Placement
{
    Kit kit;
    V foot;
    float yaw;
    BodyKind bodyKind;
    V bodyCentre{};
    V bodySize{};
    V bodyForward{};
};

inline constexpr float Floor=-1.2f;
inline constexpr int PanelCount=44;
inline constexpr int PostCount=52;

struct Cluster
{
    float west,north,height;
    Kit panel,narrow,post;
    bool sourcePrism,singleCap;
};

inline constexpr std::array<Cluster,4> Clusters{{
    {6.2f,4.3f,1.35f,Kit::Panel135,Kit::Short135,Kit::Post135,true,false},
    {10.85f,4.3f,1.52f,Kit::Panel152,Kit::Short152,Kit::Post152,false,false},
    {10.85f,8.95f,1.65f,Kit::Panel165,Kit::Panel165,Kit::Post165,false,true},
    {6.2f,8.95f,2.16f,Kit::Panel216,Kit::Short216,Kit::Post216,true,false}
}};

inline Placement PrismPanel(Kit kit,V a,V b,float height)
{
    const V foot=(a+b)*.5f;
    const V d=b-a;
    const float yaw=std::abs(d.x)>std::abs(d.z)?0.f:90.f;
    const float span=std::sqrt(d.x*d.x+d.z*d.z);
    const float top=foot.y+height;
    const V box{foot.x,(foot.y+top)*.5f,foot.z};
    return {kit,foot,yaw,BodyKind::SourcePrism,box,{.06f,top-foot.y,span},{d.x/span,0.f,d.z/span}};
}

template<class Emit>
void Build(Emit&& out)
{
    constexpr V Arms[]{{1.f,0.f,0.f},{0.f,0.f,1.f},{-1.f,0.f,0.f},{0.f,0.f,-1.f}};
    for (const auto& cluster:Clusters)
    {
        const V centre{cluster.west+1.525f,Floor,cluster.north+1.525f};
        const auto post=[&](V at) { out(Placement{cluster.post,at,0.f,BodyKind::None}); };
        const auto panel=[&](V a,V b,bool shortPanel)
        {
            const V foot=(a+b)*.5f;
            const V d=b-a;
            const bool alongEast=std::abs(d.x)>std::abs(d.z);
            const float yaw=alongEast?0.f:90.f;
            const Kit kit=shortPanel?cluster.narrow:cluster.panel;
            if (cluster.sourcePrism)
            {
                // NEW 1.35 m and 2.16 m kits are render-only; Kit.Prism still uses the original span.
                out(PrismPanel(kit,a,b,cluster.height));
            }
            else
            {
                // The 1.52 and 1.65 family uses the BoxCollider authored on the imported prefabs.
                const V center{foot.x,foot.y+cluster.height*.5f,foot.z};
                const V size{shortPanel?.762f:1.524f,cluster.height,.064f};
                const V forward=alongEast?V{0.f,0.f,1.f}:Right;
                out(Placement{kit,foot,yaw,BodyKind::AuthoredKit,center,size,forward});
            }
        };
        post(centre);
        for (int i=0;i<4;++i)
        {
            const V end=centre+Arms[i]*1.525f;
            panel(centre,end,false);
            const V side=Arms[(i+1)%4]*.762f;
            if (cluster.singleCap) panel(end-side,end+side,false);
            else
            {
                panel(end,end+side,true);
                panel(end,end-side,true);
            }
            post(end);
            post(end+side);
            post(end-side);
        }
    }
}

inline constexpr float RaisedDeck=.3f;
inline constexpr int RaisedPanelCount=16;
inline constexpr int RaisedPostCount=10;
inline constexpr std::array<Kit,2> RaisedKits{Kit::Panel135,Kit::Post135};

template<class Emit>
void BuildRaised(Emit&& out)
{
    // BuildRaised -> RaisedBay uses a single full width turn at every arm.
    constexpr V Origins[]{{20.f,RaisedDeck,5.f},{24.4f,RaisedDeck,9.5f}};
    constexpr V Arms[]{{1.f,0.f,0.f},{0.f,0.f,1.f},{-1.f,0.f,0.f},{0.f,0.f,-1.f}};
    for (const V origin:Origins)
    {
        const V centre{origin.x+1.525f,origin.y,origin.z+1.525f};
        out(Placement{Kit::Post135,centre,0.f,BodyKind::None});
        for (int i=0;i<4;++i)
        {
            const V end=centre+Arms[i]*1.525f;
            const V tip=end+Arms[(i+1)%4]*1.524f;
            out(PrismPanel(Kit::Panel135,centre,end,1.35f));
            out(PrismPanel(Kit::Panel135,end,tip,1.35f));
            out(Placement{Kit::Post135,end,0.f,BodyKind::None});
        }
    }
}

inline constexpr int WestGalleryPanelCount=7;
inline constexpr int SouthRampPanelCount=6;
inline constexpr std::array<Kit,1> PanelRowKits{Kit::Panel152};

template<class Emit>
void BuildPanelRows(Emit&& out)
{
    const auto Panel=[&](V Foot,float Yaw,V BodyForward)
    {
        // Kit_CubiclePanel's real sidecar. Rows use the model's own box.
        out(Placement{Kit::Panel152,Foot,Yaw,BodyKind::AuthoredKit,
            Foot+V{0.f,.76f,0.f},{1.524f,1.52f,.064f},BodyForward});
    };
    for (int k=0;k<WestGalleryPanelCount;++k)
        Panel({.45f,S1,4.f+float(k)*1.524f+.762f},90.f,Right);
    for (int k=0;k<SouthRampPanelCount;++k)
    {
        const float X=19.8f+float(k)*1.524f+.762f;
        Panel({X,std::clamp((X-18.f)/9.f,0.f,1.f)*RaisedDeck,.45f},0.f,{0.f,0.f,1.f});
    }
}
}
