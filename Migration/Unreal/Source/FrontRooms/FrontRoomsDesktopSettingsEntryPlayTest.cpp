#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Widgets/SWindow.h"

namespace
{
    const FName MotionTestTag(TEXT("FrontRooms.DesktopSettingsEntryTest"));

    TSharedPtr<SWidget> FindSettingsWidget(const TSharedRef<SWidget>& Widget, FName Tag)
    {
        if (!Widget->GetVisibility().IsVisible()) return nullptr;
        if (Widget->GetTag() == Tag) return Widget;
        if (FChildren* Children = Widget->GetChildren())
            for (int32 Index = 0; Index < Children->Num(); ++Index)
                if (auto Found = FindSettingsWidget(Children->GetChildAt(Index), Tag)) return Found;
        return nullptr;
    }

    // The live scroll contains a vertical list of row SBoxes. The boxes carry the authored opacity and offset.
    FChildren* FindSettingsRows(const TSharedRef<SWidget>& Widget)
    {
        FChildren* Children = Widget->GetChildren();
        if (!Children) return nullptr;
        if (Widget->GetType() == FName(TEXT("SVerticalBox")) && Children->Num() >= 3 &&
            Children->GetChildAt(0)->GetType() == FName(TEXT("SBox")) &&
            Children->GetChildAt(1)->GetType() == FName(TEXT("SBox")) &&
            Children->GetChildAt(2)->GetType() == FName(TEXT("SBox")))
            return Children;
        for (int32 Index = 0; Index < Children->Num(); ++Index)
            if (auto* Rows = FindSettingsRows(Children->GetChildAt(Index))) return Rows;
        return nullptr;
    }

    class FDesktopSettingsShortcutRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopSettingsShortcutRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 120.) {}

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop Settings shortcut proof timed out in phase %d"), int32(Phase)));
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
                return FindSettingsWidget(Window->GetContent(), FName(Tag));
            };
            const auto Scroll = Find(TEXT("FrontRooms.Pause.SettingsScroll"));
            if (Phase == EPhase::Ending)
            {
                if (World == RunWorld.Get() || !Mode->IsAtTitle()) return false;
                const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                if (!Camera) return false;
                Test.TestTrue(TEXT("R from the desktop Settings starts the real title in a new campaign without the Caught Retry option"),
                    !Mode->IsCampaignPaused() && !World->IsPaused() && !World->URL.HasOption(TEXT("Retry")) &&
                    FString(World->URL.GetOption(TEXT("Seed="), TEXT(""))) == Seed);
                return true;
            }
            if (Phase == EPhase::Start)
            {
                if (Mode->IsAtTitle())
                {
                    const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                    if (Camera && Camera->CanAcceptStart() && Now > NextStart)
                    {
                        Tap(*Player, *Viewport, EKeys::SpaceBar);
                        NextStart = Now + .75;
                    }
                    return false;
                }
                const auto* Pawn = Player->GetPawn().Get();
                if (!Pawn || Player->GetViewTarget() != Pawn || World->IsPaused() || !Mode->GetRuntimeWorld()) return false;
                RunWorld = World;
                Seed = World->URL.GetOption(TEXT("Seed="), TEXT(""));
                if (!Test.TestFalse(TEXT("The desktop game starts without a Settings sheet"), Scroll.IsValid())) return true;
                Tap(*Player, *Viewport, EKeys::Escape);
                Phase = EPhase::Open;
                return false;
            }
            if (Phase == EPhase::Open || Phase == EPhase::Reopened)
            {
                if (!Scroll || Scroll->GetCachedGeometry().GetLocalSize().GetMin() <= 0.) return false;
                if (!Test.TestTrue(TEXT("Escape goes directly to actual desktop Settings and keeps the campaign paused"),
                        Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored()))
                    return true;
                if (Mode->GetPauseTabForTest() != 1)
                {
                    Mode->StepSettingsTab(*Player, 1 - Mode->GetPauseTabForTest());
                    return false;
                }
                const auto Target = Find(TEXT("FrontRooms.Pause.CameraMotion"));
                if (!Target || Target->GetCachedGeometry().GetLocalSize().GetMin() <= 0. ||
                    (!Target->HasKeyboardFocus() && !FSlateApplication::Get().SetKeyboardFocus(Target, EFocusCause::Navigation)))
                    return false;

                if (Phase == EPhase::Open)
                {
                    OpenFocus = Target;
                    SlateTap(EKeys::O);
                    Phase = EPhase::IgnoredO;
                }
                else
                {
                    SlateTap(EKeys::R);
                    Phase = EPhase::Ending;
                }
                return false;
            }
            if (Phase == EPhase::IgnoredO)
            {
                const auto Focus = OpenFocus.Pin();
                const bool bSheetStaysOpen = Test.TestTrue(TEXT("O leaves desktop Settings open on the same tab"),
                    Scroll && Mode->GetPauseTabForTest() == 1);
                const bool bWorldStaysPaused = Test.TestTrue(TEXT("O leaves the world frozen"),
                    Mode->IsCampaignPaused() && World->IsPaused());
                const bool bFocusStaysOnRow = Test.TestTrue(TEXT("O does not move focus from the active Settings row"),
                    Focus && Focus->HasKeyboardFocus());
                if (!bSheetStaysOpen || !bWorldStaysPaused || !bFocusStaysOnRow) return true;
                Tap(*Player, *Viewport, EKeys::Escape);
                Phase = EPhase::Resumed;
                return false;
            }
            if (Mode->IsCampaignPaused() || World->IsPaused() || Scroll || Player->IsMoveInputIgnored()) return false;
            Tap(*Player, *Viewport, EKeys::Escape);
            Phase = EPhase::Reopened;
            return false;
        }

    private:
        static void Tap(APlayerController& Player, const UGameViewportClient& Viewport, FKey Key)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            for (const auto Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        static void SlateTap(FKey Key)
        {
            auto& Slate = FSlateApplication::Get();
            const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
            Slate.ProcessKeyDownEvent(Event);
            Slate.ProcessKeyUpEvent(Event);
        }

        enum class EPhase { Start, Open, IgnoredO, Resumed, Reopened, Ending };
        FAutomationTestBase& Test;
        const double Deadline;
        double NextStart = 0.;
        EPhase Phase = EPhase::Start;
        TWeakObjectPtr<UWorld> RunWorld;
        TWeakPtr<SWidget> OpenFocus;
        FString Seed;
    };

    class FFrontRoomsDesktopSettingsEntryRun final : public IAutomationLatentCommand
    {
    public:
        FFrontRoomsDesktopSettingsEntryRun(FAutomationTestBase& InTest, IConsoleVariable& Motion, bool bInCheckReopen = false)
            : Test(InTest), CameraMotion(Motion), bCheckReopen(bInCheckReopen),
              bDisableCameraMotion(FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestSettingsReducedMotion"))),
              bReduced(bDisableCameraMotion || FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPreviewOSReduceMotion"))),
              Deadline(FPlatformTime::Seconds() + 120.)
        {
        }

        ~FFrontRoomsDesktopSettingsEntryRun() override
        {
            if (bSetMotion) CameraMotion.Unset(ECVF_SetByTemp, MotionTestTag);
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now >= Deadline)
            {
                if (MovementPlayer.IsValid()) MovementPlayer->FlushPressedKeys();
                Test.AddError(FString::Printf(TEXT("Desktop settings test timed out in phase %d after %d row samples"),
                    int32(Phase), Samples));
                return true;
            }
            const auto* Engine = GEngine;
            auto* Viewport = Engine ? Engine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            if (!Player || !Mode || !Viewport || !Viewport->Viewport) return false;

            if (Phase == EPhase::Start)
            {
                if (Mode->IsAtTitle())
                {
                    const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                    if (Camera && Camera->CanAcceptStart() && Now >= NextSpace)
                    {
                        Tap(*Player, *Viewport, EKeys::SpaceBar);
                        NextSpace = Now + .75;
                    }
                    return false;
                }
                const APawn* Pawn = Player->GetPawn();
                if (!Pawn || Player->GetViewTarget() != Pawn || Player->IsMoveInputIgnored() ||
                    World->IsPaused() || !Mode->GetRuntimeWorld())
                    return false;
                // Allow a few ordinary gameplay frames before opening the menu.
                if (PossessedAt < 0.) PossessedAt = Now;
                if (Now - PossessedAt < .4) return false;
                if (!Test.TestEqual(TEXT("The fresh campaign opens its Graphics settings tab"), Mode->GetPauseTabForTest(), 0))
                    return true;
                // Keep the camera on for the OS preference case so it exercises that input independently.
                const float RequestedMotion = bDisableCameraMotion ? 0.f : 1.f;
                if (CameraMotion.GetFloat() != RequestedMotion)
                {
                    CameraMotion.Set(RequestedMotion, ECVF_SetByTemp, MotionTestTag);
                    bSetMotion = true;
                }
                if (!Test.TestEqual(TEXT("The requested Camera Motion mode is active"), CameraMotion.GetFloat(), RequestedMotion))
                    return true;
                if (!Test.TestEqual(TEXT("The live settings uses the requested reduced motion mode"),
                    FrontRoomsTouchDisplay::PrefersReducedMotion(), bReduced))
                    return true;
                EscapeAt = Now;
                Tap(*Player, *Viewport, EKeys::Escape);
                Phase = EPhase::Entry;
                return false;
            }

            const auto Window = Viewport->GetWindow();
            const auto Find = [&Window](const TCHAR* Tag)
            {
                return Window ? FindSettingsWidget(Window->GetContent(), FName(Tag)) : nullptr;
            };
            const auto Scroll = Find(TEXT("FrontRooms.Pause.SettingsScroll"));
            if (bCheckReopen && Phase != EPhase::Entry)
            {
                const FSheet Sheet{
                    Find(TEXT("FrontRooms.Pause.Glass.Veil")),
                    Find(TEXT("FrontRooms.Pause.Glass.Frost")),
                    Find(TEXT("FrontRooms.Pause.Frame.Tabs")),
                    Find(TEXT("FrontRooms.Pause.Frame.Footer")),
                    Scroll,
                    Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll"))};
                return CheckLifecycle(*Player, *Viewport, *World, *Mode, Sheet, Now);
            }
            if (Phase == EPhase::Close)
            {
                if (!Mode->IsCampaignPaused() && !World->IsPaused() && !Scroll) return true;
                if (Now - CloseAt < 5.) return false;
                Test.AddError(TEXT("Escape did not close the same live settings sheet and resume gameplay"));
                return true;
            }

            if (!Mode->IsCampaignPaused() || !World->IsPaused() || !Scroll)
            {
                if (Now - EscapeAt < 5.) return false;
                Test.AddError(TEXT("Escape did not pause the campaign and show the tagged live settings scroll"));
                return true;
            }
            if (SettingsAt < 0.) SettingsAt = Now;
            const bool bArranged = Scroll->GetCachedGeometry().GetLocalSize().X > 0.;
            FChildren* Rows = FindSettingsRows(Scroll.ToSharedRef());
            if (Rows && bArranged && LastSampleFrame != GFrameCounter)
            {
                LastSampleFrame = GFrameCounter;
                Sample(*Rows, Now, Scroll->GetCachedGeometry().GetLocalSize().X);
            }

            if (Now - SettingsAt < .35) return false;
            Test.TestTrue(TEXT("Escape yielded actual arranged rows in the paused game viewport"), Samples >= 2);
            Test.TestTrue(TEXT("The leading heading and first control enter together"), bHeaderInStep);
            Test.TestTrue(TEXT("The first rows settle at full opacity and zero offset"), bSettled);
            if (bReduced)
            {
                Test.TestTrue(TEXT("Reduced motion samples a partial fade on the live settings rows"), bPartial);
                Test.TestTrue(TEXT("Reduced motion keeps all sampled rows aligned and simultaneous"), bReducedAligned);
            }
            else
            {
                Test.TestTrue(TEXT("A real settings row slides from the right while partially visible"), bPartial);
                Test.TestTrue(TEXT("A later row starts behind the first heading and control"), bStaggered);
            }
            if (!bPartial)
                Test.AddInfo(TEXT("The frame trace distinguishes a fully visible first sample from a frame hitch that skips the partial fade."));
            if (bCheckReopen)
            {
                const auto Veil = Find(TEXT("FrontRooms.Pause.Glass.Veil"));
                const auto Tabs = Find(TEXT("FrontRooms.Pause.Frame.Tabs"));
                OriginalVeil = Veil;
                OriginalScroll = Scroll;
                OpenVeil = Veil ? Veil->GetRenderOpacity() : 0.f;
                const auto Frost = Find(TEXT("FrontRooms.Pause.Glass.Frost"));
                bHadFrost = Frost && Frost->GetRenderOpacity() > .99f;
                if (bHadFrost) OriginalFrost = Frost;
                const bool bRecoveredLayout = Test.TestTrue(TEXT("The opened sheet has a settled veil, tab frame, and footer"),
                    OpenVeil >= .85f && Tabs && Tabs->GetRenderOpacity() >= .999f && Find(TEXT("FrontRooms.Pause.Frame.Footer")));
                Phase = bRecoveredLayout ? EPhase::Dismiss : EPhase::Close;
            }
            else Phase = EPhase::Close;
            CloseAt = Now;
            Tap(*Player, *Viewport, EKeys::Escape);
            return false;
        }

    private:
        struct FSheet
        {
            TSharedPtr<SWidget> Veil, Frost, Tabs, Footer, Scroll, LeavingRows;

            bool IsGone() const { return !Veil && !Frost && !Tabs && !Footer && !Scroll && !LeavingRows; }
        };

        static bool AncestorBlocksPointer(const SWidget& Child)
        {
            for (auto W = Child.GetParentWidget(); W; W = W->GetParentWidget())
                if (!W->GetVisibility().AreChildrenHitTestVisible()) return true;
            return false;
        }

        bool CheckLifecycle(APlayerController& Player, const UGameViewportClient& Viewport, const UWorld& World,
            const AFrontRoomsCampaignMode& Mode, const FSheet& Sheet, double Now)
        {
            const bool bPaused = Mode.IsCampaignPaused() || World.IsPaused();
            if (Phase == EPhase::Close)
            {
                if (!bPaused && Sheet.IsGone())
                {
                    Test.TestTrue(TEXT("The final Escape restores gameplay input and hides the cursor"),
                        !Player.IsMoveInputIgnored() && !Player.IsLookInputIgnored() && !Player.bShowMouseCursor);
                    return true;
                }
                if (Now - CloseAt < 5.) return false;
                Test.AddError(TEXT("The final close must remove the glass, chrome, and both settings lists after resuming"));
                return true;
            }

            if (Phase == EPhase::Dismiss)
            {
                if (bPaused)
                {
                    if (Now - CloseAt < 5.) return false;
                    Test.AddError(TEXT("The first Escape did not resume gameplay while settings lifted"));
                    return true;
                }

                const float VeilFraction = Sheet.Veil ? Sheet.Veil->GetRenderOpacity() / OpenVeil : 0.f;
                if (!bCheckedRestoredInput)
                {
                    bCheckedRestoredInput = true;
                    Test.TestTrue(TEXT("The outgoing settings layer stays visible without intercepting input"),
                        Sheet.Veil && VeilFraction > 0.f && AncestorBlocksPointer(*Sheet.Veil));
                    Test.TestTrue(TEXT("The game regains movement and look with the glass still on screen"),
                        !Player.IsMoveInputIgnored() && !Player.IsLookInputIgnored() && !Player.bShowMouseCursor);
                    if (VeilFraction >= .35f)
                    {
                        MovementPlayer = &Player;
                        WalkFrame = GFrameCounter;
                        Key(Player, Viewport, EKeys::W, IE_Pressed);
                        return false;
                    }
                }

                if (MovementPlayer.IsValid())
                {
                    if (GFrameCounter == WalkFrame) return false;
                    const auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
                    bSawGameInput |= Pawn && Pawn->GetPlayerMoveIntent().X > .05;
                    if (bSawGameInput || GFrameCounter - WalkFrame >= 3)
                    {
                        Key(Player, Viewport, EKeys::W, IE_Released);
                        MovementPlayer.Reset();
                    }
                }

                if (VeilFraction >= .35f && (VeilFraction >= .97f || MovementPlayer.IsValid())) return false;
                if (MovementPlayer.IsValid())
                {
                    Key(Player, Viewport, EKeys::W, IE_Released);
                    MovementPlayer.Reset();
                }
                Test.TestTrue(TEXT("A real gameplay W press reaches the player while settings lift"), bSawGameInput);

                const float TabsAlpha = Sheet.Tabs ? Sheet.Tabs->GetRenderOpacity() : 0.f;
                Test.AddInfo(FString::Printf(TEXT("Desktop settings close has glass fraction %.3f and tab opacity %.3f at %.1f ms"),
                    VeilFraction, TabsAlpha, (Now - CloseAt) * 1000.));
                if (!Test.TestTrue(TEXT("The sampled close still has partial dampened glass and fading chrome"),
                    VeilFraction >= .35f && VeilFraction < .97f && TabsAlpha < .999f && Sheet.Veil &&
                    AncestorBlocksPointer(*Sheet.Veil)))
                {
                    Phase = EPhase::Close;
                    return false;
                }
                ReopenAt = Now;
                Tap(Player, Viewport, EKeys::Escape);
                Phase = EPhase::Reopen;
                return false;
            }

            if (!bPaused || !Sheet.Veil || !Sheet.Scroll)
            {
                if (Now - ReopenAt < 5.) return false;
                Test.AddError(TEXT("Escape did not reopen the live settings sheet while its glass was lifting"));
                if (bPaused) Tap(Player, Viewport, EKeys::Escape);
                CloseAt = Now;
                Phase = EPhase::Close;
                return false;
            }
            if (!bCheckedReopen)
            {
                bCheckedReopen = true;
                Test.TestTrue(TEXT("Reopening pauses the game and restores hit testing to fresh settings rows"),
                    Mode.IsCampaignPaused() && World.IsPaused() && Player.IsMoveInputIgnored() &&
                    Player.IsLookInputIgnored() && !AncestorBlocksPointer(*Sheet.Scroll) && Sheet.Scroll != OriginalScroll.Pin());
                Test.TestTrue(TEXT("Reopening keeps the same dampened backdrop at an intermediate opacity"),
                    Sheet.Veil == OriginalVeil.Pin() && Sheet.Veil->GetRenderOpacity() > OpenVeil * .15f &&
                    Sheet.Veil->GetRenderOpacity() < OpenVeil * .99f);
                if (bHadFrost)
                    Test.TestTrue(TEXT("Reopening keeps the visible frozen scene image"),
                        Sheet.Frost && Sheet.Frost == OriginalFrost.Pin() && Sheet.Frost->GetRenderOpacity() > 0.f);
            }

            if (Now - ReopenAt < .38) return false;
            FChildren* Rows = FindSettingsRows(Sheet.Scroll.ToSharedRef());
            Test.TestTrue(TEXT("The retained sheet returns to rest after reopening"),
                Sheet.Veil == OriginalVeil.Pin() && FMath::IsNearlyEqual(Sheet.Veil->GetRenderOpacity(), OpenVeil, .001f) &&
                Sheet.Tabs && Sheet.Tabs->GetRenderOpacity() >= .999f && Rows &&
                Rows->GetChildAt(0)->GetRenderOpacity() >= .999f && !Sheet.LeavingRows);
            CloseAt = Now;
            Tap(Player, Viewport, EKeys::Escape);
            Phase = EPhase::Close;
            return false;
        }
        static void Key(APlayerController& Player, const UGameViewportClient& Viewport, const FKey& Input, EInputEvent Event)
        {
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Input, Event, FPlatformTime::Cycles64()));
        }

        static void Tap(APlayerController& Player, const UGameViewportClient& Viewport, const FKey& Input)
        {
            Key(Player, Viewport, Input, IE_Pressed);
            Key(Player, Viewport, Input, IE_Released);
        }

        void Sample(FChildren& Rows, double Now, double Width)
        {
            float Alpha[3];
            double X[3];
            bool bAllSettled = true;
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const auto Row = Rows.GetChildAt(Index);
                const auto& Transform = Row->GetRenderTransform();
                Alpha[Index] = Row->GetRenderOpacity();
                X[Index] = Transform.IsSet() ? Transform.GetValue().GetTranslation().X : 0.;
                bool bAligned = FMath::Abs(X[Index]) <= .001;
                bAllSettled &= Alpha[Index] >= .999f && bAligned;
                const bool bMidAlpha = Alpha[Index] > .002f && Alpha[Index] < .998f;
                bPartial |= bMidAlpha && (bReduced ? bAligned : X[Index] > .001);
                bReducedAligned &= bAligned && FMath::IsNearlyEqual(Alpha[0], Alpha[Index], .001f);
            }
            bHeaderInStep &= FMath::IsNearlyEqual(Alpha[0], Alpha[1], .001f) && FMath::IsNearlyEqual(X[0], X[1], .001);
            bStaggered |= Alpha[0] > Alpha[2] + .001f;
            bSettled = bAllSettled;
            ++Samples;
            if (Samples <= 24 || (!bLoggedSettled && bSettled))
                Test.AddInfo(FString::Printf(TEXT("Settings %s frame %llu, Esc %.1f ms, visible %.1f ms, width %.1f, rows (opacity x) %.4f %.3f / %.4f %.3f / %.4f %.3f"),
                    bReduced ? TEXT("reduced") : TEXT("normal"), static_cast<unsigned long long>(LastSampleFrame),
                    (Now - EscapeAt) * 1000., (Now - SettingsAt) * 1000., Width,
                    Alpha[0], X[0], Alpha[1], X[1], Alpha[2], X[2]));
            bLoggedSettled |= bSettled;
        }

        enum class EPhase { Start, Entry, Dismiss, Reopen, Close };
        FAutomationTestBase& Test;
        IConsoleVariable& CameraMotion;
        const bool bCheckReopen, bDisableCameraMotion, bReduced;
        const double Deadline;
        EPhase Phase = EPhase::Start;
        double NextSpace = 0., PossessedAt = -1., EscapeAt = -1., SettingsAt = -1., CloseAt = -1.;
        uint64 LastSampleFrame = MAX_uint64;
        int32 Samples = 0;
        bool bSetMotion = false, bPartial = false, bStaggered = false, bSettled = false;
        bool bHeaderInStep = true, bReducedAligned = true, bLoggedSettled = false;
        TWeakPtr<SWidget> OriginalVeil, OriginalScroll, OriginalFrost;
        TWeakObjectPtr<APlayerController> MovementPlayer;
        double ReopenAt = -1.;
        uint64 WalkFrame = 0;
        float OpenVeil = 0.f;
        bool bHadFrost = false, bCheckedRestoredInput = false, bSawGameInput = false, bCheckedReopen = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopSettingsEntryTest, "FrontRooms.Settings.Play.DesktopOpen",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopSettingsEntryTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("This test uses the desktop settings presentation"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("Camera Motion preference"), Motion)) return false;
    if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestDesktopSettingsShortcuts")))
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopSettingsShortcutRun>(*this));
    else
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsDesktopSettingsEntryRun>(*this, *Motion));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopSettingsCloseReopenTest, "FrontRooms.Settings.Play.DesktopCloseReopen",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopSettingsCloseReopenTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("This test uses the desktop settings presentation"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("Camera Motion preference"), Motion)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsDesktopSettingsEntryRun>(*this, *Motion, true));
    return true;
}

#endif
