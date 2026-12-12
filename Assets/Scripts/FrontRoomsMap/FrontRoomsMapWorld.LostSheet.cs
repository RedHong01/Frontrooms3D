using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// C, an evacuation plan of where you are (20_design.md section 8; Red 2026-11-12 21:26 PST "C+D"; MAP_GENERATION.md "Lost-player
/// help"): the map's accessors for the live sheet and the input it hands 游戏视觉's FrontRoomsEgressSheet.Hang (API_FOR_MAP.md
/// section 2, filled field by field as design.txt 2.7 says). Read only: nothing here builds, shifts or generates a chunk (a side
/// toward a chunk not built is the seed's border rule, FrontRoomsWayfinding.FrontierEdgeOf). ChunkBuiltAt is the one new event
/// (raised by Build once a chunk is registered), so a seen sheet hangs again when its wall's chunk comes back at the same revision.
/// v2 (20_design.md section 10 item 3): the lost sheet's own input, LostSheetInput, ends the route at a key door when the goal is
/// not reached inside the window (EndAtKeyDoor); EgressInput, which the office terminals' FLOOR PLAN page also reads, is unchanged.
/// v3 (the game visual line's composition, 2026-12-11): the lost sheet's window moves, same size and turn (LostSheetWindow), so
/// YOU ARE HERE, SheetReaderInset cells in from every edge, and the goal fit when they can, else the longest run of the route
/// does (and with it the farthest key door any window could show). The field's dead end never moves it, and a moved window that
/// would end the route short of its edge with no door is not taken (LostSheetInput keeps the centred one and its MATCH LINE).
/// EgressInput keeps WindowFor's centred window.
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    /// <summary>A chunk was built and registered (its objects, doors and windows stand). The live sheet's snapshots listen.</summary>
    public event Action<GridCoord> ChunkBuiltAt;

    void RaiseChunkBuiltAt(GridCoord coord)
    {
        if (ChunkBuiltAt == null) return;
        foreach (Action<GridCoord> handler in ChunkBuiltAt.GetInvocationList())
        {
            try { handler(coord); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    /// <summary>The chunk that builds the edge between two side-by-side cells: the west / south cell's (a chunk builds its cells'
    /// east and north edges, BuildInto). A sheet on that wall is parented to its root, so it goes with the wall.</summary>
    public static GridCoord WallOwnerChunk(GridCoord a, GridCoord b)
    {
        var lo = b.x < a.x || b.y < a.y ? b : a;
        return MapGrid.ChunkOf(lo);
    }

    /// <summary>The generated chunk's data revision (a revisit shift raises it), or -1 when it was never generated.</summary>
    public int ChunkRevisionOf(GridCoord chunk) => Cache != null && Cache.TryGetGenerated(chunk, out var data) ? data.revision : -1;

    /// <summary>An arch's opening on the edge: centre and width in metres from the edge's west / south end (ArchOpening, the
    /// carve's authored spans first). False for anything but two side-by-side cells.</summary>
    public bool ArchSpan(GridCoord a, GridCoord b, out float at, out float width)
    {
        at = width = 0f;
        if (Cache == null || Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1) return false;
        var lo = b.x < a.x || b.y < a.y ? b : a;
        var north = a.x == b.x;
        ArchOpening(lo, north, out width, out at);
        return true;
    }

    /// <summary>A door's hinge at the edge's high end (the north jamb of an east edge, the east jamb of a north edge), as BuildEdge
    /// hangs it: body doors alternate their jambs by cell parity (BodyDoorReverseHinge), the EXIT keeps the low end.</summary>
    public bool DoorHingeHigh(GridCoord a, GridCoord b)
    {
        var lo = b.x < a.x || b.y < a.y ? b : a;
        var hi = lo == a ? b : a;
        return BodyDoors && !IsExitEdge(lo, hi) && BodyDoorReverseHinge(lo, hi);
    }

    /// <summary>Door.swing for the edge: the built door's, else the side it was left on, else its seed side (FixedSwing).</summary>
    public float DoorSwingOf(GridCoord a, GridCoord b)
    {
        var door = DoorBetween(a, b);
        if (door != null) return door.swing;
        return doorSides.TryGetValue(EdgeId(a, b), out var side) ? side : FixedSwing(a, b);
    }

    /// <summary>The egress sheet's door bits in map terms (FrontRoomsEgressSheet.DoorHingeHigh | DoorSwingHigh), the same from both cells:
    /// swing +1 sends an east edge's leaf west and a north edge's leaf north.</summary>
    public byte EgressDoorBits(GridCoord a, GridCoord b)
    {
        var east = a.y == b.y;
        var swing = DoorSwingOf(a, b);
        var bits = 0;
        if (DoorHingeHigh(a, b)) bits |= 1;
        if (east ? swing < 0f : swing > 0f) bits |= 2;
        return (byte)bits;
    }

    /// <summary>A pane of glass (the map's windows): never an occluder for the sheet's out-of-sight test.</summary>
    public bool IsWindowCollider(Collider c) => c != null && windowByCollider.ContainsKey(c);

    /// <summary>A room of the chunk is still queued or being furnished (a sheet waits until its room is dressed).</summary>
    public bool RoomDressPending(GridCoord chunk)
    {
        if (currentJob != null && currentRoom.data != null && currentRoom.data.coord == chunk) return true;
        foreach (var job in dressQueue)
            if (job.data != null && job.data.coord == chunk) return true;
        return false;
    }

    /// <summary>The cell lies in a module room (hand-authored walls and props): no live sheet there. Reads generated chunks only.</summary>
    public bool InModuleRoom(GridCoord cell)
    {
        if (Cache == null || !Cache.TryGetGenerated(MapGrid.ChunkOf(cell), out var data)) return false;
        var o = data.Origin;
        for (var r = data.rooms.Length - 1; r >= 0; r--)
            if (data.rooms[r].Contains(cell.x - o.x, cell.y - o.y)) return data.ModuleOf(r) != null;
        return false;
    }

    /// <summary>The edge as the sheet draws it: as built where both cells' chunks stand; toward a chunk not built the seed's border
    /// rule (never generates it); Wall between two chunks not built (not drawn).</summary>
    public EdgeKind SheetEdge(GridCoord a, GridCoord b)
    {
        var ba = IsChunkBuiltAt(a);
        var bb = IsChunkBuiltAt(b);
        if (ba && bb) return EffectiveEdge(a, b);
        if (ba) return FrontRoomsWayfinding.FrontierEdgeOf(Cache, a, b);
        if (bb) return FrontRoomsWayfinding.FrontierEdgeOf(Cache, b, a);
        return EdgeKind.Wall;
    }

    /// <summary>A shut door locked against the player stepping from a (the route field's rule): no way in for a sheet's room.</summary>
    public bool LockedAgainstPlayer(GridCoord from, GridCoord to)
    {
        var door = DoorBetween(from, to);
        return door != null && !door.open && !door.broken && LockedByRule(door) && !IsUnlockedForTools(door) && !HoldsKeyAt(from);
    }

    /// <summary>The live map as the wall rule reads it (FrontRoomsLostSheet.ICells), with the calm route of `way` (null: every cell routed).</summary>
    public sealed class SheetCells : FrontRoomsLostSheet.ICells
    {
        readonly FrontRoomsMapWorld map;
        readonly FrontRoomsWayfinding way;

        public SheetCells(FrontRoomsMapWorld map, FrontRoomsWayfinding way)
        {
            this.map = map;
            this.way = way;
        }

        public int Seed => map.Cache != null ? map.Cache.Generator.Seed : 0;
        public bool IsBuilt(GridCoord c) => map.IsBuilt(c);
        public EdgeKind Edge(GridCoord a, GridCoord b) => map.SheetEdge(a, b);

        public bool Passable(GridCoord a, GridCoord b)
        {
            if (!map.IsChunkBuiltAt(a) || !map.IsChunkBuiltAt(b)) return false;
            switch (map.EffectiveEdge(a, b))
            {
                case EdgeKind.Open:
                case EdgeKind.Arch:
                    return true;
                case EdgeKind.Door:
                    return !map.IsExitEdge(a, b) && !map.LockedAgainstPlayer(a, b);
                default:
                    return false;
            }
        }

        public string Excluded(GridCoord c)
        {
            if (map.InStation(c)) return "the station";
            if (map.InExitArea(c)) return "the EXIT";
            if (map.InStartArea(c)) return "the start area";
            if (map.IsPoolCell(c)) return "a pool";
            if (map.InModuleRoom(c)) return "a module room";
            return null;
        }

        public void Room(GridCoord c, List<GridCoord> into) => FrontRoomsWayfinding.RoomSet(map, c, into);

        public Vector2 Crossing(GridCoord a, GridCoord b)
        {
            var p = map.transform.InverseTransformPoint(map.CrossingPoint(a, b));
            return new Vector2(p.x, p.z);
        }

        public bool Opening(GridCoord a, GridCoord b, out float from, out float to)
        {
            var cs = MapGrid.CellSize;
            switch (map.SheetEdge(a, b))
            {
                case EdgeKind.Arch:
                    if (map.ArchSpan(a, b, out var at, out var width)) { from = at - width * .5f; to = at + width * .5f; return true; }
                    break;
                case EdgeKind.Door:
                    from = cs * .5f - ModuleUnits.DoorWidth * .5f;
                    to = cs * .5f + ModuleUnits.DoorWidth * .5f;
                    return true;
                case EdgeKind.Window:
                    from = cs * .5f - ModuleUnits.WindowWidth * .5f;
                    to = cs * .5f + ModuleUnits.WindowWidth * .5f;
                    return true;
            }
            from = 0f;
            to = cs;
            return false;
        }

        public bool HingeHigh(GridCoord a, GridCoord b) => map.DoorHingeHigh(a, b);

        public bool Routed(GridCoord c)
        {
            if (way == null) return true;
            if (way.Route(c, out _)) return true;
            return way.TryGetTarget(out var t, out _) && t == c;
        }
    }

    /// <summary>
    /// 游戏视觉's input for a sheet on side `wallDir` of `sheetCell` (API_FOR_MAP.md section 2; design.txt 2.7): the 15 x 9 window
    /// round the reader (WindowFor) with every cell's four edges as the map stores them (shown: built, or X1 / X2 while X's chunk
    /// stands; edges toward a chunk not built by the seed's border rule; door bits in map terms; arch spans), the calm route from
    /// the reader's cell to the goal or the first cell outside the window, the goal (the station's TV, else N), the EXIT, the floor.
    /// </summary>
    public FrontRoomsEgressSheet.Input EgressInput(GridCoord sheetCell, int wallDir, float along, FrontRoomsWayfinding way, int floor) =>
        SheetInputOver(FrontRoomsEgressSheet.WindowFor(sheetCell, wallDir), sheetCell, wallDir, along, way, floor);

    // EgressInput's fill over a given window `rect` (EgressInput: WindowFor's, centred on the reader; the lost sheet: LostSheetWindow's):
    // every cell's four edges, the calm route from the reader's cell by the field's own steps to the goal, RouteMax cells, or the first
    // cell outside rect, the goal, the EXIT, the floor. One fill, so the office terminals' page and the lost sheet read the map alike.
    FrontRoomsEgressSheet.Input SheetInputOver(RectInt rect, GridCoord sheetCell, int wallDir, float along, FrontRoomsWayfinding way, int floor)
    {
        FrontRoomsLostSheet.Pose(transform, sheetCell, wallDir, along, out var position, out var rotation);
        var input = new FrontRoomsEgressSheet.Input
        {
            min = new GridCoord(rect.xMin, rect.yMin), width = rect.width, height = rect.height,
            cells = new FrontRoomsEgressSheet.Cell[rect.width * rect.height],
            sheetCell = sheetCell, wallDir = wallDir, along = along,
            position = position, rotation = rotation, glowCell = sheetCell,
            exitCell = ExitCell, exitStair = ExitIsStair, exitLocked = ExitLocked,
            floor = floor, stationFloor = FloorHasStation && ExitLocked,
            sheet = 0, matchSheet = 0,
        };
        for (var j = 0; j < rect.height; j++)
        for (var i = 0; i < rect.width; i++)
        {
            var c = new GridCoord(rect.xMin + i, rect.yMin + j);
            var cell = new FrontRoomsEgressSheet.Cell();
            var shown = IsBuilt(c) || (InExitArea(c) && IsChunkBuiltAt(c));
            cell.flags = shown ? FrontRoomsEgressSheet.CellShown : (byte)0;
            if (IsChunkBuiltAt(c))
            {
                cell.east = SheetSide(c, new GridCoord(c.x + 1, c.y));
                cell.north = SheetSide(c, new GridCoord(c.x, c.y + 1));
                cell.west = SheetSide(c, new GridCoord(c.x - 1, c.y));
                cell.south = SheetSide(c, new GridCoord(c.x, c.y - 1));
            }
            else cell.east.kind = cell.north.kind = cell.west.kind = cell.south.kind = EdgeKind.Wall;
            input.cells[i + j * rect.width] = cell;
        }
        var path = new List<GridCoord> { sheetCell };
        GridCoord target = default;
        var isStation = false;
        var hasTarget = way != null && way.TryGetTarget(out target, out isStation);
        if (hasTarget)
        {
            var at = sheetCell;
            while (path.Count < FrontRoomsLostSheet.RouteMax && at != target && way.Route(at, out var d))
            {
                at = new GridCoord(at.x + FrontRoomsWayfinding.DirX[d], at.y + FrontRoomsWayfinding.DirY[d]);
                path.Add(at);
                if (!rect.Contains(new Vector2Int(at.x, at.y))) break;
            }
            input.goal = isStation ? FrontRoomsEgressSheet.GoalKind.Station : FrontRoomsEgressSheet.GoalKind.Exit;
            input.goalCell = target;
        }
        else input.goal = FrontRoomsEgressSheet.GoalKind.None;
        input.route = path.ToArray();
        input.routeCount = path.Count;
        return input;
    }

    /// <summary>
    /// The lost sheet keeps at least this many cells between the reader's cell and each edge of its window (the game visual line's
    /// N, 2026-12-11): YOU ARE HERE's ring, its halo and its label's keep-off stay on the plan on every side, the label taking the
    /// side that is free (their PlaceNear). At 15 x 9 the reader's cell is the 3rd to the 13th across and the 3rd to the 7th deep.
    /// </summary>
    public const int SheetReaderInset = 2;

    /// <summary>
    /// The lost sheet's window (the game visual line's composition, 2026-12-11; Red 2026-12-09: YOU ARE HERE and the goal, or the next
    /// key door on the way, both on the plan): WindowFor's size and turn, so up stays the reader's facing, with only its min moved,
    /// over every offset that keeps the reader's cell SheetReaderInset cells in from each edge. The calm route is walked once from the
    /// reader's cell, as EgressInput walks it but past the window (the field's own steps to the goal, RouteMax cells, or as far as the
    /// field leads), up to its last cell with a route of its own or the goal: the field's dead end (the unbuilt cell a frontier seed
    /// steps out into, where the field stops short of the goal) is no cell of that run, since holding it only ends the route in blank
    /// paper with no MATCH LINE (a door on the step into it is still on the sheet: its near cell is held). The offset is chosen by it:
    /// 1. when some offsets hold every cell of the route up to and including the goal, the one of them nearest WindowFor's centred
    ///    min (the least shift);
    /// 2. else the offsets that hold the longest leading run of route cells (the way shown before the route first leaves the sheet),
    ///    the one of them nearest the centred min.
    /// Both come to one step: the longest run any offset holds (in case 1 all of it, to the goal), then the nearest offset holding it.
    /// The offsets that hold a run form a box (one interval per axis: the reader's inset and the run's extent), so the nearest is the
    /// centred min clamped into it axis by axis: the least shift on each axis at once (the same under |dx| + |dy| and dx^2 + dy^2)
    /// and the only offset that is, so no tie is ever left and nothing is drawn at random. The fixed tie-break, for the record (the MIT
    /// row's brute force over every offset applies it and counts that it never has to choose): the smaller min.y, then the smaller
    /// min.x. No goal or no route: the centred window. The chosen window holds every door of that run, so the door EndAtKeyDoor takes
    /// is the farthest any such window could show. Pure on the field: the same field gives the same window. A window that still holds
    /// the dead end (the run's extent can force it in) is set aside by LostSheetInput when the route would end there with no door.
    /// </summary>
    public static RectInt LostSheetWindow(GridCoord sheetCell, int wallDir, FrontRoomsWayfinding way)
    {
        var centred = FrontRoomsEgressSheet.WindowFor(sheetCell, wallDir);
        var w = centred.width;
        var h = centred.height;
        // the offsets (the window's min) that keep the reader's cell SheetReaderInset in from every edge; the centred min is one
        var x0 = sheetCell.x - (w - 1 - SheetReaderInset);
        var x1 = sheetCell.x - SheetReaderInset;
        var y0 = sheetCell.y - (h - 1 - SheetReaderInset);
        var y1 = sheetCell.y - SheetReaderInset;
        if (x0 > x1 || y0 > y1) return centred;
        if (way != null && way.TryGetTarget(out var target, out _))
        {
            // the run held so far and its extent: route[0], the reader's cell, is held by every offset in the box
            int lx = sheetCell.x, hx = sheetCell.x, ly = sheetCell.y, hy = sheetCell.y;
            var at = sheetCell;
            var count = 1;
            while (count < FrontRoomsLostSheet.RouteMax && at != target && way.Route(at, out var d))
            {
                var next = new GridCoord(at.x + FrontRoomsWayfinding.DirX[d], at.y + FrontRoomsWayfinding.DirY[d]);
                // the field's dead end (no route of its own and not the goal: the unbuilt cell a frontier seed steps out into) ends
                // the run before it, so it never drives the shift
                if (next != target && !way.Route(next, out _)) break;
                at = next;
                count++;
                var nlx = Mathf.Min(lx, at.x);
                var nhx = Mathf.Max(hx, at.x);
                var nly = Mathf.Min(ly, at.y);
                var nhy = Mathf.Max(hy, at.y);
                // the offsets that also hold this cell: min.x in [nhx - w + 1, nlx] and min.y in [nhy - h + 1, nly], inside the box
                var ax = Mathf.Max(x0, nhx - w + 1);
                var bx = Mathf.Min(x1, nlx);
                var ay = Mathf.Max(y0, nhy - h + 1);
                var by = Mathf.Min(y1, nly);
                // none: the longest run ends before this cell (every window the reader allows loses the route here)
                if (ax > bx || ay > by) break;
                x0 = ax;
                x1 = bx;
                y0 = ay;
                y1 = by;
                lx = nlx;
                hx = nhx;
                ly = nly;
                hy = nhy;
            }
        }
        return new RectInt(Mathf.Clamp(centred.xMin, x0, x1), Mathf.Clamp(centred.yMin, y0, y1), w, h);
    }

    /// <summary>
    /// The lost sheet's input (20_design.md section 10 item 3; Red 2026-12-09, all as recommended): EgressInput's fill over the lost
    /// sheet's own window (LostSheetWindow: WindowFor's size and turn, moved so YOU ARE HERE and the goal fit, else the longest run of
    /// the route), then EndAtKeyDoor. A moved window whose route would still end short of its edge with no door to end at (the field's
    /// dead end on the paper: the drawer's open end, no MATCH LINE) is not taken: the input is the centred window's, EgressInput's fill
    /// then EndAtKeyDoor, whose route leaves it at its MATCH LINE (that window holds less of the run than the moved one, which has no
    /// door, so it has none either and cannot end short). A short end is so left only where the centred window has one too.
    /// FrontRoomsLostSheetDirector.HangAt takes it for every hang and every move, and a seen sheet keeps the input it was hung with, so
    /// its re-hung snapshots draw the same. The office terminals' FLOOR PLAN page keeps EgressInput (the centred window) as it is.
    /// </summary>
    public FrontRoomsEgressSheet.Input LostSheetInput(GridCoord sheetCell, int wallDir, float along, FrontRoomsWayfinding way, int floor)
    {
        var rect = LostSheetWindow(sheetCell, wallDir, way);
        var input = SheetInputOver(rect, sheetCell, wallDir, along, way, floor);
        EndAtKeyDoor(ref input);
        var centred = FrontRoomsEgressSheet.WindowFor(sheetCell, wallDir);
        if ((rect.xMin != centred.xMin || rect.yMin != centred.yMin) && SheetRouteEndsShort(input))
        {
            input = SheetInputOver(centred, sheetCell, wallDir, along, way, floor);
            EndAtKeyDoor(ref input);
        }
        return input;
    }

    // The input's route ends short of its window's edge with no door to end at: the flag false, its last cell on the sheet and not the
    // goal (the drawer's open end: the route stops in that cell, the field's dead end, with no MATCH LINE).
    static bool SheetRouteEndsShort(in FrontRoomsEgressSheet.Input input)
    {
        if (input.endsAtKeyDoor || input.goal == FrontRoomsEgressSheet.GoalKind.None || input.route == null) return false;
        var n = Mathf.Clamp(input.routeCount, 0, input.route.Length);
        if (n < 2) return false;
        var last = input.route[n - 1];
        return last != input.goalCell && InSheetWindow(input, last);
    }

    /// <summary>
    /// 20_design.md section 10 item 3: YOU ARE HERE and the goal sit inside the window; when the goal cannot, the route stops at a key
    /// door on it and the sheet marks that door (FrontRoomsEgressSheet.Input.endsAtKeyDoor). A route that reaches the goal inside the
    /// window stays as it is. Otherwise: of the route's steps k to k + 1 taken while route[0..k] are all inside the window (the step
    /// into the first cell outside it included), the LAST whose edge is a door as the input's own cells hand it to the drawer (the
    /// side of route[k] toward route[k + 1], the kind its KeyDoorOf reads) and is not the EXIT door (N's north edge into X, the
    /// drawer's own test, here whatever the goal): the farthest door the sheet can show, so the most of the way, ending at a door the
    /// reader can find. The route is cut after that step (the cell beyond the door last, inside the window or the first outside it)
    /// and the flag set. No such door: the route stays as it is (to the MATCH LINE, or short of it where the field stops) and the flag
    /// false. Pure, on the input alone; true when it set the flag.
    /// A door at step 0 (its near cell the reader's own, so its red door touches YOU ARE HERE: KeyDoorAtReader) is taken only when no
    /// later step qualifies, which taking the LAST already gives. The lost sheet's window (LostSheetWindow) holds the longest run of
    /// the route any window can (a door on the step into the field's dead end included), so a later door is on the sheet whenever one
    /// could be; for a door still at the reader's cell the game visual line's drawer is to add a leader (their call, 2026-12-11).
    /// </summary>
    public static bool EndAtKeyDoor(ref FrontRoomsEgressSheet.Input input)
    {
        input.endsAtKeyDoor = false;
        if (input.goal == FrontRoomsEgressSheet.GoalKind.None || input.route == null || input.cells == null) return false;
        var n = Mathf.Clamp(input.routeCount, 0, input.route.Length);
        if (n < 2) return false;
        if (input.route[n - 1] == input.goalCell && InSheetWindow(input, input.goalCell)) return false;
        // the last qualifying door: each one found replaces the one before, so a door at step 0 (on the reader's own cell's edge)
        // stays only when no later step has one
        var door = -1;
        for (var k = 0; k + 1 < n && InSheetWindow(input, input.route[k]); k++)
        {
            var a = input.route[k];
            var b = input.route[k + 1];
            var dir = SheetStepDir(a, b);
            var index = (a.x - input.min.x) + (a.y - input.min.y) * input.width;
            if (dir < 0 || index >= input.cells.Length) break;
            var cell = input.cells[index];
            var side = dir == 0 ? cell.east : dir == 1 ? cell.north : dir == 2 ? cell.west : cell.south;
            if (side.kind == EdgeKind.Door && !IsSheetExitDoor(input, a, b)) door = k;
        }
        if (door < 0) return false;
        var count = door + 2;
        if (input.route.Length != count)
        {
            var route = new GridCoord[count];
            Array.Copy(input.route, route, count);
            input.route = route;
        }
        input.routeCount = count;
        input.endsAtKeyDoor = true;
        return true;
    }

    /// <summary>
    /// The input ends at a key door on an edge of the reader's own cell (one of the door's two cells is sheetCell): its red door
    /// touches YOU ARE HERE (the game visual line's drawer is to add a leader to it). The field's steps never come back to the
    /// reader's cell, so that door is the route's step 0, kept by EndAtKeyDoor only when no later door qualifies.
    /// </summary>
    public static bool KeyDoorAtReader(in FrontRoomsEgressSheet.Input input)
    {
        if (!input.endsAtKeyDoor || input.route == null) return false;
        var n = Mathf.Clamp(input.routeCount, 0, input.route.Length);
        return n >= 2 && (input.route[n - 2] == input.sheetCell || input.route[n - 1] == input.sheetCell);
    }

    /// <summary>The cell lies in the input's window (its min and size as built: WindowFor's centred rect for EgressInput, the moved
    /// one for the lost sheet, LostSheetWindow).</summary>
    public static bool InSheetWindow(in FrontRoomsEgressSheet.Input input, GridCoord c) =>
        c.x >= input.min.x && c.y >= input.min.y && c.x < input.min.x + input.width && c.y < input.min.y + input.height;

    /// <summary>A 4-neighbour step as the drawer numbers it (0 E, 1 N, 2 W, 3 S, the cell sides' order), or -1.</summary>
    public static int SheetStepDir(GridCoord a, GridCoord b)
    {
        var dx = b.x - a.x;
        var dy = b.y - a.y;
        if (Mathf.Abs(dx) + Mathf.Abs(dy) != 1) return -1;
        return dx == 1 ? 0 : dy == 1 ? 1 : dx == -1 ? 2 : 3;
    }

    /// <summary>The step crosses the EXIT door as the drawer tells it (KeyDoorOf, EdgeBetween): N's north edge into X.</summary>
    public static bool IsSheetExitDoor(in FrontRoomsEgressSheet.Input input, GridCoord a, GridCoord b) =>
        a.x == input.exitCell.x && b.x == input.exitCell.x && Mathf.Min(a.y, b.y) == input.exitCell.y - 1 && Mathf.Max(a.y, b.y) == input.exitCell.y;

    FrontRoomsEgressSheet.Side SheetSide(GridCoord c, GridCoord n)
    {
        var side = new FrontRoomsEgressSheet.Side { kind = SheetEdge(c, n) };
        if (side.kind == EdgeKind.Door) side.door = EgressDoorBits(c, n);
        else if (side.kind == EdgeKind.Arch && ArchSpan(c, n, out var at, out var width)) { side.at = at; side.width = width; }
        return side;
    }
}
