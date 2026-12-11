#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Widgets/Input/SSlider.h"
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
                    bInitiallyFixed = Find(TEXT("FrontRooms.Graphics.Resolution.Scale")).IsValid();
                    if (!bInitiallyFixed) SlateTap(EKeys::Right);
                    Phase = EPhase::SelectScale;
                    return false;
                case EPhase::SelectScale:
                {
                    const auto Slider = StaticCastSharedPtr<SSlider>(Find(TEXT("FrontRooms.Graphics.Resolution.Scale")));
                    if (!bPaused || !Slider) return false;
                    OriginalScaleStop = FMath::RoundToInt(Slider->GetValue() * 10.f);
                    SlateTap(EKeys::Down);
                    ChangedAt = Now;
                    Phase = EPhase::Scale;
                    return false;
                }
                case EPhase::Scale:
                {
                    const auto Slider = StaticCastSharedPtr<SSlider>(Find(TEXT("FrontRooms.Graphics.Resolution.Scale")));
                    const auto ScaleRow = LogicalRow(Slider);
                    if (!bPaused || !ScaleRow || !ScaleRow->HasKeyboardFocus() || Now - ChangedAt < .4) return false;
                    const auto* Settings = UGameUserSettings::GetGameUserSettings();
                    if (!Test.TestNotNull(TEXT("The running Graphics sheet uses the native user settings"), Settings)) return true;
                    const auto Percent = [Settings] { return FMath::RoundToInt(Settings->ScalabilityQuality.ResolutionQuality); };
                    // A bound Slate slider updates its paint attributes on the next frame. Read the committed setting here.
                    SlateTap(EKeys::BackSpace);
                    SlateTap(EKeys::Left);
                    Test.TestEqual(TEXT("Keyboard Left selects the 95% stop"), Percent(), 95);
                    SlateTap(EKeys::Gamepad_DPad_Left);
                    Test.TestEqual(TEXT("Controller Left selects the 90% stop on the same row"), Percent(), 90);
                    SlateTap(EKeys::BackSpace);
                    Test.TestEqual(TEXT("Backspace restores the actual RENDER SCALE row's source default"), Percent(), 100);
                    ClickSlider(*Window, *Slider, 4.);
                    Test.TestEqual(TEXT("Pointer input eight pixels left of the track selects 50%"), Percent(), 50);
                    ClickSlider(*Window, *Slider, 156.);
                    Test.TestEqual(TEXT("Pointer input on the measured 80% tick selects exactly that stop"), Percent(), 80);
                    Test.TestTrue(TEXT("Pointer input leaves keyboard focus on the same settings row"), ScaleRow->HasKeyboardFocus());
                    ScaleSelectionFrame = GFrameCounter;
                    Phase = EPhase::ScaleFrame;
                    return false;
                }
                case EPhase::ScaleFrame:
                {
                    const auto Slider = StaticCastSharedPtr<SSlider>(Find(TEXT("FrontRooms.Graphics.Resolution.Scale")));
                    const auto Fill = Find(TEXT("FrontRooms.Graphics.Resolution.Scale.Fill"));
                    const auto Thumb = Find(TEXT("FrontRooms.Graphics.Resolution.Scale.Thumb"));
                    if (!bPaused || !Slider || !Fill || !Thumb || GFrameCounter < ScaleSelectionFrame + 2) return false;
                    if (!Capture.Ready(Test, *Viewport, TEXT("desktop-graphics-render-scale-80"), Seed)) return false;
                    Test.TestEqual(TEXT("The painted slider shows the selected 80% stop"), Slider->GetValue(), .6f);
                    const auto FillGeometry = Fill->GetCachedGeometry();
                    const auto ThumbGeometry = Thumb->GetCachedGeometry();
                    const auto InFill = FillGeometry.AbsoluteToLocal(ThumbGeometry.LocalToAbsolute(FVector2D(3., 12.)));
                    Test.TestTrue(TEXT("The measured 80% stop paints a 144px fill and centers the 6x24px thumb there"),
                        FMath::IsNearlyEqual(FillGeometry.GetLocalSize().X, 144., .1) &&
                        ThumbGeometry.GetLocalSize().Equals(FVector2D(6., 24.), .1) &&
                        FMath::IsNearlyEqual(InFill.X, 144., .1));
                    ClickSlider(*Window, *Slider, 12. + 24. * OriginalScaleStop);
                    SlateTap(EKeys::Up);
                    if (!bInitiallyFixed) SlateTap(EKeys::Left);
                    SlateTap(EKeys::Escape);
                    ChangedAt = Now;
                    Phase = EPhase::Fold;
                    return false;
                }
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
        enum class EPhase { Start, Closed, Open, Move, SelectScale, Scale, ScaleFrame, Fold, Resume };
        EPhase Phase = EPhase::Start;
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Capture;
        const double Deadline;
        double NextStart = 0., ChangedAt = 0.;
        bool bSampledMotion = false;
        bool bInitiallyFixed = false;
        int32 OriginalScaleStop = 0;
        uint64 ScaleSelectionFrame = 0;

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

        static void ClickSlider(SWindow& Window, const SWidget& Slider, double X)
        {
            const auto& Geometry = Slider.GetCachedGeometry();
            const FVector2D Point = Geometry.LocalToAbsolute(FVector2D(X, Geometry.GetLocalSize().Y * .5));
            auto& Slate = FSlateApplication::Get();
            Slate.ProcessMouseButtonDownEvent(Window.GetNativeWindow(), FPointerEvent(0, Point, Point,
                {EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
            Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, Point, Point, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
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
