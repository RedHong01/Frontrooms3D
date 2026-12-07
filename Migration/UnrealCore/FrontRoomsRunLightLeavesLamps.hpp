#pragma once

#include "FrontRoomsRunLightLeaves.hpp"
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace frontrooms::migration::run_recede::light_leaves
{
    constexpr float Infinity=std::numeric_limits<float>::infinity();
    enum class Death { None, Quick, Brown, Reduced };
    enum class Strike { Dark, Turn, Pulse };

    struct Rgb { float r=0,g=0,b=0; };
    inline float Lerp(float a,float b,float k) { return a+(b-a)*Unit(k); }
    inline Rgb Lerp(Rgb a,Rgb b,float k) { return {Lerp(a.r,b.r,k),Lerp(a.g,b.g,k),Lerp(a.b,b.b,k)}; }
    inline float Srgb(float x) { return x<=.04045f?x/12.92f:std::pow((x+.055f)/1.055f,2.4f); }

    struct Strip
    {
        float white=0,red=0,lens=0,tube=0;
        Rgb whiteColor,redColor,lensColor,tubeColor;
        bool open=false;
    };
    inline Strip Blend(Strip a,Strip b,float k)
    {
        return {Lerp(a.white,b.white,k), Lerp(a.red,b.red,k), Lerp(a.lens,b.lens,k), Lerp(a.tube,b.tube,k),
            Lerp(a.whiteColor,b.whiteColor,k),Lerp(a.redColor,b.redColor,k),Lerp(a.lensColor,b.lensColor,k),
            Lerp(a.tubeColor,b.tubeColor,k),b.open};
    }

    struct Rig
    {
        float mainsDrop=.06f, headDelay=.35f, headRise=.18f, afterglow=.03f, afterglowTau=.5f;
        float reduced=.5f, redRise=.4f, redStart=.35f, frontSpeed=20.f;
        float pulseFirst=3.f,pulseFall=.06f,pulseHold=.10f,pulseRise=.4f;
        float lensPeak=2.6f,resetRiseStart=.45f,resetCellSeconds=.15f,resetRise=.4f;
    };

    struct StripAt { float line; bool open; Strip shown; };
    struct HeadAt { float line; bool open, goal; };

    struct StripTiming
    {
        Strip white;
        float leave=Infinity,dark=Infinity,strike=Infinity;
        Death death=Death::None;
        Strike how=Strike::Dark;
        bool ahead=false,seen=false,spared=false;
    };

    inline std::array<float,2> Leads(Pocket pocket,const Rig& rig,bool reduced,float forwardPace)
    {
        const float pace=std::max(0.f,forwardPace);
        const float rise=reduced?rig.reduced:rig.redRise;
        if(pocket==Pocket::Long) return {6.f+pace*rise,6.f+pace*rise};
        if(pocket==Pocket::Warm) return {(reduced?1.5f:.5f)+pace*rise,6.f+pace*(reduced?rig.reduced:rig.headRise)};
        return {1.5f+pace*rise,1.5f+pace*rise};
    }

    inline void Die(StripTiming& s,Leave leave,float distance,float forwardPace,bool reduced)
    {
        if(leave!=Leave::Brownout)
        {
            s.death=Death::None; s.dark=s.leave;
        }
        else if(reduced)
        {
            s.death=Death::Reduced; s.dark=s.leave+.8f;
        }
        else if(distance-forwardPace*.10f<=6.f)
        {
            s.death=Death::Quick; s.dark=s.leave+.12f+.04f;
        }
        else
        {
            s.death=Death::Brown; s.dark=s.leave+.45f+.08f;
        }
    }

    inline float Earliest(const StripTiming& s,const Rig& rig,bool reduced)
    {
        if(s.death!=Death::None)
            return s.death==Death::Reduced || reduced ? s.leave+std::max(1.f,.8f+.2f) : s.dark+rig.headDelay;
        return s.leave+(reduced?1.f:rig.headDelay);
    }

    inline void Trigger(StripTiming& s,const Rig& rig,bool reduced,float clock,float at,Strike how)
    {
        if(s.strike<=clock) return;
        float when=at;
        Strike kind=how;
        if(s.leave!=-Infinity)
        {
            if(s.leave<=at)
            {
                when=std::max(at,Earliest(s,rig,reduced));
                if(how==Strike::Pulse && when>at+1e-4f) kind=Strike::Dark;
            }
            else kind=Strike::Turn;
        }
        if(when>=s.strike) return;
        s.strike=when;
        s.how=kind;
        if(kind==Strike::Turn)
        {
            s.leave=Infinity;
            s.seen=true;
            s.spared=false;
            s.death=Death::None;
        }
    }

    inline float StrikeCurve(const Rig& rig,bool reduced,float t,Strike how)
    {
        if(t<0) return 0;
        if(reduced) return Smooth(t/std::max(.01f,rig.reduced));
        if(how==Strike::Turn) return Smooth(t/std::max(.01f,rig.redRise));
        if(how==Strike::Pulse) return 1;
        return rig.redStart+(1.f-rig.redStart)*Smooth(t/std::max(.01f,rig.redRise));
    }

    inline Strip Base(const StripTiming& s,const Rig& rig,bool reduced,float clock,Strip current)
    {
        if(s.leave==-Infinity)
        {
            current.white=current.red=current.lens=current.tube=0;
            return current;
        }
        const Strip w=s.white;
        if(clock<s.leave) return w;
        const float u=clock-s.leave;
        float level=0,amber=0,end=0;
        if(s.death==Death::None)
        {
            end=reduced?rig.reduced:rig.mainsDrop;
            level=reduced?1.f-Smooth(u/std::max(.01f,end)):Unit(1.f-u/std::max(.001f,end));
        }
        else
        {
            end=std::max(.01f,s.dark-s.leave);
            if(s.death==Death::Reduced)
            {
                amber=Smooth(u/.8f); level=1.f-amber;
            }
            else
            {
                const float sag=s.death==Death::Quick?.12f:.45f;
                const float drop=s.death==Death::Quick?.04f:.08f;
                if(u<sag)
                {
                    amber=Smooth(u/sag); level=1.f-(1.f-.30f)*amber;
                }
                else
                {
                    amber=1.f; level=.30f*Unit(1.f-(u-sag)/drop);
                }
            }
        }
        const float glow=u<=end?rig.afterglow:rig.afterglow*std::exp(-(u-end)/std::max(.01f,rig.afterglowTau));
        Strip out=w;
        out.white*=level; out.red*=level; out.tube*=level;
        out.lens*=Lerp(glow,1.f,level);
        if(s.death!=Death::None)
        {
            out.whiteColor=Lerp(w.whiteColor,{1.f,Srgb(.62f),Srgb(.32f)},amber);
            out.lensColor=Lerp(w.lensColor,{rig.lensPeak,.55f*rig.lensPeak,.25f*rig.lensPeak},amber);
        }
        return out;
    }

    struct RunwayTiming { Reveal reveal; float first=Infinity,end=Infinity,lightBack=Infinity; };

    class Chase
    {
    public:
        void Trip(const Option& row,float feet,float rest,float head,
                  std::span<const StripAt> strips,std::span<const HeadAt> heads)
        {
            row_=row;
            strips_.assign(strips.size(),{});
            heads_.assign(heads.size(),Infinity);
            held_.assign(heads.size(),false);
            const float front=std::clamp(feet,0.f,Length);
            float first=front;
            if(row.leave==Leave::Tide)
                for(const auto& lamp:strips)
                    if(lamp.open && lamp.line>=front && lamp.line<head) first=std::max(first,lamp.line);
            for(std::size_t i=0;i<strips.size();++i)
            {
                const auto& lamp=strips[i];
                auto& s=strips_[i];
                s.white=lamp.shown;
                s.ahead=!lamp.open || lamp.line>=front;
                if(!lamp.open) {s.leave=-Infinity;s.seen=true;}
                else if(s.ahead) s.leave=(row.leave==Leave::Tide ? first-lamp.line : lamp.line-front)/FrontSpeed;
            }
            const float near=row.pocket==Pocket::Carry?1.5f:6.f;
            for(std::size_t i=0;i<heads.size();++i)
                held_[i]=!heads[i].goal && !(heads[i].open && heads[i].line<=front+near);
            darkDoor_=row.swallow?std::max(0.f,rest-front)/FrontSpeed:Infinity;
            backDoor_=Infinity;
        }

        void Release() { row_.reset(); }

        void Carry(const Rig& rig,bool reduced,float clock,float feet,float pace,float wall,
                   std::span<const StripAt> strips,std::span<const HeadAt> heads)
        {
            if(!row_) return;
            pace=std::max(0.f,pace);
            const auto [lead,headLead]=Leads(row_->pocket,rig,reduced,pace);
            for(std::size_t i=0;i<strips_.size();++i)
            {
                auto& s=strips_[i];
                if(!s.ahead || s.strike<=clock) continue;
                const float line=strips[i].line;
                if(!s.seen && clock>=s.leave)
                {
                    s.seen=true;
                    if(reduced && feet+pace>=line-lead)
                    {
                        s.spared=true;
                        s.leave=Infinity;
                        if(!row_->asBuilt && line<wall) Trigger(s,rig,reduced,clock,clock,Strike::Turn);
                    }
                    else Die(s,row_->leave,line-feet,pace,reduced);
                }
                else if(s.spared && (!reduced || feet+pace*1.5f<line-lead))
                {
                    s.spared=false;
                    s.leave=clock;
                    Die(s,row_->leave,line-feet,pace,reduced);
                }
                if(feet>=line-lead && line<wall) Trigger(s,rig,reduced,clock,clock,Strike::Dark);
            }
            for(std::size_t i=0;i<heads_.size();++i)
                if(held_[i] && heads_[i]>clock && feet>=heads[i].line-headLead && heads[i].line<wall) heads_[i]=clock;
        }

        RunwayTiming StartRunway(const Rig& rig,bool reduced,int look,float clock,float finalSeat,float feet,float wall,float final,
                                 std::span<const StripAt> strips,std::span<const HeadAt> heads)
        {
            RunwayTiming out{row_?row_->reveal:Reveal::None};
            if(out.reveal==Reveal::Overtake && (reduced || look!=2)) out.reveal=Reveal::Sweep;
            if(out.reveal==Reveal::None) return out;
            const float from=std::clamp(feet,0.f,Length);
            const float first=std::max(rig.pulseFirst,finalSeat+1.f);
            const float entrance=strips.empty()?1.8f:strips[0].line;
            const float speed=std::max(.1f,rig.frontSpeed);
            const float inOrder=CellLength/.40f;
            const auto time=[&](float at)
            {
                if(out.reveal==Reveal::Overtake) return first+(at-entrance)/speed;
                return clock+std::max(0.f,at-from)/(out.reveal==Reveal::Counted?inOrder:speed);
            };
            for(std::size_t i=0;i<strips_.size();++i)
            {
                auto& s=strips_[i];
                if(!s.ahead || s.strike<=clock || strips[i].line>=wall) continue;
                const bool pulse=out.reveal==Reveal::Overtake;
                Trigger(s,rig,reduced,clock,time(strips[i].line)+(pulse?rig.pulseFall:0.f),
                    pulse?Strike::Pulse:Strike::Dark);
                out.first=std::min(out.first,s.strike);
            }
            for(std::size_t i=0;i<heads_.size();++i)
            {
                if(!held_[i] || heads_[i]<=clock || heads[i].line>=wall) continue;
                heads_[i]=std::min(heads_[i],time(heads[i].line));
                out.first=std::min(out.first,heads_[i]);
            }
            if(out.reveal==Reveal::Overtake)
                out.end=first+std::max(0.f,final-entrance)/speed+rig.pulseFall+rig.pulseHold+rig.pulseRise;
            else out.end=time(final)+(reduced?rig.reduced:rig.redRise);
            if(out.first>out.end) out.first=clock;
            if(row_->swallow) backDoor_=out.lightBack=clock+std::max(0.f,wall-1.2f-from)/speed;
            return out;
        }

        Strip SampleStrip(std::size_t index,const Rig& rig,bool reduced,float clock,float trippedSince,Strip today,Strip red) const
        {
            if(!row_ || index>=strips_.size() || !strips_[index].ahead) return today;
            const auto& s=strips_[index];
            Strip shown=Base(s,rig,reduced,clock,today);
            if(clock>=s.strike)
                shown=Blend(shown,today.open && clock>=trippedSince+.05f?today:red,
                    StrikeCurve(rig,reduced,clock-s.strike,s.how));
            shown.open=today.open;
            return shown;
        }

        float SampleHead(std::size_t index,const Rig& rig,bool reduced,float clock,float today,bool goal) const
        {
            if(!row_ || index>=heads_.size()) return today;
            if(goal) return row_->swallow?today*DoorLight(rig,reduced,clock):today;
            if(!held_[index]) return today;
            const float t=clock-heads_[index];
            if(t<0) return 0;
            const float u=Unit(t/std::max(.01f,reduced?rig.reduced:rig.headRise));
            return reduced?Smooth(u):u*u;
        }

        float DoorLight(const Rig& rig,bool reduced,float t) const
        {
            if(t<darkDoor_) return 1.f;
            const float u=t-darkDoor_;
            const float off=reduced?1.f-Smooth(u/std::max(.01f,rig.reduced)):Unit(1.f-u/std::max(.001f,rig.mainsDrop));
            if(t<backDoor_) return off;
            const float v=Unit((t-backDoor_)/std::max(.01f,reduced?rig.reduced:rig.headRise));
            return std::max(off,reduced?Smooth(v):v*v);
        }

        const StripTiming& Timing(std::size_t index) const { return strips_.at(index); }

    private:
        std::optional<Option> row_;
        float darkDoor_=Infinity,backDoor_=Infinity;
        std::vector<StripTiming> strips_;
        std::vector<float> heads_;
        std::vector<bool> held_;
    };
}
