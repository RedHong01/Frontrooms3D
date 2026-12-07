#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    namespace Study=frontrooms::migration::run_study;
    namespace Run=frontrooms::migration::run_recede;
    using Phase=Run::look_back::Phase;
    using Variant=Study::LengthVariant;

    struct FPlayer
    {
        explicit FPlayer()
        {
            Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            World=Viewport?Viewport->GetWorld():nullptr;
            Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            Controller=World?World->GetFirstPlayerController():nullptr;
            Walker=Controller?Cast<AFrontRoomsRunStudyWalker>(Controller->GetPawn()):nullptr;
            Rig=Mode?Mode->GetMechanism():nullptr;
        }

        bool Ready() const { return Viewport && Viewport->Viewport && Walker && Rig && Controller->GetViewTarget()==Walker; }
        void Place(double X,float Yaw) const
        {
            Walker->GetCharacterMovement()->StopMovementImmediately();
            const auto Height=Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Walker->SetActorLocation({X,0.,Height+2.},false,nullptr,ETeleportType::TeleportPhysics);
            Controller->SetControlRotation(FRotator(0.,Yaw,0.));
        }

        void Press(FKey Key) const
        {
            for (const auto Event : {IE_Pressed,IE_Released})
                Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
        }

        bool Blocking(FVector Start,FVector End) const
        {
            return World->LineTraceTestByChannel(Start,End,ECC_Pawn,
                FCollisionQueryParams(SCENE_QUERY_STAT(SP7LengthTrace),false,Walker));
        }

        bool SameHead(float Line) const
        {
            return FMath::IsNearlyEqual(Rig->GetGoalMount()->GetComponentLocation().X,100.*Line,.02);
        }

        bool ClearFullDoor() const
        {
            const auto* Capsule=Walker->GetCapsuleComponent();
            const auto Height=Capsule->GetScaledCapsuleHalfHeight();
            return !World->SweepTestByChannel({4075.,0.,Height+2.},{4250.,0.,Height+2.},FQuat::Identity,ECC_Pawn,
                Capsule->GetCollisionShape(),FCollisionQueryParams(SCENE_QUERY_STAT(SP7LengthPass),false,Walker));
        }

        UGameViewportClient* Viewport=nullptr;
        UWorld* World=nullptr;
        AFrontRoomsRunStudyMode* Mode=nullptr;
        APlayerController* Controller=nullptr;
        AFrontRoomsRunStudyWalker* Walker=nullptr;
        const AFrontRoomsRecedingRun* Rig=nullptr;
    };

    class FLengthPlay final : public IAutomationLatentCommand
    {
    public:
        FLengthPlay(FAutomationTestBase& InTest,Variant InVariant)
            : Test(InTest),Selected(InVariant),Deadline(FPlatformTime::Seconds()+55.) {}
        ~FLengthPlay() override
        {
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
                Test.AddError(FString::Printf(TEXT("SP7 length %d timed out at step %d."),int32(Selected),int32(Stage)));
                return true;
            }
            const FPlayer P;
            if (!P.Ready()) return false;
            const auto Length=Study::DescribeLength(Selected);
            const auto* Leaves=P.Rig->GetLightLeaves();
            const auto& Alarm=P.Rig->GetStudyAlarm();
            const bool bStatic=!Length.Receding();

            switch (Stage)
            {
                case EStage::Begin:
                {
                    if (!Test.TestTrue(TEXT("The selected variant and original wall, leaf and alarm line are installed"),
                        P.Mode->ReadStudyPreferences().variant==Selected &&
                        P.Mode->GetSelectedTreatment()==Study::Treatment::LightLeaves && P.Rig->IsStaticStudy()==bStatic &&
                        P.Rig->GetStudyRestLine()==Length.rest && P.Rig->GetStudyFinalLine()==Length.final &&
                        P.SameHead(Length.rest) && P.Mode->IsStudyArmed() && !P.Rig->GetMotion() &&
                        Alarm.ArmLine()==(bStatic?1.5f:9.f) && bool(Leaves)==!bStatic &&
                        P.Mode->CanUseStudyGoal()==Length.StaticGoalCanOpen())) return true;
                    if (bStatic)
                    {
                        const double End=Length.rest*100.;
                        if (!Test.TestTrue(TEXT("The original 42m floor and side-wall continue behind the fixed cross-wall"),
                            P.Blocking({End-25.,100.,100.},{End+25.,100.,100.}) &&
                            P.Blocking({4100.,100.,60.},{4100.,100.,-26.}) &&
                            P.Blocking({4100.,100.,100.},{4100.,162.,100.}) &&
                            P.Blocking({End-25.,0.,100.},{End+25.,0.,100.}))) return true;
                        FHitResult Blind;
                        const bool bHaveBlind=P.World->LineTraceSingleByChannel(Blind,{4210.,0.,100.},{4240.,0.,100.},ECC_Pawn,
                            FCollisionQueryParams(SCENE_QUERY_STAT(SP7LengthBlind),false,P.Walker));
                        if (!Test.TestTrue(TEXT("Only a short fixed head retains the original 42.18m hall blind"),
                            bHaveBlind==Length.HasBlindAtRest() && (!bHaveBlind || FMath::IsNearlyEqual(Blind.ImpactPoint.X,4212.,.1))))
                            return true;
                    }
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bFixed=true;
                    P.Place(bStatic?140.:890.,180.);
                    Frame=GFrameCounter;
                    Stage=EStage::BeforeArm;
                    return false;
                }
                case EStage::BeforeArm:
                    if (GFrameCounter<Frame+2) return false;
                    if (!Test.TestTrue(TEXT("At the point before the authored arch threshold the alarm stays armed"),P.Mode->IsStudyArmed()))
                        return true;
                    P.Place(bStatic?155.:1025.,180.);
                    Stage=EStage::Tripped;
                    return false;
                case EStage::Tripped:
                    if (Alarm.Current()!=Phase::Tripped || Alarm.Clock()<.25f) return false;
                    if (!Test.TestTrue(TEXT("Crossing the threshold trips the alarm but does not move a fixed head or a backward-looking glide"),
                        P.SameHead(Length.rest) && (!Leaves || Leaves->Waiting()) &&
                        P.Mode->CanUseStudyGoal()==Length.StaticGoalCanOpen())) return true;
                    if (bStatic)
                    {
                        P.Place(100.*Length.rest-130.,0.);
                        Stage=EStage::Attempt;
                    }
                    else
                    {
                        P.Controller->SetControlRotation(FRotator::ZeroRotator);
                        Stage=EStage::FinishMove;
                    }
                    return false;
                case EStage::FinishMove:
                    if (!Leaves || !Leaves->Receded()) return false;
                    if (!Test.TestTrue(TEXT("The existing short and full recede still reaches its authored destination"),
                        P.SameHead(Length.final) && P.Rig->GetLightLeavesOpen()==FMath::RoundToInt(Length.final/3.f) &&
                        P.Mode->CanUseStudyGoal()==(Length.final==42.f))) return true;
                    P.Place(100.*Length.final-130.,0.);
                    Stage=EStage::Attempt;
                    return false;
                case EStage::Attempt:
                    P.Press(EKeys::E);
                    Frame=GFrameCounter;
                    Stage=EStage::Open;
                    return false;
                case EStage::Open:
                {
                    if (GFrameCounter<Frame+2) return false;
                    const bool bOpen=Length.final==42.f;
                    if (!Test.TestTrue(TEXT("Actual E frees the full-width player route only on a 42m leaf"),
                        P.ClearFullDoor()==bOpen &&
                        FMath::IsNearlyEqual(P.Rig->GetGoalMount()->GetRelativeRotation().Yaw,bOpen?-5.:90.,.01)))
                        return true;
                    if (!bStatic) return true;
                    P.Press(EKeys::T);
                    Stage=EStage::StaticRearm;
                    return false;
                }
                case EStage::StaticRearm:
                    if (!P.Mode->IsStudyArmed()) return false;
                    if (!Test.TestTrue(TEXT("The source static restrike re-arms without creating a recede, seat event or changing the leaf"),
                        P.SameHead(Length.rest) && !P.Rig->GetMotion() && !P.Rig->GetLightLeaves() &&
                        Alarm.FinalSeatTime()==-1.f && Alarm.ArmLine()==1.5f &&
                        P.Mode->CanUseStudyGoal()==Length.StaticGoalCanOpen())) return true;
                    P.Press(EKeys::Y);
                    Frame=GFrameCounter;
                    Stage=EStage::StaticReset;
                    return false;
                case EStage::StaticReset:
                    if (GFrameCounter<Frame+2) return false;
                    Test.TestTrue(TEXT("Y retains the fixed line and restores the closed original leaf"),
                        P.Mode->IsStudyArmed() && P.SameHead(Length.rest) &&
                        FMath::IsNearlyEqual(P.Rig->GetGoalMount()->GetRelativeRotation().Yaw,90.,.01));
                    return true;
            }
            return true;
        }

    private:
        enum class EStage { Begin,BeforeArm,Tripped,FinishMove,Attempt,Open,StaticRearm,StaticReset };
        FAutomationTestBase& Test;
        Variant Selected;
        double Deadline,OriginalDelta=0.;
        uint64 Frame=0;
        bool bFixed=false,bOriginalFixed=false;
        EStage Stage=EStage::Begin;
    };

    class FCycleLengths final : public IAutomationLatentCommand
    {
    public:
        explicit FCycleLengths(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+70.) {}
        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 V cycle timed out waiting for variant %d."),int32(Wanted)));
                return true;
            }
            const FPlayer P;
            if (!P.Ready()) return false;
            const auto Options=P.Mode->ReadStudyPreferences();
            if (!bStarted)
            {
                if (!Test.TestTrue(TEXT("V begins on the original 27-to-42 route with the selected Light Leaves row retained"),
                    Options.variant==Variant::Recede42 && P.Rig->GetLightLeaves() && Options.leavesRow==1)) return true;
                bStarted=true;
                P.Place(2350.,90.);
                Request(P,Variant::Plain21);
                return false;
            }
            if (GFrameCounter<AppliedAfter+2 || Options.variant!=Wanted) return false;
            const auto Length=Study::DescribeLength(Wanted);
            if (!Test.TestTrue(TEXT("Real V replaces the route in authored order, rearming while preserving the selection"),
                Options.treatment==Study::Treatment::LightLeaves && Options.leavesRow==1 &&
                P.Rig->GetStudyRestLine()==Length.rest && P.Rig->GetStudyFinalLine()==Length.final &&
                P.SameHead(Length.rest) && (P.Rig->GetLightLeaves()!=nullptr)==Length.Receding() &&
                P.Mode->IsStudyArmed())) return true;

            if (Wanted==Variant::Plain21)
            {
                if (!Test.TestTrue(TEXT("Shrinking to 21m sends a player in the new closed interval back to arrival"),
                    FMath::IsNearlyEqual(P.Walker->GetActorLocation().X,-200.,.15))) return true;
                P.Place(2300.,90.);
            }
            if (Wanted==Variant::Plain27)
            {
                if (!Test.TestTrue(TEXT("Growing to 27m keeps a player now in front of the new end wall"),
                    FMath::IsNearlyEqual(P.Walker->GetActorLocation().X,2300.,.15))) return true;
                P.Place(160.,180.);
            }
            if (Wanted==Variant::Plain36 && !Test.TestTrue(TEXT("A V jump re-seeds feet in place without fabricating a threshold crossing"),
                FMath::IsNearlyEqual(P.Walker->GetActorLocation().X,160.,.15) && P.Mode->IsStudyArmed())) return true;

            if (Wanted==Variant::Recede42) return true;
            Request(P,Study::NextLength(Wanted));
            return false;
        }

    private:
        void Request(const FPlayer& P,Variant Next)
        {
            Wanted=Next;
            AppliedAfter=GFrameCounter;
            P.Press(EKeys::V);
        }
        FAutomationTestBase& Test;
        double Deadline;
        uint64 AppliedAfter=0;
        Variant Wanted=Variant::Recede42;
        bool bStarted=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyLengthVariant,"FrontRooms.Run.Length.Variant",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunStudyLengthVariant::RunTest(const FString&)
{
    int32 Expected=-1;
    if (!FParse::Value(FCommandLine::Get(),TEXT("ExpectedRunVariant="),Expected) || Expected<0 || Expected>5)
    {
        AddError(TEXT("Launch with RunVariant=0..5 and -ExpectedRunVariant matching it."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FLengthPlay(*this,static_cast<Variant>(Expected)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyLengthCycle,"FrontRooms.Run.Length.Cycle",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunStudyLengthCycle::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCycleLengths(*this));
    return true;
}

#endif
