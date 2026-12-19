using System;
using System.Collections.Generic;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- 12-17: Run! by floor, on the way, and F4's route half (MAP_GENERATION.md "Run! rooms (L7) and the Run! rethink") ----------
// RunWayRows, called from RunCards. RunWayWorld: B1 floors played the game's way with Run! rooms on and the run's first send out
// (FloorBandsWorld's steps: LEVEL 0 built, NextFloor, the EXIT and the floor station planned on the floor's cache, SetExitArea,
// SetStation, Begin): LEVEL 0 never deals; on B1 the map sets the floor's way at Begin (start door, station, N) and the zones met
// while the EXIT and the station were planned are decided then; the run's first deal is a room where one fits; a room placed at
// Begin is built with its arch and goal door as the map says, on the way when it says so, and N is still reached from the start
// door. RunF4Route (FRONTROOMS_RELAY_V2): in a world of plain 9 rooms, a call into a room (the player in it) is never answered
// through its goal door: placed (Dispatch, several seeds, each walked in to the estimate) the walk in never crosses the goal
// door and no placement stands in the room or just beyond its door; on foot (Redirect from just beyond the goal door, whose
// shortest way is through it) the hunt goes round by the arch, and with the room's goal door left open to the search (a call
// outside any room) the same Relay goes through it (the guard is what keeps it off). Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void RunWayRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        RunWayWorld(roots, profiles);
#if FRONTROOMS_RELAY_V2
        RunF4Route(roots, profiles);
#endif
    }

    // B1 floors tried (BsFloors' runs from BsFirstSeed); a room placed at Begin is looked for on these.
    const int RunWayFloors = 6;

    static void RunWayWorld(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "Run! by floor and on the way (12-17): ";
        var shipped = FrontRoomsLevelProfiles.Resolve();
        var modules = shipped.ModuleData();
        var waiting = BsTemplate(ZoneTheme.Level0);
        var desk = BsTemplate(ZoneTheme.Office);
        var floor1 = StartGroupTemplate.From(shipped.StationData(), FrontRoomsMapWorld.KitFootprint, out _);
        if (waiting == null || desk == null || floor1 == null) { Check(false, label + "a stand-in or the profile's station is refused"); return; }
        var floors = new List<BsFloor>();
        for (var seed = BsFirstSeed; seed < BsFirstSeed + 4 * RunWayFloors && floors.Count < RunWayFloors; seed++)
            foreach (var f in BsFloors(shipped, modules, floor1, seed, 2))
                if (f.floor == 2 && f.exit.found) floors.Add(f);
        var problems = new List<string>();
        var rows = new List<string>();
        int level0Deals = 0, ways = 0, waited = 0, atBegin = 0, onWay = 0, firstRooms = 0, built = 0;
        for (var n = 0; n < floors.Count; n++)
        {
            var f = floors[n];
            var profile = UnityEngine.Object.Instantiate(shipped);
            profile.hideFlags = HideFlags.DontSave;
            profile.runRooms = true;
            profile.generation = profile.Generation(f.runSeed);
            profiles.Add(profile);
            // 50 world periods apart: NextFloor's root may move by up to RootRings (24) periods.
            var world = World(roots, profile, 400f + 50f * n, "MAP INTERACTION TEST / run way " + n);
            // The run's first send has gone out (the game raises it on LEVEL 0): LEVEL 0 still never deals.
            world.RunRoomsOpen = true;
            world.BuildForCapture();
            var eye = world.Player;
            if ((world.RunDeck != null && world.RunDeck.Dealt(1)) || (world.RunRooms != null && world.RunRooms.Placed > 0)) level0Deals++;
            world.NextFloor(f.floorSeed, f.floor, new RectInt(f.area.x, f.area.y, 1, 1), f.door);
            world.ZoneKeysOff = true;
            FrontRoomsExitPlanner.BandFor(f.floor, out var lo, out var hi);
            var exit = FrontRoomsExitPlanner.ChooseExit(world.Cache, f.area, f.door, f.floorSeed, lo, hi);
            if (!exit.found) { problems.Add(f.Tag + ": no EXIT"); continue; }
            world.SetExitArea(exit.exitCell);
            // The floor station as the game plans it (the profile's bands and "away" switches).
            var plan = FrontRoomsFloorStation.Plan(world.Cache, waiting, desk, f.area, f.door, exit, 1, shipped.floorBands, shipped.floorBandStation);
            var station = plan.Ready && world.SetStation(plan, plan.floor.module);
            if (world.FloorKeyRule) world.SetExitLocked(true);
            eye.position = world.CellCenter(f.door) + Vector3.up * .05f;
            var deck = world.RunDeck;
            var dealsBefore = deck != null ? deck.History.Count : -1;
            world.Begin(eye, false);
            var run = world.RunRooms;
            if (run == null || deck == null) { problems.Add(f.Tag + ": no Run! planner on B1"); continue; }
            if (!run.HasWay || run.Way[0] != f.door || run.Way[run.Way.Count - 1] != exit.frontCell || (station && run.Way.Count != 3)) problems.Add(f.Tag + ": the way " + string.Join(" -> ", run.Way.Select(c => c.ToString()).ToArray()));
            else ways++;
            waited += run.WaitedForBegin;
            var deal = deck.DealOn(2);
            var row = f.Tag + ": " + run.WaitedForBegin + " zones waited, ";
            if (deal != null && dealsBefore == 0)
            {
                if (deal.Played.IsNothing) problems.Add(f.Tag + ": the run's first deal is nothing");
                else if (!deal.Built.IsNothing) firstRooms++;
            }
            if (run.Placed == 0)
            {
                rows.Add(row + (deal == null ? "not dealt at Begin" : "dealt " + deal.Built));
                continue;
            }
            var room = run.Rooms[0];
            atBegin++;
            var said = room.Where != null && room.Where.StartsWith("on the way", StringComparison.Ordinal);
            if (said) onWay++;
            if (said && !run.OnWay(room)) problems.Add(f.Tag + ": " + room + " said on the way, but is not");
            // Built with it: stream round its cells, then the arch and the goal door as the map says, and N from the start door.
            world.StreamForTools(world.CellCenter(f.door) + Vector3.up * .05f, 0f);
            world.StreamForTools(world.CellCenter(room.Cells[room.LengthCells / 2]) + Vector3.up * .05f, 0f);
            Physics.SyncTransforms();
            var arch = world.PassageBetween(room.Outside, room.Cells[0]);
            var goal = world.PassageBetween(room.GoalCell, room.Beyond);
            var inside = world.PassageBetween(room.Cells[0], room.Cells[1]);
            var isBuilt = world.IsRunRoomBuilt(room);
            if (isBuilt) built++;
            if (!isBuilt || arch == FrontRoomsMapWorld.Passage.Wall || inside != FrontRoomsMapWorld.Passage.Open || (goal != FrontRoomsMapWorld.Passage.ClosedDoor && goal != FrontRoomsMapWorld.Passage.Open))
                problems.Add(f.Tag + ": " + room + " built " + isBuilt + ", arch " + arch + ", inside " + inside + ", goal door " + goal);
            // N from the start door over the map as it now stands (the cache: the room's chunks generated again with it).
            var reach = FrontRoomsExitPlanner.WalkDistancesAround(world.Cache, f.area, f.door, new CellRect(exit.exitCell.x, exit.exitCell.y, 1, 1), 160, exit.throughGlass);
            if (!reach.ContainsKey(exit.frontCell)) problems.Add(f.Tag + ": N " + exit.frontCell + " not reached from the start door with " + room);
            rows.Add(row + "room " + room.Id + " " + room.VariantText + " (" + room.Where + "), entrance " + run.WayDistance(room.Outside.x, room.Outside.y, out _).ToString("0.0", System.Globalization.CultureInfo.InvariantCulture)
                + " cells from the way");
        }
        Check(problems.Count == 0 && floors.Count >= 3 && level0Deals == 0 && ways == floors.Count && atBegin >= 1 && built == atBegin,
            label + floors.Count + " B1 floors played the game's way: LEVEL 0 dealt " + level0Deals + " times (never), the way set at Begin on " + ways + ", " + waited + " zones waited for it; "
            + atBegin + " rooms placed at Begin (" + onWay + " on the way), " + built + " built with their arch and goal door, the run's first deal a room on " + firstRooms
            + (problems.Count > 0 ? "; " + string.Join(" | ", problems.Take(6).ToArray()) : "") + " - " + string.Join("; ", rows.ToArray()));
    }

#if FRONTROOMS_RELAY_V2
    // F4's fixture: hunter seeds tried for the placements, and the seconds each walk in may take.
    const int RunF4Seeds = 8;
    const float RunF4WalkSeconds = 30f;

    static void RunF4Route(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "Run! F4 (12-17): ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        var world = RunCardWorld(roots, profiles, RunCard.Plain(9), true, RunCardSeed + 5, 64f, "Run cards F4");
        var room = BuiltRunRoom(world, RunVariant.Plain);
        if (room == null) { Check(false, label + "no plain room built"); return; }
        world.StreamForTools(world.CellCenter(room.Beyond) + Vector3.up * .05f, 0f);
        world.StreamForTools(world.CellCenter(room.Cells[0]) + Vector3.up * .05f, 0f);
        Physics.SyncTransforms();
        var body = BodyV3b(roots, "MAP INTERACTION TEST / run F4 player");
        var tuning = new FrontRoomsHunterTuning { sightRange = 0f };
        var feet = world.CellCenter(room.Cells[0]);
        var axis = new Vector3(room.AxisX, 0f, room.AxisY);
        body.transform.position = feet;
        Physics.SyncTransforms();
        var mid = room.Cells[room.LengthCells / 2];
        var estimate = world.CellCenter(mid);
        var call = new FrontRoomsRelayCall(estimate, 0, FrontRoomsRelayCallCause.Device, true, false, 20f);
        var goalEdge = MapGrid.EdgeId(room.GoalCell, room.Beyond);
        // Cells a placement could have stood on beyond the goal door, its walk in through that door within Arrive's 20 cells
        // (the search from the estimate with the door open): the cells the guard keeps out.
        var openWalk = RunF4Walk(world, mid, FrontRoomsMapHunter.ArriveWideMax, 0L);
        var shutWalk = RunF4Walk(world, mid, FrontRoomsMapHunter.ArriveWideMax, goalEdge);
        var ahead = 0;
        foreach (var pair in openWalk)
            if (!room.Contains(pair.Key) && (!shutWalk.TryGetValue(pair.Key, out var round) || round > pair.Value)) ahead++;

        // (a) Placed: Dispatch (Normal) from Away, then the walk in to the estimate.
        var problems = new List<string>();
        int placed = 0, guarded = 0, crossings = 0, reached = 0;
        for (var k = 0; k < RunF4Seeds; k++)
        {
            var h = new FrontRoomsMapHunter(world, tuning, body, null, 911 + 2 * k);
            h.Arm();
            if (!h.Dispatch(call, FrontRoomsRelayPlacement.Normal, feet, feet + Vector3.up * ModuleUnits.PlayerEye, axis)) continue;
            placed++;
            if (h.LastArriveRunGuard) guarded++;
            var at = world.CellOf(h.Position);
            if (room.Contains(at) || at == room.Beyond) problems.Add("seed " + k + " placed at " + at + ", in the room or just beyond its goal door");
            var r = new DoorRunV3b(h);
            var last = at;
            var crossed = false;
            var got = false;
            r.Run(world, feet, axis, RunF4WalkSeconds, () =>
            {
                var c = world.CellOf(h.Position);
                if (c != last)
                {
                    if (MapGrid.EdgeId(c, last) == goalEdge) crossed = true;
                    last = c;
                }
                if (c == mid) got = true;
                return got || crossed || h.State == HunterState.Away;
            });
            if (crossed) { crossings++; problems.Add("seed " + k + " from " + at + " came in through the goal door"); }
            if (got) reached++;
        }
        // The walk in may end at the player (a touch) before the estimate: what counts is that none came through the goal door.
        Check(problems.Count == 0 && placed >= 3 && guarded == placed,
            label + "placed for a call into " + room + " (the estimate " + mid + ", the player at its entrance): " + placed + " of " + RunF4Seeds + " placed, " + guarded + " with the goal door kept shut to their search, "
            + crossings + " walks in through the goal door, " + reached + " reached the estimate; " + ahead + " cells beyond the door a placement could have used with it open"
            + (problems.Count > 0 ? "; " + string.Join(" | ", problems.Take(4).ToArray()) : ""));

        // (b) On foot: from just beyond the goal door (its shortest way to the estimate is through that door), Redirect.
        var spot = room.Beyond;
        foreach (var pair in openWalk.OrderBy(x => x.Value).ThenBy(x => x.Key.x).ThenBy(x => x.Key.y))
        {
            if (room.Contains(pair.Key) || pair.Key == room.Beyond) continue;
            if (Mathf.Abs(pair.Key.x - room.Beyond.x) + Mathf.Abs(pair.Key.y - room.Beyond.y) != 1) continue;
            spot = pair.Key;
            break;
        }
        var throughFirst = RunF4Walk(world, spot, 64, 0L);
        var roundFirst = RunF4Walk(world, spot, 64, goalEdge);
        var shortThrough = throughFirst.TryGetValue(mid, out var dThrough) ? dThrough : -1;
        var shortRound = roundFirst.TryGetValue(mid, out var dRound) ? dRound : -1;
        var hf = new FrontRoomsMapHunter(world, tuning, body, null, 977);
        hf.DebugPlace(world.CellCenter(spot));
        var searchesBefore = hf.RunGuardSearches;
        var sent = hf.Redirect(call);
        var rf = new DoorRunV3b(hf);
        var lastF = spot;
        var crossedF = false;
        var firstRoomCell = new GridCoord(int.MinValue, int.MinValue);
        rf.Run(world, feet, axis, 60f, () =>
        {
            var c = world.CellOf(hf.Position);
            if (c != lastF)
            {
                if (MapGrid.EdgeId(c, lastF) == goalEdge) crossedF = true;
                lastF = c;
                if (room.Contains(c) && firstRoomCell.x == int.MinValue) firstRoomCell = c;
            }
            return firstRoomCell.x != int.MinValue || crossedF;
        });
        var guardedF = hf.RunGuardSearches > searchesBefore && hf.RunGuardFallbacks == 0;
        Check(sent && shortThrough > 0 && (shortRound < 0 || shortRound > shortThrough) && !crossedF && firstRoomCell == room.Cells[0] && guardedF,
            label + "on foot (Redirect) from " + spot + " just beyond the goal door: the shortest way " + shortThrough + " cells through the door, round " + shortRound + "; it came in by "
            + (firstRoomCell.x == int.MinValue ? "nowhere (" + rf.t.ToString("0.0", inv) + " s)" : firstRoomCell == room.Cells[0] ? "the arch" : "cell " + firstRoomCell) + ", through the goal door " + crossedF
            + ", guarded searches " + (hf.RunGuardSearches - searchesBefore) + ", fallbacks " + hf.RunGuardFallbacks);

        // (c) The guard is what keeps it off: from the same spot, a call to the nearest cell more than RunGuardCells from every
        // Run! cell whose shortest way from there runs through the goal door (the door open to that search): the Relay goes
        // through it.
        var throughOut = RunF4Walk(world, spot, 64, 0L);
        var roundOut = RunF4Walk(world, spot, 64, goalEdge);
        var control = new GridCoord(int.MinValue, int.MinValue);
        foreach (var pair in throughOut.OrderBy(x => x.Value).ThenBy(x => x.Key.x).ThenBy(x => x.Key.y))
        {
            if (pair.Value < 4 || (roundOut.TryGetValue(pair.Key, out var dr) && dr <= pair.Value)) continue;
            var nearRoom = false;
            for (var dy = -FrontRoomsMapHunter.RunGuardCells; dy <= FrontRoomsMapHunter.RunGuardCells && !nearRoom; dy++)
            for (var dx = -FrontRoomsMapHunter.RunGuardCells; dx <= FrontRoomsMapHunter.RunGuardCells && !nearRoom; dx++)
                nearRoom = world.RunRoomAt(new GridCoord(pair.Key.x + dx, pair.Key.y + dy)) != null;
            if (nearRoom) continue;
            control = pair.Key;
            break;
        }
        if (control.x == int.MinValue)
        {
            Check(true, label + "control: no cell from " + spot + " whose way runs through the goal door lies clear of every room (none to compare)");
            return;
        }
        var hc = new FrontRoomsMapHunter(world, tuning, body, null, 979);
        hc.DebugPlace(world.CellCenter(spot));
        var before = hc.RunGuardSearches;
        var sentOut = hc.Redirect(new FrontRoomsRelayCall(world.CellCenter(control), 0, FrontRoomsRelayCallCause.Device, true, false, 20f));
        var rc = new DoorRunV3b(hc);
        var lastC = spot;
        var crossedC = false;
        rc.Run(world, feet, axis, 60f, () =>
        {
            var c = world.CellOf(hc.Position);
            if (c != lastC)
            {
                if (MapGrid.EdgeId(c, lastC) == goalEdge) crossedC = true;
                lastC = c;
            }
            return crossedC || c == control;
        });
        Check(sentOut && crossedC && hc.RunGuardSearches == before,
            label + "control: a call to " + control + " (" + throughOut[control] + " cells through the goal door, " + (roundOut.TryGetValue(control, out var rr) ? rr.ToString() : "none") + " round, clear of every room) from the same spot: "
            + "guarded searches " + (hc.RunGuardSearches - before) + ", through the goal door " + crossedC + " (the guard keeps the door shut only to calls into the room)");
    }

    // Walking steps over the built world from a cell (no wall, no glass; doors pass; the edge <paramref name="shut"/> a wall, 0: none).
    static Dictionary<GridCoord, int> RunF4Walk(FrontRoomsMapWorld world, GridCoord from, int cap, long shut)
    {
        var dist = new Dictionary<GridCoord, int> { { from, 0 } };
        var queue = new Queue<GridCoord>();
        queue.Enqueue(from);
        var steps = new[] { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };
        while (queue.Count > 0)
        {
            var c = queue.Dequeue();
            var d = dist[c];
            if (d >= cap) continue;
            foreach (var s in steps)
            {
                var next = new GridCoord(c.x + s.x, c.y + s.y);
                if (dist.ContainsKey(next) || !world.IsBuilt(next)) continue;
                if (shut != 0L && MapGrid.EdgeId(c, next) == shut) continue;
                var p = world.PassageBetween(c, next);
                if (p == FrontRoomsMapWorld.Passage.Wall || p == FrontRoomsMapWorld.Passage.Glass) continue;
                dist[next] = d + 1;
                queue.Enqueue(next);
            }
        }
        return dist;
    }
#endif
}
