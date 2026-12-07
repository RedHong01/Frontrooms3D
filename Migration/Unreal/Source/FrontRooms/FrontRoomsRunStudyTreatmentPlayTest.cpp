#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Run=frontrooms::migration::run_recede;
    using Treatment=frontrooms::migration::run_study::Treatment;

    class FTreatmentPlay final : public IAutomationLatentCommand
    {
    public:
        FTreatmentPlay(FAutomationTestBase& InTest,float InFinalLine)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+85.),FinalLine(InFinalLine) {}

        ~FTreatmentPlay() override
        {
            if (bShiftHeld) Send(EKeys::LeftShift,IE_Released);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 treatment switch at %.0f m timed out in stage %d."),FinalLine,int32(Step)));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (!Walker || !Rig || !Viewport->Viewport || Player->GetViewTarget()!=Walker) return false;
            Client=Viewport;
            InputPlayer=Player;
            const Treatment Active=Mode->GetSelectedTreatment();
            const auto* Leaves=Rig->GetLightLeaves();
            if (Step!=EStage::Begin)
            {
                if (!Test.TestTrue(TEXT("Treatment switching keeps the same actual world, game mode, pawn and body"),
                    OriginalWorld.Get()==World && OriginalMode.Get()==Mode && OriginalWalker.Get()==Walker &&
                    Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()==CapsuleHalf &&
                    Rig->GetLightLeavesFinalLine()==FinalLine)) return true;
            }

            switch (Step)
            {
                case EStage::Begin:
                    if (!Test.TestTrue(TEXT("Start from actual row 25 in the selected long/short layout"),
                        Active==Treatment::LightLeaves && Leaves && Leaves->PickIndex()==24 &&
                        Rig->GetLightLeavesFinalLine()==FinalLine && !Rig->IsReducingFlashes() &&
                        !FrontRoomsProceduralLighting::GetReduceFlashing())) return true;
                    OriginalWorld=World;
                    OriginalMode=Mode;
                    OriginalWalker=Walker;
                    CapsuleHalf=Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
                    {
                        FMinimalViewInfo Initial;
                        Walker->CalcCamera(0.f,Initial);
                        BaseFOV=Initial.FOV;
                    }
                    Place(*Walker,1025.);
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Step=EStage::Warp;
                    return false;
                case EStage::Warp:
                    if (Mode->GetLightLeavesCameraWidening(1.f)<2.f) return false;
                    Press(EKeys::N);
                    Step=EStage::QueuedRow;
                    return false;
                case EStage::QueuedRow:
                    if (!Leaves || Leaves->QueuedIndex()!=0) return false;
                    if (!Test.TestTrue(TEXT("N is queued while the original row is already running"),Leaves->RunIndex()==24)) return true;
                    Player->SetControlRotation(FRotator(0.,42.,0.));
                    SavedLocation=Walker->GetActorLocation();
                    SavedAim=Player->GetControlRotation();
                    Move(*Rig,EStage::LookBack);
                    return false;
                case EStage::LookBack:
                    if (Active!=Treatment::LookBack) return false;
                    {
                        FMinimalViewInfo View;
                        Walker->CalcCamera(0.f,View);
                        if (!Test.TestTrue(TEXT("X clears the outgoing camera and keeps a safe walker and exact aim"),
                            Replaced(*World,*Rig) && Rig->GetLookBack() &&
                            Rig->GetLookBackAlarm().Current()==Run::look_back::Phase::Armed &&
                            View.FOV==BaseFOV && FVector::Dist2D(SavedLocation,Walker->GetActorLocation())<.5 &&
                            Player->GetControlRotation().Equals(SavedAim,.001))) return true;
                    }
                    Press(EKeys::N);
                    Step=EStage::Tail;
                    return false;
                case EStage::Tail:
                    if (!Rig->GetLookBack() || !Rig->GetLookBack()->AtStep()) return false;
                    Place(*Walker,3000.);
                    Move(*Rig,EStage::DreamRun);
                    return false;
                case EStage::DreamRun:
                    if (Active!=Treatment::DreamRun) return false;
                    if (!Test.TestTrue(TEXT("Unsafe restored-corridor position goes to the actual two-metre entrance"),
                        Replaced(*World,*Rig) && Mode->GetDreamRun().IsReady() &&
                        Mode->GetDreamRun().GetPhase()==FrontRoomsRunDreamRun::Source::Alarm::Armed &&
                        FMath::IsNearlyEqual(Walker->GetActorLocation().X,-200.,.1) &&
                        Player->GetControlRotation().Equals(FRotator::ZeroRotator,.001))) return true;
                    Press(EKeys::T);
                    Step=EStage::BeltTrip;
                    return false;
                case EStage::BeltTrip:
                    if (Mode->GetDreamRun().GetPhase()!=FrontRoomsRunDreamRun::Source::Alarm::Tripped) return false;
                    Press(EKeys::N);
                    Step=EStage::BeltQueue;
                    return false;
                case EStage::BeltQueue:
                    if (!Mode->GetDreamRun().GetBelt().PendingGentle()) return false;
                    Place(*Walker,1400.);
                    Move(*Rig,EStage::Today);
                    return false;
                case EStage::Today:
                    if (Active!=Treatment::Today) return false;
                    if (!Test.TestTrue(TEXT("5 wraps to 1 and an arrival beyond FD1 does not immediately trip the new room"),
                        Replaced(*World,*Rig) && Rig->GetMotion() && Rig->GetMotion()->Current().phase==Run::Phase::Armed &&
                        FMath::IsNearlyEqual(Walker->GetActorLocation().X,1400.,.5))) return true;
                    Press(EKeys::F);
                    Step=EStage::LocalF;
                    return false;
                case EStage::LocalF:
                    if (!FrontRoomsStructuresGallery::SP7ReduceFlashing(*World)) return false;
                    Move(*Rig,EStage::FarShore);
                    return false;
                case EStage::FarShore:
                    if (Active!=Treatment::FarShore) return false;
                    if (!Test.TestTrue(TEXT("X from the default mode opens a real authored far shore without a synthetic trip"),
                        Replaced(*World,*Rig) && Mode->GetFarShore().GetCycle() &&
                        Mode->GetFarShore().GetCycle()->CurrentAlarm()==Run::far_shore::Alarm::Armed &&
                        Rig->IsReducingFlashes() && !FrontRoomsProceduralLighting::GetReduceFlashing())) return true;
                    Press(EKeys::N);
                    Step=EStage::Gate;
                    return false;
                case EStage::Gate:
                    if (Mode->GetFarShore().GetCycle()->GateOn()) return false;
                    Send(EKeys::LeftShift,IE_Pressed);
                    bShiftHeld=true;
                    Step=EStage::Shift;
                    return false;
                case EStage::Shift:
                    if (!Player->IsInputKeyDown(EKeys::LeftShift)) return false;
                    Move(*Rig,EStage::Previous);
                    return false;
                case EStage::Previous:
                    if (Active!=Treatment::Today) return false;
                    Send(EKeys::LeftShift,IE_Released);
                    bShiftHeld=false;
                    if (!Test.TestTrue(TEXT("Shift+X selects the previous treatment without duplicate mechanisms"),Replaced(*World,*Rig)))
                        return true;
                    Move(*Rig,EStage::GateRetained);
                    return false;
                case EStage::GateRetained:
                    if (Active!=Treatment::FarShore) return false;
                    if (!Test.TestTrue(TEXT("Far Shore retains its own N gaze choice"),Replaced(*World,*Rig) &&
                        Mode->GetFarShore().GetCycle() && !Mode->GetFarShore().GetCycle()->GateOn())) return true;
                    Move(*Rig,EStage::RowRetained);
                    return false;
                case EStage::RowRetained:
                    if (Active!=Treatment::LightLeaves) return false;
                    if (!Test.TestTrue(TEXT("Returning to Light Leaves applies the queued native row and retains local F"),
                        Replaced(*World,*Rig) && Leaves && Leaves->PickIndex()==0 && Leaves->RunIndex()==0 &&
                        Leaves->CurrentPhase()==Run::light_leaves::Phase::Armed && Rig->IsReducingFlashes())) return true;
                    Move(*Rig,EStage::TailRetained);
                    return false;
                case EStage::TailRetained:
                    if (Active!=Treatment::LookBack) return false;
                    if (!Test.TestTrue(TEXT("Don't Look Back retains its original N tail preference"),
                        Replaced(*World,*Rig) && Rig->GetLookBack() && Rig->GetLookBack()->AtStep())) return true;
                    Move(*Rig,EStage::BeltRetained);
                    return false;
                default:
                    if (Active!=Treatment::DreamRun) return false;
                    Test.TestTrue(TEXT("Dream Run promotes its queued belt speed and enters with one new mechanism"),
                        Replaced(*World,*Rig) && Mode->GetDreamRun().IsReady() && Mode->GetDreamRun().GetBelt().Gentle() &&
                        !Mode->GetDreamRun().GetBelt().Pending() &&
                        Mode->GetDreamRun().GetPhase()==FrontRoomsRunDreamRun::Source::Alarm::Armed &&
                        Rig->IsReducingFlashes() && !FrontRoomsProceduralLighting::GetReduceFlashing());
                    Mode->ToggleLocalReduceFlashing();
                    return true;
            }
        }

    private:
        static void Place(AFrontRoomsRunStudyWalker& Walker,double At)
        {
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetActorLocation({At,0.,Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.},
                false,nullptr,ETeleportType::TeleportPhysics);
        }

        void Send(FKey Key,EInputEvent Event)
        {
            const auto* Viewport=Client.Get();
            if (auto* Player=InputPlayer.Get(); Player && Viewport && Viewport->Viewport)
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
        }

        void Press(FKey Key)
        {
            Send(Key,IE_Pressed);
            Send(Key,IE_Released);
        }

        enum class EStage
        {
            Begin,Warp,QueuedRow,LookBack,Tail,DreamRun,BeltTrip,BeltQueue,Today,LocalF,FarShore,Gate,
            Shift,Previous,GateRetained,RowRetained,TailRetained,BeltRetained
        };

        void Move(const AFrontRoomsRecedingRun& Rig,EStage To)
        {
            OldRig=&Rig;
            Press(EKeys::X);
            Step=To;
        }

        bool Replaced(UWorld& World,const AFrontRoomsRecedingRun& Rig) const
        {
            if (OldRig.IsValid() || OldRig.GetEvenIfUnreachable()==&Rig) return false;
            int32 Count=0;
            for (TActorIterator<AFrontRoomsRecedingRun> It(&World);It;++It) ++Count;
            return Count==1;
        }

        FAutomationTestBase& Test;
        double Deadline;
        const float FinalLine;
        EStage Step=EStage::Begin;
        TWeakObjectPtr<UWorld> OriginalWorld;
        TWeakObjectPtr<AFrontRoomsRunStudyMode> OriginalMode;
        TWeakObjectPtr<AFrontRoomsRunStudyWalker> OriginalWalker;
        TWeakObjectPtr<const AFrontRoomsRecedingRun> OldRig;
        TWeakObjectPtr<UGameViewportClient> Client;
        TWeakObjectPtr<APlayerController> InputPlayer;
        FVector SavedLocation;
        FRotator SavedAim;
        float CapsuleHalf=0.f,BaseFOV=0.f;
        bool bShiftHeld=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyTreatmentLong,"FrontRooms.Run.Study.TreatmentSwitch.Long",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyTreatmentLong::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTreatmentPlay(*this,42.f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyTreatmentShort,"FrontRooms.Run.Study.TreatmentSwitch.Short",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyTreatmentShort::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTreatmentPlay(*this,36.f));
    return true;
}

#endif
