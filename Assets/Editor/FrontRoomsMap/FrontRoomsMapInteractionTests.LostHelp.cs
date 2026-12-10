using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using FrontRooms.Map;
using UnityEngine;

// ---------- D, the way out comes to you (20_design.md section 9; Red 2026-11-12 "C+D"; MAP_GENERATION.md "Lost-player help") ----------
// The re-plan round a lost player (FrontRoomsReplan.cs, FrontRoomsMapWorld.Replan.cs, FrontRooms3DGame.LostHelp.cs). LostHelpRows runs:
// ReplanSwitch (the profile's lostReplan off by default, ON in the shipped profile since 2026-11-12 23:3x, once the station dress listens to GoalReplanned),
// ReplanSectors (the seeded direction: integer sectors, a function of the floor seed and the count only, never a heading),
// ReplanNullAsk (floors that never re-plan: every planner with a null ask plans what it planned before, byte for byte),
// ReplanCarve (SetCarve keeping the pins' revisions mid-floor; the one-argument SetCarve unchanged),
// ReplanPlannerPure (asks on the BS1 floors' caches: every new piece's chunk at least 3 rings out, the cone, the normal distances,
// the same answer for the same ask), ReplanWorld (a held floor, the player walked far off: nothing moves while a piece is built or
// left under 30 s; a failed gain rule leaves the carve; the commit leaves every built chunk as it was, puts the new pieces in gone
// chunks 3+ rings out, moves the pins with the goal, keeps the floor key's meaning, retires the bands without a lamp turning in
// view, and retargets the field, the arrows and the beacon; after the key a second re-plan moves X alone, the lock inherited; the
// same pieces with the eye turned round). Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void LostHelpRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        var profile = FrontRoomsLevelProfiles.Resolve();
        var modules = profile.ModuleData();
        var waiting = BsTemplate(ZoneTheme.Level0);
        var desk = BsTemplate(ZoneTheme.Office);
        var floor1 = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out _);
        if (waiting == null || desk == null || floor1 == null) { Check(false, "replan: a stand-in or the profile's station is refused"); return; }
        var floors = new List<BsFloor>();
        for (var seed = BsFirstSeed; seed < BsFirstSeed + BsRowSeeds; seed++) floors.AddRange(BsFloors(profile, modules, floor1, seed, BsLastFloor));
        ReplanSwitch(profile);
        ReplanSectors();
        ReplanNullAsk(profile, modules, floors, waiting, desk);
        ReplanCarve(profile, modules, floors, waiting, desk);
        ReplanPlannerPure(profile, modules, floors, waiting, desk);
        ReplanWorld(roots, profile, modules, floors, waiting, desk);
        // C, the live evacuation sheet (FrontRoomsMapInteractionTests.LostSheet.cs).
        LostSheetRows(roots, profile, floors, waiting, desk);
        // I3 / N5, the office terminals and their FLOOR PLAN page (FrontRoomsMapInteractionTests.OfficeTerminals.cs).
        OfficeTerminalRows(roots, profiles, profile, floors, waiting, desk);
    }

    // The switch: off in a new profile and in the shipped one (D waits for the visual line's GoalReplanned line in the station dress).
    static void ReplanSwitch(FrontRoomsLevelProfile profile)
    {
        var fresh = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
        var off = !fresh.lostReplan;
        UnityEngine.Object.DestroyImmediate(fresh);
        Check(off && profile.lostReplan, "replan switch: a new profile's lostReplan " + !off + ", the shipped profile's " + profile.lostReplan + " (on since the station dress re-dresses on GoalReplanned, 11-12 23:29)");
    }

    // The seeded direction (pure): the eight compass offsets give their sectors, the 22.5-degree borders fall the same way on every
    // platform (integers), SectorGap is symmetric and at most 4; DirectionSector is a function of (seed, count) only and spreads over
    // all eight sectors; ringMin is 3 for build radius 1 and 2 and radius + 1 above.
    static void ReplanSectors()
    {
        const string label = "replan sectors (pure): ";
        var o = new GridCoord(10, -4);
        var want = new[] { 0, 1, 2, 3, 4, 5, 6, 7 };
        var offs = new[] { new GridCoord(5, 0), new GridCoord(5, 5), new GridCoord(0, 5), new GridCoord(-5, 5), new GridCoord(-5, 0), new GridCoord(-5, -5), new GridCoord(0, -5), new GridCoord(5, -5) };
        var bad = new List<string>();
        for (var i = 0; i < 8; i++)
        {
            var s = ReplanAsk.SectorOf(o, o + offs[i]);
            if (s != want[i]) bad.Add(offs[i] + " sector " + s);
        }
        // tan(22.5) = 0.414: (1000, 414) is still +x, (1000, 415) is +x+y.
        if (ReplanAsk.SectorOf(o, o + new GridCoord(1000, 414)) != 0 || ReplanAsk.SectorOf(o, o + new GridCoord(1000, 415)) != 1) bad.Add("the 22.5-degree border");
        for (var a = 0; a < 8; a++)
        for (var b = 0; b < 8; b++)
        {
            var g = ReplanAsk.SectorGap(a, b);
            if (g != ReplanAsk.SectorGap(b, a) || g < 0 || g > 4 || (a == b && g != 0)) bad.Add("gap " + a + "," + b + " = " + g);
        }
        var counts = new int[8];
        var same = true;
        for (var seed = 1; seed <= 800; seed++)
        {
            var s1 = ReplanAsk.DirectionSector(seed, 1);
            counts[s1]++;
            if (s1 != ReplanAsk.DirectionSector(seed, 1)) same = false;
        }
        var spread = counts.Min() >= 60;
        var differ = 0;
        for (var seed = 1; seed <= 100; seed++) if (ReplanAsk.DirectionSector(seed, 1) != ReplanAsk.DirectionSector(seed, 2)) differ++;
        var rings = ReplanAsk.RingMinFor(1) == 3 && ReplanAsk.RingMinFor(2) == 3 && ReplanAsk.RingMinFor(3) == 4;
        Check(bad.Count == 0 && same && spread && differ >= 70 && rings,
            label + "8 compass sectors and the 22.5-degree border in integers, gaps symmetric; DirectionSector(seed, 1) over 800 seeds " + string.Join("/", counts.Select(c => c.ToString()).ToArray())
            + ", the same twice " + same + ", count 2 another sector on " + differ + " of 100 seeds; ringMin 3/3/4 for build radius 1/2/3 " + rings
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(4).ToArray()) : ""));
    }

    // Floors that never re-plan: ChooseExit, ChooseStairExit and the station's Plan with a null ask plan exactly what they planned
    // before on every BS1 floor (the same X, distance, band, counts; the same station, carve hash, misses and tries).
    static void ReplanNullAsk(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "replan null ask (floors that never re-plan): ";
        int exits = 0, stairs = 0, stations = 0;
        var bad = new List<string>();
        foreach (var f in floors)
        {
            FrontRoomsExitPlanner.BandFor(f.floor, out var lo, out var hi);
            var a = FrontRoomsExitPlanner.ChooseExit(FrontRoomsExitPlanner.CacheFor(profile.generation, modules, f.floorSeed, f.floor), f.area, f.door, f.floorSeed, lo, hi);
            var b = FrontRoomsExitPlanner.ChooseExit(FrontRoomsExitPlanner.CacheFor(profile.generation, modules, f.floorSeed, f.floor), f.area, f.door, f.floorSeed, lo, hi, (ReplanAsk)null);
            if (SameExit(a, b)) exits++; else bad.Add(f.Tag + " EXIT " + a.exitCell + " / " + b.exitCell);
            var sa = FrontRoomsExitPlanner.ChooseStairExit(FrontRoomsExitPlanner.CacheFor(profile.generation, modules, f.floorSeed, f.floor), f.area, f.door, f.floorSeed, lo, hi);
            var sb = FrontRoomsExitPlanner.ChooseStairExit(FrontRoomsExitPlanner.CacheFor(profile.generation, modules, f.floorSeed, f.floor), f.area, f.door, f.floorSeed, lo, hi, (ReplanAsk)null);
            if (SameExit(sa, sb)) stairs++; else bad.Add(f.Tag + " stair " + sa.exitCell + " / " + sb.exitCell);
            var pa = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e1), waiting, desk, f.area, f.door, e1);
            var pb = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e2), waiting, desk, f.area, f.door, e2, 1, false, false, null);
            if (SameStation(pa, pb) && pa.floor.miss == pb.floor.miss && pa.floor.tries == pb.floor.tries && pa.floor.walkCells == pb.floor.walkCells && pb.floor.replanRejects == 0) stations++;
            else bad.Add(f.Tag + " station " + StationText(pa) + " / " + StationText(pb));
        }
        Check(bad.Count == 0 && exits == floors.Count && stairs == floors.Count && stations == floors.Count && floors.Count > 0,
            label + "on " + floors.Count + " BS1 floors the same EXIT " + exits + ", walkable stair " + stairs + ", station " + stations + " times"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(4).ToArray()) : ""));
    }

    static bool SameExit(ExitPlan a, ExitPlan b) =>
        a.found == b.found && a.exitCell == b.exitCell && a.frontCell == b.frontCell && a.distance == b.distance && a.bandMin == b.bandMin && a.bandMax == b.bandMax
        && a.candidates == b.candidates && a.deadEnds == b.deadEnds && a.widened == b.widened && a.throughGlass == b.throughGlass && a.stair == b.stair && a.nearestGap == b.nearestGap;

    // SetCarve(carve, keepRevisions): a pin that shifted keeps its revision with true and goes back to 0 with false, and false builds
    // exactly what SetCarve(carve) builds (the floor start's call, unchanged).
    static void ReplanCarve(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "replan carve (keepRevisions): ";
        foreach (var f in floors)
        {
            var cache = BsCache(profile, modules, f, out var exit);
            var plan = FrontRoomsFloorStation.Plan(cache, waiting, desk, f.area, f.door, exit);
            if (!plan.Ready || plan.mapCarve.Pins.Count == 0) continue;
            var carve = plan.mapCarve;
            var pin = carve.Pins[0];
            var at0 = cache.RevisionOf(pin);
            cache.Shift(pin);
            cache.Shift(pin);
            cache.SetCarve(carve, true);
            var kept = cache.RevisionOf(pin);
            var keptOn = cache.Carve == carve && cache.IsPinned(pin);
            cache.SetCarve(carve, false);
            var reset = cache.RevisionOf(pin);
            var hashFalse = CarveEdgeHash(cache, carve);
            var other = BsCache(profile, modules, f, out var exit2);
            FrontRoomsFloorStation.Plan(other, waiting, desk, f.area, f.door, exit2);
            other.Shift(pin);
            other.SetCarve(other.Carve);
            var hashOne = CarveEdgeHash(other, other.Carve);
            Check(at0 == 0 && kept == 2 && keptOn && reset == 0 && hashFalse == hashOne,
                label + f.Tag + ": the pin " + pin + " at revision " + at0 + ", shifted twice, kept " + kept + " by SetCarve(carve, true) (held " + keptOn + "), back to " + reset
                + " by SetCarve(carve, false), whose carved chunks hash as SetCarve(carve)'s (" + hashFalse + " / " + hashOne + ")");
            return;
        }
        Check(false, label + "no BS1 floor has a station");
    }

    // The edges of every chunk a carve touches (FNV-1a).
    static uint CarveEdgeHash(FrontRoomsMapCache cache, FrontRoomsMapCarve carve)
    {
        var h = 2166136261u;
        var touched = carve.Touched.ToList();
        touched.Sort((a, b) => a.x != b.x ? a.x.CompareTo(b.x) : a.y.CompareTo(b.y));
        foreach (var c in touched)
        {
            var o = MapGrid.ChunkOrigin(c);
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var cell = new GridCoord(o.x + i, o.y + j);
                h = (h ^ (uint)cache.Edge(cell, new GridCoord(cell.x + 1, cell.y))) * 16777619u;
                h = (h ^ (uint)cache.Edge(cell, new GridCoord(cell.x, cell.y + 1))) * 16777619u;
            }
        }
        return h;
    }

    // The planners with an ask on the BS1 floors' caches (every chunk counted gone, so only the ring, the cone and the planners' own
    // rules decide), from the arrival door as the "player": every new X lies in the cone with every chunk of its piece 3+ rings out,
    // 6-64 walking cells away; every new station 10-52 walking cells away, E1 in its cone, every carved chunk 3+ rings out, its pins
    // at their revision; the same ask on a fresh cache gives the same answer (determinism; no heading is read anywhere).
    static void ReplanPlannerPure(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "replan planners (pure, BS1 floors): ";
        int exitsFound = 0, stationsFound = 0, tried = 0, exitMin = int.MaxValue, exitMax = 0, walkMin = int.MaxValue, walkMax = 0, ringLeast = int.MaxValue, today = 0;
        var bad = new List<string>();
        var misses = new Dictionary<string, int>();
        foreach (var f in floors)
        {
            tried++;
            if (FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e0), waiting, desk, f.area, f.door, e0).Ready) today++;
            FrontRoomsExitPlanner.BandFor(f.floor, out var lo, out var hi);
            var exit = PureReplanExit(profile, modules, f, lo, hi, out var ask, out var cone, out var cache);
            if (!exit.found) continue;
            exitsFound++;
            var again = PureReplanExit(profile, modules, f, lo, hi, out _, out _, out _);
            if (!SameExit(exit, again)) bad.Add(f.Tag + ": the same ask chose " + exit.exitCell + " then " + again.exitCell);
            var chunks = new HashSet<GridCoord>();
            ReplanAsk.ExitPieceChunks(exit.exitCell, exit.stair, chunks);
            foreach (var c in chunks)
            {
                var r = ReplanAsk.Chebyshev(c, ask.fromChunk);
                ringLeast = Math.Min(ringLeast, r);
                if (r < 3) bad.Add(f.Tag + ": X " + exit.exitCell + "'s piece in ring " + r);
            }
            if (ask.SectorDistance(exit.exitCell) > cone) bad.Add(f.Tag + ": X " + exit.exitCell + " off the cone");
            if (exit.distance < 6 || exit.distance > ReplanAsk.BandTop) bad.Add(f.Tag + ": X " + exit.distance + " walking cells");
            exitMin = Math.Min(exitMin, exit.distance);
            exitMax = Math.Max(exitMax, exit.distance);
            // The station with that X, as frame B asks it: cones 1, 2, 4 x bands 10-20 .. 10-52.
            StartGroupPlan plan = null;
            var stationCone = 0;
            foreach (var c in ReplanAsk.Cones)
            {
                foreach (var top in FrontRoomsMapWorld.ReplanStationBandTops)
                {
                    ask.cone = c;
                    ask.stationBandMin = FrontRoomsFloorStation.WalkMin;
                    ask.stationBandMax = top;
                    plan = FrontRoomsFloorStation.Plan(cache, waiting, desk, f.area, f.door, exit, 1, false, false, ask);
                    if (plan.Ready) { stationCone = c; break; }
                }
                if (plan.Ready) break;
            }
            if (!plan.Ready)
            {
                var key = plan.floor.miss + (plan.floor.replanRejects > 0 ? " (" + plan.floor.replanRejects + " near the player)" : "");
                misses[key] = misses.TryGetValue(key, out var m) ? m + 1 : 1;
                continue;
            }
            stationsFound++;
            var w = plan.floor.walkCells;
            walkMin = Math.Min(walkMin, w);
            walkMax = Math.Max(walkMax, w);
            if (w < FrontRoomsFloorStation.WalkMin || w > 52) bad.Add(f.Tag + ": station " + w + " walking cells");
            if (ask.SectorDistance(plan.layout.e1Out) > stationCone) bad.Add(f.Tag + ": E1 " + plan.layout.e1Out + " off the cone");
            foreach (var c in plan.mapCarve.Touched)
            {
                var r = ReplanAsk.Chebyshev(c, ask.fromChunk);
                ringLeast = Math.Min(ringLeast, r);
                if (r < 3) bad.Add(f.Tag + ": the carve touches ring " + r);
            }
            foreach (var pin in plan.mapCarve.Pins)
                if (cache.RevisionOf(pin) != 0 || !cache.IsPinned(pin)) bad.Add(f.Tag + ": pin " + pin + " revision " + cache.RevisionOf(pin));
        }
        var missText = string.Join(", ", misses.Select(pair => pair.Key + " " + pair.Value).ToArray());
        Check(bad.Count == 0 && exitsFound * 10 >= tried * 8 && stationsFound * 2 >= today,
            label + "from the arrival door of " + tried + " floors (today's station fits " + today + "): a new X on " + exitsFound + " (" + exitMin + "-" + exitMax + " walking cells), a new station on "
            + stationsFound + " (" + walkMin + "-" + walkMax + " walking cells; no fit: " + (missText.Length > 0 ? missText : "none") + "); the nearest ring any new piece touches " + ringLeast
            + "; the same ask twice the same X"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(5).ToArray()) : ""));
    }

    // Frame A's EXIT choice on a fresh BS1 cache from the floor's door, every chunk counted gone, the cone widened 1, 2, 4.
    static ExitPlan PureReplanExit(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, BsFloor f, int lo, int hi, out ReplanAsk ask, out int cone, out FrontRoomsMapCache cache)
    {
        cache = BsCache(profile, modules, f, out _);
        ask = ReplanAsk.For(f.floorSeed, 1, f.door, 2, null);
        cone = 0;
        foreach (var c in ReplanAsk.Cones)
        {
            ask.cone = c;
            var exit = FrontRoomsExitPlanner.ChooseExit(cache, f.area, f.door, f.floorSeed, lo, hi, ask);
            if (!exit.found) continue;
            cone = c;
            return exit;
        }
        return default(ExitPlan);
    }

    // ---------- the held floor ----------

    sealed class ReplanHeld
    {
        public FrontRoomsMapWorld world;
        public BsFloor f;
        public ExitPlan exit;
        public StartGroupPlan plan;
        public Transform eye;
        public Vector3 far;
        public GridCoord player;
        public ReplanProposal waitBuilt, waitRecent, aborted, p;
        public bool abortKept;
        public string why;
    }

    // One BS1 floor held as ChangeFloor holds it (bands on), the player at the door, then walked far off (away from the station and X)
    // with the chunks it left aged past 30 s; frame A at the door, after the walk and after the aging; a gain-rule abort; then frames A
    // and B for real (not committed: the caller snapshots first).
    static ReplanHeld HoldReplan(List<GameObject> roots, FrontRoomsLevelProfile profile, BsFloor f, FloorStationTemplate waiting, FloorStationTemplate desk, float period, float yaw, int away)
    {
        var h = new ReplanHeld { f = f };
        var world = World(roots, profile, period, "MAP INTERACTION TEST / replan " + f.Tag);
        h.world = world;
        world.BuildForCapture();
        h.eye = world.Player;
        world.NextFloor(f.floorSeed, f.floor, new RectInt(f.area.x, f.area.y, 1, 1), f.door);
        world.ZoneKeysOff = true;
        FrontRoomsExitPlanner.BandFor(f.floor, out var lo, out var hi);
        h.exit = FrontRoomsExitPlanner.ChooseExit(world.Cache, f.area, f.door, f.floorSeed, lo, hi);
        if (!h.exit.found) { h.why = "no EXIT"; return h; }
        world.SetExitArea(h.exit.exitCell);
        h.plan = FrontRoomsFloorStation.Plan(world.Cache, waiting, desk, f.area, f.door, h.exit, 1, true, false);
        if (!h.plan.Ready || !world.SetStation(h.plan, h.plan.floor.module) || h.plan.floor.bands == null) { h.why = "no station with bands (" + h.plan.error + ")"; return h; }
        if (world.FloorKeyRule) world.SetExitLocked(true);
        world.SetFloorBands(h.plan.floor.bands, h.plan.layout.station);
        h.eye.position = world.CellCenter(f.door) + Vector3.up * .05f;
        h.eye.rotation = Quaternion.Euler(0f, yaw, 0f);
        world.Begin(h.eye, false);
        world.StreamForTools(h.eye.position, 0f);
        Physics.SyncTransforms();
        var area = f.area;
        // At the door: the station's chunks stand round the player.
        h.waitBuilt = world.ReplanExitStep(f.floor, f.floorSeed, 1, f.door, area, h.exit, false, 1e6f);
        // Away from the station and X: the far chunk's middle cell, `away` chunks out.
        var s = h.plan.layout.station;
        var goal = new Vector2((s.x + s.w * .5f + h.exit.exitCell.x) * .5f, (s.y + s.h * .5f + h.exit.exitCell.y) * .5f);
        var d = new Vector2(f.door.x - goal.x, f.door.y - goal.y);
        var step = Mathf.Abs(d.x) >= Mathf.Abs(d.y) ? new GridCoord(d.x >= 0f ? 1 : -1, 0) : new GridCoord(0, d.y >= 0f ? 1 : -1);
        var farChunk = MapGrid.ChunkOf(f.door) + new GridCoord(step.x * away, step.y * away);
        var o = MapGrid.ChunkOrigin(farChunk);
        h.player = new GridCoord(o.x + 3, o.y + 3);
        h.far = world.CellCenter(h.player) + Vector3.up * .05f;
        h.eye.position = h.far;
        world.StreamForTools(h.far, 0f);
        Physics.SyncTransforms();
        h.waitRecent = world.ReplanExitStep(f.floor, f.floorSeed, 1, h.player, area, h.exit, false, 1e6f);
        // The chunks left behind are aged past shiftAfterSeconds (the player walked on for a minute).
        world.StreamForTools(h.far, 60f);
        if (!world.IsBuilt(h.player)) { h.why = "the far cell " + h.player + " is not a built map cell"; return h; }
        // A gain-rule abort: the station planned, then not nearer: the carve that stood is back.
        var carveBefore = world.Cache.Carve;
        var hashBefore = carveBefore != null ? carveBefore.Hash : null;
        h.aborted = world.ReplanExitStep(f.floor, f.floorSeed, 1, h.player, area, h.exit, false, 10f);
        if (h.aborted.why == null) world.ReplanStationStep(h.aborted, h.player, area, waiting, desk);
        h.abortKept = world.Cache.Carve == carveBefore && (carveBefore == null || carveBefore.Hash == hashBefore) && world.StationLayout.e1In == h.plan.layout.e1In;
        // For real.
        h.p = world.ReplanExitStep(f.floor, f.floorSeed, 1, h.player, area, h.exit, false, 1e6f);
        if (h.p.why != null) { h.why = "frame A: " + h.p.why; return h; }
        if (!world.ReplanStationStep(h.p, h.player, area, waiting, desk)) { h.why = "frame B: " + h.p.why; return h; }
        return h;
    }

    // Every built chunk: its root's id, its cache edges, every cell's lamp mode and every built lamp's mode (FNV-1a per chunk).
    static string ReplanSnapshot(FrontRoomsMapWorld world)
    {
        const System.Reflection.BindingFlags Hidden = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        var byCell = typeof(FrontRoomsMapWorld).GetField("fixtureByCell", Hidden).GetValue(world) as IDictionary;
        System.Reflection.FieldInfo modeField = null;
        var chunks = new List<GridCoord>();
        world.BuiltChunks(chunks);
        chunks.Sort((a, b) => a.x != b.x ? a.x.CompareTo(b.x) : a.y.CompareTo(b.y));
        var sb = new StringBuilder();
        foreach (var c in chunks)
        {
            var root = world.ChunkRoot(c);
            var h = 2166136261u;
            var o = MapGrid.ChunkOrigin(c);
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var cell = new GridCoord(o.x + i, o.y + j);
                h = (h ^ (uint)world.Cache.Edge(cell, new GridCoord(cell.x + 1, cell.y))) * 16777619u;
                h = (h ^ (uint)world.Cache.Edge(cell, new GridCoord(cell.x, cell.y + 1))) * 16777619u;
                h = (h ^ (uint)world.LampModeOf(cell)) * 16777619u;
                if (byCell == null || !byCell.Contains(cell)) continue;
                var fixture = byCell[cell];
                if (modeField == null) modeField = fixture.GetType().GetField("mode");
                h = (h ^ (uint)(int)modeField.GetValue(fixture)) * 16777619u;
            }
            sb.Append(c).Append('#').Append(root != null ? FrontRoomsObjectId.Of(root) : 0).Append('#').Append(h).Append(';');
        }
        return sb.ToString();
    }

    static IDictionary LampModesOf(FrontRoomsMapWorld world)
    {
        const System.Reflection.BindingFlags Hidden = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        return typeof(FrontRoomsMapWorld).GetField("lampModes", Hidden).GetValue(world) as IDictionary;
    }

    static void ReplanWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "replan world: ";
        ReplanHeld h = null;
        var tried = new List<string>();
        var period = 193f;
        foreach (var f in floors)
        {
            if (tried.Count >= 6) break;
            var cache = BsCache(profile, modules, f, out var e);
            if (!FrontRoomsFloorStation.Plan(cache, waiting, desk, f.area, f.door, e, 1, true, false).Ready) continue;
            var held = HoldReplan(roots, profile, f, waiting, desk, period, 0f, 6);
            period += 2f;
            if (held.why == null) { h = held; break; }
            tried.Add(f.Tag + ": " + held.why);
        }
        if (h == null) { Check(false, label + "no held floor re-planned: " + string.Join("; ", tried.ToArray())); return; }
        var world = h.world;
        var p = h.p;
        var f0 = h.f;
        var label1 = label + f0.Tag + ": ";

        // 1. Defer (R5): at the door the station's chunks stand; just walked off they were left under 30 s; aged, it plans.
        var deferOk = h.waitBuilt.scope == ReplanScope.Wait && h.waitRecent.scope == ReplanScope.Wait && p.scope == ReplanScope.Station;
        Check(deferOk && h.abortKept && h.aborted.why != null && h.aborted.why.StartsWith("not nearer"),
            label1 + "at the door " + h.waitBuilt.scope + " (" + h.waitBuilt.why + "); walked off " + h.waitRecent.scope + " (" + h.waitRecent.why + "); aged 60 s " + p.scope
            + "; a gain-rule abort (" + h.aborted.why + ") left the carve and the station as they stood " + h.abortKept);

        // 2. The new pieces: gone, 3+ rings from the player's chunk, normal distances, in the cone.
        var playerChunk = MapGrid.ChunkOf(h.player);
        var bad = new List<string>();
        var ringLeast = int.MaxValue;
        foreach (var c in p.newChunks)
        {
            var r = ReplanAsk.Chebyshev(c, playerChunk);
            ringLeast = Math.Min(ringLeast, r);
            if (r < 3) bad.Add("new piece in ring " + r + " at " + c);
            if (!world.ChunkGone(c)) bad.Add("new piece in a chunk not gone " + c);
        }
        foreach (var c in p.oldChunks)
            if (!world.ChunkGone(c)) bad.Add("old piece in a chunk not gone " + c);
        var walk = p.station != null ? p.station.floor.walkCells : -1;
        if (p.station == null || walk < 10 || walk > 52) bad.Add("station walk " + walk);
        if (p.station != null && p.ask.SectorDistance(p.station.layout.e1Out) > p.stationCone) bad.Add("E1 off its cone");
        if (p.moveExit && (p.exit.distance < 6 || p.exit.distance > ReplanAsk.BandTop || p.ask.SectorDistance(p.exit.exitCell) > p.exitCone)) bad.Add("X " + p.exit.distance + " cells, sector gap " + p.ask.SectorDistance(p.exit.exitCell));
        if (p.ask.sector != ReplanAsk.DirectionSector(f0.floorSeed, 1)) bad.Add("sector " + p.ask.sector);
        Check(bad.Count == 0,
            label1 + "player " + h.player + " chunk " + playerChunk + "; " + p.newChunks.Count + " new-piece chunks, the nearest in ring " + ringLeast + ", all gone; " + p.oldChunks.Count
            + " old-piece chunks all gone; station " + walk + " walking cells (cone +-" + p.stationCone + ", band 10-" + p.stationBandMax + ")"
            + (p.moveExit ? ", X " + p.exit.exitCell + " " + p.exit.distance + " walking cells (cone +-" + p.exitCone + ")" : ", X kept") + ", sector " + p.ask.sector + " = DirectionSector(seed, 1); pre-shifted "
            + p.preShifted + "; plan A " + p.msA.ToString("0.0") + " ms, B " + p.msB.ToString("0.0") + " ms"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(5).ToArray()) : ""));

        // The cue driver bound before the commit (the old TV).
        var driver = world.gameObject.AddComponent<FrontRoomsWayCueDriver>();
        try
        {
            driver.Bind(world, null);
            driver.TickForTools(Dt);
            var oldTv = world.StationBeaconCell;
            var boundOld = driver.Way.Station.HasValue && driver.Way.Station.Value == oldTv && driver.StationFromMap;
            var oldBands = world.FloorBands;
            var oldPins = world.Cache.Carve.Pins.ToList();
            var oldRevision = world.StationRevision;
            var oldExitCell = world.ExitCell;
            var oldStation = h.plan.layout.station;
            var before = ReplanSnapshot(world);
            var modesBefore = new Dictionary<GridCoord, ModuleLamp>();
            foreach (var cell in oldBands.cells.Keys) modesBefore[cell] = world.LampModeOf(cell);
            var built = world.BuiltChunkCount;

            var retired = world.ReplanCommit(p);
            Physics.SyncTransforms();

            // 3. Nothing in view changed (R3): every built chunk's root, edges and lamps as they were; no chunk built or dropped.
            var after = ReplanSnapshot(world);
            Check(before == after && built == world.BuiltChunkCount,
                label1 + "the commit left " + built + " built chunks as they were (roots, edges, lamp modes, built lamps): " + (before == after) + " (commit " + p.msCommit.ToString("0.0") + " ms)");

            // 4. The goal and its pins moved; the floor key keeps its meaning (R6).
            var newPins = p.station.mapCarve.Pins;
            var pinsOk = newPins.All(c => world.Cache.IsPinned(c)) && oldPins.Where(c => !newPins.Contains(c)).All(c => !world.Cache.IsPinned(c));
            var keyOk = world.FloorKeyRule && world.ExitLocked && !world.StationKeyIsTaken && world.HasStation && world.FloorHasStation;
            var moved = world.StationLayout.e1In == p.station.layout.e1In && world.StationRevision == oldRevision + 1 && world.Cache.Carve == p.station.mapCarve
                && (!p.moveExit || (world.ExitCell == p.exit.exitCell && world.ExitCell != oldExitCell)) && (p.moveExit || world.ExitCell == oldExitCell);
            Check(pinsOk && keyOk && moved,
                label1 + "station E1 " + h.plan.layout.e1In + " -> " + world.StationLayout.e1In + ", revision " + oldRevision + " -> " + world.StationRevision + ", X " + oldExitCell + " -> " + world.ExitCell
                + "; " + newPins.Count + " new pins held, " + oldPins.Count(c => !newPins.Contains(c)) + " old pins let go " + pinsOk + "; the floor key rule, the EXIT locked, the key not taken " + keyOk);

            // 5. The bands (R9): off; every band mode on a gone chunk back to Auto now; on a chunk not gone kept until its shift.
            var modes = LampModesOf(world);
            var bandBad = new List<string>();
            int autoNow = 0, held = 0;
            foreach (var pair in modesBefore)
            {
                var cell = pair.Key;
                var chunk = MapGrid.ChunkOf(cell);
                var hold = world.HasExitArea && ReplanAsk.Chebyshev(cell, world.ExitFrontCell) <= FrontRoomsMapWorld.ExitLampHoldCells;
                if (hold || oldBands.At(cell) == FloorBand.Approach || FrontRoomsExitPlanner.InArea(oldStation, cell)) continue;
                if (world.RetiredBandsHold(chunk))
                {
                    if (world.LampModeOf(cell) != pair.Value) bandBad.Add(cell + " held but " + world.LampModeOf(cell) + " (was " + pair.Value + ")");
                    else if (modes.Contains(cell)) held++;
                }
                else if (modes.Contains(cell)) bandBad.Add(cell + " in a gone chunk still " + modes[cell]);
                else autoNow++;
            }
            var bandsOk = world.FloorBands == null && world.RetiredFloorBands == oldBands && world.BandOf(f0.door) == FloorBand.None && retired.had && retired.heldCells == world.RetiredHeldCells;
            Check(bandsOk && bandBad.Count == 0 && retired.autoNow > 0,
                label1 + "bands off " + (world.FloorBands == null) + "; " + retired.autoNow + " band lamps Auto at once (" + autoNow + " band cells read Auto), " + retired.heldCells + " held in " + retired.heldChunks
                + " chunks not gone (" + held + " read their mode)" + (bandBad.Count > 0 ? ": " + string.Join("; ", bandBad.Take(4).ToArray()) : ""));

            // 6. The field, the arrows and the beacon on the new TV (R10).
            driver.Replanned();
            driver.TickForTools(Dt);
            var way = driver.Way;
            var newTv = world.StationBeaconCell;
            way.Refresh();
            var beacon = way.BeaconPath(h.player, out var beaconMetres, out _, out _);
            var routeOk = boundOld && driver.StationFromMap && way.Station.HasValue && way.Station.Value == newTv && newTv != oldTv && way.TargetIsStation && way.Target == newTv
                && !float.IsPositiveInfinity(way.MetresAt(h.player)) && beacon;
            Check(routeOk,
                label1 + "the field's station " + oldTv + " (bound " + boundOld + ") -> " + (way.Station.HasValue ? way.Station.Value.ToString() : "none") + " (the new TV " + newTv + "), target " + (way.HasTarget ? way.Target.ToString() : "none")
                + ", " + way.MetresAt(h.player).ToString("0") + " m from the player, the beacon path " + beacon + " (" + beaconMetres.ToString("0") + " m)");

            // 7. After the key (R6, R8): a second re-plan moves X alone, the station and its carve kept, the lock inherited, sector k = 2.
            var carve = world.Cache.Carve;
            var carveHash = carve.Hash;
            var e1 = world.StationLayout.e1In;
            var took = world.TakeStationKey();
            var x1 = world.ExitCell;
            var p2 = world.ReplanExitStep(f0.floor, f0.floorSeed, 2, h.player, f0.area, p.moveExit ? p.exit : h.exit, false, 1e6f);
            var b2 = p2.why == null && world.ReplanStationStep(p2, h.player, f0.area, waiting, desk);
            if (b2)
            {
                var before2 = ReplanSnapshot(world);
                world.ReplanCommit(p2);
                driver.Replanned();
                driver.TickForTools(Dt);
                var gone2 = p2.newChunks.All(c => ReplanAsk.Chebyshev(c, playerChunk) >= 3);
                var same2 = ReplanSnapshot(world) == before2;
                driver.Way.TryGetTarget(out var target2, out var isStation2);
                Check(took && p2.scope == ReplanScope.Exit && p2.moveExit && !p2.moveStation && world.ExitCell == p2.exit.exitCell && world.ExitCell != x1 && world.Cache.Carve == carve && carve.Hash == carveHash
                      && world.StationLayout.e1In == e1 && world.StationKeyIsTaken && world.ExitLocked && world.FloorKeyRule && gone2 && same2 && p2.ask.sector == ReplanAsk.DirectionSector(f0.floorSeed, 2)
                      && !isStation2 && target2 == FrontRoomsExitPlanner.FrontOf(world.ExitCell),
                    label1 + "after the key: X " + x1 + " -> " + world.ExitCell + " (" + p2.exit.distance + " walking cells, sector " + p2.ask.sector + "), the station and its carve kept " + (world.Cache.Carve == carve && carve.Hash == carveHash)
                    + ", the key taken " + world.StationKeyIsTaken + ", the EXIT locked " + world.ExitLocked + " (E . UNLOCK with the key), built chunks as they were " + same2 + ", the field on N " + target2);
            }
            else Check(false, label1 + "after the key: no second re-plan (" + (p2.why ?? "frame B") + ", scope " + p2.scope + ")");

            // 8. A held band chunk's shift gives its lamps back (the player walks on, the chunk ages out, the revisit shift).
            var heldBefore = world.RetiredHeldCells;
            var further = h.far + new Vector3(0f, 0f, 0f);
            var o = MapGrid.ChunkOrigin(playerChunk + new GridCoord(0, 6));
            further = world.CellCenter(new GridCoord(o.x + 3, o.y + 3)) + Vector3.up * .05f;
            h.eye.position = further;
            world.StreamForTools(further, 0f);
            world.StreamForTools(further, 60f);
            var shifted = world.ShiftDueChunks(MapGrid.ChunkOf(world.CellOf(further)), 12);
            Check(heldBefore == 0 || world.RetiredHeldCells < heldBefore,
                label1 + "after walking on and a minute: " + shifted + " revisit shifts taken, held band cells " + heldBefore + " -> " + world.RetiredHeldCells);
        }
        finally { driver.Unbind(); }

        // 9. The direction is the floor's, never the heading: the same floor held again with the eye turned round plans the same pieces.
        var turned = HoldReplan(roots, profile, f0, waiting, desk, period + 7f, 180f, 6);
        var sameTurned = turned.why == null && turned.p.station != null && turned.p.station.layout.e1In == p.station.layout.e1In && turned.p.moveExit == p.moveExit
            && (!p.moveExit || turned.p.exit.exitCell == p.exit.exitCell);
        Check(sameTurned,
            label1 + "the eye turned 180 degrees plans " + (turned.why ?? ("E1 " + turned.p.station.layout.e1In + (turned.p.moveExit ? ", X " + turned.p.exit.exitCell : ""))) + " as before (E1 " + p.station.layout.e1In
            + (p.moveExit ? ", X " + p.exit.exitCell : "") + ")");
    }
}
