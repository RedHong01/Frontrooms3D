using System;
using System.Collections.Generic;
using System.IO;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>Exports the authored station template and local kit bindings for Unreal's native station planner.</summary>
public static class FrontRoomsUnrealStationExporter
{
    const string ProfilePath = "Assets/Levels/FrontRoomsLevel0.asset";

    // What the game itself puts into the first room and into the hall behind its glass: the terminal, the guard's phone, the far desk's phone.
    static readonly string[] DeskKits = { "Kit_CRTMonitor", "Kit_Phone_Handset", "Kit_DeskPhone_Corded" };

    public static void ExportCommandLine()
    {
        var args = Environment.GetCommandLineArgs();
        var commitArg = Array.IndexOf(args, "-frontRoomsExportSourceCommit");
        if (commitArg < 0 || commitArg + 1 >= args.Length || args[commitArg + 1].Length != 40 ||
            !Array.TrueForAll(args[commitArg + 1].ToCharArray(), Uri.IsHexDigit))
            throw new ArgumentException("Pass the full Unity source SHA with -frontRoomsExportSourceCommit.");

        var profile = AssetDatabase.LoadAssetAtPath<FrontRoomsLevelProfile>(ProfilePath);
        var module = profile != null ? profile.StationData() : null;
        if (module == null) throw new InvalidOperationException("Missing the authored station module in " + ProfilePath);
        module.Normalize();
        var template = StartGroupTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out var failure);
        if (template == null) throw new InvalidOperationException("Invalid authored station template: " + failure);

        var root = Path.GetFullPath(Path.Combine(Application.dataPath, ".."));
        var sourcePath = AssetDatabase.GetAssetPath(profile.stationModule);
        var asset = new ModuleEntry
        {
            id = AssetDatabase.AssetPathToGUID(sourcePath),
            name = profile.stationModule.name,
            sourcePath = sourcePath,
            data = module,
            turns = new[] { new ModuleTurn { data = module } },
        };
        var placardInfo = FrontRoomsKitLibrary.GetInfo(FrontRoomsPlacard.KitName);
        if (placardInfo == null || !placardInfo.TryAnchor("face", out var face))
            throw new InvalidOperationException("The authored evacuation placard lacks its face anchor.");
        var art = new StationArt
        {
            ceiling = ModuleUnits.StandardCeiling,
            riserWidth = FrontRoomsStationSet.RiserWidth,
            riserDepth = FrontRoomsStationSet.RiserDepth,
            ceilingSlab = ModuleUnits.CeilingSlab,
            facadeFace = FrontRoomsStationSet.FacadeFace,
            linerProud = FrontRoomsStationSet.LinerProud,
            streamDoorWidth = FrontRoomsStationSet.StreamDoorWidth,
            streamHeaderBottom = FrontRoomsStationSet.StreamHeaderBottom,
            entranceLeafWidth = FrontRoomsStationSet.EntranceLeafWidth,
            entranceLeafHeight = FrontRoomsStationSet.EntranceLeafHeight,
            entranceLeafDepth = FrontRoomsStationSet.EntranceLeafDepth,
            trimFace = ModuleUnits.TrimFace,
            trimProud = ModuleUnits.TrimProud,
            wallHalf = ModuleUnits.WallHalf,
            axisHalfWidth = FrontRoomsStationSet.AxisHalfWidth,
            axisMaxHeight = FrontRoomsStationSet.AxisMaxHeight,
            entryClearDepth = ModuleUnits.EntryClearDepth,
            doorClearDepth = ModuleUnits.DoorClearDepth,
            relayHeight = ModuleUnits.RelayHeight,
            receptionDoors = profile.receptionDoors,
            receptionReadGate = profile.receptionReadGate,
            receptionReadMode = (int)profile.receptionRead,
            receptionReadRepeat = (int)profile.receptionReadRepeat,
            floorSurface = FrontRoomsMapWorld.StationFloorSurface,
            wallSurface = FrontRoomsMapWorld.StationWallSurface,
            ceilingSurface = (FrontRoomsSurfaces.TryGet(FrontRoomsMapWorld.StationCeilingSurface)
                ?? FrontRoomsSurfaces.Room(RoomRule.Lobby, FrontRoomsSurfaces.Slot.Ceiling)).name,
            entranceLeafSurface = FrontRoomsSurfaces.DoorVeneer != null ? FrontRoomsSurfaces.DoorVeneer.name : "Door_Veneer",
            entranceTrimSurface = FrontRoomsSurfaces.CoveBase != null ? FrontRoomsSurfaces.CoveBase.name : "Cove_Base",
            placardKit = FrontRoomsPlacard.KitName,
            placardLensKit = FrontRoomsPlacard.LensKitName,
            placardMountProud = FrontRoomsPlacard.StationProud,
            placardFace = face,
            placardBoundsMin = placardInfo.Min,
            placardBoundsMax = placardInfo.Max,
            doorKeyPosition = FrontRoomsMapWorld.DoorKeySpotLocal,
            doorKeyYaw = FrontRoomsMapWorld.DoorKeySpotYaw,
            doorKeyParts = CaptureKey(FrontRoomsKeyIdentity.Stub(FrontRoomsMapWorld.DoorKeyZone),
                FrontRoomsInteractableKit.KeyPlacement.Surface, out var keyBounds),
        };
        art.doorKeyBoundsCenter = keyBounds.center;
        art.doorKeyBoundsSize = keyBounds.size;

        var catalog = new Catalog
        {
            sourceCommit = args[commitArg + 1].ToLowerInvariant(),
            unityVersion = Application.unityVersion,
            profilePath = ProfilePath,
            profileGuid = AssetDatabase.AssetPathToGUID(ProfilePath),
            cellSizeMetres = MapGrid.CellSize,
            generation = profile.Generation(0),
            modules = new[] { asset },
            template = template,
            stationArt = art,
        };
        var kits = new SortedSet<string>(StringComparer.Ordinal) { art.placardKit, art.placardLensKit };
        foreach (var prop in module.props) if (!string.IsNullOrEmpty(prop.kit)) kits.Add(prop.kit);
        foreach (var part in art.doorKeyParts) kits.Add(part.kit);
        kits.UnionWith(DeskKits);
        foreach (var kit in kits) catalog.propKits.Add(BindKit<KitBinding>(root, kit));

        var outputArg = Array.IndexOf(args, "-frontRoomsStationOutput");
        if (outputArg >= 0 && (outputArg + 1 >= args.Length || args[outputArg + 1].StartsWith("-", StringComparison.Ordinal)))
            throw new ArgumentException("Pass an output directory after -frontRoomsStationOutput.");
        var folder = outputArg >= 0 ? Path.GetFullPath(Path.Combine(root, args[outputArg + 1]))
            : Path.Combine(root, "Migration", "exports", "unity_chunks", "station");
        Directory.CreateDirectory(folder);
        var output = Path.Combine(folder, "station-art.json");
        File.WriteAllText(output, JsonUtility.ToJson(catalog, true) + "\n");
        Debug.Log($"[FrontRoomsMigration] Authored station at {output}: {module.props.Length} props, {catalog.propKits.Count} kit bindings.");
        ExportLowerStations(root, folder, profile, catalog);
    }

    static void ExportLowerStations(string root, string folder, FrontRoomsLevelProfile profile, Catalog upper)
    {
        var modules = new List<ModuleEntry>();
        foreach (var asset in new[] { profile.stationWaiting, profile.stationDesk })
        {
            if (asset == null || asset.data == null) continue;
            var module = asset.data.Clone();
            module.Normalize();
            if (FloorStationTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out var failure) == null)
                throw new InvalidOperationException("Invalid authored floor station " + asset.name + ": " + failure);
            var sourcePath = AssetDatabase.GetAssetPath(asset);
            modules.Add(new ModuleEntry
            {
                moduleIndex = modules.Count,
                id = AssetDatabase.AssetPathToGUID(sourcePath),
                name = asset.name,
                sourcePath = sourcePath,
                data = module,
                turns = new[] { new ModuleTurn { data = module } },
            });
        }
        if (modules.Count == 0) return;

        var art = new LowerStationArt
        {
            ceiling = upper.stationArt.ceiling,
            ceilingSlab = upper.stationArt.ceilingSlab,
            trimFace = upper.stationArt.trimFace,
            trimProud = upper.stationArt.trimProud,
            wallHalf = upper.stationArt.wallHalf,
            entryClearDepth = upper.stationArt.entryClearDepth,
            doorClearDepth = upper.stationArt.doorClearDepth,
            relayHeight = upper.stationArt.relayHeight,
            floorSurface = upper.stationArt.floorSurface,
            wallSurface = upper.stationArt.wallSurface,
            ceilingSurface = upper.stationArt.ceilingSurface,
            placardKit = upper.stationArt.placardKit,
            placardLensKit = upper.stationArt.placardLensKit,
            placardMountProud = upper.stationArt.placardMountProud,
            placardFace = upper.stationArt.placardFace,
            placardBoundsMin = upper.stationArt.placardBoundsMin,
            placardBoundsMax = upper.stationArt.placardBoundsMax,
            floorBands = profile.floorBands,
            floorBandStation = profile.floorBandStation,
            floorBandStrength = (int)profile.floorBandStrength,
            doorKeyParts = CaptureKey(FrontRoomsKeyIdentity.DeskFob(2),
                FrontRoomsInteractableKit.KeyPlacement.HostHung, out var keyBounds),
            doorKeyBoundsCenter = keyBounds.center,
            doorKeyBoundsSize = keyBounds.size,
        };
        var catalog = new LowerStationCatalog
        {
            sourceCommit = upper.sourceCommit,
            unityVersion = upper.unityVersion,
            profilePath = upper.profilePath,
            profileGuid = upper.profileGuid,
            cellSizeMetres = upper.cellSizeMetres,
            generation = upper.generation,
            modules = modules.ToArray(),
            stationArt = art,
        };
        var kits = new SortedSet<string>(StringComparer.Ordinal) { art.placardKit, art.placardLensKit };
        foreach (var entry in modules)
        {
            foreach (var prop in entry.data.props)
                if (!string.IsNullOrEmpty(prop.kit)) kits.Add(prop.kit);
            foreach (var marker in entry.data.markers)
                if (!string.IsNullOrEmpty(marker.host)) kits.Add(marker.host);
        }
        foreach (var part in art.doorKeyParts) kits.Add(part.kit);
        foreach (var kit in kits) catalog.propKits.Add(BindKit<LowerKitBinding>(root, kit));

        var output = Path.Combine(folder, "lower-station-art.json");
        File.WriteAllText(output, JsonUtility.ToJson(catalog, true) + "\n");
        Debug.Log($"[FrontRoomsMigration] Authored lower stations at {output}: {modules.Count} modules, {catalog.propKits.Count} kit bindings.");
    }

    static T BindKit<T>(string root, string kit) where T : KitBinding, new()
    {
        var model = FrontRoomsKitLibrary.Model(kit);
        var footprint = FrontRoomsMapWorld.KitFootprint(kit);
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        if (model == null || footprint == null) throw new InvalidOperationException("Missing Unity station kit " + kit);
        var modelPath = AssetDatabase.GetAssetPath(model);
        var binding = new T
        {
            kit = kit,
            sourcePath = modelPath,
            sourceGuid = AssetDatabase.AssetPathToGUID(modelPath),
            unrealMesh = MeshPackage(root, kit),
            centreX = (footprint[0] + footprint[2]) * .5f,
            centreZ = (footprint[1] + footprint[3]) * .5f,
            width = footprint[2] - footprint[0],
            depth = footprint[3] - footprint[1],
            height = footprint[4],
            colliders = info?.colliders ?? Array.Empty<FrontRoomsKitLibrary.BoxDef>(),
        };
        if (binding is LowerKitBinding lower)
        {
            lower.anchors = info?.anchors ?? Array.Empty<FrontRoomsKitLibrary.Anchor>();
            lower.boundsMin = info?.Min ?? Vector3.zero;
            lower.boundsMax = info?.Max ?? Vector3.zero;
        }
        return binding;
    }

    static string MeshPackage(string root, string kit)
    {
        var packageFolder = "/Game/FrontRooms/UnityImported/Props/" + kit;
        var folder = Path.Combine(root, "Migration", "Unreal", "Content", packageFolder.Substring("/Game/".Length));
        foreach (var asset in new[] { kit + "_" + kit + "_LOD0", kit + "_LOD0", kit })
            if (File.Exists(Path.Combine(folder, asset + ".uasset")))
                return packageFolder + "/" + asset + "." + asset;
        // Variant FBX files can retain the base mesh node's name. The kit
        // directory and imported package prefix still identify the variant.
        if (Directory.Exists(folder))
        {
            var candidates = Directory.GetFiles(folder, kit + "_*_LOD0.uasset");
            if (candidates.Length == 1)
            {
                var asset = Path.GetFileNameWithoutExtension(candidates[0]);
                return packageFolder + "/" + asset + "." + asset;
            }
            if (candidates.Length > 1)
                throw new InvalidOperationException("More than one imported Unreal LOD0 package matches station kit " + kit);
        }
        throw new InvalidOperationException("The station kit needs its imported Unreal LOD0 package: " + kit);
    }

    static List<KeyPart> CaptureKey(FrontRoomsKeyIdentity identity, FrontRoomsInteractableKit.KeyPlacement pose, out Bounds bounds)
    {
        var wasEnabled = FrontRoomsInteractableKit.DressInEditMode;
        var root = new GameObject("Station key export") { hideFlags = HideFlags.HideAndDontSave };
        try
        {
            FrontRoomsInteractableKit.DressInEditMode = true;
            var assembly = FrontRoomsInteractableKit.DressKey(root.transform, identity, pose, false);
            if (assembly == null) throw new InvalidOperationException("The authored reception key assembly is unavailable.");
            bounds = assembly.LocalBounds;
            return new List<KeyPart>
            {
                Part(FrontRoomsKitLibrary.Has(identity.KeyKit) ? identity.KeyKit : FrontRoomsInteractableKit.KeyKit, assembly.KeyPart),
                Part(FrontRoomsInteractableKit.KeyRingKit, assembly.RingPart),
                Part(identity.TagKit, assembly.TagPart),
            };
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(root);
            FrontRoomsInteractableKit.DressInEditMode = wasEnabled;
        }
    }

    static KeyPart Part(string kit, Transform part) => new KeyPart
    {
        kit = kit,
        position = part.localPosition,
        rotation = part.localRotation,
        scale = part.localScale,
    };

    [Serializable]
    sealed class Catalog
    {
        public string schema = "frontrooms.unreal.room-module-catalog";
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion, profilePath, profileGuid;
        public float cellSizeMetres;
        public MapSettings generation;
        public ModuleEntry[] modules;
        public StartGroupTemplate template;
        public StationArt stationArt;
        public List<KitBinding> propKits = new List<KitBinding>();
    }

    [Serializable]
    sealed class ModuleEntry
    {
        public int moduleIndex;
        public string id, name, sourcePath;
        public RoomModuleData data;
        public ModuleTurn[] turns;
    }

    [Serializable]
    sealed class ModuleTurn
    {
        public int quarterTurns;
        public RoomModuleData data;
    }

    [Serializable]
    class KitBinding
    {
        public string kit, sourcePath, sourceGuid, unrealMesh;
        public float centreX, centreZ, width, depth, height;
        public FrontRoomsKitLibrary.BoxDef[] colliders;
    }

    [Serializable]
    class StationArt
    {
        public float ceiling, riserWidth, riserDepth, ceilingSlab, facadeFace, linerProud;
        public float streamDoorWidth, streamHeaderBottom, entranceLeafWidth, entranceLeafHeight, entranceLeafDepth;
        public float trimFace, trimProud, wallHalf, axisHalfWidth, axisMaxHeight, entryClearDepth, doorClearDepth, relayHeight;
        public bool receptionDoors, receptionReadGate;
        public int receptionReadMode, receptionReadRepeat;
        public string floorSurface, wallSurface, ceilingSurface, entranceLeafSurface, entranceTrimSurface;
        public string placardKit, placardLensKit;
        public float placardMountProud;
        public Vector3 placardFace, placardBoundsMin, placardBoundsMax, doorKeyPosition, doorKeyBoundsCenter, doorKeyBoundsSize;
        public float doorKeyYaw;
        public List<KeyPart> doorKeyParts;
    }

    [Serializable]
    sealed class LowerStationCatalog
    {
        public string schema = "frontrooms.unreal.room-module-catalog";
        public int schemaVersion = 1;
        public string sourceCommit, unityVersion, profilePath, profileGuid;
        public float cellSizeMetres;
        public MapSettings generation;
        public ModuleEntry[] modules;
        public LowerStationArt stationArt;
        public List<LowerKitBinding> propKits = new List<LowerKitBinding>();
    }

    [Serializable]
    sealed class LowerKitBinding : KitBinding
    {
        public FrontRoomsKitLibrary.Anchor[] anchors;
        public Vector3 boundsMin, boundsMax;
    }

    [Serializable]
    sealed class LowerStationArt : StationArt
    {
        public bool floorBands, floorBandStation;
        public int floorBandStrength;
    }

    [Serializable]
    sealed class KeyPart
    {
        public string kit;
        public Vector3 position, scale;
        public Quaternion rotation;
    }
}
