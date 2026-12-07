#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeMode.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP6;

    class FDryDome final : public IAutomationLatentCommand
    {
    public:
        explicit FDryDome(FAutomationTestBase& InTest):Test(InTest),Deadline(FPlatformTime::Seconds()+65.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>():nullptr;
            auto* PC=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=PC?Cast<AFrontRoomsStructuresSP6DomeWalker>(PC->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>=Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP6 dry walkthrough timed out at step %d (%s)"),Step,
                    Walker?*Walker->Feet().ToString():TEXT("no pawn")));
                return true;
            }
            if (!Walker || !Mode || !Viewport->Viewport || GFrameCounter<=NextFrame) return false;
            const auto Send=[&](const FKey& Key,EInputEvent Event)
            {
                PC->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
            };
            const auto Press=[&](const FKey& Key)
            {
                Send(Key,IE_Pressed);
                Send(Key,IE_Released);
                NextFrame=GFrameCounter+2;
            };
            const auto Feet=ToLocal(Walker->Feet());
            const auto Grounded=[&] { return Walker->GetCharacterMovement()->IsMovingOnGround(); };
            const auto& Scene=Mode->GetDome();

            switch (Step)
            {
            case 0:
            {
                if (!Grounded()) return false;
                const auto SourceEntry=Source::Stops()[2];
                Test.TestTrue(TEXT("The isolated route uses the authored DomeGallery deck look and floor point"),
                    Walker->SourceStop()==7 && FMath::Abs(Feet.x-SourceEntry.floor.x)<.03f &&
                    FMath::Abs(Feet.z-SourceEntry.floor.z)<.03f && FMath::Abs(Feet.y-Source::Deck)<.10f);
                Test.TestTrue(TEXT("Both authored Relay-only B4-M anchors are present and inactive for the standing body"),
                    Scene.RelayBlockers.Num()==2 && Scene.RelayBlockers[0].IsValid() && Scene.RelayBlockers[1].IsValid() &&
                    Scene.RelayBlockers[0]->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    Scene.RelayBlockers[1]->GetCollisionEnabled()==ECollisionEnabled::NoCollision);

                const auto Plan=Source::Build();
                int32 Supported=0;
                for (const auto& T:Plan.treads)
                {
                    const auto Foot=Source::Polar(Source::SpiralAxis,1.45f,(T.a+T.b)*.5f,T.top);
                    FHitResult Hit;
                    if (World->LineTraceSingleByChannel(Hit,ToWorld(Foot+Source::Up*.12f),ToWorld(Foot-Source::Up*.12f),ECC_Visibility,
                        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP6Tread),false,Walker)) &&
                        FMath::Abs(ToLocal(Hit.ImpactPoint).y-T.top)<.02f &&
                        Hit.GetComponent() && Hit.GetComponent()->GetName().StartsWith(TEXT("B4MWalkTop"))) ++Supported;
                }
                Test.TestEqual(TEXT("The actual Chaos walk mesh supports every tread centre of the B4-M helix"),Supported,17);
                Press(EKeys::C);
                break;
            }
            case 1:
            {
                const auto& Capsule=*Walker->GetCapsuleComponent();
                const float Height=Capsule.GetScaledCapsuleHalfHeight()*2.f;
                const float Radius=Capsule.GetScaledCapsuleRadius();
                const double Eye=Walker->FrontRoomsCamera->GetComponentLocation().Z-Walker->Feet().Z;
                Test.AddInfo(FString::Printf(TEXT("SP6 C: Relay=%d height=%.9g cm radius=%.9g cm eye=%.9g cm blockers=%d"),
                    Walker->IsRelay(),Height,Radius,Eye,Scene.RelayBlockers.Num()));
                Test.TestTrue(TEXT("C actually switches to the Relay body"),Walker->IsRelay());
                Test.TestTrue(TEXT("The Relay capsule height is exactly 205 cm"),FMath::IsNearlyEqual(Height,205.f));
                Test.TestTrue(TEXT("The Relay retains the authored 30 cm radius"),FMath::IsNearlyEqual(Radius,30.f));
                Test.TestTrue(TEXT("The Relay eye remains 162 cm from its feet"),FMath::IsNearlyEqual(Eye,162.,.01));
                Test.TestEqual(TEXT("Both authored B4-M blockers remain registered"),Scene.RelayBlockers.Num(),2);
                for (int32 I=0;I<Scene.RelayBlockers.Num();++I)
                {
                    const auto* Blocker=Scene.RelayBlockers[I].Get();
                    const TCHAR* End=I==0 ? TEXT("foot") : TEXT("top");
                    if (!Test.TestNotNull(FString::Printf(TEXT("The B4-M %s blocker exists"),End),Blocker)) continue;
                    Test.AddInfo(FString::Printf(TEXT("SP6 B4-M %s: registered=%d mode=%d Pawn=%d profile=%s"),End,
                        Blocker->IsRegistered(),int32(Blocker->GetCollisionEnabled()),int32(Blocker->GetCollisionResponseToChannel(ECC_Pawn)),
                        *Blocker->GetCollisionProfileName().ToString()));
                    Test.TestTrue(FString::Printf(TEXT("The B4-M %s blocker enables native query and physics"),End),
                        Blocker->IsRegistered() && Blocker->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics);
                    Test.TestTrue(FString::Printf(TEXT("The B4-M %s blocker stops the Pawn channel"),End),
                        Blocker->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
                }
                Walker->GetCharacterMovement()->StopMovementImmediately();
                Walker->SetActorLocationAndRotation(ToWorld({-2.4f,Source::Deck,37.6f})+FVector::UpVector*105.,FRotator::ZeroRotator,
                    false,nullptr,ETeleportType::TeleportPhysics);
                PC->SetControlRotation(FRotator::ZeroRotator);
                Walker->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
                break;
            }
            case 2:
                if (!Grounded()) return false;
                Send(EKeys::W,IE_Pressed);
                break;
            case 3:
                if (Feet.z<45.15f || !Grounded()) return false;
                Send(EKeys::W,IE_Released);
                Test.TestTrue(TEXT("The real Relay body climbs both B2 flights and lands three metres above the deck"),
                    Walker->IsRelay() && FMath::Abs(Feet.y-Source::Gallery)<.12f);
                Press(EKeys::C);
                break;
            case 4:
                Test.TestTrue(TEXT("Returning to the standing body removes both route exclusions"),
                    !Walker->IsRelay() && Scene.RelayBlockers.Num()==2 && Scene.RelayBlockers[0].IsValid() && Scene.RelayBlockers[1].IsValid() &&
                    Scene.RelayBlockers[0]->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    Scene.RelayBlockers[1]->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                Press(EKeys::RightBracket);
                break;
            case 5:
                if (!Grounded()) return false;
                Test.TestTrue(TEXT("Source Stop 7 advances to the scoped loop's original Stop 5 on the gallery"),Walker->SourceStop()==5 &&
                    FMath::Abs(Feet.y-Source::Gallery)<.10f && FMath::Abs(Feet.z-Source::Stops()[0].floor.z)<.03f);
                Press(EKeys::R);
                break;
            case 6:
                if (!Grounded()) return false;
                Test.TestEqual(TEXT("R repeats the same original gallery pose"),Walker->SourceStop(),5);
                return true;
            }
            ++Step;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline;
        uint64 NextFrame=0;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6DryDomePlay,"FrontRooms.Structures.SP6.DryDome.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP6DryDomePlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDryDome(*this));
    return true;
}

#endif