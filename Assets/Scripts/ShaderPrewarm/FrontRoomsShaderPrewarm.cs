using System;
using System.Diagnostics;
using System.IO;
using System.Text;
using Unity.Jobs;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Shaders;
using Debug = UnityEngine.Debug;

/// <summary>
/// Shader prewarm at boot (line shader_prewarm; Red 2026-11-12: every build loads its shaders at the start, so a door
/// never hitches because a shader was not ready). A modern GPU API builds a pipeline (shader variant + vertex layout,
/// render targets, blend and depth state) the first time a draw needs it; done mid-frame, that is the hitch. This class
/// warms them at startup, after the headphones card when it is enabled:
///   1. Resources/ShaderPrewarm/[Platform]_[API].graphicsstate (a Unity 6 GraphicsStateCollection traced from real play,
///      e.g. OSX_Metal) is loaded and warmed with WarmUp on worker threads (asynchronous), so the title shows while the
///      pipelines are built.
///   2. After the warm-up, a variant that is still uploaded at draw time is logged as "first use at draw time" with its ms
///      (Shaders.VariantsUploadedToGpuLastFrame), so a gap in the collection shows in Player.log.
///   3. Tracing: a development build with no collection for its platform (or started with -shaderPrewarmTrace) traces
///      its own run and saves it under persistentDataPath/ShaderPrewarm on pause and quit; in the Editor,
///      FrontRoomsShaderPrecompile turns tracing on and merges each Play's whole trace into the collection.
/// Editor: the warm-up only runs when FrontRoomsShaderPrecompile says every variant of the collection is compiled, so a
/// Play never waits on the Editor's HLSL compiler. Owners may hold a start prompt on Done (true once the warm-up has
/// finished, or at once when there is nothing to warm).
/// Title-time loading (tech_art, Documentation/research/tech_art/40_title_loading.md, Red 2026-12-04 "all as recommended"):
///   - the game marks where the run is with MarkPhase (e.g. "play" once the title logo has gone); every later
///     "first use at draw time" line ends with that phase, so a proof can count the first uses after the logo;
///   - a warm pass (FrontRoomsWarmPass) calls BeginWatch / EndWatch and reads WatchedVariantCount and WatchedStateCount
///     each frame: it is done when they stop growing. This run's trace is used when one runs; otherwise a watch-only
///     trace runs for the pass (players do not trace by default).
/// </summary>
public static class FrontRoomsShaderPrewarm
{
    public const string ResourcesFolder = "ShaderPrewarm";
    public const string TraceArgument = "-shaderPrewarmTrace";
    const int MissLogLimit = 40;
    const float MissSummarySeconds = 60f;

    /// <summary>The collection this run looks for: [Platform]_[GraphicsDeviceType], e.g. OSX_Metal, IOS_Metal.</summary>
    public static string CollectionName { get; private set; } = "";
    public static bool HasCollection { get; private set; }
    /// <summary>True while the warm-up job runs.</summary>
    public static bool Warming { get; private set; }
    /// <summary>True once the warm-up has finished, or at once when there was nothing to warm.</summary>
    public static bool Done { get; private set; }
    public static bool Tracing { get; private set; }
    public static int StateCount { get; private set; }
    public static int VariantCount { get; private set; }
    public static double WarmMilliseconds { get; private set; }
    public static string Report { get; private set; } = "";
    /// <summary>Variants uploaded at draw time after the warm-up (each one a possible hitch), and their total ms.</summary>
    public static int MissCount { get; private set; }
    public static double MissMilliseconds { get; private set; }
    public static event Action Completed;
    /// <summary>Where the run is, as the game last marked it (MarkPhase): "boot" until then. Ends each draw-time miss line.</summary>
    public static string Phase { get; private set; } = "boot";

    /// <summary>Editor only (FrontRoomsShaderPrecompile): true when every variant of the collection is compiled. Null in players.</summary>
    public static Func<bool> EditorMayWarm;
    /// <summary>Editor only (FrontRoomsShaderPrecompile): trace this Play. Null in players.</summary>
    public static Func<bool> EditorWantsTrace;
    /// <summary>Editor only (FrontRoomsShaderPrecompile): the active scene's own Editor set (structures, level designer, ...),
    /// returned once its variants are compiled, warmed beside the shipped one. Null in players.</summary>
    public static Func<GraphicsStateCollection> EditorExtraCollection;
    /// <summary>Editor only (FrontRoomsShaderPrecompile): the active scene's variants still compiling in the background, and how
    /// many there were when Play began behind a loading curtain. Null in players.</summary>
    public static Func<int> EditorScenePending;
    public static Func<int> EditorSceneTotal;
    /// <summary>
    /// Editor only (title-first loading, Red 2026-12-05 03:29: play while the rest keeps loading): the camera whose draws compile
    /// asynchronously, so a variant a loading curtain's title view or a warm pass needs compiles behind the curtain instead of
    /// freezing Play. Null = none. Players ignore it.
    /// </summary>
    public static Camera EditorAsyncCamera;
    /// <summary>Editor only: hold the background compile of the scene's other variants while the curtain's own draws compile first.</summary>
    public static bool EditorHoldPump;
    /// <summary>Editor only (FrontRoomsShaderPrecompile): true while any shader variant compiles. Null in players.</summary>
    public static Func<bool> EditorAnythingCompiling;
    /// <summary>True while the Editor still compiles a variant (a curtain waits for a few frames of false); always false in players.</summary>
    public static bool AnythingCompiling { get { return EditorAnythingCompiling != null && EditorAnythingCompiling(); } }
    /// <summary>Pipeline states built per batch: the warm-up runs one batch at a time (WarmUpProgressively), the next once the last is done.</summary>
    public static int ProgressiveBatchStates = 32;

    /// <summary>
    /// True when the active scene's shaders can draw without a compile: always in players; in the Editor once the background
    /// compile of the scene's set is done. A loading curtain waits on it (title-time loading L3, Red 2026-12-05 03:29: the
    /// curtain also while the Editor compiles shaders). Readable every frame.
    /// </summary>
    public static bool SceneShadersReady { get { return EditorScenePending == null || EditorScenePending() <= 0; } }

    /// <summary>True while the Editor still compiles the scene's set (something to wait for); false when nothing is pending.</summary>
    public static bool SceneShadersTracking { get { return EditorScenePending != null && EditorScenePending() > 0; } }

    /// <summary>0..1 over the scene's set since Play began behind the curtain; 1 when nothing is pending.</summary>
    public static float SceneShadersProgress01
    {
        get
        {
            if (EditorScenePending == null) return 1f;
            var left = EditorScenePending();
            if (left <= 0) return 1f;
            var all = EditorSceneTotal != null ? EditorSceneTotal() : left;
            return all > 0 ? Mathf.Clamp01(1f - left / (float)all) : 0f;
        }
    }

    static bool deferredStart;
    static GraphicsStateCollection collection;
    static GraphicsStateCollection extra;
    static bool warmedMain;
    static GraphicsStateCollection trace;
    static GraphicsStateCollection watchTrace;
    static JobHandle handle;
    static bool mainPending, extraPending;
    static int lastCompleted = -1;
    static Stopwatch watch;
    static float nextMissSummary;
    static int missesSummarised;

    /// <summary>0..1 while warming, 1 when done.</summary>
    public static float Progress
    {
        get
        {
            if (Done) return 1f;
            if (!Warming || StateCount <= 0) return 0f;
            return Mathf.Clamp01(CompletedStates / (float)StateCount);
        }
    }

    static int CompletedStates
    {
        get { return (warmedMain && collection != null ? collection.completedWarmupCount : 0) + (extra != null ? extra.completedWarmupCount : 0); }
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Boot()
    {
        ResetState();
#if UNITY_WEBGL && !UNITY_EDITOR
        // WebGL is its own track (RULES 5): nothing runs there until that line adds a WebGL collection and turns it on.
        Report = "off on WebGL";
        Done = true;
        return;
#else
        var device = SystemInfo.graphicsDeviceType;
        if (device == GraphicsDeviceType.Null)
        {
            Report = "no graphics device";
            Done = true;
            return;
        }
        // The card is created AfterSceneLoad. LateUpdate sees whether the startup scene actually showed it.
        deferredStart = FrontRoomsHeadphonesCard.EnabledForLaunch;
        if (!deferredStart) StartWarmUp();
        FrontRoomsShaderPrewarmRunner.Ensure();
#endif
    }

    static void StartWarmUp()
    {
        CollectionName = NameFor(Application.platform, SystemInfo.graphicsDeviceType);
        collection = Resources.Load<GraphicsStateCollection>(ResourcesFolder + "/" + CollectionName);
        HasCollection = collection != null && collection.totalGraphicsStateCount > 0;
        // A whole trace of the run, warm-up or not (the Editor merges it; Append keeps each variant and state once).
        if (WantsTrace())
        {
            trace = new GraphicsStateCollection();
            Tracing = trace.BeginTrace();
        }
        warmedMain = HasCollection && (EditorMayWarm == null || EditorMayWarm());
        extra = EditorExtraCollection != null ? EditorExtraCollection() : null;
        if (extra != null && extra.totalGraphicsStateCount == 0) extra = null;
        if (warmedMain || extra != null)
        {
            watch = Stopwatch.StartNew();
            if (warmedMain)
            {
                StateCount += collection.totalGraphicsStateCount;
                VariantCount += collection.variantCount;
                mainPending = true;
            }
            if (extra != null)
            {
                StateCount += extra.totalGraphicsStateCount;
                VariantCount += extra.variantCount;
                extraPending = true;
            }
            handle = default(JobHandle);
            lastCompleted = -1;
            Warming = true;
            StepWarmUp();
        }
        else
        {
            Report = !HasCollection ? "no collection " + CollectionName + " in Resources/" + ResourcesFolder
                : "the Editor has not compiled every variant of " + CollectionName + " yet: no warm-up this Play";
            Done = true;
            Debug.Log("[FrontRooms] SHADERS - " + Report + (Tracing ? " - tracing this run" : ""));
        }
    }

    static void ResetState()
    {
        deferredStart = false;
        CollectionName = "";
        HasCollection = Warming = Done = Tracing = false;
        StateCount = VariantCount = MissCount = missesSummarised = 0;
        WarmMilliseconds = MissMilliseconds = 0.0;
        Report = "";
        collection = null;
        extra = null;
        warmedMain = false;
        trace = null;
        if (watchTrace != null && watchTrace.isTracing) watchTrace.EndTrace();
        watchTrace = null;
        Phase = "boot";
        handle = default(JobHandle);
        mainPending = extraPending = false;
        lastCompleted = -1;
        EditorAsyncCamera = null;
        EditorHoldPump = false;
        watch = null;
        nextMissSummary = 0f;
    }

    /// <summary>The collection name for a platform and graphics API: OSX_Metal (Mac player and Mac Editor), IOS_Metal (iPhone and iPad), ...</summary>
    public static string NameFor(RuntimePlatform platform, GraphicsDeviceType device)
    {
        string os;
        switch (platform)
        {
            case RuntimePlatform.OSXEditor:
            case RuntimePlatform.OSXPlayer: os = "OSX"; break;
            case RuntimePlatform.IPhonePlayer: os = "IOS"; break;
            case RuntimePlatform.WindowsEditor:
            case RuntimePlatform.WindowsPlayer: os = "Windows"; break;
            case RuntimePlatform.LinuxEditor:
            case RuntimePlatform.LinuxPlayer: os = "Linux"; break;
            case RuntimePlatform.Android: os = "Android"; break;
            case RuntimePlatform.WebGLPlayer: os = "WebGL"; break;
            default: os = platform.ToString(); break;
        }
        return os + "_" + device;
    }

    static bool WantsTrace()
    {
#if UNITY_EDITOR
        return EditorWantsTrace != null && EditorWantsTrace();
#else
        // Tracing is a development-build feature; a development build traces when asked, or when its platform has no collection yet.
        if (!Debug.isDebugBuild) return false;
        foreach (var a in Environment.GetCommandLineArgs())
            if (string.Equals(a, TraceArgument, StringComparison.OrdinalIgnoreCase)) return true;
        return !HasCollection;
#endif
    }

    /// <summary>Each frame (FrontRoomsShaderPrewarmRunner.LateUpdate): the warm-up's end, then the draw-time miss watch.</summary>
    internal static void Tick()
    {
        if (deferredStart)
        {
            if (FrontRoomsHeadphonesCard.BlocksStartupWork) return;
            deferredStart = false;
            StartWarmUp();
            return;
        }

        // Editor: the shipped set finished compiling during this Play (behind a loading curtain): warm it now.
        if (!Warming && !warmedMain && HasCollection && EditorMayWarm != null && EditorMayWarm()) BeginLateWarmUp();
        if (Warming)
        {
            if (!StepWarmUp()) return;
            Warming = false;
            Done = true;
            WarmMilliseconds = watch != null ? watch.Elapsed.TotalMilliseconds : 0.0;
            Report = (warmedMain ? CollectionName : "") + (warmedMain && extra != null ? " + " : "") + (extra != null ? "this scene's Editor set" : "")
                + ": " + CompletedStates + "/" + StateCount + " pipeline states (" + VariantCount + " variants) built in "
                + WarmMilliseconds.ToString("0") + " ms, before first use";
            Debug.Log("[FrontRooms] SHADERS - prewarm " + Report + (Tracing ? " - tracing this run" : ""));
            var done = Completed;
            if (done != null) done();
        }
        WatchMisses();
    }

    /// <summary>
    /// One batch of pipeline states at a time (WarmUpProgressively), the next once the last is complete; true when every set is done.
    /// A burst of every state at once dropped Metal's compiler service in a clone (2026-12-04: 63 XPC_ERROR_CONNECTION_INTERRUPTED
    /// while 738 states warmed). A batch that adds nothing ends that set rather than spin.
    /// </summary>
    static bool StepWarmUp()
    {
        if (!handle.IsCompleted) return false;
        handle.Complete();
        if (mainPending)
        {
            if (Batch(collection)) return false;
            mainPending = false;
            lastCompleted = -1;
        }
        if (extraPending)
        {
            if (Batch(extra)) return false;
            extraPending = false;
            lastCompleted = -1;
        }
        return true;
    }

    static bool Batch(GraphicsStateCollection c)
    {
        if (c == null) return false;
        var done = c.completedWarmupCount;
        if (done >= c.totalGraphicsStateCount || done == lastCompleted) return false;
        lastCompleted = done;
        handle = c.WarmUpProgressively(Math.Max(1, ProgressiveBatchStates), default(JobHandle));
        return true;
    }

    static void BeginLateWarmUp()
    {
        warmedMain = true;
        watch = Stopwatch.StartNew();
        StateCount += collection.totalGraphicsStateCount;
        VariantCount += collection.variantCount;
        mainPending = true;
        lastCompleted = -1;
        handle = default(JobHandle);
        Warming = true;
        Done = false;
        Debug.Log("[FrontRooms] SHADERS - the Editor finished compiling " + CollectionName + " during this Play: warming it now");
    }

    static void WatchMisses()
    {
        if (!Done) return;
        var n = VariantsUploadedToGpuLastFrame.count;
        for (uint i = 0; i < n; i++)
        {
            VariantsUploadedToGpuLastFrame.UploadData d;
            if (!VariantsUploadedToGpuLastFrame.TryGetUploadData(i, out d)) continue;
            MissCount++;
            MissMilliseconds += d.uploadTimeInMilliseconds;
            if (MissCount <= MissLogLimit)
                Debug.Log("[FrontRooms] SHADERS - first use at draw time, " + d.uploadTimeInMilliseconds.ToString("0.0") + " ms: "
                    + Describe(d.shader, d.passIdentifier, d.keywords) + " (" + Phase + ")"
                    + (MissCount == MissLogLimit ? " (further ones summed once a minute)" : ""));
        }
        if (MissCount > MissLogLimit && MissCount != missesSummarised && Time.realtimeSinceStartup >= nextMissSummary)
        {
            missesSummarised = MissCount;
            nextMissSummary = Time.realtimeSinceStartup + MissSummarySeconds;
            Debug.Log("[FrontRooms] SHADERS - " + MissCount + " variants first used at draw time so far, " + MissMilliseconds.ToString("0") + " ms in all (" + Phase + ")");
        }
    }

    /// <summary>
    /// The game marks where the run is (e.g. "play" when the title logo has gone). Later draw-time first uses are logged
    /// with it, so the proof of the title-time loading plan can count the ones after the logo. Logs the change once.
    /// </summary>
    public static void MarkPhase(string phase)
    {
        if (string.IsNullOrEmpty(phase) || phase == Phase) return;
        Phase = phase;
        Debug.Log("[FrontRooms] SHADERS - phase " + phase + " (" + MissCount + " draw-time first uses before it)");
    }

    /// <summary>
    /// A warm pass watches whether it still meets new variants and pipeline states. Uses this run's trace when one runs,
    /// otherwise starts a watch-only trace until EndWatch. True when WatchedVariantCount / WatchedStateCount are available.
    /// </summary>
    public static bool BeginWatch()
    {
#if UNITY_WEBGL && !UNITY_EDITOR
        return false;
#else
        if (Tracing && trace != null) return true;
        if (watchTrace != null) return watchTrace.isTracing;
        watchTrace = new GraphicsStateCollection();
        if (watchTrace.BeginTrace()) return true;
        watchTrace = null;
        return false;
#endif
    }

    /// <summary>Ends the watch-only trace of BeginWatch (this run's own trace, when it runs, keeps running).</summary>
    public static void EndWatch()
    {
        if (watchTrace == null) return;
        if (watchTrace.isTracing) watchTrace.EndTrace();
        watchTrace = null;
    }

    static GraphicsStateCollection Watched
    {
        get { return Tracing && trace != null ? trace : watchTrace; }
    }

    /// <summary>The watched trace itself (this run's trace or the watch-only one), read-only for tools such as the warm twin's
    /// pipeline pre-check (visual line, 12-05 15:32); null when none runs. Callers must not end, clear or save it.</summary>
    public static GraphicsStateCollection WatchedCollection { get { return Watched; } }

    /// <summary>Variants met so far by the watched trace (this run's trace or the watch-only one); -1 when none runs.</summary>
    public static int WatchedVariantCount
    {
        get { var t = Watched; return t != null ? t.variantCount : -1; }
    }

    /// <summary>Pipeline states met so far by the watched trace; -1 when none runs.</summary>
    public static int WatchedStateCount
    {
        get { var t = Watched; return t != null ? t.totalGraphicsStateCount : -1; }
    }

    /// <summary>"FrontRooms/Surface pass 0/0 [FOG_EXP2 _FR_TILE ...]" for logs.</summary>
    public static string Describe(Shader shader, PassIdentifier pass, LocalKeyword[] keywords)
    {
        var sb = new StringBuilder();
        sb.Append(shader != null ? shader.name : "(no shader)").Append(" pass ").Append(pass.SubshaderIndex).Append('/').Append(pass.PassIndex).Append(" [");
        if (keywords != null)
            for (var i = 0; i < keywords.Length; i++)
            {
                if (i > 0) sb.Append(' ');
                sb.Append(keywords[i].name);
            }
        return sb.Append(']').ToString();
    }

    /// <summary>
    /// Ends this run's trace and hands it over (null when nothing was traced). Used by the Editor at the end of Play and
    /// by OnQuit in development players.
    /// </summary>
    public static GraphicsStateCollection TakeTrace()
    {
        if (!Tracing || trace == null) return null;
        Tracing = false;
        if (trace.isTracing) trace.EndTrace();
        var t = trace;
        trace = null;
        return t;
    }

    /// <summary>Tools: drop what was traced so far and trace afresh (a sweep's discovery pass draws placeholders).</summary>
    public static void RestartTrace()
    {
        if (trace == null) return;
        if (trace.isTracing) trace.EndTrace();
        trace = new GraphicsStateCollection();
        Tracing = trace.BeginTrace();
    }

    /// <summary>Development players: keep what was traced so far (an iPhone may be killed while paused).</summary>
    internal static void OnPause()
    {
#if !UNITY_EDITOR
        if (!Tracing) return;
        SaveTrace(trace, false);
#endif
    }

    /// <summary>Development players: the run's trace to persistentDataPath/ShaderPrewarm (merged with earlier runs).</summary>
    internal static void OnQuit()
    {
#if !UNITY_EDITOR
        if (!Tracing) return;
        SaveTrace(TakeTrace(), true);
#endif
    }

    static void SaveTrace(GraphicsStateCollection t, bool final)
    {
        if (t == null || t.variantCount == 0) return;
        try
        {
            var dir = Path.Combine(Application.persistentDataPath, ResourcesFolder);
            Directory.CreateDirectory(dir);
            var path = Path.Combine(dir, CollectionName + (HasCollection ? "_misses" : "_trace") + ".graphicsstate");
            var merged = new GraphicsStateCollection();
            if (File.Exists(path) && merged.LoadFromFile(path)) merged.Append(t);
            else merged = t;
            merged.SaveToFile(path);
            if (final) merged.SendToEditor(CollectionName + (HasCollection ? "_misses" : "_trace"));
            Debug.Log("[FrontRooms] SHADERS - trace saved " + path + " (" + merged.variantCount + " variants, " + merged.totalGraphicsStateCount + " states)");
        }
        catch (Exception e)
        {
            Debug.LogWarning("[FrontRooms] SHADERS - trace not saved: " + e.Message);
        }
    }
}

/// <summary>
/// Marker for a scene's loading curtain (title-time loading L3): a MonoBehaviour in the active scene that implements it holds
/// the game behind a curtain until FrontRoomsShaderPrewarm.SceneShadersReady, so the Editor's Play gate lets Play in at once
/// and keeps compiling the scene's set in the background during Play, instead of waiting in Edit mode.
/// </summary>
public interface IFrontRoomsShaderCurtain
{
}
