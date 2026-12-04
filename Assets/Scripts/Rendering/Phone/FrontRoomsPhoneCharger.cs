using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The charging set in the world (player_phone.md section 6; game visual): docked at an outlet, the transformer in the
/// receptacle, the lead down the wall and along the floor to the cradle, the phone standing in the cradle.
/// Who docks, where and when (the input, the outlet, the charge numbers) is the interaction and level lines' part: their
/// core (CONTRACT.md) says Docked, DockPoint, DockNormal and Charge01, and FrontRoomsPhoneBody calls <see cref="Dock"/>,
/// <see cref="SetCharge"/> and <see cref="Undock"/> from them. The docked phone's screen is a
/// <see cref="FrontRoomsPhoneLcd"/> like the one in hand; it shows the core's docked picture (FrontRoomsPhoneView.DockedScreen:
/// one upright battery, eight segments filling while it charges, no words; its graphics are the information-design
/// line's), or the same layout drawn here until the core lands, so nobody has to grab the phone to look.
/// Nothing here senses or varies with the Relay (rule 11): the two lamps follow the charge only, steady, never blinking:
/// red while the pack charges fast (to about three quarters), green from the switch to slow and at full (the narrative
/// line's 97 section 1.6, the tutorial line's 40 PH7; the period's rapid NiCd chargers).
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsPhoneCharger : MonoBehaviour
{
    public const string CradleModel = "Kit_PhoneCradle";
    public const string TransformerModel = "Kit_PhoneTransformer";
    /// <summary>The set as found (the pick-up): the empty cradle, the transformer beside it, the lead coiled.</summary>
    public const string SetModel = "Kit_PhoneChargeSet";

    public enum Lamp { Off, Fast, Slow }

    /// <summary>The charge at which the pack switches from fast to slow (the core's 0 -> 75 % in 18 s, then 60 s to full).</summary>
    public const float FastUntil = .75f;

    /// <summary>Where the cradle stands: metres out from the wall, and to the side of the outlet (the lead drops beside it).</summary>
    public static float CradleOut = .24f, CradleSide = .13f;
    const float LeadRadius = .0018f;
    const int LeadSides = 8;

    public FrontRoomsPhoneLcd Lcd { get; private set; }
    public Lamp CurrentLamp { get; private set; }
    public Transform Phone { get; private set; }
    public Transform Cradle { get; private set; }
    public Transform Transformer { get; private set; }

    readonly List<Renderer> lampRenderers = new List<Renderer>();
    Material redOff, greenOff, redOn, greenOn;
    Mesh leadMesh;
    Texture2D chargePicture;
    int chargeShown = -1;

    /// <summary>
    /// Docks the set: <paramref name="receptacleFace"/> is the world centre of the receptacle's face the blades go into
    /// (an outlet kit's anchor face_top or face_bottom), <paramref name="outletRotation"/> the outlet's rotation (its +Z out
    /// of the wall, its roll included: a receptacle mounted sideways takes the transformer sideways).
    /// </summary>
    public static FrontRoomsPhoneCharger Dock(Vector3 receptacleFace, Quaternion outletRotation,
        string phoneModel = FrontRoomsPhoneBody.ModelName, Transform parent = null)
    {
        var go = new GameObject("Phone charging set (docked)");
        if (parent != null) go.transform.SetParent(parent, false);
        var charger = go.AddComponent<FrontRoomsPhoneCharger>();
        charger.Build(receptacleFace, outletRotation, phoneModel);
        return charger;
    }

    /// <summary>Takes phone, cradle, transformer and lead away at once (section 6, grabbing).</summary>
    public void Undock()
    {
        Destroy(gameObject);
    }

    public void SetLamp(Lamp lamp)
    {
        CurrentLamp = lamp;
        foreach (var r in lampRenderers)
        {
            if (r == null) continue;
            var mats = r.sharedMaterials;
            for (var i = 0; i < mats.Length; i++)
            {
                var m = mats[i];
                if (m == null) continue;
                if (m == redOff || m == redOn) mats[i] = lamp == Lamp.Fast && redOn != null ? redOn : redOff;
                else if (m == greenOff || m == greenOn) mats[i] = lamp == Lamp.Slow && greenOn != null ? greenOn : greenOff;
            }
            r.sharedMaterials = mats;
        }
    }

    void Build(Vector3 face, Quaternion outletRotation, string phoneModel)
    {
        var outDir = Vector3.ProjectOnPlane(outletRotation * Vector3.forward, Vector3.up);
        if (outDir.sqrMagnitude < 1e-4f) outDir = Vector3.forward;
        outDir.Normalize();
        var stand = Quaternion.LookRotation(outDir, Vector3.up);
        var side = stand * Vector3.right;

        Transformer = Spawn(TransformerModel, face, outletRotation);

        // The cradle on the floor in front of the wall, beside the outlet.
        var probe = face + outDir * CradleOut + side * CradleSide;
        var floorY = face.y - .31f;
        RaycastHit hit;
        if (Physics.Raycast(probe + Vector3.up * .05f, Vector3.down, out hit, 3f, ~0, QueryTriggerInteraction.Ignore)) floorY = hit.point.y;
        var cradleAt = new Vector3(probe.x, floorY, probe.z);
        Cradle = Spawn(CradleModel, cradleAt, stand);

        // The phone in the cradle's seat.
        var cradleInfo = FrontRoomsKitLibrary.GetInfo(CradleModel);
        Vector3 seat, seatUp, seatFront;
        if (cradleInfo != null && cradleInfo.TryAnchor("seat", out seat) && cradleInfo.TryAnchor("seat_up", out seatUp)
            && cradleInfo.TryAnchor("seat_front", out seatFront) && Cradle != null)
        {
            var up = Cradle.TransformDirection(seatUp - seat).normalized;
            var fwd = Cradle.TransformDirection(seatFront - seat).normalized;
            Phone = Spawn(phoneModel, Cradle.TransformPoint(seat), Quaternion.LookRotation(fwd, up));
            if (Phone != null) Lcd = FrontRoomsPhoneLcd.Attach(Phone.gameObject, FrontRoomsKitLibrary.GetInfo(phoneModel));
        }

        BuildLead(floorY, outDir, side);
        BindLamps();
        SetCharge(0f);
    }

    /// <summary>The pack's charge (0..1) and the docked screen. The lamps: red below FastUntil, green from it. The screen:
    /// <paramref name="screen"/>, the core's own picture (FrontRoomsPhoneView.DockedScreen: dark on a light field, any
    /// size up to the panel's dots), placed at the largest whole scale in the panel's middle, its ink read by brightness
    /// against its own field (texel 0, 0) so the graphic line can restyle it freely; without it, the same picture drawn
    /// here (the core's layout: one upright battery, eight segments, the first at the bottom).</summary>
    public void SetCharge(float charge01, Texture2D screen = null)
    {
        charge01 = Mathf.Clamp01(charge01);
        var lamp = charge01 < FastUntil ? Lamp.Fast : Lamp.Slow;
        if (lamp != CurrentLamp || lampRenderers.Count > 0 && chargeShown < 0) SetLamp(lamp);
        if (Lcd == null) return;
        if (screen != null && screen.isReadable && ShowScreen(screen)) return;
        var segments = Mathf.CeilToInt(charge01 * 8f - 1e-4f);
        if (segments == chargeShown) return;
        chargeShown = segments;
        sourceHash = 0;
        DrawCharge(segments);
    }

    // The core layout's size (FrontRoomsPhoneView.DockedScreen): 48 x 80 texels, y up.
    const int DockW = 48, DockH = 80;
    int sourceHash;

    bool ShowScreen(Texture2D source)
    {
        int sw = source.width, sh = source.height;
        if (sw < 4 || sh < 4 || source.format != TextureFormat.RGBA32) return false;
        var data = source.GetPixelData<Color32>(0);
        if (data.Length < sw * sh) return false;
        var hash = 17;
        unchecked
        {
            hash = hash * 31 + sw;
            hash = hash * 31 + sh;
            for (var i = 0; i < sw * sh; i++)
            {
                var c = data[i];
                hash = hash * 16777619 ^ (c.r | c.g << 8 | c.b << 16);
            }
        }
        if (hash == sourceHash && hash != 0) return true;
        sourceHash = hash;
        chargeShown = -1;
        var ink = new float[sw * sh];
        var field = Luma(data[0]);
        var darkest = field;
        for (var i = 0; i < sw * sh; i++) darkest = Mathf.Min(darkest, Luma(data[i]));
        var span = field - darkest;
        for (var i = 0; i < sw * sh; i++) ink[i] = span > .03f ? Mathf.Clamp01((field - Luma(data[i])) / span) : 0f;
        Blit(ink, sw, sh);
        return true;
    }

    static float Luma(Color32 c) => (.2126f * c.r + .7152f * c.g + .0722f * c.b) / 255f;

    // The fallback: the core's layout drawn here (its DrawDockedScreen, texels y up): the case 26 x 62 with a 2-texel wall
    // at x 11..36, y 7..68, its nub 12 x 4 on top, eight segments 18 x 5, 2 apart, the first at the bottom; unlit
    // segments a faint ghost (no words, no blinking).
    void DrawCharge(int segments)
    {
        var ink = new float[DockW * DockH];
        for (var y = 7; y <= 68; y++)
            for (var x = 11; x <= 36; x++)
                if (x <= 12 || x >= 35 || y <= 8 || y >= 67) ink[x + y * DockW] = 1f;
        for (var y = 69; y <= 72; y++)
            for (var x = 18; x <= 29; x++) ink[x + y * DockW] = 1f;
        for (var s = 0; s < 8; s++)
        {
            var y0 = 11 + s * 7;
            for (var y = y0; y < y0 + 5; y++)
                for (var x = 15; x <= 32; x++) ink[x + y * DockW] = s < segments ? 1f : .12f;
        }
        Blit(ink, DockW, DockH);
    }

    // A picture (ink 0..1, y up) onto the panel's dots: the largest whole scale that fits (or a fraction when it is larger
    // than the panel), centred, the rest of the panel blank.
    void Blit(float[] ink, int sw, int sh)
    {
        var dots = Lcd.Dots;
        if (chargePicture == null || chargePicture.width != dots.x || chargePicture.height != dots.y)
        {
            if (chargePicture != null) Destroy(chargePicture);
            chargePicture = new Texture2D(dots.x, dots.y, TextureFormat.R8, false, true)
            {
                name = "FR Phone docked screen",
                filterMode = FilterMode.Point,
                wrapMode = TextureWrapMode.Clamp,
            };
        }
        int w = dots.x, h = dots.y;
        var scale = Mathf.Min(w / (float)sw, h / (float)sh);
        if (scale >= 1f) scale = Mathf.Floor(scale);
        var ox = (w - sw * scale) * .5f;
        var oy = (h - sh * scale) * .5f;
        var px = new byte[w * h];
        for (var y = 0; y < h; y++)
        {
            var sy = Mathf.FloorToInt((y + .5f - oy) / scale);
            if (sy < 0 || sy >= sh) continue;
            for (var x = 0; x < w; x++)
            {
                var sx = Mathf.FloorToInt((x + .5f - ox) / scale);
                if (sx < 0 || sx >= sw) continue;
                px[y * w + x] = (byte)Mathf.RoundToInt(ink[sx + sy * sw] * 255f);
            }
        }
        chargePicture.SetPixelData(px, 0);
        chargePicture.Apply(false, false);
        Lcd.SetContent(chargePicture);
    }

    Transform Spawn(string model, Vector3 position, Quaternion rotation)
    {
        var go = FrontRoomsKitLibrary.Spawn(model, transform, Vector3.zero, Quaternion.identity, null, false, model, false);
        if (go == null) return null;
        go.transform.SetPositionAndRotation(position, rotation);
        return go.transform;
    }

    void BindLamps()
    {
        redOn = Resources.Load<Material>("Surfaces/Prop_LEDRed");
        greenOn = Resources.Load<Material>("Surfaces/Prop_LEDGreen");
        if (Cradle == null) return;
        foreach (var r in Cradle.GetComponentsInChildren<Renderer>(true))
        {
            var found = false;
            foreach (var m in r.sharedMaterials)
            {
                if (m == null) continue;
                if (m.name.StartsWith("Prop_SlideLensRed")) { redOff = m; found = true; }
                else if (m.name.StartsWith("Prop_SlideLensGreen")) { greenOff = m; found = true; }
            }
            if (found) lampRenderers.Add(r);
        }
    }

    // ---------------------------------------------------------------- the lead

    void BuildLead(float floorY, Vector3 outDir, Vector3 side)
    {
        var xfInfo = FrontRoomsKitLibrary.GetInfo(TransformerModel);
        var crInfo = FrontRoomsKitLibrary.GetInfo(CradleModel);
        Vector3 cordOut, cordIn;
        if (Transformer == null || Cradle == null || xfInfo == null || crInfo == null) return;
        if (!xfInfo.TryAnchor("cord_out", out cordOut) || !crInfo.TryAnchor("cord_in", out cordIn)) return;
        var a = Transformer.TransformPoint(cordOut);
        var b = Cradle.TransformPoint(cordIn);
        var lie = floorY + LeadRadius;
        var wallFoot = new Vector3(a.x, lie, a.z) + outDir * .035f;
        var behind = b - Cradle.forward * .06f;
        behind.y = lie;
        var pts = new List<Vector3>
        {
            a,
            a + Vector3.down * .05f + outDir * .004f,
            Vector3.Lerp(a, wallFoot, .55f) + outDir * .012f,
            wallFoot + Vector3.up * .012f,
            wallFoot + outDir * .03f + side * .02f,
            Vector3.Lerp(wallFoot, behind, .5f) + outDir * .02f,
            behind,
            b,
        };
        var path = CatmullRom(pts, 6);
        for (var i = 1; i < path.Count - 1; i++)
            if (path[i].y < lie) path[i] = new Vector3(path[i].x, lie, path[i].z);

        leadMesh = TubeMesh(path, LeadRadius, LeadSides);
        var go = new GameObject("Lead");
        go.transform.SetParent(transform, false);
        go.AddComponent<MeshFilter>().sharedMesh = leadMesh;
        var mr = go.AddComponent<MeshRenderer>();
        mr.sharedMaterial = Resources.Load<Material>("Surfaces/Prop_PlasticBlack");
        mr.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.On;
    }

    static List<Vector3> CatmullRom(List<Vector3> p, int sub)
    {
        var o = new List<Vector3>();
        for (var i = 0; i < p.Count - 1; i++)
        {
            var p0 = p[Mathf.Max(0, i - 1)];
            var p1 = p[i];
            var p2 = p[i + 1];
            var p3 = p[Mathf.Min(p.Count - 1, i + 2)];
            for (var s = 0; s < sub; s++)
            {
                var t = s / (float)sub;
                var t2 = t * t;
                var t3 = t2 * t;
                o.Add(.5f * (2f * p1 + (-p0 + p2) * t + (2f * p0 - 5f * p1 + 4f * p2 - p3) * t2 + (-p0 + 3f * p1 - 3f * p2 + p3) * t3));
            }
        }
        o.Add(p[p.Count - 1]);
        return o;
    }

    /// <summary>A round tube along the path (parallel-transported rings, normals out, uv: around x along in metres).</summary>
    static Mesh TubeMesh(List<Vector3> path, float radius, int sides)
    {
        var n = path.Count;
        var verts = new Vector3[n * (sides + 1)];
        var norms = new Vector3[verts.Length];
        var uvs = new Vector2[verts.Length];
        var tris = new int[(n - 1) * sides * 6];
        var t0 = (path[1] - path[0]).normalized;
        var normal = Vector3.Cross(t0, Mathf.Abs(t0.y) < .9f ? Vector3.up : Vector3.right).normalized;
        var along = 0f;
        for (var i = 0; i < n; i++)
        {
            var tan = i == 0 ? path[1] - path[0] : i == n - 1 ? path[n - 1] - path[n - 2] : path[i + 1] - path[i - 1];
            tan.Normalize();
            normal = Vector3.ProjectOnPlane(normal, tan).normalized;
            var bin = Vector3.Cross(tan, normal);
            if (i > 0) along += Vector3.Distance(path[i], path[i - 1]);
            for (var s = 0; s <= sides; s++)
            {
                var ang = s / (float)sides * Mathf.PI * 2f;
                var d = normal * Mathf.Cos(ang) + bin * Mathf.Sin(ang);
                var k = i * (sides + 1) + s;
                verts[k] = path[i] + d * radius;
                norms[k] = d;
                uvs[k] = new Vector2(s / (float)sides, along);
            }
        }
        var ti = 0;
        for (var i = 0; i < n - 1; i++)
            for (var s = 0; s < sides; s++)
            {
                var a = i * (sides + 1) + s;
                var b = a + sides + 1;
                tris[ti++] = a; tris[ti++] = a + 1; tris[ti++] = b;
                tris[ti++] = b; tris[ti++] = a + 1; tris[ti++] = b + 1;
            }
        var mesh = new Mesh { name = "Phone charger lead" };
        mesh.vertices = verts;
        mesh.normals = norms;
        mesh.uv = uvs;
        mesh.triangles = tris;
        mesh.RecalculateBounds();
        mesh.RecalculateTangents();
        return mesh;
    }

    void Update()
    {
        if (Lcd != null) Lcd.Tick(Time.deltaTime, true);
    }

    void OnDestroy()
    {
        if (leadMesh != null) Destroy(leadMesh);
        if (chargePicture != null) Destroy(chargePicture);
    }
}
