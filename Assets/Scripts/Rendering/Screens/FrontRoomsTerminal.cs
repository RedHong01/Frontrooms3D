using System;
using System.Collections.Generic;
using System.Text;
using UnityEngine;

/// <summary>The four panels of OFFICE MEMO (41 section 3.3), and N5's FLOOR PLAN page (Plan, 2026-12-09; FrontRoomsTerminalPlan).</summary>
public enum TerminalPanel { Main, Doc, List, Help, Plan }

/// <summary>The actions row 25 and HELP name (41 section 5.2). The input stage names each one for the player's device.</summary>
public enum TerminalAction { Move, Side, Select, Page, Cancel, Exit, Help }

/// <summary>The v1 refusals (41 section 4.3). Each raises TerminalRefused once; sound design decides what it sounds like (O-1).</summary>
public enum TerminalRefusal { NotAuthorized, TopOfData, BottomOfData }

/// <summary>One step of the verb set MOVE / SELECT / CANCEL / EXIT / HELP / PAGE (41 section 5.1), as the panels read it.</summary>
public enum TerminalVerb { None, Up, Down, Prev, Next, PageUp, PageDown, First, Last, Select, Cancel, Exit, Help, Tap }

/// <summary>
/// The verbs as HELD LEVELS for one frame (the input stage fills it from keys, pad and wheel; nothing here reads a
/// device). The panel machine finds the edges, repeats held movement (0.5 s, then every 0.34 s) and latches anything held
/// when the close-up opens. One-shot inputs (a wheel notch, a soft key, a swipe) go to Press; a touch goes to Tap.
/// </summary>
public struct TerminalInput
{
    /// <summary>-1 up, +1 down (arrows, the MOVE keys W / S, d-pad, stick).</summary>
    public int Move;
    /// <summary>-1 / +1 left / right (arrows, A / D): previous / next item on MAIN and LIST, screen on DOC and HELP.</summary>
    public int Side;
    /// <summary>-1 PgUp, +1 PgDn (LB / RB).</summary>
    public int Page;
    /// <summary>-1 Home, +1 End.</summary>
    public int Jump;
    public bool Select, Cancel, Exit, Help;
}

/// <summary>The name of the player's control for an action, as their device prints it (null = no such control: the item is left out).</summary>
public delegate string TerminalNamer(TerminalAction action);

/// <summary>
/// OFFICE MEMO's panel machine (game visual, 2026-10-30; spec research/computer_ui/41_c19_period_interaction.md sections
/// 3-5): MAIN / DOC / LIST / HELP, the lightbar, paging (PgDn at the end of a memo opens the next one), refusals, the
/// photosafe timing (at most one screen change per 0.34 s; a press inside the window is held and applied when it ends,
/// further presses are dropped; held movement repeats after 0.5 s, then every 0.34 s; nothing acts for 0.20 s after the
/// close-up opens; keys held at open are latched until released). It lays every panel out on the 80 x 25 grid; the
/// screen component renders the grid. Pure C#: no device input, no sound (events only), unscaled time from the caller.
/// Strings come from <see cref="FrontRoomsTerminalContent"/>; colours from <see cref="FrontRoomsTerminalPalette"/>.
/// Each screen change also notes its motion (41 section 4.2a, 2026-11-02): a panel opened from MAIN's line explodes from that
/// line, one opened with HELP's key from its own middle; going back implodes onto where it came from; a page turn paints in
/// from the top; everything else cuts. <see cref="TakeMotion"/> hands it to the screen, which plays it
/// (<see cref="FrontRoomsTerminalMotion"/>); the panels, their keys and their timing are unchanged.
/// N5, 2026-12-09 (Red, chat 墙纸箭头引导机制, "目前办公室的引路逻辑只有电脑" and "开始让对应对话推进这两个"; research/interaction/
/// wayfinding/20_design.md section 11 item 2): MAIN offers FLOOR PLAN after the memos when the map's hook is set
/// (<see cref="PlanOffered"/>, FrontRoomsTerminalPlan.Source; Help stays last, CUA's rule). SELECT opens the PLAN panel: the plan
/// the map gives at that moment (<see cref="PlanSource"/>), drawn in the program's own text mode as a snapshot
/// (FrontRoomsTerminalPlan.DrawPage: the reader's forward up, YOU ARE HERE, the route's arrows, the goal's word or the edge's
/// arrow and word), the legend on the message line. CANCEL goes back to MAIN, HELP and EXIT as everywhere. The lost hook's wake
/// shows it on the glance (<see cref="GlancePlan"/>), and E then opens on it (41 section 4.4: what the glance shows is what E
/// opens). With five items MAIN's lines sit one row apart, as for any set of three memos.
/// The same day (research/localization/README.md section 10.2): on touch HELP names the gestures in the set's own words
/// (<see cref="TouchWord"/>), and <see cref="TranscriptIn"/> writes the current panel's lines from another language's copy of
/// the set (the iPad's TEXT panel in the player's language while the tube shows another).
/// The power-on, the same day (research/power_on/20_design.md section 1 T4, 教程设计's condition "E is never dead during the
/// boot"): while the PC under the program boots or wakes (<see cref="Booting"/>, FrontRoomsTerminalScreen.StartBoot) the tube shows
/// that, not a page. Leaving works as everywhere; "Any terminal key (SELECT, a tap) jumps to the ready MAIN": any other key, tap,
/// swipe or wheel step is not acted on, raises <see cref="BootKey"/> once and counts as a screen change (the next key waits out
/// the 0.34 s window). The open's lockout and its latch of held keys apply as always.
/// </summary>
public sealed class FrontRoomsTerminal
{
    public const float MinInterval = .34f, RepeatDelay = .5f, RepeatInterval = .34f, OpenLockout = .20f;
    /// <summary>Rows, 0-based (the spec's rows 1, 3, 4-22, 24, 25). Row 23 (0-based 22) is a spacer on every panel, as row 2
    /// is under the title: nothing in the body touches the message line (A2, 2026-10-30: MAIN's last item sat right above it).</summary>
    public const int TitleRow = 0, HeadingRow = 2, BodyTop = 3, BodyBottom = 21, MessageRow = 23, FooterRow = 24;
    public const int BodyRows = BodyBottom - BodyTop + 1;
    const int BarLeft = 10, BarWidth = 60, MarkCol = 11, ItemCol = 13, ItemRight = 67, ItemsTop = 16;
    const int TextCol = 2, ValueCol = 9, RuleWidth = 76, MessageWidth = 77;
    // LIST: the box (top rule, header, rule, jobs, bottom rule) ends on BodyBottom at most
    const int BoxLeft = 2, BoxRight = 77, TableTop = 4, MaxJobs = BodyBottom - TableTop - 4;
    static readonly int[] ListCols = { 4, 10, 44, 54, 62 };
    static readonly int[] ListWidths = { 5, 33, 9, 7, 15 };
    const int HelpRight = 59, HelpKeyCol = 4, HelpKeyWidth = 11, HelpTextCol = 16, HelpView = BodyBottom - TableTop - 2;
    /// <summary>DOC's frame for its motion: the page between the title and the message line, one column in from each edge.</summary>
    static readonly TerminalBox PageBox = new TerminalBox(1, TitleRow + 1, FrontRoomsTerminalGrid.Cols - 2, MessageRow - 1);
    /// <summary>The rows a page turn writes: the heading and the body, the whole width.</summary>
    static readonly TerminalBox PageRows = new TerminalBox(0, HeadingRow, FrontRoomsTerminalGrid.Cols - 1, BodyBottom);

    static readonly TerminalAction[][] KeyRow =
    {
        new[] { TerminalAction.Help, TerminalAction.Select, TerminalAction.Exit },
        new[] { TerminalAction.Help, TerminalAction.Cancel, TerminalAction.Exit, TerminalAction.Page },
        new[] { TerminalAction.Help, TerminalAction.Select, TerminalAction.Cancel, TerminalAction.Exit },
        new[] { TerminalAction.Cancel, TerminalAction.Exit },
        new[] { TerminalAction.Help, TerminalAction.Cancel, TerminalAction.Exit },
    };
    static readonly TerminalAction[][] SoftRow =
    {
        new[] { TerminalAction.Select, TerminalAction.Help },
        new[] { TerminalAction.Cancel, TerminalAction.Help },
        new[] { TerminalAction.Select, TerminalAction.Cancel, TerminalAction.Help },
        new[] { TerminalAction.Cancel },
        new[] { TerminalAction.Cancel, TerminalAction.Help },
    };
    /// <summary>The lost hook's wake on a lit screen: the page written in from the top over the whole screen, two rows a tick
    /// (13 ticks, 0.22 s: power_on 20_design section 3.4c's BLANK wake, the program's own start paint).</summary>
    static readonly TerminalBox WholeScreen = new TerminalBox(0, 0, FrontRoomsTerminalGrid.Cols - 1, FrontRoomsTerminalGrid.Rows - 1);

    struct Channel { public int level; public bool latched; public float next; }
    struct SoftKey { public int from, to; public TerminalVerb verb; }
    enum DocKind { Rule, Field, Text, Blank }
    struct DocLine { public DocKind kind; public string label, text; }
    sealed class RunMemory { public bool[] read; public int lastItem; }

    // UI state that outlives a close-up and a chunk: per content key, per run (41 section 4.4; 20_design section 4.1)
    static readonly Dictionary<int, RunMemory> runs = new Dictionary<int, RunMemory>();

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics() => runs.Clear();

    /// <summary>A new run: every unread mark and last-item memory resets (the map line calls it with the run's start).</summary>
    public static void ResetRun() => runs.Clear();

    FrontRoomsTerminalContent content;
    readonly FrontRoomsTerminalGrid grid, scratch;
    readonly RunMemory memory;
    readonly List<string> transcript = new List<string>();
    readonly List<DocLine> doc = new List<DocLine>();
    readonly List<SoftKey> softKeys = new List<SoftKey>();
    readonly List<int> helpRows = new List<int>();
    readonly List<string> wrapped = new List<string>();

    TerminalPanel panel;
    int bar, listBar, memo, scroll, helpScroll;
    TerminalPanel helpFrom;
    bool hasRefusal;
    TerminalRefusal refusal;
    bool open, wantsExit, baseline;
    float now, lastChange = -100f, lockUntil;
    bool hasPending;
    TerminalVerb pending;
    int pendingCol, pendingRow;
    Channel move, side, page;
    int jumpLevel;
    bool selectHeld, cancelHeld, exitHeld, helpHeld;
    TerminalNamer namer;
    bool softKeyMode;
    string transcriptText;
    int layoutExtra;
    TerminalBox laidBox = TerminalBox.None, helpOrigin = TerminalBox.None;
    TerminalMotion motion;
    // N5: the item, where its plan comes from, the snapshot on the page, the glance's wake, the page's message and its legs
    bool planOffered, glancePlan;
    Func<FrontRoomsTerminalPlan> planSource;
    FrontRoomsTerminalPlan plan;
    string planMessage;
    readonly List<int> planLegs = new List<int>(8);
    // the TEXT panel's twin (TranscriptIn), and whether this machine is one (its grid is never on a tube)
    FrontRoomsTerminal twin;
    readonly bool textOnly;
    // the power-on: the PC boots or wakes under the program (keys skip it, Fire)
    bool booting;

    /// <summary>Raised for each refused request (41 section 4.3).</summary>
    public event Action<TerminalRefusal> Refused;
    /// <summary>Raised for each accepted press that changed the screen or left (sound design's TerminalKey, 41 section 4.5).</summary>
    public event Action KeyAccepted;
    /// <summary>Raised when the panel changes (silent in v1).</summary>
    public event Action<TerminalPanel> PanelChanged;
    /// <summary>A memo opened in Read Memo (DOC): MAIN's SELECT or a tap on its lit line, or paging into it from the memo
    /// before or after it. Raised once per opening, after its page is built (I7: the terminal screen files it into the player
    /// phone; research/narrative/97_player_phone.md sec. 4.3).</summary>
    public event Action<int> MemoOpened;
    /// <summary>N5: the FLOOR PLAN page opened in the close-up (from MAIN's line, or E on a woken glance), with its plan (null when
    /// the map had none). The level line stores a page open 1 s or more into the phone (20_design section 11 item 3).</summary>
    public event Action<FrontRoomsTerminalPlan> PlanOpened;
    /// <summary>The power-on: a key, tap, swipe or wheel step while <see cref="Booting"/> (leaving aside). Raised once: Booting is
    /// false after it; the screen jumps to the ready page (FrontRoomsTerminalScreen).</summary>
    public event Action BootKey;

    /// <summary>
    /// The power-on (power_on 20_design section 1 T4): the PC under this program boots or wakes and the tube shows that, not a page
    /// (FrontRoomsTerminalScreen sets it for the boot's length). EXIT, and CANCEL on MAIN, still leave; every other key, tap, swipe
    /// or wheel step raises <see cref="BootKey"/> instead of acting, once, and counts as the screen change it makes (the jump to
    /// the ready page), so the next key waits out <see cref="MinInterval"/>. Setting it drops a press held back.
    /// </summary>
    public bool Booting
    {
        get => booting;
        set
        {
            booting = value;
            if (value) hasPending = false;
        }
    }

    public FrontRoomsTerminal(FrontRoomsTerminalContent content, FrontRoomsTerminalGrid grid, int contentKey)
    {
        this.content = content ?? new FrontRoomsTerminalContent();
        this.grid = grid;
        scratch = new FrontRoomsTerminalGrid(grid.Face);
        var n = this.content.memos.Length;
        if (!runs.TryGetValue(contentKey, out memory) || memory == null || memory.read == null || memory.read.Length != n)
        {
            memory = new RunMemory { read = new bool[n], lastItem = 0 };
            runs[contentKey] = memory;
        }
        bar = ClampItem(memory.lastItem);
        Layout();
    }

    // The TEXT panel's twin of a machine (TranscriptIn): the same run memory, no face (nothing it lays out reaches a tube), its
    // words from a copy of the set. It raises nothing and registers no run memory of its own.
    FrontRoomsTerminal(FrontRoomsTerminal main)
    {
        content = main.content;
        grid = new FrontRoomsTerminalGrid(null);
        scratch = new FrontRoomsTerminalGrid(null);
        memory = main.memory;
        textOnly = true;
    }

    // ---------------------------------------------------------------- state (read-only)

    public TerminalPanel Panel => panel;
    /// <summary>The highlighted MAIN item (memos first, then FLOOR PLAN when offered, then the print queue, then Help).</summary>
    public int Bar => bar;
    public int ListBar => listBar;
    public int Memo => memo;
    public int Scroll => scroll;
    public int MaxScroll => Mathf.Max(0, doc.Count - BodyRows);
    public int HelpScroll => helpScroll;
    public int ItemCount => content.memos.Length + 2 + (planOffered ? 1 : 0);
    /// <summary>MAIN: FLOOR PLAN's item (right after the memos), or -1 when it is not offered.</summary>
    public int PlanItem => planOffered ? content.memos.Length : -1;
    int ListItem => content.memos.Length + (planOffered ? 1 : 0);

    /// <summary>
    /// N5: MAIN offers FLOOR PLAN (the screen keeps it in step with the map's hook, FrontRoomsTerminalPlan.Source, and the
    /// terminal's own OffersFloorPlan). Re-lays the panel when it changes; the bar stays on its index, clamped.
    /// </summary>
    public bool PlanOffered
    {
        get => planOffered;
        set
        {
            if (planOffered == value) return;
            planOffered = value;
            bar = ClampItem(bar);
            Layout();
        }
    }

    /// <summary>N5: asked once as the FLOOR PLAN page opens from MAIN (the screen asks the map's hook); null or no answer = the
    /// page says there is no plan on file.</summary>
    public Func<FrontRoomsTerminalPlan> PlanSource { get => planSource; set => planSource = value; }
    /// <summary>The plan the FLOOR PLAN page shows: the snapshot taken as it opened (or woke); null when the map had none.</summary>
    public FrontRoomsTerminalPlan Plan => plan;
    /// <summary>The glance shows the FLOOR PLAN page (the lost hook's wake) until a close-up on it ends (<see cref="GlancePlan"/>).</summary>
    public bool GlancesPlan => glancePlan;
    /// <summary>MAIN: the row of item i (0-based). The items sit on ItemsTop, two rows apart (one touch hit = two rows), and move
    /// up as a block when the last one would pass BodyBottom; the second line moves up with them (LayoutMain).</summary>
    public int ItemRow(int i) => ItemsTopRow + i * ItemSpacing;
    int ItemsTopRow => Mathf.Max(BodyTop, Mathf.Min(ItemsTop, BodyBottom - (ItemCount - 1) * ItemSpacing));
    public int Unread { get { var u = 0; foreach (var r in memory.read) if (!r) u++; return u; } }
    public bool IsOpen => open;
    /// <summary>The player asked to leave (EXIT, or CANCEL on MAIN); the close-up reads it and calls <see cref="Close"/>.</summary>
    public bool WantsExit => wantsExit;
    public bool HasRefusal => hasRefusal;
    public TerminalRefusal Refusal => refusal;
    public bool HasPending => hasPending;
    /// <summary>The machine's own unscaled clock (s) and the time of the last screen change.</summary>
    public float ClockSeconds => now;
    public float LastChange => lastChange;
    public FrontRoomsTerminalContent Content => content;
    /// <summary>Glyphs missing from the face and strings clipped in the last layout (41 AT-C7: both 0).</summary>
    public int LayoutMissing { get; private set; }
    public int LayoutClipped { get; private set; }
    /// <summary>Row 25 as text (the footer for the current input mode).</summary>
    public string Footer => grid.RowText(FooterRow);
    /// <summary>The current panel's lines in reading order (the desktop TEXT transcript, C24).</summary>
    public string PanelTranscript => transcriptText ?? (transcriptText = string.Join("\n", transcript));
    /// <summary>The frame of the panel on screen: DOC's page, LIST's and HELP's boxes (MAIN has none).</summary>
    public TerminalBox PanelBox => laidBox;

    /// <summary>MAIN: item i's box, its bar with a row above and below (where an Explode starts and an Implode ends).</summary>
    public TerminalBox ItemBox(int i)
    {
        var r = ItemRow(ClampItem(i));
        return new TerminalBox(BarLeft, Mathf.Max(TitleRow + 1, r - 1), BarLeft + BarWidth - 1, Mathf.Min(MessageRow - 1, r + 1));
    }

    /// <summary>The motion of the last screen change, once (a cut when nothing moves); the screen takes it when the grid changes.</summary>
    public TerminalMotion TakeMotion()
    {
        var m = motion;
        motion = default;
        return m;
    }

    /// <summary>Names the player's controls in row 25 and HELP (null = the period keys of a PC keyboard). Re-lays the panel.</summary>
    public TerminalNamer Namer { get => namer; set { namer = value; Layout(); } }

    /// <summary>Touch: row 25 is CUA's short form, boxed soft keys (41 section 5.2). Re-lays the panel.</summary>
    public bool SoftKeys { get => softKeyMode; set { if (softKeyMode == value) return; softKeyMode = value; Layout(); } }

    /// <summary>The default names: a Windows / Linux PC keyboard (41 section 5.2, first row).</summary>
    public static string PeriodKeys(TerminalAction a)
    {
        switch (a)
        {
            case TerminalAction.Move: return "\u2191 \u2193";
            case TerminalAction.Side: return "\u2190 \u2192";
            case TerminalAction.Select: return "Enter";
            case TerminalAction.Page: return "PgUp/PgDn";
            case TerminalAction.Cancel: return "Esc";
            case TerminalAction.Exit: return "F3";
            case TerminalAction.Help: return "F1";
            default: return null;
        }
    }

    /// <summary>
    /// Touch's name for an action in a set's words (41 section 5.2: on touch HELP names the gestures "Tap an item", "Tap it
    /// again", "Swipe", CANCEL and HELP by their soft keys, EXIT by BACK); null for SIDE, which has no gesture (its row is left
    /// out). The localization audit found these hard-coded in English (research/localization/README.md section 10.2, latent);
    /// they are the set's now (FrontRoomsTerminalContent.Words), so they follow its language and narrative design's text.
    /// </summary>
    public static string TouchWord(TerminalAction a, FrontRoomsTerminalContent.Words w)
    {
        if (w == null) return null;
        switch (a)
        {
            case TerminalAction.Move: return w.tapItem;
            case TerminalAction.Select: return w.tapAgain;
            case TerminalAction.Page: return w.swipe;
            case TerminalAction.Cancel: return w.softCancel;
            case TerminalAction.Help: return w.softHelp;
            case TerminalAction.Exit: return w.back;
            default: return null;
        }
    }

    // Row 25's and HELP's name for an action. Touch (soft keys): the gestures in this set's own words (TouchWord); EXIT is the touch
    // HUD's BACK button as the namer names it (FrontRoomsLanguage's word for the button), or the set's own word for it when this
    // face cannot draw that (a CJK word on a face without it would show '?'); SIDE asks the namer (none on touch: left out).
    string Name(TerminalAction a)
    {
        if (!softKeyMode) return namer != null ? namer(a) : PeriodKeys(a);
        if (a == TerminalAction.Side) return namer != null ? namer(a) : null;
        if (a != TerminalAction.Exit) return TouchWord(a, content.words);
        var n = namer != null ? namer(a) : null;
        return Draws(n) ? n : content.words.back;
    }

    // The face draws every character of s (the TEXT panel's twin draws on no tube: always).
    bool Draws(string s)
    {
        if (string.IsNullOrEmpty(s)) return false;
        if (textOnly) return true;
        var face = grid.Face;
        if (face == null) return false;
        for (var i = 0; i < s.Length; i++)
        {
            int slot;
            bool wide;
            if (!face.Lookup(s[i], out slot, out wide)) return false;
        }
        return true;
    }

    // ---------------------------------------------------------------- open / close

    /// <summary>The close-up opens: MAIN, the bar on the last item opened this run (41 section 4.4); nothing acts for lockout seconds.
    /// A glance woken on FLOOR PLAN (<see cref="GlancePlan"/>) opens on that page instead: what the glance shows is what E opens.</summary>
    public void Open(float lockout = OpenLockout)
    {
        open = true;
        wantsExit = false;
        hasPending = false;
        hasRefusal = false;
        var onPlan = glancePlan;
        SetPanel(onPlan ? TerminalPanel.Plan : TerminalPanel.Main);
        bar = ClampItem(memory.lastItem);
        scroll = 0;
        lockUntil = now + Mathf.Max(0f, lockout);
        baseline = true;
        Layout();
        motion = default;
        if (onPlan) PlanOpened?.Invoke(plan);
    }

    /// <summary>The close-up ended: back to MAIN, which the glance shows (an open panel implodes onto its line as the camera pulls back).
    /// A woken FLOOR PLAN glance has been read: it ends too.</summary>
    public void Close()
    {
        var fromPanel = panel;
        var fromBox = laidBox;
        open = false;
        wantsExit = false;
        hasPending = false;
        hasRefusal = false;
        glancePlan = false;
        SetPanel(TerminalPanel.Main);
        bar = ClampItem(memory.lastItem);
        Layout();
        motion = fromPanel == TerminalPanel.Main ? default
            : TerminalMotion.Implode(fromBox, fromPanel == TerminalPanel.Help && helpFrom == TerminalPanel.Main ? helpOrigin : ItemBox(bar));
    }

    /// <summary>
    /// N5's lost hook (FrontRoomsTerminalScreen.WakeOnFloorPlan; 20_design section 11 item 4): the glance shows the FLOOR PLAN page
    /// with this plan, taken now, until a close-up on it ends (E opens on it) or <see cref="EndGlance"/>; MAIN's bar goes to its
    /// line. paint: the page is written in from the top over the whole screen, two rows a tick (a lit screen: the program's own
    /// paint); else it cuts (the tube's own power-on reveals it: power_on 20_design section 3.4c's MONITOR WAKE, "the program's
    /// current page as it is"). False while a close-up is open or when the item is not offered.
    /// </summary>
    public bool GlancePlan(FrontRoomsTerminalPlan p, bool paint)
    {
        if (open || !planOffered) return false;
        plan = p;
        glancePlan = true;
        memory.lastItem = PlanItem;
        bar = ClampItem(memory.lastItem);
        hasRefusal = false;
        SetPanel(TerminalPanel.Plan);
        Layout();
        motion = paint ? TerminalMotion.Paint(WholeScreen) : default;
        return true;
    }

    /// <summary>The wake is over unread (the lost hook moved on): the glance cuts back to MAIN. Nothing while a close-up is open
    /// (closing it ends the wake as well).</summary>
    public void EndGlance()
    {
        if (!glancePlan) return;
        glancePlan = false;
        if (open) return;
        SetPanel(TerminalPanel.Main);
        bar = ClampItem(memory.lastItem);
        Layout();
        motion = default;
    }

    // ---------------------------------------------------------------- input

    /// <summary>One frame of held levels (see <see cref="TerminalInput"/>), on unscaled time.</summary>
    public void Apply(in TerminalInput k, float unscaledDt)
    {
        now += Mathf.Max(0f, unscaledDt);
        if (!open) return;
        if (baseline)
        {
            // C25: whatever is held as the close-up opens never acts; movement stays latched until it is released
            baseline = false;
            move = new Channel { level = Math.Sign(k.Move), latched = k.Move != 0 };
            side = new Channel { level = Math.Sign(k.Side), latched = k.Side != 0 };
            page = new Channel { level = Math.Sign(k.Page), latched = k.Page != 0 };
            jumpLevel = Math.Sign(k.Jump);
            selectHeld = k.Select; cancelHeld = k.Cancel; exitHeld = k.Exit; helpHeld = k.Help;
            ApplyPending();
            return;
        }
        if (k.Exit && !exitHeld) Fire(TerminalVerb.Exit, -1, -1);
        if (k.Cancel && !cancelHeld) Fire(TerminalVerb.Cancel, -1, -1);
        if (k.Select && !selectHeld) Fire(TerminalVerb.Select, -1, -1);
        if (k.Help && !helpHeld) Fire(TerminalVerb.Help, -1, -1);
        exitHeld = k.Exit; cancelHeld = k.Cancel; selectHeld = k.Select; helpHeld = k.Help;
        Step(ref move, Math.Sign(k.Move), TerminalVerb.Up, TerminalVerb.Down);
        Step(ref side, Math.Sign(k.Side), TerminalVerb.Prev, TerminalVerb.Next);
        Step(ref page, Math.Sign(k.Page), TerminalVerb.PageUp, TerminalVerb.PageDown);
        var j = Math.Sign(k.Jump);
        if (j != jumpLevel)
        {
            jumpLevel = j;
            if (j != 0) Fire(j < 0 ? TerminalVerb.First : TerminalVerb.Last, -1, -1);
        }
        ApplyPending();
    }

    /// <summary>Time only (a frame with no input): a held press is applied once its window ends.</summary>
    public void Tick(float unscaledDt)
    {
        now += Mathf.Max(0f, unscaledDt);
        if (open) ApplyPending();
    }

    /// <summary>A one-shot verb: a wheel notch, a soft key, a swipe. Goes through the same 0.34 s window.</summary>
    public void Press(TerminalVerb v)
    {
        if (open && v != TerminalVerb.None && v != TerminalVerb.Tap) Fire(v, -1, -1);
    }

    /// <summary>
    /// A touch on cell (col, row) of the 80 x 25 grid (41 section 5.4): a soft key in row 25 (its hit area covers row 24
    /// too) presses it; on MAIN and LIST a tap on an item moves the bar there and a tap on the lit item opens it (the
    /// two-tap rule). Anything else does nothing.
    /// </summary>
    public void Tap(int col, int row)
    {
        if (open) Fire(TerminalVerb.Tap, col, row);
    }

    void Step(ref Channel ch, int level, TerminalVerb neg, TerminalVerb pos)
    {
        if (level != ch.level)
        {
            ch.level = level;
            ch.latched = false;
            if (level != 0)
            {
                Fire(level < 0 ? neg : pos, -1, -1);
                ch.next = now + RepeatDelay;
            }
        }
        else if (level != 0 && !ch.latched && now >= ch.next)
        {
            Fire(level < 0 ? neg : pos, -1, -1);
            ch.next = now + RepeatInterval;
        }
    }

    void Fire(TerminalVerb v, int col, int row)
    {
        if (now < lockUntil || wantsExit) return;
        if (v == TerminalVerb.Exit || (v == TerminalVerb.Cancel && panel == TerminalPanel.Main && !hasPending))
        {
            // leaving is never held back: it is not a screen change
            wantsExit = true;
            KeyAccepted?.Invoke();
            return;
        }
        if (booting)
        {
            // the power-on: the key jumps to the ready page and does nothing else (section 1 T4); that jump is this key's screen change
            booting = false;
            hasPending = false;
            lastChange = now;
            KeyAccepted?.Invoke();
            BootKey?.Invoke();
            return;
        }
        if (hasPending) return;                       // one press is held; further presses are dropped
        if (now - lastChange >= MinInterval) Do(v, col, row);
        else { hasPending = true; pending = v; pendingCol = col; pendingRow = row; }
    }

    void ApplyPending()
    {
        if (!hasPending || now - lastChange < MinInterval) return;
        hasPending = false;
        if (pending == TerminalVerb.Cancel && panel == TerminalPanel.Main) { wantsExit = true; KeyAccepted?.Invoke(); return; }
        Do(pending, pendingCol, pendingRow);
    }

    void Do(TerminalVerb v, int col, int row)
    {
        var before = grid.Version;
        if (v == TerminalVerb.Tap) ActTap(col, row); else Act(v);
        if (grid.Version != before)
        {
            lastChange = now;
            KeyAccepted?.Invoke();
        }
    }

    // ---------------------------------------------------------------- the panels' keys (41 section 4.1)

    void Act(TerminalVerb v)
    {
        var changed = false;
        var refused = false;
        var kind = TerminalRefusal.NotAuthorized;
        var fromPanel = panel;
        var fromBox = laidBox;
        var fromBar = bar;
        var fromMemo = memo;
        var fromScroll = panel == TerminalPanel.Help ? helpScroll : scroll;
        switch (panel)
        {
            case TerminalPanel.Main:
                switch (v)
                {
                    case TerminalVerb.Up: case TerminalVerb.Prev: changed = SetBar(bar - 1); break;
                    case TerminalVerb.Down: case TerminalVerb.Next: changed = SetBar(bar + 1); break;
                    case TerminalVerb.PageUp: case TerminalVerb.First: changed = SetBar(0); break;
                    case TerminalVerb.PageDown: case TerminalVerb.Last: changed = SetBar(ItemCount - 1); break;
                    case TerminalVerb.Select: OpenItem(bar); changed = true; break;
                    case TerminalVerb.Help: OpenHelp(); changed = true; break;
                }
                break;
            case TerminalPanel.Doc:
                switch (v)
                {
                    case TerminalVerb.Up: changed = SetScroll(scroll - 1); break;
                    case TerminalVerb.Down: changed = SetScroll(scroll + 1); break;
                    case TerminalVerb.Prev:
                    case TerminalVerb.PageUp:
                        if (scroll > 0) changed = SetScroll(scroll - BodyRows);
                        else if (memo > 0) { OpenMemo(memo - 1, true); changed = true; }
                        else { refused = true; kind = TerminalRefusal.TopOfData; }
                        break;
                    case TerminalVerb.Next:
                    case TerminalVerb.PageDown:
                        if (scroll < MaxScroll) changed = SetScroll(scroll + BodyRows);
                        else if (memo < content.memos.Length - 1) { OpenMemo(memo + 1, false); changed = true; }
                        else { refused = true; kind = TerminalRefusal.BottomOfData; }
                        break;
                    case TerminalVerb.First: changed = SetScroll(0); break;
                    case TerminalVerb.Last: changed = SetScroll(MaxScroll); break;
                    case TerminalVerb.Cancel: ToMain(); changed = true; break;
                    case TerminalVerb.Help: OpenHelp(); changed = true; break;
                }
                break;
            case TerminalPanel.List:
                var jobs = Mathf.Min(content.list.jobs.Length, MaxJobs);
                switch (v)
                {
                    case TerminalVerb.Up: case TerminalVerb.Prev: changed = SetListBar(listBar - 1); break;
                    case TerminalVerb.Down: case TerminalVerb.Next: changed = SetListBar(listBar + 1); break;
                    case TerminalVerb.PageUp: case TerminalVerb.First: changed = SetListBar(0); break;
                    case TerminalVerb.PageDown: case TerminalVerb.Last: changed = SetListBar(jobs - 1); break;
                    case TerminalVerb.Select: if (jobs > 0) { refused = true; kind = TerminalRefusal.NotAuthorized; } break;
                    case TerminalVerb.Cancel: ToMain(); changed = true; break;
                    case TerminalVerb.Help: OpenHelp(); changed = true; break;
                }
                break;
            case TerminalPanel.Help:
                switch (v)
                {
                    case TerminalVerb.Up: changed = SetHelpScroll(helpScroll - 1); break;
                    case TerminalVerb.Down: changed = SetHelpScroll(helpScroll + 1); break;
                    case TerminalVerb.Prev: case TerminalVerb.PageUp: changed = SetHelpScroll(helpScroll - HelpView); break;
                    case TerminalVerb.Next: case TerminalVerb.PageDown: changed = SetHelpScroll(helpScroll + HelpView); break;
                    case TerminalVerb.First: changed = SetHelpScroll(0); break;
                    case TerminalVerb.Last: changed = SetHelpScroll(int.MaxValue / 2); break;
                    case TerminalVerb.Cancel: SetPanel(helpFrom); changed = true; break;
                }
                break;
            case TerminalPanel.Plan:
                // one page, nothing to move or choose: CANCEL back to MAIN, HELP; EXIT leaves as everywhere (Fire)
                switch (v)
                {
                    case TerminalVerb.Cancel: ToMain(); changed = true; break;
                    case TerminalVerb.Help: OpenHelp(); changed = true; break;
                }
                break;
        }
        if (changed) hasRefusal = false;              // the message line describes the item again
        if (refused) { hasRefusal = true; refusal = kind; }
        if (changed || refused) Layout();
        if (changed)
        {
            var toScroll = panel == TerminalPanel.Help ? helpScroll : scroll;
            NoteMotion(v, fromPanel, fromBox, fromBar, memo != fromMemo || Mathf.Abs(toScroll - fromScroll) > 1);
        }
        else if (refused) motion = default;
        if (refused) Refused?.Invoke(kind);
    }

    /// <summary>
    /// The motion of the change Act just made (41 section 4.2a): a panel opened from MAIN's line explodes from that line to the
    /// panel's frame and implodes back onto the item's line when it closes (the period's zoom from what was opened); HELP opened
    /// with its key explodes from the middle of its own box and implodes back into it (a pop-up window); a page turn in DOC or
    /// HELP (another memo, or more than a line) paints in from the top. The bar, a line of scroll and a message cut, as a 1990
    /// program rewrote its text buffer.
    /// </summary>
    void NoteMotion(TerminalVerb v, TerminalPanel fromPanel, TerminalBox fromBox, int fromBar, bool pageTurn)
    {
        motion = default;
        if (fromPanel == panel)
        {
            if (pageTurn && (panel == TerminalPanel.Doc || panel == TerminalPanel.Help)) motion = TerminalMotion.Paint(PageRows);
            return;
        }
        if (panel == TerminalPanel.Help)
        {
            helpOrigin = fromPanel == TerminalPanel.Main && v == TerminalVerb.Select ? ItemBox(fromBar) : laidBox.Centre;
            motion = TerminalMotion.Explode(helpOrigin, laidBox);
        }
        else if (fromPanel == TerminalPanel.Help) motion = TerminalMotion.Implode(fromBox, helpOrigin);
        else if (fromPanel == TerminalPanel.Main) motion = TerminalMotion.Explode(ItemBox(fromBar), laidBox);
        else if (panel == TerminalPanel.Main) motion = TerminalMotion.Implode(fromBox, ItemBox(bar));
    }

    void ActTap(int col, int row)
    {
        motion = default;                             // a tap that only moves the bar cuts; one that opens goes through Act
        if (softKeyMode && (row == FooterRow || row == MessageRow))
        {
            foreach (var k in softKeys)
                if (col >= k.from && col <= k.to)
                {
                    if (k.verb == TerminalVerb.Cancel && panel == TerminalPanel.Main) { wantsExit = true; KeyAccepted?.Invoke(); return; }
                    Act(k.verb);
                    return;
                }
            return;
        }
        if (panel == TerminalPanel.Main)
        {
            var spacing = ItemSpacing;
            for (var i = 0; i < ItemCount; i++)
            {
                var r0 = ItemRow(i);
                if (row != r0 && !(spacing == 2 && row == r0 + 1)) continue;
                if (col < BarLeft || col >= BarLeft + BarWidth) return;
                if (i == bar) Act(TerminalVerb.Select);
                else if (SetBar(i)) { hasRefusal = false; Layout(); }
                return;
            }
        }
        else if (panel == TerminalPanel.List)
        {
            var j = row - (TableTop + 3);
            if (j < 0 || j >= Mathf.Min(content.list.jobs.Length, MaxJobs) || col <= BoxLeft || col >= BoxRight) return;
            if (j == listBar) Act(TerminalVerb.Select);
            else if (SetListBar(j)) { hasRefusal = false; Layout(); }
        }
    }

    int ItemSpacing => ItemCount <= 4 ? 2 : 1;
    int ClampItem(int i) => Mathf.Clamp(i, 0, ItemCount - 1);

    bool SetBar(int i)
    {
        i = ClampItem(i);
        if (i == bar) return false;
        bar = i;
        return true;
    }

    bool SetListBar(int i)
    {
        var jobs = Mathf.Min(content.list.jobs.Length, MaxJobs);
        i = Mathf.Clamp(i, 0, Mathf.Max(0, jobs - 1));
        if (i == listBar) return false;
        listBar = i;
        return true;
    }

    bool SetScroll(int s)
    {
        s = Mathf.Clamp(s, 0, MaxScroll);
        if (s == scroll) return false;
        scroll = s;
        return true;
    }

    bool SetHelpScroll(int s)
    {
        s = Mathf.Clamp(s, 0, Mathf.Max(0, helpRows.Count - HelpView));
        if (s == helpScroll) return false;
        helpScroll = s;
        return true;
    }

    void SetPanel(TerminalPanel p)
    {
        if (p == panel) return;
        panel = p;
        PanelChanged?.Invoke(p);
    }

    void OpenItem(int i)
    {
        memory.lastItem = i;
        var memos = content.memos.Length;
        if (i < memos) OpenMemo(i, false);
        else if (i == PlanItem) OpenPlan();
        else if (i == ListItem) { listBar = 0; SetPanel(TerminalPanel.List); }
        else OpenHelp();
    }

    // N5: the plan as the page opens (a snapshot; the map's hook through the screen). The hook is another line's code and this
    // runs inside the key handling, so a throw is logged and the page says there is no plan.
    void OpenPlan()
    {
        plan = null;
        if (planSource != null)
        {
            try { plan = planSource(); }
            catch (Exception e) { Debug.LogException(e); plan = null; }
        }
        SetPanel(TerminalPanel.Plan);
        PlanOpened?.Invoke(plan);
    }

    void OpenMemo(int m, bool atEnd)
    {
        memo = m;
        memory.read[m] = true;
        memory.lastItem = m;
        SetPanel(TerminalPanel.Doc);
        BuildDoc();
        scroll = atEnd ? MaxScroll : 0;
        MemoOpened?.Invoke(m);
    }

    void OpenHelp()
    {
        if (panel == TerminalPanel.Help) return;
        helpFrom = panel;
        helpScroll = 0;
        SetPanel(TerminalPanel.Help);
    }

    void ToMain()
    {
        SetPanel(TerminalPanel.Main);
        bar = ClampItem(memory.lastItem);
    }

    // ---------------------------------------------------------------- layout

    /// <summary>Lay the current panel out again (the clock's minute, a face swap, a new namer). Only real changes reach the grid.</summary>
    public void Refresh() => Layout();

    /// <summary>
    /// The language changed (W18): the same machine shows the new language's content set. The sets share their shape (the
    /// same memos, jobs and help rows), so the panel, the bar, the memo and the scroll stay where they are (clamped), and
    /// the run's read marks carry over. The change cuts (no motion).
    /// </summary>
    public void SetContent(FrontRoomsTerminalContent next)
    {
        if (next == null || next == content) return;
        content = next;
        var n = content.memos.Length;
        if (memory.read.Length != n)
        {
            var read = new bool[n];
            Array.Copy(memory.read, read, Mathf.Min(n, memory.read.Length));
            memory.read = read;
        }
        memo = Mathf.Clamp(memo, 0, Mathf.Max(0, n - 1));
        bar = ClampItem(bar);
        listBar = Mathf.Clamp(listBar, 0, Mathf.Max(0, Mathf.Min(content.list.jobs.Length, MaxJobs) - 1));
        Layout();
        motion = default;
    }

    /// <summary>
    /// The current panel's lines (<see cref="PanelTranscript"/>) as this machine would write them from another copy of its set,
    /// without touching what the tube shows (research/localization/README.md section 10.2 row 1: the iPad's TEXT panel in the
    /// player's language while the terminal shows another, e.g. English for want of a copy or a face; FrontRoomsInspectTerminal).
    /// A twin machine with the same run memory takes this one's panel, bar, memo, lists, help, refusal, names and plan, and lays
    /// them out with the copy's words; DOC's scroll is carried in proportion (the top stays the top, the end the end), since the
    /// copy wraps its lines its own way. A copy of another shape (memos, jobs or help rows) is not used: the screen's own lines.
    /// </summary>
    public string TranscriptIn(FrontRoomsTerminalContent copy)
    {
        if (copy == null || copy == content || textOnly) return PanelTranscript;
        if (copy.memos.Length != content.memos.Length || copy.list.jobs.Length != content.list.jobs.Length
            || copy.help.rows.Length != content.help.rows.Length) return PanelTranscript;
        if (twin == null) twin = new FrontRoomsTerminal(this);
        twin.Mirror(this, copy);
        return twin.PanelTranscript;
    }

    void Mirror(FrontRoomsTerminal from, FrontRoomsTerminalContent words)
    {
        content = words;
        panel = from.panel;                           // set directly: a twin raises nothing
        bar = from.bar;
        listBar = from.listBar;
        memo = from.memo;
        helpScroll = from.helpScroll;
        helpFrom = from.helpFrom;
        hasRefusal = from.hasRefusal;
        refusal = from.refusal;
        namer = from.namer;
        softKeyMode = from.softKeyMode;
        planOffered = from.planOffered;
        plan = from.plan;
        open = from.open;
        scroll = from.scroll;
        if (panel == TerminalPanel.Doc)
        {
            BuildDoc();
            var max = MaxScroll;
            var fromMax = from.MaxScroll;
            scroll = from.scroll <= 0 || fromMax <= 0 ? 0 : from.scroll >= fromMax ? max : Mathf.RoundToInt((float)from.scroll * max / fromMax);
        }
        Layout();
    }

    void Layout()
    {
        var g = scratch;
        g.Face = grid.Face;
        g.ResetChecks();
        layoutExtra = 0;
        laidBox = TerminalBox.None;
        g.Clear(FrontRoomsTerminalPalette.Field);
        transcript.Clear();
        transcriptText = null;
        TitleLine(g);
        switch (panel)
        {
            case TerminalPanel.Main: LayoutMain(g); break;
            case TerminalPanel.Doc: LayoutDoc(g); break;
            case TerminalPanel.List: LayoutList(g); break;
            case TerminalPanel.Help: LayoutHelp(g); break;
            case TerminalPanel.Plan: LayoutPlan(g); break;
        }
        var message = hasRefusal ? RefusalText(refusal) : PanelMessage();
        if (!string.IsNullOrEmpty(message))
        {
            g.Put(TextCol, MessageRow, message, FrontRoomsTerminalPalette.Bright, MessageWidth);
            T(message);
        }
        FooterLine(g);
        LayoutMissing = g.Missing;
        LayoutClipped = g.Clipped + layoutExtra;
        grid.CopyFrom(g);
    }

    void T(string s)
    {
        if (!string.IsNullOrEmpty(s)) transcript.Add(s.Trim());
    }

    string X(string s, int n = 0, int m = 0) => content.Expand(s, Unread, n, m);

    string Title()
    {
        switch (panel)
        {
            case TerminalPanel.Doc: return content.titles.doc;
            case TerminalPanel.List: return content.titles.list;
            case TerminalPanel.Help: return content.titles.help;
            case TerminalPanel.Plan: return content.plan.title;
            default: return content.titles.main;
        }
    }

    void TitleLine(FrontRoomsTerminalGrid g)
    {
        var a = FrontRoomsTerminalPalette.Title;
        g.Fill(0, TitleRow, FrontRoomsTerminalGrid.Cols, 1, ' ', a);
        var program = X(content.program);
        var title = X(Title());
        var clock = FrontRoomsTerminalContent.Clock(FrontRoomsTerminalContent.Now);
        g.Put(1, TitleRow, program, a);
        g.PutCentred(TitleRow, title, a);
        g.PutRight(78, TitleRow, clock, a);
        T(program + "  " + title + "  " + clock);
    }

    void LayoutMain(FrontRoomsTerminalGrid g)
    {
        var face = g.Face;
        var headline = X(content.main.headline);
        var unread = Unread;
        var second = unread > 0 ? X(content.main.second) : X(content.main.secondNone);
        if (face != null)
        {
            // the second line keeps one blank row above the first item; it gives up its gap under the headline first
            var headBottom = HeadingRow + Mathf.Max(face.Headline.Height, 1);
            var secondTop = Mathf.Max(headBottom, Mathf.Min(headBottom + 1, ItemsTopRow - 1 - Mathf.Max(face.Second.Height, 1)));
            // BlockTextFit: words too long for the block type are written whole in plain type, never cut
            g.BlockTextFit(headline, face.Headline, HeadingRow, FrontRoomsTerminalPalette.Bright);
            g.BlockTextFit(second, face.Second, secondTop, FrontRoomsTerminalPalette.Field);
        }
        T(headline);
        T(second);
        for (var i = 0; i < ItemCount; i++)
        {
            var row = ItemRow(i);
            if (row > BodyBottom) { layoutExtra++; break; }
            string label, right = "";
            var mark = false;
            if (i < content.memos.Length)
            {
                var m = content.memos[i];
                label = X(m.index);
                right = X(m.date);
                mark = !memory.read[i];
            }
            else if (i == PlanItem) label = X(content.plan.item);
            else if (i == ListItem) label = X(content.main.listItem);
            else label = X(content.main.helpItem);
            var a = i == bar ? FrontRoomsTerminalPalette.Bar : FrontRoomsTerminalPalette.Field;
            if (i == bar) g.Fill(BarLeft, row, BarWidth, 1, ' ', a);
            if (mark) g.Set(MarkCol, row, 0xFE, a);
            var room = (string.IsNullOrEmpty(right) ? ItemRight + 1 : ItemRight - FrontRoomsTerminalFace.Cells(right)) - ItemCol;
            g.Put(ItemCol, row, label, a, Mathf.Max(0, room));
            if (!string.IsNullOrEmpty(right)) g.PutRight(ItemRight, row, right, a);
            T(string.IsNullOrEmpty(right) ? label : label + "  " + right);
        }
    }

    void BuildDoc()
    {
        doc.Clear();
        if (content.memos.Length == 0) return;
        var m = content.memos[Mathf.Clamp(memo, 0, content.memos.Length - 1)];
        doc.Add(new DocLine { kind = DocKind.Rule });
        foreach (var f in m.head) doc.Add(new DocLine { kind = DocKind.Field, label = X(f.label), text = X(f.value) });
        doc.Add(new DocLine { kind = DocKind.Rule });
        doc.Add(new DocLine { kind = DocKind.Blank });
        foreach (var para in m.body)
        {
            if (string.IsNullOrEmpty(para)) { doc.Add(new DocLine { kind = DocKind.Blank }); continue; }
            wrapped.Clear();
            Wrap(X(para), RuleWidth, wrapped);
            foreach (var w in wrapped) doc.Add(new DocLine { kind = DocKind.Text, text = w });
        }
        if (!string.IsNullOrEmpty(m.sign))
        {
            doc.Add(new DocLine { kind = DocKind.Blank });
            doc.Add(new DocLine { kind = DocKind.Text, text = X(m.sign) });
        }
    }

    // W18: the width counts cells (a full-width character takes two). A line breaks at its last space within the width, else
    // (a CJK line has none) after the last character that fits, never inside a full-width glyph. English breaks as before.
    static void Wrap(string s, int width, List<string> into)
    {
        var start = 0;
        while (start < s.Length)
        {
            var cells = 0;
            var end = start;
            while (end < s.Length && cells + FrontRoomsTerminalFace.Cells(s[end]) <= width) cells += FrontRoomsTerminalFace.Cells(s[end++]);
            if (end >= s.Length) { into.Add(s.Substring(start)); break; }
            if (end == start) end = start + 1;   // one glyph wider than the width: it goes alone
            var cut = s.LastIndexOf(' ', end, end - start + 1);
            if (cut <= start) cut = end;
            into.Add(s.Substring(start, cut - start).TrimEnd());
            start = cut;
            while (start < s.Length && s[start] == ' ') start++;
        }
    }

    void LayoutDoc(FrontRoomsTerminalGrid g)
    {
        BuildDoc();
        laidBox = PageBox;
        scroll = Mathf.Clamp(scroll, 0, MaxScroll);
        var heading = X(content.words.memoOf, memo + 1, content.memos.Length);
        g.Put(TextCol, HeadingRow, heading, FrontRoomsTerminalPalette.Bright);
        T(heading);
        var more = MoreText(scroll > 0, scroll < MaxScroll);
        if (more != null) g.PutRight(78, HeadingRow, more, FrontRoomsTerminalPalette.Bright);
        for (var r = 0; r < BodyRows; r++)
        {
            var k = scroll + r;
            if (k >= doc.Count) break;
            var line = doc[k];
            var row = BodyTop + r;
            switch (line.kind)
            {
                case DocKind.Rule: g.Fill(TextCol, row, RuleWidth, 1, 0xC4, FrontRoomsTerminalPalette.Field); break;
                case DocKind.Field:
                    g.Put(TextCol, row, line.label, FrontRoomsTerminalPalette.Bright, ValueCol - TextCol - 1);
                    g.Put(ValueCol, row, line.text, FrontRoomsTerminalPalette.Field, BoxRight + 1 - ValueCol);
                    T(line.label + " " + line.text);
                    break;
                case DocKind.Text:
                    g.Put(TextCol, row, line.text, FrontRoomsTerminalPalette.Field, RuleWidth);
                    T(line.text);
                    break;
            }
        }
    }

    string MoreText(bool up, bool down)
    {
        if (!up && !down) return null;
        var w = content.words.more;
        return up && down ? w + " - +" : up ? w + " -" : w + " +";
    }

    void Box(FrontRoomsTerminalGrid g, int left, int right, int top, int bottom)
    {
        var a = FrontRoomsTerminalPalette.Field;
        g.Set(left, top, 0xDA, a); g.Fill(left + 1, top, right - left - 1, 1, 0xC4, a); g.Set(right, top, 0xBF, a);
        for (var r = top + 1; r < bottom; r++) { g.Set(left, r, 0xB3, a); g.Set(right, r, 0xB3, a); }
        g.Set(left, bottom, 0xC0, a); g.Fill(left + 1, bottom, right - left - 1, 1, 0xC4, a); g.Set(right, bottom, 0xD9, a);
    }

    void LayoutList(FrontRoomsTerminalGrid g)
    {
        var list = content.list;
        var heading = X(list.heading);
        if (!string.IsNullOrEmpty(heading)) { g.Put(TextCol, HeadingRow, heading, FrontRoomsTerminalPalette.Bright, RuleWidth); T(heading); }
        var jobs = Mathf.Min(list.jobs.Length, MaxJobs);
        if (list.jobs.Length > MaxJobs) layoutExtra++;
        var bottom = TableTop + 3 + jobs + 1;
        Box(g, BoxLeft, BoxRight, TableTop, bottom);
        laidBox = new TerminalBox(BoxLeft, TableTop, BoxRight, bottom);
        var sep = TableTop + 2;
        g.Set(BoxLeft, sep, 0xC3, FrontRoomsTerminalPalette.Field);
        g.Fill(BoxLeft + 1, sep, BoxRight - BoxLeft - 1, 1, 0xC4, FrontRoomsTerminalPalette.Field);
        g.Set(BoxRight, sep, 0xB4, FrontRoomsTerminalPalette.Field);
        var head = new StringBuilder();
        for (var c = 0; c < ListCols.Length && c < list.columns.Length; c++)
        {
            var s = X(list.columns[c]);
            g.Put(ListCols[c], TableTop + 1, s, FrontRoomsTerminalPalette.Bright, ListWidths[c]);
            if (head.Length > 0) head.Append("  ");
            head.Append(s);
        }
        T(head.ToString());
        for (var j = 0; j < jobs; j++)
        {
            var job = list.jobs[j];
            var row = TableTop + 3 + j;
            var a = j == listBar ? FrontRoomsTerminalPalette.Bar : FrontRoomsTerminalPalette.Field;
            if (j == listBar) g.Fill(BoxLeft + 1, row, BoxRight - BoxLeft - 1, 1, ' ', a);
            var cells = new[] { job.job, job.document, job.owner, job.pages, job.status };
            var line = new StringBuilder();
            for (var c = 0; c < cells.Length; c++)
            {
                var s = X(cells[c]);
                g.Put(ListCols[c], row, s, a, ListWidths[c]);
                if (line.Length > 0) line.Append("  ");
                line.Append(s);
            }
            T(line.ToString());
        }
    }

    void LayoutHelp(FrontRoomsTerminalGrid g)
    {
        var heading = X(content.help.heading);
        g.Put(TextCol, HeadingRow, heading, FrontRoomsTerminalPalette.Bright, RuleWidth);
        T(heading);
        helpRows.Clear();
        for (var i = 0; i < content.help.rows.Length; i++)
        {
            TerminalAction action;
            if (!Enum.TryParse(content.help.rows[i].action, true, out action)) { layoutExtra++; continue; }
            if (!string.IsNullOrEmpty(Name(action))) helpRows.Add(i);
        }
        helpScroll = Mathf.Clamp(helpScroll, 0, Mathf.Max(0, helpRows.Count - HelpView));
        var shown = Mathf.Min(HelpView, helpRows.Count - helpScroll);
        var more = MoreText(helpScroll > 0, helpScroll + shown < helpRows.Count);
        if (more != null) g.PutRight(78, HeadingRow, more, FrontRoomsTerminalPalette.Bright);
        // the key column fits the longest name of this label set (touch: "Tap it again"), the box the longest line
        var keyWidth = HelpKeyWidth;
        var textWidth = 0;
        for (var k = 0; k < shown; k++)
        {
            var row = content.help.rows[helpRows[helpScroll + k]];
            TerminalAction action;
            Enum.TryParse(row.action, true, out action);
            keyWidth = Mathf.Max(keyWidth, FrontRoomsTerminalFace.Cells(Name(action)));
            textWidth = Mathf.Max(textWidth, FrontRoomsTerminalFace.Cells(X(row.text)));
        }
        var textCol = Mathf.Max(HelpTextCol, HelpKeyCol + keyWidth + 1);
        var right = Mathf.Clamp(textCol + textWidth + 1, HelpRight, BoxRight);
        Box(g, BoxLeft, right, TableTop, TableTop + 1 + shown + 1);
        laidBox = new TerminalBox(BoxLeft, TableTop, right, TableTop + 1 + shown + 1);
        for (var k = 0; k < shown; k++)
        {
            var row = content.help.rows[helpRows[helpScroll + k]];
            TerminalAction action;
            Enum.TryParse(row.action, true, out action);
            var key = Name(action);
            var text = X(row.text);
            g.Put(HelpKeyCol, TableTop + 1 + k, key, FrontRoomsTerminalPalette.Bright, textCol - HelpKeyCol - 1);
            g.Put(textCol, TableTop + 1 + k, text, FrontRoomsTerminalPalette.Field, right - textCol);
            T(key + "  " + text);
        }
    }

    /// <summary>
    /// N5's FLOOR PLAN page (FrontRoomsTerminalPlan; 20_design section 11 item 2): the heading on row 3, the plan as the page opened
    /// it (a snapshot: the clock's minute, a face swap or another language lay it out again from the same plan), the legend on the
    /// message line (the full square, here; the arrow, the way to the goal). The transcript adds what the picture says in words:
    /// the goal's word, or the edge's label, and the route's turns (wayOn / wayOff), for the TEXT panel.
    /// </summary>
    void LayoutPlan(FrontRoomsTerminalGrid g)
    {
        laidBox = PageBox;
        var w = content.plan;
        var heading = X(w.heading);
        g.Put(TextCol, HeadingRow, heading, FrontRoomsTerminalPalette.Bright, RuleWidth);
        T(heading);
        if (plan == null)
        {
            planMessage = X(w.none);
            return;
        }
        var goalWord = X(plan.goal == FrontRoomsTerminalPlan.GoalKind.Station ? w.station : w.exit);
        var facts = plan.DrawPage(g, goalWord, FrontRoomsTerminalPalette.Field, FrontRoomsTerminalPalette.Bright, planLegs);
        var here = "\u25A0 " + X(w.here);
        if (plan.goal == FrontRoomsTerminalPlan.GoalKind.None)
        {
            planMessage = here + "   " + X(w.noWay);
            return;
        }
        planMessage = here + "   \u2192 " + X(w.way).Replace("{GOAL}", goalWord);
        if (facts.goalOnPage) T(goalWord);
        else if (facts.label != null) T(facts.label);
        if (facts.routed && planLegs.Count > 0)
            T(X(facts.goalOnPage ? w.wayOn : w.wayOff).Replace("{LEGS}", Legs(w)).Replace("{GOAL}", goalWord));
    }

    // The route's turns from here in the reader's words: ahead, right, back, left, joined by then.
    string Legs(FrontRoomsTerminalContent.PlanPage w)
    {
        var sb = new StringBuilder();
        for (var k = 0; k < planLegs.Count; k++)
        {
            if (k > 0) sb.Append(X(w.then));
            switch (planLegs[k])
            {
                case FrontRoomsTerminalPlan.Up: sb.Append(X(w.ahead)); break;
                case FrontRoomsTerminalPlan.Right: sb.Append(X(w.right)); break;
                case FrontRoomsTerminalPlan.Down: sb.Append(X(w.back)); break;
                default: sb.Append(X(w.left)); break;
            }
        }
        return sb.ToString();
    }

    string PanelMessage()
    {
        switch (panel)
        {
            case TerminalPanel.Main:
                if (bar < content.memos.Length) return X(content.memos[bar].message);
                if (bar == PlanItem) return X(content.plan.message);
                return bar == ListItem ? X(content.main.listMessage) : X(content.main.helpMessage);
            case TerminalPanel.List:
                return listBar < content.list.jobs.Length ? X(content.list.jobs[listBar].message) : "";
            case TerminalPanel.Plan:
                return planMessage ?? "";
            default:
                return "";
        }
    }

    string RefusalText(TerminalRefusal r)
    {
        switch (r)
        {
            case TerminalRefusal.TopOfData: return X(content.refusals.topOfData);
            case TerminalRefusal.BottomOfData: return X(content.refusals.bottomOfData);
            default: return X(content.refusals.notAuthorized);
        }
    }

    string Word(TerminalAction a)
    {
        var w = content.words;
        switch (a)
        {
            case TerminalAction.Help: return softKeyMode ? w.softHelp : w.help;
            case TerminalAction.Select: return softKeyMode ? w.softSelect : w.select;
            case TerminalAction.Cancel: return softKeyMode ? w.softCancel : w.cancel;
            case TerminalAction.Exit: return w.exit;
            case TerminalAction.Page: return w.page;
            default: return "";
        }
    }

    static TerminalVerb VerbOf(TerminalAction a)
    {
        switch (a)
        {
            case TerminalAction.Select: return TerminalVerb.Select;
            case TerminalAction.Cancel: return TerminalVerb.Cancel;
            case TerminalAction.Exit: return TerminalVerb.Exit;
            case TerminalAction.Help: return TerminalVerb.Help;
            case TerminalAction.Page: return TerminalVerb.PageDown;
            default: return TerminalVerb.None;
        }
    }

    void FooterLine(FrontRoomsTerminalGrid g)
    {
        softKeys.Clear();
        var col = 1;
        var actions = softKeyMode ? SoftRow[(int)panel] : KeyRow[(int)panel];
        foreach (var action in actions)
        {
            if (softKeyMode)
            {
                var label = " " + Word(action) + " ";
                var cells = FrontRoomsTerminalFace.Cells(label);
                if (col + cells > 79) { layoutExtra++; break; }
                g.Put(col, FooterRow, label, FrontRoomsTerminalPalette.SoftKey);
                softKeys.Add(new SoftKey { from = col, to = col + cells - 1, verb = VerbOf(action) });
                col += cells + 2;
            }
            else
            {
                var name = Name(action);
                if (string.IsNullOrEmpty(name)) continue;
                var word = "=" + Word(action);
                var nameCells = FrontRoomsTerminalFace.Cells(name);
                var wordCells = FrontRoomsTerminalFace.Cells(word);
                if (col + nameCells + wordCells > 79) { layoutExtra++; break; }
                g.Put(col, FooterRow, name, FrontRoomsTerminalPalette.Bright);
                g.Put(col + nameCells, FooterRow, word, FrontRoomsTerminalPalette.Field);
                col += nameCells + wordCells + 2;
            }
        }
    }
}
