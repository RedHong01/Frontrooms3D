using System;
using System.Collections.Generic;
using System.Reflection;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
#if !(UNITY_WEBGL && !UNITY_EDITOR)
using UnityEngine.Rendering.RenderGraphModule;
using UnityEngine.Rendering.RendererUtils;
#endif

/// <summary>
/// The phone in hand, the HALVERSON VISITOR (Frontrooms3D/Documentation/system_design/player_phone.md, sections 1 and 3:
/// A74 the body; the game-visual line's). It draws the raised phone's body and its lit panel and nothing else. The phone's
/// state, the raise, the battery, the dock and the screen's content belong to the interaction line's core
/// (research/interaction/phone/CONTRACT.md: FrontRoomsPhone, FrontRoomsPhoneView, FrontRoomsPhoneSettings), which this
/// class reads by name (CoreLink) so the two lines land in either order. Nothing here reads input or the Relay (rule 11).
/// - Framing (the two lines' agreement, CONTRACT section 4 and 20_design D6): the content is a screen-space layer drawn at
///   the display's native resolution at the core's ScreenRect (sharp at every render scale, XAG 101 sizes). The body is
///   posed so its active area covers ScreenRect exactly: the face square to the view, no lag, bob or breath, and the raise
///   a slide up from below the frame by (1 - Lift) x the body's top (BodyRect.yMax), which the layer follows. The panel
///   under the layer is the in-world part: the backlight and its tint, the dot grid, the recess and the glass, lit, low,
///   dead and the warning flicker; the layer draws ink only. With no core (lookdev, a build without the phone) the body
///   frames its own rect (PlatformLcdHeight), leans and moves as held, and its panel shows SetContent's picture.
/// - Its own projection. The phone's renderers sit on layer 29 (unnamed; 27 is the structures' proxy layer, 30 the held
///   item, 31 the editor tools' scratch), which no game camera culls (OnBeginCamera clears the bit). While the phone
///   shows, one pass is injected into the view camera's URP renderer from beginCameraRendering, at
///   AfterRenderingTransparents, with its own culling (layer 29 only, through the phone's frustum, no shadow casters, no
///   occlusion), a virtual view (the eye, turned ViewPitch below the view) and a narrow lens-shifted projection. So the
///   screen keeps one size and one place on screen at every field of view and aspect, and the phone keeps one natural
///   perspective (seen from ViewDistance) on every platform. Near and far stay the camera's, so depth stays consistent.
/// - In order: the world dim (a full-screen multiply: the world x WorldDim at full raise, ramped on the raise curve and
///   constant while raised; it never varies with anything else); the depth punch (the held item's shader: the phone's
///   pixels go to the far plane, so no wall ever cuts it); the phone, opaque then transparent, with URP's SSAO term at
///   zero (the AO the world had behind it must not darken it); the camera's matrices back.
/// - Light: the phone stands in the world where the virtual view puts it, ViewDistance in front of the eye and ViewPitch
///   below the view, so the room's own lights, probes and Forward+ clusters light it like everything else. Its cluster
///   lookups use the camera's tiles and depth bins at a point 0.3 m from the eye, where a light that reaches the phone
///   also reaches the eye.
/// - The docked phone: while the core says Docked, the charging set stands at the core's DockPoint
///   (FrontRoomsPhoneCharger), its lamps and its own screen following the core's charge.
/// - WebGL: compiled out like the held item (Supported false). The phone is then drawn by the camera itself, on the
///   Default layer, posed at the distance that gives the same screen height at the camera's field of view.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsPhoneBody : MonoBehaviour
{
    public const int Layer = 29;
    public const int LayerBit = 1 << Layer;
    public const string ModelName = "Kit_Phone_Handset";
    public const string DimShaderName = "Hidden/FrontRooms/PhoneDim";
    /// <summary>The REC handset's active area, width over height (42 x 56 mm, portrait 3 : 4).</summary>
    public const float ScreenAspect = .75f;
    /// <summary>The most the phone stretches across (or narrows) to meet a layout rect off its screen's shape.</summary>
    public const float MaxStretch = 1.12f;

#if UNITY_WEBGL && !UNITY_EDITOR
    public static readonly bool Supported = false;
#else
    public static readonly bool Supported = true;
#endif

    // Start values (player_phone.md section 3; R2). Tools and captures may change the statics.
    public const float RaiseSeconds = .35f;
    /// <summary>The drawn phone's drop (the interaction line's 0.15 s; the player is free at once).</summary>
    public const float LowerSeconds = .15f;
    /// <summary>Metres from the eye to the screen's centre: a phone read at a bent arm.</summary>
    public static float ViewDistance = .28f;
    /// <summary>Degrees below the view at which the phone stands in the world (where its light comes from).</summary>
    public static float ViewPitch = 24f;
    /// <summary>Without a screen-space layer only: the top leans away by this many degrees, a slight roll makes it held.</summary>
    public static float FaceTilt = 9f;
    public static float FaceRoll = 1.2f;
    /// <summary>Without a core: the screen's lower edge, as a share of the view's height from the top.</summary>
    public static float LcdBottomFromTop = .93f;
    /// <summary>The world's brightness at full raise (1 = no dim). Constant while raised.</summary>
    public static float WorldDim = .8f;

    /// <summary>The phone drawn in hand (raised or on its way), or null.</summary>
    public static FrontRoomsPhoneBody Current { get; private set; }

    /// <summary>The camera to draw the phone for in place of the game's own (a capture or lookdev harness that renders
    /// the game camera into a texture); null = the highest-depth active game camera without a target texture.</summary>
    public static Camera CameraOverride;

    /// <summary>Without a core: the screen's height share in place of PlatformLcdHeight; 0 or less = none.</summary>
    public static float LcdHeightOverride;

    /// <summary>Lookdev: frame this rect (pixels of the drawing camera, bottom-left origin) as the core's ScreenRect;
    /// a zero size = none.</summary>
    public static Rect FrameRectOverride;

    /// <summary>Lookdev: pose as when a screen-space layer draws the content (square face, no motion, the raise a slide).</summary>
    public static bool SquareOverride;

    /// <summary>Without a core: the phone-size setting, scaling the screen's height on screen (0.7 to 1.6).</summary>
    public float SizeScale = 1f;
    /// <summary>Lag, bob and breath when not framing a screen-space layer (0 stills them).</summary>
    public float MotionScale = 1f;

    public FrontRoomsPhoneLcd Lcd { get; private set; }
    /// <summary>The charging set while the core says Docked, or null.</summary>
    public FrontRoomsPhoneCharger Charger { get; private set; }
    /// <summary>True from SetRaised(true) until SetRaised(false) (or while the core's Lift is above 0).</summary>
    public bool IsRaised => wantRaised;
    /// <summary>The raise on its eased curve: 0 down (not drawn), 1 up.</summary>
    public float Raise01 => eased;
    public bool Showing => raise > 0f || wantRaised;
    /// <summary>The world's multiplier this frame (1 when down).</summary>
    public float DimNow => dimNow;
    /// <summary>True while the interaction line's core drives the phone and its layer draws the content.</summary>
    public static bool CoreDriven => CoreLink.Bound;

    Transform model;
    Vector3 lcdCentreModel;
    Vector2 lcdSize = new Vector2(.042f, .056f);   // the active area, m (the REC handset's 120 x 160 dots at 0.35 mm)
    float bodyTop = .09f, bodyBottom = -.12f, bodyHalfWidth = .035f;   // rig-local extents, m (from the model)
    readonly List<Renderer> renderers = new List<Renderer>();
    bool wantRaised;
    float raise, eased, dimNow = 1f;
    int poseFrame = -1;
    Camera poseCamera;
    Vector3Int poseKey;
    Quaternion lagRot = Quaternion.identity;
    bool motionInit;
    Vector3 lastEye;
    float bobPhase, bobAmount, breathPhase;
    bool blankSet;

    // The pose of this frame (OnBeginCamera, view camera), read by the pass.
    Matrix4x4 viewMatrix, projMatrix;
    bool poseValid;
    float lcdHeightNow;
#if !(UNITY_WEBGL && !UNITY_EDITOR)
    CullingResults cull;
    Camera cullCamera;
    int cullFrame = -1;
#endif

    /// <summary>Builds the phone in hand (hidden until raised) and makes it Current.</summary>
    public static FrontRoomsPhoneBody Create(string modelName = ModelName)
    {
        var go = new GameObject("FR Phone (in hand)");
        var body = go.AddComponent<FrontRoomsPhoneBody>();
        if (!body.Build(modelName))
        {
            Destroy(go);
            return null;
        }
        return body;
    }

    bool Build(string modelName)
    {
        var instance = FrontRoomsKitLibrary.Spawn(modelName, transform, Vector3.zero, Quaternion.identity, null, false, modelName, false);
        if (instance == null)
        {
            Debug.LogWarning("[FrontRoomsPhoneBody] kit missing: " + modelName);
            return false;
        }
        model = instance.transform;
        var info = FrontRoomsKitLibrary.GetInfo(modelName);
        if (info != null && info.TryAnchor("lcd", out var c)) lcdCentreModel = c;
        if (info != null && info.TryAnchor("lcd_active_tr", out var tr)) lcdSize = new Vector2(Mathf.Abs(tr.x - lcdCentreModel.x) * 2f, Mathf.Abs(tr.y - lcdCentreModel.y) * 2f);
        // The kit's front faces its +Z; in this rig +Z runs from the eye into the screen, so the model turns to face -Z
        // and the screen's centre sits on the rig's origin.
        var turn = Quaternion.Euler(0f, 180f, 0f);
        model.localRotation = turn;
        model.localPosition = -(turn * lcdCentreModel);
        instance.GetComponentsInChildren(true, renderers);
        // The body's extents round the screen's centre (the rig is still at the origin, unrotated): for the slide and
        // for BodyRect.
        var first = true;
        foreach (var r in renderers)
        {
            if (r == null) continue;
            var b = r.bounds;
            if (first) { bodyTop = b.max.y; bodyBottom = b.min.y; bodyHalfWidth = Mathf.Max(-b.min.x, b.max.x); first = false; }
            else
            {
                bodyTop = Mathf.Max(bodyTop, b.max.y);
                bodyBottom = Mathf.Min(bodyBottom, b.min.y);
                bodyHalfWidth = Mathf.Max(bodyHalfWidth, Mathf.Max(-b.min.x, b.max.x));
            }
        }
        foreach (var r in renderers)
        {
            r.gameObject.layer = Supported ? Layer : 0;
            r.shadowCastingMode = ShadowCastingMode.Off;
            r.receiveShadows = true;
            r.allowOcclusionWhenDynamic = false;
            r.lightProbeUsage = LightProbeUsage.BlendProbes;
            r.reflectionProbeUsage = ReflectionProbeUsage.BlendProbes;
        }
        foreach (var lod in instance.GetComponentsInChildren<LODGroup>(true)) lod.ForceLOD(0);
        Lcd = FrontRoomsPhoneLcd.Attach(instance, info);
        SetDrawn(false);
        Current = this;
        if (CoreLink.Bound) CoreLink.SetDrawBezel(false);
        return true;
    }

    /// <summary>Without a core: raise (true) or lower (false). Interruptible: a lower during the raise turns back from
    /// where it is. While the core drives, its Lift wins.</summary>
    public void SetRaised(bool raised, bool instant = false)
    {
        wantRaised = raised;
        if (instant)
        {
            raise = raised ? 1f : 0f;
            eased = raise;
            dimNow = Mathf.Lerp(1f, WorldDim, eased);
        }
        if (raised) Current = this;
    }

    /// <summary>Without a core: the screen's height as a share of the view's height at size 1, per platform. The
    /// interaction line's rule (20_design D7: ten lines at XAG 101 size or 36 % of the view, whichever is larger,
    /// capped by the safe area) gives about these.</summary>
    public static float PlatformLcdHeight()
    {
        if (LcdHeightOverride > 0f) return LcdHeightOverride;
        if (FrontRoomsHandheld.Active) return FrontRoomsHandheld.IsTablet ? .44f : .80f;
        return .36f;
    }

    void OnEnable()
    {
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
    }

    void OnDisable()
    {
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        if (Current == this) Current = null;
    }

    void OnDestroy()
    {
        if (Current == this) Current = null;
        if (Charger != null) Destroy(Charger.gameObject);
        if (CoreLink.Bound) CoreLink.SetDrawBezel(true);
    }

    void Update()
    {
        float dt = Time.deltaTime;
        var core = CoreLink.Bound;
        if (core)
        {
            eased = Mathf.Clamp01(CoreLink.Lift);
            raise = eased;
            wantRaised = eased > 0f;
        }
        else
        {
            float target = wantRaised ? 1f : 0f;
            if (raise < target) raise = Mathf.Min(target, raise + dt / RaiseSeconds);
            else if (raise > target) raise = Mathf.Max(target, raise - dt / LowerSeconds);
            // one curve both ways, so a turn mid-way never jumps: out of the frame fast and settling slow on the way up
            // (ease-out), leaving slow and dropping fast on the way down (ease-in)
            eased = 1f - Cube(1f - raise);
        }
        dimNow = Mathf.Lerp(1f, WorldDim, eased);
        SetDrawn(raise > 0f);
        if (Lcd != null)
        {
            if (core)
            {
                // the layer draws the ink; the panel shows the backlight, the tint, the dots and the glass
                if (!blankSet) { Lcd.SetContent(Texture2D.blackTexture); blankSet = true; }
                Lcd.SetPower(CoreLink.Dead ? FrontRoomsPhoneLcd.Power.Dead
                    : CoreLink.Segments <= 1 ? FrontRoomsPhoneLcd.Power.Low : FrontRoomsPhoneLcd.Power.On);
                Lcd.ReduceEffects = CoreLink.ReduceEffects;
                if (CoreLink.TakeWarning()) Lcd.Warn(CoreLink.SteadyWarning);
            }
            Lcd.Tick(dt, raise > 0f);
        }
        if (core) UpdateDock();
    }

    void UpdateDock()
    {
        var docked = CoreLink.Docked;
        if (docked && Charger == null)
        {
            var normal = CoreLink.DockNormal;
            if (normal.sqrMagnitude < 1e-6f) normal = Vector3.forward;
            Charger = FrontRoomsPhoneCharger.Dock(CoreLink.DockPoint, Quaternion.LookRotation(normal.normalized, Vector3.up), ModelName);
        }
        else if (!docked && Charger != null)
        {
            Charger.Undock();
            Charger = null;
        }
        if (Charger != null)
        {
            // the docked screen is the layer's picture (FrontRoomsPhoneView.DockedScreen), shown on the panel's dots
            Charger.SetCharge(CoreLink.Charge01, CoreLink.DockedScreen);
            if (Charger.Lcd != null)
            {
                Charger.Lcd.ReduceEffects = CoreLink.ReduceEffects;
                Charger.Lcd.SetPower(CoreLink.Dead && CoreLink.Charge01 <= 0f ? FrontRoomsPhoneLcd.Power.Dead : FrontRoomsPhoneLcd.Power.On);
            }
        }
    }

    static float Cube(float x) => x * x * x;

    void SetDrawn(bool on)
    {
        foreach (var r in renderers)
            if (r != null && r.enabled != on) r.enabled = on;
        if (!on) motionInit = false;
    }

    /// <summary>
    /// The screen's four corners on screen, pixels from the bottom-left (bl, br, tr, tl), for touch on the screen. False
    /// while the phone is down.
    /// </summary>
    public bool TryGetScreenCorners(Camera camera, Vector2[] corners)
    {
        if (!poseValid || raise <= 0f || corners == null || corners.Length < 4 || camera == null) return false;
        for (var i = 0; i < 4; i++)
        {
            // the rig's +X is the phone's right and the screen's right: the kit's front faces its +Z with the phone's
            // right on its -X (Blender's +X through the exporter's (-x, z, -y)); the half turn about Y puts it on +X
            var local = new Vector3((i == 1 || i == 2 ? .5f : -.5f) * lcdSize.x, (i >= 2 ? .5f : -.5f) * lcdSize.y, 0f);
            if (!Project(camera, local, out corners[i])) return false;
        }
        return true;
    }

    /// <summary>
    /// The body's box on screen this frame (pixels from the bottom-left, the knob included; it runs off the bottom of
    /// the frame), for the captions to stay clear of. False while the phone is down.
    /// </summary>
    public bool TryGetBodyRect(Camera camera, out Rect rect)
    {
        rect = default;
        if (!poseValid || raise <= 0f || camera == null) return false;
        if (!Project(camera, new Vector3(-bodyHalfWidth, bodyBottom, 0f), out var bl)) return false;
        if (!Project(camera, new Vector3(bodyHalfWidth, bodyTop, 0f), out var tr)) return false;
        rect = Rect.MinMaxRect(Mathf.Min(bl.x, tr.x), Mathf.Min(bl.y, tr.y), Mathf.Max(bl.x, tr.x), Mathf.Max(bl.y, tr.y));
        return true;
    }

    bool Project(Camera camera, Vector3 local, out Vector2 pixel)
    {
        pixel = default;
        var rect = camera.pixelRect;
        var world = transform.TransformPoint(local);
        var clip = projMatrix * viewMatrix * new Vector4(world.x, world.y, world.z, 1f);
        if (clip.w <= 1e-5f) return false;
        pixel = new Vector2(rect.x + (clip.x / clip.w * .5f + .5f) * rect.width, rect.y + (clip.y / clip.w * .5f + .5f) * rect.height);
        return true;
    }

    /// <summary>
    /// A screen point (pixels from the bottom-left) on the phone's screen, as dots from the active area's bottom-left
    /// corner (0..dots). False when the point misses the screen or the phone is down.
    /// </summary>
    public bool ScreenToDots(Camera camera, Vector2 screenPixel, out Vector2 dots)
    {
        dots = default;
        if (!poseValid || raise <= 0f || camera == null || Lcd == null) return false;
        var rect = camera.pixelRect;
        var ndc = new Vector2((screenPixel.x - rect.x) / rect.width * 2f - 1f, (screenPixel.y - rect.y) / rect.height * 2f - 1f);
        var invVp = (projMatrix * viewMatrix).inverse;
        var a = invVp.MultiplyPoint(new Vector3(ndc.x, ndc.y, -1f));
        var b = invVp.MultiplyPoint(new Vector3(ndc.x, ndc.y, 1f));
        var root = transform;
        var plane = new Plane(-root.forward, root.position);
        var ray = new Ray(a, (b - a).normalized);
        if (!plane.Raycast(ray, out var enter)) return false;
        var local = root.InverseTransformPoint(ray.GetPoint(enter));
        var u = (local.x / lcdSize.x) + .5f;
        var v = (local.y / lcdSize.y) + .5f;
        dots = new Vector2(u * Lcd.Dots.x, v * Lcd.Dots.y);
        return u >= 0f && u <= 1f && v >= 0f && v <= 1f;
    }

    static Camera ViewCamera()
    {
        if (CameraOverride != null && CameraOverride.isActiveAndEnabled) return CameraOverride;
        Camera best = null;
        var depth = float.NegativeInfinity;
        var n = Camera.allCamerasCount;
        if (CameraBuffer.Length < n) CameraBuffer = new Camera[Mathf.Max(n, CameraBuffer.Length * 2)];
        n = Camera.GetAllCameras(CameraBuffer);
        for (var i = 0; i < n; i++)
        {
            var c = CameraBuffer[i];
            if (c == null || !c.isActiveAndEnabled || c.targetTexture != null || c.cameraType != CameraType.Game) continue;
            if ((c.cullingMask & 1) == 0) continue;   // a UI-only camera
            if (c.depth > depth) { depth = c.depth; best = c; }
        }
        return best;
    }

    static Camera[] CameraBuffer = new Camera[8];
    static readonly Plane[] Planes = new Plane[6];

    /// <summary>The rect the active area covers on this camera (pixels, bottom-left origin), and whether the body poses
    /// square and still for a screen-space layer.</summary>
    void GetFrame(int pw, int ph, out Rect frame, out bool square)
    {
        square = SquareOverride || CoreLink.Bound;
        if (FrameRectOverride.width > 0f && FrameRectOverride.height > 0f)
        {
            frame = FrameRectOverride;
            return;
        }
        if (CoreLink.Bound && Screen.width > 0 && Screen.height > 0)
        {
            var r = CoreLink.ScreenRect;
            if (r.height > 4f && r.width > 4f)
            {
                var sx = pw / (float)Screen.width;
                var sy = ph / (float)Screen.height;
                frame = new Rect(r.x * sx, r.y * sy, r.width * sx, r.height * sy);
                return;
            }
        }
        var share = Mathf.Clamp(PlatformLcdHeight() * Mathf.Clamp(SizeScale, .7f, 1.6f), .12f, .9f);
        var hh = share * ph;
        var ww = hh * lcdSize.x / Mathf.Max(lcdSize.y, 1e-4f);
        frame = new Rect(pw * .5f - ww * .5f, (1f - LcdBottomFromTop) * ph, ww, hh);
    }

    /// <summary>The virtual view and projection for this frame, and the phone's place in the world under them.</summary>
    /// <param name="dt">The frame's time step for the motion; 0 when the same frame is posed again for another camera
    /// or size (a capture), so the motion is integrated once per frame.</param>
    void Pose(Camera camera, float dt)
    {
        var camT = camera.transform;
        var eye = camT.position;
        var camRot = camT.rotation;
        var pw = Mathf.Max(1, camera.pixelWidth);
        var ph = Mathf.Max(1, camera.pixelHeight);
        var aspect = pw / (float)ph;

        GetFrame(pw, ph, out var frame, out var square);
        // A layout rect off the panel's own shape (the layer widens the screen at large text sizes): the phone stretches
        // across by at most MaxStretch (barely seen), and what that leaves over it takes by growing whole, so the panel
        // always covers the rect (blank panel above and below a wide rect, beside a tall one) and the phone never fattens.
        var lcdAspect = lcdSize.x / Mathf.Max(lcdSize.y, 1e-4f);
        var stretch = square ? Mathf.Clamp(frame.width / Mathf.Max(frame.height, 1f) / lcdAspect, 1f / MaxStretch, MaxStretch) : 1f;
        var coverH = square ? Mathf.Max(frame.height, frame.width / (lcdAspect * stretch)) : frame.height;
        var h = Mathf.Clamp(coverH / ph, .05f, 1.6f);
        lcdHeightNow = h;
        var ndcX = frame.center.x / pw * 2f - 1f;
        var ndcY = frame.center.y / ph * 2f - 1f;
        var t = lcdSize.y / (2f * ViewDistance * h);   // tan of half the vertical field of view
        var fov = 2f * Mathf.Atan(t) * Mathf.Rad2Deg;
        var proj = Matrix4x4.Perspective(fov, aspect, camera.nearClipPlane, camera.farClipPlane);

        var viewRot = camRot * Quaternion.Euler(ViewPitch, 0f, 0f);
        var u = 1f - eased;
        Vector3 posV;
        Quaternion rotV;
        if (square)
        {
            // Registration with the screen-space layer: the face square to the view, still; the raise slides the whole
            // phone, so at Lift L it draws (1 - L) x its top's height above the frame's bottom lower (BodyRect.yMax).
            var topNdc = ndcY + bodyTop / Mathf.Max(lcdSize.y, 1e-4f) * 2f * h;
            var slide = u * (topNdc + 1f);
            proj.m02 = -ndcX;
            proj.m12 = -(ndcY - slide);
            proj.m00 *= stretch;
            posV = new Vector3(0f, 0f, ViewDistance);
            rotV = Quaternion.identity;
            motionInit = false;
        }
        else
        {
            proj.m02 = -ndcX;
            proj.m12 = -ndcY;   // lens shift: the screen's centre to its place (NDC, +1 at the top)

            // Motion (screen-height fractions turned to metres at the phone: the view's height there is 2 * d * t).
            // the game's own camera-motion comfort setting stills it too (FrontRoomsHandheld.ReduceMotion: the OS switch
            // or camera motion at 0 %)
            var motion = FrontRoomsHandheld.ReduceMotion ? 0f : Mathf.Clamp01(MotionScale) * Mathf.Clamp01(FrontRoomsSettings.CameraMotionPercent / 100f);
            var metresPerView = 2f * ViewDistance * t;
            if (!motionInit)
            {
                motionInit = true;
                lagRot = camRot;
                lastEye = eye;
                bobAmount = 0f;
            }
            lagRot = Quaternion.Slerp(lagRot, camRot, 1f - Mathf.Exp(-dt / .07f));
            var lag = (Quaternion.Inverse(camRot) * lagRot).eulerAngles;
            var lagPitch = Mathf.Clamp(Wrap(lag.x) * .5f, -1.5f, 1.5f) * motion;
            var lagYaw = Mathf.Clamp(Wrap(lag.y) * .5f, -1.5f, 1.5f) * motion;
            var step = eye - lastEye;
            step.y = 0f;
            lastEye = eye;
            var stepLen = step.magnitude;
            if (stepLen > 1f) stepLen = 0f;   // a teleport, not a walk
            var speed = dt > 1e-5f ? stepLen / dt : 0f;
            bobAmount = Mathf.Lerp(bobAmount, Mathf.Clamp01(speed / 1.4f), 1f - Mathf.Exp(-dt / .25f));
            bobPhase = Mathf.Repeat(bobPhase + stepLen / .62f * Mathf.PI * 2f, Mathf.PI * 4f);
            breathPhase = Mathf.Repeat(breathPhase + dt * .22f * Mathf.PI * 2f, Mathf.PI * 2f);
            var bobY = (Mathf.Cos(bobPhase) * .0025f * bobAmount + Mathf.Sin(breathPhase) * .001f) * metresPerView * motion;
            var bobX = Mathf.Sin(bobPhase * .5f) * .002f * bobAmount * metresPerView * motion;

            // The raise: up from below the frame, face tilted up while low, settling to the held lean.
            posV = new Vector3(bobX, bobY - .18f * u, ViewDistance - .03f * u);
            rotV = Quaternion.Euler(lagPitch, lagYaw, 0f);
            posV = rotV * posV;
            rotV = rotV * Quaternion.Euler(FaceTilt + 38f * u, 0f, FaceRoll + 4f * u);
        }

        if (Supported)
        {
            transform.SetPositionAndRotation(eye + viewRot * posV, viewRot * rotV);
            viewMatrix = Matrix4x4.Scale(new Vector3(1f, 1f, -1f)) * Matrix4x4.TRS(eye, viewRot, Vector3.one).inverse;
            projMatrix = proj;
        }
        else
        {
            // WebGL: no pass, so the camera draws the phone: put it where the camera's own projection shows the screen
            // at the same height and place (closer than in the rig, so it is posed along the ray through that point).
            var camT2 = Mathf.Tan(camera.fieldOfView * .5f * Mathf.Deg2Rad);
            var dist = lcdSize.y / (2f * camT2 * h);
            var slide = square ? u * (ndcY + bodyTop / Mathf.Max(lcdSize.y, 1e-4f) * 2f * h + 1f) : 0f;
            var dir = new Vector3((ndcX) * camT2 * aspect, (ndcY - slide) * camT2, 1f);
            var at = dir * dist;
            var face = square ? Quaternion.identity : Quaternion.FromToRotation(Vector3.forward, dir.normalized) * Quaternion.Euler(FaceTilt + 38f * u, 0f, FaceRoll);
            var drop = square ? Vector3.zero : new Vector3(0f, -.18f * u * dist / ViewDistance, 0f);
            transform.SetPositionAndRotation(eye + camRot * (at + drop), camRot * face);
            viewMatrix = camera.worldToCameraMatrix;
            projMatrix = camera.projectionMatrix;
        }
        poseValid = true;
    }

    static float Wrap(float a) => a > 180f ? a - 360f : a;

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        var body = Current;
        if (camera == null || camera.cameraType != CameraType.Game) return;
        if (camera.targetTexture != null && camera != CameraOverride) return;
        // no game camera ever draws the phone's layer itself
        if ((camera.cullingMask & LayerBit) != 0) camera.cullingMask &= ~LayerBit;
        if (body == null || !body.isActiveAndEnabled || body.raise <= 0f) return;
        if (camera != ViewCamera()) return;
        // once per frame; again in the same frame (motion held) only for another camera or size, as a capture renders
        var key = new Vector3Int(camera.pixelWidth, camera.pixelHeight, Mathf.RoundToInt(PlatformLcdHeight() * body.SizeScale * 10000f));
        if (body.poseFrame != Time.frameCount || body.poseCamera != camera || body.poseKey != key)
        {
            var dt = body.poseFrame != Time.frameCount ? Time.deltaTime : 0f;
            body.poseFrame = Time.frameCount;
            body.poseCamera = camera;
            body.poseKey = key;
            body.Pose(camera, dt);
        }
#if !(UNITY_WEBGL && !UNITY_EDITOR)
        var data = camera.GetUniversalAdditionalCameraData();
        if (data == null || data.renderType != CameraRenderType.Base) return;
        var renderer = data.scriptableRenderer;
        if (renderer == null) return;
        if (!camera.TryGetCullingParameters(out var p)) return;
        p.cullingMask = (uint)LayerBit;
        p.cullingOptions &= ~(CullingOptions.OcclusionCull | CullingOptions.ShadowCasters);
        var vp = body.projMatrix * body.viewMatrix;
        GeometryUtility.CalculateFrustumPlanes(vp, Planes);
        for (var i = 0; i < 6; i++) p.SetCullingPlane(i, Planes[i]);
        p.cullingPlaneCount = 6;
        p.cullingMatrix = vp;
        body.cull = context.Cull(ref p);
        body.cullCamera = camera;
        body.cullFrame = Time.frameCount;
        if (pass == null)
        {
            var punchShader = Shader.Find(FrontRoomsHeldItem.DepthPunchShaderName);
            var dimShader = Shader.Find(DimShaderName);
            if (punchShader == null || dimShader == null) return;
            pass = new PhonePass(CoreUtils.CreateEngineMaterial(punchShader), CoreUtils.CreateEngineMaterial(dimShader)) { renderPassEvent = RenderPassEvent.AfterRenderingTransparents };
        }
        pass.body = body;
        renderer.EnqueuePass(pass);
#endif
    }

    // ---------------------------------------------------------------- the run

    /// <summary>With the interaction line's core in the build, the body is made at each map run's start and removed at
    /// its end (the core hosts itself the same way). Without it nothing is made (lookdev calls Create).</summary>
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void HookRuns()
    {
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        if (!CoreLink.Present) return;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
    }

    // The run's start hands the map and the Relay; the body reads neither (rule 11).
    static void OnRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        CoreLink.Bind();
        if (Current == null) Create();
    }

    static void OnRunEnded()
    {
        if (Current != null) Destroy(Current.gameObject);
    }

    /// <summary>
    /// The interaction line's phone core, by name (CONTRACT.md sections 2 to 4): FrontRoomsPhone's static ScreenRect,
    /// Lift, Dead, Segments, Docked, Charge01, DockPoint, DockNormal and its LowWarning event;
    /// FrontRoomsPhoneSettings.SteadyWarning and ReduceEffects; FrontRoomsPhoneView.DrawBezel (false while this body
    /// frames the screen) and DockedScreen (the docked phone's picture). Read by reflection so either line lands first; a
    /// missing name leaves its default and logs once.
    /// </summary>
    static class CoreLink
    {
        const BindingFlags Flags = BindingFlags.Public | BindingFlags.Static;
        static bool looked, present, bound, warned;
        static MemberInfo screenRect, lift, dead, segments, docked, charge, dockPoint, dockNormal;
        static MemberInfo steady, reduce, drawBezel, dockedScreen;
        static int warnings;

        public static bool Present { get { Look(); return present; } }
        public static bool Bound => bound;

        static void Look()
        {
            if (looked) return;
            looked = true;
            var asm = typeof(FrontRoomsPhoneBody).Assembly;
            var phone = asm.GetType("FrontRoomsPhone");
            present = phone != null;
            if (!present) return;
            screenRect = Member(phone, "ScreenRect");
            lift = Member(phone, "Lift");
            dead = Member(phone, "Dead");
            segments = Member(phone, "Segments");
            docked = Member(phone, "Docked");
            charge = Member(phone, "Charge01");
            dockPoint = Member(phone, "DockPoint");
            dockNormal = Member(phone, "DockNormal");
            var settings = asm.GetType("FrontRoomsPhoneSettings");
            if (settings != null)
            {
                steady = Member(settings, "SteadyWarning");
                reduce = Member(settings, "ReduceEffects");
            }
            var view = asm.GetType("FrontRoomsPhoneView");
            if (view != null)
            {
                drawBezel = Member(view, "DrawBezel");
                dockedScreen = Member(view, "DockedScreen");
            }
            var ev = phone.GetEvent("LowWarning", Flags);
            if (ev != null)
            {
                try
                {
                    var handler = Delegate.CreateDelegate(ev.EventHandlerType, typeof(CoreLink).GetMethod(nameof(OnLowWarning), BindingFlags.NonPublic | BindingFlags.Static));
                    ev.AddEventHandler(null, handler);
                }
                catch (Exception e) { Missing("LowWarning (" + e.GetType().Name + ")"); }
            }
            else Missing("LowWarning");
        }

        public static void Bind()
        {
            Look();
            bound = present && lift != null && screenRect != null;
        }

        static MemberInfo Member(Type type, string name)
        {
            MemberInfo m = type.GetProperty(name, Flags);
            if (m == null) m = type.GetField(name, Flags);
            if (m == null) Missing(type.Name + "." + name);
            return m;
        }

        static void Missing(string what)
        {
            if (warned) return;
            warned = true;
            Debug.LogWarning("[FrontRoomsPhoneBody] the phone core has no " + what + " (CONTRACT.md); the body uses defaults for it.");
        }

        static object Get(MemberInfo m)
        {
            if (m == null) return null;
            try
            {
                var p = m as PropertyInfo;
                return p != null ? p.GetValue(null) : ((FieldInfo)m).GetValue(null);
            }
            catch (Exception) { return null; }
        }

        static T Read<T>(MemberInfo m, T fallback)
        {
            var v = Get(m);
            return v is T typed ? typed : fallback;
        }

        public static Rect ScreenRect => Read(screenRect, default(Rect));
        public static float Lift => Read(lift, 0f);
        public static bool Dead => Read(dead, false);
        public static int Segments => Read(segments, 8);
        public static bool Docked => Read(docked, false);
        public static float Charge01 => Read(charge, 1f);
        public static Vector3 DockPoint => Read(dockPoint, Vector3.zero);
        public static Vector3 DockNormal => Read(dockNormal, Vector3.forward);
        public static bool SteadyWarning => Read(steady, false) || FrontRoomsSettings.ReduceFlashing;
        // as the core's FrontRoomsPhoneSettings.EffectsOff: REDUCE SCREEN EFFECTS or the game's reduce flashing
        public static bool ReduceEffects => Read(reduce, false) || FrontRoomsSettings.ReduceFlashing;
        public static Texture2D DockedScreen => Read<Texture2D>(dockedScreen, null);

        public static void SetDrawBezel(bool on)
        {
            if (drawBezel == null) return;
            try
            {
                var p = drawBezel as PropertyInfo;
                if (p != null) { if (p.CanWrite) p.SetValue(null, on); }
                else ((FieldInfo)drawBezel).SetValue(null, on);
            }
            catch (Exception) { }
        }

        static void OnLowWarning() { warnings++; }

        /// <summary>True once per LowWarning the core posted since the last call.</summary>
        public static bool TakeWarning()
        {
            if (warnings == 0) return false;
            warnings = 0;
            return true;
        }
    }

#if !(UNITY_WEBGL && !UNITY_EDITOR)
    static PhonePass pass;

    sealed class PhonePass : ScriptableRenderPass
    {
        public FrontRoomsPhoneBody body;
        readonly Material punch, dim;

        static class Tags
        {
            public static readonly ShaderTagId[] Forward = { new ShaderTagId("UniversalForward"), new ShaderTagId("UniversalForwardOnly"), new ShaderTagId("SRPDefaultUnlit") };
            public static readonly List<ShaderTagId> ForwardList = new List<ShaderTagId>(Forward);
        }

        sealed class PassData
        {
            public RendererListHandle punch, opaque, transparent;
            public TextureHandle color;
            public Matrix4x4 view, proj, camView, camProj;
            public float dim;
            public Material dimMaterial;
            public Vector4 aoRestore;
        }

        static readonly int AoParam = Shader.PropertyToID("_AmbientOcclusionParam");
        static readonly int DimId = Shader.PropertyToID("_FR_PhoneDim");
        // URP's SSAO value for this renderer (Intensity 1, DirectLightingStrength 0.35), used only if the global is unset.
        static readonly Vector4 AoFallback = new Vector4(1f, 0f, 0f, .35f);

        public PhonePass(Material punchMaterial, Material dimMaterial)
        {
            punch = punchMaterial;
            dim = dimMaterial;
            profilingSampler = new ProfilingSampler("FR Phone");
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            var resources = frameData.Get<UniversalResourceData>();
            var cameraData = frameData.Get<UniversalCameraData>();
            var renderingData = frameData.Get<UniversalRenderingData>();
            var lightData = frameData.Get<UniversalLightData>();
            if (body == null || body.cullCamera != cameraData.camera || body.cullFrame != Time.frameCount || !body.poseValid) return;
            if (!resources.activeColorTexture.IsValid() || !resources.activeDepthTexture.IsValid()) return;
            using (var builder = renderGraph.AddRasterRenderPass<PassData>("FR Phone", out var data, profilingSampler))
            {
                builder.SetRenderAttachment(resources.activeColorTexture, 0, AccessFlags.ReadWrite);
                builder.SetRenderAttachmentDepth(resources.activeDepthTexture, AccessFlags.ReadWrite);
                var punchDesc = new RendererListDesc(Tags.Forward, body.cull, cameraData.camera)
                {
                    layerMask = LayerBit,
                    renderQueueRange = RenderQueueRange.all,
                    sortingCriteria = SortingCriteria.CommonOpaque,
                    overrideMaterial = punch,
                    overrideMaterialPassIndex = 0,
                };
                data.punch = renderGraph.CreateRendererList(punchDesc);
                builder.UseRendererList(data.punch);
                var drawOpaque = RenderingUtils.CreateDrawingSettings(Tags.ForwardList, renderingData, cameraData, lightData, SortingCriteria.CommonOpaque);
                data.opaque = renderGraph.CreateRendererList(new RendererListParams(body.cull, drawOpaque, new FilteringSettings(RenderQueueRange.opaque, LayerBit)));
                builder.UseRendererList(data.opaque);
                var drawTransparent = RenderingUtils.CreateDrawingSettings(Tags.ForwardList, renderingData, cameraData, lightData, SortingCriteria.CommonTransparent);
                data.transparent = renderGraph.CreateRendererList(new RendererListParams(body.cull, drawTransparent, new FilteringSettings(RenderQueueRange.transparent, LayerBit)));
                builder.UseRendererList(data.transparent);
                data.color = resources.activeColorTexture;
                data.view = body.viewMatrix;
                data.proj = body.projMatrix;
                data.camView = cameraData.GetViewMatrix();
                data.camProj = cameraData.GetProjectionMatrix();
                data.dim = body.dimNow;
                data.dimMaterial = dim;
                var ao = Shader.GetGlobalVector(AoParam);
                data.aoRestore = ao == Vector4.zero ? AoFallback : ao;
                builder.AllowPassCulling(false);
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc((PassData d, RasterGraphContext ctx) =>
                {
                    var cmd = ctx.cmd;
                    if (d.dim < .999f && d.dimMaterial != null)
                    {
                        cmd.SetGlobalFloat(DimId, d.dim);
                        cmd.DrawProcedural(Matrix4x4.identity, d.dimMaterial, 0, MeshTopology.Triangles, 3, 1);
                    }
                    var yFlip = ctx.GetTextureUVOrigin(d.color) == TextureUVOrigin.BottomLeft;
                    RenderingUtils.SetViewAndProjectionMatrices(cmd, d.view, GL.GetGPUProjectionMatrix(d.proj, yFlip), false);
                    cmd.DrawRendererList(d.punch);
                    cmd.SetGlobalVector(AoParam, Vector4.zero);
                    cmd.DrawRendererList(d.opaque);
                    cmd.DrawRendererList(d.transparent);
                    cmd.SetGlobalVector(AoParam, d.aoRestore);
                    RenderingUtils.SetViewAndProjectionMatrices(cmd, d.camView, GL.GetGPUProjectionMatrix(d.camProj, yFlip), false);
                });
            }
        }
    }
#endif
}
