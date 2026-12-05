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
///   under the layer is the in-world part (PHONE_SCREEN_SPEC.md 10.2): the field in look A or B with its vignette and
///   the backlight's lerp, the unlit panel when dead, the recess and the glass. The layer draws the dots through
///   FrontRooms/PhoneDots at native resolution, premultiplied over it, reading the global this body sets each frame
///   (_FR_PhoneScreen: x = 1 - backlight, y = the A/B mix, z = dead); the panel takes the same values in the same Update
///   as its material's _Backlight, _Look and _Dead (FrontRoomsPhoneLcd), so the two switch in the same frame. Until the view
///   says its layer draws the looks (FrontRoomsPhoneView.LooksAB) the panel stays in A and adds the matrix's off-dot
///   tint, which shows between the ink of the view's fallback (a look-A copy of its mask, clear but for its ink since the
///   view's 12-04 18:54 landing). With no core (lookdev, a build without
///   the phone) the body frames its own rect (PlatformLcdHeight), leans and moves as held, and its panel shows
///   SetContent's picture.
/// - Looks and timings (spec 2.2 and 8), from the core's ScreenDark (PHONE SCREEN resolved; the level line's RoomDark
///   until the core has it), RaiseStarted, LowWarning, WarningSteady and EffectsOff: a swap is one inversion in one frame, at most one a second, a 0.4 s crossfade under REDUCE SCREEN
///   EFFECTS, and a raise starts in the room's look; the wake ramps the backlight 0 to 50 % at 0.08 s and 100 % at
///   0.15 s. The docked phone follows the dock room's look the same way.
/// - Colour through the post: the panels' light is solved through the view camera's own grade (URP's colour-grading LUT,
///   its post exposure and vignette, bound as globals each frame), and the framed phone is pre-warped by URP's lens
///   distortion at its place, so the field leaves the post at the spec's colours, under the layer's dots to the pixel.
///   An 8-bit colour buffer (Settings' HDR RENDER off) keeps nothing above 1: where the vignette's compensation asks
///   more, the solve holds the brightest channel at the top and the others come as near as the buffer allows
///   (PostLink.State.ldr).
/// - The shell within BodyRect: where the view's BodyRect is narrower than the drawn body, the side bezels narrow so the
///   drawn shell stays within it; the glass, keys and knob keep their shape. The view's BodyRect follows this body's own
///   pose (CONTRACT section 2) with the kit's own proportions (BodyLeftOfHeight .60893, BodyRightOfHeight .58929,
///   BodyKnobAbove .43036) and its edges rounded outward (the view's 12-04 18:54 landing), so in play nothing narrows;
///   the grid check of 12-04 had found the shell narrowed by under a pixel a side on 35 of 274 glasses while the right
///   reach was 0.589 and the edges rounded in. The squeeze stays for a rect narrower than the body (lookdev, a later view).
/// - Its own projection. The phone's renderers sit on layer 29 (unnamed; 27 is the structures' proxy layer, 30 the held
///   item, 31 the editor tools' scratch), which no game camera culls (OnBeginCamera clears the bit). Two passes are
///   injected into the view camera's URP renderer from beginCameraRendering: before the opaques, one binds the camera's
///   grade for the panels (also while the phone is docked); while the phone shows, one at AfterRenderingTransparents draws
///   the dim and the phone with its own culling (layer 29 only, through the phone's frustum, no shadow casters, no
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
/// - The docked phone: while the core says Docked, the charging set stands at the outlet the core's DockPoint names, the
///   transformer in that outlet's own receptacle (FrontRoomsPhoneCharger.Receptacle), its lamps and its own screen
///   following the core's charge.
/// - WebGL: both passes compiled out like the held item's (Supported false). The phone is then drawn by the camera itself,
///   on the Default layer, posed at the distance that gives the same screen height at the camera's field of view, so
///   WebGL has no world dim, no depth punch, and no grade solve or lens pre-warp for the panel.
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

    /// <summary>Lookdev without a core: the held panel's look, 0 A .. 1 B (no swap rules); below 0 = A.</summary>
    public static float LookOverride = -1f;

    /// <summary>Lookdev: the body ignores the core even when it is in the build (SetRaised, LookOverride and the
    /// harness's content drive it, as without one).</summary>
    public static bool IgnoreCore;

    /// <summary>Lookdev: the core's BodyRect (pixels of the drawing camera, bottom-left origin) for the interim shell; a
    /// zero size = none.</summary>
    public static Rect BodyRectOverride;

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
    public static bool CoreDriven => CoreLink.Bound && !IgnoreCore;

    Transform model;
    Vector3 lcdCentreModel;
    Vector2 lcdSize = new Vector2(.042f, .056f);   // the active area, m (the REC handset's 144 x 192 dots at 0.2917 mm)
    // rig-local extents round the screen's centre, m (from the model): up, down, and across to each side (the handset
    // reaches 0.60893 of the active area's height to the screen's left and 0.58929 to its right: the view's BodyRect proportions)
    float bodyTop = .09f, bodyBottom = -.12f, bodyLeft = .035f, bodyRight = .035f;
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
    readonly LookSwitch heldLook = new LookSwitch(), dockLook = new LookSwitch();

    // The interim shell (see the summary): the parts' own meshes and their narrowed copies; the side bands start at
    // shellKeep (m, rig x: the window's surround, the keys and the knob stay inside it).
    struct ShellPart { public MeshFilter filter; public Mesh original, narrowed; }
    readonly List<ShellPart> shellParts = new List<ShellPart>();
    float shellKeep = .0265f, shellSqueeze = 1f;

    // The framed glass this frame in NDC (centre xy at the current slide, half size zw), for the lens pre-warp.
    Vector4 frameNdc;
    bool prewarp;

    static readonly int ScreenId = Shader.PropertyToID("_FR_PhoneScreen");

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
        foreach (var mf in instance.GetComponentsInChildren<MeshFilter>(true))
            if (mf != null && mf.sharedMesh != null) shellParts.Add(new ShellPart { filter = mf, original = mf.sharedMesh });
        if (info != null && info.TryAnchor("lcd", out var lc) && info.TryAnchor("lcd_window_tr", out var wtr))
            shellKeep = Mathf.Abs(wtr.x - lc.x) + .0035f;
        // The body's extents round the screen's centre (the rig is still at the origin, unrotated): for the slide and
        // for BodyRect.
        var first = true;
        foreach (var r in renderers)
        {
            if (r == null) continue;
            var b = r.bounds;
            if (first) { bodyTop = b.max.y; bodyBottom = b.min.y; bodyLeft = -b.min.x; bodyRight = b.max.x; first = false; }
            else
            {
                bodyTop = Mathf.Max(bodyTop, b.max.y);
                bodyBottom = Mathf.Min(bodyBottom, b.min.y);
                bodyLeft = Mathf.Max(bodyLeft, -b.min.x);
                bodyRight = Mathf.Max(bodyRight, b.max.x);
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
        if (CoreDriven) CoreLink.SetDrawBezel(false);
        return true;
    }

    /// <summary>Without a core: raise (true) or lower (false). Interruptible: a lower during the raise turns back from
    /// where it is. While the core drives, its Lift wins.</summary>
    public void SetRaised(bool raised, bool instant = false)
    {
        if (raised && !wantRaised && raise <= 0f && Lcd != null) Lcd.Wake();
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
        RenderPipelineManager.endCameraRendering += OnEndCamera;
    }

    void OnDisable()
    {
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.endCameraRendering -= OnEndCamera;
        if (Current == this) Current = null;
        PostLink.Unbind();
    }

    void OnDestroy()
    {
        if (Current == this) Current = null;
        if (Charger != null) Destroy(Charger.gameObject);
        if (CoreDriven) CoreLink.SetDrawBezel(true);
        foreach (var part in shellParts)
            if (part.narrowed != null) Destroy(part.narrowed);
        Shader.SetGlobalVector(ScreenId, Vector4.zero);
    }

    void Update()
    {
        float dt = Time.deltaTime;
        var core = CoreDriven;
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
            var seen = raise > 0f;
            var dark = false;
            if (core)
            {
                // the layer draws the dots (FrontRooms/PhoneDots) once the view says so; until then the view's look-A copy
                // of its mask (clear but for its ink) lies over the panel, which stays in A with the off-dot tint drawn here
                var looks = CoreLink.LooksAB;
                Lcd.ShowField(!looks);
                Lcd.SetPower(CoreLink.Dead ? FrontRoomsPhoneLcd.Power.Dead
                    : CoreLink.Segments <= 1 ? FrontRoomsPhoneLcd.Power.Low : FrontRoomsPhoneLcd.Power.On);
                Lcd.ReduceEffects = CoreLink.EffectsOff;
                // a raise wakes the backlight and starts in the room's look from its first frame
                if (CoreLink.TakeRaise()) { Lcd.Wake(); seen = false; }
                if (CoreLink.TakeWarning()) Lcd.Warn(CoreLink.WarningSteady);
                // PHONE SCREEN resolved (DARK, or AUTO in a dark room; LIGHT never): the core's ScreenDark, else RoomDark
                dark = looks && CoreLink.ScreenDark;
            }
            if (!core && LookOverride >= 0f) heldLook.Force(LookOverride);
            else heldLook.Step(dark, seen, Lcd.ReduceEffects);
            Lcd.SetLook(heldLook.Mix);
            // With the core the backlight's wake and steady dip run on the hand's clock, unscaled like the raise, the
            // flicker and the look's swap: the reader's hold stops the world's time, and a dip running as a document
            // opened froze where it was (60 % in its hold) for the whole reading (12-04). Lookdev keeps the frame's step.
            Lcd.Tick(core ? Time.unscaledDeltaTime : dt, raise > 0f);
            Shader.SetGlobalVector(ScreenId, new Vector4(1f - Lcd.ShownBacklight, heldLook.Mix,
                Lcd.State == FrontRoomsPhoneLcd.Power.Dead ? 1f : 0f, 0f));
        }
        if (core) UpdateDock();
    }

    /// <summary>
    /// The look A or B (PHONE_SCREEN_SPEC.md 2.2): a swap is one inversion in one frame; at most one a second (a second
    /// change waits, so it never becomes a flash pattern); under REDUCE SCREEN EFFECTS a 0.4 s crossfade instead; while
    /// the screen is not seen it follows at once, so a raise (or a dock) starts in the room's look.
    /// </summary>
    sealed class LookSwitch
    {
        public const float MinSwapSeconds = 1f, CrossfadeSeconds = .4f;
        public float Mix;
        float target, lastSwap = float.NegativeInfinity;

        public void Force(float mix)
        {
            Mix = Mathf.Clamp01(mix);
            target = Mix >= .5f ? 1f : 0f;
        }

        public void Step(bool dark, bool seen, bool crossfade)
        {
            var want = dark ? 1f : 0f;
            var now = Time.unscaledTime;
            if (!seen)
            {
                Mix = want;
                target = want;
                return;
            }
            if (want != target && now - lastSwap >= MinSwapSeconds)
            {
                target = want;
                lastSwap = now;
                if (!crossfade) Mix = want;
            }
            if (Mix != target) Mix = crossfade ? Mathf.MoveTowards(Mix, target, Time.unscaledDeltaTime / CrossfadeSeconds) : target;
        }
    }

    void UpdateDock()
    {
        var docked = CoreLink.Docked;
        if (docked && Charger == null)
        {
            var normal = CoreLink.DockNormal;
            if (normal.sqrMagnitude < 1e-6f) normal = Vector3.forward;
            // DockPoint is the outlet the player used, not its receptacle: the transformer goes into the outlet kit's own
            // receptacle, in the outlet's pose (a sideways, ground-up or floor-box duplex turns it with it)
            Vector3 face;
            Quaternion outlet;
            FrontRoomsPhoneCharger.Receptacle(CoreLink.DockPoint, normal, out face, out outlet);
            Charger = FrontRoomsPhoneCharger.Dock(face, outlet, ModelName);
            dockLook.Force(CoreLink.ScreenDark ? 1f : 0f);
        }
        else if (!docked && Charger != null)
        {
            Charger.Undock();
            Charger = null;
        }
        if (Charger != null)
        {
            // the docked screen: the view's mask and strip (FrontRoomsPhoneView.DockedScreen, StripTexture), shaded on
            // the panel's own dots; REDUCE SCREEN EFFECTS first, so the charging bar's outline follows in the same frame
            if (Charger.Lcd != null) Charger.Lcd.ReduceEffects = CoreLink.EffectsOff;
            Charger.MotionOff = CoreLink.MotionOff;
            Charger.SetCharge(CoreLink.Charge01, CoreLink.DockedScreen, CoreLink.StripTexture);
            if (Charger.Lcd != null)
            {
                Charger.Lcd.SetPower(CoreLink.Dead && CoreLink.Charge01 <= 0f ? FrontRoomsPhoneLcd.Power.Dead : FrontRoomsPhoneLcd.Power.On);
                // ScreenDark (and RoomDark under it) is the dock room's while docked; the panel draws its own dots, so B
                // shows at once
                dockLook.Step(CoreLink.ScreenDark, true, Charger.Lcd.ReduceEffects);
                Charger.Lcd.SetLook(dockLook.Mix);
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
    /// the frame; the side bands as drawn, narrowed or not), for the captions to stay clear of. False while the phone is
    /// down.
    /// </summary>
    public bool TryGetBodyRect(Camera camera, out Rect rect)
    {
        rect = default;
        if (!poseValid || raise <= 0f || camera == null) return false;
        if (!Project(camera, new Vector3(-DrawnReach(bodyLeft), bodyBottom, 0f), out var bl)) return false;
        if (!Project(camera, new Vector3(DrawnReach(bodyRight), bodyTop, 0f), out var tr)) return false;
        rect = Rect.MinMaxRect(Mathf.Min(bl.x, tr.x), Mathf.Min(bl.y, tr.y), Mathf.Max(bl.x, tr.x), Mathf.Max(bl.y, tr.y));
        return true;
    }

    // A side's reach as the shell draws it now: past shellKeep the side band is narrowed by the squeeze.
    float DrawnReach(float reach) => reach > shellKeep ? shellKeep + (reach - shellKeep) * shellSqueeze : reach;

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
        square = SquareOverride || CoreDriven;
        if (FrameRectOverride.width > 0f && FrameRectOverride.height > 0f)
        {
            frame = FrameRectOverride;
            return;
        }
        if (CoreDriven && Screen.width > 0 && Screen.height > 0)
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
        prewarp = square;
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
            frameNdc = new Vector4(ndcX, ndcY - slide, frame.width / pw, coverH / ph);
            SqueezeShell(ShellSqueezeFor(proj, pw, frame.center.x));
        }
        else
        {
            proj.m02 = -ndcX;
            proj.m12 = -ndcY;   // lens shift: the screen's centre to its place (NDC, +1 at the top)
            SqueezeShell(1f);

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

    /// <summary>The side bands' scale that keeps the drawn shell within the view's BodyRect (1 = none needed): each side's
    /// reach from the screen's centre (<paramref name="centreX"/>, camera px) against that side of the rect, and the
    /// tighter side's scale for both. The body is not symmetric (0.60893 of the screen's height to its left, 0.58929 to its
    /// right), so the view's own rect, made from these proportions and rounded outward, needs none (see the summary); half
    /// its width would.</summary>
    float ShellSqueezeFor(Matrix4x4 proj, int pw, float centreX)
    {
        Rect br;
        float across;
        if (BodyRectOverride.width > 4f)
        {
            br = BodyRectOverride;
            across = pw;
        }
        else
        {
            if (!CoreDriven || Screen.width <= 0) return 1f;
            br = CoreLink.BodyRect;
            across = Screen.width;
        }
        if (br.width <= 4f) return 1f;
        var toCamera = pw / across;
        var perM = proj.m00 * pw / (2f * ViewDistance);   // px per metre across, in the phone's plane
        var inner = shellKeep * perM;
        var k = Mathf.Min(SideSqueeze(bodyLeft * perM, centreX - br.xMin * toCamera, inner),
            SideSqueeze(bodyRight * perM, br.xMax * toCamera - centreX, inner));
        return Mathf.Clamp(k, .15f, 1f);
    }

    // One side (px from the screen's centre): the share of its band past the kept middle that fits the target.
    static float SideSqueeze(float outer, float target, float inner)
    {
        if (outer <= target + .5f || outer <= inner + .05f) return 1f;
        return (target - inner) / Mathf.Max(outer - inner, 1e-3f);
    }

    /// <summary>The interim shell: every vertex beyond shellKeep across (rig x) moves in by k of its distance past it
    /// (normals and tangents follow the scale); k 1 puts the kit's own meshes back. Rebuilt only when k changes.</summary>
    void SqueezeShell(float k)
    {
        k = k >= .995f ? 1f : k;
        if (Mathf.Abs(k - shellSqueeze) < .01f && (k < 1f) == (shellSqueeze < 1f)) return;
        shellSqueeze = k;
        var rig = transform.worldToLocalMatrix;
        for (var i = 0; i < shellParts.Count; i++)
        {
            var part = shellParts[i];
            if (part.filter == null || part.original == null) continue;
            if (k >= 1f || !part.original.isReadable)
            {
                part.filter.sharedMesh = part.original;
                continue;
            }
            var toRig = rig * part.filter.transform.localToWorldMatrix;
            var fromRig = toRig.inverse;
            var verts = part.original.vertices;
            var normals = part.original.normals;
            var tangents = part.original.tangents;
            var any = false;
            for (var v = 0; v < verts.Length; v++)
            {
                var r = toRig.MultiplyPoint3x4(verts[v]);
                var ax = Mathf.Abs(r.x);
                if (ax <= shellKeep) continue;
                any = true;
                r.x = Mathf.Sign(r.x) * (shellKeep + (ax - shellKeep) * k);
                verts[v] = fromRig.MultiplyPoint3x4(r);
                if (v < normals.Length)
                {
                    var nr = toRig.MultiplyVector(normals[v]);
                    nr.x /= k;
                    normals[v] = fromRig.MultiplyVector(nr).normalized;
                }
                if (v < tangents.Length)
                {
                    var t4 = tangents[v];
                    var tr = toRig.MultiplyVector(new Vector3(t4.x, t4.y, t4.z));
                    tr.x *= k;
                    var tm = fromRig.MultiplyVector(tr).normalized;
                    tangents[v] = new Vector4(tm.x, tm.y, tm.z, t4.w);
                }
            }
            if (!any)
            {
                part.filter.sharedMesh = part.original;
                continue;
            }
            if (part.narrowed == null)
            {
                part.narrowed = Instantiate(part.original);
                part.narrowed.name = part.original.name + " (narrowed)";
                shellParts[i] = part;
            }
            part.narrowed.vertices = verts;
            if (normals.Length == verts.Length) part.narrowed.normals = normals;
            if (tangents.Length == verts.Length) part.narrowed.tangents = tangents;
            part.narrowed.RecalculateBounds();
            part.filter.sharedMesh = part.narrowed;
        }
    }

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        var body = Current;
        if (camera == null || camera.cameraType != CameraType.Game) return;
        if (camera.targetTexture != null && camera != CameraOverride) return;
        // no game camera ever draws the phone's layer itself
        if ((camera.cullingMask & LayerBit) != 0) camera.cullingMask &= ~LayerBit;
        if (body == null || !body.isActiveAndEnabled) return;
        var held = body.raise > 0f;
        if (!held && body.Charger == null) return;
        if (camera != ViewCamera()) return;
        if (held)
        {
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
        }
#if !(UNITY_WEBGL && !UNITY_EDITOR)
        var data = camera.GetUniversalAdditionalCameraData();
        if (data == null || data.renderType != CameraRenderType.Base) return;
        var renderer = data.scriptableRenderer;
        if (renderer == null) return;
        // the camera's grade for the panels, before the world draws (the docked phone is drawn with it)
        if (gradePass == null) gradePass = new GradePass { renderPassEvent = RenderPassEvent.BeforeRenderingOpaques };
        renderer.EnqueuePass(gradePass);
        if (!held) return;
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
            // One step after the transparents: Lighting's air (lit haze, shafts and motes, enqueued at AfterRenderingTransparents) must
            // draw into the world before the dim and the raised phone, or the handset would be fogged; an explicit event, not the hooks'
            // subscription order (Lighting · 光照优化 2026-12-05 00:3x).
            pass = new PhonePass(CoreUtils.CreateEngineMaterial(punchShader), CoreUtils.CreateEngineMaterial(dimShader)) { renderPassEvent = RenderPassEvent.AfterRenderingTransparents + 1 };
        }
        pass.body = body;
        renderer.EnqueuePass(pass);
#endif
    }

    // After each camera: the grade bound for the panels was that camera's; the next one (another view, the scene view, a
    // probe) gets none unless its own pass binds it.
    static void OnEndCamera(ScriptableRenderContext context, Camera camera)
    {
        PostLink.Unbind();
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
    /// BodyRect, Lift, Dead, Segments, Docked, Charge01, DockPoint, DockNormal, RoomDark (the level line's room darkness),
    /// once the core has it ScreenDark (PHONE SCREEN resolved, the interaction line's 12-04 02:41) and its
    /// RaiseStarted and LowWarning events; FrontRoomsPhoneSettings.EffectsOff and WarningSteady (before 12-03:
    /// ReduceEffects and SteadyWarning); FrontRoomsPhoneView.DrawBezel (false while this body frames the screen),
    /// DockedScreen (the docked phone's picture) and, once the view has them, LooksAB (its layer draws looks A and B
    /// through FrontRooms/PhoneDots) and StripTexture (the strip's lit and ghost, for the docked screen). Read by
    /// reflection so either line lands first; a missing name leaves its default and logs once (the optional ones
    /// silently).
    /// </summary>
    static class CoreLink
    {
        const BindingFlags Flags = BindingFlags.Public | BindingFlags.Static;
        static bool looked, present, bound, warned;
        static MemberInfo screenRect, bodyRect, lift, dead, segments, docked, charge, dockPoint, dockNormal, roomDark, screenDark;
        static MemberInfo steady, reduce, effectsOff, warningSteady, motionOff, drawBezel, dockedScreen, looksAB, stripTexture;
        static int warnings, raises;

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
            bodyRect = Member(phone, "BodyRect");
            roomDark = Member(phone, "RoomDark");
            screenDark = Optional(phone, "ScreenDark");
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
                effectsOff = Optional(settings, "EffectsOff");
                warningSteady = Optional(settings, "WarningSteady");
                motionOff = Optional(settings, "MotionOff");
                if (effectsOff == null) reduce = Member(settings, "ReduceEffects");
                if (warningSteady == null) steady = Member(settings, "SteadyWarning");
            }
            var view = asm.GetType("FrontRoomsPhoneView");
            if (view != null)
            {
                drawBezel = Member(view, "DrawBezel");
                dockedScreen = Member(view, "DockedScreen");
                looksAB = Optional(view, "LooksAB");
                stripTexture = Optional(view, "StripTexture");
            }
            Hook(phone, "LowWarning", nameof(OnLowWarning));
            Hook(phone, "RaiseStarted", nameof(OnRaiseStarted));
        }

        static void Hook(Type phone, string name, string handlerName)
        {
            var ev = phone.GetEvent(name, Flags);
            if (ev == null)
            {
                Missing(name);
                return;
            }
            try
            {
                var handler = Delegate.CreateDelegate(ev.EventHandlerType, typeof(CoreLink).GetMethod(handlerName, BindingFlags.NonPublic | BindingFlags.Static));
                ev.AddEventHandler(null, handler);
            }
            catch (Exception e) { Missing(name + " (" + e.GetType().Name + ")"); }
        }

        static MemberInfo Optional(Type type, string name)
        {
            MemberInfo m = type.GetProperty(name, Flags);
            if (m == null) m = type.GetField(name, Flags);
            return m;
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
        public static Rect BodyRect => Read(bodyRect, default(Rect));
        public static bool RoomDark => Read(roomDark, false);
        // PHONE SCREEN resolved by the core (DARK, or AUTO and RoomDark; LIGHT never); the room's darkness until it has it
        public static bool ScreenDark => screenDark != null ? Read(screenDark, false) : RoomDark;
        public static float Lift => Read(lift, 0f);
        public static bool Dead => Read(dead, false);
        public static int Segments => Read(segments, 8);
        public static bool Docked => Read(docked, false);
        public static float Charge01 => Read(charge, 1f);
        public static Vector3 DockPoint => Read(dockPoint, Vector3.zero);
        public static Vector3 DockNormal => Read(dockNormal, Vector3.forward);
        // REDUCE SCREEN EFFECTS alone (the IA keeps it apart from REDUCE FLASHING; the interaction line, 12-03 23:16)
        public static bool EffectsOff => effectsOff != null ? Read(effectsOff, false) : Read(reduce, false);
        // the steady dim: the core's WarningSteady (REDUCE FLASHING; REDUCE SCREEN EFFECTS too as the interaction line's
        // 12-04 02:41 has it), before 12-03 the pushed SteadyWarning; REDUCE FLASHING here as well in either case
        public static bool WarningSteady => (warningSteady != null ? Read(warningSteady, false) : Read(steady, false)) || FrontRoomsSettings.ReduceFlashing;
        // nothing moves for show (the docked charging bar): either switch
        public static bool MotionOff => motionOff != null ? Read(motionOff, false) : EffectsOff || FrontRoomsSettings.ReduceFlashing;
        public static bool LooksAB => Read(looksAB, false);
        public static Texture StripTexture => Read<Texture>(stripTexture, null);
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
        static void OnRaiseStarted() { raises++; }

        /// <summary>True once per RaiseStarted the core posted since the last call.</summary>
        public static bool TakeRaise()
        {
            if (raises == 0) return false;
            raises = 0;
            return true;
        }

        /// <summary>True once per LowWarning the core posted since the last call.</summary>
        public static bool TakeWarning()
        {
            if (warnings == 0) return false;
            warnings = 0;
            return true;
        }
    }

    /// <summary>
    /// The view camera's post as the panels need it (FrontRooms/PhoneLCD): URP's colour-grading LUT with its parameters
    /// (HDR grading: LogC in, linear out; the post exposure), its vignette as the uber pass packs it, and its lens
    /// distortion (the framed phone's pre-warp). Read from the volume stack while the camera records its graph (the stack
    /// is that camera's then) and bound as globals in that camera's own passes; unbound after each camera.
    /// </summary>
    static class PostLink
    {
        public static readonly int LutId = Shader.PropertyToID("_FR_PhoneLut");
        public static readonly int LutParamsId = Shader.PropertyToID("_FR_PhoneLutParams");
        public static readonly int UnpostId = Shader.PropertyToID("_FR_PhoneUnpost");
        public static readonly int Vignette1Id = Shader.PropertyToID("_FR_PhoneVignette1");
        public static readonly int Vignette2Id = Shader.PropertyToID("_FR_PhoneVignette2");

        public static void Unbind()
        {
            Shader.SetGlobalVector(UnpostId, Vector4.zero);
            Shader.SetGlobalVector(Vignette2Id, Vector4.zero);
        }

#if !(UNITY_WEBGL && !UNITY_EDITOR)
        public struct State
        {
            /// <summary>The LUT is valid and HDR-graded: the panels' light is solved through it.</summary>
            public bool graded;
            /// <summary>The camera's colour buffer holds nothing above 1: an 8-bit buffer (Settings' HDR RENDER off, or a
            /// camera drawing into an 8-bit texture, whose format URP's intermediate buffer takes). The panels' solve then
            /// holds each channel of their light under 1 where the vignette's compensation would ask more.</summary>
            public bool ldr;
            public TextureHandle lut;
            public Vector4 lutParams, vignette1, vignette2, distortion1, distortion2;
            public bool distortion;
        }

        public static State Read(UniversalCameraData cameraData, UniversalResourceData resources)
        {
            var st = new State();
            var asset = UniversalRenderPipeline.asset;
            var stack = VolumeManager.instance.stack;
            // the LUT is made only when the camera runs post: without it there is no vignette, distortion or grade
            if (asset == null || stack == null || !resources.internalColorLut.IsValid()) return st;
            st.ldr = !UnityEngine.Experimental.Rendering.GraphicsFormatUtility.IsHDRFormat(cameraData.cameraTargetDescriptor.graphicsFormat);
            var vignette = stack.GetComponent<Vignette>();
            if (vignette != null && vignette.IsActive())
            {
                var desc = cameraData.cameraTargetDescriptor;
                var c = vignette.color.value;
                var centre = vignette.center.value;
                st.vignette1 = new Vector4(c.r, c.g, c.b, vignette.rounded.value ? desc.width / (float)Mathf.Max(1, desc.height) : 1f);
                st.vignette2 = new Vector4(centre.x, centre.y, vignette.intensity.value * 3f, vignette.smoothness.value * 5f);
            }
            var lens = stack.GetComponent<LensDistortion>();
            if (lens != null && lens.IsActive() && cameraData.cameraType != CameraType.SceneView)
            {
                var amount = 1.6f * Mathf.Max(Mathf.Abs(lens.intensity.value * 100f), 1f);
                var theta = Mathf.Deg2Rad * Mathf.Min(160f, amount);
                var sigma = 2f * Mathf.Tan(theta * .5f);
                var centre = lens.center.value * 2f - Vector2.one;
                st.distortion1 = new Vector4(centre.x, centre.y, Mathf.Max(lens.xMultiplier.value, 1e-4f), Mathf.Max(lens.yMultiplier.value, 1e-4f));
                st.distortion2 = new Vector4(lens.intensity.value >= 0f ? theta : 1f / theta, sigma, 1f / lens.scale.value, lens.intensity.value * 100f);
                st.distortion = true;
            }
            if (asset.colorGradingMode != ColorGradingMode.HighDynamicRange || cameraData.isHDROutputActive) return st;
            var adjust = stack.GetComponent<ColorAdjustments>();
            var size = asset.colorGradingLutSize;
            st.lutParams = new Vector4(1f / (size * size), 1f / size, size - 1f, adjust != null ? Mathf.Pow(2f, adjust.postExposure.value) : 1f);
            st.lut = resources.internalColorLut;
            st.graded = true;
            return st;
        }

        public static void Bind(IBaseCommandBuffer cmd, State st)
        {
            if (st.graded)
            {
                cmd.SetGlobalTexture(LutId, st.lut);
                cmd.SetGlobalVector(LutParamsId, st.lutParams);
            }
            cmd.SetGlobalVector(UnpostId, new Vector4(st.graded ? 1f : 0f, st.ldr ? 1f : 0f, 0f, 0f));
            cmd.SetGlobalVector(Vignette1Id, st.vignette1);
            cmd.SetGlobalVector(Vignette2Id, st.vignette2);
        }

        // URP's UberPost DistortUV: where the post reads the scene for an output uv.
        static Vector2 Distort(Vector2 uv, Vector4 p1, Vector4 p2)
        {
            uv = (uv - new Vector2(.5f, .5f)) * p2.z + new Vector2(.5f, .5f);
            var ruv = new Vector2(p1.z * (uv.x - .5f - p1.x), p1.w * (uv.y - .5f - p1.y));
            var ru = ruv.magnitude;
            if (p2.w > 0f) ru = Mathf.Tan(ru * p2.x) / (ru * p2.y + 6.1035156e-5f);
            else ru = p2.x * Mathf.Atan(ru * p2.y) / Mathf.Max(ru, 1e-6f);
            return uv + ruv * (ru - 1f);
        }

        /// <summary>The NDC affine that moves the framed glass (centre xy, half size zw, NDC) to where the post's lens
        /// distortion reads it, so after post it lands on the layer's rect (the distortion is all but uniform over the
        /// glass: under a tenth of a pixel left over at 1080p).</summary>
        public static Matrix4x4 Prewarp(Vector4 frame, State st)
        {
            var m = Matrix4x4.identity;
            if (!st.distortion) return m;
            var c = new Vector2(frame.x * .5f + .5f, frame.y * .5f + .5f);
            var hx = Mathf.Max(frame.z * .5f, 1e-3f);
            var hy = Mathf.Max(frame.w * .5f, 1e-3f);
            var d = Distort(c, st.distortion1, st.distortion2);
            var sx = (Distort(c + new Vector2(hx, 0f), st.distortion1, st.distortion2).x - Distort(c - new Vector2(hx, 0f), st.distortion1, st.distortion2).x) / (2f * hx);
            var sy = (Distort(c + new Vector2(0f, hy), st.distortion1, st.distortion2).y - Distort(c - new Vector2(0f, hy), st.distortion1, st.distortion2).y) / (2f * hy);
            m.m00 = sx;
            m.m11 = sy;
            m.m03 = (2f * d.x - 1f) - sx * frame.x;
            m.m13 = (2f * d.y - 1f) - sy * frame.y;
            return m;
        }
#endif
    }

#if !(UNITY_WEBGL && !UNITY_EDITOR)
    static PhonePass pass;
    static GradePass gradePass;

    /// <summary>Binds the view camera's grade for the panels before the world draws (the docked phone is drawn with it).</summary>
    sealed class GradePass : ScriptableRenderPass
    {
        sealed class PassData
        {
            public PostLink.State post;
        }

        public GradePass()
        {
            profilingSampler = new ProfilingSampler("FR Phone grade");
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            var resources = frameData.Get<UniversalResourceData>();
            var cameraData = frameData.Get<UniversalCameraData>();
            using (var builder = renderGraph.AddComputePass<PassData>("FR Phone grade", out var data, profilingSampler))
            {
                data.post = PostLink.Read(cameraData, resources);
                if (data.post.graded) builder.UseTexture(data.post.lut);
                builder.AllowPassCulling(false);
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc((PassData d, ComputeGraphContext ctx) => PostLink.Bind(ctx.cmd, d.post));
            }
        }
    }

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
            public PostLink.State post;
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
                data.post = PostLink.Read(cameraData, resources);
                if (data.post.graded) builder.UseTexture(data.post.lut);
                data.view = body.viewMatrix;
                // framed for the layer: pre-warped by the post's lens distortion, so it lands on the layer's rect
                data.proj = body.prewarp ? PostLink.Prewarp(body.frameNdc, data.post) * body.projMatrix : body.projMatrix;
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
                    PostLink.Bind(cmd, d.post);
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
