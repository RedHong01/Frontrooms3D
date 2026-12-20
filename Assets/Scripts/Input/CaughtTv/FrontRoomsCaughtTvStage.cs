using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using Object = UnityEngine.Object;

/// <summary>
/// The set in its room, 200 m under the map, filmed by one camera move into <see cref="Out"/>. No game state, no input.
/// The wide frame of the catch lies on a real pane in the kit's own TV (Resources/Input/CaughtTv/FrontRoomsCaughtTvGlass.shader). In the
/// first frame the pane is flat and larger than the frame, so what shows is the game's own frame; it swells into a tube's face while the
/// camera rests, and one slow dolly brings its corners, its rim and the room in from outside.
/// How it is drawn, and why:
/// - by hand, one request a frame, never by an enabled camera: a context of its own, 200 m down, takes no pool zone's ambient or fog
///   (FrontRoomsZoneLook weighs the look at each context's camera);
/// - CameraType.Reflection, as the water's mirror (FrontRoomsWaterPlanar): the tier's render scale, STP and the full-screen passes of the
///   game's picture leave such a camera alone;
/// - on a layer of its own: nothing of the world lights it, and it lights nothing;
/// - into the game camera's own formats at 4 samples on every tier, with the fog on at density 0: the wall, the floor and the kits then
///   draw with pipelines the boot has warmed (FrontRoomsShaderPrewarm). Any other target or fog state makes them all at the catch.
/// </summary>
internal sealed class FrontRoomsCaughtTvStage
{
    const float Deep = -200f;                   // the stage's floor: no lamp, zone or water of the map reaches it
    const int MaxPixels = 4 << 20;              // Out's most: 2560 x 1440 whole, 4K and 5K at half their lines (MSAA 4: about 40 bytes a pixel)
    const float Settled = 60f;                  // a time past every cue: the end framing
    const float CreepEnd = 10f;                 // the creep dies out over about this many seconds
    static readonly float Tan = Mathf.Tan(FrontRoomsCaughtTvPlan.Field * .5f * Mathf.Deg2Rad);

    // the glass shader's names
    static readonly int PicId = Shader.PropertyToID("_TvPic"), TextId = Shader.PropertyToID("_TvText");
    static readonly int AId = Shader.PropertyToID("_GlA"), BId = Shader.PropertyToID("_GlB"), CId = Shader.PropertyToID("_GlC"), DId = Shader.PropertyToID("_GlD"),
        EId = Shader.PropertyToID("_GlE"), FId = Shader.PropertyToID("_GlF"), GId = Shader.PropertyToID("_GlG");
    static readonly int OldId = Shader.PropertyToID("_TvOld"), BackAId = Shader.PropertyToID("_BkA"), BackBId = Shader.PropertyToID("_BkB"), BackCId = Shader.PropertyToID("_BkC");
    static readonly int[] SnowIds = Array.ConvertAll(new[] { "_SnowA", "_SnowB", "_SnowC", "_SnowD", "_SnowE", "_SnowF", "_SnowG" }, Shader.PropertyToID);

    // Two globals of the world that FrontRooms/Surface tests by x and z alone, so they would reach down here: the wall arrows' print
    // (FrontRoomsWayCueDriver) and the pools' water (FrontRoomsWaterSubmerged: a pool over us would draw us as 200 m under it).
    static readonly int ArrowsId = Shader.PropertyToID("_FR_WayOrigin"), PoolsId = Shader.PropertyToID("_FR_SubCount");

    readonly List<Object> made = new List<Object>();        // our meshes and materials: a reload does not take them
    readonly Vector4[] snow = new Vector4[7];
    readonly UniversalRenderPipeline.SingleCameraRequest request = new UniversalRenderPipeline.SingleCameraRequest();
    Transform root, tv;
    Camera cam;
    Material glass, dark, hidden;
    Light screen, near, lamp, back;
    float aspect;                                           // the frame's shape now
    bool shot;
    float heldAspect, heldFirst;                            // the shape of the frame the wide one was taken in: a new window never moves the picture
    Vector2 sag;                                            // how far the glass's middle stood forward in the last Shoot

    FrontRoomsCaughtTvStage(FrontRoomsCaughtTvPlan plan) { Plan = plan; }

    /// <summary>The set, its room, its lights and its camera under <paramref name="parent"/>; nothing is drawn yet. frame = the frame in
    /// pixels. Null, with one warning, when a kit, a shader or the target is missing: the caller keeps today's card.</summary>
    internal static FrontRoomsCaughtTvStage Build(Transform parent, FrontRoomsCaughtTvPlan plan, Vector2Int frame)
    {
        var stage = new FrontRoomsCaughtTvStage(plan);
        var missing = stage.Make(parent, frame);
        if (missing == null) return stage;
        Debug.LogWarning("[caught tv] no stage " + plan.Set + ": " + missing + " is missing");
        stage.Dispose();
        return null;
    }

    internal FrontRoomsCaughtTvPlan Plan { get; private set; }

    /// <summary>What the stage's camera drew: linear, in the surfaces' colours (the quad takes its luma), the frame's size or a whole part
    /// of it. Resize makes a new one.</summary>
    internal RenderTexture Out { get; private set; }

    /// <summary>The vertical field, degrees, of the wide frame Shoot wants from a game camera that had <paramref name="gameFov"/>.</summary>
    internal float WideFov(float gameFov)
    {
        return 2f * Mathf.Atan(Mathf.Tan(gameFov * .5f * Mathf.Deg2Rad) * Plan.First(aspect) * Spare(aspect)) * Mathf.Rad2Deg;
    }

    /// <summary>C: the words' texture (1920 x 1080, alpha = ink, its middle 4:3 lies on the glass). Null for A and B.</summary>
    internal Texture OnGlass;

    /// <summary>Set before the first Shoot. Steady: no snow, stripes, hum, bend. Still: Reduce Motion, every Shoot is the end framing.</summary>
    internal bool Steady, Still;

    /// <summary>What the warning look had already done at the catch: its tube 0..1 and its seven snow vectors (null: ours).</summary>
    internal float StartTube;
    internal Vector4[] StartSnow;

    // ---------------------------------------------------------------- the set and the room

    // null when it all stands, else what is missing
    string Make(Transform parent, Vector2Int frame)
    {
        glass = Skin("Hidden/FrontRooms/CaughtTvGlass", "caught tv glass");
        dark = Skin("Hidden/FrontRooms/CaughtTvDark", "caught tv dark");
        hidden = Skin("Hidden/FrontRooms/CaughtTvDark", "caught tv hidden");
        if (glass == null || dark == null || hidden == null) return "a shader";
        hidden.SetFloat("_ZTest", (float)CompareFunction.Never);
        if (!Resize(frame)) return "a " + frame.x + " x " + frame.y + " target";
        root = new GameObject("caught tv stage").transform;
        root.position = new Vector3(0f, Deep, 0f);
        root.SetParent(parent, true);                       // whatever the parent's own scale
        var missing = Room() ?? Kits();
        if (missing != null) return missing;
        Glass();
        Recess();
        Lights();
        Eye();
        foreach (var t in root.GetComponentsInChildren<Transform>(true)) t.gameObject.layer = FrontRoomsCaughtTv.Layer;
        return null;
    }

    Material Skin(string shader, string name)
    {
        var s = Shader.Find(shader);
        if (s == null || !s.isSupported) return null;
        var m = new Material(s) { name = name };
        made.Add(m);
        return m;
    }

    string Room()
    {
        const float w = 3.2f, d = 2.6f, h = 3.05f;          // half its width, half its depth, its height: the wall set hangs at 2.4-2.9 m
        var z = Plan.WallZ;
        Vector3 across = Vector3.left * w, deep = Vector3.back * d;
        return Flat("wall", new Vector3(0f, h * .5f, z), across, Vector3.up * (h * .5f), Plan.Wall)
            ?? Flat("floor", new Vector3(0f, 0f, z + d), across, deep, Plan.Floor)
            ?? (Plan.Ceiling == null ? null : Flat("ceiling", new Vector3(0f, h, z + d), -across, deep, Plan.Ceiling))
            ?? Flat("cove base", new Vector3(0f, .05f, z + .012f), across, Vector3.up * .05f, "Cove_Base")
            ?? Flat("cove base top", new Vector3(0f, .10f, z + .006f), across, Vector3.back * .006f, "Cove_Base");
    }

    string Flat(string name, Vector3 at, Vector3 u, Vector3 v, string surface)
    {
        var m = FrontRoomsSurfaces.TryGet(surface);
        if (m == null) return "Surfaces/" + surface;
        Show(name, Grid(name, 12, 12, at, u, v, new Vector2(2f * u.magnitude, 2f * v.magnitude)), root, Vector3.zero, m);
        return null;
    }

    string Kits()
    {
        foreach (var p in Plan.Props) if (Kit(p) == null) return p.Kit;
        tv = Kit(Plan.Tv);
        if (tv == null) return Plan.Tv.Kit;
        // the kit's own screen gives way to our glass
        var slots = 0;
        foreach (var r in tv.GetComponentsInChildren<Renderer>(true))
        {
            var ms = r.sharedMaterials;
            var before = slots;
            for (var i = 0; i < ms.Length; i++)
                if (ms[i] != null && ms[i].name.IndexOf("ScreenCRT", StringComparison.Ordinal) >= 0) { ms[i] = hidden; slots++; }
            if (slots > before) r.sharedMaterials = ms;
        }
        return slots > 0 ? null : Plan.Tv.Kit + "'s screen";
    }

    Transform Kit(FrontRoomsCaughtTvPlan.Prop p)
    {
        if (!FrontRoomsKitLibrary.Has(p.Kit, true)) return null;
        var kit = FrontRoomsKitLibrary.Spawn(p.Kit, root, p.At, Quaternion.Euler(p.Turn), null, false, null, false);
        foreach (var l in kit.GetComponentsInChildren<LODGroup>(true)) l.ForceLOD(0);
        return kit.transform;
    }

    // a flat grid round "at", its half axes u and v; it faces v x u; its uv runs from 0 to size
    Mesh Grid(string name, int nx, int ny, Vector3 at, Vector3 u, Vector3 v, Vector2 size)
    {
        int row = nx + 1, count = row * (ny + 1), k = 0;
        Vector3 facing = Vector3.Cross(v, u).normalized, along = u.normalized;
        var vs = new Vector3[count]; var ns = new Vector3[count]; var ts = new Vector4[count]; var uv = new Vector2[count]; var tris = new int[nx * ny * 6];
        for (var j = 0; j <= ny; j++)
            for (var i = 0; i <= nx; i++)
            {
                float a = i / (float)nx, b = j / (float)ny;
                var n = j * row + i;
                vs[n] = at + u * (2f * a - 1f) + v * (2f * b - 1f);
                ns[n] = facing;
                ts[n] = new Vector4(along.x, along.y, along.z, -1f);
                uv[n] = new Vector2(a * size.x, b * size.y);
                if (i == nx || j == ny) continue;
                tris[k++] = n; tris[k++] = n + row; tris[k++] = n + 1;
                tris[k++] = n + 1; tris[k++] = n + row; tris[k++] = n + row + 1;
            }
        // both uv sets, as the map's own walls carry them: a mesh's layout is part of a pipeline's key
        var m = new Mesh { name = "caught tv " + name, vertices = vs, normals = ns, tangents = ts, uv = uv, uv2 = uv, triangles = tris };
        made.Add(m);
        return m;
    }

    void Show(string name, Mesh mesh, Transform parent, Vector3 at, Material material)
    {
        var go = new GameObject("caught tv " + name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = at;
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = ShadowCastingMode.Off;
    }

    // The glass: a flat grid on the rim's plane, which the shader swells (u = 0 at the viewer's left, the set's +X).
    void Glass()
    {
        var p = Plan;
        var mesh = Grid("glass", 64, 48, Vector3.zero, Vector3.left * p.HalfW, Vector3.up * p.HalfH, Vector2.one);
        mesh.bounds = new Bounds(Vector3.zero, new Vector3(1f, 1f, .4f));
        Show("glass", mesh, tv, new Vector3(0f, p.FaceY, p.FaceZ), glass);
        // what it mirrors: a square ceiling lamp, and a lit doorway across the room
        var eye = tv.TransformPoint(new Vector3(0f, p.FaceY, p.FaceZ));
        glass.SetVector("_GlP0", new Vector4(eye.x + .75f, Deep + 2.75f, eye.z + 1.5f, 5f));
        glass.SetVector("_GlP1", new Vector4(.30f, .30f, 0f, .22f));
        glass.SetVector("_GlP2", new Vector4(eye.x - 1.35f, Deep + 1.05f, eye.z + 3.4f, .95f));
        glass.SetVector("_GlP3", new Vector4(.45f, 1.05f, 1f, .30f));
    }

    // The dark recess between the bezel's inner edge and the glass's rim, so no gap shows into the cabinet.
    void Recess()
    {
        var p = Plan;
        float x0 = p.HalfW + .004f, y0 = p.HalfH + .004f, x1 = p.HalfW + .012f, y1 = p.HalfH + .012f, z0 = p.Recess, z1 = -.02f;
        var mesh = new Mesh
        {
            name = "caught tv recess",
            vertices = new[]
            {
                new Vector3(x0, y0, z0), new Vector3(-x0, y0, z0), new Vector3(-x0, -y0, z0), new Vector3(x0, -y0, z0),
                new Vector3(x1, y1, z1), new Vector3(-x1, y1, z1), new Vector3(-x1, -y1, z1), new Vector3(x1, -y1, z1),
            },
            triangles = new[] { 0, 1, 4, 1, 5, 4, 1, 2, 5, 2, 6, 5, 2, 3, 6, 3, 7, 6, 3, 0, 7, 0, 4, 7 },
        };
        mesh.RecalculateNormals();
        made.Add(mesh);
        Show("recess", mesh, tv, new Vector3(0f, p.FaceY, p.FaceZ), dark);
    }

    // The screen lights what is in front of it and beside it; a far lamp of the room's own gives the set its shape and its shadow (soft: that
    // keyword too is part of the warmed pipelines).
    void Lights()
    {
        var face = new Vector3(0f, Plan.FaceY, Plan.FaceZ);
        screen = Lamp("screen light", tv, face + Vector3.forward * .06f, Vector3.forward, 4.5f, 165f, 70f);
        near = Lamp("screen on its bezel", tv, face + Vector3.forward * .13f, Vector3.forward, .55f, 0f, 0f);
        var mid = Plan.Tv.At + new Vector3(0f, Plan.FaceY, 0f);
        lamp = Lamp("room's lamp", root, mid + new Vector3(1.15f, 1.35f, .95f), new Vector3(-1.15f, -1.45f, -1.05f), 6f, 62f, 20f);
        lamp.shadows = LightShadows.Soft;
        back = Lamp("light behind the set", root, mid + new Vector3(-1.1f, .85f, -.55f), new Vector3(1.1f, -.75f, .6f), 4f, 70f, 25f);
    }

    // a spot of this cone, or with none a point
    static Light Lamp(string name, Transform parent, Vector3 at, Vector3 toward, float range, float outer, float inner)
    {
        var go = new GameObject("caught tv " + name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = at;
        go.transform.localRotation = Quaternion.LookRotation(toward);
        var l = go.AddComponent<Light>();
        l.type = outer > 0f ? LightType.Spot : LightType.Point;
        if (outer > 0f) { l.spotAngle = outer; l.innerSpotAngle = inner; }
        l.range = range;
        l.color = Color.white;
        l.intensity = 0f;
        l.shadows = LightShadows.None;
        go.AddComponent<UniversalAdditionalLightData>();
        return l;
    }

    void Eye()
    {
        var go = new GameObject("caught tv camera");
        go.transform.SetParent(root, false);
        cam = go.AddComponent<Camera>();
        cam.enabled = false;
        cam.cameraType = CameraType.Reflection;
        cam.cullingMask = 1 << FrontRoomsCaughtTv.Layer;
        cam.clearFlags = CameraClearFlags.SolidColor;
        cam.backgroundColor = Color.black;
        cam.nearClipPlane = .02f;
        cam.farClipPlane = 14f;
        cam.useOcclusionCulling = false;
        cam.allowHDR = true;
        cam.allowMSAA = true;
        var d = go.AddComponent<UniversalAdditionalCameraData>();
        d.renderPostProcessing = false;
        d.antialiasing = AntialiasingMode.None;
        d.renderShadows = true;
        d.requiresColorOption = CameraOverrideOption.Off;
        d.requiresDepthOption = CameraOverrideOption.Off;
        d.stopNaN = false;
        d.dithering = false;
        d.allowXRRendering = false;
    }

    // ---------------------------------------------------------------- the frame's shape

    /// <summary>The window changed: a new Out and the framing for the new shape. False when it could not.</summary>
    internal bool Resize(Vector2Int frame)
    {
        var n = 1;
        while ((long)(frame.x / n) * (frame.y / n) > MaxPixels) n++;
        var d = new RenderTextureDescriptor(Mathf.Max(16, frame.x / n), Mathf.Max(16, frame.y / n), GraphicsFormat.B10G11R11_UFloatPack32,
            SystemInfo.GetGraphicsFormat(DefaultFormat.DepthStencil)) { msaaSamples = 4 };
        var target = new RenderTexture(d) { name = "caught tv stage", filterMode = FilterMode.Bilinear, wrapMode = TextureWrapMode.Clamp };
        if (!target.Create()) { Free(target); return false; }
        Release();
        Out = target;
        aspect = Mathf.Max(1, frame.x) / (float)Mathf.Max(1, frame.y);
        return true;
    }

    // a frame narrower than the glass: the wide frame must be taller still, or the glass's sides would have no picture
    float Spare(float shape) { return Mathf.Max(1f, Plan.FaceAspect / shape); }

    // ---------------------------------------------------------------- one frame

    static float Smoother(float t) { t = Mathf.Clamp01(t); return t * t * t * (t * (t * 6f - 15f) + 10f); }
    static float Cue(float t, float at, float dur) { return Smoother((t - at) / dur); }

    // The glass's height in heights of a 16:9 frame. The camera's distance eases in and out (smoothstep; the size on screen is 1 / distance):
    // slow to start, quickest while the rim and the set come in, long and soft to land. Then a creep, the same to the eye for the first
    // seconds, that dies out: the words on C's glass must not shrink for ever.
    float Size(float from, float t)
    {
        var p = Plan;
        if (Still) return p.G1;
        var u = Mathf.Clamp01((t - p.DollyAt) / p.Dolly);
        var rest = Mathf.Max(0f, t - p.DollyAt - p.Dolly * .8f);
        var crept = p.Creep * CreepEnd * (1f - Mathf.Exp(-rest * rest / (rest + 1f) / CreepEnd));
        return from / (1f + (from / p.G1 - 1f) * u * u * (3f - 2f * u)) * Mathf.Exp(-crept);
    }

    /// <summary>One frame into Out. since = the director's clock; wide = the wide frame (sRGB, the frame's own aspect, mips).</summary>
    internal void Shoot(float since, Texture wide)
    {
        if (cam == null || Out == null || wide == null) return;
        if (!shot) { shot = true; heldAspect = aspect; heldFirst = Plan.First(aspect); }
        var p = Plan;
        var t = Still ? Settled : since;

        // Round the set (its own axes: +Z out of the glass, +X the viewer's left), then turned so that the glass ends where the words leave
        // it room.
        float taller = p.Taller(aspect), from = p.First(aspect) * taller, size = Size(from, t);
        var arc = Smoother(((t - p.DollyAt) / p.Dolly - p.ArcFrom) / (1f - p.ArcFrom));
        var centre = new Vector3(0f, p.FaceY, p.FaceZ);
        var pos = tv.TransformPoint(centre + Quaternion.Euler(-p.Elevation * arc, -p.Azimuth * arc, 0f) * Vector3.forward * (p.HalfH / (Tan * size)));
        var look = Quaternion.LookRotation(tv.TransformPoint(centre) - pos, Vector3.Slerp(tv.up, Vector3.up, arc));
        var turn = Quaternion.Euler(Mathf.Atan(p.EndAt.y * arc * 2f * Tan) * Mathf.Rad2Deg, Mathf.Atan(-p.EndAt.x * arc * 2f * Tan) * Mathf.Rad2Deg, 0f);
        cam.transform.SetPositionAndRotation(pos, look * turn);
        cam.aspect = aspect;
        cam.fieldOfView = 2f * Mathf.Atan(Tan * taller) * Mathf.Rad2Deg;

        var swell = Mathf.Lerp(StartTube, 1f, Cue(t, p.BulgeAt, p.BulgeDur));
        var grey = Mathf.Lerp(StartTube, 1f, Cue(t, p.GreyAt, p.GreyDur));
        var edge = Cue(t, p.EdgeAt, p.EdgeDur);
        sag = new Vector2(p.SagX, p.SagY) * swell;
        Snow(since, t);
        glass.SetTexture(PicId, wide);
        if (OnGlass != null) glass.SetTexture(TextId, OnGlass);
        glass.SetVector(AId, new Vector4(swell, p.SagX, p.SagY, heldFirst));
        glass.SetVector(BId, new Vector4(p.HalfW, p.HalfH, heldAspect, 0f));
        glass.SetVector(CId, new Vector4(p.Grey * grey, p.Vig * Cue(t, p.VigAt, p.VigDur), p.Refl * Cue(t, p.ReflAt, p.ReflDur), Mathf.Lerp(1f, p.SigEnd, Cue(t, p.SigAt, p.SigDur))));
        glass.SetVector(DId, new Vector4(Steady ? 0f : p.Snow, Cue(t, p.SnowAt, p.SnowDur), 1f - Cue(t, p.StripeAt, p.StripeDur), p.Lost));
        glass.SetVector(EId, new Vector4(p.Corner, p.Bow, p.Margin, p.Rim * edge));
        glass.SetVector(FId, new Vector4(Out.width, Out.height, Steady ? 0f : p.Hum * Cue(t, p.HumAt, p.HumDur), edge));
        // the pane reads the wide frame's middle; its margin's glow is blurred to the films' 48 patches down the picture, whatever the texture
        var spare = Spare(heldAspect);
        glass.SetVector(GId, new Vector4(p.FaceAspect / heldAspect / spare, 1f / spare, Mathf.Max(0f, Mathf.Log(wide.height / spare / 48f, 2f)), OnGlass != null ? 1f : 0f));

        // The screen's light follows the picture's slow level, never its snow (no flicker). The room comes up as the camera backs off, so no
        // edge pops; its lamp is always there.
        var move = Mathf.Log(from / size) / Mathf.Log(from / p.G1);
        var lit = p.Screen * Mathf.Lerp(.75f, 1f, grey) * Mathf.Lerp(.55f, 1f, Smoother(move * 1.4f));
        var room = p.Lamp * Mathf.Lerp(.30f, 1f, Smoother(move * 1.25f));
        screen.intensity = .42f * lit;
        near.intensity = .060f * lit;
        lamp.intensity = .95f * room;
        back.intensity = .70f * room;
        Draw();
    }

    // ---------------------------------------------------------------- the way back

    /// <summary>What the set shows on the way back, and how far it is into a change of channel.</summary>
    internal struct Channel
    {
        internal Texture Now, Old;              // the picture, and the one before it
        internal bool NowWide, OldWide, OldSunk; // a wide frame (its middle lies on the glass) or a whole picture; the catch had sunk by then
        internal float Gain, OldGain;           // their levels
        internal float Change;                  // 0..1 through the change, below 0: none
        internal float Roll, Seed;              // how far the new picture still rolls (of its height); which noise
        internal Texture Number;                // the channel's number, as the words lie on the glass
        internal float NumberSeen;
    }

    /// <summary>How much of its colour the frame has again: the quad shows that much of <see cref="Out"/>'s.</summary>
    internal float Colour { get; private set; }

    /// <summary>One frame of the way back into Out. held = the catch's clock where TRY AGAIN stopped the camera; push = 0..1 of its time back onto the
    /// glass: smoothstep on its distance again, the sideways part first, so it comes in straight. What the catch had laid on goes in reverse: the
    /// mirror and the falloff first, then the swell, the glass's grey and the snow, the colour last.</summary>
    internal void ShootBack(float held, float push, float since, Channel c, float glow)
    {
        if (cam == null || Out == null || c.Now == null) return;
        // C: its words stay on the glass until the first change of channel takes them.
        if (c.Number == null && OnGlass != null) { c.Number = OnGlass; c.NumberSeen = 1f; }
        var p = Plan;
        float taller = p.Taller(aspect), from = p.First(aspect) * taller, start = Size(from, held);
        var size = 1f / Mathf.Lerp(1f / start, 1f / from, push * push * (3f - 2f * push));
        var arc = Smoother(((held - p.DollyAt) / p.Dolly - p.ArcFrom) / (1f - p.ArcFrom)) * (1f - Smoother(push / (1f - p.ArcFrom)));
        var centre = new Vector3(0f, p.FaceY, p.FaceZ);
        var pos = tv.TransformPoint(centre + Quaternion.Euler(-p.Elevation * arc, -p.Azimuth * arc, 0f) * Vector3.forward * (p.HalfH / (Tan * size)));
        var look = Quaternion.LookRotation(tv.TransformPoint(centre) - pos, Vector3.Slerp(tv.up, Vector3.up, arc));
        var turn = Quaternion.Euler(Mathf.Atan(p.EndAt.y * arc * 2f * Tan) * Mathf.Rad2Deg, Mathf.Atan(-p.EndAt.x * arc * 2f * Tan) * Mathf.Rad2Deg, 0f);
        cam.transform.SetPositionAndRotation(pos, look * turn);
        cam.aspect = aspect;
        cam.fieldOfView = 2f * Mathf.Atan(Tan * taller) * Mathf.Rad2Deg;

        float swell = 1f - Cue(push, .48f, .52f), grey = 1f - Cue(push, .50f, .50f), wear = 1f - Cue(push, .50f, .48f), worn = Steady ? 0f : wear;
        Colour = Cue(push, .44f, .50f);
        sag = new Vector2(p.SagX, p.SagY) * swell;
        snow[0] = new Vector4(1f, p.Snow * worn, .08f * wear, Mathf.Repeat(since + 300f, 600f));
        snow[1] = Vector4.zero;
        snow[2] = new Vector4(0f, .15f * wear, 0f, 0f);
        snow[3] = new Vector4(0f, 0f, 0f, .20f * wear);
        snow[4] = new Vector4(Out.height * .5f, 1.5f, 0f, 0f);
        snow[5] = new Vector4(0f, 6f, .007f * worn, 0f);
        snow[6] = new Vector4(.35f, .85f, .6f, .0064f);
        for (var i = 0; i < snow.Length; i++) glass.SetVector(SnowIds[i], snow[i]);
        var whole = new Vector2(p.FaceAspect / aspect / Spare(aspect), 1f / Spare(aspect));   // the share of a wide frame the pane covers
        var sunk = c.OldSunk ? Mathf.Lerp(1f, p.SigEnd, Cue(held, p.SigAt, p.SigDur)) : 1f;
        glass.SetTexture(PicId, c.Now);
        glass.SetTexture(OldId, c.Old != null ? c.Old : c.Now);
        glass.SetVector(BackAId, new Vector4(c.Change, c.Gain, c.OldGain, c.Change < 0f && c.OldSunk && c.NowWide ? 1f : sunk));
        glass.SetVector(BackBId, new Vector4(Colour, 0f, c.Seed, c.Roll));
        glass.SetVector(BackCId, c.OldWide ? new Vector4(whole.x, whole.y) : new Vector4(1f, 1f));
        if (c.Number != null) glass.SetTexture(TextId, c.Number);
        glass.SetVector(AId, new Vector4(swell, p.SagX, p.SagY, p.First(aspect)));
        glass.SetVector(BId, new Vector4(p.HalfW, p.HalfH, aspect, 0f));
        glass.SetVector(CId, new Vector4(p.Grey * grey, p.Vig * (1f - Cue(push, .35f, .55f)), p.Refl * (1f - Cue(push, .25f, .55f)),
            c.NowWide && c.OldSunk ? sunk : 1f));
        glass.SetVector(DId, new Vector4(p.Snow * worn, 1f, 0f, p.Lost));
        glass.SetVector(EId, new Vector4(p.Corner, p.Bow, p.Margin, p.Rim));
        glass.SetVector(FId, new Vector4(Out.width, Out.height, p.Hum * worn, 1f));
        var lines = c.NowWide ? c.Now.height * whole.y : c.Now.height;
        glass.SetVector(GId, new Vector4(c.NowWide ? whole.x : 1f, c.NowWide ? whole.y : 1f, Mathf.Max(0f, Mathf.Log(lines / 48f, 2f)), c.Number != null ? c.NumberSeen : 0f));

        var move = Mathf.Log(from / size) / Mathf.Log(from / p.G1);
        var lit = p.Screen * Mathf.Lerp(.75f, 1f, grey) * Mathf.Lerp(.55f, 1f, Smoother(move * 1.4f)) * glow;
        var room = p.Lamp * Mathf.Lerp(.30f, 1f, Smoother(move * 1.25f));
        screen.intensity = .42f * lit;
        near.intensity = .060f * lit;
        lamp.intensity = .95f * room;
        back.intensity = .70f * room;
        Draw();
    }

    // The old set's faults on the picture: the warning look's own when it was there (it had eased them in already), else the same values,
    // eased in over the first half second, since the frame before the catch had none.
    void Snow(float since, float t)
    {
        if (StartSnow != null) Array.Copy(StartSnow, snow, snow.Length);
        else
        {
            var ease = Smoother(t / .5f);
            snow[0] = new Vector4(1f, Plan.Snow * ease, .08f * ease, 0f);   // grey, snow, fade, time
            snow[1] = Vector4.zero;
            snow[2] = new Vector4(0f, .15f, 0f, 0f);                        // no scan lines (the stripes are the one pattern), the corners
            snow[3] = new Vector4(0f, 0f, 0f, .20f);                        // the set's gain
            snow[4] = new Vector4(Out.height * .5f, 1.5f, 0f, 0f);          // rows of two pixels, cells of three
            snow[5] = new Vector4(.010f * ease, 6f, .007f * ease, 0f);      // the stripes and their period, the bend, still in the middle
            snow[6] = new Vector4(.35f, .85f, .6f, .0064f);
        }
        if (Steady) { snow[0].y = snow[1].y = snow[2].x = snow[5].x = snow[5].z = 0f; }
        snow[0].w = Mathf.Repeat(snow[0].w + since, 600f);                  // every wave of the glass comes round in 600 s
        for (var i = 0; i < snow.Length; i++) glass.SetVector(SnowIds[i], snow[i]);
    }

    void Draw()
    {
        var mode = RenderSettings.ambientMode;
        var probe = RenderSettings.ambientProbe;
        var arrows = Shader.GetGlobalVector(ArrowsId);
        float fog = RenderSettings.fogDensity, mirror = RenderSettings.reflectionIntensity, pools = Shader.GetGlobalFloat(PoolsId);
        try
        {
            // Custom is the mode in which a probe set from code holds, and it leaves the map's own three colours alone (FrontRoomsZoneLook)
            var dim = new SphericalHarmonicsL2();
            dim.AddAmbientLight(new Color(.006f, .006f, .006f).linear);
            RenderSettings.ambientMode = AmbientMode.Custom;
            RenderSettings.ambientProbe = dim;
            RenderSettings.reflectionIntensity = .05f;
            RenderSettings.fogDensity = 0f;
            Shader.SetGlobalVector(ArrowsId, Vector4.zero);
            Shader.SetGlobalFloat(PoolsId, 0f);
            request.destination = Out;
            RenderPipeline.SubmitRenderRequest(cam, request);
        }
        finally
        {
            RenderSettings.ambientMode = mode;
            RenderSettings.ambientProbe = probe;
            RenderSettings.reflectionIntensity = mirror;
            RenderSettings.fogDensity = fog;
            Shader.SetGlobalVector(ArrowsId, arrows);
            Shader.SetGlobalFloat(PoolsId, pools);
        }
    }

    /// <summary>C: where a point of the words' texture (0..1, y up) stands in the frame now (0..1, y up).</summary>
    internal Vector2 FromGlass(Vector2 uv)
    {
        if (cam == null) return uv;
        // as the glass shader lays the words on the swollen glass
        float x = (uv.x * 2f - 1f) / .75f, y = uv.y * 2f - 1f;
        var p = tv.TransformPoint(new Vector3(-x * Plan.HalfW, Plan.FaceY + y * Plan.HalfH, Plan.FaceZ + sag.x * (1f - x * x) + sag.y * (1f - y * y)));
        var c = cam.projectionMatrix * cam.worldToCameraMatrix * new Vector4(p.x, p.y, p.z, 1f);
        return new Vector2(.5f + .5f * c.x / c.w, .5f + .5f * c.y / c.w);
    }

    // ---------------------------------------------------------------- before and after

    /// <summary>Builds one set, draws it once, small and unseen, and throws it away, so its pipelines exist. False when it could not.</summary>
    internal static bool Warm(FrontRoomsCaughtTvSet set)
    {
        var stage = Build(null, FrontRoomsCaughtTvPlan.For(set), new Vector2Int(256, 144));
        if (stage == null) return false;
        try
        {
            stage.Still = true;                             // the whole set in view; a target's size is no part of a pipeline's key
            stage.Shoot(0f, Texture2D.grayTexture);
        }
        finally { stage.Dispose(); }
        return true;
    }

    internal void Dispose()
    {
        Release();
        if (root != null)
        {
            root.gameObject.SetActive(false);               // gone for what still draws in this frame
            Free(root.gameObject);
        }
        foreach (var o in made) Free(o);
        made.Clear();
    }

    void Release()
    {
        if (Out == null) return;
        Out.Release();
        Free(Out);
        Out = null;
    }

    static void Free(Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) Object.Destroy(o);
        else Object.DestroyImmediate(o);
    }
}
