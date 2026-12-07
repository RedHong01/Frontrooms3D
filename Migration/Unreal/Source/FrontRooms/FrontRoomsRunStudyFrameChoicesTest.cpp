#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Run=frontrooms::migration::run_recede;
    namespace Leaves=Run::light_leaves;
    using Phase=Run::look_back::Phase;
    using Choice=frontrooms::migration::run_study::Treatment;

    class FFrameChoicesPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FFrameChoicesPlay(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+60.) {}
        ~FFrameChoicesPlay() override
        {
            if (bHasFixed)
            {
                FApp::SetFixedDeltaTime(OriginalDelta);
                FApp::SetUseFixedTimeStep(bOriginalFixed);
            }
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 B/H script timed out in step %d."),int32(Step)));
                return true;
            }

            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (!Viewport || !Viewport->Viewport || !Pawn || !Rig || Player->GetViewTarget()!=Pawn) return false;
            const auto& State=Mode->GetFrameChoices();
            const auto& Alarm=Rig->GetStudyAlarm();
            const auto* End=Rig->GetLightLeaves();

            const auto Aim=[&](float Yaw)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Player->SetControlRotation(FRotator(0.,Yaw,0.));
            };
            const auto Press=[&](std::initializer_list<FKey> Keys)
            {
                // Feed keys in the reverse order in selected steps; the scene dispatches them by authored priority.
                for (const auto& Key : Keys)
                    for (const auto Event : {IE_Pressed,IE_Released})
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            Key,Event,FPlatformTime::Cycles64()));
            };

            switch (Step)
            {
                case EStep::Begin:
                    if (!Test.TestTrue(TEXT("The source default is the Light Leaves RESTACK row, B look, T2 and a live tube"),
                        End && End->PickIndex()==2 && End->UsesHaul() && State.bodyT2 && State.tube &&
                        State.look==2 && State.EffectiveLook()==2 && Mode->IsStudyArmed() && !Rig->IsReducingFlashes())) return true;
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bHasFixed=true;
                    Aim(180.f);
                    Press({EKeys::H,EKeys::B,EKeys::T});
                    Step=EStep::Queued;
                    return false;
                case EStep::Queued:
                    if (!End || Alarm.Current()!=Phase::Tripped || Alarm.Clock()<.11f) return false;
                    if (!Test.TestTrue(TEXT("T precedes simultaneous B/H; an active gate retains its T2 and B look"),
                        State.bodyT2 && State.tube && State.EffectiveLook()==2 && State.pendingBody==0 &&
                        State.pendingTube==0 && End->Waiting() && Rig->GetLightLeavesShown()==9)) return true;
                    Press({EKeys::T});
                    Step=EStep::Restrike;
                    return false;
                case EStep::Restrike:
                    if (Alarm.Current()!=Phase::Resetting || Alarm.Clock()<.15f) return false;
                    if (!Test.TestTrue(TEXT("B/H remain queued during T's restrike"),
                        State.bodyT2 && State.tube && State.pendingBody==0 && State.pendingTube==0)) return true;
                    Step=EStep::Rearmed;
                    return false;
                case EStep::Rearmed:
                    if (!Mode->IsStudyArmed()) return false;
                    if (!Test.TestTrue(TEXT("Natural rearming applies the T1 and H-off choices but retains the selected B look"),
                        !State.bodyT2 && !State.tube && State.look==2 && State.EffectiveLook()==0 &&
                        State.pendingBody<0 && State.pendingTube<0)) return true;
                    Aim(0.f);
                    Press({EKeys::T});
                    Step=EStep::TodayGate;
                    return false;
                case EStep::TodayGate:
                    if (!End || Alarm.Current()!=Phase::Tripped || Alarm.Clock()<.56f) return false;
                    if (Alarm.Clock()<.638f)
                    {
                        if (!Test.TestTrue(TEXT("H-off uses the real Today heads-up gate with a forward-facing player"),
                            End->Waiting() && End->Line()==27.f && Rig->GetLightLeavesShown()==9)) return true;
                        bObservedHeld=true;
                        return false;
                    }
                    if (!Test.TestTrue(TEXT("Today forward HAUL begins as the heads finish rising"),
                        bObservedHeld && !End->Waiting() && End->HeadMoving() && Alarm.Clock()<.676f)) return true;
                    Started=Alarm.Clock();
                    Step=EStep::RigidFirstSeat;
                    return false;
                case EStep::RigidFirstSeat:
                    if (!Test.TestTrue(TEXT("T1 keeps a real assembled wall, including during the first travel"),
                        !Rig->IsRestackVisible())) return true;
                    if (Rig->GetLightLeavesOpen()!=11) return false;
                    if (!Test.TestTrue(TEXT("T1's first seat occurs at the original .25+.75 seconds"),
                        FMath::IsNearlyEqual(Alarm.Clock()-Started,1.f,.035f) &&
                        World->LineTraceTestByChannel({3270.,100.,100.},{3330.,100.,100.},ECC_Pawn))) return true;
                    Press({EKeys::H,EKeys::Y,EKeys::B});
                    Step=EStep::Reset;
                    return false;
                case EStep::Reset:
                    if (!End || Alarm.Current()!=Phase::Armed) return false;
                    if (!Test.TestTrue(TEXT("B is queued before Y, Y applies it, then H turns the retained B look on"),
                        State.bodyT2 && State.tube && State.EffectiveLook()==2 && State.pendingBody<0 &&
                        State.pendingTube<0 && End->Line()==27.f && Rig->GetLightLeavesOpen()==9)) return true;
                    Aim(0.f);
                    Press({EKeys::T});
                    bSawBlocks=false;
                    Step=EStep::RestackFirstSeat;
                    return false;
                case EStep::RestackFirstSeat:
                    if (!End || Alarm.Current()!=Phase::Tripped) return false;
                    bSawBlocks|=Rig->IsRestackVisible();
                    if (Rig->GetLightLeavesOpen()!=11) return false;
                    if (!Test.TestTrue(TEXT("T2's authored .25+1.10-second first travel uses the real restacking mesh and bypasses H-off wait"),
                        bSawBlocks && FMath::IsNearlyEqual(Alarm.Clock(),1.35f,.035f))) return true;
                    Press({EKeys::Y});
                    Step=EStep::LBeforeH;
                    return false;
                case EStep::LBeforeH:
                    if (!Mode->IsStudyArmed()) return false;
                    Press({EKeys::H,EKeys::L});
                    Step=EStep::LBeforeHResult;
                    return false;
                case EStep::LBeforeHResult:
                    if (State.look==2) return false;
                    if (!Test.TestTrue(TEXT("Simultaneous L/H executes L first and H last"),
                        State.look==3 && !State.tube && State.EffectiveLook()==0)) return true;
                    Press({EKeys::L});
                    Step=EStep::SourceToday;
                    return false;
                case EStep::SourceToday:
                    if (State.look==3) return false;
                    if (!Test.TestTrue(TEXT("L can pick Today while leaving H off"),State.look==0 && !State.tube)) return true;
                    Press({EKeys::L});
                    Step=EStep::SourceAlarm;
                    return false;
                case EStep::SourceAlarm:
                    if (State.look==0) return false;
                    if (!Test.TestTrue(TEXT("L selecting alarm A turns on the retained tube"),
                        State.tube && State.look==1 && State.EffectiveLook()==1)) return true;
                    Aim(180.f);
                    Press({EKeys::X,EKeys::H,EKeys::B,EKeys::T});
                    Step=EStep::Switch;
                    return false;
                case EStep::Switch:
                    if (Mode->GetSelectedTreatment()==Choice::LightLeaves) return false;
                    Test.TestTrue(TEXT("X runs after the district keys and carries both deferred choices into the new treatment"),
                        Mode->GetSelectedTreatment()==Choice::LookBack && Rig->GetLookBack() && Mode->IsStudyArmed() &&
                        !State.bodyT2 && !State.tube && State.look==1 && State.EffectiveLook()==0 &&
                        !Mode->ReadStudyPreferences().bodyT2 && !Mode->ReadStudyPreferences().tube);
                    return true;
            }
            return true;
        }

    private:
        enum class EStep { Begin,Queued,Restrike,Rearmed,TodayGate,RigidFirstSeat,Reset,RestackFirstSeat,
            LBeforeH,LBeforeHResult,SourceToday,SourceAlarm,Switch };
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        float Started=0.f;
        bool bHasFixed=false,bOriginalFixed=false,bObservedHeld=false,bSawBlocks=false;
        EStep Step=EStep::Begin;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyFrameChoices,"FrontRooms.Run.LightLeaves.FrameChoices",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyFrameChoices::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FFrameChoicesPlay(*this));
    return true;
}

#endif
