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
    public FrontRoomsEgressSheet.Input EgressInput(GridCoord sheetCell, int wallDir, float along, FrontRoomsWayfinding way, int floor)
    {
        FrontRoomsLostSheet.Pose(transform, sheetCell, wallDir, along, out var position, out var rotation);
        var rect = FrontRoomsEgressSheet.WindowFor(sheetCell, wallDir);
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

    FrontRoomsEgressSheet.Side SheetSide(GridCoord c, GridCoord n)
    {
        var side = new FrontRoomsEgressSheet.Side { kind = SheetEdge(c, n) };
        if (side.kind == EdgeKind.Door) side.door = EgressDoorBits(c, n);
        else if (side.kind == EdgeKind.Arch && ArchSpan(c, n, out var at, out var width)) { side.at = at; side.width = width; }
        return side;
    }
}
