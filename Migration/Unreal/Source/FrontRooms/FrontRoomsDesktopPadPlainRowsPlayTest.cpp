#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "Widgets/Input/SCheckBox.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Widgets/SWindow.h"

namespace
{
    TSharedPtr<SWidget> FindSettingsWidget(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (!Root->GetVisibility().IsVisible()) return nullptr;
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 I = 0; I < Children->Num(); ++I)
                if (auto Found = FindSettingsWidget(Children->GetChildAt(I), Tag)) return Found;
        return nullptr;
    }

    TSharedPtr<SWidget> LogicalRow(TSharedPtr<SWidget> Widget)
    {
        while (Widget)
        {
            if (Widget->GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting"))) return Widget;
            Widget = Widget->GetParentWidget();
        }
        return nullptr;
    }

    class FDesktopPadPlainRowsRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopPadPlainRowsRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 65.)
        {
            bOriginalFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
        }

        ~FDesktopPadPlainRowsRun() override
        {
            if (FrontRoomsProceduralLighting::GetReduceFlashing() != bOriginalFlashing)
                FrontRoomsProceduralLighting::SetReduceFlashing(bOriginalFlashing);
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop ordinary gamepad rows timed out in phase %d."), int32(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport || !Window) return false;

            const auto Find = [&Window](const TCHAR* Tag) { return FindSettingsWidget(Window->GetContent(), FName(Tag)); };
            const auto Camera = LogicalRow(Find(TEXT("FrontRooms.Pause.CameraMotion")));
            const auto FlashingCheck = StaticCastSharedPtr<SCheckBox>(Find(TEXT("FrontRooms.Pause.ReduceFlashing")));
            const auto Flashing = LogicalRow(FlashingCheck);
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();
            const bool bNintendo = FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad) ==
                FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
            const FKey Confirm = bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
            const FKey Back = bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
            switch (Phase)
            {
                case EPhase::Start:
                    if (Mode->IsAtTitle())
                    {
                        const auto* Title = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        if (Title && Title->CanAcceptStart() && Now >= NextStart)
                        {
                            GameplayTap(*Player, *Viewport, EKeys::SpaceBar);
                            NextStart = Now + .75;
                        }
                        return false;
                    }
                    if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() || !Mode->GetRuntimeWorld() ||
                        World->IsPaused() || Player->IsMoveInputIgnored() || Now < NextStart) return false;
                    if (CameraHandoffAt < 0.) CameraHandoffAt = Now;
                    if (Now - CameraHandoffAt < 2.) return false;
                    GameplayTap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Comfort;
                    return false;
                case EPhase::Comfort:
                    if (!bPaused) return false;
                    if (Mode->GetPauseTabForTest() != 1)
                    {
                        Mode->StepSettingsTab(*Player, 1 - Mode->GetPauseTabForTest());
                        ChangedAt = Now;
                        return false;
                    }
                    if (!Camera || !Flashing || Now - ChangedAt < .6) return false;
                    if (!Camera->HasKeyboardFocus() &&
                        !FSlateApplication::Get().SetKeyboardFocus(Camera, EFocusCause::Navigation)) return false;
                    SlateTap(Confirm);
                    ChangedAt = Now;
                    Phase = EPhase::CameraOpen;
                    return false;
                case EPhase::CameraOpen:
                    if (Now - ChangedAt < .55) return false;
                    if (!Test.TestTrue(TEXT("Physical platform Accept opens the actual CAMERA MOTION slider row without peeking"),
                        bPaused && HasHeight(Camera, 96.) && !Find(TEXT("FrontRooms.Pause.GraphicsPeek")))) return true;
                    SlateTap(EKeys::Gamepad_DPad_Down);
                    ChangedAt = Now;
                    Phase = EPhase::FlashingOpen;
                    return false;
                case EPhase::FlashingOpen:
                    if (Now - ChangedAt < .55) return false;
                    if (!Test.TestTrue(TEXT("D-pad down folds CAMERA MOTION and opens the real REDUCE FLASHING switch"),
                        bPaused && HasHeight(Camera, 48.) && Flashing && Flashing->HasKeyboardFocus() &&
                        Flashing->GetCachedGeometry().GetLocalSize().Y >= 95.25)) return true;
                    SlateTap(Confirm);
                    if (!Test.TestTrue(TEXT("Accept changes the native light accessibility setting through its real switch"),
                        FlashingCheck && FlashingCheck->IsChecked() != bOriginalFlashing &&
                        FrontRoomsProceduralLighting::GetReduceFlashing() != bOriginalFlashing)) return true;
                    SlateTap(EKeys::Gamepad_FaceButton_Left);
                    if (!Test.TestTrue(TEXT("Controller West restores the real switch's default"),
                        !FlashingCheck->IsChecked() && !FrontRoomsProceduralLighting::GetReduceFlashing())) return true;
                    SlateTap(Back);
                    ChangedAt = Now;
                    Phase = EPhase::Fold;
                    return false;
                case EPhase::Fold:
                    if (Now - ChangedAt < .45) return false;
                    if (!Test.TestTrue(TEXT("One physical Back folds the open row and leaves the game paused"),
                        bPaused && HasHeight(Flashing, 48.))) return true;
                    SlateTap(Back);
                    Phase = EPhase::Resume;
                    return false;
                case EPhase::Resume:
                    return !bPaused && !Find(TEXT("FrontRooms.Pause.SettingsScroll")) &&
                        !Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll"));
            }
            return false;
        }

    private:
        enum class EPhase { Start, Comfort, CameraOpen, FlashingOpen, Fold, Resume };
        EPhase Phase = EPhase::Start;
        FAutomationTestBase& Test;
        const double Deadline;
        double NextStart = 0., ChangedAt = 0., CameraHandoffAt = -1.;
        bool bOriginalFlashing = false;

        static bool HasHeight(const TSharedPtr<SWidget>& Widget, double Height)
        {
            return Widget && FMath::IsNearlyEqual(Widget->GetCachedGeometry().GetLocalSize().Y, Height, .75);
        }

        static void GameplayTap(APlayerController& Player, const UGameViewportClient& Viewport, FKey Key)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            for (const EInputEvent Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        static void SlateTap(FKey Key)
        {
            const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
            FSlateApplication::Get().ProcessKeyDownEvent(Event);
            FSlateApplication::Get().ProcessKeyUpEvent(Event);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopPadPlainRowsPlayTest, "FrontRooms.Settings.Play.DesktopPadPlainRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopPadPlainRowsPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Use the desktop Settings entry point"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopPadPlainRowsRun>(*this));
    return true;
}

#endif
