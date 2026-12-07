#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeMode.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6Approach.hpp"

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
    namespace Approach=frontrooms::migration::sp6_approach;

    class FWalkDryTerrain final : public IAutomationLatentCommand
    {
    public:
        explicit FWalkDryTerrain(FAutomationTestBase& InTest)
            :Test(InTest),Deadline(FPlatformTime::Seconds()+90.) {}

        bool Update() override
        {
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>() : nullptr;
            auto* Controller=World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker=Controller ? Cast<AFrontRoomsStructuresSP6DomeWalker>(Controller->GetPawn()) : nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP6 dry terrain timed out at %hs, next target %d, feet %s"),
                    Approach::DryPath[FMath::Min(Target,int32(Approach::DryPath.size()-1))].name,Target,
                    Walker ? *Walker->Feet().ToString() : TEXT("no walker")));
                if (Controller && Viewport && Viewport->Viewport) Send(*Controller,*Viewport,EKeys::W,IE_Released);
                return true;
            }
            if (!Mode || !Mode->HasApproach() || !Viewport->Viewport || !Walker) return false;
            const FVector Feet=Walker->Feet();
            const bool bGrounded=Walker->GetCharacterMovement()->IsMovingOnGround();
            if (Target==0)
            {
                if (!bGrounded) return false;
                Test.TestTrue(TEXT("The combined dry terrain starts at original Corridor stop 0"),
                    Walker->SourceStop()==0 && FVector::Dist2D(Feet,ToWorld(Approach::Stops[0].floor))<2.);
                ++Target;
                Send(*Controller,*Viewport,EKeys::W,IE_Pressed);
            }

            if (Target==int32(Approach::DryPath.size()))
            {
                if (GFrameCounter<ObserveAfter || !bGrounded) return false;
                Test.TestTrue(TEXT("The same route's next-stop key returns to original Terrace stop 1"),
                    Walker->SourceStop()==1 && FVector::Dist2D(Feet,ToWorld(Approach::Stops[1].floor))<3.);
                return true;
            }
            if (Target>0 && GFrameCounter<ObserveAfter) return false;
            const auto& Point=Approach::DryPath[Target];
            const FVector Aim=ToWorld(Point.foot)-Feet;
            if (Aim.SizeSquared2D()<17.*17.)
            {
                Test.TestTrue(FString::Printf(TEXT("Live Walker reached dry support %hs at %.1f cm"),Point.name,Feet.Z),
                    FMath::Abs(Aim.Z)<29.);
                if (++Target==int32(Approach::DryPath.size()))
                {
                    Send(*Controller,*Viewport,EKeys::W,IE_Released);
                    Send(*Controller,*Viewport,EKeys::RightBracket,IE_Pressed);
                    Send(*Controller,*Viewport,EKeys::RightBracket,IE_Released);
                    ObserveAfter=GFrameCounter+5;
                }
                return false;
            }
            Controller->SetControlRotation(FRotator(0.,Aim.Rotation().Yaw,0.));
            return false;
        }

    private:
        static void Send(APlayerController& Driver,UGameViewportClient& Viewport,const FKey& Key,EInputEvent Event)
        {
            Driver.InputKey(FInputKeyEventArgs(Viewport.Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        const double Deadline;
        int32 Target=0;
        uint64 ObserveAfter=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6DryApproach,"FrontRooms.Structures.SP6.DryApproach.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP6DryApproach::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FWalkDryTerrain(*this));
    return true;
}

#endif