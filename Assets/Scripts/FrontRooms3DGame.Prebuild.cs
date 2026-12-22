using System;
using System.Collections;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// Title-time loading (技术美术's plan, Frontrooms3D/Documentation/research/tech_art/40_title_loading.md §4; Red, 2026-12-04 23:55 in
// the 技术美术 chat: "全部按推荐"). L1 built the floor-1 start level whole in a slot 384 m east of the title (PrebuildRun) under the
// startup curtain (the logo on black, desktop too), and 游戏视觉's warm pass drew it with the game camera (WarmPass) before the
// curtain lifted. Red, 2026-12-05 10:29:46 + 10:30:30 (交互设计's chat): the curtain lifts as soon as the title's first Level 0 room
// is drawn, nothing sounds under it, and the rest loads behind the title. So FinishStartup now lifts it then, plans the slot behind
// the held title, and builds it while the title runs in frame-budgeted steps (BuildSlotBehindTitle, 技术美术's split 12-05); the
// prompt waits for it. Once every chunk of the slot stands, and before the trim, 游戏视觉's warm pass draws it with its hidden twin
// (title_warm_twin, 12-05 13:29: a camera of its own; the game camera never moves); the prompt waits for its door part, and the
// rest steps on behind the prompt until Space (WarmPassPromptReady, 12-05 15:3x). Tools:
// TitleLoadingForTools 1 builds the slot in one go behind the held title and calls no pass, 2 runs L1's order.
// L2 (技术美术, 12-05 10:15; same plan, §4 L2): a slot is kept for Space with only the start door's window (FrontRoomsMapWorld.
// TrimToWindow, then a GC), exactly what Space would build; at Space it becomes the run's map (AttachPrebuilt): moved behind the
// terminal door with every world point it keeps (FrontRoomsMapWorld.Rebase, RootMoved), handed the player (SetPlayer), nothing
// built, re-created or re-dressed, so its start door opens on the first push. With no slot, or one Space cannot take (discarded,
// logged), the run is built as before. WebGL keeps today's start (RULES 5), and a retry keeps today's restart.
// L3 (Red, 2026-12-05 03:28 + 03:29, 交互设计's chat): the same curtain while the Editor still compiles the scene's shaders. The
// marker (FrontRoomsShaderPrewarm.cs) lets the Editor's Play gate enter Play at once and keep compiling in the background; the
// game holds the title behind the curtain, drawing nothing, until FrontRoomsShaderPrewarm.SceneShadersReady.
public sealed partial class FrontRooms3DGame : IFrontRoomsShaderCurtain
{
    /// <summary>
    /// A prebuilt slot's map is planned (station, reception gate, stair, EXIT set) and about to build its first chunk: content
    /// dressers bind here with their idempotent Attach, so they see every chunk built. L2: at Space the same map becomes the run's
    /// (moved first: FrontRoomsMapWorld.RootMoved) and arrives again through MapRunStarted, so a dresser keeps that bind too.
    /// </summary>
    public static event Action<FrontRoomsMapWorld> MapPrebuilt;

    /// <summary>The slot is about to be destroyed: Space could not take it (logged), or its prebuild failed. The run builds its own
    /// map. Let go of the slot here. Not raised when Space takes the slot (L2): it is the run's map from then on.</summary>
    public static event Action<FrontRoomsMapWorld> MapPrebuiltDiscarded;

    /// <summary>
    /// 游戏视觉's warm pass (FrontRoomsWarmPass), set once at load, before the game's Awake (RuntimeInitializeOnLoadMethod,
    /// BeforeSceneLoad or earlier): Awake decides from it whether the title loads behind the logo. By default (L2) it runs while the
    /// title runs, once the budgeted build has every chunk of the slot standing (N and X still there) and before the trim
    /// (BuildSlotBehindTitle); the build, and so the prompt, waits for its door part (<see cref="WarmPassPromptReady"/>), or for the
    /// whole pass while that hook is unset, and the rest steps on behind the prompt until Space. Since Red's 12-05 10:29 order (the curtain lifts once the title's first room
    /// is drawn) the game camera shows the title from then on, so nothing may move it: the pass draws with its hidden twin
    /// (title_warm_twin, 12-05 13:29). Tools run it as L1 did (TitleLoadingForTools 2): once, under the curtain at full, with the
    /// title held, the camera at its title pose and the slot built and furnished; when the enumerator ends, the game puts the
    /// camera back on its title pose and lifts the curtain itself. The pass clears <see cref="FrontRoomsMapWorld.WarmLamps"/> in its
    /// finally; the game clears it again after the default call, on an early stop and at Space. An early stop (Space before ready in the Editor,
    /// <see cref="WarmPassCapSeconds"/> in players, an exception, the slot discarded) disposes the enumerator, so its restores belong
    /// in a finally.
    /// </summary>
    public static Func<FrontRoomsMapWorld, Camera, IEnumerator> WarmPass;

    /// <summary>
    /// 游戏视觉's word that the warm pass's door part is warm (their proposal, 12-05 15:3x: FrontRoomsWarmPass.TwinPromptReady, true
    /// once B1, the walk in to N, the reception B4-B12, E2, X, their views and the Inspect DOF frame are drawn, and when the pass is
    /// skipped, stopped or ends), set once at load beside <see cref="WarmPass"/>. With it set, BuildSlotBehindTitle goes on to the trim,
    /// the glass scan and the prompt once it reads true (the players' <see cref="WarmPassCapSeconds"/> bounds that wait only), while
    /// the pass keeps stepping, one MoveNext a frame, behind the prompt until it ends or Space stops it (Red, 12-05 03:29: play while
    /// the rest keeps loading; the rest is beyond the start door's window). Null: the build waits for the whole pass, capped as
    /// before. An exception reads as true. Not reset at SubsystemRegistration (it is set after that).
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public static Func<bool> WarmPassPromptReady;

    /// <summary>
    /// 游戏视觉's Glass RT title scan (FrontRoomsGlassRTSlotScan.cs; glassrt_title_scan, 12-05 14:17), set once at load before Awake
    /// (BeforeSceneLoad); macOS only, null elsewhere (no call). Called once the budgeted build, the warm pass and the trim are done,
    /// before the prompt may show (技术美术 13:4x: Glass RT registering the slot in play cost the reception +4 ms a frame): one
    /// MoveNext a frame (RunSlotScan: the players' <see cref="SlotScanCapSeconds"/>, exceptions caught, Dispose on an early Space,
    /// a discard or the attach). The slot stays registered with Glass RT after it ends, so Space attaches it with nothing to scan.
    /// Not reset at SubsystemRegistration (it is set after that).
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public static Func<FrontRoomsMapWorld, IEnumerator> SlotScan;

    /// <summary>The longest a player's prompt waits for the Glass RT title scan (logged). The Editor has no cap (Space is early there).</summary>
    public const float SlotScanCapSeconds = 20f;

    /// <summary>The prebuilt slot, for the warm pass's poses: valid from MapPrebuilt through the title, until Space takes the slot
    /// or it is discarded.</summary>
    public readonly struct PrebuiltSlot
    {
        public readonly FrontRoomsMapWorld map;
        /// <summary>A floor-1 start group was planned: <see cref="layout"/> holds its map cells (the door D, the station, E1 in and
        /// out, E2 in and out, N, X, the strip). Without one the slot is today's start with no station.</summary>
        public readonly bool hasStation;
        public readonly StartGroupLayout layout;
        /// <summary>The start door line's centre at floor height, and the way the door opens (onto the map, +z), in world space.</summary>
        public readonly Vector3 doorPoint, doorForward;

        public PrebuiltSlot(FrontRoomsMapWorld map, bool hasStation, StartGroupLayout layout, Vector3 doorPoint)
        {
            this.map = map;
            this.hasStation = hasStation;
            this.layout = layout;
            this.doorPoint = doorPoint;
            doorForward = Vector3.forward;
        }

        public bool Valid => map != null;

        /// <summary>The world centre of one of the slot's map cells, at floor height.</summary>
        public Vector3 Cell(GridCoord cell) => map != null ? map.CellCenter(cell) : Vector3.zero;
    }

    public static PrebuiltSlot Slot { get; private set; }

    /// <summary>
    /// Tools and the probe: -1 as built (the startup curtain everywhere but WebGL once a warm pass is registered, lifted as soon as the
    /// title's first room is drawn; no slot, no pass), 0 today's start (no curtain on desktop, no slot, no pass; also -titleLoadingOff
    /// on the command line), 1 the slot built behind the held title after the lift and kept for Space (L2's attach without the pass),
    /// 2 L1's order under the curtain (prewarm, slot, warm pass, quiet frames, trim), the slot kept for Space.
    /// </summary>
    public static int TitleLoadingForTools = -1;

    /// <summary>The longest a player waits for the warm pass behind the logo before the title starts anyway (logged). The Editor has
    /// no cap: right after a shader landing its compiles can take minutes, and Space is allowed early there.</summary>
    public const float WarmPassCapSeconds = 60f;
    /// <summary>H7 (技术美术's handheld rows, 50_handheld.md; Red 2026-12-10 16:00:40 "全部按推荐"): how long a player's prompt waits for
    /// the twin's door part. On a handheld with no IOS_Metal collection (every variant compiles cold there) HandheldColdCapSeconds,
    /// else WarmPassCapSeconds; the rest of the twin runs behind the prompt either way, as TwinRest does.</summary>
    public const float HandheldColdCapSeconds = 15f;
    static float DoorPartCapSeconds => FrontRoomsHandheld.Active && !FrontRoomsShaderPrewarm.HasCollection ? HandheldColdCapSeconds : WarmPassCapSeconds;

    // The slot's door: the title's second door (k0 = 1, z = 6 + 12 k0 = 18 m), the cell StationWarmUp already plans on; its strip is
    // the canonical 20 rows (the stream keeps at most 5 rooms of 4 cells). Two world periods east of the plan's root: 384 m, past the
    // title camera's 80 m far plane and every lamp's reach, with the start door's map cell unchanged.
    const int SlotDoorK = 1;
    static readonly Vector3 SlotOffset = new Vector3(2f * ModuleUnits.WorldPeriod, 0f, 0f);

    // The slot's own objects until Space takes them (AttachPrebuilt) or they are discarded: the map (never held in map before Space),
    // the stand-in it streams round, and the EXIT's stairwell or stair shell PlanExit made for it (parented to the game, not to the map).
    FrontRoomsMapWorld prebuiltMap;
    Transform prebuiltStandIn;
    FrontRoomsStairwell prebuiltStairwell;
    IFrontRoomsStairShell prebuiltShell;
    // The run's seed, drawn at prebuild, so the run plays the maze the warm pass drew (0: none; StartRunInPlace draws one).
    int prebuiltSeed;
    // The start's state: the title is loading behind the logo; the pass while it runs and why it stopped; the camera's title pose
    // while the pass moves it; when ready came (the desktop legend shows 1 s after, as TAP TO START).
    bool loadingBehindLogo;
    IEnumerator warmPassRun;
    string warmStop;
    Vector3 titleCamPosition;
    Quaternion titleCamRotation = Quaternion.identity;
    bool titleCamSaved;
    float startupReadyAt = -10f;
    // L3 title-first: the Editor's background pump held and the game camera compiling asynchronously while the curtain is up.
    bool titleFirstOn;

    /// <summary>The longest the curtain waits for the title's own variants (and the pass's) to compile in the Editor; logged.</summary>
    const float TitleFirstCapSeconds = 90f;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void PrebuildResetStatics()
    {
        Slot = default;
        TitleLoadingForTools = -1;
        TitleBudget.Reset();
    }

    // Title-time loading (the startup curtain at every cold start, desktop too) where it is allowed, once a warm pass is registered or
    // when tools force it.
    static bool TitleLoadingOn => PrebuildAllowed && (TitleLoadingForTools > 0 || WarmPass != null);

    // The title starts behind the logo for title-time loading, or (L3, the Editor only: players are always ready) while the
    // active scene's shaders still compile. TitleLoadingForTools 0 and -titleLoadingOff switch both off (today's start).
    static bool LoadBehindLogo => PrebuildAllowed && (TitleLoadingOn || !FrontRoomsShaderPrewarm.SceneShadersReady);

    static bool PrebuildAllowed
    {
        get
        {
#if (UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW
            return false;
#else
            if (TitleLoadingForTools == 0) return false;
#if UNITY_EDITOR || UNITY_STANDALONE
            if (TitleLoadingForTools < 0 && Array.IndexOf(Environment.GetCommandLineArgs(), "-titleLoadingOff") >= 0) return false;
#endif
            return true;
#endif
        }
    }

    /// <summary>
    /// The rest of a title start behind the logo (every platform but WebGL, not a retry). Red, 2026-12-05 10:29:46 + 10:30:30 in
    /// 交互设计's chat: the curtain lifts as soon as the title's first Level 0 room is drawn, and nothing sounds under it. So the title
    /// room draws under the curtain until nothing of it compiles (title-first, below), then the curtain eases out with the sound
    /// coming in on the same ease (FrontRoomsCurtainSilence), and the rest loads behind the title, which holds still meanwhile: the
    /// map's first-use loads (a handheld's; the desktop ran them in Awake). The start prompt shows 1 s after that (Red 2026-10-24
    /// for handhelds, 2026-12-04 23:55 on desktop: TAP TO START once everything is loaded).
    /// The slot (L2) is planned behind the held title and built while the title runs, a budget a frame (BuildSlotBehindTitle); the
    /// prompt waits for it, and Space then takes it (AttachPrebuilt). 游戏视觉's warm pass draws the built slot with its hidden twin
    /// before the trim, the game camera untouched; the prompt waits for its door part (the rest runs behind the prompt until Space).
    /// Tools (the probe): TitleLoadingForTools 1 builds the
    /// slot behind the held title in one go and keeps it for Space (no pass); 2 runs L1's order under the curtain (prewarm, slot, warm
    /// pass, quiet frames, trim), then lifts.
    /// </summary>
    IEnumerator FinishStartup(bool prewarmHere)
    {
        loadingBehindLogo = true;
        // The title budget measures the frame up to this camera's render (TitleBudget.ScreenCamera).
        TitleBudget.ScreenCamera = cam;
        var waitFrom = Time.realtimeSinceStartup;
        if (prewarmHere)
            while (!Application.isFocused && !Application.isBatchMode && Time.realtimeSinceStartup - waitFrom < 20f) yield return null;
        // L3, title-first (技术美术's hooks, 12-05 08:23; Red 03:29: play while the rest keeps loading). Play came in while the Editor
        // may still compile the scene's set (IFrontRoomsShaderCurtain). The game camera's draws now compile asynchronously behind the
        // curtain (EditorAsyncCamera) while the background pump holds the scene's other variants (EditorHoldPump), so the title
        // view's own variants compile first; the curtain waits for a few frames with nothing compiling, then lifts, and the rest
        // compiles during play. Space early still starts in the Editor (StartBeforeReady). Players compile nothing here
        // (AnythingCompiling is false): three frames of title under the black, as before.
        BeginTitleFirst();
        // The run's cue flipbook (FrontRoomsCueInk.DefaultCue, 85 MB in one object, so its integration cannot be sliced; 技术美术's final
        // probe 12-05 16:1x: 102 ms of "Preloading assets" in a title frame): asked for here, under the black and at the loader's high
        // priority, so it is read and integrated behind the curtain; the loader goes back to BelowNormal when the curtain lifts.
        // The wall rows' one-off costs too (FrontRoomsMapWorld.WallRowsPrewarm: their textures, and their methods compiled on Mono),
        // which the warm twin's first wall-rows step paid on a visible title frame (11-13 ms).
        if (SlotDuringTitle)
        {
            RequestCueUnderCurtain();
            FrontRoomsMapWorld.WallRowsPrewarm();
        }
        // L2's budgeted build: the managed heap grown once, here under the black (技术美术 12-05: growing it on the held title froze
        // its first frames, GC.Resize 122-317 ms), so the build allocates into free heap instead of growing it while the title runs.
        // The blocks are collected at once; the heap keeps its size.
        var heapWatch = System.Diagnostics.Stopwatch.StartNew();
        var heap = "not grown";
        if (SlotDuringTitle)
        {
            var megabytes = FrontRoomsHandheld.Active ? PreGrowHeapMegabytes / 2 : PreGrowHeapMegabytes;
            GrowHeapBlocks(megabytes);
            GC.Collect();
            heap = megabytes + " MB in " + heapWatch.ElapsedMilliseconds + " ms under the curtain";
        }
        var shaderFrom = Time.realtimeSinceStartup;
        yield return StartCoroutine(WaitShadersQuiet());
        if (mapPlay) yield break;
        var shaderWait = ((Time.realtimeSinceStartup - shaderFrom) * 1000f).ToString("0") + " ms" + (shadersQuiet ? "" : " (cap)");
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var prewarm = prewarmHere ? "not run" : "in Awake";
        var slot = "none at startup";
        var warm = "not at startup";
        if (SlotUnderCurtain)
        {
            // Tools (TitleLoadingForTools 2): L1's order, everything under the curtain.
            if (prewarmHere)
            {
                FrontRoomsMapWorld.Prewarm();
                prewarm = watch.ElapsedMilliseconds + " ms under the curtain";
                prewarmHere = false;
            }
            watch.Restart();
            PrebuildRun();
            slot = prebuiltMap != null ? "built in " + watch.ElapsedMilliseconds + " ms under the curtain" : "failed (logged)";
            yield return null;
            if (mapPlay) yield break;
            if (prebuiltMap != null && WarmPass != null && startupCurtain != null)
            {
                watch.Restart();
                SaveTitleCamera();
                yield return StartCoroutine(RunWarmPass(prebuiltMap));
                if (mapPlay) yield break;
                // The pass's own variants, still compiling behind the curtain: a few quiet frames again.
                yield return StartCoroutine(WaitShadersQuiet());
                if (mapPlay) yield break;
                warm = (warmStop ?? "done") + " in " + watch.ElapsedMilliseconds + " ms";
            }
            else if (prebuiltMap != null) warm = WarmPass == null ? "none registered" : "skipped (no curtain to hide it)";
            RestoreTitleCamera();
            if (prebuiltMap != null)
            {
                slot += TrimSlotForSpace();
                yield return null;
                if (mapPlay) yield break;
                GC.Collect();
            }
        }
        // The title's first Level 0 room is drawn: the curtain lifts and the sound comes in with it; title-first ends (the Editor's pump
        // resumes, and the rest compiles during play).
        EndTitleFirst();
        startupCurtainTarget = 0f;
        // The title shows from here: the loader's main-thread share back to 4 ms a frame (BelowNormal) for what still loads.
        if (loadingPriorityHeld) Application.backgroundLoadingPriority = ThreadPriority.BelowNormal;
        if (startupCurtain != null) yield return new WaitForSecondsRealtime(StartupCurtainSeconds + .05f);
        // Let the headphones animation finish before the slot's asset loads and shader warm pass.
        while (FrontRoomsHeadphonesCard.BlocksStartupWork && !mapPlay) yield return null;
        if (mapPlay) yield break;
        // The rest, behind the title, which holds still until it is ready.
        if (prewarmHere)
        {
            watch.Restart();
            FrontRoomsMapWorld.Prewarm();
            prewarm = watch.ElapsedMilliseconds + " ms behind the title";
        }
        if (SlotAfterLift)
        {
            watch.Restart();
            PrebuildRun();
            slot = prebuiltMap != null ? "built in " + watch.ElapsedMilliseconds + " ms behind the title" : "failed (logged)";
            if (prebuiltMap != null)
            {
                slot += TrimSlotForSpace();
                yield return null;
                if (mapPlay) yield break;
                GC.Collect();
            }
        }
        else if (SlotDuringTitle)
        {
            // L2 by default (技术美术's split, 12-05; Red 10:29: the rest loads behind the title): the slot is planned now, behind the
            // held title (CreateEmbedded, the station, the reception gate, the stair, the EXIT, MapPrebuilt, Begin round the
            // stand-in), and built below in budgeted steps while the title runs; the prompt waits for it.
            watch.Restart();
            // No collection here: the heap was grown under the curtain, and a full collection on the held title froze it.
            traceFramesLeft = TraceTitleStartFrames;
            TraceBegin();
            PrebuildRun(false);
            TraceEnd(ref tracePlanMs, ref tracePlanBytes);
            Log("TITLE START · the plan " + tracePlanMs.ToString("0.0") + " ms, " + Mb(tracePlanBytes) + " heap growth");
            slot = prebuiltMap != null ? "planned in " + watch.ElapsedMilliseconds + " ms (heap " + heap + "), building behind the running title" : "failed (logged)";
            slotBuilding = prebuiltMap != null;
            if (slotBuilding) warm = WarmPass == null ? "none registered" : "after the slot's build, before its trim (the twin)";
            // What the slot's build and the run's start would read synchronously, read asynchronously from now on (技术美术 12-05: no
            // step may load synchronously, and the Space frame read 100-200 ms of assets; Red 12-05: "Yes, do it here").
            StartTitlePreloads(prebuiltMap != null);
        }
        MarkStartupReady();
        Log("READY · the curtain lifted once the title's first room was drawn (shader wait " + shaderWait + ") · map prewarm " + prewarm
            + " · slot " + slot + " · warm pass " + warm + " · the rest loads during play · title from "
            + Time.realtimeSinceStartup.ToString("0.00") + " s (engine clock)");
        if (slotBuilding) yield return StartCoroutine(BuildSlotBehindTitle());
    }

    /// <summary>
    /// L2 by default: the planned slot built while the title runs, a budget a frame (<see cref="SlotStepBudgetMs"/>, 技术美术's
    /// split, 12-05): FrontRoomsMapWorld.PrebuildSteps (every chunk of the door's window and the walk's, announced; the station's
    /// props; every room's furnishing); then 游戏视觉's warm pass (<see cref="WarmPass"/>: its hidden twin draws the standing slot
    /// offscreen, the game camera untouched; one step a frame through RunWarmPass, exceptions caught), waited for up to its door part
    /// (<see cref="WarmPassPromptReady"/>) while its rest steps on behind the prompt; then
    /// TrimSteps (the walk's chunks beyond the door's window, one a frame); then 游戏视觉's Glass RT title scan (<see cref="SlotScan"/>,
    /// macOS only: the trimmed slot registered with Glass RT, through RunSlotScan, so the reception registers nothing). Nothing here
    /// collects garbage (a full collection is a visible hitch; the project's GC is incremental). Then the prompt shows, 1 s later on
    /// desktop as before, and Space takes the slot (AttachPrebuilt). An Editor Space before that stops it (StartBeforeReady): part
    /// way through the chunk steps the run is built as before; once every chunk stands (the twin's pass or the trim still running,
    /// slotChunksStand) Space stops the rest and takes the slot, trimmed at the attach. In players Space waits for the prompt. A step
    /// that throws outside a chunk (a chunk's own failure is left out as streaming leaves it) ends it: the slot is discarded and Space
    /// builds the run as before.
    /// </summary>
    IEnumerator BuildSlotBehindTitle()
    {
        var map = prebuiltMap;
        if (map == null)
        {
            slotBuilding = false;
            yield break;
        }
        var from = Time.realtimeSinceStartup;
        var frames = 0;
        var worst = 0d;
        var frameWatch = new System.Diagnostics.Stopwatch();
        var stepWatch = new System.Diagnostics.Stopwatch();
        var slowSteps = 0;
        var chunksBuilt = 0;
        var trimmed = 0;
        var warmReport = WarmPass == null ? "none registered" : "not run";
        // The slot's own assets first, read asynchronously since the plan: no chunk step reads anything synchronously.
        var preloadFrom = Time.realtimeSinceStartup;
        while (!PreloadGroupDone(slotPreloadRequests) && Time.realtimeSinceStartup - preloadFrom < PreloadWaitCapSeconds)
        {
            if (mapPlay || prebuiltMap != map || !slotBuilding) yield break;
            yield return null;
        }
        if (!PreloadGroupDone(slotPreloadRequests)) Log("SLOT · its assets were still loading after " + PreloadWaitCapSeconds.ToString("0") + " s: the build starts anyway");
        var slotPreloadMs = (Time.realtimeSinceStartup - preloadFrom) * 1000f;
        for (var phase = 0; phase < 2; phase++)
        {
            slotSteps = phase == 0 ? map.PrebuildSteps(SlotChunks(startDoorCell)) : map.TrimSteps();
            while (true)
            {
                if (mapPlay || prebuiltMap != map || !slotBuilding) yield break;
                // The shared title budget (TitleBudget, level 0: the steps come first); a frame it refuses is skipped.
                var allowMs = TitleBudget.Allow(TitleBudget.Work.SlotSteps, SlotStepBudgetMs, .5f);
                if (allowMs <= 0f)
                {
                    yield return null;
                    continue;
                }
                frameWatch.Restart();
                TraceBegin();
                var more = true;
                var failed = false;
                while (more && frameWatch.Elapsed.TotalMilliseconds < allowMs)
                {
                    stepWatch.Restart();
                    try { more = slotSteps.MoveNext(); }
                    catch (Exception e)
                    {
                        Debug.LogException(e);
                        more = false;
                        failed = true;
                    }
                    // A step that runs long is named (技术美术 12-05), at most SlowStepLogs times a build.
                    var stepMs = stepWatch.Elapsed.TotalMilliseconds;
                    if (stepMs > SlowStepMs && slowSteps++ < SlowStepLogs)
                        Log("SLOT · slow step " + stepMs.ToString("0.0") + " ms at frame " + frames + ": " + map.StepLabel);
                    if (more && slotSteps.Current == FrontRoomsMapWorld.EndFrame) break;
                }
                TraceEnd(ref traceStepsMs, ref traceStepsBytes);
                TitleBudget.Spend(TitleBudget.Work.SlotSteps, (float)frameWatch.Elapsed.TotalMilliseconds);
                frames++;
                if (frameWatch.Elapsed.TotalMilliseconds > worst) worst = frameWatch.Elapsed.TotalMilliseconds;
                if (failed)
                {
                    slotSteps = null;
                    Log("SLOT · the budgeted build failed (logged above) after " + frames + " frames: the slot is discarded and Space builds the run as before");
                    DiscardPrebuilt();
                    RequestRunPreloads();
                    UpdatePromptReady();
                    yield break;
                }
                if (!more) break;
                yield return null;
            }
            if (phase == 0)
            {
                chunksBuilt = map.BuiltChunkCount;
                // Every chunk stands: an Editor Space from here on takes the slot (StartBeforeReady), trimmed at the attach.
                slotChunksStand = true;
                // 游戏视觉's warm pass (title_warm_twin, 12-05 13:29): every chunk stands (N and X too, before the trim); its hidden
                // twin draws the slot offscreen while the title runs, the game camera untouched (no Save/RestoreTitleCamera). One step
                // a frame on its own coroutine (RunWarmPass: exceptions caught, Dispose). slotBuilding stays true while the build waits,
                // so the prompt waits: for the pass's door part (WarmPassPromptReady, 12-05 15:3x; the players' cap bounds the wait),
                // or for the whole pass while that hook is unset (capped inside RunWarmPass as before). The rest of the pass steps on
                // behind the trim, the glass scan and the prompt until it ends or Space stops it (AttachPrebuilt: StopWarmPass).
                if (WarmPass != null)
                {
                    var warmFrom = Time.realtimeSinceStartup;
                    var doorPart = WarmPassPromptReady != null;
                    warmBehindPrompt = false;
                    StartCoroutine(RunWarmPass(map, !doorPart));
                    var capped = false;
                    while (warmPassRun != null && !(doorPart && WarmDoorPartReady()))
                    {
                        if (mapPlay || prebuiltMap != map || !slotBuilding) yield break;
#if !UNITY_EDITOR
                        if (doorPart && Time.realtimeSinceStartup - warmFrom > DoorPartCapSeconds)
                        {
                            capped = true;
                            break;
                        }
#endif
                        yield return null;
                    }
                    var ms = ((Time.realtimeSinceStartup - warmFrom) * 1000f).ToString("0");
                    if (warmPassRun == null) warmReport = (warmStop ?? "done") + " in " + ms + " ms";
                    else
                    {
                        warmBehindPrompt = true;
                        warmBehindFrom = Time.realtimeSinceStartup;
                        warmReport = (capped ? "the prompt stopped waiting for its door part at the " + DoorPartCapSeconds.ToString("0") + " s cap"
                            : "door part ready in " + ms + " ms") + ", the rest runs behind the prompt";
                        Log("SLOT · warm pass " + warmReport);
                    }
                    if (mapPlay || prebuiltMap != map || !slotBuilding) yield break;
                }
            }
            else trimmed = chunksBuilt - map.BuiltChunkCount;
        }
        TitleBudget.Idle(TitleBudget.Work.SlotSteps);
        // 游戏视觉's stairwell work (stair_title_cost, 12-05 15:36; FrontRoomsStairWork): the stair-sign plate bakes and the EXIT step's
        // pieces run from their own queue, a slice a frame, while the slot is Prebuilding; the prompt waits until nothing is pending
        // (the slot's preload cap; past it, the rest is finished at once, logged), before the glass scan registers the stairwell.
        var stairFrom = Time.realtimeSinceStartup;
        var stairReport = "nothing pending";
        if (FrontRoomsStairWork.Pending > 0)
        {
            while (FrontRoomsStairWork.Pending > 0)
            {
                if (mapPlay || prebuiltMap != map || !slotBuilding) yield break;
                if (Time.realtimeSinceStartup - stairFrom > PreloadWaitCapSeconds)
                {
                    Log("SLOT · the stair dress was still pending after " + PreloadWaitCapSeconds.ToString("0") + " s: finished at once");
                    FrontRoomsStairWork.DrainNow();
                    break;
                }
                yield return null;
            }
            stairReport = "waited " + ((Time.realtimeSinceStartup - stairFrom) * 1000f).ToString("0") + " ms";
        }
        slotSteps = null;
        // 游戏视觉's Glass RT title scan (glassrt_title_scan, 12-05 14:17): the trimmed slot registered with Glass RT while the title
        // runs, so the reception registers nothing in play. One step a frame (RunSlotScan); slotBuilding stays true, so the prompt
        // waits; macOS only (null elsewhere: no call).
        var scanReport = SlotScan == null ? "none registered" : "not run";
        if (SlotScan != null)
        {
            var scanFrom = Time.realtimeSinceStartup;
            yield return StartCoroutine(RunSlotScan(map));
            scanReport = (slotScanStop ?? "done") + " in " + ((Time.realtimeSinceStartup - scanFrom) * 1000f).ToString("0") + " ms";
            if (mapPlay || prebuiltMap != map || !slotBuilding) yield break;
        }
        prebuiltComplete = true;
        slotBuilding = false;
        RequestRunPreloads();
        UpdatePromptReady();
        Log("SLOT · built behind the running title in " + frames + " frames (" + (Time.realtimeSinceStartup - from).ToString("0.00")
            + " s, budget " + SlotStepBudgetMs.ToString("0.#") + " ms a frame, the longest frame's share " + worst.ToString("0.0") + " ms, "
            + slowSteps + " steps over " + SlowStepMs.ToString("0") + " ms, its assets read asynchronously first in " + slotPreloadMs.ToString("0") + " ms) · "
            + map.BuiltChunkCount + " chunks kept for Space (" + chunksBuilt + " built, " + trimmed + " beyond the door's window trimmed) · "
            + "title budget " + TitleBudget.Summary + " · warm pass " + warmReport + " · stair dress " + stairReport + " · glass scan " + scanReport + " · "
            + (promptReady ? "the prompt shows" : "the prompt waits for the run's preloads, the phone's statics and the shader warm-up"));
    }

    /// <summary>The budgeted build's time a frame while the title runs (技术美术 12-05: 3 ms keeps this Mac's title under one vsync,
    /// p50 16.7 / p99 17.0 ms; tune it on devices). A single step can run over it (one renderer, one dressing budget).</summary>
    public const float SlotStepBudgetMs = 3f;

    /// <summary>
    /// One frame budget for all the title-time work (技术美术's proposal, 12-05 15:4x, agreed with 游戏视觉: each piece kept its own
    /// budget, so a title frame where they overlapped took their sum). A piece asks before its slice how long it may run this frame
    /// (Allow) and says what the slice took (Spend). Levels: the slot's steps 0; the twin's door part and the stair queue 1; the
    /// Glass RT scan 2; the phone statics 3 (the prompt waits on these four); the twin's rest 4, behind the prompt. A piece leaves
    /// room for every piece of a higher level that asked last frame or this one and has not run yet this frame, whatever order they
    /// run in; pieces of one level take what is left first come. Starvation: a piece refused (less than its smallest unit) for
    /// StarveFrames - 1 frames in a row gets its smallest unit on the next, so each keeps moving. The budget follows the frame time
    /// itself, AIMD (技术美术's hr2 runs, 12-05 16:3x: the measured own cost held the render-thread, GPU and vsync waits, ~14 ms at
    /// 60 Hz, so the budget sat at FloorMs and the prompt came at 84-106 s). It starts at StartMs and reads the last SmoothFrames
    /// frame times against the frame period plus OverMs (技术美术's AIMD probe, 12-05 16:5x: a mean halved every ~6 frames and settled
    /// near 2 ms, one slow frame being enough; a starvation grant's unit every 4th frame can feed that, a smaller budget refusing more):
    /// most of them over halves it, at least FloorMs and at most once in CoolFrames frames, and keeps PlateauShare of the budget it
    /// had as a plateau; none over adds to it if the frame before used at least half of it (an unused budget proves nothing): below
    /// the plateau half the way back a frame (at least StepMs), above it CreepMs, StepMs once no halving came for PlateauFrames
    /// frames; one slow frame among them holds it. Up to BudgetMs on desktop / HandheldBudgetMs on handhelds. Only
    /// frames that follow a frame the budget ran in count. The period is the vsync's or the target rate's, never shorter than 60 Hz's
    /// (a title that cannot hold a 120 Hz display would keep the budget at its floor). The Editor takes a fixed EditorBudgetMs: its
    /// frame time holds its own windows' work (AimdInEditor runs the players' rule there, for probes). BudgetForTools wins. Each
    /// piece still works in its own units; only how much a frame takes is shared. Idle: the piece has nothing left.
    /// </summary>
    public static class TitleBudget
    {
        public enum Work { SlotSteps, TwinDoor, StairQueue, GlassScan, PhoneStatics, TwinRest }
        const int Count = 6;
        static readonly int[] Level = { 0, 1, 1, 2, 3, 4 };

        /// <summary>The most the title-time work may take a frame (ms), desktop and handhelds (技术美术: ~6-8 ms desktop, less on handhelds).</summary>
        public const float BudgetMs = 8f, HandheldBudgetMs = 4f;
        /// <summary>The least a frame gets (ms) and the budget's start.</summary>
        public const float FloorMs = 1f, StartMs = 3f;
        /// <summary>The Editor's budget a frame (ms; 技术美术's runs in the clone's Editor: a fixed 3 ms gave the prompt at 21-25 s, a
        /// fixed 8 ms passed the vsync, AIMD should land near 4-5 ms).</summary>
        public const float EditorBudgetMs = 5f;
        /// <summary>The frames whose times the AIMD averages.</summary>
        public const int SmoothFrames = 3;
        /// <summary>The AIMD's steps (技术美术: over by ~1 ms, add 0.25-0.5 ms a frame; the plateau, 12-05 16:5x): most of the last
        /// frames over the period plus OverMs halve the budget, at most once in CoolFrames frames, and set the plateau at PlateauShare
        /// of the budget before; none over adds StepMs, or half the way back to the plateau (at least StepMs) below it and CreepMs
        /// above it, until PlateauFrames frames pass without a halving. Tools and probes may change them; Reset restores them.</summary>
        public static float OverMs = DefaultOverMs, StepMs = DefaultStepMs, PlateauShare = DefaultPlateauShare, CreepMs = DefaultCreepMs;
        public static int CoolFrames = DefaultCoolFrames, PlateauFrames = DefaultPlateauFrames;
        const float DefaultOverMs = 1f, DefaultStepMs = .35f, DefaultPlateauShare = .9f, DefaultCreepMs = .02f;
        const int DefaultCoolFrames = 3, DefaultPlateauFrames = 120;
        /// <summary>Tools and probes: the Editor runs the players' AIMD instead of EditorBudgetMs (Reset clears it).</summary>
        public static bool AimdInEditor;
        /// <summary>A piece refused this many frames running is given its smallest unit on the last of them.</summary>
        public const int StarveFrames = 4;
        /// <summary>Tools and probes: the budget a frame in ms (0 or less: the platform's).</summary>
        public static float BudgetForTools = -1f;

        static readonly float[] want = new float[Count], spentBy = new float[Count];
        static readonly int[] askedFrame = new int[Count], refused = new int[Count];
        static readonly bool[] ran = new bool[Count];
        static int frame = int.MinValue;
        static float spent, budget;
        // The AIMD: its budget (-1: not started), the last frame times (ms, a ring of consecutive frames), their mean as last judged
        // (-1: none yet), the plateau (0: none yet), the frame of the last halving; and a tally of the budget for the logs (Summary).
        static float aimd = -1f, meanFrameMs = -1f, plateauMs;
        static readonly float[] frameTimes = new float[SmoothFrames];
        static int frameTimeCount, frameTimeNext, halvedFrame = int.MinValue, halvings, tallyFrames;
        static float tallyMs, tallyMinMs = float.MaxValue, tallyMaxMs;
        // H7 (技术美术's handheld rows; Red 2026-12-10 16:00:40 "全部按推荐"): a handheld is judged against its own title frame, not
        // 1000 / targetFrameRate. A phone that cannot hold the target rate with the budget at its floor (P2: the budget sat at FloorMs
        // and the prompt waited >= 84 s) records those floor frames (1 ms of work at most); once DeviceFrames are in, their median is
        // the period the AIMD judges (+ OverMs), so the budget grows in the slack of the frame the device really keeps, up to
        // HandheldBudgetMs. A device that holds the target rate records none and keeps the target's period; HandheldFastFrames frames
        // in a row inside it clear the device frame again.
        public const int DeviceFrames = 30, HandheldFastFrames = 120;
        static readonly float[] deviceRing = new float[DeviceFrames], deviceScratch = new float[DeviceFrames];
        static int deviceCount, deviceNext, fastRun;
        static float deviceFrameMs = -1f;
        /// <summary>H7: the handheld's own title frame the AIMD judges (ms; -1: none yet, the target's period is judged).</summary>
        public static float DeviceFrameMs => deviceFrameMs;
        // Diagnostics (OwnMs): when this frame's scripts began (FrontRoomsTitleClock) and the span to the game camera's render's end,
        // less what the pieces spent (-1: not yet).
        static long frameStartTicks;
        static int frameStartFrame = int.MinValue;
        static float ownMs = -1f, lastOwnMs = -1f;
        static bool endHooked;
        static FrontRoomsTitleClock clock;

        /// <summary>The game's own camera (FrontRooms3DGame sets it in FinishStartup): the render that holds it ends the frame's
        /// measure, whatever its target (技术美术's probe draws it into a texture). Null: a game camera drawing to the screen counts.
        /// The warm twin is another camera, so its renders never count.</summary>
        public static Camera ScreenCamera { get; set; }

        /// <summary>Diagnostics only (ms; -1 before the first measure), smoothed and the last frame's: the span from
        /// FrontRoomsTitleClock's Update to the end of the game camera's render, less what the pieces spent. It holds the waits for the
        /// render thread, the GPU and the vsync (~14 ms at 60 Hz in 技术美术's hr2 runs), so the budget does not read it.</summary>
        public static float OwnMs => ownMs;
        public static float LastOwnMs => lastOwnMs;

        /// <summary>The mean of the frame times the AIMD judged last (ms; -1 before), how many times it has halved the budget, and
        /// the plateau it set last (ms; 0: none yet).</summary>
        public static float MeanFrameMs => meanFrameMs;
        public static int Halvings => halvings;
        public static float PlateauMs => plateauMs;

        /// <summary>The budget over the frames it has run so far, for the logs: the rule, its mean, least and most, frames and halvings.</summary>
        public static string Summary
        {
            get
            {
                var rule = BudgetForTools > 0f ? "fixed for tools" : Application.isEditor && !AimdInEditor ? "the Editor's fixed" : "AIMD";
                if (tallyFrames == 0) return rule + ", not used yet";
                return rule + " " + (tallyMs / tallyFrames).ToString("0.0") + " ms a frame on average (" + tallyMinMs.ToString("0.0") + "-"
                    + tallyMaxMs.ToString("0.0") + ") over " + tallyFrames + " frames, " + halvings + " halvings"
                    + (plateauMs > 0f ? ", the last plateau " + plateauMs.ToString("0.0") + " ms" : "")
                    + (deviceFrameMs > 0f ? ", judged on the device's own " + deviceFrameMs.ToString("0.0") + " ms frame" : "");
            }
        }

        /// <summary>This frame's whole budget (ms).</summary>
        public static float FrameMs { get { Tick(); return budget; } }
        /// <summary>What is left of this frame's budget before any reservation (ms).</summary>
        public static float LeftMs { get { Tick(); return Mathf.Max(0f, budget - spent); } }
        /// <summary>What the pieces spent this frame so far (ms), and one piece's share.</summary>
        public static float SpentMs { get { Tick(); return spent; } }
        public static float SpentBy(Work w) { Tick(); return spentBy[(int)w]; }

        static void Tick()
        {
            var f = Time.frameCount;
            if (f == frame) return;
            var consecutive = f == frame + 1;
            var lastSpent = spent;
            var lastBudget = budget;
            frame = f;
            spent = 0f;
            for (var i = 0; i < Count; i++)
            {
                ran[i] = false;
                spentBy[i] = 0f;
            }
            EnsureClock();
            var cap = FrontRoomsHandheld.Active ? HandheldBudgetMs : BudgetMs;
            if (BudgetForTools > 0f) budget = BudgetForTools;
#if UNITY_EDITOR
            else if (!AimdInEditor) budget = Mathf.Min(EditorBudgetMs, cap);
#endif
            else budget = Aimd(cap, consecutive, lastSpent, lastBudget);
            tallyFrames++;
            tallyMs += budget;
            tallyMinMs = Mathf.Min(tallyMinMs, budget);
            tallyMaxMs = Mathf.Max(tallyMaxMs, budget);
        }

        // AIMD on the frame time (技术美术, 12-05 16:3x; the vote and the plateau after their AIMD probe, 16:5x). Time.unscaledDeltaTime
        // is the frame before's time; it counts only when the budget ran in that frame (consecutive), else the ring starts over and
        // the budget holds. Most of the ring over the limit (two of three; never on one frame alone): halve, and keep a plateau. None
        // over: grow, back fast to the plateau, then creep. One over: hold, so the budget stops short of the frames' limit before it
        // passes it.
        static float Aimd(float cap, bool consecutive, float lastSpent, float lastBudget)
        {
            if (aimd < 0f) aimd = StartMs;
            if (!consecutive) frameTimeCount = frameTimeNext = 0;
            else
            {
                var frameMs = Time.unscaledDeltaTime * 1000f;
                frameTimes[frameTimeNext] = frameMs;
                frameTimeNext = (frameTimeNext + 1) % SmoothFrames;
                if (frameTimeCount < SmoothFrames) frameTimeCount++;
                var period = Mathf.Max(FramePeriodMs, ShortestPeriodMs);
                if (FrontRoomsHandheld.Active) NoteDeviceFrame(frameMs, period, lastBudget);
                var limit = Mathf.Max(period, deviceFrameMs) + OverMs;
                var sum = 0f;
                var overs = 0;
                for (var i = 0; i < frameTimeCount; i++)
                {
                    sum += frameTimes[i];
                    if (frameTimes[i] > limit) overs++;
                }
                meanFrameMs = sum / frameTimeCount;
                if (frameTimeCount >= 2 && overs * 2 > frameTimeCount)
                {
                    if (halvedFrame <= frame - CoolFrames)
                    {
                        plateauMs = aimd * PlateauShare;
                        aimd *= .5f;
                        halvedFrame = frame;
                        halvings++;
                    }
                }
                else if (overs == 0 && lastBudget > 0f && lastSpent >= .5f * lastBudget)
                {
                    if (plateauMs <= 0f || halvedFrame < frame - PlateauFrames) aimd += StepMs;
                    else if (aimd < plateauMs) aimd = Mathf.Min(plateauMs, aimd + Mathf.Max(StepMs, (plateauMs - aimd) * .5f));
                    else aimd += CreepMs;
                }
            }
            return aimd = Mathf.Clamp(aimd, FloorMs, cap);
        }

        // H7: a handheld's frame with the budget at its floor and over the target's period tells the device's own title frame.
        static void NoteDeviceFrame(float frameMs, float period, float lastBudget)
        {
            if (frameMs <= period + OverMs)
            {
                if (++fastRun >= HandheldFastFrames)
                {
                    deviceFrameMs = -1f;
                    deviceCount = deviceNext = 0;
                }
                return;
            }
            fastRun = 0;
            if (lastBudget > FloorMs + .01f) return;
            deviceRing[deviceNext] = frameMs;
            deviceNext = (deviceNext + 1) % DeviceFrames;
            if (deviceCount < DeviceFrames) deviceCount++;
            if (deviceCount < DeviceFrames) return;
            Array.Copy(deviceRing, deviceScratch, DeviceFrames);
            Array.Sort(deviceScratch);
            deviceFrameMs = .5f * (deviceScratch[DeviceFrames / 2 - 1] + deviceScratch[DeviceFrames / 2]);
        }

        // The title never aims faster than 60 Hz (see the summary).
        const float ShortestPeriodMs = 1000f / 60f;

        // The frame the title aims at: the vsync's (the display's refresh over vSyncCount) where it holds, else the target frame
        // rate; uncapped desktops aim at 60 Hz or the display's, whichever is slower; handhelds use the target frame rate.
        static float FramePeriodMs
        {
            get
            {
                var hz = Screen.currentResolution.refreshRateRatio.value;
                if (hz <= 1d) hz = 60d;
                var rate = Application.targetFrameRate;
                if (Application.isMobilePlatform) return 1000f / (rate > 0 ? rate : 30);
                var vsync = QualitySettings.vSyncCount;
                if (vsync > 0) return (float)(1000d * vsync / hz);
                return rate > 0 ? 1000f / rate : (float)(1000d / Math.Min(hz, 60d));
            }
        }

        // The clock (made once, hidden, kept across scenes) and the end of a frame's screen render.
        static void EnsureClock()
        {
            if (!endHooked)
            {
                UnityEngine.Rendering.RenderPipelineManager.endContextRendering += OnEndContext;
                endHooked = true;
            }
            if (clock != null || !Application.isPlaying) return;
            var go = new GameObject("FrontRooms title budget clock") { hideFlags = HideFlags.HideInHierarchy };
            UnityEngine.Object.DontDestroyOnLoad(go);
            clock = go.AddComponent<FrontRoomsTitleClock>();
        }

        /// <summary>FrontRoomsTitleClock: this frame's scripts begin.</summary>
        internal static void FrameStart()
        {
            frameStartTicks = System.Diagnostics.Stopwatch.GetTimestamp();
            frameStartFrame = Time.frameCount;
        }

        // The end of the render that holds the game's camera (ScreenCamera, whatever its target; without it, a game camera drawing to
        // the screen; the warm twin is another camera, so its Camera.Render never counts):
        // the frame's span less what the pieces spent is the title's own cost, once a frame.
        static void OnEndContext(UnityEngine.Rendering.ScriptableRenderContext context, List<Camera> cameras)
        {
            if (frameStartFrame != Time.frameCount || cameras == null) return;
            var screen = false;
            for (var i = 0; i < cameras.Count; i++)
            {
                var c = cameras[i];
                if (c != null && (ScreenCamera != null ? c == ScreenCamera : c.cameraType == CameraType.Game && c.targetTexture == null))
                {
                    screen = true;
                    break;
                }
            }
            if (!screen) return;
            frameStartFrame = int.MinValue;
            var span = (float)((System.Diagnostics.Stopwatch.GetTimestamp() - frameStartTicks) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
            var own = Mathf.Max(0f, span - (frame == Time.frameCount ? spent : 0f));
            lastOwnMs = own;
            ownMs = ownMs < 0f || own > ownMs ? own : Mathf.Lerp(ownMs, own, .25f);
        }

        /// <summary>How long w may run now (ms): 0 = skip this frame; else at least minMs and at most wantMs (a starved piece gets
        /// minMs). Once a frame, before the slice; then Spend what it took.</summary>
        public static float Allow(Work w, float wantMs, float minMs = 0f)
        {
            Tick();
            var i = (int)w;
            want[i] = Mathf.Max(0f, wantMs);
            askedFrame[i] = frame;
            var left = budget - spent;
            for (var k = 0; k < Count; k++)
                if (Level[k] < Level[i] && !ran[k] && askedFrame[k] >= frame - 1) left -= want[k];
            var floor = Mathf.Max(minMs, .01f);
            var allow = Mathf.Min(want[i], left);
            if (allow < floor)
            {
                if (++refused[i] < StarveFrames) return 0f;
                allow = floor;
            }
            refused[i] = 0;
            return allow;
        }

        /// <summary>What w's slice took (ms), once per slice.</summary>
        public static void Spend(Work w, float ms)
        {
            Tick();
            var i = (int)w;
            var m = Mathf.Max(0f, ms);
            spent += m;
            spentBy[i] += m;
            ran[i] = true;
        }

        /// <summary>w has nothing left: no reservation for it from now on.</summary>
        public static void Idle(Work w)
        {
            var i = (int)w;
            askedFrame[i] = int.MinValue;
            refused[i] = 0;
        }

        internal static void Reset()
        {
            frame = int.MinValue;
            spent = budget = 0f;
            BudgetForTools = -1f;
            frameStartFrame = int.MinValue;
            ownMs = lastOwnMs = -1f;
            aimd = meanFrameMs = -1f;
            plateauMs = 0f;
            deviceFrameMs = -1f;
            deviceCount = deviceNext = fastRun = 0;
            frameTimeCount = frameTimeNext = halvings = tallyFrames = 0;
            halvedFrame = int.MinValue;
            tallyMs = tallyMaxMs = 0f;
            tallyMinMs = float.MaxValue;
            OverMs = DefaultOverMs;
            StepMs = DefaultStepMs;
            CoolFrames = DefaultCoolFrames;
            PlateauShare = DefaultPlateauShare;
            CreepMs = DefaultCreepMs;
            PlateauFrames = DefaultPlateauFrames;
            AimdInEditor = false;
            clock = null;
            ScreenCamera = null;
            UnityEngine.Rendering.RenderPipelineManager.endContextRendering -= OnEndContext;
            endHooked = false;
            for (var i = 0; i < Count; i++)
            {
                want[i] = spentBy[i] = 0f;
                askedFrame[i] = int.MinValue;
                refused[i] = 0;
                ran[i] = false;
            }
        }
    }

    // ---- Title-time preloads (技术美术 12-05; Red 12-05, "Yes, do it here": the Space frame's loads into the title)
    // What the slot's build and the run's start load from Resources, read asynchronously behind the running title and kept referenced
    // for the session, so the loads that follow (synchronous ones too) find them in memory and read nothing from disk. Two groups:
    // the slot's, awaited before its first chunk (BuildSlotBehindTitle), and the run's, awaited before the prompt (UpdatePromptReady).
    // The paths belong to other lines' code: each is listed with its owner and caller; an owner may preload its own and drop it here.

    // The slot's build: what its chunk steps, announcements and the station's first Updates read the first time, and nothing before
    // has (a search of the build path, 12-05 13:1x; kit models, kit slot materials and the room surfaces are in memory from
    // FrontRoomsKitLibrary.Prewarm and the map's Awake; the stair plates' Print/Stair sources are left out: FrontRoomsStairSigns
    // unloads them after each bake).
    static readonly (string path, Type type)[] SlotPreloads =
    {
        // Each door row's finish, swapped in at the first door of the row (FrontRoomsInteractableKit.Door, SwapSurface), and the
        // EXIT door's stair steel.
        ("Surfaces/Door_Frame", typeof(Material)),
        ("Surfaces/Door_Veneer_OfficeMap", typeof(Material)),
        ("Surfaces/Door_Enamel_OfficeMap", typeof(Material)),
        ("Surfaces/Door_BackOfHouse", typeof(Material)),
        ("Surfaces/Stair_DoorSteel_Map", typeof(Material)),
        ("Surfaces/Stair_SteelLeaf", typeof(Material)),
        ("Surfaces/Stair_Frame", typeof(Material)),
        ("Surfaces/Stair_Kick", typeof(Material)),
        // The renovated Level 0 | Office crossings (FrontRoomsTransitionKit.Renovation: "the 94 MB of textures load with the first
        // renovated crossing that is built").
        ("Surfaces/Wall_Compound", typeof(Material)),
        ("Surfaces/Office_Wall_Fresh", typeof(Material)),
        ("Surfaces/Office_Wall_CutIn", typeof(Material)),
        ("Surfaces/Wall_Stripped", typeof(Material)),
        ("Surfaces/Slab_Adhesive", typeof(Material)),
        ("Surfaces/Paper_Backing", typeof(Material)),
        ("Surfaces/Paper_Scrap", typeof(Material)),
        ("Surfaces/Office_Ceiling_New", typeof(Material)),
        ("Surfaces/L0_CeilingTile_Loose", typeof(Material)),
        ("Surfaces/Chalk_Blue", typeof(Material)),
        ("Surfaces/Paper_Peel", typeof(Material)),
        // Lamps (FrontRoomsLampKit): the cool lens, the Office pendant (phone and desktop prefabs, its model), the wrap lens.
        ("Surfaces/Troffer_Lens_Cool", typeof(Material)),
        (FrontRoomsLampKit.ResourceRoot + "Pendant/Prefabs/ZL_PEND_Phone", typeof(GameObject)),
        (FrontRoomsLampKit.ResourceRoot + "Pendant/Prefabs/ZL_PEND", typeof(GameObject)),
        (FrontRoomsLampKit.ResourceRoot + "Pendant/Models/ZL_PEND", typeof(GameObject)),
        (FrontRoomsLampKit.ResourceRoot + "Wrap/Materials/ZL_WrapLens_R1", typeof(Material)),
        // L11, the Q2 lamps' square troffer (lamp_square's FrontRoomsTrofferKit; A111): every tier's share, which the kit's Load
        // reads at the first L11 read (the map's or scene 4's first BuildSquare, two a Q2 lamp, or the first
        // FrontRoomsTrofferKit.SquareAvailable, through FrontRoomsMapWorld.LampFor / SquareLampsOn): the phone prefab (the lens
        // material and its maps, the phone mesh) and the model (its meshes: the kit reads them with LoadAll<Mesh>, and the model's
        // GameObject brings them all, as the pendant's above).
        (FrontRoomsTrofferKit.ResourceRoot + FrontRoomsTrofferKit.SquarePhonePrefab, typeof(GameObject)),
        (FrontRoomsTrofferKit.ResourceRoot + FrontRoomsTrofferKit.SquareModel, typeof(GameObject)),
        // Windows: the glass, its shader and the default glass type (FrontRoomsInteractableKit.Window, FrontRoomsGlassBreakable).
        ("Surfaces/Glass_Window", typeof(Material)),
        ("Rendering/FrontRoomsGlass", typeof(Shader)),
        ("Rendering/GlassProfiles/Annealed6", typeof(FrontRoomsGlassTypeProfile)),
        // The station's TV and paper, built in their first Updates once the props stand (FrontRoomsScreenVideo,
        // FrontRoomsStationTvLight, FrontRoomsStationPaper).
        ("Media/CRT_AdSurface", typeof(Material)),
        (FrontRoomsStationTvLight.TrackResource, typeof(TextAsset)),
        (FrontRoomsStationPaper.DatesResource, typeof(TextAsset)),
        // First touches (the read-only sweep of 12-05 15:4x against 技术美术's probes: renderer and cell steps of 9-88 ms reading files
        // with no loader in them). The plan loads these surfaces synchronously, which brings the Material alone; their textures are
        // read in the step that first touches them (AddRenderer's HasProperty / IsKeywordEnabled; renderer #40 of the door chunk is the
        // station floor in every run). Asked for here as the textures themselves, largest first: the station's floor and walls, the
        // Office surfaces, the station paper (4096), the renovation primer, the window glass's grime.
        ("Surfaces/Textures/Run_VCT_A", typeof(Texture2D)),
        ("Surfaces/Textures/Run_VCT_N", typeof(Texture2D)),
        ("Surfaces/Textures/Run_VCT_S", typeof(Texture2D)),
        ("Surfaces/Textures/Rooms_FloorSwirl_D", typeof(Texture2D)),
        ("Surfaces/Textures/Rooms_FloorMarks_W", typeof(Texture2D)),
        ("Surfaces/Textures/MacroWear_M", typeof(Texture2D)),
        ("Surfaces/Textures/Office_CarpetTile_A", typeof(Texture2D)),
        ("Surfaces/Textures/Office_CarpetTile_N", typeof(Texture2D)),
        ("Surfaces/Textures/Office_CarpetTile_S", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Stains_W", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Ceiling2x2_A", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Ceiling2x2_N", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Ceiling2x2_S", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Drywall_A", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Drywall_N", typeof(Texture2D)),
        ("Surfaces/Textures/Office_Drywall_S", typeof(Texture2D)),
        ("Surfaces/Textures/Office_WallBase_W", typeof(Texture2D)),
        ("Surfaces/Textures/Office_PaintStipple_D", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_StationPaper_A", typeof(Texture2D)),
        ("Surfaces/Textures/Wall_Primer_A", typeof(Texture2D)),
        ("Surfaces/Textures/Wall_Primer_N", typeof(Texture2D)),
        ("Surfaces/Textures/Wall_Primer_S", typeof(Texture2D)),
        ("Surfaces/Textures/GlassSmear_N", typeof(Texture2D)),
        ("Surfaces/Textures/GlassGrime_M", typeof(Texture2D)),
        // Their materials, and the kit slot materials the transition kits and the pool copy (the sweep's list).
        ("Surfaces/Station_Floor", typeof(Material)),
        ("Surfaces/Station_Wall", typeof(Material)),
        ("Surfaces/Office_Carpet", typeof(Material)),
        ("Surfaces/Office_Ceiling", typeof(Material)),
        ("Surfaces/Office_Wall", typeof(Material)),
        ("Surfaces/Prop_StationPaper", typeof(Material)),
        ("Surfaces/Wall_Primer", typeof(Material)),
        ("Surfaces/Trans_AluminiumSatin", typeof(Material)),
        ("Surfaces/Prop_SteelBrown", typeof(Material)),
        ("Surfaces/Prop_PlasticWhite", typeof(Material)),
        ("Surfaces/Prop_PlasticBeige", typeof(Material)),
        ("Surfaces/Painted_Metal", typeof(Material)),
        ("Surfaces/Prop_PlasticGrey", typeof(Material)),
        ("Surfaces/Prop_TapeBeige", typeof(Material)),
        // The door, EXIT and window kits' own textures (技术美术's final probe 12-05 16:1x: the slot cell (1, 9) #15, the reception's
        // E2 edge, read 56 ms of files with a 5-6 ms texture upload). FrontRoomsKitLibrary.Prewarm loads the kits and their slot
        // materials synchronously, which brings each Material alone; a door's first dress touches the textures. The floor-1 door rows
        // (L0-F wood, OF-F steel, BH-F louvre, the reception gate RC), the EXIT sign and crossbar, the window frames, from their FBX
        // remaps; largest first.
        ("Surfaces/Textures/DoorVeneer_A", typeof(Texture2D)),
        ("Surfaces/Textures/DoorVeneer_N", typeof(Texture2D)),
        ("Surfaces/Textures/DoorVeneer_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_WoodOak_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_WoodOak_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_WoodOak_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_WoodWalnut_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_WoodWalnut_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_WoodWalnut_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_SteelBrown_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_SteelBrown_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_SteelBrown_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_SteelBlack_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_SteelBlack_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_SteelBlack_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_PlasticBlack_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_PlasticBlack_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_PlasticBlack_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_PlasticWhite_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_PlasticWhite_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_PlasticWhite_S", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_Aluminium_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_Aluminium_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_Aluminium_S", typeof(Texture2D)),
        ("Surfaces/Textures/PaintedMetal_A", typeof(Texture2D)),
        ("Surfaces/Textures/PaintedMetal_N", typeof(Texture2D)),
        ("Surfaces/Textures/PaintedMetal_S", typeof(Texture2D)),
        ("Surfaces/Textures/DoorWear_BackOfHouseMap", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_KickPlate630_A", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_KickPlate630_N", typeof(Texture2D)),
        ("Surfaces/Textures/Prop_KickPlate630_S", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Face_A", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Face_N", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Face_S", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Enamel_A", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Enamel_N", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Enamel_S", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Diffuser_A", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Diffuser_E", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Diffuser_F", typeof(Texture2D)),
        ("Surfaces/Textures/ExitSign_Diffuser_S", typeof(Texture2D)),
        ("Surfaces/Textures/Run_ExitSign_A", typeof(Texture2D)),
        ("Surfaces/Textures/Run_ExitSign_E", typeof(Texture2D)),
        // Kit models a build step instances first: window frames (window dressed and announced), the keys, the station's props, the
        // Office records, the renovation props.
        (FrontRoomsKitLibrary.ModelFolder + "Kit_WindowFrame_Steel", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_WindowFrame_Wood", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_Key_RoundBow", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_KeyRing", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_Key_Zone_Nickel", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_KeyTag_Long_White", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_KeyTag_Round_White", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_JacketDraped", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_SecurityLetters", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_OutletDuplex", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_CRTTV_Station", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TaskChair_Charcoal", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_FireAnnunciator", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_KeySwitchPlate", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TVCords", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_JackF", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TVWallBracket", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_KeyCabinet_Putty", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StationCounter_Run120", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StationCounter_Run075", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_ConduitRun_StationKey", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_HookHeavy", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StationCounter_End", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_CoffeeCup", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_RegisterBook", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_Ashtray", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_DeskBlotter", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_BinderPostOrders", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_NoticeBoard", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_Clipboard_Wall", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_DeskPhone_Corded", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_RadioCharger", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_Clipboard", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_WallClock", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TentCard", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StackChair_Stack6", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StackChair_Stack6_Charcoal", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StackChair_Stack6_Teal", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_OpenShelfFile_Gappy", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_OpenShelfFile", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_LateralFile_4_Open", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_LateralFile_5", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_PanelFreestanding_1350", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_RecordsCarton_Sagging", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_RecordsCarton_Stack5", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_LateralFile_4", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_PanelFreestanding_1650", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_LateralFile_2", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_RecordsCarton_Stack3", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TransBucket", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TransDropCloth", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TransPaintTray", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_TransTileBox", typeof(GameObject)),
        (FrontRoomsKitLibrary.ModelFolder + "Kit_StepStool", typeof(GameObject)),
    };

    // L11's desktop share (lamp_square's FrontRoomsTrofferKit; A111): what the kit's LoadDesktop reads at its first desktop build,
    // the desktop prefab (the housing on the shared trim sheet; the lens's two slots, the second Troffer_L11_LensDepth with
    // FrontRooms/TrofferLensDepth and its depth map) and the soil prefab (the stain). The depth lens's material and shader come
    // with the desktop prefab; they are listed by path, as the window glass's are (the kit has no constant for them). Asked for
    // only off the phone tier (StartTitlePreloads), as the kit loads it: a phone never holds the housing's and the soil's textures.
    static readonly (string path, Type type)[] SquareDesktopPreloads =
    {
        (FrontRoomsTrofferKit.ResourceRoot + FrontRoomsTrofferKit.SquareDesktopPrefab, typeof(GameObject)),
        (FrontRoomsTrofferKit.ResourceRoot + FrontRoomsTrofferKit.SquareSoilPrefab, typeof(GameObject)),
        (FrontRoomsTrofferKit.ResourceRoot + "Materials/Troffer_L11_LensDepth", typeof(Material)),
        ("Rendering/FrontRoomsTrofferLensDepth", typeof(Shader)),
        // L03's desktop share too (the kit's LoadDesktop for L03: the housing prefab and the soil). Today the title stream builds L03
        // and loads it there; once the game visual line's Q3 flips ForCell, the title builds only L11, while the map's Tall cells and
        // any failed pair still hang L03, so the first of them would load it inside a chunk's build step (asked by that line's Q3, 12-19).
        (FrontRoomsTrofferKit.ResourceRoot + FrontRoomsTrofferKit.DesktopPrefab, typeof(GameObject)),
        (FrontRoomsTrofferKit.ResourceRoot + FrontRoomsTrofferKit.SoilPrefab, typeof(GameObject)),
    };

    // The run's start: what StartRunInPlace and the MapRunStarted handlers load (the search of 12-05 12:5x; everything else there was
    // already in memory: kit models from FrontRoomsKitLibrary.Prewarm in Awake, the MapPrebuilt dressers' textures, fonts, reflections).
    static IEnumerable<(string path, Type type)> RunStartPreloads()
    {
        // FrontRoomsCueInk.Bind (FrontRoomsWayCueDriver, MapRunStarted): the wall cue's flipbook, 16 slices of 2048 (phones 1024), the
        // largest load at Space. Its LoadAsync at Space then completes at once.
        yield return (FrontRoomsCueInk.DefaultCue, typeof(Texture2DArray));
        // 交互设计's phone files (the strip's atlas and the legends, the VISITOR face and the icons, the language's CJK face) are no
        // longer here: FrontRoomsPhoneView.WarmStatics asks for them itself (its first step, Resources.LoadAsync) and reads and unloads
        // them as Begin would (land_warmstatics 12-05 14:56; their "cleaner variant"). RunPhoneWarm runs it right after this group is
        // asked for, and the prompt waits for it.
    }

    // ---- 交互设计's phone statics (FrontRoomsPhoneView.WarmStatics, land_warmstatics 12-05 14:56): what the phone's Begin and the
    // run's first Layout would read and make in the Space frame (about 4-8 ms Latin, 4.5-9.5 CJK, 4-5 MB of garbage by their
    // estimates), done behind the running title, one MoveNext a frame, after the run's preloads are asked for (RequestRunPreloads:
    // the end of the budgeted build, its failure path, or at once with no slot). The prompt waits for it (UpdatePromptReady). Space
    // stops it (Begin finishes what is left from memory, never worse than before); a retry or WebGL never starts it.

    /// <summary>The longest the prompt waits for the phone's statics in players (logged); theirs waits at most 20 s for its files.</summary>
    public const float PhoneWarmCapSeconds = 30f;

    IEnumerator phoneWarm;
    bool phoneWarmDone = true;

    void StartPhoneWarm()
    {
        if (phoneWarm != null || mapPlay) return;
        IEnumerator run = null;
        try { run = FrontRoomsPhoneView.WarmStatics(); }
        catch (Exception e) { Debug.LogException(e); }
        if (run == null) return;
        phoneWarm = run;
        phoneWarmDone = false;
        StartCoroutine(RunPhoneWarm(run));
    }

    IEnumerator RunPhoneWarm(IEnumerator run)
    {
        var from = Time.realtimeSinceStartup;
        var steps = 0;
        string stop = null;
        while (phoneWarm == run)
        {
            // One step a frame, from the next frame on (this one carried the build's last step).
            yield return null;
            if (mapPlay)
            {
                stop = "stopped by Space (Begin finishes it)";
                break;
            }
            // The shared title budget (TitleBudget, level 3): a frame it refuses is skipped (each step is about 3 ms by 交互设计's estimate).
            if (TitleBudget.Allow(TitleBudget.Work.PhoneStatics, 3f, 1f) <= 0f) continue;
            var more = false;
            var stepFrom = System.Diagnostics.Stopwatch.GetTimestamp();
            try { more = run.MoveNext(); }
            catch (Exception e)
            {
                Debug.LogException(e);
                stop = "stopped by an exception (logged)";
            }
            TitleBudget.Spend(TitleBudget.Work.PhoneStatics, (float)((System.Diagnostics.Stopwatch.GetTimestamp() - stepFrom) * 1000.0
                / System.Diagnostics.Stopwatch.Frequency));
            steps++;
            if (!more) break;
#if !UNITY_EDITOR
            if (Time.realtimeSinceStartup - from > PhoneWarmCapSeconds)
            {
                stop = "stopped at the " + PhoneWarmCapSeconds.ToString("0") + " s cap (Begin finishes it)";
                break;
            }
#endif
        }
        TitleBudget.Idle(TitleBudget.Work.PhoneStatics);
        if (phoneWarm == run) phoneWarm = null;
        DisposeWarmPass(run);
        phoneWarmDone = true;
        Log("PHONE · statics " + (stop ?? "warmed") + " in " + steps + " steps, " + ((Time.realtimeSinceStartup - from) * 1000f).ToString("0")
            + " ms behind the title");
        UpdatePromptReady();
    }

    /// <summary>The longest the slot's build, and then the prompt, wait for their preloads (logged when reached).</summary>
    public const float PreloadWaitCapSeconds = 20f;

    static readonly List<UnityEngine.Object> titlePreloaded = new List<UnityEngine.Object>();
    readonly List<ResourceRequest> slotPreloadRequests = new List<ResourceRequest>();
    readonly List<ResourceRequest> runPreloadRequests = new List<ResourceRequest>();
    float runPreloadWaitFrom = -1f;
    bool runPreloadsRequested, loadingPriorityHeld;
    ThreadPriority loadingPriorityBefore;

    // The slot's group now, the run's once the slot is built (RequestRunPreloads): one at a time, because a synchronous load waits on
    // the persistent manager's lock behind an async one (技术美术 12-05: 300 ms at the build's start behind the 85 MB cue flipbook).
    // The main thread's share of async loading is held at 4 ms a frame (BelowNormal) meanwhile, so the title keeps its frame rate;
    // EndTitlePreloads gives the priority back.
    void StartTitlePreloads(bool slot)
    {
        HoldLoadingPriority();
        if (!slot)
        {
            RequestRunPreloads();
            return;
        }
        foreach (var (path, type) in SlotPreloads) Request(slotPreloadRequests, path, type, 1);
        // L11's desktop share (SquareDesktopPreloads): never on the phone tier, which never builds it.
        if (!FrontRoomsTrofferKit.PhoneTier)
            foreach (var (path, type) in SquareDesktopPreloads) Request(slotPreloadRequests, path, type, 1);
        // The EXIT sign's copy for the applied language (FrontRoomsWorldText; English has none): mounted at N's north edge, its model
        // and its sidecar were read synchronously in that cell step (the sweep, 12-05 15:4x).
        var code = FrontRoomsWorldText.AppliedCode;
        if (!string.IsNullOrEmpty(code) && code != FrontRoomsWorldText.English)
            foreach (var kit in new[] { "Kit_ExitSign_End", "Kit_ExitSign" })
            {
                Request(slotPreloadRequests, FrontRoomsWorldText.Root + code + "/" + FrontRoomsKitLibrary.ModelFolder + kit, typeof(GameObject), 1);
                Request(slotPreloadRequests, FrontRoomsWorldText.Root + code + "/" + FrontRoomsKitLibrary.ModelFolder + kit, typeof(TextAsset), 1);
            }
        // 游戏视觉's stairwell (FrontRoomsStairWork.SlotPreloads, 12-05 15:36): the EXIT step's 24 materials, then the stair plates'
        // sources for the applied language in bake order (about 55 MB for English; their bakes unload the sources once the queue goes
        // idle, Resources.UnloadAsset, so this group's references keep only the materials' worth).
        foreach (var (path, type) in FrontRoomsStairWork.SlotPreloads()) Request(slotPreloadRequests, path, type, 1);
    }

    // The run's group, after the slot's build (or at once with no slot): only Space needs it, and the prompt waits for it. The
    // phone's statics start with it (StartPhoneWarm: 交互设计's contract puts them after this request).
    void RequestRunPreloads()
    {
        if (runPreloadsRequested) return;
        runPreloadsRequested = true;
        HoldLoadingPriority();
        foreach (var (path, type) in RunStartPreloads())
        {
            if (cueRequested && path == FrontRoomsCueInk.DefaultCue) continue;   // asked for under the curtain
            Request(runPreloadRequests, path, type, 0);
        }
        StartPhoneWarm();
    }

    // The cue flipbook under the startup curtain (FinishStartup), at the loader's high priority while nothing shows; it joins the
    // run's group, which the prompt waits for.
    bool cueRequested;

    void RequestCueUnderCurtain()
    {
        if (cueRequested) return;
        cueRequested = true;
        if (!loadingPriorityHeld)
        {
            loadingPriorityBefore = Application.backgroundLoadingPriority;
            loadingPriorityHeld = true;
        }
        Application.backgroundLoadingPriority = ThreadPriority.High;
        Request(runPreloadRequests, FrontRoomsCueInk.DefaultCue, typeof(Texture2DArray), 0);
    }

    void HoldLoadingPriority()
    {
        if (loadingPriorityHeld) return;
        loadingPriorityBefore = Application.backgroundLoadingPriority;
        Application.backgroundLoadingPriority = ThreadPriority.BelowNormal;
        loadingPriorityHeld = true;
    }

    static void Request(List<ResourceRequest> group, string path, Type type, int priority)
    {
        var request = Resources.LoadAsync(path, type);
        if (request == null) return;
        request.priority = priority;
        group.Add(request);
    }

    // True once every request of the group is done; the loaded assets are kept (titlePreloaded) and the group emptied.
    static bool PreloadGroupDone(List<ResourceRequest> group)
    {
        for (var i = 0; i < group.Count; i++)
            if (group[i] != null && !group[i].isDone) return false;
        for (var i = 0; i < group.Count; i++)
            if (group[i] != null && group[i].asset != null) titlePreloaded.Add(group[i].asset);
        group.Clear();
        return true;
    }

    // The preloads are over (the prompt shows, Space came, or the game goes): the loading priority as it was.
    void EndTitlePreloads()
    {
        if (!loadingPriorityHeld) return;
        loadingPriorityHeld = false;
        Application.backgroundLoadingPriority = loadingPriorityBefore;
    }

    /// <summary>How far the managed heap is grown under the startup curtain before the budgeted build (handhelds half of it).</summary>
    public const int PreGrowHeapMegabytes = 128;

    // Megabyte blocks, dropped on return: the next collection frees them and the heap keeps the room (no inlining, so nothing keeps
    // them alive in the caller's frame).
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
    static void GrowHeapBlocks(int megabytes)
    {
        var blocks = new byte[Math.Max(0, megabytes)][];
        for (var i = 0; i < blocks.Length; i++) blocks[i] = new byte[1 << 20];
    }

    // ---- The title-start trace (技术美术 12-05: the first frames the title runs allocated ~178 MB with 21 collections, outside the steps).
    // From the plan for TraceTitleStartFrames frames, each frame that allocates over 1 MB on the main thread or runs over 25 ms is
    // logged with its parts: the title's room stream, the slot's steps, the slot map's own Update, and the rest (other scripts' Update,
    // LateUpdate, coroutines, the render's managed side). The plan and every MapPrebuilt handler over 5 ms or 1 MB are logged on their own.
    const int TraceTitleStartFrames = 15;
    int traceFramesLeft;
    long traceFrameBytesFrom, tracePlanBytes, traceStreamBytes, traceStepsBytes, traceSectionBytes;
    double tracePlanMs, traceStreamMs, traceStepsMs;
    float traceFrameFrom;
    int traceGcFrom, traceFrameIndex;
    readonly System.Diagnostics.Stopwatch traceSectionWatch = new System.Diagnostics.Stopwatch();

    void TraceBegin()
    {
        if (traceFramesLeft <= 0) return;
        traceSectionWatch.Restart();
        traceSectionBytes = HeapNow();
    }

    void TraceEnd(ref double ms, ref long bytes)
    {
        if (traceFramesLeft <= 0) return;
        ms += traceSectionWatch.Elapsed.TotalMilliseconds;
        bytes += HeapNow() - traceSectionBytes;
    }

    // At the top of the game's Update: the frame that just ended, if it was heavy, then a fresh frame.
    void TraceTitleStartFrame()
    {
        if (traceFramesLeft <= 0) return;
        var now = Time.realtimeSinceStartup;
        var bytesNow = HeapNow();
        var gcNow = GC.CollectionCount(0);
        if (traceFrameIndex > 0)
        {
            var frameBytes = bytesNow - traceFrameBytesFrom;
            var frameMs = (now - traceFrameFrom) * 1000f;
            if (frameBytes > 1 << 20 || frameMs > 25f)
            {
                var slot = prebuiltMap;
                var slotBytes = slot != null ? slot.LastUpdateBytes : 0;
                Log("TITLE START · frame +" + traceFrameIndex + " (" + Time.frameCount + "): " + frameMs.ToString("0") + " ms, " + Mb(frameBytes)
                    + " heap growth, " + (gcNow - traceGcFrom) + " collections · stream " + traceStreamMs.ToString("0.0") + " ms / " + Mb(traceStreamBytes)
                    + " · slot steps " + traceStepsMs.ToString("0.0") + " ms / " + Mb(traceStepsBytes) + " · slot map Update "
                    + (slot != null ? slot.LastUpdateMs.ToString("0.0") : "-") + " ms / " + Mb(slotBytes) + " · the rest "
                    + Mb(frameBytes - traceStreamBytes - traceStepsBytes - slotBytes));
            }
            traceFramesLeft--;
        }
        traceFrameIndex++;
        traceFrameFrom = now;
        traceFrameBytesFrom = bytesNow;
        traceGcFrom = gcNow;
        traceStreamMs = traceStepsMs = 0d;
        traceStreamBytes = traceStepsBytes = 0;
    }

    static string Mb(long bytes) => (bytes / 1048576d).ToString("0.0") + " MB";

    // The managed heap's used size, for the trace's MB figures. Unity's Boehm GC reports 0 for GC.GetAllocatedBytesForCurrentThread
    // (技术美术 12-05: every figure read 0), so a section's figure is the heap's growth over it, at heap-block grain; a collection
    // inside it shows as less, or below zero (each heavy frame's line also counts its collections).
    static long HeapNow() => GC.GetTotalMemory(false);

    // A single step longer than this is logged with its name (StepLabel), at most SlowStepLogs times a build.
    const float SlowStepMs = 8f;
    const int SlowStepLogs = 40;

    // Where the slot is built at a cold start: by default during the running title in budgeted steps (L2); tools (the probe): 1
    // behind the held title after the lift in one go, 2 in L1's order under the curtain.
    static bool SlotDuringTitle => PrebuildAllowed && TitleLoadingForTools < 0;
    static bool SlotAfterLift => PrebuildAllowed && TitleLoadingForTools == 1;
    static bool SlotUnderCurtain => PrebuildAllowed && TitleLoadingForTools >= 2;

    // L2's budgeted build: under way (the prompt waits; an Editor Space stops it), its steps, and a slot complete enough for Space;
    // every chunk standing (PrebuildSteps done: the twin's pass and the trim may still run), which is enough for an Editor Space.
    bool slotBuilding, prebuiltComplete, slotChunksStand;
    IEnumerator slotSteps;

    // L2 keeps the slot for Space (AttachPrebuilt) with only the start door's window, as Space would build it: the walk's chunks
    // beyond it go now, so the title holds no more than that (a handheld's memory) and Space drops nothing. Their objects go at the
    // end of this frame; the caller collects after it.
    string TrimSlotForSpace()
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var trimmed = prebuiltMap.TrimToWindow();
        return ", " + prebuiltMap.BuiltChunkCount + " chunks kept for Space (" + trimmed + " beyond the door's window trimmed in "
            + watch.ElapsedMilliseconds + " ms)";
    }

    // The title runs (no longer held). The prompt follows once nothing it waits for is left (UpdatePromptReady).
    void MarkStartupReady()
    {
        loadingBehindLogo = false;
        startupReady = true;
        UpdatePromptReady();
    }

    /// <summary>
    /// The prompt's conditions, asked every title frame (UpdateTitleSequence) and when one of them changes: the title runs, no slot
    /// is being built behind it, the run's preloads are in, the phone's statics are warm (RunPhoneWarm), and in players the shader
    /// warm-up is done (FrontRoomsShaderPrewarm.Done; 技术美术 12-05: a Space
    /// right after the prompt otherwise met 4 s of pipeline creation). The Editor does not wait for the warm-up (Space stays early
    /// there). A warm-up still running <see cref="PromptWarmCapSeconds"/> after the rest is ready shows the prompt anyway (logged).
    /// </summary>
    void UpdatePromptReady()
    {
        if (promptReady || !startupReady || slotBuilding) return;
        // The run's start reads nothing synchronously at Space: what it loads is read asynchronously first (StartTitlePreloads).
        if (!PreloadGroupDone(runPreloadRequests))
        {
            if (runPreloadWaitFrom < 0f) runPreloadWaitFrom = Time.unscaledTime;
            if (Time.unscaledTime - runPreloadWaitFrom < PreloadWaitCapSeconds) return;
            Log("PROMPT · the run's assets were still loading after " + PreloadWaitCapSeconds.ToString("0") + " s: the prompt shows anyway");
            runPreloadRequests.Clear();
        }
        // 交互设计's phone statics (RunPhoneWarm, its own cap in players), with the loading priority still held for their files.
        if (!phoneWarmDone) return;
        EndTitlePreloads();
        if (!ShadersWarmForPrompt)
        {
            if (promptWaitFrom < 0f) promptWaitFrom = Time.unscaledTime;
            if (Time.unscaledTime - promptWaitFrom < PromptWarmCapSeconds) return;
            Log("PROMPT · the shader warm-up is not done " + PromptWarmCapSeconds.ToString("0") + " s after the title was ready: the prompt shows anyway");
        }
        MarkPromptReady();
    }

    // The prompt may show (the desktop legend 1 s after, TAP TO START on touch) and Space starts the run.
    void MarkPromptReady()
    {
        promptReady = true;
        startupReadyAt = Time.unscaledTime;
        FrontRoomsHandheld.StartupReadyAt = FrontRoomsTouchMotion.Now;
        FrontRoomsHandheld.StartupReady = true;
        if (promptWaitFrom >= 0f)
            Log("PROMPT · ready after waiting " + (Time.unscaledTime - promptWaitFrom).ToString("0.0") + " s for the shader warm-up");
    }

    // Players: the prompt waits for the shader warm-up. The Editor: no (its late warm-ups can take minutes; Space stays early there).
    static bool ShadersWarmForPrompt
    {
        get
        {
#if UNITY_EDITOR
            return true;
#else
            return FrontRoomsShaderPrewarm.Done;
#endif
        }
    }

    /// <summary>The longest the prompt waits for the shader warm-up once everything else is ready (players).</summary>
    public const float PromptWarmCapSeconds = 60f;

    // The prompt has shown (true from the start when the title is not loaded behind the logo); since when it waits for the warm-up.
    bool promptReady = true;
    float promptWaitFrom = -1f;

    /// <summary>The title prompt may show and Space starts the run (UpdatePromptReady).</summary>
    bool TitlePromptReady => promptReady;

    /// <summary>
    /// Space before the title finished loading behind the logo. Players wait for the prompt. The Editor starts at once (Red: Space
    /// stays allowed early there, for a play test right after a shader landing, when the pass can take minutes): the pass is stopped,
    /// the curtain eased out, and whatever is not warm yet compiles where it is first drawn, as before this landing. Once every chunk
    /// of the slot stands (the twin's pass or the trim still running; 技术美术 12-05 14:2x: the twin took 24-104 s in the clone Editor)
    /// the slot counts as complete: Space takes it and AttachPrebuilt trims it, so no chunk is built at Space. Part way through the
    /// chunk steps the slot is discarded and the run built as before.
    /// </summary>
    bool StartBeforeReady()
    {
#if UNITY_EDITOR
        if (promptReady) return false;
        EndTitleFirst();
        var attach = slotBuilding && slotChunksStand && prebuiltMap != null;
        Log("START · before the title finished loading (the Editor allows it) · "
            + (attach ? "every chunk of the slot stands" + (warmPassRun != null ? ", the warm pass stopped" : "")
                + (slotScanRun != null ? ", the glass scan stopped (Glass RT goes on in play)" : "") + ": Space takes it, trimmed at the attach"
            : warmPassRun != null ? "warm pass stopped"
            : slotBuilding ? "the slot's budgeted build stopped part way (the run is built as before)"
            : prebuiltMap != null ? "slot built" : "slot not built yet") + " · what is not warm yet compiles where it is first drawn");
        StopWarmPass("stopped by Space before ready (Editor)");
        StopSlotScan("stopped by Space before ready (Editor)");
        EndTitlePreloads();
        if (attach)
        {
            // The trim part way, if it had begun: AttachPrebuilt's TrimToWindow drops what it left.
            if (slotSteps is IDisposable steps) steps.Dispose();
            slotSteps = null;
            prebuiltComplete = true;
        }
        // The budgeted build stops here. Part way through the chunk steps StartRunInPlace finds the slot incomplete, discards it and
        // builds the run as before.
        slotBuilding = false;
        startupCurtainTarget = 0f;
        MarkStartupReady();
        return true;
#else
        return false;
#endif
    }

    /// <summary>
    /// L1: the floor-1 start level built whole in the slot, as StartRunInPlace's map half builds it behind the title's second door,
    /// with nothing of the run wired: the map lives in prebuiltMap until Space takes it (never in map before that; StartRunInPlace's
    /// helpers read map only for the length of this call), streams round a stand-in at the door, and is held inert by Prebuilding (no keys, no Run! rooms,
    /// no drops; wall rows and room tone off, the scene's fill left on). The start lamps stay at 0 except under the warm pass's
    /// WarmLamps. Nothing here is seen: the slot is past the title camera's far plane. With <paramref name="buildNow"/> false (L2 by
    /// default) only the plan is made and the slot begun round its stand-in; BuildSlotBehindTitle builds it in budgeted steps.
    /// </summary>
    void PrebuildRun(bool buildNow = true)
    {
        if (!PrebuildAllowed || prebuiltMap != null || roomStream == null || mapPlay) return;
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var profile = levelProfile != null ? levelProfile : FrontRoomsLevelProfile.Default;
        var seed = profile.runSeed != 0 ? profile.runSeed : UnityEngine.Random.Range(1, int.MaxValue);
#if UNITY_EDITOR
        if (autopilot && autopilotSeed != 0) seed = autopilotSeed;
#endif
        FrontRoomsMapWorld slot = null;
        var runMap = map;
        var built = 0;
        try
        {
            slot = FrontRoomsMapWorld.CreateEmbedded(transform, profile, seed);
            slot.gameObject.name = "Level 0 map (prebuilt slot)";
            slot.Prebuilding = true;
            map = slot;
            ConfigureBodyDoors(profile);
            slot.KeyPickupNeedsE = true;
            var centerX = roomStream.CenterX;
            var doorZ = FrontRoomsRoomStream.RoomLength * (SlotDoorK + .5f);
            var rows = FrontRoomsStartGroup.CanonicalStripRows;
            stationPlan = PlanStation(profile, centerX, doorZ);
            var root = stationPlan != null ? StationRoot(stationPlan) : MapRootFor(slot, centerX, doorZ, rows);
            slot.transform.SetPositionAndRotation(root + SlotOffset, Quaternion.identity);
            var doorPoint = new Vector3(centerX, 0f, doorZ) + SlotOffset;
            var half = MapGrid.CellSize * .5f;
            startDoorCell = slot.CellOf(doorPoint + new Vector3(0f, 0f, half));
            var rearCell = slot.CellOf(doorPoint + new Vector3(0f, 0f, half - rows * MapGrid.CellSize));
            var startArea = new RectInt(startDoorCell.x - StartAreaHalfCells, rearCell.y, StartAreaHalfCells * 2 + 1, startDoorCell.y - rearCell.y);
            slot.SetStartArea(startArea, startDoorCell);
            // Red 2026-12-09: floor 1's key cabinet held shut from its first build until the sign-in (FrontRooms3DGame.Reception.cs).
            ReceptionHoldCabinet(profile);
            if (stationPlan != null) HoldStation();
            ReceptionRunBegin(profile);
            floor = 1;
            floorSeed = seed;
            StairRunBegin(profile);
            PlanExit(new CellRect(startArea.x, startArea.y, startArea.width, startArea.height), startDoorCell);
            prebuiltStairwell = exitStairwell;
            prebuiltShell = exitShell;
            exitStairwell = null;
            exitShell = null;
            prebuiltMap = slot;
            prebuiltSeed = seed;
            Slot = new PrebuiltSlot(slot, stationPlan != null, stationPlan != null ? stationPlan.layout : default, doorPoint);
            RaiseSlotEvent(MapPrebuilt, slot);
            prebuiltStandIn = new GameObject("Prebuilt slot stand-in").transform;
            prebuiltStandIn.SetParent(transform, false);
            prebuiltStandIn.position = doorPoint - new Vector3(0f, 0f, half);
            slot.StreamFocus = slot.CellCenter(startDoorCell);
            slot.StartLampsNorth = 0f;
            slot.StartLampsSouth = 0f;
            slot.Begin(prebuiltStandIn, buildNow);
            if (buildNow) built = slot.PrebuildWindow(SlotChunks(startDoorCell));
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            Log("PREBUILD · failed (logged above): the title runs and Space builds the run as before");
            // On the title the run has no stairwell or shell yet: one there now is the slot's, made before the throw.
            if (exitStairwell != null) prebuiltStairwell = exitStairwell;
            if (exitShell != null) prebuiltShell = exitShell;
            exitStairwell = null;
            exitShell = null;
            DiscardPrebuilt(slot);
            return;
        }
        finally
        {
            map = runMap;
        }
        if (!buildNow)
        {
            // No collection while the title runs (a full one is a visible hitch): the budgeted build follows.
            Log("PREBUILD · slot planned at " + prebuiltMap.transform.position + " (plan root + " + SlotOffset.x.ToString("0") + " m east), door cell "
                + startDoorCell + ", seed " + seed + (stationPlan != null ? ", station" : ", no station") + " · " + watch.ElapsedMilliseconds
                + " ms · its chunks build behind the running title");
            return;
        }
        // The one-go build (tools 1): 游戏视觉's queued stair work finished now (FrontRoomsStairWork.DrainNow).
        FrontRoomsStairWork.DrainNow();
        GC.Collect();
        prebuiltComplete = true;
        Log("PREBUILD · slot at " + prebuiltMap.transform.position + " (plan root + " + SlotOffset.x.ToString("0") + " m east), door cell " + startDoorCell
            + ", seed " + seed + (stationPlan != null ? ", station" : ", no station") + " · " + prebuiltMap.BuiltChunkCount + " chunks (" + built
            + " beyond the door's window) · " + watch.ElapsedMilliseconds + " ms with GC");
    }

    // The chunks the walk from the start door through the station to the EXIT touches; PrebuildWindow builds the build radius round each.
    List<GridCoord> SlotChunks(GridCoord door)
    {
        var chunks = new List<GridCoord>();
        void Add(GridCoord cell)
        {
            var c = MapGrid.ChunkOf(cell);
            if (!chunks.Contains(c)) chunks.Add(c);
        }
        Add(door);
        if (stationPlan != null)
        {
            var l = stationPlan.layout;
            for (var y = l.station.y; y < l.station.y + l.station.h; y++)
            for (var x = l.station.x; x < l.station.x + l.station.w; x++)
                Add(new GridCoord(x, y));
            for (var i = 1; i <= l.corridor; i++) Add(l.Corridor(i));
            Add(l.e1Out);
            Add(l.e2Out);
        }
        if (exitPlan.found)
        {
            Add(exitPlan.frontCell);
            Add(exitPlan.exitCell);
        }
        return chunks;
    }

    /// <summary>
    /// The slot goes when Space cannot take it (AttachPrebuilt refused, logged) or its prebuild failed: its map is switched off at
    /// once (its wall rows let go of the shared textures before another map takes them), then destroyed with its stand-in and its
    /// EXIT's stairwell or shell. The run keeps the slot's seed (prebuiltSeed).
    /// </summary>
    void DiscardPrebuilt() => DiscardPrebuilt(prebuiltMap);

    void DiscardPrebuilt(FrontRoomsMapWorld slot)
    {
        StopWarmPass("stopped: the slot was discarded");
        StopSlotScan("stopped: the slot was discarded");
        // A budgeted build part way: its steps end, the chunk left half built is undone (and its collision job completed).
        if (slotSteps is IDisposable steps) steps.Dispose();
        slotSteps = null;
        slotBuilding = false;
        prebuiltComplete = false;
        slotChunksStand = false;
        if (slot != null) slot.AbortPrebuildSteps();
        prebuiltMap = null;
        Slot = default;
        if (slot != null)
        {
            RaiseSlotEvent(MapPrebuiltDiscarded, slot);
            slot.gameObject.SetActive(false);
            Destroy(slot.gameObject);
        }
        if (prebuiltStandIn != null) Destroy(prebuiltStandIn.gameObject);
        prebuiltStandIn = null;
        if (prebuiltStairwell != null) Destroy(prebuiltStairwell.gameObject);
        prebuiltStairwell = null;
        if (prebuiltShell != null)
        {
            var root = prebuiltShell.Root;
            prebuiltShell = null;
            if (root != null) Destroy(root.gameObject);
        }
    }

    /// <summary>
    /// L2: Space takes the slot the warm pass drew as the run's map (StartRunInPlace, before its player is made). The slot moves from
    /// 384 m east of the title to behind the terminal door by the difference of the two door points, (-384, 0, 12 (k - k0)) m less
    /// whole 192 m stream rebases. Whole cells and no turn: the start door's map cell, the plan, the carve, the station and the EXIT
    /// stay as they are, and so do the prints on the cell lattice (Surface prints are world-projected; 6 m steps keep the 0.6 / 1.2 m
    /// ceiling grid, the 0.75 m paper and the 1 m carpet on it; only the large-scale wear and the 192 m ids slide, on a level nobody
    /// has seen). The map moves with every world point it keeps (FrontRoomsMapWorld.Rebase, then its RootMoved), then the EXIT's
    /// stairwell or stair shell (the game's children: moved, not Rebased, which belongs to the floor change), then
    /// Physics.SyncTransforms (auto-sync is off). Nothing is built, re-created or re-dressed, so the run draws what the warm pass
    /// drew. The start state the prebuild set stays (station plan, reception gate, stair, EXIT plan, start door cell, floor 1 and its
    /// seed), and the run keeps the slot's seed. False with nothing changed when there is no slot or it cannot stand there (logged):
    /// the caller discards it and builds the run as before.
    /// </summary>
    bool AttachPrebuilt(Vector3 doorPoint, out Vector3 delta)
    {
        delta = Vector3.zero;
        var slot = prebuiltMap;
        // Only a complete slot (the budgeted build done, built in one go by the tools, or every chunk standing at an Editor Space);
        // one part way is discarded by the caller.
        if (slot == null || !prebuiltComplete || !Slot.Valid || Slot.map != slot) return false;
        // An Editor Space during the pass has stopped it already (StartBeforeReady); a guard, which also puts the camera back.
        StopWarmPass("stopped: Space took the slot");
        StopSlotScan("stopped: Space took the slot");
        delta = doorPoint - Slot.doorPoint;
        var half = MapGrid.CellSize * .5f;
        if (!OnPrintLattice(delta.x) || !OnPrintLattice(delta.z) || Mathf.Abs(delta.y) > .001f
            || slot.CellOf(doorPoint - delta + new Vector3(0f, 0f, half)) != startDoorCell)
        {
            Log("START · the prebuilt level cannot stand behind this door (move " + delta.ToString("F2") + ", door cell " + startDoorCell
                + "): it is discarded and the run is built as before");
            return false;
        }
        // An Editor Space before FinishStartup trimmed it: the start door's window only, as after a full start.
        slot.TrimToWindow();
        slot.WarmLamps = false;
        slot.Rebase(delta);
        if (prebuiltStairwell != null) prebuiltStairwell.transform.position += delta;
        if (prebuiltShell != null && prebuiltShell.Root != null) prebuiltShell.Root.position += delta;
        Physics.SyncTransforms();
        slot.gameObject.name = "Level 0 map";
        map = slot;
        prebuiltMap = null;
        prebuiltComplete = false;
        slotChunksStand = false;
        Slot = default;
        exitStairwell = prebuiltStairwell;
        exitShell = prebuiltShell;
        prebuiltStairwell = null;
        prebuiltShell = null;
        return true;
    }

    /// <summary>L2, where today's start begins the map: the run's player in place of the slot's stand-in (no second Begin), and
    /// the map is live from now (keys, Run! rooms, drops, wall rows).</summary>
    void HandSlotPlayer()
    {
        map.SetPlayer(playerRoot);
        map.Prebuilding = false;
        if (prebuiltStandIn != null) Destroy(prebuiltStandIn.gameObject);
        prebuiltStandIn = null;
    }

    // A move that keeps the world-projected prints on the cell lattice: whole steps of 6 m (the 3 m cells, the 0.6 / 1.2 m ceiling
    // grid, the 0.75 m paper and the 1 m carpet all divide it).
    const float PrintLattice = 6f;
    static bool OnPrintLattice(float metres) => Mathf.Abs(metres / PrintLattice - Mathf.Round(metres / PrintLattice)) < 1e-4f;

    // Each subscriber on its own, so one that throws neither stops the others nor the start; one that takes over 5 ms or grows
    // the heap by over 1 MB is logged (the title-start trace, 技术美术 12-05).
    static void RaiseSlotEvent(Action<FrontRoomsMapWorld> e, FrontRoomsMapWorld slot)
    {
        if (e == null) return;
        var watch = new System.Diagnostics.Stopwatch();
        foreach (var d in e.GetInvocationList())
        {
            watch.Restart();
            var bytes = HeapNow();
            try { ((Action<FrontRoomsMapWorld>)d)(slot); }
            catch (Exception ex) { Debug.LogException(ex); }
            bytes = HeapNow() - bytes;
            if (watch.Elapsed.TotalMilliseconds > 5d || bytes > 1 << 20)
                Debug.Log("[FrontRooms3D] TITLE START · slot handler " + (d.Method.DeclaringType != null ? d.Method.DeclaringType.Name + "." : "")
                    + d.Method.Name + " " + watch.Elapsed.TotalMilliseconds.ToString("0.0") + " ms, " + Mb(bytes) + " heap growth");
        }
    }

    // The warm pass's door part (WarmPassPromptReady); an exception reads as ready, so a broken hook never holds the prompt.
    static bool WarmDoorPartReady()
    {
        try { return WarmPassPromptReady == null || WarmPassPromptReady(); }
        catch (Exception e)
        {
            Debug.LogException(e);
            return true;
        }
    }

    // The rest of the default flow's pass runs behind the prompt (BuildSlotBehindTitle went on at its door part), and since when.
    bool warmBehindPrompt;
    float warmBehindFrom;

    // The warm pass, one step a frame, with the early stop; capped, the players' WarmPassCapSeconds stops it (the tools' order, and
    // the default flow while WarmPassPromptReady is unset). It never throws. A pass that ends by itself on a prebuilt slot leaves its
    // lamps off (WarmLamps; StopWarmPass and the pass's own finally clear them too).
    IEnumerator RunWarmPass(FrontRoomsMapWorld slot, bool capped = true)
    {
        warmStop = null;
        IEnumerator run = null;
        try { run = WarmPass(slot, cam); }
        catch (Exception e) { Debug.LogException(e); warmStop = "failed to start (exception logged)"; }
        if (run == null)
        {
            if (warmStop == null) warmStop = "returned nothing";
            yield break;
        }
        warmPassRun = run;
#if !UNITY_EDITOR
        var from = Time.realtimeSinceStartup;
#endif
        while (warmPassRun == run)
        {
            var more = false;
            object step = null;
            try
            {
                more = run.MoveNext();
                if (more) step = run.Current;
            }
            catch (Exception e)
            {
                Debug.LogException(e);
                warmStop = "stopped by an exception (logged)";
            }
            if (!more) break;
#if !UNITY_EDITOR
            if (capped && Time.realtimeSinceStartup - from > WarmPassCapSeconds)
            {
                warmStop = "stopped at the " + WarmPassCapSeconds.ToString("0") + " s cap";
                break;
            }
#endif
            yield return step;
        }
        if (warmPassRun == run)
        {
            warmPassRun = null;
            DisposeWarmPass(run);
            if (slot != null && slot.Prebuilding) slot.WarmLamps = false;
        }
        if (warmBehindPrompt)
        {
            warmBehindPrompt = false;
            Log("WARM PASS · the rest " + (warmStop ?? "done") + " " + ((Time.realtimeSinceStartup - warmBehindFrom) * 1000f).ToString("0")
                + " ms after its door part");
        }
    }

    // 游戏视觉's Glass RT title scan, run as the warm pass is: one step a frame, the players' cap, the early stop; it never throws.
    IEnumerator slotScanRun;
    string slotScanStop;

    IEnumerator RunSlotScan(FrontRoomsMapWorld slot)
    {
        slotScanStop = null;
        IEnumerator run = null;
        try { run = SlotScan(slot); }
        catch (Exception e) { Debug.LogException(e); slotScanStop = "failed to start (exception logged)"; }
        if (run == null)
        {
            if (slotScanStop == null) slotScanStop = "returned nothing";
            yield break;
        }
        slotScanRun = run;
#if !UNITY_EDITOR
        var from = Time.realtimeSinceStartup;
#endif
        var stepWatch = new System.Diagnostics.Stopwatch();
        while (slotScanRun == run)
        {
            // The shared title budget (TitleBudget, level 2): a frame it refuses is skipped; the scan's own slice is SlotStepBudgetMs.
            if (TitleBudget.Allow(TitleBudget.Work.GlassScan, SlotStepBudgetMs, 1f) <= 0f)
            {
                yield return null;
                continue;
            }
            var more = false;
            object step = null;
            stepWatch.Restart();
            try
            {
                more = run.MoveNext();
                if (more) step = run.Current;
            }
            catch (Exception e)
            {
                Debug.LogException(e);
                slotScanStop = "stopped by an exception (logged)";
            }
            TitleBudget.Spend(TitleBudget.Work.GlassScan, (float)stepWatch.Elapsed.TotalMilliseconds);
            if (!more) break;
#if !UNITY_EDITOR
            if (Time.realtimeSinceStartup - from > SlotScanCapSeconds)
            {
                slotScanStop = "stopped at the " + SlotScanCapSeconds.ToString("0") + " s cap";
                break;
            }
#endif
            yield return step;
        }
        TitleBudget.Idle(TitleBudget.Work.GlassScan);
        if (slotScanRun == run)
        {
            slotScanRun = null;
            DisposeWarmPass(run);
        }
    }

    void StopSlotScan(string why)
    {
        var run = slotScanRun;
        if (run == null) return;
        slotScanRun = null;
        slotScanStop = why;
        DisposeWarmPass(run);
    }

    void StopWarmPass(string why)
    {
        var run = warmPassRun;
        if (run == null) return;
        warmPassRun = null;
        warmStop = why;
        DisposeWarmPass(run);
        RestoreTitleCamera();
        if (prebuiltMap != null) prebuiltMap.WarmLamps = false;
    }

    static void DisposeWarmPass(IEnumerator run)
    {
        if (!(run is IDisposable d)) return;
        try { d.Dispose(); }
        catch (Exception e) { Debug.LogException(e); }
    }

    // Title-first (the Editor's; players ignore both hooks): the game camera's draws compile asynchronously, the pump holds.
    void BeginTitleFirst()
    {
        FrontRoomsShaderPrewarm.EditorAsyncCamera = cam;
        FrontRoomsShaderPrewarm.EditorHoldPump = true;
        titleFirstOn = true;
    }

    void EndTitleFirst()
    {
        if (!titleFirstOn) return;
        titleFirstOn = false;
        if (FrontRoomsShaderPrewarm.EditorAsyncCamera == cam) FrontRoomsShaderPrewarm.EditorAsyncCamera = null;
        FrontRoomsShaderPrewarm.EditorHoldPump = false;
    }

    // Three frames in a row with nothing compiling (in-flight pump items finish first), or the cap; shadersQuiet says which.
    bool shadersQuiet;

    IEnumerator WaitShadersQuiet()
    {
        var from = Time.realtimeSinceStartup;
        var quiet = 0;
        while (quiet < 3 && !mapPlay && Time.realtimeSinceStartup - from < TitleFirstCapSeconds)
        {
            yield return null;
            quiet = FrontRoomsShaderPrewarm.AnythingCompiling ? 0 : quiet + 1;
        }
        shadersQuiet = quiet >= 3;
    }

    void SaveTitleCamera()
    {
        if (cam == null) return;
        titleCamPosition = cam.transform.position;
        titleCamRotation = cam.transform.rotation;
        titleCamSaved = true;
    }

    void RestoreTitleCamera()
    {
        if (!titleCamSaved || cam == null) return;
        titleCamSaved = false;
        cam.transform.SetPositionAndRotation(titleCamPosition, titleCamRotation);
    }
}
