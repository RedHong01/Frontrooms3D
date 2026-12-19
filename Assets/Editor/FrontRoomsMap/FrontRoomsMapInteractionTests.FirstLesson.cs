using System;
using System.Collections.Generic;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- A97 item 8, the first lesson (research/relay_pursuit/50_lamp_territory.md 4.1, 4.2) ----------
// FirstLessonRows runs the hunter's half on built maps (under FRONTROOMS_RELAY_V2). FirstLessonLockOn: inside the learning window a
// first lock-on comes within C37's 9 m only (10 m and 9.05 m: the meter held at the G3 gate's 0.9, "almost" played, no gate hold;
// 8.95 m and 8 m lock on); the window closed, 10 m locks on. FirstLessonSweep: inside the window the sweep's waypoint 1 stands at W
// 16-20 m (or today's 21-30 m, said so, when none fits), waypoints 2-4 at 21 m or more, the walk into waypoint 1 kept at W 16 m and
// reaching it; at the same spots without the window, today's 21-30 m. FirstLessonCloser (the guarantee, 12-17): sweeps the
// director's step moves nearer (about 20 m, about 12 m; inside the window one band nearer again) stand in the band they say,
// never nearer than asked, waypoints 2-4 at 21 m, a walk into a 10-14 m waypoint 1 kept at its 10 m floor. FirstLessonShow, the territory lamps on: a show circuit found
// on a clear line satisfies rules 1-5 checked apart from the hunter (seen from the player's eye through what the rule lets pass,
// 15-30 m straight from the feet and from that viewpoint, W 30 m or less, behind the player with no FLOW target and so is every
// cell its circuit would shed, those more than 2 cells off the player's cell, lit cells between and none shed, reachable with no
// shut door, LeaveTraceAt traces it and just the cells TraceableCellsOf names (CS5); the stop played out (the walk after the step-in's 1.5 s
// listen, the 4 s stand canvassing in the circuit, its shed marked show, ShowStopDone, the real call after); a show shed ends the
// tries, three cut short use them up and the mark goes each time; the territory lamps off: none is looked for and a dispatch's
// step-in is not held, while on it is tried; a first send held by the search with the player moved 21-30 walking cells off its
// placement is placed again and steps in on a rung's walking cells, never where it was, its try (or its skip) read from where it
// was placed again; the show's reach (FirstLessonReach, checked apart from the hunter): a dispatch placed where no show can be
// reached is skipped (not held, no try, one line, its counts the check's own) and opens the window of ShowTries encounters as a
// try would, after a first try its encounter counts, and a reachable one is held and searched as before, its none line carrying
// the last search's rejections; a held first send placed again during the hold (its rung lost after the hold's second search) is
// searched from its new cell within 0.5 s with no fresh arrive delay, the hold's 10 s running on (2026-12-11); the sight tests'
// cap is 32, a search testing at most that many candidates and counting the rest untested (2026-12-11); with an EXIT behind the
// player the pick and every cell its circuit would shed keep the FLOW field's far side and more than 2 cells off the way the first
// send's ladder keeps clear (FlowRoute: with no cue driver, the walking route from the player's cell to N), and rule 1's route
// toward N (the first cells of that way) never steps through a wall or glass nor takes a diagonal past a corner or a column, each
// step nearer N (2026-12-11). The window's own
// numbers, the policy's dry spell and the director's open and close are FrontRoomsLearningWindowTests'. CS5 (2026-12-19): the show stop
// reads the run's wall traces (FrontRoomsRelayTraces) where these rows once read the territory lamps: a show "shed" is now the show's
// trace (LeaveTraceAt, TraceInfo.show), the cap is the traces' 6 fresh, and "the territory lamps off" is a run with S3's gallery
// (FrontRoomsRelayTraces.GalleryForTools true), where S3 teaches A99 and no show is looked for. The show stop's survey
// (FrontRoomsShowStopSurvey) builds its maps with these rows' helpers (Survey*). Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static void FirstLessonRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
#if FRONTROOMS_RELAY_V2
        FirstLessonLockOn(roots);
        FirstLessonSweep(roots);
        FirstLessonCloser(roots);
        try
        {
            FirstLessonShow(roots, profiles);
        }
        finally
        {
            FrontRoomsRelayTraces.GalleryForTools = null;
        }
#endif
    }

#if FRONTROOMS_RELAY_V2
    // The show stop's fixture: clear lines tried per map at most; the first send's hunter seeds tried for one a show can be reached
    // from (odd: the hunter's generator takes seed | 1); far calls tried for a Normal dispatch no show can be reached from, and the
    // seed of those hunters.
    const int FirstLessonLines = 40, FirstLessonSendSeeds = 24, FirstLessonFarTries = 24, FirstLessonFarSeed = 851;
    // The sight tests' cap row: player cells tried (every FirstLessonCapStride-th of those near the spawn), Relay cells tried behind
    // each (FirstLessonCapRelayMin-Max walking cells off: within W 30 m of the player most of its walk, the nearest first, then the
    // farthest in a straight line), the cap before 2026-12-11 (a search testing more shows the new one), and how far under the
    // floor's top the eye is put (the slab is 0.2 m thick, so every line from there to a candidate meets a slab's underside first).
    const int FirstLessonCapPlayers = 90, FirstLessonCapStride = 6, FirstLessonCapRelays = 8, FirstLessonCapRelayMin = 6, FirstLessonCapRelayMax = 9;
    const int FirstLessonOldSightTests = 16;
    const float FirstLessonUnderFloor = 1.5f;
    // A held first send placed again: the arrive delay left during the hold must stay under this (the step-in's own TimeSlack; a
    // fresh arrive delay would show seconds).
    const float FirstLessonNoDelay = .01f;
    // Rule 1's route row: walking cells round N its player cells come from, the most of them, the fewest that must be checked; the
    // FLOW field's reach (the hunter's SourceFieldCap, as row 5's FLOW field) and the slack kept inside it (float sums may differ).
    const int FirstLessonRouteCells = 24, FirstLessonRoutePlayers = 240, FirstLessonRouteMin = 20;
    const float FirstLessonFlowReach = 90f, FirstLessonReachSlack = 6f;

    static Vector3 FirstLessonFlat(Vector3 v) => new Vector3(v.x, 0f, v.z);

    // ---------- For the show stop's survey (FrontRoomsShowStopSurvey): these rows' own map and player body ----------

    internal static FrontRoomsMapWorld SurveyWorld(List<GameObject> roots, FrontRoomsLevelProfile profile, float period, string name) => World(roots, profile, period, name);

    internal static CapsuleCollider SurveyBody(List<GameObject> roots, string name) => BodyV3b(roots, name);

    // A floor below the first of a run as the BS rows chain it (BsFloors: the validator's chain from floor 1's station, SeedFor from
    // each X, tier = floor): its seed, its start area (the floor above's X) and the cell its door opens onto. False when the
    // profile has no station for floor 1 or the chain stops before that floor.
    internal static bool SurveyFloorBelow(FrontRoomsLevelProfile profile, int runSeed, int floor, out int floorSeed, out CellRect area, out GridCoord door)
    {
        floorSeed = 0;
        area = default;
        door = default;
        var floor1 = StartGroupTemplate.From(profile.StationData(), FrontRoomsMapWorld.KitFootprint, out _);
        if (floor < 2 || floor1 == null) return false;
        foreach (var f in BsFloors(profile, profile.ModuleData(), floor1, runSeed, floor))
        {
            if (f.floor != floor) continue;
            floorSeed = f.floorSeed;
            area = f.area;
            door = f.door;
            return true;
        }
        return false;
    }

    // The first clear line of the lengths asked, longest first (LineClearV4b: knee, eye and head height, a shoulder either side),
    // from a cell's centre along a grid direction, its far end a built cell out of the start area and the stairwells; 0 with none.
    static float FirstLessonLine(FrontRoomsMapWorld world, List<GridCoord> cells, float[] lengths, out Vector3 line0, out Vector3 dir)
    {
        line0 = Vector3.zero;
        dir = Vector3.forward;
        foreach (var want in lengths)
            foreach (var cell in cells)
                foreach (var s in Steps)
                {
                    var d = world.CellCenter(cell + s) - world.CellCenter(cell);
                    d.y = 0f;
                    d.Normalize();
                    if (!LineClearV4b(world.CellCenter(cell), d, want)) continue;
                    var end = world.CellOf(world.CellCenter(cell) + d * want);
                    if (!world.IsBuilt(end) || world.InStartArea(end) || world.InStairwell(end)) continue;
                    line0 = world.CellCenter(cell);
                    dir = d;
                    return want;
                }
        return 0f;
    }

    static List<GridCoord> FirstLessonCells(FrontRoomsMapWorld world) =>
        Walk(world, world.CellOf(world.SpawnWorldPosition), 40).Where(p => !world.InStartArea(p.Key) && !world.InStairwell(p.Key))
            .OrderBy(p => p.Value).ThenBy(p => p.Key.x).ThenBy(p => p.Key.y).Select(p => p.Key).ToList();

    // ---------- The learning window's lock-on ----------

    static void FirstLessonLockOn(List<GameObject> roots)
    {
        const string label = "first lesson, the learning window's lock-on: ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -431f, "MAP INTERACTION TEST / first lesson lock-on");
        world.BuildForCapture();
        var body = BodyV3b(roots, "MAP INTERACTION TEST / first lesson lock-on player");
        body.transform.position = new Vector3(0f, -100f, 0f);
        Physics.SyncTransforms();
        Vector3 line0, dir;
        var lineMetres = FirstLessonLine(world, FirstLessonCells(world), new[] { 13f, 12f, 11f }, out line0, out dir);
        if (lineMetres < 11f) { Check(false, label + "no clear line of 11 m near the spawn"); return; }
        var up = Vector3.up * ModuleUnits.PlayerEye;
        var side = Vector3.Cross(Vector3.up, dir).normalized;

        // The Relay at the line's start facing along it (head held forward, the G3 gate open for tools, so only the window may hold
        // the meter), the player on the line, moving a little every other tick (never "still"), 2 s at most: before the give-up
        // beat it stands in ends.
        bool LockAt(int seed, float metres, bool window, out float top, out int almost, out int gateHolds)
        {
            var feet = line0 + dir * metres;
            body.transform.position = feet;
            Physics.SyncTransforms();
            var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, seed);
            h.DebugPlace(line0, dir);
            h.GateOpenForTools = true;
            h.DebugHoldLook(0f);
            h.LearningWindow = window;
            var acquired = false;
            var almostSeen = 0;
            h.TargetAcquired += p => acquired = true;
            h.AlmostSeen += p => almostSeen++;
            var peak = 0f;
            for (var i = 0; i < 120 && !acquired; i++)
            {
                var at = i % 2 == 0 ? feet : feet + side * .01f;
                h.Tick(Dt, at, at + up, -dir);
                world.TickDoorsForTools(Dt);
                peak = Mathf.Max(peak, h.Spotting);
            }
            top = peak;
            almost = almostSeen;
            gateHolds = h.GateHolds;
            return acquired;
        }

        var held10 = !LockAt(601, 10f, true, out var top10, out var almost10, out var holds10);
        var held905 = !LockAt(603, 9.05f, true, out var top905, out _, out var holds905);
        var lock895 = LockAt(605, 8.95f, true, out _, out _, out _);
        var lock8 = LockAt(607, 8f, true, out _, out _, out _);
        var lockOff10 = LockAt(609, 10f, false, out _, out _, out _);
        var gate = FrontRoomsMapHunter.GateLevel;
        Check(held10 && held905 && Mathf.Abs(top10 - gate) < 1e-3f && Mathf.Abs(top905 - gate) < 1e-3f && almost10 >= 1 && holds10 == 0 && holds905 == 0 && lock895 && lock8 && lockOff10,
            label + "inside the window 10 m off no lock-on in 2 s (the meter held at " + top10.ToString("0.000", inv) + ", 'almost' " + almost10 + " time(s), " + holds10
            + " gate holds), 9.05 m none (" + top905.ToString("0.000", inv) + "); within C37's 9 m it locks on (8.95 m " + lock895 + ", 8 m " + lock8 + "); the window closed, 10 m locks on ("
            + lockOff10 + ") - a clear line of " + lineMetres.ToString("0", inv) + " m");
    }

    // ---------- The learning window's sweep ----------

    static void FirstLessonSweep(List<GameObject> roots)
    {
        const string label = "first lesson, the learning window's sweep: ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -433f, "MAP INTERACTION TEST / first lesson sweep");
        world.BuildForCapture();
        var body = BodyV3b(roots, "MAP INTERACTION TEST / first lesson sweep player");
        var playerCell = world.CellOf(world.SpawnWorldPosition);
        var tuning = new FrontRoomsHunterTuning { sightRange = 0f };
        var fromPlayer = Walk(world, playerCell, 40);
        var spots = new List<GridCoord> { playerCell };
        foreach (var want in new[] { 4, 8, 12, 16, 20 })
        {
            var at = fromPlayer.Where(x => x.Value == want && !world.InStartArea(x.Key) && !world.InStairwell(x.Key)).OrderBy(x => x.Key.x).ThenBy(x => x.Key.y).Select(x => x.Key).ToList();
            if (at.Count > 0) spots.Add(at[0]);
        }
        int placedOn = 0, inBand = 0, fallbacks = 0, placedOff = 0, offInBand = 0, restBad = 0, reportBad = 0, walked = 0, reached = 0;
        var walkLeast = float.PositiveInfinity;
        var rows = new List<string>();
        for (var k = 0; k < spots.Count; k++)
        {
            var spot = spots[k];
            var sFeet = world.CellCenter(spot);
            var sEye = sFeet + Vector3.up * ModuleUnits.PlayerEye;
            body.transform.position = sFeet;
            Physics.SyncTransforms();
            var sField = new FrontRoomsMapPathField(45f);
            sField.Build(world, spot);
            var heading = Vector3.forward;
            var sum = Vector3.zero;
            foreach (var pair in Walk(world, spot, 10))
            {
                if (pair.Value < 8) continue;
                var d = world.CellCenter(pair.Key) - sFeet;
                d.y = 0f;
                if (d.sqrMagnitude > .01f) sum += d.normalized;
            }
            if (sum.sqrMagnitude > 1e-4f) heading = sum.normalized;
            float WAt(GridCoord c) => Mathf.Min(sField.DistanceTo(c), 3f * Vector3.Distance(world.CellCenter(c), sFeet));
            var call = new FrontRoomsRelayCall(sFeet, 0, FrontRoomsRelayCallCause.Sweep, false, false, 20f);

            // Today's, at the same spot (the window closed).
            var off = new FrontRoomsMapHunter(world, tuning, body, null, 701 + k);
            off.Arm();
            if (off.Sweep(call, false, sFeet, sEye, heading, heading))
            {
                placedOff++;
                var w0 = WAt(off.SweepWaypointsV2[0]);
                if (w0 >= FrontRoomsMapHunter.SweepMinW - .01f && w0 <= FrontRoomsMapHunter.SweepNearMaxW + .01f && !off.LastSweepLearning && !off.LastSweepLearningFallback) offInBand++;
            }

            // Inside the window.
            var on = new FrontRoomsMapHunter(world, tuning, body, null, 701 + k) { LearningWindow = true };
            on.TierV2 = new FrontRoomsTierV2 { sweepSeconds = 40f, patrolSeconds = 15f };
            on.Arm();
            if (!on.Sweep(call, false, sFeet, sEye, heading, heading))
            {
                rows.Add(spot + ": not placed (" + on.LastArriveReport + ")");
                continue;
            }
            placedOn++;
            var ways = new List<GridCoord>(on.SweepWaypointsV2);
            var w1 = WAt(ways[0]);
            if (on.LastSweepLearningFallback)
            {
                fallbacks++;
                if (on.LastSweepLearning || w1 < FrontRoomsMapHunter.SweepMinW - .01f || w1 > FrontRoomsMapHunter.SweepNearMaxW + .01f) restBad++;
            }
            else if (on.LastSweepLearning && w1 >= FrontRoomsLearningWindow.SweepNearMinW - .01f && w1 <= FrontRoomsLearningWindow.SweepNearMaxW + .01f) inBand++;
            for (var i = 1; i < ways.Count; i++)
                if (WAt(ways[i]) < FrontRoomsMapHunter.SweepMinW - .01f) restBad++;
            if (on.LastSweepLearning != on.LastArriveReport.Contains("learning window: waypoint 1 at W 16-20 m")
                || on.LastSweepLearningFallback != on.LastArriveReport.Contains("learning window: no waypoint 1 at W 16-20 m")) reportBad++;
            var row = spot + ": W1 " + w1.ToString("0.0", inv) + " m (" + (on.LastSweepLearning ? "the window's band" : "fallback") + "), " + ways.Count + " waypoints";
            if (on.LastSweepLearning && !on.LastSweepRuleB)
            {
                // The walk: into waypoint 1 its way keeps W 16 m or more, and gets there.
                walked++;
                var r = new DoorRunV3b(on);
                var least = float.PositiveInfinity;
                var got = false;
                r.Run(world, sFeet, heading, 60f, () =>
                {
                    if (on.State == HunterState.Wander && on.Sweeping)
                    {
                        least = Mathf.Min(least, on.WarningDistance);
                        if (world.CellOf(on.Position) == ways[0]) got = true;
                    }
                    return got || on.State == HunterState.Away;
                });
                if (got) reached++;
                if (!float.IsPositiveInfinity(least)) walkLeast = Mathf.Min(walkLeast, least);
                row += ", walked (least W " + (float.IsPositiveInfinity(least) ? "-" : least.ToString("0.0", inv)) + " m, waypoint 1 reached " + got + ")";
            }
            rows.Add(row);
        }
        Check(placedOn >= 3 && inBand >= 1 && inBand + fallbacks == placedOn && restBad == 0 && reportBad == 0 && placedOff >= 3 && offInBand == placedOff && walked >= 1 && reached >= 1
              && walkLeast >= FrontRoomsLearningWindow.SweepNearMinW - MapGrid.CellSize,
            label + placedOn + " of " + spots.Count + " placed inside the window: " + inBand + " with waypoint 1 at W 16-20 m, " + fallbacks + " at today's 21-30 m (none fitting, said so), waypoints 2-4 under 21 m "
            + restBad + ", reports wrong " + reportBad + "; " + walked + " walked, " + reached + " reached waypoint 1, least W walking " + (float.IsPositiveInfinity(walkLeast) ? "-" : walkLeast.ToString("0.0", inv))
            + " m; without the window " + offInBand + " of " + placedOff + " at today's 21-30 m - " + string.Join("; ", rows));
    }

    // The guarantee (12-17; FrontRoomsRelayDirectorPolicy.Guarantee): at the same spots as FirstLessonSweep's, sweeps moved nearer by
    // the director's step: step 1 (window closed) waypoint 1 at about 20 m (16-20 m), step 2 at about 12 m (10-14 m), step 1 inside the
    // window one band nearer again (10-14 m); a band with no cell it can step in for falls back to the next band out, said so. Each
    // waypoint 1 stands in the band it says, never nearer than the step asks, its report names the step; waypoints 2-4 at 21 m or
    // more; one walk into a 10-14 m waypoint 1 keeps W at its 10 m floor (a cell's slack) and reaches it.
    static void FirstLessonCloser(List<GameObject> roots)
    {
        const string label = "the guarantee's closer sweeps (12-17): ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -401f, "MAP INTERACTION TEST / guarantee sweep");
        world.BuildForCapture();
        var body = BodyV3b(roots, "MAP INTERACTION TEST / guarantee sweep player");
        var playerCell = world.CellOf(world.SpawnWorldPosition);
        var tuning = new FrontRoomsHunterTuning { sightRange = 0f };
        var fromPlayer = Walk(world, playerCell, 40);
        var spots = new List<GridCoord> { playerCell };
        foreach (var want in new[] { 4, 8, 12, 16, 20 })
        {
            var at = fromPlayer.Where(x => x.Value == want && !world.InStartArea(x.Key) && !world.InStairwell(x.Key)).OrderBy(x => x.Key.x).ThenBy(x => x.Key.y).Select(x => x.Key).ToList();
            if (at.Count > 0) spots.Add(at[0]);
        }
        // (step, window open): the band asked first.
        var cases = new[] { new[] { 1, 0 }, new[] { 2, 0 }, new[] { 1, 1 } };
        int placed = 0, nearest = 0, band2 = 0, bad = 0, walked = 0, reached = 0;
        var walkLeast = float.PositiveInfinity;
        var rows = new List<string>();
        for (var k = 0; k < spots.Count; k++)
        {
            var spot = spots[k];
            var sFeet = world.CellCenter(spot);
            var sEye = sFeet + Vector3.up * ModuleUnits.PlayerEye;
            body.transform.position = sFeet;
            Physics.SyncTransforms();
            var sField = new FrontRoomsMapPathField(45f);
            sField.Build(world, spot);
            var heading = Vector3.forward;
            var sum = Vector3.zero;
            foreach (var pair in Walk(world, spot, 10))
            {
                if (pair.Value < 8) continue;
                var d = world.CellCenter(pair.Key) - sFeet;
                d.y = 0f;
                if (d.sqrMagnitude > .01f) sum += d.normalized;
            }
            if (sum.sqrMagnitude > 1e-4f) heading = sum.normalized;
            float WAt(GridCoord c) => Mathf.Min(sField.DistanceTo(c), 3f * Vector3.Distance(world.CellCenter(c), sFeet));
            var call = new FrontRoomsRelayCall(sFeet, 0, FrontRoomsRelayCallCause.Sweep, false, false, 20f);
            foreach (var c in cases)
            {
                var h = new FrontRoomsMapHunter(world, tuning, body, null, 733 + 7 * k + c[0] + 3 * c[1]) { LearningWindow = c[1] == 1, SweepStep = c[0] };
                h.TierV2 = new FrontRoomsTierV2 { sweepSeconds = 40f, patrolSeconds = 15f };
                h.Arm();
                if (!h.Sweep(call, false, sFeet, sEye, heading, heading)) { rows.Add(spot + " step " + c[0] + (c[1] == 1 ? " (window)" : "") + ": none (" + h.LastArriveReport + ")"); continue; }
                placed++;
                var ask = Mathf.Clamp(c[0] + c[1], 0, 2);
                var band = h.LastSweepBand;
                var ways = new List<GridCoord>(h.SweepWaypointsV2);
                var w1 = WAt(ways[0]);
                var inBand = w1 >= FrontRoomsMapHunter.SweepBandMinW(band) - .01f && w1 <= FrontRoomsMapHunter.SweepBandMaxW(band) + .01f;
                var said = h.LastArriveReport.Contains("closer (step " + c[0]) && h.LastSweepCloser;
                if (!inBand || band > ask || !said) bad++;
                if (band == ask) nearest++;
                if (band == 2) band2++;
                for (var i = 1; i < ways.Count; i++)
                    if (WAt(ways[i]) < FrontRoomsMapHunter.SweepMinW - .01f) bad++;
                var row = spot + " step " + c[0] + (c[1] == 1 ? " (window)" : "") + ": W1 " + w1.ToString("0.0", inv) + " m, band " + band + " of " + ask;
                if (band == 2 && walked == 0 && !h.LastSweepRuleB)
                {
                    // The walk into a 10-14 m waypoint 1: its way keeps W 10 m (a cell's slack) and gets there.
                    walked++;
                    var r = new DoorRunV3b(h);
                    var least = float.PositiveInfinity;
                    var got = false;
                    r.Run(world, sFeet, heading, 60f, () =>
                    {
                        if (h.State == HunterState.Wander && h.Sweeping)
                        {
                            least = Mathf.Min(least, h.WarningDistance);
                            if (world.CellOf(h.Position) == ways[0]) got = true;
                        }
                        return got || h.State == HunterState.Away;
                    });
                    if (got) reached++;
                    if (!float.IsPositiveInfinity(least)) walkLeast = Mathf.Min(walkLeast, least);
                    row += ", walked (least W " + (float.IsPositiveInfinity(least) ? "-" : least.ToString("0.0", inv)) + " m, reached " + got + ")";
                }
                rows.Add(row);
            }
        }
        Check(placed >= 6 && bad == 0 && band2 >= 1 && walked >= 1 && reached >= 1 && walkLeast >= FrontRoomsMapHunter.SweepCloseMinW - MapGrid.CellSize,
            label + placed + " sweeps placed at " + spots.Count + " spots (steps 1 and 2, step 1 inside the window): " + nearest + " in the band asked, " + band2 + " at W 10-14 m, wrong "
            + bad + " (out of its band, nearer than asked, not said, or waypoints 2-4 under 21 m); " + walked + " walked into a 10-14 m waypoint 1, " + reached + " reached it, least W "
            + (float.IsPositiveInfinity(walkLeast) ? "-" : walkLeast.ToString("0.0", inv)) + " m - " + string.Join("; ", rows.ToArray()));
    }

    // ---------- The show stop ----------

    // Rule 1 checked apart from the hunter: a line from the eye to the point, every collider it meets but the player's body a door's
    // vision panel met inside its glass or an intact window pane.
    static bool FirstLessonSeen(FrontRoomsMapWorld world, Collider body, Vector3 from, Vector3 to)
    {
        var dir = to - from;
        var length = dir.magnitude;
        if (length < .01f) return true;
        foreach (var hit in Physics.RaycastAll(from, dir / length, length, ~0, QueryTriggerInteraction.Ignore))
        {
            if (hit.collider == null || hit.collider == body) continue;
            if (FrontRoomsDoorLite.PassesPlayerSight(hit.collider, hit.point)) continue;
            var kind = world.Kind(hit.collider, hit.point, out _, out _);
            if (kind == FrontRoomsMapWorld.AimKind.Glass || kind == FrontRoomsMapWorld.AimKind.GlassTap) continue;
            return false;
        }
        return true;
    }

    // Rule 4 checked apart: the cells the flat line crosses (tenth-cell steps), not the viewpoint's, not the circuit's: lit ones
    // (a lamp Steady, Stutter, Failing or Dim) and shed ones.
    static int FirstLessonLit(FrontRoomsMapWorld world, FrontRoomsLampCircuits circuits, FrontRoomsLampCircuits.Key key, GridCoord viewCell, Vector3 eye, Vector3 to, out int shed)
    {
        var a = FirstLessonFlat(eye);
        var b = FirstLessonFlat(to);
        var n = Mathf.Max(1, Mathf.CeilToInt((b - a).magnitude / (MapGrid.CellSize * .1f)));
        var seen = new HashSet<GridCoord>();
        var lit = 0;
        shed = 0;
        for (var i = 0; i <= n; i++)
        {
            var c = world.CellOf(Vector3.Lerp(a, b, i / (float)n));
            if (c == viewCell || circuits.CircuitOf(c) == key || !seen.Add(c)) continue;
            if (world.IsShed(c)) shed++;
            var mode = world.LampModeOf(c);
            if (mode == ModuleLamp.Steady || mode == ModuleLamp.Stutter || mode == ModuleLamp.Failing || mode == ModuleLamp.Dim) lit++;
        }
        return lit;
    }

    // Rule 5's reach checked apart: walking cells with no shut door (open, arch, Ajar, broken), at most max; -1 beyond.
    static int FirstLessonWalk(FrontRoomsMapWorld world, GridCoord from, GridCoord to, int max)
    {
        var depth = new Dictionary<GridCoord, int>();
        depth[from] = 0;
        var queue = new Queue<GridCoord>();
        queue.Enqueue(from);
        while (queue.Count > 0)
        {
            var cell = queue.Dequeue();
            if (cell == to) return depth[cell];
            if (depth[cell] >= max) continue;
            foreach (var s in Steps)
            {
                var n = cell + s;
                if (depth.ContainsKey(n) || !world.IsBuilt(n)) continue;
                var p = world.PassageBetween(cell, n);
                if (p == FrontRoomsMapWorld.Passage.Wall || p == FrontRoomsMapWorld.Passage.Glass || p == FrontRoomsMapWorld.Passage.ClosedDoor) continue;
                depth[n] = depth[cell] + 1;
                queue.Enqueue(n);
            }
        }
        return -1;
    }

    // The show's reach checked apart from the hunter: the Relay's walk from its cell, ShowWalkCells at most with no shut door (open,
    // arch, Ajar, broken), breadth first in the hunter's step order so the way back to the Relay is its own; then 15-30 m straight
    // (flat) from the feet, W at most 30 m (a 45 m field from the player's cell, or three times the straight line, whichever is
    // less) and every cell of the way back (the Relay's own excepted) at least min(the Relay's flat metres from the feet, the calm
    // sight) - 0.5 m from the feet. The cells walked and those each rule left out, in that order; returns the cells that pass.
    static int FirstLessonReach(FrontRoomsMapWorld world, GridCoord from, Vector3 feet, out int walked, out int far, out int overW, out int wayNear)
    {
        walked = far = overW = wayNear = 0;
        if (!world.IsBuilt(from)) return 0;
        var depth = new Dictionary<GridCoord, int> { [from] = 0 };
        var back = new Dictionary<GridCoord, GridCoord>();
        var queue = new Queue<GridCoord>();
        queue.Enqueue(from);
        while (queue.Count > 0)
        {
            var cell = queue.Dequeue();
            if (depth[cell] >= FrontRoomsMapHunter.ShowWalkCells) continue;
            foreach (var s in Steps)
            {
                var n = cell + s;
                if (depth.ContainsKey(n) || !world.IsBuilt(n)) continue;
                var p = world.PassageBetween(cell, n);
                if (p == FrontRoomsMapWorld.Passage.Wall || p == FrontRoomsMapWorld.Passage.Glass || p == FrontRoomsMapWorld.Passage.ClosedDoor) continue;
                depth[n] = depth[cell] + 1;
                back[n] = cell;
                queue.Enqueue(n);
            }
        }
        var field = new FrontRoomsMapPathField(45f);
        field.Build(world, world.CellOf(feet));
        var near = Mathf.Min(FirstLessonFlat(world.CellCenter(from) - feet).magnitude, new FrontRoomsHunterTuning().sightRange) - .5f;
        var pass = 0;
        foreach (var pair in depth)
        {
            if (pair.Value < 1) continue;
            walked++;
            var centre = world.CellCenter(pair.Key);
            var metres = FirstLessonFlat(centre - feet).magnitude;
            if (metres < FrontRoomsMapHunter.ShowMinMetres || metres > FrontRoomsMapHunter.ShowMaxMetres)
            {
                far++;
                continue;
            }
            if (Mathf.Min(field.DistanceTo(pair.Key), 3f * Vector3.Distance(centre, feet)) > FrontRoomsMapHunter.FirstSendMaxW)
            {
                overW++;
                continue;
            }
            var keeps = true;
            for (var c = pair.Key; c != from; c = back[c])
                if (FirstLessonFlat(world.CellCenter(c) - feet).magnitude < near)
                {
                    keeps = false;
                    break;
                }
            if (!keeps)
            {
                wayNear++;
                continue;
            }
            pass++;
        }
        return pass;
    }

    // The wall traces' cap filled (FrontRoomsRelayTraces.Cap fresh traces left at once, the first areas that may take one near the
    // spawn): with its clock standing none may age early, so CanTrace refuses every area and no show can be picked. True when full.
    static bool FirstLessonFillCap(FrontRoomsMapWorld world, FrontRoomsRelayTraces t)
    {
        var tried = new HashSet<FrontRoomsLampCircuits.Key>();
        foreach (var cell in FirstLessonCells(world))
        {
            if (t.FreshCount >= FrontRoomsRelayTraces.Cap) break;
            var key = t.Areas.CircuitOf(cell);
            if (!key.Valid || !tried.Add(key)) continue;
            t.LeaveTraceAt(cell);
        }
        return t.FreshCount >= FrontRoomsRelayTraces.Cap;
    }

    // CS5: the run's wall traces for a test map, bound for tools (the hunter's show stop reads FrontRoomsRelayTraces.Current), with
    // the run's gallery stood for as none (a capture map may hold S3's gallery), so the show stop runs; FirstLessonRows puts it back.
    static FrontRoomsRelayTraces FirstLessonTraces(FrontRoomsMapWorld world)
    {
        var t = world.GetComponent<FrontRoomsRelayTraces>();
        if (t == null) t = world.gameObject.AddComponent<FrontRoomsRelayTraces>();
        t.BindForTools(world);
        FrontRoomsRelayTraces.GalleryForTools = false;
        return t;
    }

    // The hunter's step-in sight (VisibleToPlayer) checked apart: the nearest collider on the line from the eye is the player's body
    // or nothing, or a door's vision panel met inside its glass (3 at most, the line going on past each); no peek eye, no rig here.
    static bool FirstLessonVisible(Collider body, Vector3 from, Vector3 to)
    {
        var origin = from;
        for (var leaf = 0; leaf <= 3; leaf++)
        {
            var dir = to - origin;
            var length = dir.magnitude;
            if (length < .01f) return true;
            dir /= length;
            Collider blocker = null;
            var nearest = float.MaxValue;
            var point = Vector3.zero;
            foreach (var hit in Physics.RaycastAll(origin, dir, length, ~0, QueryTriggerInteraction.Ignore))
            {
                if (hit.collider == null || hit.distance >= nearest) continue;
                nearest = hit.distance;
                blocker = hit.collider;
                point = hit.point;
            }
            if (blocker == null || blocker == body) return true;
            if (leaf == 3 || !FrontRoomsDoorLite.PassesPlayerSight(blocker, point)) return false;
            origin = point + dir * .06f;
        }
        return false;
    }

    // ---------- Rule 1's walking route, checked apart from the hunter ----------

    // A column on the corner (cx, cy), the south-west corner of that cell, from its chunk's data (nothing generated).
    static bool FirstLessonColumn(FrontRoomsMapWorld world, int cx, int cy)
    {
        var chunk = MapGrid.ChunkOf(new GridCoord(cx, cy));
        if (world.Cache == null || !world.Cache.TryGetGenerated(chunk, out var data) || data == null || data.pillar == null) return false;
        var o = MapGrid.ChunkOrigin(chunk);
        var i = (cx - o.x) + (cy - o.y) * (MapGrid.ChunkCells + 1);
        return i >= 0 && i < data.pillar.Length && data.pillar[i];
    }

    // A plain room edge between two built side-by-side cells: Open on the map (no arch, door or window) and open now.
    static bool FirstLessonPlain(FrontRoomsMapWorld world, GridCoord a, GridCoord b) =>
        world.Cache.Edge(a, b) == EdgeKind.Open && world.PassageBetween(a, b) == FrontRoomsMapWorld.Passage.Open;

    // A step from a to b as a player walks it: null when it may be walked, else why not. A side step: both cells built, no wall, no
    // intact pane, a way through (a door at its opening cost). A diagonal: round a corner whose four edges are plain room edges, all
    // four cells built, with no column on the corner the step passes.
    static string FirstLessonStepFault(FrontRoomsMapWorld world, GridCoord a, GridCoord b)
    {
        int dx = b.x - a.x, dy = b.y - a.y;
        if (Mathf.Abs(dx) > 1 || Mathf.Abs(dy) > 1 || (dx == 0 && dy == 0)) return "not a step";
        if (!world.IsBuilt(a) || !world.IsBuilt(b)) return "an unbuilt cell";
        if (dx == 0 || dy == 0)
        {
            var p = world.PassageBetween(a, b);
            if (p == FrontRoomsMapWorld.Passage.Wall) return "through a wall";
            if (p == FrontRoomsMapWorld.Passage.Glass) return "through glass";
            return float.IsPositiveInfinity(world.OpeningCostBetween(a, b)) ? "no way through" : null;
        }
        var sx = new GridCoord(a.x + dx, a.y);
        var sy = new GridCoord(a.x, a.y + dy);
        if (!world.IsBuilt(sx) || !world.IsBuilt(sy)) return "a diagonal past an unbuilt cell";
        if (!FirstLessonPlain(world, a, sx) || !FirstLessonPlain(world, a, sy) || !FirstLessonPlain(world, sx, b) || !FirstLessonPlain(world, sy, b)) return "a diagonal past a corner";
        return FirstLessonColumn(world, a.x + (dx > 0 ? 1 : 0), a.y + (dy > 0 ? 1 : 0)) ? "a diagonal past a column" : null;
    }

    // FirstLessonWalkMetres' queue: cells by metres (a binary heap).
    sealed class FirstLessonQueue
    {
        readonly List<GridCoord> cells = new List<GridCoord>();
        readonly List<float> keys = new List<float>();

        public int Count => cells.Count;

        public void Push(GridCoord cell, float key)
        {
            cells.Add(cell);
            keys.Add(key);
            var at = cells.Count - 1;
            while (at > 0)
            {
                var parent = (at - 1) / 2;
                if (keys[parent] <= key) break;
                cells[at] = cells[parent];
                keys[at] = keys[parent];
                at = parent;
            }
            cells[at] = cell;
            keys[at] = key;
        }

        public GridCoord Pop(out float key)
        {
            var top = cells[0];
            key = keys[0];
            var last = cells.Count - 1;
            var lastCell = cells[last];
            var lastKey = keys[last];
            cells.RemoveAt(last);
            keys.RemoveAt(last);
            if (last == 0) return top;
            var at = 0;
            while (true)
            {
                var child = at * 2 + 1;
                if (child >= last) break;
                if (child + 1 < last && keys[child + 1] < keys[child]) child++;
                if (keys[child] >= lastKey) break;
                cells[at] = cells[child];
                keys[at] = keys[child];
                at = child;
            }
            cells[at] = lastCell;
            keys[at] = lastKey;
            return top;
        }
    }

    // The least walking metres from a target to every cell within cap, by the steps FirstLessonStepFault allows (a side step 3 m and
    // its opening's cost, a diagonal 4.24 m, as the path field counts them).
    static Dictionary<GridCoord, float> FirstLessonWalkMetres(FrontRoomsMapWorld world, GridCoord target, float cap)
    {
        var metres = new Dictionary<GridCoord, float>();
        if (!world.IsBuilt(target)) return metres;
        var settled = new HashSet<GridCoord>();
        var queue = new FirstLessonQueue();
        metres[target] = 0f;
        queue.Push(target, 0f);
        while (queue.Count > 0)
        {
            var cell = queue.Pop(out var d);
            if (!settled.Add(cell)) continue;
            for (var dy = -1; dy <= 1; dy++)
            for (var dx = -1; dx <= 1; dx++)
            {
                if (dx == 0 && dy == 0) continue;
                var next = new GridCoord(cell.x + dx, cell.y + dy);
                if (settled.Contains(next) || FirstLessonStepFault(world, cell, next) != null) continue;
                var m = d + (dx == 0 || dy == 0 ? FrontRoomsMapPathField.Orthogonal + world.OpeningCostBetween(cell, next) : FrontRoomsMapPathField.Diagonal);
                if (m > cap || (metres.TryGetValue(next, out var had) && m >= had - 1e-4f)) continue;
                metres[next] = m;
                queue.Push(next, m);
            }
        }
        return metres;
    }

    // Rule 1's route on a map whose FLOW target is n (the hunter's FlowTarget; no cue driver here): each player cell within
    // FirstLessonRouteCells walking cells of n (doors passable, no glass; not reserved, not a stairwell, not n itself) whose walking
    // metres to n lie well inside the FLOW field's reach, FirstLessonRoutePlayers at most, nearest first. The route the search reads
    // there (ShowRouteForTools) leads on (not empty), is ShowRouteCells long or ends at n, and each of its steps, from the player's cell
    // on, is one a player walks (FirstLessonStepFault) and comes nearer n by the walking metres. Returns the cells checked; the faults
    // (a few, in words), the steps read, and the cells whose FLOW route (the steepest descent of flowField, the FLOW field from n, no
    // edge asked: what rule 1 read before) steps through a wall or glass or past a corner or a column within its first ShowRouteCells
    // steps.
    static int FirstLessonRouteWalk(FrontRoomsMapWorld world, FrontRoomsMapHunter finder, GridCoord n, FrontRoomsMapPathField flowField, List<string> faults,
        out int steps, out int flowCut)
    {
        steps = flowCut = 0;
        var metres = FirstLessonWalkMetres(world, n, FirstLessonFlowReach);
        var route = new List<GridCoord>();
        var cells = Walk(world, n, FirstLessonRouteCells).Where(p => p.Value > 0 && !world.IsReserved(p.Key) && !world.InStairwell(p.Key))
            .OrderBy(p => p.Value).ThenBy(p => p.Key.x).ThenBy(p => p.Key.y).Select(p => p.Key).ToList();
        var count = 0;
        var faultCount = 0;
        void Fault(string what)
        {
            faultCount++;
            if (faults.Count < 6) faults.Add(what);
        }
        foreach (var p in cells)
        {
            if (count >= FirstLessonRoutePlayers) break;
            if (!metres.TryGetValue(p, out var here) || here > FirstLessonFlowReach - FirstLessonReachSlack) continue;
            count++;
            var read = finder.ShowRouteForTools(world.CellCenter(p), route);
            if (read == 0)
            {
                Fault("from " + p + " (" + here.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " m to N) no route");
                continue;
            }
            if (read < FrontRoomsMapHunter.ShowRouteCells && route[read - 1] != n) Fault("from " + p + " the route stops at " + route[read - 1] + ", short of N");
            var from = p;
            var fromMetres = here;
            for (var k = 0; k < read; k++)
            {
                steps++;
                var to = route[k];
                var why = FirstLessonStepFault(world, from, to);
                if (why != null) Fault("from " + p + " the step " + from + " -> " + to + ": " + why);
                else if (!metres.TryGetValue(to, out var toMetres) || toMetres >= fromMetres - 1e-3f)
                    Fault("from " + p + " the step " + from + " -> " + to + " comes no nearer N");
                else fromMetres = toMetres;
                from = to;
            }
            // What rule 1 read before: the FLOW field's steepest descent over the 8 neighbours, no edge asked.
            var cell = p;
            var down = flowField.DistanceTo(cell);
            for (var k = 0; k < FrontRoomsMapHunter.ShowRouteCells && down > 0f && !float.IsPositiveInfinity(down); k++)
            {
                var best = cell;
                var bestMetres = down;
                for (var dy = -1; dy <= 1; dy++)
                for (var dx = -1; dx <= 1; dx++)
                {
                    if (dx == 0 && dy == 0) continue;
                    var next = new GridCoord(cell.x + dx, cell.y + dy);
                    var m = flowField.DistanceTo(next);
                    if (m < bestMetres)
                    {
                        bestMetres = m;
                        best = next;
                    }
                }
                if (best == cell) break;
                if (FirstLessonStepFault(world, cell, best) != null)
                {
                    flowCut++;
                    break;
                }
                cell = best;
                down = bestMetres;
            }
        }
        if (faultCount > faults.Count) faults.Add("and " + (faultCount - faults.Count) + " more");
        return count;
    }

    static void FirstLessonShow(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "first lesson, the show stop: ";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        int[] seeds = { 0, 20261209, 5150, 777 };
        FrontRoomsMapWorld world = null;
        CapsuleCollider body = null;
        FrontRoomsRelayTraces t = null;
        var line0 = Vector3.zero;
        var dir = Vector3.forward;
        var lineMetres = 0f;
        var relayCell = default(GridCoord);
        var pick = default(FrontRoomsMapHunter.ShowStopPick);
        var found = false;
        var tried = new List<string>();
        for (var s = 0; s < seeds.Length && !found; s++)
        {
            var profile = FrontRoomsLevelProfiles.Resolve();
            if (seeds[s] != 0)
            {
                profile = UnityEngine.Object.Instantiate(profile);
                profile.hideFlags = HideFlags.DontSave;
                profile.generation = profile.Generation(seeds[s]);
                profiles.Add(profile);
            }
            world = World(roots, profile, -435f - 2f * s, "MAP INTERACTION TEST / first lesson show " + seeds[s]);
            world.BuildForCapture();
            body = BodyV3b(roots, "MAP INTERACTION TEST / first lesson show player " + seeds[s]);
            body.transform.position = new Vector3(0f, -100f, 0f);
            Physics.SyncTransforms();
            t = FirstLessonTraces(world);
            var finder = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 801 + s);
            var name = seeds[s] == 0 ? "the shipped seed" : "seed " + seeds[s];
            // Clear lines of 21-30 m from cells near the spawn, the longest each way first, at most FirstLessonLines of them: the player
            // at the line's start looking back, the Relay on the cell centre 3 m short of its far end.
            var lineCount = 0;
            foreach (var cell in FirstLessonCells(world))
            {
                foreach (var st in Steps)
                {
                    var d = world.CellCenter(cell + st) - world.CellCenter(cell);
                    d.y = 0f;
                    d.Normalize();
                    var length = 0f;
                    foreach (var want in new[] { 30f, 27f, 24f, 21f })
                    {
                        if (!LineClearV4b(world.CellCenter(cell), d, want)) continue;
                        var end = world.CellOf(world.CellCenter(cell) + d * want);
                        if (!world.IsBuilt(end) || world.InStartArea(end) || world.InStairwell(end)) continue;
                        length = want;
                        break;
                    }
                    if (length <= 0f) continue;
                    lineCount++;
                    line0 = world.CellCenter(cell);
                    dir = d;
                    lineMetres = length;
                    body.transform.position = line0;
                    Physics.SyncTransforms();
                    relayCell = world.CellOf(line0 + dir * (lineMetres - MapGrid.CellSize));
                    finder.DebugPlace(world.CellCenter(relayCell), -dir);
                    found = finder.FindShowForTools(line0, line0 + Vector3.up * ModuleUnits.PlayerEye, -dir, out pick);
                    if (found || lineCount >= FirstLessonLines) break;
                }
                if (found || lineCount >= FirstLessonLines) break;
            }
            tried.Add(name + ": " + lineCount + " clear lines of 21-30 m tried" + (found ? ", the last of " + lineMetres.ToString("0", inv) + " m with the Relay at " + relayCell + ": "
                + pick.circuit + " at " + pick.cell : ", no show circuit"));
        }
        if (!found)
        {
            Check(false, label + "no show circuit for a player at the start of a clear line of 21-30 m, looking back, and the Relay 3 m short of its far end, in " + seeds.Length + " maps ("
                + string.Join("; ", tried) + ")");
            if (t != null) t.Unbind();
            return;
        }
        var feet = line0;
        var up = Vector3.up * ModuleUnits.PlayerEye;
        var playerEye = feet + up;
        var forward = -dir;
        var playerCell = world.CellOf(feet);
        var relayFeet = world.CellCenter(relayCell);

        // 1. The pick against rules 1-5, checked apart from the hunter.
        {
            var viewEye = pick.view == 0 ? playerEye : world.CellCenter(pick.viewCell) + up;
            var viewCell = pick.view == 0 ? playerCell : pick.viewCell;
            var seen = FirstLessonSeen(world, body, viewEye, pick.point + Vector3.up * FrontRoomsMapHunter.RelayLowPoint)
                && FirstLessonSeen(world, body, viewEye, pick.point + Vector3.up * FrontRoomsMapHunter.RelayHighPoint);
            var straight = FirstLessonFlat(pick.point - feet).magnitude;
            var field = new FrontRoomsMapPathField(45f);
            field.Build(world, playerCell);
            var w = Mathf.Min(field.DistanceTo(pick.cell), 3f * Vector3.Distance(pick.point, feet));
            var behind = Vector3.Dot(FirstLessonFlat(pick.point - feet), forward) < 0f;
            var lit = FirstLessonLit(world, t.Areas, pick.circuit, viewCell, viewEye, pick.point, out var shedOnLine);
            var walk = FirstLessonWalk(world, relayCell, pick.cell, FrontRoomsMapHunter.ShowWalkCells);
            var circuitCells = new List<GridCoord>();
            t.Areas.CellsOf(pick.circuit, circuitCells);
            var inCircuit = circuitCells.Contains(pick.cell) && t.Areas.CircuitOf(pick.cell) == pick.circuit;
            // (2) from the viewpoint too; (3) for the circuit: every cell its trace would take (TraceableCellsOf, what LeaveTraceAt marks) behind the
            // player (no FLOW target here) and more than 2 cells off the player's cell.
            var viewMetres = FirstLessonFlat(pick.point - viewEye).magnitude;
            var shedCells = new List<GridCoord>();
            t.TraceableCellsOf(pick.circuit, shedCells);
            var circuitBehind = shedCells.Count > 0 && shedCells.All(c => Vector3.Dot(FirstLessonFlat(world.CellCenter(c) - feet), forward) < 0f);
            var circuitOff = shedCells.All(c => Mathf.Max(Mathf.Abs(c.x - playerCell.x), Mathf.Abs(c.y - playerCell.y)) > FrontRoomsMapHunter.FirstSendWalkGap);
            var sheds = t.LeaveTraceAt(pick.cell) && t.IsFreshCell(pick.cell) && !t.FreshTraces[0].show;
            var shedAsSaid = sheds && shedCells.All(c => t.IsFreshCell(c)) && t.FreshTraces[0].cells == shedCells.Count;
            t.Reset();
            Check(seen && straight >= FrontRoomsMapHunter.ShowMinMetres - .01f && straight <= FrontRoomsMapHunter.ShowMaxMetres + .01f && w <= FrontRoomsMapHunter.FirstSendMaxW + .01f
                  && behind && lit >= FrontRoomsMapHunter.ShowLitCells && shedOnLine == 0 && walk >= 1 && walk <= FrontRoomsMapHunter.ShowWalkCells && walk == pick.walk && inCircuit && sheds
                  && Mathf.Abs(pick.metres - straight) < .01f && Mathf.Abs(pick.viewMetres - viewMetres) < .01f && viewMetres >= FrontRoomsMapHunter.ShowMinMetres - .01f
                  && viewMetres <= FrontRoomsMapHunter.ShowMaxMetres + .01f && circuitBehind && circuitOff && shedAsSaid,
                label + "on " + tried[tried.Count - 1] + ", the pick " + pick.circuit + " standing at " + pick.cell + ": (1) seen from " + (pick.view == 0 ? "the player's eye" : "route cell " + pick.view)
                + " at both its points (" + seen + "); (2) " + straight.ToString("0.0", inv) + " m straight, W " + w.ToString("0.0", inv) + " m, " + viewMetres.ToString("0.0", inv)
                + " m from that viewpoint (the pick says " + pick.viewMetres.ToString("0.0", inv) + "); (3) behind the player, no FLOW target here (" + behind + "), the " + shedCells.Count
                + " cells its circuit would shed behind (" + circuitBehind + ") and more than 2 cells off the player's cell (" + circuitOff + "); (4) " + lit + " lit cells between, " + shedOnLine
                + " shed; (5) " + walk + " walking cells from the Relay with no shut door (the pick says " + pick.walk + "), in its circuit (" + inCircuit + "), LeaveTraceAt traces it with the cell ("
                + sheds + ") and just the cells TraceableCellsOf named (" + shedAsSaid + ")");
        }

        // 2. The stop played out: the Relay on the map at its spot in the step-in's listen (tools), the show taken as the step-in's
        //    search would; the player stands still; the territory lamps tick with it.
        var shedInfos = new List<FrontRoomsRelayTraces.TraceInfo>();
        Action<FrontRoomsRelayTraces.TraceInfo> onShed = info => shedInfos.Add(info);
        FrontRoomsRelayTraces.TraceLeft += onShed;
        try
        {
            var lines = new List<string>();
            var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 811);
            h.ShowStopLogged += line => lines.Add(line);
            h.Arm();
            var toolsCall = new FrontRoomsRelayCall(relayFeet, 0, FrontRoomsRelayCallCause.Summon, false, false, 0f);
            var placed = h.PlaceOnMapForTools(toolsCall, relayFeet, forward);
            var taken = placed && h.TryShowForTools(feet, playerEye, forward);
            float clock = 0f, walkAt = -1f, standAt = -1f, shedAt = -1f, endAt = -1f, yawLo = 999f, yawHi = -999f;
            var stayed = true;
            for (var i = 0; i < 1500 && endAt < 0f; i++)
            {
                clock += Dt;
                h.Tick(Dt, feet, playerEye, forward);
                t.TickForTools(Dt, h.OnMap, h.Position, feet);
                world.TickDoorsForTools(Dt);
                Physics.SyncTransforms();
                if (walkAt < 0f && h.ShowStopUnderWay && h.State == HunterState.Hunt) walkAt = clock;
                if (standAt < 0f && h.ShowStopUnderWay && h.State == HunterState.Listen) standAt = clock;
                if (shedAt < 0f && shedInfos.Any(x => x.show)) shedAt = clock;
                if (standAt >= 0f && h.ShowStopUnderWay)
                {
                    if (t.Areas.CircuitOf(world.CellOf(h.Position)) != pick.circuit) stayed = false;
                    yawLo = Mathf.Min(yawLo, h.LookYaw);
                    yawHi = Mathf.Max(yawHi, h.LookYaw);
                }
                if (standAt >= 0f && !h.ShowStopUnderWay) endAt = clock;
            }
            var shows = shedInfos.Where(x => x.show).ToList();
            var stand = endAt - standAt;
            var after = h.State;
            var report = h.LastShowReport;
            var showSheds = t.ShowTraces;
            var markGone = !t.ShowKey.Valid;
            // A show shed ends the tries: the next encounter (off the map, then placed again) takes none.
            h.SendAway(FrontRoomsRelayAwayReason.Test);
            var noMore = h.PlaceOnMapForTools(toolsCall, relayFeet, forward) && !h.TryShowForTools(feet, playerEye, forward);
            Check(taken && lines.Count == 1 && lines[0].StartsWith("show: " + pick.circuit + " at ") && Mathf.Abs(walkAt - FrontRoomsMapHunter.StepInListenSeconds) <= 2f * Dt
                  && standAt > walkAt && stayed && Mathf.Abs(stand - FrontRoomsMapHunter.ShowStandSeconds) <= 2f * Dt && shedAt >= walkAt && shedAt <= endAt + Dt
                  && shows.Count == 1 && shows[0].key == pick.circuit && showSheds == 1 && markGone && yawHi - yawLo >= 20f
                  && h.ShowStopDone && h.ShowStopTries == 1 && after == HunterState.Hunt && report.EndsWith("traced (the show stop)") && noMore,
                label + "played out on the map: taken (" + taken + ", \"" + (lines.Count > 0 ? lines[0] : "no line") + "\"); the walk at " + walkAt.ToString("0.00", inv) + " s (the step-in's listen "
                + FrontRoomsMapHunter.StepInListenSeconds.ToString("0.0", inv) + " s), the stand from " + standAt.ToString("0.00", inv) + " s for " + stand.ToString("0.00", inv) + " s in its circuit ("
                + stayed + "), the head canvassing over " + (yawHi - yawLo).ToString("0", inv) + " deg; the shed at " + shedAt.ToString("0.00", inv) + " s marked show (" + shows.Count + ", ShowSheds "
                + showSheds + "); then " + after + " to its estimate; ShowStopDone " + h.ShowStopDone + ", tries " + h.ShowStopTries + ", no more tried (" + noMore + ") - " + report);
            t.Reset();

            // 3. Three shows cut short (Away while walking) spend the tries, the mark going each time; the fourth is not tried.
            var h2 = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 821);
            h2.Arm();
            var cut = 0;
            for (var n = 0; n < FrontRoomsMapHunter.ShowTries; n++)
            {
                t.Reset();
                if (!h2.PlaceOnMapForTools(toolsCall, relayFeet, forward) || !h2.TryShowForTools(feet, playerEye, forward)) break;
                var marked = false;
                for (var i = 0; i < 120 && !marked; i++)
                {
                    h2.Tick(Dt, feet, playerEye, forward);
                    t.TickForTools(Dt, h2.OnMap, h2.Position, feet);
                    marked = h2.ShowStopUnderWay && t.ShowKey.Valid;
                }
                h2.SendAway(FrontRoomsRelayAwayReason.Test);
                if (marked && !t.ShowKey.Valid && !h2.ShowStopUnderWay && !h2.ShowStopDone && h2.LastShowReport.Contains("no trace")) cut++;
            }
            t.Reset();
            var fourth = h2.PlaceOnMapForTools(toolsCall, relayFeet, forward) && h2.TryShowForTools(feet, playerEye, forward);
            Check(cut == FrontRoomsMapHunter.ShowTries && h2.ShowStopTries == FrontRoomsMapHunter.ShowTries && !fourth && !h2.ShowStopDone,
                label + "cut short while walking (Away) " + cut + " of " + FrontRoomsMapHunter.ShowTries + " times, each without its shed and with the mark gone; tries " + h2.ShowStopTries
                + ", a fourth taken (" + fourth + ")");

            // 3b. Tries come only within ShowTries encounters of the first try, its own included (any placement that starts an
            //     encounter counts, a sweep's too): after a first try, two dispatches sent away before their step-in spend encounters
            //     2 and 3, so the fourth encounter's step-in is not held and no try is spent there.
            {
                t.Reset();
                var h3 = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 825);
                h3.Arm();
                var h3First = h3.PlaceOnMapForTools(toolsCall, relayFeet, forward) && h3.TryShowForTools(feet, playerEye, forward);
                h3.SendAway(FrontRoomsRelayAwayReason.Test);
                var h3Call = new FrontRoomsRelayCall(relayFeet, 0, FrontRoomsRelayCallCause.Gate, false, false, 20f);
                var h3Spent = 0;
                for (var n = 0; n < 2; n++)
                {
                    if (h3.Dispatch(h3Call, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward)) h3Spent++;
                    h3.SendAway(FrontRoomsRelayAwayReason.Test);
                }
                var h3Fourth = h3.Dispatch(h3Call, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward);
                var h3Held = false;
                var h3On = false;
                for (var i = 0; i < 1200 && h3Fourth && !h3On; i++)
                {
                    h3.Tick(Dt, feet, playerEye, forward);
                    if (h3.ShowStopSearching) h3Held = true;
                    h3On = h3.OnMap;
                }
                var h3Encounters = h3.ShowStopEncounters;
                h3.SendAway(FrontRoomsRelayAwayReason.Test);
                t.Reset();
                Check(h3First && h3Spent == 2 && h3Fourth && h3On && !h3Held && h3.ShowStopTries == 1 && h3Encounters == FrontRoomsMapHunter.ShowTries + 1,
                    label + "tries within " + FrontRoomsMapHunter.ShowTries + " encounters of the first: a first try (" + h3First + "), " + h3Spent + " dispatches sent away before their step-in, then the "
                    + "fourth encounter's step-in " + (h3On ? "came" : "did not come") + ", held (" + h3Held + "); tries " + h3.ShowStopTries + ", encounters " + h3Encounters);
            }
        }
        finally
        {
            FrontRoomsRelayTraces.TraceLeft -= onShed;
        }

        // 4. The territory lamps off: nothing is looked for and a dispatch's step-in comes at its arrive delay; on, the same dispatch
        //    tries the show at its step-in (a pick or "show: none"). The dispatch: the first send the first of the hunter seeds 833,
        //    835, ... places where a show can be reached (FirstLessonReach, checked apart from the hunter; a step-in no show can be
        //    reached from is skipped, row 4b).
        var sendCall = new FrontRoomsRelayCall(relayFeet, 0, FrontRoomsRelayCallCause.Gate, false, false, 20f);
        var sendSeed = -1;
        var sendCell = default(GridCoord);
        var sendReach = 0;
        var delay = new FrontRoomsTierV2().arriveDelay;
        {
            t.Reset();
            FrontRoomsRelayTraces.GalleryForTools = true;
            var offFinder = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 831);
            offFinder.DebugPlace(relayFeet, forward);
            var offFound = offFinder.FindShowForTools(feet, playerEye, forward, out _);
            var sendTried = new List<string>();
            for (var k = 0; k < FirstLessonSendSeeds && sendSeed < 0; k++)
            {
                var probe = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 833 + 2 * k);
                probe.Arm();
                if (!probe.Dispatch(sendCall, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward))
                {
                    sendTried.Add((833 + 2 * k) + " not placed");
                    continue;
                }
                var probeCell = world.CellOf(probe.Position);
                var probeReach = FirstLessonReach(world, probeCell, feet, out var probeWalked, out _, out _, out _);
                sendTried.Add((833 + 2 * k) + " at " + probeCell + " (" + probeReach + " of " + probeWalked + ")");
                if (probeReach <= 0) continue;
                sendSeed = 833 + 2 * k;
                sendCell = probeCell;
                sendReach = probeReach;
            }
            if (sendSeed < 0)
            {
                Check(false, label + "no first send placed for the player at " + playerCell + " lets a show be reached (cells passing / walked): " + string.Join("; ", sendTried));
            }
            else
            {
                float StepIn(FrontRoomsMapHunter hunter, out bool searched)
                {
                    searched = false;
                    hunter.Arm();
                    if (!hunter.Dispatch(sendCall, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward)) return -1f;
                    var at = 0f;
                    for (var i = 0; i < 1200; i++)
                    {
                        at += Dt;
                        hunter.Tick(Dt, feet, playerEye, forward);
                        if (hunter.ShowStopSearching) searched = true;
                        if (hunter.OnMap) return at;
                    }
                    return -1f;
                }
                var hOff = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, sendSeed);
                var offAt = StepIn(hOff, out var offSearched);
                var offOnTime = offAt >= 0f && (Mathf.Abs(offAt - delay) <= 2f * Dt || hOff.LastArriveReport.Contains("step-in refused"));
                FrontRoomsRelayTraces.GalleryForTools = false;
                var hOn = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, sendSeed);
                var onAt = StepIn(hOn, out _);
                t.Reset();
                Check(!offFound && offOnTime && !offSearched && hOff.ShowStopTries == 0 && hOff.LastShowReport.Length == 0 && onAt >= 0f && hOn.ShowStopTries == 1
                      && hOn.LastShowReport.StartsWith("show: ") && !hOn.LastShowReport.StartsWith("show: skipped"),
                    label + "a run with S3's gallery (CS5: S3 teaches A99): no show circuit looked for (" + !offFound + "), the first send's step-in " + offAt.ToString("0.00", inv) + " s after the dispatch (arrive delay "
                    + delay.ToString("0.00", inv) + " s), never held (" + !offSearched + "), no try (" + hOff.ShowStopTries + "); on, the same dispatch (seed " + sendSeed + ", placed at " + sendCell
                    + ", " + sendReach + " cells a show could stand in within reach) steps in at " + onAt.ToString("0.00", inv) + " s having tried once: " + hOn.LastShowReport);
            }

            // The first send the search holds keeps its ladder's rules where the player stands now: with the player 21-30 walking
            // cells from where it was placed (doors passable, as the ladder's own search) when its step-in comes due, the hold
            // begins and it is placed again for them before its try, then steps in on a rung's walking cells (6 or more, within
            // 20) at C32's W (rungs 1-2), never where it was placed; placed nowhere, it goes Away. Its try and the show's reach are
            // read from where it was placed again: one try when a show can be reached from there (FirstLessonReach, for the player
            // where they stand), else skipped with none; either line says it was placed again. Gone Away first: no try, no line.
            {
                t.Reset();
                FrontRoomsRelayTraces.GalleryForTools = false;
                var moveHunter = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 835);
                moveHunter.Arm();
                var moveCall = new FrontRoomsRelayCall(relayFeet, 0, FrontRoomsRelayCallCause.Gate, false, false, 20f);
                var movePlaced = moveHunter.Dispatch(moveCall, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward);
                var moveFrom = world.CellOf(moveHunter.Position);
                var moveFar = movePlaced
                    ? Walk(world, moveFrom, 30).Where(p => p.Value >= FrontRoomsStartGroup.Rung3Max + 1 && !world.InStartArea(p.Key) && !world.InStairwell(p.Key)).OrderBy(p => p.Value)
                        .ThenBy(p => p.Key.x).ThenBy(p => p.Key.y).Select(p => p.Key).ToList()
                    : new List<GridCoord>();
                if (moveFar.Count == 0)
                {
                    Check(false, label + "the held first send: " + (movePlaced ? "no cell 21-30 walking cells from its placement " + moveFrom : "not placed (" + moveHunter.LastArriveReport + ")"));
                }
                else
                {
                    var moveFeet = world.CellCenter(moveFar[0]);
                    var moveEye = moveFeet + up;
                    body.transform.position = moveFeet;
                    Physics.SyncTransforms();
                    var moveStepped = false;
                    var moveHeld = false;
                    var moveHeldAt = default(GridCoord);
                    for (var i = 0; i < 1800 && !moveStepped && moveHunter.State != HunterState.Away; i++)
                    {
                        moveHunter.Tick(Dt, moveFeet, moveEye, forward);
                        if (moveHunter.ShowStopSearching && !moveHeld)
                        {
                            moveHeld = true;
                            moveHeldAt = world.CellOf(moveHunter.Position);
                        }
                        moveStepped = moveHunter.OnMap;
                    }
                    var moveCell = world.CellOf(moveHunter.Position);
                    var moveCells = Walk(world, moveFar[0], FrontRoomsStartGroup.Rung3Max).TryGetValue(moveCell, out var mc) ? mc : -1;
                    var moveRung = moveHunter.LastFirstSend.rung;
                    var moveW = moveHunter.WarningDistanceAt(moveCell, moveFeet);
                    var moveKept = moveStepped
                        ? moveCells >= FrontRoomsStartGroup.Rung2Min && (moveRung > 2 || moveW <= FrontRoomsMapHunter.FirstSendMaxW + .01f)
                        : moveHunter.State == HunterState.Away;
                    // The try from the new placement, or its skip; nothing before it. A hold begun where it was placed (its rung lost
                    // there) placed it again itself, and its line says so (a step-in refused as seen re-picks before any hold).
                    var moveReach = moveStepped ? FirstLessonReach(world, moveCell, moveFeet, out _, out _, out _, out _) : 0;
                    var moveLine = moveHunter.LastShowReport;
                    var moveStale = moveHeld && moveHeldAt == moveFrom;
                    var moveAgain = moveLine.Contains(", the first send placed again ");
                    var moveTry = !moveStepped ? moveHunter.ShowStopTries == 0 && moveLine.Length == 0
                        : (moveReach > 0 ? moveHunter.ShowStopTries == 1 && moveLine.StartsWith("show: ") && !moveLine.StartsWith("show: skipped")
                            : moveHunter.ShowStopTries == 0 && moveLine.StartsWith("show: skipped (") && moveLine.Contains(" of the Relay at " + moveCell))
                          && (!moveStale || moveAgain);
                    body.transform.position = line0;
                    Physics.SyncTransforms();
                    Check(moveHeld && moveKept && moveTry,
                        label + "the first send held by the search, the player " + Walk(world, moveFrom, 30)[moveFar[0]] + " walking cells from its placement " + moveFrom + " at " + moveFar[0]
                        + " as its step-in came due: held (" + moveHeld + (moveHeld ? " at " + moveHeldAt : "") + "), " + (moveStepped ? "stepped in at " + moveCell + ", " + moveCells
                        + " walking cells from the player, rung " + moveRung + ", W " + moveW.ToString("0.0", inv) + " m, " + moveReach + " cells a show could stand in within reach"
                        : "not on the map (" + moveHunter.State + ")") + ", tries " + moveHunter.ShowStopTries + " - " + moveLine);
                }
                t.Reset();
            }
            FrontRoomsRelayTraces.GalleryForTools = false;
        }

        // 4b. The show's reach (a try is spent only when a show can be reached from where the Relay steps in; FirstLessonReach checks
        //     it apart from the hunter), the territory lamps on:
        //     a. a Normal dispatch for a call 24 or more walking cells off, placed where no show can be reached: its step-in is not
        //        held and comes at its arrive delay, no try is spent, one line "show: skipped (...)" with its cell, its W, the tries
        //        left and its encounter (the run's first that came this far opens the window: "tries left 2, encounter 1 of 3"), and
        //        LastShowRejections the reach's own counts, each the check's;
        //     b. the same dispatch after a first try (tools): skipped too, its encounter counted ("tries left 1, encounter 2 of 3");
        //     c. row 4's first send (a show reachable) with the territory lamps' cap full (no circuit may shed): held as its step-in
        //        comes due, a try spent, searched at once and every 0.5 s for 10 s, then "show: none" carrying the last search's
        //        rejections rule by rule (its walk the check's own, adding up, no candidate), LastShowRejections the same.
        //     a and b need no reachable first send; c is row 4's, run only when row 4 found one.
        {
            var reachLabel = label + "the show's reach: ";
            t.Reset();
            FrontRoomsRelayTraces.GalleryForTools = false;
            FrontRoomsRelayCall FarCall(GridCoord e) => new FrontRoomsRelayCall(world.CellCenter(e), 0, FrontRoomsRelayCallCause.Summon, false, false, 20f);
            float ToStepIn(FrontRoomsMapHunter hunter, out bool held, out float heldAt)
            {
                held = false;
                heldAt = -1f;
                var at = 0f;
                for (var i = 0; i < 1500; i++)
                {
                    at += Dt;
                    hunter.Tick(Dt, feet, playerEye, forward);
                    if (hunter.ShowStopSearching && !held)
                    {
                        held = true;
                        heldAt = at;
                    }
                    if (hunter.OnMap) return at;
                }
                return -1f;
            }
            var field = new FrontRoomsMapPathField(45f);
            field.Build(world, playerCell);

            // a. The far dispatch: the first far call (farthest first) whose placement no show can be reached from, each tried on a
            //    hunter of its own (the same seed), so nothing of a tried one carries over.
            var farCells = Walk(world, playerCell, 40).Where(p => p.Value >= 24 && !world.InStartArea(p.Key) && !world.InStairwell(p.Key)).OrderByDescending(p => p.Value)
                .ThenBy(p => p.Key.x).ThenBy(p => p.Key.y).Select(p => p.Key).Take(FirstLessonFarTries).ToList();
            FrontRoomsMapHunter far = null;
            var farEstimate = default(GridCoord);
            var farCell = default(GridCoord);
            int farWalked = 0, farOut = 0, farOverW = 0, farWayNear = 0;
            var farTried = new List<string>();
            foreach (var e in farCells)
            {
                var h = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, FirstLessonFarSeed);
                h.Arm();
                if (!h.Dispatch(FarCall(e), FrontRoomsRelayPlacement.Normal, feet, playerEye, forward))
                {
                    farTried.Add(e + " not placed");
                    continue;
                }
                var cell = world.CellOf(h.Position);
                var reach = FirstLessonReach(world, cell, feet, out farWalked, out farOut, out farOverW, out farWayNear);
                farTried.Add(e + " at " + cell + " (" + reach + " reachable)");
                if (reach > 0) continue;
                far = h;
                farEstimate = e;
                farCell = cell;
                break;
            }
            if (far == null)
            {
                Check(false, reachLabel + "no far Normal dispatch placed where no show can be reached: " + string.Join("; ", farTried));
            }
            else
            {
                var farLines = new List<string>();
                far.ShowStopLogged += line => farLines.Add(line);
                var farW = Mathf.Min(field.DistanceTo(farCell), 3f * Vector3.Distance(far.Position, feet));
                var farAt = ToStepIn(far, out var farHeld, out _);
                var fr = far.LastShowRejections;
                var farLine = farLines.Count > 0 ? farLines[0] : "no line";
                var farHead = "show: skipped (no cell " + FrontRoomsMapHunter.ShowMinMetres.ToString("0", inv) + "-" + FrontRoomsMapHunter.ShowMaxMetres.ToString("0", inv) + " m and W "
                    + FrontRoomsMapHunter.FirstSendMaxW.ToString("0", inv) + " m or less within " + FrontRoomsMapHunter.ShowWalkCells + " walking cells of the Relay at " + farCell;
                Check(!farHeld && farAt >= 0f && Mathf.Abs(farAt - delay) <= 2f * Dt && far.ShowStopTries == 0 && far.ShowStopEncounters == 1 && !far.ShowStopSearching && farLines.Count == 1
                      && farLine == far.LastShowReport && farLine.StartsWith(farHead) && (farWayNear > 0) == farLine.Contains(" whose way keeps off the player")
                      && farLine.Contains(", W " + farW.ToString("0.0", inv) + " m; tries left " + (FrontRoomsMapHunter.ShowTries - 1) + ", encounter 1 of " + FrontRoomsMapHunter.ShowTries + "; "
                          + farWalked + (farWalked == 1 ? " cell" : " cells") + " walked")
                      && farW >= FrontRoomsMapHunter.StepInMinW - .01f && fr.searches == 0 && fr.reachable == 0 && fr.walked == farWalked && fr.distance == farOut && fr.w == farOverW
                      && fr.wayNear == farWayNear && fr.excluded + fr.nearSide + fr.cannotShed + fr.circuitNear + fr.candidates == 0,
                    reachLabel + "a Normal dispatch for a call at " + farEstimate + ", placed at " + farCell + " (W " + farW.ToString("0.0", inv) + " m; walked " + farWalked + ": out of 15-30 m "
                    + farOut + ", W over 30 " + farOverW + ", the way too near " + farWayNear + "), stepped in at " + farAt.ToString("0.00", inv) + " s (arrive delay " + delay.ToString("0.00", inv)
                    + " s), held " + farHeld + ", tries " + far.ShowStopTries + ", encounters " + far.ShowStopEncounters + ", " + farLines.Count + " line(s): " + farLine
                    + " - LastShowRejections: walked " + fr.walked + ", out " + fr.distance + ", W " + fr.w + ", way " + fr.wayNear + ", reachable " + fr.reachable + ", searches " + fr.searches);

                // b. The same dispatch (the same seed and call; tools draw nothing from the hunter's sequence) after a first try made
                //    through tools: skipped, and its encounter, the second since that try, counted.
                var again = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, FirstLessonFarSeed);
                again.Arm();
                var toolsCall = new FrontRoomsRelayCall(relayFeet, 0, FrontRoomsRelayCallCause.Summon, false, false, 0f);
                var againFirst = again.PlaceOnMapForTools(toolsCall, relayFeet, forward) && again.TryShowForTools(feet, playerEye, forward);
                again.SendAway(FrontRoomsRelayAwayReason.Test);
                t.Reset();
                var againLines = new List<string>();
                again.ShowStopLogged += line => againLines.Add(line);
                var againPlaced = again.Dispatch(FarCall(farEstimate), FrontRoomsRelayPlacement.Normal, feet, playerEye, forward);
                var againCell = world.CellOf(again.Position);
                var againReach = FirstLessonReach(world, againCell, feet, out _, out _, out _, out _);
                var againHeld = false;
                var againAt = againPlaced ? ToStepIn(again, out againHeld, out _) : -1f;
                var againLine = againLines.Count > 0 ? againLines[0] : "no line";
                Check(againFirst && againPlaced && againCell == farCell && againReach == 0 && !againHeld && Mathf.Abs(againAt - delay) <= 2f * Dt && againLines.Count == 1
                      && again.ShowStopTries == 1 && again.ShowStopEncounters == 2 && againLine.StartsWith("show: skipped (")
                      && againLine.Contains("; tries left 1, encounter 2 of " + FrontRoomsMapHunter.ShowTries + "; "),
                    reachLabel + "after a first try (" + againFirst + "), the same far dispatch (placed at " + againCell + ", " + againReach + " reachable) stepped in at " + againAt.ToString("0.00", inv)
                    + " s, held " + againHeld + ": tries " + again.ShowStopTries + ", encounters " + again.ShowStopEncounters + " - " + againLine);
            }

            // c. Row 4's first send, a show reachable, with no circuit that may shed (none without it: row 4 said so).
            if (sendSeed >= 0)
            {
                t.Reset();
                var capFull = FirstLessonFillCap(world, t);
                var hReach = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, sendSeed);
                hReach.Arm();
                var reachLines = new List<string>();
                hReach.ShowStopLogged += line => reachLines.Add(line);
                var reachPlaced = hReach.Dispatch(sendCall, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward);
                var reachHeld = false;
                var reachHeldAt = -1f;
                var reachAt = reachPlaced ? ToStepIn(hReach, out reachHeld, out reachHeldAt) : -1f;
                var reachCell = world.CellOf(hReach.Position);
                var reachPass = FirstLessonReach(world, reachCell, feet, out var reachWalked, out _, out _, out _);
                var r = hReach.LastShowRejections;
                var reachLine = reachLines.Count > 0 ? reachLines[0] : "no line";
                var band = "out of " + FrontRoomsMapHunter.ShowMinMetres.ToString("0", inv) + "-" + FrontRoomsMapHunter.ShowMaxMetres.ToString("0", inv) + " m";
                // A count is named with its number, and a rule that left nothing out is not named.
                bool Named(string what, int n) => n > 0 ? reachLine.Contains(", " + what + " " + n) : !reachLine.Contains(", " + what + " ");
                var named = Named("excluded", r.excluded) && Named(band, r.distance) && Named("W over " + FrontRoomsMapHunter.FirstSendMaxW.ToString("0", inv), r.w)
                    && Named("near side", r.nearSide) && Named("way too near", r.wayNear) && Named("cannot take a trace", r.cannotShed) && Named("circuit near the way", r.circuitNear);
                Check(capFull && reachPlaced && reachCell == sendCell && reachPass > 0 && reachHeld && Mathf.Abs(reachHeldAt - delay) <= 2f * Dt
                      && reachAt - reachHeldAt >= FrontRoomsMapHunter.ShowSearchSeconds - 2f * Dt && hReach.ShowStopTries == 1 && hReach.ShowStopEncounters == 1 && reachLines.Count == 1
                      && reachLine == hReach.LastShowReport && reachLine.StartsWith("show: none (no show circuit in ") && reachLine.Contains(", " + r.searches + " searches over ")
                      && r.searches >= 20 && r.searches <= 21 && reachLine.Contains("; the last search: " + r.walked + (r.walked == 1 ? " cell" : " cells") + " walked")
                      && reachLine.EndsWith(", no candidate)") && named && r.walked == reachWalked && r.candidates == 0
                      && r.walked == r.excluded + r.distance + r.w + r.nearSide + r.wayNear + r.cannotShed + r.circuitNear
                      && r.bodyMisfit + r.notSeen + r.fewLit + r.untested + r.viewOut + r.reachable == 0,
                    reachLabel + "row 4's first send at " + reachCell + " (" + reachPass + " of " + reachWalked + " walked cells reachable), the cap full (" + capFull + "): held at "
                    + reachHeldAt.ToString("0.00", inv) + " s (arrive delay " + delay.ToString("0.00", inv) + " s) until " + reachAt.ToString("0.00", inv) + " s, tries " + hReach.ShowStopTries
                    + ", encounters " + hReach.ShowStopEncounters + " - " + reachLine + " - LastShowRejections: searches " + r.searches + ", walked " + r.walked + ", excluded " + r.excluded + ", out "
                    + r.distance + ", W " + r.w + ", near side " + r.nearSide + ", way " + r.wayNear + ", cannot shed " + r.cannotShed + ", circuit " + r.circuitNear + ", candidates " + r.candidates);
                t.Reset();
            }
        }

        // 4c. A held first send placed again during the hold keeps the search going (2026-12-11): row 4's first send with the
        //     territory lamps' cap full (no show can be picked, so the hold runs its 10 s); the player stands where it was placed
        //     until the hold's second search, then at the nearest cell 21-30 walking cells from the placement (doors passable, as the
        //     ladder's own search: out of every rung) that does not see it and has a first send of its own (a probe's ladder). Its
        //     rung lost there, it is placed again at once (the hold's note "held for the show stop: placed again" on
        //     LastArriveReport), with no fresh arrive delay (ArriveSecondsLeft 0 through the hold), and its new cell is searched from
        //     within ShowRetrySeconds of the re-placement; the hold's clock runs on (the step-in at its 10 s, one line "show: none (no
        //     show circuit in" with the re-placement counted, 20 or more searches: a fresh 3 s arrive delay would leave about 15).
        if (sendSeed >= 0)
        {
            var againLabel = label + "a held first send placed again during the hold: ";
            t.Reset();
            FrontRoomsRelayTraces.GalleryForTools = false;
            var againCap = FirstLessonFillCap(world, t);
            var hAgain = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, sendSeed);
            hAgain.Arm();
            var againLines = new List<string>();
            hAgain.ShowStopLogged += line => againLines.Add(line);
            var againPlaced = hAgain.Dispatch(sendCall, FrontRoomsRelayPlacement.FirstSend, feet, playerEye, forward);
            var placedFeet = hAgain.Position;
            var placedCell = world.CellOf(placedFeet);
            var far = default(GridCoord);
            var haveFar = false;
            var farTried = new List<string>();
            if (againPlaced)
                foreach (var c in Walk(world, placedCell, 30).Where(p => p.Value >= FrontRoomsStartGroup.Rung3Max + 1 && !world.InStartArea(p.Key) && !world.InStairwell(p.Key))
                    .OrderBy(p => p.Value).ThenBy(p => p.Key.x).ThenBy(p => p.Key.y).Select(p => p.Key).Take(FirstLessonFarTries).ToList())
                {
                    var cFeet = world.CellCenter(c);
                    var cEye = cFeet + up;
                    body.transform.position = cFeet;
                    Physics.SyncTransforms();
                    if (FirstLessonVisible(body, cEye, placedFeet + Vector3.up * FrontRoomsMapHunter.RelayLowPoint)
                        || FirstLessonVisible(body, cEye, placedFeet + Vector3.up * FrontRoomsMapHunter.RelayHighPoint))
                    {
                        farTried.Add(c + " sees it");
                        continue;
                    }
                    var probe = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 861);
                    probe.Arm();
                    var probed = probe.Dispatch(sendCall, FrontRoomsRelayPlacement.FirstSend, cFeet, cEye, forward);
                    probe.SendAway(FrontRoomsRelayAwayReason.Test);
                    if (!probed)
                    {
                        farTried.Add(c + " has no first send");
                        continue;
                    }
                    far = c;
                    haveFar = true;
                    break;
                }
            body.transform.position = feet;
            Physics.SyncTransforms();
            if (!againCap || !againPlaced || !haveFar)
            {
                Check(false, againLabel + "no fixture: the cap full " + againCap + ", row 4's first send placed " + againPlaced + " at " + placedCell + "; a cell 21-30 walking cells off it, out of its"
                    + " sight, with a first send of its own: " + (farTried.Count > 0 ? string.Join("; ", farTried) : "none tried"));
            }
            else
            {
                var farFeet = world.CellCenter(far);
                var farEye = farFeet + up;
                float clock = 0f, heldAt = -1f, movedAt = -1f, againAt = -1f, placedAt = -1f, nextAt = -1f, stepAt = -1f, delayLeft = 0f;
                int searchesAtMove = 0, searchesAtPlace = 0;
                var note = "";
                var newCell = default(GridCoord);
                var nextCell = default(GridCoord);
                var wasRepicking = false;
                for (var i = 0; i < 1500 && stepAt < 0f && hAgain.State != HunterState.Away; i++)
                {
                    clock += Dt;
                    var moved = movedAt >= 0f;
                    hAgain.Tick(Dt, moved ? farFeet : feet, moved ? farEye : playerEye, forward);
                    if (heldAt < 0f && hAgain.ShowStopSearching) heldAt = clock;
                    if (heldAt >= 0f && hAgain.State == HunterState.Arrive) delayLeft = Mathf.Max(delayLeft, hAgain.ArriveSecondsLeft);
                    var searches = hAgain.ShowStopSearches;
                    var repicking = hAgain.ArriveRepicking;
                    if (moved && repicking && !wasRepicking && againAt < 0f)
                    {
                        againAt = clock;
                        note = hAgain.LastArriveReport;
                    }
                    if (againAt >= 0f && placedAt < 0f && !repicking && hAgain.State == HunterState.Arrive)
                    {
                        placedAt = clock;
                        newCell = world.CellOf(hAgain.Position);
                        searchesAtPlace = searches;
                    }
                    if (placedAt >= 0f && nextAt < 0f && searches > searchesAtPlace)
                    {
                        nextAt = clock;
                        nextCell = world.CellOf(hAgain.Position);
                    }
                    wasRepicking = repicking;
                    // The move, once the hold's second search has run.
                    if (!moved && heldAt >= 0f && searches >= 2)
                    {
                        movedAt = clock;
                        searchesAtMove = searches;
                        body.transform.position = farFeet;
                        Physics.SyncTransforms();
                    }
                    if (hAgain.OnMap) stepAt = clock;
                }
                var againLine = againLines.Count > 0 ? againLines[0] : "no line";
                var ar = hAgain.LastShowRejections;
                var searchedIn = nextAt >= 0f && placedAt >= 0f ? nextAt - placedAt : float.PositiveInfinity;
                Check(heldAt >= 0f && Mathf.Abs(heldAt - delay) <= 2f * Dt && searchesAtMove == 2 && againAt >= 0f && againAt - movedAt <= 2f * Dt
                      && note.Contains("held for the show stop: placed again") && placedAt >= 0f && newCell != placedCell
                      && searchedIn <= FrontRoomsMapHunter.ShowRetrySeconds + 2f * Dt && nextCell == newCell && delayLeft < FirstLessonNoDelay
                      && stepAt >= 0f && Mathf.Abs(stepAt - heldAt - FrontRoomsMapHunter.ShowSearchSeconds) <= 2f * Dt && hAgain.ShowStopTries == 1 && againLines.Count == 1
                      && againLine == hAgain.LastShowReport && againLine.StartsWith("show: none (no show circuit in ") && againLine.Contains(", the first send placed again ")
                      && ar.searches >= 20,
                    againLabel + "row 4's first send at " + placedCell + ", the cap full: held at " + heldAt.ToString("0.00", inv) + " s (arrive delay " + delay.ToString("0.00", inv) + " s), the player at "
                    + far + " (" + Walk(world, placedCell, 30)[far] + " walking cells off it) after " + searchesAtMove + " searches, at " + movedAt.ToString("0.00", inv) + " s; placed again at "
                    + (againAt >= 0f ? againAt.ToString("0.00", inv) : "-") + " s (\"" + note + "\") into " + newCell + " at " + (placedAt >= 0f ? placedAt.ToString("0.00", inv) : "-")
                    + " s, searched from " + nextCell + " " + (float.IsPositiveInfinity(searchedIn) ? "never" : searchedIn.ToString("0.00", inv) + " s") + " after (at most "
                    + FrontRoomsMapHunter.ShowRetrySeconds.ToString("0.0", inv) + " s), the most arrive delay left during the hold " + delayLeft.ToString("0.00", inv) + " s; the step-in at "
                    + (stepAt >= 0f ? stepAt.ToString("0.00", inv) : "-") + " s (" + (stepAt >= 0f && heldAt >= 0f ? (stepAt - heldAt).ToString("0.00", inv) : "-") + " s after the hold began), tries "
                    + hAgain.ShowStopTries + ", " + ar.searches + " searches - " + againLine);
            }
            hAgain.SendAway(FrontRoomsRelayAwayReason.Test);
            body.transform.position = line0;
            Physics.SyncTransforms();
            t.Reset();
        }

        // 4d. The sight tests' cap (2026-12-11: ShowSightTests 32, 16 before), no FLOW target here: the player's eye is put under the
        //     floor slab, so no candidate is seen and each that fits takes its sight tests until the cap (the eye is the one
        //     viewpoint). Over player cells near the spawn (every FirstLessonCapStride-th), each with the Relay 6-9 walking cells
        //     behind them: every search tests at most 32 candidates, nearest by walking first, each candidate counted once (body
        //     misfit, not seen, too few lit, untested) and the rest past the cap untested; one tests more than the old 16, or one
        //     with more than 32 that fit tests exactly 32 (the search stops there).
        {
            var capLabel = label + "the sight tests' cap: ";
            t.Reset();
            FrontRoomsRelayTraces.GalleryForTools = false;
            var capFinder = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 871);
            int capSearches = 0, capPicks = 0, capBad = 0, capMost = 0, capFit = 0;
            var capBound = "";
            var capBadRows = new List<string>();
            var capCells = FirstLessonCells(world);
            for (var a = 0; a < capCells.Count && a < FirstLessonCapPlayers * FirstLessonCapStride && capBound.Length == 0; a += FirstLessonCapStride)
            {
                var p = capCells[a];
                var pFeet = world.CellCenter(p);
                var pEye = pFeet + Vector3.down * FirstLessonUnderFloor;
                body.transform.position = pFeet;
                Physics.SyncTransforms();
                var relays = Walk(world, p, FirstLessonCapRelayMax).Where(q => q.Value >= FirstLessonCapRelayMin && !world.InStartArea(q.Key) && !world.InStairwell(q.Key))
                    .OrderBy(q => q.Value).ThenByDescending(q => FirstLessonFlat(world.CellCenter(q.Key) - pFeet).sqrMagnitude).ThenBy(q => q.Key.x).ThenBy(q => q.Key.y)
                    .Select(q => q.Key).Take(FirstLessonCapRelays).ToList();
                foreach (var rc in relays)
                {
                    var rFeet = world.CellCenter(rc);
                    var look = FirstLessonFlat(pFeet - rFeet);
                    if (look.sqrMagnitude < 1e-4f) continue;
                    look.Normalize();
                    capFinder.DebugPlace(rFeet, look);
                    var capFound = capFinder.FindShowForTools(pFeet, pEye, look, out _, out var cr);
                    capSearches++;
                    var tested = cr.notSeen + cr.fewLit + (capFound ? 1 : 0);
                    var ok = tested <= FrontRoomsMapHunter.ShowSightTests
                        && (capFound ? cr.untested == 0
                            : cr.candidates == cr.bodyMisfit + cr.notSeen + cr.fewLit + cr.untested && (cr.untested == 0 || tested == FrontRoomsMapHunter.ShowSightTests));
                    if (!ok)
                    {
                        capBad++;
                        if (capBadRows.Count < 4)
                            capBadRows.Add(p + " with the Relay at " + rc + ": " + cr.candidates + " candidates, body misfit " + cr.bodyMisfit + ", not seen " + cr.notSeen + ", too few lit " + cr.fewLit
                                + ", untested " + cr.untested + (capFound ? ", a pick" : ""));
                    }
                    if (capFound)
                    {
                        capPicks++;
                        continue;
                    }
                    capMost = Mathf.Max(capMost, tested);
                    capFit = Mathf.Max(capFit, cr.candidates - cr.bodyMisfit);
                    if (cr.untested > 0 && ok)
                    {
                        capBound = p + " with the Relay at " + rc + ": " + cr.candidates + " candidates, " + cr.bodyMisfit + " body misfits, " + tested + " tested, " + cr.untested + " untested";
                        break;
                    }
                }
            }
            body.transform.position = line0;
            Physics.SyncTransforms();
            Check(FrontRoomsMapHunter.ShowSightTests == 32 && capSearches > 0 && capBad == 0 && (capBound.Length > 0 || capMost > FirstLessonOldSightTests),
                capLabel + "ShowSightTests " + FrontRoomsMapHunter.ShowSightTests + "; " + capSearches + " searches with the eye under the floor (" + capPicks + " picks), each testing at most "
                + FrontRoomsMapHunter.ShowSightTests + " candidates and counting the rest untested (wrong " + capBad + (capBadRows.Count > 0 ? ": " + string.Join("; ", capBadRows) : "") + "); the most tested "
                + capMost + " (more than the old " + FirstLessonOldSightTests + ": " + (capMost > FirstLessonOldSightTests) + "), the most that fit " + capFit + "; "
                + (capBound.Length > 0 ? "the cap reached: " + capBound : "no search with more than " + FrontRoomsMapHunter.ShowSightTests + " that fit"));
            t.Reset();
        }

        // 5. With an EXIT behind the player (N 3-8 walking cells back, X = N + (0, 1) at chunk-local 1..6): the far side is the FLOW
        //    field's, and the show cell keeps more than 2 cells off the way the first send's ladder keeps clear toward N (FlowRoute,
        //    as KeepWayForTools reads it: no cue driver here, so the walking route from the player's cell to N; 2026-12-11: before,
        //    the FLOW field's steepest descent, whose gap is still given for information).
        {
            var exitX = default(GridCoord);
            var haveExit = false;
            foreach (var pair in Walk(world, playerCell, 8).OrderBy(p => p.Value).ThenBy(p => p.Key.x).ThenBy(p => p.Key.y))
            {
                if (pair.Value < 3) continue;
                var n = pair.Key;
                var x = new GridCoord(n.x, n.y + 1);
                var o = MapGrid.ChunkOrigin(MapGrid.ChunkOf(x));
                int li = x.x - o.x, lj = x.y - o.y;
                if (li < 1 || li > MapGrid.ChunkCells - 2 || lj < 1 || lj > MapGrid.ChunkCells - 2) continue;
                if (Vector3.Dot(FirstLessonFlat(world.CellCenter(n) - feet), dir) > -MapGrid.CellSize) continue;
                if (world.InStartArea(x) || world.InStartArea(n) || !world.IsBuilt(x)) continue;
                // X never the player's cell or beside it (N lies behind; X is one cell north of it).
                if (Mathf.Max(Mathf.Abs(x.x - playerCell.x), Mathf.Abs(x.y - playerCell.y)) <= 1) continue;
                exitX = x;
                haveExit = true;
                break;
            }
            if (!haveExit)
            {
                Check(false, label + "no cell 3-8 walking cells behind the player for an EXIT's N");
            }
            else
            {
                world.SetExitArea(exitX);
                var n = world.ExitFrontCell;
                var flowField = new FrontRoomsMapPathField(90f);
                flowField.Build(world, n);
                var playerMetres = flowField.DistanceTo(playerCell);
                var route = new List<GridCoord> { playerCell };
                var cell = playerCell;
                var here = playerMetres;
                for (var i = 0; i < 64 && here > 0f && !float.IsPositiveInfinity(here); i++)
                {
                    var best = cell;
                    var bestMetres = here;
                    for (var dy = -1; dy <= 1; dy++)
                    for (var dx = -1; dx <= 1; dx++)
                    {
                        if (dx == 0 && dy == 0) continue;
                        var next = new GridCoord(cell.x + dx, cell.y + dy);
                        var metres = flowField.DistanceTo(next);
                        if (metres < bestMetres)
                        {
                            bestMetres = metres;
                            best = next;
                        }
                    }
                    if (best == cell) break;
                    cell = best;
                    here = bestMetres;
                    route.Add(cell);
                }
                var flowFinder = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning(), body, null, 841);
                flowFinder.DebugPlace(relayFeet, forward);
                var flowFound = flowFinder.FindShowForTools(feet, playerEye, forward, out var flowPick);
                var margin = flowFound ? flowField.DistanceTo(flowPick.cell) - playerMetres : float.NaN;
                // The way rule 3 keeps the dark off (FlowRoute for the player now; LastFlowRoute is left as it was): the walking route,
                // from the player's cell to N.
                var keepWay = new List<GridCoord>();
                flowFinder.KeepWayForTools(feet, keepWay, out var keepSource);
                var keepOk = keepSource == 2 && keepWay.Count > 0 && keepWay[0] == playerCell && keepWay[keepWay.Count - 1] == n;
                int gap = int.MaxValue, descentGap = int.MaxValue;
                if (flowFound)
                {
                    foreach (var r in keepWay) gap = Mathf.Min(gap, Mathf.Max(Mathf.Abs(r.x - flowPick.cell.x), Mathf.Abs(r.y - flowPick.cell.y)));
                    foreach (var r in route) descentGap = Mathf.Min(descentGap, Mathf.Max(Mathf.Abs(r.x - flowPick.cell.x), Mathf.Abs(r.y - flowPick.cell.y)));
                }
                // Rule 3 for the circuit: every cell it would shed (the EXIT still set) on the FLOW field's far side and more than 2
                // cells off the way kept clear, so the dark is never on the way the arrows point.
                var flowShed = new List<GridCoord>();
                if (flowFound) t.TraceableCellsOf(flowPick.circuit, flowShed);
                int circuitGap = int.MaxValue, circuitDescentGap = int.MaxValue;
                var circuitMargin = float.PositiveInfinity;
                foreach (var c in flowShed)
                {
                    circuitMargin = Mathf.Min(circuitMargin, flowField.DistanceTo(c) - playerMetres);
                    foreach (var r in keepWay) circuitGap = Mathf.Min(circuitGap, Mathf.Max(Mathf.Abs(r.x - c.x), Mathf.Abs(r.y - c.y)));
                    foreach (var r in route) circuitDescentGap = Mathf.Min(circuitDescentGap, Mathf.Max(Mathf.Abs(r.x - c.x), Mathf.Abs(r.y - c.y)));
                }
                var flowEye = flowFound && flowPick.view > 0 ? world.CellCenter(flowPick.viewCell) + up : playerEye;
                var flowSeen = flowFound && FirstLessonSeen(world, body, flowEye, flowPick.point + Vector3.up * FrontRoomsMapHunter.RelayLowPoint)
                    && FirstLessonSeen(world, body, flowEye, flowPick.point + Vector3.up * FrontRoomsMapHunter.RelayHighPoint);
                var lastFlow = flowFinder.LastFlowRoute.Count;
                // 5b. Rule 1's route with this EXIT (2026-12-11; no cue driver here, so the walking route toward N), checked apart
                //     from the hunter (FirstLessonRouteWalk); the first send's kept-clear way (LastFlowRoute) left as it was; and with
                //     the EXIT gone (no FLOW target), no route.
                var routeFaults = new List<string>();
                var routeChecked = FirstLessonRouteWalk(world, flowFinder, n, flowField, routeFaults, out var routeSteps, out var flowCut);
                var routeFlowKept = flowFinder.LastFlowRoute.Count == lastFlow;
                world.ClearExitArea();
                var routeAfter = flowFinder.ShowRouteForTools(feet, new List<GridCoord>());
                Check(!float.IsPositiveInfinity(playerMetres) && flowFound && margin >= FrontRoomsStartGroup.FarSideMetres && keepOk && gap > FrontRoomsMapHunter.FirstSendWalkGap && flowSeen
                      && lastFlow == 0 && flowShed.Count > 0 && circuitGap > FrontRoomsMapHunter.FirstSendWalkGap && circuitMargin >= FrontRoomsStartGroup.FarSideMetres,
                    label + "an EXIT at " + exitX + " (N " + n + ", " + playerMetres.ToString("0.0", inv) + " m of FLOW field from the player; the way kept clear, KeepWayForTools source " + keepSource + ", "
                    + keepWay.Count + " cells from " + (keepWay.Count > 0 ? keepWay[0].ToString() : "-") + " to " + (keepWay.Count > 0 ? keepWay[keepWay.Count - 1].ToString() : "-") + ", the walking route from the player's cell to N "
                    + keepOk + "): " + (flowFound ? "the pick " + flowPick.circuit + " at " + flowPick.cell + ", " + margin.ToString("0.0", inv) + " m farther from N than the player (at least "
                    + FrontRoomsStartGroup.FarSideMetres.ToString("0", inv) + "), " + gap + " cells off the way kept clear (" + descentGap + " off the FLOW field's descent of " + route.Count + " cells, kept before), seen from "
                    + (flowPick.view == 0 ? "the player's eye" : "route cell " + flowPick.view) + " (" + flowSeen + "); the " + flowShed.Count + " cells its circuit would shed at least "
                    + (float.IsPositiveInfinity(circuitMargin) ? "-" : circuitMargin.ToString("0.0", inv)) + " m farther from N and " + circuitGap + " cells off the way kept clear (" + circuitDescentGap
                    + " off the descent); the first send's own kept-clear way left as it was (" + lastFlow + " cells)" : "no show circuit"));
                Check(routeChecked >= FirstLessonRouteMin && routeFaults.Count == 0 && routeFlowKept && routeAfter == 0,
                    label + "rule 1's route toward the EXIT's N " + n + " (the walking route, no cue driver here): from " + routeChecked + " player cells within " + FirstLessonRouteCells
                    + " walking cells of N (at least " + FirstLessonRouteMin + "), " + routeSteps + " steps read, none through a wall or glass, no diagonal past a corner or a column, each nearer N"
                    + " by the walking metres, short of " + FrontRoomsMapHunter.ShowRouteCells + " cells only at N (faults: " + (routeFaults.Count > 0 ? string.Join("; ", routeFaults) : "none")
                    + "); the FLOW route rule 1 read before would have stepped through or past one from " + flowCut + " of those cells; the first send's kept-clear way left as it was ("
                    + routeFlowKept + "); with no FLOW target, " + routeAfter + " route cells");
            }
        }
        t.Reset();
        FrontRoomsRelayTraces.GalleryForTools = true;
    }
#endif
}
