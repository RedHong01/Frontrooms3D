using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The phone's Map on the dot grid (交互设计, 12-04): 平面视觉 · 信息设计's map language (PHONE_SCREEN_SPEC.md section 7)
/// drawn by a line-for-line port of their reference renderer's map_view() and rows_yield() (lcd_render.py: ported from
/// 76a6ae91; the rows and their order as checked against a886b5fb on 12-04; the designed differences in 20_design D22 and
/// D24), the game's floor record in place of the reference's sample Floor. North up; 5, 8 or 12 dots a 3 m cell;
/// walked rooms one dot in nine, the current room lit; walls, doors, glass and arches; the printed route, the trail, the
/// plan's glyphs, the marks, the stamps and the facing arrow, a room's row giving way to what stands on a cell; PlanGarbled's
/// still wrong frame. Only what the record holds is drawn: never the Relay, never a room not read or walked, never a route
/// of the phone's own (player_phone.md section 7, A66).
/// The binding (brief A3): a reference room is a GridCoord (FrontRoomsPhoneCell.room); known = every cell in
/// Floor.Cells; walked = WalkedRooms; the walk the trail follows = the last 9 of Trail; current = CurrentRoom when
/// HasCurrent and ShowCurrent; has_plan = HasPlan; the reference's edge (x, y, side) = Cells[(x, y)].Edge(side), Open
/// meaning no edge. Python's arithmetic where the reference relies on it: math.floor, // (FloorDiv), % (Mod), round() half
/// to even (FrontRoomsPhoneCanvas.PyRound), all in double as numpy's float64.
/// Drawn on change only (decision 4): every buffer here is static and reused, so a draw allocates nothing once they exist.
/// </summary>
internal static class FrontRoomsPhoneMapDots
{
    public struct Input
    {
        public FrontRoomsPhoneFloorRecord Floor;
        /// <summary>The current room lit: only on the floor the player is on.</summary>
        public bool ShowCurrent;
        /// <summary>Dots per 3 m cell: 5, 8 or 12.</summary>
        public int Cell;
        /// <summary>Centre on the current room (the reference's map_view); else on Centre (a pan), clamped the same way.</summary>
        public bool Follow;
        /// <summary>The map position wanted at the area's centre while not following: cells, x east, y north.</summary>
        public Vector2 Centre;
        /// <summary>PlanGarbled's one still wrong frame (spec 7.5).</summary>
        public bool Garble;
        /// <summary>PHONE MAP ARROW: -1 none, else 0 n, 1 ne, 2 e, 3 se, 4 s, 5 sw, 6 w, 7 nw.</summary>
        public int Arrow;
        /// <summary>The lost blink's off half (spec 7.4, 信息设计's review 12-09): the arrow is laid out and placed as when on,
        /// and not drawn, so the room shows in its box and halo and nothing else in its row moves.</summary>
        public bool ArrowOff;
    }

    /// <summary>A stamp tile as drawn: its box in dots (x, y from the glass's top-left), its room and stamp.</summary>
    public struct Tag
    {
        public int X, Y, W, H;
        public GridCoord Room;
        public FrontRoomsPhoneStamp Stamp;
    }

    public sealed class Result
    {
        /// <summary>Something known on this floor was drawn (false: nothing known, NO PLAN STORED's case).</summary>
        public bool Drawn;
        /// <summary>The centre used, in cells after clamping: a pan goes on from it.</summary>
        public Vector2 Centre;
        /// <summary>The origin in dots: cell column k's left edge is Ox + PyRound(k * Cell), cell row k's bottom edge
        /// Oy - PyRound(k * Cell) (y north up the map, down the glass).</summary>
        public int Ox, Oy, Cell;
        /// <summary>The stamp tiles as drawn, the last drawn first: where two rooms' rows overlap (they do not give way to
        /// each other), the first tag a tap meets is the tile on top.</summary>
        public readonly List<Tag> Tags = new List<Tag>();
    }

    const int W = FrontRoomsPhoneCanvas.W, H = FrontRoomsPhoneCanvas.H;

    // PhoneIcons.json names (the reference's ICONS; the atlas holds all eight arrows, checked equal to its rotations).
    static readonly string[] ArrowIcons = { "arrow_n", "arrow_ne", "arrow_e", "arrow_se", "arrow_s", "arrow_sw", "arrow_w", "arrow_nw" };
    /// <summary>TR17: the sign for where a plan the player read hangs (the plan's YOU ARE HERE): the Map key's floor plan, a
    /// framed plan with its inner walls, 7 x 7 as the other cell glyphs. The ring (m_yah) is no longer drawn.</summary>
    internal const string PlanGlyph = "k_map";
    // FrontRoomsPhoneStamp order: the bits of FrontRoomsPhoneFloorRecord.Stamps.
    static readonly string[] StampIcons = { "s_door", "s_key", "s_note", "s_q" };
    // map_view's garble: each band rolls right by this many cells (spec 7.5).
    static readonly int[] GarbleShifts = { 0, 2, 0, -1, 1, 0, -2, 1, 0, -1 };
    // map_view's run-on dots: c.blit([[1, 1], [1, 1]], ...).
    static readonly FrontRoomsPhoneBits Block2 = FrontRoomsPhoneBits.FromRows("##|##");

    const int ItemArrow = 0, ItemMark = 1, ItemStamp = 2;

    /// <summary>A point in cells (x east, y north), as the reference's float tuples.</summary>
    struct CellPoint
    {
        public double X, Y;
        public CellPoint(double x, double y) { X = x; Y = y; }
    }

    /// <summary>A point in dots (x right, y down the glass), as the reference's int tuples.</summary>
    struct DotPoint
    {
        public int X, Y;
        public DotPoint(int x, int y) { X = x; Y = y; }
    }

    /// <summary>One entry of a row (map_view's per_cell and per_room): the facing arrow, a mark or a stamp, and its box as
    /// last laid out.</summary>
    struct RowItem
    {
        /// <summary>The row it stands in: an index into rows.</summary>
        public int Row;
        public int Kind;
        public string Icon;
        public FrontRoomsPhoneBits Bits;
        public FrontRoomsPhoneStamp Stamp;
        /// <summary>Its box in dots (map_view's layout): a stamp's with its 2-dot padding; the halo or clear ring lies
        /// outside it.</summary>
        public int X, Y, W, H;
        /// <summary>The next item of its row, in the row's order (an index into items), or -1.</summary>
        public int Next;
    }

    /// <summary>A row (spec 7.4): a cell's (LockedDoor, Exit and StairDoor: things at a spot, D17 and CONTRACT section 4),
    /// on the cell's centre; or a room's (the facing arrow, Station and DocumentSource marks, stamps), on the room's centre
    /// or where it gives way.</summary>
    struct Row
    {
        /// <summary>The cell, or the room.</summary>
        public GridCoord Key;
        public bool AtCell;
        /// <summary>It stands and draws: always for a cell's row; for a room's, once a cell of the room is known.</summary>
        public bool Known;
        /// <summary>A cell's row whose marks joined its room's row: drawn no more.</summary>
        public bool Gone;
        /// <summary>A cell's row on a known cell, and that cell's room.</summary>
        public bool Owned;
        public GridCoord Owner;
        /// <summary>Its centre in cells: the cell's centre, or the room's (RoomCentre).</summary>
        public double Cx, Cy;
        /// <summary>A room's row: where it stands, in half cells from its centre (i east, j north).</summary>
        public int MoveI, MoveJ;
        /// <summary>Its first item (an index into items), or -1.</summary>
        public int First;
        /// <summary>A room's row: the first of its room's own cells' rows, the rest along NextCellRow in rows' order, or -1.
        /// </summary>
        public int CellRows, NextCellRow;
        /// <summary>A cell's row: its items' boxes in ink, InkCount of them from InkFirst.</summary>
        public int InkFirst, InkCount;
    }

    /// <summary>A box of ink a room's row gives way to (map_view's things): a plan glyph's, or an item's of a cell's row,
    /// with that cell's room when the cell is known (Owned), and whether that row has joined its room's row (Gone).</summary>
    struct Ink
    {
        public int X, Y, W, H;
        public bool Owned, Gone;
        public GridCoord Owner;
    }

    /// <summary>South to north, then west to east: the order of a room's openings (door_between takes the least) and of the
    /// stamped rooms (each by the south-west-most cell it holds, SouthWestCell), so the rows draw in one fixed order
    /// whatever order the record was filled in.</summary>
    static int CompareCells(GridCoord a, GridCoord b)
    {
        if (a.y != b.y) return a.y < b.y ? -1 : 1;
        return a.x < b.x ? -1 : a.x > b.x ? 1 : 0;
    }

    // Per dot of the glass, row-major, y down: the lit room (map_view's curm), and one room's mask as last stamped
    // (room_mask; a room's dots carry its stamp, so nothing is cleared between rooms). Sized to the whole glass, the
    // largest area there is, so a change of area never reallocates.
    static readonly byte[] lit = new byte[W * H];
    static readonly int[] roomMask = new int[W * H];
    static int roomStamp;
    // The area's dots before PlanGarbled moves them (map_view's region); allocated on the first garble.
    static byte[] garbleCopy;
    static readonly List<FrontRoomsPhoneCell> edgeCells = new List<FrontRoomsPhoneCell>();
    // The stamped rooms that hold a cell, in their order, and beside each the south-west-most cell it holds (its place in
    // that order), worked out once a draw.
    static readonly List<GridCoord> stampRooms = new List<GridCoord>(), stampCells = new List<GridCoord>();
    // The rows in the order they first appear (the cells' rows keep theirs, as the rooms' rows keep theirs), rowCount of
    // them, and which row each cell's and each room's is; every row's items, itemCount of them, each row's in its order
    // along a chain (Row.First, RowItem.Next). The arrays grow and never shrink, so a draw allocates nothing once they hold
    // the largest floor yet.
    static Row[] rows = new Row[64];
    static int rowCount;
    static RowItem[] items = new RowItem[128];
    static int itemCount;
    static readonly Dictionary<GridCoord, int> cellRowOf = new Dictionary<GridCoord, int>();
    static readonly Dictionary<GridCoord, int> roomRowOf = new Dictionary<GridCoord, int>();
    // The plan's own glyphs as ink boxes, four ints a glyph (x, y, w, h): what a room's row gives way to, with the cells'
    // rows (map_view's things).
    static readonly List<int> things = new List<int>();
    // Every item of the cells' rows as laid out, inkCount of them: a cell's row never moves, and one that joins its room's
    // row only stops counting (Ink.Gone), so the draw lays them out and lists them once.
    static Ink[] ink = new Ink[64];
    static int inkCount;
    // The ink a room's row may meet this round anywhere in its room's box (the dots rx0..rx1 by ry0..ry1, halos included):
    // the plan's glyphs and other rooms' cells' rows (near), and the room's own cells' rows still standing (mine).
    static Ink[] near = new Ink[64], mine = new Ink[16];
    static int nearCount, mineCount, rx0, ry0, rx1, ry1;
    // The row being placed this round: its drawn items' sizes in its order, their boxes at the move tried, and the box
    // those cover grown by 1 (their halos), ux0..ux1 by uy0..uy1.
    static int[] curW = new int[16], curH = new int[16], curX = new int[16], curY = new int[16];
    static int curCount, curTotal, ux0, uy0, ux1, uy1;
    // The cells' rows a room's row touches, gathered before any joins it.
    static readonly List<int> joining = new List<int>();
    // Every move a room's row may take, in half cells (i east, j north), each axis within placeRadius, in rows_yield's
    // order: nearest first, then the more upright move, then up before down, then left before right. One table for every
    // room (a room's own moves keep their order in it), sorted once and grown only for a larger room than any before.
    static short[] placeI, placeJ;
    static int placeRadius = -1;
    // The largest move the table holds (half cells): 256 cells each way, far past any room a floor holds (a larger room
    // would try only these); the table at this size is about 12 MB, built only if a room ever needed it.
    const int PlaceCap = 512;
    // One room's moves inside its room in the table's order (indices into placeI and placeJ), listed by the first round's
    // walk for the rounds after it.
    static int[] fits = new int[256];
    // The room of every cell of the record's extent (gridX0..gridX1 by gridY0..gridY1; gridSeen marks this draw's), built
    // once a draw has asked the record's cells often enough to be worth it, and only for an extent of at most GridCap
    // cells: gridState 0 not yet (roomLooks counts the asks), 1 built, 2 too large (the record is asked instead). 65,536
    // cells hold any floor the map makes (9 x 9 chunks of 8 x 8 cells) many times over, in at most 768 KB.
    static GridCoord[] gridRoom;
    static int[] gridSeen;
    static int gridDraw, gridState, roomLooks, gridX0, gridY0, gridX1, gridY1, gridW;
    const int GridCap = 1 << 16, GridAfter = 512;
    static readonly List<DotPoint> routeDots = new List<DotPoint>();
    // The trail's points in cells, a leg at a time (DrawLeg): room for a leg through every cell of a 64-cell room, grown
    // for a longer one, never shrunk.
    static CellPoint[] leg = new CellPoint[66];
    // The trail's walk through one run (DrawRun), sized for 8 rooms of 64 cells, grown for a larger run, never shrunk:
    // the nodes (k, cell), block k from nodeBase[k] (nodeBase[n] the count), each node's cell as the record holds it
    // (its cell set) and its k; per node and side the node a step by that side leads to (stepTo) and the node whose step
    // by that heading leads here (stepFrom), -1 for none; the sides that end the walk (nodeEnds, a bit a side); the cells
    // to go (nodeTogo, -1 where no end is reached), the breadth-first order (nodeOrder) and per heading in the turns to
    // go (turnsTogo, four a node); a cell's place in its room's block (slotOf).
    static readonly int[] nodeBase = new int[10];
    static FrontRoomsPhoneCell[] nodePc = new FrontRoomsPhoneCell[512];
    static int[] nodeK = new int[512], nodeTogo = new int[512], nodeOrder = new int[512];
    static byte[] nodeEnds = new byte[512];
    static int[] stepTo = new int[2048], stepFrom = new int[2048], turnsTogo = new int[2048];
    static readonly Dictionary<GridCoord, int> slotOf = new Dictionary<GridCoord, int>(512);
    static readonly Result scratch = new Result();

    /// <summary>The reference's map_view() into the area (x0, y0, w, h) in dots, and its marks, stamps and arrow.</summary>
    public static void Draw(FrontRoomsPhoneCanvas c, int x0, int y0, int w, int h, Input input, Result result)
    {
        if (result == null) result = scratch;
        result.Tags.Clear();
        arrowOff = input.ArrowOff;
        var cell = Math.Max(1, input.Cell);
        result.Cell = cell;
        result.Drawn = false;
        result.Centre = input.Centre;
        result.Ox = x0 + FrontRoomsPhoneCanvas.FloorDiv(w, 2);
        result.Oy = y0 + FrontRoomsPhoneCanvas.FloorDiv(h, 2);
        var f = input.Floor;
        // map_view: known = the plan's rooms and the walked ones, which in the record is every cell it holds; with none,
        // nothing is drawn (the screen shows NO PLAN STORED instead, spec 6.2).
        if (c == null || f == null || f.Cells.Count == 0) return;

        // The known extent, in cells (maxx and maxy one past the last cell, as the reference's).
        int minx = int.MaxValue, maxx = int.MinValue, miny = int.MaxValue, maxy = int.MinValue;
        foreach (var k in f.Cells.Keys)
        {
            if (k.x < minx) minx = k.x;
            if (k.x > maxx) maxx = k.x;
            if (k.y < miny) miny = k.y;
            if (k.y > maxy) maxy = k.y;
        }
        // The cells' own extent: the grid RoomAt may build covers every cell the record holds.
        gridX0 = minx;
        gridX1 = maxx;
        gridY0 = miny;
        gridY1 = maxy;
        gridState = 0;
        roomLooks = 0;
        for (var i = 0; i < f.Marks.Count; i++)
        {
            var mk = f.Marks[i];
            if (!AtSpot(mk.kind)) continue;
            if (mk.cell.x < minx) minx = mk.cell.x;
            if (mk.cell.x > maxx) maxx = mk.cell.x;
            if (mk.cell.y < miny) miny = mk.cell.y;
            if (mk.cell.y > maxy) maxy = mk.cell.y;
        }
        maxx++;
        maxy++;

        // The current room: lit only on the player's floor (ShowCurrent), and only once a cell of it is known.
        var cur = f.CurrentRoom;
        double curX = 0, curY = 0;
        var hasCur = input.ShowCurrent && f.HasCurrent && RoomCentre(f, cur, out curX, out curY);

        // The view (spec 7.1; F4, F5): follow the current room, else the known floor's middle; a pan asks for its own
        // centre. Per axis, a floor that fits in the area less 2 dots a side is centred, else the view stops at its edges.
        double cx, cy;
        var pan = !input.Follow && !float.IsNaN(input.Centre.x) && !float.IsNaN(input.Centre.y)
            && !float.IsInfinity(input.Centre.x) && !float.IsInfinity(input.Centre.y);
        if (pan)
        {
            cx = input.Centre.x;
            cy = input.Centre.y;
        }
        else if (hasCur)
        {
            cx = curX;
            cy = curY;
        }
        else
        {
            cx = (minx + maxx) / 2.0;
            cy = (miny + maxy) / 2.0;
        }
        double vw = (w - 4) / (double)cell, vh = (h - 4) / (double)cell;
        cx = ClampCentre(cx, minx, maxx, vw);
        cy = ClampCentre(cy, miny, maxy, vh);
        var ox = x0 + FrontRoomsPhoneCanvas.FloorDiv(w, 2) - FrontRoomsPhoneCanvas.PyRound(cx * cell);
        var oy = y0 + FrontRoomsPhoneCanvas.FloorDiv(h, 2) + FrontRoomsPhoneCanvas.PyRound(cy * cell);
        result.Drawn = true;
        result.Centre = new Vector2((float)cx, (float)cy);
        result.Ox = ox;
        result.Oy = oy;

        c.SetClip(x0, y0, x0 + w, y0 + h);
        // The area as the canvas clips it (map_view's clipm), and the dots a room's mask must cover so that its erosion
        // by up to 2 is right inside it.
        int ax0 = Math.Max(0, x0), ay0 = Math.Max(0, y0), ax1 = Math.Min(W, x0 + w), ay1 = Math.Min(H, y0 + h);
        if (ax0 >= ax1 || ay0 >= ay1)
        {
            c.ResetClip();
            return;
        }
        int wx0 = Math.Max(0, ax0 - 2), wy0 = Math.Max(0, ay0 - 2), wx1 = Math.Min(W, ax1 + 2), wy1 = Math.Min(H, ay1 + 2);
        Array.Clear(lit, 0, lit.Length);

        // 1 Walked rooms (not the current one): one dot in nine, value 2, on the glass's x = 1, y = 1 (mod 3) dots inside
        // the walls (the room's mask eroded once), so the pattern stays put while the map pans (spec 7.2; F7).
        int bx0, by0, bx1, by1;
        foreach (var room in f.WalkedRooms)
        {
            if (hasCur && room == cur) continue;
            if (!StampRoom(f, room, ox, oy, cell, wx0, wy0, wx1, wy1, out bx0, out by0, out bx1, out by1)) continue;
            int xs = Math.Max(bx0, ax0), xe = Math.Min(bx1, ax1 - 1), ys = Math.Max(by0, ay0), ye = Math.Min(by1, ay1 - 1);
            for (var y = ys + FrontRoomsPhoneCanvas.Mod(1 - ys, 3); y <= ye; y += 3)
                for (var x = xs + FrontRoomsPhoneCanvas.Mod(1 - xs, 3); x <= xe; x += 3)
                    if (Inside(x, y, 1)) c.Dot(x, y, 2);
        }

        // 2 The current room: lit, one clear dot inside its walls (the mask eroded twice); what is drawn inside it later
        // inverts (ink_at; spec 7.2; F8).
        if (hasCur && StampRoom(f, cur, ox, oy, cell, wx0, wy0, wx1, wy1, out bx0, out by0, out bx1, out by1))
        {
            int xs = Math.Max(bx0, ax0), xe = Math.Min(bx1, ax1 - 1), ys = Math.Max(by0, ay0), ye = Math.Min(by1, ay1 - 1);
            for (var y = ys; y <= ye; y++)
                for (var x = xs; x <= xe; x++)
                    if (Inside(x, y, 2))
                    {
                        lit[y * W + x] = 1;
                        c.Dot(x, y, 1);
                    }
        }

        // 3 Walls, doors, glass, arches (spec 7.2; F9-F11).
        DrawEdges(c, f, ox, oy, cell, ax0, ay0, ax1, ay1);

        // 4 The printed route (spec 7.3; F13-F16).
        DrawRoute(c, f, ox, oy, cell);

        // 5 The trail: the last 9 rooms walked, one walk through their own cells, door to door (spec 7.3; F17).
        DrawTrail(c, f, ox, oy, cell);

        // 6 What stands on a cell, then the rooms' rows (spec 7.4; F19-F22). On a cell: the plan's own glyphs (stairs,
        // exits, the plan's YOU ARE HERE) with a 1-dot halo, then the cells' rows of marks, each on its cell's centre. A
        // room's row stands on its room's centre, or gives way where that would touch what stands on a cell (GiveWay), so a
        // lock or a glyph keeps its cell and shows whole wherever the room leaves space for both. The cells' rows draw first
        // and the rooms' rows over them, as the reference draws them: where nothing in the room clears a mark, the arrow and
        // a stamp tile (whose tag takes the tap) still show whole.
        things.Clear();
        var stair = FrontRoomsPhoneAssets.Icon("m_stair");
        for (var i = 0; i < f.Stairs.Count; i++) CellGlyph(c, stair, f.Stairs[i], ox, oy, cell);
        var exit = FrontRoomsPhoneAssets.Icon("m_exit");
        for (var i = 0; i < f.Exits.Count; i++) CellGlyph(c, exit, f.Exits[i], ox, oy, cell);
        // TR17 (交互设计, 2026-12-17): the plan's YOU ARE HERE is where its paper hangs, so it is drawn as the plan glyph, never as
        // a ring a player takes for themselves (Jinqi 12-07 "圆圈是什么意思"); the legend names it (FrontRoomsPhoneLegend).
        if (f.HasYouAreHere) CellGlyph(c, FrontRoomsPhoneAssets.Icon(PlanGlyph), f.YouAreHere, ox, oy, cell);
        BuildRows(f, hasCur, cur, input.Arrow);
        inkCount = 0;
        for (var r = 0; r < rowCount; r++)
            if (rows[r].AtCell)
            {
                LayOut(r, ox + rows[r].Cx * cell, oy - rows[r].Cy * cell);
                AddInk(r);
            }
        for (var r = 0; r < rowCount; r++)
            if (!rows[r].AtCell && rows[r].Known) GiveWay(f, r, ox, oy, cell);
        for (var r = 0; r < rowCount; r++)
            if (rows[r].AtCell && !rows[r].Gone) DrawRow(c, r, ax0, ay0, ax1, ay1, result);
        for (var r = 0; r < rowCount; r++)
            if (!rows[r].AtCell && rows[r].Known) DrawRow(c, r, ax0, ay0, ax1, ay1, result);

        // An EXIT the record holds (a plan's glyph, or the mark of a seen one) that lies outside the view stands pinned at the
        // view's edge, on the line from the view's centre toward it (Red 2026-12-09, all as recommended; QA 12-06: a lost
        // player never found the EXIT, and once known it should always show). Its own glyph and halo; only what is known.
        PinExits(c, f, ox, oy, cell, ax0, ay0, ax1, ay1);

        // PlanGarbled: after the whole map, one still wrong picture (spec 7.5; F28-F30).
        if (input.Garble) Garble(c, h, cell, ax0, ay0, ax1, ay1);
        c.ResetClip();
    }

    /// <summary>The cell under dot (x, y) of a drawn result.</summary>
    public static GridCoord CellAt(Result r, int x, int y)
    {
        // The exact inverse of map_view's cell to dot (cpt, then math.floor): a dot belongs to the cell its centre lies in,
        // so a wall line on the glass belongs to the cell right of it and to the cell below it (each cell owns its left and
        // top walls). A result with no cell size answers a cell no floor holds.
        if (r == null || r.Cell <= 0) return new GridCoord(int.MinValue, int.MinValue);
        return new GridCoord(FrontRoomsPhoneCanvas.FloorDiv(x - r.Ox, r.Cell), FrontRoomsPhoneCanvas.FloorDiv(r.Oy - 1 - y, r.Cell));
    }

    // ------------------------------------------------------------------ the view

    /// <summary>map_view's clampc: the middle when the extent fits the span, else v kept half a span inside each end.</summary>
    static double ClampCentre(double v, int lo, int hi, double span) =>
        hi - lo <= span ? (lo + hi) / 2.0 : Math.Min(Math.Max(v, lo + span / 2), hi - span / 2);

    /// <summary>The reference's Floor.centre(): the mean of the room's cells' centres, in cells (double, as numpy's). Where
    /// that mean falls outside the room (an L-shaped room), the record's own rule takes over: the centre of the room's cell
    /// nearest it (FrontRoomsPhoneFloorRecord.TryRoomCentre), so a mark or the trail never stands in another room. False
    /// while no cell of the room is known.</summary>
    static bool RoomCentre(FrontRoomsPhoneFloorRecord f, GridCoord room, out double cx, out double cy)
    {
        cx = cy = 0;
        var cells = f.CellsOfRoom(room);
        var n = cells.Count;
        if (n == 0) return false;
        double sx = 0, sy = 0;
        for (var i = 0; i < n; i++)
        {
            sx += cells[i].x;
            sy += cells[i].y;
        }
        cx = sx / n + .5;
        cy = sy / n + .5;
        FrontRoomsPhoneCell at;
        if (f.Cells.TryGetValue(new GridCoord((int)Math.Floor(cx), (int)Math.Floor(cy)), out at) && at.room == room) return true;
        var best = cells[0];
        var bestDistance = double.MaxValue;
        for (var i = 0; i < n; i++)
        {
            double dx = cells[i].x + .5 - cx, dy = cells[i].y + .5 - cy;
            var d = dx * dx + dy * dy;
            if (d < bestDistance)
            {
                bestDistance = d;
                best = cells[i];
            }
        }
        cx = best.x + .5;
        cy = best.y + .5;
        return true;
    }

    // ------------------------------------------------------------------ rooms (map_view's room_mask and _erode)

    /// <summary>Stamps a room's mask into roomMask (each known cell's box, its walls included, as room_mask) within the work
    /// rect, and gives its bounds there. False when none of it falls there.</summary>
    static bool StampRoom(FrontRoomsPhoneFloorRecord f, GridCoord room, int ox, int oy, int cell, int wx0, int wy0, int wx1,
        int wy1, out int bx0, out int by0, out int bx1, out int by1)
    {
        if (++roomStamp == int.MaxValue)
        {
            Array.Clear(roomMask, 0, roomMask.Length);
            roomStamp = 1;
        }
        bx0 = by0 = int.MaxValue;
        bx1 = by1 = int.MinValue;
        var cells = f.CellsOfRoom(room);
        for (var i = 0; i < cells.Count; i++)
        {
            var k = cells[i];
            int xa = Math.Max(ox + k.x * cell, wx0), xb = Math.Min(ox + (k.x + 1) * cell, wx1 - 1);
            int ya = Math.Max(oy - (k.y + 1) * cell, wy0), yb = Math.Min(oy - k.y * cell, wy1 - 1);
            if (xa > xb || ya > yb) continue;
            for (var y = ya; y <= yb; y++)
            {
                var row = y * W;
                for (var x = xa; x <= xb; x++) roomMask[row + x] = roomStamp;
            }
            if (xa < bx0) bx0 = xa;
            if (xb > bx1) bx1 = xb;
            if (ya < by0) by0 = ya;
            if (yb > by1) by1 = yb;
        }
        return bx0 <= bx1;
    }

    /// <summary>The stamped room eroded n times at (x, y): _erode(m, n) is a (2n + 1)-square erosion with the glass's edge
    /// counting as outside (numpy's _shift fills with nothing), so every dot within n must be on the glass and in the room.
    /// </summary>
    static bool Inside(int x, int y, int n)
    {
        if (x - n < 0 || y - n < 0 || x + n >= W || y + n >= H) return false;
        for (var yy = y - n; yy <= y + n; yy++)
        {
            var row = yy * W;
            for (var xx = x - n; xx <= x + n; xx++)
                if (roomMask[row + xx] != roomStamp) return false;
        }
        return true;
    }

    /// <summary>map_view's ink_at: 0 inside the lit room (what is drawn there inverts), else 1.</summary>
    static int InkAt(int x, int y) => x >= 0 && y >= 0 && x < W && y < H && lit[y * W + x] != 0 ? 0 : 1;

    // ------------------------------------------------------------------ walls, doors, glass, arches

    static int Dx(int side) => side == 0 ? 1 : side == 2 ? -1 : 0;

    static int Dy(int side) => side == 1 ? 1 : side == 3 ? -1 : 0;

    /// <summary>The edge between a cell and its neighbour: the stronger of the two sides' words where both are known (a plan
    /// and a walk can disagree at a border; FrontRoomsPhoneMapGraphic's rule), else the cell's own. Where they agree, as in
    /// every reference floor, this is the reference's edge.</summary>
    static EdgeKind EdgeOf(FrontRoomsPhoneFloorRecord f, FrontRoomsPhoneCell pc, int side, out bool neighbourKnown, out GridCoord neighbourRoom)
    {
        var kind = pc.Edge(side);
        FrontRoomsPhoneCell other;
        neighbourKnown = f.Cells.TryGetValue(new GridCoord(pc.cell.x + Dx(side), pc.cell.y + Dy(side)), out other);
        neighbourRoom = other.room;
        if (neighbourKnown) kind = Stronger(kind, other.Edge((side + 2) & 3));
        return kind;
    }

    static EdgeKind Stronger(EdgeKind a, EdgeKind b) => Rank(a) >= Rank(b) ? a : b;

    static int Rank(EdgeKind k)
    {
        switch (k)
        {
            case EdgeKind.Wall: return 4;
            case EdgeKind.Window: return 3;
            case EdgeKind.Door: return 2;
            case EdgeKind.Arch: return 1;
            default: return 0;
        }
    }

    /// <summary>map_view step 3: every side of every known cell that has an edge (Open has none), cell + 1 dots on the cell
    /// boundary, corners shared. Doors keep stubs of max(2, round(cell / 4)) at each end (2 / 2 / 3 at zoom 5 / 8 / 12);
    /// arches keep only their corners; once a plan is stored, walls and door stubs with no known cell beyond get a second
    /// dot outward; glass is the line, a clear dot, then a line 2 dots outward. Each cell draws its own sides, so an edge
    /// between two known cells is drawn from both, as the reference's edge table holds both sides.
    /// One change of order: every glass's clear row goes down first and every edge's ink after it. The reference draws
    /// each edge whole in its table's order, so where a clear dot meets another edge's ink (a wall's second dot at the
    /// window's end, a wall running out of a concave corner) the dot depends on the order its sample rooms were built in,
    /// and a later window can punch a hole in a wall line. Ink first never does: a window's ends are always closed by the
    /// wall beside it, the same whatever order the record was filled in.</summary>
    static void DrawEdges(FrontRoomsPhoneCanvas c, FrontRoomsPhoneFloorRecord f, int ox, int oy, int cell, int ax0, int ay0,
        int ax1, int ay1)
    {
        var stub = Math.Max(2, FrontRoomsPhoneCanvas.PyRound(cell / 4.0));
        edgeCells.Clear();
        foreach (var pair in f.Cells)
        {
            var k = pair.Key;
            // A cell's edges reach 2 dots past its box (glass): skip what cannot touch the area.
            int xa = ox + k.x * cell - 2, xb = ox + (k.x + 1) * cell + 2, ya = oy - (k.y + 1) * cell - 2, yb = oy - k.y * cell + 2;
            if (xb < ax0 || xa >= ax1 || yb < ay0 || ya >= ay1) continue;
            var pc = pair.Value;
            pc.cell = k;
            edgeCells.Add(pc);
        }
        for (var pass = 0; pass < 2; pass++)
            for (var e = 0; e < edgeCells.Count; e++)
            {
                var pc = edgeCells[e];
                var k = pc.cell;
                for (var side = 0; side < 4; side++)
                {
                    bool known;
                    GridCoord beyond;
                    var kind = EdgeOf(f, pc, side, out known, out beyond);
                    if (kind != EdgeKind.Wall && kind != EdgeKind.Door && kind != EdgeKind.Window && kind != EdgeKind.Arch) continue;
                    bool door = kind == EdgeKind.Door, arch = kind == EdgeKind.Arch, glass = kind == EdgeKind.Window;
                    if (pass == 0 && !glass) continue;
                    // The points, as the reference lists them: east and west sides from the top down the glass, north and
                    // south sides from the left.
                    int px, py, sx, sy;
                    switch (side)
                    {
                        case 0: px = ox + (k.x + 1) * cell; py = oy - (k.y + 1) * cell; sx = 0; sy = 1; break;
                        case 1: px = ox + k.x * cell; py = oy - (k.y + 1) * cell; sx = 1; sy = 0; break;
                        case 2: px = ox + k.x * cell; py = oy - (k.y + 1) * cell; sx = 0; sy = 1; break;
                        default: px = ox + k.x * cell; py = oy - k.y * cell; sx = 1; sy = 0; break;
                    }
                    // Outward on the glass (y down): east +x, north -y, west -x, south +y.
                    int ux = side == 0 ? 1 : side == 2 ? -1 : 0, uy = side == 1 ? -1 : side == 3 ? 1 : 0;
                    if (pass == 0)
                    {
                        for (var i = 0; i <= cell; i++) c.Dot(px + sx * i + ux, py + sy * i + uy, 0);
                        continue;
                    }
                    var doubled = f.HasPlan && !known && (kind == EdgeKind.Wall || door);
                    for (var i = 0; i <= cell; i++)
                    {
                        if (door && stub <= i && i <= cell - stub || arch && 0 < i && i < cell) continue;
                        int x = px + sx * i, y = py + sy * i;
                        c.Dot(x, y, 1);
                        if (doubled) c.Dot(x + ux, y + uy, 1);
                        if (glass) c.Dot(x + 2 * ux, y + 2 * uy, 1);
                    }
                }
            }
    }

    // ------------------------------------------------------------------ the route

    /// <summary>map_view step 4: a 2 x 2 brush, 3 on and 2 off (the phase runs on across legs), through the floor of each
    /// cell centre's dot; the end pulled back by cell // 2 + 1 to clear the stair glyph, then an arrowhead 6, 4 and 2 dots
    /// wide. A route that runs past its sheet (RouteContinues) ends at the last cell's far edge instead, then shows 2 x 2
    /// dots, 2 on 2 off, for one more cell, each in a clear ring.</summary>
    static void DrawRoute(FrontRoomsPhoneCanvas c, FrontRoomsPhoneFloorRecord f, int ox, int oy, int cell)
    {
        var route = f.Route;
        var n = route.Count;
        if (n == 0) return;
        routeDots.Clear();
        for (var i = 0; i < n; i++)
            routeDots.Add(new DotPoint((int)Math.Floor(ox + (route[i].x + .5) * cell), (int)Math.Floor(oy - (route[i].y + .5) * cell)));
        var cont = f.RouteContinues;
        if (n > 1)
        {
            var a = routeDots[n - 2];
            var b = routeDots[n - 1];
            int sx = Math.Sign(b.X - a.X), sy = Math.Sign(b.Y - a.Y);
            var back = cont ? -(cell - cell / 2) : cell / 2 + 1;
            routeDots[n - 1] = new DotPoint(b.X - sx * back, b.Y - sy * back);
        }
        var phase = 0;
        for (var s = 0; s + 1 < n; s++)
        {
            var a = routeDots[s];
            var b = routeDots[s + 1];
            var steps = Math.Max(Math.Abs(b.X - a.X), Math.Abs(b.Y - a.Y));
            for (var i = 0; i < steps; i++)
            {
                var x = FrontRoomsPhoneCanvas.PyRound(a.X + (double)(b.X - a.X) * i / steps);
                var y = FrontRoomsPhoneCanvas.PyRound(a.Y + (double)(b.Y - a.Y) * i / steps);
                if (phase % 5 < 3)
                    for (var ddx = -1; ddx <= 0; ddx++)
                        for (var ddy = -1; ddy <= 0; ddy++)
                            c.Dot(x + ddx, y + ddy, InkAt(x + ddx, y + ddy));
                phase++;
            }
        }
        if (n < 2) return;
        var end = routeDots[n - 1];
        var before = routeDots[n - 2];
        int dx = Math.Sign(end.X - before.X), dy = Math.Sign(end.Y - before.Y);
        // The arrowhead: rows (or columns) 6, 4 and 2 dots wide, 3, 2 and 1 dots before the end.
        for (var k = 0; k < 3; k++)
        {
            var half = 3 - k;
            for (var t = -half; t < half; t++)
            {
                int x, y;
                if (dx != 0)
                {
                    x = end.X - dx * (3 - k) + (dx > 0 ? 0 : -1);
                    y = end.Y + t;
                }
                else
                {
                    x = end.X + t;
                    y = end.Y - dy * (3 - k) + (dy > 0 ? 0 : -1);
                }
                c.Dot(x, y, InkAt(x, y));
            }
        }
        if (!cont) return;
        // ... and on: 2, 6, 10 ... dots past the tip, up to one cell, each in a 1-dot clear ring so it reads over a walked
        // room's fill.
        for (var i = 2; i <= cell; i += 4)
        {
            int x, y;
            if (dx != 0)
            {
                x = end.X - 1 + dx * i;
                y = end.Y - 1;
            }
            else
            {
                x = end.X - 1;
                y = end.Y - 1 + dy * i;
            }
            if (dx < 0) x--;
            if (dy < 0) y--;
            c.Blit(Block2, x, y, InkAt(x, y), 1);
        }
    }

    // ------------------------------------------------------------------ the trail

    /// <summary>map_view step 5 (spec 7.3; F17), Floor.trail of lcd_render 37a22d76: the last 9 entries of the walk
    /// (repeats count) split into runs where a room has no passable side into a known cell of the next (OpensInto); each
    /// run of two or more rooms is one walk through the rooms' own cells (DrawRun), a leg a room but the run's last, door
    /// to door: a 1-dot line drawn 2 dots right of and below the legs so it runs beside the printed route; it ends at the
    /// door into the current room. The legs follow from the record alone and are worked out on every draw: they cost a
    /// few hundredths of a millisecond, and a cache keyed on the floor's Version would miss a record written past it.
    /// </summary>
    static void DrawTrail(FrontRoomsPhoneCanvas c, FrontRoomsPhoneFloorRecord f, int ox, int oy, int cell)
    {
        var trail = f.Trail;
        var end = trail.Count;
        var start = Math.Max(0, end - 9);
        // Bit p: trail[start + p] opens into trail[start + p + 1]. Each pair is asked once (the reference asks a pair
        // that breaks the trail twice, with the same answer).
        var opens = 0;
        for (var p = start; p + 1 < end; p++)
            if (OpensInto(f, trail[p], trail[p + 1])) opens |= 1 << (p - start);
        // The runs: from i as far as each room opens into the next. A room that does not ends its run and draws no leg;
        // the next run starts at the room after it.
        var i = start;
        while (i + 1 < end)
        {
            var j = i;
            while (j + 1 < end && (opens & (1 << (j - start))) != 0) j++;
            if (j == i)
            {
                i++;
                continue;
            }
            DrawRun(c, f, trail, i, j - i, ox, oy, cell);
            i = j;
        }
    }

    /// <summary>Floor.passable on EdgeOf's kind (the stronger of a side's two copies): a walker crosses a door, an arch
    /// or an open side, never a wall or glass.</summary>
    static bool Passable(EdgeKind kind) => kind != EdgeKind.Wall && kind != EdgeKind.Window;

    /// <summary>Floor.opens_into: a cell the record holds as room a's has a passable side into a cell of room b. A room
    /// never opens into itself (the port's): the record's Enter never keeps a room twice in a row, and the reference's
    /// walk could not leave such a pair (its door_between has no door from a room to itself), so a repeat ends the run.
    /// </summary>
    static bool OpensInto(FrontRoomsPhoneFloorRecord f, GridCoord a, GridCoord b)
    {
        if (a == b) return false;
        var cells = f.CellsOfRoom(a);
        for (var i = 0; i < cells.Count; i++)
        {
            FrontRoomsPhoneCell pc;
            if (!f.Cells.TryGetValue(cells[i], out pc) || pc.room != a) continue;
            pc.cell = cells[i];
            for (var side = 0; side < 4; side++)
            {
                bool known;
                GridCoord beyond;
                var kind = EdgeOf(f, pc, side, out known, out beyond);
                if (known && beyond == b && Passable(kind)) return true;
            }
        }
        return false;
    }

    /// <summary>Floor.clean_rect: the room's cells fill their bounding box, and no side between two of them is anything
    /// but Open (EdgeOf is Open only where both copies are).</summary>
    static bool CleanRect(FrontRoomsPhoneFloorRecord f, GridCoord room)
    {
        var cells = f.CellsOfRoom(room);
        int n = 0, minx = int.MaxValue, maxx = int.MinValue, miny = int.MaxValue, maxy = int.MinValue;
        for (var i = 0; i < cells.Count; i++)
        {
            FrontRoomsPhoneCell pc;
            if (!f.Cells.TryGetValue(cells[i], out pc) || pc.room != room) continue;
            var k = cells[i];
            if (k.x < minx) minx = k.x;
            if (k.x > maxx) maxx = k.x;
            if (k.y < miny) miny = k.y;
            if (k.y > maxy) maxy = k.y;
            n++;
        }
        if (n == 0 || ((long)maxx - minx + 1) * ((long)maxy - miny + 1) != n) return false;
        for (var i = 0; i < cells.Count; i++)
        {
            FrontRoomsPhoneCell pc;
            if (!f.Cells.TryGetValue(cells[i], out pc) || pc.room != room) continue;
            pc.cell = cells[i];
            for (var side = 0; side < 2; side++)
            {
                bool known;
                GridCoord beyond;
                var kind = EdgeOf(f, pc, side, out known, out beyond);
                if (known && beyond == room && kind != EdgeKind.Open) return false;
            }
        }
        return true;
    }

    /// <summary>One run r_0 .. r_n (r_k = trail[first + k], n at least 1): Floor.walk_through, and the legs Floor.trail
    /// draws from it. The walk goes over states (k, cell, heading in), k below n. It starts on the cell under r_0's centre
    /// with no heading; a step crosses a passable side into a cell of r_k, or of r_(k + 1) while k + 1 is below n; it ends
    /// on a passable side of an r_(n - 1) cell into a cell of r_n. Fewest cells, then fewest turns: a step turns where its
    /// heading is not the heading in (the first step never), the end where its side is not. The costs to go come back
    /// from every end, the cells by a breadth-first pass over the nodes (k, cell) and the turns per heading in along it:
    /// the least costs, the reference's Dijkstra's whatever order its heap pops in. Forward, the walk ends as soon as it
    /// can (by the side it came in by where that leads into r_n, else by the first such of east, north, west, south), else
    /// steps by the first of east, north, west, south that keeps the cost. A centre cell that reaches no end gives way to
    /// r_0's cell with the least cost, the first south to north, then west to east; with none, the run takes DoorBetween's
    /// doors and the centre lines, pair by pair. Legs, door to door: in a clean rectangle along its centre lines
    /// (CentreLeg; r_0's from its centre), in any other room through the centres of the cells walked (r_0's from the
    /// first of them). The port's own, for a record written past PutCell (the reference holds none): a cell is a node
    /// only where Cells names the room it is listed under.</summary>
    static void DrawRun(FrontRoomsPhoneCanvas c, FrontRoomsPhoneFloorRecord f, List<GridCoord> trail, int first, int n,
        int ox, int oy, int cell)
    {
        double cx, cy;
        RoomCentre(f, trail[first], out cx, out cy);
        // The nodes: block k holds r_k's cells in CellsOfRoom's order; slotOf gives a cell its place in its room's block
        // (a room twice in the run has two blocks alike).
        slotOf.Clear();
        var count = 0;
        for (var k = 0; k < n; k++)
        {
            nodeBase[k] = count;
            var room = trail[first + k];
            var cells = f.CellsOfRoom(room);
            for (var i = 0; i < cells.Count; i++)
            {
                FrontRoomsPhoneCell pc;
                if (!f.Cells.TryGetValue(cells[i], out pc) || pc.room != room) continue;
                if (count == nodePc.Length)
                {
                    Array.Resize(ref nodePc, 2 * count);
                    Array.Resize(ref nodeK, 2 * count);
                    Array.Resize(ref nodeTogo, 2 * count);
                    Array.Resize(ref nodeOrder, 2 * count);
                    Array.Resize(ref nodeEnds, 2 * count);
                    Array.Resize(ref stepTo, 8 * count);
                    Array.Resize(ref stepFrom, 8 * count);
                    Array.Resize(ref turnsTogo, 8 * count);
                }
                pc.cell = cells[i];
                nodePc[count] = pc;
                nodeK[count] = k;
                slotOf[pc.cell] = count - nodeBase[k];
                count++;
            }
        }
        nodeBase[n] = count;
        // Each node's steps, and its sides that end the walk (an r_(n - 1) cell's into r_n).
        var into = trail[first + n];
        for (var u = 0; u < count; u++)
        {
            var k = nodeK[u];
            var pc = nodePc[u];
            var ends = 0;
            for (var side = 0; side < 4; side++)
            {
                stepTo[4 * u + side] = stepFrom[4 * u + side] = -1;
                bool known;
                GridCoord beyond;
                var kind = EdgeOf(f, pc, side, out known, out beyond);
                if (!known || !Passable(kind)) continue;
                if (k == n - 1 && beyond == into) ends |= 1 << side;
                var kn = beyond == trail[first + k] ? k : k + 1 < n && beyond == trail[first + k + 1] ? k + 1 : -1;
                int slot;
                if (kn >= 0 && slotOf.TryGetValue(new GridCoord(pc.cell.x + Dx(side), pc.cell.y + Dy(side)), out slot))
                    stepTo[4 * u + side] = nodeBase[kn] + slot;
            }
            nodeEnds[u] = (byte)ends;
        }
        for (var u = 0; u < count; u++)
            for (var side = 0; side < 4; side++)
                if (stepTo[4 * u + side] >= 0) stepFrom[4 * stepTo[4 * u + side] + side] = u;
        // The cells to go, breadth first from the ends; then the turns to go per heading in, in that order (a node's
        // after every node one cell nearer an end).
        int head = 0, tail = 0;
        for (var u = 0; u < count; u++)
        {
            nodeTogo[u] = -1;
            if (nodeEnds[u] == 0) continue;
            nodeTogo[u] = 0;
            nodeOrder[tail++] = u;
        }
        while (head < tail)
        {
            var u = nodeOrder[head++];
            for (var h = 0; h < 4; h++)
            {
                var v = stepFrom[4 * u + h];
                if (v < 0 || nodeTogo[v] >= 0) continue;
                nodeTogo[v] = nodeTogo[u] + 1;
                nodeOrder[tail++] = v;
            }
        }
        for (var q = 0; q < tail; q++)
        {
            var u = nodeOrder[q];
            for (var h = 0; h < 4; h++)
            {
                int best;
                if (nodeTogo[u] == 0) best = (nodeEnds[u] & (1 << h)) != 0 ? 0 : 1;
                else
                {
                    best = int.MaxValue;
                    for (var side = 0; side < 4; side++)
                    {
                        var v = stepTo[4 * u + side];
                        if (v < 0 || nodeTogo[v] != nodeTogo[u] - 1) continue;
                        var t = turnsTogo[4 * v + side] + (side != h ? 1 : 0);
                        if (t < best) best = t;
                    }
                }
                turnsTogo[4 * u + h] = best;
            }
        }
        // Where the walk starts: the cell under r_0's centre where it reaches an end; else r_0's cell with the least cost.
        int start = -1, togo = 0, turns = 0, slot0;
        var centre = new GridCoord((int)Math.Floor(cx), (int)Math.Floor(cy));
        FrontRoomsPhoneCell at;
        if (f.Cells.TryGetValue(centre, out at) && at.room == trail[first] && slotOf.TryGetValue(centre, out slot0)
            && StartCost(nodeBase[0] + slot0, out togo, out turns))
            start = nodeBase[0] + slot0;
        if (start < 0)
            for (var u = nodeBase[0]; u < nodeBase[1]; u++)
            {
                int cl, tn;
                if (!StartCost(u, out cl, out tn)) continue;
                if (start >= 0 && (cl > togo || cl == togo && (tn > turns
                    || tn == turns && CompareCells(nodePc[u].cell, nodePc[start].cell) >= 0))) continue;
                start = u;
                togo = cl;
                turns = tn;
            }
        double px = cx, py = cy;
        if (start < 0)
        {
            // No walk: DoorBetween's doors and the centre lines, as before 12-04 (a door is always there: r_k opens into
            // r_(k + 1)).
            for (var k = 0; k < n; k++)
            {
                double dx, dy;
                if (!DoorBetween(f, trail[first + k], trail[first + k + 1], out dx, out dy)) continue;
                DrawLeg(c, CentreLeg(f, trail[first + k], px, py, dx, dy), ox, oy, cell);
                px = dx;
                py = dy;
            }
            return;
        }
        // The walk, a leg a room: the door in (none in r_0), each cell's centre, the door out; a clean rectangle's leg
        // takes its centre lines from the door in to the door out instead.
        var u0 = start;
        int heading = -1, m = 0;
        leg[m++] = new CellPoint(nodePc[u0].cell.x + .5, nodePc[u0].cell.y + .5);
        while (true)
        {
            var kU = nodeK[u0];
            int side = -1, next = -1;
            if (nodeTogo[u0] == 0)
            {
                // The end: by the heading in where that side leads into r_n (no turn), else by the first side that does.
                if (heading >= 0 && (nodeEnds[u0] & (1 << heading)) != 0) side = heading;
                else
                {
                    side = 0;
                    while ((nodeEnds[u0] & (1 << side)) == 0) side++;
                }
            }
            else
            {
                for (var s = 0; s < 4; s++)
                {
                    var v = stepTo[4 * u0 + s];
                    if (v < 0 || nodeTogo[v] != togo - 1) continue;
                    if (turnsTogo[4 * v + s] + (heading >= 0 && s != heading ? 1 : 0) != turns) continue;
                    side = s;
                    next = v;
                    break;
                }
                // The costs to go are exact, so a step that keeps the cost is always there.
                if (side < 0) return;
            }
            if (next < 0 || nodeK[next] != kU)
            {
                // r_k's leg ends by this side, at its midpoint.
                var last = nodePc[u0].cell;
                double dx = last.x + .5 + Dx(side) * .5, dy = last.y + .5 + Dy(side) * .5;
                var room = trail[first + kU];
                if (CleanRect(f, room)) DrawLeg(c, CentreLeg(f, room, px, py, dx, dy), ox, oy, cell);
                else
                {
                    leg[m++] = new CellPoint(dx, dy);
                    DrawLeg(c, m, ox, oy, cell);
                }
                px = dx;
                py = dy;
                if (next < 0) return;
                m = 0;
                leg[m++] = new CellPoint(px, py);
            }
            if (m + 2 > leg.Length) Array.Resize(ref leg, 2 * leg.Length);
            leg[m++] = new CellPoint(nodePc[next].cell.x + .5, nodePc[next].cell.y + .5);
            togo = nodeTogo[next];
            turns = turnsTogo[4 * next + side];
            heading = side;
            u0 = next;
        }
    }

    /// <summary>The cost of a walk from node u with no heading in: an end costs nothing; else one cell more than the
    /// nearest next node, and its turns to go by the heading stepped (the first step turns nothing). False when u
    /// reaches no end.</summary>
    static bool StartCost(int u, out int togo, out int turns)
    {
        togo = nodeTogo[u];
        turns = 0;
        if (togo <= 0) return togo == 0;
        turns = int.MaxValue;
        for (var side = 0; side < 4; side++)
        {
            var v = stepTo[4 * u + side];
            if (v >= 0 && nodeTogo[v] == togo - 1 && turnsTogo[4 * v + side] < turns) turns = turnsTogo[4 * v + side];
        }
        return true;
    }

    /// <summary>Floor.centre_leg into leg: along room a's centre lines from (px, py) to the door (dx, dy), as every leg
    /// ran before 12-04 (Spine): the start, where it meets the centre line, a corner where both coordinates still
    /// differ, where the door's line meets the centre line, the door. Returns the number of points.</summary>
    static int CentreLeg(FrontRoomsPhoneFloorRecord f, GridCoord a, double px, double py, double dx, double dy)
    {
        double centreX, centreY, p1x, p1y, d1x, d1y;
        RoomCentre(f, a, out centreX, out centreY);
        var vertical = Spine(px, py, centreX, centreY, out p1x, out p1y);
        Spine(dx, dy, centreX, centreY, out d1x, out d1y);
        var n = 0;
        leg[n++] = new CellPoint(px, py);
        leg[n++] = new CellPoint(p1x, p1y);
        if (Math.Abs(p1x - d1x) > 1e-6 && Math.Abs(p1y - d1y) > 1e-6)
            leg[n++] = vertical ? new CellPoint(p1x, d1y) : new CellPoint(d1x, p1y);
        leg[n++] = new CellPoint(d1x, d1y);
        leg[n++] = new CellPoint(dx, dy);
        return n;
    }

    /// <summary>map_view's spine(): a point on a horizontal wall slides along it onto the room's centre line, one on a vertical
    /// wall across to it; any other point stays. True when the first move is vertical ('v').</summary>
    static bool Spine(double px, double py, double cx, double cy, out double rx, out double ry)
    {
        var onH = Math.Abs(py - Math.Round(py, MidpointRounding.ToEven)) < 1e-6 && Math.Abs(px - Math.Round(px, MidpointRounding.ToEven)) > 1e-6;
        var onV = Math.Abs(px - Math.Round(px, MidpointRounding.ToEven)) < 1e-6 && Math.Abs(py - Math.Round(py, MidpointRounding.ToEven)) > 1e-6;
        if (onH)
        {
            rx = px;
            ry = cy;
            return false;
        }
        if (onV)
        {
            rx = cx;
            ry = py;
            return true;
        }
        rx = px;
        ry = py;
        return false;
    }

    /// <summary>One leg of the trail: its points to dots (floor, then 2 right and 2 down), joined by straight lines with both
    /// ends drawn, inverting in the lit room.</summary>
    static void DrawLeg(FrontRoomsPhoneCanvas c, int n, int ox, int oy, int cell)
    {
        int ax = 0, ay = 0;
        for (var j = 0; j < n; j++)
        {
            var bx = (int)Math.Floor(ox + leg[j].X * cell) + 2;
            var by = (int)Math.Floor(oy - leg[j].Y * cell) + 2;
            if (j > 0)
            {
                var steps = Math.Max(Math.Max(Math.Abs(bx - ax), Math.Abs(by - ay)), 1);
                for (var i = 0; i <= steps; i++)
                {
                    var x = FrontRoomsPhoneCanvas.PyRound(ax + (double)(bx - ax) * i / steps);
                    var y = FrontRoomsPhoneCanvas.PyRound(ay + (double)(by - ay) * i / steps);
                    c.Dot(x, y, InkAt(x, y));
                }
            }
            ax = bx;
            ay = by;
        }
    }

    /// <summary>The reference's Floor.door_between(): the midpoint (cells) of the first door or arch from room a into room b,
    /// in the reference's edge order (a's cells south to north, west to east; sides east, north, west, south); an open edge
    /// between the two rooms counts as one (the player walked through it); else the first other edge between them; false
    /// when they do not touch. The first in that order is the least, so one pass over the record's cells finds it in any
    /// order they are held, with no sort and no buffer.</summary>
    static bool DoorBetween(FrontRoomsPhoneFloorRecord f, GridCoord a, GridCoord b, out double px, out double py)
    {
        px = py = 0;
        if (a == b) return false;
        bool door = false, other = false;
        GridCoord doorCell = default(GridCoord), otherCell = default(GridCoord);
        int doorSide = 0, otherSide = 0;
        var cells = f.CellsOfRoom(a);
        for (var i = 0; i < cells.Count; i++)
        {
            FrontRoomsPhoneCell pc;
            if (!f.Cells.TryGetValue(cells[i], out pc)) continue;
            pc.cell = cells[i];
            for (var side = 0; side < 4; side++)
            {
                bool known;
                GridCoord beyond;
                var kind = EdgeOf(f, pc, side, out known, out beyond);
                if (!known || beyond != b) continue;
                if (kind == EdgeKind.Door || kind == EdgeKind.Arch || kind == EdgeKind.Open)
                {
                    if (door && !EdgeBefore(pc.cell, side, doorCell, doorSide)) continue;
                    door = true;
                    doorCell = pc.cell;
                    doorSide = side;
                }
                else if (!other || EdgeBefore(pc.cell, side, otherCell, otherSide))
                {
                    other = true;
                    otherCell = pc.cell;
                    otherSide = side;
                }
            }
        }
        if (!door && !other) return false;
        var k = door ? doorCell : otherCell;
        var s = door ? doorSide : otherSide;
        px = k.x + .5 + Dx(s) * .5;
        py = k.y + .5 + Dy(s) * .5;
        return true;
    }

    /// <summary>Edge (a, sa) comes before edge (b, sb) in the reference's edge order.</summary>
    static bool EdgeBefore(GridCoord a, int sa, GridCoord b, int sb)
    {
        var order = CompareCells(a, b);
        return order < 0 || order == 0 && sa < sb;
    }

    // ------------------------------------------------------------------ glyphs, marks, stamps, the arrow

    /// <summary>A plan glyph centred on its cell (x - w // 2, y - h // 2 from the floor of the cell centre's dot), in a 1-dot
    /// clear halo, inverting in the lit room. Its box (not its halo) is ink a room's row gives way to.</summary>
    static void CellGlyph(FrontRoomsPhoneCanvas c, FrontRoomsPhoneBits bits, GridCoord k, int ox, int oy, int cell)
    {
        if (bits == null) return;
        var x = (int)Math.Floor(ox + (k.x + .5) * cell);
        var y = (int)Math.Floor(oy - (k.y + .5) * cell);
        c.Blit(bits, x - bits.W / 2, y - bits.H / 2, InkAt(x, y), 1);
        things.Add(x - bits.W / 2);
        things.Add(y - bits.H / 2);
        things.Add(bits.W);
        things.Add(bits.H);
    }

    // The EXITs to pin this draw (the plan's and the seen ones, one per spot), reused; and this draw's lost blink.
    static readonly List<GridCoord> pins = new List<GridCoord>(4);
    static bool arrowOff;
    // The route's arrowhead (spec 7.3: 6, 4 and 2 dots wide) in the 8 directions a pin points, E, NE, N, NW, W, SW, S, SE
    // (信息设计's review 12-09, W/info_type/phone/lost_review_sheet.py: WEDGE_E turned by quarters; the diagonals a 4 x 4
    // corner wedge), with each direction's step in dots (y down the glass).
    static readonly FrontRoomsPhoneBits[] PinHeads =
    {
        FrontRoomsPhoneBits.FromRows("#..|##.|###|###|##.|#.."),
        FrontRoomsPhoneBits.FromRows("####|.###|..##|...#"),
        FrontRoomsPhoneBits.FromRows("..##..|.####.|######"),
        FrontRoomsPhoneBits.FromRows("####|###.|##..|#..."),
        FrontRoomsPhoneBits.FromRows("..#|.##|###|###|.##|..#"),
        FrontRoomsPhoneBits.FromRows("#...|##..|###.|####"),
        FrontRoomsPhoneBits.FromRows("######|.####.|..##.."),
        FrontRoomsPhoneBits.FromRows("...#|..##|.###|####"),
    };
    static readonly int[] PinStepX = { 1, 1, 0, -1, -1, -1, 0, 1 }, PinStepY = { 0, -1, -1, -1, 0, 1, 1, 1 };
    // The arrowhead's centre this many dots out from the glyph's, and the glyph this many dots further in than the edge.
    const int PinHeadOut = 6, PinInset = 5;

    /// <summary>Every known EXIT outside the view (its glyph not whole inside ax0..ax1, ay0..ay1) pinned at the view's edge
    /// (spec 7.4, 信息设计's review 12-09): on the line from the view's centre toward it, the glyph PinInset dots further in
    /// than the edge less its half and a dot, and the route's arrowhead on its outer side, pointing along that line snapped to
    /// 8 directions; the two share one 1-dot clear box. The arrowhead says "this way": the glyph alone read as an EXIT
    /// standing where it was drawn. A seen EXIT beside a plan's glyph (within a cell) counts once, as the marks do.</summary>
    static void PinExits(FrontRoomsPhoneCanvas c, FrontRoomsPhoneFloorRecord f, int ox, int oy, int cell, int ax0, int ay0, int ax1, int ay1)
    {
        var bits = FrontRoomsPhoneAssets.Icon("m_exit");
        if (bits == null) return;
        int hw = bits.W / 2, hh = bits.H / 2;
        double mx = (ax0 + ax1) / 2.0, my = (ay0 + ay1) / 2.0;
        double ex = (ax1 - ax0) / 2.0 - hw - 1 - PinInset, ey = (ay1 - ay0) / 2.0 - hh - 1 - PinInset;
        if (ex <= 0 || ey <= 0) return;
        pins.Clear();
        for (var i = 0; i < f.Exits.Count; i++) pins.Add(f.Exits[i]);
        for (var i = 0; i < f.Marks.Count; i++)
        {
            var m = f.Marks[i];
            if (m.kind == FrontRoomsPhoneMark.Exit && !Beside(pins, m.cell)) pins.Add(m.cell);
        }
        for (var i = 0; i < pins.Count; i++)
        {
            var k = pins[i];
            var x = (int)Math.Floor(ox + (k.x + .5) * cell);
            var y = (int)Math.Floor(oy - (k.y + .5) * cell);
            if (x - hw >= ax0 && x - hw + bits.W <= ax1 && y - hh >= ay0 && y - hh + bits.H <= ay1) continue;
            double dx = x - mx, dy = y - my;
            var s = Math.Min(Math.Abs(dx) > 1e-6 ? ex / Math.Abs(dx) : 1e9, Math.Abs(dy) > 1e-6 ? ey / Math.Abs(dy) : 1e9);
            if (s > 1.0) s = 1.0;
            var px = (int)Math.Floor(mx + dx * s);
            var py = (int)Math.Floor(my + dy * s);
            // The direction: up is +, 0 E, 1 NE, 2 N ... (Python's round, as the prototype).
            var o = FrontRoomsPhoneCanvas.Mod(FrontRoomsPhoneCanvas.PyRound(Math.Atan2(-dy, dx) / (Math.PI / 4)), 8);
            var head = PinHeads[o];
            int gx = px - hw, gy = py - hh;
            int wx = px + PinStepX[o] * PinHeadOut - head.W / 2, wy = py + PinStepY[o] * PinHeadOut - head.H / 2;
            int bx0 = Math.Min(gx, wx), by0 = Math.Min(gy, wy);
            int bx1 = Math.Max(gx + bits.W, wx + head.W), by1 = Math.Max(gy + bits.H, wy + head.H);
            c.Rect(bx0 - 1, by0 - 1, bx1 - bx0 + 2, by1 - by0 + 2, 0);
            c.Blit(bits, gx, gy, 1);
            c.Blit(head, wx, wy, 1);
        }
    }

    static string MarkIcon(FrontRoomsPhoneMark kind)
    {
        switch (kind)
        {
            case FrontRoomsPhoneMark.LockedDoor: return "m_locked";
            case FrontRoomsPhoneMark.Exit: return "m_exit";
            case FrontRoomsPhoneMark.StairDoor: return "m_stair";
            case FrontRoomsPhoneMark.Station: return "m_station";
            default: return "m_doc";
        }
    }

    /// <summary>LockedDoor, Exit and StairDoor are things at a spot and take a cell (D17; CONTRACT section 4): their glyph
    /// stands on that cell as soon as the thing is seen, known room or not (F25), as today's map draws it. Station and
    /// DocumentSource name a room and stand in its row, once the room is known.</summary>
    static bool AtSpot(FrontRoomsPhoneMark k) =>
        k == FrontRoomsPhoneMark.LockedDoor || k == FrontRoomsPhoneMark.Exit || k == FrontRoomsPhoneMark.StairDoor;

    /// <summary>A cell of <paramref name="cells"/> within one cell of <paramref name="k"/> (Chebyshev): a seen EXIT or stair
    /// door beside the plan's own exit or stair glyph is that glyph (the EXIT is marked at the cell in front of the door, the
    /// sheet's exit is the stairwell cell beyond it; a landing copy's STAIR A is the stairwell beside its door).</summary>
    static bool Beside(List<GridCoord> cells, GridCoord k)
    {
        for (var i = 0; i < cells.Count; i++)
            if (Math.Abs(cells[i].x - k.x) <= 1 && Math.Abs(cells[i].y - k.y) <= 1) return true;
        return false;
    }

    /// <summary>The index of key's row, a cell's or a room's, added where it first appears. A cell's row stands on the
    /// cell's centre; a room's on RoomCentre, once a cell of the room is known (map_view: a room's marks and stamps wait
    /// for their room).</summary>
    static int AddRow(FrontRoomsPhoneFloorRecord f, GridCoord key, bool atCell)
    {
        var of = atCell ? cellRowOf : roomRowOf;
        int r;
        if (of.TryGetValue(key, out r)) return r;
        var row = new Row { Key = key, AtCell = atCell, First = -1, CellRows = -1, NextCellRow = -1 };
        if (atCell)
        {
            row.Known = true;
            row.Cx = key.x + .5;
            row.Cy = key.y + .5;
            FrontRoomsPhoneCell at;
            row.Owned = f.Cells.TryGetValue(key, out at);
            row.Owner = at.room;
        }
        else row.Known = RoomCentre(f, key, out row.Cx, out row.Cy);
        if (rowCount == rows.Length) Array.Resize(ref rows, 2 * rowCount);
        rows[rowCount] = row;
        of.Add(key, rowCount);
        return rowCount++;
    }

    /// <summary>A new item at the end of row r, or with <paramref name="first"/> before all of it.</summary>
    static void AddItem(int r, int kind, string icon, FrontRoomsPhoneStamp stamp, bool first)
    {
        if (itemCount == items.Length) Array.Resize(ref items, 2 * itemCount);
        var e = itemCount++;
        items[e] = new RowItem { Row = r, Kind = kind, Icon = icon, Bits = FrontRoomsPhoneAssets.Icon(icon), Stamp = stamp, Next = -1 };
        if (first || rows[r].First < 0)
        {
            items[e].Next = rows[r].First;
            rows[r].First = e;
            return;
        }
        var last = rows[r].First;
        while (items[last].Next >= 0) last = items[last].Next;
        items[last].Next = e;
    }

    /// <summary>Row r holds a mark with this icon (one of a kind a row).</summary>
    static bool HasMark(int r, string icon)
    {
        for (var e = rows[r].First; e >= 0; e = items[e].Next)
            if (items[e].Kind == ItemMark && items[e].Icon == icon) return true;
        return false;
    }

    /// <summary>The south-west-most cell the room holds (the lowest row, then the lowest column), as map_view sorts the
    /// stamped rooms: by min (y, x) over each one's cells. That is the room's key (the south-west-most cell of the space as
    /// entered) while the room still holds it; a newer space that took it (a revisit shift: EnterRoom, PutCell) leaves the
    /// room keyed by a cell it no longer holds. False when it holds none.</summary>
    static bool SouthWestCell(FrontRoomsPhoneFloorRecord f, GridCoord room, out GridCoord at)
    {
        var cells = f.CellsOfRoom(room);
        at = default(GridCoord);
        if (cells.Count == 0) return false;
        at = cells[0];
        for (var i = 1; i < cells.Count; i++)
            if (CompareCells(cells[i], at) < 0) at = cells[i];
        return true;
    }

    /// <summary>map_view's per_cell and per_room: the marks in the record's order, one of a kind a row (LockedDoor, Exit
    /// and StairDoor in their cell's own row, Station and DocumentSource in their room's row; a seen EXIT or stair door
    /// within one cell of the plan's own glyph is skipped), then the stamps (rooms that hold a cell, by the south-west-most
    /// cell each holds, south to north, then west to east; bits in FrontRoomsPhoneStamp order), then the facing arrow first
    /// in the current room's row. Rows keep the order they first appear in, and so the rooms' rows give way and draw in it.
    /// Last, each room's row lists its room's own cells' rows, the only ones it may take in (Join).</summary>
    static void BuildRows(FrontRoomsPhoneFloorRecord f, bool hasCur, GridCoord cur, int arrow)
    {
        itemCount = 0;
        rowCount = 0;
        cellRowOf.Clear();
        roomRowOf.Clear();
        for (var i = 0; i < f.Marks.Count; i++)
        {
            var m = f.Marks[i];
            if (m.kind == FrontRoomsPhoneMark.Exit && Beside(f.Exits, m.cell)) continue;
            if (m.kind == FrontRoomsPhoneMark.StairDoor && Beside(f.Stairs, m.cell)) continue;
            var icon = MarkIcon(m.kind);
            var r = AddRow(f, m.cell, AtSpot(m.kind));
            if (HasMark(r, icon)) continue;
            AddItem(r, ItemMark, icon, default(FrontRoomsPhoneStamp), false);
        }
        // A room that holds no cell is not known (Row.Known): map_view leaves its stamps out, so it takes no place here.
        stampRooms.Clear();
        stampCells.Clear();
        foreach (var pair in f.Stamps)
        {
            GridCoord at;
            if ((pair.Value & 15) == 0 || !SouthWestCell(f, pair.Key, out at)) continue;
            stampRooms.Add(pair.Key);
            stampCells.Add(at);
        }
        // By that cell in cell order, by insertion: a handful of rooms, and List.Sort with a comparer allocates on some
        // runtimes. A cell is one room's, so no two rooms tie.
        for (var i = 1; i < stampRooms.Count; i++)
        {
            var key = stampRooms[i];
            var at = stampCells[i];
            var j = i - 1;
            for (; j >= 0 && CompareCells(stampCells[j], at) > 0; j--)
            {
                stampRooms[j + 1] = stampRooms[j];
                stampCells[j + 1] = stampCells[j];
            }
            stampRooms[j + 1] = key;
            stampCells[j + 1] = at;
        }
        for (var i = 0; i < stampRooms.Count; i++)
        {
            var room = stampRooms[i];
            var mask = f.Stamps[room];
            for (var s = 0; s < 4; s++)
            {
                if ((mask & (1 << s)) == 0) continue;
                AddItem(AddRow(f, room, false), ItemStamp, StampIcons[s], (FrontRoomsPhoneStamp)s, false);
            }
        }
        // PHONE MAP ARROW: only with the current room lit, so only on the player's floor (spec 7.4; F22).
        if (hasCur && arrow >= 0 && arrow < ArrowIcons.Length)
            AddItem(AddRow(f, cur, false), ItemArrow, ArrowIcons[arrow], default(FrontRoomsPhoneStamp), true);
        // Back to front, so each list runs in rows' order.
        for (var q = rowCount - 1; q >= 0; q--)
        {
            int r;
            if (!rows[q].AtCell || !rows[q].Owned || !roomRowOf.TryGetValue(rows[q].Owner, out r)) continue;
            rows[q].NextCellRow = rows[r].CellRows;
            rows[r].CellRows = q;
        }
    }

    /// <summary>map_view's layout(): row r's items centred on dot (x0, y0), 3 dots apart, from floor(x0 - width / 2), each
    /// from floor(y0 - h / 2); a stamp's box is its glyph and 2 dots a side.</summary>
    static void LayOut(int r, double x0, double y0)
    {
        int total = 0, count = 0;
        for (var e = rows[r].First; e >= 0; e = items[e].Next)
        {
            var bits = items[e].Bits;
            if (bits == null) continue;
            total += bits.W + (items[e].Kind == ItemStamp ? 4 : 0);
            count++;
        }
        if (count == 0) return;
        var x = (int)Math.Floor(x0 - (total + 3 * (count - 1)) / 2.0);
        for (var e = rows[r].First; e >= 0; e = items[e].Next)
        {
            var bits = items[e].Bits;
            if (bits == null) continue;
            var pad = items[e].Kind == ItemStamp ? 4 : 0;
            items[e].W = bits.W + pad;
            items[e].H = bits.H + pad;
            items[e].X = x;
            items[e].Y = (int)Math.Floor(y0 - items[e].H / 2.0);
            x += items[e].W + 3;
        }
    }

    /// <summary>Cell's row q's items as laid out into the ink, with its cell's room.</summary>
    static void AddInk(int q)
    {
        rows[q].InkFirst = inkCount;
        for (var e = rows[q].First; e >= 0; e = items[e].Next)
        {
            if (items[e].Bits == null) continue;
            if (inkCount == ink.Length) Array.Resize(ref ink, 2 * inkCount);
            ink[inkCount++] = new Ink
            {
                X = items[e].X, Y = items[e].Y, W = items[e].W, H = items[e].H, Owned = rows[q].Owned, Owner = rows[q].Owner,
            };
        }
        rows[q].InkCount = inkCount - rows[q].InkFirst;
    }

    /// <summary>map_view's touches(): a box (ax, ay, aw, ah) grown by 1 on every side (an item's halo or clear ring) meets
    /// the ink box (x, y, w, h).</summary>
    static bool Meets(int ax, int ay, int aw, int ah, int x, int y, int w, int h) =>
        ax - 1 < x + w && x < ax + aw + 1 && ay - 1 < y + h && y < ay + ah + 1;

    /// <summary>One round of row r's search begins: the sizes of its items that draw, in its order (curW, curH), and the
    /// ink it can meet at a move whose point is in its room's box (minx..maxx by miny..maxy, in cells), kept in near and
    /// mine: whatever meets the dots rx0..rx1 by ry0..ry1, which hold the row's items and halos at any such move with a
    /// dot to spare each way. Touches asks all the ink instead at any move where the row is not inside them (a room whose
    /// record and cells' list disagree) or its box came out inside out (dots past the int range wrap, a huge Cell), so
    /// this region only makes the search quick, never decides it.</summary>
    static void Gather(int r, GridCoord room, int ox, int oy, int cell, int minx, int maxx, int miny, int maxy)
    {
        curCount = curTotal = 0;
        int hmin = int.MaxValue, hmax = 0;
        for (var e = rows[r].First; e >= 0; e = items[e].Next)
        {
            var bits = items[e].Bits;
            if (bits == null) continue;
            if (curCount == curW.Length)
            {
                Array.Resize(ref curW, 2 * curCount);
                Array.Resize(ref curH, 2 * curCount);
                Array.Resize(ref curX, 2 * curCount);
                Array.Resize(ref curY, 2 * curCount);
            }
            var pad = items[e].Kind == ItemStamp ? 4 : 0;
            curW[curCount] = bits.W + pad;
            curH[curCount] = bits.H + pad;
            curTotal += bits.W + pad;
            hmin = Math.Min(hmin, bits.H + pad);
            hmax = Math.Max(hmax, bits.H + pad);
            curCount++;
        }
        nearCount = mineCount = 0;
        if (curCount == 0) return;
        var span = curTotal + 3 * (curCount - 1);
        rx0 = (int)Math.Floor(ox + (double)minx * cell - span / 2.0) - 2;
        rx1 = (int)Math.Floor(ox + (maxx + 1.0) * cell - span / 2.0) + span + 2;
        ry0 = (int)Math.Floor(oy - (maxy + 1.0) * cell - hmax / 2.0) - 2;
        ry1 = (int)Math.Floor(oy - (double)miny * cell - hmin / 2.0) + hmax + 2;
        for (var k = 0; k < things.Count; k += 4)
        {
            int x = things[k], y = things[k + 1], w = things[k + 2], h = things[k + 3];
            if (rx0 < x + w && x < rx1 && ry0 < y + h && y < ry1) Keep(ref near, ref nearCount, x, y, w, h);
        }
        for (var e = 0; e < inkCount; e++)
        {
            if (ink[e].Gone) continue;
            int x = ink[e].X, y = ink[e].Y, w = ink[e].W, h = ink[e].H;
            if (rx0 >= x + w || x >= rx1 || ry0 >= y + h || y >= ry1) continue;
            if (ink[e].Owned && ink[e].Owner == room) Keep(ref mine, ref mineCount, x, y, w, h);
            else Keep(ref near, ref nearCount, x, y, w, h);
        }
    }

    static void Keep(ref Ink[] list, ref int count, int x, int y, int w, int h)
    {
        if (count == list.Length) Array.Resize(ref list, 2 * count);
        list[count].X = x;
        list[count].Y = y;
        list[count].W = w;
        list[count].H = h;
        count++;
    }

    /// <summary>map_view's layout() of this round's row (LayOut's arithmetic) into curX and curY, centred on dot (x0, y0),
    /// and the box its items and their halos cover, ux0..ux1 by uy0..uy1.</summary>
    static void PlaceRow(double x0, double y0)
    {
        if (curCount == 0) return;
        var x = (int)Math.Floor(x0 - (curTotal + 3 * (curCount - 1)) / 2.0);
        uy0 = int.MaxValue;
        uy1 = int.MinValue;
        for (var k = 0; k < curCount; k++)
        {
            curX[k] = x;
            curY[k] = (int)Math.Floor(y0 - curH[k] / 2.0);
            if (curY[k] - 1 < uy0) uy0 = curY[k] - 1;
            if (curY[k] + curH[k] + 1 > uy1) uy1 = curY[k] + curH[k] + 1;
            x += curW[k] + 3;
        }
        // Widths are never negative, so the items run left to right and ux0 <= ux1, unless the dots pass the int range:
        // the sums wrap, and the box comes out inside out (Touches then asks all the ink).
        ux0 = curX[0] - 1;
        ux1 = curX[curCount - 1] + curW[curCount - 1] + 1;
    }

    /// <summary>The row as PlaceRow put it meets ink that stands on a cell: with <paramref name="own"/>, an item of the
    /// room's own cells' rows still standing; else the plan's glyphs or an item of any other cell's row still standing.
    /// rows_yield's first pass wants neither, its second only the latter.</summary>
    static bool Touches(bool own, GridCoord room)
    {
        if (curCount == 0) return false;
        // A box inside out (its dots wrapped past the int range) or not inside the gathered region: ask all the ink.
        if (ux1 < ux0 || uy1 < uy0 || ux0 < rx0 || ux1 > rx1 || uy0 < ry0 || uy1 > ry1) return TouchesAny(own, room);
        // With the box the right way round no item's x edge wrapped (a wrap turns it inside out), and an item whose y
        // edge wrapped meets nothing; so an ink box that meets an item meets the box, lies in rx0..ry1 and was gathered.
        var list = own ? mine : near;
        var n = own ? mineCount : nearCount;
        for (var c = 0; c < n; c++)
        {
            int x = list[c].X, y = list[c].Y, w = list[c].W, h = list[c].H;
            if (ux0 >= x + w || x >= ux1 || uy0 >= y + h || y >= uy1) continue;
            if (PlacedMeets(x, y, w, h)) return true;
        }
        return false;
    }

    /// <summary>Touches against all the ink.</summary>
    static bool TouchesAny(bool own, GridCoord room)
    {
        if (!own)
            for (var k = 0; k < things.Count; k += 4)
                if (PlacedMeets(things[k], things[k + 1], things[k + 2], things[k + 3])) return true;
        for (var e = 0; e < inkCount; e++)
            if (!ink[e].Gone && (ink[e].Owned && ink[e].Owner == room) == own && PlacedMeets(ink[e].X, ink[e].Y, ink[e].W, ink[e].H))
                return true;
        return false;
    }

    /// <summary>An item of the row as PlaceRow put it meets the ink box (x, y, w, h).</summary>
    static bool PlacedMeets(int x, int y, int w, int h)
    {
        for (var k = 0; k < curCount; k++)
            if (Meets(curX[k], curY[k], curW[k], curH[k], x, y, w, h)) return true;
        return false;
    }

    /// <summary>Row r as laid out touches an item of row q.</summary>
    static bool RowsMeet(int r, int q)
    {
        for (var a = rows[r].First; a >= 0; a = items[a].Next)
        {
            if (items[a].Bits == null) continue;
            int ax = items[a].X, ay = items[a].Y, aw = items[a].W, ah = items[a].H;
            for (var b = rows[q].First; b >= 0; b = items[b].Next)
                if (items[b].Bits != null && Meets(ax, ay, aw, ah, items[b].X, items[b].Y, items[b].W, items[b].H)) return true;
        }
        return false;
    }

    /// <summary>rows_yield's inside(): every cell the point (px, py), in cells, touches is the room's. On each axis a value
    /// within 1e-9 of a cell line touches the cells on both sides of it, else the one it is in.</summary>
    static bool InRoom(FrontRoomsPhoneFloorRecord f, GridCoord room, double px, double py)
    {
        int xa, xb, ya, yb;
        Span(px, out xa, out xb);
        Span(py, out ya, out yb);
        for (var y = ya; y <= yb; y++)
            for (var x = xa; x <= xb; x++)
                if (!RoomAt(f, x, y, room)) return false;
        return true;
    }

    /// <summary>The record holds cell (x, y) and it is the room's: the record's own answer, from this draw's grid once
    /// built (BuildGrid).</summary>
    static bool RoomAt(FrontRoomsPhoneFloorRecord f, int x, int y, GridCoord room)
    {
        if (gridState == 0 && ++roomLooks > GridAfter) BuildGrid(f);
        if (gridState == 1)
        {
            if (x < gridX0 || x > gridX1 || y < gridY0 || y > gridY1) return false;
            var i = (y - gridY0) * gridW + (x - gridX0);
            return gridSeen[i] == gridDraw && gridRoom[i] == room;
        }
        FrontRoomsPhoneCell at;
        return f.Cells.TryGetValue(new GridCoord(x, y), out at) && at.room == room;
    }

    /// <summary>Every cell of the record into the grid, marked as this draw's (gridState 1); an extent of more than GridCap
    /// cells keeps asking the record (gridState 2).</summary>
    static void BuildGrid(FrontRoomsPhoneFloorRecord f)
    {
        long w = (long)gridX1 - gridX0 + 1, h = (long)gridY1 - gridY0 + 1;
        if (w > GridCap || h > GridCap || w * h > GridCap)
        {
            gridState = 2;
            return;
        }
        var n = (int)(w * h);
        if (gridRoom == null || gridRoom.Length < n)
        {
            var size = Math.Max(n, gridRoom == null ? 0 : Math.Min(GridCap, 2 * gridRoom.Length));
            gridRoom = new GridCoord[size];
            gridSeen = new int[size];
            gridDraw = 0;
        }
        if (++gridDraw == int.MaxValue)
        {
            Array.Clear(gridSeen, 0, gridSeen.Length);
            gridDraw = 1;
        }
        gridW = (int)w;
        foreach (var pair in f.Cells)
        {
            var i = (pair.Key.y - gridY0) * gridW + (pair.Key.x - gridX0);
            gridRoom[i] = pair.Value.room;
            gridSeen[i] = gridDraw;
        }
        gridState = 1;
    }

    /// <summary>The cells a value touches on one axis, a to b: round(p) - 1 and round(p) on a cell line, else floor(p).</summary>
    static void Span(double p, out int a, out int b)
    {
        var line = Math.Round(p, MidpointRounding.ToEven);
        if (Math.Abs(p - line) < 1e-9)
        {
            b = (int)line;
            a = b - 1;
        }
        else a = b = (int)Math.Floor(p);
    }

    /// <summary>The places table up to radius half cells on each axis, in rows_yield's order of (i, j), j north: by i² + j²,
    /// then |i|, then -j (up before down), then i (left before right); (0, 0) first. Its order restricted to a room's box
    /// is the room's own order, so one table serves every room. Built on the first need and again only for a larger room
    /// than any before; each key holds its (i, j), so a sort of the keys alone orders the moves.</summary>
    static void EnsurePlaces(int radius)
    {
        if (radius <= placeRadius) return;
        radius = Math.Min(PlaceCap, Math.Max(radius, Math.Max(32, 2 * placeRadius)));
        var side = 2 * radius + 1;
        var keys = new long[side * side];
        var n = 0;
        for (var j = -radius; j <= radius; j++)
            for (var i = -radius; i <= radius; i++)
                keys[n++] = (((long)(i * i + j * j) * (radius + 1) + Math.Abs(i)) * side + (radius - j)) * side + (i + radius);
        Array.Sort(keys);
        placeI = new short[n];
        placeJ = new short[n];
        for (var k = 0; k < n; k++)
        {
            placeI[k] = (short)(keys[k] % side - radius);
            placeJ[k] = (short)(radius - keys[k] / side % side);
        }
        placeRadius = radius;
    }

    /// <summary>rows_yield (spec 7.4; 12-04, VL523): a room's row may stand anywhere in its room, a thing on a cell only on
    /// its cell. The row tries its moves in half cells, i in -2sx..2sx and j in -2sy..2sy (sx, sy its room's box in cells),
    /// nearest first, keeping only those whose point is inside the room, and stands at the first where it touches nothing
    /// that stands on a cell (the plan's glyphs and the cells' rows); failing that, at the first where it touches nothing of
    /// another room's; failing both, on its centre. In either fallback the room's own cells' rows it touches join it, and
    /// it is placed again, until it touches none. Rooms' rows do not give way to each other.
    /// Both passes try the same moves in the same order, so one walk finds both answers: the first move clear of all
    /// (the first pass's) and the first clear of other rooms' (the second's, which stands only when there is no first).
    /// The first round walks the table and lists the moves inside the room for the rounds after a join.</summary>
    static void GiveWay(FrontRoomsPhoneFloorRecord f, int r, int ox, int oy, int cell)
    {
        var room = rows[r].Key;
        double cx = rows[r].Cx, cy = rows[r].Cy;
        var cells = f.CellsOfRoom(room);
        int minx = int.MaxValue, maxx = int.MinValue, miny = int.MaxValue, maxy = int.MinValue;
        for (var i = 0; i < cells.Count; i++)
        {
            var k = cells[i];
            if (k.x < minx) minx = k.x;
            if (k.x > maxx) maxx = k.x;
            if (k.y < miny) miny = k.y;
            if (k.y > maxy) maxy = k.y;
        }
        int hx = Math.Min(2 * (maxx - minx + 1), PlaceCap), hy = Math.Min(2 * (maxy - miny + 1), PlaceCap);
        EnsurePlaces(Math.Max(hx, hy));
        // The table runs nearest first: past this no move lies in the room's box.
        var far = hx * hx + hy * hy;
        var listed = -1;
        for (var round = 0; round <= rowCount; round++)
        {
            Gather(r, room, ox, oy, cell, minx, maxx, miny, maxy);
            int clear = -1, others = -1;
            if (listed < 0)
            {
                listed = 0;
                for (var p = 0; p < placeI.Length; p++)
                {
                    int i = placeI[p], j = placeJ[p];
                    if (i * i + j * j > far) break;
                    if (i < -hx || i > hx || j < -hy || j > hy) continue;
                    if (!InRoom(f, room, cx + i * .5, cy + j * .5)) continue;
                    if (listed == fits.Length) Array.Resize(ref fits, 2 * listed);
                    fits[listed++] = p;
                    if (!Clear(p, cx, cy, ox, oy, cell, room, ref others)) continue;
                    clear = p;
                    break;
                }
            }
            else
                for (var v = 0; v < listed; v++)
                    if (Clear(fits[v], cx, cy, ox, oy, cell, room, ref others))
                    {
                        clear = fits[v];
                        break;
                    }
            // Where it stands: the first pass's move; else the second's, taking in what it touches; else its centre.
            var pick = clear >= 0 ? clear : others;
            int mi = 0, mj = 0;
            if (pick >= 0)
            {
                mi = placeI[pick];
                mj = placeJ[pick];
                double px = cx + mi * .5, py = cy + mj * .5;
                LayOut(r, ox + px * cell, oy - py * cell);
            }
            else LayOut(r, ox + cx * cell, oy - cy * cell);
            rows[r].MoveI = mi;
            rows[r].MoveJ = mj;
            if (clear >= 0 || !Join(r)) return;
        }
    }

    /// <summary>Row r at move p of the table: true when it touches nothing that stands on a cell; else others takes p if it
    /// is the first move to touch nothing of another room's.</summary>
    static bool Clear(int p, double cx, double cy, int ox, int oy, int cell, GridCoord room, ref int others)
    {
        int i = placeI[p], j = placeJ[p];
        double px = cx + i * .5, py = cy + j * .5;
        PlaceRow(ox + px * cell, oy - py * cell);
        if (Touches(false, room)) return false;
        if (others < 0) others = p;
        return !Touches(true, room);
    }

    /// <summary>The room's own cells' rows that row r as laid out touches join it: their marks go after its arrow and marks
    /// and before its stamps, in the cells' rows' order, one of a kind, and those rows draw no more (nor count as ink).
    /// False when it touches none.</summary>
    static bool Join(int r)
    {
        joining.Clear();
        for (var q = rows[r].CellRows; q >= 0; q = rows[q].NextCellRow)
            if (!rows[q].Gone && RowsMeet(r, q)) joining.Add(q);
        if (joining.Count == 0) return false;
        for (var n = 0; n < joining.Count; n++)
        {
            var q = joining[n];
            var e = rows[q].First;
            rows[q].First = -1;
            while (e >= 0)
            {
                var next = items[e].Next;
                if (items[e].Kind != ItemMark || !HasMark(r, items[e].Icon))
                {
                    items[e].Row = r;
                    BeforeStamps(r, e);
                }
                e = next;
            }
            rows[q].Gone = true;
            for (var k = rows[q].InkFirst; k < rows[q].InkFirst + rows[q].InkCount; k++) ink[k].Gone = true;
        }
        return true;
    }

    /// <summary>Item e into row r just before its first stamp (after its arrow and marks), or at its end.</summary>
    static void BeforeStamps(int r, int e)
    {
        int before = -1, s = rows[r].First;
        while (s >= 0 && items[s].Kind != ItemStamp)
        {
            before = s;
            s = items[s].Next;
        }
        items[e].Next = s;
        if (before < 0) rows[r].First = e;
        else items[before].Next = e;
    }

    /// <summary>map_view's draw_row(): row r's items in their boxes as laid out, each inverting where its middle is in the
    /// lit room: a mark or the arrow as its 7 x 7 glyph in a 1-dot clear halo; a stamp as an inverse tile of its glyph plus
    /// 2 dots a side in a 1-dot clear ring, its tag where it is drawn (clipped to the area), the last drawn first. An item
    /// wholly off the area, its halo or ring too, is skipped: the canvas clips to the area, so it would set no dot, and
    /// its tile no tag.</summary>
    static void DrawRow(FrontRoomsPhoneCanvas c, int r, int ax0, int ay0, int ax1, int ay1, Result result)
    {
        for (var e = rows[r].First; e >= 0; e = items[e].Next)
        {
            var bits = items[e].Bits;
            if (bits == null) continue;
            // The lost blink's off half: the arrow's slot stays, empty (spec 7.4).
            if (items[e].Kind == ItemArrow && arrowOff) continue;
            int x = items[e].X, y = items[e].Y, wd = items[e].W, bh = items[e].H;
            if (x + wd + 1 <= ax0 || x - 1 >= ax1 || y + bh + 1 <= ay0 || y - 1 >= ay1) continue;
            var v = InkAt(x + wd / 2, y + bh / 2);
            if (items[e].Kind == ItemStamp)
            {
                c.Rect(x - 1, y - 1, wd + 2, bh + 2, 1 - v);
                c.Rect(x, y, wd, bh, v);
                c.Blit(bits, x + 2, y + 2, 1 - v);
                int tx0 = Math.Max(x, ax0), ty0 = Math.Max(y, ay0), tx1 = Math.Min(x + wd, ax1), ty1 = Math.Min(y + bh, ay1);
                if (tx0 < tx1 && ty0 < ty1)
                    result.Tags.Insert(0, new Tag { X = tx0, Y = ty0, W = tx1 - tx0, H = ty1 - ty0, Room = rows[r].Key, Stamp = items[e].Stamp });
            }
            else c.Blit(bits, x, y, v, 1);
        }
    }

    // ------------------------------------------------------------------ PlanGarbled

    /// <summary>map_view's garble: the area cut into bands of cell + cell // 2 rows from its top (7 / 12 / 18 at zoom 5 / 8
    /// / 12), band i rolled right by shifts[i % 10] cells, wrapping within the area's width (np.roll); the fifth band
    /// (index 4) shows the rows two bands above it. Every value moves, the walked rooms' pattern too.</summary>
    static void Garble(FrontRoomsPhoneCanvas c, int h, int cell, int ax0, int ay0, int ax1, int ay1)
    {
        int rw = ax1 - ax0, rh = ay1 - ay0;
        if (rw <= 0 || rh <= 0) return;
        if (garbleCopy == null) garbleCopy = new byte[W * H];
        // The map draws whole dots only (no text in its area), so a dot's value is its top-left half-dot's on a CJK screen.
        for (var y = 0; y < rh; y++)
            for (var x = 0; x < rw; x++)
                garbleCopy[y * rw + x] = (byte)c.At(ax0 + x, ay0 + y);
        var band = cell + cell / 2;
        for (int k0 = 0, i = 0; k0 < h; k0 += band, i++)
        {
            var rows = Math.Min(band, rh - k0);
            if (rows <= 0) break;
            var source = i == 4 ? Math.Max(0, k0 - 2 * band) : k0;
            var shift = GarbleShifts[i % GarbleShifts.Length] * cell;
            for (var r = 0; r < rows; r++)
            {
                var row = (source + r) * rw;
                for (var x = 0; x < rw; x++)
                    c.Dot(ax0 + x, ay0 + k0 + r, garbleCopy[row + FrontRoomsPhoneCanvas.Mod(x - shift, rw)]);
            }
        }
    }
}
