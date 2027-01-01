using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// Exports what the shipped rules decide, for the Unreal port to compare with, in one editor launch:
/// -executeMethod FrontRoomsUnrealRuleGoldens.ExportCommandLine -frontRoomsGoldenOut DIR
/// -frontRoomsExportSourceCommit FULL_SHA [-frontRoomsGoldenParts maps,floors]
/// -frontRoomsGoldenRun SEED plays the floors of one run only and also writes every chunk's own digest (run-chunks.txt).
/// Every part writes its own text file: one record per line, integers only, so both sides read it without a parser.
/// </summary>
public static partial class FrontRoomsUnrealRuleGoldens
{
    const string ProfilePath = "Assets/Levels/FrontRoomsLevel0.asset";
    const int PoseSeed = 20656951;

    static string output, sourceCommit;
    static FrontRoomsLevelProfile profile;

    public static void ExportCommandLine()
    {
        output = Path.GetFullPath(Argument("-frontRoomsGoldenOut", null));
        sourceCommit = Argument("-frontRoomsExportSourceCommit", null).ToLowerInvariant();
        if (sourceCommit.Length != 40 || !Array.TrueForAll(sourceCommit.ToCharArray(), Uri.IsHexDigit))
            throw new ArgumentException("Pass the full Unity revision.");
        profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(ProfilePath);
        if (profile == null) throw new InvalidOperationException("Missing " + ProfilePath);
        Directory.CreateDirectory(output);
        FrontRoomsUnrealChunkExporter.WriteCatalog(Path.Combine(output, "module-catalog.json"), profile, sourceCommit, 0);
        foreach (var part in Argument("-frontRoomsGoldenParts", "maps+floors").Split(',', '+'))
        {
            var clock = System.Diagnostics.Stopwatch.StartNew();
            switch (part.Trim())
            {
                case "maps": ExportMaps(); break;
                case "floors": ExportFloors(); break;
                case "lamps": Lamps.Export(); break;
#if FRONTROOMS_RELAY_V2
                case "pace": ExportPace(); break;
                case "sweeps": ExportSweeps(); break;
                case "first": ExportFirst(); break;
                case "traces": ExportTraces(); break;
                case "arrows": ExportArrows(); break;
                case "records": ExportRecords(); break;
                case "room": ExportRoom(); break;
                case "pages": ExportPages(); break;
                case "phonemap": ExportPhoneMap(); break;
#endif
                // The full chunks, -frontRoomsExportSeeds and the exporter's other arguments: what to read when a digest differs.
                case "chunks": FrontRoomsUnrealChunkExporter.ExportGoldenChunksCommandLine(); break;
                default: throw new ArgumentException("Unknown golden part " + part);
            }
            Debug.Log(string.Format(CultureInfo.InvariantCulture, "[FrontRoomsMigration] Rule goldens: {0} in {1:0.0} s.", part, clock.Elapsed.TotalSeconds));
        }
    }

    /// <summary>The map check's own hundred seeds.</summary>
    static IEnumerable<int> OfficialSeeds(int count)
    {
        for (var i = 0; i < count; i++) yield return 20261001 + i * 7919;
    }

    // ---------- Maps ----------

    /// <summary>One line a seed and setting: seed, revision, tier, doorRooms, and the digest of its 5 x 5 chunks.</summary>
    static void ExportMaps()
    {
        var modules = profile.ModuleData();
        var text = Header("maps", "seed revision tier doorRooms digest");
        foreach (var rooms in new[] { false, true })
        foreach (var seed in OfficialSeeds(100))
        foreach (var (revision, tier) in new[] { (0, 1), (1, 1), (3, 2), (7, 5) })
        {
            var settings = profile.Generation(seed);
            settings.doorRooms = rooms;
            var generator = new FrontRoomsMapGenerator(settings, modules);
            var hash = new Digest();
            for (var y = -2; y <= 2; y++)
            for (var x = -2; x <= 2; x++)
                AddChunk(hash, generator.Generate(new GridCoord(x, y), revision, tier));
            text.Append(Line(seed, revision, tier, rooms ? 1 : 0)).Append(' ').Append(hash).Append('\n');
        }
        Write("maps.txt", text);
    }

    static void AddChunk(Digest d, MapChunk c)
    {
        d.Add(c.coord.x, c.coord.y, c.revision, c.tier, c.ownZone.id.x, c.ownZone.id.y, (int)c.ownZone.height, (int)c.ownZone.theme);
        for (var k = 0; k < MapGrid.CellsPerChunk; k++)
            d.Add(c.zone[k].x, c.zone[k].y, (int)c.height[k], (int)c.east[k], (int)c.north[k], (int)c.lamp[k]);
        for (var k = 0; k < MapGrid.ChunkCells; k++) d.Add((int)c.west[k], (int)c.south[k]);
        for (var k = 0; k < c.pillar.Length; k++) d.Add(c.pillar[k] ? 1 + c.pillarStyle[k] : 0);
        d.Add(c.hasKey ? 1 : 0);
        if (c.hasKey) d.Add(c.keyCell.x, c.keyCell.y, c.keySiteCell.x, c.keySiteCell.y, c.keySpot ? 1 : 0);
        if (c.hasKey && c.keySpot) d.Add(Millimetres(c.keyX), Millimetres(c.keyZ), Millimetres(c.keyY));
        d.Add(c.rooms.Length);
        for (var r = 0; r < c.rooms.Length; r++)
            d.Add(c.rooms[r].x, c.rooms[r].y, c.rooms[r].w, c.rooms[r].h, c.ModuleOf(r) != null ? 1 : 0);
    }

    static int Millimetres(float metres) => (int)Math.Floor(metres * 1000.0 + .5);

    // ---------- Floors ----------

    /// <summary>
    /// Whole runs of consecutive floors from the title's floor, planned and begun as the game does it (a fresh cache with the
    /// Run! planner on it, the EXIT, the station, then BeginWay). Every run seed plays twice: every floor at tier 1, and a
    /// ladder of tiers. floors.txt has one line a floor (floor 1 twice, without and with the gallery), runs.txt what the
    /// floor's Run! deck did and the digest of the chunks round the floor's way.
    /// </summary>
    static void ExportFloors()
    {
        const int Runs = 40, LastFloor = 10, PlayRadius = 4;
        var modules = profile.ModuleData();
        var initial = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out var whyStart);
        var waiting = FloorStationTemplate.From(profile.FloorStationData(ZoneTheme.Level0), FrontRoomsMapWorld.KitFootprint, out var whyWaiting);
        var desk = FloorStationTemplate.From(profile.FloorStationData(ZoneTheme.Office), FrontRoomsMapWorld.KitFootprint, out var whyDesk);
        if (initial == null || waiting == null || desk == null)
            throw new InvalidOperationException("Missing a station template: " + whyStart + " / " + whyWaiting + " / " + whyDesk);
        File.WriteAllText(Path.Combine(output, "stations.json"), JsonUtility.ToJson(new StationModules
        {
            start = profile.StationData(), waiting = profile.FloorStationData(ZoneTheme.Level0), desk = profile.FloorStationData(ZoneTheme.Office),
        }, true) + "\n");
        var worldDoor = new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2);
        var text = Header("floors", "ladder runSeed floor tier gallery seed tries standard placard doorX doorY areaX areaY areaW areaH exitFound exitX exitY stair distance " +
            "bandMin bandMax widened throughGlass corridor deadEnd candidates station stationTheme stationX stationY carveHash");
        var play = Header("runs", "ladder runSeed floor tier seed openAtBegin dealt deckVariant deckCells playedCells builtCells onWay fallback begin offWay waited noFit " +
            "zoneX zoneY axisX axisY firstX firstY outsideX outsideY beyondX beyondY way chunks digest");
        var seeds = new List<int> { PoseSeed };
        seeds.AddRange(OfficialSeeds(Runs));
        var one = int.Parse(Argument("-frontRoomsGoldenRun", "0"), CultureInfo.InvariantCulture);
        var each = Header("run-chunks", "ladder runSeed floor chunkX chunkY digest");
        var gallery = FrontRoomsStartGroup.GalleryOn;
        for (var ladder = 0; ladder < 2; ladder++)
        for (var r = 0; r < seeds.Count; r++)
        {
            var runSeed = seeds[r];
            if (one != 0 && one != runSeed) continue;
            var settings = profile.Generation(runSeed);
            FrontRoomsMapCache cache = null;
            StartGroupPlan start = null;
            var exit = new ExitPlan();
            foreach (var on in new[] { false, true })
            {
                FrontRoomsStartGroup.GalleryOn = on;
                cache = new FrontRoomsMapCache(settings, modules) { Tier = 1 };
                start = FrontRoomsStartGroup.Plan(cache, initial, worldDoor);
                if (!start.Ready)
                {
                    text.Append(Line(ladder, runSeed, 1, 1, on ? 1 : 0, runSeed, 0, 0, 0, 0, 0, 0, 0, 0, 0)).Append(" 0 0 0 0 0 0 0 0 0 0 0 0 0 -1 0 0 -\n");
                    exit = new ExitPlan();
                    continue;
                }
                exit = FrontRoomsExitPlanner.StairFromStartGroup(cache, start.layout.strip, start.exit, out _);
                AddFloor(text, ladder, runSeed, 1, 1, on, new FloorSeedPlan { seed = runSeed }, start.layout.strip, start.layout.door, exit, start);
                if (on) text.Append("# ").Append(runSeed).Append(" gallery: ").Append(start.gallery ?? "none, " + start.galleryWhy).Append('\n');
            }
            var deck = new FrontRoomsRunDeck(runSeed);
            for (var floor = 2; floor <= LastFloor && exit.found; ++floor)
            {
                var tier = ladder == 0 ? 1 : (floor + 1) / 2;
                var area = exit.NextStartArea;
                var door = exit.NextDoorCell;
                var seed = exit.stair
                    ? FrontRoomsExitPlanner.SeedForStair(runSeed, floor, exit.exitCell, settings, modules, tier, out _)
                    : FrontRoomsExitPlanner.SeedFor(runSeed, floor, exit.exitCell, settings, modules, tier, out _);

                // FrontRoomsMapWorld.NextFloor: a fresh cache with the planner on it, before anything probes it. Every fourth
                // run's first send goes out only after floor 2 has begun; every second run never meets its rooms.
                var open = floor > 2 || r % 4 != 3;
                var exitArea = new CellRect(0, 0, 0, 0);
                StartGroupLayout? held = null;
                var run = new FrontRoomsRunRooms(profile.RunRules(true))
                {
                    Open = open, Floor = floor, Deck = deck,
                    Blocked = c => FrontRoomsExitPlanner.InAreaOrRing(area, c) || FrontRoomsExitPlanner.InAreaOrRing(exitArea, c)
                        || (held.HasValue && (held.Value.Protected(c) || FrontRoomsExitPlanner.InAreaOrRing(held.Value.station, c))),
                };
                cache = new FrontRoomsMapCache(profile.Generation(seed.seed), modules);
                cache.SetRunRooms(run);
                cache.Tier = tier;

                FrontRoomsExitPlanner.BandFor(floor, out var lo, out var hi);
                exit = FrontRoomsExitPlanner.ChooseStairExit(cache, area, door, seed.seed, lo, hi);
                if (exit.found) exitArea = exit.ExitArea;
                var station = FrontRoomsFloorStation.Plan(cache, waiting, desk, area, door, exit, 1, profile.floorBands, profile.floorBandStation);
                AddFloor(text, ladder, runSeed, floor, tier, false, seed, area, door, exit, station);

                // FrontRoomsMapWorld.Begin.
                var beacon = door;
                if (station.Ready)
                {
                    held = station.layout;
                    var s = station.layout.station;
                    station.floor.module.StationBeaconCell(out var i, out var j, out _);
                    beacon = new GridCoord(s.x + i, s.y + j);
                }
                run.SetStart(door);
                run.Ready = true;
                run.BeginWay(door, station.Ready, beacon, exit.found, exit.frontCell, null);
                run.Open = true;
                var chunks = ChunksNearWay(run, door, PlayRadius);
                foreach (var c in chunks) cache.Get(c);
                if (r % 2 == 0) foreach (var room in run.Rooms) run.MarkMet(room);
                var hash = new Digest();
                foreach (var c in chunks) AddChunk(hash, cache.Get(c));
                AddRun(play, ladder, runSeed, floor, tier, seed.seed, open, deck.DealOn(floor), run, chunks.Count, hash);
                if (one != 0)
                    foreach (var c in chunks)
                    {
                        var own = new Digest();
                        AddChunk(own, cache.Get(c));
                        each.Append(Line(ladder, runSeed, floor, c.x, c.y)).Append(' ').Append(own).Append('\n');
                    }
            }
        }
        FrontRoomsStartGroup.GalleryOn = gallery;
        Write("floors.txt", text);
        Write("runs.txt", play);
        if (one != 0) Write("run-chunks.txt", each);
    }

    [Serializable]
    sealed class StationModules
    {
        public RoomModuleData start, waiting, desk;
    }

    /// <summary>The square of chunks round the start door's, nearest the floor's way first (chunk centres), as the map's own way check streams them.</summary>
    static List<GridCoord> ChunksNearWay(FrontRoomsRunRooms run, GridCoord door, int radius)
    {
        var centre = MapGrid.ChunkOf(door);
        var chunks = new List<GridCoord>();
        var key = new Dictionary<GridCoord, float>();
        for (var y = -radius; y <= radius; y++)
        for (var x = -radius; x <= radius; x++)
        {
            var c = new GridCoord(centre.x + x, centre.y + y);
            var o = MapGrid.ChunkOrigin(c);
            chunks.Add(c);
            key[c] = run.HasWay ? run.WayDistance(o.x + MapGrid.ChunkCells * .5f, o.y + MapGrid.ChunkCells * .5f, out _) : 0f;
        }
        chunks.Sort((a, b) =>
        {
            var byKey = key[a].CompareTo(key[b]);
            return byKey != 0 ? byKey : a.x != b.x ? a.x.CompareTo(b.x) : a.y.CompareTo(b.y);
        });
        return chunks;
    }

    static void AddRun(StringBuilder text, int ladder, int runSeed, int floor, int tier, int seed, bool open, RunDeal deal, FrontRoomsRunRooms run, int chunks, Digest hash)
    {
        var room = run.Rooms.Count > 0 ? run.Rooms[0] : null;
        text.Append(Line(ladder, runSeed, floor, tier, seed, open ? 1 : 0, deal != null ? 1 : 0, deal != null ? (int)deal.Deck.variant : 0, deal != null ? deal.Deck.cells : 0,
            deal != null ? deal.Played.cells : 0, deal != null ? deal.Built.cells : 0, run.OnWayPlaced, run.FallbackPlaced, run.BeginPlaced, run.OffWay, run.WaitedForBegin, run.NoFit,
            room?.Zone.x ?? 0, room?.Zone.y ?? 0, room?.AxisX ?? 0, room?.AxisY ?? 0, room?.Cells[0].x ?? 0, room?.Cells[0].y ?? 0, room?.Outside.x ?? 0, room?.Outside.y ?? 0,
            room?.Beyond.x ?? 0, room?.Beyond.y ?? 0, run.Way.Count, chunks)).Append(' ').Append(hash).Append('\n');
    }

    static void AddFloor(StringBuilder text, int ladder, int runSeed, int floor, int tier, bool gallery, FloorSeedPlan seed, CellRect area, GridCoord door, ExitPlan exit, StartGroupPlan station)
    {
        var fit = station != null && station.Ready;
        text.Append(Line(ladder, runSeed, floor, tier, gallery ? 1 : 0, seed.seed, seed.tries, seed.standard ? 1 : 0, seed.placardWest ? 1 : 0, door.x, door.y, area.x, area.y, area.w, area.h,
            exit.found ? 1 : 0, exit.exitCell.x, exit.exitCell.y, exit.stair ? 1 : 0, exit.distance, exit.bandMin, exit.bandMax, exit.widened ? 1 : 0, exit.throughGlass ? 1 : 0,
            exit.corridor ? 1 : 0, exit.deadEnd ? 1 : 0, exit.candidates, fit ? 1 : 0, fit && station.floor != null ? (int)station.floor.theme : -1,
            fit ? station.layout.station.x : 0, fit ? station.layout.station.y : 0)).Append(' ').Append(fit ? station.mapCarve.Hash : "-").Append('\n');
    }

    // ---------- Text ----------

    static StringBuilder Header(string part, string columns) => new StringBuilder()
        .Append("# frontrooms.unreal.rule-goldens ").Append(part).Append('\n')
        .Append("# source ").Append(sourceCommit).Append(" Unity ").Append(Application.unityVersion).Append('\n')
        .Append("# ").Append(columns).Append('\n');

    static string Line(params int[] values) => string.Join(" ", Array.ConvertAll(values, v => v.ToString(CultureInfo.InvariantCulture)));

    static void Write(string name, StringBuilder text)
    {
        var path = Path.Combine(output, name);
        File.WriteAllText(path, text.ToString(), new UTF8Encoding(false));
        Debug.Log("[FrontRoomsMigration] " + path);
    }

    static string Argument(string name, string fallback)
    {
        var arguments = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(arguments, name);
        if (index >= 0 && index + 1 < arguments.Length) return arguments[index + 1];
        return fallback ?? throw new ArgumentException("Missing " + name);
    }

    /// <summary>FNV-1a, 64 bits, over 32-bit integers taken low byte first.</summary>
    sealed class Digest
    {
        ulong hash = 14695981039346656037UL;

        public void Add(params int[] values)
        {
            foreach (var value in values)
                for (var shift = 0; shift < 32; shift += 8)
                {
                    hash ^= (byte)((uint)value >> shift);
                    hash = unchecked(hash * 1099511628211UL);
                }
        }

        public void Add(string value)
        {
            Add(value == null ? -1 : value.Length);
            if (value != null) foreach (var c in value) Add((int)c);
        }

        public override string ToString() => hash.ToString("x16", CultureInfo.InvariantCulture);
    }
}
