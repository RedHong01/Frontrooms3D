using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// One settings system for Mac, Windows, iPhone, iPad and both iPhone Duo displays (Red, 2026-10-24: group the list,
/// and stop making every row tap-to-cycle). Tabs, rows, values, defaults and the explanation of each row live here;
/// the desktop sheet (FrontRoomsDesktopSettingsView) and the touch sheet (FrontRoomsTouchControlsView) draw them,
/// and the touch hit test uses the same geometry (Layout). Spec: Documentation/research/interaction/settings/IA.md.
///
/// A control per kind of row: SWITCH for on/off (the word always shown), SEGMENTS for a few named choices, a SLIDER
/// for anything ordered by amount (Red, 2026-10-24: numbers in segments were unreadable; a plain horizontal bar
/// instead), a METER for the measured frame rate and a text BUTTON for reset.
/// </summary>
public static class FrontRoomsSettingsMenu
{
    public enum Tab { Graphics, Comfort, Controls, Assist }
    /// <summary>Keys: a read-only row that names a key or a gesture (› GESTURES on phones: the old pause legend); a tap on a
    /// phone only explains it. Page: a row that opens a second-level page of its tab (the desktop's KEYBOARD &amp; MOUSE map
    /// and, since 2026-10-31, its CONTROLLER map). Language: the row FrontRoomsLanguageStrip draws; the sheet sends it its input.
    /// Picker: ‹ value › for a list too long for segments, stepped without wrapping (the desktop's DISPLAY rows, 2026-12-11).</summary>
    public enum Kind { Header, Switch, Segments, Slider, Meter, Action, Keys, Page, Language, Picker }

    public enum Key
    {
        None, Quality, Frame, Resolution, RenderScale, Upscaling, FrameRate, AntiAliasing, AmbientOcclusion, Shadows, Bloom,
        Hdr, LowPower, ResetGraphics, CameraMotion, ReduceFlashing, BreakGlass, LookSpeed, InvertLook, GyroLook, Stick, Run,
        StickHints, ControlsSize, ControlsOpacity, HapticsGameplay, HapticsControls, Captions, RelayReadout,
        KeyMove, KeyLook, KeySprint, KeyUse, GestureMove, GestureLook, GestureSlow, GestureUse, KeyMap, Language, PadMap,
        // The touch sheet's CONTROLLER and KEYBOARD lists (2026-11-01): a bind row, and each list's DEFAULTS.
        BindRow, PadDefaults, KeyDefaults,
        // The in-game phone's rows (IA section 8, 2026-12-04).
        PhoneTextSize, PhoneScreen, PhoneReduce, RaisePhone, PhoneArrow,
        // PHONE HINTS (教程设计's PH12, 交互设计's N30 hints; 2026-12-04).
        PhoneHints,
        // VOLUMETRIC LIGHT, the Lighting line's air (2026-12-05).
        Air,
        // A78 on touch (2026-12-05): GESTURES' PHONE · SWIPE row and the PHONE BY TAP switch.
        GesturePhone, PhoneByTap,
        // The desktop's LOOK (交互设计, Red 12-11: research/interaction/controls_settings/10_research.md §5 items 1-3).
        MouseSensitivity, InvertMouse, PadLookSpeed, InvertPad,
        // SPRINT and SLOW: HOLD or TOGGLE for a keyboard and a pad (交互设计, Red 12-11: the same research's items 7 and 4).
        SprintMode, SlowMode,
        // The look's fine tuning (交互设计, Red 12-11: the same research's items 8, 9 and 16).
        PadDeadZone, PadResponse, VerticalLook, GyroSpeed,
        // CONTROLLER TYPE (交互设计, Red 12-11: the same research's item 17).
        PadType,
        // CONTROLLER VIBRATION and its strength (交互设计, Red 12-11: the same research's item 15).
        PadRumble, PadRumbleStrength,
        // The touch sheet's HAPTICS › STRENGTH (交互设计, Red 12-11: the same research's item 15).
        HapticsStrength,
        // DISPLAY, the desktop's screen at the top of GRAPHICS (settings line, Red 12-11 18:16; research/display_group.md).
        Monitor, WindowMode, AspectRatio, DisplayResolution, ApplyDisplay,
        // AIM ASSIST on ASSIST (交互设计, Red 12-09: research/interaction/controls_settings/20_design.md).
        AimAssist,
        // VSYNC and SUPER RESOLUTION on the desktop's GRAPHICS (settings line, Red 2026-12-20 15:28).
        VSync, SuperResolution,
    }

    public static readonly Tab[] Tabs = { Tab.Graphics, Tab.Comfort, Tab.Controls, Tab.Assist };
    /// <summary>The English word: a fixed Text keeps this, so it can follow a change of language (FrontRoomsLanguage.Style).</summary>
    public static string TabEnglish(Tab t) => t == Tab.Graphics ? "GRAPHICS" : t == Tab.Comfort ? "COMFORT" : t == Tab.Controls ? "CONTROLS" : "ASSIST";
    public static string TabName(Tab t) => FrontRoomsLanguage.T(TabEnglish(t));

    public sealed class Row
    {
        public Key Key;
        public Kind Kind;
        public string Label;
        /// <summary>Segment labels, or a slider's value text for each stop.</summary>
        public string[] Options;
        /// <summary>A slider's stop values (the track spans the first to the last).</summary>
        public int[] Stops;
        public int Index;
        public int DefaultIndex;
        /// <summary>Relative frame cost from the probe (0 none shown, 1 low, 3 high).</summary>
        public int Cost;
        public bool Visual;
        /// <summary>Segment labels with digits are set in IBM Plex Mono (never Bayon, 平面视觉).</summary>
        public bool Mono;
        /// <summary>Half the segment padding, for the long rows that must fit a 418 pt list (handheld QUALITY, FRAME RATE).</summary>
        public bool Compact;
        public string Explain;
        /// <summary>This row's Options in the current language (reused, so a rebuild does not allocate).</summary>
        public string[] TranslatedOptions;
        /// <summary>The open row's second line (SETTINGS_MOTION.md): what each choice means, one short note per option or per
        /// slider stop, "" where a stop has none; null when the row has no notes. In the current language.</summary>
        public string[] Notes;
        public string[] TranslatedNotes;
        /// <summary>The second line's right end, <c>DEFAULT  HIGH</c>: empty for rows that have no default to show.</summary>
        public string DefaultLine => Options == null || Kind == Kind.Header || Kind == Kind.Meter || Kind == Kind.Action || Kind == Kind.Keys
            || Kind == Kind.Page || Kind == Kind.Language ? string.Empty : FrontRoomsLanguage.F("DEFAULT  {0}", DefaultText);
        /// <summary>A bind row's target (the touch sheet's CONTROLLER and KEYBOARD lists, 2026-11-01); null on every other row.</summary>
        public FrontRoomsInput.Bind? Target;
        /// <summary>A row whose picture is the in-game phone, and the page FrontRoomsPhoneView.Preview holds for it; null on every
        /// other row.</summary>
        public FrontRoomsPhonePage? PhonePage;
        /// <summary>Off its default. A bind row is changed while its target is off its default control, so the changed dot and
        /// X (Backspace) work on it as on any row.</summary>
        public bool Changed => Target != null ? !FrontRoomsInput.IsDefault(Target.Value)
            : Kind != Kind.Header && Kind != Kind.Meter && Kind != Kind.Action && Kind != Kind.Keys && Index != DefaultIndex;
        public string ValueText => Options != null && Index >= 0 && Index < Options.Length ? Options[Index] : string.Empty;
        public string DefaultText => Options != null && DefaultIndex >= 0 && DefaultIndex < Options.Length ? Options[DefaultIndex] : string.Empty;
    }

    /// <summary>The game's HDR switch (the camera's, kept in FrontRooms3DGame).</summary>
    public static Func<bool> HdrGet;
    public static Action<bool> HdrSet;

    /// <summary>RESET GRAPHICS was pressed once; a second press within 3 s resets.</summary>
    public static float ResetArmedUntil = -1f;
    public static bool ResetArmed => Time.unscaledTime < ResetArmedUntil;

    /// <summary>What the player plays with now (2026-11-01): a handheld's touch, or a keyboard, or a pad.</summary>
    public enum Scheme { Touch, Keyboard, Pad }

    /// <summary>The scheme in use: on a handheld the touch layer's mode, elsewhere the pad once it is used, else the keys
    /// (FrontRoomsInput.PadInUse). The indicators follow it at once.</summary>
    public static Scheme SchemeInUse
    {
        get
        {
            if (!Handheld) return FrontRoomsInput.PadInUse ? Scheme.Pad : Scheme.Keyboard;
            var mode = FrontRoomsTouchControls.CurrentMode;
            return mode == FrontRoomsTouchControls.InputMode.Gamepad ? Scheme.Pad : mode == FrontRoomsTouchControls.InputMode.Keyboard ? Scheme.Keyboard : Scheme.Touch;
        }
    }

    static Scheme first;
    static bool latched;

    /// <summary>The scheme CONTROLS puts first (Red, 2026-11-01: "手柄相关的建委mapping默认排在最上方默认第一个选择的选项"):
    /// the one in use when the list was entered, latched by <see cref="LatchControlsOrder"/>, so a row never moves under the
    /// focus or the pointer while the list shows. Before any latch: Touch on a handheld, Keyboard elsewhere.</summary>
    public static Scheme FirstScheme => latched ? first : Handheld ? Scheme.Touch : Scheme.Keyboard;

    /// <summary>The sheets call it as CONTROLS' list is entered: the sheet opens, a tab change, and on the touch sheet the frame
    /// a pad or a keyboard takes it.</summary>
    public static void LatchControlsOrder()
    {
        first = SchemeInUse;
        latched = true;
    }

    /// <summary>An Action row in its armed look (Accent with ink): RESET GRAPHICS or a list's DEFAULTS asking for the second
    /// press, a bind row listening or asking.</summary>
    public static bool Armed(Row row)
    {
        if (row == null) return false;
        if (row.Target != null) return FrontRoomsBindCapture.Busy && FrontRoomsBindCapture.Target == row.Target.Value;
        if (row.Key == Key.PadDefaults || row.Key == Key.KeyDefaults) return DefaultsArmed(row.Key);
        return row.Key == Key.ResetGraphics && ResetArmed;
    }

    public static event Action Changed;

    /// <summary>The touch sheet (交互设计's) sets this once its preview draws the phone of the rows with a
    /// <see cref="Row.PhonePage"/>; until then they are not Visual there, so no tap or pad A peeks at the world without it.</summary>
    public static bool TouchPhonePreview;

    static bool Handheld => FrontRoomsHandheld.Active;
    static readonly Dictionary<Key, Row> pool = new Dictionary<Key, Row>();
    static readonly Dictionary<Tab, List<Row>> lists = new Dictionary<Tab, List<Row>>();

    static readonly string[] OffOn = { "OFF", "ON" };
    static readonly string[] QualityNames = { "LOW", "MEDIUM", "HIGH", "ULTRA", "CUSTOM" };
    // Handhelds name a preset by what it is for (Red, 2026-10-24, D2 · C): the same four presets underneath.
    static readonly string[] HandheldQualityNames = { "BATTERY", "BALANCED", "QUALITY", "ULTRA", "CUSTOM" };
    static readonly string[] LowHigh = { "LOW", "HIGH" };
    static readonly string[] OffLowHigh = { "OFF", "LOW", "HIGH" };
    static readonly string[] LowMedHigh = { "LOW", "MEDIUM", "HIGH" };
    static readonly int[] ScaleStops = { 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100 };
    static readonly int[] MotionStops = { 0, 50, 100 };
    static readonly int[] LookStops = { 60, 80, 100, 120, 150 };
    static readonly int[] SizeStops = { 80, 100, 120, 140 };
    static readonly int[] OpacityStops = { 20, 34, 50, 65 };
    static readonly string[] HandheldRateNames = { "30 FPS", "60 FPS" };
    static readonly string[] ProMotionRateNames = { "30 FPS", "40 FPS", "60 FPS", "120 FPS" };
    static readonly string[] DesktopRateNames = { "VSYNC", "30", "60", "120", "MAX" };
    // With the VSYNC row (desktop players and the Editor; WebGL keeps the names above): the first segment follows the screen's refresh.
    static readonly string[] DesktopSyncedRateNames = { "DISPLAY", "30", "60", "120", "MAX" };
    // SUPER RESOLUTION: NVIDIA DLSS's modes after OFF on Windows, Apple MetalFX's on a Mac (FrontRoomsQuality.SuperResolution 0-4).
    static readonly string[] SuperResolutionNames = { "OFF", "DLAA", "QUALITY", "BALANCED", "PERFORMANCE" };
    static readonly string[] MetalFXNames = { "OFF", "NATIVE", "QUALITY", "BALANCED", "PERFORMANCE" };

    // What each choice means, under its own segment or stop (SETTINGS_MOTION.md, 平面视觉's mock, facts from FrontRoomsQuality).
    // Drafts until 叙事设计 signs them; a note that does not fit its segment is shortened here, never cut with "…".
    static readonly string[] HandheldQualityNotes = { "30 FPS", "60 FPS", "+ AO HIGH", "FULL RES", "YOUR MIX" };
    // Desktop: render scale is the difference felt (the AA steps are the rows below); ULTRA sets what HIGH sets today, so it
    // says so until the presets differ (平面视觉, 11-01: each note fits its own segment, Plex Mono 12 under Bayon 18).
    static readonly string[] QualityNotes = { "70 %", "85 %", "100 %", "AS HIGH", "YOUR MIX" };
    // RESOLUTION's and RENDER SCALE's notes are the pixels drawn (FrontRoomsQuality.ResolutionPixelNotes, display group 12-11).
    static readonly string[] UpscalingNotes = { "FSR 1", "BILINEAR" };
    static readonly string[] TemporalUpscalingNotes = { "STP", "BILINEAR" };
    static readonly string[] HandheldRateNotes = { "33 MS", "17 MS" };
    static readonly string[] ProMotionRateNotes = { "33 MS", "25 MS", "17 MS", "8 MS" };
    static readonly string[] DesktopRateNotes = { "DISPLAY", "33 MS", "17 MS", "8 MS", "NO CAP" };
    static readonly string[] VSyncNotes = { "MAY TEAR", "NO TEARING" };
    // FRAME RATE's notes with the VSYNC row: DISPLAY's is the refresh ("120 HZ", digits), MAX's says VSYNC holds it while it is on.
    static readonly string[] syncedRateNotes = new string[5];

    static string[] SyncedRateNotes()
    {
        syncedRateNotes[0] = FrontRoomsQuality.RefreshNote;
        for (var i = 1; i < 4; i++) syncedRateNotes[i] = FrontRoomsLanguage.T(DesktopRateNotes[i]);
        syncedRateNotes[4] = FrontRoomsLanguage.T(FrontRoomsQuality.VSync == 1 ? "VSYNC" : "NO CAP");
        return syncedRateNotes;
    }
    static readonly string[] AntiAliasingNotes = { "JAGGED", "MSAA 2×", "MSAA 4×" };
    static readonly string[] AmbientOcclusionNotes = { "HALF", "FULL" };
    static readonly string[] ShadowNotes = { "25 M", "2K", "FULL" };
    static readonly string[] BloomNotes = { "BLOCKY", "SOFT" };
    static readonly string[] AirNotes = { "STILL", "DRIFTING" };
    static readonly string[] HdrNotes = { "SDR", "FULL RANGE" };
    static readonly string[] LowPowerNotes = { "30 FPS·LOW", "AS SET" };
    static readonly string[] MotionNotes = { "STILL", "HALF", "FULL" };
    static readonly string[] FlashingNotes = { "STROBES", "SOFT DIPS" };
    static readonly string[] BreakGlassNotes = { "HELD DOWN", "+0.35 S" };
    static readonly string[] LookNotes = { "0.12°", "", "0.20° PER PT", "", "0.30°" };
    static readonly string[] InvertNotes = { "DRAG UP · LOOK UP", "DRAG UP · LOOK DOWN" };
    static readonly string[] InvertMouseNotes = { "MOUSE UP · LOOK UP", "MOUSE UP · LOOK DOWN" };
    static readonly string[] PadLookNotes = { "80°/S", "", "160°/S", "", "240°/S" };
    static readonly string[] InvertPadNotes = { "STICK UP · LOOK UP", "STICK UP · LOOK DOWN" };
    static readonly string[] GyroNotes = { "", "FINGER DOWN", "ANY TIME" };
    static readonly string[] StickNotes = { "UNDER THUMB", "ONE SPOT" };
    static readonly string[] RunNotes = { "PUSH OUT", "OVER STICK" };
    static readonly string[] HintNotes = { "", "WORDS ON THE STICK" };
    static readonly string[] CaptionNotes = { "", "SOUNDS THAT HUNT YOU" };
    static readonly string[] ReadoutNotes = { "", "STATE · DISTANCE · TIER" };
    static readonly string[] AimAssistNotes = { "", "KEYS · SCREENS · PLANS" };
    static readonly string[] PhoneScreenNames = { "AUTO", "LIGHT", "DARK" };
    static readonly string[] PhoneScreenNotes = { "BY LAMPS", "BRIGHT", "BLACK" };
    static readonly string[] PhoneReduceNotes = { "FULL LOOK", "PLAIN" };
    static readonly string[] RaiseNames = { "TOGGLE", "HOLD" };
    static readonly string[] RaiseNotes = { "STAYS UP", "IF HELD" };
    static readonly string[] GaitNames = { "HOLD", "TOGGLE" };
    // As short as BREAK GLASS's and RAISE PHONE's: a 1080p HOLD cell is about 70 px (land_gait_toggles' capture, 12-11).
    static readonly string[] SprintNotes = { "HELD DOWN", "STAYS ON" };
    static readonly string[] SlowNotes = { "HELD DOWN", "STAYS ON" };
    static readonly string[] ResponseNames = { "LINEAR", "CURVED", "PRECISE" };
    static readonly string[] ResponseNotes = { "EVEN", "FINE AIM", "FINEST AIM" };
    static readonly string[] GyroSpeedNotes = { "", "", "1:1", "", "" };
    static readonly string[] PadTypeNames = { "AUTO", "XBOX", "PLAYSTATION", "NINTENDO" };
    static readonly string[] PhoneArrowNotes = { "", "YOUR FACING" };
    static readonly string[] PhoneHintNotes = { "", "KEYS BESIDE THE PHONE" };
    static readonly string[] WindowModeNames = { "FULL SCREEN", "WINDOWED" };
    static readonly string[] WindowModeNotes = { "EDGE TO EDGE", "MOVABLE" };
    static readonly string[] ApplyNames = { "APPLY" }, ApplyingNames = { "APPLYING" }, KeepNames = { "KEEP", "REVERT" };

    static string[] Percents(int[] stops, bool offAtZero)
    {
        var s = new string[stops.Length];
        for (var i = 0; i < stops.Length; i++) s[i] = offAtZero && stops[i] == 0 ? "OFF" : stops[i] + "%";
        return s;
    }

    static Row Get(Key key, Kind kind, string label, string explain, string[] options = null, int[] stops = null, int cost = 0, bool visual = false, bool mono = false)
    {
        if (!pool.TryGetValue(key, out var r)) { r = new Row(); pool[key] = r; }
        r.Key = key; r.Kind = kind; r.Label = FrontRoomsLanguage.T(label); r.Explain = FrontRoomsLanguage.T(explain); r.Options = Translated(r, options); r.Stops = stops;
        r.Cost = cost; r.Visual = visual; r.Mono = mono; r.Compact = false; r.Notes = null; r.PhonePage = null;
        return r;
    }

    /// <summary>Gives a row its second line's notes, translated into the row's own buffer.</summary>
    static void Note(Row r, string[] notes)
    {
        if (notes == null || FrontRoomsLanguage.IsEnglish) { r.Notes = notes; return; }
        if (r.TranslatedNotes == null || r.TranslatedNotes.Length != notes.Length) r.TranslatedNotes = new string[notes.Length];
        for (var i = 0; i < notes.Length; i++) r.TranslatedNotes[i] = notes[i].Length == 0 ? string.Empty : FrontRoomsLanguage.T(notes[i]);
        r.Notes = r.TranslatedNotes;
    }

    // English hands the array back as it is; another language fills the row's own buffer.
    static string[] Translated(Row r, string[] options)
    {
        if (options == null || FrontRoomsLanguage.IsEnglish) return options;
        if (r.TranslatedOptions == null || r.TranslatedOptions.Length != options.Length) r.TranslatedOptions = new string[options.Length];
        for (var i = 0; i < options.Length; i++) r.TranslatedOptions[i] = FrontRoomsLanguage.T(options[i]);
        return r.TranslatedOptions;
    }

    static readonly Dictionary<string, Row> headers = new Dictionary<string, Row>();

    static Row Header(Tab tab, string label)
    {
        var id = (int)tab + label;
        if (!headers.TryGetValue(id, out var r)) { r = new Row { Key = Key.None, Kind = Kind.Header }; headers[id] = r; }
        r.Label = FrontRoomsLanguage.T(label);
        return r;
    }

    static int IndexOf(int[] stops, int value)
    {
        var best = 0;
        for (var i = 1; i < stops.Length; i++) if (Mathf.Abs(stops[i] - value) < Mathf.Abs(stops[best] - value)) best = i;
        return best;
    }

    /// <summary>The rows of a tab on this device, with their current values (rebuilt in place; no allocation once warm).</summary>
    public static List<Row> Rows(Tab tab)
    {
        if (!lists.TryGetValue(tab, out var list)) { list = new List<Row>(24); lists[tab] = list; }
        list.Clear();
        switch (tab)
        {
            case Tab.Graphics: Graphics(list); break;
            case Tab.Comfort: Comfort(list); break;
            case Tab.Controls: Controls(list); break;
            default: Assist(list); break;
        }
        return list;
    }

    static void Graphics(List<Row> list)
    {
        // DISPLAY first, before PRESET, on a Mac, Windows or Linux player and in the Editor (display group, 12-11).
        if (FrontRoomsDisplay.Active) DisplayRows(list);
        var defaults = FrontRoomsQuality.DefaultPreset;
        list.Add(Header(Tab.Graphics, "PRESET"));
        var q = Get(Key.Quality, Kind.Segments, "QUALITY",
            Handheld ? "Sets every detail at once. BATTERY saves power, BALANCED holds the frame, QUALITY keeps detail, ULTRA draws it all. A change reads CUSTOM."
                     : "Sets every detail below at once. ULTRA is the game's full look; lower presets keep the frame steady on smaller computers. Change a detail and it reads CUSTOM.",
            Handheld ? HandheldQualityNames : QualityNames, cost: 0, visual: true);
        q.Compact = Handheld;
        Note(q, Handheld ? HandheldQualityNotes : QualityNotes);
        q.Index = FrontRoomsQuality.IsCustom ? 4 : (int)FrontRoomsQuality.CurrentPreset;
        q.DefaultIndex = (int)defaults;
        list.Add(q);
        var f = Get(Key.Frame, Kind.Meter, "FRAME RATE NOW",
            "The frame rate the game is drawing right now, measured. Every dash lit means it holds its target.");
        list.Add(f);

        list.Add(Header(Tab.Graphics, "DETAIL"));
        // SUPER RESOLUTION first, where a temporal upscaler runs: NVIDIA DLSS in a Windows player on an RTX card (Red 2026-12-20
        // 15:28), Apple MetalFX on a Mac (16:42 「mac上则是metal的上采样」). While a mode is on it sets the drawn size and smooths the
        // edges, so the resolution rows, UPSCALING and ANTI-ALIASING step aside. Its one note is the pixels drawn, under the current
        // mode (digits, untranslated, as RESOLUTION's).
        if (FrontRoomsQuality.SuperResolutionAvailable)
        {
            var metal = FrontRoomsQuality.SuperResolutionIsMetalFX;
            var sr = Get(Key.SuperResolution, Kind.Segments, "SUPER RESOLUTION",
                metal ? "Apple MetalFX draws fewer pixels and rebuilds the full picture from the last frames: smoother, almost as sharp. NATIVE keeps every pixel and only smooths the edges. OFF draws at RENDER RESOLUTION."
                      : "NVIDIA DLSS draws fewer pixels and rebuilds the full picture from the last frames: smoother, almost as sharp. DLAA keeps every pixel and only smooths the edges. OFF draws at RENDER RESOLUTION.",
                metal ? MetalFXNames : SuperResolutionNames, cost: 3, visual: true);
            sr.Index = FrontRoomsQuality.SuperResolution; sr.DefaultIndex = 0;
            sr.Notes = FrontRoomsQuality.SuperResolutionPixelNotes;
            list.Add(sr);
        }
        var dlss = FrontRoomsQuality.SuperResolutionDrawing;
        // RENDER RESOLUTION on the desktop, below DISPLAY's RESOLUTION (the output); handhelds and WebGL keep RESOLUTION, which has
        // no twin there. Its notes on every platform are the pixels each choice draws: digits, so set untranslated (12-11).
        if (!dlss) ResolutionRows(list, defaults);
        // VSYNC before FRAME RATE on a desktop player and in the Editor (Red 2026-12-20 15:28): the caps below ride on it.
        if (FrontRoomsQuality.VSyncRow)
        {
            var vs = Get(Key.VSync, Kind.Switch, "VSYNC",
                "ON waits for the screen, so the picture never tears. OFF sends each frame out as soon as it is drawn: a little less delay, but a line may tear across the picture.",
                OffOn);
            vs.Index = FrontRoomsQuality.VSync; vs.DefaultIndex = 1;
            Note(vs, VSyncNotes);
            list.Add(vs);
        }
        var synced = FrontRoomsQuality.VSyncRow;
        var rateNames = synced ? DesktopSyncedRateNames : !Handheld ? DesktopRateNames : FrontRoomsQuality.ProMotion ? ProMotionRateNames : HandheldRateNames;
        var fr = Get(Key.FrameRate, Kind.Segments, "FRAME RATE",
            synced ? "DISPLAY matches the screen's refresh. A number caps the frame rate; MAX draws as fast as it can while VSYNC is off."
                : !Handheld ? "VSYNC follows the display. A number caps the frame rate; MAX draws as fast as it can."
                : FrontRoomsQuality.ProMotion ? "Higher is smoother but costs battery and heat. 40 FPS is a steady middle step here; iOS drops 120 in Low Power Mode or when hot."
                : "30 FPS saves battery and heat; 60 FPS moves more smoothly.",
            rateNames, mono: true);
        fr.Compact = Handheld && FrontRoomsQuality.ProMotion;
        if (synced) fr.Notes = SyncedRateNotes();
        else Note(fr, !Handheld ? DesktopRateNotes : FrontRoomsQuality.ProMotion ? ProMotionRateNotes : HandheldRateNotes);
        fr.Index = FrontRoomsQuality.FrameRate;
        fr.DefaultIndex = Handheld ? System.Array.IndexOf(FrontRoomsQuality.FrameRates, 60) : 0;
        list.Add(fr);
        // While STP or DLSS draws the picture it smooths the edges itself and MSAA is off, so the row would change nothing.
        if (!FrontRoomsQuality.TemporalUpscaling && !dlss)
        {
            var aa = Get(Key.AntiAliasing, Kind.Segments, "ANTI-ALIASING",
                "Smooths jagged edges. HIGH samples each pixel four times, LOW twice.", OffLowHigh, cost: 1, visual: true);
            Note(aa, AntiAliasingNotes);
            aa.Index = FrontRoomsQuality.AntiAliasing; aa.DefaultIndex = defaults == FrontRoomsQuality.Preset.Ultra || defaults == FrontRoomsQuality.Preset.High ? 2 : 1;
            list.Add(aa);
        }
        DetailRows(list, defaults);
    }

    // RENDER RESOLUTION (or RESOLUTION), RENDER SCALE and UPSCALING, as before SUPER RESOLUTION.
    static void ResolutionRows(List<Row> list, FrontRoomsQuality.Preset defaults)
    {
        var res = Get(Key.Resolution, Kind.Segments, FrontRoomsDisplay.Active ? "RENDER RESOLUTION" : "RESOLUTION",
            Handheld ? "AUTO draws every screen at about the same number of pixels: less on big displays such as the iPhone Duo's inner one. FIXED lets you set it."
                     : "AUTO draws at the window's full size. FIXED lets you draw at a share of it.",
            new[] { "AUTO", "FIXED" }, cost: 3, visual: true);
        res.Index = FrontRoomsQuality.Resolution;
        res.Notes = FrontRoomsQuality.ResolutionPixelNotes;
        res.DefaultIndex = defaults == FrontRoomsQuality.Preset.Ultra && Handheld ? 1 : 0;
        list.Add(res);
        if (FrontRoomsQuality.Resolution == 1)
        {
            var rs = Get(Key.RenderScale, Kind.Slider, "RENDER SCALE",
                "Draws the picture at this share of the screen, then scales it up. Lower is smoother and softer; text and the HUD stay sharp.",
                Percents(ScaleStops, false), ScaleStops, cost: 3, visual: true);
            rs.Index = IndexOf(ScaleStops, FrontRoomsQuality.RenderScalePercent);
            rs.Notes = FrontRoomsQuality.ScalePixelNotes(ScaleStops, rs.Index);
            rs.DefaultIndex = ScaleStops.Length - 1;
            list.Add(rs);
        }
        if (FrontRoomsQuality.EffectiveRenderScale < .999f)
        {
            // A handheld under AUTO upscales SHARP with STP once the surfaces write motion vectors (FrontRoomsQuality.TemporalUpscaling).
            var stp = FrontRoomsQuality.SharpIsTemporal;
            var up = Get(Key.Upscaling, Kind.Segments, "UPSCALING",
                stp ? "How the smaller picture is scaled up to the screen. SHARP restores edges from the last few frames (STP); SOFT is a plain, smooth scale."
                    : "How the smaller picture is scaled up to the screen. SHARP restores edges (FSR 1); SOFT is a plain, smooth scale.",
                new[] { "SHARP", "SOFT" }, visual: true);
            up.Index = FrontRoomsQuality.Upscaling; up.DefaultIndex = 0;
            Note(up, stp ? TemporalUpscalingNotes : UpscalingNotes);
            list.Add(up);
        }
    }

    // AMBIENT OCCLUSION down to RESET GRAPHICS.
    static void DetailRows(List<Row> list, FrontRoomsQuality.Preset defaults)
    {
        if (FrontRoomsQuality.AmbientOcclusionAvailable)
        {
            var ao = Get(Key.AmbientOcclusion, Kind.Segments, "AMBIENT OCCLUSION",
                "Soft shading where walls, floors and furniture meet. LOW draws it at half resolution.", LowHigh, cost: 1, visual: true);
            ao.Index = FrontRoomsQuality.AmbientOcclusion; ao.DefaultIndex = 1;
            Note(ao, AmbientOcclusionNotes);
            list.Add(ao);
        }
        var sh = Get(Key.Shadows, Kind.Segments, "SHADOWS",
            "How sharp shadows are and how far they reach. LOW draws coarser shadows that end sooner.", LowMedHigh, cost: 1, visual: true);
        sh.Index = FrontRoomsQuality.Shadows; sh.DefaultIndex = 2;
        Note(sh, ShadowNotes);
        list.Add(sh);
        // The Lighting line's air (Red, 2026-12-05 00:06): HIGH marches the lit haze, LOW is its analytic form; dust on both.
        var air = Get(Key.Air, Kind.Segments, "VOLUMETRIC LIGHT",
            "Haze and dust in the lamp light. HIGH traces the haze drifting through the room; LOW draws a cheaper, still haze.",
            LowHigh, cost: 2, visual: true);
        air.Index = FrontRoomsQuality.Air; air.DefaultIndex = FrontRoomsQuality.AirFor(defaults);
        Note(air, AirNotes);
        list.Add(air);
        var bl = Get(Key.Bloom, Kind.Segments, "BLOOM",
            "The glow around the tubes and the lit screens. LOW uses a cheaper, slightly blockier glow.", LowHigh, cost: 1, visual: true);
        bl.Index = FrontRoomsQuality.Bloom; bl.DefaultIndex = 1;
        Note(bl, BloomNotes);
        list.Add(bl);
        if (HdrGet != null)
        {
            var hdr = Get(Key.Hdr, Kind.Switch, "HDR RENDER",
                "Renders light with high dynamic range before the film look. OFF is plain SDR.", OffOn, cost: 1, visual: true);
            hdr.Index = HdrGet() ? 1 : 0; hdr.DefaultIndex = 1;
            Note(hdr, HdrNotes);
            list.Add(hdr);
        }
        if (FrontRoomsQuality.LowPowerSupported)
        {
            var lp = Get(Key.LowPower, Kind.Segments, "LOW POWER MODE",
                "FOLLOW: while iOS Low Power Mode is on, the game drops to 30 FPS and LOW. IGNORE keeps your settings.",
                new[] { "FOLLOW", "IGNORE" });
            lp.Index = FrontRoomsQuality.LowPower; lp.DefaultIndex = 0;
            Note(lp, LowPowerNotes);
            list.Add(lp);
        }
        var reset = Get(Key.ResetGraphics, Kind.Action, "RESET GRAPHICS",
            "Puts every graphics row back to this device's default. Press twice to confirm.", new[] { "RESET" });
        reset.Options = new[] { FrontRoomsLanguage.T(ResetArmed ? "AGAIN TO RESET" : "RESET") };
        list.Add(reset);
    }

    // DISPLAY (Red 12-11 18:16, research/display_group.md): the rows edit FrontRoomsDisplay's draft, so a step never switches the
    // screen; APPLY DISPLAY applies it and turns into KEEP THIS DISPLAY? for 20 s. Out of QUALITY, CUSTOM and RESET GRAPHICS, and
    // no row has a default to go back to (DefaultIndex follows Index). Monitor names and sizes are set as they are; the ratios
    // pass through T() as FRAME RATE's numbers do.
    static void DisplayRows(List<Row> list)
    {
        var d = FrontRoomsDisplay.Draft;
        list.Add(Header(Tab.Graphics, "DISPLAY"));
        if (FrontRoomsDisplay.Monitors > 1)
        {
            var monitor = Get(Key.Monitor, Kind.Picker, "MONITOR", "The screen the game shows on.", mono: true);
            monitor.Options = FrontRoomsDisplay.MonitorNames;
            monitor.Notes = FrontRoomsDisplay.MonitorNotes;
            monitor.Index = monitor.DefaultIndex = d.Monitor;
            list.Add(monitor);
        }
        var mode = Get(Key.WindowMode, Kind.Segments, "WINDOW MODE",
            "FULL SCREEN fills the screen edge to edge. WINDOWED is a window you can move and resize.", WindowModeNames);
        mode.Index = mode.DefaultIndex = (int)d.Mode;
        Note(mode, WindowModeNotes);
        list.Add(mode);
        var aspect = Get(Key.AspectRatio, Kind.Segments, "ASPECT RATIO",
            "The picture's shape. Wider shows more at the sides. In full screen, a shape other than the screen's adds black bars.",
            FrontRoomsDisplay.AspectOptions, mono: true);
        aspect.Index = aspect.DefaultIndex = FrontRoomsDisplay.DraftAspectOption;
        aspect.Notes = FrontRoomsDisplay.AspectNotes;
        list.Add(aspect);
        var size = Get(Key.DisplayResolution, Kind.Picker, "RESOLUTION",
            "The pixels sent to the screen. Below its own size everything, text too, is scaled up and softer; for more frames, use RENDER RESOLUTION.",
            mono: true);
        size.Options = FrontRoomsDisplay.ResolutionList;
        size.Notes = FrontRoomsDisplay.ResolutionNotes;
        size.Index = size.DefaultIndex = FrontRoomsDisplay.DraftSizeIndex;
        list.Add(size);
        var phase = FrontRoomsDisplay.Phase;
        var asking = phase == FrontRoomsDisplay.State.Asking;
        var apply = Get(Key.ApplyDisplay, Kind.Action, asking ? "KEEP THIS DISPLAY?" : "APPLY DISPLAY",
            "Display changes wait here until you apply them. Then you have 20 seconds to keep them, or they go back.",
            asking ? KeepNames : phase == FrontRoomsDisplay.State.Applying ? ApplyingNames : ApplyNames);
        apply.Index = apply.DefaultIndex = asking ? FrontRoomsDisplay.Answer : 0;
        if (asking) apply.Notes = FrontRoomsDisplay.CountdownNote;
        list.Add(apply);
    }

    static void Comfort(List<Row> list)
    {
        var cm = Get(Key.CameraMotion, Kind.Slider, "CAMERA MOTION",
            "How much close-ups, shakes and dips move the camera. OFF keeps the view still; everything still happens.",
            Percents(MotionStops, true), MotionStops);
        cm.Index = IndexOf(MotionStops, FrontRoomsSettings.CameraMotionPercent);
        cm.DefaultIndex = Handheld && FrontRoomsHandheld.OsReduceMotion ? 0 : MotionStops.Length - 1;
        Note(cm, MotionNotes);
        list.Add(cm);
        var rf = Get(Key.ReduceFlashing, Kind.Switch, "REDUCE FLASHING", FrontRoomsPhone.Exists
            ? "Lamp strobes become soft dips, dead tubes stop blinking and the phone's low warning dims smoothly. It reduces flashing; some bright changes remain."
            : "Lamp strobes become soft dips and dead tubes stop blinking. It reduces flashing; some bright changes remain.", OffOn);
        rf.Index = FrontRoomsSettings.ReduceFlashing ? 1 : 0; rf.DefaultIndex = 0;
        Note(rf, FlashingNotes);
        list.Add(rf);
        if (FrontRoomsPhone.Exists) PhoneLook(list);
    }

    // The in-game phone's look (IA section 8): the same rows on desktop, iPhone, iPad and both Duo displays.
    static void PhoneLook(List<Row> list)
    {
        list.Add(Header(Tab.Comfort, "PHONE"));
        PhoneTextRow(list);
        var screen = Get(Key.PhoneScreen, Kind.Segments, "PHONE SCREEN",
            "AUTO turns the screen dark when the room's lamps are off. LIGHT or DARK keeps one look in every room.", PhoneScreenNames);
        screen.Index = (int)FrontRoomsSettings.PhoneScreen; screen.DefaultIndex = 0;
        Note(screen, PhoneScreenNotes);
        list.Add(PhonePictured(screen, FrontRoomsPhonePage.Map));
        var reduce = Get(Key.PhoneReduce, Kind.Switch, "REDUCE SCREEN EFFECTS",
            "Takes the glare off the phone's screen. The low-battery warning is one soft dim, the charging bar stands still and the screen fades between light and dark.", OffOn);
        reduce.Index = FrontRoomsSettings.PhoneReduceEffects ? 1 : 0; reduce.DefaultIndex = 0;
        Note(reduce, PhoneReduceNotes);
        // No picture (Q-a, 2026-12-04): its effects live on the 3D handset only, which no preview draws, so a picture would never
        // change. A plain row on every platform: no column, no peek, no TAP HERE.
        list.Add(reduce);
    }

    static void PhoneTextRow(List<Row> list)
    {
        ReadPhoneSteps();
        // One size on this screen: the row is hidden, never greyed (IA section 1).
        if (phoneStops.Length < 2) return;
        var large = phoneLargeFrom > 0;
        var r = Get(Key.PhoneTextSize, large && phoneStops.Length == 2 ? Kind.Segments : Kind.Slider, "PHONE TEXT SIZE",
            large ? "Makes the phone's words larger. LARGE doubles the letters, so half as many lines fit. Long pages scroll."
                : "Makes the phone's screen and everything on it larger. Long pages scroll.", phoneOptions, phoneStops);
        r.Index = PhoneStepIndex(FrontRoomsSettings.PhoneTextPercent);
        r.DefaultIndex = PhoneStepIndex(FrontRoomsSettings.PhoneTextDefault);
        Note(r, phoneStepNotes);
        list.Add(PhonePictured(r, FrontRoomsPhonePage.Notes));
    }

    // PHONE TEXT SIZE's choices on this screen in this language (IA sections 8.2 and 8.7): the phone's single-type steps, then
    // LARGE from the step where its type doubles (FrontRoomsPhoneView.DoubleTypeStep), stored as 200 so it stays LARGE on any
    // screen and in any language. TextSteps measures and allocates and a sheet asks for rows every frame, so it is asked when
    // the screen or the language changes, and once a second besides.
    static int phoneStepsW, phoneStepsH, phoneLargeFrom;
    static Rect phoneStepsSafe;
    static FrontRoomsLanguage.Language phoneStepsLanguage;
    static float phoneStepsAt = float.NegativeInfinity;
    static int[] phoneStops = new int[0];
    static string[] phoneOptions = new string[0], phoneStepNotes = new string[0];

    static void ReadPhoneSteps()
    {
        var now = Time.unscaledTime;
        if (Screen.width == phoneStepsW && Screen.height == phoneStepsH && Screen.safeArea == phoneStepsSafe
            && FrontRoomsLanguage.Current == phoneStepsLanguage && now - phoneStepsAt < 1f) return;
        phoneStepsW = Screen.width;
        phoneStepsH = Screen.height;
        phoneStepsSafe = Screen.safeArea;
        phoneStepsLanguage = FrontRoomsLanguage.Current;
        phoneStepsAt = now;
        var large = FrontRoomsPhoneView.DoubleTypeStep;
        var single = Array.FindAll(FrontRoomsPhoneView.TextSteps(), s => large <= 0 || s < large);
        var n = single.Length + (large > 0 ? 1 : 0);
        phoneLargeFrom = large;
        phoneStops = new int[n];
        phoneOptions = new string[n];
        phoneStepNotes = new string[n];
        for (var i = 0; i < single.Length; i++)
        {
            phoneStops[i] = single[i];
            phoneOptions[i] = single[i] + "%";
            phoneStepNotes[i] = i == 0 ? "STANDARD" : i == n - 1 && single[i] == 200 ? "DOUBLE" : "";
        }
        if (large <= 0) return;
        phoneStops[n - 1] = 200;
        phoneOptions[n - 1] = "LARGE";
        phoneStepNotes[n - 1] = "5 LINES";
        if (n != 2) return;
        // STANDARD and LARGE alone, as on every iPhone: two named segments.
        phoneOptions[0] = "STANDARD";
        phoneStepNotes[0] = "10 LINES";
    }

    // Where a value stands on this screen: LARGE at or above the step where the type doubles, else the largest single step not
    // above it (the stored value is kept for a screen or language that offers more).
    static int PhoneStepIndex(int percent)
    {
        var singles = phoneStops.Length;
        if (phoneLargeFrom > 0)
        {
            if (percent >= phoneLargeFrom) return singles - 1;
            singles--;
        }
        var best = 0;
        for (var i = 1; i < singles; i++) if (phoneStops[i] <= percent) best = i;
        return best;
    }

    // A phone row's picture: the desktop sheet's column and peek, and the touch sheet's once it sets TouchPhonePreview.
    static Row PhonePictured(Row r, FrontRoomsPhonePage page)
    {
        r.PhonePage = page;
        r.Visual = !Handheld || TouchPhonePreview;
        return r;
    }

    // RAISE PHONE (IA section 8): the words name the raise control in hand; on a handheld in touch, the swipes of A78 (交互设计's
    // GESTURE_SPEC section 7; Red, 2026-12-05 00:39: TOGGLE and HOLD keep their meaning, HOLD holds by the thumb that brought it).
    static Row RaiseRow()
    {
        var scheme = SchemeInUse;
        var explain = scheme == Scheme.Touch
            ? "TOGGLE: swipe in from the right edge to bring the phone, push it right to put it aside. HOLD: it stays up only while your thumb holds it in."
            : FrontRoomsLanguage.F("TOGGLE: {0} raises the phone, {0} again lowers it. HOLD: it stays up only while you hold {0}.",
                scheme == Scheme.Pad ? FrontRoomsPhone.PadName : FrontRoomsPhone.KeyName);
        var r = Get(Key.RaisePhone, Kind.Segments, "RAISE PHONE", explain, RaiseNames);
        r.Index = FrontRoomsSettings.PhoneHoldToRaise ? 1 : 0; r.DefaultIndex = 0;
        Note(r, RaiseNotes);
        return r;
    }

    // PHONE HINTS (IA section 8, 教程设计's PH12): the key hints 交互设计 draws beside the raised phone with a keyboard or a pad
    // (N30). As STICK HINTS it keeps no value of this line's: it reads and writes 交互设计's learned flags (FrontRoomsPhoneHints,
    // phone CONTRACT section 4), which save at once. No preview, presets never touch it, a reset gives the hints back (ON).
    // On a handheld it also reaches A78's touch marks (the groove at the right edge, PUT AWAY on the plastic; 交互设计's L2-L3,
    // Red's first-time cues, 2026-12-05 00:39), so its words say so there.
    static Row PhoneHintsRow()
    {
        var r = Get(Key.PhoneHints, Kind.Switch, "PHONE HINTS",
            Handheld ? "Words beside the raised phone that name its keys, when you play with a keyboard or a pad. On touch, the marks that show where the phone comes back and how to put it away. ON shows them again."
                     : "Words beside the raised phone that name its keys, when you play with a keyboard or a pad. ON shows them again.", OffOn);
        r.Index = FrontRoomsPhoneHints.PhoneHintsOn ? 1 : 0; r.DefaultIndex = 1;
        Note(r, PhoneHintNotes);
        return r;
    }

    // PHONE BY TAP (A78 on touch; Red, 2026-12-05 00:39, 交互设计's question 3): with it on, the groove at the right edge is drawn
    // always, a tap on it brings the phone and a tap on the phone's plastic puts it away (the same timed moves as a key).
    // Off by default; a touch row only (FrontRoomsSettings.TouchPhoneByTap, read by 交互设计's touch layer).
    static Row PhoneByTapRow()
    {
        var r = Get(Key.PhoneByTap, Kind.Switch, "PHONE BY TAP",
            "A tap on the groove at the right edge brings the phone; a tap on its plastic puts it away.", OffOn);
        r.Index = FrontRoomsSettings.TouchPhoneByTap ? 1 : 0; r.DefaultIndex = 0;
        return r;
    }

    static Row KeyRow(Key key, string label, string keys, string explain)
    {
        var r = Get(key, Kind.Keys, label, explain, new[] { keys }, mono: true);
        r.Index = r.DefaultIndex = 0;
        return r;
    }

    /// <summary>The KEYBOARD &amp; MOUSE row's keycaps: the walk, SPRINT, SLOW and USE as bound now, '|' between them (the
    /// desktop sheet's PreviewBinds follow this order).</summary>
    static string KeyPreview()
    {
        var binds = new[] { FrontRoomsInput.Bind.Forward, FrontRoomsInput.Bind.Left, FrontRoomsInput.Bind.Back, FrontRoomsInput.Bind.Right, FrontRoomsInput.Bind.Sprint, FrontRoomsInput.Bind.Slow, FrontRoomsInput.Bind.Use };
        var names = new string[binds.Length];
        for (var i = 0; i < binds.Length; i++) names[i] = FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(binds[i]));
        return string.Join("|", names);
    }

    /// <summary>The CONTROLLER row's caps (2026-10-31): USE, SPRINT, BACK, ZOOM, SLOW and PHONE as bound now, named as the pad in
    /// hand prints them (with the defaults A LS B RT LT Y; CROSS L3 CIRCLE R2 L2 TRIANGLE on PlayStation: SPRINT is the left
    /// stick's click since 2026-12-20), '|' between them (the desktop sheet's preview follows FrontRoomsInput.PadBinds' order).</summary>
    static string PadPreview()
    {
        var binds = FrontRoomsInput.PadBinds;
        var names = new string[binds.Length];
        for (var i = 0; i < binds.Length; i++) names[i] = FrontRoomsInput.ControlName(binds[i]);
        return string.Join("|", names);
    }

    /// <summary>A row that opens a second-level page; <paramref name="preview"/> names the keys it shows, as keycaps ('|' between them).</summary>
    static Row PageRow(Key key, string label, string explain, string preview)
    {
        var r = Get(key, Kind.Page, label, explain, new[] { preview }, mono: true);
        r.Index = r.DefaultIndex = 0;
        return r;
    }

    static void Controls(List<Row> list)
    {
        if (!Handheld)
        {
            // The PAUSED card's legend became this tab (Red, 2026-10-24); the keys are said once, on the map, a second-level
            // page (Red, 2026-10-29: "mapping graph", CONTROLS' second level). HOLD E is the BREAK GLASS row.
            list.Add(Header(Tab.Controls, "KEYS"));
            var keys = PageRow(Key.KeyMap, "KEYBOARD & MOUSE", "Every key and button the game uses, drawn on a keyboard and a mouse. Choose one to read what it does, or to change its key.", KeyPreview());
            // CONTROLLER beside it (2026-10-31): the pad's map and remap, with the keyboard page's rules.
            var pads = PageRow(Key.PadMap, "CONTROLLER", "Every button and stick the game uses, drawn on a controller. Choose one to read what it does, or to change its button.", PadPreview());
            // The scheme in hand first (Red, 2026-11-01: "手柄相关的建委mapping默认排在最上方默认第一个选择的选项"), in the order
            // the sheet latched when the list was entered, so a row never moves under the focus or the pointer.
            list.Add(FirstScheme == Scheme.Pad ? pads : keys);
            list.Add(FirstScheme == Scheme.Pad ? keys : pads);
            // CONTROLLER TYPE under the maps (Red 12-11, research §5 item 17): the names both maps and every prompt use.
            list.Add(PadTypeRow());
            // SPRINT and SLOW (Red 12-11, research §5 items 7 and 4): HOLD or TOGGLE, before the other holds (BREAK GLASS, RAISE
            // PHONE); their words name the control in hand, as BREAK GLASS's do.
            list.Add(SprintModeRow(FrontRoomsInput.PadInUse));
            list.Add(SlowModeRow(FrontRoomsInput.PadInUse));
            // The USE control in hand as the player bound it: its key (KEYBOARD & MOUSE), or with a pad in use its button
            // (CONTROLLER): HOLD A / TAP A.
            var use = FrontRoomsInput.PadInUse ? FrontRoomsInput.ControlName(FrontRoomsInput.Bind.PadUse) : FrontRoomsInput.UseKey;
            var bg = Get(Key.BreakGlass, Kind.Segments, "BREAK GLASS",
                FrontRoomsLanguage.F("HOLD keeps {0} down to break a pane. TAP banks a little progress per tap, never faster than holding.", use),
                new[] { FrontRoomsLanguage.F("HOLD {0}", use), FrontRoomsLanguage.F("TAP {0}", use) });
            bg.Index = FrontRoomsSettings.TapToBreak ? 1 : 0; bg.DefaultIndex = 0;
            Note(bg, BreakGlassNotes);
            list.Add(bg);
            if (FrontRoomsPhone.Exists) { list.Add(RaiseRow()); list.Add(PhoneHintsRow()); }
            // LOOK (Red 12-11: the 12-09 research's top three desktop gaps; IA.md's P2 rows): the mouse's and the right stick's speed
            // and direction, the pair of the device in hand first, as the maps above. Handhelds keep LOOK SPEED and INVERT LOOK.
            list.Add(Header(Tab.Controls, "LOOK"));
            // Then the controller's response and dead zone after its pair (12-11, research §5 items 8 and 16), and VERTICAL LOOK, which
            // both devices share, last.
            if (FirstScheme == Scheme.Pad)
            {
                list.Add(PadLookSpeedRow()); list.Add(InvertPadRow()); list.Add(PadResponseRow()); list.Add(PadDeadZoneRow());
                list.Add(MouseSensitivityRow()); list.Add(InvertMouseRow());
            }
            else
            {
                list.Add(MouseSensitivityRow()); list.Add(InvertMouseRow());
                list.Add(PadLookSpeedRow()); list.Add(InvertPadRow()); list.Add(PadResponseRow()); list.Add(PadDeadZoneRow());
            }
            list.Add(VerticalLookRow());
            // HAPTICS (12-11, research §5 item 15): a pad's rumble on the world's moments, as the touch sheet's GAMEPLAY haptics; not
            // in a browser, where Unity drives no pad's motors.
            if (Application.platform != RuntimePlatform.WebGLPlayer)
            {
                list.Add(Header(Tab.Controls, "HAPTICS"));
                var rumble = Get(Key.PadRumble, Kind.Switch, "CONTROLLER VIBRATION",
                    "A controller in hand rumbles for doors, glass, being seen and being caught. Some controllers on a Mac do not rumble.", OffOn);
                rumble.Index = FrontRoomsSettings.PadRumble ? 1 : 0; rumble.DefaultIndex = 1;
                list.Add(rumble);
                var strength = Get(Key.PadRumbleStrength, Kind.Slider, "VIBRATION STRENGTH",
                    "How hard the controller rumbles.", Percents(FrontRoomsSettings.PadRumbleStops, false), FrontRoomsSettings.PadRumbleStops);
                strength.Index = IndexOf(FrontRoomsSettings.PadRumbleStops, FrontRoomsSettings.PadRumblePercent);
                strength.DefaultIndex = IndexOf(FrontRoomsSettings.PadRumbleStops, 100);
                list.Add(strength);
            }
            return;
        }
        // The scheme in hand first on a handheld too (Red, 2026-11-01; "这部分如果使用的是键盘，也应该是一样的"): a pad's or a
        // keyboard's own list heads the tab while it was the scheme in use as the list was entered. Touch keeps GESTURES first.
        gaitListed = false;
        if (FirstScheme == Scheme.Pad) PadList(list); else if (FirstScheme == Scheme.Keyboard) KeyList(list);
        // The phone's PAUSED legend lives here now (Red, 2026-10-24: the pause is this sheet). PAST THE RING · RUN and
        // HOLD USE · BREAK GLASS are the RUN and BREAK GLASS rows below, so only the other four, and A78's phone swipe, are named here.
        list.Add(Header(Tab.Controls, "GESTURES"));
        list.Add(KeyRow(Key.GestureMove, "MOVE", "STICK", "Push the stick to walk; past its ring you run."));
        list.Add(KeyRow(Key.GestureLook, "LOOK", "DRAG", "Drag on the look side of the screen to turn your head."));
        list.Add(KeyRow(Key.GestureSlow, FrontRooms3DGame.BodyDoorsActive ? "SLOW · QUIET STEPS" : "SLOW · UNHEARD", "INSIDE THE RING", FrontRooms3DGame.BodyDoorsActive ? "Slow footsteps are not heard. Doors still make a sound." : "Keep the stick inside its ring: you walk slowly, and slow steps are not heard."));
        list.Add(KeyRow(Key.GestureUse, FrontRooms3DGame.BodyDoorsActive ? "DOORS" : "USE · DOOR", FrontRooms3DGame.BodyDoorsActive ? "BODY" : "USE", FrontRooms3DGame.BodyDoorsActive ? "Walk into a door to push it. Turn, aim at the door and step back to pull it shut. USE only unlocks." : "Tap USE, or the door itself, to open it."));
        if (FrontRoomsPhone.Exists)
            list.Add(KeyRow(Key.GesturePhone, "PHONE", "SWIPE", "Swipe in from the right edge to bring the phone. Push it to the right to put it aside."));
        list.Add(Header(Tab.Controls, "LOOK"));
        var ls = Get(Key.LookSpeed, Kind.Slider, "LOOK SPEED",
            "How far the view turns for each point you drag. 100% turns 0.20° per point.", Percents(LookStops, false), LookStops);
        ls.Index = IndexOf(LookStops, FrontRoomsSettings.TouchLookSpeedPercent); ls.DefaultIndex = 2;
        Note(ls, LookNotes);
        list.Add(ls);
        var il = Get(Key.InvertLook, Kind.Switch, "INVERT LOOK", "Dragging up looks down.", OffOn);
        il.Index = FrontRoomsSettings.TouchInvertLook ? 1 : 0; il.DefaultIndex = 0;
        Note(il, InvertNotes);
        list.Add(il);
        // VERTICAL LOOK (12-11): the drag's up and down, and a connected pad's and mouse's, against left and right.
        list.Add(VerticalLookRow());
        var gy = Get(Key.GyroLook, Kind.Segments, "GYRO LOOK",
            "Turn by tilting the phone: only while a finger is on the screen, or always.", new[] { "OFF", "WHILE TOUCHING", "ALWAYS" });
        gy.Index = FrontRoomsSettings.TouchGyroMode; gy.DefaultIndex = 0;
        Note(gy, GyroNotes);
        list.Add(gy);
        // GYRO SPEED (12-11, research §5 item 16): the gyro's turn against the phone's own; it acts while GYRO LOOK is on.
        list.Add(GyroSpeedRow());
        list.Add(Header(Tab.Controls, "MOVE"));
        var st = Get(Key.Stick, Kind.Segments, "STICK",
            "FLOATING starts the stick where your thumb lands; FIXED keeps it in one place.", new[] { "FLOATING", "FIXED" });
        st.Index = FrontRoomsSettings.TouchFloatingStick ? 0 : 1; st.DefaultIndex = 0;
        Note(st, StickNotes);
        list.Add(st);
        var run = Get(Key.Run, Kind.Segments, "RUN",
            "STICK: push past the ring to run. BUTTON: a RUN button above the stick.", new[] { "STICK", "BUTTON" });
        run.Index = FrontRoomsSettings.TouchSprintSocket ? 0 : 1; run.DefaultIndex = 0;
        Note(run, RunNotes);
        list.Add(run);
        var bg2 = Get(Key.BreakGlass, Kind.Segments, "BREAK GLASS",
            "HOLD keeps USE down to break a pane. TAP banks a little progress per tap, never faster than holding.", new[] { "HOLD USE", "TAP USE" });
        bg2.Index = FrontRoomsSettings.TapToBreak ? 1 : 0; bg2.DefaultIndex = 0;
        Note(bg2, BreakGlassNotes);
        list.Add(bg2);
        if (FrontRoomsPhone.Exists) { list.Add(RaiseRow()); list.Add(PhoneByTapRow()); }
        var hints = Get(Key.StickHints, Kind.Switch, "STICK HINTS",
            "Words on the stick that teach the walk and the run. ON shows them again.", OffOn);
        hints.Index = FrontRoomsTouchControls.StickHintsOn ? 1 : 0; hints.DefaultIndex = 1;
        Note(hints, HintNotes);
        list.Add(hints);
        // After STICK HINTS: the phone's hints follow the input in hand, so a keyboard or a pad on an iPhone or iPad gets them.
        if (FrontRoomsPhone.Exists) list.Add(PhoneHintsRow());
        list.Add(Header(Tab.Controls, "LAYOUT"));
        var size = Get(Key.ControlsSize, Kind.Slider, "CONTROLS SIZE",
            "The size of the stick, USE and the buttons.", Percents(SizeStops, false), SizeStops);
        size.Index = IndexOf(SizeStops, FrontRoomsSettings.TouchControlsScalePercent); size.DefaultIndex = 1;
        list.Add(size);
        var op = Get(Key.ControlsOpacity, Kind.Slider, "CONTROLS OPACITY",
            "How solid the empty controls look. A control that carries a word stays solid.", Percents(OpacityStops, false), OpacityStops);
        op.Index = IndexOf(OpacityStops, FrontRoomsSettings.TouchOpacityPercent); op.DefaultIndex = 1;
        list.Add(op);
        // No LEFT-HANDED row since 2026-12-04 (Red, 20:45: the stick is always on the left, the raised phone always at the right).
        if (FrontRoomsHandheld.HapticsSupported)
        {
            list.Add(Header(Tab.Controls, "HAPTICS"));
            var hg = Get(Key.HapticsGameplay, Kind.Switch, "GAMEPLAY", "Vibration for doors, glass, being seen and being caught.", OffOn);
            hg.Index = FrontRoomsSettings.TouchHaptics ? 1 : 0; hg.DefaultIndex = 1;
            list.Add(hg);
            var hc = Get(Key.HapticsControls, Kind.Switch, "CONTROLS", "Vibration for the run click, USE and menu presses.", OffOn);
            hc.Index = FrontRoomsSettings.TouchHapticsControls ? 1 : 0; hc.DefaultIndex = 1;
            list.Add(hc);
            // STRENGTH (12-11, research §5 item 15): how hard both rows' pulses play, 100 % by default.
            var hs = Get(Key.HapticsStrength, Kind.Slider, "STRENGTH", "How hard the phone's vibration plays, for both rows above.",
                Percents(FrontRoomsSettings.PadRumbleStops, false), FrontRoomsSettings.PadRumbleStops);
            hs.Index = IndexOf(FrontRoomsSettings.PadRumbleStops, FrontRoomsSettings.TouchHapticsPercent);
            hs.DefaultIndex = IndexOf(FrontRoomsSettings.PadRumbleStops, 100);
            list.Add(hs);
        }
        // A pad or a keyboard that is in but not first: its list after the touch rows.
        if (FirstScheme != Scheme.Pad && FrontRoomsInput.PadConnected) PadList(list);
        if (FirstScheme != Scheme.Keyboard && UnityEngine.InputSystem.Keyboard.current != null) KeyList(list);
    }

    // A pad's or a keyboard's own list on the touch sheet (2026-11-01: Red's scheme first, three-platform parity): its header
    // with the scheme's state, one row per target whose button is its control as bound (FrontRoomsBindCapture listens), and
    // DEFAULTS. The touch sheet's row types only: a header, Action rows.
    static void PadList(List<Row> list)
    {
        var h = Header(Tab.Controls, "CONTROLLER");
        h.Label = Tagged(FrontRoomsInput.PadConnected ? FrontRoomsInput.FamilyName(FrontRoomsInput.Family) : h.Label, Scheme.Pad);
        list.Add(h);
        // One row that unfolds into the controller's map, the desktop's CONTROLLER drawing (SETTINGS_MOTION.md, E4c: "On the phone
        // the controller fills the 710 pt list"); its callouts change a button as the per-button rows did. DEFAULTS stays under it.
        list.Add(PageRow(Key.PadMap, "CONTROLLER", "Every button and stick the game uses, drawn on a controller. Choose one to read what it does, or to change its button.", PadPreview()));
        list.Add(PadTypeRow());
        // The pad's look on a handheld too (three-platform parity, Red 10-30): the desktop LOOK group's controller pair. LOOK SPEED
        // and INVERT LOOK above stay the touch drag's (and a mouse's).
        list.Add(PadLookSpeedRow());
        list.Add(InvertPadRow());
        list.Add(PadResponseRow());
        list.Add(PadDeadZoneRow());
        GaitRows(list, true);
        list.Add(DefaultsRow(Key.PadDefaults, "Puts every button back to its default. Press twice to confirm."));
    }

    // SPRINT and SLOW once on a handheld (Red 12-11, research §5 items 7 and 4; parity, Red 10-30): in the first of the pad's and
    // the keyboard's lists, so the scheme in hand has them. One value for both devices, as on the desktop.
    static bool gaitListed;

    static void GaitRows(List<Row> list, bool pad)
    {
        if (gaitListed) return;
        gaitListed = true;
        list.Add(SprintModeRow(pad));
        list.Add(SlowModeRow(pad));
    }

    // SPRINT and SLOW (Red 12-11, research/interaction/controls_settings/10_research.md §5 items 7 and 4): a keyboard's and a
    // pad's run and slow walk, HOLD or TOGGLE, HOLD by default so nobody's changes until they choose. Touch keeps its RUN row
    // (BUTTON already toggles) and the stick's ring. FrontRoomsInput.ReadGait has the rules.
    static Row SprintModeRow(bool pad)
    {
        var control = FrontRoomsInput.ControlName(pad ? FrontRoomsInput.Bind.PadSprint : FrontRoomsInput.Bind.Sprint);
        // A stick pressed in (a pad's SPRINT by default since 2026-12-20, Red's new pad layout) reads neither choice: one click runs
        // until the tilt eases off. So with a pad in hand the words say that, and what HOLD and TOGGLE are still for: a keyboard's
        // SPRINT, or a pad's moved to a button, which reads the sentence below as before.
        var click = pad && FrontRoomsInput.IsStickPress(FrontRoomsInput.PathOf(FrontRoomsInput.Bind.PadSprint));
        var r = Get(Key.SprintMode, Kind.Segments, "SPRINT", FrontRoomsLanguage.F(click
            ? "Click {0} as you walk and you run until you ease off. HOLD and TOGGLE are for keys and other buttons."
            : "HOLD: you run while {0} is down. TOGGLE: {0} starts a run; {0} again, or stopping, ends it.", control), GaitNames);
        r.Index = FrontRoomsSettings.SprintToggle ? 1 : 0; r.DefaultIndex = 0;
        Note(r, SprintNotes);
        return r;
    }

    static Row SlowModeRow(bool pad)
    {
        var control = FrontRoomsInput.ControlName(pad ? FrontRoomsInput.Bind.PadSlow : FrontRoomsInput.Bind.Slow);
        var r = Get(Key.SlowMode, Kind.Segments, "SLOW",
            FrontRoomsLanguage.F("HOLD: you walk slowly while {0} is down. TOGGLE: {0} starts the slow walk; {0} again, or a run, ends it.", control), GaitNames);
        r.Index = FrontRoomsSettings.SlowToggle ? 1 : 0; r.DefaultIndex = 0;
        Note(r, SlowNotes);
        return r;
    }

    // The LOOK rows (Red 12-11, research/interaction/controls_settings/10_research.md §5 items 1-3): MOUSE SENSITIVITY and INVERT
    // MOUSE on the desktop; CONTROLLER LOOK SPEED and INVERT CONTROLLER on every platform. Each at 100 % or off by default.
    static Row MouseSensitivityRow()
    {
        var r = Get(Key.MouseSensitivity, Kind.Slider, "MOUSE SENSITIVITY",
            "How far the view turns as you move the mouse. 100% is the game's own speed; lower it to look finely at small things.",
            Percents(FrontRoomsSettings.MouseSensitivityStops, false), FrontRoomsSettings.MouseSensitivityStops);
        r.Index = IndexOf(FrontRoomsSettings.MouseSensitivityStops, FrontRoomsSettings.MouseSensitivityPercent);
        r.DefaultIndex = IndexOf(FrontRoomsSettings.MouseSensitivityStops, 100);
        return r;
    }

    static Row InvertMouseRow()
    {
        var r = Get(Key.InvertMouse, Kind.Switch, "INVERT MOUSE", "Moving the mouse up looks down.", OffOn);
        r.Index = FrontRoomsSettings.InvertMouse ? 1 : 0; r.DefaultIndex = 0;
        Note(r, InvertMouseNotes);
        return r;
    }

    static Row PadLookSpeedRow()
    {
        var r = Get(Key.PadLookSpeed, Kind.Slider, "CONTROLLER LOOK SPEED",
            "How fast the right stick turns the view. 100% turns 160° a second at full tilt.",
            Percents(FrontRoomsSettings.PadLookSpeedStops, false), FrontRoomsSettings.PadLookSpeedStops);
        r.Index = IndexOf(FrontRoomsSettings.PadLookSpeedStops, FrontRoomsSettings.PadLookSpeedPercent);
        r.DefaultIndex = IndexOf(FrontRoomsSettings.PadLookSpeedStops, 100);
        Note(r, PadLookNotes);
        return r;
    }

    // The look's fine tuning (Red 12-11, research/interaction/controls_settings/10_research.md §5 items 8, 9 and 16): each at the
    // game's own feel by default (CURVED, 12 %, 100 %, 1:1), so nothing changes until a player moves it.
    static Row PadResponseRow()
    {
        var r = Get(Key.PadResponse, Kind.Segments, "CONTROLLER RESPONSE",
            "How the right stick's push becomes turning speed. CURVED turns slowly for a small push and fast at full tilt; LINEAR turns in step with the push; PRECISE is slower still for a small push.",
            ResponseNames);
        r.Index = FrontRoomsSettings.PadResponse; r.DefaultIndex = 1;
        Note(r, ResponseNotes);
        return r;
    }

    static Row PadDeadZoneRow()
    {
        var r = Get(Key.PadDeadZone, Kind.Slider, "CONTROLLER DEAD ZONE",
            "How far the sticks move before they count. Raise it if the view drifts on its own; lower it for a lighter touch.",
            Percents(FrontRoomsSettings.PadDeadZoneStops, false), FrontRoomsSettings.PadDeadZoneStops);
        r.Index = IndexOf(FrontRoomsSettings.PadDeadZoneStops, FrontRoomsSettings.PadDeadZonePercent);
        r.DefaultIndex = IndexOf(FrontRoomsSettings.PadDeadZoneStops, 12);
        return r;
    }

    static Row VerticalLookRow()
    {
        var r = Get(Key.VerticalLook, Kind.Slider, "VERTICAL LOOK",
            "How fast the view turns up and down against left and right, with the mouse, a controller or a drag. 100% keeps the game's own balance.",
            Percents(FrontRoomsSettings.VerticalLookStops, false), FrontRoomsSettings.VerticalLookStops);
        r.Index = IndexOf(FrontRoomsSettings.VerticalLookStops, FrontRoomsSettings.VerticalLookPercent);
        r.DefaultIndex = IndexOf(FrontRoomsSettings.VerticalLookStops, 100);
        return r;
    }

    static Row GyroSpeedRow()
    {
        var r = Get(Key.GyroSpeed, Kind.Slider, "GYRO SPEED",
            "How far the view turns as you turn the phone, with GYRO LOOK on. 100% turns it exactly as far as the phone.",
            Percents(FrontRoomsSettings.GyroSpeedStops, false), FrontRoomsSettings.GyroSpeedStops);
        r.Index = IndexOf(FrontRoomsSettings.GyroSpeedStops, FrontRoomsSettings.TouchGyroSpeedPercent);
        r.DefaultIndex = IndexOf(FrontRoomsSettings.GyroSpeedStops, 100);
        Note(r, GyroSpeedNotes);
        return r;
    }

    // CONTROLLER TYPE (Red 12-11, research/interaction/controls_settings/10_research.md §5 item 17): AUTO by default, the pad's
    // own report; a pick names its buttons as that family prints them everywhere (FrontRoomsInput.PickedFamily).
    static Row PadTypeRow()
    {
        var r = Get(Key.PadType, Kind.Segments, "CONTROLLER TYPE",
            "AUTO names the buttons as your controller reports itself. Pick yours if they read wrong: a browser or Steam can show a PlayStation or Nintendo controller as an Xbox one. NINTENDO also confirms with A, on the right.",
            PadTypeNames);
        r.Index = FrontRoomsSettings.PadFamilyPick; r.DefaultIndex = 0;
        return r;
    }

    static Row InvertPadRow()
    {
        var r = Get(Key.InvertPad, Kind.Switch, "INVERT CONTROLLER", "Pushing the right stick up looks down.", OffOn);
        r.Index = FrontRoomsSettings.InvertPad ? 1 : 0; r.DefaultIndex = 0;
        Note(r, InvertPadNotes);
        return r;
    }

    static void KeyList(List<Row> list)
    {
        var h = Header(Tab.Controls, "KEYBOARD");
        h.Label = Tagged(h.Label, Scheme.Keyboard);
        list.Add(h);
        foreach (var b in FrontRoomsInput.Binds) list.Add(BindRow(b, "Choose it, then press the key you want for it. A key another action has asks before it swaps."));
        GaitRows(list, false);
        list.Add(DefaultsRow(Key.KeyDefaults, "Puts every key back to its default. Press twice to confirm."));
    }

    // " · ACTIVE" while its scheme is the one in use, " · CONNECTED" while its device is in and idle (the touch header's line;
    // Red, 2026-11-01: "在一旁应该有一个indicator").
    static string Tagged(string name, Scheme scheme)
    {
        if (SchemeInUse == scheme) return name + " · " + FrontRoomsLanguage.T("ACTIVE");
        var connected = scheme == Scheme.Pad ? FrontRoomsInput.PadConnected : UnityEngine.InputSystem.Keyboard.current != null;
        return connected ? name + " · " + FrontRoomsLanguage.T("CONNECTED") : name;
    }

    static readonly Dictionary<FrontRoomsInput.Bind, Row> bindRows = new Dictionary<FrontRoomsInput.Bind, Row>();

    static Row BindRow(FrontRoomsInput.Bind b, string explain)
    {
        if (!bindRows.TryGetValue(b, out var r)) { r = new Row(); bindRows[b] = r; }
        r.Key = Key.BindRow; r.Kind = Kind.Action; r.Target = b;
        r.Label = FrontRoomsLanguage.T(FrontRoomsKeyMapView.ActionOf(b));
        r.Explain = FrontRoomsLanguage.T(explain);
        // Its button: the control as bound, or the capture's words (an array a frame, as the other rows' options are).
        r.Options = new[] { FrontRoomsBindCapture.CellText(b) };
        r.Index = r.DefaultIndex = 0; r.Cost = 0; r.Visual = false; r.Mono = true; r.Compact = false;
        return r;
    }

    /// <summary>A list's DEFAULTS was pressed once; a second press within 3 s puts its device's controls back.</summary>
    public static float DefaultsArmedUntil = -1f;
    static Key defaultsArmed;
    static bool DefaultsArmed(Key key) => defaultsArmed == key && Time.unscaledTime < DefaultsArmedUntil;

    static Row DefaultsRow(Key key, string explain)
    {
        var r = Get(key, Kind.Action, "DEFAULTS", explain, new[] { "RESET" });
        r.Options = new[] { FrontRoomsLanguage.T(DefaultsArmed(key) ? "AGAIN TO RESET" : "RESET") };
        return r;
    }

    static void Assist(List<Row> list)
    {
        // The first row, so a player lost in a language they cannot read can still find it: last tab, first row (README §7.2).
        if (FrontRoomsLanguage.HasChoice)
        {
            var language = Get(Key.Language, Kind.Language, "LANGUAGE", "The language of the menus, prompts and captions, and of the building's signs and papers.", new[] { FrontRoomsLanguage.Current.OwnName });
            language.Index = language.DefaultIndex = 0;
            list.Add(language);
        }
        var c = Get(Key.Captions, Kind.Switch, "CAPTIONS", "Captions for its steps and the other sounds that matter, with where each one comes from.", OffOn);
        c.Index = FrontRoomsSettings.Captions ? 1 : 0; c.DefaultIndex = 0;
        Note(c, CaptionNotes);
        list.Add(c);
        var rr = Get(Key.RelayReadout, Kind.Switch, "THREAT READOUT", "Shows what hunts you, its state, its distance and its tier, on the HUD. The tier rises as you explore. An assist; off by default.", OffOn);
        rr.Index = FrontRoomsSettings.RelayReadout ? 1 : 0; rr.DefaultIndex = 0;
        Note(rr, ReadoutNotes);
        list.Add(rr);
        // 交互设计 (Red, 2026-12-09: on by default). Shown on every device: a handheld may play with a pad or a mouse, and its line says so.
        var aim = Get(Key.AimAssist, Kind.Switch, "AIM ASSIST",
            "With a mouse or a controller, aiming just beside a small thing, such as a key or a screen, still aims at it. On by default.", OffOn);
        aim.Index = FrontRoomsSettings.AimAssist ? 1 : 0; aim.DefaultIndex = 1;
        Note(aim, AimAssistNotes);
        list.Add(aim);
        if (!FrontRoomsPhone.Exists) return;
        // TR17 (交互设计, 2026-12-17): on by default, the player's own mark on the phone's map
        var arrow = Get(Key.PhoneArrow, Kind.Switch, "PHONE MAP ARROW",
            "Adds an arrow to your room on the phone's map, showing which way you face. On by default.", OffOn);
        arrow.Index = FrontRoomsSettings.PhoneMapArrow ? 1 : 0; arrow.DefaultIndex = 1;
        Note(arrow, PhoneArrowNotes);
        list.Add(PhonePictured(arrow, FrontRoomsPhonePage.Map));
    }

    // ------------------------------------------------------------- changes

    /// <summary>Sets a row to an option or stop (segments, sliders, switches); actions run.</summary>
    public static void Set(Row row, int index)
    {
        if (row == null || row.Kind == Kind.Header || row.Kind == Kind.Meter || row.Kind == Kind.Page) return;
        if (row.Kind == Kind.Action) { Activate(row); return; }
        var n = row.Options != null ? row.Options.Length : 2;
        index = Mathf.Clamp(index, 0, n - 1);
        var stop = row.Stops != null ? row.Stops[index] : index;
        switch (row.Key)
        {
            case Key.Quality: if (index < 4) FrontRoomsQuality.PickPreset((FrontRoomsQuality.Preset)index); break;
            case Key.Resolution: FrontRoomsQuality.SetResolution(index); break;
            case Key.RenderScale: FrontRoomsQuality.SetRenderScale(stop); break;
            case Key.Upscaling: FrontRoomsQuality.SetUpscaling(index); break;
            case Key.FrameRate: FrontRoomsQuality.SetFrameRate(index); break;
            case Key.VSync: FrontRoomsQuality.SetVSync(index); break;
            case Key.SuperResolution: FrontRoomsQuality.SetSuperResolution(index); break;
            case Key.AntiAliasing: FrontRoomsQuality.SetAntiAliasing(index); break;
            case Key.AmbientOcclusion: FrontRoomsQuality.SetAmbientOcclusion(index); break;
            case Key.Shadows: FrontRoomsQuality.SetShadows(index); break;
            case Key.Bloom: FrontRoomsQuality.SetBloom(index); break;
            case Key.Air: FrontRoomsQuality.SetAir(index); break;
            case Key.Hdr: HdrSet?.Invoke(index == 1); break;
            case Key.LowPower: FrontRoomsQuality.SetLowPower(index); break;
            case Key.CameraMotion: FrontRoomsSettings.SetCameraMotion(stop); break;
            case Key.ReduceFlashing: FrontRoomsSettings.SetReduceFlashing(index == 1); break;
            case Key.BreakGlass: FrontRoomsSettings.SetTapToBreak(index == 1); break;
            case Key.LookSpeed: FrontRoomsSettings.SetTouchLookSpeed(stop); break;
            case Key.InvertLook: FrontRoomsSettings.SetTouchInvertLook(index == 1); break;
            case Key.MouseSensitivity: FrontRoomsSettings.SetMouseSensitivity(stop); break;
            case Key.InvertMouse: FrontRoomsSettings.SetInvertMouse(index == 1); break;
            case Key.PadLookSpeed: FrontRoomsSettings.SetPadLookSpeed(stop); break;
            case Key.InvertPad: FrontRoomsSettings.SetInvertPad(index == 1); break;
            case Key.SprintMode: FrontRoomsSettings.SetSprintToggle(index == 1); break;
            case Key.SlowMode: FrontRoomsSettings.SetSlowToggle(index == 1); break;
            case Key.PadDeadZone: FrontRoomsSettings.SetPadDeadZone(stop); break;
            case Key.PadResponse: FrontRoomsSettings.SetPadResponse(index); break;
            case Key.VerticalLook: FrontRoomsSettings.SetVerticalLook(stop); break;
            case Key.GyroSpeed: FrontRoomsSettings.SetTouchGyroSpeed(stop); break;
            case Key.PadType: FrontRoomsSettings.SetPadFamilyPick(index); break;
            case Key.PadRumble: FrontRoomsSettings.SetPadRumble(index == 1); break;
            case Key.PadRumbleStrength: FrontRoomsSettings.SetPadRumbleStrength(stop); break;
            case Key.HapticsStrength: FrontRoomsSettings.SetTouchHapticsStrength(stop); break;
            case Key.GyroLook: FrontRoomsSettings.SetTouchGyro(index); break;
            case Key.Stick: FrontRoomsSettings.SetTouchFloatingStick(index == 0); break;
            case Key.Run: FrontRoomsSettings.SetTouchSprintSocket(index == 0); break;
            case Key.StickHints:
            {
                // ON clears both words, OFF retires both (X2 §3.5).
                var learned = index == 0;
                FrontRoomsTouchControls.SetTaught(true, learned);
                FrontRoomsTouchControls.SetTaught(false, learned);
                break;
            }
            case Key.ControlsSize: FrontRoomsSettings.SetTouchControlsScale(stop); break;
            case Key.ControlsOpacity: FrontRoomsSettings.SetTouchOpacity(stop); break;
            case Key.HapticsGameplay: FrontRoomsSettings.SetTouchHaptics(index == 1); break;
            case Key.HapticsControls: FrontRoomsSettings.SetTouchHapticsControls(index == 1); break;
            case Key.Captions: FrontRoomsSettings.SetCaptions(index == 1); break;
            case Key.RelayReadout: FrontRoomsSettings.SetRelayReadout(index == 1); break;
            case Key.AimAssist: FrontRoomsSettings.SetAimAssist(index == 1); break;
            case Key.PhoneTextSize: FrontRoomsSettings.SetPhoneTextPercent(stop); break;
            case Key.PhoneScreen: FrontRoomsSettings.SetPhoneScreen((FrontRoomsPhoneScreenLook)index); break;
            case Key.PhoneReduce: FrontRoomsSettings.SetPhoneReduceEffects(index == 1); break;
            case Key.RaisePhone: FrontRoomsSettings.SetPhoneHoldToRaise(index == 1); break;
            case Key.PhoneArrow: FrontRoomsSettings.SetPhoneMapArrow(index == 1); break;
            // OFF retires every keyboard and pad hint, ON gives them all back and restarts their 60 s.
            case Key.PhoneHints: FrontRoomsPhoneHints.SetPhoneHintsTaught(index == 0); break;
            case Key.PhoneByTap: FrontRoomsSettings.SetTouchPhoneByTap(index == 1); break;
            // DISPLAY's rows change the draft only; APPLY DISPLAY puts it on screen (12-11).
            case Key.Monitor: FrontRoomsDisplay.SetDraftMonitor(index); break;
            case Key.WindowMode: FrontRoomsDisplay.SetDraftMode(index); break;
            case Key.AspectRatio: FrontRoomsDisplay.SetDraftAspect(index); break;
            case Key.DisplayResolution: FrontRoomsDisplay.SetDraftSize(index); break;
        }
        Changed?.Invoke();
    }

    /// <summary>← → (or a step): one option or stop; switches flip. QUALITY skips CUSTOM.</summary>
    public static void Step(Row row, int direction)
    {
        if (row == null) return;
        switch (row.Kind)
        {
            case Kind.Switch: Set(row, row.Index == 1 ? 0 : 1); return;
            case Kind.Action:
                if (direction == 0) Activate(row);
                // KEEP THIS DISPLAY?: ← → go between KEEP and REVERT (12-11).
                else if (row.Key == Key.ApplyDisplay) FrontRoomsDisplay.ChooseAnswer(direction);
                return;
            case Kind.Segments:
            case Kind.Slider:
            case Kind.Picker:
            {
                var n = row.Options.Length - (row.Key == Key.Quality ? 1 : 0);
                var from = row.Key == Key.Quality && row.Index == 4 ? (int)FrontRoomsQuality.CurrentPreset : row.Index;
                var to = Mathf.Clamp(from + (direction >= 0 ? 1 : -1), 0, n - 1);
                if (to != row.Index) Set(row, to);
                return;
            }
        }
    }

    /// <summary>Enter, Space, a click or a tap on the row itself: switches flip, actions run.</summary>
    public static void Activate(Row row)
    {
        if (row == null) return;
        if (row.Kind == Kind.Switch) { Set(row, row.Index == 1 ? 0 : 1); return; }
        // A bind row listens for its control; a list's DEFAULTS asks, then puts its device's controls back (2026-11-01).
        if (row.Target != null) { FrontRoomsBindCapture.Begin(row.Target.Value); Changed?.Invoke(); return; }
        if (row.Key == Key.PadDefaults || row.Key == Key.KeyDefaults)
        {
            if (DefaultsArmed(row.Key))
            {
                DefaultsArmedUntil = -1f;
                if (row.Key == Key.PadDefaults) FrontRoomsInput.ResetAllPadBinds(); else FrontRoomsInput.ResetAllBinds();
            }
            else { defaultsArmed = row.Key; DefaultsArmedUntil = Time.unscaledTime + 3f; }
            Changed?.Invoke();
            return;
        }
        // APPLY DISPLAY applies the draft; as KEEP THIS DISPLAY? it answers with its focused cell (12-11).
        if (row.Key == Key.ApplyDisplay)
        {
            if (FrontRoomsDisplay.Phase != FrontRoomsDisplay.State.Asking) FrontRoomsDisplay.Apply();
            else if (row.Index == 1) FrontRoomsDisplay.Revert();
            else FrontRoomsDisplay.Keep();
            Changed?.Invoke();
            return;
        }
        if (row.Kind != Kind.Action || row.Key != Key.ResetGraphics) return;
        if (ResetArmed)
        {
            ResetArmedUntil = -1f;
            FrontRoomsQuality.ResetToDefault();
            HdrSet?.Invoke(true);
        }
        else ResetArmedUntil = Time.unscaledTime + 3f;
        Changed?.Invoke();
    }

    /// <summary>Backspace / X: the row back to its default.</summary>
    public static void ResetRow(Row row)
    {
        if (row == null || !row.Changed) return;
        // A bind row: its target back to its default control (one that holds it now takes this one's).
        if (row.Target != null) { FrontRoomsInput.ResetBind(row.Target.Value); Changed?.Invoke(); return; }
        if (row.Key == Key.Quality) { FrontRoomsQuality.PickPreset(FrontRoomsQuality.DefaultPreset); Changed?.Invoke(); return; }
        Set(row, row.DefaultIndex);
    }

    // ------------------------------------------------------------- geometry

    /// <summary>Sizes of the controls, in the sheet's units (desktop px at 1920 × 1080; handheld pt).</summary>
    public struct Metrics
    {
        public float Label, Row, SegH, SegPad, MinCell, SwitchW, SwitchH, Knob, WordGap, Track, TrackGap, ValueW, ThumbW, ThumbH;
    }

    public static readonly Metrics Desktop = new Metrics { Label = 20, Row = 48, SegH = 32, SegPad = 16, MinCell = 48, SwitchW = 48, SwitchH = 24, Knob = 16, WordGap = 12, Track = 240, TrackGap = 16, ValueW = 72, ThumbW = 6, ThumbH = 24 };
    public static readonly Metrics Touch = new Metrics { Label = 17, Row = 44, SegH = 30, SegPad = 12, MinCell = 44, SwitchW = 40, SwitchH = 22, Knob = 14, WordGap = 10, Track = 170, TrackGap = 12, ValueW = 58, ThumbW = 6, ThumbH = 22 };

    // Bayon's advance widths (em), read from Assets/Resources/Fonts/Bayon-Regular.ttf: A–Z, then 0–9.
    static readonly float[] BayonUpper = { .427f, .464f, .453f, .472f, .420f, .421f, .450f, .475f, .210f, .435f, .469f, .397f, .537f, .464f, .457f, .457f, .466f, .482f, .436f, .400f, .460f, .433f, .629f, .404f, .401f, .414f };
    static readonly float[] BayonDigits = { .497f, .210f, .439f, .440f, .451f, .433f, .455f, .442f, .449f, .449f };

    /// <summary>A label's width: Bayon from its own advances, IBM Plex Mono at 0.6 em a character.</summary>
    public static float TextWidth(string s, float size, bool mono)
    {
        if (string.IsNullOrEmpty(s)) return 0f;
        if (!FrontRoomsLanguage.IsEnglish) return FrontRoomsLanguage.Measure(s, size, mono);
        if (mono) return s.Length * .6f * size;
        var w = 0f;
        foreach (var c in s)
        {
            if (c >= 'A' && c <= 'Z') w += BayonUpper[c - 'A'];
            else if (c >= '0' && c <= '9') w += BayonDigits[c - '0'];
            else if (c == ' ') w += .26f;
            else if (c == '-') w += .303f;
            else w += .45f;
        }
        return w * size;
    }

    /// <summary>A segment cell's width: its label plus padding, never under the minimum target. RESOLUTION's cells also hold its
    /// drawn-pixel note with 2 px a side (平面视觉 12-11: a note fits its own cell less 4 px; "2560×1600" is 64.8 px in Plex Mono 12 and
    /// about 87 px in a CJK face at its floor, wider than AUTO or FIXED in every language), both at the note's width, so the pair holds
    /// still as the choice moves.</summary>
    public static float CellWidth(Row row, int i, Metrics m)
    {
        var w = Mathf.Max(m.MinCell, Mathf.Ceil(TextWidth(row.Options[i], m.Label, row.Mono)) + 2f * (row.Compact ? Mathf.Round(m.SegPad * .5f) : m.SegPad));
        if (row.Notes == null) return w;
        if (row.Key == Key.Resolution)
        {
            foreach (var note in row.Notes)
                if (!string.IsNullOrEmpty(note)) w = Mathf.Max(w, Mathf.Ceil(TextWidth(note, NotePx(m), true)) + 4f);
        }
        // Every other segment row with choice notes, uncosted and not compact, widens a cell for its own note (交互设计 and
        // localization's width pass 12-11: CONTROLLER RESPONSE's notes overlapped in zh-Hans / ko / ja, SPRINT and SLOW's sat 5 px
        // apart). Costed rows keep cells whose notes were cut to fit, since a costed control past ~419 px hides FRAME COST; the
        // compact handheld QUALITY and FRAME RATE keep theirs.
        // Neighbouring notes stand one em of their own face apart (平面视觉 12-11): ko 정밀 조준 / 초정밀 조준 at 4 px read as one phrase,
        // their own word space being about 8 px.
        else if (row.Kind == Kind.Segments && row.Cost == 0 && !row.Compact && i < row.Notes.Length && !string.IsNullOrEmpty(row.Notes[i]))
            w = Mathf.Max(w, Mathf.Ceil(TextWidth(row.Notes[i], NotePx(m), true)) + 2f * NoteMargin(m));
        return w;
    }

    // A note's margin each side of its cell: half its drawn size, never under 2 px (desktop Plex 12: 6 px; a CJK gothic at its 16 px
    // floor: 8 px; touch Plex 11: 5.5 pt, CJK 12 pt phone / 13 pt tablet: 6 / 6.5 pt).
    static float NoteMargin(Metrics m) => Mathf.Max(2f, NoteDrawnPx(m) * .5f);

    // The size a note draws at: the sheet's note size, raised to the language's small-text floor where it swaps Plex Mono for its own
    // gothic (16 px desktop, 12 pt phone, 13 pt tablet; keep in step with FrontRoomsLanguage.MetaFloor).
    static float NoteDrawnPx(Metrics m)
    {
        var px = NotePx(m);
        if (FrontRoomsLanguage.Current == null || FrontRoomsLanguage.Current.MetaFace == null) return px;
        return Mathf.Max(px, FrontRoomsHandheld.Active ? (FrontRoomsHandheld.IsTablet ? 13f : 12f) : 16f);
    }

    // The size each sheet draws its second line's notes at: the desktop sheet's NoteSize 12, the touch sheet's 11 (12-11).
    static float NotePx(Metrics m) => Mathf.Approximately(m.Label, Desktop.Label) ? 12f : 11f;

    /// <summary>The control's width (it sits against the row's right edge).</summary>
    public static float ControlWidth(Row row, Metrics m)
    {
        switch (row.Kind)
        {
            case Kind.Switch: return m.SwitchW + m.WordGap + TextWidth(FrontRoomsLanguage.T("OFF"), m.Label, false);
            case Kind.Segments:
            {
                var w = 0f;
                for (var i = 0; i < row.Options.Length; i++) w += CellWidth(row, i, m);
                return w;
            }
            case Kind.Slider: return m.Track + m.TrackGap + m.ValueW;
            // KEEP THIS DISPLAY?'s two answers (12-11): a cell each, as a segment row's.
            case Kind.Action when row.Options != null && row.Options.Length > 1:
            {
                var w = 0f;
                for (var i = 0; i < row.Options.Length; i++) w += CellWidth(row, i, m);
                return w;
            }
            // APPLY DISPLAY keeps one width through APPLY and APPLYING, so its cell does not jump as it lands (12-11 review).
            case Kind.Action when row.Key == Key.ApplyDisplay:
                return Mathf.Ceil(Mathf.Max(TextWidth(FrontRoomsLanguage.T("APPLY"), m.Label, row.Mono), TextWidth(FrontRoomsLanguage.T("APPLYING"), m.Label, row.Mono))) + 2f * m.SegPad;
            // A bind row's button is set in IBM Plex Mono (2026-11-01: a control's name, as the GESTURES rows'), RESET in Bayon.
            case Kind.Action: return Mathf.Ceil(TextWidth(row.ValueText, m.Label, row.Mono)) + 2f * m.SegPad;
            // ‹ value ›: square chevron cells, the segments' height, either side of the value (12-11).
            case Kind.Picker: return 2f * m.SegH + PickerCell(row, m);
            default: return 0f;
        }
    }

    /// <summary>A picker's value cell: as wide as its widest option, with the segments' padding (12-11).</summary>
    public static float PickerCell(Row row, Metrics m)
    {
        var widest = 0f;
        if (row.Options != null) foreach (var o in row.Options) widest = Mathf.Max(widest, TextWidth(o, m.Label, row.Mono));
        return Mathf.Max(m.MinCell, Mathf.Ceil(widest) + 2f * m.SegPad);
    }

    /// <summary>A picker's step under x (x from the row's right edge): -1 on ‹, +1 on › or on the value (a click there steps
    /// forward), 0 off the control.</summary>
    public static int PickerAt(Row row, float fromRight, Metrics m)
    {
        if (row.Kind != Kind.Picker || fromRight < 0f) return 0;
        var value = PickerCell(row, m);
        if (fromRight < m.SegH + value) return 1;
        return fromRight < 2f * m.SegH + value ? -1 : 0;
    }

    /// <summary>The segment under x (x measured from the row's right edge, leftwards positive), or -1.</summary>
    public static int SegmentAt(Row row, float fromRight, Metrics m)
    {
        if (row.Kind != Kind.Segments) return -1;
        var right = 0f;
        for (var i = row.Options.Length - 1; i >= 0; i--)
        {
            var w = CellWidth(row, i, m);
            if (fromRight >= right && fromRight < right + w) return i;
            right += w;
        }
        return -1;
    }

    /// <summary>The slider track's span, measured from the row's right edge (start is the far, low end).</summary>
    public static void TrackSpan(Metrics m, out float lowFromRight, out float highFromRight)
    {
        highFromRight = m.ValueW + m.TrackGap;
        lowFromRight = highFromRight + m.Track;
    }

    /// <summary>Where a stop sits along the track (0 at the low end, 1 at the high end): by step, so one press is one equal move
    /// whatever the values (平面视觉 VL583, 12-11: MOUSE SENSITIVITY's 150 → 200 % stood twice as far as its other steps and its
    /// 100 % at 43 % of the track; by step it sits at the middle, over CONTROLLER LOOK SPEED's). Evenly spaced stops sit as they
    /// did; the value label gives the number.</summary>
    public static float StopPosition(Row row, int i)
    {
        if (row.Stops == null || row.Stops.Length < 2) return 0f;
        return Mathf.Clamp(i, 0, row.Stops.Length - 1) / (float)(row.Stops.Length - 1);
    }

    /// <summary>The stop nearest to x on the track (x from the row's right edge), or -1 when x is off the track.</summary>
    public static int StopAt(Row row, float fromRight, Metrics m, float slop)
    {
        if (row.Kind != Kind.Slider) return -1;
        TrackSpan(m, out var low, out var high);
        if (fromRight > low + slop || fromRight < high - slop) return -1;
        var t = Mathf.Clamp01((low - fromRight) / Mathf.Max(1f, low - high));
        var best = 0;
        for (var i = 1; i < row.Stops.Length; i++) if (Mathf.Abs(StopPosition(row, i) - t) < Mathf.Abs(StopPosition(row, best) - t)) best = i;
        return best;
    }
}
