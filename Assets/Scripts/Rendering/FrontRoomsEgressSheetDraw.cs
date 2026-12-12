using System;
using System.Collections.Generic;

/// <summary>
/// The EGRESS live sheet's print, drawn once at the hang (wayfinding/20_design.md section 8; FrontRoomsEgressSheet hangs it).
/// Plain C# with no UnityEngine, so it runs on a worker thread (and in the lookdev harness), or on WebGL (no threads there)
/// in short steps from the sheet's Update (Begin, Step: the same drawing, a few milliseconds of it a frame): the plan of
/// the cells round the sheet, the route and the goal, in A.12's look (Tools/print/ink/art_from_graphic/placard:
/// placard.swift v3 and tutorial_placard.swift sheets A and B, as delivered), over A.12's fixed blocks and words
/// pre-rendered by A.12's own generator (Prop_EvacPlan_Live_Words: coverage words and banded blocks;
/// Prop_EvacPlan_Live_Swatch).
///
/// The sheet is 432 x 279 mm on the landing print's texel grid: 4096 x 2048 texels, sheet y 0 at TopRows texels from the
/// top (pack_evac_plan.py's stretch of the 6 px/mm art padded to 1676 rows; the kit's uvV). Tier 1 and 2 draw the same grid
/// at 1/2 and 1/4 (2048 x 1024, 1024 x 512): words and blocks are box-averaged from the tier-0 atlas at their tier-0 places.
/// Inks are A.12's (sRGB, measured on its print): paper 244 241 232, print 23 23 23, safety red 199 15 46; blending is
/// done in sRGB as CoreGraphics does in the generator. The glowing marks (YOU ARE HERE, the route, the EXIT stair) get
/// A.12's phosphor underprint (HALO 1.5 mm of #DDE5C3 multiplied under every ink) and the glow mask is where that ink stays
/// visible (tutorial_placard.swift render()). Mips are box-filtered in linear light. Desktop may take BC1 (sRGB print,
/// linear glow), encoded here.
///
/// v2 after the 12-06 playtest (20_design.md section 10 item 3; Red 2026-12-09, chat 墙纸箭头引导机制: "全部按推荐"):
/// - The words follow the game's language, as A62 asks of world text. The print takes the language's copy of the atlas
///   (FrontRoomsWorldText, loaded by FrontRoomsEgressSheet) with the same keys; a composed token (LEVEL B + digits, SHEET A-,
///   the MATCH LINE) may end in a piece of the language's own after its digits (Composed, "/after"), so 第 B3 层 and B3階
///   can be printed. The READ text's composed lines come from whole clauses with {0} looked up in the language's table
///   (Plan.say; Transcript), English whole where a row is missing.
/// - The reader's forward is up, as section 8 item 3 asks: Layout turns the plan to the reader's facing (wallDir), which it
///   always did (the 12-06 sheet at 18:42 hung on a north wall, so north was up there too).
/// - A route the level line ends at a key door (Plan.keyDoorEnd) stops short of that door, which is drawn in safety red with
///   its swing and glows, in place of a MATCH LINE (KeyDoorOf).
/// - Labels and the way (关卡设计 12-11, the lost sheet's capture: YOU ARE HERE read as crossing the route, a key door merged into
///   YOU ARE HERE): the route, its phosphor halo and each leg's reach past its turn are one mark for the labels, dashes and gaps
///   alike (DrawRouteLine), so a label steps off the way; a key door on the reader's own cell, a way of one step that dashes cannot
///   show, is reached by a leader, the route's line unbroken from YOU ARE HERE's ring through the door to its head just past the
///   door (Leader). Nothing here takes the reader to be in the window's middle: the level line moves the lost sheet's window round
///   them (LostSheetWindow, 15 x 9 and its turn kept, the reader 2 cells in from every edge).
/// </summary>
public sealed class FrontRoomsEgressSheetDraw
{
    // ---------------------------------------------------------------- the sheet and its texel grid
    public const double SheetW = 432.0, SheetH = 279.0;
    public const int PrintW = 4096, PrintH = 2048;
    public const double TexX = 4096.0 / 432.0, TexY = 2048.0 * 6.0 / 1676.0, TopRows = 2048.0 / 1676.0;

    // Edge kinds (FrontRooms.Map.EdgeKind values), door bits, goals: as FrontRoomsEgressSheet's API.
    public const byte Open = 0, Arch = 1, Wall = 2, Door = 3, Window = 4;
    public const byte DoorHingeHigh = 1, DoorSwingHigh = 2;
    public const int GoalNone = 0, GoalExit = 1, GoalStation = 2;
    static readonly int[] DirX = { 1, 0, -1, 0 }, DirY = { 0, 1, 0, -1 };

    // A.12's inks (sRGB bytes) and the phosphor underprint (tutorial_placard.swift: PAPER, PHOS rev 2, HALO_MM)
    const int PaperR = 244, PaperG = 241, PaperB = 232;
    const int PrintR = 23, PrintG = 23, PrintB = 23;
    const int RedR = 199, RedG = 15, RedB = 46;
    const double PhosR = 221.0 / 255.0, PhosG = 229.0 / 255.0, PhosB = 195.0 / 255.0;
    const double HaloMm = 1.5;
    enum Ink { Print, Red, White }

    // The plan's line weights, mm (A.12: walls are poche; doors placard.swift / planDoor 0.5 leaf + 0.3 arc; grid 0.25
    // dash-dot 6 2 1 2; bubbles r 3.4 ring 0.35 cap 3.0; match line 1.0 dash-dot 9 2.5 2 2.5; route 0.9 red dashed 3.5 2
    // with a 4.5 x 5.2 head; YOU ARE HERE dot r 3.4 + ring r 5.3 x 0.6)
    const double WallT = 1.1, LeafW = 0.5, ArcW = 0.3, GlassW = 0.25, GridW = 0.25, BubR = 3.4, BubW = 0.35;
    const double MatchW = 1.0, RouteW = 0.9, RouteDash = 3.5, RouteGap = 2.0, HeadLen = 4.5, HeadHalf = 2.6, HeadBack = 3.0;
    const double YahR = 3.4, YahRing = 5.3, YahRingW = 0.6, DoorM = 1.0, WindowM = 1.4, ArchDefaultM = 1.4;
    // The key door's leaf and arc, in safety red: A.12's door weights made heavier by about half (0.5 -> 0.7, 0.3 -> 0.45), so
    // the door the route stops at reads as marked beside every other door, in the route's own ink.
    const double KeyLeafW = 0.7, KeyArcW = 0.45;
    // The leader through a key door on the reader's own cell (Leader): the route's weight and head, the line solid. Its head's
    // broad end clears the wall's far face by LeaderClear when it goes wholly past the door (the leaf opens toward the reader:
    // nothing stands beyond the door); with the leaf beyond the door, the head's tip passes that face by LeaderTip and its broad
    // end stays on the reader's side, clear of the leaf.
    const double LeaderClear = 0.6, LeaderTip = 1.0;
    // A leg's reach past its turn, for the labels: the eye carries a dashed leg on by about a dash and a gap, so a label standing in
    // line with a leg just past its corner reads as sitting on the way (关卡设计's capture 12-11, sheet A-31: YOU ARE HERE 1.6 mm off
    // the ink, clear of the halo, read as crossing the route). That reach is a mark as the line is (DrawRouteLine).
    const double RouteReach = RouteDash + RouteGap;

    // ---------------------------------------------------------------- input, atlas, output
    /// <summary>The call's data, plain (FrontRoomsEgressSheet.ToPlan fills it from its Input).</summary>
    public sealed class Plan
    {
        public int minX, minY, width, height;
        /// <summary>Per cell (i + j * width): 1 shown.</summary>
        public byte[] shown;
        /// <summary>Per cell side (cell * 4 + k, k 0 E 1 N 2 W 3 S): the EdgeKind value, the door bits, an arch's centre and width (m).</summary>
        public byte[] kind, door;
        public float[] at, span;
        public int sheetX, sheetY, wallDir;
        public float along;
        public int[] routeX, routeY;
        public int routeCount;
        public int goal, goalX, goalY, exitX, exitY;
        public bool exitStair, exitLocked;
        public int floor;
        public bool stationFloor;
        public int sheet, matchSheet;
        /// <summary>The level line ended the route at a key door (FrontRoomsEgressSheet.Input.endsAtKeyDoor): the route's last
        /// step crosses it. Drawn marked, the route stopping short of it, with no MATCH LINE (KeyDoorOf).</summary>
        public bool keyDoorEnd;
        /// <summary>The READ text's templates (Templates()) that have a row in the language on screen: English key to its row,
        /// read on the main thread (FrontRoomsEgressSheet.ToPlan), read-only here. Null in English: every line English.</summary>
        public Dictionary<string, string> say;
    }

    /// <summary>The words atlas (R8 coverage, Prop_EvacPlan_Live_Words) and its manifest, and the swatch (RGBA); rows top-down
    /// as in the PNGs and the layout's rects (a texture's data is bottom-up: FrontRoomsEgressSheet flips it on load).</summary>
    public sealed class Atlas
    {
        /// <summary>A word's patch. inkMm: the match line label's ink, mm over and under its baseline (head and digits, as
        /// placed), on a language's label head (MatchLine places the label by it); null where the layout has none (English).</summary>
        public sealed class Word { public int x, y, w, h; public double ox, oy, adv, cap, rot; public double[] inkMm; }
        public sealed class Band { public string block, ink; public int x, y, w, h, tx, ty; }
        public int width, height;
        public byte[] cov;
        public int swatchW, swatchH;
        public byte[] swatch;
        public readonly Dictionary<string, Word> words = new Dictionary<string, Word>(StringComparer.Ordinal);
        public readonly List<Band> bands = new List<Band>();
        public readonly List<Band> swatches = new List<Band>();

        public void AddWord(string key, string style, int x, int y, int w, int h, double ox, double oy, double adv, double cap, double rot, double[] inkMm = null)
        {
            words[key + "|" + style] = new Word { x = x, y = y, w = w, h = h, ox = ox, oy = oy, adv = adv, cap = cap, rot = rot, inkMm = inkMm };
        }

        public void AddBand(string block, string ink, int x, int y, int w, int h, int tx, int ty)
        {
            bands.Add(new Band { block = block, ink = ink, x = x, y = y, w = w, h = h, tx = tx, ty = ty });
        }

        public void AddSwatch(string block, int x, int y, int w, int h, int tx, int ty)
        {
            swatches.Add(new Band { block = block, ink = "rgba", x = x, y = y, w = w, h = h, tx = tx, ty = ty });
        }
    }

    /// <summary>The print and glow, every mip level packed one after another (offsets per level), rows bottom-up as a texture
    /// holds them (row 0 = v 0, the sheet's bottom), and what was made.</summary>
    public sealed class Result
    {
        public int width, height, mips, glowWidth, glowHeight, glowMips;
        public bool bc1;
        public byte[] print, glow;
        public int[] printOffsets, glowOffsets;
        public string[] transcript;
        public float[] regions;
        public int sheet, matchSheet;
        public string scaleNote, matchSide;
        public double msRaster, msMips, msEncode;
        public string log;
    }

    // ---------------------------------------------------------------- one build
    readonly Plan plan;
    readonly Atlas atlas;
    readonly int div, W, H;
    readonly double sx, sy, oy;
    byte[] px;
    readonly System.Text.StringBuilder log = new System.Text.StringBuilder();

    FrontRoomsEgressSheetDraw(Plan plan, Atlas atlas, int tier)
    {
        this.plan = plan;
        this.atlas = atlas;
        div = 1 << Math.Max(0, Math.Min(2, tier));
        W = PrintW / div;
        H = PrintH / div;
        sx = TexX / div;
        sy = TexY / div;
        oy = TopRows / div;
    }

    /// <summary>Draw the sheet. tier 0: 4096 x 2048, 1: 2048 x 1024, 2: 1024 x 512. bc1: encode print and glow as BC1.</summary>
    public static Result Build(Plan plan, Atlas atlas, int tier, bool bc1)
    {
        var d = new FrontRoomsEgressSheetDraw(plan, atlas, tier);
        return d.Run(bc1);
    }

    // WebGL draws the same in steps (Steps, below): a part added here or in DrawPlan goes there too, in the same place.
    Result Run(bool bc1)
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var result = new Result { width = W, height = H, bc1 = bc1 };
        // every mip level in one array, level 0 first: the raster draws into level 0, the mips follow in place
        int[] printOffsets;
        px = new byte[ChainBytes(W, H, 4, out printOffsets)];
        for (var i = 0; i < W * H; i++)
        {
            var o = i * 4;
            px[o] = PaperR; px[o + 1] = PaperG; px[o + 2] = PaperB; px[o + 3] = 255;
        }
        Layout();
        DrawSheet();
        DrawPlan();
        DrawLegendNotesAlarm();
        // the glow at half the print's size (box of the full-size mask), as RGBA grey, every level in one array
        var gw = Math.Max(1, W / 2);
        var gh = Math.Max(1, H / 2);
        int[] glowOffsets;
        var glow = new byte[ChainBytes(gw, gh, 4, out glowOffsets)];
        Underprint(glow, gw, gh);
        // drawn top-down (the sheet's y, as the art's PNG rows); a texture's row 0 is its BOTTOM (v 0): flip level 0 of both
        FlipRows(px, 0, W, H, 4);
        FlipRows(glow, 0, gw, gh, 4);
        result.msRaster = watch.Elapsed.TotalMilliseconds;
        watch.Restart();
        result.mips = MipsSrgb(px, W, H, printOffsets);
        result.glowMips = MipsLinear(glow, gw, gh, glowOffsets);
        result.glowWidth = gw;
        result.glowHeight = gh;
        result.msMips = watch.Elapsed.TotalMilliseconds;
        watch.Restart();
        if (bc1)
        {
            result.print = EncodeChainBc1(px, printOffsets, W, H, out result.printOffsets);
            result.glow = EncodeChainBc1(glow, glowOffsets, gw, gh, out result.glowOffsets);
        }
        else
        {
            result.print = px;
            result.printOffsets = printOffsets;
            result.glow = glow;
            result.glowOffsets = glowOffsets;
        }
        result.msEncode = watch.Elapsed.TotalMilliseconds;
        Describe(result);
        px = null;
        return result;
    }

    // What goes with the print: the READ transcript and regions (the landing's: plan, legend, alarm, title block), the sheet
    // numbers, the notes.
    void Describe(Result result)
    {
        result.transcript = Transcript();
        result.regions = new float[]
        {
            20f, 46f, 268f, 158f, 2.8f,   // plan
            296f, 46f, 118f, 158f, 2.8f,  // legend
            20f, 208f, 268f, 51f, 3.6f,   // alarm
            296f, 241f, 118f, 20f, titleCap,   // titleblock
        };
        result.sheet = sheetNo;
        result.matchSheet = matchNo;
        result.scaleNote = scaleNote;
        result.matchSide = matchSide < 0 ? "none" : SideNames[matchSide];
        result.log = log.ToString();
    }

    // ---------------------------------------------------------------- layout: the reader's frame and the plan box
    static readonly string[] SideNames = { "up", "right", "down", "left" };
    int fx, fy, rx, ry;               // the reader's forward (the wall's side) and right, map directions
    int across, deep;                 // the window in the reader's frame, cells
    double mmPerM, cxm, cym;          // plan scale; the window's centre, map metres
    double pcx, pcy, px0, py0, px1, py1;   // plan centre and box, sheet mm
    int matchSide = -1;               // 0 up, 1 right, 2 down, 3 left (sheet), -1 none
    bool bubTop, bubLeft;
    string scaleNote, scaleRatio;
    int sheetNo, matchNo;
    float titleCap = 3.6f;
    double yahX, yahY;                // YOU ARE HERE, sheet mm
    readonly List<double[]> route = new List<double[]>();   // the route polyline, sheet mm
    int routeEnd;                     // 0 none, 1 EXIT, 2 station, 3 match line, 4 open end, 5 the key door
    // A small integer hash (no random, no time): the sheet number of an unnumbered sheet.
    static int SheetHash(int floor, int x, int y)
    {
        unchecked
        {
            uint h = 2166136261u;
            h = (h ^ (uint)floor) * 16777619u;
            h = (h ^ (uint)x) * 16777619u;
            h = (h ^ (uint)y) * 16777619u;
            h ^= h >> 15;
            return (int)(h & 0x7fffffff);
        }
    }

    // Scales (mm on paper per metre) with their A.12 note: 1/8", 3/32", 1/16", 1/32" = 1'-0".
    static readonly double[] Scales = { 1000.0 / 96.0, 1000.0 / 128.0, 1000.0 / 192.0, 1000.0 / 384.0 };
    static readonly string[] ScaleNotes = { "SCALE: 1/8\" = 1'-0\"", "SCALE: 3/32\" = 1'-0\"", "SCALE: 1/16\" = 1'-0\"", "SCALE: 1/32\" = 1'-0\"" };
    // The same notes' inch scale alone, for the READ text's line through DraftScale ("SCALE: " + ratio is the note, byte for byte).
    static readonly string[] ScaleRatios = { "1/8\" = 1'-0\"", "3/32\" = 1'-0\"", "1/16\" = 1'-0\"", "1/32\" = 1'-0\"" };
    // Margins round the plan box, mm: a bubble side, a match line side (horizontal / vertical label).
    const double BubMargin = 10.8, BubCentre = 7.2, MatchMargin = 8.0, MatchLineOff = 3.0;
    const double BandTop = 45.2, BandBottom = 207.2, BandLeft = 20.0, BandRight = 292.0;

    void Layout()
    {
        var d = ((plan.wallDir % 4) + 4) % 4;
        fx = DirX[d];
        fy = DirY[d];
        rx = fy;
        ry = -fx;
        across = fx == 0 ? plan.width : plan.height;
        deep = fx == 0 ? plan.height : plan.width;
        cxm = (plan.minX + plan.width * 0.5) * 3.0;
        cym = (plan.minY + plan.height * 0.5) * 3.0;
        // a route the level line ends at a key door stops there, even where the door is on the window's edge: no match line
        KeyDoorOf();
        // the side of the plan the route leaves by (its last cell outside the window)
        if (plan.routeCount >= 2 && !keyDoor)
        {
            var lx = plan.routeX[plan.routeCount - 1];
            var ly = plan.routeY[plan.routeCount - 1];
            if (!InWindow(lx, ly))
            {
                var sdx = 0.0;
                var sdy = 0.0;
                DirToSheet(lx - plan.routeX[plan.routeCount - 2], ly - plan.routeY[plan.routeCount - 2], out sdx, out sdy);
                matchSide = sdy < -0.5 ? 0 : sdx > 0.5 ? 1 : sdy > 0.5 ? 2 : 3;
            }
        }
        bubTop = matchSide != 0;
        bubLeft = matchSide != 3;
        var top = (bubTop ? BubMargin : 0.0) + (matchSide == 0 ? MatchMargin : 0.0);
        var bottom = (bubTop ? 0.0 : BubMargin) + (matchSide == 2 ? MatchMargin : 0.0);
        var left = (bubLeft ? BubMargin : 0.0) + (matchSide == 3 ? MatchMargin : 0.0);
        var right = (bubLeft ? 0.0 : BubMargin) + (matchSide == 1 ? MatchMargin : 0.0);
        var pick = Scales.Length - 1;
        for (var i = 0; i < Scales.Length; i++)
        {
            var c = 3.0 * Scales[i];
            if (deep * c + top + bottom <= BandBottom - BandTop && across * c + left + right <= BandRight - BandLeft) { pick = i; break; }
        }
        mmPerM = Scales[pick];
        scaleNote = ScaleNotes[pick];
        scaleRatio = ScaleRatios[pick];
        var pw = across * 3.0 * mmPerM;
        var ph = deep * 3.0 * mmPerM;
        px0 = BandLeft + left + (BandRight - BandLeft - left - right - pw) * 0.5;
        py0 = BandTop + top + (BandBottom - BandTop - top - bottom - ph) * 0.5;
        px1 = px0 + pw;
        py1 = py0 + ph;
        pcx = (px0 + px1) * 0.5;
        pcy = (py0 + py1) * 0.5;
        // YOU ARE HERE: the reader's spot, the sheet cell's middle depth, along the wall at the frame
        ToSheet(plan.sheetX * 3.0 + 1.5 + rx * plan.along, plan.sheetY * 3.0 + 1.5 + ry * plan.along, out yahX, out yahY);
        // SHEET A-x and the match's A-n: the caller's, else a number from A-4 to A-98 fixed by the floor and the sheet's cell
        // (A-2 is the landing sheet, A-3 the wall stamp), so the same Input always draws the same print (a re-hang after a
        // chunk rebuild shows the sheet the player read).
        sheetNo = plan.sheet > 0 ? plan.sheet : 4 + SheetHash(plan.floor, plan.sheetX, plan.sheetY) % 95;
        matchNo = plan.matchSheet > 0 ? plan.matchSheet : sheetNo + 1;
        if (matchNo > 99) matchNo = 4;
        log.Append("layout: facing " + d + ", window " + plan.width + " x " + plan.height + " (across " + across + ", deep " + deep + "), " + scaleNote
                   + ", plan box " + F(px0) + ".." + F(px1) + " x " + F(py0) + ".." + F(py1) + " mm, match " + (matchSide < 0 ? "none" : SideNames[matchSide])
                   + ", sheet A-" + sheetNo + "\n");
    }

    // ---------------------------------------------------------------- the key door (20_design.md section 10 item 3)
    // Red 2026-12-09 "全部按推荐": YOU ARE HERE and the goal sit inside the window; when the goal cannot, the route stops at the
    // next key door on it and the sheet marks that door, never ending at a MATCH LINE alone (the 12-06 sheet at 18:42 did). The
    // level line chooses the door and says so (Plan.keyDoorEnd: the route's last step crosses it). Here it is checked: every
    // step a 4-neighbour one, every cell before the door inside the window, the edge a door (not the EXIT door, which has its
    // own marks). Anything else draws the route's end as it would be drawn without the flag, logged.
    bool keyDoor;
    int keyAx, keyAy;                 // the key door's edge: its west / south cell (as EdgeBetween takes them)
    bool keyEast;                     // and whether it is that cell's east edge (else its north edge)
    bool keyDoorDrawn, keyOpensNear;  // Edges drew it; its leaf opens into the cell the route comes from (the reader's side)

    void KeyDoorOf()
    {
        keyDoor = false;
        if (!plan.keyDoorEnd) return;
        var n = plan.routeCount;
        string why = null;
        if (n < 2) why = "the route has no step";
        for (var k = 0; k + 1 < n && why == null; k++)
        {
            if (StepDir(k) < 0) why = "cells " + k + " and " + (k + 1) + " are not neighbours";
            else if (!InWindow(plan.routeX[k], plan.routeY[k])) why = "cell " + k + " is outside the window";
        }
        if (why == null)
        {
            int ax = plan.routeX[n - 2], ay = plan.routeY[n - 2], bx = plan.routeX[n - 1], by = plan.routeY[n - 1];
            var kind = plan.kind[CellIndex(ax, ay) * 4 + StepDir(n - 2)];
            var exitEdge = plan.goal == GoalExit && ax == plan.exitX && bx == plan.exitX && Math.Min(ay, by) == plan.exitY - 1 && Math.Max(ay, by) == plan.exitY;
            if (kind != Door) why = "its last step crosses edge kind " + kind + ", not a door";
            else if (exitEdge) why = "its last step is the EXIT door";
            else
            {
                keyDoor = true;
                keyEast = ay == by;
                keyAx = Math.Min(ax, bx);
                keyAy = Math.Min(ay, by);
            }
        }
        log.Append(keyDoor ? "key door: the edge " + (keyEast ? "east" : "north") + " of " + keyAx + "," + keyAy + "\n"
                           : "key door asked, none drawn: " + why + "\n");
    }

    bool InWindow(int x, int y) => x >= plan.minX && y >= plan.minY && x < plan.minX + plan.width && y < plan.minY + plan.height;

    int CellIndex(int x, int y) => (x - plan.minX) + (y - plan.minY) * plan.width;

    bool Shown(int x, int y) => InWindow(x, y) && plan.shown[CellIndex(x, y)] != 0;

    void ToSheet(double mx, double my, out double X, out double Y)
    {
        var dx = mx - cxm;
        var dy = my - cym;
        X = pcx + (dx * rx + dy * ry) * mmPerM;
        Y = pcy - (dx * fx + dy * fy) * mmPerM;
    }

    void DirToSheet(double dx, double dy, out double X, out double Y)
    {
        X = dx * rx + dy * ry;
        Y = -(dx * fx + dy * fy);
    }

    static string F(double v) => v.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture);

    // ---------------------------------------------------------------- the sheet's fixed parts (sheet(), notes(), legend(), alarmBlock())
    void DrawSheet()
    {
        // printed border: frameRect(12, 12, 408, 255, 0.7)
        StrokeRectOutline(12, 12, 420, 267, 0.7, Ink.Print);
        // header: EVACUATION PLAN at 20, the floor token right-aligned at 412, baseline 37; rule at 44
        DrawWords("head", new[] { "EVACUATION PLAN" }, 0.6, 20, 37, 0, Ink.Print);
        DrawWords("head", LevelKeys("head"), 0.6, 412, 37, 2, Ink.Print);
        FillRect(20, 44 - 0.3, 412, 44 + 0.3, Ink.Print);
        // title block (sheet()): LEVEL n | SHEET A-x | PRINTED 11/89 in cells sized by their words, scaled to 112 mm
        var longToken = plan.floor > 10;   // "LEVEL B10+" is longer than 8 characters: every cell at 3.2
        var style = longToken ? "tb32" : "tb36";
        titleCap = longToken ? 3.2f : 3.6f;
        var cap = (double)titleCap;
        var cells = new[] { LevelKeys(style), SheetKeys(style, sheetNo), new[] { "PRINTED 11/89" } };
        var widths = new double[3];
        var sum = 0.0;
        for (var i = 0; i < 3; i++)
        {
            widths[i] = WordsWidth(style, cells[i], 0.15) + 0.15 + 6.0;
            sum += widths[i];
        }
        var scale = 112.0 / sum;
        double ty = 243, th = 16;
        StrokeRectOutline(300, ty, 412, ty + th, 0.6, Ink.Print);
        var x = 300.0;
        for (var i = 0; i < 3; i++)
        {
            var w = widths[i] * scale;
            if (i > 0) FillRect(x - 0.3, ty, x + 0.3, ty + th, Ink.Print);
            DrawWords(style, cells[i], 0.15, x + w / 2, ty + th / 2 + cap / 2, 1, Ink.Print);
            x += w;
        }
    }

    // The floor token in a style: LEVEL 0 whole, else LEVEL B and its digits (B10+ for ten and deeper), as Composed sets them.
    string[] LevelKeys(string style)
    {
        if (plan.floor <= 1) return new[] { "LEVEL 0" };
        var depth = plan.floor - 1;
        return Composed(style, "LEVEL B", depth >= 10 ? "10+" : Num(depth));
    }

    string[] SheetKeys(string style, int n) => Composed(style, "SHEET A-", Num(n));

    /// <summary>The key of a composed token's closing piece: "&lt;prefix&gt;/after" in the prefix's style (平面视觉's layouts).</summary>
    public const string AfterSuffix = "/after";

    // A composed token: its prefix word, a word per character of its digits (no kerning between these pieces in Heros, checked
    // by the generator), then the prefix's closing piece when the atlas has one. The tables set every floor token, sheet number
    // and match line as prefix + digits (+ a closing piece): 第 B{0} 层, B{0}階, B{0}층, EBENE B{0}; so a language's copy of the
    // layout (FrontRoomsWorldText) keeps the English keys, draws its own glyphs under them and adds "LEVEL B/after" (层, 層, 階,
    // 층) where its word goes on after the number: the zh-Hans, zh-Hant, ja and ko layouts carry it in head, tb36 and tb32
    // (平面视觉 12-09, egress_words README section 4), after the digits and after B10+'s "+". English has no closing pieces:
    // its keys, and its print, are as before.
    string[] Composed(string style, string prefix, string digits)
    {
        var after = Word(prefix + AfterSuffix, style) != null;
        var keys = new string[1 + digits.Length + (after ? 1 : 0)];
        keys[0] = prefix;
        for (var i = 0; i < digits.Length; i++) keys[1 + i] = digits.Substring(i, 1);
        if (after) keys[keys.Length - 1] = prefix + AfterSuffix;
        return keys;
    }

    static string Num(int n) => n.ToString(System.Globalization.CultureInfo.InvariantCulture);

    string LevelText() => plan.floor <= 1 ? "LEVEL 0" : plan.floor - 1 >= 10 ? "LEVEL B10+" : "LEVEL B" + (plan.floor - 1).ToString(System.Globalization.CultureInfo.InvariantCulture);

    void DrawLegendNotesAlarm()
    {
        for (var part = 0; part < LegendParts; part++) LegendNotesAlarm(part);
    }

    // In four parts (WebGL draws one a step): 0 the legend and its swatch, 1 the notes and the north arrow, 2 the alarm
    // block's red field, 3 its white words and rule.
    const int LegendParts = 4;

    void LegendNotesAlarm(int part)
    {
        var full = plan.stationFloor;
        if (part == 0)
        {
            var legend = full ? "legend_full" : "legend_phase0";
            foreach (var b in atlas.bands)
                if (b.block == legend) DrawBand(b, b.ink == "red" ? Ink.Red : b.ink == "white" ? Ink.White : Ink.Print);
            foreach (var s in atlas.swatches)
                if (s.block == legend) DrawSwatch(s);
        }
        else if (part == 1)
        {
            // notes (notes(): the north arrow at 306, y + 6 and the lines at 318, y + 4 + 5.5 i, Heros 2.8 mm; y 176)
            North(306, 182);
            DrawWords("note", new[] { scaleNote }, 0.2, 318, 180, 0, Ink.Print);
            DrawWords("note", new[] { "THIS FLOOR MAY DIFFER FROM PLAN" }, 0.2, 318, 185.5, 0, Ink.Print);
        }
        else if (part == 2)
        {
            // alarm block (alarmBlock()): the red field, then its white words and rule
            FillRect(20, 208, 288, 259, Ink.Red);
        }
        else
        {
            var alarm = full ? "alarm_full" : "alarm_phase0";
            foreach (var b in atlas.bands)
                if (b.block == alarm) DrawBand(b, Ink.White);
        }
    }

    // North arrow (north()): ring r 6 x 0.35, the arrow (tip 6 along, back corners 2 back and 2.6 across, the notch at
    // the centre), N past the tip; turned to where north is on this sheet (sheet A's points down: its reader faces south).
    void North(double x, double y)
    {
        Ring(x, y, 6, 0.35, Ink.Print);
        double nx, ny;
        DirToSheet(0, 1, out nx, out ny);
        var pts = new double[]
        {
            x + 6 * nx, y + 6 * ny,
            x - 2 * nx - 2.6 * -ny, y - 2 * ny - 2.6 * nx,
            x, y,
            x - 2 * nx + 2.6 * -ny, y - 2 * ny + 2.6 * nx,
        };
        FillPolygon(pts, Ink.Print);
        // N: past the tip when the arrow is vertical (sheet A's N, baseline 12.2 below an arrow pointing down; v3's above one
        // pointing up); above the ring when it lies across, clear of the notes on its right and the legend on its left
        if (Math.Abs(ny) > 0.5) DrawWords("north", new[] { "N" }, 0, x, y + 10.6 * ny + 1.6, 1, Ink.Print);
        else DrawWords("north", new[] { "N" }, 0, x, y - 8.2, 1, Ink.Print);
    }

    // ---------------------------------------------------------------- the plan
    readonly List<double[]> glowRects = new List<double[]>();     // x0 y0 x1 y1 (mm): band seeds
    readonly List<double[]> glowCircles = new List<double[]>();   // cx cy r
    readonly List<double[]> glowPolys = new List<double[]>();     // polygon points
    bool[] occ, occMark;
    const double OccCell = 0.5;
    int occW, occH;

    // WebGL's Steps runs the same parts in this order (its grids in its set of arrays; Labels a label a step).
    void DrawPlan()
    {
        Occupancy();
        Grid();
        Edges();
        Goal();
        Route();
        Yah();
        Labels();
        MatchLine();
    }

    // The label grids, 0.5 mm cells over the whole sheet, empty.
    void Occupancy()
    {
        OccupancySize();
        occ = new bool[occW * occH];
        occMark = new bool[occW * occH];
    }

    void OccupancySize()
    {
        occW = (int)(SheetW / OccCell) + 1;
        occH = (int)(SheetH / OccCell) + 1;
    }

    // The 6 m column grid on the map's own even cell lines (world-anchored: A..Z without I, O along x; 1..99 along y),
    // dash-dot 0.25 mm, bubbles on the sides away from the match line (sheet B: ring 3.4 x 0.35, cap 3.0).
    const string GridLetters = "ABCDEFGHJKLMNPQRSTUVWXYZ";

    void Grid()
    {
        var x0m = plan.minX * 3.0;
        var x1m = (plan.minX + plan.width) * 3.0;
        var y0m = plan.minY * 3.0;
        var y1m = (plan.minY + plan.height) * 3.0;
        for (var gx = (int)Math.Ceiling(x0m / 6.0); gx * 6.0 <= x1m + 1e-6; gx++)
            GridLine(gx * 6.0, y0m, gx * 6.0, y1m, GridLetters.Substring(Mod(gx, GridLetters.Length), 1));
        for (var gy = (int)Math.Ceiling(y0m / 6.0); gy * 6.0 <= y1m + 1e-6; gy++)
            GridLine(x0m, gy * 6.0, x1m, gy * 6.0, (Mod(gy, 99) + 1).ToString(System.Globalization.CultureInfo.InvariantCulture));
    }

    static int Mod(int a, int m) => ((a % m) + m) % m;

    void GridLine(double ax, double ay, double bx, double by, string label)
    {
        double x0, y0, x1, y1;
        ToSheet(ax, ay, out x0, out y0);
        ToSheet(bx, by, out x1, out y1);
        var vertical = Math.Abs(x0 - x1) < 1e-6;
        if (vertical)
        {
            var bubY = bubTop ? py0 - BubCentre : py1 + BubCentre;
            var start = bubTop ? bubY + BubR + 0.4 : bubY - BubR - 0.4;
            var end = bubTop ? py1 + 3.0 : py0 - 3.0;
            DashLine(x0, start, x0, end, GridW, new[] { 6.0, 2.0, 1.0, 2.0 }, Ink.Print);
            Ring(x0, bubY, BubR, BubW, Ink.Print);
            DrawNumberWords("bub", label, 0, x0, bubY + 1.5, 1, Ink.Print);
        }
        else
        {
            var bubX = bubLeft ? px0 - BubCentre : px1 + BubCentre;
            var start = bubLeft ? bubX + BubR + 0.4 : bubX - BubR - 0.4;
            var end = bubLeft ? px1 + 3.0 : px0 - 3.0;
            DashLine(start, y0, end, y0, GridW, new[] { 6.0, 2.0, 1.0, 2.0 }, Ink.Print);
            Ring(bubX, y0, BubR, BubW, Ink.Print);
            DrawNumberWords("bub", label, 0, bubX, y0 + 1.5, 1, Ink.Print);
        }
    }

    // Every edge once: the cell's east and north sides, and the window's west column and south row; an edge is drawn when a
    // shown cell has it, with that cell's data (the west / south cell's when both are shown).
    void Edges()
    {
        for (var j = -1; j < plan.height; j++)
            for (var i = -1; i < plan.width; i++)
            {
                var x = plan.minX + i;
                var y = plan.minY + j;
                if (j >= 0) EdgeBetween(x, y, x + 1, y);
                if (i >= 0) EdgeBetween(x, y, x, y + 1);
            }
    }

    void EdgeBetween(int ax, int ay, int bx, int by)
    {
        var aShown = Shown(ax, ay);
        var bShown = Shown(bx, by);
        if (!aShown && !bShown) return;
        var east = bx != ax;
        int k;
        int cell;
        if (aShown) { cell = CellIndex(ax, ay); k = east ? 0 : 1; }
        else { cell = CellIndex(bx, by); k = east ? 2 : 3; }
        var s = cell * 4 + k;
        var kind = plan.kind[s];
        // the EXIT door (N's north edge into X) is drawn by the stair (Goal), shut, with its padlock and EXIT
        var exitEdge = plan.goal == GoalExit && !east && ax == plan.exitX && ay == plan.exitY - 1 && bx == plan.exitX && by == plan.exitY;
        if (exitEdge) kind = Door;
        // the edge in map metres: from its west / south end along +y (east edge) or +x (north edge)
        var sxm = east ? bx * 3.0 : ax * 3.0;
        var sym = east ? ay * 3.0 : by * 3.0;
        var ux = east ? 0 : 1;
        var uy = east ? 1 : 0;
        switch (kind)
        {
            case Open:
                return;
            case Wall:
                WallPiece(sxm, sym, ux, uy, 0, 3, true, true);
                return;
            case Arch:
            {
                var w = plan.span[s] > 0.05f ? plan.span[s] : ArchDefaultM;
                var c = plan.span[s] > 0.05f ? plan.at[s] : 1.5;
                WallPiece(sxm, sym, ux, uy, 0, c - w * 0.5, true, false);
                WallPiece(sxm, sym, ux, uy, c + w * 0.5, 3, false, true);
                return;
            }
            case Window:
            {
                WallPiece(sxm, sym, ux, uy, 0, 1.5 - WindowM * 0.5, true, false);
                WallPiece(sxm, sym, ux, uy, 1.5 + WindowM * 0.5, 3, false, true);
                // glass in plan: the two wall faces carried across the opening, and the glass on the wall line
                for (var f = -1; f <= 1; f++)
                {
                    var off = f * (WallT * 0.5 - GlassW * 0.5);
                    double ax0, ay0, ax1, ay1;
                    ToSheet(sxm + ux * (1.5 - WindowM * 0.5) + uy * off / mmPerM, sym + uy * (1.5 - WindowM * 0.5) - ux * off / mmPerM, out ax0, out ay0);
                    ToSheet(sxm + ux * (1.5 + WindowM * 0.5) + uy * off / mmPerM, sym + uy * (1.5 + WindowM * 0.5) - ux * off / mmPerM, out ax1, out ay1);
                    StrokeAxis(ax0, ay0, ax1, ay1, GlassW, Ink.Print);
                }
                return;
            }
            case Door:
            {
                WallPiece(sxm, sym, ux, uy, 0, 1.5 - DoorM * 0.5, true, false);
                WallPiece(sxm, sym, ux, uy, 1.5 + DoorM * 0.5, 3, false, true);
                if (exitEdge) { ExitDoor(sxm, sym, ux, uy); return; }
                var bits = plan.door[s];
                var hingeAt = (bits & DoorHingeHigh) != 0 ? 1.5 + DoorM * 0.5 : 1.5 - DoorM * 0.5;
                var otherAt = (bits & DoorHingeHigh) != 0 ? 1.5 - DoorM * 0.5 : 1.5 + DoorM * 0.5;
                // the leaf opens into the high cell (east of an east edge, north of a north edge) or the low one
                var into = (bits & DoorSwingHigh) != 0 ? 1 : -1;
                var nxm = east ? into : 0;
                var nym = east ? 0 : into;
                double hx, hy, lx, ly, ox, oy2;
                ToSheet(sxm + ux * hingeAt, sym + uy * hingeAt, out hx, out hy);
                ToSheet(sxm + ux * hingeAt + nxm * DoorM, sym + uy * hingeAt + nym * DoorM, out lx, out ly);
                ToSheet(sxm + ux * otherAt, sym + uy * otherAt, out ox, out oy2);
                // the level line's key door (KeyDoorOf): the same door in safety red, heavier, glowing, a mark no label covers
                var key = keyDoor && east == keyEast && ax == keyAx && ay == keyAy;
                // planDoor(): the leaf open at 90 degrees (0.5 mm) and the quarter arc of its swing (0.3 mm)
                StrokeAxis(hx, hy, lx, ly, key ? KeyLeafW : LeafW, key ? Ink.Red : Ink.Print);
                var a0 = Math.Atan2(ly - hy, lx - hx) * 180.0 / Math.PI;
                var a1 = Math.Atan2(oy2 - hy, ox - hx) * 180.0 / Math.PI;
                var r = DoorM * mmPerM;
                ArcBetween(hx, hy, r, a0, a1, key ? KeyArcW : ArcW, key ? Ink.Red : Ink.Print);
                Occupy(Math.Min(hx, Math.Min(lx, ox)) - 0.3, Math.Min(hy, Math.Min(ly, oy2)) - 0.3, Math.Max(hx, Math.Max(lx, ox)) + 0.3, Math.Max(hy, Math.Max(ly, oy2)) + 0.3, key);
                if (key)
                {
                    KeyDoorGlow(hx, hy, lx, ly, r, a0, a1);
                    // the route's last cell before the door is this edge's east / north cell, or its west / south one
                    var n = plan.routeCount;
                    var fromHigh = plan.routeX[n - 2] != keyAx || plan.routeY[n - 2] != keyAy;
                    keyOpensNear = (into == 1) == fromHigh;
                    keyDoorDrawn = true;
                }
                return;
            }
        }
    }

    // The key door's glow: the phosphor underprint (HaloMm round it, as round the route) under its leaf and under the arc of
    // its swing, a thin band polygon the short way from a0 to a1 as ArcBetween draws it; so in the dark the route's dashes run
    // to a door that glows too.
    void KeyDoorGlow(double hx, double hy, double lx, double ly, double r, double a0, double a1)
    {
        var h = KeyLeafW * 0.5;
        glowRects.Add(new[] { Math.Min(hx, lx) - h, Math.Min(hy, ly) - h, Math.Max(hx, lx) + h, Math.Max(hy, ly) + h });
        var sweep = a1 - a0;
        while (sweep > 180) sweep -= 360;
        while (sweep < -180) sweep += 360;
        const int steps = 12;
        var outer = r + KeyArcW * 0.5;
        var inner = Math.Max(0.0, r - KeyArcW * 0.5);
        var pts = new double[(steps + 1) * 4];
        for (var i = 0; i <= steps; i++)
        {
            var a = (a0 + sweep * i / steps) * Math.PI / 180.0;
            pts[i * 2] = hx + outer * Math.Cos(a);
            pts[i * 2 + 1] = hy + outer * Math.Sin(a);
            var back = (steps + 1) * 2 + (steps - i) * 2;
            pts[back] = hx + inner * Math.Cos(a);
            pts[back + 1] = hy + inner * Math.Sin(a);
        }
        glowPolys.Add(pts);
    }

    // A poche piece of wall on an edge from along f to t (m), WallT thick; ends at the cell corners run on half the wall's
    // thickness so walls meeting there close.
    void WallPiece(double sxm, double sym, int ux, int uy, double f, double t, bool capStart, bool capEnd)
    {
        if (t - f < 0.02) return;
        double x0, y0, x1, y1;
        ToSheet(sxm + ux * f, sym + uy * f, out x0, out y0);
        ToSheet(sxm + ux * t, sym + uy * t, out x1, out y1);
        var h = WallT * 0.5;
        var ex0 = capStart ? h : 0.0;
        var ex1 = capEnd ? h : 0.0;
        double ax0, ay0, ax1, ay1;
        if (Math.Abs(x0 - x1) < 1e-6)
        {
            var dirSign = y1 > y0 ? 1.0 : -1.0;
            ax0 = x0 - h; ax1 = x0 + h;
            ay0 = Math.Min(y0 - dirSign * ex0, y1 + dirSign * ex1);
            ay1 = Math.Max(y0 - dirSign * ex0, y1 + dirSign * ex1);
        }
        else
        {
            var dirSign = x1 > x0 ? 1.0 : -1.0;
            ay0 = y0 - h; ay1 = y0 + h;
            ax0 = Math.Min(x0 - dirSign * ex0, x1 + dirSign * ex1);
            ax1 = Math.Max(x0 - dirSign * ex0, x1 + dirSign * ex1);
        }
        FillRect(ax0, ay0, ax1, ay1, Ink.Print);
        Occupy(ax0, ay0, ax1, ay1);
    }

    // ---------------------------------------------------------------- the goal: EXIT stair or SECURITY DESK
    double exitDoorX, exitDoorY, exitNx, exitNy;   // the EXIT door's centre (sheet mm) and the normal into N
    bool exitShown;
    double deskX0, deskY0, deskX1, deskY1;
    bool deskShown;

    void Goal()
    {
        if (plan.goal == GoalExit && (InWindow(plan.exitX, plan.exitY) || InWindow(plan.exitX, plan.exitY - 1)))
        {
            // stairRoom(): the stair glows as one block (the safe area), treads and DN, the door shut, EXIT over it
            var cells = plan.exitStair ? 2 : 1;
            double ax, ay, bx, by;
            ToSheet(plan.exitX * 3.0, plan.exitY * 3.0, out ax, out ay);
            ToSheet(plan.exitX * 3.0 + 3.0, (plan.exitY + cells) * 3.0, out bx, out by);
            double x0 = Math.Min(ax, bx), x1 = Math.Max(ax, bx), y0 = Math.Min(ay, by), y1 = Math.Max(ay, by);
            if (InWindow(plan.exitX, plan.exitY))
            {
                ClipToPlan(ref x0, ref y0, ref x1, ref y1);
                FillRect(x0 + WallT * 0.5, y0 + WallT * 0.5, x1 - WallT * 0.5, y1 - WallT * 0.5, Ink.White);
                glowRects.Add(new[] { x0, y0, x1, y1 });
                Occupy(x0, y0, x1, y1, true);
                StairSymbol(x0, y0, x1, y1);
            }
        }
        if (plan.goal == GoalStation && InWindow(plan.goalX, plan.goalY))
        {
            Atlas.Band pictogram = null;
            double cx, cy;
            ToSheet(plan.goalX * 3.0 + 1.5, plan.goalY * 3.0 + 1.5, out cx, out cy);
            // the SECURITY DESK pictogram (station(), 14 mm), centred on the TV cell
            deskX0 = cx - 7.0; deskY0 = cy - 4.375; deskX1 = cx + 7.0; deskY1 = cy + 4.375;
            foreach (var b in atlas.bands)
                if (b.block == "station_icon") { DrawBandAt(b, b.ink == "white" ? Ink.White : Ink.Print, deskX0, deskY0); pictogram = b; }
            if (pictogram != null) { deskShown = true; Occupy(deskX0, deskY0, deskX1, deskY1, true); }
        }
    }

    // The stair in plan (stairPlan()): frame 0.6, treads 0.35, the run arrow 0.8 with its dot and head, DN beside it; the
    // run goes away from the EXIT door (map north, X1 then X2).
    void StairSymbol(double x0, double y0, double x1, double y1)
    {
        double rnx, rny;
        DirToSheet(0, 1, out rnx, out rny);
        // insets: 2.0 mm at the sides, 2.6 at the door's end, 1.6 at the far end (sheet A's 5 / 7 / 4 at its scale)
        double bx0 = x0 + 2.0, bx1 = x1 - 2.0, by0 = y0 + 2.0, by1 = y1 - 2.0;
        if (rny > 0.5) { by0 = y0 + 2.6; by1 = y1 - 1.6; }
        else if (rny < -0.5) { by0 = y0 + 1.6; by1 = y1 - 2.6; }
        else if (rnx > 0.5) { bx0 = x0 + 2.6; bx1 = x1 - 1.6; }
        else { bx0 = x0 + 1.6; bx1 = x1 - 2.6; }
        StrokeRectOutline(bx0, by0, bx1, by1, 0.6, Ink.Print);
        var vertical = Math.Abs(rny) > 0.5;
        var run = vertical ? by1 - by0 : bx1 - bx0;
        var treads = Math.Max(4, (int)Math.Round(run / 1.9));
        for (var i = 1; i < treads; i++)
        {
            var t = (double)i / treads;
            if (vertical) FillRect(bx0, by0 + run * t - 0.175, bx1, by0 + run * t + 0.175, Ink.Print);
            else FillRect(bx0 + run * t - 0.175, by0, bx0 + run * t + 0.175, by1, Ink.Print);
        }
        // the arrow along the run: from 2.2 after the start to 4.6 before the end, head at 1.2 before the end
        double sx0, sy0, ex, ey;
        // the arrow sits off the middle so DN (stairPlan(): 1.8 mm beside it) stays inside the box
        var dn = Word("DN", "dn");
        var dnW = dn != null ? dn.adv : 4.5;
        var shift = vertical ? Math.Max(0.0, ((bx0 + bx1) * 0.5 + 1.2 + dnW) - (bx1 - 1.4)) : 0.0;
        if (vertical)
        {
            var cx = (bx0 + bx1) * 0.5 - shift;
            sx0 = cx; ex = cx;
            sy0 = rny > 0 ? by0 : by1;
            ey = rny > 0 ? by1 : by0;
        }
        else
        {
            var cy = (by0 + by1) * 0.5 + 1.0;
            sy0 = cy; ey = cy;
            sx0 = rnx > 0 ? bx0 : bx1;
            ex = rnx > 0 ? bx1 : bx0;
        }
        StrokeAxis(sx0 + rnx * 2.2, sy0 + rny * 2.2, ex - rnx * 4.6, ey - rny * 4.6, 0.8, Ink.Print);
        Disc(sx0 + rnx * 2.2, sy0 + rny * 2.2, 0.9, Ink.Print);
        Arrowhead(ex - rnx * 1.2, ey - rny * 1.2, rnx, rny, 3.6, 2.0, Ink.Print, false);
        // DN beside the arrow, 42 % along the run (to the arrow's right when it runs down the sheet, as stairPlan())
        var mx = sx0 + (ex - sx0) * 0.42;
        var my = sy0 + (ey - sy0) * 0.42;
        if (vertical) DrawWords("dn", new[] { "DN" }, 0, mx + 1.2, my + 1.4, 0, Ink.Print);
        else DrawWords("dn", new[] { "DN" }, 0, mx, my - 1.4, 1, Ink.Print);
    }

    // The EXIT door: the opening shut by its leaf (0.9 mm bar), the padlock when the floor's stair is locked; EXIT is placed
    // with the labels.
    void ExitDoor(double sxm, double sym, int ux, int uy)
    {
        double ax, ay, bx, by, cx, cy;
        ToSheet(sxm + ux * (1.5 - DoorM * 0.5), sym + uy * (1.5 - DoorM * 0.5), out ax, out ay);
        ToSheet(sxm + ux * (1.5 + DoorM * 0.5), sym + uy * (1.5 + DoorM * 0.5), out bx, out by);
        ToSheet(sxm + ux * 1.5, sym + uy * 1.5, out cx, out cy);
        if (Math.Abs(ax - bx) < 1e-6) FillRect(ax - 0.45, Math.Min(ay, by), ax + 0.45, Math.Max(ay, by), Ink.Print);
        else FillRect(Math.Min(ax, bx), ay - 0.45, Math.Max(ax, bx), ay + 0.45, Ink.Print);
        exitDoorX = cx;
        exitDoorY = cy;
        DirToSheet(0, -1, out exitNx, out exitNy);
        exitShown = true;
        glowRects.Add(new[] { Math.Min(ax, bx) - 0.45, Math.Min(ay, by) - 0.45, Math.Max(ax, bx) + 0.45, Math.Max(ay, by) + 0.45 });
        if (plan.exitLocked)
            foreach (var b in atlas.bands)
                if (b.block == "padlock") DrawBandAt(b, b.ink == "white" ? Ink.White : Ink.Print, cx, cy);
        Occupy(cx - 3.0, cy - 3.0, cx + 3.0, cy + 3.0, true);
    }

    void ClipToPlan(ref double x0, ref double y0, ref double x1, ref double y1)
    {
        x0 = Math.Max(x0, px0); y0 = Math.Max(y0, py0); x1 = Math.Min(x1, px1); y1 = Math.Min(y1, py1);
    }

    // ---------------------------------------------------------------- the route (v3: 0.9 mm red, dashed 3.5 / 2, head 4.5 x 5.2)
    void Route()
    {
        var n = plan.routeCount;
        if (n < 1) return;
        // the reader's spot: the sheet cell's middle depth, along the wall at the frame
        var pts = new List<double[]>();
        double p0x = plan.sheetX * 3.0 + 1.5 + rx * plan.along;
        double p0y = plan.sheetY * 3.0 + 1.5 + ry * plan.along;
        pts.Add(new[] { p0x, p0y });
        var entryVertical = -1;   // -1: a free point; 1: on an edge crossed while moving along x; 0: along y
        double ex = p0x, ey = p0y;
        var last = 0;
        for (var k = 0; k + 1 < n; k++)
        {
            int ax = plan.routeX[k], ay = plan.routeY[k], bx = plan.routeX[k + 1], by = plan.routeY[k + 1];
            int dx = bx - ax, dy = by - ay;
            if (Math.Abs(dx) + Math.Abs(dy) != 1) { log.Append("route: cells " + k + " and " + (k + 1) + " are not neighbours; cut there\n"); break; }
            if (!InWindow(ax, ay)) break;
            // the crossing on the shared edge: a door's or the open edge's middle, an arch's opening centre
            var dirK = dx == 1 ? 0 : dy == 1 ? 1 : dx == -1 ? 2 : 3;
            var s = CellIndex(ax, ay) * 4 + dirK;
            // an arch whose opening spans the cell's centre line (with 0.25 m to spare) is crossed there, as a door, so the route
            // stays straight; one off to the side is crossed at its own centre (the route jogs through the cell's middle)
            var c = 1.5;
            if (plan.kind[s] == Arch && plan.span[s] > 0.05f && Math.Abs(plan.at[s] - 1.5) > plan.span[s] * 0.5 - 0.25) c = plan.at[s];
            double cxm2, cym2;
            if (dx != 0) { cxm2 = (dx > 0 ? ax + 1 : ax) * 3.0; cym2 = ay * 3.0 + c; }
            else { cxm2 = ax * 3.0 + c; cym2 = (dy > 0 ? ay + 1 : ay) * 3.0; }
            var exitVertical = dx != 0 ? 1 : 0;
            AddOrthogonal(pts, ex, ey, cxm2, cym2, entryVertical, exitVertical, ax, ay);
            ex = cxm2; ey = cym2;
            entryVertical = exitVertical;
            last = k + 1;
        }
        // the end: the key door, the EXIT door, the desk, the match line, or the last cell reached
        var endX = plan.routeX[last];
        var endY = plan.routeY[last];
        double tipBack = 0.8;
        if (keyDoor && last == n - 1)
        {
            // the level line's key door, even on the window's edge: the route ends at the door's middle (its last crossing),
            // short of it as at the EXIT door; when the leaf opens toward the reader, short of the whole swing (the head clear
            // of the leaf), as far as its last leg allows (below)
            routeEnd = 5;
            tipBack = keyDoorDrawn && keyOpensNear ? DoorM * mmPerM + 0.8 : WallT * 0.5 + 1.0;
            log.Append("route: ends at the key door" + (keyOpensNear ? ", its leaf on the reader's side" : "") + "\n");
        }
        else if (!InWindow(endX, endY))
        {
            routeEnd = 3;
        }
        else if (plan.goal == GoalExit && endX == plan.exitX && endY == plan.exitY - 1)
        {
            AddOrthogonal(pts, ex, ey, endX * 3.0 + 1.5, (endY + 1) * 3.0, entryVertical, 0, endX, endY);
            routeEnd = 1;
            tipBack = WallT * 0.5 + 1.0;
        }
        else if (plan.goal == GoalStation && endX == plan.goalX && endY == plan.goalY)
        {
            routeEnd = 2;
        }
        else if (last > 0)
        {
            AddOrthogonal(pts, ex, ey, endX * 3.0 + 1.5, endY * 3.0 + 1.5, entryVertical, -1, endX, endY);
            routeEnd = 4;
        }
        // to sheet mm, collinear points merged
        route.Clear();
        foreach (var p in pts)
        {
            double X, Y;
            ToSheet(p[0], p[1], out X, out Y);
            if (route.Count > 0 && Math.Abs(route[route.Count - 1][0] - X) < 1e-6 && Math.Abs(route[route.Count - 1][1] - Y) < 1e-6) continue;
            route.Add(new[] { X, Y });
        }
        for (var i = route.Count - 2; i >= 1; i--)
        {
            var a = route[i - 1]; var b = route[i]; var cc = route[i + 1];
            if ((Math.Abs(a[0] - b[0]) < 1e-6 && Math.Abs(b[0] - cc[0]) < 1e-6) || (Math.Abs(a[1] - b[1]) < 1e-6 && Math.Abs(b[1] - cc[1]) < 1e-6)) route.RemoveAt(i);
        }
        if (route.Count < 2) return;
        // the far end: past the plan edge to the match line; short of the door or the desk
        var lastP = route[route.Count - 1];
        var prevP = route[route.Count - 2];
        var ldx = Math.Sign(lastP[0] - prevP[0]);
        var ldy = Math.Sign(lastP[1] - prevP[1]);
        // a key door on the reader's own cell (a route of two cells): a way of one step, which the dashes cannot show (stopped
        // short of the door they end inside YOU ARE HERE's ring): a leader through the door instead
        if (routeEnd == 5 && (n <= 2 || KeyDoorOnReaderCell()))
        {
            Leader(ldx, ldy);
            return;
        }
        if (routeEnd == 3)
        {
            lastP[0] += ldx * MatchLineOff;
            lastP[1] += ldy * MatchLineOff;
        }
        else if (routeEnd == 2 && deskShown)
        {
            // stop at the pictogram's edge
            var tx = lastP[0]; var ty = lastP[1];
            if (ldx > 0) tx = deskX0 - 0.8; else if (ldx < 0) tx = deskX1 + 0.8;
            if (ldy > 0) ty = deskY0 - 0.8; else if (ldy < 0) ty = deskY1 + 0.8;
            lastP[0] = ldx != 0 ? tx : lastP[0];
            lastP[1] = ldy != 0 ? ty : lastP[1];
        }
        else
        {
            // the key door's swing may ask more than its last leg holds: keep 0.5 mm of stroke behind the head
            if (routeEnd == 5)
                tipBack = Math.Min(tipBack, Math.Max(WallT * 0.5 + 1.0, Math.Abs(lastP[0] - prevP[0]) + Math.Abs(lastP[1] - prevP[1]) - HeadBack - 0.5));
            lastP[0] -= ldx * tipBack;
            lastP[1] -= ldy * tipBack;
        }
        // the start: out of YOU ARE HERE's ring (sheet A starts the route 5.5 mm from the dot)
        ClipStart(route, yahX, yahY, YahRing + 0.6);
        if (route.Count < 2) return;
        DrawRouteLine(false);
    }

    // The key door is a side of the reader's own cell (the edge north / east of keyAx, keyAy: that cell or the one beyond it).
    bool KeyDoorOnReaderCell()
    {
        int x = plan.sheetX, y = plan.sheetY;
        if (keyAx == x && keyAy == y) return true;
        return keyEast ? keyAx + 1 == x && keyAy == y : keyAx == x && keyAy + 1 == y;
    }

    // The leader (关卡设计 12-11: the key door beside the reader merged into YOU ARE HERE and nothing read as a way): the route's
    // own line, solid, from YOU ARE HERE's ring (joined to its stroke) through the key door's middle, ending just past the door in
    // the route's head, red over the route's phosphor underprint: a way of one step reads "out by this door", lit or dark. The
    // head goes wholly past the door when the leaf opens toward the reader; with the leaf beyond, its tip just passes the wall's
    // far face (LeaderClear, LeaderTip); a head that would leave the plan box (a door on the window's edge) takes the second
    // place; it never starts inside the ring. The route's points run to the door's middle (Route); the line keeps its legs.
    void Leader(int ldx, int ldy)
    {
        var mid = route[route.Count - 1];
        var wholly = keyOpensNear;
        var past = WallT * 0.5 + (wholly ? LeaderClear + HeadLen : LeaderTip);
        double tx = mid[0] + ldx * past, ty = mid[1] + ldy * past;
        if (wholly && (tx < px0 || tx > px1 || ty < py0 || ty > py1))
        {
            wholly = false;
            past = WallT * 0.5 + LeaderTip;
            tx = mid[0] + ldx * past;
            ty = mid[1] + ldy * past;
        }
        // the head's broad end outside the ring (a door the ring reaches): the tip moved on along the last leg
        var ring = YahRing + YahRingW * 0.5;
        var reach = (tx - yahX) * ldx + (ty - yahY) * ldy - HeadLen;
        if (reach < ring)
        {
            tx += ldx * (ring - reach);
            ty += ldy * (ring - reach);
        }
        route[route.Count - 1] = new[] { tx, ty };
        ClipStart(route, yahX, yahY, YahRing);
        log.Append("route: a leader through the key door on the reader's cell, its head " + (wholly ? "wholly past the door" : "just through the door") + "\n");
        if (route.Count < 2) return;
        DrawRouteLine(true);
    }

    // From an entry point to an edge crossing inside one cell, at right angles: a free start or an entry on the other kind of
    // edge turns once; an entry on the same kind of edge (off-centre arches) jogs through the cell's middle.
    void AddOrthogonal(List<double[]> pts, double ex, double ey, double cx, double cy, int entryVertical, int exitVertical, int cellX, int cellY)
    {
        const double eps = 1e-6;
        if (Math.Abs(ex - cx) < eps || Math.Abs(ey - cy) < eps) { pts.Add(new[] { cx, cy }); return; }
        if (exitVertical == -1)
        {
            // to a free point (the cell's middle): along the entry's crossing direction first
            if (entryVertical == 1) pts.Add(new[] { cx, ey }); else pts.Add(new[] { ex, cy });
            pts.Add(new[] { cx, cy });
            return;
        }
        if (entryVertical == -1 || entryVertical != exitVertical)
        {
            if (exitVertical == 1) pts.Add(new[] { ex, cy }); else pts.Add(new[] { cx, ey });
            pts.Add(new[] { cx, cy });
            return;
        }
        if (exitVertical == 1)
        {
            var xm = cellX * 3.0 + 1.5;
            pts.Add(new[] { xm, ey });
            pts.Add(new[] { xm, cy });
        }
        else
        {
            var ym = cellY * 3.0 + 1.5;
            pts.Add(new[] { ex, ym });
            pts.Add(new[] { cx, ym });
        }
        pts.Add(new[] { cx, cy });
    }

    static void ClipStart(List<double[]> pts, double cx, double cy, double r)
    {
        while (pts.Count >= 2)
        {
            var a = pts[0]; var b = pts[1];
            var db = Math.Sqrt((b[0] - cx) * (b[0] - cx) + (b[1] - cy) * (b[1] - cy));
            if (db <= r) { pts.RemoveAt(0); continue; }
            // the point on a-b at distance r from the centre (a inside)
            var da = Math.Sqrt((a[0] - cx) * (a[0] - cx) + (a[1] - cy) * (a[1] - cy));
            if (da >= r) return;
            double lo = 0, hi = 1;
            for (var i = 0; i < 40; i++)
            {
                var m = (lo + hi) * 0.5;
                var x = a[0] + (b[0] - a[0]) * m; var y = a[1] + (b[1] - a[1]) * m;
                if (Math.Sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy)) < r) lo = m; else hi = m;
            }
            pts[0] = new[] { a[0] + (b[0] - a[0]) * hi, a[1] + (b[1] - a[1]) * hi };
            return;
        }
        pts.Clear();
    }

    // The red route as one item (one coverage, no double blending at the corners), the head at its tip: dashed 3.5 / 2, or solid
    // for the leader (Leader). The line and its phosphor halo (HaloMm round the ink) are one mark for the labels, dashes and gaps
    // alike, and so is each leg's reach past its turn (RouteReach), so a label placed after it (EXIT, SECURITY DESK, YOU ARE HERE:
    // PlaceNear, at a mark's weight) steps off the way instead of sitting in its gaps, on its halo or in line with a leg just past
    // its corner; where nothing is in the way, every label keeps the place it had.
    void DrawRouteLine(bool solid)
    {
        var tip = route[route.Count - 1];
        var prev = route[route.Count - 2];
        var tdx = Math.Sign(tip[0] - prev[0]);
        var tdy = Math.Sign(tip[1] - prev[1]);
        // the stroke stops HeadBack before the tip (v3: the line to 3.5 before the door, the head's tip at 2)
        var pts = new List<double[]>(route);
        pts[pts.Count - 1] = new[] { tip[0] - tdx * HeadBack, tip[1] - tdy * HeadBack };
        var acc = new CoverageLayer(this, MinX(pts) - 3, MinY(pts) - 3, MaxX(pts) + 3, MaxY(pts) + 3);
        var phase = 0.0;
        var period = RouteDash + RouteGap;
        var h = RouteW * 0.5;
        var lit = h + HaloMm;
        for (var i = 0; i + 1 < pts.Count; i++)
        {
            var a = pts[i]; var b = pts[i + 1];
            var len = Math.Abs(b[0] - a[0]) + Math.Abs(b[1] - a[1]);
            if (len < 1e-9) continue;
            var ux = Math.Sign(b[0] - a[0]);
            var uy = Math.Sign(b[1] - a[1]);
            Occupy(Math.Min(a[0], b[0]) - lit, Math.Min(a[1], b[1]) - lit, Math.Max(a[0], b[0]) + lit, Math.Max(a[1], b[1]) + lit, true);
            // the leg's reach on past a turn at either end (b before the stroke's last point, a after its first)
            if (i + 2 < pts.Count)
            {
                double ex = b[0] + ux * RouteReach, ey = b[1] + uy * RouteReach;
                Occupy(Math.Min(b[0], ex) - lit, Math.Min(b[1], ey) - lit, Math.Max(b[0], ex) + lit, Math.Max(b[1], ey) + lit, true);
            }
            if (i > 0)
            {
                double ex = a[0] - ux * RouteReach, ey = a[1] - uy * RouteReach;
                Occupy(Math.Min(a[0], ex) - lit, Math.Min(a[1], ey) - lit, Math.Max(a[0], ex) + lit, Math.Max(a[1], ey) + lit, true);
            }
            // the corner at a, when the dash runs through it (a miter join)
            if (i > 0 && (solid || (phase % period) < RouteDash))
            {
                acc.Rect(a[0] - h, a[1] - h, a[0] + h, a[1] + h);
                glowRects.Add(new[] { a[0] - h, a[1] - h, a[0] + h, a[1] + h });
            }
            var t = 0.0;
            while (t < len - 1e-9)
            {
                var inPeriod = solid ? 0.0 : phase % period;
                double step;
                if (inPeriod < RouteDash)
                {
                    step = solid ? len - t : Math.Min(RouteDash - inPeriod, len - t);
                    double qx0 = a[0] + ux * t, qy0 = a[1] + uy * t, qx1 = a[0] + ux * (t + step), qy1 = a[1] + uy * (t + step);
                    double rx0 = Math.Min(qx0, qx1) - (ux == 0 ? h : 0), rx1 = Math.Max(qx0, qx1) + (ux == 0 ? h : 0);
                    double ry0 = Math.Min(qy0, qy1) - (uy == 0 ? h : 0), ry1 = Math.Max(qy0, qy1) + (uy == 0 ? h : 0);
                    acc.Rect(rx0, ry0, rx1, ry1);
                    glowRects.Add(new[] { rx0, ry0, rx1, ry1 });
                }
                else step = Math.Min(period - inPeriod, len - t);
                t += step;
                phase += step;
            }
        }
        acc.Blend(Ink.Red);
        Arrowhead(tip[0], tip[1], tdx, tdy, HeadLen, HeadHalf, Ink.Red, true);
        Occupy(tip[0] - HeadHalf - HeadLen, tip[1] - HeadHalf - HeadLen, tip[0] + HeadHalf + HeadLen, tip[1] + HeadHalf + HeadLen, true);
    }

    static double MinX(List<double[]> p) { var v = double.MaxValue; foreach (var q in p) v = Math.Min(v, q[0]); return v; }
    static double MinY(List<double[]> p) { var v = double.MaxValue; foreach (var q in p) v = Math.Min(v, q[1]); return v; }
    static double MaxX(List<double[]> p) { var v = double.MinValue; foreach (var q in p) v = Math.Max(v, q[0]); return v; }
    static double MaxY(List<double[]> p) { var v = double.MinValue; foreach (var q in p) v = Math.Max(v, q[1]); return v; }

    // YOU ARE HERE (yah()): red dot r 3.4 and its ring r 5.3 x 0.6, glowing.
    void Yah()
    {
        // the wall the sheet hangs on: no label covers it
        double wx0, wy0, wx1, wy1;
        var d = ((plan.wallDir % 4) + 4) % 4;
        var ex = plan.sheetX * 3.0 + (DirX[d] > 0 ? 3.0 : 0.0);
        var ey = plan.sheetY * 3.0 + (DirY[d] > 0 ? 3.0 : 0.0);
        ToSheet(ex, ey, out wx0, out wy0);
        ToSheet(ex + (DirX[d] != 0 ? 0.0 : 3.0), ey + (DirY[d] != 0 ? 0.0 : 3.0), out wx1, out wy1);
        Occupy(Math.Min(wx0, wx1) - 1.0, Math.Min(wy0, wy1) - 1.0, Math.Max(wx0, wx1) + 1.0, Math.Max(wy0, wy1) + 1.0, true);
        Disc(yahX, yahY, YahR, Ink.Red);
        Ring(yahX, yahY, YahRing, YahRingW, Ink.Red);
        glowCircles.Add(new[] { yahX, yahY, YahRing + YahRingW * 0.5 });
        Occupy(yahX - YahRing - 0.4, yahY - YahRing - 0.4, yahX + YahRing + 0.4, yahY + YahRing + 0.4, true);
    }

    // ---------------------------------------------------------------- labels: placed where they cover the least of the plan
    // Each label is tried at every position on a 1 mm grid within 10 mm of its mark (the box never on the mark itself) and goes
    // where covering the plan's walls, doors, symbols and route and standing off its mark cost least together; ties keep A.12's side
    // (YOU ARE HERE right of the dot, sheet A). A 0.35 mm paper halo keeps a grid line under it from reading through. The route
    // (or the leader) is in the grids before the first label: its whole line out to its halo's edge and each leg's reach past its
    // turn, a mark (DrawRouteLine).
    int[] sat, satMark;
    const double LabelHaloMm = 0.35;
    const int LabelCount = 3;

    void Labels()
    {
        BuildSat();
        for (var k = 0; k < LabelCount; k++) Label(k);
    }

    // The goal's word first (it has the least room: 0 EXIT, 1 SECURITY DESK), then YOU ARE HERE (2), which keeps 3 mm off
    // it. WebGL places one a step.
    void Label(int k)
    {
        if (k == 0 && exitShown)
        {
            var e = Word("EXIT", "exit");
            if (e != null) PlaceNear("EXIT", "exit", e, exitDoorX, exitDoorY, DoorM * mmPerM * 0.5 + 0.6, DoorM * mmPerM * 0.5 + 2.0, exitNy < 0 ? -2.4 : 7.4, Ink.Red, true);
        }
        else if (k == 1 && deskShown)
        {
            var e = Word("SECURITY DESK", "desk");
            if (e != null) PlaceNear("SECURITY DESK", "desk", e, (deskX0 + deskX1) * 0.5, (deskY0 + deskY1) * 0.5, 0, -e.adv * 0.5, (deskY1 - deskY0) * 0.5 + 5.0, Ink.Print, false);
        }
        else if (k == 2)
        {
            var yah = Word("YOU ARE HERE", "yah");
            if (yah != null) PlaceNear("YOU ARE HERE", "yah", yah, yahX, yahY, YahRing + 0.8, 7.5, 1.9, Ink.Red, false);
        }
    }

    void BuildSat()
    {
        // WebGL's steps make the two tables themselves, a band of rows a step, into their set's arrays
        if (satBySteps) { satDue = true; return; }
        sat = Sat(occ);
        satMark = Sat(occMark);
    }

    int[] Sat(bool[] grid)
    {
        var t = new int[(occW + 1) * (occH + 1)];
        SatRows(grid, t, 0, occH);
        return t;
    }

    // Rows j0 .. j1 - 1 of the summed-area table (row 0 and column 0 stay 0; each row builds on the one before it).
    void SatRows(bool[] grid, int[] t, int j0, int j1)
    {
        for (var j = j0; j < j1; j++)
        {
            var row = 0;
            for (var i = 0; i < occW; i++)
            {
                row += grid[j * occW + i] ? 1 : 0;
                t[(j + 1) * (occW + 1) + i + 1] = t[j * (occW + 1) + i + 1] + row;
            }
        }
    }

    int SatCount(double x0, double y0, double x1, double y1) => SatCount(sat, x0, y0, x1, y1);

    int SatCount(int[] sat, double x0, double y0, double x1, double y1)
    {
        int a = Math.Max(0, Math.Min(occW, (int)(x0 / OccCell))), b = Math.Max(0, Math.Min(occW, (int)Math.Ceiling(x1 / OccCell)));
        int c = Math.Max(0, Math.Min(occH, (int)(y0 / OccCell))), e = Math.Max(0, Math.Min(occH, (int)Math.Ceiling(y1 / OccCell)));
        if (b <= a || e <= c) return 0;
        var W1 = occW + 1;
        return sat[e * W1 + b] - sat[c * W1 + b] - sat[e * W1 + a] + sat[c * W1 + a];
    }

    // prefX, prefBase: A.12's own place for the word's origin relative to the mark (its first choice when nothing is in the way)
    void PlaceNear(string key, string style, Atlas.Word w, double ax, double ay, double keepOut, double prefX, double prefBase, Ink ink, bool glow)
    {
        double bx0, by0, bx1, by1;
        WordBox(w, 0, 0, out bx0, out by0, out bx1, out by1);
        var bestScore = double.MaxValue;
        double bestX = ax + prefX, bestY = ay + prefBase;
        for (var dy = -16.0; dy <= 18.0; dy += 1.0)
            for (var dx = -w.adv - 20.0; dx <= 20.0; dx += 1.0)
            {
                double x = ax + dx, y = ay + dy;
                double x0 = x + bx0 - 0.4, x1 = x + bx1 + 0.4, y0 = y + by0 - 0.4, y1 = y + by1 + 0.4;
                if (x0 < px0 - 0.5 || x1 > px1 + 0.5 || y0 < py0 - 0.5 || y1 > py1 + 0.5) continue;
                // the box keeps off the mark
                var cx = Math.Max(x0, Math.Min(ax, x1));
                var cy = Math.Max(y0, Math.Min(ay, y1));
                var gap = Math.Sqrt((cx - ax) * (cx - ax) + (cy - ay) * (cy - ay));
                if (gap < keepOut || gap > keepOut + 10.0) continue;
                // a wall crossed (about 36 cells of 0.5 mm) weighs about 3 mm of distance from the mark
                var cover = 2 * SatCount(sat, x0, y0, x1, y1) + 25 * SatCount(satMark, x0, y0, x1, y1);
                var pref = Math.Abs(dx - prefX) + Math.Abs(dy - prefBase);
                var score = cover * 1.0 + (gap - keepOut) * 12.0 + pref * 0.3;
                if (score < bestScore) { bestScore = score; bestX = x; bestY = y; }
            }
        DrawWordHalo(w, bestX, bestY, LabelHaloMm);
        PlaceWord(w, bestX, bestY, ink);
        double ax0, ay0, ax1, ay1;
        WordBox(w, bestX, bestY, out ax0, out ay0, out ax1, out ay1);
        // a placed word keeps the next one 3 mm off, so two labels never read as one
        Occupy(ax0 - 3.0, ay0 - 3.0, ax1 + 3.0, ay1 + 3.0, true);
        BuildSat();
        if (glow) glowRects.Add(new[] { ax0 + 0.3, ay0 + 0.3, ax1 - 0.3, ay1 - 0.3 });
        log.Append("label " + key + ": at " + F(bestX - ax) + ", " + F(bestY - ay) + " mm from its mark (score " + F(bestScore) + ")\n");
    }

    // ---------------------------------------------------------------- the match line (v3: 1.0 mm dash-dot 9 2.5 2 2.5)
    // The label's baseline sits 1.2 mm from the line's centre where its descent faces the line (above a top line, left of a
    // left one) and 1.2 + 3.0 mm where its ascent does (below a bottom line, right of a right one): English's caps (ink ml
    // 3.14 mm over the baseline and 0.14 under, mlv 3.06 / 0.11) keep about 0.56 mm of paper to the line. A language's label
    // head carries its own ink (the layout's inkMm; 平面视觉 12-09, egress_words README section 10.5): CJK, accents and Щ
    // reach further, so the label moves off its line by the ink beyond English's on the side facing the line, and every
    // language keeps English's paper. No inkMm (English), or ink no taller than English's: the label stays where it was.
    const double MlInkOver = 3.14, MlInkUnder = 0.14, MlvInkOver = 3.06, MlvInkUnder = 0.11;
    // An inkMm outside this (mm, either value) is not a label's ink at cap 3.0: logged, and the label placed as English's.
    const double MatchInkMax = 6.0;

    void MatchLine()
    {
        if (matchSide < 0 || routeEnd != 3) return;
        var pat = new[] { 9.0, 2.5, 2.0, 2.5 };
        const string prefix = "MATCH LINE \u2014 SEE SHEET A-";
        var num = Num(matchNo);
        var tip = route.Count > 0 ? route[route.Count - 1] : new[] { pcx, pcy };
        double over, under;
        if (matchSide == 0 || matchSide == 2)
        {
            var y = matchSide == 0 ? py0 - MatchLineOff : py1 + MatchLineOff;
            DashLine(px0 - 3, y, px1 + 3, y, MatchW, pat, Ink.Print);
            // the label beyond the line, at the end away from where the route crosses
            var keys = Composed("ml", prefix, num);
            var w = WordsWidth("ml", keys, 0.3);
            var leftEnd = tip[0] > pcx;
            var x = leftEnd ? px0 : px1 - w;
            InkBeyond("ml", Word(prefix, "ml"), MlInkOver, MlInkUnder, out over, out under);
            var baseY = matchSide == 0 ? y - 1.2 - under : y + 1.2 + 3.0 + over;
            DrawWords("ml", keys, 0.3, x, baseY, 0, Ink.Print);
        }
        else
        {
            var x = matchSide == 3 ? px0 - MatchLineOff : px1 + MatchLineOff;
            DashLine(x, py0 - 3, x, py1 + 3, MatchW, pat, Ink.Print);
            // v3: the label turned -90 degrees, reading upward along the line, at the end away from the route (its ascent
            // to the left: "over" faces a right line, "under" a left one)
            var keys = Composed("mlv", prefix, num);
            var w = WordsWidth("mlv", keys, 0.3);
            var bottomEnd = tip[1] < pcy;
            var startY = bottomEnd ? py1 : py0 + w;
            InkBeyond("mlv", Word(prefix, "mlv"), MlvInkOver, MlvInkUnder, out over, out under);
            var baseX = matchSide == 3 ? x - 1.2 - under : x + 1.2 + 3.0 + over;
            DrawWordsVertical("mlv", keys, 0.3, baseX, startY);
        }
    }

    // The label's ink beyond English's caps, mm over and under its baseline, from its head's inkMm; 0 and 0 where the head has
    // none (English) or no more ink than English's on that side, so the label keeps English's place exactly.
    void InkBeyond(string style, Atlas.Word head, double englishOver, double englishUnder, out double over, out double under)
    {
        over = 0.0;
        under = 0.0;
        if (head == null || head.inkMm == null || head.inkMm.Length != 2) return;
        var a = head.inkMm[0];
        var b = head.inkMm[1];
        if (!(a >= 0.0 && a <= MatchInkMax && b >= 0.0 && b <= MatchInkMax))
        {
            log.Append("match line " + style + ": inkMm " + a.ToString(System.Globalization.CultureInfo.InvariantCulture) + ", "
                       + b.ToString(System.Globalization.CultureInfo.InvariantCulture) + " is not a label's ink; placed as English's\n");
            return;
        }
        over = Math.Max(0.0, a - englishOver);
        under = Math.Max(0.0, b - englishUnder);
        if (over > 0.0 || under > 0.0)
            log.Append("match line " + style + ": ink " + a.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture) + " over, "
                       + b.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture) + " under its baseline: off its line by "
                       + (matchSide == 0 || matchSide == 3 ? under : over).ToString("0.00", System.Globalization.CultureInfo.InvariantCulture) + " mm more than English's\n");
    }

    // ---------------------------------------------------------------- the phosphor underprint and the glow mask
    // The glowing marks all lie in the plan's band (and the EXIT word beside it): the band and the mask are worked there.
    const double GlowX0 = 16.0, GlowY0 = 41.0, GlowX1 = 296.0, GlowY1 = 211.0;

    void Underprint(byte[] glow, int gw, int gh)
    {
        int ri0, rj0, ri1, rj1;
        TexelSpan(GlowX0, GlowY0, GlowX1, GlowY1, out ri0, out rj0, out ri1, out rj1);
        // the half-size mask works on whole 2 x 2 groups
        ri0 &= ~1; rj0 &= ~1; ri1 = Math.Min(W, (ri1 + 1) & ~1); rj1 = Math.Min(H, (rj1 + 1) & ~1);
        var rw = ri1 - ri0;
        var rh = rj1 - rj0;
        if (rw <= 0 || rh <= 0) return;
        // band coverage from the glowing marks (rects, circles, polygons), 1.5 mm out, a texel's edge of softness
        var band = Scratch(bandScratch, rw * rh);
        var foot = 0.5 * (1.0 / sx + 1.0 / sy);
        foreach (var r in glowRects)
        {
            var q = r;
            BandShape(band, ri0, rj0, rw, rh, q[0] - HaloMm, q[1] - HaloMm, q[2] + HaloMm, q[3] + HaloMm, (X, Y) => RectSdf(X, Y, q[0], q[1], q[2], q[3]), foot);
        }
        foreach (var c in glowCircles)
        {
            var q = c;
            BandShape(band, ri0, rj0, rw, rh, q[0] - q[2] - HaloMm, q[1] - q[2] - HaloMm, q[0] + q[2] + HaloMm, q[1] + q[2] + HaloMm, (X, Y) => Math.Sqrt((X - q[0]) * (X - q[0]) + (Y - q[1]) * (Y - q[1])) - q[2], foot);
        }
        foreach (var p in glowPolys)
        {
            double x0 = double.MaxValue, y0 = double.MaxValue, x1 = double.MinValue, y1 = double.MinValue;
            for (var i = 0; i < p.Length; i += 2) { x0 = Math.Min(x0, p[i]); x1 = Math.Max(x1, p[i]); y0 = Math.Min(y0, p[i + 1]); y1 = Math.Max(y1, p[i + 1]); }
            var poly = p;
            BandShape(band, ri0, rj0, rw, rh, x0 - HaloMm, y0 - HaloMm, x1 + HaloMm, y1 + HaloMm, (X, Y) => PolySdf(poly, X, Y), foot);
        }
        // the lit sheet with the underprint multiplied under every ink, and how much phosphor stays visible (render())
        double kR = PhosR / (PaperR / 255.0), kG = PhosG / (PaperG / 255.0), kB = PhosB / (PaperB / 255.0);
        var lp = Lum(PhosR, PhosG, PhosB);
        var vis = Scratch(visScratch, rw * rh);
        for (var j = 0; j < rh; j++)
            for (var i = 0; i < rw; i++)
            {
                var bv = band[j * rw + i];
                if (bv == 0) continue;
                var a = bv / 255.0;
                var o = ((rj0 + j) * W + ri0 + i) * 4;
                var r = px[o] / 255.0 * (1 - a + a * kR);
                var g = px[o + 1] / 255.0 * (1 - a + a * kG);
                var b = px[o + 2] / 255.0 * (1 - a + a * kB);
                px[o] = (byte)Math.Round(r * 255);
                px[o + 1] = (byte)Math.Round(g * 255);
                px[o + 2] = (byte)Math.Round(b * 255);
                vis[j * rw + i] = (byte)Math.Round(a * Clamp01((Lum(r, g, b) / lp - 0.25) / 0.6) * 255);
            }
        // the mask at half size (level 0 of the glow): the 2 x 2 mean, grey RGBA; zero elsewhere (opaque black)
        for (var k = 0; k < gw * gh; k++) glow[k * 4 + 3] = 255;
        for (var j = 0; j < rh; j += 2)
            for (var i = 0; i < rw; i += 2)
            {
                var v = (vis[j * rw + i] + vis[j * rw + i + 1] + vis[(j + 1) * rw + i] + vis[(j + 1) * rw + i + 1] + 2) >> 2;
                if (v == 0) continue;
                var gx = (ri0 + i) / 2;
                var gy = (rj0 + j) / 2;
                if (gx >= gw || gy >= gh) continue;
                var o = (gy * gw + gx) * 4;
                glow[o] = (byte)v; glow[o + 1] = (byte)v; glow[o + 2] = (byte)v;
            }
    }

    static double Lum(double r, double g, double b) => 0.2126 * r + 0.7152 * g + 0.0722 * b;

    delegate double Sdf(double x, double y);

    void BandShape(byte[] band, int ri0, int rj0, int rw, int rh, double x0, double y0, double x1, double y1, Sdf sdf, double foot)
    {
        int i0, i1, j0, j1;
        TexelSpan(x0, y0, x1, y1, out i0, out j0, out i1, out j1);
        i0 = Math.Max(i0, ri0); j0 = Math.Max(j0, rj0); i1 = Math.Min(i1, ri0 + rw); j1 = Math.Min(j1, rj0 + rh);
        for (var j = j0; j < j1; j++)
        {
            var my = ((j + 0.5) - oy) / sy;
            for (var i = i0; i < i1; i++)
            {
                var mx = (i + 0.5) / sx;
                var d = sdf(mx, my);
                var a = (byte)Math.Round(Clamp01((HaloMm - d) / foot + 0.5) * 255);
                var k = (j - rj0) * rw + (i - ri0);
                if (a > band[k]) band[k] = a;
            }
        }
    }

    static double RectSdf(double x, double y, double x0, double y0, double x1, double y1)
    {
        var dx = Math.Max(x0 - x, x - x1);
        var dy = Math.Max(y0 - y, y - y1);
        var ox = Math.Max(dx, 0);
        var oyy = Math.Max(dy, 0);
        return Math.Sqrt(ox * ox + oyy * oyy) + Math.Min(Math.Max(dx, dy), 0);
    }

    // ---------------------------------------------------------------- the transcript (READ; FrontRoomsInspectCatalog format)
    // DRAFT (the narrative line owns the words: 叙事设计 signs or replaces them, the localization line keeps the nine rows): the
    // way as the reader's first move, then the legs by compass with the rooms crossed (a door or an opening; a leg crossing none
    // is a jog and is left out), at most three, then "as shown". Every line the drawing composes is made of whole clauses with
    // {0} / {1} for its numbers, so each language words a clause in its own order (research/localization/README.md section 10.2
    // row 6 and 10.6 step 1: "whole sentences with {0}, not pieces"): the first move with its side, a leg with its room count
    // and compass word, the joint between clauses, the goal round them, the MATCH LINE line, the title block's line. Each
    // English template is the key of its row and gives exactly the English line the sheet gave before. A composed line is made
    // in the reader's language only when every template it uses has a row there (Plan.say, read on the main thread), else it is
    // made in English whole, never half and half. The fixed lines (YOU ARE HERE, the legend, the alarm block, the key door's
    // line) stay English keys: the TEXT panel translates each where it draws it, as for every placard (FrontRoomsInspectCatalog).
    // Indexed by the turn from the reader's facing: 0 ahead, 1 left, 2 behind, 3 right; the legs by the compass: 0 E, 1 N, 2 W, 3 S.
    public static readonly string[] DraftThroughDoor = { "THROUGH THE DOOR AHEAD", "THROUGH THE DOOR ON YOUR LEFT", "THROUGH THE DOOR BEHIND YOU", "THROUGH THE DOOR ON YOUR RIGHT" };
    public static readonly string[] DraftThroughOpening = { "THROUGH THE OPENING AHEAD", "THROUGH THE OPENING ON YOUR LEFT", "THROUGH THE OPENING BEHIND YOU", "THROUGH THE OPENING ON YOUR RIGHT" };
    public static readonly string[] DraftGo = { "GO AHEAD", "GO LEFT", "TURN AROUND", "GO RIGHT" };
    public static readonly string[] DraftOneRoom = { "THEN 1 ROOM EAST", "THEN 1 ROOM NORTH", "THEN 1 ROOM WEST", "THEN 1 ROOM SOUTH" };
    public static readonly string[] DraftRooms = { "THEN {0} ROOMS EAST", "THEN {0} ROOMS NORTH", "THEN {0} ROOMS WEST", "THEN {0} ROOMS SOUTH" };
    public static string DraftAsShown = "THEN AS SHOWN", DraftJoin = ", ";
    public static string DraftToExit = "EXIT: {0}.", DraftToDesk = "SECURITY DESK: {0}.", DraftToMatch = "THE WAY GOES ON: {0}; SEE SHEET A-{1}.";
    /// <summary>The way to the level line's key door ({0} the clauses), and the PLAN line naming the door (a fixed line).</summary>
    public static string DraftToKeyDoor = "DOOR MARKED IN RED: {0}.", DraftKeyDoor = "DOOR MARKED IN RED (the way goes on through it)";
    public static string DraftMatchLine = "MATCH LINE \u2014 SEE SHEET A-{0}";
    /// <summary>The legend's scale note in the READ text ({0} the inch scale as printed, 1/16" = 1'-0"; the tables' row
    /// "SCALE: {0}", localization 12-09), so the line reads in the language like the MATCH LINE; English is the note as before.</summary>
    public static string DraftScale = "SCALE: {0}";
    /// <summary>The title block's line: LEVEL 0 ({0} the sheet), LEVEL B1 to B9 ({0} the depth, {1} the sheet), LEVEL B10+ ({0} the sheet).</summary>
    public static readonly string[] DraftTitle = { "LEVEL 0 \u00B7 SHEET A-{0} \u00B7 PRINTED 11/89", "LEVEL B{0} \u00B7 SHEET A-{1} \u00B7 PRINTED 11/89", "LEVEL B10+ \u00B7 SHEET A-{0} \u00B7 PRINTED 11/89" };

    /// <summary>Every template the composed lines use, as its row's English key (FrontRoomsEgressSheet.ToPlan looks each up in the
    /// language on screen; the localization line adds the rows). DraftKeyDoor is not one: a fixed line, translated where drawn.</summary>
    public static List<string> Templates()
    {
        var all = new List<string>(32);
        all.AddRange(DraftThroughDoor);
        all.AddRange(DraftThroughOpening);
        all.AddRange(DraftGo);
        all.AddRange(DraftOneRoom);
        all.AddRange(DraftRooms);
        all.Add(DraftAsShown);
        all.Add(DraftJoin);
        all.Add(DraftToExit);
        all.Add(DraftToDesk);
        all.Add(DraftToMatch);
        all.Add(DraftToKeyDoor);
        all.Add(DraftMatchLine);
        all.Add(DraftScale);
        all.AddRange(DraftTitle);
        return all;
    }

    string[] Transcript()
    {
        var lines = new List<string>();
        var level = LevelText();
        lines.Add("EVACUATION PLAN \u00B7 " + level);
        lines.Add("\u0002PLAN");
        lines.Add("YOU ARE HERE");
        var way = WayLine();
        if (way != null) lines.Add(way);
        if (exitShown) lines.Add("\u0001EXIT (over the stair door" + (plan.exitLocked ? ", padlocked)" : ")"));
        if (deskShown) lines.Add("SECURITY DESK");
        if (routeEnd == 5) lines.Add(DraftKeyDoor);
        if (routeEnd == 3) lines.Add(Line(DraftMatchLine, Num(matchNo), null));
        lines.Add("\u0002LEGEND");
        // the legend, items 1 and 3: the Red-approved wording (localization 12-09 11:4x, 教程设计's TR4), rows in all nine tables
        lines.Add("LEGEND: YOU ARE HERE \u00B7 STAIR (EXIT), ONE FLOOR DOWN" + (plan.stationFloor ? " \u00B7 SECURITY DESK (KEY)" : "") + " \u00B7 WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM");
        lines.Add(Line(DraftScale, scaleRatio, null));
        lines.Add("THIS FLOOR MAY DIFFER FROM PLAN");
        lines.Add("\u0002IN CASE OF ALARM");
        lines.Add("IN CASE OF ALARM");
        lines.Add("ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.");
        lines.Add("1 WALK SLOWLY AND QUIETLY. DO NOT RUN.");
        lines.Add("2 CLOSE DOORS BEHIND YOU.");
        lines.Add("3 IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA.");
        lines.Add(plan.stationFloor ? "4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK." : "4 EXIT BY STAIR, ONE FLOOR DOWN.");
        lines.Add("\u0002TITLE BLOCK");
        lines.Add(TitleLine());
        return lines.ToArray();
    }

    // The title block's line: LEVEL n, SHEET A-x, PRINTED 11/89, as one line of the language's when it has the row.
    string TitleLine()
    {
        var sheet = Num(sheetNo);
        if (plan.floor <= 1) return Line(DraftTitle[0], sheet, null);
        var depth = plan.floor - 1;
        return depth >= 10 ? Line(DraftTitle[2], sheet, null) : Line(DraftTitle[1], Num(depth), sheet);
    }

    string WayLine()
    {
        var n = plan.routeCount;
        if (n < 2) return null;
        var d = ((plan.wallDir % 4) + 4) % 4;
        // the legs: runs of steps in one direction, with the rooms they cross and the kind of their first crossing
        var dirs = new List<int>();
        var rooms = new List<int>();
        var firsts = new List<byte>();
        var k = 0;
        while (k + 1 < n)
        {
            var dir = StepDir(k);
            if (dir < 0) break;
            var start = k;
            var count = 0;
            var first = Open;
            while (k + 1 < n && StepDir(k) == dir)
            {
                var kind = StepKind(k);
                if (k == start) first = kind;
                if (kind == Door || kind == Arch) count++;
                k++;
                if (!InWindow(plan.routeX[k], plan.routeY[k])) break;
            }
            dirs.Add(dir);
            rooms.Add(count);
            firsts.Add(first);
            if (k < n && !InWindow(plan.routeX[k], plan.routeY[k])) break;
        }
        if (dirs.Count == 0) return null;
        // the clauses: each a template and its number (none for the first move, a single room and "as shown")
        var clauses = new List<string>();
        var numbers = new List<string>();
        var rel = ((dirs[0] - d) % 4 + 4) % 4;
        var through = firsts[0] == Door || firsts[0] == Arch;
        clauses.Add(firsts[0] == Door ? DraftThroughDoor[rel] : firsts[0] == Arch ? DraftThroughOpening[rel] : DraftGo[rel]);
        numbers.Add(null);
        var lastDir = -1;
        var pending = 0;
        var pendingDir = -1;
        for (var i = 0; i < dirs.Count; i++)
        {
            var r = i == 0 && through ? rooms[i] - 1 : rooms[i];
            if (r <= 0) continue;
            if (dirs[i] == pendingDir) { pending += r; continue; }
            if (pendingDir >= 0) { Leg(clauses, numbers, pending, pendingDir); lastDir = pendingDir; }
            pendingDir = dirs[i];
            pending = r;
        }
        if (pendingDir >= 0 && pendingDir != lastDir) Leg(clauses, numbers, pending, pendingDir);
        if (clauses.Count > 4)
        {
            clauses.RemoveRange(4, clauses.Count - 4);
            numbers.RemoveRange(4, numbers.Count - 4);
            clauses.Add(DraftAsShown);
            numbers.Add(null);
        }
        string goal;
        string sheet = null;
        if (routeEnd == 5) goal = DraftToKeyDoor;
        else if (routeEnd == 3) { goal = DraftToMatch; sheet = Num(matchNo); }
        else if (plan.goal == GoalStation) goal = DraftToDesk;
        else goal = DraftToExit;
        return Way(clauses, numbers, goal, sheet, true) ?? Way(clauses, numbers, goal, sheet, false);
    }

    static void Leg(List<string> clauses, List<string> numbers, int rooms, int dir)
    {
        clauses.Add(rooms == 1 ? DraftOneRoom[dir] : DraftRooms[dir]);
        numbers.Add(rooms == 1 ? null : Num(rooms));
    }

    // The way line from its clauses: in the language on screen (null when any template it uses has no row there), or in English.
    string Way(List<string> clauses, List<string> numbers, string goal, string sheet, bool language)
    {
        // The separator keeps English's ", " where the language's row equals it (de, es, fr, pt-BR, ru, ko: Say() leaves out a row that
        // equals its English, since a missing row reads the same; 叙事设计 12-11), so those languages' way lines are not English whole.
        var join = language ? (Said(DraftJoin) ?? DraftJoin) : DraftJoin;
        var round = language ? Said(goal) : goal;
        if (join == null || round == null) return null;
        var sb = new System.Text.StringBuilder();
        for (var i = 0; i < clauses.Count; i++)
        {
            var clause = language ? Said(clauses[i]) : clauses[i];
            if (clause == null) return null;
            if (i > 0) sb.Append(join);
            sb.Append(Fill(clause, numbers[i], null));
        }
        return Fill(round, sb.ToString(), sheet);
    }

    // One composed line from one template: the language's row when it has one, else the English template.
    string Line(string template, string a, string b) => Fill(Said(template) ?? template, a, b);

    // The row the language on screen has for an English template; null when it has none, and always in English (Plan.say null).
    string Said(string english)
    {
        string row;
        return plan.say != null && plan.say.TryGetValue(english, out row) ? row : null;
    }

    // A template filled: {0} with a, {1} with b, by replacing them (not string.Format), so a row whose braces are not a format
    // string never throws here on the worker.
    static string Fill(string template, string a, string b)
    {
        var s = a != null ? template.Replace("{0}", a) : template;
        return b != null ? s.Replace("{1}", b) : s;
    }

    int StepDir(int k)
    {
        int dx = plan.routeX[k + 1] - plan.routeX[k], dy = plan.routeY[k + 1] - plan.routeY[k];
        if (Math.Abs(dx) + Math.Abs(dy) != 1) return -1;
        return dx == 1 ? 0 : dy == 1 ? 1 : dx == -1 ? 2 : 3;
    }

    byte StepKind(int k)
    {
        var dir = StepDir(k);
        int x = plan.routeX[k], y = plan.routeY[k];
        if (!InWindow(x, y)) return Open;
        return plan.kind[CellIndex(x, y) * 4 + dir];
    }

    // ================================================================ raster primitives (sheet mm in, texels out)
    void TexelSpan(double x0, double y0, double x1, double y1, out int i0, out int j0, out int i1, out int j1)
    {
        i0 = Math.Max(0, (int)Math.Floor(x0 * sx));
        i1 = Math.Min(W, (int)Math.Ceiling(x1 * sx));
        j0 = Math.Max(0, (int)Math.Floor(oy + y0 * sy));
        j1 = Math.Min(H, (int)Math.Ceiling(oy + y1 * sy));
    }

    void InkOf(Ink ink, out int r, out int g, out int b)
    {
        switch (ink)
        {
            case Ink.Red: r = RedR; g = RedG; b = RedB; return;
            case Ink.White: r = PaperR; g = PaperG; b = PaperB; return;
            default: r = PrintR; g = PrintG; b = PrintB; return;
        }
    }

    void BlendAt(int k, int r, int g, int b, double a)
    {
        if (a <= 0) return;
        if (a > 1) a = 1;
        var o = k * 4;
        px[o] = (byte)(px[o] + (r - px[o]) * a + (r >= px[o] ? 0.5 : -0.5));
        px[o + 1] = (byte)(px[o + 1] + (g - px[o + 1]) * a + (g >= px[o + 1] ? 0.5 : -0.5));
        px[o + 2] = (byte)(px[o + 2] + (b - px[o + 2]) * a + (b >= px[o + 2] ? 0.5 : -0.5));
    }

    // An axis-aligned rect, exact area coverage per texel.
    void FillRect(double x0, double y0, double x1, double y1, Ink ink)
    {
        if (x1 <= x0 || y1 <= y0) return;
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        double X0 = x0 * sx, X1 = x1 * sx, Y0 = oy + y0 * sy, Y1 = oy + y1 * sy;
        int i0 = Math.Max(0, (int)Math.Floor(X0)), i1 = Math.Min(W, (int)Math.Ceiling(X1));
        int j0 = Math.Max(0, (int)Math.Floor(Y0)), j1 = Math.Min(H, (int)Math.Ceiling(Y1));
        for (var j = j0; j < j1; j++)
        {
            var cy = Math.Min(j + 1, Y1) - Math.Max(j, Y0);
            if (cy <= 0) continue;
            for (var i = i0; i < i1; i++)
            {
                var cx = Math.Min(i + 1, X1) - Math.Max(i, X0);
                if (cx <= 0) continue;
                BlendAt(j * W + i, r, g, b, cx * cy);
            }
        }
    }

    // A stroked axis-aligned segment with butt ends.
    void StrokeAxis(double x0, double y0, double x1, double y1, double lw, Ink ink)
    {
        var h = lw * 0.5;
        if (Math.Abs(x0 - x1) < 1e-9) FillRect(x0 - h, Math.Min(y0, y1), x0 + h, Math.Max(y0, y1), ink);
        else FillRect(Math.Min(x0, x1), y0 - h, Math.Max(x0, x1), y0 + h, ink);
    }

    // frameRect(): the rect's outline stroked on its edges, mitred corners.
    void StrokeRectOutline(double x0, double y0, double x1, double y1, double lw, Ink ink)
    {
        var h = lw * 0.5;
        FillRect(x0 - h, y0 - h, x1 + h, y0 + h, ink);
        FillRect(x0 - h, y1 - h, x1 + h, y1 + h, ink);
        FillRect(x0 - h, y0 + h, x0 + h, y1 - h, ink);
        FillRect(x1 - h, y0 + h, x1 + h, y1 - h, ink);
    }

    // A dash pattern along an axis-aligned line, from its start (CG's dash phase 0), butt ends.
    void DashLine(double x0, double y0, double x1, double y1, double lw, double[] pattern, Ink ink)
    {
        var len = Math.Abs(x1 - x0) + Math.Abs(y1 - y0);
        var ux = Math.Sign(x1 - x0);
        var uy = Math.Sign(y1 - y0);
        var t = 0.0;
        var k = 0;
        while (t < len)
        {
            var seg = Math.Min(pattern[k % pattern.Length], len - t);
            if (k % 2 == 0) StrokeAxis(x0 + ux * t, y0 + uy * t, x0 + ux * (t + seg), y0 + uy * (t + seg), lw, ink);
            t += pattern[k % pattern.Length];
            k++;
        }
    }

    // The texel's footprint along a unit direction (gx, gy) in mm (a box texel projected), for anti-aliasing an SDF.
    double Footprint(double gx, double gy) => Math.Abs(gx) / sx + Math.Abs(gy) / sy;

    // Coverage of a band of width lw centred at distance t, under a box filter of width L (thin strokes stay thin).
    static double BandCoverage(double t, double lw, double L)
    {
        var lo = Math.Max(t - lw * 0.5, -L * 0.5);
        var hi = Math.Min(t + lw * 0.5, L * 0.5);
        return hi > lo ? (hi - lo) / L : 0.0;
    }

    void Disc(double cx, double cy, double rad, Ink ink)
    {
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        int i0, i1, j0, j1;
        TexelSpan(cx - rad - 1, cy - rad - 1, cx + rad + 1, cy + rad + 1, out i0, out j0, out i1, out j1);
        for (var j = j0; j < j1; j++)
        {
            var my = ((j + 0.5) - oy) / sy;
            for (var i = i0; i < i1; i++)
            {
                var mx = (i + 0.5) / sx;
                double dx = mx - cx, dy = my - cy;
                var dist = Math.Sqrt(dx * dx + dy * dy);
                var L = dist > 1e-9 ? Footprint(dx / dist, dy / dist) : 1.0 / sx;
                BlendAt(j * W + i, r, g, b, Clamp01(0.5 - (dist - rad) / L));
            }
        }
    }

    void Ring(double cx, double cy, double rad, double lw, Ink ink)
    {
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        int i0, i1, j0, j1;
        TexelSpan(cx - rad - lw - 1, cy - rad - lw - 1, cx + rad + lw + 1, cy + rad + lw + 1, out i0, out j0, out i1, out j1);
        for (var j = j0; j < j1; j++)
        {
            var my = ((j + 0.5) - oy) / sy;
            for (var i = i0; i < i1; i++)
            {
                var mx = (i + 0.5) / sx;
                double dx = mx - cx, dy = my - cy;
                var dist = Math.Sqrt(dx * dx + dy * dy);
                var L = dist > 1e-9 ? Footprint(dx / dist, dy / dist) : 1.0 / sx;
                BlendAt(j * W + i, r, g, b, BandCoverage(dist - rad, lw, L));
            }
        }
    }

    // A quarter arc (planDoor()) from angle a0 to a1 (degrees, sheet y down) the short way, butt ends.
    void ArcBetween(double cx, double cy, double rad, double a0, double a1, double lw, Ink ink)
    {
        var sweep = a1 - a0;
        while (sweep > 180) sweep -= 360;
        while (sweep < -180) sweep += 360;
        var start = sweep >= 0 ? a0 : a0 + sweep;
        var span = Math.Abs(sweep);
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        int i0, i1, j0, j1;
        TexelSpan(cx - rad - lw - 1, cy - rad - lw - 1, cx + rad + lw + 1, cy + rad + lw + 1, out i0, out j0, out i1, out j1);
        double s0 = start * Math.PI / 180.0, s1 = (start + span) * Math.PI / 180.0;
        // the end radials' outward normals: before the start (angle s0 - 90 deg) and after the end (s1 + 90 deg)
        double n0x = Math.Cos(s0 - Math.PI / 2), n0y = Math.Sin(s0 - Math.PI / 2), n1x = Math.Cos(s1 + Math.PI / 2), n1y = Math.Sin(s1 + Math.PI / 2);
        for (var j = j0; j < j1; j++)
        {
            var my = ((j + 0.5) - oy) / sy;
            for (var i = i0; i < i1; i++)
            {
                var mx = (i + 0.5) / sx;
                double dx = mx - cx, dy = my - cy;
                var dist = Math.Sqrt(dx * dx + dy * dy);
                if (dist < 1e-9) continue;
                var L = Footprint(dx / dist, dy / dist);
                var a = BandCoverage(dist - rad, lw, L);
                if (a <= 0) continue;
                // butt ends: the half-planes beyond each end radial (only on the arc's side of the centre)
                var c0 = dx * n0x + dy * n0y;
                var c1 = dx * n1x + dy * n1y;
                a *= Clamp01(0.5 - c0 / Footprint(n0x, n0y)) * Clamp01(0.5 - c1 / Footprint(n1x, n1y));
                BlendAt(j * W + i, r, g, b, a);
            }
        }
    }

    // A filled polygon (concave allowed: the north arrow), coverage from the signed distance to its outline.
    void FillPolygon(double[] p, Ink ink)
    {
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        double x0 = double.MaxValue, y0 = double.MaxValue, x1 = double.MinValue, y1 = double.MinValue;
        for (var i = 0; i < p.Length; i += 2) { x0 = Math.Min(x0, p[i]); x1 = Math.Max(x1, p[i]); y0 = Math.Min(y0, p[i + 1]); y1 = Math.Max(y1, p[i + 1]); }
        int i0, i1, j0, j1;
        TexelSpan(x0 - 0.5, y0 - 0.5, x1 + 0.5, y1 + 0.5, out i0, out j0, out i1, out j1);
        for (var j = j0; j < j1; j++)
        {
            var my = ((j + 0.5) - oy) / sy;
            for (var i = i0; i < i1; i++)
            {
                var mx = (i + 0.5) / sx;
                double gx, gy;
                var d = PolySdf(p, mx, my, out gx, out gy);
                BlendAt(j * W + i, r, g, b, Clamp01(0.5 - d / Footprint(gx, gy)));
            }
        }
    }

    static double PolySdf(double[] p, double x, double y)
    {
        double gx, gy;
        return PolySdf(p, x, y, out gx, out gy);
    }

    // Signed distance to a simple polygon (negative inside) and the unit direction to its nearest edge point.
    static double PolySdf(double[] p, double x, double y, out double gx, out double gy)
    {
        var n = p.Length / 2;
        var best = double.MaxValue;
        gx = 1; gy = 0;
        var inside = false;
        for (int i = 0, j = n - 1; i < n; j = i++)
        {
            double ax = p[j * 2], ay = p[j * 2 + 1], bx = p[i * 2], by = p[i * 2 + 1];
            double ex = bx - ax, ey = by - ay, wx = x - ax, wy = y - ay;
            var t = Clamp01((wx * ex + wy * ey) / (ex * ex + ey * ey));
            double qx = wx - ex * t, qy = wy - ey * t;
            var d = qx * qx + qy * qy;
            if (d < best) { best = d; var l = Math.Sqrt(d); if (l > 1e-12) { gx = qx / l; gy = qy / l; } }
            if ((ay > y) != (by > y) && x < ax + (y - ay) * ex / ey) inside = !inside;
        }
        var dist = Math.Sqrt(best);
        return inside ? -dist : dist;
    }

    // A filled arrowhead with its tip at (x, y) along (dx, dy) (route(): len x half), optionally glowing.
    void Arrowhead(double x, double y, double dx, double dy, double len, double half, Ink ink, bool glow)
    {
        var l = Math.Sqrt(dx * dx + dy * dy);
        double ux = dx / l, uy = dy / l;
        var pts = new[] { x, y, x - ux * len - uy * half, y - uy * len + ux * half, x - ux * len + uy * half, y - uy * len - ux * half };
        FillPolygon(pts, ink);
        if (glow) glowPolys.Add(pts);
    }

    // A one-shot coverage buffer (max of its parts) blended once: one item, as CG strokes a dashed path.
    sealed class CoverageLayer
    {
        readonly FrontRoomsEgressSheetDraw d;
        readonly int i0, j0, w, h;
        readonly float[] a;

        public CoverageLayer(FrontRoomsEgressSheetDraw d, double x0, double y0, double x1, double y1)
        {
            this.d = d;
            int i1, j1;
            d.TexelSpan(x0, y0, x1, y1, out i0, out j0, out i1, out j1);
            w = Math.Max(0, i1 - i0);
            h = Math.Max(0, j1 - j0);
            a = Scratch(d.layerScratch, w * h);
        }

        public void Rect(double x0, double y0, double x1, double y1)
        {
            double X0 = x0 * d.sx, X1 = x1 * d.sx, Y0 = d.oy + y0 * d.sy, Y1 = d.oy + y1 * d.sy;
            int ia = Math.Max(i0, (int)Math.Floor(X0)), ib = Math.Min(i0 + w, (int)Math.Ceiling(X1));
            int ja = Math.Max(j0, (int)Math.Floor(Y0)), jb = Math.Min(j0 + h, (int)Math.Ceiling(Y1));
            for (var j = ja; j < jb; j++)
            {
                var cy = Math.Min(j + 1, Y1) - Math.Max(j, Y0);
                if (cy <= 0) continue;
                for (var i = ia; i < ib; i++)
                {
                    var cx = Math.Min(i + 1, X1) - Math.Max(i, X0);
                    if (cx <= 0) continue;
                    var k = (j - j0) * w + (i - i0);
                    var v = (float)(cx * cy);
                    if (v > a[k]) a[k] = v;
                }
            }
        }

        public void Blend(Ink ink)
        {
            int r, g, b;
            d.InkOf(ink, out r, out g, out b);
            for (var j = 0; j < h; j++)
                for (var i = 0; i < w; i++)
                {
                    var v = a[j * w + i];
                    if (v > 0) d.BlendAt((j0 + j) * d.W + i0 + i, r, g, b, v);
                }
        }
    }

    // ---------------------------------------------------------------- words and bands from the atlas
    Atlas.Word Word(string key, string style)
    {
        Atlas.Word w;
        return atlas.words.TryGetValue(key + "|" + style, out w) ? w : null;
    }

    double WordsWidth(string style, string[] keys, double track)
    {
        var sum = 0.0;
        foreach (var k in keys)
        {
            var w = Word(k, style);
            if (w == null) { log.Append("missing word " + k + " (" + style + ")\n"); continue; }
            sum += w.adv + track;
        }
        return Math.Max(0, sum - track);
    }

    // Words set one after another (composed numbers: no kerning between these pieces in Heros, checked by the generator),
    // aligned 0 left, 1 centre, 2 right at (x, baseline).
    void DrawWords(string style, string[] keys, double track, double x, double baseY, int align, Ink ink)
    {
        var total = WordsWidth(style, keys, track);
        var pen = align == 0 ? x : align == 1 ? x - total * 0.5 : x - total;
        foreach (var k in keys)
        {
            var w = Word(k, style);
            if (w == null) continue;
            PlaceWord(w, pen, baseY, ink);
            pen += w.adv + track;
        }
    }

    void DrawNumberWords(string style, string text, double track, double x, double baseY, int align, Ink ink)
    {
        var keys = new string[text.Length];
        for (var i = 0; i < text.Length; i++) keys[i] = text.Substring(i, 1);
        DrawWords(style, keys, track, x, baseY, align, ink);
    }

    // The match line's label turned -90 degrees (reading upward from startY), the pieces stacked upward.
    void DrawWordsVertical(string style, string[] keys, double track, double baseX, double startY)
    {
        var pen = startY;
        foreach (var k in keys)
        {
            var w = Word(k, style);
            if (w == null) continue;
            PlaceWord(w, baseX, pen, Ink.Print);
            pen -= w.adv + track;
        }
    }

    // The word's patch placed with its origin at (x, baseline) mm, on whole tier-0 texels; tiers 1 and 2 box-average it there.
    void PlaceWord(Atlas.Word w, double x, double baseY, Ink ink)
    {
        var tx = (int)Math.Round(x * TexX - w.ox);
        var ty = (int)Math.Round(TopRows + baseY * TexY - w.oy);
        Composite(w.x, w.y, w.w, w.h, tx, ty, ink);
    }

    void WordBox(Atlas.Word w, double x, double baseY, out double x0, out double y0, out double x1, out double y1)
    {
        var tx = Math.Round(x * TexX - w.ox);
        var ty = Math.Round(TopRows + baseY * TexY - w.oy);
        x0 = (tx + 3) / TexX;
        x1 = (tx + w.w - 3) / TexX;
        y0 = (ty + 3 - TopRows) / TexY;
        y1 = (ty + w.h - 3 - TopRows) / TexY;
    }

    void DrawWordHalo(Atlas.Word w, double x, double baseY, double radius)
    {
        var tx = (int)Math.Round(x * TexX - w.ox);
        var ty = (int)Math.Round(TopRows + baseY * TexY - w.oy);
        // the word's coverage spread over a disc of offsets (tier-0 texels), as paper
        var rx0 = (int)Math.Ceiling(radius * TexX);
        var ry0 = (int)Math.Ceiling(radius * TexY);
        var hw = w.w + 2 * rx0;
        var hh = w.h + 2 * ry0;
        var halo = Scratch(haloScratch, hw * hh);
        for (var oy2 = -ry0; oy2 <= ry0; oy2++)
            for (var ox = -rx0; ox <= rx0; ox++)
            {
                var e = (ox / (radius * TexX)) * (ox / (radius * TexX)) + (oy2 / (radius * TexY)) * (oy2 / (radius * TexY));
                if (e > 1.0) continue;
                for (var j = 0; j < w.h; j++)
                {
                    var src = (w.y + j) * atlas.width + w.x;
                    var dst = (j + ry0 + oy2) * hw + rx0 + ox;
                    for (var i = 0; i < w.w; i++)
                    {
                        var v = atlas.cov[src + i];
                        if (v > halo[dst + i]) halo[dst + i] = v;
                    }
                }
            }
        CompositeBuffer(halo, hw, hh, tx - rx0, ty - ry0, Ink.White);
    }

    void DrawBand(Atlas.Band b, Ink ink) => Composite(b.x, b.y, b.w, b.h, b.tx, b.ty, ink);

    // A symbol band drawn at the sheet's (0, 0) by the generator, moved to (x, y) mm.
    void DrawBandAt(Atlas.Band b, Ink ink, double x, double y)
    {
        var tx = b.tx + (int)Math.Round(x * TexX);
        var ty = b.ty + (int)Math.Round(y * TexY);
        Composite(b.x, b.y, b.w, b.h, tx, ty, ink);
    }

    // Atlas coverage (ax, ay, w, h) composited at tier-0 texel (tx, ty): tier 0 texel for texel; tiers 1, 2 box-averaged.
    void Composite(int ax, int ay, int w, int h, int tx, int ty, Ink ink)
    {
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        if (div == 1)
        {
            for (var j = 0; j < h; j++)
            {
                var Y = ty + j;
                if (Y < 0 || Y >= H) continue;
                var src = (ay + j) * atlas.width + ax;
                for (var i = 0; i < w; i++)
                {
                    var X = tx + i;
                    if (X < 0 || X >= W) continue;
                    var v = atlas.cov[src + i];
                    if (v != 0) BlendAt(Y * W + X, r, g, b, v / 255.0);
                }
            }
            return;
        }
        var X0 = FloorDiv(tx, div);
        var X1 = FloorDiv(tx + w - 1, div);
        var Y0 = FloorDiv(ty, div);
        var Y1 = FloorDiv(ty + h - 1, div);
        var n = div * div * 255.0;
        for (var Yt = Y0; Yt <= Y1; Yt++)
        {
            if (Yt < 0 || Yt >= H) continue;
            for (var Xt = X0; Xt <= X1; Xt++)
            {
                if (Xt < 0 || Xt >= W) continue;
                var sum = 0;
                for (var dj = 0; dj < div; dj++)
                {
                    var j = Yt * div + dj - ty;
                    if (j < 0 || j >= h) continue;
                    var src = (ay + j) * atlas.width + ax;
                    for (var di = 0; di < div; di++)
                    {
                        var i = Xt * div + di - tx;
                        if (i < 0 || i >= w) continue;
                        sum += atlas.cov[src + i];
                    }
                }
                if (sum > 0) BlendAt(Yt * W + Xt, r, g, b, sum / n);
            }
        }
    }

    void CompositeBuffer(byte[] buf, int w, int h, int tx, int ty, Ink ink)
    {
        int r, g, b;
        InkOf(ink, out r, out g, out b);
        var X0 = FloorDiv(tx, div);
        var X1 = FloorDiv(tx + w - 1, div);
        var Y0 = FloorDiv(ty, div);
        var Y1 = FloorDiv(ty + h - 1, div);
        var n = div * div * 255.0;
        for (var Yt = Y0; Yt <= Y1; Yt++)
        {
            if (Yt < 0 || Yt >= H) continue;
            for (var Xt = X0; Xt <= X1; Xt++)
            {
                if (Xt < 0 || Xt >= W) continue;
                var sum = 0;
                for (var dj = 0; dj < div; dj++)
                {
                    var j = Yt * div + dj - ty;
                    if (j < 0 || j >= h) continue;
                    for (var di = 0; di < div; di++)
                    {
                        var i = Xt * div + di - tx;
                        if (i < 0 || i >= w) continue;
                        sum += buf[j * w + i];
                    }
                }
                if (sum > 0) BlendAt(Yt * W + Xt, r, g, b, sum / n);
            }
        }
    }

    // The swatch (RGBA, opaque) at its tier-0 texel place, box-averaged in sRGB on tiers 1 and 2.
    void DrawSwatch(Atlas.Band s)
    {
        var X0 = FloorDiv(s.tx, div);
        var X1 = FloorDiv(s.tx + s.w - 1, div);
        var Y0 = FloorDiv(s.ty, div);
        var Y1 = FloorDiv(s.ty + s.h - 1, div);
        for (var Yt = Y0; Yt <= Y1; Yt++)
            for (var Xt = X0; Xt <= X1; Xt++)
            {
                if (Xt < 0 || Xt >= W || Yt < 0 || Yt >= H) continue;
                double sr = 0, sg = 0, sb = 0, sa = 0;
                for (var dj = 0; dj < div; dj++)
                    for (var di = 0; di < div; di++)
                    {
                        int i = Xt * div + di - s.tx, j = Yt * div + dj - s.ty;
                        if (i < 0 || j < 0 || i >= s.w || j >= s.h) continue;
                        var o = ((s.y + j) * atlas.swatchW + s.x + i) * 4;
                        var al = atlas.swatch[o + 3] / 255.0;
                        sr += atlas.swatch[o] * al; sg += atlas.swatch[o + 1] * al; sb += atlas.swatch[o + 2] * al; sa += al;
                    }
                if (sa <= 0) continue;
                var cov = sa / (div * div);
                BlendAt(Yt * W + Xt, (int)Math.Round(sr / sa), (int)Math.Round(sg / sa), (int)Math.Round(sb / sa), cov);
            }
    }

    static int FloorDiv(int a, int b) => a >= 0 ? a / b : -((-a + b - 1) / b);

    /// <summary>Reverse the row order of one image in a buffer (bytes per texel bpp), in place.</summary>
    public static void FlipRows(byte[] a, int offset, int w, int h, int bpp)
    {
        var row = w * bpp;
        var tmp = new byte[row];
        for (int top = 0, bot = h - 1; top < bot; top++, bot--)
        {
            Buffer.BlockCopy(a, offset + top * row, tmp, 0, row);
            Buffer.BlockCopy(a, offset + bot * row, a, offset + top * row, row);
            Buffer.BlockCopy(tmp, 0, a, offset + bot * row, row);
        }
    }

    // FlipRows with a row buffer of the caller's (WebGL's steps: their set's).
    static void FlipRows(byte[] a, int offset, int w, int h, int bpp, byte[] tmp)
    {
        var row = w * bpp;
        for (int top = 0, bot = h - 1; top < bot; top++, bot--)
        {
            Buffer.BlockCopy(a, offset + top * row, tmp, 0, row);
            Buffer.BlockCopy(a, offset + bot * row, a, offset + top * row, row);
            Buffer.BlockCopy(tmp, 0, a, offset + bot * row, row);
        }
    }

    // A scratch array of the steps' (cleared, the first n) when there is one and it is large enough, else a new one.
    static byte[] Scratch(byte[] scratch, int n)
    {
        if (scratch == null || scratch.Length < n) return new byte[n];
        Array.Clear(scratch, 0, n);
        return scratch;
    }

    static float[] Scratch(float[] scratch, int n)
    {
        if (scratch == null || scratch.Length < n) return new float[n];
        Array.Clear(scratch, 0, n);
        return scratch;
    }

    static double Clamp01(double v) => v < 0 ? 0 : v > 1 ? 1 : v;

    // ---------------------------------------------------------------- occupancy (0.5 mm cells) for placing labels
    void Occupy(double x0, double y0, double x1, double y1) => Occupy(x0, y0, x1, y1, false);

    // mark: the route, YOU ARE HERE, the goal's symbol and placed words (a label never sits on them)
    void Occupy(double x0, double y0, double x1, double y1, bool mark)
    {
        int a = Math.Max(0, (int)(x0 / OccCell)), b = Math.Min(occW - 1, (int)(x1 / OccCell));
        int c = Math.Max(0, (int)(y0 / OccCell)), e = Math.Min(occH - 1, (int)(y1 / OccCell));
        var grid = mark ? occMark : occ;
        for (var j = c; j <= e; j++)
            for (var i = a; i <= b; i++) grid[j * occW + i] = true;
    }

    double OccupiedIn(double x0, double y0, double x1, double y1)
    {
        int a = Math.Max(0, (int)(x0 / OccCell)), b = Math.Min(occW - 1, (int)(x1 / OccCell));
        int c = Math.Max(0, (int)(y0 / OccCell)), e = Math.Min(occH - 1, (int)(y1 / OccCell));
        var n = 0;
        for (var j = c; j <= e; j++)
            for (var i = a; i <= b; i++) if (occ[j * occW + i]) n++;
        return n;
    }

    // ================================================================ mips (linear light) and BC1
    static float[] srgbToLinear;
    static byte[] linearToSrgb;

    static readonly object lutGate = new object();

    static void Luts()
    {
        lock (lutGate) { if (srgbToLinear == null) MakeLuts(); }
    }

    static void MakeLuts()
    {
        var a = new float[256];
        for (var i = 0; i < 256; i++)
        {
            var c = i / 255.0;
            a[i] = (float)(c <= 0.04045 ? c / 12.92 : Math.Pow((c + 0.055) / 1.055, 2.4));
        }
        var b = new byte[4096];
        for (var i = 0; i < 4096; i++)
        {
            var l = i / 4095.0;
            var s = l <= 0.0031308 ? l * 12.92 : 1.055 * Math.Pow(l, 1 / 2.4) - 0.055;
            b[i] = (byte)Math.Max(0, Math.Min(255, Math.Round(s * 255)));
        }
        linearToSrgb = b;
        srgbToLinear = a;
    }

    /// <summary>Bytes of a full mip chain (bpp bytes per texel) and each level's offset.</summary>
    static int ChainBytes(int w, int h, int bpp, out int[] offsets)
    {
        var list = new List<int>();
        var total = 0;
        while (true)
        {
            list.Add(total);
            total += w * h * bpp;
            if (w == 1 && h == 1) break;
            w = Math.Max(1, w / 2);
            h = Math.Max(1, h / 2);
        }
        offsets = list.ToArray();
        return total;
    }

    // Each level from the one above, a 2 x 2 box in linear light (sRGB in and out), alpha 255.
    static int MipsSrgb(byte[] all, int w, int h, int[] offsets)
    {
        Luts();
        for (var l = 1; l < offsets.Length; l++)
        {
            int nw = Math.Max(1, w / 2), nh = Math.Max(1, h / 2);
            MipRowsSrgb(all, w, h, offsets[l - 1], offsets[l], 0, nh);
            w = nw;
            h = nh;
        }
        return offsets.Length;
    }

    // Rows from .. to - 1 of the level below a w x h level (at so; the new level at dof). WebGL makes a band of rows a step.
    static void MipRowsSrgb(byte[] all, int w, int h, int so, int dof, int from, int to)
    {
        var nw = Math.Max(1, w / 2);
        for (var y = from; y < to; y++)
            for (var x = 0; x < nw; x++)
            {
                int x0 = Math.Min(w - 1, x * 2), x1 = Math.Min(w - 1, x * 2 + 1), y0 = Math.Min(h - 1, y * 2), y1 = Math.Min(h - 1, y * 2 + 1);
                int a = so + (y0 * w + x0) * 4, b = so + (y0 * w + x1) * 4, c = so + (y1 * w + x0) * 4, d = so + (y1 * w + x1) * 4;
                var o = dof + (y * nw + x) * 4;
                for (var k = 0; k < 3; k++)
                {
                    var lin = (srgbToLinear[all[a + k]] + srgbToLinear[all[b + k]] + srgbToLinear[all[c + k]] + srgbToLinear[all[d + k]]) * 0.25f;
                    all[o + k] = linearToSrgb[(int)(lin * 4095f + 0.5f)];
                }
                all[o + 3] = 255;
            }
    }

    // The glow's levels: a 2 x 2 box on its linear values.
    static int MipsLinear(byte[] all, int w, int h, int[] offsets)
    {
        for (var l = 1; l < offsets.Length; l++)
        {
            int nw = Math.Max(1, w / 2), nh = Math.Max(1, h / 2);
            int so = offsets[l - 1], dof = offsets[l];
            for (var y = 0; y < nh; y++)
                for (var x = 0; x < nw; x++)
                {
                    int x0 = Math.Min(w - 1, x * 2), x1 = Math.Min(w - 1, x * 2 + 1), y0 = Math.Min(h - 1, y * 2), y1 = Math.Min(h - 1, y * 2 + 1);
                    int a = so + (y0 * w + x0) * 4, b = so + (y0 * w + x1) * 4, c = so + (y1 * w + x0) * 4, d = so + (y1 * w + x1) * 4;
                    var o = dof + (y * nw + x) * 4;
                    var v = (byte)((all[a] + all[b] + all[c] + all[d] + 2) >> 2);
                    all[o] = v; all[o + 1] = v; all[o + 2] = v; all[o + 3] = 255;
                }
            w = nw;
            h = nh;
        }
        return offsets.Length;
    }

    static byte[] EncodeChainBc1(byte[] rgba, int[] rgbaOffsets, int w, int h, out int[] offsets)
    {
        offsets = new int[rgbaOffsets.Length];
        var total = 0;
        int lw = w, lh = h;
        for (var i = 0; i < offsets.Length; i++)
        {
            offsets[i] = total;
            total += Math.Max(1, (lw + 3) / 4) * Math.Max(1, (lh + 3) / 4) * 8;
            lw = Math.Max(1, lw / 2);
            lh = Math.Max(1, lh / 2);
        }
        var all = new byte[total];
        lw = w;
        lh = h;
        for (var i = 0; i < offsets.Length; i++)
        {
            FrontRoomsBc1.EncodeLevel(rgba, rgbaOffsets[i], lw, lh, all, offsets[i]);
            lw = Math.Max(1, lw / 2);
            lh = Math.Max(1, lh / 2);
        }
        return all;
    }

    // ================================================================ WebGL: the same drawing in steps
    // WebGL has no threads, so FrontRoomsEgressSheet runs this drawing from its Update, a few milliseconds of it a frame, where
    // every other platform runs Build on a worker. Steps is Run in pieces: the same parts in the same order on the same arrays
    // (a band of the paper, one part of the plan, a band of rows of the label tables, one label, one part of the legend, the
    // underprint, a band of rows of a mip level), so Built is Build's result byte for byte for the same plan, atlas, tier and
    // bc1 (W/structures_assets/kits/egress_webgl and egress_hang compare them; a part added to Run or DrawPlan goes here in the
    // same place). The arrays it draws into are a set (Buffers, about 10 MB at 1024 x 512): the pool's when it holds one of
    // this tier's (an earlier sheet gave it back with Release after its upload), else made by the first step. Begin makes
    // none, and no step after the first makes one (what is left is the drawing's own small objects, as Run makes them: route
    // points, word keys, glow boxes, the transcript; 15-37 KB a sheet).

    /// <summary>What each kind of step draws (LastStep, StepMs), for tools.</summary>
    public static readonly string[] StepNames =
    {
        "paper", "layout", "sheet", "grid", "edges", "goal", "route", "you are here", "label tables", "label", "match line",
        "legend", "notes", "alarm field", "alarm words", "underprint", "flip", "mips print", "mips glow", "bc1", "transcript",
        "arrays",
    };

    const int SPaper = 0, SLayout = 1, SSheet = 2, SGrid = 3, SEdges = 4, SGoal = 5, SRoute = 6, SYah = 7, STables = 8, SLabel = 9,
        SMatch = 10, SLegend = 11, SUnderprint = 15, SFlip = 16, SMipsPrint = 17, SMipsGlow = 18, SBc1 = 19, STranscript = 20,
        SArrays = 21;

    // A step's size: texels of paper, texels of a mip level, rows of a label table (865 cells a row), about 0.1 ms each in
    // .NET on a desktop CPU; the longest steps are whole parts (the sheet, a label, the legend, the underprint): 0.3-0.7 ms
    // there, 0.8-3.5 ms in the Editor's Mono.
    const int PaperPerStep = 1 << 17, MipPerStep = 1 << 15, TableRowsPerStep = 140;

    IEnumerator<int> steps;
    Result stepResult, built;
    bool satBySteps, satDue;
    int kind;
    float[] layerScratch;
    byte[] haloScratch, bandScratch, visScratch, rowScratch, glowAll;
    int[] stepPrintOffsets, stepGlowOffsets;
    int glowW, glowH;
    long[] kindTicks, kindMax;
    int[] kindCount;
    Buffers set;   // this drawing's arrays until Release (null from Begin to the first step when the pool had none)

    /// <summary>
    /// WebGL: the drawing Build makes, to be run in steps (Step) from the sheet's Update. Takes a set of arrays from the pool
    /// when it holds one of this tier's; else the first step makes them (the print and the glow with their mips, the label
    /// grids and tables, the primitives' scratch). Begin itself makes no large array. Release gives the set back.
    /// </summary>
    public static FrontRoomsEgressSheetDraw Begin(Plan plan, Atlas atlas, int tier, bool bc1)
    {
        var d = new FrontRoomsEgressSheetDraw(plan, atlas, tier);
        d.Prepare(bc1);
        return d;
    }

    /// <summary>Draw the next piece of the drawing; true once it is complete and Built holds it.</summary>
    public bool Step()
    {
        if (steps == null) return true;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        var more = steps.MoveNext();
        var dt = System.Diagnostics.Stopwatch.GetTimestamp() - t0;
        LastStep = kind;
        StepsRun++;
        kindTicks[kind] += dt;
        kindCount[kind]++;
        if (dt > kindMax[kind]) kindMax[kind] = dt;
        if (!more) steps = null;
        return !more;
    }

    /// <summary>The finished drawing, as Build returns it (null until Step returns true).</summary>
    public Result Built => built;
    /// <summary>The kind of the step just run (StepNames), and the number of steps run.</summary>
    public int LastStep { get; private set; }
    public int StepsRun { get; private set; }

    /// <summary>Tools: milliseconds spent in steps of one kind (StepNames), how many there were and the longest one.</summary>
    public double StepMs(int k, out int count, out double maxMs)
    {
        var f = 1000.0 / System.Diagnostics.Stopwatch.Frequency;
        count = kindCount[k];
        maxMs = kindMax[k] * f;
        return kindTicks[k] * f;
    }

    // The hang's part: sizes, a set from the pool, the steps. The arrays (MakeSet / ClearSet) and the colour tables (Luts) are
    // the steps' work.
    void Prepare(bool bc1)
    {
        stepResult = new Result { width = W, height = H, bc1 = bc1 };
        ChainBytes(W, H, 4, out stepPrintOffsets);
        glowW = Math.Max(1, W / 2);
        glowH = Math.Max(1, H / 2);
        ChainBytes(glowW, glowH, 4, out stepGlowOffsets);
        // DrawPlan's grids, and the tables Labels makes for each label (BuildSat): in the set, filled by the steps
        OccupancySize();
        satBySteps = true;
        set = TakeSet(div);
        kindTicks = new long[StepNames.Length];
        kindMax = new long[StepNames.Length];
        kindCount = new int[StepNames.Length];
        steps = Steps(bc1);
    }

    IEnumerator<int> Steps(bool bc1)
    {
        var result = stepResult;
        // the arrays: the pool's set made ready (what a new array holds zero is zero again), else a new set
        kind = SArrays;
        if (set == null) set = MakeSet();
        else ClearSet(set);
        Use(set);
        yield return 0;
        // Run: the paper, every texel of level 0
        for (var from = 0; from < W * H; from += PaperPerStep)
        {
            kind = SPaper;
            var to = Math.Min(W * H, from + PaperPerStep);
            for (var i = from; i < to; i++)
            {
                var o = i * 4;
                px[o] = PaperR; px[o + 1] = PaperG; px[o + 2] = PaperB; px[o + 3] = 255;
            }
            yield return 0;
        }
        kind = SLayout;
        Layout();
        yield return 0;
        kind = SSheet;
        DrawSheet();
        yield return 0;
        // DrawPlan
        kind = SGrid;
        Grid();
        yield return 0;
        kind = SEdges;
        Edges();
        yield return 0;
        kind = SGoal;
        Goal();
        yield return 0;
        kind = SRoute;
        Route();
        yield return 0;
        kind = SYah;
        Yah();
        yield return 0;
        // Labels: its two tables a band of rows a step, then one label a step; a placed label asks for the tables again
        // (PlaceNear's BuildSat), made before the next label (after the last one nothing reads them)
        satDue = true;
        for (var k = 0; k < LabelCount; k++)
        {
            if (satDue)
            {
                satDue = false;
                for (var t = 0; t < 2; t++)
                    for (var j = 0; j < occH; j += TableRowsPerStep)
                    {
                        kind = STables;
                        SatRows(t == 0 ? occ : occMark, t == 0 ? sat : satMark, j, Math.Min(occH, j + TableRowsPerStep));
                        yield return 0;
                    }
            }
            kind = SLabel;
            Label(k);
            yield return 0;
        }
        kind = SMatch;
        MatchLine();
        yield return 0;
        // DrawLegendNotesAlarm, a part a step
        for (var part = 0; part < LegendParts; part++)
        {
            kind = SLegend + part;
            LegendNotesAlarm(part);
            yield return 0;
        }
        // Run: the glow at half the print's size; both to a texture's rows
        kind = SUnderprint;
        Underprint(glowAll, glowW, glowH);
        yield return 0;
        kind = SFlip;
        FlipRows(px, 0, W, H, 4, rowScratch);
        FlipRows(glowAll, 0, glowW, glowH, 4, rowScratch);
        yield return 0;
        // the print's mips a band of rows of a level a step (MipsSrgb), then the glow's (MipsLinear, a sixteenth of the work);
        // the sRGB tables made once in the process, by the first of these steps
        Luts();
        int lw = W, lh = H;
        for (var l = 1; l < stepPrintOffsets.Length; l++)
        {
            int nw = Math.Max(1, lw / 2), nh = Math.Max(1, lh / 2);
            var rows = Math.Max(1, MipPerStep / nw);
            for (var y = 0; y < nh; y += rows)
            {
                kind = SMipsPrint;
                MipRowsSrgb(px, lw, lh, stepPrintOffsets[l - 1], stepPrintOffsets[l], y, Math.Min(nh, y + rows));
                yield return 0;
            }
            lw = nw;
            lh = nh;
        }
        result.mips = stepPrintOffsets.Length;
        kind = SMipsGlow;
        result.glowMips = MipsLinear(glowAll, glowW, glowH, stepGlowOffsets);
        result.glowWidth = glowW;
        result.glowHeight = glowH;
        yield return 0;
        if (bc1)
        {
            // never on WebGL (no BC1 there): one long step, for tools
            kind = SBc1;
            result.print = EncodeChainBc1(px, stepPrintOffsets, W, H, out result.printOffsets);
            result.glow = EncodeChainBc1(glowAll, stepGlowOffsets, glowW, glowH, out result.glowOffsets);
            yield return 0;
        }
        else
        {
            result.print = px;
            result.printOffsets = stepPrintOffsets;
            result.glow = glowAll;
            result.glowOffsets = stepGlowOffsets;
        }
        // the work in the steps (Run times the same parts by the clock)
        kind = STranscript;
        var f = 1000.0 / System.Diagnostics.Stopwatch.Frequency;
        long raster = kindTicks[SArrays];
        for (var s = SPaper; s <= SFlip; s++) raster += kindTicks[s];
        result.msRaster = raster * f;
        result.msMips = (kindTicks[SMipsPrint] + kindTicks[SMipsGlow]) * f;
        result.msEncode = kindTicks[SBc1] * f;
        Describe(result);
        px = null;
        built = result;
    }

    // ================================================================ WebGL: the arrays kept for the next sheet
    /// <summary>
    /// WebGL: how many sets of the drawing's arrays the pool keeps for later sheets (a set is 9.95 MB at 1024 x 512); 0 keeps
    /// none. One serves a lost player's sheets, hung one after another; tools may change it.
    /// </summary>
    public static int PoolSets = 1;

    // One set: every array Steps draws into. A set is with one drawing or in the pool, never both: TakeSet takes it out,
    // Release gives it back once, GiveBack never holds one twice.
    sealed class Buffers
    {
        public int div;
        public byte[] px, glow, band, vis, halo, row;
        public bool[] occ, occMark;
        public int[] sat, satMark;
        public float[] layer;
    }

    static readonly object poolGate = new object();
    static readonly List<Buffers> pool = new List<Buffers>();

    /// <summary>Tools: the sets in the pool now.</summary>
    public static int PooledSets
    {
        get { lock (poolGate) return pool.Count; }
    }

    /// <summary>Empty the pool (a new play session; tools).</summary>
    public static void ClearPool()
    {
        lock (poolGate) pool.Clear();
    }

    /// <summary>
    /// WebGL: give this drawing's arrays back to the pool for the next sheet: after the upload, or when the sheet goes before
    /// it. Built (its print and glow are those arrays) is not to be read after this; the drawing stops; a second call does
    /// nothing.
    /// </summary>
    public void Release()
    {
        var s = set;
        set = null;
        steps = null;
        built = stepResult = null;
        px = glowAll = bandScratch = visScratch = haloScratch = rowScratch = null;
        layerScratch = null;
        occ = occMark = null;
        sat = satMark = null;
        if (s == null) return;
        lock (poolGate)
        {
            if (pool.Contains(s)) return;
            while (pool.Count > 0 && pool.Count >= PoolSets) pool.RemoveAt(0);
            if (PoolSets > 0) pool.Add(s);
        }
    }

    static Buffers TakeSet(int div)
    {
        lock (poolGate)
        {
            for (var i = pool.Count - 1; i >= 0; i--)
            {
                if (pool[i].div != div) continue;
                var s = pool[i];
                pool.RemoveAt(i);
                return s;
            }
        }
        return null;
    }

    // A new set at this tier (the first step's work when the pool had none), sized as Steps uses it. The scratch is what the
    // primitives would make (Scratch: a larger need makes its own, so this sizing is never wrong, only short): the route's
    // coverage (the route keeps to the plan box, in the band, and its layer 6 mm round it: 10 here), the underprint's band and
    // mask (Underprint's region), a label's halo (the largest word's), a row for the flips.
    Buffers MakeSet()
    {
        var s = new Buffers { div = div };
        int[] offsets;
        s.px = new byte[ChainBytes(W, H, 4, out offsets)];
        s.glow = new byte[ChainBytes(glowW, glowH, 4, out offsets)];
        s.occ = new bool[occW * occH];
        s.occMark = new bool[occW * occH];
        s.sat = new int[(occW + 1) * (occH + 1)];
        s.satMark = new int[(occW + 1) * (occH + 1)];
        int i0, j0, i1, j1;
        TexelSpan(BandLeft - 10.0, BandTop - 10.0, BandRight + 10.0, BandBottom + 10.0, out i0, out j0, out i1, out j1);
        s.layer = new float[Math.Max(0, i1 - i0) * Math.Max(0, j1 - j0)];
        TexelSpan(GlowX0, GlowY0, GlowX1, GlowY1, out i0, out j0, out i1, out j1);
        i0 &= ~1; j0 &= ~1; i1 = Math.Min(W, (i1 + 1) & ~1); j1 = Math.Min(H, (j1 + 1) & ~1);
        s.band = new byte[Math.Max(0, i1 - i0) * Math.Max(0, j1 - j0)];
        s.vis = new byte[s.band.Length];
        s.halo = new byte[HaloBytes()];
        s.row = new byte[W * 4];
        return s;
    }

    // A set from the pool made ready for this drawing: what a new array holds zero and the drawing reads before writing it is
    // zero again. That is the label grids (Occupy only marks cells), the tables' row 0 and column 0 (SatRows writes every other
    // cell before a label reads them) and the glow's level 0 (Underprint writes its alpha everywhere, its grey only under the
    // marks). The rest is written whole before it is read: the print (the paper, then the mips), the glow's mips, a flip's row,
    // and the scratch, which Scratch clears where it hands it out. The halo grows if this atlas has a larger word.
    void ClearSet(Buffers s)
    {
        Array.Clear(s.occ, 0, s.occ.Length);
        Array.Clear(s.occMark, 0, s.occMark.Length);
        var w1 = occW + 1;
        Array.Clear(s.sat, 0, w1);
        Array.Clear(s.satMark, 0, w1);
        for (var j = 1; j <= occH; j++)
        {
            s.sat[j * w1] = 0;
            s.satMark[j * w1] = 0;
        }
        Array.Clear(s.glow, 0, glowW * glowH * 4);
        var halo = HaloBytes();
        if (s.halo.Length < halo) s.halo = new byte[halo];
    }

    void Use(Buffers s)
    {
        px = s.px;
        glowAll = s.glow;
        occ = s.occ;
        occMark = s.occMark;
        sat = s.sat;
        satMark = s.satMark;
        layerScratch = s.layer;
        bandScratch = s.band;
        visScratch = s.vis;
        haloScratch = s.halo;
        rowScratch = s.row;
    }

    // The largest word's halo patch (DrawWordHalo), bytes.
    int HaloBytes()
    {
        var rx0 = (int)Math.Ceiling(LabelHaloMm * TexX);
        var ry0 = (int)Math.Ceiling(LabelHaloMm * TexY);
        var halo = 0;
        foreach (var w in atlas.words.Values) halo = Math.Max(halo, (w.w + 2 * rx0) * (w.h + 2 * ry0));
        return halo;
    }
}

/// <summary>
/// BC1 (DXT1) for the live sheet: a few flat inks with anti-aliased edges, so most blocks hold one or two colours (exact),
/// the rest lie near one line in colour space. Endpoints by the block's principal axis (power iteration), inset, 5:6:5,
/// one least-squares refinement; flat blocks take the best single-colour pair (the 2/3 palette entry). Four-colour mode
/// only. Encoded in the stored space (sRGB bytes for the print, linear for the glow), as the GPU interpolates them.
/// </summary>
public static class FrontRoomsBc1
{
    static byte[] match5, match6;

    static readonly object gate = new object();

    static void Tables()
    {
        lock (gate) { if (match5 == null) MakeTables(); }
    }

    static void MakeTables()
    {
        var m5 = new byte[256 * 2];
        var m6 = new byte[256 * 2];
        for (var t = 0; t < 256; t++)
        {
            BestPair(t, 31, m5, t * 2);
            BestPair(t, 63, m6, t * 2);
        }
        match6 = m6;
        match5 = m5;
    }

    // The (c0, c1) pair whose 2/3 c0 + 1/3 c1 lands nearest t (single-colour blocks, stb_dxt's tables).
    static void BestPair(int t, int max, byte[] table, int at)
    {
        var best = int.MaxValue;
        for (var a = 0; a <= max; a++)
            for (var b = 0; b <= max; b++)
            {
                var ea = Expand(a, max);
                var eb = Expand(b, max);
                var v = (2 * ea + eb) / 3;
                var err = Math.Abs(v - t) * 100 + Math.Abs(a - b);
                if (err < best) { best = err; table[at] = (byte)a; table[at + 1] = (byte)b; }
            }
    }

    static int Expand(int v, int max) => max == 31 ? (v << 3) | (v >> 2) : (v << 2) | (v >> 4);

    public static void EncodeLevel(byte[] rgba, int src, int w, int h, byte[] dst, int offset)
    {
        Tables();
        var bw = Math.Max(1, (w + 3) / 4);
        var bh = Math.Max(1, (h + 3) / 4);
        var block = new int[48];
        for (var by = 0; by < bh; by++)
            for (var bx = 0; bx < bw; bx++)
            {
                for (var j = 0; j < 4; j++)
                    for (var i = 0; i < 4; i++)
                    {
                        var x = Math.Min(w - 1, bx * 4 + i);
                        var y = Math.Min(h - 1, by * 4 + j);
                        var o = src + (y * w + x) * 4;
                        var k = (j * 4 + i) * 3;
                        block[k] = rgba[o];
                        block[k + 1] = rgba[o + 1];
                        block[k + 2] = rgba[o + 2];
                    }
                EncodeBlock(block, dst, offset + (by * bw + bx) * 8);
            }
    }

    static void EncodeBlock(int[] p, byte[] dst, int at)
    {
        // flat block
        var flat = true;
        for (var i = 3; i < 48 && flat; i += 3)
            if (p[i] != p[0] || p[i + 1] != p[1] || p[i + 2] != p[2]) flat = false;
        if (flat)
        {
            int r0 = match5[p[0] * 2], r1 = match5[p[0] * 2 + 1], g0 = match6[p[1] * 2], g1 = match6[p[1] * 2 + 1], b0 = match5[p[2] * 2], b1 = match5[p[2] * 2 + 1];
            var c0 = (r0 << 11) | (g0 << 5) | b0;
            var c1 = (r1 << 11) | (g1 << 5) | b1;
            uint idx;
            if (c0 == c1) idx = 0;
            else if (c0 > c1) idx = 0xAAAAAAAAu;   // index 2 = 2/3 c0 + 1/3 c1
            else { var t = c0; c0 = c1; c1 = t; idx = 0xFFFFFFFFu; }   // index 3 = 1/3 c0 + 2/3 c1
            Write(dst, at, c0, c1, idx);
            return;
        }
        // principal axis by power iteration on the covariance
        double mr = 0, mg = 0, mb = 0;
        for (var i = 0; i < 48; i += 3) { mr += p[i]; mg += p[i + 1]; mb += p[i + 2]; }
        mr /= 16; mg /= 16; mb /= 16;
        double crr = 0, crg = 0, crb = 0, cgg = 0, cgb = 0, cbb = 0;
        for (var i = 0; i < 48; i += 3)
        {
            double r = p[i] - mr, g = p[i + 1] - mg, b = p[i + 2] - mb;
            crr += r * r; crg += r * g; crb += r * b; cgg += g * g; cgb += g * b; cbb += b * b;
        }
        double vr = 1, vg = 1, vb = 1;
        for (var it = 0; it < 8; it++)
        {
            var nr = crr * vr + crg * vg + crb * vb;
            var ng = crg * vr + cgg * vg + cgb * vb;
            var nb = crb * vr + cgb * vg + cbb * vb;
            var l = Math.Max(Math.Abs(nr), Math.Max(Math.Abs(ng), Math.Abs(nb)));
            if (l < 1e-9) break;
            vr = nr / l; vg = ng / l; vb = nb / l;
        }
        double lo = double.MaxValue, hi = double.MinValue;
        for (var i = 0; i < 48; i += 3)
        {
            var t = (p[i] - mr) * vr + (p[i + 1] - mg) * vg + (p[i + 2] - mb) * vb;
            if (t < lo) lo = t;
            if (t > hi) hi = t;
        }
        var vv = vr * vr + vg * vg + vb * vb;
        if (vv < 1e-12) vv = 1;
        double e0r = mr + vr * hi / vv, e0g = mg + vg * hi / vv, e0b = mb + vb * hi / vv;
        double e1r = mr + vr * lo / vv, e1g = mg + vg * lo / vv, e1b = mb + vb * lo / vv;
        int c0q, c1q;
        uint indices;
        Fit(p, e0r, e0g, e0b, e1r, e1g, e1b, out c0q, out c1q, out indices);
        // one least-squares refinement of the endpoints from the indices
        double a2 = 0, b2 = 0, ab = 0, ax0 = 0, ay0 = 0, az0 = 0, bx0 = 0, by0 = 0, bz0 = 0;
        for (var i = 0; i < 16; i++)
        {
            var s = (int)((indices >> (2 * i)) & 3);
            var alpha = s == 0 ? 1.0 : s == 1 ? 0.0 : s == 2 ? 2.0 / 3.0 : 1.0 / 3.0;
            var beta = 1 - alpha;
            a2 += alpha * alpha; b2 += beta * beta; ab += alpha * beta;
            ax0 += alpha * p[i * 3]; ay0 += alpha * p[i * 3 + 1]; az0 += alpha * p[i * 3 + 2];
            bx0 += beta * p[i * 3]; by0 += beta * p[i * 3 + 1]; bz0 += beta * p[i * 3 + 2];
        }
        var den = a2 * b2 - ab * ab;
        if (Math.Abs(den) > 1e-9)
        {
            var f = 1.0 / den;
            double r0 = (ax0 * b2 - bx0 * ab) * f, g0 = (ay0 * b2 - by0 * ab) * f, bl0 = (az0 * b2 - bz0 * ab) * f;
            double r1 = (bx0 * a2 - ax0 * ab) * f, g1 = (by0 * a2 - ay0 * ab) * f, bl1 = (bz0 * a2 - az0 * ab) * f;
            int c0b, c1b;
            uint ib;
            Fit(p, r0, g0, bl0, r1, g1, bl1, out c0b, out c1b, out ib);
            if (Error(p, c0b, c1b, ib) < Error(p, c0q, c1q, indices)) { c0q = c0b; c1q = c1b; indices = ib; }
        }
        Write(dst, at, c0q, c1q, indices);
    }

    static int Q(double v, int max) => Math.Max(0, Math.Min(max, (int)Math.Round(v * max / 255.0)));

    static void Fit(int[] p, double r0, double g0, double b0, double r1, double g1, double b1, out int c0, out int c1, out uint indices)
    {
        c0 = (Q(r0, 31) << 11) | (Q(g0, 63) << 5) | Q(b0, 31);
        c1 = (Q(r1, 31) << 11) | (Q(g1, 63) << 5) | Q(b1, 31);
        if (c0 < c1) { var t = c0; c0 = c1; c1 = t; }
        if (c0 == c1)
        {
            // one colour after quantisation: a neighbour for the four-colour mode
            if (c1 > 0) c1--; else c0++;
        }
        var pal = Palette(c0, c1);
        indices = 0;
        for (var i = 0; i < 16; i++)
        {
            var best = 0;
            var bestE = int.MaxValue;
            for (var k = 0; k < 4; k++)
            {
                int dr = p[i * 3] - pal[k * 3], dg = p[i * 3 + 1] - pal[k * 3 + 1], db = p[i * 3 + 2] - pal[k * 3 + 2];
                var e = dr * dr + dg * dg + db * db;
                if (e < bestE) { bestE = e; best = k; }
            }
            indices |= (uint)best << (2 * i);
        }
    }

    static int[] Palette(int c0, int c1)
    {
        var pal = new int[12];
        pal[0] = Expand((c0 >> 11) & 31, 31); pal[1] = Expand((c0 >> 5) & 63, 63); pal[2] = Expand(c0 & 31, 31);
        pal[3] = Expand((c1 >> 11) & 31, 31); pal[4] = Expand((c1 >> 5) & 63, 63); pal[5] = Expand(c1 & 31, 31);
        for (var k = 0; k < 3; k++)
        {
            pal[6 + k] = (2 * pal[k] + pal[3 + k]) / 3;
            pal[9 + k] = (pal[k] + 2 * pal[3 + k]) / 3;
        }
        return pal;
    }

    static long Error(int[] p, int c0, int c1, uint indices)
    {
        var pal = Palette(c0, c1);
        long e = 0;
        for (var i = 0; i < 16; i++)
        {
            var k = (int)((indices >> (2 * i)) & 3);
            int dr = p[i * 3] - pal[k * 3], dg = p[i * 3 + 1] - pal[k * 3 + 1], db = p[i * 3 + 2] - pal[k * 3 + 2];
            e += dr * dr + dg * dg + db * db;
        }
        return e;
    }

    static void Write(byte[] dst, int at, int c0, int c1, uint idx)
    {
        dst[at] = (byte)(c0 & 255); dst[at + 1] = (byte)(c0 >> 8);
        dst[at + 2] = (byte)(c1 & 255); dst[at + 3] = (byte)(c1 >> 8);
        dst[at + 4] = (byte)(idx & 255); dst[at + 5] = (byte)((idx >> 8) & 255); dst[at + 6] = (byte)((idx >> 16) & 255); dst[at + 7] = (byte)(idx >> 24);
    }

    /// <summary>Decode (tools: the harness compares the encoded print with the raster).</summary>
    public static void DecodeLevel(byte[] src, int offset, int w, int h, byte[] rgba)
    {
        var bw = Math.Max(1, (w + 3) / 4);
        var bh = Math.Max(1, (h + 3) / 4);
        for (var by = 0; by < bh; by++)
            for (var bx = 0; bx < bw; bx++)
            {
                var at = offset + (by * bw + bx) * 8;
                var c0 = src[at] | (src[at + 1] << 8);
                var c1 = src[at + 2] | (src[at + 3] << 8);
                var idx = (uint)(src[at + 4] | (src[at + 5] << 8) | (src[at + 6] << 16) | (src[at + 7] << 24));
                var pal = Palette(c0, c1);
                if (c0 <= c1)
                {
                    for (var k = 0; k < 3; k++) { pal[6 + k] = (pal[k] + pal[3 + k]) / 2; pal[9 + k] = 0; }
                }
                for (var j = 0; j < 4; j++)
                    for (var i = 0; i < 4; i++)
                    {
                        var x = bx * 4 + i;
                        var y = by * 4 + j;
                        if (x >= w || y >= h) continue;
                        var k = (int)((idx >> (2 * (j * 4 + i))) & 3);
                        var o = (y * w + x) * 4;
                        rgba[o] = (byte)pal[k * 3]; rgba[o + 1] = (byte)pal[k * 3 + 1]; rgba[o + 2] = (byte)pal[k * 3 + 2]; rgba[o + 3] = 255;
                    }
            }
    }
}
