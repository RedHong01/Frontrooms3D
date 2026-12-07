using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// ---------- Natural door swing (game visual line, 2026-11-12; Red 11-12 18:21:55: the doors opened too precisely, no rebound) ----------
// FrontRoomsMapWorld.NaturalDoorSwing (default on) with the visual line's curves (FrontRoomsDoorSwing, Rendering/Doors): a player's
// open leaves at today's launch speed, coasts, meets its 95 deg stop, knocks back (about 3 deg at a walk, at most 7 at a barge,
// never under 88) and settles (DoorMotion.Settle); a shut keeps its clock and latch moment. Off: today's curves exactly.
// DoubleActing and DoorVerbs run under both curves (Execute, WithDoorCurve); DoorSwingNatural adds:
// NaturalSwingUse (an E at a walk and at a run: no overshoot past the stop, the contact and the rest when FrontRoomsDoorSwing
// says, the knock-back's size, never under 88, PassageBetween never flips, one DoorMoved and one DoorSwingStarted, no latch,
// the swing lock lets go at the contact, an E during the bounce shuts as from rest; the switch off gives the old overshoot),
// NaturalSwingBody (body doors on a real CharacterController: a walk and a sprint through settle and keep the passage open; a
// settling leaf counts as at rest for push-shut, touch-close and the pull: each starts from a bounce as soon as from rest; a
// bounce that comes back onto a pressing body leaves the touch-close one act, one noise).
// Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    // Appended to every Check's text while WithDoorCurve runs a block (" [old curve]" or " [natural]").
    static string checkTag = "";

    /// <summary>Runs rows with FrontRoomsMapWorld.NaturalDoorSwing set to natural, then puts it back (also on an exception).</summary>
    static void WithDoorCurve(bool natural, Action rows)
    {
        var keep = FrontRoomsMapWorld.NaturalDoorSwing;
        var tag = checkTag;
        FrontRoomsMapWorld.NaturalDoorSwing = natural;
        checkTag = natural ? " [natural]" : " [old curve]";
        try { rows(); }
        finally
        {
            FrontRoomsMapWorld.NaturalDoorSwing = keep;
            checkTag = tag;
        }
    }

    // The open a player's E starts from shut to the 95 deg stop, as the map builds it (FrontRoomsMapWorld.NaturalOpenOf): the
    // hand's (or shoulder's) push from rest (animator's pass, 2026-12-05), meeting the stop when the full-speed start did.
    static FrontRoomsDoorSwing.Open NaturalOpen(bool barge)
    {
        var seconds = barge ? FrontRoomsShotTimings.FastSwing.SwingSeconds : FrontRoomsShotTimings.Open.SwingSeconds;
        var keep = barge ? FrontRoomsDoorSwing.BargeKeep : FrontRoomsDoorSwing.EaseKeep;
        var push = barge ? FrontRoomsDoorSwing.BargePush : FrontRoomsDoorSwing.EasePush;
        var impulse = 2f * ModuleUnits.DoorSwingDegrees / seconds;
        return new FrontRoomsDoorSwing.Open
        {
            from = 0f, stop = ModuleUnits.DoorSwingDegrees, push = push,
            launch = FrontRoomsDoorSwing.RestLaunch(0f, ModuleUnits.DoorSwingDegrees, impulse, push, keep),
            keep = keep, stopping = FrontRoomsDoorSwing.MapStop
        };
    }

    // Seconds after the E at which an open from shut first rests at 95 deg: the old curve's beats (Open.Duration; the fast swing
    // plus Open's overshoot tail), or the lever, the natural open's contact and its bounce (FrontRoomsDoorSwing.OpenSeconds).
    static float RestAfterE(bool barge)
    {
        if (FrontRoomsMapWorld.NaturalDoorSwing) return FrontRoomsShotTimings.Open.SwingStart + FrontRoomsDoorSwing.OpenSeconds(NaturalOpen(barge));
        if (!barge) return FrontRoomsShotTimings.Open.Duration;
        var tail = FrontRoomsShotTimings.Open.OvershootEnd - FrontRoomsShotTimings.Open.OvershootStart
            - (FrontRoomsShotTimings.Open.SwingStart + FrontRoomsShotTimings.Open.SwingSeconds - FrontRoomsShotTimings.Open.OvershootStart);
        return FrontRoomsShotTimings.Open.SwingStart + FrontRoomsShotTimings.FastSwing.SwingSeconds + tail;
    }

    // An open's highest angle: the old curve overshoots its rest by Open.OvershootDeg; the natural swing never passes its stop.
    static float PeakWant() => ModuleUnits.DoorSwingDegrees + (FrontRoomsMapWorld.NaturalDoorSwing ? 0f : FrontRoomsShotTimings.Open.OvershootDeg);

    static bool PeakAfterE(float peak) => FrontRoomsMapWorld.NaturalDoorSwing
        ? peak <= ModuleUnits.DoorSwingDegrees + 1e-3f && peak >= ModuleUnits.DoorSwingDegrees - 1e-3f
        : Mathf.Abs(peak - PeakWant()) < .3f;

    static void DoorSwingNatural(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        WithDoorCurve(true, () =>
        {
            NaturalSwingUse(roots);
            NaturalSwingBody(roots, profiles);
        });
    }

    // One open from shut, ticked frame by frame at 60 Hz: what the leaf did.
    sealed class SwingTrace
    {
        public float peak, low = float.MaxValue, lowAfter88 = float.MaxValue, contactAt = -1f, restAt = -1f, maxStep;
        public int settleFrames, lockedBefore, lockedInSettle, passageWrong, passageFlips;
        public bool passageSeen;

        public float Knock => contactAt > 0f ? ModuleUnits.DoorSwingDegrees - low : 0f;

        public void Frame(FrontRoomsMapWorld world, FrontRoomsMapWorld.Door door, float was, float t)
        {
            peak = Mathf.Max(peak, door.angle);
            maxStep = Mathf.Max(maxStep, Mathf.Abs(door.angle - was));
            var settling = door.motion == FrontRoomsMapWorld.DoorMotion.Settle;
            if (settling)
            {
                settleFrames++;
                if (contactAt < 0f) contactAt = t;
                if (world.IsSwingLocked(door)) lockedInSettle++;
            }
            else if (contactAt < 0f && door.motion == FrontRoomsMapWorld.DoorMotion.Swing && world.IsSwingLocked(door)) lockedBefore++;
            if (contactAt > 0f) low = Mathf.Min(low, door.angle);
            if (lowAfter88 < float.MaxValue || door.angle >= 88f) lowAfter88 = Mathf.Min(lowAfter88, door.angle);
            var open = world.PassageBetween(door.a, door.b) == FrontRoomsMapWorld.Passage.Open;
            if ((door.angle >= FrontRoomsMapWorld.DoorPassableDegrees) != open) passageWrong++;
            if (passageSeen && !open) passageFlips++;
            passageSeen |= open;
            if (restAt < 0f && contactAt > 0f && door.motion == FrontRoomsMapWorld.DoorMotion.None && door.angle == ModuleUnits.DoorSwingDegrees) restAt = t;
        }
    }

    // ---------- An E at a walk and at a run (body doors off): the curve, the knock, the passage, the events ----------

    static void NaturalSwingUse(List<GameObject> roots)
    {
        const string label = "natural swing (E): ";
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -135f, "MAP INTERACTION TEST / natural swing");
        world.BuildForCapture();
        if (!FindDoor(world, out var a, out var b, out _, (d, near) => !world.LockedByRule(d))) { Check(false, label + "no unlocked shut door near the spawn"); return; }
        var door = world.DoorBetween(a, b);
        var leaf = door.leaf;
        var player = world.Player;
        var playerBody = TestBody(world, "test player body (natural swing)", ModuleUnits.PlayerRadius);
        int moved = 0, started = 0, latched = 0;
        world.DoorMoved += p => { if (world.LastSwingDoor != null && world.LastSwingDoor.edge == door.edge) moved++; };
        world.DoorSwingStarted += (d, kind) => { if (d.edge == door.edge) started++; };
        world.DoorLatched += (d, p) => { if (d.edge == door.edge) latched++; };
        world.SwingLock = true;
        var knocks = new float[2];
        foreach (var barge in new[] { false, true })
        {
            var gait = barge ? "at a run (BARGE)" : "at a walk (EASE)";
            world.PlayerFast = false;
            ShutAndLatch(world, door, player, playerBody);
            Put(player, playerBody, OnFace(door, .5f, .9f, 1f));
            moved = started = latched = 0;
            world.PlayerFast = barge;
            var use = world.Use(leaf);
            var trace = new SwingTrace();
            for (var k = 1; k <= 120; k++)
            {
                var was = door.angle;
                world.TickDoorsForTools(Dt);
                Physics.SyncTransforms();
                trace.Frame(world, door, was, k * Dt);
            }
            var open = NaturalOpen(barge);
            var contactWant = FrontRoomsShotTimings.Open.SwingStart + FrontRoomsDoorSwing.ContactTime(open, out var contactSpeed);
            var knockWant = FrontRoomsDoorSwing.FirstRebound(contactSpeed, FrontRoomsDoorSwing.MapStop);
            var restWant = RestAfterE(barge);
            knocks[barge ? 1 : 0] = trace.Knock;
            Check(use == FrontRoomsMapWorld.UseResult.Opened && moved == 1 && started == 1 && latched == 0
                    && door.swingKind == (barge ? FrontRoomsMapWorld.DoorSwingKind.Barge : FrontRoomsMapWorld.DoorSwingKind.Ease),
                label + gait + ": one DoorMoved, one DoorSwingStarted, no DoorLatched, as before (" + use + ", moved " + moved + ", started " + started + ", latched " + latched + ")");
            Check(trace.peak <= ModuleUnits.DoorSwingDegrees + 1e-3f && door.angle == ModuleUnits.DoorSwingDegrees && door.motion == FrontRoomsMapWorld.DoorMotion.None,
                label + gait + ": the peak is the 95.0 deg stop, never past it (peak " + trace.peak.ToString("0.000") + ", at rest at " + door.angle.ToString("0.000") + ")");
            Check(trace.settleFrames > 0 && Mathf.Abs(trace.contactAt - contactWant) <= Dt * 1.1f,
                label + gait + ": it meets its stop " + trace.contactAt.ToString("0.000") + " s after the E (FrontRoomsDoorSwing: " + contactWant.ToString("0.000")
                + ", at " + contactSpeed.ToString("0") + " deg/s) and settles (DoorMotion.Settle, " + trace.settleFrames + " frames)");
            Check(trace.low >= 88f && trace.lowAfter88 >= 88f,
                label + gait + ": after the contact it never goes under 88 deg (lowest " + trace.low.ToString("0.00") + ", lowest once past 88: " + trace.lowAfter88.ToString("0.00") + ")");
            var knockBand = barge ? trace.Knock >= 5.5f && trace.Knock <= FrontRoomsDoorSwing.MapStop.maxRebound + .01f : trace.Knock >= 2f && trace.Knock <= 4f;
            Check(knockBand && trace.Knock <= knockWant + .01f && trace.Knock >= knockWant - .15f,
                label + gait + ": it knocks back " + trace.Knock.ToString("0.00") + " deg (FrontRoomsDoorSwing.FirstRebound " + knockWant.ToString("0.00") + "; want "
                + (barge ? "5.5-7" : "2-4") + ")");
            Check(Mathf.Abs(trace.restAt - restWant) <= Dt * 2.1f && trace.restAt - trace.contactAt >= .2f && trace.restAt - trace.contactAt <= .35f,
                label + gait + ": it rests at 95 deg " + trace.restAt.ToString("0.000") + " s after the E (want " + restWant.ToString("0.000") + "), "
                + (trace.restAt - trace.contactAt).ToString("0.000") + " s after the contact (0.2-0.35)");
            Check(trace.passageWrong == 0 && trace.passageFlips == 0 && world.PassageBetween(door.a, door.b) == FrontRoomsMapWorld.Passage.Open && trace.maxStep <= HingeStepLimit,
                label + gait + ": PassageBetween follows the 70 deg line and never flips back once Open (" + trace.passageWrong + " frames wrong, " + trace.passageFlips
                + " flips); largest hinge step " + trace.maxStep.ToString("0.0") + " deg");
            Check(trace.lockedBefore > 0 && trace.lockedInSettle == 0,
                label + gait + ": the swing lock holds the swing (" + trace.lockedBefore + " frames) and lets go at the contact (locked in " + trace.lockedInSettle + " settle frames)");
        }
        Check(knocks[1] > knocks[0], label + "a barge knocks back further than a walk's push (" + knocks[0].ToString("0.00") + " / " + knocks[1].ToString("0.00") + " deg)");

        // An E while the leaf bounces is an E at rest: it shuts at once and latches.
        world.PlayerFast = false;
        ShutAndLatch(world, door, player, playerBody);
        Put(player, playerBody, OnFace(door, .5f, .9f, 1f));
        world.Use(leaf);
        var settling = false;
        for (var k = 1; k <= 120 && !settling; k++)
        {
            world.TickDoorsForTools(Dt);
            Physics.SyncTransforms();
            settling = door.motion == FrontRoomsMapWorld.DoorMotion.Settle;
        }
        latched = 0;
        var shutUse = settling ? world.Use(leaf) : FrontRoomsMapWorld.UseResult.None;
        var latchAt = -1f;
        for (var k = 1; k <= 90; k++)
        {
            world.TickDoorsForTools(Dt);
            Physics.SyncTransforms();
            if (latchAt < 0f && latched > 0) latchAt = k * Dt;
        }
        Check(settling && shutUse == FrontRoomsMapWorld.UseResult.Shut && latched == 1 && door.angle == 0f && latchAt > 0f && latchAt <= FrontRoomsShotTimings.Open.SwingSeconds + Dt * 2f,
            label + "an E while the leaf settles shuts it as from rest (" + shutUse + ") and it latches " + latchAt.ToString("0.000") + " s later (a full shut: "
            + FrontRoomsShotTimings.Open.SwingSeconds + ")");

        // The switch off is today's curve: the 2 deg overshoot, no bounce.
        WithDoorCurve(false, () =>
        {
            ShutAndLatch(world, door, player, playerBody);
            Put(player, playerBody, OnFace(door, .5f, .9f, 1f));
            world.Use(leaf);
            var trace = new SwingTrace();
            for (var k = 1; k <= 120; k++)
            {
                var was = door.angle;
                world.TickDoorsForTools(Dt);
                Physics.SyncTransforms();
                trace.Frame(world, door, was, k * Dt);
            }
            Check(Mathf.Abs(trace.peak - (ModuleUnits.DoorSwingDegrees + FrontRoomsShotTimings.Open.OvershootDeg)) < .3f && trace.settleFrames == 0
                    && door.angle == ModuleUnits.DoorSwingDegrees,
                label + "NaturalDoorSwing off: today's ease-out, overshooting to " + trace.peak.ToString("0.0") + " deg, no settle (" + trace.settleFrames + " frames)");
        });
        world.SwingLock = false;
        world.PlayerFast = false;
        ShutAndLatch(world, door, player, playerBody);
    }

    // ---------- Body doors on a real CharacterController: crossings settle; a settle is at rest for push-shut, touch-close and the pull ----------

    sealed class SwingRig
    {
        public FrontRoomsMapWorld map;
        public FrontRoomsMapWorld.Door door;
        public CharacterController body;
        public Vector3 normal;
        public int noises;
    }

    static bool SwingClear(Vector3 feet) => !Physics.CheckCapsule(feet + Vector3.up * .36f, feet + Vector3.up * 1.39f, .30f, ~0, QueryTriggerInteraction.Ignore);

    static void PlaceSwingBody(SwingRig r, Vector3 feet, Vector3 forward)
    {
        r.body.enabled = false;
        r.body.transform.SetPositionAndRotation(feet, Quaternion.LookRotation(forward));
        r.body.enabled = true;
        Physics.SyncTransforms();
    }

    static FrontRoomsMapWorld.BodyDoorResult SwingFrame(SwingRig r, Vector3 move, FrontRoomsMapWorld.BodyDoorGait gait, bool sprint, float since, float tilt,
        FrontRoomsMapWorld.Door aim, Vector3 point, Vector3 view)
    {
        var result = r.map.SolveBodyDoors(new FrontRoomsMapWorld.BodyDoorInput
        {
            feet = r.body.transform.position, inputMove = move, dt = Dt, gait = gait,
            sprintingNow = sprint, sinceSprint = since, rawTilt = tilt, playerMove = true,
            viewForward = view.sqrMagnitude > .01f ? view : -r.normal, aimDoor = aim, aimPoint = point
        });
        if (result.bodyMoved) Physics.SyncTransforms();
        r.body.Move(move * result.moveScale + Vector3.down * Dt * .5f);
        r.map.TickDoorsForTools(Dt);
        Physics.SyncTransforms();
        return result;
    }

    static void ResetSwingRig(SwingRig r, bool bodyDoors)
    {
        r.map.BodyDoors = bodyDoors;
        r.map.DoorsNeedKeysForTools = false;
        r.map.PlayerFast = false;
        r.map.ResetDoorForTools(r.door);
        r.map.ResetBodyDoorInput();
        r.door.alarm = false;
        PlaceSwingBody(r, r.door.position + r.normal * 1.15f, -r.normal);
        r.noises = 0;
    }

    // An E from the near side (body doors off), ticked until the leaf first settles (settle), or is past its bounce's apex and
    // falling back onto its stop (settle and falling), or rests at 95 deg; then body doors on, so the body meets a leaf that is
    // settling or at rest after the same open.
    static bool OpenForBody(SwingRig r, bool settle, bool falling = false)
    {
        ResetSwingRig(r, false);
        if (r.map.Use(r.door.leaf) != FrontRoomsMapWorld.UseResult.Opened) return false;
        var ready = false;
        for (var k = 1; k <= 120 && !ready; k++)
        {
            var was = r.door.angle;
            var wasSettling = r.door.motion == FrontRoomsMapWorld.DoorMotion.Settle;
            r.map.TickDoorsForTools(Dt);
            Physics.SyncTransforms();
            var settling = r.door.motion == FrontRoomsMapWorld.DoorMotion.Settle;
            ready = settle ? settling && (!falling || wasSettling && r.door.angle > was)
                : r.door.motion == FrontRoomsMapWorld.DoorMotion.None && r.door.angle == ModuleUnits.DoorSwingDegrees;
        }
        r.map.BodyDoors = true;
        r.noises = 0;
        return ready;
    }

    static Vector3 TowardHinge(SwingRig r)
    {
        var toHinge = r.door.hinge.position - r.door.position;
        toHinge.y = 0f;
        return toHinge.normalized;
    }

    // A map with body doors' harness profile (no keys, no dressing, buildRadius 1), a built door with room for a controller on
    // both sides, and a real CharacterController on the map's player; null (and a FAIL row) without such a door.
    static SwingRig MakeSwingRig(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles, float period, string label)
    {
        var profile = UnityEngine.Object.Instantiate(FrontRoomsLevelProfiles.Resolve());
        profiles.Add(profile);
        profile.hideFlags = HideFlags.DontSave;
        profile.doorsNeedKeys = false;
        profile.dressOffices = false;
        profile.pileChance = 0f;
        profile.stationModule = profile.stationWaiting = profile.stationDesk = null;
        profile.runRooms = profile.foil = profile.alarmDoor = false;
        profile.buildRadius = 1;
        var map = World(roots, profile, period, "MAP INTERACTION TEST / natural swing (body doors)");
        map.BuildForCapture();
        Physics.SyncTransforms();
        FrontRoomsMapWorld.Door door = null;
        var normal = Vector3.zero;
        var mid = map.CellOf(map.SpawnWorldPosition);
        for (var y = mid.y - 12; y <= mid.y + 12 && door == null; y++)
        for (var x = mid.x - 12; x <= mid.x + 12 && door == null; x++)
        foreach (var step in new[] { new GridCoord(1, 0), new GridCoord(0, 1) })
        {
            var a = new GridCoord(x, y);
            var b = a + step;
            if (!map.IsBuilt(a) || !map.IsBuilt(b)) continue;
            var d = map.DoorBetween(a, b);
            if (d == null || d.broken || map.IsExitDoor(d)) continue;
            var n = FrontRoomsMapWorld.LockNormal(d, map.CellCenter(a));
            if (!SwingClear(d.position + n * 1.15f) || !SwingClear(d.position - n * 1.9f)) continue;
            door = d;
            normal = n;
            break;
        }
        if (door == null) { Check(false, label + "no built door with room for a controller on both sides"); return null; }
        var cc = map.Player.gameObject.AddComponent<CharacterController>();
        cc.height = ModuleUnits.PlayerHeight;
        cc.radius = ModuleUnits.PlayerRadius;
        cc.center = Vector3.up * ModuleUnits.PlayerHeight * .5f;
        cc.skinWidth = .03f;
        cc.minMoveDistance = 0f;
        cc.stepOffset = .3f;
        var r = new SwingRig { map = map, door = door, body = cc, normal = normal };
        map.DoorMoved += p => { if ((p - r.door.position).sqrMagnitude < .01f) r.noises++; };
        return r;
    }

    static void NaturalSwingBody(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "natural swing (body doors): ";
        var r = MakeSwingRig(roots, profiles, -137f, label);
        if (r == null) return;
        var map = r.map;
        var door = r.door;
        var normal = r.normal;
        try
        {
            // 1. A walk and a sprint through: the leaf settles, never under 88, the passage never flips; the body crosses.
            var beyond = Vector3.zero;
            foreach (var sprint in new[] { false, true })
            {
                var gaitName = sprint ? "a sprint (BARGE)" : "a walk (EASE)";
                ResetSwingRig(r, true);
                var start = r.body.transform.position;
                var speed = sprint ? 5.5f : 3.2f;
                var frames = sprint ? 26 : 45;
                var trace = new SwingTrace();
                for (var k = 1; k <= frames + 60; k++)
                {
                    var was = r.door.angle;
                    if (k <= frames) SwingFrame(r, -r.normal * (speed / 60f), sprint ? FrontRoomsMapWorld.BodyDoorGait.Sprint : FrontRoomsMapWorld.BodyDoorGait.Walk,
                        sprint, sprint ? 0f : 100f, 1f, null, default, default);
                    else SwingFrame(r, Vector3.zero, FrontRoomsMapWorld.BodyDoorGait.Walk, false, 100f, 0f, null, default, default);
                    trace.Frame(map, door, was, k * Dt);
                    if (k == frames && sprint) beyond = r.body.transform.position;
                }
                var crossed = Vector3.Dot(r.body.transform.position - door.position, -normal);
                Check(trace.settleFrames > 0 && trace.peak <= ModuleUnits.DoorSwingDegrees + 1e-3f && trace.low >= 88f && trace.lowAfter88 >= 88f
                        && trace.Knock > 0f && trace.Knock <= FrontRoomsDoorSwing.MapStop.maxRebound + .01f && door.angle == ModuleUnits.DoorSwingDegrees,
                    label + gaitName + " through: the leaf meets its stop and settles (" + trace.settleFrames + " frames), peak " + trace.peak.ToString("0.00")
                    + ", knock " + trace.Knock.ToString("0.00") + " deg, lowest after the contact " + (trace.contactAt > 0f ? trace.low.ToString("0.00") : "-") + ", at rest at "
                    + door.angle.ToString("0.00"));
                Check(trace.passageWrong == 0 && trace.passageFlips == 0 && crossed > .5f && r.noises == 1,
                    label + gaitName + " through: PassageBetween never flips back once Open (" + trace.passageWrong + " wrong, " + trace.passageFlips + " flips), the body crosses ("
                    + crossed.ToString("0.00") + " m beyond), one noise (" + r.noises + ")");
            }

            // 2. Push-shut: from the hinge pocket a walk into the face the leaf hangs toward takes it back to its frame; from a
            //    settling leaf it starts on the first press, as from rest.
            var pushStart = new int[2];
            var pushFromSettle = false;
            var pushDone = new bool[2];
            foreach (var settle in new[] { false, true })
            {
                var i = settle ? 1 : 0;
                pushStart[i] = -1;
                if (!OpenForBody(r, settle)) { Check(false, label + "push-shut setup: the E open " + (settle ? "never settled" : "never rested")); continue; }
                var toHinge = TowardHinge(r);
                var pocket = door.hinge.position + toHinge * .46f - normal * .55f;
                pocket.y = r.body.transform.position.y;
                if (!SwingClear(pocket)) { Check(false, label + "push-shut setup: the hinge pocket is not clear"); continue; }
                var along = -toHinge;
                PlaceSwingBody(r, pocket, along);
                map.ResetBodyDoorInput();
                r.noises = 0;
                for (var k = 0; k < 30; k++)
                {
                    var before = door.motion;
                    var heard = r.noises;
                    SwingFrame(r, along * (3.2f / 60f), FrontRoomsMapWorld.BodyDoorGait.Walk, false, 100f, 1f, null, default, along);
                    if (pushStart[i] < 0 && heard == 0 && r.noises > 0)
                    {
                        pushStart[i] = k;
                        if (settle) pushFromSettle = before == FrontRoomsMapWorld.DoorMotion.Settle;
                    }
                }
                pushDone[i] = door.angle < .5f && r.noises == 1 && door.swingKind == FrontRoomsMapWorld.DoorSwingKind.Ease;
            }
            Check(pushDone[0] && pushDone[1] && pushFromSettle && pushStart[1] >= 0 && pushStart[1] <= pushStart[0] + 2,
                label + "push-shut: a walk into a settling leaf pushes it shut from the bounce (began while settling: " + pushFromSettle + "), on frame " + pushStart[1]
                + " of the press (from rest: " + pushStart[0] + "); latched with one EASE noise both times (" + pushDone[0] + ", " + pushDone[1] + ")");

            // 3. Touch-close: from the doorway, facing the pushed face, the press closes the door after the lean (one EASE noise,
            //    the step aside, latched once clear). Case 0 from rest; case 1 on a settling leaf past its bounce's apex (falling
            //    back onto its stop): the lean starts on the first press, so it closes as soon as from rest; case 2 on the first
            //    frame of the settle, so the bounce comes back onto the pressing body: it rests on the body and eases back to its
            //    stop quietly, and the press must still be one act (one noise), as from rest.
            var closeAt = new int[3];
            var closeNoises = new int[3];
            var closeOk = new bool[3];
            var pressOnSettle = new bool[3];
            for (var i = 0; i < 3; i++)
            {
                closeAt[i] = -1;
                if (!OpenForBody(r, i > 0, i == 1)) { Check(false, label + "touch-close setup " + i + ": the E open " + (i > 0 ? "never settled" : "never rested")); continue; }
                var toHinge = TowardHinge(r);
                var spot = door.position - toHinge * .05f - normal * .5f;
                spot.y = r.body.transform.position.y;
                if (!SwingClear(spot)) { Check(false, label + "touch-close setup: the doorway spot is not clear"); continue; }
                PlaceSwingBody(r, spot, toHinge);
                map.ResetBodyDoorInput();
                var pulled = false;
                Action<FrontRoomsMapWorld.Door, Vector3> onPulled = (d, p) => { if (d == door) pulled = true; };
                map.DoorPulled += onPulled;
                try
                {
                    r.noises = 0;
                    var stepMove = toHinge * (3.2f / 60f);
                    var shut = false;
                    pressOnSettle[i] = door.motion == FrontRoomsMapWorld.DoorMotion.Settle;
                    for (var k = 0; k < 40 && !shut; k++)
                    {
                        shut = SwingFrame(r, stepMove, FrontRoomsMapWorld.BodyDoorGait.Walk, false, 100f, 1f, null, default, toHinge).shut;
                        if (shut) closeAt[i] = k;
                    }
                    for (var k = 0; k < 70; k++)
                        SwingFrame(r, k < 30 ? -stepMove : Vector3.zero, FrontRoomsMapWorld.BodyDoorGait.Walk, false, 100f, k < 30 ? 1f : 0f, null, default, default);
                    closeNoises[i] = r.noises;
                    closeOk[i] = shut && r.noises == 1 && door.swingKind == FrontRoomsMapWorld.DoorSwingKind.Ease && pulled && door.angle < .5f;
                }
                finally { map.DoorPulled -= onPulled; }
            }
            Check(closeOk[0] && closeOk[1] && pressOnSettle[1] && closeAt[1] >= 0 && closeAt[1] <= closeAt[0] + 2,
                label + "touch-close: a press on a leaf settling back onto its stop (settling at the first press: " + pressOnSettle[1] + ") closes it on frame " + closeAt[1]
                + " (from rest: " + closeAt[0] + "), one EASE noise, the step aside, latched (" + closeOk[0] + ", " + closeOk[1] + ")");
            Check(closeOk[2] && pressOnSettle[2] && closeAt[2] >= 0 && closeAt[2] <= closeAt[0] + 2,
                label + "touch-close: a bounce that comes back onto the pressing body (the press from the settle's first frame: " + pressOnSettle[2]
                + ") leaves it one act: closed on frame " + closeAt[2] + " (from rest: " + closeAt[0] + ") with " + closeNoises[2] + " noise(s) (want 1), latched (" + closeOk[2] + ")");

            // 4. The pull: from where a sprint through left the body, a look at the latch half and a step back pull the door shut;
            //    the look counts from the first frame of a bounce, as from rest.
            var pullAt = new int[2];
            var pullOk = new bool[2];
            var lookOnSettle = false;
            foreach (var settle in new[] { false, true })
            {
                var i = settle ? 1 : 0;
                pullAt[i] = -1;
                if (!OpenForBody(r, settle)) { Check(false, label + "pull setup: the E open " + (settle ? "never settled" : "never rested")); continue; }
                PlaceSwingBody(r, beyond, -normal);
                map.ResetBodyDoorInput();
                var shut = false;
                for (var k = 0; k < 70 && !shut; k++)
                {
                    var handle = door.hinge.TransformPoint(new Vector3(0f, ModuleUnits.DoorHandleHeight, .92f));
                    var view = handle - (r.body.transform.position + Vector3.up * ModuleUnits.PlayerEye);
                    view.y = 0f;
                    view.Normalize();
                    var move = k < 21 ? Vector3.zero : -view * (3.2f / 60f);
                    if (k == 0 && settle) lookOnSettle = door.motion == FrontRoomsMapWorld.DoorMotion.Settle;
                    shut = SwingFrame(r, move, FrontRoomsMapWorld.BodyDoorGait.Walk, false, 100f, 1f, door, handle, view).shut;
                    if (shut) pullAt[i] = k;
                }
                for (var k = 0; k < 60; k++) SwingFrame(r, Vector3.zero, FrontRoomsMapWorld.BodyDoorGait.Walk, false, 100f, 0f, null, default, default);
                pullOk[i] = shut && door.angle < .5f;
            }
            Check(pullOk[0] && pullOk[1] && lookOnSettle && pullAt[1] >= 0 && pullAt[1] <= pullAt[0] + 2,
                label + "the pull: a look at the latch half that starts on a settling leaf (" + lookOnSettle + ") pulls it shut on frame " + pullAt[1] + " (from rest: "
                + pullAt[0] + "), latched (" + pullOk[0] + ", " + pullOk[1] + ")");
        }
        finally
        {
            map.BodyDoors = false;
            map.ResetDoorForTools(door);
        }
    }
}
