#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsSettingsTestDriver.h"

#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsFmodRuntime.h"
#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsSoundSettings.h"
#include "FrontRoomsTouchDisplay.h"

#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/IInputInterface.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

namespace FrontRoomsDesktopInputTest
{
    using namespace FrontRoomsSettingsTest;
    using FrontRoomsLookPreferences::EChoice;

    class FLeaveTheWindow final : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;

        ~FLeaveTheWindow() override
        {
            Follow->Set(Before);
            Activate(true);
        }

    private:
        bool Run(const FGame& Game) override
        {
            const bool bPaused = Game.Mode->IsCampaignPaused() && Game.World->IsPaused();
            switch (Stage)
            {
                case 0:
                    Follow->Set(0);
                    Activate(false);
                    Next();
                    return false;
                case 1:
                    if (!Settled()) return false;
                    Test.TestFalse(TEXT("With the rule off, another program in front changes nothing"), bPaused);
                    Test.TestFalse(TEXT("With the rule off, the sound goes on"), Silenced());
                    Follow->Set(1);
                    Next();
                    return false;
                case 2:
                    if (!Settled()) return false;
                    Test.TestTrue(TEXT("Leaving the window opens the pause menu"),
                        bPaused && Game.Player->IsMoveInputIgnored() && Game.Widget(TEXT("FrontRooms.Pause.SettingsScroll")).IsValid());
                    if (const auto Sound = FrontRoomsFmodRuntime::ReadEngineForTest(); Sound.bReady)
                    {
                        Test.TestTrue(TEXT("Leaving the window stops every sound"), Silenced());
                        const bool bTaken = FrontRoomsAudioBridge::EmitAt(Game.World, TEXT("event:/Mechanism/Door/StreamOpen"),
                            Game.Player->GetPawn()->GetActorLocation());
                        Test.TestTrue(TEXT("A door that opens meanwhile is not kept to sound later"),
                            bTaken && FrontRoomsFmodRuntime::ReadEngineForTest().Voices == Sound.Voices);
                    }
                    else Test.AddInfo(TEXT("The sound engine does not run in this process, so its silence is not checked."));
                    Test.TestTrue(TEXT("Another program's controller does not reach this one"),
                        IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.RequireFocusForGamepadInput"))->GetBool());
                    // After a minimised window the game's viewport has the keys and the mouse again, below the open sheet.
                    FSlateApplication::Get().SetAllUserFocusToGameViewport();
                    Game.Viewport->Viewport->CaptureMouse(true);
                    Activate(true);
                    Next();
                    return false;
                case 3:
                    if (!Settled()) return false;
                    Test.TestTrue(TEXT("Coming back leaves the pause menu open"), bPaused);
                    Test.TestFalse(TEXT("Coming back gives the sound engine its voice again"), Silenced());
                    Test.TestTrue(TEXT("Coming back puts a row of the menu in hand"), Game.RowInHand().IsValid());
                    Test.TestFalse(TEXT("Coming back leaves the mouse to the menu"), Game.Viewport->Viewport->HasMouseCapture());
                    Game.Press(EKeys::Escape);
                    Next();
                    return false;
                case 4:
                    if (!Game.IsWalking()) return false;
                    // A close-up holds the world with its own pause; the menu must not open on top of it.
                    Game.Player->SetPause(true);
                    Activate(false);
                    Next();
                    return false;
                case 5:
                    if (!Settled()) return false;
                    Test.TestTrue(TEXT("A world that something else already holds stays as it is"),
                        Game.World->IsPaused() && !Game.Mode->IsCampaignPaused());
                    Activate(true);
                    Game.Player->SetPause(false);
                    return true;
            }
            return true;
        }

        static void Activate(bool bActive) { FSlateApplication::Get().OnApplicationActivationChanged(bActive); }
        static bool Silenced() { return FrontRoomsFmodRuntime::ReadEngineForTest().bSilenced; }

        IConsoleVariable* Follow = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Window.PauseWhenAway"));
        const int32 Before = Follow->GetInt();
    };

    class FRumbleThePad final : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;

        ~FRumbleThePad() override
        {
            KeepRumble.Restore();
            KeepStrength.Restore();
            FrontRoomsLookPreferences::Load();
            Follow->Set(Before);
            FSlateApplication::Get().OnApplicationActivationChanged(true);
        }

    private:
        using FMoment = FrontRoomsMobileHaptics::FMoment;

        /** Plays one moment and reads the motors in the next frames. */
        bool Feel(const FGame& Game, FMoment Moment)
        {
            if (!bPlayed)
            {
                Heavy = Light = 0.f;
                bPlayed = true;
                FrontRoomsMobileHaptics::Play(Game.World, Moment);
                return false;
            }
            Heavy = FMath::Max(Heavy, Game.Player->ForceFeedbackValues.LeftLarge);
            Light = FMath::Max(Light, Game.Player->ForceFeedbackValues.RightSmall);
            if (!Settled(20)) return false;
            bPlayed = false;
            return true;
        }

        bool Run(const FGame& Game) override
        {
            using namespace FrontRoomsLookPreferences;
            switch (Stage)
            {
                case 0:
                    if (!bPlayed)
                    {
                        if (!Test.TestTrue(TEXT("A test controller connects"), Pad.Connect(*Game.Player))) return true;
                        TestPad::TakeKeyboard();
                        Pad.Take(.05f);
                    }
                    if (!Feel(Game, FMoment::GlassShatter)) return false;
                    Test.TestTrue(TEXT("A controller whose stick flickers on the desk stays still while the keyboard plays"), Heavy == 0.f && Light == 0.f);
                    Next();
                    return false;
                case 1:
                    Pad.Take();
                    if (!Feel(Game, FMoment::GlassShatter)) return false;
                    Test.TestTrue(FString::Printf(TEXT("Breaking glass runs the original's motors (%.2f, %.2f)"), Heavy, Light),
                        FMath::IsNearlyEqual(Heavy, .75f, .001f) && FMath::IsNearlyEqual(Light, .85f, .001f));
                    Test.TestTrue(TEXT("The motors stop after the pulse"), Game.Player->ForceFeedbackValues.LeftLarge == 0.f);
                    Next();
                    return false;
                case 2:
                    // Being caught holds the world first and rumbles then.
                    if (!Game.World->IsPaused()) Game.Player->SetPause(true);
                    Pad.Take();
                    if (!Feel(Game, FMoment::Caught)) return false;
                    Test.TestTrue(FString::Printf(TEXT("Being caught rumbles while the world is held (%.2f)"), Heavy), FMath::IsNearlyEqual(Heavy, .75f, .001f));
                    Game.Player->SetPause(false);
                    Next();
                    return false;
                case 3:
                    // The rest of the last pattern, up to .65 s, must be over before the next case counts.
                    if (!Settled(60)) return false;
                    Save(EChoice::PadRumbleStrength, 50);
                    Next();
                    return false;
                case 4:
                    Pad.Take();
                    if (!Feel(Game, FMoment::GlassShatter)) return false;
                    Test.TestTrue(FString::Printf(TEXT("Half the strength is half the motor speed (%.3f, %.3f)"), Heavy, Light),
                        FMath::IsNearlyEqual(Heavy, .375f, .001f) && FMath::IsNearlyEqual(Light, .425f, .001f));
                    Save(EChoice::PadRumble, 0);
                    Next();
                    return false;
                case 5:
                    Pad.Take();
                    if (!Feel(Game, FMoment::GlassShatter)) return false;
                    Test.TestTrue(TEXT("The row switched off keeps the controller still"), Heavy == 0.f && Light == 0.f);
                    Save(EChoice::PadRumble, 1);
                    Follow->Set(1);
                    Next();
                    return false;
                case 6:
                    Pad.Take();
                    FrontRoomsMobileHaptics::Play(Game.World, FMoment::GlassShatter);
                    FSlateApplication::Get().OnApplicationActivationChanged(false);
                    Next();
                    return false;
                case 7:
                    if (!Settled(2)) return false;
                    Test.TestTrue(TEXT("Leaving the window stops the motors at once"), Game.Player->ForceFeedbackValues.LeftLarge == 0.f);
                    FSlateApplication::Get().OnApplicationActivationChanged(true);
                    return true;
            }
            return true;
        }

        using TestPad = FrontRoomsSettingsTest::FPad;
        TestPad Pad;
        FKeepInt KeepRumble{TEXT("FrontRooms.Controls"), TEXT("PadRumble")};
        FKeepInt KeepStrength{TEXT("FrontRooms.Controls"), TEXT("PadRumbleStrength")};
        IConsoleVariable* Follow = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Window.PauseWhenAway"));
        const int32 Before = Follow->GetInt();
        float Heavy = 0.f, Light = 0.f;
        bool bPlayed = false;
    };

    /** Drives rows of the open sheet with the keyboard and checks each choice in memory, on the disk and after a reload. */
    class FTurnTheRows : public FCampaignStages
    {
    public:
        struct FRow
        {
            const TCHAR* Tag;
            const TCHAR* Section;
            const TCHAR* Key;
            /** Keys pressed on the row after its default was restored, and the value they must save. */
            TArray<FKey> Keys;
            int32 Want;
            int32 Default;
        };

        FTurnTheRows(FAutomationTestBase& InTest, int32 InTab, TArray<FRow> InRows)
            : FCampaignStages(InTest), Tab(InTab), Rows(MoveTemp(InRows))
        {
            for (const FRow& Row : Rows) Keep.Add(MakeUnique<FKeepInt>(Row.Section, Row.Key));
        }

    protected:
        virtual void Before(const FGame&) {}
        virtual int32 InMemory(int32 Row) const = 0;
        virtual void ReadAgain() const = 0;
        /** Checks the effect in the running game after the sheet has closed. True ends the test. */
        virtual bool After(const FGame&) { return true; }

        bool Run(const FGame& Game) final
        {
            switch (Stage)
            {
                case 0:
                    Before(Game);
                    Game.Press(EKeys::Escape);
                    Next();
                    return false;
                case 1:
                    if (!Game.Mode->IsCampaignPaused() || !Settled(40)) return false;
                    if (Game.Mode->GetPauseTabForTest() != Tab)
                    {
                        Game.Mode->StepSettingsTab(*Game.Player, 1);
                        return false;
                    }
                    Next();
                    return false;
                case 2:
                {
                    if (!Settled(40)) return false;
                    for (int32 Index = 0; Index < Rows.Num(); ++Index)
                    {
                        const FRow& Row = Rows[Index];
                        const auto Widget = Game.Row(Row.Tag);
                        if (!Test.TestTrue(FString::Printf(TEXT("%s is on the page"), Row.Key), Widget.IsValid())) continue;
                        FSlateApplication::Get().SetKeyboardFocus(Widget, EFocusCause::Navigation);
                        PressInSheet(EKeys::BackSpace);
                        Test.TestEqual(FString::Printf(TEXT("%s returns to its default"), Row.Key), InMemory(Index), Row.Default);
                        for (const FKey& Key : Row.Keys) PressInSheet(Key);
                        Test.TestEqual(FString::Printf(TEXT("%s takes the new value"), Row.Key), InMemory(Index), Row.Want);
                        const auto Saved = SavedInt(Row.Section, Row.Key);
                        Test.TestTrue(FString::Printf(TEXT("%s is in the settings file on the disk (%s, wanted %d)"), Row.Key,
                            Saved ? *LexToString(*Saved) : TEXT("missing"), Row.Want), Saved && *Saved == Row.Want);
                    }
                    // The same calls as at the start of the game, from the file.
                    GEngine->GetGameUserSettings()->LoadSettings(true);
                    ReadAgain();
                    for (int32 Index = 0; Index < Rows.Num(); ++Index)
                        Test.TestEqual(FString::Printf(TEXT("%s is read back after a restart"), Rows[Index].Key), InMemory(Index), Rows[Index].Want);
                    PressInSheet(EKeys::Escape);
                    Next();
                    return false;
                }
                case 3:
                    if (!Settled(20)) return false;
                    if (Game.Mode->IsCampaignPaused())
                    {
                        Game.Press(EKeys::Escape);
                        return false;
                    }
                    if (!Game.IsWalking()) return false;
                    Next();
                    return false;
                default:
                    return After(Game);
            }
        }

        /** Puts the saved values back; the one who calls it reads them again. */
        void Restore() { Keep.Empty(); }

    private:
        const int32 Tab;
        const TArray<FRow> Rows;
        TArray<TUniquePtr<FKeepInt>> Keep;
    };

    class FLookRows final : public FTurnTheRows
    {
    public:
        explicit FLookRows(FAutomationTestBase& InTest) : FTurnTheRows(InTest, 2, {
            {TEXT("FrontRooms.Pause.MouseSensitivity"), Section, TEXT("MouseSensitivity"), {EKeys::Left, EKeys::Left}, 50, 100},
            {TEXT("FrontRooms.Pause.InvertMouse"), Section, TEXT("InvertMouse"), {EKeys::Right}, 1, 0},
            {TEXT("FrontRooms.Pause.PadLookSpeed"), Section, TEXT("PadLookSpeed"), {EKeys::Right, EKeys::Right}, 150, 100},
            {TEXT("FrontRooms.Pause.InvertPad"), Section, TEXT("InvertPad"), {EKeys::Right}, 1, 0},
            {TEXT("FrontRooms.Pause.PadResponse"), Section, TEXT("PadResponse"), {EKeys::Left}, 0, 1},
            {TEXT("FrontRooms.Pause.PadDeadZone"), Section, TEXT("PadDeadZone"), {EKeys::Right}, 16, 12},
            {TEXT("FrontRooms.Pause.VerticalLook"), Section, TEXT("VerticalLook"), {EKeys::Left, EKeys::Left}, 50, 100},
            {TEXT("FrontRooms.Pause.PadRumble"), Section, TEXT("PadRumble"), {EKeys::Left}, 0, 1},
            {TEXT("FrontRooms.Pause.PadRumbleStrength"), Section, TEXT("PadRumbleStrength"), {EKeys::Left}, 75, 100}
        }) {}

        ~FLookRows() override
        {
            Restore();
            FrontRoomsLookPreferences::Load();
        }

    private:
        static constexpr const TCHAR* Section = TEXT("FrontRooms.Controls");

        int32 InMemory(int32 Row) const override { return FrontRoomsLookPreferences::Get(static_cast<EChoice>(Row)); }
        void ReadAgain() const override { FrontRoomsLookPreferences::Load(); }

        bool After(const FGame& Game) override
        {
            // The mouse at half speed, upside down, and up and down half as fast again.
            switch (Stage)
            {
                case 4:
                    Game.Player->SetControlRotation(FRotator(0., Game.Player->GetControlRotation().Yaw, 0.));
                    From = Game.Player->GetControlRotation();
                    Move(Game, 200.f, 200.f);
                    Next();
                    return false;
                case 5:
                    if (!Settled(4)) return false;
                    Turned = (Game.Player->GetControlRotation() - From).GetNormalized();
                    FrontRoomsLookPreferences::Save(EChoice::MouseSensitivity, 100);
                    FrontRoomsLookPreferences::Save(EChoice::InvertMouse, 0);
                    FrontRoomsLookPreferences::Save(EChoice::VerticalLook, 100);
                    Cast<AFrontRoomsProceduralPreviewCharacter>(Game.Player->GetPawn())->ApplyControlPreferences(1.f, false, false);
                    Game.Player->SetControlRotation(FRotator(0., Game.Player->GetControlRotation().Yaw, 0.));
                    From = Game.Player->GetControlRotation();
                    Move(Game, 200.f, 200.f);
                    Next();
                    return false;
                default:
                {
                    if (!Settled(4)) return false;
                    const FRotator Full = (Game.Player->GetControlRotation() - From).GetNormalized();
                    Test.AddInfo(FString::Printf(TEXT("200 counts turn %.2f by %.2f degrees at 100%%, %.2f by %.2f as set."),
                        Full.Yaw, Full.Pitch, Turned.Yaw, Turned.Pitch));
                    Test.TestTrue(TEXT("The mouse turns the view"), Full.Yaw > 5. && FMath::Abs(Full.Pitch) > 5.);
                    Test.TestTrue(TEXT("Half the sensitivity is half the turn"), FMath::IsNearlyEqual(Turned.Yaw, Full.Yaw * .5, .05));
                    Test.TestTrue(TEXT("INVERT MOUSE and VERTICAL LOOK act on up and down alone"),
                        FMath::IsNearlyEqual(Turned.Pitch, Full.Pitch * -.25, .05));
                    return true;
                }
            }
        }

        static void Move(const FGame& Game, float X, float Y)
        {
            for (const auto& [Key, Counts] : {TPair<FKey, float>(EKeys::MouseX, X), TPair<FKey, float>(EKeys::MouseY, Y)})
                Game.Player->InputKey(FInputKeyEventArgs(Game.Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Counts,
                    float(FApp::GetDeltaTime()), 1, FPlatformTime::Cycles64()));
        }

        FRotator From = FRotator::ZeroRotator;
        FRotator Turned = FRotator::ZeroRotator;
    };

    class FSoundRows final : public FTurnTheRows
    {
    public:
        explicit FSoundRows(FAutomationTestBase& InTest) : FTurnTheRows(InTest, 1, {
            {TEXT("FrontRooms.Pause.Volume.Master"), Section, TEXT("Master"), {EKeys::Left, EKeys::Left}, 80, 100},
            {TEXT("FrontRooms.Pause.Volume.Effects"), Section, TEXT("Effects"), {EKeys::Left, EKeys::Left, EKeys::Left}, 70, 100},
            {TEXT("FrontRooms.Pause.Volume.Ambience"), Section, TEXT("Ambience"), {EKeys::Left, EKeys::Left, EKeys::Left, EKeys::Left, EKeys::Left}, 50, 100}
        }) {}

        ~FSoundRows() override
        {
            Restore();
            FrontRoomsSoundSettings::Load();
        }

    private:
        static constexpr const TCHAR* Section = TEXT("FrontRooms.Sound");

        int32 InMemory(int32 Row) const override
        {
            using FrontRoomsSoundSettings::EVolume;
            constexpr EVolume Order[] = {EVolume::Master, EVolume::Effects, EVolume::Ambience};
            return FrontRoomsSoundSettings::Percent(Order[Row]);
        }
        void ReadAgain() const override { FrontRoomsSoundSettings::Load(); }

        bool After(const FGame&) override
        {
            const auto Engine = FrontRoomsFmodRuntime::ReadEngineForTest();
            if (!Engine.bReady)
            {
                Test.AddInfo(TEXT("The sound engine does not run in this process, so its own levels are not checked."));
                return true;
            }
            const float Want[] = {.64f, .49f, .25f, 1.f};
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Want); ++Index)
                Test.TestTrue(FString::Printf(TEXT("The sound engine's level %d is %.3f, wanted %.3f"), Index, Engine.Volumes[Index], Want[Index]),
                    FMath::IsNearlyEqual(Engine.Volumes[Index], Want[Index], .001f));
            return true;
        }
    };

    static bool OnDesktop(FAutomationTestBase& Test)
    {
        return Test.TestFalse(TEXT("This test needs the desktop sheet"), FrontRoomsTouchDisplay::WantsTouchControls());
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLookRulesTest, "FrontRooms.Settings.LookRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLookRulesTest::RunTest(const FString&)
{
    using namespace FrontRoomsLookPreferences;
    constexpr const TCHAR* Section = TEXT("FrontRooms.Controls");
    {
        const FrontRoomsSettingsTest::FKeepInt Kept[] = {{Section, TEXT("PadLookSpeed")}, {Section, TEXT("InvertPad")},
            {Section, TEXT("PadResponse")}, {Section, TEXT("PadDeadZone")}, {Section, TEXT("VerticalLook")}};

        // Degrees a second, worked out from the original's FrontRoomsInput: Respond, ScaleLook and its stick rates.
        struct FCase
        {
            FVector2D Stick;
            int32 DeadZone, Response, Speed, Vertical;
            bool bInvert;
            FVector2D Turn;
        };
        const FCase Cases[] = {
            {{1., 0.}, 12, 1, 100, 100, false, {160., 0.}},
            {{0., 1.}, 12, 1, 100, 100, false, {0., 110.}},
            {{.1, 0.}, 12, 1, 100, 100, false, {0., 0.}},
            {{.5, 0.}, 12, 1, 100, 100, false, {35.6533, 0.}},
            {{.5, 0.}, 12, 0, 100, 100, false, {75.5280, 0.}},
            {{.5, 0.}, 12, 2, 100, 100, false, {16.8301, 0.}},
            {{.5, 0.}, 25, 0, 100, 100, false, {59.2593, 0.}},
            {{0., .7}, 12, 1, 150, 100, false, {0., 85.6540}},
            {{0., .7}, 12, 1, 150, 50, true, {0., -42.8270}},
            {{-.5, 0.}, 12, 1, 50, 50, true, {-17.8266, 0.}}};
        for (const FCase& Case : Cases)
        {
            Save(EChoice::PadDeadZone, Case.DeadZone);
            Save(EChoice::PadResponse, Case.Response);
            Save(EChoice::PadLookSpeed, Case.Speed);
            Save(EChoice::VerticalLook, Case.Vertical);
            Save(EChoice::InvertPad, Case.bInvert);
            const FVector2D Turn = StickTurn(Case.Stick);
            TestTrue(FString::Printf(TEXT("Stick %s, dead zone %d, response %d, speed %d, vertical %d%s: %s, wanted %s"), *Case.Stick.ToString(),
                Case.DeadZone, Case.Response, Case.Speed, Case.Vertical, Case.bInvert ? TEXT(", inverted") : TEXT(""), *Turn.ToString(),
                *Case.Turn.ToString()), Turn.Equals(Case.Turn, .001));
        }
        Save(EChoice::PadLookSpeed, 111);
        TestEqual(TEXT("A value between two stops goes to the nearer one"), Get(EChoice::PadLookSpeed), 100);
        Save(EChoice::PadLookSpeed, 9000);
        TestEqual(TEXT("A value past the last stop is the last stop"), Get(EChoice::PadLookSpeed), 150);
    }
    Load();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowFocusTest, "FrontRooms.Settings.Play.WindowFocus",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsWindowFocusTest::RunTest(const FString&)
{
    using namespace FrontRoomsDesktopInputTest;
    if (!OnDesktop(*this)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FLeaveTheWindow>(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPadRumbleTest, "FrontRooms.Settings.Play.PadRumble",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPadRumbleTest::RunTest(const FString&)
{
    using namespace FrontRoomsDesktopInputTest;
    if (!OnDesktop(*this)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FRumbleThePad>(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLookRowsTest, "FrontRooms.Settings.Play.LookRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsLookRowsTest::RunTest(const FString&)
{
    using namespace FrontRoomsDesktopInputTest;
    if (!OnDesktop(*this)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FLookRows>(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSoundRowsTest, "FrontRooms.Settings.Play.SoundRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSoundRowsTest::RunTest(const FString&)
{
    using namespace FrontRoomsDesktopInputTest;
    if (!OnDesktop(*this)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FSoundRows>(*this));
    return true;
}

/** A start of the sound engine that failed is tried again. The test needs a process with sound, or -FrontRoomsSilentSound. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSoundRetryTest, "FrontRooms.Audio.StartAgain",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSoundRetryTest::RunTest(const FString&)
{
#if PLATFORM_WINDOWS
    using namespace FrontRoomsFmodRuntime;
    FailStartsForTest(1);
    FEventInfo Info;
    TestFalse(TEXT("A refused start plays nothing"), InspectEvent(TEXT("event:/Ambience/HumBed"), Info));
    const auto Failed = ReadEngineForTest();
    if (!TestTrue(TEXT("The failure is remembered and a new try is planned within two seconds (needs a run with sound)"),
        !Failed.bReady && Failed.FailedStarts == 1 && Failed.Wait > 1. && Failed.Wait <= 2.)) return false;
    TestFalse(TEXT("Before that time nothing is tried"), InspectEvent(TEXT("event:/Ambience/HumBed"), Info));
    TestEqual(TEXT("Waiting is no second failure"), ReadEngineForTest().FailedStarts, 1);
    SetVolume(EVolume::Ambience, .25f);
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([this, Until = FPlatformTime::Seconds() + 2.1]
    {
        if (FPlatformTime::Seconds() < Until) return false;
        FEventInfo Later;
        TestTrue(TEXT("The next try starts the sound engine"), InspectEvent(TEXT("event:/Ambience/HumBed"), Later));
        const auto Works = ReadEngineForTest();
        TestTrue(TEXT("It runs, has forgotten the failure and took the volume chosen meanwhile"),
            Works.bReady && Works.FailedStarts == 0 && FMath::IsNearlyEqual(Works.Volumes[2], .25f, .001f));
        FrontRoomsSoundSettings::Load();
        return true;
    }));
#endif
    return true;
}

#endif
