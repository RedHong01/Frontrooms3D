#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Leaves=frontrooms::migration::run_recede::light_leaves;

    float VerticalAngle(const FMinimalViewInfo& View)
    {
        return static_cast<float>(FMath::RadiansToDegrees(2.*FMath::Atan(
            FMath::Tan(FMath::DegreesToRadians(.5*View.FOV))/View.AspectRatio)));
    }

    enum class ERoute { ExplicitLivingSide,DefaultLong,DefaultShort };

    class FCameraBreathPlay final : public IAutomationLatentCommand
    {
    public:
        FCameraBreathPlay(FAutomationTestBase& InTest,ERoute InRoute)
            : Test(InTest),Route(InRoute),Deadline(FPlatformTime::Seconds()+60.) {}

        ~FCameraBreathPlay() override
        {
            if (!Motion) return;
            Motion->SetWithCurrentPriority(OriginalMotion);
            FApp::SetFixedDeltaTime(OriginalDelta);
            FApp::SetUseFixedTimeStep(bOriginalFixed);
        }

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 row 24 real camera phase %d timed out."),int32(Step)));
                return true;
            }
            if (!Walker || !Rig || !Viewport->Viewport || Player->GetViewTarget()!=Walker || !Player->PlayerCameraManager)
                return false;
            const auto* End=Rig->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("Run row 24 opens actual Light Leaves"),End)) return true;
            const auto& Side=Mode->GetLivingSideTrial();
            const float Now=World->GetTimeSeconds();
            auto& ViewCache=*Player->PlayerCameraManager;

            const bool bExplicit=Route==ERoute::ExplicitLivingSide;
            const float EndLine=Route==ERoute::DefaultShort?36.f:42.f;
            const float Land=Leaves::TellTime+Leaves::TravelTime(EndLine-27.f,false)-Leaves::RampDown;
            const auto Press=[&](FKey Key)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
            };

            if (Step==EStage::Begin)
            {
                if (!Test.TestTrue(TEXT("The requested run length and initial option use the real Light Leaves runtime"),
                    Rig->GetLightLeavesFinalLine()==EndLine && End->PickIndex()==(bExplicit?23:0))) return true;
                if (!Test.TestFalse(TEXT("Fresh isolated profile starts with Reduce Flashing off"),
                    FrontRoomsProceduralLighting::GetReduceFlashing())) return true;
                Motion=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
                if (!Test.TestNotNull(TEXT("User's live Camera Motion preference"),Motion)) return true;
                OriginalMotion=Motion->GetFloat();
                OriginalDelta=FApp::GetFixedDeltaTime();
                bOriginalFixed=FApp::UseFixedTimeStep();
                FApp::SetFixedDeltaTime(1./60.);
                FApp::SetUseFixedTimeStep(true);
                Motion->SetWithCurrentPriority(1.f);

                FMinimalViewInfo View;
                Walker->CalcCamera(0.f,View);
                BaseFov=View.FOV;
                BaseVertical=VerticalAngle(View);
                if (!Test.TestTrue(TEXT("Unmodified native walker projection is within .02 degrees of original 76 vertical"),
                    FMath::IsNearlyEqual(BaseVertical,76.f,.02f))) return true;
                if (!bExplicit)
                {
                    StepsToRow=1;
                    Press(EKeys::N);
                    Step=EStage::Select;
                    return false;
                }
                Step=EStage::Select;
            }

            if (Step==EStage::Select)
            {
                if (!bExplicit && End->PickIndex()!=StepsToRow) return false;
                if (!bExplicit && StepsToRow<23)
                {
                    ++StepsToRow;
                    Press(EKeys::N);
                    return false;
                }
                const auto& Layout=Side.GetLayout();
                if (!Test.TestTrue(TEXT("The active 24th row uses the original Corridor breath recipe"),
                    End->PickIndex()==23 && End->Pick().wall==Leaves::Living::Corridor &&
                    End->Pick().lens==Leaves::Lens::TunnelBreath)) return true;
                if (bExplicit)
                {
                    if (!Test.TestTrue(TEXT("Explicit Living Side still owns its original measured skin without Sees"),
                        Side.IsActive() && !Side.IsSeesActiveForTest() && Layout.Bricks==3164 && Layout.Pins==1302 &&
                        Layout.PinnedBricks==1511 && Layout.SupportLinks==5880)) return true;
                }
                else if (!Test.TestFalse(TEXT("Normal N reaches the camera row without mounting the optional brick skin"),
                    Side.IsActive())) return true;
                Enter(*Walker,*Player,80.);
                Step=EStage::Gaze;
                return false;
            }

            FMinimalViewInfo View;
            Walker->CalcCamera(0.f,View);
            const float Added=VerticalAngle(View)-BaseVertical;
            if (Step==EStage::Gaze)
            {
                if (End->CurrentPhase()!=Leaves::Phase::Tripped) return false;
                if (GateStart<0.f) GateStart=Now;
                if (!Test.TestTrue(TEXT("Seeing sideways at the real trip gate holds the original camera"),
                    End->Waiting() && View.FOV==BaseFov)) return true;
                if (Now-GateStart<.25f) return false;
                Player->SetControlRotation(FRotator::ZeroRotator);
                Aim=Player->GetControlRotation();
                Step=EStage::AwaitTell;
                return false;
            }

            if (Step==EStage::AwaitTell || Step==EStage::AwaitAnotherTell)
            {
                if (End->CurrentBeat()!=Leaves::Beat::Tell) return false;
                if (!Test.TestTrue(TEXT("First real clack begins at stock FOV"),FMath::Abs(Added)<.06f)) return true;
                Tell=Now;
                Step=Step==EStage::AwaitTell ? EStage::Natural : EStage::ResetPeak;
                return false;
            }

            const float Age=Now-Tell;
            const float Natural=10.f*Smooth(Age/1.2f)*(1.f-Smooth((Age-Land)/.9f));
            if (Step==EStage::Natural)
            {
                const float Expected=Natural;
                if (!Test.TestTrue(TEXT("Projection follows original inhale, hold and exact glide brake exhale"),
                    FMath::IsNearlyEqual(Added,Expected,.32f))) return true;
                if (!Test.TestTrue(TEXT("The projection leaves the player's aim and view orientation intact"),
                    Player->GetControlRotation().Equals(Aim,.001f) && View.Rotation.Equals(Aim,.001f))) return true;
                if (!bTestedPreference && Age>=1.25f && Age<Land)
                {
                    const float CachedDelta=VerticalAngle(ViewCache.GetCameraCacheView())-BaseVertical;
                    if (!Test.TestTrue(TEXT("PlayerCameraManager publishes the real widened view"),FMath::IsNearlyEqual(CachedDelta,10.f,.06f)))
                        return true;
                    Motion->SetWithCurrentPriority(.5f);
                    FMinimalViewInfo Half;
                    Walker->CalcCamera(0.f,Half);
                    Motion->SetWithCurrentPriority(0.f);
                    FMinimalViewInfo Off;
                    Walker->CalcCamera(0.f,Off);
                    Motion->SetWithCurrentPriority(1.f);
                    if (!Test.TestTrue(TEXT("Half motion widens five vertical degrees and motion off restores the exact original FOV"),
                        FMath::IsNearlyEqual(VerticalAngle(Half)-BaseVertical,5.f,.04f) &&
                        Off.FOV==BaseFov && Half.Location==Off.Location && Half.Rotation==Off.Rotation)) return true;
                    bTestedPreference=true;
                }
                if (Age<Land+.98f) return false;
                if (!Test.TestTrue(TEXT("Natural exhale returns exact original FOV"),bTestedPreference && View.FOV==BaseFov))
                    return true;
                // Y retains a valid near-corridor capsule so it can cross FD1 again.
                Walker->SetActorLocation({600.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Press(EKeys::Y);
                Step=EStage::ReadyAfterY;
                return false;
            }

            if (Step==EStage::ReadyAfterY)
            {
                if (!Mode->IsStudyArmed()) return false;
                if (!Test.TestTrue(TEXT("An armed Y reset returns the exact original native projection"),View.FOV==BaseFov))
                    return true;
                Enter(*Walker,*Player,0.);
                Step=EStage::AwaitAnotherTell;
                return false;
            }

            if (Step==EStage::ResetPeak)
            {
                if (Added<9.98f) return false;
                if (bTestedT)
                {
                    Press(EKeys::Y);
                    Step=EStage::HardReset;
                }
                else
                {
                    Press(EKeys::T);
                    Step=EStage::WaitForT;
                }
                return false;
            }

            if (Step==EStage::WaitForT)
            {
                if (End->CurrentPhase()!=Leaves::Phase::Resetting) return false;
                ResetPressed=Now;
                Step=EStage::Resetting;
                return false;
            }

            if (Step==EStage::Resetting)
            {
                const float ResetAge=Now-ResetPressed;
                if (!Test.TestTrue(TEXT("Actual T multiplies the live breath, including short-route exhale, by the 0.8 s fold"),
                    FMath::IsNearlyEqual(Added,Natural*(1.f-Smooth(ResetAge/.8f)),.38f))) return true;
                if (ResetAge<.86f) return false;
                if (!Test.TestTrue(TEXT("The re-strike returns the unwidened view without undoing the physical phase"),
                    View.FOV==BaseFov && Side.IsActive()==bExplicit && End->CurrentPhase()==Leaves::Phase::Resetting))
                    return true;
                bTestedT=true;
                Walker->SetActorLocation({600.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Press(EKeys::Y);
                Step=EStage::ReadyAfterY;
                return false;
            }

            if (!Mode->IsStudyArmed()) return false;
            Test.TestTrue(TEXT("Actual Y during a fresh ten-degree bend clears it immediately with no residual FOV"),
                View.FOV==BaseFov && End->Line()==27.f && Side.IsActive()==bExplicit);
            return true;
        }

    private:
        static void Enter(AFrontRoomsRunStudyWalker& Walker,APlayerController& Player,double Yaw)
        {
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetActorLocation({1025.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
            Player.SetControlRotation(FRotator(0.,Yaw,0.));
        }

        static float Smooth(float T)
        {
            T=FMath::Clamp(T,0.f,1.f);
            return T*T*(3.f-2.f*T);
        }

        enum class EStage
        {
            Begin,Select,Gaze,AwaitTell,Natural,ReadyAfterY,AwaitAnotherTell,ResetPeak,WaitForT,Resetting,HardReset
        };
        FAutomationTestBase& Test;
        ERoute Route;
        double Deadline,OriginalDelta=0.;
        EStage Step=EStage::Begin;
        IConsoleVariable* Motion=nullptr;
        FRotator Aim;
        float OriginalMotion=1.f,BaseFov=0.f,BaseVertical=0.f,GateStart=-1.f,Tell=-1.f,ResetPressed=-1.f;
        int32 StepsToRow=0;
        bool bOriginalFixed=false,bTestedPreference=false,bTestedT=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesCameraBreathTest,"FrontRooms.Run.LightLeaves.CameraBreath",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesCameraBreathTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCameraBreathPlay(*this,ERoute::ExplicitLivingSide));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesDefaultBreathLong,"FrontRooms.Run.LightLeaves.DefaultBreath.Long",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesDefaultBreathLong::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCameraBreathPlay(*this,ERoute::DefaultLong));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesDefaultBreathShort,"FrontRooms.Run.LightLeaves.DefaultBreath.Short",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesDefaultBreathShort::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCameraBreathPlay(*this,ERoute::DefaultShort));
    return true;
}

#endif
