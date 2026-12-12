using UnityEngine;

/// <summary>
/// The room behind a door that never opens, seen through its vision lite (game visual, stream_feedback 2026-11-12; Red 18:18:31:
/// the Run room's doors a player cannot enter give the stream away, their square windows showing a flat pale panel). A door that
/// never opens may show a room that is not modelled, as shipped games do behind every window nobody reaches: the lite's glass takes
/// FrontRooms/LiteInterior, which runs the eye's ray on into a box behind the pane and reads a picture of a real room rendered from
/// its centre (Resources/Rendering/LiteInterior/<room>.png, six faces, baked in a clone from our kits by FrontRoomsLiteInteriorBake;
/// research/room_visuals stream_feedback section). Door vision's rule for doors that open is unchanged (30_design: a LIVE lite
/// shows the real room, a DARK one a dark mirror, never a fake room): a door that opens must not promise what is not behind it; a
/// door that never opens has nothing to break the promise.
/// Rooms: "Electrical" (ELECTRICAL ROOM: panelboards, a dry-type transformer, conduit), "Store" (STAFF ONLY: steel shelving and
/// records cartons), "Janitor" (NOT AN EXIT: the mop sink, the mop rack, the floor machine, shelving), each its material
/// Glass_LiteInterior_<room> in Resources/Surfaces with the room box, the atlas and the exposure.
/// </summary>
public static class FrontRoomsLiteInterior
{
    public const string MaterialPrefix = "Glass_LiteInterior_";
    static readonly int KitFromObjectId = Shader.PropertyToID("_KitFromObject");
    static MaterialPropertyBlock block;

    /// <summary>The room behind a side door's face (FrontRoomsRunDress.SideDoors: electrical, staff, stencil).</summary>
    public static string RoomFor(string face)
    {
        switch (face)
        {
            case "electrical": return "Electrical";
            case "staff": return "Store";
            default: return "Janitor";
        }
    }

    /// <summary>True when the room's material is in the project.</summary>
    public static bool Available(string room) => FrontRoomsSurfaces.TryGet(MaterialPrefix + room) != null;

    /// <summary>
    /// Swaps the lite glass of <paramref name="leafKit"/> (every renderer slot that holds Glass_Wired or Glass_WiredDark, every
    /// LOD) for <paramref name="room"/>'s interior and gives each such renderer the constant matrix from its object space to the
    /// kit's (<paramref name="kitRoot"/>: on the hinge axis, +Z hinge to latch, +X the face toward the player). False when the
    /// material is missing or the kit has no lite glass: the caller keeps today's dead lite (FrontRoomsDoorLite.AttachDead).
    /// Call before anything else attaches a FrontRoomsDoorLite to the kit (it would put its dark glass back).
    /// </summary>
    public static bool Apply(GameObject leafKit, Transform kitRoot, string room) { return Apply(leafKit, kitRoot, room, Vector4.zero, 0f); }

    /// <summary>
    /// As Apply, plus the pane the player actually sees: a door that never opens stands 2 mm proud of a solid wall, so its lite's
    /// glass (on the leaf's centre plane, about 20 mm inside the wall's face) is hidden by the wall and the hole shows the wall's
    /// face: the "flat pale panel" (stream_feedback 2026-11-12; ldiag: the glass slot drawn red still showed the wall). The room
    /// is drawn on a pane of its own at <paramref name="paneX"/> (kit space, between the wall's face and the leaf's S face),
    /// over <paramref name="liteRect"/> (z0, z1, y0, y1: the kit's liteRect) and 10 mm beyond it under the leaf's face, a child of
    /// the kit (it rattles with the leaf) in every LOD of its LODGroup (it culls with the leaf). liteRect zero: no pane.
    /// </summary>
    public static bool Apply(GameObject leafKit, Transform kitRoot, string room, Vector4 liteRect, float paneX)
    {
        if (leafKit == null || kitRoot == null) return false;
        var material = FrontRoomsSurfaces.TryGet(MaterialPrefix + room);
        if (material == null) return false;
        if (block == null) block = new MaterialPropertyBlock();
        var any = false;
        foreach (var r in leafKit.GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            var changed = false;
            for (var i = 0; i < mats.Length; i++)
            {
                var m = mats[i];
                if (m == null || (m.name != FrontRoomsDoorLite.LiveMaterialName && m.name != FrontRoomsDoorLite.DarkMaterialName)) continue;
                mats[i] = material;
                changed = true;
            }
            if (!changed) continue;
            r.sharedMaterials = mats;
            // Per slot, so the leaf's other materials keep their SRP batching.
            var kitFromObject = kitRoot.worldToLocalMatrix * r.transform.localToWorldMatrix;
            for (var i = 0; i < mats.Length; i++)
            {
                if (mats[i] != material) continue;
                block.Clear();
                block.SetMatrix(KitFromObjectId, kitFromObject);
                r.SetPropertyBlock(block, i);
            }
            any = true;
        }
        if (liteRect.y > liteRect.x && liteRect.w > liteRect.z && FrontPane(leafKit, kitRoot, material, liteRect, paneX)) any = true;
        return any;
    }

    const string PaneName = "lite interior pane";
    static Mesh paneMesh;

    // A unit quad in the kit's YZ plane facing +X (the S face), from (y 0, z 0) to (y 1, z 1); scaled per lite.
    static Mesh PaneMesh()
    {
        if (FrontRoomsMemoryRelease.Usable(paneMesh)) return paneMesh;
        paneMesh = new Mesh { name = "FrontRoomsLiteInterior pane" };
        paneMesh.vertices = new[] { new Vector3(0f, 0f, 0f), new Vector3(0f, 1f, 0f), new Vector3(0f, 1f, 1f), new Vector3(0f, 0f, 1f) };
        paneMesh.normals = new[] { Vector3.right, Vector3.right, Vector3.right, Vector3.right };
        paneMesh.uv = new[] { new Vector2(0f, 0f), new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(1f, 0f) };
        // Clockwise seen from +X (Unity's front face): (0,0,0) -> (0,1,0) -> (0,1,1), (0,0,0) -> (0,1,1) -> (0,0,1).
        paneMesh.triangles = new[] { 0, 1, 2, 0, 2, 3 };
        paneMesh.RecalculateBounds();
        paneMesh.hideFlags = HideFlags.DontSave;
        return FrontRoomsMemoryRelease.Seal(paneMesh);   // H17: no CPU copy on handhelds (nothing reads it back)
    }

    static bool FrontPane(GameObject leafKit, Transform kitRoot, Material material, Vector4 liteRect, float paneX)
    {
        var existing = leafKit.transform.Find(PaneName);
        if (existing != null) return true;
        const float under = .01f;
        var go = new GameObject(PaneName);
        go.layer = leafKit.layer;
        var t = go.transform;
        t.SetParent(kitRoot, false);
        t.localPosition = new Vector3(paneX, liteRect.z - under, liteRect.x - under);
        t.localRotation = Quaternion.identity;
        t.localScale = new Vector3(1f, liteRect.w - liteRect.z + 2f * under, liteRect.y - liteRect.x + 2f * under);
        if (t.parent != leafKit.transform) t.SetParent(leafKit.transform, true);
        go.AddComponent<MeshFilter>().sharedMesh = PaneMesh();
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
        r.receiveShadows = false;
        r.lightProbeUsage = UnityEngine.Rendering.LightProbeUsage.BlendProbes;
        if (block == null) block = new MaterialPropertyBlock();
        block.Clear();
        block.SetMatrix(KitFromObjectId, kitRoot.worldToLocalMatrix * t.localToWorldMatrix);
        r.SetPropertyBlock(block, 0);
        // In every LOD of the leaf's group, so it culls with the leaf and never floats where the leaf has gone.
        var group = leafKit.GetComponentInChildren<LODGroup>(true);
        if (group != null)
        {
            var lods = group.GetLODs();
            for (var i = 0; i < lods.Length; i++)
            {
                var list = new System.Collections.Generic.List<Renderer>(lods[i].renderers ?? new Renderer[0]);
                if (!list.Contains(r)) list.Add(r);
                lods[i].renderers = list.ToArray();
            }
            group.SetLODs(lods);
        }
        return true;
    }
}
