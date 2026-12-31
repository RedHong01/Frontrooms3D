using System;
using System.Collections.Generic;
using UnityEngine;

#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
using UnityEngine.InputSystem.EnhancedTouch;
using EnhancedTouch = UnityEngine.InputSystem.EnhancedTouch.Touch;
using InputTouchPhase = UnityEngine.InputSystem.TouchPhase;
#endif

/// <summary>
/// What the touch layer needs from the game: the desktop settings rows (shown
/// beside the touch rows), the pause card's meta line and the caught card.
/// FrontRooms3DGame implements it (FrontRooms3DGame.Mobile.cs).
/// </summary>
public interface IFrontRoomsTouchHost
{
    int GameSettingCount { get; }
    string GameSettingSection(int index);
    string GameSettingLabel(int index);
    string GameSettingValue(int index);
    bool GameSettingStepped(int index);
    void StepGameSetting(int index, int direction);
    string PauseMeta { get; }
    FrontRoomsTouchCaught CaughtStats { get; }
    /// <summary>The camera whose frame freezes under the pause frost (the world only, no HUD).</summary>
    Camera BackdropCamera { get; }
    /// <summary>This run's Relay has left Dormant at least once (X2: SLOW · UNHEARD only retires after the release).</summary>
    bool RelayEverReleased { get; }
    /// <summary>This frame is a real creep: playing, the slow gait, not winded, the body moving ≥ 0.5 m/s (X2 §3.4).</summary>
    bool CreepCounts { get; }
    /// <summary>Adds the HUD's top band and captions in touch points (the zone block, the key panel's fixed place,
    /// the Relay readout, the captions strip): the stick's slot words never draw over them (X2 §3.3).</summary>
    void HudKeepOut(List<Rect> into);
}

/// <summary>The caught card's numbers.</summary>
public struct FrontRoomsTouchCaught
{
    public int Seconds, Zones, Tier, Keys, DoorsBroken;
    public string Where;
    /// <summary>TR5, the alarm log (FrontRooms3DGame.CaughtCause.Lines()): why it came, how it found the player, what next, the
    /// known ones in that order and already through FrontRoomsLanguage.T; null or empty when none is known.</summary>
    public string[] Alarm;
}

/// <summary>
/// The touch input state machine (Documentation/TOUCH_CONTROLS.md §2, §9).
///
/// Every touch is converted to points (origin bottom-left) and tested against
/// <see cref="FrontRoomsTouchLayout"/>, the same layout the view draws from, so
/// a control is pressed exactly where it is drawn on every phone and tablet.
/// Each frame it publishes one <see cref="FrontRoomsInput.FrameSnapshot"/>
/// before the game updates (execution order −500).
///
/// It runs only while <see cref="FrontRoomsHandheld.Active"/>: iOS / Android
/// players, or the Editor touch preview and harness. Mac, Windows and WebGL
/// players compile the touch code out.
/// </summary>
[DefaultExecutionOrder(-500)]
public sealed class FrontRoomsTouchControls : MonoBehaviour
{
    public enum MenuState { Title, Playing, Paused, Settings, Caught, Inspect }

    // Unlock and Examine are appended (HUD key B touch contract T-1 / T-2), so the earlier values keep their numbers.
    // Hide and Leave (交互设计 · 躲藏, 2026-12-17): a hide spot, and the way out of one (FrontRooms3DGame.Hide.cs).
    public enum UseKind { Hidden, Open, Shut, Take, Locked, Hold, Tap, Broken, Read, Back, Unlock, Examine, Watch, Peek, Hide, Leave }

    /// <summary>Buttons the view draws a press state for.</summary>
    public enum Button { None, Pause, Use, SprintToggle, Resume, Settings, Restart, ReturnTitle, RestartCancel, RestartConfirm, TryAgain, SettingsClose, SettingsRow, TextChip, SettingsTab, SettingsPreview, SettingsPeekBack, LanguageRow, PadMapTap, PhoneBack, PhoneChip, PeekCell }

    /// <summary>The touch preference rows (the TOUCH column of the settings card).</summary>
    public enum TouchRow { LookSpeed, InvertLook, GyroLook, Stick, Sprint, StickHints, ControlsSize, ControlsOpacity, HapticsGameplay, HapticsControls }

    /// <summary>Settings rows for the touch column start here; the game's own rows use their index.</summary>
    public const int TouchRowBase = 100;

    /// <summary>What the contextual USE control represents (bound by the game from UpdateAim).</summary>
    [Serializable]
    public struct UsePrompt : IEquatable<UsePrompt>
    {
        public bool Visible;
        public bool Interactable;
        public bool Hold;
        public bool Locked;
        public bool TapMode;
        public string Label;
        [Range(0f, 1f)] public float Progress;
        public UseKind Kind;

        /// <summary>A locked door still takes the press: it rattles (desktop E does the same). So does a broken one: it won't shut.</summary>
        public bool AllowsPress => Visible && Interactable && Kind != UseKind.Hidden;

        public static UsePrompt Hidden => new UsePrompt { Label = string.Empty, Kind = UseKind.Hidden };

        public bool Equals(UsePrompt other)
        {
            return Visible == other.Visible && Interactable == other.Interactable && Hold == other.Hold && Locked == other.Locked
                && TapMode == other.TapMode && string.Equals(Label, other.Label, StringComparison.Ordinal)
                && Mathf.Approximately(Progress, other.Progress) && Kind == other.Kind;
        }

        public override bool Equals(object obj) => obj is UsePrompt other && Equals(other);
        public override int GetHashCode() => (Visible ? 1 : 0) ^ (Hold ? 4 : 0) ^ (Locked ? 8 : 0) ^ (Label ?? string.Empty).GetHashCode() ^ ((int)Kind << 5);
        public static bool operator ==(UsePrompt a, UsePrompt b) => a.Equals(b);
        public static bool operator !=(UsePrompt a, UsePrompt b) => !a.Equals(b);
    }

    /// <summary>One row (or section header) of the settings card, in points.</summary>
    public struct SettingsSlot
    {
        public int Id;
        public int Column;
        public bool Header;
        public string Label;
        public string Value;
        public bool Stepped;
        /// <summary>The row's rect in points, before the touch column's scroll.</summary>
        public Rect Rect;
        /// <summary>The settings row it draws (FrontRoomsSettingsMenu), or null for a header.</summary>
        public FrontRoomsSettingsMenu.Row Row;
        /// <summary>The row's first line in points (its name and its control); the rest of Rect is its second line while it is
        /// open (SETTINGS_MOTION.md).</summary>
        public float Rest;
        /// <summary>How far the row is open, 0..1 (its height's curve); whether it is opening or open; when it last opened and
        /// closed (FrontRoomsTouchMotion.Now), for its second line's fades.</summary>
        public float Open;
        public bool IsOpen;
        public float OpenAt, CloseAt;
        /// <summary>LANGUAGE only: how far its grid is unfolded under it, 0..1.</summary>
        public float Fold;
    }

    /// <summary>The slow gait's speed as a share of the walk: 3.2 m/s × 0.45 = 1.44 m/s.</summary>
    public const float SlowSpeedShare = .45f;
    /// <summary>A run starts only within this many degrees of straight ahead, so a hard strafe never runs by accident.</summary>
    public const float RunHalfAngle = 70f;
    /// <summary>A broken door's try: USE swings out this long, then meets the frame (B·4's 90 ms), where the soft knock is felt.</summary>
    public const float BrokenKnockSeconds = .09f;

    // Timing (seconds) and slop (points).
    const float TapMaxSeconds = .22f;
    const float TapSlop = 8f;
    // TT1′ (computer_ui 41 §5.4): a swipe on a terminal's picture. It starts in body rows 4–23 (3–22 from 0): a drag from the top
    // or bottom edge stays the system's, and a press on a soft key never reads as a swipe.
    const float TerminalSwipeMin = 40f, TerminalSwipeSeconds = .35f;
    const int TerminalSwipeFirstRow = 3, TerminalSwipeLastRow = 22;
    // EXAMINE (contract T1): a pinch this much wider (× Scale) is one full zoom step.
    const float PinchPointsPerStep = 160f;
    const float UseLookSlop = 12f;
    const float ButtonCancelSlop = 18f;
    const float ScrollStartSlop = 6f;
    const float TranscriptStickSpeed = 480f;    // the words TEXT opens, points a second with a stick at full tilt
    const float BaseLookDegreesPerPoint = .20f;

    public IFrontRoomsTouchHost Host { get; set; }

    /// <summary>Raised for a settings row tap: the row id (game row index, or TouchRowBase + TouchRow) and a step (−1, +1, or 2 to cycle).</summary>
    public event Action<int, int> SettingsRowRequested;
    /// <summary>The sheet's group changed by a press, Q / E / Tab, LB / RB or a tab tap (4 · RE-DEAL, Red 2026-12-05 12:21 in
    /// 交互设计's chat: "选4redeal"; settings_motion/final/SPEC.md §8.1). Side -1: the new group comes from the left (Q, LB, a tab
    /// left of the shown one); +1 from the right (E, Tab, RB, a tab to its right), read before the wrap. SwitchAt: the switch
    /// clock's zero, now less one frame (at most 1/60 s), so the press frame already draws the deal's first frame and never runs
    /// past the clips' press frame, as the desktop's SetTab does since 设置菜单's 14:11 landing (FrontRoomsDesktopSettingsView).
    /// The view takes the rows it drew as the old hand.</summary>
    public event Action<int, float> SettingsGroupSwitched;
    public event Action RestartCancelRequested;
    /// <summary>Raised by the pause card's QUIT TO TITLE chip; the game owns the scene/title reset.</summary>
    public event Action ReturnTitleRequested;
    /// <summary>A short, still tap on the look side, in viewport coordinates (0..1): the game uses what is under it (a door).</summary>
    public event Action<Vector2> LookTapped;
    public event Action<bool> RunChanged;
    /// <summary>The TEXT chip in a close-up was tapped (EXAMINE T6): the game turns the transcript panel on or off.</summary>
    public event Action TranscriptToggled;

    // EXAMINE T6/T7, set by the view each frame: the TEXT chip shows (the close-up has a transcript), the panel shows, and how
    // far its text is scrolled.
    public bool TextChipShown { get; set; }
    public bool TranscriptShown { get; set; }
    /// <summary>How far the TEXT chip reaches past its 44 pt on the left while a pad's or a keyboard's button stands beside the word (points; 0
    /// by touch): a finger on the button is a finger on TEXT. The view sets it each frame, not while a finger is on the chip.</summary>
    public float TextChipReach { get; set; }
    bool OnTextChip(FrontRoomsTouchLayout L, Vector2 p, float slop) => FrontRoomsTouchLayout.Contains(L.TextChipCenter - new Vector2(TextChipReach * .5f, 0f),
        new Vector2(L.TextChipHitSize + TextChipReach + slop, L.TextChipHitSize + slop), p);
    /// <summary>PH3's PHONE chip takes taps (a stored plan's close-up, on touch; the view sets it and its hit rect each frame).</summary>
    public bool PhoneChipShown { get; set; }
    /// <summary>The PHONE chip is on screen (fading in or out included): its hit rect takes a finger, which does nothing until
    /// PhoneChipShown (armed).</summary>
    public bool PhoneChipVisible { get; set; }
    /// <summary>The chip's touch area: the pill and a band round it down to the frame's bottom (layout points).</summary>
    public Rect PhoneChipHit { get; set; }
    public float TranscriptScroll { get; set; }
    public float TranscriptScrollMax { get; set; }
    /// <summary>The close-up on screen runs live (A43: only careful reading pauses). The game sets it as a close-up opens.</summary>
    public bool CloseUpRunsLive { get; set; }
    /// <summary>TR5, set by the view each frame: the caught card's sentence as drawn (pt) and its alarm log in rows (0 when there is
    /// none; a wrapped line counts its rows). TRY AGAIN sits under the log (FrontRoomsTouchLayout.Caught), here for its touch and in
    /// the view for its drawing.</summary>
    public float CaughtSentenceHeight { get; set; }
    public int CaughtLogRows { get; set; }

    // ------------------------------------------------------- state for the view
    public FrontRoomsTouchLayout Layout { get; private set; }
    public MenuState CurrentMenuState => menuState;
    /// <summary>The caught card's TRY AGAIN has waited its 0.6 s: Android Back may retry too.</summary>
    public bool TryAgainReady => menuState == MenuState.Caught && FrontRoomsTouchMotion.Now - menuStateSince >= TryAgainDelay;
    public bool RestartConfirmationOpen { get; private set; }
    public bool StickTouched => moveId >= 0;
    public Vector2 StickOrigin { get; private set; }
    /// <summary>Where the thumb is drawn: the finger, held inside the ring unless it reaches ahead for the run line (or runs).</summary>
    public Vector2 StickThumb { get; private set; }
    /// <summary>The stick's gait this frame: slow near the centre, walk out to the ring, run past the line (Red, 2026-10-08).</summary>
    public FrontRoomsGait CurrentGait { get; private set; }
    /// <summary>0..1 as the thumb goes from the ring to the run line, ahead; 1 while running.</summary>
    public float RunReach { get; private set; }
    /// <summary>Running: the stick is past the run line (or the RUN button is on). The game still applies stamina.</summary>
    public bool Running { get; private set; }
    public bool Winded { get; private set; }
    /// <summary>Settings › RUN: STICK (push past the ring) or BUTTON.</summary>
    public bool RunStickMode => runStickMode;
    public bool FloatingStick => floatingStick;
    public UsePrompt CurrentUsePrompt { get; private set; } = UsePrompt.Hidden;
    public bool UseHeld => useId >= 0;
    /// <summary>HOLD's thumb is down (FrameSnapshot.PhoneHeld): the thumb whose bring-back crossed the commit point, or that holds
    /// the groove with PHONE BY TAP on; HOLD keeps the phone up while it stays (A78, GESTURE_SPEC section 7).</summary>
    public bool PhoneHeld => holdId >= 0;
    /// <summary>The right-edge band brings the phone (A78: no PHONE key, Red 2026-12-04 20:39-20:40; GESTURE_SPEC sections 4.3, 14,
    /// 15): in play with the phone on and not raised (away, docked, or a set-aside's tail), either scheme in hand; and in a stored
    /// plan's close-up while PH3's chip is offered and the full view is not up. Never while FrontRoomsPhone.RaiseInputHold holds the
    /// raise input (I1, 游戏视觉's take shot of the guard's phone, 2026-12-11).</summary>
    public bool BandLive => FrontRoomsPhone.Active && !FrontRoomsPhone.RaiseInputHeld && (menuState == MenuState.Playing ? FrontRoomsPhone.Live && !FrontRoomsPhone.Raised
        : menuState == MenuState.Inspect && FrontRooms3DGame.PhoneChipOffered && !FrontRoomsInspect.FullView && !FrontRoomsInspectFullView.Showing);
    /// <summary>The band in points: the view's right side inset, 48 to 72 pt (2026-12-11; 30 pt, 48 on a large view, from A94 to
    /// then), from its foot to under pause (FrontRoomsPhoneGesture.Band; GESTURE_SPEC 4.1).</summary>
    public Rect BandRect => FrontRoomsPhoneGesture.Band(Layout, FrontRoomsHandheld.Shape);
    /// <summary>The phone's box in points, its glass and body at Lift 1 whatever its pose (Rect.zero with no phone drawn yet).</summary>
    public Rect PhoneBox { get; private set; }
#if UNITY_EDITOR
    /// <summary>Editor tools only (a clone-only film harness): in batch mode the Screen is 640 x 480 while a forced profile draws at
    /// its own size, so the core's ScreenRect and BodyRect and the body's ShellRect and PanelRect are measured for the wrong screen; a
    /// harness that renders at the profile's size hands the touch layer its own, in screen px of that size. Null in the game.</summary>
    public static System.Func<Rect> ToolGlassPx, ToolBodyPx, ToolShellPx, ToolPanelPx;
#endif

    /// <summary>The raised phone's glass, body, shell and lit panel at Lift 1, screen px (FrontRoomsPhone.ScreenRect and BodyRect,
    /// FrontRoomsPhoneBody.ShellRect and PanelRect; a tool's own in the Editor).</summary>
    public static Rect PhoneGlassPx()
    {
#if UNITY_EDITOR
        if (ToolGlassPx != null) return ToolGlassPx();
#endif
        return FrontRoomsPhone.ScreenRect;
    }

    public static Rect PhoneBodyPx()
    {
#if UNITY_EDITOR
        if (ToolBodyPx != null) return ToolBodyPx();
#endif
        return FrontRoomsPhone.BodyRect;
    }

    public static Rect PhoneShellPx()
    {
#if UNITY_EDITOR
        if (ToolShellPx != null) return ToolShellPx();
#endif
        return FrontRoomsPhoneBody.ShellRect;
    }

    public static Rect PhonePanelPx()
    {
#if UNITY_EDITOR
        if (ToolPanelPx != null) return ToolPanelPx();
#endif
        return FrontRoomsPhoneBody.PanelRect;
    }
    /// <summary>Pause hides and takes no touch (2026-12-11, pause back at the right bleed): the phone is not away (raised, rising,
    /// going, or under the thumb on the aside axis), or 游戏视觉's take is flying it from the desk into the hand
    /// (FrontRoomsPhoneTakeShot.Running: its Lift stays 0 until the landing, and the 12-11 film showed pause over the flying body
    /// for 0.3 s), and its box at Lift 1 with 8 pt meets pause's 44 pt square, as on every iPhone. The view fades it with the
    /// phone (FrontRoomsTouchControlsView); it is back once the phone is gone (Lift 0). It never moves (Red 12-11 23:0x, this
    /// chat: "还是让设置按钮留在右上角吧。避免玩家confused", after the left bleed was built and landed 23:02).</summary>
    public bool PauseHidden => (FrontRoomsPhone.Raised || FrontRoomsPhone.Lift > .001f || FrontRoomsPhoneTakeShot.Running) && Layout.PauseMeetsPhone(PhoneBox);
    /// <summary>L2's place in points (FrontRoomsPhoneGesture.MarkRect; GESTURE_SPEC section 16): its centre is the edge mark's row, on
    /// USE's row, under a centred island where the side inset is 44 pt or more, above USE's hit where PHONE would meet USE's disc,
    /// judged on PHONE as drawn (EdgeMarkWordWidth), so a longer word in another language keeps its 4 pt too (reviews C8, F12).</summary>
    public Rect MarkPlace => FrontRoomsPhoneGesture.MarkRect(Layout, FrontRoomsHandheld.Shape, EdgeMarkWordWidth);
    /// <summary>PHONE's drawn width in points (Bayon 17, the language's word), set by the view each frame; 0 until it draws, which
    /// MarkRect reads as the English word's 39 pt (fix_numbers.out X3).</summary>
    public float EdgeMarkWordWidth { get; set; }
    /// <summary>USE's place reads BACK: the phone is up and offers a back (the reader open, a stamp picked), and USE's disc is clear of
    /// the raised glass and its 8 pt. With the glass at the right edge it never is (A78, BUILD_BRIEF B8): BACK's jobs stay on the
    /// glass (the reader's soft key), the stick's pull-back and the set-aside.</summary>
    public bool PhoneBackShown => menuState == MenuState.Playing && FrontRoomsPhone.Raised && FrontRoomsPhone.BackOffered
        && !Layout.MeetsRaisedGlass(UseCenterNow, Layout.UseRadius);
    /// <summary>L2, the edge mark (A78 first-time cues, GESTURE_SPEC section 16): it shows, and its rect in points (groove, chevron and
    /// word). The view sets both each frame; a tap inside it is the mark's, never a look tap on the world behind it (review m3).</summary>
    public bool EdgeMarkShown { get; set; }
    public Rect EdgeMarkRect { get; set; }
    /// <summary>L3, PUT AWAY on the raised phone's left plastic: it shows, and its rect in points (58.9 pt wide, its height + 8 pt). The
    /// view sets both each frame; a stroke that starts inside it pushes after a rest as on the glass (review C5).</summary>
    public bool AsideCueShown { get; set; }
    public Rect AsideCueRect { get; set; }
    /// <summary>A finger drives a set-aside (L3 fades as it starts) or a bring-back (L2 fades, back on a spring-back: review m1).</summary>
    public bool SetAsideDriving => driveId >= 0 && driveSetAside;
    public bool BringBackDriving => driveId >= 0 && !driveSetAside;
    /// <summary>A finger in the band is held for its verdict: the edge mark's core brightens and lengthens (L2).</summary>
    public bool BandTouched { get; private set; }
    /// <summary>When the edge mark was last tapped (FrontRoomsTouchMotion.Now): it nudges 4 pt in and shows PHONE for 2 s (L2).</summary>
    public float MarkTappedAt { get; private set; } = float.NegativeInfinity;
    /// <summary>The button a finger is on right now (its press state), or None.</summary>
    public Button PressedButton { get; private set; }
    public int PressedSettingsRow { get; private set; } = -1;
    /// <summary>The last row touched or changed; with a pad or a keyboard, the row in focus (its yellow bar).</summary>
    public int ActiveSettingsRow { get; private set; } = -1;
    /// <summary>The open row (SETTINGS_MOTION.md; Red, 2026-11-01: "这个栏目应该直接展开变成两倍的大小"): the chosen row opens in
    /// place to twice its height and says what its choice means; only one is open; -1 none. A tap opens a row and works the
    /// control under it, a tap on the open row's name closes it; with a pad or a keyboard ↑ ↓ open the next, B or Esc close it.</summary>
    public int OpenSettingsRow { get; private set; } = -1;
    /// <summary>LANGUAGE unfolded into its grid (SETTINGS_MOTION.md; the desktop's E3 on touch): its ten charms five a line under
    /// the row, each name beside its charm, the key logic kept (a pick flies the charm onto the key). Only one row is open, so it
    /// closes the open row and an opening row folds it. A tap on the key, the current name or the row's word unfolds it and folds
    /// it again; on the rail a tap on another charm still picks at once; in the grid a tap on a cell picks and the grid stays. With
    /// a pad or a keyboard, as the desktop: folded, ← → go along the rail and A picks the charm chosen there or, on the current one,
    /// unfolds; in the grid ← → ↑ ↓ choose (↑ ↓ past its edge fold it and go on), A picks, B folds.</summary>
    public bool LanguageUnfolded { get; private set; }
    /// <summary>The grid's height under the row in points (the view's measure: two lines of cells and the gap under them).</summary>
    public float LanguageGridHeight { get; set; } = 112f;
    /// <summary>The whole LANGUAGE row as drawn, grid included, in frame points (the view's), for the grid's taps.</summary>
    public Rect LanguageRowRect { get; set; }
    /// <summary>LanguageTagAt's code for the row's head (its word, the key, the current name) while the grid is out.</summary>
    public const int LanguageHead = -2;
    // The grid unfolding: 0.26 s + 1 s per 1500 pt, at most 0.52 s, ease-out quart; folding, the cells fade out (0.12 s), then the
    // row folds in 0.22 s, ease-in-out cubic (as a map row and the desktop's LANGUAGE).
    public const float UnfoldMin = .26f, UnfoldMax = .52f, UnfoldPerUnit = 1f / 1500f, FoldFadeS = .12f, FoldS = .22f;
    float langUnfoldAt = -100f, langFoldAt = -100f, langUnfoldFrom, langFoldFrom;
    /// <summary>CONTROLLER unfolded into its map (SETTINGS_MOTION.md, E4c: "On the phone the controller fills the 710 pt list"; the
    /// desktop's E2): the desktop's controller drawing in the row, a callout chosen by a tap or ← →, the chosen one tapped again (or
    /// A) listening for a button. Only one row is open. A tap on the row's word unfolds it and folds it again; ↑ ↓ or B fold it.</summary>
    public bool MapUnfolded { get; private set; }
    /// <summary>The controller's map (the view makes it on the first unfold) and where it is in frame points: the unfolded part of
    /// its row on screen, the drawing's origin (top-left), its height with its pads, the chosen callout.</summary>
    public FrontRoomsKeyMapView PadMap { get; set; }
    public Rect PadMapRect { get; set; }
    public Vector2 PadMapOrigin { get; set; }
    public float PadMapHeight { get; set; } = 300f;
    public Rect PadMapChosenRect { get; set; }
    float mapUnfoldAt = -100f, mapFoldAt = -100f, mapUnfoldFrom, mapFoldFrom;
    // The list follows the map's chosen callout once the view has placed it (a frame after ← → or a tap).
    bool followChosen;
    /// <summary>The view's measure of a row's open height at a list width (its sentence wraps, never cut); null: twice its first line.</summary>
    public Func<FrontRoomsSettingsMenu.Row, float, float> SettingsOpenHeight { get; set; }
    // A row opening in place (SETTINGS_MOTION.md; the constants are W/settings_motion/mock.py's, as FrontRoomsDesktopSettingsView):
    // 1x -> 2x in 0.24 s, ease-out quart, led by its bar; its second line from 0.09 s, each element in 0.18 s, 0.035 s after the
    // one before; a closing row's second line fades in 0.09 s, then the row folds in 0.18 s, ease-in-out cubic; the list follows
    // in 0.32 s; the name grows 1.4x (17 -> 24 pt). Reduced motion: heights jump and the second line fades in 0.12 s.
    public const float OpenS = .24f, CloseFadeS = .09f, CloseS = .18f, RevealAt = .09f, RevealS = .18f, Stagger = .035f, ScrollS = .32f,
        TitleGrow = .4f, ReducedFadeS = .12f;
    public float SettingsScroll { get; private set; }
    public float SettingsScrollMax { get; private set; }
    /// <summary>The settings tab shown (Red, 2026-10-24: the list in groups): GRAPHICS · COMFORT · CONTROLS · ASSIST.</summary>
    public FrontRoomsSettingsMenu.Tab SettingsTab { get; private set; } = FrontRoomsSettingsMenu.Tab.Graphics;
    /// <summary>The sheet is set aside to show the game at the new settings; a tap brings it back (Red, 2026-10-24).</summary>
    public bool SettingsPeek { get; private set; }
    // 交互设计's touch preview of the phone rows (IA §8.3; runs/touchpreview/final): the row a peek was opened on, latched by its
    // Key as it begins (a pad or a key that takes the sheet mid-peek moves the focus, SetMode), and that row's phone page.
    FrontRoomsSettingsMenu.Key peekKey;
    bool peekKeyed;
    FrontRoomsPhonePage? peekPage;
    /// <summary>The phone page of the peek: the page of the phone row it was opened on, latched as it began; null for any other
    /// peek (GRAPHICS'). Kept after the peek ends, so its phone fades out with it; the next peek sets it again.</summary>
    public FrontRoomsPhonePage? PeekPhonePage => peekPage;
    /// <summary>The row the peek was opened on, read from this frame's list by its Key (its slot id can move: PHONE TEXT SIZE
    /// comes and goes with the screen); null when the peek began on no row.</summary>
    public FrontRoomsSettingsMenu.Row PeekRow => peekKeyed ? RowOfKey(peekKey) : null;
    /// <summary>The ROW CARD of a narrow sheet's phone-row peek (D-TP1), in frame points, from the view: the card (empty: none)
    /// and its choices' cells. A touch on the card never goes back to the sheet; one on a cell sets that choice.</summary>
    public Rect PeekCardRect;
    public readonly Rect[] PeekCellRects = new Rect[5];
    public int PeekCellCount;
    /// <summary>The card's cell under a finger right now (its press shading), or -1.</summary>
    public int PressedPeekCell => PressedButton == Button.PeekCell ? PressedSettingsRow : -1;
    /// <summary>A pictures sheet's phone-row peek (an iPad, the Duo's inner display) steps its row with no card (agreed with
    /// 设置菜单, 2026-12-05 04:4x, for their IA §8.3): with a pad or the keys ← and ↑ the previous choice, → and ↓ the next,
    /// clamped, as the desktop's peek (FrontRoomsDesktopSettingsView.PeekStepRow) and a narrow sheet's ROW CARD step it. The
    /// peek's own row only, its Key latched as it began: rows change by leaving the peek, as on the desktop. Its rows are the
    /// card's: a phone row with two choices or more, never REDUCE SCREEN EFFECTS. The view's bar says CHANGE while this holds,
    /// and it holds through the peek's fade-out (the row stays latched), so CHANGE fades out with BACK.</summary>
    public bool PicturesPeekSteps
    {
        get
        {
            if (!Layout.SettingsPictures) return false;
            var row = PeekRow;
            return row != null && row.Visual && row.PhonePage.HasValue && row.Key != FrontRoomsSettingsMenu.Key.PhoneReduce
                && row.Options != null && row.Options.Length >= 2;
        }
    }
    // The column's picture row as a finger came down on it (its slot id, or -1): the picture keeps showing that row under the
    // finger and the lift peeks at it, though the touch handed the sheet back to touch (a pad's focus is not touch's open row).
    // Not PressedSettingsRow, which would shade that row in the list as pressed.
    int pictureHeld = -1;
    /// <summary>The LANGUAGE strip on ASSIST's first row (Red, 2026-10-30). The view draws it and hands it here, with where it
    /// sits in frame points: wider than the list, so its taps come before the list's. Empty while it isn't showing.</summary>
    public FrontRoomsLanguageStrip LanguageStrip { get; set; }
    /// <summary>A chip's word as drawn, from the view. English keeps the authored widths; a longer language widens a chip to
    /// its word and its padding.</summary>
    public Func<Button, float> ChipWordWidth { get; set; }
    public Rect LanguageStripRect { get; set; }
    /// <summary>Where the view drew each tab and the GRAPHICS preview (points), for the hit test.</summary>
    public readonly Rect[] SettingsTabRects = new Rect[4];
    public Rect SettingsPreviewRect;
    public IReadOnlyList<SettingsSlot> SettingsSlots => slots;
    public float LastTouchTime { get; private set; }

    /// <summary>
    /// What the player plays with (Red, 2026-10-29: "在手机/ipad上都可以用手柄/键盘游玩，如果玩家用手机玩的话虚拟摇杆就不会显示"):
    /// touch, or a pad or a keyboard, which hide the stick, USE, RUN and pause. A touch on the move side brings them back;
    /// a look drag works either way (a keyboard's move with a finger's look, on an iPad).
    /// </summary>
    public enum InputMode { Touch, Gamepad, Keyboard }
    public InputMode Mode { get; private set; } = InputMode.Touch;
    public bool ExternalInput => Mode != InputMode.Touch;
    /// <summary>The handheld's input mode for other HUD parts (the key HUD's prompt names the pad's or keyboard's button too).</summary>
    public static InputMode CurrentMode { get; private set; } = InputMode.Touch;
    /// <summary>With a pad or a keyboard, the menu chip in focus (RESUME, END RUN, the question's chips, TRY AGAIN), or None;
    /// a focused settings row is <see cref="ActiveSettingsRow"/> (its yellow rule).</summary>
    public Button FocusChip { get; private set; } = Button.None;
    Vector2Int navHeld;
    float navRepeatAt;

    MenuState menuState = MenuState.Title;
    float menuStateSince;
    /// <summary>TRY AGAIN takes taps only after this long on the caught card (a thumb still down from the chase must not restart).</summary>
    public const float TryAgainDelay = .6f;
    bool floatingStick = true;
    bool runStickMode = true;
    float controlsScale = 1f;
    float lookDegreesPerPoint = BaseLookDegreesPerPoint;
    bool invertLook;
    int gyroMode;

    // This frame's edges and values (published to FrontRoomsInput).
    Vector2 frameMove, frameLook;
    bool frameUseDown, framePauseDown, frameStartDown, frameSettingsDown, frameRestartDown, frameShotBack;
    float frameZoom;
    bool frameZoomToggle;

    readonly List<SettingsSlot> slots = new List<SettingsSlot>();
    float scrollVelocity;
    // Each row's open and close (SetOpenRow); the list following an open row (FollowRow); whether the first ↑ ↓ opens the
    // focused row where it is (a fresh sheet or tab, as the desktop).
    struct RowOpen { public int Id; public bool IsOpen; public float OpenAt, CloseAt, OpenFrom, CloseFrom; }
    readonly List<RowOpen> rowOpens = new List<RowOpen>();
    float followFrom, followTo, followAt = -100f;
    bool following, openArmed = true;

    int moveId = -1, lookId = -1, useId = -1;
    // A78, the phone's strokes (GESTURE_SPEC sections 4-7; BUILD_BRIEF 3.6). Outside the touch #if, as the PHONE button's finger
    // was: the snapshot reads them on the Mac and Windows players too (review F9). driveId: the finger driving the phone, a
    // set-aside or a bring-back (from the dock or a close-up it drives nothing and is decided at the release); holdId: HOLD's thumb
    // (FrameSnapshot.PhoneHeld). This frame's presses: PhoneDown (a key's toggle: PH3's chip, the close-up's or the dock's band,
    // PHONE BY TAP) and the direction-checked commits PhoneRaiseDown / PhoneLowerDown, all cleared in BeginFrame (review F6).
    int driveId = -1, holdId = -1;
    bool framePhoneDown, frameRaiseDown, frameLowerDown;
    // The drive: a set-aside (else a bring-back); whether it moves the phone; where the thumb landed, the Lift it started from (0,
    // or a caught completion's: review F4) and the slop the classifier waited for; whether the commit point's tick has played (L5,
    // re-armed 8 pt back: review m2).
    bool driveSetAside, driveMoves, driveTicked;
    float driveStartX, driveLift0, driveSlop;
    // The stroke's x over time (one finger on the phone or in the band at a time): its speed over 60 ms for a deliberate push and
    // over 80 ms at the release (GESTURE_SPEC 4.1).
    readonly SpeedTrace strokeTrace = new SpeedTrace();
    // The ratchet guard (review C2): when the last look finger lifted and its x speed over its last 80 ms, from its own samples.
    float leftLookLiftAt = -10f, leftLookLiftSpeedX;
    readonly SpeedTrace lookTrace = new SpeedTrace();
    // The right edge as last claimed from the system (BUILD_BRIEF 3.8): on, the band's rect, and USE's row (Android's rect's centre).
    bool edgeClaimed;
    Rect edgeClaimRect;
    float edgeClaimRow;
    // A resting thumb's lift is no tap after 0.5 s (GESTURE_SPEC section 9): nor a PHONE BY TAP tap on the plastic.
    const float RestSeconds = .5f;
    // L4, the nudge (GESTURE_SPEC 16): a tap on the plastic gives the phone 6 pt to the right and back over 0.24 s, driven as the
    // touch layer's own (FrontRoomsPhone.Drive, held false: no AsideDragStarted); when it began, and whether it drives now.
    const float NudgeSeconds = .24f, NudgePoints = 6f;
    float nudgeAt = -10f;
    bool nudging;
    bool shotBackArmed;
    // A79: a run the raise met leaves the run line spent while the phone stays up (UpdateStick); the frame a run last began.
    bool runLineSpent;
    int runBeganFrame = -1;
    // 系统设计 2026-12-05c: the frame a winded RUN pressed with the phone up (a run-line crossing or a RUN tap): RUN's press for
    // that frame alone, with no run, so the host puts the phone away (a RUN tap in a hide spot too, 2026-12-20). The thumb past the
    // line on a crossing the winded body refused (free again inside the ring, on a pull-back, a lift or with breath back), and a pad's
    // or keyboard's RUN held on the last merged frame (MergePhysical).
    int windedRunFrame = -1;
    bool windedPastLine, physRunWas;
    // The thumb has been past the quiet circle since the RUN button went on (UpdateStick: back inside it the run eases off).
    bool runPushed;
    // The pad's hand-over waits: a row or CONTROLLER's map listened, and what was pressed there may still be held (Update).
    bool padHeldOver;
    Vector2 moveFinger;
    // EXAMINE: the second finger of a pinch (with lookId) and its last spread.
    int pinchId = -1;
    float pinchSpread;

    /// <summary>
    /// A finger's x over its last frames, for its speed: the least-squares slope of x over the samples of the last window, on the
    /// touch clock (A78, GESTURE_SPEC 4.1: 60 ms for a deliberate push from a rest, 80 ms at the release, as Android's
    /// VelocityTracker reads its last 100 ms). One sample a frame; 0 with fewer than two in the window.
    /// </summary>
    public sealed class SpeedTrace
    {
        const int Capacity = 32;
        readonly float[] times = new float[Capacity], xs = new float[Capacity];
        int head, count;

        public void Clear() { head = 0; count = 0; }

        public void Add(float time, float x)
        {
            times[head] = time;
            xs[head] = x;
            head = (head + 1) % Capacity;
            if (count < Capacity) count++;
        }

        /// <summary>Points per second (x up is +) over the samples no older than <paramref name="window"/> s at <paramref name="now"/>
        /// (FrontRoomsPhoneGesture.Slope, the one least-squares fit the core's drive reads too).</summary>
        public float Slope(float now, float window) => FrontRoomsPhoneGesture.Slope(times, xs, count, now - window - 1e-4f);
    }

#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
    // A78: Phone (the PHONE button's finger) became PhoneDrive (the finger driving the phone); PhoneHold is HOLD's thumb; the
    // three pending roles hold a finger until the classifier decides (GESTURE_SPEC section 4): the glass or its margin
    // (PhonePending, kept from the view), the plastic (PlasticPending, a held look) and the right-edge band (BandPending, a held look).
    enum Role { None, Move, Look, Use, Button, Scroll, Start, Pinch, PanelScroll, SliderDrag, TerminalPicture, PhoneDrive, PhoneHold, PhoneScreen,
        PhonePending, PlasticPending, BandPending }

    /// <summary>Where a band touch landed: in play the bring-back drives the phone; docked and in a stored plan's close-up it drives
    /// nothing and is decided at the release (review C2).</summary>
    enum BandKind { Play, Dock, CloseUp }

    struct Finger
    {
        public Role Role;
        public Button Button;
        public int Row;
        public int RowDirection;
        public Vector2 Start;
        public Vector2 Last;
        public float StartTime;
        public bool Cancelled;
        public bool Moved;
        public float ScrollStart;
        /// <summary>A tap on the frost around the settings card: it goes back like the BACK chip.</summary>
        public bool Scrim;
        // A78: a pending stroke's region, slop (pt) and cone (degrees); a band touch's kind; the touch landed in the edge mark (its tap
        // is the mark's, review m3); a look or band touch that landed on the departing phone (its tap is dropped, review m4); no role
        // until it lifts (a key mid-stroke, an edge commit, a held look with no look to give); a held band touch that landed in the
        // band itself, the view's right side inset (48 to 72 pt), where alone a bring-back starts (the edge mark's wider rect takes only taps: check
        // D2, 12-05; GESTURE_SPEC 4.1, 4.3).
        public FrontRoomsPhoneGesture.Region Region;
        public float Slop, Cone;
        public BandKind Band;
        public bool Mark, OnDepartingBody, Inert, InBand;
    }

    readonly Dictionary<int, Finger> fingers = new Dictionary<int, Finger>();
    readonly List<int> stale = new List<int>();
    readonly List<int> strokeIds = new List<int>();
    readonly HashSet<int> seen = new HashSet<int>();
    bool touchOwner, simulationOwner;
#endif

    void Awake()
    {
        // A scene load (TRY AGAIN, END RUN) makes a new layer in touch mode: the mode the HUD and the prompts read starts from
        // it, never from the last run's pad (2026-10-31).
        CurrentMode = Mode;
        ApplySavedSettings();
        RefreshLayout();
    }

    void OnEnable()
    {
        FrontRooms3DGame.HideEntering += OnHideSpot;
        FrontRooms3DGame.HideLeaving += OnHideSpot;
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        if (!EnhancedTouchSupport.enabled)
        {
            EnhancedTouchSupport.Enable();
            touchOwner = true;
        }
#if UNITY_EDITOR
        // The interactive Editor preview drives touch with the mouse (one finger). A harness feeds its own touchscreen.
        if (FrontRoomsHandheld.EditorPreviewRequested && !FrontRoomsHandheld.Forced && !TouchSimulation.instance)
        {
            TouchSimulation.Enable();
            simulationOwner = true;
        }
#endif
        EnableGyroIfNeeded();
#endif
    }

    void OnDisable()
    {
        FrontRooms3DGame.HideEntering -= OnHideSpot;
        FrontRooms3DGame.HideLeaving -= OnHideSpot;
        ClearTouchState();
        FrontRoomsInput.ClearVirtualSnapshot();
        // The right edge goes back to the system with the layer (BUILD_BRIEF 3.8: claimed only while the band is live).
        if (edgeClaimed) { edgeClaimed = false; edgeClaimRect = Rect.zero; FrontRoomsHandheld.ClaimRightEdge(false, Rect.zero); }
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        if (simulationOwner) { TouchSimulation.Disable(); simulationOwner = false; }
        if (touchOwner) { EnhancedTouchSupport.Disable(); touchOwner = false; }
#endif
    }

    void OnApplicationFocus(bool focused)
    {
        if (!focused) ClearTouchState();
    }

    void OnApplicationPause(bool paused)
    {
        if (!paused) return;
        ClearTouchState();
        SaveTaughtIfPending();
    }

    void Update()
    {
        if (!FrontRoomsHandheld.Active)
        {
            FrontRoomsInput.ClearVirtualSnapshot();
            return;
        }
        RefreshLayout();
        BeginFrame();
        ApplyUnfoldPause();
        // The pad or the keyboard in use went (2026-11-01): the stick, USE and pause come back at once; the game pauses the run.
        if (FrontRoomsInput.ChangeThisFrame == FrontRoomsInput.DeviceChange.InUseLost && Mode != InputMode.Touch) SetMode(InputMode.Touch);
        // Not while a row listens for a control (FrontRoomsBindCapture): a key pressed while the pad's list listens must not hand
        // the sheet to the keyboard and move the focus. Nor while CONTROLLER's map listens or asks (option B, 2026-12-20: the drawing
        // holds still): the button being bound would sort the sheet again and scale it under the change just made. A trigger bound and
        // still down reads as a use on the frames after, so the pad waits until it is let go, or for its next press: that hands over.
        var capturing = FrontRoomsBindCapture.Busy || (PadMap != null && PadMap.Capturing);
        var pad = UnityEngine.InputSystem.Gamepad.current;
        if (capturing) padHeldOver = true;
        else if (padHeldOver && (FrontRoomsInput.PadAtRest(pad) || FrontRoomsInput.PadPressed(pad))) padHeldOver = false;
        if (!capturing)
        {
            var device = FrontRoomsInput.ExternalActivity();
            if (device == FrontRoomsInput.Device.Gamepad) { if (!padHeldOver) SetMode(InputMode.Gamepad); }
            else if (device == FrontRoomsInput.Device.Keyboard) SetMode(InputMode.Keyboard);
        }
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        ProcessTouches();
#endif
        UpdateStick();
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        // A78: a key or RUN mid-stroke, before the snapshot (review F3); after the stick, where this frame's RUN begins.
        StrokesAfterTouches();
#endif
        ClaimEdge();
        AddGyroLook();
        UpdateSettingsSlots();
        UpdateScrollInertia();
        NavigateMenus();
        var snapshot = new FrontRoomsInput.FrameSnapshot(
            frameMove,
            frameLook,
            // 系统设计 2026-12-05c: a winded RUN with the phone up is RUN's press for its frame alone (no run: the game refuses it)
            (Running && !Winded) || WindedRunPressed,
            frameUseDown,
            useId >= 0,
            framePauseDown,
            frameStartDown,
            frameSettingsDown,
            frameRestartDown,
            frameShotBack,
            frameZoom,
            frameZoomToggle,
            phoneDown: framePhoneDown,
            phoneHeld: holdId >= 0,
            phoneRaiseDown: frameRaiseDown,
            phoneLowerDown: frameLowerDown);
        FrontRoomsInput.SetVirtualSnapshot(ExternalInput ? MergePhysical(snapshot) : snapshot);
    }

    /// <summary>系统设计's ruling 2026-12-05c (A79): a winded RUN pressed this frame with the phone up, a run-line crossing or a
    /// tap on the RUN button (in a hide spot, with breath, too): RUN's press for this frame alone (the snapshot's SprintHeld) and no
    /// run (Running stays off), so FrontRoomsPhoneHost puts the phone away before the game reads the frame, and the game, refusing a
    /// winded run, gives the normal walk until breath allows one ("RUN puts the phone away" has no exception).</summary>
    bool WindedRunPressed => windedRunFrame == Time.frameCount;

    /// <summary>The nudge's drive ends (its time is up, a stroke or a key took over, the touches were cleared): no decision, the
    /// core settling the phone where the rules have it.</summary>
    void EndNudge()
    {
        if (!nudging) return;
        nudging = false;
        FrontRoomsPhone.DriveEnd(false, 0f);
    }

    /// <summary>iOS defers the right edge's system gesture and Android excludes the band from Back only while the band is live,
    /// sent again whenever the band's rect changes (a turn, a window, the Duo's other display: review F9). BUILD_BRIEF 3.8;
    /// GESTURE_SPEC 6.2-6.4 (on an iPad a parked Slide Over then needs a second swipe).</summary>
    void ClaimEdge()
    {
        var on = BandLive;
        var rect = on ? BandRect : Rect.zero;
        // Android's rect (at most 200 dp) centres on USE's row, the right thumb's home (GESTURE_SPEC 6.4).
        var row = on ? Layout.UseCenter.y : 0f;
        if (on == edgeClaimed && rect == edgeClaimRect && Mathf.Approximately(row, edgeClaimRow)) return;
        edgeClaimed = on;
        edgeClaimRect = rect;
        edgeClaimRow = row;
        FrontRoomsHandheld.ClaimRightEdge(on, rect, row);
    }

    // ------------------------------------------------------------ pads and keyboards (Red, 2026-10-29)

    // The frame the mode last changed (2026-10-31): the press that hands the sheet to a pad or a keyboard only shows the focus
    // (SetMode focuses the first row in that frame), so its X or Y never resets or previews a row the player has not seen.
    int modeChangedFrame = -1;

    void SetMode(InputMode mode)
    {
        if (Mode == mode) return;
        Mode = mode;
        CurrentMode = mode;
        modeChangedFrame = Time.frameCount;
        FocusChip = Button.None;
        navHeld = Vector2Int.zero;
        // A pad or a keyboard taking the sheet enters CONTROLS' list again: its own list first (Red, 2026-11-01), focused (the
        // first row's id is the same in either order, so the focus lands on the new first list).
        if (mode != InputMode.Touch && menuState == MenuState.Settings && !RestartConfirmationOpen)
        {
            FrontRoomsSettingsMenu.LatchControlsOrder();
            // Mid-peek the focus stays on the row being previewed (its Key) and the list where the player left it (FocusFirstRow
            // would scroll it to its top first): the sheet comes back where the player was, and a tablet's column takes its phone
            // back (runs/touchpreview/final).
            var peekId = SettingsPeek && peekKeyed ? SlotIdOf(peekKey) : -1;
            if (peekId >= 0) { ActiveSettingsRow = peekId; KeepRowInView(peekId); }
            else FocusFirstRow();
        }
    }

    /// <summary>
    /// The pad's or keyboard's frame over the touch frame: the larger move (a pad's tilt is the gait: under 0.5 the slow,
    /// unheard walk), both looks (the pad's at CONTROLLER LOOK SPEED and INVERT CONTROLLER, a mouse's at LOOK SPEED and INVERT LOOK),
    /// either button. In END RUN's question, B or Esc
    /// answers CANCEL instead of leaving the sheet; on Android, Esc is Back and FrontRoomsMobileBackBridge owns it.
    /// </summary>
    FrontRoomsInput.FrameSnapshot MergePhysical(FrontRoomsInput.FrameSnapshot t)
    {
        // A row listening for a control, and the frame its capture ends in (2026-11-01, keylang SPEC §13 "capture leaks"): the
        // press being bound, or the Esc or MENU that cancelled, must not also pause, use or go back.
        if (FrontRoomsInput.SuspendGameplay || captureFrame == Time.frameCount) return t;
        var p = FrontRoomsInput.PhysicalFrame();
        // The right stick's share comes with its own rows applied (CONTROLLER LOOK SPEED, INVERT CONTROLLER: FrontRoomsInput, every
        // platform alike, Red 12-11); the rest, a mouse, takes LOOK SPEED and INVERT LOOK as the touch drag does.
        var pad = FrontRoomsInput.PhysicalPadLook;
        var look = (p.Look - pad) * (lookDegreesPerPoint / BaseLookDegreesPerPoint);
        look.y *= FrontRoomsSettings.VerticalLookPercent / 100f;   // VERTICAL LOOK (12-11), as the drag and the pad have it
        if (invertLook) look.y = -look.y;
        look += pad;
        var keyboard = UnityEngine.InputSystem.Keyboard.current;
        var escape = keyboard != null && keyboard.escapeKey.wasPressedThisFrame;
        var pause = p.PauseDown;
#if UNITY_ANDROID && !UNITY_EDITOR
        if (escape) pause = false;
#endif
        if (RestartConfirmationOpen && pause) { RestartCancelRequested?.Invoke(); pause = false; }
        // The full-screen preview: Esc or MENU brings the sheet back first, as the desktop's ConsumeEscape (DV:598), and so does O,
        // the keys' settings key, which is the sheet's RESUME on touch (the game's Update); neither closes the sheet and resumes the
        // run under a chip that says BACK any more.
        var settingsKey = p.SettingsDown;
        if (menuState == MenuState.Settings && SettingsPeek && (pause || settingsKey)) { SettingsPeek = false; pause = false; settingsKey = false; }
        var text = t.TextToggleDown;
        // TEXT is on the pad's SLOW button (2026-12-20). A terminal reads its own buttons by place, whatever they are bound to, so where
        // SLOW was moved onto one of them the press is the terminal's alone; a keyboard's T is no key of its.
        var textTaken = FrontRoomsInput.PhysicalPadText && FrontRoomsInspectTerminal.Owns
            && TerminalReads(FrontRoomsInput.PathOf(FrontRoomsInput.Bind.PadSlow));
        if (p.TextToggleDown && !textTaken && menuState == MenuState.Inspect && TextChipShown) TranscriptToggled?.Invoke();
        // The words run past their panel on every phone (an iPhone 16 Pro shows 216 of the evacuation plan's 704 pt) and only a finger's
        // drag scrolled them: a pad's left stick does too, as fast as it is tilted, and a keyboard's up and down arrows (S leaves). A
        // close-up reads no MOVE of its own; a terminal's cursor is on it.
        if (menuState == MenuState.Inspect && TranscriptShown && !FrontRoomsInspectTerminal.Owns && Mathf.Abs(p.Move.y) > .2f)
            TranscriptScroll = Mathf.Clamp(TranscriptScroll - p.Move.y * TranscriptStickSpeed * FrontRoomsTouchMotion.Delta, 0f, TranscriptScrollMax);
        // 系统设计 2026-12-05c: a pad's or keyboard's RUN pressed while winded with the phone up passes for its frame alone, so the
        // host puts the phone away (no run: the game refuses it); its hold stays masked while winded, so one held into the raise
        // is no press.
        var physRunPressed = p.SprintHeld && !physRunWas;
        physRunWas = p.SprintHeld;
        return new FrontRoomsInput.FrameSnapshot(
            p.Move.sqrMagnitude > t.Move.sqrMagnitude ? p.Move : t.Move,
            t.Look + look,
            t.SprintHeld || (p.SprintHeld && !Winded) || (physRunPressed && Winded && FrontRoomsPhone.Raised),
            t.UseDown || p.UseDown,
            t.UseHeld || p.UseHeld,
            t.PauseDown || pause,
            t.StartDown || p.StartDown,
            t.SettingsDown || settingsKey,
            t.RestartDown || p.RestartDown,
            t.ShotBackDown || (p.ShotBackDown && menuState != MenuState.Settings),
            t.Zoom + p.Zoom,
            t.ZoomToggleDown || p.ZoomToggleDown,
            text,
            // SLOW on a phone's keyboard or pad (Shift or LT held, or latched by SLOW · TOGGLE, FrontRoomsInput.ReadGait): the game
            // sizes the move to the slow gait, as on a Mac.
            p.SlowHeld,
            t.PhoneDown || p.PhoneDown,
            t.PhoneHeld || p.PhoneHeld,
            // A78: the direction-checked commits are the touch strokes' (the physical frame has none). A key's or a pad's PHONE in
            // the same frame wins: the touch intents of that frame drop (review F3; GESTURE_SPEC 4.5).
            phoneRaiseDown: !p.PhoneDown && (t.PhoneRaiseDown || p.PhoneRaiseDown),
            phoneLowerDown: !p.PhoneDown && (t.PhoneLowerDown || p.PhoneLowerDown));
    }

    /// <summary>A pad button a terminal's close-up reads itself (FrontRoomsInspectTerminal: A selects, B cancels, X and MENU leave, LB
    /// and RB page, the d-pad moves), any spelling.</summary>
    public static bool TerminalReads(string padPath)
    {
        switch (FrontRoomsInput.Normalise(padPath))
        {
            case "<gamepad>/buttonsouth": case "<gamepad>/buttoneast": case "<gamepad>/buttonwest": case "<gamepad>/start":
            case "<gamepad>/leftshoulder": case "<gamepad>/rightshoulder":
            case "<gamepad>/dpad": case "<gamepad>/dpad/up": case "<gamepad>/dpad/down": case "<gamepad>/dpad/left": case "<gamepad>/dpad/right":
                return true;
        }
        return false;
    }

    struct MenuNav
    {
        public Vector2Int Dir;
        public bool Confirm, Back, Reset, Preview, Space, PadConfirm;
        public int Tab;
    }

    /// <summary>D-pad, left stick, arrows or W A S D (held: again after 0.35 s, then every 0.12 s); A, Enter or Space;
    /// B (the keyboard's Esc is the game's pause key); X or Backspace (the row back to its default) and Y or Space (a picture
    /// row's preview: GRAPHICS' or a phone row's), as on the desktop sheet since 2026-10-31; LB / RB, Q / E or Tab for the tabs.</summary>
    MenuNav ReadMenuNav()
    {
        var nav = new MenuNav();
        var pad = UnityEngine.InputSystem.Gamepad.current;
        var keys = UnityEngine.InputSystem.Keyboard.current;
        var held = Vector2.zero;
        if (pad != null)
        {
            held += pad.dpad.ReadValue();
            var stick = pad.leftStick.ReadValue();
            if (stick.sqrMagnitude > .25f) held += stick;
        }
        if (keys != null)
        {
            held.x += (keys.rightArrowKey.isPressed || keys.dKey.isPressed ? 1f : 0f) - (keys.leftArrowKey.isPressed || keys.aKey.isPressed ? 1f : 0f);
            held.y += (keys.upArrowKey.isPressed || keys.wKey.isPressed ? 1f : 0f) - (keys.downArrowKey.isPressed || keys.sKey.isPressed ? 1f : 0f);
        }
        var dir = Mathf.Abs(held.x) > Mathf.Abs(held.y) + .01f ? new Vector2Int(held.x > 0f ? 1 : -1, 0)
            : Mathf.Abs(held.y) > .01f ? new Vector2Int(0, held.y > 0f ? 1 : -1) : Vector2Int.zero;
        var now = FrontRoomsTouchMotion.Now;
        if (dir == Vector2Int.zero) navHeld = Vector2Int.zero;
        else if (dir != navHeld) { navHeld = dir; navRepeatAt = now + .35f; nav.Dir = dir; }
        else if (now >= navRepeatAt) { navRepeatAt = now + .12f; nav.Dir = dir; }
        // The menus' buttons by role (D6: a Nintendo pad confirms on its A, east, and goes back on its B, south; its X resets
        // and its Y previews).
        nav.PadConfirm = pad != null && FrontRoomsInput.PadControl(pad, FrontRoomsInput.ConfirmButton).wasPressedThisFrame;
        // Space shows a picture row full screen, as on the desktop (DV:536; NavigateSheet); elsewhere it confirms, as Enter does.
        nav.Space = keys != null && keys.spaceKey.wasPressedThisFrame;
        nav.Confirm = nav.PadConfirm || nav.Space || (keys != null && (keys.enterKey.wasPressedThisFrame || keys.numpadEnterKey.wasPressedThisFrame));
        nav.Back = pad != null && FrontRoomsInput.PadControl(pad, FrontRoomsInput.BackButton).wasPressedThisFrame;
        // X (or a keyboard's Backspace) puts the focused row back to its default and Y opens GRAPHICS' preview, as on the
        // desktop sheet (2026-10-31).
        nav.Reset = (pad != null && FrontRoomsInput.PadControl(pad, FrontRoomsInput.ResetButton).wasPressedThisFrame) || (keys != null && keys.backspaceKey.wasPressedThisFrame);
        nav.Preview = pad != null && FrontRoomsInput.PadControl(pad, FrontRoomsInput.ExtraButton).wasPressedThisFrame;
        // Q first, then E or Tab, then a pad's RB less LB, as the desktop sheet reads them (FrontRoomsDesktopSettingsView's keys
        // and FrontRoomsInput's pad menu): Q and E in one frame give Q, where they cancelled here (three-platform parity, SPEC
        // §8.1).
        var q = keys != null && keys.qKey.wasPressedThisFrame;
        var e = keys != null && (keys.eKey.wasPressedThisFrame || keys.tabKey.wasPressedThisFrame);
        var shoulders = pad != null ? (pad.rightShoulder.wasPressedThisFrame ? 1 : 0) - (pad.leftShoulder.wasPressedThisFrame ? 1 : 0) : 0;
        nav.Tab = q ? -1 : e ? 1 : shoulders;
        return nav;
    }

    // The frame a bind row's capture, or CONTROLLER's map listening (option B), last read the devices, or a finger answered the map
    // (MergePhysical keeps that frame's presses out of the game).
    int captureFrame = -1;

    /// <summary>The menus with a pad or a keyboard: the sheet's rows and its RESUME / END RUN, END RUN's question, TRY AGAIN.</summary>
    void NavigateMenus()
    {
        // A finger has just answered CONTROLLER's map in this frame (ProcessTouches): what a pad or a keyboard pressed in it was the
        // capture's too, and a direction held waits for its release, as below.
        if (captureFrame == Time.frameCount)
        {
            ReadMenuNav();
            navRepeatAt = float.PositiveInfinity;
            FrontRoomsInput.HoldPadMenu();
            return;
        }
        // A row listening for a control reads the devices itself (FrontRoomsBindCapture, 2026-11-01): no menu button acts
        // meanwhile. Before the touch check: a touch player taps a pad row too.
        if (menuState == MenuState.Settings && FrontRoomsBindCapture.Busy)
        {
            captureFrame = Time.frameCount;
            // A direction held meanwhile (W being bound, a d-pad press) waits for its release once the capture ends, as the
            // desktop's map pages do (FrontRoomsInput.HoldPadMenu): it never moves the focus off the row just bound.
            ReadMenuNav();
            navRepeatAt = float.PositiveInfinity;
            if (FrontRoomsBindCapture.Update()) SettingsRowRequested?.Invoke(ActiveSettingsRow, RowExplain);
            return;
        }
        // CONTROLLER's map listening for a button or asking to swap reads the devices itself (B or MENU cancels, A swaps), as the
        // desktop's map page: no menu button acts meanwhile, and a direction held waits for its release.
        if (menuState == MenuState.Settings && PadMap != null && PadMap.Capturing)
        {
            // Option B (Red 12-20: MENU cancels listening, never bound): the press that ends it, MENU, Esc or B, stays out of
            // the game's frame as a bind row's does (MergePhysical), so cancelling never also closes the sheet and resumes.
            captureFrame = Time.frameCount;
            ReadMenuNav();
            navRepeatAt = float.PositiveInfinity;
            PadMap.UpdateCapture();
            FrontRoomsInput.HoldPadMenu();
            return;
        }
        if (!ExternalInput) { FocusChip = Button.None; return; }
        var nav = ReadMenuNav();
        switch (menuState)
        {
            case MenuState.Settings when SettingsPeek:
                if (nav.Confirm || nav.Back || nav.Preview) SettingsPeek = false;
                // A narrow sheet's ROW CARD: ← → (or ↑ ↓: the card is a list) step its choice, never on the press that hands the
                // sheet to this pad or keyboard (it only shows the bar). A pictures sheet's phone-row peek steps its row the same
                // way with no card (PicturesPeekSteps; agreed with 设置菜单, 2026-12-05).
                else if (nav.Dir != Vector2Int.zero && (PeekCardRect.width > 0f || PicturesPeekSteps) && Time.frameCount != modeChangedFrame)
                    StepPeekCard(nav.Dir.x != 0 ? nav.Dir.x : -nav.Dir.y);
                return;
            case MenuState.Settings when RestartConfirmationOpen:
            {
                // CANCEL · RESTART on a line, QUIT TO TITLE under them.
                if (FocusChip != Button.RestartCancel && FocusChip != Button.RestartConfirm && FocusChip != Button.ReturnTitle) FocusChip = Button.RestartCancel;
                if (nav.Dir.x != 0 && FocusChip != Button.ReturnTitle) FocusChip = FocusChip == Button.RestartCancel ? Button.RestartConfirm : Button.RestartCancel;
                else if (nav.Dir.y < 0) FocusChip = Button.ReturnTitle;
                else if (nav.Dir.y > 0 && FocusChip == Button.ReturnTitle) FocusChip = Button.RestartCancel;
                if (nav.Confirm) PressChip(FocusChip);
                else if (nav.Back) PressChip(Button.RestartCancel);
                return;
            }
            case MenuState.Settings:
                NavigateSheet(nav);
                return;
            case MenuState.Caught:
                FocusChip = Button.TryAgain;
                if (nav.Confirm && TryAgainReady) PressChip(Button.TryAgain);
                return;
            default:
                FocusChip = Button.None;
                return;
        }
    }

    void NavigateSheet(MenuNav nav)
    {
        if (nav.Tab != 0)
        {
            var n = FrontRoomsSettingsMenu.Tabs.Length;
            SettingsTab = FrontRoomsSettingsMenu.Tabs[(((int)SettingsTab + nav.Tab) % n + n) % n];
            FrontRoomsSettingsMenu.LatchControlsOrder();
            SettingsScroll = 0f;
            scrollVelocity = 0f;
            FocusChip = Button.None;
            ActiveSettingsRow = -1;
            CloseAllRows();
            UpdateSettingsSlots();
            FocusFirstRow();
            FrontRoomsMobileInteractionEvents.MenuConfirmed();
            // Dealt in from the key's side, as read before the wrap: Q on GRAPHICS brings ASSIST from the left (SPEC §8.1).
            RaiseGroupSwitched(nav.Tab);
            return;
        }
        // B or Esc closes the open row; a second resumes (SETTINGS_MOTION.md).
        if (nav.Back) { if (MapUnfolded) SetMapUnfolded(false); else if (LanguageUnfolded) SetLanguageUnfolded(false); else if (OpenSettingsRow >= 0) SetOpenRow(-1); else PressChip(Button.SettingsClose); return; }
        if (FocusChip == Button.Restart || FocusChip == Button.SettingsClose)
        {
            // The header: END RUN, RESUME (left to right); down goes back to the rows.
            if (nav.Dir.x != 0) FocusChip = FocusChip == Button.Restart ? Button.SettingsClose : Button.Restart;
            else if (nav.Dir.y < 0) { FocusChip = Button.None; FocusFirstRow(); openArmed = true; }
            if (nav.Confirm) PressChip(FocusChip);
            return;
        }
        if (SlotRow(ActiveSettingsRow) == null) FocusFirstRow();
        // LANGUAGE's grid has the pad and the keys: ↑ ↓ a line up or down, past its edge they fold it and go on to the next row;
        // ← → the next charm; A picks (the grid stays).
        var gridRow = SlotRow(ActiveSettingsRow);
        if (LanguageUnfolded && gridRow != null && gridRow.Kind == FrontRoomsSettingsMenu.Kind.Language && LanguageStrip != null)
        {
            if (nav.Dir.y != 0 && LanguageStrip.StepRow(nav.Dir.y < 0 ? 1 : -1)) return;
            if (nav.Dir.y != 0) SetLanguageUnfolded(false);
            else if (nav.Dir.x != 0) { LanguageStrip.Step(nav.Dir.x); return; }
            else if (nav.Confirm && Time.frameCount != modeChangedFrame) { LanguageStrip.PickHighlighted(); return; }
        }
        // CONTROLLER's map has the pad and the keys, as the desktop's map page: ← → the next callout, ↑ ↓ fold it and go on to the
        // next row, A listens for a button for the chosen one, X puts it back, Y presses DEFAULTS (twice puts every button back).
        var mapRow = SlotRow(ActiveSettingsRow);
        if (MapUnfolded && mapRow != null && mapRow.Key == FrontRoomsSettingsMenu.Key.PadMap && PadMap != null)
        {
            var fresh = Time.frameCount == modeChangedFrame;
            if (nav.Dir.y != 0) SetMapUnfolded(false);
            else if (nav.Dir.x != 0) { PadMap.Step(nav.Dir.x); followChosen = true; return; }
            else if (nav.Confirm && !fresh) { PadMap.BeginCapture(); return; }
            else if (nav.Reset && !fresh) { PadMap.ResetChosen(); return; }
            else if (nav.Preview && !fresh) { PressMapDefaults(); return; }
            else return;
        }
        if (nav.Dir.y != 0)
        {
            // The first ↑ ↓ on a fresh sheet or tab opens the focused row where it is; then each opens the next and closes the
            // last, and the list follows (SETTINGS_MOTION.md, as the desktop).
            if (openArmed && OpenSettingsRow < 0 && Opens(SlotRow(ActiveSettingsRow))) { openArmed = false; SetOpenRow(ActiveSettingsRow); return; }
            openArmed = false;
            var next = NextRow(ActiveSettingsRow, nav.Dir.y < 0 ? 1 : -1);
            if (next >= 0) { ActiveSettingsRow = next; SetOpenRow(next); FollowRow(next); }
            else if (nav.Dir.y > 0) { FocusChip = Button.SettingsClose; ActiveSettingsRow = -1; SetOpenRow(-1); }
            return;
        }
        var row = SlotRow(ActiveSettingsRow);
        if (row == null) return;
        // X: the row back to its default, then the game redraws the sheet as after a tap (RowExplain changes nothing itself);
        // Y or Space on a picture row: its preview. The header chips returned above, so neither acts on RESUME or END RUN; nor on the press
        // that switched the sheet to this pad or keyboard, which only shows the focus (2026-10-31).
        var handedOver = Time.frameCount == modeChangedFrame;
        // CONTROLLER's map row, as the desktop's: A or → unfolds it.
        if (row.Key == FrontRoomsSettingsMenu.Key.PadMap && !handedOver && (nav.Confirm || nav.Dir.x > 0)) { SetMapUnfolded(true); FollowRow(ActiveSettingsRow); return; }
        if (nav.Reset && !handedOver) { FrontRoomsSettingsMenu.ResetRow(row); ApplySettingsRow(ActiveSettingsRow, RowExplain); return; }
        if ((nav.Preview || nav.Space) && !handedOver && PictureFor(row)) { ApplySettingsRow(ActiveSettingsRow, RowPreview); return; }
        if (nav.Dir.x != 0)
        {
            if (row.Kind == FrontRoomsSettingsMenu.Kind.Switch) ApplySettingsRow(ActiveSettingsRow, RowActivate);
            else if (row.Kind == FrontRoomsSettingsMenu.Kind.Language) LanguageStrip?.Step(nav.Dir.x);
            else if (row.Kind == FrontRoomsSettingsMenu.Kind.Segments || row.Kind == FrontRoomsSettingsMenu.Kind.Slider)
            {
                var to = Mathf.Clamp(row.Index + nav.Dir.x, 0, (row.Options != null ? row.Options.Length : 1) - 1);
                if (to != row.Index) ApplySettingsRow(ActiveSettingsRow, RowSet + to);
            }
            return;
        }
        // A on a picture row that is not a switch shows it full screen, open or closed, as the desktop's A (DV:551); Enter never does.
        if (nav.PadConfirm && !handedOver && row.Visual && row.Kind != FrontRoomsSettingsMenu.Kind.Switch) { ApplySettingsRow(ActiveSettingsRow, RowPreview); return; }
        // A row B closed opens again before A works its control (as Enter on the desktop).
        if (nav.Confirm && !handedOver && Opens(row) && OpenSettingsRow != ActiveSettingsRow) { openArmed = false; SetOpenRow(ActiveSettingsRow); FollowRow(ActiveSettingsRow); return; }
        // A too (2026-11-01): the A that hands the sheet to a pad only shows the focus, so it never starts a bind row's capture.
        // LANGUAGE folded, as the desktop: A picks the charm chosen along the rail, or on the current one unfolds the grid.
        if (nav.Confirm && !handedOver && row.Kind == FrontRoomsSettingsMenu.Kind.Language)
        {
            if (LanguageStrip != null && LanguageStrip.HighlightedLanguage != FrontRoomsLanguage.Current) LanguageStrip.PickHighlighted();
            else { SetLanguageUnfolded(true); FollowRow(ActiveSettingsRow); }
        }
        else if (nav.Confirm && !handedOver) ApplySettingsRow(ActiveSettingsRow, RowActivate);
    }

    // The view's re-deal (SPEC §7.1, §8.1): the side, and the switch clock's zero a frame back, at most 1/60 s, as the desktop's.
    void RaiseGroupSwitched(int side) =>
        SettingsGroupSwitched?.Invoke(side < 0 ? -1 : 1, FrontRoomsTouchMotion.Now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f));

    void FocusFirstRow()
    {
        var first = NextRow(-1, 1);
        ActiveSettingsRow = first;
        if (first >= 0) KeepRowInView(first);
    }

    /// <summary>The next settings row (not a header) after <paramref name="from"/> in list order, or -1.</summary>
    int NextRow(int from, int step)
    {
        var at = -1;
        for (var i = 0; i < slots.Count; i++) if (slots[i].Id == from && !slots[i].Header) { at = i; break; }
        for (var i = at < 0 ? (step > 0 ? 0 : slots.Count - 1) : at + step; i >= 0 && i < slots.Count; i += step)
            if (!slots[i].Header && slots[i].Row != null) return slots[i].Id;
        return -1;
    }

    /// <summary>Scrolls the list so a focused row is in view, at once (a fresh sheet or tab).</summary>
    void KeepRowInView(int id)
    {
        var view = SettingsScrollViewport;
        following = false;
        foreach (var s in slots)
        {
            if (s.Id != id || s.Header) continue;
            var top = s.Rect.yMax + SettingsScroll;
            var bottom = s.Rect.yMin + SettingsScroll;
            if (top > view.yMax) SettingsScroll = Mathf.Clamp(view.yMax - s.Rect.yMax, 0f, SettingsScrollMax);
            else if (bottom < view.yMin) SettingsScroll = Mathf.Clamp(view.yMin - s.Rect.yMin, 0f, SettingsScrollMax);
            scrollVelocity = 0f;
            return;
        }
    }

    /// <summary>A pad's or a keyboard's press of a menu chip: what a tap on it does.</summary>
    void PressChip(Button button)
    {
        switch (button)
        {
            case Button.Restart:
            case Button.RestartConfirm:
            case Button.TryAgain:
                frameRestartDown = true;
                break;
            case Button.SettingsClose:
                frameSettingsDown = true;
                break;
            case Button.RestartCancel:
                RestartCancelRequested?.Invoke();
                break;
            case Button.ReturnTitle:
                ReturnTitleRequested?.Invoke();
                break;
            default:
                return;
        }
        FrontRoomsMobileInteractionEvents.MenuConfirmed();
    }

    void BeginFrame()
    {
        frameMove = Vector2.zero;
        frameLook = Vector2.zero;
        frameUseDown = framePauseDown = frameStartDown = frameSettingsDown = frameRestartDown = frameShotBack = false;
        frameZoom = 0f;
        frameZoomToggle = false;
        // A78: all three phone presses are one frame long, or the first set-aside's PhoneLowerDown would stand and a bring-back
        // would raise and lower the phone on alternate frames (review F6).
        framePhoneDown = frameRaiseDown = frameLowerDown = false;
    }

    Vector2 lastLayoutPixels;
    Rect lastLayoutSafe;
    float lastLayoutScale;
    int lastDuoDisplay;
    bool pauseOnUnfold;

    // R6 (Red, 2026-10-29): unfolding the Duo mid-run opens the settings page, the pause, as the pause button would. A live
    // close-up is still mid-run (A43): the press leaves it first, as Esc does (no pause inside a close-up), then the next pauses.
    void ApplyUnfoldPause()
    {
        if (!pauseOnUnfold) return;
        if (menuState == MenuState.Inspect) { framePauseDown = true; return; }
        pauseOnUnfold = false;
        if (menuState == MenuState.Playing) framePauseDown = true;
    }

    /// <summary>One line per change of the view's geometry (a fold, a rotation, a resize): what the layout is built from.</summary>
    static void LogLayout(Vector2 pixels, Rect safePx, float scale)
    {
        var shape = FrontRoomsHandheld.Shape;
        var pt = pixels / scale;
        var sb = new System.Text.StringBuilder("[HandheldLayout] frame ");
        sb.Append(F(pt.x)).Append(" x ").Append(F(pt.y)).Append(" pt @").Append(scale.ToString("0.###"))
          .Append(" (display ").Append(FrontRoomsHandheld.DisplayScale.ToString("0.###")).Append(")")
          .Append(" interface ").Append(FrontRoomsHandheld.InterfaceOrientation)
          .Append(" safe L ").Append(F(safePx.xMin / scale)).Append(" R ").Append(F((pixels.x - safePx.xMax) / scale))
          .Append(" T ").Append(F((pixels.y - safePx.yMax) / scale)).Append(" B ").Append(F(safePx.yMin / scale))
          .Append(" bleed B ").Append(F(shape.BleedSafe.yMin)).Append(" T ").Append(F(pt.y - shape.BleedSafe.yMax))
          .Append(shape.CameraBandRemoved ? " (camera band removed)" : string.Empty)
          .Append(" corners BL ").Append(F(shape.Corners.x)).Append(" BR ").Append(F(shape.Corners.y))
          .Append(" TL ").Append(F(shape.Corners.z)).Append(" TR ").Append(F(shape.Corners.w));
        foreach (var r in shape.Cutouts)
            sb.Append(" | cutout x ").Append(F(r.x)).Append(" y ").Append(F(r.y)).Append(" w ").Append(F(r.width)).Append(" h ").Append(F(r.height));
        foreach (var r in FrontRoomsHandheld.DivisionRegionsPoints)
            sb.Append(" | division x ").Append(F(r.x)).Append(" y ").Append(F(r.y)).Append(" w ").Append(F(r.width)).Append(" h ").Append(F(r.height));
        Debug.Log(sb.ToString());
    }

    static string F(float v) => v.ToString("0.#");

    void RefreshLayout()
    {
        var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        var safePx = FrontRoomsHandheld.SafeAreaPixels;
        // The bleed safe area: iOS's, less a camera band it folded in. Whatever touches that camera gives way on its own.
        var safe = FrontRoomsHandheld.Shape.BleedSafe;
        var pixels = FrontRoomsHandheld.ScreenPixels;
        if (lastLayoutPixels != Vector2.zero && (pixels != lastLayoutPixels || safePx != lastLayoutSafe || !Mathf.Approximately(scale, lastLayoutScale)))
        {
            // Fingers belong to the old view geometry. A fold/resize cancels them without changing the game/menu.
            ClearTouchState();
            scrollVelocity = 0f;
        }
        if (pixels != lastLayoutPixels || safePx != lastLayoutSafe || !Mathf.Approximately(scale, lastLayoutScale)) LogLayout(pixels, safePx, scale);
        var duoDisplay = FrontRoomsHandheld.DuoDisplay;
        var midRun = menuState == MenuState.Playing || (menuState == MenuState.Inspect && CloseUpRunsLive);
        if (lastDuoDisplay == FrontRoomsHandheld.DuoOuter && duoDisplay == FrontRoomsHandheld.DuoInner && midRun) pauseOnUnfold = true;
        // An in-between window during the move (fills neither display) keeps the last display, so outer → ? → inner still counts.
        if (duoDisplay != FrontRoomsHandheld.DuoNone) lastDuoDisplay = duoDisplay;
        lastLayoutPixels = pixels;
        lastLayoutSafe = safePx;
        lastLayoutScale = scale;
        var edgeGuard = 0f;
#if UNITY_ANDROID
        edgeGuard = 24f;
#endif
        // A pad or a keyboard in use keeps the sheet's foot for the prompt bar (D3): the list ends above it. No LEFT-HANDED since
        // 2026-12-04 (Red, 20:45): the stick is always on the left. A78: USE's BACK gives way to the raised glass, the phone's
        // ScreenRect in points while the rules say raised (BUILD_BRIEF B8); A91 (2026-12-06): to the whole raised phone, its body's
        // box (BodyRect) with the glass. Pause (at the right bleed again since 2026-12-11) hides where that box meets it, whatever
        // the phone's pose until it is away (PauseHidden), so the box is kept every frame.
        var glassPx = PhoneGlassPx();
        var bodyPx = PhoneBodyPx();
        if (glassPx.width > 0f && glassPx.height > 0f && bodyPx.width > 0f && bodyPx.height > 0f)
            glassPx = Rect.MinMaxRect(Mathf.Min(glassPx.xMin, bodyPx.xMin), Mathf.Min(glassPx.yMin, bodyPx.yMin),
                Mathf.Max(glassPx.xMax, bodyPx.xMax), Mathf.Max(glassPx.yMax, bodyPx.yMax));
        PhoneBox = glassPx.width > 0f && glassPx.height > 0f
            ? new Rect(glassPx.x / scale, glassPx.y / scale, glassPx.width / scale, glassPx.height / scale) : Rect.zero;
        var raisedGlass = FrontRoomsPhone.Raised ? PhoneBox : Rect.zero;
        Layout = new FrontRoomsTouchLayout(FrontRoomsHandheld.ScreenPoints, safe, controlsScale * FrontRoomsHandheld.DeviceControlsScale, false, FrontRoomsHandheld.IsTablet, edgeGuard, ExternalInput,
            raisedGlass);
    }

    // ------------------------------------------------------------ public api

    public void SetMenuState(MenuState state)
    {
        if (menuState == state) return;
        // A43: leaving a live close-up keeps the left finger on the stick. Backing away is one move, and the thumb is already
        // there when a threat ends the close-up. Every other change of state starts clean.
        var keepStick = menuState == MenuState.Inspect && state == MenuState.Playing && CloseUpRunsLive;
        if (state != MenuState.Inspect) CloseUpRunsLive = false;
        menuState = state;
        menuStateSince = FrontRoomsTouchMotion.Now;
        if (state != MenuState.Paused && state != MenuState.Settings) RestartConfirmationOpen = false;
        // The sheet opening enters CONTROLS' list: the scheme in hand first (Red, 2026-11-01); leaving it ends a capture.
        if (state == MenuState.Settings) { SettingsScroll = 0f; scrollVelocity = 0f; ActiveSettingsRow = -1; CloseAllRows(); FrontRoomsSettingsMenu.LatchControlsOrder(); }
        else FrontRoomsBindCapture.Cancel();
        SettingsPeek = false;
        if (state != MenuState.Playing) SaveTaughtIfPending();
        TranscriptScroll = 0f;
        if (keepStick) ClearTouchStateButStick(); else ClearTouchState();
    }

    // ------------------------------------------------------------ teaching (X2)

    const string TaughtSlowKey = "FrontRooms.Touch.Taught.Slow";
    const string TaughtRunKey = "FrontRooms.Touch.Taught.Run";
    static bool taughtSavePending;

    /// <summary>SLOW · UNHEARD is learned (a counted creep after the Relay's release): the stick's slot stops teaching it.</summary>
    public static bool TaughtSlow => PlayerPrefs.GetInt(TaughtSlowKey, 0) != 0;
    /// <summary>The RUN preview is learned (the first stick crossing, or 4 s of preview shown).</summary>
    public static bool TaughtRun => PlayerPrefs.GetInt(TaughtRunKey, 0) != 0;
    /// <summary>Seconds the RUN preview has shown in all (it retires at 4 s); clearing its flag starts it again.</summary>
    public static float PreviewShownFor;

    /// <summary>
    /// Marks a teaching word learned or not. Straight to PlayerPrefs (no FrontRoomsSettings.Changed, no rebuild); the
    /// Save waits for the next menu or app pause, never the retire frame. A lost flag only shows a hint again.
    /// </summary>
    public static void SetTaught(bool slow, bool learned)
    {
        PlayerPrefs.SetInt(slow ? TaughtSlowKey : TaughtRunKey, learned ? 1 : 0);
        if (!slow && !learned) PreviewShownFor = 0f;
        taughtSavePending = true;
    }

    /// <summary>STICK HINTS reads ON while a word this run mode can show is unlearned (BUTTON has no preview).</summary>
    public static bool StickHintsOn => !TaughtSlow || (FrontRoomsSettings.TouchSprintSocket && !TaughtRun);

    static void SaveTaughtIfPending()
    {
        if (!taughtSavePending) return;
        taughtSavePending = false;
        PlayerPrefs.Save();
    }

    // ------------------------------------------------------------ teaching (A78's first-time cues, GESTURE_SPEC section 16)

    /// <summary>The first-time cues, one switch (BUILD_BRIEF section 1): L2, the edge mark where the phone comes back, and L3, PUT AWAY
    /// on the raised phone's plastic. On: Red's question 2, option 3, both (2026-12-05 00:39, "全部按推荐").</summary>
    public static bool PhoneCues = true;
    /// <summary>The cues' learned flags, X2's prefix (TCD:78), read and written by PHONE HINTS through FrontRoomsPhoneHints (L7).</summary>
    public const string TaughtPhoneEdgeKey = "FrontRooms.Touch.Taught.PhoneEdge";
    public const string TaughtPhoneAsideKey = "FrontRooms.Touch.Taught.PhoneAside";
    /// <summary>L2 is learned: two committed bring-backs from the band.</summary>
    public static bool TaughtPhoneEdge => PlayerPrefs.GetInt(TaughtPhoneEdgeKey, 0) != 0;
    /// <summary>L3 is learned: the first set-aside by touch, or 60 s shown in all.</summary>
    public static bool TaughtPhoneAside => PlayerPrefs.GetInt(TaughtPhoneAsideKey, 0) != 0;
    /// <summary>PHONE HINTS' touch half (L7): ON while either cue is unlearned and the cues are built on (PhoneCues), so the row
    /// never reads ON for marks that cannot show (FrontRoomsPhoneHints.PhoneHintsOn reads it; the integration, 12-05).</summary>
    public static bool PhoneCuesOn => PhoneCues && (!TaughtPhoneEdge || !TaughtPhoneAside);
    /// <summary>Seconds L3 has shown in all this launch (it retires at 60 s, as N30's hints); clearing its flag starts it again.</summary>
    public static float AsideCueShownFor;
    /// <summary>Bring-backs committed from the band this launch toward L2's two; clearing its flag starts them again.</summary>
    public static int EdgeReturns;

    /// <summary>Marks L2 (<paramref name="edge"/>) or L3 learned or not, as SetTaught does X2's words: straight to PlayerPrefs, saved at
    /// the next menu or app pause.</summary>
    public static void SetPhoneTaught(bool edge, bool learned)
    {
        PlayerPrefs.SetInt(edge ? TaughtPhoneEdgeKey : TaughtPhoneAsideKey, learned ? 1 : 0);
        if (!learned) { if (edge) EdgeReturns = 0; else AsideCueShownFor = 0f; }
        taughtSavePending = true;
    }

    /// <summary>PHONE HINTS' write for the touch cues (L7): OFF retires both, ON gives both back.</summary>
    public static void SetPhoneCuesTaught(bool learned)
    {
        SetPhoneTaught(true, learned);
        SetPhoneTaught(false, learned);
    }

    /// <summary>A bring-back from the band committed (the play's, the dock's or a close-up's): L2 retires after the second.</summary>
    static void CountEdgeReturn()
    {
        if (TaughtPhoneEdge) return;
        EdgeReturns++;
        if (EdgeReturns >= 2) SetPhoneTaught(true, true);
    }

    /// <summary>
    /// END RUN's 10-24 question (END THIS RUN? CANCEL · RESTART / QUIT TO TITLE). The game no longer opens it: since Red's
    /// 2026-10-30 "在回退标题前不用确认一下" END RUN goes back to the title at once. Kept, with its layout tests, for a question
    /// that may come back.
    /// </summary>
    public void SetRestartConfirmation(bool open)
    {
        RestartConfirmationOpen = open && (menuState == MenuState.Paused || menuState == MenuState.Settings);
    }

    /// <summary>USE's centre now: in a close-up USE is BACK, moved to the lower right, clear of the transcript panel and
    /// the framed plan (contract T2).</summary>
    public Vector2 UseCenterNow => menuState == MenuState.Inspect ? Layout.InspectBackCenter : Layout.UseCenter;
    /// <summary><see cref="UseCenterNow"/> before it gives way to a camera or a rounded corner.</summary>
    public Vector2 UseCenterNowBase => menuState == MenuState.Inspect ? Layout.InspectBackCenterBase : Layout.UseCenterBase;

    /// <summary>A camera takeover's HUD fade, 0..1 (the rig's HudFade): the desktop HUD fades with it, and so does USE unless a thumb holds it.</summary>
    public float Takeover { get; private set; }

    public void SetTakeover(float value) => Takeover = Mathf.Clamp01(value);

    public void SetWinded(bool value)
    {
        if (Winded == value) return;
        Winded = value;
        if (Winded) SetRunning(false);
    }

    /// <summary>Binds what the crosshair is on. Losing the target releases a held USE so a stale hold never leaks into the next one.</summary>
    public void SetUsePrompt(UsePrompt prompt)
    {
        prompt.Progress = Mathf.Clamp01(prompt.Progress);
        if (prompt == CurrentUsePrompt) return;
        var lost = !prompt.AllowsPress;
        CurrentUsePrompt = prompt;
        if (lost && useId >= 0) ReleaseUse();
    }

    public void ClearUsePrompt() => SetUsePrompt(UsePrompt.Hidden);

    /// <summary>When the broken door USE names last answered a try (FrontRoomsTouchMotion.Now): the view swings USE once.</summary>
    public float BrokenTriedAt { get; private set; } = float.NegativeInfinity;

    /// <summary>The broken door USE names answered a try (USE, or a tap on it) with the map's Broken: it won't shut.</summary>
    public void NoteBrokenTried() => BrokenTriedAt = FrontRoomsTouchMotion.Now;

    /// <summary>Reads the touch preferences (Settings › TOUCH).</summary>
    public void ApplySavedSettings()
    {
        controlsScale = Mathf.Clamp(FrontRoomsSettings.TouchControlsScalePercent / 100f, .8f, 1.4f);
        lookDegreesPerPoint = BaseLookDegreesPerPoint * FrontRoomsSettings.TouchLookSpeedPercent / 100f;
        invertLook = FrontRoomsSettings.TouchInvertLook;
        gyroMode = Mathf.Clamp(FrontRoomsSettings.TouchGyroMode, 0, 2);
        var floating = FrontRoomsSettings.TouchFloatingStick;
        if (floating != floatingStick) { floatingStick = floating; ClearTouchState(); }
        // The preference keeps its old name: TouchSprintSocket true = run with the stick.
        var stickRun = FrontRoomsSettings.TouchSprintSocket;
        if (stickRun != runStickMode) { runStickMode = stickRun; SetRunning(false); }
        FrontRoomsMobileHaptics.GameplayEnabled = FrontRoomsSettings.TouchHaptics;
        FrontRoomsMobileHaptics.ControlsEnabled = FrontRoomsSettings.TouchHapticsControls;
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        EnableGyroIfNeeded();
#endif
        RefreshLayout();
    }

    // ----------------------------------------------------------------- stick

    void UpdateStick()
    {
        // The phone up (A72): the slow walk only. A run the raise meets ends, and while the phone stays up the run line takes no
        // crossing until the thumb is back inside the ring or pulled back (the run's own way out): a thumb held past it is no
        // RUN, as a run key held into the raise is none. A fresh crossing, or a tap on the RUN button, is RUN, which puts the
        // phone away (A79, Red 2026-12-04 23:55 "方案3，不自动拿回"): a run begun this frame stays, the frame's SprintHeld, and
        // FrontRoomsPhoneHost lowers the phone before the game reads it. The phone down by any input frees the line. Winded, a
        // fresh crossing is RUN's press too, with no run (系统设计 2026-12-05c, below).
        var phoneUp = FrontRoomsPhone.Raised;
        if (phoneUp && Running && runBeganFrame != Time.frameCount) { SetRunning(false); runLineSpent = true; }
        if (!phoneUp) runLineSpent = false;
        // With breath back the line's own run takes over (a thumb still past it runs again, as today).
        if (!Winded) windedPastLine = false;
        if (moveId < 0)
        {
            runLineSpent = false;
            windedPastLine = false;
            StickOrigin = floatingStick ? StickOrigin : Layout.StickRest;
            StickThumb = StickOrigin;
            CurrentGait = FrontRoomsGait.Still;
            RunReach = 0f;
            return;
        }
        var L = Layout;
        var offset = moveFinger - StickOrigin;
        if (menuState == MenuState.Inspect)
        {
            // A close-up: the hidden stick's pull-back is the desktop S (it leaves); nothing walks or runs.
            var back = offset.y < -L.ShotBackDepth;
            if (back && !shotBackArmed) { frameShotBack = true; shotBackArmed = true; }
            else if (!back) shotBackArmed = false;
            StickThumb = StickOrigin;
            CurrentGait = FrontRoomsGait.Still;
            RunReach = 0f;
            return;
        }
        var r = L.StickRadius;
        var magnitude = offset.magnitude;
        var ahead = magnitude > .001f && Vector2.Angle(Vector2.up, offset) <= RunHalfAngle;
        if (magnitude < r || offset.y < 0f) runLineSpent = windedPastLine = false;
        var canRun = runStickMode && !Winded && !runLineSpent;
        // 系统设计's ruling 2026-12-05c (A79: "RUN puts the phone away" has no exception; a winded player who sees the Relay must
        // not stay at the raised slow walk): winded, the line still refuses the run, but a fresh crossing with the phone up is RUN's
        // press for this frame alone (WindedRunPressed), so the host puts the phone away and the game, refusing the run, walks.
        // Once a crossing, until the thumb is back inside the ring or pulled back (the run's own way out) or lifts: a thumb resting
        // past the line, refused before the raise or met by it (spent), is no press, as a run key held into the raise is none.
        if (runStickMode && Winded && !runLineSpent && !Running && !windedPastLine && ahead && magnitude >= L.RunLineRadius)
        {
            windedPastLine = true;
            if (phoneUp) windedRunFrame = Time.frameCount;
        }

        // Run past the ring (Red, 2026-10-08): in at the line 24 pt beyond the ring, ahead, with a click you feel;
        // out once the thumb is back inside the ring (or pulled back). Between the two the gait holds, so a thumb
        // resting near the edge never flickers. Alien: Isolation's sprint fired at the edge itself and broke stealth.
        if (canRun)
        {
            if (!Running) { if (ahead && magnitude >= L.RunLineRadius) SetRunning(true); }
            else if (magnitude < r || offset.y < 0f) SetRunning(false);
        }
        else if (!runStickMode && Running)
        {
            // A RUN-button run also ends on a pull back, and as the thumb, once past the quiet circle, comes back inside it: easing off is
            // how a run goes quiet, as a pad's does under half its tilt (2026-12-20, FrontRoomsInput.StickRunStep). A thumb that has not
            // left the circle yet, set down on the stick after its tap on RUN, keeps it.
            if (magnitude >= L.SlowRadius + L.SlowHysteresis) runPushed = true;
            if ((offset.y <= 0f && magnitude > L.StickDeadZone) || (runPushed && magnitude < L.SlowRadius - L.SlowHysteresis)) SetRunning(false);
        }
        RunReach = Running ? 1f : canRun && ahead ? Mathf.Clamp01((magnitude - r) / Mathf.Max(1f, L.RunLineRadius - r)) : 0f;

        // A pull well below the centre is the desktop S: it cancels a shot that allows it.
        var pulledBack = offset.y < -L.ShotBackDepth;
        if (pulledBack && !shotBackArmed) { frameShotBack = true; shotBackArmed = true; }
        else if (!pulledBack) shotBackArmed = false;

        // Three gaits, one speed each, toward the thumb: slow inside 36 pt (the Relay can't hear it), walk beyond
        // (the desktop walk), run past the line (the desktop sprint).
        if (magnitude <= L.StickDeadZone) CurrentGait = FrontRoomsGait.Still;
        else if (Running) CurrentGait = FrontRoomsGait.Run;
        else
        {
            var walking = CurrentGait == FrontRoomsGait.Walk || CurrentGait == FrontRoomsGait.Run;
            var edge = L.SlowRadius + (walking ? -L.SlowHysteresis : L.SlowHysteresis);
            CurrentGait = magnitude >= edge ? FrontRoomsGait.Walk : FrontRoomsGait.Slow;
        }
        // The game slows any move while the phone is up (FrontRoomsInput's lock); the stick shows the gait it gets. A run begun
        // this frame is RUN: the phone goes away before the game reads the move, so it takes the run's whole move (A79); a winded
        // RUN's press as well, which the game walks (2026-12-05c).
        if (phoneUp && !Running && !WindedRunPressed && CurrentGait != FrontRoomsGait.Still) CurrentGait = FrontRoomsGait.Slow;
        frameMove = CurrentGait == FrontRoomsGait.Still ? Vector2.zero
            : offset / magnitude * (CurrentGait == FrontRoomsGait.Slow ? SlowSpeedShare : 1f);

        // The drawn thumb stays inside the ring, except ahead, where it follows the finger to just over the line.
        var reach = canRun && (ahead || Running) ? L.RunThumbReach : r;
        StickThumb = StickOrigin + Vector2.ClampMagnitude(offset, reach);
    }

    void SetRunning(bool value)
    {
        if (Running == value) return;
        Running = value;
        runPushed = false;
        if (value) runBeganFrame = Time.frameCount;
        FrontRoomsMobileInteractionEvents.RunChanged(value);
        RunChanged?.Invoke(value);
    }

    // Into a hide spot, or out of one: a RUN-button run ends (2026-12-20). The thumb can stay on the stick through the whole hide, and
    // the run stayed on with it, so LEAVE burst out running; the pad's click and TOGGLE end there too (FrontRoomsInput.HookGait). The
    // run line is the thumb's own reach past the ring and stays as it is.
    void OnHideSpot(FrontRoomsHideSpot spot) { if (!runStickMode) SetRunning(false); }

    // -------------------------------------------------------------- settings

    void UpdateSettingsSlots()
    {
        slots.Clear();
        if (menuState != MenuState.Settings) return;
        var L = Layout;
        var list = L.SettingsListRect;
        const float header = 30f;
        var rows = FrontRoomsSettingsMenu.Rows(SettingsTab);
        var tabBase = 1000 + (int)SettingsTab * 100;
        var now = FrontRoomsTouchMotion.Now;
        var m = FrontRoomsSettingsMenu.Touch;
        var y = list.yMax;
        for (var i = 0; i < rows.Count; i++)
        {
            var r = rows[i];
            // A sheet with the GRAPHICS picture reads the frame rate in its corner, as the desktop does (Red, 2026-11-01); the
            // phone's list keeps the row, and its second line draws the frame times.
            if (r.Kind == FrontRoomsSettingsMenu.Kind.Meter && L.SettingsPictures) continue;
            if (r.Kind == FrontRoomsSettingsMenu.Kind.Header)
            {
                slots.Add(new SettingsSlot { Id = -1, Header = true, Label = r.Label, Rect = new Rect(list.x, y - header, list.width, header), Rest = header });
                y -= header;
                continue;
            }
            // Half padding was for the 418 pt list (Row.Compact): a list with room for the whole padding gives it back, so the
            // open row's notes fit their choices. Every frame after Rows set it, so the hit test and the view agree.
            if (r.Compact)
            {
                r.Compact = false;
                if (FrontRoomsSettingsMenu.TextWidth(r.Label, m.Label, false) + 22f + FrontRoomsSettingsMenu.ControlWidth(r, m) > list.width) r.Compact = true;
            }
            var id = tabBase + i;
            // LANGUAGE is as tall as its keychain strip, so the strip never hangs over the next row. An open row grows under its
            // first line to its open height (SETTINGS_MOTION.md): the rows below move down, nothing inside it moves.
            var rest = FrontRoomsTouchLayout.SettingsRowHeightOf(r);
            var motion = MotionOf(id);
            var open = OpenAmount(motion, now);
            var h = open > 0f ? Mathf.Lerp(rest, OpenHeightOf(r, list.width), open) : rest;
            // LANGUAGE grows under its head by its grid's height as the grid unfolds.
            var fold = r.Kind == FrontRoomsSettingsMenu.Kind.Language ? LanguageFoldAmount(now) : 0f;
            if (fold > 0f) h = rest + LanguageGridHeight * fold;
            // CONTROLLER's map row grows by its map's height as the map unfolds.
            var mapFold = r.Key == FrontRoomsSettingsMenu.Key.PadMap ? MapFoldAmount(now) : 0f;
            if (mapFold > 0f) h = rest + PadMapHeight * mapFold;
            slots.Add(new SettingsSlot { Id = id, Label = r.Label, Value = r.ValueText, Row = r, Rect = new Rect(list.x, y - h, list.width, h),
                Rest = rest, Open = open, IsOpen = motion.IsOpen, OpenAt = motion.OpenAt, CloseAt = motion.CloseAt, Fold = Mathf.Max(fold, mapFold) });
            y -= h;
        }
        // The list runs to the bottom edge (Red, 2026-10-24); its last row scrolls up clear of the home indicator, or of a pad's or
        // the keys' band, and no further (平面视觉, 2026-11-04): every follow, ↑ ↓ and finger stops where the list ends, so no paper
        // ever shows under its last row (an iPad's keys list CONTROLLER next to last: with the map out, the rows above it fill the
        // view). A folding map shortens the list as it folds, so the rows over it slide back down with the fold.
        var visible = list.height - L.SettingsBottomInset;
        SettingsScrollMax = Mathf.Max(0f, (list.yMax - y) - visible);
        SettingsScroll = Mathf.Clamp(SettingsScroll, 0f, SettingsScrollMax);
        // A row that has folded leaves the bookkeeping.
        for (var i = rowOpens.Count - 1; i >= 0; i--)
            if (!rowOpens[i].IsOpen && now - rowOpens[i].CloseAt > CloseFadeS + CloseS) rowOpens.RemoveAt(i);
        if (followChosen && PadMapChosenRect.height > 0f) { followChosen = false; FollowFrame(PadMapChosenRect); }
    }

    // ------------------------------------------------------------ a row opens in place (SETTINGS_MOTION.md)

    /// <summary>A row that opens: a choice, a switch, a slider, a button, the frame rate or a gesture's row, with something to
    /// say (the explanation column is gone, so a read-only row opens to say what it does). LANGUAGE unfolds instead.</summary>
    public static bool Opens(FrontRoomsSettingsMenu.Row r) => r != null
        && (r.Kind == FrontRoomsSettingsMenu.Kind.Segments || r.Kind == FrontRoomsSettingsMenu.Kind.Switch || r.Kind == FrontRoomsSettingsMenu.Kind.Slider
            || r.Kind == FrontRoomsSettingsMenu.Kind.Action || r.Kind == FrontRoomsSettingsMenu.Kind.Meter || r.Kind == FrontRoomsSettingsMenu.Kind.Keys)
        && (!string.IsNullOrEmpty(r.Explain) || r.Notes != null);

    /// <summary>Opens row <paramref name="id"/> in place and closes the one open before it (only one is open); -1, or a row
    /// that does not open, closes it.</summary>
    void SetOpenRow(int id)
    {
        if (!Opens(SlotRow(id))) id = -1;
        if (id >= 0) { SetLanguageUnfolded(false); SetMapUnfolded(false); }
        if (id == OpenSettingsRow) return;
        var now = FrontRoomsTouchMotion.Now;
        var at = -1;
        for (var i = 0; i < rowOpens.Count; i++)
        {
            var o = rowOpens[i];
            if (o.Id == id) at = i;
            if (!o.IsOpen) continue;
            o.CloseFrom = OpenAmount(o, now);
            o.IsOpen = false;
            o.CloseAt = now;
            rowOpens[i] = o;
        }
        if (id >= 0)
        {
            var open = new RowOpen { Id = id, IsOpen = true, OpenAt = now, OpenFrom = at >= 0 ? OpenAmount(rowOpens[at], now) : 0f, CloseAt = -100f };
            if (at >= 0) rowOpens[at] = open; else rowOpens.Add(open);
        }
        OpenSettingsRow = id;
    }

    /// <summary>No row open and none moving, the next ↑ ↓ opening the focused row where it is: a fresh sheet or tab.</summary>
    void CloseAllRows()
    {
        rowOpens.Clear();
        OpenSettingsRow = -1;
        openArmed = true;
        following = false;
        // and LANGUAGE's grid, at once.
        LanguageUnfolded = false;
        langFoldFrom = 0f;
        langFoldAt = langUnfoldAt = -100f;
        LanguageStrip?.SetGrid(false, true);
        // and CONTROLLER's map.
        MapUnfolded = false;
        mapFoldFrom = 0f;
        mapFoldAt = mapUnfoldAt = -100f;
    }

    /// <summary>LANGUAGE's grid out or back, in motion, the strip with it; out, it closes the open row.</summary>
    void SetLanguageUnfolded(bool on)
    {
        if (on == LanguageUnfolded) return;
        var now = FrontRoomsTouchMotion.Now;
        var amount = LanguageFoldAmount(now);
        LanguageUnfolded = on;
        if (on) { SetOpenRow(-1); SetMapUnfolded(false); langUnfoldAt = now; langUnfoldFrom = amount; }
        else { langFoldAt = now; langFoldFrom = amount; }
        LanguageStrip?.SetGrid(on);
    }

    /// <summary>How far LANGUAGE's grid is out, 0..1. Reduced motion: it jumps.</summary>
    public float LanguageFoldAmount(float now)
    {
        if (FrontRoomsHandheld.ReduceMotion) return LanguageUnfolded ? 1f : 0f;
        if (LanguageUnfolded) return Mathf.Lerp(langUnfoldFrom, 1f, OutQuart((now - langUnfoldAt) / Mathf.Min(UnfoldMax, UnfoldMin + LanguageGridHeight * UnfoldPerUnit)));
        return langFoldFrom * (1f - FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InOutCubic, Mathf.Clamp01((now - langFoldAt - FoldFadeS) / FoldS)));
    }

    /// <summary>CONTROLLER's map out or back, in motion (the view plays its reveal and its fade); out, it closes the open row and
    /// folds LANGUAGE's grid.</summary>
    void SetMapUnfolded(bool on)
    {
        if (on == MapUnfolded) return;
        var now = FrontRoomsTouchMotion.Now;
        var amount = MapFoldAmount(now);
        MapUnfolded = on;
        if (on) { SetOpenRow(-1); SetLanguageUnfolded(false); mapUnfoldAt = now; mapUnfoldFrom = amount; }
        else { mapFoldAt = now; mapFoldFrom = amount; }
    }

    /// <summary>How far CONTROLLER's map is out, 0..1, on LANGUAGE's curves (the graph's own height). Reduced motion: it jumps.</summary>
    public float MapFoldAmount(float now)
    {
        if (FrontRoomsHandheld.ReduceMotion) return MapUnfolded ? 1f : 0f;
        if (MapUnfolded) return Mathf.Lerp(mapUnfoldFrom, 1f, OutQuart((now - mapUnfoldAt) / Mathf.Min(UnfoldMax, UnfoldMin + PadMapHeight * UnfoldPerUnit)));
        return mapFoldFrom * (1f - FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InOutCubic, Mathf.Clamp01((now - mapFoldAt - FoldFadeS) / FoldS)));
    }

    /// <summary>A frame point in the map's own units (its top-left origin, y down), as the desktop's MapPoint.</summary>
    Vector2 PadMapPoint(Vector2 p) => new Vector2(p.x - PadMapOrigin.x, PadMapOrigin.y - p.y) / Mathf.Max(.01f, PadMap != null ? PadMap.Scale : 1f);

    /// <summary>Y on the map: the CONTROLLER list's DEFAULTS row (a first press asks, a second within 3 s puts every button back).</summary>
    void PressMapDefaults()
    {
        foreach (var s in slots)
            if (!s.Header && s.Row != null && s.Row.Key == FrontRoomsSettingsMenu.Key.PadDefaults) { FrontRoomsSettingsMenu.Activate(s.Row); break; }
        PadMap?.Refresh(true);
    }

    /// <summary>The list follows to show a rect on screen whole (0.32 s, ease-in-out): the map's chosen callout.</summary>
    void FollowFrame(Rect r)
    {
        var view = SettingsScrollViewport;
        var bottom = view.yMin + Layout.SettingsBottomInset;
        var target = SettingsScroll;
        if (r.yMax > view.yMax) target -= r.yMax - view.yMax;
        else if (r.yMin < bottom) target += bottom - r.yMin;
        target = Mathf.Clamp(target, 0f, SettingsScrollMax);
        if (Mathf.Abs(target - SettingsScroll) < .5f) return;
        followFrom = SettingsScroll;
        followTo = target;
        followAt = FrontRoomsTouchMotion.Now;
        following = true;
        scrollVelocity = 0f;
    }

    /// <summary>The LANGUAGE row's slot id on this tab, or -1.</summary>
    int LanguageRowId()
    {
        foreach (var s in slots) if (!s.Header && s.Row != null && s.Row.Kind == FrontRoomsSettingsMenu.Kind.Language) return s.Id;
        return -1;
    }

    RowOpen MotionOf(int id)
    {
        foreach (var o in rowOpens) if (o.Id == id) return o;
        return new RowOpen { Id = id, OpenAt = -100f, CloseAt = -100f };
    }

    // How far a row is open, 0..1: it opens in 0.24 s, ease-out quart, from wherever it was; closing, it waits for its second line
    // to fade (0.09 s), then folds in 0.18 s, ease-in-out cubic. Reduced motion: it jumps.
    static float OpenAmount(RowOpen o, float now)
    {
        if (FrontRoomsHandheld.ReduceMotion) return o.IsOpen ? 1f : 0f;
        if (o.IsOpen) return Mathf.Lerp(o.OpenFrom, 1f, OutQuart((now - o.OpenAt) / OpenS));
        return o.CloseFrom * (1f - FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InOutCubic, Mathf.Clamp01((now - o.CloseAt - CloseFadeS) / CloseS)));
    }

    public static float OutQuart(float t) { t = Mathf.Clamp01(t); var u = 1f - t; return 1f - u * u * u * u; }

    float OpenHeightOf(FrontRoomsSettingsMenu.Row r, float width) =>
        SettingsOpenHeight != null ? SettingsOpenHeight(r, width) : 2f * FrontRoomsTouchLayout.SettingsRowHeightOf(r);

    /// <summary>The list follows to show the whole row <paramref name="id"/> at the height it is going to, with the section header
    /// that heads it (0.32 s, ease-in-out): it moves only as far as the row needs, and a finger on the list takes it over. CONTROLLER
    /// unfolding its map goes to the list's top, its header with it where both fit, else its own top (the phone's map row fills
    /// the view, so that is where its foot meets the view's foot); never past the list's end, so where less follows than fills the
    /// view the list ends at the band and the row sits lower.</summary>
    void FollowRow(int id)
    {
        var view = SettingsScrollViewport;
        var shown = view.height - Layout.SettingsBottomInset;
        var y = view.yMax;
        var top = float.NaN;
        var bottom = 0f;
        var mapHead = false;
        for (var i = 0; i < slots.Count; i++)
        {
            var s = slots[i];
            var h = s.Header ? s.Rest : s.Id == OpenSettingsRow ? OpenHeightOf(s.Row, s.Rect.width)
                : s.Row != null && s.Row.Kind == FrontRoomsSettingsMenu.Kind.Language && LanguageUnfolded ? s.Rest + LanguageGridHeight
                : s.Row != null && s.Row.Key == FrontRoomsSettingsMenu.Key.PadMap && MapUnfolded ? s.Rest + PadMapHeight : s.Rest;
            if (!s.Header && s.Id == id)
            {
                top = y;
                bottom = y - h;
                // The header goes with its row when both fit.
                if (i > 0 && slots[i - 1].Header && h + slots[i - 1].Rest <= shown) top += slots[i - 1].Rest;
                mapHead = s.Row != null && s.Row.Key == FrontRoomsSettingsMenu.Key.PadMap && MapUnfolded;
            }
            y -= h;
        }
        if (float.IsNaN(top)) return;
        var max = Mathf.Max(0f, view.yMax - y - shown);
        var target = SettingsScroll;
        // The unfolding map's head goes to the top wherever its row is, as far as the list's end allows: its header reaches the top
        // only with enough under it to fill the view (平面视觉, 2026-11-04: an iPad's keys list ends at DEFAULTS, under the map).
        if (mapHead) target = view.yMax - top;
        else
        {
            if (bottom + target < view.yMax - shown) target = view.yMax - shown - bottom;
            if (top + target > view.yMax) target = view.yMax - top;
        }
        target = Mathf.Clamp(target, 0f, max);
        if (Mathf.Abs(target - SettingsScroll) < .5f) return;
        followFrom = SettingsScroll;
        followTo = target;
        followAt = FrontRoomsTouchMotion.Now;
        following = true;
        scrollVelocity = 0f;
    }

    void UpdateScrollInertia()
    {
        // The list follows an open row (FollowRow) until a finger takes it.
        if (following)
        {
            var t = FrontRoomsHandheld.ReduceMotion ? 1f : (FrontRoomsTouchMotion.Now - followAt) / ScrollS;
            SettingsScroll = Mathf.Clamp(Mathf.Lerp(followFrom, followTo, FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InOutCubic, Mathf.Clamp01(t))), 0f, SettingsScrollMax);
            // Its glide over, a follow the list's end still holds back keeps to that end until it gets there, while a row or a map
            // can still be moving (11-04: an iPad's keys list, its map unfolding for 0.49 s under a 0.32 s follow, stopped 4 pt short).
            if (t >= 1f && (SettingsScroll >= followTo - .01f || FrontRoomsTouchMotion.Now - followAt >= ScrollS + UnfoldMax)) following = false;
            return;
        }
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        foreach (var f in fingers.Values) if (f.Role == Role.Scroll) return;
#endif
        if (Mathf.Abs(scrollVelocity) < 1f) { scrollVelocity = 0f; return; }
        SettingsScroll = Mathf.Clamp(SettingsScroll + scrollVelocity * FrontRoomsTouchMotion.Delta, 0f, SettingsScrollMax);
        scrollVelocity *= Mathf.Exp(-FrontRoomsTouchMotion.Delta / .22f);
    }

    /// <summary>Which settings slots share the scrolling viewport on the current window.</summary>
    public bool SettingsSlotScrolls(SettingsSlot slot) => true;

    /// <summary>The scrolling settings area in points. Compact windows scroll both sections.</summary>
    public Rect SettingsScrollViewport
    {
        get
        {
            return Layout.SettingsListRect;
        }
    }

    public static bool TouchRowVisible(TouchRow row)
    {
        // No iPad plays haptics, so the haptic rows only appear where they can do something.
        if (row == TouchRow.HapticsGameplay || row == TouchRow.HapticsControls) return FrontRoomsHandheld.HapticsSupported;
        return true;
    }

    public static string TouchRowLabel(TouchRow row)
    {
        switch (row)
        {
            case TouchRow.LookSpeed: return "LOOK SPEED";
            case TouchRow.InvertLook: return "INVERT LOOK";
            case TouchRow.GyroLook: return "GYRO LOOK";
            case TouchRow.Stick: return "STICK";
            case TouchRow.Sprint: return "RUN";
            case TouchRow.StickHints: return "STICK HINTS";
            case TouchRow.ControlsSize: return "CONTROLS SIZE";
            case TouchRow.ControlsOpacity: return "CONTROLS OPACITY";
            case TouchRow.HapticsGameplay: return "HAPTICS  ·  GAMEPLAY";
            case TouchRow.HapticsControls: return "HAPTICS  ·  CONTROLS";
            default: return string.Empty;
        }
    }

    public static string TouchRowValue(TouchRow row)
    {
        switch (row)
        {
            case TouchRow.LookSpeed: return FrontRoomsSettings.TouchLookSpeedPercent + "%";
            case TouchRow.InvertLook: return FrontRoomsSettings.TouchInvertLook ? "ON" : "OFF";
            case TouchRow.GyroLook: return FrontRoomsSettings.TouchGyroMode == 0 ? "OFF" : FrontRoomsSettings.TouchGyroMode == 1 ? "WHILE TOUCHING" : "ALWAYS";
            case TouchRow.Stick: return FrontRoomsSettings.TouchFloatingStick ? "FLOATING" : "FIXED";
            case TouchRow.Sprint: return FrontRoomsSettings.TouchSprintSocket ? "STICK" : "BUTTON";
            case TouchRow.StickHints: return StickHintsOn ? "ON" : "OFF";
            case TouchRow.ControlsSize: return FrontRoomsSettings.TouchControlsScalePercent + "%";
            case TouchRow.ControlsOpacity: return FrontRoomsSettings.TouchOpacityPercent + "%";
            case TouchRow.HapticsGameplay: return FrontRoomsSettings.TouchHaptics ? "ON" : "OFF";
            case TouchRow.HapticsControls: return FrontRoomsSettings.TouchHapticsControls ? "ON" : "OFF";
            default: return string.Empty;
        }
    }

    public static bool TouchRowStepped(TouchRow row) =>
        row == TouchRow.LookSpeed || row == TouchRow.ControlsSize || row == TouchRow.ControlsOpacity;

    /// <summary>Applies a touch row step (−1, +1, or 2 to cycle).</summary>
    public static void StepTouchRow(TouchRow row, int direction)
    {
        switch (row)
        {
            case TouchRow.LookSpeed: FrontRoomsSettings.StepTouchLookSpeed(direction); break;
            case TouchRow.InvertLook: FrontRoomsSettings.SetTouchInvertLook(!FrontRoomsSettings.TouchInvertLook); break;
            case TouchRow.GyroLook: FrontRoomsSettings.StepTouchGyro(direction); break;
            case TouchRow.Stick: FrontRoomsSettings.SetTouchFloatingStick(!FrontRoomsSettings.TouchFloatingStick); break;
            case TouchRow.Sprint: FrontRoomsSettings.SetTouchSprintSocket(!FrontRoomsSettings.TouchSprintSocket); break;
            case TouchRow.StickHints:
            {
                // ON clears both words, OFF retires both (X2 §3.5).
                var learned = StickHintsOn;
                SetTaught(true, learned);
                SetTaught(false, learned);
                break;
            }
            case TouchRow.ControlsSize: FrontRoomsSettings.StepTouchControlsScale(direction); break;
            case TouchRow.ControlsOpacity: FrontRoomsSettings.StepTouchOpacity(direction); break;
            case TouchRow.HapticsGameplay: FrontRoomsSettings.SetTouchHaptics(!FrontRoomsSettings.TouchHaptics); break;
            case TouchRow.HapticsControls: FrontRoomsSettings.SetTouchHapticsControls(!FrontRoomsSettings.TouchHapticsControls); break;
        }
    }

    // ------------------------------------------------------------- menu rects

    /// <summary>A menu chip's centre and size (points) for the current state, or a zero size when it is not shown.</summary>
    /// <summary>A menu chip's place once it has given way to a camera or a rounded corner (hit-tested here, drawn by the view).</summary>
    public bool TryGetChip(Button button, out Vector2 center, out Vector2 size)
    {
        if (!TryGetChipBase(button, out center, out size)) return false;
        var rect = new Rect(center - size * .5f, size);
        // RESUME is anchored at a screen corner like the HUD (rounded-corner option 1): 16 pt from the curve. It steps in
        // sideways only, so it stays on the header line with END RUN and the tabs (Red, 2026-10-24: on the Duo it sat
        // lower than END RUN), and END RUN moves with it, 12 pt beside it. The other chips only move sideways.
        if (button == Button.SettingsClose) rect = ClearHeaderCorner(rect);
        else if (button == Button.Restart && menuState == MenuState.Settings && TryGetChipBase(Button.SettingsClose, out var resumeCenter, out var resumeSize))
        {
            var resume = new Rect(resumeCenter - resumeSize * .5f, resumeSize);
            var clearedResume = ClearHeaderCorner(resume);
            rect.x += clearedResume.x - resume.x;
            rect = FrontRoomsHandheld.ClearRect(rect);
            var rightLimit = clearedResume.xMin - 12f;
            if (rect.xMax > rightLimit)
            {
                // Camera clearance must not move END RUN into RESUME's touch target.
                rect.x = rightLimit - rect.width;
                var cutouts = FrontRoomsHandheld.Shape.Cutouts;
                for (var pass = 0; pass < cutouts.Length; pass++)
                {
                    var previousX = rect.x;
                    foreach (var cutout in cutouts)
                    {
                        var keep = new Rect(cutout.xMin - 12f, cutout.yMin - 12f,
                            cutout.width + 24f, cutout.height + 24f);
                        if (keep.Overlaps(rect)) rect.x = keep.xMin - rect.width;
                    }
                    if (rect.x == previousX) break;
                }
            }
        }
        else rect = FrontRoomsHandheld.ClearRect(rect);
        center = rect.center;
        return true;
    }

    static Rect ClearHeaderCorner(Rect rect) => FrontRoomsHandheld.ClearRect(rect, false, 12f, FrontRoomsHandheld.HudCornerGap);

    /// <summary>A menu chip's authored place, before it gives way.</summary>
    public bool TryGetChipBase(Button button, out Vector2 center, out Vector2 size)
    {
        var L = Layout;
        center = Vector2.zero;
        size = Vector2.zero;
        var h = FrontRoomsTouchLayout.ChipHeight;
        switch (menuState)
        {
            case MenuState.Paused when !RestartConfirmationOpen:
                if (button == Button.Resume) { center = L.PauseActionsCenter + Vector2.left * 96.5f; size = new Vector2(75f, h); return true; }
                if (button == Button.Settings) { center = L.PauseActionsCenter + Vector2.left * 1.5f; size = new Vector2(83f, h); return true; }
                if (button == Button.Restart) { center = L.PauseActionsCenter + Vector2.right * 95.5f; size = new Vector2(79f, h); return true; }
                // QUIT TO TITLE: centred 16 pt under the row, as wide as Figma's hug (平面视觉, 2026-10-08).
                if (button == Button.ReturnTitle) { center = L.PauseActionsCenter + Vector2.down * Mathf.Max(48f, 56f * L.MenuVerticalScale); size = new Vector2(109f, h); return true; }
                return false;
            case MenuState.Paused when RestartConfirmationOpen:
                if (button == Button.RestartCancel) { center = L.PauseActionsCenter + Vector2.left * 46f; size = new Vector2(74f, h); return true; }
                if (button == Button.RestartConfirm) { center = L.PauseActionsCenter + Vector2.right * 46f; size = new Vector2(79f, h); return true; }
                return false;
            case MenuState.Settings when RestartConfirmationOpen:
                // END RUN's question, where the pause card asked it: CANCEL · RESTART, and QUIT TO TITLE centred under them.
                if (button == Button.RestartCancel) { center = L.PauseActionsCenter + Vector2.left * 46f; size = new Vector2(74f, h); return true; }
                if (button == Button.RestartConfirm) { center = L.PauseActionsCenter + Vector2.right * 46f; size = new Vector2(79f, h); return true; }
                if (button == Button.ReturnTitle) { center = L.PauseActionsCenter + Vector2.down * Mathf.Max(48f, 56f * L.MenuVerticalScale); size = new Vector2(109f, h); return true; }
                return false;
            case MenuState.Settings:
                {
                    // The sheet is the pause (Red, 2026-10-24): RESUME (the old BACK) in the card's top-right corner, END RUN
                    // beside it; END RUN asks before a restart or a return to the title.
                    var card = L.SettingsCardSize;
                    var resume = L.SettingsCardCenter + new Vector2(card.x * .5f - 24f - 37.5f, card.y * .5f - 8f - 20f);
                    // Both grow towards the tabs: RESUME's right edge stays.
                    var resumeWidth = ChipWidth(Button.SettingsClose, 75f);
                    resume.x += 37.5f - resumeWidth * .5f;
                    if (button == Button.SettingsClose) { center = resume; size = new Vector2(resumeWidth, h); return true; }
                    // 12 pt apart: their 6 pt hit margins meet without overlapping.
                    var endWidth = ChipWidth(Button.Restart, 82f);
                    if (button == Button.Restart) { center = resume + Vector2.left * (resumeWidth * .5f + 12f + endWidth * .5f); size = new Vector2(endWidth, h); return true; }
                }
                return false;
            case MenuState.Caught:
                // 10 pt lower than before: the caught card's subtitle pushed its block down (FIX_CARD_VL217 A7). With TR5's alarm log
                // it sits 43 under the log's last line (§F4; FrontRoomsTouchLayout.Caught).
                if (button == Button.TryAgain)
                {
                    var card = L.Caught(CaughtSentenceHeight, CaughtLogRows);
                    center = new Vector2(card.X, card.Action);
                    size = new Vector2(ChipWidth(Button.TryAgain, 91f), h);
                    return true;
                }
                return false;
        }
        return false;
    }

    float ChipWidth(Button button, float authored) =>
        FrontRoomsLanguage.IsEnglish || ChipWordWidth == null ? authored : Mathf.Max(authored, ChipWordWidth(button) + 26f);

    static readonly Button[] MenuButtons = { Button.Resume, Button.Settings, Button.Restart, Button.ReturnTitle, Button.RestartCancel, Button.RestartConfirm, Button.SettingsClose, Button.TryAgain };

    Button MenuButtonAt(Vector2 p)
    {
        foreach (var b in MenuButtons)
        {
            if (b == Button.TryAgain && FrontRoomsTouchMotion.Now - menuStateSince < TryAgainDelay) continue;
            if (!TryGetChip(b, out var center, out var size)) continue;
            var hit = new Vector2(size.x + 12f, Mathf.Max(FrontRoomsTouchLayout.ChipHitHeight, size.y + 4f));
            if (FrontRoomsTouchLayout.Contains(center, hit, p)) return b;
        }
        return Button.None;
    }

    /// <summary>Direction codes for a settings row tap: 2 flips or runs it, 10 + n sets option or stop n, 0 only opens it (a
    /// tap on its first line off the control; on the open row it closes it), -3 a tap on an open row's second line off its
    /// choices (it stays open), -2 opens the full-screen preview (a picture row's second line on a sheet without the picture).</summary>
    public const int RowExplain = 0, RowActivate = 2, RowSet = 10, RowPreview = -2, RowLine = -3;

    bool SettingsRowAt(Vector2 p, out int id, out int direction)
    {
        id = -1;
        direction = RowExplain;
        var viewport = SettingsScrollViewport;
        if (!viewport.Contains(p)) return false;
        foreach (var s in slots)
        {
            if (s.Header) continue;
            var rect = s.Rect;
            rect.y += SettingsScroll;
            if (!rect.Contains(p)) continue;
            id = s.Id;
            var r = s.Row;
            if (r == null) return true;
            // The control sits against the row's right edge where it is drawn (narrowed for a camera or a corner), on its first
            // line. An open row's second line holds a note under each choice, so a tap there picks that choice too (as a click on
            // the desktop); a switch or a button works only on its first line.
            var drawn = FrontRoomsHandheld.ClearRect(rect, true);
            var fromRight = drawn.xMax - p.x;
            var second = p.y < rect.yMax - s.Rest;
            var off = second ? RowLine : RowExplain;
            var m = FrontRoomsSettingsMenu.Touch;
            switch (r.Kind)
            {
                case FrontRoomsSettingsMenu.Kind.Switch:
                case FrontRoomsSettingsMenu.Kind.Action:
                    direction = !second && fromRight <= FrontRoomsSettingsMenu.ControlWidth(r, m) + 12f ? RowActivate : off;
                    break;
                case FrontRoomsSettingsMenu.Kind.Segments:
                {
                    var seg = FrontRoomsSettingsMenu.SegmentAt(r, fromRight, m);
                    direction = seg >= 0 ? RowSet + seg : off;
                    break;
                }
                case FrontRoomsSettingsMenu.Kind.Slider:
                {
                    // The whole track is a target, and a tap on it jumps to the nearest stop (no drag needed, XAG 107).
                    var stop = FrontRoomsSettingsMenu.StopAt(r, fromRight, m, 16f);
                    direction = stop >= 0 ? RowSet + stop : off;
                    break;
                }
                default:
                    direction = off;
                    break;
            }
            // A sheet without the GRAPHICS picture (the phone): an open picture row's second line shows the game full screen.
            if (direction == RowLine && r.Visual && !Layout.SettingsPictures) direction = RowPreview;
            return true;
        }
        return false;
    }

    bool SettingsTabAt(Vector2 p, out int tab)
    {
        tab = -1;
        for (var i = 0; i < SettingsTabRects.Length; i++)
        {
            var r = SettingsTabRects[i];
            if (r.width <= 0f) continue;
            // 44 pt tall targets around each word (Apple HIG).
            var hit = new Rect(r.x - 8f, r.center.y - 22f, r.width + 16f, 44f);
            if (hit.Contains(p)) { tab = i; return true; }
        }
        return false;
    }

    /// <summary>The focused row (the view's prompt bar reads what A does on it).</summary>
    public FrontRoomsSettingsMenu.Row ActiveRow => SlotRow(ActiveSettingsRow);

    FrontRoomsSettingsMenu.Row SlotRow(int id)
    {
        foreach (var s in slots) if (s.Id == id && !s.Header) return s.Row;
        return null;
    }

    /// <summary>The row whose picture a tablet's column shows (the desktop's FocusedPhonePage, DV:1711-1712): with a pad or the
    /// keys the focused row, its yellow bar; with touch the open row, the one row touch marks as chosen; while a finger holds the
    /// picture, the row it showed as the finger came down. None while END RUN's question, a header chip, LANGUAGE's grid or
    /// CONTROLLER's map has the sheet.</summary>
    public FrontRoomsSettingsMenu.Row PictureRow => menuState != MenuState.Settings || RestartConfirmationOpen || FocusChip != Button.None
        || LanguageUnfolded || MapUnfolded ? null
        : SlotRow(PressedButton == Button.SettingsPreview && pictureHeld >= 0 ? pictureHeld : ExternalInput ? ActiveSettingsRow : OpenSettingsRow);

    /// <summary>A row with a picture, as the desktop's PictureShown (DV:1707-1708): every GRAPHICS row (the live game) and a phone
    /// row (its phone). Y, Space and a tap on the column's picture show it full screen.</summary>
    public bool PictureFor(FrontRoomsSettingsMenu.Row row) =>
        SettingsTab == FrontRoomsSettingsMenu.Tab.Graphics || (row != null && row.Visual && row.PhonePage.HasValue);

    FrontRoomsSettingsMenu.Row RowOfKey(FrontRoomsSettingsMenu.Key key)
    {
        foreach (var s in slots) if (!s.Header && s.Row != null && s.Row.Key == key) return s.Row;
        return null;
    }

    int SlotIdOf(FrontRoomsSettingsMenu.Key key)
    {
        foreach (var s in slots) if (!s.Header && s.Row != null && s.Row.Key == key) return s.Id;
        return -1;
    }

    // The peek begins: its row's Key and phone page are latched now, so nothing that moves the focus meanwhile changes them.
    void BeginPeek(FrontRoomsSettingsMenu.Row row)
    {
        peekKeyed = row != null;
        if (row != null) peekKey = row.Key;
        peekPage = row != null && row.Visual ? row.PhonePage : null;
        SettingsPeek = true;
    }

    // The ROW CARD's choice i (a tap on its cell): only while the card shows.
    void ChoosePeekCell(int i)
    {
        if (PeekCardRect.width <= 0f) return;
        SetPeekChoice(i);
    }

    // The peek row's choice i (a tap on the card's cell, or a step with a pad or the keys, card or no card): set on the latched
    // row, found by its Key now, as a tap on the sheet's control sets it; the preview redraws at once (it measures again on the
    // settings' version).
    void SetPeekChoice(int i)
    {
        var row = PeekRow;
        if (row == null || row.Options == null || i < 0 || i >= row.Options.Length) return;
        var id = SlotIdOf(row.Key);
        if (id >= 0) ApplySettingsRow(id, RowSet + i);
    }

    // A step of the peek's row: the previous (direction < 0) or the next choice, clamped at the ends (no wrap). Its callers check
    // that the row steps: the ROW CARD shows, or PicturesPeekSteps (the agreement with 设置菜单, 2026-12-05: no card there).
    void StepPeekCard(int direction)
    {
        var row = PeekRow;
        if (row == null || row.Options == null) return;
        var to = Mathf.Clamp(row.Index + (direction > 0 ? 1 : -1), 0, row.Options.Length - 1);
        if (to != row.Index) SetPeekChoice(to);
    }

    int PeekCellAt(Vector2 p)
    {
        for (var i = 0; i < PeekCellCount && i < PeekCellRects.Length; i++) if (PeekCellRects[i].Contains(p)) return i;
        return -1;
    }

    /// <summary>Applies a settings row tap (or a slider's new stop); the view and the game read the result.</summary>
    void ApplySettingsRow(int id, int direction)
    {
        var r = SlotRow(id);
        ActiveSettingsRow = id;
        if (r != null)
        {
            if (direction == RowPreview) { BeginPeek(r); return; }
            if (direction == RowActivate) FrontRoomsSettingsMenu.Activate(r);
            else if (direction >= RowSet && direction - RowSet != r.Index) FrontRoomsSettingsMenu.Set(r, direction - RowSet);
        }
        SettingsRowRequested?.Invoke(id, direction);
    }

    /// <summary>The LANGUAGE tag under a point in frame points, or -1.</summary>
    /// <summary>The LANGUAGE charm under a point in frame points: on the rail its tag (the key and the current name are the current
    /// language); with the grid out the cell under it, or LanguageHead on the row's head; -1 off it.</summary>
    int LanguageTagAt(Vector2 p)
    {
        if (LanguageStrip == null) return -1;
        if (!LanguageStrip.Grid) return LanguageStripRect.Contains(p) ? LanguageStrip.At(p.x - LanguageStripRect.x) : -1;
        if (!LanguageRowRect.Contains(p)) return -1;
        var local = LanguageLocal(p);
        return local.y < LanguageStripRect.height ? LanguageHead : LanguageStrip.AtCell(local);
    }

    /// <summary>A frame point in the strip's own units (its top-left origin, y down).</summary>
    Vector2 LanguageLocal(Vector2 p) => new Vector2(p.x - LanguageStripRect.x, LanguageStripRect.yMax - p.y);

    // ---------------------------------------------------------------- touches

#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
    void ProcessTouches()
    {
        seen.Clear();
        var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        var active = EnhancedTouch.activeTouches;
        for (var i = 0; i < active.Count; i++)
        {
            var touch = active[i];
            if (!touch.valid) continue;
            var id = touch.touchId;
            seen.Add(id);
            var p = touch.screenPosition / scale;
            if (touch.phase == InputTouchPhase.Began)
            {
                // A finger is no control to bind (2026-11-01): a touch anywhere ends a listening row; the tap still does what it does.
                if (FrontRoomsBindCapture.Busy) FrontRoomsBindCapture.Cancel();
                if (PadMap != null && PadMap.Capturing)
                {
                    // CONTROLLER's map draws its answers, SWAP and CANCEL (option B, 2026-12-20): a finger on one gives it, and that is all
                    // the touch does. It has no finger here (Begin), so its slide and its lift are passed over below and choose nothing
                    // under it; and what a pad or a keyboard pressed in this frame stays the capture's (NavigateMenus, MergePhysical).
                    if (PadMapRect.Contains(p) && PadMap.PointerAnswer(PadMapPoint(p))) { captureFrame = Time.frameCount; continue; }
                    PadMap.CancelCapture();
                }
                Begin(id, p);
                continue;
            }
            if (!fingers.TryGetValue(id, out var f)) continue;
            var delta = p - f.Last;
            f.Last = p;
            fingers[id] = f;
            Move(id, f, p, delta);
            if (touch.phase == InputTouchPhase.Ended || touch.phase == InputTouchPhase.Canceled)
                End(id, fingers.TryGetValue(id, out var ended) ? ended : f, p, touch.phase == InputTouchPhase.Canceled);
        }

        // A focus change can swallow an Ended event: never leave a stick, USE or button stuck down.
        stale.Clear();
        foreach (var pair in fingers) if (!seen.Contains(pair.Key)) stale.Add(pair.Key);
        foreach (var id in stale)
            if (fingers.TryGetValue(id, out var f)) End(id, f, f.Last, true);
    }

    void Begin(int id, Vector2 p)
    {
        LastTouchTime = FrontRoomsTouchMotion.Now;
        var L = Layout;
        // A touch takes the controls back, except a look drag while playing (a pad's or keyboard's move with a finger's look)
        // and a finger on the raised phone: the keyboard's or pad's HOLD keeps it up under the finger (review 12-03: the switch
        // dropped the held Tab or RB from the snapshot, and HOLD lowered the phone at the tap).
        // The whole body counts here, plastic too (review 12-04: since only the glass takes a finger, a tap on the plastic had
        // switched a pad's mode and dropped a HOLD phone under RB).
        var onPhone = menuState == MenuState.Playing && FrontRoomsPhone.Raised && FrontRoomsPhoneView.OverBody(PhonePixels(p));
        // The column's picture row before this touch hands the sheet back to touch (with a pad or the keys it is the focused row,
        // which touch would read as the open row): a tap on the picture peeks at the row it showed (runs/touchpreview/final).
        var pictureBefore = PictureRow;
        if (ExternalInput && !onPhone && (!((menuState == MenuState.Playing || menuState == MenuState.Inspect) && L.InLookZone(p)) || OnTerminalPicture(p))) SetMode(InputMode.Touch);
        var f = new Finger { Start = p, Last = p, StartTime = FrontRoomsTouchMotion.Now, Row = -1 };
        switch (menuState)
        {
            case MenuState.Title:
                f.Role = Role.Start;
                break;
            case MenuState.Playing:
            {
                // The phone up (A72): no USE; BACK in USE's place when the phone offers one; a finger on the phone is the
                // phone's (its keys, map, lists and reader); the stick still walks, slowly, and the look looks. RUN stays, the
                // run line and the RUN button: it puts the phone away (A79).
                // A78 (GESTURE_SPEC 4.2-4.3; BUILD_BRIEF 3.6): no PHONE button. With the phone up the whole phone is the trigger:
                // a stroke that starts on it is held until the classifier decides between a push to the right (the set-aside) and
                // what the finger meant there (a tap, a scroll, a look); the map's plan and its margin keep their pan (Red's
                // question 1, option 1, 2026-12-05 00:39). Only one finger on the phone can push (review C4). With the phone down
                // the right edge's band holds a touch until it is a bring-back or a look.
                var phoneUp = FrontRoomsPhone.Raised;
                var px = PhonePixels(p);
                var company = phoneUp && PhoneHasFinger();
                var markHit = EdgeMarkShown && EdgeMarkRect.Contains(p);
                // The band is the view's right side inset, 48 to 72 pt (GESTURE_SPEC 4.1; 2026-12-11, after A94's 30 / 48). The edge mark's rect
                // reaches past it (PHONE's word, about 66 pt in) and is held as a band touch only so its tap is the mark's (review
                // m3): a bring-back, or PHONE BY TAP's hold in HOLD, starts only in the band itself (check D2, 12-05), so the band's
                // cost to the look (review C2) stays the band's width that GESTURE_SPEC 6.1 and rows T1/T2 measure.
                var inBand = BandRect.Contains(p);
                var bandTouch = BandLive && (inBand || markHit);
                if (!PauseHidden && FrontRoomsTouchLayout.Contains(L.PauseCenter, new Vector2(L.PauseHitSize, L.PauseHitSize), p))
                {
                    f.Role = Role.Button;
                    f.Button = Button.Pause;
                }
                else if (phoneUp && FrontRoomsPhoneView.TouchesGlass(px))
                {
                    // The glass: the view resolves the finger's target first. The plan's is the view's at once (it pans and
                    // pinches as before); so is every finger that lands while another is on the phone (it may pair into a pinch)
                    // and it decides a finger still held there (review C4). Anything else is held for its verdict, the cone
                    // narrowed to ±30° on a list or the reader, whose own drag reads y only (review C11).
                    FrontRoomsPhoneView.TouchBegan(id, px);
                    if (company || (!WalkLooks && FrontRoomsPhoneView.TouchOnPlan(id)))
                    {
                        f.Role = Role.PhoneScreen;
                        if (company) CompanyArrived();
                    }
                    else HoldOnPhone(ref f, Role.PhonePending, FrontRoomsPhoneGesture.Region.Glass, FrontRoomsPhoneView.TouchSlopPoints, PushCone(id));
                }
                else if (phoneUp && PhoneBackShown && FrontRoomsTouchLayout.Contains(UseCenterNow, L.UseHitRadius, p))
                {
                    f.Role = Role.Button;
                    f.Button = Button.PhoneBack;
                }
                else if (phoneUp && FrontRoomsPhoneView.TouchesPhone(px))
                {
                    // The glass's 8 pt margin: a finger whose nearest ink is the plan is the plan (it pans, review C3); the rest
                    // is held as on the glass.
                    FrontRoomsPhoneView.TouchBegan(id, px);
                    if (company || (!WalkLooks && FrontRoomsPhoneView.TouchOnPlan(id)))
                    {
                        f.Role = Role.PhoneScreen;
                        if (company) CompanyArrived();
                    }
                    else HoldOnPhone(ref f, Role.PhonePending, FrontRoomsPhoneGesture.Region.Margin, FrontRoomsPhoneView.TouchSlopPoints, PushCone(id));
                }
                else if (phoneUp && onPhone && (ExternalInput || !L.InMoveZone(p)))
                {
                    // The plastic: a held look (8 pt), a push if it goes right quickly, a look otherwise; in PUT AWAY's rect while L3
                    // shows a push after a rest as on the glass (review C5). A second finger here does nothing and decides the one
                    // held. With a pad or keyboard in hand only a push acts (the rest keeps the pad's mode and starts nothing,
                    // review 12-04). The stick's side keeps the stick in touch mode (A72's walk with the phone up).
                    if (company) CompanyArrived();
                    else
                    {
                        var cue = AsideCueShown && AsideCueRect.Contains(p);
                        HoldOnPhone(ref f, Role.PlasticPending, cue ? FrontRoomsPhoneGesture.Region.Cue : FrontRoomsPhoneGesture.Region.Plastic,
                            FrontRoomsPhoneGesture.PlasticSlop, FrontRoomsPhoneGesture.PushConeDeg);
                    }
                }
                else if (!phoneUp && CurrentUsePrompt.AllowsPress && useId < 0 && FrontRoomsTouchLayout.Contains(UseCenterNow, L.UseHitRadius, p))
                {
                    f.Role = Role.Use;
                    useId = id;
                    frameUseDown = true;
                    FrontRoomsMobileInteractionEvents.UsePressed();
                }
                else if (!runStickMode && FrontRoomsTouchLayout.Contains(L.SprintButtonCenter, L.SprintButtonHitRadius, p))
                {
                    f.Role = Role.Button;
                    f.Button = Button.SprintToggle;
                }
                else if (bandTouch && !BandLooksAtOnce())
                {
                    // The band (after pause, USE and RUN): held as a look until 8 pt inward within 0.25 s makes it a bring-back.
                    // A second band touch while a stroke runs is ignored. PHONE BY TAP in HOLD: the groove held is the key held (the
                    // groove lies in the band; the rest of the mark's rect is held below, its tap the mark's: check D2).
                    if (StrokeActive()) { }
                    else if (markHit && inBand && FrontRoomsSettings.TouchPhoneByTap && FrontRoomsPhoneSettings.HoldToRaise)
                    {
                        f.Role = Role.PhoneHold;
                        f.Mark = true;
                        holdId = id;
                        framePhoneDown = true;
                    }
                    else
                    {
                        HoldInBand(ref f, FrontRoomsPhone.Docked ? BandKind.Dock : BandKind.Play, markHit);
                        // A band touch on the phone leaving after a set-aside (its body crosses the right 30 pt for the whole
                        // completion) drops its tap as a look's does (review m4, check D1: the world is unlocked by then, and the tap
                        // would reach a door or a key behind the phone; T30). Its bring-back still catches the phone (review F4).
                        f.OnDepartingBody = FrontRoomsPhoneView.OnDepartingBody(px);
                    }
                }
                else if (moveId < 0 && L.InMoveZone(p))
                {
                    f.Role = Role.Move;
                    moveId = id;
                    moveFinger = p;
                    StickOrigin = floatingStick ? L.FloatingOrigin(p) : L.StickRest;
                    shotBackArmed = false;
                }
                else if (lookId < 0 && L.InLookZone(p))
                {
                    f.Role = Role.Look;
                    lookId = id;
                    // A look that lands on the phone leaving after a set-aside drops its tap (review m4: the world is unlocked by
                    // then, and the tap would reach a door behind the phone); one in the edge mark taps the mark (review m3).
                    f.OnDepartingBody = FrontRoomsPhoneView.OnDepartingBody(px);
                    f.Mark = bandTouch && markHit;
                    lookTrace.Clear();
                    lookTrace.Add(FrontRoomsTouchMotion.Now, p.x);
                }
                break;
            }
            case MenuState.Inspect:
                // A close-up (contract T1): USE is BACK; the left zone is a hidden stick whose pull-back is the desktop S;
                // the right zone drags to look and pinches to zoom; a tap anywhere opens the full view and closes it. No pause button
                // (BACK, the pull-back and Android Back all leave) and no RUN button. The TEXT chip sits in the pause slot when the
                // close-up has a transcript (T6); a drag that starts on the panel scrolls it, anywhere else it looks (T7).
                if (TextChipShown && OnTextChip(L, p, 0f))
                {
                    f.Role = Role.Button;
                    f.Button = Button.TextChip;
                }
                else if (PhoneChipVisible && PhoneChipHit.Contains(p))
                {
                    // PH3: the PHONE chip, pressed on release as a button; the game's Inspect branch takes it as PHONE. Its area
                    // runs down to the frame's bottom and 12 pt past its sides, so a near miss neither starts the hidden stick's
                    // pull-back (BACK, at once under the stick's floating origin) nor opens the full view (review 12-04). Until
                    // the chip takes taps (its first 0.25 s, and while it fades out) a finger there does nothing.
                    if (PhoneChipShown)
                    {
                        f.Role = Role.Button;
                        f.Button = Button.PhoneChip;
                    }
                }
                else if (CurrentUsePrompt.AllowsPress && useId < 0 && FrontRoomsTouchLayout.Contains(UseCenterNow, L.UseHitRadius, p))
                {
                    f.Role = Role.Use;
                    useId = id;
                    frameUseDown = true;
                    FrontRoomsMobileInteractionEvents.UsePressed();
                }
                else if (TranscriptShown && L.TranscriptPanel.Contains(p))
                {
                    f.Role = Role.PanelScroll;
                    f.ScrollStart = TranscriptScroll;
                }
                else if (BandLive && BandRect.Contains(p) && !BandLooksAtOnce() && !StrokeActive())
                {
                    // A78: a swipe in from the right edge brings the phone here too, while PH3's chip is offered (GESTURE_SPEC
                    // section 14). Tested after the chip, BACK and the shown transcript panel, which keep their hits where the band
                    // reaches into them (reviews C6, F8). Decided at the release: a bring-back that commits is the chip's press.
                    HoldInBand(ref f, BandKind.CloseUp, false);
                }
                else if (OnTerminalPicture(p))
                {
                    // TT1′: a terminal's picture is the input surface; no look, no pinch, no hidden stick on it.
                    f.Role = Role.TerminalPicture;
                }
                else if (moveId < 0 && L.InMoveZone(p))
                {
                    f.Role = Role.Move;
                    moveId = id;
                    moveFinger = p;
                    StickOrigin = L.FloatingOrigin(p);
                    shotBackArmed = false;
                }
                else if (L.InLookZone(p))
                {
                    if (lookId < 0)
                    {
                        f.Role = Role.Look;
                        lookId = id;
                    }
                    else if (pinchId < 0 && fingers.TryGetValue(lookId, out var first))
                    {
                        // A second finger on the look side: a pinch. Look stops while it lasts.
                        f.Role = Role.Pinch;
                        pinchId = id;
                        pinchSpread = (p - first.Last).magnitude;
                        first.Moved = true;
                        fingers[lookId] = first;
                    }
                }
                break;
            case MenuState.Paused:
            case MenuState.Caught:
                f.Button = MenuButtonAt(p);
                if (f.Button != Button.None) f.Role = Role.Button;
                break;
            case MenuState.Settings:
                if (RestartConfirmationOpen)
                {
                    // END RUN's question covers the sheet: only its chips answer.
                    f.Button = MenuButtonAt(p);
                    if (f.Button != Button.None) f.Role = Role.Button;
                    break;
                }
                if (SettingsPeek)
                {
                    // The full-screen preview: a tap anywhere brings the sheet back, except on a narrow sheet's ROW CARD, where a
                    // cell sets its choice and the rest of the card holds (a near miss never returns).
                    f.Role = Role.Button;
                    if (PeekCardRect.width > 0f && PeekCardRect.Contains(p)) { f.Button = Button.PeekCell; f.Row = PeekCellAt(p); }
                    else f.Button = Button.SettingsPeekBack;
                    break;
                }
                f.Button = MenuButtonAt(p);
                if (f.Button != Button.None) f.Role = Role.Button;
                else if (MapUnfolded && PadMap != null && PadMapRect.Contains(p))
                {
                    // CONTROLLER's map: the lift chooses the callout under it, or listens for the chosen one (Activate). A drag that
                    // starts on it takes the list from where it is, as one on a row does (11-04: with no ScrollStart the list jumped
                    // to its top under the finger).
                    f.Role = Role.Button;
                    f.Button = Button.PadMapTap;
                    f.ScrollStart = SettingsScroll;
                    scrollVelocity = 0f;
                    following = false;
                }
                else if (LanguageTagAt(p) != -1)
                {
                    f.Role = Role.Button;
                    f.Button = Button.LanguageRow;
                    f.Row = LanguageTagAt(p);
                    // The row has the focus while a finger is on it (the strip keeps the charm under it chosen); a cell swings once.
                    ActiveSettingsRow = LanguageRowId();
                    if (LanguageStrip.Grid && f.Row >= 0) LanguageStrip.HoverCell(LanguageLocal(p));
                    // A drag up or down it takes the list from where it is (Move), as one on a row or on the map does.
                    f.ScrollStart = SettingsScroll;
                    scrollVelocity = 0f;
                    following = false;
                }
                else if (SettingsTabAt(p, out var tabHit))
                {
                    f.Role = Role.Button;
                    f.Button = Button.SettingsTab;
                    f.Row = tabHit;
                }
                // The column's picture, GRAPHICS' game or a phone row's phone: the view sets the rect only while one shows. It holds
                // the row it showed as the finger came down (pictureBefore: a pad's focus, not touch's open row).
                else if (SettingsPreviewRect.width > 0f && SettingsPreviewRect.Contains(p))
                {
                    f.Role = Role.Button;
                    f.Button = Button.SettingsPreview;
                    pictureHeld = pictureBefore != null ? SlotIdOf(pictureBefore.Key) : -1;
                }
                else if (SettingsRowAt(p, out var row, out var dir))
                {
                    f.Role = Role.Button;
                    f.Button = Button.SettingsRow;
                    f.Row = row;
                    f.RowDirection = dir;
                    f.ScrollStart = SettingsScroll;
                    scrollVelocity = 0f;
                    following = false;
                }
                else if (SettingsScrollViewport.Contains(p))
                {
                    // Headers and blank parts of the viewport also allow a scroll gesture.
                    f.Role = Role.Scroll;
                    f.ScrollStart = SettingsScroll;
                    scrollVelocity = 0f;
                    following = false;
                }
                else if (!SettingsCardRect.Contains(p))
                {
                    // The frost around the card is a way back too; BACK shows pressed while the tap is held.
                    f.Role = Role.Button;
                    f.Button = Button.SettingsClose;
                    f.Scrim = true;
                }
                break;
        }
        if (f.Role == Role.None) return;
        fingers[id] = f;
        if (f.Role == Role.Button)
        {
            PressedButton = f.Button;
            PressedSettingsRow = f.Row;
        }
    }

    void Move(int id, Finger f, Vector2 p, Vector2 delta)
    {
        // A78: a finger with no role until it lifts (a key mid-stroke, an edge commit, HOLD's thumb) moves nothing.
        if (f.Inert) return;
        switch (f.Role)
        {
            case Role.Move:
                moveFinger = p;
                break;
            case Role.PhoneScreen:
                FrontRoomsPhoneView.TouchMoved(id, PhonePixels(p));
                break;
            case Role.PhonePending:
            case Role.PlasticPending:
            case Role.BandPending:
                // Held for its verdict: the view hears nothing of it until the classifier gives it back (GESTURE_SPEC 4.2).
                strokeTrace.Add(FrontRoomsTouchMotion.Now, p.x);
                Classify(id, f, p);
                break;
            case Role.PhoneDrive:
                strokeTrace.Add(FrontRoomsTouchMotion.Now, p.x);
                DriveFrame(id, f, p);
                break;
            case Role.PhoneHold:
                break;
            case Role.Look:
                if (id == lookId) lookTrace.Add(FrontRoomsTouchMotion.Now, p.x);
                if (pinchId >= 0) { Pinch(p, PinchOther(id)); break; }
                frameLook += LookDegrees(delta);
                if ((p - f.Start).sqrMagnitude > TapSlop * TapSlop) { f.Moved = true; fingers[id] = f; }
                break;
            case Role.Pinch:
                Pinch(p, PinchOther(id));
                break;
            case Role.Use:
                // A thumb that starts on USE may slide on to look (keeping the dot on a pane while it holds), after a little slop.
                if (!f.Moved && (p - f.Start).sqrMagnitude > UseLookSlop * UseLookSlop) { f.Moved = true; fingers[id] = f; }
                else if (f.Moved) frameLook += LookDegrees(delta);
                break;
            case Role.Button:
                if (f.Button == Button.SettingsRow && f.RowDirection >= RowSet && SlotRow(f.Row)?.Kind == FrontRoomsSettingsMenu.Kind.Slider
                    && Mathf.Abs(p.x - f.Start.x) > ScrollStartSlop && Mathf.Abs(p.x - f.Start.x) >= Mathf.Abs(p.y - f.Start.y))
                {
                    // A sideways drag that starts on a slider's track moves the slider; an upward one scrolls the list.
                    f.Role = Role.SliderDrag;
                    fingers[id] = f;
                    PressedButton = Button.None;
                    goto case Role.SliderDrag;
                }
                if ((f.Button == Button.SettingsRow || f.Button == Button.PadMapTap) && SettingsScrollViewport.Contains(f.Start) && Mathf.Abs(p.y - f.Start.y) > ScrollStartSlop)
                {
                    // A drag in the touch column scrolls it instead of tapping the row.
                    f.Role = Role.Scroll;
                    fingers[id] = f;
                    PressedButton = Button.None;
                    PressedSettingsRow = -1;
                    goto case Role.Scroll;
                }
                if (f.Button == Button.LanguageRow)
                {
                    // A drag up or down the sheet scrolls it, as on any row.
                    var dy = Mathf.Abs(p.y - f.Start.y);
                    if (SettingsScrollViewport.Contains(f.Start) && dy > ScrollStartSlop && dy > Mathf.Abs(p.x - f.Start.x))
                    {
                        f.Role = Role.Scroll;
                        fingers[id] = f;
                        PressedButton = Button.None;
                        PressedSettingsRow = -1;
                        goto case Role.Scroll;
                    }
                    // A slide along the strip takes the press to the charm under the finger, and the lift picks it; off the
                    // strip nothing is pressed. The finger sees what it will pick, so charms under 44 pt apart stay safe.
                    var at = LanguageTagAt(p);
                    // In the grid a press on the head stays on the head (a tap folds it), and one on the cells moves from cell to cell.
                    if (at == LanguageHead || f.Row == LanguageHead) at = at == LanguageHead && f.Row == LanguageHead ? LanguageHead : -1;
                    var off = at == -1;
                    if (off != f.Cancelled || (!off && at != f.Row))
                    {
                        f.Cancelled = off;
                        if (!off) f.Row = at;
                        if (!off && at >= 0 && LanguageStrip.Grid) LanguageStrip.HoverCell(LanguageLocal(p));
                        fingers[id] = f;
                        PressedButton = off ? Button.None : f.Button;
                        PressedSettingsRow = off ? -1 : f.Row;
                    }
                    break;
                }
                var cancelled = !StillOnButton(f, p);
                if (cancelled != f.Cancelled)
                {
                    f.Cancelled = cancelled;
                    fingers[id] = f;
                    PressedButton = cancelled ? Button.None : f.Button;
                    PressedSettingsRow = cancelled ? -1 : f.Row;
                }
                break;
            case Role.PanelScroll:
                TranscriptScroll = Mathf.Clamp(f.ScrollStart + (p.y - f.Start.y), 0f, TranscriptScrollMax);
                break;
            case Role.Scroll:
                SettingsScroll = Mathf.Clamp(f.ScrollStart + (p.y - f.Start.y), 0f, SettingsScrollMax);
                scrollVelocity = FrontRoomsTouchMotion.Delta > 0f ? delta.y / FrontRoomsTouchMotion.Delta : 0f;
                break;
            case Role.SliderDrag:
            {
                var r = SlotRow(f.Row);
                if (r == null) break;
                foreach (var s in slots)
                {
                    if (s.Id != f.Row || s.Header) continue;
                    var rect = s.Rect;
                    rect.y += SettingsScroll;
                    var drawn = FrontRoomsHandheld.ClearRect(rect, true);
                    var stop = FrontRoomsSettingsMenu.StopAt(r, drawn.xMax - p.x, FrontRoomsSettingsMenu.Touch, 10000f);
                    if (stop >= 0 && stop != r.Index) ApplySettingsRow(f.Row, RowSet + stop);
                    break;
                }
                PressedSettingsRow = f.Row;
                break;
            }
        }
    }

    Rect SettingsCardRect
    {
        get
        {
            var size = Layout.SettingsCardSize;
            return new Rect(Layout.SettingsCardCenter - size * .5f, size);
        }
    }

    bool StillOnButton(Finger f, Vector2 p)
    {
        var L = Layout;
        // A frost tap must stay a tap outside the card (a drag that wanders onto the card cancels it).
        if (f.Scrim) return !SettingsCardRect.Contains(p) && (p - f.Start).sqrMagnitude <= TapSlop * TapSlop * 4f;
        switch (f.Button)
        {
            case Button.Pause: return !PauseHidden && FrontRoomsTouchLayout.Contains(L.PauseCenter, new Vector2(L.PauseHitSize + ButtonCancelSlop, L.PauseHitSize + ButtonCancelSlop), p);
            case Button.TextChip: return OnTextChip(L, p, ButtonCancelSlop);
            case Button.SprintToggle: return FrontRoomsTouchLayout.Contains(L.SprintButtonCenter, L.SprintButtonHitRadius + ButtonCancelSlop, p);
            case Button.PhoneBack: return FrontRoomsTouchLayout.Contains(UseCenterNow, L.UseHitRadius + ButtonCancelSlop, p);
            case Button.PhoneChip: return PhoneChipShown && FrontRoomsTouchLayout.Contains(PhoneChipHit.center, PhoneChipHit.size + new Vector2(ButtonCancelSlop, ButtonCancelSlop), p);
            case Button.SettingsRow:
            case Button.SettingsTab:
            case Button.SettingsPreview:
            case Button.SettingsPeekBack:
            case Button.PeekCell:
            case Button.PadMapTap:
                return (p - f.Start).sqrMagnitude <= TapSlop * TapSlop * 4f;
            case Button.LanguageRow:
                // Anywhere on the strip: a slide along it moves the press (Move), it is not a cancel; the grid's head stays the head.
                return f.Row == LanguageHead ? LanguageTagAt(p) == LanguageHead : LanguageTagAt(p) >= 0;
            default:
                if (!TryGetChip(f.Button, out var c, out var size)) return false;
                return FrontRoomsTouchLayout.Contains(c, size + Vector2.one * (12f + ButtonCancelSlop), p);
        }
    }

    void End(int id, Finger f, Vector2 p, bool cancelled)
    {
        fingers.Remove(id);
        // A78: HOLD's thumb lifting lets the phone go (a cancel is its lift too, GESTURE_SPEC 4.5); a finger with no role does nothing.
        if (holdId == id) holdId = -1;
        if (f.Inert) return;
        switch (f.Role)
        {
            case Role.Move:
                if (moveId == id)
                {
                    moveId = -1;
                    SetRunning(false);
                    shotBackArmed = false;
                    // A close-up's hidden stick is only a pull-back: a tap on it is a tap on the picture, often right under it.
                    if (!cancelled && menuState == MenuState.Inspect && FrontRoomsTouchMotion.Now - f.StartTime <= TapMaxSeconds && (p - f.Start).sqrMagnitude <= TapSlop * TapSlop)
                        frameZoomToggle = true;
                }
                break;
            case Role.Look:
                if (lookId == id)
                {
                    lookId = -1;
                    // A78, the ratchet guard's stamp (review C2): when this look lifted and how fast it was going sideways.
                    leftLookLiftAt = FrontRoomsTouchMotion.Now;
                    leftLookLiftSpeedX = lookTrace.Slope(leftLookLiftAt, FrontRoomsPhoneGesture.VelocityWindow);
                    var quick = FrontRoomsTouchMotion.Now - f.StartTime <= TapMaxSeconds;
                    var tap = !cancelled && quick && !f.Moved && (p - f.Start).sqrMagnitude <= TapSlop * TapSlop;
                    if (pinchId >= 0)
                    {
                        // The pinch's other finger carries on looking.
                        if (fingers.TryGetValue(pinchId, out var other)) { other.Role = Role.Look; other.Moved = true; fingers[pinchId] = other; lookId = pinchId; }
                        pinchId = -1;
                    }
                    else if (tap && menuState == MenuState.Inspect) frameZoomToggle = true;   // the second tap: the full view, and back
                    // A78: a tap in the edge mark is the mark's (review m3); one on the phone leaving after a set-aside is dropped
                    // (review m4): neither reaches the world.
                    else if (tap && f.Mark) MarkTapped();
                    else if (tap && f.OnDepartingBody) { }
                    // With the phone up a tap is a look, never a USE on the world (20_design D3, review 12-03): it would open a
                    // close-up, take a key or try a door past the phone's lock.
                    else if (tap && !FrontRoomsPhone.LocksWorld)
                    {
                        var frame = Layout.Frame;
                        LookTapped?.Invoke(new Vector2(p.x / Mathf.Max(1f, frame.x), p.y / Mathf.Max(1f, frame.y)));
                    }
                }
                break;
            case Role.Pinch:
                if (pinchId == id) pinchId = -1;
                break;
            case Role.Use:
                if (useId == id) ReleaseUse();
                break;
            case Role.PhoneDrive:
                if (driveId == id) EndDrive(f, p, cancelled);
                break;
            case Role.PhoneHold:
                break;
            case Role.PhonePending:
                // A glass or margin finger that never left its slop: the view's tap, which the view's rest guard drops after 0.5 s
                // still (GESTURE_SPEC section 9).
                FrontRoomsPhoneView.TouchEnded(id, PhonePixels(p), cancelled);
                break;
            case Role.PlasticPending:
                // A tap on the plastic is a look tap (nothing while the phone holds the world) and L4's nudge: the phone gives a
                // little to the right, "it slides sideways" (not under Reduce Motion). With PHONE BY TAP on it puts the phone away,
                // timed as a key (Red's question 3, 2026-12-05 00:39); a resting thumb's lift is no tap.
                if (!cancelled && FrontRoomsSettings.TouchPhoneByTap && FrontRoomsPhone.Raised && FrontRoomsTouchMotion.Now - f.StartTime < RestSeconds)
                    framePhoneDown = true;
                else if (LookTap(f, p, cancelled) && !FrontRoomsHandheld.ReduceMotion && !(ExternalInput && !Layout.InLookZone(f.Start)))
                    StartNudge();
                break;
            case Role.BandPending:
                if (cancelled) break;
                // A tap in the edge mark is the mark's, never the world's (review m3): its nudge and PHONE for 2 s; with PHONE BY
                // TAP on, the phone, timed as a key (question 3). A resting thumb's lift is no tap (RestSeconds, as PHONE BY TAP's
                // on the plastic: check D1, a thumb parked 2 s on the groove must not raise the phone as it lifts). A tap on the
                // phone leaving after a set-aside reaches nothing (review m4, check D1). Any other tap in the band is a look tap
                // (a door, a key).
                if (f.Mark) { if (FrontRoomsTouchMotion.Now - f.StartTime < RestSeconds) MarkTapped(); }
                else if (!f.OnDepartingBody) LookTap(f, p, false);
                break;
            case Role.PhoneScreen:
                FrontRoomsPhoneView.TouchEnded(id, PhonePixels(p), cancelled);
                break;
            case Role.Start:
                if (!cancelled) frameStartDown = true;
                break;
            case Role.Button:
                PressedButton = Button.None;
                PressedSettingsRow = -1;
                // The lift picks the charm under the finger, wherever the slide took it.
                if (f.Button == Button.LanguageRow && f.Row != LanguageHead && LanguageTagAt(p) >= 0) f.Row = LanguageTagAt(p);
                if (!cancelled && !f.Cancelled && StillOnButton(f, p)) Activate(f);
                break;
            case Role.SliderDrag:
                PressedSettingsRow = -1;
                ActiveSettingsRow = f.Row;
                SetOpenRow(f.Row);
                FollowRow(f.Row);
                break;
            case Role.Scroll:
                break;
            case Role.TerminalPicture:
                if (!cancelled) ResolveTerminalTouch(f, p);
                break;
        }
    }

    // ---------------------------------------------------------------- the phone's strokes (A78)
    // Red, 2026-12-04: "从左向右滑把手机暂时撇在一边" (20:39) and "手机滑回来的方式是从屏幕的右侧往左边滑，右侧边缘" (20:40). The
    // design is runs/a78/final/GESTURE_SPEC.md; its numbers, the classifier, the commit rule and the drive are FrontRoomsPhoneGesture's,
    // shared with the core and the Editor tests. Here: which finger is held, driven or let go, and the frame's intents.

    /// <summary>Holds a finger on the phone for the classifier (GESTURE_SPEC 4.2): its region, slop and cone; its samples start.</summary>
    void HoldOnPhone(ref Finger f, Role role, FrontRoomsPhoneGesture.Region region, float slop, float cone)
    {
        f.Role = role;
        f.Region = region;
        f.Slop = slop;
        f.Cone = cone;
        strokeTrace.Clear();
        strokeTrace.Add(f.StartTime, f.Start.x);
    }

    /// <summary>Holds a finger in the band as a look (GESTURE_SPEC 4.3): 8 pt inward within 0.5 s, ±45° (A94), makes it a bring-back when
    /// it landed in the band itself (InBand); one that landed in the edge mark's rect beyond the band is held only for the mark's tap
    /// and looks on any verdict (check D2).</summary>
    void HoldInBand(ref Finger f, BandKind kind, bool mark)
    {
        f.Role = Role.BandPending;
        f.Band = kind;
        f.Mark = mark;
        f.InBand = BandRect.Contains(f.Start);
        f.Slop = FrontRoomsPhoneGesture.BandSlop;
        f.Cone = FrontRoomsPhoneGesture.BandConeDeg;
        strokeTrace.Clear();
        strokeTrace.Add(f.StartTime, f.Start.x);
    }

    /// <summary>A stroke starting on a list or the reader pushes only within ±30° of the horizontal, since their own drag reads y
    /// only (review C11); elsewhere ±40°.</summary>
    static float PushCone(int id)
    {
        var target = FrontRoomsPhoneView.TargetOf(id);
        return target == FrontRoomsPhoneScreens.TList || target == FrontRoomsPhoneScreens.TReader
            ? FrontRoomsPhoneGesture.ListConeDeg : FrontRoomsPhoneGesture.PushConeDeg;
    }

    /// <summary>The ratchet guard (review C2): within 0.4 s of a look's lift that moved left faster than 100 pt/s, or while another
    /// finger holds the look, a band touch is a look at once, with no hold and no verdict.</summary>
    bool BandLooksAtOnce() =>
        FrontRoomsPhoneGesture.ClassifyBand(Vector2.zero, 0f, FrontRoomsTouchMotion.Now - leftLookLiftAt, leftLookLiftSpeedX, lookId >= 0)
            == FrontRoomsPhoneGesture.Verdict.Look;

    /// <summary>Another finger is on the phone (review C4): the view's, held for a verdict, driving it, or HOLD's thumb; not the
    /// stick's, a look's or one with no role.</summary>
    bool PhoneHasFinger()
    {
        foreach (var pair in fingers)
        {
            var g = pair.Value;
            if (g.Inert) continue;
            if (g.Role == Role.PhoneScreen || g.Role == Role.PhonePending || g.Role == Role.PlasticPending || g.Role == Role.PhoneDrive
                || g.Role == Role.PhoneHold) return true;
        }
        return false;
    }

    /// <summary>A finger is held for a verdict (on the phone or in the band).</summary>
    bool StrokeHeld()
    {
        foreach (var pair in fingers)
        {
            var r = pair.Value.Role;
            if (!pair.Value.Inert && (r == Role.PhonePending || r == Role.PlasticPending || r == Role.BandPending)) return true;
        }
        return false;
    }

    bool StrokeActive() => driveId >= 0 || StrokeHeld();

    /// <summary>A second finger came onto the phone: a finger still held there is decided now, the view's on the glass and its margin,
    /// a look on the plastic and PUT AWAY (review C4). A pinch never pushes.</summary>
    void CompanyArrived()
    {
        strokeIds.Clear();
        foreach (var pair in fingers)
            if (!pair.Value.Inert && (pair.Value.Role == Role.PhonePending || pair.Value.Role == Role.PlasticPending)) strokeIds.Add(pair.Key);
        foreach (var other in strokeIds)
        {
            var g = fingers[other];
            var glass = g.Region == FrontRoomsPhoneGesture.Region.Glass || g.Region == FrontRoomsPhoneGesture.Region.Margin;
            var v = FrontRoomsPhoneGesture.ClassifyUp(g.Region, g.Last - g.Start, FrontRoomsTouchMotion.Now - g.StartTime, g.Slop, 0f, g.Cone, true);
            if (v != FrontRoomsPhoneGesture.Verdict.Theirs && v != FrontRoomsPhoneGesture.Verdict.Look)
                v = glass ? FrontRoomsPhoneGesture.Verdict.Theirs : FrontRoomsPhoneGesture.Verdict.Look;
            Decide(other, g, g.Last, v);
        }
    }

    /// <summary>A held finger moved: the classifier's verdict, or still pending (GESTURE_SPEC 4.2-4.3). The band's guards were read
    /// at its touch-down.</summary>
    void Classify(int id, Finger f, Vector2 p)
    {
        var d = p - f.Start;
        var now = FrontRoomsTouchMotion.Now;
        var v = f.Role == Role.BandPending
            ? FrontRoomsPhoneGesture.ClassifyBand(d, now - f.StartTime, 1e6f, 0f, false)
            : FrontRoomsPhoneGesture.ClassifyUp(f.Region, d, now - f.StartTime, f.Slop, strokeTrace.Slope(now, FrontRoomsPhoneGesture.DeliberateWindow), f.Cone, false);
        Decide(id, f, p, v);
    }

    // A92 (Red 2026-12-06 13:41:23, 系统设计's chat; brief briefs/interaction.md 13:4x): while the stick walks, a touch that begins on the
    // raised phone is held to its slop even on the plan, and a drag past it is the look (the push-aside and the map's pan give way;
    // RUN still sets the phone aside, A79); a tap stays the phone's (the pending touch's release is the view's tap, as before).
    bool WalkLooks => moveId >= 0;

    /// <summary>Acts on a verdict: a push or a bring-back starts the drive; the view's gets this move (its own slop starts its pan or
    /// scroll); a look applies the held displacement this frame and looks on. A bring-back starts only from the band itself: a touch
    /// held in the edge mark's rect beyond it looks (check D2). While the stick walks a held phone touch past its slop is the look
    /// (A92); under the slop it stays held, so a tap that wobbles a point or two is still the phone's.</summary>
    void Decide(int id, Finger f, Vector2 p, FrontRoomsPhoneGesture.Verdict v)
    {
        if (v != FrontRoomsPhoneGesture.Verdict.Pending && f.Role == Role.PhonePending && WalkLooks && moveId != id)
        {
            FrontRoomsPhoneView.TouchStolen(id);
            ToLook(id, f, p);
            return;
        }
        switch (v)
        {
            case FrontRoomsPhoneGesture.Verdict.Push:
                if (f.Role != Role.BandPending) StartDrive(id, f, p, true);
                break;
            case FrontRoomsPhoneGesture.Verdict.BringBack:
                if (f.Role == Role.BandPending)
                {
                    if (f.InBand) StartDrive(id, f, p, false);
                    else ToLook(id, f, p);
                }
                break;
            case FrontRoomsPhoneGesture.Verdict.Theirs:
            case FrontRoomsPhoneGesture.Verdict.Look:
                if (f.Role == Role.PhonePending)
                {
                    f.Role = Role.PhoneScreen;
                    fingers[id] = f;
                    FrontRoomsPhoneView.TouchMoved(id, PhonePixels(p));
                }
                else ToLook(id, f, p);
                break;
        }
    }

    /// <summary>A held plastic or band touch becomes the look, its held displacement applied this frame (at most about 8 pt, 1.6°
    /// at LOOK SPEED 100 %); with the look already taken, or with a pad's mode on the plastic off the look side, it has no role.</summary>
    void ToLook(int id, Finger f, Vector2 p)
    {
        var L = Layout;
        var quiet = ExternalInput && f.Role == Role.PlasticPending && !L.InLookZone(f.Start);
        if (!quiet && lookId < 0 && L.InLookZone(f.Start))
        {
            f.Role = Role.Look;
            f.Moved = true;
            lookId = id;
            frameLook += LookDegrees(p - f.Start);
            lookTrace.Clear();
            lookTrace.Add(FrontRoomsTouchMotion.Now, p.x);
        }
        else f.Inert = true;
        fingers[id] = f;
    }

    /// <summary>T, the drive's travel in points: the view's right edge to the body's left edge at Lift 1, plus 3 % of the body
    /// (FrontRoomsPhone.AsideTravelPx; GESTURE_SPEC 5.2). From BodyRect while that is not published; half the frame at the least.</summary>
    float TravelPoints
    {
        get
        {
            var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
            var travel = FrontRoomsPhone.AsideTravelPx / scale;
            if (travel > 1f) return travel;
            var body = FrontRoomsPhone.BodyRect;
            if (body.width > 0f) travel = (FrontRoomsHandheld.ScreenPixels.x - body.xMin + FrontRoomsPhoneGesture.TravelMargin * body.width) / scale;
            return Mathf.Max(travel, Layout.Frame.x * .5f);
        }
    }

    /// <summary>The verdict was a push or a bring-back: this finger drives. A glass or margin finger is taken from the view (no tap;
    /// its scroll or pan back where it started). A set-aside drives from Lift 1; a bring-back from the Lift it catches (0, or a
    /// set-aside's completion caught in the band: review F4). The dock's and a close-up's drive nothing: decided at the release.</summary>
    void StartDrive(int id, Finger f, Vector2 p, bool setAside)
    {
        EndNudge();
        if (f.Role == Role.PhonePending) FrontRoomsPhoneView.TouchStolen(id);
        driveSetAside = setAside;
        driveMoves = setAside || f.Band == BandKind.Play;
        driveStartX = f.Start.x;
        driveSlop = f.Slop;
        driveTicked = false;
        driveLift0 = setAside ? 1f : Mathf.Clamp01(FrontRoomsPhone.Lift);
        f.Role = Role.PhoneDrive;
        fingers[id] = f;
        driveId = id;
        DriveFrame(id, f, p);
    }

    /// <summary>One frame of a drive (GESTURE_SPEC 5.2): Lift = L0 ∓ max(0, d − slop) / T, linear under the thumb. The tick where the
    /// travel first crosses the commit point (L5, re-armed 8 pt back: review m2). In HOLD a bring-back commits at that crossing and
    /// the thumb becomes the hold (section 7). A set-aside that brings the thumb within 8 pt of the view's right edge after 24 pt
    /// commits there, as a release (review C7).</summary>
    void DriveFrame(int id, Finger f, Vector2 p)
    {
        if (driveId != id) return;
        var travel = (p.x - driveStartX) * (driveSetAside ? 1f : -1f);
        var travelPoints = TravelPoints;
        if (driveMoves) FrontRoomsPhone.Drive(FrontRoomsPhoneGesture.DriveLift(driveLift0, travel, driveSlop, travelPoints, driveSetAside), true);
        var commitPoint = Mathf.Min(FrontRoomsPhoneGesture.CommitShare * travelPoints, FrontRoomsPhoneGesture.CommitPoints);
        if (!driveTicked && travel >= commitPoint)
        {
            driveTicked = true;
            FrontRoomsMobileHaptics.PhoneCommitted();
        }
        else if (driveTicked && travel < commitPoint - TapSlop) driveTicked = false;
        if (!driveSetAside && f.Band != BandKind.CloseUp && FrontRoomsPhoneSettings.HoldToRaise && travel >= commitPoint)
        {
            driveId = -1;
            Commit(f, -strokeTrace.Slope(FrontRoomsTouchMotion.Now, FrontRoomsPhoneGesture.VelocityWindow));
            f.Role = Role.PhoneHold;
            holdId = id;
            fingers[id] = f;
            return;
        }
        if (driveSetAside && Layout.Frame.x - p.x <= FrontRoomsPhoneGesture.EdgeCommitPoints && travel >= FrontRoomsPhoneGesture.EdgeCommitMinTravel)
        {
            driveId = -1;
            Commit(f, strokeTrace.Slope(FrontRoomsTouchMotion.Now, FrontRoomsPhoneGesture.VelocityWindow));
            f.Inert = true;
            fingers[id] = f;
        }
    }

    /// <summary>The driving finger lifts: the commit rule on its travel, its speed over the last 80 ms and its room to the view's edge
    /// (GESTURE_SPEC 5.3); else it springs back, the core completing to the rules' rest. In HOLD a bring-back let go before its
    /// commit point raises nothing (section 7); a close-up's needs no HOLD rule (its chip raises by RaiseOnMap, which stays up). A
    /// cancelled touch changes no rule (section 4.5).</summary>
    void EndDrive(Finger f, Vector2 p, bool cancelled)
    {
        driveId = -1;
        var sign = driveSetAside ? 1f : -1f;
        var travel = (p.x - driveStartX) * sign;
        var v = strokeTrace.Slope(FrontRoomsTouchMotion.Now, FrontRoomsPhoneGesture.VelocityWindow) * sign;
        var holdRule = !driveSetAside && f.Band != BandKind.CloseUp && FrontRoomsPhoneSettings.HoldToRaise;
        var commit = !cancelled && !holdRule
            && FrontRoomsPhoneGesture.Commits(travel, v, TravelPoints, Layout.Frame.x - p.x, driveSetAside, out _);
        if (commit) Commit(f, v);
        else if (driveMoves) FrontRoomsPhone.DriveEnd(false, cancelled ? 0f : v);
    }

    /// <summary>A stroke commits: the rules switch this frame through the direction-checked intent (the host lowers; or raises from
    /// the Lift where the phone is), and the core completes the motion from the release's place and speed (游戏视觉's OUT or IN,
    /// their spec section 1.5). <paramref name="v"/>: the thumb's speed toward the stroke's goal, pt/s. The tick plays if the
    /// crossing did not (a commit by speed or at the edge: review m2). The cues learn: L3 at the first set-aside by touch, L2 after
    /// two bring-backs from the band. The dock's bring-back is the timed raise out of the cradle and a close-up's is the chip's
    /// press, both PhoneDown (GESTURE_SPEC 14, 15).</summary>
    void Commit(Finger f, float v)
    {
        if (!driveTicked) FrontRoomsMobileHaptics.PhoneCommitted();
        driveTicked = true;
        if (driveSetAside)
        {
            frameLowerDown = true;
            if (!TaughtPhoneAside) SetPhoneTaught(false, true);
        }
        else
        {
            if (f.Band == BandKind.Play) frameRaiseDown = true;
            else framePhoneDown = true;
            CountEdgeReturn();
        }
        if (driveMoves) FrontRoomsPhone.DriveEnd(true, v);
    }

    /// <summary>A tap in the edge mark (review m3): with PHONE BY TAP on it brings the phone, timed as a key (Red's question 3); else
    /// the mark nudges 4 pt inward and shows PHONE for 2 s (L2), so a player tapping it as a button learns it slides. In HOLD the
    /// groove held is PHONE BY TAP's input (Begin) and a tap's PhoneDown would raise nothing there, so a tap on the mark's word
    /// beyond the band nudges the groove and shows PHONE instead (check D2).</summary>
    void MarkTapped()
    {
        if (FrontRoomsSettings.TouchPhoneByTap && !FrontRoomsPhoneSettings.HoldToRaise && menuState == MenuState.Playing && !FrontRoomsPhone.Raised)
            framePhoneDown = true;
        else MarkTappedAt = FrontRoomsTouchMotion.Now;
    }

    /// <summary>A held touch that lifted inside its slop: a look tap, as a look's (a door or a key under it; in a close-up the full
    /// view). Nothing while the phone holds the world (20_design D3), nor from a pad's quiet plastic. True when the lift was a tap.</summary>
    bool LookTap(Finger f, Vector2 p, bool cancelled)
    {
        var tap = !cancelled && FrontRoomsTouchMotion.Now - f.StartTime <= TapMaxSeconds && (p - f.Start).sqrMagnitude <= TapSlop * TapSlop;
        if (!tap) return false;
        if (menuState == MenuState.Inspect) { frameZoomToggle = true; return true; }
        if (ExternalInput && f.Role == Role.PlasticPending && !Layout.InLookZone(f.Start)) return true;
        if (FrontRoomsPhone.LocksWorld) return true;
        var frame = Layout.Frame;
        LookTapped?.Invoke(new Vector2(p.x / Mathf.Max(1f, frame.x), p.y / Mathf.Max(1f, frame.y)));
        return true;
    }

    /// <summary>L4 (GESTURE_SPEC 16; the guided design's L4): a tap on the plastic moves the phone 6 pt to the right and back over
    /// 0.24 s, Lift dipping to 1 - 6/T, so a player who taps the phone looking for a button sees it slides sideways. The touch
    /// layer's own drive (held false: the core posts no AsideDragStarted for it); on the vertical axis the view ignores it, as any
    /// drive. 游戏视觉 may decline it (one constant: NudgePoints).</summary>
    void StartNudge()
    {
        if (driveId >= 0 || !FrontRoomsPhone.Raised) return;
        EndNudge();
        nudging = true;
        nudgeAt = FrontRoomsTouchMotion.Now;
        TickNudge();
    }

    /// <summary>One frame of the nudge: a drive is never left on without a Drive this frame (the core ends it then).</summary>
    void TickNudge()
    {
        if (!nudging) return;
        var t = (FrontRoomsTouchMotion.Now - nudgeAt) / NudgeSeconds;
        if (t >= 1f || driveId >= 0 || !FrontRoomsPhone.Raised || menuState != MenuState.Playing) { EndNudge(); return; }
        FrontRoomsPhone.Drive(1f - NudgePoints / TravelPoints * Mathf.Sin(Mathf.PI * Mathf.Clamp01(t)), false);
    }

    /// <summary>
    /// After this frame's fingers and the stick, before the snapshot (review F3; GESTURE_SPEC 4.5). A pad's or keyboard's PHONE
    /// during a stroke or HOLD's hold, or a RUN that puts the raised phone away during a stroke (A79), ends the stroke with no
    /// decision: the key's or RUN's own lower or raise follows in the host, and the core runs that move from the current Lift and
    /// speed. A stroke whose rules changed under it some other way (the catch, a raise from code) ends the same way.
    /// </summary>
    void StrokesAfterTouches()
    {
        var held = StrokeHeld();
        if (driveId >= 0 || held || holdId >= 0)
        {
            var key = ExternalInput && FrontRoomsInput.PhysicalFrame().PhoneDown;
            // RUN's press this frame: a run begun now, or a winded RUN's press (系统设计 2026-12-05c), both putting the phone away
            var run = (driveId >= 0 || held) && FrontRoomsPhone.Raised && ((Running && runBeganFrame == Time.frameCount) || WindedRunPressed);
            if (key || run || RulesTurnedUnderStroke()) EndStrokeForKey();
        }
        if (nudging && ExternalInput && FrontRoomsInput.PhysicalFrame().PhoneDown) EndNudge();
        TickNudge();
        var band = false;
        foreach (var pair in fingers) if (pair.Value.Role == Role.BandPending && !pair.Value.Inert) band = true;
        BandTouched = band;
    }

    /// <summary>The rules moved under a stroke without it: a set-aside's phone no longer raised, a bring-back's raised, a held finger
    /// on the phone with the phone gone, a held band touch with the band gone, a bring-back under the raise input's hold (I1).</summary>
    bool RulesTurnedUnderStroke()
    {
        var raised = FrontRoomsPhone.Raised;
        if (driveId >= 0 && (driveSetAside ? !raised : raised)) return true;
        // I1 (游戏视觉's take shot of the guard's phone): a bring-back under way when the hold comes ends with no decision.
        if (driveId >= 0 && !driveSetAside && FrontRoomsPhone.RaiseInputHeld) return true;
        var bandLive = BandLive;
        foreach (var pair in fingers)
        {
            var g = pair.Value;
            if (g.Inert) continue;
            if ((g.Role == Role.PhonePending || g.Role == Role.PlasticPending) && !raised) return true;
            if (g.Role == Role.BandPending && !bandLive) return true;
        }
        return false;
    }

    /// <summary>A key mid-stroke (review F3): the drive ends with no decision, no commit and no spring-back, so the key's own move
    /// continues from the current Lift and speed in the core; every finger on a stroke, and HOLD's thumb (a key while the thumb
    /// holds is a key's, GESTURE_SPEC section 7), has no role until it lifts. This frame's touch intents stay false: the key wins.</summary>
    void EndStrokeForKey()
    {
        if (driveId >= 0 && driveMoves) FrontRoomsPhone.DriveEnd(false, 0f);
        driveId = -1;
        holdId = -1;
        strokeIds.Clear();
        foreach (var pair in fingers)
        {
            var r = pair.Value.Role;
            if (r == Role.PhoneDrive || r == Role.PhoneHold || r == Role.PhonePending || r == Role.PlasticPending || r == Role.BandPending)
                strokeIds.Add(pair.Key);
        }
        foreach (var id in strokeIds)
        {
            var g = fingers[id];
            if (g.Role == Role.PhonePending && !g.Inert) FrontRoomsPhoneView.TouchStolen(id);
            g.Inert = true;
            fingers[id] = g;
        }
        framePhoneDown = frameRaiseDown = frameLowerDown = false;
    }

    Vector2 ViewportOf(Vector2 p) => new Vector2(p.x / Mathf.Max(1f, Layout.Frame.x), p.y / Mathf.Max(1f, Layout.Frame.y));

    /// <summary>TT1′: on a terminal's picture, or in the margin below it that row 25's soft keys reach into.</summary>
    bool OnTerminalPicture(Vector2 p)
    {
        var r = FrontRoomsInspectTerminal.PictureViewportRect;
        if (r.width <= 0f || r.height <= 0f) return false;
        var v = ViewportOf(p);
        return v.x >= r.xMin && v.x < r.xMax && v.y < r.yMax && v.y >= r.yMin - r.height * FrontRoomsInspectTerminal.SoftKeyMarginBelow;
    }

    /// <summary>TT1′ (41 §5.4): everything resolves on touch-up. A tap goes to the grid, a swipe pages on its main axis (up or left =
    /// next), and anything between does nothing.</summary>
    void ResolveTerminalTouch(Finger f, Vector2 p)
    {
        var held = FrontRoomsTouchMotion.Now - f.StartTime;
        var d = p - f.Start;
        if (held <= TapMaxSeconds && d.sqrMagnitude <= TapSlop * TapSlop)
        {
            FrontRoomsInspectTerminal.TapViewport(ViewportOf(p));
            return;
        }
        if (held > TerminalSwipeSeconds || d.magnitude < TerminalSwipeMin) return;
        var r = FrontRoomsInspectTerminal.PictureViewportRect;
        if (r.height <= 0f) return;
        var row = Mathf.FloorToInt((1f - (ViewportOf(f.Start).y - r.yMin) / r.height) * FrontRoomsTerminalGrid.Rows);
        if (row < TerminalSwipeFirstRow || row > TerminalSwipeLastRow) return;
        var next = Mathf.Abs(d.y) >= Mathf.Abs(d.x) ? d.y > 0f : d.x < 0f;
        FrontRoomsInspectTerminal.Swipe(next ? 1 : -1);
    }

    void Activate(Finger f)
    {
        switch (f.Button)
        {
            case Button.Pause:
            case Button.Resume:
                framePauseDown = true;
                break;
            case Button.Settings:
            case Button.SettingsClose:
                frameSettingsDown = true;
                break;
            case Button.Restart:
            case Button.RestartConfirm:
            case Button.TryAgain:
                frameRestartDown = true;
                break;
            case Button.ReturnTitle:
                ReturnTitleRequested?.Invoke();
                break;
            case Button.RestartCancel:
                RestartCancelRequested?.Invoke();
                break;
            case Button.TextChip:
                TranscriptToggled?.Invoke();
                break;
            case Button.SprintToggle:
                // A raise ends a run, so with the phone up a tap turns RUN on: RUN, which puts the phone away (A79). Winded the tap
                // turns nothing on, but with the phone up it is RUN's press for this frame, which puts the phone away with no run
                // (系统设计 2026-12-05c).
                // In a hide spot the same (2026-12-20): a run turned on behind the door would burst out at LEAVE.
                if (!Winded && !FrontRoomsInput.InHideSpot) SetRunning(!Running);
                else if (FrontRoomsPhone.Raised) windedRunFrame = Time.frameCount;
                break;
            case Button.PhoneBack:
                FrontRoomsPhoneView.Back();
                break;
            case Button.PhoneChip:
                // PH3 (教程设计 40 beat 1.2): the PHONE input this frame. The phone's host reads no raise while a close-up is open;
                // the game shuts the close-up and raises the phone on this floor's map (FrontRooms3DGame.PhoneChipPressed).
                if (menuState == MenuState.Inspect && PhoneChipShown) framePhoneDown = true;
                break;
            case Button.SettingsRow:
            {
                // LANGUAGE's word unfolds its grid and folds it again; a tap between its cells does nothing.
                var langRow = SlotRow(f.Row);
                if (langRow != null && langRow.Kind == FrontRoomsSettingsMenu.Kind.Language)
                {
                    ActiveSettingsRow = f.Row;
                    if (f.RowDirection != RowLine) { SetLanguageUnfolded(!LanguageUnfolded); if (LanguageUnfolded) FollowRow(f.Row); }
                    break;
                }
                // CONTROLLER's word unfolds its map and folds it again; a tap beside the drawing does nothing.
                if (langRow != null && langRow.Key == FrontRoomsSettingsMenu.Key.PadMap)
                {
                    ActiveSettingsRow = f.Row;
                    if (f.RowDirection != RowLine) { SetMapUnfolded(!MapUnfolded); if (MapUnfolded) FollowRow(f.Row); }
                    break;
                }
            }
                // A tap opens its row in place (hover never does) and works the control under it; a tap on the open row's first line
                // off its control closes it (SETTINGS_MOTION.md, as a click on the desktop).
                openArmed = false;
                if (f.RowDirection == RowExplain && f.Row == OpenSettingsRow) { ActiveSettingsRow = f.Row; SetOpenRow(-1); }
                else
                {
                    SetOpenRow(f.Row);
                    ApplySettingsRow(f.Row, f.RowDirection == RowLine ? RowExplain : f.RowDirection);
                    FollowRow(f.Row);
                }
                break;
            case Button.PadMapTap:
            {
                // A callout is chosen by a tap; the chosen one tapped again listens for a button (as a click on the desktop's map). A tap
                // on a fixed one chooses nothing, and shows its note where the phone has no room to draw it (option B, 2026-12-20: PeekAt).
                var mapAt = PadMapPoint(f.Start);
                foreach (var s in slots) if (!s.Header && s.Row != null && s.Row.Key == FrontRoomsSettingsMenu.Key.PadMap) ActiveSettingsRow = s.Id;
                if (PadMap == null) break;
                var at = PadMap.ActionAt(mapAt);
                if (at < 0) PadMap.PeekAt(mapAt);
                else if (at == PadMap.Focus) PadMap.BeginCapture();
                else if (PadMap.FocusAt(mapAt)) followChosen = true;
                break;
            }
            case Button.LanguageRow:
            {
                // The head (the key, the current name) unfolds the grid and folds it again; on the rail another charm picks at once;
                // in the grid a cell picks and the grid stays.
                ActiveSettingsRow = LanguageRowId();
                var listed = FrontRoomsLanguage.ListedLanguages;
                var current = f.Row >= 0 && f.Row < listed.Count && listed[f.Row] == FrontRoomsLanguage.Current;
                if (f.Row == LanguageHead || (!LanguageUnfolded && current))
                {
                    SetLanguageUnfolded(!LanguageUnfolded);
                    if (LanguageUnfolded) FollowRow(ActiveSettingsRow);
                }
                else LanguageStrip.Pick(f.Row);
                break;
            }
            case Button.SettingsTab:
                if (f.Row >= 0 && f.Row < FrontRoomsSettingsMenu.Tabs.Length && SettingsTab != FrontRoomsSettingsMenu.Tabs[f.Row])
                {
                    // A tab left of the shown one deals from the left, one to its right from the right, however far; no wrap
                    // (SPEC §8.1).
                    var side = f.Row < (int)SettingsTab ? -1 : 1;
                    SettingsTab = FrontRoomsSettingsMenu.Tabs[f.Row];
                    FrontRoomsSettingsMenu.LatchControlsOrder();
                    SettingsScroll = 0f;
                    scrollVelocity = 0f;
                    ActiveSettingsRow = -1;
                    CloseAllRows();
                    RaiseGroupSwitched(side);
                }
                break;
            case Button.SettingsPreview:
            {
                // The column's picture: the row it showed as the finger came down (a phone row's phone, or GRAPHICS' game). A phone
                // row opens too, so with touch the column takes its phone back after the peek (FINAL_DESIGN 4.2).
                var shown = pictureHeld >= 0 ? SlotRow(pictureHeld) : PictureRow;
                if (pictureHeld >= 0 && shown != null && shown.PhonePage.HasValue && OpenSettingsRow != pictureHeld) SetOpenRow(pictureHeld);
                pictureHeld = -1;
                BeginPeek(shown);
                break;
            }
            case Button.SettingsPeekBack:
                SettingsPeek = false;
                break;
            case Button.PeekCell:
                // The ROW CARD: a cell sets its choice; elsewhere on the card nothing happens.
                if (f.Row >= 0) ChoosePeekCell(f.Row);
                break;
        }
        // A tap on the ROW CARD off its cells does nothing, so it gives no confirm either (runs/touchpreview/final).
        if (f.Button != Button.Pause && f.Button != Button.SprintToggle && !(f.Button == Button.PeekCell && f.Row < 0)) FrontRoomsMobileInteractionEvents.MenuConfirmed();
    }

    /// <summary>The other finger of the pinch, where it is now.</summary>
    Vector2 PinchOther(int id)
    {
        var other = id == pinchId ? lookId : pinchId;
        return fingers.TryGetValue(other, out var f) ? f.Last : Vector2.zero;
    }

    /// <summary>A pinch's spread change, as a fraction of a zoom step (+ is closer).</summary>
    void Pinch(Vector2 p, Vector2 other)
    {
        var spread = (p - other).magnitude;
        frameZoom += (spread - pinchSpread) / (PinchPointsPerStep * Mathf.Max(.01f, Layout.Scale));
        pinchSpread = spread;
    }

    Vector2 LookDegrees(Vector2 deltaPoints)
    {
        var d = deltaPoints * lookDegreesPerPoint;
        // Drag up looks up (the game takes +y as up, as with the mouse); invert flips it. VERTICAL LOOK (12-11) scales the up and
        // down against the left and right, as it does a pad's and a mouse's.
        d.y *= FrontRoomsSettings.VerticalLookPercent / 100f;
        return new Vector2(d.x, invertLook ? -d.y : d.y);
    }

    void AddGyroLook()
    {
        if (gyroMode <= 0 || menuState != MenuState.Playing) return;
        if (gyroMode == 1 && lookId < 0 && useId < 0 && moveId < 0) return;
        var gyro = UnityEngine.InputSystem.Gyroscope.current;
        if (gyro == null || !gyro.enabled) return;
        var w = gyro.angularVelocity.ReadValue();
        // rad/s about the device axes, landscape: turning the phone left/right is the y axis, tilting it is x.
        // GYRO SPEED (12-11, research §5 item 16): the phone's own turn, 1:1 at 100 %, scaled.
        var degrees = new Vector2(-w.y, invertLook ? -w.x : w.x) * Mathf.Rad2Deg * FrontRoomsTouchMotion.Delta * (FrontRoomsSettings.TouchGyroSpeedPercent / 100f);
        frameLook += degrees;
    }

    void EnableGyroIfNeeded()
    {
        if (gyroMode <= 0) return;
        var gyro = UnityEngine.InputSystem.Gyroscope.current;
        if (gyro != null && !gyro.enabled) UnityEngine.InputSystem.InputSystem.EnableDevice(gyro);
    }
#else
    void AddGyroLook() { }
#endif

    void ReleaseUse()
    {
        if (useId < 0) return;
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        fingers.Remove(useId);
#endif
        useId = -1;
        FrontRoomsMobileInteractionEvents.UseReleased();
    }

    /// <summary>A43: as <see cref="ClearTouchState"/>, but the left finger stays on the stick (armed, so its pull-back presses once).</summary>
    void ClearTouchStateButStick()
    {
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        if (moveId >= 0 && fingers.TryGetValue(moveId, out var stick))
        {
            var id = moveId;
            var armed = shotBackArmed;
            ClearTouchState();
            fingers[id] = stick;
            moveId = id;
            shotBackArmed = armed;
            return;
        }
#endif
        ClearTouchState();
    }

    /// <summary>Touch points (bottom-left origin) to the phone view's screen pixels.</summary>
    static Vector2 PhonePixels(Vector2 points) => points * Mathf.Max(.01f, FrontRoomsHandheld.PointScale);

    void ClearTouchState()
    {
        if (useId >= 0) ReleaseUse();
#if UNITY_IOS || UNITY_ANDROID || UNITY_EDITOR
        fingers.Clear();
#endif
        FrontRoomsPhoneView.TouchCancelAll();
        // A78: a drive in progress ends cancelled, the core completing to the rules' rest (snapping while the phone is hidden: a
        // pause, a menu); HOLD's thumb is gone; this frame's phone presses drop (BUILD_BRIEF 3.6; GESTURE_SPEC 4.5).
        if (driveId >= 0 && driveMoves) FrontRoomsPhone.DriveEnd(false, 0f);
        EndNudge();
        driveId = holdId = -1;
        framePhoneDown = frameRaiseDown = frameLowerDown = false;
        BandTouched = false;
        moveId = lookId = pinchId = -1;
        shotBackArmed = false;
        SetRunning(false);
        windedRunFrame = -1;
        CurrentGait = FrontRoomsGait.Still;
        RunReach = 0f;
        PressedButton = Button.None;
        PressedSettingsRow = -1;
        frameMove = frameLook = Vector2.zero;
        frameZoom = 0f;
        frameZoomToggle = false;
        frameUseDown = framePauseDown = frameStartDown = frameSettingsDown = frameRestartDown = frameShotBack = false;
    }
}
