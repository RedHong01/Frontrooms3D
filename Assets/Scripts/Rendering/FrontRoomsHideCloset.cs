using System.Collections.Generic;
using System.Text;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The office closet of the hiding spots (the 12-17 round; 躲藏 plans it, FrontRoomsHideSpots' "office closet, to dress": 1.0 m along
/// a plain wall, 2.1 m tall, 0.7 m out of it, at the spot's Doorway pose; Red 2026-12-17 via 总控: "用办公室现成的地方，比如桌底和储物间").
/// A 1990 built-out supply closet: stud walls in the office's own wall finish (Office_Wall, 90 mm thick), a painted steel frame, and a
/// 0.70 x 1.95 m steel door (Door_Enamel) hung on its left jamb as seen from the room, opening out, with a see-through louvre
/// centred at a crouched eye's height (0.95 m; Red 12-19: 「玩家应该可以透过缝隙看到外部」): a 0.40 x 0.42 m opening lined with a
/// frame, across it thin steel slats tilted with the room's edge down, so a hider sees the room through the slits (no kit:
/// Kit_DoorLouvre_F12 is sight-proof, its blades overlap); past LouvrePanelMetres one flat panel stands in for the slats, which
/// would crawl and moire there (thinner than a pixel); a knob both sides. Inside: two plywood shelves on the back wall at 1.45 and 1.80 m (above the crouched body: 1.0 m), records
/// cartons, paper and a fanfold box on them; the floor clear for the hidden body.
/// The door starts ajar (DefaultOpen) so the closet reads as one; <see cref="SetOpen"/> moves it (game time, eased); the hiding
/// session drives it. Colliders: the walls, the frame's head, the leaf (it turns with the hinge). Built once, where nobody sees it.
/// Cost: three combined meshes (walls, frame, shelves) + the leaf and its louvre (frame, slats; the far panel), about 430 triangles
/// of ours and the kits (knobs, cartons).
/// The meshes are shared by every closet of the same build, so a chunk that drops and rebuilds makes none new (nothing to leak).
/// Outside Play (a chunk built for a capture) it builds the same, and SetOpen goes at once.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsHideCloset : MonoBehaviour
{
    public const float Wall = .09f, DoorW = .70f, DoorH = 1.95f, LeafT = .044f, FrameFace = .04f, DefaultOpen = .1f, OpenDegrees = 100f;
    const float LouvreY = .95f, KnobY = .92f, KnobIn = .065f, Gap = .003f;
    /// <summary>
    /// The louvre (Red 12-19: the hider sees out through its slits): the opening in the leaf (wide, tall; the stiles beside it clear the
    /// knob), the frame lining it, and the slats across it: thickness, depth through the leaf, pitch, and tilt in degrees with the room's
    /// edge down (from the hidden eye at rest the room shows on about 2/3 of the view, a little less looking up, down or aside).
    /// </summary>
    public const float LouvreW = .40f, LouvreH = .42f, LouvreFrame = .015f, SlatT = .004f, SlatD = .014f, SlatPitch = .028f, SlatTilt = 6f;
    /// <summary>
    /// Past this many metres (render pixels: the same on every screen, lodBias divided back out) the slats give way to one flat panel in
    /// the door's enamel times LouvrePanelShade: past it the slats are well under a pixel and would crawl and moire. The shade matches
    /// the slats-and-gaps brightness at the switch (measured 12-19 in six closets: 0.65 in dim rooms to 0.80 down a lit corridor). The
    /// switch cross-fades as the kits' LODs do (FrontRoomsLodFade); the hidden eye and the stand point always see the slats. It is set
    /// when the closet is built, from QualitySettings.lodBias and the 76 degree FOV: a quality or FOV change mid-run moves it until the
    /// closet is built again.
    /// </summary>
    public const float LouvrePanelMetres = 9f, LouvrePanelShade = .7f;

    /// <summary>The hinge (its local Y is the hinge axis); the leaf turns about it.</summary>
    public Transform Hinge { get; private set; }
    /// <summary>The leaf.</summary>
    public Transform Leaf { get; private set; }
    /// <summary>0 shut .. 1 open (OpenDegrees out into the room).</summary>
    public float Open01 { get; private set; }
    /// <summary>The inside (closet-local: x across, y up, z out toward the room; the front at z = 0).</summary>
    public Bounds Inner { get; private set; }
    /// <summary>The louvre's middle (world): where a hider's eye looks out.</summary>
    public Vector3 PeekPoint => Leaf != null ? Leaf.TransformPoint(louvreLocal) : transform.position;

    float width, height, depth, from, to, t, seconds;
    bool moving;
    Vector3 louvreLocal;

    // the parts' meshes by name and boxes (0.1 mm): one set for every closet of the same build
    static readonly Dictionary<string, Mesh> Meshes = new Dictionary<string, Mesh>();
    // the louvre's far panel: the door's enamel darkened, made once from it
    static Material panelMat;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Meshes.Clear();
        panelMat = null;
    }

    /// <summary>
    /// Build the closet at <paramref name="doorway"/> (the middle of its front at floor height, facing out into the room), under
    /// <paramref name="parent"/> (a chunk root: it goes with the chunk). Width along the wall, height, depth out of the wall.
    /// </summary>
    public static FrontRoomsHideCloset Build(Transform parent, Pose doorway, float width = 1f, float height = 2.1f, float depth = .7f)
    {
        var go = new GameObject("hide closet (office)");
        if (parent != null) go.transform.SetParent(parent, true);
        go.transform.SetPositionAndRotation(doorway.position, doorway.rotation);
        var c = go.AddComponent<FrontRoomsHideCloset>();
        c.Make(Mathf.Max(.8f, width), Mathf.Max(2.0f, height), Mathf.Max(.5f, depth));
        return c;
    }

    /// <summary>Open (1) or shut (0) the door over this many seconds (0, or outside Play: at once). Game time.</summary>
    public void SetOpen(float open01, float overSeconds = .6f)
    {
        open01 = Mathf.Clamp01(open01);
        if (overSeconds <= 0f || !Application.isPlaying) { moving = false; Apply(open01); return; }
        from = Open01;
        to = open01;
        t = 0f;
        seconds = overSeconds;
        moving = true;
    }

    void Update()
    {
        if (!moving) return;
        var dt = Time.deltaTime;
        if (dt <= 0f) return;
        t += dt;
        var k = Mathf.Clamp01(t / seconds);
        k = k * k * (3f - 2f * k);
        Apply(Mathf.Lerp(from, to, k));
        if (t >= seconds) moving = false;
    }

    void Apply(float open01)
    {
        Open01 = open01;
        if (Hinge != null) Hinge.localRotation = Quaternion.Euler(0f, -OpenDegrees * open01, 0f);
    }

    // ---------- building

    void Make(float w, float h, float d)
    {
        width = w; height = h; depth = d;
        var inner = new Vector3(w - 2f * Wall, h - Wall, d - Wall);
        Inner = new Bounds(new Vector3(0f, inner.y * .5f, -Wall - inner.z * .5f), inner);
        var wallMat = Mat("Office_Wall");
        var steel = Mat("Painted_Metal");
        var enamel = Mat("Door_Enamel");
        var ply = Mat("Prop_Plywood");

        // walls: two sides, the top, the front either side of the door and over it (the back is the room's own wall)
        var walls = new List<Box>();
        var hx = w * .5f;
        walls.Add(new Box(new Vector3(-hx + Wall * .5f, h * .5f, -d * .5f), new Vector3(Wall, h, d)));
        walls.Add(new Box(new Vector3(hx - Wall * .5f, h * .5f, -d * .5f), new Vector3(Wall, h, d)));
        walls.Add(new Box(new Vector3(0f, h - Wall * .5f, -d * .5f), new Vector3(w - 2f * Wall, Wall, d)));
        var side = (w - DoorW) * .5f;
        walls.Add(new Box(new Vector3(-hx + side * .5f, (h - Wall) * .5f, -Wall * .5f), new Vector3(side, h - Wall, Wall)));
        walls.Add(new Box(new Vector3(hx - side * .5f, (h - Wall) * .5f, -Wall * .5f), new Vector3(side, h - Wall, Wall)));
        var headH = h - Wall - DoorH;
        if (headH > .005f) walls.Add(new Box(new Vector3(0f, DoorH + headH * .5f, -Wall * .5f), new Vector3(DoorW, headH, Wall)));
        Part("walls", wallMat, walls, true);

        // the frame: jambs and head, the wall's depth, a 40 mm face proud 2 mm of the wall either side
        var frame = new List<Box>();
        var fd = Wall + .004f;
        frame.Add(new Box(new Vector3(-DoorW * .5f + FrameFace * .5f, DoorH * .5f, -Wall * .5f), new Vector3(FrameFace, DoorH, fd)));
        frame.Add(new Box(new Vector3(DoorW * .5f - FrameFace * .5f, DoorH * .5f, -Wall * .5f), new Vector3(FrameFace, DoorH, fd)));
        frame.Add(new Box(new Vector3(0f, DoorH - FrameFace * .5f, -Wall * .5f), new Vector3(DoorW, FrameFace, fd)));
        Part("frame", steel, frame, false);

        // the shelves on the back wall (above the crouched body)
        var shelves = new List<Box>();
        var sd = .30f;
        var backZ = -d + .005f;
        foreach (var y in new[] { 1.45f, 1.80f })
            shelves.Add(new Box(new Vector3(0f, y, backZ + sd * .5f), new Vector3(inner.x - .01f, .019f, sd)));
        foreach (var x in new[] { -inner.x * .5f + .02f, inner.x * .5f - .02f })
            foreach (var y in new[] { 1.45f, 1.80f })
                shelves.Add(new Box(new Vector3(x, y - .03f, backZ + sd * .5f), new Vector3(.019f, .04f, sd)));   // cleats
        Part("shelves", ply, shelves, false);

        // the leaf on its hinge: the left jamb as seen from the room (closet-local -x), opening out (+z)
        var openW = DoorW - 2f * FrameFace;
        var leafW = openW - 2f * Gap;
        var hinge = new GameObject("door hinge").transform;
        hinge.SetParent(transform, false);
        hinge.localPosition = new Vector3(-openW * .5f, 0f, -.002f);
        Hinge = hinge;
        var leafGo = new GameObject("door leaf");
        leafGo.transform.SetParent(hinge, false);
        Leaf = leafGo.transform;
        // leaf-local: x from the hinge (0) to the free edge (leafW), y up, z its thickness centred under the frame's front face
        var lz = -LeafT * .5f;
        var ly0 = .012f;
        var leafTop = DoorH - FrameFace - Gap;
        var lx0 = Gap;
        var lx1 = Gap + leafW;
        var cx = (lx0 + lx1) * .5f;
        var louvreBottom = LouvreY - LouvreH * .5f;
        var louvreTop = LouvreY + LouvreH * .5f;
        var leaf = new List<Box>
        {
            // below and above the louvre's opening, full width
            new Box(new Vector3(cx, (ly0 + louvreBottom) * .5f, lz), new Vector3(leafW, louvreBottom - ly0, LeafT)),
            new Box(new Vector3(cx, (louvreTop + leafTop) * .5f, lz), new Vector3(leafW, leafTop - louvreTop, LeafT)),
            // the stiles either side of the opening
            new Box(new Vector3((lx0 + cx - LouvreW * .5f) * .5f, LouvreY, lz), new Vector3(cx - LouvreW * .5f - lx0, LouvreH, LeafT)),
            new Box(new Vector3((cx + LouvreW * .5f + lx1) * .5f, LouvreY, lz), new Vector3(lx1 - cx - LouvreW * .5f, LouvreH, LeafT)),
        };
        Part("leaf", enamel, leaf, true, Leaf);
        louvreLocal = new Vector3(cx, LouvreY, lz);
        // the louvre: a frame lining the opening (2 mm proud of either face), always drawn; across it the slats, and past
        // LouvrePanelMetres one flat panel instead (an LOD group, cross-faded); the door's enamel, no colliders
        var fw = LouvreFrame;
        var ft = LeafT + .004f;
        Part("louvre frame", enamel, new List<Box>
        {
            new Box(new Vector3(cx, louvreBottom + fw * .5f, lz), new Vector3(LouvreW, fw, ft)),
            new Box(new Vector3(cx, louvreTop - fw * .5f, lz), new Vector3(LouvreW, fw, ft)),
            new Box(new Vector3(cx - LouvreW * .5f + fw * .5f, LouvreY, lz), new Vector3(fw, LouvreH - 2f * fw, ft)),
            new Box(new Vector3(cx + LouvreW * .5f - fw * .5f, LouvreY, lz), new Vector3(fw, LouvreH - 2f * fw, ft)),
        }, false, Leaf);
        var slatBoxes = new List<Box>();
        var slats = Mathf.FloorToInt((LouvreH - 2f * fw) / SlatPitch);
        for (var i = 0; i < slats; i++)
            slatBoxes.Add(new Box(new Vector3(cx, LouvreY + (i - (slats - 1) * .5f) * SlatPitch, lz), new Vector3(LouvreW - 2f * fw, SlatT, SlatD), SlatTilt));
        var louvre = new GameObject("louvre");
        louvre.layer = gameObject.layer;
        louvre.transform.SetParent(Leaf, false);
        var slatsR = Part("louvre slats", enamel, slatBoxes, false, louvre.transform);
        var panelR = Part("louvre panel", PanelMaterial(enamel), new List<Box>
        {
            new Box(new Vector3(cx, LouvreY, lz), new Vector3(LouvreW - 2f * fw, LouvreH - 2f * fw, SlatT)),
        }, false, louvre.transform);
        panelR.shadowCastingMode = ShadowCastingMode.Off;
        var group = louvre.AddComponent<LODGroup>();
        group.SetLODs(new[] { new LOD(.5f, new Renderer[] { slatsR }), new LOD(0f, new Renderer[] { panelR }) });
        group.RecalculateBounds();
        // the switch in render pixels at LouvrePanelMetres: lodBias would move it, so it is divided back out
        var lods = group.GetLODs();
        lods[0].screenRelativeTransitionHeight = Mathf.Clamp(group.size * QualitySettings.lodBias / (2f * LouvrePanelMetres * Mathf.Tan(38f * Mathf.Deg2Rad)), .001f, .99f);
        group.SetLODs(lods);
        FrontRoomsLodFade.Apply(group);
        // knobs: the free edge, both faces
        Kit("Kit_Lock_Knob", Leaf, new Vector3(lx1 - KnobIn, KnobY, lz + LeafT * .5f), Quaternion.identity);
        Kit("Kit_Lock_Knob", Leaf, new Vector3(lx1 - KnobIn, KnobY, lz - LeafT * .5f), Quaternion.Euler(0f, 180f, 0f));

        // what is kept in it: cartons and paper on the shelves (the floor stays clear for the hidden body)
        var shelfTop1 = 1.45f + .0095f;
        var shelfTop2 = 1.80f + .0095f;
        var bz = backZ + .17f;
        Kit("Kit_RecordsCarton", transform, new Vector3(-.2f, shelfTop1, bz), Quaternion.Euler(0f, 90f, 0f));
        Kit("Kit_RecordsCarton", transform, new Vector3(.17f, shelfTop1, bz), Quaternion.Euler(0f, 87f, 0f));
        Kit("Kit_PaperStack", transform, new Vector3(-.12f, shelfTop2, bz), Quaternion.Euler(0f, 8f, 0f));
        Kit("Kit_FanfoldBox", transform, new Vector3(.16f, shelfTop2, bz + .02f), Quaternion.Euler(0f, 90f, 0f));

        Apply(DefaultOpen);
    }

    static Material Mat(string name) => FrontRoomsSurfaces.TryGet(name);

    // The louvre's far panel: the door's enamel, its colour times LouvrePanelShade (the slats-and-gaps brightness); one for every closet.
    static Material PanelMaterial(Material enamel)
    {
        if (enamel == null) return null;
        if (panelMat != null) return panelMat;
        panelMat = new Material(enamel) { name = "Door_Enamel louvre panel", hideFlags = HideFlags.DontSave };
        if (panelMat.HasProperty("_BaseColor"))
        {
            var col = panelMat.GetColor("_BaseColor");
            panelMat.SetColor("_BaseColor", new Color(col.r * LouvrePanelShade, col.g * LouvrePanelShade, col.b * LouvrePanelShade, col.a));
        }
        return panelMat;
    }

    void Kit(string kit, Transform parent, Vector3 local, Quaternion rot)
    {
        if (!FrontRoomsKitLibrary.Has(kit, true)) return;
        var k = FrontRoomsKitLibrary.Spawn(kit, parent, local, rot, null, false, null, false);
        if (k != null) k.layer = gameObject.layer;
    }

    struct Box
    {
        public Vector3 c, s;
        // degrees about the box's own x through its centre (a louvre slat); 0 for every other part
        public float tilt;
        public Box(Vector3 centre, Vector3 size, float tiltX = 0f) { c = centre; s = size; tilt = tiltX; }
    }

    MeshRenderer Part(string name, Material mat, List<Box> boxes, bool colliders, Transform parent = null)
    {
        var go = new GameObject(name);
        go.layer = gameObject.layer;
        go.transform.SetParent(parent != null ? parent : transform, false);
        var mesh = SharedBoxesMesh(boxes, name);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = mat;
        r.shadowCastingMode = ShadowCastingMode.On;
        if (!colliders) return r;
        // axis-aligned boxes: a tilted part (the slats) is built without colliders
        foreach (var b in boxes)
        {
            var bc = go.AddComponent<BoxCollider>();
            bc.center = b.c;
            bc.size = b.s;
        }
        return r;
    }

    static Mesh SharedBoxesMesh(List<Box> boxes, string name)
    {
        var key = new StringBuilder(name, 16 + boxes.Count * 48);
        foreach (var b in boxes)
            key.Append('|').Append(Q(b.c.x)).Append(',').Append(Q(b.c.y)).Append(',').Append(Q(b.c.z))
                .Append(',').Append(Q(b.s.x)).Append(',').Append(Q(b.s.y)).Append(',').Append(Q(b.s.z))
                .Append('/').Append(Mathf.RoundToInt(b.tilt * 100f));
        var k = key.ToString();
        Mesh m;
        if (Meshes.TryGetValue(k, out m) && m != null) return m;
        m = BoxesMesh(boxes, name);
        Meshes[k] = m;
        return m;
    }

    // metres to 0.1 mm steps (the key)
    static int Q(float metres) => Mathf.RoundToInt(metres * 10000f);

    // Boxes as one mesh, flat-shaded faces, UVs in metres on each face's own plane (the _FR_MESH_UV surfaces read them).
    static Mesh BoxesMesh(List<Box> boxes, string name)
    {
        var v = new List<Vector3>(boxes.Count * 24);
        var n = new List<Vector3>(boxes.Count * 24);
        var uv = new List<Vector2>(boxes.Count * 24);
        var tri = new List<int>(boxes.Count * 36);
        foreach (var b in boxes)
        {
            var h = b.s * .5f;
            // a tilted box (a slat) turns its faces about its own x; the rest are as before (the identity)
            var q = Quaternion.Euler(b.tilt, 0f, 0f);
            Vector3 R = q * Vector3.right, L = q * Vector3.left, U = q * Vector3.up, D = q * Vector3.down, F = q * Vector3.forward, B = q * Vector3.back;
            Face(v, n, uv, tri, b.c, R, F, U, h.x, h.z, h.y);
            Face(v, n, uv, tri, b.c, L, B, U, h.x, h.z, h.y);
            Face(v, n, uv, tri, b.c, U, R, F, h.y, h.x, h.z);
            Face(v, n, uv, tri, b.c, D, R, B, h.y, h.x, h.z);
            Face(v, n, uv, tri, b.c, F, L, U, h.z, h.x, h.y);
            Face(v, n, uv, tri, b.c, B, R, U, h.z, h.x, h.y);
        }
        var m = new Mesh { name = "FrontRooms hide closet " + name };
        m.SetVertices(v);
        m.SetNormals(n);
        m.SetUVs(0, uv);
        m.SetTriangles(tri, 0);
        m.RecalculateTangents();
        m.RecalculateBounds();
        return m;
    }

    // One face: normal nrm at distance dn from the centre, spanned by u (half extent du) and w (half extent dw); clockwise seen
    // from outside (Unity's front face).
    static void Face(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> tri, Vector3 c, Vector3 nrm, Vector3 u, Vector3 w, float dn, float du, float dw)
    {
        var o = c + nrm * dn;
        var i = v.Count;
        v.Add(o - u * du - w * dw); v.Add(o + u * du - w * dw); v.Add(o + u * du + w * dw); v.Add(o - u * du + w * dw);
        for (var k = 0; k < 4; k++) n.Add(nrm);
        var cu = Vector3.Dot(c, u);
        var cw = Vector3.Dot(c, w);
        uv.Add(new Vector2(cu - du, cw - dw)); uv.Add(new Vector2(cu + du, cw - dw)); uv.Add(new Vector2(cu + du, cw + dw)); uv.Add(new Vector2(cu - du, cw + dw));
        // Unity's front faces wind clockwise seen from outside: with u x w against the normal that is (0, 2, 1) (Unity's own quad:
        // normal -Z, u +X, w +Y, triangles 0 3 1 / 3 0 2), else (0, 1, 2)
        if (Vector3.Dot(Vector3.Cross(u, w), nrm) < 0f) { tri.Add(i); tri.Add(i + 2); tri.Add(i + 1); tri.Add(i); tri.Add(i + 3); tri.Add(i + 2); }
        else { tri.Add(i); tri.Add(i + 1); tri.Add(i + 2); tri.Add(i); tri.Add(i + 2); tri.Add(i + 3); }
    }
}
