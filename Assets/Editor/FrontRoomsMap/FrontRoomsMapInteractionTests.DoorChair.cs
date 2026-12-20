using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// ---------- A caster chair in a doorway (Red 2026-12-20: a door shut on a chair standing in its doorway went through it) ----------
// FrontRoomsMapWorld.LimitByChairs with FrontRoomsCasterChair.MakeWay on a real map door (its own leaf, its own walls), the chair as Spawn
// builds it (the sidecar's one box). Nobody has to look at it: every frame the leaf's box and the chair's are measured against each other.
// 1. An E shuts the door on a chair standing anywhere in and by the doorway: eased at 60 frames a second, slammed at 30. The leaf is never
//    over 1.2 cm in the chair, the chair never in a wall, and the door latches. The same places with ChairsGiveWay off show the fault.
// 2. An E opens the door on a chair standing in its swing: the same, at rest at 95 deg.
// 3. Body doors on a real CharacterController: a walk and a squeeze push the leaf shut on a chair; a walk into a leaf that stands ajar toward
//    the body, a chair behind it, goes through (the leaf back through its frame, the chair ahead of it).
// 4. Something fixed behind the chair and beside it: the leaf waits, then rests on it, ajar (no latch, one knock, PassageBetween Ajar); once
//    that is gone the door opens and shuts.
// 5. A second chair behind it that cannot go either: sent off once, not every frame (the sound line plays every Pushed and Bumped).
// 6. A body that goes on pressing after the leaf has come to rest does not open it again at once.
// RunDoorChairBatch runs these alone; Execute runs them with the rest.
// Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    public static void RunDoorChairBatch()
    {
        report = new Report();
        var roots = new List<GameObject>();
        var profiles = new List<FrontRoomsLevelProfile>();
        try { DoorChairRows(roots, profiles); }
        catch (Exception e) { Check(false, "exception: " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace); }
        finally
        {
            foreach (var r in roots)
            {
                if (r == null) continue;
                var w = r.GetComponent<FrontRoomsMapWorld>();
                if (w != null) w.Release();
                UnityEngine.Object.DestroyImmediate(r);
            }
            foreach (var p in profiles) if (p != null) UnityEngine.Object.DestroyImmediate(p);
        }
        var pass = report.failed == 0 && report.passed > 0;
        report.verdict = (pass ? "PASS" : "FAIL") + ": " + report.passed + " passed, " + report.failed + " failed";
        var text = "[MapInteractionTests door and chair] " + report.verdict + "\n" + string.Join("\n", report.checks.ToArray());
        if (pass) Debug.Log(text); else Debug.LogError(text);
        if (!pass) throw new Exception(report.verdict);
    }

    const float LeafInMost = .012f;   // FrontRoomsCasterChair.LeafIn: what its own step leaves of a leaf in it

    sealed class ChairTrace
    {
        public float leafIn, step, seconds;
        public int inWall, frames;
        public string when = "";   // the leaf at its deepest

        public void Frame(SwingRig r, FrontRoomsCasterChair chair, Vector3 was, float dt)
        {
            frames++;
            seconds += dt;
            var box = chair.GetComponent<BoxCollider>();
            var leaf = r.door.leaf;
            if (Physics.ComputePenetration(box, box.transform.position, box.transform.rotation, leaf, leaf.transform.position, leaf.transform.rotation, out _, out var d))
            {
                if (d > leafIn && d > LeafInMost)
                {
                    var rotation = r.door.hinge.parent.rotation * r.door.closed;
                    var off = chair.transform.position - r.door.hinge.position;
                    when = "at " + seconds.ToString("0.00") + " s, " + r.door.motion + " " + r.door.angle.ToString("0") + " deg, held " + r.door.chairHeld.ToString("0.00") + " s, the chair at "
                        + Vector3.Dot(off, rotation * Vector3.forward).ToString("0.00") + ", " + Vector3.Dot(off, rotation * Vector3.right * -r.door.swing).ToString("0.00") + " off the wall's plane " + (Quaternion.Inverse(rotation) * chair.transform.rotation).eulerAngles.y.ToString("0")
                        + " deg, the body at " + Vector3.Dot(r.body.transform.position - r.door.hinge.position, rotation * Vector3.forward).ToString("0.00") + ", "
                        + Vector3.Dot(r.body.transform.position - r.door.hinge.position, rotation * Vector3.right * -r.door.swing).ToString("0.00");
                }
                leafIn = Mathf.Max(leafIn, d);
            }
            if (!ChairClear(r, chair, .012f)) inWall++;
            step = Mathf.Max(step, (chair.transform.position - was).magnitude);
        }
    }

    static readonly Collider[] chairHits = new Collider[16];

    // Nothing but the floor, the player and the door's own leaf within the chair's box, less a margin.
    static bool ChairClear(SwingRig r, FrontRoomsCasterChair chair, float less)
    {
        var box = chair.GetComponent<BoxCollider>();
        var t = chair.transform;
        var half = new Vector3(box.size.x * .5f - less, box.size.y * .5f - .04f, box.size.z * .5f - less);
        var n = Physics.OverlapBoxNonAlloc(t.TransformPoint(box.center) + Vector3.up * .04f, half, chairHits, t.rotation, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = chairHits[i];
            if (c == box || c == r.door.leaf || c is CharacterController || c.bounds.max.y < t.position.y + .05f) continue;
            return false;
        }
        return true;
    }

    static FrontRoomsCasterChair DoorChair(SwingRig r)
    {
        var go = new GameObject("Kit_TaskChair (door test)");
        go.transform.SetParent(r.map.transform, false);
        var b = go.AddComponent<BoxCollider>();
        b.center = new Vector3(-.003f, .467f, -.030f);
        b.size = new Vector3(.617f, .933f, .654f);
        return go.AddComponent<FrontRoomsCasterChair>();
    }

    // The chair at a spot of the door's plan (along the wall from the hinge, out on the side the leaf stands open to), at rest. False: no room.
    static bool StandChair(SwingRig r, FrontRoomsCasterChair chair, float along, float outward, float yaw)
    {
        chair.enabled = false;
        chair.enabled = true;   // a chair that has never stepped: no roll, no speed
        chair.transform.SetPositionAndRotation(FromPlan(r.door, along, outward), Quaternion.Euler(0f, yaw, 0f));
        Physics.SyncTransforms();
        if (!ChairClear(r, chair, -.002f)) return false;
        var box = chair.GetComponent<BoxCollider>();
        var leaf = r.door.leaf;
        if (Physics.ComputePenetration(box, box.transform.position, box.transform.rotation, leaf, leaf.transform.position, leaf.transform.rotation, out _, out _)) return false;
        for (var i = 0; i < 3; i++) chair.Step(Dt);
        return true;
    }

    // A fixed box on the floor at a spot of the door's plan (taller than 1.2 m: a chair's own bump on it is a Wall's, not a leaf's Other).
    static BoxCollider FixedBox(SwingRig r, float along, float outward, Vector3 size)
    {
        var b = new GameObject("a fixed box").AddComponent<BoxCollider>();
        b.transform.SetParent(r.map.transform, true);
        b.size = size;
        b.transform.SetPositionAndRotation(FromPlan(r.door, along, outward) + Vector3.up * (size.y * .5f), Quaternion.LookRotation(r.normal));
        return b;
    }

    static void ChairAway(FrontRoomsCasterChair chair)
    {
        chair.transform.position = chair.transform.position + Vector3.up * 40f;
        Physics.SyncTransforms();
    }

    // Open at rest after an E from the near side (body doors off), the body then out of the way on the side the leaf stands in.
    static bool OpenAtRest(SwingRig r, FrontRoomsCasterChair chair)
    {
        ChairAway(chair);
        ResetSwingRig(r, false);
        if (r.map.Use(r.door.leaf) != FrontRoomsMapWorld.UseResult.Opened) return false;
        for (var k = 0; k < 120 && (r.door.motion != FrontRoomsMapWorld.DoorMotion.None || r.door.angle < ModuleUnits.DoorSwingDegrees); k++) r.map.TickDoorsForTools(Dt);
        PlaceSwingBody(r, r.door.position - r.normal * 1.9f, r.normal);
        return r.door.angle == ModuleUnits.DoorSwingDegrees;
    }

    static void ChairFrame(SwingRig r, FrontRoomsCasterChair chair, ChairTrace trace, float dt)
    {
        var was = chair.transform.position;
        r.map.TickDoorsForTools(dt);
        chair.Step(dt);
        Physics.SyncTransforms();
        trace.Frame(r, chair, was, dt);
    }

    static readonly float[] chairYaws = { 0f, 25f, 61f, 95f, 140f, 200f, 250f, 300f };

    static void DoorChairRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "a chair in a doorway: ";
        var r = MakeSwingRig(roots, profiles, -139f, label);
        if (r == null) return;
        var map = r.map;
        var door = r.door;
        var chair = DoorChair(r);
        var latched = 0;
        var knocks = 0;
        map.DoorLatched += (d, p) => { if (d.edge == door.edge) latched++; };
        Action<FrontRoomsCasterChair, FrontRoomsChairHit, Vector3, float> onBump = (c, hit, at, speed) => { if (hit == FrontRoomsChairHit.Other) knocks++; };
        FrontRoomsCasterChair.Bumped += onBump;
        FrontRoomsCasterChair.PlayerOverride = r.body;
        var give = FrontRoomsMapWorld.ChairsGiveWay;
        var natural = FrontRoomsMapWorld.NaturalDoorSwing;
        FrontRoomsMapWorld.NaturalDoorSwing = true;
        try
        {
            // ---- 1. shut on it
            foreach (var mode in new[] { 0, 1, 2 })   // eased at 60, slammed at 30, eased at 60 the old way
            {
                FrontRoomsMapWorld.ChairsGiveWay = mode != 2;
                var slam = mode == 1;
                var dt = slam ? 1f / 30f : Dt;
                var nominal = slam ? FrontRoomsShotTimings.FastSwing.SwingSeconds : FrontRoomsShotTimings.Open.SwingSeconds;
                int cases = 0, met = 0, cut = 0, wall = 0, unshut = 0, late = 0;
                float worst = 0f, step = 0f, slowest = 0f;
                var at = "";
                foreach (var along in new[] { .1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f, .9f })
                foreach (var outward in new[] { -.3f, -.2f, -.1f, 0f, .1f, .2f, .3f, .4f, .5f, .7f })
                for (var y = mode == 2 ? 1 : 0; y < chairYaws.Length; y += mode == 2 ? 3 : 1)
                {
                    var yaw = chairYaws[y];
                    if ((door.motion != FrontRoomsMapWorld.DoorMotion.None || door.angle != ModuleUnits.DoorSwingDegrees || map.BodyDoors) && !OpenAtRest(r, chair)) { Check(false, label + "setup: the E open never rested"); return; }
                    if (!StandChair(r, chair, along, outward, yaw)) continue;
                    cases++;
                    map.PlayerFast = slam;
                    var from = chair.transform.position;
                    latched = 0;
                    map.Use(door.leaf);
                    var trace = new ChairTrace();
                    for (var k = 0; k < 2f / dt && latched == 0; k++) ChairFrame(r, chair, trace, dt);
                    map.PlayerFast = false;
                    if ((chair.transform.position - from).magnitude > .02f) met++;
                    if (trace.leafIn > LeafInMost) cut++;
                    if (trace.inWall > 0) wall++;
                    if (latched != 1 || door.angle > .01f) unshut++;
                    if (trace.seconds > nominal + .15f) late++;
                    slowest = Mathf.Max(slowest, trace.seconds - nominal);
                    step = Mathf.Max(step, trace.step);
                    if (trace.leafIn > worst) { worst = trace.leafIn; at = "along " + along.ToString("0.0") + " out " + outward.ToString("0.0") + " yaw " + yaw.ToString("0") + ": " + trace.when; }
                }
                var what = label + (slam ? "slammed at 30 fps" : "shut at 60 fps") + (mode == 2 ? ", ChairsGiveWay off" : "") + ": " + cases + " places, " + met + " met by the leaf; cut into "
                    + cut + " (most " + worst.ToString("0.000") + " m" + (worst > LeafInMost ? ", " + at : "") + "), in a wall " + wall + ", not latched " + unshut + ", more than 0.15 s late " + late + " (most "
                    + Mathf.Max(0f, slowest).ToString("0.00") + " s), furthest in one frame " + step.ToString("0.00") + " m";
                if (mode == 2) Check(cut > 0, what + " (the fault this check is for)");
                else Check(cases > 200 && met > 150 && cut == 0 && wall == 0 && unshut == 0 && slowest < .6f, what);
            }
            FrontRoomsMapWorld.ChairsGiveWay = true;

            // ---- 2. opened on it (the body on the near side, the chair in the swing)
            {
                int cases = 0, met = 0, cut = 0, wall = 0, unopen = 0;
                var worst = 0f;
                var at = "";
                foreach (var along in new[] { -.3f, .1f, .5f, .9f })
                foreach (var outward in new[] { .45f, .7f, .95f })
                foreach (var yaw in new[] { 0f, 25f, 61f, 140f, 250f })
                {
                    if (!OpenAtRest(r, chair)) return;
                    // where the leaf will swing: its open side now, read before it is put back in its frame
                    var spot = FromPlan(door, along, outward);
                    ResetSwingRig(r, false);
                    chair.enabled = false;
                    chair.enabled = true;
                    chair.transform.SetPositionAndRotation(spot, Quaternion.Euler(0f, yaw, 0f));
                    Physics.SyncTransforms();
                    if (!ChairClear(r, chair, -.002f)) continue;
                    for (var i = 0; i < 3; i++) chair.Step(Dt);
                    cases++;
                    var from = chair.transform.position;
                    map.Use(door.leaf);
                    var trace = new ChairTrace();
                    for (var k = 0; k < 110; k++) ChairFrame(r, chair, trace, Dt);
                    if ((chair.transform.position - from).magnitude > .02f) met++;
                    if (trace.leafIn > LeafInMost) cut++;
                    if (trace.inWall > 0) wall++;
                    if (door.angle != ModuleUnits.DoorSwingDegrees) unopen++;
                    if (trace.leafIn > worst) { worst = trace.leafIn; at = "along " + along.ToString("0.0") + " out " + outward.ToString("0.00") + " yaw " + yaw.ToString("0"); }
                }
                Check(cases > 20 && met > 10 && cut == 0 && wall == 0 && unopen == 0,
                    label + "opened: " + cases + " places, " + met + " met by the leaf; cut into " + cut + " (most " + worst.ToString("0.000") + " m" + (worst > LeafInMost ? ", " + at : "") + "), in a wall " + wall
                    + ", not at rest at 95 deg " + unopen);
            }

            // ---- 3. by the body
            DoorChairBody(r, chair, label);

            // ---- 4. something fixed behind it
            {
                if (!OpenAtRest(r, chair)) return;
                if (!StandChair(r, chair, .55f, .15f, 10f)) { Check(false, label + "setup: no room for the chair before the fixed box"); return; }
                var crate = FixedBox(r, .5f, -.60f, new Vector3(1.6f, 1.5f, .3f));
                // and one beside the doorway on the side the leaf stands in: no way out past its tip either
                var beside = FixedBox(r, 1.2f, .75f, new Vector3(.3f, 1.5f, 1.2f));
                Physics.SyncTransforms();
                latched = knocks = 0;
                map.Use(door.leaf);
                var trace = new ChairTrace();
                var restAt = -1f;
                for (var k = 0; k < 150; k++)
                {
                    ChairFrame(r, chair, trace, Dt);
                    if (restAt < 0f && door.motion == FrontRoomsMapWorld.DoorMotion.None) restAt = trace.seconds;
                }
                var rest = door.angle;
                Check(restAt > .5f && restAt < 1.6f && latched == 0 && rest > 3f && rest < FrontRoomsMapWorld.DoorPassableDegrees && trace.leafIn <= LeafInMost && trace.inWall == 0 && knocks == 1
                        && map.IsAjar(door) && !door.open && map.PassageBetween(door.a, door.b) == FrontRoomsMapWorld.Passage.Ajar,
                    label + "a fixed box behind it: the leaf waits and rests on the chair at " + rest.ToString("0.0") + " deg after " + restAt.ToString("0.00") + " s, " + trace.leafIn.ToString("0.000")
                    + " m in it at most, no latch (" + latched + "), " + knocks + " knock(s), ajar " + map.IsAjar(door) + ", passage " + map.PassageBetween(door.a, door.b));
                UnityEngine.Object.DestroyImmediate(crate.gameObject);
                UnityEngine.Object.DestroyImmediate(beside.gameObject);
                Physics.SyncTransforms();
                // from the near side the leaf opens away from it again, and shuts
                PlaceSwingBody(r, door.position + r.normal * 1.9f, -r.normal);
                var opened = map.Use(door.leaf);
                for (var k = 0; k < 110; k++) ChairFrame(r, chair, trace, Dt);
                var openAngle = door.angle;
                PlaceSwingBody(r, door.position - r.normal * 1.9f, r.normal);
                latched = 0;
                map.Use(door.leaf);
                for (var k = 0; k < 120 && latched == 0; k++) ChairFrame(r, chair, trace, Dt);
                Check(opened == FrontRoomsMapWorld.UseResult.Opened && openAngle == ModuleUnits.DoorSwingDegrees && latched == 1 && door.angle < .01f && trace.leafIn <= LeafInMost,
                    label + "the box gone, the door opens (" + opened + ", " + openAngle.ToString("0.0") + " deg) and shuts (latched " + latched + "), the leaf at most " + trace.leafIn.ToString("0.000") + " m in the chair");
            }

            // ---- 5. a second chair behind it with a fixed box at its own back: the leaf's press sends that one off once, not every frame
            {
                if (!OpenAtRest(r, chair)) return;
                var second = DoorChair(r);
                second.transform.SetPositionAndRotation(FromPlan(door, .5f, -.72f), Quaternion.LookRotation(r.normal));
                var back = FixedBox(r, .5f, -1.24f, new Vector3(1.6f, 1.5f, .3f));
                var beside = FixedBox(r, 1.2f, .75f, new Vector3(.3f, 1.5f, 1.2f));
                Physics.SyncTransforms();
                for (var i = 0; i < 3; i++) second.Step(Dt);
                if (!StandChair(r, chair, .55f, .15f, 10f)) { Check(false, label + "setup: no room for the chair before the second one"); return; }
                int pushed = 0, bumped = 0;
                Action<FrontRoomsCasterChair, FrontRoomsChairPush, Vector3> onPush = (c, why, at) => { if (c == second) pushed++; };
                Action<FrontRoomsCasterChair, FrontRoomsChairHit, Vector3, float> onHit = (c, hit, at, speed) => { if (c == second) bumped++; };
                FrontRoomsCasterChair.Pushed += onPush;
                FrontRoomsCasterChair.Bumped += onHit;
                var trace = new ChairTrace();
                latched = 0;
                try
                {
                    map.Use(door.leaf);
                    for (var k = 0; k < 120; k++)
                    {
                        ChairFrame(r, chair, trace, Dt);
                        second.Step(Dt);
                        Physics.SyncTransforms();
                    }
                }
                finally { FrontRoomsCasterChair.Pushed -= onPush; FrontRoomsCasterChair.Bumped -= onHit; }
                Check(pushed >= 1 && pushed <= 3 && bumped <= 3 && latched == 0 && map.IsAjar(door) && trace.leafIn <= LeafInMost,
                    label + "a second chair behind it, a fixed box at that one's back: sent off " + pushed + "x, bumped " + bumped + "x in 2 s; the leaf rests at " + door.angle.ToString("0.0") + " deg, " + trace.leafIn.ToString("0.000") + " m in the chair");
                foreach (var go in new[] { second.gameObject, back.gameObject, beside.gameObject }) UnityEngine.Object.DestroyImmediate(go);
                Physics.SyncTransforms();
            }

            // ---- 6. the body's own press goes on once the leaf has come to rest: it is held where it stands for what is left of the hold
            //         (1.5 s from the start of the shut, the press always toward the doorway), then moves as ever
            {
                ChairAway(chair);
                if (!OpenForBody(r, false)) { Check(false, label + "held press setup: the E open never rested"); return; }
                var toHinge = TowardHinge(r);
                var start = door.hinge.position + toHinge * .45f - r.normal * .75f;
                start.y = r.body.transform.position.y;
                if (!SwingClear(start)) { Check(false, label + "held press setup: no room beside the open leaf"); return; }
                PlaceSwingBody(r, start, -toHinge);
                map.ResetBodyDoorInput();
                var front = FixedBox(r, .5f, -.60f, new Vector3(1.6f, 1.5f, .3f));
                var beside = FixedBox(r, 1.2f, .75f, new Vector3(.3f, 1.5f, 1.2f));
                Physics.SyncTransforms();
                if (!StandChair(r, chair, .55f, .10f, 10f)) { Check(false, label + "held press setup: no room for the chair"); return; }
                var trace = new ChairTrace();
                var began = -1f;
                var rested = -1f;
                var moves = -1f;
                var rest = 0f;
                for (var k = 0; k < 240 && moves < 0f; k++)
                {
                    var way = door.position - r.body.transform.position;
                    way.y = 0f;
                    var shut = ChairBodyFrame(r, chair, trace, way.normalized * (3.2f / 60f), FrontRoomsMapWorld.BodyDoorGait.Walk, way.normalized).shut;
                    if (shut && began < 0f) began = trace.seconds;
                    if (rested < 0f)
                    {
                        if (began < 0f || door.motion != FrontRoomsMapWorld.DoorMotion.None) continue;
                        rested = trace.seconds;
                        rest = door.angle;
                        // the way is clear from here on: what holds the leaf now is the hold
                        UnityEngine.Object.DestroyImmediate(front.gameObject);
                        UnityEngine.Object.DestroyImmediate(beside.gameObject);
                        ChairAway(chair);
                    }
                    else if (Mathf.Abs(door.angle - rest) > 1f) moves = trace.seconds;
                }
                Check(began >= 0f && rested > 0f && rest > 3f && rest < 70f && moves - rested >= .25f && moves - began >= 1.3f && moves - began <= 2.2f,
                    label + "the same press goes on after the leaf has come to rest on it: it rests at " + rest.ToString("0.0") + " deg " + (rested - began).ToString("0.00") + " s after the shut began, is held there "
                    + (moves - rested).ToString("0.00") + " s more and moves " + (moves - began).ToString("0.00") + " s after it");
            }
        }
        finally
        {
            FrontRoomsMapWorld.ChairsGiveWay = give;
            FrontRoomsMapWorld.NaturalDoorSwing = natural;
            FrontRoomsCasterChair.Bumped -= onBump;
            FrontRoomsCasterChair.PlayerOverride = null;
            FrontRoomsCasterChair.PlayerVelocityOverride = null;
            map.PlayerFast = false;
        }
    }

    // One frame of a body moving with a chair about: the solver, the body, the doors, the chair (reading the body's true speed), the measure.
    static FrontRoomsMapWorld.BodyDoorResult ChairBodyFrame(SwingRig r, FrontRoomsCasterChair chair, ChairTrace trace, Vector3 move, FrontRoomsMapWorld.BodyDoorGait gait, Vector3 view)
    {
        var feet = r.body.transform.position;
        var was = chair.transform.position;
        var result = SwingFrame(r, move, gait, false, 100f, move.sqrMagnitude > 0f ? 1f : 0f, null, default, view);
        FrontRoomsCasterChair.PlayerVelocityOverride = (r.body.transform.position - feet) / Dt;
        chair.Step(Dt);
        Physics.SyncTransforms();
        trace.Frame(r, chair, was, Dt);
        return result;
    }

    static void DoorChairBody(SwingRig r, FrontRoomsCasterChair chair, string label)
    {
        var map = r.map;
        var door = r.door;
        // a: a walk along the wall into the face the leaf hangs toward pushes it shut; b: the same, squeezed
        foreach (var slow in new[] { false, true })
        {
            int cases = 0, cut = 0, wall = 0, unshut = 0;
            var worst = 0f;
            var why = "";
            foreach (var along in new[] { .3f, .45f, .6f, .75f, .9f })
            foreach (var outward in new[] { -.25f, -.1f, .05f, .2f, .35f })
            foreach (var yaw in new[] { 0f, 61f, 140f, 200f })
            {
                ChairAway(chair);
                if (!OpenForBody(r, false)) { Check(false, label + "push-shut setup: the E open never rested"); return; }
                var toHinge = TowardHinge(r);
                var pocket = door.hinge.position + toHinge * .46f - r.normal * .55f;
                pocket.y = r.body.transform.position.y;
                if (!SwingClear(pocket)) { Check(false, label + "push-shut setup: the hinge pocket is not clear"); return; }
                PlaceSwingBody(r, pocket, -toHinge);
                map.ResetBodyDoorInput();
                if (!StandChair(r, chair, along, outward, yaw)) continue;
                cases++;
                var trace = new ChairTrace();
                // (until the body has pushed the leaf past where the chair stood; the squeeze never latches from here, the body is in the way)
                for (var k = 0; k < (slow ? 70 : 60); k++)
                    ChairBodyFrame(r, chair, trace, k < (slow ? 55 : 22) ? -toHinge * ((slow ? 1.2f : 3.2f) / 60f) : Vector3.zero, slow ? FrontRoomsMapWorld.BodyDoorGait.Slow : FrontRoomsMapWorld.BodyDoorGait.Walk, -toHinge);
                if (trace.leafIn > LeafInMost && cut++ < 3) why += " [along " + along.ToString("0.00") + " out " + outward.ToString("0.00") + " yaw " + yaw.ToString("0") + ": " + trace.leafIn.ToString("0.000") + " m " + trace.when + "]";
                if (trace.inWall > 0) wall++;
                if (slow ? door.angle > 60f : door.angle > .5f) unshut++;
                worst = Mathf.Max(worst, trace.leafIn);
            }
            Check(cases >= 12 && cut == 0 && wall == 0 && unshut == 0, label + (slow ? "squeezed" : "pushed") + " shut by the body: " + cases + " places, cut into " + cut + " (most " + worst.ToString("0.000") + " m), in a wall " + wall
                + ", the leaf left " + (slow ? "over 60 deg " : "unlatched ") + unshut + why);
        }
        // c: the leaf ajar toward the body, a chair between it and the frame; the body walks at the doorway
        {
            int cases = 0, cut = 0, wall = 0, kept = 0;
            float worst = 0f, longest = 0f;
            var why = "";
            foreach (var along in new[] { .35f, .45f, .55f, .65f, .75f, .85f })
            foreach (var outward in new[] { -.25f, -.15f, -.1f, -.05f, .05f, .1f, .15f, .2f, .25f })
            foreach (var yaw in new[] { 0f, 30f, 61f, 110f, 140f, 200f, 250f, 330f })
            {
                ChairAway(chair);
                if (!OpenForBody(r, false)) { Check(false, label + "ajar setup: the E open never rested"); return; }
                var toHinge = TowardHinge(r);
                var pocket = door.hinge.position + toHinge * .46f - r.normal * .55f;
                pocket.y = r.body.transform.position.y;
                PlaceSwingBody(r, pocket, -toHinge);
                map.ResetBodyDoorInput();
                for (var k = 0; k < 90 && door.angle > 55f; k++) SwingFrame(r, -toHinge * (1.2f / 60f), FrontRoomsMapWorld.BodyDoorGait.Slow, false, 100f, 1f, null, default, -toHinge);
                for (var k = 0; k < 5; k++) SwingFrame(r, Vector3.zero, FrontRoomsMapWorld.BodyDoorGait.Slow, false, 100f, 0f, null, default, -toHinge);
                var start = door.position - r.normal * 1.5f;
                start.y = r.body.transform.position.y;
                if (door.angle > 60f || door.angle < 20f || !SwingClear(start)) { Check(false, label + "ajar setup: the leaf rests at " + door.angle.ToString("0.0")); return; }
                PlaceSwingBody(r, start, r.normal);
                map.ResetBodyDoorInput();
                if (!StandChair(r, chair, along, outward, yaw)) continue;
                // (a chair on the body's side of the leaf is no case of this)
                var plan = chair.transform.position - door.hinge.position;
                var leafWay = door.leaf.transform.position - door.hinge.position;
                leafWay.y = plan.y = 0f;
                if (Vector3.Dot(Vector3.Cross(leafWay, plan), Vector3.up) * Vector3.Dot(Vector3.Cross(leafWay, r.normal), Vector3.up) < 0f) continue;
                cases++;
                var trace = new ChairTrace();
                var past = -1f;
                for (var k = 0; k < 150 && past < 0f; k++)
                {
                    // (dead straight, a body the leaf has slid past the jamb walks into the wall beside the door)
                    var to = door.position - r.body.transform.position;
                    var beside = Vector3.Dot(to, toHinge);
                    var short_ = Vector3.Dot(to, r.normal);
                    var way = Mathf.Abs(beside) > .12f && short_ > .25f ? (toHinge * beside + r.normal * (short_ - .2f)).normalized : r.normal;
                    ChairBodyFrame(r, chair, trace, way * (3.2f / 60f), FrontRoomsMapWorld.BodyDoorGait.Walk, way);
                    if (Vector3.Dot(r.body.transform.position - door.position, r.normal) > .6f) past = trace.seconds;
                }
                if (trace.leafIn > LeafInMost && cut++ < 4) why += " [along " + along.ToString("0.00") + " out " + outward.ToString("0.00") + " yaw " + yaw.ToString("0") + ": " + trace.leafIn.ToString("0.000") + " m " + trace.when + "]";
                if (trace.inWall > 0) wall++;
                if (past < 0f && kept++ < 5)
                {
                    var rotation = door.hinge.parent.rotation * door.closed;
                    Vector3 fwd = rotation * Vector3.forward, n = r.normal, b = r.body.transform.position - door.hinge.position, c = chair.transform.position - door.hinge.position;
                    why += " [along " + along.ToString("0.00") + " out " + outward.ToString("0.00") + " yaw " + yaw.ToString("0") + " not through: the leaf " + door.motion + " " + door.angle.ToString("0") + " deg, the body at "
                        + Vector3.Dot(b, fwd).ToString("0.00") + ", " + Vector3.Dot(b, n).ToString("0.00") + " (far side +), the chair at " + Vector3.Dot(c, fwd).ToString("0.00") + ", " + Vector3.Dot(c, n).ToString("0.00") + " "
                        + (Quaternion.Inverse(rotation) * chair.transform.rotation).eulerAngles.y.ToString("0") + " deg, held " + door.chairHeld.ToString("0.00") + "]";
                }
                worst = Mathf.Max(worst, trace.leafIn);
                longest = Mathf.Max(longest, past);
            }
            Check(cases >= 10 && cut == 0 && wall == 0 && kept == 0, label + "a walk into a leaf ajar toward the body, the chair behind it: " + cases + " places, cut into " + cut + " (most " + worst.ToString("0.000") + " m), in a wall " + wall
                + ", the body not through in 2.5 s " + kept + " (the slowest " + longest.ToString("0.00") + " s)" + why);
        }
    }
}
