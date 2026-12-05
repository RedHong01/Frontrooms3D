using System;
using System.Collections.Generic;
using System.IO;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>Captures the real Unity map cache before and after a station carve.</summary>
public static class FrontRoomsUnrealCarveExporter
{
    const string ProfilePath = "Assets/Levels/FrontRoomsLevel0.asset";
    const int StationSeed = 20656951;
    const int OverlapSeed = 20261001;
    const int ShiftedRevision = 3;

    public static void ExportCommandLine()
    {
        var args = Environment.GetCommandLineArgs();
        var commitArg = Array.IndexOf(args, "-frontRoomsExportSourceCommit");
        if (commitArg < 0 || commitArg + 1 >= args.Length || args[commitArg + 1].Length != 40 ||
            !Array.TrueForAll(args[commitArg + 1].ToCharArray(), Uri.IsHexDigit))
            throw new ArgumentException("Pass the full source SHA using -frontRoomsExportSourceCommit.");

        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(ProfilePath);
        if (profile == null) throw new InvalidOperationException("Missing " + ProfilePath);
        var template = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out var why);
        if (template == null) throw new InvalidOperationException("The authored station template is unavailable: " + why);

        var fixture = new Fixture
        {
            sourceCommit = args[commitArg + 1].ToLowerInvariant(),
            unityVersion = Application.unityVersion,
            profilePath = ProfilePath,
            profileGuid = AssetDatabase.AssetPathToGUID(ProfilePath),
        };
        fixture.cases.Add(CaptureStation(profile, template));
        fixture.cases.Add(CaptureOverlap(profile, template));

        var root = Path.GetFullPath(Path.Combine(Application.dataPath, "..", "Migration", "exports", "unity_chunks", "carve"));
        Directory.CreateDirectory(root);
        var path = Path.Combine(root, "map-carve.json");
        File.WriteAllText(path, JsonUtility.ToJson(fixture, true) + "\n");
        Debug.Log($"[FrontRoomsMigration] Map carve oracle: {fixture.cases.Count} cases at {path}");
    }

    static CarveCase CaptureStation(FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        var settings = profile.Generation(StationSeed);
        var planning = new FrontRoomsMapCache(settings, profile.ModuleData());
        var door = new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2);
        var plan = FrontRoomsStartGroup.Plan(planning, template, door);
        if (!plan.Ready) throw new InvalidOperationException("Station plan unavailable: " + plan.error);
        var cache = new FrontRoomsMapCache(settings, profile.ModuleData());
        var result = Describe("authored-station", settings, cache, template, plan.mapCarve, false, 0);
        CaptureStages(result, cache, plan.mapCarve);
        return result;
    }

    static CarveCase CaptureOverlap(FrontRoomsLevelProfile profile, StartGroupTemplate template)
    {
        var asset = Array.Find(profile.modules, m => m != null && m.name == "L0_WaitingRoom_4x3");
        if (asset == null) throw new InvalidOperationException("Missing the authored 4 by 3 waiting room.");
        var kept = asset.data.Clone();
        var dropped = asset.data.Clone();
        // Give the controlled key spot explicit host metadata so the move must clear it.
        var markerIndex = Array.FindIndex(dropped.markers, m => m.kind == ModuleMarkerKind.KeySpot);
        dropped.markers[markerIndex].host = dropped.props[0].kit;

        var settings = profile.Generation(OverlapSeed);
        settings.moduleChance = 0;
        var cache = new FrontRoomsMapCache(settings, profile.ModuleData()) { Tier = 2 };
        var (coord, x, y) = FindOverlap(cache.Generator, dropped);
        cache.Place(coord, kept, x, y);
        cache.Place(coord, dropped, x + 1, y);

        var o = MapGrid.ChunkOrigin(coord);
        var stationX = o.x + MapGrid.ChunkCells;
        var stationY = o.y + MapGrid.ChunkCells - template.depth;
        var layout = new StartGroupLayout
        {
            station = new CellRect(stationX, stationY, StartGroupTemplate.Width, template.depth),
            door = new GridCoord(stationX + template.entrance, stationY),
            e1In = new GridCoord(stationX + template.entrance, o.y + MapGrid.ChunkCells - 1),
            e1Out = new GridCoord(stationX + template.entrance, o.y + MapGrid.ChunkCells),
            e2In = new GridCoord(stationX, stationY + template.e2Row),
            e2Out = new GridCoord(stationX - 1, stationY + template.e2Row),
            exit = new GridCoord(o.x + x + dropped.width, o.y + y),
        };

        // Shape only the input needed to isolate overlap, both seams and a key move.
        var overlay = new StartGroupCarve();
        overlay.pinned.Add(coord);
        overlay.Force(layout.e1In, layout.e1Out, EdgeKind.Arch, StartGroupCarve.Source.Template);
        overlay.Force(layout.e2Out, layout.e2In, EdgeKind.Arch, StartGroupCarve.Source.Template);
        overlay.Force(layout.exit, layout.exit + new GridCoord(1, 0), EdgeKind.Open, StartGroupCarve.Source.RepairA);
        overlay.repairA = 1;

        for (var i = 0; i < ShiftedRevision; i++) cache.Shift(coord);
        var before = cache.Get(coord);
        if (!before.keySpot || string.IsNullOrEmpty(before.keyHost))
            throw new InvalidOperationException("Expected a key hosted on the later overlapping room.");
        var target = FindMovedKeyCell(cache.Generator, before, layout);
        overlay.keyMoves.Add(new StartGroupKeyMove { zone = coord, from = before.keyCell, site = before.keySiteCell, to = target });

        var carve = FrontRoomsMapCarve.From(overlay, template, layout, default);
        var result = Describe("overlap-key-negative-seams", settings, cache, template, carve, true, ShiftedRevision);
        result.placements.Add(new Placement { coord = coord, x = x, y = y, module = kept });
        result.placements.Add(new Placement { coord = coord, x = x + 1, y = y, module = dropped });
        CaptureStages(result, cache, carve);

        var later = result.after.Find(c => c.coord == coord);
        var survivorLamp = MapGrid.LocalIndex(x + 1, y + 1);
        var autoLamp = MapGrid.LocalIndex(x + dropped.width, y + dropped.depth - 1);
        if (later.revision != ShiftedRevision || later.tier != 2 || later.keyCell != target || later.keySiteCell != target ||
            later.keySpot || !string.IsNullOrEmpty(later.keyHost) || later.rooms.Length >= before.rooms.Length ||
            before.lamp[survivorLamp] == later.lamp[survivorLamp] || later.lamp[survivorLamp] != kept.LampAt(1, 1) ||
            before.lamp[autoLamp] == ModuleLamp.Auto || later.lamp[autoLamp] != ModuleLamp.Auto)
            throw new InvalidOperationException("The controlled carve did not exercise all room, lamp and key assertions.");
        return result;
    }

    static (GridCoord coord, int x, int y) FindOverlap(FrontRoomsMapGenerator generator, RoomModuleData module)
    {
        var marker = Array.Find(module.markers, m => m.kind == ModuleMarkerKind.KeySpot);
        for (var cy = -1; cy >= -8; cy--)
        for (var cx = -1; cx >= -8; cx--)
        {
            var coord = new GridCoord(cx, cy);
            var chunk = generator.Generate(coord, ShiftedRevision, 2);
            if (!chunk.hasKey || chunk.ownZone.height != module.height || chunk.ownZone.theme != module.theme) continue;
            var origin = chunk.Origin;
            for (var y = 0; y + module.depth <= MapGrid.ChunkCells; y++)
            for (var x = 0; x + module.width + 1 < MapGrid.ChunkCells; x++)
            {
                if (!new CellRect(x + 1, y, module.width, module.depth)
                    .Contains(chunk.keySiteCell.x - origin.x, chunk.keySiteCell.y - origin.y)) continue;
                var keyCell = chunk.Cell(x + 1 + Mathf.FloorToInt(marker.x / MapGrid.CellSize),
                    y + Mathf.FloorToInt(marker.z / MapGrid.CellSize));
                if (generator.ZoneOf(keyCell).id != coord) continue;
                var fits = true;
                for (var j = y; j < y + module.depth && fits; j++)
                for (var i = x; i <= x + module.width && fits; i++)
                {
                    var zone = generator.ZoneOf(chunk.Cell(i, j));
                    fits = zone.height == module.height && zone.theme == module.theme;
                }
                if (fits) return (coord, x, y);
            }
        }
        throw new InvalidOperationException("No negative chunk in the bounded range fits the overlap fixture.");
    }

    static GridCoord FindMovedKeyCell(FrontRoomsMapGenerator generator, MapChunk before, StartGroupLayout layout)
    {
        for (var y = 0; y < MapGrid.ChunkCells; y++)
        for (var x = 0; x < MapGrid.ChunkCells; x++)
        {
            var cell = before.Cell(x, y);
            if (!layout.Protected(cell) && cell != before.keyCell && cell != before.keySiteCell &&
                generator.ZoneOf(cell).id == before.coord) return cell;
        }
        throw new InvalidOperationException("No distinct unprotected cell for the controlled key move.");
    }

    static CarveCase Describe(string name, MapSettings settings, FrontRoomsMapCache cache, StartGroupTemplate template,
        FrontRoomsMapCarve carve, bool keepRevisions, int initialRevision)
    {
        var result = new CarveCase
        {
            name = name,
            settings = settings,
            tier = cache.Tier,
            keepRevisions = keepRevisions,
            layout = carve.Layout,
            root = carve.Root,
            hash = carve.Hash,
            pins = new List<GridCoord>(carve.Pins),
            touched = new List<GridCoord>(carve.Touched),
            moves = new List<StartGroupKeyMove>(carve.Moves),
        };
        var layout = carve.Layout;
        foreach (var edge in carve.Edges)
        {
            var record = new EdgeWrite { a = edge.a, b = edge.b, kind = edge.kind, isProtected = edge.isProtected };
            result.forcedEdges.Add(record);
            if (carve.BorderOverride.ContainsKey(MapGrid.EdgeId(edge.a, edge.b))) result.borderOverrides.Add(record);
        }
        AddSpan(result, carve, layout.e1In, layout.e1Out);
        AddSpan(result, carve, layout.e2Out, layout.e2In);
        var s = layout.station;
        for (var y = 0; y < s.h; y++)
        for (var x = 0; x < s.w; x++)
        {
            var cell = new GridCoord(s.x + x, s.y + y);
            result.protectedCells.Add(cell);
            result.lamps.Add(new LampWrite { cell = cell, lamp = template.LampAt(x, y) });
        }
        for (var i = 1; i <= layout.corridor; i++) result.protectedCells.Add(layout.Corridor(i));
        result.protectedCells.Add(layout.exit);
        result.lamps.Add(new LampWrite { cell = layout.e1Out, lamp = ModuleLamp.Steady });
        result.sampled.AddRange(result.touched);
        var outside = carve.Pins[0];
        do { outside = outside + new GridCoord(1, 1); } while (result.sampled.Contains(outside));
        result.sampled.Add(outside);
        foreach (var cell in result.sampled)
            result.initialRevisions.Add(new Revision { coord = cell, revision = cache.RevisionOf(cell) });
        if (initialRevision != cache.RevisionOf(carve.Pins[0]))
            throw new InvalidOperationException("The fixture pin started at the wrong revision.");
        return result;
    }

    static void AddSpan(CarveCase result, FrontRoomsMapCarve carve, GridCoord a, GridCoord b)
    {
        if (carve.TryArch(a, b, out var width, out var centre))
            result.spans.Add(new Arch { a = a, b = b, width = width, center = centre });
    }

    static void CaptureStages(CarveCase result, FrontRoomsMapCache cache, FrontRoomsMapCarve carve)
    {
        result.before = ReadChunks(cache, result.sampled);
        cache.SetCarve(carve, result.keepRevisions);
        result.after = ReadChunks(cache, result.sampled);
        if (!carve.SetReceptionDoors(true)) throw new InvalidOperationException("Reception gates could not switch to doors.");
        cache.SetCarve(carve, true);
        result.reception = ReadChunks(cache, result.sampled);
        if (!carve.SetReceptionDoors(false)) throw new InvalidOperationException("Reception gates could not switch to arches.");
        cache.SetCarve(carve, true);
        result.restored = ReadChunks(cache, result.sampled);
        cache.ClearCarve();
        result.cleared = ReadChunks(cache, result.sampled);
        foreach (var pin in result.pins)
            if (result.after.Find(c => c.coord == pin).revision != (result.keepRevisions ? cache.RevisionOf(pin) : 0))
                throw new InvalidOperationException("The pin revision did not match the requested cache policy.");
    }

    static List<MapChunk> ReadChunks(FrontRoomsMapCache cache, List<GridCoord> coords)
    {
        var chunks = new List<MapChunk>(coords.Count);
        foreach (var coord in coords) chunks.Add(cache.Get(coord));
        return chunks;
    }

    [Serializable]
    sealed class Fixture
    {
        public string schema = "frontrooms.unreal.map-carve";
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion, profilePath, profileGuid;
        public List<CarveCase> cases = new List<CarveCase>();
    }

    [Serializable]
    sealed class CarveCase
    {
        public string name, hash;
        public MapSettings settings;
        public int tier;
        public bool keepRevisions;
        public StartGroupLayout layout;
        public GridCoord root;
        public List<GridCoord> pins, touched;
        public List<GridCoord> protectedCells = new List<GridCoord>(), sampled = new List<GridCoord>();
        public List<Revision> initialRevisions = new List<Revision>();
        public List<StartGroupKeyMove> moves;
        public List<EdgeWrite> forcedEdges = new List<EdgeWrite>();
        public List<EdgeWrite> borderOverrides = new List<EdgeWrite>();
        public List<Placement> placements = new List<Placement>();
        public List<LampWrite> lamps = new List<LampWrite>();
        public List<Arch> spans = new List<Arch>();
        public List<MapChunk> before, after, reception, restored, cleared;
    }

    [Serializable]
    struct Revision { public GridCoord coord; public int revision; }

    [Serializable]
    struct Placement { public GridCoord coord; public int x, y; public RoomModuleData module; }

    [Serializable]
    struct LampWrite { public GridCoord cell; public ModuleLamp lamp; }

    [Serializable]
    struct EdgeWrite { public GridCoord a, b; public EdgeKind kind; public bool isProtected; }

    [Serializable]
    struct Arch { public GridCoord a, b; public float width, center; }
}
