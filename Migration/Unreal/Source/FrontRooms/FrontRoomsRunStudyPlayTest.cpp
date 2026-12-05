#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunStudy.h"
#include "FrontRoomsRecedingRun.h"

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FRunStudyPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FRunStudyPlay(FAutomationTestBase& InTest)
            : Test(InTest), Timeout(FPlatformTime::Seconds() + 40.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsRunStudyMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Player ? Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()) : nullptr;
            const auto* Mechanism = Mode ? Mode->GetMechanism() : nullptr;
            const auto* Motion = Mechanism ? Mechanism->GetMotion() : nullptr;
            if (FPlatformTime::Seconds() > Timeout)
            {
                Test.AddError(FString::Printf(TEXT("The Run! game-mode probe timed out at step %d."), Step));
                return true;
            }
            if (!Pawn || !Motion || !Viewport->Viewport) return false;
            const auto Position = Pawn->GetActorLocation();
            const int32 ExpectedPieces = FParse::Param(FCommandLine::Get(), TEXT("RunExpectPhoneStrips")) ? 28 : 69;
            const auto Key = [&](FKey Value, EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,
                    FInputDeviceId::CreateFromInternalId(0), Value, Event, FPlatformTime::Cycles64()));
            };
            switch (Step)
            {
            case 0:
                if (!Test.TestTrue(TEXT("The standalone map starts the native walker in the original vestibule"),
                    Position.X < -100. && FMath::Abs(Position.Y) < 20.)) return true;
                Key(EKeys::W, IE_Pressed);
                ++Step;
                return false;
            case 1:
                if (Position.X < 905.) return false;
                Key(EKeys::W, IE_Released);
                if (!Test.TestTrue(TEXT("Walking from the vestibule trips the real authored head at FD1"),
                    Motion->Current().phase != frontrooms::migration::run_recede::Phase::Armed)) return true;
                ++Step;
                return false;
            case 2:
                bSawOriginalRestack |= Mechanism->IsRestackVisible();
                if (Motion->Current().phase != frontrooms::migration::run_recede::Phase::Seated) return false;
                if (!Test.TestTrue(TEXT("The original masonry pieces replace the wall skin during the T2 steps"),
                    bSawOriginalRestack && !Mechanism->IsRestackVisible() && Mechanism->RestackPieceCount() == ExpectedPieces)) return true;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(FVector(4040., 0., 90.), false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                ++Step;
                return false;
            case 3:
                if (!Test.TestTrue(TEXT("The original goal leaf is solid before its push-bar use"),
                    World->LineTraceTestByChannel(FVector(4150., 0., 154.), FVector(4250., 0., 154.), ECC_Pawn))) return true;
                Key(EKeys::E, IE_Pressed);
                Key(EKeys::E, IE_Released);
                ++Step;
                return false;
            default:
                Test.TestTrue(TEXT("The seated goal leaf opens with real E input into the release hall"),
                    !World->LineTraceTestByChannel(FVector(4150., 0., 154.), FVector(4250., 0., 154.), ECC_Pawn));
                return true;
            }
        }

    private:
        FAutomationTestBase& Test;
        double Timeout;
        int32 Step = 0;
        bool bSawOriginalRestack = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyPlayTest, "FrontRooms.Run.StudyPlay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRunStudyPlay(*this));
    return true;
}

#endif
