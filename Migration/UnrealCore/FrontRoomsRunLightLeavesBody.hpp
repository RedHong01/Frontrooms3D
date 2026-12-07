#pragma once

#include "FrontRoomsRunLightLeaves.hpp"
#include <array>

namespace frontrooms::migration::run_recede::light_leaves::body
{
    struct Block
    {
        float x,y,width,height,row,lift,tilt,depth,turn,spreadX,spreadY,bobHz,phase;
        float tiltX,tiltY,tiltZ,turnX,turnY,turnZ;
    };

    inline constexpr Block Blocks[]={
#include "FrontRoomsRunLightLeavesBlockData.inl"
    };
    inline constexpr float Depth=.156f;
    inline constexpr float CalmTime=1.f;

    struct Rotation
    {
        float x=0,y=0,z=0,w=1;
    };

    struct Pose
    {
        Point center;
        Rotation rotation;
    };

    inline Rotation AxisAngle(float degrees,Point axis)
    {
        const float length=std::sqrt(axis.x*axis.x+axis.y*axis.y+axis.z*axis.z);
        if(length<1e-5f) return {};
        const float half=degrees*(Pi/360.f);
        const float s=static_cast<float>(std::sin(static_cast<double>(half)));
        return {axis.x/length*s,axis.y/length*s,axis.z/length*s,static_cast<float>(std::cos(static_cast<double>(half)))};
    }

    inline Rotation operator*(Rotation a,Rotation b)
    {
        return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y+a.y*b.w+a.z*b.x-a.x*b.z,
            a.w*b.z+a.z*b.w+a.x*b.y-a.y*b.x,
            a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z};
    }

    inline float Sin(float x) { return static_cast<float>(std::sin(static_cast<double>(x))); }
    inline float Lerp(float a,float b,float k) { return a+(b-a)*Unit(k); }

    class Cloud
    {
    public:
        void Reset(float at=27.f)
        {
            count_=next_=0;
            visible_=false;
            brake_=hide_=calm_=-1.f;
            Push(0,at);
        }

        void Push(float time,float line)
        {
            if(count_>0)
            {
                const std::size_t last=(next_+HistoryLength-1)%HistoryLength;
                if(time<=history_[last].time+1e-6f)
                {
                    history_[last].line=line;
                    return;
                }
            }
            history_[next_]={time,line};
            next_=(next_+1)%HistoryLength;
            count_=std::min(count_+1,HistoryLength);
        }

        float LineAt(float time) const
        {
            if(count_==0) return 0;
            const std::size_t newest=(next_+HistoryLength-1)%HistoryLength;
            if(time>=history_[newest].time) return history_[newest].line;
            for(std::size_t n=1;n<count_;++n)
            {
                const std::size_t past=(newest+HistoryLength-n)%HistoryLength;
                if(time<history_[past].time) continue;
                const std::size_t after=(past+1)%HistoryLength;
                const float span=history_[after].time-history_[past].time;
                return Lerp(history_[past].line,history_[after].line,span>1e-6f?(time-history_[past].time)/span:1.f);
            }
            return history_[(newest+HistoryLength-(count_-1))%HistoryLength].line;
        }

        void Start(float tell,float travel,float brake,float hide)
        {
            tell_=tell;
            travel_=travel;
            brake_=brake;
            hide_=hide;
            calm_=-1.f;
            visible_=true;
        }

        void Brake(float time)
        {
            if(brake_<0.f) brake_=time;
        }

        void HaulDone(float time)
        {
            if(!visible_) return;
            Brake(time-.35f);
            if(hide_<0.f) hide_=time;
        }

        void SetLanding(float brake,float hide) { brake_=brake; hide_=hide; }
        bool Visible() const { return visible_; }
        float GetBrake() const { return brake_; }

        void Advance(float time,float line,bool reduced)
        {
            Push(time,line);
            if(!visible_) return;
            if(reduced && calm_<0.f) calm_=time;
            const bool home=brake_>=0.f && hide_>=0.f && time>=hide_ &&
                time>=brake_+.10f+.40f+.12f+.06f+.06f;
            if(home || (calm_>=0.f && time>=calm_+CalmTime)) visible_=false;
        }

        Pose Sample(const Block& b,float time) const
        {
            const float calm=calm_>=0.f?1.f-Smooth((time-calm_)/CalmTime):1.f;
            const float z0=LineAt(time-(.06f+.06f*b.row)*calm);
            const float liftEnvelope=Smooth((time-tell_-(1.f-b.row)*.15f)/.10f);
            const float cloud=Smooth((time-travel_)/RampUp);
            float seated=0;
            float lift=b.lift*liftEnvelope;
            if(brake_>=0.f)
            {
                const float end=brake_+.10f+.40f*b.row;
                const float begin=end-.10f-.15f;
                seated=Smooth((time-begin)/std::max(.01f,end-begin));
                lift=time<=end?Lerp(lift,.005f,seated):.005f*(1.f-Smooth((time-end)/.12f));
            }
            const float c=cloud*(1.f-seated)*calm;
            const float tilt=liftEnvelope*(1.f-seated)*calm;
            lift*=calm;
            float x=b.x+b.spreadX*c;
            float y=b.y+lift+b.spreadY*c+.015f*c*Sin(2.f*Pi*b.bobHz*time+b.phase);
            if(c>0.f)
            {
                const float hw=.5f*b.width,hh=.5f*b.height;
                if(std::abs(x)<.71f+hw && y<2.35f+hh)
                {
                    const float px=.71f+hw-std::abs(x);
                    const float py=2.35f+hh-y;
                    if(px<=py) x=(b.x<0.f?-1.f:1.f)*(std::abs(x)+px*c);
                    else y+=py*c;
                }
                x=Lerp(x,std::clamp(x,-(1.38f-hw),1.38f-hw),c);
                y=Lerp(y,std::clamp(y,hh+.005f,2.86f-hh),c);
            }
            const float shimmer=1.5f*c*Sin(2.f*Pi*.6f*time+1.7f*b.phase);
            return {{x,y,z0+b.depth*c-.01f*tilt},
                AxisAngle(b.tilt*tilt,{b.tiltX,b.tiltY,b.tiltZ}) *
                AxisAngle(b.turn*c+shimmer,{b.turnX,b.turnY,b.turnZ})};
        }

    private:
        struct Record { float time,line; };
        static constexpr std::size_t HistoryLength=64;
        std::array<Record,HistoryLength> history_{};
        std::size_t count_=0,next_=0;
        bool visible_=false;
        float tell_=0,travel_=0,brake_=-1.f,hide_=-1.f,calm_=-1.f;
    };
}
