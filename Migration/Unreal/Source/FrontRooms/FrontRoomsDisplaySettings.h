#pragma once

#include "FrontRoomsDesktopSettingsRows.h"
#include "FrontRoomsDisplayRules.h"

struct FPointerEvent;
namespace FrontRoomsDesktopSettingsPrompt { struct FState; }

/**
 * The DISPLAY rows: which screen, the whole of it or a window, and how many pixels. They edit a draft, and nothing changes before
 * APPLY DISPLAY. The same row then asks whether to keep the new picture. Without an answer in time, or when the sheet closes, the
 * old picture comes back, so a choice the screen cannot show never locks the player out.
 */
namespace FrontRoomsDisplaySettings
{
    using FrontRoomsDisplayRules::EMode;
    using FrontRoomsDisplayRules::FScreen;
    using FrontRoomsDisplayRules::FSetup;

    /** The computer's screens, and the game's picture on them. */
    class IDesk
    {
    public:
        virtual ~IDesk() = default;
        virtual double Now() const = 0;
        virtual TArray<FScreen> Screens() const = 0;
        /** The picture now. Nothing while it cannot be told. INDEX_NONE as its screen when this list no longer fits the computer. */
        virtual TOptional<FSetup> Shown(TConstArrayView<FScreen> Known) const = 0;
        /** Starts to change the picture, which takes a few frames. */
        virtual void Show(const FSetup& Setup, const FScreen& Screen) = 0;
        /** Keeps the picture for the next start of the game. */
        virtual void Save(const FSetup& Setup, const FScreen& Screen) = 0;
        /** Every frame of a trial: whatever the game saves meanwhile, even while it quits, is still the picture from before it. */
        virtual void HoldSaved() = 0;
        /** After a trial that was not kept. */
        virtual void DropTrial() = 0;
        /** The size of the last window, or zero. */
        virtual FIntPoint LastWindow() const = 0;
        /** Where a window stands among the screens. Nothing for a full screen. */
        virtual TOptional<FIntPoint> Place() const { return {}; }
        virtual void PutAt(FIntPoint) {}
    };

    enum class EPhase : uint8 { Idle, Applying, Asking };

    class FDisplay
    {
    public:
        /** With bInWatch, a window that the player drags, or Alt and Enter, is noticed and kept as well. */
        FDisplay(TUniquePtr<IDesk> InDesk, bool bInWatch);

        void OpenSheet();
        /** Drops the draft. An open question goes back, and so does a picture that is still on its way. */
        void CloseSheet();
        /** Every frame. */
        void Tick();

        EPhase GetPhase() const { return Phase; }
        const TArray<FScreen>& GetScreens() const { return Screens; }
        const FSetup& GetDraft() const { return Draft; }
        const FSetup& GetShown() const { return Shown; }

        bool CanStepScreen(int32 By) const;
        void StepScreen(int32 By);
        void SetMode(EMode Mode);
        bool CanStepSize(int32 By) const { return NextSize(By).IsSet(); }
        void StepSize(int32 By);

        bool CanApply() const;
        void Apply();
        /** Whether the question has stood long enough to be read. */
        bool CanAnswer() const;
        void Keep();
        bool CanRevert() const;
        void Revert();
        int32 SecondsLeft() const;

        /** The answer that Enter gives: REVERT, or KEEP. */
        bool bPointsAtRevert = false;

    private:
        void ListScreens();
        TOptional<FSetup> Read();
        void Watch();
        bool WasMovedOff(const FSetup& Found);
        void Start(bool bBack);
        void Rest(const FSetup& At);
        TOptional<FIntPoint> NextSize(int32 By) const;

        TUniquePtr<IDesk> Desk;
        TArray<FScreen> Screens;
        FSetup Shown, Draft, Before, Target, Glimpsed;
        TOptional<FIntPoint> BeforeAt;
        /** A full screen that the system moved, once it has been told to fill its new screen. */
        TOptional<FSetup> Moved;
        FIntPoint LastWindow = FIntPoint::ZeroValue;
        EPhase Phase = EPhase::Idle;
        double Since = 0., NextLook = 0.;
        int32 SeenThere = 0;
        bool bWatch = false, bSheetOpen = false, bGoingBack = false, bGoBackOnceThere = false;
    };

    /** At the start of the game, and again whenever the rows are needed. Does nothing in the editor, whose windows are its own. */
    void Start();
    void AppendRows(TSharedRef<FrontRoomsDesktopSettingsRows::FFocus> Focus, TArray<TSharedRef<SWidget>>& Rows);
    void OpenSheet();
    void CloseSheet();

    /** The player's own desktop on the first screen, also while the game has switched that screen to fewer pixels. */
    FIntPoint DesktopSize();

    /** While the picture changes or waits for its answer, the sheet belongs to the question: its keys, its clicks and the prompt line. */
    bool IsAsking();
    enum class EKeyUse : uint8 { None, Used, ClosesSheet };
    EKeyUse UseKey(const FKeyEvent& Event, const FKey& PadAccept, const FKey& PadBack);
    bool AllowsClick(const FPointerEvent& Event);
    void HoldFocus(uint32 User);
    void ReadPrompt(FrontRoomsDesktopSettingsPrompt::FState& State);

#if WITH_DEV_AUTOMATION_TESTS
    /** Puts the rows on another desk. Without one, back on the computer's own. */
    FDisplay* UseDeskForTest(TUniquePtr<IDesk> Desk);
    /** The computer's own desk, to see what it writes. */
    TUniquePtr<IDesk> MakeDeskForTest();
#endif
}
