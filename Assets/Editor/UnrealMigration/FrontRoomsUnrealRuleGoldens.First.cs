#if FRONTROOMS_RELAY_V2
using System;
using System.Collections.Generic;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using Object = UnityEngine.Object;

// Where the Relay's first visit of a run stands: the game's own ladder (FrontRoomsMapHunter.FirstSend) for players all over
// floor 1 with its reception and the floor below with its station. The floors stand as their data, no mesh built, so what is
// solid and what is seen is this script's: the player's eye is boxed in, and posts fill the cells its rolls leave no room in.
public static partial class FrontRoomsUnrealRuleGoldens
{
    /// <summary>
    /// first.txt: a line of case -1 for each floor (its start door, station, goal and EXIT, the way from the door, its doors as they
    /// were left), then a line a stand: the player, the rung with what each rung offered, the cell, and the way that was kept clear.
    /// </summary>
    static void ExportFirst()
    {
        const int Runs = 25, Stands = 24;
        var roots = new List<GameObject>();
        var text = Header("first", "seed floor case cellX cellY offsetX offsetZ look mode cleared taken rung far near wide visitX visitY steps warning source way digest");
        var current = typeof(FrontRoomsWayCueDriver).GetProperty("Current").GetSetMethod(true);
        try
        {
            var body = Body(roots);
            var posts = new GameObject("golden posts") { hideFlags = HideFlags.DontSave };
            roots.Add(posts);
            var seeds = new List<int> { PoseSeed };
            seeds.AddRange(OfficialSeeds(Runs - 1));
            for (var run = 0; run < Runs; run++)
            for (var floor = 1; floor <= 2; floor++)
            {
                var radius = run % 3 == 2 ? 2 : 3;
                var ground = floor == 1 ? Level0(roots, seeds[run], true, radius) : FloorBelow(roots, seeds[run], radius);
                if (ground == null) { text.Append(Line(seeds[run], floor, -1)).Append('\n'); continue; }
                var world = ground.world;
                if (floor == 1) TakeStation(world, world.StationLayout, null, profile.StationData());
                var roll = new Rolls(seeds[run] + floor);
                var doors = LeaveDoors(ground, roll);
                var cue = world.gameObject.AddComponent<FrontRoomsWayCueDriver>();
                SetField(cue, "world", world);
                SetField(cue, "bound", true);
                SetProperty(cue, "Way", new FrontRoomsWayfinding(new FrontRoomsWayfinding.WorldMap(world)));
                current.Invoke(null, new object[] { cue });
                cue.Way.SetExit(world.ExitCell);
                cue.Way.SetStationTarget(world.StationBeaconCell, world.StationBeaconEdge);

                var l = world.StationLayout;
                var door = Field<GridCoord>(world, "startDoorCell");
                // Where the way leads at first: to the cell before the EXIT on floor 1, to the station's TV below it.
                var goal = floor == 1 ? l.front : world.StationBeaconCell;
                var walk = new Digest();
                foreach (var c in world.StationExitWalk) walk.Add(c.x, c.y);
                text.Append(Line(seeds[run], floor, -1, door.x, door.y, l.station.x, l.station.y, goal.x, goal.y, floor == 1 ? -1 : world.StationBeaconEdge,
                    world.ExitCell.x, world.ExitCell.y, ground.low.x, ground.low.y, ground.high.x, ground.high.y, world.StationExitWalk.Count, doors)).Append(' ').Append(walk).Append('\n');
                for (var k = 0; k < Stands; k++) AddFirst(text, ground, cue, posts, body, roll, seeds[run], floor, k);
                current.Invoke(null, new object[] { null });
                SetField(cue, "bound", false);
            }
            Write("first.txt", text);
        }
        finally
        {
            current.Invoke(null, new object[] { null });
            foreach (var root in roots) if (root != null) Object.DestroyImmediate(root);
        }
    }

    /// <summary>FrontRoomsMapWorld.SetStation as far as the rules read it: no set piece, no key cabinet.</summary>
    static void TakeStation(FrontRoomsMapWorld world, StartGroupLayout layout, List<GridCoord> way, RoomModuleData module)
    {
        SetField(world, "hasStation", true);
        SetField(world, "station", layout);
        SetField(world, "stationModule", module);
        SetField(world, "noInteriorLocks", true);
        world.FloorHasStation = true;
        SetProperty(world, "StationRevision", 1);
        var walk = Field<List<GridCoord>>(world, "stationWalk");
        walk.Clear();
        if (layout.floorStation) walk.AddRange(way);
        else for (var y = layout.door.y; y <= layout.front.y; y++) walk.Add(new GridCoord(layout.door.x, y));
    }

    /// <summary>The floor a run's floor 1 leads down to, as its data stands: the stairwell it began in, its EXIT and its station.</summary>
    static Ground FloorBelow(List<GameObject> roots, int runSeed, int radius)
    {
        var modules = profile.ModuleData();
        var settings = profile.Generation(runSeed);
        var above = new FrontRoomsMapCache(settings, modules) { Tier = 1 };
        var start = FrontRoomsStartGroup.Plan(above, StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out _),
            new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2));
        if (!start.Ready) return null;
        var down = FrontRoomsExitPlanner.StairFromStartGroup(above, start.layout.strip, start.exit, out _);
        if (!down.found || !down.stair) return null;
        var seed = FrontRoomsExitPlanner.SeedForStair(runSeed, 2, down.exitCell, settings, modules, 1, out _).seed;

        var level = Object.Instantiate(profile);
        level.hideFlags = HideFlags.DontSave;
        level.runRooms = false;
        var root = new GameObject("golden floor below " + runSeed) { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        var world = root.AddComponent<FrontRoomsMapWorld>();
        world.Profile = level;
        Call(world, "TakeProfile", level, seed);
        Call(world, "CreateCache");
        world.Cache.Tier = 1;
        var area = down.NextStartArea;
        var door = down.NextDoorCell;
        FrontRoomsExitPlanner.BandFor(2, out var lo, out var hi);
        var exit = FrontRoomsExitPlanner.ChooseStairExit(world.Cache, area, door, seed, lo, hi);
        if (!exit.found) return null;
        var plan = FrontRoomsFloorStation.Plan(world.Cache, FloorStationTemplate.From(profile.FloorStationData(ZoneTheme.Level0), FrontRoomsMapWorld.KitFootprint, out _),
            FloorStationTemplate.From(profile.FloorStationData(ZoneTheme.Office), FrontRoomsMapWorld.KitFootprint, out _), area, door, exit, 1, profile.floorBands, profile.floorBandStation);
        if (!plan.Ready) return null;
        world.SetStartArea(new RectInt(area.x, area.y, area.w, area.h), door, true);
        world.SetExitArea(exit.exitCell, exit.stair);
        TakeStation(world, plan.layout, plan.walk, plan.floor.module);
        var ground = new Ground { world = world, built = (System.Collections.IDictionary)Field<object>(world, "built") };
        var centre = MapGrid.ChunkOf(door);
        ground.low = new GridCoord(centre.x - radius, centre.y - radius);
        ground.high = new GridCoord(centre.x + radius, centre.y + radius);
        for (var y = ground.low.y; y <= ground.high.y; y++)
        for (var x = ground.low.x; x <= ground.high.x; x++) Show(ground, new GridCoord(x, y), true);
        ground.Touch();
        return ground;
    }

    /// <summary>Every door of the built map as somebody left it: half of them shut, a quarter ajar, a quarter broken. How many doors there are.</summary>
    static int LeaveDoors(Ground ground, Rolls roll)
    {
        var world = ground.world;
        HashSet<long> ajar = Field<HashSet<long>>(world, "openDoors"), broken = Field<HashSet<long>>(world, "brokenDoors");
        var doors = 0;
        for (var y = ground.low.y * MapGrid.ChunkCells; y < (ground.high.y + 1) * MapGrid.ChunkCells; y++)
        for (var x = ground.low.x * MapGrid.ChunkCells; x < (ground.high.x + 1) * MapGrid.ChunkCells; x++)
        for (var side = 0; side < 2; side++)
        {
            GridCoord at = new GridCoord(x, y), next = new GridCoord(x + StepX[side], y + StepY[side]);
            if (!world.IsBuilt(at) || !world.IsBuilt(next) || world.Cache.Edge(at, next) != EdgeKind.Door) continue;
            doors++;
            var state = roll.Roll(4);
            if (state == 1) ajar.Add(MapGrid.EdgeId(at, next));
            if (state == 2) broken.Add(MapGrid.EdgeId(at, next));
        }
        ground.Touch();
        return doors;
    }

    // How many cells in 64 have room for it; in the last mode only cells twelve and thirteen steps away, which no rung but the last takes.
    static readonly int[] Room = { 64, 64, 48, 24, 8, 2, 32 };

    static bool HasRoom(int seed, int k, GridCoord cell, int mode, int steps) =>
        (mode != Room.Length - 1 || steps == 12 || steps == 13) &&
        new Rolls(unchecked(seed + k * 7919 + cell.x * 92821 + cell.y * 68917)).Roll(64) < Room[mode];

    static readonly MethodInfo Ladder = typeof(FrontRoomsMapHunter).GetMethod("FirstSend", Private);

    static void AddFirst(StringBuilder text, Ground ground, FrontRoomsWayCueDriver cue, GameObject posts, Collider body, Rolls roll, int seed, int floor, int k)
    {
        const int Near = 14, Reach = 20;
        var world = ground.world;
        // Half the stands are on the floor's first steps. The strip goes back to the map for floor 1's second half, the key below is taken by then.
        var later = k >= 12;
        if (floor == 1 && later && world.HasStartArea) { SetField(world, "hasStartArea", false); ground.Touch(); }
        if (floor > 1) SetField(world, "stationKeyTaken", later);
        var door = Field<GridCoord>(world, "startDoorCell");
        GridCoord cell;
        do
        {
            if (k % 2 == 0)
            {
                var x = roll.Roll(2 * Near + 1) - Near;
                var y = roll.Roll(2 * Near + 1) - Near;
                cell = new GridCoord(door.x + x, door.y + y);
            }
            else cell = Somewhere(roll, ground.low, ground.high);
        } while (!world.IsBuilt(cell));
        int offsetX = roll.Roll(9) - 4, offsetZ = roll.Roll(9) - 4, look = roll.Roll(Looks.Length), mode = roll.Roll(Room.Length);
        var feet = world.CellCenter(cell) + new Vector3(offsetX * .25f, 0f, offsetZ * .25f);
        var eye = feet + Vector3.up * 1.62f;
        world.StreamFocus = feet;
        cue.Way.SetStationKeyTaken(floor > 1 && later);
        cue.Way.Refresh();

        var hunter = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 911 + 2 * k);
        Call(hunter, "Search", cell, Reach, true);
        var depth = new Dictionary<GridCoord, int>(Field<Dictionary<GridCoord, int>>(hunter, "depth"));
        FillPosts(posts, world, eye, depth, seed, k, mode);
        foreach (var pair in depth)
        {
            // The game's own two questions must answer as the rolls say.
            if (pair.Value < 6) continue;
            var at = world.CellCenter(pair.Key);
            if ((bool)Call(hunter, "BodyFits", at, true) != HasRoom(seed, k, pair.Key, mode, pair.Value) || !(bool)Call(hunter, "UnseenAt", at, eye))
                throw new InvalidOperationException("The posts do not stand as rolled: seed " + seed + ", floor " + floor + ", stand " + k + ", " + pair.Key);
        }

        var policy = FrontRoomsMapHunter.FirstSendPolicy.ForStation(world) ?? FrontRoomsMapHunter.FirstSendPolicy.Generic();
        var arguments = new object[] { policy, feet, eye, Looks[look], new FrontRoomsMapHunter.FirstSendReport { rung = 4, cells = -1, margin = float.NaN } };
        var found = (bool)Ladder.Invoke(hunter, arguments);
        var report = (FrontRoomsMapHunter.FirstSendReport)arguments[4];
        var way = new Digest();
        foreach (var c in hunter.LastFlowRoute) way.Add(c.x, c.y);
        text.Append(Line(seed, floor, k, cell.x, cell.y, offsetX, offsetZ, look, mode, floor == 1 && later ? 1 : 0, floor > 1 && later ? 1 : 0));
        if (found)
            text.Append(' ').Append(Line(report.rung, report.rung1, report.rung2, report.rung3, report.cell.x, report.cell.y, report.cells, Millimetres(report.w)));
        else text.Append(" 0 0 0 0 0 0 -1 0");
        text.Append(' ').Append(Line(hunter.LastFlowRoute.Count > 0 ? Field<int>(hunter, "keepWaySourceV2") : 0, hunter.LastFlowRoute.Count)).Append(' ').Append(way).Append('\n');
    }

    /// <summary>Six thin walls round the eye, and a post in every cell without room.</summary>
    static void FillPosts(GameObject posts, FrontRoomsMapWorld world, Vector3 eye, Dictionary<GridCoord, int> depth, int seed, int k, int mode)
    {
        var boxes = new List<BoxCollider>(posts.GetComponents<BoxCollider>());
        var next = 0;
        void Put(Vector3 centre, Vector3 size)
        {
            if (next == boxes.Count) boxes.Add(posts.AddComponent<BoxCollider>());
            var box = boxes[next++];
            box.center = centre;
            box.size = size;
            box.enabled = true;
        }
        for (var axis = 0; axis < 3; axis++)
        for (var side = -1; side <= 1; side += 2)
        {
            Vector3 off = Vector3.zero, size = Vector3.one * .5f;
            off[axis] = side * .22f;
            size[axis] = .04f;
            Put(eye + off, size);
        }
        foreach (var pair in depth)
            if (pair.Value >= 6 && !HasRoom(seed, k, pair.Key, mode, pair.Value)) Put(world.CellCenter(pair.Key) + Vector3.up, new Vector3(.3f, 1f, .3f));
        for (; next < boxes.Count; next++) boxes[next].enabled = false;
        Physics.SyncTransforms();
    }
}
#endif
