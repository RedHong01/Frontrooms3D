#pragma once

#include "FrontRoomsRunLightLeaves.hpp"

#include <cstdint>

namespace frontrooms::migration::run_recede::light_leaves
{
    enum class RailContact { LeftTrolley, RightTrolley, FloorPin };

    struct RailSparkEmission
    {
        RailContact contact;
        std::uint32_t seed;
        int slot;
        float time,life,length;
        Point position,velocity; // District-local metres and metres per second, in Unity axes.
    };

    struct RailSpark
    {
        bool alive=false;
        float age=0.f;
        RailSparkEmission launch{};
        Point position{},velocity{};
    };

    class RailSparks
    {
    public:
        static constexpr int Capacity=64;
        static constexpr float MinimumSpeed=3.f;

        void BeginTell(bool sparks)
        {
            enabled_=sparks;
            credit_={};
        }

        void Reset()
        {
            particles_={};
            grit_={};
            BeginTell(false);
        }

        // The original grit and sparks share one incrementing spawn counter. Keep
        // the existing authored grit reservations for that counter, without drawing them.
        void ReserveGrit(float now,int count,float spread)
        {
            for (auto& mote:grit_)
            {
                if (count==0) break;
                if (mote.alive) continue;
                const auto h=++seed_;
                mote={true,now+spread*Hash(h,1),2.6f*(.8f+.4f*Hash(h,2))};
                --count;
            }
        }

        template<class Emit>
        void Advance(float now,float delta,Beat beat,float headSpeed,float line,bool reduce,Emit&& notify)
        {
            for (auto& mote:grit_)
                if (mote.alive && now-mote.birth>mote.life) mote.alive=false;

            const float dt=std::clamp(delta,0.f,.05f);
            if (enabled_ && !reduce && beat==Beat::Travel && headSpeed>MinimumSpeed)
            {
                constexpr std::array contacts{RailContact::LeftTrolley,RailContact::RightTrolley,RailContact::FloorPin};
                for (int i=0;i<static_cast<int>(contacts.size());++i)
                {
                    credit_[i]+=(i==2?15.f:30.f)*dt;
                    for (;credit_[i]>=1.f;credit_[i]-=1.f)
                        Spawn(contacts[i],now,headSpeed,line,notify);
                }
            }
            for (auto& particle:particles_)
            {
                if (!particle.alive) continue;
                particle.age+=dt;
                if (particle.age>particle.launch.life || reduce)
                {
                    particle.alive=false;
                    continue;
                }
                auto& v=particle.velocity;
                auto& p=particle.position;
                v.y-=9.81f*dt;
                p={p.x+v.x*dt,p.y+v.y*dt,p.z+v.z*dt};
                if (p.y<.004f)
                {
                    p.y=.004f;
                    v.y=-.3f*v.y;
                    v.x*=.5f;
                    v.z*=.5f;
                }
                p.x=std::clamp(p.x,-1.40f,1.40f);
            }
        }

        const std::array<RailSpark,Capacity>& Particles() const { return particles_; }

    private:
        struct GritReservation
        {
            bool alive=false;
            float birth=0.f,life=0.f;
        };

        static float Hash(std::uint32_t a,std::uint32_t b)
        {
            std::uint32_t h=(a*73856093u)^(b*19349663u)^0x9e3779b9u;
            h^=h>>16;
            h*=0x7feb352du;
            h^=h>>15;
            h*=0x846ca68bu;
            h^=h>>16;
            return static_cast<float>(h&0xffffffu)/16777216.f;
        }

        template<class Emit>
        void Spawn(RailContact contact,float now,float headSpeed,float line,Emit& notify)
        {
            for (int i=0;i<Capacity;++i)
            {
                if (particles_[i].alive) continue;
                const auto h=++seed_;
                const bool pin=contact==RailContact::FloorPin;
                const float side=contact==RailContact::LeftTrolley?-1.f:1.f;
                const Point seat=pin?Point{.95f,.012f,.02f}:Point{side*1.25f,2.86f,-.16f};
                const Point position{seat.x+(Hash(h,3)-.5f)*.03f,seat.y,line+seat.z};
                const Point velocity{
                    pin?(Hash(h,4)-.5f)*1.2f:-side*(.2f+Hash(h,4)),
                    pin?.3f+1.2f*Hash(h,5):-(.2f+1.3f*Hash(h,5)),
                    headSpeed*(.15f+.3f*Hash(h,7))-(.5f+1.5f*Hash(h,6))};
                const RailSparkEmission launch{contact,h,i,now,.35f*(.7f+.6f*Hash(h,1)),
                    .030f+(.060f-.030f)*Hash(h,2),position,velocity};
                particles_[i]={true,0.f,launch,position,velocity};
                notify(launch);
                return;
            }
        }

        std::array<RailSpark,Capacity> particles_{};
        std::array<GritReservation,96> grit_{};
        std::array<float,3> credit_{};
        std::uint32_t seed_=0;
        bool enabled_=false;
    };
}
