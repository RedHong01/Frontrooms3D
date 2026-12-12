using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using FrontRooms.Map;
using Unity.Profiling;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

/// <summary>
/// A97 item 7, the shed look (game visual line; structures_assets/lamp_territory/shed_look/design.md 7.3). Edit mode, headless:
///   Unity -batchmode -projectPath <project> -executeMethod FrontRoomsShedLookTests.RunBatch -quit [-shedTestOut dir]
/// Default output: <project>/Verification/shed_look/tests (tests.json, log.txt).
///   S1  the schedule: heads on at the drop + 0.45 s, full at + 0.63 s, off at the relight + 2.0 s over 0.12 s; Reduce Flashing
///       + 0.25 s over 0.5 s and + 2.2 s over 0.5 s; the pilot out while the heads run; one monotonic change per event
///   S2  the footprint's closed-form bounds (FrontRoomsShedPlacement.FootBox) against 720 sampled boundary rays, a sweep of aims
///   S3  the cookie's fit (FrontRoomsShedPlacement.Cookie, FrontRooms/Surface's FRShedCookie) against Cookie_SealedBeamCore_S
///   S4  placement over 6 seeds x 5 x 5 chunks on cache worlds: every circuit that may shed and has a wall to hang on gets a unit
///       (two beams, one, or the heads lit with no beam when no inscribed cone fits: counted apart); every beam's footprint inside
///       its walk rectangle (bounds and 72 boundary rays), every ray's way from the head to the floor crossing only Open edges,
///       pitch <= 75 deg, half-angle >= 6 deg, <= 2 beams a circuit; the heads' share of the lit floor (the map's lamps summed at
///       the pool, tune step) at 11 % at the most lit point of the cores, both heads counted, never over it (unless the intensity
///       cap holds it lower); the same plan twice, on a second world of the same seed 192 m away, and made a slice at a time
///       (Job.Step with a 1 ms budget: the same plan); the plan cost (whole: mean, p99, max; sliced: the longest slice, p99,
///       slices a plan); the plates by the tightened rule beside the build step's rule; the lit floor at the pools by kind
///   S5  the look made as the game makes it (AddComponent): no Unity call in a field initializer (run 1 of the capture, 12-11:
///       new MaterialPropertyBlock() there threw "CreateImpl is not allowed to be called from a MonoBehaviour constructor" and
///       left the lit-beam table null, so Drive threw every frame once a head was lit); its tables made, nothing logged, a tick
///       with no territory clean
///   S6  the beam cone's near-camera fade: FrontRooms/RunB/BeamCone's _NearFade defaults to (0, 0, 0, 0); polish step: the fade
///       lives behind the shader's local keyword _FR_NEAR_FADE (multi_compile_local), off on a new material (the Run! rig's and every
///       other user's: the shader's code from before the fade), on with NearFade on the shed look's material, and the look's
///       A/B switch turns both off together
///   S7  the plan's slices (polish step, after capture run 3's 3.4 ms in edit mode): S4's sliced plans at a 1 ms budget, after the
///       warm-up (the first plans and the look's code warm-up, FrontRoomsShedLook.PrepareCode), the longest slice under 2 ms (p99
///       given); S4's detail times every part of a plan (FrontRoomsShedPlacement.CostTable): the first plan cold (Mono compiling
///       the code as it goes) and the sliced plans after the warm-up, each part's longest stretch now and with the tune step's
///       checks alone
///   Smooth step (12-11, after capture run 4 and the probe of 14:24: every slice of 1.5 ms or more had allocated and held the
///       collector's work; main's S4 worlds, never configured from a profile, allocated 92.8 KB a plan in the map's tier-rule
///       fallbacks, the configured ones 5.2 KB): S4's worlds are made as the game makes its map (FrontRoomsMapWorld.CreateEmbedded:
///       the profile taken, its tier rules among it); its measured sliced plans run as the look runs them (the scratch's Notes off,
///       one plan object reused, the scratch's loops made first)
///   S8  no allocation: Mono's per-thread counter reads 0 in this Unity (the probe), so the bytes are the profiler's "GC Allocated
///       In Frame" counter (checked first on a known 1,000-byte allocation): every measured slice of S4 (Begin with it) 0 bytes, by
///       part where any (CostTable.AllocBytes); a unit's build from the pool (Configure, and its Release) 0 bytes
///   S9  a unit taken from the pool equals a new one: for pairs of plans (two beams, one, heads lit with no beam, a plate or none,
///       the mounts S4 met; desktop and phone tiers) a unit configured for the first, lit and its pilot out, released and given the
///       second, against FrontRoomsShedUnit.Build of the second: every transform (local and world), every renderer (shown, enabled,
///       its shadows, its materials, its block and the lens's emission), no Light, the unit's lens points and aims, its level and
///       pilot; then both lit at 0.7 with the pilot out, then dark again
///   Settle step (12-11, after capture run 5: its play-mode slices allocated 88 bytes a lamp in FrontRoomsTrofferKit.LampsNear,
///       which S4's worlds never reached: they build no chunk, so no lamp is registered and LampsNear returns at once; S8's meter
///       check read this thread's detector before Thread.Start, which allocates on the calling thread):
///   S8  now also: the meter check with the other thread made first and started blocked (this thread's reading after its Start,
///       then the thread let go and joined); and a world built as the map's capture tool builds one (FrontRoomsMapWorld.
///       BuildForCapture: its chunks, colliders and lamps, each registered with FrontRoomsTrofferKit by its kit's Build as the game's
///       chunk build registers it), its circuits planned as the look plans them (after three warm plans), every slice and Begin
///       metered on this thread, and LampsNear queried at every lamp's cell: 0 allocations on this thread (the bar); a lamp moved
///       0.5 m, its next query too
///   S10 a unit on its holders stands where run 5's stood: for every kept plan, desktop and phone tiers, a unit configured in a chunk
///       root (a child of a map root at its chunk's origin, as the map's chunk build makes one) against the same plan built as run 5
///       built it (the cabinet's root the chunk root's own child, then the plan's pose, each yoke and lamp turned as Configure turns
///       them): every part root's, yoke's and lamp's world and local position and rotation, and each lens point, bit for bit
/// ASCII only, no tuples.
/// </summary>
public static class FrontRoomsShedLookTests
{
    static readonly CultureInfo IC = CultureInfo.InvariantCulture;
    static readonly StringBuilder Log = new StringBuilder();
    sealed class Result { public string name; public bool pass; public string detail; }
    static readonly List<Result> Results = new List<Result>();
    static readonly GridCoord[] Steps = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };

    public static void RunBatch()
    {
        var args = Environment.GetCommandLineArgs();
        var outDir = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "shed_look", "tests");
        for (var i = 0; i < args.Length - 1; i++) if (args[i] == "-shedTestOut") outDir = args[i + 1];
        Directory.CreateDirectory(outDir);
        Results.Clear();
        Log.Length = 0;
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        Run("S1 the schedule (normal and Reduce Flashing), the pilot", S1Schedule);
        Run("S2 footprint bounds: closed form = sampled rays", S2Bounds);
        Run("S3 the cookie's fit against Cookie_SealedBeamCore_S", S3Cookie);
        Run("S4 placement: a unit wherever a wall can hold one, inscribed beams, determinism, <= 2 lights", S4Placement);
        Run("S5 the look as the game makes it: its tables made, nothing logged", S5LookConstruct);
        Run("S6 the beam cone's near fade: its keyword off by default, on for the shed look", S6NearFade);
        Run("S7 the plan's slices: the longest under 2 ms after the warm-up (1 ms budget)", S7Slices);
        Run("S8 no allocation: 0 bytes a slice after the warm-up, 0 a build from the pool", S8Alloc);
        Run("S9 a unit from the pool equals a new one, every variant", S9Reuse);
        Run("S10 a unit on its holders stands where run 5's stood, bit for bit", S10Holders);
        var json = new StringBuilder("{\n \"results\": [\n");
        var passed = 0;
        for (var i = 0; i < Results.Count; i++)
        {
            if (Results[i].pass) passed++;
            json.Append("  {\"name\": ").Append(Q(Results[i].name)).Append(", \"pass\": ").Append(Results[i].pass ? "true" : "false")
                .Append(", \"detail\": ").Append(Q(Results[i].detail)).Append(i < Results.Count - 1 ? "},\n" : "}\n");
        }
        json.Append(" ],\n \"passed\": ").Append(passed).Append(",\n \"failed\": ").Append(Results.Count - passed).Append("\n}\n");
        File.WriteAllText(Path.Combine(outDir, "tests.json"), json.ToString());
        File.WriteAllText(Path.Combine(outDir, "log.txt"), Log.ToString());
        Debug.Log("[ShedLookTests] DONE " + passed + "/" + Results.Count + " passed -> " + outDir);
    }

    static void Run(string name, Func<string> test)
    {
        string detail;
        bool pass;
        try
        {
            detail = test();
            pass = !detail.StartsWith("FAIL", StringComparison.Ordinal);
        }
        catch (Exception e)
        {
            pass = false;
            detail = "FAIL exception " + e.GetType().Name + ": " + e.Message + " " + e.StackTrace;
        }
        Results.Add(new Result { name = name, pass = pass, detail = detail });
        Log.AppendLine((pass ? "PASS " : "FAIL ") + name + " :: " + detail);
        Debug.Log("[ShedLookTests] " + (pass ? "PASS " : "FAIL ") + name + " :: " + detail);
    }

    static string Q(string s) => "\"" + (s ?? "").Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", " ") + "\"";
    static string F(float v) => v.ToString("0.000", IC);

    // ------------------------------------------------------------------ S1
    static string S1Schedule()
    {
        var fails = new List<string>();
        var lines = new List<string>();
        foreach (var reduced in new[] { false, true })
        {
            var onDelay = reduced ? FrontRoomsShedLook.ReducedOnDelay : FrontRoomsShedLook.OnDelay;
            var rise = reduced ? FrontRoomsShedLook.ReducedRise : FrontRoomsShedLook.OnRise;
            var offDelay = reduced ? FrontRoomsShedLook.ReducedOffDelay : FrontRoomsShedLook.OffDelay;
            var fall = reduced ? FrontRoomsShedLook.ReducedFall : FrontRoomsShedLook.OffFall;
            bool pilot;
            var tag = reduced ? "RF" : "normal";
            if (FrontRoomsShedLook.Level(onDelay - .01f, false, 0f, reduced, out pilot) != 0f || !pilot) fails.Add(tag + " before on");
            if (FrontRoomsShedLook.Level(onDelay + .01f, false, 0f, reduced, out pilot) <= 0f || pilot) fails.Add(tag + " on");
            if (Mathf.Abs(FrontRoomsShedLook.Level(onDelay + rise, false, 0f, reduced, out pilot) - 1f) > 1e-5f) fails.Add(tag + " full");
            if (Mathf.Abs(FrontRoomsShedLook.Level(30f, true, offDelay - .01f, reduced, out pilot) - 1f) > 1e-5f || pilot) fails.Add(tag + " held to the relight's end");
            if (FrontRoomsShedLook.Level(30f, true, offDelay + fall + .001f, reduced, out pilot) != 0f || !pilot) fails.Add(tag + " off");
            // one monotonic change per event: up then down, 1 ms steps
            var last = 0f;
            var turns = 0;
            var dir = 0;
            for (var t = 0f; t < 6f; t += .001f)
            {
                var relitAt = 3f;
                var l = FrontRoomsShedLook.Level(t, t >= relitAt, t - relitAt, reduced, out pilot);
                var d = l > last + 1e-6f ? 1 : l < last - 1e-6f ? -1 : 0;
                if (d != 0 && d != dir) { turns++; dir = d; }
                last = l;
            }
            if (turns != 2) fails.Add(tag + " " + turns + " monotonic runs (want 2)");
            lines.Add(tag + ": on " + F(onDelay) + " s, full " + F(onDelay + rise) + " s, off " + F(offDelay) + "-" + F(offDelay + fall) + " s after the relight, runs " + turns);
        }
        return (fails.Count == 0 ? "" : "FAIL " + string.Join(", ", fails) + " | ") + string.Join(" | ", lines);
    }

    // ------------------------------------------------------------------ S2
    static string S2Bounds()
    {
        var worst = 0f;
        var cases = 0;
        for (var pitch = 20f; pitch <= 70f; pitch += 10f)
        for (var yaw = -60f; yaw <= 60f; yaw += 30f)
        for (var a = 4f; a < pitch - 1f && a <= 40f; a += 6f)
        {
            FrontRoomsShedPlacement.Basis(yaw, pitch, out var f, out var u, out var v);
            var apex = new Vector3(.3f, 2.6f, -.4f);
            var rad = a * Mathf.Deg2Rad;
            if (!FrontRoomsShedPlacement.FootBox(apex, apex.y, f, u, v, rad, out var box)) continue;
            float x0 = float.MaxValue, x1 = float.MinValue, z0 = float.MaxValue, z1 = float.MinValue;
            for (var i = 0; i < 720; i++)
            {
                var ph = i * Mathf.PI * 2f / 720f;
                var d = Mathf.Cos(rad) * f + Mathf.Sin(rad) * (Mathf.Cos(ph) * u + Mathf.Sin(ph) * v);
                var t = apex.y / -d.y;
                var q = apex + d * t;
                x0 = Mathf.Min(x0, q.x); x1 = Mathf.Max(x1, q.x); z0 = Mathf.Min(z0, q.z); z1 = Mathf.Max(z1, q.z);
            }
            var e = Mathf.Max(Mathf.Max(Mathf.Abs(x0 - box.x), Mathf.Abs(x1 - box.y)), Mathf.Max(Mathf.Abs(z0 - box.z), Mathf.Abs(z1 - box.w)));
            // relative to the footprint's size (the sampled rays fall short of the true extreme by up to 1 - cos(pi / 720))
            var size = Mathf.Max(x1 - x0, z1 - z0);
            worst = Mathf.Max(worst, e / Mathf.Max(size, .01f));
            cases++;
        }
        var detail = cases + " aims, worst bound error " + (worst * 100f).ToString("0.000", IC) + " % of the footprint";
        return (cases > 20 && worst < .002f ? "" : "FAIL ") + detail;
    }

    // ------------------------------------------------------------------ S3
    static string S3Cookie()
    {
        var tex = Resources.Load<Texture2D>(FrontRoomsShedLook.CookiePath);
        if (tex == null) return "FAIL no " + FrontRoomsShedLook.CookiePath;
        var path = AssetDatabase.GetAssetPath(tex);
        var copy = new Texture2D(2, 2, TextureFormat.RGBA32, false, true);
        if (!copy.LoadImage(File.ReadAllBytes(Path.Combine(Directory.GetParent(Application.dataPath).FullName, path)))) return "FAIL cannot read " + path;
        float worstU = 0f, worstV = 0f, centre = 0f;
        for (var i = 0; i <= 20; i++)
        {
            var r = i / 20f;
            var su = copy.GetPixelBilinear(.5f + .5f * r * .999f, .5f).r;
            var sv = copy.GetPixelBilinear(.5f, .5f + .5f * r * .999f).r;
            worstU = Mathf.Max(worstU, Mathf.Abs(su - FrontRoomsShedPlacement.Cookie(r, 0f)));
            worstV = Mathf.Max(worstV, Mathf.Abs(sv - FrontRoomsShedPlacement.Cookie(0f, r)));
            if (i == 0) centre = Mathf.Abs(su - FrontRoomsShedPlacement.Cookie(0f, 0f));
        }
        UnityEngine.Object.DestroyImmediate(copy);
        var detail = "worst |fit - texture| across " + F(worstU) + ", along " + F(worstV) + ", centre " + F(centre) + " (linear, 21 radii)";
        return (worstU < .15f && worstV < .2f && centre < .03f ? "" : "FAIL ") + detail;
    }

    // ------------------------------------------------------------------ S4
    // A cache world configured from the profile as the game makes its map (CreateEmbedded: TakeProfile, its tier rules among it; in
    // edit mode no Awake runs), its cache set as main's S4 set it.
    static FrontRoomsMapWorld CacheWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, int seed, float x, string name)
    {
        var root = new GameObject(name) { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        root.transform.position = new Vector3(x, 0f, 0f);
        var w = FrontRoomsMapWorld.CreateEmbedded(root.transform, profile, seed);
        var cache = new FrontRoomsMapCache(profile.Generation(seed), profile.ModuleData());
        typeof(FrontRoomsMapWorld).GetProperty("Cache").GetSetMethod(true).Invoke(w, new object[] { cache });
        return w;
    }

    static string S4Placement()
    {
        const int Rings = 2;
        var roots = new List<GameObject>();
        var profile = FrontRoomsLevelProfiles.Resolve();
        int[] seeds = { 20261001, 516574485, 2554, 20388, 7, 42 };
        int circuits = 0, sheddable = 0, units = 0, plates = 0, beams = 0, none = 0, outside = 0, rayBad = 0, wallBad = 0, pitchBad = 0, angleBad = 0, peakBad = 0, againBad = 0, secondBad = 0, capped = 0;
        int two = 0, one = 0, headsOnly = 0, relaxed = 0, noWall = 0, noUnitWithWall = 0, headsOnlyBad = 0;
        int oldRulePlates = 0, slicedBad = 0, prunedSum = 0, evaluatedSum = 0, shareOver = 0, litLampsSum = 0;
        var kinds = new Dictionary<string, int>();
        var bad = new List<string>();
        var reasons = new Dictionary<string, int>();
        var keys = new List<FrontRoomsLampCircuits.Key>();
        var cells = new List<GridCoord>();
        var scratchCells = new List<GridCoord>();
        var s1 = new FrontRoomsShedPlacement.Scratch();
        var s2 = new FrontRoomsShedPlacement.Scratch();
        // the measured sliced plans run as the look runs them: no notes, one plan object reused, the loops made by the warm-up
        var s3 = new FrontRoomsShedPlacement.Scratch { Notes = false };
        var slicedPlan = new FrontRoomsShedPlacement.Plan();
        // S8's meter (the profiler's frame counter: edit mode has no frame, so it only grows here), and this thread's own allocations
        // (the GC.Alloc marker recorded on this thread only: the counter counts every thread's, rerun of 12-11 15:2x)
        FrontRoomsShedLook.MakeMetersForTools();
        MakeThreadAlloc();
        var partsBefore = new long[FrontRoomsShedPlacement.PartCount];
        sliceBytes.Clear();
        sliceOwn.Clear();
        allocDetail.Clear();
        beginBytesMax = 0;
        beginOwnMax = 0;
        variants.Clear();
        // the cost by part (polish step): the first plan cold (whole), and every sliced plan after the warm-up
        var coldCost = new FrontRoomsShedPlacement.CostTable();
        var slicedCost = new FrontRoomsShedPlacement.CostTable();
        var coldMs = 0f;
        var prepareMs = 0f;
        var prepared = 0;
        sliceAll.Clear();
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var plans = 0;
        // the plan cost: each circuit's first (whole) plan, and the same plan made a slice at a time; the first few warm the JIT
        var planMs = new List<float>();
        var sliceMs = new List<float>();
        var slicesPer = new List<float>();
        var warm = 0;
        // the lit floor at the pools (luminance) by kind, and the new intensity over the zone table's (run 2's)
        var litByKind = new Dictionary<string, List<float>>();
        var newOverOld = new List<float>();
        try
        {
            foreach (var seed in seeds)
            {
                var a = CacheWorld(roots, profile, seed, 0f, "SHED LOOK TEST " + seed);
                var b = CacheWorld(roots, profile, seed, ModuleUnits.WorldPeriod, "SHED LOOK TEST (second) " + seed);
                var ca = new FrontRoomsLampCircuits(a);
                var cb = new FrontRoomsLampCircuits(b);
                for (var cy = -Rings; cy <= Rings; cy++)
                for (var cx = -Rings; cx <= Rings; cx++)
                {
                    var chunk = new GridCoord(cx, cy);
                    a.Cache.Get(chunk);
                    b.Cache.Get(chunk);
                    var o = MapGrid.ChunkOrigin(chunk);
                    keys.Clear();
                    for (var j = 0; j < MapGrid.ChunkCells; j++)
                    for (var i = 0; i < MapGrid.ChunkCells; i++)
                    {
                        var k = ca.CircuitOf(new GridCoord(o.x + i, o.y + j));
                        if (k.Valid && !keys.Contains(k)) keys.Add(k);
                    }
                    foreach (var key in keys)
                    {
                        circuits++;
                        if (!FrontRoomsShedPlacement.Sheddable(a, ca, key, cells, scratchCells)) continue;
                        sheddable++;
                        var tag = "seed " + seed + " " + key;
                        // the first plan cold, timed by part (Mono compiles the code as it runs); then the look's code warm-up
                        s1.Cost = plans == 0 ? coldCost : null;
                        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
                        var p = FrontRoomsShedPlacement.Make(a, ca, key, s1);
                        var wholeMs = (float)((System.Diagnostics.Stopwatch.GetTimestamp() - t0) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
                        s1.Cost = null;
                        if (plans == 0)
                        {
                            coldMs = wholeMs;
                            var tp = System.Diagnostics.Stopwatch.GetTimestamp();
                            prepared = FrontRoomsShedLook.PrepareCode();
                            s3.Prepare();
                            prepareMs = (float)((System.Diagnostics.Stopwatch.GetTimestamp() - tp) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
                            // the timed plans start from a collected heap (this loop has no frame for the incremental collector)
                            GC.Collect();
                        }
                        plans++;
                        // the same plan, a slice at a time (1 ms budget) into the reused plan; timed by part and metered after the warm-up
                        var measured = warm++ >= 3;
                        s3.Cost = measured ? slicedCost : null;
                        FrontRoomsShedPlacement.CostTable.AllocMeterForTools = measured ? FrontRoomsShedLook.AllocNowForTools : (Func<long>)null;
                        var bb0 = FrontRoomsShedLook.AllocNowForTools();
                        var bo0 = ThreadAllocNs();
                        var job = FrontRoomsShedPlacement.Begin(a, ca, key, s3, slicedPlan);
                        var bo1 = ThreadAllocNs();
                        var bb1 = FrontRoomsShedLook.AllocNowForTools();
                        if (measured && bb1 - bb0 > beginBytesMax) beginBytesMax = bb1 - bb0;
                        if (measured && bo1 - bo0 > beginOwnMax) beginOwnMax = bo1 - bo0;
                        var sliceNo = 0;
                        while (true)
                        {
                            if (measured) Array.Copy(slicedCost.AllocBytes, partsBefore, FrontRoomsShedPlacement.PartCount);
                            var x0 = FrontRoomsShedLook.AllocNowForTools();
                            var th0 = ThreadAllocNs();
                            var more = job.Step(1f);
                            var th1 = ThreadAllocNs();
                            var x1 = FrontRoomsShedLook.AllocNowForTools();
                            if (measured)
                            {
                                sliceAll.Add(job.LastSliceMs);
                                sliceBytes.Add(x1 - x0);
                                sliceOwn.Add(th1 - th0);
                                if ((x1 - x0 > 0 || th1 - th0 > 0) && allocDetail.Count < 16)
                                {
                                    var grew = new StringBuilder();
                                    for (var pi = 0; pi < FrontRoomsShedPlacement.PartCount; pi++)
                                        if (slicedCost.AllocBytes[pi] > partsBefore[pi]) grew.Append(((FrontRoomsShedPlacement.Part)pi).ToString()).Append(' ').Append(slicedCost.AllocBytes[pi] - partsBefore[pi]).Append(" B ");
                                    allocDetail.Add(tag + " slice " + sliceNo + " (" + F(job.LastSliceMs) + " ms): " + (x1 - x0) + " B on the counter, this thread's GC.Alloc " + (th1 - th0) + " ns; parts " + grew.ToString().Trim());
                                }
                            }
                            sliceNo++;
                            if (!more) break;
                        }
                        s3.Cost = null;
                        FrontRoomsShedPlacement.CostTable.AllocMeterForTools = null;
                        if (measured)
                        {
                            planMs.Add(wholeMs);
                            sliceMs.Add(job.MaxSliceMs);
                            slicesPer.Add(job.Slices);
                        }
                        if (!Same(job.plan, p, Vector3.zero) || job.plan.ok != p.ok || job.plan.outcome != p.outcome) { slicedBad++; if (bad.Count < 8) bad.Add(tag + ": the sliced plan differs"); }
                        Keep(p);
                        if (!p.ok)
                        {
                            none++;
                            // no wall face at all: nothing to hang on (a pass); any other reason with a wall there: a fail
                            if (p.note == "no mount: no wall face") noWall++;
                            else { noUnitWithWall++; if (bad.Count < 8) bad.Add(tag + ": no unit (" + p.note + ")"); }
                            var why = p.note.Length > 40 ? p.note.Substring(0, 40) : p.note;
                            int n0;
                            reasons.TryGetValue(why, out n0);
                            reasons[why] = n0 + 1;
                            continue;
                        }
                        units++;
                        if (p.hasPlate) plates++;
                        if (p.plateByOldRule) oldRulePlates++;
                        prunedSum += p.pruned;
                        evaluatedSum += p.evaluated;
                        litLampsSum += p.litLamps;
                        if (p.headsOnly)
                        {
                            headsOnly++;
                            if (p.beamCount != 0 || p.heads != 2 || p.hasPlate || p.note.IndexOf("heads lit, no beam", StringComparison.Ordinal) < 0)
                            {
                                headsOnlyBad++;
                                if (bad.Count < 8) bad.Add(tag + ": heads-only plan malformed (" + p.beamCount + " beams, " + p.heads + " heads, note " + p.note + ")");
                            }
                        }
                        else if (p.beamCount == 2) two++;
                        else if (p.beamCount == 1) one++;
                        if (p.relaxed) relaxed++;
                        var kind = p.unit.kind.ToString();
                        int nk;
                        kinds.TryGetValue(kind, out nk);
                        kinds[kind] = nk + 1;
                        beams += p.beamCount;
                        if (p.beamCount > 2) { if (bad.Count < 8) bad.Add(tag + ": " + p.beamCount + " beams"); }
                        for (var bi = 0; bi < p.beamCount; bi++)
                        {
                            var beam = p.beams[bi];
                            if (beam.pitch > FrontRoomsShedPlacement.PitchCap + 1e-3f) pitchBad++;
                            if (beam.halfAngle < FrontRoomsShedPlacement.MinHalfAngle - 1e-3f) angleBad++;
                            var fp = beam.footprint;
                            if (fp.x < beam.rect.xMin - 1e-3f || fp.y > beam.rect.xMax + 1e-3f || fp.z < beam.rect.yMin - 1e-3f || fp.w > beam.rect.yMax + 1e-3f)
                            {
                                outside++;
                                if (bad.Count < 8) bad.Add(tag + " beam " + bi + ": footprint outside its rectangle");
                            }
                            var aRad = beam.halfAngle * Mathf.Deg2Rad;
                            for (var r = 0; r < 72; r++)
                            {
                                var ph = r * Mathf.PI * 2f / 72f;
                                var d = Mathf.Cos(aRad) * beam.forward + Mathf.Sin(aRad) * (Mathf.Cos(ph) * beam.right + Mathf.Sin(ph) * beam.up);
                                if (d.y >= -1e-4f) { rayBad++; break; }
                                var q = beam.apex + d * ((beam.apex.y - beam.floorY) / -d.y);
                                if (q.x < beam.rect.xMin - 1e-3f || q.x > beam.rect.xMax + 1e-3f || q.z < beam.rect.yMin - 1e-3f || q.z > beam.rect.yMax + 1e-3f)
                                {
                                    rayBad++;
                                    if (bad.Count < 8) bad.Add(tag + " beam " + bi + ": a ray lands outside");
                                    break;
                                }
                                if (!OpenWay(a, beam.apex, q))
                                {
                                    wallBad++;
                                    if (bad.Count < 8) bad.Add(tag + " beam " + bi + ": a ray crosses a wall line");
                                    break;
                                }
                            }
                            // the heads' share of the lit floor at the core's most lit point: never over 11 %
                            if (beam.share > FrontRoomsShedPlacement.PoolPeak + .002f) { shareOver++; if (bad.Count < 8) bad.Add(tag + " beam " + bi + ": share " + F(beam.share)); }
                            var kindKey = (beam.widthCells >= 2 ? "room " : "corridor ") + a.ZoneOf(a.CellOf(beam.apex)).theme + "/" + a.ZoneOf(a.CellOf(beam.apex)).height;
                            List<float> litList;
                            if (!litByKind.TryGetValue(kindKey, out litList)) { litList = new List<float>(); litByKind[kindKey] = litList; }
                            litList.Add(beam.normal);
                            if (beam.legacyIntensity > 1e-4f) newOverOld.Add(beam.intensity / beam.legacyIntensity);
                        }
                        // the most lit core point at 11 % (both heads counted) unless the intensity cap holds a beam lower
                        if (p.beamCount > 0)
                        {
                            var maxShare = 0f;
                            var anyCapped = false;
                            for (var bi = 0; bi < p.beamCount; bi++)
                            {
                                maxShare = Mathf.Max(maxShare, p.beams[bi].share);
                                if (p.beams[bi].intensity >= FrontRoomsShedPlacement.MaxIntensity - 1e-3f) anyCapped = true;
                            }
                            if (anyCapped) capped++;
                            else if (Mathf.Abs(maxShare - FrontRoomsShedPlacement.PoolPeak) > .002f) { peakBad++; if (bad.Count < 8) bad.Add(tag + ": core peak " + F(maxShare)); }
                        }
                        // the same plan again, and on the second world (its own offset)
                        var again = FrontRoomsShedPlacement.Make(a, ca, key, s2);
                        if (!Same(p, again, Vector3.zero)) { againBad++; if (bad.Count < 8) bad.Add(tag + ": a second plan differs"); }
                        var other = FrontRoomsShedPlacement.Make(b, cb, key, s2);
                        if (!Same(p, other, new Vector3(ModuleUnits.WorldPeriod, 0f, 0f))) { secondBad++; if (bad.Count < 8) bad.Add(tag + ": the second world's plan differs"); }
                    }
                }
            }
        }
        finally
        {
            foreach (var r in roots) if (r != null) UnityEngine.Object.DestroyImmediate(r);
        }
        var ms = plans > 0 ? (float)watch.Elapsed.TotalMilliseconds / (plans * 4f) : 0f;
        var kindText = new StringBuilder();
        foreach (var kv in kinds) kindText.Append(kv.Key).Append(' ').Append(kv.Value).Append(", ");
        var reasonText = new StringBuilder();
        foreach (var kv in reasons) reasonText.Append(kv.Key).Append(" x").Append(kv.Value).Append("; ");
        var litText = new StringBuilder();
        foreach (var kv in litByKind)
            litText.Append(kv.Key).Append(" median ").Append(F(Quant(kv.Value, .5f))).Append(" (").Append(F(Quant(kv.Value, .1f))).Append("-").Append(F(Quant(kv.Value, .9f))).Append(", n ").Append(kv.Value.Count).Append("); ");
        sliceMaxMs = Quant(sliceAll, 1f);
        sliceP99Ms = Quant(sliceAll, .99f);
        sliceCount = sliceAll.Count;
        slicesOver2 = 0;
        slicesOver15 = 0;
        foreach (var v in sliceAll) { if (v >= 2f) slicesOver2++; if (v >= 1.5f) slicesOver15++; }
        var costText = "plan cost (after " + Mathf.Min(warm, 3) + " warm-up plans and the code warm-up), whole: mean " + F(Mean(planMs)) + " ms, p99 " + F(Quant(planMs, .99f)) + ", max " + F(Quant(planMs, 1f))
            + "; sliced at 1 ms: longest slice " + F(Quant(sliceMs, 1f)) + " ms (every slice: p99 " + F(sliceP99Ms) + ", p50 " + F(Quant(sliceAll, .5f)) + ", n " + sliceCount + ", at or over 1.5 ms " + slicesOver15 + ", at or over 2 ms " + slicesOver2
            + "; mean of the plans' longest " + F(Mean(sliceMs)) + "), slices a plan mean " + F(Mean(slicesPer))
            + ", max " + Quant(slicesPer, 1f).ToString("0", IC) + "; candidates skipped by the exact bound " + prunedSum + " of " + (prunedSum + evaluatedSum)
            + "; FIRST PLAN COLD (whole, " + F(coldMs) + " ms): " + PartsText(coldCost, false) + "; the look's code warm-up after it " + F(prepareMs) + " ms (" + prepared + " methods), then one GC.Collect"
            + "; SLICED PLANS BY PART (longest stretch between two checks now / with the tune step's checks alone, ms): " + PartsText(slicedCost, true) + "; " + BinsText(slicedCost);
        partsSliced = PartsText(slicedCost, true) + "; " + BinsText(slicedCost);
        allocParts = AllocText(slicedCost);
        loopsMade = s3.LoopsMade;
        var detail = seeds.Length + " seeds x " + (2 * Rings + 1) * (2 * Rings + 1) + " chunks: " + circuits + " circuits, " + sheddable + " may shed, " + units + " units (two beams " + two + ", one beam " + one
            + ", heads lit with no beam " + headsOnly + ", head A from the steeper wider grid " + relaxed + "; mounts " + kindText + "plates " + plates + " (the build step's rule here: " + oldRulePlates + ")), " + none + " none (no wall face " + noWall
            + ", a wall but no unit " + noUnitWithWall + ") [" + reasonText + "], " + beams + " beams; footprint outside " + outside + ", rays outside " + rayBad + ", rays across a wall " + wallBad + ", pitch > 75 " + pitchBad
            + ", half-angle < 6 " + angleBad + ", core peak off 11 % " + peakBad + " (capped " + capped + "), a beam's share over 11 % " + shareOver + ", heads-only malformed " + headsOnlyBad + ", second plan differs " + againBad
            + ", second world differs " + secondBad + ", sliced plan differs " + slicedBad + "; lit floor at the pools' peak (luminance, " + F(units > 0 ? litLampsSum / (float)units : 0f) + " lamps a plan): " + litText
            + "intensity / the zone table's (run 2's) median " + F(Quant(newOverOld, .5f)) + " (" + F(Quant(newOverOld, .1f)) + "-" + F(Quant(newOverOld, .9f)) + "); " + costText + "; " + F(ms) + " ms a plan over the whole test"
            + (bad.Count > 0 ? " | " + string.Join(" | ", bad) : "");
        var ok = sheddable > 0 && noUnitWithWall == 0 && units + noWall == sheddable && outside == 0 && rayBad == 0 && wallBad == 0 && pitchBad == 0 && angleBad == 0 && peakBad == 0
            && shareOver == 0 && headsOnlyBad == 0 && againBad == 0 && secondBad == 0 && slicedBad == 0 && beams <= 2 * units;
        return (ok ? "" : "FAIL ") + detail;
    }

    static float Mean(List<float> v)
    {
        if (v.Count == 0) return float.NaN;
        var s = 0.0;
        foreach (var x in v) s += x;
        return (float)(s / v.Count);
    }

    static float Quant(List<float> v, float q)
    {
        if (v.Count == 0) return float.NaN;
        var c = new List<float>(v);
        c.Sort();
        return c[Mathf.Clamp(Mathf.RoundToInt(q * (c.Count - 1)), 0, c.Count - 1)];
    }

    // every slice of S4's measured sliced plans, and what S7 reads of them
    static readonly List<float> sliceAll = new List<float>();
    static float sliceMaxMs = float.NaN, sliceP99Ms = float.NaN;
    static int sliceCount, slicesOver2, slicesOver15;
    static string partsSliced = "";

    // A cost table's parts: the longest stretch (and with the tune step's checks alone when tune), the sum, the stretches.
    static string PartsText(FrontRoomsShedPlacement.CostTable t, bool tune)
    {
        var sb = new StringBuilder();
        for (var i = 0; i < FrontRoomsShedPlacement.PartCount; i++)
        {
            if (t.Stretches[i] == 0) continue;
            if (sb.Length > 0) sb.Append(", ");
            sb.Append(((FrontRoomsShedPlacement.Part)i).ToString()).Append(' ').Append(F(t.MaxMs[i]));
            if (tune) sb.Append(" / ").Append(F(t.TuneMaxMs[i]));
            sb.Append(" (sum ").Append(((float)t.SumMs[i]).ToString("0.0", IC)).Append(", n ").Append(t.Stretches[i]).Append(')');
        }
        return sb.ToString();
    }

    // A cost table's stretches by length: how many at or over 0.5 ms and 1 ms (a lone long one: the machine, not the code).
    static string BinsText(FrontRoomsShedPlacement.CostTable t)
    {
        int total = 0, over05 = 0, over1 = 0;
        for (var i = 0; i < t.Bins.Length; i++)
        {
            total += t.Bins[i];
            if (i * FrontRoomsShedPlacement.CostTable.BinMs >= .5f - 1e-4f) over05 += t.Bins[i];
            if (i * FrontRoomsShedPlacement.CostTable.BinMs >= 1f - 1e-4f) over1 += t.Bins[i];
        }
        return "stretches " + total + ", at or over 0.5 ms " + over05 + ", at or over 1 ms " + over1;
    }

    // ------------------------------------------------------------------ S7
    static string S7Slices()
    {
        if (sliceCount == 0) return "FAIL S4 measured no sliced plan";
        var detail = "every slice of S4's sliced plans after the warm-up (" + sliceCount + "): longest " + F(sliceMaxMs) + " ms, p99 " + F(sliceP99Ms) + ", at or over 1.5 ms " + slicesOver15 + ", at or over 2 ms " + slicesOver2
            + " [bar: longest under 2 ms]; by part (longest stretch now / with the tune step's checks alone): " + partsSliced;
        return (sliceMaxMs < 2f ? "" : "FAIL ") + detail;
    }

    // ------------------------------------------------------------------ S8, S9 (smooth step)
    // S4's measured slices' bytes, Begin's largest, the bytes by part, the loops made, and the plans kept for S9 (one of each kind:
    // beams, plate, mount)
    static readonly List<long> sliceBytes = new List<long>();
    static long beginBytesMax;
    static string allocParts = "";
    static int loopsMade;
    static readonly List<FrontRoomsShedPlacement.Plan> variants = new List<FrontRoomsShedPlacement.Plan>();
    static readonly int EmissionId = Shader.PropertyToID("_EmissionColor");

    static void Keep(FrontRoomsShedPlacement.Plan p)
    {
        if (!p.ok || variants.Count >= 12) return;
        foreach (var v in variants)
            if (v.beamCount == p.beamCount && v.hasPlate == p.hasPlate && v.unit.kind == p.unit.kind) return;
        variants.Add(p);
    }

    static string AllocText(FrontRoomsShedPlacement.CostTable t)
    {
        var sb = new StringBuilder();
        for (var i = 0; i < FrontRoomsShedPlacement.PartCount; i++)
        {
            if (t.AllocBytes[i] == 0) continue;
            if (sb.Length > 0) sb.Append(", ");
            sb.Append(((FrontRoomsShedPlacement.Part)i).ToString()).Append(' ').Append(t.AllocBytes[i]).Append(" B");
        }
        return sb.Length > 0 ? sb.ToString() : "none";
    }

    static float Ms(long since) { return (float)((System.Diagnostics.Stopwatch.GetTimestamp() - since) * 1000.0 / System.Diagnostics.Stopwatch.Frequency); }

    // this thread's own allocations: the GC.Alloc marker recorded on this thread only (its samples' time, ns; any is an allocation).
    // Settle step: the look's own recorder (FrontRoomsShedLook.MakeMetersForTools makes it on this thread), never a second one on the
    // same marker (run 6's edit mode had two: this one missed this thread's new byte[1000] while the look's caught it in play)
    static readonly List<long> sliceOwn = new List<long>();
    static readonly List<string> allocDetail = new List<string>();
    static long beginOwnMax;

    static void MakeThreadAlloc() { FrontRoomsShedLook.MakeMetersForTools(); }

    static long ThreadAllocNs() { return FrontRoomsShedLook.MainAllocNsNowForTools(); }

    static string S8Alloc()
    {
        var fails = new List<string>();
        FrontRoomsShedLook.MakeMetersForTools();
        MakeThreadAlloc();
        // the meters, on known allocations first: this thread's 1,000 bytes (the counter and the thread's detector both see it), then
        // another thread's 64 KB while this one waits (the counter sees it, the thread's detector must not). Settle step: the other
        // thread is made and started first, blocked until it is let go (Thread.Start allocates on the calling thread: the rerun of
        // 12-11 15:2x read this thread's detector before Start and caught Start's own allocation, 42 ns); this thread's reading is
        // taken after Start, then the thread is let go (a flag) and joined.
        otherGo = false;
        var other = new System.Threading.Thread(OtherThreadWaitsThenAllocates);
        var m0 = FrontRoomsShedLook.AllocNowForTools();
        var t0 = ThreadAllocNs();
        var junk = new byte[1000];
        var m1 = FrontRoomsShedLook.AllocNowForTools();
        var t1 = ThreadAllocNs();
        GC.KeepAlive(junk);
        other.Start();
        var m2 = FrontRoomsShedLook.AllocNowForTools();
        var t2 = ThreadAllocNs();
        otherGo = true;
        other.Join();
        var m3 = FrontRoomsShedLook.AllocNowForTools();
        var t3 = ThreadAllocNs();
        var counterOwn = m1 - m0 >= 1000 && m1 - m0 <= 1200;
        var detectorOwn = t1 > t0;
        var counterOther = m3 - m2 >= 64 * 1024;
        var detectorOther = t3 == t2;
        if (!counterOwn) fails.Add("the counter read " + (m1 - m0) + " bytes for new byte[1000]: no measure");
        if (!detectorOwn) fails.Add("this thread's detector missed new byte[1000]: no measure");
        if (!detectorOther) fails.Add("this thread's detector saw another thread's allocation (" + (t3 - t2) + " ns)");
        var n = sliceBytes.Count;
        int allocating = 0, own = 0;
        long maxB = 0, sum = 0;
        for (var i = 0; i < n; i++)
        {
            if (i < sliceOwn.Count && sliceOwn[i] > 0) own++;
            var b = sliceBytes[i];
            if (b <= 0) continue;
            allocating++;
            sum += b;
            if (b > maxB) maxB = b;
        }
        if (n == 0) fails.Add("S4 measured no slice");
        if (own > 0) fails.Add(own + " of " + n + " slices allocated on this thread");
        // settle step: a Begin on this thread's detector (the counter counts every thread: run 6's edit mode saw 40 bytes in one Begin
        // with nothing on this thread)
        if (beginOwnMax > 0) fails.Add("a Begin allocated on this thread (" + beginOwnMax + " ns)");
        var lampWorld = LampWorldAlloc(fails);
        var builds = BuildAlloc(fails);
        var probes = EditorCallProbes(fails);
        var detail = "meters: the counter (\"GC Allocated In Frame\") read " + (m1 - m0) + " bytes for this thread's new byte[1000] and " + (m3 - m2) + " for another thread's 64 x 1 KB (" + (counterOther ? "it counts every thread" : "it counts this thread only")
            + "); this thread's detector (GC.Alloc on this thread) " + (t1 - t0) + " ns for its own, " + (t3 - t2) + " ns for the other thread's (read after its Start); S4's measured sliced plans after the warm-up: " + n + " slices, ALLOCATING ON THIS THREAD " + own
            + ", on the counter (any thread) " + allocating + " (" + sum + " bytes, the largest " + maxB + "), Begin's largest on this thread " + beginOwnMax + " ns (on the counter " + beginBytesMax + " bytes); by part (the counter): " + allocParts + "; the scratch's loops made " + loopsMade + " time(s); "
            + (allocDetail.Count > 0 ? "the slices the counter or the detector saw: " + string.Join(" | ", allocDetail.ToArray()) + "; " : "") + "LAMP WORLD: " + lampWorld + "; " + builds + "; " + probes;
        return (fails.Count == 0 ? "" : "FAIL " + string.Join(", ", fails) + " | ") + detail;
    }

    // A world built as the map's capture tool builds one (FrontRoomsMapWorld.BuildForCapture: its chunks, colliders and lamps; each
    // lamp registered with FrontRoomsTrofferKit by its kit's Build, FrontRoomsTrofferKit.Build or FrontRoomsLampKit's, as the game's
    // chunk build registers it), its circuits planned as the look plans them (the scratch's Notes off, one plan reused, the loops made,
    // the code compiled; three warm plans first), every slice and Begin metered on this thread; then LampsNear at every lamp's cell
    // (the per-lamp path inside); this thread's allocations must be 0 throughout.
    static string LampWorldAlloc(List<string> fails)
    {
        var roots = new List<GameObject>();
        try
        {
            var profile = FrontRoomsLevelProfiles.Resolve();
            var root = new GameObject("SHED S8 LAMP WORLD") { hideFlags = HideFlags.DontSave };
            roots.Add(root);
            root.transform.position = new Vector3(5f * ModuleUnits.WorldPeriod, 0f, -29f * ModuleUnits.WorldPeriod);
            var world = root.AddComponent<FrontRoomsMapWorld>();
            world.Profile = profile;
            var lamps0 = FrontRoomsTrofferKit.LiveCount;
            var tb = System.Diagnostics.Stopwatch.GetTimestamp();
            world.BuildForCapture();
            Physics.SyncTransforms();
            var buildMs = Ms(tb);
            var lamps = FrontRoomsTrofferKit.LiveCount - lamps0;
            if (lamps <= 0) fails.Add("the lamp world registered no lamp");
            var circuits = new FrontRoomsLampCircuits(world);
            var keys = new List<FrontRoomsLampCircuits.Key>();
            var lampCells = new List<Vector3>();
            var centre = MapGrid.ChunkOf(world.CellOf(world.Player != null ? world.Player.position : root.transform.position));
            var r = world.BuildRadius;
            for (var cy = centre.y - r; cy <= centre.y + r; cy++)
            for (var cx = centre.x - r; cx <= centre.x + r; cx++)
            {
                var chunk = new GridCoord(cx, cy);
                if (world.ChunkRoot(chunk) == null) continue;
                var o = MapGrid.ChunkOrigin(chunk);
                for (var j = 0; j < MapGrid.ChunkCells; j++)
                for (var i = 0; i < MapGrid.ChunkCells; i++)
                {
                    var cell = new GridCoord(o.x + i, o.y + j);
                    var k = circuits.CircuitOf(cell);
                    if (k.Valid && !keys.Contains(k)) keys.Add(k);
                    if (FrontRoomsShedPlacement.LevelOf(world.LampModeOf(cell)) > 0f) lampCells.Add(world.CellCenter(cell));
                }
            }
            FrontRoomsShedLook.PrepareCode();
            var s = new FrontRoomsShedPlacement.Scratch { Notes = false };
            s.Prepare();
            var plan = new FrontRoomsShedPlacement.Plan();
            var cells = new List<GridCoord>();
            var scratchCells = new List<GridCoord>();
            int plans = 0, measuredPlans = 0, slices = 0, ownSlices = 0, counterSlices = 0, units = 0, ownBegins = 0;
            long counterBytes = 0, ownNs = 0;
            var first = new StringBuilder();
            foreach (var key in keys)
            {
                if (!FrontRoomsShedPlacement.Sheddable(world, circuits, key, cells, scratchCells)) continue;
                var measured = plans++ >= 3;
                var b0 = FrontRoomsShedLook.AllocNowForTools();
                var o0 = ThreadAllocNs();
                var job = FrontRoomsShedPlacement.Begin(world, circuits, key, s, plan);
                var o1 = ThreadAllocNs();
                if (measured && o1 - o0 > 0) { ownBegins++; if (first.Length < 600) first.Append(key).Append(" Begin ").Append(o1 - o0).Append(" ns; "); }
                var sliceNo = 0;
                while (true)
                {
                    var x0 = FrontRoomsShedLook.AllocNowForTools();
                    var th0 = ThreadAllocNs();
                    var more = job.Step(1f);
                    var th1 = ThreadAllocNs();
                    var x1 = FrontRoomsShedLook.AllocNowForTools();
                    if (measured)
                    {
                        slices++;
                        if (th1 - th0 > 0) { ownSlices++; ownNs += th1 - th0; if (first.Length < 600) first.Append(key).Append(" slice ").Append(sliceNo).Append(' ').Append(th1 - th0).Append(" ns, ").Append(x1 - x0).Append(" B on the counter; "); }
                        if (x1 - x0 > 0) { counterSlices++; counterBytes += x1 - x0; }
                    }
                    sliceNo++;
                    if (!more) break;
                }
                if (measured) measuredPlans++;
                if (job.plan.ok) units++;
                GC.KeepAlive(b0);
            }
            // LampsNear itself at every lamp's cell, as a mount search asks (2 m)
            var into = new FrontRoomsTrofferKit.LiveLamp[24];
            foreach (var p in lampCells) FrontRoomsTrofferKit.LampsNear(p, FrontRoomsShedPlacement.LampReach, into);
            var q0 = ThreadAllocNs();
            var qb0 = FrontRoomsShedLook.AllocNowForTools();
            long found = 0;
            foreach (var p in lampCells) found += FrontRoomsTrofferKit.LampsNear(p, FrontRoomsShedPlacement.LampReach, into);
            var q1 = ThreadAllocNs();
            var qb1 = FrontRoomsShedLook.AllocNowForTools();
            if (measuredPlans == 0) fails.Add("the lamp world measured no plan");
            if (ownSlices > 0) fails.Add("the lamp world: " + ownSlices + " of " + slices + " slices allocated on this thread");
            if (ownBegins > 0) fails.Add("the lamp world: " + ownBegins + " Begins allocated on this thread");
            if (found == 0) fails.Add("LampsNear found no lamp at the lamps' cells");
            if (q1 - q0 > 0) fails.Add("LampsNear at the lamps' cells allocated on this thread (" + (q1 - q0) + " ns)");
            return "a world built by BuildForCapture in " + F(buildMs) + " ms (" + world.BuiltChunkCount + " chunks, " + lamps + " lamps registered by their kits), " + keys.Count + " circuits, " + plans + " that may shed planned ("
                + measuredPlans + " measured after 3 warm, " + units + " units): " + slices + " slices, ALLOCATING ON THIS THREAD " + ownSlices + " (" + ownNs + " ns), Begins " + ownBegins + "; on the counter (any thread) " + counterSlices + " ("
                + counterBytes + " bytes); LampsNear at " + lampCells.Count + " lamp cells (2 m): " + found + " lamps found, this thread's allocations " + (q1 - q0) + " ns, the counter " + (qb1 - qb0) + " bytes"
                + (first.Length > 0 ? "; first: " + first : "") + "; " + OpeningGrowth(world, keys);
        }
        catch (Exception e)
        {
            fails.Add("the lamp world threw " + e.GetType().Name + ": " + e.Message);
            return "threw " + e;
        }
        finally
        {
            foreach (var r in roots) if (r != null) UnityEngine.Object.DestroyImmediate(r);
            // the kit purges the destroyed lamps at the next query where they hung
        }
    }

    // Evidence for run 5's play-mode slices (no bar): what two calls a mount search makes cost this thread in this editor, the
    // physics box check (a hit and a miss) and a component sought on an object that has none (the editor's placeholder); and a lamp
    // registered alone, queried as it stands and once moved (settle step: the moved lamp's query is a bar, 0 on this thread).
    static string EditorCallProbes(List<string> fails)
    {
        var box = new GameObject("SHED S8 box") { hideFlags = HideFlags.DontSave };
        var plain = new GameObject("SHED S8 plain") { hideFlags = HideFlags.DontSave };
        try
        {
            box.AddComponent<BoxCollider>();
            box.transform.position = new Vector3(0f, 100f, 0f);
            Physics.SyncTransforms();
            var half = new Vector3(.2f, .2f, .2f);
            Physics.CheckBox(new Vector3(0f, 100f, 0f), half, Quaternion.identity, ~0, QueryTriggerInteraction.Ignore);
            var b0 = FrontRoomsShedLook.AllocNowForTools();
            var t0 = ThreadAllocNs();
            var hits = 0;
            for (var i = 0; i < 10; i++)
            {
                if (Physics.CheckBox(new Vector3(0f, 100f, 0f), half, Quaternion.identity, ~0, QueryTriggerInteraction.Ignore)) hits++;
                if (Physics.CheckBox(new Vector3(0f, -100f, 0f), half, Quaternion.identity, ~0, QueryTriggerInteraction.Ignore)) hits++;
            }
            var b1 = FrontRoomsShedLook.AllocNowForTools();
            var t1 = ThreadAllocNs();
            plain.GetComponent<Light>();
            var t2 = ThreadAllocNs();
            var b2 = FrontRoomsShedLook.AllocNowForTools();
            for (var i = 0; i < 10; i++) plain.GetComponent<Light>();
            var t3 = ThreadAllocNs();
            var b3 = FrontRoomsShedLook.AllocNowForTools();
            return "evidence: 20 Physics.CheckBox calls (" + hits + " hits) " + (b1 - b0) + " bytes on the counter, " + (t1 - t0) + " ns of GC.Alloc on this thread; 10 GetComponent<Light>() on an object with none "
                + (b3 - b2) + " bytes, " + (t3 - t2) + " ns; " + LampProbe(fails);
        }
        catch (Exception e) { return "evidence probes threw " + e.GetType().Name; }
        finally
        {
            UnityEngine.Object.DestroyImmediate(box);
            UnityEngine.Object.DestroyImmediate(plain);
        }
    }

    // A lamp registered with FrontRoomsTrofferKit far from anything, queried by LampsNear as a mount search queries it: as it stands,
    // then moved 0.5 m (the kit measures a moved lamp again and hashes it anew), then gone.
    static string LampProbe(List<string> fails)
    {
        var go = GameObject.CreatePrimitive(PrimitiveType.Cube);
        go.hideFlags = HideFlags.DontSave;
        try
        {
            var col = go.GetComponent<Collider>();
            if (col != null) UnityEngine.Object.DestroyImmediate(col);
            var at = new Vector3(900f, 200f, 900f);
            go.transform.position = at;
            go.transform.localScale = new Vector3(.6f, .05f, 1.2f);
            var lens = go.GetComponent<MeshRenderer>();
            FrontRoomsTrofferKit.RegisterLamp(lens, at.y + .03f, FrontRoomsTrofferKit.LampShape.Troffer, null, go.transform);
            var into = new FrontRoomsTrofferKit.LiveLamp[24];
            var found = FrontRoomsTrofferKit.LampsNear(at, 2f, into);
            var b0 = FrontRoomsShedLook.AllocNowForTools();
            var t0 = ThreadAllocNs();
            for (var i = 0; i < 10; i++) FrontRoomsTrofferKit.LampsNear(at, 2f, into);
            var b1 = FrontRoomsShedLook.AllocNowForTools();
            var t1 = ThreadAllocNs();
            go.transform.position = at + new Vector3(.5f, 0f, 0f);
            var b2 = FrontRoomsShedLook.AllocNowForTools();
            var t2 = ThreadAllocNs();
            FrontRoomsTrofferKit.LampsNear(at, 2f, into);
            var b3 = FrontRoomsShedLook.AllocNowForTools();
            var t3 = ThreadAllocNs();
            for (var i = 0; i < 10; i++) FrontRoomsTrofferKit.LampsNear(at, 2f, into);
            var b4 = FrontRoomsShedLook.AllocNowForTools();
            var t4 = ThreadAllocNs();
            var foundMoved = FrontRoomsTrofferKit.LampsNear(at, 2f, into);
            if (t1 - t0 > 0) fails.Add("10 LampsNear with one lamp allocated on this thread (" + (t1 - t0) + " ns)");
            if (t3 - t2 > 0) fails.Add("LampsNear after the lamp moved 0.5 m allocated on this thread (" + (t3 - t2) + " ns)");
            if (t4 - t3 > 0) fails.Add("LampsNear after the move, 10 more, allocated on this thread (" + (t4 - t3) + " ns)");
            if (found != 1 || foundMoved != 1) fails.Add("the lone lamp found " + found + " / " + foundMoved + " times (1 each)");
            return "a registered lamp (found " + found + ", after its move " + foundMoved + "): 10 LampsNear as it stands " + (b1 - b0) + " bytes, " + (t1 - t0) + " ns; the first after it moved 0.5 m " + (b3 - b2) + " bytes, " + (t3 - t2) + " ns; 10 more "
                + (b4 - b3) + " bytes, " + (t4 - t3) + " ns";
        }
        catch (Exception e) { return "the lamp probe threw " + e.GetType().Name; }
        finally
        {
            UnityEngine.Object.DestroyImmediate(go);
            // the kit purges the destroyed lamp at the next query there
            FrontRoomsTrofferKit.LampsNear(new Vector3(900f, 200f, 900f), 2f, new FrontRoomsTrofferKit.LiveLamp[1]);
        }
    }

    // Evidence (no bar) for run 6's one play-mode slice that allocated on the main thread (1636 bytes, the first slice of a plan; run 5
    // had it too: 2692 = 1636 + 12 x 88): FrontRoomsLampCircuits.MainOpening keeps two scratch collections made empty and grown on
    // demand (openingCells, openingSet). A fresh circuits object over the lamp world: MainOpening on a 16-cell block first, then on the
    // largest circuit there; what that call cost this thread (the detector) and the counter, and once more (warm); beside it, what the
    // two collections' growth alone would cost from 16 (a List<GridCoord> doubles: an array of 32 B + 8 a cell; a HashSet<GridCoord>
    // goes to the next prime, 17 -> 37 -> 89: two arrays of 32 B + 4 and + 16 a slot).
    static string OpeningGrowth(FrontRoomsMapWorld world, List<FrontRoomsLampCircuits.Key> keys)
    {
        var circ = new FrontRoomsLampCircuits(world);
        var cells = new List<GridCoord>(256);
        var small = default(FrontRoomsLampCircuits.Key);
        var big = default(FrontRoomsLampCircuits.Key);
        int smallN = 0, bigN = 0;
        foreach (var k in keys)
        {
            var n = circ.CellsOf(k, cells);
            if (smallN == 0 && k.kind == FrontRoomsLampCircuits.Kind.Block && n == 16) { small = k; smallN = n; }
            if (n > bigN) { big = k; bigN = n; }
        }
        if (smallN == 0 || bigN == 0) return "MainOpening's scratch: no 16-cell block or no circuit in the lamp world";
        Vector3 pt, inw;
        float w;
        circ.MainOpening(small, out pt, out inw, out w);
        var b0 = FrontRoomsShedLook.AllocNowForTools();
        var t0 = ThreadAllocNs();
        circ.MainOpening(big, out pt, out inw, out w);
        var t1 = ThreadAllocNs();
        var b1 = FrontRoomsShedLook.AllocNowForTools();
        circ.MainOpening(big, out pt, out inw, out w);
        var t2 = ThreadAllocNs();
        var b2 = FrontRoomsShedLook.AllocNowForTools();
        long expect = 0;
        for (var cap = 32; cap / 2 < bigN; cap *= 2) expect += 32 + 8 * cap;
        var primes = new[] { 37, 89, 197, 431 };
        var had = 17;
        foreach (var p in primes) { if (bigN <= had) break; expect += 64 + 20 * p; had = p; }
        return "MainOpening's scratch (evidence): after a 16-cell block, the largest circuit here (" + big + ", " + bigN + " cells) cost this thread " + (t1 - t0) + " ns, the counter " + (b1 - b0) + " bytes; again: " + (t2 - t1) + " ns, " + (b2 - b1)
            + " bytes; the two collections' growth from 16 alone: " + expect + " bytes (for 33-37 cells: 288 + 544 + 804 = 1636)";
    }

    // the other thread of the meter check: started blocked, it waits for the flag, then allocates 64 x 1 KB
    static volatile bool otherGo;

    static void OtherThreadWaitsThenAllocates()
    {
        while (!otherGo) System.Threading.Thread.Sleep(1);
        var keep = new List<byte[]>();
        for (var i = 0; i < 64; i++) keep.Add(new byte[1024]);
        GC.KeepAlive(keep);
    }

    // A unit and a plate from the pool given every kept plan in turn and released again (a warm round, then three measured): the
    // bytes of each Configure and Release, the longest Configure.
    static string BuildAlloc(List<string> fails)
    {
        if (variants.Count == 0) { fails.Add("no plan kept for the builds"); return "builds: none"; }
        var holder = new GameObject("SHED S8 pool") { hideFlags = HideFlags.DontSave };
        holder.SetActive(false);
        var parent = new GameObject("SHED S8 chunk") { hideFlags = HideFlags.DontSave };
        parent.transform.position = new Vector3(5f, 0f, -7f);
        var text = new StringBuilder();
        try
        {
            foreach (var phone in new[] { false, true })
            {
                var u = FrontRoomsShedUnit.MakePooled(phone, false, holder.transform);
                var plate = FrontRoomsShedUnit.MakePlate(phone, false, holder.transform);
                long cfgMax = 0, relMax = 0, cfgSum = 0;
                var cfgMs = 0f;
                var builds = 0;
                for (var round = 0; round < 4; round++)
                    foreach (var v in variants)
                    {
                        var x0 = FrontRoomsShedLook.AllocNowForTools();
                        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
                        u.Configure(v, parent.transform, v.hasPlate ? plate : null, parent.transform, v.unit.root.y + .6f);
                        var ms = Ms(t0);
                        var x1 = FrontRoomsShedLook.AllocNowForTools();
                        var back = u.Release(holder.transform);
                        var x2 = FrontRoomsShedLook.AllocNowForTools();
                        if (back != null) plate = back;
                        if (round == 0) continue;
                        builds++;
                        cfgSum += x1 - x0;
                        cfgMax = Math.Max(cfgMax, x1 - x0);
                        relMax = Math.Max(relMax, x2 - x1);
                        cfgMs = Mathf.Max(cfgMs, ms);
                    }
                if (cfgMax > 0) fails.Add((phone ? "phone" : "desktop") + " build from the pool allocated " + cfgMax + " bytes");
                if (relMax > 0) fails.Add((phone ? "phone" : "desktop") + " release allocated " + relMax + " bytes");
                text.Append(phone ? "; phone tier" : "builds from the pool, desktop tier").Append(": ").Append(builds).Append(" builds (").Append(variants.Count).Append(" plans x 3 rounds after a warm one), Configure bytes largest ")
                    .Append(cfgMax).Append(" (sum ").Append(cfgSum).Append("), Release largest ").Append(relMax).Append(", the longest Configure ").Append(F(cfgMs)).Append(" ms");
                u.Destroy();
                FrontRoomsShedUnit.Destroy(plate);
            }
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(parent);
            UnityEngine.Object.DestroyImmediate(holder);
        }
        return text.ToString();
    }

    // The heads lit with no beam (no inscribed cone anywhere): a plan of the first kept one's mount with its beams taken away.
    static FrontRoomsShedPlacement.Plan HeadsOnlyOf(FrontRoomsShedPlacement.Plan from)
    {
        var p = new FrontRoomsShedPlacement.Plan();
        p.Clear(from.key);
        p.ok = true;
        p.outcome = FrontRoomsShedPlacement.Outcome.Unit;
        p.unit.kind = from.unit.kind;
        p.unit.root = from.unit.root;
        p.unit.rotation = from.unit.rotation;
        p.unit.cell = from.unit.cell;
        p.chunk = from.chunk;
        p.headsOnly = true;
        p.beamCount = 0;
        p.heads = 2;
        p.aim[0] = (from.unit.Inward - Vector3.up).normalized;
        p.aim[1] = (from.unit.Inward * .8f + from.unit.Right * .3f - Vector3.up).normalized;
        return p;
    }

    static string S9Reuse()
    {
        if (variants.Count < 2) return "FAIL S4 kept " + variants.Count + " plan(s) for the variants";
        var fails = new List<string>();
        var list = new List<FrontRoomsShedPlacement.Plan>(variants);
        list.Add(HeadsOnlyOf(variants[0]));
        var kinds = new StringBuilder();
        foreach (var v in list) kinds.Append(v.headsOnly ? "heads only" : v.beamCount + " beam(s)").Append(v.hasPlate ? " + plate" : "").Append(' ').Append(v.unit.kind).Append("; ");
        var holder = new GameObject("SHED S9 pool") { hideFlags = HideFlags.DontSave };
        holder.SetActive(false);
        var parentA = new GameObject("SHED S9 chunk A") { hideFlags = HideFlags.DontSave };
        parentA.transform.position = new Vector3(3f, 0f, -6f);
        var parentB = new GameObject("SHED S9 chunk B") { hideFlags = HideFlags.DontSave };
        parentB.transform.position = new Vector3(-9f, 0f, 12f);
        var block = new MaterialPropertyBlock();
        int pairs = 0, compared = 0, renderersCompared = 0;
        try
        {
            foreach (var phone in new[] { false, true })
                for (var i = 0; i < list.Count; i++)
                {
                    var a = list[i];
                    var b = list[(i + 1) % list.Count];
                    // the reused unit: given A, lit with its pilot out, released, then given B (its plate the one A used, else one
                    // a unit used and released)
                    var u = FrontRoomsShedUnit.MakePooled(phone, false, holder.transform);
                    var plateA = a.hasPlate ? FrontRoomsShedUnit.MakePlate(phone, false, holder.transform) : null;
                    u.Configure(a, parentA.transform, plateA, parentA.transform, a.unit.root.y + .6f);
                    u.Show(1f, false, block);
                    var back = u.Release(holder.transform);
                    FrontRoomsShedUnit.Part plateB = null;
                    if (b.hasPlate)
                    {
                        plateB = back;
                        if (plateB == null)
                        {
                            var other = FrontRoomsShedUnit.MakePooled(phone, false, holder.transform);
                            other.Configure(b, parentA.transform, FrontRoomsShedUnit.MakePlate(phone, false, holder.transform), parentA.transform, b.unit.root.y + .6f);
                            other.Show(.4f, false, block);
                            plateB = other.Release(holder.transform);
                            other.Destroy();
                        }
                    }
                    else FrontRoomsShedUnit.Destroy(back);
                    u.Configure(b, parentB.transform, plateB, parentB.transform, b.unit.root.y + .6f);
                    var fresh = FrontRoomsShedUnit.Build(b, parentB.transform, parentB.transform, b.unit.root.y + .6f, phone, false);
                    var tag = (phone ? "phone " : "desktop ") + i + " -> " + ((i + 1) % list.Count);
                    pairs++;
                    renderersCompared += Compare(u, fresh, tag + " configured", fails, ref compared);
                    u.Show(.7f, false, block);
                    fresh.Show(.7f, false, block);
                    Compare(u, fresh, tag + " lit 0.7, pilot out", fails, ref compared);
                    u.Show(0f, true, block);
                    fresh.Show(0f, true, block);
                    Compare(u, fresh, tag + " dark again, pilot on", fails, ref compared);
                    u.Destroy();
                    fresh.Destroy();
                }
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(parentA);
            UnityEngine.Object.DestroyImmediate(parentB);
            UnityEngine.Object.DestroyImmediate(holder);
        }
        var detail = pairs + " pairs (" + list.Count + " plans: " + kinds + "desktop and phone tiers), " + compared + " states compared, " + renderersCompared + " renderers a configured pair in all"
            + (fails.Count > 0 ? "; first differences: " + string.Join(" | ", fails.GetRange(0, Math.Min(6, fails.Count)).ToArray()) : "; every transform, renderer, material, block, lens point and aim equal");
        return (fails.Count == 0 ? "" : "FAIL " + fails.Count + " difference(s) | ") + detail;
    }

    // Every shown transform and renderer of two units, in hierarchy order; their lens points and aims (the heads in use), level and
    // pilot. Returns the renderers compared.
    static int Compare(FrontRoomsShedUnit x, FrontRoomsShedUnit y, string tag, List<string> fails, ref int compared)
    {
        compared++;
        var before = fails.Count;
        var tx = Shown(x);
        var ty = Shown(y);
        if (tx.Count != ty.Count) { fails.Add(tag + ": " + tx.Count + " shown transforms against " + ty.Count); return 0; }
        var renderers = 0;
        var mx = new MaterialPropertyBlock();
        var my = new MaterialPropertyBlock();
        for (var i = 0; i < tx.Count && fails.Count - before < 3; i++)
        {
            Transform a = tx[i], b = ty[i];
            if (a.name != b.name) { fails.Add(tag + ": transform " + i + " " + a.name + " / " + b.name); continue; }
            if ((a.localPosition - b.localPosition).sqrMagnitude > 1e-10f || (a.position - b.position).sqrMagnitude > 1e-10f) fails.Add(tag + ": " + a.name + " position " + (a.position - b.position).magnitude);
            if (Quaternion.Angle(a.localRotation, b.localRotation) > 1e-3f || Quaternion.Angle(a.rotation, b.rotation) > 1e-3f) fails.Add(tag + ": " + a.name + " rotation " + Quaternion.Angle(a.rotation, b.rotation));
            if ((a.localScale - b.localScale).sqrMagnitude > 1e-10f) fails.Add(tag + ": " + a.name + " scale");
            if (a.GetComponents<Light>().Length != 0 || b.GetComponents<Light>().Length != 0) fails.Add(tag + ": a Light on " + a.name);
            var ra = a.GetComponent<Renderer>();
            var rb = b.GetComponent<Renderer>();
            if ((ra == null) != (rb == null)) { fails.Add(tag + ": " + a.name + " renderer on one only"); continue; }
            if (ra == null) continue;
            renderers++;
            if (ra.enabled != rb.enabled || ra.shadowCastingMode != rb.shadowCastingMode || ra.receiveShadows != rb.receiveShadows) fails.Add(tag + ": " + a.name + " renderer state");
            var ma = ra.sharedMaterials;
            var mb = rb.sharedMaterials;
            if (ma.Length != mb.Length) { fails.Add(tag + ": " + a.name + " material count"); continue; }
            for (var k = 0; k < ma.Length; k++)
                if (ma[k] != mb[k]) fails.Add(tag + ": " + a.name + " material " + k + " " + (ma[k] != null ? ma[k].name : "null") + " / " + (mb[k] != null ? mb[k].name : "null"));
            if (ra.HasPropertyBlock() != rb.HasPropertyBlock()) fails.Add(tag + ": " + a.name + " block " + ra.HasPropertyBlock() + " / " + rb.HasPropertyBlock());
            for (var k = 0; k < ma.Length; k++)
            {
                ra.GetPropertyBlock(mx, k);
                rb.GetPropertyBlock(my, k);
                if (mx.isEmpty != my.isEmpty) { fails.Add(tag + ": " + a.name + " material " + k + " block empty " + mx.isEmpty + " / " + my.isEmpty); continue; }
                if (!mx.isEmpty && mx.GetColor(EmissionId) != my.GetColor(EmissionId)) fails.Add(tag + ": " + a.name + " material " + k + " emission " + mx.GetColor(EmissionId) + " / " + my.GetColor(EmissionId));
            }
        }
        var heads = y.plan != null ? y.plan.heads : 2;
        for (var h = 0; h < heads; h++)
        {
            if ((x.lensPoint[h] - y.lensPoint[h]).sqrMagnitude > 1e-10f) fails.Add(tag + ": lens point " + h);
            if ((x.lensAim[h] - y.lensAim[h]).sqrMagnitude > 1e-10f) fails.Add(tag + ": lens aim " + h);
        }
        if (Mathf.Abs(x.Level - y.Level) > 1e-6f || x.PilotOn != y.PilotOn) fails.Add(tag + ": level " + x.Level + " / " + y.Level + ", pilot " + x.PilotOn + " / " + y.PilotOn);
        if (x.LensRenderers != y.LensRenderers || x.PilotRenderers != y.PilotRenderers) fails.Add(tag + ": lens or pilot renderers " + x.LensRenderers + "/" + y.LensRenderers + ", " + x.PilotRenderers + "/" + y.PilotRenderers);
        return renderers;
    }

    // The unit's transforms shown (active in the hierarchy), the cabinet's then the plate's, in hierarchy order.
    static List<Transform> Shown(FrontRoomsShedUnit u)
    {
        var all = new List<Transform>();
        var tmp = new List<Transform>();
        foreach (var root in new[] { u.Root, u.PlateRoot })
        {
            if (root == null) continue;
            root.GetComponentsInChildren(true, tmp);
            foreach (var t in tmp) if (t.gameObject.activeInHierarchy) all.Add(t);
        }
        return all;
    }

    // ------------------------------------------------------------------ S10 (settle step)
    // A unit on its holders against the same plan built as run 5 built it: in a map root M (off the origin, as the slot's map stands
    // after its move) a chunk root C at its chunk's origin (FrontRoomsMapWorld.BuildSteps: SetParent(M, false), localPosition =
    // origin) for the cabinet's chunk and, apart, for the plate's; the unit configured in C; run 5's way: a root made C's own child,
    // SetPositionAndRotation(the plan's pose), each yoke and lamp under it turned as Configure turns them (Turn). Every part root's,
    // yoke's and lamp's world and local position and rotation and each lens point, compared by the floats' bits.
    static string S10Holders()
    {
        if (variants.Count < 2) return "FAIL S4 kept " + variants.Count + " plan(s) for the variants";
        var fails = new List<string>();
        var list = new List<FrontRoomsShedPlacement.Plan>(variants);
        list.Add(HeadsOnlyOf(variants[0]));
        var holder = new GameObject("SHED S10 pool") { hideFlags = HideFlags.DontSave };
        holder.SetActive(false);
        var mapRoot = new GameObject("SHED S10 map") { hideFlags = HideFlags.DontSave };
        var mapAt = new Vector3(384f + 3f * ModuleUnits.WorldPeriod, 0f, 192f - 7f * ModuleUnits.WorldPeriod);
        mapRoot.transform.position = mapAt;
        int units = 0, transforms = 0, values = 0;
        try
        {
            foreach (var phone in new[] { false, true })
                foreach (var p in list)
                {
                    var c = ChunkRootAt(mapRoot.transform, p.chunk);
                    var plateChunk = p.hasPlate ? MapGrid.ChunkOf(p.plate.cell) : p.chunk;
                    var c2 = p.hasPlate && plateChunk != p.chunk ? ChunkRootAt(mapRoot.transform, plateChunk) : c;
                    var u = FrontRoomsShedUnit.MakePooled(phone, false, holder.transform);
                    var plate = p.hasPlate ? FrontRoomsShedUnit.MakePlate(phone, false, holder.transform) : null;
                    u.Configure(p, c, plate, c2, p.unit.root.y + .6f);
                    var tag = (phone ? "phone " : "desktop ") + p.unit.kind + " " + p.beamCount + " beam(s)" + (p.hasPlate ? " + plate" : "");
                    units++;
                    // run 5's way, the cabinet and (with a plate) the plate
                    transforms += Run5Part(u.Root.transform, c, p.unit.root, p.unit.rotation, p, 0, u, tag + " cabinet", fails, ref values);
                    if (p.hasPlate) transforms += Run5Part(u.PlateRoot.transform, c2, p.plate.root, p.plate.rotation, p, 2, u, tag + " plate", fails, ref values);
                    u.Destroy();
                    UnityEngine.Object.DestroyImmediate(c.gameObject);
                    if (c2 != c) UnityEngine.Object.DestroyImmediate(c2.gameObject);
                }
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(mapRoot);
            UnityEngine.Object.DestroyImmediate(holder);
        }
        var detail = units + " units (" + list.Count + " plans, desktop and phone tiers) in a map root at " + mapAt.ToString("F1") + ": " + transforms + " transforms and their lens points, " + values + " floats compared by their bits"
            + (fails.Count > 0 ? "; first differences: " + string.Join(" | ", fails.GetRange(0, Math.Min(6, fails.Count)).ToArray()) : "; every float equal, bit for bit, to run 5's parenting");
        return (fails.Count == 0 ? "" : "FAIL " + fails.Count + " difference(s) | ") + detail;
    }

    static Transform ChunkRootAt(Transform mapRoot, GridCoord chunk)
    {
        var go = new GameObject("Chunk " + chunk + " (S10)") { hideFlags = HideFlags.DontSave };
        go.transform.SetParent(mapRoot, false);
        go.transform.localPosition = new Vector3(chunk.x * MapGrid.ChunkSize, 0f, chunk.y * MapGrid.ChunkSize);
        return go.transform;
    }

    // One part built run 5's way in the chunk root, against the unit's part: its root, then each of its two heads (the yoke and the
    // lamp as Configure's Turn makes them, h0 the first physical head's index), every float compared by its bits. The transforms compared.
    static int Run5Part(Transform part, Transform chunkRoot, Vector3 pose, Quaternion rotation, FrontRoomsShedPlacement.Plan p, int h0, FrontRoomsShedUnit u, string tag, List<string> fails, ref int values)
    {
        var root = new GameObject("run 5 part").transform;
        root.gameObject.hideFlags = HideFlags.DontSave;
        var n = 1;
        try
        {
            root.SetParent(chunkRoot, false);
            root.SetPositionAndRotation(pose, rotation);
            Same(part, root, tag + " root", fails, ref values);
            for (var i = 0; i < 2; i++)
            {
                var h = h0 + i;
                var yokeName = "yoke " + h;
                var lampName = "lamp head " + h;
                var uy = part.Find(yokeName);
                var ul = uy != null ? uy.Find(lampName) : null;
                if (uy == null || ul == null) { fails.Add(tag + ": no " + yokeName + " / " + lampName); continue; }
                var yoke = new GameObject(yokeName).transform;
                yoke.SetParent(root, false);
                var lamp = new GameObject(lampName).transform;
                lamp.SetParent(yoke, false);
                var aim = p.aim[h];
                if (aim.sqrMagnitude < 1e-6f) aim = root.forward;
                yoke.localPosition = i == 0 ? FrontRoomsShedPlacement.MountL : FrontRoomsShedPlacement.MountR;
                yoke.localRotation = Quaternion.identity;
                var flat = Vector3.ProjectOnPlane(aim, Vector3.up);
                if (flat.sqrMagnitude > 1e-6f) yoke.rotation = Quaternion.LookRotation(flat.normalized, Vector3.up);
                lamp.localPosition = new Vector3(0f, FrontRoomsShedPlacement.Trunnion, 0f);
                lamp.localRotation = Quaternion.identity;
                lamp.rotation = Quaternion.LookRotation(aim, Vector3.up);
                var lens = lamp.TransformPoint(new Vector3(0f, 0f, FrontRoomsShedPlacement.LensAhead));
                Same(uy, yoke, tag + " " + yokeName, fails, ref values);
                Same(ul, lamp, tag + " " + lampName, fails, ref values);
                SameV(u.lensPoint[h], lens, tag + " lens point " + h, fails, ref values);
                n += 2;
            }
        }
        finally { UnityEngine.Object.DestroyImmediate(root.gameObject); }
        return n;
    }

    static void Same(Transform a, Transform b, string tag, List<string> fails, ref int values)
    {
        SameV(a.position, b.position, tag + " position", fails, ref values);
        SameV(a.localPosition, b.localPosition, tag + " local position", fails, ref values);
        SameQ(a.rotation, b.rotation, tag + " rotation", fails, ref values);
        SameQ(a.localRotation, b.localRotation, tag + " local rotation", fails, ref values);
    }

    static bool Bits(float x, float y) => BitConverter.SingleToInt32Bits(x) == BitConverter.SingleToInt32Bits(y);

    static void SameV(Vector3 a, Vector3 b, string tag, List<string> fails, ref int values)
    {
        values += 3;
        if (!Bits(a.x, b.x) || !Bits(a.y, b.y) || !Bits(a.z, b.z)) fails.Add(tag + " " + a.ToString("R") + " / " + b.ToString("R"));
    }

    static void SameQ(Quaternion a, Quaternion b, string tag, List<string> fails, ref int values)
    {
        values += 4;
        if (!Bits(a.x, b.x) || !Bits(a.y, b.y) || !Bits(a.z, b.z) || !Bits(a.w, b.w)) fails.Add(tag + " " + a.ToString("R") + " / " + b.ToString("R"));
    }

    // ------------------------------------------------------------------ S6
    static string S6NearFade()
    {
        var shader = Resources.Load<Shader>(FrontRoomsShedLook.BeamShaderPath);
        if (shader == null) return "FAIL no " + FrontRoomsShedLook.BeamShaderPath;
        var i = shader.FindPropertyIndex("_NearFade");
        if (i < 0) return "FAIL FrontRooms/RunB/BeamCone has no _NearFade";
        var d = shader.GetPropertyDefaultVectorValue(i);
        var n = FrontRoomsShedLook.NearFade;
        var fails = new List<string>();
        if (d != Vector4.zero) fails.Add("_NearFade's default is not zero");
        if (!(n.y > n.x && n.x > 0f && n.z > 0f)) fails.Add("the look's NearFade is malformed");
        // the keyword: declared on the shader as a local keyword (no global can turn it on)
        var kw = shader.keywordSpace.FindKeyword(FrontRoomsShedLook.NearFadeKeyword);
        if (!kw.isValid) fails.Add("no local keyword " + FrontRoomsShedLook.NearFadeKeyword);
        else if (kw.isOverridable) fails.Add(FrontRoomsShedLook.NearFadeKeyword + " is overridable by a global keyword");
        Material plain = null, on = null, off = null;
        bool plainOn = true, lookOn = false, offOn = true, toggledOff = true, toggledOn = false;
        Vector4 lookVec = Vector4.zero, offVec = Vector4.one, toggledVec = Vector4.one;
        try
        {
            // a new material (the Run! rig's, the run end's door beam): the keyword off
            plain = new Material(shader) { hideFlags = HideFlags.DontSave };
            plainOn = plain.IsKeywordEnabled(FrontRoomsShedLook.NearFadeKeyword);
            if (plainOn) fails.Add("a new material has the keyword on");
            // the shed look's material: on, with NearFade
            on = FrontRoomsShedLook.MakeBeamMaterial(shader, true);
            lookOn = on.IsKeywordEnabled(FrontRoomsShedLook.NearFadeKeyword);
            lookVec = on.GetVector("_NearFade");
            if (!lookOn) fails.Add("the shed look's material has the keyword off");
            if (lookVec != n) fails.Add("the shed look's material's _NearFade is not NearFade");
            // the look's A/B "fade off": no keyword and a zero vector (the shader's code from before the fade)
            off = FrontRoomsShedLook.MakeBeamMaterial(shader, false);
            offOn = off.IsKeywordEnabled(FrontRoomsShedLook.NearFadeKeyword);
            offVec = off.GetVector("_NearFade");
            if (offOn || offVec != Vector4.zero) fails.Add("the fade-off material keeps the keyword or the vector");
            FrontRoomsShedLook.SetNearFade(on, false);
            toggledOff = on.IsKeywordEnabled(FrontRoomsShedLook.NearFadeKeyword);
            toggledVec = on.GetVector("_NearFade");
            FrontRoomsShedLook.SetNearFade(on, true);
            toggledOn = on.IsKeywordEnabled(FrontRoomsShedLook.NearFadeKeyword);
            if (toggledOff || toggledVec != Vector4.zero || !toggledOn) fails.Add("SetNearFade does not switch the keyword and the vector together");
        }
        finally
        {
            if (plain != null) UnityEngine.Object.DestroyImmediate(plain);
            if (on != null) UnityEngine.Object.DestroyImmediate(on);
            if (off != null) UnityEngine.Object.DestroyImmediate(off);
        }
        var detail = "_NearFade default (" + F(d.x) + ", " + F(d.y) + ", " + F(d.z) + ", " + F(d.w) + "); local keyword " + FrontRoomsShedLook.NearFadeKeyword + " declared " + kw.isValid + (kw.isValid ? ", overridable " + kw.isOverridable : "")
            + "; a new material: keyword " + (plainOn ? "ON" : "off") + "; the shed look's: keyword " + (lookOn ? "on" : "OFF") + ", _NearFade (" + F(lookVec.x) + ", " + F(lookVec.y) + ", " + F(lookVec.z) + ", " + F(lookVec.w)
            + "); its fade off: keyword " + (offOn ? "ON" : "off") + ", _NearFade zero " + (offVec == Vector4.zero) + "; SetNearFade off then on: " + (toggledOff ? "ON" : "off") + " / " + (toggledOn ? "on" : "OFF");
        return (fails.Count == 0 ? "" : "FAIL " + string.Join(", ", fails) + " | ") + detail;
    }

    // ------------------------------------------------------------------ S5
    static string S5LookConstruct()
    {
        var logged = new List<string>();
        Application.LogCallback hook = (msg, stack, type) =>
        {
            if (type == LogType.Exception || type == LogType.Error || type == LogType.Assert) logged.Add(type + ": " + msg);
        };
        Application.logMessageReceived += hook;
        GameObject go = null;
        var fails = new List<string>();
        var tables = new StringBuilder();
        try
        {
            go = new GameObject("SHED LOOK TEST (S5)") { hideFlags = HideFlags.DontSave };
            var look = go.AddComponent<FrontRoomsShedLook>();
            if (look == null) fails.Add("AddComponent gave null");
            else
            {
                const System.Reflection.BindingFlags BF = System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic;
                foreach (var name in new[] { "litBeam", "litLevel", "analytic", "states", "units", "queue", "scratch", "showKeys", "showUnits" })
                {
                    var f = typeof(FrontRoomsShedLook).GetField(name, BF);
                    var v = f != null ? f.GetValue(look) : null;
                    tables.Append(name).Append(v != null ? " made, " : " NULL, ");
                    if (v == null) fails.Add(name + " null");
                }
                var la = typeof(FrontRoomsShedLook).GetField("lastAnalytic", BF);
                var lastAnalytic = la != null ? (int)la.GetValue(look) : 0;
                if (lastAnalytic != -1) fails.Add("lastAnalytic " + lastAnalytic + " (its initialiser did not run)");
                // a tick with no territory: the look is off (no unit, the tone and the heads' globals cleared), and clean
                look.TickForTools();
                if (look.LitBeams != 0 || look.UnitCount != 0) fails.Add("a tick with no territory left " + look.LitBeams + " lit beams, " + look.UnitCount + " units");
            }
        }
        finally
        {
            Application.logMessageReceived -= hook;
            if (go != null) UnityEngine.Object.DestroyImmediate(go);
        }
        if (logged.Count > 0) fails.Add(logged.Count + " error(s) logged: " + logged[0]);
        var detail = "AddComponent<FrontRoomsShedLook>() in edit mode: " + tables + "errors logged " + logged.Count;
        return (fails.Count == 0 ? "" : "FAIL " + string.Join(", ", fails) + " | ") + detail;
    }

    // The way from the head to a floor point, flat, crosses only Open edges (no wall, door, window or arch line).
    static bool OpenWay(FrontRoomsMapWorld map, Vector3 from, Vector3 to)
    {
        var prev = map.CellOf(from);
        var steps = Mathf.CeilToInt(new Vector2(to.x - from.x, to.z - from.z).magnitude / .05f);
        for (var i = 1; i <= steps; i++)
        {
            var p = Vector3.Lerp(from, to, i / (float)steps);
            var c = map.CellOf(p);
            if (c == prev) continue;
            if (c.x != prev.x && c.y != prev.y)
            {
                var via = new GridCoord(c.x, prev.y);
                if (map.EffectiveEdge(prev, via) != EdgeKind.Open || map.EffectiveEdge(via, c) != EdgeKind.Open) return false;
            }
            else if (map.EffectiveEdge(prev, c) != EdgeKind.Open) return false;
            prev = c;
        }
        return true;
    }

    static bool Same(FrontRoomsShedPlacement.Plan a, FrontRoomsShedPlacement.Plan b, Vector3 offset)
    {
        if (a.ok != b.ok || a.beamCount != b.beamCount || a.hasPlate != b.hasPlate || a.unit.kind != b.unit.kind || a.headsOnly != b.headsOnly || a.relaxed != b.relaxed) return false;
        if ((a.unit.root + offset - b.unit.root).magnitude > 2e-3f) return false;
        for (var i = 0; i < a.beamCount; i++)
        {
            var x = a.beams[i];
            var y = b.beams[i];
            if ((x.apex + offset - y.apex).magnitude > 2e-3f || Vector3.Angle(x.forward, y.forward) > .05f || Mathf.Abs(x.halfAngle - y.halfAngle) > .05f) return false;
            if (Mathf.Abs(x.intensity - y.intensity) > 1e-2f * Mathf.Max(1f, x.intensity)) return false;
        }
        return true;
    }
}
