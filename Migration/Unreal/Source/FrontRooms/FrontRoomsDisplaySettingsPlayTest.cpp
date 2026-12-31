#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsDisplaySettings.h"
#include "FrontRoomsGraphicsLevels.h"
#include "FrontRoomsHdrSettings.h"
#include "FrontRoomsSettingsTestDriver.h"
#include "Algo/MaxElement.h"
#include "Components/LocalLightComponent.h"

#include "DynamicRHI.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/IConsoleManager.h"
#include "HDRHelper.h"
#include "RHI.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "UnrealClient.h"

namespace FrontRoomsDisplayPlayTest
{
    using namespace FrontRoomsSettingsTest;
    using namespace FrontRoomsDisplaySettings;

    constexpr const TCHAR* EngineSection = TEXT("/Script/Engine.GameUserSettings");

    /** One screen whose picture changes at the next frame. The game's own window stays as it is. */
    struct FPicture
    {
        const FScreen Screen{TEXT("TEST"), TEXT("A"), {3840, 2160}, {3816, 2006}, {{1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}}};
        FSetup Shown{0, EMode::FullScreen, {3840, 2160}};
        TArray<FSetup> Saved;
        int32 Shows = 0;
        double Ahead = 0.;
    };

    class FPictureDesk final : public IDesk
    {
    public:
        explicit FPictureDesk(FPicture& InPicture) : Picture(InPicture) {}
        double Now() const override { return FPlatformTime::Seconds() + Picture.Ahead; }
        TArray<FScreen> Screens() const override { return {Picture.Screen}; }
        TOptional<FSetup> Shown(TConstArrayView<FScreen>) const override { return Picture.Shown; }
        void Show(const FSetup& Setup, const FScreen&) override { Picture.Shown = Setup; ++Picture.Shows; }
        void Save(const FSetup& Setup, const FScreen&) override { Picture.Saved.Add(Setup); }
        void HoldSaved() override {}
        void DropTrial() override {}
        FIntPoint LastWindow() const override { return FIntPoint::ZeroValue; }

    private:
        FPicture& Picture;
    };

    /** A test on the GRAPHICS page, whose stages count from the moment the page stands still. */
    class FOnGraphics : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;

    protected:
        virtual bool OnPage(const FGame& Game) = 0;
        /** Closes the sheet if it is still open, then opens it again. */
        void Reopen() { Opening = 0; }

        static void Focus(const TSharedPtr<SWidget>& Row)
        {
            FSlateApplication::Get().SetKeyboardFocus(Row, EFocusCause::Navigation);
        }

        /** With bSecond only the second press of a double click, which Slate sends on another way. */
        static void Click(const FGame& Game, FName Tag, bool bSecond = false, FVector2D Where = FVector2D(.5, .5))
        {
            const auto Widget = Game.Widget(Tag);
            const auto Window = Game.Window->GetNativeWindow();
            if (!Widget || !Window) return;
            const FVector2D At = Widget->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(Where);
            auto& Slate = FSlateApplication::Get();
            Slate.ProcessMouseMoveEvent(FPointerEvent(0, At, At, {}, EKeys::Invalid, 0.f, FModifierKeysState()));
            const FPointerEvent Down(0, At, At, {EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
            if (bSecond) Slate.ProcessMouseButtonDoubleClickEvent(Window, Down);
            else Slate.ProcessMouseButtonDownEvent(Window, Down);
            Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, {}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
        }

    private:
        bool Run(const FGame& Game) final
        {
            if (Opening == Ready) return OnPage(Game);
            if (!Settled(40)) return false;
            if (Opening == 0)
            {
                if (Game.Mode->IsCampaignPaused()) PressInSheet(EKeys::Escape);
                if (Game.IsWalking())
                {
                    Game.Press(EKeys::Escape);
                    ++Opening;
                }
            }
            else if (Game.Mode->GetPauseTabForTest() != 0) Game.Mode->StepSettingsTab(*Game.Player, 1);
            else Opening = Ready;
            Wait();
            return false;
        }

        static constexpr int32 Ready = 2;
        int32 Opening = 0;
    };

    class FAnswerOnThePage final : public FOnGraphics
    {
    public:
        explicit FAnswerOnThePage(FAutomationTestBase& InTest) : FOnGraphics(InTest)
        {
            Display = UseDeskForTest(MakeUnique<FPictureDesk>(Picture));
        }
        ~FAnswerOnThePage() override { UseDeskForTest(nullptr); }

    private:
        bool OnPage(const FGame& Game) override
        {
            const auto Is = [this](EPhase Phase) { return Display->GetPhase() == Phase; };
            const auto Question = [&Game] { return Game.Row(KeepTag); };
            switch (Stage)
            {
                case 0:
                {
                    // Nothing has been pressed or clicked on the page yet. As in the original, the first press only opens the row in hand.
                    const auto First = Game.RowInHand();
                    Test.TestTrue(TEXT("The page opens with its first row in hand"), First.IsValid());
                    PressInSheet(EKeys::Down);
                    Test.TestTrue(TEXT("The first press stays on that row"), Game.RowInHand() == First);
                    PressInSheet(EKeys::Down);
                    Test.TestTrue(TEXT("Down goes on to the next row"), Game.RowInHand() && Game.RowInHand() != First);
                    Test.TestFalse(TEXT("With one screen there is no MONITOR row"), Game.Widget(TEXT("FrontRooms.Display.Screen")).IsValid());
                    const auto Size = Game.Row(SizeTag);
                    const auto Apply = Game.Row(ApplyTag);
                    if (!Test.TestTrue(TEXT("The page has RESOLUTION and APPLY DISPLAY"), Size && Apply)) return true;
                    AcceptOn(Apply);
                    Test.TestTrue(TEXT("Without a change APPLY DISPLAY is dead"), Is(EPhase::Idle) && Picture.Shows == 0);
                    Focus(Size);
                    PressInSheet(EKeys::Left);
                    Test.TestTrue(TEXT("Left on RESOLUTION is the next smaller size"), Display->GetDraft().Size == FIntPoint(2560, 1440));
                    PressInSheet(EKeys::BackSpace);
                    Test.TestTrue(TEXT("It has no default to go back to"), Display->GetDraft().Size == FIntPoint(2560, 1440));
                    AcceptOn(Apply);
                    Test.TestTrue(TEXT("Enter on APPLY DISPLAY applies"), Picture.Shows == 1 && Picture.Shown.Size == FIntPoint(2560, 1440));
                    Next();
                    return false;
                }
                case 1:
                    if (Is(EPhase::Applying) || !Settled()) return false;
                    Test.TestTrue(TEXT("The row now asks whether to keep the display"), Is(EPhase::Asking) && Question() &&
                        Question()->HasKeyboardFocus() && Game.Widget(RevertTag) && !Game.Widget(ApplyTag));
                    PressInSheet(EKeys::Enter);
                    Test.TestTrue(TEXT("An early Enter answers nothing"), Is(EPhase::Asking) && Picture.Saved.IsEmpty());
                    for (const FKey& Key : {EKeys::Down, EKeys::Up, EKeys::Tab, EKeys::E, EKeys::SpaceBar, EKeys::BackSpace}) PressInSheet(Key);
                    Test.TestTrue(TEXT("Every other key waits for the answer"), Is(EPhase::Asking) && Game.Mode->GetPauseTabForTest() == 0 &&
                        Question() && Question()->HasKeyboardFocus());
                    Picture.Ahead += 1.;
                    FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Enter,
                        FModifierKeysState(false, false, false, false, true, false, false, false, false), 0, false, 0, 0));
                    Test.TestTrue(TEXT("Alt and Enter ask for another picture and answer nothing"), Is(EPhase::Asking) && Picture.Saved.IsEmpty());
                    PressInSheet(EKeys::Right);
                    Test.TestTrue(TEXT("Right points at REVERT"), Display->bPointsAtRevert);
                    PressInSheet(EKeys::Left);
                    PressInSheet(EKeys::Left);
                    Test.TestFalse(TEXT("Left at KEEP, without going round"), Display->bPointsAtRevert);
                    PressInSheet(EKeys::Enter);
                    Test.TestTrue(TEXT("Enter on KEEP keeps and saves"), Is(EPhase::Idle) && Picture.Saved.Num() == 1);
                    Next();
                    return false;
                case 2:
                    if (!Settled()) return false;
                    Test.TestTrue(TEXT("The row is APPLY DISPLAY again, and still has the focus"),
                        !Question() && Game.Row(ApplyTag) && Game.Row(ApplyTag)->HasKeyboardFocus());
                    ApplySmaller(Game);
                    Next();
                    return false;
                case 3:
                    if (!Is(EPhase::Asking) || !Settled()) return false;
                    PressInSheet(EKeys::Escape);
                    Test.TestTrue(TEXT("Escape takes the display back and leaves the sheet open"),
                        Is(EPhase::Applying) && Picture.Shown.Size == FIntPoint(2560, 1440) && Game.Mode->IsCampaignPaused());
                    Next();
                    return false;
                case 4:
                    if (!Is(EPhase::Idle) || !Settled()) return false;
                    Test.TestEqual(TEXT("What went back is not saved"), Picture.Saved.Num(), 1);
                    Reopen();
                    Next();
                    return false;
                case 5:
                    Click(Game, TEXT("FrontRooms.Graphics.Quality.0"), true);
                    Test.TestEqual(TEXT("Without a question a double click picks a level"), ShadowGroup(), LevelShadows(0));
                    Click(Game, TEXT("FrontRooms.Graphics.Quality.3"));
                    ApplySmaller(Game);
                    Next();
                    return false;
                case 6:
                    if (!Is(EPhase::Asking) || !Settled()) return false;
                    Click(Game, TEXT("FrontRooms.Display.Windowed"));
                    Test.TestTrue(TEXT("A click elsewhere on the page does nothing"),
                        Is(EPhase::Asking) && Display->GetDraft().Mode == EMode::FullScreen);
                    Click(Game, TEXT("FrontRooms.Graphics.Quality.0"), true);
                    Click(Game, TabsTag, true, OnComfort);
                    Test.TestTrue(TEXT("Nor does a double click, on a level or on another page"),
                        Is(EPhase::Asking) && ShadowGroup() == LevelShadows(3) && Game.Mode->GetPauseTabForTest() == 0);
                    Click(Game, KeepTag);
                    Test.TestTrue(TEXT("A click on KEEP counts only after a moment"), Is(EPhase::Asking) && Picture.Saved.Num() == 1);
                    Click(Game, TEXT("FrontRooms.Pause.Frame.Resume"));
                    Test.TestTrue(TEXT("One click on RESUME closes the sheet, and the display goes back"),
                        !Game.Mode->IsCampaignPaused() && Is(EPhase::Applying) && Picture.Shown.Size == FIntPoint(2560, 1440));
                    Next();
                    return false;
                case 7:
                    if (!Is(EPhase::Idle) || !Game.IsWalking()) return false;
                    Test.TestEqual(TEXT("Nothing more was saved"), Picture.Saved.Num(), 1);
                    Reopen();
                    Next();
                    return false;
                case 8:
                    ApplySmaller(Game);
                    Next();
                    return false;
                case 9:
                    if (!Is(EPhase::Asking) || !Settled()) return false;
                    Picture.Ahead += 1.;
                    Click(Game, KeepTag);
                    Test.TestTrue(TEXT("A click on KEEP keeps and saves"),
                        Is(EPhase::Idle) && Picture.Saved.Num() == 2 && Picture.Saved.Last().Size == FIntPoint(1920, 1080));
                    Next();
                    return false;
                case 10:
                    if (!Settled()) return false;
                    Click(Game, TabsTag, true, OnComfort);
                    Test.TestEqual(TEXT("The same double click opens the page once nothing is asked"), Game.Mode->GetPauseTabForTest(), 1);
                    Next();
                    return false;
                default:
                    if (Game.Mode->IsCampaignPaused() && Settled(20))
                    {
                        PressInSheet(EKeys::Escape);
                        Wait();
                    }
                    return Game.IsWalking();
            }
        }

        static void ApplySmaller(const FGame& Game)
        {
            Focus(Game.Row(SizeTag));
            PressInSheet(EKeys::Left);
            AcceptOn(Game.Row(ApplyTag));
        }

        static int32 ShadowGroup() { return Scalability::GetQualityLevels().ShadowQuality; }
        static int32 LevelShadows(int32 Level)
        {
            return FrontRoomsGraphicsLevels::Groups(Level, FrontRoomsGraphicsLevels::TracesByDefault()).ShadowQuality;
        }

        static constexpr const TCHAR* TabsTag = TEXT("FrontRooms.Pause.Frame.Tabs");
        /** Where COMFORT stands in the line of the pages. */
        const FVector2D OnComfort{.4, .5};
        static constexpr const TCHAR* SizeTag = TEXT("FrontRooms.Display.Size");
        static constexpr const TCHAR* ApplyTag = TEXT("FrontRooms.Display.Apply");
        static constexpr const TCHAR* KeepTag = TEXT("FrontRooms.Display.Keep");
        static constexpr const TCHAR* RevertTag = TEXT("FrontRooms.Display.Revert");
        FPicture Picture;
        FDisplay* Display = nullptr;
    };

    /** Every size a player can choose, and a screen with small pixels, shows the same sheet: a row takes the same part of the height. */
    class FSheetSize final : public FOnGraphics
    {
    public:
        explicit FSheetSize(FAutomationTestBase& InTest) : FOnGraphics(InTest), First(GSystemResolution.ResX, GSystemResolution.ResY)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsSheetShots="), Shots);
        }

    private:
        bool OnPage(const FGame& Game) override
        {
            struct FView
            {
                FIntPoint Size;
                float Density;
            };
            static const FView Views[] = {
                {{1280, 720}, 1.f}, {{1920, 1080}, 1.f}, {{2560, 1440}, 1.f}, {{3840, 2160}, 1.f}, {{3840, 2160}, 1.5f}, {{2560, 1600}, 1.25f},
                {{5120, 2880}, 2.f}};
            if (Stage == UE_ARRAY_COUNT(Views))
            {
                if (bAsked) return !FScreenshotRequest::IsScreenshotRequested();
                Game.Window->SetDPIScaleFactor(1.f);
                Show(First);
                return bAsked = true;
            }
            const auto& [Size, Density] = Views[Stage];
            if (!bAsked)
            {
                Game.Window->SetDPIScaleFactor(Density);
                Show(Size);
                bAsked = true;
                return false;
            }
            if (Game.Viewport->Viewport->GetSizeXY() != Size && !Settled(200)) return false;
            if (!Settled(30)) return false;
            const FString Name = FString::Printf(TEXT("%dx%d at %.0f%%"), Size.X, Size.Y, Density * 100.f);
            Test.TestTrue(Name + TEXT(": the picture has the size"), Game.Viewport->Viewport->GetSizeXY() == Size);
            const auto Row = Game.Row(TEXT("FrontRooms.Graphics.Quality.0"));
            if (!Test.TestTrue(Name + TEXT(": the page is there"), Row.IsValid())) return true;
            const float Share = Row->GetTickSpaceGeometry().GetAbsoluteSize().Y / float(Size.Y) * 1080.f;
            const float Width = Size.X * 9.f / (Size.Y * 16.f);
            Test.TestTrue(FString::Printf(TEXT("%s: a row is 48 lines of 1080 high (%.1f)"), *Name, Share),
                FMath::IsNearlyEqual(Share, 48.f * FMath::Sqrt(Width), 1.f));
            if (!Shots.IsEmpty())
                FScreenshotRequest::RequestScreenshot(Shots / FString::Printf(TEXT("sheet-%dx%d-%.0f.png"), Size.X, Size.Y, Density * 100.f), true, false);
            bAsked = false;
            Next();
            return false;
        }

        static void Show(FIntPoint Size)
        {
            GSystemResolution.bForceRefresh = true;
            UGameUserSettings::RequestResolutionChange(Size.X, Size.Y, EWindowMode::Windowed, false);
        }

        const FIntPoint First;
        FString Shots;
        bool bAsked = false;
    };

    /** The computer's own desk: what it writes for the next start, and what a trial leaves behind. */
    class FOwnDesk final : public FCampaignStages
    {
    public:
        explicit FOwnDesk(FAutomationTestBase& InTest)
            : FCampaignStages(InTest), Settings(*GEngine->GetGameUserSettings()), Desk(MakeDeskForTest()),
              Before{Settings.GetScreenResolution(), Settings.GetFullscreenMode(), Settings.GetDisplayID(), Settings.GetDisplayIndex()} {}

        ~FOwnDesk() override
        {
            Settings.SetScreenResolution(Before.Size);
            Settings.SetFullscreenMode(Before.Mode);
            Settings.SetDisplayProperties(Before.Screen, Before.Index);
            Settings.ConfirmVideoMode();
            Settings.SaveSettings();
        }

    private:
        bool Run(const FGame& Game) override
        {
            switch (Stage)
            {
                case 0:
                {
                    Screens = Desk->Screens();
                    const auto Found = Desk->Shown(Screens);
                    if (!Test.TestTrue(TEXT("The computer has a screen, and the game is on it"), Found && Screens.IsValidIndex(Found->Screen)))
                        return true;
                    Start = *Found;
                    for (const FScreen& Screen : Screens)
                        Test.AddInfo(FString::Printf(TEXT("%s: %dx%d, room for a window of %dx%d, %d sizes from the driver"), *Screen.Name,
                            Screen.Native.X, Screen.Native.Y, Screen.Room.X, Screen.Room.Y, Screen.Listed.Num()));
                    bWindow = Game.HasSystemWindow();
                    Test.TestTrue(TEXT("The desktop's size is that of the first screen"), DesktopSize().X > 0 && (!bWindow ||
                        Screens.ContainsByPredicate([](const FScreen& Screen) { return Screen.Native == DesktopSize(); })));
                    if (bWindow) Test.TestTrue(TEXT("Its driver lists sizes for a full screen"), !Screens[Start.Screen].Listed.IsEmpty());
                    else Test.AddInfo(TEXT("This run draws into nothing: window modes and the driver's sizes are not looked at."));

                    Trial = {Start.Screen, EMode::Windowed, Start.Size == FIntPoint(1280, 720) ? FIntPoint(960, 540) : FIntPoint(1280, 720)};
                    Desk->Show(Trial, Screens[Trial.Screen]);
                    Next();
                    return false;
                }
                case 1:
                {
                    const auto Found = Desk->Shown(Screens);
                    const bool bThere = Found && (bWindow ? *Found == Trial : Found->Size == Trial.Size);
                    if (!bThere && !Settled(120)) return false;
                    Test.TestTrue(TEXT("The game's picture has the size asked for"), bThere);
                    if (bWindow) Test.TestTrue(TEXT("The engine writes a trial into its own settings"), Settings.GetScreenResolution() == Trial.Size);
                    Desk->HoldSaved();
                    Test.TestTrue(TEXT("The desk takes it out again, so that a game which quits now saves the picture from before"),
                        Settings.GetScreenResolution() == Before.Size && Settings.GetFullscreenMode() == Before.Mode &&
                        Settings.GetLastConfirmedScreenResolution() == Before.Size);
                    Desk->Show(Start, Screens[Start.Screen]);
                    Next();
                    return false;
                }
                case 2:
                {
                    const auto Found = Desk->Shown(Screens);
                    if ((!Found || Found->Size != Start.Size) && !Settled(120)) return false;
                    Test.TestTrue(TEXT("The first size comes back"), Found && Found->Size == Start.Size);
                    Desk->DropTrial();
                    Test.TestTrue(TEXT("After the trial the settings hold what they held before"),
                        Settings.GetScreenResolution() == Before.Size && Settings.GetFullscreenMode() == Before.Mode &&
                        Settings.GetDisplayID() == Before.Screen && Settings.GetDisplayIndex() == Before.Index);

                    const FScreen& Screen = Screens[Start.Screen];
                    Desk->Save({Start.Screen, EMode::Windowed, {1600, 900}}, Screen);
                    Test.TestTrue(TEXT("A kept window is in the settings file on the disk"),
                        SavedInt(EngineSection, TEXT("ResolutionSizeX")) == 1600 && SavedInt(EngineSection, TEXT("ResolutionSizeY")) == 900 &&
                        SavedInt(EngineSection, TEXT("FullscreenMode")) == int32(EWindowMode::Windowed) &&
                        SavedInt(EngineSection, TEXT("DisplayIndex")) == Start.Screen && SavedText(EngineSection, TEXT("DisplayID")).Get(FString()) == Screen.Id);
                    Test.TestTrue(TEXT("So is its size, for the next change from full screen"), MakeDeskForTest()->LastWindow() == FIntPoint(1600, 900) &&
                        SavedInt(TEXT("FrontRooms.Display"), TEXT("WindowWidth")) == 1600 && SavedInt(TEXT("FrontRooms.Display"), TEXT("WindowHeight")) == 900);

                    Desk->Save({Start.Screen, EMode::FullScreen, Screen.Native}, Screen);
                    Test.TestTrue(TEXT("The screen's own size is a window without a frame"),
                        SavedInt(EngineSection, TEXT("FullscreenMode")) == int32(EWindowMode::WindowedFullscreen));
                    Desk->Save({Start.Screen, EMode::FullScreen, Screen.Native / 2}, Screen);
                    Test.TestTrue(TEXT("Fewer pixels switch the screen itself"),
                        SavedInt(EngineSection, TEXT("FullscreenMode")) == int32(EWindowMode::Fullscreen));
                    Test.TestTrue(TEXT("The last window is still known"), Desk->LastWindow() == FIntPoint(1600, 900));
                    return true;
                }
            }
            return true;
        }

        struct FVideo
        {
            FIntPoint Size;
            EWindowMode::Type Mode;
            FString Screen;
            int32 Index;
        };

        UGameUserSettings& Settings;
        TUniquePtr<IDesk> Desk;
        const FVideo Before;
        const FKeepInt Width{TEXT("FrontRooms.Display"), TEXT("WindowWidth")};
        const FKeepInt Height{TEXT("FrontRooms.Display"), TEXT("WindowHeight")};
        TArray<FScreen> Screens;
        FSetup Start, Trial;
        bool bWindow = false;
    };

    /** The player's HDR values, put back after the test. */
    class FKeepHdr
    {
    public:
        FKeepHdr() : bSupported(GRHISupportsHDROutput), bOn(GEngine->GetGameUserSettings()->IsHDREnabled()),
            Peak(FrontRoomsHdrSettings::Peak()), White(GEngine->GetGameUserSettings()->GetHDRPaperWhiteNits()) {}
        ~FKeepHdr()
        {
            FrontRoomsHdrSettings::SetScreenForTest({});
            FrontRoomsHdrSettings::SetPeak(Peak);
            FrontRoomsHdrSettings::SetPaperWhite(FMath::RoundToInt32(White));
            FrontRoomsHdrSettings::SetOn(bOn);
            GRHISupportsHDROutput = bSupported;
        }

        /** As if the screen had just been switched to HDR in Windows, or back. */
        static void Switch(bool bHdr)
        {
            GRHISupportsHDROutput = bHdr;
            FrontRoomsHdrSettings::SetScreenForTest(bHdr);
        }

    private:
        const bool bSupported, bOn;
        const int32 Peak;
        const float White;
    };

    class FHdrRows final : public FOnGraphics
    {
    public:
        using FOnGraphics::FOnGraphics;

    private:
        bool OnPage(const FGame& Game) override
        {
            using namespace FrontRoomsHdrSettings;
            const auto Row = [&Game](const TCHAR* Tag) { return Game.Row(Tag); };
            auto& Settings = *GEngine->GetGameUserSettings();
            switch (Stage)
            {
                case 0:
                    Keep.Switch(false);
                    SetOn(false);
                    Next();
                    return false;
                case 1:
                    if (!Settled()) return false;
                    if (!Test.TestTrue(TEXT("The page has HDR DISPLAY"), Row(SwitchTag).IsValid())) return true;
                    Test.TestTrue(TEXT("Its two values show only while HDR is on"), !Row(PeakTag) && !Row(WhiteTag));
                    Focus(Row(SwitchTag));
                    PressInSheet(EKeys::Right);
                    Test.TestFalse(TEXT("On a screen that is not in HDR the switch does nothing"), Settings.IsHDREnabled() || IsOn());
                    Keep.Switch(true);
                    PressInSheet(EKeys::Right);
                    Test.TestTrue(TEXT("On an HDR screen it turns HDR on, and the file has it"),
                        IsOn() && SavedText(EngineSection, TEXT("bUseHDRDisplayOutput")).Get(FString()) == TEXT("True"));
                    Next();
                    return false;
                case 2:
                    if (!Settled()) return false;
                    if (!Test.TestTrue(TEXT("PEAK BRIGHTNESS and PAPER WHITE appear"), Row(PeakTag) && Row(WhiteTag))) return true;
                    Focus(Row(PeakTag));
                    PressInSheet(EKeys::BackSpace);
                    Test.TestTrue(TEXT("AUTO asks the screen for its peak"), Peak() == AutoPeak && !Console(TEXT("r.HDR.Display.OverrideOSMaxLuminance")));
                    PressInSheet(EKeys::Right);
                    PressInSheet(EKeys::Right);
                    Test.TestTrue(TEXT("A chosen peak is saved and reaches the renderer"), Peak() == 600 &&
                        SavedInt(EngineSection, TEXT("HDRDisplayOutputNits")) == 600 &&
                        SavedText(EngineSection, TEXT("bUseHDRDisplayCalibration")).Get(FString()) == TEXT("True") &&
                        Console(TEXT("r.HDR.Display.OverrideOSMaxLuminance")) == 1 && Console(TEXT("r.HDR.Display.MaxLuminance")) == 600);
                    Focus(Row(WhiteTag));
                    PressInSheet(EKeys::BackSpace);
                    Test.TestTrue(TEXT("PAPER WHITE starts at 300"), PaperWhite() == 300 && Console(TEXT("r.HDR.PaperWhite")) == 300);
                    PressInSheet(EKeys::Left);
                    PressInSheet(EKeys::Left);
                    Test.TestTrue(TEXT("A chosen paper white is saved and reaches the renderer"), PaperWhite() == 260 &&
                        SavedInt(EngineSection, TEXT("HDRPaperWhiteNits")) == 260 && Console(TEXT("r.HDR.PaperWhite")) == 260);

                    Settings.LoadSettings(true);
                    Test.TestTrue(TEXT("All three are read back after a restart"), Settings.IsHDREnabled() && Peak() == 600 && PaperWhite() == 260);
                    Keep.Switch(false);
                    Test.TestTrue(TEXT("HDR switched off in Windows: the game sends SDR and keeps the wish"), !IsOn() && Settings.IsHDREnabled());
                    Next();
                    return false;
                case 3:
                    if (!Settled()) return false;
                    Test.TestTrue(TEXT("Its values leave the page, and HDR DISPLAY takes the focus"), !Row(PeakTag) && !Row(WhiteTag) &&
                        Row(SwitchTag) && Row(SwitchTag)->HasAnyUserFocus());
                    PressInSheet(EKeys::Escape);
                    Next();
                    return false;
                default:
                    if (Game.Mode->IsCampaignPaused() && Settled(20))
                    {
                        PressInSheet(EKeys::Escape);
                        Wait();
                    }
                    return Game.IsWalking();
            }
        }

        static int32 Console(const TCHAR* Name) { return IConsoleManager::Get().FindConsoleVariable(Name)->GetInt(); }

        static constexpr const TCHAR* SwitchTag = TEXT("FrontRooms.Display.HDR");
        static constexpr const TCHAR* PeakTag = TEXT("FrontRooms.Display.Peak.0");
        static constexpr const TCHAR* WhiteTag = TEXT("FrontRooms.Display.PaperWhite");
        FKeepHdr Keep;
    };

    /** A window's picture, with another paper white. */
    class FPaperTarget final : public FRenderTarget
    {
    public:
        FPaperTarget(const FRenderTarget& InWindow, float InWhite) : Window(InWindow), White(InWhite) {}

        const FTextureRHIRef& GetRenderTargetTexture() const override { return Window.GetRenderTargetTexture(); }
        FRDGTextureRef GetRenderTargetTexture(FRDGBuilder& GraphBuilder) const override { return Window.GetRenderTargetTexture(GraphBuilder); }
        FUnorderedAccessViewRHIRef GetRenderTargetUAV() const override { return Window.GetRenderTargetUAV(); }
        const FTextureRHIRef& GetShaderResourceTexture() const override { return Window.GetShaderResourceTexture(); }
        FIntPoint GetSizeXY() const override { return Window.GetSizeXY(); }
        float GetDisplayGamma() const override { return Window.GetDisplayGamma(); }
        EDisplayColorGamut GetDisplayColorGamut() const override { return Window.GetDisplayColorGamut(); }
        EDisplayOutputFormat GetDisplayOutputFormat() const override { return Window.GetDisplayOutputFormat(); }
        bool GetSceneHDREnabled() const override { return Window.GetSceneHDREnabled(); }
        float GetMinimumLuminanceInNits() const override { return Window.GetMinimumLuminanceInNits(); }
        float GetMaximumLuminanceInNits() const override { return Window.GetMaximumLuminanceInNits(); }
        float GetMaximumFullFrameLuminanceInNits() const override { return Window.GetMaximumFullFrameLuminanceInNits(); }
        float GetHDRPaperWhiteInNits() const override { return White; }
        const UE::Color::FColorSpace& GetLimitingColorSpace() const override { return Window.GetLimitingColorSpace(); }
        FRHIGPUMask GetGPUMask(FRHICommandListImmediate& RHICmdList) const override { return Window.GetGPUMask(RHICmdList); }

    private:
        const FRenderTarget& Window;
        const float White;
    };

    /**
     * Draws with the paper white that the engine gives a window on a real HDR screen. The signal that a test can ask for always
     * comes with the engine's own 203 nits, whatever the player chose.
     */
    class FPaperView final : public FSceneViewExtensionBase
    {
    public:
        explicit FPaperView(const FAutoRegister& Register) : FSceneViewExtensionBase(Register) {}

        void SetupViewFamily(FSceneViewFamily& Family) override
        {
            if (!Family.RenderTarget || !Family.RenderTarget->GetSceneHDREnabled()) return;
            FHDRMetaData Screen;
            HDRGetMetaDataForWindow(Screen, FVector2D::ZeroVector, FVector2D(Family.RenderTarget->GetSizeXY()), nullptr);
            // The render thread may still be at one of the frames before, so they all stay.
            Targets.Add(MakeUnique<FPaperTarget>(*Family.RenderTarget, Screen.HDRPaperWhiteInNits));
            Family.RenderTarget = Targets.Last().Get();
        }
        void SetupView(FSceneViewFamily&, FSceneView&) override {}
        void BeginRenderViewFamily(FSceneViewFamily&) override {}

    private:
        TArray<TUniquePtr<FPaperTarget>> Targets;
    };

    /**
     * The picture on an ordinary screen after HDR values changed in the running game. The engine builds one of its color curves for
     * a screen without any light then, which once turned the whole picture black.
     */
    class FSdrAfterHdr final : public FCampaignStages
    {
    public:
        explicit FSdrAfterHdr(FAutomationTestBase& InTest) : FCampaignStages(InTest)
        {
            Drawn = UGameViewportClient::OnViewportRendered().AddRaw(this, &FSdrAfterHdr::Read);
            // Windows takes the signal for a window only where the screen is in HDR.
            Test.AddExpectedMessagePlain(TEXT("unable to set color space"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, -1);
        }

        ~FSdrAfterHdr() override
        {
            UGameViewportClient::OnViewportRendered().Remove(Drawn);
            Middle->Set(MiddleBefore, ECVF_SetByCode);
            SendPQ(false);
            if (auto* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr)
                if (auto* Player = World->GetFirstPlayerController()) Player->SetPause(false);
        }

    private:
        /** What a picture is like, in 16 by 9 fields, so that grain and dust do not count. */
        struct FLook
        {
            TArray<float> Fields;
            float Mean = 0.f, Brightest = 0.f;
        };

        struct FChange
        {
            const TCHAR* Name;
            TFunction<void()> Do;
            bool bHdr = false;
            /** At least so many times the light of the change before. */
            float Brighter = 0.f;
        };

        void Read(FViewport* Viewport)
        {
            if (!bWanted || !Viewport) return;
            TArray<FLinearColor> Pixels;
            const FIntPoint Size = Viewport->GetRenderTargetTextureSizeXY();
            if (!GetViewportScreenShotHDR(Viewport, Pixels, FIntRect(FIntPoint::ZeroValue, Size)) || Pixels.Num() != Size.X * Size.Y) return;
            bWanted = false;
            bReadHdr = Viewport->GetSceneHDREnabled();
            // In HDR one is 80 nits here; in SDR it is the screen's white.
            if (bReadHdr) ConvertPixelDataToSCRGB(Pixels, Viewport->GetDisplayOutputFormat());

            Look = {};
            Look.Fields.Init(0.f, 16 * 9);
            for (int32 Y = 0; Y < Size.Y; ++Y)
                for (int32 X = 0; X < Size.X; ++X)
                {
                    const FLinearColor& Pixel = Pixels[Y * Size.X + X];
                    const float Light = bReadHdr ? 80.f * (.2126f * Pixel.R + .7152f * Pixel.G + .0722f * Pixel.B) :
                        (Pixel.R + Pixel.G + Pixel.B) / 3.f;
                    Look.Fields[(Y * 9 / Size.Y) * 16 + X * 16 / Size.X] += Light;
                    Look.Brightest = FMath::Max(Look.Brightest, Light);
                }
            for (float& Field : Look.Fields)
            {
                Field *= 16.f * 9.f / Pixels.Num();
                Look.Mean += Field / (16 * 9);
            }
        }

        static float Apart(const FLook& A, const FLook& B)
        {
            float Most = 0.f;
            for (int32 Index = 0; Index < A.Fields.Num(); ++Index) Most = FMath::Max(Most, FMath::Abs(A.Fields[Index] - B.Fields[Index]));
            return Most;
        }

        /** Makes the engine send this window the signal of an HDR screen, although none is there. */
        static void SendPQ(bool bOn)
        {
            const auto Window = GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
            void* const Handle = Window && Window->GetNativeWindow() ? Window->GetNativeWindow()->GetOSWindowHandle() : nullptr;
            if (!Handle) return;
            if (bOn) HDRAddCustomMetaData(Handle, EDisplayOutputFormat::HDR_ACES_1000nit_ST2084, EDisplayColorGamut::Rec2020_D65, true);
            else HDRRemoveCustomMetaData(Handle);
        }

        bool Run(const FGame& Game) override
        {
            using namespace FrontRoomsHdrSettings;
            if (!bUnderLamp)
            {
                // Among the nearest lamps the strongest one is no dim one, and does not flicker right now.
                auto Lamps = BurningLamps<ULocalLightComponent>(Game);
                if (!Test.TestFalse(TEXT("A lamp of the maze burns"), Lamps.IsEmpty())) return true;
                Lamps.SetNum(FMath::Min(Lamps.Num(), 12));
                Lamp = *Algo::MaxElementBy(Lamps, [](const ULocalLightComponent* Light) { return Light->Intensity; });
                Strength = Lamp->Intensity;
                StandUnder(Game, Lamp->GetComponentLocation());
                // The screen of this computer may be in HDR itself, so the test starts without it.
                Keep.Switch(false);
                bUnderLamp = true;
                Wait();
                return false;
            }
            if (Changes.IsEmpty())
            {
                if (!Settled(60) || (Lamp.IsValid() && Lamp->Intensity < .9f * Strength)) return false;
                Wait();
                // Everything stands still but the grain.
                Game.Player->SetPause(true);
                Changes = {
                    {TEXT("nothing"), [] {}},
                    {TEXT("peak 600"), [] { SetPeak(600); }},
                    {TEXT("peak 2000"), [] { SetPeak(2000); }},
                    {TEXT("peak AUTO"), [] { SetPeak(AutoPeak); }},
                    {TEXT("paper white 80"), [] { SetPaperWhite(80); }},
                    {TEXT("paper white 400"), [] { SetPaperWhite(400); }},
                    {TEXT("middle gray 10.5 nits, the change that turned it black"), [this] { Middle->Set(10.5f, ECVF_SetByCode); }},
                    {TEXT("middle gray back"), [this] { Middle->Set(MiddleBefore, ECVF_SetByCode); }},
                    {TEXT("HDR wished for on an SDR screen"), [] { SetOn(true); }},
                    {TEXT("HDR on, peak 400"), [this] { Keep.Switch(true); SetPeak(400); SetOn(true); SendPQ(true); }, true},
                    {TEXT("HDR on, peak 1500"), [] { SetPeak(1500); }, true},
                    {TEXT("HDR on, paper white 200"), [] { SetPaperWhite(200); }, true},
                    {TEXT("HDR on, paper white 400"), [] { SetPaperWhite(400); }, true, 1.5f},
                    {TEXT("HDR switched off in Windows"), [this] { SendPQ(false); Keep.Switch(false); SetPeak(AutoPeak); }},
                    {TEXT("HDR switched on in Windows again"), [this] { Keep.Switch(true); SetPeak(AutoPeak); SendPQ(true); }, true},
                    {TEXT("HDR switched off in the game"), [] { SetOn(false); SendPQ(false); }}};
            }
            if (Stage == Changes.Num()) return true;
            const FChange& Change = Changes[Stage];
            if (!bDone)
            {
                Change.Do();
                bDone = true;
                return false;
            }
            // The eye of the camera and the temporal filter need a moment.
            if (!Settled(60)) return false;
            if (!bAsked)
            {
                bAsked = bWanted = true;
                return false;
            }
            if (bWanted) return false;
            bAsked = bDone = false;

            // The engine binds the signal to a window of the system's.
            if (Change.bHdr && (!WITH_EDITOR || !Game.HasSystemWindow()))
            {
                Test.AddInfo(FString::Printf(TEXT("%s: this program or this run cannot send an HDR signal without such a screen"), Change.Name));
                Next();
                return false;
            }
            Test.TestEqual(FString::Printf(TEXT("%s: the signal"), Change.Name), bReadHdr, Change.bHdr);
            if (Stage == 0)
            {
                First = Look;
                Test.TestTrue(TEXT("The view has light in it"), First.Mean > .02f);
            }
            if (Change.bHdr)
            {
                Test.AddInfo(FString::Printf(TEXT("%s: %.0f nits at the brightest, %.1f on average"), Change.Name, Look.Brightest, Look.Mean));
                Test.TestTrue(FString::Printf(TEXT("%s: the picture has light in it"), Change.Name), Look.Mean > 1.f);
                Test.TestTrue(FString::Printf(TEXT("%s: a lamp is brighter than any SDR white"), Change.Name), Look.Brightest > 100.f);
                if (Peak() != AutoPeak)
                    Test.TestTrue(FString::Printf(TEXT("%s: nothing is brighter than the peak"), Change.Name), Look.Brightest <= Peak() * 1.03f);
                Test.TestTrue(FString::Printf(TEXT("%s: the picture is so much brighter than the one before"), Change.Name),
                    Look.Mean >= Before * Change.Brighter);
                Before = Look.Mean;
            }
            else
            {
                const float Off = Apart(First, Look);
                Test.AddInfo(FString::Printf(TEXT("%s: mean %.4f, the field that differs most is %.4f off"), Change.Name, Look.Mean, Off));
                Test.TestTrue(FString::Printf(TEXT("%s: the picture is the same as before"), Change.Name), Off < .02f);
            }
            Next();
            return false;
        }

        FKeepHdr Keep;
        const TSharedRef<FPaperView, ESPMode::ThreadSafe> Paper = FSceneViewExtensions::NewExtension<FPaperView>();
        TWeakObjectPtr<ULocalLightComponent> Lamp;
        float Strength = 0.f;
        bool bUnderLamp = false;
        IConsoleVariable* const Middle = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HDR.Display.MidLuminance"));
        const float MiddleBefore = Middle->GetFloat();
        FDelegateHandle Drawn;
        TArray<FChange> Changes;
        FLook Look, First;
        float Before = 0.f;
        bool bWanted = false, bAsked = false, bDone = false, bReadHdr = false;
    };
}

namespace FrontRoomsDisplayPlayTest
{
    template<typename FCommand>
    bool Play(FAutomationTestBase& Test)
    {
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCommand>(Test));
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDisplayPageTest, "FrontRooms.Settings.Play.DisplayRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsDisplayPageTest::RunTest(const FString&) { return FrontRoomsDisplayPlayTest::Play<FrontRoomsDisplayPlayTest::FAnswerOnThePage>(*this); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSheetSizeTest, "FrontRooms.Settings.Play.SheetSize",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsSheetSizeTest::RunTest(const FString&) { return FrontRoomsDisplayPlayTest::Play<FrontRoomsDisplayPlayTest::FSheetSize>(*this); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDisplaySavedTest, "FrontRooms.Display.SavedChoice",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsDisplaySavedTest::RunTest(const FString&) { return FrontRoomsDisplayPlayTest::Play<FrontRoomsDisplayPlayTest::FOwnDesk>(*this); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsHdrRowsTest, "FrontRooms.Settings.Play.HdrRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsHdrRowsTest::RunTest(const FString&) { return FrontRoomsDisplayPlayTest::Play<FrontRoomsDisplayPlayTest::FHdrRows>(*this); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSdrAfterHdrTest, "FrontRooms.Display.SdrAfterHdr",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsSdrAfterHdrTest::RunTest(const FString&) { return FrontRoomsDisplayPlayTest::Play<FrontRoomsDisplayPlayTest::FSdrAfterHdr>(*this); }
#endif
