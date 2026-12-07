#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsViewportAudit.h"
#include "Engine/Engine.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    class FTitleControlsParity final : public IAutomationLatentCommand
    {
    public:
        explicit FTitleControlsParity(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 110.) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Title controls did not finish stage %d"), Stage));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? Cast<AFrontRoomsCampaignController>(World->GetFirstPlayerController()) : nullptr;
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            const auto* Camera = Player ? Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget()) : nullptr;
            if (!Viewport || !Viewport->Viewport || !Player || !Mode || !Camera || !Mode->IsAtTitle() ||
                !Camera->ShouldShowStartPrompt() || Camera->GetCurtainOpacity() > .001f)
            {
                if (Stage == 0) return false;
                Test.AddError(TEXT("Title was left while previewing its control legend"));
                return true;
            }
            if (!StageStarted)
            {
                StageStarted = Now;
                return false;
            }
            const bool Handheld = FrontRoomsTouchDisplay::WantsTouchControls();
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            const auto SendKey = [&](const FKey Key, EInputEvent Event, float Amount)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, Device, Key, Event,
                    Amount, false, FPlatformTime::Cycles64()));
            };
            const auto Capture = [&](const TCHAR* Name) { return Frame.Ready(Test, *Viewport, Name, 20656951); };
            const auto CheckInput = [&](EFrontRoomsTitleInput Input)
            {
                return Test.TestTrue(TEXT("The live title reflects its most recent input mode"), Player->GetTitleInput() == Input);
            };

            switch (Stage)
            {
            case 0:
                if (Now - StageStarted < 2.9) return false;
                if (!CheckInput(Handheld ? EFrontRoomsTitleInput::Touch : EFrontRoomsTitleInput::KeyboardMouse)) return true;
                if (!Capture(Handheld ? TEXT("handheld-touch") : TEXT("desktop-controls"))) return false;
                if (Handheld)
                    SendKey(EKeys::Gamepad_LeftX, IE_Axis, .8f);
                else
                    SendKey(EKeys::K, IE_Pressed, 1.f);
                break;
            case 1:
                if (Now - StageStarted < .75) return false;
                if (!CheckInput(Handheld ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse)) return true;
                if (!Capture(Handheld ? TEXT("handheld-gamepad") : TEXT("desktop-dismissed"))) return false;
                if (!Handheld) return true;
                SendKey(EKeys::Gamepad_LeftX, IE_Axis, 0.f);
                SendKey(EKeys::K, IE_Pressed, 1.f);
                break;
            case 2:
                if (!CheckInput(EFrontRoomsTitleInput::KeyboardMouse)) return true;
                if (!Capture(TEXT("handheld-keyboard"))) return false;
                if (!Test.TestTrue(TEXT("A touch is accepted without leaving the title until release"),
                    Viewport->InputTouch(Viewport->Viewport, FTouchId(Device, ETouchIndex::Touch3), ETouchType::Began,
                        FVector2D(215., 205.), 1.f, FPlatformTime::Cycles64()))) return true;
                break;
            case 3:
                if (!CheckInput(EFrontRoomsTitleInput::Touch)) return true;
                return Capture(TEXT("handheld-touch-restored"));
            default:
                return true;
            }
            ++Stage;
            StageStarted = Now;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Frame;
        double Deadline;
        double StageStarted = 0.;
        int32 Stage = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFRTitleControlsParity, "FrontRooms.Visual.Play.TitleControlsParity",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFRTitleControlsParity::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FTitleControlsParity(*this));
    return true;
}

#endif
