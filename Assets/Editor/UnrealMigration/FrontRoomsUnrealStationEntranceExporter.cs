using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

public static partial class FrontRoomsUnrealTitleVignetteExporter
{
    public static void ExportStationEntrance()
    {
        var args = Environment.GetCommandLineArgs();
        var output = RequiredStationEntranceArgument(args, "-frontRoomsStationEntranceOut");
        var commit = RequiredStationEntranceArgument(args, "-frontRoomsExportSourceCommit");
        if (commit.Length != 40 || !Array.TrueForAll(commit.ToCharArray(), Uri.IsHexDigit))
            throw new ArgumentException("Pass the full source SHA with -frontRoomsExportSourceCommit.");

        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>("Assets/Levels/FrontRoomsLevel0.asset");
        var module = profile != null ? profile.StationData() : null;
        if (module == null) throw new InvalidOperationException("The original Level0 station module is unavailable.");
        var template = StartGroupTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out var reason);
        if (template == null) throw new InvalidOperationException(reason);

        const int seed = 20656951;
        var root = new GameObject("Station entrance export") { hideFlags = HideFlags.DontSave };
        var today = FrontRoomsDoubleDoorKit.Today;
        var lites = FrontRoomsDoubleDoorKit.Lites;
        try
        {
            FrontRoomsDoubleDoorKit.Today = false;
            FrontRoomsDoubleDoorKit.Lites = true;
            var map = FrontRoomsMapWorld.CreateEmbedded(root.transform, profile, seed);
            if (map.Cache == null)
                CallStationEntranceMethod(map, "Awake");

            var doorCell = new GridCoord(Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize), 2);
            var plan = FrontRoomsStartGroup.Plan(map.Cache, template, doorCell);
            if (!plan.Ready || !map.SetStation(plan, module))
                throw new InvalidOperationException("The original start group could not mount: " + plan.error);

            var station = map.Station;
            var room = FrontRoomsStationTrim.Room.From(map);
            var dress = station.gameObject.AddComponent<FrontRoomsStationDress>();
            var binding = typeof(FrontRoomsStationDress).GetField("set", BindingFlags.Instance | BindingFlags.NonPublic)
                ?? throw new MissingFieldException(typeof(FrontRoomsStationDress).FullName, "set");
            binding.SetValue(dress, station);
            CallStationEntranceMethod(dress, "DressEntrance", room);
            CallStationEntranceMethod(dress, "MountPlates");

            var door = NeedStationEntranceChild(station.Entrance, "Static entrance door (the stream door, shut)");
            var startPlate = NeedStationEntranceChild(station.Liner, "BUSINESS HOURS plate (start area)");
            var returnPlate = NeedStationEntranceChild(station.Entrance, "BUSINESS HOURS plate (static entrance)");
            var boxes = door.GetComponentsInChildren<BoxCollider>(true);
            if (boxes.Length != 2 || boxes.Any(box => box.name != "locked door collider" || !box.enabled) ||
                door.GetComponentsInChildren<Collider>(true).Length != boxes.Length)
                throw new InvalidOperationException("The original entrance should supply only its two locked-door query boxes.");
            if (startPlate.GetComponent<Collider>() || returnPlate.GetComponent<Collider>())
                throw new InvalidOperationException("The original business-hours plates should be render-only.");

            var line = new Vector3((plan.layout.door.x + .5f) * MapGrid.CellSize, 0f, room.south);
            var assets = new Assets(new Catalog());
            var catalog = new StationEntranceCatalog
            {
                sourceCommit = commit.ToLowerInvariant(),
                unityVersion = Application.unityVersion,
                seed = seed,
                sourceDoor = plan.layout.door,
                meshes = assets.catalog.meshes,
                materials = assets.catalog.materials,
                parts = new[]
                {
                    ReadStationEntranceArt("staticDoor", door, line, assets),
                    ReadStationEntranceArt("linerPlate", startPlate, line, assets),
                    ReadStationEntranceArt("returnedPlate", returnPlate, line, assets)
                }
            };
            var destination = Path.GetFullPath(output);
            Directory.CreateDirectory(Path.GetDirectoryName(destination));
            File.WriteAllText(destination, JsonUtility.ToJson(catalog) + "\n", new UTF8Encoding(false));
            Debug.Log($"[FrontRoomsMigration] Station entrance: {catalog.meshes.Count} meshes, {catalog.materials.Count} materials, {boxes.Length} query shapes at {destination}.");
        }
        finally
        {
            FrontRoomsDoubleDoorKit.Today = today;
            FrontRoomsDoubleDoorKit.Lites = lites;
            UnityEngine.Object.DestroyImmediate(root);
        }
    }

    static string RequiredStationEntranceArgument(string[] args, string flag)
    {
        var option = Array.IndexOf(args, flag);
        if (option < 0 || option + 1 >= args.Length || args[option + 1].StartsWith("-", StringComparison.Ordinal))
            throw new ArgumentException("Missing value for " + flag);
        return args[option + 1];
    }

    static void CallStationEntranceMethod(object source, string name, params object[] args)
    {
        var method = source.GetType().GetMethod(name, BindingFlags.Instance | BindingFlags.NonPublic)
            ?? throw new MissingMethodException(source.GetType().FullName, name);
        method.Invoke(source, args);
    }

    static Transform NeedStationEntranceChild(GameObject parent, string name)
    {
        var result = parent != null ? parent.transform.Find(name) : null;
        if (!result) throw new InvalidOperationException("Original station dress is missing " + name);
        return result;
    }

    static StationEntranceArt ReadStationEntranceArt(string phasePart, Transform root, Vector3 line, Assets assets)
    {
        var entry = new StationEntranceArt
        {
            part = phasePart, origin = root.position - line, rotation = root.rotation
        };
        var indices = new Dictionary<Transform, int>();
        ReadNode(root, -1, entry.nodes, indices, assets);
        foreach (var group in root.GetComponentsInChildren<LODGroup>(true))
        {
            var lod = new LodGroup { node = Index(group, indices), size = group.size, reference = group.localReferencePoint };
            foreach (var level in group.GetLODs())
            {
                lod.levels.Add(new LodLevel
                {
                    height = level.screenRelativeTransitionHeight, fade = level.fadeTransitionWidth,
                    renderers = level.renderers.Select(renderer => Index(renderer, indices)).Where(index => index >= 0).ToList()
                });
            }
            entry.lods.Add(lod);
        }
        if (!entry.nodes.Any(node => node.active && node.render && node.mesh >= 0))
            throw new InvalidOperationException("Original station art contains no renderers: " + phasePart);
        return entry;
    }

    [Serializable] sealed class StationEntranceCatalog
    {
        public string schema = "frontrooms.unreal.station-entrance";
        public int version = 1;
        public string sourceCommit, unityVersion;
        public int seed;
        public GridCoord sourceDoor;
        public List<MeshData> meshes;
        public List<MaterialData> materials;
        public StationEntranceArt[] parts;
    }

    [Serializable] sealed class StationEntranceArt
    {
        public string part;
        public Vector3 origin;
        public Quaternion rotation;
        public List<Node> nodes = new List<Node>();
        public List<LodGroup> lods = new List<LodGroup>();
    }
}

