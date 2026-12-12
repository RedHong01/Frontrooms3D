using System;
using System.Collections.Generic;
using FrontRooms.Map;
using Unity.Profiling;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// A97 item 7, the shed look (游戏视觉; structures_assets/lamp_territory/shed_look/design.md; research/relay_pursuit/
/// 50_lamp_territory.md 2.4, 2.6, Red 2026-12-09 "全部按推荐"): where FrontRoomsTerritoryLamps sheds a lamp circuit, its
/// 1980s twin-head emergency unit by the circuit's main opening comes on a moment after the lamps go out and lays two warm,
/// hard-edged pools down the circuit's longest walks; dark but for a tiny red AC ON pilot in normal power.
/// - The units are part of the building: built at chunk build (FrontRoomsMapWorld.ChunkBuiltAt), standing where the chunk's root
///   stands (settle step: on holders of their own; the chunk's drop parks them), for every circuit that may shed in the 3 x 3 chunks
///   round the player's chunk and for every
///   circuit shed or relighting in any built chunk (FrontRoomsShedPlacement plans it, FrontRoomsShedUnit builds it). Tune step
///   (12-11, capture run 2: 5.9 ms a plan, up to 13.8 ms, one a frame while chunks build): a plan runs a slice a frame of at most
///   about PlanBudgetMs (wall clock, so a slower device takes more frames, never a longer one), a shed circuit's first; the unit is
///   built in a frame of its own once its plan is made.
///   Only while the territory is Enabled: off, no unit anywhere and Level 0 as before.
/// - Polish step (12-11, after capture run 3): a slice's budget is what is left of PlanBudgetMs after the frame's own work (at
///   least MinSliceMs), so the look's frame keeps to about the budget.
/// - Smooth step (12-11, after capture run 4: 7 of its first 600 frames cost 2.6-3.8 ms and a 24.7 ms warm-up frame; the probe of
///   14:24 showed every long slice had allocated and held the collector's work, a collection or its 3 ms incremental step): the
///   look allocates nothing once warm. Its plans are pooled (FrontRoomsShedPlacement.Begin fills one; the unit owns it until it is
///   released) and made without allocating (the placement's worker loops, made once by the warm-up); its units are pooled
///   (FrontRoomsShedUnit: made during the warm-up, parked inactive under the pool's own root, reconfigured for a plan, parked
///   again when the ring leaves them; never Instantiate in front of the player once the pool holds enough, a growth past it
///   counted); a failed plan writes no log line (Notes are the tools'; the outcome says it); the events' handler lists are kept
///   until a handler is added or removed. The warm-up runs across frames, one budgeted step a frame in the look's LateUpdate,
///   while the territory is on (never while it is off): the code compiled method by method (Mono: the Editor and desktop
///   players; a large method alone at a frame's start; the map's own methods a plan calls by name), then the cookie, the lights,
///   the beam shader, its material, its mesh, the cones, the plan loops, the plan pool, the unit pool and the plate pool, each
///   its own step; the ring's plans wait for it. Bound with the territory on (MapRunStarted, the frame of the start key) it only
///   starts there: its work runs in the following frames, while the player stands in the start rooms behind their shut door.
///   The ring's next plan is a shed circuit's, else the queued circuit whose chunk is nearest the player's (the same plans, made
///   nearest first).
/// - The schedule lives apart from the units, on the territory's own clock (CAUGHT stops it: the heads stay as they are): a
///   circuit's CircuitShed and CircuitRelit. Heads on at the drop + 0.45 s over 0.18 s (ease-in), the pilot out at + 0.45 s; off
///   at the relight + 2.0 s over 0.12 s (every lamp is back by then), the pilot on at once. Reduce flashing: up over 0.5 s from
///   + 0.25 s, down over 0.5 s from + 2.2 s. One monotonic change per head per event: no flicker. A unit built mid-shed shows
///   the level the schedule gives now.
/// - Desktop: 2 unshadowed spots a circuit from a pool of MaxBeams (cookie Cookie_SealedBeamCore_S, colour (1, .84, .64), each
///   cone inscribed in its walk so nothing behind a wall is lit), faded with the map's lamps (its lightRadius, the last 3 m, from
///   the player). Handhelds and WebGL (no real light: the 22-lamp budget): the same heads as an analytic term in
///   FrontRooms/Surface's mobile and GLES3 programs (_FR_ShedHeadCount, _FR_ShedHeads: 3 float4 a head), the same pools on the
///   same pixels. Beam cones (FrontRooms/RunB/BeamCone) on every lit head, at any distance, faded near the camera (the shader's
///   local keyword _FR_NEAR_FADE, which only this look's material turns on, so Run!'s cones and every other user run the
///   shader's code from before the fade): a fragment closer than NearFade.x is out, from NearFade.y in full, and the whole cone
///   goes while the camera is inside it or within NearFade.z of its surface, so walking in under a unit never fogs the lens.
///   The heads' lenses and the pilot: the unit's.
/// - _FR_ShedTone (A1's shed tone, Lighting's and 关卡设计's files): written while Enabled, read by nobody until A1 lands.
/// - HeadsOn / HeadsOff (the unit's cabinet, world): the transfer relay's click for the sound line.
/// - Settle step (12-11, after capture run 5: its first frame with the territory on cost 4.071 ms; its plans' slices allocated 88
///   bytes a lamp in FrontRoomsTrofferKit.LampsNear; a chunk the map dropped took its units with it, 71 lost, the pool grown back
///   by Instantiate). The probe of 16:17 (main's code, edit mode, cold) took that first frame apart: the tools' 60000-frame log
///   made inside it 2.09 ms, the generic tables over the circuit key 1.51 ms (Dictionary 0.92, HashSet 0.41, List 0.18), the look's
///   own methods on the frame's path 2.46 ms (each 0.01-0.42), the first ring's nine chunks 1.36 ms (their circuits' partitions),
///   the warm-up's first step 0.62 ms. Now: (1) the tools make their tables before the territory goes on (PrepareToolsForTools),
///   never inside a frame of the look; (2) an entry gate: until the frame's code has run once (Mono: the Editor and desktop
///   players compile a method at its first call; IL2CPP has nothing to compile and goes straight on), each frame with the
///   territory on runs one small piece and nothing else (a method compiled alone, a step of the frame called once on its empty
///   tables, the key tables touched on scratch ones); (3) the ring's chunks are queued a chunk at least a frame and then only while
///   the frame's own work is under RingBudgetMs; (4) a large piece of the warm-up starts only in a frame whose own work so far is
///   under WarmAloneMs. A unit no longer hangs under its chunk's root: each part has a holder of its own, which stands where the
///   chunk root stands (FrontRoomsShedUnit.Configure: the same parent and local pose, so the unit stands where it stood, bit for
///   bit); the map raises nothing before a drop (FrontRoomsMapWorld.Drop: the root destroyed, taken out of the map's table at
///   once), so each frame first takes out of the table every unit whose chunk root the map's table no longer holds (a drop, a
///   rebuild), dark at once, parked now if it stands within the map's sight distance of the player (a rebuild in place), else
///   with the others a few a frame (a dropped chunk lies past the camera's far plane, the map's sight distance).
/// The frame, in an order no unit can break: units whose chunk went leave the table (table work only), the lit beams are
/// gathered from the plans (arithmetic only), the lights or analytic heads are published, and only then is each unit shown (lenses,
/// pilot, cones, events), the ring walked and one step of the warm-up or one of the build taken. No Unity object is made in a
/// field initializer (a MonoBehaviour's constructor may not call Unity: run 1 of the capture, 12-11 09:12, threw in new
/// MaterialPropertyBlock() there and left every later field null, the lit-beam table among them): the blocks are made in Bind.
/// </summary>
public sealed class FrontRoomsShedLook : MonoBehaviour
{
    // ---------------------------------------------------------------- the schedule (design.md 4)
    public const float OnDelay = .45f, OnRise = .18f, OffDelay = 2.0f, OffFall = .12f;
    public const float ReducedOnDelay = .25f, ReducedRise = .5f, ReducedOffDelay = 2.2f, ReducedFall = .5f;
    /// <summary>A relit circuit's state is kept this long past its heads' fall.</summary>
    public const float KeepAfter = .5f;

    // ---------------------------------------------------------------- budget, ring, beams
    /// <summary>Lights (desktop) or analytic heads (handheld, WebGL) at once: 6 sheds x 2.</summary>
    public const int MaxBeams = 12;
    /// <summary>Beam cones at once: 6 sheds x 2 heads, a plate's 2 more each.</summary>
    public const int MaxCones = 24;
    /// <summary>The ring of chunks round the player's that keeps its units (1: 3 x 3).</summary>
    public const int RingChunks = 1;
    /// <summary>The lights fade out over the last FadeMetres of the map's lightRadius (measured flat, player to head).</summary>
    public const float FadeMetres = 3f;
    /// <summary>The beam cone: density x level (SP; Run! .05 at 2.5 x our intensity), its length min(BeamLength, BeamShare x the way to the pool's centre).</summary>
    public const float BeamDensity = .04f, BeamLength = 2.5f, BeamShare = .6f, BeamGain = 16f;
    /// <summary>The cone mesh's radius at its lens end (ConeMesh: 0.07 + z along a unit cone).</summary>
    public const float ConeR0 = .07f;
    /// <summary>The cones' near-camera fade (RunBeamCone _NearFade, under its keyword NearFadeKeyword): x a fragment's distance to the
    /// camera under which it is out (m), y the distance from which it is in full, z the camera's margin round the cone's surface
    /// inside which the whole cone is out (m), w the mesh's lens-end radius. Run!'s cones have neither the keyword nor the vector.</summary>
    public static readonly Vector4 NearFade = new Vector4(.75f, 2.25f, .6f, ConeR0);
    /// <summary>FrontRooms/RunB/BeamCone's local keyword for the near fade: on this look's beam material only.</summary>
    public const string NearFadeKeyword = "_FR_NEAR_FADE";
    /// <summary>The look's share of a frame (ms, wall clock): a plan's slice or a warm-up step gets what the frame's own work left of
    /// it (at least MinSliceMs) and stops at the first check past it.</summary>
    public static float PlanBudgetMs = 1f;
    public const float MinSliceMs = .25f;
    /// <summary>The pools the warm-up fills (smooth step): units (the ring of 3 x 3 chunks holds about 50, run 4's count; a shed
    /// circuit outside it keeps its own), remote plates (about half the units: S4's 414 of 859), plans (one a unit, the one being
    /// made, the one waiting for its build). A pool used up grows (an Instantiate in front of the player: counted for tools).</summary>
    public const int UnitPool = 64, PlatePool = 32, PlanPool = UnitPool + 8;
    /// <summary>The warm-up's code part (Mono): a method whose IL is at least this many bytes compiles alone at a frame's start (the
    /// largest, PlaceMount's loop, took 1.08 ms cold in the probe of 12-11 14:24).</summary>
    public const int BigMethodIL = 1024;
    /// <summary>Settle step: a large piece of the warm-up (a large method's compile, a type's listing) starts only while the frame's
    /// own work so far is under this (ms), at most WarmDeferMax frames in a row put off; the ring's chunks are queued (a chunk at
    /// least a frame) while the frame's own work is under RingBudgetMs.</summary>
    public const float WarmAloneMs = .3f, RingBudgetMs = .3f;
    public const int WarmDeferMax = 30;
    /// <summary>A1's shed tone: kUp, kSide, kDown, on.</summary>
    public static readonly Vector4 ShedTone = new Vector4(.5f, .22f, .12f, 1f);
    public const string CookiePath = "Surfaces/Textures/Cookie_SealedBeamCore_S", BeamShaderPath = "Rendering/RunBeamCone";

    /// <summary>Tools only: the analytic heads (no Light) in the Editor or on a desktop player, for a clone whose FrontRooms/Surface was compiled with the handheld branches.</summary>
    public static bool ForceAnalyticForTools;
    /// <summary>The WebGL line's switches (ask A3): the analytic pools and the beam cones on WebGL.</summary>
    public static bool WebGLPools = true, WebGLBeams = true;
    /// <summary>The run's look (null between runs).</summary>
    public static FrontRoomsShedLook Current { get; private set; }
    /// <summary>A unit's heads came on / went off (its cabinet, world): the sound line's relay click.</summary>
    public static event Action<Vector3> HeadsOn, HeadsOff;

    static readonly int HeadsId = Shader.PropertyToID("_FR_ShedHeads"), CountId = Shader.PropertyToID("_FR_ShedHeadCount");
    static readonly int ToneId = Shader.PropertyToID("_FR_ShedTone"), DensityId = Shader.PropertyToID("_Density"), NearFadeId = Shader.PropertyToID("_NearFade");

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Hook()
    {
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        Current = null;
        HeadsOn = null;
        HeadsOff = null;
        coneMesh = null;
        FrameLogForTools = false;
        CostDetailForTools = false;
        MeterForTools = false;
        BuiltLogForTools = false;
        FrameLogCapacity = 600;
    }

    static void OnRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        OnRunEnded();
        if (map == null) return;
        var go = new GameObject("FrontRooms shed look (A97 item 7)");
        Current = go.AddComponent<FrontRoomsShedLook>();
        Current.Bind(map);
    }

    static void OnRunEnded()
    {
        if (Current == null) return;
        var go = Current.gameObject;
        Current = null;
        if (go != null) Destroy(go);
    }

    /// <summary>Tools and tests: a look for a map outside the game's run (the caller destroys its object).</summary>
    public static FrontRoomsShedLook CreateForTools(FrontRoomsMapWorld map)
    {
        var go = new GameObject("FrontRooms shed look (tools)");
        var look = go.AddComponent<FrontRoomsShedLook>();
        look.Bind(map);
        return look;
    }

    // ---------------------------------------------------------------- state
    sealed class State
    {
        public bool relit;
        public float shedAt, relitAt;
    }

    const int TableSize = 256;
    FrontRoomsMapWorld map;
    FrontRoomsTerritoryLamps territory;
    FrontRoomsMapCache cacheSeen;
    bool toneOn, bound;
    GridCoord playerChunk;
    bool ringKnown;
    readonly Dictionary<FrontRoomsLampCircuits.Key, State> states = new Dictionary<FrontRoomsLampCircuits.Key, State>(TableSize);
    readonly Stack<State> spareStates = new Stack<State>(TableSize);
    readonly Dictionary<FrontRoomsLampCircuits.Key, FrontRoomsShedUnit> units = new Dictionary<FrontRoomsLampCircuits.Key, FrontRoomsShedUnit>(TableSize);
    readonly HashSet<FrontRoomsLampCircuits.Key> failed = new HashSet<FrontRoomsLampCircuits.Key>(TableSize);
    readonly List<FrontRoomsLampCircuits.Key> queue = new List<FrontRoomsLampCircuits.Key>(TableSize);
    readonly HashSet<FrontRoomsLampCircuits.Key> queued = new HashSet<FrontRoomsLampCircuits.Key>(TableSize);
    readonly List<FrontRoomsLampCircuits.Key> keyScratch = new List<FrontRoomsLampCircuits.Key>(64), dropScratch = new List<FrontRoomsLampCircuits.Key>(TableSize);
    // the ring's chunks still to queue (settle step: a chunk at least a frame) and the next of them
    readonly List<GridCoord> ringPending = new List<GridCoord>(16);
    int ringNext;
    // the entry gate's scratch tables (settle step): touched once so the key tables' code is compiled before a frame needs it
    readonly Dictionary<FrontRoomsLampCircuits.Key, FrontRoomsShedUnit> gateTable = new Dictionary<FrontRoomsLampCircuits.Key, FrontRoomsShedUnit>(4);
    readonly HashSet<FrontRoomsLampCircuits.Key> gateSet = new HashSet<FrontRoomsLampCircuits.Key>(4);
    readonly List<FrontRoomsLampCircuits.Key> gateList = new List<FrontRoomsLampCircuits.Key>(4);
    // the sliced plans' scratch (one job at a time holds it; its notes off) and the tools' own (a tool's plan never touches a
    // job's tables; its notes on)
    readonly FrontRoomsShedPlacement.Scratch scratch = new FrontRoomsShedPlacement.Scratch { Notes = false }, toolScratch = new FrontRoomsShedPlacement.Scratch();
    // the plan being made a slice a frame, and a made plan waiting for its build frame
    FrontRoomsShedPlacement.Job job;
    FrontRoomsLampCircuits.Key jobKey;
    FrontRoomsShedPlacement.Plan ready;
    // made in Bind (EnsureBlocks), never here: MaterialPropertyBlock's constructor is a Unity call
    MaterialPropertyBlock block, coneBlock;
    // the units shown this frame (a copy: an event handler may build or drop units while they are shown)
    readonly List<FrontRoomsLampCircuits.Key> showKeys = new List<FrontRoomsLampCircuits.Key>(TableSize);
    readonly List<FrontRoomsShedUnit> showUnits = new List<FrontRoomsShedUnit>(TableSize);
    int logged;

    // the pools (smooth step): plans; units (a cabinet part each) and remote plates, parked inactive under poolRoot (a root of its
    // own, never the look's object: tools walk the look's children)
    readonly Stack<FrontRoomsShedPlacement.Plan> sparePlans = new Stack<FrontRoomsShedPlacement.Plan>(PlanPool * 2);
    readonly Stack<FrontRoomsShedUnit> spareUnits = new Stack<FrontRoomsShedUnit>(UnitPool * 2);
    readonly Stack<FrontRoomsShedUnit.Part> sparePlates = new Stack<FrontRoomsShedUnit.Part>(PlatePool * 2);
    Transform poolRoot;
    bool poolPhone, poolUserValues, poolTier;

    // the frame (tools: what it did, its cost; the slice's budget is what the frame's own work left)
    long tickStart;
    byte did;
    /// <summary>Tools: what a frame of the look did (FrameDidForTools): the territory on, a warm-up step, a plan's slice, a plan begun,
    /// a plan made, a unit built, the ring moved, a piece of the entry gate (settle step).</summary>
    public const byte DidOn = 1, DidWarm = 2, DidSlice = 4, DidBegin = 8, DidPlanDone = 16, DidBuild = 32, DidRing = 64, DidGate = 128;
    /// <summary>Tools: keep each frame's cost and what it did for the first FrameLogCapacity frames with the territory on (set it before
    /// the territory goes on); and time the plans by part (FrontRoomsShedPlacement.CostTable).</summary>
    public static bool FrameLogForTools, CostDetailForTools;
    /// <summary>Tools: the frame log's length (frames with the territory on); 600 unless a tool sets it before the log starts.</summary>
    public static int FrameLogCapacity = 600;
    /// <summary>Tools (smooth step): with the frame log, each frame's managed bytes and the collector's work in it, and each slice's
    /// and build's (the profiler's "GC Allocated In Frame" counter and "GC.Collect" marker, and GC.CollectionCount: Mono's per-thread
    /// byte counter reads 0 in this Unity).</summary>
    public static bool MeterForTools;
    /// <summary>Tools (smooth step): every unit the look builds is listed (UnitsBuiltForTools; the tool empties it).</summary>
    public static bool BuiltLogForTools;
    float[] frameMs, frameSliceMs, frameBuildMs, frameGcMs;
    byte[] frameDid;
    int[] frameBytes, frameSliceBytes, frameBuildBytes, frameCollections, frameNo, frameMainNs, frameSliceMainNs, frameBuildMainNs;
    int frameCount;
    // this frame's slice and build (tools)
    float tSliceMs, tBuildMs;
    int tSliceBytes, tBuildBytes, tSliceMainNs, tBuildMainNs;
    /// <summary>Tools: the frame log (null unless FrameLogForTools): each frame's whole cost (ms, LateUpdate) and what it did.</summary>
    public float[] FrameMsForTools => frameMs;
    public byte[] FrameDidForTools => frameDid;
    public int FrameCountForTools => frameCount;
    /// <summary>Tools (MeterForTools): each logged frame's bytes, the collector's ms and collections in it, its slice's ms and bytes
    /// (-1: none), its build's ms and bytes (-1: none), and its Time.frameCount.</summary>
    public int[] FrameBytesForTools => frameBytes;
    public float[] FrameGcMsForTools => frameGcMs;
    public int[] FrameCollectionsForTools => frameCollections;
    public float[] FrameSliceMsForTools => frameSliceMs;
    public int[] FrameSliceBytesForTools => frameSliceBytes;
    public float[] FrameBuildMsForTools => frameBuildMs;
    public int[] FrameBuildBytesForTools => frameBuildBytes;
    public int[] FrameNoForTools => frameNo;
    /// <summary>Tools (settle step, MeterForTools): this thread's own allocations in each logged frame, its slice and its build (the
    /// GC.Alloc marker recorded on the main thread only: its samples' time, ns; any sample is an allocation; -1: none), beside the
    /// counter above, which counts every thread's bytes.</summary>
    public int[] FrameMainNsForTools => frameMainNs;
    public int[] FrameSliceMainNsForTools => frameSliceMainNs;
    public int[] FrameBuildMainNsForTools => frameBuildMainNs;
    /// <summary>Tools: the plans timed by part while CostDetailForTools (every sliced plan).</summary>
    public FrontRoomsShedPlacement.CostTable PlanCostForTools { get; private set; }
    /// <summary>Tools: the units built since the tool last emptied it (BuiltLogForTools).</summary>
    public readonly List<FrontRoomsShedUnit> UnitsBuiltForTools = new List<FrontRoomsShedUnit>(TableSize);

    // the meters (tools only: MeterForTools)
    static ProfilerRecorder allocRecorder, gcRecorder, mainAllocRecorder;
    static bool metersMade;

    /// <summary>Tools: the managed bytes allocated so far this frame (the profiler's counter: every thread's), or 0 with no meter.</summary>
    public static long AllocNowForTools() => metersMade && allocRecorder.Valid ? allocRecorder.CurrentValue : 0;

    /// <summary>Tools: the collector's time so far this frame (ns, the GC.Collect marker), or 0 with no meter.</summary>
    public static long GcNsNowForTools() => metersMade && gcRecorder.Valid ? gcRecorder.CurrentValue : 0;

    /// <summary>Tools (settle step): this thread's own allocations so far this frame (the GC.Alloc marker recorded only on the thread
    /// that made the meters, the main thread: its samples' time, ns; it grows with every allocation there and with no other
    /// thread's), or 0 with no meter.</summary>
    public static long MainAllocNsNowForTools() => metersMade && mainAllocRecorder.Valid ? mainAllocRecorder.CurrentValue : 0;

    /// <summary>Tools: the meters made (once, on the main thread; they stay for the session): the "GC Allocated In Frame" counter, the
    /// "GC.Collect" marker and the "GC.Alloc" marker on this thread only (found among the recorders this Unity offers, as the probe of
    /// 12-11 14:24 listed them).</summary>
    public static void MakeMetersForTools()
    {
        if (metersMade) return;
        metersMade = true;
        allocRecorder = ProfilerRecorder.StartNew(ProfilerCategory.Memory, "GC Allocated In Frame");
        var handles = new List<Unity.Profiling.LowLevel.Unsafe.ProfilerRecorderHandle>();
        Unity.Profiling.LowLevel.Unsafe.ProfilerRecorderHandle.GetAvailable(handles);
        foreach (var h in handles)
        {
            var name = Unity.Profiling.LowLevel.Unsafe.ProfilerRecorderHandle.GetDescription(h).Name;
            if (name == "GC.Collect" && !gcRecorder.Valid)
            {
                gcRecorder = new ProfilerRecorder(h, 1, ProfilerRecorderOptions.Default);
                gcRecorder.Start();
            }
            else if (name == "GC.Alloc" && !mainAllocRecorder.Valid)
            {
                mainAllocRecorder = new ProfilerRecorder(h, 1, ProfilerRecorderOptions.Default | ProfilerRecorderOptions.CollectOnlyOnCurrentThread);
                mainAllocRecorder.Start();
            }
        }
    }

    /// <summary>
    /// Tools (settle step): what the tools' switches ask for, made now, outside every frame of the look: the cost table
    /// (CostDetailForTools), the meters (MeterForTools), the frame log of FrameLogCapacity frames (FrameLogForTools). Run 5 made the
    /// frame log (60000 frames, 2.2 MB) inside the look's first frame with the territory on: 2.09 ms of it in the probe of 16:17. A tool
    /// calls this after setting its switches (a tool that does not is served before the next frame's clock starts).
    /// </summary>
    public void PrepareToolsForTools()
    {
        if (CostDetailForTools && PlanCostForTools == null) PlanCostForTools = new FrontRoomsShedPlacement.CostTable();
        if (MeterForTools && !metersMade) MakeMetersForTools();
        if (FrameLogForTools && frameMs == null)
        {
            var n = Mathf.Max(1, FrameLogCapacity);
            frameMs = new float[n];
            frameDid = new byte[n];
            frameNo = new int[n];
            frameSliceMs = new float[n];
            frameBuildMs = new float[n];
            frameGcMs = new float[n];
            frameBytes = new int[n];
            frameSliceBytes = new int[n];
            frameBuildBytes = new int[n];
            frameCollections = new int[n];
            frameMainNs = new int[n];
            frameSliceMainNs = new int[n];
            frameBuildMainNs = new int[n];
        }
    }

    bool ToolsWanted => (FrameLogForTools && frameMs == null) || (CostDetailForTools && PlanCostForTools == null) || (MeterForTools && !metersMade);

    // the lit beams this frame: a unit's beam, its level x fade
    readonly FrontRoomsShedPlacement.Beam[] litBeam = new FrontRoomsShedPlacement.Beam[MaxBeams];
    readonly float[] litLevel = new float[MaxBeams];
    int litCount, lastAnalytic = -1;
    readonly Vector4[] analytic = new Vector4[MaxBeams * 3];
    Light[] lights;
    MeshRenderer[] cones;
    Material beamMaterial;
    Texture2D cookie;
    Shader beamShader;
    static Mesh coneMesh;

    void Bind(FrontRoomsMapWorld world)
    {
        EnsureBlocks();
        map = world;
        if (bound || map == null) return;
        bound = true;
        FrontRoomsTerritoryLamps.CircuitShed += OnShed;
        FrontRoomsTerritoryLamps.CircuitRelit += OnRelit;
        map.ChunkBuiltAt += OnChunkBuilt;
        // the run starts with the territory on: the warm-up starts in this frame's LateUpdate, a budgeted step a frame (smooth step:
        // nothing of it runs here, in the frame of the start key)
        Warm.atBind = Enabled;
    }

    void OnDestroy()
    {
        if (bound)
        {
            FrontRoomsTerritoryLamps.CircuitShed -= OnShed;
            FrontRoomsTerritoryLamps.CircuitRelit -= OnRelit;
            if (map != null) map.ChunkBuiltAt -= OnChunkBuilt;
            bound = false;
        }
        // the look goes: its units go with it (none parked, no pool root made now)
        destroying = true;
        ClearAll();
        FlushPools();
        if (poolRoot != null) Gone(poolRoot.gameObject);
        if (toneOn) Shader.SetGlobalVector(ToneId, Vector4.zero);
        if (lastAnalytic > 0) Shader.SetGlobalFloat(CountId, 0f);
        if (beamMaterial != null) Gone(beamMaterial);
        if (Current == this) Current = null;
    }

    static void Gone(UnityEngine.Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) Destroy(o);
        else DestroyImmediate(o);
    }

    void EnsureBlocks()
    {
        if (block == null) block = new MaterialPropertyBlock();
        if (coneBlock == null) coneBlock = new MaterialPropertyBlock();
    }

    // ---------------------------------------------------------------- platform
    /// <summary>The handheld tier's unit (no feed EMT), as the map's lamps (FrontRoomsLampKit.PhoneTier).</summary>
    public static bool PhoneTier => FrontRoomsLampKit.PhoneTier;

    /// <summary>
    /// The heads light through FrontRooms/Surface's analytic term (no Light): iOS and Android players (their programs compile it),
    /// WebGL while WebGLPools, or a tool that forced it. The Editor and desktop players use real lights.
    /// </summary>
    public static bool AnalyticNow
    {
        get
        {
            if (ForceAnalyticForTools) return true;
#if UNITY_EDITOR
            return false;
#elif UNITY_WEBGL
            return WebGLPools;
#elif UNITY_IOS || UNITY_ANDROID
            return true;
#else
            return false;
#endif
        }
    }

    static bool BeamsNow
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return WebGLBeams;
#else
            return true;
#endif
        }
    }

    // ---------------------------------------------------------------- the schedule
    /// <summary>
    /// The heads' level (0..1) <paramref name="sinceShed"/> seconds after the circuit's CircuitShed and, once relit,
    /// <paramref name="sinceRelit"/> after its CircuitRelit; <paramref name="pilot"/>: the AC ON lamp.
    /// </summary>
    public static float Level(float sinceShed, bool relit, float sinceRelit, bool reduced, out bool pilot)
    {
        var onDelay = reduced ? ReducedOnDelay : OnDelay;
        var rise = reduced ? ReducedRise : OnRise;
        var offDelay = reduced ? ReducedOffDelay : OffDelay;
        var fall = reduced ? ReducedFall : OffFall;
        float up;
        if (sinceShed < onDelay) up = 0f;
        else if (sinceShed >= onDelay + rise) up = 1f;
        else
        {
            var u = (sinceShed - onDelay) / rise;
            up = reduced ? u : u * u;
        }
        var down = 1f;
        if (relit)
        {
            if (sinceRelit >= offDelay + fall) down = 0f;
            else if (sinceRelit > offDelay) down = 1f - (sinceRelit - offDelay) / fall;
        }
        pilot = sinceShed < onDelay || (relit && sinceRelit >= offDelay);
        return Mathf.Clamp01(up * down);
    }

    void OnShed(FrontRoomsTerritoryLamps.CircuitInfo info)
    {
        if (!states.TryGetValue(info.key, out var st))
        {
            st = spareStates.Count > 0 ? spareStates.Pop() : new State();
            states[info.key] = st;
            st.shedAt = info.at;
        }
        else
        {
            var reduced = FrontRoomsSettings.ReduceFlashing;
            var shown = st.relit ? Level(info.at - st.shedAt, true, info.at - st.relitAt, reduced, out _) : 0f;
            // shed again before the last relight's heads went out: they stay on (no dark gap, no second rise)
            st.shedAt = shown > 0f ? info.at - (reduced ? ReducedOnDelay + ReducedRise : OnDelay + OnRise) : info.at;
        }
        st.relit = false;
        st.relitAt = 0f;
        Enqueue(info.key);
    }

    void OnRelit(FrontRoomsTerritoryLamps.CircuitInfo info)
    {
        if (!states.TryGetValue(info.key, out var st) || st.relit) return;
        st.relit = true;
        st.relitAt = info.at;
    }

    void OnChunkBuilt(GridCoord chunk)
    {
        dropScratch.Clear();
        foreach (var k in failed)
            if (k.kind != FrontRoomsLampCircuits.Kind.Station && k.chunk == chunk) dropScratch.Add(k);
        foreach (var k in dropScratch) failed.Remove(k);
        failed.Remove(FrontRoomsLampCircuits.Key.Station);
        if (Enabled) EnqueueChunk(chunk, InRing(chunk));
    }

    bool Enabled
    {
        get
        {
            var ter = FrontRoomsTerritoryLamps.Current;
            return map != null && ter != null && ter.Enabled && map.Cache != null;
        }
    }

    // ---------------------------------------------------------------- the frame
    void LateUpdate() => Tick();

    /// <summary>Tools and tests: one frame of the look now (what LateUpdate runs).</summary>
    public void TickForTools() => Tick();

    void Tick()
    {
        // tools only: what their switches ask for, before the frame's clock starts (settle step)
        if (ToolsWanted) PrepareToolsForTools();
        var meter = MeterForTools && frameMs != null && metersMade;
        long b0 = 0, g0 = 0, m0 = 0;
        var c0 = 0;
        if (meter)
        {
            b0 = AllocNowForTools();
            g0 = GcNsNowForTools();
            m0 = MainAllocNsNowForTools();
            c0 = GC.CollectionCount(0);
        }
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        tickStart = t0;
        did = 0;
        tSliceMs = tBuildMs = -1f;
        tSliceBytes = tBuildBytes = tSliceMainNs = tBuildMainNs = -1;
        TickInner();
        var ms = Ms(t0);
        // every frame of the look counts, the warm-up's too (smooth step: its steps are frames like the others)
        if (ms > TickMaxMs) TickMaxMs = ms;
        if ((did & DidWarm) != 0 && ms > Warm.frameMaxMs) Warm.frameMaxMs = ms;
        if (frameMs != null && frameCount < frameMs.Length && (did & DidOn) != 0)
        {
            frameMs[frameCount] = ms;
            frameDid[frameCount] = did;
            frameNo[frameCount] = Time.frameCount;
            frameSliceMs[frameCount] = tSliceMs;
            frameBuildMs[frameCount] = tBuildMs;
            frameSliceBytes[frameCount] = tSliceBytes;
            frameBuildBytes[frameCount] = tBuildBytes;
            frameSliceMainNs[frameCount] = tSliceMainNs;
            frameBuildMainNs[frameCount] = tBuildMainNs;
            if (meter)
            {
                frameBytes[frameCount] = (int)Math.Min(int.MaxValue, AllocNowForTools() - b0);
                frameGcMs[frameCount] = (GcNsNowForTools() - g0) / 1e6f;
                frameCollections[frameCount] = GC.CollectionCount(0) - c0;
                frameMainNs[frameCount] = (int)Math.Min(int.MaxValue, MainAllocNsNowForTools() - m0);
            }
            else
            {
                frameBytes[frameCount] = -1;
                frameGcMs[frameCount] = -1f;
                frameCollections[frameCount] = -1;
                frameMainNs[frameCount] = -1;
            }
            frameCount++;
        }
    }

    static float Ms(long since) => (float)((System.Diagnostics.Stopwatch.GetTimestamp() - since) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);

    void TickInner()
    {
        EnsureBlocks();
        var on = Enabled;
        if (on != toneOn)
        {
            toneOn = on;
            Shader.SetGlobalVector(ToneId, on ? ShedTone : Vector4.zero);
        }
        if (!on)
        {
            if (units.Count > 0 || states.Count > 0 || queue.Count > 0 || job != null || ready != null || parking.Count > 0) ClearAll();
            litCount = 0;
            Publish();
            return;
        }
        did |= DidOn;
        // the entry gate (settle step): until the frame's own code has run once, one small piece a frame and nothing else
        if (gate < GatePieces)
        {
            GateStep();
            return;
        }
        TickBody();
    }

    void TickBody()
    {
        var ter = Sync();
        var now = ter.Clock;
        var reduced = FrontRoomsSettings.ReduceFlashing;
        // table work and arithmetic first, then the lights: nothing a unit does can keep this frame's lights from being published
        DropDead();
        Collect(now, reduced);
        Publish();
        // then the units themselves (lenses, pilots, cones, events), the ring and its chunks, one step of the warm-up or of the
        // build, the tidy
        ShowUnits(now, reduced);
        Ring();
        EnqueueRing();
        ParkSome();
        if (warmStage != WarmStage.Done) WarmStep();
        else BuildOne();
        Tidy(now, reduced);
    }

    // ---------------------------------------------------------------- the entry gate (settle step)
    // Mono compiles a method at its first call (the Editor, desktop players), and run 5's first frame with the territory on compiled
    // the frame's whole code at once (the probe of 12-11 16:17, main's code, edit mode, cold: the look's methods on the frame's path
    // 0.01-0.42 ms each, 2.46 ms in all; the key tables' generic code 0.18-0.92 ms; then the first ring's chunks). Until that code has
    // run once, each frame with the territory on runs one of these pieces and nothing else: a step of the frame called once on its
    // empty tables (the territory just on: no unit, no plan; a shed meanwhile is only queued), a method compiled alone, or the key
    // tables' code touched on scratch tables. IL2CPP (iOS, WebGL) has nothing to compile: no piece.
#if UNITY_EDITOR || ENABLE_MONO
    const int GatePieces = 14;
#else
    const int GatePieces = 0;
#endif
    int gate;

    void GateStep()
    {
        did |= DidGate;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
#if UNITY_EDITOR || ENABLE_MONO
        var piece = gate;
#endif
        gate++;
#if UNITY_EDITOR || ENABLE_MONO
        var ter = FrontRoomsTerritoryLamps.Current;
        var now = ter != null ? ter.Clock : 0f;
        var reduced = FrontRoomsSettings.ReduceFlashing;
        var k = default(FrontRoomsLampCircuits.Key);
        try
        {
            switch (piece)
            {
                // the frame's first step first, as the frame would take it (a new territory and floor: the empty tables cleared)
                case 0: Sync(); break;
                case 1: Compile((Action)TickBody); break;
                case 2: DropDead(); Compile((Func<FrontRoomsShedUnit, bool>)Stands); Compile((Func<FrontRoomsShedUnit, bool>)Near); break;
                case 3: Collect(now, reduced); break;
                case 4: Publish(); ShowUnits(now, reduced); break;
                case 5: Tidy(now, reduced); ParkSome(); break;
                case 6:
                    gateTable.TryGetValue(k, out _);
                    gateTable.ContainsKey(k);
                    break;
                case 7:
                    gateTable[k] = null;
                    foreach (var kv in gateTable) if (kv.Value != null) break;
                    gateTable.Remove(k);
                    gateTable.Clear();
                    break;
                case 8:
                    gateSet.Add(k);
                    gateSet.Contains(k);
                    foreach (var x in gateSet) if (x.Valid) break;
                    gateSet.Remove(k);
                    gateSet.Clear();
                    break;
                case 9:
                    gateList.Add(k);
                    gateList.Contains(k);
                    gateList.RemoveAt(0);
                    gateList.Clear();
                    Compile((Action)Ring);
                    break;
                case 10:
                    Compile((Action)EnqueueRing);
                    Compile((Action<GridCoord, bool>)EnqueueChunk);
                    Compile((Action<FrontRoomsLampCircuits.Key>)Enqueue);
                    Compile((Func<GridCoord, bool>)InRing);
                    break;
                case 11: Compile((Action<FrontRoomsLampCircuits.Key, bool>)DropUnit); Compile((Action)ParkLast); Compile((Action<FrontRoomsShedUnit>)Park); break;
                case 12: Compile((Action)WarmStep); Compile((Action<Type>)ListType); break;
                default: Compile((Func<float, bool>)WarmOne); break;
            }
        }
        catch (Exception e)
        {
            // a piece that throws ends the gate (the frame's code then compiles where it first runs, as before the gate existed)
            if (logged++ < 24) Debug.LogException(e);
            gate = GatePieces;
        }
#endif
        var ms = Ms(t0);
        var w = Warm;
        w.gatePieces++;
        w.gateMs += ms;
        if (ms > w.gateMaxMs) w.gateMaxMs = ms;
        if (w.gateFirstFrame < 0) w.gateFirstFrame = Time.frameCount;
        w.gateLastFrame = Time.frameCount;
        if (FrameLogForTools && w.gateMsList.Count < 64) w.gateMsList.Add(ms);
    }

#if UNITY_EDITOR || ENABLE_MONO
    // One method compiled alone (its function pointer, as Prepare does).
    static void Compile(Delegate d)
    {
        if (d != null) Prepare(d.Method);
    }
#endif

    // The territory and the floor as this frame finds them: a new territory or a new floor (NextFloor: the old floor's chunks go
    // with their units) clears the table.
    FrontRoomsTerritoryLamps Sync()
    {
        var ter = FrontRoomsTerritoryLamps.Current;
        if (ter != territory)
        {
            territory = ter;
            ClearAll();
        }
        if (map.Cache != cacheSeen)
        {
            cacheSeen = map.Cache;
            ClearAll();
        }
        return ter;
    }

    // ---------------------------------------------------------------- the warm-up (smooth step: across frames)
    /// <summary>Tools: what the warm-up did and cost: atBind (the territory was on when the look was bound: the run's start), its
    /// frames (Time.frameCount, first and last) and their count, its work in all (ms, the steps' own time) and by part: the code
    /// compiled (the shed's methods, the map's methods a plan calls), the lights (cookie, Light objects), the cones (shader,
    /// material, mesh, cone objects), the plan loops and plans, the unit pool and the plate pool (the plate kit loads with its
    /// first); the longest frame of the look among its frames; the method that took longest to compile.</summary>
    public sealed class WarmReport
    {
        public bool done, atBind, started;
        public int firstFrame = -1, lastFrame = -1, frames, methods, externalMethods, units, plates, plans, bigMethods;
        public float totalMs, codeMs, externalMs, lightsMs, conesMs, loopsMs, plansMs, unitsMs, platesMs, plateKitMs, frameMaxMs, longestMethodMs, firstUnitMs;
        public string longestMethod = "", note = "";
        /// <summary>Tools (FrameLogForTools): each compiled method and its time (ms), in order.</summary>
        public readonly List<string> methodNames = new List<string>();
        public readonly List<float> methodMs = new List<float>();
        /// <summary>Tools (settle step): the entry gate before it: its pieces (one a frame), their time in all and the longest, its
        /// frames (Time.frameCount, first and last), each piece's time (FrameLogForTools); the large pieces of the warm-up put off to
        /// a fresher frame.</summary>
        public int gatePieces, gateFirstFrame = -1, gateLastFrame = -1, deferred;
        public float gateMs, gateMaxMs;
        public readonly List<float> gateMsList = new List<float>();
    }

    /// <summary>Tools: the warm-up's report.</summary>
    public readonly WarmReport Warm = new WarmReport();
    /// <summary>The warm-up is done (the ring's plans may start).</summary>
    public bool WarmDone => warmStage == WarmStage.Done;

    enum WarmStage : byte { Start, ListTypes, Code, MapCalls, Cookie, Lights, Shader, Material, Mesh, Cones, Loops, Plans, Units, Plates, Done }
    WarmStage warmStage;
    long warmFrameStart;
    float unitMsGuess = 2f, plateMsGuess = 2f;
    int warmDefers;

    // A large piece of the warm-up starts only while the frame's own work so far is under WarmAloneMs (settle step: the frame's other
    // work, the ring's chunks among it, came before it), put off at most WarmDeferMax frames in a row: true, put off (end the frame).
    bool WarmPutOff()
    {
        if (Ms(tickStart) <= WarmAloneMs || warmDefers >= WarmDeferMax)
        {
            warmDefers = 0;
            return false;
        }
        warmDefers++;
        Warm.deferred++;
        return true;
    }

    // One frame's step of the warm-up: pieces of work until the budget the frame's own work left is spent (at least MinSliceMs); a
    // large method, the first unit or plate, starts a frame and ends it. Never throws into the frame: a throw ends the warm-up
    // (what was made stays; the rest is made on demand, as before the warm-up existed).
    void WarmStep()
    {
        var w = Warm;
        did |= DidWarm;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        warmFrameStart = t0;
        if (!w.started)
        {
            w.started = true;
            w.firstFrame = Time.frameCount;
        }
        var budget = Mathf.Max(MinSliceMs, PlanBudgetMs - Ms(tickStart));
        var end = t0 + (long)(budget * System.Diagnostics.Stopwatch.Frequency / 1000.0);
        try
        {
            while (warmStage != WarmStage.Done)
            {
                if (WarmOne(budget)) break;
                if (System.Diagnostics.Stopwatch.GetTimestamp() >= end) break;
            }
        }
        catch (Exception e)
        {
            w.note = "threw " + e.GetType().Name + ": " + e.Message;
            if (logged++ < 24) Debug.LogException(e);
            warmStage = WarmStage.Done;
        }
        w.totalMs += Ms(t0);
        w.frames++;
        if (warmStage == WarmStage.Done && !w.done)
        {
            w.done = true;
            w.lastFrame = Time.frameCount;
#if UNITY_EDITOR || ENABLE_MONO
            warmMethods = null;
            warmIL = null;
            warmTypes = null;
#endif
        }
    }

    // One piece of the warm-up; true: end this frame after it (a large piece runs alone).
    bool WarmOne(float budget)
    {
        var w = Warm;
        var t = System.Diagnostics.Stopwatch.GetTimestamp();
        var spent = Ms(warmFrameStart);
        switch (warmStage)
        {
            case WarmStage.Start:
#if UNITY_EDITOR || ENABLE_MONO
                warmMethods = new List<System.Reflection.MethodBase>(512);
                warmIL = new List<int>(512);
                warmTypes = new Stack<Type>(64);
                warmTypes.Push(typeof(FrontRoomsShedLook));
                warmTypes.Push(typeof(FrontRoomsShedUnit));
                warmTypes.Push(typeof(FrontRoomsShedPlacement));
                warmIndex = 0;
                warmStage = WarmStage.ListTypes;
#else
                warmStage = WarmStage.MapCalls;
#endif
                return false;
#if UNITY_EDITOR || ENABLE_MONO
            case WarmStage.ListTypes:
            {
                if (warmTypes.Count == 0) { warmStage = WarmStage.Code; return false; }
                // the first type (the placement's, the largest: 0.59 ms with the listing's own code cold in the probe of 16:17) in a
                // fresh frame
                var first = w.methods == 0 && warmMethods.Count == 0;
                if (first && WarmPutOff()) return true;
                ListType(warmTypes.Pop());
                w.codeMs += Ms(t);
                return first;
            }
            case WarmStage.Code:
            {
                if (warmIndex >= warmMethods.Count) { warmStage = WarmStage.MapCalls; return false; }
                var m = warmMethods[warmIndex];
                // its IL's size, read when it comes up (a whole type's at once could outlast the frame)
                if (warmIL[warmIndex] < 0) warmIL[warmIndex] = ILSize(m);
                var big = warmIL[warmIndex] >= BigMethodIL;
                // a large method compiles alone, at the start of a frame (settle step: a frame whose own work so far is small)
                if (big && (Ms(warmFrameStart) > .05f || WarmPutOff())) return true;
                warmIndex++;
                var tm = System.Diagnostics.Stopwatch.GetTimestamp();
                var ok = Prepare(m);
                var ms = Ms(tm);
                w.codeMs += Ms(t);
                if (!ok) return big;
                w.methods++;
                if (big) w.bigMethods++;
                if (ms > w.longestMethodMs)
                {
                    w.longestMethodMs = ms;
                    w.longestMethod = (m.DeclaringType != null ? m.DeclaringType.Name + "." : "") + m.Name;
                }
                if (FrameLogForTools)
                {
                    w.methodNames.Add((m.DeclaringType != null ? m.DeclaringType.Name + "." : "") + m.Name + (big ? " [alone]" : ""));
                    w.methodMs.Add(ms);
                }
                return big;
            }
#endif
            case WarmStage.MapCalls:
            {
                // the map's own methods a plan calls, each called once for real in a step of its own (the map's class is too large to
                // walk by reflection inside a frame's budget): their compile, and their callees', lands here, not in a plan's slice
                var done = MapCall(warmCall++);
                w.externalMs += Ms(t);
                w.externalMethods = warmCall;
                if (done) warmStage = WarmStage.Cookie;
                return false;
            }
            case WarmStage.Cookie:
                if (cookie == null) cookie = Resources.Load<Texture2D>(CookiePath);
                warmStage = WarmStage.Lights;
                w.lightsMs += Ms(t);
                return false;
            case WarmStage.Lights:
                if (!AnalyticNow && lights == null) MakeLights();
                warmStage = WarmStage.Shader;
                w.lightsMs += Ms(t);
                return false;
            case WarmStage.Shader:
                if (BeamsNow && beamShader == null) beamShader = Resources.Load<Shader>(BeamShaderPath);
                warmStage = WarmStage.Material;
                w.conesMs += Ms(t);
                return false;
            case WarmStage.Material:
                if (beamShader != null && beamMaterial == null) beamMaterial = MakeBeamMaterial(beamShader, nearFadeOn);
                warmStage = WarmStage.Mesh;
                w.conesMs += Ms(t);
                return false;
            case WarmStage.Mesh:
                if (BeamsNow) ConeMesh();
                warmStage = WarmStage.Cones;
                w.conesMs += Ms(t);
                return false;
            case WarmStage.Cones:
                if (BeamsNow && cones == null) MakeCones();
                warmStage = WarmStage.Loops;
                w.conesMs += Ms(t);
                return false;
            case WarmStage.Loops:
                scratch.Prepare();
                warmStage = WarmStage.Plans;
                w.loopsMs += Ms(t);
                return false;
            case WarmStage.Plans:
                while (sparePlans.Count < PlanPool) sparePlans.Push(new FrontRoomsShedPlacement.Plan());
                w.plans = sparePlans.Count;
                warmStage = WarmStage.Units;
                w.plansMs += Ms(t);
                return false;
            case WarmStage.Units:
            {
                EnsurePoolTier();
                if (spareUnits.Count >= UnitPool) { warmStage = WarmStage.Plates; return false; }
                // a unit when the frame has room for one (the first alone: it loads the kit)
                if (spent > .05f && spent + unitMsGuess > budget) return true;
                spareUnits.Push(FrontRoomsShedUnit.MakePooled(poolPhone, poolUserValues, PoolRoot()));
                var ms = Ms(t);
                if (w.units == 0) w.firstUnitMs = ms;
                w.units++;
                w.unitsMs += ms;
                unitMsGuess = w.units == 1 ? Mathf.Min(ms, 1f) : Mathf.Max(ms, unitMsGuess * .8f);
                return false;
            }
            case WarmStage.Plates:
            {
                EnsurePoolTier();
                if (sparePlates.Count >= PlatePool) { warmStage = WarmStage.Done; return false; }
                if (spent > .05f && spent + plateMsGuess > budget) return true;
                sparePlates.Push(FrontRoomsShedUnit.MakePlate(poolPhone, poolUserValues, PoolRoot()));
                var ms = Ms(t);
                if (w.plates == 0) w.plateKitMs = ms;
                w.plates++;
                w.platesMs += ms;
                plateMsGuess = w.plates == 1 ? Mathf.Min(ms, 1f) : Mathf.Max(ms, plateMsGuess * .8f);
                return false;
            }
        }
        warmStage = WarmStage.Done;
        return false;
    }

#if UNITY_EDITOR || ENABLE_MONO
    // the code warm-up's list: every method of the shed's code (and of its nested types: the placement's worker loops among them)
    List<System.Reflection.MethodBase> warmMethods;
    List<int> warmIL;
    Stack<Type> warmTypes;
    int warmIndex;

    void ListType(Type t)
    {
        const System.Reflection.BindingFlags All = System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.Instance
            | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.DeclaredOnly;
        if (t.ContainsGenericParameters) return;
        foreach (var m in t.GetMethods(All)) AddWarm(m);
        foreach (var c in t.GetConstructors(All)) if (!c.IsStatic) AddWarm(c);
        foreach (var nested in t.GetNestedTypes(System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic)) warmTypes.Push(nested);
    }

    void AddWarm(System.Reflection.MethodBase m)
    {
        if (m.IsAbstract || m.ContainsGenericParameters) return;
        warmMethods.Add(m);
        warmIL.Add(-1);
    }

    static int ILSize(System.Reflection.MethodBase m)
    {
        try
        {
            var body = m.GetMethodBody();
            return body != null ? body.GetILAsByteArray().Length : 0;
        }
        catch (Exception)
        {
            return 0;
        }
    }
#endif

    // The map's methods a plan calls, one call (or a pair) a step at the player's cell and its east neighbour: true after the last.
    int warmCall;
    readonly List<GridCoord> warmCells = new List<GridCoord>(64);
    readonly FrontRoomsTrofferKit.LiveLamp[] warmLamps = new FrontRoomsTrofferKit.LiveLamp[24];

    bool MapCall(int i)
    {
        var player = map.Player;
        var ter = FrontRoomsTerritoryLamps.Current;
        if (player == null || ter == null || map.Cache == null) return true;
        var cell = map.CellOf(player.position);
        var east = new GridCoord(cell.x + 1, cell.y);
        switch (i)
        {
            case 0: ter.Circuits.CellsOf(ter.Circuits.CircuitOf(cell), warmCells); return false;
            case 1: ter.Circuits.MainOpening(ter.Circuits.CircuitOf(cell), out _, out _, out _); return false;
            case 2: FrontRoomsShedPlacement.Sheddable(map, ter.Circuits, ter.Circuits.CircuitOf(cell), warmCells, toolScratchCells); return false;
            case 3: map.EffectiveEdge(cell, east); map.ZoneOf(cell); map.CellCenter(east); return false;
            case 4: map.ArchWidthBetween(cell, east); map.CrossingPoint(cell, east); return false;
            case 5: map.IsPoolCell(cell); map.IsReserved(cell); map.InExitApproach(cell); map.RunRoomAt(cell); return false;
            case 6: map.LampModeOf(cell); map.LampModeOf(east); return false;
            case 7: map.Cache.TryGetGenerated(MapGrid.ChunkOf(cell), out _); map.ChunkRoot(MapGrid.ChunkOf(cell)); return false;
            case 8: FrontRoomsTrofferKit.LampsNear(map.CellCenter(cell), FrontRoomsShedPlacement.LampReach, warmLamps); return false;
            case 9: Physics.CheckBox(map.CellCenter(cell) + Vector3.down * 50f, new Vector3(.1f, .1f, .1f), Quaternion.identity, ~0, QueryTriggerInteraction.Ignore); return true;
            default: return true;
        }
    }

    readonly List<GridCoord> toolScratchCells = new List<GridCoord>(64);

    /// <summary>
    /// Mono compiles a method the first time it runs (the Editor and desktop players), and a plan's first slices would pay for it:
    /// every method of the shed's code (the look, the unit, the placement and its worker loops) compiled now, at once (tools and
    /// tests; the look's own warm-up compiles them a frame-budgeted step at a time). IL2CPP builds (iOS, WebGL) have nothing to
    /// compile: 0. The methods compiled.
    /// </summary>
    public static int PrepareCode()
    {
#if UNITY_EDITOR || ENABLE_MONO
        return PrepareAll(typeof(FrontRoomsShedPlacement)) + PrepareAll(typeof(FrontRoomsShedUnit)) + PrepareAll(typeof(FrontRoomsShedLook));
#else
        return 0;
#endif
    }

#if UNITY_EDITOR || ENABLE_MONO
    // Every method and constructor of t and of its nested types (the iterators' state machines among them), compiled through its
    // function pointer (Mono's RuntimeHelpers.PrepareMethod compiles nothing); generic or abstract ones are left.
    static int PrepareAll(Type t)
    {
        const System.Reflection.BindingFlags All = System.Reflection.BindingFlags.Static | System.Reflection.BindingFlags.Instance
            | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.DeclaredOnly;
        var n = 0;
        if (t.ContainsGenericParameters) return 0;
        foreach (var m in t.GetMethods(All)) if (Prepare(m)) n++;
        foreach (var c in t.GetConstructors(All)) if (!c.IsStatic && Prepare(c)) n++;
        foreach (var nested in t.GetNestedTypes(System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic)) n += PrepareAll(nested);
        return n;
    }

    static bool Prepare(System.Reflection.MethodBase m)
    {
        if (m.IsAbstract || m.ContainsGenericParameters) return false;
        try
        {
            m.MethodHandle.GetFunctionPointer();
            return true;
        }
        catch (Exception)
        {
            return false;
        }
    }
#endif

    // ---------------------------------------------------------------- the pools (smooth step)
    Transform PoolRoot()
    {
        if (poolRoot != null) return poolRoot;
        var go = new GameObject("FrontRooms shed look pool (parked units)");
        go.SetActive(false);
        poolRoot = go.transform;
        return poolRoot;
    }

    // The pool holds units of the tier the look builds now (phone: no feed; user values: the shared lens material): a change of tier
    // (a tool's) empties it.
    void EnsurePoolTier()
    {
        var phone = PhoneTier;
        var uv = FrontRoomsUserValue.Enabled;
        if (poolTier && phone == poolPhone && uv == poolUserValues) return;
        if (poolTier) FlushPools();
        poolTier = true;
        poolPhone = phone;
        poolUserValues = uv;
    }

    void FlushPools()
    {
        while (spareUnits.Count > 0) spareUnits.Pop().Destroy();
        while (sparePlates.Count > 0) FrontRoomsShedUnit.Destroy(sparePlates.Pop());
    }

    FrontRoomsShedPlacement.Plan TakePlan()
    {
        if (sparePlans.Count > 0) return sparePlans.Pop();
        PlanPoolGrowth++;
        return new FrontRoomsShedPlacement.Plan();
    }

    void GivePlan(FrontRoomsShedPlacement.Plan plan)
    {
        if (plan != null) sparePlans.Push(plan);
    }

    FrontRoomsShedUnit TakeUnit()
    {
        EnsurePoolTier();
        // the pool empty: a unit still waiting to be parked is parked now and serves
        while (spareUnits.Count == 0 && parking.Count > 0) ParkLast();
        while (spareUnits.Count > 0)
        {
            var u = spareUnits.Pop();
            if (u.Root != null) return u;
        }
        UnitPoolGrowth++;
        return FrontRoomsShedUnit.MakePooled(poolPhone, poolUserValues, PoolRoot());
    }

    FrontRoomsShedUnit.Part TakePlate()
    {
        EnsurePoolTier();
        while (sparePlates.Count == 0 && parking.Count > 0) ParkLast();
        while (sparePlates.Count > 0)
        {
            var p = sparePlates.Pop();
            if (p.Alive) return p;
        }
        PlatePoolGrowth++;
        return FrontRoomsShedUnit.MakePlate(poolPhone, poolUserValues, PoolRoot());
    }

    // A unit leaves the table: its plan returns at once; what stands of it is parked in the pool (a part its chunk's drop destroyed is
    // gone), now (now: a dead unit, a cleared table, a tool) or a few a frame (ParkSome: the ring's and the tidy's drops; parking
    // deactivates a unit's renderers, about 0.05 ms each, and a ring that moves drops dozens at once); a unit waiting to be parked
    // stands as it was, dark. While the look itself goes, the unit is destroyed instead.
    bool destroying;
    readonly List<FrontRoomsShedUnit> parking = new List<FrontRoomsShedUnit>(TableSize);
    readonly List<FrontRoomsLampCircuits.Key> parkingKeys = new List<FrontRoomsLampCircuits.Key>(TableSize);
    /// <summary>The share of a frame (ms) the look spends parking units that left the table (at least one a frame while any wait).</summary>
    public const float ParkBudgetMs = .25f;

    void ReleaseUnit(FrontRoomsLampCircuits.Key key, FrontRoomsShedUnit u, bool now)
    {
        if (u == null) return;
        if (destroying)
        {
            u.Destroy();
            return;
        }
        GivePlan(u.plan);
        u.plan = null;
        if (now) Park(u);
        else
        {
            parking.Add(u);
            parkingKeys.Add(key);
        }
    }

    void Park(FrontRoomsShedUnit u)
    {
        if (destroying)
        {
            u.Destroy();
            return;
        }
        var plate = u.Release(PoolRoot());
        if (plate != null && plate.Alive && plate.phone == poolPhone && plate.userValues == poolUserValues) sparePlates.Push(plate);
        else FrontRoomsShedUnit.Destroy(plate);
        if (u.Root != null && u.Phone == poolPhone && u.UserValues == poolUserValues) spareUnits.Push(u);
        else u.Destroy();
    }

    void ParkLast()
    {
        var i = parking.Count - 1;
        var u = parking[i];
        parking.RemoveAt(i);
        parkingKeys.RemoveAt(i);
        Park(u);
    }

    // The units waiting, parked within ParkBudgetMs (at least one).
    void ParkSome()
    {
        if (parking.Count == 0) return;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        do ParkLast();
        while (parking.Count > 0 && Ms(t0) < ParkBudgetMs);
        UnitsParked++;
    }

    // A unit of this circuit still waiting to be parked goes now (its circuit is about to get a new one: never two cabinets at once).
    void ParkNow(FrontRoomsLampCircuits.Key key)
    {
        for (var i = parkingKeys.Count - 1; i >= 0; i--)
        {
            if (!parkingKeys[i].Equals(key)) continue;
            var u = parking[i];
            parking.RemoveAt(i);
            parkingKeys.RemoveAt(i);
            Park(u);
        }
    }

    void ParkAll()
    {
        while (parking.Count > 0) ParkLast();
    }

    void ClearAll()
    {
        foreach (var kv in units) ReleaseUnit(kv.Key, kv.Value, true);
        units.Clear();
        ParkAll();
        foreach (var kv in states) spareStates.Push(kv.Value);
        states.Clear();
        queue.Clear();
        queued.Clear();
        failed.Clear();
        // a plan left part way: its plan returns (the scratch makes its loops again at the next Begin)
        if (job != null) GivePlan(job.plan);
        job = null;
        GivePlan(ready);
        ready = null;
        ringKnown = false;
        ringPending.Clear();
        ringNext = 0;
        litCount = 0;
        if (lights != null) foreach (var l in lights) if (l != null) l.enabled = false;
        if (cones != null) foreach (var c in cones) if (c != null) c.enabled = false;
    }

    // ---------------------------------------------------------------- the ring and the build queue
    bool InRing(GridCoord chunk) => ringKnown && Mathf.Abs(chunk.x - playerChunk.x) <= RingChunks && Mathf.Abs(chunk.y - playerChunk.y) <= RingChunks;

    void Ring()
    {
        var player = map.Player;
        if (player == null) return;
        var chunk = MapGrid.ChunkOf(map.CellOf(player.position));
        if (ringKnown && chunk == playerChunk) return;
        ringKnown = true;
        playerChunk = chunk;
        did |= DidRing;
        // the ring's chunks, queued by EnqueueRing (settle step: a chunk at least a frame, then while the frame's own work is under
        // RingBudgetMs; run 5 queued all nine in the ring's frame, their circuits' partitions worked out there: 1.36 ms cold)
        ringPending.Clear();
        ringNext = 0;
        for (var dy = -RingChunks; dy <= RingChunks; dy++)
        for (var dx = -RingChunks; dx <= RingChunks; dx++)
            ringPending.Add(new GridCoord(chunk.x + dx, chunk.y + dy));
        // units the ring left that no shed holds (parked a few a frame)
        dropScratch.Clear();
        foreach (var kv in units)
            if (!InRing(kv.Value.plan.chunk) && !states.ContainsKey(kv.Key)) dropScratch.Add(kv.Key);
        foreach (var k in dropScratch) DropUnit(k, false);
    }

    // The ring's chunks still to queue, in the ring's order: one at least, then while the frame's own work is under RingBudgetMs (a
    // chunk the map has not built, or dropped meanwhile, is passed over: its ChunkBuiltAt queues it).
    void EnqueueRing()
    {
        if (ringNext >= ringPending.Count) return;
        do
        {
            var c = ringPending[ringNext++];
            if (map.ChunkRoot(c) != null) EnqueueChunk(c, true);
        }
        while (ringNext < ringPending.Count && Ms(tickStart) < RingBudgetMs);
        if (ringNext >= ringPending.Count)
        {
            ringPending.Clear();
            ringNext = 0;
        }
    }

    void EnqueueChunk(GridCoord chunk, bool all)
    {
        var circuits = FrontRoomsTerritoryLamps.Current != null ? FrontRoomsTerritoryLamps.Current.Circuits : null;
        if (circuits == null) return;
        keyScratch.Clear();
        var o = MapGrid.ChunkOrigin(chunk);
        for (var j = 0; j < MapGrid.ChunkCells; j++)
        for (var i = 0; i < MapGrid.ChunkCells; i++)
        {
            var k = circuits.CircuitOf(new GridCoord(o.x + i, o.y + j));
            if (!k.Valid || keyScratch.Contains(k)) continue;
            keyScratch.Add(k);
        }
        foreach (var k in keyScratch)
            if (all || states.ContainsKey(k)) Enqueue(k);
    }

    void Enqueue(FrontRoomsLampCircuits.Key key)
    {
        if (failed.Contains(key) || queued.Contains(key)) return;
        if (units.TryGetValue(key, out var u) && Stands(u)) return;
        if ((job != null && jobKey.Equals(key)) || (ready != null && ready.key.Equals(key))) return;
        queue.Add(key);
        queued.Add(key);
    }

    // The next circuit to plan: a shed one first (its unit shows the heads the schedule gives), else the one whose chunk is nearest
    // the player's, the queue's order breaking ties.
    int PickNext()
    {
        var pick = -1;
        var bestD = int.MaxValue;
        for (var i = 0; i < queue.Count; i++)
        {
            var k = queue[i];
            if (states.ContainsKey(k)) return i;
            // the station's key holds no chunk: taken as a neighbour's
            var d = k.kind == FrontRoomsLampCircuits.Kind.Station ? 1 : Mathf.Max(Mathf.Abs(k.chunk.x - playerChunk.x), Mathf.Abs(k.chunk.y - playerChunk.y));
            if (d < bestD) { bestD = d; pick = i; }
        }
        return pick < 0 ? 0 : pick;
    }

    // One step of the build a frame: a made plan's unit (its own frame), else a slice of the plan being made (PlanBudgetMs), else the
    // next plan begun and sliced.
    void BuildOne()
    {
        if (ready != null)
        {
            var plan = ready;
            ready = null;
            var bb = MeterForTools && metersMade ? AllocNowForTools() : 0;
            var bm = MeterForTools && metersMade ? MainAllocNsNowForTools() : 0;
            var tb = System.Diagnostics.Stopwatch.GetTimestamp();
            BuildFrom(plan);
            var bms = Ms(tb);
            if (MeterForTools && metersMade)
            {
                tBuildBytes = (int)(AllocNowForTools() - bb);
                tBuildMainNs = (int)(MainAllocNsNowForTools() - bm);
            }
            tBuildMs = bms;
            if (bms > BuildMaxMs) BuildMaxMs = bms;
            UnitsBuilt++;
            did |= DidBuild;
            return;
        }
        if (job == null)
        {
            var key = default(FrontRoomsLampCircuits.Key);
            var found = false;
            while (queue.Count > 0 && !found)
            {
                var pick = PickNext();
                key = queue[pick];
                queue.RemoveAt(pick);
                queued.Remove(key);
                if (units.TryGetValue(key, out var old))
                {
                    if (Stands(old)) continue;
                    DropUnit(key, true);
                }
                found = true;
            }
            if (!found) return;
            var ter = FrontRoomsTerritoryLamps.Current;
            if (ter == null) return;
            var ts = System.Diagnostics.Stopwatch.GetTimestamp();
            Physics.SyncTransforms();
            var sms = Ms(ts);
            if (sms > SyncMaxMs) SyncMaxMs = sms;
            jobKey = key;
            var tg = System.Diagnostics.Stopwatch.GetTimestamp();
            scratch.Cost = PlanCostForTools;
            job = FrontRoomsShedPlacement.Begin(map, ter.Circuits, key, scratch, TakePlan());
            var gms = Ms(tg);
            if (gms > BeginMaxMs) BeginMaxMs = gms;
            did |= DidBegin;
        }
        // the slice gets what this frame's own work (and a plan's begin) left of the budget
        var left = Mathf.Max(MinSliceMs, PlanBudgetMs - Ms(tickStart));
        var sb = MeterForTools && metersMade ? AllocNowForTools() : 0;
        var sm = MeterForTools && metersMade ? MainAllocNsNowForTools() : 0;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        did |= DidSlice;
        bool more;
        try { more = job.Step(left); }
        catch (Exception e)
        {
            // a plan that throws gives up its circuit (logged once a run), never the frame
            if (logged++ < 24) Debug.LogException(e);
            failed.Add(jobKey);
            GivePlan(job.plan);
            job = null;
            return;
        }
        var ms = Ms(t0);
        if (MeterForTools && metersMade)
        {
            tSliceBytes = (int)(AllocNowForTools() - sb);
            tSliceMainNs = (int)(MainAllocNsNowForTools() - sm);
        }
        tSliceMs = ms;
        if (ms > PlanStepMaxMs) PlanStepMaxMs = ms;
        PlanSteps++;
        if (more) return;
        var made = job;
        job = null;
        PlansDone++;
        did |= DidPlanDone;
        LastPlanMs = made.TotalMs;
        PlanTotalSumMs += made.TotalMs;
        if (made.TotalMs > PlanTotalMaxMs) PlanTotalMaxMs = made.TotalMs;
        PlanSlicesSum += made.Slices;
        if (made.Slices > PlanSlicesMax) PlanSlicesMax = made.Slices;
        if (!made.plan.ok)
        {
            // no log line (a string is an allocation): the outcome is counted for tools
            failed.Add(jobKey);
            if (made.plan.outcome == FrontRoomsShedPlacement.Outcome.NoMount) PlansNoMount++;
            GivePlan(made.plan);
            return;
        }
        // the ring has left it while it was planned and no shed holds it: no unit
        if (ringKnown && !InRing(made.plan.chunk) && !states.ContainsKey(jobKey)) { GivePlan(made.plan); return; }
        ready = made.plan;
    }

    /// <summary>Tools: plans and builds the circuit's unit now, whole (if it may shed and its chunk is built); the unit or null. A
    /// sliced plan of the same circuit is dropped.</summary>
    public FrontRoomsShedUnit BuildNowForTools(FrontRoomsLampCircuits.Key key)
    {
        if (!Enabled) return null;
        if (units.TryGetValue(key, out var u) && Stands(u)) return u;
        if (job != null && jobKey.Equals(key)) { GivePlan(job.plan); job = null; }
        if (ready != null && ready.key.Equals(key)) { GivePlan(ready); ready = null; }
        failed.Remove(key);
        var ter = FrontRoomsTerritoryLamps.Current;
        if (ter == null) return null;
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        Physics.SyncTransforms();
        var plan = FrontRoomsShedPlacement.Make(map, ter.Circuits, key, toolScratch, TakePlan());
        LastPlanMs = Ms(t0);
        if (!plan.ok)
        {
            failed.Add(key);
            if (plan.outcome != FrontRoomsShedPlacement.Outcome.NeverSheds && logged++ < 24) Debug.Log("[FrontRoomsShedLook] shed unit: none for " + key + " (" + plan.note + ")");
            GivePlan(plan);
            return null;
        }
        BuildFrom(plan);
        return units.TryGetValue(key, out u) ? u : null;
    }

    /// <summary>Tools: how long the last plan took (ms: a tool's whole plan, or a sliced plan's slices together).</summary>
    public float LastPlanMs { get; private set; }

    // A made plan's unit, from the pool, if its chunk still stands (else its ChunkBuiltAt queues it again); the unit owns the plan
    // until it is released.
    void BuildFrom(FrontRoomsShedPlacement.Plan plan)
    {
        var key = plan.key;
        if (units.TryGetValue(key, out var old))
        {
            if (Stands(old)) { GivePlan(plan); return; }
            DropUnit(key, true);
        }
        ParkNow(key);
        var cabinetRoot = map.ChunkRoot(plan.chunk);
        if (cabinetRoot == null) { GivePlan(plan); return; }   // not built: its ChunkBuiltAt queues it again
        var plateRoot = plan.hasPlate ? map.ChunkRoot(MapGrid.ChunkOf(plan.plate.cell)) : null;
        if (plan.hasPlate && plateRoot == null) plateRoot = cabinetRoot;
        var ceilingY = map.CellCenter(plan.unit.cell).y + MapGrid.CeilingHeight(map.ZoneOf(plan.unit.cell).height);
        var unit = TakeUnit();
        var platePart = plan.hasPlate ? TakePlate() : null;
        unit.Configure(plan, cabinetRoot.transform, platePart, plateRoot != null ? plateRoot.transform : null, ceilingY);
        units[key] = unit;
        if (units.Count > UnitsPeak) UnitsPeak = units.Count;
        if (BuiltLogForTools && UnitsBuiltForTools.Count < UnitsBuiltForTools.Capacity) UnitsBuiltForTools.Add(unit);
    }

    void DropUnit(FrontRoomsLampCircuits.Key key, bool now)
    {
        if (!units.TryGetValue(key, out var u)) return;
        units.Remove(key);
        ReleaseUnit(key, u, now);
    }

    // ---------------------------------------------------------------- the heads
    // A unit stands in its chunk: its parts alive, and the chunk roots its holders stand in still the map's for their chunks (the map
    // takes a dropped or rebuilt chunk's root out of its table at once; Unity destroys the root at the frame's end; the unit, on its
    // own holders, stays).
    bool Stands(FrontRoomsShedUnit u) => u != null && u.Alive && ChunkStands(u);

    bool ChunkStands(FrontRoomsShedUnit u)
    {
        var cabinet = u.CabinetChunk;
        if ((object)cabinet == null || !ReferenceEquals(map.ChunkRoot(u.CabinetChunkCoord), cabinet)) return false;
        var plate = u.PlateChunk;
        return (object)plate == null || ReferenceEquals(plate, cabinet) || ReferenceEquals(map.ChunkRoot(u.PlateChunkCoord), plate);
    }

    // A part of the unit within the map's sight distance (the camera's far plane in the map) of the player, flat (no player: true).
    bool Near(FrontRoomsShedUnit u)
    {
        var player = map.Player;
        if (player == null) return true;
        var p = player.position;
        var reach = map.SightDistance + MapGrid.CellSize;
        return NearPart(u.Root, p, reach) || NearPart(u.PlateRoot, p, reach);
    }

    static bool NearPart(GameObject part, Vector3 p, float reach)
    {
        if (part == null) return false;
        var q = part.transform.position;
        var dx = q.x - p.x;
        var dz = q.z - p.z;
        return dx * dx + dz * dz < reach * reach;
    }

    // Units whose chunk went (dropped or rebuilt: the map raises nothing before) leave the table before anything is asked of them:
    // the key removed, the unit dark at once, parked now if it stands near (a rebuild in place), else a few a frame with the others
    // (a dropped chunk lies past the far plane); a shed circuit queued again (its chunk's rebuild builds it). A unit something else
    // destroyed is lost (counted). Units waiting to be parked whose chunk went and that stand near: parked now.
    void DropDead()
    {
        dropScratch.Clear();
        foreach (var kv in units)
            if (!Stands(kv.Value)) dropScratch.Add(kv.Key);
        for (var i = 0; i < dropScratch.Count; i++)
        {
            var k = dropScratch[i];
            units.TryGetValue(k, out var u);
            units.Remove(k);
            if (u != null && u.Alive)
            {
                UnitsChunkGone++;
                if (u.Level > 0f) u.Show(0f, true, block);
                var near = Near(u);
                if (near) UnitsChunkGoneNow++;
                ReleaseUnit(k, u, near);
            }
            else if (u != null)
            {
                ReleaseUnit(k, u, true);
                UnitsLost++;
            }
            if (states.ContainsKey(k)) Enqueue(k);
        }
        for (var i = parking.Count - 1; i >= 0; i--)
        {
            var w = parking[i];
            if (w == null || !w.Alive || ChunkStands(w) || !Near(w)) continue;
            parking.RemoveAt(i);
            parkingKeys.RemoveAt(i);
            Park(w);
            UnitsChunkGoneNow++;
        }
    }

    // This frame's lit beams from the plans and the schedule (arithmetic only): what Publish needs, before any unit is touched.
    void Collect(float now, bool reduced)
    {
        litCount = 0;
        var player = map.Player;
        var p = player != null ? player.position : Vector3.zero;
        var radius = map.Profile != null ? map.Profile.lightRadius : 16f;
        foreach (var kv in units)
        {
            var u = kv.Value;
            if (u == null || !u.Alive || !states.TryGetValue(kv.Key, out var st)) continue;
            var level = Level(now - st.shedAt, st.relit, now - st.relitAt, reduced, out _);
            if (level <= 0f) continue;
            var plan = u.plan;
            for (var b = 0; b < plan.beamCount && litCount < MaxBeams; b++)
            {
                var beam = plan.beams[b];
                var dx = beam.apex.x - p.x;
                var dz = beam.apex.z - p.z;
                var fade = player != null ? Mathf.Clamp01((radius - Mathf.Sqrt(dx * dx + dz * dz)) / FadeMetres) : 1f;
                if (fade <= 0f) continue;
                litBeam[litCount] = beam;
                litLevel[litCount] = level * fade;
                litCount++;
            }
        }
    }

    // Each unit at its level (lenses, pilot), its transfer-relay events, its beam cones; after Publish. Walks a copy of the table, so
    // an event handler that builds or drops a unit cannot break the walk. A unit with no beam (heads lit, nothing inscribed fits:
    // FrontRoomsShedPlacement's note) shows its lenses and no cone.
    void ShowUnits(float now, bool reduced)
    {
        showKeys.Clear();
        showUnits.Clear();
        foreach (var kv in units)
        {
            showKeys.Add(kv.Key);
            showUnits.Add(kv.Value);
        }
        var coneCount = 0;
        var beams = BeamsNow;
        for (var i = 0; i < showUnits.Count; i++)
        {
            var u = showUnits[i];
            if (u == null || !u.Alive) continue;
            var level = 0f;
            var pilot = true;
            if (states.TryGetValue(showKeys[i], out var st))
                level = Level(now - st.shedAt, st.relit, now - st.relitAt, reduced, out pilot);
            var was = u.Level > 0f;
            u.Show(level, pilot, block);
            if (level > 0f && !was) Raise(ref headsOnList, ref headsOnSeen, HeadsOn, u.plan.unit.root);
            else if (level <= 0f && was) Raise(ref headsOffList, ref headsOffSeen, HeadsOff, u.plan.unit.root);
            var plan = u.plan;
            if (plan == null || level <= 0f || !beams || plan.beamCount <= 0) continue;
            for (var h = 0; h < plan.heads && coneCount < MaxCones; h++)
            {
                var bi = plan.beamOf[h];
                if (bi < 0 || bi >= plan.beamCount) continue;
                BindCone(coneCount++, u.lensPoint[h], u.lensAim[h], plan.beams[bi], level);
            }
        }
        showKeys.Clear();
        showUnits.Clear();
        if (cones != null)
            for (var i = coneCount; i < cones.Length; i++)
                if (cones[i] != null && cones[i].enabled) cones[i].enabled = false;
    }

    // the events' handler lists, kept until the event's handlers change (a delegate is immutable: a new one is a new subscription)
    Delegate[] headsOnList, headsOffList;
    Action<Vector3> headsOnSeen, headsOffSeen;

    static void Raise(ref Delegate[] list, ref Action<Vector3> seen, Action<Vector3> handlers, Vector3 at)
    {
        if (handlers == null) return;
        if (!ReferenceEquals(handlers, seen))
        {
            seen = handlers;
            list = handlers.GetInvocationList();
        }
        for (var i = 0; i < list.Length; i++)
        {
            try { ((Action<Vector3>)list[i])(at); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    // The lights (desktop) or the analytic heads (handheld, WebGL) for this frame's lit beams.
    void Publish()
    {
        if (AnalyticNow)
        {
            if (lights != null) foreach (var l in lights) if (l != null && l.enabled) l.enabled = false;
            if (litCount == 0 && lastAnalytic == 0) return;
            for (var i = 0; i < litCount; i++)
            {
                var b = litBeam[i];
                var c = FrontRoomsShedPlacement.HeadColor.linear * (b.intensity * litLevel[i]);
                var co = b.CosOuter;
                analytic[3 * i] = new Vector4(b.apex.x, b.apex.y, b.apex.z, 1f / (b.range * b.range));
                analytic[3 * i + 1] = new Vector4(b.forward.x, b.forward.y, b.forward.z, co);
                analytic[3 * i + 2] = new Vector4(c.r, c.g, c.b, 1f / Mathf.Max(b.CosInner - co, 1e-4f));
            }
            if (litCount > 0) Shader.SetGlobalVectorArray(HeadsId, analytic);
            Shader.SetGlobalFloat(CountId, litCount);
            lastAnalytic = litCount;
            return;
        }
        if (lastAnalytic > 0)
        {
            Shader.SetGlobalFloat(CountId, 0f);
            lastAnalytic = 0;
        }
        if (litCount > 0 && lights == null) MakeLights();
        if (lights == null) return;
        for (var i = 0; i < lights.Length; i++)
        {
            var l = lights[i];
            if (l == null) continue;
            if (i >= litCount)
            {
                if (l.enabled) l.enabled = false;
                continue;
            }
            var b = litBeam[i];
            l.transform.SetPositionAndRotation(b.apex, Quaternion.LookRotation(b.forward, Vector3.up));
            l.spotAngle = b.SpotAngle;
            l.innerSpotAngle = b.InnerSpotAngle;
            l.range = b.range;
            l.intensity = b.intensity * litLevel[i];
            if (!l.enabled) l.enabled = true;
        }
    }

    static readonly string[] LightNames = MakeNames("shed head light ", MaxBeams), ConeNames = MakeNames("shed beam cone ", MaxCones);

    static string[] MakeNames(string stem, int n)
    {
        var a = new string[n];
        for (var i = 0; i < n; i++) a[i] = stem + i;
        return a;
    }

    void MakeLights()
    {
        lights = new Light[MaxBeams];
        if (cookie == null) cookie = Resources.Load<Texture2D>(CookiePath);
        for (var i = 0; i < lights.Length; i++)
        {
            var go = new GameObject(LightNames[i]);
            go.transform.SetParent(transform, false);
            var l = go.AddComponent<Light>();
            l.type = LightType.Spot;
            l.color = FrontRoomsShedPlacement.HeadColor;
            l.shadows = LightShadows.None;
            l.renderMode = LightRenderMode.ForcePixel;
            l.cookie = cookie;
            l.intensity = 0f;
            l.enabled = false;
            lights[i] = l;
        }
    }

    // A beam cone on a lit head: its lens, its aim, the head's half-angle, min(2.5, 0.6 x the way to the pool's centre) long.
    void BindCone(int i, Vector3 lens, Vector3 aim, FrontRoomsShedPlacement.Beam beam, float level)
    {
        if (cones == null && !MakeCones()) return;
        var c = cones[i];
        if (c == null) return;
        var fp = beam.footprint;
        var centre = new Vector3((fp.x + fp.y) * .5f, beam.floorY, (fp.z + fp.w) * .5f);
        var length = Mathf.Min(BeamLength, BeamShare * (centre - lens).magnitude);
        var wide = Mathf.Tan(beam.halfAngle * Mathf.Deg2Rad) * length;
        var t = c.transform;
        t.SetPositionAndRotation(lens + aim * .001f, Quaternion.LookRotation(aim, Vector3.up));
        t.localScale = new Vector3(wide, wide, length);
        coneBlock.Clear();
        coneBlock.SetFloat(DensityId, BeamDensity * level);
        c.SetPropertyBlock(coneBlock);
        if (!c.enabled) c.enabled = true;
    }

    bool MakeCones()
    {
        if (beamShader == null) beamShader = Resources.Load<Shader>(BeamShaderPath);
        if (beamShader == null) return false;
        if (beamMaterial == null) beamMaterial = MakeBeamMaterial(beamShader, nearFadeOn);
        cones = new MeshRenderer[MaxCones];
        var mesh = ConeMesh();
        for (var i = 0; i < cones.Length; i++)
        {
            var go = new GameObject(ConeNames[i]);
            go.transform.SetParent(transform, false);
            go.AddComponent<MeshFilter>().sharedMesh = mesh;
            var r = go.AddComponent<MeshRenderer>();
            r.sharedMaterial = beamMaterial;
            r.shadowCastingMode = ShadowCastingMode.Off;
            r.receiveShadows = false;
            r.lightProbeUsage = LightProbeUsage.Off;
            r.reflectionProbeUsage = ReflectionProbeUsage.Off;
            r.enabled = false;
            cones[i] = r;
        }
        return true;
    }

    /// <summary>
    /// The look's beam material on FrontRooms/RunB/BeamCone (the heads' colour, density 0 until a cone is bound, the look's length,
    /// depth fade and gain) with its near fade on (the keyword NearFadeKeyword and NearFade: the look's cones) or off (no keyword,
    /// _NearFade zero: the cone as the Run! rig draws it, the shader's code from before the fade).
    /// </summary>
    public static Material MakeBeamMaterial(Shader shader, bool nearFade)
    {
        var m = new Material(shader) { name = "shed beam cone", renderQueue = 3000, hideFlags = HideFlags.DontSave };
        m.SetColor("_Color", FrontRoomsShedPlacement.HeadColor);
        m.SetFloat("_Density", 0f);
        m.SetFloat("_DiffuseCoefficient", 1f);
        m.SetFloat("_Length", BeamLength);
        m.SetFloat("_SoftDepth", .35f);
        m.SetFloat("_Gain", BeamGain);
        SetNearFade(m, nearFade);
        return m;
    }

    /// <summary>A beam material's near fade on (the keyword and NearFade) or off (neither): the two always together.</summary>
    public static void SetNearFade(Material m, bool on)
    {
        if (m == null) return;
        if (on)
        {
            m.EnableKeyword(NearFadeKeyword);
            m.SetVector(NearFadeId, NearFade);
        }
        else
        {
            m.DisableKeyword(NearFadeKeyword);
            m.SetVector(NearFadeId, Vector4.zero);
        }
    }

    // A unit cone along +Z (0..1), its radius 0.07 + z (slope 1): the transform scales x, y by tan(a) x length and z by length.
    static Mesh ConeMesh()
    {
        if (coneMesh != null) return coneMesh;
        const int rings = 6, seg = 32;
        const float r0 = .07f;
        var verts = new Vector3[(rings + 1) * (seg + 1)];
        var normals = new Vector3[verts.Length];
        var uvs = new Vector2[verts.Length];
        var tris = new int[rings * seg * 6];
        var k = 0;
        for (var j = 0; j <= rings; j++)
        {
            var s = j / (float)rings;
            var r = r0 + s;
            for (var i = 0; i <= seg; i++)
            {
                var a = i / (float)seg * Mathf.PI * 2f;
                var d = new Vector3(Mathf.Cos(a), Mathf.Sin(a), 0f);
                verts[k] = d * r + Vector3.forward * s;
                normals[k] = (d - Vector3.forward).normalized;
                uvs[k] = new Vector2(i / (float)seg, s);
                k++;
            }
        }
        var t = 0;
        for (var j = 0; j < rings; j++)
        for (var i = 0; i < seg; i++)
        {
            var a = j * (seg + 1) + i;
            var b = a + seg + 1;
            tris[t++] = a; tris[t++] = b; tris[t++] = a + 1;
            tris[t++] = a + 1; tris[t++] = b; tris[t++] = b + 1;
        }
        coneMesh = new Mesh { name = "shed beam cone", hideFlags = HideFlags.DontSave };
        coneMesh.vertices = verts;
        coneMesh.normals = normals;
        coneMesh.uv = uvs;
        coneMesh.triangles = tris;
        coneMesh.RecalculateBounds();
        return coneMesh;
    }

    // A relit circuit whose heads are out loses its state; its unit goes with it if the ring left it.
    void Tidy(float now, bool reduced)
    {
        var after = (reduced ? ReducedOffDelay + ReducedFall : OffDelay + OffFall) + KeepAfter;
        dropScratch.Clear();
        foreach (var kv in states)
            if (kv.Value.relit && now - kv.Value.relitAt > after) dropScratch.Add(kv.Key);
        foreach (var k in dropScratch)
        {
            spareStates.Push(states[k]);
            states.Remove(k);
            if (units.TryGetValue(k, out var u) && !InRing(u.plan.chunk)) DropUnit(k, false);
        }
    }

    // ---------------------------------------------------------------- tools
    /// <summary>Tools: the circuit's unit (alive or not), or false.</summary>
    public bool TryGetUnit(FrontRoomsLampCircuits.Key key, out FrontRoomsShedUnit unit) => units.TryGetValue(key, out unit) && unit != null;

    /// <summary>Tools: the schedule's level and pilot for a circuit now (0 and true with no state).</summary>
    public float LevelForTools(FrontRoomsLampCircuits.Key key, out bool pilot)
    {
        pilot = true;
        var ter = FrontRoomsTerritoryLamps.Current;
        if (ter == null || !states.TryGetValue(key, out var st)) return 0f;
        return Level(ter.Clock - st.shedAt, st.relit, ter.Clock - st.relitAt, FrontRoomsSettings.ReduceFlashing, out pilot);
    }

    /// <summary>Tools: every unit built again as the tier now builds them (a harness's phone tier), the schedule kept: the units are
    /// released (a pool of another tier is emptied at the next build).</summary>
    public void RebuildUnitsForTools()
    {
        foreach (var kv in units) ReleaseUnit(kv.Key, kv.Value, true);
        units.Clear();
        ParkAll();
        queue.Clear();
        queued.Clear();
        failed.Clear();
        if (job != null) GivePlan(job.plan);
        job = null;
        GivePlan(ready);
        ready = null;
        ringKnown = false;
        ringPending.Clear();
        ringNext = 0;
        litCount = 0;
        if (lights != null) foreach (var l in lights) if (l != null) l.enabled = false;
        if (cones != null) foreach (var c in cones) if (c != null) c.enabled = false;
    }

    bool nearFadeOn = true;

    /// <summary>Tools (an A/B of the cones up close): the near-camera fade on (the look's: the keyword) or off (no keyword: the
    /// shader's code from before the fade, as run 2's cones and the Run! rig's).</summary>
    public void NearFadeForTools(bool on)
    {
        nearFadeOn = on;
        SetNearFade(beamMaterial, on);
    }

    /// <summary>Tools and tests: the look's beam material (null until its cones are made).</summary>
    public Material BeamMaterialForTools => beamMaterial;

    // the build's cost since ResetCostForTools (tools: the captures' plan cost)
    public float PlanStepMaxMs { get; private set; }
    public float PlanTotalMaxMs { get; private set; }
    public float PlanTotalSumMs { get; private set; }
    public int PlanSlicesMax { get; private set; }
    public int PlanSlicesSum { get; private set; }
    public int PlansDone { get; private set; }
    public int PlanSteps { get; private set; }
    public float BuildMaxMs { get; private set; }
    public int UnitsBuilt { get; private set; }
    public float SyncMaxMs { get; private set; }
    public float BeginMaxMs { get; private set; }
    /// <summary>The look's longest frame (its LateUpdate, whole) since ResetCostForTools, the warm-up's frames included.</summary>
    public float TickMaxMs { get; private set; }
    /// <summary>Tools: plans that found no wall to hang on (no log line any more), since ResetCostForTools.</summary>
    public int PlansNoMount { get; private set; }
    /// <summary>Tools (smooth step): the pools' growth (a plan, unit or plate made past the pool: an allocation and, for a unit or
    /// plate, an Instantiate), units lost with their chunk's drop, the most units standing at once; since ResetCostForTools.</summary>
    public int PlanPoolGrowth { get; private set; }
    public int UnitPoolGrowth { get; private set; }
    public int PlatePoolGrowth { get; private set; }
    public int UnitsLost { get; private set; }
    /// <summary>Tools (settle step): units that left the table because their chunk went (a drop, a rebuild), and of them (with the
    /// waiting ones whose chunk went) those parked at once for standing within the map's sight distance; since ResetCostForTools.</summary>
    public int UnitsChunkGone { get; private set; }
    public int UnitsChunkGoneNow { get; private set; }

    /// <summary>Tools (settle step): every unit that still stands (its parts active) while the map's table no longer holds the chunk
    /// root it stands in, in the table or waiting to be parked; returns how many.</summary>
    public int StandingWithoutChunkForTools(List<FrontRoomsShedUnit> into)
    {
        into.Clear();
        foreach (var kv in units)
        {
            var u = kv.Value;
            if (u != null && u.Alive && u.Root.activeInHierarchy && !ChunkStands(u)) into.Add(u);
        }
        foreach (var u in parking)
            if (u != null && u.Alive && u.Root.activeInHierarchy && !ChunkStands(u)) into.Add(u);
        return into.Count;
    }

    /// <summary>Tools (settle step): the unit stands in its chunk (the chunk roots it stands in still the map's).</summary>
    public bool StandsForTools(FrontRoomsShedUnit u) => Stands(u);
    /// <summary>Tools: frames that parked units the table had left (a few a frame), since ResetCostForTools; units waiting now.</summary>
    public int UnitsParked { get; private set; }
    public int UnitsWaitingToPark => parking.Count;
    public int UnitsPeak { get; private set; }
    /// <summary>Tools: the pools now (parked units, parked plates, plans).</summary>
    public int SpareUnits => spareUnits.Count;
    public int SparePlates => sparePlates.Count;
    public int SparePlans => sparePlans.Count;
    /// <summary>Tools: how many times the sliced plans' loops were made (1 unless a plan was left part way or threw).</summary>
    public int LoopsMadeForTools => scratch.LoopsMade;
    /// <summary>A plan is being made, or a made plan waits for its build frame.</summary>
    public bool BuildBusy => job != null || ready != null;

    public void ResetCostForTools()
    {
        PlanStepMaxMs = PlanTotalMaxMs = PlanTotalSumMs = BuildMaxMs = SyncMaxMs = BeginMaxMs = TickMaxMs = 0f;
        PlanSlicesMax = PlanSlicesSum = PlansDone = PlanSteps = UnitsBuilt = PlansNoMount = 0;
        PlanPoolGrowth = UnitPoolGrowth = PlatePoolGrowth = UnitsLost = UnitsParked = UnitsChunkGone = UnitsChunkGoneNow = 0;
        UnitsPeak = units.Count;
        if (PlanCostForTools != null) PlanCostForTools.Clear();
    }

    public int UnitCount => units.Count;
    public int StateCount => states.Count;
    public int QueueCount => queue.Count;
    /// <summary>Lit beams this frame (lights on the desktop, analytic heads on handhelds).</summary>
    public int LitBeams => litCount;
    /// <summary>Tools: the light of lit beam i this frame (desktop), or null.</summary>
    public Light LightForTools(int i) => lights != null && i >= 0 && i < lights.Length ? lights[i] : null;
    /// <summary>Tools: the units now (alive or not).</summary>
    public void UnitsForTools(List<FrontRoomsShedUnit> into)
    {
        into.Clear();
        foreach (var kv in units) into.Add(kv.Value);
    }
}
