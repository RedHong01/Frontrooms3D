using System;
using System.Collections.Generic;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- A97 item 6, the lamp circuits and the Relay's ground (research/relay_pursuit/50_lamp_territory.md 2.2-2.6) ----------
// TerritoryRows runs the rows: TerritorySwitch (the profile's territoryShed off in a new profile, on in the shipped one since 2026-12-16; LampFx.Shed
// appended after Dip, Sag and Warn; its default envelope), TerritoryPartition (FrontRoomsLampCircuits over 6 seeds x 9 x 9 chunks:
// every cell in exactly one circuit, each room of at most 16 owned cells and each Tall room one circuit holding all its owned cells, a
// larger room left to its blocks, no circuit of 1-3 cells beside a circuit of its zone in its chunk, the same partition worked out
// again and on a second world of the same seed), TerritoryStation (floor 1's station is the one station circuit whatever chunk; the
// start area, X and the EXIT's 5 x 5 never shed: a block holding some sheds only the rest when 4 or more are left and nothing when
// 1-3 are, a room or the station holding one never, both made to hold one on purpose; a re-plan as its commit leaves the map, seen on
// the next tick: the station held again lets its shed go, a new X's 5 x 5 takes its cells back from a shed block and relights a shed
// room, the carve taken off lets a shed circuit of a chunk it touched go), TerritoryRelayLit (RelayLit in a shed cell within 16 m and
// not beyond; a cell dark by a Dip is no shed). Presence, the shed, the hold, the relight, the Away moment, the cap and Reset are
// FrontRoomsFixtureTickTests.Territory's. Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void TerritoryRows(List<GameObject> roots)
    {
        TerritorySwitch();
        TerritoryPartition(roots);
        TerritoryStation(roots);
        TerritoryRelayLit(roots);
        TerritoryOpenings(roots);
    }

    // FrontRoomsLampCircuits.MainOpening (A97 item 7's ask, 2026-12-11): over 3 seeds x 5 x 5 chunks, every circuit with a door, an
    // arch or an open edge on its boundary finds one; the point lies on its boundary (a step inward is in the circuit, a step outward
    // is not), inward is horizontal and unit, the width is a door's, an arch's span or whole cell sides, and no single opening edge of
    // the circuit is wider than the answer. A circuit with none answers false.
    static void TerritoryOpenings(List<GameObject> roots)
    {
        const string label = "territory main opening: ";
        const int Rings = 2;
        var profile = FrontRoomsLevelProfiles.Resolve();
        int[] seeds = { 20261001, 2554, 42 };
        int asked = 0, found = 0, none = 0, sideBad = 0, dirBad = 0, widthBad = 0, smallerBad = 0, noneBad = 0;
        var bad = new List<string>();
        var cells = new List<GridCoord>();
        var seen = new HashSet<FrontRoomsLampCircuits.Key>();
        GridCoord[] sides = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };
        foreach (var seed in seeds)
        {
            var w = TerritoryCacheWorld(roots, profile, seed, 223f, "MAP INTERACTION TEST / territory main opening " + seed);
            var circuits = new FrontRoomsLampCircuits(w);
            seen.Clear();
            for (var cy = -Rings; cy <= Rings; cy++)
            for (var cx = -Rings; cx <= Rings; cx++)
            {
                var o = MapGrid.ChunkOrigin(new GridCoord(cx, cy));
                for (var j = 0; j < MapGrid.ChunkCells; j++)
                for (var i = 0; i < MapGrid.ChunkCells; i++)
                {
                    var key = circuits.CircuitOf(new GridCoord(o.x + i, o.y + j));
                    if (!key.Valid || !seen.Add(key)) continue;
                    asked++;
                    circuits.CellsOf(key, cells);
                    // The widest single opening edge, independently.
                    var widest = 0f;
                    foreach (var c in cells)
                        foreach (var s in sides)
                        {
                            var n = new GridCoord(c.x + s.x, c.y + s.y);
                            if (cells.Contains(n) || w.IsReserved(n)) continue;
                            var k = w.EffectiveEdge(c, n);
                            var e = k == EdgeKind.Door ? ModuleUnits.DoorWidth : k == EdgeKind.Arch ? w.ArchWidthBetween(c, n) : k == EdgeKind.Open ? MapGrid.CellSize : 0f;
                            widest = Mathf.Max(widest, e);
                        }
                    if (!circuits.MainOpening(key, out var point, out var inward, out var width))
                    {
                        none++;
                        if (widest > 0f) { noneBad++; if (bad.Count < 6) bad.Add(seed + " " + key + ": false with an opening of " + widest + " m"); }
                        continue;
                    }
                    found++;
                    var inCell = w.CellOf(point + inward * .75f);
                    var outCell = w.CellOf(point - inward * .75f);
                    if (circuits.CircuitOf(inCell) != key || cells.Contains(outCell)) { sideBad++; if (bad.Count < 6) bad.Add(seed + " " + key + ": point " + point + " inward " + inward + " not on its boundary"); }
                    if (Mathf.Abs(inward.y) > 1e-4f || Mathf.Abs(inward.magnitude - 1f) > 1e-3f) dirBad++;
                    var sidesWhole = Mathf.Abs(width / MapGrid.CellSize - Mathf.Round(width / MapGrid.CellSize)) < 1e-3f && width >= MapGrid.CellSize - 1e-3f;
                    var archLike = width >= .5f && width < MapGrid.CellSize;
                    if (!(Mathf.Abs(width - ModuleUnits.DoorWidth) < 1e-3f || archLike || sidesWhole)) { widthBad++; if (bad.Count < 6) bad.Add(seed + " " + key + ": width " + width); }
                    if (width + 1e-3f < widest) { smallerBad++; if (bad.Count < 6) bad.Add(seed + " " + key + ": width " + width + " under a single edge of " + widest); }
                }
            }
        }
        Check(asked > 0 && found > 0 && sideBad == 0 && dirBad == 0 && widthBad == 0 && smallerBad == 0 && noneBad == 0,
            label + asked + " circuits over " + seeds.Length + " seeds: " + found + " found an opening, " + none + " none; off the boundary " + sideBad
            + ", inward not unit and flat " + dirBad + ", odd widths " + widthBad + ", narrower than one of its own edges " + smallerBad
            + ", false with an opening " + noneBad + (bad.Count > 0 ? " (" + string.Join("; ", bad) + ")" : ""));
    }

    static void TerritorySwitch()
    {
        const string label = "territory switch: ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        var fresh = ScriptableObject.CreateInstance<FrontRoomsLevelProfile>();
        var freshOff = !fresh.territoryShed;
        UnityEngine.Object.DestroyImmediate(fresh);
        var shipped = FrontRoomsLevelProfiles.Resolve();
        var env = FrontRoomsMapWorld.DefaultEnvelope(FrontRoomsMapWorld.LampFx.Shed);
        var appended = (int)FrontRoomsMapWorld.LampFx.Dip == 0 && (int)FrontRoomsMapWorld.LampFx.Sag == 1 && (int)FrontRoomsMapWorld.LampFx.Warn == 2
            && (int)FrontRoomsMapWorld.LampFx.Shed == 3;
        Check(freshOff && shipped.territoryShed && appended && Mathf.Abs(env.attack - FrontRoomsTerritoryLamps.DropSeconds) < 1e-6f
              && Mathf.Abs(env.release - FrontRoomsTerritoryLamps.RelightSeconds) < 1e-6f && env.tail == 0f,
            label + "a new profile's territoryShed off (" + freshOff + "), the shipped profile's on (Red 2026-12-16, the show stop for the first sighting; item 7's look in, Lighting's captures after) (" + shipped.territoryShed
            + "); LampFx.Shed appended after Dip, Sag and Warn (" + appended + "); its default envelope " + env.attack.ToString("0.00", inv) + " / "
            + env.release.ToString("0.00", inv) + " s");
    }

    // A world on the seed's own cache (the profile's generation and modules, as the game's), with nothing built.
    static FrontRoomsMapWorld TerritoryCacheWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, int seed, float period, string name)
    {
        var w = World(roots, profile, period, name);
        var cache = new FrontRoomsMapCache(profile.Generation(seed), profile.ModuleData());
        typeof(FrontRoomsMapWorld).GetProperty("Cache").GetSetMethod(true).Invoke(w, new object[] { cache });
        return w;
    }

    static void TerritoryPartition(List<GameObject> roots)
    {
        const string label = "territory partition: ";
        const int Rings = 4;
        var profile = FrontRoomsLevelProfiles.Resolve();
        int[] seeds = { 20261001, 516574485, 2554, 20388, 7, 42 };
        int chunks = 0, circuitsSeen = 0, cellsBad = 0, countBad = 0, roomsOne = 0, roomsBad = 0, tallRooms = 0, bigRooms = 0, bigBad = 0;
        int remnants = 0, joinedCells = 0, smallBad = 0, againBad = 0, secondBad = 0, maxCircuits = 0;
        var bad = new List<string>();
        var cells = new List<GridCoord>();
        var keys = new FrontRoomsLampCircuits.Key[MapGrid.CellsPerChunk];
        var owner = new int[MapGrid.CellsPerChunk];
        var counted = new int[MapGrid.CellsPerChunk];
        var inChunk = new List<FrontRoomsLampCircuits.Key>();
        foreach (var seed in seeds)
        {
            var a = TerritoryCacheWorld(roots, profile, seed, 217f, "MAP INTERACTION TEST / territory partition " + seed);
            var b = TerritoryCacheWorld(roots, profile, seed, 219f, "MAP INTERACTION TEST / territory partition, second world " + seed);
            var ca = new FrontRoomsLampCircuits(a);
            var cb = new FrontRoomsLampCircuits(b);
            for (var cy = -Rings; cy <= Rings; cy++)
            for (var cx = -Rings; cx <= Rings; cx++)
            {
                var chunk = new GridCoord(cx, cy);
                var data = a.Cache.Get(chunk);
                var o = MapGrid.ChunkOrigin(chunk);
                var tag = "seed " + seed + " chunk " + chunk;
                chunks++;
                // Each cell's circuit (a block or a room of this chunk: there is no station here).
                inChunk.Clear();
                for (var j = 0; j < MapGrid.ChunkCells; j++)
                for (var i = 0; i < MapGrid.ChunkCells; i++)
                {
                    var li = MapGrid.LocalIndex(i, j);
                    var k = ca.CircuitOf(new GridCoord(o.x + i, o.y + j));
                    keys[li] = k;
                    counted[li] = 0;
                    if (!k.Valid || k.kind == FrontRoomsLampCircuits.Kind.Station || k.chunk != chunk)
                    {
                        cellsBad++;
                        if (bad.Count < 6) bad.Add(tag + ": cell " + i + "," + j + " in " + k);
                        continue;
                    }
                    if (!inChunk.Contains(k)) inChunk.Add(k);
                }
                // Each circuit's cells are exactly the cells that name it: every cell in exactly one.
                foreach (var k in inChunk)
                {
                    circuitsSeen++;
                    ca.CellsOf(k, cells);
                    foreach (var c in cells)
                    {
                        var li = MapGrid.LocalIndex(c.x - o.x, c.y - o.y);
                        if (MapGrid.ChunkOf(c) != chunk || keys[li] != k) cellsBad++;
                        else counted[li]++;
                    }
                }
                for (var li = 0; li < counted.Length; li++) if (counted[li] != 1) cellsBad++;
                if (ca.CircuitsIn(chunk) != inChunk.Count) countBad++;
                maxCircuits = Mathf.Max(maxCircuits, inChunk.Count);

                // Rooms: each cell's last room; a room of at most 16 owned cells, or with a Tall one, is one circuit with all of them
                // (its own when it keeps 4 or more; a remnant of 1-3 may have joined a neighbour, all of it); a larger one is left to its blocks.
                for (var li = 0; li < owner.Length; li++) owner[li] = -1;
                var rooms = data.rooms;
                for (var r = 0; r < rooms.Length; r++)
                    for (var y = Mathf.Max(0, rooms[r].y); y < Mathf.Min(MapGrid.ChunkCells, rooms[r].y + rooms[r].h); y++)
                    for (var x = Mathf.Max(0, rooms[r].x); x < Mathf.Min(MapGrid.ChunkCells, rooms[r].x + rooms[r].w); x++)
                        owner[MapGrid.LocalIndex(x, y)] = r;
                for (var r = 0; r < rooms.Length; r++)
                {
                    var owned = new List<int>();
                    var tall = false;
                    for (var li = 0; li < owner.Length; li++)
                    {
                        if (owner[li] != r) continue;
                        owned.Add(li);
                        if (data.height[li] == ZoneHeight.Tall) tall = true;
                    }
                    if (owned.Count == 0) continue;
                    var roomKey = new FrontRoomsLampCircuits.Key(chunk, FrontRoomsLampCircuits.Kind.Room, r);
                    if (!tall && owned.Count > FrontRoomsLampCircuits.RoomCells)
                    {
                        bigRooms++;
                        if (owned.Any(li => keys[li] == roomKey)) { bigBad++; if (bad.Count < 6) bad.Add(tag + ": room " + r + " of " + owned.Count + " cells is a circuit"); }
                        continue;
                    }
                    var first = keys[owned[0]];
                    var one = owned.All(li => keys[li] == first);
                    var own = owned.Count <= FrontRoomsLampCircuits.FragmentCells || first == roomKey;
                    if (one && own) roomsOne++;
                    else { roomsBad++; if (bad.Count < 6) bad.Add(tag + ": room " + r + " (" + owned.Count + " owned cells" + (tall ? ", Tall" : "") + ") split or not its own"); }
                    if (tall) tallRooms++;
                    if (owned.Count <= FrontRoomsLampCircuits.FragmentCells && first != roomKey) remnants++;
                }
                // Cells that joined another circuit: a block cell named by another block, a cell named by a room that does not own it.
                for (var j = 0; j < MapGrid.ChunkCells; j++)
                for (var i = 0; i < MapGrid.ChunkCells; i++)
                {
                    var k = keys[MapGrid.LocalIndex(i, j)];
                    var block = i / FrontRoomsLampCircuits.BlockCells + 2 * (j / FrontRoomsLampCircuits.BlockCells);
                    if ((k.kind == FrontRoomsLampCircuits.Kind.Block && k.index != block) || (k.kind == FrontRoomsLampCircuits.Kind.Room && owner[MapGrid.LocalIndex(i, j)] != k.index)) joinedCells++;
                }
                // No circuit of 1-3 cells beside a circuit of its zone (inside the chunk).
                foreach (var k in inChunk)
                {
                    ca.CellsOf(k, cells);
                    if (cells.Count > FrontRoomsLampCircuits.FragmentCells) continue;
                    foreach (var c in cells)
                    {
                        var li = MapGrid.LocalIndex(c.x - o.x, c.y - o.y);
                        foreach (var s in Steps)
                        {
                            var n = c + s;
                            if (MapGrid.ChunkOf(n) != chunk) continue;
                            var ln = MapGrid.LocalIndex(n.x - o.x, n.y - o.y);
                            if (keys[ln] == k || data.zone[ln] != data.zone[li]) continue;
                            smallBad++;
                            if (bad.Count < 6) bad.Add(tag + ": " + k + " of " + cells.Count + " cells beside " + keys[ln] + " in its zone");
                        }
                    }
                }
                // Worked out again, and on the second world of the same seed: the same keys.
                ca.Invalidate(chunk);
                for (var j = 0; j < MapGrid.ChunkCells; j++)
                for (var i = 0; i < MapGrid.ChunkCells; i++)
                {
                    var cell = new GridCoord(o.x + i, o.y + j);
                    var want = keys[MapGrid.LocalIndex(i, j)];
                    if (ca.CircuitOf(cell) != want) againBad++;
                    if (cb.CircuitOf(cell) != want) secondBad++;
                }
            }
            foreach (var w in new[] { a, b })
            {
                roots.Remove(w.gameObject);
                UnityEngine.Object.DestroyImmediate(w.gameObject);
            }
        }
        Check(cellsBad == 0 && countBad == 0 && roomsBad == 0 && bigBad == 0 && smallBad == 0 && againBad == 0 && secondBad == 0 && roomsOne > 0 && tallRooms > 0 && joinedCells > 0,
            label + seeds.Length + " seeds x " + (2 * Rings + 1) * (2 * Rings + 1) + " chunks (" + chunks + "): " + circuitsSeen + " circuits (at most " + maxCircuits + " in a chunk), every cell in exactly one ("
            + cellsBad + " off, " + countBad + " chunk counts off); " + roomsOne + " rooms of at most 16 owned cells or Tall (" + tallRooms + " Tall) one circuit each with all their owned cells ("
            + roomsBad + " not), " + bigRooms + " larger rooms left to their blocks (" + bigBad + " not); " + remnants + " room remnants of 1-3 cells joined a neighbour, " + joinedCells
            + " cells joined another circuit; " + smallBad + " circuits of 1-3 cells beside one of their zone; worked out again " + againBad + " cells differ, on a second world of the seed "
            + secondBad + (bad.Count > 0 ? ": " + string.Join("; ", bad.ToArray()) : ""));
    }

    static void TerritoryStation(List<GameObject> roots)
    {
        const string label = "territory station: ";
        var profile = FrontRoomsLevelProfiles.Resolve();
        var template = StartGroupTemplate.From(FrontRoomsMapVerification.StandInStation(4), null, out var why);
        if (template == null) { Check(false, label + "the stand-in station is refused: " + why); return; }
        var doorX = Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize);
        var world = World(roots, profile, 213f, "MAP INTERACTION TEST / territory station");
        world.BuildForCapture();
        world.NextFloor(StationPinSeed, 1, new RectInt(0, 0, 0, 0), default(GridCoord));
        var plan = FrontRoomsStartGroup.Plan(world.Cache, template, new GridCoord(doorX, 2));
        if (!plan.Ready) { Check(false, label + "no plan on the map's cache: " + plan.error); return; }
        var l = plan.layout;
        var strip = new RectInt(l.door.x - FrontRoomsStartGroup.StripHalfCells, l.door.y - 8, FrontRoomsStartGroup.StripHalfCells * 2 + 1, 8);
        world.SetStartArea(strip, l.door);
        if (!world.SetStation(plan, FrontRoomsMapVerification.StandInStation(4))) { Check(false, label + "SetStation refused the plan"); return; }
        world.SetExitArea(plan.exit.exitCell);
        var circuits = new FrontRoomsLampCircuits(world);
        var rect = world.StationRect;
        int inStation = 0, elsewhere = 0, roundIn = 0;
        var stationChunks = new HashSet<GridCoord>();
        for (var y = rect.yMin - 1; y <= rect.yMax; y++)
        for (var x = rect.xMin - 1; x <= rect.xMax; x++)
        {
            var c = new GridCoord(x, y);
            var key = circuits.CircuitOf(c);
            if (world.InStation(c))
            {
                inStation++;
                stationChunks.Add(MapGrid.ChunkOf(c));
                if (key != FrontRoomsLampCircuits.Key.Station) elsewhere++;
            }
            else if (key == FrontRoomsLampCircuits.Key.Station) roundIn++;
        }
        var cells = new List<GridCoord>();
        var listed = circuits.CellsOf(FrontRoomsLampCircuits.Key.Station, cells);
        var listedAll = listed == rect.width * rect.height && cells.All(world.InStation);
        Check(inStation == rect.width * rect.height && inStation > 0 && elsewhere == 0 && roundIn == 0 && listedAll,
            label + "floor 1's station (" + rect.width + " x " + rect.height + " cells over " + stationChunks.Count + " chunk(s)) is the one station circuit: " + elsewhere
            + " of its cells in another circuit, " + roundIn + " cells round it in it; CellsOf lists its " + listed + " cells (" + listedAll + ")");

        // MainOpening (A97 item 7's ask) never answers with an edge of a reserved cell: the start area's north edges and X's EXIT door
        // are passable as built, but no circuit's opening. Every circuit round the station, the start strip and the EXIT.
        int openingsAsked = 0, openingsReserved = 0;
        var openingKeys = new HashSet<FrontRoomsLampCircuits.Key> { FrontRoomsLampCircuits.Key.Station };
        var openingFront = world.ExitFrontCell;
        for (var oy = rect.yMin - 6; oy <= rect.yMax + 6; oy++)
        for (var ox = rect.xMin - 6; ox <= rect.xMax + 6; ox++)
            openingKeys.Add(circuits.CircuitOf(new GridCoord(ox, oy)));
        for (var oy = openingFront.y - 3; oy <= openingFront.y + 3; oy++)
        for (var ox = openingFront.x - 3; ox <= openingFront.x + 3; ox++)
            openingKeys.Add(circuits.CircuitOf(new GridCoord(ox, oy)));
        foreach (var openingKey in openingKeys)
        {
            if (!openingKey.Valid || !circuits.MainOpening(openingKey, out var openingPoint, out var openingIn, out _)) continue;
            openingsAsked++;
            if (world.IsReserved(world.CellOf(openingPoint + openingIn * .75f)) || world.IsReserved(world.CellOf(openingPoint - openingIn * .75f))) openingsReserved++;
        }
        Check(openingsAsked > 0 && openingsReserved == 0, label + "MainOpening round the station, the start strip and the EXIT: " + openingsAsked
            + " circuits answered, " + openingsReserved + " with an opening on a reserved cell's edge");

        // The never-shed cells: every circuit holding a cell of the start area, X or the EXIT's 5 x 5 is shed at once (ShedNow) and
        // read: a block sheds exactly its other cells when 4 or more are left and none when 1-3 are (never a cell, 2.7), a room never
        // sheds. The station itself sheds whole unless it holds one.
        var t = new FrontRoomsTerritoryLamps(world) { Enabled = true };
        void Settle() { for (var s = 0f; s < .3f; s += Dt) t.Tick(Dt, false, Vector3.zero, null); }
        bool Never(GridCoord c) => world.InStartArea(c) || world.InExitArea(c) || world.InExitApproach(c) || world.IsReserved(c) || world.RunRoomAt(c) != null;
        var n = world.ExitFrontCell;
        var approachOk = world.InExitApproach(n) && world.InExitApproach(new GridCoord(n.x + 2, n.y - 2)) && !world.InExitApproach(new GridCoord(n.x + 3, n.y))
            && world.InExitApproach(world.ExitCell);
        var probes = new List<GridCoord>();
        for (var dy = -FrontRoomsMapWorld.ExitLampHoldCells; dy <= FrontRoomsMapWorld.ExitLampHoldCells; dy++)
        for (var dx = -FrontRoomsMapWorld.ExitLampHoldCells; dx <= FrontRoomsMapWorld.ExitLampHoldCells; dx++)
            probes.Add(new GridCoord(n.x + dx, n.y + dy));
        for (var y = l.door.y - 8; y < l.door.y; y++)
        for (var x = l.door.x - FrontRoomsStartGroup.StripHalfCells; x <= l.door.x + FrontRoomsStartGroup.StripHalfCells; x++)
            probes.Add(new GridCoord(x, y));
        var tried = new HashSet<FrontRoomsLampCircuits.Key>();
        var kc = new List<GridCoord>();
        int blocks = 0, blockCellsShed = 0, blocksKept = 0, leaks = 0, wholes = 0, wholesShed = 0;
        foreach (var c in probes)
        {
            var key = circuits.CircuitOf(c);
            if (!tried.Add(key)) continue;
            circuits.CellsOf(key, kc);
            var shed = t.ShedNow(key);
            Settle();
            if (key.kind == FrontRoomsLampCircuits.Kind.Block)
            {
                blocks++;
                var free = kc.Count(cc => !Never(cc));
                var sheds = free > FrontRoomsLampCircuits.FragmentCells;
                if (shed != sheds) leaks++;
                if (!sheds && free > 0) blocksKept++;
                foreach (var cc in kc)
                {
                    if (world.IsShed(cc) != (sheds && !Never(cc))) leaks++;
                    if (world.IsShed(cc)) blockCellsShed++;
                }
            }
            else
            {
                wholes++;
                if (shed || kc.Any(world.IsShed)) wholesShed++;
            }
            t.Reset();
        }
        var stationNever = cells.Any(Never);
        var stationShed = t.ShedNow(FrontRoomsLampCircuits.Key.Station);
        Settle();
        var stationDark = cells.Count(world.IsShed);
        t.Reset();
        // The probes need not meet a room, nor the station a cell that never sheds: both made on purpose. A room of 4 or more cells
        // round the station, none of them never shedding, sheds whole; given one cell of a 1 x 1 start area it never sheds, and the
        // station given one never sheds either. The strip is the start area again after.
        var stationChunk = MapGrid.ChunkOf(new GridCoord(rect.xMin, rect.yMin));
        var roomCells = new List<GridCoord>();
        var room = TerritoryFind(circuits, stationChunk, FrontRoomsLampCircuits.Kind.Room, FrontRoomsLampCircuits.FragmentCells + 1, Never, null, roomCells);
        bool roomWhole = false, roomNever = false;
        if (room.Valid)
        {
            roomWhole = t.ShedNow(room);
            Settle();
            roomWhole = roomWhole && roomCells.All(world.IsShed);
            t.Reset();
            world.SetStartArea(new RectInt(roomCells[0].x, roomCells[0].y, 1, 1), l.door);
            roomNever = Never(roomCells[0]) && !t.ShedNow(room);
            Settle();
            roomNever = roomNever && !roomCells.Any(world.IsShed);
            t.Reset();
        }
        var corner = new GridCoord(rect.xMin, rect.yMin);
        world.SetStartArea(new RectInt(corner.x, corner.y, 1, 1), l.door);
        var stationHeld = Never(corner) && !t.ShedNow(FrontRoomsLampCircuits.Key.Station);
        Settle();
        stationHeld = stationHeld && !cells.Any(world.IsShed);
        t.Reset();
        world.SetStartArea(strip, l.door);
        Check(approachOk && blocks > 0 && blockCellsShed > 0 && leaks == 0 && wholesShed == 0 && stationShed == !stationNever && (stationNever ? stationDark == 0 : stationDark == cells.Count)
              && room.Valid && roomWhole && roomNever && stationHeld,
            label + "the EXIT's 5 x 5 round N (" + approachOk + "), X and the start area never shed: " + blocks + " blocks holding some shed only their other cells when 4 or more are left ("
            + blockCellsShed + " cells dark, " + blocksKept + " blocks with 1-3 left kept lit, " + leaks + " wrong), " + wholes + " rooms holding one never shed (" + wholesShed
            + " did); the station " + (stationNever ? "holds one and stays lit" : "sheds whole") + " (" + stationDark + " of " + cells.Count + " cells dark); made on purpose: "
            + room + " (" + roomCells.Count + " cells) sheds whole (" + roomWhole + ") and never with one cell in the start area (" + roomNever + "), the station never with one ("
            + stationHeld + ")");

        // A lost-help re-plan as its commit leaves the map (the same cache, no revisit shift of the new pieces), on the next tick.
        var relit = new List<FrontRoomsTerritoryLamps.CircuitInfo>();
        Action<FrontRoomsTerritoryLamps.CircuitInfo> onRelit = info => relit.Add(info);
        FrontRoomsTerritoryLamps.CircuitRelit += onRelit;
        try
        {
            // The station held again (its revision moves on, as ReplanCommit's SetStation): a shed station lets go at once with its
            // CircuitRelit, and the station sheds again (before, its old state stayed dark and kept the new one from shedding).
            var moveShed = t.ShedNow(FrontRoomsLampCircuits.Key.Station);
            Settle();
            moveShed = moveShed && cells.All(world.IsShed);
            var revision = world.StationRevision;
            var relitBefore = relit.Count;
            var held = world.SetStation(plan, FrontRoomsMapVerification.StandInStation(4)) && world.StationRevision != revision;
            t.Tick(Dt, false, Vector3.zero, null);
            var letGo = !cells.Any(world.IsShed) && t.ShedCount == 0 && relit.Count == relitBefore + 1 && relit[relitBefore].key == FrontRoomsLampCircuits.Key.Station;
            var shedAgain = t.ShedNow(FrontRoomsLampCircuits.Key.Station);
            Settle();
            shedAgain = shedAgain && cells.All(world.IsShed);
            t.Reset();

            // A new X whose 5 x 5 takes 1-4 cells of a shed block of 8 or more: those cells let go at once, the rest stay dark,
            // no CircuitRelit. Then one whose 5 x 5 takes a cell of a shed room: the room relights (CircuitRelit), all lit within 1.2 s.
            var blockCells = new List<GridCoord>();
            var block = TerritoryFind(circuits, stationChunk, FrontRoomsLampCircuits.Kind.Block, 8, Never, cs => TerritoryExitBeside(cs, out _), blockCells);
            int gave = 0, kept = 0, wrong = 0;
            var blockShed = false;
            var blockRelit = -1;
            var x1 = default(GridCoord);
            if (block.Valid && TerritoryExitBeside(blockCells, out x1))
            {
                blockShed = t.ShedNow(block);
                Settle();
                blockShed = blockShed && blockCells.All(world.IsShed);
                var before = relit.Count;
                world.SetExitArea(x1);
                t.Tick(Dt, false, Vector3.zero, null);
                foreach (var c in blockCells)
                {
                    var dark = world.IsShed(c) && t.IsShedCell(c);
                    var lit = !world.IsShed(c) && !t.IsShedCell(c);
                    if (Never(c)) { if (lit) gave++; else wrong++; }
                    else if (dark) kept++;
                    else wrong++;
                }
                blockRelit = relit.Count - before;
                if (t.ShedCount != 1) wrong++;
                t.Reset();
            }
            var room2Cells = new List<GridCoord>();
            var room2 = TerritoryFind(circuits, stationChunk, FrontRoomsLampCircuits.Kind.Room, FrontRoomsLampCircuits.FragmentCells + 1, Never, cs => TerritoryExitBeside(cs, out _), room2Cells);
            bool room2Shed = false, room2Relit = false, room2Lit = false;
            var x2 = default(GridCoord);
            if (room2.Valid && TerritoryExitBeside(room2Cells, out x2))
            {
                room2Shed = t.ShedNow(room2);
                Settle();
                room2Shed = room2Shed && room2Cells.All(world.IsShed);
                var before = relit.Count;
                world.SetExitArea(x2);
                t.Tick(Dt, false, Vector3.zero, null);
                room2Relit = room2Cells.Any(Never) && relit.Count == before + 1 && relit[before].key == room2 && t.ShedCount == 0;
                for (var s = 0f; s < 1.5f; s += Dt) t.Tick(Dt, false, Vector3.zero, null);
                room2Lit = !room2Cells.Any(world.IsShed);
                t.Reset();
            }

            // The carve taken off (ClearStation, as a re-plan's new carve replaces the old): the first block or room of a chunk it
            // touched that sheds lets go at once with its CircuitRelit (its cells are other cells once the chunk is worked out again).
            var carve = world.Cache.Carve;
            var carved = default(FrontRoomsLampCircuits.Key);
            var carvedCells = new List<GridCoord>();
            if (carve != null)
                for (var ci = 0; ci < carve.Touched.Count && !carved.Valid; ci++)
                {
                    var o = MapGrid.ChunkOrigin(carve.Touched[ci]);
                    for (var k = 0; k < MapGrid.CellsPerChunk && !carved.Valid; k++)
                    {
                        var key = circuits.CircuitOf(new GridCoord(o.x + k % MapGrid.ChunkCells, o.y + k / MapGrid.ChunkCells));
                        if (!key.Valid || key.kind == FrontRoomsLampCircuits.Kind.Station || !t.ShedNow(key)) continue;
                        carved = key;
                        circuits.CellsOf(key, carvedCells);
                    }
                }
            var carvedShed = false;
            var carveGone = false;
            if (carved.Valid)
            {
                Settle();
                carvedShed = carvedCells.Any(world.IsShed);
                var before = relit.Count;
                world.ClearStation(false);
                t.Tick(Dt, false, Vector3.zero, null);
                carveGone = !carvedCells.Any(world.IsShed) && t.ShedCount == 0 && relit.Count == before + 1 && relit[before].key == carved;
                t.Reset();
            }
            Check(moveShed && held && letGo && shedAgain && block.Valid && blockShed && gave > 0 && kept > FrontRoomsLampCircuits.FragmentCells && wrong == 0 && blockRelit == 0
                  && room2.Valid && room2Shed && room2Relit && room2Lit && carved.Valid && carvedShed && carveGone,
                label + "a re-plan on the next tick: the station held again (revision moved on: " + held + ") lets its shed go at once with its CircuitRelit (" + letGo
                + ") and sheds again (" + shedAgain + "); a new X at " + x1 + " whose 5 x 5 takes " + gave + " cells of shed " + block + " (" + blockCells.Count + " cells): those lit at once, "
                + kept + " kept dark, " + wrong + " wrong, " + blockRelit + " CircuitRelit; a new X at " + x2 + " over a cell of shed " + room2 + ": relit (" + room2Relit + "), all lit within 1.5 s ("
                + room2Lit + "); the carve taken off: shed " + carved + " in a chunk it touched let go (" + carveGone + ")");
        }
        finally
        {
            FrontRoomsTerritoryLamps.CircuitRelit -= onRelit;
        }
    }

    // The first circuit of the kind round the chunk (the chunk, then the rings round it out to 3, row by row) with at least atLeast
    // cells, none of them never shedding, that fits also takes (null: any); its cells into cells. The default key when there is none.
    static FrontRoomsLampCircuits.Key TerritoryFind(FrontRoomsLampCircuits circuits, GridCoord chunk, FrontRoomsLampCircuits.Kind kind, int atLeast,
        Func<GridCoord, bool> never, Func<List<GridCoord>, bool> fits, List<GridCoord> cells)
    {
        var seen = new HashSet<FrontRoomsLampCircuits.Key>();
        for (var r = 0; r <= 3; r++)
        for (var dy = -r; dy <= r; dy++)
        for (var dx = -r; dx <= r; dx++)
        {
            if (Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy)) != r) continue;
            var o = MapGrid.ChunkOrigin(new GridCoord(chunk.x + dx, chunk.y + dy));
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var key = circuits.CircuitOf(new GridCoord(o.x + i, o.y + j));
                if (key.kind != kind || !seen.Add(key)) continue;
                circuits.CellsOf(key, cells);
                if (cells.Count >= atLeast && !cells.Any(never) && (fits == null || fits(cells))) return key;
            }
        }
        cells.Clear();
        return default(FrontRoomsLampCircuits.Key);
    }

    // A re-plan's new X beside a circuit: N two cells west of its westmost cell (the southmost of those), moved 0, +1, -1, +2 or -2
    // rows until X = N + (0, 1) lies at chunk-local 1..6 both ways (where the planner puts X; SetExitArea warns elsewhere). The new
    // 5 x 5 round N then takes that westmost cell and, of the circuit, only cells of its column. False when no row fits.
    static bool TerritoryExitBeside(List<GridCoord> cells, out GridCoord exit)
    {
        var w = cells[0];
        foreach (var c in cells)
            if (c.x < w.x || (c.x == w.x && c.y < w.y)) w = c;
        int[] rows = { 0, 1, -1, 2, -2 };
        foreach (var dy in rows)
        {
            exit = new GridCoord(w.x - 2, w.y + dy + 1);
            var o = MapGrid.ChunkOrigin(MapGrid.ChunkOf(exit));
            int i = exit.x - o.x, j = exit.y - o.y;
            if (i >= 1 && i <= MapGrid.ChunkCells - 2 && j >= 1 && j <= MapGrid.ChunkCells - 2) return true;
        }
        exit = default(GridCoord);
        return false;
    }

    static void TerritoryRelayLit(List<GameObject> roots)
    {
        const string label = "territory RelayLit: ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), 215f, "MAP INTERACTION TEST / territory relay lit");
        world.BuildForCapture();
        Physics.SyncTransforms();
        var mid = world.CellOf(world.SpawnWorldPosition);
        var found = false;
        var rc = default(GridCoord);
        for (var r = 0; r <= 10 && !found; r++)
        for (var dy = -r; dy <= r && !found; dy++)
        for (var dx = -r; dx <= r && !found; dx++)
        {
            if (Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy)) != r) continue;
            var c = new GridCoord(mid.x + dx, mid.y + dy);
            if (!world.IsBuilt(c) || world.LampLevel(c) < 0f || Steps.Any(s => world.LampLevel(c + s) < 0f)) continue;
            rc = c;
            found = true;
        }
        if (!found) { Check(false, label + "no lamp cell with lamps on its 4 sides near the spawn"); return; }
        world.SetLampMode(rc, ModuleLamp.Steady);
        for (var s = 0f; s < 1f; s += Dt) world.TickFixturesForTools(Dt);
        var relayFeet = world.CellCenter(rc);
        var watcher = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning { sightRange = 0f }, null, null, 53);
        watcher.DebugPlace(relayFeet);
        bool LitFrom(float metres)
        {
            var feet = relayFeet + Vector3.right * metres;
            watcher.DebugRefreshSight(feet, feet + Vector3.up * ModuleUnits.PlayerEye, Vector3.left);
            return watcher.RelayLit;
        }
        var litLamp = LitFrom(6f);
        // Dark by a Dip to 0 on its cell and its 4 neighbours: a dark cell that is not shed is not lit (as before A97 item 6).
        var dips = new List<int> { world.SetLampOverride(rc, FrontRoomsMapWorld.LampFx.Dip, 0f, float.PositiveInfinity) };
        foreach (var s in Steps) dips.Add(world.SetLampOverride(rc + s, FrontRoomsMapWorld.LampFx.Dip, 0f, float.PositiveInfinity));
        for (var s = 0f; s < 1f; s += Dt) world.TickFixturesForTools(Dt);
        var darkW = FrontRoomsMapHunter.LampW(world, rc);
        var darkNotShed = !world.IsShed(rc) && !LitFrom(6f);
        // Shed (a Shed override on its cell, the dips kept): lit within ShedLitReach (16 m), not beyond.
        var shed = world.SetLampOverride(rc, FrontRoomsMapWorld.LampFx.Shed, 0f, float.PositiveInfinity, new FrontRoomsMapWorld.LampEnvelope(.25f, .8f));
        for (var s = 0f; s < .5f; s += Dt) world.TickFixturesForTools(Dt);
        var shedNear = world.IsShed(rc) && LitFrom(6f) && LitFrom(15.5f);
        var shedFar = LitFrom(16.5f);
        // Its relight begun (the override releasing): not shed from that moment, so dark and unlit again.
        world.RemoveLampOverride(shed);
        var releasing = !world.IsShed(rc) && !LitFrom(6f);
        foreach (var d in dips) world.RemoveLampOverride(d);
        for (var s = 0f; s < 2f; s += Dt) world.TickFixturesForTools(Dt);
        var back = LitFrom(6f) && world.LampOverrideCount == 0 && !world.IsShed(rc);
        world.SetLampMode(rc, ModuleLamp.Auto);
        for (var s = 0f; s < 1f; s += Dt) world.TickFixturesForTools(Dt);
        Check(FrontRoomsMapHunter.ShedLitReach == 16f && litLamp && darkW < FrontRoomsMapHunter.RelayLitLevel && darkNotShed && shedNear && !shedFar && releasing && back,
            label + "a Relay at " + rc + " lit by its Steady lamp from 6 m (" + litLamp + "); its cell and 4 neighbours dipped to 0 (W " + darkW.ToString("0.00", inv) + "), not shed, unlit ("
            + darkNotShed + "); shed, lit from 6 and 15.5 m (" + shedNear + "), not from 16.5 m (" + !shedFar + "); the Shed released, IsShed false and unlit at once (" + releasing
            + "); all gone, lit again with no override left (" + back + ")");
    }
}
