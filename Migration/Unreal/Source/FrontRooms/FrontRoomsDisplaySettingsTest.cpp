#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsDisplaySettings.h"

#include "Misc/AutomationTest.h"

namespace FrontRoomsDisplaySettingsTest
{
    using namespace FrontRoomsDisplaySettings;

    /** A computer that exists only here. Its clock moves when the test says so, and a new picture takes its time. */
    struct FComputer
    {
        double Now = 100.;
        TArray<FScreen> Screens;
        /** Where the picture is, by the screen's own name for itself, and what it looks like. */
        FString On;
        EMode Mode = EMode::FullScreen;
        FIntPoint Size;
        double Takes = .5;
        bool bRefuses = false;
        /** Another program is in front, and nobody can tell what the picture looks like. */
        bool bHidden = false;
        /** Where the window stands. As in the engine, one that changes its size goes to the middle. */
        FIntPoint At = FIntPoint(200, 100);
        static inline const FIntPoint Middle{700, 400};

        TOptional<TPair<double, FSetup>> Coming;
        FString ComingOn;
        FIntPoint LastWindow = FIntPoint::ZeroValue;
        TArray<FSetup> Saved;
        int32 Shows = 0, Drops = 0, Holds = 0;

        void Arrive()
        {
            if (!Coming || Now < Coming->Key) return;
            On = ComingOn;
            Mode = Coming->Value.Mode;
            Size = Coming->Value.Size;
            At = Middle;
            Coming.Reset();
        }

        /** The player pulls a cable. Windows moves the picture to the first screen that is left. */
        void Unplug(const TCHAR* Id)
        {
            Screens.RemoveAll([Id](const FScreen& Screen) { return Screen.Id == Id; });
            if (On != Id) return;
            On = Screens[0].Id;
            Size = Screens[0].Native;
        }
    };

    class FDesk final : public IDesk
    {
    public:
        explicit FDesk(FComputer& InComputer) : Computer(InComputer) {}

        double Now() const override { return Computer.Now; }
        TArray<FScreen> Screens() const override { return Computer.Screens; }
        TOptional<FSetup> Shown(TConstArrayView<FScreen> Known) const override
        {
            if (Computer.bHidden) return {};
            bool bFits = Known.Num() == Computer.Screens.Num();
            for (int32 Index = 0; bFits && Index < Known.Num(); ++Index)
                bFits = Known[Index].Id == Computer.Screens[Index].Id && Known[Index].Native == Computer.Screens[Index].Native;
            const int32 Screen = !bFits ? INDEX_NONE :
                Known.IndexOfByPredicate([this](const FScreen& Each) { return Each.Id == Computer.On; });
            return FSetup{Screen, Computer.Mode, Computer.Size};
        }
        void Show(const FSetup& Setup, const FScreen& Screen) override
        {
            ++Computer.Shows;
            if (Computer.bRefuses) return;
            Computer.Coming = TPair<double, FSetup>(Computer.Now + Computer.Takes, Setup);
            Computer.ComingOn = Screen.Id;
        }
        void Save(const FSetup& Setup, const FScreen&) override
        {
            Computer.Saved.Add(Setup);
            if (Setup.Mode == EMode::Windowed) Computer.LastWindow = Setup.Size;
        }
        void HoldSaved() override { ++Computer.Holds; }
        void DropTrial() override { ++Computer.Drops; }
        FIntPoint LastWindow() const override { return Computer.LastWindow; }
        TOptional<FIntPoint> Place() const override
        {
            return Computer.Mode == EMode::Windowed ? Computer.At : TOptional<FIntPoint>();
        }
        void PutAt(FIntPoint Place) override { Computer.At = Place; }

    private:
        FComputer& Computer;
    };

    struct FTrial
    {
        FComputer Computer;
        TUniquePtr<FDisplay> Display;

        explicit FTrial(bool bWatch = false)
        {
            Computer.Screens = {
                {TEXT("DELL U2723QE"), TEXT("A"), {3840, 2160}, {3816, 2006}, {{1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}}},
                {TEXT("ODYSSEY"), TEXT("B"), {2560, 1440}, {2536, 1306}, {{1280, 720}, {1920, 1080}, {2560, 1440}}}};
            Computer.On = TEXT("A");
            Computer.Size = {3840, 2160};
            Display = MakeUnique<FDisplay>(MakeUnique<FDesk>(Computer), bWatch);
            Display->OpenSheet();
        }

        /** Lets the game run for a while. */
        void Pass(double Seconds)
        {
            for (const double End = Computer.Now + Seconds; Computer.Now < End;)
            {
                Computer.Now += 1. / 60.;
                Computer.Arrive();
                Display->Tick();
            }
        }

        void ApplyWindow()
        {
            Display->SetMode(EMode::Windowed);
            Display->Apply();
        }

        bool IsAt(FSetup Setup) const
        {
            return Display->GetPhase() == EPhase::Idle && Display->GetShown() == Setup && Display->GetDraft() == Setup &&
                Computer.Screens.IsValidIndex(Setup.Screen) && Computer.Screens[Setup.Screen].Id == Computer.On &&
                Computer.Mode == Setup.Mode && Computer.Size == Setup.Size;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDisplayQuestionTest, "FrontRooms.Display.Question",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDisplayQuestionTest::RunTest(const FString&)
{
    using namespace FrontRoomsDisplaySettingsTest;
    const FSetup Full{0, EMode::FullScreen, {3840, 2160}};
    // The largest window that leaves room for its title.
    const FSetup Window{0, EMode::Windowed, {3566, 2006}};

    {
        FTrial T;
        TestTrue(TEXT("The rows start at what the screen shows"), T.IsAt(Full));
        T.Display->StepSize(-1);
        TestTrue(TEXT("A row only edits the draft"), T.Display->GetDraft().Size == FIntPoint(2560, 1440) && T.Display->CanApply());
        T.Pass(1.);
        TestTrue(TEXT("Nothing changes before APPLY DISPLAY"), T.Computer.Shows == 0 && T.Computer.Holds == 0);
        T.Display->StepSize(1);
        TestFalse(TEXT("Back at the shown size there is nothing to apply"), T.Display->CanApply());
        TestFalse(TEXT("There is nothing larger than the screen"), T.Display->CanStepSize(1));
        T.Display->Apply();
        TestEqual(TEXT("APPLY DISPLAY without a change does nothing"), T.Computer.Shows, 0);
        T.Display->StepScreen(1);
        TestTrue(TEXT("The largest stays the largest on the other screen"),
            T.Display->GetDraft() == FSetup{1, EMode::FullScreen, {2560, 1440}} && !T.Display->CanStepScreen(1));
        T.Display->CloseSheet();
        TestTrue(TEXT("Closing the sheet drops the draft"), T.IsAt(Full));
    }
    {
        FTrial T;
        T.ApplyWindow();
        TestTrue(TEXT("Applying starts the change"), T.Display->GetPhase() == EPhase::Applying && T.Computer.Shows == 1);
        T.Display->StepSize(-1);
        TestTrue(TEXT("The rows wait while it changes"), T.Display->GetDraft() == Window);
        T.Pass(.6);
        TestTrue(TEXT("The new picture asks whether to stay"), T.Display->GetPhase() == EPhase::Asking && T.Computer.Size == Window.Size);
        const int32 Held = T.Computer.Holds;
        T.Pass(.1);
        TestTrue(TEXT("Every frame of a trial holds on to the saved picture, for a game that quits now"),
            Held >= 36 && T.Computer.Holds >= Held + 6);
        TestTrue(TEXT("KEEP comes first"), !T.Display->bPointsAtRevert);
        T.Display->Keep();
        TestTrue(TEXT("The press that applied cannot answer as well"), T.Display->GetPhase() == EPhase::Asking && T.Computer.Saved.IsEmpty());
        T.Pass(18.);
        TestTrue(TEXT("It counts down"), T.Display->SecondsLeft() == 2 && T.Display->CanAnswer());
        T.Pass(2.);
        TestTrue(TEXT("Without an answer it goes back by itself"), T.Display->GetPhase() == EPhase::Applying && !T.Display->CanRevert());
        T.Pass(1.);
        TestTrue(TEXT("The old picture is back"), T.IsAt(Full));
        TestTrue(TEXT("Nothing was saved"), T.Computer.Saved.IsEmpty() && T.Computer.Drops == 1);
        T.Display->SetMode(EMode::Windowed);
        TestTrue(TEXT("A window that was not kept is not the last window"), T.Display->GetDraft() == Window);
    }
    {
        FTrial T;
        T.Display->SetMode(EMode::Windowed);
        T.Display->StepSize(-1);
        const FSetup Smaller = T.Display->GetDraft();
        T.Display->Apply();
        T.Pass(1.5);
        T.Display->Keep();
        TestTrue(TEXT("KEEP keeps and saves the new picture"), T.IsAt(Smaller) && T.Computer.Saved == TArray<FSetup>{Smaller});
        const int32 Held = T.Computer.Holds;
        T.Pass(30.);
        TestTrue(TEXT("A kept picture stays"), T.IsAt(Smaller) && T.Computer.Shows == 1 && T.Computer.Holds == Held);
        T.Display->SetMode(EMode::FullScreen);
        TestTrue(TEXT("Full screen offers the screen's own size"), T.Display->GetDraft() == Full);
        T.Display->SetMode(EMode::Windowed);
        TestFalse(TEXT("And back changes nothing"), T.Display->CanApply());
    }
    {
        FTrial T;
        T.ApplyWindow();
        T.Pass(1.5);
        T.Display->Revert();
        T.Pass(1.);
        TestTrue(TEXT("REVERT goes back at once"), T.IsAt(Full) && T.Computer.Shows == 2 && T.Computer.Saved.IsEmpty());

        T.ApplyWindow();
        TestTrue(TEXT("It can be taken back on the way"), T.Display->CanRevert());
        T.Display->Revert();
        TestFalse(TEXT("Once is enough"), T.Display->CanRevert());
        T.Pass(.45);
        TestTrue(TEXT("It arrives first"), T.Display->GetPhase() == EPhase::Applying && T.Computer.Shows == 3);
        T.Pass(1.2);
        TestTrue(TEXT("Then it goes back without a question"), T.IsAt(Full) && T.Computer.Shows == 4 && T.Computer.Saved.IsEmpty());
    }
    for (const double After : {1.5, .1})
    {
        FTrial T;
        T.ApplyWindow();
        T.Pass(After);
        T.Display->CloseSheet();
        T.Pass(2.);
        TestTrue(FString::Printf(TEXT("The sheet closed %.1f s after APPLY DISPLAY: the old picture comes back"), After),
            T.IsAt(Full) && T.Computer.Saved.IsEmpty());
    }
    {
        FTrial T;
        T.Computer.bRefuses = true;
        T.ApplyWindow();
        T.Pass(2.9);
        TestTrue(TEXT("A screen gets three seconds"), T.Display->GetPhase() == EPhase::Applying);
        T.Pass(.2);
        TestTrue(TEXT("Where nothing changed there is nothing to ask"), T.IsAt(Full) && T.Computer.Saved.IsEmpty());
    }
    {
        // The player goes to another program at the same moment. The new picture still gets its question, and its end.
        FTrial T;
        T.ApplyWindow();
        T.Computer.bHidden = true;
        T.Pass(4.);
        TestTrue(TEXT("A picture that cannot be seen is asked about as well"),
            T.Display->GetPhase() == EPhase::Asking && T.Computer.Saved.IsEmpty());
        T.Pass(25.);
        T.Computer.bHidden = false;
        T.Pass(1.);
        TestTrue(TEXT("Without an answer the old one is back"), T.IsAt(Full) && T.Computer.Saved.IsEmpty());
    }
    {
        // The new screen goes dark for good: the cable comes out while the question stands there.
        FTrial T;
        T.Display->StepScreen(1);
        T.Display->Apply();
        T.Pass(1.5);
        TestTrue(TEXT("The picture is on the other screen"), T.Display->GetPhase() == EPhase::Asking && T.Computer.On == TEXT("B"));
        T.Computer.Unplug(TEXT("B"));
        T.Pass(20.);
        TestTrue(TEXT("It comes back to the first one"), T.IsAt(Full) && T.Computer.Saved.IsEmpty());
    }
    {
        // And the other way round: the screen to go back to is gone.
        FTrial T;
        T.Display->StepScreen(1);
        T.Display->Apply();
        T.Pass(1.5);
        T.Computer.Unplug(TEXT("A"));
        T.Pass(21.);
        TestTrue(TEXT("Without the old screen the picture stays where it is"), T.IsAt({0, EMode::FullScreen, {2560, 1440}}));
    }
    {
        FTrial T;
        T.ApplyWindow();
        T.Pass(1.5);
        T.Display->Keep();
        T.Computer.At = {200, 100};
        T.Display->SetMode(EMode::FullScreen);
        T.Display->Apply();
        T.Pass(1.5);
        T.Display->Revert();
        T.Pass(1.);
        TestTrue(TEXT("A window that comes back stands where it stood"), T.IsAt(Window) && T.Computer.At == FIntPoint(200, 100));
    }
    {
        // The screen of a draft that nobody has applied yet is unplugged.
        FTrial T(true);
        T.Display->StepScreen(1);
        T.Computer.Unplug(TEXT("B"));
        T.Pass(1.6);
        TestTrue(TEXT("The rows go back to the screen that is there, and work"), T.IsAt(Full) && T.Computer.Saved.IsEmpty());
        T.Display->StepSize(-1);
        TestTrue(TEXT("They take the next size"), T.Display->CanApply());
    }
    const FSetup There{1, EMode::FullScreen, {2560, 1440}};
    for (const bool bRefuses : {false, true})
    {
        // Win, Shift and an arrow: the game goes to the other screen as large as it was.
        FTrial T(true);
        T.Pass(1.);
        T.Computer.bRefuses = bRefuses;
        T.Computer.On = TEXT("B");
        T.Pass(4.);
        TestEqual(TEXT("A full screen that Windows moved is told once to cover its new screen"), T.Computer.Shows, 1);
        if (bRefuses) TestTrue(TEXT("If it cannot, no size is saved that would switch the screen at the next start"), T.Computer.Saved.IsEmpty());
        else TestTrue(TEXT("It covers it, and that is what is kept"), T.IsAt(There) && T.Computer.Saved == TArray<FSetup>{There});
    }
    {
        // The same, cut down to what fits there, and the sheet is opened before the next look.
        FTrial T(true);
        T.Pass(1.);
        T.Display->CloseSheet();
        T.Computer.On = TEXT("B");
        T.Computer.Size = {2560, 1400};
        T.Display->OpenSheet();
        TestTrue(TEXT("Opening the sheet does not save the size in between"), T.Computer.Saved.IsEmpty() && T.Computer.Shows == 1);
        T.Pass(4.);
        TestTrue(TEXT("The game covers its new screen here too"), T.IsAt(There) && T.Computer.Saved == TArray<FSetup>{There} && T.Computer.Shows == 1);
    }
    {
        // The window to go back to stood on a screen that is gone when the question ends.
        FTrial T;
        T.ApplyWindow();
        T.Pass(1.5);
        T.Display->Keep();
        T.Computer.At = {200, 100};
        T.Display->StepScreen(1);
        T.Display->Apply();
        T.Pass(1.5);
        T.Computer.Unplug(TEXT("A"));
        T.Pass(21.);
        TestTrue(TEXT("A window is never put where its screen was"), T.Computer.At == FComputer::Middle);
    }
    {
        FTrial T(true);
        T.Pass(1.);
        TestTrue(TEXT("The picture at the start is not saved: a start option can have made it"), T.Computer.Saved.IsEmpty());

        // Alt and Enter, then an edge that is still being dragged.
        T.Computer.Mode = EMode::Windowed;
        T.Computer.Size = {1920, 1080};
        T.Pass(1.6);
        TestTrue(TEXT("A change made outside the rows is taken over and kept"),
            T.IsAt({0, EMode::Windowed, {1920, 1080}}) && T.Computer.Saved.Num() == 1);
        for (int32 Step = 0; Step < 8; ++Step)
        {
            T.Computer.Size.X += 10;
            T.Pass(.5);
        }
        TestEqual(TEXT("An edge that still moves is not saved at every step"), T.Computer.Saved.Num(), 1);
        T.Pass(1.6);
        TestTrue(TEXT("Its last size is"), T.Computer.Saved.Num() == 2 && T.Computer.Saved.Last().Size == FIntPoint(2000, 1080));
        T.Display->StepSize(1);
        TestTrue(TEXT("From a size between two of the list, the next larger one"), T.Display->GetDraft().Size == FIntPoint(2133, 1200) ||
            T.Display->GetDraft().Size == FIntPoint(2134, 1200));
        T.Display->StepSize(-1);
        TestTrue(TEXT("And the next smaller one"), T.Display->GetDraft().Size == FIntPoint(1920, 1080));
        T.Computer.Size = {2100, 1100};
        T.Pass(1.6);
        TestTrue(TEXT("A draft in work survives it"), T.Display->GetDraft().Size == FIntPoint(1920, 1080) &&
            T.Display->GetShown().Size == FIntPoint(2100, 1100) && T.Display->CanApply());

        const int32 Saves = T.Computer.Saved.Num();
        T.Computer.bHidden = true;
        T.Computer.Size = {1280, 720};
        T.Pass(3.);
        T.Computer.Size = {2100, 1100};
        T.Computer.bHidden = false;
        T.Pass(3.);
        TestEqual(TEXT("What happens behind another program is not the player's choice"), T.Computer.Saved.Num(), Saves);
    }
    {
        FTrial T(true);
        T.Display->StepScreen(1);
        T.Display->Apply();
        T.Pass(1.5);
        T.Display->Keep();
        T.Pass(1.);
        T.Computer.Unplug(TEXT("B"));
        T.Pass(1.6);
        TestTrue(TEXT("Another screen only because the first one is gone: the choice for that one stays saved"),
            T.IsAt(Full) && T.Computer.Saved.Num() == 1);
    }
    return true;
}

#endif
