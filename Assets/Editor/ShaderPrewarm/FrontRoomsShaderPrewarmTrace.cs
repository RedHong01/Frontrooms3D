using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

/// <summary>
/// Batch tools for a clone (line shader_prewarm): grow the shader sets by playing a scene while tracing. A batch Editor
/// draws nothing by itself and only drawn pipelines are traced, so the tools draw the scene's camera themselves.
///   fr test [clone] FrontRoomsShaderPrewarmTrace --method RunBatch --graphics --no-quit
///     the game: compiles the current sets, then FrontRoomsMainScenePlaytest (title, Space, floor 1 with the Relay) while
///     the game camera is drawn every frame. The trace lands in Library/FrontRoomsShaderPrewarm/Routed/Shipped/.
///   fr test [clone] FrontRoomsShaderPrewarmTrace --method RunStructuresBatch --graphics --no-quit
///     scene 4 (FrontRoomsStructures): every district (keys 0-9, built on the first jump) is visited at each of its stops
///     and on a grid inside its box, four headings each. Pass 1 lets variants compile asynchronously (it draws
///     placeholders, but every variant it meets is queued on all compiler processes at once); when the compilers are idle,
///     pass 2 draws the same views for real and only pass 2 is traced. Districts with a wet deck (SP1, SP2's F0, SP6) are
///     drawn in all four states of the deck's drive (Shift + ,; FrontRoomsStructuresDeckWet.Cycle). The trace lands in
///     Library/FrontRoomsShaderPrewarm/Routed/FrontRoomsStructures/.
/// Ship a routed file by copying it to its set (Assets/Resources/ShaderPrewarm/ for Shipped,
/// Assets/Editor/ShaderPrewarm/Scenes/[scene]/ for a scene) in a package. The structures scene is reached through
/// reflection only (FrontRoomsStructures.District / Jump / Walker.View), so its owners can change it freely: a missing
/// member stops the tool with a message. Nothing here runs in an interactive Editor. ASCII only, no tuples.
/// </summary>
[InitializeOnLoad]
public static class FrontRoomsShaderPrewarmTrace
{
    const string ActiveKey = "FrontRooms.ShaderPrewarm.TraceTool";
    const string ModeKey = "FrontRooms.ShaderPrewarm.TraceToolMode";
    const string StartedKey = "FrontRooms.ShaderPrewarm.TraceToolStarted";
    const string StartedAtKey = "FrontRooms.ShaderPrewarm.TraceToolSince";
    const string StructuresScene = "Assets/Scenes/FrontRoomsStructures.unity";
    const double CompileWaitSeconds = 1200.0;
    const double DiscoveryWaitSeconds = 1800.0;
    const int GridSide = 3;
    const float Eye = 1.6f;
    static readonly float[] Headings = { 0f, 90f, 180f, 270f };

    static RenderTexture target;
    static int frames;

    // structures sweep state (lives inside one Play; a batch Play does not reload the domain mid-run)
    sealed class View
    {
        public int key;
        public int stop = -1;
        public Vector3 position;
        public bool atStop;
        /// <summary>Not a view: one press of scene 4's wet-deck key (FrontRoomsStructuresDeckWet.Cycle) before the next views.</summary>
        public bool cycle;
    }
    static List<View> views;
    static readonly HashSet<int> planned = new HashSet<int>();
    static int viewIndex, pass, settle, renders;
    static double phaseStart;
    static object host;
    static Type hostType;
    static bool sweepFailed;

    static FrontRoomsShaderPrewarmTrace()
    {
        if (!Application.isBatchMode || !SessionState.GetBool(ActiveKey, false)) return;
        EditorApplication.update -= Tick;
        EditorApplication.update += Tick;
    }

    public static void RunBatch() { Begin("autopilot"); }

    public static void RunStructuresBatch() { Begin("structures"); }

    /// <summary>
    /// fr test [clone] FrontRoomsShaderPrewarmTrace --method RunStructuresWarmCheck --graphics --no-quit: scene 4 with its
    /// Editor set compiled first (as the interactive Editor's Play gate would), then Play: the game's warm-up must take the
    /// scene set, and a visit to every district's arrival stop must compile nothing (shader compiler logs counted).
    /// </summary>
    public static void RunStructuresWarmCheck() { Begin("warmcheck"); }

    static void Begin(string mode)
    {
        SessionState.SetBool(ActiveKey, true);
        SessionState.SetString(ModeKey, mode);
        SessionState.SetBool(StartedKey, false);
        SessionState.SetFloat(StartedAtKey, (float)EditorApplication.timeSinceStartup);
        SessionState.SetBool(FrontRoomsShaderPrecompile.BatchTraceKey, mode != "warmcheck");
        if (mode == "warmcheck")
        {
            SessionState.SetBool(FrontRoomsShaderPrecompile.BatchPrecompileKey, true);
            EditorSceneManager.OpenScene(StructuresScene, OpenSceneMode.Single);
            FrontRoomsShaderPrecompile.Rescan();
            Debug.Log("[FrontRooms] SHADERS - warm check: " + FrontRoomsShaderPrecompile.Remaining + " variants to compile, " + FrontRoomsShaderPrecompile.RemainingForScene + " of them in scene 4's set");
        }
        else if (mode == "structures")
        {
            // No background precompile here: other sets queued ahead of the scene's own first frame would only delay it;
            // the sweep's pass 1 queues exactly what scene 4 draws.
            SessionState.SetBool(FrontRoomsShaderPrecompile.BatchPrecompileKey, false);
            EditorSceneManager.OpenScene(StructuresScene, OpenSceneMode.Single);
            Debug.Log("[FrontRooms] SHADERS - trace tool (structures): entering the scene");
        }
        else
        {
            SessionState.SetBool(FrontRoomsShaderPrecompile.BatchPrecompileKey, true);
            FrontRoomsShaderPrecompile.Rescan();
            Debug.Log("[FrontRooms] SHADERS - trace tool (" + mode + "): compiling " + FrontRoomsShaderPrecompile.Remaining + " variants of the current sets first");
        }
        EditorApplication.update -= Tick;
        EditorApplication.update += Tick;
    }

    static void Tick()
    {
        var mode = SessionState.GetString(ModeKey, "autopilot");
        if (!EditorApplication.isPlaying)
        {
            if (EditorApplication.isPlayingOrWillChangePlaymode || EditorApplication.isCompiling || EditorApplication.isUpdating) return;
            if (SessionState.GetBool(StartedKey, false))
            {
                // the autopilot quits the Editor itself; the sweep quits here once Play has ended and the trace is merged
                if (mode == "structures" || mode == "warmcheck") Quit(sweepFailed ? 1 : 0);
                return;
            }
            var waited = EditorApplication.timeSinceStartup - SessionState.GetFloat(StartedAtKey, 0f);
            // The autopilot plays in real time, so its sets are compiled first; the sweep's own pass 1 queues what it needs;
            // the warm check waits for the scene's own set, as the Editor's Play gate does.
            if (mode == "autopilot" && FrontRoomsShaderPrecompile.Remaining > 0 && waited < CompileWaitSeconds) return;
            if (mode == "warmcheck" && FrontRoomsShaderPrecompile.RemainingForScene > 0 && waited < CompileWaitSeconds) return;
            SessionState.SetBool(StartedKey, true);
            Debug.Log("[FrontRooms] SHADERS - trace tool (" + mode + "): entering Play (" + FrontRoomsShaderPrecompile.Remaining + " variants of the sets still compiling)");
            if (mode == "structures" || mode == "warmcheck")
            {
                views = null;
                pass = 0;
                EditorApplication.EnterPlaymode();
                return;
            }
            var playtest = Type.GetType("FrontRoomsMainScenePlaytest, Assembly-CSharp-Editor");
            var run = playtest != null ? playtest.GetMethod("Run", BindingFlags.Public | BindingFlags.Static) : null;
            if (run == null) { Debug.LogError("[FrontRooms] SHADERS - trace tool: FrontRoomsMainScenePlaytest.Run not found"); Quit(2); return; }
            run.Invoke(null, null);
            return;
        }
        if (mode == "structures") { SweepTick(); return; }
        if (mode == "warmcheck") { WarmCheckTick(); return; }
        var cam = GameCamera();
        if (cam == null) return;
        Draw(cam, cam.transform.position, cam.transform.rotation);
        if (frames % 600 == 0) Debug.Log("[FrontRooms] SHADERS - trace tool: " + frames + " frames drawn");
    }

    static void Quit(int code)
    {
        SessionState.SetBool(ActiveKey, false);
        EditorApplication.update -= Tick;
        if (Application.isBatchMode) EditorApplication.Exit(code);
    }

    static Camera GameCamera()
    {
        var cam = Camera.main;
        if (cam != null && cam.isActiveAndEnabled) return cam;
        Camera best = null;
        foreach (var c in UnityEngine.Object.FindObjectsByType<Camera>())
            if (c.isActiveAndEnabled && c.targetTexture == null && (best == null || c.depth > best.depth)) best = c;
        return best;
    }

    /// <summary>One frame of cam from a pose (the camera's own pose is put back).</summary>
    static void Draw(Camera cam, Vector3 position, Quaternion rotation)
    {
        if (target == null) target = new RenderTexture(1920, 1080, 24, RenderTextureFormat.ARGB32);
        var t = cam.transform;
        var p0 = t.position;
        var r0 = t.rotation;
        var previous = cam.targetTexture;
        t.SetPositionAndRotation(position, rotation);
        cam.targetTexture = target;
        cam.Render();
        cam.targetTexture = previous;
        t.SetPositionAndRotation(p0, r0);
        frames++;
    }

    // ---- the structures sweep ---------------------------------------------------------------------------------------

    static object Get(object o, string member)
    {
        if (o == null) return null;
        var type = o.GetType();
        var p = type.GetProperty(member, BindingFlags.Public | BindingFlags.Instance);
        if (p != null) return p.GetValue(o, null);
        var f = type.GetField(member, BindingFlags.Public | BindingFlags.Instance);
        return f != null ? f.GetValue(o) : null;
    }

    static object District(int key)
    {
        var m = hostType.GetMethod("District", BindingFlags.Public | BindingFlags.Instance);
        return m != null ? m.Invoke(host, new object[] { key }) : null;
    }

    static bool Jump(object district, int stop)
    {
        var m = hostType.GetMethod("Jump", BindingFlags.Public | BindingFlags.Instance);
        if (m == null) return false;
        m.Invoke(host, new object[] { district, stop });
        return true;
    }

    static Camera WalkerCamera()
    {
        return Get(Get(host, "Walker"), "View") as Camera;
    }

    static void Fail(string why)
    {
        sweepFailed = true;
        Debug.LogError("[FrontRooms] SHADERS - structures sweep: " + why);
        EditorApplication.ExitPlaymode();
    }

    /// <summary>Every district's stops, then a grid on its floors, built after the district itself (its box is known then).</summary>
    static void PlanDistrict(object d, int key)
    {
        var stops = Get(d, "Stops") as IList;
        var n = stops != null ? stops.Count : 0;
        for (var s = 0; s < Math.Max(1, n); s++) views.Add(new View { key = key, stop = s, atStop = true });
        object boxObj = Get(d, "Box");
        if (!(boxObj is Bounds)) return;
        var box = (Bounds)boxObj;
        if (box.size.x < 1f || box.size.z < 1f) return;
        for (var i = 0; i < GridSide; i++)
            for (var j = 0; j < GridSide; j++)
            {
                var x = Mathf.Lerp(box.min.x, box.max.x, (i + .5f) / GridSide);
                var z = Mathf.Lerp(box.min.z, box.max.z, (j + .5f) / GridSide);
                RaycastHit hit;
                if (Physics.Raycast(new Vector3(x, box.max.y + 1f, z), Vector3.down, out hit, box.size.y + 4f, ~0, QueryTriggerInteraction.Ignore))
                    views.Add(new View { key = key, position = hit.point + Vector3.up * Eye });
            }
    }

    static void SweepTick()
    {
        if (sweepFailed) return;
        if (views == null)
        {
            if (hostType == null) hostType = Type.GetType("FrontRoomsStructures, Assembly-CSharp");
            if (hostType == null) { Fail("FrontRoomsStructures not found"); return; }
            host = UnityEngine.Object.FindAnyObjectByType(hostType);
            if (host == null || WalkerCamera() == null)
            {
                if (EditorApplication.timeSinceStartup - SessionState.GetFloat(StartedAtKey, 0f) > CompileWaitSeconds + 300.0) Fail("the scene never made its walker");
                return;
            }
            views = new List<View>();
            planned.Clear();
            for (var key = 0; key <= 9; key++)
            {
                var d = District(key);
                if (d == null) continue;
                var available = Get(d, "Available");
                if (available is bool && !(bool)available) continue;
                views.Add(new View { key = key, stop = 0, atStop = true });   // the first jump builds it; the rest is planned then
            }
            pass = 1;
            viewIndex = 0;
            settle = 0;
            renders = 0;
            phaseStart = EditorApplication.timeSinceStartup;
            ShaderUtil.allowAsyncCompilation = true;
            Debug.Log("[FrontRooms] SHADERS - structures sweep: pass 1 (asynchronous, discovery) over " + views.Count + " districts");
            return;
        }
        if (pass == 1 || pass == 3)
        {
            if (viewIndex >= views.Count)
            {
                if (pass == 1)
                {
                    pass = 2;
                    phaseStart = EditorApplication.timeSinceStartup;
                    Debug.Log("[FrontRooms] SHADERS - structures sweep: pass 1 drew " + renders + " frames over " + views.Count + " views; waiting for the compilers");
                }
                else
                {
                    Debug.Log("[FrontRooms] SHADERS - structures sweep: pass 2 drew " + renders + " frames over " + views.Count + " views; leaving Play (the trace is merged on exit)");
                    pass = 4;
                    EditorApplication.ExitPlaymode();
                }
                return;
            }
            var v = views[viewIndex];
            var d = District(v.key);
            if (d == null) { viewIndex++; return; }
            if (v.cycle)
            {
                if (settle == 0)
                {
                    var step = CycleDeckWet(d);
                    if (step == null) { viewIndex++; return; }
                    if (pass == 3) Debug.Log("[FrontRooms] SHADERS - structures sweep: district " + v.key + " wet deck " + step);
                    settle = 3;
                    return;
                }
                if (--settle > 0) return;
                viewIndex++;
                return;
            }
            if (settle == 0)
            {
                // a stop jumps (and builds the district on its first visit); a grid view keeps the district current
                if (v.atStop)
                {
                    if (!Jump(d, v.stop)) { Fail("FrontRoomsStructures.Jump not found"); return; }
                    var failedNow = Get(d, "Failed");
                    if (failedNow is bool && (bool)failedNow) { Debug.LogWarning("[FrontRooms] SHADERS - structures sweep: district " + v.key + " failed to build"); viewIndex++; return; }
                    // the first jump built it (the hub was built at Start): now its stops and box are known
                    if (pass == 1 && planned.Add(v.key)) PlanDistrictAfterFirst(d, v.key);
                }
                settle = 3;
                return;
            }
            if (--settle > 0) return;
            var cam = WalkerCamera();
            if (cam == null) { Fail("the walker has no camera"); return; }
            var position = v.atStop ? cam.transform.position : v.position;
            var baseYaw = v.atStop ? cam.transform.eulerAngles.y : 0f;
            var pitch = v.atStop ? cam.transform.eulerAngles.x : 0f;
            foreach (var h in Headings)
            {
                Draw(cam, position, Quaternion.Euler(pitch, baseYaw + h, 0f));
                renders++;
            }
            viewIndex++;
            return;
        }
        if (pass == 2)
        {
            if (ShaderUtil.anythingCompiling && EditorApplication.timeSinceStartup - phaseStart < DiscoveryWaitSeconds) return;
            Debug.Log("[FrontRooms] SHADERS - structures sweep: compilers idle after " + (EditorApplication.timeSinceStartup - phaseStart).ToString("0") + " s; pass 2 (synchronous, traced)");
            ShaderUtil.allowAsyncCompilation = false;
            FrontRoomsShaderPrewarm.RestartTrace();
            pass = 3;
            viewIndex = 0;
            settle = 0;
            renders = 0;
        }
    }

    // ---- the warm check ---------------------------------------------------------------------------------------------

    /// <summary>Compile requests so far in this Editor session (its shader compiler logs).</summary>
    static int CompileRequests()
    {
        var n = 0;
        var dir = System.IO.Path.Combine(System.IO.Directory.GetParent(Application.dataPath).FullName, "Logs");
        if (!System.IO.Directory.Exists(dir)) return 0;
        foreach (var f in System.IO.Directory.GetFiles(dir, "shadercompiler-UnityShaderCompiler-*.log"))
        {
            try { foreach (var line in System.IO.File.ReadAllLines(f)) if (line.StartsWith("Cmd: compileSnippet", StringComparison.Ordinal)) n++; }
            catch (System.IO.IOException) { }
        }
        return n;
    }

    static int checkCompilesAtStart, checkKey;

    static void WarmCheckTick()
    {
        if (sweepFailed) return;
        if (pass == 0)
        {
            if (hostType == null) hostType = Type.GetType("FrontRoomsStructures, Assembly-CSharp");
            if (hostType == null) { Fail("FrontRoomsStructures not found"); return; }
            host = UnityEngine.Object.FindAnyObjectByType(hostType);
            if (host == null || WalkerCamera() == null || !FrontRoomsShaderPrewarm.Done) return;
            Debug.Log("[FrontRooms] SHADERS - warm check: warm-up " + FrontRoomsShaderPrewarm.Report);
            checkCompilesAtStart = CompileRequests();
            pass = 1;
            checkKey = 0;
            settle = 0;
            renders = 0;
            return;
        }
        if (pass == 1)
        {
            if (checkKey > 9)
            {
                var during = CompileRequests() - checkCompilesAtStart;
                Debug.Log("[FrontRooms] SHADERS - warm check: " + renders + " frames over the districts' arrival stops, " + during
                    + " shader compiles during them" + (during == 0 ? " (PASS)" : " (each one a first-use hitch: missing from scene 4's set)"));
                pass = 2;
                EditorApplication.ExitPlaymode();
                return;
            }
            var d = District(checkKey);
            if (d == null) { checkKey++; return; }
            if (settle == 0)
            {
                var available = Get(d, "Available");
                if (available is bool && !(bool)available) { checkKey++; return; }
                if (!Jump(d, 0)) { Fail("FrontRoomsStructures.Jump not found"); return; }
                settle = 3;
                return;
            }
            if (--settle > 0) return;
            var cam = WalkerCamera();
            if (cam == null) { Fail("the walker has no camera"); return; }
            foreach (var h in Headings)
            {
                Draw(cam, cam.transform.position, Quaternion.Euler(cam.transform.eulerAngles.x, cam.transform.eulerAngles.y + h, 0f));
                renders++;
            }
            checkKey++;
        }
    }

    static Type deckWetType;

    /// <summary>True when the district built a wet-deck drive (scene 4's pool districts, NEW assets).</summary>
    static bool HasDeckWet(object d)
    {
        if (deckWetType == null) deckWetType = Type.GetType("FrontRoomsStructuresDeckWet, Assembly-CSharp");
        var root = Get(d, "Root") as Transform;
        return deckWetType != null && root != null && root.GetComponentInChildren(deckWetType, true) != null;
    }

    /// <summary>The wet-deck key, pressed the way FrontRoomsStructures.Keys presses it; its new Step, or null when the drive is gone.</summary>
    static string CycleDeckWet(object d)
    {
        if (deckWetType == null) return null;
        var cycle = deckWetType.GetMethod("Cycle", BindingFlags.Public | BindingFlags.Static);
        if (cycle == null) { Debug.LogWarning("[FrontRooms] SHADERS - structures sweep: FrontRoomsStructuresDeckWet.Cycle not found; the wet-deck states are not swept"); return null; }
        cycle.Invoke(null, new object[] { d });
        var step = deckWetType.GetProperty("Step", BindingFlags.Public | BindingFlags.Static);
        return step != null ? "state " + step.GetValue(null, null) : "cycled";
    }

    /// <summary>
    /// Called on a district's first jump in pass 1: its other stops and its grid go right after its arrival view. A district
    /// with a wet deck then gets the same views again in each of the drive's other three states (its keyword, if any, is on
    /// only in some of them), and a fourth press puts the drive back where it was.
    /// </summary>
    static void PlanDistrictAfterFirst(object d, int key)
    {
        var start = views.Count;
        PlanDistrict(d, key);
        // PlanDistrict appended the arrival stop again first: drop it, then move the new views to sit after this one
        if (views.Count > start && views[start].atStop && views[start].stop == 0) views.RemoveAt(start);
        var added = views.GetRange(start, views.Count - start);
        views.RemoveRange(start, views.Count - start);
        if (HasDeckWet(d))
        {
            var block = new List<View>();
            block.Add(views[viewIndex]);
            block.AddRange(added);
            var states = new List<View>();
            for (var k = 0; k < 3; k++)
            {
                states.Add(new View { key = key, cycle = true });
                foreach (var b in block) states.Add(new View { key = b.key, stop = b.stop, position = b.position, atStop = b.atStop });
            }
            states.Add(new View { key = key, cycle = true });
            added.AddRange(states);
            Debug.Log("[FrontRooms] SHADERS - structures sweep: district " + key + " has a wet deck: its " + block.Count + " views again in the drive's other three states");
        }
        views.InsertRange(viewIndex + 1, added);
    }
}
