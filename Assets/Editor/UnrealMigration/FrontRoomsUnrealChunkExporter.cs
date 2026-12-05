using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// Exports the Unity generator's authoritative chunk data for the Unreal
/// migration. Geometry is intentionally not exported here: UE will rebuild
/// presentation from the same deterministic data and sidecar assets.
/// </summary>
public static class FrontRoomsUnrealChunkExporter
{
    const string ProfilePath = "Assets/Levels/FrontRoomsLevel0.asset";
    static readonly int[] GoldenSeeds = { 2554, 20388, 20261001 };
    const string ModuleCatalogSchema = "frontrooms.unreal.room-module-catalog";
    const string AuthoredChunksSchema = "frontrooms.unreal.authored-chunks";

    [MenuItem("FrontRooms/Migration/Export Unreal golden chunks")]
    public static void ExportGoldenChunksMenu()
    {
        ExportGoldenChunks(GoldenSeeds, 1);
        Debug.Log("[FrontRoomsMigration] Exported Unreal golden chunks.");
    }

    /// <summary>
    /// Command-line entry point for a later CI job:
    /// -executeMethod FrontRoomsUnrealChunkExporter.ExportGoldenChunksCommandLine
    /// -frontRoomsExportRadius 1
    /// -frontRoomsExportSeeds 2554,20388,20261001
    /// -frontRoomsExportNoModules (separate procedural parity output)
    /// -frontRoomsExportRevision 3 (separate nonzero-revision output)
    /// -frontRoomsExportAuthoredModules -frontRoomsExportSourceCommit FULL_SHA (separate catalog and placement fixtures)
    /// </summary>
    public static void ExportGoldenChunksCommandLine()
    {
        var radius = 1;
        var seeds = GoldenSeeds;
        var revision = 0;
        var includeModules = true;
        var exportAuthored = false;
        var sourceCommit = "";
        string authoredOutput = null;
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length; i++)
        {
            if (args[i] == "-frontRoomsExportRadius" && i + 1 < args.Length)
                int.TryParse(args[++i], NumberStyles.Integer, CultureInfo.InvariantCulture, out radius);
            else if (args[i] == "-frontRoomsExportSeeds" && i + 1 < args.Length)
                seeds = ParseSeeds(args[++i]);
            else if (args[i] == "-frontRoomsExportNoModules")
                includeModules = false;
            else if (args[i] == "-frontRoomsExportAuthoredModules")
                exportAuthored = true;
            else if (args[i] == "-frontRoomsExportSourceCommit" && i + 1 < args.Length)
                sourceCommit = args[++i];
            else if (args[i] == "-frontRoomsAuthoredOutput")
            {
                if (i + 1 >= args.Length || args[i + 1].StartsWith("-", StringComparison.Ordinal))
                    throw new ArgumentException("Pass an output directory after -frontRoomsAuthoredOutput.");
                authoredOutput = Path.GetFullPath(args[++i]);
            }
            else if (args[i] == "-frontRoomsExportRevision")
            {
                if (i + 1 >= args.Length ||
                    !int.TryParse(args[++i], NumberStyles.Integer, CultureInfo.InvariantCulture, out revision) || revision < 0)
                    throw new ArgumentException("Expected a nonnegative integer after -frontRoomsExportRevision.");
            }
        }

        if (exportAuthored)
        {
            if (!includeModules || sourceCommit.Length != 40 || !Array.TrueForAll(sourceCommit.ToCharArray(), Uri.IsHexDigit))
                throw new ArgumentException("Authored module exports require module generation and a full source Git commit.");
            ExportAuthoredModuleFixtures(seeds, Mathf.Clamp(radius, 0, 4), revision, sourceCommit.ToLowerInvariant(), authoredOutput);
        }
        else ExportGoldenChunks(seeds, Mathf.Clamp(radius, 0, 4), includeModules, revision);
        AssetDatabase.Refresh();
    }

    public static void ExportGoldenChunks(IReadOnlyList<int> seeds, int radius, bool includeModules = true, int revision = 0)
    {
        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(ProfilePath);
        if (profile == null) throw new InvalidOperationException("Missing " + ProfilePath);

        var outputRoot = Path.GetFullPath(Path.Combine(Application.dataPath, "..", "Migration", "exports", "unity_chunks"));
        if (!includeModules) outputRoot = Path.Combine(outputRoot, "procedural");
        if (revision != 0) outputRoot = Path.Combine(outputRoot, "revision-" + revision.ToString(CultureInfo.InvariantCulture));
        Directory.CreateDirectory(outputRoot);
        var modules = includeModules ? profile.ModuleData() : null;
        foreach (var seed in seeds)
        {
            var settings = profile.Generation(seed);
            var generator = new FrontRoomsMapGenerator(settings, modules);
            var export = new SeedExport { seed = seed, radius = radius, chunks = new List<ChunkExport>() };
            for (var y = -radius; y <= radius; y++)
            for (var x = -radius; x <= radius; x++)
                export.chunks.Add(ToExport<ChunkExport>(generator.Generate(new GridCoord(x, y), revision, 1)));

            var path = Path.Combine(outputRoot, "seed-" + seed.ToString(CultureInfo.InvariantCulture) + ".json");
            File.WriteAllText(path, JsonUtility.ToJson(export, true) + "\n");
            Debug.Log($"[FrontRoomsMigration] Golden seed {seed}, revision {revision}: {export.chunks.Count} chunks at {path}");
        }
    }

    static void ExportAuthoredModuleFixtures(IReadOnlyList<int> seeds, int radius, int revision, string sourceCommit, string output)
    {
        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(ProfilePath);
        if (profile == null) throw new InvalidOperationException("Missing " + ProfilePath);

        var root = output ?? Path.GetFullPath(Path.Combine(Application.dataPath, "..", "Migration", "exports", "unity_chunks", "authored_modules"));
        var fixtureRoot = revision == 0 ? root : Path.Combine(root, "revision-" + revision.ToString(CultureInfo.InvariantCulture));
        Directory.CreateDirectory(fixtureRoot);
        var catalog = BuildModuleCatalog(profile, sourceCommit);
        WriteJson(Path.Combine(root, "module-catalog.json"), catalog);

        foreach (var seed in seeds)
        {
            var generator = new FrontRoomsMapGenerator(profile.Generation(seed), profile.ModuleData());
            var identities = ReadGeneratorModuleIdentities(generator, catalog.modules);
            var fixture = new AuthoredSeedExport
            {
                sourceCommit = sourceCommit,
                unityVersion = Application.unityVersion,
                seed = seed,
                radius = radius,
            };
            for (var y = -radius; y <= radius; y++)
            for (var x = -radius; x <= radius; x++)
            {
                var chunk = generator.Generate(new GridCoord(x, y), revision, 1);
                var record = ToExport<AuthoredChunkExport>(chunk);
                record.lamp = Array.ConvertAll(chunk.lamp, lamp => (int)lamp);
                for (var i = 0; i < chunk.rooms.Length; i++)
                {
                    var module = chunk.ModuleOf(i);
                    if (module == null) continue;
                    if (!identities.TryGetValue(module, out var identity))
                        throw new InvalidOperationException("A stamped Unity room did not preserve its module identity.");
                    var room = chunk.rooms[i];
                    record.modulePlacements.Add(new ModulePlacementExport
                    {
                        roomIndex = i,
                        moduleIndex = identity.moduleIndex,
                        moduleId = identity.moduleId,
                        quarterTurns = identity.quarterTurns,
                        x = room.x, y = room.y, w = room.w, h = room.h,
                    });
                }
                fixture.chunks.Add(record);
            }
            var path = Path.Combine(fixtureRoot, "seed-" + seed.ToString(CultureInfo.InvariantCulture) + ".json");
            WriteJson(path, fixture);
            Debug.Log($"[FrontRoomsMigration] Authored golden seed {seed}, revision {revision}: {fixture.chunks.Count} chunks at {path}");
        }
    }

    internal static void WriteCatalog(string path, FrontRoomsLevelProfile profile, string sourceCommit, int profileSeed)
    {
        WriteJson(path, BuildModuleCatalog(profile, sourceCommit, profileSeed));
    }

    static ModuleCatalogExport BuildModuleCatalog(FrontRoomsLevelProfile profile, string sourceCommit, int profileSeed = 0)
    {
        var profilePath = AssetDatabase.GetAssetPath(profile);
        var profileGuid = AssetDatabase.AssetPathToGUID(profilePath);
        if (string.IsNullOrEmpty(profileGuid)) throw new InvalidOperationException("Missing GUID for the catalog's level profile.");
        var settings = profile.Generation(profileSeed);
        var catalog = new ModuleCatalogExport
        {
            sourceCommit = sourceCommit,
            unityVersion = Application.unityVersion,
            profilePath = profilePath,
            profileGuid = profileGuid,
            cellSizeMetres = MapGrid.CellSize,
            generation = settings,
            moduleChance = settings.moduleChance,
            moduleTier = settings.moduleTier,
        };
        // Mirror the profile's asset deduplication and stable ordinal name order.
        var seen = new HashSet<FrontRoomsRoomModule>();
        var entries = new List<(FrontRoomsRoomModule asset, int profileIndex)>();
        var sourceModules = profile.modules ?? Array.Empty<FrontRoomsRoomModule>();
        for (var i = 0; i < sourceModules.Length; i++)
        {
            var asset = sourceModules[i];
            if (asset != null && asset.data != null && seen.Add(asset)) entries.Add((asset, i));
        }
        entries.Sort((a, b) =>
        {
            var names = string.CompareOrdinal(a.asset.name, b.asset.name);
            return names != 0 ? names : a.profileIndex.CompareTo(b.profileIndex);
        });
        foreach (var (asset, profileIndex) in entries)
        {
            var data = asset.data.Clone();
            data.Normalize();
            if (data.weight <= 0f) continue;
            var sourcePath = AssetDatabase.GetAssetPath(asset);
            var id = AssetDatabase.AssetPathToGUID(sourcePath);
            if (string.IsNullOrEmpty(id)) throw new InvalidOperationException("Missing GUID for room module " + asset.name);
            var module = new ModuleExport
            {
                moduleIndex = catalog.modules.Count,
                profileIndex = profileIndex,
                id = id,
                name = asset.name,
                sourcePath = sourcePath,
                data = data,
            };
            var turnCount = data.allowRotate ? 4 : 1;
            for (var turn = 0; turn < turnCount; turn++)
                module.turns.Add(new ModuleTurnExport { quarterTurns = turn, data = turn == 0 ? data : data.Rotated(turn) });
            catalog.modules.Add(module);
        }

        var kits = new SortedSet<string>(StringComparer.Ordinal);
        foreach (var module in catalog.modules)
            foreach (var prop in module.data.props)
                if (!string.IsNullOrEmpty(prop.kit)) kits.Add(prop.kit);
        foreach (var kit in kits)
        {
            // These are the local X/Z bounds that PropsLeftOut uses in the actual map.
            var bounds = FrontRoomsMapWorld.KitFootprint(kit);
            if (bounds == null)
            {
                catalog.unresolvedPropKits.Add(kit);
                continue;
            }
            catalog.propKits.Add(new PropKitExport
            {
                kit = kit,
                centreX = (bounds[0] + bounds[2]) * 0.5f,
                centreZ = (bounds[1] + bounds[3]) * 0.5f,
                width = bounds[2] - bounds[0],
                depth = bounds[3] - bounds[1],
                height = bounds[4],
            });
        }
        return catalog;
    }

    static Dictionary<RoomModuleData, (int moduleIndex, string moduleId, int quarterTurns)> ReadGeneratorModuleIdentities(
        FrontRoomsMapGenerator generator, IReadOnlyList<ModuleExport> catalog)
    {
        // RoomModuleStamp stores the generator's turned instance in MapChunk.roomModules.
        // Read those instance references in the Editor so symmetric modules still have an
        // unambiguous selected quarter turn, without adding metadata to gameplay objects.
        var field = typeof(FrontRoomsMapGenerator).GetField("modules", BindingFlags.Instance | BindingFlags.NonPublic);
        var library = field?.GetValue(generator) as IReadOnlyList<RoomModuleData[]>;
        if (library == null || library.Count != catalog.Count)
            throw new InvalidOperationException("Unity generator module library disagrees with the module catalog.");
        var identities = new Dictionary<RoomModuleData, (int moduleIndex, string moduleId, int quarterTurns)>();
        for (var i = 0; i < library.Count; i++)
        {
            var module = catalog[i];
            for (var turn = 0; turn < library[i].Length; turn++)
            {
                var actual = library[i][turn];
                if (actual == null && turn >= module.turns.Count) continue;
                if (actual == null || turn >= module.turns.Count ||
                    JsonUtility.ToJson(actual) != JsonUtility.ToJson(module.turns[turn].data))
                    throw new InvalidOperationException($"Unity generator module differs from catalog at {i}, turn {turn}.");
                identities.Add(actual, (i, module.id, turn));
            }
        }
        return identities;
    }

    static void WriteJson(string path, object value) => File.WriteAllText(path, JsonUtility.ToJson(value, true) + "\n");

    static int[] ParseSeeds(string value)
    {
        var parts = value.Split(',');
        var result = new List<int>();
        foreach (var part in parts)
            if (int.TryParse(part.Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out var seed)) result.Add(seed);
        return result.Count == 0 ? GoldenSeeds : result.ToArray();
    }

    static T ToExport<T>(MapChunk chunk) where T : ChunkExport, new()
    {
        var output = new T
        {
            x = chunk.coord.x,
            y = chunk.coord.y,
            revision = chunk.revision,
            tier = chunk.tier,
            ownZone = ToExport(chunk.ownZone),
            zone = new CoordExport[chunk.zone.Length],
            height = new int[chunk.height.Length],
            east = ToInts(chunk.east),
            north = ToInts(chunk.north),
            west = ToInts(chunk.west),
            south = ToInts(chunk.south),
            pillar = chunk.pillar,
            pillarStyle = chunk.pillarStyle,
            hasKey = chunk.hasKey,
            keyCell = ToExport(chunk.keyCell),
            keySiteCell = ToExport(chunk.keySiteCell),
            keySpot = chunk.keySpot,
            keyX = chunk.keyX,
            keyZ = chunk.keyZ,
            keyY = chunk.keyY,
            keyYaw = chunk.keyYaw,
            keyHost = chunk.keyHost,
            rooms = new RectExport[chunk.rooms.Length],
            roomModulePresent = new bool[chunk.roomModules == null ? 0 : chunk.roomModules.Length],
        };

        for (var i = 0; i < chunk.zone.Length; i++)
        {
            output.zone[i] = ToExport(chunk.zone[i]);
            output.height[i] = (int)chunk.height[i];
        }
        for (var i = 0; i < chunk.rooms.Length; i++)
        {
            var room = chunk.rooms[i];
            output.rooms[i] = new RectExport { x = room.x, y = room.y, w = room.w, h = room.h };
            if (i < output.roomModulePresent.Length) output.roomModulePresent[i] = chunk.roomModules[i] != null;
        }
        return output;
    }

    static int[] ToInts(EdgeKind[] values)
    {
        var result = new int[values.Length];
        for (var i = 0; i < values.Length; i++) result[i] = (int)values[i];
        return result;
    }

    static CoordExport ToExport(GridCoord value) => new CoordExport { x = value.x, y = value.y };

    static ZoneExport ToExport(ZoneInfo value) => new ZoneExport
    {
        x = value.id.x,
        y = value.id.y,
        height = (int)value.height,
        theme = (int)value.theme,
        siteX = value.siteX,
        siteZ = value.siteZ,
    };

    [Serializable]
    sealed class SeedExport
    {
        public int seed;
        public int radius;
        public List<ChunkExport> chunks;
    }

    [Serializable]
    class ChunkExport
    {
        public int x, y, revision, tier;
        public ZoneExport ownZone;
        public CoordExport[] zone;
        public int[] height, east, north, west, south;
        public bool[] pillar;
        public byte[] pillarStyle;
        public bool hasKey;
        public CoordExport keyCell, keySiteCell;
        public bool keySpot;
        public float keyX, keyZ, keyY, keyYaw;
        public string keyHost;
        public RectExport[] rooms;
        public bool[] roomModulePresent;
    }

    [Serializable]
    sealed class ModuleCatalogExport
    {
        public string schema = ModuleCatalogSchema;
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion, profilePath, profileGuid;
        public MapSettings generation;
        public float cellSizeMetres, moduleChance;
        public int moduleTier;
        public List<ModuleExport> modules = new List<ModuleExport>();
        public List<PropKitExport> propKits = new List<PropKitExport>();
        public List<string> unresolvedPropKits = new List<string>();
    }

    [Serializable]
    struct PropKitExport
    {
        public string kit;
        public float centreX, centreZ, width, depth, height;
    }

    [Serializable]
    sealed class ModuleExport
    {
        public int moduleIndex, profileIndex;
        public string id, name, sourcePath;
        public RoomModuleData data;
        public List<ModuleTurnExport> turns = new List<ModuleTurnExport>();
    }

    [Serializable]
    sealed class ModuleTurnExport
    {
        public int quarterTurns;
        public RoomModuleData data;
    }

    [Serializable]
    sealed class AuthoredSeedExport
    {
        public string schema = AuthoredChunksSchema;
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion;
        public int seed, radius;
        public List<AuthoredChunkExport> chunks = new List<AuthoredChunkExport>();
    }

    [Serializable]
    sealed class AuthoredChunkExport : ChunkExport
    {
        public int[] lamp;
        public List<ModulePlacementExport> modulePlacements = new List<ModulePlacementExport>();
    }

    [Serializable]
    struct ModulePlacementExport
    {
        public int roomIndex, moduleIndex;
        public string moduleId;
        public int quarterTurns, x, y, w, h;
    }

    [Serializable]
    struct CoordExport { public int x, y; }

    [Serializable]
    struct ZoneExport
    {
        public int x, y, height, theme;
        public float siteX, siteZ;
    }

    [Serializable]
    struct RectExport { public int x, y, w, h; }
}
