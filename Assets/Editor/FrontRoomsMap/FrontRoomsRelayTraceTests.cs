using System;
using System.Collections.Generic;
using System.IO;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// G7b for W1's traces and its live trigger (Red 2026-12-19, Documentation/Course/CHASE_SIGNALS_RESEARCH.md 3.2: "the ground does
/// not lie", the dwell count of RELAY_PURSUIT_REDESIGN.md 9.7 now on the walls; FrontRoomsRelayTraces). On a built capture map:
/// a trace only at presence 3.0 (standing 3 s, slow work 5 s), never from travel, never from the 1.5 s step-in, never off the map;
/// the decay 0.1 / s; fresh until its last dwell + 45-90 s and never ageing while the Relay is in it; the Away moment; at most 6
/// fresh a floor (the seventh waits until the earliest has gone 20 s untouched); cells that never take one (start, X, pools, the
/// EXIT's 5 x 5, Run! rooms: a block keeps its other cells, never 1-3; a room never); Reset removes every trace; no lamp is ever
/// touched; live only within 12 m (held to 12.5 m) on a straight open line, never through a wall or a door, never off the map.
/// Entry: RunBatch (fr test) or the menu. Writes Verification/relay-trace-tests.json. Editor script: ASCII only, no tuples.
/// </summary>
public static class FrontRoomsRelayTraceTests
{
    const float Dt = 1f / 60f;

    [Serializable]
    sealed class Report
    {
        public string verdict;
        public int passed, failed;
        public List<string> checks = new List<string>();
        public List<string> notes = new List<string>();
    }

    static Report report;

    static void Check(bool ok, string what)
    {
        if (ok) report.passed++; else report.failed++;
        report.checks.Add((ok ? "ok   " : "FAIL ") + what);
    }

    static string F(float v) => v.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture);

    [MenuItem("FrontRooms/Map/Test the Relay's wall traces (W1)")]
    public static void Run() => Execute(false);

    public static void RunBatch() => Execute(true);

    static void Execute(bool throwOnFail)
    {
        report = new Report();
        GameObject root = null;
        var watch = System.Diagnostics.Stopwatch.StartNew();
        try
        {
            root = new GameObject("RELAY TRACE TEST") { hideFlags = HideFlags.DontSave };
            root.transform.position = new Vector3(-57f * ModuleUnits.WorldPeriod, 0f, -27f * ModuleUnits.WorldPeriod);
            var world = root.AddComponent<FrontRoomsMapWorld>();
            world.Profile = FrontRoomsLevelProfiles.Resolve();
            world.BuildForCapture();
            Physics.SyncTransforms();
            var traces = root.AddComponent<FrontRoomsRelayTraces>();
            traces.BindForTools(world);
            Checks(world, traces);
        }
        catch (Exception e)
        {
            Check(false, "exception: " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace);
        }
        finally
        {
            if (root != null)
            {
                var t = root.GetComponent<FrontRoomsRelayTraces>();
                if (t != null) t.Unbind();
                var w = root.GetComponent<FrontRoomsMapWorld>();
                if (w != null) w.Release();
                UnityEngine.Object.DestroyImmediate(root);
            }
        }
        report.notes.Add("ran " + watch.Elapsed.TotalSeconds.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " s");
        var pass = report.failed == 0 && report.passed > 0;
        report.verdict = (pass ? "PASS" : "FAIL") + ": " + report.passed + " passed, " + report.failed + " failed";
        var path = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "relay-trace-tests.json");
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        File.WriteAllText(path, JsonUtility.ToJson(report, true));
        var text = "[RelayTraceTests] " + report.verdict + "\n" + string.Join("\n", report.checks) + "\n" + string.Join("\n", report.notes);
        if (pass) Debug.Log(text); else Debug.LogError(text);
        if (throwOnFail && !pass) throw new Exception(report.verdict);
    }

    sealed class Pick
    {
        public FrontRoomsLampCircuits.Key key;
        public List<GridCoord> cells = new List<GridCoord>();
        public Vector3 stand;
    }

    static void Checks(FrontRoomsMapWorld world, FrontRoomsRelayTraces traces)
    {
        var spawn = world.CellOf(world.SpawnWorldPosition);
        var far = world.CellCenter(new GridCoord(spawn.x + 400, spawn.y + 400));
        var lampsAtStart = world.LampOverrideCount;

        // Areas round the spawn that may take a trace: every traceable cell built, 4 or more of them.
        var picks = new List<Pick>();
        var seen = new HashSet<FrontRoomsLampCircuits.Key>();
        var scratch = new List<GridCoord>();
        for (var r = 0; r <= 14 && picks.Count < 16; r++)
        for (var y = spawn.y - r; y <= spawn.y + r && picks.Count < 16; y++)
        for (var x = spawn.x - r; x <= spawn.x + r && picks.Count < 16; x++)
        {
            if (Mathf.Max(Mathf.Abs(x - spawn.x), Mathf.Abs(y - spawn.y)) != r) continue;
            var c = new GridCoord(x, y);
            if (!world.IsBuilt(c)) continue;
            var key = traces.Areas.CircuitOf(c);
            if (!key.Valid || !seen.Add(key)) continue;
            if (traces.TraceableCellsOf(key, scratch) < 4) continue;
            var allBuilt = true;
            foreach (var cell in scratch) if (!world.IsBuilt(cell)) allBuilt = false;
            if (!allBuilt) continue;
            var p = new Pick { key = key, stand = world.CellCenter(scratch[0]) };
            p.cells.AddRange(scratch);
            picks.Add(p);
        }
        if (picks.Count < 9) { Check(false, "only " + picks.Count + " traceable areas round the spawn (9 wanted)"); return; }
        report.notes.Add(picks.Count + " traceable areas round the spawn " + spawn);

        var left = new List<FrontRoomsRelayTraces.TraceInfo>();
        var aged = new List<FrontRoomsRelayTraces.TraceInfo>();
        var removed = new List<FrontRoomsRelayTraces.TraceInfo>();
        var liveEdges = new List<bool>();
        var seenList = new List<FrontRoomsRelayTraces.TraceInfo>();
        var marks = new List<int>();
        var markPoints = new List<Vector3>();
        Action<FrontRoomsRelayTraces.TraceInfo> onLeft = i => left.Add(i);
        Action<FrontRoomsRelayTraces.TraceInfo> onAged = i => aged.Add(i);
        Action<FrontRoomsRelayTraces.TraceInfo> onRemoved = i => removed.Add(i);
        Action<bool> onLive = on => liveEdges.Add(on);
        Action<FrontRoomsRelayTraces.TraceInfo> onSeen = i => seenList.Add(i);
        Action<Vector3, int> onMark = (at, kind) => { marks.Add(kind); markPoints.Add(at); };
        FrontRoomsRelayTraces.TraceLeft += onLeft;
        FrontRoomsRelayTraces.TraceAged += onAged;
        FrontRoomsRelayTraces.TraceRemoved += onRemoved;
        FrontRoomsRelayTraces.LiveChanged += onLive;
        FrontRoomsRelayTraces.WallMarked += onMark;
        FrontRoomsRelayTraces.FreshTraceSeen += onSeen;
        try
        {
            TraceChecks(world, traces, picks, far, left, aged, removed);
            var traceMarks = 0;
            foreach (var k in marks) if (k == FrontRoomsRelayTraces.MarkTrace) traceMarks++;
            var liveMarksBefore = marks.Count - traceMarks;
            Check(traceMarks == left.Count && liveMarksBefore == 0,
                "WallMarked for the sound: one MarkTrace for each of " + left.Count + " TraceLeft (" + traceMarks + "), no MarkLive with the player far away (" + liveMarksBefore + ")");
            var marksBefore = marks.Count;
            LiveChecks(world, traces, spawn, far, liveEdges);
            var liveOn = 0;
            foreach (var on in liveEdges) if (on) liveOn++;
            var liveMarks = 0;
            var pointsOk = true;
            for (var i = marksBefore; i < marks.Count; i++)
            {
                if (marks[i] != FrontRoomsRelayTraces.MarkLive) continue;
                liveMarks++;
                if (Mathf.Abs(markPoints[i].y - world.transform.position.y - FrontRoomsRelayTraces.MarkHeight) > .01f) pointsOk = false;
            }
            Check(liveMarks >= liveOn && liveOn > 0 && liveMarks <= liveOn + 12 && pointsOk,
                "WallMarked for the sound: " + liveMarks + " MarkLive over " + liveOn + " live starts (one at each start, then one a cell or at half way, never a frame's worth), each 1.2 m up (" + pointsOk + ")");
            GlassCheck(world, traces, spawn);
            Check(world.LampOverrideCount == lampsAtStart, "no lamp touched: " + world.LampOverrideCount + " lamp overrides after every check (" + lampsAtStart + " before)");
            SeenChecks(world, traces, picks, far, left, seenList);
            S3GalleryChecks(world, traces, picks, far, left);
            // Last: it plants an EXIT on the map.
            ExclusionChecks(world, traces, spawn, left);
        }
        finally
        {
            FrontRoomsRelayTraces.TraceLeft -= onLeft;
            FrontRoomsRelayTraces.TraceAged -= onAged;
            FrontRoomsRelayTraces.TraceRemoved -= onRemoved;
            FrontRoomsRelayTraces.LiveChanged -= onLive;
            FrontRoomsRelayTraces.WallMarked -= onMark;
            FrontRoomsRelayTraces.FreshTraceSeen -= onSeen;
        }
    }

    static int CountKey(List<FrontRoomsRelayTraces.TraceInfo> list, FrontRoomsLampCircuits.Key key)
    {
        var n = 0;
        foreach (var i in list) if (i.key == key) n++;
        return n;
    }

    static void TraceChecks(FrontRoomsMapWorld world, FrontRoomsRelayTraces t, List<Pick> picks, Vector3 far,
        List<FrontRoomsRelayTraces.TraceInfo> left, List<FrontRoomsRelayTraces.TraceInfo> aged, List<FrontRoomsRelayTraces.TraceInfo> removed)
    {
        // One frame off the map, then on at the spot: the Relay's speed starts at 0 there (as an arrival does).
        void Off(float seconds)
        {
            for (var s = 0f; s < seconds - 1e-4f; s += Dt) t.TickForTools(Dt, false, far, far);
        }
        void Stand(Vector3 at, float seconds)
        {
            for (var s = 0f; s < seconds - 1e-4f; s += Dt) t.TickForTools(Dt, true, at, far);
        }
        // Back and forth along x round a spot at a speed (m/s), within its cell.
        var phase = 0f;
        void Pace(Vector3 at, float metresPerSecond, float seconds)
        {
            for (var s = 0f; s < seconds - 1e-4f; s += Dt)
            {
                phase += metresPerSecond * Dt;
                var swing = Mathf.PingPong(phase, 1f) - .5f;
                t.TickForTools(Dt, true, at + new Vector3(swing, 0f, 0f), far);
            }
        }

        // 1. Standing: the trace at presence 3.0 (180 frames), not before; TraceLeft once, its cells, presence held at 3.0.
        var a = picks[0];
        Off(Dt);
        Stand(a.stand, 177 * Dt);
        var pEarly = t.Presence(a.key);
        var leftEarly = CountKey(left, a.key);
        var frame = -1;
        for (var f = 178; f <= 184 && frame < 0; f++)
        {
            Stand(a.stand, Dt);
            if (CountKey(left, a.key) > 0) frame = f;
        }
        var info = left.Count > 0 ? left[left.Count - 1] : default(FrontRoomsRelayTraces.TraceInfo);
        Check(leftEarly == 0 && pEarly > 2.9f && pEarly < 3f && frame >= 180 && frame <= 182 && CountKey(left, a.key) == 1 && info.key == a.key && info.fresh
              && info.cells == a.cells.Count && t.FreshCount == 1 && t.IsFreshCell(a.cells[0]) && t.TraceOf(a.key) == 1 && t.Presence(a.key) == FrontRoomsRelayTraces.Threshold,
            "standing in " + a.key + " (" + a.cells.Count + " cells): presence " + F(pEarly) + " and no trace at 2.95 s; the trace on frame " + frame
            + " (3.0 s = 180), TraceLeft once with its cells, presence held at 3.0");
        Stand(a.stand, 1f);
        var lastInA = t.Clock;

        // 2. The step-in never marks the arrival: 1.5 s standing, then gone: no trace; off the map presence decays 0.1 / s.
        var b = picks[1];
        Off(Dt);
        Stand(b.stand, 1.5f);
        var pB = t.Presence(b.key);
        Off(5f);
        var pB5 = t.Presence(b.key);
        Check(CountKey(left, b.key) == 0 && Mathf.Abs(pB - 1.5f) < .05f && Mathf.Abs(pB5 - (pB - .5f)) < .02f,
            "the step-in: 1.5 s standing in " + b.key + " gives " + F(pB) + " and no trace; 5 s off the map it decays to " + F(pB5) + " (0.1 / s)");

        // 3. Slow work (1.5 m/s inside one cell): 0.6 / s, the trace near 5 s, not before 4.8 s.
        var c = picks[2];
        Off(Dt);
        Pace(c.stand, 1.5f, 4.8f);
        var cEarly = CountKey(left, c.key);
        var cAt = -1f;
        var t0 = t.Clock;
        for (var f = 0; f < 120 && cAt < 0f; f++)
        {
            Pace(c.stand, 1.5f, Dt);
            if (CountKey(left, c.key) > 0) cAt = t.Clock - t0 + 4.8f;
        }
        Check(cEarly == 0 && cAt >= 4.85f && cAt <= 5.5f, "slow work at 1.5 m/s in " + c.key + ": no trace by 4.8 s, the trace at " + F(cAt) + " s (0.6 / s, the speed's 0.25 s settle)");

        // 4. Travel (3 m/s, already moving) gains nothing, however long.
        var d = picks[3];
        Pace(world.CellCenter(new GridCoord(world.CellOf(d.stand).x + 40, world.CellOf(d.stand).y)), 3f, 1.5f);
        Pace(d.stand, 3f, 10f);
        var pD = t.Presence(d.key);
        Check(pD < .01f && CountKey(left, d.key) == 0, "travel at 3 m/s for 10 s in " + d.key + ": presence " + F(pD) + ", no trace");

        // 5. Off the map: nothing gathers.
        var e = picks[4];
        for (var s = 0f; s < 10f; s += Dt) t.TickForTools(Dt, false, e.stand, far);
        Check(t.Presence(e.key) == 0f && CountKey(left, e.key) == 0, "off the map at " + e.key + " for 10 s: presence 0, no trace");

        // 6. The fresh hold: A ages between its last dwell + 45 and + 90 s, once; then old, presence 0.
        var agedAt = -1f;
        for (var s = 0f; s < 100f && agedAt < 0f; s += Dt)
        {
            t.TickForTools(Dt, false, far, far);
            if (CountKey(aged, a.key) > 0) agedAt = t.Clock - lastInA;
        }
        Check(agedAt >= FrontRoomsRelayTraces.FreshMin - Dt && agedAt <= FrontRoomsRelayTraces.FreshMax + Dt && CountKey(aged, a.key) == 1 && t.TraceOf(a.key) == 2
              && !t.IsFreshCell(a.cells[0]) && t.IsTraceCell(a.cells[0]) && t.Presence(a.key) == 0f,
            "the hold: " + a.key + " aged " + F(agedAt) + " s after its last dwell (45-90), once; old, still a trace cell, presence 0");

        // 7. Never ageing while the Relay is in it: a fresh trace in G, the Relay back in it (travelling, no dwell) past the due
        //    time: no ageing until it leaves.
        var g = picks[5];
        Off(Dt);
        Stand(g.stand, 3.2f);
        Off(Dt);
        var due = t.FreshUntil(g.key);
        var reached = !float.IsInfinity(due) && CountKey(left, g.key) == 1;
        var outside = world.CellCenter(new GridCoord(world.CellOf(g.stand).x + 40, world.CellOf(g.stand).y));
        while (reached && t.Clock < due - 2f) t.TickForTools(Dt, true, outside, far);
        Pace(outside, 3f, 1f);
        Pace(g.stand, 3f, 4f);
        var whileIn = CountKey(aged, g.key);
        var stillFresh = t.TraceOf(g.key) == 1;
        Pace(outside, 3f, .5f);
        Check(reached && whileIn == 0 && stillFresh && CountKey(aged, g.key) == 1,
            "never while in it: " + g.key + " due at +" + F(due - t.Clock) + "; the Relay travelling in it past the due time keeps it fresh (" + stillFresh + "), it ages as it leaves ("
            + CountKey(aged, g.key) + ")");

        // 8. The Away moment: an ageing due within 3 s of it moves to 3-5 s after it.
        var j = picks[6];
        Off(Dt);
        Stand(j.stand, 3.2f);
        Off(Dt);
        var jDue = t.FreshUntil(j.key);
        while (!float.IsInfinity(jDue) && t.Clock < jDue - 1f) t.TickForTools(Dt, true, outside, far);
        var awayAt = t.Clock;
        float jAged = -1f;
        for (var s = 0f; s < 8f && jAged < 0f; s += Dt)
        {
            t.TickForTools(Dt, false, far, far);
            if (CountKey(aged, j.key) > 0) jAged = t.Clock - awayAt;
        }
        Check(!float.IsInfinity(jDue) && jAged >= FrontRoomsRelayTraces.AwayClear - Dt && jAged <= FrontRoomsRelayTraces.AwayClear + FrontRoomsRelayTraces.AwayPush + Dt,
            "the Away moment: " + j.key + " due 1 s after the Relay left the map aged " + F(jAged) + " s after it (3-5)");

        // 9. Reset: every trace, fresh or old, removed once; nothing fresh.
        var before = t.TraceCount;
        var removedBefore = removed.Count;
        t.Reset();
        var after = 0;
        foreach (var p in picks) if (t.TraceOf(p.key) != 0) after++;
        Check(before >= 3 && removed.Count - removedBefore == before && after == 0 && t.FreshCount == 0 && t.TraceCount == 0,
            "Reset: " + (removed.Count - removedBefore) + " TraceRemoved for " + before + " traces, none left");

        // 10. The cap: 6 fresh; the seventh waits while every one was dwelt in within 20 s, then the earliest ages early and it is left.
        var leftBefore = left.Count;
        for (var i = 0; i < 6; i++)
        {
            Off(Dt);
            Stand(picks[7 + i < picks.Count ? 7 + i : i].stand, 3.05f);
        }
        var six = t.FreshCount;
        var first = picks[7 < picks.Count ? 7 : 0];
        var seventh = picks[(13 < picks.Count) ? 13 : 6];
        var distinct = true;
        for (var i = 0; i < 6; i++) if (picks[7 + i < picks.Count ? 7 + i : i].key == seventh.key) distinct = false;
        Off(Dt);
        Stand(seventh.stand, 3.1f);
        var waited = t.TraceOf(seventh.key) == 0 && t.FreshCount == 6 && Mathf.Abs(t.Presence(seventh.key) - FrontRoomsRelayTraces.Threshold) < 1e-4f;
        Stand(seventh.stand, 2.5f);
        var capOk = t.TraceOf(seventh.key) == 1 && t.FreshCount == 6 && t.TraceOf(first.key) == 2;
        Check(picks.Count >= 14 && distinct && six == 6 && left.Count - leftBefore == 7 && waited && capOk,
            "the cap: 6 fresh (" + six + "); the seventh in " + seventh.key + " waits at presence 3.0 while all 6 were dwelt in within 20 s (" + waited
            + "), then " + first.key + " ages early and the seventh is left, still 6 fresh (" + capOk + ")");
        t.Reset();
    }

    // FreshTraceSeen (the codex's rule 2): nothing from 100 m away; facing a wall of a fresh trace from inside it, once; still once
    // after a second more. LeaveTraceAt: a fresh trace at once (TraceLeft), refused while it is fresh.
    static void SeenChecks(FrontRoomsMapWorld world, FrontRoomsRelayTraces t, List<Pick> picks, Vector3 far,
        List<FrontRoomsRelayTraces.TraceInfo> left, List<FrontRoomsRelayTraces.TraceInfo> seen)
    {
        t.Reset();
        var camGo = new GameObject("RELAY TRACE TEST / view") { hideFlags = HideFlags.DontSave };
        try
        {
            var cam = camGo.AddComponent<Camera>();
            cam.enabled = false;
            cam.fieldOfView = 76f;
            cam.aspect = 16f / 9f;
            cam.nearClipPlane = .06f;
            cam.farClipPlane = 80f;
            t.ViewCamera = cam;
            // A traced area with a Wall face on one of its cells: the eye at that cell's centre, 1.6 m up, toward the face 2.1 m up.
            Pick a = null;
            Vector3 eye = Vector3.zero, face = Vector3.zero;
            foreach (var p in picks)
            {
                foreach (var cell in p.cells)
                {
                    for (var k = 0; k < 4 && a == null; k++)
                    {
                        var n = new GridCoord(cell.x + (k == 0 ? 1 : k == 1 ? -1 : 0), cell.y + (k == 2 ? 1 : k == 3 ? -1 : 0));
                        if (world.Cache.Edge(cell, n) != EdgeKind.Wall) continue;
                        a = p;
                        eye = world.CellCenter(cell) + Vector3.up * 1.6f;
                        face = (world.CellCenter(cell) + world.CellCenter(n)) * .5f + Vector3.up * 2.1f;
                    }
                    if (a != null) break;
                }
                if (a != null) break;
            }
            if (a == null) { Check(false, "seen: no picked area has a wall face"); return; }
            var leftBefore = left.Count;
            camGo.transform.SetPositionAndRotation(far + Vector3.up * 1.6f, Quaternion.identity);
            var made = t.LeaveTraceAt(a.cells[0]);
            var again = t.LeaveTraceAt(a.cells[0]);
            for (var s = 0f; s < 1f; s += Dt) t.TickForTools(Dt, false, far, far);
            var farSeen = seen.Count;
            camGo.transform.SetPositionAndRotation(eye, Quaternion.LookRotation(face - eye, Vector3.up));
            for (var s = 0f; s < .6f; s += Dt) t.TickForTools(Dt, false, far, far);
            var nearSeen = seen.Count;
            for (var s = 0f; s < 1f; s += Dt) t.TickForTools(Dt, false, far, far);
            var stillOnce = seen.Count;
            Check(made && !again && left.Count - leftBefore == 1 && left[left.Count - 1].key == a.key && t.TraceOf(a.key) == 1
                  && farSeen == 0 && nearSeen == 1 && stillOnce == 1 && seen[0].key == a.key,
                "LeaveTraceAt " + a.key + ": a fresh trace at once (" + made + "), refused while fresh (" + !again + "); FreshTraceSeen none from 100 m (" + farSeen
                + "), once facing its wall from inside (" + nearSeen + "), still once a second later (" + stillOnce + ")");
            // Marks: the fresh trace, not live, centred on it, its radius within 12 m, strength falling with its age; S3's hook leaves another.
            var m = t.Marks.Count == 1 ? t.Marks[0] : default(FrontRoomsRelayTraces.ThreatMark);
            var markOk = t.Marks.Count == 1 && !m.live && m.key == a.key && m.radius > 0f && m.radius <= FrontRoomsRelayTraces.TraceRadiusMax && m.ageSeconds > 2f
                && m.strength01 > 0f && m.strength01 < 1f && Vector3.Distance(m.position, left[left.Count - 1].centre) < 1e-3f;
            Pick b = null;
            foreach (var p in picks) if (b == null && p.key != a.key) b = p;
            var leftS3 = left.Count;
            var s3Point = Vector3.zero;
            var s3Marks = 0;
            Action<Vector3, int> onS3Mark = (at, kind) => { if (kind == FrontRoomsRelayTraces.MarkTrace) { s3Point = at; s3Marks++; } };
            FrontRoomsRelayTraces.WallMarked += onS3Mark;
            try
            {
                if (b != null) t.SetPieceLeftSpotForTools(b.stand, true);
            }
            finally
            {
                FrontRoomsRelayTraces.WallMarked -= onS3Mark;
            }
            var s3AtFeet = b != null && s3Marks == 1 && Vector3.Distance(s3Point, b.stand + Vector3.up * FrontRoomsRelayTraces.MarkHeight) < 1e-3f;
            var s3 = b != null && left.Count == leftS3 + 1 && left[left.Count - 1].key == b.key && t.Marks.Count == 1;
            t.TickForTools(Dt, false, far, far);
            var s3MarkList = t.Marks.Count == 2 && t.Marks[1].key == (b != null ? b.key : default(FrontRoomsLampCircuits.Key));
            Check(markOk && s3 && s3MarkList && s3AtFeet,
                "Marks: one for the fresh trace (not live, its centre, radius " + F(m.radius) + " m, age " + F(m.ageSeconds) + " s, strength " + F(m.strength01) + ") (" + markOk
                + "); S3's SetPieceLeftSpot leaves a trace in " + (b != null ? b.key.ToString() : "-") + " (" + s3 + "), its one MarkTrace at the feet 1.2 m up (" + s3AtFeet
                + "), a second mark after the next tick (" + s3MarkList + ")");
        }
        finally
        {
            t.ViewCamera = null;
            UnityEngine.Object.DestroyImmediate(camGo);
            t.Reset();
        }
    }

    // S3's own trace (option (b), 2026-12-19): the gallery cells near the spot, G0-G2 at the glass and G3-G6 at the stand, with no
    // 4-cell minimum. The selection on built layouts (west, short, none); the exception's path with 3 cells of an area (left, just those
    // cells, refused while fresh); and the set piece's own call on this map's gallery when it has one.
    static void S3GalleryChecks(FrontRoomsMapWorld world, FrontRoomsRelayTraces t, List<Pick> picks, Vector3 far, List<FrontRoomsRelayTraces.TraceInfo> left)
    {
        t.Reset();
        var cells = new List<GridCoord>();
        var l = new StartGroupLayout { station = new CellRect(10, 10, 4, 4), gallerySide = -1, galleryRow = 2, galleryLength = 8, galleryArchSide = 1 };
        var glass = FrontRoomsRelayTraces.S3GalleryCellsOf(l, true, cells) == 3 && cells[0] == l.Gallery(0) && cells[2] == l.Gallery(2) && cells[0] == new GridCoord(9, 12);
        var stand = FrontRoomsRelayTraces.S3GalleryCellsOf(l, false, cells) == 4 && cells[0] == l.Gallery(3) && cells[3] == l.Gallery(6);
        l.galleryLength = 6;
        var shortStand = FrontRoomsRelayTraces.S3GalleryCellsOf(l, false, cells) == 3 && cells[2] == l.Gallery(5);
        l.gallerySide = 0;
        var none = FrontRoomsRelayTraces.S3GalleryCellsOf(l, true, cells) == 0 && cells.Count == 0;
        // The exception's path: 3 cells of a traceable area (fewer than the rule's 4), stored under that area.
        var a = picks[0];
        var three = new List<GridCoord> { a.cells[0], a.cells[1], a.cells[2] };
        var leftBefore = left.Count;
        var made = t.LeaveTraceCellsForTools(a.cells[0], false, three);
        var info = left.Count > leftBefore ? left[left.Count - 1] : default(FrontRoomsRelayTraces.TraceInfo);
        var only = made && info.cells == 3 && info.key == FrontRoomsRelayTraces.S3Key(a.cells[0], false) && info.key != a.key && t.IsFreshCell(a.cells[0])
            && t.IsFreshCell(a.cells[2]) && !t.IsFreshCell(a.cells[3]);
        var again = t.LeaveTraceCellsForTools(a.cells[0], false, three);
        t.Reset();
        Check(glass && stand && shortStand && none && only && !again,
            "S3's own trace (b): G0-G2 at the glass (" + glass + "), G3-G6 at the stand (" + stand + "), G3-G5 on a 6-cell gallery (" + shortStand + "), none without one ("
            + none + "); 3 cells of " + a.key + " left as one trace under S3's own key with just those cells, no 4-cell minimum (" + only + "), refused while fresh (" + !again + ")");
        S3OnGallery(far, left);
    }

    // The set piece's own call on a real floor-1 gallery (planned as the set piece's rows plan one): the stand's trace on G3-G6, the
    // glass's on G0-G2, each MarkTrace at the feet; a Relay lingering in a maze cell of the stand's block leaves that block its own
    // trace and does not touch S3's; S3's trace does not age while the Relay stands on one of its cells, and ages once it leaves.
    static void S3OnGallery(Vector3 far, List<FrontRoomsRelayTraces.TraceInfo> left)
    {
        var roots = new List<GameObject>();
        var why = "";
        var marks = new List<Vector3>();
        Action<Vector3, int> onMark = (at, kind) => { if (kind == FrontRoomsRelayTraces.MarkTrace) marks.Add(at); };
        var wasGallery = FrontRoomsStartGroup.GalleryOn;
        FrontRoomsRelayTraces.WallMarked += onMark;
        try
        {
            FrontRoomsStartGroup.GalleryOn = true;
            var profile = FrontRoomsLevelProfiles.Resolve();
            var module = profile.StationData();
            var template = StartGroupTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out var tw);
            FrontRoomsMapWorld w = null;
            if (template == null) why = "no station template: " + tw;
            var doorX = Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize);
            for (var s = 0; s < 12 && template != null && w == null; s++)
            {
                var root = new GameObject("RELAY TRACE TEST / gallery " + s) { hideFlags = HideFlags.DontSave };
                roots.Add(root);
                root.transform.position = new Vector3((-61f - 2f * s) * ModuleUnits.WorldPeriod, 0f, -27f * ModuleUnits.WorldPeriod);
                var candidate = root.AddComponent<FrontRoomsMapWorld>();
                candidate.Profile = profile;
                candidate.BuildForCapture();
                candidate.NextFloor(20261219 + s, 1, new RectInt(0, 0, 0, 0), default(GridCoord));
                var plan = FrontRoomsStartGroup.Plan(candidate.Cache, template, new GridCoord(doorX, 2));
                if (!plan.Ready || plan.gallery == null) { why += (20261219 + s) + ": " + (plan.Ready ? plan.galleryWhy : plan.error) + "; "; continue; }
                var lay = plan.layout;
                candidate.SetStartArea(new RectInt(lay.door.x - FrontRoomsStartGroup.StripHalfCells, lay.door.y - 8, FrontRoomsStartGroup.StripHalfCells * 2 + 1, 8), lay.door);
                if (!candidate.SetStation(plan, module)) { why += (20261219 + s) + ": SetStation refused; "; continue; }
                candidate.SetExitArea(plan.exit.exitCell);
                if (candidate.HasStation && candidate.StationLayout.HasGallery) w = candidate;
            }
            if (w == null) { Check(false, "S3 on a real gallery: none planned in 12 seeds (" + why + ")"); return; }
            var t = w.gameObject.AddComponent<FrontRoomsRelayTraces>();
            t.BindForTools(w);
            var g = w.StationLayout;
            var standCell = g.Gallery(Mathf.Min(4, g.galleryLength - 1));
            var standFeet = w.CellCenter(standCell);
            var glassFeet = w.CellCenter(g.Gallery(0));
            var n0 = left.Count;
            marks.Clear();
            t.SetPieceLeftSpotForTools(standFeet, false);
            t.SetPieceLeftSpotForTools(glassFeet, true);
            var s3 = new List<FrontRoomsRelayTraces.TraceInfo>();
            for (var i = n0; i < left.Count; i++) s3.Add(left[i]);
            var want = Mathf.Min(FrontRoomsRelayTraces.S3StandLast, g.galleryLength - 1) - FrontRoomsRelayTraces.S3StandFirst + 1;
            var standKey = FrontRoomsRelayTraces.S3Key(standCell, false);
            var glassKey = FrontRoomsRelayTraces.S3Key(g.Gallery(0), true);
            var cellsOk = s3.Count == 2 && s3[0].key == standKey && s3[0].cells == want && s3[1].key == glassKey && s3[1].cells == FrontRoomsRelayTraces.S3GlassLast + 1;
            var freshOk = true;
            for (var i = 0; i < g.galleryLength && i <= FrontRoomsRelayTraces.S3StandLast; i++) if (!t.IsFreshCell(g.Gallery(i))) freshOk = false;
            var feetOk = marks.Count == 2 && Vector3.Distance(marks[0], standFeet + Vector3.up * FrontRoomsRelayTraces.MarkHeight) < 1e-3f
                && Vector3.Distance(marks[1], glassFeet + Vector3.up * FrontRoomsRelayTraces.MarkHeight) < 1e-3f;
            // A maze cell off the gallery in a block that holds S3's cells (the stand's first) and may take a trace: the Relay lingers there 3.2 s.
            var blockKey = default(FrontRoomsLampCircuits.Key);
            var blockCells = new List<GridCoord>();
            GridCoord? maze = null;
            for (var i = Mathf.Min(FrontRoomsRelayTraces.S3StandLast, g.galleryLength - 1); i >= 0 && !maze.HasValue; i--)
            {
                var k = t.Areas.CircuitOf(g.Gallery(i));
                t.TraceableCellsOf(k, blockCells);
                foreach (var c in blockCells)
                    if (!maze.HasValue && !g.InGallery(c)) { maze = c; blockKey = k; }
            }
            // Marks after a tick: the two S3 traces, each flagged s3, TraceCellsOf giving their exact cells.
            t.TickForTools(1f / 60f, false, far, far);
            var markCells = new List<GridCoord>();
            var marksOk = t.Marks.Count == 2;
            for (var i = 0; i < t.Marks.Count && marksOk; i++)
                marksOk = t.Marks[i].s3 && t.TraceCellsOf(t.Marks[i].key, markCells) == (t.Marks[i].key == standKey ? want : FrontRoomsRelayTraces.S3GlassLast + 1);
            var dueBefore = t.FreshUntil(standKey);
            var mazeOk = false;
            var mazeText = "no maze cell in a block holding S3's cells";
            var mazeFreshBefore = maze.HasValue && t.IsFreshCell(maze.Value);
            if (maze.HasValue)
            {
                var spot = w.CellCenter(maze.Value);
                for (var k = 0; k < 2; k++) t.TickForTools(1f / 60f, false, far, far);
                for (var f = 0; f < 195; f++) t.TickForTools(1f / 60f, true, spot, far);
                for (var k = 0; k < 2; k++) t.TickForTools(1f / 60f, false, far, far);
                var blockTraced = t.TraceOf(blockKey) == 1;
                var dueAfter = t.FreshUntil(standKey);
                mazeOk = !mazeFreshBefore && blockTraced && Mathf.Abs(dueAfter - dueBefore) < 1e-3f;
                mazeText = "a Relay lingering 3.2 s at " + maze.Value + " (off the gallery) leaves its block " + blockKey + " its own trace (" + blockTraced + "), S3's stand trace due the same ("
                    + (Mathf.Abs(dueAfter - dueBefore) < 1e-3f) + ", fresh at the cell before: " + mazeFreshBefore + ")";
            }
            // The ageing guard: the Relay moving on a cell of S3's stand trace past its due time keeps it fresh; it ages once it walks
            // off its cells (on the map: leaving the map would be the Away moment, which pushes a due ageing by 3-5 s).
            var due = t.FreshUntil(standKey);
            var heldFresh = false;
            var agedAfter = false;
            if (!float.IsInfinity(due))
            {
                for (var guard = 0; t.Clock < due - 2f && guard < 60 * 120; guard++) t.TickForTools(1f / 60f, false, far, far);
                var phase = 0f;
                for (var f = 0; f < 60 * 4; f++)
                {
                    phase += 3f / 60f;
                    t.TickForTools(1f / 60f, true, standFeet + new Vector3(0f, 0f, Mathf.PingPong(phase, 1f) - .5f), far);
                }
                heldFresh = t.TraceOf(standKey) == 1;
                for (var f = 0; f < 6; f++) t.TickForTools(1f / 60f, true, glassFeet, far);
                agedAfter = t.TraceOf(standKey) == 2;
            }
            Check(cellsOk && freshOk && feetOk && marksOk && mazeOk && heldFresh && agedAfter,
                "S3 on a real gallery (" + (g.gallerySide < 0 ? "west" : "east") + " wall, " + g.galleryLength + " cells): the stand's trace " + (s3.Count > 0 ? s3[0].cells.ToString() : "-")
                + " cells under its own key, the glass's " + (s3.Count > 1 ? s3[1].cells.ToString() : "-") + " (" + cellsOk + "), G0-G" + Mathf.Min(FrontRoomsRelayTraces.S3StandLast, g.galleryLength - 1)
                + " fresh (" + freshOk + "), each MarkTrace at the feet (" + feetOk + "), two marks flagged s3 with their cells (" + marksOk + "); " + mazeText + "; past its due with the Relay on it still fresh (" + heldFresh
                + "), aged once it left (" + agedAfter + ")");
        }
        finally
        {
            FrontRoomsRelayTraces.WallMarked -= onMark;
            FrontRoomsStartGroup.GalleryOn = wasGallery;
            foreach (var r in roots)
            {
                if (r == null) continue;
                var tr = r.GetComponent<FrontRoomsRelayTraces>();
                if (tr != null) tr.Unbind();
                var wr = r.GetComponent<FrontRoomsMapWorld>();
                if (wr != null) wr.Release();
                UnityEngine.Object.DestroyImmediate(r);
            }
        }
    }

    // Cells that never take a trace, with an EXIT planted in the chunk east of the spawn's (X reserved, N's 5 x 5 the Approach): over
    // every area round the spawn no traceable cell is one, a block keeps its others (never 1-3), a room or the station holding one
    // takes none; LeaveTraceAt at N leaves exactly the area's other cells, or nothing for a room.
    static void ExclusionChecks(FrontRoomsMapWorld world, FrontRoomsRelayTraces t, GridCoord spawn, List<FrontRoomsRelayTraces.TraceInfo> left)
    {
        var chunk = MapGrid.ChunkOf(spawn);
        var o = MapGrid.ChunkOrigin(new GridCoord(chunk.x + 1, chunk.y));
        var x = new GridCoord(o.x + 3, o.y + 3);
        world.SetExitArea(x);
        var nCell = new GridCoord(x.x, x.y - 1);
        var planted = t.NeverTraces(x) && t.NeverTraces(nCell) && t.NeverTraces(new GridCoord(nCell.x + 2, nCell.y - 2)) && world.InExitApproach(new GridCoord(nCell.x - 2, nCell.y + 2));
        var seen = new HashSet<FrontRoomsLampCircuits.Key>();
        var cells = new List<GridCoord>();
        var traceable = new List<GridCoord>();
        int areas = 0, withNever = 0, bad = 0;
        var why = new List<string>();
        for (var y = spawn.y - 24; y <= spawn.y + 24; y++)
        for (var xx = spawn.x - 24; xx <= spawn.x + 24; xx++)
        {
            var key = t.Areas.CircuitOf(new GridCoord(xx, y));
            if (!key.Valid || !seen.Add(key)) continue;
            areas++;
            t.Areas.CellsOf(key, cells);
            t.TraceableCellsOf(key, traceable);
            var never = 0;
            foreach (var cell in cells) if (t.NeverTraces(cell)) never++;
            foreach (var cell in traceable) if (t.NeverTraces(cell)) { bad++; if (why.Count < 4) why.Add(key + " takes " + cell); }
            if (never == 0) continue;
            withNever++;
            var want = key.kind == FrontRoomsLampCircuits.Kind.Block && cells.Count - never > FrontRoomsLampCircuits.FragmentCells ? cells.Count - never : 0;
            if (traceable.Count != want) { bad++; if (why.Count < 4) why.Add(key + " (" + key.kind + ", " + cells.Count + " cells, " + never + " never) takes " + traceable.Count + ", not " + want); }
        }
        // At N: the area's other cells, or nothing.
        var keyN = t.Areas.CircuitOf(nCell);
        var expect = t.TraceableCellsOf(keyN, traceable);
        var leftBefore = left.Count;
        var made = t.LeaveTraceAt(nCell);
        var got = new List<GridCoord>();
        t.TraceCellsOf(keyN, got);
        var gotNever = 0;
        foreach (var cell in got) if (t.NeverTraces(cell)) gotNever++;
        var atN = expect > 0 ? made && got.Count == expect && gotNever == 0 && left.Count - leftBefore == 1 : !made && got.Count == 0 && left.Count == leftBefore;
        Check(planted && areas > 20 && withNever > 0 && bad == 0 && atN,
            "cells that never take one (an EXIT planted at " + x + "; X reserved, N's 5 x 5: " + planted + "): " + areas + " areas, " + withNever + " holding such cells, " + bad
            + " wrong; at N " + keyN + " (" + keyN.kind + ") a trace of " + got.Count + " cells, " + expect + " expected, none of them such a cell (" + atN + ")"
            + (why.Count > 0 ? " (" + string.Join("; ", why) + ")" : ""));
    }

    // Rule 11 (Red 2026-12-19 19:5x, A113: "or through glass"): a window edge between two built cells reads as open for Live by default
    // (LiveThroughGlass on), as a wall with it off.
    static void GlassCheck(FrontRoomsMapWorld world, FrontRoomsRelayTraces t, GridCoord spawn)
    {
        GridCoord? a = null, b = null;
        for (var y = spawn.y - 24; y <= spawn.y + 24 && !a.HasValue; y++)
        for (var x = spawn.x - 24; x <= spawn.x + 24 && !a.HasValue; x++)
        {
            var c = new GridCoord(x, y);
            if (!world.IsBuilt(c)) continue;
            for (var k = 0; k < 2 && !a.HasValue; k++)
            {
                var n = new GridCoord(c.x + (k == 0 ? 1 : 0), c.y + (k == 1 ? 1 : 0));
                if (world.IsBuilt(n) && world.Cache.Edge(c, n) == EdgeKind.Window) { a = c; b = n; }
            }
        }
        if (!a.HasValue) { report.notes.Add("live through glass: no window edge within 24 cells of the spawn; the switch was not exercised"); return; }
        var was = FrontRoomsRelayTraces.LiveThroughGlass;
        try
        {
            FrontRoomsRelayTraces.LiveThroughGlass = false;
            var off = t.OpenBetween(world.CellCenter(a.Value), world.CellCenter(b.Value));
            FrontRoomsRelayTraces.LiveThroughGlass = true;
            var on = t.OpenBetween(world.CellCenter(a.Value), world.CellCenter(b.Value));
            Check(!off && on && was, "live through glass (rule 11, A113): the window edge " + a.Value + "|" + b.Value + " is open by default (" + was
                + "), a wall with LiveThroughGlass off (" + !off + ") and open with it on (" + on + ")");
        }
        finally
        {
            FrontRoomsRelayTraces.LiveThroughGlass = was;
        }
    }

    // Live: an open run of cells (open edges and arches only) along x or y; a wall and a door between neighbours.
    static void LiveChecks(FrontRoomsMapWorld world, FrontRoomsRelayTraces t, GridCoord spawn, Vector3 far, List<bool> edges)
    {
        GridCoord[] dirs = { new GridCoord(1, 0), new GridCoord(0, 1) };
        GridCoord runStart = default;
        GridCoord runDir = default;
        var runLength = 0;
        GridCoord? wallA = null, wallB = null, doorA = null, doorB = null;
        for (var y = spawn.y - 16; y <= spawn.y + 16; y++)
        for (var x = spawn.x - 16; x <= spawn.x + 16; x++)
        {
            var c = new GridCoord(x, y);
            if (!world.IsBuilt(c)) continue;
            foreach (var dir in dirs)
            {
                var n = new GridCoord(c.x + dir.x, c.y + dir.y);
                if (!world.IsBuilt(n)) continue;
                var k = world.Cache.Edge(c, n);
                if (k == EdgeKind.Wall && !wallA.HasValue) { wallA = c; wallB = n; }
                if (k == EdgeKind.Door && !doorA.HasValue && world.PassageBetween(c, n) != FrontRoomsMapWorld.Passage.Open) { doorA = c; doorB = n; }
                var len = 1;
                var cur = c;
                while (len < 8)
                {
                    var nx = new GridCoord(cur.x + dir.x, cur.y + dir.y);
                    if (!world.IsBuilt(nx)) break;
                    var kk = world.Cache.Edge(cur, nx);
                    if ((kk != EdgeKind.Open && kk != EdgeKind.Arch) || world.PassageBetween(cur, nx) != FrontRoomsMapWorld.Passage.Open) break;
                    cur = nx;
                    len++;
                }
                if (len > runLength) { runLength = len; runStart = c; runDir = dir; }
            }
        }
        if (runLength < 5) { Check(false, "live: no open run of 5 cells near the spawn (" + runLength + ")"); return; }
        var player = world.CellCenter(runStart);
        Vector3 Along(float metres) => player + new Vector3(runDir.x, 0f, runDir.y) * metres;
        var reach = (runLength - 1) * MapGrid.CellSize;
        var edgesBefore = edges.Count;
        void Hold(Vector3 relay, bool onMap, float seconds)
        {
            for (var s = 0f; s < seconds - 1e-4f; s += Dt) t.TickForTools(Dt, onMap, relay, player);
        }

        // On the open run: live at 9 m (near 0.25); not at 12.3 m from off; held at 12.3 m once on; off at 12.7 m.
        Hold(far, false, .1f);
        Hold(Along(Mathf.Min(9f, reach)), true, .2f);
        var at9 = t.Live && Mathf.Abs(t.LiveNear - (1f - Mathf.Min(9f, reach) / 12f)) < .02f;
        var liveMark = t.Marks.Count > 0 && t.Marks[0].live && Mathf.Abs(t.Marks[0].strength01 - t.LiveNear) < 1e-4f && t.Marks[0].radius == FrontRoomsRelayTraces.LiveRadius
            && Vector3.Distance(t.Marks[0].position, t.TrailPosition) < 1e-3f;
        var hysteresis = "n/a (run " + F(reach) + " m)";
        var hold = true;
        if (reach >= 12.8f)
        {
            Hold(far, false, .1f);
            Hold(Along(12.3f), true, .2f);
            var offFrom = !t.Live;
            Hold(Along(11f), true, .2f);
            var on11 = t.Live;
            Hold(Along(12.3f), true, .2f);
            var held = t.Live;
            Hold(Along(12.7f), true, .2f);
            var off127 = !t.Live;
            hold = offFrom && on11 && held && off127;
            hysteresis = "12.3 m from off " + offFrom + ", 11 m " + on11 + ", back to 12.3 m held " + held + ", 12.7 m off " + off127;
        }
        // Off the map: never live.
        Hold(Along(6f), false, .2f);
        var offMap = !t.Live;
        // The trail follows 0.75 s behind.
        Hold(Along(3f), true, .5f);
        Hold(Along(6f), true, TrailCheckSeconds);
        var trailShare = Vector3.Distance(t.TrailPosition, Along(3f)) / 3f;
        var trailOk = t.TrailValid && Mathf.Abs(trailShare - (1f - Mathf.Exp(-TrailCheckSeconds / FrontRoomsRelayTraces.TrailSeconds))) < .05f;
        Check(at9 && liveMark && hold && offMap && trailOk,
            "live on an open run of " + runLength + " cells: 9 m on (" + at9 + "), Marks[0] the live mark at the trail with strength LiveNear (" + liveMark + "); " + hysteresis + "; off the map off (" + offMap
            + "); the trail " + F(trailShare) + " of the way after 0.75 s (" + trailOk + ")");

        // Never through a wall or a shut door, however near.
        var wallOk = !wallA.HasValue;
        if (wallA.HasValue)
        {
            player = world.CellCenter(wallA.Value);
            Hold(far, false, .1f);
            Hold(world.CellCenter(wallB.Value), true, .2f);
            wallOk = !t.Live && !t.OpenBetween(player, world.CellCenter(wallB.Value));
        }
        var doorOk = !doorA.HasValue;
        if (doorA.HasValue)
        {
            player = world.CellCenter(doorA.Value);
            Hold(far, false, .1f);
            Hold(world.CellCenter(doorB.Value), true, .2f);
            doorOk = !t.Live;
        }
        Hold(far, false, .1f);
        var onEdges = 0;
        var offEdges = 0;
        for (var i = edgesBefore; i < edges.Count; i++) { if (edges[i]) onEdges++; else offEdges++; }
        Check(wallA.HasValue && wallOk && doorOk && !t.Live && onEdges > 0 && onEdges == offEdges && onEdges <= 4,
            "never through a wall (" + (wallA.HasValue ? wallA.Value + "|" + wallB.Value + " " + wallOk : "none found") + ") or a shut door (" + (doorA.HasValue ? doorA.Value + "|" + doorB.Value + " " + doorOk : "none found")
            + "), 3 m apart; LiveChanged " + onEdges + " on and " + offEdges + " off, paired");
    }

    const float TrailCheckSeconds = .75f;
}
