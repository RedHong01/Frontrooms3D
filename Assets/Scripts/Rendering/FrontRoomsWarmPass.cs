using System.Collections;
using System.Collections.Generic;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.Scripting;

// The warm pass (title-time loading: tech_art's plan Frontrooms3D/Documentation/research/tech_art/40_title_loading.md
// sections 1-5; Red 2026-12-04 23:55:39 in the tech_art chat, all as recommended; the hidden twin: tech_art's probe b,
// 2026-12-05, built to the design's section "Twin", FrontRoomsVisualWork/structures_assets/title_warm/design.md). ASCII only.
//
// The start door's hitch was Metal building pipeline states at first use (5,452 ms at the swing frame, 4,690 ms at the first
// soft-shadowed lamp after Space). The keyword pin (FrontRoomsKeywordPin, from the first title frame) removed those
// multi-second stalls; what a pass still removes is first-draw work per material, mesh and shader pass round the door
// (tech_art's probe, 12-05: the door 105 ms without a pass, 28 ms with one; the Space frame 343 against 163 ms).
//
// Default cold start (the level design line's FrontRooms3DGame.Prebuild.cs; Red 2026-12-05 10:29-10:30: the curtain lifts as
// soon as the title's first room is drawn, nothing sounds under any curtain): the curtain lifts once the title's first room
// is drawn; the slot 384 m east is planned behind the visible title and built at 3 ms a frame (PrebuildSteps); then the game
// calls WarmPass(map, cam) with the title on screen and the prompt waiting. Run hands it to the TWIN
// (FrontRoomsWarmPass.Twin.cs), a hidden camera of our own that draws the slot into a small target in slices: several warm
// renders a frame within the measured budget, at most coldCap new pipeline keys a frame (the budget from the title's own
// frame time: Register subscribes Twin.cs's endContextRendering handler; twin_rev_design.md R1-R10); the game camera is never
// written. Its door part done, it sets TwinPromptReady (the level design line may show the prompt then; a proposal) and the
// rest runs on. Then TrimSteps keeps the door's window and Space attaches the slot as the
// run's map (AttachPrebuilt: StopWarmPass, TrimToWindow, WarmLamps off, Rebase). MapPrebuiltDiscarded is raised only when
// Space cannot take the slot, its build failed, or an Editor Space came part way. Until the level design line adds that call
// (after PrebuildSteps, before TrimSteps), a cold start calls nothing here.
// Tools: TitleLoadingForTools 2 keeps L1's order under the curtain and our camera TOUR with the game camera (Tour below;
// shader_prewarm collects the start route's states with it); the game then restores the camera pose, waits for quiet
// frames, trims the slot for Space and lifts the curtain. TitleLoadingForTools 1 builds the slot in one go and calls no pass.
// One MoveNext a frame; whatever is yielded is handed to Unity's scheduler, so only null is yielded. An early stop (an
// Editor Space, the players' 60 s cap, an exception, a discard) disposes the enumerator: every restore sits in a finally.
//
// The tour (Tour, TitleLoadingForTools 2 only): the game camera walks the player's path through the slot in the gameplay
// render state (its own FOV, near plane, culling mask, HDR, MSAA and target), with the start lamps lit (map.WarmLamps), the
// station TV's light, the wall rows, room tone and the air, and stops at the views of the reception until the shader trace
// stops growing. Its done test (tech_art's hook, FrontRoomsShaderPrewarm.BeginWatch / EndWatch): a pose is done when the
// watched variant and pipeline-state counts have not grown for 3 frames, after at least 4 frames, and nothing compiles in
// the Editor (FrontRoomsShaderPrewarm.AnythingCompiling, false in players). Only frames the game camera actually rendered
// count. With no trace (counts -1) a pose takes 8 rendered frames (logged once). Each pose has a cap (8 s, 120 s while the
// Editor compiles, 1200 frames); a camera that renders nothing for 120 frames in a row ends the tour (logged). The Editor's
// async compile bracket and pump hold around it are the game's (BeginTitleFirst / EndTitleFirst).
//
// Re-warm (the settings line's FrontRoomsQuality.PipelineKeyChanged): during a pass a key change sends it back to its start
// (at most 3 times). After it, the start level is warm only for the keys a pass finished (logged once per new key). The
// player's camera is never moved where it can be seen: a render-time-only local re-warm (the slot's poses while the slot is
// still on the title, else 6 views round the camera, posed inside its own screen render and restored at its end, so nothing
// that reads the camera in Update sees it) runs only while the owner of an opaque full-screen cover sets ScreenCovered.
//
// The close-up's DOF prewarm (FrontRoomsInspect; the level design line's Space-frame item 3): the twin makes the Inspect
// look's runner, profiles and volumes while it plans and draws the DOF prewarm frame in its settle, so the frame of Space makes
// none of it and draws no forced frame (FrontRoomsInspectLook.PrewarmedFor). A covered platform (no twin) and
// TitleLoadingForTools 1 (no pass; OnSlotPlanned at MapPrebuilt) make the look ahead and draw the frame with one render of a
// hidden camera of their own; the tour (TitleLoadingForTools 2) still draws it at B10 under the curtain. Twin.cs has the rest.
//
// Running is true while the tour (or a re-warm) moves the game camera: the desktop and touch settings views keep their
// GRAPHICS pictures and take no frost while it reads true. TwinRunning is true while the twin runs; Running stays false then
// (the twin never touches the game camera), so those pictures stay live.
// Nothing here sounds (no door, key, lamp group the TV Beacon follows, or sound call), reads the Relay, or allocates per
// frame (lists, plans and report builders are made once per pass). WebGL keeps today's path (RULES 5: no slot, no pass).
// Switches: -warmPassOff on the command line (Editor and standalone) registers nothing, so the slot alone or the keyword
// pin alone can be measured; TwinForTools 0 keeps the curtain decision and the slot but draws no twin (Twin.cs).
public static partial class FrontRoomsWarmPass
{
    /// <summary>True while the warm pass's tour (TitleLoadingForTools 2) or a re-warm under a cover moves the game camera. The
    /// settings views hold their camera pictures while it reads true. Never set by the twin (TwinRunning).</summary>
    [Preserve]
    public static bool Running { get; private set; }

    /// <summary>
    /// Set true by the owner of an opaque full-screen cover (the settings sheet's frost or opaque veil) while it covers the
    /// screen, false when it lifts. Only the re-warm after a pipeline key change uses it; until an owner sets it, no re-warm
    /// tour ever runs.
    /// </summary>
    public static bool ScreenCovered { get; set; }

    /// <summary>The last pass's one-line report (tools and the probe).</summary>
    public static string LastReport { get; private set; } = "";

    public const string OffArgument = "-warmPassOff";
    public const string SpotName = "FrontRooms warm pass spot";

    const int MinFrames = 4, StableFrames = 3, FramesNoTrace = 8, PoseCapFrames = 1200, NoRenderFrames = 120;
    const float PoseCapSeconds = 8f, CompileCapSeconds = 120f;
    const int MaxRestarts = 3, LampFrames = 2, TvWaitFrames = 120, GlassWaitFrames = 150;
    const float StepMetres = 1f, FarBack = 18f, SpotRange = 8f, SpotAngle = 160f, TourSettleSeconds = 1f;
    const float WalkPitch = -3f, DoorPitch = -5f, UpDownPitch = 50f;
    const int OfficeScanCells = MapGrid.ChunkCells * 2;

    // What a pose does besides drawing: WarmLamps on, wait for the station TV's light, wait for the Glass RT gate, draw the
    // Inspect DOF frame; and the poses resolved only when reached (the TV, the EXIT if built, an Office cell).
    const int FLampsOn = 1, FWaitTv = 2, FGlass = 4, FDof = 8, FTvPose = 16, FIfExit = 32, FOffice = 64;
    const int FResolved = FTvPose | FIfExit | FOffice;

    struct Pose
    {
        public Vector3 eye;
        public Quaternion rot;
        public float far;
        public bool dwell;
        public int flags;
        public string name;
        public bool skip;
    }

    // One pose's frames: counted (rendered) frames, frames with no growth of the watched counts, and the caps.
    sealed class Hold
    {
        public int mark, counted, stable, frames, v, s;
        public float from;

        public void Begin(int renders)
        {
            mark = renders;
            counted = 0;
            stable = 0;
            frames = 0;
            from = Time.realtimeSinceStartup;
            v = FrontRoomsShaderPrewarm.WatchedVariantCount;
            s = FrontRoomsShaderPrewarm.WatchedStateCount;
        }

        // One frame: true when the camera rendered since the last call (a counted frame).
        public bool Tick(int renders)
        {
            frames++;
            if (renders == mark) return false;
            mark = renders;
            counted++;
            var nv = FrontRoomsShaderPrewarm.WatchedVariantCount;
            var ns = FrontRoomsShaderPrewarm.WatchedStateCount;
            stable = nv > v || ns > s ? 0 : stable + 1;
            v = nv;
            s = ns;
            return true;
        }

        public bool Traced => v >= 0 && s >= 0;

        public bool Done
        {
            get
            {
                if (FrontRoomsShaderPrewarm.AnythingCompiling) return false;
                return Traced ? counted >= MinFrames && stable >= StableFrames : counted >= FramesNoTrace;
            }
        }

        public bool Capped
        {
            get
            {
                var cap = FrontRoomsShaderPrewarm.AnythingCompiling ? CompileCapSeconds : PoseCapSeconds;
                return Time.realtimeSinceStartup - from > cap || frames >= PoseCapFrames;
            }
        }
    }

    static Camera passCam;
    static int renders;
    static bool hooked, passRan, startupRunning, restartRequested, noTraceLogged, glassDone;
    static int officeState;
    static GridCoord officeCell;
    static float passFloorY, keyChangedAt = -10f;
    static readonly List<int> warmedKeys = new List<int>(8);
    static readonly List<int> loggedKeys = new List<int>(8);
    static readonly Pose[] walkStops = new Pose[4];

    // The re-warm under a cover (section 9 of the build notes).
    static bool tourPending, tourActive, tourPosed, tourSetAsync;
    static Camera tourCam;
    static FrontRoomsMapWorld tourSlot;
    static int tourView, tourRenders;
    static float tourFrom;
    static readonly List<Pose> tourPoses = new List<Pose>(96);
    static readonly Hold tourHold = new Hold();
    static Vector3 posedPos;
    static Quaternion posedRot = Quaternion.identity;
    static float posedFar;

    // ---------------------------------------------------------------- registration

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Unhook();
        Running = false;
        ScreenCovered = false;
        LastReport = "";
        passCam = null;
        renders = 0;
        passRan = false;
        startupRunning = false;
        restartRequested = false;
        noTraceLogged = false;
        keyChangedAt = -10f;
        warmedKeys.Clear();
        loggedKeys.Clear();
        tourPending = false;
        tourActive = false;
        tourPosed = false;
        tourSetAsync = false;
        tourCam = null;
        tourSlot = null;
        tourPoses.Clear();
        TwinResetStatics();
    }

    // Before the game's Awake (it decides from FrontRooms3DGame.WarmPass whether the title loads behind the logo).
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Register()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
#if UNITY_EDITOR || UNITY_STANDALONE
        if (System.Array.IndexOf(System.Environment.GetCommandLineArgs(), OffArgument) >= 0)
        {
            Debug.Log("[FrontRooms] WARM - " + OffArgument + ": no warm pass registered (the title starts as without it)");
            return;
        }
#endif
        FrontRooms3DGame.WarmPass = Run;
        // The map line's prompt hook (12-05 15:38:20, Prebuild.cs 18099624): the build, and so the prompt, waits only for the
        // twin's door part (TwinPromptReady: true once the start route is warm, and at once when the twin is skipped, stopped or
        // ends); the rest steps on behind the prompt until Space. One delegate made here, none per frame.
        FrontRooms3DGame.WarmPassPromptReady = PromptReady;
        if (hooked) return;
        FrontRoomsQuality.PipelineKeyChanged += OnKeyChanged;
        FrontRooms3DGame.MapPrebuilt += OnSlotPlanned;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        RenderPipelineManager.endCameraRendering += OnEndCamera;
        // The twin's budget: when the frame's title rendering ended (Twin.cs, OnEndContext; it stores a double).
        RenderPipelineManager.endContextRendering += OnEndContext;
        hooked = true;
#endif
    }

    static bool PromptReady() => TwinPromptReady;

    static void Unhook()
    {
        if (!hooked) return;
        FrontRoomsQuality.PipelineKeyChanged -= OnKeyChanged;
        FrontRooms3DGame.MapPrebuilt -= OnSlotPlanned;
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.endCameraRendering -= OnEndCamera;
        RenderPipelineManager.endContextRendering -= OnEndContext;
        hooked = false;
    }

    // ---------------------------------------------------------------- the dispatcher

    // FrontRooms3DGame.WarmPass. The mode is read at the call: the tools' L1 order (TitleLoadingForTools 2) keeps the camera
    // tour under the curtain (shader_prewarm collects the start route's states with it); every other caller gets the hidden
    // twin (FrontRoomsWarmPass.Twin.cs), which never writes the game camera.
    static IEnumerator Run(FrontRoomsMapWorld slot, Camera cam)
    {
        return FrontRooms3DGame.TitleLoadingForTools == 2 ? Tour(slot, cam) : Twin(slot, cam);
    }

    // ---------------------------------------------------------------- the camera tour (TitleLoadingForTools 2)

    static IEnumerator Tour(FrontRoomsMapWorld slot, Camera cam)
    {
        if (slot == null || cam == null) yield break;
        ClearDeadRowsCamera();   // the tour lights the slot through the global WarmLamps; a dead WallRowsCamera would block it
        var clock = Time.realtimeSinceStartup;
        var camT = cam.transform;
        var startPos = camT.position;
        var startRot = camT.rotation;
        var startFar = cam.farClipPlane;
        var poses = new List<Pose>(160);
        var hold = new Hold();
        var capped = new StringBuilder(96);
        Light spot = null;
        var stop = "stopped";
        var restarts = 0;
        var posesDone = 0;
        var frames = 0;
        var glassFrames = 0;
        var cappedPoses = 0;
        var silent = 0;
        var v0 = -1;
        var s0 = -1;
        var traced = false;
        var budgetLogged = false;
        var keyMoved = false;
        Running = true;
        passRan = true;
        startupRunning = true;
        restartRequested = false;
        noTraceLogged = false;
        glassDone = false;
        officeState = 0;
        passCam = cam;
        try
        {
            FrontRoomsShaderPrewarm.BeginWatch();
            v0 = FrontRoomsShaderPrewarm.WatchedVariantCount;
            s0 = FrontRoomsShaderPrewarm.WatchedStateCount;
            traced = v0 >= 0 && s0 >= 0;
            spot = MakeSpot(cam);
            BuildPoses(slot, startPos, startRot, startFar, true, poses);
            var i = 0;
            while (true)
            {
                if (restartRequested)
                {
                    restartRequested = false;
                    if (restarts < MaxRestarts)
                    {
                        restarts++;
                        slot.WarmLamps = false;
                        glassDone = false;
                        i = 0;
                        Debug.Log("[FrontRooms] WARM - pipeline key changed during the startup pass: again from the title room (" + restarts + " of " + MaxRestarts + ")");
                    }
                    else if (!budgetLogged)
                    {
                        budgetLogged = true;
                        keyMoved = true;
                        Debug.Log("[FrontRooms] WARM - pipeline key changed again: " + MaxRestarts + " restarts used, the pass finishes as it is");
                    }
                }
                if (i >= poses.Count) break;
                var p = Resolve(slot, poses[i]);
                if (p.skip) { i++; continue; }
                cam.farClipPlane = p.far;
                camT.SetPositionAndRotation(p.eye, p.rot);
                // WarmLamps after the camera is in the slot: the slot's toroidal wall rows must not run while it draws the title.
                if ((p.flags & FLampsOn) != 0) slot.WarmLamps = true;
                var lampWait = (p.flags & FLampsOn) != 0 ? LampFrames : 0;
                var tvWait = (p.flags & FWaitTv) != 0 && FrontRooms3DGame.Slot.hasStation && !TvReady(slot) ? TvWaitFrames : 0;
                var glassWait = 0;
                var dof = (p.flags & FDof) != 0;
                if (dof) FrontRoomsInspect.PrewarmLook();
                hold.Begin(renders);
                var restart = false;
                while (true)
                {
                    yield return null;
                    frames++;
                    var rendered = hold.Tick(renders);
                    silent = rendered ? 0 : silent + 1;
                    if (silent > NoRenderFrames) break;
                    if (restartRequested && restarts < MaxRestarts) { restart = true; break; }
                    // The Inspect DOF frame (desktop; zero CoC, so it looks the same) is kept on for every frame of its pose: the
                    // Inspect runner ends it the frame after the last call, and an Editor compiling the Bokeh shaders
                    // asynchronously still draws it once they are ready.
                    if (dof) FrontRoomsInspect.PrewarmLook();
                    if (!p.dwell)
                    {
                        if (hold.counted >= 1 || hold.Capped) break;
                        continue;
                    }
                    if (lampWait > 0)
                    {
                        if (rendered && --lampWait == 0) hold.Begin(renders);
                        continue;
                    }
                    if (tvWait > 0)
                    {
                        if (TvReady(slot)) { tvWait = 0; hold.Begin(renders); }
                        else if (rendered && --tvWait == 0)
                        {
                            Debug.Log("[FrontRooms] WARM - the slot's station TV light did not come in " + TvWaitFrames + " frames: the pass goes on without it");
                            hold.Begin(renders);
                        }
                        continue;
                    }
                    if (glassWait > 0)
                    {
                        if (!GlassBusy()) { glassWait = 0; hold.Begin(renders); }
                        else if (rendered)
                        {
                            glassFrames++;
                            if (--glassWait == 0) hold.Begin(renders);
                        }
                        continue;
                    }
                    if (hold.Capped)
                    {
                        cappedPoses++;
                        if (capped.Length < 240) capped.Append(capped.Length > 0 ? ", " : "").Append(p.name);
                        Debug.Log("[FrontRooms] WARM - pose " + p.name + " capped after " + hold.frames + " frames (" + hold.counted + " drawn)");
                        break;
                    }
                    if (!hold.Done) continue;
                    if (!hold.Traced && !noTraceLogged)
                    {
                        noTraceLogged = true;
                        Debug.Log("[FrontRooms] WARM - no shader trace: frame counts only (" + FramesNoTrace + " drawn frames a pose)");
                    }
                    if ((p.flags & FGlass) != 0 && !glassDone)
                    {
                        // Once a pass (Macs that trace the slot): the Glass RT gate holds the glass's RT variant until the near
                        // backlog is registered and fades it in over 12 frames; wait for it, then the done test again here.
                        glassDone = true;
                        if (GlassTraces(slot) && GlassBusy()) { glassWait = GlassWaitFrames; continue; }
                    }
                    break;
                }
                if (silent > NoRenderFrames)
                {
                    stop = "ended: the game camera drew nothing for " + NoRenderFrames + " frames";
                    Debug.Log("[FrontRooms] WARM - the game camera drew nothing for " + NoRenderFrames + " frames (an Editor with the Game view hidden?): the pass ends");
                    break;
                }
                if (restart) continue;
                posesDone++;
                i++;
            }
            if (silent <= NoRenderFrames)
            {
                stop = "done";
                var key = FrontRoomsQuality.PipelineKey;
                if (!restartRequested && !keyMoved && !warmedKeys.Contains(key)) warmedKeys.Add(key);
                if (warmedKeys.Contains(key)) tourPending = false;
            }
        }
        finally
        {
            var dv = FrontRoomsShaderPrewarm.WatchedVariantCount;
            var ds = FrontRoomsShaderPrewarm.WatchedStateCount;
            if (slot != null) slot.WarmLamps = false;
            if (spot != null) Object.Destroy(spot.gameObject);
            if (cam != null)
            {
                cam.farClipPlane = startFar;
                cam.transform.SetPositionAndRotation(startPos, startRot);
            }
            FrontRoomsShaderPrewarm.EndWatch();
            passCam = null;
            startupRunning = false;
            Running = tourActive;
            var report = new StringBuilder(256);
            report.Append("[FrontRooms] WARM - startup pass ").Append(stop).Append(" in ")
                .Append(((Time.realtimeSinceStartup - clock) * 1000f).ToString("0")).Append(" ms: ")
                .Append(posesDone).Append(" poses, ").Append(frames).Append(" frames, ");
            if (traced && dv >= 0 && ds >= 0)
                report.Append("variants +").Append(dv - v0).Append(", states +").Append(ds - s0).Append(" (trace)");
            else report.Append("variants and states not traced (frames only)");
            report.Append(", restarts ").Append(restarts).Append(", glass gate ").Append(glassFrames).Append(" frames, capped poses ")
                .Append(cappedPoses > 0 ? capped.ToString() : "none").Append(", pipeline key ").Append(FrontRoomsQuality.PipelineKey);
            LastReport = report.ToString();
            Debug.Log(LastReport);
        }
    }

    // The temporary pass spot (under the curtain only): black (adds exactly 0), soft shadow at URP's Low tier, a child of the
    // camera, so its slice draws every caster within 8 m at every pose (the ShadowCaster states the lamps near the stand-in
    // do not reach). Destroyed in the pass's finally, before the game lifts the curtain: after Space nothing of ours asks
    // for a shadow slice.
    static Light MakeSpot(Camera cam)
    {
        var go = new GameObject(SpotName);
        go.transform.SetParent(cam.transform, false);
        go.transform.localPosition = Vector3.zero;
        go.transform.localRotation = Quaternion.identity;
        var l = go.AddComponent<Light>();
        l.type = LightType.Spot;
        l.color = Color.black;
        l.intensity = 1f;
        l.range = SpotRange;
        l.spotAngle = SpotAngle;
        l.innerSpotAngle = SpotAngle * .75f;
        l.shadows = LightShadows.Soft;
        l.shadowStrength = 1f;
        l.renderMode = LightRenderMode.ForcePixel;
        // URP's per-light tier (Light.shadowResolution is Built-In only and logs an error).
        l.GetUniversalAdditionalLightData().additionalLightsShadowResolutionTier = UniversalAdditionalLightData.AdditionalLightsShadowResolutionTierLow;
        return l;
    }

    static bool TvReady(FrontRoomsMapWorld slot)
    {
        var dress = FrontRoomsStationDress.Attach(slot, 1);
        return dress == null || dress.TvLight != null;
    }

    static bool GlassTraces(FrontRoomsMapWorld slot)
    {
#if UNITY_EDITOR_OSX || UNITY_STANDALONE_OSX
        return FrontRoomsGlassRTSystem.Active && FrontRoomsGlassRTSystem.TracesMap(slot);
#else
        return false;
#endif
    }

    static bool GlassBusy()
    {
#if UNITY_EDITOR_OSX || UNITY_STANDALONE_OSX
        return FrontRoomsGlassRTSystem.Active && FrontRoomsGlassRTSystem.GateBusy;
#else
        return false;
#endif
    }

    // ---------------------------------------------------------------- poses (section 3.2 of the build notes)

    // Yaw 0 = north (+z, the way the start door opens), 90 = east; pitch positive looks up.
    static Quaternion Look(float yaw, float pitch) => Quaternion.Euler(-pitch, yaw, 0f);

    static Quaternion LookAt(Vector3 eye, Vector3 target)
    {
        var d = target - eye;
        return d.sqrMagnitude > 1e-6f ? Quaternion.LookRotation(d, Vector3.up) : Quaternion.identity;
    }

    static Pose At(Vector3 eye, Quaternion rot, float far, bool dwell, int flags, string name)
    {
        return new Pose { eye = eye, rot = rot, far = far, dwell = dwell, flags = flags, name = name };
    }

    /// <summary>
    /// The poses in the order the player meets things, so the players' cap cuts the least urgent end: the title room (S0,
    /// before WarmLamps), the walk in from the slot's copy of the title camera's spot through the start door, the station and
    /// E1 up the corridor to N (W1a, W1 with its stops B1-B3), the reception round and up and down (B4-B9), the counter's
    /// key with the DOF frame (B10), the placard (B11), the TV (B12), E2 (B13-B14), the EXIT if built (B15-B16), the walk
    /// back (W2) and an Office cell if the built window holds one (B17). Computed from the slot's layout, never from numbers.
    /// </summary>
    static void BuildPoses(FrontRoomsMapWorld slot, Vector3 titlePos, Quaternion titleRot, float titleFar, bool withTitle, List<Pose> into)
    {
        into.Clear();
        if (withTitle)
        {
            into.Add(At(titlePos, titleRot, titleFar, true, 0, "S0 title room"));
            into.Add(At(titlePos, titleRot * Quaternion.Euler(0f, 180f, 0f), titleFar, true, 0, "S0 title room behind"));
        }
        var s = FrontRooms3DGame.Slot;
        if (!s.Valid || s.map != slot) return;
        var far = slot.SightDistance;
        var up = new Vector3(0f, ModuleUnits.PlayerEye, 0f);
        var door = s.doorPoint;
        var fwd = s.doorForward;
        passFloorY = door.y;
        var start = door + up - fwd * FarBack;
        var walk = Look(0f, WalkPitch);
        into.Add(At(start, walk, far, true, FLampsOn, "W1a far"));
        var b1 = door + up + fwd * .5f;
        if (!s.hasStation)
        {
            walkStops[0] = At(b1, Look(0f, DoorPitch), far, true, FWaitTv | FGlass, "B1 door view");
            Walk(into, start, door + up + fwd * 24f, walk, far, "W1 walk", 1, true);
            var view = door + up + fwd * 6f;
            for (var k = 0; k < 4; k++) into.Add(At(view, Look(90f * k, 0f), far, true, k == 0 ? FDof : 0, "B4 view round"));
        }
        else
        {
            var l = s.layout;
            var n = s.Cell(l.front) + up;
            walkStops[0] = At(b1, Look(0f, DoorPitch), far, true, FWaitTv | FGlass, "B1 door view");
            walkStops[1] = At(s.Cell(l.e1In) + up, Look(0f, 0f), far, true, 0, "B2 E1");
            walkStops[2] = At(n, Look(0f, 0f), far, true, 0, "B3 N");
            Walk(into, start, n, walk, far, "W1 walk", 3, false);
            var c = (s.Cell(new GridCoord(l.station.x, l.station.y)) + s.Cell(new GridCoord(l.station.x + l.station.w - 1, l.station.y + l.station.h - 1))) * .5f + up;
            var key = slot.DoorKeySpot(out var keyAt, out _, out _);
            into.Add(At(c, Look(0f, 0f), far, true, key ? 0 : FDof, "B4 reception north"));
            into.Add(At(c, Look(90f, 0f), far, true, 0, "B5 reception east"));
            into.Add(At(c, Look(180f, 0f), far, true, 0, "B6 reception south"));
            into.Add(At(c, Look(270f, 0f), far, true, 0, "B7 reception west"));
            into.Add(At(c, Look(90f, UpDownPitch), far, true, 0, "B8 reception up"));
            into.Add(At(c, Look(270f, -UpDownPitch), far, true, 0, "B9 reception down"));
            if (key)
            {
                var toC = c - keyAt;
                toC.y = 0f;
                if (toC.sqrMagnitude < 1e-4f) toC = -fwd;
                var eye = keyAt + toC.normalized;
                eye.y = passFloorY + ModuleUnits.PlayerEye;
                into.Add(At(eye, LookAt(eye, keyAt), far, true, FDof, "B10 counter key"));
            }
            if (slot.StationAnchor(ModuleMarkerKind.Placard, out var plate, out var plateRot, out _))
            {
                var out1 = plateRot * Vector3.forward;
                out1.y = 0f;
                if (out1.sqrMagnitude > 1e-4f)
                {
                    var eye = plate + out1.normalized * 1.5f;
                    eye.y = passFloorY + ModuleUnits.PlayerEye;
                    into.Add(At(eye, LookAt(eye, plate), far, true, 0, "B11 placard"));
                }
            }
            into.Add(At(c, Quaternion.identity, far, true, FTvPose, "B12 TV"));
            into.Add(At(s.Cell(l.e2In) + up, Look(270f, 0f), far, true, 0, "B13 E2 inside"));
            into.Add(At(s.Cell(l.e2Out) + up, Look(270f, 0f), far, true, 0, "B14 E2 outside"));
            into.Add(At(s.Cell(l.e2Out) + up, Look(90f, 0f), far, true, 0, "B14 E2 back"));
            into.Add(At(s.Cell(l.exit) + up, Look(0f, 0f), far, true, FIfExit, "B15 X"));
            into.Add(At(s.Cell(l.exit) + up, Look(180f, 0f), far, true, FIfExit, "B16 X back"));
            Walk(into, n, s.Cell(l.e1Out) + up, Look(180f, WalkPitch), far, "W2 walk back", 0, true);
        }
        for (var k = 0; k < 4; k++) into.Add(At(Vector3.zero, Look(90f * k, 0f), far, true, FOffice, "B17 Office"));
    }

    // Steps of StepMetres from 'from' (exclusive) toward 'to', one drawn frame each (not poses: no done test), with the
    // dwell stops walkStops[0..stopCount) inserted where the walk passes them; the end itself is a step when endStep.
    static void Walk(List<Pose> into, Vector3 from, Vector3 to, Quaternion rot, float far, string name, int stopCount, bool endStep)
    {
        var dir = to - from;
        var len = dir.magnitude;
        var next = 0;
        if (len > 1e-3f)
        {
            dir /= len;
            for (var d = StepMetres; d < len - 1e-3f; d += StepMetres)
            {
                while (next < stopCount && Vector3.Dot(walkStops[next].eye - from, dir) <= d + 1e-3f) into.Add(walkStops[next++]);
                into.Add(At(from + dir * d, rot, far, false, 0, name));
            }
        }
        while (next < stopCount) into.Add(walkStops[next++]);
        if (endStep && len > 1e-3f) into.Add(At(to, rot, far, false, 0, name));
    }

    // The poses that can only be placed when reached: the TV (its dress sets it up once the station's props stand), the
    // EXIT's cells (only if built), an Office cell in the built window (scanned once a pass). Skipped when there is none.
    static Pose Resolve(FrontRoomsMapWorld slot, Pose p)
    {
        if ((p.flags & FResolved) == 0) return p;
        var s = FrontRooms3DGame.Slot;
        if ((p.flags & FTvPose) != 0)
        {
            var dress = s.hasStation ? FrontRoomsStationDress.Attach(slot, 1) : null;
            var tv = dress != null ? dress.Tv : null;
            if (tv == null) { p.skip = true; return p; }
            var picture = tv.transform.TransformPoint(FrontRoomsStationDress.PictureCentre);
            var normal = tv.transform.forward;
            normal.y = 0f;
            if (normal.sqrMagnitude < 1e-4f) { p.skip = true; return p; }
            var eye = picture + normal.normalized * 2f;
            eye.y = passFloorY + ModuleUnits.PlayerEye;
            p.eye = eye;
            p.rot = LookAt(eye, picture);
        }
        if ((p.flags & FIfExit) != 0 && (!s.hasStation || !slot.IsBuilt(s.layout.exit))) p.skip = true;
        if ((p.flags & FOffice) != 0)
        {
            if (officeState == 0) officeState = FindOffice(slot, out officeCell) ? 1 : 2;
            if (officeState != 1) { p.skip = true; return p; }
            p.eye = slot.CellCenter(officeCell) + new Vector3(0f, ModuleUnits.PlayerEye, 0f);
        }
        return p;
    }

    // The built cell nearest the start door whose zone is Office, within two chunks of it (no allocation).
    static bool FindOffice(FrontRoomsMapWorld slot, out GridCoord found)
    {
        found = default;
        var s = FrontRooms3DGame.Slot;
        if (!s.Valid || s.map != slot) return false;
        var door = slot.CellOf(s.doorPoint + s.doorForward * (MapGrid.CellSize * .5f));
        var best = int.MaxValue;
        for (var dy = -OfficeScanCells; dy <= OfficeScanCells; dy++)
        for (var dx = -OfficeScanCells; dx <= OfficeScanCells; dx++)
        {
            var d2 = dx * dx + dy * dy;
            if (d2 >= best) continue;
            var cell = new GridCoord(door.x + dx, door.y + dy);
            if (!slot.IsBuilt(cell) || slot.ZoneOf(cell).theme != ZoneTheme.Office) continue;
            best = d2;
            found = cell;
        }
        return best != int.MaxValue;
    }

    // ---------------------------------------------------------------- re-warm (FrontRoomsQuality.PipelineKeyChanged)

    static void OnKeyChanged()
    {
        keyChangedAt = Time.realtimeSinceStartup;
        if (startupRunning)
        {
            restartRequested = true;
            return;
        }
        // The twin takes it at its next frame: the camera data and target again, then from its first unit (at most 3 times).
        if (TwinRunning)
        {
            twinRestart = true;
            return;
        }
        // Before the first pass (tour or twin) nothing is due: a pass draws with whatever key holds when it runs.
        if (!passRan) return;
        var key = FrontRoomsQuality.PipelineKey;
        if (warmedKeys.Contains(key))
        {
            tourPending = false;
            if (tourActive) EndTour("the key is one the start level is warm for");
            return;
        }
        if (!loggedKeys.Contains(key))
        {
            if (loggedKeys.Count < 32) loggedKeys.Add(key);
            Debug.Log("[FrontRooms] WARM - pipeline key " + FrontRoomsQuality.DescribePipelineKey(key) + " after the warm pass: the start level is warm for "
                + DescribeKeys() + ", not for this key; a re-warm runs only under a cover (ScreenCovered)");
        }
        tourPending = true;
        if (tourActive) EndTour("the key changed again");
    }

    static string DescribeKeys()
    {
        if (warmedKeys.Count == 0) return "no key yet";
        var sb = new StringBuilder();
        for (var i = 0; i < warmedKeys.Count; i++)
        {
            if (i > 0) sb.Append(", ");
            sb.Append(FrontRoomsQuality.DescribePipelineKey(warmedKeys[i]));
        }
        return sb.ToString();
    }

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (camera == null) return;
        if (passCam != null && ReferenceEquals(camera, passCam)) renders++;
        if (!tourPending && !tourActive) return;
        // No cover re-warm while a pass runs (the tour, or the twin: it warms the key that holds now and restarts on a change).
        if (startupRunning || TwinRunning || !Application.isPlaying) return;
        if (camera.cameraType != CameraType.Game || camera.targetTexture != null) return;
        try
        {
            if (FrontRoomsKeywordPin.IsGameCamera(camera)) TourStep(camera);
        }
        catch (System.Exception e)
        {
            Debug.LogException(e);
            tourPending = false;   // no retry every frame: the next key change asks again
            EndTour("an exception (logged)");
        }
    }

    static void OnEndCamera(ScriptableRenderContext context, Camera camera)
    {
        if (tourPosed && ReferenceEquals(camera, tourCam)) Unpose();
    }

    // One screen render of the game camera while a re-warm is wanted: count the last view's frame, move on when its done
    // test holds, and pose the camera for this render only (restored at its endCameraRendering).
    static void TourStep(Camera camera)
    {
        if (tourPosed) Unpose();
        if (!ScreenCovered)
        {
            if (tourActive) EndTour("the cover lifted");
            return;
        }
        if (!tourActive)
        {
            if (warmedKeys.Contains(FrontRoomsQuality.PipelineKey)) { tourPending = false; return; }
            if (Time.realtimeSinceStartup - keyChangedAt < TourSettleSeconds) return;
            BeginTour(camera);
        }
        if (!ReferenceEquals(camera, tourCam))
        {
            EndTour("the camera changed");
            return;
        }
        tourRenders++;
        if (tourView < 0)
        {
            tourView = 0;
            tourHold.Begin(tourRenders);
        }
        else
        {
            tourHold.Tick(tourRenders);
            var p = tourPoses[tourView];
            if ((p.dwell ? tourHold.Done : tourHold.counted >= 1) || tourHold.Capped)
            {
                tourView++;
                tourHold.Begin(tourRenders);
            }
        }
        if (tourView >= tourPoses.Count)
        {
            EndTour(null);
            return;
        }
        PoseCamera(camera, tourPoses[tourView]);
    }

    static void BeginTour(Camera camera)
    {
        ClearDeadRowsCamera();   // a dead WallRowsCamera (a scene unload mid-twin) would make the slot light nothing here
        tourCam = camera;
        tourSlot = null;
        tourPoses.Clear();
        var s = FrontRooms3DGame.Slot;
        if (s.Valid && s.map != null && s.map.Prebuilding)
        {
            // A slot on the title (L2 keeps it): its poses, placed at render time, with its lamps lit.
            tourSlot = s.map;
            BuildPoses(tourSlot, Vector3.zero, Quaternion.identity, camera.farClipPlane, false, tourPoses);
            for (var i = tourPoses.Count - 1; i >= 0; i--)
                if ((tourPoses[i].flags & FResolved) != 0) tourPoses.RemoveAt(i);
            tourSlot.WarmLamps = true;
        }
        else
        {
            // Where the camera is: four yaws round its own and up and down, its position untouched (relative rotations).
            for (var k = 0; k < 4; k++) tourPoses.Add(At(Vector3.zero, Look(90f * k, 0f), 0f, true, 0, "view round"));
            tourPoses.Add(At(Vector3.zero, Look(0f, UpDownPitch), 0f, true, 0, "view up"));
            tourPoses.Add(At(Vector3.zero, Look(0f, -UpDownPitch), 0f, true, 0, "view down"));
        }
        FrontRoomsShaderPrewarm.BeginWatch();
#if UNITY_EDITOR
        if (FrontRoomsShaderPrewarm.EditorAsyncCamera == null)
        {
            FrontRoomsShaderPrewarm.EditorAsyncCamera = camera;
            tourSetAsync = true;
        }
#endif
        tourView = -1;
        tourRenders = 0;
        tourFrom = Time.realtimeSinceStartup;
        tourActive = true;
        Running = true;
        Debug.Log("[FrontRooms] WARM - re-warm under the cover for pipeline key " + FrontRoomsQuality.DescribePipelineKey(FrontRoomsQuality.PipelineKey)
            + ": " + tourPoses.Count + (tourSlot != null ? " slot poses" : " views where the camera stands") + ", posed inside the camera's own screen renders only");
    }

    // Pose the camera for this render (the slot's poses: position, rotation, far plane; local views: rotation round its own yaw).
    static void PoseCamera(Camera camera, Pose p)
    {
        var t = camera.transform;
        posedPos = t.position;
        posedRot = t.rotation;
        posedFar = camera.farClipPlane;
        if (tourSlot != null)
        {
            t.SetPositionAndRotation(p.eye, p.rot);
            camera.farClipPlane = p.far;
        }
        else t.rotation = Quaternion.Euler(0f, posedRot.eulerAngles.y, 0f) * p.rot;
        tourPosed = true;
    }

    static void Unpose()
    {
        tourPosed = false;
        if (tourCam == null) return;
        tourCam.transform.SetPositionAndRotation(posedPos, posedRot);
        tourCam.farClipPlane = posedFar;
    }

    // why null: every view done (the key counts as re-warmed here); otherwise the tour waits for the next cover.
    static void EndTour(string why)
    {
        if (tourPosed) Unpose();
        if (tourSlot != null)
        {
            tourSlot.WarmLamps = false;
            // EndTour runs inside the game camera's beginCameraRendering when the settings menu's cover lifts, but WallRowsStep writes the
            // switches only in LateUpdate: without this the uncovered frame draws the title with the slot's switches at 1 (the
            // map line's call, 12-05 15:38:20, WallRows.cs b31a9822; Lighting's review item 2).
            tourSlot.WallRowsOffNow();
        }
        if (tourActive) FrontRoomsShaderPrewarm.EndWatch();
#if UNITY_EDITOR
        if (tourSetAsync && FrontRoomsShaderPrewarm.EditorAsyncCamera == tourCam) FrontRoomsShaderPrewarm.EditorAsyncCamera = null;
#endif
        if (tourActive)
            Debug.Log("[FrontRooms] WARM - re-warm " + (why == null ? "done" : "stopped (" + why + ")") + " after " + Mathf.Max(0, tourView) + " of "
                + tourPoses.Count + " views, " + ((Time.realtimeSinceStartup - tourFrom) * 1000f).ToString("0") + " ms");
        if (why == null) tourPending = false;
        tourSetAsync = false;
        tourActive = false;
        tourCam = null;
        tourSlot = null;
        Running = startupRunning;
    }
}
