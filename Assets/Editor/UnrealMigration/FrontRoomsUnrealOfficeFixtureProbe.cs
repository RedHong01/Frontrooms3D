using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

// A synchronous, graphics-free readback of the shipped Office solver and the inputs provided by the map.
public static class FrontRoomsUnrealOfficeFixtureProbe
{
    const BindingFlags Hidden = BindingFlags.Static | BindingFlags.NonPublic;
    const BindingFlags Instance = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;
    static readonly Type Kit = typeof(FrontRoomsOfficeKit);

    public static void ExportCommandLine()
    {
        var result = 1;
        GameObject root = null;
        FrontRoomsLevelProfile profile = null;
        FrontRoomsMapWorld world = null;
        var previous = FrontRoomsMapWorld.OfficeDressProbe;
        try
        {
            if (!Application.isBatchMode) throw new InvalidOperationException("Use Unity in batch mode.");
            var seed = Integer("-frontRoomsSceneSeed");
            var coord = new GridCoord(Integer("-frontRoomsOfficeChunkX"), Integer("-frontRoomsOfficeChunkY"));
            var source = Argument("-frontRoomsSceneSourceCommit");
            if (source.Length != 40) throw new ArgumentException("The source commit must be the full hash.");
            var path = Path.GetFullPath(Argument("-frontRoomsSceneOutput"));
            EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
            root = new GameObject("Office fixture probe");
            profile = UnityEngine.Object.Instantiate(AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>("Assets/Levels/FrontRoomsLevel0.asset"));
            profile.generation = profile.Generation(seed);
            world = root.AddComponent<FrontRoomsMapWorld>();
            world.Profile = profile;
            world.StreamFocus = new Vector3((coord.x + .5f) * MapGrid.ChunkSize, 0f, (coord.y + .5f) * MapGrid.ChunkSize);
            var rooms = new List<Room>();
            FrontRoomsMapWorld.OfficeDressProbe = (dressing, floor, clear, obstacles) =>
            {
                if (dressing.parent.TryGetComponent<FrontRoomsWallFixtureSet>(out var set) && set.coord.Equals(coord))
                    rooms.Add(new Room { root = dressing, floor = floor, clear = clear, obstacles = obstacles });
            };
            world.BuildForCapture();
            var snapshot = new Snapshot { sourceCommit = source, unityVersion = Application.unityVersion, seed = seed,
                coord = coord, settled = world.Settled, built = world.BuiltChunkCount, rooms = rooms };
            if (!world.Settled || world.FailedChunkCount != 0 || rooms.Count == 0 ||
                !world.Cache.TryGetGenerated(coord, out var chunk))
                throw new InvalidOperationException("The Office chunk did not settle or furnished no rooms.");

            foreach (var room in rooms)
            {
                room.roomIndex = Array.FindIndex(chunk.rooms, cell =>
                    Mathf.Abs(cell.x * MapGrid.CellSize + ModuleUnits.WallHalf - room.floor.xMin) < .001f
                    && Mathf.Abs(cell.y * MapGrid.CellSize + ModuleUnits.WallHalf - room.floor.yMin) < .001f);
                if (room.roomIndex < 0) throw new InvalidOperationException("The Office probe could not identify the built room.");
                room.roomSeed = unchecked((int)MapHash.Hash(seed, coord.x * 16 + room.roomIndex, coord.y, 307, chunk.revision));
                room.ceiling = MapGrid.CeilingHeight(world.Cache.ZoneOf(chunk.Cell(chunk.rooms[room.roomIndex].x, chunk.rooms[room.roomIndex].y)).height);
                var module = chunk.ModuleOf(room.roomIndex);
                room.module = module == null ? "" : $"{module.width}x{module.depth} {module.fill}";
                foreach (Transform child in room.root)
                    room.layout.Add(new Node { name = child.name, position = child.localPosition, yaw = child.localEulerAngles.y, children = child.childCount });
                room.feedPositions = new List<Vector3>();
                var set = room.root.parent.GetComponent<FrontRoomsWallFixtureSet>();
                for (var i = set.fixtures.Count - set.extraCount; i < set.fixtures.Count; i++)
                {
                    var f = set.fixtures[i];
                    if (f.cls == FrontRoomsWallFixtures.FixtureClass.Floor && room.floor.Contains(new Vector2(f.position.x, f.position.z)))
                        room.feedPositions.Add(f.position);
                }
                TracePods(room);
            }

            Directory.CreateDirectory(Path.GetDirectoryName(path));
            using (var stream = new FileStream(path, FileMode.CreateNew))
            using (var output = new StreamWriter(stream, new UTF8Encoding(false)))
                output.Write(JsonUtility.ToJson(snapshot, true) + "\n");
            Debug.Log($"[FrontRoomsMigration] Office fixture probe: {path}; {rooms.Count} furnished rooms, {world.BuiltChunkCount} settled chunks.");
            result = 0;
        }
        catch (Exception error) { Debug.LogException(error); }
        finally
        {
            FrontRoomsMapWorld.OfficeDressProbe = previous;
            if (world != null) world.Release();
            if (root != null) UnityEngine.Object.DestroyImmediate(root);
            if (profile != null) UnityEngine.Object.DestroyImmediate(profile);
        }
        EditorApplication.Exit(result);
    }

    static int Integer(string name) => int.Parse(Argument(name), CultureInfo.InvariantCulture);

    static string Argument(string name)
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, name);
        if (index < 0 || index + 1 >= args.Length) throw new ArgumentException("Missing " + name);
        return args[index + 1];
    }

    static object Call(string name, params object[] args) => Kit.GetMethod(name, Hidden).Invoke(null, args);
    static object Invoke(object receiver, string name, params object[] args) =>
        receiver.GetType().GetMethod(name, Instance).Invoke(receiver, args);

    static void PreparePodTrace(Room room, out object rng, out object occ, out Rect[] clear, out FrontRoomsDressBuild build)
    {
        var floor = room.floor;
        var rngType = Kit.GetNestedType("Rng", BindingFlags.NonPublic);
        rng = Activator.CreateInstance(rngType, new object[] { room.roomSeed });
        var occupancyType = Kit.GetNestedType("Occupancy", BindingFlags.NonPublic);
        occ = Activator.CreateInstance(occupancyType, new object[] { floor });
        var entrance = (Rect[])Call("ClipStrips", room.clear, floor);
        foreach (var r in entrance) Invoke(occ, "ReserveHard", Call("Expand", r, .25f));
        foreach (var o in room.obstacles)
        {
            Invoke(occ, "TakeProp", o);
            Invoke(occ, "ReserveHard", Call("Expand", o, .45f));
        }
        clear = (Rect[])Invoke(occ, "Joined", entrance, FrontRoomsOfficeKit.MinAisle);
        var sides = Call("Sides", floor);
        rngType.GetMethod("Shuffle", Instance).MakeGenericMethod(Kit.GetNestedType("WallSide", BindingFlags.NonPublic))
            .Invoke(rng, new[] { sides });
        var latticeType = Kit.GetNestedType("Lattice", BindingFlags.NonPublic);
        var lattice = latticeType.GetMethod("Of", BindingFlags.Public | BindingFlags.Static).Invoke(null, new object[] { floor });
        build = new FrontRoomsDressBuild(room.root);
        foreach (var _ in (IEnumerable)Call("PlaceWallUnits", build, floor, room.ceiling, rng, occ, clear, sides, lattice)) { }
    }

    static void TraceSourceIterator(Room room, uint chairs)
    {
        PreparePodTrace(room, out var rng, out var occ, out var clear, out var build);
        var runs = new List<Rect>();
        var infos = Activator.CreateInstance(typeof(List<>).MakeGenericType(Kit.GetNestedType("RunInfo", BindingFlags.NonPublic)));
        var moves = ((IEnumerable)Call("PlacePods", build, room.floor, rng, occ, clear, runs, chairs, infos)).GetEnumerator();
        var state = rng.GetType().GetField("state", Instance);
        var fields = moves.GetType().GetFields(Instance);
        while (moves.MoveNext())
        {
            var step = new SourceStep { rngAfter = (uint)state.GetValue(rng), committed = runs.ToArray() };
            foreach (var field in fields)
            {
                switch (field.GetValue(moves))
                {
                    case float value: step.fields.Add(field.Name + "=" + value.ToString("R", CultureInfo.InvariantCulture)); break;
                    case int value: step.fields.Add(field.Name + "=" + value.ToString(CultureInfo.InvariantCulture)); break;
                    case Rect value: step.fields.Add(field.Name + "=" + value.ToString("G9")); break;
                }
            }
            room.sourceIterator.Add(step);
        }
    }

    static void TracePods(Room room)
    {
        var desk = FrontRoomsKitLibrary.GetInfo(FrontRoomsOfficeKit.Desk);
        var floor = room.floor;
        if (desk == null || Mathf.Min(floor.width, floor.height) < 7f) return;
        PreparePodTrace(room, out var rng, out var occ, out var clear, out var build);
        var state = rng.GetType().GetField("state", Instance);
        room.rngAfterWallUnits = (uint)state.GetValue(rng);
        var runs = new List<Rect>();
        var width = Mathf.Max(1.5f, desk.Size.x) + .064f;
        var depth = Mathf.Max(.75f, desk.Size.z) + .94f;
        var aisle = FrontRoomsOfficeKit.Aisle;
        var alongX = floor.width >= floor.height;
        var longLength = alongX ? floor.width : floor.height;
        var shortLength = alongX ? floor.height : floor.width;
        var rows = shortLength >= 2 * depth + 2.1f + aisle ? 2 : 1;
        var columns = longLength >= 2 * width + 2.1f ? 2 : 1;
        var podLong = columns * width + .064f;
        var podShort = rows * depth + .07f;
        var nLong = Mathf.Max(0, Mathf.FloorToInt((longLength - 2.1f + aisle) / (podLong + aisle)));
        var nShort = Mathf.Max(0, Mathf.FloorToInt((shortLength - 2.1f + aisle) / (podShort + aisle)));
        var startLong = (longLength - (nLong * podLong + (nLong - 1) * aisle)) * .5f;
        var startShort = (shortLength - (nShort * podShort + (nShort - 1) * aisle)) * .5f;
        var chairs = (uint)Kit.GetMethod("Mix", Hidden, null, new[] { typeof(uint) }, null).Invoke(null, new object[] { unchecked((uint)room.roomSeed) });
        TraceSourceIterator(room, chairs);
        for (var i = 0; i < nLong; i++)
        for (var j = 0; j < nShort; j++)
        {
            var before = (uint)state.GetValue(rng);
            var roll = (float)Invoke(rng, "Next");
            if (roll < .08f)
            {
                room.bays.Add(new Bay { longIndex = i, shortIndex = j, rngBefore = before, roll = roll, reason = "vacated" });
                continue;
            }
            for (var variant = 0; variant < 2; variant++)
            {
                var count = variant == 0 ? columns : 1;
                var span = count * width + .064f;
                var a = startLong + i * (podLong + aisle) + (podLong - span) * .5f;
                var b = startShort + j * (podShort + aisle);
                var rect = alongX ? new Rect(floor.xMin + a, floor.yMin + b, span, podShort)
                    : new Rect(floor.xMin + b, floor.yMin + a, podShort, span);
                var halo = (Rect)Call("Expand", rect, aisle * .5f);
                var bay = new Bay { longIndex = i, shortIndex = j, rngBefore = before, roll = roll, columns = count, footprint = rect };
                room.bays.Add(bay);
                if (!(bool)Invoke(occ, "Free", rect)) { bay.reason = "reserved or occupied footprint"; continue; }
                if (!(bool)Invoke(occ, "FreeOfProps", halo)) { bay.reason = "prop intersects halo"; continue; }
                if (!(bool)Call("LaneClear", runs, rect)) { bay.reason = "pod intersects existing chase lane"; continue; }
                if (!(bool)Call("TryCommit", occ, clear, rect, halo, false)) { bay.reason = "would disconnect clear strips"; continue; }
                bay.reason = "committed";
                runs.Add(rect);
                var group = build.Group(-1, "cubicle pod", new Vector3(rect.center.x, 0f, rect.center.y),
                    Quaternion.Euler(0f, alongX ? 0f : 90f, 0f));
                var tall = (bool)Invoke(rng, "Chance", .15f) && FrontRoomsKitLibrary.Has(FrontRoomsOfficeKit.PanelTall);
                Call("BuildRun", build, group, count, rows, width, depth, rng, chairs, false, tall);
                break;
            }
        }
    }

    [Serializable] sealed class Snapshot
    {
        public string sourceCommit, unityVersion;
        public int seed, built;
        public GridCoord coord;
        public bool settled;
        public List<Room> rooms;
    }

    [Serializable] sealed class Room
    {
        [NonSerialized] public Transform root;
        public int roomIndex, roomSeed;
        public uint rngAfterWallUnits;
        public string module;
        public float ceiling;
        public Rect floor;
        public Rect[] clear, obstacles;
        public List<Node> layout = new List<Node>();
        public List<Vector3> feedPositions;
        public List<Bay> bays = new List<Bay>();
        public List<SourceStep> sourceIterator = new List<SourceStep>();
    }

    [Serializable] sealed class SourceStep
    {
        public uint rngAfter;
        public Rect[] committed;
        public List<string> fields = new List<string>();
    }

    [Serializable] sealed class Node { public string name; public Vector3 position; public float yaw; public int children; }

    [Serializable] sealed class Bay
    {
        public int longIndex, shortIndex, columns;
        public uint rngBefore;
        public float roll;
        public Rect footprint;
        public string reason;
    }
}
