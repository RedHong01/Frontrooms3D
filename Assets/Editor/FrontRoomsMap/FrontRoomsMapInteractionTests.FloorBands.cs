using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- Project 2's floor bands (MAP_GENERATION.md "Floor bands"; Red, 2026-11-12, in the map line's chat) ----------
// The level profile's floorBands (R1-R3) and floorBandStation (R4): on in FrontRoomsLevel0 since 2026-11-12 (Red: turn them on now); a new profile keeps both off. FloorBandRows runs the rows:
// FloorBandsSwitch (both off in the profile and by default; Plan's defaults give no bands and the plan of before, and bands alone never
// move the station), FloorBandsPlanner (R1 on the BS1 floors against this test's own walks over the carved cache), FloorBandsStation
// (R4: the plan of before wherever today's station already stands outside the arrival zone and Pressure; the fit rate and the arrival
// zone with and without it), FloorBandsWorld (R2 on a held floor: each band's lamps built in their mode, the station's own lamps kept,
// no lamp turned to a mode that blinks; NextFloor forgets the bands), FloorBandsPiles (R3's chance, pure). FloorBandFitBatch is the
// 100-run read-out (not a row). Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void FloorBandRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        var profile = FrontRoomsLevelProfiles.Resolve();
        var modules = profile.ModuleData();
        var waiting = BsTemplate(ZoneTheme.Level0);
        var desk = BsTemplate(ZoneTheme.Office);
        var floor1 = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out _);
        if (waiting == null || desk == null || floor1 == null) { Check(false, "floor bands: a stand-in or the profile's station is refused"); return; }
        var floors = new List<BsFloor>();
        for (var seed = BsFirstSeed; seed < BsFirstSeed + BsRowSeeds; seed++) floors.AddRange(BsFloors(profile, modules, floor1, seed, BsLastFloor));
        FloorBandsSwitch(profile, modules, floors, waiting, desk);
        var held = FloorBandsPlanner(profile, modules, floors, waiting, desk);
        FloorBandsStation(profile, modules, floors, waiting, desk);
        if (held != null) FloorBandsWorld(roots, profile, held, waiting, desk);
        else Check(false, "floor bands world: no floor of " + floors.Count + " gave bands");
        FloorBandsPiles();
        FloorBandsStrength();
    }

    static bool SameStation(StartGroupPlan a, StartGroupPlan b) =>
        a.Ready == b.Ready && (!a.Ready || (a.mapCarve.Hash == b.mapCarve.Hash && a.layout.e1In == b.layout.e1In && a.floor.module == b.floor.module));

    static string StationText(StartGroupPlan p) => p.Ready ? "E1 " + p.layout.e1In + " hash " + p.mapCarve.Hash : "none (" + p.floor.miss + ")";

    // The switch: both off in the profile the game reads and in a new profile; Plan with its defaults, with both switches false and
    // with bands alone plans the same station (and the same misses and carves) on the BS1 floors, and only bands asked give bands.
    static void FloorBandsSwitch(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "floor bands switch: ";
        var fresh = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
        var defaultsOff = !fresh.floorBands && !fresh.floorBandStation && fresh.floorBandStrength == FloorBandStrength.Strong;
        UnityEngine.Object.DestroyImmediate(fresh);
        int planned = 0, same = 0, banded = 0;
        var bad = new List<string>();
        foreach (var f in floors)
        {
            var plain = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e0), waiting, desk, f.area, f.door, e0);
            var off = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e1), waiting, desk, f.area, f.door, e1, 1, false, false);
            var bands = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e2), waiting, desk, f.area, f.door, e2, 1, true, false);
            planned++;
            if (plain.floor.bands != null || off.floor.bands != null) bad.Add(f.Tag + ": bands without asking");
            var sameAll = SameStation(plain, off) && SameStation(plain, bands) && plain.floor.miss == off.floor.miss && plain.floor.miss == bands.floor.miss
                && plain.floor.tries == off.floor.tries && plain.floor.tries == bands.floor.tries;
            if (sameAll) same++;
            else bad.Add(f.Tag + ": the plan moved (" + StationText(plain) + " / " + StationText(off) + " / " + StationText(bands) + ")");
            if (bands.Ready && bands.floor.bands == null) bad.Add(f.Tag + ": asked and fit, no bands");
            if (bands.Ready && bands.floor.bands != null) banded++;
            if (!bands.Ready && bands.floor.bands != null) bad.Add(f.Tag + ": bands with no station");
        }
        Check(profile.floorBands && profile.floorBandStation && profile.floorBandStrength == FloorBandStrength.Strong && defaultsOff && bad.Count == 0 && same == planned && banded > 0,
            label + "the profile's floorBands " + profile.floorBands + ", floorBandStation " + profile.floorBandStation + " and floorBandStrength " + profile.floorBandStrength
            + " (the shipped profile has both on since 11-12), a new profile's both off and Strong " + defaultsOff
            + "; Plan's defaults, both switches false and bands alone plan the same on " + same + " of " + planned + " BS1 floors (" + banded + " fits carry bands when asked)"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(4).ToArray()) : ""));
    }

    // R1 on every BS1 floor that fits: this test's own walks (BsWalk) over the carved cache against the bands. Returns the first floor
    // whose bands R2 darkens on at least 3 Pressure cells, for the world row.
    static BsFloor FloorBandsPlanner(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "floor bands planner: ";
        BsFloor held = null;
        int fits = 0, forks = 0, routeMin = int.MaxValue, routeMax = 0, calmMin = int.MaxValue, calmMax = 0, pressMin = int.MaxValue, pressMax = 0;
        var bad = new List<string>();
        foreach (var f in floors)
        {
            var cache = BsCache(profile, modules, f, out var exit);
            var plan = FrontRoomsFloorStation.Plan(cache, waiting, desk, f.area, f.door, exit, 1, true, false);
            if (!plan.Ready) continue;
            fits++;
            var b = plan.floor.bands;
            var why = FloorBandsWhy(cache, f, exit, plan, b);
            if (why != null) { bad.Add(f.Tag + ": " + why); continue; }
            routeMin = Math.Min(routeMin, b.route);
            routeMax = Math.Max(routeMax, b.route);
            calmMin = Math.Min(calmMin, b.calmCells);
            calmMax = Math.Max(calmMax, b.calmCells);
            pressMin = Math.Min(pressMin, b.pressureCells);
            pressMax = Math.Max(pressMax, b.pressureCells);
            if (b.hasFork) forks++;
            var dark = 0;
            foreach (var pair in b.cells)
                if (FrontRoomsMapWorld.BandLampMode(cache.Generator.Seed, pair.Key, pair.Value) == ModuleLamp.Dim || FrontRoomsMapWorld.BandLampMode(cache.Generator.Seed, pair.Key, pair.Value) == ModuleLamp.Off) dark++;
            if (held == null && dark >= 3) held = f;
        }
        Check(fits > 0 && bad.Count == 0 && forks == fits,
            label + fits + " of " + floors.Count + " BS1 floors fit and carry bands: route " + routeMin + "-" + routeMax + " cells, Calm " + calmMin + "-" + calmMax + " cells, Pressure "
            + pressMin + "-" + pressMax + " cells, a fork on " + forks + "; each band checked against this test's walks over the carved cache"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(4).ToArray()) : ""));
        return held;
    }

    // Null when one floor's bands keep R1, else the first break.
    static string FloorBandsWhy(FrontRoomsMapCache cache, BsFloor f, ExitPlan exit, StartGroupPlan plan, FloorBands b)
    {
        if (b == null) return "no bands";
        var n = exit.frontCell;
        var x = exit.exitCell;
        if (b.front != n || b.door != f.door) return "N " + b.front + ", door " + b.door;
        if (b.route != exit.distance - 1) return "route " + b.route + ", the EXIT's walk " + exit.distance;
        if (b.calmMax != (b.route + 3) / 4 || b.pressureMax != (b.route + 2) / 3) return "reaches " + b.calmMax + " / " + b.pressureMax + " for L " + b.route;
        var fromDoor = BsWalk(cache, f.area, x, f.door, b.route + 1);
        var fromN = BsWalk(cache, f.area, x, n, b.route);
        if (!fromDoor.TryGetValue(n, out var route) || route != b.route) return "this test walks " + (fromDoor.ContainsKey(n) ? route.ToString() : "no way") + " to N";
        var approach = 0;
        foreach (var pair in b.cells)
        {
            var c = pair.Key;
            var near = Math.Max(Math.Abs(c.x - n.x), Math.Abs(c.y - n.y)) <= FloorBands.ApproachCells;
            if (pair.Value == FloorBand.Approach)
            {
                if (!near) return "Approach at " + c;
                approach++;
                continue;
            }
            if (near) return pair.Value + " inside the 5 x 5 at " + c;
            if (FrontRoomsExitPlanner.InArea(f.area, c) || c == x) return pair.Value + " in the start area or X at " + c;
            var d = fromDoor.TryGetValue(c, out var a) ? a : int.MaxValue;
            var e = fromN.TryGetValue(c, out var z) ? z : int.MaxValue;
            if (pair.Value == FloorBand.Calm && d > b.calmMax) return "Calm " + c + " walks " + d + " from the door";
            if (pair.Value == FloorBand.Pressure && e > b.pressureMax) return "Pressure " + c + " walks " + e + " from N";
            if (pair.Value != FloorBand.Calm && pair.Value != FloorBand.Pressure) return "band " + pair.Value + " at " + c;
        }
        if (approach != 25 || b.approachCells != 25) return approach + " Approach cells";
        // Every cell within a reach has that band (Calm before Pressure), and no cell lies within both.
        foreach (var pair in fromDoor)
        {
            var c = pair.Key;
            if (Math.Max(Math.Abs(c.x - n.x), Math.Abs(c.y - n.y)) <= FloorBands.ApproachCells || pair.Value > b.calmMax) continue;
            if (b.At(c) != FloorBand.Calm) return c + " walks " + pair.Value + " from the door but reads " + b.At(c);
            if (fromN.TryGetValue(c, out var both) && both <= b.pressureMax) return c + " lies within both reaches";
        }
        foreach (var pair in fromN)
        {
            var c = pair.Key;
            if (Math.Max(Math.Abs(c.x - n.x), Math.Abs(c.y - n.y)) <= FloorBands.ApproachCells || pair.Value > b.pressureMax) continue;
            if (b.At(c) != FloorBand.Pressure) return c + " walks " + pair.Value + " from N but reads " + b.At(c);
        }
        if (b.calmCells + b.pressureCells + b.approachCells != b.cells.Count) return "counts " + b.calmCells + "/" + b.pressureCells + "/" + b.approachCells + " of " + b.cells.Count;
        // The door's cell is Calm, or Approach when N lies within 2 cells of it (through a wall: the walk still runs L cells).
        if (b.At(f.door) != FloorBand.Calm && b.At(f.door) != FloorBand.Approach) return "the door's cell reads " + b.At(f.door);
        if (!b.hasFork || !plan.walk.Contains(b.fork) || !fromDoor.TryGetValue(b.fork, out var fa) || !fromN.TryGetValue(b.fork, out var fz) || fa + fz != b.route)
            return "the fork " + (b.hasFork ? b.fork.ToString() : "none");
        // The fork is the walk's last cell on a shortest walk from the door to N.
        for (var i = plan.walk.IndexOf(b.fork) + 1; i < plan.walk.Count; i++)
            if (fromDoor.TryGetValue(plan.walk[i], out var wa) && fromN.TryGetValue(plan.walk[i], out var wz) && wa + wz == b.route)
                return "the station walk is on a shortest walk again at " + plan.walk[i] + " after the fork " + b.fork;
        return null;
    }

    // R4 on the BS1 floors. Where today's station already stands outside the arrival zone and Pressure, R4 plans the same station:
    // the candidates it tries before it are some of those tried before it today. Over all floors: the fit rate (at least 90 % of
    // today's), and no fewer stations outside the arrival zone, no more in Pressure.
    static void FloorBandsStation(FrontRoomsLevelProfile profile, List<RoomModuleData> modules, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "floor bands R4: ";
        int fitOff = 0, fitOn = 0, outOff = 0, outOn = 0, pressOff = 0, pressOn = 0, kept = 0, keptOf = 0;
        var bad = new List<string>();
        foreach (var f in floors)
        {
            var raw = BsCache(profile, modules, f, out var exit);
            var toN = BsWalk(raw, f.area, exit.exitCell, f.door, exit.distance + 1);
            var route = toN.TryGetValue(exit.frontCell, out var r) ? r : 0;
            var fromN = route > 0 ? BsWalk(raw, f.area, exit.exitCell, exit.frontCell, route) : new Dictionary<GridCoord, int>();
            var pmax = FrontRoomsFloorStation.PressureMax(route);
            var gen = raw.Generator;
            var arrival = gen.ZoneOf(f.door).id;
            var off = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e1), waiting, desk, f.area, f.door, e1);
            var on = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e2), waiting, desk, f.area, f.door, e2, 1, false, true);
            var offOut = off.Ready && gen.ZoneOf(off.layout.e1Out).id != arrival;
            var onOut = on.Ready && gen.ZoneOf(on.layout.e1Out).id != arrival;
            var offPress = off.Ready && fromN.TryGetValue(off.layout.e1Out, out var po) && po <= pmax;
            var onPress = on.Ready && fromN.TryGetValue(on.layout.e1Out, out var pn) && pn <= pmax;
            if (off.Ready) fitOff++;
            if (on.Ready) fitOn++;
            if (offOut) outOff++;
            if (onOut) outOn++;
            if (offPress) pressOff++;
            if (onPress) pressOn++;
            if (off.Ready && offOut && !offPress)
            {
                keptOf++;
                if (SameStation(off, on)) kept++;
                else bad.Add(f.Tag + ": " + StationText(off) + " became " + StationText(on));
            }
            if (on.Ready && on.floor.bands != null) bad.Add(f.Tag + ": R4 alone gave bands");
        }
        Check(bad.Count == 0 && kept == keptOf && fitOn * 10 >= fitOff * 9 && outOn >= outOff && pressOn <= pressOff,
            label + "on " + floors.Count + " BS1 floors, stations off / on " + fitOff + " / " + fitOn + ", outside the arrival zone " + outOff + " / " + outOn + ", E1 in Pressure "
            + pressOff + " / " + pressOn + "; the same station on " + kept + " of " + keptOf + " floors whose station already stood outside both"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(4).ToArray()) : ""));
    }

    // R2 on one floor held as ChangeFloor holds it (BsWorld's steps, the bands set after SetStation and before Begin): every band cell
    // reads its band's mode (Calm and the fork Steady, Pressure as before or darker, Approach the hold's), the station's cells their
    // module's lamps, a built lamp the mode it reads, and no lamp a blinking mode it did not have; then NextFloor forgets the bands.
    static void FloorBandsWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, BsFloor f, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        var label = "floor bands world (" + f.Tag + "): ";
        var world = World(roots, profile, 187f, "MAP INTERACTION TEST / floor bands");
        world.BuildForCapture();
        var eye = world.Player;
        world.NextFloor(f.floorSeed, f.floor, new RectInt(f.area.x, f.area.y, 1, 1), f.door);
        world.ZoneKeysOff = true;
        FrontRoomsExitPlanner.BandFor(f.floor, out var lo, out var hi);
        var exit = FrontRoomsExitPlanner.ChooseExit(world.Cache, f.area, f.door, f.floorSeed, lo, hi);
        world.SetExitArea(exit.exitCell);
        var plan = FrontRoomsFloorStation.Plan(world.Cache, waiting, desk, f.area, f.door, exit, 1, true, false);
        if (!plan.Ready || !world.SetStation(plan, plan.floor.module) || plan.floor.bands == null) { Check(false, label + "no station or no bands (" + plan.error + ")"); return; }
        if (world.FloorKeyRule) world.SetExitLocked(true);
        var b = plan.floor.bands;
        var s = plan.layout.station;
        var before = new Dictionary<GridCoord, ModuleLamp>();
        foreach (var cell in b.cells.Keys) before[cell] = world.LampModeOf(cell);
        for (var j = s.y; j < s.y + s.h; j++)
        for (var i = s.x; i < s.x + s.w; i++) before[new GridCoord(i, j)] = world.LampModeOf(new GridCoord(i, j));
        if (b.hasFork) before[b.fork] = world.LampModeOf(b.fork);
        var noneBefore = world.FloorBands == null && world.BandOf(b.door) == FloorBand.None;
        var seed = world.Cache.Generator.Seed;
        var lamps = world.SetFloorBands(b, s);
        eye.position = world.CellCenter(f.door) + Vector3.up * .05f;
        world.Begin(eye, false);
        world.StreamForTools(eye.position, 0f);
        world.StreamForTools(world.CellCenter(exit.frontCell) + Vector3.up * .05f, 0f);
        Physics.SyncTransforms();

        const System.Reflection.BindingFlags Hidden = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance;
        var byCellField = typeof(FrontRoomsMapWorld).GetField("fixtureByCell", Hidden);
        var byCell = byCellField != null ? byCellField.GetValue(world) as IDictionary : null;
        System.Reflection.FieldInfo modeField = null;
        int built = 0, calmLamps = 0, darker = 0, stationKept = 0, stationCells = 0;
        var bad = new List<string>();
        foreach (var cell in before.Keys)
        {
            var band = b.At(cell);
            var now = world.LampModeOf(cell);
            var was = before[cell];
            var inStation = FrontRoomsExitPlanner.InArea(s, cell);
            ModuleLamp want;
            if (inStation || world.IsReserved(cell) || was == ModuleLamp.Off) want = was;
            else if (b.hasFork && cell == b.fork) want = ModuleLamp.Steady;
            else
            {
                var m = FrontRoomsMapWorld.BandLampMode(seed, cell, band);
                want = m == ModuleLamp.Auto ? was : m;
            }
            if (now != want) bad.Add(cell + " " + band + (inStation ? " (station)" : "") + " reads " + now + ", wanted " + want);
            if (now != was && (now == ModuleLamp.Dead || now == ModuleLamp.Failing || now == ModuleLamp.Stutter)) bad.Add(cell + " blinks now: " + now + ", was " + was);
            if (inStation)
            {
                stationCells++;
                if (now == was) stationKept++;
            }
            if (!inStation && was != ModuleLamp.Off && band == FloorBand.Calm && now == ModuleLamp.Steady) calmLamps++;
            if (!inStation && band == FloorBand.Pressure && now != was && (now == ModuleLamp.Dim || now == ModuleLamp.Off)) darker++;
            if (byCell == null || !byCell.Contains(cell)) continue;
            var fixture = byCell[cell];
            if (modeField == null) modeField = fixture.GetType().GetField("mode");
            built++;
            var mode = (int)modeField.GetValue(fixture);
            if (now != ModuleLamp.Auto && mode != (int)now - 1) bad.Add(cell + " built in mode " + mode + ", reads " + now);
        }
        var counts = lamps.lamps == lamps.steady + lamps.dim + lamps.off && lamps.cells >= lamps.lamps && lamps.dim + lamps.off >= 1 && darker >= 1 && darker <= lamps.dim + lamps.off;
        var kept = world.FloorBands == b && world.BandOf(b.door) == b.At(b.door) && world.BandOf(b.front) == FloorBand.Approach;
        world.NextFloor(f.floorSeed, f.floor, new RectInt(f.area.x, f.area.y, 1, 1), f.door);
        var forgot = world.FloorBands == null && world.BandOf(b.door) == FloorBand.None;
        Check(bad.Count == 0 && noneBefore && counts && kept && forgot && byCell != null && built > 0 && stationKept == stationCells,
            label + "SetFloorBands before Begin set " + lamps.cells + " cells (" + lamps.lamps + " with a lamp: " + lamps.steady + " Steady, " + lamps.dim + " Dim, " + lamps.off + " Off); after Begin "
            + calmLamps + " Calm lamps Steady, " + darker + " Pressure lamps darker, " + stationKept + " of " + stationCells + " station cells as their module, " + built
            + " band lamps built in the mode they read; the bands kept " + kept + " and forgotten by NextFloor " + forgot
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(5).ToArray()) : ""));
    }

    // R3's chance, pure (FrontRoomsMapWorld.BandPileChance): as it was with no bands or in Mid; none in a room with a Calm cell or one
    // in N's 5 x 5 (a room beside it keeps its chance); at least 0.6 when the room's centre cell is Pressure, the chunk's origin added.
    static void FloorBandsPiles()
    {
        const string label = "floor bands piles (R3): ";
        var b = new FloorBands { route = 16, calmMax = 4, pressureMax = 6, door = new GridCoord(0, 0), front = new GridCoord(40, 40) };
        for (var dy = -2; dy <= 2; dy++)
        for (var dx = -2; dx <= 2; dx++) b.cells[new GridCoord(40 + dx, 40 + dy)] = FloorBand.Approach;
        b.cells[new GridCoord(2, 2)] = FloorBand.Calm;
        for (var y = 30; y < 36; y++)
        for (var x = 30; x < 36; x++) b.cells[new GridCoord(x, y)] = FloorBand.Pressure;
        var o = new GridCoord(0, 0);
        var none = FrontRoomsMapWorld.BandPileChance(null, o, 0, 0, 4, 4, .35f);
        var calm = FrontRoomsMapWorld.BandPileChance(b, o, 1, 1, 4, 4, .35f);
        var touchesN = FrontRoomsMapWorld.BandPileChance(b, o, 42, 38, 4, 4, .35f);
        var besideN = FrontRoomsMapWorld.BandPileChance(b, o, 43, 38, 4, 4, .35f);
        var pressure = FrontRoomsMapWorld.BandPileChance(b, o, 30, 30, 5, 5, .35f);
        var pressureHigh = FrontRoomsMapWorld.BandPileChance(b, o, 30, 30, 5, 5, .8f);
        var mid = FrontRoomsMapWorld.BandPileChance(b, o, 10, 10, 4, 4, .35f);
        var inChunk = FrontRoomsMapWorld.BandPileChance(b, new GridCoord(24, 24), 6, 6, 5, 5, .35f);
        Check(none == .35f && calm == 0f && touchesN == 0f && besideN == .35f && pressure == .6f && pressureHigh == .8f && mid == .35f && inChunk == .6f,
            label + "no bands " + none + ", a room with a Calm cell " + calm + ", touching N's 5 x 5 " + touchesN + ", beside it " + besideN + ", Pressure centre " + pressure + " (" + pressureHigh
            + " from 0.8), Mid " + mid + ", Pressure in a chunk at (24, 24) " + inChunk);
    }

    // R2's strengths, pure (FrontRoomsMapWorld.BandLampMode over 4,800 cells of three seeds): Calm Steady and Approach / Mid left alone
    // at every strength; Strong (Red's pick) as the default call; Off darkens nothing; each step darkens every cell the step below it did; Strong
    // darkens every Pressure cell, Off on exactly Light's darkened cells; no strength gives a mode that blinks; shares near 1/4, 1/2, 1.
    static void FloorBandsStrength()
    {
        const string label = "floor bands strength (R2, pure): ";
        int total = 0, light = 0, medium = 0, strong = 0, strongOff = 0;
        var bad = new List<string>();
        foreach (var seed in new[] { 2554, 20261001, 7 })
        for (var y = -20; y < 20; y++)
        for (var x = -20; x < 20; x++)
        {
            var cell = new GridCoord(x, y);
            foreach (var band in new[] { FloorBand.Calm, FloorBand.Approach, FloorBand.Mid })
                foreach (FloorBandStrength st in Enum.GetValues(typeof(FloorBandStrength)))
                {
                    var m = FrontRoomsMapWorld.BandLampMode(seed, cell, band, st);
                    if (m != (band == FloorBand.Calm ? ModuleLamp.Steady : ModuleLamp.Auto)) bad.Add(band + " " + st + " at " + cell + " gives " + m);
                }
            var off = FrontRoomsMapWorld.BandLampMode(seed, cell, FloorBand.Pressure, FloorBandStrength.Off);
            var l = FrontRoomsMapWorld.BandLampMode(seed, cell, FloorBand.Pressure, FloorBandStrength.Light);
            var md = FrontRoomsMapWorld.BandLampMode(seed, cell, FloorBand.Pressure, FloorBandStrength.Medium);
            var s = FrontRoomsMapWorld.BandLampMode(seed, cell, FloorBand.Pressure, FloorBandStrength.Strong);
            total++;
            if (s != FrontRoomsMapWorld.BandLampMode(seed, cell, FloorBand.Pressure)) bad.Add("Strong differs from the default at " + cell);
            if (off != ModuleLamp.Auto) bad.Add("Off darkens " + cell);
            foreach (var m in new[] { l, md, s })
                if (m != ModuleLamp.Auto && m != ModuleLamp.Dim && m != ModuleLamp.Off) bad.Add("a blinking mode " + m + " at " + cell);
            if (l != ModuleLamp.Auto) light++;
            if (md != ModuleLamp.Auto) medium++;
            if (s != ModuleLamp.Auto) strong++;
            if (s == ModuleLamp.Off) strongOff++;
            if (l != ModuleLamp.Auto && md == ModuleLamp.Auto) bad.Add("Medium leaves Light's " + cell);
            if (s == ModuleLamp.Auto) bad.Add("Strong leaves " + cell);
            if ((s == ModuleLamp.Off) != (l != ModuleLamp.Auto)) bad.Add("Strong's Off is not Light's set at " + cell);
        }
        var shares = Math.Abs(light / (double)total - .25) < .03 && Math.Abs(medium / (double)total - .5) < .03 && strong == total && Math.Abs(strongOff / (double)total - .25) < .03;
        Check(bad.Count == 0 && shares,
            label + total + " Pressure cells: Light darkens " + light + ", Medium " + medium + ", Strong " + strong + " (" + strongOff + " Off); Calm Steady and Approach / Mid left alone at every strength"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(4).ToArray()) : ""));
    }

    /// <summary>
    /// The floor bands' read-out over BS1's 100 runs from 20261001 (-bsFitSeeds N) x floors 2-5, each floor as ChangeFloor makes it
    /// (BsFloors, BsCache): per floor the station fit with R4 off and on, stations outside the arrival zone and with E1 in Pressure,
    /// and with bands (R1) the route, Calm and Pressure cells and forks. Writes Verification/floor-band-fit.txt. Headless:
    /// -executeMethod FrontRoomsMapInteractionTests.FloorBandFitBatch -quit.
    /// </summary>
    public static void FloorBandFitBatch()
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var profile = FrontRoomsLevelProfiles.Resolve();
        var modules = profile.ModuleData();
        var seeds = BsFitSeeds;
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i + 1 < args.Length; i++)
            if (args[i] == "-bsFitSeeds" && int.TryParse(args[i + 1], out var v)) seeds = v;
        var floor1 = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out _);
        var waiting = BsTemplate(ZoneTheme.Level0);
        var desk = BsTemplate(ZoneTheme.Office);
        if (waiting == null || desk == null || floor1 == null) { Debug.LogError("[FloorBandFit] a stand-in or the profile's station is refused"); return; }
        var floors = new List<BsFloor>();
        for (var seed = BsFirstSeed; seed < BsFirstSeed + seeds; seed++) floors.AddRange(BsFloors(profile, modules, floor1, seed, BsLastFloor));
        var lines = new List<string>();
        lines.Add("Floor bands read-out: " + seeds + " runs from " + BsFirstSeed + ", floors 2-" + BsLastFloor + " (" + floors.Count + " floors), the stand-in stations, tier = floor");
        lines.Add("floor | floors | fit R4 off / on | outside the arrival zone off / on | E1 in Pressure off / on | bands: route min-mean-max | Calm cells min-mean-max | Pressure cells min-mean-max | forks | plan ms mean off / on");
        for (var fl = 2; fl <= BsLastFloor; fl++)
        {
            int total = 0, fitOff = 0, fitOn = 0, outOff = 0, outOn = 0, pressOff = 0, pressOn = 0, forks = 0, banded = 0;
            int rMin = int.MaxValue, rMax = 0, rSum = 0, cMin = int.MaxValue, cMax = 0, cSum = 0, pMin = int.MaxValue, pMax = 0, pSum = 0;
            double msOff = 0, msOn = 0;
            foreach (var f in floors)
            {
                if (f.floor != fl) continue;
                total++;
                var raw = BsCache(profile, modules, f, out var exit);
                var toN = BsWalk(raw, f.area, exit.exitCell, f.door, exit.distance + 1);
                var route = toN.TryGetValue(exit.frontCell, out var r) ? r : 0;
                var fromN = route > 0 ? BsWalk(raw, f.area, exit.exitCell, exit.frontCell, route) : new Dictionary<GridCoord, int>();
                var pmax = FrontRoomsFloorStation.PressureMax(route);
                var gen = raw.Generator;
                var arrival = gen.ZoneOf(f.door).id;
                var off = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e1), waiting, desk, f.area, f.door, e1, 1, true, false);
                var on = FrontRoomsFloorStation.Plan(BsCache(profile, modules, f, out var e2), waiting, desk, f.area, f.door, e2, 1, false, true);
                msOff += off.planMs;
                msOn += on.planMs;
                if (off.Ready)
                {
                    fitOff++;
                    if (gen.ZoneOf(off.layout.e1Out).id != arrival) outOff++;
                    if (fromN.TryGetValue(off.layout.e1Out, out var po) && po <= pmax) pressOff++;
                    var b = off.floor.bands;
                    if (b != null)
                    {
                        banded++;
                        if (b.hasFork) forks++;
                        rMin = Math.Min(rMin, b.route); rMax = Math.Max(rMax, b.route); rSum += b.route;
                        cMin = Math.Min(cMin, b.calmCells); cMax = Math.Max(cMax, b.calmCells); cSum += b.calmCells;
                        pMin = Math.Min(pMin, b.pressureCells); pMax = Math.Max(pMax, b.pressureCells); pSum += b.pressureCells;
                    }
                }
                if (on.Ready)
                {
                    fitOn++;
                    if (gen.ZoneOf(on.layout.e1Out).id != arrival) outOn++;
                    if (fromN.TryGetValue(on.layout.e1Out, out var pn) && pn <= pmax) pressOn++;
                }
            }
            if (total == 0) continue;
            var inv = System.Globalization.CultureInfo.InvariantCulture;
            string Pct(int a, int of) => of == 0 ? "-" : (100.0 * a / of).ToString("0.0", inv) + " %";
            string Mean(int sum, int of) => of == 0 ? "-" : ((double)sum / of).ToString("0.0", inv);
            lines.Add(fl + " | " + total + " | " + Pct(fitOff, total) + " / " + Pct(fitOn, total) + " | " + Pct(outOff, fitOff) + " / " + Pct(outOn, fitOn) + " | " + Pct(pressOff, fitOff) + " / " + Pct(pressOn, fitOn)
                + " | " + (banded == 0 ? "-" : rMin + "-" + Mean(rSum, banded) + "-" + rMax) + " | " + (banded == 0 ? "-" : cMin + "-" + Mean(cSum, banded) + "-" + cMax) + " | "
                + (banded == 0 ? "-" : pMin + "-" + Mean(pSum, banded) + "-" + pMax) + " | " + forks + " of " + banded + " | " + (msOff / total).ToString("0.0", inv) + " / " + (msOn / total).ToString("0.0", inv));
        }
        lines.Add("Run time " + watch.Elapsed.TotalSeconds.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " s");
        var path = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "floor-band-fit.txt");
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        File.WriteAllText(path, string.Join("\n", lines.ToArray()) + "\n");
        foreach (var line in lines) Debug.Log("[FloorBandFit] " + line);
    }
}
