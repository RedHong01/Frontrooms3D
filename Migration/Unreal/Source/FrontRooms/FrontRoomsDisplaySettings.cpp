#include "FrontRoomsDisplaySettings.h"

#include "FrontRoomsDesktopSettingsPrompt.h"
#include "FrontRoomsHdrSettings.h"
#include "FrontRoomsPhoneText.h"

#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformTime.h"
#include "Input/Events.h"
#include "Layout/WidgetPath.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace FrontRoomsDisplaySettings
{
    namespace
    {
        /** The longest a screen may take to change. What is there by then counts. */
        constexpr double LongestChange = 3.;
        /** A change that is there at once still gets this long, so that the question never stands on a black screen. */
        constexpr double ShortestChange = .25;
        constexpr int32 FramesThere = 3;
        constexpr double LookEvery = .5;
    }

    FDisplay::FDisplay(TUniquePtr<IDesk> InDesk, bool bInWatch) : Desk(MoveTemp(InDesk)), bWatch(bInWatch)
    {
        LastWindow = Desk->LastWindow();
        Screens = Desk->Screens();
        // A size asked for on the command line, or one that a missing screen forced, belongs to this start only. It is not saved.
        if (const auto Found = Read()) Rest(*Found);
    }

    void FDisplay::ListScreens()
    {
        // A screen can have come, gone or changed its place. What the player chose moves along to the new list.
        const auto Old = MoveTemp(Screens);
        Screens = Desk->Screens();
        for (FSetup* Setup : {&Shown, &Draft, &Before, &Target, &Glimpsed})
        {
            const int32 Was = Setup->Screen;
            Setup->Screen = !Old.IsValidIndex(Was) ? INDEX_NONE :
                Screens.IndexOfByPredicate([&Old, Was](const FScreen& Screen) { return Screen.Id == Old[Was].Id; });
        }
        // Without its screen a draft is no use to anybody. The rows go back to what the player sees.
        if (!Screens.IsValidIndex(Draft.Screen) && Screens.IsValidIndex(Shown.Screen)) Draft = Shown;
    }

    TOptional<FSetup> FDisplay::Read()
    {
        auto Found = Desk->Shown(Screens);
        if (!Found || Screens.IsValidIndex(Found->Screen)) return Found;
        ListScreens();
        Found = Desk->Shown(Screens);
        return Found && Screens.IsValidIndex(Found->Screen) ? Found : TOptional<FSetup>();
    }

    void FDisplay::Rest(const FSetup& At)
    {
        Phase = EPhase::Idle;
        Shown = Draft = Glimpsed = At;
        if (At.Mode == EMode::Windowed) LastWindow = At.Size;
    }

    void FDisplay::OpenSheet()
    {
        bSheetOpen = true;
        if (Phase != EPhase::Idle) return;
        ListScreens();
        const auto Found = Read();
        if (!Found || (bWatch && WasMovedOff(*Found))) return;
        // A change that the last look has not taken over yet.
        const bool bSave = bWatch && Shown != *Found && Screens.IsValidIndex(Shown.Screen);
        Rest(*Found);
        if (bSave) Desk->Save(Shown, Screens[Shown.Screen]);
    }

    void FDisplay::CloseSheet()
    {
        if (!bSheetOpen) return;
        bSheetOpen = false;
        if (Phase == EPhase::Idle) Draft = Shown;
        else Revert();
    }

    /**
     * Win, Shift and an arrow move a game that covers its screen to another one. Windows leaves it as large as it was, or as large as
     * fits. It has to cover that screen too, and the size in between is not one that the player chose.
     */
    bool FDisplay::WasMovedOff(const FSetup& Found)
    {
        const auto Covers = [this](const FSetup& Setup)
        {
            return Setup.Mode == EMode::FullScreen && Screens.IsValidIndex(Setup.Screen) && Setup.Size == Screens[Setup.Screen].Native;
        };
        if (Found.Mode != EMode::FullScreen || Found.Screen == Shown.Screen || !Covers(Shown) || Covers(Found))
        {
            Moved.Reset();
            return false;
        }
        const FScreen& Screen = Screens[Found.Screen];
        if (Moved != Found) Desk->Show({Found.Screen, EMode::FullScreen, Screen.Native}, Screen);
        Moved = Found;
        return true;
    }

    void FDisplay::Watch()
    {
        const auto Found = Read();
        if (!Found) return;
        const FSetup Last = Glimpsed;
        Glimpsed = *Found;
        // It has to hold from one look to the next, or every step of a dragged edge would be saved.
        if (*Found == Shown || *Found != Last) return;

        if (WasMovedOff(*Found)) return;

        const bool bLostScreen = !Screens.IsValidIndex(Shown.Screen);
        const FSetup Edited = Draft;
        const bool bEdited = Draft != Shown && Screens.IsValidIndex(Draft.Screen);
        Rest(*Found);
        if (bEdited) Draft = Edited;
        // Another screen only because the first was unplugged: when it is back, the game belongs there again.
        if (!bLostScreen) Desk->Save(Shown, Screens[Shown.Screen]);
    }

    void FDisplay::Tick()
    {
        const double Now = Desk->Now();
        if (Phase == EPhase::Idle)
        {
            if (!bWatch || Now < NextLook) return;
            NextLook = Now + LookEvery;
            Watch();
            return;
        }
        Desk->HoldSaved();
        if (Phase == EPhase::Asking)
        {
            if (Now - Since >= FrontRoomsDisplayRules::AskSeconds) Revert();
            return;
        }

        const auto Found = Read();
        SeenThere = Found && *Found == Target ? SeenThere + 1 : 0;
        const double Age = Now - Since;
        if (Age < LongestChange && (SeenThere < FramesThere || Age < ShortestChange)) return;

        const FSetup At = Found.Get(Target);
        if (bGoingBack || At == Before)
        {
            Desk->DropTrial();
            // The engine puts a window that changes its size into the middle of the screen.
            if (BeforeAt && At == Before) Desk->PutAt(*BeforeAt);
            const FIntPoint Window = LastWindow;
            Rest(At);
            LastWindow = Window;
            return;
        }
        Shown = At;
        if (bGoBackOnceThere)
        {
            Start(true);
            return;
        }
        Phase = EPhase::Asking;
        Since = Now;
        bPointsAtRevert = false;
    }

    bool FDisplay::CanStepScreen(int32 By) const
    {
        return Phase == EPhase::Idle && Screens.IsValidIndex(Draft.Screen) && Screens.IsValidIndex(Draft.Screen + By);
    }

    void FDisplay::StepScreen(int32 By)
    {
        if (CanStepScreen(By))
            Draft = FrontRoomsDisplayRules::Move(Screens, Draft, Draft.Screen + By, Draft.Mode, Shown, LastWindow);
    }

    void FDisplay::SetMode(EMode Mode)
    {
        if (Phase == EPhase::Idle && Draft.Mode != Mode)
            Draft = FrontRoomsDisplayRules::Move(Screens, Draft, Draft.Screen, Mode, Shown, LastWindow);
    }

    TOptional<FIntPoint> FDisplay::NextSize(int32 By) const
    {
        if (Phase != EPhase::Idle || !Screens.IsValidIndex(Draft.Screen)) return {};
        // A window dragged by its edge can have a size between two of the list's.
        TOptional<FIntPoint> Next;
        for (const FIntPoint Size : FrontRoomsDisplayRules::Sizes(Screens[Draft.Screen], Draft.Mode))
        {
            const int32 Beyond = Size.Y != Draft.Size.Y ? Size.Y - Draft.Size.Y : Size.X - Draft.Size.X;
            if (By > 0 && Beyond > 0) return Size;
            if (By < 0 && Beyond < 0) Next = Size;
        }
        return Next;
    }

    void FDisplay::StepSize(int32 By)
    {
        if (const auto Next = NextSize(By)) Draft.Size = *Next;
    }

    bool FDisplay::CanApply() const
    {
        return Phase == EPhase::Idle && Draft != Shown && Screens.IsValidIndex(Draft.Screen);
    }

    void FDisplay::Start(bool bBack)
    {
        // A screen can have gone, or changed its place in the list, while the question stood there.
        ListScreens();
        const FSetup& To = bBack ? Before : Draft;
        Target = To;
        bGoingBack = bBack;
        bGoBackOnceThere = false;
        Phase = EPhase::Applying;
        Since = Desk->Now();
        SeenThere = 0;
        // Without its screen the picture stays where the system put it.
        if (Screens.IsValidIndex(To.Screen)) Desk->Show(To, Screens[To.Screen]);
        else if (const auto Found = Read()) Target = *Found;
    }

    void FDisplay::Apply()
    {
        if (!CanApply()) return;
        Before = Shown;
        BeforeAt = Desk->Place();
        Start(false);
    }

    bool FDisplay::CanAnswer() const
    {
        return Phase == EPhase::Asking && Desk->Now() - Since >= FrontRoomsDisplayRules::AnswerDelay;
    }

    void FDisplay::Keep()
    {
        if (!CanAnswer()) return;
        Rest(Read().Get(Shown));
        if (Screens.IsValidIndex(Shown.Screen)) Desk->Save(Shown, Screens[Shown.Screen]);
    }

    bool FDisplay::CanRevert() const
    {
        return Phase == EPhase::Asking || (Phase == EPhase::Applying && !bGoingBack && !bGoBackOnceThere);
    }

    void FDisplay::Revert()
    {
        if (Phase == EPhase::Asking) Start(true);
        else if (CanRevert()) bGoBackOnceThere = true;
    }

    int32 FDisplay::SecondsLeft() const
    {
        using FrontRoomsDisplayRules::AskSeconds;
        return Phase != EPhase::Asking ? 0 : FMath::CeilToInt32(FMath::Clamp(AskSeconds - (Desk->Now() - Since), 0., AskSeconds));
    }

    namespace
    {
        namespace UI = FrontRoomsDesktopSettingsRows;

        constexpr TCHAR Section[] = TEXT("FrontRooms.Display");
        constexpr TCHAR WindowWidthKey[] = TEXT("WindowWidth");
        constexpr TCHAR WindowHeightKey[] = TEXT("WindowHeight");

        class FWindowDesk final : public IDesk
        {
        public:
            double Now() const override { return FPlatformTime::Seconds(); }

            TArray<FScreen> Screens() const override
            {
                TArray<FScreen> Found;
                for (const FMonitorInfo& Monitor : Monitors())
                {
                    auto& Screen = Found.AddDefaulted_GetRef();
                    Screen.Name = Monitor.FriendlyName;
                    Screen.Id = Monitor.ID;
                    Screen.Native = OwnSize(Monitor);
                    Screen.Room = Screen.Native - Taken(Monitor) - Frame();
                    FScreenResolutionArray Listed;
                    if (GDynamicRHI && RHIGetAvailableResolutionsForDisplay(Listed, true, Monitor.NativeHandle))
                        for (const auto& Size : Listed) Screen.Listed.AddUnique({int32(Size.Width), int32(Size.Height)});
                }
                if (Found.IsEmpty())
                {
                    // Without a screen, as in a run that draws into nothing, the picture is all there is.
                    const auto* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
                    auto& Screen = Found.AddDefaulted_GetRef();
                    Screen.Native = Screen.Room = Viewport ? Viewport->GetSizeXY() : FIntPoint(1920, 1080);
                }
                return Found;
            }

            TOptional<FSetup> Shown(TConstArrayView<FScreen> Known) const override
            {
                const auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
                const auto Window = Client ? Client->GetWindow() : nullptr;
                if (!Window || !Client->Viewport || Window->IsWindowMinimized()) return {};
                // Behind another program, a screen that the game had switched is back at the desktop's size, and the window with it.
                if (Window->GetWindowMode() == EWindowMode::Fullscreen && !FSlateApplication::Get().IsActive()) return {};

                FSetup Found;
                Found.Mode = Window->GetWindowMode() == EWindowMode::Windowed ? EMode::Windowed : EMode::FullScreen;
                Found.Size = Client->Viewport->GetSizeXY();
                if (Found.Size.X <= 0 || Found.Size.Y <= 0) return {};

                const auto& Now = Monitors();
                bool bFits = Known.Num() == FMath::Max(1, Now.Num());
                for (int32 Index = 0; bFits && Index < Now.Num(); ++Index)
                    bFits = Now[Index].ID == Known[Index].Id && OwnSize(Now[Index]) == Known[Index].Native;
                Found.Screen = bFits ? ScreenOf(*Window) : INDEX_NONE;
                return Found;
            }

            void Show(const FSetup& Setup, const FScreen& Screen) override
            {
                auto* Settings = UGameUserSettings::GetGameUserSettings();
                if (!Settings) return;
                // The engine writes every new window size into its settings. A trial must leave the saved ones alone.
                if (!Saved)
                    Saved = {Settings->GetScreenResolution(), Settings->GetFullscreenMode(), Settings->GetDisplayID(), Settings->GetDisplayIndex()};

                // It takes effect at the start of the next frame, even if the engine believes that the window has this size already.
                GSystemResolution.bForceRefresh = true;
                UGameUserSettings::RequestResolutionChange(Setup.Size.X, Setup.Size.Y, WindowMode(Setup, Screen), false, Setup.Screen);
            }

            void Save(const FSetup& Setup, const FScreen& Screen) override
            {
                Saved.Reset();
                auto* Settings = UGameUserSettings::GetGameUserSettings();
                if (!Settings) return;
                Write(*Settings, {Setup.Size, WindowMode(Setup, Screen), Screen.Id, Setup.Screen});
                if (GConfig && Setup.Mode == EMode::Windowed)
                {
                    GConfig->SetInt(Section, WindowWidthKey, Setup.Size.X, GGameUserSettingsIni);
                    GConfig->SetInt(Section, WindowHeightKey, Setup.Size.Y, GGameUserSettingsIni);
                }
                Settings->SaveSettings();
            }

            void HoldSaved() override
            {
                auto* Settings = UGameUserSettings::GetGameUserSettings();
                if (Settings && Saved) Write(*Settings, *Saved);
            }

            void DropTrial() override
            {
                HoldSaved();
                Saved.Reset();
            }

            FIntPoint LastWindow() const override
            {
                FIntPoint Size = FIntPoint::ZeroValue;
                if (GConfig)
                {
                    GConfig->GetInt(Section, WindowWidthKey, Size.X, GGameUserSettingsIni);
                    GConfig->GetInt(Section, WindowHeightKey, Size.Y, GGameUserSettingsIni);
                }
                return Size;
            }

            TOptional<FIntPoint> Place() const override
            {
                const auto Window = GameWindow();
                if (!Window || Window->GetWindowMode() != EWindowMode::Windowed) return {};
                const FVector2D At(Window->GetPositionInScreen());
                return FIntPoint(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y));
            }

            void PutAt(FIntPoint Place) override
            {
                const auto Window = GameWindow();
                if (Window && Window->GetWindowMode() == EWindowMode::Windowed) Window->MoveWindowTo(FVector2D(Place));
            }

            /** The size of the player's desktop there, also while the game has switched the screen to a smaller one. */
            static FIntPoint OwnSize(const FMonitorInfo& Monitor)
            {
#if PLATFORM_WINDOWS
                const auto Window = GameWindow();
                if (Window && Window->GetWindowMode() == EWindowMode::Fullscreen)
                {
                    MONITORINFOEXW Info{};
                    Info.cbSize = sizeof(Info);
                    DEVMODEW Mode{};
                    Mode.dmSize = sizeof(Mode);
                    if (GetMonitorInfoW(static_cast<HMONITOR>(Monitor.NativeHandle), &Info) &&
                        EnumDisplaySettingsW(Info.szDevice, ENUM_REGISTRY_SETTINGS, &Mode) && Mode.dmPelsWidth && Mode.dmPelsHeight)
                        return {int32(Mode.dmPelsWidth), int32(Mode.dmPelsHeight)};
                }
#endif
                return Extent(Monitor.DisplayRect);
            }

            static const TArray<FMonitorInfo>& Monitors()
            {
                static const TArray<FMonitorInfo> None;
                return FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo : None;
            }

        private:
            static TSharedPtr<SWindow> GameWindow()
            {
                return GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
            }

            struct FSaved
            {
                FIntPoint Size;
                EWindowMode::Type Mode;
                FString Screen;
                int32 Index;
            };
            TOptional<FSaved> Saved;

            static void Write(UGameUserSettings& Settings, const FSaved& Values)
            {
                Settings.SetScreenResolution(Values.Size);
                Settings.SetFullscreenMode(Values.Mode);
                Settings.SetDisplayProperties(Values.Screen, Values.Index);
                Settings.ConfirmVideoMode();
            }

            /** A borderless window always covers the whole screen. Fewer pixels than that need the screen itself to switch. */
            static EWindowMode::Type WindowMode(const FSetup& Setup, const FScreen& Screen)
            {
                if (Setup.Mode == EMode::Windowed) return EWindowMode::Windowed;
                return Setup.Size == Screen.Native ? EWindowMode::WindowedFullscreen : EWindowMode::Fullscreen;
            }

            static FIntPoint Extent(const FPlatformRect& Rect) { return {Rect.Right - Rect.Left, Rect.Bottom - Rect.Top}; }

            /** What the taskbar takes. */
            static FIntPoint Taken(const FMonitorInfo& Monitor) { return Extent(Monitor.DisplayRect) - Extent(Monitor.WorkArea); }

            /** What a window's own edges and title take. The engine centers the picture, not the window, so the title counts twice. */
            static FIntPoint Frame()
            {
#if PLATFORM_WINDOWS
                const int32 Edge = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                return {2 * Edge, 2 * (GetSystemMetrics(SM_CYCAPTION) + Edge)};
#else
                return FIntPoint::ZeroValue;
#endif
            }

            static int32 ScreenOf(const SWindow& Window)
            {
                const auto& All = Monitors();
#if PLATFORM_WINDOWS
                const auto Native = Window.GetNativeWindow();
                if (const auto Handle = Native ? static_cast<HWND>(Native->GetOSWindowHandle()) : nullptr)
                {
                    const HMONITOR On = MonitorFromWindow(Handle, MONITOR_DEFAULTTONEAREST);
                    const int32 Found = All.IndexOfByPredicate([On](const FMonitorInfo& Monitor) { return Monitor.NativeHandle == On; });
                    if (Found != INDEX_NONE) return Found;
                }
#endif
                return FMath::Max(0, All.IndexOfByPredicate([](const FMonitorInfo& Monitor) { return Monitor.bIsPrimary; }));
            }
        };

        TUniquePtr<FDisplay> Display;
        TWeakPtr<SWidget> QuestionRow;

        const FName KeepTag(TEXT("FrontRooms.Display.Keep"));
        const FName RevertTag(TEXT("FrontRooms.Display.Revert"));

        FText Text(const TCHAR* Word) { return FText::FromString(Word); }
        FText Text(FString Word) { return FText::FromString(MoveTemp(Word)); }

        bool IsIn(EPhase Phase) { return Display && Display->GetPhase() == Phase; }

        /** The widest of some words in the numbers' face, where every letter is as wide as the next. */
        FText Longest(TConstArrayView<FString> Words)
        {
            FString Best;
            for (const FString& Word : Words)
                if (Word.Len() > Best.Len()) Best = Word;
            return Text(Best);
        }

        FString Countdown(int32 Seconds)
        {
            // One figure takes the room of two, so that the centered line stands still while it counts.
            const FString Number = Seconds < 10 ? FString::Printf(TEXT(" %d"), Seconds) : FString::FromInt(Seconds);
            return FrontRoomsPhoneText::Format(TEXTVIEW("GOES BACK IN {0} S"), Number, FrontRoomsPhoneText::Language());
        }
    }

    namespace
    {
        /**
         * Slate hands the second press of a double click straight to the widget under the mouse, past every preview of a press.
         * While the question stands it takes the way of any other press, or it would reach what the sheet has closed.
         */
        class FSecondPress final : public IInputProcessor
        {
        public:
            void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

            bool HandleMouseButtonDoubleClickEvent(FSlateApplication& Slate, const FPointerEvent& Event) override
            {
                if (!IsAsking()) return false;
                Slate.ProcessMouseButtonDownEvent(nullptr, Event);
                return true;
            }
        };
    }

    void Start()
    {
        if (Display || GIsEditor || IsRunningCommandlet() || !FSlateApplication::IsInitialized()) return;
        Display = MakeUnique<FDisplay>(MakeUnique<FWindowDesk>(), !FApp::IsUnattended());
        FSlateApplication::Get().RegisterInputPreProcessor(MakeShared<FSecondPress>());
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
        {
            if (Display) Display->Tick();
            return true;
        }));
    }

    void OpenSheet()
    {
        Start();
        if (Display) Display->OpenSheet();
    }

    void CloseSheet()
    {
        if (Display) Display->CloseSheet();
    }

    void AppendRows(TSharedRef<UI::FFocus> Focus, TArray<TSharedRef<SWidget>>& Rows)
    {
        Start();
        if (!Display) return;
        using namespace FrontRoomsDisplayRules;
        Rows.Add(UI::Section(Text(TEXT("DISPLAY"))));

        UI::FPicker Screens;
        Screens.Tag = TEXT("FrontRooms.Display.Screen");
        Screens.Value = TAttribute<FText>::CreateLambda([]
        {
            const int32 Index = Display->GetDraft().Screen;
            const auto& All = Display->GetScreens();
            return All.IsValidIndex(Index) ? Text(ScreenWord(Index, All[Index].Name)) : FText::GetEmpty();
        });
        Screens.Widest = TAttribute<FText>::CreateLambda([]
        {
            TArray<FString> Words;
            for (int32 Index = 0; Index < Display->GetScreens().Num(); ++Index)
                Words.Add(ScreenWord(Index, Display->GetScreens()[Index].Name));
            return Longest(Words);
        });
        Screens.Note = TAttribute<FText>::CreateLambda([]
        {
            const int32 Index = Display->GetDraft().Screen;
            const auto& All = Display->GetScreens();
            return All.IsValidIndex(Index) ? Text(SizeWord(All[Index].Native)) : FText::GetEmpty();
        });
        Screens.CanStep = [](int32 By) { return Display->CanStepScreen(By); };
        Screens.Step = [](int32 By) { Display->StepScreen(By); };
        Rows.Add(UI::PickerRow(Focus, Text(TEXT("MONITOR")), Text(TEXT("The screen the game shows on.")), MoveTemp(Screens),
            TAttribute<EVisibility>::CreateLambda([]
            {
                return Display->GetScreens().Num() > 1 ? EVisibility::Visible : EVisibility::Collapsed;
            })));

        TArray<UI::FChoice> Modes;
        for (const EMode Mode : {EMode::FullScreen, EMode::Windowed})
        {
            const bool bWindow = Mode == EMode::Windowed;
            Modes.Add({Text(bWindow ? TEXT("WINDOWED") : TEXT("FULL SCREEN")), Text(bWindow ? TEXT("MOVABLE") : TEXT("EDGE TO EDGE")),
                bWindow ? FName(TEXT("FrontRooms.Display.Windowed")) : FName(TEXT("FrontRooms.Display.FullScreen")),
                TAttribute<bool>::CreateLambda([Mode] { return Display->GetDraft().Mode == Mode; }),
                FOnClicked::CreateLambda([Mode] { Display->SetMode(Mode); return FReply::Handled(); })});
        }
        Rows.Add(UI::Segments(Focus, Text(TEXT("WINDOW MODE")),
            Text(TEXT("FULL SCREEN fills the screen edge to edge. WINDOWED is a window you can move and resize.")), MoveTemp(Modes), UI::NoDefault));

        UI::FPicker Size;
        Size.Tag = TEXT("FrontRooms.Display.Size");
        Size.Value = TAttribute<FText>::CreateLambda([] { return Text(SizeWord(Display->GetDraft().Size)); });
        Size.Widest = TAttribute<FText>::CreateLambda([]
        {
            const auto& Draft = Display->GetDraft();
            TArray<FString> Words{SizeWord(Draft.Size)};
            if (Display->GetScreens().IsValidIndex(Draft.Screen))
                for (const FIntPoint Each : Sizes(Display->GetScreens()[Draft.Screen], Draft.Mode)) Words.Add(SizeWord(Each));
            return Longest(Words);
        });
        Size.Note = TAttribute<FText>::CreateLambda([]
        {
            const auto& Draft = Display->GetDraft();
            const auto& All = Display->GetScreens();
            const bool bNative = Draft.Mode == EMode::FullScreen && All.IsValidIndex(Draft.Screen) && All[Draft.Screen].Native == Draft.Size;
            return bNative ? Text(TEXT("NATIVE")) : FText::GetEmpty();
        });
        Size.CanStep = [](int32 By) { return Display->CanStepSize(By); };
        Size.Step = [](int32 By) { Display->StepSize(By); };
        Rows.Add(UI::PickerRow(Focus, Text(TEXT("RESOLUTION")),
            Text(TEXT("The pixels sent to the screen. Below its own size everything, text too, is scaled up and softer; for more frames, use RENDER RESOLUTION.")),
            MoveTemp(Size)));

        // One row in two shapes: APPLY, then the question with its two answers. It keeps the focus and its place while it changes.
        const auto Never = TAttribute<bool>(false);
        TArray<UI::FChoice> Answers;
        auto& Apply = Answers.Add_GetRef({FText::GetEmpty(), {}, TEXT("FrontRooms.Display.Apply"), Never,
            FOnClicked::CreateLambda([] { Display->Apply(); return FReply::Handled(); })});
        Apply.DynamicWord = TAttribute<FText>::CreateLambda([] { return Text(IsIn(EPhase::Applying) ? TEXT("APPLYING") : TEXT("APPLY")); });
        Apply.Shown = TAttribute<bool>::CreateLambda([] { return !IsIn(EPhase::Asking); });
        for (const bool bRevert : {false, true})
        {
            auto& Answer = Answers.Add_GetRef({Text(bRevert ? TEXT("REVERT") : TEXT("KEEP")), {}, bRevert ? RevertTag : KeepTag,
                TAttribute<bool>::CreateLambda([bRevert] { return Display->bPointsAtRevert == bRevert; }),
                FOnClicked::CreateLambda([bRevert]
                {
                    if (!Display->CanAnswer()) return FReply::Handled();
                    if (bRevert) Display->Revert();
                    else Display->Keep();
                    return FReply::Handled();
                })});
            Answer.Shown = TAttribute<bool>::CreateLambda([] { return IsIn(EPhase::Asking); });
        }
        const auto Question = UI::ActionRow(Focus,
            TAttribute<FText>::CreateLambda([] { return Text(IsIn(EPhase::Asking) ? TEXT("KEEP THIS DISPLAY?") : TEXT("APPLY DISPLAY")); }),
            Text(TEXT("Display changes wait here until you apply them. Then you have 20 seconds to keep them, or they go back.")),
            MoveTemp(Answers),
            TAttribute<FText>::CreateLambda([] { return IsIn(EPhase::Asking) ? Text(Countdown(Display->SecondsLeft())) : FText::GetEmpty(); }),
            Text(Countdown(20)), TEXT("APPLY"));
        UI::SetLocked(*Question, TAttribute<bool>::CreateLambda([] { return IsIn(EPhase::Idle) && !Display->CanApply(); }));
        QuestionRow = Question;
        Rows.Add(Question);
        FrontRoomsHdrSettings::AppendRows(Focus, Rows);
    }

    FIntPoint DesktopSize()
    {
        for (const FMonitorInfo& Monitor : FWindowDesk::Monitors())
            if (Monitor.bIsPrimary) return FWindowDesk::OwnSize(Monitor);
        FDisplayMetrics Screen;
        FDisplayMetrics::RebuildDisplayMetrics(Screen);
        return {Screen.PrimaryDisplayWidth, Screen.PrimaryDisplayHeight};
    }

    bool IsAsking() { return Display && Display->GetPhase() != EPhase::Idle; }

    EKeyUse UseKey(const FKeyEvent& Event, const FKey& PadAccept, const FKey& PadBack)
    {
        if (!IsAsking()) return EKeyUse::None;
        const FKey Key = Event.GetKey();
        const bool bRepeat = Event.IsRepeat();
        // Alt and Enter ask the system for another picture. That is no answer to this one.
        const bool bEnter = Key == EKeys::Enter && !Event.IsAltDown() && !Event.IsControlDown() && !Event.IsCommandDown();
        // The controller's menu button closes the sheet, as it always does, and that answers the question.
        if (Key == EKeys::Gamepad_Special_Right) return bRepeat ? EKeyUse::Used : EKeyUse::ClosesSheet;
        if (bRepeat) return EKeyUse::Used;
        if (Key == EKeys::Escape || Key == PadBack)
        {
            if (!Display->CanRevert()) return EKeyUse::ClosesSheet;
            Display->Revert();
            return EKeyUse::Used;
        }
        if (!IsIn(EPhase::Asking)) return EKeyUse::Used;

        if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left)
            Display->bPointsAtRevert = false;
        else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right)
            Display->bPointsAtRevert = true;
        else if ((bEnter || Key == PadAccept) && Display->CanAnswer())
        {
            if (Display->bPointsAtRevert) Display->Revert();
            else Display->Keep();
        }
        return EKeyUse::Used;
    }

    bool AllowsClick(const FPointerEvent& Event)
    {
        if (!IsAsking()) return true;
        const FWidgetPath* Path = Event.GetEventPath();
        if (!Path) return false;
        static const FName Free[] = {KeepTag, RevertTag, TEXT("FrontRooms.Pause.Frame.EndRun"), TEXT("FrontRooms.Pause.Frame.Resume")};
        for (int32 Index = 0; Index < Path->Widgets.Num(); ++Index)
            for (const FName Tag : Free)
                if (Path->Widgets[Index].Widget->GetTag() == Tag) return true;
        return false;
    }

    void HoldFocus(uint32 User)
    {
        if (const auto Row = QuestionRow.Pin(); Row && IsAsking()) UI::Hold(*Row, User);
    }

    void ReadPrompt(FrontRoomsDesktopSettingsPrompt::FState& State)
    {
        using namespace FrontRoomsDesktopSettingsPrompt;
        const bool bAsking = IsIn(EPhase::Asking);
        State.Question = bAsking ? EQuestion::Open : EQuestion::Changing;
        State.Confirm = bAsking && Display->bPointsAtRevert ? TEXT("REVERT") : TEXT("KEEP");
        State.bConfirmEnabled = Display && Display->CanAnswer();
        State.bBack = Display && Display->CanRevert();
    }

#if WITH_DEV_AUTOMATION_TESTS
    FDisplay* UseDeskForTest(TUniquePtr<IDesk> Desk)
    {
        Start();
        const bool bOwn = !Desk;
        if (bOwn) Desk = MakeUnique<FWindowDesk>();
        Display = MakeUnique<FDisplay>(MoveTemp(Desk), !bOwn || !FApp::IsUnattended());
        return Display.Get();
    }

    TUniquePtr<IDesk> MakeDeskForTest() { return MakeUnique<FWindowDesk>(); }
#endif
}
