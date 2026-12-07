#include "FrontRoomsRecedingRun.h"

#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsRunLightLeavesVisuals.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include <limits>

namespace Run = frontrooms::migration::run_recede;
namespace Leaves = Run::light_leaves;

namespace
{
    Run::Point Source(FVector Point)
    {
        return {static_cast<float>(Point.Y),static_cast<float>(Point.Z),static_cast<float>(Point.X)};
    }
}

void AFrontRoomsRecedingRun::UseLightLeaves(int32 StartingRow,bool bShortRun,bool bToday)
{
    if (Motion || LookBack || LightLeaves) return;
    LightLeavesRow=FMath::Clamp(StartingRow,0,static_cast<int32>(Leaves::Rows.size())-1);
    FinalLineMeters=bShortRun ? 36.f : Leaves::Length;
    bStudyTodayLook=bToday;
}

bool AFrontRoomsRecedingRun::BuildLightLeaves()
{
    if (!FrontRoomsRunLightLeavesVisuals::BuildRails(*this,*CorridorRoot,LightLeavesRails) ||
        !FrontRoomsRunLightLeavesVisuals::BuildAnchors(*this,*CorridorRoot,LightLeavesGhosts,LightLeavesMagnetMeshes) ||
        !LookBackSweeps.Build(*this,*Assembly.HeadRoot()) || !LightLeavesBody.Build(*this,*CorridorRoot)) return false;
    LightLeaves.emplace(FirstLineMeters,FinalLineMeters);
    for (int32 Index=0;Index<LightLeavesRow;++Index) LightLeaves->Select(false);
    for (float& Time : LightLeavesReveal) Time=-std::numeric_limits<float>::infinity();
    if (!Restack.Build(*this,*Assembly.HeadRoot(),bPhoneStrips)) return false;
    CycleLightLeavesMagnets();
    ApplyLightLeaves(false);
    return true;
}

void AFrontRoomsRecedingRun::CycleLightLeavesMagnets()
{
    LightLeavesMagnets.Reset();
    LightLeaves->Lines([this](float At){ LightLeavesMagnets.Add(At); });
}

void AFrontRoomsRecedingRun::CycleLightLeaves(bool bReverse)
{
    if (!LightLeaves) return;
    const int32 Previous=LightLeaves->PickIndex();
    LightLeaves->Select(bReverse);
    if (Previous==LightLeaves->PickIndex()) return;
    CycleLightLeavesMagnets();
    ApplyLightLeaves(bLightLeavesSweepMoving);
}

void AFrontRoomsRecedingRun::StartLightLeaves(float Feet)
{
    if (!LightLeaves->Trip(Feet)) return;
    OnLightLeavesTrip.Broadcast();
    if (!LightLeaves->UsesHaul()) return;
    LightLeavesHaul.emplace(FirstLineMeters,FinalLineMeters,bRestackTiming?Run::Body::Restack:Run::Body::Roll);
}

void AFrontRoomsRecedingRun::ApplyLightLeaves(bool bSweepMoving)
{
    bLightLeavesSweepMoving=bSweepMoving;
    const bool bSolid=!Restack.IsVisible() && !LightLeavesBody.IsVisible() && !LightLeavesLiving.IsVisible();
    Assembly.ApplyPose(LightLeaves->Line(),0.f,!bSweepMoving,LightLeavesShown-9,bSolid,LightLeavesMagnets);
    for (int32 Index=0;Index<2;++Index)
        if (auto* Side=LookBackSweeps.GetSide(Index))
            Side->SetRelativeScale3D(FVector(bSweepMoving?.05:.06,bSweepMoving?.012:.02,2.88));
    for (const auto& Pair : LightLeavesMagnetMeshes)
    {
        const bool bAllowed=LightLeavesMagnets.Contains(static_cast<float>(Pair.Key));
        const bool bShown=Pair.Key<=3*LightLeavesShown;
        for (const auto& Weak : Pair.Value)
            if (auto* Piece=Weak.Get()) Piece->SetVisibility(bAllowed && bShown);
    }
}

void AFrontRoomsRecedingRun::HandleLightLeaves(const Leaves::Signal& Signal)
{
    using Event=Leaves::Event;
    const FTransform Corridor=CorridorRoot->GetComponentTransform();
    const auto Cue=[&](Run::Cue Kind,int32 Index,float At)
    {
        OnCue.Broadcast(Kind,Index,Corridor.TransformPosition(FVector(100.f*At,0,0)));
    };
    switch (Signal.event)
    {
        case Event::CloudOrLensTell:
        {
            const auto& Row=LightLeaves->Run();
            const bool bReduced=IsReducingFlashes();
            LightLeavesRailSparks.BeginTell(Row.model==Leaves::Model::Sparks && !bReduced);
            if (Row.wall==Leaves::Living::Off)
            {
                if (Row.model==Leaves::Model::LetGo && !bReduced &&
                    LightLeavesBody.Begin(Signal.value,FirstLineMeters,FinalLineMeters,Row.motion==Leaves::Motion::Breath,false))
                    ApplyLightLeaves(bLightLeavesSweepMoving);
            }
            else if (LightLeavesLiving.Begin(*this,*CorridorRoot,Signal.value,FinalLineMeters-FirstLineMeters,bReduced))
                ApplyLightLeaves(bLightLeavesSweepMoving);
            break;
        }
        case Event::GritDrop:
            LightLeavesRailSparks.ReserveGrit(static_cast<float>(GetWorld()->GetTimeSeconds()),40,.35f);
            break;
        case Event::GritPuff:
            LightLeavesRailSparks.ReserveGrit(static_cast<float>(GetWorld()->GetTimeSeconds()),24,.20f);
            break;
        case Event::ShowUncovered:
            LightLeavesShown=FMath::RoundToInt(Signal.value/3.f);
            break;
        case Event::Place:
            ApplyLightLeaves(Signal.moving);
            break;
        case Event::LeaveGhost:
            if (const auto* Band=LightLeavesGhosts.Find(FMath::RoundToInt(Signal.value)))
                for (const auto& Weak : *Band)
                    if (auto* Piece=Weak.Get()) Piece->SetVisibility(true);
            Cue(Run::Cue::MagnetRelease,INDEX_NONE,Signal.value);
            break;
        case Event::QuietSeat:
        {
            const int32 To=FMath::RoundToInt(Signal.value/3.f);
            for (int32 Cell=LightLeavesOpen;Cell<To;++Cell)
            {
                LightLeavesReveal[Cell]=-std::numeric_limits<float>::infinity();
                Cue(Run::Cue::CellUncovered,Cell-9,3.f*static_cast<float>(Cell)+1.5f);
            }
            LightLeavesOpen=To;
            Cue(Run::Cue::Seat,INDEX_NONE,Signal.value);
            break;
        }
        case Event::Done:
            LookBackAlarm.ReachedFinal();
            Cue(Run::Cue::FinalSeat,INDEX_NONE,Signal.value);
            break;
        default:
            break;
    }
    OnLightLeavesSignal.Broadcast(Signal);
}

void AFrontRoomsRecedingRun::TickLightLeaves(float DeltaSeconds)
{
    auto* Player=GetWorld()->GetFirstPlayerController();
    if (!Player) return;
    APawn* Pawn=Player->GetPawn();
    if (!Pawn) return;
    const FTransform Corridor=CorridorRoot->GetComponentTransform();
    const Run::Point Feet=Source(Corridor.InverseTransformPosition(Pawn->GetActorLocation())/100.);
    LightLeavesFeet=Feet.z;
    if (LookBackAlarm.ObserveFeet(Feet.x,Feet.z)) StartLightLeaves(Feet.z);
    LookBackAlarm.Advance(DeltaSeconds);
    FVector Eye;
    FRotator Facing;
    // The world updates PlayerCameraManager after actor ticks. The source releases
    // the one-shot gate from the camera the walker is actually turning this frame.
    if (Player->IsLocalController() && Player->GetViewTarget()==Pawn)
    {
        FMinimalViewInfo View;
        Pawn->CalcCamera(DeltaSeconds,View);
        Eye=View.Location;
        Facing=View.Rotation;
    }
    else
    {
        Player->GetPlayerViewPoint(Eye,Facing);
    }
    const FVector Forward=Corridor.InverseTransformVectorNoScale(Facing.Vector());
    const bool bReduced=IsReducingFlashes();
    const float Angle=static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Forward.X,-1.,1.))));
    const float Now=static_cast<float>(GetWorld()->GetTimeSeconds());
    const auto Signal=[this](const Leaves::Signal& Event){ HandleLightLeaves(Event); };
    const int32 Previous=LightLeaves->PickIndex();
    if (LightLeavesBeforeMotion)
        LightLeavesBeforeMotion(Feet.z,FMath::Max(0.f,static_cast<float>(Corridor.InverseTransformVectorNoScale(Pawn->GetVelocity()).X/100.)));
    if (!LightLeavesHaul)
        LightLeaves->Tick({DeltaSeconds,LookBackAlarm.Clock(),Now,Feet.z,Angle,bReduced},Signal);
    else
    {
        const auto BodyForTravel=bRestackTiming?Run::Body::Restack:Run::Body::Roll;
        const auto Work=LightLeavesHaul->Tick({DeltaSeconds,LookBackAlarm.Clock(),Feet.z,Angle,bStudyTodayLook,bReduced,BodyForTravel});
        const auto Cue=[this,&Corridor](Run::Cue Event,int32 Index,float Across,float Up,float Along)
        {
            OnCue.Broadcast(Event,Index,Corridor.TransformPosition(FVector(Along,Across,Up)*100.));
        };
        if (Work.tell)
        {
            const int32 To=FMath::RoundToInt(Work.to/3.f);
            for (int32 Cell=LightLeavesShown;Cell<To;++Cell)
                Cue(Run::Cue::CellUncovered,Cell-9,0.f,0.f,3.f*Cell+1.5f);
            LightLeavesShown=To;
            Cue(Run::Cue::MagnetRelease,0,-HalfWidthMeters,1.95f,Work.from-.125f);
            Cue(Run::Cue::Unlatch,INDEX_NONE,0.f,0.f,Work.from);
            Cue(Run::Cue::Grit,0,0.f,HeightMeters,Work.from);
        }
        if (Work.leave)
        {
            if (const auto* Band=LightLeavesGhosts.Find(FMath::RoundToInt(Work.from)))
                for (const auto& Weak : *Band)
                    if (auto* Piece=Weak.Get()) Piece->SetVisibility(true);
            Cue(Run::Cue::MagnetRelease,1,HalfWidthMeters,1.95f,Work.from-.125f);
            Cue(Run::Cue::TrolleyRoll,INDEX_NONE,0.f,HeightMeters,Work.from);
            Cue(Run::Cue::SweepDrag,INDEX_NONE,0.f,0.f,Work.from);
            Cue(Run::Cue::Whump,INDEX_NONE,0.f,0.f,Work.from);
        }
        if (!bLightLeavesHaulMoving && LightLeavesHaul->Running())
        {
            const auto& Row=LightLeaves->Run();
            if (!bReduced && Row.model==Leaves::Model::LetGo && Row.wall==Leaves::Living::Off)
                LightLeavesBody.Begin(Now,FirstLineMeters,FinalLineMeters,false,true);
        }
        bLightLeavesHaulMoving=LightLeavesHaul->Running();
        LightLeaves->UpdateHaul(LightLeavesHaul->Line(),bLightLeavesHaulMoving);
        if (Work.seat)
        {
            const int32 To=FMath::RoundToInt(Work.to/3.f);
            for (int32 Cell=LightLeavesOpen;Cell<To;++Cell)
            {
                LightLeavesReveal[Cell]=LookBackAlarm.Current()==Run::look_back::Phase::Armed?
                    -std::numeric_limits<float>::infinity():LookBackAlarm.Clock();
                Cue(Run::Cue::StripStrike,Cell-9,0.f,HeightMeters,3.f*Cell+1.8f);
            }
            LightLeavesOpen=To;
            Cue(Run::Cue::Grit,1,0.f,0.f,Work.to);
            if (Work.to<FinalLineMeters) Cue(Run::Cue::Seat,INDEX_NONE,0.f,0.f,Work.to);
            LightLeaves->HaulSeat(Work.to,Signal);
        }
        if (LightLeavesBody.IsVisible())
        {
            Restack.ClearPose();
            LightLeavesBody.HaulBrake(Now,LightLeaves->Line(),3.f*LightLeavesOpen,FinalLineMeters);
        }
        else
            Restack.Sample(LightLeavesHaul->RestackStep(),LightLeavesHaul->RestackPose(),Eye,
                [this](Run::Cue Event,int32 Index,FVector At){ OnCue.Broadcast(Event,Index,At); });
        ApplyLightLeaves(Work.sweepMoving);
        if (Work.done)
        {
            LightLeaves->HaulDone(Signal);
            LightLeavesBody.HaulDone(Now);
            LightLeavesHaul.reset();
        }
        LightLeaves->Tick({DeltaSeconds,LookBackAlarm.Clock(),Now,Feet.z,Angle,bReduced},Signal);
    }
    const bool bBodyChanged=LightLeavesBody.Tick(Now,LightLeaves->Line(),bReduced);
    const bool bLivingChanged=LightLeavesLiving.Tick(Now,DeltaSeconds,LightLeaves->Line(),LightLeaves->Acceleration(),bReduced);
    if (bBodyChanged || bLivingChanged) ApplyLightLeaves(bLightLeavesSweepMoving);
    LightLeavesRailSparks.Advance(Now,DeltaSeconds,LightLeaves->CurrentBeat(),LightLeaves->HeadSpeed(),
        LightLeaves->Line(),bReduced,[this](const Leaves::RailSparkEmission& Spark){ OnLightLeavesRailSpark.Broadcast(Spark); });
    if (LookBackAlarm.FinishRestrike(LightLeaves->Line(),bReduced)) LightLeaves->Rearmed();
    if (Previous!=LightLeaves->PickIndex())
    {
        CycleLightLeavesMagnets();
        ApplyLightLeaves(bLightLeavesSweepMoving);
    }
}
