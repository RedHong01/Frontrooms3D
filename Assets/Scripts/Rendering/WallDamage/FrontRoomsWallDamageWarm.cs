using System.Collections;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// A graphics card makes a pipeline the first time something is drawn in a new way (shader variant, vertex layout): a frame of up to some hundred ms, and
/// a wall first comes down at the worst moment for it. So while the title builds the run's map (FrontRooms3DGame.MapPrebuilt) one tiny triangle for every way
/// the wall damage draws lies under that map's floor, and the title's warm pass (FrontRoomsWarmPass), which draws all the map holds once, draws them too.
/// They go when the run begins. A run whose map was not built ahead has none.
/// </summary>
public sealed class FrontRoomsWallDamageWarm : MonoBehaviour
{
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        FrontRooms3DGame.MapPrebuilt -= OnMapPrebuilt;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
#if !UNITY_WEBGL || UNITY_EDITOR
        if (!FrontRoomsWallDamage.On) return;
        FrontRooms3DGame.MapPrebuilt += OnMapPrebuilt;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
#endif
    }

    static void OnMapPrebuilt(FrontRoomsMapWorld map)
    {
        if (map == null || map.GetComponentInChildren<FrontRoomsWallDamageWarm>(true) != null) return;
        var go = new GameObject("Wall damage warm");
        go.transform.SetParent(map.transform, false);
        go.transform.localPosition = map.CellCenter(default) - map.transform.position + Vector3.down * 2f;
        go.AddComponent<FrontRoomsWallDamageWarm>();
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        var warm = map != null ? map.GetComponentInChildren<FrontRoomsWallDamageWarm>(true) : null;
        if (warm != null) Destroy(warm.gameObject);
    }

    readonly Mesh[] meshes = new Mesh[3];
    readonly Material[] faces = new Material[2];

    /// <summary>What it has drawn for the warm pass (tools): 7 when complete.</summary>
    public int Count { get; private set; }

    IEnumerator Start()
    {
        var names = new[] { "Surfaces/L0_Wallpaper", "Surfaces/Office_Wall", "WallDamage/paper_under" };
        var found = new Material[names.Length];
        for (var i = 0; i < names.Length; i++)
        {
            var ask = Resources.LoadAsync<Material>(names[i]);
            yield return ask;
            found[i] = ask.asset as Material;
            if (found[i] == null) yield break;
        }
        for (var i = 0; i < 2; i++)
        {
            faces[i] = new Material(found[i]) { name = found[i].name + " (warm)" };
            faces[i].EnableKeyword("_FR_MESH_UV");
        }
        // the pieces of a wall that comes down, the bare walls of a room, plain meshes; each with paper, paint (and the backs, drawn alike), bare board
        meshes[0] = Triangle(FrontRoomsWallDamagePlayer.MeshLayout);
        meshes[1] = Triangle(FrontRoomsWallDamageSkin.Layout);
        meshes[2] = Plain();
        for (var k = 0; k < 2; k++)
        {
            Draw(meshes[k], faces[0], k == 0);
            Draw(meshes[k], faces[1], k == 0);
            Draw(meshes[k], found[2], k == 0);
        }
        Draw(meshes[2], found[2], false);
    }

    void Draw(Mesh mesh, Material material, bool shadow)
    {
        var go = new GameObject(material.name);
        go.transform.SetParent(transform, false);
        go.transform.localPosition = Vector3.right * (.05f * Count++);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = shadow ? ShadowCastingMode.On : ShadowCastingMode.Off;
    }

    static Mesh Plain() => new Mesh
    {
        name = "Warm", vertices = new[] { Vector3.zero, Vector3.up * .02f, Vector3.right * .02f }, normals = new[] { Vector3.back, Vector3.back, Vector3.back },
        tangents = new[] { new Vector4(1f, 0f, 0f, 1f), new Vector4(1f, 0f, 0f, 1f), new Vector4(1f, 0f, 0f, 1f) }, uv = new[] { Vector2.zero, Vector2.up, Vector2.right }, triangles = new[] { 0, 1, 2 },
    };

    // The same triangle in another layout.
    static Mesh Triangle(VertexAttributeDescriptor[] layout)
    {
        var mesh = new Mesh { name = "Warm" };
        mesh.SetVertexBufferParams(3, layout);
        for (var stream = 0; stream < mesh.vertexBufferCount; stream++) mesh.SetVertexBufferData(new byte[3 * mesh.GetVertexBufferStride(stream)], 0, 0, 3 * mesh.GetVertexBufferStride(stream), stream);
        mesh.vertices = new[] { Vector3.zero, Vector3.up * .02f, Vector3.right * .02f };
        mesh.SetIndexBufferParams(3, IndexFormat.UInt16);
        mesh.SetIndexBufferData(new ushort[] { 0, 1, 2 }, 0, 0, 3);
        mesh.subMeshCount = 1;
        mesh.SetSubMesh(0, new SubMeshDescriptor(0, 3));
        mesh.bounds = new Bounds(new Vector3(.01f, .01f, 0f), new Vector3(.02f, .02f, .01f));
        return mesh;
    }

    void OnDestroy()
    {
        foreach (var m in meshes) if (m != null) Destroy(m);
        foreach (var m in faces) if (m != null) Destroy(m);
    }
}
