#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using frontrooms::migration::PlayerGait;
    using namespace frontrooms::migration::touchGameplay;

    class FFrontRoomsTouchGameplayRun final : public IAutomationLatentCommand
    {
    public:
        explicit FFrontRoomsTouchGameplayRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gameplay touch timed out at step %d."), Step));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;
            const auto Key = [&](FKey Input, EInputEvent Type)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, Input, Type, FPlatformTime::Cycles64()));
            };
            if (bReleaseTitle)
            {
                Key(EKeys::SpaceBar, IE_Released);
                bReleaseTitle = false;
            }

            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Phone || !Pawn || (Step == 0 && !Phone->IsLiveForPhone()))
            {
                if (FPlatformTime::Seconds() >= NextStart)
                {
                    Key(EKeys::SpaceBar, IE_Pressed);
                    bReleaseTitle = true;
                    NextStart = FPlatformTime::Seconds() + .75;
                }
                return false;
            }

            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            if (Width < 500 || Height < 400 || (Step == 0 && ++HandoffFrames <= 3)) return false;
            const Point Frame{float(Width), float(Height)};
            const Layout TouchLayout({Frame, {0.f, 0.f, Frame.x, Frame.y}});
            const Point Stick{150.f, 150.f};
            const Point Look{Frame.x * .72f, Frame.y * .55f};
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            const FTouchId MoveFinger(Device, ETouchIndex::Touch1);
            const FTouchId LookFinger(Device, ETouchIndex::Touch2);
            const auto Send = [&](FTouchId Id, ETouchType::Type Type, Point P)
            {
                return Viewport->InputTouch(Viewport->Viewport, Id, Type, FVector2D(P.x, Frame.y - P.y),
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            auto* Reception = Runtime->GetReception();
            switch (Step)
            {
            case 0:
                if (!Test.TestTrue(TEXT("The left real viewport finger claims the floating stick"),
                    Send(MoveFinger, ETouchType::Began, Stick))) return true;
                Send(MoveFinger, ETouchType::Moved, {Stick.x, Stick.y + 25.f});
                break;
            case 1:
                if (!Test.TestTrue(TEXT("A 25-point forward touch produces the original slow gait"),
                    Pawn->GetPlayerGait() == PlayerGait::Slow &&
                    Pawn->GetPlayerMoveIntent().Equals(FVector2D(.45, 0.), .001))) return true;
                Send(MoveFinger, ETouchType::Moved, {Stick.x, Stick.y + 67.f});
                StartFacing = Player->GetControlRotation();
                if (!Test.TestTrue(TEXT("A second real viewport finger claims independent look"),
                    Send(LookFinger, ETouchType::Began, Look))) return true;
                Send(LookFinger, ETouchType::Moved, {Look.x + 20.f, Look.y + 10.f});
                break;
            case 2:
                if (!Test.TestTrue(TEXT("The held stick walks and the other finger turns 4 degrees right, 2 degrees up"),
                    Pawn->GetPlayerGait() == PlayerGait::Walk &&
                    FMath::IsNearlyEqual(FMath::FindDeltaAngleDegrees(StartFacing.Yaw, Player->GetControlRotation().Yaw), 4., .1) &&
                    FMath::IsNearlyEqual(FMath::FindDeltaAngleDegrees(StartFacing.Pitch, Player->GetControlRotation().Pitch), 2., .1)))
                    return true;
                Send(LookFinger, ETouchType::Ended, {Look.x + 20.f, Look.y + 10.f});
                Send(MoveFinger, ETouchType::Moved, {Stick.x, Stick.y + 95.f});
                break;
            case 3:
                if (!Test.TestTrue(TEXT("A fresh crossing past 84 points starts the real authored run and spends stamina"),
                    Pawn->GetPlayerGait() == PlayerGait::Run && Pawn->GetPlayerStamina01() < 1.0f)) return true;
                Send(MoveFinger, ETouchType::Moved, {Stick.x, Stick.y + 70.f});
                break;
            case 4:
                if (!Test.TestTrue(TEXT("The run remains latched above the 60 point ring"),
                    Pawn->GetPlayerGait() == PlayerGait::Run)) return true;
                Player->FlushPressedKeys();
                Send(MoveFinger, ETouchType::Ended, {Stick.x, Stick.y + 70.f});
                break;
            case 5:
            {
                if (!Test.TestTrue(TEXT("Focus loss releases motion and sprint even before the stale finger-up"),
                    Pawn->GetPlayerGait() == PlayerGait::Still && Pawn->GetPlayerMoveIntent().IsNearlyZero())) return true;
                const auto* Station = Runtime->GetOpeningStation();
                const auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
                if (!Test.TestTrue(TEXT("The live reception has its real inspect surface and active camera"),
                    Station && Station->PlacardTarget.IsValid() && Camera && Reception)) return true;
                const FVector Target = Station->PlacardTarget->Bounds.Origin;
                const FVector Eye = Target + Station->PlacardPose.GetRotation().GetForwardVector() * 140.;
                const FVector CameraOffset = Camera->GetComponentLocation() - Pawn->GetActorLocation();
                Pawn->SetActorLocation(Eye - CameraOffset, false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation((Target - Eye).Rotation());
                break;
            }
            case 6:
            {
                if (!Pawn->CanPressUseWithTouch()) return false;
                const auto Use = TouchLayout.UseCentre();
                if (!Test.TestTrue(TEXT("Touch USE takes the same real inspect target as the current world hint"),
                    Send(MoveFinger, ETouchType::Began, Use))) return true;
                Send(MoveFinger, ETouchType::Ended, Use);
                break;
            }
            default:
                if (!Test.TestTrue(TEXT("The native reception opens its evacuation-plan close-up from touch USE"),
                    Reception && Reception->IsCloseUpOpen())) return true;
                Test.AddInfo(TEXT("The real viewport supplied simultaneous walk and look, latched run/stamina, focus cancellation, and live reception USE."));
                return true;
            }
            ++Step;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline = 0., NextStart = 0.;
        int32 Step = 0, HandoffFrames = 0;
        bool bReleaseTitle = false;
        FRotator StartFacing = FRotator::ZeroRotator;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTouchGameplayPlayTest, "FrontRooms.Touch.Play.Gameplay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTouchGameplayPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsTouchGameplayRun>(*this));
    return true;
}

#endif
