#pragma once

#include "FrontRoomsRunRecedeState.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace frontrooms::migration::run_recede::look_back
{
    inline constexpr float HalfWidth = 1.42f;
    inline constexpr float Ceiling = 2.9f;
    inline constexpr float HeadTop = 2.88f;
    inline constexpr float HeadHalf = 1.4f;
    inline constexpr float WallHalf = .08f;
    inline constexpr float Band = 2.25f;
    inline constexpr float Cell = 3.f;
    inline constexpr float KeepDoor = 9.f;
    inline constexpr float Epsilon = .01f;
    inline constexpr float Pi = 3.14159265358979323846f;

    struct Bounds
    {
        Point center, size;
    };

    struct WallFace
    {
        float x, y, width, height;

        static WallFace FromEdges(float x0,float y0,float x1,float y1)
        {
            // Preserve Unity Rect's stored dimensions and recovered max edges.
            return {x0,y0,x1-x0,y1-y0};
        }

        float XMax() const { return x+width; }
        float YMax() const { return y+height; }
    };

    enum class Surface { Lower,Upper,Cove };

    struct TwinBox
    {
        Bounds bounds;
        Surface material;
    };

    enum class BlockPath { Lane,Column,Front };

    struct Block
    {
        Point seat, size;
        int row;
        float side, wobble;
        bool underService;
        BlockPath path = BlockPath::Front;
        float hangZ = 0.f, start = 0.f, arrive = 0.f, swing = 0.f;
        float run = 0.f, tip = 0.f, land = 0.f;
    };

    struct BlockPose
    {
        Point center, angles; // Unity Euler degrees in wall space, applied in Z-X-Y order.
    };

    struct KnockPose
    {
        Point sweep;
        float leafYaw, barLift, lampTilt;
        Point lampPivot;
    };

    inline constexpr float TailFrom = 2.4f, UpperCourse = 2.6f;
    inline constexpr float TrayX0 = -.84f, TrayX1 = -.36f, MainX0 = .47f, MainX1 = .63f, StripHalf = .14f;
    inline constexpr float LaneX = .90f, LaneY = 2.48f, LaneExitZ = -.50f, PreSeatZ = -.17f;
    inline constexpr float StreamSpeed = 6.f, ColumnBrake = .12f, FrontTime = .24f;

    inline std::vector<WallFace> WallFaces()
    {
        struct Slot { float x, end, floor; };
        constexpr Slot slots[] = {
            {-HeadHalf,-1.10f,Band}, {TrayX0,TrayX1,2.62f}, {-StripHalf,StripHalf,2.64f},
            {MainX0,MainX1,2.54f}, {1.10f,HeadHalf,Band}
        };
        std::vector<WallFace> faces{
            WallFace::FromEdges(-HeadHalf,0.f,-.56f,Band), WallFace::FromEdges(.56f,0.f,HeadHalf,Band),
            WallFace::FromEdges(-.56f,2.16f,.56f,Band)
        };
        float x = -HeadHalf;
        for (const auto& slot : slots)
        {
            const float end = slot.x+(slot.end-slot.x);
            if (slot.x>x+.001f) faces.push_back(WallFace::FromEdges(x,Band,slot.x,HeadTop));
            if (slot.floor>Band+.001f) faces.push_back(WallFace::FromEdges(slot.x,Band,end,slot.floor));
            x = end;
        }
        if (HeadHalf>x+.001f) faces.push_back(WallFace::FromEdges(x,Band,HeadHalf,HeadTop));
        return faces;
    }

    inline float Sin(float x) { return static_cast<float>(std::sin(static_cast<double>(x))); }
    inline float Exp(float x) { return static_cast<float>(std::exp(static_cast<double>(x))); }

    inline float Smooth(float x)
    {
        x = std::clamp(x,0.f,1.f);
        return x*x*(3.f-2.f*x);
    }

    inline float Lerp(float a,float b,float t) { return a+(b-a)*std::clamp(t,0.f,1.f); }

    class Tail
    {
    public:
        Tail()
        {
            for (const auto& panel : WallFaces())
            {
                const bool band = panel.y>=Band-.001f;
                const bool tie = band && panel.x>-StripHalf-.01f && panel.XMax()<StripHalf+.01f;
                const float keep = band && !tie ? std::min(panel.YMax(),TailFrom) : panel.YMax();
                if (panel.width>=1e-4f && keep-panel.y>=1e-4f)
                {
                    if (panel.y<1.2f-.001f) Box(panel.x,panel.y,-WallHalf,panel.XMax(),std::min(1.2f,keep),WallHalf,Surface::Lower);
                    if (keep>1.2f+.001f) Box(panel.x,std::max(1.2f,panel.y),-WallHalf,panel.XMax(),keep,WallHalf,Surface::Upper);
                }
                if (!band || tie || panel.YMax()<=TailFrom+.001f) continue;
                const bool top = panel.YMax()-UpperCourse>=.03f;
                Cut(panel.x,panel.XMax(),TailFrom,top?UpperCourse:panel.YMax(),0);
                if (top) Cut(panel.x,panel.XMax(),UpperCourse,panel.YMax(),1);
            }
            Box(-HeadHalf,0.f,-WallHalf-.0035f,-.56f,.102f,-WallHalf,Surface::Cove);
            Box(.56f,0.f,-WallHalf-.0035f,HeadHalf,.102f,-WallHalf,Surface::Cove);
            Choreograph();
        }

        const std::vector<Block>& Blocks() const { return blocks_; }
        const std::vector<TwinBox>& Twin() const { return twin_; }
        float LastLand() const { return knock_; }
        float SettleEnd() const { return knock_+.6f; }
        float HangDepth() const { return hangDepth_; }

        static BlockPose Pose(const Block& block,float time)
        {
            if (time>=block.land)
            {
                const float t=time-block.land;
                const float lift = block.path==BlockPath::Front && !block.underService ? .004f*(1.f-Smooth(t/.05f)) : 0.f;
                const float rock = t<.25f ? .3f*block.wobble*Exp(-t/.05f)*Sin(2.f*Pi*14.f*t) : 0.f;
                return {{block.seat.x,block.seat.y+lift,0.f},{0.f,rock,.5f*rock}};
            }
            switch (block.path)
            {
            case BlockPath::Lane: return LanePose(block,time);
            case BlockPath::Column:
                return {{block.seat.x,block.seat.y,std::min(0.f,block.hangZ+ColumnDistance(time,block.run))},{}};
            case BlockPath::Front: return FrontPose(block,time);
            }
            assert(false);
            return {block.seat,{}};
        }

        static KnockPose Knock(float time,bool reduceFlashing,bool goalOpen)
        {
            const float sweep = Smooth(time/.08f);
            return {
                {Lerp(.012f,.02f,sweep),HeadTop,Lerp(.05f,.06f,sweep)},
                goalOpen ? 0.f : .4f*Exp(-time/.08f)*Sin(2.f*Pi*11.f*time),
                .003f*Exp(-time/.06f)*Sin(2.f*Pi*16.f*time),
                reduceFlashing ? 0.f : -1.6f*Exp(-time/.18f)*Sin(2.f*Pi*3.5f*time),
                {0.f,2.65f,-1.2f}
            };
        }

    private:
        static bool Overlaps(float x0,float x1,float a0,float a1)
        {
            return x1>a0+.001f && x0<a1-.001f;
        }

        void Box(float x0,float y0,float z0,float x1,float y1,float z1,Surface material)
        {
            twin_.push_back({{{(x0+x1)*.5f,(y0+y1)*.5f,(z0+z1)*.5f},{x1-x0,y1-y0,z1-z0}},material});
        }

        void Add(float x0,float x1,float y0,float y1,int row)
        {
            const Point seat{(x0+x1)*.5f,(y0+y1)*.5f,0.f};
            const float hash = std::fmod(std::abs(Sin(seat.x*12.9898f+seat.y*78.233f)*43758.547f),1.f);
            blocks_.push_back({seat,{x1-x0,y1-y0,2.f*WallHalf},row,seat.x<0.f?-1.f:1.f,
                hash*2.f-1.f,Overlaps(x0,x1,TrayX0,TrayX1) || Overlaps(x0,x1,MainX0,MainX1)});
        }

        void Cut(float x0,float x1,float y0,float y1,int row)
        {
            float start=x0;
            for (float cut=-HeadHalf+(row==0?0.f:.2f); cut<x1-.05f; cut+=.4f)
            {
                if (cut<=x0+.05f) continue;
                Add(start,cut,y0,y1,row);
                start=cut;
            }
            Add(start,x1,y0,y1,row);
        }

        std::vector<Block*> Pick(BlockPath path,int row,float side=0.f)
        {
            std::vector<Block*> matching;
            for (auto& block : blocks_)
                if (block.path==path && block.row==row && (path!=BlockPath::Lane || block.side==side))
                    matching.push_back(&block);
            // The original comparator sends the outer blocks home first.
            std::sort(matching.begin(),matching.end(),[](const Block* a,const Block* b)
            {
                return std::abs(a->seat.x)>std::abs(b->seat.x);
            });
            return matching;
        }

        void Lane(float side,float first)
        {
            int order = 0;
            for (auto* block : Pick(BlockPath::Lane,0,side))
            {
                block->arrive=first+float(order++)*.1f;
                block->hangZ=LaneExitZ-StreamSpeed*block->arrive;
                block->swing=.08f+.1f*std::abs(block->seat.x-side*LaneX);
                block->land=block->arrive+block->swing+.06f;
            }
        }

        void Columns()
        {
            int order = 0;
            for (auto* block : Pick(BlockPath::Column,1))
            {
                block->land=.52f+float(order++)*.04f;
                block->run=StreamSpeed*(block->land-ColumnBrake)+.5f*StreamSpeed*ColumnBrake;
                block->hangZ=-block->run;
            }
        }

        void Front(int row,float start,float stagger,float hangZ)
        {
            int order = 0;
            for (auto* block : Pick(BlockPath::Front,row))
            {
                block->start=start+float(order)*stagger;
                block->land=block->start+FrontTime;
                block->hangZ=hangZ-.04f*float(order%2);
                block->tip=(row==0?-12.f:-16.f)-4.f*block->wobble;
                ++order;
            }
        }

        void Choreograph()
        {
            for (auto& block : blocks_)
            {
                const float x0=block.seat.x-block.size.x*.5f;
                const float x1=block.seat.x+block.size.x*.5f;
                const bool outer=block.side<0.f ? x1<=(block.row==0?TrayX1:TrayX0)+.001f : x0>=MainX1-.001f;
                block.path=!outer ? BlockPath::Front : (block.row==0?BlockPath::Lane:BlockPath::Column);
            }
            Lane(-1.f,0.f);
            Lane(1.f,.05f);
            Front(0,.06f,.04f,-.28f);
            Columns();
            Front(1,.26f,.06f,-.66f);
            for (const auto& block : blocks_)
            {
                knock_=std::max(knock_,block.land);
                hangDepth_=std::max(hangDepth_,.3f-block.hangZ);
            }
        }

        static BlockPose LanePose(const Block& block,float time)
        {
            const float turn=90.f*block.side;
            const Point exit{block.side*LaneX,LaneY,LaneExitZ};
            if (time<block.arrive)
                return {{exit.x,exit.y,std::min(LaneExitZ,block.hangZ+StreamSpeed*time)},
                    {block.wobble,turn+3.f*block.wobble,.7f*block.wobble}};

            const float interval = time-block.arrive;
            if (interval<block.swing)
            {
                const float k=interval/block.swing;
                const float sideways=Smooth((k-.3f)/(1.f-.3f));
                const float swing=1.f-Smooth(k/.8f);
                return {{Lerp(exit.x,block.seat.x,sideways),Lerp(exit.y,block.seat.y,sideways),Lerp(exit.z,PreSeatZ,k*(2.f-k))},
                    {block.wobble*swing,turn*swing+3.f*block.wobble*Sin(Pi*k),.7f*block.wobble*swing}};
            }
            return {{block.seat.x,block.seat.y,Lerp(PreSeatZ,0.f,Smooth((interval-block.swing)/.06f))},{}};
        }

        // The authored columns always reach full speed and only use Move's braking ramp.
        static float ColumnDistance(float time,float length)
        {
            if (time<=0.f) return 0.f;
            const float cruiseTime=(length-.5f*StreamSpeed*ColumnBrake)/StreamSpeed;
            if (time<cruiseTime) return StreamSpeed*time;
            const float t=time-cruiseTime;
            if (t>=ColumnBrake) return length;
            return StreamSpeed*cruiseTime+StreamSpeed*t-.5f*StreamSpeed*t*t/ColumnBrake;
        }

        static BlockPose FrontPose(const Block& block,float time)
        {
            const float rise=block.row==0?.16f:.22f;
            if (time<block.start)
            {
                const float drift=block.start>.001f ? Smooth(time/block.start) : 1.f;
                return {{block.seat.x,block.seat.y-rise*(1.f-.15f*drift),block.hangZ},{block.tip*(1.f-.25f*drift),0.f,0.f}};
            }
            const float k=(time-block.start)/FrontTime;
            const float close=block.row==0?.4f:.25f;
            const float lift=Smooth(k/(block.row==0?.6f:.7f));
            const float y0=block.seat.y-rise*(1.f-.15f);
            const float over=block.underService?0.f:.004f;
            return {{block.seat.x,y0+(block.seat.y+over-y0)*lift,Lerp(block.hangZ,0.f,Smooth((k-close)/(1.f-close)))},
                {.75f*block.tip*(1.f-Smooth(k/(block.row==0?.55f:.65f))),0.f,0.f}};
        }

        std::vector<Block> blocks_;
        std::vector<TwinBox> twin_;
        float knock_=0.f, hangDepth_=.5f;
    };

    enum class TailPhase { Idle,Hanging,Settling };
    enum class Phase { Armed,Tripped,Resetting };
    enum class Event { FinishTail,CloseDoor,Leave,PlaceHead,PlaceHeadRest,QuietSeat,Done,MovingOn,MovingOff,Land,Knock };

    struct Frame
    {
        Phase phase;
        float delta, feetZ, axisAngle;
        bool goalOpen;
    };

    struct Signal
    {
        Event event;
        float from, to;
        int block=-1;
    };

    class Motion
    {
    public:
        explicit Motion(float rest=27.f,float final=42.f,bool tailRendered=true)
            : rest_(rest), final_(final), line_(rest), tailRendered_(tailRendered) {}

        float HeadLine() const { return line_; }
        float LastLine() const { return final_; }
        int Steps() const { return steps_; }
        bool LookArmed() const { return lookArmed_; }
        float LookDwell() const { return lookDwell_; }
        float TailClock() const { return tailClock_; }
        bool HeadMoving() const { return moving_; }
        bool AtStep() const { return tailAtStep_; }
        void SetAtStep(bool immediate) { tailAtStep_=immediate; }
        TailPhase TailState() const { return tail_; }
        const Tail& Geometry() const { return geometry_; }

        bool DoorReachable(bool hostMoving=false) const
        {
            return !hostMoving && !moving_ && (tail_==TailPhase::Idle ||
                (tail_==TailPhase::Settling && tailClock_>=geometry_.LastLand()));
        }

        BlockPose Sample(std::size_t index) const
        {
            const auto& block=geometry_.Blocks()[index];
            if (tail_==TailPhase::Idle) return {block.seat,{}};
            return Tail::Pose(block,tail_==TailPhase::Hanging?0.f:tailClock_);
        }

        void Reset()
        {
            tail_=TailPhase::Idle;
            moving_=false;
            line_=rest_;
            steps_=0;
            lookArmed_=true;
            lookDwell_=0.f;
        }

        // This source hook clears only the held duration; re-strike retains the head's line, steps and eye latch.
        void TripOrRearm() { lookDwell_=0.f; }

        std::vector<float> Lines() const
        {
            std::vector<float> lines{rest_};
            if (final_-rest_<Epsilon) return lines;
            float line=std::min(rest_+2.f*Cell,final_);
            lines.push_back(line);
            while (line<final_-Epsilon)
            {
                line=std::min(line+Cell,final_);
                lines.push_back(line);
            }
            return lines;
        }

        static Bounds Volume(float z0,float z1)
        {
            return {{0.f,Ceiling*.5f,(z0+z1)*.5f},{2.f*HalfWidth+.1f,Ceiling+.1f,std::max(Epsilon,z1-z0)}};
        }

        template <class Visible,class Emit>
        void Tick(const Frame& frame,Visible&& visible,Emit&& emit)
        {
            if (frame.phase==Phase::Tripped)
            {
                if (!lookArmed_ && frame.axisAngle<35.f) lookArmed_=true;
                lookDwell_=frame.axisAngle>=90.f ? lookDwell_+frame.delta : 0.f;
                if (lookArmed_ && lookDwell_>=.10f && line_<final_-Epsilon && line_-frame.feetZ>=KeepDoor)
                {
                    const float to=std::min(line_+(steps_==0?2.f:1.f)*Cell,final_);
                    if (!visible(Volume(line_-4.5f,to+.3f))) Step(to,frame.goalOpen,emit);
                }
            }
            else lookDwell_=0.f;

            if (tail_==TailPhase::Idle) return;
            tailClock_+=frame.delta;
            if (tail_==TailPhase::Hanging)
            {
                if (frame.axisAngle>=80.f && tailClock_<2.f &&
                    !visible(Volume(line_-geometry_.HangDepth(),line_+.25f))) return;
                tail_=TailPhase::Settling;
                tailClock_=0.f;
                SetMoving(true,emit);
            }

            for (std::size_t index=0; index<geometry_.Blocks().size(); ++index)
            {
                const auto bit=std::uint32_t(1)<<index;
                if ((landed_&bit)==0 && tailClock_>=geometry_.Blocks()[index].land)
                {
                    landed_|=bit;
                    emit(Signal{Event::Land,line_,line_,static_cast<int>(index)});
                }
            }
            if (!knocked_ && tailClock_>=geometry_.LastLand())
            {
                knocked_=true;
                SetMoving(false,emit);
                emit(Signal{Event::Knock,line_,line_});
            }
            if (tailClock_>=geometry_.SettleEnd()) Finish(emit);
        }

    private:
        template <class Emit>
        void SetMoving(bool moving,Emit& emit)
        {
            if (moving_==moving) return;
            moving_=moving;
            emit(Signal{moving?Event::MovingOn:Event::MovingOff,line_,line_});
        }

        template <class Emit>
        void Finish(Emit& emit)
        {
            if (tail_==TailPhase::Idle) return;
            SetMoving(false,emit);
            tail_=TailPhase::Idle;
            emit(Signal{Event::FinishTail,line_,line_});
        }

        template <class Emit>
        void Step(float to,bool goalOpen,Emit& emit)
        {
            Finish(emit);
            const float from=line_;
            if (goalOpen) emit(Signal{Event::CloseDoor,from,to});
            emit(Signal{Event::Leave,from,to});
            line_=to;
            emit(Signal{Event::PlaceHead,from,to});
            emit(Signal{Event::QuietSeat,from,to});
            ++steps_;
            lookArmed_=false;
            lookDwell_=0.f;
            if (to>=final_-Epsilon) emit(Signal{Event::Done,from,to});
            if (!tailRendered_)
            {
                emit(Signal{Event::PlaceHeadRest,line_,line_});
                return;
            }
            landed_=0;
            knocked_=false;
            tailClock_=0.f;
            tail_=tailAtStep_?TailPhase::Settling:TailPhase::Hanging;
            SetMoving(tail_==TailPhase::Settling,emit);
        }

        Tail geometry_;
        float rest_, final_, line_;
        bool tailRendered_;
        bool lookArmed_=true, tailAtStep_=false, moving_=false, knocked_=false;
        int steps_=0;
        float lookDwell_=0.f, tailClock_=0.f;
        TailPhase tail_=TailPhase::Idle;
        std::uint32_t landed_=0;
    };
}
