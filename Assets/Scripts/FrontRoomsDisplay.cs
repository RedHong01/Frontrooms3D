using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// DISPLAY: the desktop's screen settings, the first group of GRAPHICS (Red, 2026-12-11 18:16: 「同时目前应该分辨率上我也需要你在
/// 游戏里按照3A游戏去给不同的分辨率选择，画面比例选择等，目前的游戏分辨率设置没有真正的分辨率只是单纯的预设。」). Spec: the settings
/// line's research/display_group.md (v1), with the Unity API, AAA menu and project research beside it.
///
/// Mac, Windows and Linux players. In the Editor the rows show and an apply only logs (the Game view does not resize, and no
/// record is written). Handhelds and WebGL have no DISPLAY rows and nothing here runs there (Active).
///
/// The rows edit a draft (monitor, window mode, aspect, size), so stepping RESOLUTION never switches modes on every press.
/// APPLY DISPLAY puts it on screen in one coroutine, then KEEP THIS DISPLAY? waits 20 s (Xbox Accessibility Guideline 116's
/// minimum) and goes back by itself, as it does when the sheet closes unanswered. The game keeps its own versioned record
/// (FrontRooms.Display.*): written on KEEP and when the window changes outside the menu (Option/Alt+Enter, the green button,
/// a drag to another monitor, a resize), and put back once at boot when the screen came up otherwise. Unity's own
/// Screenmanager keys are never written or deleted. FrontRoomsSettingsMenu.Rows() runs every frame, so the rows read only the
/// caches here; the display layout and Screen.resolutions are read in RefreshCaches.
/// </summary>
public static class FrontRoomsDisplay
{
    /// <summary>WINDOW MODE: FULL SCREEN is FullScreenMode.FullScreenWindow (borderless; Unity scales the picture and adds the
    /// bars an aspect needs), WINDOWED a window. Never MaximizedWindow or ExclusiveFullScreen in v1.</summary>
    public enum Mode { FullScreen, Windowed }

    public enum State { Idle, Applying, Asking }

    /// <summary>A screen setup: the monitor (an index into the display layout), the mode, the aspect (an index into
    /// <see cref="Aspects"/>) and the output size in pixels.</summary>
    public struct Setup
    {
        public int Monitor;
        public Mode Mode;
        public int Aspect;
        public int Width, Height;
    }

    /// <summary>ASPECT RATIO's choices. No 4:3: the strip has to stay under the ~419 px that hides FRAME COST.</summary>
    public static readonly string[] Aspects = { "AUTO", "16:9", "16:10", "21:9", "32:9" };
    static readonly float[] Ratios = { 0f, 16f / 9f, 16f / 10f, 21f / 9f, 32f / 9f };
    // The standard heights a list offers at the aspect's width, never above the screen's own size.
    static readonly int[] Heights = { 720, 900, 1080, 1200, 1440, 1600, 1800, 2160, 2880 };
    static readonly char[] WordEnds = { ' ', '-' };
    // Unity's own launch options for the screen; one of them on the command line wins over the record for that launch.
    static readonly string[] LaunchSwitches = { "-screen-width", "-screen-height", "-screen-fullscreen", "-window-mode", "-monitor", "-popupwindow" };
    const int AskSeconds = 20, TitleBar = 40, FloorHeight = 720, PickerChars = 12, RecordVersion = 1;
    // AnswerDelay: the question takes Enter and clicks this long after it shows. FlightLimit: one leg of a flight never takes
    // longer (its waits are bounded at 3 s each), so a flight still open then has stopped.
    const float Settle = 3f, PollSeconds = .5f, AnswerDelay = .4f, FlightLimit = 30f;
    const string Prefix = "FrontRooms.Display.";

    // ------------------------------------------------------------- what the rows read

    /// <summary>The DISPLAY rows and everything here run: a Mac, Windows or Linux player, or the Editor outside its handheld
    /// preview. Never a handheld or a browser (WebGL's canvas follows its page; an iPad's windows are the OS's).</summary>
    public static bool Active => !FrontRoomsHandheld.Active && (Application.isEditor || Application.platform == RuntimePlatform.OSXPlayer
        || Application.platform == RuntimePlatform.WindowsPlayer || Application.platform == RuntimePlatform.LinuxPlayer);

    public static State Phase { get; private set; }
    /// <summary>KEEP THIS DISPLAY?'s focused answer: 0 KEEP, where the question starts, 1 REVERT.</summary>
    public static int Answer { get; private set; }
    /// <summary>Whole seconds before the question goes back by itself.</summary>
    public static int SecondsLeft => Phase == State.Asking ? Mathf.Clamp(Mathf.CeilToInt(askUntil - Time.unscaledTime), 0, AskSeconds) : AskSeconds;
    /// <summary>Moves with every change the rows show (a phase, the countdown's second, a change made outside the menu, new
    /// caches), so the sheet redraws only then.</summary>
    public static int Revision { get; private set; }
    /// <summary>KEEP THIS DISPLAY? takes Enter (A) and clicks only 0.4 s after it shows (12-11 review): the press or click that
    /// applied, doubled, must not answer for a screen not seen yet. ← → and Esc (B) work at once.</summary>
    public static bool AnswerReady => Phase == State.Asking && Time.unscaledTime >= askedAt + AnswerDelay;
    /// <summary>Esc (B) still goes back: on the question, or while an apply lands and no way back was asked for yet. Not during a
    /// revert or the boot's apply, so Esc closes the sheet then (12-11 review).</summary>
    public static bool CanRevert => Phase == State.Asking || Phase == State.Applying && flight == Flight.Apply && !revertWhenLanded;

    /// <summary>The displays connected when the caches were last read; MONITOR shows with two or more.</summary>
    public static int Monitors { get { EnsureCaches(); return layout.Count; } }
    /// <summary>MONITOR's choices: "1 · BUILT-IN", the number and the display's name, cut at a word to keep the control narrow.</summary>
    public static string[] MonitorNames { get { EnsureCaches(); return monitorNames; } }
    /// <summary>MONITOR's notes: each display's own size in pixels, "3456×2234" (a note: U+00D7, no spaces, 平面视觉 12-11).</summary>
    public static string[] MonitorNotes { get { EnsureCaches(); return monitorNotes; } }

    /// <summary>The draft the DISPLAY rows edit: what is on screen until a row changes it; dropped when the sheet closes.</summary>
    public static Setup Draft { get { EnsureDraft(); return draft; } }
    /// <summary>The draft is not what the screen shows (APPLY DISPLAY lights up).</summary>
    public static bool DraftDiffers => drafting && !Same(draft, shown);
    /// <summary>RESOLUTION's choices for the draft's monitor, mode and aspect, ascending: "1920×1080" (U+00D7, no spaces: one form
    /// for a pixel size across the sheet, notes included; 平面视觉 12-11).</summary>
    public static string[] ResolutionList { get { EnsureList(); return sizeNames; } }
    /// <summary>RESOLUTION's notes: NATIVE under the display's own size, nothing under the others.</summary>
    public static string[] ResolutionNotes { get { EnsureList(); return sizeNotes; } }
    /// <summary>The draft's size in <see cref="ResolutionList"/>.</summary>
    public static int DraftSizeIndex { get { EnsureList(); return IndexOfSize(new Vector2Int(draft.Width, draft.Height)); } }

    /// <summary>ASPECT RATIO's notes, one per offered shape: AUTO's is the draft monitor's own shape ("16:10"), the others none.
    /// NATIVE stays on RESOLUTION's note: "16:10 NATIVE" was wider than AUTO's cell (12-11 review).</summary>
    public static string[] AspectNotes { get { BuildAspectOptions(); return aspectNotes; } }

    /// <summary>ASPECT RATIO's choices on the draft's monitor: AUTO, and each shape whose crisp size there is at least 720 px tall
    /// (the monitor's own height if that is lower), plus the shape on screen now so the row always shows where it stands. 32:9 on a
    /// 1920-wide display would leave 1920×540, where the phone's dots fall below their floor (信息设计 VL591, 12-11).</summary>
    public static string[] AspectOptions { get { BuildAspectOptions(); return aspectOptions; } }

    /// <summary>The draft's aspect as an index into <see cref="AspectOptions"/> (the draft keeps an index into <see cref="Aspects"/>).</summary>
    public static int DraftAspectOption
    {
        get
        {
            BuildAspectOptions();
            var i = aspectIds.IndexOf(draft.Aspect);
            return i < 0 ? 0 : i;
        }
    }

    static bool AspectOffered(int aspect, int monitor)
    {
        if (aspect <= 0 || aspect >= Ratios.Length) return aspect == 0;
        if (aspect == shown.Aspect && monitor == shown.Monitor) return true;
        var native = NativeSize(monitor);
        return Crisp(native, Ratios[aspect]).y >= Mathf.Min(FloorHeight, native.y);
    }

    static void BuildAspectOptions()
    {
        EnsureDraft();
        var native = NativeSize(draft.Monitor);
        if (native == aspectNative && draft.Monitor == aspectMonitor && shown.Aspect == aspectShown && shown.Monitor == aspectShownMonitor) return;
        aspectNative = native;
        aspectMonitor = draft.Monitor;
        aspectShown = shown.Aspect;
        aspectShownMonitor = shown.Monitor;
        aspectIds.Clear();
        for (var i = 0; i < Aspects.Length; i++) if (AspectOffered(i, draft.Monitor)) aspectIds.Add(i);
        aspectOptions = new string[aspectIds.Count];
        aspectNotes = new string[aspectIds.Count];
        for (var i = 0; i < aspectIds.Count; i++)
        {
            aspectOptions[i] = Aspects[aspectIds[i]];
            aspectNotes[i] = aspectIds[i] == 0 ? ShapeName(native) : string.Empty;
        }
    }

    /// <summary>KEEP THIS DISPLAY?'s note, "GOES BACK IN 20 S", with two digit places so the centred line holds still as it counts.</summary>
    public static string[] CountdownNote
    {
        get
        {
            var s = SecondsLeft;
            if (s == countdownFor && FrontRoomsLanguage.Current == countdownLanguage) return countdown;
            countdownFor = s;
            countdownLanguage = FrontRoomsLanguage.Current;
            // Padded with a figure space (U+2007), a digit's width in Plex Mono and the CJK gothics, so 9 S keeps the line still
            // (平面视觉 12-11); the sheet swaps in a plain space where the note's face has no figure space.
            countdown[0] = FrontRoomsLanguage.F("GOES BACK IN {0} S", s < 10 ? "\u2007" + s : s.ToString());
            return countdown;
        }
    }

    /// <summary>A display's own size in pixels: the one the window is on from its listed modes (notch-safe), another from its
    /// layout entry (its modes can be read only once the window is on it).</summary>
    public static Vector2Int NativeSize(int i)
    {
        EnsureCaches();
        if (i == current || i < 0 || i >= layout.Count) return currentNative;
        return new Vector2Int(layout[i].width, layout[i].height);
    }

    // ------------------------------------------------------------- caches

    // The displays (Screen.GetDisplayLayout; DisplayInfo.resolutions throws on Mac and Windows players and is never called), the
    // one the window is on, its listed modes (one per width) and its own size.
    static readonly List<DisplayInfo> layout = new List<DisplayInfo>(4);
    // currentInfo is the window's display as the layout lists it; mainSeen the same display as Screen.mainWindowDisplayInfo gave
    // it, which the poll compares with the same call, so the two APIs never have to agree to the pixel.
    static DisplayInfo currentInfo, mainSeen;
    static int current;
    static Vector2Int currentNative;
    static readonly List<Vector2Int> listed = new List<Vector2Int>(48);
    // Each display's work area as last read while the game was windowed, by name and size: a Mac's full-screen window hides its
    // display's menu bar and Dock, and the work area read then is the whole panel below the notch (a2: 2170 px against 2158
    // windowed, more with the Dock), too tall for a window (12-11 review).
    static readonly List<DisplayInfo> windowedAreas = new List<DisplayInfo>(4);
    static bool cached, shownRead;
    static string[] monitorNames = new string[0], monitorNotes = new string[0];

    // What is on screen (in the Editor, what an apply would have put there), the draft the rows edit, the last windowed size.
    static Setup shown, draft;
    static bool drafting;
    static Vector2Int lastWindow;

    // The draft's RESOLUTION list, and what it was made for.
    static readonly List<Vector2Int> sizes = new List<Vector2Int>(24), scratch = new List<Vector2Int>(24);
    static string[] sizeNames = new string[0], sizeNotes = new string[0];
    static Setup listFor;
    static bool listBuilt;
    static FrontRoomsLanguage.Language listLanguage;

    static readonly List<int> aspectIds = new List<int>(5);
    static string[] aspectOptions = new string[0], aspectNotes = new string[0];
    static Vector2Int aspectNative = new Vector2Int(-1, -1);
    static int aspectMonitor = -1, aspectShown = -1, aspectShownMonitor = -1;
    static readonly string[] countdown = { "" };
    static int countdownFor = -1;
    static FrontRoomsLanguage.Language countdownLanguage;

    /// <summary>Reads the displays, the listed modes of the one the window is on and its own size: when the sheet opens, the first
    /// time the GRAPHICS rows are built, and after every apply or change of monitor. Never per frame (both reads allocate).</summary>
    public static void RefreshCaches()
    {
        if (!Active) return;
        cached = true;
        FrontRoomsDisplayRunner.Ensure();
        layout.Clear();
        try { Screen.GetDisplayLayout(layout); }
        catch (Exception e) { layout.Clear(); Log("no display layout here (" + e.GetType().Name + ")"); }
        var main = MainDisplay();
        if (layout.Count == 0) layout.Add(main);
        current = -1;
        for (var i = 0; i < layout.Count && current < 0; i++) if (layout[i].Equals(main)) current = i;
        for (var i = 0; i < layout.Count && current < 0; i++) if (SameDisplay(layout[i], main)) current = i;
        for (var i = 0; i < layout.Count && current < 0; i++) if (layout[i].name == main.name && layout[i].width == main.width && layout[i].height == main.height) current = i;
        if (current < 0) current = 0;
        currentInfo = layout[current];
        mainSeen = main;
        if (ModeNow() == Mode.Windowed) foreach (var d in layout) RememberArea(d);
        ReadListed(main);
        if (monitorNames.Length != layout.Count) { monitorNames = new string[layout.Count]; monitorNotes = new string[layout.Count]; }
        for (var i = 0; i < layout.Count; i++)
        {
            monitorNames[i] = MonitorName(i, layout[i].name);
            monitorNotes[i] = layout[i].width + "\u00d7" + layout[i].height;
        }
        if (!shownRead) { shown = ReadScreen(0); shownRead = true; TrackWindow(); }
        if (drafting && (draft.Monitor < 0 || draft.Monitor >= layout.Count)) draft.Monitor = current;
        listBuilt = false;
        aspectNative = new Vector2Int(-1, -1);
        Revision++;
    }

    static void EnsureCaches()
    {
        if (!cached) RefreshCaches();
    }

    static void EnsureDraft()
    {
        EnsureCaches();
        if (drafting) return;
        drafting = true;
        draft = shown;
        if (draft.Monitor < 0 || draft.Monitor >= layout.Count) draft.Monitor = current;
        listBuilt = false;
    }

    static void EnsureList()
    {
        EnsureDraft();
        if (listBuilt && listFor.Monitor == draft.Monitor && listFor.Mode == draft.Mode && listFor.Aspect == draft.Aspect
            && listLanguage == FrontRoomsLanguage.Current) return;
        BuildList();
        // A list made again (new caches, another monitor's own size) keeps the draft on one of its sizes, so the picker shows it.
        if (sizes.Count > 0 && sizes.IndexOf(new Vector2Int(draft.Width, draft.Height)) < 0)
        {
            var s = sizes[Nearest(sizes, new Vector2Int(draft.Width, draft.Height))];
            draft.Width = s.x;
            draft.Height = s.y;
        }
    }

    static DisplayInfo MainDisplay()
    {
        var main = default(DisplayInfo);
        try { main = Screen.mainWindowDisplayInfo; }
        catch (Exception) { }
        if (main.width > 0 && main.height > 0) return main;
        // No display API here (the Editor on some hosts): the desktop's size stands in for the one display.
        var r = Screen.currentResolution;
        return new DisplayInfo { name = string.Empty, width = r.width, height = r.height, workArea = new RectInt(0, 0, r.width, r.height) };
    }

    // The window's display in the layout when the two APIs do not agree to the field: its name, size and where its work area
    // starts (two identical monitors can differ there; a Dock that hides only moves the work area's far edge).
    static bool SameDisplay(DisplayInfo a, DisplayInfo b) => a.name == b.name && a.width == b.width && a.height == b.height
        && a.workArea.x == b.workArea.x && a.workArea.y == b.workArea.y;

    // The window's display's modes, each size once (Windows lists one per refresh rate). Its own size is the widest, and of that
    // width the shorter height: a notched MacBook lists a taller mode that takes in the notch and is resized when applied (Unity
    // UUM-100357, Won't Fix). Checked against the display's pixels (DisplayInfo is in pixels, a2): a list in points on a Retina
    // panel is scaled up to them, keeping its notch-safe shape; a list wider than them (Windows DSR or VSR, a custom mode, a
    // desktop set below the panel's most) is cut to them, since a borderless window covers the desktop and no more (12-11
    // review: else NATIVE and AUTO's top were a supersampled size at four times the pixels).
    static void ReadListed(DisplayInfo main)
    {
        listed.Clear();
        Resolution[] modes = null;
        try { modes = Screen.resolutions; }
        catch (Exception) { }
        if (modes != null)
            foreach (var m in modes)
                if (m.width > 0 && m.height > 0) AddSize(listed, new Vector2Int(m.width, m.height));
        var widest = 0;
        foreach (var s in listed) widest = Mathf.Max(widest, s.x);
        var best = ShortestAt(widest);
        var panel = new Vector2Int(main.width, main.height);
        if (best.x <= 0) best = panel.x > 0 ? panel : new Vector2Int(Screen.currentResolution.width, Screen.currentResolution.height);
        else if (panel.x > 0 && best.x * 5 < panel.x * 4) best = new Vector2Int(panel.x, Mathf.Min(panel.y, Mathf.RoundToInt(best.y * panel.x / (float)best.x)));
        else if (panel.x > 0 && best.x > panel.x)
        {
            best = ShortestAt(panel.x);
            best = best.x > 0 ? new Vector2Int(panel.x, Mathf.Min(best.y, panel.y)) : panel;
        }
        currentNative = best;
    }

    // Of the listed sizes this wide, the shorter height within 5 % of the tallest (the notch's mode is 3 % taller); a mode much
    // shorter at the same width is another shape, not the notch. Zero when none is this wide.
    static Vector2Int ShortestAt(int width)
    {
        var tall = 0;
        foreach (var s in listed) if (s.x == width) tall = Mathf.Max(tall, s.y);
        var h = tall;
        foreach (var s in listed) if (s.x == width && s.y < h && s.y * 20 >= tall * 19) h = s.y;
        return tall > 0 ? new Vector2Int(width, h) : Vector2Int.zero;
    }

    // A display on its picker: its number, then its name in capitals cut at a word, so the value cell holds 12 Plex Mono
    // characters and the whole control stays under ~240 px (spec); an unnamed one is its number alone, and so is one named in a
    // script Plex Mono does not have (12-11 review: macOS names the built-in display in the system's language, 内建视网膜显示器).
    static string MonitorName(int i, string name)
    {
        var head = (i + 1).ToString();
        var n = (name ?? string.Empty).Trim().ToUpperInvariant();
        if (n.Length == 0 || !MonoSets(n)) return head;
        var room = Mathf.Max(1, PickerChars - head.Length - 3);
        if (n.Length > room)
        {
            var cut = n.LastIndexOfAny(WordEnds, room);
            n = (cut > 0 ? n.Substring(0, cut) : n.Substring(0, room)).TrimEnd(WordEnds);
        }
        return head + " · " + n;
    }

    // Letters Assets/Resources/Fonts/IBMPlexMono-Regular.ttf has: Latin (with Vietnamese), Cyrillic, and the punctuation and
    // letterlike signs a product name uses. ÉCRAN and ВСТРОЕННЫЙ keep their names; CJK, Hangul and the rest do not.
    static bool MonoSets(string s)
    {
        foreach (var c in s)
            if (c >= 0x250 && (c < 0x400 || c > 0x4FF) && (c < 0x1E00 || c > 0x1EFF) && (c < 0x2000 || c > 0x22FF)) return false;
        return true;
    }

    // A screen's shape for AUTO's note: the nearest named ratio within 3 %, else its own reduced W:H while that is short (5:4,
    // 3:2), else the nearest anyway.
    static string ShapeName(Vector2Int s)
    {
        if (s.x <= 0 || s.y <= 0) return string.Empty;
        var r = s.x / (float)s.y;
        var best = 1;
        for (var i = 2; i < Ratios.Length; i++) if (Mathf.Abs(Ratios[i] - r) < Mathf.Abs(Ratios[best] - r)) best = i;
        if (Mathf.Abs(Ratios[best] - r) <= Ratios[best] * .03f) return Aspects[best];
        var g = Gcd(s.x, s.y);
        return s.x / g <= 99 && s.y / g <= 99 ? s.x / g + ":" + s.y / g : Aspects[best];
    }

    static int Gcd(int a, int b)
    {
        while (b != 0) { var t = a % b; a = b; b = t; }
        return Mathf.Max(1, a);
    }

    // ------------------------------------------------------------- the RESOLUTION list

    static float Ratio(int aspect, Vector2Int native) =>
        aspect > 0 && aspect < Ratios.Length ? Ratios[aspect] : native.x / (float)Mathf.Max(1, native.y);

    // The largest size of shape a inside box, pixels 1:1 and only bars (spec: crisp): even sides, never past the box.
    static Vector2Int Crisp(Vector2Int box, float a)
    {
        if (a >= box.x / (float)Mathf.Max(1, box.y)) return new Vector2Int(box.x, EvenAtMost(box.x / a, box.y));
        return new Vector2Int(EvenAtMost(box.y * a, box.x), box.y);
    }

    static int EvenAtMost(float v, int max)
    {
        var e = 2 * Mathf.RoundToInt(v * .5f);
        if (e > max) e = max - (max & 1);
        return Mathf.Max(2, e);
    }

    // The room a window has on display i: its work area (no Dock, menu bar or taskbar) less a 40 px title bar. On a Mac the
    // display the game fills has hidden its menu bar and Dock, so its room is the work area seen there while windowed (12-11
    // review). Windows keeps the taskbar out of the work area in full screen too.
    static Vector2Int WindowRoom(int i)
    {
        var mine = i < 0 || i >= layout.Count || i == current;
        var d = mine ? currentInfo : layout[i];
        var area = mine && Application.platform == RuntimePlatform.OSXPlayer && ModeNow() != Mode.Windowed ? WindowedArea(d) : d.workArea;
        var w = area.width > 0 ? area.width : d.width;
        var h = (area.height > 0 ? area.height : d.height) - TitleBar;
        return new Vector2Int(Mathf.Max(2, w), Mathf.Max(2, h));
    }

    // The work area display d had while the game was windowed. Never seen windowed this run: its panel less a ninth of the height
    // and a 24th of the width for the menu bar and a Dock below or beside (a ninth of a 16" MacBook Pro's 2234 px is 248; its
    // menu bar and a default Dock take about 214). The list then errs small, and the first windowed apply reads the real one.
    static RectInt WindowedArea(DisplayInfo d)
    {
        foreach (var a in windowedAreas)
            if (a.name == d.name && a.width == d.width && a.height == d.height && a.workArea.width > 0 && a.workArea.height > 0) return a.workArea;
        var wa = d.workArea.width > 0 && d.workArea.height > 0 ? d.workArea : new RectInt(0, 0, d.width, d.height);
        return new RectInt(wa.x, wa.y, Mathf.Min(wa.width, d.width - d.width / 24), Mathf.Min(wa.height, d.height - d.height / 9));
    }

    static void RememberArea(DisplayInfo d)
    {
        for (var i = 0; i < windowedAreas.Count; i++)
        {
            var a = windowedAreas[i];
            if (a.name != d.name || a.width != d.width || a.height != d.height) continue;
            windowedAreas[i] = d;
            return;
        }
        windowedAreas.Add(d);
    }

    // A setup's sizes, ascending (← smaller, → larger). FULL SCREEN: the crisp size (the display's own at AUTO), the standard
    // heights at the aspect's width under it, and the listed modes within 1 % of the aspect. WINDOWED: the same inside the work
    // area less a title bar, closed by the largest that fits. Nothing under 720 high unless the screen itself is. With
    // withShown, the size on screen joins its own list (a dragged window), so the picker can show it.
    static void SizesFor(Setup d, List<Vector2Int> into, bool withShown)
    {
        into.Clear();
        var native = NativeSize(d.Monitor);
        var a = Ratio(d.Aspect, native);
        var crisp = d.Aspect == 0 ? native : Crisp(native, a);
        var top = crisp;
        if (d.Mode == Mode.Windowed)
        {
            // A crisp size that fits the room is the window's largest too, the same pixels as full screen's.
            var room = WindowRoom(d.Monitor);
            if (crisp.x > room.x || crisp.y > room.y) top = Crisp(new Vector2Int(Mathf.Min(room.x, crisp.x), Mathf.Min(room.y, crisp.y)), a);
        }
        var floor = Mathf.Min(FloorHeight, top.y);
        foreach (var h in Heights)
            if (h >= floor && h <= top.y) AddSize(into, new Vector2Int(EvenAtMost(h * a, top.x), h));
        if (d.Monitor == current)
            foreach (var m in listed)
                if (m.x <= top.x && m.y <= top.y && m.y >= floor && Mathf.Abs(m.x / (float)m.y - a) <= a * .01f) AddSize(into, m);
        AddSize(into, top);
        if (withShown && d.Monitor == shown.Monitor && d.Mode == shown.Mode && d.Aspect == shown.Aspect) AddSize(into, new Vector2Int(shown.Width, shown.Height));
        into.Sort((p, q) => p.y != q.y ? p.y.CompareTo(q.y) : p.x.CompareTo(q.x));
    }

    static void AddSize(List<Vector2Int> into, Vector2Int s)
    {
        if (s.x > 0 && s.y > 0 && into.IndexOf(s) < 0) into.Add(s);
    }

    static void BuildList()
    {
        listBuilt = true;
        listFor = draft;
        listLanguage = FrontRoomsLanguage.Current;
        SizesFor(draft, sizes, true);
        if (sizeNames.Length != sizes.Count) { sizeNames = new string[sizes.Count]; sizeNotes = new string[sizes.Count]; }
        var native = NativeSize(draft.Monitor);
        var tag = FrontRoomsLanguage.T("NATIVE");
        for (var i = 0; i < sizes.Count; i++)
        {
            sizeNames[i] = sizes[i].x + "\u00d7" + sizes[i].y;
            // NATIVE only under the display's own size (spec): full screen at AUTO's top, or a named aspect that is the display's.
            sizeNotes[i] = draft.Mode == Mode.FullScreen && sizes[i] == native ? tag : string.Empty;
        }
    }

    static int IndexOfSize(Vector2Int s)
    {
        var at = sizes.IndexOf(s);
        return at >= 0 ? at : sizes.Count > 0 ? Nearest(sizes, s) : 0;
    }

    // The size nearest in height, then in width; the smaller on a tie.
    static int Nearest(List<Vector2Int> list, Vector2Int s)
    {
        var best = 0;
        for (var i = 1; i < list.Count; i++)
        {
            var dy = Mathf.Abs(list[i].y - s.y) - Mathf.Abs(list[best].y - s.y);
            if (dy < 0 || dy == 0 && Mathf.Abs(list[i].x - s.x) < Mathf.Abs(list[best].x - s.x)) best = i;
        }
        return best;
    }

    // The largest size a setup's list offers (the screen's own size, or the largest window that fits).
    static Vector2Int Top(Setup d)
    {
        SizesFor(d, scratch, false);
        return scratch.Count > 0 ? scratch[scratch.Count - 1] : new Vector2Int(d.Width, d.Height);
    }

    // ------------------------------------------------------------- the draft

    public static void SetDraftMonitor(int index)
    {
        EnsureList();
        index = Mathf.Clamp(index, 0, layout.Count - 1);
        if (index == draft.Monitor) return;
        var was = new Vector2Int(draft.Width, draft.Height);
        var wasTop = sizes.Count > 0 && sizes[sizes.Count - 1] == was;
        draft.Monitor = index;
        if (!AspectOffered(draft.Aspect, index)) draft.Aspect = 0;
        Repick(was, wasTop, null);
    }

    public static void SetDraftMode(int index)
    {
        EnsureList();
        var mode = index == 1 ? Mode.Windowed : Mode.FullScreen;
        if (mode == draft.Mode) return;
        var was = new Vector2Int(draft.Width, draft.Height);
        var wasTop = sizes.Count > 0 && sizes[sizes.Count - 1] == was;
        draft.Mode = mode;
        Repick(was, wasTop, mode);
    }

    /// <summary>ASPECT RATIO's step: <paramref name="index"/> is one of <see cref="AspectOptions"/>.</summary>
    public static void SetDraftAspect(int index)
    {
        EnsureList();
        BuildAspectOptions();
        if (aspectIds.Count == 0) return;
        index = aspectIds[Mathf.Clamp(index, 0, aspectIds.Count - 1)];
        if (index == draft.Aspect) return;
        var was = new Vector2Int(draft.Width, draft.Height);
        var wasTop = sizes.Count > 0 && sizes[sizes.Count - 1] == was;
        draft.Aspect = index;
        Repick(was, wasTop, null);
    }

    public static void SetDraftSize(int index)
    {
        EnsureList();
        if (sizes.Count == 0) return;
        var s = sizes[Mathf.Clamp(index, 0, sizes.Count - 1)];
        draft.Width = s.x;
        draft.Height = s.y;
    }

    // The size after the monitor, mode or aspect changed (toMode: the mode it changed to). Back on the screen's own monitor, mode
    // and aspect, the screen's size, so a switch and back changes nothing; a window comes back at its last size; FULL SCREEN
    // from a window takes its list's largest, the display's own or the aspect's crisp size, as borderless full screen does
    // elsewhere (12-11 review: a 4K screen went windowed and back at an upscaled 1920 × 1080); a size the new list has stays;
    // the old list's largest takes the new list's largest; else the nearest in height.
    static void Repick(Vector2Int was, bool wasTop, Mode? toMode)
    {
        BuildList();
        if (sizes.Count == 0) return;
        var pick = draft.Monitor == shown.Monitor && draft.Mode == shown.Mode && draft.Aspect == shown.Aspect ? sizes.IndexOf(new Vector2Int(shown.Width, shown.Height)) : -1;
        if (pick < 0 && toMode == Mode.Windowed) pick = sizes.IndexOf(lastWindow);
        if (pick < 0 && toMode == Mode.FullScreen) pick = sizes.Count - 1;
        if (pick < 0) pick = sizes.IndexOf(was);
        if (pick < 0 && wasTop) pick = sizes.Count - 1;
        if (pick < 0) pick = Nearest(sizes, was);
        draft.Width = sizes[pick].x;
        draft.Height = sizes[pick].y;
    }

    /// <summary>The draft goes; the next read starts again from the screen. The sheet closing drops it.</summary>
    public static void DropDraft()
    {
        drafting = false;
        listBuilt = false;
    }

    /// <summary>The desktop sheet opened: fresh caches, the screen read again (a change the poll had not adopted yet is recorded
    /// now, or the next boot would undo it), and a new draft from it.</summary>
    public static void SheetOpened()
    {
        if (!Active) return;
        held = false;
        if (Phase == State.Idle && !Application.isEditor) Adopt();
        else RefreshCaches();
        DropDraft();
    }

    /// <summary>The sheet closed by any route: an unanswered question goes back, one still landing goes back once it lands, and
    /// the draft is dropped.</summary>
    public static void SheetClosed()
    {
        if (!Active) return;
        if (Phase == State.Asking)
        {
            Log("the sheet closed unanswered: going back");
            Revert();
        }
        else if (Phase == State.Applying && flight == Flight.Apply) revertWhenLanded = true;
        DropDraft();
    }

    // ------------------------------------------------------------- apply, keep, revert

    enum Flight { None, Apply, Revert, Boot }
    static Flight flight;
    static bool revertWhenLanded;
    static float askUntil, askedAt, nextPoll, flightSince;
    static int secondsShown;
    // What an apply replaced, put back by REVERT, the timer and a sheet that closes unanswered; its monitor also by name and
    // size, found again when it goes back.
    static Setup before;
    static Vector2Int beforeWindow, beforePosition, beforePanel;
    static string beforeName = string.Empty;

    /// <summary>APPLY: the draft on screen in one coroutine, then KEEP THIS DISPLAY? for 20 s. Only a change the screen shows
    /// asks; an aspect alone (the same size) is kept at once.</summary>
    public static void Apply()
    {
        if (!Active || Phase != State.Idle || !DraftDiffers) return;
        FrontRoomsDisplayRunner.Run(ApplyRoutine(draft));
    }

    /// <summary>KEEP: the screen as it is becomes the record.</summary>
    public static void Keep()
    {
        if (Phase != State.Asking) return;
        Save();
        Log("kept " + Describe(shown));
        End();
        DropDraft();
    }

    /// <summary>REVERT (the answer, Esc or B, the timer, the sheet closing): back to what the apply replaced, without asking. An
    /// apply still landing goes back once it lands.</summary>
    public static void Revert()
    {
        if (!Active) return;
        if (Phase == State.Applying)
        {
            if (flight == Flight.Apply) revertWhenLanded = true;
            return;
        }
        if (Phase != State.Asking) return;
        FrontRoomsDisplayRunner.Run(RevertRoutine());
    }

    /// <summary>← → on the question: KEEP on the left, REVERT on the right (no wrap).</summary>
    public static void ChooseAnswer(int direction)
    {
        if (Phase != State.Asking || direction == 0) return;
        var to = direction < 0 ? 0 : 1;
        if (to == Answer) return;
        Answer = to;
        Revision++;
    }

    static void Begin(Flight f)
    {
        Phase = State.Applying;
        flight = f;
        flightSince = Time.unscaledTime;
        revertWhenLanded = false;
        Revision++;
    }

    // The runner went (the game quitting, play mode ending) with a flight it carried, which can never end now (12-11 review).
    internal static void Abort()
    {
        if (Phase != State.Applying) return;
        Log("the runner went with a change in flight");
        End();
    }

    static void End()
    {
        Phase = State.Idle;
        flight = Flight.None;
        revertWhenLanded = false;
        Revision++;
    }

    static IEnumerator ApplyRoutine(Setup target)
    {
        Begin(Flight.Apply);
        before = shown;
        beforeWindow = lastWindow;
        beforePosition = WindowPosition();
        var was = before.Monitor >= 0 && before.Monitor < layout.Count ? layout[before.Monitor] : currentInfo;
        beforeName = was.name ?? string.Empty;
        beforePanel = new Vector2Int(was.width, was.height);
        Log("apply " + Describe(target) + " (was " + Describe(before) + ")");
        yield return Put(target, null);
        if (revertWhenLanded)
        {
            Log("asked to go back while it landed");
            yield return PutBack();
            yield break;
        }
        if (SameScreen(shown, before))
        {
            if (SameScreen(target, before))
            {
                shown.Aspect = target.Aspect;
                Save();
                Log("only the aspect changed: kept without asking");
            }
            else Log("the screen did not change: nothing to keep");
            End();
            DropDraft();
            yield break;
        }
        Phase = State.Asking;
        flight = Flight.None;
        Answer = 0;
        askedAt = Time.unscaledTime;
        askUntil = askedAt + AskSeconds;
        secondsShown = AskSeconds;
        Revision++;
        Log("asking: KEEP within " + AskSeconds + " s or it goes back");
    }

    static IEnumerator RevertRoutine()
    {
        Begin(Flight.Revert);
        yield return PutBack();
    }

    static IEnumerator PutBack()
    {
        flight = Flight.Revert;
        flightSince = Time.unscaledTime;
        revertWhenLanded = false;
        // The displays read again and the one the apply left found by its name and size, since nothing was read while the
        // question stood: a drag to another monitor, or one plugged in, moves current and the indices (12-11 review).
        if (!Application.isEditor)
        {
            RefreshCaches();
            var at = FindMonitor(beforeName, before.Monitor, beforePanel);
            before.Monitor = at >= 0 ? at : current;
        }
        Log("back to " + Describe(before));
        lastWindow = beforeWindow;
        yield return Put(before, beforePosition);
        End();
        DropDraft();
    }

    // One request: another monitor first (windowed, moved, settled), then SetResolution once and only if it differs, then wait
    // until the screen reports it or 3 s pass. In the Editor it logs what a player would do and takes the setup as shown.
    static IEnumerator Put(Setup target, Vector2Int? position)
    {
        if (Application.isEditor)
        {
            Log("Editor: the Game view does not resize; a player would show " + Describe(target));
            shown = target;
            TrackWindow();
            listBuilt = false;
            yield break;
        }
        var monitor = Mathf.Clamp(target.Monitor, 0, layout.Count - 1);
        if (monitor != current)
        {
            var wasTop = Top(target) == new Vector2Int(target.Width, target.Height);
            var display = layout[monitor];
            if (ModeNow() != Mode.Windowed)
            {
                // A full-screen window moves to another monitor unreliably on macOS (UUM-643, Won't Fix): windowed first, at a size
                // both displays have room for, and settled at that size too, since the mode can read Windowed before the Space
                // has finished leaving (12-11 review).
                var size = FitWindow(FitWindow(lastWindow, current), monitor);
                Log("windowed at " + size.x + "x" + size.y + " for the move");
                Screen.SetResolution(size.x, size.y, FullScreenMode.Windowed);
                yield return Until(() => ModeNow() == Mode.Windowed && Screen.width == size.x && Screen.height == size.y, Settle);
                yield return Frames(3);
            }
            else
            {
                // A window larger than the target's room snaps back between Windows monitors (a2): it fits first (12-11 review).
                var fit = FitWindow(new Vector2Int(Screen.width, Screen.height), monitor);
                if (fit.x != Screen.width || fit.y != Screen.height)
                {
                    Log("windowed at " + fit.x + "x" + fit.y + " to fit monitor " + (monitor + 1));
                    Screen.SetResolution(fit.x, fit.y, FullScreenMode.Windowed);
                    yield return Until(() => Screen.width == fit.x && Screen.height == fit.y, Settle);
                }
            }
            // Centred in its work area at the size it will have there, title bar included. The move counts from the display's own
            // corner, so a work area that does not sit inside the display (desktop-wide) gives way to the display (12-11 review).
            var wa = display.workArea;
            var area = wa.width > 0 && wa.height > 0 && wa.x >= 0 && wa.y >= 0 && wa.xMax <= display.width && wa.yMax <= display.height
                ? wa : new RectInt(0, 0, display.width, display.height);
            var goal = target.Mode == Mode.Windowed ? FitWindow(new Vector2Int(target.Width, target.Height), monitor) : new Vector2Int(Screen.width, Screen.height);
            var at = new Vector2Int(area.x + Mathf.Max(0, (area.width - goal.x) / 2), area.y + Mathf.Max(0, (area.height - TitleBar - goal.y) / 2));
            Log("move to monitor " + (monitor + 1) + " (" + display.name + ") at " + at.x + "," + at.y);
            AsyncOperation move = null;
            try { move = Screen.MoveMainWindowTo(display, at); }
            catch (Exception e) { Log("the move failed: " + e.Message); }
            // Polled with a limit: a move between Windows monitors of different sizes can snap back and never finish.
            if (move != null) yield return Until(() => move.isDone, Settle);
            // Nine frames before full screen on the new monitor (the macOS workaround), then its own size read again.
            yield return Frames(9);
            RefreshCaches();
            target.Monitor = current;
            var top = Top(target);
            if (wasTop || target.Width > top.x || target.Height > top.y)
            {
                target.Width = top.x;
                target.Height = top.y;
            }
        }
        var mode = target.Mode == Mode.FullScreen ? FullScreenMode.FullScreenWindow : FullScreenMode.Windowed;
        if (Screen.fullScreenMode != mode || Screen.width != target.Width || Screen.height != target.Height)
        {
            var w = target.Width;
            var h = target.Height;
            Log("SetResolution " + w + "x" + h + " " + mode);
            Screen.SetResolution(w, h, mode);
            yield return Until(() => Screen.fullScreenMode == mode && Screen.width == w && Screen.height == h, Settle);
        }
        // REVERT puts a window back where it stood.
        if (position.HasValue && mode == FullScreenMode.Windowed && WindowPosition() != position.Value)
        {
            AsyncOperation back = null;
            try { back = Screen.MoveMainWindowTo(layout[current], position.Value); }
            catch (Exception e) { Log("the window could not go back to " + position.Value + ": " + e.Message); }
            if (back != null) yield return Until(() => back.isDone, Settle);
        }
        RefreshCaches();
        shown = ReadScreen(target.Aspect);
        TrackWindow();
        ApplyQuality();
        // The mode Unity reports and the work area too, for the device test (12-11 review: whether a lower full-screen size
        // reads as itself, whether FullScreenWindow reads as such, the notched panel's full-screen area).
        var work = mainSeen.workArea;
        Log("on screen: " + Describe(shown) + " [" + Screen.fullScreenMode + ", work area " + work.x + "," + work.y + " " + work.width + "x" + work.height + "]"
            + (SameScreen(shown, target) ? string.Empty : " (asked for " + Describe(target) + ")"));
    }

    // TargetFps reads the display's refresh rate only when quality applies, and a monitor change can move it. Guarded: a throw
    // here would leave a flight open, and GRAPHICS's keys held with it (12-11 review).
    static void ApplyQuality()
    {
        try { FrontRoomsQuality.Apply(); }
        catch (Exception e) { Debug.LogException(e); }
    }

    static IEnumerator Until(Func<bool> done, float seconds)
    {
        var end = Time.unscaledTime + seconds;
        while (!done() && Time.unscaledTime < end) yield return null;
    }

    static IEnumerator Frames(int n)
    {
        for (var i = 0; i < n; i++) yield return null;
    }

    // A windowed size that fits display i: the size if it fits, else the largest of its shape that does (1280 x 720's shape
    // when no window was seen yet).
    static Vector2Int FitWindow(Vector2Int size, int i)
    {
        var room = WindowRoom(i);
        if (size.x <= 0 || size.y <= 0) size = new Vector2Int(1280, 720);
        if (size.x <= room.x && size.y <= room.y) return size;
        return Crisp(room, size.x / (float)size.y);
    }

    static Vector2Int WindowPosition()
    {
        try { return Screen.mainWindowPosition; }
        catch (Exception) { return Vector2Int.zero; }
    }

    // ------------------------------------------------------------- the screen now

    static Mode ModeNow() => Screen.fullScreenMode == FullScreenMode.Windowed ? Mode.Windowed : Mode.FullScreen;

    // What is on screen now; the aspect stays while the size keeps its shape, else AUTO (the spec's fallback for a change made
    // outside the menu).
    static Setup ReadScreen(int aspect)
    {
        var s = new Setup { Monitor = current, Mode = ModeNow(), Width = Screen.width, Height = Screen.height };
        s.Aspect = aspect > 0 && aspect < Ratios.Length && s.Height > 0 && Mathf.Abs(s.Width / (float)s.Height - Ratios[aspect]) <= Ratios[aspect] * .01f ? aspect : 0;
        return s;
    }

    static void TrackWindow()
    {
        if (shown.Mode == Mode.Windowed && shown.Width > 0 && shown.Height > 0) lastWindow = new Vector2Int(shown.Width, shown.Height);
    }

    static bool SameScreen(Setup a, Setup b) => a.Monitor == b.Monitor && a.Mode == b.Mode && a.Width == b.Width && a.Height == b.Height;

    static bool Same(Setup a, Setup b) => SameScreen(a, b) && a.Aspect == b.Aspect;

    // Each frame from the runner: the question's clock, and the 2 Hz look for a change made outside the menu.
    internal static void Tick()
    {
        var now = Time.unscaledTime;
        // A flight still open past every wait it has (a throw inside it) would hold GRAPHICS's keys for the rest of the run: it
        // is stopped and let go (12-11 review).
        if (Phase == State.Applying && now > flightSince + FlightLimit)
        {
            Log("the change did not finish in " + FlightLimit + " s: let go");
            FrontRoomsDisplayRunner.Stop();
            End();
            DropDraft();
            return;
        }
        if (Phase == State.Asking)
        {
            var left = SecondsLeft;
            if (left != secondsShown) { secondsShown = left; Revision++; }
            if (now < askUntil) return;
            Log("no answer in " + AskSeconds + " s: going back");
            FrontRoomsDisplayRunner.Run(RevertRoutine());
            return;
        }
        if (Phase != State.Idle || Application.isEditor || now < nextPoll) return;
        nextPoll = now + PollSeconds;
        Poll();
    }

    static bool held;
    static Mode heldMode;
    static int heldW, heldH;
    static bool heldMoved;

    // No resolution or window event in 6000.6, so the screen is read twice a second while idle. A change is adopted once it has
    // held for a poll, so a drag or a resize in progress writes nothing.
    static void Poll()
    {
        if (!cached) return;
        // The whole DisplayInfo, its handle too (a2: Equals compares it): two identical monitors with the same work area differ
        // only there (12-11 review). A work area that only moved (the Dock) costs one read and records nothing.
        var moved = !MainDisplay().Equals(mainSeen);
        var mode = ModeNow();
        var w = Screen.width;
        var h = Screen.height;
        if (!moved && mode == shown.Mode && w == shown.Width && h == shown.Height) { held = false; return; }
        if (!held || heldMoved != moved || heldMode != mode || heldW != w || heldH != h)
        {
            held = true; heldMoved = moved; heldMode = mode; heldW = w; heldH = h;
            return;
        }
        held = false;
        Adopt();
    }

    // Option/Alt+Enter, the green button, a drag to another monitor, a resize: what the player did outside the menu becomes the
    // record; a draft with no edits follows it. Before boot has read the screen there is nothing to compare with yet. A display
    // that went away (unplugged, asleep) moved the window, not the player: the record keeps naming it, so the next boot goes
    // back there once it is back, and a change made here later is recorded as usual (12-11 review).
    static void Adopt()
    {
        if (!shownRead) { RefreshCaches(); return; }
        var was = shown;
        var wasName = was.Monitor >= 0 && was.Monitor < layout.Count ? layout[was.Monitor].name ?? string.Empty : string.Empty;
        RefreshCaches();
        var now = ReadScreen(was.Aspect);
        if (SameScreen(now, was)) return;
        shown = now;
        TrackWindow();
        var lost = wasName.Length > 0 && !Named(wasName);
        if (!lost) Save();
        if (drafting && Same(draft, was)) draft = shown;
        listBuilt = false;
        ApplyQuality();
        Log("changed outside the menu: " + Describe(shown) + " (was " + Describe(was) + ")" + (lost ? ", not recorded: its display went away" : ", recorded"));
        Revision++;
    }

    static bool Named(string name)
    {
        foreach (var d in layout) if (d.name == name) return true;
        return false;
    }

    // ------------------------------------------------------------- boot

    /// <summary>The game is quitting, or play mode ending: the sheet's OnDestroy reverts an open question then, and nothing may
    /// start a coroutine or make the runner again during teardown (12-11 review). The record was not written, so the next boot
    /// puts it back.</summary>
    internal static bool Quitting { get; private set; }

    static void OnQuitting() => Quitting = true;

    // Each play starts clean, also with Enter Play Mode's domain reload off: a question left standing would hold the sheet's keys.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Phase = State.Idle;
        flight = Flight.None;
        revertWhenLanded = held = cached = shownRead = drafting = listBuilt = false;
        Answer = 0;
        nextPoll = 0f;
        windowedAreas.Clear();
        Quitting = false;
        Application.quitting -= OnQuitting;
        Application.quitting += OnQuitting;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Boot()
    {
        if (!Active) return;
        FrontRoomsDisplayRunner.Run(BootRoutine());
    }

    // After the first scene loads, once Screen has settled (it changes at the end of a frame): no record adopts what is on screen;
    // a record the screen does not match (a crash while asking, a new build's player defaults, a lost pref) is applied once,
    // without asking; a recorded monitor that is gone falls back to this display, full screen at its own size or a window that
    // fits. Unity's launch options win for their launch and become the record, so -screen-width, -screen-fullscreen or -monitor
    // still gets a player out of a bad setup (12-11 review).
    static IEnumerator BootRoutine()
    {
        yield return null;
        yield return null;
        // Nothing can be in flight this early (the logo holds the sheet); if something is, the screen is its.
        if (Phase != State.Idle) yield break;
        RefreshCaches();
        shown = ReadScreen(0);
        shownRead = true;
        TrackWindow();
        if (Application.isEditor)
        {
            Log("Editor: " + Describe(shown) + "; the record is neither read nor written here");
            yield break;
        }
        if (LaunchOptions())
        {
            Save();
            Log("launch options set the screen: recorded " + Describe(shown));
            yield break;
        }
        if (!Load(out var record, out var name, out var index, out var panel, out var window))
        {
            Save();
            Log("no record yet: recorded " + Describe(shown));
            yield break;
        }
        if (window.x > 0 && window.y > 0) lastWindow = window;
        var at = FindMonitor(name, index, panel);
        var gone = at < 0;
        record.Monitor = gone ? current : at;
        if (gone) record = Fallback(record);
        // A full-screen record larger than its monitor now offers (its resolution changed in the OS) takes the largest it does. A
        // window is left as recorded: the OS fits it, and the title bar here is only an estimate.
        var top = record.Mode == Mode.FullScreen ? Top(record) : new Vector2Int(record.Width, record.Height);
        if (record.Width > top.x || record.Height > top.y)
        {
            record.Width = top.x;
            record.Height = top.y;
        }
        if (SameScreen(record, shown))
        {
            shown.Aspect = ReadScreen(record.Aspect).Aspect;
            if (gone) Save();
            Log("as recorded: " + Describe(shown));
            yield break;
        }
        Log("boot: " + Describe(shown) + " -> " + Describe(record) + (gone ? " (the recorded monitor is gone)" : string.Empty));
        Begin(Flight.Boot);
        yield return Put(record, null);
        End();
        // What landed is recorded when it is not the record (the OS fitted it, a monitor would not take it), so the next launch
        // does not resize again (12-11 review); a gone monitor's fallback the same way.
        if (!gone && !SameScreen(shown, record)) Log("the record could not be met: recorded " + Describe(shown));
        if (gone || !SameScreen(shown, record)) Save();
    }

    static bool LaunchOptions()
    {
        string[] args;
        try { args = Environment.GetCommandLineArgs(); }
        catch (Exception) { return false; }
        foreach (var a in args)
            foreach (var s in LaunchSwitches)
                if (string.Equals(a, s, StringComparison.OrdinalIgnoreCase)) return true;
        return false;
    }

    // The recorded monitor by its name and place, else by its name alone, else by its place and size; -1 when it is gone.
    static int FindMonitor(string name, int index, Vector2Int panel)
    {
        if (index >= 0 && index < layout.Count && layout[index].name == name) return index;
        var found = -1;
        for (var i = 0; i < layout.Count; i++)
        {
            if (layout[i].name != name) continue;
            if (found >= 0) { found = -1; break; }
            found = i;
        }
        if (found >= 0) return found;
        if (index >= 0 && index < layout.Count && layout[index].width == panel.x && layout[index].height == panel.y) return index;
        return -1;
    }

    // The recorded monitor is gone: this display, full screen at its own size, or the recorded window where it fits.
    static Setup Fallback(Setup r)
    {
        r.Monitor = current;
        if (r.Mode == Mode.FullScreen)
        {
            r.Aspect = 0;
            r.Width = currentNative.x;
            r.Height = currentNative.y;
            return r;
        }
        var s = FitWindow(new Vector2Int(r.Width, r.Height), current);
        r.Width = s.x;
        r.Height = s.y;
        return r;
    }

    // ------------------------------------------------------------- the record

    // Versioned, the game's own: written on KEEP, when a change made outside the menu is adopted, and at boot when there is none
    // (or its monitor is gone). The Editor never writes it.
    static void Save()
    {
        if (Application.isEditor) return;
        var d = shown.Monitor >= 0 && shown.Monitor < layout.Count ? layout[shown.Monitor] : currentInfo;
        PlayerPrefs.SetInt(Prefix + "Version", RecordVersion);
        PlayerPrefs.SetInt(Prefix + "Mode", (int)shown.Mode);
        PlayerPrefs.SetInt(Prefix + "Width", shown.Width);
        PlayerPrefs.SetInt(Prefix + "Height", shown.Height);
        PlayerPrefs.SetInt(Prefix + "Aspect", shown.Aspect);
        PlayerPrefs.SetString(Prefix + "MonitorName", d.name ?? string.Empty);
        PlayerPrefs.SetInt(Prefix + "MonitorIndex", shown.Monitor);
        PlayerPrefs.SetInt(Prefix + "MonitorWidth", d.width);
        PlayerPrefs.SetInt(Prefix + "MonitorHeight", d.height);
        PlayerPrefs.SetInt(Prefix + "WindowWidth", lastWindow.x);
        PlayerPrefs.SetInt(Prefix + "WindowHeight", lastWindow.y);
        PlayerPrefs.Save();
    }

    static bool Load(out Setup r, out string name, out int index, out Vector2Int panel, out Vector2Int window)
    {
        r = default(Setup);
        name = string.Empty;
        index = -1;
        panel = window = Vector2Int.zero;
        if (PlayerPrefs.GetInt(Prefix + "Version", 0) != RecordVersion) return false;
        r.Mode = PlayerPrefs.GetInt(Prefix + "Mode", 0) == 1 ? Mode.Windowed : Mode.FullScreen;
        r.Width = PlayerPrefs.GetInt(Prefix + "Width", 0);
        r.Height = PlayerPrefs.GetInt(Prefix + "Height", 0);
        r.Aspect = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Aspect", 0), 0, Aspects.Length - 1);
        name = PlayerPrefs.GetString(Prefix + "MonitorName", string.Empty);
        index = PlayerPrefs.GetInt(Prefix + "MonitorIndex", -1);
        panel = new Vector2Int(PlayerPrefs.GetInt(Prefix + "MonitorWidth", 0), PlayerPrefs.GetInt(Prefix + "MonitorHeight", 0));
        window = new Vector2Int(PlayerPrefs.GetInt(Prefix + "WindowWidth", 0), PlayerPrefs.GetInt(Prefix + "WindowHeight", 0));
        return r.Width > 0 && r.Height > 0;
    }

    static string Describe(Setup s) => "monitor " + (s.Monitor + 1) + ", " + (s.Mode == Mode.FullScreen ? "full screen " : "windowed ")
        + s.Width + "x" + s.Height + ", " + Aspects[Mathf.Clamp(s.Aspect, 0, Aspects.Length - 1)];

    static void Log(string line) => Debug.Log("[FrontRooms] DISPLAY - " + line);
}

/// <summary>Runs FrontRoomsDisplay's coroutine, one request at a time, and its clock and 2 Hz poll. Made on the desktop only
/// (a Mac, Windows or Linux player, the Editor), at boot or by the first DISPLAY row.</summary>
public sealed class FrontRoomsDisplayRunner : MonoBehaviour
{
    static FrontRoomsDisplayRunner instance;

    internal static void Ensure()
    {
        if (instance != null || FrontRoomsDisplay.Quitting || !Application.isPlaying || !FrontRoomsDisplay.Active) return;
        var go = new GameObject("FrontRooms display");
        go.hideFlags = HideFlags.HideInHierarchy;
        DontDestroyOnLoad(go);
        instance = go.AddComponent<FrontRoomsDisplayRunner>();
    }

    internal static void Run(IEnumerator routine)
    {
        Ensure();
        if (instance != null && !FrontRoomsDisplay.Quitting) instance.StartCoroutine(routine);
    }

    /// <summary>Stops the flight in hand (FrontRoomsDisplay's watchdog; the runner runs nothing else).</summary>
    internal static void Stop()
    {
        if (instance != null) instance.StopAllCoroutines();
    }

    void Update() => FrontRoomsDisplay.Tick();

    void OnDestroy()
    {
        if (instance == this) instance = null;
        FrontRoomsDisplay.Abort();
    }
}
