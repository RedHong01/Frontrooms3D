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
/// - STP (the tech-art finding of 12-11 18:3x on Red's iPad recording of 18:07: the raised phone left ghosts). Where URP
///   upscales with STP (a handheld under AUTO below 100 %) it rebuilds each frame from its history through two inputs made
///   before this pass: the camera's motion vectors and its depth copy (_CameraDepthTexture, copied after the skybox there,
///   before the transparents). At the phone's pixels both held the wall behind it, so STP moved the phone with the wall and
///   kept its old place in the history. So while the camera is jittered (STP, or URP's TAA) the phone is drawn with the
///   camera's own jitter (the same NDC offset on the left of its lens-shifted projection), and a second pass right after it
///   ("FR Phone motion") punches the phone's pixels again and draws its renderers once more with ZTest LEqual (its own
///   pixels only, each with its nearest surface), writing each point's motion from the last frame's view, projection,
///   pre-warp and pose to this frame's (unjittered, in URP's convention) into the motion-vector target, and its depth into
///   the depth copy STP reads (only where that copy is a colour texture: a prepass straight into a depth texture keeps it).
///   The punch stays: it only ever touched the depth attachment, for the phone's own depth test, and no wall cuts the phone
///   in either pass. Not jittered (the desktop, MSAA, FSR 1): no pass, no jitter, the same pixels. Tools:
///   WriteMotionVectorsForTools (false = as before), MotionFramesForTools.
/// - Light: the phone stands in the world where the virtual view puts it, ViewDistance in front of the eye and ViewPitch
///   below the view, so the room's own lights, probes and Forward+ clusters light it like everything else. Its cluster
///   lookups use the camera's tiles and depth bins at a point 0.3 m from the eye, where a light that reaches the phone
///   also reaches the eye.
/// - The docked phone: while the core says Docked, the charging set stands at the outlet the core's DockPoint names, the
///   transformer in that outlet's own receptacle (FrontRoomsPhoneCharger.Receptacle), its lamps and its own screen
///   following the core's charge.
/// - Set aside and brought back (A78, Red's option A of 12-04: the phone always at the right, a left-to-right swipe on it
///   sets it aside, a swipe in from the right edge brings it back; 20_design D15; the motion's spec, "the A78 spec"
///   below: W/structures_assets/kits/player_phone/research/aside/spec.md, and "the A78 code study", code_study.md
///   beside it). On the core's second axis (its LiftAxis Aside, read by name, once a move) the body maps the aside
///   progress a = 1 - Lift to one pose, and the return runs the same path backwards. The screen moves right by exactly
///   a x AsideTravelPx (the lens shift that makes the raise, so it stays under the finger); from a = 0.12 the hand
///   takes it about the screen's centre: the face turns toward the player's body, the top tips back and clockwise, the
///   phone dips (Unity Euler 16, 34 and -5 degrees x r^1.6, r^1.6, r^1.3 and 12 % of the glass's height x r^2,
///   r = (a - 0.12) / 0.88), out of view by a = 0.92-0.96 on every handheld; under Reduce Motion the slide alone. While
///   it moves on that axis and the view hands its raised screen (its layer hidden for the turn) the panel draws the
///   whole screen itself in the layer's shading (FrontRooms/PhoneLCD mode 3), picked at beginCameraRendering; at a = 0
///   the pose is the registered one and the layer takes over. The world dim stays linear in Lift. Since 12-05 10:00 the desktop
///   (WebGL included) runs the aside too: Red 08:07 "右边 + D2", 交互设计's land_deskright, the phone at the right. Until the core has the aside, a tool drives it (A78's clone
///   harness: LiftAxisOverride, AsideOverride, AsideTravelPxOverride, RaisedMaskOverride, RaisedStripOverride,
///   ClockStepOverride, ToolLowerStarted) and shows Red's other options (AsideOption); none of them changes anything
///   unless set.
/// - The A78 revision (12-05; Red 12-04 23:43 in the interaction line's chat: "同时如果玩家跑步的时候，应该手机也会跟随着玩家
///   的跑步的状态摇晃和倾斜，并且这种倾斜应该在转身，旋转视角的时候符合对应的动势。在手机端那开手机的时候（也就是不再让手机画面常驻显示）
///   应该就像是手机被收起来的那种感觉，先关上再收起来（屏幕熄灭，整个手机再缩回去）"; A79 23:55 "方案3，不自动拿回": RUN puts the
///   phone away, so the held motion covers the slow walk and the turn; 00:39 "in, then on"). The leave is dark first: at
///   every lower's press (the core's LowerStarted; its drive then holds the drawn lift ScreenOffSeconds, only while this
///   class has ScreenLight) or the drag's first frame aside, the light goes out in 0.10 s, the body 1:1 with the thumb
///   meanwhile; then on the aside axis the hand takes it aside AND back, away from the eye (0.10 m x r^1.3, C 0.12 m), so it
///   shrinks in perspective as it turns and dips: put away, not slid off. The bring-back comes in dark and wakes from
///   a <= 0.15, lit at rest; the vertical raise wakes as before. Held at rest the phone sways with the slow walk (a bob
///   each step, a sway and a rock each stride, by speed against the slow gait's 1.44 m/s) and lags the view's turn on a
///   spring (16 rad/s, damping 0.8): it trails the turn, its face turning against it and its top lagging behind it, and
///   settles in about 0.3 s when the turn or the walk stops. While it sways the panel draws the screen itself
///   (FrontRooms/PhoneLCD mode 3 from the view's raised screen), the layer handing over in three frames each way
///   (RegisteredWeight); standing still it is registered again and the layer reads pixel-exact; the gait follows the direction
///   of travel (Red 12-05 02:19: ahead more up and down than sideways, a turn on the spot sideways only). Reduce Motion, CAMERA
///   MOTION 0 % and WebGL: no sway; the dark beat stays (it is not motion). Published for the interaction line, read by
///   name and kept from stripping: ScreenLight, ScreenRegistered, RegisteredWeight, Current, TryGetScreenCorners.
/// - WebGL: both passes compiled out like the held item's (Supported false). The phone is then drawn by the camera itself,
///   on the Default layer, posed at the distance that gives the same screen height at the camera's field of view, so
///   WebGL has no world dim, no depth punch, and no grade solve or lens pre-warp for the panel. Square to the view it is
///   sheared in its own frame by the lens shift it stands at (x += kx z, y += ky z, as two hosts above the turn), so off
///   the middle (A78's 1b place from 125 %) no side wall shows, as natively, and it is scaled about the eye until its
///   front clears the near plane (cut at 175-200 % before; the picture is the same; A78 spec section 5).
/// - Title-time prebuild (space_frame, 12-05): with a prebuilt slot the body is built at MapPrebuilt, on the held title, and
///   put away inactive: not Current, no core writes, no camera callbacks, renderers off. MapRunStarted shows it with
///   Create's tail. Without a slot (a retry, WebGL, title loading switched off) the run's start makes it as before.
/// - ShellRect and PanelRect (the take shot's design 17.5 and 17.12, for the interaction line's marks on the raised phone): the
///   visible shell's and the lit panel's boxes at Lift 1 in Screen px, from the model's own outline (the plastic's points and the
///   window, read once at Build) through this body's registered view; ShellMeasured / PanelMeasured say when they are this body's
///   own measure, else the fallbacks (the core's BodyRect; ScreenRect grown by PanelGrowOfWidth of its width).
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
    [UnityEngine.Scripting.Preserve]
    public static FrontRoomsPhoneBody Current { get; private set; }

    /// <summary>The held screen's backlight as drawn this frame, 0 .. 1 (1 - _FR_PhoneScreen.x; 0 while the phone is
    /// down or dead): the off ramp at a lower, the wake, the warning. The interaction line reads it by name: its drive
    /// holds the drawn lift ScreenOffSeconds after LowerStarted only while this exists, and its taps use it while dark.</summary>
    [UnityEngine.Scripting.Preserve]
    public static float ScreenLight { get; private set; }

    /// <summary>The body stands on its registered pose (within RegisteredPx and RegisteredDeg of it, not moving aside),
    /// so the layer may draw pixel-exact; false while the held phone sways or moves aside. Written in Update, before the
    /// interaction line's LateUpdate, which hands its raised screen while this is false. Read by name.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool ScreenRegistered { get; private set; } = true;

    /// <summary>The layer's share at the hand-over, 0 .. 1: the layer draws at this alpha, the panel's own dots at 1 -
    /// this; HandoverFrames frames each way; 1 while registered. Read by name.</summary>
    [UnityEngine.Scripting.Preserve]
    public static float RegisteredWeight { get; private set; } = 1f;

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

    /// <summary>The set-aside's looks (A78, the options for Red, A78 spec section 3): A Swing, the REC (the
    /// hand takes the phone aside, turning it toward the body); B Slide (a plain slide, the Reduce Motion form); C Hip
    /// (lowered to the hip: turned further, dropped 45 % of the glass).</summary>
    public enum AsideStyle { Swing, Slide, Hip }

    /// <summary>Tools only (the sheets of the options): the set-aside's look; Swing, the REC, unless a tool sets it.</summary>
    public static AsideStyle AsideOption = AsideStyle.Swing;

    /// <summary>Tools (A78's clone harness, before the core has the aside): the lift's axis, -1 the core's, 0 vertical,
    /// 1 aside.</summary>
    public static int LiftAxisOverride = -1;

    /// <summary>Tools: the aside progress a = 1 - Lift in place of the core's Lift (without a core, of SetRaised's raise);
    /// below 0 = none.</summary>
    public static float AsideOverride = -1f;

    /// <summary>Tools: AsideTravelPx in pixels of the drawing camera (as FrameRectOverride); 0 or less = none.</summary>
    public static float AsideTravelPxOverride;

    /// <summary>Tools: the raised screen (the view's R8 mask) while the aside runs, in place of the view's; null = none.</summary>
    public static Texture RaisedMaskOverride;

    /// <summary>Tools: the raised screen's strip in place of the view's StripTexture; null = none.</summary>
    public static Texture RaisedStripOverride;

    /// <summary>A78: up to this aside progress the phone only slides (no turn, no drop), so a drag reads as dragging it.</summary>
    public const float AsideStill = .12f;
    /// <summary>A78: the travel past the view's right edge, of BodyRect's width, where the core gives no AsideTravelPx
    /// (A78 spec 1.3: 3 %; the interaction line's own value wins whenever the core has one).</summary>
    public const float AsideMargin = .03f;

    /// <summary>A79 (系统设计's ruling of 12-04; Red 23:43 "先关上再收起来"): a lower's screen goes dark in this long from the
    /// press, before the phone moves (the core's FrontRoomsPhone.ScreenOffSeconds).</summary>
    public const float ScreenOffSeconds = FrontRoomsPhoneLcd.OffSeconds;
    /// <summary>A78's bring-back, "in, then on" (Red 12-05 00:39): it comes in dark and wakes from this aside progress on
    /// the way in (the last ~50 ms of a key's return), lit at rest.</summary>
    public const float WakeFromAside = .15f;
    /// <summary>After a wake mid-way on the aside axis the screen goes dark again only past this much more aside progress,
    /// so a thumb resting on the glass never flickers it.</summary>
    public const float RedarkAside = .04f;
    /// <summary>Photosafety: at most one wake in this long (three a second at most), so no input played back and forth
    /// makes the glass a flash pattern; a wake due sooner waits, dark.</summary>
    public const float MinWakeSeconds = .34f;
    /// <summary>The held sway's registration (agreed with the interaction line 12-05 00:0x): within these of its still
    /// pose the body is registered and the layer draws; past them the panel draws the screen itself.</summary>
    public const float RegisteredPx = .25f, RegisteredDeg = .05f;
    /// <summary>The hand-over between the layer and the panel's own dots, in frames each way.</summary>
    public const int HandoverFrames = 3;
    /// <summary>The held sway's full walk: the slow gait (FrontRoomsTouchControls.SlowSpeedShare of the walk, 1.44 m/s),
    /// the only gait with the phone up (A72; A79 puts it away on RUN).</summary>
    public const float SwayWalkSpeed = 1.44f;

    /// <summary>Tools (a capture that steps the game slower than real time): the hand's clock step, seconds a frame, for
    /// the screen's light and the held sway, in place of the frame's own step; below 0 = none.</summary>
    public static float ClockStepOverride = -1f;
    /// <summary>Tools: false stills the held sway (the registered pose at rest, as before the A78 revision).</summary>
    public static bool HeldSway = true;
    /// <summary>Tools (a capture that keeps the core raised while it plays a lower and a raise): the core's Raised for the
    /// screen's light, -1 the core's own, 0 lowered, 1 raised.</summary>
    public static int RaisedOverride = -1;

    /// <summary>Tools: false draws the phone as before STP's fix (no jitter, no motion vectors, no depth for STP), for a
    /// before-and-after check in one session; true (shipped) gives STP the phone's own motion and depth while the camera is
    /// jittered. Nothing changes on a camera that is not jittered either way.</summary>
    public static bool WriteMotionVectorsForTools = true;
    /// <summary>Tools (readouts, never reset by the body): the frames the motion pass was recorded for, and of those the
    /// frames it also wrote the depth copy STP reads.</summary>
    public static int MotionFramesForTools, MotionDepthFramesForTools;
    /// <summary>The motion pass's shader (Resources/Rendering, found by name like the dim and the punch).</summary>
    public const string MotionShaderName = "Hidden/FrontRooms/PhoneMotion";

    /// <summary>Tools: as the core's LowerStarted, for a capture that drives the body without the core's own lower.</summary>
    public static void ToolLowerStarted() => CoreLink.NoteLower();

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

    // The model's own outline for ShellRect and PanelRect (rig metres, read once at Build; see ReadOutline): the lit panel's half size
    // (the window round the active area, on the panel's plane); the plastic's points (the kit's Prop_PhonePlastic submesh at LOD0) and,
    // per side, the one that stands furthest out as seen from the eye at shellAt metres (the silhouette at Lift 1; -1 = not solved).
    Vector2 windowHalf = new Vector2(.023f, .030f);
    readonly List<Vector3> shellPoints = new List<Vector3>();
    Vector3 shellLeft, shellRight, shellBottom, shellTop;
    float shellAt = -1f;

    // The framed glass this frame in NDC (centre xy at the current slide, half size zw), for the lens pre-warp.
    Vector4 frameNdc;
    bool prewarp;

    // A78: the hosts between the root and the kit, root > shearA > shearB > rig > kit. The two shear hosts carry WebGL's
    // shear (identity natively); the rig, whose origin is the screen's centre, carries the phone's own turn (the hand's,
    // the held lean); the helpers and the shell work in its frame. Then this frame's aside axis (Update; the core's axis
    // read once a move), the hand's share of the turn (Pose, for the panel's gap), the first-drawn-frame wake, the
    // field's tint, and the body's depth round the panel (front toward the eye, back), for WebGL's near plane.
    Transform shearA, shearB, rig;
    bool sheared, aside, axisRead, axisAside, wasDrawn, fieldTint;
    float turnShare;
    float bodyFront = .0022f, bodyBack = .0353f;
    readonly FrontRoomsPhoneLcd.MaskCopy raisedCopy = new FrontRoomsPhoneLcd.MaskCopy();

    // The A78 revision (12-05). The screen's light: the lift a frame before, the hand's clock, the last wake, the aside
    // progress at a wake mid-way, lit or not. The held sway: the hand's yaw and pitch on their springs (degrees, and
    // degrees a second), the view's a frame before, the walk's envelope and its step phase, the eye a frame before, the
    // sway as posed (rig metres and Euler degrees), its gate (0 .. 1, open once the panel's dots have taken over), the
    // hand-over's weight and frame, and whether the raw sway is within registration and the panel took the raised screen.
    float prevEased, handClock, lastWakeAt = -10f, wakeAside;
    bool lit;
    float yawP, yawV, pitchP, pitchV, viewYaw, viewPitch, walkEnv, swayPhase, swayGate, handover = 1f, gaitFwd = 1f, runShare;
    Vector3 swayEye, swayPos, swayEuler;
    bool swayInit, swayRegistered = true, maskOk;
    int handoverFrame = -1, registeredFrames, maskFrame = -100, swayStepFrame = -1;

    static readonly int ScreenId = Shader.PropertyToID("_FR_PhoneScreen");

    // The pose of this frame (OnBeginCamera, view camera), read by the pass.
    Matrix4x4 viewMatrix, projMatrix;
    bool poseValid;
    float lcdHeightNow;
#if !(UNITY_WEBGL && !UNITY_EDITOR)
    CullingResults cull;
    Camera cullCamera;
    int cullFrame = -1;

    // STP's view of the phone (the motion pass; see the summary): the renderers the phone's own pass draws (the kit's, but a
    // forced-off LOD's) with their mesh filters, each one's object-to-world matrix and the unjittered view-projection (GPU, into a
    // texture) this frame and the last frame the pass was recorded for this camera; whether that last frame was the one before.
    readonly List<Renderer> motionRenderers = new List<Renderer>();
    readonly List<MeshFilter> motionFilters = new List<MeshFilter>();
    Matrix4x4[] motionM = new Matrix4x4[0], motionPrevM = new Matrix4x4[0];
    Matrix4x4 motionVP, motionPrevVP;
    int motionFrame = -1;
    bool motionPrevOk, motionListed;
    Camera motionCamera;
#endif

    /// <summary>Builds the phone in hand (hidden until raised) and makes it Current.</summary>
    public static FrontRoomsPhoneBody Create(string modelName = ModelName) => Make(modelName, true);

    // Create's body; with live false (the title's prebuild) Build stops before Create's tail (Enter).
    static FrontRoomsPhoneBody Make(string modelName, bool live)
    {
        var go = new GameObject("FR Phone (in hand)");
        var body = go.AddComponent<FrontRoomsPhoneBody>();
        body.live = live;   // after OnEnable, which only adds the camera callbacks
        if (!body.Build(modelName))
        {
            Destroy(go);
            return null;
        }
        return body;
    }

    bool Build(string modelName)
    {
        // the hosts (A78, see the fields), all identity until the first pose
        shearA = new GameObject("shear").transform;
        shearA.SetParent(transform, false);
        shearB = new GameObject("shear (b)").transform;
        shearB.SetParent(shearA, false);
        rig = new GameObject("rig").transform;
        rig.SetParent(shearB, false);
        var instance = FrontRoomsKitLibrary.Spawn(modelName, rig, Vector3.zero, Quaternion.identity, null, false, modelName, false);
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
        // for BodyRect; and its depth (front toward the eye, -z; back), for WebGL's near plane.
        var first = true;
        foreach (var r in renderers)
        {
            if (r == null) continue;
            var b = r.bounds;
            if (first)
            {
                bodyTop = b.max.y; bodyBottom = b.min.y; bodyLeft = -b.min.x; bodyRight = b.max.x;
                bodyFront = -b.min.z; bodyBack = b.max.z;
                first = false;
            }
            else
            {
                bodyTop = Mathf.Max(bodyTop, b.max.y);
                bodyBottom = Mathf.Min(bodyBottom, b.min.y);
                bodyLeft = Mathf.Max(bodyLeft, -b.min.x);
                bodyRight = Mathf.Max(bodyRight, b.max.x);
                bodyFront = Mathf.Max(bodyFront, -b.min.z);
                bodyBack = Mathf.Max(bodyBack, b.max.z);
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
        instance.GetComponentsInChildren(true, lods);
        foreach (var lod in lods) lod.ForceLOD(0);
        // ShellRect's and PanelRect's outline, while the rig still stands at the origin unturned (the frame the readings use)
        ReadOutline(info);
        Lcd = FrontRoomsPhoneLcd.Attach(instance, info);
        SetDrawn(false);
        if (live) Enter();
        return true;
    }

    // Create's tail, at the run's start (Create, or GoLive for the body the title built).
    void Enter()
    {
        Current = this;
        lastLive = this;
        if (CoreDriven)
        {
            CoreLink.SetDrawBezel(false);
            // A78: this body maps the aside axis and shows the raised screen, so the core may run the axis (until this is
            // set it keeps the vertical one: the interaction line's sequencing guard)
            CoreLink.SetAsideReady(true);
        }
    }

    // MapRunStarted: the body the title built (put away inactive at MapPrebuilt) shown as Create would have left it at this
    // moment: switched on (OnEnable adds the camera callbacks), still undrawn, LOD0 forced again (in case a forced level does not
    // survive the off and on), then Create's tail. False, with nothing changed, when its kit is gone (never expected).
    bool GoLive()
    {
        if (model == null) return false;
        live = true;
        gameObject.SetActive(true);
        SetDrawn(false);
        for (var i = 0; i < lods.Count; i++)
            if (lods[i] != null) lods[i].ForceLOD(0);
        Enter();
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

    // ---------------------------------------------------------------- the take shot's flight (structures_assets/phone_take_shot/design.md section 5)
    // From the guard's phone's take commit to its landing this body draws that handset (FrontRoomsPhoneTakeShot drives the progress
    // s). At s = 0 with the drawing camera's own matrices and the handset's own pose relative to it, so the frame the world handset is
    // hidden is the same picture; at s = 1 the registered pose at Lift 1 (Pose's square branch). In between only what decides the
    // picture is blended: the handset's pose relative to the drawing camera (position lerped, rotation slerped) and the lens (the focal
    // length chosen each frame so the glass's size on screen, a share of the frame's height, runs log-linearly between the two ends;
    // the aspect's ratio and the lens shift linearly, plus the arc). The drawing camera's world rotation, the view's turned toward
    // ViewPitch below it by s, only places the phone for its light, probes and clusters. A run during the flight bends its end toward
    // the aside pose (a = bend, off the right edge). The world dim, the lens pre-warp and the shell's squeeze go by s; the screen is
    // held dark (the flight is never the first drawn frame's wake) and nothing sways. The landed hold then keeps the registered pose
    // until the core's Lift reads 1 (the interaction line's raise in hand: the next frame; their RaiseOnMap's IN under it until then,
    // the panel drawing the view's raised screen meanwhile, as on the aside axis). Nothing changes while no flight runs.
    bool flight, landedHold;
    float flightS, flightArc, flightBend, flightScale0 = 1f, holdClock, prewarpWeight = 1f;
    Vector3 flightRelPos0;
    Quaternion flightRelRot0 = Quaternion.identity;
    // The commit's lens, per drawing size (the game's camera, a capture's): taken from each camera that draws the commit frame.
    Vector2Int lensSizeA, lensSizeB;
    Matrix4x4 lensA, lensB;
    bool hasLensA, hasLensB;
    // The flight's stand-in (the take shot's copy of the world handset, made and destroyed there): posed here, in the drawing camera,
    // under the drawn phone, shrunk away by flightStandInUntil (in s).
    Transform flightStandIn;
    float flightStandInUntil = .35f;
    // The take's dark glass (the fix round of 12-11): from the flight's start to the wake's first lit frame the held panel is drawn
    // as the undriven world panel is drawn (no grade solve, no vignette division; see RawDark), so the switch frame's glass is the
    // world handset's own and the solve comes on inside the wake's first step.
    bool takeDark;

    /// <summary>The longest the landed hold waits for the core's Lift to read 1 (its raise's IN takes 0.35 s).</summary>
    public const float LandedHoldMax = 1f;

    /// <summary>The take shot's flight is drawn, from BeginFlight to EndFlight.</summary>
    public bool Flying => flight && isActiveAndEnabled;

    /// <summary>The landed hold runs: the registered pose until the core's Lift reads 1.</summary>
    public bool LandedHold => landedHold;

    /// <summary>
    /// The take shot's commit: from this frame the body draws <paramref name="handset"/> (a Kit_Phone_Handset, which the caller hides
    /// in the same frame), recorded relative to <paramref name="camera"/> as it stands now; the lens is taken from each camera that
    /// draws this frame. False, with nothing changed, without a live body or its kit.
    /// </summary>
    public bool BeginFlight(Transform handset, Camera camera)
    {
        if (handset == null || camera == null || model == null || !live || !isActiveAndEnabled) return false;
        var ct = camera.transform;
        var inverse = Quaternion.Inverse(ct.rotation);
        // The handset as this body's rig (Build's frame): the origin at its glass centre, the kit turned a half turn about Y.
        flightRelPos0 = inverse * (handset.TransformPoint(lcdCentreModel) - ct.position);
        flightRelRot0 = inverse * (handset.rotation * Quaternion.Inverse(model.localRotation));
        var ms = model.localScale.x;
        flightScale0 = Mathf.Abs(ms) > 1e-6f ? handset.lossyScale.x / ms : 1f;
        if (!IsFinite(flightScale0) || flightScale0 <= 0f) flightScale0 = 1f;
        hasLensA = hasLensB = false;
        flightS = flightArc = flightBend = 0f;
        flight = true;
        landedHold = false;
        flightStandIn = null;
        takeDark = true;
        Current = this;
        dimNow = 1f;
        SetDrawn(true);
        if (Lcd != null) Lcd.ForceDark();
        lit = false;
        ScreenLight = 0f;
        swayInit = false;
        swayRegistered = true;
        swayGate = 0f;
        return true;
    }

    /// <summary>The flight's progress this frame (0 the commit, 1 landed), its arc (NDC, up) and a run's bend (0 the hand, 1 aside).</summary>
    public void SetFlight(float s, float arcNdc, float bend)
    {
        if (!flight) return;
        flightS = Mathf.Clamp01(IsFinite(s) ? s : 0f);
        flightArc = IsFinite(arcNdc) ? arcNdc : 0f;
        flightBend = Mathf.Clamp01(IsFinite(bend) ? bend : 0f);
        dimNow = Mathf.Lerp(1f, WorldDim, flightS * (1f - flightBend));
    }

    /// <summary>The take shot's stand-in, a copy of the world handset (its root, the handset's kit root's twin; null = none), from this
    /// frame posed in the drawing camera exactly where and as large as the body draws the phone (at s = 0 the handset's own pose), so
    /// the drawn phone covers it while its depth keeps the handset's contact darkening (URP's SSAO) on the desk; shrunk about the glass
    /// centre (smoothstep) to nothing by <paramref name="until"/>. The copy is the take shot's: it makes and destroys it; the body only
    /// poses it.</summary>
    public void SetFlightStandIn(Transform copy, float until)
    {
        flightStandIn = flight ? copy : null;
        flightStandInUntil = Mathf.Max(1e-3f, until);
    }

    /// <summary>The stand-in's scale on the flight at <paramref name="s"/> (and the share of the screen-space AO the drawn phone takes):
    /// 1 at s = 0, smoothstep to 0 at <paramref name="until"/> (pure: the tests call it).</summary>
    public static float FlightStandInScale(float s, float until) => 1f - Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(s / Mathf.Max(until, 1e-3f)));

    /// <summary>
    /// Where the stand-in's glass centre goes in the drawing camera (its local frame, +z ahead) so that camera sees it where and as large
    /// as the body's lens draws the glass this frame (pure: the tests call it): on the camera's ray through the glass centre's NDC under
    /// <paramref name="lens"/>, at the depth where the glass (<paramref name="relRot"/>, <paramref name="scale"/>) spans
    /// <paramref name="share"/> of the height under <paramref name="cameraProj"/>. With the lens the camera's own and the share the
    /// handset's (the commit), exactly <paramref name="relPos"/>. False for a degenerate projection.
    /// </summary>
    public static bool StandInPlace(Matrix4x4 lens, Matrix4x4 cameraProj, Vector3 relPos, Quaternion relRot, float scale, float share, Vector2 glass, out Vector3 at)
    {
        at = relPos;
        if (Mathf.Abs(cameraProj.m00) < 1e-6f || Mathf.Abs(cameraProj.m11) < 1e-6f) return false;
        var rz = Mathf.Max(relPos.z, 1e-4f);
        var u = lens.m00 * relPos.x / rz - lens.m02;
        var v = lens.m11 * relPos.y / rz - lens.m12;
        at = new Vector3((u + cameraProj.m02) * rz / cameraProj.m00, (v + cameraProj.m12) * rz / cameraProj.m11, rz);
        var share1 = cameraProj.m11 * GlassSpan(at, relRot, scale, glass) * .5f;
        if (share > 1e-6f && share1 > 1e-6f) at *= share1 / share;
        return true;
    }

    // The stand-in in the drawing camera: on that camera's ray through the glass centre as the body's lens draws it this frame, at the
    // depth where the glass would look as large as drawn, turned as the drawn phone is to its own view; then shrunk about the glass
    // centre. At s = 0 this is the handset's own pose (the body's lens is the camera's, the relative pose the handset's). At zero it is
    // switched off until the take shot destroys it.
    void PoseFlightStandIn(Camera camera, Matrix4x4 lens, Vector3 relPos, Quaternion relRot, float scale, float share)
    {
        if (flightStandIn == null) return;
        var k = FlightStandInScale(flightS, flightStandInUntil);
        var on = k > 1e-4f;
        if (flightStandIn.gameObject.activeSelf != on) flightStandIn.gameObject.SetActive(on);
        if (!on) return;
        if (!StandInPlace(lens, camera.projectionMatrix, relPos, relRot, scale, share, lcdSize, out var at)) return;
        var camT = camera.transform;
        var rot = camT.rotation * relRot * model.localRotation;
        var size = scale * model.localScale.x * k;
        flightStandIn.SetPositionAndRotation(camT.position + camT.rotation * at - rot * (lcdCentreModel * size), rot);
        flightStandIn.localScale = new Vector3(size, size, size);
    }

    /// <summary>The flight is over: <paramref name="hold"/> keeps the registered pose (the landed hold) until the core's Lift reads 1,
    /// drawn from this frame; else nothing is drawn (the pocket's bend, an abort) and the core's own Lift rules again.</summary>
    public void EndFlight(bool hold)
    {
        var was = flight;
        flight = false;
        flightStandIn = null;
        takeDark = hold && takeDark;
        if (!Supported) Shear(0f, 0f);
        transform.localScale = Vector3.one;
        prewarpWeight = 1f;
        if (hold)
        {
            landedHold = true;
            holdClock = 0f;
            eased = raise = 1f;
            wantRaised = true;
            aside = false;
            dimNow = WorldDim;
            SetDrawn(true);
            return;
        }
        landedHold = false;
        if (!was) return;
        eased = raise = 0f;
        wantRaised = false;
        dimNow = 1f;
        SetDrawn(false);
    }

    // Update while the flight runs: drawn, dark, unswayed; the panel's look follows the room at once, its light stays out.
    void UpdateFlight(bool core)
    {
        handClock += HandStep();
        SetDrawn(true);
        if (Lcd != null)
        {
            var dark = false;
            if (core)
            {
                fieldTint = !CoreLink.LooksAB;
                Lcd.SetPower(CoreLink.Dead ? FrontRoomsPhoneLcd.Power.Dead
                    : CoreLink.Segments <= 1 ? FrontRoomsPhoneLcd.Power.Low : FrontRoomsPhoneLcd.Power.On);
                Lcd.ReduceEffects = CoreLink.EffectsOff;
                dark = CoreLink.LooksAB && CoreLink.ScreenDark;
            }
            Lcd.ForceDark();
            heldLook.Step(dark, false, Lcd.ReduceEffects);
            Lcd.SetLook(heldLook.Mix);
            Lcd.Tick(core ? HandStep() : Time.deltaTime, true);
            Shader.SetGlobalVector(ScreenId, new Vector4(1f - Lcd.ShownBacklight, heldLook.Mix,
                Lcd.State == FrontRoomsPhoneLcd.Power.Dead ? 1f : 0f, 0f));
        }
        lit = false;
        ScreenLight = 0f;
        aside = false;
        swayInit = false;
        swayRegistered = true;
        swayGate = 0f;
        ScreenRegistered = true;
        handover = 1f;
        handoverFrame = Time.frameCount;
        RegisteredWeight = 1f;
        // the landing's first frame counts as the first drawn one (its wake follows the room's look at once)
        wasDrawn = false;
        prevEased = 0f;
        if (core && Current == this) CheckDrawn();
        if (core) UpdateDock();
    }

    // The flight's pose on this camera (Pose's place while it runs).
    void FlightPose(Camera camera)
    {
        var camT = camera.transform;
        var eye = camT.position;
        var camRot = camT.rotation;
        var pw = Mathf.Max(1, camera.pixelWidth);
        var ph = Mathf.Max(1, camera.pixelHeight);
        var aspect = pw / (float)ph;
        // The registered end on this camera: Pose's square branch at Lift 1 (u = 0), or the aside pose at a = the run's bend.
        GetFrame(pw, ph, out var frame, out var square);
        var lcdAspect = lcdSize.x / Mathf.Max(lcdSize.y, 1e-4f);
        var stretch = square ? Mathf.Clamp(frame.width / Mathf.Max(frame.height, 1f) / lcdAspect, 1f / MaxStretch, MaxStretch) : 1f;
        var coverH = square ? Mathf.Max(frame.height, frame.width / (lcdAspect * stretch)) : frame.height;
        var h = Mathf.Clamp(coverH / ph, .05f, 1.6f);
        var ndcX = frame.center.x / pw * 2f - 1f;
        var ndcY = frame.center.y / ph * 2f - 1f;
        var tanHalf = lcdSize.y / (2f * ViewDistance * h);
        var registered = Matrix4x4.Perspective(2f * Mathf.Atan(tanHalf) * Mathf.Rad2Deg, aspect, camera.nearClipPlane, camera.farClipPlane);
        var a = flightBend;
        AsideTurn(a, out var turn, out var dropShare, out var back);
        var sx = a > 0f ? 2f * a * AsideTravel(pw, frame, coverH / Mathf.Max(lcdSize.y, 1e-4f) * stretch) / pw : 0f;
        var sy = -2f * dropShare * coverH / ph;
        registered.m02 = -(ndcX + sx);
        registered.m12 = -(ndcY + sy);
        registered.m00 *= stretch;
        var regPos = new Vector3(0f, 0f, ViewDistance + back);
        // The commit's lens: this camera's own while the commit frame draws (each camera's size kept), else the one kept for its size.
        var s = flightS;
        Matrix4x4 commit;
        if (s <= 0f || !FindLens(pw, ph, out commit))
        {
            commit = camera.projectionMatrix;
            KeepLens(pw, ph, commit);
        }
        var lens = FlightLens(s, commit, flightRelPos0, flightRelRot0, flightScale0, registered, regPos, turn, flightArc, lcdSize,
            out var relPos, out var relRot, out var scale, out var share);
        // before this camera culls: the stand-in under the phone drawn this frame
        PoseFlightStandIn(camera, lens, relPos, relRot, scale, share);
        var viewRot = Quaternion.Slerp(camRot, camRot * Quaternion.Euler(ViewPitch, 0f, 0f), s);
        prewarp = square;
        prewarpWeight = s;
        var grow = share / Mathf.Max(h, 1e-4f);
        frameNdc = new Vector4(-lens.m02, -lens.m12, frame.width / pw * grow, coverH / ph * grow);
        SqueezeShell(Mathf.Lerp(1f, ShellSqueezeFor(registered, pw, frame.center.x), s));
        motionInit = false;
        if (Supported)
        {
            transform.localScale = new Vector3(scale, scale, scale);
            transform.SetPositionAndRotation(eye + viewRot * relPos, viewRot);
            Shear(0f, 0f);
            rig.localRotation = relRot;
            viewMatrix = Matrix4x4.Scale(new Vector3(1f, 1f, -1f)) * Matrix4x4.TRS(eye, viewRot, Vector3.one).inverse;
            projMatrix = lens;
        }
        else
        {
            // WebGL (no pass: the camera draws the phone): the world pose from the handset's to the sheared registered one, by s
            // (position about the eye, rotation, shear and scale), exact at both ends as that branch is.
            var camT2 = Mathf.Tan(camera.fieldOfView * .5f * Mathf.Deg2Rad);
            var dist = lcdSize.y / (2f * camT2 * h);
            var dir = new Vector3((ndcX + sx) * camT2 * aspect, (ndcY + sy) * camT2, 1f);
            var at = dir * (dist * (ViewDistance + back) / ViewDistance);
            var near = Mathf.Max(1f, 1.1f * camera.nearClipPlane / Mathf.Max(dist + NearestDepth(turn), 1e-4f));
            transform.SetPositionAndRotation(eye + camRot * Vector3.Lerp(flightRelPos0, at * near, s), camRot * Quaternion.Slerp(flightRelRot0, Quaternion.identity, s));
            var k = Mathf.Lerp(flightScale0, near, s);
            transform.localScale = new Vector3(k, k, k);
            Shear(dir.x * s, dir.y * s);
            rig.localRotation = Quaternion.Slerp(Quaternion.identity, turn, s);
            viewMatrix = camera.worldToCameraMatrix;
            projMatrix = camera.projectionMatrix;
        }
        poseValid = true;
    }

    /// <summary>The take's dark glass this frame: the held panel drawn as the undriven world panel (no grade solve, no vignette
    /// division) while the flight runs and after its landing until the wake's first lit frame. Why: the world handset's panel
    /// (FrontRooms/PhoneLCD, _Driven 0) is drawn while no phone is held, when this body binds no grade (the grade pass runs only while
    /// the phone is held or docked), so its unlit colour (spec 2.1, A (20, 25, 24)) goes through the camera's grade like the world
    /// (in the reception a warm olive-grey); the held panel solves its light through that grade to leave the post at the spec's colour
    /// (a cooler slate). The shader takes the solve as a switch (_FR_PhoneUnpost.x below or above 0.5), so it cannot be weighted by
    /// s; drawn unsolved until lit, the flight starts on the world panel's own pixels and the solve comes on inside the wake's first
    /// step (the backlight's 0 to 10 % changes the glass far more).</summary>
    bool RawDark => flight || (takeDark && raise > 0f && Lcd != null && Lcd.ShownBacklight <= 0f);

    bool FindLens(int w, int h, out Matrix4x4 proj)
    {
        if (hasLensA && lensSizeA.x == w && lensSizeA.y == h) { proj = lensA; return true; }
        if (hasLensB && lensSizeB.x == w && lensSizeB.y == h) { proj = lensB; return true; }
        // a size that did not draw the commit frame: the last kept
        proj = hasLensA ? lensA : lensB;
        return hasLensA || hasLensB;
    }

    void KeepLens(int w, int h, Matrix4x4 proj)
    {
        if (hasLensA && lensSizeA.x == w && lensSizeA.y == h) { lensA = proj; return; }
        if (hasLensB && lensSizeB.x == w && lensSizeB.y == h) { lensB = proj; return; }
        lensB = lensA;
        lensSizeB = lensSizeA;
        hasLensB = hasLensA;
        lensA = proj;
        lensSizeA = new Vector2Int(w, h);
        hasLensA = true;
    }

    /// <summary>
    /// The flight's lens and the handset's pose relative to the drawing camera at progress <paramref name="s"/> (pure: the tests call
    /// it). At s = 0 exactly the commit's (<paramref name="commitProj"/>, the drawing camera's own; the handset's pose relative to it),
    /// at s = 1 exactly the registered ones. Between: the pose lerped and slerped, the scale lerped to 1, the focal length (m11) chosen
    /// so the glass's size on screen (GlassSpan x m11 / 2, a share of the frame's height) runs log-linearly between the ends, the
    /// across-to-up ratio (m00 / m11) and the lens shift (-m02, -m12) linearly, plus <paramref name="arc"/> (NDC, up) on the shift.
    /// The near and far terms stay the camera's. <paramref name="share"/>: the glass's size this frame, as a share of the height.
    /// </summary>
    public static Matrix4x4 FlightLens(float s, Matrix4x4 commitProj, Vector3 relPos0, Quaternion relRot0, float scale0, Matrix4x4 registeredProj,
        Vector3 regPos, Quaternion regRot, float arc, Vector2 glass, out Vector3 relPos, out Quaternion relRot, out float scale, out float share)
    {
        s = Mathf.Clamp01(s);
        relPos = Vector3.Lerp(relPos0, regPos, s);
        relRot = Quaternion.Slerp(relRot0, regRot, s);
        scale = Mathf.Lerp(scale0, 1f, s);
        var f0 = Mathf.Abs(commitProj.m11) > 1e-6f ? commitProj.m11 : registeredProj.m11;
        var f1 = registeredProj.m11;
        var h0 = Mathf.Max(1e-5f, f0 * GlassSpan(relPos0, relRot0, scale0, glass) * .5f);
        var h1 = Mathf.Max(1e-5f, f1 * GlassSpan(regPos, regRot, 1f, glass) * .5f);
        if (s <= 0f) { share = h0; return commitProj; }
        if (s >= 1f) { share = h1; return registeredProj; }
        share = Mathf.Exp(Mathf.Lerp(Mathf.Log(h0), Mathf.Log(h1), s));
        var span = GlassSpan(relPos, relRot, scale, glass);
        var f = span > 1e-6f ? 2f * share / span : Mathf.Lerp(f0, f1, s);
        var m = registeredProj;
        m.m11 = f;
        m.m00 = f * Mathf.Lerp(commitProj.m00 / f0, registeredProj.m00 / f1, s);
        m.m02 = -(Mathf.Lerp(-commitProj.m02, -registeredProj.m02, s));
        m.m12 = -(Mathf.Lerp(-commitProj.m12, -registeredProj.m12, s) + arc);
        return m;
    }

    /// <summary>The glass's size on a screen of focal length 1 (tan units), its centre at <paramref name="pos"/> (camera-local, +z ahead):
    /// the mean of its two centre lines' projected lengths, the across one at the glass's height-to-width ratio, so a roll changes
    /// nothing and a glass square to the view measures its height.</summary>
    public static float GlassSpan(Vector3 pos, Quaternion rot, float scale, Vector2 glass)
    {
        var up = rot * new Vector3(0f, .5f * glass.y * scale, 0f);
        var across = rot * new Vector3(.5f * glass.x * scale, 0f, 0f);
        return .5f * (Span(pos + up, pos - up) + Span(pos + across, pos - across) * (glass.y / Mathf.Max(glass.x, 1e-5f)));
    }

    static float Span(Vector3 a, Vector3 b)
    {
        if (a.z <= 1e-4f || b.z <= 1e-4f) return 0f;
        var dx = a.x / a.z - b.x / b.z;
        var dy = a.y / a.z - b.y / b.z;
        return Mathf.Sqrt(dx * dx + dy * dy);
    }

    /// <summary>The post's lens pre-warp at a weight (0 none: the flight's start is warped by the post like the world; 1 the framed phone's).</summary>
    static Matrix4x4 Weighted(Matrix4x4 prewarpMatrix, float weight)
    {
        if (weight >= 1f) return prewarpMatrix;
        var m = Matrix4x4.identity;
        if (weight <= 0f) return m;
        m.m00 = Mathf.Lerp(1f, prewarpMatrix.m00, weight);
        m.m11 = Mathf.Lerp(1f, prewarpMatrix.m11, weight);
        m.m03 = prewarpMatrix.m03 * weight;
        m.m13 = prewarpMatrix.m13 * weight;
        return m;
    }

    void OnEnable()
    {
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        RenderPipelineManager.endCameraRendering += OnEndCamera;
        // A built, live body switched back on is the phone in hand again (OnDisable let Current go; nothing else gave it back, so
        // the view drew its dots with no body: Red 12-06 13:44:50). Not the title's put-away body (live false) nor one mid-Make (no
        // model yet); GoLive's Enter after this is the same writes again.
        if (live && model != null && Current == null) Enter();
    }

    void OnDisable()
    {
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.endCameraRendering -= OnEndCamera;
        if (!live) return;   // put away on the title: it bound nothing
        if (Current == this) Current = null;
        PostLink.Unbind();
    }

    void OnDestroy()
    {
        if (prebuilt == this) prebuilt = null;
        if (Current == this) Current = null;
        if (Charger != null) Destroy(Charger.gameObject);
        // live only: a body never shown wrote none of these (one put away on the title and destroyed beside a live one must not
        // give the live one's DrawBezel and AsideReady back)
        if (live && CoreDriven)
        {
            CoreLink.SetDrawBezel(true);
            CoreLink.SetAsideReady(false);
        }
        foreach (var part in shellParts)
            if (part.narrowed != null) Destroy(part.narrowed);
        raisedCopy.Release();
        if (!live) return;
        Shader.SetGlobalVector(ScreenId, Vector4.zero);
        ScreenLight = 0f;
        ScreenRegistered = true;
        RegisteredWeight = 1f;
    }

    /// <summary>The hand's clock step this frame: a tool's, else the unscaled step (the reader's hold stops the world's
    /// time, not the hand's).</summary>
    static float HandStep() => ClockStepOverride >= 0f ? ClockStepOverride : Time.unscaledDeltaTime;

    /// <summary>The longest frame the held sway integrates; a longer one starts it over from the view.</summary>
    const float SwayStepMax = .1f;

    static bool IsFinite(float v) => !float.IsNaN(v) && !float.IsInfinity(v);

    /// <summary>The axis of the move now: a tool's, else the core's (read at a press, before the phone is drawn).</summary>
    static bool AxisAsideNow() => LiftAxisOverride >= 0 ? LiftAxisOverride == 1 : CoreDriven && CoreLink.LiftAside;

    void Update()
    {
        float dt = Time.deltaTime;
        var core = CoreDriven;
        // The take shot's flight: its own frame (drawn, dark, unswayed); the pose is FlightPose's.
        if (flight)
        {
            UpdateFlight(core);
            return;
        }
        if (core)
        {
            // the core's Lift as it is (on the aside axis it comes raw, linear under the finger: A78 spec
            // 1.1), or a tool's aside progress
            eased = Mathf.Clamp01(AsideOverride >= 0f ? 1f - AsideOverride : CoreLink.Lift);
            raise = eased;
            wantRaised = eased > 0f;
        }
        else if (AsideOverride >= 0f)
        {
            eased = raise = Mathf.Clamp01(1f - AsideOverride);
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
        // The take shot's landed hold: the registered pose (Lift 1 drawn) until the core's own Lift reads 1, so the hand-over is the
        // same picture whatever the core's raise does under it; over when the core lowers, docks, or after LandedHoldMax.
        if (landedHold)
        {
            holdClock += HandStep();
            if (!core || CoreLink.Lift >= .999f || (CoreLink.HasRaised && !CoreLink.Raised) || CoreLink.Docked || holdClock > LandedHoldMax) landedHold = false;
            else
            {
                eased = raise = 1f;
                wantRaised = true;
            }
        }
        // A78: the axis matters only while the phone moves (at Lift 1 both axes pose alike, at 0 nothing is drawn). The core
        // sets its LiftAxis when a move starts and keeps it until Lift is 0 or 1 (the interaction line's GESTURE_SPEC 5.5),
        // so it is read once a move, in its first frame: its enum is boxed once a move, not every frame.
        var moving = eased > 0f && eased < 1f;
        if (!moving) axisRead = false;
        else if (!axisRead)
        {
            axisAside = core && CoreLink.LiftAside;
            axisRead = true;
        }
        aside = moving && (LiftAxisOverride >= 0 ? LiftAxisOverride == 1 : axisAside);
        // the world dim stays linear in Lift on both axes (20_design D4; A78 spec 1.6): it follows a drag 1:1
        dimNow = Mathf.Lerp(1f, WorldDim, eased);
        SetDrawn(raise > 0f);
        if (Lcd != null)
        {
            var seen = raise > 0f;
            var dark = false;
            if (core)
            {
                // the layer draws the dots (FrontRooms/PhoneDots) once the view says so; until then the view's look-A copy
                // of its mask (clear but for its ink) lies over the panel, which stays in A with the off-dot tint drawn
                // here. The panel's content itself is picked at beginCameraRendering (PickScreen), after the view's
                // LateUpdate has shown or hidden its layer.
                var looks = CoreLink.LooksAB;
                fieldTint = !looks;
                Lcd.SetPower(CoreLink.Dead ? FrontRoomsPhoneLcd.Power.Dead
                    : CoreLink.Segments <= 1 ? FrontRoomsPhoneLcd.Power.Low : FrontRoomsPhoneLcd.Power.On);
                Lcd.ReduceEffects = CoreLink.EffectsOff;
                // The light by the leave and the bring-back (ScreenLightRules); a wake starts in the room's look.
                var raiseStarted = CoreLink.TakeRaise();
                if (ScreenLightRules(seen, raiseStarted, CoreLink.TakeLower())) seen = false;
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
            Lcd.Tick(core ? HandStep() : dt, raise > 0f);
            Shader.SetGlobalVector(ScreenId, new Vector4(1f - Lcd.ShownBacklight, heldLook.Mix,
                Lcd.State == FrontRoomsPhoneLcd.Power.Dead ? 1f : 0f, 0f));
        }
        ScreenLight = Lcd != null && raise > 0f ? Lcd.ShownBacklight : 0f;
        // The take's dark glass ends at the wake's first lit frame (or when the phone goes down, or with no panel).
        if (takeDark && (raise <= 0f || Lcd == null || Lcd.ShownBacklight > 0f)) takeDark = false;
        // Down, the sway starts over from the view at the next raise (a turn made while the phone was down is not a lag to swing
        // out of: without this the bring-back's first frames whipped through it) and the body counts as registered (交互设计 12-05
        // 06:13: it hands its raised screen only while Lift > 0, and the statics now read registered while down too).
        if (raise <= 0f)
        {
            swayInit = false;
            swayRegistered = true;
            swayGate = 0f;
        }
        // The hand-over (A78 revision): registered = the last pose's raw sway within RegisteredPx / RegisteredDeg and not
        // moving aside; the layer's weight steps HandoverFrames frames each way, once a frame, before the view's LateUpdate.
        ScreenRegistered = !core || (swayRegistered && !aside);
        if (handoverFrame != Time.frameCount)
        {
            handoverFrame = Time.frameCount;
            // the layer gives way only once the panel has drawn the view's raised screen (maskOk, its last PickScreen): until then
            // the weight holds at 1, the layer stays and the sway's gate stays shut, so no frame shows neither screen
            var target = ScreenRegistered || (!aside && !maskOk) ? 1f : 0f;
            handover = Mathf.MoveTowards(handover, target, 1f / HandoverFrames);
        }
        RegisteredWeight = handover;
        wasDrawn = raise > 0f;
        if (core && Current == this) CheckDrawn();
        if (core) UpdateDock();
    }

    /// <summary>
    /// The held screen's light (A78 revision, 12-05), with the core; true in a frame that starts a wake (the look then
    /// follows the room at once, as at a raise).
    /// - Not drawn: dark, so each appearance starts dark (a vertical raise from code wakes at its press, as before).
    /// - The leave, dark first (A79; Red 12-04 23:43 "先关上再收起来（屏幕熄灭，整个手机再缩回去）"): at the core's
    ///   LowerStarted (every lower's press, RUN's included; the core then holds the drawn lift ScreenOffSeconds) or the
    ///   lift's first frame down while lit (a core without LowerStarted; on the aside axis the drag from its recognition,
    ///   the body 1:1 with the thumb and the light going out over the same 0.10 s; after a wake mid-way, past RedarkAside
    ///   more), over FrontRoomsPhoneLcd.OffSeconds.
    /// - The vertical raise: the wake on the first drawn frame (spec 8); a raise in the dark beat, the lift rising, or the
    ///   phone up at rest with the core's Raised turns the light back from where it stands.
    /// - The aside axis, "in, then on" (Red 12-05 00:39): the phone comes in dark and wakes from a &lt;= WakeFromAside on
    ///   the way in (or at rest); the bring-back's RaiseStarted wakes nothing.
    /// - At most one wake in MinWakeSeconds (photosafety): a wake due sooner waits, dark. Reduce Motion keeps all of it.
    /// </summary>
    bool ScreenLightRules(bool seen, bool raiseStarted, bool lowerStarted)
    {
        handClock += HandStep();
        if (!seen)
        {
            prevEased = eased;
            if (raiseStarted && !AxisAsideNow() && WakeAllowed()) { WakeScreen(0f); return true; }
            if (!Lcd.Waking) { Lcd.ForceDark(); lit = false; }
            return false;
        }
        var a = aside ? 1f - eased : 0f;
        var falling = eased < prevEased - 1e-5f;
        var rising = eased > prevEased + 1e-5f;
        var waking = false;
        if (lit)
        {
            if (lowerStarted || (falling && (!aside || a > wakeAside + (wakeAside > 0f ? RedarkAside : 0f))))
            {
                Lcd.Off();
                lit = false;
            }
        }
        else if (aside)
        {
            if (rising && a <= WakeFromAside && WakeAllowed()) { WakeScreen(a); waking = true; }
        }
        else
        {
            // the vertical axis, or at rest: wanted up (the core's Raised where it has it) and coming or standing up
            var wanted = RaisedOverride >= 0 ? RaisedOverride == 1 : !CoreLink.HasRaised || CoreLink.Raised;
            if (wanted && (!wasDrawn || raiseStarted || rising || eased >= 1f) && WakeAllowed())
            {
                waking = !wasDrawn;
                WakeScreen(0f);
            }
        }
        if (lit && eased >= 1f) wakeAside = 0f;
        prevEased = eased;
        return waking;
    }

    bool WakeAllowed() => handClock - lastWakeAt >= MinWakeSeconds;

    void WakeScreen(float atAside)
    {
        Lcd.Wake();
        lastWakeAt = handClock;
        wakeAside = atAside;
        lit = true;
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
    /// The screen's four corners on screen, pixels from the bottom-left (bl, br, tr, tl), for touch on the screen: the
    /// swayed or turned glass as drawn this frame (the A78 revision; the interaction line maps its taps through them while
    /// ScreenRegistered is false, by name). False while the phone is down.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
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

    // ---------------------------------------------------------------- the shell's and the lit panel's boxes at Lift 1 (design 17.5, 17.12)
    /// <summary>
    /// The visible shell's box with the phone at Lift 1: Screen px, bottom-left origin (the units of the core's ScreenRect and BodyRect),
    /// for the interaction line's marks on the raised phone (the first-take guide's clip behind the lit panel, design 17.5 and 17.12).
    /// The kit's plastic body (its Prop_PhonePlastic submesh at LOD0, read once at Build) as this body draws it at Lift 1 through its own
    /// view (the face square to the virtual view, ViewDistance from the eye, the lens framing the active area on ScreenRect): the side
    /// walls where they stand furthest out from the eye (their nearest full-width points, 4.5 mm behind the panel, so a hair inside the
    /// box at the panel's plane), the shell's own top (under the antenna's collar and knob) and its bottom end (below the frame). The
    /// rubber parts are not the shell: the volume rocker on its left side (BodyRect's 34.1 mm reach) and the antenna's knob (BodyRect's
    /// top). On the iPhone 16 Pro (design 17.5, film 3 f300) the shell's edges were measured at 466.3 and 864.0 pt.
    /// Valid (ShellMeasured) while a live body draws for the core's layer (Current, the core driving it), its plastic read, and the core's
    /// ScreenRect laid out: from the run's start, with the phone up or down (Lift 1's box does not depend on the lift), worked out at each
    /// read from the pose's own inputs (the core's ScreenRect, the screen's height, ViewDistance, the shell's squeeze), so it is the box
    /// the pose draws at Lift 1 this frame. Otherwise the fallback, the core's BodyRect (wider: the rocker, the knob, its edges rounded
    /// outward); empty without a core. No allocation.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public static Rect ShellRect
    {
        get
        {
            if (ReadingFrame(out var body, out var frame, out var viewH) && body.TryShellRectFor(frame, viewH, out var shell)) return shell;
            return CoreDriven ? CoreLink.BodyRect : default(Rect);
        }
    }

    /// <summary>
    /// The lit panel's box with the phone at Lift 1: Screen px, bottom-left origin, as ShellRect. The panel quad (FrontRooms/PhoneLCD's,
    /// the window round the active area: the kit's "lcd_window_tr" against "lcd", 46 x 60 mm on the REC handset) on the panel's plane,
    /// through the same view: the active area is ScreenRect exactly, so this is ScreenRect grown by the window's margin (2 mm a side,
    /// 4.8 % of the active area's width), the stretch included. On the iPhone 16 Pro (design 17.5) the lit panel was measured at 524.0-805.7
    /// x 15.7-383.0 pt (top-left origin). Valid (PanelMeasured) while a live body draws for the core's layer and the core's ScreenRect is
    /// laid out (as ShellRect, without the plastic's condition). Otherwise the fallback, ScreenRect grown by PanelGrowOfWidth of its width
    /// on every side (GrownPanel); empty without a core or a laid-out ScreenRect. No allocation.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public static Rect PanelRect
    {
        get
        {
            if (ReadingFrame(out var body, out var frame, out var viewH) && body.TryPanelRectFor(frame, viewH, out var panel)) return panel;
            return GrownPanel(CoreDriven ? CoreLink.ScreenRect : default(Rect));
        }
    }

    /// <summary>ShellRect is this body's own measure now (else the fallback, the core's BodyRect).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool ShellMeasured => ReadingFrame(out var body, out var frame, out var viewH) && body.TryShellRectFor(frame, viewH, out _);

    /// <summary>PanelRect is this body's own measure now (else the fallback, GrownPanel of the core's ScreenRect).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool PanelMeasured => ReadingFrame(out var body, out var frame, out var viewH) && body.TryPanelRectFor(frame, viewH, out _);

    /// <summary>PanelRect's fallback growth past ScreenRect on every side, of ScreenRect's width (the REC handset's 2 mm window margin round
    /// its 42 mm active area).</summary>
    public const float PanelGrowOfWidth = .048f;

    /// <summary>PanelRect's fallback (pure): <paramref name="screenRect"/> grown by PanelGrowOfWidth of its width on every side; empty when
    /// it is not laid out (4 px or less either way).</summary>
    public static Rect GrownPanel(Rect screenRect)
    {
        if (screenRect.width <= 4f || screenRect.height <= 4f) return default(Rect);
        var g = PanelGrowOfWidth * screenRect.width;
        return new Rect(screenRect.x - g, screenRect.y - g, screenRect.width + 2f * g, screenRect.height + 2f * g);
    }

    // The readings' frame: the live body drawing for the core's layer, the core's ScreenRect (Screen px) and the screen's height.
    static bool ReadingFrame(out FrontRoomsPhoneBody body, out Rect frame, out float viewHeight)
    {
        body = Current;
        frame = default(Rect);
        viewHeight = Screen.height;
        if (body == null || !body.live || body.model == null || !CoreDriven || viewHeight <= 0f) return false;
        frame = CoreLink.ScreenRect;
        return frame.width > 4f && frame.height > 4f;
    }

    /// <summary>
    /// The shell's box at Lift 1 for the active area framed on <paramref name="frame"/> (pixels, bottom-left origin, as the core's
    /// ScreenRect) on a view <paramref name="viewHeight"/> pixels tall: ShellRect's measure for any frame (the tests give it the 16 Pro's
    /// and the desktop's). False, and an empty box, without a laid-out frame or without the kit's plastic (no Prop_PhonePlastic slot, a
    /// mesh not readable).
    /// </summary>
    public bool TryShellRectFor(Rect frame, float viewHeight, out Rect shell)
    {
        shell = default(Rect);
        if (frame.width <= 4f || frame.height <= 4f || viewHeight <= 0f || !SolveShell(ViewDistance)) return false;
        var d = ViewDistance;
        var l = RegisteredPoint(frame, viewHeight, lcdSize, d, Squeezed(shellLeft));
        var r = RegisteredPoint(frame, viewHeight, lcdSize, d, Squeezed(shellRight));
        var b = RegisteredPoint(frame, viewHeight, lcdSize, d, shellBottom);
        var t = RegisteredPoint(frame, viewHeight, lcdSize, d, shellTop);
        shell = Rect.MinMaxRect(Mathf.Min(l.x, r.x), Mathf.Min(b.y, t.y), Mathf.Max(l.x, r.x), Mathf.Max(b.y, t.y));
        return true;
    }

    /// <summary>The lit panel's box at Lift 1 for a frame, as TryShellRectFor (PanelRect's measure). False, and an empty box, without a
    /// laid-out frame.</summary>
    public bool TryPanelRectFor(Rect frame, float viewHeight, out Rect panel)
    {
        panel = default(Rect);
        if (frame.width <= 4f || frame.height <= 4f || viewHeight <= 0f) return false;
        var d = ViewDistance;
        var lo = RegisteredPoint(frame, viewHeight, lcdSize, d, new Vector3(-windowHalf.x, -windowHalf.y, 0f));
        var hi = RegisteredPoint(frame, viewHeight, lcdSize, d, new Vector3(windowHalf.x, windowHalf.y, 0f));
        panel = Rect.MinMaxRect(Mathf.Min(lo.x, hi.x), Mathf.Min(lo.y, hi.y), Mathf.Max(lo.x, hi.x), Mathf.Max(lo.y, hi.y));
        return true;
    }

    /// <summary>
    /// Where a rig point (metres: x right, y up, z away from the eye; the origin the glass centre) lands on screen with the phone at
    /// Lift 1 (pure: the tests call it): Pose's square branch with the raise done, no aside and no sway, for the active area
    /// <paramref name="lcd"/> (metres) framed on <paramref name="frame"/> (pixels, bottom-left origin) on a view
    /// <paramref name="viewHeight"/> pixels tall, the rig <paramref name="viewDistance"/> ahead of the eye and square to its view. The
    /// frame's centre + (x x the stretch, y) x the pixels a metre at the panel's plane (the frame's height over the active area's,
    /// with Pose's 0.05-1.6 view heights) x viewDistance / (viewDistance + z): the lens-shifted projection's own arithmetic.
    /// </summary>
    public static Vector2 RegisteredPoint(Rect frame, float viewHeight, Vector2 lcd, float viewDistance, Vector3 point)
    {
        var lcdAspect = lcd.x / Mathf.Max(lcd.y, 1e-4f);
        var stretch = Mathf.Clamp(frame.width / Mathf.Max(frame.height, 1f) / lcdAspect, 1f / MaxStretch, MaxStretch);
        var coverH = Mathf.Max(frame.height, frame.width / (lcdAspect * stretch));
        var vh = Mathf.Max(viewHeight, 1f);
        var h = Mathf.Clamp(coverH / vh, .05f, 1.6f);
        var perMetre = h * vh / Mathf.Max(lcd.y, 1e-4f) * viewDistance / Mathf.Max(viewDistance + point.z, 1e-4f);
        return new Vector2(frame.center.x + point.x * stretch * perMetre, frame.center.y + point.y * perMetre);
    }

    // A side point as the shell draws it now: past shellKeep across, the side band narrowed by the squeeze (1 in play).
    Vector3 Squeezed(Vector3 p)
    {
        var ax = Mathf.Abs(p.x);
        if (ax > shellKeep) p.x = Mathf.Sign(p.x) * (shellKeep + (ax - shellKeep) * shellSqueeze);
        return p;
    }

    /// <summary>The kit slot of the phone's plastic body (the shell, its battery, the screen's surround, the antenna's collar).</summary>
    public const string ShellSlot = "Prop_PhonePlastic";

    // Build, once: the lit panel's half size from the kit's anchors (the window round the active area; the REC handset's 23 x 30 mm by
    // default) and the plastic's points in the rig's frame, from the drawn level's meshes (LOD0; the kit is imported readable for
    // SqueezeShell). Allocates its lists once, here only.
    void ReadOutline(FrontRoomsKitLibrary.Info info)
    {
        if (info != null && info.TryAnchor("lcd", out var c) && info.TryAnchor("lcd_window_tr", out var w))
        {
            var half = new Vector2(Mathf.Abs(w.x - c.x), Mathf.Abs(w.y - c.y));
            if (half.x > 1e-4f && half.y > 1e-4f) windowHalf = half;
        }
        shellPoints.Clear();
        shellAt = -1f;
        try
        {
            // the levels the phone does not draw (Build forced its LOD groups to 0)
            var skip = new List<Renderer>();
            foreach (var lod in lods)
            {
                if (lod == null) continue;
                var levels = lod.GetLODs();
                for (var l = 1; l < levels.Length; l++)
                    if (levels[l].renderers != null) skip.AddRange(levels[l].renderers);
            }
            var verts = new List<Vector3>();
            var tris = new List<int>();
            var mats = new List<Material>();
            var worldToRig = rig.worldToLocalMatrix;
            foreach (var r in renderers)
            {
                if (r == null || skip.Contains(r)) continue;
                var mf = r.GetComponent<MeshFilter>();
                var mesh = mf != null ? mf.sharedMesh : null;
                if (mesh == null || !mesh.isReadable) continue;
                r.GetSharedMaterials(mats);
                var toRig = worldToRig * mf.transform.localToWorldMatrix;
                verts.Clear();
                mesh.GetVertices(verts);
                var taken = new bool[verts.Count];
                for (var s = 0; s < mesh.subMeshCount && s < mats.Count; s++)
                {
                    if (mats[s] == null || !mats[s].name.StartsWith(ShellSlot, StringComparison.Ordinal)) continue;
                    tris.Clear();
                    mesh.GetTriangles(tris, s);
                    for (var i = 0; i < tris.Count; i++)
                    {
                        var v = tris[i];
                        if (v < 0 || v >= taken.Length || taken[v]) continue;
                        taken[v] = true;
                        shellPoints.Add(toRig.MultiplyPoint3x4(verts[v]));
                    }
                }
            }
        }
        catch (Exception e)
        {
            // no outline is a fallback reading (BodyRect), never a failed body
            Debug.LogException(e);
            shellPoints.Clear();
        }
    }

    // The shell's silhouette for the eye d metres from the rig, square to it (Lift 1): left and right the plastic points furthest out
    // (x / (d + z): the side walls' nearest full-width points); bottom and top where the plastic stands furthest out in both outer thirds
    // across (the antenna's collar, plastic too, stands in one third only, so the top is the shell's own). Solved once a distance (no
    // allocation). False without the plastic.
    bool SolveShell(float d)
    {
        if (shellPoints.Count == 0) return false;
        if (shellAt >= 0f && Mathf.Abs(d - shellAt) < 1e-6f) return true;
        float xMin = float.MaxValue, xMax = float.MinValue;
        for (var i = 0; i < shellPoints.Count; i++)
        {
            var x = shellPoints[i].x;
            if (x < xMin) xMin = x;
            if (x > xMax) xMax = x;
        }
        var third = (xMax - xMin) / 3f;
        float left = float.MaxValue, right = float.MinValue, lowL = float.MaxValue, lowR = float.MaxValue, highL = float.MinValue, highR = float.MinValue;
        Vector3 pLeft = default(Vector3), pRight = default(Vector3), pLowL = default(Vector3), pLowR = default(Vector3), pHighL = default(Vector3), pHighR = default(Vector3);
        for (var i = 0; i < shellPoints.Count; i++)
        {
            var p = shellPoints[i];
            var q = d + p.z;
            if (q <= 1e-4f) continue;
            var tx = p.x / q;
            var ty = p.y / q;
            if (tx < left) { left = tx; pLeft = p; }
            if (tx > right) { right = tx; pRight = p; }
            if (p.x <= xMin + third)
            {
                if (ty < lowL) { lowL = ty; pLowL = p; }
                if (ty > highL) { highL = ty; pHighL = p; }
            }
            if (p.x >= xMax - third)
            {
                if (ty < lowR) { lowR = ty; pLowR = p; }
                if (ty > highR) { highR = ty; pHighR = p; }
            }
        }
        if (left == float.MaxValue || lowL == float.MaxValue || lowR == float.MaxValue) return false;
        shellLeft = pLeft;
        shellRight = pRight;
        // the higher of the two thirds' lowest points, the lower of their highest
        shellBottom = lowL >= lowR ? pLowL : pLowR;
        shellTop = highL <= highR ? pHighL : pHighR;
        shellAt = d;
        return true;
    }

    // A rig point on screen. The rig, not the root: the hand's turn and WebGL's shear stand between them (the matrix is
    // exact under the shear, where Transform's own rotation is not).
    bool Project(Camera camera, Vector3 local, out Vector2 pixel)
    {
        pixel = default;
        var rect = camera.pixelRect;
        var world = rig.localToWorldMatrix.MultiplyPoint3x4(local);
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
        // the panel's plane (rig z = 0) through the rig's matrices, exact under the hand's turn and WebGL's shear
        var toWorld = rig.localToWorldMatrix;
        var plane = new Plane(Vector3.Cross(toWorld.MultiplyVector(Vector3.up), toWorld.MultiplyVector(Vector3.right)).normalized,
            toWorld.MultiplyPoint3x4(Vector3.zero));
        var ray = new Ray(a, (b - a).normalized);
        if (!plane.Raycast(ray, out var enter)) return false;
        var local = rig.worldToLocalMatrix.MultiplyPoint3x4(ray.GetPoint(enter));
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
        if (flight)
        {
            FlightPose(camera);
            return;
        }
        var camT = camera.transform;
        var eye = camT.position;
        var camRot = camT.rotation;
        var pw = Mathf.Max(1, camera.pixelWidth);
        var ph = Mathf.Max(1, camera.pixelHeight);
        var aspect = pw / (float)ph;

        GetFrame(pw, ph, out var frame, out var square);
        prewarp = square;
        prewarpWeight = 1f;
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
        // A78, the set-aside (20_design D15; A78 spec 1.2): on the aside axis there is no vertical slide and
        // the phone goes by the aside progress a = 1 - Lift: its screen's centre right by exactly a x AsideTravelPx (sx,
        // NDC: the lens shift, so the screen stays 1:1 under the finger), and from a = AsideStill the hand's turn about the
        // screen's centre and its dip (sy, NDC; a share of the glass's height, so it dips alike on every display). At a = 0
        // all of it is 0: exactly the registered pose, where the layer takes over.
        var a = aside ? 1f - eased : 0f;
        var u = aside ? 0f : 1f - eased;
        AsideTurn(a, out var turn, out var dropShare, out var back);
        var sx = a > 0f ? 2f * a * AsideTravel(pw, frame, coverH / Mathf.Max(lcdSize.y, 1e-4f) * stretch) / pw : 0f;
        var sy = -2f * dropShare * coverH / ph;
        Vector3 posV;
        Quaternion rotV;
        if (square)
        {
            // Registration with the screen-space layer: the face square to the view, still; the raise slides the whole
            // phone, so at Lift L it draws (1 - L) x its top's height above the frame's bottom lower (BodyRect.yMax).
            // The aside's shift and dip are lens shifts too; the shell keeps the unshifted centre (its place at Lift 1).
            // The aside's retreat (back) moves the rig away along the view's axis: the screen's centre stays on its lens
            // shift (under the thumb) and the phone shrinks about it. Held at rest, the sway (HeldSway) on the rig, once the
            // panel's own dots have taken over from the layer (swayGate).
            var topNdc = ndcY + bodyTop / Mathf.Max(lcdSize.y, 1e-4f) * 2f * h;
            var slide = u * (topNdc + 1f);
            proj.m02 = -(ndcX + sx);
            proj.m12 = -(ndcY - slide + sy);
            proj.m00 *= stretch;
            SwayStep(camera, dt, CoreDriven && eased > 0f, coverH / Mathf.Max(lcdSize.y, 1e-4f));
            posV = new Vector3(0f, 0f, ViewDistance + back) + swayPos * swayGate;
            rotV = turn * Quaternion.Euler(swayEuler * swayGate);
            motionInit = false;
            frameNdc = new Vector4(ndcX + sx, ndcY - slide + sy, frame.width / pw, coverH / ph);
            SqueezeShell(ShellSqueezeFor(proj, pw, frame.center.x));
        }
        else
        {
            proj.m02 = -(ndcX + sx);
            proj.m12 = -(ndcY + sy);   // lens shift: the screen's centre to its place (NDC, +1 at the top), and the aside's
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

            // The raise: up from below the frame, face tilted up while low, settling to the held lean. The aside's turn
            // stands in the view's axes, on the held lean.
            posV = new Vector3(bobX, bobY - .18f * u, ViewDistance - .03f * u + back);
            rotV = Quaternion.Euler(lagPitch, lagYaw, 0f);
            posV = rotV * posV;
            rotV = rotV * turn * Quaternion.Euler(FaceTilt + 38f * u, 0f, FaceRoll + 4f * u);
        }

        if (Supported)
        {
            // the root at the screen's centre in the view's frame, the phone's own turn on the rig (the world pose the root
            // alone carried before A78); the shear hosts stay identity
            transform.SetPositionAndRotation(eye + viewRot * posV, viewRot);
            Shear(0f, 0f);
            rig.localRotation = rotV;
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
            var dir = new Vector3((ndcX + sx) * camT2 * aspect, (ndcY - slide + sy) * camT2, 1f);
            // the aside's retreat along the ray (WebGL's desktop runs the aside since 12-05, D2)
            var at = dir * (dist * (ViewDistance + back) / ViewDistance);
            // Square, the face stays parallel to the image plane and the rig is sheared by the lens shift it stands at
            // (kx, ky = dir.x, dir.y at dir.z 1): the camera's own projection then draws the phone as natively, its
            // side and top walls on the eye's rays (A78's 1b place, from 125 %, showed 12-19 px of inner wall; A78 spec
            // section 5), the panel's plane unmoved, and the aside's turn below the shear (A78 code study a.5). Not
            // square (no core), the face turns to the eye as before, the turn on the held lean.
            var face = square ? Quaternion.identity : Quaternion.FromToRotation(Vector3.forward, dir.normalized);
            var own = square ? turn : turn * Quaternion.Euler(FaceTilt + 38f * u, 0f, FaceRoll);
            var drop = square ? Vector3.zero : new Vector3(0f, -.18f * u * dist / ViewDistance, 0f);
            // The near plane (A78 code study d.3): at 175-200 % the front stood 0.048-0.055 m from the eye, inside the
            // camera's 0.06 m, and was cut. The whole phone scales about the eye until its nearest point (as posed) is
            // 1.1 x the near plane away: the same picture (similar triangles), 1.19 at 175 %, 1.37 at 200 %, 1 to 125 %.
            var s = Mathf.Max(1f, 1.1f * camera.nearClipPlane / Mathf.Max(dist + NearestDepth(face * own), 1e-4f));
            transform.SetPositionAndRotation(eye + camRot * ((at + drop) * s), camRot * face);
            transform.localScale = new Vector3(s, s, s);
            if (square) Shear(dir.x, dir.y);
            else Shear(0f, 0f);
            rig.localRotation = own;
            viewMatrix = camera.worldToCameraMatrix;
            projMatrix = camera.projectionMatrix;
        }
        poseValid = true;
    }

    static float Wrap(float a) => a > 180f ? a - 360f : a;

    /// <summary>The hand's turn and dip at aside progress <paramref name="a"/> (20_design D15; A78 spec 1.2 and section
    /// 3): none up to AsideStill, so a drag starts as a pure slide; then by r = (a - AsideStill) / (1 - AsideStill)
    /// Unity's Euler about the screen's centre (x: the top tips back; y: the face turns toward the player's body, the
    /// phone's outer right wall showing; z negative: the top tips clockwise) and the dip as a share of the glass's
    /// height. The REC (Swing): 16, 34 and -5 degrees x r^1.6, r^1.6, r^1.3, the dip 0.12 x r^2; seen where the body
    /// leaves the frame, 29-30 degrees toward the body, 16 back, 11 clockwise. The roll leads (the forearm's swing), the
    /// face's turn grows as the elbow opens, the dip comes late. The face turns toward the body because a right hand
    /// letting go turns it that way, and with the turn the other way the battery's back corner (35 mm behind the glass)
    /// swings left and an 18 pt sliver stays on screen at a = 1. Hip (option C): 22, 40 and -12 degrees x r^1.6, r^1.6,
    /// r^1.2, the dip 0.45 x r^1.6. Slide (option B) and Reduce Motion (the OS switch or CAMERA MOTION 0 %; A78 spec
    /// section 2): the slide alone, no turn and no dip (the finger still drives it).
    /// <paramref name="back"/> (the A78 revision, Red 12-04 23:43 "整个手机再缩回去"): the retreat away from the eye, metres
    /// along the view's axis, so the phone shrinks in perspective as the hand takes it: A 0.10 x r^1.3 (x 0.97 of its size
    /// at a 0.35, x 0.86 at 0.6, x 0.77 where it leaves, about a 0.92), C 0.12 x r^1.3; with the roll it leads the turn, as
    /// the arm draws in before the wrist relaxes. None for B and under Reduce Motion.</summary>
    void AsideTurn(float a, out Quaternion turn, out float drop, out float back)
    {
        turn = Quaternion.identity;
        drop = 0f;
        back = 0f;
        turnShare = 0f;
        if (a <= AsideStill || AsideOption == AsideStyle.Slide || FrontRoomsHandheld.ReduceMotion) return;
        var r = Mathf.Clamp01((a - AsideStill) / (1f - AsideStill));
        turnShare = r;
        var lead = Mathf.Pow(r, 1.3f);
        if (AsideOption == AsideStyle.Hip)
        {
            var e = Mathf.Pow(r, 1.6f);
            turn = Quaternion.Euler(22f * e, 40f * e, -12f * Mathf.Pow(r, 1.2f));
            drop = .45f * e;
            back = .12f * lead;
            return;
        }
        var k = Mathf.Pow(r, 1.6f);
        turn = Quaternion.Euler(16f * k, 34f * k, -5f * lead);
        drop = .12f * r * r;
        back = .10f * lead;
    }

    static float Tanh(float x)
    {
        if (x > 9f) return 1f;
        if (x < -9f) return -1f;
        var e = Mathf.Exp(2f * x);
        return (e - 1f) / (e + 1f);
    }

    /// <summary>
    /// The held sway (the A78 revision, 12-05; Red 12-04 23:43: the phone sways and tilts with the player's movement, and
    /// its tilt follows the momentum of a turn): at rest on the raise (<paramref name="atRest"/>: the core's Lift at 1, not
    /// aside), natively, without Reduce Motion, scaled by CAMERA MOTION. Integrated once a frame (dt 0 for a second pose
    /// in the same frame), on the hand's clock when a tool sets one.
    /// - The turn: the hand's yaw and pitch follow the view's on a spring (16 rad/s, damping 0.8: no visible overshoot,
    ///   settled in about 0.3 s), the lag passed through tanh at 15 degrees, so a fast turn saturates and a mouse flick
    ///   never throws the phone off: it trails the turn by up to 2.6 % of the glass's height across (about 9 pt on an
    ///   iPhone 16 Pro) and 1.8 % up or down, its face turned 1.5 degrees against the turn, its top lagging 2 degrees
    ///   behind it (a turn to the right rolls it anticlockwise) and tipping 1.2 degrees against a pitch.
    /// - The walk: an envelope of the eye's ground speed against the slow gait's 1.44 m/s (up in 0.15 s, down in 0.06 s,
    ///   so a stop stills it at once), its phase from the distance walked (a step each 0.62 m, longer toward a run's 1.1 m), and
    ///   by the direction of travel against the facing (Red 12-05 02:19, 系统设计's chat: "如果是直着向前跑就应该上下摆幅大雨左右
    ///   摆幅，如果是转弯但是没有走路则只有左右摆幅"): straight ahead or back a bob of 1.6 % of the glass each step, lowest at the
    ///   footfall with half a hop's sharp bottom, against a 0.6 % sway and a 0.5 degree rock each stride; a sidestep 0.64 % up
    ///   and down against 1.4 % and 1 degree; between, blended by the share; a turn on the spot no bob at all, only the turn's
    ///   sideways lag. Past the slow gait (RUN's first steps as the phone swings away) the bob grows to x 1.5. Not only at rest:
    ///   while the phone is drawn (the set-aside and a raise too), always behind the gate below.
    /// - Registration: the raw sway within RegisteredPx at the glass (its corners included) and RegisteredDeg, two frames
    ///   running, snaps to exactly the still pose (the springs onto the view), so the layer reads pixel-exact standing.
    /// - The gate: the sway shows only once the panel's own dots have taken over (RegisteredWeight 0 and the view's raised
    ///   screen taken), opening over 0.1 s; it shuts at registration. A core that hands no raised screen while the body
    ///   is off registration (one before the A78 build) never sees the phone sway.
    /// </summary>
    void SwayStep(Camera camera, float dt, bool atRest, float pxPerMetre)
    {
        var camT = camera.transform;
        var e = camT.rotation.eulerAngles;
        // not Live (a pause, a close-up, caught): settled, so the peek's glass meets the panel (交互设计 12-05 10:00, (c)); the reader's
        // hold keeps Live true at timeScale 0, and the sway steps on the hand's unscaled clock below, so it settles there too (O2)
        var amount = !atRest || !HeldSway || !Supported || FrontRoomsHandheld.ReduceMotion || (CoreDriven && !CoreLink.Live) ? 0f
            : Mathf.Clamp01(FrontRoomsSettings.CameraMotionPercent / 100f);
        // once a frame on the hand's clock (a tool's, else unscaled): the reader's hold (timeScale 0) still settles it, and a second
        // pose in the same frame (a capture) integrates nothing
        var first = swayStepFrame != Time.frameCount;
        swayStepFrame = Time.frameCount;
        var step = !first ? 0f : ClockStepOverride >= 0f ? ClockStepOverride : Time.unscaledDeltaTime;
        var yawC = e.y;
        var pitchC = Wrap(e.x);
        // a frame longer than SwayStepMax (a hitch, a pause of the app, the first raise's compile) is not a turn the hand follows: the
        // springs (16 rad/s) integrate stably only to about 1/10 s a step, and a long one could overflow them into a body drawn nowhere
        if (!swayInit || amount <= 0f || step > SwayStepMax)
        {
            SwayReset(yawC, pitchC, camT.position, amount > 0f);
            return;
        }
        if (step > 0f)
        {
            // a cut or a teleport (a lag past 120 degrees, a step past 1 m) starts the sway over instead of flinging it; a mouse
            // flick at 600 degrees a second lags about 60 (2 x 0.8 x 600 / 16), already saturated by the tanh, so it never snaps
            if (Mathf.Abs(Mathf.DeltaAngle(yawP, yawC)) > 120f || Mathf.Abs(Mathf.DeltaAngle(pitchP, pitchC)) > 120f)
            {
                SwayReset(yawC, pitchC, camT.position, true);
                return;
            }
            const float W = 16f, Z = .8f;
            var n = Mathf.Clamp(Mathf.CeilToInt(step * 120f), 1, 12);
            var hstep = step / n;
            var dYaw = Mathf.DeltaAngle(viewYaw, yawC);
            var dPitch = Mathf.DeltaAngle(viewPitch, pitchC);
            // a snap of the view (over 45 degrees in one frame: a cut, a respawn, a scripted look) is not a turn the hand follows
            if (Mathf.Abs(dYaw) > 45f || Mathf.Abs(dPitch) > 45f)
            {
                SwayReset(yawC, pitchC, camT.position, true);
                return;
            }
            for (var i = 1; i <= n; i++)
            {
                var yc = viewYaw + dYaw * i / n;
                var pc = viewPitch + dPitch * i / n;
                yawV += (W * W * Mathf.DeltaAngle(yawP, yc) - 2f * Z * W * yawV) * hstep;
                yawP += yawV * hstep;
                pitchV += (W * W * Mathf.DeltaAngle(pitchP, pc) - 2f * Z * W * pitchV) * hstep;
                pitchP += pitchV * hstep;
            }
            var eye = camT.position;
            var walked = eye - swayEye;
            walked.y = 0f;
            swayEye = eye;
            var dist = walked.magnitude;
            if (dist > 1f) dist = 0f;
            var speed = dist / step;
            var target = Mathf.Clamp01(speed / SwayWalkSpeed);
            walkEnv = Mathf.Lerp(walkEnv, target, 1f - Mathf.Exp(-step / (target > walkEnv ? .15f : .06f)));
            // the direction of travel against the facing (Red 12-05 02:19): ahead or back is the forward share, a sidestep the side share
            var ahead = camT.forward;
            ahead.y = 0f;
            if (ahead.sqrMagnitude < 1e-6f) { ahead = camT.up; ahead.y = 0f; }
            var fwdNow = gaitFwd;
            if (dist > 1e-5f && ahead.sqrMagnitude > 1e-6f) fwdNow = Mathf.Abs(Vector3.Dot(walked / dist, ahead.normalized));
            gaitFwd = Mathf.Lerp(gaitFwd, fwdNow, 1f - Mathf.Exp(-step / .15f));
            // past the slow gait (RUN's first steps, as the phone swings away): longer strides and a bigger bounce
            runShare = Mathf.Lerp(runShare, Mathf.Clamp01((speed - SwayWalkSpeed) / (3.2f - SwayWalkSpeed)), 1f - Mathf.Exp(-step / .1f));
            swayPhase = Mathf.Repeat(swayPhase + dist / Mathf.Lerp(.62f, 1.1f, runShare) * Mathf.PI * 2f, Mathf.PI * 4f);
        }
        if (!IsFinite(yawP) || !IsFinite(yawV) || !IsFinite(pitchP) || !IsFinite(pitchV))
        {
            SwayReset(yawC, pitchC, camT.position, true);
            return;
        }
        viewYaw = yawC;
        viewPitch = pitchC;
        var ty = Tanh(Mathf.DeltaAngle(yawP, yawC) / 15f);
        var tp = Tanh(Mathf.DeltaAngle(pitchP, pitchC) / 15f);
        // the gait (Red 12-05 02:19: walking straight ahead the phone bobs up and down more than it sways; turning without walking it
        // only sways side to side, which the turn's lag gives): the bob lowest at each footfall, half a hop's sharp bottom and half a
        // walk's round one; the sway and the rock each stride, the sidestep's larger
        var side = Mathf.Sin(swayPhase * .5f) * walkEnv;
        var bob = Mathf.Lerp(-Mathf.Cos(swayPhase), 2f * Mathf.Abs(Mathf.Sin(swayPhase * .5f)) - 1f, .5f) * walkEnv;
        var sideShare = Mathf.Sqrt(Mathf.Max(0f, 1f - gaitFwd * gaitFwd));
        var bobAmp = .016f * (.4f + .6f * gaitFwd) * (1f + .5f * runShare);
        var sideAmp = .006f * gaitFwd + .014f * sideShare;
        var rockAmp = .5f * gaitFwd + 1f * sideShare;
        var g = lcdSize.y;
        swayPos = new Vector3(g * (-.026f * ty + sideAmp * side), g * (.018f * tp + bobAmp * bob), 0f) * amount;
        swayEuler = new Vector3(-1.2f * tp, -1.5f * ty, 2f * ty - rockAmp * side) * amount;
        // registration: the centre's shift plus the turn at the glass's corner, in px; and the largest angle
        var halfDiag = .5f * Mathf.Sqrt(lcdSize.x * lcdSize.x + lcdSize.y * lcdSize.y);
        var angle = Mathf.Max(Mathf.Abs(swayEuler.x), Mathf.Max(Mathf.Abs(swayEuler.y), Mathf.Abs(swayEuler.z)));
        var px = (Mathf.Max(Mathf.Abs(swayPos.x), Mathf.Abs(swayPos.y)) + angle * Mathf.Deg2Rad * halfDiag) * pxPerMetre;
        var within = px < RegisteredPx && angle < RegisteredDeg;
        if (within && swayRegistered)
        {
            // standing still: exactly the still pose, the springs kept on the view (a drift under about 5 degrees a second
            // stays registered; a turn or a step leaves it within a frame)
            SwayReset(yawC, pitchC, camT.position, true);
            return;
        }
        if (step > 0f) registeredFrames = within ? registeredFrames + 1 : 0;
        if (within && registeredFrames >= 2)
        {
            SwayReset(yawC, pitchC, camT.position, true);
            return;
        }
        swayRegistered = false;
        if (step > 0f) swayGate = handover <= 0f && maskOk ? Mathf.MoveTowards(swayGate, 1f, step / .1f) : 0f;
    }

    // The sway onto the still pose: the springs on the view, nothing walked, the gate shut, registered.
    void SwayReset(float yawC, float pitchC, Vector3 eye, bool init)
    {
        swayInit = init;
        yawP = viewYaw = yawC;
        pitchP = viewPitch = pitchC;
        yawV = pitchV = 0f;
        walkEnv = 0f;
        swayEye = eye;
        swayPos = Vector3.zero;
        swayEuler = Vector3.zero;
        swayGate = 0f;
        swayRegistered = true;
        registeredFrames = 0;
    }

    /// <summary>
    /// AsideTravelPx in the drawing camera's pixels: how far the screen moves from up to aside (A78 spec 1.3,
    /// section 7.1). A tool's value; else the core's (Screen px, as ScreenRect); else the agreed rule on the view's own
    /// right edge, not the safe area's: right edge - BodyRect.xMin + AsideMargin x BodyRect.width, BodyRect being a tool's,
    /// the core's, or this body's own reach at its place (<paramref name="pxPerMetre"/> across, at the screen's plane).
    /// </summary>
    float AsideTravel(int pw, Rect frame, float pxPerMetre)
    {
        if (AsideTravelPxOverride > 0f) return AsideTravelPxOverride;
        var toCamera = Screen.width > 0 ? pw / (float)Screen.width : 1f;
        if (CoreDriven)
        {
            var core = CoreLink.AsideTravelPx;
            if (core > 0f) return core * toCamera;
        }
        float left, width;
        var br = BodyRectOverride.width > 4f ? BodyRectOverride : default(Rect);
        if (br.width <= 4f && CoreDriven)
        {
            var c = CoreLink.BodyRect;
            br = new Rect(c.x * toCamera, c.y, c.width * toCamera, c.height);
        }
        if (br.width > 4f)
        {
            left = br.xMin;
            width = br.width;
        }
        else
        {
            left = frame.center.x - DrawnReach(bodyLeft) * pxPerMetre;
            width = (DrawnReach(bodyLeft) + DrawnReach(bodyRight)) * pxPerMetre;
        }
        return Mathf.Max(0f, pw - left + AsideMargin * width);
    }

    /// <summary>The nearest point of the body toward the eye (metres along the rig's z, negative in front of the panel)
    /// with the rig turned by <paramref name="turn"/>: the eight corners of its box.</summary>
    float NearestDepth(Quaternion turn)
    {
        var z = float.PositiveInfinity;
        for (var i = 0; i < 8; i++)
        {
            var c = new Vector3((i & 1) == 0 ? -bodyLeft : bodyRight, (i & 2) == 0 ? bodyBottom : bodyTop,
                (i & 4) == 0 ? -bodyFront : bodyBack);
            z = Mathf.Min(z, (turn * c).z);
        }
        return z;
    }

    /// <summary>
    /// WebGL's shear (A78 code study d.2): x += kx z, y += ky z in the rig's frame, made of the two shear hosts as
    /// S = U diag(s1, 1, s2) V^T: k = |(kx, ky)|, phi = atan2(ky, kx), theta = atan2(2, k) / 2, s1,2 = (sqrt(k^2 + 4) +- k)
    /// / 2, U = Rz(phi) Ry(-theta), V = Rz(phi) Ry(theta - 90 degrees) (Unity's rotations; checked offline against the
    /// shear to 2e-15 over 20,000 random (kx, ky)). Unity draws a non-uniform scale under a rotated child as this skew, its
    /// normals through the inverse matrix, so the face keeps its own normal. Identity for no shear (natively).
    /// </summary>
    void Shear(float kx, float ky)
    {
        var k = Mathf.Sqrt(kx * kx + ky * ky);
        if (k < 1e-6f)
        {
            if (!sheared) return;
            sheared = false;
            shearA.localRotation = Quaternion.identity;
            shearA.localScale = Vector3.one;
            shearB.localRotation = Quaternion.identity;
            return;
        }
        sheared = true;
        var spin = Quaternion.Euler(0f, 0f, Mathf.Atan2(ky, kx) * Mathf.Rad2Deg);
        var theta = .5f * Mathf.Atan2(2f, k) * Mathf.Rad2Deg;
        var root = Mathf.Sqrt(k * k + 4f);
        shearA.localRotation = spin * Quaternion.Euler(0f, -theta, 0f);
        shearA.localScale = new Vector3((root + k) * .5f, 1f, (root - k) * .5f);
        shearB.localRotation = Quaternion.Inverse(spin * Quaternion.Euler(0f, theta - 90f, 0f));
    }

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
        // the rig's frame (the turn host's, A78: the parts sit in it as they sat in the root's before)
        var worldToRig = rig.worldToLocalMatrix;
        for (var i = 0; i < shellParts.Count; i++)
        {
            var part = shellParts[i];
            if (part.filter == null || part.original == null) continue;
            if (k >= 1f || !part.original.isReadable)
            {
                part.filter.sharedMesh = part.original;
                continue;
            }
            var toRig = worldToRig * part.filter.transform.localToWorldMatrix;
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

    /// <summary>
    /// The held panel's content this frame (A78; 20_design D15; A78 spec 1.7 and 7.2), picked at beginCameraRendering,
    /// after every LateUpdate: while the phone moves on the aside axis and the view hands its raised screen (its layer
    /// hidden while the glass is turned) the panel draws the whole screen itself, a copy of that mask and the view's strip
    /// in the layer's own shading (FrontRooms/PhoneLCD mode 3), its look, backlight and dead state this body's as the
    /// layer's are; otherwise the field under the layer (mode 0, or 1 with the off-dot tint while the view does not draw
    /// through PhoneDots). The view's hide is "aside axis and Lift below 1" (their GESTURE_SPEC 5.4), the same Lift in the
    /// same frame as this body's aside, so no frame shows both dot layers (look B: double light, a flash) or neither. Both are
    /// required: a raised screen handed only during the hide (the A78 spec's 7.2) leaves the view's condition the one that
    /// counts; one that is always there, as the docked screen is (their BUILD_BRIEF calls it "the current R8 mask"), would
    /// otherwise draw 3D dots under the layer at rest. A raised screen that cannot be copied (no R8 mask: the view's
    /// fallback) leaves the field.
    /// </summary>
    void PickScreen()
    {
        if (Lcd == null || !CoreDriven) return;
        // The A78 revision: the panel's own dots also while the held phone sways and through the hand-over (the layer at
        // RegisteredWeight, the panel's dots at 1 - it; while the glass turns aside at full, the layer hidden). Where the
        // view stops handing its raised screen the moment the body is registered again, the hand-over's last frames show
        // the panel's copy from a frame or two before (a picture under 50 ms old).
        // The take shot's landed hold under the core's IN on the aside axis: the view hides its layer (aside, Lift below 1), so the panel
        // draws the raised screen itself, at full, as while the glass turns aside.
        var holdOwn = landedHold && CoreLink.LiftAside && CoreLink.Lift < 1f;
        var own = aside || holdOwn || !swayRegistered || handover < 1f;
        var mask = !own ? null : RaisedMaskOverride != null ? RaisedMaskOverride : CoreLink.RaisedScreen;
        if (mask != null && !MaskSizeOk(mask)) mask = null;
        var strip = RaisedStripOverride != null ? RaisedStripOverride : CoreLink.StripTexture;
        var weight = aside || holdOwn ? 1f : 1f - handover;
        if (mask != null && raisedCopy.Take(mask))
        {
            maskOk = true;
            maskFrame = Time.frameCount;
            // the gap's steps (the layer's, right at registration) give way to the smooth rule within the turn's first third
            Lcd.ShowRaised(raisedCopy.Texture, strip, 3f * turnShare, weight);
            return;
        }
        maskOk = false;
        if (own && !aside && handover < 1f && raisedCopy.Texture != null && Time.frameCount - maskFrame <= HandoverFrames + 1)
        {
            Lcd.ShowRaised(raisedCopy.Texture, strip, 3f * turnShare, weight);
            return;
        }
        Lcd.ShowField(fieldTint);
    }

    // The view's raised screen must be the panel's own grid (144 x 192 dots, or the half-dot 288 x 384): the panel takes its row count
    // from the mask, so a taller canvas (a scroll buffer) would be squeezed into the glass and its lines would land on the strip
    // (系统设计 12-05 02:4x, on Red's crop: 12-dot rows for 14, 192 / 224). Any other size is refused, logged once a size, and the panel
    // shows the field; the view should hand the visible 144 x 192 window.
    static Vector2Int warnedMaskSize = new Vector2Int(-1, -1);

    bool MaskSizeOk(Texture mask)
    {
        var d = Lcd.Dots;
        int w = mask.width, h = mask.height;
        if ((w == d.x && h == d.y) || (w == 2 * d.x && h == 2 * d.y)) return true;
        if (warnedMaskSize.x != w || warnedMaskSize.y != h)
        {
            warnedMaskSize = new Vector2Int(w, h);
            Debug.LogWarning("[FrontRoomsPhoneBody] the view's raised screen is " + w + " x " + h + ", not the panel's " + d.x + " x " + d.y + " (or "
                + 2 * d.x + " x " + 2 * d.y + "): refused, the panel shows the field (hand the visible " + d.x + " x " + d.y + " window).");
        }
        return false;
    }

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        var body = Current;
        if (camera == null || camera.cameraType != CameraType.Game) return;
        // WebGL draws the held phone with the camera itself (Default layer), so a picture rendered into a texture (the settings'
        // GRAPHICS preview, a pause's frost) would show a second phone: hidden for that render, shown again after it (交互设计 12-05
        // 10:00, (b)). Natively the phone has its own pass on layer 29, which no texture render draws.
        if (camera.targetTexture != null && camera != CameraOverride)
        {
            if (!Supported && body != null && (body.raise > 0f || body.flight))
            {
                body.SetDrawn(false);
                hiddenForCamera = camera;
            }
            return;
        }
        // no game camera ever draws the phone's layer itself
        if ((camera.cullingMask & LayerBit) != 0) camera.cullingMask &= ~LayerBit;
        if (body == null && lastLive != null && lastLive.live && lastLive.isActiveAndEnabled)
        {
            // the live body lost Current without being destroyed (see OnEnable): it is still the phone in hand
            Current = body = lastLive;
            Debug.LogWarning("[FrontRoomsPhoneBody] the phone in hand had lost Current while live; taken back");
        }
        if (body == null || !body.isActiveAndEnabled) { missWhy = body == null ? "no phone body" : "the phone body is switched off"; return; }
        var held = body.raise > 0f || body.flight;
        if (!held && body.Charger == null) return;
        if (camera != ViewCamera()) { missWhy = "the camera drawing is not the phone's view camera"; return; }
        if (held) { viewFrame = Time.frameCount; missWhy = "the phone pass was not set up"; }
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
            body.PickScreen();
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
        // The culling planes of a 150-degree frustum about the virtual view, not the narrow lens-shifted one the phone is drawn with:
        // only layer 29 (the phone) is culled here and it is always in view while held, so a wide frustum costs nothing, while the
        // narrow one could cull the whole phone for a frame on a fast turn or a run when its bounds lagged the pose set just above
        // (Red 12-05 07:54, 交互设计's chat: "目前在跑步的时候有些时候手机会直接消失，或者视角转的快了一点点的时候也一样").
        GeometryUtility.CalculateFrustumPlanes(Matrix4x4.Perspective(150f, 1f, camera.nearClipPlane, camera.farClipPlane) * body.viewMatrix, Planes);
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
        if (hiddenForCamera != null && hiddenForCamera == camera)
        {
            hiddenForCamera = null;
            var body = Current;
            if (body != null) body.SetDrawn(body.raise > 0f || body.flight);
        }
    }

    // WebGL: the texture render the held phone is hidden for (OnBeginCamera), shown again at its end.
    static Camera hiddenForCamera;

    // ---------------------------------------------------------------- the body never silently missing (Red 12-06 13:44:50)
    // The last body that went live (Enter); the frames the view camera rendered the raised phone and the phone pass recorded it;
    // why the pass did not (constant strings only); the frames in a row the raised phone went undrawn and whether that was told.
    static FrontRoomsPhoneBody lastLive;
    static int viewFrame = -1, passFrame = -1, missFrames;
    static string missWhy = "";
    static bool missTold;
    /// <summary>A raised phone left undrawn this many frames in a row is reported once (the log and the run log's row).</summary>
    const int MissReportFrames = 20;

    // In Update, for the frame before: the view camera rendered the raised phone, and did the phone pass record it? An episode of
    // MissReportFrames frames in a row is written once to the log and to the run log (FrontRoomsRunLog.Row, line telemetry), so a
    // device run says why; the next drawn frame ends the episode. Nothing is allocated unless an episode is reported.
    void CheckDrawn()
    {
        // WebGL (Supported false) draws the held phone with the camera itself and compiles the phone pass out, so there is no
        // pass to miss: without this every WebGL session would report "phone body missing" once (the lost-pulse work's finding).
        if (!Supported) return;
        var last = Time.frameCount - 1;
        if (viewFrame != last) return;   // the view camera did not render the raised phone last frame (down, docked, covered)
        if (passFrame == last) { missFrames = 0; missTold = false; return; }
        missFrames++;
        if (missTold || missFrames < MissReportFrames) return;
        missTold = true;
        var why = string.IsNullOrEmpty(missWhy) ? "unknown" : missWhy;
        Debug.LogWarning("[FrontRoomsPhoneBody] the raised phone was not drawn for " + missFrames + " frames: " + why);
        try { FrontRoomsRunLog.Row("phone body missing", why); } catch (Exception) { }
    }

    // ---------------------------------------------------------------- the run

    // space_frame (12-05): the body built on the held title (MapPrebuilt) and put away inactive until MapRunStarted, or null;
    // and whether this body has been shown for a run (false only while it waits: not Current, writes nothing, gives nothing
    // back). Every body Create makes is live from the start, as before. The kit's LOD groups, kept for GoLive.
    static FrontRoomsPhoneBody prebuilt;
    bool live = true;
    readonly List<LODGroup> lods = new List<LODGroup>();

    /// <summary>With the interaction line's core in the build, the body is made at each map run's start and removed at
    /// its end (the core hosts itself the same way). Without it nothing is made (lookdev calls Create). With a prebuilt
    /// slot (space_frame, 12-05) it is built at MapPrebuilt, on the held title, put away inactive, and only shown at the
    /// run's start; MapPrebuiltDiscarded is not listened to (the body belongs to no map: the run still takes it).</summary>
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void HookRuns()
    {
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        FrontRooms3DGame.MapPrebuilt -= OnMapPrebuilt;
#endif
        if (!CoreLink.Present) return;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        FrontRooms3DGame.MapPrebuilt += OnMapPrebuilt;
#endif
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetPrebuilt() => prebuilt = null;

    // The slot is planned on the held title: the body is built now, exactly as Create builds it, and put away in the same call
    // (built active: Build reads Renderer.bounds, and only an object once active gets its OnDestroy, which gives the panel's
    // material and test pattern back). Nothing draws it, no camera callback stays, nothing is written until MapRunStarted.
    static void OnMapPrebuilt(FrontRoomsMapWorld slot)
    {
        if (prebuilt != null || Current != null) return;
        var body = Make(ModelName, false);
        if (body == null) return;
        body.gameObject.SetActive(false);
        prebuilt = body;
    }

    // The run's start hands the map and the Relay; the body reads neither (rule 11). The body the title built goes live here,
    // in the same handler and order as Create's (callbacks, Current, DrawBezel, AsideReady); without one, Create as before.
    static void OnRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        CoreLink.Bind();
        var body = prebuilt;
        prebuilt = null;
        if (body != null && Current == null && body.GoLive()) return;
        if (body != null) Destroy(body.gameObject);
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
    /// through FrontRooms/PhoneDots) and StripTexture (the strip's lit and ghost, for the docked screen and the raised
    /// one). Once the core has them, A78's (see <see cref="AsideNames"/>): the lift's axis, the aside's travel, the view's
    /// raised screen, and the ready flag this body writes. Read by reflection so either line lands first; a missing name
    /// leaves its default and logs once (the optional ones silently). A static property's getter is bound once as a typed
    /// delegate, so a read allocates nothing (before A78 every value read was boxed); fields, and the axis's enum where
    /// the core has no bool mirror, still go through reflection.
    /// </summary>
    static class CoreLink
    {
        const BindingFlags Flags = BindingFlags.Public | BindingFlags.Static;
        static bool looked, present, bound, warned;
        static Link<Rect> screenRect, bodyRect;
        static Link<float> lift, charge, asideTravel;
        static Link<bool> dead, docked, roomDark, screenDark, steady, reduce, effectsOff, warningSteady, motionOff, looksAB, liftAside;
        static Link<int> segments;
        static Link<Vector3> dockPoint, dockNormal;
        static Link<Texture> stripTexture, raisedScreen;
        static Link<Texture2D> dockedScreen;
        static MemberInfo drawBezel, liftAxis, asideReady;
        static Link<bool> raised, live;
        static long asideValue = 1;
        static int warnings, raises, lowers;

        public static bool Present { get { Look(); return present; } }
        public static bool Bound => bound;

        /// <summary>
        /// A78's names on the interaction line's side, kept here alone so a rename is one edit: their final ones
        /// (GESTURE_SPEC.md 5.5, 12-04 23:06, and its BUILD_BRIEF, in ~/FrontRoomsInteractionWork/phone/runs/a78/final)
        /// first, then the A78 spec's own proposals (its section 7); the first that exists binds. A missing one means
        /// today's behaviour: no axis, vertical; no travel, the agreed rule (AsideTravel); no raised screen, the field; no
        /// ready flag, nothing written.
        /// </summary>
        static class AsideNames
        {
            /// <summary>FrontRoomsPhone, bool: the axis is Aside, a mirror that reads without boxing (the A78 spec's ask;
            /// not in their final interface, so the enum below is read, once a move).</summary>
            public static readonly string[] Aside = { "LiftAside" };
            /// <summary>FrontRoomsPhone, an enum with a member <see cref="AxisAside"/> (theirs: LiftAxisKind): the axis of
            /// the current or last lower or raise, set when a move starts and kept until Lift is 0 or 1.</summary>
            public static readonly string[] Axis = { "LiftAxis" };
            public const string AxisAside = "Aside";
            /// <summary>FrontRoomsPhone, float, Screen px (as ScreenRect): the screen's travel from up to aside (theirs: the
            /// view's right edge - BodyRect.xMin + 8 % of BodyRect.width, with their catch-up on the return).</summary>
            public static readonly string[] TravelPx = { "AsideTravelPx" };
            /// <summary>FrontRoomsPhoneView (else FrontRoomsPhone), Texture: the held screen's R8 mask, the texture the
            /// layer samples, for the turning panel while the layer is hidden (aside axis, Lift below 1).</summary>
            public static readonly string[] RaisedScreen = { "RaisedScreen" };
            /// <summary>FrontRoomsPhone (theirs: a public static field) or FrontRoomsPhoneView, bool, written by this body:
            /// it maps the aside axis and shows the raised screen (until then the core keeps the vertical axis).</summary>
            public static readonly string[] Ready = { "AsidePathReady", "AsideBodyReady" };
        }

        static void Look()
        {
            if (looked) return;
            looked = true;
            var asm = typeof(FrontRoomsPhoneBody).Assembly;
            var phone = asm.GetType("FrontRoomsPhone");
            present = phone != null;
            if (!present) return;
            screenRect = new Link<Rect>(Member(phone, "ScreenRect"));
            bodyRect = new Link<Rect>(Member(phone, "BodyRect"));
            roomDark = new Link<bool>(Member(phone, "RoomDark"));
            screenDark = new Link<bool>(Optional(phone, "ScreenDark"));
            lift = new Link<float>(Member(phone, "Lift"));
            dead = new Link<bool>(Member(phone, "Dead"));
            segments = new Link<int>(Member(phone, "Segments"));
            docked = new Link<bool>(Member(phone, "Docked"));
            charge = new Link<float>(Member(phone, "Charge01"));
            dockPoint = new Link<Vector3>(Member(phone, "DockPoint"));
            dockNormal = new Link<Vector3>(Member(phone, "DockNormal"));
            var settings = asm.GetType("FrontRoomsPhoneSettings");
            if (settings != null)
            {
                effectsOff = new Link<bool>(Optional(settings, "EffectsOff"));
                warningSteady = new Link<bool>(Optional(settings, "WarningSteady"));
                motionOff = new Link<bool>(Optional(settings, "MotionOff"));
                if (effectsOff.Info == null) reduce = new Link<bool>(Member(settings, "ReduceEffects"));
                if (warningSteady.Info == null) steady = new Link<bool>(Member(settings, "SteadyWarning"));
            }
            var view = asm.GetType("FrontRoomsPhoneView");
            if (view != null)
            {
                drawBezel = Member(view, "DrawBezel");
                dockedScreen = new Link<Texture2D>(Member(view, "DockedScreen"));
                looksAB = new Link<bool>(Optional(view, "LooksAB"));
                stripTexture = new Link<Texture>(Optional(view, "StripTexture"));
            }
            // A78 (all optional: the core without them is today's)
            liftAside = new Link<bool>(First(phone, null, AsideNames.Aside));
            asideTravel = new Link<float>(First(phone, null, AsideNames.TravelPx));
            raisedScreen = new Link<Texture>(First(view, phone, AsideNames.RaisedScreen));
            var axis = First(phone, null, AsideNames.Axis);
            var axisType = TypeOf(axis);
            if (axisType != null && axisType.IsEnum)
            {
                try
                {
                    asideValue = Convert.ToInt64(Enum.Parse(axisType, AsideNames.AxisAside));
                    liftAxis = axis;
                }
                catch (Exception) { liftAxis = null; }
            }
            var ready = First(view, phone, AsideNames.Ready);
            if (TypeOf(ready) == typeof(bool)) asideReady = ready;
            Hook(phone, "LowWarning", nameof(OnLowWarning));
            Hook(phone, "RaiseStarted", nameof(OnRaiseStarted));
            // the A78 revision (optional: a core without them is today's): Raised (the player wants it up) and A79's
            // LowerStarted (every lower's press; the interaction line's land_a79)
            raised = new Link<bool>(Optional(phone, "Raised"));
            live = new Link<bool>(Optional(phone, "Live"));
            HookOptional(phone, "LowerStarted", nameof(OnLowerStarted));
        }

        // As Hook, silent when the core has no such event.
        static void HookOptional(Type phone, string name, string handlerName)
        {
            var ev = phone.GetEvent(name, Flags);
            if (ev == null) return;
            try
            {
                var handler = Delegate.CreateDelegate(ev.EventHandlerType, typeof(CoreLink).GetMethod(handlerName, BindingFlags.NonPublic | BindingFlags.Static));
                ev.AddEventHandler(null, handler);
            }
            catch (Exception) { }
        }

        // The first of the names that type a (then b) has as a public static property or field; null when none.
        static MemberInfo First(Type a, Type b, string[] names)
        {
            for (var i = 0; i < names.Length; i++)
            {
                var m = a != null ? Optional(a, names[i]) : null;
                if (m == null && b != null) m = Optional(b, names[i]);
                if (m != null) return m;
            }
            return null;
        }

        static Type TypeOf(MemberInfo m)
        {
            var p = m as PropertyInfo;
            if (p != null) return p.PropertyType;
            var f = m as FieldInfo;
            return f != null ? f.FieldType : null;
        }

        /// <summary>One core member: what was found (or null), and for a static property of the type read (or, for a
        /// reference type, one it holds) its getter bound once as a typed delegate, so a read boxes nothing; a field or a
        /// property of another type is read through reflection.</summary>
        sealed class Link<T>
        {
            public readonly MemberInfo Info;
            readonly Func<T> get;

            public Link(MemberInfo info)
            {
                Info = info;
                var p = info as PropertyInfo;
                if (p == null) return;
                var t = p.PropertyType;
                if (t != typeof(T) && (typeof(T).IsValueType || !typeof(T).IsAssignableFrom(t))) return;
                var getter = p.GetGetMethod();
                if (getter == null) return;
                try { get = (Func<T>)Delegate.CreateDelegate(typeof(Func<T>), getter); }
                catch (Exception) { get = null; }
            }

            public T Read(T fallback)
            {
                if (get != null)
                {
                    try { return get(); }
                    catch (Exception) { return fallback; }
                }
                var v = Get(Info);
                return v is T typed ? typed : fallback;
            }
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
            bound = present && lift != null && lift.Info != null && screenRect != null && screenRect.Info != null;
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

        static T Read<T>(Link<T> link, T fallback) => link != null ? link.Read(fallback) : fallback;

        static bool Has<T>(Link<T> link) => link != null && link.Info != null;

        public static Rect ScreenRect => Read(screenRect, default(Rect));
        public static Rect BodyRect => Read(bodyRect, default(Rect));
        public static bool RoomDark => Read(roomDark, false);
        // PHONE SCREEN resolved by the core (DARK, or AUTO and RoomDark; LIGHT never); the room's darkness until it has it
        public static bool ScreenDark => Has(screenDark) ? Read(screenDark, false) : RoomDark;
        public static float Lift => Read(lift, 0f);
        public static bool Dead => Read(dead, false);
        public static int Segments => Read(segments, 8);
        public static bool Docked => Read(docked, false);
        public static float Charge01 => Read(charge, 1f);
        public static Vector3 DockPoint => Read(dockPoint, Vector3.zero);
        public static Vector3 DockNormal => Read(dockNormal, Vector3.forward);
        // REDUCE SCREEN EFFECTS alone (the IA keeps it apart from REDUCE FLASHING; the interaction line, 12-03 23:16)
        public static bool EffectsOff => Has(effectsOff) ? Read(effectsOff, false) : Read(reduce, false);
        // the steady dim: the core's WarningSteady (REDUCE FLASHING; REDUCE SCREEN EFFECTS too as the interaction line's
        // 12-04 02:41 has it), before 12-03 the pushed SteadyWarning; REDUCE FLASHING here as well in either case
        public static bool WarningSteady => (Has(warningSteady) ? Read(warningSteady, false) : Read(steady, false)) || FrontRoomsSettings.ReduceFlashing;
        // nothing moves for show (the docked charging bar): either switch
        public static bool MotionOff => Has(motionOff) ? Read(motionOff, false) : EffectsOff || FrontRoomsSettings.ReduceFlashing;
        public static bool LooksAB => Read(looksAB, false);
        public static Texture StripTexture => Read(stripTexture, (Texture)null);
        public static Texture2D DockedScreen => Read(dockedScreen, (Texture2D)null);

        // A78 (A78 spec 7.1-7.2)
        /// <summary>The core's lift runs on the aside axis: its bool mirror when it has one (no boxing); else its enum,
        /// boxed per read, which is why the body reads this once a move (in the move's first frame).</summary>
        public static bool LiftAside
        {
            get
            {
                if (Has(liftAside)) return Read(liftAside, false);
                var v = Get(liftAxis);
                if (v == null) return false;
                try { return Convert.ToInt64(v) == asideValue; }
                catch (Exception) { return false; }
            }
        }
        /// <summary>The core's AsideTravelPx (Screen px), 0 without one.</summary>
        public static float AsideTravelPx => Read(asideTravel, 0f);
        /// <summary>The view's raised screen (its R8 mask while its layer is hidden for the turn), or null.</summary>
        public static Texture RaisedScreen => Read(raisedScreen, (Texture)null);

        public static void SetDrawBezel(bool on) => Write(drawBezel, on);

        /// <summary>The ready flag (AsideNames.Ready): true once this body is made, false in its OnDestroy.</summary>
        public static void SetAsideReady(bool on) => Write(asideReady, on);

        static void Write(MemberInfo m, bool on)
        {
            if (m == null) return;
            try
            {
                var p = m as PropertyInfo;
                if (p != null) { if (p.CanWrite) p.SetValue(null, on); }
                else ((FieldInfo)m).SetValue(null, on);
            }
            catch (Exception) { }
        }

        static void OnLowWarning() { warnings++; }
        static void OnRaiseStarted() { raises++; }
        static void OnLowerStarted() { lowers++; }

        /// <summary>A lower's press from a tool (FrontRoomsPhoneBody.ToolLowerStarted), as the core's LowerStarted.</summary>
        public static void NoteLower() { lowers++; }

        /// <summary>True once per LowerStarted (or a tool's) since the last call.</summary>
        public static bool TakeLower()
        {
            if (lowers == 0) return false;
            lowers = 0;
            return true;
        }

        /// <summary>The core has Raised (the player wants the phone up).</summary>
        public static bool HasRaised => Has(raised);
        public static bool Raised => Read(raised, true);
        /// <summary>The core's Live (the phone up and answering; false in a pause, a close-up or caught, true in the reader's hold);
        /// true without one.</summary>
        public static bool Live => Read(live, true);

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

        /// <summary>The panels drawn as with no grade bound (the take's dark glass, RawDark): no solve, no vignette division, exactly
        /// what an undriven world panel gets while no phone is held (Unbind's values).</summary>
        public static void BindRaw(IBaseCommandBuffer cmd)
        {
            cmd.SetGlobalVector(UnpostId, Vector4.zero);
            cmd.SetGlobalVector(Vignette2Id, Vector4.zero);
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

    // The renderers the phone's own pass draws, for the motion pass: the kit's, but those only in a LOD above 0 (Build forces
    // LOD0, so its culling never draws them). Once a body (its kit never changes).
    void ListMotionRenderers()
    {
        motionListed = true;
        motionRenderers.Clear();
        motionFilters.Clear();
        var off = new HashSet<Renderer>();
        foreach (var g in lods)
        {
            if (g == null) continue;
            var levels = g.GetLODs();
            for (var l = 1; l < levels.Length; l++)
                foreach (var r in levels[l].renderers)
                    if (r != null) off.Add(r);
            if (levels.Length > 0)
                foreach (var r in levels[0].renderers)
                    if (r != null) off.Remove(r);
        }
        foreach (var r in renderers)
        {
            if (r == null || off.Contains(r)) continue;
            motionRenderers.Add(r);
            motionFilters.Add(r.GetComponent<MeshFilter>());
        }
        if (motionM.Length < motionRenderers.Count)
        {
            motionM = new Matrix4x4[motionRenderers.Count];
            motionPrevM = new Matrix4x4[motionRenderers.Count];
        }
    }

    // This frame's matrices for the motion pass, the last frame's kept (again in the same frame, for another render of the view
    // camera, only this frame's are read again). A frame that follows no recorded frame of this camera has no last pose: it is
    // given this frame's, so the phone reads still for that one frame. False when there is nothing to draw.
    bool MotionStep(Camera camera, Matrix4x4 viewProjection)
    {
        if (!motionListed) ListMotionRenderers();
        var n = motionRenderers.Count;
        if (n == 0) return false;
        var frame = Time.frameCount;
        if (motionFrame != frame)
        {
            var follows = motionFrame == frame - 1 && motionCamera == camera;
            if (follows)
            {
                var t = motionPrevM;
                motionPrevM = motionM;
                motionM = t;
                motionPrevVP = motionVP;
            }
            motionPrevOk = follows;
            motionFrame = frame;
            motionCamera = camera;
        }
        for (var i = 0; i < n; i++)
        {
            var r = motionRenderers[i];
            motionM[i] = r != null ? r.localToWorldMatrix : Matrix4x4.identity;
        }
        motionVP = viewProjection;
        if (!motionPrevOk)
        {
            Array.Copy(motionM, motionPrevM, n);
            motionPrevVP = viewProjection;
        }
        return true;
    }

    // The submeshes of a motion renderer's mesh as drawn now (the shell's narrowed copies keep the kit's count).
    int MotionSubmeshes(int i)
    {
        var f = motionFilters[i];
        if (f != null) return f.sharedMesh != null ? f.sharedMesh.subMeshCount : 0;
        var s = motionRenderers[i] as SkinnedMeshRenderer;
        return s != null && s.sharedMesh != null ? s.sharedMesh.subMeshCount : 0;
    }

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

    static readonly ShaderTagId[] MaskTags = { new ShaderTagId("UniversalForward"), new ShaderTagId("UniversalForwardOnly"), new ShaderTagId("SRPDefaultUnlit") };
    Matrix4x4 drawnView, drawnProj;
    int drawnFrame = -1;

    /// <summary>
    /// The pixels of the phone drawn in hand this frame, for a later pass of the same camera that must leave it as it is (FrontRoomsWarnLook: the black and white lies on the place, and no depth
    /// texture holds the phone): its renderers with the caller's material, and the view and projection it was drawn with (pre-warped for the film look's lens, so read the mask where that lens takes
    /// its colour from). False: no phone in hand, nothing to leave out.
    /// </summary>
    internal static bool MaskList(RenderGraph graph, Camera camera, Material material, int shaderPass, out RendererListHandle list, out Matrix4x4 view, out Matrix4x4 proj)
    {
        list = default;
        view = proj = Matrix4x4.identity;
        var body = Current;
        if (body == null || material == null || body.drawnFrame != Time.frameCount || body.cullFrame != Time.frameCount || body.cullCamera != camera) return false;
        list = graph.CreateRendererList(new RendererListDesc(MaskTags, body.cull, camera)
        {
            layerMask = LayerBit, renderQueueRange = RenderQueueRange.all, sortingCriteria = SortingCriteria.CommonOpaque, overrideMaterial = material, overrideMaterialPassIndex = shaderPass,
        });
        view = body.drawnView;
        proj = body.drawnProj;
        return true;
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
            public bool raw;
            public float aoWeight;
        }

        // The motion pass (see the summary): the phone's renderers once more with FrontRooms/PhoneMotion, each with its own last
        // object-to-world matrix, into the motion-vector target (and the depth copy STP reads when that copy is a colour texture).
        sealed class MotionData
        {
            public Material material;
            public int shaderPass, count;
            public Matrix4x4 view, proj, camView, camProj, curVP, prevVP;
            public Renderer[] renderers = new Renderer[0];
            public int[] submeshes = new int[0];
            public Matrix4x4[] prevM = new Matrix4x4[0];
            public TextureHandle depth;
        }

        static readonly int AoParam = Shader.PropertyToID("_AmbientOcclusionParam");
        static readonly int DimId = Shader.PropertyToID("_FR_PhoneDim");
        static readonly int MotionCurVPId = Shader.PropertyToID("_FR_PhoneMotionCurVP");
        static readonly int MotionPrevVPId = Shader.PropertyToID("_FR_PhoneMotionPrevVP");
        static readonly int MotionPrevMId = Shader.PropertyToID("_FR_PhoneMotionPrevM");
        // URP's SSAO value for this renderer (Intensity 1, DirectLightingStrength 0.35), used only if the global is unset.
        static readonly Vector4 AoFallback = new Vector4(1f, 0f, 0f, .35f);
        static readonly ProfilingSampler MotionSampler = new ProfilingSampler("FR Phone motion");
        static Material motionMaterial;
        static bool motionMissingTold;

        public PhonePass(Material punchMaterial, Material dimMaterial)
        {
            punch = punchMaterial;
            dim = dimMaterial;
            profilingSampler = new ProfilingSampler("FR Phone");
        }

        // The camera's TAA or STP jitter, as URP puts it on the left of the camera's projection: GetProjectionMatrix() is the
        // jitter matrix (a translation in NDC, TemporalAA.CalculateJitterMatrix) x the camera's projectionMatrix (a base camera's,
        // UniversalRenderPipeline.InitializeStackedCameraData). False, identity, when the camera is not jittered: no TAA or STP
        // (the desktop, MSAA, FSR 1). A jitter is under half a pixel: anything larger is not one, and is left alone.
        static bool CameraJitter(UniversalCameraData cameraData, out Matrix4x4 jitter)
        {
            jitter = Matrix4x4.identity;
            var camera = cameraData.camera;
            if (camera == null || cameraData.xr.enabled) return false;
            var p = camera.projectionMatrix;
            var pj = cameraData.GetProjectionMatrix();
            // (J x P) row 0 = P row 0 + jx P row 3, row 1 = P row 1 + jy P row 3
            var r3 = p.GetRow(3);
            var n = Vector4.Dot(r3, r3);
            if (n < 1e-12f) return false;
            var jx = Vector4.Dot(pj.GetRow(0) - p.GetRow(0), r3) / n;
            var jy = Vector4.Dot(pj.GetRow(1) - p.GetRow(1), r3) / n;
            if (Mathf.Abs(jx) < 1e-7f && Mathf.Abs(jy) < 1e-7f) return false;
            var w = Mathf.Max(1, cameraData.cameraTargetDescriptor.width);
            var h = Mathf.Max(1, cameraData.cameraTargetDescriptor.height);
            if (Mathf.Abs(jx) > 2f / w || Mathf.Abs(jy) > 2f / h) return false;
            jitter = Matrix4x4.Translate(new Vector3(jx, jy, 0f));
            return true;
        }

        // The motion pass can run for this camera: it is jittered (then URP has drawn its motion vectors this frame), the shader is
        // there, and the motion-vector target and the camera's depth attachment have one size and one sample.
        static bool MotionReady(RenderGraph renderGraph, UniversalResourceData resources, UniversalCameraData cameraData, ref Matrix4x4 jitter)
        {
            if (!CameraJitter(cameraData, out jitter)) return false;
            if (!resources.motionVectorColor.IsValid() || !resources.activeDepthTexture.IsValid() || resources.isActiveTargetBackBuffer) return false;
            if (motionMaterial == null)
            {
                var shader = Shader.Find(MotionShaderName);
                if (shader == null)
                {
                    if (!motionMissingTold)
                    {
                        motionMissingTold = true;
                        Debug.LogWarning("[FrontRoomsPhoneBody] " + MotionShaderName + " is missing: under STP the phone has no motion vectors of its own");
                    }
                    return false;
                }
                motionMaterial = CoreUtils.CreateEngineMaterial(shader);
            }
            var mv = renderGraph.GetTextureDesc(resources.motionVectorColor);
            var depth = renderGraph.GetTextureDesc(resources.activeDepthTexture);
            return mv.width == depth.width && mv.height == depth.height && depth.msaaSamples == MSAASamples.None;
        }

        // "FR Phone motion", right after the phone, with its view and jittered projection: its renderers sent to the far plane in the
        // camera's depth attachment (FrontRooms/PhoneMotion pass 0, the phone pass's punch again), then drawn again with ZTest LEqual
        // and ZWrite On (pass 1, or 2 with the depth copy), so each of the phone's pixels ends with its nearest surface, whatever stands
        // in the world, and no other pixel is touched. Into the motion-vector target: this frame's position under the unjittered view
        // and projection (the pre-warp and the lens shift in it) less the last frame's, in URP's convention (CameraMotionVectors.shader,
        // ObjectMotionVectors.hlsl). Into the depth copy STP reads (when it is a colour texture, R32F): the phone's own depth, near, so
        // STP's nearest-depth picks take the phone's motion at its edges. The attachment keeps the phone's depth (the glass's now too);
        // nothing after this reads it but URP's own end-of-frame copies.
        void RecordMotion(RenderGraph renderGraph, UniversalResourceData resources, UniversalCameraData cameraData, Matrix4x4 proj, Matrix4x4 jitter)
        {
            var b = body;
            var view = b.viewMatrix;
            if (!b.MotionStep(cameraData.camera, GL.GetGPUProjectionMatrix(proj, true) * view)) return;
            var writeDepth = false;
            if (resources.cameraDepthTexture.IsValid())
            {
                var mv = renderGraph.GetTextureDesc(resources.motionVectorColor);
                var copy = renderGraph.GetTextureDesc(resources.cameraDepthTexture);
                writeDepth = !UnityEngine.Experimental.Rendering.GraphicsFormatUtility.IsDepthStencilFormat(copy.format)
                    && copy.width == mv.width && copy.height == mv.height && copy.msaaSamples == MSAASamples.None;
            }
            using (var builder = renderGraph.AddRasterRenderPass<MotionData>("FR Phone motion", out var m, MotionSampler))
            {
                builder.SetRenderAttachment(resources.motionVectorColor, 0, AccessFlags.ReadWrite);
                if (writeDepth) builder.SetRenderAttachment(resources.cameraDepthTexture, 1, AccessFlags.ReadWrite);
                builder.SetRenderAttachmentDepth(resources.activeDepthTexture, AccessFlags.ReadWrite);
                m.material = motionMaterial;
                m.shaderPass = writeDepth ? 2 : 1;
                m.view = view;
                m.proj = jitter * proj;
                m.camView = cameraData.GetViewMatrix();
                m.camProj = cameraData.GetProjectionMatrix();
                m.curVP = b.motionVP;
                m.prevVP = b.motionPrevVP;
                m.depth = resources.activeDepthTexture;
                var n = b.motionRenderers.Count;
                if (m.renderers.Length < n)
                {
                    m.renderers = new Renderer[n];
                    m.submeshes = new int[n];
                    m.prevM = new Matrix4x4[n];
                }
                m.count = 0;
                for (var i = 0; i < n; i++)
                {
                    var r = b.motionRenderers[i];
                    if (r == null || !r.enabled || !r.gameObject.activeInHierarchy || r.gameObject.layer != Layer) continue;
                    var subs = b.MotionSubmeshes(i);
                    if (subs <= 0) continue;
                    m.renderers[m.count] = r;
                    m.submeshes[m.count] = subs;
                    m.prevM[m.count] = b.motionPrevM[i];
                    m.count++;
                }
                MotionFramesForTools++;
                if (writeDepth) MotionDepthFramesForTools++;
                builder.AllowPassCulling(false);
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc((MotionData d, RasterGraphContext ctx) =>
                {
                    var cmd = ctx.cmd;
                    var yFlip = ctx.GetTextureUVOrigin(d.depth) == TextureUVOrigin.BottomLeft;
                    cmd.SetGlobalMatrix(MotionCurVPId, d.curVP);
                    cmd.SetGlobalMatrix(MotionPrevVPId, d.prevVP);
                    RenderingUtils.SetViewAndProjectionMatrices(cmd, d.view, GL.GetGPUProjectionMatrix(d.proj, yFlip), false);
                    for (var i = 0; i < d.count; i++)
                        for (var s = 0; s < d.submeshes[i]; s++) cmd.DrawRenderer(d.renderers[i], d.material, s, 0);
                    for (var i = 0; i < d.count; i++)
                    {
                        cmd.SetGlobalMatrix(MotionPrevMId, d.prevM[i]);
                        for (var s = 0; s < d.submeshes[i]; s++) cmd.DrawRenderer(d.renderers[i], d.material, s, d.shaderPass);
                    }
                    RenderingUtils.SetViewAndProjectionMatrices(cmd, d.camView, GL.GetGPUProjectionMatrix(d.camProj, yFlip), false);
                });
            }
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            var resources = frameData.Get<UniversalResourceData>();
            var cameraData = frameData.Get<UniversalCameraData>();
            var renderingData = frameData.Get<UniversalRenderingData>();
            var lightData = frameData.Get<UniversalLightData>();
            if (body == null || body.cullCamera != cameraData.camera || body.cullFrame != Time.frameCount || !body.poseValid) { missWhy = "the phone pass saw no pose for this camera and frame"; return; }
            if (!resources.activeColorTexture.IsValid() || !resources.activeDepthTexture.IsValid()) { missWhy = "the camera had no colour or depth target for the phone pass"; return; }
            passFrame = Time.frameCount;
            // STP or TAA on this camera: the phone takes the camera's jitter and the motion pass follows (see the summary)
            var jitter = Matrix4x4.identity;
            var motion = WriteMotionVectorsForTools && MotionReady(renderGraph, resources, cameraData, ref jitter);
            var unjittered = Matrix4x4.identity;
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
                unjittered = body.prewarp ? Weighted(PostLink.Prewarp(body.frameNdc, data.post), body.prewarpWeight) * body.projMatrix : body.projMatrix;
                // jittered as the camera is (STP's history expects every pixel there), only while the motion pass follows
                data.proj = motion ? jitter * unjittered : unjittered;
                body.drawnView = data.view;
                body.drawnProj = data.proj;
                body.drawnFrame = Time.frameCount;
                data.camView = cameraData.GetViewMatrix();
                data.camProj = cameraData.GetProjectionMatrix();
                data.dim = body.dimNow;
                data.dimMaterial = dim;
                data.raw = body.RawDark;
                // the take's flight: the drawn phone takes the screen-space AO by the stand-in's share (at s = 0 the AO at its pixels is
                // the stand-in's own, the world handset's), none after; the camera's own value is the restore
                data.aoWeight = body.flight && body.flightStandIn != null ? FlightStandInScale(body.flightS, body.flightStandInUntil) : 0f;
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
                    if (d.raw) PostLink.BindRaw(cmd);
                    else PostLink.Bind(cmd, d.post);
                    var yFlip = ctx.GetTextureUVOrigin(d.color) == TextureUVOrigin.BottomLeft;
                    RenderingUtils.SetViewAndProjectionMatrices(cmd, d.view, GL.GetGPUProjectionMatrix(d.proj, yFlip), false);
                    cmd.DrawRendererList(d.punch);
                    cmd.SetGlobalVector(AoParam, d.aoWeight > 0f ? new Vector4(d.aoRestore.x * d.aoWeight, d.aoRestore.y, d.aoRestore.z, d.aoRestore.w) : Vector4.zero);
                    cmd.DrawRendererList(d.opaque);
                    cmd.DrawRendererList(d.transparent);
                    cmd.SetGlobalVector(AoParam, d.aoRestore);
                    RenderingUtils.SetViewAndProjectionMatrices(cmd, d.camView, GL.GetGPUProjectionMatrix(d.camProj, yFlip), false);
                });
            }
            if (motion) RecordMotion(renderGraph, resources, cameraData, unjittered, jitter);
        }
    }
#endif
}
