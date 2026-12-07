#include "FrontRoomsRunStudy.h"

#include "Components/CapsuleComponent.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "GameFramework/PlayerController.h"

namespace
{
    namespace Study=frontrooms::migration::run_study;
    using Key=Study::FrameKey;
}

bool AFrontRoomsRunStudyMode::IsStudyArmed() const
{
    if (const auto* Shore=FarShore.GetCycle())
        return Shore->CurrentAlarm()==FrontRoomsRunFarShore::Source::Alarm::Armed;
    if (DreamRun.IsReady()) return DreamRun.GetPhase()==FrontRoomsRunDreamRun::Source::Alarm::Armed;
    return Mechanism && Mechanism->GetStudyAlarm().Current()==frontrooms::migration::run_recede::look_back::Phase::Armed;
}

void AFrontRoomsRunStudyMode::ApplyFrameChoices()
{
    if (Mechanism) Mechanism->SetStudyFrameChoices(FrameChoices.bodyT2,FrameChoices.EffectiveLook()==0);
}

void AFrontRoomsRunStudyMode::ApplyEntranceChoice()
{
    if (!Mechanism || !Mechanism->IsStaticStudy()) return;
    Entrance.Select(FrameChoices.doorEntrance);
    Mechanism->SetStudyDoorEntrance(FrameChoices.doorEntrance);
    SetGoalOpen(false);
}

void AFrontRoomsRunStudyMode::RearmFrameChoices()
{
    if (!IsStudyArmed()) return;
    if (FrameChoices.pendingLook<0 && FrameChoices.pendingBody<0 && FrameChoices.pendingTube<0 && FrameChoices.pendingDoor<0)
        return;
    const bool bEntranceApplied=FrameChoices.Rearm(!Mechanism->IsStaticStudy());
    ApplyFrameChoices();
    if (bEntranceApplied) ApplyEntranceChoice();
}

void AFrontRoomsRunStudyMode::QueueStudyInput(FKey Pressed)
{
    const TPair<FKey,Key> Bindings[]={{EKeys::L,Key::Look},{EKeys::N,Key::Row},{EKeys::T,Key::Alarm},
        {EKeys::F,Key::Reduce},{EKeys::V,Key::Length},{EKeys::B,Key::Body},{EKeys::Y,Key::Reset},{EKeys::O,Key::Entrance},{EKeys::H,Key::Tube},{EKeys::X,Key::Treatment},
        {EKeys::R,Key::RepeatStop},{EKeys::LeftBracket,Key::PreviousStop},{EKeys::RightBracket,Key::NextStop}};
    for (const auto& Binding : Bindings)
    {
        if (Pressed!=Binding.Key) continue;
        PendingStudyInput|=Study::KeyFlag(Binding.Value);
        if (Binding.Value==Key::Row || Binding.Value==Key::Treatment)
        {
            const auto* Player=GetWorld()->GetFirstPlayerController();
            const bool bReverse=Player && (Player->IsInputKeyDown(EKeys::LeftShift) || Player->IsInputKeyDown(EKeys::RightShift));
            if (Binding.Value==Key::Row) bReverseRow=bReverse;
            else bReverseTreatment=bReverse;
        }
        break;
    }
}

void AFrontRoomsRunStudyMode::ProcessStudyInput()
{
    auto* Player=GetWorld()->GetFirstPlayerController();
    auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
    if (!Walker) return;

    const auto RecoverFall=[this,Walker]
    {
        if (!Mechanism) return;
        const auto Height=Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const auto Corridor=Mechanism->GetRootComponent()->GetComponentTransform();
        const FVector Feet=Corridor.InverseTransformPosition(Walker->GetActorLocation()-FVector::UpVector*Height);
        if (Feet.Z < -300.) GoToStudyStop(*Walker,0);
    };

    const uint16 Pending=PendingStudyInput;
    if (PendingGalleryDigit!=INDEX_NONE)
    {
        const int32 Digit=PendingGalleryDigit;
        PendingGalleryDigit=INDEX_NONE;
        PendingStudyInput=0;
        if (Digit==9) GoToStudyStop(*Walker,0);
        else if (FrontRoomsStructuresGallery::Open(*GetWorld(),Digit,true)) return;
        RecoverFall();
        if (Pending&Study::KeyFlag(Key::Treatment)) CycleRunTreatment(*Walker,bReverseTreatment);
        return;
    }
    if (Pending==0)
    {
        RecoverFall();
        return;
    }
    RearmFrameChoices();
    PendingStudyInput=0;
    Study::ApplyFrameKeys(Pending,[this,Walker,&RecoverFall](Key Action)
    {
        switch (Action)
        {
            case Key::Look:
                FrameChoices.PressL(IsStudyArmed());
                ApplyFrameChoices();
                break;
            case Key::Row: ToggleLookBackTailTiming(bReverseRow); break;
            case Key::Alarm: PressLookBackAlarm(); break;
            case Key::Reduce: ToggleLocalReduceFlashing(); break;
            case Key::Length: CycleRunLength(*Walker); break;
            case Key::Body:
                FrameChoices.PressB(IsStudyArmed());
                ApplyFrameChoices();
                break;
            case Key::Reset: ResetLookBackRoom(*Walker); break;
            case Key::Entrance:
                if (Mechanism && FrameChoices.PressO(IsStudyArmed(),!Mechanism->IsStaticStudy())) ApplyEntranceChoice();
                break;
            case Key::Tube:
                FrameChoices.PressH(IsStudyArmed());
                ApplyFrameChoices();
                break;
            case Key::Treatment:
                // The gallery checks falls after host keys, before the district's X.
                RecoverFall();
                CycleRunTreatment(*Walker,bReverseTreatment);
                break;
            case Key::RepeatStop: ShiftStudyStop(*Walker,0); break;
            case Key::PreviousStop: ShiftStudyStop(*Walker,-1); break;
            case Key::NextStop: ShiftStudyStop(*Walker,1); break;
        }
    });
    if (!(Pending&Study::KeyFlag(Key::Treatment))) RecoverFall();
}
