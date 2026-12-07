#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunStudy.h"

#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FLivingHeadClient final : public IAutomationLatentCommand
    {
    public:
        explicit FLivingHeadClient(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+40.) {}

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
                Test.AddError(FString::Printf(TEXT("SP7 Living Head did not finish stage %d."),Step));
                return true;
            }
            if (!Pawn || !Mechanism) return false;
            const auto* Clock=Mechanism->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("The client runs Light Leaves"),Clock) ||
                !Test.TestEqual(TEXT("The native client chose the authored END option"),Clock->PickIndex(),20)) return true;
            const auto& Living=Mechanism->GetLightLeavesLivingHead();

            if (Step==0)
            {
                if (!Test.TestTrue(TEXT("Living Head stays parked in the original armed phase"),!Living.IsVisible() &&
                    Living.GetBlockCount()==0 && !Mechanism->GetLightLeavesBody().IsVisible())) return true;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({1025.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                ++Step;
                return false;
            }
            if (Step==1)
            {
                if (!Living.IsVisible() || Clock->Line()<29.f) return false;
                const auto* First=Living.GetBrick(0);
                const bool bArt=First && First->GetVisibleFlag() && First->CastShadow &&
                    First->GetCollisionEnabled()==ECollisionEnabled::NoCollision && First->GetMaterial(0) && First->GetMaterial(1) &&
                    First->GetMaterial(0)->GetName()==TEXT("M_RunB_BlockLower_LivingHead") &&
                    First->GetMaterial(1)->GetName()==TEXT("M_RunB_BlockCore_LivingHead");
                if (!Test.TestTrue(TEXT("119 world-phase original paint and separate raw concrete meshes use native authored shadow drawing"),
                    Living.GetBlockCount()==119 && bArt && !Mechanism->GetLightLeavesBody().IsVisible() &&
                    FMath::Abs(First->GetRelativeLocation().X-100.f*Clock->Line())>1.f)) return true;
                ++Step;
                return false;
            }
            if (!Clock->Receded() || Living.IsVisible()) return false;
            Test.TestTrue(TEXT("The springs release to the solid wall and original native walkable goal"),
                Living.GetBlockCount()==119 && !Living.GetBrick(0)->GetVisibleFlag() && Mode->CanUseStudyGoal() &&
                World->LineTraceTestByChannel({4180.,100.,100.},{4220.,100.,100.},ECC_Pawn));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesLivingPlayTest,"FrontRooms.Run.LightLeaves.LivingHeadPlay",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesLivingPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLivingHeadClient(*this));
    return true;
}

#endif
