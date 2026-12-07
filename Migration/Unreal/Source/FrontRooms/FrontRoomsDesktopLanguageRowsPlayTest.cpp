#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsLanguageSettings.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Widgets/SWindow.h"

namespace
{
    TSharedPtr<SWidget> FindLanguageWidget(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (!Root->GetVisibility().IsVisible() || Root->GetRenderOpacity() < .01f) return nullptr;
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 I = 0; I < Children->Num(); ++I)
                if (auto Found = FindLanguageWidget(Children->GetChildAt(I), Tag)) return Found;
        return nullptr;
    }

    class FDesktopLanguageRowsRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopLanguageRowsRun(FAutomationTestBase& InTest, bool bInPad = false)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 65.), bTestPad(bInPad) {}

        ~FDesktopLanguageRowsRun() override
        {
            if (bTestPad && FSlateApplication::IsInitialized())
            {
                SlateAxis(0.f);
                SlateAxis(0.f, EKeys::Gamepad_LeftY);
                ReleasePad();
            }
            if (!bChanged || !GConfig) return;
            if (bHadLanguage) GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *OriginalConfig, GGameUserSettingsIni);
            else GConfig->RemoveKey(TEXT("FrontRooms"), TEXT("Language"), GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop LANGUAGE row proof timed out in phase %d."), int32(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport || !Window) return false;

            const auto Find = [&Window](const TCHAR* Tag) { return FindLanguageWidget(Window->GetContent(), FName(Tag)); };
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();
            const auto Row = Find(TEXT("FrontRooms.Pause.Row.Language"));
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
                    if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() || !Mode->GetRuntimeWorld()
                        || World->IsPaused() || Player->IsMoveInputIgnored() || Now < NextStart) return false;
                    if (CameraHandoffAt < 0.) CameraHandoffAt = Now;
                    if (Now - CameraHandoffAt < 2.) return false;
                    bHadLanguage = GConfig && GConfig->GetString(TEXT("FrontRooms"), TEXT("Language"), OriginalConfig, GGameUserSettingsIni);
                    Original = FrontRoomsPhoneText::Language();
                    GameplayTap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Assist;
                    return false;
                case EPhase::Assist:
                    if (!bPaused) return false;
                    if (Mode->GetPauseTabForTest() != 3)
                    {
                        Mode->StepSettingsTab(*Player, 3 - Mode->GetPauseTabForTest());
                        ChangedAt = Now;
                        return false;
                    }
                    if (!Row || Now - ChangedAt < .65) return false;
                    if (!Test.TestTrue(TEXT("The actual ASSIST language rail has an 80pt head and the authored charms"),
                        HasHeight(Row, 80.) && Find(TEXT("FrontRooms.Language.Rail.en")) && Find(TEXT("FrontRooms.Language.Rail.zh-Hant"))))
                        return true;
                    if (!Row->HasKeyboardFocus() &&
                        !FSlateApplication::Get().SetKeyboardFocus(Row, EFocusCause::Navigation)) return false;
                    if (!Capture.Ready(Test, *Viewport, TEXT("desktop-assist-language-rail"), Seed)) return false;
                    Direction = Original == TEXT("zh-Hant") ? EKeys::Left : EKeys::Right;
                    SlateTap(Direction);
                    bChanged = true;
                    SlateTap(EKeys::Enter);
                    ChangedAt = Now;
                    Phase = EPhase::Picked;
                    return false;
                case EPhase::Picked:
                {
                    if (!Row) return false;
                    Chosen = FrontRoomsPhoneText::Language();
                    if (!bTestPad)
                    {
                        const auto Flight = Find(*FString::Printf(TEXT("FrontRooms.Language.CharmFlight.%s"), *Chosen));
                        const auto Key = Find(TEXT("FrontRooms.Language.Key"));
                        const auto Charm = Find(TEXT("FrontRooms.Language.KeyCharm"));
                        bSawFlight |= Flight.IsValid();
                        FlightTilt = FMath::Max(FlightTilt, RotationDegrees(Flight));
                        KeySwing = FMath::Max(KeySwing, RotationDegrees(Key));
                        CharmSwing = FMath::Max(CharmSwing, RotationDegrees(Charm));
                    }
                    if (Now - ChangedAt < .7) return false;
                    if (!bTestPad)
                    {
                        const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
                        Test.AddInfo(FString::Printf(TEXT("Language pick live Slate: flight %d, tilt %.2f, key %.2f, charm %.2f degrees"),
                            bSawFlight, FlightTilt, KeySwing, CharmSwing));
                        if (!Test.TestTrue(TEXT("The source language pick tilts in flight, then swings the key and charm in place"),
                            bReduced ? !bSawFlight && FlightTilt == 0. && KeySwing == 0. && CharmSwing == 0.
                                     : bSawFlight && FlightTilt > 5. && FlightTilt <= 12.1
                                        && KeySwing > .6 && KeySwing <= 3.1 && CharmSwing > 2. && CharmSwing <= 9.1)) return true;
                    }
                    if (!Test.TestTrue(TEXT("A real keyboard choice changes the locale while the rail stays folded"),
                        HasHeight(Row, 80.) && Chosen != Original)) return true;
                    SlateTap(EKeys::Enter);
                    ChangedAt = Now;
                    Phase = EPhase::Grid;
                    return false;
                }
                case EPhase::Grid:
                    if (!Row || Now - ChangedAt < .7) return false;
                    if (!Test.TestTrue(TEXT("Enter on the active charm opens its full five-by-two grid in place"),
                        bPaused && HasHeight(Row, 214.) && Find(TEXT("FrontRooms.Language.Grid.en")) &&
                        Find(TEXT("FrontRooms.Language.Grid.zh-Hant")) && FrontRoomsLanguageSettings::PreviewLanguage(*Row) == Chosen))
                        return true;
                    if (!Test.TestTrue(TEXT("The open desktop language grid paints the right-column plan and actual selected transcript"),
                        Find(TEXT("FrontRooms.Language.Preview.Plan")) && Find(*FString::Printf(TEXT("FrontRooms.Language.Preview.%s"), *Chosen))))
                        return true;
                    if (bTestPad)
                    {
                        for (int32 Index = 0; Index < 10; ++Index) SlateTap(EKeys::Left);
                        if (!Test.TestEqual(TEXT("Horizontal keys establish English at the left grid edge"),
                            FrontRoomsLanguageSettings::PreviewLanguage(*Row), FString(TEXT("en")))) return true;
                        SlateAxis(.4f);
                        ChangedAt = Now;
                        Phase = EPhase::PadDeadzone;
                        return false;
                    }
                    if (!Capture.Ready(Test, *Viewport, TEXT("desktop-assist-language-grid"), Seed)) return false;
                    SlateTap(Direction == EKeys::Right ? EKeys::Left : EKeys::Right);
                    if (!Test.TestTrue(TEXT("The preview follows the highlighted language before applying it"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row) == Original && FrontRoomsPhoneText::Language() == Chosen))
                        return true;
                    ChangedAt = Now;
                    Phase = EPhase::Preview;
                    return false;
                case EPhase::Preview:
                    if (!Row || Now - ChangedAt < .3) return false;
                    if (!Test.TestTrue(TEXT("The right pane renders the preview transcript of the highlighted language"),
                        Find(*FString::Printf(TEXT("FrontRooms.Language.Preview.%s"), *Original)).IsValid())) return true;
                    SlateTap(EKeys::Enter);
                    SlateTap(EKeys::Escape);
                    ChangedAt = Now;
                    Phase = EPhase::Fold;
                    return false;
                case EPhase::Fold:
                    if (!Row || Now - ChangedAt < .45) return false;
                    Test.TestEqual(TEXT("Picking in the real grid restores the saved locale"), FrontRoomsPhoneText::Language(), Original);
                    Test.TestTrue(TEXT("The first Escape leaves the actual campaign paused"), bPaused);
                    Test.TestTrue(FString::Printf(TEXT("The language card folds to 80pt, observed %.2f"),
                        Row->GetCachedGeometry().GetLocalSize().Y), HasHeight(Row, 80.));
                    Test.TestTrue(TEXT("The folded language card has no active right-column preview"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row).IsEmpty() && !Find(TEXT("FrontRooms.Language.Preview.Plan")));
                    if (!Capture.Ready(Test, *Viewport, TEXT("desktop-assist-language-folded"), Seed)) return false;
                    GameplayTap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Resume;
                    return false;
                case EPhase::PadDeadzone:
                    if (!Row || Now - ChangedAt < .14) return false;
                    if (!Test.TestEqual(TEXT("A live stick value inside the source radial threshold does not change a language"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row), FString(TEXT("en")))) return true;
                    SlateAxis(.86f);
                    ChangedAt = Now;
                    Phase = EPhase::PadRepeat;
                    return false;
                case EPhase::PadRepeat:
                {
                    if (!Row) return false;
                    static const TCHAR* Codes[] = {TEXT("en"), TEXT("zh-Hans"), TEXT("ru"), TEXT("es")};
                    static const double Minimum[] = {0., .28, .07};
                    static const double Maximum[] = {.2, .45, .22};
                    const FString Current = FrontRoomsLanguageSettings::PreviewLanguage(*Row);
                    const double Elapsed = Now - ChangedAt;
                    if (Current == Codes[PadMoves] && Elapsed < Maximum[PadMoves]) return false;
                    if (!Test.TestEqual(TEXT("The focused Slate row sends exactly one adjacent preview at each stick repeat"),
                        Current, FString(Codes[PadMoves + 1]))) return true;
                    if (!Test.TestTrue(FString::Printf(TEXT("Native stick step %d at %.3fs obeys the immediate/.35/.12 cadence"), PadMoves + 1, Elapsed),
                        Elapsed >= Minimum[PadMoves] && Elapsed <= Maximum[PadMoves])) return true;
                    ChangedAt = Now;
                    if (++PadMoves < 3) return false;
                    SlateAxis(0.f);
                    Phase = EPhase::PadNeutral;
                    return false;
                }
                case EPhase::PadNeutral:
                    if (!Row || Now - ChangedAt < .24) return false;
                    if (!Test.TestEqual(TEXT("Returning the stick to its center stops repeat"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row), FString(TEXT("es")))) return true;
                    SlateAxis(-.86f, EKeys::Gamepad_LeftY);
                    ChangedAt = Now;
                    Phase = EPhase::PadStickY;
                    return false;
                case EPhase::PadStickY:
                    if (!Row || Now - ChangedAt < .07) return false;
                    if (!Test.TestEqual(TEXT("The left stick Y axis crosses to the corresponding language in the second row"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row), FString(TEXT("ko")))) return true;
                    SlateAxis(0.f, EKeys::Gamepad_LeftY);
                    PressPad(EKeys::Gamepad_DPad_Up);
                    ChangedAt = Now;
                    Phase = EPhase::PadUp;
                    return false;
                case EPhase::PadUp:
                    if (!Row || Now - ChangedAt < .07) return false;
                    if (!Test.TestEqual(TEXT("A native D-pad press moves five cells up in the language grid"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row), FString(TEXT("es")))) return true;
                    ReleasePad();
                    PressPad(EKeys::Gamepad_DPad_Left);
                    ChangedAt = Now;
                    Phase = EPhase::PadLeaveTab;
                    return false;
                case EPhase::PadLeaveTab:
                    if (!Row || Now - ChangedAt < .07) return false;
                    if (!Test.TestEqual(TEXT("The same D-pad enters a horizontal step without a duplicate Slate move"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row), FString(TEXT("ru")))) return true;
                    Mode->StepSettingsTab(*Player, -1);
                    ChangedAt = Now;
                    Phase = EPhase::PadOtherTab;
                    return false;
                case EPhase::PadOtherTab:
                    if (Now - ChangedAt < .7) return false;
                    if (!Test.TestEqual(TEXT("Leaving the focused grid changes the actual settings tab"), Mode->GetPauseTabForTest(), 2)) return true;
                    Mode->StepSettingsTab(*Player, 1);
                    ChangedAt = Now;
                    Phase = EPhase::PadReturnTab;
                    return false;
                case EPhase::PadReturnTab:
                    if (!Row || Mode->GetPauseTabForTest() != 3 || Now - ChangedAt < .7) return false;
                    // Windows sends repeat for a direction already held when the Assist page is rebuilt.
                    SlatePadEvent(HeldPad, true, true);
                    if (!Row->HasKeyboardFocus() &&
                        !FSlateApplication::Get().SetKeyboardFocus(Row, EFocusCause::Navigation)) return false;
                    SlateTap(PadFace(*Player, true));
                    ChangedAt = Now;
                    Phase = EPhase::PadRefocused;
                    return false;
                case EPhase::PadRefocused:
                    if (!Row || Now - ChangedAt < .62) return false;
                    if (!Test.TestTrue(TEXT("An inherited D-pad hold does not move the reopened language grid or apply a language"),
                        bPaused && HasHeight(Row, 214.) && FrontRoomsLanguageSettings::PreviewLanguage(*Row) == Chosen &&
                        FrontRoomsPhoneText::Language() == Chosen)) return true;
                    ReleasePad();
                    ChangedAt = Now;
                    Phase = EPhase::PadReleased;
                    return false;
                case EPhase::PadReleased:
                    if (!Row || Now - ChangedAt < .07) return false;
                    PressPad(Direction == EKeys::Right ? EKeys::Gamepad_DPad_Left : EKeys::Gamepad_DPad_Right);
                    ChangedAt = Now;
                    Phase = EPhase::PadPicked;
                    return false;
                case EPhase::PadPicked:
                    if (!Row || Now - ChangedAt < .07) return false;
                    ReleasePad();
                    if (!Test.TestTrue(TEXT("Release and a new physical press rearm the grid without changing the saved locale"),
                        FrontRoomsLanguageSettings::PreviewLanguage(*Row) == Original && FrontRoomsPhoneText::Language() == Chosen)) return true;
                    SlateTap(PadFace(*Player, true));
                    SlateTap(PadFace(*Player, false));
                    ChangedAt = Now;
                    Phase = EPhase::Fold;
                    return false;
                case EPhase::Resume:
                    return !bPaused && !Find(TEXT("FrontRooms.Pause.SettingsScroll")) &&
                        !Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll"));
            }
            return false;
        }

    private:
        enum class EPhase
        {
            Start, Assist, Picked, Grid, Preview, Fold, Resume, PadDeadzone, PadRepeat, PadNeutral,
            PadStickY, PadUp, PadLeaveTab, PadOtherTab, PadReturnTab, PadRefocused, PadReleased, PadPicked
        };
        EPhase Phase = EPhase::Start;
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Capture;
        const double Deadline;
        const bool bTestPad;
        int32 PadMoves = 0;
        FKey HeldPad;
        double NextStart = 0., ChangedAt = 0., CameraHandoffAt = -1.;
        FString Original, OriginalConfig, Chosen;
        FKey Direction;
        bool bHadLanguage = false, bChanged = false, bSawFlight = false;
        double FlightTilt = 0., KeySwing = 0., CharmSwing = 0.;

        static double RotationDegrees(const TSharedPtr<SWidget>& Widget)
        {
            if (!Widget || !Widget->GetRenderTransform().IsSet()) return 0.;
            const FVector2D Vector = TransformVector(Widget->GetRenderTransform().GetValue(), FVector2D(1., 0.));
            return FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Vector.Y, Vector.X)));
        }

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

        static void SlateAxis(float Value, const FKey& Axis = EKeys::Gamepad_LeftX)
        {
            FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(Axis,
                FModifierKeysState(), 0, false, 0, 0, Value));
        }

        static void SlatePadEvent(FKey Key, bool bPressed, bool bRepeat = false)
        {
            const FKeyEvent Event(Key, FModifierKeysState(), 0, bRepeat, 0, 0);
            if (bPressed) FSlateApplication::Get().ProcessKeyDownEvent(Event);
            else FSlateApplication::Get().ProcessKeyUpEvent(Event);
        }

        void PressPad(FKey Key)
        {
            HeldPad = Key;
            SlatePadEvent(HeldPad, true);
        }

        void ReleasePad()
        {
            if (HeldPad.IsValid()) SlatePadEvent(HeldPad, false);
            HeldPad = FKey();
        }

        static FKey PadFace(const APlayerController& Player, bool bConfirm)
        {
            const bool bNintendo = FrontRoomsTitleDevice(&Player, EFrontRoomsTitleInput::Gamepad) ==
                FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
            return bConfirm != bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
        }

        static void SlateTap(FKey Key)
        {
            const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
            FSlateApplication::Get().ProcessKeyDownEvent(Event);
            FSlateApplication::Get().ProcessKeyUpEvent(Event);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopLanguageRowsPlayTest, "FrontRooms.Settings.Play.DesktopLanguageRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopLanguageRowsPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Test the actual Windows desktop sheet"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FString ForcedLanguage;
    if (!TestFalse(TEXT("Test locale selection using the actual settings profile"), FParse::Value(FCommandLine::Get(), TEXT("frLanguage="), ForcedLanguage)
        || FParse::Param(FCommandLine::Get(), TEXT("frLanguage")))) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopLanguageRowsRun>(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopLanguagePadGridPlayTest, "FrontRooms.Settings.Play.DesktopLanguagePadGrid",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopLanguagePadGridPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Test the actual Windows desktop sheet"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FString ForcedLanguage;
    if (!TestFalse(TEXT("Exercise the saved locale from the actual desktop sheet"),
        FParse::Value(FCommandLine::Get(), TEXT("frLanguage="), ForcedLanguage) ||
        FParse::Param(FCommandLine::Get(), TEXT("frLanguage")))) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopLanguageRowsRun>(*this, true));
    return true;
}

#endif
