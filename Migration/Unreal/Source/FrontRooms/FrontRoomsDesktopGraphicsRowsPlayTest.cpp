#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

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
    TSharedPtr<SWidget> FindGraphicsWidget(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (!Root->GetVisibility().IsVisible()) return nullptr;
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 I = 0; I < Children->Num(); ++I)
                if (auto Found = FindGraphicsWidget(Children->GetChildAt(I), Tag)) return Found;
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

    class FDesktopGraphicsRowsRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopGraphicsRowsRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 65.) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop Graphics row proof timed out in phase %d."), int32(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport || !Window) return false;

            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindGraphicsWidget(Window->GetContent(), FName(Tag));
            };
            const auto Heading = Find(TEXT("FrontRooms.Pause.Row.Section"));
            const auto Quality = LogicalRow(Find(TEXT("FrontRooms.Graphics.Quality.0")));
            const auto Resolution = LogicalRow(Find(TEXT("FrontRooms.Graphics.Resolution.Auto")));
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();
            const int32 Seed = FCString::Atoi(World->URL.GetOption(TEXT("Seed="), TEXT("0")));
            switch (Phase)
            {
                case EPhase::Start:
                    if (Mode->IsAtTitle())
                    {
                        const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        if (Camera && Camera->CanAcceptStart() && Now >= NextStart)
                        {
                            GameplayTap(*Player, *Viewport, EKeys::SpaceBar);
                            NextStart = Now + .75;
                        }
                        return false;
                    }
                    if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() || !Mode->GetRuntimeWorld() ||
                        World->IsPaused() || Player->IsMoveInputIgnored() || Now < NextStart) return false;
                    GameplayTap(*Player, *Viewport, EKeys::Escape);
                    ChangedAt = Now;
                    Phase = EPhase::Closed;
                    return false;
                case EPhase::Closed:
                    if (!bPaused || !Heading || !Quality || !Resolution || Now - ChangedAt < .65) return false;
                    Test.TestTrue(TEXT("Graphics has an actual 32pt section header and two closed 48pt rows"),
                        HasHeight(Heading, 32.) && HasHeight(Quality, 48.) && HasHeight(Resolution, 48.));
                    if (!Quality->HasKeyboardFocus() &&
                        !FSlateApplication::Get().SetKeyboardFocus(Quality, EFocusCause::Navigation)) return false;
                    SlateTap(EKeys::Enter);
                    ChangedAt = Now;
                    Phase = EPhase::Open;
                    return false;
                case EPhase::Open:
                    if (!Quality || !Resolution || !bPaused) return false;
                    bSampledMotion |= Quality->GetCachedGeometry().GetLocalSize().Y > 48.5 &&
                        Quality->GetCachedGeometry().GetLocalSize().Y < 120.;
                    if (Now - ChangedAt < .65) return false;
                    if (!Test.TestTrue(TEXT("Enter expands Quality beyond twice its normal height to fit the complete wrapped explanation"),
                        Quality->GetCachedGeometry().GetLocalSize().Y > 96. && HasHeight(Resolution, 48.))) return true;
                    if (FrontRoomsTouchDisplay::PrefersReducedMotion())
                        Test.TestFalse(TEXT("Reduced motion jumps the real row's height"), bSampledMotion);
                    else if (!bSampledMotion)
                        Test.AddInfo(TEXT("No intermediate row geometry was sampled before the opening completed."));
                    if (!Capture.Ready(Test, *Viewport, TEXT("desktop-graphics-quality-open"), Seed)) return false;
                    SlateTap(EKeys::Down);
                    ChangedAt = Now;
                    Phase = EPhase::Move;
                    return false;
                case EPhase::Move:
                    if (!Quality || !Resolution || !bPaused || Now - ChangedAt < .35) return false;
                    if (!Test.TestTrue(TEXT("Down opens the next real Graphics row and folds the previous one"),
                        HasHeight(Quality, 48.) && HasHeight(Resolution, 96.) && Resolution->HasKeyboardFocus())) return true;
                    if (!Capture.Ready(Test, *Viewport, TEXT("desktop-graphics-resolution-open"), Seed)) return false;
                    SlateTap(EKeys::Escape);
                    ChangedAt = Now;
                    Phase = EPhase::Fold;
                    return false;
                case EPhase::Fold:
                    if (Now - ChangedAt < .35) return false;
                    if (!Test.TestTrue(TEXT("First Escape folds the open row and leaves the actual pause active"),
                        bPaused && HasHeight(Resolution, 48.))) return true;
                    GameplayTap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Resume;
                    return false;
                case EPhase::Resume:
                    return !bPaused && !Find(TEXT("FrontRooms.Pause.SettingsScroll")) &&
                        !Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll"));
            }
            return false;
        }

    private:
        enum class EPhase { Start, Closed, Open, Move, Fold, Resume };
        EPhase Phase = EPhase::Start;
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Capture;
        const double Deadline;
        double NextStart = 0., ChangedAt = 0.;
        bool bSampledMotion = false;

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopGraphicsRowsPlayTest, "FrontRooms.Settings.Play.DesktopGraphicsRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopGraphicsRowsPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Test the actual Windows desktop sheet"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopGraphicsRowsRun>(*this));
    return true;
}

#endif
