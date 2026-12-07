#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Leaves=frontrooms::migration::run_recede::light_leaves;
    using Phase=frontrooms::migration::run_recede::look_back::Phase;

    float VerticalAngle(const FMinimalViewInfo& View)
    {
        return static_cast<float>(FMath::RadiansToDegrees(2.*FMath::Atan(
            FMath::Tan(FMath::DegreesToRadians(.5*View.FOV))/View.AspectRatio)));
    }

    class FCameraWarpPlay final : public IAutomationLatentCommand
    {
    public:
        FCameraWarpPlay(FAutomationTestBase& InTest,float InFinalLine)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+60.),FinalLine(InFinalLine),
              Travel(Leaves::TravelTime(InFinalLine-27.f,false)) {}

        ~FCameraWarpPlay() override
        {
            if (!Motion) return;
            Motion->SetWithCurrentPriority(OriginalMotion);
            FApp::SetFixedDeltaTime(OriginalDelta);
            FApp::SetUseFixedTimeStep(bOriginalFixed);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 row 25, final %.0fm, timed out in step %d."),FinalLine,int32(Step)));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (!Walker || !Rig || Player->GetViewTarget()!=Walker || !Player->PlayerCameraManager) return false;
            const auto* End=Rig->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("Real SP7 Light Leaves state"),End)) return true;
            const auto& Alarm=Rig->GetLightLeavesAlarm();
            const float Now=World->GetTimeSeconds();
            const float Age=Now-Tell;
            FMinimalViewInfo View;
            Walker->CalcCamera(0.f,View);
            const float Added=VerticalAngle(View)-BaseVertical;
            switch (Step)
            {
                case EStage::Begin:
                {
                    if (!Test.TestTrue(TEXT("Authentic row 25 geometry opens without the Living Side trial"),
                        End->PickIndex()==24 && End->Pick().lens==Leaves::Lens::TunnelWarp &&
                        End->Pick().wall==Leaves::Living::Off && End->Line()==27.f &&
                        Rig->GetLightLeavesFinalLine()==FinalLine && !Mode->GetLivingSideTrial().IsActive() &&
                        !Rig->IsReducingFlashes())) return true;
                    Motion=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
                    if (!Test.TestNotNull(TEXT("Existing native Camera Motion preference"),Motion)) return true;
                    OriginalMotion=Motion->GetFloat();
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetUseFixedTimeStep(true);
                    FApp::SetFixedDeltaTime(1./60.);
                    Motion->SetWithCurrentPriority(1.f);
                    BaseFov=View.FOV;
                    BaseVertical=VerticalAngle(View);
                    if (!Test.TestTrue(TEXT("The study walker starts at the authored 76 degree vertical projection"),
                        FMath::IsNearlyEqual(BaseVertical,76.f,.02f))) return true;
                    Place(*Walker,10.25f);
                    Player->SetControlRotation(FRotator(0.,180.,0.));
                    Step=EStage::Waiting;
                    return false;
                }
                case EStage::Waiting:
                    if (Alarm.Current()!=Phase::Tripped || Alarm.Clock()<.25f) return false;
                    if (!Test.TestTrue(TEXT("A backward gaze trips FD1, keeps the wall at rest and does not widen FOV"),
                        End->Waiting() && End->Line()==27.f && View.FOV==BaseFov)) return true;
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Step=EStage::Tell;
                    return false;
                case EStage::Tell:
                    if (End->CurrentBeat()!=Leaves::Beat::Tell) return false;
                    if (!Test.TestTrue(TEXT("The first clack still holds the base FOV for the .25 s tell"),View.FOV==BaseFov))
                        return true;
                    Tell=Now;
                    Step=EStage::Glide;
                    return false;
                case EStage::Glide:
                {
                    const float Expected=25.f*Leaves::Smooth((Age-.25f)/Travel);
                    if (!Test.TestTrue(TEXT("Actual camera uses the source smoothstep over the whole slide"),
                        FMath::IsNearlyEqual(Added,Expected,.46f))) return true;
                    if (Age<.25f+Travel+.08f) return false;
                    if (!Test.TestTrue(TEXT("The end reaches its authored line and the rendered camera reaches +25 degrees"),
                        FMath::IsNearlyEqual(End->Line(),FinalLine,.015f) &&
                        FMath::IsNearlyEqual(VerticalAngle(Player->PlayerCameraManager->GetCameraCacheView())-BaseVertical,25.f,.06f)))
                        return true;
                    Motion->SetWithCurrentPriority(.5f);
                    FMinimalViewInfo Half;
                    Walker->CalcCamera(0.f,Half);
                    Motion->SetWithCurrentPriority(0.f);
                    FMinimalViewInfo Off;
                    Walker->CalcCamera(0.f,Off);
                    Motion->SetWithCurrentPriority(1.f);
                    if (!Test.TestTrue(TEXT("Full, half and zero Camera Motion change projection while preserving eye and aim"),
                        FMath::IsNearlyEqual(VerticalAngle(Half)-BaseVertical,12.5f,.04f) && Off.FOV==BaseFov &&
                        Half.Location.Equals(Off.Location,.001) && Half.Rotation.Equals(Off.Rotation,.001) &&
                        Off.Rotation.Equals(Player->GetControlRotation(),.001))) return true;
                    MidDistance=(4.f+FinalLine-.08f-Rig->GetLightLeavesFeet())*.5f;
                    Place(*Walker,FinalLine-.08f-MidDistance);
                    Step=EStage::Midway;
                    return false;
                }
                case EStage::Midway:
                    if (!AtDistance(*Rig,MidDistance)) return false;
                    if (!Test.TestTrue(TEXT("Halfway to the 4 m boundary leaves exactly half of the projection effect"),
                        FMath::IsNearlyEqual(Added,12.5f,.06f))) return true;
                    Place(*Walker,FinalLine-.08f-4.f);
                    Step=EStage::EarlyNear;
                    return false;
                case EStage::EarlyNear:
                    if (!AtDistance(*Rig,4.f)) return false;
                    if (!Test.TestTrue(TEXT("The exact four-metre door-face boundary restores base FOV"),View.FOV==BaseFov))
                        return true;
                    Place(*Walker,FinalLine-.08f-MidDistance);
                    Step=EStage::BackBeforeEnd;
                    return false;
                case EStage::BackBeforeEnd:
                    if (!AtDistance(*Rig,MidDistance)) return false;
                    if (!Test.TestTrue(TEXT("Before runway completion, walking back re-applies the distance contribution"),
                        FMath::IsNearlyEqual(Added,12.5f,.06f))) return true;
                    HeldAt=Now;
                    Step=EStage::Hold;
                    return false;
                case EStage::Hold:
                    if (Now-HeldAt<3.f) return false;
                    if (!Test.TestTrue(TEXT("Stopping at a fixed distance holds FOV beyond the runway reopening"),
                        FMath::IsNearlyEqual(Added,12.5f,.06f) && Mode->CanUseStudyGoal()==(FinalLine==42.f))) return true;
                    Place(*Walker,FinalLine-.08f-4.f);
                    Step=EStage::LateNear;
                    return false;
                case EStage::LateNear:
                    if (!AtDistance(*Rig,4.f)) return false;
                    if (!Test.TestTrue(TEXT("Approaching after the runway retires the widened projection"),View.FOV==BaseFov))
                        return true;
                    Place(*Walker,FinalLine-.08f-MidDistance);
                    Step=EStage::AfterRetirement;
                    return false;
                case EStage::AfterRetirement:
                    if (!AtDistance(*Rig,MidDistance)) return false;
                    if (!Test.TestTrue(TEXT("A retired bend does not return even when the player backs away"),View.FOV==BaseFov))
                        return true;
                    Place(*Walker,6.f);
                    Mode->ResetLookBackRoom(*Walker);
                    Place(*Walker,10.25f);
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Step=EStage::SecondRun;
                    return false;
                case EStage::SecondRun:
                    if (Added<11.f) return false;
                    Mode->ToggleLocalReduceFlashing();
                    FoldAt=Now;
                    Step=EStage::Calm;
                    return false;
                default:
                    if (Now-FoldAt<.36f) return false;
                    Test.TestTrue(TEXT("The shared local F branch folds the active camera in .3 s"),Rig->IsReducingFlashes() &&
                        FrontRoomsStructuresGallery::SP7ReduceFlashing(*World) && View.FOV==BaseFov);
                    Mode->ToggleLocalReduceFlashing();
                    Test.TestFalse(TEXT("With F returned to off, this trip stays folded"),Rig->IsReducingFlashes());
                    Walker->CalcCamera(0.f,View);
                    Test.TestTrue(TEXT("Clearing the local comfort preference in the same trip never restarts the bend"),View.FOV==BaseFov);
                    Mode->ResetLookBackRoom(*Walker);
                    return true;
            }
        }

    private:
        static void Place(AFrontRoomsRunStudyWalker& Walker,float TravelAt)
        {
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetActorLocation({100.*TravelAt,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
        }

        bool AtDistance(const AFrontRoomsRecedingRun& Rig,float Distance) const
        {
            return FMath::IsNearlyEqual(Rig.GetLightLeaves()->Line()-.08f-Rig.GetLightLeavesFeet(),Distance,.01f);
        }

        enum class EStage { Begin,Waiting,Tell,Glide,Midway,EarlyNear,BackBeforeEnd,Hold,LateNear,AfterRetirement,SecondRun,Calm };
        FAutomationTestBase& Test;
        const double Deadline;
        const float FinalLine,Travel;
        EStage Step=EStage::Begin;
        IConsoleVariable* Motion=nullptr;
        double OriginalDelta=0.;
        float OriginalMotion=1.f,BaseFov=0.f,BaseVertical=0.f,Tell=-1.f,HeldAt=-1.f,MidDistance=0.f,FoldAt=-1.f;
        bool bOriginalFixed=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesCameraWarpLong,"FrontRooms.Run.LightLeaves.CameraWarp.Long",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesCameraWarpLong::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCameraWarpPlay(*this,42.f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesCameraWarpShort,"FrontRooms.Run.LightLeaves.CameraWarp.Short",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesCameraWarpShort::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCameraWarpPlay(*this,36.f));
    return true;
}

#endif
