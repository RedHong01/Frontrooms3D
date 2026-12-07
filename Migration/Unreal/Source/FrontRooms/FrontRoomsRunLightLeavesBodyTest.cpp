#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunStudy.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FLightLeavesBodyClient final : public IAutomationLatentCommand
    {
    public:
        explicit FLightLeavesBodyClient(FAutomationTestBase& InTest)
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
                Test.AddError(FString::Printf(TEXT("SP7 source LetGo wall did not finish stage %d"),Step));
                return true;
            }
            if (!Pawn || !Mechanism) return false;
            const auto* Clock=Mechanism->GetLightLeaves();
            if (!Test.TestNotNull(TEXT("The candidate is running in Light Leaves"),Clock)) return true;
            const auto& Body=Mechanism->GetLightLeavesBody();
            const auto Piece=Body.GetPose(0);
            if (!Test.TestTrue(TEXT("The original render-only brick set is mounted"),Body.GetBlockCount()==97 && Piece.IsSet())) return true;
            if (Step==0)
            {
                int32 Batches=0,NoCollision=0;
                for (auto* Component : Mechanism->GetComponents())
                    if (const auto* Batch=Cast<UInstancedStaticMeshComponent>(Component);
                        Batch && Batch->ComponentHasTag(TEXT("SP7LightLeavesLetGo")))
                    {
                        ++Batches;
                        if (Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision) ++NoCollision;
                    }
                if (!Test.TestTrue(TEXT("The two authored materials batch the parked cloud with no physics"),
                    Batches==2 && NoCollision==2 && !Body.IsVisible() && Piece->GetTranslation().Equals({2700.,-120.,10.},.015))) return true;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation({1025.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                ++Step;
                return false;
            }
            if (Step==1)
            {
                if (!Body.IsVisible() || Clock->Line()<29.f) return false;
                const double NativeHead=Clock->Line()*100.;
                if (!Test.TestTrue(TEXT("A real structure block lifts and trails the native moving collision wall"),
                    FMath::Abs(Piece->GetTranslation().X-NativeHead)>10.f &&
                    !Piece->GetRotation().Equals(FQuat::Identity,.0001) &&
                    World->LineTraceTestByChannel({NativeHead-20.,100.,100.},{NativeHead+20.,100.,100.},ECC_Pawn))) return true;
                ++Step;
                return false;
            }
            if (!Clock->Receded() || Body.IsVisible()) return false;
            Test.TestTrue(TEXT("The actual solid wall and original goal remain after all 97 source blocks park"),
                Body.GetBlockCount()==97 && Mode->CanUseStudyGoal() &&
                World->LineTraceTestByChannel({4180.,100.,100.},{4220.,100.,100.},ECC_Pawn));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLightLeavesBodyPlayTest,"FrontRooms.Run.LightLeaves.LetGoPlay",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLightLeavesBodyPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLightLeavesBodyClient(*this));
    return true;
}

#endif
