using System;
using System.Collections.Generic;
using UnityEngine;
using FrontRooms.Map;

// All logic is compiled in both build configurations. The game enables BodyDoors only with Relay v2.
public sealed partial class FrontRoomsMapWorld
{
    public enum BodyDoorGait { Slow, Walk, Sprint }
    public enum BodyDoorBump { None, Lean, LockedSilent, Locked, HaveKey, Broken, Sealed, Alarmed, Held }

    public struct BodyDoorInput
    {
        public Vector3 feet, inputMove, viewForward, aimPoint;
        public float dt, sinceSprint, rawTilt;
        public bool sprintingNow, playerMove;
        public BodyDoorGait gait;
        public Door peekDoor, aimDoor;
    }

    public struct BodyDoorResult
    {
        public float moveScale;
        public Door door;
        public BodyDoorBump bumpKind;
        public DoorSwingKind verb;
        public bool blocked, opened, shut, bodyMoved;
    }

    public event Action<Door> DoorLatchBurst;
    public event Action<Door> DoorBodyBlocked;
    public event Action<Door> DoorSlammedInto;
    public event Action<Door> DoorHeldAgainstRelay;
    public event Action<Door> DoorThrowStoppedByPlayer;

    public const float BodyDoorReach = .355f;
    public const float BodyDoorPullSeconds = .30f;
    public const float BodyDoorPullBackSeconds = .12f;
    public const float BodyDoorBargeGrace = .15f;
    public const float BodyDoorSlamWindow = 2f;
    public const float BodyDoorUnlockDegrees = 10f;
    /// <summary>A barge meets a plain door this long before the shoulder would (or this frame's move, if longer), so the leaf leaves first.</summary>
    public const float BodyDoorBargeLead = .035f;

    // One motion per body swing (barge 2026-11-01, Red: "门被撞开的这套逻辑实际体验特别卡卡的"): the verb's ease-out, at a speed
    // planned from the body's straight path so the leaf stays ahead of it on every frame; the plan only ever raises the speed.
    // The plan keeps the leaf this far past the reach, looks this far along the path in these steps, and may ask at most a full
    // swing in BodySwingMinSeconds (a hit beside the hinge). A body this close to a leaf has its swing re-checked every frame.
    const float BodyPlanSlack = .015f, BodyPlanMetres = 1.6f, BodyPlanStep = .01f, BodySwingMinSeconds = .12f, BodyPlanNear = 2f;
    // The most a plan asks of a leaf: square to the wall (past it a body is beside the hinge, where nothing clears it).
    const float BodyNeedCapDegrees = 90f;
    // A squeeze keeps its contact this far past the reach, and while the leaf turns away a press within 80 deg of its face.
    const float BodyFollowSlack = .05f, BodyFollowCone = .17f;
    // Push-shut (Red 2026-11-04: "再去碰门就没有那种能够把门给挤关闭上"): the face a leaf hangs toward, pressed, takes the leaf back
    // to its frame. A squeeze back clicks shut within this of the frame (every rest is at least 3 deg open, 20_design 1.7).
    const float BodyShutLatchDegrees = 3f;
    // An open leaf at rest answers a press within 70 deg of the point it is touched (its face, or its free edge), not only
    // 60 deg of its face (11-12, measured: a player walking at an open door meets it edge-on or aslant, and every such bump
    // slid off). Sliding along it (under 20 deg) still does nothing.
    const float BodyOpenCone = .34f;

    // For either parity of a cell, its north/south and east/west leaves choose different corners.
    public static bool BodyDoorReverseHinge(GridCoord a, GridCoord b)
    {
        if (b.x < a.x || b.y < a.y) { var swap = a; a = b; b = swap; }
        var odd = ((a.x + a.y) & 1) != 0;
        return b.x == a.x ? !odd : odd;
    }

    bool bodyDoors;
    public bool BodyDoors
    {
        get => bodyDoors;
        set
        {
            if (bodyDoors == value) return;
            ResetBodyDoorInput();
            bodyDoors = value;
            // V7b look (visual line): the alarm bar reads its press through this hook; render-only, set once, no capture.
            FrontRoomsInteractableKit.AlarmBarPressFromMap = (map, door) => map != null ? map.AlarmBarPress(door) : 0f;
        }
    }

    sealed class BodyContact
    {
        public float nearAt, pressedAt, lean;
        // shut: this episode's act pushes its leaf back to the frame (push-shut), not open; close: it closes an open leaf from
        // the face the body pushed (touch-close, decision 14B).
        public bool verb, handle, bump, shut, close;
        public BodyDoorBump lastBump;
    }
    readonly Dictionary<long, BodyContact> bodyContacts = new Dictionary<long, BodyContact>();
    readonly HashSet<long> bodyRelayTouched = new HashSet<long>();
    readonly Dictionary<long, float> bodyRestAngles = new Dictionary<long, float>();
    readonly Dictionary<long, float> bodyHeldSeconds = new Dictionary<long, float>();
    readonly HashSet<long> bodyHeldReported = new HashSet<long>();
    readonly HashSet<long> bodyThrowReported = new HashSet<long>();
    readonly HashSet<long> bodySlamReported = new HashSet<long>();
    readonly List<long> bodyScratch = new List<long>();
    float bodyClock, bodyPullLook, bodyPullBack, bodyPassedAt = float.NegativeInfinity;
    long bodyPullEdge, bodyPassedEdge;
    bool bodyPreviousValid, bodyPreviousSprint, bodyPassedSprint;
    Vector3 bodyPreviousFeet;
    Door bodyPromptDoor;
    bool bodyPromptSlam;
    // TickDoors' count (a body swing stepped by the solver since the last one is left alone there), the solver's own step
    // in progress, and a leaf near the body moved this frame (one SyncTransforms before the body's move).
    int doorTicks;
    bool bodyStepping, bodySyncPending;
    readonly List<Door> bodyStepScratch = new List<Door>();
    // The door the body last shut itself (a push-shut, a touch-close) and the last time it pressed it: under one unbroken
    // press it stays shut (no lean, no reopen), across the game's step aside too (ResetBodyDoorInput keeps it).
    long bodyHoldEdge;
    float bodyHoldPressAt = float.NegativeInfinity, bodyHoldStartedAt;
    // The longest that hold lasts after the shut began (a walk that wanders back to the door later opens it as ever).
    const float BodyHoldSeconds = 1.5f;

    /// <summary>Discard input holds after a pause, teleport or move lock. Rest angles are not lost.</summary>
    public void ResetBodyDoorInput()
    {
        bodyContacts.Clear();
        bodyPreviousValid = false;
        bodyPullLook = bodyPullBack = 0f;
        bodyPullEdge = 0;
        bodyPassedAt = float.NegativeInfinity;
        bodyPromptDoor = null;
        foreach (var d in doorByEdge.Values)
        {
            d.bodyFloorActive = false;
            // TickDoors moves its swing again from the next tick on.
            d.bodyStepTick = int.MinValue;
            if (d.motion == DoorMotion.Follow) RestBodyDoor(d);
        }
        // The registered locked doors' approaches end with the map doors' episodes (their rattle clocks stay).
        foreach (var t in lockedDoorTries.Values)
        {
            t.bumped = false;
            t.nearAt = float.NegativeInfinity;
        }
    }

    void ForgetBodyDoors()
    {
        ResetBodyDoorInput();
        bodyHoldEdge = 0;
        bodyHoldPressAt = float.NegativeInfinity;
        bodyRestAngles.Clear();
        bodyRelayTouched.Clear();
        bodyHeldSeconds.Clear();
        bodyHeldReported.Clear();
        bodyThrowReported.Clear();
        bodySlamReported.Clear();
        bodyClock = 0f;
    }

    /// <summary>Already primed by a settled look at the latch half. Never names an opening/closing button.</summary>
    public string BodyDoorPullPrompt(Door door)
    {
        if (!BodyDoors || door == null || bodyPromptDoor == null || door.edge != bodyPromptDoor.edge) return null;
        return bodyPromptSlam ? "STEP BACK  ·  SLAM DOOR" : "STEP BACK  ·  SHUT DOOR";
    }

    public bool RelayDoorHeldByPlayer(Door door) => door != null && bodyHeldReported.Contains(door.edge);

    /// <summary>The 10A hold on an armed alarm door's bar (the alarm branch of SolveBodyDoors uses the same 0.4 s), and the
    /// press a refused push (slow, sprint, oblique: the hard stop and its strain cue) shows on the bar.</summary>
    public const float AlarmBarHoldSeconds = .4f, AlarmBarStrain = .35f;

    /// <summary>
    /// V7b look (visual line; render-only, reads the episode, changes nothing): the press on an armed alarm door's bar this
    /// frame, signed by the face pushed (+ from the door root's +X side, - from -X, FaceOf's geometry): the facing push's hold
    /// so far over AlarmBarHoldSeconds (0..1), AlarmBarStrain for a push the door refuses, 0 with no body contact in the last
    /// 0.10 s, with body doors off, or on a door that is not an armed alarm door. FrontRoomsAlarmDoorLook moves the bar by it.
    /// </summary>
    public float AlarmBarPress(Door door)
    {
        if (!BodyDoors || door == null || !bodyPreviousValid || !IsAlarmArmed(door)) return 0f;
        if (!bodyContacts.TryGetValue(door.edge, out var c) || bodyClock - c.pressedAt > .10f) return 0f;
        var press = c.lean > 0f ? Mathf.Clamp01(c.lean / AlarmBarHoldSeconds)
            : c.bump && c.lastBump == BodyDoorBump.Alarmed ? AlarmBarStrain : 0f;
        return Vector3.Dot(bodyPreviousFeet - door.position, DoorRotation(door) * Vector3.right) >= 0f ? press : -press;
    }

    /// <summary>
    /// One input-only horizontal move, before CharacterController.Move. inputMove is a world displacement,
    /// not velocity. dt is supplied by the caller (seconds), so all gates behave at 20, 30, 60 and 120 Hz.
    /// Tools may enable BodyDoors directly; the production game also requires Relay v2.
    /// </summary>
    public BodyDoorResult SolveBodyDoors(BodyDoorInput input)
    {
        var result = new BodyDoorResult { moveScale = 1f };
        if (!BodyDoors || DoorsPaused || !input.playerMove || input.dt <= 0f)
        {
            ResetBodyDoorInput();
            return result;
        }
        var dt = Mathf.Min(input.dt, .25f);
        leafDt = dt;
        bodyClock += dt;
        input.inputMove.y = 0f;
        input.viewForward.y = 0f;
        input.viewForward = input.viewForward.sqrMagnitude > 1e-6f ? input.viewForward.normalized : Vector3.forward;
        TrackBodyPasses(input);
        bodyPromptDoor = null;
        if (!TryBodyPull(input, ref result)) result = SolveBodyContact(input, dt, result);
        HoldOutOfClosingSweep(input, ref result);
        // Every body swing moves here, once a frame and before the body does, so the controller meets the leaf where it is drawn.
        StepBodySwings(input, dt, ref result);
        if (bodySyncPending)
        {
            // Only body-driven transforms need a sync; the rest of the world never pays this per frame.
            bodySyncPending = false;
            Physics.SyncTransforms();
            result.bodyMoved = true;
        }
        return result;
    }

    BodyDoorResult SolveBodyContact(BodyDoorInput input, float dt, BodyDoorResult result)
    {
        var moving = input.inputMove.sqrMagnitude > 1e-8f;
        var speed = input.inputMove.magnitude / dt;
        var deliberate = moving && speed >= 1f && input.rawTilt >= .2f;
        var direction = moving ? input.inputMove.normalized : Vector3.zero;
        var slow = input.gait == BodyDoorGait.Slow;
        // The door the body last shut itself stays shut while the body keeps walking at it (within 1.5 m and 60 deg), and lets
        // go 0.10 s after the body stops or turns away, or BodyHoldSeconds after the shut began (11-12: a held stick reopened it
        // 0.12 s after it latched).
        var holdDoor = bodyHoldEdge != 0 && doorByEdge.TryGetValue(bodyHoldEdge, out var held) ? held : null;
        if (holdDoor != null)
        {
            var toHeld = holdDoor.position - input.feet;
            toHeld.y = 0f;
            if (bodyClock - bodyHoldStartedAt > BodyHoldSeconds) bodyHoldPressAt = float.NegativeInfinity;
            else if (deliberate && toHeld.sqrMagnitude < 2.25f && Vector3.Dot(direction, toHeld.normalized) > .5f) bodyHoldPressAt = bodyClock;
            if (bodyClock - bodyHoldPressAt > .10f) { bodyHoldEdge = 0; holdDoor = null; }
        }
        var sprint = input.sprintingNow || input.gait == BodyDoorGait.Sprint;
        var barge = sprint || input.sinceSprint >= 0f && input.sinceSprint <= BodyDoorBargeGrace
            && speed >= 3.2f - .01f && Vector3.Dot(direction, input.viewForward) >= Mathf.Cos(70f * Mathf.Deg2Rad);
        // Where a barge meets a plain door: BodyDoorBargeLead ahead, so the latch bursts before the shoulder arrives.
        var ahead = input.feet + direction * (speed * Mathf.Max(dt, BodyDoorBargeLead));
        Door contact = null;
        bool contactShut = false, contactClose = false;
        float best = float.PositiveInfinity;
        foreach (var door in doorByEdge.Values)
        {
            if (door.hinge == null) continue;
            door.bodyFloorActive = false;
            var distance = BodyLeafDistance(door, input.feet, out _);
            if (bodyContacts.TryGetValue(door.edge, out var old))
            {
                if (distance <= .5f) old.nearAt = bodyClock;
                if (bodyClock - old.pressedAt > .10f) { old.lean = 0f; old.handle = false; }
            }
            // The Relay's push of a leaf the body was driving keeps clear of the body as before (the player's own swings: StepBodySwings).
            if (door.bodyDriven && door.swingKind == DoorSwingKind.Relay && (door.motion == DoorMotion.Swing || door.motion == DoorMotion.Through))
                FloorBodyDoor(door, input.feet + input.inputMove, DoorMaxStepDegrees);
            if (!deliberate) continue;
            // The face a leaf out of the frame hangs toward (the body ahead of it): a press there pushes the leaf back to its
            // frame (push-shut). A plain leaf open at rest (70 deg or more) is no longer a wall from either face: from the face
            // the body pushed a press facing it closes the door (touch-close, decision 14B).
            var front = !IsLatched(door) && AheadOfLeaf(door, input.feet);
            var shuttable = front && CanPushShut(door);
            // A leaf settling on its stop (natural swing) is at rest for the body.
            var openRest = door.angle >= DoorPassableDegrees && RestingOnStop(door);
            if (openRest && !CanPushShut(door)) continue;
            var follow = door.motion == DoorMotion.Follow;
            var next = input.feet + input.inputMove;
            var nextDistance = BodyLeafDistance(door, next, out var along);
            if (barge && nextDistance > BodyDoorReach && BargeReady(door))
            {
                var aheadDistance = BodyLeafDistance(door, ahead, out var aheadAlong);
                if (aheadDistance <= BodyDoorReach) { next = ahead; nextDistance = aheadDistance; along = aheadAlong; }
            }
            // A squeeze holds its leaf a little past the reach and the cone (the leaf turns away under the press). An open leaf at
            // rest is also met at its free edge, and by a press toward the touched point (BodyOpenCone).
            if (nextDistance > BodyDoorReach + (follow ? BodyFollowSlack : 0f) || along < .15f
                || along > LeafLength + (openRest ? BodyDoorReach : 0f)) continue;
            var toward = openRest ? BodyLeafToward(door, input.feet) : -BodyLeafNormal(door, input.feet);
            if (Vector3.Dot(direction, toward) < (follow ? BodyFollowCone : openRest ? BodyOpenCone : .5f)) continue;
            // A body going through the doorway that only brushes an open leaf's free edge from the doorway side passes by it.
            if (openRest && !front && along > LeafLength && BodyIntendsCrossing(door, input.feet, next)) continue;
            // From the front, a walk or a run into the doorway carries a leaf ajar toward the body through the frame (A12 Through,
            // one motion; 11-12: the 11-04 shut-then-reopen stuttered); a slow press, a press beside the doorway, and any press
            // on an open leaf at rest push it shut. A leaf already going back under the body keeps that act. A leaf no body may
            // push shut moves from the front only for a crossing, as before.
            var shut = false;
            if (front)
            {
                var crossing = BodyIntendsCrossing(door, input.feet, next);
                shut = shuttable && (door.bodyShut || openRest || slow || !crossing);
                if (!shut && !crossing) continue;
            }
            if (nextDistance < best) { contact = door; best = nextDistance; contactShut = shut; contactClose = !front && openRest; }
        }
        bodyScratch.Clear();
        foreach (var pair in bodyContacts)
            if (bodyClock - pair.Value.nearAt > .5f) bodyScratch.Add(pair.Key);
        foreach (var edge in bodyScratch) bodyContacts.Remove(edge);
        foreach (var other in doorByEdge.Values)
            if (other != contact && other.motion == DoorMotion.Follow) RestBodyDoor(other);
        // A registered locked door (RegisterLockedDoor, Red 2026-11-12): its approach is kept on every frame; with no map door
        // pressed, the first deliberate press into it in an approach is the try (rattle, the LOCKED bump; slow: the silent bump).
        if (lockedDoors.Count > 0)
        {
            var lockedBump = SolveLockedDoorBody(input, deliberate && contact == null, direction, slow);
            if (lockedBump != BodyDoorBump.None) result.bumpKind = lockedBump;
        }
        if (contact == null) return result;
        var d = contact;
        result.door = d;
        if (!bodyContacts.TryGetValue(d.edge, out var episode))
        {
            episode = new BodyContact { nearAt = bodyClock, pressedAt = bodyClock };
            bodyContacts.Add(d.edge, episode);
        }
        episode.nearAt = episode.pressedAt = bodyClock;
        // A door the body itself just shut stays shut while the body keeps walking at it: no lean, no reopen (holdDoor); one that a caster
        // chair stopped on its way stays where it rests (RestOnChair), or the same press would open it again at once.
        if (d == holdDoor && (IsLatched(d) || !contactShut && d.motion == DoorMotion.None && d.angle == d.chairRest)) return result;
        // A press on the other face of a leaf at rest, or for another act (an open, a push-shut, a touch-close), is a new act in
        // the episode (the body went round the leaf's tip, or the leaf finished the last one).
        if (episode.verb && (episode.shut != contactShut || episode.close != contactClose) && d.motion == DoorMotion.None)
        {
            episode.verb = episode.handle = false;
            episode.lean = 0f;
        }
        if (contactShut) return PushBodyShut(d, episode, input, slow, barge, result);
        if (contactClose) return CloseBodyDoor(d, episode, input, dt, slow, result);
        if (IsSealedExit(d)) return BodyBlocked(d, episode, BodyDoorBump.Sealed, ref result);
        if (IsBeingBroken(d) || IsHeldForKey(d) || d.motion == DoorMotion.Throw || d.motion == DoorMotion.Bounce
            || d.swingKind == DoorSwingKind.Relay && d.motion != DoorMotion.None)
            return BodyBlocked(d, episode, BodyDoorBump.Held, ref result);
        if (d.broken)
        {
            if (!slow && !episode.bump && bodyClock - d.brokenTriedAt >= FrontRoomsShotTimings.BrokenDoor.Duration)
            {
                d.brokenTriedAt = bodyClock;
                DoorBrokenTried?.Invoke(d, input.feet);
            }
            return BodyBlocked(d, episode, slow ? BodyDoorBump.None : BodyDoorBump.Broken, ref result);
        }
        if (NeedsKey(d))
        {
            if (KeyFor(d, input.feet).HasValue) return BodyBlocked(d, episode, BodyDoorBump.HaveKey, ref result);
            if (!slow && !episode.bump && doorClock - d.rattledAt >= FrontRoomsShotTimings.Rattle.Duration)
            {
                d.rattledAt = doorClock;
                SwingAwayFrom(d, input.feet);
                RaiseLockedTry(d.position, d, LockPoint(d, input.feet), true);
                Rattle(d);
            }
            return BodyBlocked(d, episode, slow ? BodyDoorBump.LockedSilent : BodyDoorBump.Locked, ref result);
        }
        var face = BodyLeafNormal(d, input.feet);
        var facing = Vector3.Dot(input.viewForward, -face);
        if (IsAlarmArmed(d))
        {
            if (slow || sprint || facing < .5f || Vector3.Dot(direction, -face) < Mathf.Cos(30f * Mathf.Deg2Rad))
            {
                episode.lean = 0f;
                return BodyBlocked(d, episode, BodyDoorBump.Alarmed, ref result);
            }
            episode.lean += dt;
            if (episode.lean < .4f) return BodyBlocked(d, episode, BodyDoorBump.Alarmed, ref result, false);
            barge = false;
        }
        else if (IsLatched(d) && !barge)
        {
            // The walk's lean is 0.12 s whatever the aim: every map leaf has a vision lite, so PEEK's 0.30 s held every walk
            // into every door dead for 0.30 s (measured 2026-11-01). PEEK is still there before the press and while the lean holds.
            var lean = facing < .5f ? .40f : slow ? .30f : .12f;
            episode.lean += dt;
            if (!episode.handle && episode.lean >= lean - .10f)
            {
                SwingAwayFrom(d, input.feet);
                DoorHandleTurned?.Invoke(d, LockPoint(d, input.feet));
                episode.handle = true;
            }
            if (episode.lean + 1e-5f < lean)
                return BodyBlocked(d, episode, BodyDoorBump.Lean, ref result, false);
        }
        if (d.motion == DoorMotion.Shut || d.motion == DoorMotion.Lever)
            return BodyBlocked(d, episode, BodyDoorBump.Held, ref result);
        if (!episode.verb)
        {
            episode.verb = true;
            episode.shut = episode.close = false;
            var verb = barge ? DoorSwingKind.Barge : DoorSwingKind.Ease;
            // The squeeze's floor only opens a leaf away from a body behind it: a squeeze from the front (crossing a leaf no body
            // may push shut) goes through the frame as a push does.
            if (slow && (IsLatched(d) || !AheadOfLeaf(d, input.feet))) BeginBodyFollow(d, input.feet, episode.handle, verb);
            else
            {
                OpenDoor(d, input.feet, DoorOpenSource.Body, true, verb);
                if (!episode.handle && !barge) DoorHandleTurned?.Invoke(d, LockPoint(d, input.feet));
                if (barge) DoorLatchBurst?.Invoke(d);
            }
            d.bodyDriven = true;
            result.opened = true;
            result.verb = verb;
        }
        else if (!slow && (d.motion == DoorMotion.Follow || d.motion == DoorMotion.None && d.bodyDriven && !IsLatched(d)
            && !AheadOfLeaf(d, input.feet)))
        {
            // A single contact stays a single noise even when the player changes gait, or presses on, while pushing it.
            d.open = true;
            openDoors.Add(d.edge);
            ajarDoors.Remove(d.edge);
            StartSwing(d, ModuleUnits.DoorSwingDegrees, true);
            if (!movingDoors.Contains(d)) movingDoors.Add(d);
        }
        // A squeeze pressed again in the same contact goes on from where its leaf stopped (1.3), not as a push.
        else if (slow && d.motion == DoorMotion.None && d.bodyDriven && !IsLatched(d) && !AheadOfLeaf(d, input.feet)) d.motion = DoorMotion.Follow;
        if (d.motion == DoorMotion.Follow)
        {
            result.moveScale = .8f;
            FloorBodyDoor(d, input.feet + input.inputMove * .8f, DoorMaxStepDegrees);
            RememberBodyRest(d);
        }
        // A swing is planned, stepped and floored with the others (StepBodySwings). Here the Relay standing in the arc the
        // body needs holds the body (a door that will not move under your shoulder), as the floor's own test meant to.
        var relay = RelayBody?.Invoke();
        var need = d.bodyFloorActive ? d.bodyAngleFloor : d.motion == DoorMotion.Swing ? BodyClearAngle(d, input.feet + input.inputMove) : -1f;
        if (relay.HasValue && need > d.angle + .01f && LimitByBody(d, d.angle, need, relay.Value, RelayClearance) + .01f < need)
            return BodyBlocked(d, episode, BodyDoorBump.Held, ref result);
        return result;
    }

    // The registered locked doors near the body: the hip's height (within every leaf), and the approach's 0.5 m (20_design 1.8).
    const float LockedBodyHeight = .9f, LockedBodyNear = .5f;
    static readonly Collider[] lockedBodyHits = new Collider[16];

    /// <summary>
    /// The body against registered locked doors, once a frame: each one within 0.5 m keeps its approach (nearAt); an approach ends
    /// 0.5 s after the body leaves that range (20_design 1.8: stop-go inching never raises noise twice; 交互设计 11-12, so a thumb
    /// lifted off the stick at the door does not rattle it again). On <paramref name="press"/> (a deliberate move, no map door
    /// pressed), the first press of an approach into a door's face (its next step within BodyDoorReach of the leaf, moving within
    /// 60 deg of it) is one try: RattleLockedDoor unless slow, and the LOCKED bump (LockedSilent when slow), as a keyless locked
    /// map door's episode. The door's own collider stops the body; nothing here holds it.
    /// </summary>
    BodyDoorBump SolveLockedDoorBody(BodyDoorInput input, bool press, Vector3 direction, bool slow)
    {
        var bump = BodyDoorBump.None;
        var hip = input.feet + Vector3.up * LockedBodyHeight;
        var count = Physics.OverlapSphereNonAlloc(hip, LockedBodyNear, lockedBodyHits, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < count; i++)
        {
            var c = lockedBodyHits[i];
            lockedBodyHits[i] = null;
            if (c == null || !lockedDoors.ContainsKey(c)) continue;
            var t = LockedTryOf(c);
            t.nearAt = bodyClock;
            if (!press || t.bumped || bump != BodyDoorBump.None) continue;
            var next = hip + input.inputMove;
            var to = c.ClosestPoint(next) - next;
            to.y = 0f;
            var distance = to.magnitude;
            if (distance > BodyDoorReach || distance > 1e-4f && Vector3.Dot(direction, to / distance) < .5f) continue;
            t.bumped = true;
            if (!slow) RattleLockedDoor(c, input.feet);
            bump = slow ? BodyDoorBump.LockedSilent : BodyDoorBump.Locked;
        }
        foreach (var t in lockedDoorTries.Values)
            if (t.bumped && bodyClock - t.nearAt > .5f) t.bumped = false;
        return bump;
    }

    // A plain door a barge would burst open now: unlocked, unsealed, whole, no armed bar, held by nothing, still, short of open.
    bool BargeReady(Door d) => d.motion == DoorMotion.None && d.angle < DoorPassableDegrees && !d.broken && !IsSealedExit(d)
        && !IsBeingBroken(d) && !IsHeldForKey(d) && !NeedsKey(d) && !IsAlarmArmed(d);

    BodyDoorResult BodyBlocked(Door d, BodyContact episode, BodyDoorBump bump, ref BodyDoorResult result, bool hard = true)
    {
        result.blocked = true;
        result.moveScale = 0f;
        if (!episode.bump || episode.lastBump != bump)
        {
            result.bumpKind = bump;
            if (bump == BodyDoorBump.Held) DoorBodyBlocked?.Invoke(d);
            episode.bump = true;
            episode.lastBump = bump;
        }
        return result;
    }

    void BeginBodyFollow(Door door, Vector3 from, bool handlePlayed, DoorSwingKind verb)
    {
        SwingAwayFrom(door, from);
        BeginVerb(door, verb);
        door.bodyDriven = true;
        door.open = false;
        openDoors.Remove(door.edge);
        ajarDoors.Add(door.edge);
        doorSides[door.edge] = door.swing;
        door.pull = false;
        door.wait = 0f;
        door.motion = DoorMotion.Follow;
        door.angle = Mathf.Max(3f, door.angle);
        if (!handlePlayed) DoorHandleTurned?.Invoke(door, LockPoint(door, from));
        if (door.alarm) TripAlarmDoor(door);
        DoorOpenBegan?.Invoke(door, DoorOpenSource.Body, false);
        RaiseDoorMoved(door);
        PoseDoor(door);
        TouchPassageRevision();
        movingDoors.Remove(door);
    }

    // The hard floor: the leaf at least clears the body where this frame's move leaves it. The solver poses (and syncs) the
    // leaf before that move, so it needs no look-ahead; the old one (0.12 m plus a physics step) popped a barge's leaf 30-80 deg
    // in its first frame. bodyAngleFloor keeps what the body needs, before the Relay's body limits it.
    void FloorBodyDoor(Door door, Vector3 next, float maxStep)
    {
        if (door.motion == DoorMotion.Through || maxStep <= 0f) return;
        var required = BodyClearAngle(door, next);
        if (required <= door.angle) return;
        var allowed = required;
        var relay = RelayBody?.Invoke();
        if (relay.HasValue) allowed = LimitByBody(door, door.angle, allowed, relay.Value, RelayClearance);
        door.bodyFloorActive = true;
        door.bodyAngleFloor = required;
        if (allowed <= door.angle) return;
        var wasPassable = door.angle >= DoorPassableDegrees;
        // A caster chair ahead of it gets out of its way (an opening never waits on one).
        door.angle = LimitByChairs(door, door.angle, Mathf.Min(allowed, door.angle + maxStep));
        PoseDoor(door);
        if (wasPassable != (door.angle >= DoorPassableDegrees)) TouchPassageRevision();
        bodySyncPending = true;
    }

    // The angle a leaf must reach to clear a body at this point (BodyDoorReach from its centre plane), or -1 when it already
    // does, cannot touch it from behind (out of reach or beside the hinge), or the body stands ahead of it (it stops on it).
    static float BodyClearAngle(Door door, Vector3 point)
    {
        var p = DoorPlan(door, point);
        var radius = p.magnitude;
        if (radius <= BodyDoorReach || p.x < .15f || p.x > LeafLength + .3f) return -1f;
        var bearing = Mathf.Atan2(p.y, p.x) * Mathf.Rad2Deg;
        var clearance = Mathf.Asin(Mathf.Clamp01(BodyDoorReach / radius)) * Mathf.Rad2Deg;
        if (bearing + clearance <= door.angle || bearing - clearance > door.angle) return -1f;
        return Mathf.Clamp(bearing + clearance, 3f, ModuleUnits.DoorSwingDegrees);
    }

    // ---------- Push-shut: the face a leaf hangs toward, pressed (Red 2026-11-04) ----------
    // A body ahead of a leaf out of the frame pushes it back to its frame, one act per episode with one DoorMoved. SLOW squeezes
    // it back: it follows the body only as far as it is pushed, stays where it is left (2A) and clicks shut within
    // BodyShutLatchDegrees of the frame. A walk pushes it back ahead of the body (EASE) and a run into its face slams it (SLAM),
    // both on the body's planned swing (StepBodySwings: Through with bodyShut) to a latch in the frame. A run into the doorway
    // still goes through (the contact gate). Pressing on into the latched leaf is a new act: its lean, then an open away.

    // A plain leaf out of the frame a body may push back to it: whole, not the EXIT, not being broken or key-held, no armed bar,
    // and at rest (a leaf settling on its stop, natural swing, counts), already going back under a body, or in the player's own
    // shut (the pull's, a touch-close's; 11-12: a body catching up with it from the front snagged on its slow smoothstep).
    // At rest, settling on its stop, or easing back onto it off a body it bounced onto (natural swing).
    static bool RestingOnStop(Door d) => d.motion == DoorMotion.None || d.motion == DoorMotion.Settle || d.motion == DoorMotion.Swing && d.settleReturn;

    bool CanPushShut(Door d) => !d.broken && !IsExitDoor(d) && !IsBeingBroken(d) && !IsHeldForKey(d) && !IsAlarmArmed(d)
        && (RestingOnStop(d)
            || d.bodyShut && (d.motion == DoorMotion.Follow || d.motion == DoorMotion.Through)
            || d.motion == DoorMotion.Shut && d.swingKind != DoorSwingKind.Relay && d.swingKind != DoorSwingKind.World);

    BodyDoorResult PushBodyShut(Door d, BodyContact episode, BodyDoorInput input, bool slow, bool barge, BodyDoorResult result)
    {
        if (!episode.verb)
        {
            episode.verb = episode.shut = true;
            episode.close = false;
            // A shut already under way is the same act going on: its verb, no new noise, and its swing (never a squeeze).
            var going = d.motion == DoorMotion.Shut;
            var verb = going ? d.swingKind : barge && !slow ? DoorSwingKind.Slam : DoorSwingKind.Ease;
            BeginBodyShut(d, verb, slow && !going);
            if (!going) RaiseDoorMoved(d);
            bodyHoldEdge = d.edge;
            bodyHoldPressAt = bodyHoldStartedAt = bodyClock;
            result.shut = true;
            result.verb = verb;
        }
        // Pressed again in the same act, with no new noise: a squeeze left at rest follows again, a walk takes a squeeze on to
        // the frame.
        else if (d.motion == DoorMotion.None || d.motion == DoorMotion.Follow && !slow) BeginBodyShut(d, d.swingKind, slow);
        if (d.motion == DoorMotion.Follow)
        {
            result.moveScale = .8f;
            FloorBodyShut(d, input.feet + input.inputMove * .8f, DoorMaxStepDegrees);
            if (d.motion == DoorMotion.Follow) RememberBodyRest(d);
        }
        // The Relay standing in the sweep holds the leaf, and with it the body pressing it (a door that will not move under you).
        var relay = RelayBody?.Invoke();
        if (relay.HasValue && !IsLatched(d))
        {
            var clear = BodyShutClearAngle(d, input.feet + input.inputMove);
            if (clear < d.angle - .01f && LimitByBody(d, d.angle, clear, relay.Value, RelayClearance) > clear + .01f)
                return BodyBlocked(d, episode, BodyDoorBump.Held, ref result);
        }
        return result;
    }

    void BeginBodyShut(Door door, DoorSwingKind verb, bool follow)
    {
        BeginVerb(door, verb);
        bodyRestAngles.Remove(door.edge);
        door.bodyDriven = door.bodyShut = true;
        door.bodyFloorActive = false;
        door.pull = false;
        door.wait = 0f;
        if (follow)
        {
            // The squeeze back stays Ajar while it follows (RememberBodyRest keeps its sets), as the squeeze open does.
            door.motion = DoorMotion.Follow;
            movingDoors.Remove(door);
        }
        else
        {
            // Back to the frame on the body's planned swing (StepBodySwings; TickSwing's Through, which latches it there).
            door.open = false;
            openDoors.Remove(door.edge);
            ajarDoors.Remove(door.edge);
            door.motion = DoorMotion.Through;
            door.from = door.angle;
            door.clock = 0f;
            if (!movingDoors.Contains(door)) movingDoors.Add(door);
        }
        TouchPassageRevision();
    }

    // The squeeze back's floor: the leaf turns toward its frame just far enough to clear the body where this frame's move leaves
    // it, at most maxStep and never into the Relay (it waits on it); within BodyShutLatchDegrees of the frame it latches.
    void FloorBodyShut(Door door, Vector3 next, float maxStep)
    {
        var target = BodyShutClearAngle(door, next);
        if (target >= door.angle) return;
        var relay = RelayBody?.Invoke();
        if (relay.HasValue) target = LimitByBody(door, door.angle, target, relay.Value, RelayClearance);
        if (target >= door.angle) return;
        // A caster chair in the doorway gets out of its way, or the leaf waits on it.
        target = LimitByChairs(door, door.angle, Mathf.Max(target, door.angle - maxStep));
        if (target >= door.angle) return;
        var wasPassable = door.angle >= DoorPassableDegrees;
        door.angle = target;
        bodySyncPending = true;
        if (door.angle <= BodyShutLatchDegrees) { LatchBodyShut(door); return; }
        PoseDoor(door);
        if (wasPassable != (door.angle >= DoorPassableDegrees)) TouchPassageRevision();
    }

    // The most a leaf may stand open and still clear a body ahead of it at this point, BodyDoorReach from the body's centre (along
    // its face, or at its tip beyond its length), down to the frame; the leaf's own angle where the body cannot touch it (out of
    // reach, on the hinge, or behind the leaf).
    static float BodyShutClearAngle(Door door, Vector3 point)
    {
        var p = DoorPlan(door, point);
        var r = p.magnitude;
        if (r <= BodyDoorReach || r >= LeafLength + BodyDoorReach) return door.angle;
        var bearing = Mathf.Atan2(p.y, p.x) * Mathf.Rad2Deg;
        if (bearing <= door.angle) return door.angle;
        var half = r <= LeafLength ? Mathf.Asin(BodyDoorReach / r) * Mathf.Rad2Deg
            : Mathf.Acos(Mathf.Clamp((LeafLength * LeafLength + r * r - BodyDoorReach * BodyDoorReach) / (2f * LeafLength * r), -1f, 1f)) * Mathf.Rad2Deg;
        return Mathf.Clamp(bearing - half, 0f, door.angle);
    }

    // The squeeze back home: the leaf drops into its frame and latches (DoorLatched: an EASE's soft click).
    void LatchBodyShut(Door door)
    {
        door.angle = 0f;
        door.motion = DoorMotion.None;
        door.swingLocked = false;
        door.open = false;
        openDoors.Remove(door.edge);
        ajarDoors.Remove(door.edge);
        PoseDoor(door);
        TouchPassageRevision();
        BodySwingCompleted(door, true);
        DoorLatched?.Invoke(door, door.position);
    }

    // ---------- Touch-close: the face the body pushed, of an open leaf (decision 14B) ----------
    // Red 2026-11-04, decision 14 in 30_for_red_zh.md: "要，选 B". A press on the face the body pushed of a plain leaf open at rest
    // (70 deg or more, where it cannot go further), or on its free edge from that side, closes it after a lean, as A12's shut
    // does: the leaf swings back to its frame and the game steps the body out of its way (DoorPulled, A19's step aside); under
    // the Relay's sight or in a chase there is no step and the leaf waits on the body. Quiet (EASE), or a SLAM after a run
    // through this door within BodyDoorSlamWindow and a press at a walk or more, as the pull's.
    // 11-12 (Red: "目前这部分没有做的特别好"; measured in a clone): the lean is the walk's 0.12 s (0.30 s slow) when the body looks at
    // the point it touches, else the blind 0.40 s (it was refused); the step goes to the nearest spot out of the leaf's way
    // (BodyCloseClear), no longer always along the wall toward the latch, where the held stick walked the body back into the
    // closing leaf and the door stopped on it half shut.
    BodyDoorResult CloseBodyDoor(Door d, BodyContact episode, BodyDoorInput input, float dt, bool slow, BodyDoorResult result)
    {
        if (episode.verb) return result;
        var facing = Vector3.Dot(input.viewForward, BodyLeafToward(d, input.feet)) >= BodyOpenCone;
        episode.lean += dt;
        if (episode.lean + 1e-5f < (!facing ? .40f : slow ? .30f : .12f)) return BodyBlocked(d, episode, BodyDoorBump.Lean, ref result, false);
        episode.verb = episode.close = true;
        episode.shut = false;
        var speed = input.inputMove.magnitude / dt;
        var slam = !slow && speed >= 3.2f - .01f && bodyPassedEdge == d.edge && bodyPassedSprint
            && bodyClock - bodyPassedAt <= BodyDoorSlamWindow;
        var kind = slam ? DoorSwingKind.Slam : DoorSwingKind.Ease;
        // ShutDoor's state, with this act's own step spot.
        BeginVerb(d, kind);
        bodyRestAngles.Remove(d.edge);
        d.bodyDriven = d.bodyFloorActive = false;
        d.open = false;
        openDoors.Remove(d.edge);
        ajarDoors.Remove(d.edge);
        d.pull = OnSwingSide(d, input.feet);
        var clear = BodyCloseClear(d, input.feet);
        if (clear.HasValue) DoorPulled?.Invoke(d, clear.Value);
        d.wait = 0f;
        d.motion = DoorMotion.Shut;
        d.shutPhase = InverseSmoothstep(Mathf.Clamp01(d.angle / ModuleUnits.DoorSwingDegrees));
        if (!movingDoors.Contains(d)) movingDoors.Add(d);
        TouchPassageRevision();
        RaiseDoorMoved(d);
        bodyHoldEdge = d.edge;
        bodyHoldPressAt = bodyHoldStartedAt = bodyClock;
        result.shut = true;
        result.verb = kind;
        return result;
    }

    // A leaf the player is shutting (the pull's, a touch-close's) keeps its way: a move that would take the body further into
    // what is left of its sweep waits, so a held stick never walks the body back into the closing leaf, which then stopped on
    // it half shut (11-12, measured). Moves that leave the sweep, or stay clear of it, are free.
    void HoldOutOfClosingSweep(BodyDoorInput input, ref BodyDoorResult result)
    {
        if (result.moveScale <= 0f || input.inputMove.sqrMagnitude < 1e-8f) return;
        var next = input.feet + input.inputMove * result.moveScale;
        foreach (var door in movingDoors)
        {
            if (door.hinge == null || door.motion != DoorMotion.Shut || door.swingKind == DoorSwingKind.Relay
                || door.swingKind == DoorSwingKind.World) continue;
            if (LimitByBody(door, door.angle, 0f, next, PlayerClearance) <= LimitByBody(door, door.angle, 0f, input.feet, PlayerClearance) + .01f) continue;
            result.moveScale = 0f;
            result.blocked = true;
            return;
        }
    }

    // Where the touch-close steps the body: the nearest of three spots out of the closing leaf's way, each with room for the
    // body and within the game's step (PullStepSpeed x PullStepSeconds): back through the opening to the side the leaf is not
    // on (a body in the doorway), straight out from the hinge past the leaf's reach (a body in front of the leaf), and
    // ClearOfSwing's spot in the keep-clear strip. Null when the body stands wholly on the side the leaf is not on (the closing
    // leaf cannot reach it), or no spot is. (Not ClearOfSwing's own test: it lets a body within its reach of the hinge stay put,
    // and a body pressing the leaf by the hinge then slid along it into the room with the door stopped on it; measured 11-12.)
    Vector3? BodyCloseClear(Door door, Vector3 feet)
    {
        var p = DoorPlan(door, feet);
        if (p.y <= -(LeafHalfThickness + PlayerClearance)) return null;
        var strip = ClearOfSwing(door, feet, PlayerClearance, door.angle, 0f);
        var reach = LeafLength + LeafHalfThickness + PlayerClearance + .03f;
        var margin = PlayerClearance + .03f;
        Vector3? best = null;
        var bestDistance = PullStepSpeed * PullStepSeconds;
        var back = FromDoorPlan(door, new Vector2(Mathf.Clamp(p.x, margin, DoorWidth - margin), -(LeafHalfThickness + margin)), feet.y);
        var radial = p.sqrMagnitude > 1e-4f ? FromDoorPlan(door, p.normalized * reach, feet.y) : strip;
        foreach (var spot in new[] { back, radial, strip })
        {
            var distance = Vector3.Distance(Flat(spot), Flat(feet));
            if (distance < 1e-3f || distance > bestDistance || spot != strip && !BodySpotClear(spot)) continue;
            best = spot;
            bestDistance = distance;
        }
        return best;
    }

    readonly Collider[] bodySpotHits = new Collider[8];

    // Room for the player's capsule at a spot (anything but the player itself in the way: walls, props, a leaf).
    bool BodySpotClear(Vector3 feet)
    {
        var hits = Physics.OverlapCapsuleNonAlloc(feet + Vector3.up * .36f, feet + Vector3.up * 1.39f, ModuleUnits.PlayerRadius,
            bodySpotHits, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < hits; i++)
            if (player == null || !bodySpotHits[i].transform.IsChildOf(player)) return false;
        return true;
    }

    static Vector3 Flat(Vector3 v) { v.y = 0f; return v; }

    // The flat direction from a point to the nearest point of the leaf: its face, or its free edge past its length.
    static Vector3 BodyLeafToward(Door door, Vector3 feet)
    {
        var p = DoorPlan(door, feet);
        var radians = door.angle * Mathf.Deg2Rad;
        var axis = new Vector2(Mathf.Cos(radians), Mathf.Sin(radians));
        var plan = axis * Mathf.Clamp(Vector2.Dot(p, axis), 0f, LeafLength) - p;
        if (plan.sqrMagnitude < 1e-8f) return Vector3.zero;
        plan.Normalize();
        return (DoorRotation(door) * (Vector3.forward * plan.x + Vector3.right * (-door.swing * plan.y))).normalized;
    }

    // ---------- The body's swing: one planned ease-out ----------
    // A barge, a walk's push or a gait change opens the leaf on its verb's ease-out (95 deg in FastSwing's 0.30 s or Open's
    // 0.55 s), but never slower than the body's straight path from here needs: the plan picks the least starting speed whose
    // curve keeps the leaf past the body (BodyNeed, BodyPlanSlack beyond the reach) at every sample. Hit at the centre it is
    // about the verb's own; beside the hinge up to a full swing in BodySwingMinSeconds. The swing then runs on its own clock,
    // stepped here once a frame before the body moves. Each frame a body near it re-checks the plan; a body that turns into
    // the leaf raises the speed, nothing lowers it, so the leaf accelerates once and slows once (no pop, no stall, no second
    // push). A push back through the frame (Through) runs to the frame at the same starting speed, then opens on the far side.
    void StepBodySwings(BodyDoorInput input, float dt, ref BodyDoorResult result)
    {
        bodyStepScratch.Clear();
        foreach (var door in movingDoors)
            if (door.hinge != null && BodySwing(door)) bodyStepScratch.Add(door);
        if (bodyStepScratch.Count == 0) return;
        var move = input.inputMove * result.moveScale;
        var velocity = move / dt;
        var next = input.feet + move;
        foreach (var door in bodyStepScratch)
        {
            if (!BodySwing(door)) continue;
            var near = BodyLeafDistance(door, input.feet, out _) < BodyPlanNear;
            if (door.bodySeconds <= 0f || near) PlanBodySwing(door, input.feet, velocity, dt, false);
            var before = door.angle;
            bodyStepping = true;
            TickSwing(door, dt);
            bodyStepping = false;
            door.bodyStepTick = doorTicks;
            if (near && door.bodyDriven && door.motion == DoorMotion.Swing)
            {
                // The safety floor: a body that outran the plan this frame. The curve then leaves from where the leaf is.
                var stepped = door.angle;
                FloorBodyDoor(door, next, DoorMaxStepDegrees - Mathf.Abs(stepped - before));
                if (door.angle > stepped + 1e-4f) PlanBodySwing(door, next, velocity, dt, true);
            }
            if (near && Mathf.Abs(door.angle - before) > 1e-4f) bodySyncPending = true;
        }
    }

    // The player's own swing of a leaf (a barge, a push, a gait change; not the Relay's push of a leaf the body drove).
    static bool BodySwing(Door door) => door.bodyDriven && door.swingKind != DoorSwingKind.Relay
        && (door.motion == DoorMotion.Swing || door.motion == DoorMotion.Through);

    // TickDoors leaves a body's swing to the solver while it steps it (it did since the previous door tick), whichever Update runs first.
    bool BodySteppedSwing(Door door) => !bodyStepping && BodySwing(door) && door.bodyStepTick >= doorTicks - 1;

    // Plans a body swing that has none yet (from its verb's speed), or re-checks one (from its speed now) against the body's
    // straight path from feet at velocity, sampled from the end of this frame's step; restarts the curve only to go faster.
    void PlanBodySwing(Door door, Vector3 feet, Vector3 velocity, float dt, bool restart)
    {
        var planned = door.bodySeconds > 0f;
        if (door.motion == DoorMotion.Swing && door.angle >= ModuleUnits.DoorSwingDegrees - 1f) return;
        var least = planned ? BodySwingSpeed(door) : 2f * FrontRoomsShotTimings.Open.SwingDeg / SwingSecondsOf(door);
        var omega = Mathf.Max(least, 1f);
        var speed = velocity.magnitude;
        if (speed > .01f)
        {
            var until = dt + Mathf.Clamp(BodyPlanMetres / speed, .15f, .6f);
            if (!BodySwingClears(door, omega, feet, velocity, dt, until))
            {
                var top = Mathf.Max(omega, 2f * FrontRoomsShotTimings.Open.SwingDeg / BodySwingMinSeconds);
                if (!BodySwingClears(door, top, feet, velocity, dt, until)) omega = top;
                else
                {
                    var low = omega;
                    for (var i = 0; i < 10; i++)
                    {
                        var mid = (low + top) * .5f;
                        if (BodySwingClears(door, mid, feet, velocity, dt, until)) top = mid; else low = mid;
                    }
                    omega = top;
                }
            }
        }
        // The curve already runs ahead of the body (or already left at the fastest a plan may ask): leave it alone.
        if (planned && !restart && (omega <= least * 1.04f + 2f || door.bodySeconds <= BodySwingMinSeconds + 1e-4f)) return;
        door.bodySeconds = 2f * FrontRoomsShotTimings.Open.SwingDeg / omega;
        if (door.motion == DoorMotion.Through) { door.from = door.angle; door.clock = 0f; return; }
        StartSwing(door, ModuleUnits.DoorSwingDegrees, true);
        // The planned speed exactly, also for the last few degrees (StartSwing eases those over at least MinSwingSeconds).
        door.seconds = Mathf.Max(BodyPlanStep, 2f * (ModuleUnits.DoorSwingDegrees - door.from) / omega);
    }

    // True when the curve leaving the leaf's angle at omega deg/s keeps it at or past what the body needs from s0 to s1 seconds on.
    bool BodySwingClears(Door door, float omega, Vector3 feet, Vector3 velocity, float s0, float s1)
    {
        var through = door.motion == DoorMotion.Through;
        for (var s = s0; s <= s1 + 1e-4f; s += BodyPlanStep)
        {
            var angle = BodySwingAngle(door, omega, s);
            // A push-shut home in its frame is a shut door: from then on the body meets it as a wall.
            if (door.bodyShut && angle >= 0f) return true;
            if (angle + .25f < BodyNeed(door, feet + velocity * s, through, angle)) return false;
        }
        return true;
    }

    // A fresh ease-out from the leaf's angle leaving at omega deg/s, s seconds on, in the frame of the side it opens to (StartSwing's
    // curve when bodySeconds = 190 / omega). A push back through the frame first runs to it at omega (TickSwing's Through).
    static float BodySwingAngle(Door door, float omega, float s)
    {
        var start = door.motion == DoorMotion.Through ? -door.angle : door.angle;
        if (start < 0f)
        {
            var toFrame = -start / omega;
            if (s <= toFrame) return start + omega * s;
            // A push-shut stops in the frame, latched.
            if (door.bodyShut) return 0f;
            s -= toFrame;
            start = 0f;
        }
        var span = ModuleUnits.DoorSwingDegrees - start;
        if (span <= 0f) return start;
        var u = Mathf.Min(1f, s * omega / (2f * span));
        return start + span * u * (2f - u);
    }

    // The leaf's speed on its curve now (deg/s), which a re-plan never drops below.
    static float BodySwingSpeed(Door door)
    {
        if (door.motion == DoorMotion.Through) return ThroughSpeedOf(door);
        if (door.seconds <= 0f) return 0f;
        return Mathf.Abs(door.to - door.from) * 2f * (1f - Mathf.Clamp01(door.clock / door.seconds)) / door.seconds;
    }

    // What a body at this point needs of a leaf at leafAngle, in the frame of the side the leaf opens to (farSide: the far side
    // of a leaf pushed back through the frame): at or past the body's far tangent, BodyPlanSlack beyond the reach. Negative
    // infinity when the leaf cannot touch it from behind: out of reach, or the body ahead of the leaf (TickSwing stops it there).
    static float BodyNeed(Door door, Vector3 point, bool farSide, float leafAngle)
    {
        var p = DoorPlan(door, point);
        if (farSide) p.y = -p.y;
        var r = p.magnitude;
        // The slack shrinks to nothing for a body passing right by the hinge, where a full swing only just clears the reach.
        var reach = Mathf.Max(BodyDoorReach, Mathf.Min(BodyDoorReach + BodyPlanSlack, r - .005f));
        if (r >= LeafLength + reach) return float.NegativeInfinity;
        if (r <= reach) return BodyNeedCapDegrees;
        var bearing = Mathf.Atan2(p.y, p.x) * Mathf.Rad2Deg;
        var half = r <= LeafLength ? Mathf.Asin(reach / r) * Mathf.Rad2Deg
            : Mathf.Acos(Mathf.Clamp((LeafLength * LeafLength + r * r - reach * reach) / (2f * LeafLength * r), -1f, 1f)) * Mathf.Rad2Deg;
        if (bearing - half > leafAngle) return float.NegativeInfinity;
        return Mathf.Min(bearing + half, BodyNeedCapDegrees);
    }

    void RestBodyDoor(Door door)
    {
        door.motion = DoorMotion.None;
        door.bodyFloorActive = door.bodyShut = false;
        door.swingLocked = false;
        RememberBodyRest(door);
    }

    void RememberBodyRest(Door door)
    {
        if (door.broken || IsLatched(door)) { bodyRestAngles.Remove(door.edge); return; }
        bodyRestAngles[door.edge] = door.angle;
        doorSides[door.edge] = door.swing;
        door.open = door.angle >= DoorPassableDegrees;
        if (door.open) { openDoors.Add(door.edge); ajarDoors.Remove(door.edge); }
        else { openDoors.Remove(door.edge); ajarDoors.Add(door.edge); }
    }

    static float BodyLeafDistance(Door door, Vector3 feet, out float along)
    {
        var p = DoorPlan(door, feet);
        var radians = door.angle * Mathf.Deg2Rad;
        var axis = new Vector2(Mathf.Cos(radians), Mathf.Sin(radians));
        along = Vector2.Dot(p, axis);
        return (p - axis * Mathf.Clamp(along, 0f, LeafLength)).magnitude;
    }

    static Vector3 BodyLeafNormal(Door door, Vector3 feet)
    {
        var p = DoorPlan(door, feet);
        var rad = door.angle * Mathf.Deg2Rad;
        var normal = new Vector2(-Mathf.Sin(rad), Mathf.Cos(rad));
        var world = DoorRotation(door) * (Vector3.forward * normal.x + Vector3.right * (-door.swing * normal.y));
        return Vector2.Dot(p, normal) >= 0f ? world.normalized : -world.normalized;
    }

    static bool BodyIntendsCrossing(Door door, Vector3 from, Vector3 to)
    {
        var p = DoorPlan(door, from);
        var delta = DoorPlan(door, to) - p;
        if (delta.sqrMagnitude < 1e-8f || Mathf.Abs(delta.y) / delta.magnitude < .5f || p.y * delta.y >= 0f) return false;
        var cross = p.x - p.y * delta.x / delta.y;
        return cross >= .15f && cross <= LeafLength;
    }

    static bool BodyCrossesOpening(Door door, Vector3 from, Vector3 to)
    {
        var p = DoorPlan(door, from);
        var q = DoorPlan(door, to);
        if (p.y * q.y > 0f) return false;
        var dy = q.y - p.y;
        if (Mathf.Abs(dy) < 1e-5f) return false;
        var x = Mathf.Lerp(p.x, q.x, Mathf.Clamp01(-p.y / dy));
        return x >= .15f && x <= LeafLength;
    }

    void TrackBodyPasses(BodyDoorInput input)
    {
        if (bodyPreviousValid && (input.feet - bodyPreviousFeet).sqrMagnitude < 4f)
        {
            foreach (var door in doorByEdge.Values)
                if (!IsExitDoor(door) && BodyCrossesOpening(door, bodyPreviousFeet, input.feet))
                {
                    bodyPassedEdge = door.edge;
                    bodyPassedAt = bodyClock;
                    bodyPassedSprint = input.sprintingNow || input.gait == BodyDoorGait.Sprint || bodyPreviousSprint;
                }
        }
        bodyPreviousFeet = input.feet;
        bodyPreviousSprint = input.sprintingNow || input.gait == BodyDoorGait.Sprint;
        bodyPreviousValid = true;
    }

    bool TryBodyPull(BodyDoorInput input, ref BodyDoorResult result)
    {
        var door = input.aimDoor;
        if (door != null && doorByEdge.TryGetValue(door.edge, out var current)) door = current;
        if (door == null || door.hinge == null || IsLatched(door) || door.broken || IsBeingBroken(door)
            || IsHeldForKey(door) || IsExitDoor(door) || IsSealedExit(door) || !RestingOnStop(door)
            || AheadOfLeaf(door, input.feet))
        {
            bodyPullLook = bodyPullBack = 0f;
            bodyPullEdge = 0;
            return false;
        }
        var aim = DoorPlan(door, input.aimPoint);
        var along = Vector2.Dot(aim, new Vector2(Mathf.Cos(door.angle * Mathf.Deg2Rad), Mathf.Sin(door.angle * Mathf.Deg2Rad)));
        var eye = input.feet + Vector3.up * 1.62f;
        var handle = door.hinge.TransformPoint(new Vector3(0f, 1f, .92f));
        if (along < LeafLength * .5f || Vector3.Distance(eye, handle) > 1.4f)
        {
            bodyPullLook = bodyPullBack = 0f;
            bodyPullEdge = 0;
            return false;
        }
        if (bodyPullEdge != door.edge) { bodyPullLook = bodyPullBack = 0f; bodyPullEdge = door.edge; }
        bodyPullLook += Mathf.Min(input.dt, .25f);
        if (bodyPullLook < BodyDoorPullSeconds) return false;
        bodyPromptDoor = door;
        bodyPromptSlam = bodyPassedEdge == door.edge && bodyPassedSprint && bodyClock - bodyPassedAt <= BodyDoorSlamWindow;
        var speed = input.dt > 0f ? input.inputMove.magnitude / input.dt : 0f;
        var back = input.inputMove.sqrMagnitude > 1e-8f && Vector3.Dot(input.inputMove.normalized, -input.viewForward) >= Mathf.Cos(40f * Mathf.Deg2Rad);
        bodyPullBack = back && input.rawTilt >= .2f && speed >= 1f ? bodyPullBack + input.dt : 0f;
        if (bodyPullBack + 1e-5f < BodyDoorPullBackSeconds) return false;
        var kind = bodyPromptSlam && input.gait != BodyDoorGait.Slow && speed >= 3.2f - .01f ? DoorSwingKind.Slam : DoorSwingKind.Ease;
        BeginVerb(door, kind);
        door.open = false;
        door.pull = false;
        door.bodyDriven = false;
        door.bodyFloorActive = false;
        openDoors.Remove(door.edge);
        ajarDoors.Remove(door.edge);
        bodyRestAngles.Remove(door.edge);
        bodySlamReported.Remove(door.edge);
        door.wait = door.clock = 0f;
        door.from = door.angle;
        door.motion = DoorMotion.Shut;
        door.shutPhase = ShutPhaseOf(door, door.angle);
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        RaiseDoorMoved(door);
        TouchPassageRevision();
        result.door = door;
        result.verb = kind;
        result.shut = true;
        bodyPullLook = bodyPullBack = 0f;
        bodyPromptDoor = null;
        return true;
    }

    void BeginBodyUnlockCrack(Door door, Vector3 from, bool latchDrawn)
    {
        SwingAwayFrom(door, from);
        BeginVerb(door, DoorSwingKind.Unlock);
        door.open = false;
        openDoors.Remove(door.edge);
        ajarDoors.Add(door.edge);
        doorSides[door.edge] = door.swing;
        door.pull = false;
        door.bodyDriven = false;
        door.wait = 0f;
        DoorOpenBegan?.Invoke(door, DoorOpenSource.Unlock, latchDrawn);
        if (!latchDrawn) DoorHandleTurned?.Invoke(door, LockPoint(door, from));
        StartSwing(door, BodyDoorUnlockDegrees, false);
        // Animator's pass: the freed leaf drifts open on a damped spring (the unlock shot's ajar beat: 10 deg in about 0.24 s,
        // a hair past, home), instead of snapping there in 0.1 s.
        door.approach = FrontRoomsDoorSwing.UnlockCrack;
        door.approachSet = true;
        if (!movingDoors.Contains(door)) movingDoors.Add(door);
        // Drawing the latch only cracks the leaf. The first actual body push
        // owns the motion/noise verb and, for an alarm bar, its deliberate trip.
        TouchPassageRevision();
    }

    // Called from TickSwing before body limiting. A player push never loses speed to its own easing curve.
    float BodyFloorTarget(Door door, float target)
    {
        return BodyDoors && door.bodyDriven && door.bodyFloorActive && door.motion == DoorMotion.Swing
            ? Mathf.Max(target, door.bodyAngleFloor) : target;
    }

    void BodySwingBlocked(Door door, float target, float allowed, float dt)
    {
        if (player == null) return;
        var byPlayer = Mathf.Abs(LimitByBody(door, door.angle, target, player.position, PlayerClearance) - target) > 1e-3f;
        if (!byPlayer) return;
        if (door.motion == DoorMotion.Throw && bodyThrowReported.Add(door.edge)) DoorThrowStoppedByPlayer?.Invoke(door);
        if (BodyDoors && door.motion == DoorMotion.Shut && door.swingKind == DoorSwingKind.Slam && bodySlamReported.Add(door.edge)) DoorSlammedInto?.Invoke(door);
        if (door.swingKind != DoorSwingKind.Relay || door.broken) return;
        bodyHeldSeconds.TryGetValue(door.edge, out var held);
        held += dt;
        bodyHeldSeconds[door.edge] = held;
        if (held >= .6f && bodyHeldReported.Add(door.edge)) DoorHeldAgainstRelay?.Invoke(door);
    }

    void BodySwingCompleted(Door door, bool latched)
    {
        if (latched)
        {
            bodyRestAngles.Remove(door.edge);
            bodyHeldSeconds.Remove(door.edge);
            bodyHeldReported.Remove(door.edge);
            bodySlamReported.Remove(door.edge);
            // A body's push-shut is done: pressing on into the latched leaf is a new act (its lean, then an open away from it).
            if (door.bodyShut && bodyContacts.TryGetValue(door.edge, out var episode))
            {
                episode.verb = episode.handle = episode.shut = false;
                episode.lean = 0f;
            }
        }
        else if (BodyDoors && !door.broken && door.angle < DoorPassableDegrees && door.angle >= 3f && door.swingKind != DoorSwingKind.Relay)
            RememberBodyRest(door);
        door.bodyDriven = door.bodyFloorActive = door.bodyShut = false;
        door.bodySeconds = 0f;
    }
}
