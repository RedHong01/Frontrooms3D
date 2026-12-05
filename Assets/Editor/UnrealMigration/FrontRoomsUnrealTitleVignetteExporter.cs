using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using UnityEditor;
using UnityEngine;
using Family = FrontRoomsRoomStream.TitleFamily;

public static partial class FrontRoomsUnrealTitleVignetteExporter
{
    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        int option = Array.IndexOf(args, "-frontroomsTitleVignetteOut");
        if (option < 0 || option + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsTitleVignetteOut <directory>.");
        var output = Path.GetFullPath(args[option + 1]);
        Directory.CreateDirectory(output);
        var catalog = new Catalog();
        var bank = new GameObject("Unreal authored title vignette bank") { hideFlags = HideFlags.DontSave };
        try
        {
            var assets = new Assets(catalog);
            foreach (Family family in Enum.GetValues(typeof(Family)))
            {
                if (family == Family.Level0 || !FrontRoomsTitleVignettes.Available(family)) continue;
                var vignette = FrontRoomsTitleVignettes.Build(family, bank.transform, 7919 * (int)family + 104729);
                if (vignette == null) throw new InvalidOperationException("Unity reported a title family it could not build: " + family);
                ReadFamily(vignette, assets);
            }
        }
        finally { UnityEngine.Object.DestroyImmediate(bank); }
        var path = Path.Combine(output, "title-vignettes.json");
        File.WriteAllText(path, JsonUtility.ToJson(catalog) + "\n", new UTF8Encoding(false));
        Debug.Log($"[FrontRoomsMigration] Title vignette templates: {catalog.families.Count} families, {catalog.meshes.Count} unique meshes, {catalog.materials.Count} unique materials, {path}");
    }

    static void ReadFamily(FrontRoomsTitleVignette v, Assets assets)
    {
        var data = new FamilyData
        {
            family = (int)v.family,
            name = v.family.ToString(),
            wall = assets.Material(v.wall),
            floor = assets.Material(v.floor),
            ceiling = assets.Material(v.ceiling),
            hideShellFloor = v.hideShellFloor,
            hideBaseboards = v.hideBaseboards,
            ownLamps = v.ownLamps,
            keepSlotFixtures = v.keepSlotFixtures,
            shadowCount = v.shadowCount,
            lampColor = v.lampColor,
            lensColor = v.lensColor,
            lensPeak = v.lensPeak,
            slotIntensity = v.slotIntensity,
            slotRange = v.slotRange,
            deadChance = v.deadChance,
            unstableChance = v.unstableChance,
            chase = v.chase,
            secondDrive = (int)v.secondDrive,
            secondColor = v.secondColor,
            reflectionZone = v.reflectionZone,
            causticRadius = v.causticRadius,
            keepOut = v.keepOut
        };
        var indices = new Dictionary<Transform, int>();
        ReadNode(v.root.transform, -1, data.nodes, indices, assets);
        foreach (var group in v.root.GetComponentsInChildren<LODGroup>(true))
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
            data.lods.Add(lod);
        }
        for (int i = 0; i < v.lights.Length; ++i)
        {
            Light light = v.lights[i];
            Light follower = i < v.follow.Length ? v.follow[i] : null;
            data.lamps.Add(new LampChannel
            {
                light = Index(light, indices),
                baseIntensity = i < v.baseIntensity.Length ? v.baseIntensity[i] : 0f,
                lens = At(v.lens, i, indices),
                second = At(v.second, i, indices),
                halo = At(v.halo, i, indices),
                follower = Index(follower, indices),
                followerBase = i < v.followBase.Length ? v.followBase[i] : 0f,
                color = v.lensColors != null && i < v.lensColors.Length ? v.lensColors[i] : v.lensColor,
                peak = v.lensPeaks != null && i < v.lensPeaks.Length ? v.lensPeaks[i] : v.lensPeak
            });
        }
        foreach (var niche in v.niches)
        {
            int index = Index(niche, indices);
            if (index >= 0) data.niches.Add(index);
        }
        assets.catalog.families.Add(data);
    }

    static int Index(Component component, Dictionary<Transform, int> nodes) =>
        component != null && nodes.TryGetValue(component.transform, out var index) ? index : -1;

    static int At(Renderer[] group, int slot, Dictionary<Transform, int> nodes) =>
        group != null && slot < group.Length ? Index(group[slot], nodes) : -1;

    static void ReadNode(Transform transform, int parent, List<Node> output, Dictionary<Transform, int> indices, Assets assets)
    {
        var node = new Node
        {
            parent = parent,
            name = transform.name,
            active = parent < 0 || transform.gameObject.activeSelf,
            position = parent < 0 ? Vector3.zero : transform.localPosition,
            rotation = parent < 0 ? Quaternion.identity : transform.localRotation,
            scale = parent < 0 ? Vector3.one : transform.localScale
        };
        var filter = transform.GetComponent<MeshFilter>();
        var renderer = transform.GetComponent<MeshRenderer>();
        if (filter != null && renderer != null)
        {
            node.mesh = assets.Mesh(filter.sharedMesh);
            node.render = renderer.enabled;
            node.shadows = renderer.shadowCastingMode.ToString();
            node.receiveShadows = renderer.receiveShadows;
            foreach (var material in renderer.sharedMaterials) node.materials.Add(assets.Material(material));
        }
        foreach (var collider in transform.GetComponents<Collider>())
        {
            if (collider is BoxCollider box)
                node.colliders.Add(new Shape { type = "box", enabled = box.enabled, trigger = box.isTrigger, center = box.center, size = box.size });
            else if (collider is MeshCollider mesh)
                node.colliders.Add(new Shape { type = "mesh", enabled = mesh.enabled, trigger = mesh.isTrigger, mesh = assets.Mesh(mesh.sharedMesh) });
            else if (collider is CapsuleCollider capsule)
                node.colliders.Add(new Shape { type = "capsule", enabled = capsule.enabled, trigger = capsule.isTrigger, center = capsule.center, radius = capsule.radius, height = capsule.height, axis = capsule.direction });
            else if (collider is SphereCollider sphere)
                node.colliders.Add(new Shape { type = "sphere", enabled = sphere.enabled, trigger = sphere.isTrigger, center = sphere.center, radius = sphere.radius });
            else
                throw new InvalidOperationException("Unsupported title vignette collider: " + collider.GetType().Name);
        }
        if (transform.TryGetComponent<Light>(out var light))
        {
            node.hasLight = true;
            node.light = new LightData
            {
                type = light.type.ToString(),
                shadows = light.shadows.ToString(),
                enabled = light.enabled,
                color = light.color,
                intensity = light.intensity,
                range = light.range,
                innerSpotAngle = light.innerSpotAngle,
                spotAngle = light.spotAngle,
                shadowStrength = light.shadowStrength,
                bounceIntensity = light.bounceIntensity,
                renderMode = light.renderMode.ToString()
            };
        }
        int index = output.Count;
        output.Add(node);
        indices.Add(transform, index);
        for (int i = 0; i < transform.childCount; ++i)
            ReadNode(transform.GetChild(i), index, output, indices, assets);
    }

    sealed class Assets
    {
        public readonly Catalog catalog;
        readonly Dictionary<Mesh, int> meshes = new Dictionary<Mesh, int>();
        readonly Dictionary<Material, int> materials = new Dictionary<Material, int>();
        public Assets(Catalog catalog) { this.catalog = catalog; }

        public int Mesh(Mesh mesh)
        {
            if (!mesh) return -1;
            if (meshes.TryGetValue(mesh, out int index)) return index;
            index = meshes.Count;
            meshes.Add(mesh, index);
            var data = new MeshData { id = index, asset = new AssetIdentity(mesh), vertexCount = mesh.vertexCount };
            if (!data.asset.Project)
            {
                if (!mesh.isReadable) throw new InvalidOperationException("Unreadable authored title mesh: " + mesh.name);
                data.vertices = mesh.vertices;
                data.normals = mesh.normals;
                data.uv0 = mesh.uv;
                data.uv1 = mesh.uv2;
                data.colors = mesh.colors;
                for (int i = 0; i < mesh.subMeshCount; ++i)
                    data.sections.Add(new Section { topology = mesh.GetTopology(i).ToString(), indices = mesh.GetIndices(i) });
            }
            catalog.meshes.Add(data);
            return index;
        }

        public int Material(Material material)
        {
            if (!material) return -1;
            if (materials.TryGetValue(material, out int index)) return index;
            index = materials.Count;
            materials.Add(material, index);
            var data = new MaterialData
            {
                id = index, asset = new AssetIdentity(material), shader = material.shader ? material.shader.name : "",
                renderQueue = material.renderQueue
            };
            if (material.shader != null)
                for (int i = 0; i < material.shader.GetPropertyCount(); ++i)
                {
                    var property = material.shader.GetPropertyName(i);
                    switch (material.shader.GetPropertyType(i))
                    {
                    case UnityEngine.Rendering.ShaderPropertyType.Color:
                        data.vectors.Add(new VectorProperty { name = property, value = material.GetColor(property) });
                        break;
                    case UnityEngine.Rendering.ShaderPropertyType.Vector:
                        data.vectors.Add(new VectorProperty { name = property, value = material.GetVector(property) });
                        break;
                    case UnityEngine.Rendering.ShaderPropertyType.Float:
                    case UnityEngine.Rendering.ShaderPropertyType.Range:
                        data.scalars.Add(new ScalarProperty { name = property, value = material.GetFloat(property) });
                        break;
                    case UnityEngine.Rendering.ShaderPropertyType.Texture:
                        var texture = material.GetTexture(property);
                        if (texture) data.textures.Add(new TextureProperty
                        {
                            name = property, asset = new AssetIdentity(texture),
                            scale = material.GetTextureScale(property), offset = material.GetTextureOffset(property)
                        });
                        break;
                    }
                }
            catalog.materials.Add(data);
            return index;
        }
    }

    [Serializable] sealed class Catalog
    {
        public string schema = "frontrooms.unreal.title-vignettes";
        public int version = 1;
        public List<FamilyData> families = new List<FamilyData>();
        public List<MeshData> meshes = new List<MeshData>();
        public List<MaterialData> materials = new List<MaterialData>();
    }
    [Serializable] sealed class FamilyData
    {
        public int family, wall, floor, ceiling, shadowCount, secondDrive;
        public string name, reflectionZone;
        public bool hideShellFloor, hideBaseboards, ownLamps, keepSlotFixtures, chase;
        public Color lampColor, lensColor, secondColor;
        public float lensPeak, slotIntensity, slotRange, deadChance, unstableChance, causticRadius;
        public Rect[] keepOut;
        public List<Node> nodes = new List<Node>();
        public List<LampChannel> lamps = new List<LampChannel>();
        public List<int> niches = new List<int>();
        public List<LodGroup> lods = new List<LodGroup>();
    }
    [Serializable] sealed class LodGroup
    {
        public int node;
        public float size;
        public Vector3 reference;
        public List<LodLevel> levels = new List<LodLevel>();
    }
    [Serializable] struct LodLevel
    {
        public float height, fade;
        public List<int> renderers;
    }
    [Serializable] sealed class Node
    {
        public int parent, mesh = -1;
        public bool active, render, hasLight, receiveShadows;
        public string name, shadows;
        public Vector3 position, scale;
        public Quaternion rotation;
        public LightData light;
        public List<int> materials = new List<int>();
        public List<Shape> colliders = new List<Shape>();
    }
    [Serializable] struct Shape
    {
        public string type;
        public bool enabled, trigger;
        public Vector3 center, size;
        public float radius, height;
        public int axis, mesh;
    }
    [Serializable] struct LightData
    {
        public string type, shadows, renderMode;
        public bool enabled;
        public Color color;
        public float intensity, range, innerSpotAngle, spotAngle, shadowStrength, bounceIntensity;
    }
    [Serializable] struct LampChannel
    {
        public int light, lens, second, halo, follower;
        public float baseIntensity, followerBase, peak;
        public Color color;
    }
    [Serializable] sealed class AssetIdentity
    {
        public string name, path, guid = "", fileId = "";
        public bool Project => guid.Length != 0 &&
            (path.StartsWith("Assets/", StringComparison.Ordinal) || path.StartsWith("Packages/", StringComparison.Ordinal));
        public AssetIdentity(UnityEngine.Object asset)
        {
            name = asset.name;
            path = AssetDatabase.GetAssetPath(asset);
            if (AssetDatabase.TryGetGUIDAndLocalFileIdentifier(asset, out string assetGuid, out long local))
            {
                guid = assetGuid;
                fileId = local.ToString(CultureInfo.InvariantCulture);
            }
        }
    }
    [Serializable] sealed class MeshData
    {
        public int id, vertexCount;
        public AssetIdentity asset;
        public Vector3[] vertices = Array.Empty<Vector3>(), normals = Array.Empty<Vector3>();
        public Vector2[] uv0 = Array.Empty<Vector2>(), uv1 = Array.Empty<Vector2>();
        public Color[] colors = Array.Empty<Color>();
        public List<Section> sections = new List<Section>();
    }
    [Serializable] struct Section
    {
        public string topology;
        public int[] indices;
    }
    [Serializable] sealed class MaterialData
    {
        public int id, renderQueue;
        public AssetIdentity asset;
        public string shader;
        public List<VectorProperty> vectors = new List<VectorProperty>();
        public List<ScalarProperty> scalars = new List<ScalarProperty>();
        public List<TextureProperty> textures = new List<TextureProperty>();
    }
    [Serializable] struct VectorProperty { public string name; public Vector4 value; }
    [Serializable] struct ScalarProperty { public string name; public float value; }
    [Serializable] struct TextureProperty
    {
        public string name;
        public AssetIdentity asset;
        public Vector2 scale, offset;
    }
}
