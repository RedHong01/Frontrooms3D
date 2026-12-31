using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.UI;

/// <summary>
/// N30, the phone's key hints (交互设计, 2026-12-04; the design: N30 FINAL_DESIGN.md). While the phone is up and a keyboard or a
/// pad is in hand, up to three lines beside the phone name the current screen's keys that do something there now and are not
/// yet learned, in 教程设计's order (08:52): the game's solid key chip (FrontRoomsPromptBar, Hud) and one word in the USE
/// line's face, as FrontRoomsKeyHud's line 1. They come 0.3 s after the raise ends, a screen change or the reader opening or
/// shutting; a key that does something retires its hint for that device (shown or not), a hint never used retires after
/// 60 s on screen; the rows never move until the next screen. Never in touch mode, never on the glass, never in the settings
/// preview; nothing here makes a sound.
/// The static half is the learned flags (FrontRooms.Touch.Taught.PhoneKeys / .PhonePad, X2's prefix) and the PHONE HINTS
/// row's read and write for 设置菜单 (08:59; IA §8.2). One component a run, added by FrontRoomsPhoneHost after the view;
/// its LateUpdate follows the view's, which publishes ScreenRect and BodyRect.
/// </summary>
[DefaultExecutionOrder(1)]
public sealed class FrontRoomsPhoneHints : MonoBehaviour
{
    // =================================================================== the hints and what has been learned (static)

    /// <summary>教程设计's hints in 08:52's order, which is also the bit order of the learned masks.</summary>
    public enum Hint { Phone, Screens, Floor, Zoom, Stamp, Place, Pointer, Open, List, Back, Page }

    public const int Count = 11;
    /// <summary>A hint never used retires after this long on screen in all (08:52: a start value for the playtest).</summary>
    public const float RetireAfter = 60f;

    /// <summary>TW3 (教程设计's 12-19 plan section 3d P3; TR18, RT8; 游戏视觉's design 17.4-17.6): while the phone is down, keys and
    /// pads get the edge mark's twin at the right edge, [TAB] PHONE ([Y] PHONE; HOLD [TAB] PHONE in HOLD), until the player has
    /// raised the phone this many times with that device's own input (the edge mark's two bring-backs). The raises are counted per
    /// device under the touch hints' prefix; PHONE HINTS OFF retires the line and ON gives it back (its read is unchanged, as the
    /// legend's).</summary>
    public const int BackRaises = 2;
    public const string BackKeysPref = "FrontRooms.Touch.Taught.PhoneBackKeys", BackPadPref = "FrontRooms.Touch.Taught.PhoneBackPad";

    /// <summary>Raises by the player's own key (false) or button (true) so far, 0 to BackRaises (read from PlayerPrefs on every
    /// call, as the hints' flags are).</summary>
    public static int BackRaisesDone(bool pad) => PlayerPrefs.GetInt(pad ? BackPadPref : BackKeysPref, 0);

    /// <summary>The way back is learned for that device: its line no longer comes.</summary>
    public static bool BackTaught(bool pad) => BackRaisesDone(pad) >= BackRaises;

    /// <summary>The host's raise lines: the phone came up on a key's or a button's own press (TOGGLE) or hold (HOLD); never a
    /// finger, a close-up's PHONE chip or the take's raise. No Save: that waits, as the flags' does.</summary>
    public static void RaisedByOwnInput(bool pad)
    {
        var n = BackRaisesDone(pad);
        if (n >= BackRaises) return;
        PlayerPrefs.SetInt(pad ? BackPadPref : BackKeysPref, n + 1);
        savePending = true;
    }

    // PHONE HINTS' write: OFF counts both devices learned, ON counts them from 0.
    static void SetBackTaught(bool learned)
    {
        PlayerPrefs.SetInt(BackKeysPref, learned ? BackRaises : 0);
        PlayerPrefs.SetInt(BackPadPref, learned ? BackRaises : 0);
    }
    /// <summary>Learned with the keyboard (and its mouse): bit 1 &lt;&lt; (int)Hint set.</summary>
    public const string KeysPref = "FrontRooms.Touch.Taught.PhoneKeys";
    /// <summary>Learned with a pad; the POINTER bit is written by OFF and never read.</summary>
    public const string PadPref = "FrontRooms.Touch.Taught.PhonePad";
    /// <summary>"STAND STILL TO READ" answers OPEN's key, so it retires OPEN (open point for 交互设计; INPUT §9.4).</summary>
    internal const bool RefusalCountsAsOpen = true;

    const int AllBits = (1 << Count) - 1;
    // The keyboard's hints on iOS: the bridge (FrontRoomsHardwareKeyboard) carries no [ ] PageUp PageDown and the Input System
    // has no Mouse there (INPUT §9.2), so only these six have a key.
    const int IosKeyBits = (1 << (int)Hint.Phone) | (1 << (int)Hint.Screens) | (1 << (int)Hint.Stamp) | (1 << (int)Hint.Place)
        | (1 << (int)Hint.Open) | (1 << (int)Hint.Back);

    static bool savePending;
    // Seconds each hint has been on screen, per device, this launch (as X2's PreviewShownFor: not saved).
    static readonly float[] shownKeys = new float[Count], shownPad = new float[Count];
    // This frame's uses (the phone's key lines, during FrontRoomsPhoneHost.Update), cleared at the top of that Update.
    static int usedKeys, usedPad;

    static int Bit(Hint h) => 1 << (int)h;

    // Read from PlayerPrefs on every call, as TaughtSlow and TaughtRun are: a test that deletes the keys sees it at once.
    static int Mask(bool pad) => PlayerPrefs.GetInt(pad ? PadPref : KeysPref, 0);

    /// <summary>Whether <paramref name="h"/> is learned for the keyboard (false) or a pad (true).</summary>
    public static bool Taught(Hint h, bool pad) => (Mask(pad) & Bit(h)) != 0;

    /// <summary>Straight to PlayerPrefs, no Save (that waits for the next pause, the app's pause or the run's end). Giving a
    /// hint back also restarts its 60 s.</summary>
    public static void SetTaught(Hint h, bool pad, bool learned)
    {
        if (!learned) (pad ? shownPad : shownKeys)[(int)h] = 0f;
        var m = Mask(pad);
        var n = learned ? m | Bit(h) : m & ~Bit(h);
        if (n == m) return;
        PlayerPrefs.SetInt(pad ? PadPref : KeysPref, n);
        savePending = true;
    }

    /// <summary>PHONE HINTS' read (08:59, IA §8.2): ON while a hint the input in hand can show is not learned; with touch in
    /// hand, while any keyboard or pad hint is not, or one of A78's first-time touch cues (GESTURE_SPEC 16 L7: the edge mark and
    /// PUT AWAY, learned as X2's words are, FrontRoomsTouchControls.PhoneCuesOn).</summary>
    public static bool PhoneHintsOn
    {
        get
        {
            var touch = FrontRoomsHandheld.Active && FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Touch;
            if (touch) return Unlearned(false) != 0 || Unlearned(true) != 0 || FrontRoomsTouchControls.PhoneCuesOn;
            return Unlearned(FrontRoomsInput.PadInUse) != 0;
        }
    }

    /// <summary>PHONE HINTS' write: OFF (<paramref name="learned"/> true) retires every keyboard and pad hint and A78's two touch
    /// cues (L7, through the touch layer, which also restarts their counts), ON gives them all back. TR17 (2026-12-17): the map's
    /// legend too (FrontRoomsPhoneLegend: OFF retires it, ON gives it back with its whole time; the read is unchanged). TW6
    /// (2026-12-19): the warn bar's remedy line too (FrontRoomsPhone.RemedyPref; the read is unchanged). A menu action, so it
    /// saves at once.</summary>
    public static void SetPhoneHintsTaught(bool learned)
    {
        for (var i = 0; i < Count; i++)
        {
            SetTaught((Hint)i, false, learned);
            SetTaught((Hint)i, true, learned);
        }
        FrontRoomsTouchControls.SetPhoneCuesTaught(learned);
        SetBackTaught(learned);   // TW3: the way back's line
        FrontRoomsPhoneLegend.SetTaught(learned);
        FrontRoomsPhone.SetRemedyTaught(learned);
        savePending = true;
        SaveIfPending();
    }

    /// <summary>Writes the learned flags if any changed since the last write (a pause, the app's pause, the run's end).</summary>
    public static void SaveIfPending()
    {
        if (!savePending) return;
        savePending = false;
        PlayerPrefs.Save();
    }

    /// <summary>The hint's key did something here (08:52: "the first time its key does something, shown or not"): learned for
    /// that device at once, and a shown line shows its press and goes. Called only at the phone's own key lines, after their
    /// own check that the key acted (FrontRoomsPhoneView.TickInput, TickPointer; FrontRoomsPhoneHost.RaiseInput).</summary>
    public static void Used(Hint h, bool pad)
    {
        if (pad) usedPad |= Bit(h);
        else usedKeys |= Bit(h);
        if (!Taught(h, pad)) SetTaught(h, pad, true);
    }

    /// <summary>The host, at the top of each Update: this frame's uses start empty.</summary>
    internal static void ClearUsed() { usedKeys = usedPad = 0; }

    static int Unlearned(bool pad) => Showable(pad) & ~Mask(pad);

    // The hints this platform and these bindings can ever show for a device, as StickHintsOn counts only what can show: a
    // hint that never shows would hold the row ON for good.
    static int Showable(bool pad)
    {
        var m = AllBits;
        if (pad) m &= ~Bit(Hint.Pointer);
        else if (Application.platform == RuntimePlatform.IPhonePlayer) m &= IosKeyBits;
        // A pad's two page keys, LB and RB, stand apart in the phone's list of keys: one of them is enough (RB alone wraps round).
        if (!(pad ? AnyShortcut(FrontRoomsPhoneView.PadPage, 1) || AnyShortcut(FrontRoomsPhoneView.PadPagePrev, 1) : AnyShortcut(FrontRoomsPhoneView.KeyPage1, 3)))
            m &= ~Bit(Hint.Screens);
        if (!AnyShortcut(pad ? FrontRoomsPhoneView.PadFloorDown : FrontRoomsPhoneView.KeyFloorDown, 2)) m &= ~Bit(Hint.Floor);
        if (!AnyShortcut(pad ? FrontRoomsPhoneView.PadCycle : FrontRoomsPhoneView.KeyCycle, 1)) m &= ~Bit(Hint.Stamp);
        return m;
    }

    static bool AnyShortcut(int first, int n)
    {
        for (var i = 0; i < n; i++) if (!string.IsNullOrEmpty(FrontRoomsPhoneView.ShortcutPathOf(first + i))) return true;
        return false;
    }

    // =================================================================== the run's lines

    /// <summary>Under the HUD canvas (0), the phone (50), settings (100) and the touch layer (490).</summary>
    public const int SortingOrder = -1;

    // Timing (FINAL_DESIGN §6.3), on FrontRoomsInspect.Dt: unscaled (the reader stops time), or a harness's capture step.
    const float Wait = .3f;               // 08:52 "0.3 s after"; the game's hint wait (FrontRooms3DGame.Phone PhoneChipQuietSeconds)
    const float PressHold = .12f;         // FrontRoomsPromptBar.PressHold: a press shows at least this long
    const float UsedOut = .10f;           // FrontRoomsTouchControlsView.SlotOut
    const float DimAlpha = .4f;           // FrontRoomsPromptBar.DimAlpha: its key does nothing here now

    // Placement (FINAL_DESIGN §2), canvas units: u on desktop, pt on a handheld, times the chip scale c where it says so.
    const float Band = 24f;               // the bar's band
    const float Pitch = 36f;              // band + the USE line's ChipVerbGap 12 (x c x s)
    const float BodyGap = 12f;            // FrontRooms3DGame.Phone CaptionPhoneGap; 4 from the ladder's step 1
    const float BodyGapMin = 4f;
    const float FlashGap = 12f;           // desktop: over the flash slot's box
    const float DesktopMargin = 72f, HandheldMargin = 16f;
    // Desktop: what stands under the crosshair while the phone is up, its stamina dashes (FrontRooms3DGame.BuildHud: five 24 x 6 u
    // segments centred 92 u under the view's middle, shown whenever stamina is below full, the phone up or not; the prompt at -45 u
    // and the hold bar at -68 u stay empty while it is up, PhoneAim), their bottom 95 u under the middle, and 4 u kept under them;
    // the tallest column there, three lines, none wrapped (Pitch x 3 less the gap over the top one; chip 1 on a desktop)
    const float UnderCrosshair = 95f, CrosshairGap = 4f;
    const float ColumnTallest = 3f * Pitch - (Pitch - Band);
    const float ScaleFloor = .9f, ScaleStep = .005f;

    enum Phase { Empty, In, On, Pressed, Out }
    enum Kind { None, Keys, Pad }
    enum Sheet { Map, Notes, Documents, Reader }

    static readonly Hint[] MapOrder = { Hint.Phone, Hint.Screens, Hint.Floor, Hint.Zoom, Hint.Stamp, Hint.Place, Hint.Pointer };
    static readonly Hint[] ListOrder = { Hint.Phone, Hint.Screens, Hint.Open, Hint.List };
    static readonly Hint[] ReaderOrder = { Hint.Back, Hint.Page };

    const string DpadUp = "<Gamepad>/dpad/up", DpadDown = "<Gamepad>/dpad/down";
    const string PageUpPath = "<Keyboard>/pageUp", PageDownPath = "<Keyboard>/pageDown";

    sealed class Slot
    {
        public RectTransform Rect;
        public CanvasGroup Group;
        public FrontRoomsPromptBar Bar;
        public float BarScale = -1f;
        public readonly FrontRoomsPromptBar.Prompt[] Prompt = new FrontRoomsPromptBar.Prompt[1];
        public Text Verb, Head, Dot, Tail;
        public Outline VerbLine, HeadLine, TailLine;
        public Hint Hint;
        public Phase Phase;
        public float Alpha, PressedAt, OutSeconds;
        public bool Words, Wrapped, Dimmed;
        public string HeadWords, DotWords, TailWords;
        public float LineW, WrapW, BarW, LaidBarW = -1f;
        // The first-take guide's beat A on the PHONE line (FrontRoomsPhoneGuide; design 17.4-17.6 and 17.12): three right
        // chevrons after PUT AWAY in a clip that ends at the shell's edge, so their run goes under the phone. TrioX: the clip's left
        // in the slot; Trio: laid out with the line (its room counted in LineW).
        public RectTransform TrioClip;
        public readonly RectTransform[] TrioNodes = new RectTransform[3];
        public readonly Image[] TrioArms = new Image[6];
        public bool Trio;
        public float TrioX, TrioSize = 1f;
    }

    /// <summary>The trio's gap after the verb and its span at rest (1.25 x A78's chevron at Bayon 17; times verb size / 17).</summary>
    const float TrioGap = 12f;
    static float TrioSpan(float size) => 2f * FrontRoomsPhoneGuide.PitchRest * size / FrontRoomsPhoneGuide.Size + 2f * FrontRoomsPhoneGuide.HalfWidth * size / FrontRoomsPhoneGuide.Size;
    readonly FrontRoomsPhoneGuide.Mark[] guideMarks = new FrontRoomsPhoneGuide.Mark[3];

    readonly Slot[] slots = new Slot[3];
    readonly List<int> floors = new List<int>();
    readonly string[][] keyPaths = new string[Count][], padPaths = new string[Count][];
    readonly Hint[] setHints = new Hint[3];
    Canvas canvas;
    Font bayon, plex, labelFace, dotFace;
    FrontRoomsLanguage.Language faceLanguage;

    float clock;
    bool wasUp, gated = true, screenEvent, readerEvent;
    bool haveSet, waiting, fromHeld;
    float waitLeft;
    int setCount;
    Kind setKind;
    Sheet setSheet;

    // Placement as last laid, and what it was laid for.
    bool layoutDirty = true;
    bool handheld;
    float k = 1f, chip = 1f, scale = 1f;
    int laidW, laidH;
    Rect laidBody, laidGlass, laidSafe;
    FrontRoomsLanguage.Language laidLanguage;
    Kind laidKind;
    bool laidGuide;

    void Awake()
    {
        bayon = Resources.Load<Font>("Fonts/Bayon-Regular");
        plex = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        var go = new GameObject("Phone key hints", typeof(RectTransform));
        go.transform.SetParent(transform, false);
        canvas = go.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = SortingOrder;
        canvas.pixelPerfect = true;
        canvas.enabled = false;
        for (var i = 0; i < slots.Length; i++) slots[i] = NewSlot(i, (RectTransform)go.transform);
        back = NewSlot(3, (RectTransform)go.transform);   // TW3: the way back's line
        back.Hint = Hint.Phone;
        FrontRoomsPhone.ScreenChanged -= OnScreenChanged;
        FrontRoomsPhone.ScreenChanged += OnScreenChanged;
        FrontRoomsPhone.ReaderChanged -= OnReaderChanged;
        FrontRoomsPhone.ReaderChanged += OnReaderChanged;
    }

    void OnDestroy()
    {
        FrontRoomsPhone.ScreenChanged -= OnScreenChanged;
        FrontRoomsPhone.ReaderChanged -= OnReaderChanged;
        SaveIfPending();
        if (canvas != null) Destroy(canvas.gameObject);
        canvas = null;
    }

    void OnScreenChanged(FrontRoomsPhonePage page) { screenEvent = true; }

    void OnReaderChanged(bool open) { readerEvent = true; }

    // =================================================================== per frame (FINAL_DESIGN §6.5)

    void LateUpdate()
    {
        if (canvas == null) return;
        var dt = FrontRoomsInspect.Dt;
        clock += dt;
        var view = FrontRoomsPhoneView.RunView;
        var pad = FrontRoomsInput.PadInUse;
        var keys = !pad && (!FrontRoomsHandheld.Active || FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Keyboard);
        var kind = pad ? Kind.Pad : keys ? Kind.Keys : Kind.None;
        var up = FrontRoomsPhone.Active && FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up;
        var trigger = (up && !wasUp) || screenEvent || readerEvent;
        wasUp = up;
        screenEvent = readerEvent = false;
        var sheet = SheetNow();
        // TW3: the way back's line while the phone is down, on the same canvas (never with the column: that needs it up)
        var backOn = TickBack(dt, kind, view);

        // The gate (08:52 "only while the phone is raised, alive and the run live"): Up excludes Docked; Live folds pause, a
        // close-up, caught and key capture; the run's view is never the settings preview.
        var open = up && FrontRoomsPhone.Live && !FrontRoomsPhone.Dead && kind != Kind.None && view != null
            && FrontRoomsTouchControls.PhoneGlassPx().width > 0f && FrontRoomsTouchControls.PhoneBodyPx().width > 0f;
        if (!open)
        {
            if (!gated) HideAll();
            gated = true;
            if (trigger) haveSet = false;          // a new raise or screen while gated: a fresh set when the gate lifts
            canvas.enabled = backOn;
            return;
        }

        // This frame's uses (set during the host's Update, before this LateUpdate), on the lines as they stand, before any
        // trigger below: a screen-changing key (SCREENS, OPEN, BACK) keeps its pressed line .12 s while the others go (§6.3).
        if (!gated)
        {
            var used = setKind == Kind.Pad ? usedPad : usedKeys;
            if (used != 0)
                for (var i = 0; i < setCount; i++)
                {
                    var s = slots[i];
                    if ((s.Phase != Phase.In && s.Phase != Phase.On) || (used & Bit(s.Hint)) == 0) continue;
                    if (s.Words) Leave(s, FadeOutUsed);
                    else { s.Phase = Phase.Pressed; s.PressedAt = clock; }
                }
        }

        var fresh = trigger || !haveSet || kind != setKind || sheet != setSheet;
        var started = false;                        // a wait starts this frame (StartFresh or StartHeld)
        if (gated)
        {
            gated = false;
            if (fresh) StartFresh(kind, sheet, false);
            else StartHeld();                       // HintWaits: the same set, its places and clocks, after the wait
            started = true;
        }
        else if (fresh) { StartFresh(kind, sheet, trigger && kind == setKind); started = true; }
        var padSet = setKind == Kind.Pad;

        if (waiting)
        {
            // The .3 s counts from the frame it starts: that frame's dt passed before the trigger, so it is not taken off,
            // and a set shows .3 s after the raise or screen change at any frame rate.
            if (!started) waitLeft -= dt;
            if (waitLeft <= 0f && !AnyLeaving())
            {
                waiting = false;
                Choose(view, padSet);
            }
        }

        // Words, metrics and the bars' widths: lay out again only when one moved.
        if (setCount > 0 && NeedsLayout()) Layout();

        var any = false;
        for (var i = 0; i < slots.Length; i++)
        {
            var s = slots[i];
            if (s.Phase == Phase.Empty) { SetAlpha(s, 0f); continue; }
            if (s.Phase == Phase.In || s.Phase == Phase.On)
            {
                if (!HasKey(s.Hint, padSet)) { Leave(s, FadeOutRetire); }
                else
                {
                    s.Dimmed = !DoesSomething(s.Hint, view, padSet);
                    if (!s.Dimmed)
                    {
                        var shown = padSet ? shownPad : shownKeys;
                        shown[(int)s.Hint] += dt;
                        if (shown[(int)s.Hint] >= RetireAfter)
                        {
                            SetTaught(s.Hint, padSet, true);
                            Leave(s, FadeOutRetire);
                        }
                    }
                }
            }
            switch (s.Phase)
            {
                case Phase.In:
                    s.Alpha += dt / FadeIn;
                    if (s.Alpha >= 1f) { s.Alpha = 1f; s.Phase = Phase.On; }
                    break;
                case Phase.Pressed:
                    if (clock - s.PressedAt >= PressHold) Leave(s, FadeOutUsed);
                    break;
                case Phase.Out:
                    s.Alpha -= dt / Mathf.Max(.01f, s.OutSeconds);
                    if (s.Alpha <= 0f) { s.Alpha = 0f; s.Phase = Phase.Empty; }
                    break;
            }
            if (s.Phase == Phase.Empty) { SetAlpha(s, 0f); continue; }
            if (!s.Words && s.Bar != null)
            {
                s.Bar.Set(s.Prompt);
                s.Bar.Tick();
                if (!Mathf.Approximately(s.Bar.Width, s.LaidBarW)) layoutDirty = true;
            }
            SetAlpha(s, s.Alpha * (s.Dimmed ? DimAlpha : 1f));
            if (s.Trio) TickTrio(s, padSet);
            any = true;
        }
        canvas.enabled = any || backOn;
    }

#if UNITY_EDITOR
    /// <summary>Editor tools only (a clone-only film harness): the view's size in px when batch mode's 640 x 480 Screen is not the
    /// film's; the phone's rects come through FrontRoomsTouchControls' own tool hooks. Null in the game.</summary>
    public static Func<Vector2> ToolViewPx;
#endif

    /// <summary>The view in px: the Screen (a tool's own in the Editor).</summary>
    static Vector2 ViewPx()
    {
#if UNITY_EDITOR
        if (ToolViewPx != null) return ToolViewPx();
#endif
        return new Vector2(Screen.width, Screen.height);
    }

    // =================================================================== TW3: the way back on keys and pads

    // 教程设计's 12-19 plan section 3d P3 (TR18, RT8), drawn as 游戏视觉's first-take guide design 17.4-17.6 asks for keys and pads:
    // while the phone is down (Away: not raised, not docked), the edge mark's twin, the phone's chip and PHONE (HOLD before them in
    // HOLD), right-aligned BackMargin from the view's right edge (on a handheld, the bleed safe area's edge less HandheldMargin), its
    // band on the raised glass's middle height (design 17.5), in N30's chip, face and keyline. It comes BackAfter after the phone is
    // down (the put-away's 0.10 s dark and 0.30 s aside, design 17.3), fading in as N30's lines do; a raise takes it out as a press
    // does (0.10 s), pause, a close-up, caught or the run's end at once. While the first-take guide's beat B runs (once, after the
    // take's first put-away), its trio comes in from behind the frame's right edge to rest at the line's end, PoseB's motion with
    // no accent (design 17.6, keys and pads). Learned per device after BackRaises raises by that device's own input. Never in touch
    // mode, never on the glass, never in the settings preview; it shows only the input, nothing of the Relay (rule 11).

    const float BackMargin = 24f, BackAfter = .40f;
    Slot back;
    bool backGate, backLeaving, backDirty = true, backHold;
    float backWait, backAlpha, backClipW;
    Kind backKind;
    int backW, backH;
    Rect backGlass;
    FrontRoomsLanguage.Language backLanguage;
    readonly FrontRoomsPhoneGuide.Mark[] backMarks = new FrontRoomsPhoneGuide.Mark[3];

    /// <summary>TW3 (tools and tests): the way back's line stands this frame, and its place in the canvas's units.</summary>
    public bool BackShown => back != null && backAlpha > 0f;
    public Vector2 BackPlace => back != null ? back.Rect.anchoredPosition : Vector2.zero;

    // The way back's line this frame: true while it draws.
    bool TickBack(float dt, Kind kind, FrontRoomsPhoneView view)
    {
        if (back == null) return false;
        var pad = kind == Kind.Pad;
        var glass = FrontRoomsTouchControls.PhoneGlassPx();
        var gate = kind != Kind.None && FrontRoomsPhone.Active && FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Away
            && FrontRoomsPhone.Live && !FrontRoomsPhone.Dead && view != null && glass.width > 0f && !BackTaught(pad);
        if (!gate)
        {
            // a raise takes the line out as a press does; anything else at once
            if (backGate) backLeaving = backAlpha > 0f && FrontRoomsPhone.Raised;
            backGate = false;
            backAlpha = backLeaving ? Mathf.Max(0f, backAlpha - dt / Mathf.Max(.01f, FadeOutUsed)) : 0f;
            if (backAlpha <= 0f) backLeaving = false;
            SetAlpha(back, backAlpha);
            if (back.TrioClip != null && backAlpha <= 0f && back.TrioClip.gameObject.activeSelf) back.TrioClip.gameObject.SetActive(false);
            return backAlpha > 0f;
        }
        if (!backGate)
        {
            backGate = true;
            backLeaving = false;
            backWait = BackAfter;
            backAlpha = 0f;
            backDirty = true;
        }
        if (backWait > 0f)
        {
            backWait -= dt;
            SetAlpha(back, 0f);
            return false;
        }
        var hold = FrontRoomsSettings.PhoneHoldToRaise;
        var view2 = ViewPx();
        if (backDirty || kind != backKind || hold != backHold || FrontRoomsLanguage.Current != backLanguage || glass != backGlass
            || (int)view2.x != backW || (int)view2.y != backH || (FrontRoomsHandheld.Active && HandheldSafe() != laidSafe))
            LayoutBack(kind, hold, glass);
        back.Bar.Set(back.Prompt);
        back.Bar.Tick();
        if (!Mathf.Approximately(back.Bar.Width, back.LaidBarW)) LayoutBack(kind, hold, glass);
        backAlpha = Mathf.Min(1f, backAlpha + dt / FadeIn);
        SetAlpha(back, backAlpha);
        TickBackTrio(pad, hold);
        return true;
    }

    void LayoutBack(Kind kind, bool hold, Rect glassPx)
    {
        backDirty = false;
        backKind = kind;
        backHold = hold;
        backLanguage = FrontRoomsLanguage.Current;
        backGlass = glassPx;
        var view = ViewPx();
        backW = (int)view.x;
        backH = (int)view.y;
        // the column's own scale rules (Layout): the HUD canvas's units, the chip, the face; the column lays out again at its next set
        handheld = FrontRoomsHandheld.Active;
        laidSafe = handheld ? HandheldSafe() : new Rect(0f, 0f, view.x, view.y);
        chip = handheld ? FrontRoomsKeyHud.ChipScaleHandheld : 1f;
        k = handheld ? FrontRoomsHandheld.PointScale : Mathf.Sqrt(view.x / 1920f * (view.y / 1080f));
        if (!(k > .01f)) k = 1f;
        scale = 1f;
        canvas.scaleFactor = k;
        canvas.enabled = true;    // a Graphic measures at its canvas's scale only while that canvas is enabled
        layoutDirty = true;
        EnsureFaces();
        var lang = FrontRoomsLanguage.Current;
        var verbSize = Mathf.Max(1, Mathf.RoundToInt((handheld ? 17 : 20) * lang.LabelScale));
        var keyline = FrontRoomsHudStyle.PromptKeyline(handheld);
        var sl = back;
        sl.Words = false;
        sl.Verb.enabled = true;
        sl.Head.enabled = hold;
        sl.Dot.enabled = false;
        sl.Tail.enabled = false;
        // literals inside T, so the language tables' check finds them
        var verb = FrontRoomsLanguage.T("PHONE");
        if (sl.Verb.text != verb) sl.Verb.text = verb;
        var holdWord = FrontRoomsLanguage.T("HOLD");
        if (sl.Head.text != holdWord) sl.Head.text = holdWord;
        Dress(sl.Verb, labelFace, verbSize, sl.VerbLine, keyline);
        Dress(sl.Head, labelFace, verbSize, sl.HeadLine, keyline);
        sl.Prompt[0] = FrontRoomsPromptBar.Prompt.Paths(Paths(Hint.Phone, false), Paths(Hint.Phone, true), null);
        EnsureBar(sl, chip);
        sl.Bar.PixelDensity = k;
        sl.Bar.Root.gameObject.SetActive(true);
        sl.Bar.Set(sl.Prompt);
        sl.Bar.Tick();
        sl.BarW = sl.LaidBarW = sl.Bar.Width;
        var gap = FrontRoomsKeyHud.ChipVerbGap * chip;
        var holdW = hold ? Width(sl.Head, sl.Head.text) + gap : 0f;
        var verbW = Width(sl.Verb, sl.Verb.text);
        sl.TrioSize = FrontRoomsPhoneGuide.Size * verbSize / 17f;
        var lineW = holdW + sl.BarW + gap + verbW + TrioGap + TrioSpan(sl.TrioSize);
        var right = handheld ? laidSafe.xMax / k - HandheldMargin : view.x / k - BackMargin;
        var band = Band * chip;
        var x0 = Snap(right - lineW);
        sl.Rect.anchoredPosition = new Vector2(x0, Snap(glassPx.center.y / k - band * .5f));
        var mid = band * .5f;
        if (hold) Place(sl.Head, 0f, Snap(mid - InkMiddle(sl.Head)));
        sl.Bar.Root.anchoredPosition = new Vector2(Snap(holdW), mid);
        var verbX = Snap(holdW + sl.BarW + gap);
        Place(sl.Verb, verbX, Snap(mid - InkMiddle(sl.Verb)));
        // the trio's clip: from its rest at the line's end to the view's right edge, so it comes in from behind the frame
        EnsureTrio(sl);
        for (var j = 0; j < 3; j++) sl.TrioNodes[j].localScale = new Vector3(-sl.TrioSize, sl.TrioSize, 1f);   // beat B's point in
        sl.TrioX = Snap(verbX + verbW + TrioGap);
        backClipW = Mathf.Max(TrioSpan(sl.TrioSize), view.x / k - (x0 + sl.TrioX));
        sl.TrioClip.anchoredPosition = new Vector2(sl.TrioX, mid);
        sl.TrioClip.sizeDelta = new Vector2(backClipW, band + 8f);
        sl.TrioClip.gameObject.SetActive(false);
    }

    // Beat B's trio on the way back's line (design 17.6, keys and pads): PoseB's track measured from the view's right edge, born
    // behind it and at rest at the line's end (the lead the furthest in), in the guide's points times the line's chevron size.
    void TickBackTrio(bool pad, bool hold)
    {
        var sl = back;
        FrontRoomsPhoneGuide.Tick(hold);
        var on = FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.BringBack && !FrontRoomsPhoneGuide.Halted
            && FrontRoomsPhoneGuide.Clock >= 0f;
        if (sl.TrioClip.gameObject.activeSelf != on) sl.TrioClip.gameObject.SetActive(on);
        if (!on) return;
        FrontRoomsPhoneGuide.Draws(pad ? 2 : 1);
        var unit = sl.TrioSize / FrontRoomsPhoneGuide.Size;
        var restX = FrontRoomsPhoneGuide.HalfWidth + 1f;
        var end = FrontRoomsPhoneGuide.HalfWidth - backClipW / unit;
        float restAlpha;
        bool wordOn;
        FrontRoomsPhoneGuide.PoseB(FrontRoomsPhoneGuide.Clock, hold, FrontRoomsHandheld.ReduceMotion, true, restX, restX - end, backMarks,
            out restAlpha, out wordOn);
        for (var j = 0; j < 3; j++)
        {
            var m = backMarks[j];
            sl.TrioNodes[j].anchoredPosition = new Vector2(backClipW + m.X * unit, 0f);
            var c = FrontRoomsHudStyle.TextPaper;
            c.a *= m.Alpha;
            sl.TrioArms[j * 2].color = sl.TrioArms[j * 2 + 1].color = c;
        }
    }

    // =================================================================== the first-take guide's beat A (FrontRoomsPhoneGuide)

    /// <summary>The guide's beat A teaches this device now: dealt by the take, not halted, PHONE not yet learned on it.</summary>
    static bool GuideTeaches(bool pad) =>
        FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.PutAway && !FrontRoomsPhoneGuide.Halted && !Taught(Hint.Phone, pad);

    // The trio's run on the PHONE line (design 17.6, keys and pads): as on touch, its left clip at its rest pose and its right clip
    // at the shell's edge, so it goes under the phone and does not come out; no accent (on a desktop the accent is the chip's
    // press), no nudge; a pressed or leaving line takes its trio with it (the slot's alpha).
    void TickTrio(Slot sl, bool pad)
    {
        FrontRoomsPhoneGuide.Tick(FrontRoomsSettings.PhoneHoldToRaise);
        var on = GuideTeaches(pad) && FrontRoomsPhoneGuide.Clock >= 0f;
        if (sl.TrioClip.gameObject.activeSelf != on) sl.TrioClip.gameObject.SetActive(on);
        if (!on) return;
        FrontRoomsPhoneGuide.Draws(pad ? 2 : 1);
        var shell = FrontRoomsTouchControls.PhoneShellPx();
        if (shell.width <= 0f) shell = FrontRoomsTouchControls.PhoneBodyPx();
        var edge = shell.xMin / k - sl.Rect.anchoredPosition.x - sl.TrioX;
        var unit = sl.TrioSize / FrontRoomsPhoneGuide.Size;
        var width = Mathf.Max(TrioSpan(sl.TrioSize), edge);
        sl.TrioClip.sizeDelta = new Vector2(width, Band * chip * scale + 8f);
        // The track in the clip, in the chevron's own units (the guide's numbers are for 1 pt = 1 u at 1.25 x): the shell's edge is
        // the panel's left edge; nothing comes out on the right.
        var track = new FrontRoomsPhoneGuide.TrackA { TrioLeft = 0f, PanelLeft = width / unit, PanelRight = width / unit + 1000f, ScreenRight = width / unit + 1000f };
        FrontRoomsPhoneGuide.PoseA(FrontRoomsPhoneGuide.Clock, track, FrontRoomsHandheld.ReduceMotion, true, out _, out _, guideMarks);
        for (var j = 0; j < 3; j++)
        {
            var m = guideMarks[j];
            sl.TrioNodes[j].anchoredPosition = new Vector2(m.X * unit, 0f);
            var c = FrontRoomsHudStyle.TextPaper;
            c.a *= m.Behind ? 0f : m.Alpha;
            sl.TrioArms[j * 2].color = sl.TrioArms[j * 2 + 1].color = c;
        }
    }

    // The trio's clip and its three right chevrons in a slot, made once: A78's arms (2 pt round strokes at 50 degrees, keylined)
    // at the line's size.
    void EnsureTrio(Slot sl)
    {
        if (sl.TrioClip == null)
        {
            var go = new GameObject("Guide trio", typeof(RectTransform));
            sl.TrioClip = (RectTransform)go.transform;
            sl.TrioClip.SetParent(sl.Rect, false);
            sl.TrioClip.anchorMin = sl.TrioClip.anchorMax = Vector2.zero;
            sl.TrioClip.pivot = new Vector2(0f, .5f);
            go.AddComponent<RectMask2D>();
            var stroke = FrontRoomsTouchSprites.Stroke(2f, true);
            var quad = FrontRoomsTouchSprites.StrokeQuad(stroke, ChevronArm + 2f);
            for (var j = 0; j < 3; j++)
            {
                var node = new GameObject("chevron", typeof(RectTransform)).GetComponent<RectTransform>();
                node.SetParent(sl.TrioClip, false);
                node.anchorMin = node.anchorMax = new Vector2(0f, .5f);
                node.sizeDelta = Vector2.zero;
                for (var i = 0; i < 2; i++)
                {
                    var arm = new GameObject("arm", typeof(RectTransform)).AddComponent<Image>();
                    arm.rectTransform.SetParent(node, false);
                    arm.sprite = stroke;
                    arm.type = Image.Type.Sliced;
                    arm.raycastTarget = false;
                    arm.rectTransform.sizeDelta = quad;
                    arm.rectTransform.anchoredPosition = new Vector2(0f, i == 0 ? 2.5f : -2.5f);
                    arm.rectTransform.localEulerAngles = new Vector3(0f, 0f, i == 0 ? -ChevronTurn : ChevronTurn);
                    var line = arm.gameObject.AddComponent<Outline>();
                    var ink = FrontRoomsHudStyle.KeylineColor;
                    line.effectColor = new Color(ink.r, ink.g, ink.b, FrontRoomsHudStyle.OutlineTapAlpha);
                    line.useGraphicAlpha = true;
                    sl.TrioArms[j * 2 + i] = arm;
                }
                sl.TrioNodes[j] = node;
            }
        }
        var size = sl.TrioSize;
        for (var j = 0; j < 3; j++)
        {
            sl.TrioNodes[j].localScale = Vector3.one * size;
            for (var i = 0; i < 2; i++)
            {
                var line = sl.TrioArms[j * 2 + i].GetComponent<Outline>();
                var d = FrontRoomsHudStyle.PromptKeyline(handheld) / size;
                line.effectDistance = new Vector2(d, -d);
            }
        }
    }

    /// <summary>A78's chevron: its arms 6.53 pt long at 50 degrees from the tip (FrontRoomsTouchControlsView's own).</summary>
    const float ChevronArm = 6.53f, ChevronTurn = 50f;

    static Sheet SheetNow()
    {
        if (FrontRoomsPhone.ReaderOpen) return Sheet.Reader;
        switch (FrontRoomsPhone.Showing)
        {
            case FrontRoomsPhonePage.Notes: return Sheet.Notes;
            case FrontRoomsPhonePage.Documents: return Sheet.Documents;
            default: return Sheet.Map;
        }
    }

    static float FadeIn => FrontRoomsSettings.ReduceFlashing ? FrontRoomsInspectCatalog.HintFadeCalm : FrontRoomsInspectCatalog.HintFadeIn;
    static float FadeOutUsed => FrontRoomsSettings.ReduceFlashing ? FrontRoomsInspectCatalog.HintFadeOut : UsedOut;
    static float FadeOutRetire => FrontRoomsSettings.ReduceFlashing ? FrontRoomsInspectCatalog.HintFadeCalm : FrontRoomsInspectCatalog.HintFadeOut;

    // A trigger: every line goes in this frame, except (a screen-changing key) a pressed one, which keeps its press .12 s
    // and fades; the next set comes after the wait.
    void StartFresh(Kind kind, Sheet sheet, bool keepPressed)
    {
        for (var i = 0; i < slots.Length; i++)
        {
            var s = slots[i];
            if (keepPressed && (s.Phase == Phase.Pressed || s.Phase == Phase.Out)) continue;
            s.Phase = Phase.Empty;
            s.Alpha = 0f;
        }
        haveSet = true;
        setKind = kind;
        setSheet = sheet;
        setCount = 0;
        waiting = true;
        waitLeft = Wait;
        fromHeld = false;
    }

    // The gate lifted on the same screen and device with no trigger: the held set comes back after the wait.
    void StartHeld()
    {
        waiting = true;
        waitLeft = Wait;
        fromHeld = setCount > 0;
    }

    void HideAll()
    {
        for (var i = 0; i < slots.Length; i++)
        {
            slots[i].Phase = Phase.Empty;
            slots[i].Alpha = 0f;
            SetAlpha(slots[i], 0f);
        }
        waiting = false;
    }

    bool AnyLeaving()
    {
        for (var i = 0; i < slots.Length; i++) if (slots[i].Phase == Phase.Pressed || slots[i].Phase == Phase.Out) return true;
        return false;
    }

    static void Leave(Slot s, float seconds)
    {
        s.Phase = Phase.Out;
        s.OutSeconds = seconds;
    }

    static void SetAlpha(Slot s, float a)
    {
        if (!Mathf.Approximately(s.Group.alpha, a)) s.Group.alpha = a;
    }

    // The set for this screen and device: the first three in 08:52's order that have a key, are not learned and do something
    // there now; or the held set again, less what was learned meanwhile (its slot stays empty, so no row moves).
    void Choose(FrontRoomsPhoneView view, bool pad)
    {
        if (!fromHeld)
        {
            var order = setSheet == Sheet.Reader ? ReaderOrder : setSheet == Sheet.Map ? MapOrder : ListOrder;
            setCount = 0;
            for (var i = 0; i < order.Length && setCount < slots.Length; i++)
            {
                var h = order[i];
                if (HasKey(h, pad) && !Taught(h, pad) && DoesSomething(h, view, pad)) setHints[setCount++] = h;
            }
        }
        fromHeld = false;
        for (var i = 0; i < slots.Length; i++)
        {
            var s = slots[i];
            if (i >= setCount) { s.Phase = Phase.Empty; s.Alpha = 0f; continue; }
            var h = setHints[i];
            s.Hint = h;
            s.Words = IsWords(h, pad);
            s.Dimmed = false;
            s.Prompt[0] = FrontRoomsPromptBar.Prompt.Paths(Paths(h, false), Paths(h, true), null);
            var learned = Taught(h, pad) || !HasKey(h, pad);
            s.Phase = learned ? Phase.Empty : Phase.In;
            s.Alpha = 0f;
        }
        layoutDirty = true;
        if (setCount > 0) Layout();
    }

    // =================================================================== which hints (FINAL_DESIGN §5)

    static bool IsWords(Hint h, bool pad) => !pad && (h == Hint.Zoom || h == Hint.List || h == Hint.Pointer);

    bool HasKey(Hint h, bool pad)
    {
        if (pad && h == Hint.Pointer) return false;
        if (!pad && Application.platform == RuntimePlatform.IPhonePlayer && (IosKeyBits & Bit(h)) == 0) return false;
        if (IsWords(h, pad)) return true;
        var p = Paths(h, pad);
        for (var i = 0; i < p.Length; i++) if (!string.IsNullOrEmpty(p[i])) return true;
        return false;
    }

    // 08:52 "the current screen's keys that do something there now" (INPUT §5); every test allocation-free.
    bool DoesSomething(Hint h, FrontRoomsPhoneView view, bool pad)
    {
        switch (h)
        {
            case Hint.Phone: return !FrontRoomsPhoneSettings.HoldToRaise || FrontRoomsPhone.RaisedByCall;
            case Hint.Screens: return !FrontRoomsPhone.ReaderOpen;
            case Hint.Floor:
                FrontRoomsPhone.Records.FloorsShown(floors);
                return floors.Count > 1;
            case Hint.Zoom: return view.MapDrawn && (pad || Mouse.current != null);
            case Hint.Stamp: return !FrontRoomsPhone.ReaderOpen && FrontRoomsPhone.Showing == FrontRoomsPhonePage.Map;
            case Hint.Place:
            {
                if (view.StampArmed < 0) return false;
                var records = FrontRoomsPhone.Records;
                var floor = view.MapFloorShown;
                var f = records.Floor(floor);
                return floor == records.CurrentFloor && f != null && f.HasCurrent;
            }
            case Hint.Pointer: return !pad && Mouse.current != null;
            case Hint.Open: return view.ItemCount > 0;
            case Hint.List: return view.ListOverflows;
            case Hint.Back: return FrontRoomsPhone.ReaderOpen;
            case Hint.Page: return view.ReaderMaxScroll > 0f;
        }
        return false;
    }

    // The keys each hint's glyphs show now, per device (08:52 "Each names the key that does it now"): kept, and a new array only
    // when a source path changes (PathOf, StepBackPath and the view's resolved shortcuts return the same string while nothing
    // changes), so the bar redraws on a rebind and a steady frame allocates nothing.
    string[] Paths(Hint h, bool pad)
    {
        string a = null, b = null, c = null;
        var n = 1;
        switch (h)
        {
            case Hint.Phone: a = FrontRoomsInput.PathOf(pad ? FrontRoomsInput.Bind.PadPhone : FrontRoomsInput.Bind.Phone); break;   // as bound (12-11)
            case Hint.Screens:
                // the one before, then the next, as the menus' LB RB; one the bindings left without a key draws nothing (2026-12-20)
                if (pad) { a = Shortcut(FrontRoomsPhoneView.PadPagePrev); b = Shortcut(FrontRoomsPhoneView.PadPage); n = 2; }
                else { a = Shortcut(FrontRoomsPhoneView.KeyPage1); b = Shortcut(FrontRoomsPhoneView.KeyPage2); c = Shortcut(FrontRoomsPhoneView.KeyPage3); n = 3; }
                break;
            case Hint.Floor:
                a = Shortcut(pad ? FrontRoomsPhoneView.PadFloorDown : FrontRoomsPhoneView.KeyFloorDown);
                b = Shortcut(pad ? FrontRoomsPhoneView.PadFloorUp : FrontRoomsPhoneView.KeyFloorUp);
                n = 2;
                break;
            case Hint.Zoom:
            case Hint.List:
                if (pad) { a = DpadUp; b = DpadDown; n = 2; }
                else n = 0;                          // the wheel: a words line
                break;
            case Hint.Stamp: a = Shortcut(pad ? FrontRoomsPhoneView.PadCycle : FrontRoomsPhoneView.KeyCycle); break;
            case Hint.Place:
            case Hint.Open: a = FrontRoomsInput.PathOf(pad ? FrontRoomsInput.Bind.PadUse : FrontRoomsInput.Bind.Use); break;
            case Hint.Pointer: n = 0; break;         // the right button: a words line; no pad
            case Hint.Back:
                if (pad) a = FrontRoomsInput.PathOf(FrontRoomsInput.Bind.PadBack);
                else { a = FrontRoomsInput.PathOf(FrontRoomsInput.Bind.Use); b = FrontRoomsInput.StepBackPath; n = 2; }
                break;
            case Hint.Page:
                if (pad) { a = DpadUp; b = DpadDown; }
                else { a = PageUpPath; b = PageDownPath; }
                n = 2;
                break;
        }
        var cache = pad ? padPaths : keyPaths;
        var old = cache[(int)h];
        if (old != null && old.Length == n && (n < 1 || (object)old[0] == a) && (n < 2 || (object)old[1] == b) && (n < 3 || (object)old[2] == c))
            return old;
        var fresh = new string[n];
        if (n > 0) fresh[0] = a;
        if (n > 1) fresh[1] = b;
        if (n > 2) fresh[2] = c;
        cache[(int)h] = fresh;
        return fresh;
    }

    static string Shortcut(int k) => FrontRoomsPhoneView.ShortcutPathOf(k);

    // =================================================================== the words (FINAL_DESIGN §4; literal keys for the checker)

    static string VerbOf(Hint h)
    {
        switch (h)
        {
            // While the phone is up (the only time N30 shows) the phone's key puts it away: PUT AWAY, L3's word on touch
            // (游戏视觉's design 17.8 ask (2), with the first-take guide's trio after it: FrontRoomsPhoneGuide).
            case Hint.Phone: return FrontRoomsLanguage.T("PUT AWAY");
            case Hint.Screens: return FrontRoomsLanguage.T("SCREENS");
            case Hint.Floor: return FrontRoomsLanguage.T("LEVEL");
            case Hint.Zoom: return FrontRoomsLanguage.T("ZOOM");
            case Hint.Stamp: return FrontRoomsLanguage.T("STAMP");
            case Hint.Place: return FrontRoomsLanguage.T("PLACE");
            case Hint.Open: return AfterValue(FrontRoomsLanguage.T("{0}  OPEN"));
            case Hint.List: return AfterValue(FrontRoomsLanguage.T("{0}  CHOOSE"));
            case Hint.Back: return FrontRoomsLanguage.T("BACK");
            case Hint.Page: return FrontRoomsLanguage.T("PAGE");
            default: return string.Empty;
        }
    }

    // The mouse in words (B's lines; the contract's "the mouse wheel has no glyph"), cut at the dot as KeyHud's line 1.
    static string WordsOf(Hint h)
    {
        switch (h)
        {
            case Hint.Zoom: return FrontRoomsLanguage.T("SCROLL  ·  ZOOM");
            case Hint.List: return FrontRoomsLanguage.T("SCROLL  ·  CHOOSE");
            case Hint.Pointer: return FrontRoomsLanguage.T("HOLD RIGHT CLICK  ·  POINTER");
            default: return string.Empty;
        }
    }

    // A "{0}  OPEN" row's verb: the words after {0} (every table today), or before it if a row puts {0} last.
    static string AfterValue(string row)
    {
        var at = row.IndexOf("{0}", StringComparison.Ordinal);
        if (at < 0) return row.Trim();
        var after = row.Substring(at + 3).Trim();
        return after.Length > 0 ? after : row.Substring(0, at).Trim();
    }

    // =================================================================== placement (FINAL_DESIGN §2)

    bool NeedsLayout()
    {
        if (layoutDirty) return true;
        var view = ViewPx();
        if ((int)view.x != laidW || (int)view.y != laidH || FrontRoomsLanguage.Current != laidLanguage || setKind != laidKind) return true;
        if (FrontRoomsTouchControls.PhoneBodyPx() != laidBody || FrontRoomsTouchControls.PhoneGlassPx() != laidGlass) return true;
        // The guide's trio comes and goes with beat A: the PHONE line makes room for it, or gives it back.
        if (GuideTeaches(setKind == Kind.Pad) != laidGuide) return true;
        // A78 (B10): keyed on the bleed safe area, where the column now stands
        if (FrontRoomsHandheld.Active && HandheldSafe() != laidSafe) return true;
        return false;
    }

    // A78 (BUILD_BRIEF B10; HP section 5): a handheld's bleed safe area (iOS's, less a camera band iOS folded in), as the glass
    // and the touch layout keep to it; in iOS's own area the settled Duo outer's 84 pt left band left the inner side 64 pt.
    static Rect HandheldSafe()
    {
        var area = FrontRoomsHandheld.BleedSafeAreaPixels;
        return area.width > 0f && area.height > 0f ? area : FrontRoomsHandheld.SafeAreaPixels;
    }

    /// <summary>
    /// A78 (BUILD_BRIEF 2.6, build_now B10; HP section 5): where the column stands, by view, in the HUD canvas's units (points on a
    /// handheld). PlaceColumn, ColumnEdge and ColumnBox are Layout's own placement as pure functions of the body and the glass at
    /// Lift 1, the safe area the column keeps to and the view's width, so FrontRoomsPhoneHintsTests checks each side and view
    /// (check G1, 12-05). With the phone at the right edge the column stands on the body's inner side: phones (short side under
    /// 600 pt) end each line 12 pt left of the body and of G's flash slot, whichever is further left, the far limit the bleed safe
    /// area's left edge + 16, the foot as landed (low at the bottom left, in the periphery); large views
    /// (FrontRoomsHandheld.IsTablet) beside the body, each line ending 12 pt left of it, the foot over the flash slot (its top + 12);
    /// a desktop beside the body, each line ending 12 u left of it, the foot as landed (the glass's bottom, at least the flash slot's
    /// top + 12), never so high that three lines reach the stamina dashes under the crosshair (95 u under the middle, less 4 u):
    /// since Red's 2026-12-05 08:07:22 "右边 + D2" the desktop's phone stands at the right at every size, its glass's bottom a third
    /// of the body's reach up, so at 150 % and LARGE (16:9) a column from there would have crossed the dashes, and at LARGE reached
    /// 5 u into the crosshair's box. Otherwise (a desktop phone not right of the middle, which B15's slide left at its centre below
    /// 125 % and nothing does now) the landed rule: right of the body. Every line keeps the ladder (nothing dropped, the margin
    /// kept).
    /// </summary>
    internal struct ColumnPlace
    {
        /// <summary>G's flash slot: on a handheld its own (FrontRooms3DGame's mobile layout, mobileFlashBox), frame-centred and
        /// clamped to the bleed safe area, min(410, safe width - 32) wide, from the safe bottom + 8, 52 tall; on a desktop the 920 x
        /// 120 box (FrontRooms3DGame 4280).</summary>
        public Rect Flash;
        /// <summary>A handheld view; the column stands on the body's inner side, each line ending at the near edge (every
        /// handheld, and every desktop since its phone stands at the right); a large view (beside the body only, the foot over the
        /// flash slot).</summary>
        public bool Handheld, Inner, Large;
        /// <summary>The far limit no line passes: the safe area's far edge less the margin (16 pt on a handheld, 72 u on a desktop).</summary>
        public float Limit;
        /// <summary>The lowest line's foot, before the corners.</summary>
        public float Foot;
    }

    /// <summary>The view's side, far limit and foot (see ColumnPlace). <paramref name="glass"/>, <paramref name="safe"/>: the raised
    /// glass and the safe area the column keeps to (a handheld's bleed safe area; the whole view on a desktop), canvas units;
    /// <paramref name="viewWidth"/>: the view's width in the same units; <paramref name="tablet"/>: FrontRoomsHandheld.IsTablet;
    /// <paramref name="slid"/>: the desktop's phone stands right of the view's middle (FrontRoomsPhoneView.PhoneSlid: every desktop
    /// since 12-05 08:07, the name B15's slide's).</summary>
    internal static ColumnPlace PlaceColumn(Rect glass, Rect safe, float viewWidth, bool handheld, bool tablet, bool slid)
    {
        Rect flash;
        if (handheld)
        {
            var fw = Mathf.Min(410f, safe.width - 32f);
            var cx = Mathf.Clamp(viewWidth * .5f, safe.xMin, safe.xMax);
            flash = new Rect(cx - fw * .5f, safe.yMin + 8f, fw, 52f);
        }
        else flash = new Rect(safe.width * .5f - 460f, 72f, 920f, 120f);
        var inner = handheld || slid;
        var large = handheld && tablet;
        var margin = handheld ? HandheldMargin : DesktopMargin;
        var foot = large ? flash.yMax + FlashGap
            : handheld ? Mathf.Max(glass.yMin, safe.yMin + HandheldMargin) : Mathf.Max(glass.yMin, flash.yMax + FlashGap);
        // The desktop (Red 12-05 08:07:22 "右边 + D2"): the glass's bottom a third of the body's reach up, three lines from it would
        // cross the stamina dashes under the crosshair at 150 % and LARGE; they stand lower then, the top line CrosshairGap under
        // them (the safe area is the whole view there, so its middle is the crosshair's), never under the flash slot's top + 12
        if (!handheld)
            foot = Mathf.Max(flash.yMax + FlashGap, Mathf.Min(foot, safe.center.y - UnderCrosshair - CrosshairGap - ColumnTallest));
        return new ColumnPlace
        {
            Flash = flash,
            Handheld = handheld,
            Inner = inner,
            Large = large,
            Limit = inner ? safe.xMin + margin : safe.xMax - margin,
            Foot = foot,
        };
    }

    /// <summary>The column's near edge at <paramref name="gap"/> from the body (the ladder's 12, then 4): on the inner side the
    /// lines' right end, left of the body and, on a phone, of the flash slot, whichever is further left; else their left start,
    /// right of the body (a handheld is always on the inner side). <paramref name="column"/>: the room from there to the far
    /// limit.</summary>
    internal static float ColumnEdge(ColumnPlace c, Rect body, float gap, out float column)
    {
        float x0;
        if (c.Inner)
        {
            x0 = body.xMin - gap;
            if (c.Handheld && !c.Large) x0 = Mathf.Min(x0, c.Flash.xMin - gap);
            column = x0 - c.Limit;
        }
        else
        {
            x0 = body.xMax + gap;
            column = c.Limit - x0;
        }
        return x0;
    }

    /// <summary>The column's box, <paramref name="widest"/> by <paramref name="height"/>, at the near edge <paramref name="x0"/> and
    /// the foot <paramref name="foot"/> (on the inner side it ends at x0): what ClearCornerBlock moves last on a handheld.</summary>
    internal static Rect ColumnBox(ColumnPlace c, float x0, float foot, float widest, float height) =>
        new Rect(c.Inner ? x0 - widest : x0, foot, widest, height);

    void Layout()
    {
        layoutDirty = false;
        var view = ViewPx();
        laidW = (int)view.x;
        laidH = (int)view.y;
        laidLanguage = FrontRoomsLanguage.Current;
        laidKind = setKind;
        laidGuide = GuideTeaches(setKind == Kind.Pad);
        laidBody = FrontRoomsTouchControls.PhoneBodyPx();
        laidGlass = FrontRoomsTouchControls.PhoneGlassPx();
        handheld = FrontRoomsHandheld.Active;
        laidSafe = handheld ? HandheldSafe() : new Rect(0f, 0f, view.x, view.y);
        chip = handheld ? FrontRoomsKeyHud.ChipScaleHandheld : 1f;
        k = handheld ? FrontRoomsHandheld.PointScale : Mathf.Sqrt(view.x / 1920f * (view.y / 1080f));
        if (!(k > .01f)) k = 1f;
        canvas.scaleFactor = k;   // the HUD's: ScaleWithScreenSize 1920 x 1080 at match .5, or ConstantPixelSize x PointScale
        canvas.enabled = true;    // a Graphic measures at its canvas's scale only while that canvas is enabled
        var body = Units(laidBody);
        var glass = Units(laidGlass);
        var safe = Units(laidSafe);
        // A78 (B10): the side, the far limit and the foot by view (PlaceColumn, the per-view Editor checks' seam)
        var runView = FrontRoomsPhoneView.RunView;
        var place = PlaceColumn(glass, safe, view.x / k, handheld, FrontRoomsHandheld.IsTablet, runView != null && runView.PhoneSlid);
        var y0 = place.Foot;
        var tol = .5f / k;
        EnsureFaces();
        for (var i = 0; i < setCount; i++) WriteWords(slots[i]);

        // The ladder: nothing is ever dropped and the far margin is never narrowed. x0 is the column's near edge: its left
        // right of the body, its right end on the inner side.
        var x0 = 0f;
        var widest = 0f;
        for (var step = 0; step < 5; step++)
        {
            var gap = step == 0 ? BodyGap : BodyGapMin;
            float column;
            x0 = ColumnEdge(place, body, gap, out column);
            var s = step == 2 || step == 4 ? ScaleFloor : 1f;
            if (step == 2) s = FitScale(column, tol);
            else Measure(s);
            widest = 0f;
            for (var i = 0; i < setCount; i++)
            {
                var sl = slots[i];
                sl.Wrapped = step >= 3 && sl.LineW > column + tol;
                widest = Mathf.Max(widest, sl.Wrapped ? sl.WrapW : sl.LineW);
            }
            if (widest <= column + tol) break;
        }

        // Rows from the bottom: slot i's foot = y0 + the heights of the slots under it; a wrapped slot is a band taller.
        var pitch = Pitch * chip * scale;
        var band = Band * chip * scale;
        var total = 0f;
        for (var i = 0; i < setCount; i++) total += pitch + (slots[i].Wrapped ? band : 0f);
        if (handheld)
        {
            // The rounded corners and cutouts last (A78: on the inner side the box ends at x0)
            var box = ColumnBox(place, x0, y0, widest, total - (pitch - band));
            var clear = FrontRoomsHandheld.ClearCornerBlock(box);
            x0 += clear.x - box.x;
            y0 += clear.y - box.y;
        }
        var foot = y0;
        for (var i = setCount - 1; i >= 0; i--)
        {
            var sl = slots[i];
            // On the inner side each line ends at x0 (right-aligned); right of the body each starts there.
            var x = place.Inner ? x0 - (sl.Wrapped ? sl.WrapW : sl.LineW) : x0;
            sl.Rect.anchoredPosition = new Vector2(Snap(x), Snap(foot));
            Arrange(sl, band);
            foot += pitch + (sl.Wrapped ? band : 0f);
        }
    }

    Rect Units(Rect px) => new Rect(px.x / k, px.y / k, px.width / k, px.height / k);

    float Snap(float v) => Mathf.Round(v * k) / k;

    // Step 2: the largest scale from 1 down to .9, in .005 steps, at which the widest hint fits (whole font sizes).
    float FitScale(float column, float tol)
    {
        Measure(1f);
        var widest = 0f;
        for (var i = 0; i < setCount; i++) widest = Mathf.Max(widest, slots[i].LineW);
        var s = Mathf.Clamp(Mathf.Floor(column / Mathf.Max(1f, widest) / ScaleStep) * ScaleStep + ScaleStep, ScaleFloor, 1f);
        while (true)
        {
            Measure(s);
            widest = 0f;
            for (var i = 0; i < setCount; i++) widest = Mathf.Max(widest, slots[i].LineW);
            if (widest <= column + tol || s <= ScaleFloor + .0001f) return s;
            s = Mathf.Max(ScaleFloor, s - ScaleStep);
        }
    }

    // Fonts and bars at scale s; each slot's one-line and wrapped widths.
    void Measure(float s)
    {
        scale = s;
        var lang = FrontRoomsLanguage.Current;
        var verbSize = Mathf.Max(1, Mathf.RoundToInt(Mathf.RoundToInt((handheld ? 17 : 20) * lang.LabelScale) * s));
        var dotSize = Mathf.Max(1, Mathf.RoundToInt(16f * s));
        var keyline = FrontRoomsHudStyle.PromptKeyline(handheld);
        for (var i = 0; i < setCount; i++)
        {
            var sl = slots[i];
            if (sl.Words)
            {
                Dress(sl.Head, labelFace, verbSize, sl.HeadLine, keyline);
                Dress(sl.Dot, dotFace, dotSize, null, 0f);
                Dress(sl.Tail, labelFace, verbSize, sl.TailLine, keyline);
                var wh = Width(sl.Head, sl.HeadWords);
                var wd = Width(sl.Dot, sl.DotWords);
                var wt = Width(sl.Tail, sl.TailWords);
                sl.LineW = wh + wd + wt;
                sl.WrapW = Mathf.Max(Width(sl.Head, sl.HeadWords.Trim()), Width(sl.Tail, sl.TailWords.Trim()));
                if (sl.Bar != null) sl.Bar.Root.gameObject.SetActive(false);
                continue;
            }
            Dress(sl.Verb, labelFace, verbSize, sl.VerbLine, keyline);
            EnsureBar(sl, chip * s);
            sl.Bar.PixelDensity = k;                // the even ring under 1 px a unit (FINAL_DESIGN §3.5); the hint bars only
            sl.Bar.Root.gameObject.SetActive(true);
            sl.Bar.Set(sl.Prompt);
            sl.Bar.Tick();
            sl.BarW = sl.LaidBarW = sl.Bar.Width;
            var wv = Width(sl.Verb, sl.Verb.text);
            sl.LineW = sl.BarW + FrontRoomsKeyHud.ChipVerbGap * chip * s + wv;
            sl.WrapW = Mathf.Max(sl.BarW, wv);
            // Beat A's trio after PUT AWAY: 1.25 x the chevron at the verb's size (design 17.6: 1.25 x 20 / 17 on a desktop).
            sl.Trio = sl.Hint == Hint.Phone && GuideTeaches(setKind == Kind.Pad);
            sl.TrioSize = FrontRoomsPhoneGuide.Size * verbSize / 17f;
            if (sl.Trio) sl.LineW += TrioGap * s + TrioSpan(sl.TrioSize);
        }
    }

    // One slot's runs inside it: the glyph band on the foot (a wrapped slot's glyphs a band higher, its verb under them),
    // every word on the baseline that puts the verb's ink middle on the band's middle (KeyHud LayoutChipLine), whole pixels.
    void Arrange(Slot sl, float band)
    {
        if (sl.Words)
        {
            var head = sl.Wrapped ? sl.HeadWords.Trim() : sl.HeadWords;
            var tail = sl.Wrapped ? sl.TailWords.Trim() : sl.TailWords;
            if (sl.Head.text != head) sl.Head.text = head;
            if (sl.Tail.text != tail) sl.Tail.text = tail;
            sl.Dot.enabled = !sl.Wrapped && sl.DotWords.Length > 0;
            if (sl.Wrapped)
            {
                Place(sl.Head, 0f, Snap(band * 1.5f - InkMiddle(sl.Head)));
                Place(sl.Tail, 0f, Snap(band * .5f - InkMiddle(sl.Tail)));
                return;
            }
            var baseline = Snap(band * .5f - InkMiddle(sl.TailWords.Trim().Length > 0 ? sl.Tail : sl.Head));
            var wh = Width(sl.Head, head);
            Place(sl.Head, 0f, baseline);
            Place(sl.Dot, Snap(wh), baseline);
            Place(sl.Tail, Snap(wh + Width(sl.Dot, sl.DotWords)), baseline);
            return;
        }
        var glyphFoot = sl.Wrapped ? Snap(band) : 0f;
        sl.Bar.Root.anchoredPosition = new Vector2(0f, glyphFoot + band * .5f);
        var verbMid = sl.Wrapped ? band * .5f : glyphFoot + band * .5f;
        var x = sl.Wrapped ? 0f : Snap(sl.BarW + FrontRoomsKeyHud.ChipVerbGap * chip * scale);
        Place(sl.Verb, x, Snap(verbMid - InkMiddle(sl.Verb)));
        if (sl.Wrapped) sl.Trio = false;
        EnsureTrio(sl);
        sl.TrioClip.gameObject.SetActive(sl.Trio);
        if (sl.Trio)
        {
            sl.TrioX = Snap(x + Width(sl.Verb, sl.Verb.text) + TrioGap * scale);
            sl.TrioClip.anchoredPosition = new Vector2(sl.TrioX, band * .5f);
        }
    }

    static void Place(Text t, float x, float baseline) => t.rectTransform.anchoredPosition = new Vector2(x, baseline);

    // The words in this language for the slot's hint (on a layout only: strings are made here, never per frame).
    void WriteWords(Slot sl)
    {
        sl.Verb.enabled = !sl.Words;
        sl.Head.enabled = sl.Tail.enabled = sl.Words;
        sl.Dot.enabled = sl.Words;
        if (!sl.Words)
        {
            var verb = VerbOf(sl.Hint);
            if (sl.Verb.text != verb) sl.Verb.text = verb;
            return;
        }
        var line = WordsOf(sl.Hint);
        var dot = line.IndexOf('·');
        sl.HeadWords = dot >= 0 ? line.Substring(0, dot) : line;
        sl.DotWords = dot >= 0 ? "·" : string.Empty;
        sl.TailWords = dot >= 0 ? line.Substring(dot + 1) : string.Empty;
        sl.Head.text = sl.HeadWords;
        sl.Dot.text = sl.DotWords;
        sl.Tail.text = sl.TailWords;
    }

    // The language's label face (Bayon, or the face that replaces it, FrontRoomsLanguage.All) and the dot's (IBM Plex Mono, or
    // the CJK regular gothic), set here at the ladder's sizes rather than through Style, which would put back its own size.
    void EnsureFaces()
    {
        var lang = FrontRoomsLanguage.Current;
        if (lang == faceLanguage && labelFace != null) return;
        faceLanguage = lang;
        labelFace = lang.LabelFace != null ? Resources.Load<Font>(lang.LabelFace) : null;
        if (labelFace == null) labelFace = bayon;
        dotFace = FrontRoomsLanguage.MetaFaceOf(lang, plex);
    }

    static void Dress(Text t, Font face, int size, Outline line, float keyline)
    {
        if (t.font != face) t.font = face;
        if (t.fontSize != size) t.fontSize = size;
        if (line != null)
        {
            var d = new Vector2(keyline, -keyline);
            if (line.effectDistance != d) line.effectDistance = d;
        }
    }

    // The bar at chip scale x the ladder's: made again only when that scale changes (the bar's scale is fixed at Create).
    void EnsureBar(Slot sl, float barScale)
    {
        if (sl.Bar != null && Mathf.Approximately(sl.BarScale, barScale)) return;
        if (sl.Bar != null) { sl.Bar.Root.gameObject.SetActive(false); Destroy(sl.Bar.Root.gameObject); }
        sl.Bar = FrontRoomsPromptBar.Create(sl.Rect, plex, FrontRoomsHudStyle.TextPaper, FrontRoomsHudStyle.KeylineColor, barScale);
        sl.Bar.Keyline = true;
        sl.Bar.Hud = true;
        sl.Bar.Root.anchorMin = sl.Bar.Root.anchorMax = Vector2.zero;
        sl.BarScale = barScale;
    }

    // A run's advance in canvas units at the size the generator renders it (FrontRoomsKeyHud.Width).
    float Width(Text t, string s)
    {
        var f = t.font;
        if (f == null || string.IsNullOrEmpty(s)) return 0f;
        var size = Mathf.RoundToInt(t.fontSize * k);
        f.RequestCharactersInTexture(s, size, t.fontStyle);
        var w = 0f;
        for (var i = 0; i < s.Length; i++)
        {
            CharacterInfo ci;
            if (f.GetCharacterInfo(s[i], out ci, size, t.fontStyle)) w += ci.advance / k;
        }
        return w;
    }

    // The middle of a run's ink above its baseline, canvas units (FrontRoomsKeyHud.InkMiddle).
    float InkMiddle(Text t)
    {
        var s = t.text;
        var f = t.font;
        var fallback = t.fontSize * .35f;
        if (f == null || string.IsNullOrEmpty(s)) return fallback;
        var size = Mathf.RoundToInt(t.fontSize * k);
        f.RequestCharactersInTexture(s, size, t.fontStyle);
        float top = float.NegativeInfinity, bottom = float.PositiveInfinity;
        for (var i = 0; i < s.Length; i++)
        {
            CharacterInfo ci;
            if (char.IsWhiteSpace(s[i]) || !f.GetCharacterInfo(s[i], out ci, size, t.fontStyle) || ci.maxY <= ci.minY) continue;
            if (ci.maxY > top) top = ci.maxY;
            if (ci.minY < bottom) bottom = ci.minY;
        }
        return top < bottom ? fallback : (top + bottom) * .5f / k;
    }

    // =================================================================== building

    Slot NewSlot(int index, RectTransform parent)
    {
        var s = new Slot();
        var go = new GameObject("Hint " + index, typeof(RectTransform));
        s.Rect = (RectTransform)go.transform;
        s.Rect.SetParent(parent, false);
        s.Rect.anchorMin = s.Rect.anchorMax = Vector2.zero;
        s.Rect.pivot = Vector2.zero;
        s.Rect.sizeDelta = Vector2.zero;
        s.Group = go.AddComponent<CanvasGroup>();
        s.Group.alpha = 0f;
        s.Group.blocksRaycasts = false;
        s.Group.interactable = false;
        s.Verb = NewText("Verb", s.Rect, out s.VerbLine, true);
        s.Head = NewText("Head", s.Rect, out s.HeadLine, true);
        s.Dot = NewText("Dot", s.Rect, out _, false);
        s.Dot.gameObject.AddComponent<FrontRoomsHudRingOutline>();
        s.Tail = NewText("Tail", s.Rect, out s.TailLine, true);
        s.HeadWords = s.DotWords = s.TailWords = string.Empty;
        return s;
    }

    // A Text whose pen starts at local x = 0 on its baseline at local y = 0 (FrontRoomsUITextLayout, before the Outline).
    Text NewText(string name, Transform parent, out Outline line, bool outline)
    {
        var go = new GameObject(name, typeof(RectTransform));
        var rt = (RectTransform)go.transform;
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = Vector2.zero;
        rt.pivot = new Vector2(.5f, .5f);
        rt.sizeDelta = new Vector2(800f, 60f);
        var t = go.AddComponent<Text>();
        t.font = bayon;
        t.fontSize = 20;
        t.color = FrontRoomsHudStyle.TextPaper;
        t.raycastTarget = false;
        t.supportRichText = false;
        t.alignment = TextAnchor.MiddleCenter;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.verticalOverflow = VerticalWrapMode.Overflow;
        var layout = go.AddComponent<FrontRoomsUITextLayout>();
        layout.centre = false;
        line = null;
        if (outline)
        {
            line = go.AddComponent<Outline>();
            var c = FrontRoomsHudStyle.KeylineColor;
            c.a = FrontRoomsHudStyle.OutlineTapAlpha;
            line.effectColor = c;
            line.useGraphicAlpha = true;
        }
        return t;
    }
}
