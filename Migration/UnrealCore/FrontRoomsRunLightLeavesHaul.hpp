#pragma once

#include "FrontRoomsRunRecede.hpp"
#include <optional>

namespace frontrooms::migration::run_recede::light_leaves
{
    // The HAUL rows use the Scene 4 frame's stepped recede. Its source phase advances
    // at most once per frame, including the step from dwell into the keep-away glide.
    class Haul
    {
    public:
        struct Frame
        {
            float delta, alarmClock, feet, angle;
            bool today, reduce;
            std::optional<Body> bodyForNextTravel{};
        };

        struct Advance
        {
            bool tell=false, leave=false, seat=false, done=false, sweepMoving=false;
            float from=0.f, to=0.f;
        };

        Haul(float rest,float final,Body body)
            : rest_(rest),final_(final),body_(body),line_(rest)
        {
            float from=rest;
            steps_.push_back({0.f,from,from+6.f,.25f,body==Body::Restack?1.1f:.75f,
                body==Body::Restack?.20f:.15f,.20f,2,false});
            from+=6.f;
            for (;from+3.f<final-.01f;from+=3.f)
                steps_.push_back({0.f,from,from+3.f,.15f,body==Body::Restack?.8f:.5f,
                    body==Body::Restack?.20f:.15f,.20f,1,false});
            steps_.push_back({0.f,from,final,.25f,body==Body::Restack?1.f:.9f,.35f,0.f,1,true});
        }

        static bool HeadsReady(float rest,float clock,bool today,bool reduce)
        {
            const float headsUp=reduce?.25f+.5f:.35f+.004f*rest+.18f;
            return !today || clock>=headsUp;
        }

        float Line() const { return line_; }
        bool Running() const { return beat_!=Beat::Waiting && beat_!=Beat::Done; }
        const Pose& RestackPose() const { return restack_; }
        const Step* RestackStep() const
        {
            return travelBody_==Body::Restack && restack_.phase==run_recede::Phase::Travel ? &steps_[index_] : nullptr;
        }

        Advance Tick(Frame frame)
        {
            if (beat_==Beat::Done) return {};
            if (beat_==Beat::Waiting)
            {
                if (!HeadsReady(rest_,frame.alarmClock,frame.today,frame.reduce) ||
                    (frame.angle>35.f && frame.feet<18.f)) return {};
                beat_=Beat::Tell;
            }

            clock_+=frame.delta;
            const Step& step=steps_[index_];
            Advance work{false,false,false,false,false,step.from,step.to};
            restack_={line_};
            switch (beat_)
            {
                case Beat::Tell:
                {
                    work.tell=!told_;
                    told_=true;
                    line_=step.from-.015f*std::sin(Pi*Progress(clock_,step.tell));
                    if (clock_>=step.tell)
                    {
                        clock_-=step.tell;
                        beat_=Beat::Travel;
                        told_=false;
                        work.leave=true;
                        travelBody_=frame.bodyForNextTravel.value_or(body_);
                        restack_={step.from,0.f,run_recede::Phase::Travel,index_,0.f};
                    }
                    break;
                }
                case Beat::Travel:
                {
                    line_=step.from+(step.to-step.from)*Trapezoid(Progress(clock_,step.travel),Ramp/std::max(.01f,step.travel));
                    work.sweepMoving=true;
                    if (clock_>=step.travel)
                    {
                        clock_-=step.travel;
                        beat_=Beat::Seat;
                        work.seat=true;
                    }
                    else restack_={line_,0.f,run_recede::Phase::Travel,index_,clock_};
                    break;
                }
                case Beat::Seat:
                {
                    const float u=Progress(clock_,step.seat);
                    const float amp=step.final?.03f:.015f;
                    line_=step.to+amp*std::sin(Pi*u)*std::exp(-3.f*u);
                    if (clock_>=step.seat)
                    {
                        clock_-=step.seat;
                        line_=step.to;
                        beat_=step.final?Beat::Done:Beat::Dwell;
                        work.done=step.final;
                    }
                    break;
                }
                case Beat::Dwell:
                    line_=step.to;
                    if (step.to-frame.feet<12.f && final_-step.to>.01f)
                    {
                        glideFrom_=step.to;
                        glideTime_=(final_-step.to)/6.f+Ramp;
                        clock_=0.f;
                        beat_=Beat::Glide;
                        work.from=glideFrom_;
                        work.to=final_;
                        work.tell=work.leave=true;
                    }
                    else if (clock_>=step.dwell)
                    {
                        clock_-=step.dwell;
                        ++index_;
                        beat_=Beat::Tell;
                    }
                    break;
                case Beat::Glide:
                    line_=glideFrom_+(final_-glideFrom_)*Trapezoid(Progress(clock_,glideTime_),Ramp/std::max(.01f,glideTime_));
                    work.from=glideFrom_;
                    work.to=final_;
                    work.sweepMoving=true;
                    if (clock_>=glideTime_)
                    {
                        index_=static_cast<int>(steps_.size())-1;
                        steps_[index_]={0.f,glideFrom_,final_,0.f,0.f,.35f,0.f,0,true};
                        clock_=0.f;
                        beat_=Beat::Seat;
                        work.seat=true;
                    }
                    break;
                default:
                    break;
            }
            return work;
        }

    private:
        static constexpr float Pi=3.14159274f,Ramp=.175f;
        enum class Beat { Waiting,Tell,Travel,Seat,Dwell,Glide,Done };

        static float Progress(float time,float duration)
        {
            return std::clamp(time/std::max(.01f,duration),0.f,1.f);
        }

        static float Trapezoid(float u,float r)
        {
            r=std::clamp(r,.001f,.5f);
            const float v=1.f/(1.f-r);
            if (u<r) return .5f*v*u*u/r;
            if (u>1.f-r) return 1.f-.5f*v*(1.f-u)*(1.f-u)/r;
            return .5f*v*r+v*(u-r);
        }

        float rest_,final_;
        Body body_,travelBody_=Body::Restack;
        float line_,clock_=0.f,glideFrom_=0.f,glideTime_=0.f;
        int index_=0;
        Beat beat_=Beat::Waiting;
        bool told_=false;
        Pose restack_{0.f};
        std::vector<Step> steps_;
    };
}
