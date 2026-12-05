using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using UnityEngine;
using Zone = FrontRoomsDoubleDoorKit.Zone;
using Finish = FrontRoomsDoubleDoorKit.PoolFinish;

public static partial class FrontRoomsUnrealTitleVignetteExporter
{
    public static void ExportDoors()
    {
        var args = Environment.GetCommandLineArgs();
        int option = Array.IndexOf(args, "-frontroomsTitleDoorsOut");
        if (option < 0 || option + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsTitleDoorsOut <directory>.");
        var output = Path.GetFullPath(args[option + 1]);
        Directory.CreateDirectory(output);
        var assets = new Assets(new Catalog());
        var doors = new DoorCatalog { meshes = assets.catalog.meshes, materials = assets.catalog.materials };
        var hardware = FrontRoomsSurfaces.Lit("Door / brushed steel", new Color(.64f, .63f, .60f), .55f);
        var walnut = RequireDoorMaterial("Door_FrameU");
        var materials = new FrontRoomsDoubleDoorKit.Materials
        {
            walnut = walnut, oak = RequireDoorMaterial("Prop_WoodOak"), brush = RequireDoorMaterial("Prop_PlasticBlack"),
            hardware = hardware, leaf = FrontRoomsSurfaces.DoorVeneer
        };
        bool today = FrontRoomsDoubleDoorKit.Today;
        bool pool = FrontRoomsDoubleDoorKit.PoolDoorsLive;
        bool lites = FrontRoomsDoubleDoorKit.Lites;
        var finish = FrontRoomsDoubleDoorKit.PoolDoorFinish;
        try
        {
            FrontRoomsDoubleDoorKit.Today = false;
            FrontRoomsDoubleDoorKit.PoolDoorsLive = true;
            FrontRoomsDoubleDoorKit.Lites = true;
            doors.doors.Add(ReadDoor(Zone.Level0, 0, Finish.Frp, false, materials, assets));
            doors.doors.Add(ReadDoor(Zone.Level0, 0, Finish.Frp, true, materials, assets));
            foreach (Zone zone in Enum.GetValues(typeof(Zone)))
            {
                if (zone == Zone.Level0) continue;
                if (!FrontRoomsDoubleDoorKit.ZoneBuilt(zone))
                    throw new InvalidOperationException("Cannot build authored title door " + zone);
                if (zone == Zone.Pool)
                {
                    foreach (Finish variant in Enum.GetValues(typeof(Finish)))
                        doors.doors.Add(ReadDoor(zone, 1, variant, false, materials, assets));
                }
                else
                {
                    doors.doors.Add(ReadDoor(zone, 1, Finish.Frp, false, materials, assets));
                }
                // Night Post mounts its crash guards on the family's side of the frame.
                if (zone == Zone.NightPost) doors.doors.Add(ReadDoor(zone, -1, Finish.Frp, false, materials, assets));
            }
        }
        finally
        {
            FrontRoomsDoubleDoorKit.Today = today;
            FrontRoomsDoubleDoorKit.PoolDoorsLive = pool;
            FrontRoomsDoubleDoorKit.Lites = lites;
            FrontRoomsDoubleDoorKit.PoolDoorFinish = finish;
            UnityEngine.Object.DestroyImmediate(hardware);
        }
        var path = Path.Combine(output, "title-doors.json");
        File.WriteAllText(path, JsonUtility.ToJson(doors) + "\n", new UTF8Encoding(false));
        Debug.Log($"[FrontRoomsMigration] Title doors: {doors.doors.Count} profiles, {doors.meshes.Count} meshes, {doors.materials.Count} materials at {path}.");
    }

    static Material RequireDoorMaterial(string key)
    {
        var result = FrontRoomsSurfaces.TryGet(key);
        if (!result) throw new InvalidOperationException("Missing source title door material " + key);
        return result;
    }

    static DoorProfile ReadDoor(Zone zone, int familySide, Finish finish, bool stationFace,
        FrontRoomsDoubleDoorKit.Materials materials, Assets assets)
    {
        var root = new GameObject("Title door " + zone + " " + familySide + " " + finish) { hideFlags = HideFlags.DontSave };
        try
        {
            var frame = new GameObject("double door frame").transform;
            frame.SetParent(root.transform, false);
            FrontRoomsDoubleDoorKit.PoolDoorFinish = finish;
            var pair = FrontRoomsDoubleDoorKit.BuildPair(root.transform, frame, materials, FrontRoomsDoubleDoorKit.Faces.Both, true);
            FrontRoomsDoubleDoorKit.Dress(pair, zone, familySide);
            if (stationFace) FrontRoomsDoubleDoorKit.SetStationFace(pair, true);
            if (pair.Zone != zone || pair.StationFace != stationFace)
                throw new InvalidOperationException("Source fell back while dressing title door " + zone + " " + finish);

            var profile = new DoorProfile
            {
                zone = (int)zone, familySide = familySide, finish = (int)finish, stationFace = stationFace
            };
            foreach (int hand in new[] {-1, 1})
                FrontRoomsDoubleDoorKit.PlaceLeaf(frame, pair.Pivot(hand), pair.Carrier(hand), pair.HingeBody(hand), hand, 1);

            var indices = new Dictionary<Transform, int>();
            ReadNode(root.transform, -1, profile.nodes, indices, assets);
            foreach (var group in root.GetComponentsInChildren<LODGroup>(true))
            {
                var lod = new LodGroup { node = Index(group, indices), size = group.size, reference = group.localReferencePoint };
                foreach (var level in group.GetLODs())
                {
                    var renderers = new List<int>();
                    foreach (var renderer in level.renderers)
                    {
                        int index = Index(renderer, indices);
                        if (index >= 0) renderers.Add(index);
                    }
                    lod.levels.Add(new LodLevel { height = level.screenRelativeTransitionHeight, fade = level.fadeTransitionWidth, renderers = renderers });
                }
                profile.lods.Add(lod);
            }
            foreach (int hand in new[] {-1, 1})
            {
                var pivot = pair.Pivot(hand);
                var carrier = pair.Carrier(hand);
                var hingeBody = pair.HingeBody(hand);
                var leaf = new DoorLeaf
                {
                    pivot = indices[pivot], carrier = indices[carrier], hingeBody = indices[hingeBody], slab = indices[pair.Slab(hand).transform]
                };
                var lite = carrier.GetComponentInChildren<FrontRoomsDoorLite>(true);
                if (!lite) throw new InvalidOperationException("Expected the authored glass for " + zone);
                leaf.glass = indices[lite.transform];
                leaf.rect = lite.Rect;
                leaf.glazing = (int)lite.LiteGlazing;
                leaf.shape = (int)lite.LiteShape;
                leaf.dark = assets.Material(FrontRoomsDoorLite.DarkSharedOf(lite.LiteGlazing));
                leaf.live = assets.Material(FrontRoomsDoorLite.LiveSharedOf(lite.LiteGlazing));
                FrontRoomsDoubleDoorKit.PlaceLeaf(frame, pivot, carrier, hingeBody, hand, -1);
                leaf.negative = new[] { DoorPose.Read(pivot, indices), DoorPose.Read(carrier, indices), DoorPose.Read(hingeBody, indices) };
                profile.leaves.Add(leaf);
            }
            return profile;
        }
        finally { UnityEngine.Object.DestroyImmediate(root); }
    }

    [Serializable] sealed class DoorCatalog
    {
        public string schema = "frontrooms.unreal.title-doors";
        public int version = 1;
        public float liteFadeSeconds = FrontRoomsDoorLite.FadeSeconds;
        public List<MeshData> meshes;
        public List<MaterialData> materials;
        public List<DoorProfile> doors = new List<DoorProfile>();
    }

    [Serializable] sealed class DoorProfile
    {
        public int zone, familySide, finish;
        public bool stationFace;
        public List<Node> nodes = new List<Node>();
        public List<LodGroup> lods = new List<LodGroup>();
        public List<DoorLeaf> leaves = new List<DoorLeaf>();
    }

    [Serializable] sealed class DoorLeaf
    {
        public int pivot, carrier, hingeBody, slab, glass, glazing, shape, dark, live;
        public Vector4 rect;
        public DoorPose[] negative;
    }

    [Serializable] struct DoorPose
    {
        public int node, parent;
        public Vector3 position, scale;
        public Quaternion rotation;
        public static DoorPose Read(Transform node, Dictionary<Transform, int> indices)
        {
            return new DoorPose
            {
                node = indices[node], parent = indices[node.parent], position = node.localPosition,
                rotation = node.localRotation, scale = node.localScale
            };
        }
    }
}
