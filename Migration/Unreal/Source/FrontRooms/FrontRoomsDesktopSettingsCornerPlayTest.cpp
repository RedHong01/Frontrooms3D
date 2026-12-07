#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopSettingsRows.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Widgets/SWindow.h"

namespace
{
    TSharedPtr<SWidget> FindCornerPart(const TSharedRef<SWidget>& Root, const FName PartTag)
    {
        if (!Root->GetVisibility().IsVisible()) return nullptr;
        if (Root->GetTag() == PartTag) return Root;
        if (auto* Children = Root->GetChildren())
        {
            for (int32 Index = 0; Index < Children->Num(); ++Index)
                if (const auto Found = FindCornerPart(Children->GetChildAt(Index), PartTag)) return Found;
        }
        return nullptr;
    }

    class FDesktopSettingsCornerRun final : public IAutomationLatentCommand
    {
    public:
        FDesktopSettingsCornerRun(FAutomationTestBase& InTest, bool bInPad) : Test(InTest), bPad(bInPad) {}

        ~FDesktopSettingsCornerRun() override
        {
            if (FSlateApplication::IsInitialized()) ReleaseDirection();
            if (bInstalledPad) FInputDeviceRegistry::ClearSimulatedDescriptor(Device());
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop Settings corner proof timed out in stage %d."), int32(Stage)));
                return true;
            }

            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Player || !Mode || !Window || !Viewport->Viewport || !FSlateApplication::IsInitialized()) return false;
            if (Now < NextAction || GFrameCounter < NextFrame) return false;
            ReleaseDirection();

            if (Stage == EStage::Start)
            {
                if (Mode->IsAtTitle())
                {
                    if (const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        Camera && Camera->CanAcceptStart())
                    {
                        GameplayTap(*Player, *Viewport, EKeys::SpaceBar);
                        NextAction = Now + .75;
                    }
                    return false;
                }
                if (!Mode->GetRuntimeWorld() || !Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn()) return false;
                if (CameraReadyAt < 0.) CameraReadyAt = Now;
                if (Now - CameraReadyAt < 2.) return false;
                GameplayTap(*Player, *Viewport, EKeys::Escape);
                return Advance(EStage::Assist, .55);
            }

            const auto Frame = FindCornerPart(Window->GetContent(), TEXT("FrontRooms.Pause.DesktopSheet"));
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();
            if (Stage == EStage::Finished)
            {
                if (Frame && !Mode->IsCampaignPaused() && Now < NextAction + 1.) return false;
                return Test.TestTrue(TEXT("Corner Back resumes the real run and restores input"),
                    !Mode->IsCampaignPaused() && !World->IsPaused() && !Player->IsMoveInputIgnored() &&
                    Mode->GetRuntimeWorld() && !Mode->IsAtTitle() && !Frame);
            }
            if (Stage == EStage::Assist)
            {
                if (!bPaused || !Frame) return false;
                if (Mode->GetPauseTabForTest() != 3)
                {
                    SlateTap(EKeys::Tab);
                    return Advance(EStage::Assist, .55);
                }

                const auto Scroll = FindCornerPart(Frame.ToSharedRef(), TEXT("FrontRooms.Pause.SettingsScroll"));
                auto Target = Scroll ? FindCornerPart(Scroll.ToSharedRef(), TEXT("FrontRooms.Pause.PhoneMapArrow")) : nullptr;
                while (Target && Target->GetTag() != TEXT("FrontRooms.Pause.Row.Setting")) Target = Target->GetParentWidget();
                if (!Target || Target->GetCachedGeometry().GetLocalSize().Y <= 0.) return false;

                auto& Slate = FSlateApplication::Get();
                if (const auto* Local = Player->GetLocalPlayer())
                    User = Slate.GetUserIndexForPlatformUser(Local->GetPlatformUserId()).Get(0);
                if (!Slate.SetUserFocus(User, Target, EFocusCause::Navigation)) return false;
                LastRow = Target;
                if (bPad)
                {
                    FInputDeviceRegistry::SetSimulatedDescriptor(Device(), {Device(), TEXT("DefaultGamepad"), TEXT("Gamepad")});
                    bInstalledPad = true;
                }
                Direction(EKeys::Down, EKeys::Gamepad_DPad_Down);
                return Advance(EStage::FirstDown);
            }

            const auto Row = LastRow.Pin();
            if (!Test.TestTrue(TEXT("Corner navigation remains in the real paused game and on ASSIST"),
                bPaused && Frame && Row && Mode->GetPauseTabForTest() == 3)) return true;

            const auto SlateUser = FSlateApplication::Get().GetUser(User);
            const auto Focus = SlateUser ? SlateUser->GetFocusedWidget() : nullptr;
            const FName FocusTag = Focus ? Focus->GetTag() : NAME_None;
            const bool bExpanded = FrontRoomsDesktopSettingsRows::IsExpanded(*Row);
            const bool bResume = FocusTag == TEXT("FrontRooms.Pause.Frame.Resume");
            const bool bEnd = FocusTag == TEXT("FrontRooms.Pause.Frame.EndRun");
            const int32 Seed = FCString::Atoi(World->URL.GetOption(TEXT("Seed="), TEXT("0")));

            switch (Stage)
            {
                case EStage::FirstDown:
                    if (!Test.TestTrue(TEXT("First Down opens the armed final row and leaves the same Slate focus"),
                        Focus == Row && bExpanded)) return true;
                    // One Slate update at neutral keeps the two physical D-pad presses distinct.
                    return Advance(EStage::SecondDown);
                case EStage::SecondDown:
                    Direction(EKeys::Down, EKeys::Gamepad_DPad_Down);
                    return Advance(EStage::Resume);
                case EStage::Resume:
                    if (!Test.TestTrue(TEXT("Down past the final row focuses Resume and folds the row"),
                        bResume && !bExpanded)) return true;
                    if (!bReturned && Capture.IsEnabled() && Now < NextAction + .30) return false;
                    if (!bReturned && !Capture.Ready(Test, *Viewport,
                        bPad ? TEXT("settings-corner-pad-resume") : TEXT("settings-corner-keyboard-resume"), Seed)) return false;
                    Direction(EKeys::Left, EKeys::Gamepad_DPad_Left);
                    return Advance(EStage::End);
                case EStage::End:
                    if (!Test.TestTrue(TEXT("Left focuses End Run without executing the button"), bEnd && !bExpanded)) return true;
                    if (bReturned)
                    {
                        SlateTap(bPad ? BackButton(*Player) : EKeys::Escape);
                        return Advance(EStage::Finished, .3);
                    }
                    if (Capture.IsEnabled() && Now < NextAction + .30) return false;
                    if (!Capture.Ready(Test, *Viewport,
                        bPad ? TEXT("settings-corner-pad-end-run") : TEXT("settings-corner-keyboard-end-run"), Seed)) return false;
                    if (bPad)
                    {
                        SlateTap(EKeys::Gamepad_FaceButton_Left);
                        SlateTap(EKeys::Gamepad_FaceButton_Top);
                    }
                    else SlateTap(EKeys::SpaceBar);
                    return Advance(EStage::Ignored);
                case EStage::Ignored:
                    if (!Test.TestTrue(TEXT("Space or the secondary gamepad buttons preserve End Run focus"), bEnd)) return true;
                    Direction(EKeys::Right, EKeys::Gamepad_DPad_Right);
                    return Advance(EStage::Right);
                case EStage::Right:
                    if (!Test.TestTrue(TEXT("Right returns to Resume without executing it"), bResume)) return true;
                    if (bPad) Axis(0.8f);
                    else SlateTap(EKeys::Up);
                    return Advance(EStage::ReopenedRow);
                case EStage::ReopenedRow:
                    if (!Test.TestTrue(TEXT("Up, including the real Slate left-stick axis, restores focus and reopens the same row"),
                        Focus == Row && bExpanded)) return true;
                    bReturned = true;
                    if (bPad) Axis(-0.8f);
                    else SlateTap(EKeys::Down);
                    return Advance(EStage::Resume);
                default:
                    return true;
            }
        }

    private:
        enum class EStage : uint8 { Start, Assist, FirstDown, SecondDown, Resume, End, Ignored, Right, ReopenedRow, Finished };

        static FInputDeviceId Device() { return FInputDeviceId::CreateFromInternalId(0); }

        static void GameplayTap(APlayerController& Player, const UGameViewportClient& Viewport, FKey Key)
        {
            for (const auto Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device(), Key, Event, FPlatformTime::Cycles64()));
        }

        FKeyEvent KeyEvent(FKey Key) const { return FKeyEvent(Key, FModifierKeysState(), Device(), false, 0, 0, User); }

        void SlateTap(FKey Key)
        {
            const auto Event = KeyEvent(Key);
            auto& Slate = FSlateApplication::Get();
            Slate.ProcessKeyDownEvent(Event);
            Slate.ProcessKeyUpEvent(Event);
        }

        void Axis(float Value)
        {
            FSlateApplication::Get().ProcessAnalogInputEvent(
                FAnalogInputEvent(EKeys::Gamepad_LeftY, FModifierKeysState(), Device(), false, 0, 0, Value, User));
            bTilted = !FMath::IsNearlyZero(Value);
        }

        void Direction(FKey Keyboard, FKey Controller)
        {
            if (!bPad)
            {
                SlateTap(Keyboard);
                return;
            }
            HeldPad = Controller;
            FSlateApplication::Get().ProcessKeyDownEvent(KeyEvent(HeldPad));
        }

        void ReleaseDirection()
        {
            if (HeldPad.IsValid()) FSlateApplication::Get().ProcessKeyUpEvent(KeyEvent(HeldPad));
            HeldPad = {};
            if (bTilted) Axis(0.f);
        }

        static FKey BackButton(const APlayerController& Player)
        {
            return FrontRoomsTitleDevice(&Player, EFrontRoomsTitleInput::Gamepad) ==
                FrontRoomsTitleControlsLegend::EInputDevice::Nintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
        }

        bool Advance(EStage Next, double Wait = 0.)
        {
            Stage = Next;
            NextFrame = GFrameCounter + 2;
            NextAction = FPlatformTime::Seconds() + Wait;
            return false;
        }

        FAutomationTestBase& Test;
        const bool bPad;
        const double Deadline = FPlatformTime::Seconds() + 85.;
        EStage Stage = EStage::Start;
        FrontRoomsViewportAudit::FFrame Capture;
        TWeakPtr<SWidget> LastRow;
        FKey HeldPad;
        uint32 User = 0;
        uint64 NextFrame = 0;
        double NextAction = 0., CameraReadyAt = -1.;
        bool bTilted = false, bReturned = false, bInstalledPad = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopCornerKeyboardPlayTest, "FrontRooms.Settings.Play.DesktopCornerKeyboard",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopCornerKeyboardPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Run the real desktop Settings sheet"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopSettingsCornerRun>(*this, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopCornerPadPlayTest, "FrontRooms.Settings.Play.DesktopCornerPad",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopCornerPadPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Run the real desktop Settings sheet"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopSettingsCornerRun>(*this, true));
    return true;
}

#endif
