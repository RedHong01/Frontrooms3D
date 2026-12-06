// Glass RT's title scan of the prebuilt slot (title-time loading L2; tech_art 12-05 13:4x; build notes:
// FrontRoomsVisualWork/structures_assets/title_warm/glassrt_scan_notes.md).
//
// The map line builds the start level in a slot 384 m east of the title while the title runs (FrontRooms3DGame.Prebuild.cs,
// BuildSlotBehindTitle: PrebuildSteps at 3 ms a frame, the warm pass's twin, TrimSteps) and Space attaches it as the run's
// map. Where Glass RT registers that slot decides where its cost lands: alongside the build (before 12-05 13:32) it added
// about 5 ms to the build window's p95; at the attach (the 13:32 defer) it moved into the reception, the moment that matters
// (+1..+9 s after the start door: frame median 21.7 -> 25.5 ms, tech_art 13:4x). So the slot is scanned on the title once it
// is built and trimmed, and the prompt waits for it:
//   - The game calls FrontRooms3DGame.SlotScan(map) after TrimSteps, before the prompt may show, one MoveNext a frame (its
//     runner holds the players' cap, catches exceptions, and disposes us on an early Editor Space or a discard). The hook is
//     set at BeforeSceneLoad (RegisterSlotScan), directly since the map line's field landed 12-05 14:20.
//   - SlotScanRun takes the slot (SlotTakeable from then on) and drives UpdateScene itself, once a frame before the cameras
//     render, with the slot build's own budget (SlotScanBudgetMs: FrontRooms3DGame.SlotStepBudgetMs, free once the build has
//     ended; the slot's chunks are 384 m from the title camera, so the stream-in burst never applies there), until every chunk
//     of the slot has finished its first scan and every mesh Glass RT holds has its BLAS (the plugin's per-key states), or
//     its cap. The BLASes build at the plugin's default budget (10k triangles / 8 builds an event, about 1 ms of GPU).
//   - The slot stays registered: Space attaches it with nothing left to register (UpdateScene's root diff -> Rebase moves
//     every chunk instance and lamp with the root), and the stream-in gate finds no backlog round the camera.
// Without the hook (the map line lands its half later) and in the tools' orders (TitleLoadingForTools 1 and 2, which never
// call it) the slot is taken from MapPrebuilt on, alongside its build, as before 12-05 13:32. macOS editor and player only,
// as the rest of Glass RT: elsewhere no hook is set and the game skips the call. Nothing here allocates per frame.
#if UNITY_EDITOR_OSX || UNITY_STANDALONE_OSX
using System;
using System.Diagnostics;
using UnityEngine;
using Debug = UnityEngine.Debug;
using Native = FrontRoomsGlassRTNative;

static partial class FrontRoomsGlassRTSystem
{
    /// <summary>Main-thread budget per frame of the sliced chunk work while the slot our title scan took is still behind the
    /// title (its first scans and the late rescans): the slot build's own budget (3 ms keeps this Mac's title under one vsync,
    /// p50 16.7 / p99 17.0 ms), free once the build has ended. Glass RT runs on macOS only: no handheld scale.</summary>
    internal static float SlotScanBudgetMs = FrontRooms3DGame.SlotStepBudgetMs;
    /// <summary>The longest the title scan holds the prompt (players; 1-3 s expected), and in the Editor, whose first frames
    /// compile (Space is allowed early there). At the cap the rest goes on behind the title at the same budget.</summary>
    internal static float SlotScanCapSeconds = 15f, SlotScanEditorCapSeconds = 60f;
    /// <summary>With no traced camera for this many frames there is no plugin event, so no BLAS build: the scan does not wait.</summary>
    const int SlotScanNoTraceFrames = 30;

    static bool slotScanHooked;
    static FrontRoomsMapWorld slotScanMap;
    static int lastTracedCamFrame = -1;
    static readonly Stopwatch slotScanWatch = new Stopwatch();
    static int[] blasKeys = new int[0], blasStates = new int[0];

    /// <summary>The title scan runs (FrontRoomsGlassRT.SlotScanRunning).</summary>
    internal static bool SlotScanRunning { get; private set; }
    /// <summary>The title scan finished with every chunk of the slot scanned (FrontRoomsGlassRT.SlotScanDone).</summary>
    internal static bool SlotScanDone { get; private set; }
    /// <summary>The last title scan's log line (harness and probe).</summary>
    internal static string SlotScanReport { get; private set; } = "";

    /// <summary>May UpdateScene's search take this prebuilt (Prebuilding) map? By default only the slot our title scan was
    /// handed; from MapPrebuilt on when the game has no SlotScan hook or in the tools' orders, which never call it.</summary>
    static bool SlotTakeable(FrontRoomsMapWorld m) => !slotScanHooked || FrontRooms3DGame.TitleLoadingForTools > 0 || (m != null && m == slotScanMap);

    /// <summary>The map we trace is the slot our title scan was handed and it is still behind the title (not attached yet).</summary>
    static bool SlotOnTitle => map != null && map == slotScanMap && map.Prebuilding;

    // Before the game's Awake, as FrontRoomsWarmPass sets WarmPass. A direct reference since the map line's field landed (12-05
    // 14:20:10, FrontRooms3DGame.Prebuild.cs f84d3e08: SlotScan next to WarmPass, SlotScanCapSeconds 20, called after TrimSteps).
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void RegisterSlotScan()
    {
        FrontRooms3DGame.SlotScan = SlotScanRun;
        slotScanHooked = true;
        Debug.Log("[FrontRoomsGlassRT] title slot scan set as FrontRooms3DGame.SlotScan: the prebuilt slot registers once built and trimmed, the prompt waiting");
    }

    // ResetStatics (a new Play session); the hook itself is set again at BeforeSceneLoad.
    static void ResetSlotScan()
    {
        slotScanMap = null;
        SlotScanRunning = false;
        SlotScanDone = false;
        SlotScanReport = "";
        lastTracedCamFrame = -1;
    }

    // MapPrebuiltDiscarded: the slot goes (OnSlotDiscarded has released all of it); a running scan is disposed by the game.
    static void SlotScanLetGo(FrontRoomsMapWorld slot)
    {
        if (slot == null || slot != slotScanMap) return;
        slotScanMap = null;
        SlotScanDone = false;
    }

    // FrontRooms3DGame.SlotScan: the slot is built and trimmed, the title runs and the prompt waits for us. One MoveNext a frame,
    // only null is yielded; the game may dispose us at any yield (an early Editor Space, a discard, its cap), so the state and
    // the log line go in the finally.
    static System.Collections.IEnumerator SlotScanRun(FrontRoomsMapWorld slot)
    {
        if (slot == null) yield break;
        // From here UpdateScene may take this slot (SlotTakeable): also later on the title, should RT be switched on there.
        slotScanMap = slot;
        SlotScanDone = false;
        if (Quality == FrontRoomsGlassRTQuality.Off)
        {
            SlotScanReport = "TITLE SLOT SCAN · not run: RT is off (" + Status + ")";
            Debug.Log("[FrontRoomsGlassRT] " + SlotScanReport);
            yield break;
        }
        if (map != null && map != slot)
        {
            SlotScanReport = "TITLE SLOT SCAN · not run: Glass RT traces another map (" + map.name + ")";
            Debug.Log("[FrontRoomsGlassRT] " + SlotScanReport);
            yield break;
        }
        var from = Time.realtimeSinceStartup;
        var cap = Application.isEditor ? SlotScanEditorCapSeconds : SlotScanCapSeconds;
        var instancesFrom = liveCount;
        var uploadsFrom = meshesUploadedCPU + meshesUploadedGPU;
        var frames = 0;
        var scannedBy = -1;
        var chunksLeft = 0;
        var blasLeft = -1;
        var scanMs = 0d;
        var worstMs = 0d;
        var first = true;
        var outcome = "stopped early (an Editor Space, a discard or the game's cap)";
        SlotScanRunning = true;
        try
        {
            while (true)
            {
                if (Quality == FrontRoomsGlassRTQuality.Off) { outcome = "stopped: RT went off"; break; }
                // gone, or let go at MapPrebuiltDiscarded (the game disposes us first; this keeps a discarded slot from being re-taken)
                if (slot == null || slotScanMap != slot) { outcome = "stopped: the slot is gone"; break; }
                if (map != null && map != slot) { outcome = "stopped: Glass RT traces another map"; break; }
                slotScanWatch.Restart();
                var done = false;
                try
                {
                    if (map == null)
                    {
                        map = slot;
                        OnMapFound();
                    }
                    // Here, before the cameras render (their BuildFrame then skips UpdateScene this frame), so the scan goes on
                    // whether or not a traced camera draws; forced on the first step, which must diff the slot's chunk roots.
                    UpdateScene(first);
                    first = false;
                    chunksLeft = FirstScansLeft();
                    if (chunksLeft > 0 || stageQueue.Count > 0) scannedBy = -1;
                    else if (scannedBy < 0) scannedBy = frames + 1;
                    if (scannedBy >= 0)
                    {
                        // The BLASes build in the plugin's events: none before RT's kernels and layout test are ready (the
                        // prompt does not wait for those), none without a traced camera.
                        if (!Supported) { outcome = "done; its BLAS builds follow once RT's kernels are ready"; done = true; }
                        else if (Time.frameCount - lastTracedCamFrame > SlotScanNoTraceFrames) { outcome = "done; its BLAS builds follow at the first traced frame (no camera traces)"; done = true; }
                        else if ((blasLeft = BlasNotBuilt()) == 0) { outcome = "done"; done = true; }
                    }
                }
                catch (Exception e)
                {
                    FailClosed(e, "in the title slot scan");
                    outcome = "stopped: RT failed closed (logged)";
                    break;
                }
                var ms = slotScanWatch.Elapsed.TotalMilliseconds;
                scanMs += ms;
                if (ms > worstMs) worstMs = ms;
                frames++;
                if (done)
                {
                    SlotScanDone = true;
                    break;
                }
                if (Time.realtimeSinceStartup - from > cap)
                {
                    outcome = "stopped at its " + cap.ToString("0") + " s cap with " + chunksLeft + " chunks still scanning and "
                        + (blasLeft < 0 ? "the BLASes not checked" : blasLeft + " BLAS builds pending") + " (the rest goes on behind the title)";
                    break;
                }
                yield return null;
            }
        }
        finally
        {
            SlotScanRunning = false;
            SlotScanReport = "TITLE SLOT SCAN · " + outcome + " · " + frames + " frames, " + ((Time.realtimeSinceStartup - from) * 1000f).ToString("0")
                + " ms" + (scannedBy >= 0 ? " (every chunk scanned by frame " + scannedBy + ")" : "") + " · " + chunks.Count + " chunks, "
                + (liveCount - instancesFrom) + " instances and " + (meshesUploadedCPU + meshesUploadedGPU - uploadsFrom) + " meshes registered · budget "
                + SlotScanBudgetMs.ToString("0.#") + " ms a frame, the scan's main thread " + scanMs.ToString("0") + " ms in all, its longest frame "
                + worstMs.ToString("0.0") + " ms" + (SlotScanDone ? " · the slot stays registered for Space" : "");
            Debug.Log("[FrontRoomsGlassRT] " + SlotScanReport);
        }
    }

    // Chunks of the traced map whose first scan has not finished.
    static int FirstScansLeft()
    {
        var n = 0;
        foreach (var c in chunks.Values) if (!c.complete && c.root != null) n++;
        return n;
    }

    // Meshes Glass RT holds whose BLAS is not built yet, by the plugin's per-key state (0 not applied yet, 1 pending; 2 built,
    // 3 compacted and -1 failed count as done). Stat.MeshesPending is not used: it is only refreshed by events that build. The
    // key arrays grow once to the registry's size.
    static int BlasNotBuilt()
    {
        var n = meshByKey.Count;
        if (n == 0) return 0;
        if (blasKeys.Length < n)
        {
            blasKeys = new int[Mathf.NextPowerOfTwo(n)];
            blasStates = new int[blasKeys.Length];
        }
        var k = 0;
        foreach (var e in meshByKey.Values) blasKeys[k++] = e.key;
        Native.FRGlassRT_MeshStates(blasKeys, k, blasStates);
        var left = 0;
        for (var i = 0; i < k; i++) if (blasStates[i] == 0 || blasStates[i] == 1) left++;
        return left;
    }
}
#endif
