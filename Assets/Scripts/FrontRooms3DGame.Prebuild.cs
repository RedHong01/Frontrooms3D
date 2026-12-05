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
// prompt waits for it. A cold start runs no warm pass yet (it moves the game camera; 游戏视觉's hidden twin will be called here
// once it is in main). Tools: TitleLoadingForTools 1 builds the slot in one go behind the held title, 2 runs L1's order.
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
    /// BeforeSceneLoad or earlier): Awake decides from it whether the title loads behind the logo. Since Red's 12-05 10:29 order (the
    /// curtain lifts once the title's first room is drawn) a cold start does not run it: it moves the game camera, which shows the
    /// title from then on. Tools run it as L1 did (TitleLoadingForTools 2): once, under the
    /// curtain at full, with the title held, the camera at its title pose and the slot built and furnished. When the enumerator
    /// ends, the game puts the camera back on its title pose, clears <see cref="FrontRoomsMapWorld.WarmLamps"/> and lifts the
    /// curtain itself. An early stop (Space before ready in the Editor, <see cref="WarmPassCapSeconds"/> in players, an exception)
    /// disposes the enumerator, so its restores belong in a finally.
    /// </summary>
    public static Func<FrontRoomsMapWorld, Camera, IEnumerator> WarmPass;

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
    /// prompt waits for it, and Space then takes it (AttachPrebuilt). 游戏视觉's warm pass, which moves the game camera, does not run
    /// at a cold start (its hidden twin will). Tools (the probe): TitleLoadingForTools 1 builds the slot behind the held title in one
    /// go and keeps it for Space; 2 runs L1's order under the curtain (prewarm, slot, warm pass, quiet frames, trim), then lifts.
    /// </summary>
    IEnumerator FinishStartup(bool prewarmHere)
    {
        loadingBehindLogo = true;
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
        if (startupCurtain != null) yield return new WaitForSecondsRealtime(StartupCurtainSeconds + .05f);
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
            Log("TITLE START · the plan " + tracePlanMs.ToString("0.0") + " ms, " + Mb(tracePlanBytes) + " allocated");
            slot = prebuiltMap != null ? "planned in " + watch.ElapsedMilliseconds + " ms (heap " + heap + "), building behind the running title" : "failed (logged)";
            slotBuilding = prebuiltMap != null;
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
    /// props; every room's furnishing), then TrimSteps (the walk's chunks beyond the door's window, one a frame). Nothing here
    /// collects garbage (a full collection is a visible hitch; the project's GC is incremental). Then the prompt shows, 1 s later on
    /// desktop as before, and Space takes the slot (AttachPrebuilt). An Editor Space before that stops it (StartBeforeReady) and the
    /// run is built as before; in players Space waits for the prompt. A step that throws outside a chunk (a chunk's own failure is
    /// left out as streaming leaves it) ends it: the slot is discarded and Space builds the run as before.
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
                frameWatch.Restart();
                TraceBegin();
                var more = true;
                var failed = false;
                while (more && frameWatch.Elapsed.TotalMilliseconds < SlotStepBudgetMs)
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
            if (phase == 0) chunksBuilt = map.BuiltChunkCount;
            else trimmed = chunksBuilt - map.BuiltChunkCount;
        }
        slotSteps = null;
        prebuiltComplete = true;
        slotBuilding = false;
        RequestRunPreloads();
        UpdatePromptReady();
        Log("SLOT · built behind the running title in " + frames + " frames (" + (Time.realtimeSinceStartup - from).ToString("0.00")
            + " s, budget " + SlotStepBudgetMs.ToString("0.#") + " ms a frame, the longest frame's share " + worst.ToString("0.0") + " ms, "
            + slowSteps + " steps over " + SlowStepMs.ToString("0") + " ms, its assets read asynchronously first in " + slotPreloadMs.ToString("0") + " ms) · "
            + map.BuiltChunkCount + " chunks kept for Space (" + chunksBuilt + " built, " + trimmed + " beyond the door's window trimmed) · "
            + (promptReady ? "the prompt shows" : "the prompt waits for the run's preloads and the shader warm-up"));
    }

    /// <summary>The budgeted build's time a frame while the title runs (技术美术 12-05: 3 ms keeps this Mac's title under one vsync,
    /// p50 16.7 / p99 17.0 ms; tune it on devices). A single step can run over it (one renderer, one dressing budget).</summary>
    public const float SlotStepBudgetMs = 3f;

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
        // Windows: the glass, its shader and the default glass type (FrontRoomsInteractableKit.Window, FrontRoomsGlassBreakable).
        ("Surfaces/Glass_Window", typeof(Material)),
        ("Rendering/FrontRoomsGlass", typeof(Shader)),
        ("Rendering/GlassProfiles/Annealed6", typeof(FrontRoomsGlassTypeProfile)),
        // The station's TV and paper, built in their first Updates once the props stand (FrontRoomsScreenVideo,
        // FrontRoomsStationTvLight, FrontRoomsStationPaper).
        ("Media/CRT_AdSurface", typeof(Material)),
        (FrontRoomsStationTvLight.TrackResource, typeof(TextAsset)),
        (FrontRoomsStationPaper.DatesResource, typeof(TextAsset)),
    };

    // The run's start: what StartRunInPlace and the MapRunStarted handlers load (the search of 12-05 12:5x; everything else there was
    // already in memory: kit models from FrontRoomsKitLibrary.Prewarm in Awake, the MapPrebuilt dressers' textures, fonts, reflections).
    static IEnumerable<(string path, Type type)> RunStartPreloads()
    {
        // FrontRoomsCueInk.Bind (FrontRoomsWayCueDriver, MapRunStarted): the wall cue's flipbook, 16 slices of 2048 (phones 1024), the
        // largest load at Space. Its LoadAsync at Space then completes at once.
        yield return (FrontRoomsCueInk.DefaultCue, typeof(Texture2DArray));
        // 交互设计's phone (FrontRoomsPhoneView.Begin, from FrontRoomsPhoneHost at MapRunStarted): the strip's atlas and the legends,
        // the VISITOR face and the icons, and the language's CJK face. The phone reads them once a launch and unloads them.
        yield return ("Phone/PhoneStrip", typeof(TextAsset));
        yield return ("Phone/PhoneStrip", typeof(Texture2D));
        yield return ("Phone/PhoneLegends", typeof(Texture2D));
        yield return ("Phone/VisitorFace", typeof(TextAsset));
        yield return ("Phone/VisitorFace", typeof(Texture2D));
        yield return ("Phone/PhoneIcons", typeof(TextAsset));
        yield return ("Phone/PhoneIcons", typeof(Texture2D));
        var language = FrontRoomsLanguage.Current;
        var code = language != null && !string.IsNullOrEmpty(language.Code) ? language.Code : "en";
        if (FrontRoomsPhoneCanvas.IsCjk(code))
        {
            yield return ("Phone/Faces/" + code, typeof(TextAsset));
            yield return ("Phone/Faces/" + code, typeof(Texture2D));
        }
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
    }

    // The run's group, after the slot's build (or at once with no slot): only Space needs it, and the prompt waits for it.
    void RequestRunPreloads()
    {
        if (runPreloadsRequested) return;
        runPreloadsRequested = true;
        HoldLoadingPriority();
        foreach (var (path, type) in RunStartPreloads()) Request(runPreloadRequests, path, type, 0);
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
        traceSectionBytes = GC.GetAllocatedBytesForCurrentThread();
    }

    void TraceEnd(ref double ms, ref long bytes)
    {
        if (traceFramesLeft <= 0) return;
        ms += traceSectionWatch.Elapsed.TotalMilliseconds;
        bytes += GC.GetAllocatedBytesForCurrentThread() - traceSectionBytes;
    }

    // At the top of the game's Update: the frame that just ended, if it was heavy, then a fresh frame.
    void TraceTitleStartFrame()
    {
        if (traceFramesLeft <= 0) return;
        var now = Time.realtimeSinceStartup;
        var bytesNow = GC.GetAllocatedBytesForCurrentThread();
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
                    + " allocated, " + (gcNow - traceGcFrom) + " collections · stream " + traceStreamMs.ToString("0.0") + " ms / " + Mb(traceStreamBytes)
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

    // A single step longer than this is logged with its name (StepLabel), at most SlowStepLogs times a build.
    const float SlowStepMs = 8f;
    const int SlowStepLogs = 40;

    // Where the slot is built at a cold start: by default during the running title in budgeted steps (L2); tools (the probe): 1
    // behind the held title after the lift in one go, 2 in L1's order under the curtain.
    static bool SlotDuringTitle => PrebuildAllowed && TitleLoadingForTools < 0;
    static bool SlotAfterLift => PrebuildAllowed && TitleLoadingForTools == 1;
    static bool SlotUnderCurtain => PrebuildAllowed && TitleLoadingForTools >= 2;

    // L2's budgeted build: under way (the prompt waits; an Editor Space stops it), its steps, and a slot complete enough for Space.
    bool slotBuilding, prebuiltComplete;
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
    /// is being built behind it, and in players the shader warm-up is done (FrontRoomsShaderPrewarm.Done; 技术美术 12-05: a Space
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
    /// the curtain eased out, and whatever is not warm yet compiles where it is first drawn, as before this landing.
    /// </summary>
    bool StartBeforeReady()
    {
#if UNITY_EDITOR
        if (promptReady) return false;
        EndTitleFirst();
        Log("START · before the title finished loading (the Editor allows it) · " + (warmPassRun != null ? "warm pass stopped"
            : slotBuilding ? "the slot's budgeted build stopped part way (the run is built as before)"
            : prebuiltMap != null ? "slot built" : "slot not built yet") + " · what is not warm yet compiles where it is first drawn");
        StopWarmPass("stopped by Space before ready (Editor)");
        EndTitlePreloads();
        // The budgeted build stops here; StartRunInPlace finds the slot incomplete, discards it and builds the run as before.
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
        // A budgeted build part way: its steps end, the chunk left half built is undone (and its collision job completed).
        if (slotSteps is IDisposable steps) steps.Dispose();
        slotSteps = null;
        slotBuilding = false;
        prebuiltComplete = false;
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
        // Only a complete slot (the budgeted build done, or built in one go by the tools); one part way is discarded by the caller.
        if (slot == null || !prebuiltComplete || !Slot.Valid || Slot.map != slot) return false;
        // An Editor Space during the pass has stopped it already (StartBeforeReady); a guard, which also puts the camera back.
        StopWarmPass("stopped: Space took the slot");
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

    // Each subscriber on its own, so one that throws neither stops the others nor the start; one that takes over 5 ms or allocates
    // over 1 MB is logged (the title-start trace, 技术美术 12-05).
    static void RaiseSlotEvent(Action<FrontRoomsMapWorld> e, FrontRoomsMapWorld slot)
    {
        if (e == null) return;
        var watch = new System.Diagnostics.Stopwatch();
        foreach (var d in e.GetInvocationList())
        {
            watch.Restart();
            var bytes = GC.GetAllocatedBytesForCurrentThread();
            try { ((Action<FrontRoomsMapWorld>)d)(slot); }
            catch (Exception ex) { Debug.LogException(ex); }
            bytes = GC.GetAllocatedBytesForCurrentThread() - bytes;
            if (watch.Elapsed.TotalMilliseconds > 5d || bytes > 1 << 20)
                Debug.Log("[FrontRooms3D] TITLE START · slot handler " + (d.Method.DeclaringType != null ? d.Method.DeclaringType.Name + "." : "")
                    + d.Method.Name + " " + watch.Elapsed.TotalMilliseconds.ToString("0.0") + " ms, " + Mb(bytes) + " allocated");
        }
    }

    // The warm pass, one step a frame, with the players' cap and the early stop; it never throws.
    IEnumerator RunWarmPass(FrontRoomsMapWorld slot)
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
            if (Time.realtimeSinceStartup - from > WarmPassCapSeconds)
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
        }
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
