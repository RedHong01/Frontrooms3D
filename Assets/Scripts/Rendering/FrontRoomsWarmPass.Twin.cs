using System.Collections;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.Scripting;

// The warm pass's hidden twin (tech_art's probe b, 2026-12-05; built to the design's section "Twin", T0-T18,
// FrontRoomsVisualWork/structures_assets/title_warm/design.md; revised after tech_art's probe of 12-05 14:1x to
// structures_assets/title_warm/twin_rev_design.md, R1-R10). ASCII only.
//
// Why. With the keyword pin on, what a pass still removes is first-draw work (tech_art's probe: StdRender.ApplyShader 23-31
// ms, Render.Mesh 11-22 ms, StdShadow.ApplyShader 8 ms in single frames round the door). Since Red's 12-05 10:29 order the
// curtain lifts as soon as the title's first room is drawn, so nothing may move the game camera at a cold start: the twin
// is a hidden camera of our own that draws the slot once on the visible title into a small target: several warm renders a
// frame within the measured budget, at most coldCap new pipeline keys a frame.
//
// How (URP 17.6):
//  - The twin: a disabled Camera at the scene root (rendered by Camera.Render only, so it is never in the camera loop or in
//    Camera.allCameras), Camera.CopyFrom(game camera), occlusion culling off, untagged; the URP camera data copied field by
//    field (the game camera's renderer, post, AA, dithering, shadows, volume mask; no stack, no GlassRT camera). Its target:
//    256 px high at the game's aspect, in the colour format URP gives the game camera's intermediates
//    (MakeRenderTextureGraphicsFormat: B10G11R11 with HDR on) and the asset's MSAA, depth DefaultFormat.DepthStencil. Both
//    renderers draw into intermediates (IntermediateTextureMode Always plus active features), which take their format and
//    samples from the target: every scene pass meets the gameplay pipeline key; only the twin's own final pass differs.
//  - Camera.Render runs URP's camera path (begin/endCameraRendering, the volume update, RenderSingleCamera), so the keyword
//    pin (FrontRoomsKeywordPin.PinTwin) and the air (FrontRoomsAir.ToolCamera, in the views only) see each render. The Editor
//    compiles the twin's draws asynchronously (R1): our Editor bridge (Editor/Rendering/FrontRoomsWarmTwinAsync) sets
//    EditorAsyncScope, which allows ShaderUtil.allowAsyncCompilation round each twin.Render() and puts it back, so every pass
//    and submit of the render (shadow slices, opaque, transparent, DOF, post, the final blit) sees it; tech_art's per-camera
//    bracket (FrontRoomsShaderPrewarm.EditorAsyncCamera) is used only if the bridge is missing.
//  - Slices: the slice's renderers move to a scratch layer (23, else the first free of 22, 21, 20, 26, 25), the twin's culling
//    mask is that layer alone, the twin renders, and every layer goes back in the same call (try/finally): the title camera
//    renders later in the frame with every layer and LOD flag as the game left them. A black soft spot on the twin (URP tier
//    Low), on only inside the call and sized to the slice, draws every caster of the slice into a shadow slice.
//  - The plan (made once per run, a budget a frame): units are a renderer, or a LOD group at a pose, ordered door view B1,
//    the reception (B4-B12), the start route's other poses (the door part), W2 and B17, then the rest of the slot (framing, in
//    9 m cells by their distance from the door), LOD levels no pose meets (completion), cross-fade bands (rungs). A unit's
//    weight is the first-use keys it adds that still cost a frame something: a pipeline key (the material's family: shader,
//    keywords, queue and state properties; x vertex layout x caster x cross-fade) only when the shipped collection does not
//    cover it (C: indexed in the plan from the asset FrontRoomsShaderPrewarm.Boot loaded; the run's first pass), a material or
//    a mesh only for the poses' units. Units adding none are dropped; those adding only covered pipeline keys wait (done while
//    C holds) in case a restart drops C. LOD levels are predicted with Unity's rule (nothing in QualitySettings is written);
//    animateCrossFading is off only inside the render of a group's slice.
//  - Budget (R3-R6): B a frame = (P - the title's own main-thread ms - margin) x m, from 3 ms to min(12, 0.6 P): P the median
//    frame period before the slices (8.3-33.3 ms); the title's ms = the end of the frame's last render context that is not
//    the twin's (endContextRendering) - the frame's start - the twin's own ms, checked over the plan's frames (else AIMD
//    between the same bounds); margin max(1.5 ms, 0.1 P); m halved after a frame over P by 4 ms, 1/8 back a clean frame.
//    Several warm renders a frame while they fit B, at most 8; N keys a slice from 8, doubled after a render under B/2,
//    halved after one over B, at most 64. A unit is cold while one of its pipeline keys is neither drawn this run nor covered:
//    at most coldCap new keys a frame (1, doubled after 2 hitch-free cold frames up to N, 1 again at a hitch). A cold render
//    starts its frame (alone at coldCap 1) and is judged over the two frames after it before the next cold one (a render
//    thread shows a stall a frame late); a frame over P by max(8 ms, P/2) cools for 2 frames (no cold render, half the
//    budget), one over 50 ms adds an empty frame first; meanwhile warm units from the next 256 in order fill the frames. Two
//    empty renders first pay the twin's own one-off states and measure its floor.
//  - The shared title budget (the map line's FrontRooms3DGame.TitleBudget, 12-05 15:49; tech_art's re-probe 15:4x: each
//    title-time system kept its own budget and their sums met in one frame, title p95 / p99 22.1 / 32.0 ms). Every frame the
//    twin would work it asks first: TwinDoor (level 1, the prompt waits on it) until TwinPromptReady, TwinRest (level 4, behind
//    the prompt) after; it wants B (the empty renders, the plan's slices and the close-up's pieces 3 ms), and one render, 3 ms,
//    is its smallest unit. A refused frame does nothing (a cool-down frame still counts); an allowed one renders within
//    min(B, the allowance), the first render always (as before), with the cold pacing above unchanged inside it, then tells
//    the broker what the twin's own ms came to (Spend). The door part done, TwinDoor goes idle at once; the finally idles
//    both (the end, a stop, a dispose). The empty frame after a stall asks nothing. The broker's budget (8 ms desktop, 4 ms
//    handhelds, at most half the frame period) is below the old ceiling, so the twin runs no faster than it allows. RunWarmPass
//    does not gate the twin's MoveNext: it budgets itself here, counted once.
//  - Views (after each part's slices): B1, B4-B9, B12, B15-B16 and B17 with the gameplay culling mask, in 2 x 2 culling tiles
//    (Camera.cullingMatrix; a tile over B makes the next views one grid finer, up to 4 x 4), whole only on the views' own
//    measure: the last finished view's tiles (their ms summed, less the floor each render after the first paid) put the whole
//    view under B/2 and cold renders proved cheap (coldCap above 1); never before a view was measured, so B1 is never whole
//    (twin_meshes, tech_art's final probe 12-05 16:1x, final_1 f403: B1 whole after 1-3 ms slices took 23-27 ms warm; the old
//    test read the slices' cost, which says nothing of a view's). Each view's first tile is cold (it may meet every new
//    pipeline of the view); a tile that is not its frame's first render, cold or warm, renders only while the frame's twin ms
//    plus the last tiles' measured ms (cold ones too; none before the run's first tile) fit B, as a slice does (f403: B4's
//    first tile, cold, joined B1's whole view unchecked). First meshes and materials are not paced apart: their measured share
//    of a view tile is small (final_2: one B1 tile 14.1 ms cold with 1.4 MB of first uploads, 11.9 ms warm); the tile's
//    measured ms covers them. The Editor holds the views while a tile left something compiling (the settle's cap, 120 s for
//    all holds of a run) and then draws that tile again: procedural draws, the reserved layers, the EXIT stairwell, the air,
//    the lit lamps and the TV light at the door.
//  - Done: the watched variant and state counts unchanged for 3 twin renders, at least 4, nothing compiling (the Editor draws
//    again the cold slices it drew while something compiled, paced as cold renders); the settle keeps one render a frame, its
//    confirm renders B1's tiles round robin at the finest grid a measured tile asked for (B1 whole in every settle render was
//    23-27 ms: final_1 f496-f499, f621-f623). Caps: 8 s, 120 s while the Editor compiles; the game's 60 s (players) stays the
//    outer bound.
//  - Two parts (R10): the door part (P0, the plan, the units and views of every start-route pose up to X, then a settle with
//    the Inspect DOF frame) sets TwinPromptReady; the rest (W2, B17 and its view, framing, completion, rungs, a final settle)
//    runs on. The level design line may show the prompt then (twin_rev_design.md section 4, a proposal); until it does, the
//    prompt waits for the whole twin as before. H7 (12-11): on a handheld player with no shader collection the door part holds
//    TwinPromptReady at most HandheldDoorCapSeconds (DoorCapForTools for tools); its rest then runs behind the prompt as TwinRest.
//  - Door-open lighting through FrontRoomsMapWorld.WallRowsCamera (the level design line's per-camera switch for the wall
//    rows, in main since 12-05 14:55:33, a direct reference): a dead one left by a scene unload is cleared first (Lighting's
//    F3 / RC5), then WallRowsCamera = twin, then map.WarmLamps; in the finally WarmLamps off first, then WallRowsCamera.
//  - A pipeline key change: the camera data and target again, then from the first unit (at most 3 times; C dropped, so its
//    covered keys are cold again); the cover re-warm does not start while the twin runs.
//  - The close-up (the level design line's Space-frame item 3, 12-05 13:0x; the design's T9.4): MapRunStarted used to make the
//    Inspect look's profiles, volumes and runner and force one Bokeh DOF frame inside the frame of Space. Now, while the plan
//    runs, the twin makes them ahead on FrontRoomsInspect's behalf (PrepareLookStep: one piece a frame inside the plan's
//    3 ms; they are the close-up's own and stay for the run), and every settle render of the door part (P4) also draws the DOF
//    prewarm frame: a global volume on the scratch layer (FrontRoomsInspectLook.MakeTwinDofVolume, the close-up's own DOF
//    profile at the prewarm values, priority 2, weight 1), the scratch bit in the twin's volume mask for that render only. The
//    Bokeh passes read the camera colour and write temporaries of its format at 1 sample: the game camera's states. A render
//    with nothing compiling after it marks the key (FrontRoomsInspectLook.MarkPrewarmed), so MapRunStarted skips its frame; a
//    key change later re-arms it there. Desktop only (DofSupported); handhelds get the runner and the volumes ahead.
// Platform gate (tech_art, 12-05 12:5x): where a shader collection covers the platform its players warm from it at boot, so
// the twin does not run there (the Editor always runs it); SkipWhenCollection is true since shader_prewarm's 0a re-trace (12-05
// 13:35, OSX_Metal 25e3b2f7: the Space frame's pipelines 354 -> 0 ms), so a covered player skips the twin. A covered platform
// still gets the close-up's look ahead (a piece a frame) and its DOF frame from one render of a hidden camera of its own
// (DrawDofOnce), each piece and the render on a frame the shared title budget allows (TwinRest: nothing waits on them).
// TwinForTools 1 runs the twin everywhere; 0 runs nothing (the probe's baseline: Space makes the look and draws
// the frame as before). TitleLoadingForTools 1 (no pass) gets the look and the hidden camera's frame at MapPrebuilt
// (OnSlotPlanned); 2 keeps the tour's B10 pose under the curtain.
// Restores: per render in the render call's finally (layers, LOD flags, the spot, the Editor's async scope or
// EditorAsyncCamera, ToolCamera, the culling matrix and mask, the DOF bit of the volume mask, the twin-render flag of the title
// clock); per run in the enumerator's ONE finally (WarmLamps, WallRowsCamera, the pin, the DOF volume, the twin and its target,
// the watch, TwinPromptReady, the report). A scene unload mid-run drops the coroutine without Dispose: the twin goes with its
// scene (the DOF volume is its child), TwinRunning reads false once it is gone, and the next run (or ResetStatics) releases
// the target.
// Nothing here sounds (no AudioListener, no door, key or lamp group the TV Beacon follows), reads the Relay, writes the game
// camera, or allocates per frame once the plan is made (the render-context handler stores a double). WebGL never calls it
// (Register's guard).
public static partial class FrontRoomsWarmPass
{
    /// <summary>True while the hidden twin runs (from its first step to its finally); false once its camera is gone (a scene
    /// unload). Running stays false meanwhile: the twin never touches the game camera.</summary>
    [Preserve]
    public static bool TwinRunning => twinActive && twinCamera != null;

    /// <summary>
    /// False from the twin's first step until its door part is warm (P0, the plan, every start-route pose's units and views: B1,
    /// the walk in to N, the reception B4-B12, E2, X; then a settle with the Inspect DOF frame); true once it is, and at once
    /// when the twin is skipped, stopped or ends, or (H7) when <see cref="HandheldDoorCapSeconds"/> passes first on a handheld
    /// player with no shader collection. The level design line may show the prompt on it while the twin's rest runs
    /// (twin_rev_design.md section 4, a proposal); until BuildSlotBehindTitle reads it, the prompt waits for the whole twin.
    /// </summary>
    [Preserve]
    public static bool TwinPromptReady { get; private set; } = true;

#if UNITY_EDITOR
    /// <summary>
    /// Editor only (R1): set at every domain load by Editor/Rendering/FrontRoomsWarmTwinAsync. scope(true) allows asynchronous
    /// shader compiles (ShaderUtil.allowAsyncCompilation) and returns the prior value; scope(prior) puts it back. The twin
    /// scopes each of its Camera.Render calls with it. Never cleared (a Play without a domain reload keeps it).
    /// </summary>
    public static System.Func<bool, bool> EditorAsyncScope;
#endif

    /// <summary>Tools and the probe: -1 as built (the twin where no shader collection covers the platform, and in the
    /// Editor), 0 no twin (the slot and the curtain decision as built: the probe's "budgeted slot, no twin" baseline, which
    /// -warmPassOff cannot give; the close-up's look and DOF frame stay in the frame of Space as before), 1 the twin
    /// everywhere.</summary>
    public static int TwinForTools = -1;

    /// <summary>
    /// H7 (tech_art's handheld rows, Frontrooms3D/Documentation/research/tech_art/50_handheld.md section 3; Red 2026-12-10
    /// 16:00:40): the longest the twin's door part holds <see cref="TwinPromptReady"/> on a handheld player with no shader
    /// collection for its platform (IOS_Metal: there every first draw compiles cold). Past it TwinPromptReady turns true, logged
    /// once, and the door part's rest runs on behind the prompt as TwinRest (level 4) asks, so it no longer goes before the work
    /// the prompt waits on (the stair queue, the glass scan, the phone statics). The map line's own prompt wait stops at the same
    /// 15 s there (FrontRooms3DGame.HandheldColdCapSeconds); its WarmPassCapSeconds (60) stays the outer bound. Desktop players and
    /// the Editor: no cap (DoorCapForTools aside).
    /// </summary>
    public const float HandheldDoorCapSeconds = 15f;

    /// <summary>Tools and probes: -1 as built (the cap only on a handheld player with no shader collection); above 0 caps the
    /// twin's door part at that many seconds everywhere, the Editor included.</summary>
    public static float DoorCapForTools = -1f;

    // H7: whether this run's door part is capped (see HandheldDoorCapSeconds), and after how long.
    static bool DoorCapOn => DoorCapForTools > 0f || (FrontRoomsHandheld.Active && !Application.isEditor && !FrontRoomsShaderPrewarm.HasCollection);
    static float DoorCapSeconds => DoorCapForTools > 0f ? DoorCapForTools : HandheldDoorCapSeconds;

    public const string TwinName = "FrontRooms warm twin";
    public const string TwinSpotName = "FrontRooms warm twin spot";

    // The budget (R4): the floor (the map line's tested build budget and the old twin budget), the ceiling, the margin.
    const float TwinBudgetMs = 3f, TwinCeilingMs = 12f, TwinCeilingShare = .6f, TwinMarginMs = 1.5f, TwinMarginShare = .1f;
    // The shared title budget (FrontRooms3DGame.TitleBudget): the twin's smallest unit, one render (the plan's slice the same).
    const float TwinUnitMs = 3f;
    const float PeriodMinMs = 1000f / 120f, PeriodMaxMs = 1000f / 30f, TitleValidShare = .9f;
    // The time rule (R3): a hitch (and P / 2), an empty frame after a freeze, m / AIMD / N halving, clean frames.
    const float HitchMs = 8f, FreezeMs = 50f, OverHalveMs = 4f, OverCleanMs = 1f, ColdCleanMs = 2f;
    const int TwinStartKeys = 8, TwinMaxKeys = 64, MaxRendersPerFrame = 8, CooldownFrames = 2, ColdClimbFrames = 2, LookAhead = 256;
    const int TwinTargetHeight = 256, TwinMinWidth = 64, TitleSamples = 64, TitleMinSamples = 8;
    const float FramingCell = 9f, FramingRadius = 8f, ShadowReach = .9f;
    const int RedoCapacity = 2048, BaselineFrames = 3, MaxLevels = 8, LastSlices = 9;
    const int ScratchLayer = 23;
    static readonly int[] ScratchFallbacks = { 22, 21, 20, 26, 25 };
    // Never moved (planar water, UI, reflection proxies, glass debris, phone, held items): the views draw them where play would.
    const int ReservedLayers = (1 << 4) | (1 << 5) | (1 << 27) | (1 << 28) | (1 << 29) | (1 << 30) | (1 << 31);
    const string B1Name = "B1 door view";

    static bool twinActive, twinRestart, twinOffLogged, twinGateLogged;
    static Camera twinCamera;
    static RenderTexture twinTarget;

    // The title clock (R4): when the frame's last render context that is not the twin's own ended (endContextRendering).
    static bool twinRendering;
    static double contextEnd;
    static int contextEndFrame = -1;

    static void TwinResetStatics()
    {
        TwinForTools = -1;
        DoorCapForTools = -1f;
        TwinPromptReady = true;
        twinActive = false;
        twinRestart = false;
        twinOffLogged = false;
        twinGateLogged = false;
        twinCamera = null;
        twinRendering = false;
        contextEnd = 0d;
        contextEndFrame = -1;
        ReleaseTwinTarget();
    }

    // RenderPipelineManager.endContextRendering (Register / Unhook, inside the WebGL guard): the end of the frame's title
    // rendering, for the twin's budget. The twin's own render contexts are skipped. Stores a double and an int, no allocation.
    static void OnEndContext(ScriptableRenderContext context, List<Camera> cameras)
    {
        if (twinRendering) return;
        contextEnd = Time.realtimeSinceStartupAsDouble;
        contextEndFrame = Time.frameCount;
    }

    // A target a scene unload left behind (the coroutine dropped without Dispose), or this run's at its end.
    static void ReleaseTwinTarget()
    {
        var rt = twinTarget;
        twinTarget = null;
        if (rt == null) return;
        rt.Release();
        if (Application.isPlaying) Object.Destroy(rt);
        else Object.DestroyImmediate(rt);
    }

    // True since shader_prewarm's re-trace (its 0a, landed 12-05 13:35: OSX_Metal 25e3b2f7 holds all 16 title-room classes; the
    // Space frame's pipelines 354 -> 0 ms, the walk's 471 -> 123-138 ms, tech_art 13:4x): a player whose collection covers its
    // platform warms from it at boot and skips the twin (ModeLook). Handhelds, Windows and the Editor keep the twin.
    const bool SkipWhenCollection = true;

    const int ModeNone = 0, ModeLook = 1, ModeTwin = 2;

    // The tools switch, then the platform gate (tech_art 12-05: where a shader collection covers the platform, its players
    // warm from it at boot; the Editor runs the twin either way). A covered platform gets the close-up's look only (ModeLook).
    static int TwinMode()
    {
        if (TwinForTools == 0)
        {
            LastReport = "[FrontRooms] WARM - twin not run: TwinForTools 0 (the slot and the curtain as built)";
            if (!twinOffLogged)
            {
                twinOffLogged = true;
                Debug.Log(LastReport);
            }
            return ModeNone;
        }
        if (TwinForTools > 0 || Application.isEditor || !SkipWhenCollection || !FrontRoomsShaderPrewarm.HasCollection) return ModeTwin;
        LastReport = "[FrontRooms] WARM - twin not run: the shader collection " + FrontRoomsShaderPrewarm.CollectionName
            + " covers this platform (TwinForTools 1 runs it anyway)";
        if (!twinGateLogged)
        {
            twinGateLogged = true;
            Debug.Log(LastReport);
        }
        return ModeLook;
    }

    // TitleLoadingForTools 1 (tools: the slot built in one go behind the title after the lift, no pass): the close-up's look and
    // its DOF frame at the slot's plan, inside the frame that builds the whole slot, so the frame of Space makes neither. The
    // default start has the twin for it (a covered platform the same as here, a piece a frame), TitleLoadingForTools 2 the
    // tour's B10 pose under the curtain, 0 no slot. FrontRooms3DGame.MapPrebuilt, subscribed in Register.
    static void OnSlotPlanned(FrontRoomsMapWorld slot)
    {
        if (FrontRooms3DGame.TitleLoadingForTools != 1 || slot == null || !Application.isPlaying) return;
        // Every piece now (each call makes one; at most 5).
        for (var k = 0; k < 8 && FrontRoomsInspect.PrepareLookStep(); k++) { }
        var game = slot.GetComponentInParent<FrontRooms3DGame>();
        var note = TwinRun.DrawDofOnce(game != null ? game.BackdropCamera : null, slot);
        Debug.Log("[FrontRooms] WARM - TitleLoadingForTools 1: the close-up's look made at the slot's plan, its DOF frame " + note);
    }

    // The level design line's per-camera switch for the slot's wall rows (FrontRoomsMapWorld.WallRowsCamera, in main 12-05
    // 14:55:33). A scene unload mid-twin leaves it on a destroyed camera (statics outlive the scene; Lighting's review F3 /
    // RC5): the map treats a destroyed camera as "lights nothing", so every user here clears a dead one before it starts.
    internal static void ClearDeadRowsCamera()
    {
        var c = FrontRoomsMapWorld.WallRowsCamera;
        if (!ReferenceEquals(c, null) && c == null) FrontRoomsMapWorld.WallRowsCamera = null;
    }

    // ---------------------------------------------------------------- the twin's run

    static IEnumerator Twin(FrontRoomsMapWorld slot, Camera cam)
    {
        if (slot == null || cam == null)
        {
            if (!TwinRunning) TwinPromptReady = true;
            yield break;
        }
        if (TwinRunning)
        {
            Debug.Log("[FrontRooms] WARM - a twin is already running: this call draws nothing");
            yield break;
        }
        var mode = TwinMode();
        if (mode == ModeNone)
        {
            TwinPromptReady = true;
            yield break;
        }
        if (mode == ModeLook)
        {
            // A covered platform: no twin, so nothing holds the prompt. The close-up's look a piece a frame, then its DOF frame
            // from one render of a hidden camera of its own (made and destroyed in that call), each on a frame the shared title
            // budget allows (TwinRest, one render the smallest unit; a refused frame waits). Nothing to restore if the game
            // stops it early but the budget's reservation (the finally).
            TwinPromptReady = true;
            var rest = FrontRooms3DGame.TitleBudget.Work.TwinRest;
            var lookWatch = new System.Diagnostics.Stopwatch();
            try
            {
                var pieces = 0;
                var more = true;
                while (more && pieces < 8)
                {
                    if (FrontRooms3DGame.TitleBudget.Allow(rest, TwinUnitMs, TwinUnitMs) > 0f)
                    {
                        lookWatch.Restart();
                        more = FrontRoomsInspect.PrepareLookStep();
                        FrontRooms3DGame.TitleBudget.Spend(rest, (float)lookWatch.Elapsed.TotalMilliseconds);
                        pieces++;
                    }
                    yield return null;
                }
                while (FrontRooms3DGame.TitleBudget.Allow(rest, TwinUnitMs, TwinUnitMs) <= 0f) yield return null;
                lookWatch.Restart();
                var note = TwinRun.DrawDofOnce(cam, slot);
                FrontRooms3DGame.TitleBudget.Spend(rest, (float)lookWatch.Elapsed.TotalMilliseconds);
                LastReport += "; the close-up's look made ahead, its DOF frame " + note;
                Debug.Log(LastReport);
            }
            finally
            {
                FrontRooms3DGame.TitleBudget.Idle(rest);
            }
            yield break;
        }
        ReleaseTwinTarget();
        if (tourActive) EndTour("the twin starts");
        var run = new TwinRun(slot, cam);
        twinActive = true;
        twinRestart = false;
        passRan = true;
        TwinPromptReady = false;
        try
        {
            if (!run.Begin()) yield break;
            // P0: the door-open lamps light at the map's next Update and the rows a step or two later; meanwhile two empty
            // renders pay the twin's own one-off states and measure its floor, each on a frame the shared title budget allows
            // (TwinDoor, 3 ms; a refused frame waits).
            for (var k = 0; k < 2;)
            {
                yield return null;
                run.Tick();
                if (run.Gone) yield break;
                if (!run.Ask(TwinUnitMs)) continue;
                run.EmptyRender(k == 1);
                run.Spent();
                k++;
            }
            // P1: the plan, a budget a frame; these frames (no twin render) give the frame period and the title's own time.
            // Each also makes one piece of the close-up's look inside the same budget (PlanStep); a short plan finishes them in
            // the frames after it. Each slice on a frame the shared title budget allows (TwinDoor, the plan's 3 ms).
            var plan = run.Plan();
            while (true)
            {
                yield return null;
                run.Tick();
                if (run.Gone) yield break;
                if (!run.Ask(TwinBudgetMs)) continue;
                var more = run.PlanStep(plan);
                run.Spent();
                if (!more) break;
            }
            while (!run.BaselineReady || run.AheadPending)
            {
                yield return null;
                run.Tick();
                if (run.Gone) yield break;
                if (!run.AheadPending || !run.Ask(TwinBudgetMs)) continue;
                run.Ahead();
                run.Spent();
            }
            run.Planned();
            // P2-P4 per part (the door part, then the rest): the slices, the views, the done test; several warm renders a frame
            // within the measured budget and what the shared title budget allows (Step asks it), at most coldCap new pipeline
            // keys a frame.
            while (true)
            {
                yield return null;
                run.Tick();
                if (run.Gone || !run.Step()) break;
            }
        }
        finally
        {
            run.End();
            twinActive = false;
            twinRestart = false;
            TwinPromptReady = true;
        }
    }

    // One run's state: the twin and its target, the plan, the budget, the done test. Allocated once per run (plan-time lists and
    // arrays); nothing allocates per frame after the plan.
    sealed class TwinRun
    {
        const byte KView = 0, KFraming = 1, KCompletion = 2, KRung = 3;
        const int PSlices = 0, PViews = 1, PSettle = 2;
        const byte PassForward = 0, PassShadow = 1, PassOther = 2;
        const string FadeKeyword = "LOD_FADE_CROSSFADE";
        const ulong FnvOffset = 14695981039346656037UL, FnvPrime = 1099511628211UL;
        const int AttrStart = 17, AttrMask = 0x1fffffff, SkinnedBit = 0x20000000;
        // The material state properties a pipeline depends on, where a material has them (R2: part of a family).
        static readonly string[] StatePropNames = { "_SrcBlend", "_DstBlend", "_SrcBlendAlpha", "_DstBlendAlpha", "_BlendOp", "_ZWrite", "_ZTest", "_Cull", "_AlphaToMask" };

        struct TwinCand
        {
            public Renderer r;
            public Bounds b;
            public bool casts, skinned;
            public int group, matFirst, matCount, attr;
            public Mesh mesh;
        }

        struct TwinGroup
        {
            public LODGroup lod;
            public Vector3 refPoint;
            public float size;
            public Bounds b;
            public bool fade, casts;
            public int levelFirst, levelCount, flipFirst, flipCount;
        }

        struct TwinLevel
        {
            public float h, w;
            public int rendFirst, rendCount;
        }

        struct TwinUnit
        {
            public byte kind;
            public int pose, rend, group, level, weight, keyFirst, keyCount;
            public bool fade;
            public Vector3 eye;
            public Quaternion rot;
            public float far;
            public double sort;
        }

        // A first use by reference: a material (kind 0, its first SetPass) or a mesh (kind 2, its first upload). No Unity call.
        struct UseKey : System.IEquatable<UseKey>
        {
            readonly Object obj;
            readonly int sig;
            readonly byte kind;

            public UseKey(Object obj, int sig, byte kind)
            {
                this.obj = obj;
                this.sig = sig;
                this.kind = kind;
            }

            public bool Equals(UseKey o) => ReferenceEquals(obj, o.obj) && sig == o.sig && kind == o.kind;
            public override bool Equals(object o) => o is UseKey k && Equals(k);
            public override int GetHashCode() => ((RuntimeHelpers.GetHashCode(obj) * 397) ^ sig) * 31 + kind;
        }

        // A pipeline key (kind 1, R2): the material's family x the slot's vertex layout and topology x caster x cross-fade (the
        // targets and global keywords are constant inside a run). Dense indices at plan time.
        struct PsoKey : System.IEquatable<PsoKey>
        {
            readonly int family, sig;
            readonly byte bits;

            public PsoKey(int family, int sig, byte bits)
            {
                this.family = family;
                this.sig = sig;
                this.bits = bits;
            }

            public bool Equals(PsoKey o) => family == o.family && sig == o.sig && bits == o.bits;
            public override bool Equals(object o) => o is PsoKey k && Equals(k);
            public override int GetHashCode() => unchecked(((family * 397) ^ sig) * 31 + bits);
        }

        // A family: the shader by reference and a hash of the material's sorted keyword names, render queue and state properties.
        struct FamilySig : System.IEquatable<FamilySig>
        {
            readonly Shader shader;
            readonly ulong hash;

            public FamilySig(Shader shader, ulong hash)
            {
                this.shader = shader;
                this.hash = hash;
            }

            public bool Equals(FamilySig o) => ReferenceEquals(shader, o.shader) && hash == o.hash;
            public override bool Equals(object o) => o is FamilySig k && Equals(k);
            public override int GetHashCode() => unchecked(((ReferenceEquals(shader, null) ? 0 : RuntimeHelpers.GetHashCode(shader)) * 397) ^ (int)hash ^ (int)(hash >> 32));
        }

        struct Family
        {
            public Shader shader;
            public Material mat;
            public string[] locals;   // its non-overridable keyword names (what a material sets), sorted
        }

        struct PassRef : System.IEquatable<PassRef>
        {
            readonly Shader shader;
            readonly int pass;

            public PassRef(Shader shader, int pass)
            {
                this.shader = shader;
                this.pass = pass;
            }

            public bool Equals(PassRef o) => ReferenceEquals(shader, o.shader) && pass == o.pass;
            public override bool Equals(object o) => o is PassRef k && Equals(k);
            public override int GetHashCode() => unchecked((RuntimeHelpers.GetHashCode(shader) * 397) ^ pass);
        }

        // What the shipped collection holds (C): shader pass x material keywords x cross-fade x vertex layout and topology.
        struct CovKey : System.IEquatable<CovKey>
        {
            readonly Shader shader;
            readonly int pass, attr;
            readonly ulong mat;
            readonly bool fade;

            public CovKey(Shader shader, int pass, ulong mat, bool fade, int attr)
            {
                this.shader = shader;
                this.pass = pass;
                this.mat = mat;
                this.fade = fade;
                this.attr = attr;
            }

            public bool Equals(CovKey o) => ReferenceEquals(shader, o.shader) && pass == o.pass && mat == o.mat && fade == o.fade && attr == o.attr;
            public override bool Equals(object o) => o is CovKey k && Equals(k);
            public override int GetHashCode() => unchecked(((((RuntimeHelpers.GetHashCode(shader) * 397) ^ pass) * 397 ^ (int)mat ^ (int)(mat >> 32)) * 397 ^ attr) * 2 + (fade ? 1 : 0));
        }

        // A shader's passes on its active subshader: forward (UniversalForward, UniversalForwardOnly, SRPDefaultUnlit or no
        // LightMode), ShadowCaster, or other; and their LightMode names (Material.GetShaderPassEnabled).
        sealed class PassTable
        {
            public byte[] kinds;
            public string[] names;
        }

        readonly FrontRoomsMapWorld slot;
        readonly Camera cam;
        readonly float clock;
        readonly System.Diagnostics.Stopwatch watch = new System.Diagnostics.Stopwatch();
        readonly System.Diagnostics.Stopwatch planWatch = new System.Diagnostics.Stopwatch();
        readonly System.Diagnostics.Stopwatch stepWatch = new System.Diagnostics.Stopwatch();
        UniversalRenderPipelineAsset asset;

        // The twin, its spot and target; the scratch layer.
        GameObject twinGo;
        Camera twin;
        UniversalAdditionalCameraData twinData;
        Light spot;
        RenderTexture rt;
        GraphicsFormat rtFormat;
        int rtMsaa, scratch = -1;
        float fov, near, aspect, tanHalf, halfMin, lodBias, shadowDistance;
        int maxLod;
        bool pinned, watching, rowsSet, lampsSet, hasStation, tvSettled, keyMoved, restartsLogged, planDone;
        int lampsFrame;

        // The poses (resolved, in plan order: the door part's first), their frustum planes, B1, the views.
        readonly List<Pose> poses = new List<Pose>(160);
        Vector4[] planes;
        int b1 = -1, doorPoses, doorViews;
        Vector3 b1Eye, doorPoint, doorForward = Vector3.forward;
        float floorY;
        readonly List<int> views = new List<int>(16);

        // The plan.
        readonly List<Renderer> found = new List<Renderer>(4096);
        readonly List<LODGroup> foundGroups = new List<LODGroup>(256);
        readonly List<Material> matScratch = new List<Material>(8);
        readonly Dictionary<Mesh, int> attrCache = new Dictionary<Mesh, int>(512);
        readonly Dictionary<Renderer, int> candIndex = new Dictionary<Renderer, int>(4096);
        readonly HashSet<Renderer> flipSet = new HashSet<Renderer>();
        readonly List<TwinCand> cands = new List<TwinCand>(4096);
        readonly List<Material> mats = new List<Material>(8192);
        readonly List<TwinGroup> groups = new List<TwinGroup>(256);
        readonly List<TwinLevel> levels = new List<TwinLevel>(768);
        readonly List<int> levelRends = new List<int>(1024);
        readonly List<Renderer> flips = new List<Renderer>(1024);
        readonly List<TwinUnit> units = new List<TwinUnit>(4096);
        bool[] planned;
        // The slot's textures asked ahead of the plan's FamilyOf (Editor only; null otherwise and after End).
        FrontRoomsFirstDrawTextures planTextures;
        int[] order;
        int orderCount, doorEnd, maxFlips = 1, leftOut, keysMat, keysPso, keysMesh, keysCovered, keptFraming, keptCompletion, keptRungs, keptCovered, droppedBeyond;
        HashSet<UseKey> keys, farKeys;

        // The pipeline keys (R2): families, dense key indices, every unit's key range; drawn and covered by key index (R3).
        readonly Dictionary<Material, int> matFamily = new Dictionary<Material, int>(512);
        readonly Dictionary<FamilySig, int> familyIndex = new Dictionary<FamilySig, int>(256);
        readonly List<Family> families = new List<Family>(256);
        readonly Dictionary<PsoKey, int> keyIndex = new Dictionary<PsoKey, int>(1024);
        readonly List<bool> keyCov = new List<bool>(1024), keySeen = new List<bool>(1024);
        readonly List<int> unitKeys = new List<int>(8192);
        readonly List<string> nameScratch = new List<string>(16), localScratch = new List<string>(16);
        int[] stateProps;
        bool[] keyDrawn, keyCovered, doneAt, skipAt;
        int[] keyStamp;
        int stamp;

        // The shipped collection's index (C, R2): its (shader pass, keywords, fade, layout) set, the local keywords each shader
        // pass holds, the shaders it has, and the pass tables met.
        readonly HashSet<CovKey> covered = new HashSet<CovKey>();
        readonly Dictionary<PassRef, HashSet<string>> passLocals = new Dictionary<PassRef, HashSet<string>>(256);
        readonly HashSet<Shader> coveredShaders = new HashSet<Shader>();
        readonly Dictionary<Shader, PassTable> passTables = new Dictionary<Shader, PassTable>(64);
        ShaderTagId lightMode;
        bool cReady;
        int cVariants, cStates;
        string cNote = "none for this platform";

        // The slices: the one being drawn (order positions; a cold one is a gapless range), the flip buffer, the groups whose
        // animated fade is off for one render.
        readonly int[] sliceBuf = new int[TwinMaxKeys];
        int sliceLen;
        bool sliceContiguous;
        GameObject[] flipGos;
        int[] flipLayers;
        int flipCount;
        LODGroup[] fadeLods;
        bool[] fadeWas;
        int fadeCount;

        // The budget (R4-R6) and the frame-time signals.
        int n = TwinStartKeys, nLow = TwinStartKeys, nHigh = TwinStartKeys;
        bool sampling = true, renderedLast, titleValid;
        float floorMs = -1f, overNow, overPrev, baselineMs = 1000f / 60f, period = 1000f / 60f;
        float scale = .5f, aimdMs = TwinBudgetMs, titleEst, budgetMs = TwinBudgetMs, budgetLow = float.MaxValue, budgetHigh, worstOver;
        int aimdClean;
        readonly float[] baseline = new float[64];
        int baselineCount;
        readonly float[] titleSamples = new float[TitleSamples];
        int titleCount;
        double frameStart;
        float frameMs;   // the twin's own ms in the current frame (renders, plan steps, slice building)
        int lastWarmUnits0 = 1, lastWarmUnits1 = 1;
        float lastWarmMs0 = -1f, lastWarmMs1 = -1f, lastTileMs0 = -1f, lastTileMs1 = -1f;
        // The views' own measure (twin_meshes): this view's tiles so far (their ms summed, their count), the last finished view's
        // whole cost from its tiles (-1 until a view is measured), the largest tile (views and settle) and the grids used, for
        // the log lines.
        float viewSumMs, viewWholeMs = -1f, tileMax;
        int viewTiles, gridMax = 1;

        // Cold pacing (R3): the cap, its climb, the pending verdict of the last cold frame, the cool-down, the empty frame.
        int coldCap = 1, coldCapMax = 1, coldRun, coldVerdictAt = -1, cooldown, cooledFrames, freezes, coldSlices, coldTiles, coldRedo;
        bool coldClean, freeze;
        // This frame: renders, cold keys brought, whether a cold render opened it.
        int rendersNow, coldKeysNow, framesRendered, rendersMax, partRenders;
        bool coldNow;

        // Where the run is: the part (0 the door part, 1 the rest) and its order range and views; the views' grid and holds.
        int phase = PSlices, part, partStart, partEnd, viewFrom, viewTo, cursor, viewAt, tileAt, grid = 1, gridFloor = 1, firstGrid = 1, confirmAt;
        bool viewStarted, viewHold, heldRedraw;
        float holdFrom, holdSeconds;
        int holds, holdsCapped;
        readonly int[][] tileOrders = { TileOrder(1), TileOrder(2), TileOrder(3), TileOrder(4) };
        readonly int[] redoA = new int[RedoCapacity], redoB = new int[RedoCapacity];
        int redoHead, redoCount, redone;
        bool redoAll, redoAllDone, settleCompiling;
        float settleFrom, doorReadyMs = -1f;
        string doorNote = "";
        // H7: the door part capped (TwinPromptReady set by the cap, doorReadyMs then), the cap in seconds, and when the door part
        // itself finished behind the prompt (-1: not yet).
        bool doorCapped;
        float doorCapS, doorDoneMs = -1f;
        readonly int[] lastFirst = new int[LastSlices], lastEnd = new int[LastSlices];
        int lastAt, lastCount;

        // The done test and the report.
        int v0 = -1, s0 = -1, lastV = -1, lastS = -1, stable, settleRenders, renderCount, frames, slices, unitsDrawn, tilesDrawn, restarts;
        bool traced;
        double msSum;
        float msMax;
        string stop = "stopped";

        // The close-up: its look made ahead (pieces still to make, calls so far) and the DOF prewarm frame of the settle (the
        // volume on the scratch layer, its renders, those with nothing compiling after them, the key last drawn, why not).
        bool ahead = true, dofTried;
        int aheadCalls, dofRenders, dofDrawn, dofKey;
        Volume dofVolume;
        string dofNote = "not reached";

        // The shared title budget (FrontRooms3DGame.TitleBudget): the piece this frame asked as (TwinDoor until the door part is
        // warm, TwinRest after), whether it was allowed (Spent reports it once), the allowance and its range; per part (0 the
        // door part, 1 the rest) the asks, refusals, refusals in a row, grants right after StarveFrames - 1 refusals in a row,
        // the broker's SpentBy summed and its largest frame. Arrays made once per run.
        FrontRooms3DGame.TitleBudget.Work askWork = FrontRooms3DGame.TitleBudget.Work.TwinDoor;
        bool allowedNow;
        float allowMs, allowLow = float.MaxValue, allowHigh;
        readonly int[] asks = new int[2], refusals = new int[2], refusedRun = new int[2], starved = new int[2];
        readonly float[] spentBy = new float[2], spentWorst = new float[2];

        public bool Gone { get; private set; }
        public bool BaselineReady => baselineCount >= BaselineFrames;
        public bool AheadPending => ahead;
        int ScratchMask => scratch >= 0 ? 1 << scratch : 0;

        public TwinRun(FrontRoomsMapWorld slot, Camera cam)
        {
            this.slot = slot;
            this.cam = cam;
            clock = Time.realtimeSinceStartup;
        }

        // ------------------------------------------------------------ P0: the twin, the pin, the poses, the lighting

        public bool Begin()
        {
            asset = UniversalRenderPipeline.asset;
            if (asset == null)
            {
                stop = "not run: no URP asset";
                return false;
            }
            FrontRoomsShaderPrewarm.BeginWatch();
            watching = true;
            v0 = FrontRoomsShaderPrewarm.WatchedVariantCount;
            s0 = FrontRoomsShaderPrewarm.WatchedStateCount;
            traced = v0 >= 0 && s0 >= 0;
            lastV = v0;
            lastS = s0;
            lodBias = Mathf.Max(.01f, QualitySettings.lodBias);
            maxLod = Mathf.Max(0, QualitySettings.maximumLODLevel);
            shadowDistance = asset.shadowDistance;
            scratch = PickScratch(0);
            MakePoses();
            MakeTwin();
            twinCamera = twin;
            // The twin stands in the slot from now on (its keyword lamp with it, 384 m from the title camera).
            FrontRoomsKeywordPin.PinTwin(twin);
            pinned = true;
            var s = FrontRooms3DGame.Slot;
            hasStation = s.Valid && s.map == slot && s.hasStation;
            ClearDeadRowsCamera();
            FrontRoomsMapWorld.WallRowsCamera = twin;
            rowsSet = true;
            slot.WarmLamps = true;
            lampsSet = true;
            lampsFrame = Time.frameCount;
            return true;
        }

        void MakeTwin()
        {
            twinGo = new GameObject(TwinName) { hideFlags = HideFlags.HideInHierarchy };
            twinGo.SetActive(false);
            twin = twinGo.AddComponent<Camera>();
            twin.enabled = false;
            twinData = twin.GetUniversalAdditionalCameraData();
            var spotGo = new GameObject(TwinSpotName) { hideFlags = HideFlags.HideInHierarchy };
            spotGo.transform.SetParent(twinGo.transform, false);
            spot = spotGo.AddComponent<Light>();
            spot.enabled = false;
            spot.type = LightType.Spot;
            spot.color = Color.black;
            spot.intensity = 1f;
            spot.range = 2f;
            spot.spotAngle = 90f;
            spot.innerSpotAngle = 67.5f;
            spot.shadows = LightShadows.Soft;
            spot.shadowStrength = 1f;
            spot.renderMode = LightRenderMode.ForcePixel;
            // URP's per-light tier (Light.shadowResolution is Built-In only and logs an error).
            spot.GetUniversalAdditionalLightData().additionalLightsShadowResolutionTier = UniversalAdditionalLightData.AdditionalLightsShadowResolutionTierLow;
            Configure();
            twinGo.SetActive(true);
        }

        // The game camera's settings on the twin (CopyFrom reads the game camera only; it also copies the transform, the layer
        // and the matrices, which are reset after it), its target, and the URP camera data. Again after a pipeline key change.
        void Configure()
        {
            twin.CopyFrom(cam);
            twin.enabled = false;
            twin.cameraType = CameraType.Game;
            twin.useOcclusionCulling = false;
            twin.rect = new Rect(0f, 0f, 1f, 1f);
            twinGo.tag = "Untagged";
            EnsureTarget();
            twin.targetTexture = rt;
            twin.ResetAspect();
            twin.ResetProjectionMatrix();
            twin.ResetWorldToCameraMatrix();
            twin.ResetCullingMatrix();
            twin.cullingMask = ScratchMask;
            SetTwinLayer();
            CopyCameraData(cam, twinData, asset);
            fov = twin.fieldOfView;
            near = twin.nearClipPlane;
            aspect = Mathf.Max(.1f, twin.aspect);
            tanHalf = Mathf.Max(1e-4f, Mathf.Tan(fov * .5f * Mathf.Deg2Rad));
            halfMin = Mathf.Min(fov * .5f * Mathf.Deg2Rad, Mathf.Atan(tanHalf * aspect));
            // Back into the slot at once (CopyFrom put it on the title camera's pose): between renders the twin and its lamp
            // stand where the title camera can never see them.
            twin.transform.SetPositionAndRotation(b1Eye, b1 >= 0 ? poses[b1].rot : Quaternion.LookRotation(doorForward));
        }

        void SetTwinLayer()
        {
            var layer = scratch >= 0 ? scratch : 0;
            twinGo.layer = layer;
            if (spot != null) spot.gameObject.layer = layer;
        }

        // What URP gives the game camera's intermediates: the colour format of MakeRenderTextureGraphicsFormat for a targetless
        // camera (UniversalRenderPipelineCore.cs:1477-1492, :1509-1531) and the asset's MSAA; depth DefaultFormat.DepthStencil.
        // A camera with a target takes its intermediates' format and samples from it (:1548-1621). PSO keys do not depend on size.
        void EnsureTarget()
        {
            var format = GameColorFormat(cam, asset);
            var msaa = cam.allowMSAA ? Mathf.Max(1, asset.msaaSampleCount) : 1;
            var height = TwinTargetHeight;
            var width = Mathf.Max(TwinMinWidth, Mathf.RoundToInt(height * Mathf.Max(.25f, cam.aspect)));
            if (rt != null && rtFormat == format && rtMsaa == msaa && rt.width == width && rt.height == height) return;
            if (rt != null)
            {
                if (twin != null && twin.targetTexture == rt) twin.targetTexture = null;
                if (twinTarget == rt) twinTarget = null;
                rt.Release();
                Object.Destroy(rt);
            }
            var desc = new RenderTextureDescriptor(width, height, format, SystemInfo.GetGraphicsFormat(DefaultFormat.DepthStencil))
            {
                msaaSamples = msaa,
                useMipMap = false,
                autoGenerateMips = false,
            };
            rt = new RenderTexture(desc) { name = TwinName, hideFlags = HideFlags.HideAndDontSave };
            rt.Create();
            rtFormat = format;
            rtMsaa = msaa;
            twinTarget = rt;
        }

        static GraphicsFormat GameColorFormat(Camera c, UniversalRenderPipelineAsset a)
        {
            if (c.allowHDR && a.supportsHDR)
            {
                if (!Graphics.preserveFramebufferAlpha && a.hdrColorBufferPrecision != HDRColorBufferPrecision._64Bits
                    && SystemInfo.IsFormatSupported(GraphicsFormat.B10G11R11_UFloatPack32, GraphicsFormatUsage.Blend))
                    return GraphicsFormat.B10G11R11_UFloatPack32;
                if (SystemInfo.IsFormatSupported(GraphicsFormat.R16G16B16A16_SFloat, GraphicsFormatUsage.Blend))
                    return GraphicsFormat.R16G16B16A16_SFloat;
                return SystemInfo.GetGraphicsFormat(DefaultFormat.HDR);
            }
            return SystemInfo.GetGraphicsFormat(DefaultFormat.LDR);
        }

        // The game camera's URP data (FrontRoomsPostStack.ConfigureCamera), field by field: no camera stack (an overlay would draw
        // the HUD), no FrontRoomsGlassRTCamera (it would start native trace state for a second camera); the volume trigger is the
        // twin itself, so zone volumes blend where it stands.
        static void CopyCameraData(Camera from, UniversalAdditionalCameraData to, UniversalRenderPipelineAsset a)
        {
            if (to == null || !from.TryGetComponent(out UniversalAdditionalCameraData gd)) return;
            to.renderType = CameraRenderType.Base;
            var index = RendererIndex(a, gd.scriptableRenderer);
            if (index >= 0) to.SetRenderer(index);
            to.renderPostProcessing = gd.renderPostProcessing;
            to.antialiasing = gd.antialiasing;
            to.antialiasingQuality = gd.antialiasingQuality;
            to.taaSettings = gd.taaSettings;
            to.stopNaN = gd.stopNaN;
            to.dithering = gd.dithering;
            to.renderShadows = gd.renderShadows;
            to.requiresDepthOption = gd.requiresDepthOption;
            to.requiresColorOption = gd.requiresColorOption;
            to.volumeLayerMask = gd.volumeLayerMask;
            to.volumeTrigger = null;
            to.allowHDROutput = gd.allowHDROutput;
            to.allowXRRendering = false;
        }

        static int RendererIndex(UniversalRenderPipelineAsset a, ScriptableRenderer renderer)
        {
            if (a == null || renderer == null) return -1;
            var list = a.rendererDataList;
            for (var i = 0; i < list.Length; i++)
                if (list[i] != null && a.GetRenderer(i) == renderer) return i;
            return -1;
        }

        static int PickScratch(int used)
        {
            if (FreeLayer(ScratchLayer, used)) return ScratchLayer;
            for (var i = 0; i < ScratchFallbacks.Length; i++)
                if (FreeLayer(ScratchFallbacks[i], used)) return ScratchFallbacks[i];
            return -1;
        }

        static bool FreeLayer(int layer, int used) => (used & (1 << layer)) == 0 && string.IsNullOrEmpty(LayerMask.LayerToName(layer));

        // The tour's poses (BuildPoses, each through Resolve; skipped ones dropped) in plan order: B1, the reception, the start
        // route's other poses (these three sections are the door part, R10), then W2 and B17 (the rest).
        void MakePoses()
        {
            officeState = 0;
            var all = new List<Pose>(160);
            BuildPoses(slot, Vector3.zero, Quaternion.identity, cam.farClipPlane, false, all);
            var s = FrontRooms3DGame.Slot;
            var valid = s.Valid && s.map == slot;
            doorPoint = valid ? s.doorPoint : slot.transform.position;
            doorForward = valid ? s.doorForward : Vector3.forward;
            floorY = valid ? passFloorY : doorPoint.y;
            for (var section = 0; section < 4; section++)
                for (var i = 0; i < all.Count; i++)
                {
                    if (Section(all[i].name) != section) continue;
                    var p = Resolve(slot, all[i]);
                    if (p.skip) continue;
                    poses.Add(p);
                    if (section < 3) doorPoses = poses.Count;
                }
            for (var i = 0; i < poses.Count; i++)
            {
                var name = poses[i].name;
                if (b1 < 0 && name == B1Name) b1 = i;
                if (!IsView(name)) continue;
                views.Add(i);
                if (i < doorPoses) doorViews++;
            }
            b1Eye = b1 >= 0 ? poses[b1].eye : doorPoint + new Vector3(0f, ModuleUnits.PlayerEye, 0f) + doorForward * .5f;
            if (poses.Count == 0)
                Debug.Log("[FrontRooms] WARM - the twin found no poses (FrontRooms3DGame.Slot is not this slot): framing only, no door-first order, no views");
        }

        static int Section(string name)
        {
            if (name == B1Name) return 0;
            if (Starts(name, "B4 ") || Starts(name, "B5 ") || Starts(name, "B6 ") || Starts(name, "B7 ") || Starts(name, "B8 ")
                || Starts(name, "B9 ") || Starts(name, "B10 ") || Starts(name, "B11 ") || Starts(name, "B12 ")) return 1;
            return Starts(name, "W2 ") || Starts(name, "B17 ") ? 3 : 2;
        }

        static bool IsView(string name)
        {
            return name == B1Name || Starts(name, "B4 ") || Starts(name, "B5 ") || Starts(name, "B6 ") || Starts(name, "B7 ")
                || Starts(name, "B8 ") || Starts(name, "B9 ") || Starts(name, "B12 ") || Starts(name, "B15 ") || Starts(name, "B16 ")
                || Starts(name, "B17 ");
        }

        static bool Starts(string name, string prefix) => name != null && name.StartsWith(prefix, System.StringComparison.Ordinal);

        // ------------------------------------------------------------ every frame

        public void Tick()
        {
            frames++;
            if (slot == null || cam == null || twin == null)
            {
                Gone = true;
                if (stop == "stopped") stop = "stopped: the slot, the game camera or the twin went";
                return;
            }
            var dt = Time.unscaledDeltaTime * 1000f;
            // The last frame's title time (R4): the end of its last render context that was not the twin's, minus its start,
            // minus the twin's own ms in it.
            var startLast = frameStart;
            var twinLast = frameMs;
            frameStart = Time.unscaledTimeAsDouble;
            frameMs = 0f;
            if (startLast > 0d && contextEndFrame == Time.frameCount - 1) NoteTitle((float)((contextEnd - startLast) * 1000d) - twinLast);
            overPrev = overNow;
            overNow = dt - period;
            var hadRender = renderedLast;
            renderedLast = false;
            if (hadRender) Observe();
            else if (sampling && baselineCount < baseline.Length) baseline[baselineCount++] = dt;
            if (!sampling) Adapt();
            if (twinRestart)
            {
                twinRestart = false;
                Restart();
            }
            // H7: the door part's hold on the prompt capped (a handheld player with no shader collection, or DoorCapForTools).
            if (part == 0 && !TwinPromptReady && DoorCapOn && Time.realtimeSinceStartup - clock > DoorCapSeconds) CapDoor();
            allowedNow = false;
        }

        // H7: the door part held the prompt for DoorCapSeconds: TwinPromptReady now, so the prompt may show; the door part's rest
        // runs on behind it, asking as TwinRest (Ask keys on TwinPromptReady), and TwinDoor keeps no reservation from this frame
        // (as Spent idles it for a finished door part). DoorReady logs when the door part itself finishes, then the rest begins.
        void CapDoor()
        {
            TwinPromptReady = true;
            doorCapped = true;
            doorCapS = DoorCapSeconds;
            doorReadyMs = (Time.realtimeSinceStartup - clock) * 1000f;
            FrontRooms3DGame.TitleBudget.Idle(FrontRooms3DGame.TitleBudget.Work.TwinDoor);
            var name = FrontRoomsShaderPrewarm.CollectionName;
            var budget = new StringBuilder(160);
            AppendBudget(budget, 0);
            Debug.Log("[FrontRooms] WARM - door part capped at " + doorCapS.ToString("0.#") + " s ("
                + (DoorCapForTools > 0f ? "DoorCapForTools" : "handheld, no " + (string.IsNullOrEmpty(name) ? "shader" : name) + " collection")
                + "): the prompt may show; the door part's rest runs on behind it (TwinRest). So far " + doorReadyMs.ToString("0")
                + " ms, the door part at its " + (!planDone ? "plan" : phase == PSlices ? "slices" : phase == PViews ? "views" : "settle")
                + " (" + unitsDrawn + " units, " + tilesDrawn + " tiles, " + renderCount + " renders); the shared title budget so far (TwinDoor, "
                + FrontRooms3DGame.TitleBudget.FrameMs.ToString("0.0") + " ms a frame): " + budget);
        }

        // The shared title budget, once a frame before the twin works (FrontRooms3DGame.TitleBudget.Allow): TwinDoor until the
        // door part is warm, TwinRest after; want this frame's B (the empty renders, the plan and the close-up's pieces 3 ms),
        // at least one render; false: refused, the twin does nothing this frame. Allowed: allowMs is at least one render.
        public bool Ask(float wantMs)
        {
            var p = TwinPromptReady ? 1 : 0;
            askWork = p == 0 ? FrontRooms3DGame.TitleBudget.Work.TwinDoor : FrontRooms3DGame.TitleBudget.Work.TwinRest;
            asks[p]++;
            var a = FrontRooms3DGame.TitleBudget.Allow(askWork, Mathf.Max(wantMs, TwinUnitMs), TwinUnitMs);
            if (a <= 0f)
            {
                allowedNow = false;
                refusals[p]++;
                refusedRun[p]++;
                return false;
            }
            if (refusedRun[p] >= FrontRooms3DGame.TitleBudget.StarveFrames - 1) starved[p]++;
            refusedRun[p] = 0;
            allowedNow = true;
            allowMs = a;
            if (a < allowLow) allowLow = a;
            if (a > allowHigh) allowHigh = a;
            return true;
        }

        // After an allowed frame's work: the twin's own ms this frame (frameMs) to the broker (Spend), once; the broker's SpentBy
        // summed per part. The door part done in this frame, TwinDoor goes idle at once (TwinRest from the next frame).
        public void Spent()
        {
            if (!allowedNow) return;
            allowedNow = false;
            var p = askWork == FrontRooms3DGame.TitleBudget.Work.TwinDoor ? 0 : 1;
            FrontRooms3DGame.TitleBudget.Spend(askWork, frameMs);
            var by = FrontRooms3DGame.TitleBudget.SpentBy(askWork);
            spentBy[p] += by;
            if (by > spentWorst[p]) spentWorst[p] = by;
            if (p == 0 && TwinPromptReady) FrontRooms3DGame.TitleBudget.Idle(FrontRooms3DGame.TitleBudget.Work.TwinDoor);
        }

        // The budget's counts of one part (0 the door part, 1 the rest), for the log lines.
        void AppendBudget(StringBuilder sb, int p)
        {
            sb.Append(asks[p]).Append(" asks, ").Append(refusals[p]).Append(" refused (").Append(starved[p]).Append(" granted right after ")
                .Append(FrontRooms3DGame.TitleBudget.StarveFrames - 1).Append(" refusals in a row), SpentBy ").Append(spentBy[p].ToString("0.0"))
                .Append(" ms (largest frame ").Append(spentWorst[p].ToString("0.0")).Append(" ms)");
        }

        // P0 and P1 keep the samples (their check comes with P); then the estimate rises at once and falls by a tenth a frame.
        void NoteTitle(float ms)
        {
            if (sampling)
            {
                if (titleCount < titleSamples.Length) titleSamples[titleCount++] = ms;
                return;
            }
            if (titleValid && ms > 0f && ms < 2f * period) titleEst = Mathf.Max(ms, .9f * titleEst);
        }

        // The time rule after each frame (R3, R4), over = this frame's dt - P (Metal builds pipelines on the render thread,
        // outside every Stopwatch): a cold frame is judged over the two frames after it; a hitch puts coldCap back to 1 and
        // cools 2 frames, a freeze adds an empty frame first; m, the AIMD budget and N halve over 4 ms and grow after two clean
        // frames.
        void Adapt()
        {
            var o = overNow;
            if (o > worstOver) worstOver = o;
            if (coldVerdictAt >= 0)
            {
                if (o >= ColdCleanMs) coldClean = false;
                if (frames >= coldVerdictAt)
                {
                    coldVerdictAt = -1;
                    if (!coldClean) coldRun = 0;
                    else if (++coldRun >= ColdClimbFrames)
                    {
                        coldRun = 0;
                        coldCap = Mathf.Min(coldCap * 2, Mathf.Max(1, n));
                        if (coldCap > coldCapMax) coldCapMax = coldCap;
                    }
                }
            }
            if (o > Mathf.Max(HitchMs, period * .5f))
            {
                coldCap = 1;
                coldRun = 0;
                cooldown = CooldownFrames;
                if (o > FreezeMs)
                {
                    freeze = true;
                    freezes++;
                }
            }
            if (o > OverHalveMs)
            {
                scale = Mathf.Max(.25f, scale * .5f);
                aimdMs = Mathf.Max(TwinBudgetMs, aimdMs * .5f);
                aimdClean = 0;
                n = Mathf.Max(1, n / 2);
                NoteN();
            }
            else if (Mathf.Max(o, overPrev) < OverCleanMs)
            {
                scale = Mathf.Min(1f, scale + .125f);
                if (++aimdClean >= 2)
                {
                    aimdClean = 0;
                    aimdMs = Mathf.Min(Ceiling, aimdMs + 1f);
                }
            }
        }

        void NoteN()
        {
            if (n < nLow) nLow = n;
            if (n > nHigh) nHigh = n;
        }

        // The last frame's twin renders, a frame later (the trace may count on the render thread): the done test's counters.
        void Observe()
        {
            if (phase == PSettle) settleRenders++;
            var nv = FrontRoomsShaderPrewarm.WatchedVariantCount;
            var ns = FrontRoomsShaderPrewarm.WatchedStateCount;
            if (nv < 0 || ns < 0)
            {
                lastV = nv;
                lastS = ns;
                return;
            }
            stable = nv > lastV || ns > lastS ? 0 : stable + 1;
            lastV = nv;
            lastS = ns;
        }

        void Restart()
        {
            if (!planDone)
            {
                Configure();
                Debug.Log("[FrontRooms] WARM - pipeline key changed before the twin's first slice: its camera data and target follow");
                return;
            }
            if (restarts >= MaxRestarts)
            {
                keyMoved = true;
                if (!restartsLogged)
                {
                    restartsLogged = true;
                    Debug.Log("[FrontRooms] WARM - pipeline key changed again: " + MaxRestarts + " restarts used, the twin finishes as it is");
                }
                return;
            }
            restarts++;
            Configure();
            // C is dropped (the collection was traced with other targets): its covered keys are cold again and the units kept
            // only for covered keys are drawn; nothing counts as drawn under the new key.
            System.Array.Clear(keyCovered, 0, keyCovered.Length);
            System.Array.Clear(keyDrawn, 0, keyDrawn.Length);
            System.Array.Clear(skipAt, 0, skipAt.Length);
            System.Array.Clear(doneAt, 0, doneAt.Length);
            EnterPart(0);
            gridFloor = 1;
            // No whole view before a view is measured under the new key (its first tiles are cold again).
            viewWholeMs = -1f;
            redoHead = 0;
            redoCount = 0;
            redoAll = false;
            redoAllDone = false;
            coldCap = 1;
            coldRun = 0;
            coldVerdictAt = -1;
            cooldown = 0;
            Debug.Log("[FrontRooms] WARM - pipeline key changed during the twin: its camera data and target again, then from the first unit ("
                + restarts + " of " + MaxRestarts + "; the shipped collection no longer counts as covering)");
        }

        // The part's order range and views (R10): 0 the door part, 1 the rest.
        void EnterPart(int which)
        {
            part = which;
            partStart = which == 0 ? 0 : doorEnd;
            partEnd = which == 0 ? doorEnd : orderCount;
            viewFrom = which == 0 ? 0 : doorViews;
            viewTo = which == 0 ? doorViews : views.Count;
            phase = PSlices;
            cursor = partStart;
            viewAt = viewFrom;
            tileAt = 0;
            viewStarted = false;
            viewHold = false;
            heldRedraw = false;
            stable = 0;
            settleRenders = 0;
            partRenders = 0;
        }

        // ------------------------------------------------------------ P0 renders

        // Nothing on the scratch layer: the twin's own states (its final pass into its target), and with floor its fixed cost.
        public void EmptyRender(bool floor)
        {
            var ms = EmptyRenderNow();
            frameMs += ms;
            if (floor) floorMs = ms;
        }

        float EmptyRenderNow()
        {
            watch.Restart();
            var eye = b1 >= 0 ? poses[b1].eye : b1Eye;
            var rot = b1 >= 0 ? poses[b1].rot : Quaternion.LookRotation(doorForward);
            twin.transform.SetPositionAndRotation(eye, rot);
            twin.farClipPlane = Mathf.Max(near + 1f, 10f);
            twin.cullingMask = ScratchMask;
            RenderNow();
            return (float)watch.Elapsed.TotalMilliseconds;
        }

        // One twin render. The Editor compiles its draws asynchronously (R1: EditorAsyncScope round the call, so every pass and
        // submit of it; FrontRoomsShaderPrewarm.EditorAsyncCamera only without the bridge). The title clock skips its render
        // context (twinRendering). In the door part's settle (P4) it also draws the close-up's DOF prewarm frame: the scratch
        // bit in the twin's volume mask for this render only, so the DOF volume on that layer blends into the twin's stack and
        // no other (the rest's settle only while it has not been drawn).
        void RenderNow()
        {
            var dofNow = phase == PSettle && dofVolume != null && twinData != null && (part == 0 || dofDrawn == 0);
            var mask = dofNow ? twinData.volumeLayerMask.value : 0;
            if (dofNow) twinData.volumeLayerMask = mask | ScratchMask;
            twinRendering = true;
            try
            {
#if UNITY_EDITOR
                var scope = EditorAsyncScope;
                if (scope != null)
                {
                    var was = scope(true);
                    try
                    {
                        twin.Render();
                    }
                    finally
                    {
                        scope(was);
                    }
                }
                else
                {
                    var prior = FrontRoomsShaderPrewarm.EditorAsyncCamera;
                    FrontRoomsShaderPrewarm.EditorAsyncCamera = twin;
                    try
                    {
                        twin.Render();
                    }
                    finally
                    {
                        if (FrontRoomsShaderPrewarm.EditorAsyncCamera == twin) FrontRoomsShaderPrewarm.EditorAsyncCamera = prior;
                    }
                }
#else
                twin.Render();
#endif
            }
            finally
            {
                twinRendering = false;
                if (dofNow) twinData.volumeLayerMask = mask;
            }
            renderedLast = true;
            renderCount++;
            rendersNow++;
            partRenders++;
            if (!dofNow) return;
            dofRenders++;
            // Drawn, not queued for a compile: nothing compiles after it (players always; the Editor once the Bokeh variants are in).
            if (FrontRoomsShaderPrewarm.AnythingCompiling) return;
            dofDrawn++;
            dofKey = FrontRoomsQuality.PipelineKey;
            FrontRoomsInspectLook.MarkPrewarmed(dofKey);
        }

        // ------------------------------------------------------------ the close-up's look and its DOF frame

        // The close-up's look made ahead on FrontRoomsInspect's behalf (its runner, profiles and volumes, one piece a call), so
        // the frame of Space makes none of it. They are the close-up's own objects and stay for the run, as MapRunStarted made
        // them: nothing of them is the twin's to restore. Timed into the frame's twin ms (the plan is done when this is called).
        public void Ahead()
        {
            if (!ahead) return;
            planWatch.Restart();
            AheadNow();
            frameMs += (float)planWatch.Elapsed.TotalMilliseconds;
        }

        void AheadNow()
        {
            if (!ahead) return;
            ahead = FrontRoomsInspect.PrepareLookStep() && ++aheadCalls < 8;
        }

        // The settle's DOF prewarm frame: its volume made once, at the first settle, on the final scratch layer (the plan may move
        // it), a child of the twin (it goes with it), and only where the game camera's volume mask cannot see that layer.
        void MakeDof()
        {
            if (dofTried) return;
            dofTried = true;
            if (!FrontRoomsInspectLook.DofSupported)
            {
                dofNote = "none on this platform";
                return;
            }
            if (FrontRoomsInspectLook.PrewarmedFor(FrontRoomsQuality.PipelineKey))
            {
                dofNote = "already drawn this session for this pipeline key";
                return;
            }
            if (scratch < 0)
            {
                dofNote = "not drawn: no free layer";
                return;
            }
            var gameMask = cam.TryGetComponent(out UniversalAdditionalCameraData gd) ? gd.volumeLayerMask.value : 1;
            if ((gameMask & ScratchMask) != 0)
            {
                dofNote = "not drawn: the game camera's volume mask holds layer " + scratch;
                return;
            }
            dofVolume = FrontRoomsInspectLook.MakeTwinDofVolume(scratch, twinGo.transform);
            dofNote = dofVolume != null ? "not drawn" : "not drawn: the close-up's DOF profile is not made";
        }

        // Where the twin does not run (a covered platform; TitleLoadingForTools 1): the DOF prewarm frame from one render of a
        // hidden camera of its own, made and destroyed in this call: the game camera's settings and URP data (CopyCameraData), a
        // target in the game's colour format and MSAA (the Bokeh passes take the camera colour's format at 1 sample: the game
        // camera's states), culling a free layer with nothing on it that also holds the DOF volume and joins its volume mask
        // alone; posed at the slot's door, 384 m from the title, with a 10 m far plane. Outside every render callback (a coroutine
        // step or a MapPrebuilt handler). The Editor scopes its compiles as the twin's (R1). Returns what happened, for the log;
        // the key is marked only for a frame really drawn.
        internal static string DrawDofOnce(Camera cam, FrontRoomsMapWorld slot)
        {
            var asset = UniversalRenderPipeline.asset;
            if (!FrontRoomsInspectLook.DofSupported) return "none on this platform";
            if (cam == null || asset == null) return "not drawn: no game camera or URP asset";
            if (FrontRoomsInspectLook.PrewarmedFor(FrontRoomsQuality.PipelineKey)) return "already drawn this session for this pipeline key";
            var layer = PickScratch(0);
            if (layer < 0) return "not drawn: no free layer";
            var gameMask = cam.TryGetComponent(out UniversalAdditionalCameraData gd) ? gd.volumeLayerMask.value : 1;
            if ((gameMask & (1 << layer)) != 0) return "not drawn: the game camera's volume mask holds layer " + layer;
            GameObject go = null;
            Camera c = null;
            RenderTexture target = null;
            try
            {
                go = new GameObject(TwinName + " DOF") { hideFlags = HideFlags.HideInHierarchy };
                go.SetActive(false);
                c = go.AddComponent<Camera>();
                c.CopyFrom(cam);
                c.enabled = false;
                c.cameraType = CameraType.Game;
                c.useOcclusionCulling = false;
                c.rect = new Rect(0f, 0f, 1f, 1f);
                go.tag = "Untagged";
                go.layer = layer;
                var format = GameColorFormat(cam, asset);
                var msaa = cam.allowMSAA ? Mathf.Max(1, asset.msaaSampleCount) : 1;
                var width = Mathf.Max(TwinMinWidth, Mathf.RoundToInt(TwinTargetHeight * Mathf.Max(.25f, cam.aspect)));
                var desc = new RenderTextureDescriptor(width, TwinTargetHeight, format, SystemInfo.GetGraphicsFormat(DefaultFormat.DepthStencil))
                {
                    msaaSamples = msaa,
                    useMipMap = false,
                    autoGenerateMips = false,
                };
                target = new RenderTexture(desc) { name = TwinName + " DOF", hideFlags = HideFlags.HideAndDontSave };
                target.Create();
                c.targetTexture = target;
                c.ResetAspect();
                c.ResetProjectionMatrix();
                c.ResetWorldToCameraMatrix();
                c.ResetCullingMatrix();
                c.cullingMask = 1 << layer;
                var data = c.GetUniversalAdditionalCameraData();
                CopyCameraData(cam, data, asset);
                data.volumeLayerMask = data.volumeLayerMask.value | (1 << layer);
                var s = FrontRooms3DGame.Slot;
                var valid = s.Valid && s.map == slot;
                var fwd = valid ? s.doorForward : Vector3.forward;
                var door = valid ? s.doorPoint : slot != null ? slot.transform.position : cam.transform.position;
                c.transform.SetPositionAndRotation(door + new Vector3(0f, ModuleUnits.PlayerEye, 0f) + fwd * .5f, Quaternion.LookRotation(fwd));
                c.farClipPlane = Mathf.Max(c.nearClipPlane + 1f, 10f);
                go.SetActive(true);
                if (FrontRoomsInspectLook.MakeTwinDofVolume(layer, go.transform) == null) return "not drawn: the close-up's DOF profile is not made";
#if UNITY_EDITOR
                var scope = EditorAsyncScope;
                var was = scope != null && scope(true);
                try
                {
                    c.Render();
                }
                finally
                {
                    if (scope != null) scope(was);
                }
#else
                c.Render();
#endif
                if (FrontRoomsShaderPrewarm.AnythingCompiling) return "rendered while something compiled (not counted: MapRunStarted draws it)";
                var key = FrontRoomsQuality.PipelineKey;
                FrontRoomsInspectLook.MarkPrewarmed(key);
                return "drawn by a hidden camera for pipeline key " + key;
            }
            finally
            {
                if (c != null) c.targetTexture = null;
                if (go != null) Object.Destroy(go);   // the DOF volume with it
                if (target != null)
                {
                    target.Release();
                    Object.Destroy(target);
                }
            }
        }

        // ------------------------------------------------------------ P1: the plan

        bool Over() => planWatch.Elapsed.TotalMilliseconds >= TwinBudgetMs;

        public bool PlanStep(IEnumerator plan)
        {
            planWatch.Restart();
            AheadNow();   // one piece of the close-up's look inside the same budget (Over reads this watch)
            var more = plan.MoveNext();
            frameMs += (float)planWatch.Elapsed.TotalMilliseconds;
            return more;
        }

        // Steps under the frame budget (it yields when over): candidates, LOD tables, poses x candidates, units, the shipped
        // collection's index, the order and the weights. GetComponentsInChildren, the collection's GetVariants and the sorts are
        // the steps that cannot be split.
        public IEnumerator Plan()
        {
            stateProps = new int[StatePropNames.Length];
            for (var i = 0; i < StatePropNames.Length; i++) stateProps[i] = Shader.PropertyToID(StatePropNames[i]);
            // 1. Candidates: drawn in play right now, on a layer the game camera draws, not reserved, no collider on a rigidbody
            //    (a layer change refilters its shape), at least one material. The rest is left to the views.
            slot.GetComponentsInChildren(true, found);
            var gameMask = cam.cullingMask;
            var used = 0;
            for (var i = 0; i < found.Count; i++)
            {
                if ((i & 31) == 31 && Over()) yield return null;
                var r = found[i];
                if (r == null) continue;
                var go = r.gameObject;
                var bit = 1 << go.layer;
                used |= bit;
                if ((gameMask & bit) == 0) continue;
                if (!r.enabled || !go.activeInHierarchy || r.forceRenderingOff || (ReservedLayers & bit) != 0 || HasBody(go))
                {
                    leftOut++;
                    continue;
                }
                AddCandidate(r);
            }
            var pick = PickScratch(used);
            if (pick != scratch || pick < 0)
            {
                Debug.Log("[FrontRooms] WARM - the twin's scratch layer " + ScratchLayer + " is named or used under the slot: "
                    + (pick >= 0 ? "layer " + pick : "no free layer (23, 22, 21, 20, 26, 25), so no slices: the views only"));
                scratch = pick;
                SetTwinLayer();
                twin.cullingMask = ScratchMask;
            }
            // 2. LOD tables.
            slot.GetComponentsInChildren(true, foundGroups);
            for (var i = 0; i < foundGroups.Count; i++)
            {
                if ((i & 7) == 7 && Over()) yield return null;
                AddGroup(foundGroups[i], gameMask);
            }
            planned = new bool[levels.Count * 2];
            // 2b. (Editor) The slot's textures ahead of step 3. FamilyOf there touches every slot material's properties
            //     (enabledKeywords, renderQueue, HasFloat), and the Editor reads a material's textures from their files the
            //     first time its properties are touched: synchronously, inside the plan's slices (tech_art's final_1 / final_2
            //     of 12-05: frames 325-339 and 351-361, 275 / 150 ms in all, up to 65 ms a frame). So they are asked for here
            //     asynchronously (FrontRoomsFirstDrawTextures, as the title's first draws), and the plan waits, a slice that
            //     spends nothing a frame, until they are read or a second has passed. Players read a resource's textures with
            //     it: Requested is 0 there and nothing waits.
#if UNITY_EDITOR
            planTextures = new FrontRoomsFirstDrawTextures();
            planTextures.Add(slot.gameObject);
            var texturesBy = Time.realtimeSinceStartup + 1f;
            while (planTextures.CountDone() < planTextures.Requested && Time.realtimeSinceStartup < texturesBy) yield return null;
#endif
            // 3. Each pose's frustum (the game camera's FOV and aspect), then the renderers and groups over the poses in order.
            MakePlanes();
            for (var c = 0; c < cands.Count; c++)
            {
                if ((c & 15) == 15 && Over()) yield return null;
                if (cands[c].group < 0) AssignRenderer(c);
            }
            for (var p = 0; p < poses.Count; p++)
                for (var g = 0; g < groups.Count; g++)
                {
                    if ((g & 15) == 15 && Over()) yield return null;
                    AssignGroup(g, p);
                }
            // 4. LOD levels no pose met (completion) and cross-fade bands (rungs), at computed distances.
            for (var g = 0; g < groups.Count; g++)
            {
                if ((g & 15) == 15 && Over()) yield return null;
                AddDistanceUnits(g);
            }
            // 5. The shipped collection's index (C, R2): the asset FrontRoomsShaderPrewarm.Boot loaded (Resources.Load returns it:
            //    no IO). Its own warm-up reads it on job threads at boot, so wait for that (in the probes it ended seconds
            //    before the twin; 120 frames at most). Players with a collection skip the twin (SkipWhenCollection): in practice
            //    the Editor, and TwinForTools 1.
            if (FrontRoomsShaderPrewarm.HasCollection)
            {
                for (var w = 0; w < 120 && FrontRoomsShaderPrewarm.Warming; w++) yield return null;
                var gsc = FrontRoomsShaderPrewarm.Warming ? null
                    : Resources.Load<GraphicsStateCollection>(FrontRoomsShaderPrewarm.ResourcesFolder + "/" + FrontRoomsShaderPrewarm.CollectionName);
                if (gsc != null)
                {
                    lightMode = new ShaderTagId("LightMode");
                    if (Over()) yield return null;
                    var variants = new List<GraphicsStateCollection.ShaderVariant>(Mathf.Max(16, gsc.variantCount));
                    gsc.GetVariants(variants);
                    var states = new List<GraphicsStateCollection.GraphicsState>(16);
                    for (var i = 0; i < variants.Count; i++)
                    {
                        if ((i & 15) == 15 && Over()) yield return null;
                        IndexVariant(gsc, variants[i], states);
                    }
                    cReady = covered.Count > 0;
                    cNote = FrontRoomsShaderPrewarm.CollectionName + " (" + cVariants + " variants, " + cStates + " states)";
                }
                else cNote = FrontRoomsShaderPrewarm.Warming ? "not used: its warm-up still ran" : "not used: not loaded";
            }
            // 6. Framing in 9 m cells (R6): a cell's rank by its centre's distance from the door, then a unit's own distance, so a
            //    cell's units are contiguous and an 8 m slice holds a cell instead of one or two units on a ring round the door.
            if (Over()) yield return null;
            var cellOf = new Dictionary<long, int>(256);
            var cellDist = new List<float>(256);
            var unitCell = new int[units.Count];
            for (var i = 0; i < units.Count; i++)
            {
                if ((i & 255) == 255 && Over()) yield return null;
                unitCell[i] = -1;
                var u = units[i];
                if (u.kind != KFraming) continue;
                var centre = cands[u.rend].b.center;
                var x = Mathf.FloorToInt(centre.x / FramingCell);
                var y = Mathf.FloorToInt(centre.y / FramingCell);
                var z = Mathf.FloorToInt(centre.z / FramingCell);
                var id = ((long)(x & 0x1fffff) << 42) | ((long)(y & 0x1fffff) << 21) | (long)(z & 0x1fffff);
                if (!cellOf.TryGetValue(id, out var cell))
                {
                    cell = cellDist.Count;
                    cellOf[id] = cell;
                    cellDist.Add(Vector3.Distance(doorPoint, new Vector3(x + .5f, y + .5f, z + .5f) * FramingCell));
                }
                unitCell[i] = cell;
            }
            if (cellDist.Count > 0)
            {
                var dist = cellDist.ToArray();
                var byDist = new int[dist.Length];
                for (var i = 0; i < byDist.Length; i++) byDist[i] = i;
                System.Array.Sort(dist, byDist);
                var rank = new int[byDist.Length];
                for (var r = 0; r < byDist.Length; r++) rank[byDist[r]] = r;
                for (var i = 0; i < units.Count; i++)
                {
                    if ((i & 255) == 255 && Over()) yield return null;
                    if (unitCell[i] < 0) continue;
                    var u = units[i];
                    u.sort = 1e9 + rank[unitCell[i]] * 1e3 + Mathf.Min(Vector3.Distance(doorPoint, cands[u.rend].b.center), 999f);
                    units[i] = u;
                }
            }
            // 7. The order (B1's units by level then distance, the reception's, the start route's other poses', W2's and B17's,
            //    framing by cell, completion, rungs) and the weights (R7), one pass with the sets empty: a pipeline key counts when
            //    the collection does not cover it, a material or mesh only for the poses' units. Units adding none are dropped;
            //    units adding only covered pipeline keys are kept but done while C holds (a restart drops C).
            if (Over()) yield return null;
            var count = units.Count;
            var sortKeys = new double[count];
            var sortIdx = new int[count];
            for (var i = 0; i < count; i++)
            {
                sortKeys[i] = units[i].sort;
                sortIdx[i] = i;
            }
            System.Array.Sort(sortKeys, sortIdx);
            keys = new HashSet<UseKey>();
            farKeys = new HashSet<UseKey>();
            order = new int[count];
            var skip = new bool[count];
            for (var k = 0; k < count; k++)
            {
                if ((k & 31) == 31 && Over()) yield return null;
                var ui = sortIdx[k];
                var u = units[ui];
                Weigh(ref u, out var w, out var covW, out var far);
                if (w <= 0 && covW <= 0)
                {
                    unitKeys.RemoveRange(u.keyFirst, u.keyCount);
                    if (far) droppedBeyond++;
                    continue;
                }
                u.weight = w > 0 ? w : covW;
                units[ui] = u;
                if (w <= 0)
                {
                    skip[orderCount] = true;
                    keptCovered++;
                }
                if (u.kind == KView && u.pose < doorPoses) doorEnd = orderCount + 1;
                order[orderCount++] = ui;
                if (u.kind == KFraming) keptFraming++;
                else if (u.kind == KCompletion) keptCompletion++;
                else if (u.kind == KRung) keptRungs++;
            }
            keysPso = keyCov.Count;
            keyCovered = keyCov.ToArray();
            keyDrawn = new bool[keyCovered.Length];
            keyStamp = new int[keyCovered.Length];
            skipAt = new bool[orderCount];
            System.Array.Copy(skip, skipAt, orderCount);
            doneAt = new bool[orderCount];
            System.Array.Copy(skipAt, doneAt, orderCount);
            flipGos = new GameObject[TwinMaxKeys * Mathf.Max(1, maxFlips)];
            flipLayers = new int[flipGos.Length];
            fadeLods = new LODGroup[TwinMaxKeys];
            fadeWas = new bool[TwinMaxKeys];
            // What only the plan needed.
            found.Clear();
            foundGroups.Clear();
            candIndex.Clear();
            flipSet.Clear();
            attrCache.Clear();
            keys.Clear();
            farKeys.Clear();
            keyIndex.Clear();
            keyCov.Clear();
            keySeen.Clear();
            matFamily.Clear();
            familyIndex.Clear();
            families.Clear();
            covered.Clear();
            passLocals.Clear();
            coveredShaders.Clear();
            passTables.Clear();
            planDone = true;
        }

        static bool HasBody(GameObject go) => go.TryGetComponent(out Collider col) && col.attachedRigidbody != null;

        void AddCandidate(Renderer r)
        {
            r.GetSharedMaterials(matScratch);
            Mesh mesh = null;
            int attr, sub;
            var skinned = false;
            if (r is MeshRenderer)
            {
                if (!r.TryGetComponent(out MeshFilter filter) || filter.sharedMesh == null) return;
                mesh = filter.sharedMesh;
                attr = AttrOf(mesh);
                sub = mesh.subMeshCount;
            }
            else if (r is SkinnedMeshRenderer skinnedRenderer)
            {
                mesh = skinnedRenderer.sharedMesh;
                if (mesh == null) return;
                attr = AttrOf(mesh);
                skinned = true;
                sub = mesh.subMeshCount;
            }
            else
            {
                // No mesh of their own (lines, trails, sprites, ...): a fixed negative code per renderer type, no mesh key.
                attr = -1 - (r.GetType().GetHashCode() & 0x0fffffff);
                sub = matScratch.Count;
            }
            // Every slot Unity draws: a mesh renderer with more materials than submeshes draws each extra one on its last submesh
            // (L11's desktop lens: the shared Surface lens, then the depth lens on the same mesh; A111), so those are warmed too.
            var count = mesh != null && sub > 0 ? matScratch.Count : Mathf.Min(sub, matScratch.Count);
            var first = mats.Count;
            var any = false;
            for (var j = 0; j < count; j++)
            {
                var m = matScratch[j];
                mats.Add(m);
                if (m != null) any = true;
            }
            if (!any)
            {
                mats.RemoveRange(first, count);
                return;
            }
            candIndex[r] = cands.Count;
            cands.Add(new TwinCand
            {
                r = r,
                b = r.bounds,
                casts = r.shadowCastingMode != ShadowCastingMode.Off,
                skinned = skinned,
                group = -1,
                matFirst = first,
                matCount = count,
                attr = attr,
                mesh = mesh,
            });
        }

        // A mesh's vertex layout (attribute, format, dimension, stream), hashed once per mesh; never negative (negative codes
        // are the meshless renderers'). A collection state's layout hashes the same way (StateSig).
        int AttrOf(Mesh mesh)
        {
            if (attrCache.TryGetValue(mesh, out var cached)) return cached;
            var h = AttrStart;
            var attributes = mesh.vertexAttributeCount;
            for (var i = 0; i < attributes; i++) h = AttrStep(h, mesh.GetVertexAttribute(i));
            h &= AttrMask;
            attrCache[mesh] = h;
            return h;
        }

        static int AttrStep(int h, VertexAttributeDescriptor a)
        {
            unchecked
            {
                h = h * 31 + (int)a.attribute;
                h = h * 31 + (int)a.format;
                h = h * 31 + a.dimension;
                h = h * 31 + a.stream;
            }
            return h;
        }

        static int SlotSigOf(int attr, int topology)
        {
            unchecked
            {
                return (attr * 31 + topology) & AttrMask;
            }
        }

        // A material slot's layout key: the mesh's attributes and that submesh's topology (a skinned mesh carries bit 29, which
        // no collection state has: its drawn layout is the skinning output's); meshless renderers keep their negative code.
        int SlotSig(TwinCand c, int j)
        {
            if (c.attr < 0 || c.mesh == null) return c.attr;
            var subs = c.mesh.subMeshCount;
            var topology = subs > 0 ? (int)c.mesh.GetTopology(Mathf.Min(j, subs - 1)) : 0;
            return SlotSigOf(c.attr, topology) | (c.skinned ? SkinnedBit : 0);
        }

        // A LOD group once: its levels (at most 8), their candidate renderers, the renderers its units flip (every level's, on a
        // layer the game camera draws, not reserved, no collider on a rigidbody), its union bounds, Unity's world size and
        // reference point. A renderer in a group is never a renderer unit.
        void AddGroup(LODGroup lod, int gameMask)
        {
            if (lod == null || !lod.enabled || !lod.gameObject.activeInHierarchy) return;
            var lods = lod.GetLODs();
            if (lods == null || lods.Length == 0) return;
            var gi = groups.Count;
            var t = lod.transform;
            var scale3 = t.lossyScale;
            var g = new TwinGroup
            {
                lod = lod,
                refPoint = t.TransformPoint(lod.localReferencePoint),
                size = lod.size * Mathf.Max(Mathf.Abs(scale3.x), Mathf.Max(Mathf.Abs(scale3.y), Mathf.Abs(scale3.z))),
                fade = lod.fadeMode == LODFadeMode.CrossFade,
                levelFirst = levels.Count,
                flipFirst = flips.Count,
            };
            var hasBounds = false;
            flipSet.Clear();
            var count = Mathf.Min(lods.Length, MaxLevels);
            for (var i = 0; i < count; i++)
            {
                var lv = new TwinLevel { h = lods[i].screenRelativeTransitionHeight, w = lods[i].fadeTransitionWidth, rendFirst = levelRends.Count };
                var rs = lods[i].renderers;
                if (rs != null)
                    for (var k = 0; k < rs.Length; k++)
                    {
                        var r = rs[k];
                        if (r == null) continue;
                        if (candIndex.TryGetValue(r, out var c))
                        {
                            levelRends.Add(c);
                            var cd = cands[c];
                            if (cd.group < 0)
                            {
                                cd.group = gi;
                                cands[c] = cd;
                            }
                            if (cd.casts) g.casts = true;
                        }
                        if (!flipSet.Add(r)) continue;
                        var go = r.gameObject;
                        var bit = 1 << go.layer;
                        if ((gameMask & bit) == 0 || (ReservedLayers & bit) != 0 || HasBody(go)) continue;
                        flips.Add(r);
                        if (hasBounds) g.b.Encapsulate(r.bounds);
                        else
                        {
                            g.b = r.bounds;
                            hasBounds = true;
                        }
                    }
                lv.rendCount = levelRends.Count - lv.rendFirst;
                levels.Add(lv);
            }
            g.levelCount = count;
            g.flipCount = flips.Count - g.flipFirst;
            if (!hasBounds) g.b = new Bounds(g.refPoint, Vector3.zero);
            if (g.flipCount > maxFlips) maxFlips = g.flipCount;
            groups.Add(g);
        }

        void MakePlanes()
        {
            planes = new Vector4[poses.Count * 6];
            var tmp = new Plane[6];
            var flip = Matrix4x4.Scale(new Vector3(1f, 1f, -1f));
            for (var p = 0; p < poses.Count; p++)
            {
                var pose = poses[p];
                var view = flip * Matrix4x4.TRS(pose.eye, pose.rot, Vector3.one).inverse;
                var proj = Matrix4x4.Perspective(fov, aspect, near, Mathf.Max(near + .01f, pose.far));
                GeometryUtility.CalculateFrustumPlanes(proj * view, tmp);
                for (var k = 0; k < 6; k++)
                {
                    var nrm = tmp[k].normal;
                    planes[p * 6 + k] = new Vector4(nrm.x, nrm.y, nrm.z, tmp[k].distance);
                }
            }
        }

        bool InFrustum(int p, Bounds b)
        {
            var c = b.center;
            var e = b.extents;
            for (var k = 0; k < 6; k++)
            {
                var pl = planes[p * 6 + k];
                var reach = e.x * Mathf.Abs(pl.x) + e.y * Mathf.Abs(pl.y) + e.z * Mathf.Abs(pl.z);
                if (pl.x * c.x + pl.y * c.y + pl.z * c.z + pl.w + reach < 0f) return false;
            }
            return true;
        }

        // A caster beyond 0.9 x the shadow distance of a pose's eye is not taken there (URP culls casters past it).
        bool CasterTooFar(bool casts, Vector3 eye, Bounds b) => casts && Vector3.Distance(eye, b.center) + b.extents.magnitude > ShadowReach * shadowDistance;

        void AssignRenderer(int ci)
        {
            var cd = cands[ci];
            for (var p = 0; p < poses.Count; p++)
            {
                if (!InFrustum(p, cd.b)) continue;
                var eye = poses[p].eye;
                if (CasterTooFar(cd.casts, eye, cd.b)) continue;
                units.Add(new TwinUnit { kind = KView, pose = p, rend = ci, group = -1, sort = p * 1e4 + Mathf.Min(Vector3.Distance(eye, cd.b.center), 999f) });
                return;
            }
            // Framing: its sort key is set by cell in the plan's step 6.
            units.Add(new TwinUnit { kind = KFraming, pose = -1, rend = ci, group = -1, sort = 1e9 });
        }

        void AssignGroup(int gi, int p)
        {
            var g = groups[gi];
            if (g.flipCount == 0 || !InFrustum(p, g.b)) return;
            var eye = poses[p].eye;
            if (CasterTooFar(g.casts, eye, g.b)) return;
            if (!Predict(g, Vector3.Distance(eye, g.refPoint), out var level, out var fade)) return;
            var at = (g.levelFirst + level) * 2 + (fade ? 1 : 0);
            if (planned[at]) return;
            planned[at] = true;
            units.Add(new TwinUnit
            {
                kind = KView, pose = p, rend = -1, group = gi, level = level, fade = fade,
                sort = p * 1e4 + level * 1e3 + Mathf.Min(Vector3.Distance(eye, g.b.center), 999f),
            });
        }

        // Unity's LOD rule (as the LODGroup editor computes it): rel = 0.5 x worldSize / ((distance / lodBias) x tan(fov / 2));
        // the first level whose height rel reaches, none: culled; QualitySettings.maximumLODLevel as a floor. In the cross-fade
        // band (fadeMode CrossFade, rel < h + w x (upper - h)) with animateCrossFading off, as the slice sets it: both levels.
        bool Predict(TwinGroup g, float distance, out int level, out bool fade)
        {
            level = -1;
            fade = false;
            var rel = .5f * g.size / (Mathf.Max(1e-4f, distance / lodBias) * tanHalf);
            for (var i = 0; i < g.levelCount; i++)
                if (rel >= levels[g.levelFirst + i].h)
                {
                    level = i;
                    break;
                }
            if (level < 0) return false;
            if (level < maxLod)
            {
                level = Mathf.Min(maxLod, g.levelCount - 1);
                return true;
            }
            if (g.fade)
            {
                var lv = levels[g.levelFirst + level];
                var upper = level == 0 ? 1f : levels[g.levelFirst + level - 1].h;
                fade = lv.w > 0f && rel < lv.h + lv.w * (upper - lv.h);
            }
            return true;
        }

        void AddDistanceUnits(int gi)
        {
            var g = groups[gi];
            if (g.flipCount == 0) return;
            for (var i = Mathf.Min(maxLod, g.levelCount - 1); i < g.levelCount; i++)
            {
                var lv = levels[g.levelFirst + i];
                var upper = i == 0 ? 1f : levels[g.levelFirst + i - 1].h;
                var banded = g.fade && lv.w > 0f;
                var bandEnd = banded ? lv.h + lv.w * (upper - lv.h) : lv.h;
                var at = (g.levelFirst + i) * 2;
                if (!planned[at])
                {
                    // The middle of the level's plain part (level 0: max(1.5 h, 1.1 x its band end)).
                    var rel = i == 0 ? Mathf.Max(1.5f * lv.h, 1.1f * bandEnd) : .5f * (bandEnd + upper);
                    if (rel <= 1e-4f) rel = .5f;
                    planned[at] = true;
                    AddDistanceUnit(gi, i, false, rel, KCompletion);
                }
                if (banded && !planned[at + 1])
                {
                    planned[at + 1] = true;
                    AddDistanceUnit(gi, i, true, Mathf.Max(1e-4f, lv.h + .5f * lv.w * (upper - lv.h)), KRung);
                }
            }
        }

        // On the level line from the group's reference point toward the B1 eye, at the distance whose rel is wanted; at the
        // player's eye height when the distance allows; looking at the reference point.
        void AddDistanceUnit(int gi, int level, bool fade, float rel, byte kind)
        {
            var g = groups[gi];
            var d = Mathf.Max(near * 2f, .5f * g.size * lodBias / (rel * tanHalf));
            var dir = b1Eye - g.refPoint;
            dir.y = 0f;
            dir = dir.sqrMagnitude < 1e-4f ? -doorForward : dir.normalized;
            var eyeY = floorY + ModuleUnits.PlayerEye;
            var dy = eyeY - g.refPoint.y;
            Vector3 eye;
            if (d > Mathf.Abs(dy) + .01f)
            {
                eye = g.refPoint + dir * Mathf.Sqrt(d * d - dy * dy);
                eye.y = eyeY;
            }
            else eye = g.refPoint + dir * d;
            units.Add(new TwinUnit
            {
                kind = kind, pose = -1, rend = -1, group = gi, level = level, fade = fade,
                eye = eye, rot = LookAt(eye, g.refPoint), far = d + g.size + 1f,
                sort = (kind == KCompletion ? 2e9 : 3e9) + units.Count,
            });
        }

        // ------------------------------------------------------------ the weights (R2, R7)

        // A unit's keys: every pipeline key it touches goes into its range (unitKeys), and what it adds first counts: w the
        // pipeline keys the collection does not cover plus, for the poses' units, first materials and meshes; covW the pipeline
        // keys only the collection covers; far whether it brought a first material or mesh beyond the door's window (dropped).
        void Weigh(ref TwinUnit u, out int w, out int covW, out bool far)
        {
            w = 0;
            covW = 0;
            var farNew = 0;
            u.keyFirst = unitKeys.Count;
            var view = u.kind == KView;
            if (u.group < 0) KeysOf(u.rend, false, view, u.keyFirst, ref w, ref covW, ref farNew);
            else
            {
                var g = groups[u.group];
                LevelKeys(g, u.level, u.fade, view, u.keyFirst, ref w, ref covW, ref farNew);
                if (u.fade && u.level + 1 < g.levelCount) LevelKeys(g, u.level + 1, true, view, u.keyFirst, ref w, ref covW, ref farNew);
            }
            u.keyCount = unitKeys.Count - u.keyFirst;
            far = farNew > 0;
        }

        void LevelKeys(TwinGroup g, int level, bool fade, bool view, int from, ref int w, ref int covW, ref int farNew)
        {
            var lv = levels[g.levelFirst + level];
            for (var i = 0; i < lv.rendCount; i++) KeysOf(levelRends[lv.rendFirst + i], fade, view, from, ref w, ref covW, ref farNew);
        }

        void KeysOf(int ci, bool fade, bool view, int from, ref int w, ref int covW, ref int farNew)
        {
            var c = cands[ci];
            for (var j = 0; j < c.matCount; j++)
            {
                var m = mats[c.matFirst + j];
                if (m == null) continue;
                var mk = new UseKey(m, 0, 0);
                if (view)
                {
                    if (keys.Add(mk))
                    {
                        w++;
                        keysMat++;
                    }
                }
                else if (!keys.Contains(mk) && farKeys.Add(mk)) farNew++;
                var k = KeyOf(FamilyOf(m), SlotSig(c, j), c.casts, fade);
                AddUnitKey(from, k);
                if (keySeen[k]) continue;
                keySeen[k] = true;
                if (keyCov[k]) covW++;
                else w++;
            }
            if (c.mesh == null) return;
            var meshKey = new UseKey(c.mesh, 0, 2);
            if (view)
            {
                if (keys.Add(meshKey))
                {
                    w++;
                    keysMesh++;
                }
            }
            else if (!keys.Contains(meshKey) && farKeys.Add(meshKey)) farNew++;
        }

        void AddUnitKey(int from, int k)
        {
            for (var i = from; i < unitKeys.Count; i++)
                if (unitKeys[i] == k) return;
            unitKeys.Add(k);
        }

        // The dense index of a pipeline key; a new one is checked against C once.
        int KeyOf(int family, int sig, bool casts, bool fade)
        {
            var pk = new PsoKey(family, sig, (byte)((casts ? 1 : 0) | (fade ? 2 : 0)));
            if (keyIndex.TryGetValue(pk, out var index)) return index;
            index = keyCov.Count;
            keyIndex[pk] = index;
            var cov = cReady && Covered(family, sig, casts, fade);
            keyCov.Add(cov);
            keySeen.Add(false);
            if (cov) keysCovered++;
            return index;
        }

        // A material's family (R2), once per material: the shader by reference, a hash of its sorted keyword names, its render
        // queue and the state properties it has. The family keeps its first material and its non-overridable keyword names.
        int FamilyOf(Material m)
        {
            if (matFamily.TryGetValue(m, out var f)) return f;
            var shader = m.shader;
            var kws = m.enabledKeywords;
            nameScratch.Clear();
            localScratch.Clear();
            if (kws != null)
                for (var i = 0; i < kws.Length; i++)
                {
                    var name = kws[i].name;
                    if (string.IsNullOrEmpty(name)) continue;
                    nameScratch.Add(name);
                    if (!kws[i].isOverridable && name != FadeKeyword) localScratch.Add(name);
                }
            nameScratch.Sort(System.StringComparer.Ordinal);
            var h = FnvOffset;
            for (var i = 0; i < nameScratch.Count; i++) h = Fnv(h, nameScratch[i]);
            h = Fnv(h, m.renderQueue);
            for (var i = 0; i < stateProps.Length; i++)
            {
                var id = stateProps[i];
                if (m.HasFloat(id))
                {
                    h = Fnv(h, id);
                    h = Fnv(h, Mathf.RoundToInt(m.GetFloat(id) * 64f));
                }
                else if (m.HasInteger(id))
                {
                    h = Fnv(h, id);
                    h = Fnv(h, m.GetInteger(id));
                }
            }
            var sig = new FamilySig(shader, h);
            if (!familyIndex.TryGetValue(sig, out f))
            {
                f = families.Count;
                familyIndex[sig] = f;
                localScratch.Sort(System.StringComparer.Ordinal);
                families.Add(new Family { shader = shader, mat = m, locals = localScratch.ToArray() });
            }
            matFamily[m] = f;
            return f;
        }

        // One variant of the shipped collection into C: its shader pass, the names of its non-overridable keywords (what a
        // material sets: shader_feature_local / multi_compile_local), LOD_FADE_CROSSFADE among them, and each graphics state's
        // vertex layout and topology. Also the local keywords that shader pass holds at all (a material's other-pass match).
        void IndexVariant(GraphicsStateCollection gsc, GraphicsStateCollection.ShaderVariant v, List<GraphicsStateCollection.GraphicsState> states)
        {
            var shader = v.shader;
            if (shader == null) return;
            var pass = (int)v.passId.PassIndex;
            var key = new PassRef(shader, pass);
            if (!passLocals.TryGetValue(key, out var seen))
            {
                seen = new HashSet<string>();
                passLocals[key] = seen;
            }
            coveredShaders.Add(shader);
            nameScratch.Clear();
            var fade = false;
            var kws = v.keywords;
            if (kws != null)
                for (var k = 0; k < kws.Length; k++)
                {
                    var name = kws[k].name;
                    if (string.IsNullOrEmpty(name)) continue;
                    if (name == FadeKeyword)
                    {
                        fade = true;
                        continue;
                    }
                    if (kws[k].isOverridable) continue;
                    nameScratch.Add(name);
                    seen.Add(name);
                }
            nameScratch.Sort(System.StringComparer.Ordinal);
            var h = FnvOffset;
            for (var k = 0; k < nameScratch.Count; k++) h = Fnv(h, nameScratch[k]);
            states.Clear();
            gsc.GetGraphicsStatesForVariant(v, states);
            cVariants++;
            for (var s = 0; s < states.Count; s++)
            {
                covered.Add(new CovKey(shader, pass, h, fade, StateSig(states[s])));
                cStates++;
            }
        }

        static int StateSig(GraphicsStateCollection.GraphicsState st)
        {
            var h = AttrStart;
            var va = st.vertexAttributes;
            if (va != null)
                for (var i = 0; i < va.Length; i++) h = AttrStep(h, va[i]);
            return SlotSigOf(h & AttrMask, (int)st.topology);
        }

        // Covered by C (R2): the family's shader holds (its keywords, fade, the slot's layout) for every forward pass it draws,
        // for ShadowCaster when the unit casts, and for every other pass the collection holds for that shader (DepthNormals,
        // DepthOnly, MotionVectors, ...); a pass the material disabled is not drawn. A forward pass matches on all the
        // material's non-overridable keywords; another pass on those the collection holds for that shader pass (a pass
        // declares fewer: FrontRooms/Surface's ShadowCaster none).
        bool Covered(int family, int sig, bool casts, bool fade)
        {
            var fam = families[family];
            var shader = fam.shader;
            if (shader == null || fam.mat == null || sig < 0 || (sig & SkinnedBit) != 0 || !coveredShaders.Contains(shader)) return false;
            var table = Table(shader);
            var forward = false;
            for (var p = 0; p < table.kinds.Length; p++)
            {
                var kind = table.kinds[p];
                if (kind == PassShadow && !casts) continue;
                if (kind == PassOther && !passLocals.ContainsKey(new PassRef(shader, p))) continue;
                var name = table.names[p];
                if (name != null && !fam.mat.GetShaderPassEnabled(name)) continue;
                if (!covered.Contains(new CovKey(shader, p, MatSig(fam, p, kind == PassForward), fade, sig))) return false;
                if (kind == PassForward) forward = true;
            }
            return forward;
        }

        ulong MatSig(Family fam, int pass, bool forward)
        {
            HashSet<string> seen = null;
            if (!forward) passLocals.TryGetValue(new PassRef(fam.shader, pass), out seen);
            var h = FnvOffset;
            var locals = fam.locals;
            for (var i = 0; i < locals.Length; i++)
                if (forward || (seen != null && seen.Contains(locals[i]))) h = Fnv(h, locals[i]);
            return h;
        }

        PassTable Table(Shader shader)
        {
            if (passTables.TryGetValue(shader, out var table)) return table;
            var count = Mathf.Max(0, shader.passCount);
            table = new PassTable { kinds = new byte[count], names = new string[count] };
            for (var p = 0; p < count; p++)
            {
                var name = shader.FindPassTagValue(p, lightMode).name;
                if (string.IsNullOrEmpty(name)) name = null;
                table.names[p] = name;
                table.kinds[p] = name == null || name == "UniversalForward" || name == "UniversalForwardOnly" || name == "SRPDefaultUnlit" ? PassForward
                    : name == "ShadowCaster" ? PassShadow : PassOther;
            }
            passTables[shader] = table;
            return table;
        }

        static ulong Fnv(ulong h, string s)
        {
            unchecked
            {
                for (var i = 0; i < s.Length; i++)
                {
                    h ^= s[i];
                    h *= FnvPrime;
                }
                h ^= 0xff;
                h *= FnvPrime;
            }
            return h;
        }

        static ulong Fnv(ulong h, int v)
        {
            unchecked
            {
                for (var i = 0; i < 4; i++)
                {
                    h ^= (byte)(v >> (i * 8));
                    h *= FnvPrime;
                }
            }
            return h;
        }

        public void Planned()
        {
            sampling = false;
            if (baselineCount > 0)
            {
                System.Array.Sort(baseline, 0, baselineCount);
                baselineMs = baseline[baselineCount / 2];
            }
            period = Mathf.Clamp(baselineMs, PeriodMinMs, PeriodMaxMs);
            // The title clock is used only where both clocks agree over the plan's frames (R4): else AIMD.
            var good = 0;
            for (var i = 0; i < titleCount; i++)
                if (titleSamples[i] > 0f && titleSamples[i] < 2f * period) good++;
            titleValid = titleCount >= TitleMinSamples && good >= TitleValidShare * titleCount;
            titleEst = 0f;
            if (titleValid)
                for (var i = 0; i < titleCount; i++)
                {
                    var t = titleSamples[i];
                    if (t > 0f && t < 2f * period) titleEst = Mathf.Max(t, .9f * titleEst);
                }
            n = nLow = nHigh = TwinStartKeys;
            EnterPart(0);
            BudgetNow(false);
            Debug.Log("[FrontRooms] WARM - twin plan: " + cands.Count + " candidates (" + leftOut + " left to the views), " + groups.Count
                + " LOD groups, " + poses.Count + " poses (" + doorPoses + " in the door part), " + orderCount + " units kept of " + units.Count
                + " (door part " + doorEnd + ", framing " + keptFraming + ", LOD completion " + keptCompletion + ", rungs " + keptRungs
                + "; " + keptCovered + " only for covered keys, skipped while the collection counts; " + droppedBeyond
                + " dropped: only first materials or meshes beyond the door's window), keys mat/pso/mesh " + keysMat + "/" + keysPso + "/"
                + keysMesh + ", pipeline keys covered " + keysCovered + " (collection " + cNote + "), " + views.Count + " views ("
                + doorViews + " in the door part), scratch layer " + scratch + ", floor " + floorMs.ToString("0.00") + " ms, frame period "
                + period.ToString("0.0") + " ms, " + (titleValid ? "title " + titleEst.ToString("0.0") + " ms" : "no title clock (AIMD)")
                + ", budget " + budgetMs.ToString("0.0") + " ms");
        }

        // ------------------------------------------------------------ P2-P4

        public bool Step()
        {
            stepWatch.Restart();
            rendersNow = 0;
            coldKeysNow = 0;
            coldNow = false;
            try
            {
                return StepFrame();
            }
            finally
            {
                frameMs += (float)stepWatch.Elapsed.TotalMilliseconds;
                if (rendersNow > 0)
                {
                    framesRendered++;
                    if (rendersNow > rendersMax) rendersMax = rendersNow;
                }
                // What this frame took, to the shared title budget (only after an allowed frame).
                Spent();
            }
        }

        bool StepFrame()
        {
            if (freeze)
            {
                // One clean title frame after a stall over 50 ms (R3): nothing renders and nothing is asked; the cool-down follows.
                freeze = false;
                return true;
            }
            var cooling = cooldown > 0;
            if (cooling)
            {
                cooldown--;
                cooledFrames++;
            }
            BudgetNow(cooling);
            // The shared title budget: B wanted (at least one render). Refused, nothing renders this frame (a cool-down frame
            // still counts as one); allowed, this frame's renders fit min(B, the allowance), the first one always, as before.
            if (!Ask(budgetMs)) return true;
            if (allowMs < budgetMs) budgetMs = allowMs;
            while (true)
            {
                switch (phase)
                {
                    case PSlices:
                        if (!SliceStep(cooling)) return true;
                        break;
                    case PViews:
                        if (!ViewStep(cooling)) return true;
                        break;
                    default:
                        return Settle(cooling);
                }
            }
        }

        // B for this frame (R4): from the title's measured headroom, or AIMD without a title clock; halved while cooling.
        void BudgetNow(bool cooling)
        {
            float b;
            if (titleValid) b = Mathf.Clamp((period - titleEst - Mathf.Max(TwinMarginMs, TwinMarginShare * period)) * scale, TwinBudgetMs, Ceiling);
            else b = Mathf.Clamp(aimdMs, TwinBudgetMs, Ceiling);
            if (b < budgetLow) budgetLow = b;
            if (b > budgetHigh) budgetHigh = b;
            budgetMs = cooling ? b * .5f : b;
        }

        float Ceiling => Mathf.Max(TwinBudgetMs, Mathf.Min(TwinCeilingMs, TwinCeilingShare * period));

        float FrameMs() => (float)stepWatch.Elapsed.TotalMilliseconds;

        // May a cold render come now (R3)? It opens its frame (never while cooling, never before the last cold frame's verdict),
        // or joins a frame a cold render opened while the frame's cold keys stay within coldCap.
        bool ColdOk(bool cooling, int want)
        {
            if (cooling) return false;
            if (rendersNow == 0) return coldVerdictAt < 0;
            return coldNow && coldKeysNow + want <= coldCap;
        }

        // P2: a slice of the part, or the move to its views; false when this frame has no more room.
        bool SliceStep(bool cooling)
        {
            while (cursor < partEnd && doneAt[cursor]) cursor++;
            if (scratch < 0 || cursor >= partEnd)
            {
                phase = PViews;
                viewAt = viewFrom;
                tileAt = 0;
                viewStarted = false;
                return true;
            }
            if (rendersNow >= MaxRendersPerFrame) return false;
            if (UnitCold(cursor))
            {
                stamp++;
                var want = ColdKeys(cursor, false);
                if (ColdOk(cooling, want))
                {
                    BuildCursor(true, rendersNow == 0 ? coldCap : coldCap - coldKeysNow, out var coldKeys);
                    if (rendersNow > 0 && FrameMs() + Estimate(sliceLen) > budgetMs) return false;
                    var coldMs = RenderSlice();
                    AfterSlice(true, coldKeys, coldMs);
                    // At coldCap 1 a cold slice is the frame's only render.
                    return coldCap > 1;
                }
                // The cold unit waits (cooling, its verdict, or coldCap spent): warm units from the next 256 fill the frame.
                if (!BuildAhead()) return false;
            }
            else BuildCursor(false, 0, out _);
            if (rendersNow > 0 && FrameMs() + Estimate(sliceLen) > budgetMs) return false;
            var ms = RenderSlice();
            AfterSlice(false, 0, ms);
            return true;
        }

        // A unit is cold while one of its pipeline keys is neither drawn this run nor covered by the collection.
        bool UnitCold(int k)
        {
            var u = units[order[k]];
            var end = u.keyFirst + u.keyCount;
            for (var i = u.keyFirst; i < end; i++)
            {
                var key = unitKeys[i];
                if (!keyDrawn[key] && !keyCovered[key]) return true;
            }
            return false;
        }

        // The cold keys unit k would bring to the slice being built (keys stamped by it already excluded); commit stamps them.
        int ColdKeys(int k, bool commit)
        {
            var u = units[order[k]];
            var end = u.keyFirst + u.keyCount;
            var c = 0;
            for (var i = u.keyFirst; i < end; i++)
            {
                var key = unitKeys[i];
                if (keyDrawn[key] || keyCovered[key] || keyStamp[key] == stamp) continue;
                c++;
                if (commit) keyStamp[key] = stamp;
            }
            return c;
        }

        // A slice from the cursor (R3, R6): units in order while the kind and the pose hold (framing within an 8 m sphere, a
        // distance unit alone) and the weights fit N, at most 64. Warm: it skips done units and stops at a cold one. Cold: no
        // gap (the redo ring keeps it as a range), at most room cold keys (a unit bringing more is a slice of its own).
        void BuildCursor(bool cold, int room, out int coldKeys)
        {
            stamp++;
            sliceLen = 0;
            sliceContiguous = true;
            var first = cursor;
            var u = units[order[first]];
            sliceBuf[sliceLen++] = first;
            coldKeys = cold ? ColdKeys(first, true) : 0;
            if (u.kind == KCompletion || u.kind == KRung) return;
            if (cold && coldKeys > room) return;
            var sum = u.weight;
            var c = Vector3.zero;
            var r = 0f;
            if (u.kind == KFraming) SphereOf(order[first], out c, out r);
            var gap = false;
            for (var k = first + 1; k < partEnd && sliceLen < sliceBuf.Length; k++)
            {
                if (doneAt[k])
                {
                    if (cold) break;
                    gap = true;
                    continue;
                }
                var v = units[order[k]];
                if (v.kind != u.kind || sum + v.weight > n) break;
                if (u.kind == KView && v.pose != u.pose) break;
                var add = ColdKeys(k, false);
                if (!cold && add > 0) break;
                if (cold && coldKeys + add > room) break;
                if (u.kind == KFraming)
                {
                    SphereOf(order[k], out var c2, out var r2);
                    var mc = c;
                    var mr = r;
                    Merge(ref mc, ref mr, c2, r2);
                    if (mr > FramingRadius) break;
                    c = mc;
                    r = mr;
                }
                if (add > 0) ColdKeys(k, true);
                coldKeys += add;
                sum += v.weight;
                if (gap) sliceContiguous = false;
                sliceBuf[sliceLen++] = k;
            }
        }

        // The cursor's unit is cold and may not render now: one slice of warm units from the next 256 in order (R3), the same
        // kind and pose as the first found (framing within 8 m, a distance unit alone), the weights within N.
        bool BuildAhead()
        {
            sliceLen = 0;
            sliceContiguous = false;
            var limit = Mathf.Min(partEnd, cursor + 1 + LookAhead);
            var u = default(TwinUnit);
            var sum = 0;
            var c = Vector3.zero;
            var r = 0f;
            for (var k = cursor + 1; k < limit && sliceLen < sliceBuf.Length; k++)
            {
                if (doneAt[k] || UnitCold(k)) continue;
                var v = units[order[k]];
                if (sliceLen == 0)
                {
                    u = v;
                    sum = v.weight;
                    sliceBuf[sliceLen++] = k;
                    if (v.kind == KCompletion || v.kind == KRung) break;
                    if (v.kind == KFraming) SphereOf(order[k], out c, out r);
                    continue;
                }
                if (v.kind != u.kind || (u.kind == KView && v.pose != u.pose)) continue;
                if (sum + v.weight > n) break;
                if (u.kind == KFraming)
                {
                    SphereOf(order[k], out var c2, out var r2);
                    var mc = c;
                    var mr = r;
                    Merge(ref mc, ref mr, c2, r2);
                    if (mr > FramingRadius) continue;
                    c = mc;
                    r = mr;
                }
                sum += v.weight;
                sliceBuf[sliceLen++] = k;
            }
            return sliceLen > 0;
        }

        // After a slice: its units done; a cold one is paced (R3) and, drawn while the Editor compiled, goes to the redo ring
        // with its keys still cold (R8); a warm one marks its keys drawn and moves N against B (R6).
        void AfterSlice(bool cold, int coldKeys, float ms)
        {
            slices++;
            unitsDrawn += sliceLen;
            msSum += ms;
            if (ms > msMax) msMax = ms;
            for (var i = 0; i < sliceLen; i++) doneAt[sliceBuf[i]] = true;
            if (sliceContiguous)
            {
                lastFirst[lastAt] = sliceBuf[0];
                lastEnd[lastAt] = sliceBuf[0] + sliceLen;
                lastAt = (lastAt + 1) % LastSlices;
                if (lastCount < LastSlices) lastCount++;
            }
            if (cold)
            {
                NoteCold(coldKeys);
                coldSlices++;
                if (FrontRoomsShaderPrewarm.AnythingCompiling) AddRedo(sliceBuf[0], sliceBuf[0] + sliceLen);
                else MarkDrawn();
                return;
            }
            MarkDrawn();
            NoteWarm(ms, sliceLen);
            if (ms > budgetMs) n = Mathf.Max(1, n / 2);
            else if (ms < budgetMs * .5f && Mathf.Max(overNow, overPrev) < OverCleanMs) n = Mathf.Min(TwinMaxKeys, n * 2);
            NoteN();
        }

        void MarkDrawn()
        {
            for (var i = 0; i < sliceLen; i++)
            {
                var u = units[order[sliceBuf[i]]];
                var end = u.keyFirst + u.keyCount;
                for (var k = u.keyFirst; k < end; k++) keyDrawn[unitKeys[k]] = true;
            }
        }

        // A cold render this frame: its keys count against coldCap, and its verdict comes over the next two frames.
        void NoteCold(int keysBrought)
        {
            coldNow = true;
            coldKeysNow += Mathf.Max(1, keysBrought);
            coldVerdictAt = frames + 2;
            coldClean = true;
        }

        void NoteWarm(float ms, int count)
        {
            lastWarmMs1 = lastWarmMs0;
            lastWarmUnits1 = lastWarmUnits0;
            lastWarmMs0 = ms;
            lastWarmUnits0 = Mathf.Max(1, count);
        }

        // Every view tile, cold or warm (twin_meshes): the next tile's estimate (a cold first tile is the view's only measure so
        // far; its first uses make the estimate a little high, never low) and the view's sum toward its whole cost.
        void NoteTile(float ms)
        {
            lastTileMs1 = lastTileMs0;
            lastTileMs0 = ms;
            viewSumMs += ms;
            viewTiles++;
        }

        // The next warm slice's ms (R5): the larger of the last two warm renders, their part above the floor scaled by units.
        float Estimate(int count)
        {
            var e = Mathf.Max(0f, floorMs);
            if (lastWarmMs0 >= 0f) e = Mathf.Max(e, Scaled(lastWarmMs0, lastWarmUnits0, count));
            if (lastWarmMs1 >= 0f) e = Mathf.Max(e, Scaled(lastWarmMs1, lastWarmUnits1, count));
            return e;
        }

        float Scaled(float ms, int count, int next)
        {
            var f = Mathf.Max(0f, floorMs);
            return f + Mathf.Max(0f, ms - f) * next / Mathf.Max(1, count);
        }

        float TileEstimate() => Mathf.Max(Mathf.Max(0f, floorMs), Mathf.Max(lastTileMs0, lastTileMs1));

        void FillRange(int first, int end)
        {
            sliceLen = 0;
            sliceContiguous = true;
            for (var k = first; k < end && sliceLen < sliceBuf.Length; k++) sliceBuf[sliceLen++] = k;
        }

        Bounds UnitBounds(int ui)
        {
            var u = units[ui];
            return u.group >= 0 ? groups[u.group].b : cands[u.rend].b;
        }

        void SphereOf(int ui, out Vector3 c, out float r)
        {
            var b = UnitBounds(ui);
            c = b.center;
            r = b.extents.magnitude;
        }

        static void Merge(ref Vector3 c, ref float r, Vector3 c2, float r2)
        {
            var d = Vector3.Distance(c, c2);
            if (d + r2 <= r) return;
            if (d + r <= r2)
            {
                c = c2;
                r = r2;
                return;
            }
            var nr = (d + r + r2) * .5f;
            c += (c2 - c) * ((nr - r) / Mathf.Max(d, 1e-5f));
            r = nr;
        }

        void SlicePose(out Vector3 eye, out Quaternion rot, out float far)
        {
            var u = units[order[sliceBuf[0]]];
            if (u.kind == KView)
            {
                var p = poses[u.pose];
                eye = p.eye;
                rot = p.rot;
                far = p.far;
                return;
            }
            if (u.kind == KFraming)
            {
                // The slice's sphere seen from the door's side, whole in the smaller field of view.
                SphereOf(order[sliceBuf[0]], out var c, out var r);
                for (var i = 1; i < sliceLen; i++)
                {
                    SphereOf(order[sliceBuf[i]], out var c2, out var r2);
                    Merge(ref c, ref r, c2, r2);
                }
                var dir = c - b1Eye;
                dir.y = 0f;
                dir = dir.magnitude < .5f ? doorForward : dir.normalized;
                var dist = r / Mathf.Max(.05f, Mathf.Sin(halfMin)) + .3f;
                eye = c - dir * dist;
                eye.y = c.y;
                rot = LookAt(eye, c);
                far = dist + r + 1f;
                return;
            }
            eye = u.eye;
            rot = u.rot;
            far = u.far;
        }

        // One slice (sliceBuf): its renderers to the scratch layer (its groups' animated fade off), the twin posed and masked to
        // that layer, the spot on when it holds a caster, one render; everything back in the same call. Timed whole.
        float RenderSlice()
        {
            watch.Restart();
            SlicePose(out var eye, out var rot, out var far);
            var casts = false;
            try
            {
                for (var i = 0; i < sliceLen; i++)
                {
                    var u = units[order[sliceBuf[i]]];
                    if (u.group >= 0)
                    {
                        var g = groups[u.group];
                        for (var f = 0; f < g.flipCount; f++) Flip(flips[g.flipFirst + f]);
                        var lod = g.lod;
                        if (lod != null && fadeCount < fadeLods.Length && lod.animateCrossFading)
                        {
                            fadeLods[fadeCount] = lod;
                            fadeWas[fadeCount] = true;
                            fadeCount++;
                            lod.animateCrossFading = false;
                        }
                        if (g.casts) casts = true;
                    }
                    else
                    {
                        var cd = cands[u.rend];
                        Flip(cd.r);
                        if (cd.casts) casts = true;
                    }
                }
                twin.transform.SetPositionAndRotation(eye, rot);
                twin.farClipPlane = Mathf.Max(near + .1f, far);
                twin.cullingMask = ScratchMask;
                if (casts) SizeSpot(eye, rot);
                RenderNow();
            }
            finally
            {
                if (spot != null) spot.enabled = false;
                RestoreFades();
                RestoreFlips();
            }
            return (float)watch.Elapsed.TotalMilliseconds;
        }

        void Flip(Renderer r)
        {
            if (r == null || r.forceRenderingOff || flipCount >= flipGos.Length) return;
            var go = r.gameObject;
            flipGos[flipCount] = go;
            flipLayers[flipCount] = go.layer;
            flipCount++;
            go.layer = scratch;
        }

        void RestoreFlips()
        {
            for (var i = flipCount - 1; i >= 0; i--)
            {
                var go = flipGos[i];
                if (go != null) go.layer = flipLayers[i];
                flipGos[i] = null;
            }
            flipCount = 0;
        }

        void RestoreFades()
        {
            for (var i = fadeCount - 1; i >= 0; i--)
            {
                var lod = fadeLods[i];
                if (lod != null) lod.animateCrossFading = fadeWas[i];
                fadeLods[i] = null;
            }
            fadeCount = 0;
        }

        // The spot reaches the farthest unit corner (+1 m, at least 2 m) and opens to the widest corner angle (x 2 + 10 deg,
        // 30-170): every caster of the slice is inside its cone and range.
        void SizeSpot(Vector3 eye, Quaternion rot)
        {
            var axis = rot * Vector3.forward;
            var range = 2f;
            var cosMin = 1f;
            for (var i = 0; i < sliceLen; i++)
            {
                var b = UnitBounds(order[sliceBuf[i]]);
                var c = b.center;
                var e = b.extents;
                for (var corner = 0; corner < 8; corner++)
                {
                    var v = new Vector3(c.x + ((corner & 1) != 0 ? e.x : -e.x), c.y + ((corner & 2) != 0 ? e.y : -e.y),
                        c.z + ((corner & 4) != 0 ? e.z : -e.z)) - eye;
                    var d = v.magnitude;
                    if (d + 1f > range) range = d + 1f;
                    if (d > 1e-4f)
                    {
                        var cos = Vector3.Dot(v, axis) / d;
                        if (cos < cosMin) cosMin = cos;
                    }
                }
            }
            var angle = Mathf.Clamp(2f * Mathf.Acos(Mathf.Clamp(cosMin, -1f, 1f)) * Mathf.Rad2Deg + 10f, 30f, 170f);
            spot.range = range;
            spot.spotAngle = angle;
            spot.innerSpotAngle = angle * .75f;
            spot.enabled = true;
        }

        // P3: the part's views. A view's grid is chosen at its first tile: 2 x 2, never coarser than a tile over B asked for,
        // whole only on the views' own measure (twin_meshes: the last finished view's whole cost from its tiles under B/2 and cold
        // renders proved cheap, coldCap above 1; never before a view was measured, so never B1). Its first tile is cold and may
        // meet every new pipeline of the view. A tile that is not its frame's first render, cold or warm, renders only while the
        // frame's twin ms plus the last tiles' measured ms fit B. The Editor holds the views while a tile left something
        // compiling, then draws that tile again (cold); the holds of a run share 120 s.
        bool ViewStep(bool cooling)
        {
            if (viewAt >= viewTo)
            {
                EnterSettle();
                return true;
            }
            // The TV light (door-open lighting) comes with the station's dress: the views wait for it (120 frames).
            if (!TvSettled()) return false;
            if (viewHold)
            {
                var now = Time.realtimeSinceStartup;
                if (FrontRoomsShaderPrewarm.AnythingCompiling)
                {
                    if (holdSeconds + (now - holdFrom) <= CompileCapSeconds) return false;
                    // The holds' cap: no more holds this run; the tile stays as drawn.
                    holdSeconds = CompileCapSeconds + 1f;
                    viewHold = false;
                    holdsCapped++;
                    NextTile();
                    return true;
                }
                holdSeconds += now - holdFrom;
                viewHold = false;
                heldRedraw = true;
            }
            if (!viewStarted)
            {
                // The slices' cost says nothing of a view's (final_1: 1-3 ms slices, then B1 whole 23-27 ms warm): whole only after
                // a measured view.
                grid = Mathf.Max(gridFloor, coldCap > 1 && viewWholeMs >= 0f && viewWholeMs < budgetMs * .5f ? 1 : 2);
                if (viewAt == 0) firstGrid = grid;
                if (grid > gridMax) gridMax = grid;
                viewStarted = true;
                tileAt = 0;
                viewSumMs = 0f;
                viewTiles = 0;
            }
            if (rendersNow >= MaxRendersPerFrame) return false;
            var cold = tileAt == 0 || heldRedraw;
            if (cold && !ColdOk(cooling, 1)) return false;
            // Not the frame's first render: only within the frame's budget, cold or warm, as a slice, and never before a tile of
            // this run was measured (until then a view's cost is unknown: the estimate would be the floor). final_1 f403: B4's cold
            // first tile joined the frame of B1's whole cold view unchecked, 36 ms of twin renders in one frame.
            if (rendersNow > 0 && (lastTileMs0 < 0f || FrameMs() + TileEstimate() > budgetMs)) return false;
            var ms = RenderTile(views[viewAt], TileAt(grid, tileAt), grid);
            tilesDrawn++;
            heldRedraw = false;
            NoteTile(ms);
            if (cold)
            {
                NoteCold(1);
                coldTiles++;
            }
            if (ms > budgetMs) gridFloor = Mathf.Min(4, grid + 1);
            if (holdSeconds <= CompileCapSeconds && FrontRoomsShaderPrewarm.AnythingCompiling)
            {
                viewHold = true;
                holdFrom = Time.realtimeSinceStartup;
                holds++;
                return false;
            }
            NextTile();
            return !cold || coldCap > 1;
        }

        void NextTile()
        {
            if (++tileAt < grid * grid) return;
            // The view done: its whole cost from its own tiles, each render after the first having paid the floor once more (a
            // tile drawn again after a hold counts twice, and tiles repeat the shadows of lights they share: the estimate errs high).
            if (viewTiles > 0)
            {
                var f = Mathf.Max(0f, floorMs);
                viewWholeMs = Mathf.Max(f, viewSumMs - (viewTiles - 1) * f);
            }
            tileAt = 0;
            viewAt++;
            viewStarted = false;
        }

        // A view's tile: the gameplay culling mask, the culling frustum cut to the tile's share of the near plane (rendered with
        // the full projection), the air on (ToolCamera); the spot stays off and the LOD flags as in play.
        float RenderTile(int poseIndex, int tile, int count)
        {
            watch.Restart();
            var p = poses[poseIndex];
            var priorTool = FrontRoomsAir.ToolCamera;
            var toolSet = false;
            try
            {
                twin.transform.SetPositionAndRotation(p.eye, p.rot);
                twin.farClipPlane = p.far;
                twin.cullingMask = cam.cullingMask;
                var top = near * tanHalf;
                var right = top * aspect;
                var left = -right + 2f * right * (tile % count) / count;
                var bottom = -top + 2f * top * (tile / count) / count;
                twin.cullingMatrix = Matrix4x4.Frustum(left, left + 2f * right / count, bottom, bottom + 2f * top / count, near, p.far)
                    * twin.worldToCameraMatrix;
                FrontRoomsAir.ToolCamera = twin;
                toolSet = true;
                RenderNow();
            }
            finally
            {
                if (toolSet && FrontRoomsAir.ToolCamera == twin) FrontRoomsAir.ToolCamera = priorTool;
                twin.ResetCullingMatrix();
                twin.cullingMask = ScratchMask;
            }
            var ms = (float)watch.Elapsed.TotalMilliseconds;
            if (ms > tileMax) tileMax = ms;
            return ms;
        }

        int TileAt(int count, int k) => tileOrders[Mathf.Clamp(count, 1, 4) - 1][k];

        // The settle's confirm renders (twin_meshes): B1's tiles at the finest grid a measured tile asked for, never coarser than
        // B1's own (B1 whole in every settle render was 23-27 ms of twin time: final_1 f496-f499, f621-f623).
        int SettleGrid() => Mathf.Clamp(Mathf.Max(firstGrid, gridFloor), 1, 4);

        // Tiles from the centre out.
        static int[] TileOrder(int count)
        {
            var at = new int[count * count];
            var d = new float[at.Length];
            for (var i = 0; i < at.Length; i++)
            {
                at[i] = i;
                var x = i % count + .5f - count * .5f;
                var y = i / count + .5f - count * .5f;
                d[i] = x * x + y * y + i * 1e-4f;
            }
            System.Array.Sort(d, at);
            return at;
        }

        bool TvSettled()
        {
            if (tvSettled) return true;
            if (!lampsSet || !hasStation || TvReady(slot)) return tvSettled = true;
            if (Time.frameCount - lampsFrame < TvWaitFrames) return false;
            Debug.Log("[FrontRooms] WARM - the slot's station TV light did not come in " + TvWaitFrames + " frames: the twin's views go on without it");
            return tvSettled = true;
        }

        // P4 of a part. The door part's settle renders also draw the close-up's DOF prewarm frame (RenderNow); its done test holds
        // until the Bokeh states have arrived too. A door part with nothing drawn needs no settle.
        void EnterSettle()
        {
            MakeDof();
            if (part == 0 && partRenders == 0)
            {
                DoorReady("nothing to draw");
                return;
            }
            phase = PSettle;
            settleFrom = Time.realtimeSinceStartup;
            settleCompiling = FrontRoomsShaderPrewarm.AnythingCompiling;
            settleRenders = 0;
        }

        void AddRedo(int first, int end)
        {
            if (redoCount >= RedoCapacity)
            {
                redoAll = true;
                return;
            }
            var at = (redoHead + redoCount) % RedoCapacity;
            redoA[at] = first;
            redoB[at] = end;
            redoCount++;
        }

        // A cold slice drawn while the Editor compiled, drawn again now: a cold render (R8), paced as any (R3).
        void RedoOne()
        {
            var first = redoA[redoHead];
            var end = redoB[redoHead];
            redoHead = (redoHead + 1) % RedoCapacity;
            redoCount--;
            redone++;
            FillRange(first, end);
            stamp++;
            var cold = 0;
            for (var i = 0; i < sliceLen; i++) cold += ColdKeys(sliceBuf[i], true);
            RenderSlice();
            NoteCold(cold);
            coldRedo++;
            if (FrontRoomsShaderPrewarm.AnythingCompiling) AddRedo(first, end);
            else MarkDrawn();
        }

        // P4, one render a frame (its done test counts renders a frame apart). The Editor waits without rendering while
        // something compiles, then redraws the cold slices drawn meanwhile; then confirm renders (B1's tiles round robin at
        // SettleGrid, the finest grid a measured tile asked for) until the counts held still for 3 renders, at least 4, nothing
        // compiling. The door part's end sets TwinPromptReady and the rest begins; a capped door settle does the same.
        bool Settle(bool cooling)
        {
            if (rendersNow > 0) return true;
            var now = Time.realtimeSinceStartup;
            var compiling = FrontRoomsShaderPrewarm.AnythingCompiling;
            if (compiling != settleCompiling)
            {
                settleCompiling = compiling;
                settleFrom = now;
            }
            if (now - settleFrom > (compiling ? CompileCapSeconds : PoseCapSeconds))
            {
                if (part == 0)
                {
                    DoorReady("its settle capped");
                    return true;
                }
                stop = "capped";
                return false;
            }
            if (compiling) return true;
            if (redoCount > 0)
            {
                if (ColdOk(cooling, 1)) RedoOne();
                return true;
            }
            if (redoAll && !redoAllDone)
            {
                // The ring ran over: this part's slices and views once more (units kept only for covered keys stay skipped).
                redoAll = false;
                redoAllDone = true;
                for (var k = partStart; k < partEnd; k++) doneAt[k] = skipAt[k];
                phase = PSlices;
                cursor = partStart;
                viewAt = viewFrom;
                tileAt = 0;
                viewStarted = false;
                return true;
            }
            if (Done())
            {
                if (part == 0)
                {
                    DoorReady(null);
                    return true;
                }
                stop = "done";
                return false;
            }
            if (views.Count > 0)
            {
                var g = SettleGrid();
                RenderTile(views[0], TileAt(g, confirmAt % (g * g)), g);
                tilesDrawn++;
            }
            else if (lastCount > 0 && scratch >= 0)
            {
                var k = ((lastAt - 1 - confirmAt % lastCount) % LastSlices + LastSlices) % LastSlices;
                FillRange(lastFirst[k], lastEnd[k]);
                RenderSlice();
            }
            else EmptyRenderNow();
            confirmAt++;
            return true;
        }

        bool Done()
        {
            if (traced && lastV >= 0 && lastS >= 0) return settleRenders >= MinFrames && stable >= StableFrames;
            if (!noTraceLogged)
            {
                noTraceLogged = true;
                Debug.Log("[FrontRooms] WARM - no shader trace: frame counts only (" + FramesNoTrace + " twin renders to settle)");
            }
            return settleRenders >= FramesNoTrace;
        }

        // The door part is warm (R10): TwinPromptReady (the level design line may show the prompt now; until it reads it,
        // BuildSlotBehindTitle waits for the whole twin as before), then the rest.
        void DoorReady(string why)
        {
            if (!TwinPromptReady)
            {
                TwinPromptReady = true;
                doorReadyMs = (Time.realtimeSinceStartup - clock) * 1000f;
                doorNote = why ?? "";
                var budget = new StringBuilder(160);
                AppendBudget(budget, 0);
                Debug.Log("[FrontRooms] WARM - twin door part ready in " + doorReadyMs.ToString("0") + " ms (" + doorEnd + " units, "
                    + doorViews + " views, " + tilesDrawn + " tiles, " + renderCount + " renders"
                    + (tilesDrawn > 0 ? ", view grids " + firstGrid + "-" + gridMax + " settle " + SettleGrid() + ", largest tile "
                        + tileMax.ToString("0.0") + " ms" : "") + (why != null ? "; " + why : "")
                    + "): the rest (W2, B17, framing, completion, rungs) runs on; the shared title budget so far (TwinDoor, "
                    + FrontRooms3DGame.TitleBudget.FrameMs.ToString("0.0") + " ms a frame): " + budget);
            }
            else if (doorCapped && doorDoneMs < 0f)
            {
                // H7: the capped door part finished behind the prompt (TwinRest asks since the cap); once a run.
                doorDoneMs = (Time.realtimeSinceStartup - clock) * 1000f;
                var budget = new StringBuilder(160);
                AppendBudget(budget, 1);
                Debug.Log("[FrontRooms] WARM - twin door part finished behind the prompt in " + doorDoneMs.ToString("0") + " ms (capped at "
                    + doorCapS.ToString("0.#") + " s, the prompt free at " + doorReadyMs.ToString("0") + " ms; " + doorEnd + " units, "
                    + doorViews + " views, " + tilesDrawn + " tiles, " + renderCount + " renders" + (why != null ? "; " + why : "")
                    + "): the rest (W2, B17, framing, completion, rungs) runs on; the shared title budget since the cap (TwinRest, "
                    + FrontRooms3DGame.TitleBudget.FrameMs.ToString("0.0") + " ms a frame): " + budget);
            }
            EnterPart(1);
        }

        // ------------------------------------------------------------ the ONE finally

        public void End()
        {
            var dv = FrontRoomsShaderPrewarm.WatchedVariantCount;
            var ds = FrontRoomsShaderPrewarm.WatchedStateCount;
            // The shared title budget: no reservation from now on, either part (the end, a stop, a dispose).
            FrontRooms3DGame.TitleBudget.Idle(FrontRooms3DGame.TitleBudget.Work.TwinDoor);
            FrontRooms3DGame.TitleBudget.Idle(FrontRooms3DGame.TitleBudget.Work.TwinRest);
            if (fadeLods != null) RestoreFades();
            if (flipGos != null) RestoreFlips();
            // the plan's textures (Editor): the requests go; the textures stay loaded as the slot's own materials use them
            if (planTextures != null) { planTextures.Release(); planTextures = null; }
            if (spot != null) spot.enabled = false;
#if UNITY_EDITOR
            if (twin != null && FrontRoomsShaderPrewarm.EditorAsyncCamera == twin) FrontRoomsShaderPrewarm.EditorAsyncCamera = null;
#endif
            twinRendering = false;
            if (twin != null && FrontRoomsAir.ToolCamera == twin) FrontRoomsAir.ToolCamera = null;
            // WarmLamps off first, then the wall rows' camera (the other order lets one WallRows step write the slot's rows
            // globally while the title shows).
            if (lampsSet && slot != null) slot.WarmLamps = false;
            if (rowsSet && (FrontRoomsMapWorld.WallRowsCamera == twin || FrontRoomsMapWorld.WallRowsCamera == null)) FrontRoomsMapWorld.WallRowsCamera = null;
            if (pinned) FrontRoomsKeywordPin.UnpinTwin();
            // The DOF volume (a child of the twin; its profile is the close-up's and stays). The close-up's look made ahead stays too.
            if (dofVolume != null) Object.Destroy(dofVolume.gameObject);
            dofVolume = null;
            if (twin != null) twin.targetTexture = null;
            if (twinGo != null) Object.Destroy(twinGo);
            if (rt != null)
            {
                if (twinTarget == rt) twinTarget = null;
                rt.Release();
                Object.Destroy(rt);
            }
            if (watching) FrontRoomsShaderPrewarm.EndWatch();
            if (ReferenceEquals(twinCamera, twin)) twinCamera = null;
            var key = FrontRoomsQuality.PipelineKey;
            if (stop == "done")
            {
                if (!twinRestart && !keyMoved && !warmedKeys.Contains(key)) warmedKeys.Add(key);
                if (warmedKeys.Contains(key)) tourPending = false;
            }
            var report = new StringBuilder(1024);
            report.Append("[FrontRooms] WARM - twin ").Append(stop).Append(" in ")
                .Append(((Time.realtimeSinceStartup - clock) * 1000f).ToString("0")).Append(" ms: ")
                .Append(cands.Count).Append(" candidates (").Append(leftOut).Append(" left to the views), ")
                .Append(unitsDrawn).Append(" units in ").Append(slices).Append(" slices over ").Append(frames).Append(" frames, N ")
                .Append(nLow).Append('-').Append(nHigh).Append(", render ")
                .Append((slices > 0 ? msSum / slices : 0d).ToString("0.00")).Append('/').Append(msMax.ToString("0.00"))
                .Append(" ms (budget ");
            if (budgetHigh > 0f) report.Append(budgetLow.ToString("0.0")).Append('-').Append(budgetHigh.ToString("0.0"));
            else report.Append('-');
            report.Append(" ms, P ").Append(period.ToString("0.0")).Append(titleValid ? ", title " + titleEst.ToString("0.0") + " ms" : ", AIMD")
                .Append(", floor ").Append(floorMs.ToString("0.00")).Append("), renders a frame ")
                .Append((framesRendered > 0 ? renderCount / (double)framesRendered : 0d).ToString("0.0")).Append('/').Append(rendersMax)
                .Append(", cold renders ").Append(coldSlices + coldTiles + coldRedo).Append(" (slices ").Append(coldSlices).Append(", view tiles ")
                .Append(coldTiles).Append(", redo ").Append(coldRedo).Append("; coldCap max ").Append(coldCapMax).Append("), cool-down frames ")
                .Append(cooledFrames).Append(", empty frames ").Append(freezes).Append(", worst over ").Append(worstOver.ToString("0.0"))
                .Append(" ms, shared title budget (").Append(FrontRooms3DGame.TitleBudget.FrameMs.ToString("0.0")).Append(" ms a frame) door part ");
            AppendBudget(report, 0);
            report.Append(", rest ");
            AppendBudget(report, 1);
            report.Append(", allowed ");
            if (allowHigh > 0f) report.Append(allowLow.ToString("0.0")).Append('-').Append(allowHigh.ToString("0.0")).Append(" ms");
            else report.Append("never");
            report.Append(", door part ");
            // H7: a capped door part (the prompt free at the cap, the part itself finished behind it, or not).
            if (doorCapped)
                report.Append("capped at ").Append(doorCapS.ToString("0.#")).Append(" s (the prompt free at ").Append(doorReadyMs.ToString("0"))
                    .Append(" ms), ").Append(doorDoneMs >= 0f ? "finished behind the prompt in " + doorDoneMs.ToString("0") + " ms" : "not finished behind the prompt");
            else if (doorReadyMs >= 0f) report.Append("ready in ").Append(doorReadyMs.ToString("0")).Append(" ms").Append(doorNote.Length > 0 ? " (" + doorNote + ")" : "");
            else report.Append("not ready");
            report.Append(", keys mat/pso/mesh ").Append(keysMat).Append('/').Append(keysPso).Append('/').Append(keysMesh)
                .Append(" (pipeline keys covered ").Append(keysCovered).Append(", collection ").Append(cNote).Append("; units kept only for covered keys ")
                .Append(keptCovered).Append(", dropped beyond the door's window ").Append(droppedBeyond).Append(')')
                .Append(", LOD completion ").Append(keptCompletion).Append(", rungs ").Append(keptRungs)
                .Append(", views ").Append(tilesDrawn).Append(" tiles (grids ").Append(firstGrid).Append('-').Append(gridMax).Append(", settle ")
                .Append(SettleGrid()).Append(", largest ").Append(tileMax.ToString("0.0")).Append(" ms; holds ").Append(holds)
                .Append(holdsCapped > 0 ? ", capped" : "").Append("), redo ")
                .Append(redone).Append(", ");
            if (traced && dv >= 0 && ds >= 0) report.Append("variants +").Append(dv - v0).Append(", states +").Append(ds - s0).Append(" (trace)");
            else report.Append("variants and states not traced (frames only)");
            report.Append(", restarts ").Append(restarts).Append(", door-open lighting ").Append(rowsSet ? "on" : "off: no WallRowsCamera")
                .Append(", scratch layer ").Append(scratch).Append(", pipeline key ").Append(key)
                .Append(", close-up look ").Append(ahead ? "not all made ahead (MapRunStarted makes the rest)" : "made ahead").Append(", DOF frame ");
            if (dofDrawn > 0) report.Append("drawn for key ").Append(dofKey).Append(" (").Append(dofDrawn).Append(" of ").Append(dofRenders).Append(" settle renders)");
            else if (dofRenders > 0) report.Append("not drawn: compiling through its ").Append(dofRenders).Append(" settle renders");
            else report.Append(dofNote);
            LastReport = report.ToString();
            Debug.Log(LastReport);
        }
    }
}
