using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.RenderGraphModule;
using UnityEngine.Rendering.Universal;
using UnityEngine.SceneManagement;

/// <summary>
/// The Editor half of the shader prewarm (line shader_prewarm; Red 2026-11-12: pressing Play must not compile shaders
/// from scratch each time). Play mode compiles shader variants synchronously (FrontRoomsPlayModeShaderCompile, so no
/// frame is drawn cyan), and FrontRooms/Surface is a 211 KB uber-shader: every variant not yet in Library/ShaderCache
/// froze the Editor in turn (a cold title alone took 89 s in a clone on 2026-11-12). This class compiles the variants
/// BEFORE Play instead:
///   1. Sets (GraphicsStateCollections traced from play):
///        shipped     Assets/Resources/ShaderPrewarm/[Platform]_[API].graphicsstate - what the build scenes draw (the
///                    game); players warm it at boot;
///        scene sets  Assets/Editor/ShaderPrewarm/Scenes/[scene]/[Platform]_[API].graphicsstate - what each other scene
///                    draws (structures, level designer, ...): Editor only, never in a build;
///        Library     Library/FrontRoomsShaderPrewarm/ - everything this machine traced (not in git).
///   2. In edit mode, whenever a set or a shader changes, the active scene changes, and after each domain reload, every
///      variant that is not compiled is requested with ShaderUtil.CompilePass(async): all of Unity's compiler processes
///      in parallel, in the background, with a status-bar progress item. The active scene's own set goes first (the
///      shipped set for the game scene, its scene set for any other scene); the rest follows.
///   3. Play waits only for the active scene's set: pressing Play while those are still compiling cancels that Play,
///      shows the count on the Game view and enters Play by itself when the last one is in (press Play again to start at
///      once). The game's own warm-up (FrontRoomsShaderPrewarm) then builds the pipelines behind the title.
///   4. Each Play is traced; what is new goes into Library and, in the main project's interactive Editor, into the set
///      of the scene that was played (the shipped set only from build scenes), so each set grows by itself.
/// Batch mode (fr test, builds) is unchanged unless -shaderPrecompile / -shaderPrewarmTrace (or a batch tool) asks.
/// Menu: FrontRooms/Shaders. ASCII only, no tuples (clone editor script rules).
/// </summary>
[InitializeOnLoad]
public static class FrontRoomsShaderPrecompile
{
    public const string ProjectFolder = "Assets/Resources/ShaderPrewarm";
    public const string SceneSetsFolder = "Assets/Editor/ShaderPrewarm/Scenes";
    public const string PrecompileArgument = "-shaderPrecompile";
    const string WaitPref = "FrontRooms.ShaderPrewarm.WaitBeforePlay";
    const string TracePref = "FrontRooms.ShaderPrewarm.TracePlay";
    const string AutoSavePref = "FrontRooms.ShaderPrewarm.SaveIntoProject";
    const string ShippedReadyKey = "FrontRooms.ShaderPrewarm.ShippedReady";
    const string SceneReadyKey = "FrontRooms.ShaderPrewarm.SceneReady";
    const string ReadySceneKey = "FrontRooms.ShaderPrewarm.ReadyScene";
    const string WaitingKey = "FrontRooms.ShaderPrewarm.WaitingToPlay";
    const string WaitSinceKey = "FrontRooms.ShaderPrewarm.WaitingSince";
    /// <summary>This Play began behind a loading curtain (IFrontRoomsShaderCurtain): the pump keeps compiling during Play.</summary>
    const string PumpInPlayKey = "FrontRooms.ShaderPrewarm.PumpInPlay";
    /// <summary>Batch tools (FrontRoomsShaderPrewarmTrace) turn the background compile and the trace on for one Editor session.</summary>
    public const string BatchPrecompileKey = "FrontRooms.ShaderPrewarm.BatchPrecompile";
    public const string BatchTraceKey = "FrontRooms.ShaderPrewarm.BatchTrace";
    /// <summary>Where a batch run (or a clone) leaves the trace of the scene it played, for a package: Library/FrontRoomsShaderPrewarm/Routed/[Shipped or scene]/.</summary>
    public const string RoutedFolderName = "Routed";
    /// <summary>
    /// Requests in flight at once: about one per compiler process, so the queue never runs far ahead of the compilers. A
    /// variant Play then needs on first use (synchronously) waits behind at most one running compile per process.
    /// </summary>
    static int MaxInFlight { get { return Math.Max(4, SystemInfo.processorCount - 2); } }
    const double PollSeconds = .25;
    const double ItemTimeoutSeconds = 600.0;
    const double MaxPlayWaitSeconds = 900.0;
    const int FromShipped = 1, FromScene = 2, FromOther = 4;

    sealed class Item
    {
        public Material material;
        public int pass;
        public string label;
        public int sources;
        public double requestedAt;
    }

    static readonly List<Item> pending = new List<Item>();
    static readonly List<Item> inFlight = new List<Item>();
    static readonly Dictionary<string, Material> materials = new Dictionary<string, Material>();
    static int total, cachedAtScan, compiledNow, failed, skipped;
    static int primaryBit = FromShipped;
    static string scannedScene = "";
    static double scanAt = -1.0, startedAt, nextPoll;
    static int progressId = -1;
    static bool pipelineChecked;
    static readonly List<string> importAfterPlay = new List<string>();
    static string lastReport = "";
    static bool playScanned;
    static int playStartPending = -1;

    static FrontRoomsShaderPrecompile()
    {
        FrontRoomsShaderPrewarm.EditorMayWarm = () => SessionState.GetBool(ShippedReadyKey, false);
        FrontRoomsShaderPrewarm.EditorExtraCollection = SceneSetForWarmUp;
        FrontRoomsShaderPrewarm.EditorWantsTrace = () => TraceEnabled;
        FrontRoomsShaderPrewarm.EditorScenePending = ScenePendingForGame;
        FrontRoomsShaderPrewarm.EditorSceneTotal = () => Math.Max(playStartPending, RemainingForScene);
        FrontRoomsShaderPrewarm.EditorAnythingCompiling = () => ShaderUtil.anythingCompiling;
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        EditorApplication.playModeStateChanged -= OnPlayModeChanged;
        EditorApplication.playModeStateChanged += OnPlayModeChanged;
        EditorApplication.update -= Update;
        EditorApplication.update += Update;
        EditorSceneManager.activeSceneChangedInEditMode -= OnActiveSceneChanged;
        EditorSceneManager.activeSceneChangedInEditMode += OnActiveSceneChanged;
        if (!EditorApplication.isPlayingOrWillChangePlaymode) MarkDirty(1.0);
    }

    // ---- settings ---------------------------------------------------------------------------------------------------

    static bool HasArgument(string flag)
    {
        foreach (var a in Environment.GetCommandLineArgs())
            if (string.Equals(a, flag, StringComparison.OrdinalIgnoreCase)) return true;
        return false;
    }

    /// <summary>Background compiles run in the interactive Editor; in batch mode only with -shaderPrecompile or a batch tool.</summary>
    public static bool BackgroundEnabled
    {
        get { return !Application.isBatchMode || HasArgument(PrecompileArgument) || SessionState.GetBool(BatchPrecompileKey, false); }
    }
    public static bool WaitEnabled { get { return !Application.isBatchMode && EditorPrefs.GetBool(WaitPref, true); } }
    public static bool TraceEnabled
    {
        get
        {
            if (!Application.isBatchMode) return EditorPrefs.GetBool(TracePref, true);
            return HasArgument(FrontRoomsShaderPrewarm.TraceArgument) || SessionState.GetBool(BatchTraceKey, false);
        }
    }
    /// <summary>Traces go into Assets only from the main project's interactive Editor (never from a clone: fr sync would refuse it).</summary>
    public static bool SavesIntoProject
    {
        get { return !Application.isBatchMode && EditorPrefs.GetBool(AutoSavePref, true) && PlayerSettings.productName.IndexOf(" clone ", StringComparison.Ordinal) < 0; }
    }

    public static int Remaining { get { return pending.Count + inFlight.Count; } }
    /// <summary>Variants the active scene's set still waits for (what Play waits on).</summary>
    public static int RemainingForScene { get { return CountWith(primaryBit); } }

    static string ProjectRoot { get { return Directory.GetParent(Application.dataPath).FullName; } }
    static string LibraryFolder { get { return Path.Combine(ProjectRoot, "Library", "FrontRoomsShaderPrewarm"); } }

    /// <summary>The Editor's own collection name (the Mac Editor on Metal: OSX_Metal, the same as the Mac player).</summary>
    public static string EditorCollectionName
    {
        get { return FrontRoomsShaderPrewarm.NameFor(Application.platform, SystemInfo.graphicsDeviceType); }
    }

    public static void MarkDirty(double delaySeconds)
    {
        var at = EditorApplication.timeSinceStartup + delaySeconds;
        if (scanAt < 0.0 || at < scanAt) scanAt = at;
    }

    static void OnActiveSceneChanged(Scene from, Scene to) { MarkDirty(.5); }

    // ---- scenes -----------------------------------------------------------------------------------------------------

    static string ActiveScenePath { get { return SceneManager.GetActiveScene().path ?? ""; } }

    /// <summary>A scene that ships: enabled in the build settings (today only the game, FrontRooms3D).</summary>
    public static bool IsBuildScene(string scenePath)
    {
        if (string.IsNullOrEmpty(scenePath)) return false;
        foreach (var s in EditorBuildSettings.scenes)
            if (s.enabled && string.Equals(s.path, scenePath, StringComparison.Ordinal)) return true;
        return false;
    }

    static string SceneKey(string scenePath)
    {
        var n = Path.GetFileNameWithoutExtension(scenePath ?? "");
        return string.IsNullOrEmpty(n) ? "Untitled" : n;
    }

    /// <summary>Assets path of a non-build scene's own set.</summary>
    public static string SceneSetAssetPath(string scenePath)
    {
        return SceneSetsFolder + "/" + SceneKey(scenePath) + "/" + EditorCollectionName + ".graphicsstate";
    }

    static string ShippedAssetPath { get { return ProjectFolder + "/" + EditorCollectionName + ".graphicsstate"; } }

    /// <summary>For the game's warm-up in Play: the active scene's own set, once every one of its variants is compiled.</summary>
    static GraphicsStateCollection SceneSetForWarmUp()
    {
        var scene = ActiveScenePath;
        if (IsBuildScene(scene) || !SessionState.GetBool(SceneReadyKey, false)) return null;
        if (!string.Equals(SessionState.GetString(ReadySceneKey, ""), scene, StringComparison.Ordinal)) return null;
        return AssetDatabase.LoadAssetAtPath<GraphicsStateCollection>(SceneSetAssetPath(scene));
    }

    // ---- the variant sets -------------------------------------------------------------------------------------------

    static GraphicsStateCollection LoadFile(string path)
    {
        if (!File.Exists(path)) return null;
        var c = new GraphicsStateCollection();
        return c.LoadFromFile(path) ? c : null;
    }

    /// <summary>Every set for the Editor's platform and API, each with its source bit for the active scene.</summary>
    static List<KeyValuePair<GraphicsStateCollection, int>> LoadSources(string activeScene)
    {
        var list = new List<KeyValuePair<GraphicsStateCollection, int>>();
        var name = EditorCollectionName;
        var shipped = LoadFile(Path.Combine(ProjectRoot, ShippedAssetPath));
        if (shipped != null) list.Add(new KeyValuePair<GraphicsStateCollection, int>(shipped, FromShipped));
        var ownSet = IsBuildScene(activeScene) ? "" : Path.Combine(ProjectRoot, SceneSetAssetPath(activeScene));
        var root = Path.Combine(ProjectRoot, SceneSetsFolder);
        if (Directory.Exists(root))
            foreach (var dir in Directory.GetDirectories(root))
            {
                var path = Path.Combine(dir, name + ".graphicsstate");
                var c = LoadFile(path);
                if (c == null) continue;
                var own = ownSet.Length > 0 && string.Equals(Path.GetFullPath(path), Path.GetFullPath(ownSet), StringComparison.Ordinal);
                list.Add(new KeyValuePair<GraphicsStateCollection, int>(c, own ? FromScene : FromOther));
            }
        var library = LoadFile(Path.Combine(LibraryFolder, name + ".graphicsstate"));
        if (library != null) list.Add(new KeyValuePair<GraphicsStateCollection, int>(library, FromOther));
        return list;
    }

    /// <summary>All sets in one collection (Status, tools).</summary>
    public static GraphicsStateCollection LoadSet()
    {
        var set = new GraphicsStateCollection();
        foreach (var kv in LoadSources(ActiveScenePath)) set.Append(kv.Key);
        return set;
    }

    static GlobalKeyword[] IsolateGlobals()
    {
        // A pass compiles for the material's keywords plus every enabled global keyword: switch the globals off around
        // the calls (nothing renders in between) so the variant is exactly the traced one.
        var g = Shader.enabledGlobalKeywords;
        foreach (var k in g) Shader.DisableKeyword(k);
        return g;
    }

    static void RestoreGlobals(GlobalKeyword[] g)
    {
        foreach (var k in g) Shader.EnableKeyword(k);
    }

    /// <summary>
    /// URP's subshaders count only while URP is the current pipeline; a batch Editor has none until something renders,
    /// so a pass index would point at the fallback's lone pass. One render of a camera that sees nothing starts it.
    /// </summary>
    static void EnsurePipeline()
    {
        if (pipelineChecked) return;
        pipelineChecked = true;
        if (RenderPipelineManager.currentPipeline != null || GraphicsSettings.currentRenderPipeline == null) return;
        var go = new GameObject("FrontRooms shader precompile camera");
        go.hideFlags = HideFlags.HideAndDontSave;
        var rt = new RenderTexture(16, 16, 24);
        try
        {
            var cam = go.AddComponent<Camera>();
            cam.enabled = false;
            cam.cullingMask = 0;
            cam.clearFlags = CameraClearFlags.SolidColor;
            cam.targetTexture = rt;
            cam.Render();
            cam.targetTexture = null;
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(go);
            rt.Release();
            UnityEngine.Object.DestroyImmediate(rt);
        }
    }

    static string VariantKey(Shader shader, PassIdentifier pass, LocalKeyword[] keywords)
    {
        var names = new List<string>();
        if (keywords != null) foreach (var k in keywords) if (k.isValid) names.Add(k.name);
        names.Sort(StringComparer.Ordinal);
        var sb = new StringBuilder();
        sb.Append(shader.name).Append('|').Append(pass.SubshaderIndex).Append('/').Append(pass.PassIndex).Append('|');
        foreach (var n in names) sb.Append(n).Append(' ');
        return sb.ToString();
    }

    static Material MaterialFor(Shader shader, LocalKeyword[] keywords)
    {
        var names = new List<string>();
        if (keywords != null) foreach (var k in keywords) if (k.isValid) names.Add(k.name);
        names.Sort(StringComparer.Ordinal);
        var key = shader.name + "|" + string.Join(" ", names.ToArray());
        Material m;
        if (materials.TryGetValue(key, out m) && m != null) return m;
        m = new Material(shader);
        m.hideFlags = HideFlags.HideAndDontSave;
        m.name = "FrontRooms precompile";
        if (keywords != null) foreach (var k in keywords) if (k.isValid) m.SetKeyword(k, true);
        materials[key] = m;
        return m;
    }

    static void ClearWork()
    {
        pending.Clear();
        inFlight.Clear();
        foreach (var m in materials.Values) if (m != null) UnityEngine.Object.DestroyImmediate(m);
        materials.Clear();
        total = cachedAtScan = compiledNow = failed = skipped = 0;
    }

    static int CountWith(int bit)
    {
        var n = 0;
        foreach (var it in pending) if ((it.sources & bit) != 0) n++;
        foreach (var it in inFlight) if ((it.sources & bit) != 0) n++;
        return n;
    }

    /// <summary>
    /// The game's curtain reads how many of the active scene's variants are still compiling. In Play only a Play that began
    /// behind a curtain (PumpInPlayKey) has work: entering Play reloaded the domain, so the list is scanned again once.
    /// </summary>
    static int ScenePendingForGame()
    {
        if (!EditorApplication.isPlaying) return RemainingForScene;
        if (!SessionState.GetBool(PumpInPlayKey, false)) return 0;
        EnsurePlayScan();
        return RemainingForScene;
    }

    static void EnsurePlayScan()
    {
        if (playScanned) return;
        playScanned = true;
        Rescan();
        playStartPending = RemainingForScene;
    }

    // ---- title-first loading: async draws for one camera (FrontRoomsShaderPrewarm.EditorAsyncCamera) ----------------------

    /// <summary>Play compiles synchronously (FrontRoomsPlayModeShaderCompile); the curtain's own camera compiles asynchronously, so a
    /// missing variant is queued behind the curtain (placeholders are hidden by it) instead of freezing the frame.
    /// Both commands go into that camera's own submit, as two render-graph passes round everything it draws (BeforeRendering and
    /// AfterRendering + 1, shadows and post included). Until 12-05 the Restore was issued from endCameraRendering, but URP 17.6
    /// submits a camera before endCameraRendering (UniversalRenderPipeline.cs:1071 vs :541), so it never shared the Set's submit:
    /// Unity logged "Calling SetAsyncCompilation without matching RestoreAsyncCompilation" and a draw could still compile
    /// synchronously (the visual line's twin_rev analysis, tech_art runs/fill_A f1547).</summary>
    static readonly AsyncCompilePass asyncOn = new AsyncCompilePass(true), asyncOff = new AsyncCompilePass(false);

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (!EditorApplication.isPlaying || camera == null || camera != FrontRoomsShaderPrewarm.EditorAsyncCamera) return;
        var data = camera.GetUniversalAdditionalCameraData();
        var renderer = data != null ? data.scriptableRenderer : null;
        if (renderer == null) return;
        renderer.EnqueuePass(asyncOn);
        renderer.EnqueuePass(asyncOff);
    }

    sealed class AsyncCompilePass : ScriptableRenderPass
    {
        sealed class PassData { public bool on; }

        readonly bool on;

        public AsyncCompilePass(bool on)
        {
            this.on = on;
            renderPassEvent = on ? RenderPassEvent.BeforeRendering : RenderPassEvent.AfterRendering + 1;
            profilingSampler = new ProfilingSampler(on ? "FrontRooms async compile on" : "FrontRooms async compile restore");
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            using (var builder = renderGraph.AddUnsafePass<PassData>(profilingSampler.name, out var data, profilingSampler))
            {
                data.on = on;
                builder.AllowPassCulling(false);
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc(static (PassData d, UnsafeGraphContext c) =>
                {
                    var cmd = CommandBufferHelpers.GetNativeCommandBuffer(c.cmd);
                    if (d.on) ShaderUtil.SetAsyncCompilation(cmd, true);
                    else ShaderUtil.RestoreAsyncCompilation(cmd);
                });
            }
        }
    }

    static bool ActiveSceneHoldsPlayBehindCurtain()
    {
        foreach (var b in UnityEngine.Object.FindObjectsByType<MonoBehaviour>(FindObjectsSortMode.None))
            if (b is IFrontRoomsShaderCurtain) return true;
        return false;
    }

    /// <summary>What the game's warm-up may use in the next Play (persisted: entering Play reloads the domain).</summary>
    static void PublishReadiness()
    {
        SessionState.SetBool(ShippedReadyKey, CountWith(FromShipped) == 0);
        SessionState.SetBool(SceneReadyKey, CountWith(FromScene) == 0);
        SessionState.SetString(ReadySceneKey, scannedScene);
    }

    /// <summary>Rebuilds the work list: every variant of every set that the Editor has not compiled yet, the active scene's first.</summary>
    public static void Rescan()
    {
        scanAt = -1.0;
        ClearWork();
        EnsurePipeline();
        scannedScene = ActiveScenePath;
        primaryBit = IsBuildScene(scannedScene) ? FromShipped : FromScene;
        var items = new Dictionary<string, Item>();
        var order = new List<Item>();
        var variants = new List<GraphicsStateCollection.ShaderVariant>();
        foreach (var kv in LoadSources(scannedScene))
        {
            variants.Clear();
            kv.Key.GetVariants(variants);
            foreach (var v in variants)
            {
                if (v.shader == null || v.passId.SubshaderIndex != 0) { skipped++; continue; }
                var key = VariantKey(v.shader, v.passId, v.keywords);
                Item it;
                if (items.TryGetValue(key, out it)) { it.sources |= kv.Value; continue; }
                if (ShaderUtil.ShaderHasError(v.shader)) { skipped++; continue; }
                it = new Item { pass = (int)v.passId.PassIndex, sources = kv.Value, label = FrontRoomsShaderPrewarm.Describe(v.shader, v.passId, v.keywords) };
                it.material = MaterialFor(v.shader, v.keywords);
                if (it.pass < 0 || it.pass >= it.material.passCount) { skipped++; continue; }
                items[key] = it;
                order.Add(it);
            }
        }
        var g = IsolateGlobals();
        try
        {
            foreach (var it in order)
            {
                total++;
                if (ShaderUtil.IsPassCompiled(it.material, it.pass)) { cachedAtScan++; continue; }
                pending.Add(it);
            }
        }
        finally { RestoreGlobals(g); }
        // Requests are taken from the end of the list: the active scene's own set sits last, so it goes first.
        pending.Sort(delegate (Item a, Item b)
        {
            var pa = (a.sources & primaryBit) != 0 ? 1 : 0;
            var pb = (b.sources & primaryBit) != 0 ? 1 : 0;
            return pa.CompareTo(pb);
        });
        PublishReadiness();
        startedAt = EditorApplication.timeSinceStartup;
        if (pending.Count > 0)
        {
            if (progressId < 0 || !Progress.Exists(progressId))
                progressId = Progress.Start("FrontRooms shaders", "Compiling shader variants before Play", Progress.Options.None);
            Report();
        }
        else Finish();
    }

    // ---- the pump ---------------------------------------------------------------------------------------------------

    static void Update()
    {
        var pumpInPlay = EditorApplication.isPlaying && SessionState.GetBool(PumpInPlayKey, false);
        if ((EditorApplication.isPlayingOrWillChangePlaymode && !pumpInPlay) || EditorApplication.isCompiling || EditorApplication.isUpdating) return;
        var now = EditorApplication.timeSinceStartup;
        if (!pumpInPlay && importAfterPlay.Count > 0) ImportChangedSets();
        if (!BackgroundEnabled) return;
        if (pumpInPlay && FrontRoomsHeadphonesCard.BlocksStartupWork) return;
        if (pumpInPlay) EnsurePlayScan();
        else if (scanAt >= 0.0 && now >= scanAt) Rescan();
        if (pending.Count == 0 && inFlight.Count == 0) return;
        // Title-first loading: while a curtain's own draws compile first, the background pump sends nothing new.
        var held = pumpInPlay && FrontRoomsShaderPrewarm.EditorHoldPump;
        if (!held && pending.Count > 0 && inFlight.Count < MaxInFlight)
        {
            var g = IsolateGlobals();
            var allow = ShaderUtil.allowAsyncCompilation;
            ShaderUtil.allowAsyncCompilation = true;
            try
            {
                while (pending.Count > 0 && inFlight.Count < MaxInFlight)
                {
                    var it = pending[pending.Count - 1];
                    pending.RemoveAt(pending.Count - 1);
                    it.requestedAt = now;
                    ShaderUtil.CompilePass(it.material, it.pass, false);
                    inFlight.Add(it);
                }
            }
            finally
            {
                ShaderUtil.allowAsyncCompilation = allow;
                RestoreGlobals(g);
            }
        }
        if (now >= nextPoll)
        {
            nextPoll = now + PollSeconds;
            var g = IsolateGlobals();
            try
            {
                for (var i = inFlight.Count - 1; i >= 0; i--)
                {
                    var it = inFlight[i];
                    if (it.material != null && ShaderUtil.IsPassCompiled(it.material, it.pass)) { compiledNow++; inFlight.RemoveAt(i); continue; }
                    if (it.material == null || now - it.requestedAt > ItemTimeoutSeconds)
                    {
                        failed++;
                        Debug.LogWarning("[FrontRooms] SHADERS - gave up waiting for " + it.label);
                        inFlight.RemoveAt(i);
                    }
                }
            }
            finally { RestoreGlobals(g); }
            PublishReadiness();
            Report();
            if (SessionState.GetBool(WaitingKey, false) && RemainingForScene == 0) ResumePlay("this scene's variants are compiled");
        }
        if (pending.Count == 0 && inFlight.Count == 0) Finish();
        else if (SessionState.GetBool(WaitingKey, false) && now - SessionState.GetFloat(WaitSinceKey, (float)now) > MaxPlayWaitSeconds) ResumePlay("waited " + MaxPlayWaitSeconds + " s");
    }

    static void Report()
    {
        var done = cachedAtScan + compiledNow + failed;
        lastReport = done + "/" + total + " variants ready (" + compiledNow + " compiled now, " + Remaining + " to go, " + RemainingForScene + " of them for " + SceneKey(scannedScene) + ")";
        if (progressId >= 0 && Progress.Exists(progressId)) Progress.Report(progressId, done, Math.Max(1, total), lastReport);
    }

    static void Finish()
    {
        PublishReadiness();
        var seconds = EditorApplication.timeSinceStartup - startedAt;
        lastReport = total + " variants ready: " + cachedAtScan + " were cached, " + compiledNow + " compiled in " + seconds.ToString("0.0") + " s"
            + (failed > 0 ? ", " + failed + " failed" : "") + (skipped > 0 ? ", " + skipped + " skipped" : "");
        if (compiledNow > 0 || failed > 0) Debug.Log("[FrontRooms] SHADERS - editor precompile: " + lastReport);
        if (progressId >= 0 && Progress.Exists(progressId)) Progress.Finish(progressId, failed > 0 ? Progress.Status.Failed : Progress.Status.Succeeded);
        progressId = -1;
        if (SessionState.GetBool(WaitingKey, false)) ResumePlay("all variants compiled");
    }

    static void ResumePlay(string why)
    {
        SessionState.SetBool(WaitingKey, false);
        if (EditorApplication.isPlayingOrWillChangePlaymode) return;
        Debug.Log("[FrontRooms] SHADERS - entering Play (" + why + ")");
        EditorApplication.EnterPlaymode();
    }

    static void Notify(string text)
    {
        var gameViewType = Type.GetType("UnityEditor.GameView,UnityEditor");
        if (gameViewType == null) return;
        foreach (var o in Resources.FindObjectsOfTypeAll(gameViewType))
        {
            var w = o as EditorWindow;
            if (w != null) w.ShowNotification(new GUIContent(text), 4.0);
        }
    }

    // ---- Play ---------------------------------------------------------------------------------------------------------

    static void OnPlayModeChanged(PlayModeStateChange change)
    {
        if (change == PlayModeStateChange.ExitingEditMode)
        {
            SessionState.SetBool(PumpInPlayKey, false);
            if (!WaitEnabled || !BackgroundEnabled) return;
            if (scanAt >= 0.0 || !string.Equals(scannedScene, ActiveScenePath, StringComparison.Ordinal)) Rescan();
            var left = RemainingForScene;
            if (left == 0) return;
            if (ActiveSceneHoldsPlayBehindCurtain())
            {
                // Title-time loading L3 (Red 2026-12-05 03:29): Play enters at once behind the scene's loading curtain and the
                // scene's set keeps compiling in the background; the curtain lifts on FrontRoomsShaderPrewarm.SceneShadersReady.
                SessionState.SetBool(WaitingKey, false);
                SessionState.SetBool(PumpInPlayKey, true);
                Debug.Log("[FrontRooms] SHADERS - entering Play behind the loading curtain: " + left + " variants of this scene compile in the background");
                return;
            }
            if (SessionState.GetBool(WaitingKey, false))
            {
                // Play pressed again while waiting: start now; what is left compiles on first use.
                SessionState.SetBool(WaitingKey, false);
                Debug.Log("[FrontRooms] SHADERS - Play pressed again: starting with " + left + " variants of this scene still compiling");
                return;
            }
            SessionState.SetBool(WaitingKey, true);
            SessionState.SetFloat(WaitSinceKey, (float)EditorApplication.timeSinceStartup);
            EditorApplication.isPlaying = false;
            var text = "Compiling " + left + " shader variants this scene needs first. Play starts by itself (press Play again to start now).";
            Debug.Log("[FrontRooms] SHADERS - " + text);
            Notify(text);
            return;
        }
        if (change == PlayModeStateChange.ExitingPlayMode)
        {
            SessionState.SetBool(PumpInPlayKey, false);
            MergeTrace();
        }
        if (change == PlayModeStateChange.EnteredEditMode && importAfterPlay.Count > 0) MarkDirty(.5);
    }

    // ---- traces -------------------------------------------------------------------------------------------------------

    static bool IsEditorOnly(Shader s)
    {
        var path = AssetDatabase.GetAssetPath(s);
        if (string.IsNullOrEmpty(path)) return false;
        if (path.StartsWith("Assets/", StringComparison.Ordinal) || path.StartsWith("Packages/", StringComparison.Ordinal))
            return path.IndexOf("/Editor/", StringComparison.Ordinal) >= 0;
        // Built-in shaders: unity_builtin_extra ships with players; the Editor's own resources do not.
        return path.IndexOf("editor", StringComparison.OrdinalIgnoreCase) >= 0;
    }

    /// <summary>
    /// Not for the shipped set: the Editor's IMGUI (its windows, and OnGUI overlays such as the structures walker's).
    /// The game draws no OnGUI; its HUD is UI Toolkit, which stays.
    /// </summary>
    static bool NotForPlayers(Shader s)
    {
        return s == null || IsEditorOnly(s) || s.name.StartsWith("Hidden/Internal-GUI", StringComparison.Ordinal);
    }

    static bool NotInAnySet(Shader s)
    {
        return s == null || IsEditorOnly(s);
    }

    /// <summary>A copy of src without the variants drop says no to (src itself when none).</summary>
    static GraphicsStateCollection Without(GraphicsStateCollection src, Func<Shader, bool> drop, out int dropped)
    {
        dropped = 0;
        var list = new List<GraphicsStateCollection.ShaderVariant>();
        src.GetVariants(list);
        foreach (var v in list) if (drop(v.shader)) dropped++;
        if (dropped == 0) return src;
        var dst = new GraphicsStateCollection();
        CopyMeta(src, dst);
        var states = new List<GraphicsStateCollection.GraphicsState>();
        foreach (var v in list)
        {
            if (drop(v.shader)) continue;
            dst.AddVariant(v.shader, v.passId, v.keywords);
            states.Clear();
            src.GetGraphicsStatesForVariant(v, states);
            foreach (var s in states) dst.AddGraphicsStateForVariant(v, s);
        }
        return dst;
    }

    /// <summary>
    /// A new collection carries no platform or API (Null): give it the source's (a trace knows its own), else this Editor's,
    /// so the file says Metal.
    /// </summary>
    static void CopyMeta(GraphicsStateCollection from, GraphicsStateCollection to)
    {
        if (from != null && from.graphicsDeviceType != GraphicsDeviceType.Null)
        {
            to.graphicsDeviceType = from.graphicsDeviceType;
            to.runtimePlatform = from.runtimePlatform;
            to.qualityLevelName = from.qualityLevelName;
            return;
        }
        to.graphicsDeviceType = SystemInfo.graphicsDeviceType;
        to.runtimePlatform = Application.platform;
        to.qualityLevelName = QualitySettings.names.Length > 0 ? QualitySettings.names[QualitySettings.GetQualityLevel()] : "";
    }

    /// <summary>
    /// Appends add into the collection file at path, first removing what drop says no to from the file (so an older file is
    /// cleaned on its next write); true (and the counts) when the file changed.
    /// </summary>
    static bool AppendInto(string path, GraphicsStateCollection add, Func<Shader, bool> drop, out int addedVariants, out int addedStates)
    {
        var target = new GraphicsStateCollection();
        var loaded = File.Exists(path) && target.LoadFromFile(path);
        if (!loaded || target.graphicsDeviceType == GraphicsDeviceType.Null) CopyMeta(add, target);
        var removed = 0;
        if (loaded && drop != null)
        {
            var list = new List<GraphicsStateCollection.ShaderVariant>();
            target.GetVariants(list);
            foreach (var v in list)
                if (v.shader != null && drop(v.shader) && target.RemoveVariant(v.shader, v.passId, v.keywords)) removed++;
        }
        var v0 = target.variantCount;
        var s0 = target.totalGraphicsStateCount;
        target.Append(add);
        addedVariants = target.variantCount - v0;
        addedStates = target.totalGraphicsStateCount - s0;
        if (addedVariants == 0 && addedStates == 0 && removed == 0) return false;
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        return target.SaveToFile(path);
    }

    static void MergeTrace()
    {
        GraphicsStateCollection got;
        try { got = FrontRoomsShaderPrewarm.TakeTrace(); }
        catch (Exception e) { Debug.LogWarning("[FrontRooms] SHADERS - no trace this Play: " + e.Message); return; }
        if (got == null || got.variantCount == 0) return;
        var name = FrontRoomsShaderPrewarm.CollectionName;
        if (string.IsNullOrEmpty(name)) return;
        var scene = ActiveScenePath;
        var shipped = IsBuildScene(scene);
        int dropped;
        var clean = Without(got, NotInAnySet, out dropped);
        if (clean.variantCount == 0) return;
        int libV, libS;
        var libGrew = AppendInto(Path.Combine(LibraryFolder, name + ".graphicsstate"), clean, null, out libV, out libS);
        int imgui;
        var forSet = shipped ? Without(clean, NotForPlayers, out imgui) : clean;
        var assetPath = shipped ? ShippedAssetPath : SceneSetAssetPath(scene);
        string target;
        if (SavesIntoProject) target = Path.Combine(ProjectRoot, assetPath);
        else target = Path.Combine(LibraryFolder, RoutedFolderName, shipped ? "Shipped" : SceneKey(scene), name + ".graphicsstate");
        int setV, setS;
        var setChanged = AppendInto(target, forSet, shipped ? (Func<Shader, bool>)NotForPlayers : null, out setV, out setS);
        if (setChanged && SavesIntoProject && !importAfterPlay.Contains(assetPath)) importAfterPlay.Add(assetPath);
        if (libGrew || setChanged)
            Debug.Log("[FrontRooms] SHADERS - this Play (" + SceneKey(scene) + ") drew " + clean.variantCount + " variants" + (dropped > 0 ? " (" + dropped + " Editor-only left out)" : "")
                + "; new: Library +" + libV + " variants +" + libS + " states, " + (shipped ? "shipped set" : SceneKey(scene) + " set")
                + (SavesIntoProject ? "" : " (in " + target + ")") + " +" + setV + " variants +" + setS + " states");
    }

    static void ImportChangedSets()
    {
        foreach (var asset in importAfterPlay)
            if (File.Exists(Path.Combine(ProjectRoot, asset))) AssetDatabase.ImportAsset(asset, ImportAssetOptions.ForceUpdate);
        importAfterPlay.Clear();
        MarkDirty(.5);
    }

    // ---- menu ---------------------------------------------------------------------------------------------------------

    [MenuItem("FrontRooms/Shaders/Compile the game's shaders now", false, 2000)]
    static void MenuCompileNow()
    {
        pipelineChecked = false;
        Rescan();
        Debug.Log("[FrontRooms] SHADERS - " + (Remaining > 0 ? "compiling " + Remaining + " of " + total + " variants in the background, " + RemainingForScene + " for " + SceneKey(scannedScene) + " first" : lastReport));
    }

    [MenuItem("FrontRooms/Shaders/Status", false, 2001)]
    static void MenuStatus()
    {
        var sb = new StringBuilder();
        foreach (var kv in LoadSources(ActiveScenePath))
            sb.Append(kv.Value == FromShipped ? "shipped" : kv.Value == FromScene ? "this scene" : "other").Append(' ')
              .Append(kv.Key.variantCount).Append('/').Append(kv.Key.totalGraphicsStateCount).Append("; ");
        Debug.Log("[FrontRooms] SHADERS - " + EditorCollectionName + " sets (variants/states): " + sb
            + (Remaining > 0 ? Remaining + " still compiling (" + RemainingForScene + " for this scene)" : "all compiled") + " - last: " + lastReport
            + " - wait before Play " + (WaitEnabled ? "on" : "off") + ", trace Play " + (TraceEnabled ? "on" : "off")
            + ", save into project " + (SavesIntoProject ? "on" : "off") + " - last Play: " + FrontRoomsShaderPrewarm.Report);
    }

    [MenuItem("FrontRooms/Shaders/Wait for shaders before Play", false, 2020)]
    static void MenuToggleWait() { EditorPrefs.SetBool(WaitPref, !EditorPrefs.GetBool(WaitPref, true)); }

    [MenuItem("FrontRooms/Shaders/Wait for shaders before Play", true)]
    static bool MenuToggleWaitCheck() { Menu.SetChecked("FrontRooms/Shaders/Wait for shaders before Play", EditorPrefs.GetBool(WaitPref, true)); return true; }

    [MenuItem("FrontRooms/Shaders/Trace each Play", false, 2021)]
    static void MenuToggleTrace() { EditorPrefs.SetBool(TracePref, !EditorPrefs.GetBool(TracePref, true)); }

    [MenuItem("FrontRooms/Shaders/Trace each Play", true)]
    static bool MenuToggleTraceCheck() { Menu.SetChecked("FrontRooms/Shaders/Trace each Play", EditorPrefs.GetBool(TracePref, true)); return true; }

    [MenuItem("FrontRooms/Shaders/Save traces into the project collection", false, 2022)]
    static void MenuToggleSave() { EditorPrefs.SetBool(AutoSavePref, !EditorPrefs.GetBool(AutoSavePref, true)); }

    [MenuItem("FrontRooms/Shaders/Save traces into the project collection", true)]
    static bool MenuToggleSaveCheck() { Menu.SetChecked("FrontRooms/Shaders/Save traces into the project collection", EditorPrefs.GetBool(AutoSavePref, true)); return true; }
}

/// <summary>A shader, an include or a set changed: the precompile list is rebuilt (the changed shader's variants recompile in the background).</summary>
sealed class FrontRoomsShaderPrecompilePostprocessor : AssetPostprocessor
{
    static bool Relevant(string path)
    {
        var p = path.ToLowerInvariant();
        return p.EndsWith(".shader") || p.EndsWith(".hlsl") || p.EndsWith(".cginc") || p.EndsWith(".glslinc")
            || p.EndsWith(".shadergraph") || p.EndsWith(".shadersubgraph") || p.EndsWith(".graphicsstate");
    }

    static void OnPostprocessAllAssets(string[] imported, string[] deleted, string[] moved, string[] movedFrom)
    {
        foreach (var p in imported) if (Relevant(p)) { FrontRoomsShaderPrecompile.MarkDirty(2.0); return; }
        foreach (var p in deleted) if (Relevant(p)) { FrontRoomsShaderPrecompile.MarkDirty(2.0); return; }
    }
}
