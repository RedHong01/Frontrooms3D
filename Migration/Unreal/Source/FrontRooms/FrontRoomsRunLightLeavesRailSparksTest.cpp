#include "FrontRoomsRecedingRun.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/AnyOf.h"
#include "Algo/Count.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRunStudy.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Run=frontrooms::migration::run_recede;
    namespace Leaves=Run::light_leaves;
    using Phase=Run::look_back::Phase;

    class FRailSparksPlay final : public IAutomationLatentCommand
    {
    public:
        FRailSparksPlay(FAutomationTestBase& InTest,float InFinal)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+70.),Final(InFinal) {}

        ~FRailSparksPlay() override
        {
            if (auto* Rig=Watched.Get()) Rig->OnLightLeavesRailSpark.Remove(Handle);
            if (bFixed)
            {
                FApp::SetFixedDeltaTime(OriginalDelta);
                FApp::SetUseFixedTimeStep(bOriginalFixed);
            }
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 rail sparks %.0f m timed out in step %d; marks %d."),
                    Final,int32(Step),Events.Num()));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            auto* Rig=Mode?const_cast<AFrontRoomsRecedingRun*>(Mode->GetMechanism()):nullptr;
            if (!Walker || !Rig || Player->GetViewTarget()!=Walker) return false;
            const auto* End=Rig->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("Native Light Leaves source mechanism"),End)) return true;
            const auto& Alarm=Rig->GetLightLeavesAlarm();
            const float Now=World->GetTimeSeconds();
            const auto& Particles=Rig->GetLightLeavesRailSparks().Particles();
            const bool bAlive=Algo::AnyOf(Particles,[](const auto& P){return P.alive;});

            switch (Step)
            {
                case EStage::Begin:
                {
                    if (!Test.TestTrue(TEXT("Selected dock length and real row 11 use the installed rigid wall and physical rail geometry"),
                        End->PickIndex()==10 && End->Pick().model==Leaves::Model::Sparks &&
                        Rig->GetLightLeavesFinalLine()==Final && !Rig->IsReducingFlashes() && RailGeometry(*Rig))) return true;
                    Watched=Rig;
                    Handle=Rig->OnLightLeavesRailSpark.AddLambda([this,Rig](const Leaves::RailSparkEmission& Event)
                    {
                        const auto* Motion=Rig->GetLightLeaves();
                        const bool bPin=Event.contact==Leaves::RailContact::FloorPin;
                        const float Across=bPin?.95f:Event.contact==Leaves::RailContact::LeftTrolley?-1.25f:1.25f;
                        bMarksValid&=Motion && Motion->CurrentBeat()==Leaves::Beat::Travel &&
                            Motion->HeadSpeed()>3.f && !Rig->IsReducingFlashes() &&
                            Event.slot>=0 && Event.slot<64 &&
                            FMath::IsNearlyEqual(Event.position.y,bPin?.012f:2.86f,.0001f) &&
                            FMath::Abs(Event.position.x-Across)<=.015001f &&
                            FMath::IsNearlyEqual(Event.position.z,Motion->Line()+(bPin?.02f:-.16f),.0001f) &&
                            (Events.IsEmpty() || Event.seed==Events.Last().seed+1u);
                        Events.Add(Event);
                    });
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bFixed=true;
                    Place(*Walker,1025.);
                    Player->SetControlRotation(FRotator(0.,180.,0.));
                    Step=EStage::Gate;
                    return false;
                }
                case EStage::Gate:
                    if (Alarm.Current()!=Phase::Tripped || Alarm.Clock()<.25f) return false;
                    if (!Test.TestTrue(TEXT("No sparks at the backward-gaze gate"),End->Waiting() && !bAlive && Events.IsEmpty()))
                        return true;
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Step=EStage::Natural;
                    return false;
                case EStage::Natural:
                {
                    if (Events.Num()<12) return false;
                    const auto Count=[&](Leaves::RailContact Contact)
                    {
                        return Algo::CountIf(Events,[Contact](const auto& E){return E.contact==Contact;});
                    };
                    const int32 A=Count(Leaves::RailContact::LeftTrolley);
                    const int32 B=Count(Leaves::RailContact::RightTrolley);
                    const int32 Pin=Count(Leaves::RailContact::FloorPin);
                    const bool bFalling=Algo::AnyOf(Particles,[](const auto& P)
                    {
                        return P.alive && P.age>.02f && P.launch.contact==Leaves::RailContact::LeftTrolley &&
                            P.velocity.y<P.launch.velocity.y && P.position.y<P.launch.position.y;
                    });
                    if (!Test.TestTrue(TEXT("All three actual marks use the authored fixed origins, 30/30/15 credits and shared 40-grain spawn counter"),
                        bMarksValid && bAlive && bFalling && A==B && Pin==A/2 &&
                        Events[0].seed==41u && Events[0].contact==Leaves::RailContact::LeftTrolley &&
                        Events[1].seed==42u && Events[1].contact==Leaves::RailContact::RightTrolley))
                        return true;
                    MarkCount=Events.Num();
                    ChangedAt=Now;
                    Mode->ToggleLocalReduceFlashing();
                    Step=EStage::Comfort;
                    return false;
                }
                case EStage::Comfort:
                    if (Now-ChangedAt<.09f) return false;
                    if (!Test.TestTrue(TEXT("Mid-flight F removes the physics pool and prevents new marks"),
                        Rig->IsReducingFlashes() && !bAlive && Events.Num()==MarkCount)) return true;
                    Mode->ToggleLocalReduceFlashing();
                    Step=EStage::Resume;
                    return false;
                case EStage::Resume:
                    if (Events.Num()<MarkCount+3) return false;
                    MarkCount=Events.Num();
                    Mode->PressLookBackAlarm();
                    Step=EStage::Restrike;
                    return false;
                case EStage::Restrike:
                    if (Events.Num()<=MarkCount) return false;
                    if (!Test.TestTrue(TEXT("T releases lamps while the already travelling head keeps its physics events"),
                        Alarm.Current()==Phase::Resetting && bMarksValid)) return true;
                    Step=EStage::Rest;
                    return false;
                case EStage::Rest:
                    if (End->HeadMoving() || bAlive) return false;
                    if (!Test.TestTrue(TEXT("All marks cease at the real seat and the entire physics pool expires"),
                        bMarksValid && End->Line()==Final && Events.Num()>MarkCount)) return true;
                    MarkCount=Events.Num();
                    Place(*Walker,600.);
                    Mode->ResetLookBackRoom(*Walker);
                    Mode->ToggleLocalReduceFlashing();
                    Place(*Walker,1025.);
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Step=EStage::CalmTell;
                    return false;
                case EStage::CalmTell:
                    if (End->CurrentBeat()!=Leaves::Beat::Travel || End->HeadSpeed()<=3.f) return false;
                    if (!Test.TestTrue(TEXT("With F at the real tell this run has no marks"),!bAlive && Events.Num()==MarkCount))
                        return true;
                    Mode->ToggleLocalReduceFlashing();
                    Step=EStage::CalmLatched;
                    return false;
                default:
                    if (End->HeadMoving()) return false;
                    Test.TestTrue(TEXT("Switching F off cannot resurrect a source run that was disabled at the tell"),
                        bMarksValid && !Rig->IsReducingFlashes() && !bAlive && Events.Num()==MarkCount && End->Line()==Final);
                    return true;
            }
        }

    private:
        static void Place(AFrontRoomsRunStudyWalker& Walker,double X)
        {
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetActorLocation({X,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
        }

        static bool RailGeometry(const AFrontRoomsRecedingRun& Rig)
        {
            const auto Rails=Rig.GetLightLeavesRails();
            if (Rails.Num()!=59 || Algo::AnyOf(Rails,[](const auto& Rail)
                { return !Rail.IsValid() || Rail->GetCollisionEnabled()!=ECollisionEnabled::NoCollision; })) return false;
            const auto Matches=[&](int32 Index,FVector Pos,FVector Scale)
            {
                return Rails[Index]->GetRelativeLocation().Equals(Pos,.03) &&
                    Rails[Index]->GetRelativeScale3D().Equals(Scale,.0001);
            };
            return Matches(0,{2108.,-130.,287.},{41.84,.1,.05}) &&
                Matches(29,{2108.,130.,287.},{41.84,.1,.05}) &&
                Matches(58,{3450.,95.,.1},{15.,.02,.0008});
        }

        enum class EStage { Begin,Gate,Natural,Comfort,Resume,Restrike,Rest,CalmTell,CalmLatched };
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        float Final,ChangedAt=0.f;
        int32 MarkCount=0;
        EStage Step=EStage::Begin;
        TWeakObjectPtr<AFrontRoomsRecedingRun> Watched;
        FDelegateHandle Handle;
        TArray<Leaves::RailSparkEmission> Events;
        bool bFixed=false,bOriginalFixed=false,bMarksValid=true;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesRailSparksLong,"FrontRooms.Run.LightLeaves.RailSparks.Long",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesRailSparksLong::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRailSparksPlay(*this,42.f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesRailSparksShort,"FrontRooms.Run.LightLeaves.RailSparks.Short",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesRailSparksShort::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRailSparksPlay(*this,36.f));
    return true;
}

#endif
