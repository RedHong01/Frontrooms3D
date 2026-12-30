#include "FrontRoomsPhotometry.h"
#include "FrontRoomsRunStudy.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunLightLeavesVisuals.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsLampPerlin.hpp"

namespace Run = frontrooms::migration::run_recede;
namespace Leaves = Run::light_leaves;
namespace Base = Run::look_back;

namespace
{
    constexpr Leaves::Rig Rig{};
    constexpr float WhitePower=5.5f,RedPower=3.5f;
    constexpr Leaves::Rgb RedHue{1.f,0.f,.004f};
    constexpr Leaves::Rgb LensTyped{.90f*2.6f,.95f*2.6f,2.6f};
    constexpr FLinearColor TubeBounce(.40f,.045f,.05f);

    float LineOf(int32 Cell) { return 1.8f+3.f*static_cast<float>(Cell); }

    float Typed(float Linear)
    {
        return Linear<=.0031308f ? Linear*12.92f : Linear>=1.f ? FMath::Pow(Linear,1.f/2.2f) :
            1.055f*FMath::Pow(Linear,1.f/2.4f)-.055f;
    }

    Leaves::Strip StripAt(bool bOpen)
    {
        return {0,0,0,0,{Leaves::Srgb(.90f),Leaves::Srgb(.95f),1},RedHue,LensTyped,
            {Typed(3.f),0.f,Typed(.012f)},bOpen};
    }

    FLinearColor Color(Leaves::Rgb Rgb)
    {
        return FLinearColor(Rgb.r,Rgb.g,Rgb.b);
    }

    float BaseRed(float Since)
    {
        return Since<0.f ? 0.f : .35f+.65f*Leaves::Smooth(Since/.40f);
    }

    float Pulse(const Base::PulseEase& State,int32 Cell,float Time)
    {
        const float Full=BaseRed(Time-.35f-.15f*static_cast<float>(Cell));
        // The first pulse can only happen after the unmodified strip reaches red.
        return Full>.00001f ? State.Sample(Cell,14,Time,false).red/Full : 1.f;
    }

    Leaves::Strip Today(int32 Cell,bool bOpen,float Reveal,const Base::AlarmCycle& Alarm,
        const Base::PulseEase& State,bool bReduce,float StutterClock)
    {
        auto Drive=StripAt(bOpen);
        if (!bOpen) return Drive;
        const float Time=Alarm.Clock();
        const bool bLate=FMath::IsFinite(Reveal);
        if (Alarm.Current()==Base::Phase::Armed)
        {
            float Level=1.f;
            if (Cell==4)
            {
                const float T=StutterClock+3.1f;
                const float Wave=.5f+.5f*FMath::Sin(T*3.7f)*(.68f+.32f*FMath::Sin(T*1.13f));
                const float Dropout=frontrooms::migration::lamps::UnityPerlin(T*.92f,7.3f)>.77f ? .38f : 1.f;
                Level=bReduce ? .78f : .78f*(.86f+.14f*Leaves::Unit(Wave))*Dropout;
            }
            Drive.white=Drive.lens=Level;
        }
        else if (Alarm.Current()==Base::Phase::Resetting)
        {
            Drive.white=Base::WhiteRestrike(Time,LineOf(Cell),bReduce);
            if (bLate) Drive.white*=Leaves::Smooth((Time-Reveal)/.4f);
            Drive.lens=Drive.white;
        }
        else
        {
            const float Front=.15f*static_cast<float>(Cell);
            const float Since=Time-Front;
            if (bLate)
                Drive.red=Leaves::Smooth((Time-FMath::Max(Reveal,.35f+Front))/(bReduce?.5f:.4f));
            else if (bReduce)
            {
                Drive.red=Leaves::Smooth(Since/.5f);
                Drive.white=Drive.lens=1.f-Drive.red;
            }
            else
            {
                Drive.white=Leaves::Unit(1.f-Since/Rig.mainsDrop);
                const float After=Since<Rig.mainsDrop ? Rig.afterglow :
                    Rig.afterglow*FMath::Exp(-(Since-Rig.mainsDrop)/Rig.afterglowTau);
                Drive.lens=Leaves::Lerp(After,1.f,Drive.white);
                Drive.red=BaseRed(Since-.35f);
            }
            if (!bReduce) Drive.red*=Pulse(State,Cell,Time);
            Drive.tube=Drive.red;
        }
        return Drive;
    }

    TArray<Leaves::HeadAt,TInlineAllocator<16>> HeadLocations(
        TConstArrayView<FrontRoomsRunStudyEmergency::FUnit> Units,int32 Open)
    {
        TArray<Leaves::HeadAt,TInlineAllocator<16>> Out;
        for (const auto& Unit : Units)
        {
            const bool bGoal=Unit.Cell==INDEX_NONE;
            for (const auto& Head : Unit.Heads)
                Out.Add({Head.DistanceMeters,bGoal || Unit.Cell<Open,bGoal});
        }
        return Out;
    }
}

void AFrontRoomsRunStudyMode::BindLightLeaves()
{
    LightLeavesCameraEpoch=GetWorld()->GetTimeSeconds();
    Mechanism->OnLightLeavesTrip.AddWeakLambda(this,[this]
    {
        const auto* End=Mechanism->GetLightLeaves();
        if (End->Run().lens==Leaves::Lens::TunnelWarp) LightLeavesWarp.Arm();
        else LightLeavesWarp.Reset();
        const int32 Open=Mechanism->GetLightLeavesOpen();
        const auto Heads=HeadLocations(Emergency.GetUnits(),Open);
        TArray<Leaves::StripAt,TInlineAllocator<14>> StripLocations;
        for (int32 Cell=0;Cell<Strips.Num();++Cell)
        {
            StripLocations.Add({LineOf(Cell),Cell<Open,LightLeavesLastStrips[Cell]});
        }
        LightLeavesFeet=Mechanism->GetLightLeavesFeet();
        LightLeavesChase.Trip(End->Run(),LightLeavesFeet,27.f,End->Line(),
            {StripLocations.GetData(),static_cast<size_t>(StripLocations.Num())},{Heads.GetData(),static_cast<size_t>(Heads.Num())});
    });
    const TWeakObjectPtr<AFrontRoomsRunStudyMode> Self(this);
    Mechanism->OnLightLeavesBeforeMotion([Self](float Feet,float Pace)
    {
        if (auto* Mode=Self.Get()) Mode->RefreshLightLeavesLamps(Feet,Pace);
    });
    Mechanism->OnLightLeavesSignal.AddWeakLambda(this,[this](const Leaves::Signal& Signal)
    {
        const auto* End=Mechanism->GetLightLeaves();
        if (Signal.event==Leaves::Event::CloudOrLensTell && End->Run().lens==Leaves::Lens::TunnelWarp)
        {
            LightLeavesWarp.Tell(static_cast<float>(Signal.value-LightLeavesCameraEpoch),
                Leaves::TravelTime(Mechanism->GetLightLeavesFinalLine()-End->Line(),false));
            return;
        }
        if (Signal.event!=Leaves::Event::StartRunway) return;
        const auto& Alarm=Mechanism->GetLightLeavesAlarm();
        const int32 Open=Mechanism->GetLightLeavesOpen();
        const auto Heads=HeadLocations(Emergency.GetUnits(),Open);
        TArray<Leaves::StripAt,TInlineAllocator<14>> StripLocations;
        for (int32 Cell=0;Cell<Strips.Num();++Cell)
            StripLocations.Add({LineOf(Cell),Cell<Open,StripAt(Cell<Open)});
        const auto Runway=LightLeavesChase.StartRunway(Rig,IsReducingFlashes(),2,Alarm.Clock(),
            Alarm.FinalSeatTime(),LightLeavesFeet,End->Line(),Mechanism->GetLightLeavesFinalLine(),
            {StripLocations.GetData(),static_cast<size_t>(StripLocations.Num())},{Heads.GetData(),static_cast<size_t>(Heads.Num())});
        if (End->Run().lens==Leaves::Lens::TunnelWarp) LightLeavesWarp.Runway(Runway.first,Runway.end);
    });
    Mechanism->OnLookBackReset.AddWeakLambda(this,[this]
    {
        LightLeavesChase.Release();
        LightLeavesWarp.Reset();
        LightLeavesPulse.Reset(-1.f,false);
        LightLeavesPreviousPhase=Base::Phase::Armed;
        LightLeavesWindow=LightLeavesWindowFrom=1.f;
        GoalLite.SetGlowScale(1.f);
    });
    LightLeavesPulse.Reset(-1.f,false);
    LightLeavesLastStrips.SetNum(Strips.Num());
    RenderLightLeaves(0.f,IsReducingFlashes());
}

void AFrontRoomsRunStudyMode::RefreshLightLeavesLamps(float Feet,float Pace)
{
    LightLeavesFeet=Feet;
    const auto* End=Mechanism->GetLightLeaves();
    const auto& Alarm=Mechanism->GetLightLeavesAlarm();
    if (!End->LampsLive() || Alarm.Current()!=Base::Phase::Tripped) return;
    const int32 Open=Mechanism->GetLightLeavesOpen();
    const auto Heads=HeadLocations(Emergency.GetUnits(),Open);
    TArray<Leaves::StripAt,TInlineAllocator<14>> StripLocations;
    for (int32 Cell=0;Cell<Strips.Num();++Cell)
        StripLocations.Add({LineOf(Cell),Cell<Open,StripAt(Cell<Open)});
    LightLeavesChase.Carry(Rig,IsReducingFlashes(),Alarm.Clock(),Feet,Pace,End->Line(),
        {StripLocations.GetData(),static_cast<size_t>(StripLocations.Num())},{Heads.GetData(),static_cast<size_t>(Heads.Num())});
}

const USpotLightComponent* AFrontRoomsRunStudyMode::GetLightLeavesStripLight(int32 Cell) const
{
    return Mechanism && Mechanism->GetLightLeaves() && Strips.IsValidIndex(Cell) ? Strips[Cell].Light.Get() : nullptr;
}

bool AFrontRoomsRunStudyMode::IsLightLeavesBlindVisible() const
{
    const auto* Blind=LightLeavesBlind.IsEmpty()?nullptr:LightLeavesBlind[0].Get();
    return Blind && Blind->GetVisibleFlag();
}

void AFrontRoomsRunStudyMode::RenderLightLeaves(float DeltaSeconds,bool bReduce)
{
    LightLeavesStutterClock+=DeltaSeconds;
    TOptional<FVector> Eye;
    const auto* End=Mechanism->GetLightLeaves();
    const auto& Alarm=Mechanism->GetLightLeavesAlarm();
    const auto Phase=Alarm.Current();
    const float Time=Alarm.Clock();
    const int32 Shown=Mechanism->GetLightLeavesShown(),Open=Mechanism->GetLightLeavesOpen();
    if (const auto* Player=GetWorld()->GetFirstPlayerController())
    {
        FVector Position;
        FRotator Rotation;
        Player->GetPlayerViewPoint(Position,Rotation);
        Eye=Position;
    }
    if (Phase!=LightLeavesPreviousPhase)
    {
        if (Phase==Base::Phase::Resetting)
        {
            LightLeavesWindowFrom=LightLeavesWindow;
            LightLeavesChase.Release();
        }
        LightLeavesPreviousPhase=Phase;
    }
    if (!bReduce && Phase==Base::Phase::Tripped)
        LightLeavesPulse.Update(Time,End->HeadMoving() || End->Waiting(),Alarm.FinalSeatTime());

    const auto UpdateHead=[&](int32 Index,const FrontRoomsRunStudyEmergency::FUnit& Unit,
        const FrontRoomsRunStudyEmergency::FHead& Head,float)
    {
        const bool bGoal=Unit.Cell==INDEX_NONE;
        if (Phase!=Base::Phase::Tripped || (!bGoal && Unit.Cell>=Open)) return 0.f;
        float Start=bGoal ? (bReduce?.25f:.35f+.004f*End->Line()) : .35f+Head.DistanceMeters/20.f;
        if (!bGoal) Start=FMath::Max(Start,Mechanism->GetLightLeavesReveal(Unit.Cell));
        const float U=Leaves::Unit((Time-Start)/(bReduce?Rig.reduced:Rig.headRise));
        const float Level=bReduce?Leaves::Smooth(U):U*U;
        return End->LampsLive()?LightLeavesChase.SampleHead(Index,Rig,bReduce,Time,Level,bGoal):Level;
    };
    Emergency.Update(Phase==Base::Phase::Tripped ? Time : -1.f,End->Line(),Shown,Open,bReduce,Eye,UpdateHead);

    const auto SetSection=[&](UStaticMeshComponent& Piece,bool bReveal)
    {
        const FName Profile=bReveal ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName;
        if (LivingSideTrial.Hides(Piece))
        {
            if (Piece.GetVisibleFlag()) Piece.SetVisibility(false);
            if (Piece.GetCollisionProfileName()!=Profile) Piece.SetCollisionProfileName(Profile);
            return;
        }
        if (bReveal==Piece.GetVisibleFlag()) return;
        Piece.SetVisibility(bReveal);
        Piece.SetCollisionProfileName(Profile);
    };
    for (int32 Reserve=0;Reserve<5;++Reserve)
        for (const auto& Weak : LightLeavesReserve[Reserve])
            if (auto* Piece=Weak.Get()) SetSection(*Piece,9+Reserve<Shown);
    for (const auto& Weak : LightLeavesBlind)
        if (auto* Blind=Weak.Get()) SetSection(*Blind,Open<14);

    for (int32 Cell=0;Cell<Strips.Num();++Cell)
    {
        auto& Lamp=Strips[Cell];
        const bool bOpen=Cell<Open,bShown=Cell<Shown;
        const float Reveal=Mechanism->GetLightLeavesReveal(Cell);
        auto Drive=Today(Cell,bOpen,Reveal,Alarm,LightLeavesPulse,bReduce,LightLeavesStutterClock);
        if (End->LampsLive() && Phase==Base::Phase::Tripped)
        {
            auto Red=StripAt(bOpen);
            Red.red=Red.tube=bReduce?1.f:Pulse(LightLeavesPulse,Cell,Time);
            const float Front=.15f*static_cast<float>(Cell);
            const float Settles=bReduce?Front+Rig.reduced:.35f+Front+Rig.resetRise;
            const float Late=FMath::IsFinite(Reveal) ? FMath::Max(Reveal,.35f+Front)+(bReduce?Rig.reduced:Rig.resetRise) : Settles;
            Drive=LightLeavesChase.SampleStrip(Cell,Rig,bReduce,Time,FMath::Max(Settles,Late),Drive,Red);
        }
        LightLeavesLastStrips[Cell]=Drive;
        Lamp.Housing->SetVisibility(bShown);
        Lamp.White->SetVisibility(bShown);
        Lamp.Red->SetVisibility(bShown);
        const float White=WhitePower*Drive.white,Red=RedPower*Drive.red,Sum=White+Red;
        Lamp.Light->SetVisibility(bShown && Sum>.0005f);
        Lamp.Light->SetIntensity(FrontRoomsPhotometry::SpotLumens(Sum,Lamp.Light->OuterConeAngle));
        if (Sum>.0005f) Lamp.Light->SetLightColor((Color(Drive.whiteColor)*White+Color(Drive.redColor)*Red)/Sum);
        const auto& Lenses=LightLeavesLenses[Cell];
        const auto WhiteGlow=Color(Drive.lensColor)*Drive.lens;
        const auto Bounce=TubeBounce*Drive.lens;
        const auto Burn=Color(Drive.tubeColor)*Leaves::Unit(Drive.tube);
        const FLinearColor RedGlow(FMath::Max(Bounce.R,Burn.R),FMath::Max(Bounce.G,Burn.G),FMath::Max(Bounce.B,Burn.B));
        if (auto* Lens=Lenses.White.Get())
            Lens->SetVectorParameterValue(FrontRoomsRunLightLeavesVisuals::DriveName,FrontRoomsLampLens::LinearPropertyBlockEmission(WhiteGlow));
        if (auto* Lens=Lenses.Red.Get())
            Lens->SetVectorParameterValue(FrontRoomsRunLightLeavesVisuals::DriveName,FrontRoomsLampLens::LinearPropertyBlockEmission(RedGlow));
    }

    float Lite=1.f;
    if (End->LampsLive() && End->Run().swallow)
        Lite=LightLeavesChase.DoorLight(Rig,bReduce,Time);
    else if (Phase==Base::Phase::Resetting)
    {
        const float Cell=FMath::FloorToFloat((Mechanism->GetLightLeavesFinalLine()-.1f)/3.f);
        Lite=Leaves::Lerp(LightLeavesWindowFrom,1.f,Leaves::Smooth((Time-(.45f+.15f*Cell))/(bReduce?.5f:.4f)));
    }
    if (!FMath::IsNearlyEqual(Lite,LightLeavesWindow,.0001f))
    {
        LightLeavesWindow=Lite;
        GoalLite.SetGlowScale(Lite);
    }
}
