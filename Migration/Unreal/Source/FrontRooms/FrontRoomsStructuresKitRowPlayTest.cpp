#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresKitRowMode.h"
#include "FrontRoomsViewportAudit.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Kit=FrontRoomsStructuresKitRow;
    namespace Source=Kit::Source;

    class FKitRowPlay final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const double Deadline;
        FrontRoomsViewportAudit::FFrame Frames;
        uint64 WaitUntil=0;
        FVector PreviousFeet=FVector::ZeroVector;
        int32 Next=0;
        int32 Phase=0;

        void Observe(AFrontRoomsStructuresKitRowWalker& Walker,int32 Index)
        {
            const auto At=Source::Stops()[Index];
            FMinimalViewInfo View;
            Walker.CalcCamera(0.f,View);
            const FVector Feet=Walker.GetActorLocation()-FVector(0.,0.,Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
            const FVector Floor=Kit::ToWorld(At.floor);
            const bool bView=View.Rotation.Equals(FRotator(-At.pitch,At.yaw,0.),.04) &&
                FMath::IsNearlyEqual(View.PerspectiveNearClipPlane,6.f,.001f);
            Test.TestTrue(FString::Printf(TEXT("KIT stop %d %s: actual feet %s, original floor %s, view %s"),
                Index,*Walker.GetStopName(),*Feet.ToString(),*Floor.ToString(),*View.Rotation.ToString()),
                Walker.GetStop()==Index && bView && Walker.GetCharacterMovement()->IsMovingOnGround() &&
                FVector::Dist2D(Feet,Floor)<4. && FMath::Abs(Feet.Z-Floor.Z)<6. &&
                FMath::IsNearlyEqual(View.Location.Z-Feet.Z,162.,.03));
        }

    public:
        explicit FKitRowPlay(FAutomationTestBase& InTest):Test(InTest),Deadline(FPlatformTime::Seconds()+95.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsStructuresKitRowWalker>(Player->GetPawn()):nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresKitRowMode>():nullptr;
            if(FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("KIT input stopped at observation %d phase %d, pawn feet %s."),
                    Next,Phase,Walker?*Walker->GetActorLocation().ToString():TEXT("no pawn")));
                return true;
            }
            if(!Viewport || !Viewport->Viewport || !Mode || !Walker || GFrameCounter<WaitUntil)return false;
            const auto Send=[&](const FKey& Key,EInputEvent E)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,E,FPlatformTime::Cycles64()));
            };
            const auto Tap=[&](const FKey& Key)
            {
                Send(Key,IE_Pressed);
                Send(Key,IE_Released);
                WaitUntil=GFrameCounter+14;
            };
            const auto Feet=[&](){return Walker->GetActorLocation()-FVector(0.,0.,Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());};
            const auto Grounded=[&](){return Walker->GetCharacterMovement()->IsMovingOnGround();};
            const auto PlaceOnApproach=[&](Source::Point Floor)
            {
                Walker->GetCharacterMovement()->StopMovementImmediately();
                Walker->SetActorLocationAndRotation(Kit::ToWorld(Floor)+FVector(0.,0.,90.),FRotator::ZeroRotator,
                    false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                WaitUntil=GFrameCounter+4;
            };
            const int32 StopCount=static_cast<int32>(Source::Stops().size());
            if(Next<StopCount)
            {
                if(Walker->GetStop()!=Next || !Grounded())return false;
                if(Next==0 && !Test.TestTrue(TEXT("KIT starts in the real generated dry pair of halls"),
                    World->GetOutermost()->GetName()==Kit::MapPackage && Mode->GetScene().IsBuilt()))return true;
                if(Next==0 && !Test.TestEqual(TEXT("The native hall uses all 73 original light fixtures"),
                    Mode->GetLights().GetSlots().Num(),73))return true;
                if(Next==0 && !Test.TestNotNull(TEXT("The original KIT signs and measurement models are mounted"),
                    Mode->GetPresentation().GetOwner()))return true;
                if(Next==0 && !Test.TestNotNull(TEXT("The dry tile exhibit finish and original floor drain are mounted"),
                    Mode->GetTileFinish().GetOwner()))return true;
                const TCHAR* Name=Next==0?TEXT("kit-level0-hall"):Next==3?TEXT("kit-tile-hall"):nullptr;
                if(Name && !Frames.Ready(Test,*Viewport,Name,0))return false;
                Observe(*Walker,Next++);
                Tap(EKeys::RightBracket);
                return false;
            }
            switch(Phase)
            {
                case 0:
                    if(Walker->GetStop()!=0)return false;
                    Tap(EKeys::LeftBracket);
                    break;
                case 1:
                    if(Walker->GetStop()!=5)return false;
                    Tap(EKeys::R);
                    break;
                case 2:
                    Observe(*Walker,5);
                    Tap(EKeys::RightBracket);
                    break;
                case 3:
                    if(Walker->GetStop()!=0 || !Grounded())return false;
                    PreviousFeet=Feet();
                    Tap(EKeys::C);
                    break;
                case 4:
                    Test.TestTrue(TEXT("The real C key grows the KIT body and preserves grounded feet"),
                        Walker->IsRelayBody() && Feet().Equals(PreviousFeet,2.));
                    Observe(*Walker,0);
                    Tap(EKeys::C);
                    break;
                case 5:
                    if(!Grounded())return false;
                    Test.TestTrue(TEXT("The second C restores the original player capsule"),!Walker->IsRelayBody());
                    PlaceOnApproach({3.9f,0.f,4.5f});
                    break;
                case 6:
                    if(!Grounded())return false;
                    Send(EKeys::W,IE_Pressed);
                    break;
                case 7:
                {
                    const auto At=Kit::ToLocal(Feet());
                    if(!Grounded() || At.z<6.15f)return false;
                    Send(EKeys::W,IE_Released);
                    Test.TestTrue(TEXT("Walker climbs the actual 0.30 m plinth crossing with ordinary W"),At.y>.26f && At.y<.36f);
                    PlaceOnApproach({30.9f,0.f,1.5f});
                    break;
                }
                case 8:
                    if(!Grounded())return false;
                    Send(EKeys::W,IE_Pressed);
                    break;
                case 9:
                {
                    const auto At=Kit::ToLocal(Feet());
                    if(!Grounded() || At.z<6.15f)return false;
                    Send(EKeys::W,IE_Released);
                    Test.TestTrue(TEXT("Walker reaches the real 12-riser connector landing under W"),At.y>1.75f && At.y<1.87f);
                    Tap(EKeys::R);
                    break;
                }
                default:
                    if(!Grounded())return false;
                    Observe(*Walker,0);
                    return true;
            }
            ++Phase;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsKitRowPlayTest,"FrontRooms.Structures.KitRow.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsKitRowPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FKitRowPlay(*this));
    return true;
}

#endif
