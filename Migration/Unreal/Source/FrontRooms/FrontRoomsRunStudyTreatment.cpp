#include "FrontRoomsRunStudy.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace RunStudy=frontrooms::migration::run_study;
namespace RunLookBack=frontrooms::migration::run_recede::look_back;

bool AFrontRoomsRunStudyMode::BuildSelectedStudy()
{
    const auto& Options=StudyPreferences;
    const auto Length=RunStudy::DescribeLength(Options.variant);
    const bool bReceding=Length.Receding();
    const bool bLookBack=bReceding && Options.treatment==Treatment::LookBack;
    const bool bFarShore=bReceding && Options.treatment==Treatment::FarShore;
    const bool bDreamRun=bReceding && Options.treatment==Treatment::DreamRun;
    const int32 Row=bReceding && Options.treatment==Treatment::LightLeaves?Options.leavesRow:INDEX_NONE;
    const bool bLivingSide=Options.livingSide && Length.final==42.f && Row>=21 && Row<=23;
    using Look=FrontRoomsRunFarShore::Source::Look;
    if (!BuildStudy(Options.phoneStrips,bLookBack,Options.tailAtStep,bFarShore,bDreamRun,
        static_cast<Look>(Options.look),Row,Options.variant,bLivingSide))
        return false;

    if (bFarShore) FarShore.RestoreGateChoice(Options.farGate);
    if (bDreamRun) DreamRun.RestoreBeltChoice(Options.gentleBelt);
    return true;
}

RunStudy::Preferences AFrontRoomsRunStudyMode::ReadStudyPreferences() const
{
    auto Options=StudyPreferences;
    Options.look=FrameChoices.SelectedLook();
    Options.bodyT2=FrameChoices.SelectedBody();
    Options.tube=FrameChoices.SelectedTube();
    Options.doorEntrance=!RunStudy::DescribeLength(Options.variant).Receding() && FrameChoices.SelectedDoor();
    if (Mechanism)
    {
        if (const auto* Leaves=Mechanism->GetLightLeaves()) Options.leavesRow=Leaves->QueuedIndex();
        if (const auto* LookBack=Mechanism->GetLookBack()) Options.tailAtStep=LookBack->AtStep();
    }
    if (const auto* Cycle=FarShore.GetCycle()) Options.farGate=Cycle->GateOn();
    if (DreamRun.IsReady())
    {
        const auto& Belt=DreamRun.GetBelt();
        Options.gentleBelt=Belt.Pending()?Belt.PendingGentle():Belt.Gentle();
    }
    return Options;
}

void AFrontRoomsRunStudyMode::BindDreamWalker(AFrontRoomsRunStudyWalker& Walker)
{
    if (!DreamRun.IsReady()) return;
    AddTickPrerequisiteActor(&Walker);
    DreamRun.Rebase(Walker);
    DreamOptics.UpdateFeet(DreamRun.ReadFeet(Walker),DreamRun.GetPhase(),DreamRun.GetClock(),
        DreamRun.GetLook(),IsShortRoomVisible());
}

void AFrontRoomsRunStudyMode::ReleaseTreatment()
{
    LivingSideTrial.Reset();
    LightLeavesWarp.Reset();
    LightLeavesBreath.Reset();
    if (LookBackGrit)
    {
        LookBackGrit->Stop();
        LookBackGrit.Reset();
    }
    FarShore.Shutdown();
    DreamOptics.Shutdown();
    DreamRun.Shutdown();
}

void AFrontRoomsRunStudyMode::DiscardStudy(AFrontRoomsRunStudyWalker& Walker)
{
    if (DreamRun.IsReady()) RemoveTickPrerequisiteActor(&Walker);
    if (const auto* Base=Cast<UActorComponent>(Walker.GetMovementBaseObject());
        Mechanism && Base && Base->GetOwner()==Mechanism)
        Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    ReleaseTreatment();
    if (Mechanism)
    {
        RemoveTickPrerequisiteActor(Mechanism);
        Mechanism->SetActorEnableCollision(false);
        Mechanism->Destroy();
        Mechanism=nullptr;
    }

    // The mechanism owns all outgoing shell, light and goal components.
    // Give the replacement the same initial transient state as first entry.
    GoalLite={};
    Entrance={};
    LightLeavesChase={};
    LightLeavesPulse={};
    LightLeavesWindow=LightLeavesWindowFrom=1.f;
    LightLeavesFeet=0.f;
    LightLeavesCameraEpoch=0.;
    LightLeavesPreviousPhase=RunLookBack::Phase::Armed;
    LightLeavesLenses.Reset();
    LightLeavesLastStrips.Reset();
    LightLeavesStutterClock=0.f;
    for (auto& Reserve:LightLeavesReserve) Reserve.Reset();
    LightLeavesBlind.Reset();
    LookBackPulse={};
    ShortRoomRoot.Reset();
    GoalCabinet.Reset();
    LookBackPanicBar.Reset();
    ShortRoomCollision.Reset();
    ShortRoomLens.Reset();
    ShortRoomLensDrive.Reset();
    ShortRoomSpot.Reset();
    ShortRoomFill.Reset();
    GoalCabinetHome=FTransform::Identity;
    ShortRoomLevel=0.f;
    bLookBackKnocked=false;
    LookBackLightPhase=RunLookBack::Phase::Armed;
    Strips.Reset();
    LookBackHallLights.Reset();
    Emergency={};
    LightClock=FinalSeatAt=-1.f;
    bGoalOpen=false;
    GoalCollider=nullptr;
}

void AFrontRoomsRunStudyMode::CycleRunTreatment(AFrontRoomsRunStudyWalker& Walker,bool bReverse)
{
    auto* Player=Cast<APlayerController>(Walker.GetController());
    if (!Player || !Mechanism) return;
    StudyPreferences=ReadStudyPreferences();
    if (!RunStudy::DescribeLength(StudyPreferences.variant).Receding())
    {
        StudyPreferences.treatment=RunStudy::NextTreatment(StudyPreferences.treatment,bReverse);
        ResetLookBackRoom(Walker);
        return;
    }

    const FTransform Corridor=Mechanism->GetRootComponent()->GetComponentTransform();
    const FVector OriginalPosition=Walker.GetActorLocation();
    const float Travel=static_cast<float>(Corridor.InverseTransformPosition(OriginalPosition).X/100.);
    // Far Shore's existing reset checks the authored restored gate/frame collider set.
    // Other modes use the same original 26.55–42.1m interval before the hall.
    ResetLookBackRoom(Walker);
    if (RunLookBack::AlarmCycle::ReturnsToEntrance(Travel,27.f) ||
        !Walker.GetActorLocation().Equals(OriginalPosition,.01))
        GoToStudyStop(Walker,0);

    DiscardStudy(Walker);
    const Treatment Requested=RunStudy::NextTreatment(StudyPreferences.treatment,bReverse);
    StudyPreferences.treatment=Requested;
    bool bBuilt=false;
    if (!FailedTreatments.Contains(Requested))
    {
        bBuilt=BuildSelectedStudy();
        if (!bBuilt) FailedTreatments.Add(Requested);
    }
    if (!bBuilt && Requested!=Treatment::Today)
    {
        DiscardStudy(Walker);
        StudyPreferences.treatment=Treatment::Today;
        bBuilt=BuildSelectedStudy();
        StudyPreferences.treatment=Requested;
        UE_LOG(LogTemp,Warning,TEXT("SP7 treatment %d could not be restored; the selected row is retained and Today's route is used."),
            static_cast<int32>(Requested));
    }
    if (!bBuilt)
    {
        DiscardStudy(Walker);
        UE_LOG(LogTemp,Error,TEXT("SP7 could not restore its native route while changing treatments."));
        return;
    }

    // A retained position past FD1 must not be interpreted as a new physical crossing.
    // The original ResetRoom seeds the previous foot position after the overlap check.
    Mechanism->SeedStudyArrival(Walker);
    FarShore.SeedArrival(*Player);
    BindDreamWalker(Walker);
}

