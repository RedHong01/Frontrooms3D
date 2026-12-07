#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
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
    namespace Study=frontrooms::migration::run_study;

    struct FDriver
    {
        UGameViewportClient* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
        UWorld* World=Viewport?Viewport->GetWorld():nullptr;
        AFrontRoomsRunStudyMode* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
        APlayerController* Player=World?World->GetFirstPlayerController():nullptr;
        AFrontRoomsRunStudyWalker* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
        const AFrontRoomsRecedingRun* Rig=Mode?Mode->GetMechanism():nullptr;

        bool Ready() const { return Viewport && Viewport->Viewport && Walker && Rig && Player->GetViewTarget()==Walker; }

        void Press(std::initializer_list<FKey> Keys) const
        {
            for (const auto Event : {IE_Pressed,IE_Released})
                for (const auto Key : Keys)
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
        }

        void Place(double Along,double Across,double Yaw,double FeetUp=2.) const
        {
            Walker->GetCharacterMovement()->StopMovementImmediately();
            const double Height=Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Walker->SetActorLocation({Along,Across,Height+FeetUp},false,nullptr,ETeleportType::TeleportPhysics);
            Player->SetControlRotation(FRotator(0.,Yaw,0.));
        }

        bool At(int Index,double Along,double Across,double Yaw,double Pitch) const
        {
            const auto Position=Walker->GetActorLocation();
            const auto Aim=Player->GetControlRotation().GetNormalized();
            return Mode->GetStudyStop()==Index &&
                FMath::IsNearlyEqual(Position.X,Along,.15) && FMath::IsNearlyEqual(Position.Y,Across,.15) &&
                FMath::IsNearlyEqual(Aim.Yaw,Yaw,.025) && FMath::IsNearlyEqual(Aim.Pitch,Pitch,.025);
        }

        bool HallPhysicallySeparate() const
        {
            const double Height=Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            return World->SweepTestByChannel({4075.,0.,Height+2.},{4250.,0.,Height+2.},FQuat::Identity,ECC_Pawn,
                Walker->GetCapsuleComponent()->GetCollisionShape(),FCollisionQueryParams(SCENE_QUERY_STAT(SP7StopsHall),false,Walker));
        }
    };

    class FStaticStops final : public IAutomationLatentCommand
    {
    public:
        explicit FStaticStops(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+50.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 static gallery stops timed out at step %d."),Step));
                return true;
            }
            const FDriver D;
            if (!D.Ready() || GFrameCounter<Ready) return false;
            const auto Send=[&](std::initializer_list<FKey> Keys)
            {
                D.Press(Keys);
                Ready=GFrameCounter+2;
            };
            const auto Check=[&](const TCHAR* Label,bool Passed)
            {
                if (!Passed)
                    Test.AddInfo(FString::Printf(TEXT("Step %d stop %d, pos %s, aim %s, armed %d"),
                        Step,D.Mode->GetStudyStop(),*D.Walker->GetActorLocation().ToString(),
                        *D.Player->GetControlRotation().GetNormalized().ToString(),int32(D.Mode->IsStudyArmed())));
                return Test.TestTrue(Label,Passed);
            };
            switch (Step++)
            {
                case 0:
                    if (!Check(TEXT("Plain 21m begins at the authored arrival and is armed"),D.At(0,-200.,0.,0.,0.) &&
                        D.Rig->IsStaticStudy() && D.Rig->GetStudyRestLine()==21.f && D.Mode->IsStudyArmed())) return true;
                    Send({EKeys::LeftBracket});
                    break;
                case 1:
                    if (!Check(TEXT("Previous wraps to original stop 7 at 23m even on the 21m variant"),
                        D.At(6,2300.,0.,0.,8.25) && D.Mode->IsStudyArmed())) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 2:
                    if (!Check(TEXT("Next wraps to arrival"),D.At(0,-200.,0.,0.,0.))) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 3:
                    if (!Check(TEXT("Stop 2 is 6.9m and jumps over the static alarm without tripping it"),
                        D.At(1,690.,0.,0.,0.) && D.Mode->IsStudyArmed())) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 4:
                    if (!Check(TEXT("Static stop 3 tracks rest length and faces back over the left shoulder"),
                        D.At(2,1850.,50.,-174.971,-1.004) && D.Mode->IsStudyArmed())) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 5:
                    if (!Check(TEXT("The original hall stop is reachable as a stop even behind the shut blind"),
                        D.At(3,4750.,300.,-151.390,-2.924) && D.HallPhysicallySeparate() && !D.Mode->CanUseStudyGoal())) return true;
                    D.Place(4780.,310.,20.);
                    Send({EKeys::RightBracket,EKeys::LeftBracket,EKeys::R,EKeys::T,EKeys::O,EKeys::X});
                    break;
                case 6:
                    if (!Check(TEXT("R wins over both bracket keys, suppresses district T/O but permits X"),
                        D.At(3,4750.,300.,-151.390,-2.924) && D.Mode->IsStudyArmed() &&
                        !D.Mode->GetFrameChoices().doorEntrance && D.Mode->GetSelectedTreatment()==Study::Treatment::FarShore)) return true;
                    Send({EKeys::RightBracket,EKeys::LeftBracket});
                    break;
                case 7:
                    if (!Check(TEXT("Previous wins when both brackets are pressed"),
                        D.At(2,1850.,50.,-174.971,-1.004))) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 8:
                    Send({EKeys::RightBracket});
                    break;
                case 9:
                    if (!Check(TEXT("Stop 5 looks from 5m outside into the entry"),
                        D.At(4,-500.,0.,0.,-2.519))) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 10:
                    if (!Check(TEXT("Stop 6 looks up at the authored tube with the 30-degree pitch clamp"),
                        D.At(5,360.,0.,0.,30.))) return true;
                    Send({EKeys::T});
                    break;
                case 11:
                    if (!Check(TEXT("T drives the original alarm when no navigation key eats it"),!D.Mode->IsStudyArmed())) return true;
                    D.Place(390.,0.,0.);
                    Send({EKeys::R});
                    break;
                default:
                    Check(TEXT("Repeating the current stop does not reset a running alarm"),D.At(5,360.,0.,0.,30.) &&
                        D.Rig->GetStudyAlarm().Current()==Run::look_back::Phase::Tripped);
                    return true;
            }
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        int32 Step=0;
        uint64 Ready=0;
    };

    class FRecedingStops final : public IAutomationLatentCommand
    {
    public:
        explicit FRecedingStops(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+75.) {}
        ~FRecedingStops() override
        {
            if (!bFixed) return;
            FApp::SetFixedDeltaTime(OriginalDelta);
            FApp::SetUseFixedTimeStep(bOriginalFixed);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 review stop timed out at step %d."),Step));
                return true;
            }
            const FDriver D;
            if (!D.Ready() || GFrameCounter<Ready) return false;
            const auto* Leaves=D.Rig->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("The live long Light Leaves route is running"),Leaves)) return true;
            const auto Send=[&](FKey Key)
            {
                D.Press({Key});
                Ready=GFrameCounter+2;
            };
            const auto Check=[&](const TCHAR* Label,bool Passed)
            {
                if (!Passed)
                    Test.AddInfo(FString::Printf(TEXT("Step %d stop %d, head %.3f, pos %s, aim %s"),
                        Step,D.Mode->GetStudyStop(),Leaves->Line(),*D.Walker->GetActorLocation().ToString(),
                        *D.Player->GetControlRotation().GetNormalized().ToString()));
                return Test.TestTrue(Label,Passed);
            };
            switch (Step++)
            {
                case 0:
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bFixed=true;
                    Send(EKeys::RightBracket);
                    break;
                case 1:
                    Send(EKeys::RightBracket);
                    break;
                case 2:
                    if (!Check(TEXT("Before motion stop 3 uses 27m rest minus 2.5m without a phantom crossing"),
                        D.At(2,2450.,50.,-176.597,-.680) && D.Mode->IsStudyArmed() && Leaves->Line()==27.f)) return true;
                    Send(EKeys::LeftBracket);
                    break;
                case 3:
                    if (!Check(TEXT("The approach station leaves a genuine subsequent 9m threshold crossing"),
                        D.At(1,690.,0.,0.,0.) && D.Mode->IsStudyArmed())) return true;
                    D.Place(1025.,0.,0.);
                    Ready=GFrameCounter+2;
                    break;
                case 4:
                    if (!Check(TEXT("Crossing from the actual approach triggers the alarm"),
                        D.Rig->GetStudyAlarm().Current()==Run::look_back::Phase::Tripped)) return true;
                    break;
                case 5:
                    if (!Leaves->Receded())
                    {
                        --Step;
                        return false;
                    }
                    if (!Check(TEXT("The end completed its full run before observing the moving stop"),Leaves->Line()==42.f)) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 6:
                    if (!Check(TEXT("After the final seat the same stop is now at 39.5m, preserving the completed alarm"),
                        D.At(2,3950.,50.,-178.119,-.376) && Leaves->Receded() && !D.Mode->IsStudyArmed())) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 7:
                    if (!Check(TEXT("The hall view is reached via its independent authored station"),
                        D.At(3,4750.,300.,-151.390,-2.924))) return true;
                    D.Place(4950.,300.,180.);
                    Send(EKeys::E);
                    break;
                case 8:
                    if (!Check(TEXT("Actual E on the original hall pad also selects stop 1 without undoing the seat"),
                        D.At(0,-200.,0.,0.,0.) && Leaves->Receded() && !D.Mode->IsStudyArmed())) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 9:
                    Send(EKeys::RightBracket);
                    break;
                case 10:
                    if (!Check(TEXT("The live review stop is selected before testing fall recovery"),
                        D.At(2,3950.,50.,-178.119,-.376) && Leaves->Receded())) return true;
                    D.Walker->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
                    D.Place(3950.,50.,180.,-300.);
                    Ready=GFrameCounter+2;
                    break;
                case 11:
                    if (!Check(TEXT("Exactly 3m below the floor does not satisfy the source's strict fall limit"),
                        D.Mode->GetStudyStop()==2 && D.Walker->GetActorLocation().X>3900. &&
                        FMath::IsNearlyEqual(D.Walker->GetActorLocation().Z-
                            D.Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),-300.,.001))) return true;
                    D.Place(3950.,50.,180.,-300.1);
                    Ready=GFrameCounter+2;
                    break;
                case 12:
                    if (!Check(TEXT("Falling below the plane selects arrival and preserves the 42m seat and active alarm"),
                        D.At(0,-200.,0.,0.,0.) && Leaves->Receded() && Leaves->Line()==42.f &&
                        D.Rig->GetStudyAlarm().Current()==Run::look_back::Phase::Tripped)) return true;
                    D.Walker->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                    Send(EKeys::RightBracket);
                    break;
                case 13:
                    Send(EKeys::RightBracket);
                    break;
                case 14:
                    Send(EKeys::Y);
                    break;
                case 15:
                    if (!Check(TEXT("The source reset evacuates the replaced corridor to arrival and selects that stop"),
                        D.At(0,-200.,0.,0.,0.) && D.Mode->IsStudyArmed() && Leaves->Line()==27.f)) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 16:
                    Send(EKeys::RightBracket);
                    break;
                default:
                    Check(TEXT("Full reset restores the review stop to its original 24.5m pose"),
                        D.At(2,2450.,50.,-176.597,-.680) && D.Mode->IsStudyArmed());
                    return true;
            }
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        int32 Step=0;
        uint64 Ready=0;
        bool bFixed=false,bOriginalFixed=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStaticStops,"FrontRooms.Run.Study.Stops.Static",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStaticStops::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FStaticStops(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunRecedingStops,"FrontRooms.Run.Study.Stops.Receding",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunRecedingStops::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRecedingStops(*this));
    return true;
}

#endif
