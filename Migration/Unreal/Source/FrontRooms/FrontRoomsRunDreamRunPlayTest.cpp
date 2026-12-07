#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsRunStudy.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Source=FrontRoomsRunDreamRun::Source;

    class FDreamRunPlay final : public IAutomationLatentCommand
    {
    public:
        FDreamRunPlay(FAutomationTestBase& TestOwner,bool bNine)
            : Test(TestOwner),Deadline(FPlatformTime::Seconds()+45.),TargetSpeed(bNine?1.f:1.25f) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Dream Run did not reach step %d."),Step));
                return true;
            }
            if (!Mode || !Pawn || !Viewport->Viewport) return false;
            const auto& Dream=Mode->GetDreamRun();
            if (!Test.TestTrue(TEXT("The test has the actual opt-in Dream Run scene"),Dream.IsReady())) return true;
            const auto& Belt=Dream.GetBelt();
            const auto Press=[&](FKey Key)
            {
                for (const auto Input : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Input,FPlatformTime::Cycles64()));
            };
            const auto Put=[&](double Depth)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({Depth,0.,Pawn->GetSimpleCollisionHalfHeight()+.2},false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
            };
            const auto TraceFloor=[&](double At)
            {
                FHitResult Hit;
                const bool HitFloor=World->LineTraceSingleByChannel(Hit,{At,0.,35.},{At,0.,-6.},ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(DreamRunFloor),false,Pawn));
                return HitFloor&&Hit.bBlockingHit?Hit.ImpactPoint.Z:-100.;
            };
            const auto HeadFixed=[&]()
            {
                return Mode->GetMechanism() && Mode->GetMechanism()->GetGoalMount() &&
                    FMath::IsNearlyEqual(Mode->GetMechanism()->GetGoalMount()->GetComponentLocation().X,2700.,.08) &&
                    Dream.GetFireFrame(0) && Dream.GetFireFrame(1) &&
                    Dream.GetFireFrame(0)->GetAttachParent()==Dream.GetFireFrame(1)->GetAttachParent() &&
                    Dream.GetComb(0) && Dream.GetComb(1) &&
                    FMath::IsNearlyEqual(Dream.GetComb(0)->GetComponentLocation().X,950.,.08) &&
                    FMath::IsNearlyEqual(Dream.GetComb(1)->GetComponentLocation().X,2650.,.08);
            };
            switch(Step)
            {
            case 0:
                if (!Test.TestTrue(TEXT("The fixed head, physical plates and non-colliding pallet draw start locked"),
                    HeadFixed() && Belt.State()==Source::Belt::Locked && Dream.GetDeck().GetPallets() &&
                    Dream.GetDeck().GetPallets()->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    FMath::IsNearlyEqual(TraceFloor(935.),2.,.05) && FMath::IsNearlyEqual(TraceFloor(2670.),2.,.05)
                    && Mode->IsShortRoomVisible())) return true;
                Put(918.);
                Player->SetControlRotation(FRotator(0.,180.,0.));
                break;
            case 1:
                if (Dream.GetClock()<.32f) return false;
                if (!Test.TestTrue(TEXT("Actual FD1 crossing while looking back starts the authored speed and raises the floor while the head stays"),
                    HeadFixed() && Belt.State()==Source::Belt::Running && Belt.Target()==TargetSpeed &&
                    FMath::IsNearlyEqual(TraceFloor(1500.),1.,.05))) return true;
                Put(1500.);
                TravelAtPlacement=Belt.Travel();
                break;
            case 2:
                if (Belt.Travel()-TravelAtPlacement<.35f) return false;
                if (!Test.TestTrue(TEXT("A still pawn follows the surface's own observed backward travel"),
                    FMath::IsNearlyEqual(Pawn->GetActorLocation().X,1500.-100.*(Belt.Travel()-TravelAtPlacement),.5))) return true;
                Press(EKeys::N);
                break;
            case 3:
                if (!Test.TestTrue(TEXT("N defers the new speed until armed"),Belt.Pending() && !Belt.Gentle())) return true;
                Press(EKeys::T);
                break;
            case 4:
                if (Dream.GetPhase()!=Source::Alarm::Armed) return false;
                if (!Test.TestTrue(TEXT("T completes restrike, lowers the collision and switches the queued N speed"),
                    HeadFixed() && Belt.Gentle() && !Belt.Pending() && Belt.State()==Source::Belt::Locked &&
                    FMath::Abs(TraceFloor(1500.))<.05)) return true;
                Put(2540.);
                Press(EKeys::T);
                break;
            case 5:
                if (!Test.TestTrue(TEXT("The next real manual trip uses 70 percent speed"),
                    Belt.State()==Source::Belt::Running && FMath::IsNearlyEqual(Belt.Target(),TargetSpeed*.7f))) return true;
                Press(EKeys::E);
                break;
            case 6:
                if (Mode->GetShortRoomLightLevel()<.95f) return false;
                if (!Test.TestTrue(TEXT("E gives the lit original stand-in behind the 27-metre door"),Mode->IsShortRoomVisible()))
                    return true;
                Put(2780.);
                Press(EKeys::Y);
                break;
            case 7:
                Test.TestTrue(TEXT("Y closes the occupied short room and returns the real walker to the entrance"),
                    Pawn->GetActorLocation().X< -190. && Mode->GetShortRoomLightLevel()<=.001f && HeadFixed());
                return true;
            default:
                return true;
            }
            ++Step;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        float TargetSpeed,TravelAtPlacement=0.f;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDreamRunLongPlay,"FrontRooms.RunStudy.DreamRun.R15",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FFrontRoomsDreamRunLongPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDreamRunPlay(*this,false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDreamRunShortPlay,"FrontRooms.RunStudy.DreamRun.R9",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FFrontRoomsDreamRunShortPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDreamRunPlay(*this,true));
    return true;
}
#endif
