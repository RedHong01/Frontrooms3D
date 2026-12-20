using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using UnityEngine;

/// <summary>
/// The phone's screens on the dot grid (交互设计, 12-04): the reference renderer's screen parts (W/info_type/phone/
/// lcd_render.py: warn_bar, soft_keys, heading, empty_list, scroll_bar, screen_map, screen_notes, screen_docs,
/// screen_reader, toast, screen_docked) ported call for call onto FrontRoomsPhoneCanvas (PHONE_SCREEN_SPEC.md sections
/// 5-7), from 76a6ae91 (rows give way, D24); checked against 信息设计's 4731c5d0 on 12-04 (screens 753 of 780 equal, 27
/// designed: 20_design D22, D24), and in double type against 536f02f1 (1,826 of 1,962 equal, 136 designed: D24); the floor
/// alone beside the switcher's triangles is e972b2af's (spec 6.2).
/// FrontRoomsPhoneView fills <see cref="State"/> from the game:
/// the records, its pages, selection, scroll and events, and the language tables through FrontRoomsLanguage.T, where the
/// reference draws its samples. Both type scales (T = 1, and T = 2 past the fit: D21, option C, PHONE_SCREEN_SPEC 3.4):
/// where the reference branches on t both branches are ported, but for the differences 20_design D22 and D24 name.
/// While it draws, everything a finger or the desktop pointer can use records its dots, kind and index
/// (<see cref="Targets"/>, <see cref="Areas"/>), and the lists and the reader report the scroll they drew, so the view
/// hit-tests and scrolls on the very layout that drew the mask (REQUIREMENTS K8, K22). The strip (rows 0-11) is not drawn
/// here: FrontRoomsPhoneStrip composes it and the shader lays it over the glass; the mask keeps rows 0-13 clear (E2).
/// </summary>
internal sealed class FrontRoomsPhoneScreens
{
    const int W = FrontRoomsPhoneCanvas.W, H = FrontRoomsPhoneCanvas.H, M = FrontRoomsPhoneCanvas.Margin;
    const int MTop = FrontRoomsPhoneCanvas.MatrixTop;
    // The reference's module TOFF: screen_map's name line uses it, not c.toff (the same in single type).
    const int TOff = FrontRoomsPhoneCanvas.GlyphTop1;
    // Touch growth (decision 9; N14): the palette's keys take the rows from the name line's ink down to the row above the
    // soft keys' rule; on touch each key's target is its whole 24-dot column (the four stamps, zoom - and +), so the outer
    // two reach the glass's edges, while desktop and pad grow each key 2 dots to each side and the first on to the left
    // edge; list rows end at x 140 (one clear column before the scroll bar's 141-143); the floor switcher's ends are 20
    // dots wide (its triangles at x 4-7 and 136-139) and it reaches up to the glass's top (the strip and the warn bar take
    // no input). The map's own area is not grown: a tap under the plan would place a stamp on a room the finger is not on.
    const int KeyGrow = 2, ListRight = W - 4, SwitchEnd = 20;

    // ------------------------------------------------------------------ what a finger or the pointer can use
    public const int TNone = 0, TBezel = 1, TSoft = 2, TFloorLeft = 3, TFloorRight = 4, TFloorLabel = 5, TZoomMinus = 6,
        TZoomPlus = 7, TStamp = 8, TMap = 9, TList = 10, TReader = 11;
    /// <summary>A list target's index besides an item of the view's list (0 and up): the list's room around its items, and
    /// the ForeignNote line (not an item: nothing opens it).</summary>
    public const int ListRoom = -1, ForeignLine = -2;

    /// <summary>A target in dots, inclusive: x 0-143 left to right, y 0-191 down from the glass's top.</summary>
    public struct Target
    {
        public int X0, Y0, X1, Y1, Kind, Index;
    }

    /// <summary>The keys, the switcher's parts and the list's items as drawn, grown for a finger (decision 9).</summary>
    public readonly List<Target> Targets = new List<Target>(24);
    /// <summary>What a drag pans or scrolls, under the targets: the map's area, the list's room, the reader.</summary>
    public readonly List<Target> Areas = new List<Target>(4);

    /// <summary>What to draw: FrontRoomsPhoneView fills it before <see cref="Draw"/>.</summary>
    public sealed class State
    {
        public FrontRoomsPhoneRecords Records;
        public FrontRoomsPhonePage Page;
        /// <summary>Not null: the reader, over every page.</summary>
        public FrontRoomsPhoneDocument ReaderDoc;
        /// <summary>The warn bar's word under the strip (RECHARGE or LOW BATTERY, decision 6), or null.</summary>
        public string Warn;
        /// <summary>TW6: the remedy under the warn bar (CHARGE AT AN OUTLET) until it is learned, or null.</summary>
        public string Remedy;
        /// <summary>STAND STILL TO READ while it shows (1.5 s), or null.</summary>
        public string Toast;
        // the map (screen_map)
        public int MapFloor;
        public string FloorLabel;
        /// <summary>The floor alone (B10), the switcher's row where FloorLabel would come within 2T dots of a triangle (spec
        /// 6.2); with none, FloorLabel stays.</summary>
        public string FloorAlone;
        /// <summary>The shown floor is the player's: its current room is lit and named.</summary>
        public bool Here;
        public bool Follow;
        public Vector2 Centre;
        public int Cell;
        public bool Garble;
        public int Arrow;
        /// <summary>The lost blink's off half: the arrow keeps its slot and is not drawn (spec 7.4).</summary>
        public bool ArrowOff;
        /// <summary>TR17, the map's legend under the floor switcher (FrontRoomsPhoneLegend.RowFor): -1 none, 3 its three rows
        /// (single type), 0 to 2 the one row whose turn it is (double type).</summary>
        public int Legend = -1;
        /// <summary>Touch mode: the zoom keys show (spec 7.1, E29).</summary>
        public bool Touch;
        public int StampArmed;
        // Notes and Documents (screen_notes, screen_docs)
        /// <summary>The list's documents, newest first (the view's BuildItems).</summary>
        public List<FrontRoomsPhoneDocument> Items;
        /// <summary>The ForeignNote line on top of Notes while it runs, or null.</summary>
        public string Foreign;
        /// <summary>The selection shows (key or pad navigation).</summary>
        public bool ShowSelection;
        /// <summary>The item USE opens, and so acts on: shown inverse with ShowSelection; the toast covers it on Notes and
        /// on Documents, shown or not (-1: none, the toast takes the list's middle).</summary>
        public int Selected;
        /// <summary>The list's scroll: dots of content above the list's top (the nearest line or item is drawn).</summary>
        public float Scroll;
        /// <summary>The reader's scroll: dots of memo above its top (the nearest whole line is drawn). In double type the head
        /// scrolls with the memo and its rows count too, a line's pitch (28 dots) each, the rule's included.</summary>
        public float ReaderScroll;
        /// <summary>The RULES page (交互设计, 2026-12-17): unread pages outside the records (its unread dot counts in the
        /// heading's {0} NEW), and a stamp that changes with its words (the list lays out again).</summary>
        public int ExtraUnread, Codex;
        /// <summary>TR15 (交互设计, 2026-12-17): a shown rule is unread: the DOCS soft key carries the unread dot on every page.</summary>
        public bool RulesDot;
    }

    // ------------------------------------------------------------------ what the last Draw settled
    /// <summary>The map as drawn (its origin, clamped centre and stamp tiles): a pan and a tap go on from it.</summary>
    public readonly FrontRoomsPhoneMapDots.Result Map = new FrontRoomsPhoneMapDots.Result();
    public bool MapDrawn;
    /// <summary>TR17: the map's legend was drawn (FrontRoomsPhoneLegend counts its time on the glass only then).</summary>
    public bool LegendDrawn;
    /// <summary>The list's or the reader's scroll to keep: the asked one clamped to its range, or the line or item the
    /// selection moved to.</summary>
    public float ScrollDrawn;
    /// <summary>The reader's room in dots: under the pinned head in single type, under the strip (or the warn bar) in double
    /// type, where the head scrolls with the memo. PageUp and PageDown move the lines it holds less one (the view's
    /// ReaderPaged).</summary>
    public int ReaderRoom;
    /// <summary>N30 (the key hints): the Notes or Documents list runs past the screen, so LIST does something.</summary>
    public bool ListOverflows;
    /// <summary>N30: how far the reader's text runs past the screen (ScrollDrawn's units); PAGE does something while above 0.</summary>
    public float ReaderMaxScroll;

    // ------------------------------------------------------------------ the page switch's cards (4 · 重新发牌, option B)
    // 交互设计, 2026-12-05 (Red 16:18:01 "B 点阵版"; phone_motion/final/SPEC.md section 9.2, the renderer
    // tools/native/pages.py build): what the view's page switch reads of the page as drawn, in dots, recorded by the same
    // Draw that records Targets (decision 9: one layout read by draw, hit and deal), in fixed arrays (no allocation).
    /// <summary>A card's kind (pages.py Card.kind): the list's heading or the reader's head, a list item (the ForeignNote line
    /// too), the map's switcher row, the map's area, its name line, its palette, a reader line, an empty list's words.</summary>
    public const int CardHead = 0, CardItem = 1, CardSwitch = 2, CardMap = 3, CardName = 4, CardPalette = 5, CardLine = 6,
        CardEmpty = 7;
    /// <summary>More cards than any page draws (a list of one-line items: 13 with its heading; the reader: 12).</summary>
    public const int CardMax = 48;
    /// <summary>Per card: its rows CardTop to CardBot - 1, its slot in the deal's wave (the heading and the first item share
    /// slot 0; each further item, line or map part its own), its kind, and its tick row (the gap row under a whole list
    /// item, pages.py's tick: its end + 1 while above the list's bottom - 1), -1 for none.</summary>
    public readonly int[] CardTop = new int[CardMax], CardBot = new int[CardMax], CardSlot = new int[CardMax],
        CardKind = new int[CardMax], CardTick = new int[CardMax];
    public int CardCount;
    /// <summary>The content's first row (under the warn bar while it shows) and the soft keys' rule row (H - Sk).</summary>
    public int ContentTop, SoftKeysTop;
    /// <summary>The warn bar's rows (WarnTop to WarnEnd - 1), the scroll column's (x 141-143) and the inverse selection
    /// block's (x 0-139, drawn only with key or pad navigation); -1 when not drawn.</summary>
    public int WarnTop = -1, WarnEnd = -1, BarTop = -1, BarEnd = -1, BlockTop = -1, BlockEnd = -1;
    /// <summary>The list's first item drawn (null for the ForeignNote line or none): a filing deals only when it is the new
    /// document.</summary>
    public FrontRoomsPhoneDocument FirstDoc;

    void AddCard(int top, int bot, int slot, int kind, int tick)
    {
        if (CardCount >= CardMax || bot <= top) return;
        CardTop[CardCount] = top;
        CardBot[CardCount] = bot;
        CardSlot[CardCount] = slot;
        CardKind[CardCount] = kind;
        CardTick[CardCount] = tick;
        CardCount++;
    }

    // The item USE acts on (State.Selected) on Notes or Documents, as drawn, rows selTop to selEnd - 1 (from the row above
    // its first line over its drawn lines): the toast's rows (E62; 12-04, VL523). -1 when none is drawn.
    int selTop = -1, selEnd = -1;
    // The toast's band as drawn, rows bandTop to bandEnd - 1 (-1 with no toast): a finger or a click there meets
    // the band alone, which does nothing (TargetAt), so nothing it hides is opened, scrolled, panned or stamped
    // (view-audit S3).
    int bandTop = -1, bandEnd = -1;
    // The list's top (the reference's c.list_top: the first item's top row, the row above it lying under the heading's
    // rule; -1 off the lists) and every drawn item's rows, two ints an item (c.item_rows: top - 1 and its end, as selTop
    // and selEnd): the toast keeps inside the list and grows over every item whose text rows it reaches, so no note or
    // document is left as a head or a tail.
    int listTop = -1;
    readonly List<int> itemRows = new List<int>(32);
    readonly string[] keyLabels = new string[3];
    readonly int[] keyBoth = new int[3], keyAlone = new int[3], keyWidths = new int[3];
    static readonly string[] PageIcons = { "k_map", "k_notes", "k_docs" };
    static readonly string[] BackIcons = { "k_back" };
    // screen_map's palette keys: the four stamps, then on touch zoom - and + (N14)
    static readonly string[] PaletteIcons = { "s_door", "s_key", "s_note", "s_q", "zoom_minus", "zoom_plus" };
    const int StampKeys = 4;
    const int ModeIcon = 0, ModeBoth = 1, ModeWord = 2;

    /// <summary>One screen into <paramref name="c"/> (reset by the caller), then the toast over it. The caller runs
    /// c.Finish() after (the CJK runs, over everything) and draws the pointer last.</summary>
    public void Draw(FrontRoomsPhoneCanvas c, State s)
    {
        keysDot = s.RulesDot;
        Targets.Clear();
        Areas.Clear();
        MapDrawn = false;
        LegendDrawn = false;
        ScrollDrawn = 0f;
        ReaderRoom = 0;
        ListOverflows = false;
        ReaderMaxScroll = 0f;
        selTop = selEnd = -1;
        bandTop = bandEnd = -1;
        listTop = -1;
        itemRows.Clear();
        CardCount = 0;
        ContentTop = MTop + (s.Warn != null ? c.Lp : 0);
        SoftKeysTop = H - c.Sk;
        WarnTop = s.Warn != null ? MTop : -1;
        WarnEnd = s.Warn != null ? MTop + c.Lp : -1;
        BarTop = BarEnd = BlockTop = BlockEnd = -1;
        FirstDoc = null;
        if (s.ReaderDoc != null) ScreenReader(c, s);
        else if (s.Page == FrontRoomsPhonePage.Map) ScreenMap(c, s);
        else if (s.Page == FrontRoomsPhonePage.Notes) ScreenNotes(c, s);
        else ScreenDocs(c, s);
        if (!string.IsNullOrEmpty(s.Toast) && s.ReaderDoc == null) Toast(c, s.Toast, selTop, selEnd);
    }

    /// <summary>What is at dot (col, row): the target whose rect holds it (grown keys can overlap in the 2 clear dots between
    /// them: the nearest centre wins), else the area; TNone for the strip, the headings and the gaps, and for every
    /// dot of the toast's band while it shows (bandTop), whatever was drawn under it.</summary>
    public int TargetAt(int col, int row, out int index)
    {
        index = -1;
        if (row >= bandTop && row < bandEnd) return TNone;
        var best = -1;
        var bestD = int.MaxValue;
        for (var i = 0; i < Targets.Count; i++)
        {
            var k = Targets[i];
            if (col < k.X0 || col > k.X1 || row < k.Y0 || row > k.Y1) continue;
            int dx = 2 * col - (k.X0 + k.X1), dy = 2 * row - (k.Y0 + k.Y1);
            var d = dx * dx + dy * dy;
            if (d < bestD)
            {
                bestD = d;
                best = i;
            }
        }
        if (best >= 0)
        {
            index = Targets[best].Index;
            return Targets[best].Kind;
        }
        for (var i = 0; i < Areas.Count; i++)
        {
            var a = Areas[i];
            if (col < a.X0 || col > a.X1 || row < a.Y0 || row > a.Y1) continue;
            index = a.Index;
            return a.Kind;
        }
        return TNone;
    }

    void AddTarget(int kind, int index, int x0, int y0, int x1, int y1) =>
        Targets.Add(new Target { Kind = kind, Index = index, X0 = x0, Y0 = y0, X1 = x1, Y1 = y1 });

    void AddArea(int kind, int index, int x0, int y0, int x1, int y1) =>
        Areas.Add(new Target { Kind = kind, Index = index, X0 = x0, Y0 = y0, X1 = x1, Y1 = y1 });

    static int FloorDiv(int a, int b) => FrontRoomsPhoneCanvas.FloorDiv(a, b);

    static FrontRoomsPhoneBits Icon(string name) => FrontRoomsPhoneAssets.Icon(name);

    // ================================================================== shared parts (lcd_render: screen parts)

    /// <summary>warn_bar(): an ink band of 13 rows edge to edge, the word knocked out and centred (spec 5.1, C35).</summary>
    static int WarnBar(FrontRoomsPhoneCanvas c, int y, string word)
    {
        c.Rect(0, y, W, c.Lp - 1, 1);
        c.Text(FloorDiv(W - c.Tw(word), 2), y + c.Toff, word, 0);
        return y + c.Lp;
    }

    /// <summary>TW6 (交互设计, 2026-12-19; 教程设计's plan section 3d P6, 叙事设计's words): the first low-battery warnings' remedy,
    /// CHARGE AT AN OUTLET, under the warn bar: ink on the field, each line centred, wrapped between the margins, as NO PLAN
    /// STORED is set; the page starts under it. It comes with the warn bar and goes with it or once learned (a dock while
    /// warned), so it moves nothing under the player's eyes that the warn bar does not move.</summary>
    static int RemedyLine(FrontRoomsPhoneCanvas c, int y, string words)
    {
        var lines = c.Wrap(words, W - 2 * M);
        for (var k = 0; k < lines.Count; k++) c.Text(FloorDiv(W - c.Tw(lines[k]), 2), y + k * c.Lp + c.Toff, lines[k]);
        return y + Math.Max(1, lines.Count) * c.Lp;
    }

    /// <summary>TW6: the Map has room for the remedy from row <paramref name="y"/>: under it the switcher's row and at least three cells
    /// of the middle zoom (8 dots) above the name line (the palette's row in double type), as ScreenMap lays them out.</summary>
    static bool RemedyFits(FrontRoomsPhoneCanvas c, int y, string words)
    {
        var t = c.T;
        var palY = H - c.Sk - (t == 1 ? 11 : 18) - 3;
        var nameY = H < 150 || t > 1 ? palY : palY - c.Lp;
        var lines = Math.Max(1, c.Wrap(words, W - 2 * M).Count);
        return nameY - (y + lines * c.Lp + c.Lp) - 1 >= 3 * 8;
    }

    /// <summary>TW6 (信息设计's sign-off, 2026-12-19 21:16; PHONE_SCREEN_SPEC 6.1): in double type a remedy of two or three lines,
    /// pinned, would leave 0-1 lines of a list's or the reader's room. There it heads the page's content and scrolls away with it,
    /// as the reader's head does: the lists' first item, the reader's first rows. One line stays pinned (RemedyLine).</summary>
    static bool RemedyHeads(FrontRoomsPhoneCanvas c, string words) =>
        words != null && c.T > 1 && c.Wrap(words, W - 2 * M).Count > 1;

    // TR15: this draw's State.RulesDot (Draw sets it): the DOCS key carries the unread dot.
    bool keysDot;

    void PageKeys(FrontRoomsPhoneCanvas c, int active)
    {
        keyLabels[0] = FrontRoomsLanguage.T("MAP");
        keyLabels[1] = FrontRoomsLanguage.T("NOTES");
        keyLabels[2] = FrontRoomsLanguage.T("DOCS");
        SoftKeys(c, active, keyLabels, PageIcons, 3, keysDot ? 2 : -1);
    }

    /// <summary>soft_keys(): icon + word on every key at equal widths when every word fits its share; else each key its
    /// content plus an equal share of what is left; failing both, all keys drop their icons together and try the words
    /// alone the same two ways; only if even that fails do they show their icons alone (spec 5.3, E3-E11). No keyboard
    /// hints, and no unread dot (decision 10) but one: TR15 (交互设计, 2026-12-17; 教程设计's review) gives key
    /// <paramref name="dotKey"/> (the DOCS key while a shown rule is unread; -1 none) the unread dot, in its icon's place
    /// (centred in the icon's box), or, with the words alone, before its word (its width counted in the fit). Each key's
    /// touch band is rows H - Sk to H - 1 across its width and the gap column after it (decision 9).</summary>
    void SoftKeys(FrontRoomsPhoneCanvas c, int active, string[] labels, string[] icons, int n, int dotKey = -1)
    {
        var t = c.T;
        var y0 = H - c.Sk;
        c.HLine(0, y0, W);
        var ky = y0 + 2;
        var avail = W - (n - 1);
        var bw = FloorDiv(avail, n);
        int sumBoth = 0, sumAlone = 0;
        for (var i = 0; i < n; i++)
        {
            var word = c.Tw(labels[i]);
            keyAlone[i] = word + (i == dotKey ? 7 * t : 0);   // TR15: the dot (5 dots) and 2 clear before the word
            keyBoth[i] = 11 * t + word;
            sumBoth += keyBoth[i];
            sumAlone += keyAlone[i];
            keyWidths[i] = i < n - 1 ? bw : avail - bw * (n - 1);   // equal
        }
        var mode = ModeIcon;
        for (var pass = 0; pass < 2; pass++)
        {
            var need = pass == 0 ? keyBoth : keyAlone;
            var sum = pass == 0 ? sumBoth : sumAlone;
            var every = true;
            for (var i = 0; i < n && every; i++) every = need[i] <= bw - 4 * t;
            if (every)
            {
                mode = pass == 0 ? ModeBoth : ModeWord;
                break;
            }
            if (sum + 4 * t * n <= avail)
            {
                var spare = avail - sum;
                var used = 0;
                for (var i = 0; i < n; i++)
                {
                    keyWidths[i] = need[i] + FloorDiv(spare, n);
                    used += keyWidths[i];
                }
                keyWidths[n - 1] += avail - used;
                mode = pass == 0 ? ModeBoth : ModeWord;
                break;
            }
        }
        var x = 0;
        for (var i = 0; i < n; i++)
        {
            var w = keyWidths[i];
            var on = i == active;
            if (on) c.Rect(x, ky, w, c.Sk - 2, 1);
            var v = on ? 0 : 1;
            var total = mode == ModeBoth ? keyBoth[i] : mode == ModeWord ? keyAlone[i] : 7 * t;
            var xs = x + FloorDiv(w - total, 2);
            var dot = i == dotKey;
            if (mode != ModeWord) c.IBlit(Icon(dot ? "unread" : icons[i]), dot ? xs + t : xs, ky + (dot ? 4 : 3) * t, v);
            else if (dot) c.IBlit(Icon("unread"), xs, ky + 4 * t, v);
            if (mode != ModeIcon) c.Text(xs + (mode == ModeBoth ? 11 * t : dot ? 7 * t : 0), ky + t, labels[i], v);
            AddTarget(TSoft, i, x, y0, i == n - 1 ? W - 1 : x + w, H - 1);
            x += w + 1;
        }
    }

    /// <summary>heading(): the title left; on the right the list's count (Notes, -1 for none) or, while pages are unread,
    /// {0} NEW (Documents), else the figure with the unread dot, else nothing (spec 5.4, E14-E15, E46). Returns the list's
    /// top (2 clear rows under the rule).</summary>
    static int Heading(FrontRoomsPhoneCanvas c, int y, string title, int count, int unread, string shortTitle)
    {
        var t = c.T;
        if (unread > 0)
        {
            var n = unread.ToString(CultureInfo.InvariantCulture);
            var s = FrontRoomsLanguage.T("{0} NEW").Replace("{0}", n);
            var ti = title;
            var mode = 0;   // 0 the rows' dots alone, 1 the words, 2 the dot and the figure
            for (var k = 0; k < 2; k++)
            {
                string cand;
                if (k == 0) cand = title;
                else if (t > 1 && !string.IsNullOrEmpty(shortTitle) && shortTitle != title) cand = shortTitle;
                else break;
                var room = W - 2 * M - c.Tw(cand) - 6 * t;
                if (c.Tw(s) <= room)
                {
                    ti = cand;
                    mode = 1;
                    break;
                }
                if (t == 1 || 7 * t + c.Tw(n) <= room)
                {
                    ti = cand;
                    mode = 2;
                    break;
                }
            }
            c.Text(M, y + c.Toff, ti);
            if (mode == 1) c.Text(W - M - c.Tw(s), y + c.Toff, s);
            else if (mode == 2)
            {
                var x = W - M - c.Tw(n);
                c.Text(x, y + c.Toff, n);
                c.IBlit(Icon("unread"), x - 7 * t, y + c.Toff + 3 * t);
            }
        }
        else
        {
            c.Text(M, y + c.Toff, title);
            var room = W - 2 * M - c.Tw(title) - 6 * t;
            if (count >= 0)
            {
                var s = count.ToString(CultureInfo.InvariantCulture);
                if (t == 1 || c.Tw(s) <= room) c.Text(W - M - c.Tw(s), y + c.Toff, s);
            }
        }
        c.HLine(0, y + c.Lp - 1, W);
        return y + c.Lp + 2;
    }

    /// <summary>empty_list(): NO NOTES, NO DOCUMENTS wrapped at 22 columns and centred in the list's room (E38, E48).</summary>
    static void EmptyList(FrontRoomsPhoneCanvas c, string word, int top, int bottom)
    {
        var lines = c.Wrap(word, W - 2 * M);
        var y = FloorDiv(top + bottom, 2) - FloorDiv(lines.Count * c.Lp, 2);
        for (var k = 0; k < lines.Count; k++) c.Text(FloorDiv(W - c.Tw(lines[k]), 2), y + k * c.Lp + c.Toff, lines[k]);
    }

    /// <summary>scroll_bar(): a dotted track on x 142, the thumb 3 wide at x 141-143, max(6, round(span x visible)) tall
    /// (round: Python's, halves to even), placed by the position (E16-E17).</summary>
    static void ScrollBar(FrontRoomsPhoneCanvas c, int top, int bottom, double fracVis, double fracPos)
    {
        var x = W - 3;
        c.VLine(x + 1, top, bottom - top, 1, 1, 1);
        var th = Math.Max(6, FrontRoomsPhoneCanvas.PyRound((bottom - top) * Math.Min(1.0, fracVis)));
        var ty = top + FrontRoomsPhoneCanvas.PyRound((bottom - top - th) * fracPos);
        c.Rect(x, ty, 3, th);
    }

    // ================================================================== the map (screen_map; spec 7, E19-E30)

    void ScreenMap(FrontRoomsPhoneCanvas c, State s)
    {
        var t = c.T;
        var y = MTop;
        if (s.Warn != null) y = WarnBar(c, y, s.Warn);
        // TW6: the remedy where the map keeps three cells of the middle zoom under it, whatever the zoom (so it never comes
        // and goes with a zoom): in double type a three-line remedy (de) would push the switcher onto the palette
        if (s.Remedy != null && RemedyFits(c, y, s.Remedy)) y = RemedyLine(c, y, s.Remedy);
        // the floor switcher: both triangles always (the reference; end floors are N28's), the LEVEL row centred
        c.IBlit(Icon("tri_l"), M, y + c.Toff + 2 * t);
        c.IBlit(Icon("tri_r"), W - M - 4 * t, y + c.Toff + 2 * t);
        var lab = s.FloorLabel ?? string.Empty;
        // The floor alone (B10) where the LEVEL row would come within 2T dots of a triangle (spec 6.2; 信息设计's 12-04
        // 19:03, lcd_render e972b2af): the triangles already say it is the floor switch. In double type that is fr from
        // NIVEAU B10, and en, de, es and pt-BR from B100; no single-type row comes near.
        if (c.Tw(lab) > W - 2 * (M + 6 * t) && !string.IsNullOrEmpty(s.FloorAlone)) lab = s.FloorAlone;
        var labX = FloorDiv(W - c.Tw(lab), 2);
        c.Text(labX, y + c.Toff, lab);
        // its ends step the floor, the label between follows the player again (today's three rects, on the line's rows
        // and up to the glass's top: nothing above them takes input)
        // The ends stop at the label's ink, so every column of the label follows the player: in double type a 9-letter row
        // (fr NIVEAU B3, LEVEL B10 to B99) runs from x 19 to 124, a dot into each 20-dot end (no single-type label reaches
        // them; a longer row stands as the floor alone, above). Each end keeps its whole triangle (M to M + 4t - 1, and its
        // mirror), so a label over the triangles would still leave a step under each one.
        var endL = Math.Max(Math.Min(SwitchEnd, labX), M + 4 * t);
        var endR = Math.Min(Math.Max(W - SwitchEnd, labX + c.Tw(lab)), W - M - 4 * t);
        AddTarget(TFloorLeft, -1, 0, 0, endL - 1, y + c.Lp - 1);
        AddTarget(TFloorRight, -1, endR, 0, W - 1, y + c.Lp - 1);
        AddTarget(TFloorLabel, -1, endL, 0, endR - 1, y + c.Lp - 1);
        AddCard(y, y + c.Lp, 0, CardSwitch, -1);
        y += c.Lp;
        var box = t == 1 ? 11 : 18;
        var palY = H - c.Sk - box - 3;
        var shortScreen = H < 150 || t > 1;
        var nameY = shortScreen ? palY : palY - c.Lp;
        // the deal's cards (pages.py build, map): the switcher and the map's area one rigid card in slot 0, the name line
        // (when drawn) slot 1, the palette the next
        AddCard(y, nameY - 1, 0, CardMap, -1);
        var nameDrawn = false;
        // the palette's and zoom keys' touch rows (N14): from the name line's ink to the row above the soft keys' rule; with
        // no name line (double type) from the blank row over the boxes, so the plan keeps its last row (palY - 2)
        var keyY0 = shortScreen ? palY - 1 : nameY + 3;
        var keyY1 = H - c.Sk - 1;
        var f = s.Records != null ? s.Records.Floor(s.MapFloor) : null;
        if (f == null || f.Empty)
        {
            // NO PLAN STORED before anything is known of the floor shown (decision 10; N39's trigger: the record's cells)
            var lines = c.Wrap(FrontRoomsLanguage.T("NO PLAN STORED"), W - 2 * M);
            var top = FloorDiv(y + nameY, 2) - FloorDiv(lines.Count * c.Lp, 2);
            for (var k = 0; k < lines.Count; k++)
                c.Text(FloorDiv(W - c.Tw(lines[k]), 2), top + k * c.Lp + c.Toff, lines[k]);
        }
        else
        {
            var mi = new FrontRoomsPhoneMapDots.Input();
            mi.Floor = f;
            mi.ShowCurrent = s.Here && f.HasCurrent;
            mi.Cell = s.Cell;
            mi.Follow = s.Follow;
            mi.Centre = s.Centre;
            mi.Garble = s.Garble;
            mi.Arrow = mi.ShowCurrent ? s.Arrow : -1;
            mi.ArrowOff = mi.Arrow >= 0 && s.ArrowOff;
            // TR17: the legend under the switcher while it stands (FrontRoomsPhoneLegend), the map's area under it
            var top = s.Legend >= 0 ? Legend(c, s.Legend, y, nameY, s.Cell, f.HasYouAreHere && f.YouAreHereStored) : y;
            LegendDrawn = top > y;
            var mh = nameY - top - 1;
            FrontRoomsPhoneMapDots.Draw(c, 0, top, W, mh, mi, Map);
            c.ResetClip();
            MapDrawn = Map.Drawn;
            if (MapDrawn) AddArea(TMap, -1, 0, top, W - 1, top + mh - 1);
            // the name line: the current room's word on the player's floor (N38: blank on another floor), the here mark
            // before it while it fits, else its first line alone
            string name;
            if (mi.ShowCurrent && !shortScreen && f.RoomNames.TryGetValue(f.CurrentRoom, out name) && !string.IsNullOrEmpty(name))
            {
                name = FrontRoomsLanguage.T(name);
                if (M + 9 + c.Tw(name) <= W - M)
                {
                    c.Blit(Icon("here"), M, nameY + TOff + 3);
                    c.Text(M + 9, nameY + TOff, name);
                }
                else
                {
                    var ws = c.Wrap(name, W - 2 * M);
                    if (ws.Count > 0) c.Text(M, nameY + TOff, ws[0]);
                }
                nameDrawn = true;
            }
        }
        if (nameDrawn) AddCard(nameY, nameY + c.Lp, 1, CardName, -1);
        AddCard(palY, palY + box, nameDrawn ? 2 : 1, CardPalette, -1);
        // the stamp palette (every platform: Q cycles, E places; the armed one solid) and, on touch, the zoom keys framed as
        // an unarmed stamp. Touch (N14): the six keys one to each 24-dot column of the glass (the soft keys' equal shares
        // halved), each box centred in its column (floor: 6 + 24k single, 3 + 24k double), the column its target: a
        // finger's key is 40 pt wide on an iPhone SE, where the 13-dot pitch gave 21.6. Desktop and pad keep the 13-dot
        // pitch from the margin (x 4 + 13k).
        var n = s.Touch ? PaletteIcons.Length : StampKeys;
        var col = s.Touch ? W / n : box + 2;
        for (var k = 0; k < n; k++)
        {
            var x = s.Touch ? col * k + FloorDiv(col - box, 2) : M + col * k;
            var on = k == s.StampArmed;
            if (on) c.Rect(x, palY, box, box, 1);
            else c.Frame(x, palY, box, box);
            var bits = Icon(PaletteIcons[k]);
            if (bits != null) c.IBlit(bits, x + FloorDiv(box - bits.W * t, 2), palY + FloorDiv(box - bits.H * t, 2), on ? 0 : 1);
            var kind = k < StampKeys ? TStamp : k == StampKeys ? TZoomMinus : TZoomPlus;
            var index = k < StampKeys ? k : -1;
            if (s.Touch)
            {
                // the whole column, the last one to the glass's right edge: one target a key, none overlapping, no gap
                AddTarget(kind, index, col * k, keyY0, k == n - 1 ? W - 1 : col * k + col - 1, keyY1);
                continue;
            }
            AddTarget(kind, index, x - KeyGrow, keyY0, x + box - 1 + KeyGrow, keyY1);
            // the first key's strip to the glass's left edge: its own target, so the nearest-centre split does not move
            if (k == 0) AddTarget(kind, index, 0, keyY0, x - KeyGrow - 1, keyY1);
        }
        PageKeys(c, 0);
    }

    // ================================================================== the map's legend (TR17)

    // The legend's words, wrapped, a list a row (reused: a draw comes on change only).
    readonly List<string>[] legendLines = new List<string>[FrontRoomsPhoneLegend.Rows];

    /// <summary>TR17 (交互设计 side session, 2026-12-17; FrontRoomsPhoneLegend): the map's legend from row <paramref name="y0"/>,
    /// under the floor switcher. A row is its sign in a column as wide as a palette key (11 dots, 18 in double type) at the
    /// margin, then its words 4 dots on, wrapped to the rest of the line; a sign stands on its first line's capitals, as the
    /// switcher's triangles do. The rows: the lit room, solid, with the facing arrow knocked out of it (while PHONE MAP ARROW
    /// draws one), YOU ARE HERE; the padlock, LOCKED DOOR; the plan glyph, PLAN YOU READ, or PLAN STORED while the shown
    /// floor's YOU ARE HERE came from a plan a terminal stored (<paramref name="stored"/>; TW5, 2026-12-19). Single type draws all three
    /// (<paramref name="row"/> = 3); double type the row whose turn it is, in a band as tall as the tallest row, so the map's
    /// area holds still while they take turns. Under the rows the reader's dotted rule with a clear row on each side; the map's
    /// area starts under it, the row returned. Where that would leave the map under three cells, nothing is drawn and
    /// <paramref name="y0"/> is returned (the map keeps its whole area).</summary>
    int Legend(FrontRoomsPhoneCanvas c, int row, int y0, int nameY, int cell, bool stored)
    {
        var t = c.T;
        var col = t == 1 ? 11 : 18;
        var tx = M + col + 4;
        var all = row >= FrontRoomsPhoneLegend.Rows;
        var lines = 0;
        for (var k = 0; k < FrontRoomsPhoneLegend.Rows; k++)
        {
            // literals inside T, so the language tables' check finds them
            var words = k == 0 ? FrontRoomsLanguage.T("YOU ARE HERE") : k == 1 ? FrontRoomsLanguage.T("LOCKED DOOR")
                : stored ? FrontRoomsLanguage.T("PLAN STORED") : FrontRoomsLanguage.T("PLAN YOU READ");
            legendLines[k] = c.Wrap(words, W - M - tx);
            var n = Math.Max(1, legendLines[k].Count);
            // TW5: the plan row takes the room of the taller of its two words, so the map's area holds still when a stored
            // plan comes in mid-view (the reception's sign-in a moment after a raise)
            if (k == 2) n = Math.Max(n, c.Wrap(stored ? FrontRoomsLanguage.T("PLAN YOU READ") : FrontRoomsLanguage.T("PLAN STORED"), W - M - tx).Count);
            lines = all ? lines + n : Math.Max(lines, n);
        }
        var ruleY = y0 + lines * c.Lp - 1;
        var top = ruleY + 2;
        if (nameY - top - 1 < 3 * Math.Max(1, cell)) return y0;
        var y = y0;
        for (var k = 0; k < FrontRoomsPhoneLegend.Rows; k++)
        {
            if (!all && k != row) continue;
            if (k == 0)
            {
                // the lit room: solid, as the current room is drawn, the arrow knocked out as it shows in that room
                var by = y + c.Toff + FloorDiv(11 * t - col, 2);
                c.Rect(M, by, col, col, 1);
                if (FrontRoomsPhoneSettings.MapArrow)
                    c.IBlit(Icon("arrow_n"), M + FloorDiv(col - 7 * t, 2), by + FloorDiv(col - 7 * t, 2), 0);
            }
            else c.IBlit(Icon(k == 1 ? "m_locked" : FrontRoomsPhoneMapDots.PlanGlyph), M + FloorDiv(col - 7 * t, 2), y + c.Toff + 2 * t);
            var ls = legendLines[k];
            for (var j = 0; j < ls.Count; j++) c.Text(tx, y + j * c.Lp + c.Toff, ls[j]);
            y += Math.Max(1, ls.Count) * c.Lp;
        }
        c.HLine(M, ruleY, W - 2 * M, 1, 1, 1);
        return top;
    }

    // ================================================================== Notes (screen_notes; spec 6.3, E33-E41)

    // The notes' lines, wrapped once per change of the records, the language or the ForeignNote line: a scroll redraws
    // without wrapping again. noteOffs[j]: line j's top below the list's top when the list starts at its first line
    // (14 a line, 4 between items).
    readonly List<string> noteLines = new List<string>();
    readonly List<int> noteOffs = new List<int>();
    readonly List<int> noteStart = new List<int>();   // per item (the ForeignNote line first): its first line; then the end
    readonly List<bool> noteStruck = new List<bool>();
    LayoutKey notesKey;
    bool notesLaid;

    void ScreenNotes(FrontRoomsPhoneCanvas c, State s)
    {
        var t = c.T;
        var y = MTop;
        if (s.Warn != null) y = WarnBar(c, y, s.Warn);
        // TW6: one line stays pinned under the warn bar; a wrapped one in double type heads the content (RemedyHeads)
        var heads = RemedyHeads(c, s.Remedy);
        if (s.Remedy != null && !heads) y = RemedyLine(c, y, s.Remedy);
        var foreign = s.Foreign != null ? 1 : 0;
        var count = foreign + (s.Items != null ? s.Items.Count : 0);
        // NOTES n: the ForeignNote line counts while it shows (the reference; N36)
        AddCard(y, y + c.Lp, 0, CardHead, -1);
        y = Heading(c, y, FrontRoomsLanguage.T("NOTES"), count > 0 ? count : -1, 0, null);
        var top = y;
        listTop = top;
        var bottom = H - c.Sk - 2;
        if (count == 0 && !heads)
        {
            EmptyList(c, FrontRoomsLanguage.T("NO NOTES"), top, bottom);
            // the deal: the words are a card of slot 0, so the old ones stay until their band is written
            AddCard(top, bottom, 0, CardEmpty, -1);
            PageKeys(c, 1);
            return;
        }
        var tx = M + 7 * t;
        var width = W - tx - M - 3;
        var gap = t == 1 ? 4 : 6;
        // TW6: a heading remedy is the list's first item: centred, not counted, never selected; with no note NO NOTES follows it
        var lead = heads ? 1 : 0;
        var own = count;
        if (heads) count = lead + Math.Max(1, own);
        LayoutNotes(c, s, width, gap, heads);
        var lp = c.Lp;
        var total = noteLines.Count;
        // From line L0 on, line j stands off(j) - off(L0) under the list's top and shows while its top + lp - 2t <= bottom
        // (the reference cuts the list after any line, E34): the list scrolls by lines (E17), the nearest to the asked
        // scroll, up to the first line from which the last one shows.
        var room = bottom - top - lp + 2 * t;
        var maxFirst = 0;
        while (maxFirst < total - 1 && noteOffs[total - 1] - noteOffs[maxFirst] > room) maxFirst++;
        ListOverflows = maxFirst > 0;
        var first = total > 0 ? NearestOffset(noteOffs, s.Scroll, maxFirst) : 0;
        var scroll = Mathf.Clamp(s.Scroll, 0f, total > 0 ? noteOffs[maxFirst] : 0f);
        // The note USE acts on (the ForeignNote line is never one) and the selection, shown only with key or pad
        // navigation: the toast covers the note acted on either way (12-04, VL523).
        var acted = s.Items != null && s.Selected >= 0 && s.Selected < s.Items.Count ? s.Selected + foreign + lead : -1;
        var sel = s.ShowSelection ? acted : -1;
        if (sel >= 0)
        {
            // key and pad navigation keep the selected note whole in view
            int a = noteStart[sel], b = noteStart[sel + 1];
            var was = first;
            // TW6: with the first note selected the list stands at its top, the remedy over the note's first line (no key reaches
            // it otherwise); further down the remedy goes whole, never cut
            if (heads && s.Selected == 0 && noteOffs[a] - noteOffs[0] <= room) first = 0;
            else
            {
                if (a < first) first = a;
                while (first < a && b > a && noteOffs[b - 1] - noteOffs[first] > room) first++;
                if (heads && first > 0 && first < noteStart[lead]) first = noteStart[lead];
            }
            if (first != was) scroll = noteOffs[first];
        }
        var shown = 0;
        var bullet = Icon("bullet");
        var dealt = 0;
        var firstOwn = true;
        for (var i = 0; i < count; i++)
        {
            int a = noteStart[i], b = noteStart[i + 1];
            if (b <= first) continue;                 // scrolled past
            var k0 = Math.Max(a, first);
            var n = 0;
            while (k0 + n < b && y + n * lp + lp - 2 * t <= bottom) n++;
            if (n > 0)
            {
                // the selection: an inverse block x 0-139 over the item's drawn lines (Documents' rect, decision 10; N32)
                var on = i == sel;
                var at = i - lead;                     // TW6: its place among the list's own items
                var mid = at < 0 || at >= own;         // the remedy, or NO NOTES under it: centred, nothing to open
                if (on) c.Rect(0, y - 1, W - 4, n * lp, 1);
                if (on)
                {
                    BlockTop = y - 1;
                    BlockEnd = y - 1 + n * lp;
                }
                if (i == acted)
                {
                    selTop = y - 1;
                    selEnd = y - 1 + n * lp;
                }
                itemRows.Add(y - 1);
                itemRows.Add(y - 1 + n * lp);
                // the deal's card: slot = its place among the items drawn (the first shares slot 0 with the heading); a
                // tick in the gap under it, but none under the note the list's bottom cuts (fewer lines than it wraps to)
                var end = y - 1 + n * lp;
                AddCard(y - 1, end, dealt, CardItem, k0 + n < b || end + 1 >= bottom - 1 ? -1 : end + 1);
                if (firstOwn && !mid)
                {
                    FirstDoc = at < foreign ? null : s.Items[at - foreign];
                    firstOwn = false;
                }
                dealt++;
                var v = on ? 0 : 1;
                var itemTop = y;
                for (var q = 0; q < n; q++)
                {
                    var line = noteLines[k0 + q];
                    if (k0 + q == a && !mid) c.IBlit(bullet, M + t, y + c.Toff + 5 * t, v);
                    c.Text(mid ? FloorDiv(W - c.Tw(line), 2) : tx, y + c.Toff, line, v, noteStruck[i]);
                    y += lp;
                }
                shown += n;
                // the item and the gap under it, so the rows tile the list (x 0-140, decision 9)
                if (!mid) AddTarget(TList, at < foreign ? ForeignLine : at - foreign, 0, itemTop - 1, ListRight, y + gap - 2);
            }
            if (k0 + n < b) break;                    // a line that does not fit ends the list (the reference's full)
            y += gap;
        }
        ScrollDrawn = scroll;
        ScrollBar(c, top, bottom, (double)shown / Math.Max(1, total), (double)(first) / Math.Max(1, total - shown));
        BarTop = top;
        BarEnd = bottom;
        AddArea(TList, ListRoom, 0, top, W - 1, bottom);
        PageKeys(c, 1);
    }

    void LayoutNotes(FrontRoomsPhoneCanvas c, State s, int width, int gap, bool heads)
    {
        var items = s.Items;
        var key = new LayoutKey
        {
            Source = s.Records, Version = s.Records != null ? s.Records.DocumentsVersion : 0,
            Count = items != null ? items.Count : 0, T = c.T, Lang = c.Lang, Extra = s.Foreign, Head = heads ? s.Remedy : null,
        };
        if (notesLaid && key.Same(ref notesKey)) return;
        notesKey = key;
        notesLaid = true;
        noteLines.Clear();
        noteOffs.Clear();
        noteStart.Clear();
        noteStruck.Clear();
        if (heads) AddLead(c, s.Remedy, gap);
        if (s.Foreign != null) AddNote(c, s.Foreign, false, width, gap);
        for (var i = 0; items != null && i < items.Count; i++)
            AddNote(c, items[i].note, s.Records != null && s.Records.NoteStruck(items[i]), width, gap);
        if (heads && noteStart.Count == 1) AddLead(c, FrontRoomsLanguage.T("NO NOTES"), gap);
        noteStart.Add(noteLines.Count);
    }

    /// <summary>TW6: a centred item of the Notes list (the heading remedy; with no note, NO NOTES under it), wrapped between the
    /// margins as the pinned remedy is.</summary>
    void AddLead(FrontRoomsPhoneCanvas c, string words, int gap)
    {
        var item = noteStart.Count;
        noteStart.Add(noteLines.Count);
        noteStruck.Add(false);
        var lines = c.Wrap(words, W - 2 * M);
        for (var k = 0; k < lines.Count; k++) AddNoteLine(lines[k], item, c.Lp, gap);
    }

    /// <summary>One note's lines: "head · tail" on two lines when the whole is too long and each part fits (LEVEL B3 /
    /// YOU ARE HERE, not LEVEL B3 · YOU ARE / HERE), else wrapped at 21 columns (E33, E36).</summary>
    void AddNote(FrontRoomsPhoneCanvas c, string text, bool struck, int width, int gap)
    {
        var item = noteStart.Count;
        noteStart.Add(noteLines.Count);
        noteStruck.Add(struck);
        text = text ?? string.Empty;
        var at = text.IndexOf(MiddleJoin, StringComparison.Ordinal);   // str.partition: the first one
        if (at >= 0)
        {
            var head = text.Substring(0, at);
            var tail = text.Substring(at + MiddleJoin.Length);
            if (tail.Length > 0 && c.Tw(text) > width && c.Tw(head) <= width && c.Tw(tail) <= width)
            {
                AddNoteLine(head, item, c.Lp, gap);
                AddNoteLine(tail, item, c.Lp, gap);
                return;
            }
        }
        var lines = c.Wrap(text, width);
        for (var k = 0; k < lines.Count; k++) AddNoteLine(lines[k], item, c.Lp, gap);
    }

    void AddNoteLine(string line, int item, int lp, int gap)
    {
        noteOffs.Add(lp * noteLines.Count + gap * item);
        noteLines.Add(line);
    }

    const string MiddleJoin = " \u00B7 ";   // " · ", written so that the code stays ASCII

    /// <summary>The line or item whose top is nearest the asked scroll (dots), 0 to <paramref name="last"/>; the first of
    /// two as near.</summary>
    static int NearestOffset(List<int> offs, float at, int last)
    {
        var best = 0;
        var bestD = float.MaxValue;
        for (var j = 0; j <= last && j < offs.Count; j++)
        {
            var d = Mathf.Abs(offs[j] - at);
            if (d < bestD)
            {
                bestD = d;
                best = j;
            }
        }
        return best;
    }

    // ================================================================== Documents (screen_docs; spec 6.4, E42-E50)

    readonly List<string> docLines = new List<string>();
    readonly List<int> docStart = new List<int>();     // per item: its first line; then the end
    readonly List<int> docOffs = new List<int>();      // per item: its top under the list's top from item 0; then the end
    readonly List<bool> docUnread = new List<bool>();
    LayoutKey docsKey;
    bool docsLaid;

    void ScreenDocs(FrontRoomsPhoneCanvas c, State s)
    {
        var t = c.T;
        var y = MTop;
        if (s.Warn != null) y = WarnBar(c, y, s.Warn);
        // TW6: one line stays pinned under the warn bar; a wrapped one in double type heads the content (RemedyHeads)
        var heads = RemedyHeads(c, s.Remedy);
        if (s.Remedy != null && !heads) y = RemedyLine(c, y, s.Remedy);
        var unread = (s.Records != null ? s.Records.UnreadCount : 0) + s.ExtraUnread;   // E47: {0} NEW = UnreadCount (and RULES)
        AddCard(y, y + c.Lp, 0, CardHead, -1);
        y = Heading(c, y, FrontRoomsLanguage.T("DOCUMENTS"), -1, unread, FrontRoomsLanguage.T("DOCS"));
        var top = y;
        listTop = top;
        var bottom = H - c.Sk - 2;
        var own = s.Items != null ? s.Items.Count : 0;
        if (own == 0 && !heads)
        {
            EmptyList(c, FrontRoomsLanguage.T("NO DOCUMENTS"), top, bottom);
            AddCard(top, bottom, 0, CardEmpty, -1);
            PageKeys(c, 2);
            return;
        }
        var tx = t == 1 ? M + 8 : M + 14;              // the unread dot and 3 clear (double type: 10 and 4)
        var width = W - tx - M - 3;
        var gap = DocsGap(t);
        // TW6: as on Notes, a heading remedy is the list's first item; with no page NO DOCUMENTS follows it
        var lead = heads ? 1 : 0;
        var n = heads ? lead + Math.Max(1, own) : own;
        LayoutDocs(c, s, width, t == 1, heads);        // double type lists titles alone (places = False)
        var lp = c.Lp;
        // Single type, whole items only (top + 14n - 2 <= bottom, E43); double type, the item the bottom cuts shows the
        // lines that fit (the reference's t > 1). The list scrolls by items (E17, N35), the nearest to the asked scroll,
        // up to the first item from which the last one shows whole.
        var maxFirst = 0;
        while (maxFirst < n - 1 && !DocsFit(maxFirst, n - 1, top, bottom, lp, t)) maxFirst++;
        ListOverflows = maxFirst > 0;
        var first = NearestOffset(docOffs, s.Scroll, maxFirst);
        var scroll = Mathf.Clamp(s.Scroll, 0f, docOffs[maxFirst]);
        var sel = s.Selected >= 0 && s.Selected < own ? s.Selected + lead : -1;
        var show = s.ShowSelection && sel >= 0;
        if (show)
        {
            // key and pad navigation keep the selected item whole in view (the reference's double-type rule, by items)
            var was = first;
            // TW6: with the first page selected the list stands at its top, as on Notes
            if (heads && sel == lead && top + docOffs[sel] + lp - 2 * t <= bottom) first = 0;
            else
            {
                if (sel < first) first = sel;
                while (first < sel && !DocsFit(first, sel, top, bottom, lp, t)) first++;
            }
            if (first != was) scroll = docOffs[first];
        }
        double shown = 0;
        var dot = Icon("unread");
        for (var i = first; i < n; i++)
        {
            var len = docStart[i + 1] - docStart[i];
            var vis = len;
            if (t == 1)
            {
                if (y + len * lp - 2 > bottom) break;
            }
            else
            {
                // double type: the lines whose rows reach no lower than the reference's line test (y + lp - 2t <= bottom)
                vis = 0;
                while (vis < len && y + vis * lp + lp - 2 * t <= bottom) vis++;
                if (vis == 0) break;
            }
            var hgt = vis * lp;
            var on = show && i == sel;
            if (on) c.Rect(0, y - 1, W - 4, hgt, 1);   // x 0-139, rows top - 1 to top + 14n - 2 (E45)
            if (on)
            {
                BlockTop = y - 1;
                BlockEnd = y - 1 + hgt;
            }
            if (i == sel)
            {
                selTop = y - 1;
                selEnd = y - 1 + hgt;
            }
            itemRows.Add(y - 1);
            itemRows.Add(y - 1 + hgt);
            // the deal's card (as Notes'): no tick under the item the bottom cuts (double type)
            AddCard(y - 1, y - 1 + hgt, i - first, CardItem, vis < len || y + hgt >= bottom - 1 ? -1 : y + hgt);
            var at = i - lead;                 // TW6: its place among the pages
            var mid = at < 0 || at >= own;     // the remedy, or NO DOCUMENTS under it: centred, nothing to open
            if (!mid && FirstDoc == null) FirstDoc = s.Items[at];
            var v = on ? 0 : 1;
            if (docUnread[i]) c.IBlit(dot, M, y + c.Toff + 3 * t, v);
            for (var k = 0; k < vis; k++)
            {
                var line = docLines[docStart[i] + k];
                c.Text(mid ? FloorDiv(W - c.Tw(line), 2) : tx, y + k * lp + c.Toff, line, v);
            }
            if (!mid) AddTarget(TList, at, 0, y - 1, ListRight, y + hgt + gap - 2);   // the item and the rows under it to the next
            y += hgt + gap;
            shown += (double)vis / len;
            if (vis < len) break;                      // the item the bottom cuts ends the list
        }
        ScrollDrawn = scroll;
        // the position as the reference's double-type list has it: first / (items - shown), a cut item counting its part
        ScrollBar(c, top, bottom, shown / n, first / Math.Max(1.0, n - shown));
        BarTop = top;
        BarEnd = bottom;
        AddArea(TList, ListRoom, 0, top, W - 1, bottom);
        PageKeys(c, 2);
    }

    // Items a..b all show from item a, the last one whole: in single type its bottom (its top + 14n - 2) stays at the list's
    // bottom or above; in double type the reference's keep-whole rule, the items' lines and gaps less the last gap within
    // the list (no 2-dot slack).
    bool DocsFit(int a, int b, int top, int bottom, int lp, int t) =>
        top + docOffs[b] - docOffs[a] + (docStart[b + 1] - docStart[b]) * lp - (t == 1 ? 2 : 0) <= bottom;

    // Dots between two items: 3, double type 4 (the reference).
    static int DocsGap(int t) => t == 1 ? 3 : 4;

    void LayoutDocs(FrontRoomsPhoneCanvas c, State s, int width, bool places, bool heads)
    {
        var items = s.Items;
        var own = items != null ? items.Count : 0;
        var key = new LayoutKey
        {
            Source = s.Records, Version = s.Records != null ? s.Records.DocumentsVersion : 0, Count = own,
            T = c.T, Lang = c.Lang, Extra = places ? "places" : null, Codex = s.Codex, Head = heads ? s.Remedy : null,
        };
        if (docsLaid && key.Same(ref docsKey)) return;
        docsKey = key;
        docsLaid = true;
        docLines.Clear();
        docStart.Clear();
        docOffs.Clear();
        docUnread.Clear();
        var off = heads ? DocLead(c, s.Remedy, 0) : 0;
        for (var i = 0; i < own; i++)
        {
            var d = items[i];
            var place = FrontRooms3DGame.FloorLabel(d.floor);
            // docs_for (E44): a title that ends in the floor it was found on drops that floor (EVACUATION PLAN · LEVEL 0,
            // found on LEVEL 0 · HALL, lists as EVACUATION PLAN); then a page with no title is UNTITLED (E48)
            var title = d.title ?? string.Empty;
            var suffix = MiddleJoin + place;
            if (title.EndsWith(suffix, StringComparison.Ordinal)) title = title.Substring(0, title.Length - suffix.Length);
            if (title.Length == 0) title = FrontRoomsLanguage.T("UNTITLED");
            docStart.Add(docLines.Count);
            docOffs.Add(off);
            docUnread.Add(!d.Opened);
            docLines.AddRange(c.Wrap(title, width, true));
            if (places) docLines.AddRange(c.Wrap(MetaOf(d, place), width, true));
            off += (docLines.Count - docStart[docStart.Count - 1]) * c.Lp + DocsGap(c.T);
        }
        if (heads && own == 0) off = DocLead(c, FrontRoomsLanguage.T("NO DOCUMENTS"), off);
        docStart.Add(docLines.Count);
        docOffs.Add(off);
    }

    /// <summary>TW6: a centred item of the Documents list (AddLead's twin); the next item's top under the list's top.</summary>
    int DocLead(FrontRoomsPhoneCanvas c, string words, int off)
    {
        docStart.Add(docLines.Count);
        docOffs.Add(off);
        docUnread.Add(false);
        var lines = c.Wrap(words, W - 2 * M);
        docLines.AddRange(lines);
        return off + lines.Count * c.Lp + DocsGap(c.T);
    }

    /// <summary>Where a page was found: its floor and its room word (docs_for: level + ' · ' + the room, the word
    /// translated at draw time: E26, E76); the floor alone when no room was recorded. No PLAN word and no joined spaces:
    /// the reference has neither (N61).</summary>
    static string MetaOf(FrontRoomsPhoneDocument d, string place) =>
        d.place != null ? d.place : string.IsNullOrEmpty(d.roomName) ? place : place + MiddleJoin + FrontRoomsLanguage.T(d.roomName);

    // ================================================================== the reader (screen_reader; spec 6.5, E51-E57)

    const int RowInv = 0, RowInvLast = 1, RowTxt = 2, RowRule = 3, RowMid = 4;   // RowMid: TW6's heading remedy, centred
    readonly List<int> headKind = new List<int>();
    readonly List<string> headText = new List<string>();
    readonly List<int> memoInd = new List<int>();
    readonly List<string> memoText = new List<string>();
    LayoutKey readerKey;
    bool readerLaid;

    void ScreenReader(FrontRoomsPhoneCanvas c, State s)
    {
        var t = c.T;
        var y = MTop;
        if (s.Warn != null) y = WarnBar(c, y, s.Warn);
        // TW6: one line stays pinned under the warn bar; a wrapped one in double type heads the content (RemedyHeads)
        var heads = RemedyHeads(c, s.Remedy);
        if (s.Remedy != null && !heads) y = RemedyLine(c, y, s.Remedy);
        var width = W - 2 * M - 4;
        LayoutReader(c, s.ReaderDoc, s.Records != null ? s.Records.Version : 0, width, heads ? s.Remedy : null);
        var bottom = H - c.Sk - 2;
        var lp = c.Lp;
        // Pinned (a tall screen in single type, the reference's h >= 150 and t == 1): the head stays and the memo scrolls
        // under it by whole lines (E55; N12 takes the spec's side). Double type (5 lines of room, spec 3.4): the head scrolls
        // with the memo, one run of rows from under the strip (or the warn bar), the scroll counting rows (the reference's
        // t > 1), up to the last full page.
        var nHead = 0;
        var headTop = y;
        if (t == 1)
        {
            for (var k = 0; k < headKind.Count; k++)
                if (!ReaderRow(c, headKind[k], 0, headText[k], ref y, bottom)) break;
        }
        else nHead = headKind.Count;
        var top = y;
        // the deal's cards (pages.py build, reader): the head (title bars, place, dotted rule) shares slot 0 with the first
        // memo line drawn; each further line with words its own slot
        var headEnd = y;
        var lines = 0;
        var total = nHead + memoText.Count;
        int maxScroll;
        if (t == 1)
        {
            var fit = 0;
            while (top + fit * lp + lp - 2 * t <= bottom) fit++;
            maxScroll = Math.Max(0, total - fit);
        }
        else maxScroll = ReaderLastPage(nHead, total, top, bottom, t, lp);
        var scroll = Mathf.Clamp(FrontRoomsPhoneCanvas.PyRound(s.ReaderScroll / lp), 0, maxScroll);
        var vis = 0;
        var yy = top;
        for (var j = scroll; j < total; j++)
        {
            var rowTop = yy;
            var drawn = j < nHead ? ReaderRow(c, headKind[j], 0, headText[j], ref yy, bottom)
                : ReaderRow(c, RowTxt, memoInd[j - nHead], memoText[j - nHead], ref yy, bottom);
            if (!drawn) break;
            vis++;
            // double type: the head's rows drawn (it scrolls with the memo) are the head card
            if (j < nHead) headEnd = yy;
            else if (HasInk(memoText[j - nHead])) AddCard(rowTop, rowTop + lp, lines++, CardLine, -1);
        }
        AddCard(headTop, headEnd, 0, CardHead, -1);
        // (a head taller than the screen leaves no room: no bar then, where the reference would draw one out of it)
        if (bottom > top) ScrollBar(c, top, bottom, (double)vis / Math.Max(1, total), (double)scroll / Math.Max(1, total - vis));
        if (bottom > top)
        {
            BarTop = top;
            BarEnd = bottom;
        }
        ScrollDrawn = Mathf.Clamp(s.ReaderScroll, 0f, maxScroll * lp);
        ReaderMaxScroll = maxScroll * lp;
        ReaderRoom = Math.Max(0, bottom - top);
        AddArea(TReader, -1, 0, 0, W - 1, H - c.Sk - 1);
        // one key across the glass, k_back and BACK, drawn plain (the reference; N37)
        keyLabels[0] = FrontRoomsLanguage.T("BACK");
        SoftKeys(c, -1, keyLabels, BackIcons, 1);
    }

    /// <summary>Double type: the first row from which every row to the end is drawn, the reader's last full page (the
    /// reference scrolls on past it; D24). The rows from s all draw when the last text row does, ReaderRow's test on the
    /// rows' heights above it (a rule is drawn wherever it falls).</summary>
    int ReaderLastPage(int nHead, int total, int top, int bottom, int t, int lp)
    {
        var last = total - 1;
        while (last >= 0 && last < nHead && headKind[last] == RowRule) last--;
        if (last <= 0) return 0;
        var s = last;
        var above = 0;
        while (s > 0)
        {
            var k = s - 1;
            var h = k < nHead ? (headKind[k] == RowRule ? 3 : headKind[k] == RowInvLast ? lp + 1 : lp) : lp;
            if (top + above + h + lp - 2 * t > bottom) break;
            above += h;
            s--;
        }
        return s;
    }

    /// <summary>The reference's draw(): one row of the head or the memo at y; false (nothing drawn) when a text row does
    /// not fit above the limit. Title rows are inverse bars, the last one a row short (two clear rows under it); the rule
    /// is a dotted line in a 3-row block.</summary>
    static bool ReaderRow(FrontRoomsPhoneCanvas c, int kind, int ind, string text, ref int y, int limit)
    {
        int t = c.T, lp = c.Lp;
        var hgt = kind == RowRule ? 3 : kind == RowInvLast ? lp + 1 : lp;
        if (kind != RowRule && y + lp - 2 * t > limit) return false;
        if (kind == RowInv || kind == RowInvLast)
        {
            c.Rect(0, y, W, lp - (kind == RowInvLast ? 1 : 0), 1);
            c.Text(M, y + c.Toff, text, 0);
        }
        else if (kind == RowRule) c.HLine(M, y + 1, W - 2 * M, 1, 1, 1);
        else if (kind == RowMid) c.Text(FloorDiv(W - c.Tw(text), 2), y + c.Toff, text);
        else if (!string.IsNullOrEmpty(text)) c.Text(M + ind, y + c.Toff, text);
        y += hgt;
        return true;
    }

    // The records' version is in the key: a second filing of the same id refreshes the document's words in place
    // (FrontRoomsPhoneRecords.FileDocument keeps the object and bumps the version), so the object alone does not say
    // the text is the same.
    void LayoutReader(FrontRoomsPhoneCanvas c, FrontRoomsPhoneDocument d, int version, int width, string remedy)
    {
        var key = new LayoutKey { Source = d, Version = version, T = c.T, Lang = c.Lang, Head = remedy };
        if (readerLaid && key.Same(ref readerKey)) return;
        readerKey = key;
        readerLaid = true;
        headKind.Clear();
        headText.Clear();
        memoInd.Clear();
        memoText.Clear();
        // the head: the title as inverse bars (label wrap, 22 columns), the place, the dotted rule (E51-E53)
        var title = string.IsNullOrEmpty(d.title) ? FrontRoomsLanguage.T("UNTITLED") : d.title;
        List<string> lines;
        if (remedy != null)
        {
            // TW6: the heading remedy over the head, scrolling with it
            lines = c.Wrap(remedy, W - 2 * M);
            for (var k = 0; k < lines.Count; k++)
            {
                headKind.Add(RowMid);
                headText.Add(lines[k]);
            }
        }
        lines = c.Wrap(title, W - 2 * M, true);
        for (var k = 0; k < lines.Count; k++)
        {
            headKind.Add(k == lines.Count - 1 ? RowInvLast : RowInv);
            headText.Add(lines[k]);
        }
        lines = c.Wrap(MetaOf(d, FrontRooms3DGame.FloorLabel(d.floor)), W - 2 * M, true);
        for (var k = 0; k < lines.Count; k++)
        {
            headKind.Add(RowTxt);
            headText.Add(lines[k]);
        }
        headKind.Add(RowRule);
        headText.Add(string.Empty);
        // the memo: one paragraph a line of the body (a blank one a blank line); header fields before the first blank
        // paragraph and numbered lines hang (E54, D19, D21)
        if (string.IsNullOrEmpty(d.body)) return;
        var body = d.body.Replace("\r", string.Empty).Split('\n');
        var head = true;
        for (var i = 0; i < body.Length; i++)
        {
            var para = body[i];
            if (para.Length == 0)
            {
                head = false;
                AddMemo(0, string.Empty);
                continue;
            }
            var keyLen = head ? HeadField(para) : 0;
            if (keyLen == 0) keyLen = Numbered(para);
            if (keyLen > 0 && c.Tw(para) > width)
            {
                var k = para.Substring(0, keyLen);
                var rest = para.Substring(keyLen);
                if (!k.EndsWith(" ", StringComparison.Ordinal)) k += " ";
                var ind = c.Tw(k) + (c.Cjk ? 0 : c.T);
                var longest = 0;
                if (!c.Cjk)
                {
                    var words = FrontRoomsPhoneCanvas.PyStr.Split(rest);
                    for (var w = 0; w < words.Count; w++) longest = Math.Max(longest, c.Tw(words[w]));
                }
                // double type, a hanging indent past half the line, or one that would break a word: no indent
                var parts = c.T > 1 || ind > FloorDiv(width, 2) || longest > width - ind ? null : c.Wrap(rest, width - ind);
                if (parts != null && parts.Count > 0)
                {
                    AddMemo(0, k + parts[0]);
                    for (var p = 1; p < parts.Count; p++) AddMemo(ind, parts[p]);
                    continue;
                }
            }
            var plain = c.Wrap(para, width);
            for (var p = 0; p < plain.Count; p++) AddMemo(0, plain[p]);
        }
    }

    void AddMemo(int ind, string text)
    {
        memoInd.Add(ind);
        memoText.Add(text);
    }

    // A memo line with something to read (pages.py's s.strip()): a blank line is no card. No allocation (no Trim).
    static bool HasInk(string text)
    {
        if (string.IsNullOrEmpty(text)) return false;
        for (var i = 0; i < text.Length; i++) if (!char.IsWhiteSpace(text[i])) return true;
        return false;
    }

    /// <summary>re.match(r'^(\S{1,6}:\s?)(.*)$', para): 1 to 6 characters that are not white space then ':' (the longest
    /// that matches, as the backtracking finds it), then one optional white space. The key's length, or 0.</summary>
    static int HeadField(string p)
    {
        var run = 0;
        while (run < p.Length && run < 7 && !FrontRoomsPhoneCanvas.PyStr.IsSpace(p[run])) run++;
        for (var n = Math.Min(6, run); n >= 1; n--)
        {
            if (n >= p.Length || p[n] != ':') continue;
            var len = n + 1;
            if (len < p.Length && FrontRoomsPhoneCanvas.PyStr.IsSpace(p[len])) len++;
            return len;
        }
        return 0;
    }

    /// <summary>re.match(r'^(\d{1,2}\s)(.*)$', para): one or two digits (Unicode Nd, as Python's \d) and a white space
    /// (a numbered line: 1 Charge in the cradle ...). The key's length, or 0.</summary>
    static int Numbered(string p)
    {
        var d = 0;
        while (d < p.Length && d < 3 && char.IsDigit(p[d])) d++;
        if (d < 1 || d > 2 || d >= p.Length || !FrontRoomsPhoneCanvas.PyStr.IsSpace(p[d])) return 0;
        return d + 1;
    }

    // ================================================================== the toast (toast; spec 6.6, E58-E66)

    /// <summary>toast(): a message band, double rule, the words centred, double rule, edge to edge, over whole lines and
    /// whole items; everything under it cleared (its runs dropped too), so no glyph is ever sliced. With rows r0 to r1 - 1
    /// (the item USE acted on, on Notes or Documents) it stands on them, grown evenly to the band's height and kept inside
    /// the list (from the row above its first item to the row over the soft keys' rule); else on the matrix's middle. Either
    /// way it then grows over every line it touches and over every item whose text rows it reaches (Whole), so no note or
    /// document is left as a head or a tail (12-04, VL523). While it shows, its rows answer only the band, which does
    /// nothing (bandTop). Draw it before Finish.</summary>
    void Toast(FrontRoomsPhoneCanvas c, string word, int r0, int r1)
    {
        var t = c.T;
        var bw = W - 2 * M - 2;
        var lines = c.Wrap(word, bw);
        if (lines.Count == 2 && !c.Cjk)
        {
            // balance two lines: STAND STILL / TO READ, not STAND STILL TO / READ (the shorter longer line; the first split
            // of two as good, as min() over (width, i) takes it)
            var ws = FrontRoomsPhoneCanvas.PyStr.Split(word);
            var best = -1;
            var bestW = int.MaxValue;
            for (var i = 1; i < ws.Count; i++)
            {
                int wa = c.Tw(Join(ws, 0, i)), wb = c.Tw(Join(ws, i, ws.Count - i));
                if (wa > bw || wb > bw) continue;
                var widest = Math.Max(wa, wb);
                if (widest < bestW)
                {
                    bestW = widest;
                    best = i;
                }
            }
            if (best > 0) lines = new List<string> { Join(ws, 0, best), Join(ws, best, ws.Count - best) };
        }
        else if (lines.Count == 2)
        {
            var balanced = c.BalanceCjk(word, bw);
            if (balanced != null) lines = balanced;
        }
        var gh = FrontRoomsPhoneCanvas.GlyphRows * t;
        var hb = lines.Count * c.Lp + 6;
        int topC = MTop, botC = H - c.Sk - 1;
        int z0, z1;
        if (r0 >= 0)
        {
            z0 = r0;
            z1 = r1;
            if (z1 - z0 < hb + 2)
            {
                var grow = hb + 2 - (z1 - z0);
                z0 -= FloorDiv(grow, 2);
                z1 += grow - FloorDiv(grow, 2);
            }
            var lo = (listTop >= 0 ? listTop : topC + 1) - 1;
            if (z0 < lo)
            {
                z1 += lo - z0;
                z0 = lo;
            }
            if (z1 > botC)
            {
                z0 -= z1 - botC;
                z1 = botC;
            }
            Whole(c, ref z0, ref z1, lo, botC, gh);
        }
        else
        {
            var mid = FloorDiv(topC + botC, 2);
            z0 = mid - FloorDiv(hb, 2) - 1;
            z1 = mid - FloorDiv(hb, 2) + hb + 1;
            Whole(c, ref z0, ref z1, MTop, botC, gh);
        }
        if (z1 - z0 < hb + 2)
        {
            var grow = hb + 2 - (z1 - z0);
            z0 -= FloorDiv(grow, 2);
            z1 += grow - FloorDiv(grow, 2);
        }
        z0 = Math.Max(topC, z0);
        z1 = Math.Min(botC, z1);
        c.ClearBand(z0, z1);
        // What it hides takes no finger or click while it shows: a tap on the band had opened the note or document
        // under it, or put the armed stamp on a hidden room. The targets stay as drawn, so every dot off the band
        // answers as before (trimming them would move their centres, and the nearest-centre rule with them).
        bandTop = z0;
        bandEnd = z1;
        var y = z0 + FloorDiv(z1 - z0 - hb, 2);
        c.HLine(0, y, W);
        c.HLine(0, y + 2, W);
        c.HLine(0, y + hb - 3, W);
        c.HLine(0, y + hb - 1, W);
        for (var k = 0; k < lines.Count; k++)
            c.Text(FloorDiv(W - c.Tw(lines[k]), 2), y + 3 + k * c.Lp + c.Toff, lines[k], 1);
    }

    /// <summary>toast's whole(): rows z0 to z1 - 1 grown, until nothing more is reached, over every text run they touch from
    /// row lo down (a glyph cell's gh rows, and the clear row on each side) and over every drawn item whose text rows they
    /// reach (an item's rows less its first and last; each item in turn, against the rows as grown so far), kept from row
    /// lo to botC.</summary>
    void Whole(FrontRoomsPhoneCanvas c, ref int z0, ref int z1, int lo, int botC, int gh)
    {
        var runs = c.Runs;
        while (true)
        {
            int n0 = z0, n1 = z1;
            for (var i = 0; i < runs.Count; i++)
            {
                var ry = runs[i].Y;
                if (ry >= z1 || ry + gh <= z0 || ry < lo) continue;
                n0 = Math.Min(n0, ry - 1);
                n1 = Math.Max(n1, ry + gh + 1);
            }
            for (var k = 0; k < itemRows.Count; k += 2)
            {
                int a = itemRows[k], b = itemRows[k + 1];
                if (a + 1 >= n1 || b - 1 <= n0) continue;
                n0 = Math.Min(n0, a);
                n1 = Math.Max(n1, b);
            }
            n0 = Math.Max(lo, n0);
            n1 = Math.Min(botC, n1);
            if (n0 == z0 && n1 == z1) return;
            z0 = n0;
            z1 = n1;
        }
    }

    static readonly StringBuilder joinBuilder = new StringBuilder();

    /// <summary>' '.join(ws[start:start + count]).</summary>
    static string Join(List<string> ws, int start, int count)
    {
        var sb = joinBuilder;
        sb.Length = 0;
        for (var i = start; i < start + count; i++)
        {
            if (i > start) sb.Append(' ');
            sb.Append(ws[i]);
        }
        return sb.ToString();
    }

    // ================================================================== the docked screen (screen_docked; spec 6.7, E67-E73)

    /// <summary>screen_docked()'s matrix: the battery drawn large, lying, centred in rows 14-191 (a double outline 102 x 30
    /// at x 19, row 88, its nub at x 121); 8 bars of 10 x 22 at a pitch of 12 (x 23 + 12k); the charged ones solid, the
    /// next one rising from its bottom in 4 steps (phase 0-3), or a steady outline (steady); all 8 solid when full. No
    /// words: the strip carries the date and NO SVC.</summary>
    public static void Docked(FrontRoomsPhoneCanvas c, int charged, int phase, bool full, bool steady)
    {
        // O4.1 (12-04): 102 wide, so every bar keeps 2 clear dots to the inner outline, as between bars and above and
        // below them (at 100 the 8th bar met the outline and a full phone read as seven bars and a thick end)
        const int bw = 8 * 12 + 6, bh = 30;
        var bx = FloorDiv(W - bw - 4, 2);
        var by = MTop + FloorDiv(H - MTop - bh, 2);
        c.Frame(bx, by, bw, bh);
        c.Frame(bx + 1, by + 1, bw - 2, bh - 2);
        c.Rect(bx + bw, by + 9, 4, 12);
        for (var k = 0; k < 8; k++)
        {
            var sx = bx + 4 + k * 12;
            if (full || k < charged) c.Rect(sx, by + 4, 10, bh - 8);
            else if (k == charged && steady) c.Frame(sx, by + 4, 10, bh - 8);
            else if (k == charged)
            {
                var fill = FloorDiv((FrontRoomsPhoneCanvas.Mod(phase, 4) + 1) * (bh - 8), 4);
                c.Rect(sx, by + 4 + (bh - 8) - fill, 10, fill);
            }
        }
    }

    // ================================================================== the desktop pointer (decision 11; N29)

    // arrow_nw as PhoneIcons has it, for a pointer when the atlas is missing
    const string PointerRows = "#####..|###....|####...|#.###..|#..###.|....###|.....#.";
    static FrontRoomsPhoneBits pointerFallback;

    /// <summary>The desktop pointer into the finished mask: arrow_nw with its tip (its top-left dot) on dot (col, row), each
    /// set dot inverting what is under it, half-dot by half-dot on a CJK screen (where Finish drew the type on half-dots).
    /// Kept to the matrix (rows 14-191), so the strip's rows stay clear (E2).</summary>
    public static void Pointer(FrontRoomsPhoneCanvas c, int col, int row)
    {
        var bits = Icon("arrow_nw");
        if (bits == null) bits = pointerFallback ?? (pointerFallback = FrontRoomsPhoneBits.FromRows(PointerRows));
        int d = c.Density, mw = c.Mw;
        var a = c.A;
        for (var yy = 0; yy < bits.H; yy++)
            for (var xx = 0; xx < bits.W; xx++)
            {
                if (!bits[xx, yy]) continue;
                int x = col + xx, y = row + yy;
                if (x < 0 || x >= W || y < MTop || y >= H) continue;
                for (var hy = 0; hy < d; hy++)
                    for (var hx = 0; hx < d; hx++)
                    {
                        var i = (y * d + hy) * mw + x * d + hx;
                        a[i] = a[i] == 0 ? (byte)1 : (byte)0;
                    }
            }
    }

    // ================================================================== layout caches

    /// <summary>What a cached layout was wrapped for: the records or the document, the records' version, the type scale,
    /// the language, the ForeignNote line, and TW6's heading remedy.</summary>
    struct LayoutKey
    {
        public object Source;
        public int Version, Count, T, Codex;
        public string Lang, Extra, Head;

        public bool Same(ref LayoutKey o) =>
            ReferenceEquals(Source, o.Source) && Version == o.Version && Count == o.Count && T == o.T && Codex == o.Codex
            && string.Equals(Lang, o.Lang, StringComparison.Ordinal) && ReferenceEquals(Extra, o.Extra) && ReferenceEquals(Head, o.Head);
    }
}
