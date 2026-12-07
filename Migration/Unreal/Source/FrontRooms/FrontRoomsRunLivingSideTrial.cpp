#include "FrontRoomsRunLivingSideTrial.h"

#include "Camera/CameraTypes.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "../../../UnrealCore/FrontRoomsRunLivingSideR15.hpp"

namespace
{
    namespace Run=frontrooms::migration::run_recede;
    namespace Leaves=Run::light_leaves;
    namespace R15=Leaves::living::r15;
    using FrontRoomsRunLightLeavesSide::FMaterials;

    UMaterialInterface* Material(const TCHAR* Name)
    {
        const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
    }

    bool HasLivingSide(const Leaves::Option& Row)
    {
        return (Row.lens==Leaves::Lens::None &&
            (Row.wall==Leaves::Living::Corridor || Row.wall==Leaves::Living::Sees)) ||
            (Row.lens==Leaves::Lens::TunnelBreath && Row.wall==Leaves::Living::Corridor);
    }

    bool Wants(const AFrontRoomsRecedingRun& Rig)
    {
        const auto* End=Rig.GetLightLeaves();
        return End && HasLivingSide(End->Pick()) && Rig.GetLightLeavesFinalLine()==Leaves::Length;
    }

    Leaves::Point ToSource(FVector LocalCm)
    {
        return {float(LocalCm.Y*.01),float(LocalCm.Z*.01),float(LocalCm.X*.01)};
    }
}

bool FFrontRoomsRunLivingSideTrial::Build(AFrontRoomsRunStudyMode& Mode,AFrontRoomsRecedingRun& Mechanism,
    UStaticMesh& UnitCube,TConstArrayView<UPrimitiveComponent*> Stock,TConstArrayView<UPrimitiveComponent*> Cove)
{
    if(bReady || Stock.IsEmpty() || !Wants(Mechanism)) return false;
    const FMaterials Materials{Material(TEXT("RunB_BlockLower_LivingHead")),Material(TEXT("RunB_BlockUpper_LivingHead")),
        Material(TEXT("RunB_BlockCore_LivingHead")),Material(TEXT("RunB_BlockCore_LivingCavity")),Material(TEXT("RunB_BlockMortar"))};
    const auto Fixture=R15::Fixtures();
    if(!Scene.Build(Mechanism,*Mechanism.GetRootComponent(),UnitCube,
        MakeArrayView(Fixture.data(),static_cast<int32>(Fixture.size())),Materials))
    {
        UE_LOG(LogTemp,Error,TEXT("SP7 R15 Living Side requires -RunLightLeavesLivingHeadOnly and -RunLightLeavesLivingSideOnly materials."));
        return false;
    }
    Layout=Scene.GetLayout();
    if(Layout.Bricks!=3164 || Layout.Pins!=1302 || Layout.PinnedBricks!=1511 || Layout.SupportLinks!=5880)
    {
        Scene.Reset();
        UE_LOG(LogTemp,Error,TEXT("SP7 R15 Living Side source fixture counts differ from the original row 22 capture."));
        return false;
    }
    for(auto* Part:Stock) Finishes.Add(Part);
    for(auto* Part:Cove) Coves.Add(Part);
    TreatmentEpoch=Mechanism.GetWorld()->GetTimeSeconds();
    bReady=true;
    if(!Arm(Mechanism))
    {
        Reset();
        return false;
    }

    auto* Rig=&Mechanism;
    Rig->OnLightLeavesTrip.AddWeakLambda(&Mode,[this,Rig]
    {
        if(!Wants(*Rig) || !HasLivingSide(Rig->GetLightLeaves()->Run())) return;
        const bool bRunSees=Rig->GetLightLeaves()->Run().wall==Leaves::Living::Sees;
        if((!bActive || bSees!=bRunSees) && !Arm(*Rig)) return;
        Scene.Trip(FMath::Clamp(Rig->GetLightLeavesFeet(),0.f,Leaves::Length),Leaves::FrontSpeed,27.f,Rig->GetLightLeavesFinalLine());
    });
    Rig->OnLightLeavesSignal.AddWeakLambda(&Mode,[this,Rig](const Leaves::Signal& Signal)
    {
        if(!bActive || !HasLivingSide(Rig->GetLightLeaves()->Run()) || Signal.event!=Leaves::Event::CloudOrLensTell) return;
        const auto& Alarm=Rig->GetLightLeavesAlarm();
        const float Tell=static_cast<float>(Signal.value-TreatmentEpoch);
        const float Land=Tell+Leaves::TellTime+Leaves::TravelTime(Rig->GetLightLeavesFinalLine()-27.f,false)-Leaves::RampDown;
        Scene.Tell(Tell,Alarm.Clock(),Land);
    });
    Rig->OnLookBackReset.AddWeakLambda(&Mode,[this,Rig]
    {
        if(!bReady) return;
        if(Wants(*Rig)) Arm(*Rig);
        else Exit();
    });
    return true;
}

bool FFrontRoomsRunLivingSideTrial::Arm(AFrontRoomsRecedingRun& Mechanism)
{
    Frame={};
    TArray<UPrimitiveComponent*> Stock;
    for(const auto& Weak:Finishes)
        if(auto* Part=Weak.Get())Stock.Add(Part);
    bSees=Wants(Mechanism) && Mechanism.GetLightLeaves()->Pick().wall==Leaves::Living::Sees;
    if(!bReady || !Wants(Mechanism) || !Scene.Arm(bSees,Stock))
    {
        Exit();
        return false;
    }
    bActive=true;
    for(const auto& Weak:Coves)
        if(auto* Part=Weak.Get())Part->SetVisibility(true);
    return true;
}

void FFrontRoomsRunLivingSideTrial::Tick(AFrontRoomsRecedingRun& Mechanism,float DeltaSeconds,bool bReduced)
{
    if(!bReady)return;
    if(!Wants(Mechanism))
    {
        Exit();
        return;
    }
    const auto* End=Mechanism.GetLightLeaves();
    if((!bActive || bSees!=(End->Pick().wall==Leaves::Living::Sees)) && !Arm(Mechanism)) return;

    auto* World=Mechanism.GetWorld();
    auto* Player=World?World->GetFirstPlayerController():nullptr;
    APawn* Pawn=Player ? Player->GetPawn<APawn>() : nullptr;
    if(!Pawn) return;
    const auto& Alarm=Mechanism.GetLightLeavesAlarm();
    const bool bResetting=Alarm.Current()==Run::look_back::Phase::Resetting;
    const float Now=static_cast<float>(World->GetTimeSeconds()-TreatmentEpoch);
    if(bResetting)Scene.Calm();
    const FTransform Corridor=Mechanism.GetRootComponent()->GetComponentTransform();
    const FVector Feet=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
    FVector Eye;
    FRotator Facing;
    if(Player->IsLocalController() && Player->GetViewTarget()==Pawn)
    {
        FMinimalViewInfo View;
        Pawn->CalcCamera(DeltaSeconds,View);
        Eye=View.Location;
    }
    else Player->GetPlayerViewPoint(Eye,Facing);

    const auto LocalFeet=ToSource(Corridor.InverseTransformPosition(Feet));
    // Unity differentiates walking displacement, except for a scene jump. SP7's native
    // corridor applies no external push to the walker during this treatment.
    const float WalkSpeed=PreviousFeet ?
        FrontRoomsRunLightLeavesSide::Source::WalkerSpeed(*PreviousFeet,LocalFeet,{},DeltaSeconds) : 0.f;
    PreviousFeet=LocalFeet;
    Frame=Scene.Tick({Now,DeltaSeconds,
        Alarm.Clock(),End->Line(),End->HeadSpeed(),WalkSpeed,LocalFeet,
        ToSource(Corridor.InverseTransformPosition(Eye)),End->HeadMoving(),bReduced});
}

bool FFrontRoomsRunLivingSideTrial::Hides(const UPrimitiveComponent& Part) const
{
    return bActive && Part.ComponentTags.Contains(TEXT("SP7LivingSideStock"));
}

void FFrontRoomsRunLivingSideTrial::Exit()
{
    if(!bActive)return;
    Scene.Exit();
    for(const auto& Weak:Coves)
        if(auto* Part=Weak.Get())Part->SetVisibility(false);
    bActive=false;
    Frame={};
}

void FFrontRoomsRunLivingSideTrial::Reset()
{
    Exit();
    Scene.Reset();
    Finishes.Reset();
    Coves.Reset();
    PreviousFeet.Reset();
    TreatmentEpoch=0.;
    bReady=false;
}
