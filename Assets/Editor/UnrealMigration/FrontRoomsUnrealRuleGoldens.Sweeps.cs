#if FRONTROOMS_RELAY_V2
using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using Object = UnityEngine.Object;

// The Relay's ways through built maps: where a sweep's waypoints go, how far the Relay's way is from a cell, and how its
// searches keep off a Run! room's goal door. Every world stands at the origin, so both languages see the same metres.
public static partial class FrontRoomsUnrealRuleGoldens
{
    const BindingFlags Private = BindingFlags.Instance | BindingFlags.NonPublic;

    /// <summary>
    /// sweeps.txt: a plain map per seed, then the candidates, safe regions and waypoints of sweeps for players all over it.
    /// ways.txt: over the same maps, the distance to every cell near a Relay standing or walking.
    /// guards.txt: round built Run! rooms, the cells as they stand, then guarded walks toward calls into and past the room.
    /// </summary>
    static void ExportSweeps()
    {
        const int Worlds = 10, Sweeps = 40, Ways = 24;
        var roots = new List<GameObject>();
        var sweeps = Header("sweeps", "seed case cellX cellY offsetX offsetZ look step learning candidates band order firstX firstY safe far waypoints restX restY digest");
        var ways = Header("ways", "seed case x z moving look built stepX stepZ slide cells digest ahead");
        try
        {
            var seeds = new List<int>(OfficialSeeds(Worlds));
            foreach (var seed in seeds)
            {
                var world = Built(roots, profile.Generation(seed), "sweeps " + seed);
                var map = new Digest();
                GridCoord low = new GridCoord(99, 99), high = new GridCoord(-99, -99);
                for (var y = -20; y <= 20; y++)
                for (var x = -20; x <= 20; x++)
                {
                    if (!world.IsBuilt(MapGrid.ChunkOrigin(new GridCoord(x, y)))) continue;
                    AddChunk(map, world.Cache.Get(new GridCoord(x, y)));
                    low = new GridCoord(Math.Min(low.x, x), Math.Min(low.y, y));
                    high = new GridCoord(Math.Max(high.x, x), Math.Max(high.y, y));
                }
                // The chunks built, -1 where a sweep has its number.
                sweeps.Append(Line(seed, -1, low.x, low.y, high.x, high.y)).Append(' ').Append(map).Append('\n');
                var roll = new Rolls(seed);
                var body = Body(roots);
                for (var k = 0; k < Sweeps; k++) AddSweep(sweeps, world, body, roll, seed, k, low, high);
                var look = world.gameObject.AddComponent<FrontRoomsWarnLook>();
                typeof(FrontRoomsWarnLook).GetField("map", Private).SetValue(look, world);
                for (var k = 0; k < Ways; k++) AddWay(ways, world, look, roll, seed, k, low, high);
            }
            Write("sweeps.txt", sweeps);
            Write("ways.txt", ways);
            ExportGuards(roots);
        }
        finally
        {
            foreach (var root in roots) if (root != null) Object.DestroyImmediate(root);
        }
    }

    sealed class Rolls
    {
        uint state;
        public Rolls(int seed) => state = unchecked((uint)seed * 2654435761u) | 1u;
        public int Roll(int n)
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            return (int)(state % (uint)n);
        }
    }

    static readonly Vector3[] Looks =
    {
        new Vector3(0f, 0f, 1f), new Vector3(1f, 0f, 0f), new Vector3(0f, 0f, -1f), new Vector3(-1f, 0f, 0f),
        new Vector3(3f, 0f, 4f), new Vector3(4f, 0f, -3f), new Vector3(-5f, 0f, 12f), new Vector3(-8f, 0f, -6f), Vector3.zero,
    };

    static FrontRoomsMapWorld Built(List<GameObject> roots, MapSettings settings, string name, bool runRooms = false)
    {
        var level = Object.Instantiate(profile);
        level.hideFlags = HideFlags.DontSave;
        level.runRooms = runRooms;
        level.generation = settings;
        var root = new GameObject(name) { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        var world = root.AddComponent<FrontRoomsMapWorld>();
        world.Profile = level;
        if (runRooms)
        {
            // As on B1 after the run's first send: the deck deals the floor one room.
            world.RunFloor = 2;
            world.RunRoomsOpen = true;
        }
        world.BuildForCapture();
        return world;
    }

    static CapsuleCollider Body(List<GameObject> roots)
    {
        var body = new GameObject("golden player") { hideFlags = HideFlags.DontSave };
        roots.Add(body);
        return body.AddComponent<CapsuleCollider>();
    }

    static GridCoord Somewhere(Rolls roll, GridCoord low, GridCoord high)
    {
        var x = roll.Roll((high.x - low.x + 1) * MapGrid.ChunkCells);
        var y = roll.Roll((high.y - low.y + 1) * MapGrid.ChunkCells);
        return new GridCoord(low.x * MapGrid.ChunkCells + x, low.y * MapGrid.ChunkCells + y);
    }

    static object Call(object on, string method, params object[] arguments)
    {
        foreach (var m in on.GetType().GetMethods(Private))
            if (m.Name == method && m.GetParameters().Length == arguments.Length) return m.Invoke(on, arguments);
        throw new MissingMethodException(on.GetType().Name, method);
    }

    static T Field<T>(object on, string name) => (T)on.GetType().GetField(name, Private).GetValue(on);

    static void AddSweep(StringBuilder text, FrontRoomsMapWorld world, Collider body, Rolls roll, int seed, int k, GridCoord low, GridCoord high)
    {
        var cell = Somewhere(roll, low, high);
        int offsetX = roll.Roll(9) - 4, offsetZ = roll.Roll(9) - 4, look = roll.Roll(Looks.Length), step = roll.Roll(3), learning = roll.Roll(2);
        var feet = world.CellCenter(cell) + new Vector3(offsetX * .25f, 0f, offsetZ * .25f);
        var hunter = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 911 + 2 * k) { SweepStep = step, LearningWindow = learning != 0 };
        var found = (bool)Call(hunter, "SweepFirstCandidatesV2", feet, Looks[look], 2);
        text.Append(Line(seed, k, cell.x, cell.y, offsetX, offsetZ, look, step, learning));
        var cells = Field<List<GridCoord>>(hunter, "sweepFirstV2");
        var order = Field<List<int>>(hunter, "sweepOrderV2");
        if (!found)
        {
            text.Append(" 0\n");
            return;
        }
        var list = new Digest();
        foreach (var i in order) list.Add(cells[i].x, cells[i].y);
        var first = cells[order[0]];
        text.Append(' ').Append(Line(cells.Count, hunter.LastSweepBand)).Append(' ').Append(list).Append(' ').Append(Line(first.x, first.y));
        var far = (bool)Call(hunter, "SweepSafeRegionV2", first, feet, 42f);
        var safe = 0;
        foreach (var _ in Field<HashSet<GridCoord>>(hunter, "sweepSafeV2")) safe++;
        Call(hunter, "PickSweepRestV2", first, feet);
        var points = Field<List<GridCoord>>(hunter, "sweepWaysV2");
        var rest = new Digest();
        foreach (var p in points) rest.Add(p.x, p.y);
        var last = points[points.Count - 1];
        text.Append(' ').Append(Line(safe, far ? 1 : 0, points.Count, last.x, last.y)).Append(' ').Append(rest).Append('\n');
    }

    static void AddWay(StringBuilder text, FrontRoomsMapWorld world, FrontRoomsWarnLook look, Rolls roll, int seed, int k, GridCoord low, GridCoord high)
    {
        var cell = Somewhere(roll, low, high);
        int x = cell.x * 12 + roll.Roll(12), z = cell.y * 12 + roll.Roll(12), moving = roll.Roll(3) > 0 ? 1 : 0, way = roll.Roll(Looks.Length);
        var at = new Vector3(x * .25f, 0f, z * .25f);
        Call(look, "BuildFields", at, moving != 0, Looks[way].normalized);
        // It has walked on a little since: what leans ahead slides with it.
        int stepX = roll.Roll(9) - 4, stepZ = roll.Roll(9) - 4;
        var slide = (float)Call(look, "LeadSlide", at + new Vector3(stepX * .25f, 0f, stepZ * .25f));
        var own = new Digest();
        var ahead = new Digest();
        var cells = 0;
        for (var dy = -14; dy <= 14; dy++)
        for (var dx = -14; dx <= 14; dx++)
        {
            var c = new GridCoord(cell.x + dx, cell.y + dy);
            var body = (float)Call(look, "BodyDist", c);
            var lean = (float)Call(look, "Dist", c, slide);
            if (!float.IsInfinity(lean)) cells++;
            own.Add(float.IsInfinity(body) ? -1 : Millimetres(body));
            ahead.Add(float.IsInfinity(lean) ? -1 : Millimetres(lean));
        }
        text.Append(Line(seed, k, x, z, moving, way, world.IsBuilt(cell) ? 1 : 0, stepX, stepZ, Millimetres(slide), cells)).Append(' ').Append(own).Append(' ').Append(ahead).Append('\n');
    }

    // ---------- Run! rooms ----------

    static void ExportGuards(List<GameObject> roots)
    {
        const int Worlds = 12, Walks = 24, Reach = 64;
        var text = Header("guards", "seed room walk fromX fromY toX toY doors guarded found fallback steps digest near placed");
        foreach (var seed in OfficialSeeds(Worlds))
        {
            var world = Built(roots, profile.Generation(seed), "guards " + seed, true);
            var body = Body(roots);
            var roll = new Rolls(seed);
            var number = 0;
            foreach (var room in new List<FrontRoomsRunRoom>(world.RunRooms.Rooms))
            {
                var from = room.Cells[0];
                world.StreamForTools(world.CellCenter(room.Beyond), 0f);
                GridCoord low = from, high = from;
                for (var dy = -Reach; dy <= Reach; dy++)
                for (var dx = -Reach; dx <= Reach; dx++)
                {
                    var c = new GridCoord(from.x + dx, from.y + dy);
                    if (!world.IsBuilt(c)) continue;
                    low = new GridCoord(Math.Min(low.x, c.x), Math.Min(low.y, c.y));
                    high = new GridCoord(Math.Max(high.x, c.x), Math.Max(high.y, c.y));
                }
                // The room: outside, first cell, axis, how many cells, beyond, the lowest cell of all that is built. Then that whole part of the map,
                // a row a line from the lowest y: a letter a cell (east side and north side, 5 kinds each), a point for a cell that is not built.
                text.Append(Line(seed, number, -1, room.Outside.x, room.Outside.y, from.x, from.y, room.AxisX, room.AxisY, room.LengthCells, room.Beyond.x, room.Beyond.y, low.x, low.y)).Append('\n');
                for (var y = low.y; y <= high.y; y++)
                {
                    text.Append(Line(seed, number, -2 - (y - low.y))).Append(' ');
                    for (var x = low.x; x <= high.x; x++)
                    {
                        var c = new GridCoord(x, y);
                        text.Append(!world.IsBuilt(c) ? '.' : (char)('A' + 5 * Side(world, c, new GridCoord(c.x + 1, c.y)) + Side(world, c, new GridCoord(c.x, c.y + 1))));
                    }
                    text.Append('\n');
                }
                for (var k = 0; k < Walks; k++) AddGuard(text, world, body, roll, room, seed, number, k);
                number++;
            }
        }
        Write("guards.txt", text);
    }

    // A side as a walk meets it: 0 wall (or glass), 1 open, 2 a shut door.
    static int Side(FrontRoomsMapWorld world, GridCoord a, GridCoord b)
    {
        if (!world.IsBuilt(b)) return 0;
        switch (world.PassageBetween(a, b))
        {
            case FrontRoomsMapWorld.Passage.Open: return 1;
            case FrontRoomsMapWorld.Passage.ClosedDoor: return 2;
            default: return 0;
        }
    }

    static void AddGuard(StringBuilder text, FrontRoomsMapWorld world, Collider body, Rolls roll, FrontRoomsRunRoom room, int seed, int number, int k)
    {
        // A third of the calls into the room, a third round it, a third anywhere; from the cell beyond its door as often as from elsewhere.
        const int Around = 14;
        GridCoord Near(GridCoord c, int reach)
        {
            var x = roll.Roll(2 * reach + 1) - reach;
            var y = roll.Roll(2 * reach + 1) - reach;
            return new GridCoord(c.x + x, c.y + y);
        }
        var inside = room.Cells[roll.Roll(room.LengthCells)];
        var to = k % 3 == 0 ? inside : Near(inside, k % 3 == 1 ? 3 : Around);
        var from = roll.Roll(2) == 0 ? Near(room.Beyond, 1) : Near(room.Cells[0], Around);
        var doors = roll.Roll(3) == 0 ? 0 : 3;
        text.Append(Line(seed, number, k, from.x, from.y, to.x, to.y, doors));
        if (!world.IsBuilt(from) || !world.IsBuilt(to))
        {
            text.Append(" -1\n");
            return;
        }
        var hunter = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 911);
        var guarded = (int)Call(hunter, "GuardRunTargetV2", to);
        var found = (bool)Call(hunter, "GuardedRouteV2", from, to, doors);
        var path = Field<List<GridCoord>>(hunter, "path");
        var digest = new Digest();
        foreach (var c in path) digest.Add(c.x, c.y);
        // The cells a placement answering this call may come from: within its widest walk, none the guard holds.
        Call(hunter, "SearchToV2", to, FrontRoomsMapHunter.ArriveWideMax, 3, to);
        int near = 0, held = 0;
        foreach (DictionaryEntry pair in (IDictionary)Field<Dictionary<GridCoord, int>>(hunter, "depth"))
        {
            near++;
            if ((bool)Call(hunter, "InRunGuardRoomV2", (GridCoord)pair.Key)) held++;
        }
        text.Append(' ').Append(Line(guarded, found ? 1 : 0, hunter.RunGuardFallbacks, path.Count)).Append(' ').Append(digest).Append(' ').Append(Line(near, near - held)).Append('\n');
    }
}
#endif
