using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The charging set in the world (player_phone.md section 6; game visual): docked at an outlet, the transformer in the
/// receptacle, the lead down the wall and along the floor to the cradle, the phone standing in the cradle.
/// Who docks, where and when (the input, the outlet, the charge numbers) is the interaction and level lines' part: their
/// core (CONTRACT.md) says Docked, DockPoint, DockNormal and Charge01, and FrontRoomsPhoneBody calls <see cref="Dock"/>
/// (at the receptacle <see cref="Receptacle"/> finds for DockPoint), <see cref="SetCharge"/> and <see cref="Undock"/>
/// from them. The docked phone's screen is a
/// <see cref="FrontRoomsPhoneLcd"/> like the one in hand, shading the whole screen itself (no layer in the world): the
/// view's docked mask (FrontRoomsPhoneView.DockedScreen, 144 x 192 dots, PHONE_SCREEN_SPEC.md section 6.7: the strip,
/// then the battery drawn large, eight bars, the charging one rising) with the view's strip, in look A or B by the dock
/// room's lamps. Until the view hands that mask, the battery part of that layout is drawn here from the charge, so nobody
/// has to grab the phone to look (the strip comes only with the view's StripTexture); its graphics are the
/// information-design line's.
/// Nothing here senses or varies with the Relay (rule 11): the two lamps follow the charge only, steady, never blinking:
/// red while the pack charges fast (to about three quarters), green from the switch to slow and at full (the narrative
/// line's 97 section 1.6, the tutorial line's 40 PH7; the period's rapid NiCd chargers).
/// At a stairwell's receptacle (A75, FrontRoomsStairReceptacle) the set takes the stair's finish (<see cref="OwnLights"/>):
/// every FrontRooms/Surface material on it, the lamps' lit and unlit lenses included, its own-lights twin, so the map's
/// lamps that reach through the stair's walls never light it, and every renderer casts shadows, as the receptacle does.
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
    // A lead that leaves the transformer sideways or upward: its strain relief straight out of the foot, then one bend of
    // this radius to straight down (metres).
    const float ReliefLength = .015f, BendRadius = .018f;

    public FrontRoomsPhoneLcd Lcd { get; private set; }
    public Lamp CurrentLamp { get; private set; }
    /// <summary>Nothing on the phone moves for show (the core's FrontRoomsPhoneSettings.MotionOff: REDUCE SCREEN EFFECTS
    /// or REDUCE FLASHING): the charging bar drawn here stands still as an outline (section 6.7).</summary>
    public bool MotionOff;
    public Transform Phone { get; private set; }
    public Transform Cradle { get; private set; }
    public Transform Transformer { get; private set; }
    /// <summary>The set stands at a stairwell's receptacle (FrontRoomsStairReceptacle.OwnsFace) and wears the stair's finish:
    /// own-lights twins and shadows (tools and the harness).</summary>
    public bool OwnLights { get; private set; }

    readonly List<Renderer> lampRenderers = new List<Renderer>();
    Material redOff, greenOff, redOn, greenOn;
    Mesh leadMesh;
    Texture2D chargePicture;

    /// <summary>
    /// Docks the set: <paramref name="receptacleFace"/> is the world centre of the receptacle's face the blades go into
    /// (an outlet kit's anchor face_top or face_bottom), <paramref name="outletRotation"/> the outlet's rotation (its +Z out
    /// of the wall, its roll included: a receptacle mounted sideways takes the transformer sideways). The core's DockPoint
    /// is not that face: <see cref="Receptacle"/> turns it into both.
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

    // A point no planner fixture owns is read as an upright duplex plate (Kit_OutletDuplex: face_top 19.45 mm up and
    // 6.6 mm out from its origin, the dock point 8 mm out); a planner fixture owns a point within MatchMetres of its own.
    const float PlateFaceUp = .01945f, PlateFaceIn = .008f - .0066f, MatchMetres = .01f;

    /// <summary>
    /// The receptacle the core's dock point stands for, and how the transformer goes into it (the core holds DockPoint and
    /// DockNormal only). The point is the level line's FrontRoomsPhoneDocks.FacePoint of the outlet the player used: a
    /// plate's centre 8 mm out, a handy box's front HandyProud out, a floor box's point 10 cm up and 6 cm out. The planner's
    /// fixture whose point it is gives the kit (the one the renderer draws for it: a scorched plate is drawn as the duplex)
    /// and its pose, roll and tilt included, and the blades go into the kit's first
    /// receptacle in the kit's own frame (a wall kit's face_top, a floor box's face_a): so a ground-up duplex takes the
    /// transformer upside down and a sideways one sideways, as a polarised plug goes. The floor box's duplex lies sideways
    /// 31-34 mm off the carpet, so the transformer turns a quarter with it, its body over the other receptacle and clear of
    /// the floor. A stairwell's receptacle (A75) gives its own kit's face_top in its own pose (FrontRoomsStairReceptacle.TryFace:
    /// the galvanized handy box's cover 51.4 mm out). A point nobody owns (a module's registered outlet prop: every station's is
    /// an upright Kit_OutletDuplex) is read as an upright duplex plate: its top receptacle 19.45 mm up and 1.4 mm in.
    /// </summary>
    public static void Receptacle(Vector3 dockPoint, Vector3 dockNormal, out Vector3 face, out Quaternion rotation)
    {
        // a stairwell's receptacle first (asked before the defaults: TryFace always writes its out values); no planner fixture
        // lies within MatchMetres of one (the stairwells' cells are reserved)
        if (FrontRoomsStairReceptacle.TryFace(dockPoint, out face, out rotation)) return;
        var n = dockNormal.sqrMagnitude > 1e-6f ? dockNormal.normalized : Vector3.forward;
        rotation = Quaternion.LookRotation(n, Mathf.Abs(n.y) > .99f ? Vector3.forward : Vector3.up);
        face = dockPoint + rotation * new Vector3(0f, PlateFaceUp, -PlateFaceIn);
        var best = MatchMetres * MatchMetres;
        var sets = FrontRoomsWallFixtureSet.Registry;
        for (var s = 0; s < sets.Count; s++)
        {
            var set = sets[s];
            if (set == null || !set.isActiveAndEnabled) continue;
            var t = set.transform;
            var local = t.InverseTransformPoint(dockPoint);
            var fixtures = set.fixtures;
            for (var i = 0; i < fixtures.Count; i++)
            {
                var x = fixtures[i];
                FrontRoomsPhoneDocks.Kind kind;
                if (!FrontRoomsPhoneDocks.Docks(x.kit, out kind)) continue;
                if ((x.position - local).sqrMagnitude > .25f) continue;
                Vector3 p, pn;
                FrontRoomsPhoneDocks.FacePoint(t.TransformPoint(x.position), t.TransformDirection(x.normal), kind, out p, out pn);
                var d = (p - dockPoint).sqrMagnitude;
                if (d >= best) continue;
                var floor = kind == FrontRoomsPhoneDocks.Kind.Floor;
                // the kit the renderer draws for it (a scorched plate has no kit of its own and is drawn as the duplex)
                var drawn = FrontRoomsWallFixtureRenderer.DrawnKit(x.kit);
                if (drawn == null || drawn.StartsWith("placeholder:", System.StringComparison.Ordinal)) continue;
                var info = FrontRoomsKitLibrary.GetInfo(drawn);
                Vector3 anchor, top;
                if (info == null || !info.TryAnchor(floor ? "face_a" : "face_top", out anchor)) continue;
                var plateH = info.TryAnchor("plate_top", out top) ? 2f * Mathf.Abs(top.y) : .1143f;
                var m = t.localToWorldMatrix * FrontRoomsWallFixtureRenderer.FixtureMatrix(x, plateH);
                best = d;
                face = m.MultiplyPoint3x4(anchor);
                rotation = Quaternion.LookRotation(m.GetColumn(2), m.GetColumn(1));
                if (floor) rotation *= Quaternion.Euler(0f, 0f, 90f);
            }
        }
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
        // A75: at a stairwell's receptacle the set wears the stair's finish (before BindLamps, which then finds the twins)
        OwnLights = FrontRoomsStairReceptacle.OwnsFace(face);
        if (OwnLights) StairFinish();
        BindLamps();
        SetCharge(0f);
    }

    // At a stairwell's receptacle (A75): every slot of every renderer of the set takes its own-lights twin
    // (FrontRoomsStairShell.OwnLightsTwin: only lights under 6 m, the stair's own, reach it; the map's lamps that light through
    // the stair's walls and rise as the far door opens never do), as every kit in the stair; the LCD's own material is not on
    // FrontRooms/Surface and comes back as it is. Every renderer casts shadows under the stair's soft spots, as the receptacle
    // (the kit library leaves pieces under 0.3 m without; the reduced tier's spots cast none).
    void StairFinish()
    {
        foreach (var r in GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            var changed = false;
            for (var i = 0; i < mats.Length; i++)
            {
                var own = FrontRoomsStairShell.OwnLightsTwin(mats[i]);
                if (own == mats[i]) continue;
                mats[i] = own;
                changed = true;
            }
            if (changed) r.sharedMaterials = mats;
            r.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.On;
        }
    }

    /// <summary>The pack's charge (0..1) and the docked screen. The lamps: red below FastUntil, green from it. The
    /// screen: <paramref name="screen"/>, the view's docked mask (R8, 144 x 192 dots or 288 x 384 half-dots, Unity's
    /// orientation, 0 off, any other value on), shaded as it is on the panel's dots with <paramref name="strip"/> (R lit,
    /// G ghost); without it (or a picture of another size, as the contract's first 48 x 80), the spec's layout drawn here
    /// (section 6.7). The view's mask is copied when it changes (Texture.updateCount), as 0 or 1 a dot with mips, so the
    /// panel's far coverage reads it right.</summary>
    public void SetCharge(float charge01, Texture screen = null, Texture strip = null)
    {
        charge01 = Mathf.Clamp01(charge01);
        var lamp = charge01 < FastUntil ? Lamp.Fast : Lamp.Slow;
        if (lamp != CurrentLamp) SetLamp(lamp);
        charge = charge01;
        viewScreen = screen;
        viewStrip = strip;
        Refresh();
    }

    // Section 6.7's timing: the charging bar rises in 4 steps of 0.4 s and repeats.
    const float StepSeconds = .4f;

    float charge;
    Texture viewScreen, viewStrip;
    Texture shownStrip;
    Texture2D copiedFrom;
    uint copiedCount;
    int drawnKey = -1;

    void Refresh()
    {
        if (Lcd == null) return;
        if (CopyMask(viewScreen))
        {
            drawnKey = -1;
            if (shownStrip != viewStrip) Show();
            return;
        }
        // the layout drawn here: bars charged, the charging bar's step (an outline while MotionOff), full
        var full = charge >= 1f - 1e-4f;
        var bars = full ? 8 : Mathf.Clamp(Mathf.FloorToInt(charge * 8f + 1e-4f), 0, 7);
        var steady = MotionOff || Lcd.ReduceEffects;
        var phase = full || steady ? 0 : Mathf.FloorToInt(Time.time / StepSeconds) & 3;
        var key = bars | phase << 4 | (steady ? 1 << 6 : 0) | (full ? 1 << 7 : 0);
        if (key == drawnKey && copiedFrom == null && chargePicture != null)
        {
            if (shownStrip != viewStrip) Show();
            return;
        }
        drawnKey = key;
        copiedFrom = null;
        DrawDocked(bars, phase, full, steady);
    }

    // The view's mask into the panel's own copy: R8, 0 or 255 a dot, mipmapped. False when there is none to copy (no
    // texture, not readable, not R8 or Alpha8, not the grid's size).
    bool CopyMask(Texture source)
    {
        var tex = source as Texture2D;
        if (tex == null || !tex.isReadable) return false;
        if (tex.format != TextureFormat.R8 && tex.format != TextureFormat.Alpha8) return false;
        int w = tex.width, h = tex.height;
        var density = w / 144;
        if (density < 1 || density > 2 || w != 144 * density || h != 192 * density) return false;
        if (tex == copiedFrom && tex.updateCount == copiedCount && chargePicture != null) return true;
        var src = tex.GetPixelData<byte>(0);
        if (src.Length < w * h) return false;
        var px = Buffer(w, h);
        for (var i = 0; i < w * h; i++) px[i] = src[i] != 0 ? (byte)255 : (byte)0;
        copiedFrom = tex;
        copiedCount = tex.updateCount;
        Upload(px, w, h);
        return true;
    }

    // Section 6.7 (W/info_type/phone/lcd_render.py screen_docked), y down from the glass's top: the battery 102 x 30
    // dots from x 19 with a double 1-dot outline, centred under the strip; its nub 4 x 12 on the right; 8 bars 10 x 22 at
    // x 23 + 12k, 2 clear dots to the inner outline on every side (O4.1, 12-04: at 100 the 8th bar met the outline, and
    // a full phone read as seven bars and a thick end). Charged bars solid; the charging bar rising from the bottom in 4
    // steps (5, 11, 16, 22 rows), or an outline, steady, under REDUCE SCREEN EFFECTS; full: all 8 solid, steady. The
    // strip is the view's.
    void DrawDocked(int bars, int phase, bool full, bool steady)
    {
        var dots = Lcd.Dots;
        int w = dots.x, h = dots.y;
        var px = Buffer(w, h);
        System.Array.Clear(px, 0, w * h);
        const int bw = 8 * 12 + 6, bh = 30;
        var bx = (w - bw - 4) / 2;
        var by = 14 + (h - 14 - bh) / 2;
        Frame(px, w, h, bx, by, bw, bh);
        Frame(px, w, h, bx + 1, by + 1, bw - 2, bh - 2);
        Fill(px, w, h, bx + bw, by + 9, 4, 12);
        for (var k = 0; k < 8; k++)
        {
            var sx = bx + 4 + k * 12;
            if (full || k < bars) Fill(px, w, h, sx, by + 4, 10, bh - 8);
            else if (k == bars && steady) Frame(px, w, h, sx, by + 4, 10, bh - 8);
            else if (k == bars)
            {
                var rise = (phase % 4 + 1) * (bh - 8) / 4;
                Fill(px, w, h, sx, by + 4 + (bh - 8) - rise, 10, rise);
            }
        }
        Upload(px, w, h);
    }

    // A box of dots (x, y from the glass's top-left, y down) into a mask with Unity's rows (the bottom row first).
    static void Fill(byte[] px, int w, int h, int x, int y, int bw, int bh)
    {
        for (var yy = Mathf.Max(0, y); yy < Mathf.Min(h, y + bh); yy++)
        {
            var row = (h - 1 - yy) * w;
            for (var xx = Mathf.Max(0, x); xx < Mathf.Min(w, x + bw); xx++) px[row + xx] = 255;
        }
    }

    static void Frame(byte[] px, int w, int h, int x, int y, int bw, int bh)
    {
        Fill(px, w, h, x, y, bw, 1);
        Fill(px, w, h, x, y + bh - 1, bw, 1);
        Fill(px, w, h, x, y, 1, bh);
        Fill(px, w, h, x + bw - 1, y, 1, bh);
    }

    byte[] pixels;

    byte[] Buffer(int w, int h)
    {
        if (pixels == null || pixels.Length != w * h) pixels = new byte[w * h];
        return pixels;
    }

    void Upload(byte[] px, int w, int h)
    {
        if (chargePicture == null || chargePicture.width != w || chargePicture.height != h)
        {
            if (chargePicture != null) Destroy(chargePicture);
            chargePicture = new Texture2D(w, h, TextureFormat.R8, true, true)
            {
                name = "FR Phone docked screen",
                filterMode = FilterMode.Point,
                wrapMode = TextureWrapMode.Clamp,
            };
        }
        chargePicture.SetPixelData(px, 0);
        chargePicture.Apply(true, false);
        Show();
    }

    void Show()
    {
        shownStrip = viewStrip;
        Lcd.SetContent(chargePicture, viewStrip);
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
        // at a stairwell's receptacle the lit lenses are twins too, so SetLamp's swap stays in the stair's finish (the unlit ones,
        // twins already, are found below by the same prefix: a twin's name keeps its source's as a prefix)
        if (OwnLights)
        {
            redOn = FrontRoomsStairShell.OwnLightsTwin(redOn);
            greenOn = FrontRoomsStairShell.OwnLightsTwin(greenOn);
        }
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
        var behind = b - Cradle.forward * .06f;
        behind.y = lie;
        // the strain relief's way out: the transformer's foot (the kit's down) as it stands in the receptacle
        var exit = Transformer.TransformDirection(Vector3.down);
        List<Vector3> pts;
        var centripetal = false;
        if (exit.y < -.7f)
        {
            // hanging (an upright receptacle): down the wall from the foot, then along the floor
            var wallFoot = new Vector3(a.x, lie, a.z) + outDir * .035f;
            pts = new List<Vector3>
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
        }
        else
        {
            // sideways or upside down (a sideways or ground-up receptacle, a floor box's duplex): the strain relief straight
            // out of the foot, one bend from the exit's way to straight down (a half turn outward, over the top, when it
            // leaves upward), then hanging straight down to the floor; never above its exit unless it leaves upward
            var e = exit.normalized;
            var leavesUp = e.y > .3f;
            var r0 = a + e * ReliefLength;
            var toward = Vector3.ProjectOnPlane(leavesUp ? outDir : Vector3.down, e);
            if (toward.sqrMagnitude < 1e-6f) toward = Vector3.ProjectOnPlane(side, e);
            toward.Normalize();
            var turn = leavesUp ? Mathf.PI : Mathf.Acos(Mathf.Clamp(Vector3.Dot(e, Vector3.down), -1f, 1f));
            var centre = r0 + toward * BendRadius;
            var steps = Mathf.Max(2, Mathf.CeilToInt(turn / (30f * Mathf.Deg2Rad)));
            pts = new List<Vector3> { a, r0 };
            for (var k = 1; k <= steps; k++)
            {
                var ang = turn * k / steps;
                pts.Add(centre - toward * (BendRadius * Mathf.Cos(ang)) + e * (BendRadius * Mathf.Sin(ang)));
            }
            var end = pts[pts.Count - 1];
            var foot = new Vector3(end.x, lie, end.z) + outDir * .01f;
            var drop = end + Vector3.down * .03f;
            if (drop.y > foot.y + .05f)
            {
                pts.Add(drop);
                pts.Add(Vector3.Lerp(drop, foot, .5f) + outDir * .004f);
            }
            // onto the floor (a floor box's lead is down there already)
            var lift = Mathf.Min(.012f, (end.y - lie) * .5f);
            if (lift > .002f) pts.Add(foot + Vector3.up * lift);
            pts.Add(foot + outDir * .03f + side * .02f);
            pts.Add(Vector3.Lerp(foot, behind, .5f) + outDir * .02f);
            pts.Add(behind);
            pts.Add(b);
            centripetal = true;
        }
        var path = centripetal ? CatmullRomCentripetal(pts, 6) : CatmullRom(pts, 6);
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

    // Centripetal Catmull-Rom (alpha 0.5; the ends mirrored): where a short segment meets a long one (the bend after the
    // strain relief, then the drop to the floor) it does not overshoot, so the lead never rises off its bend.
    static List<Vector3> CatmullRomCentripetal(List<Vector3> p, int sub)
    {
        var o = new List<Vector3>();
        var n = p.Count;
        for (var i = 0; i < n - 1; i++)
        {
            var p1 = p[i];
            var p2 = p[i + 1];
            var p0 = i > 0 ? p[i - 1] : 2f * p1 - p2;
            var p3 = i + 2 < n ? p[i + 2] : 2f * p2 - p1;
            var t1 = Knot(0f, p0, p1);
            var t2 = Knot(t1, p1, p2);
            var t3 = Knot(t2, p2, p3);
            for (var s = 0; s < sub; s++)
            {
                var t = Mathf.Lerp(t1, t2, s / (float)sub);
                var a1 = Blend(p0, p1, 0f, t1, t);
                var a2 = Blend(p1, p2, t1, t2, t);
                var a3 = Blend(p2, p3, t2, t3, t);
                var b1 = Blend(a1, a2, 0f, t2, t);
                var b2 = Blend(a2, a3, t1, t3, t);
                o.Add(Blend(b1, b2, t1, t2, t));
            }
        }
        o.Add(p[n - 1]);
        return o;
    }

    static float Knot(float t, Vector3 a, Vector3 b)
    {
        return t + Mathf.Max(Mathf.Sqrt(Vector3.Distance(a, b)), 1e-3f);
    }

    static Vector3 Blend(Vector3 a, Vector3 b, float ta, float tb, float t)
    {
        return (tb - t) / (tb - ta) * a + (t - ta) / (tb - ta) * b;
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
        if (Lcd == null) return;
        Refresh();
        Lcd.Tick(Time.deltaTime, true);
    }

    void OnDestroy()
    {
        if (leadMesh != null) Destroy(leadMesh);
        if (chargePicture != null) Destroy(chargePicture);
    }
}
