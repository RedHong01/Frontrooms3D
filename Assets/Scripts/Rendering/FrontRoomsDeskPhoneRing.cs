using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// A desk phone ringing (the 12-17 round; 一楼遭遇's floor-1 set piece places and triggers it, answering is theirs). On a
/// Kit_DeskPhone or Kit_DeskPhone_Corded (the 1990 multi-line key telephone: the Unreal build's model of it,
/// Tools/UnrealMigration/unreal_machines_phone.py on the branch unreal-mapping, and on the phone tier the one of
/// Tools/Blender/frontrooms_kit/assets/desk_phone.py):
///   - the handset rattles in its cradle during each ring burst, as a real handset buzzes on its bell's 20 Hz striker: a fine
///     tremor (about 0.7 mm up, 0.5 degrees of roll, never into the cradle) with a few small hops, in and out over 60 ms;
///   - the set's lamp, the lens beside its window, flashes for the incoming call (a 1990 key system's 60 ipm incoming flash: 0.5 s
///     lit, 0.5 s dark) for the whole call, bursts and silences alike: one small red LED (Prop_LEDRed), far under any flash limit
///     (11 x 3 mm);
///   - the US ringing cadence (Bell System: 2 s ringing, 4 s silent), first burst at once. <see cref="RingBurst"/> and
///     <see cref="AnyRingBurst"/> fire at each burst's start, for the sound layer's bell (nothing plays here; AUDIO_CONTRACT);
///   - the far read (TR14, 教程设计's 12-17 review, P0: "the far phone visibly ringing at 24 m"; the LED is about 0.1 px there):
///     with the lamp's flash, a red glow at the lamp (FrontRooms/LampGlow, additive, on a card turned to each camera) held at
///     FarGlowScreen of that camera's height at any distance (about 0.5 m across at 24 m), faded out nearer than FarGlowNear (the
///     LED alone at hand) and pulled toward the eye by most of its size, so the desk and the wall behind never cut it (whatever
///     stands between still hides it); and a red point light over the phone's user side (FarLightOut in front of the lamp,
///     FarLightLift up, FarLightRange, no shadow) that washes the desk, the wall behind it, the floor, the ceiling and the side
///     walls in the same flash, so a far phone with the Relay standing in front of it still shows as a red flash around its outline
///     (VL599: the first look, a 1.2 m light at the lamp, showed only a hand's width of red beside it); seen from nearer than
///     FarLightNear it softens to FarLightNearShare of its peak (each camera its own), as the glow fades. Like the map's lamps it
///     is not stopped by a wall: a faint red reaches about 1.5 m past the wall behind. REDUCE FLASHING: a soft pulse (a raised
///     cosine over the flash period, never dark) in place of the hard flash. Once a second either way (under the 3 a second
///     limit). <see cref="FarRead"/> off (tools) shows the LED alone. The same on every desk phone that rings (one look, one
///     meaning).
/// The handset is split out of the kit's LOD0 mesh at the first Attach (its own island in the mesh, found around the kit's
/// "handset" anchor; the desk phones import readable for this, FrontRoomsKitImporter), so it moves alone; the base keeps the rest.
/// Past LOD0's 9 m the authored LOD1 shows the phone as it was (still), as the kit always did. A kit whose handset cannot be found
/// keeps its mesh: the lamp still flashes. Game time: a paused world holds the phone (no tremor, the lamp as it is).
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsDeskPhoneRing : MonoBehaviour
{
    /// <summary>Kits this works on (and FrontRoomsKitImporter imports readable).</summary>
    public const string KitPrefix = "Kit_DeskPhone";
    /// <summary>US ringing cadence and the incoming-call flash.</summary>
    public const float RingOnSeconds = 2f, RingOffSeconds = 4f, FlashPeriodSeconds = 1f;
    const float Ease = .06f, TremorUp = .0007f, TremorSide = .00025f, TremorRollDeg = .5f, HopUp = .0016f;
    // the kit's "handset" anchor (Kit_DeskPhone.json)
    static readonly Vector3 HandsetAnchor = new Vector3(.068f, .0766f, .0159f);
#if UNITY_IOS || UNITY_ANDROID || UNITY_WEBGL
    // The phone tier keeps the former model (Assets/PhoneKits, Tools/Blender/frontrooms_kit/assets/desk_phone.py), whose lamp is the top line
    // key's: line key r = 0 at deck u 0.0635, v 0.0215, its cap 4.5 mm over the faceplate; the deck tilted 7.125 degrees, Z0 0.03825; Blender
    // x mirrors to -x.
    // (u 0.0635 + 4 mm toward the keypad, v 0.0215, w 6.5 mm): Blender (u, v cos t - w sin t, Z0 + v sin t + w cos t) -> Unity (-x, z, -y)
    static readonly Vector3 LampCentre = new Vector3(-.0595f, .0474f, -.0205f);
    static readonly Vector2 LampSize = new Vector2(.0032f, .0022f);
    const float DeckTiltDeg = 7.125f;
#else
    // The lens beside the window (unreal_machines_phone.py): deck u -0.0190, v 0.0950, its top 1.4 mm over the deck; the deck 0.04638 high in
    // the middle, tilted atan(0.0275 / 0.2100). 0.3 mm over the lens, by the same turn.
    static readonly Vector3 LampCentre = new Vector3(.0190f, .0604f, -.0940f);
    static readonly Vector2 LampSize = new Vector2(.0110f, .0028f);
    const float DeckTiltDeg = 7.461f;
#endif

    /// <summary>The far read's glow card: its width as a share of the camera's height, at any distance (18 px of 1080).</summary>
    public const float FarGlowScreen = 1f / 60f;
    /// <summary>The glow fades in from x to y metres from the eye: nearer, the LED alone.</summary>
    public static readonly Vector2 FarGlowNear = new Vector2(1.5f, 4f);
    /// <summary>The far read's light: its range (m), its peak intensity, its height over the lamp and its distance out in front
    /// of it, toward the phone's user (m).</summary>
    public const float FarLightRange = 2.6f, FarLightIntensity = .9f, FarLightLift = .6f, FarLightOut = .6f;
    /// <summary>The light seen from x metres of the lamp or nearer is FarLightNearShare of its peak, the whole peak from y metres
    /// (the wash is for the far read; at hand the LED and a softer red carry it).</summary>
    public static readonly Vector2 FarLightNear = new Vector2(3f, 10f);
    public const float FarLightNearShare = .35f;
    /// <summary>REDUCE FLASHING: the soft pulse's floor, as a share of its peak.</summary>
    public const float SoftFloor = .3f;
    /// <summary>Tools: false shows the LED alone (the look before TR14).</summary>
    public static bool FarRead = true;
    const string GlowShaderPath = "Props/Lamps/Shaders/FrontRoomsLampGlow";
    // the glow: LampGlow's gain and patch (a soft disc with a hot core), its least size (m), the pull toward the eye (a share of
    // its size, at most GlowPullMax and half the distance); linear red, the LED's
    const float GlowGain = 2.4f, GlowSigma = .24f, GlowHot = .5f, GlowNearMetres = .03f, GlowPull = .9f, GlowPullMax = .6f;
    static readonly Vector4 GlowRed = new Vector4(1f, .09f, .04f, 1f);
    static readonly Color LightRed = new Color(1f, .09f, .04f);
    static readonly int EmissionId = Shader.PropertyToID("_EmissionColor");
    static Material glowMaterial;
    static bool glowMissing;

    /// <summary>A ring burst began on any phone (the phone, its burst number from 1).</summary>
    public static event Action<FrontRoomsDeskPhoneRing, int> AnyRingBurst;
    /// <summary>A ring burst began on this phone (its number from 1).</summary>
    public event Action<int> RingBurst;

    /// <summary>The phone is ringing (its call is on: bursts and silences).</summary>
    public bool Ringing { get; private set; }
    /// <summary>A burst is sounding now (the first 2 s of each 6 s cycle).</summary>
    public bool Bursting => Ringing && cycle < RingOnSeconds;
    /// <summary>The split handset (null when the kit's handset was not found): the encounter's answer may take it.</summary>
    public Transform Handset => handset;
    /// <summary>Bursts since the call began (kept once it ends, until the next call: the answer's log reads it).</summary>
    public int Bursts { get; private set; }
    /// <summary>The set's lamp is lit now (the flash's lit half; with REDUCE FLASHING the pulse's upper half).</summary>
    public bool LampLit { get; private set; }
    /// <summary>The lamp's level now, 0-1: the far read's glow and light follow it (0 while the phone is quiet).</summary>
    public float LampLevel { get; private set; }

    Transform handset;
    Vector3 handsetRest;
    Quaternion handsetRestRot;
    GameObject lamp;
    float cycle, envelope, noiseT;
    uint rng = 0x51ED270Bu;
    Transform glow;
    MeshRenderer glowRenderer;
    MaterialPropertyBlock glowBlock;
    Light farLight;
    float glowLevel;
    bool hooked;

    static readonly Dictionary<Mesh, Mesh[]> Splits = new Dictionary<Mesh, Mesh[]>();

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        AnyRingBurst = null;
        Splits.Clear();
        FarRead = true;
        glowMissing = false;
    }

    /// <summary>The ring on a desk phone kit (idempotent). Null when it is not a desk phone.</summary>
    public static FrontRoomsDeskPhoneRing Attach(GameObject deskPhoneKit)
    {
        if (deskPhoneKit == null) return null;
        var r = deskPhoneKit.GetComponent<FrontRoomsDeskPhoneRing>();
        if (r != null) return r;
        if (!deskPhoneKit.name.StartsWith(KitPrefix, StringComparison.Ordinal) && deskPhoneKit.GetComponentInChildren<LODGroup>() == null)
            Debug.LogWarning("[FrontRoomsDeskPhoneRing] " + deskPhoneKit.name + " does not look like a desk phone kit; trying anyway.");
        r = deskPhoneKit.AddComponent<FrontRoomsDeskPhoneRing>();
        r.Build();
        return r;
    }

    /// <summary>The call on (the first burst at once) or off (the handset settles, the lamp goes dark).</summary>
    public void Ring(bool on)
    {
        if (on == Ringing) return;
        Ringing = on;
        cycle = 0f;
        if (on) Bursts = 0;
        Hook(on && isActiveAndEnabled);
        ApplyLamp();
        if (on) StartBurst();
    }

    void StartBurst()
    {
        Bursts++;
        var n = Bursts;
        try { RingBurst?.Invoke(n); } catch (Exception e) { Debug.LogException(e); }
        try { AnyRingBurst?.Invoke(this, n); } catch (Exception e) { Debug.LogException(e); }
    }

    void Build()
    {
        var group = GetComponentInChildren<LODGroup>();
        MeshFilter lod0 = null;
        if (group != null)
        {
            var lods = group.GetLODs();
            if (lods.Length > 0)
                foreach (var rr in lods[0].renderers)
                    if (rr != null && rr.TryGetComponent<MeshFilter>(out var mf) && mf.sharedMesh != null) { lod0 = mf; break; }
        }
        if (lod0 == null)
            foreach (var mf in GetComponentsInChildren<MeshFilter>())
                if (mf.sharedMesh != null && mf.sharedMesh.name.Contains("LOD0")) { lod0 = mf; break; }
        MakeLamp();
        MakeFarRead();
        if (lod0 == null || !lod0.sharedMesh.isReadable) { Debug.LogWarning("[FrontRoomsDeskPhoneRing] " + name + ": no readable LOD0 mesh; the handset stays still."); return; }
        var src = lod0.sharedMesh;
        if (!Splits.TryGetValue(src, out var parts) || parts == null || parts[0] == null)
        {
            parts = Split(src, lod0.transform.InverseTransformPoint(transform.TransformPoint(HandsetAnchor)));
            Splits[src] = parts;
        }
        if (parts == null) { Debug.LogWarning("[FrontRoomsDeskPhoneRing] " + name + ": the handset island was not found; it stays still."); return; }
        lod0.sharedMesh = parts[0];
        var renderer = lod0.GetComponent<MeshRenderer>();
        var go = new GameObject("handset (ringing)");
        go.layer = lod0.gameObject.layer;
        handset = go.transform;
        handset.SetParent(lod0.transform, false);
        // the split mesh is centred on its own bounds (see Split): the handset turns about its middle
        handsetRest = HandsetCentre(parts);
        handset.localPosition = handsetRest;
        handsetRestRot = Quaternion.identity;
        go.AddComponent<MeshFilter>().sharedMesh = parts[1];
        var hr = go.AddComponent<MeshRenderer>();
        if (renderer != null)
        {
            hr.sharedMaterials = renderer.sharedMaterials;
            hr.shadowCastingMode = renderer.shadowCastingMode;
            hr.receiveShadows = renderer.receiveShadows;
            hr.lightProbeUsage = renderer.lightProbeUsage;
            hr.reflectionProbeUsage = renderer.reflectionProbeUsage;
            hr.renderingLayerMask = renderer.renderingLayerMask;
        }
        if (group != null)
        {
            var lods = group.GetLODs();
            var list = new List<Renderer>(lods[0].renderers ?? new Renderer[0]) { hr };
            lods[0].renderers = list.ToArray();
            group.SetLODs(lods);
        }
    }

    static readonly Dictionary<Mesh, Vector3> Centres = new Dictionary<Mesh, Vector3>();

    static Vector3 HandsetCentre(Mesh[] parts) => Centres.TryGetValue(parts[1], out var c) ? c : Vector3.zero;

    // The kit's LOD0 split in two: [0] everything but the handset, [1] the handset island(s) re-centred on their bounds (the
    // centre kept in Centres). Islands are vertex sets joined by triangles and by shared positions (0.1 mm), so a UV seam does not
    // cut one; the handset is the biggest island whose bounds (3 mm out) hold the kit's anchor and that is longer than 0.15 m.
    static Mesh[] Split(Mesh src, Vector3 anchor)
    {
        var verts = src.vertices;
        var n = verts.Length;
        var parent = new int[n];
        for (var i = 0; i < n; i++) parent[i] = i;
        var weld = new Dictionary<long, int>(n);
        for (var i = 0; i < n; i++)
        {
            var v = verts[i];
            long key = ((long)Mathf.RoundToInt(v.x * 10000f) & 0x1FFFFF) | (((long)Mathf.RoundToInt(v.y * 10000f) & 0x1FFFFF) << 21)
                | (((long)Mathf.RoundToInt(v.z * 10000f) & 0x1FFFFF) << 42);
            if (weld.TryGetValue(key, out var j)) Union(parent, i, j);
            else weld[key] = i;
        }
        var subs = src.subMeshCount;
        var tris = new int[subs][];
        for (var s = 0; s < subs; s++)
        {
            tris[s] = src.GetTriangles(s);
            var t = tris[s];
            for (var k = 0; k + 2 < t.Length; k += 3) { Union(parent, t[k], t[k + 1]); Union(parent, t[k + 1], t[k + 2]); }
        }
        var min = new Dictionary<int, Vector3>();
        var max = new Dictionary<int, Vector3>();
        var count = new Dictionary<int, int>();
        for (var i = 0; i < n; i++)
        {
            var r = Find(parent, i);
            var v = verts[i];
            if (!min.ContainsKey(r)) { min[r] = v; max[r] = v; count[r] = 0; }
            min[r] = Vector3.Min(min[r], v);
            max[r] = Vector3.Max(max[r], v);
            count[r]++;
        }
        var best = -1;
        var bestCount = 0;
        foreach (var kv in count)
        {
            var lo = min[kv.Key] - Vector3.one * .003f;
            var hi = max[kv.Key] + Vector3.one * .003f;
            var size = max[kv.Key] - min[kv.Key];
            var longest = Mathf.Max(size.x, Mathf.Max(size.y, size.z));
            if (anchor.x < lo.x || anchor.y < lo.y || anchor.z < lo.z || anchor.x > hi.x || anchor.y > hi.y || anchor.z > hi.z) continue;
            if (longest < .15f) continue;
            if (kv.Value > bestCount) { bestCount = kv.Value; best = kv.Key; }
        }
        if (best < 0) return null;
        // What lies wholly within the handset's own bounds (the joint round it, the plug in its end) belongs to it.
        foreach (var root in new List<int>(count.Keys))
        {
            var lo = min[root] - min[best] + Vector3.one * .0005f;
            var hi = max[best] - max[root] + Vector3.one * .0005f;
            if (root != best && Mathf.Min(lo.x, Mathf.Min(lo.y, lo.z)) >= 0f && Mathf.Min(hi.x, Mathf.Min(hi.y, hi.z)) >= 0f) parent[root] = best;
        }
        var centre = (min[best] + max[best]) * .5f;
        var mBase = new Mesh { name = src.name + " (no handset)" };
        var mHand = new Mesh { name = src.name + " (handset)" };
        if (n > 65535) { mBase.indexFormat = IndexFormat.UInt32; mHand.indexFormat = IndexFormat.UInt32; }
        mBase.vertices = verts;
        var moved = new Vector3[n];
        for (var i = 0; i < n; i++) moved[i] = verts[i] - centre;
        mHand.vertices = moved;
        var normals = src.normals;
        var tangents = src.tangents;
        var uv = src.uv;
        var uv2 = src.uv2;
        var colors = src.colors32;
        foreach (var m in new[] { mBase, mHand })
        {
            if (normals != null && normals.Length == n) m.normals = normals;
            if (tangents != null && tangents.Length == n) m.tangents = tangents;
            if (uv != null && uv.Length == n) m.uv = uv;
            if (uv2 != null && uv2.Length == n) m.uv2 = uv2;
            if (colors != null && colors.Length == n) m.colors32 = colors;
            m.subMeshCount = subs;
        }
        var keep = new List<int>();
        var hand = new List<int>();
        for (var s = 0; s < subs; s++)
        {
            keep.Clear();
            hand.Clear();
            var t = tris[s];
            for (var k = 0; k + 2 < t.Length; k += 3)
            {
                var into = Find(parent, t[k]) == best ? hand : keep;
                into.Add(t[k]); into.Add(t[k + 1]); into.Add(t[k + 2]);
            }
            mBase.SetTriangles(keep, s, false);
            mHand.SetTriangles(hand, s, false);
        }
        mBase.RecalculateBounds();
        mHand.RecalculateBounds();
        Centres[mHand] = centre;
        return new[] { mBase, mHand };
    }

    static int Find(int[] p, int i)
    {
        while (p[i] != i) { p[i] = p[p[i]]; i = p[i]; }
        return i;
    }

    static void Union(int[] p, int a, int b)
    {
        a = Find(p, a);
        b = Find(p, b);
        if (a != b) p[a] = b;
    }

    // The set's lamp: a small quad on its lens, tilted with the deck, in the kit's own red LED material.
    void MakeLamp()
    {
        var mat = FrontRoomsSurfaces.TryGet("Prop_LEDRed");
        if (mat == null) return;
        lamp = new GameObject("ringing lamp");
        lamp.transform.SetParent(transform, false);
        lamp.transform.localPosition = LampCentre;
        // the quad faces +Z; the deck's normal leans toward the user (+Z) by the tilt
        var t = DeckTiltDeg * Mathf.Deg2Rad;
        lamp.transform.localRotation = Quaternion.FromToRotation(Vector3.forward, new Vector3(0f, Mathf.Cos(t), Mathf.Sin(t)));
        lamp.transform.localScale = new Vector3(LampSize.x, LampSize.y, 1f);
        lamp.AddComponent<MeshFilter>().sharedMesh = Quad();
        var r = lamp.AddComponent<MeshRenderer>();
        r.sharedMaterial = mat;
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.receiveShadows = false;
        lamp.SetActive(false);
    }

    // The far read (TR14): the glow's card at the lamp (turned and sized for each camera in OnBeginCamera) and the light over it,
    // both off until the call.
    void MakeFarRead()
    {
        if (glowMaterial == null && !glowMissing)
        {
            var shader = Resources.Load<Shader>(GlowShaderPath);
            if (shader == null)
            {
                glowMissing = true;
                Debug.LogWarning("[FrontRoomsDeskPhoneRing] Resources/" + GlowShaderPath + " is missing: no far glow (the light still flashes).");
            }
            else
            {
                glowMaterial = new Material(shader) { name = "FrontRooms desk phone ring glow" };
                glowMaterial.SetFloat("_Gain", GlowGain);
                glowMaterial.SetVector("_Shape", new Vector4(.5f, .5f, GlowSigma, GlowSigma));
                glowMaterial.SetFloat("_Hot", GlowHot);
                glowMaterial.SetVector("_Edge", new Vector4(1f, 1f, 0f, 0f));
                glowMaterial.SetVector(EmissionId, Vector4.zero);
            }
        }
        if (glowMaterial != null)
        {
            var go = new GameObject("ring glow (far read)");
            go.layer = gameObject.layer;
            glow = go.transform;
            glow.SetParent(transform, false);
            glow.localPosition = LampCentre;
            go.AddComponent<MeshFilter>().sharedMesh = Quad();
            glowRenderer = go.AddComponent<MeshRenderer>();
            glowRenderer.sharedMaterial = glowMaterial;
            glowRenderer.shadowCastingMode = ShadowCastingMode.Off;
            glowRenderer.receiveShadows = false;
            glowRenderer.lightProbeUsage = LightProbeUsage.Off;
            glowRenderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
            glowRenderer.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
            glowRenderer.enabled = false;
            glowBlock = new MaterialPropertyBlock();
        }
        var lightGo = new GameObject("ring light (far read)");
        lightGo.layer = gameObject.layer;
        lightGo.transform.SetParent(transform, false);
        lightGo.transform.localPosition = LampCentre + Vector3.up * FarLightLift + Vector3.forward * FarLightOut;
        farLight = lightGo.AddComponent<Light>();
        farLight.type = LightType.Point;
        farLight.color = LightRed;
        farLight.range = FarLightRange;
        farLight.intensity = 0f;
        farLight.shadows = LightShadows.None;
        farLight.enabled = false;
    }

    void Hook(bool on)
    {
        if (on == hooked) return;
        if (on) RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        else RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        hooked = on;
    }

    // The lamp for the call's flash: the LED, and the far read (glow, light) with it. Quiet: all dark.
    void ApplyLamp()
    {
        var level = 0f;
        var floor = 0f;
        if (Ringing)
        {
            var phase = Mathf.Repeat(cycle, FlashPeriodSeconds) / FlashPeriodSeconds;
            if (FrontRoomsSettings.ReduceFlashing)
            {
                floor = SoftFloor;
                level = SoftFloor + (1f - SoftFloor) * (.5f + .5f * Mathf.Cos(2f * Mathf.PI * (phase - .25f)));
            }
            else level = phase < .5f ? 1f : 0f;
        }
        LampLevel = level;
        LampLit = Ringing && level >= (1f + floor) * .5f;
        if (lamp != null && lamp.activeSelf != LampLit) lamp.SetActive(LampLit);
        var far = FarRead ? level : 0f;
        var on = far > .001f;
        if (farLight != null)
        {
            if (farLight.enabled != on) farLight.enabled = on;
            farLight.intensity = FarLightIntensity * far;
        }
        glowLevel = far;
        if (glowRenderer != null && glowRenderer.enabled != on) glowRenderer.enabled = on;
    }

    // Before each camera culls: the light by this eye's distance (FarLightNear); the glow's card faces it, FarGlowScreen of its
    // height wide (GlowNearMetres at least), pulled toward its eye by most of its size, faded out nearer than FarGlowNear.
    void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (camera == null || glowLevel <= .001f) return;
        if (camera.cameraType == CameraType.Preview || camera.cameraType == CameraType.Reflection) return;
        var view = camera.transform;
        var lampAt = transform.TransformPoint(LampCentre);
        var to = view.position - lampAt;
        var d = to.magnitude;
        if (farLight != null && farLight.enabled)
        {
            var t = Mathf.Clamp01((d - FarLightNear.x) / Mathf.Max(1e-3f, FarLightNear.y - FarLightNear.x));
            farLight.intensity = FarLightIntensity * glowLevel * Mathf.Lerp(FarLightNearShare, 1f, t * t * (3f - 2f * t));
        }
        if (glowRenderer == null || !glowRenderer.enabled || d < 1e-3f) return;
        var perHeight = camera.orthographic ? 2f * camera.orthographicSize : 2f * d * Mathf.Tan(.5f * camera.fieldOfView * Mathf.Deg2Rad);
        var size = Mathf.Max(GlowNearMetres, FarGlowScreen * perHeight);
        var pull = Mathf.Min(size * GlowPull, Mathf.Min(GlowPullMax, d * .5f));
        glow.SetPositionAndRotation(lampAt + to * (pull / d), Quaternion.LookRotation(-view.forward, view.up));
        glow.localScale = Vector3.one * (size / Mathf.Max(1e-4f, Mathf.Abs(transform.lossyScale.x)));
        var fade = Mathf.Clamp01((d - FarGlowNear.x) / Mathf.Max(1e-3f, FarGlowNear.y - FarGlowNear.x));
        glowBlock.SetVector(EmissionId, GlowRed * (glowLevel * fade));
        glowRenderer.SetPropertyBlock(glowBlock);
    }

    static Mesh quad;

    static Mesh Quad()
    {
        if (quad != null) return quad;
        quad = new Mesh { name = "FrontRooms desk phone lamp quad" };
        quad.vertices = new[] { new Vector3(-.5f, -.5f, 0f), new Vector3(.5f, -.5f, 0f), new Vector3(.5f, .5f, 0f), new Vector3(-.5f, .5f, 0f) };
        quad.uv = new[] { new Vector2(0f, 0f), new Vector2(1f, 0f), new Vector2(1f, 1f), new Vector2(0f, 1f) };
        // faces +Z in its own frame (seen from +Z the corners run clockwise); MakeLamp turns +Z onto the deck's normal
        quad.triangles = new[] { 0, 1, 2, 0, 2, 3 };
        quad.RecalculateNormals();
        quad.RecalculateBounds();
        return quad;
    }

    float Next01()
    {
        var x = rng;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng = x;
        return (x & 0xFFFFFFu) / 16777216f;
    }

    void Update()
    {
        var dt = Time.deltaTime;
        if (dt <= 0f) return;
        if (Ringing)
        {
            cycle += dt;
            var period = RingOnSeconds + RingOffSeconds;
            if (cycle >= period)
            {
                cycle -= period;
                StartBurst();
            }
        }
        ApplyLamp();
        var target = Bursting ? 1f : 0f;
        envelope = Mathf.MoveTowards(envelope, target, dt / Ease);
        if (handset == null) return;
        if (envelope <= 0f)
        {
            if (handset.localPosition != handsetRest) { handset.localPosition = handsetRest; handset.localRotation = handsetRestRot; }
            return;
        }
        noiseT += dt;
        // a fresh tremor every frame (a buzzing handset reads as jitter at any frame rate), a hop now and then
        var up = Next01() * TremorUp + (Next01() < .04f ? HopUp : 0f);
        var side = (Next01() - .5f) * 2f * TremorSide;
        var roll = (Next01() - .5f) * 2f * TremorRollDeg;
        handset.localPosition = handsetRest + new Vector3(side, up, 0f) * envelope;
        handset.localRotation = handsetRestRot * Quaternion.Euler(0f, 0f, roll * envelope);
    }

    void OnEnable()
    {
        if (Ringing) Hook(true);
    }

    void OnDisable()
    {
        Hook(false);
        if (handset != null) { handset.localPosition = handsetRest; handset.localRotation = handsetRestRot; }
        if (lamp != null) lamp.SetActive(false);
        if (glowRenderer != null) glowRenderer.enabled = false;
        if (farLight != null) farLight.enabled = false;
        LampLit = false;
        LampLevel = 0f;
    }

    void OnDestroy() => Hook(false);
}
