using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.SceneManagement;

[InitializeOnLoad]
public static class FrontRoomsUnrealSceneExporter
{
    const string ScenePath = "Assets/Scenes/FrontRooms3D.unity";
    const string SessionPrefix = "FrontRooms.UnrealSceneExport.";
    const string ActiveKey = SessionPrefix + "Active";
    const string PlayingKey = SessionPrefix + "Playing";
    const string ResultKey = SessionPrefix + "Result";
    const string SourceKey = SessionPrefix + "Source";
    const string OutputKey = SessionPrefix + "Output";
    const string DeadlineKey = SessionPrefix + "Deadline";
    const int Pending = -1;
    const float TimeoutSeconds = 600;
    static FrontRoomsMapWorld map;

    static FrontRoomsUnrealSceneExporter()
    {
        if (SessionState.GetBool(ActiveKey, false)) Attach();
    }

    // Use -batchmode with graphics enabled. The title autopilot renders before entering the map.
    // This method exits the editor after Play ends.
    public static void ExportInitialMapCommandLine()
    {
        if (!Application.isBatchMode) throw new InvalidOperationException("Use the batch-mode Unity editor.");
        if (EditorApplication.isPlayingOrWillChangePlaymode || SessionState.GetBool(ActiveKey, false))
            throw new InvalidOperationException("A play session or scene export is already active.");

        var source = Argument("-frontRoomsSceneSourceCommit");
        if (!Regex.IsMatch(source, "^[0-9a-f]{40}$"))
            throw new ArgumentException("Pass the full Git commit with -frontRoomsSceneSourceCommit.");
        if (!int.TryParse(Argument("-frontRoomsSceneSeed"), NumberStyles.Integer, CultureInfo.InvariantCulture,
                out var seed) || seed == 0)
            throw new ArgumentException("Pass a nonzero integer with -frontRoomsSceneSeed.");

        var output = Path.GetFullPath(Argument("-frontRoomsSceneOutput"));
        if (File.Exists(output)) throw new IOException("Choose a new scene snapshot path: " + output);
        EditorSceneManager.OpenScene(ScenePath, OpenSceneMode.Single);

        SessionState.SetBool(FrontRooms3DGame.AutopilotKey, true);
        SessionState.SetInt(FrontRooms3DGame.AutopilotSeedKey, seed);
        SessionState.SetString(SourceKey, source);
        SessionState.SetString(OutputKey, output);
        SessionState.SetFloat(DeadlineKey, (float)EditorApplication.timeSinceStartup + TimeoutSeconds);
        SessionState.SetInt(ResultKey, Pending);
        SessionState.SetBool(PlayingKey, false);
        SessionState.SetBool(ActiveKey, true);

        Attach();
        EditorApplication.EnterPlaymode();
    }

    static string Argument(string option)
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, option);
        if (index < 0 || index + 1 == args.Length || string.IsNullOrWhiteSpace(args[index + 1]))
            throw new ArgumentException("Missing command-line argument " + option);
        return args[index + 1];
    }

    static void Attach()
    {
        FrontRooms3DGame.MapRunStarted -= MapStarted;
        FrontRooms3DGame.MapRunStarted += MapStarted;
        EditorApplication.update -= Watch;
        EditorApplication.update += Watch;
    }

    static void MapStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter) => map = world;

    static void Watch()
    {
        var result = SessionState.GetInt(ResultKey, Pending);
        if (result != Pending)
        {
            if (!EditorApplication.isPlayingOrWillChangePlaymode) Exit(result);
            return;
        }

        if (EditorApplication.isPlaying) SessionState.SetBool(PlayingKey, true);
        try
        {
            if (EditorApplication.timeSinceStartup > SessionState.GetFloat(DeadlineKey, 0))
                throw new TimeoutException("The initial production map did not settle in time.");
            if (SessionState.GetBool(PlayingKey, false) && !EditorApplication.isPlayingOrWillChangePlaymode)
                throw new InvalidOperationException("Play mode ended before a scene snapshot was written.");
            if (map == null || !map.Settled) return;

            var seed = SessionState.GetInt(FrontRooms3DGame.AutopilotSeedKey, 0);
            if (map.Seed != seed || map.FailedChunkCount != 0 || map.BuiltChunkCount == 0)
                throw new InvalidOperationException("The production map has the wrong seed or failed to build chunks.");

            var source = SessionState.GetString(SourceKey, "");
            var path = SessionState.GetString(OutputKey, "");
            if (Array.IndexOf(Environment.GetCommandLineArgs(), "-frontRoomsWallFixturesOnly") >= 0)
            {
                var fixtures = FrontRoomsUnrealWallFixturesExporter.Capture(map, source);
                WriteSnapshot(path, fixtures);
                Debug.Log($"[FrontRoomsMigration] Wall fixture oracle: {path}; {fixtures.chunks.Count} chunks, " +
                    $"{fixtures.faceCount} faces, {fixtures.fixtureCount} fixtures ({fixtures.extraCount} extras), " +
                    $"{fixtures.visibleCount} visible, {fixtures.occluderCount} occluders, {fixtures.attachmentCount} EMT parts.");
                Finish(0);
                return;
            }

            var snapshot = new Capture(map, source).Snapshot;
            WriteSnapshot(path, snapshot);

            Debug.Log($"[FrontRoomsMigration] Scene snapshot: {path}; {snapshot.builtChunkCount} chunks, " +
                $"{snapshot.nodes.Count} nodes, {snapshot.meshes.Count} meshes, {snapshot.materials.Count} materials.");
            Finish(0);
        }
        catch (Exception exception)
        {
            Debug.LogException(exception);
            Finish(1);
        }
    }

    static void WriteSnapshot(string path, object snapshot)
    {
        var json = JsonUtility.ToJson(snapshot);
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        using (var file = new FileStream(path, FileMode.CreateNew, FileAccess.Write))
        using (var writer = new StreamWriter(file, new UTF8Encoding(false)))
            writer.Write(json + "\n");
    }

    static void Finish(int result)
    {
        SessionState.SetInt(ResultKey, result);
        if (EditorApplication.isPlaying) EditorApplication.ExitPlaymode();
        else if (!EditorApplication.isPlayingOrWillChangePlaymode) Exit(result);
    }

    static void Exit(int result)
    {
        EditorApplication.update -= Watch;
        FrontRooms3DGame.MapRunStarted -= MapStarted;
        SessionState.EraseBool(ActiveKey);
        SessionState.EraseBool(PlayingKey);
        SessionState.EraseInt(ResultKey);
        SessionState.EraseString(SourceKey);
        SessionState.EraseString(OutputKey);
        SessionState.EraseFloat(DeadlineKey);
        SessionState.EraseBool(FrontRooms3DGame.AutopilotKey);
        SessionState.EraseInt(FrontRooms3DGame.AutopilotSeedKey);
        EditorApplication.Exit(result);
    }

    sealed class Capture
    {
        readonly FrontRoomsMapWorld world;
        readonly Dictionary<Mesh, string> meshIds = new Dictionary<Mesh, string>();
        readonly Dictionary<Material, string> materialIds = new Dictionary<Material, string>();
        public readonly SceneSnapshot Snapshot;

        public Capture(FrontRoomsMapWorld world, string source)
        {
            this.world = world;
            Snapshot = new SceneSnapshot
            {
                sourceCommit = source,
                unityVersion = Application.unityVersion,
                seed = world.Seed,
                builtChunkCount = world.BuiltChunkCount,
                spawn = world.transform.InverseTransformPoint(world.SpawnWorldPosition)
            };
            ReadNode(world.transform, "map", "");
            if (Snapshot.meshes.Count == 0) throw new InvalidOperationException("The map contained no mesh placements.");
            Snapshot.meshes.Sort((left, right) => StringComparer.Ordinal.Compare(left.id, right.id));
            Snapshot.materials.Sort((left, right) => StringComparer.Ordinal.Compare(left.id, right.id));
        }

        void ReadNode(Transform transform, string id, string parentId)
        {
            var root = parentId.Length == 0;
            var node = new SceneNode
            {
                id = id,
                parentId = parentId,
                name = transform.name,
                active = transform.gameObject.activeSelf,
                layer = transform.gameObject.layer,
                position = root ? Vector3.zero : transform.localPosition,
                rotation = root ? Quaternion.identity : transform.localRotation,
                scale = root ? Vector3.one : transform.localScale
            };
            var filter = transform.GetComponent<MeshFilter>();
            var renderer = transform.GetComponent<Renderer>();
            var skinned = renderer as SkinnedMeshRenderer;
            var mesh = skinned != null ? skinned.sharedMesh : filter != null ? filter.sharedMesh : null;
            node.mesh = ReadMesh(mesh, id);
            if (renderer != null)
            {
                node.rendererType = renderer.GetType().Name;
                node.rendererEnabled = renderer.enabled;
                node.shadowCasting = renderer.shadowCastingMode.ToString();
                var slots = renderer.sharedMaterials;
                for (var i = 0; i < slots.Length; i++) node.materials.Add(ReadMaterial(slots[i], id, i));
            }

            var colliders = transform.GetComponents<Collider>();
            for (var i = 0; i < colliders.Length; i++) node.colliders.Add(ReadCollider(colliders[i], id, i));
            var light = transform.GetComponent<Light>();
            if (light != null)
            {
                node.light.Add(new SceneLight
                {
                    type = light.type.ToString(),
                    enabled = light.enabled,
                    color = light.color,
                    intensity = light.intensity,
                    range = light.range,
                    spotAngle = light.spotAngle,
                    innerSpotAngle = light.innerSpotAngle,
                    shadows = light.shadows.ToString()
                });
            }
            Snapshot.nodes.Add(node);

            var occurrences = new Dictionary<string, int>(StringComparer.Ordinal);
            foreach (Transform child in transform)
            {
                occurrences.TryGetValue(child.name, out var index);
                occurrences[child.name] = index + 1;
                ReadNode(child, id + "/" + Uri.EscapeDataString(child.name) + "[" + index + "]", id);
            }
        }

        string ReadMesh(Mesh mesh, string nodeId)
        {
            if (mesh == null) return "";
            if (meshIds.TryGetValue(mesh, out var id)) return id;

            var asset = new AssetIdentity(mesh);
            var entry = new SceneMesh
            {
                id = asset.HasProjectId ? asset.Id : "generated:" + nodeId + ":" + Uri.EscapeDataString(mesh.name),
                asset = asset,
                vertexCount = mesh.vertexCount,
                boundsCenter = mesh.bounds.center,
                boundsSize = mesh.bounds.size
            };
            // Project meshes are resolved from their original FBX/asset. Map architecture is created in memory.
            if (!asset.HasProjectId)
            {
                if (mesh.isReadable)
                {
                    entry.geometry = "embedded";
                    entry.vertices = mesh.vertices;
                    entry.normals = mesh.normals;
                    entry.uv0 = mesh.uv;
                    for (var index = 0; index < mesh.subMeshCount; index++)
                        entry.sections.Add(new MeshSection
                        {
                            topology = mesh.GetTopology(index).ToString(),
                            indices = mesh.GetIndices(index)
                        });
                }
                else entry.geometry = "unreadable";
            }
            Snapshot.meshes.Add(entry);
            meshIds.Add(mesh, entry.id);
            return entry.id;
        }

        string ReadMaterial(Material material, string nodeId, int slot)
        {
            if (material == null) return "";
            if (materialIds.TryGetValue(material, out var id)) return id;

            var asset = new AssetIdentity(material);
            var entry = new SceneMaterial
            {
                id = asset.HasProjectId ? asset.Id : "generated:" + nodeId + ":material:" + slot,
                asset = asset,
                shader = material.shader == null ? "" : material.shader.name,
                renderQueue = material.renderQueue
            };
            var colorProperty = material.HasProperty("_BaseColor") ? "_BaseColor" : "_Color";
            entry.hasBaseColor = material.HasProperty(colorProperty);
            if (entry.hasBaseColor) entry.baseColor = material.GetColor(colorProperty);
            foreach (var property in material.GetTexturePropertyNames())
            {
                var texture = material.GetTexture(property);
                if (texture == null) continue;
                entry.textures.Add(new TextureBinding
                {
                    property = property,
                    texture = new AssetIdentity(texture),
                    scale = material.GetTextureScale(property),
                    offset = material.GetTextureOffset(property)
                });
            }
            entry.textures.Sort((left, right) => StringComparer.Ordinal.Compare(left.property, right.property));
            Snapshot.materials.Add(entry);
            materialIds.Add(material, entry.id);
            return entry.id;
        }

        SceneCollider ReadCollider(Collider collider, string id, int index)
        {
            var entry = new SceneCollider
            {
                type = collider.GetType().Name,
                enabled = collider.enabled,
                trigger = collider.isTrigger,
                architecture = world.IsArchitecture(collider)
            };
            switch (collider)
            {
                case BoxCollider box:
                    entry.center = box.center;
                    entry.size = box.size;
                    break;
                case SphereCollider sphere:
                    entry.center = sphere.center;
                    entry.radius = sphere.radius;
                    break;
                case CapsuleCollider capsule:
                    entry.center = capsule.center;
                    entry.radius = capsule.radius;
                    entry.height = capsule.height;
                    entry.direction = capsule.direction;
                    break;
                case MeshCollider mesh:
                    entry.mesh = ReadMesh(mesh.sharedMesh, id + ":collider:" + index);
                    entry.convex = mesh.convex;
                    break;
            }
            return entry;
        }
    }

    [Serializable]
    sealed class SceneSnapshot
    {
        public string schema = "frontrooms.unreal.scene-snapshot";
        public int schemaVersion = 1;
        public string sourceScene = ScenePath;
        public string mapSpace = "unity-left-handed-y-up-metres";
        public string sourceCommit, unityVersion;
        public int seed, builtChunkCount;
        public Vector3 spawn;
        public List<SceneNode> nodes = new List<SceneNode>();
        public List<SceneMesh> meshes = new List<SceneMesh>();
        public List<SceneMaterial> materials = new List<SceneMaterial>();
    }

    [Serializable]
    sealed class SceneNode
    {
        public string id, parentId, name, mesh, rendererType, shadowCasting;
        public bool active, rendererEnabled;
        public int layer;
        public Vector3 position, scale;
        public Quaternion rotation;
        public List<string> materials = new List<string>();
        public List<SceneCollider> colliders = new List<SceneCollider>();
        public List<SceneLight> light = new List<SceneLight>(1);
    }

    [Serializable]
    sealed class AssetIdentity
    {
        public string path, guid = "", fileId = "", name;

        public AssetIdentity(UnityEngine.Object asset)
        {
            path = AssetDatabase.GetAssetPath(asset);
            name = asset.name;
            if (AssetDatabase.TryGetGUIDAndLocalFileIdentifier(asset, out string unityGuid, out long localId))
            {
                guid = unityGuid;
                fileId = localId.ToString(CultureInfo.InvariantCulture);
            }
        }

        public bool HasProjectId => guid.Length != 0 &&
            (path.StartsWith("Assets/", StringComparison.Ordinal) || path.StartsWith("Packages/", StringComparison.Ordinal));
        public string Id => "asset:" + guid + ":" + fileId;
    }

    [Serializable]
    sealed class SceneMesh
    {
        public string id, geometry = "asset";
        public AssetIdentity asset;
        public Vector3 boundsCenter, boundsSize;
        public int vertexCount;
        public Vector3[] vertices = Array.Empty<Vector3>();
        public Vector3[] normals = Array.Empty<Vector3>();
        public Vector2[] uv0 = Array.Empty<Vector2>();
        public List<MeshSection> sections = new List<MeshSection>();
    }

    [Serializable]
    sealed class MeshSection
    {
        public string topology;
        public int[] indices;
    }

    [Serializable]
    sealed class SceneMaterial
    {
        public string id, shader;
        public AssetIdentity asset;
        public int renderQueue;
        public bool hasBaseColor;
        public Color baseColor;
        public List<TextureBinding> textures = new List<TextureBinding>();
    }

    [Serializable]
    sealed class TextureBinding
    {
        public string property;
        public AssetIdentity texture;
        public Vector2 scale, offset;
    }

    [Serializable]
    sealed class SceneCollider
    {
        public string type, mesh;
        public bool enabled, trigger, architecture, convex;
        public Vector3 center, size;
        public float radius, height;
        public int direction;
    }

    [Serializable]
    sealed class SceneLight
    {
        public string type, shadows;
        public bool enabled;
        public Color color;
        public float intensity, range, spotAngle, innerSpotAngle;
    }
}
