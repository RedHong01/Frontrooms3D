#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace frontrooms::migration::run_recede::light_leaves
{
    enum class Leave { Cut, Brownout, Tide };
    enum class Motion { Glide, Haul, Breath };
    enum class Model { Rigid, LetGo, Restack, Sparks };
    enum class Pocket { Carry, Long, Warm };
    enum class Reveal { Sweep, Overtake, Counted, None };
    enum class Restore { AsBuilt, Wash };
    enum class Lens { None, Tunnel, TunnelFlinch, TunnelWarp, TunnelBreath };
    enum class Living { Off, End, Corridor, Sees };
    enum class Phase { Armed, Tripped, Resetting };
    enum class Beat { Idle, Gate, Tell, Travel, Seat, Seated, Off, Haul };

    struct Option
    {
        Leave leave;
        Motion motion;
        Model model;
        Pocket pocket;
        Reveal reveal;
        Restore restore;
        Lens lens;
        Living wall;
        bool halo, grit, swallow, asBuilt;
        std::string_view name, shortName, instruction;
    };
    #include "FrontRoomsRunLightLeavesRows.inl"

    constexpr float Length=42.f, HalfWidth=1.42f, Ceiling=2.9f, CellLength=3.f;
    constexpr float TellTime=.25f, SeatTime=.35f, HeadWallHalf=.08f;
    constexpr float FrontSpeed=12.f, RampUp=.5f, RampDown=.5f, Cruise=8.f;
    constexpr float BreathPull=.25f, BreathEase=.6f, BreathLow=1.5f;
    constexpr float Pi=3.14159265358979323846f;
    inline float Unit(float x) { return std::clamp(x,0.f,1.f); }
    inline float Smooth(float x) { x=Unit(x); return x*x*(3.f-2.f*x); }

    struct Sample { float distance, speed, acceleration; };
    struct Ramps { float speed, up, down, cruiseTime; };

    inline Ramps Profile(float length,float cruise=Cruise,float up=RampUp,float down=RampDown)
    {
        cruise=std::max(.01f,cruise);
        up=std::max(0.f,up);
        down=std::max(0.f,down);
        float ramps=.5f*cruise*(up+down);
        if (ramps>length)
        {
            const float k=std::sqrt(length/ramps);
            cruise*=k; up*=k; down*=k; ramps=length;
        }
        return {cruise,up,down,(length-ramps)/cruise};
    }

    inline int BreathSurges(float length) { return length>=12.f?3:2; }
    inline float BreathTime(float length) { return static_cast<float>(BreathSurges(length))*(BreathPull+BreathEase); }

    inline float TravelTime(float length,bool breath)
    {
        if (breath) return BreathTime(length);
        if (length<=0) return 0;
        const auto fit=Profile(length);
        return fit.up+fit.cruiseTime+fit.down;
    }

    inline Sample Travel(float t,float length,bool breath)
    {
        if (t<=0 || length<=0) return {};
        if (!breath)
        {
            const auto [cruise,up,down,cruiseTime]=Profile(length);
            if (t<up) return {.5f*cruise*t*t/up,cruise*t/up,up>1e-4f?cruise/up:0.f};
            const float first=.5f*cruise*up;
            if (t<up+cruiseTime) return {first+cruise*(t-up),cruise,0};
            if (t<up+cruiseTime+down)
            {
                const float u=t-up-cruiseTime;
                return {first+cruise*cruiseTime+cruise*(u-.5f*u*u/down),
                    down>1e-4f?cruise*(1.f-u/down):0.f,down>1e-4f?-cruise/down:0.f};
            }
            return {length,0,0};
        }

        const int n=BreathSurges(length);
        const float fixed=.5f*(BreathPull+BreathEase)*BreathLow*static_cast<float>(n-1);
        const float peak=std::max(BreathLow+.1f,(length-fixed)/(.5f*static_cast<float>(n)*(BreathPull+BreathEase)));
        float distance=0;
        for (int j=0;j<2*n;++j)
        {
            const int surge=j/2;
            const bool pull=(j&1)==0;
            const float a=pull?(surge==0?0.f:BreathLow):peak;
            const float b=pull?peak:(surge==n-1?0.f:BreathLow);
            const float duration=pull?BreathPull:BreathEase;
            if (t<duration)
            {
                const float x=t/duration;
                return {std::min(length,distance+a*t+(b-a)*duration*(x*x*x-.5f*x*x*x*x)),
                    a+(b-a)*x*x*(3.f-2.f*x),(b-a)/duration*6.f*x*(1.f-x)};
            }
            distance+=.5f*(a+b)*duration;
            t-=duration;
        }
        return {length,0,0};
    }

    enum class Event
    {
        ShowUncovered, Place, LeaveGhost, QuietSeat, Done, StartRunway, NodKick, CloudOrLensTell, GritDrop, GritPuff
    };
    struct Signal { Event event; float value=0.f; bool moving=false; };
    struct Frame { float dt, clock, time, feet, angle; bool reduce; };

    class End
    {
    public:
        explicit End(float rest=27.f,float final=42.f):rest_(rest),final_(final),line_(rest) {}

        const Option& Pick() const { return Rows[pick_]; }
        const Option& Run() const { return Rows[run_]; }
        int PickIndex() const { return pick_; }
        int QueuedIndex() const { return queued_; }
        int RunIndex() const { return run_; }
        Phase CurrentPhase() const { return phase_; }
        Beat CurrentBeat() const { return beat_; }
        float Line() const { return line_; }
        bool Waiting() const { return waiting_; }
        bool HeadMoving() const { return moving_; }
        float Acceleration() const { return acceleration_; }
        float HeadSpeed() const { return headSpeed_; }
        bool Passive() const { return passive_; }
        bool LampsLive() const { return lamps_; }
        bool Receded() const { return receded_; }
        bool UsesHaul() const { return Pick().motion==Motion::Haul; }
        bool DoorCanOpen() const { return !moving_ && std::abs(line_-Length)<.01f; }

        template<class Emit> void Lines(Emit&& line) const
        {
            line(rest_);
            if (UsesHaul()) for(float z=rest_+6.f;z<final_-.01f;z+=CellLength) line(z);
            if(std::abs(final_-rest_)>.01f) line(final_);
        }

        void Select(bool back)
        {
            constexpr int n=static_cast<int>(Rows.size());
            queued_=(queued_+(back?-1:1)+n)%n;
            if (phase_==Phase::Armed && !IsMoving()) run_=pick_=queued_;
        }

        void Reset()  // Y. The owning frame restores doors, cell bits, bands, rails and light originals.
        {
            phase_=Phase::Armed;
            beat_=Beat::Idle;
            line_=rest_;
            beatClock_=takenAt_=acceleration_=headSpeed_=0;
            run_=pick_=queued_;
            waiting_=moving_=receded_=passive_=lamps_=breath_=false;
            secondClack_=pendingPuff_=false;
            breathKicked_=-1;
        }

        bool Trip(float feet)
        {
            phase_=Phase::Tripped;
            passive_=receded_ || IsMoving() || std::abs(line_-rest_)>.01f;
            if (passive_) return false;
            run_=pick_;
            breath_=false;
            takenAt_=std::max(0.f,rest_-std::clamp(feet,0.f,Length))/FrontSpeed;
            lamps_=true;
            waiting_=true;
            beat_=Run().motion==Motion::Haul?Beat::Haul:Beat::Gate;
            return true;
        }

        void Restrike()
        {
            phase_=Phase::Resetting;
            lamps_=passive_=false;
            waiting_=false;
            if (beat_==Beat::Gate || (beat_==Beat::Haul && !moving_)) beat_=Beat::Off;
        }

        void Rearmed()
        {
            phase_=Phase::Armed;
            lamps_=passive_=false;
            if (beat_==Beat::Gate || beat_==Beat::Off || beat_==Beat::Seated || (beat_==Beat::Haul && !moving_))
                beat_=Beat::Idle;
            pick_=queued_;
        }

        void UpdateHaul(float line,bool moving)
        {
            if (beat_!=Beat::Haul) return;
            line_=line;
            moving_=moving;
            waiting_=!moving && !receded_;
        }

        template<class Emit> void HaulSeat(float line,Emit&& emit)
        {
            if (beat_!=Beat::Haul) return;
            if (Run().grit) { pendingPuff_=true; puffLine_=line; }
            emit(Signal{Event::NodKick,35.f*.6f});
        }

        template<class Emit> void HaulDone(Emit&& emit)
        {
            if (beat_!=Beat::Haul) return;
            Finish(emit);
        }

        template<class Emit> void Tick(Frame frame,Emit&& emit)
        {
            acceleration_=headSpeed_=0.f;
            const auto place=[&](float z,bool sweepMoving)
            {
                line_=z;
                emit(Signal{Event::Place,z,sweepMoving});
            };
            if (pendingPuff_)
            {
                pendingPuff_=false;
                emit(Signal{Event::GritPuff,puffLine_});
            }
            switch (beat_)
            {
            case Beat::Gate:
            {
                if (phase_!=Phase::Tripped) break;
                const float drop=frame.reduce?.5f:.06f;
                const bool go=Run().swallow?frame.clock>=takenAt_+drop+.1f:
                    frame.angle<=35.f || frame.feet>=18.f;
                if (!go) break;
                waiting_=false;
                moving_=true;
                emit(Signal{Event::ShowUncovered,final_});
                beatClock_=0;
                secondClack_=false;
                emit(Signal{Event::NodKick,-20.f});
                beat_=Beat::Tell;
                breath_=Run().motion==Motion::Breath && !frame.reduce;
                breathKicked_=-1;
                emit(Signal{Event::CloudOrLensTell,frame.time});
                if (Run().grit) emit(Signal{Event::GritDrop,rest_});
                break;
            }
            case Beat::Tell:
            {
                beatClock_+=frame.dt;
                const float u=Unit(beatClock_/TellTime);
                const float clear=Unit((rest_-.08f-.35f-frame.feet)/.5f);
                place(rest_-.015f*clear*std::sin(Pi*u),false);
                if (!secondClack_ && u>=.5f)
                {
                    secondClack_=true;
                    emit(Signal{Event::NodKick,20.f});
                }
                if (beatClock_>=TellTime)
                {
                    beatClock_-=TellTime;
                    place(rest_,true);
                    emit(Signal{Event::LeaveGhost,rest_});
                    beat_=Beat::Travel;
                }
                break;
            }
            case Beat::Travel:
            {
                beatClock_+=frame.dt;
                const float length=final_-rest_;
                const float total=TravelTime(length,breath_);
                const Sample sample=Travel(beatClock_,length,breath_);
                acceleration_=sample.acceleration;
                headSpeed_=sample.speed;
                if (breath_)
                {
                    const int surge=static_cast<int>(std::floor(std::max(0.f,beatClock_)/(BreathPull+BreathEase)));
                    if (surge>breathKicked_ && surge<BreathSurges(length))
                    {
                        breathKicked_=surge;
                        emit(Signal{Event::NodKick,-20.f});
                    }
                }
                place(rest_+sample.distance,true);
                if (beatClock_>=total)
                {
                    beatClock_-=total;
                    place(final_,false);
                    emit(Signal{Event::QuietSeat,final_});
                    emit(Signal{Event::NodKick,35.f});
                    beat_=Beat::Seat;
                }
                break;
            }
            case Beat::Seat:
            {
                beatClock_+=frame.dt;
                const float u=Unit(beatClock_/SeatTime);
                place(final_+.03f*std::sin(Pi*u)*std::exp(-3.f*u),false);
                if (beatClock_>=SeatTime)
                {
                    place(final_,false);
                    Finish(emit);
                }
                break;
            }
            default: break;
            }
        }

    private:
        bool IsMoving() const
        {
            return beat_==Beat::Tell || beat_==Beat::Travel || beat_==Beat::Seat || (beat_==Beat::Haul && moving_);
        }

        template<class Emit> void Finish(Emit& emit)
        {
            moving_=waiting_=false;
            receded_=true;
            emit(Signal{Event::Done,final_});
            beat_=Beat::Seated;
            if (lamps_ && phase_==Phase::Tripped) emit(Signal{Event::StartRunway,final_});
        }

        float rest_,final_,line_;
        float beatClock_=0,takenAt_=0,puffLine_=0,acceleration_=0,headSpeed_=0;
        int pick_=0,queued_=0,run_=0,breathKicked_=-1;
        Phase phase_=Phase::Armed;
        Beat beat_=Beat::Idle;
        bool waiting_=false,moving_=false,receded_=false,passive_=false,lamps_=false,breath_=false,secondClack_=false,pendingPuff_=false;
    };

    struct Point { float x,y,z; };
    enum class Finish { StainlessSatin, GuideSlot };
    struct RailBox { Point minimum,maximum; Finish finish; bool collision=false; };

    template<class Emit> void RailGeometry(Emit&& box)
    {
        for (float sign : {-1.f,1.f})
        {
            box(RailBox{{sign*1.30f-.05f,2.845f,.16f},{sign*1.30f+.05f,2.895f,Length},Finish::StainlessSatin});
            for (float z=.75f;z<Length;z+=1.5f)
                box(RailBox{{sign*1.30f-.02f,2.895f,z-.02f},{sign*1.30f+.02f,Ceiling,z+.02f},Finish::StainlessSatin});
        }
        box(RailBox{{.94f,.0006f,27.f},{.96f,.0014f,Length},Finish::GuideSlot});
    }

    struct LeafPanel { float left,right,bottom,top,depth; };
    inline constexpr float LiteLeft=.1495f, LiteRight=.5305f, LiteBottom=1.1938f, LiteTop=1.5748f;
    inline constexpr std::array<LeafPanel,4> LeafPanels{{
        {.01f,LiteLeft,.01f,2.09f,.045f},{LiteRight,.99f,.01f,2.09f,.045f},
        {LiteLeft,LiteRight,.01f,LiteBottom,.045f},{LiteLeft,LiteRight,LiteTop,2.09f,.045f}
    }};
    inline constexpr Point LeafCollisionCenter{.5f,1.05f,0}, LeafCollisionSize{.98f,2.08f,.045f};
    inline constexpr Point GlassCenter{(LiteLeft+LiteRight)*.5f,(LiteBottom+LiteTop)*.5f,0};
    inline constexpr Point GlassSize{LiteRight-LiteLeft,LiteTop-LiteBottom,.012f};
    inline constexpr Point C42QuadCenter{GlassCenter.x,GlassCenter.y,-.026f};
    inline constexpr Point C42DriverCenter{GlassCenter.x,1.75f,.0725f}, C42DriverSize{.38f,.18f,.10f};
    inline constexpr std::array<float,3> C42SourceGamma{1.f,.96f,.88f};
    inline constexpr float C42SourceGain=2.4f;

    inline constexpr Point GoalHinge{-.5f,0,0}, GoalBarCenter{.5f,1.f,-.06f}, GoalBarSize{.8f,.05f,.05f};
    inline constexpr float GoalOpenYaw=-95.f;
    inline constexpr Point GoalUnitCenter(float boxCentreY) { return {0,boxCentreY-.0955f,-1.2f}; }
    struct GoalHead { Point aim; float outerFull,innerFull,range,sourcePower; bool cookie; };
    inline constexpr std::array<GoalHead,2> GoalHeads{{
        {{0,1.15f,-.05f},70,44,7,7,false},{{0,0,-.7f},90,60,6,3.5f,false}
    }};
    struct RemoteHead { float outerFull,innerFull,range,sourcePower; bool cookie; };
    inline RemoteHead Remote(bool positive,float minusTrim,float plusTrim)
    {
        return {100.f,96.f,11.f,10.f*std::max(0.f,1.f+(positive?plusTrim:minusTrim)),true};
    }
    inline constexpr std::string_view RemoteCookie="Surfaces/Textures/Cookie_SealedBeam_S";
}
