using System;
using System.Globalization;
using UnityEngine;

/// <summary>What a terminal's PC plays before its program's page is on the tube (power_on 20_design section 3).</summary>
public enum TerminalBootKind
{
    /// <summary>Nothing: the program runs and the panel machine's page is on the tube.</summary>
    None,
    /// <summary>The full boot (5.62 s, section 3.1): the tube's own power-on, the BIOS's self test, DOS 4.01 and AUTOEXEC, then the
    /// program clears to its field and paints MAIN top first.</summary>
    Full,
    /// <summary>MONITOR WAKE (1.8 s, section 3.4c): the PC never stopped, the monitor was off: the tube's own power-on over the
    /// program's current page as it is; READ once it is over.</summary>
    MonitorWake,
    /// <summary>BLANK WAKE (0.22 s, section 3.4c): the program's own blanker had the screen black with the tube on: the page
    /// repaints top first, two rows a tick.</summary>
    BlankWake,
}

/// <summary>
/// The office terminal's power-on, as data and as the player of that data (game visual, 2026-12-09). Red, 2026-12-09 10:28:
/// "让平面视觉做一个手机最开始开机的界面和电脑开机的界面（界面指的不只是一个静帧，也是开机的motion transition）". 平面视觉 designed it
/// (research/power_on/20_design.md section 3, sheet VL559) and exported it as 游戏视觉 asked, a JSON timeline of text-mode
/// operations, not video: W/iconography/power_on/out/build/term_boot/script.json, copied unchanged to
/// Resources/Terminal/Boot/script.json (<see cref="ScriptPath"/>). Its keyframes.json is the same script compiled on 1/60 s ticks,
/// the cell-for-cell check of the clone harness; the rules here are its compiler's (W/iconography/power_on/tools/term_boot.py,
/// Boot.build / Boot.state / Wake.state), number for number:
///   - an event at te is applied once the clock reaches te - <see cref="Eps"/>, in the file's order;
///   - before "cls" the raster is black (CP437 blank, attribute 0x00); "cls" clears to its attribute (0x07, grey on black), puts
///     the print row at the top and turns the cursor on;
///   - "line" prints its text from column 0 of the print row in its attribute and moves to the next row ("a newline on row 25
///     scrolls the whole screen up one row (DOS), the new row blank 0x07"; the script is laid out never to need it: its last DOS
///     line is on row 23 and the cursor waits on row 24, out of the raster's rounded corners); "countline" is a blank line whose
///     row the "count" events overwrite in place (the BIOS rewriting its memory figures); "sound" is an event for 声音设计 only;
///   - the cursor (section 3.3): VGA's underline at column 0 of the print row, from "cls" until the program starts, on for
///     <see cref="CursorBlink"/> and off for as long ("the terminals' photosafe step, 41 section 3.5, not VGA's 0.23 s"), phase
///     counted from "cls";
///   - "program" (5.40 s): the program clears to its field (FIELD 0x17) and paints its page top first, two rows a tick (1/60 s),
///     13 ticks, OFFICE MEMO's own page motion (41 section 4.2a, FrontRoomsTerminalMotion's Paint); a cut when Camera motion is
///     Off or the raster is the CPU's (as the machine's own moves, <see cref="Paint"/>);
///   - the wakes (script "wakes"): MONITOR shows the program's page as it is from 0 s and is ready at its ready_t (1.8 s); BLANK
///     shows the field with the first 2 (k + 1) rows of the page at tick k (Wake.state), ready at its ready_t (0.2167 s).
/// The page the program paints is the panel machine's own (FrontRoomsTerminal's grid), whatever the content set or the clock
/// says then: the script's MAIN in keyframes.json is terminal_20's on the export day (main.json), a check, not a picture.
/// Pure C# on the caller's clock (FrontRoomsTerminalScreen: the tube's clock, the close-up's while read). The file is read once
/// (<see cref="HasScript"/>); after that nothing here allocates: the text is held as CP437 codes, the PC's text buffer is two
/// fixed arrays, a frame applies the events due and writes only cells that change (FrontRoomsTerminalGrid compares first).
/// </summary>
public sealed class FrontRoomsTerminalBoot
{
    /// <summary>The script under Resources (a TextAsset): a copy of 平面视觉's script.json.</summary>
    public const string ScriptPath = "Terminal/Boot/script";
    /// <summary>term_boot.py's EPS: a time is reached this much early (its ticks are n / 60 exactly; a game clock sums frames).</summary>
    public const double Eps = 1e-6;
    /// <summary>The file's times are rounded to 4 decimals (export_data.py round(t, 4)): a ready time counts as reached this close.</summary>
    public const double ReadyTolerance = 1e-4;
    /// <summary>The cursor's state length (section 3.3: "Blink 0.34 s on, 0.34 s off: the terminals' photosafe step").</summary>
    public const double CursorBlink = .34;
    /// <summary>READ is offered from here in a full boot: the tube's picture is open (dot to line 0.30 s, line to picture 0.30 s;
    /// section 1 T4 "E · READ is offered from the moment the picture is open (0.6 s)").</summary>
    public const double ReadFrom = .6;
    /// <summary>One step of the program's paint: a tick (FrontRoomsTerminalMotion.StepSeconds, kept as a double for the check).</summary>
    public const double PaintStep = 1.0 / 60.0;
    /// <summary>Rows the program's paint writes a tick (FrontRoomsTerminalMotion.PaintRowsPerStep).</summary>
    public const int PaintRows = FrontRoomsTerminalMotion.PaintRowsPerStep;
    /// <summary>The sound event at the switch (section 4, the proposed name; the script's "power_on" carries no name of its own).</summary>
    public const string PowerOnSound = "TerminalPowerOn";
    /// <summary>DOS and the BIOS: light grey on black (the count lines carry no attribute of their own).</summary>
    public const byte DosAttr = 0x07;

    const int Cols = FrontRoomsTerminalGrid.Cols, Rows = FrontRoomsTerminalGrid.Rows, Cells = Cols * Rows;
    const byte Blank = 0x20;

    // ---------------------------------------------------------------- the file (JsonUtility's view of it)

    // Fields the file leaves out stay null or 0: JsonUtility runs no initialiser for them, so every read here checks.
    [Serializable] public sealed class ScriptEvent { public double t; public string op, text, attr, @event; }
    [Serializable] public sealed class ScriptWake { public double ready_t; }
    [Serializable] public sealed class ScriptWakes { public ScriptWake monitor, blank; }
    [Serializable] public sealed class ScriptFile { public ScriptEvent[] events; public ScriptWakes wakes; }

    enum Op : byte { Other, PowerOn, Cls, Line, CountLine, Count, Sound, Program }

    // The script compiled once: times, operations, CP437 text, attributes, sound names, the program's time and the wakes' ready times.
    sealed class Script
    {
        public double[] t = new double[0];
        public Op[] op = new Op[0];
        public byte[][] text = new byte[0][];
        public byte[] attr = new byte[0];
        public string[] sound = new string[0];
        public bool full;
        // the spec's numbers (section 3.4c), for a file that leaves the wakes out
        public double monitorReady = 1.8, blankReady = 13.0 / 60.0;
    }

    static Script script;
    static bool scriptTried;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        script = null;
        scriptTried = false;
    }

    static Script Data
    {
        get
        {
            if (scriptTried) return script;
            scriptTried = true;
            var asset = Resources.Load<TextAsset>(ScriptPath);
            if (asset == null) Debug.LogWarning("[FrontRoomsTerminalBoot] no boot script at Resources/" + ScriptPath + ".json: a full boot is refused; the wakes keep the spec's times.");
            script = Compile(asset != null ? asset.text : null);
            return script;
        }
    }

    /// <summary>The script is loaded and holds a full boot (a "cls" and a "program"); the wakes need no file.</summary>
    public static bool HasScript => Data.full;

    static Script Compile(string json)
    {
        var s = new Script();
        ScriptFile file = null;
        if (!string.IsNullOrEmpty(json))
        {
            try { file = JsonUtility.FromJson<ScriptFile>(json); }
            catch (Exception e) { Debug.LogWarning("[FrontRoomsTerminalBoot] bad boot script: " + e.Message); }
        }
        if (file == null) return s;
        var events = file.events ?? new ScriptEvent[0];
        var n = events.Length;
        s.t = new double[n];
        s.op = new Op[n];
        s.text = new byte[n][];
        s.attr = new byte[n];
        s.sound = new string[n];
        bool cls = false, program = false, ordered = true;
        for (var i = 0; i < n; i++)
        {
            var e = events[i] ?? new ScriptEvent();
            s.t[i] = e.t;
            if (i > 0 && e.t < s.t[i - 1]) ordered = false;
            s.op[i] = OpOf(e.op);
            s.text[i] = Codes(e.text);
            s.attr[i] = AttrOf(e.attr);
            s.sound[i] = e.@event;
            if (s.op[i] == Op.Cls) cls = true;
            if (s.op[i] == Op.Program) program = true;
        }
        // the events play in the file's order (term_boot.py: a loop over the list that stops at the first one not due)
        if (!ordered) Debug.LogWarning("[FrontRoomsTerminalBoot] the boot script's events are not in time order: they play in the file's order.");
        s.full = cls && program;
        if (file.wakes != null)
        {
            if (file.wakes.monitor != null && file.wakes.monitor.ready_t > 0) s.monitorReady = file.wakes.monitor.ready_t;
            if (file.wakes.blank != null && file.wakes.blank.ready_t > 0) s.blankReady = file.wakes.blank.ready_t;
        }
        return s;
    }

    static Op OpOf(string op)
    {
        switch (op)
        {
            case "power_on": return Op.PowerOn;
            case "cls": return Op.Cls;
            case "line": return Op.Line;
            case "countline": return Op.CountLine;
            case "count": return Op.Count;
            case "sound": return Op.Sound;
            case "program": return Op.Program;
            default: return Op.Other;
        }
    }

    // "0x07" -> 7; none (the count lines) -> DOS grey on black.
    static byte AttrOf(string a)
    {
        if (string.IsNullOrEmpty(a)) return DosAttr;
        var hex = a.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? a.Substring(2) : a;
        return byte.TryParse(hex, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var b) ? b : DosAttr;
    }

    // The text as the PC's buffer holds it: CP437 codes (FrontRoomsTerminalFace.ToCode; anything else '?', as term_boot.py's
    // Face.code), at most one row.
    static byte[] Codes(string text)
    {
        if (string.IsNullOrEmpty(text)) return new byte[0];
        var n = Mathf.Min(text.Length, Cols);
        var codes = new byte[n];
        for (var i = 0; i < n; i++)
        {
            var c = FrontRoomsTerminalFace.ToCode(text[i]);
            codes[i] = (byte)(c >= 0 && c < 256 ? c : '?');
        }
        return codes;
    }

    // ---------------------------------------------------------------- one terminal's boot

    // the PC's own text buffer (VGA text mode: a CP437 code and an attribute a cell, row 0 first), written by the BIOS and DOS
    readonly byte[] code = new byte[Cells], attr = new byte[Cells];
    TerminalBootKind kind;
    double clock, cursorFrom, programAt;
    int next, row, countRow = -1;
    bool cursorOn, inProgram, blanked;

    /// <summary>A sound event of the script (its name), raised as it plays; the screen passes it on (声音设计 decides; nothing plays).</summary>
    public Action<string> Sound;

    /// <summary>The kind playing now (None: the program's page is on the tube, or the blanker's black).</summary>
    public TerminalBootKind Kind => kind;
    public bool Running => kind != TerminalBootKind.None;
    /// <summary>Seconds since the switch (a full boot, the monitor wake) or the wake (negative while a blank wake waits out 0.34 s).</summary>
    public double Clock => clock;
    /// <summary>The program has taken the tube (a full boot from 5.40 s): its field, then its page painted in.</summary>
    public bool InProgram => inProgram;
    /// <summary>The program's page paints in (two rows a tick); false: it cuts in. The screen sets it each frame (the GPU raster and
    /// Camera motion on, as for every move of the machine).</summary>
    public bool Paint = true;

    /// <summary>The program's own screen blanker: the screen black, the tube on, until a wake or a boot. Setting it never starts or
    /// stops a boot.</summary>
    public bool Blanked
    {
        get => blanked;
        set => blanked = value;
    }

    /// <summary>
    /// Start a boot or a wake at <paramref name="start"/> seconds (0; a blank wake that waits starts below 0 and shows black until
    /// 0). False: None, or a full boot with no script. Any boot running is replaced; the blanker ends.
    /// </summary>
    public bool Begin(TerminalBootKind k, double start = 0)
    {
        if (k == TerminalBootKind.None || (k == TerminalBootKind.Full && !Data.full)) return false;
        kind = k;
        clock = start;
        next = 0;
        row = 0;
        countRow = -1;
        cursorOn = false;
        cursorFrom = 0;
        inProgram = false;
        programAt = 0;
        blanked = false;
        // before "cls" the raster is black (script rules.before_cls): a CP437 blank on attribute 0x00
        for (var i = 0; i < Cells; i++) { code[i] = Blank; attr[i] = 0x00; }
        Run();
        return true;
    }

    /// <summary>The boot or wake ends where it is (the ready page is the program's own). The blanker is not touched.</summary>
    public void Stop()
    {
        kind = TerminalBootKind.None;
        inProgram = false;
        cursorOn = false;
    }

    /// <summary>Time on the caller's clock; the events now due are applied. True when the boot or wake has reached its ready page.</summary>
    public bool Advance(double dt)
    {
        if (kind == TerminalBootKind.None) return false;
        if (dt > 0) clock += dt;
        Run();
        return Done;
    }

    /// <summary>The ready page is up: a full boot once the program's page is painted in (or cut in), a wake at its ready_t.</summary>
    public bool Done
    {
        get
        {
            switch (kind)
            {
                case TerminalBootKind.Full: return inProgram && ProgramRows >= Rows;
                case TerminalBootKind.MonitorWake: return clock >= Data.monitorReady - ReadyTolerance;
                case TerminalBootKind.BlankWake: return clock >= Data.blankReady - ReadyTolerance && BlankRows >= Rows;
                default: return false;
            }
        }
    }

    /// <summary>
    /// The close-up may open now (FrontRoomsTerminalScreen.Readable): a full boot once the tube's picture is open (<see cref="ReadFrom"/>;
    /// section 1 T4, the boot goes on inside the close-up), a monitor wake once it is ready ("READ from 1.8 s", section 3.4c), a blank
    /// wake at once (the tube is on: opening it is the player at the keyboard).
    /// </summary>
    public bool Readable
    {
        get
        {
            switch (kind)
            {
                case TerminalBootKind.Full: return clock >= ReadFrom - Eps;
                case TerminalBootKind.MonitorWake: return clock >= Data.monitorReady - ReadyTolerance;
                default: return true;
            }
        }
    }

    /// <summary>The picture's one cursor now: VGA's underline at the start of the print row while the BIOS and DOS write, in its
    /// blink's on half; off otherwise (programs switch it off: 41 section 3.5 holds, a machine's own prompt is where one types).</summary>
    public TerminalCursor Cursor
    {
        get
        {
            if (kind != TerminalBootKind.Full || !cursorOn || inProgram || clock < cursorFrom - Eps) return TerminalCursor.Off;
            var phase = (long)Math.Floor((clock - cursorFrom + Eps) / CursorBlink);
            return (phase & 1) == 0 ? new TerminalCursor(0, row, true) : TerminalCursor.Off;
        }
    }

    // The program's rows painted so far (Boot.state: none at the program's start, the field alone for a tick, then two rows a tick).
    int ProgramRows
    {
        get
        {
            if (!Paint) return Rows;
            var since = clock - programAt;
            if (since < PaintStep - Eps) return 0;
            return (int)Math.Min(Rows, PaintRows * Math.Floor((since + Eps) / PaintStep));
        }
    }

    // A blank wake's rows (Wake.state: two at once, two more a tick).
    int BlankRows
    {
        get
        {
            if (clock < 0) return 0;
            if (!Paint) return Rows;
            return (int)Math.Min(Rows, PaintRows * (Math.Floor((clock + Eps) / PaintStep) + 1));
        }
    }

    // The events now due, in the file's order.
    void Run()
    {
        if (kind != TerminalBootKind.Full) return;
        var s = Data;
        while (next < s.t.Length && s.t[next] <= clock + Eps)
        {
            var i = next++;
            switch (s.op[i])
            {
                case Op.PowerOn:
                    Raise(PowerOnSound);
                    break;
                case Op.Cls:
                    for (var k = 0; k < Cells; k++) { code[k] = Blank; attr[k] = s.attr[i]; }
                    row = 0;
                    countRow = -1;
                    cursorOn = true;
                    cursorFrom = s.t[i];
                    break;
                case Op.Line:
                case Op.CountLine:
                    Print(row, s.text[i], s.attr[i]);
                    if (s.op[i] == Op.CountLine) countRow = row;
                    if (++row >= Rows)
                    {
                        Scroll();
                        row = Rows - 1;
                        countRow--;
                    }
                    break;
                case Op.Count:
                    if (countRow >= 0) Print(countRow, s.text[i], s.attr[i]);
                    break;
                case Op.Sound:
                    Raise(s.sound[i]);
                    break;
                case Op.Program:
                    inProgram = true;
                    programAt = s.t[i];
                    cursorOn = false;
                    break;
            }
        }
    }

    void Raise(string name)
    {
        if (string.IsNullOrEmpty(name) || Sound == null) return;
        Sound(name);
    }

    // The text from column 0 of a row in one attribute, as the BIOS's and DOS's teletype output writes it (the rest of the row
    // stays as it was).
    void Print(int r, byte[] text, byte a)
    {
        if (r < 0 || r >= Rows) return;
        var o = r * Cols;
        for (var c = 0; c < text.Length && c < Cols; c++) { code[o + c] = text[c]; attr[o + c] = a; }
    }

    // DOS's scroll: every row up one, the new bottom row blank in grey on black.
    void Scroll()
    {
        Array.Copy(code, Cols, code, 0, Cells - Cols);
        Array.Copy(attr, Cols, attr, 0, Cells - Cols);
        for (var c = Cells - Cols; c < Cells; c++) { code[c] = Blank; attr[c] = DosAttr; }
    }

    // ---------------------------------------------------------------- what the tube shows

    /// <summary>
    /// The cells on the tube now into <paramref name="shown"/>: the PC's buffer while the BIOS and DOS write; the program's field
    /// with the first rows of <paramref name="page"/> (the panel machine's grid) as it paints in; the page as it is under a monitor
    /// wake; the field with the page's first rows in a blank wake; black for the blanker. Only cells that change are written.
    /// </summary>
    public void Compose(FrontRoomsTerminalGrid page, FrontRoomsTerminalGrid shown)
    {
        if (page == null || shown == null) return;
        shown.Face = page.Face;
        switch (kind)
        {
            case TerminalBootKind.Full:
                if (inProgram) PageRows(page, shown, ProgramRows);
                else
                    for (var r = 0; r < Rows; r++)
                        for (var c = 0; c < Cols; c++)
                        {
                            var i = r * Cols + c;
                            shown.Set(c, r, code[i], attr[i]);
                        }
                return;
            case TerminalBootKind.MonitorWake:
                shown.CopyFrom(page);
                return;
            case TerminalBootKind.BlankWake:
                if (clock < 0) shown.Clear(0x00);
                else PageRows(page, shown, BlankRows);
                return;
            default:
                if (blanked) shown.Clear(0x00);
                else shown.CopyFrom(page);
                return;
        }
    }

    // The page's first n rows over the program's field (FIELD, 0x17).
    static void PageRows(FrontRoomsTerminalGrid page, FrontRoomsTerminalGrid shown, int n)
    {
        var field = FrontRoomsTerminalPalette.Field;
        for (var r = 0; r < Rows; r++)
            for (var c = 0; c < Cols; c++)
            {
                if (r < n) shown.CopyCell(c, r, page);
                else shown.Set(c, r, Blank, field);
            }
    }
}
