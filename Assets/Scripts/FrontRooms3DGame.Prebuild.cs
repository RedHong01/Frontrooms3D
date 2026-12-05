using System;
using System.Collections;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// Title-time loading, landing 1 (技术美术's plan, Frontrooms3D/Documentation/research/tech_art/40_title_loading.md §4; Red, 2026-12-04
// 23:55 in the 技术美术 chat: "全部按推荐"). At every title start that is not a retry, behind the startup curtain (the logo on black, on
// desktop too since this landing): the map's first-use loads, then the floor-1 start level built whole in a slot 384 m east of the
// title (PrebuildRun), then 游戏视觉's warm pass draws it with the game camera in the gameplay render state (WarmPass); only then the
// curtain eases out, the title runs, and its prompt shows 1 s after everything is ready. L1 discards the slot right after the pass,
// still under the curtain (DiscardPrebuilt, then a GC), so the title holds no slot and Space destroys nothing; the run is built at
// Space as before, with the slot's seed. L1 proves the warm pass alone; L2 keeps the slot and attaches it (AttachRun, MapWorld.Rebase).
// WebGL keeps today's start (RULES 5), and a retry keeps today's restart.
// L3 (Red, 2026-12-05 03:28 + 03:29, 交互设计's chat): the same curtain while the Editor still compiles the scene's shaders. The
// marker (FrontRoomsShaderPrewarm.cs) lets the Editor's Play gate enter Play at once and keep compiling in the background; the
// game holds the title behind the curtain, drawing nothing, until FrontRoomsShaderPrewarm.SceneShadersReady.
public sealed partial class FrontRooms3DGame : IFrontRoomsShaderCurtain
{
    /// <summary>
    /// A prebuilt slot's map is planned (station, reception gate, stair, EXIT set) and about to build its first chunk: content
    /// dressers bind here with their idempotent Attach, so they see every chunk built. L1: the run's own map still arrives through
    /// MapRunStarted, so a dresser keeps that bind too.
    /// </summary>
    public static event Action<FrontRoomsMapWorld> MapPrebuilt;

    /// <summary>L1: the slot is about to be destroyed: right after the warm pass, still under the curtain (or at Space, when
    /// Space came first in the Editor). The run builds its own map. Let go of the slot here.</summary>
    public static event Action<FrontRoomsMapWorld> MapPrebuiltDiscarded;

    /// <summary>
    /// 游戏视觉's warm pass (FrontRoomsWarmPass), set once at load, before the game's Awake (RuntimeInitializeOnLoadMethod,
    /// BeforeSceneLoad or earlier): Awake decides from it whether the title loads behind the logo. Started once per title start that is not a retry, under the
    /// curtain at full, with the title held, the camera at its title pose and the slot built and furnished. When the enumerator
    /// ends, the game puts the camera back on its title pose, clears <see cref="FrontRoomsMapWorld.WarmLamps"/> and lifts the
    /// curtain itself. An early stop (Space before ready in the Editor, <see cref="WarmPassCapSeconds"/> in players, an exception)
    /// disposes the enumerator, so its restores belong in a finally.
    /// </summary>
    public static Func<FrontRoomsMapWorld, Camera, IEnumerator> WarmPass;

    /// <summary>The prebuilt slot, for the warm pass's poses: valid from MapPrebuilt until the slot is discarded.</summary>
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
    /// Tools and the probe: -1 as built (on everywhere but WebGL once a warm pass is registered, so this landing changes nothing on
    /// screen until 游戏视觉's pass is in), 0 today's start (no curtain on desktop, no slot, no pass; also -titleLoadingOff on the
    /// command line), 1 on even without a pass (the prebuild's own cost, for the probe).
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

    // The slot's own objects, which L1 destroys at Space: the map (never held in map), the stand-in it streams round, and the EXIT's
    // stairwell or stair shell PlanExit made for it (parented to the game, not to the map).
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

    // Title-time loading runs where it is allowed once there is a warm pass to draw the slot, or when tools force it.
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
    /// The rest of a title start behind the logo (every platform but WebGL, not a retry): the title room draws under the curtain
    /// for a few frames, the map's first-use loads run (a handheld's; the desktop ran them in Awake), the slot is built, the warm
    /// pass draws it, and only then the curtain eases out and the title starts (Red, 2026-10-24 for handhelds: the logo first, TAP
    /// TO START once everything is loaded; 2026-12-04 23:55: the same on desktop).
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
        // view's own variants, and the warm pass's below, compile first; the curtain waits for a few frames with nothing compiling,
        // then lifts, and the rest compiles during play. Space early still starts in the Editor (StartBeforeReady). Players compile
        // nothing here (AnythingCompiling is false): three frames of title under the black, as before.
        BeginTitleFirst();
        var shaderFrom = Time.realtimeSinceStartup;
        yield return StartCoroutine(WaitShadersQuiet());
        if (mapPlay) yield break;
        var shaderWait = ((Time.realtimeSinceStartup - shaderFrom) * 1000f).ToString("0") + " ms" + (shadersQuiet ? "" : " (cap)");
        var watch = System.Diagnostics.Stopwatch.StartNew();
        if (prewarmHere) FrontRoomsMapWorld.Prewarm();
        var prewarmMs = watch.ElapsedMilliseconds;
        watch.Restart();
        if (TitleLoadingOn) PrebuildRun();
        var prebuildMs = watch.ElapsedMilliseconds;
        yield return null;
        if (mapPlay) yield break;
        var warm = "no slot";
        if (prebuiltMap != null)
        {
            if (WarmPass == null) warm = "none registered";
            else if (startupCurtain == null) warm = "skipped (no curtain to hide it)";
            else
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
        }
        RestoreTitleCamera();
        EndTitleFirst();
        if (prebuiltMap != null)
        {
            // L1 uses the slot for the pass alone: it goes now, under the curtain, so the title holds no slot (a handheld's memory)
            // and the Space frame destroys nothing; the run keeps its seed. The objects go at the end of this frame, the GC after.
            DiscardPrebuilt();
            yield return null;
            if (mapPlay) yield break;
            GC.Collect();
        }
        // Title-first: the curtain does not wait for the rest (FrontRoomsShaderPrewarm.Done means everything warm; the boot warm-up
        // runs in batches during play, and the Editor's pump resumes with the hold released above).
        startupCurtainTarget = 0f;
        if (startupCurtain != null) yield return new WaitForSecondsRealtime(StartupCurtainSeconds + .05f);
        if (mapPlay) yield break;
        MarkStartupReady();
        Log("READY · title loaded behind the logo · shader wait " + shaderWait + " · map prewarm " + (prewarmHere ? prewarmMs + " ms" : "in Awake")
            + " · prebuild " + (TitleLoadingOn ? prebuildMs + " ms" : "off") + " · warm pass " + warm + " · the rest loads during play"
            + " · title from " + Time.realtimeSinceStartup.ToString("0.00") + " s (engine clock)");
    }

    void MarkStartupReady()
    {
        loadingBehindLogo = false;
        startupReady = true;
        startupReadyAt = Time.unscaledTime;
        FrontRoomsHandheld.StartupReadyAt = FrontRoomsTouchMotion.Now;
        FrontRoomsHandheld.StartupReady = true;
    }

    /// <summary>
    /// Space before the title finished loading behind the logo. Players wait for the prompt. The Editor starts at once (Red: Space
    /// stays allowed early there, for a play test right after a shader landing, when the pass can take minutes): the pass is stopped,
    /// the curtain eased out, and whatever is not warm yet compiles where it is first drawn, as before this landing.
    /// </summary>
    bool StartBeforeReady()
    {
#if UNITY_EDITOR
        if (!loadingBehindLogo) return false;
        EndTitleFirst();
        Log("START · before the title finished loading (the Editor allows it) · " + (warmPassRun != null ? "warm pass stopped"
            : prebuiltMap != null ? "slot built" : "slot not built yet") + " · what is not warm yet compiles where it is first drawn");
        StopWarmPass("stopped by Space before ready (Editor)");
        startupCurtainTarget = 0f;
        MarkStartupReady();
        return true;
#else
        return false;
#endif
    }

    /// <summary>
    /// L1: the floor-1 start level built whole in the slot, as StartRunInPlace's map half builds it behind the title's second door,
    /// with nothing of the run wired: the map lives in prebuiltMap (never in map, which StartRunInPlace's helpers read only for
    /// the length of this call), streams round a stand-in at the door, and is held inert by Prebuilding (no keys, no Run! rooms,
    /// no drops; wall rows and room tone off, the scene's fill left on). The start lamps stay at 0 except under the warm pass's
    /// WarmLamps. Nothing here is seen: the slot is past the title camera's far plane, under the curtain.
    /// </summary>
    void PrebuildRun()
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
            slot.Begin(prebuiltStandIn, true);
            built = slot.PrebuildWindow(SlotChunks(startDoorCell));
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
        GC.Collect();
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
    /// L1: the slot goes once the pass is done (FinishStartup), or at Space if Space came first (the Editor): its map is switched
    /// off at once (its wall rows let go of the shared textures before another map takes them), then destroyed with its stand-in
    /// and its EXIT's stairwell or shell. The run keeps the slot's seed (prebuiltSeed).
    /// </summary>
    void DiscardPrebuilt() => DiscardPrebuilt(prebuiltMap);

    void DiscardPrebuilt(FrontRoomsMapWorld slot)
    {
        StopWarmPass("stopped: the slot was discarded");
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

    // Each subscriber on its own, so one that throws neither stops the others nor the start.
    static void RaiseSlotEvent(Action<FrontRoomsMapWorld> e, FrontRoomsMapWorld slot)
    {
        if (e == null) return;
        foreach (var d in e.GetInvocationList())
        {
            try { ((Action<FrontRoomsMapWorld>)d)(slot); }
            catch (Exception ex) { Debug.LogException(ex); }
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
