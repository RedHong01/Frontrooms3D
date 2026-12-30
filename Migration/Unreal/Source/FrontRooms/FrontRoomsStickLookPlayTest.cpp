#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsProceduralWorld.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    /** Tilts the right stick in the running campaign and measures how fast the view turns. */
    class FTiltRightStick final : public IAutomationLatentCommand
    {
    public:
        explicit FTiltRightStick(FAutomationTestBase& InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 120.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The right stick test timed out at case %d."), Case));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport) return false;
            if (Mode->IsAtTitle())
            {
                if (FPlatformTime::Seconds() >= NextStart)
                {
                    Mode->StartFromTitle(*Player);
                    NextStart = FPlatformTime::Seconds() + 1.;
                }
                return false;
            }
            if (!Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn()) || Player->GetViewTarget() != Player->GetPawn() ||
                Player->IsLookInputIgnored() || World->IsPaused()) return false;
            if (Frame++ < 30) return false;

            struct FCase { FVector2D Tilt; FVector2D Rate; const TCHAR* Name; };
            // Unity: dead zone .125 to .925, squared, 160 degrees a second across and 110 up and down.
            static const FCase Cases[] = {
                {{1., 0.}, {160., 0.}, TEXT("full tilt to the right")},
                {{-1., 0.}, {-160., 0.}, TEXT("full tilt to the left")},
                {{.525, 0.}, {40., 0.}, TEXT("half of the live travel turns at a quarter of the speed")},
                {{0., -1.}, {0., -110.}, TEXT("full tilt down")},
                {{.1, .05}, {0., 0.}, TEXT("rest noise inside the dead zone")}
            };
            if (Case >= UE_ARRAY_COUNT(Cases)) return true;
            const auto& Now = Cases[Case];
            if (Step == 0)
            {
                Player->SetControlRotation(FRotator(0., Player->GetControlRotation().Yaw, 0.));
                Send(*Player, *Viewport, Now.Tilt);
                ++Step;
                return false;
            }
            // Leave two frames for the device value to arrive, then measure over twenty.
            if (++Step == 3)
            {
                From = Player->GetControlRotation();
                Seconds = 0.;
                return false;
            }
            if (Step < 3) return false;
            Seconds += FApp::GetDeltaTime();
            if (Step < 23) return false;
            const FRotator Turned = (Player->GetControlRotation() - From).GetNormalized();
            const FVector2D Wanted = Now.Rate * Seconds;
            Test.AddInfo(FString::Printf(TEXT("%s: turned %.2f by %.2f degrees in %.3f s, wanted %.2f by %.2f."), Now.Name, Turned.Yaw, Turned.Pitch,
                Seconds, Wanted.X, Wanted.Y));
            Test.TestTrue(FString::Printf(TEXT("Yaw follows %s"), Now.Name), FMath::Abs(Turned.Yaw - Wanted.X) <= .06 * FMath::Abs(Wanted.X) + .05);
            Test.TestTrue(FString::Printf(TEXT("Pitch follows %s"), Now.Name), FMath::Abs(Turned.Pitch - Wanted.Y) <= .06 * FMath::Abs(Wanted.Y) + .05);
            Send(*Player, *Viewport, FVector2D::ZeroVector);
            Step = 0;
            ++Case;
            return false;
        }

    private:
        static void Send(APlayerController& Player, UGameViewportClient& Viewport, FVector2D Tilt)
        {
            const auto Pad = FInputDeviceId::CreateFromInternalId(0);
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Pad, EKeys::Gamepad_RightX, float(Tilt.X), float(FApp::GetDeltaTime()), 1, FPlatformTime::Cycles64()));
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Pad, EKeys::Gamepad_RightY, float(Tilt.Y), float(FApp::GetDeltaTime()), 1, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        const double Deadline;
        double NextStart = 0., Seconds = 0.;
        int32 Frame = 0, Step = 0;
        uint32 Case = 0;
        FRotator From = FRotator::ZeroRotator;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStickLookPlayTest, "FrontRooms.Interface.StickLook.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsStickLookPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTiltRightStick(*this));
    return true;
}

#endif
