using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

// ---------- The sound layer's two read-only hooks (2026-12-19; the sound design line's 12-18 proposal, items 5 and 7) ----------
// SoundHookRows (MAP_GENERATION.md "Warning lamps", the hooks bullet):
// - PathEntryRow: FrontRoomsMapHunter.TryPathEntryToPlayer on a seeded map. For up to 5 rooms near the spawn (a room set of 4
//   cells or more), the player in the room facing away and the Relay 12-36 m of field away outside it: true; the point on the
//   floor, on the set's boundary (CrossingPoint of an outside cell and an inside one, or their shared corner on a diagonal);
//   the outside cell no farther down the player field than the Relay, the inside one nearer. False with the Relay inside the
//   set, and for a hunter never placed (not on the map).
// - WarnPhaseRow: FrontRoomsWarnLamps.WarnPhase on a room with live lamps (Brownout, Reduce flashing off). An episode at stage 1:
//   PhaseSag on its first WarnBurst's tick, PhaseHome on the tick that burst ends (Bursting false), nothing on its later bursts;
//   stage 0 as an episode's first burst begins: its sag, then home within the sag's release; an episode begun at stage 2: sag
//   and home again on its first burst only. Nothing at stage 0, nothing left pending.
public static partial class FrontRoomsMapInteractionTests
{
    static void SoundHookRows(List<GameObject> roots)
    {
        PathEntryRow(roots);
        WarnPhaseRow(roots);
    }

    static void PathEntryRow(List<GameObject> roots)
    {
        const string label = "path entry (12-19, the sound layer's steps): ";
        var inv = CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), 227f, "MAP INTERACTION TEST / path entry");
        world.BuildForCapture();
        Physics.SyncTransforms();
        var mid = world.CellOf(world.SpawnWorldPosition);
        var set = new List<GridCoord>();
        var inSet = new HashSet<GridCoord>();
        var rooms = new HashSet<GridCoord>();
        var field = new FrontRoomsMapPathField(45f);
        var hunter = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning { sightRange = 0f }, null, null, 61);
        int asked = 0, right = 0, inSight = 0;
        string sample = null, bad = null;
        var insideFalse = true;
        for (var y = mid.y - 10; y <= mid.y + 10 && asked < 5; y++)
        for (var x = mid.x - 10; x <= mid.x + 10 && asked < 5; x++)
        {
            var p = new GridCoord(x, y);
            if (!world.IsBuilt(p)) continue;
            FrontRoomsWayfinding.RoomSet(world, p, set);
            // Each room once (its first cell), and only rooms of 4 cells or more.
            if (set.Count < 4 || !rooms.Add(set[0])) continue;
            inSet.Clear();
            foreach (var c in set) inSet.Add(c);
            field.Build(world, p);
            // The Relay: the first cell, ring by ring from p, outside the set and 12-36 m of field away.
            var q = default(GridCoord);
            var qFound = false;
            for (var r = 2; r <= 14 && !qFound; r++)
            for (var dy = -r; dy <= r && !qFound; dy++)
            for (var dx = -r; dx <= r && !qFound; dx++)
            {
                if (Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy)) != r) continue;
                var c = new GridCoord(p.x + dx, p.y + dy);
                var d = field.DistanceTo(c);
                if (inSet.Contains(c) || !world.IsBuilt(c) || d < 12f || d > 36f) continue;
                q = c;
                qFound = true;
            }
            if (!qFound) continue;
            var feet = world.CellCenter(p);
            var relayFeet = world.CellCenter(q);
            var away = feet - relayFeet;
            away.y = 0f;
            var eye = feet + Vector3.up * ModuleUnits.PlayerEye;
            hunter.DebugPlace(relayFeet);
            hunter.DebugRefreshSight(feet, eye, away.normalized);
            if (hunter.PlayerSeesRelay) { inSight++; continue; }
            asked++;
            var has = hunter.TryPathEntryToPlayer(out var point);
            // The boundary edge the point stands on: an inside cell a and an outside cell b (4 sides, then 4 corners).
            var onEdge = false;
            var downhill = false;
            if (has)
            {
                foreach (var a in set)
                {
                    for (var k = 0; k < 8 && !onEdge; k++)
                    {
                        var b = k < 4 ? a + Steps[k] : new GridCoord(a.x + (k < 6 ? 1 : -1), a.y + ((k & 1) == 0 ? 1 : -1));
                        if (inSet.Contains(b) || !world.IsBuilt(b)) continue;
                        var at = k < 4 ? world.CrossingPoint(b, a) : (world.CellCenter(a) + world.CellCenter(b)) * .5f;
                        if ((at - point).sqrMagnitude > 1e-4f) continue;
                        onEdge = true;
                        downhill = field.DistanceTo(b) <= field.DistanceTo(q) + 1e-3f && field.DistanceTo(a) < field.DistanceTo(b);
                    }
                    if (onEdge) break;
                }
            }
            var floor = has && Mathf.Abs(point.y - feet.y) < 1e-3f;
            var good = has && floor && onEdge && downhill;
            if (good) right++;
            var line = "room at " + p + " (" + set.Count + " cells), the Relay at " + q + " (" + field.DistanceTo(q).ToString("0.0", inv) + " m): "
                + (has ? "(" + point.x.ToString("0.00", inv) + ", " + point.y.ToString("0.00", inv) + ", " + point.z.ToString("0.00", inv) + ")" : "false")
                + ", on the floor " + floor + ", on the boundary " + onEdge + ", downhill " + downhill;
            if (sample == null) sample = line;
            if (!good && bad == null) bad = line;
            // The Relay inside the set: false.
            hunter.DebugPlace(world.CellCenter(set[set.Count - 1]));
            hunter.DebugRefreshSight(feet, eye, away.normalized);
            if (hunter.TryPathEntryToPlayer(out _)) insideFalse = false;
        }
        // A hunter never placed: not on the map, false.
        var idle = new FrontRoomsMapHunter(world, new FrontRoomsHunterTuning { sightRange = 0f }, null, null, 67);
        var midFeet = world.CellCenter(mid);
        idle.DebugRefreshSight(midFeet, midFeet + Vector3.up * ModuleUnits.PlayerEye, Vector3.forward);
        var idleFalse = !idle.OnMap && !idle.TryPathEntryToPlayer(out _);
        Check(asked >= 3 && right == asked && insideFalse && idleFalse,
            label + right + " of " + asked + " rooms right (" + inSight + " skipped, in sight); " + (bad ?? sample) + "; the Relay inside the set: false "
            + insideFalse + "; a hunter never placed (OnMap " + idle.OnMap + "): false " + idleFalse);
    }

    static void WarnPhaseRow(List<GameObject> roots)
    {
        const string label = "warn phases (12-19, the sound layer's first burst): ";
        var inv = CultureInfo.InvariantCulture;
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), 229f, "MAP INTERACTION TEST / warn phases");
        world.BuildForCapture();
        var flashing = FrontRoomsSettings.ReduceFlashing;
        var clock = 0f;
        // (the clock, the phase) of every WarnPhase raised.
        var got = new List<Vector2>();
        Action<Vector3, int> on = (centre, phase) => got.Add(new Vector2(clock, phase));
        try
        {
            if (FrontRoomsSettings.ReduceFlashing) FrontRoomsSettings.SetReduceFlashing(false);
            FrontRoomsWarnLamps.WarnPhase += on;
            var mid = world.CellOf(world.SpawnWorldPosition);
            var far = world.CellCenter(new GridCoord(mid.x + 40, mid.y + 40));
            var probe = new FrontRoomsWarnLamps(world, 1);
            var p = Vector3.zero;
            var found = false;
            for (var y = mid.y - 10; y <= mid.y + 10 && !found; y++)
            for (var x = mid.x - 10; x <= mid.x + 10 && !found; x++)
            {
                var c = new GridCoord(x, y);
                if (!world.IsBuilt(c)) continue;
                probe.RoomForTools(world.CellCenter(c), far);
                if (probe.RoomSet.Count >= 4 && probe.LiveLamps.Count >= 2) { p = world.CellCenter(c); found = true; }
            }
            if (!found) { Check(false, label + "no room with 2 live lamps near the spawn"); return; }
            var probeQuiet = got.Count == 0;
            var warn = new FrontRoomsWarnLamps(world, 4242);
            var bursts = new List<float>();
            var ends = new List<float>();
            warn.WarnBurst += (centre, n) => bursts.Add(clock);
            void Run(float seconds, int stage)
            {
                for (var s = 0f; s < seconds - 1e-4f; s += Dt)
                {
                    clock += Dt;
                    var was = warn.Bursting;
                    warn.Tick(Dt, stage, false, p, far);
                    world.TickFixturesForTools(Dt);
                    if (was && !warn.Bursting) ends.Add(clock);
                }
            }
            // Exactly a sag on the burst's tick and a home on its end's tick from index `from` on.
            bool Pair(int from, float burst, float end) =>
                got.Count == from + 2 && (int)got[from].y == FrontRoomsWarnLamps.PhaseSag && Mathf.Abs(got[from].x - burst) < 1e-4f
                && (int)got[from + 1].y == FrontRoomsWarnLamps.PhaseHome && Mathf.Abs(got[from + 1].x - end) < 1e-4f;

            // Stage 0: nothing. An episode at stage 1 for 14 s: its first burst only.
            Run(1f, 0);
            var quiet = probeQuiet && got.Count == 0;
            Run(14f, 1);
            var e1Bursts = bursts.Count;
            var e1 = e1Bursts >= 2 && ends.Count >= 1 && Pair(0, bursts[0], ends[0]);
            var e1Text = e1Bursts + " bursts, sag " + (got.Count > 0 ? got[0].x.ToString("0.00", inv) : "-") + " s (burst " + (bursts.Count > 0 ? bursts[0].ToString("0.00", inv) : "-")
                + "), home " + (got.Count > 1 ? got[1].x.ToString("0.00", inv) : "-") + " s (end " + (ends.Count > 0 ? ends[0].ToString("0.00", inv) : "-") + "), " + got.Count + " phases";
            Run(8f, 0);
            var after1 = got.Count == 2;

            // Stage 0 as the next episode's first burst begins: its sag, then home within the sag's release.
            var b2 = bursts.Count;
            var g2 = got.Count;
            var t2 = clock;
            while (bursts.Count == b2 && clock - t2 < 3f) Run(Dt, 1);
            var abortAt = clock;
            Run(2f, 0);
            var homeIn = got.Count > g2 + 1 ? got[g2 + 1].x - abortAt : -1f;
            var abort = bursts.Count == b2 + 1 && got.Count == g2 + 2 && (int)got[g2].y == FrontRoomsWarnLamps.PhaseSag && Mathf.Abs(got[g2].x - bursts[b2]) < 1e-4f
                && (int)got[g2 + 1].y == FrontRoomsWarnLamps.PhaseHome && homeIn > 0f && homeIn <= FrontRoomsWarnLamps.SagRelease + 3f * Dt;
            Run(6f, 0);

            // An episode begun at stage 2: its first burst only.
            var b3 = bursts.Count;
            var n3 = ends.Count;
            var g3 = got.Count;
            // Long enough for a second burst: the first by 1.0 s, a sag of at most 2.2 s, a stage-2 gap of at most 4 s.
            Run(9f, 2);
            var e3Bursts = bursts.Count - b3;
            var e3 = e3Bursts >= 2 && ends.Count > n3 && Pair(g3, bursts[b3], ends[n3]);
            Run(4f, 0);
            var settled = warn.PhasesPending == 0 && got.Count == g3 + 2;
            Check(quiet && e1 && after1 && abort && e3 && settled,
                label + "stage 0 quiet " + quiet + "; an episode at stage 1: " + e1Text + " (" + e1 + "), none after (" + after1 + "); stage 0 as a first burst begins: home "
                + homeIn.ToString("0.000", inv) + " s later (" + abort + "); begun at stage 2: " + e3Bursts + " bursts, sag and home on the first only (" + e3 + "); none pending ("
                + settled + ")");
        }
        finally
        {
            FrontRoomsWarnLamps.WarnPhase -= on;
            if (FrontRoomsSettings.ReduceFlashing != flashing) FrontRoomsSettings.SetReduceFlashing(flashing);
        }
    }
}
