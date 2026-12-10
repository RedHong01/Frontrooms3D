using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// EXAMINE, the close-up inspect system (research/inspect/10_design.md; visual chat 游戏视觉).
/// The facade the game calls (map chat contracts C3-C15): a registry of FrontRoomsInspectable
/// targets, Find (the aim), CanOpen (a pose solves and its path is clear), Open / OpenHeld (begins
/// ShotKind.Inspect on the camera rig), Tick (look, pan, zoom, turn; Phase.Inspect only), Close (the
/// return) and Abort (teardown). A hidden runner's LateUpdate places the object kind, fades the hint
/// and drives FrontRoomsInspectLook while Active (including the 0.40 s return).
///
/// A43 (Red 2026-10-30): only careful reading pauses. A reading close-up (InspectDef.Pauses) pauses the world as
/// before (the game's Phase.Inspect + timeScale 0); a looking close-up runs live once the map's A43 contract keeps
/// timeScale 1 for it (W/apply/inspect_a43_contract): the game reads CurrentPauses after Open and polls WantsEnd
/// (a perceivable threat, or the rig let the shot go). Without that contract every close-up still pauses. Everything
/// here runs on the inspect clock (Dt): Time.captureDeltaTime under a capture harness, else unscaled time, so
/// both modes behave the same; the light the eye adapts to is re-read every frame while the world runs.
/// The door PEEK (InspectKind.Peek, research/door_vision/60_landing.md) is a looking close-up with no threat gate (C36): the
/// camera goes to the glass, the world runs, the Relay on the far side changes nothing, and it ends on BACK or when its leaf moves.
/// Allocation-free per frame once warm (no LINQ, no closures; delegates are cached).
/// </summary>
public static class FrontRoomsInspect
{
    /// <summary>Test-bed kits (ship: false) register only when true. Reset in Abort.</summary>
    public static bool DevTargets;
    /// <summary>
    /// The game passes a real zoom input (touch T3 + the map chat's C7 follow-up set this). Until then the zoom step is
    /// never offered and the CLOSER hint never shows (verifier 2026-10-08: v1 asked players to scroll while scroll did nothing).
    /// </summary>
    public static bool ZoomInputWired;
    /// <summary>The bottom of the screen kept clear of a zoomed region for the hint line (viewport fraction: the hint's
    /// glyph bottom on the 72 px margin, ~16 px of cap, 40 px clear, at 1080).</summary>
    public const float HintBand = .12f;
    /// <summary>The object kind fills this share of the frame (§3.3 E2: 50 % h), from its real render bounds.</summary>
    public const float ObjectFill = .5f;
    /// <summary>The framing's reference height for the texel cap (px): framing never changes with the resolution.</summary>
    public const float ReferenceHeightPx = 1080f;
    /// <summary>A box on a collider face wins up to 2 cm behind the physics hit.</summary>
    public const float SurfaceSlack = .02f;
    /// <summary>The inspect clock: captureDeltaTime under a harness, else unscaled.</summary>
    public static float Dt => Time.captureDeltaTime > 0f ? Time.captureDeltaTime : Time.unscaledDeltaTime;

    public static event Action<FrontRoomsInspectable> Opened, Closed;
    /// <summary>The target went away mid close-up: the game must EndInspect + CancelShot(shot, 0).</summary>
    public static event Action AbortRequested;
    /// <summary>The held key is back at its held pose (the map resumes its key timeline).</summary>
    public static event Action HeldReturned;

    // ---------------------------------------------------------------- door vision: the PEEK (research/door_vision/30_design.md 4)
    /// <summary>The peek's camera: this far from the glass mid-plane, on the player's side (30_design 4.3).</summary>
    public const float PeekDistance = .100f;
    /// <summary>The eye height band of the peek (metres above the floor) and the lite centre's height (the floor reference).</summary>
    public const float PeekEyeMin = 1.35f, PeekEyeMax = 1.75f, PeekLiteCentreY = 1.524f;
    public const float PeekYaw = 35f, PeekPitch = 30f, PeekLean = .05f, PeekLeanFrom = .7f;
    /// <summary>The near plane inside PeekNearBand of the glass, and the shot's speed / still gate (30_design 4.1-4.3).</summary>
    public const float PeekNear = .02f, PeekNearBand = .25f;
    static float peekBaseNear = -1f;
    static FrontRoomsDoorLite peekLite;
    /// <summary>A peek is open (not returning).</summary>
    public static bool PeekActive => active && !closing && kind == InspectKind.Peek;
    /// <summary>The lite being peeked through (null when none).</summary>
    public static FrontRoomsDoorLite PeekLite => active && kind == InspectKind.Peek ? peekLite : null;
    /// <summary>The peek camera's pose this frame (the map's second eye, CONTRACT M-L3); null when no peek.</summary>
    public static Pose? PeekEye => active && kind == InspectKind.Peek && rigCamera != null ? new Pose(rigCamera.transform.position, rigCamera.transform.rotation) : (Pose?)null;
    /// <summary>The near plane the peek set last (the harness's G5 reading).</summary>
    public static float PeekNearNow { get; private set; }

    // ---------------------------------------------------------------- state
    static readonly List<FrontRoomsInspectable> targets = new List<FrontRoomsInspectable>(64);
    static FrontRoomsInspectable current, lastShown;
    static ShotHandle shot;
    static FrontRoomsCameraRig shotRig;
    static bool active, closing, held;
    // A43: the close-up asked the game to end it (the rig let its shot go, or RequestEnd); cleared by Begin, Close and Abort.
    static bool endRequested;
    static float age;
    static InspectDef def;
    static InspectKind kind;
    static FrontRoomsInspectFraming.Result solved;
    static FrontRoomsInspectFraming.Zoom zoomStep;
    static Pose face;
    static Vector3 faceRight, faceUp, viewDir;
    static Vector2 zoomCentre, panMin, panMax;
    static float baseFov, zoomDistance, fovDeltaShot, lightW;
    // damped controls
    static float zoom, zoomVel, zoomTarget;
    static Vector2 look, lookVel, lookTarget, pan, panVel, panTarget, turn, turnVel, turnTarget;
    // object kind
    static Transform display, displayParent;
    static Vector3 displayLocalPosition, displayLocalScale, centreOffsetLocal;
    static Quaternion displayLocalRotation, presentRotationLocal;
    static Pose displayStart;
    static Vector3 displayLift;
    /// <summary>The object kind first lifts off its mount along the face normal (at most this far) before it travels to the eye.</summary>
    public const float ObjectLift = .15f;
    static float objectDistance, objectZoomDistance;
    // hints
    static readonly int[] hintCounts = new int[3];
    static readonly int[] hintQueue = new int[3];
    static int hintQueueLength, hintQueueIndex;
    static float hintClock;
    static string hintText = "";
    static float hintAlpha;
    // After the full view (HintWaits) the line comes back on its own fade-in: 0 while it waits, 1 again one fade later.
    static float hintReturn = 1f;
    // ESC 2 (LabelIn): the open's first hint comes up on the label curve; the press frame's step is 1/60 s at most; Reduce Motion
    // is read at the press.
    static bool hintOpening, hintPressFrame, hintReduced;
    // ESC 2's label exit (rule 2): the hint seen at the close's press goes out over HintExitS on 1 - OutCubic(t / HintExitS), t from
    // min(dt, 1/60 s) on the press frame: about 30 % that frame, 4 % the next, then 0. The game's prompt row keeps the last words at
    // the close-up position while HintAlpha > 0 (map line 12-05 19:36:53, FrontRooms3DGame.cs 9e8f56e2).
    public const float HintExitS = .05f;
    static float hintExitA0, hintExitT;
    /// <summary>
    /// ESC 2 (Red 2026-12-05 18:43:46, "吧所有都改了，手机的还有其他screen得也是按照这个底层motion design 逻辑（板式照旧";
    /// settings_motion/esc/design/DESIGN.md section 11 rule 2, the inspect row's "its labels"): the hint line is the close-up's
    /// label, so the open's first hint fades up in place on the frame curve of 设置菜单's desktop sheet (FrontRoomsDesktopSettingsView
    /// f7013a46: FrameInAt .03 / FrameInS .09; under Reduce Motion HandIn .02 / HandInS .10): seen OutCubic((t - at) / s), written as
    /// seen^2.2 (a HUD canvas blends in linear light, the sheet's Pa), whole by 0.12 s either way. Its slot keeps its length (fade +
    /// hold + fade), so the hints' cadence and the PHONE chip's wait stay as they were; later hints keep their own fades, and under
    /// Reduce Flashing the first keeps its calm 0.60 s fade. The line's exit is the game's (its HUD stops reading the hint on the
    /// close's press frame).
    /// </summary>
    public const float LabelInAt = .03f, LabelInS = .09f, LabelInAtReduced = .02f, LabelInSReduced = .10f;
    // world
    static FrontRoomsMapWorld map;
    // A43: the run's Relay (MapRunStarted), for a live close-up's threat gate (WantsEnd).
    static FrontRoomsMapHunter hunter;
    // The point the eye's light is read at (Begin); re-read every frame while the world runs (A43).
    static Vector3 lightProbe;
    static Transform ignoreBody;
    static readonly RaycastHit[] sweepHits = new RaycastHit[16];
    static readonly Collider[] overlapHits = new Collider[16];
    static readonly Func<Vector3, Vector3, float, float> SweepDelegate = SweepWorld;
    static readonly Func<Vector3, float, bool> OverlapDelegate = OverlapWorld;
    static readonly Func<Pose> PoseDelegate = CurrentPose;
    static readonly Func<float> FovDelegate = CurrentFovDelta;
    static Runner runner;
    // solve cache
    struct CacheEntry
    {
        public Vector3 eye;
        public Quaternion eyeRotation;
        public float aspect, fov;
        public Rect safe, free;
        public bool full;
        public Vector3 facePosition;
        public Quaternion faceRotation;
        public FrontRoomsInspectFraming.Result result;
        public bool valid;
    }
    static readonly Dictionary<int, CacheEntry> cache = new Dictionary<int, CacheEntry>(64);
    static FrontRoomsCameraRig cameraRig;
    static Camera rigCamera;
    // transcript reframe (SetTranscript during a close-up): the base pose eases from where it is to the new solved.pose
    struct ReframeLeg
    {
        public Pose from, to;
        public float k, seconds;
    }
    static ReframeLeg leg, prevLeg;
    static bool showTranscript, reframing, prevLegLive, fullView;
    /// <summary>The full view's margin per side (95 % of the screen side that limits it, as the phone terminal), the closest the
    /// camera goes for it, and how soon after the open a tap counts.</summary>
    public const float FullViewMargin = .0263f, FullViewMinDist = .10f, FullViewAfter = .25f;
    static string reframeWhy = "";

    // ---------------------------------------------------------------- read-outs
    public static bool Active => active;
    public static bool Closing => closing;
    public static float Age => age;
    public static FrontRoomsInspectable Current => current;
    public static string HintText => active && !closing && !HintWaits ? hintText : "";
    // RG4: while the read cue's HUD part draws the exit line on the gated placard (options A and C), the game's own hint hides.
    public static float HintAlpha => !active ? 0f : closing ? HintExitAlpha()
        : !HintWaits && !FrontRoomsInspectReadCue.HudOwnsHint ? hintAlpha : 0f;

    static float HintExitAlpha()
    {
        if (hintExitA0 <= 0f) return 0f;
        var u = 1f - Mathf.Clamp01(hintExitT / HintExitS);
        return hintExitA0 * u * u * u;   // 1 - OutCubic(t / s)
    }
    /// <summary>
    /// The full view is the content alone (Red 2026-10-30: "然后如果再点一次，用户可以直接看到full bleed的只有显示内容的版本，而不是带有四周环境";
    /// on BACK there: "Keep it hidden"), so the hint line waits while the full view or its bands show: both read-outs are off on
    /// desktop, pad and touch, and its clock holds, so no showing is spent unseen.
    /// </summary>
    static bool HintWaits => fullView || FrontRoomsInspectFullView.Showing;
    /// <summary>
    /// The transcript panel shows: the desktop setting (C24; it lasts until Abort) or a phone's TEXT chip. Setting it is
    /// <see cref="SetTranscript"/>, so during a close-up the camera eases to the framing for the new free rect.
    /// </summary>
    public static bool ShowTranscript { get => showTranscript; set => SetTranscript(value); }
    /// <summary>A transcript reframe is easing the camera (SetTranscript during a close-up).</summary>
    public static bool Reframing => reframing;
    /// <summary>Why the last transcript toggle kept the framing ("" = it reframed, or none was asked).</summary>
    public static string ReframeWhy => reframeWhy;
    public static int Count => targets.Count;
    public static InspectKind CurrentKind => kind;
    public static FrontRoomsInspectFraming.Result LastSolve => solved;
    public static FrontRoomsInspectFraming.Zoom ZoomStep => zoomStep;
    public static float ZoomLevel => zoom;
    public static float ObjectDistance => Mathf.Lerp(objectDistance, objectZoomDistance, zoom);
    public static ShotHandle Shot => shot;
    public static Transform Display => display;

    // ---------------------------------------------------------------- A43: reading pauses, looking runs live
    /// <summary>
    /// A43: whether a target's close-up pauses the world (InspectDef.Pauses: a "read" target with a transcript of more than one
    /// line, or an explicit "pause"); false = it runs live. True for a null target (the safe answer: pause as before).
    /// </summary>
    public static bool PausesWorld(FrontRoomsInspectable target) => target == null || target.Def == null || target.Def.Pauses;

    /// <summary>
    /// A43: the open close-up pauses the world. The game reads it right after Open / OpenHeld (the map's A43 contract:
    /// Phase.Inspect at timeScale 0 only when true). True while no close-up is open (the safe answer).
    /// </summary>
    public static bool CurrentPauses => !active || def == null || def.Pauses;

    /// <summary>C36: a target's close-up has the threat gate (InspectDef.noThreatGate false: every target but the door peek).</summary>
    public static bool ThreatGated(FrontRoomsInspectable target) => target == null || target.Def == null || target.Def.ThreatGated;

    /// <summary>C36: the open close-up has the threat gate (true while none is open).</summary>
    public static bool CurrentThreatGated => def == null || def.ThreatGated;

    /// <summary>
    /// A43: the world runs under the open close-up: a looking close-up the game kept at timeScale 1 (the map's A43 contract).
    /// False while none is open, and for every close-up the game pauses (Phase.Inspect at timeScale 0, or the pause card over
    /// it), so without the contract it is never true in play.
    /// </summary>
    public static bool WorldRuns => active && Time.timeScale > 0f;

    /// <summary>The first-key hand-off (OpenHeld, C21) is open: whoever wires it live holds the key's own timeline meanwhile.</summary>
    public static bool HeldOpen => active && held;

    /// <summary>
    /// A43: the close-up asks the game to end it now (EndInspect, with no CancelAfter wait): the rig let its shot go
    /// (CancelForRelay), RequestEnd was called (the door peek's leaf moved), or, while the world runs under a close-up with
    /// the threat gate, the Relay is a threat the player perceives (FrontRoomsMapHunter.ThreatPerceivable on the render
    /// camera, the same reading as the prompt gate). Never for a close-up the game pauses unless its shot was taken away.
    /// </summary>
    public static bool WantsEnd
    {
        get
        {
            if (endRequested) return true;
            if (!active || closing) return false;
            if (shot != null && (shot.Cancelled || shot.Ended)) return true;
            if (!WorldRuns || !CurrentThreatGated || hunter == null) return false;
            var cam = rigCamera != null ? rigCamera : Camera.main;
            return cam != null && hunter.ThreatPerceivable(cam);
        }
    }

    /// <summary>
    /// A43: ask the game to end the open close-up on its next frame (WantsEnd). For a looking close-up's own end condition
    /// (the door peek ends when its leaf moves, 交互设计 2026-10-30). Nothing while none is open or it is already returning.
    /// </summary>
    public static void RequestEnd()
    {
        if (active && !closing) endRequested = true;
    }

    /// <summary>The transcript of the current close-up as plain text (glow lines only while legible, §3.4; region heads
    /// by name, see TranscriptPlain). Empty when off or none.</summary>
    public static string TranscriptText
    {
        get
        {
            if (!active || !ShowTranscript || def == null || fullView) return "";
            // the ink gate opens below 0.15 (A4 / G = 1 reach 1.30 displayed)
            return TranscriptPlain(FrontRoomsInspectCatalog.Transcript(def.transcript), FrontRoomsInspectLook.OwnLight < .15f);
        }
    }

    /// <summary>
    /// A catalog transcript as plain text, one line per line, never a raw marker (format: FrontRoomsInspectCatalog.Transcripts).
    /// A glow line ('\u0001') shows only when glowLegible. A region head ('\u0002') shows as its name after a blank line, and
    /// only when a line of its region shows. Lines before the first head (the title band) come first. A region whose first
    /// shown line repeats its head word for word says it once, as the head (平面视觉 G9, 10-24). Empty for null / none.
    /// </summary>
    public static string TranscriptPlain(string[] lines, bool glowLegible)
    {
        if (lines == null || lines.Length == 0) return "";
        var sb = new System.Text.StringBuilder();
        string head = null;
        foreach (var line in lines)
        {
            var mark = line.Length > 0 ? line[0] : '\0';
            if (mark == '\u0002') { head = line.Substring(1); continue; }
            var glow = mark == '\u0001';
            if (glow && !glowLegible) continue;
            var text = glow ? line.Substring(1) : line;
            if (head != null)
            {
                if (sb.Length > 0) sb.Append("\n\n");
                sb.Append(FrontRoomsLanguage.T(head));
                var repeat = text == head;
                head = null;
                if (repeat) continue;
            }
            if (sb.Length > 0) sb.Append('\n');
            sb.Append(FrontRoomsLanguage.T(text));
        }
        return sb.ToString();
    }

    /// <summary>The transcript panel's share of the safe area, at its right (平面视觉 G9; FrontRoomsTouchLayout.TranscriptPanel).</summary>
    public const float TranscriptPanelShare = .36f;

    /// <summary>
    /// The viewport rect left free for the transcript panel (the right 36 % is reserved; safe area on phones). On a handheld the
    /// free rect ends where the panel begins: the panel stands in the bleed safe area (FrontRoomsTouchLayout.TranscriptPanel), so
    /// on the iPhone 16 Pro the subject keeps left of x 542 of 874 pt, the panel's x 542–812.
    /// </summary>
    public static Rect FreeScreenRect
    {
        get
        {
            var safe = SafeViewport();
            if (!showTranscript) return safe;
            if (!FrontRoomsHandheld.Active) return new Rect(safe.x, safe.y, safe.width * .64f, safe.height);
            var px = FrontRoomsHandheld.ScreenPixels;
            var bleed = FrontRoomsHandheld.BleedSafeAreaPixels;
            var panelLeft = px.x > 0f && bleed.width > 0f ? (bleed.x + bleed.width * (1f - TranscriptPanelShare)) / px.x : safe.x + safe.width * (1f - TranscriptPanelShare);
            return Rect.MinMaxRect(safe.xMin, safe.yMin, Mathf.Clamp(panelLeft, safe.xMin, safe.xMax), safe.yMax);
        }
    }

    /// <summary>The player's field of view as the rig keeps it (authored, before a handheld widens it); 76 until a rig was seen.</summary>
    public static float RigBaseFov => cameraRig != null ? cameraRig.BaseFov : 76f;

    /// <summary>The rig's camera (the game's render camera) once a close-up target was solved; null before.</summary>
    public static Camera RigCamera => rigCamera;

    /// <summary>
    /// The current close-up's framed face (the target's size) as a viewport rect through the rig's camera as it stands now
    /// (x right, y up, 0..1); empty when no flat close-up is open. Office terminals map taps through it (computer_ui 41 §5.4)
    /// and frame the phone's dark surround with it.
    /// </summary>
    public static Rect CurrentFaceViewportRect => ViewportRectOf(current != null ? current.Size : default);

    static Rect ViewportRectOf(Vector2 size)
    {
        if (!active || current == null || kind == InspectKind.Object || rigCamera == null) return default;
        var f = current.Face;
        var half = size * .5f;
        var r = f.rotation * Vector3.right * half.x;
        var u = f.rotation * Vector3.up * half.y;
        float x0 = float.PositiveInfinity, y0 = float.PositiveInfinity, x1 = float.NegativeInfinity, y1 = float.NegativeInfinity;
        for (var i = 0; i < 4; i++)
        {
            var p = rigCamera.WorldToViewportPoint(f.position + ((i & 1) == 0 ? r : -r) + ((i & 2) == 0 ? u : -u));
            if (p.z <= 0f) return default;
            x0 = Mathf.Min(x0, p.x); x1 = Mathf.Max(x1, p.x);
            y0 = Mathf.Min(y0, p.y); y1 = Mathf.Max(y1, p.y);
        }
        return Rect.MinMaxRect(x0, y0, x1, y1);
    }

    // ---------------------------------------------------------------- registry
    /// <summary>Called by FrontRoomsInspectable (and the EditMode tests).</summary>
    public static void Register(FrontRoomsInspectable t)
    {
        if (t == null || targets.Contains(t)) return;
        targets.Add(t);
    }

    public static void Unregister(FrontRoomsInspectable t)
    {
        if (t == null) return;
        targets.Remove(t);
        cache.Remove(FrontRoomsObjectId.Of(t));
        if (lastShown == t) lastShown = null;
        if (active && current == t && !closing)
        {
            if (AbortRequested != null) AbortRequested.Invoke();
            else Abort();
        }
        else if (active && current == t) Finish();
    }

    /// <summary>Every registered target (tests and the Level Designer walker).</summary>
    public static int CopyTargets(List<FrontRoomsInspectable> into)
    {
        into.Clear();
        into.AddRange(targets);
        return into.Count;
    }

    // ---------------------------------------------------------------- aim
    /// <summary>Nearest available, in-reach, in-angle target whose padded world OBB the ray enters before maxDistance. No allocation.</summary>
    public static bool Find(in Ray ray, float maxDistance, out FrontRoomsInspectable target)
    {
        target = null;
        var best = float.PositiveInfinity;
        for (var i = targets.Count - 1; i >= 0; i--)
        {
            var t = targets[i];
            if (t == null) { targets.RemoveAt(i); continue; }
            if (!t.isActiveAndEnabled || t.Def == null) continue;
            if (!t.Def.ship && !DevTargets) continue;
            if (t.Available != null && !t.Available()) continue;
            if (!t.Raycast(ray, out var d) || d > maxDistance || d >= best) continue;
            var sticky = t == lastShown;
            if (d > t.Def.Reach + (sticky ? FrontRoomsShotTimings.Inspect.ReachHysteresis : 0f)) continue;
            if (t.Kind != InspectKind.Object)
            {
                var f = t.Face;
                var angle = Vector3.Angle(f.rotation * Vector3.forward, ray.origin - f.position);
                if (t.Kind == InspectKind.Peek) angle = Mathf.Min(angle, 180f - angle);   // a lite is seen from both faces
                if (angle > t.Def.ApproachAngle + (sticky ? FrontRoomsShotTimings.Inspect.AngleHysteresis : 0f)) continue;
            }
            best = d;
            target = t;
        }
        lastShown = target;
        return target != null;
    }

    static Camera CameraOf(FrontRoomsCameraRig rig)
    {
        if (rig == null) return null;
        if (rig != cameraRig || rigCamera == null)
        {
            cameraRig = rig;
            rigCamera = rig.Eye != null ? rig.Eye.GetComponentInChildren<Camera>(true) : null;
            ignoreBody = rig.Eye != null ? rig.Eye.parent : null;
        }
        return rigCamera;
    }

    static Rect SafeViewport()
    {
        if (!FrontRoomsHandheld.Active) return new Rect(0f, 0f, 1f, 1f);
        var px = FrontRoomsHandheld.ScreenPixels;
        var s = FrontRoomsHandheld.SafeAreaPixels;
        if (px.x <= 0f || px.y <= 0f) return new Rect(0f, 0f, 1f, 1f);
        return new Rect(s.x / px.x, s.y / px.y, s.width / px.x, s.height / px.y);
    }

    /// <summary>The solver input for a target from the rig's base eye, camera and the face now.</summary>
    public static FrontRoomsInspectFraming.Input InputFor(FrontRoomsInspectable t, Pose eye, float baseFovDeg, float aspect, float nearPlane, bool withWorld)
    {
        var d = t.Def;
        var f = t.Face;
        var input = new FrontRoomsInspectFraming.Input
        {
            face = f,
            size = t.Size,
            depthFront = t.DepthFront,
            depthBack = t.DepthBack,
            margin = d.Margin,
            screen = d.ScreenRect ?? default,
            // A full-bleed face (the phone terminal) frames on the whole screen: no safe area, no transcript panel.
            safeArea = d.bleed ? new Rect(0f, 0f, 1f, 1f) : SafeViewport(),
            free = d.bleed ? new Rect(0f, 0f, 1f, 1f) : FreeScreenRect,
            // The FOV the rig draws: a handheld view squarer than 16:9 widens it (FrontRoomsHandheld.AspectFov, 2026-10-24);
            // desktop and wider views draw it as authored.
            fov = FrontRoomsHandheld.AspectFov(baseFovDeg + d.FovDelta, aspect),
            pathFov = FrontRoomsHandheld.AspectFov(baseFovDeg, aspect),
            aspect = aspect,
            nearPlane = nearPlane,
            eye = eye.position,
            minDist = d.MinDist,
            maxDist = d.MaxDist,
            maxAngle = d.MaxAngleFor(f.position.y),
            maxYawOff = d.MaxYawOff,
            distMaxA = d.DistMaxA,
            minY = eye.position.y - d.MaxDrop,   // Inspect.MaxDrop unless the def sets its own (InspectDef.maxDrop)
            maxY = eye.position.y + d.MaxRise,
            dist = d.dist,
            sweep = withWorld ? SweepDelegate : null,
            overlap = withWorld ? OverlapDelegate : null,
        };
        if (!fullView || t != current) return input;
        // The full view: the content alone on the whole screen, square on, whatever angle the target's close-up keeps.
        input.size = ContentSize(t);
        input.depthFront = input.depthBack = 0f;
        input.margin = FullViewMargin;
        input.screen = default;
        input.safeArea = input.free = new Rect(0f, 0f, 1f, 1f);
        input.dist = null;
        input.minDist = FullViewMinDist;
        input.maxYawOff = 0f;
        input.maxY = eye.position.y + FrontRoomsShotTimings.Inspect.SquareRise;
        return input;
    }

    static Vector2 ContentSize(FrontRoomsInspectable t) => t.Def != null && t.Def.HasContent ? new Vector2(t.Def.content[0], t.Def.content[1]) : t.Size;

    /// <summary>The last cached solve for a target (gizmos and tests).</summary>
    public static FrontRoomsInspectFraming.Result LastSolveFor(FrontRoomsInspectable t) =>
        t != null && cache.TryGetValue(FrontRoomsObjectId.Of(t), out var e) ? e.result : default;

    static FrontRoomsInspectFraming.Result SolveFor(FrontRoomsInspectable t, FrontRoomsCameraRig rig)
    {
        var cam = CameraOf(rig);
        var eye = rig.BaseEye;
        var aspect = cam != null ? cam.aspect : 16f / 9f;
        var near = cam != null ? cam.nearClipPlane : .06f;
        var f = t.Face;
        var safe = SafeViewport();
        var free = FreeScreenRect;
        var id = FrontRoomsObjectId.Of(t);
        if (cache.TryGetValue(id, out var e) && e.valid
            && (e.eye - eye.position).sqrMagnitude < 1e-4f
            && Quaternion.Angle(e.eyeRotation, eye.rotation) < .5f
            && Mathf.Abs(e.aspect - aspect) < 1e-4f && Mathf.Abs(e.fov - rig.BaseFov) < 1e-3f
            && e.safe == safe && e.free == free && e.full == (fullView && t == current)
            && (e.facePosition - f.position).sqrMagnitude < 1e-8f && Quaternion.Angle(e.faceRotation, f.rotation) < .01f)
            return e.result;
        FrontRoomsInspectFraming.Result result;
        if (t.Kind == InspectKind.Object) result = SolveObject(t, eye);
        else if (t.Kind == InspectKind.Peek) result = SolvePeek(t, eye);
        else
        {
            ignoreBody = rig.Eye != null ? rig.Eye.parent : null;
            currentSolveTarget = t;
            var input = InputFor(t, eye, rig.BaseFov, aspect, near, true);
            result = FrontRoomsInspectFraming.Solve(input);
            currentSolveTarget = null;
        }
        cache[id] = new CacheEntry { valid = true, eye = eye.position, eyeRotation = eye.rotation, aspect = aspect, fov = rig.BaseFov, safe = safe, free = free, full = fullView && t == current, facePosition = f.position, faceRotation = f.rotation, result = result };
        return result;
    }

    static FrontRoomsInspectable currentSolveTarget;

    /// <summary>§3.2 step 7: the object comes to its distance in front of the eye, clamped by a sphere sweep; minDist must be reachable.</summary>
    static FrontRoomsInspectFraming.Result SolveObject(FrontRoomsInspectable t, Pose eye)
    {
        var d = t.Def;
        var forward = eye.rotation * Vector3.forward;
        var want = d.BaseDist > 0f ? d.BaseDist : Mathf.Max(d.MinDist, t.BoundingRadius * 2f / .5f / (2f * Mathf.Tan((76f + d.FovDelta) * .5f * Mathf.Deg2Rad)));
        var radius = t.BoundingRadius + .02f;
        var reach = SweepWorld(eye.position, eye.position + forward * want, radius);
        var minDist = Mathf.Min(d.MinDist, .15f);
        if (reach < minDist) return new FrontRoomsInspectFraming.Result { ok = false, why = "no room in front of the eye" };
        var dist = Mathf.Min(want, reach);
        return new FrontRoomsInspectFraming.Result { ok = true, why = "", pose = eye, distance = dist, direction = -forward };
    }

    /// <summary>
    /// Door vision (30_design 4.3): the camera 0.10 m from the glass mid-plane on the eye's side, centred on the lite across,
    /// its height the eye's held to 1.35-1.75 m (the lite's centre is 1.524 m above the floor), looking straight through.
    /// </summary>
    static FrontRoomsInspectFraming.Result SolvePeek(FrontRoomsInspectable t, Pose eye)
    {
        var f = t.Face;
        var n = f.rotation * Vector3.forward;
        n.y = 0f;
        if (n.sqrMagnitude < 1e-6f) return new FrontRoomsInspectFraming.Result { ok = false, why = "lite not upright" };
        n.Normalize();
        var side = Vector3.Dot(eye.position - f.position, n) >= 0f ? 1f : -1f;
        var toward = n * side;
        PeekBand(t.GetComponent<FrontRoomsDoorLite>(), f.position.y, out var bandLo, out var bandHi);
        var y = Mathf.Clamp(eye.position.y, bandLo, bandHi);
        var pos = new Vector3(f.position.x, y, f.position.z) + toward * PeekDistance;
        return new FrontRoomsInspectFraming.Result
        {
            ok = true, why = "", pose = new Pose(pos, Quaternion.LookRotation(-toward, Vector3.up)), distance = PeekDistance,
            direction = toward, lookMin = new Vector2(-PeekYaw, -PeekPitch), lookMax = new Vector2(PeekYaw, PeekPitch),
        };
    }

    /// <summary>The peek eye's height band: 1.35-1.75 m, and on a map lite also held so half the shot's height (0.078 m at
    /// 0.10 m, 76 deg) stays on the glass; F1 keeps 1.35-1.75 exactly. The Run's low F5 needs this (the eye 1.50 m): at the plain
    /// band the eye sits level with its top rail and the shot is leaf (51_lite_forms_for_red 3).</summary>
    static void PeekBand(FrontRoomsDoorLite lite, float faceY, out float lo, out float hi)
    {
        var map = lite != null && lite.Root != null && lite.LiteKind == FrontRoomsDoorLite.Kind.MapDoor;
        var floorY = map ? lite.Root.position.y : faceY - PeekLiteCentreY;
        lo = floorY + PeekEyeMin;
        hi = floorY + PeekEyeMax;
        if (!map) return;
        const float halfShot = .078f;
        var r = lite.Rect;
        var a = floorY + r.z + halfShot;
        var b = floorY + r.w - halfShot;
        if (a > b) { lo = hi = floorY + (r.z + r.w) * .5f; return; }
        lo = Mathf.Min(Mathf.Max(lo, a), b);
        hi = Mathf.Max(Mathf.Min(hi, b), lo);
    }

    /// <summary>A pose solves for this eye, aspect, FOV and safe area, and its path is clear (cached).</summary>
    public static bool CanOpen(FrontRoomsInspectable target, FrontRoomsCameraRig rig)
    {
        // Not gated on Active: during the 0.40 s return the prompt may show; the game's transient gate swallows E (C4).
        if (target == null || rig == null || target.Def == null) return false;
        return SolveFor(target, rig).ok;
    }

    // ---------------------------------------------------------------- world queries (the solver's delegates)
    static bool Ignored(Collider c) => c == null || c.isTrigger || (ignoreBody != null && c.transform.IsChildOf(ignoreBody));

    /// <summary>The clear distance a sphere travels from a to b: colliders (not the body, not triggers) and the other targets' boxes.</summary>
    static float SweepWorld(Vector3 a, Vector3 b, float radius)
    {
        var delta = b - a;
        var length = delta.magnitude;
        if (length < 1e-5f) return 0f;
        var dir = delta / length;
        var reach = length;
        if (Physics.CheckSphere(a, radius, ~0, QueryTriggerInteraction.Ignore))
        {
            // Starting in contact with the body only is fine; a wall at the eye blocks.
            var n = Physics.OverlapSphereNonAlloc(a, radius, overlapHits, ~0, QueryTriggerInteraction.Ignore);
            for (var i = 0; i < n; i++)
                if (!Ignored(overlapHits[i])) return 0f;
        }
        var count = Physics.SphereCastNonAlloc(a, radius, dir, sweepHits, length, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < count; i++)
        {
            if (Ignored(sweepHits[i].collider)) continue;
            reach = Mathf.Min(reach, sweepHits[i].distance);
        }
        // Render-only targets have no colliders: their boxes block the path too (never the one being solved).
        var ray = new Ray(a, dir);
        for (var i = 0; i < targets.Count; i++)
        {
            var other = targets[i];
            if (other == null || other == currentSolveTarget || other == current || !other.isActiveAndEnabled) continue;
            if (other.Raycast(ray, out var d) && d < reach) reach = d;
        }
        return reach;
    }

    static bool OverlapWorld(Vector3 p, float radius)
    {
        var n = Physics.OverlapSphereNonAlloc(p, radius, overlapHits, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (!Ignored(overlapHits[i])) return true;
        return false;
    }

    // ---------------------------------------------------------------- open / close
    /// <summary>Begins ShotKind.Inspect (fullPose, ease Sine, rotBlendOut .15, lockMove, lockLook, cancel Relay). Null if it cannot.</summary>
    public static ShotHandle Open(FrontRoomsInspectable target, FrontRoomsCameraRig rig)
    {
        if (target == null || rig == null || active || target.Def == null) return null;
        var result = SolveFor(target, rig);
        if (!result.ok) return null;
        current = target;
        def = target.Def;
        kind = target.Kind;
        held = false;
        return Begin(rig, result, target.Face, target.Size, target.Kind == InspectKind.Object ? target.Display : null, target.BoxCentreWorld);
    }

    /// <summary>Key hand-off (C21): the held key's root moves to the camera; on close it returns to heldPose, then HeldReturned fires.</summary>
    public static ShotHandle OpenHeld(Transform heldDisplay, string kit, Pose heldPose, FrontRoomsCameraRig rig)
    {
        if (heldDisplay == null || rig == null || active) return null;
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        var d = info != null && info.inspect != null && info.inspect.IsSet ? info.inspect : FrontRoomsInspectCatalog.Fallback(kit);
        if (d == null) d = new InspectDef { kind = "object", verb = "look", dist = new[] { .20f, .15f }, minDist = .15f, sound = "keys" };
        current = null;
        def = d;
        kind = InspectKind.Object;
        held = true;
        heldDisplay.SetPositionAndRotation(heldPose.position, heldPose.rotation);
        var eye = rig.BaseEye;
        var reach = SweepWorld(eye.position, eye.position + eye.rotation * Vector3.forward * Mathf.Max(.2f, d.BaseDist), .08f);
        var result = new FrontRoomsInspectFraming.Result { ok = reach >= .15f, pose = eye, distance = Mathf.Min(d.BaseDist > 0f ? d.BaseDist : .2f, reach) };
        if (!result.ok) { def = null; held = false; return null; }
        return Begin(rig, result, new Pose(heldDisplay.position, heldDisplay.rotation), Vector2.one * .1f, heldDisplay, RendererCentre(heldDisplay, heldDisplay.position));
    }

    static ShotHandle Begin(FrontRoomsCameraRig rig, FrontRoomsInspectFraming.Result result, Pose facePose, Vector2 size, Transform objectDisplay, Vector3 objectCentre)
    {
        var cam = CameraOf(rig);
        solved = result;
        face = facePose;
        faceRight = FrontRoomsInspectFraming.FaceRight(face);
        faceUp = FrontRoomsInspectFraming.FaceUp(face);
        viewDir = result.direction;
        fovDeltaShot = def.FovDelta;
        baseFov = rig.BaseFov + fovDeltaShot;
        shotRig = rig;
        age = 0f;
        closing = false;
        endRequested = false;
        reframing = prevLegLive = false;
        reframeWhy = "";
        fullView = false;
        zoom = zoomVel = zoomTarget = 0f;
        look = lookVel = lookTarget = pan = panVel = panTarget = turn = turnVel = turnTarget = Vector2.zero;
        display = null;
        var eye = rig.BaseEye;
        var viewportHeight = cam != null ? cam.pixelHeight : 1080f;
        var screenArcmin = FrontRoomsInspectFraming.ScreenArcmin(FrontRoomsHandheld.Active, FrontRoomsHandheld.IsTablet);
        var input = current != null && kind != InspectKind.Object
            ? InputFor(current, eye, rig.BaseFov, cam != null ? cam.aspect : 16f / 9f, cam != null ? cam.nearClipPlane : .06f, false)
            : new FrontRoomsInspectFraming.Input { fov = baseFov, minDist = def.MinDist };
        if (kind == InspectKind.Peek)
        {
            // door vision: no zoom, no pan, no framing solve; the face is the glass seen from the eye's side
            fovDeltaShot = 0f;
            baseFov = rig.BaseFov;
            zoomStep = new FrontRoomsInspectFraming.Zoom { distance = PeekDistance, fov = baseFov, offered = false };
            zoomDistance = PeekDistance;
            zoomCentre = panMin = panMax = Vector2.zero;
            face = new Pose(face.position, Quaternion.LookRotation(result.direction, Vector3.up));
            faceRight = FrontRoomsInspectFraming.FaceRight(face);
            faceUp = FrontRoomsInspectFraming.FaceUp(face);
            peekLite = current != null ? current.GetComponent<FrontRoomsDoorLite>() : null;
            if (cam != null) { peekBaseNear = cam.nearClipPlane; PeekNearNow = peekBaseNear; }
        }
        else if (kind == InspectKind.Object)
        {
            objectDistance = result.distance;
            var zd = def.ZoomDist > 0f ? def.ZoomDist : .7f * objectDistance;
            objectZoomDistance = Mathf.Max(Mathf.Min(def.MinDist, .15f), zd);
            BindDisplay(objectDisplay, eye, objectCentre);
            // Fill: the presented render bounds take ObjectFill of the frame (§3.3 E2), never past the texel cap at the
            // reference height, never wider than base + fovDelta (v1 left the key at 29 % h).
            fovDeltaShot = ObjectFovDelta(rig.BaseFov, cam != null ? cam.aspect : 16f / 9f);
            baseFov = rig.BaseFov + fovDeltaShot;
            zoomStep = new FrontRoomsInspectFraming.Zoom { distance = objectZoomDistance, fov = baseFov, offered = ZoomInputWired && objectZoomDistance <= objectDistance * (1f - FrontRoomsInspectFraming.ZoomMinGain) };
        }
        else
        {
            var cap = def.SmallestCapMm;
            zoomStep = FrontRoomsInspectFraming.ZoomFor(input, cap, screenArcmin, viewportHeight, def.TexelsPerMetre, result.distance);
            if (def.ZoomDist > 0f && cap <= 0f) { zoomStep.distance = def.ZoomDist; zoomStep.offered = def.ZoomDist <= result.distance * (1f - FrontRoomsInspectFraming.ZoomMinGain); }
            if (!ZoomInputWired) zoomStep.offered = false;   // no zoom input yet: no step, no CLOSER hint
            zoomDistance = zoomStep.distance;
            var t = Mathf.Tan(zoomStep.fov * .5f * Mathf.Deg2Rad);
            var aspect = cam != null ? cam.aspect : 16f / 9f;
            var viewH = 2f * zoomDistance * t;
            var viewW = viewH * aspect;
            // The step's FOV was solved as drawn; the rig takes it authored (it widens it again on a handheld squarer than 16:9).
            if (zoomStep.fov < input.fov - 1e-4f) zoomStep.fov = AuthoredFov(zoomStep.fov, aspect);
            else if (FrontRoomsHandheld.Active) zoomStep.fov = baseFov;
            if (RegionNearest(result.centreOnFace, size, out var regionCentre))
            {
                // The first zoom-in frames the readable region nearest the base view's centre (the placard's legend),
                // centred in the screen above the hint band, so its 2.4 mm line sits clear of the hint (v1 aimed at the
                // screen centre's point of the face: the legend landed at viewport x 0.76, cut top and bottom).
                zoomCentre = new Vector2(regionCentre.x, regionCentre.y - HintBand * .5f * viewH);
            }
            else
            {
                // No region: the point of the face nearest the screen centre, inset so the zoom view stays on the face.
                var insetX = Mathf.Max(0f, (size.x - viewW) * .5f);
                var insetY = Mathf.Max(0f, (size.y - viewH) * .5f);
                zoomCentre = new Vector2(Mathf.Clamp(result.centreOnFace.x, -insetX, insetX), Mathf.Clamp(result.centreOnFace.y, -insetY, insetY));
            }
            // Pan limits of the view centre (the framed rect + margin), swept at the zoom distance so the rig's clamp never fires.
            panMin = result.panMin - zoomCentre;
            panMax = result.panMax - zoomCentre;
            SweepPanLimits(result.pathRadius);
        }
        var travel = kind == InspectKind.Object ? Vector3.Distance(objectCentre, eye.position + eye.rotation * Vector3.forward * objectDistance)
            : Vector3.Distance(eye.position, result.pose.position);
        var blendIn = Mathf.Clamp(FrontRoomsShotTimings.Inspect.TravelBase + FrontRoomsShotTimings.Inspect.TravelPerMetre * travel,
            FrontRoomsShotTimings.Inspect.TravelMin, FrontRoomsShotTimings.Inspect.TravelMax);
        var spec = new ShotSpec
        {
            kind = ShotKind.Inspect,
            target = PoseDelegate,
            focus = face.position,
            blendIn = blendIn,
            blendOut = FrontRoomsShotTimings.Inspect.BlendOut,
            // Square on, the way back can turn as far as the prompt's 60° edge: the same peak as the 35° it was timed on.
            rotBlendOut = Mathf.Min(FrontRoomsShotTimings.Inspect.BlendOut, FrontRoomsShotTimings.Inspect.RotBlendOut * Mathf.Max(1f, Quaternion.Angle(eye.rotation, result.pose.rotation) / 35f)),
            fovDelta = fovDeltaShot,
            fov = FovDelegate,
            lockMove = true,
            lockLook = true,
            // C36: a target without the threat gate (the door peek) is never let go by the rig's CancelForRelay.
            cancel = def.ThreatGated ? ShotCancel.Relay : ShotCancel.None,
            fullPose = true,
            ease = ShotEase.Sine,
            fovMin = Mathf.Min(zoomStep.fov < baseFov - 1e-3f ? zoomStep.fov : 999f, fovDeltaShot < -FrontRoomsShotTimings.MaxFovDeltaDeg ? baseFov : 999f),
        };
        if (spec.fovMin > 900f) spec.fovMin = 0f;
        // The light the eye adapts to: the cell the face looks into (the held key: where the player stands). Read here; a
        // paused world keeps it for the whole hold, and while the world runs (A43) LateTick reads it again every frame.
        lightProbe = held || current == null ? eye.position : face.position + (face.rotation * Vector3.forward) * FrontRoomsInspectLook.LightProbeAhead;
        if (kind == InspectKind.Peek) lightProbe = face.position - result.direction * (FrontRoomsInspectLook.LightProbeAhead + .5f);   // the far room the eye adapts to
        lightW = FrontRoomsInspectLook.CellLightAt(map, lightProbe);
        shot = rig.BeginShot(spec);
        active = true;
        QueueHints();
        EnsureRunner();
        FrontRoomsInspectLook.Begin(runner != null ? runner.transform : null, kind);
        FrontRoomsInspectReadCue.OnOpened();   // RG4: a new visit (a visit after the read opens settled)
        Opened?.Invoke(current);
        return shot;
    }

    static void SweepPanLimits(float radius)
    {
        var zoomPose = ZoomPose(Vector2.zero);
        var p = zoomPose.position;
        float Clear(Vector3 dir, float wanted) => wanted <= 0f ? 0f : Mathf.Max(0f, SweepWorld(p, p + dir * wanted, radius) - .01f);
        panMax.x = Mathf.Min(panMax.x, Clear(faceRight, panMax.x));
        panMin.x = -Mathf.Min(-panMin.x, Clear(-faceRight, -panMin.x));
        panMax.y = Mathf.Min(panMax.y, Clear(faceUp, panMax.y));
        panMin.y = -Mathf.Min(-panMin.y, Clear(-faceUp, -panMin.y));
    }

    static Vector3 RendererCentre(Transform root, Vector3 fallback)
    {
        var renderers = root.GetComponentsInChildren<Renderer>();
        if (renderers.Length == 0) return fallback;
        var b = renderers[0].bounds;
        for (var i = 1; i < renderers.Length; i++) b.Encapsulate(renderers[i].bounds);
        return b.center;
    }

    static void BindDisplay(Transform objectDisplay, Pose eye, Vector3 objectCentre)
    {
        display = objectDisplay;
        if (display == null) return;
        displayParent = display.parent;
        displayLocalPosition = display.localPosition;
        displayLocalRotation = display.localRotation;
        displayLocalScale = display.localScale;
        displayStart = new Pose(display.position, display.rotation);
        var centre = RendererCentre(display, objectCentre);
        // Off the wall first: half the way to the eye along the face normal, at most ObjectLift.
        var normal = face.rotation * Vector3.forward;
        displayLift = normal * Mathf.Min(ObjectLift, .5f * Mathf.Max(0f, Vector3.Dot(eye.position - centre, normal)));
        centreOffsetLocal = Quaternion.Inverse(display.rotation) * (centre - display.position);
        // Present the face to the camera, text-up = camera up; keep the object's own roll about the view axis otherwise.
        var faceNormalWorld = face.rotation * Vector3.forward;
        var faceUpWorld = face.rotation * Vector3.up;
        var toFace = Quaternion.Inverse(Quaternion.LookRotation(faceNormalWorld, faceUpWorld)) * display.rotation;   // display in face frame
        var camForward = eye.rotation * Vector3.forward;
        var camUp = eye.rotation * Vector3.up;
        presentRotationLocal = Quaternion.Inverse(eye.rotation) * (Quaternion.LookRotation(-camForward, camUp) * toFace);
    }

    /// <summary>Phase.Inspect only, before rig.Tick: look (degrees), zoom (steps; continuous for pinch), toggle.</summary>
    public static void Tick(float dt, Vector2 lookDegrees, float zoomSteps, bool zoomToggle)
    {
        if (!active || closing) return;
        age += dt;
        FrontRoomsInspectReadCue.OnTick(dt);   // RG4: the cue's clock runs with the close-up's (never under the pause card)
        TickReframe(dt);
        if (zoomStep.offered)
        {
            if (zoomToggle) zoomTarget = zoomTarget > .5f ? 0f : 1f;
            else if (zoomSteps != 0f) zoomTarget = Mathf.Clamp01(zoomTarget + zoomSteps);
        }
        switch (kind)
        {
            case InspectKind.Flat:
                if (zoomTarget > .5f)
                {
                    var k = Mathf.Max(zoomDistance, .05f) * Mathf.Deg2Rad;
                    panTarget = new Vector2(Mathf.Clamp(panTarget.x + lookDegrees.x * k, panMin.x, panMax.x), Mathf.Clamp(panTarget.y + lookDegrees.y * k, panMin.y, panMax.y));
                    lookTarget = Vector2.zero;
                }
                else
                {
                    lookTarget = new Vector2(Mathf.Clamp(lookTarget.x + lookDegrees.x, solved.lookMin.x, solved.lookMax.x),
                                             Mathf.Clamp(lookTarget.y + lookDegrees.y, solved.lookMin.y, solved.lookMax.y));
                    panTarget = Vector2.zero;
                }
                break;
            case InspectKind.Panel:
                var orbit = def.Orbit;
                lookTarget = new Vector2(Mathf.Clamp(lookTarget.x + lookDegrees.x, -orbit, orbit), Mathf.Clamp(lookTarget.y + lookDegrees.y, -10f, 10f));
                break;
            case InspectKind.Object:
                // D11 (InspectDef.noTurn): a handed card stays square on while it is read; look does not turn it.
                if (!def.noTurn) turnTarget = new Vector2(turnTarget.x + lookDegrees.x, Mathf.Clamp(turnTarget.y - lookDegrees.y, -80f, 80f));
                break;
            case InspectKind.Peek:
                lookTarget = new Vector2(Mathf.Clamp(lookTarget.x + lookDegrees.x, -PeekYaw, PeekYaw), Mathf.Clamp(lookTarget.y + lookDegrees.y, -PeekPitch, PeekPitch));
                break;
        }
        var zoomTime = zoomStep.fov < baseFov - 1e-3f ? Mathf.Max(FrontRoomsShotTimings.Inspect.ZoomFovSeconds, FrontRoomsSettings.ReduceFlashing ? .6f : 0f) : FrontRoomsShotTimings.Inspect.ZoomSeconds;
        zoom = Damp(zoom, zoomTarget, ref zoomVel, zoomTime, dt, 1e-5f);
        look = Damp(look, lookTarget, ref lookVel, kind == InspectKind.Panel ? FrontRoomsShotTimings.Inspect.PanSeconds : FrontRoomsShotTimings.Inspect.BaseLookSeconds, dt, 1e-3f);
        pan = Damp(pan, panTarget, ref panVel, FrontRoomsShotTimings.Inspect.PanSeconds, dt, 1e-5f);
        turn = Damp(turn, turnTarget, ref turnVel, FrontRoomsShotTimings.Inspect.TurnSeconds, dt, 1e-3f);
    }

    /// <summary>Tests and the harness: jump the zoom target (the game's v1 passes no zoom input until T3).</summary>
    public static void SetZoomTarget(bool zoomed) { if (active && !closing && zoomStep.offered) zoomTarget = zoomed ? 1f : 0f; }

    static float Damp(float x, float target, ref float v, float time, float dt, float eps)
    {
        if (dt <= 0f) return x;
        x = Mathf.SmoothDamp(x, target, ref v, Mathf.Max(1e-3f, time * .5f), float.PositiveInfinity, dt);
        if (Mathf.Abs(x - target) < eps) { x = target; v = 0f; }
        return x;
    }

    static Vector2 Damp(Vector2 x, Vector2 target, ref Vector2 v, float time, float dt, float eps)
    {
        var vx = v.x; var vy = v.y;
        x.x = Damp(x.x, target.x, ref vx, time, dt, eps);
        x.y = Damp(x.y, target.y, ref vy, time, dt, eps);
        v = new Vector2(vx, vy);
        return x;
    }

    static Pose ZoomPose(Vector2 panOffset)
    {
        var c = face.position + faceRight * (zoomCentre.x + panOffset.x) + faceUp * (zoomCentre.y + panOffset.y);
        return new Pose(c + viewDir * zoomDistance, solved.pose.rotation);
    }

    /// <summary>The shot's target this frame: the solved pose, zoom, pan and look (flat); orbit (panel); the eye (object).</summary>
    static Pose CurrentPose()
    {
        if (kind == InspectKind.Object)
            return shotRig != null ? shotRig.BaseEye : solved.pose;
        var bp = BasePose();
        if (kind == InspectKind.Peek)
        {
            // past 70 % of a clamp the head leans along the glass toward that side (+-5 cm across; the height held in the band)
            var lx = Lean(look.x / PeekYaw);
            var ly = Lean(look.y / PeekPitch);
            var right = bp.rotation * Vector3.right;
            PeekBand(peekLite, face.position.y, out var bandLo, out var bandHi);
            var p = bp.position + right * (lx * PeekLean);
            p.y = Mathf.Clamp(p.y + ly * PeekLean, bandLo, bandHi);
            return new Pose(p, bp.rotation * Quaternion.Euler(-look.y, look.x, 0f));
        }
        if (kind == InspectKind.Panel)
        {
            var orbit = Quaternion.AngleAxis(look.x, Vector3.up) * Quaternion.AngleAxis(-look.y, bp.rotation * Vector3.right);
            var basePos = Vector3.Lerp(bp.position, ZoomPose(Vector2.zero).position, zoom);
            return new Pose(face.position + orbit * (basePos - face.position), orbit * bp.rotation);
        }
        var zp = ZoomPose(pan);
        var position = Vector3.Lerp(bp.position, zp.position, zoom);
        var rotation = bp.rotation * Quaternion.Euler(-look.y, look.x, 0f);
        return new Pose(position, rotation);
    }

    static float Lean(float u)
    {
        var a = Mathf.Abs(u);
        if (a <= PeekLeanFrom) return 0f;
        return Mathf.Sign(u) * Mathf.Clamp01((a - PeekLeanFrom) / (1f - PeekLeanFrom));
    }

    // ---------------------------------------------------------------- transcript reframe (T7 on phones, G9)
    /// <summary>
    /// Turns the transcript panel on or off: the one entry point (the ShowTranscript setter calls it; the phone's TEXT chip and
    /// the desktop setting both come here). Outside a close-up, or while one returns, it only sets the flag: the next CanOpen /
    /// Open solves for it. During a flat or panel close-up it solves the pose again for the new FreeScreenRect (with the
    /// panel: the subject left of it; without: back to the full safe area, the same pose the open had) and eases the camera
    /// there on the open's own curve (sine in-out) and time (0.30 s + 0.12 s a metre, 0.40–0.55 s; × 1.5 at reduced Camera
    /// motion, a cut at Off). A toggle while one eases blends from where the camera is and keeps its speed: the running
    /// ease goes on under the new one. Look, zoom and pan keep working throughout. When no pose fits the new rect the camera
    /// stays (ReframeWhy says why). The object kind and the held key do not move. Never changes how long ShowTranscript lasts.
    /// </summary>
    public static void SetTranscript(bool on)
    {
        if (showTranscript == on) return;
        showTranscript = on;
        if (!fullView) Reframe();
    }

    /// <summary>The full view is on offer: a flat close-up that has arrived (the tap that opened it never counts), not a terminal,
    /// whose picture takes its own taps.</summary>
    public static bool FullViewOffered => active && !closing && !held && current != null && kind == InspectKind.Flat
        && !FrontRoomsInspectTerminal.Owns;

    /// <summary>The content alone fills the screen (FrontRoomsInspectFullView masks the room around it).</summary>
    public static bool FullView => fullView && active && !closing;

    /// <summary>The second tap, in and out (Red 2026-10-30). A pose that cannot be reached keeps the close-up as it is.</summary>
    public static void ToggleFullView()
    {
        if (!FullViewOffered || age < FullViewAfter) return;
        fullView = !fullView;
        if (!Reframe()) fullView = !fullView;
    }

    /// <summary>The content's rect on screen (viewport, y up), as <see cref="CurrentFaceViewportRect"/> for the framed face.</summary>
    public static Rect ContentViewportRect => ViewportRectOf(current != null ? ContentSize(current) : default);

    /// <summary>The camera eases to the framing for the current transcript or full view. False when no pose solves.</summary>
    static bool Reframe()
    {
        if (!active || closing || held || current == null || kind == InspectKind.Object || shotRig == null) return false;
        var result = SolveFor(current, shotRig);
        if (!result.ok) { reframeWhy = result.why ?? "no pose"; return false; }
        reframeWhy = "";
        var from = BasePose();
        if (reframing)
        {
            // The running ease keeps going under the new one (its own start frozen where it is now): no speed step.
            prevLeg = new ReframeLeg { from = prevLegLive ? LegPose(prevLeg) : leg.from, to = solved.pose, k = leg.k, seconds = leg.seconds };
            prevLegLive = true;
        }
        else prevLegLive = false;
        var travel = Vector3.Distance(from.position, result.pose.position);
        var seconds = Mathf.Clamp(FrontRoomsShotTimings.Inspect.TravelBase + FrontRoomsShotTimings.Inspect.TravelPerMetre * travel,
            FrontRoomsShotTimings.Inspect.TravelMin, FrontRoomsShotTimings.Inspect.TravelMax);
        var motion = FrontRoomsSettings.CameraMotionScale;   // as the rig times a full-pose shot (C17)
        seconds = motion <= 0f ? 0f : motion < 1f ? seconds * FrontRoomsShotTimings.Inspect.HalfMotionTimeScale : seconds;
        leg = new ReframeLeg { from = from, to = result.pose, k = 0f, seconds = seconds };
        solved = result;   // the base pose and look limits; the zoom view (viewDir, zoomCentre, pan limits) stays the open's
        reframing = seconds > 0f;
        if (!reframing) prevLegLive = false;
        return true;
    }

    /// <summary>The base pose of a flat or panel close-up: the solved pose, or on its way there after a transcript toggle.</summary>
    static Pose BasePose()
    {
        if (!reframing) return solved.pose;
        var from = prevLegLive ? LegPose(prevLeg) : leg.from;
        return BlendPose(from, solved.pose, FrontRoomsCameraRig.SineIn(leg.k));
    }

    static Pose LegPose(in ReframeLeg l) => BlendPose(l.from, l.to, FrontRoomsCameraRig.SineIn(l.k));

    static Pose BlendPose(Pose a, Pose b, float w) => new Pose(Vector3.Lerp(a.position, b.position, w), Quaternion.Slerp(a.rotation, b.rotation, w));

    /// <summary>Advances the reframe on the inspect clock (Tick, before rig.Tick). Holds while the close-up returns.</summary>
    static void TickReframe(float dt)
    {
        if (!reframing) return;
        if (prevLegLive) prevLeg.k = prevLeg.seconds > 0f ? Mathf.Min(1f, prevLeg.k + dt / prevLeg.seconds) : 1f;
        leg.k = leg.seconds > 0f ? Mathf.Min(1f, leg.k + dt / leg.seconds) : 1f;
        if (leg.k >= 1f) reframing = prevLegLive = false;
    }

    /// <summary>The authored FOV the rig draws as <paramref name="drawn"/> on this view: FrontRoomsHandheld.AspectFov undone
    /// (identity on desktop and on views 16:9 or wider).</summary>
    static float AuthoredFov(float drawn, float aspect)
    {
        if (!FrontRoomsHandheld.Active || aspect <= 0f || aspect >= FrontRoomsHandheld.FovReferenceAspect || drawn <= 0f || drawn >= 179f) return drawn;
        return 2f * Mathf.Atan(Mathf.Tan(drawn * .5f * Mathf.Deg2Rad) * aspect / FrontRoomsHandheld.FovReferenceAspect) * Mathf.Rad2Deg;
    }

    static float CurrentFovDelta() => def == null ? 0f : fovDeltaShot + zoom * (zoomStep.fov - baseFov);

    /// <summary>The flat region nearest a face point (face right / up metres), in face coordinates. False when none has a rect.</summary>
    static bool RegionNearest(Vector2 facePoint, Vector2 faceSize, out Vector2 centre)
    {
        centre = Vector2.zero;
        if (def == null || def.RegionCount == 0) return false;
        // Regions are written in viewer axes (x to the viewer's right); the face's right axis points to the viewer's left
        // for a face that looks at the viewer, so x flips by the sign between the two.
        var sx = Vector3.Dot(faceRight, solved.pose.rotation * Vector3.right) >= 0f ? 1f : -1f;
        var best = float.PositiveInfinity;
        var found = false;
        for (var i = 0; i < def.RegionCount; i++)
        {
            if (!def.TryRegion(i, faceSize, out var c, out _)) continue;
            c.x *= sx;
            var d = (c - facePoint).sqrMagnitude;
            if (d >= best) continue;
            best = d;
            centre = c;
            found = true;
        }
        return found;
    }

    /// <summary>The object kind's FOV delta: the presented render bounds fill ObjectFill of the frame at objectDistance (§3.3 E2).</summary>
    static float ObjectFovDelta(float baseFovDeg, float aspect)
    {
        var widest = baseFovDeg + def.FovDelta;
        if (display == null || objectDistance <= 0f) return def.FovDelta;
        var extent = PresentedExtent();
        if (extent.x <= 0f || extent.y <= 0f) return def.FovDelta;
        var visibleH = Mathf.Max(extent.y, extent.x / Mathf.Max(aspect, .1f)) / ObjectFill;
        var capH = ReferenceHeightPx / (FrontRoomsInspectFraming.MaxTexelMagnification * def.TexelsPerMetre);
        visibleH = Mathf.Max(visibleH, capH);
        // Solved as drawn (a handheld squarer than 16:9 draws a wider FOV than authored), handed to the rig authored.
        var fov = Mathf.Clamp(2f * Mathf.Atan(visibleH * .5f / objectDistance) * Mathf.Rad2Deg, FrontRoomsInspectFraming.MinFov, FrontRoomsHandheld.AspectFov(widest, aspect));
        return AuthoredFov(fov, aspect) - baseFovDeg;
    }

    /// <summary>The display's renderer bounds as presented to the camera: (width, height) in metres, camera axes.</summary>
    static Vector2 PresentedExtent()
    {
        var renderers = display.GetComponentsInChildren<Renderer>();
        var inv = Quaternion.Inverse(display.rotation);
        var min = new Vector2(float.PositiveInfinity, float.PositiveInfinity);
        var max = new Vector2(float.NegativeInfinity, float.NegativeInfinity);
        foreach (var r in renderers)
        {
            if (!r.enabled || !(r is MeshRenderer || r is SkinnedMeshRenderer)) continue;
            var b = r.localBounds;
            var t = r.transform;
            for (var i = 0; i < 8; i++)
            {
                var c = b.center + Vector3.Scale(b.extents, new Vector3((i & 1) == 0 ? -1f : 1f, (i & 2) == 0 ? -1f : 1f, (i & 4) == 0 ? -1f : 1f));
                var v = presentRotationLocal * (inv * (t.TransformPoint(c) - display.position));
                min = Vector2.Min(min, v);
                max = Vector2.Max(max, v);
            }
        }
        return float.IsInfinity(min.x) ? Vector2.zero : max - min;
    }


    /// <summary>Starts the return (rig.EndShot). The adapt volume decays on its own tau.</summary>
    public static void Close(FrontRoomsCameraRig rig)
    {
        endRequested = false;   // the game heard WantsEnd (or the close-up is gone already)
        if (!active || closing) return;
        hintExitA0 = HintAlpha;   // what the row showed, read before closing flips it
        hintExitT = Mathf.Min(Dt, 1f / 60f);
        closing = true;
        fullView = false;
        FrontRoomsInspectLook.Release();
        (rig ?? shotRig)?.EndShot(shot);
        Closed?.Invoke(current);
    }

    static void EndPeekLook()
    {
        if (peekLite != null) peekLite.SetPeek(0f);
        peekLite = null;
        if (peekBaseNear > 0f && rigCamera != null) rigCamera.nearClipPlane = peekBaseNear;
        peekBaseNear = -1f;
    }

    /// <summary>The shot has ended: the object is home, the state clears.</summary>
    static void Finish()
    {
        EndPeekLook();
        RestoreDisplay();
        var wasHeld = held;
        active = closing = held = false;
        reframing = prevLegLive = false;
        current = null;
        shot = null;
        def = null;
        if (wasHeld) HeldReturned?.Invoke();
    }

    static void RestoreDisplay()
    {
        if (display == null) return;
        if (display.parent != displayParent) display.SetParent(displayParent, false);
        display.localPosition = displayLocalPosition;
        display.localRotation = displayLocalRotation;
        display.localScale = displayLocalScale;
        display = null;
    }

    /// <summary>Teardown now (restart, OnDestroy, caught): drops state, volumes to 0, statics reset.</summary>
    public static void Abort()
    {
        EndPeekLook();
        RestoreDisplay();
        active = closing = held = endRequested = fullView = false;
        current = lastShown = null;
        shot = null;
        def = null;
        shotRig = null;
        age = 0f;
        hintText = "";
        hintAlpha = 0f;
        hintExitA0 = 0f;
        hintQueueLength = 0;
        DevTargets = false;
        showTranscript = false;   // the full reset: no reframe (C24 lifetime)
        reframing = prevLegLive = false;
        reframeWhy = "";
        cache.Clear();
        FrontRoomsInspectLook.Abort();
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Abort();
        targets.Clear();
        map = null;
        hunter = null;
        for (var i = 0; i < hintCounts.Length; i++) hintCounts[i] = 0;
        FrontRoomsInspectReadCue.Reset();
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
        FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        map = world;
        hunter = relay;
        FrontRoomsInspectReadCue.Reset();   // RG4: a new run asks the read again (or not: the map's progress says)
        EnsureRunner();
        // desktop: one zero-CoC Bokeh frame (design section 3.7), unless the title's warm pass already drew it for this key
        // (title-time loading: its twin or a hidden camera of its own while the title ran, or the tools' tour under the
        // curtain): a retry, -titleLoadingOff, TwinForTools 0 or a pipeline key changed since then still get it here. The warm
        // pass also made the runner and the look's volumes ahead (PrepareLookStep), so this frame makes none of them then.
        if (!FrontRoomsInspectLook.PrewarmedFor(FrontRoomsQuality.PipelineKey))
            FrontRoomsInspectLook.Prewarm(runner != null ? runner.transform : null);
    }

    /// <summary>
    /// Title-time loading L1 (FrontRoomsWarmPass): the DOF prewarm frame (desktop only; nothing on handhelds and WebGL),
    /// drawn by the warm pass under the title's curtain instead of in the frame of Space. The runner's next LateUpdate after
    /// this frame ends it, as at MapRunStarted.
    /// </summary>
    public static void PrewarmLook()
    {
        EnsureRunner();
        FrontRoomsInspectLook.Prewarm(runner != null ? runner.transform : null);
    }

    /// <summary>
    /// Title-time loading (FrontRoomsWarmPass, while the title runs): the close-up's look made ahead, one piece a call (the
    /// runner, then FrontRoomsInspectLook's profiles and volumes, as Ensure makes and registers them), so the frame of Space
    /// makes none of it. True while pieces remain. Every volume is made at weight 0 and the runner's LateUpdate finds nothing
    /// open, so nothing on screen changes. These are the close-up's own objects, kept for the run as MapRunStarted made them.
    /// </summary>
    public static bool PrepareLookStep()
    {
        if (!Application.isPlaying) return false;
        if (runner == null)
        {
            EnsureRunner();
            return true;
        }
        return FrontRoomsInspectLook.PrepareStep(runner.transform);
    }

    static void OnMapRunEnded()
    {
        map = null;
        hunter = null;
        FrontRoomsInspectReadCue.Reset();
    }

    // ---------------------------------------------------------------- hints (§5.1)
    static void QueueHints()
    {
        hintQueueLength = hintQueueIndex = 0;
        hintClock = 0f;
        hintText = "";
        hintAlpha = 0f;
        hintExitA0 = 0f;
        hintReturn = 1f;
        hintOpening = !FrontRoomsSettings.ReduceFlashing;
        hintPressFrame = true;
        hintReduced = FrontRoomsHandheld.ReduceMotion;
        if (hintCounts[0] < FrontRoomsInspectCatalog.HintShowings) hintQueue[hintQueueLength++] = 0;
        if (ZoomInputWired && (zoomStep.offered || (FrontRoomsHandheld.Active && kind == InspectKind.Flat)) && kind != InspectKind.Object && kind != InspectKind.Peek && !FrontRoomsInspectTerminal.Owns && hintCounts[1] < FrontRoomsInspectCatalog.HintShowings) hintQueue[hintQueueLength++] = 1;
        if (kind == InspectKind.Object && !def.noTurn && hintCounts[2] < FrontRoomsInspectCatalog.HintShowings) hintQueue[hintQueueLength++] = 2;   // no TURN where look does not turn (D11)
        if (hintQueueLength > 0) hintCounts[hintQueue[0]]++;
    }

    static string HintString(int id)
    {
        var touch = FrontRoomsHandheld.Active;
        switch (id)
        {
            case 0: return touch ? "" : FrontRoomsInspectCatalog.HintBack;   // touch: the BACK glyph on the button
            case 1: return Hint(touch ? FrontRoomsInspectCatalog.HintCloserTouch : FrontRoomsInspectCatalog.HintCloser);
            default: return Hint(touch ? FrontRoomsInspectCatalog.HintTurnTouch : FrontRoomsInspectCatalog.HintTurn);
        }
    }

    // A hint's control word is its own ("SCROLL", "DRAG"), so the whole line is a table row: DisplayPrompt translates only what
    // follows the dot, and leaves the rest of a translated line as it is. A pad's line stays English: DisplayPrompt finds it by the
    // catalog's constant and writes the pad's own words. This runs on every frame of a hint: the lookup allocates nothing.
    static string Hint(string line) =>
        FrontRoomsHandheld.Active && FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Gamepad ? line : FrontRoomsLanguage.T(line);

    static void TickHint(float dt)
    {
        // The full view (HintWaits): the line is off and its clock holds. Then it goes on where it was, on its own fade-in.
        if (HintWaits) { hintReturn = 0f; return; }
        if (hintQueueIndex >= hintQueueLength) { hintText = ""; hintAlpha = 0f; return; }
        var fade = FrontRoomsSettings.ReduceFlashing ? FrontRoomsInspectCatalog.HintFadeCalm : FrontRoomsInspectCatalog.HintFadeIn;
        var length = fade + FrontRoomsInspectCatalog.HintHold + fade;
        // The switch clock (SPEC 7.1): the press frame is t = 1/60 s at most, so a long first frame never skips the label's rise.
        hintClock += hintPressFrame ? Mathf.Min(dt, 1f / 60f) : dt;
        hintPressFrame = false;
        hintText = HintString(hintQueue[hintQueueIndex]);
        hintAlpha = hintClock < fade ? (hintOpening ? LabelIn(hintClock) : hintClock / fade) : hintClock < fade + FrontRoomsInspectCatalog.HintHold ? 1f : Mathf.Clamp01((length - hintClock) / fade);
        hintReturn = Mathf.Min(1f, hintReturn + dt / fade);
        hintAlpha = Mathf.Min(hintAlpha, hintReturn);
        if (hintClock >= length)
        {
            hintClock = 0f;
            hintQueueIndex++;
            hintOpening = false;
            if (hintQueueIndex < hintQueueLength) hintCounts[hintQueue[hintQueueIndex]]++;
        }
    }

    /// <summary>The open's label as an alpha at t seconds on the switch clock (<see cref="LabelInAt"/>): seen^2.2.</summary>
    static float LabelIn(float t)
    {
        var k = hintReduced ? (t - LabelInAtReduced) / LabelInSReduced : (t - LabelInAt) / LabelInS;
        var u = 1f - Mathf.Clamp01(k);
        return Mathf.Pow(1f - u * u * u, 2.2f);
    }

    // ---------------------------------------------------------------- runner
    static void EnsureRunner()
    {
        if (runner != null || !Application.isPlaying) return;
        // Like FrontRoomsZoneReflectionDriver: hidden, kept across R restarts (it holds no state of its own).
        var go = new GameObject("FrontRoomsInspect runner") { hideFlags = HideFlags.HideAndDontSave };
        UnityEngine.Object.DontDestroyOnLoad(go);
        runner = go.AddComponent<Runner>();
    }

    static void LateTick()
    {
        var dt = Dt;
        var weight = 0f;
        FrontRoomsInspectFullView.Tick(dt);
        if (closing) hintExitT += dt;
        if (active)
        {
            if (shot == null || shot.Ended)
            {
                // A43: the shot went without Close (the rig's CancelForRelay at Camera motion Off ends it within a tick): the
                // look lets go and Closed is heard as on any return, and the game is asked to end its close-up (WantsEnd).
                if (!closing)
                {
                    closing = true;
                    endRequested = true;
                    FrontRoomsInspectLook.Release();
                    Closed?.Invoke(current);
                }
                Finish();
            }
            else
            {
                weight = shot.EasedWeight;
                if (!closing) TickHint(dt);
                PlaceDisplay();
                // A43: while the world runs the lamps move (W1 dips, flicker): the eye adapts to the light as it is now.
                if (WorldRuns) lightW = FrontRoomsInspectLook.CellLightAt(map, lightProbe);
                if (kind == InspectKind.Peek) TickPeekLook(weight);
            }
        }
        FrontRoomsInspectLook.Tick(dt, weight, lightW, active ? ObjectDistance : 1f);
        FrontRoomsInspectReadCue.OnLateTick(dt);   // RG4: the read cue (it reads the map's ReceptionReadProgress01 / ReceptionReadCounting)
    }

    // Door vision (30_design 4.3, 4.5): the near plane drops to 0.02 m while the camera is within 0.25 m of the glass (no
    // turn can push a near-plane corner into the bead), the lite's reflection and wire follow the shot's weight. The peek
    // ends at once when its target goes (交互设计 2026-10-30): the leaf moves, the door is struck, the lite goes DARK.
    static void TickPeekLook(float weight)
    {
        if (peekLite != null)
        {
            peekLite.SetPeek(weight);
            if (!closing && !peekLite.PeekAvailable()) RequestEnd();
        }
        if (rigCamera == null || peekBaseNear <= 0f) return;
        var n = face.rotation * Vector3.forward;
        var d = Mathf.Abs(Vector3.Dot(rigCamera.transform.position - face.position, n));
        var near = d < PeekNearBand ? PeekNear : peekBaseNear;
        if (rigCamera.nearClipPlane != near) rigCamera.nearClipPlane = near;
        PeekNearNow = near;
    }

    static void PlaceDisplay()
    {
        if (display == null || shotRig == null) return;
        var eye = shotRig.BaseEye;
        var dist = ObjectDistance;
        var centre = eye.position + eye.rotation * Vector3.forward * dist;
        var turnRotation = Quaternion.AngleAxis(turn.x, eye.rotation * Vector3.up) * Quaternion.AngleAxis(turn.y, eye.rotation * Vector3.right);
        var presentRotation = turnRotation * (eye.rotation * presentRotationLocal);
        var presentPosition = centre - presentRotation * centreOffsetLocal;
        var w = shot.EasedWeight;
        var r = shot.RotationWeight;
        display.SetPositionAndRotation(ObjectPath(displayStart.position, displayLift, presentPosition, w), Quaternion.Slerp(displayStart.rotation, presentRotation, r));
    }

    /// <summary>
    /// The object kind's travel: a quadratic Bézier from its mount, lifted off along the face normal (lift = normal × metres),
    /// to the presentation point, so it leaves the wall before it turns toward the eye (never grazing the wall it hangs on).
    /// </summary>
    public static Vector3 ObjectPath(Vector3 start, Vector3 lift, Vector3 end, float w)
    {
        w = Mathf.Clamp01(w);
        var u = 1f - w;
        return u * u * start + 2f * u * w * (start + lift) + w * w * end;
    }

    [AddComponentMenu("")]
    sealed class Runner : MonoBehaviour
    {
        void LateUpdate() => LateTick();

        void OnDestroy()
        {
            if (runner == this) runner = null;
        }
    }
}
