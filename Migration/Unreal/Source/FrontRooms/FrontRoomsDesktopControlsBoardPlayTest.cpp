#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsControlsSlate.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/SWindow.h"

namespace
{
    using FBoardWidget = FrontRoomsControlsSlate::SFrontRoomsControlsBoard;

    TSharedPtr<SWidget> FindBoardSettingsWidget(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (!Root->GetVisibility().IsVisible()) return nullptr;
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 I = 0; I < Children->Num(); ++I)
                if (auto Found = FindBoardSettingsWidget(Children->GetChildAt(I), Tag)) return Found;
        return nullptr;
    }

    class FDesktopControlsBoardRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopControlsBoardRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 120.) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop Controls board timed out in phase %d."), int32(Phase)));
                return true;
            }
            const auto* Engine = GEngine;
            auto* Viewport = Engine ? Engine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport || !Window) return false;

            if (Phase == EPhase::Start)
            {
                if (Mode->IsAtTitle())
                {
                    const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                    if (Camera && Camera->CanAcceptStart() && Now >= NextStartKey)
                    {
                        Tap(*Player, *Viewport, EKeys::SpaceBar);
                        NextStartKey = Now + .75;
                    }
                    return false;
                }
                if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() || !Mode->GetRuntimeWorld() ||
                    World->IsPaused() || !Player->PlayerInput || Player->IsMoveInputIgnored()) return false;
                if (StartedAt < 0.) StartedAt = Now;
                if (Now - StartedAt < .4) return false;
                ViewSeed = FCString::Atoi(World->URL.GetOption(TEXT("Seed="), TEXT("0")));
                Tap(*Player, *Viewport, EKeys::Escape);
                Phase = EPhase::Pause;
                return false;
            }

            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindBoardSettingsWidget(Window->GetContent(), FName(Tag));
            };
            const auto Keyboard = Find(TEXT("FrontRooms.Pause.Controls.KeyboardRow"));
            const auto Controller = Find(TEXT("FrontRooms.Pause.Controls.ControllerRow"));
            const auto Keys = StaticCastSharedPtr<FBoardWidget>(Find(TEXT("FrontRooms.Pause.Controls.KeyboardBoard")));
            const auto Pad = StaticCastSharedPtr<FBoardWidget>(Find(TEXT("FrontRooms.Pause.Controls.ControllerBoard")));
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();
            const auto Footer = Find(TEXT("FrontRooms.Pause.Frame.FooterContents"));
            const float FooterOpacity = Footer ? Footer->GetRenderOpacity() : 1.f;

            switch (Phase)
            {
                case EPhase::Pause:
                    if (!bPaused || !Find(TEXT("FrontRooms.Pause.SettingsScroll"))) return false;
                    Phase = EPhase::Tabs;
                    NextTabKey = Now;
                    return false;
                case EPhase::Tabs:
                    if (Mode->GetPauseTabForTest() == 2)
                    {
                        if (!Arranged(Keyboard) || !Arranged(Controller)) return false;
                        if (EnteredTabAt < 0.) EnteredTabAt = Now;
                        if (Now - EnteredTabAt < .35) return false;
                        if (!Activate(Keyboard)) return false;
                        OpenedAt = Now;
                        Phase = EPhase::Keyboard;
                        return false;
                    }
                    if (Now >= NextTabKey)
                    {
                        Tap(*Player, *Viewport, EKeys::E);
                        NextTabKey = Now + .22;
                    }
                    return false;
                case EPhase::Keyboard:
                    LowestOpenFooter = FMath::Min(LowestOpenFooter, FooterOpacity);
                    if (!Arranged(Keys) || Now - OpenedAt < .65) return false;
                    CheckFooter(Footer, LowestOpenFooter, TEXT("opening the keyboard board"));
                    if (!Capture.Ready(Test, *Viewport, TEXT("settings-keyboard-board"), ViewSeed)) return false;
                    Test.TestTrue(TEXT("Both Settings rows open individually while the campaign stays paused"), bPaused && !Pad);
                    Test.TestTrue(TEXT("The live keyboard board is measured in Slate"),
                        Keys->GetSelectedCopy().TitleSize.X > 10. && Keys->GetCachedGeometry().GetLocalSize().X > 300.);
                    Test.TestEqual(TEXT("W, A, S, D come from this campaign's active move axes"), Keys->GetSelectedCopy().Note,
                        FString(TEXT("W A S D")));
                    SentRestartAt = Now;
                    Tap(*Player, *Viewport, EKeys::R);
                    Phase = EPhase::KeyboardR;
                    return false;
                case EPhase::KeyboardR:
                    if (Now - SentRestartAt < .22) return false;
                    Test.TestTrue(TEXT("R leaves the open board and current run alone"), bPaused && Keys && !Mode->IsAtTitle());
                    Tap(*Player, *Viewport, EKeys::Escape);
                    FoldedAt = Now;
                    Phase = EPhase::FoldKeys;
                    return false;
                case EPhase::FoldKeys:
                    LowestFoldFooter = FMath::Min(LowestFoldFooter, FooterOpacity);
                    if (Keys || Now - FoldedAt < .36) return false;
                    CheckFooter(Footer, LowestFoldFooter, TEXT("folding the keyboard board"));
                    if (!Test.TestTrue(TEXT("Physical Escape folds only the keyboard board"), bPaused && Arranged(Controller)))
                        return true;
                    if (!Activate(Controller)) return false;
                    OpenedAt = Now;
                    Phase = EPhase::Pad;
                    return false;
                case EPhase::Pad:
                {
                    if (!Arranged(Pad) || Now - OpenedAt < .65) return false;
                    if (!Capture.Ready(Test, *Viewport, TEXT("settings-controller-board"), ViewSeed)) return false;
                    Test.TestTrue(TEXT("The real Settings controller board opened in place with the keyboard board folded"), bPaused && !Keys);
                    bool bTapToBreak = false;
                    if (GConfig) GConfig->GetBool(TEXT("FrontRooms.Comfort"), TEXT("TapToBreak"), bTapToBreak, GGameUserSettingsIni);
                    Test.TestEqual(TEXT("The controller board uses the live Break Glass preference and authored first focus"),
                        Pad->GetSelectedCopy().Note, FString(bTapToBreak ? TEXT("TAP AT GLASS: BREAK IT") : TEXT("HOLD AT GLASS: BREAK IT")));
                    Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::FoldPad;
                    return false;
                }
                case EPhase::FoldPad:
                    if (Pad) return false;
                    if (!Test.TestTrue(TEXT("Physical Escape folds only the controller board"), bPaused)) return true;
                    Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Resume;
                    return false;
                case EPhase::Resume:
                    if (bPaused || Find(TEXT("FrontRooms.Pause.SettingsScroll")) || Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll")))
                        return false;
                    Test.TestTrue(TEXT("Escape from folded Controls restores normal campaign input"),
                        !Player->IsMoveInputIgnored() && !Player->IsLookInputIgnored() && !World->IsPaused() && !Mode->IsAtTitle());
                    return true;
                default: return false;
            }
        }

    private:
        enum class EPhase { Start, Pause, Tabs, Keyboard, KeyboardR, FoldKeys, Pad, FoldPad, Resume };
        FAutomationTestBase& Test;
        EPhase Phase = EPhase::Start;
        double Deadline, StartedAt = -1., NextStartKey = 0., NextTabKey = 0., EnteredTabAt = -1., SentRestartAt = 0., OpenedAt = 0.;
        double FoldedAt = 0.;
        float LowestOpenFooter = 1.f, LowestFoldFooter = 1.f;
        int32 ViewSeed = 0;
        FrontRoomsViewportAudit::FFrame Capture;

        void CheckFooter(const TSharedPtr<SWidget>& Footer, float Lowest, const TCHAR* Transition)
        {
            const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            Test.TestTrue(FString::Printf(TEXT("The bottom buttons settle after %s"), Transition),
                Footer && Footer->GetRenderOpacity() > .995f);
            Test.TestTrue(FString::Printf(TEXT("The bottom buttons %s when %s (minimum opacity %.3f)"),
                bReduced ? TEXT("stay visible") : TEXT("fade up"), Transition, Lowest),
                bReduced ? Lowest > .995f : Lowest < .15f);
        }

        static bool Arranged(const TSharedPtr<SWidget>& Widget)
        {
            return Widget && Widget->GetCachedGeometry().GetLocalSize().GetMin() > 0.;
        }

        static void Tap(APlayerController& Player, const UGameViewportClient& Viewport, FKey Key)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, IE_Pressed, FPlatformTime::Cycles64()));
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, IE_Released, FPlatformTime::Cycles64()));
        }

        static bool Activate(const TSharedPtr<SWidget>& Widget)
        {
            auto& Slate = FSlateApplication::Get();
            if (!Widget->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Widget, EFocusCause::Navigation))
                return false;
            const FKeyEvent Accept(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
            Slate.ProcessKeyDownEvent(Accept);
            Slate.ProcessKeyUpEvent(Accept);
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopControlsBoardPlayTest, "FrontRooms.Settings.Play.DesktopControlsBoards",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopControlsBoardPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Use desktop Settings for the native board acceptance"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopControlsBoardRun>(*this));
    return true;
}
#endif
