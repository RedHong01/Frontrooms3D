#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhotometry.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsProceduralLighting.h"

#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    namespace Run = frontrooms::migration::run_recede;
    namespace Leaves = Run::light_leaves;

    class FLightLeavesClient final : public IAutomationLatentCommand
    {
    public:
        explicit FLightLeavesClient(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+45.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            const auto* Mechanism=Mode?Mode->GetMechanism():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 Light Leaves client did not finish stage %d"),Step));
                return true;
            }
            if (!Pawn || !Mechanism || !Viewport->Viewport) return false;
            const auto* State=Mechanism->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("The client uses RunTreatment=3"),State)) return true;
            const auto Place=[&](double At,double Yaw)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(FVector(At,0.,90.),false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator(0.,Yaw,0.));
            };
            const auto CachedAlong=[&]()
            {
                FVector Eye;
                FRotator View;
                Player->GetPlayerViewPoint(Eye,View);
                return FVector::DotProduct(View.Vector(),Mechanism->GetActorForwardVector());
            };
            const auto Press=[&](FKey Key)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
            };
            const auto& Alarm=Mechanism->GetLightLeavesAlarm();
            const auto* First=Mode->GetLightLeavesStripLight(0);
            const auto* Future=Mode->GetLightLeavesStripLight(10);
            if (!Test.TestNotNull(TEXT("The mounted first strip is a real native spotlight"),First) ||
                !Test.TestNotNull(TEXT("The mounted reserve strip is a real native spotlight"),Future)) return true;
            switch (Step)
            {
                case 0:
                {
                    const bool bShort=FParse::Param(FCommandLine::Get(),TEXT("RunLightLeavesVerifyShort"));
                    if (!Test.TestTrue(TEXT("The authored rail and blind frame are mounted, with 9 cells open and the leaf shut"),
                        Mechanism->GetLightLeavesRailCount()==59 && Mechanism->GetLightLeavesFinalLine()==(bShort?36.f:42.f) &&
                        State->PickIndex()==0 && State->Line()==27.f && Mechanism->GetLightLeavesOpen()==9 &&
                        Mode->IsLightLeavesBlindVisible() && !Mode->CanUseStudyGoal() && !Mechanism->GetMotion() &&
                        FMath::IsNearlyEqual(First->Intensity,FrontRoomsPhotometry::SpotLumens(5.5f,First->OuterConeAngle),.01f) && First->GetVisibleFlag() && !Future->GetVisibleFlag())) return true;
                    if (CachedAlong()<.99) return false;
                    Place(1000.,180.);
                    if (!Test.TestTrue(TEXT("Crossing and reversing happen before the view cache is updated"),
                        CachedAlong()>.99 && Player->GetControlRotation().Vector().X<-.99)) return true;
                    ++Step;
                    return false;
                }
                case 1:
                {
                    const float Clock=Alarm.Clock();
                    if (Clock<.25f) return false;
                    const bool bReduce=FrontRoomsProceduralLighting::GetReduceFlashing();
                    const float Red=bReduce ? Leaves::Smooth(Clock/.5f) :
                        (Clock<.35f ? 0.f : .35f+.65f*Leaves::Smooth((Clock-.35f)/.4f));
                    const float ExpectedIntensity=FrontRoomsPhotometry::SpotLumens(bReduce ? 5.5f*(1.f-Red)+3.5f*Red : 3.5f*Red,First->OuterConeAngle);
                    Test.AddInfo(FString::Printf(TEXT("SP7 waiting clock %.6f, cached view axis %.6f, phase %d, reduce %d, line %.6f, shown %d, open %d, first %.6f expected %.6f, reserve visible %d"),
                        Clock,CachedAlong(),static_cast<int32>(Alarm.Current()),bReduce,State->Line(),
                        Mechanism->GetLightLeavesShown(),Mechanism->GetLightLeavesOpen(),First->Intensity,
                        ExpectedIntensity,Future->GetVisibleFlag()));
                    const bool bWaiting=Test.TestTrue(TEXT("Backward view keeps the tripped gate waiting at 27m"),
                        Alarm.Current()==Run::look_back::Phase::Tripped && CachedAlong()<-.99 &&
                        State->Waiting() && !State->HeadMoving() && State->Line()==27.f);
                    const bool bCells=Test.TestTrue(TEXT("All future corridor cells and their reserve spotlight stay hidden"),
                        Mechanism->GetLightLeavesShown()==9 && Mechanism->GetLightLeavesOpen()==9 && !Future->GetVisibleFlag());
                    const bool bLamp=Test.TestTrue(TEXT("Entrance spotlight follows the current phase and flashing preference"),
                        FMath::IsNearlyEqual(First->Intensity,ExpectedIntensity,.05f) &&
                        First->GetVisibleFlag()==(ExpectedIntensity>FrontRoomsPhotometry::SpotLumens(.0005f,First->OuterConeAngle)));
                    if (!(bWaiting && bCells && bLamp)) return true;
                    Press(EKeys::N);
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    ++Step;
                    return false;
                }
                case 2:
                    if (!State->HeadMoving()) return false;
                    if (!Test.TestTrue(TEXT("The next option is queued, and the moving leaf is blocked while reserved cells are already shown"),
                        State->PickIndex()==0 && State->QueuedIndex()==1 && State->RunIndex()==0 && !Mode->CanUseStudyGoal() &&
                        Mechanism->GetLightLeavesShown()==FMath::RoundToInt(Mechanism->GetLightLeavesFinalLine()/3.f))) return true;
                    ++Step;
                    return false;
                case 3:
                {
                    if (!State->Receded()) return false;
                    const float Final=Mechanism->GetLightLeavesFinalLine();
                    const bool bFull=Final==Leaves::Length;
                    if (!Test.TestTrue(TEXT("The settled actual RN-F is usable only at 42m, and the short hall keeps its blind wall"),
                        FMath::IsNearlyEqual(State->Line(),Final,.01f) && Mode->CanUseStudyGoal()==bFull &&
                        Mechanism->GetLightLeavesOpen()==FMath::RoundToInt(Final/3.f) &&
                        Mode->IsLightLeavesBlindVisible()!=bFull &&
                        World->LineTraceTestByChannel({Final*100.-50.,0.,145.},{Final*100.+50.,0.,145.},ECC_Pawn))) return true;
                    Place(Final*100.-130.,0.);
                    Press(EKeys::E);
                    ++Step;
                    return false;
                }
                case 4:
                {
                    const float Final=Mechanism->GetLightLeavesFinalLine();
                    const bool bBlocked=World->LineTraceTestByChannel(
                        {Final*100.-50.,0.,145.},{Final*100.+50.,0.,145.},ECC_Pawn);
                    if (!Test.TestTrue(TEXT("The native E aim trace pushes only the 42m leaf off the hall axis"),bBlocked==(Final<Leaves::Length))) return true;
                    Press(EKeys::T);
                    ++Step;
                    return false;
                }
                case 5:
                    if (Alarm.Current()==Run::look_back::Phase::Armed) return false;
                    if (!Test.TestTrue(TEXT("T starts the real re-strike while the seated head stays put"),
                        Alarm.Current()==Run::look_back::Phase::Resetting && State->Receded())) return true;
                    ++Step;
                    return false;
                case 6:
                    if (Alarm.Current()!=Run::look_back::Phase::Armed) return false;
                    if (!Test.TestTrue(TEXT("The queued row becomes armed at the end of the re-strike"),
                        State->PickIndex()==1 && State->Receded())) return true;
                    Press(EKeys::Y);
                    ++Step;
                    return false;
                default:
                    if (State->Line()!=27.f) return false;
                    Test.TestTrue(TEXT("Y returns the player safely and restores the blind frame, cells, gate and C42 light"),
                        Pawn->GetActorLocation().X<-100. && State->PickIndex()==1 && !State->Receded() &&
                        !Mode->CanUseStudyGoal() && Mechanism->GetLightLeavesOpen()==9 && Mode->IsLightLeavesBlindVisible() &&
                        FMath::IsNearlyEqual(Mode->GetLightLeavesWindowDrive(),1.f) &&
                        World->LineTraceTestByChannel({2650.,0.,145.},{2750.,0.,145.},ECC_Pawn));
                    return true;
            }
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesPlayTest,"FrontRooms.Run.LightLeaves.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLightLeavesClient(*this));
    return true;
}

#endif
