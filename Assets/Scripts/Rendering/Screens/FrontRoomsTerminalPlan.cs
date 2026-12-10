using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The map's floor plan for one terminal, asked as its FLOOR PLAN page opens or wakes (N5); null = no plan for it now (the
/// page then says so). Set <see cref="FrontRoomsTerminalPlan.Source"/>.
/// </summary>
public delegate FrontRoomsTerminalPlan TerminalPlanSource(FrontRoomsTerminalScreen terminal);

/// <summary>
/// N5, the FLOOR PLAN page of an office terminal (game visual, 2026-12-09). Red, 12-09, chat 墙纸箭头引导机制, verbatim:
/// "目前办公室的引路逻辑只有电脑", then, on 交互设计's two findings, "开始让对应对话推进这两个". QA's second pass of the 12-06
/// playtest found 21 % of a lost player's frames in Office rooms, where neither the Relay's wall arrows nor the lean show; the
/// office computers are the office's guidance. Contract: research/interaction/wayfinding/20_design.md section 11 item 2; the
/// program: research/computer_ui/41_c19_period_interaction.md (C19 lightbar menu, 80 x 25 text mode, the C20 face).
///
/// This is the page's INPUT, the small type the map fills, and the static hook it sets (<see cref="Source"/>). It carries
/// what the lost sheet's builder carries (20_design section 8, FrontRoomsMapWorld.EgressInput, made from the terminal's cell):
/// a window of map cells, which of them are shown (built), each cell's four sides as the map stores them (EdgeKind: walls,
/// doors, arches, windows), the reader (YOU ARE HERE: the cell in front of the monitor, and the way the reader faces it),
/// the calm route by the field's own steps (4-neighbour, the reader's cell first, up to the goal or the first cell outside
/// the window) and the goal (the station's TV before the floor key, else N in front of the EXIT). <see cref="FromEgress"/>
/// takes the lost sheet's own input as it is, so the map's hook can be one line:
///   FrontRoomsTerminalPlan.Source = t => FrontRoomsTerminalPlan.FromEgress(map.EgressInput(readerCell, facing, 0f, way, floor));
/// with readerCell the cell the reader stands in at the monitor and facing the way the reader faces it (0 E, 1 N, 2 W, 3 S:
/// the sheet's wallDir, which is the way its reader faces too). With no hook (Source null) no terminal offers the item: inert.
///
/// The page (FrontRoomsTerminal's PLAN panel draws it with <see cref="DrawPage"/>), drawn ONCE as it opens, a snapshot:
///   - the reader's forward up (ISO 23601's heads-up rule, as the lost sheet: 20_design section 8 item 3 and section 11);
///   - 13 x 8 map cells (39 x 24 m) round the reader, 4 cells ahead and 3 behind, each 5 columns by 2 rows: a square on the
///     4:3 tube (VGA's 9 x 16 cells stretched: 5/80 of the width by 2/33.3 of it), the lattice on columns 7-72 and rows 4-20,
///     so the arrow and the goal's word fit just outside it on every side (row 3, row 21, columns 1-6 and 73-78);
///   - walls in FIELD on the cells' boundaries with C20's own box lines (41 section 6.1: the horizontal, the vertical, the four
///     corners and the two side tees; no up / down tee and no cross, so a tee or a cross drops its left arm: the gap is about
///     3 px across, where dropping an up or down arm would leave 8 px of the line's 16 empty), windows as walls (never a way;
///     RULES 11), a door as a two-column gap in a horizontal wall and a gap in a vertical one, arches and open edges as no line,
///     cells not built left blank ("the area beyond is left blank", as the sheet);
///   - YOU ARE HERE: the full square (CP437 0xFE) in BRIGHT on the reader's cell;
///   - the route: an arrow (CP437 0x18-0x1B) in BRIGHT in every route cell, pointing to the next one;
///   - the goal's word (EXIT, or the station's) in BRIGHT on its cell when it lies on the page; otherwise the route stops at the
///     page's edge with an arrow and the goal's word just outside it ("EXIT" and the right arrow on the right, the left arrow
///     and "EXIT" on the left, up and down likewise), never a MATCH LINE alone (Red's "全部按推荐" to 20_design section 10
///     item 3: the 18:42 sheet ended at one). A route the field could not give (none, or broken off on the page) still gets the
///     arrow and the word at the edge the goal lies toward.
/// Only C20 glyphs (41 section 6.1): printable ASCII, the box lines named above, the arrows and the full square. Nothing blinks,
/// nothing moves on the page; the panel opens with the program's own motion (41 section 4.2a). Plain C#, no allocation per
/// frame; the words are FrontRoomsTerminalContent.PlanPage's (placeholders for 叙事设计, English first while the CJK terminal
/// face is held).
/// </summary>
public sealed class FrontRoomsTerminalPlan
{
    public enum GoalKind : byte { None = 0, Exit = 1, Station = 2 }

    /// <summary>Map directions as the route field numbers them (FrontRoomsWayfinding.DirX / DirY): 0 E, 1 N, 2 W, 3 S.</summary>
    public static readonly int[] DirX = { 1, 0, -1, 0 };
    public static readonly int[] DirY = { 0, 1, 0, -1 };

    /// <summary>
    /// The map's hook (关卡设计 sets it with the run, clears it at the run's end): the plan for a terminal, asked once as its
    /// FLOOR PLAN page opens or wakes. Null: no terminal offers the item (inert). A terminal can also keep it off by itself
    /// (FrontRoomsTerminalScreen.OffersFloorPlan, e.g. the reception's VISITOR REGISTER).
    /// </summary>
    public static TerminalPlanSource Source;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics() => Source = null;

    // ================================================================ the input

    /// <summary>The window: its south-west cell and its size in map cells.</summary>
    public readonly GridCoord min;
    public readonly int width, height;
    /// <summary>width * height, index (x - min.x) + (y - min.y) * width: the cell is drawn (built, or the EXIT's stair).</summary>
    public readonly bool[] shown;
    /// <summary>Four per cell, index cell * 4 + dir (0 E, 1 N, 2 W, 3 S), as the map stores the edge (Wall until set).</summary>
    public readonly EdgeKind[] sides;
    /// <summary>YOU ARE HERE: the cell the reader stands in at the monitor.</summary>
    public GridCoord here;
    /// <summary>The way the reader faces the monitor (0 E, 1 N, 2 W, 3 S): up on the page.</summary>
    public int facing;
    /// <summary>here first, then each next cell of the calm route (4-neighbours), up to the goal or the first cell outside.</summary>
    public GridCoord[] route = new GridCoord[0];
    public int routeCount;
    public GoalKind goal;
    /// <summary>Exit: N, the cell in front of the EXIT; Station: the route's target (the TV's cell). May lie outside the
    /// window.</summary>
    public GridCoord goalCell;

    public FrontRoomsTerminalPlan(GridCoord min, int width, int height)
    {
        this.min = min;
        this.width = Mathf.Max(0, width);
        this.height = Mathf.Max(0, height);
        shown = new bool[this.width * this.height];
        sides = new EdgeKind[this.width * this.height * 4];
        for (var i = 0; i < sides.Length; i++) sides[i] = EdgeKind.Wall;
    }

    public static GridCoord Step(GridCoord c, int dir) => new GridCoord(c.x + DirX[dir & 3], c.y + DirY[dir & 3]);

    /// <summary>The cell's index in the window, or -1 outside it.</summary>
    public int IndexOf(GridCoord c)
    {
        var x = c.x - min.x;
        var y = c.y - min.y;
        return x >= 0 && y >= 0 && x < width && y < height ? x + y * width : -1;
    }

    public bool Shown(GridCoord c)
    {
        var i = IndexOf(c);
        return i >= 0 && shown[i];
    }

    /// <summary>The cell's side as the map gave it (Wall outside the window).</summary>
    public EdgeKind Side(GridCoord c, int dir)
    {
        var i = IndexOf(c);
        return i >= 0 ? sides[i * 4 + (dir & 3)] : EdgeKind.Wall;
    }

    /// <summary>Set one edge from both of its cells (those inside the window).</summary>
    public void SetEdge(GridCoord c, int dir, EdgeKind kind)
    {
        var i = IndexOf(c);
        if (i >= 0) sides[i * 4 + (dir & 3)] = kind;
        var j = IndexOf(Step(c, dir));
        if (j >= 0) sides[j * 4 + ((dir + 2) & 3)] = kind;
    }

    /// <summary>The edge on side dir of a as the page draws it: a shown cell's own side (a's first); false when neither cell
    /// is shown (nothing is drawn there).</summary>
    public bool Edge(GridCoord a, int dir, out EdgeKind kind)
    {
        if (Shown(a)) { kind = Side(a, dir); return true; }
        var b = Step(a, dir);
        if (Shown(b)) { kind = Side(b, dir + 2); return true; }
        kind = EdgeKind.Open;
        return false;
    }

    /// <summary>
    /// The lost sheet's input as the page's (20_design section 11: "the lost sheet's input (section 8, FrontRoomsLostSheet's
    /// builder) from the terminal's cell"): the window, CellShown, every side's kind (door bits and arch spans are the sheet's
    /// and not drawn here), the reader (sheetCell, facing its wallDir), the route as handed and the goal. Null when the input
    /// is unusable (no cells, or fewer than the window holds).
    /// </summary>
    public static FrontRoomsTerminalPlan FromEgress(in FrontRoomsEgressSheet.Input input)
    {
        if (input.cells == null || input.width <= 0 || input.height <= 0) return null;
        if (input.cells.Length < input.width * input.height) return null;
        var p = new FrontRoomsTerminalPlan(input.min, input.width, input.height);
        for (var i = 0; i < input.width * input.height; i++)
        {
            var c = input.cells[i];
            p.shown[i] = (c.flags & FrontRoomsEgressSheet.CellShown) != 0;
            p.sides[i * 4 + 0] = c.east.kind;
            p.sides[i * 4 + 1] = c.north.kind;
            p.sides[i * 4 + 2] = c.west.kind;
            p.sides[i * 4 + 3] = c.south.kind;
        }
        p.here = input.sheetCell;
        p.facing = ((input.wallDir % 4) + 4) % 4;
        var n = input.route != null ? Mathf.Clamp(input.routeCount, 0, input.route.Length) : 0;
        p.route = new GridCoord[n];
        if (n > 0) System.Array.Copy(input.route, p.route, n);
        p.routeCount = n;
        switch (input.goal)
        {
            case FrontRoomsEgressSheet.GoalKind.Exit: p.goal = GoalKind.Exit; break;
            case FrontRoomsEgressSheet.GoalKind.Station: p.goal = GoalKind.Station; break;
            default: p.goal = GoalKind.None; break;
        }
        p.goalCell = input.goalCell;
        return p;
    }

    // ================================================================ the page (80 x 25, drawn by FrontRoomsTerminal's PLAN panel)

    /// <summary>Map cells on the page, across and deep, and the text cells of one map cell (a square on the 4:3 tube).</summary>
    public const int PageCols = 13, PageRows = 8, CellCols = 5, CellRows = 2;
    /// <summary>The lattice's first column and row (its vertices; a cell's inside starts one in): columns 7-72, rows 4-20.</summary>
    public const int PageLeft = (FrontRoomsTerminalGrid.Cols - PageCols * CellCols - 1) / 2, PageTop = 4;
    /// <summary>YOU ARE HERE's page cell: the middle column, four cells ahead of it and three behind.</summary>
    public const int HereCol = PageCols / 2, HereRow = 4;
    /// <summary>The page's own directions: 0 up (the reader's forward), 1 right, 2 down, 3 left.</summary>
    public const int Up = 0, Right = 1, Down = 2, Left = 3;

    const int BoxH = 0xC4, BoxV = 0xB3, BoxDR = 0xDA, BoxDL = 0xBF, BoxUR = 0xC0, BoxUL = 0xD9, BoxUDR = 0xC3, BoxUDL = 0xB4;
    const int MarkHere = 0xFE;
    static readonly int[] ArrowOf = { 0x18, 0x1A, 0x19, 0x1B };   // up, right, down, left (CP437)
    static readonly string[] ArrowText = { "\u2191", "\u2192", "\u2193", "\u2190" };

    /// <summary>What the page shows besides the lines: the transcript and the message line are made from it.</summary>
    public struct PageFacts
    {
        /// <summary>The goal's cell is on the page (its word is drawn there).</summary>
        public bool goalOnPage;
        /// <summary>The page edge where the way to the goal leaves it (Up, Right, Down, Left), -1 when it does not, and the label
        /// drawn just outside it ("EXIT" and the arrow, as on screen).</summary>
        public int edge;
        public string label;
        /// <summary>The route reaches the goal on the page or the page's edge (false: no route, or it broke off on the
        /// page).</summary>
        public bool routed;
    }

    /// <summary>The map direction of a page direction for this reader (up = facing, then clockwise).</summary>
    public int MapDir(int pageDir) => (facing - pageDir) & 3;

    /// <summary>The page direction of a map direction for this reader.</summary>
    public int PageDir(int mapDir) => (facing - mapDir) & 3;

    /// <summary>The map cell on page cell (i across, j down).</summary>
    public GridCoord MapCell(int i, int j)
    {
        var f = facing & 3;
        var r = (f + 3) & 3;
        var right = i - HereCol;
        var ahead = HereRow - j;
        return new GridCoord(here.x + right * DirX[r] + ahead * DirX[f], here.y + right * DirY[r] + ahead * DirY[f]);
    }

    /// <summary>The page cell of a map cell (i across, j down); false when it lies off the page.</summary>
    public bool PageCell(GridCoord c, out int i, out int j)
    {
        var f = facing & 3;
        var r = (f + 3) & 3;
        var dx = c.x - here.x;
        var dy = c.y - here.y;
        i = HereCol + dx * DirX[r] + dy * DirY[r];
        j = HereRow - (dx * DirX[f] + dy * DirY[f]);
        return i >= 0 && i < PageCols && j >= 0 && j < PageRows;
    }

    /// <summary>A cell's inside on the screen: its first column and its row.</summary>
    public static int InsideCol(int i) => PageLeft + i * CellCols + 1;
    public static int InsideRow(int j) => PageTop + j * CellRows + 1;
    /// <summary>The column of a cell's mark (YOU ARE HERE, an arrow): the second of its four.</summary>
    public static int MarkCol(int i) => InsideCol(i) + 1;

    // A boundary's line: 0 none, 1 a wall (or a window), 2 a door (a horizontal one keeps its ends).
    static int LineOf(bool drawn, EdgeKind kind)
    {
        if (!drawn) return 0;
        switch (kind)
        {
            case EdgeKind.Wall:
            case EdgeKind.Window: return 1;
            case EdgeKind.Door: return 2;
            default: return 0;
        }
    }

    // The horizontal boundary above page row bj (bj = PageRows: below the last row), in page column i.
    int HLine(int i, int bj)
    {
        EdgeKind kind;
        var drawn = bj < PageRows ? Edge(MapCell(i, bj), MapDir(Up), out kind) : Edge(MapCell(i, bj - 1), MapDir(Down), out kind);
        return LineOf(drawn, kind);
    }

    // The vertical boundary left of page column bi (bi = PageCols: right of the last column), in page row j.
    int VLine(int bi, int j)
    {
        EdgeKind kind;
        var drawn = bi < PageCols ? Edge(MapCell(bi, j), MapDir(Left), out kind) : Edge(MapCell(bi - 1, j), MapDir(Right), out kind);
        return LineOf(drawn, kind) == 1 ? 1 : 0;   // a door in a vertical wall is its gap (one row a cell)
    }

    /// <summary>C20's glyph for a lattice vertex with these arms; -1 for none. C20 has no up or down tee and no cross
    /// (41 section 6.1), so those drop their left arm (see the class summary).</summary>
    public static int Junction(bool up, bool down, bool left, bool right)
    {
        if (up && down) return right ? BoxUDR : left ? BoxUDL : BoxV;
        if (up) return right ? BoxUR : left ? BoxUL : BoxV;
        if (down) return right ? BoxDR : left ? BoxDL : BoxV;
        return left || right ? BoxH : -1;
    }

    /// <summary>
    /// Draw the page's plan into g (the panel's heading, message and footer are the machine's): the lattice, the route, the goal's
    /// word or the edge label, YOU ARE HERE. legs (when given) gets the route's page directions from here, one per straight
    /// run, up to the goal or the page's edge (the transcript's directions).
    /// </summary>
    public PageFacts DrawPage(FrontRoomsTerminalGrid g, string goalWord, byte lineAttr, byte markAttr, List<int> legs)
    {
        var facts = new PageFacts { edge = -1 };
        legs?.Clear();
        // the lattice: vertices, then the boundaries between them
        for (var bj = 0; bj <= PageRows; bj++)
        for (var bi = 0; bi <= PageCols; bi++)
        {
            var x = PageLeft + bi * CellCols;
            var y = PageTop + bj * CellRows;
            var left = bi > 0 && HLine(bi - 1, bj) != 0;
            var right = bi < PageCols && HLine(bi, bj) != 0;
            var up = bj > 0 && VLine(bi, bj - 1) != 0;
            var down = bj < PageRows && VLine(bi, bj) != 0;
            var v = Junction(up, down, left, right);
            if (v >= 0) g.Set(x, y, v, lineAttr);
            if (bi < PageCols)
            {
                var line = HLine(bi, bj);
                if (line == 1) g.Fill(x + 1, y, CellCols - 1, 1, BoxH, lineAttr);
                else if (line == 2) { g.Set(x + 1, y, BoxH, lineAttr); g.Set(x + CellCols - 1, y, BoxH, lineAttr); }
            }
            if (bj < PageRows && VLine(bi, bj) != 0) g.Set(x, y + 1, BoxV, lineAttr);
        }

        // the route, the goal and the edge
        int gi, gj;
        facts.goalOnPage = goal != GoalKind.None && PageCell(goalCell, out gi, out gj);
        var count = route != null ? Mathf.Clamp(routeCount, 0, route.Length) : 0;
        var leftPage = false;
        var lastDir = -1;
        for (var k = 1; k < count; k++)
        {
            var c = route[k];
            int i, j;
            var dir = StepDir(route[k - 1], c);
            if (dir < 0) break;                               // not a step: the route is not followed past it
            if (!PageCell(c, out i, out j))
            {
                if (facts.goalOnPage) continue;               // the goal is on the page: an excursion off it is not drawn
                int pi, pj;
                if (PageCell(route[k - 1], out pi, out pj)) EdgeLabel(g, dir, pi, pj, goalWord, markAttr, ref facts);
                AddLeg(legs, dir, ref lastDir);
                leftPage = true;
                break;
            }
            if (!leftPage) AddLeg(legs, dir, ref lastDir);
            if (facts.goalOnPage && c == goalCell) { facts.routed = true; break; }
            if (k + 1 < count)
            {
                var next = StepDir(c, route[k + 1]);
                if (next >= 0) g.Set(MarkCol(i), InsideRow(j), ArrowOf[PageDir(next)], markAttr);
            }
        }
        if (facts.edge >= 0) facts.routed = true;
        if (facts.goalOnPage)
        {
            PageCell(goalCell, out gi, out gj);
            var room = CellCols - 1;
            var cells = FrontRoomsTerminalFace.Cells(goalWord);
            var pad = Mathf.Max(0, (room - cells) / 2);
            g.Put(InsideCol(gi) + pad, InsideRow(gj), goalWord, markAttr, room - pad);
        }
        else if (goal != GoalKind.None && facts.edge < 0)
        {
            // no route to the edge (none given, or it broke off on the page): the goal's word at the edge it lies toward
            var f = facing & 3;
            var r = (f + 3) & 3;
            var dx = goalCell.x - here.x;
            var dy = goalCell.y - here.y;
            var right = dx * DirX[r] + dy * DirY[r];
            var ahead = dx * DirX[f] + dy * DirY[f];
            int edge, ei, ej;
            if (Mathf.Abs(ahead) >= Mathf.Abs(right))
            {
                edge = ahead >= 0 ? Up : Down;
                ei = Mathf.Clamp(HereCol + right, 0, PageCols - 1);
                ej = edge == Up ? 0 : PageRows - 1;
            }
            else
            {
                edge = right > 0 ? Right : Left;
                ei = edge == Right ? PageCols - 1 : 0;
                ej = Mathf.Clamp(HereRow - ahead, 0, PageRows - 1);
            }
            EdgeLabel(g, MapDir(edge), ei, ej, goalWord, markAttr, ref facts);
            facts.routed = false;
        }
        if (!(facts.goalOnPage && goalCell == here)) g.Set(MarkCol(HereCol), InsideRow(HereRow), MarkHere, markAttr);
        return facts;
    }

    // The map direction of one step from a to b, or -1 when b is not a's 4-neighbour.
    static int StepDir(GridCoord a, GridCoord b)
    {
        var dx = b.x - a.x;
        var dy = b.y - a.y;
        for (var d = 0; d < 4; d++) if (DirX[d] == dx && DirY[d] == dy) return d;
        return -1;
    }

    void AddLeg(List<int> legs, int mapDir, ref int lastDir)
    {
        var p = PageDir(mapDir);
        if (legs != null && p != lastDir) legs.Add(p);
        lastDir = p;
    }

    /// <summary>
    /// The arrow and the goal's word just outside the page where the way leaves it, from page cell (i, j) in map direction
    /// mapDir: on row 3 or row 21 from the cell's mark column (the up or down arrow, a space, the word; the word goes left of the
    /// arrow near the right edge), right of the lattice (the word, a space, the right arrow) or left of it (the left arrow, a
    /// space, the word) on the cell's row. EXIT and DESK fit the six-column margins; a longer word (AUSGANG, SALIDA) moves over
    /// the outer cell's last columns, never onto its arrow, so nine cells fit on every side; past that it is clipped and counted
    /// (41 AT-C7).
    /// </summary>
    void EdgeLabel(FrontRoomsTerminalGrid g, int mapDir, int i, int j, string word, byte attr, ref PageFacts facts)
    {
        var p = PageDir(mapDir);
        facts.edge = p;
        var cells = FrontRoomsTerminalFace.Cells(word) + 2;
        string label;
        switch (p)
        {
            case Up:
            case Down:
            {
                var row = p == Up ? PageTop - 1 : PageTop + PageRows * CellRows + 1;
                var col = MarkCol(i);
                if (col + cells <= LastCol + 1)
                {
                    label = ArrowText[p] + " " + word;
                    g.Put(col, row, label, attr, LastCol + 1 - col);
                }
                else
                {
                    label = word + " " + ArrowText[p];
                    var start = Mathf.Max(0, col - cells + 1);
                    g.Put(start, row, label, attr, col + 1 - start);
                }
                break;
            }
            case Right:
            {
                label = word + " " + ArrowText[p];
                var start = Mathf.Max(MarkCol(PageCols - 1) + 1, Mathf.Min(PageLeft + PageCols * CellCols + 1, LastCol + 1 - cells));
                g.Put(start, InsideRow(j), label, attr, LastCol + 1 - start);
                break;
            }
            default:
            {
                label = ArrowText[p] + " " + word;
                var start = Mathf.Max(0, PageLeft - cells);
                g.Put(start, InsideRow(j), label, attr, MarkCol(0) - start);
                break;
            }
        }
        facts.label = label;
    }

    /// <summary>The last column a label uses (the title's clock ends there too; column 79 stays clear).</summary>
    const int LastCol = FrontRoomsTerminalGrid.Cols - 2;

#if UNITY_EDITOR
    // ================================================================ a known plan (the clone's look; Editor only)

    /// <summary>
    /// Tools and the clone's look only (the Editor): a known plan round cell (0, 0), the reader facing <paramref name="facing"/>
    /// (0 E, 1 N, 2 W, 3 S). Rooms of 3 x 3 cells (the reader in the middle of one), a door in the middle of most walls between
    /// rooms, a few solid walls, arches and windows, an unbuilt corner south-east (blank; on the page unless the reader faces W),
    /// the calm route by breadth-first steps. The goal (an EXIT) is on the page three cells east and two north
    /// (<paramref name="goalOnPage"/>: the route turns once) or ten cells north, off the page for every facing (the route then
    /// leaves by the top, the right, the bottom or the left edge as the reader faces N, W, S or E). Set it with
    /// FrontRoomsTerminalPlan.Source = t => FrontRoomsTerminalPlan.Sample(f, onPage).
    /// </summary>
    public static FrontRoomsTerminalPlan Sample(int facing, bool goalOnPage)
    {
        const int R = 11;
        var p = new FrontRoomsTerminalPlan(new GridCoord(-R, -R), 2 * R + 1, 2 * R + 1);
        p.here = new GridCoord(0, 0);
        p.facing = ((facing % 4) + 4) % 4;
        for (var y = -R; y <= R; y++)
        for (var x = -R; x <= R; x++)
        {
            var c = new GridCoord(x, y);
            p.shown[p.IndexOf(c)] = !(x >= 4 && y <= -2);        // an unbuilt corner: left blank
        }
        for (var y = -R; y <= R; y++)
        for (var x = -R; x <= R; x++)
        {
            var c = new GridCoord(x, y);
            p.SetEdge(c, 0, SampleEdge(c, new GridCoord(x + 1, y)));
            p.SetEdge(c, 1, SampleEdge(c, new GridCoord(x, y + 1)));
        }
        p.goal = GoalKind.Exit;
        p.goalCell = goalOnPage ? new GridCoord(3, 2) : new GridCoord(0, 10);
        p.route = SampleRoute(p, p.here, p.goalCell);
        p.routeCount = p.route.Length;
        return p;
    }

    static int Floor3(int v) => v >= -1 ? (v + 1) / 3 : -((-(v + 1) + 2) / 3);

    // An edge between two side-by-side cells (a west or south of b): open inside a room, else a wall with a door in its middle
    // cell, except a few by a fixed hash of the two rooms: solid, an arch, or windows beside the door.
    static EdgeKind SampleEdge(GridCoord a, GridCoord b)
    {
        int ax = Floor3(a.x), ay = Floor3(a.y), bx = Floor3(b.x), by = Floor3(b.y);
        if (ax == bx && ay == by) return EdgeKind.Open;
        var along = a.x == b.x ? a.x : a.y;
        var middle = along - 3 * Floor3(along) == 0;
        var key = ((ax * 7 + ay * 13 + bx * 5 + by * 3) % 8 + 8) % 8;
        if (key == 0) return EdgeKind.Wall;
        if (key == 1) return middle ? EdgeKind.Arch : EdgeKind.Wall;
        if (key == 2 && !middle) return EdgeKind.Window;
        return middle ? EdgeKind.Door : EdgeKind.Wall;
    }

    // Breadth-first over the plan's passable edges (open, arch, door) inside the window; here alone when the goal is not reached.
    static GridCoord[] SampleRoute(FrontRoomsTerminalPlan p, GridCoord from, GridCoord to)
    {
        var prev = new int[p.width * p.height];
        for (var i = 0; i < prev.Length; i++) prev[i] = -2;
        var queue = new Queue<GridCoord>();
        prev[p.IndexOf(from)] = -1;
        queue.Enqueue(from);
        while (queue.Count > 0)
        {
            var c = queue.Dequeue();
            if (c == to) break;
            for (var d = 0; d < 4; d++)
            {
                var n = Step(c, d);
                var ni = p.IndexOf(n);
                if (ni < 0 || prev[ni] != -2 || !p.Shown(n)) continue;
                var kind = p.Side(c, d);
                if (kind == EdgeKind.Wall || kind == EdgeKind.Window) continue;
                prev[ni] = p.IndexOf(c);
                queue.Enqueue(n);
            }
        }
        var ti = p.IndexOf(to);
        if (ti < 0 || prev[ti] == -2) return new[] { from };
        var path = new List<GridCoord>();
        for (var i = ti; i >= 0; i = prev[i]) path.Add(new GridCoord(p.min.x + i % p.width, p.min.y + i / p.width));
        path.Reverse();
        return path.ToArray();
    }
#endif
}
