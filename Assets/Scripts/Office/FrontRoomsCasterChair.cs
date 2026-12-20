using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>What set a caster chair moving (the sound line's contact layer and caption, FrontRoomsChairSound). Append only.</summary>
public enum FrontRoomsChairPush { Body, Hand, RelayLeg, RelayShove, Chair, Other }

/// <summary>What a rolling caster chair knocked. Append only.</summary>
public enum FrontRoomsChairHit { Desk, Wall, Chair, Player, Relay, Other }

/// <summary>
/// A caster task chair that rolls when it is pushed (Red 12-19 19:38:16, in the Relay-body clip chat local_7fd618da: the chairs are
/// not dead, the player's touch pushes a caster chair away; the Relay first moves a chair that stands between it and a player hidden
/// under a desk; the casters have a sound; going under a desk, the player pushes a chair that is in the way and in view aside, then
/// crawls in). Research and design: W/structures_assets/relay_clip/research (chairs.md, player_body.md, audio_contract.md).
///
/// Kinematic, no Rigidbody. Each frame while something is near or it moves: the player's capsule and the Relay's legs that stand in
/// its footprint push it out (their own speed carried on), scripted shoves set its velocity; it slides on the floor with carpet
/// friction, turns a little, and every move is swept with its own box against the world (all layers, triggers ignored, the floor and
/// the pusher left out) so it stops at walls, panels, desks, doors and other chairs, never through them. A door's leaf (a room's, a
/// closet's) that swings into it pushes it out of its way (12-19 23:2x: it passed through a chair left there). While it is free to give way,
/// the player's controller ignores its collider; once it is stuck, the collider stands again and stops the player as before.
/// A move made from outside (the hide dressing's roll-out, out of view) is a jump: taken as the new rest, silent.
/// Sound: static events and properties only (AUDIO_CONTRACT.md: game code never plays a sound; the sound line binds them in its
/// FrontRoomsChairSound: Pushed, Bumped, Velocity, YawRate, as it asked 12-19 20:4x).
/// No allocation per frame.
/// </summary>
[DisallowMultipleComponent]
[ExecuteAlways]                 // Awake / OnEnable in edit mode too (the edit-mode checks build chairs); Update stays play-mode only
[DefaultExecutionOrder(100)]    // after the game's Update: this frame's player move and the Relay's tick
public sealed class FrontRoomsCasterChair : MonoBehaviour
{
    /// <summary>Carpet friction (m/s per s: a chair let go at 1 m/s stops in about 0.6 s, 0.3 m on), turn friction (deg/s per s),
    /// the fastest it rolls, and the bounce off what it meets.</summary>
    public const float Friction = 1.6f, SpinFriction = 300f, MaxSpeed = 2.4f, Bounce = .2f;
    /// <summary>At rest: under SettleSpeed m/s and SettleSpin deg/s for SettleSeconds s.</summary>
    public const float SettleSpeed = .03f, SettleSpin = 5f, SettleSeconds = .15f;
    /// <summary>A hit chair takes this share of the closing speed (the hitter keeps the rest after its bounce).</summary>
    public const float ChairHitShare = .7f;
    /// <summary>An outside move longer than this in a frame is a jump (the dressing's rolls are 0.35 m and more): it drops the roll.</summary>
    public const float JumpMetres = .3f;
    /// <summary>The swept box keeps SkinGap off what it meets and starts FloorLift over the floor; a pusher nearer than WakeRadius
    /// (flat, m) keeps it awake.</summary>
    public const float SkinGap = .005f, FloorLift = .05f, WakeRadius = 2.5f;
    /// <summary>What a body gives a chair it pushes, on top of its own speed along the push (the chair runs on a little).</summary>
    public const float PushCarry = 1.08f, PushSpin = 160f;

    /// <summary>Sound: a pusher's contact began (once, never per frame), or the chair started from rest whatever moved it (Other when
    /// nothing is known): the chair, the cause, where it was touched (world). In a shot, raised on the hand's contact frame.</summary>
    public static event Action<FrontRoomsCasterChair, FrontRoomsChairPush, Vector3> Pushed;
    /// <summary>Sound: a new contact with a desk, a wall, a chair or a body: the chair, what it hit, the contact point, the closing
    /// speed along the contact normal (m/s). Never for resting or sliding contact.</summary>
    public static event Action<FrontRoomsCasterChair, FrontRoomsChairHit, Vector3, float> Bumped;
    /// <summary>The bump's throttle (the sound line tunes them): at least BumpMinSpeed m/s closing, at least BumpMinGap s apart.</summary>
    public static float BumpMinSpeed = .10f, BumpMinGap = .10f;

    /// <summary>Tests and tools: the player's controller to push with (null: the run's, from FrontRoomsRigSlot).</summary>
    public static CharacterController PlayerOverride;
    /// <summary>Tests: that player's velocity (m/s); in edit mode CharacterController.velocity reads 0. Null: the controller's own.</summary>
    public static Vector3? PlayerVelocityOverride;
    /// <summary>Tests and tools: run in edit mode too (play mode always does).</summary>
    public static bool InEditMode;

    /// <summary>The base's planar velocity (m/s, world), measured from its own moves: true values, unclamped.</summary>
    public Vector3 Velocity { get; private set; }
    /// <summary>The base's spin (deg/s about up, signed), measured.</summary>
    public float YawRate { get; private set; }
    /// <summary>At rest (SettleSpeed, SettleSpin, SettleSeconds): what 躲藏 and the hide camera wait for.</summary>
    public bool Settled { get; private set; } = true;
    public FrontRoomsChairPush LastPush { get; private set; } = FrontRoomsChairPush.Other;
    /// <summary>The roll it is set on (m/s, world, flat): what a shove gave it, before this frame's sweep and friction.</summary>
    public Vector3 RollVelocity => velocity;
    /// <summary>How far that roll takes it yet on the open floor (m, world, flat), zero at rest.</summary>
    public Vector3 RollLeft => velocity * (velocity.magnitude / (2f * Friction));
    /// <summary>The star base's centre on the floor, where the casters are.</summary>
    public Vector3 CasterPoint { get { var p = transform.position; return p; } }
    /// <summary>The footprint, flat (the collider's x-z box round the pivot, chair-local).</summary>
    public Vector2 FootCentre => footCentre;
    public Vector2 FootHalf => footHalf;
    public int Bumps { get; private set; }
    public float Travelled { get; private set; }

    static readonly List<FrontRoomsCasterChair> live = new List<FrontRoomsCasterChair>(64);
    public static int LiveCount => live.Count;

    BoxCollider box;
    Vector2 footCentre = new Vector2(-.003f, -.030f), footHalf = new Vector2(.3085f, .327f);
    float boxBottom, boxTop = .933f;
    Vector3 velocity;          // world, flat
    float spin;                // deg/s about up
    Vector3 lastPos;
    Quaternion lastRot;
    bool known;
    float settleHeld, bumpCooldown;
    bool ignoringPlayer, pushedNow, stuckOn, playerTouching, relayTouching;
    /// <summary>A pusher's contact ends once it is this far (flat, m) off the footprint; the next touch is a new one (Pushed). By
    /// distance, not time: a body pushing a chair along catches it up every 0.03 to 0.4 s, by its speed and the frame rate.</summary>
    public const float ContactRelease = .15f;
    const float SolidFrom = .3f;
    const float HeldUp = .6f, RunSpeed = 5.5f;   // the player's run (FrontRooms3DGame.Run)
    float held;
    bool through;
    CharacterController ignoredWith;
    // A leaf: a closet's, or anything taller than this (m: a room door; no furniture a chair stands under is), met at least LeafIn deep
    // (m), and not something that stood in it already when it came to stand here and has not moved since (stands: a chair the dressing
    // put against a wall or a panel); how fast it drives the chair on at most (m/s).
    const float LeafTall = 1.6f, LeafIn = .012f, LeafSpeed = .8f;
    readonly Collider[] stands = new Collider[4];
    readonly Pose[] standAt = new Pose[4];
    int standCount = -1;       // -1: not read since its last move from outside
    readonly RaycastHit[] hits = new RaycastHit[12];
    static readonly Vector3[] legA = new Vector3[6], legB = new Vector3[6];
    static readonly float[] legR = new float[6];
    static FrontRoomsCameraRig cachedRig;
    static CharacterController cachedPlayer;

    /// <summary>Whether a kit is a caster task chair (Kit_TaskChair, _Navy, _Charcoal, _Armed).</summary>
    public static bool IsCasterKit(string assetName) => assetName != null && assetName.StartsWith("Kit_TaskChair", StringComparison.Ordinal) && assetName.IndexOf("Stack", StringComparison.Ordinal) < 0;

    /// <summary>The live chairs within <paramref name="radius"/> (flat) of a point, into a caller's list (cleared first).</summary>
    public static void Near(Vector3 point, float radius, List<FrontRoomsCasterChair> into)
    {
        into.Clear();
        var r2 = radius * radius;
        for (var i = 0; i < live.Count; i++)
        {
            var c = live[i];
            if (c == null) continue;
            var d = c.transform.position - point;
            d.y = 0f;
            if (d.sqrMagnitude <= r2) into.Add(c);
        }
    }

    /// <summary>
    /// The first live chair along the flat corridor from <paramref name="from"/> to <paramref name="to"/> whose footprint comes within
    /// <paramref name="halfWidth"/> of its line (a chair standing in the way), or null. <paramref name="ahead"/>: the corridor begins
    /// this far on (m): a chair at the walker's heels, or behind it, is not in its way.
    /// </summary>
    public static FrontRoomsCasterChair Blocking(Vector3 from, Vector3 to, float halfWidth, float ahead = 0f)
    {
        var axis = to - from;
        axis.y = 0f;
        var length = axis.magnitude;
        if (length < 1e-4f) return null;
        axis /= length;
        var start = from + axis * Mathf.Min(ahead, length);
        FrontRoomsCasterChair best = null;
        var bestFirst = float.MaxValue;
        for (var i = 0; i < live.Count; i++)
        {
            var c = live[i];
            if (c == null) continue;
            // the footprint's half reach along the lane, and its middle's place on it
            var t = c.transform;
            var ext = Mathf.Abs(Vector3.Dot(t.right, axis)) * c.footHalf.x + Mathf.Abs(Vector3.Dot(t.forward, axis)) * c.footHalf.y;
            var along = Vector3.Dot(t.TransformPoint(new Vector3(c.footCentre.x, 0f, c.footCentre.y)) - from, axis);
            if (along + ext < ahead || c.FootDistanceToSegment(start, to) > halfWidth) continue;
            if (along - ext < bestFirst) { bestFirst = along - ext; best = c; }
        }
        return best;
    }

    void Awake()
    {
        box = GetComponent<BoxCollider>();
        if (box == null) box = GetComponentInChildren<BoxCollider>(true);
        if (box != null && box.transform == transform)
        {
            footCentre = new Vector2(box.center.x, box.center.z);
            footHalf = new Vector2(box.size.x * .5f, box.size.z * .5f);
            boxBottom = box.center.y - box.size.y * .5f;
            boxTop = box.center.y + box.size.y * .5f;
        }
    }

    void OnEnable()
    {
        if (!live.Contains(this)) live.Add(this);
        known = false;
    }

    // The reception guard's jacket (Kit_JacketDraped) stands as a sibling at the chair's pivot (the station modules, a title vignette):
    // it rides with the chair, or it would hang in the air once the chair rolls. Looked for on the first step, and again when the chair
    // first wakes: a station's props come a few a frame, and the jacket may stand a frame after its chair.
    int adopt;

    void AdoptRiders()
    {
        var parent = transform.parent;
        if (parent == null) return;
        var me = transform.position;
        for (var i = parent.childCount - 1; i >= 0; i--)
        {
            var t = parent.GetChild(i);
            if (t == transform) continue;
            var d = t.position - me;
            d.y = 0f;
            // the place first (cheap), the name only for what stands at the pivot
            if (d.sqrMagnitude <= .25f * .25f && t.name.IndexOf("Jacket", StringComparison.OrdinalIgnoreCase) >= 0) t.SetParent(transform, true);
        }
    }

    void OnDisable()
    {
        live.Remove(this);
        SetIgnorePlayer(null, false);
        velocity = Vector3.zero;
        spin = 0f;
        Velocity = Vector3.zero;
        YawRate = 0f;
        Settled = true;
    }

    /// <summary>
    /// A scripted push (call it on the hand's contact frame): the chair rolls at <paramref name="worldVelocity"/> (flat, clamped to
    /// MaxSpeed) and turns at <paramref name="spinDegrees"/> deg/s, then slows on the carpet; every move swept as any other. Raises
    /// Pushed(cause, touchedAt).
    /// </summary>
    public void Shove(Vector3 worldVelocity, float spinDegrees, FrontRoomsChairPush cause, Vector3 touchedAt)
    {
        worldVelocity.y = 0f;
        if (worldVelocity.sqrMagnitude > MaxSpeed * MaxSpeed) worldVelocity = worldVelocity.normalized * MaxSpeed;
        velocity = worldVelocity;
        spin = spinDegrees;
        LastPush = cause;
        if (!known) { lastPos = transform.position; lastRot = transform.rotation; known = true; }
        pushedNow = true;
        Pushed?.Invoke(this, cause, touchedAt);
    }

    /// <summary>The point of the chair's back nearest a pusher standing at <paramref name="from"/>, 0.1 m under its top (world): where
    /// a hand meets it.</summary>
    public Vector3 BackPoint(Vector3 from)
    {
        var b = WorldBounds();
        var c = transform.position;
        var d = from - c;
        d.y = 0f;
        var n = d.sqrMagnitude > 1e-6f ? d.normalized : -transform.forward;
        var p = c + n * (Mathf.Min(footHalf.x, footHalf.y) * .9f);
        p.y = b.max.y - .1f;
        return p;
    }

    /// <summary>
    /// Push the chair out of a flat corridor (the hide entry: from the player's stand point to the knee; the Relay: from its feet to the
    /// spot): sideways, to the side of the corridor it stands on unless that side is blocked within <paramref name="clear"/> m, and a
    /// little away from <paramref name="from"/>; at <paramref name="speed"/> m/s. False when neither side is free.
    /// </summary>
    public bool PushAside(Vector3 from, Vector3 to, float speed, float clear, FrontRoomsChairPush cause)
    {
        var dir = AsideDirection(from, to, clear, out var free);
        if (!free) return false;
        var axis = to - from;
        axis.y = 0f;
        Shove(dir * speed, (Vector3.Dot(Vector3.Cross(axis, dir), Vector3.up) >= 0f ? 1f : -1f) * 70f, cause, BackPoint(from));
        return true;
    }

    /// <summary>
    /// Which way a push takes the chair out of the flat corridor from <paramref name="from"/> to <paramref name="to"/>: sideways to the
    /// side of the corridor it stands on (a little away from <paramref name="from"/> too), unless that side is blocked within 0.6 of
    /// <paramref name="clear"/> m and the other is freer. <paramref name="free"/> is false when neither side has 0.15 m.
    /// </summary>
    public Vector3 AsideDirection(Vector3 from, Vector3 to, float clear, out bool free)
    {
        free = false;
        var axis = to - from;
        axis.y = 0f;
        if (axis.sqrMagnitude < 1e-6f) axis = transform.position - from;
        axis.y = 0f;
        if (axis.sqrMagnitude < 1e-6f) return Vector3.zero;
        axis.Normalize();
        var side = Vector3.Cross(Vector3.up, axis);
        var rel = transform.position - from;
        if (Vector3.Dot(rel, side) < 0f) side = -side;
        var a = (side * .9f + axis * .3f).normalized;
        var b = (-side * .9f + axis * .3f).normalized;
        var freeA = FreeDistance(a, clear);
        var freeB = FreeDistance(b, clear);
        free = Mathf.Max(freeA, freeB) >= .15f;
        return freeA >= clear * .6f || freeA >= freeB ? a : b;
    }

    /// <summary>How far (m) the chair must roll along <paramref name="dir"/> to leave the corridor from <paramref name="from"/> to
    /// <paramref name="to"/> that is <paramref name="halfWidth"/> wide each side, with 0.05 m to spare.</summary>
    public float ClearOfLane(Vector3 from, Vector3 to, float halfWidth, Vector3 dir)
    {
        var axis = to - from;
        axis.y = 0f;
        if (axis.sqrMagnitude < 1e-6f) return 0f;
        axis.Normalize();
        var side = Vector3.Cross(Vector3.up, axis);
        var lat = Vector3.Dot(transform.position - from, side);
        var along = Vector3.Dot(dir, side);
        if (Mathf.Abs(along) < .2f) return 1f;
        var reach = Mathf.Max(footHalf.x, footHalf.y) + halfWidth + .05f;
        var need = (reach - lat * Mathf.Sign(along)) / Mathf.Abs(along);
        return Mathf.Clamp(need, .15f, 1.2f);
    }

    /// <summary>How far (m, up to <paramref name="upTo"/>) the chair could roll along a flat direction before it meets something;
    /// <paramref name="passes"/>: a collider it may pass (the player's own, for the hand that pushes it past their legs).</summary>
    public float FreeDistance(Vector3 dir, float upTo, Collider passes = null)
    {
        dir.y = 0f;
        if (dir.sqrMagnitude < 1e-6f) return 0f;
        dir.Normalize();
        return Sweep(transform.position, transform.rotation, dir, upTo, passes, out _, out _, out _);
    }

    /// <summary>Whether the chair's bounds are in a camera's frustum within 40 m (the hide dressing's "in view" rule, frustum only);
    /// <paramref name="moved"/>: as if it stood this much further.</summary>
    public bool InView(Camera cam, Vector3 moved = default)
    {
        if (cam == null) return false;
        var b = WorldBounds();
        b.center += moved;
        if (b.SqrDistance(cam.transform.position) > 40f * 40f) return false;
        return FrontRoomsDeskStill.InView(cam, b);
    }

    public Bounds WorldBounds()
    {
        if (box != null) return box.bounds;
        return new Bounds(transform.position + Vector3.up * .47f, new Vector3(.65f, .95f, .65f));
    }

    /// <summary>The flat distance (m) from its footprint to a segment, 0 when they cross; <paramref name="moved"/>: as if it stood this
    /// much further (the hiding line's dry run of a push).</summary>
    public float FootDistance(Vector3 a, Vector3 b, Vector3 moved = default) => FootDistanceToSegment(a - moved, b - moved);

    /// <summary>Its box in or out of the physics, for one question asked in between (the hiding line: is the way in clear without it).</summary>
    public void SetSolid(bool solid) { if (box != null) box.enabled = solid; }

    // The flat distance from the footprint (the box's x-z rectangle) to a segment, 0 when they cross.
    float FootDistanceToSegment(Vector3 a, Vector3 b)
    {
        var la = transform.InverseTransformPoint(a);
        var lb = transform.InverseTransformPoint(b);
        var best = float.MaxValue;
        for (var i = 0; i <= 8; i++)
        {
            var p = Vector3.Lerp(la, lb, i / 8f);
            var dx = Mathf.Max(0f, Mathf.Abs(p.x - footCentre.x) - footHalf.x);
            var dz = Mathf.Max(0f, Mathf.Abs(p.z - footCentre.y) - footHalf.y);
            best = Mathf.Min(best, Mathf.Sqrt(dx * dx + dz * dz));
        }
        return best;
    }

    void Update()
    {
        if (!(Application.isPlaying || InEditMode)) return;
        var dt = Time.deltaTime;
        if (dt <= 0f) return;   // a pause neither starts nor stops a roll
        Step(dt);
    }

    /// <summary>One step of the chair (Update calls it; tests drive it directly).</summary>
    public void Step(float dt)
    {
        if (adopt == 0) { AdoptRiders(); adopt = 1; }
        var pos = transform.position;
        var rot = transform.rotation;
        if (!known) { lastPos = pos; lastRot = rot; known = true; }
        // a move from outside (the dressing's roll-out, out of view) is the new rest, silent; a long one drops its roll too
        var outside = pos - lastPos;
        if (outside.sqrMagnitude > 1e-8f || rot != lastRot)
        {
            if (outside.sqrMagnitude > JumpMetres * JumpMetres) { velocity = Vector3.zero; spin = 0f; }
            lastPos = pos;
            lastRot = rot;
            standCount = -1;
        }

        var player = Player();
        var relayNear = false;
        var bodies = FrontRoomsRelayBody.Bodies;
        for (var i = bodies.Count - 1; i >= 0; i--) if (bodies[i] == null) bodies.RemoveAt(i);   // destroyed bodies (edit mode keeps them)
        for (var i = 0; i < bodies.Count; i++)
        {
            var bd = bodies[i];
            if (bd == null || !bd.enabled || !bd.gameObject.activeInHierarchy) continue;   // (isActiveAndEnabled is false in edit mode)
            var d = bd.transform.position - pos;
            d.y = 0f;
            if (d.sqrMagnitude < WakeRadius * WakeRadius) { relayNear = true; break; }
        }
        // a hide turns the player's controller off: it pushes nothing then, but the closet's door swings there (LeafPush), so the chair
        // stays awake
        var playerNear = false;
        var wake = false;
        if (player != null && player.gameObject.activeInHierarchy)
        {
            var d = player.transform.position - pos;
            d.y = 0f;
            wake = d.sqrMagnitude < WakeRadius * WakeRadius;
            playerNear = wake && player.enabled;
        }
        if (!playerNear) { SetIgnorePlayer(null, false); stuckOn = through = false; held = 0f; }
        if (!wake && !relayNear && velocity.sqrMagnitude < 1e-8f && Mathf.Abs(spin) < .01f && Settled) { lastPos = pos; lastRot = rot; return; }
        if (adopt == 1) { AdoptRiders(); adopt = 2; }

        // ---- pushes: what stands in the footprint pushes the chair out, its own speed carried on
        var push = Vector3.zero;
        var pushVel = Vector3.zero;
        var pushSpin = 0f;
        var rolled = velocity;   // its own roll before this frame's push: how fast it comes at what it meets
        var pushedByPlayer = false;
        var touchP = pos;
        float playerGap = 9f, relayGap = 9f;
        // sent off by the hand it passes their legs (never drawn): their own body stood in the way of one jammed in a desk's knee before them
        var byHand = LastPush == FrontRoomsChairPush.Hand && velocity.sqrMagnitude > .01f;
        if (playerNear && !byHand)
        {
            var c = player.transform.TransformPoint(player.center);
            var feet = c.y - player.height * .5f;
            if (feet < pos.y + boxTop && feet + player.height > pos.y + boxBottom + FloorLift)
            {
                playerGap = FootGap(c, player.radius + player.skinWidth);
                if (playerGap > .05f) through = false;
                if (!through && CirclePush(c, player.radius + player.skinWidth, PlayerVelocityOverride ?? player.velocity, dt, ref push, ref pushVel, ref pushSpin)) { pushedByPlayer = true; touchP = new Vector3(c.x, pos.y + .5f, c.z); }
            }
        }
        var pushedByRelay = false;
        var shoving = false;   // a boot that sweeps it on purpose still pushes it out of itself (never through), without a cause or a sound
        if (relayNear)
            for (var i = 0; i < bodies.Count; i++)
            {
                var bd = bodies[i];
                if (bd == null || !bd.enabled || !bd.gameObject.activeInHierarchy) continue;
                var mine = bd.ShovingChair == this;
                var n = bd.LegCapsules(legA, legB, legR);
                var v = bd.GroundVelocity;
                for (var k = 0; k < n; k++)
                {
                    // the leg's part inside the chair's height band, sampled along it
                    for (var s = 0; s <= 4; s++)
                    {
                        var p = Vector3.Lerp(legA[k], legB[k], s * .25f);
                        if (p.y - legR[k] > pos.y + boxTop || p.y + legR[k] < pos.y + boxBottom + FloorLift) continue;
                        relayGap = Mathf.Min(relayGap, FootGap(p, legR[k]));
                        if (!CirclePush(p, legR[k], v, dt, ref push, ref pushVel, ref pushSpin)) continue;
                        if (mine) shoving = true;
                        else { pushedByRelay = true; touchP = p; }
                    }
                }
            }
        if (pushedByPlayer || pushedByRelay || shoving)
        {
            // the chair takes the pusher's speed along the push (it runs on a little), never slower than it rolls already
            var along = push.sqrMagnitude > 1e-10f ? push.normalized : pushVel.normalized;
            var want = Mathf.Max(0f, Vector3.Dot(pushVel, along)) * PushCarry;
            var now = Vector3.Dot(velocity, along);
            if (want > now) velocity += along * (want - now);
            // a press off the middle turns it at that speed for as long as it lasts (added up frame by frame, the carpet's friction took all of it)
            if (Mathf.Abs(pushSpin) > Mathf.Abs(spin) || pushSpin * spin < 0f) spin = pushSpin;
            if (pushedByPlayer) LastPush = FrontRoomsChairPush.Body;
            else if (pushedByRelay) LastPush = FrontRoomsChairPush.RelayLeg;
        }
        // a door's leaf swinging into it: out of its way at once, and on a little
        if (LeafPush(pos, rot, dt, ref push, out var leafVel))
        {
            var along = push.normalized;
            var now = Vector3.Dot(velocity, along);
            if (leafVel > now) velocity += along * (leafVel - now);
            LastPush = FrontRoomsChairPush.Other;
        }
        // a contact that begins raises Pushed once, never per frame (a body pushing a chair along touches it every few frames: the
        // carry leaves a gap); it ends ContactRelease off the footprint
        if (pushedByPlayer && !playerTouching) { pushedNow = true; Pushed?.Invoke(this, FrontRoomsChairPush.Body, touchP); }
        if (pushedByRelay && !relayTouching) { pushedNow = true; Pushed?.Invoke(this, FrontRoomsChairPush.RelayLeg, touchP); }
        if (shoving) pushedNow = true;   // the sweep's own contact: Shove raises RelayShove on its contact frame
        playerTouching = pushedByPlayer || playerTouching && playerGap < ContactRelease;
        relayTouching = pushedByRelay || relayTouching && relayGap < ContactRelease;

        // ---- the move: the push out of the pusher at once, then the roll; both swept
        var move = push + velocity * dt;
        move.y = 0f;
        if (move.sqrMagnitude > 1e-10f)
        {
            var dist = move.magnitude;
            var dir = move / dist;
            var before = pos;
            var got = Sweep(pos, rot, dir, dist, pushedByPlayer || byHand ? player : null, out var hitNormal, out var hitPoint, out var hitCol);
            pos += dir * got;
            if (got < dist - 1e-4f)
            {
                // met something: no more along its normal, a small bounce, the rest of the move along it
                hitNormal.y = 0f;
                if (hitNormal.sqrMagnitude > 1e-8f)
                {
                    hitNormal.Normalize();
                    // the closing speed is the roll it came with, not what a push just gave it: a chair resting against a desk and
                    // pressed into it neither bumps nor bounces nor hands anything on
                    var closing = -Vector3.Dot(rolled, hitNormal);
                    var into = Vector3.Dot(velocity, hitNormal);
                    if (into < 0f)
                    {
                        if (closing >= BumpMinSpeed)
                        {
                            var kind = HitKind(hitCol, pos.y);
                            Bump(kind, hitPoint, closing);
                            if (kind == FrontRoomsChairHit.Chair)
                            {
                                var other = hitCol != null ? hitCol.GetComponentInParent<FrontRoomsCasterChair>() : null;
                                if (other != null && other != this) other.Shove(-hitNormal * (closing * ChairHitShare), 0f, FrontRoomsChairPush.Chair, hitPoint);
                            }
                            velocity -= (1f + Bounce) * into * hitNormal;
                        }
                        else velocity -= into * hitNormal;
                    }
                    pos += Slide(pos, rot, dir * (dist - got), hitNormal, pushedByPlayer || byHand ? player : null);
                }
                else velocity = Vector3.zero;
                // it did not get out of the player's way
                if (pushedByPlayer && push.sqrMagnitude > 1e-10f && Vector3.Dot(pos - before, push.normalized) < push.magnitude - .006f) stuckOn = true;
            }
            Travelled += (pos - before).magnitude;
        }
        // ---- the turn, about the pivot (the base's middle): only if the turned box is clear
        if (Mathf.Abs(spin) > .01f)
        {
            var turned = Quaternion.AngleAxis(spin * dt, Vector3.up) * rot;
            if (Clear(pos, turned, pushedByPlayer || byHand ? player : null)) rot = turned;
            else spin = 0f;
        }
        // ---- carpet friction
        var speed = velocity.magnitude;
        if (speed > 0f)
        {
            var slower = Mathf.Max(0f, speed - Friction * dt);
            velocity = slower > 0f ? velocity * (slower / speed) : Vector3.zero;
            speed = slower;
        }
        spin = Mathf.MoveTowards(spin, 0f, SpinFriction * dt);
        if (speed > MaxSpeed) { velocity *= MaxSpeed / speed; speed = MaxSpeed; }

        var changed = (pos - transform.position).sqrMagnitude > 1e-12f || rot != transform.rotation;
        if (changed)
        {
            transform.SetPositionAndRotation(pos, rot);
            Physics.SyncTransforms();   // auto-sync is off: the Relay's steering, the hide checks and the player see it this frame
        }
        // the player passes into a chair that gives way; a stuck one stays solid to them until a push from where they stand now would
        // move it (walking round a chair against a wall frees it). Asked from SolidFrom before they reach it: a run's step at 30 frames a
        // second is 0.18 m, so far into it they would come before its first push.
        var atWall = false;
        stuckOn = playerNear && (stuckOn || playerGap < SolidFrom) && !GivesWay(player, dt, out atWall);
        // held by a wall, a door or another chair (a doorway it fills), it holds them up HeldUp at most, then lets them through until they are
        // off it: their eye passes 0.7 m over it. Against a desk, with room to walk round, it stays solid.
        held = stuckOn && atWall && playerGap < .03f ? held + dt : Mathf.Max(0f, held - dt * .5f);
        if (held >= HeldUp) { through = true; held = 0f; }
        SetIgnorePlayer(playerNear ? player : null, playerNear && (byHand || !stuckOn || through));

        // ---- the sound's state: measured from its own motion (one path for every mover)
        var moved = pos - lastPos;
        moved.y = 0f;
        Velocity = moved / dt;
        YawRate = Vector3.SignedAngle(lastRot * Vector3.forward, rot * Vector3.forward, Vector3.up) / dt;
        var resting = Velocity.magnitude < SettleSpeed && Mathf.Abs(YawRate) < SettleSpin;
        if (Settled && !resting)
        {
            Settled = false;
            settleHeld = 0f;
            // a start from rest that no push announced: Other
            if (!pushedNow) Pushed?.Invoke(this, FrontRoomsChairPush.Other, pos + Vector3.up * .5f);
        }
        else if (!Settled)
        {
            settleHeld = resting ? settleHeld + dt : 0f;
            if (settleHeld >= SettleSeconds) Settled = true;
        }
        pushedNow = false;
        bumpCooldown = Mathf.Max(0f, bumpCooldown - dt);
        lastPos = pos;
        lastRot = rot;
    }

    bool Bump(FrontRoomsChairHit kind, Vector3 at, float closing)
    {
        if (closing < BumpMinSpeed || bumpCooldown > 0f) return false;
        bumpCooldown = BumpMinGap;
        Bumps++;
        Bumped?.Invoke(this, kind, at, closing);
        return true;
    }

    // What a collider is, for the sound, from its shape (reading a name allocates): the player, a chair, tall things (a wall, a
    // divider panel, a door), a top at desk height (a desk's top, pedestal, legs, apron, modesty panel), else Other.
    static FrontRoomsChairHit HitKind(Collider c, float floorY)
    {
        if (c == null) return FrontRoomsChairHit.Other;
        if (c is CharacterController) return FrontRoomsChairHit.Player;
        if (c.GetComponentInParent<FrontRoomsCasterChair>() != null) return FrontRoomsChairHit.Chair;
        var b = c.bounds;
        if (b.size.y > 1.2f) return FrontRoomsChairHit.Wall;
        var top = b.max.y - floorY;
        return top > .6f && top < .85f ? FrontRoomsChairHit.Desk : FrontRoomsChairHit.Other;
    }

    // The flat gap (m) from a circle (centre c, radius r) to the footprint, negative while they overlap.
    float FootGap(Vector3 c, float r)
    {
        var l = transform.InverseTransformPoint(c);
        var dx = Mathf.Max(0f, Mathf.Abs(l.x - footCentre.x) - footHalf.x);
        var dz = Mathf.Max(0f, Mathf.Abs(l.z - footCentre.y) - footHalf.y);
        return Mathf.Sqrt(dx * dx + dz * dz) - r;
    }

    // A flat circle (centre c, radius r) standing in the footprint pushes the chair out of it: adds the push (world, flat), keeps the
    // fastest pusher's velocity, and a turn from where it presses. True when it overlaps.
    bool CirclePush(Vector3 c, float r, Vector3 pusherVel, float dt, ref Vector3 push, ref Vector3 pushVel, ref float pushSpin)
    {
        var l = transform.InverseTransformPoint(c);
        var px = l.x - footCentre.x;
        var pz = l.z - footCentre.y;
        var qx = Mathf.Clamp(px, -footHalf.x, footHalf.x);
        var qz = Mathf.Clamp(pz, -footHalf.y, footHalf.y);
        var dx = px - qx;
        var dz = pz - qz;
        var d2 = dx * dx + dz * dz;
        Vector3 outLocal;      // from the pusher toward the chair (the way the chair goes), chair-local
        float depth;
        if (d2 > 1e-10f)
        {
            var d = Mathf.Sqrt(d2);
            if (d >= r) return false;
            depth = r - d;
            outLocal = new Vector3(-dx / d, 0f, -dz / d);
        }
        else
        {
            // the pusher's centre inside the footprint: out through the nearest edge
            var ex = footHalf.x - Mathf.Abs(px);
            var ez = footHalf.y - Mathf.Abs(pz);
            if (ex < ez) { depth = ex + r; outLocal = new Vector3(px >= 0f ? -1f : 1f, 0f, 0f); }
            else { depth = ez + r; outLocal = new Vector3(0f, 0f, pz >= 0f ? -1f : 1f); }
        }
        var outW = transform.TransformDirection(outLocal);
        outW.y = 0f;
        if (outW.sqrMagnitude < 1e-8f) return false;
        outW.Normalize();
        var p = outW * (depth + SkinGap);
        // the deepest pusher sets the push along its direction (several pushers: the larger of each)
        if (Vector3.Dot(p, p) > Vector3.Dot(push, push)) push = p;
        var pv = pusherVel;
        pv.y = 0f;
        if (pv.sqrMagnitude > pushVel.sqrMagnitude) pushVel = pv;
        // pressing off the middle turns it: the lever arm across the push
        var arm = new Vector3(qx, 0f, qz);
        var armW = transform.TransformDirection(arm);
        var turn = Mathf.Clamp(Vector3.Dot(Vector3.Cross(armW, outW), Vector3.up) * PushSpin * Mathf.Min(1f, pv.magnitude), -PushSpin, PushSpin);   // deg/s
        if (Mathf.Abs(turn) > Mathf.Abs(pushSpin)) pushSpin = turn;   // the strongest press turns it (many samples of one leg are one press)
        return true;
    }

    // The deepest leaf in its box, met since it came to stand here: the push that takes it out (flat, kept when it is longer than the
    // pushers' own), and how fast the leaf drives it. Its own moves are swept, so what gets into it has moved. The leaf's pose is its
    // transform's, this frame's: the search reaches a little further than the box, as the physics scene may still hold the last step's.
    bool LeafPush(Vector3 pos, Quaternion rot, float dt, ref Vector3 push, out float speed)
    {
        speed = 0f;
        if (box == null) return false;
        var half = new Vector3(footHalf.x + .12f, (boxTop - boxBottom - FloorLift) * .5f, footHalf.y + .12f);
        var centre = pos + rot * new Vector3(footCentre.x, boxBottom + FloorLift + (boxTop - boxBottom - FloorLift) * .5f, footCentre.y);
        var n = Physics.OverlapBoxNonAlloc(centre, half, overlap, rot, ~0, QueryTriggerInteraction.Ignore);
        var first = standCount < 0;
        if (first) standCount = 0;
        var depth = 0f;
        var way = Vector3.zero;
        for (var i = 0; i < n; i++)
        {
            var c = overlap[i];
            if (!Counts(c, null) || c is CharacterController) continue;
            if (c is MeshCollider mc && !mc.convex) continue;   // the chunk's own walls: no leaf
            if (!Physics.ComputePenetration(box, box.transform.position, box.transform.rotation, c, c.transform.position, c.transform.rotation, out var dir, out var d)) continue;
            if (first)
            {
                if (standCount < stands.Length) { standAt[standCount] = new Pose(c.transform.position, c.transform.rotation); stands[standCount++] = c; }
                continue;
            }
            dir.y = 0f;
            var flat = dir.magnitude;
            if (flat < .3f || d < LeafIn || d <= depth || Stood(c) || !IsLeaf(c)) continue;
            depth = d / flat;
            way = dir / flat;
        }
        if (depth <= 0f) return false;
        var p = way * (depth + SkinGap);
        if (p.sqrMagnitude > push.sqrMagnitude) push = p;
        speed = Mathf.Min(depth / Mathf.Max(dt, 1e-3f), LeafSpeed);
        return true;
    }

    static bool IsLeaf(Collider c)
    {
        if (c.bounds.size.y >= LeafTall) return true;
        var closet = c.GetComponentInParent<FrontRoomsHideCloset>();   // its leaf is several low boxes round the louvre
        return closet != null && closet.Leaf != null && c.transform.IsChildOf(closet.Leaf);
    }

    bool Stood(Collider c)
    {
        for (var i = 0; i < standCount; i++)
            if (stands[i] == c) return (c.transform.position - standAt[i].position).sqrMagnitude < 1e-6f && Quaternion.Angle(c.transform.rotation, standAt[i].rotation) < .1f;
        return false;
    }

    // How far the chair's box (lifted FloorLift off the floor) can go from (pos, rot) along dir, up to `dist`, keeping SkinGap.
    float Sweep(Vector3 pos, Quaternion rot, Vector3 dir, float dist, Collider ignore, out Vector3 normal, out Vector3 point, out Collider hitCol)
    {
        normal = Vector3.zero;
        point = pos;
        hitCol = null;
        var half = new Vector3(footHalf.x - SkinGap, (boxTop - boxBottom - FloorLift) * .5f - SkinGap, footHalf.y - SkinGap);
        var centre = pos + rot * new Vector3(footCentre.x, boxBottom + FloorLift + (boxTop - boxBottom - FloorLift) * .5f, footCentre.y);
        var n = Physics.BoxCastNonAlloc(centre, half, dir, hits, rot, dist + SkinGap, ~0, QueryTriggerInteraction.Ignore);
        var best = dist;
        for (var i = 0; i < n; i++)
        {
            var h = hits[i];
            var c = h.collider;
            if (c == null || Counts(c, ignore) == false) continue;
            if (h.distance <= 0f)
            {
                // already touching at the start: only a move into it is stopped
                if (Physics.ComputePenetration(box != null ? (Collider)box : c, box != null ? box.transform.position : pos, box != null ? box.transform.rotation : rot, c, c.transform.position, c.transform.rotation, out var sep, out _))
                {
                    if (Vector3.Dot(sep, dir) >= -1e-4f) continue;
                    best = 0f;
                    normal = sep;
                    point = pos;
                    hitCol = c;
                }
                continue;
            }
            var free = Mathf.Max(0f, h.distance - SkinGap);
            if (free < best) { best = free; normal = h.normal; point = h.point; hitCol = c; }
        }
        return best;
    }

    // The rest of a move that met something, along it: how far that takes the chair (flat).
    Vector3 Slide(Vector3 pos, Quaternion rot, Vector3 rest, Vector3 normal, Collider ignore)
    {
        rest -= normal * Vector3.Dot(rest, normal);
        rest.y = 0f;
        var length = rest.magnitude;
        if (length < 1e-5f) return Vector3.zero;
        var along = rest / length;
        return along * Sweep(pos, rot, along, length, ignore, out _, out _, out _);
    }

    // Whether the player would move it from where they stand: pushed out through the side nearest them by a run's step this frame (by their own
    // speed the look fell to 3 cm once the chair had stopped them), sliding along what it meets, it gets at least two thirds of that out of
    // their way. By that side, not by the line between the two middles: round a corner of a chair wedged against a desk that line had room
    // where the push had none, and the body walked 0.4 m into it (review 12-20). atWall: a wall, a panel, a door or a chair stops it, no desk.
    bool GivesWay(CharacterController player, float dt, out bool atWall)
    {
        atWall = false;
        var l = transform.InverseTransformPoint(player.transform.TransformPoint(player.center));
        var px = l.x - footCentre.x;
        var pz = l.z - footCentre.y;
        var dx = px - Mathf.Clamp(px, -footHalf.x, footHalf.x);
        var dz = pz - Mathf.Clamp(pz, -footHalf.y, footHalf.y);
        if (dx * dx + dz * dz < 1e-10f) { dx = px; dz = pz; }   // their middle inside it
        var way = transform.TransformDirection(new Vector3(-dx, 0f, -dz));
        way.y = 0f;
        if (way.sqrMagnitude < 1e-10f) return true;
        way.Normalize();
        var look = Mathf.Clamp(RunSpeed * dt, .03f, .18f);
        var pos = transform.position;
        var rot = transform.rotation;
        var got = Sweep(pos, rot, way, look, player, out var normal, out _, out var stop);
        var gone = way * got;
        normal.y = 0f;
        if (got < look - .001f && normal.sqrMagnitude > 1e-8f) gone += Slide(pos + gone, rot, way * (look - got), normal.normalized, player);
        if (Vector3.Dot(gone, way) >= look * .667f) return true;
        var kind = HitKind(stop, pos.y);
        atWall = kind == FrontRoomsChairHit.Wall || kind == FrontRoomsChairHit.Chair;
        return false;
    }

    bool Clear(Vector3 pos, Quaternion rot, Collider ignore)
    {
        var half = new Vector3(footHalf.x - SkinGap, (boxTop - boxBottom - FloorLift) * .5f - SkinGap, footHalf.y - SkinGap);
        var centre = pos + rot * new Vector3(footCentre.x, boxBottom + FloorLift + (boxTop - boxBottom - FloorLift) * .5f, footCentre.y);
        var n = Physics.OverlapBoxNonAlloc(centre, half, overlap, rot, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++) if (Counts(overlap[i], ignore)) return false;
        return true;
    }

    readonly Collider[] overlap = new Collider[12];

    // What stops a chair: anything but itself, a trigger, the pusher let through, a character controller that is not the player's
    // (none), the Relay's rig (it has none) or a floor (a collider whose top is under the chair's FloorLift).
    bool Counts(Collider c, Collider ignore)
    {
        if (c == null || c == ignore || c.isTrigger) return false;
        if (c.transform == transform || c.transform.IsChildOf(transform)) return false;
        if (c is CharacterController && c != PlayerCollider()) return false;
        if (c.bounds.max.y < transform.position.y + boxBottom + FloorLift) return false;
        return true;
    }

    static Collider PlayerCollider() => Player();

    static CharacterController Player()
    {
        if (PlayerOverride != null) return PlayerOverride;
        var rig = FrontRoomsRigSlot.Rig;
        if (rig != cachedRig)
        {
            cachedRig = rig;
            cachedPlayer = rig != null && rig.Eye != null && rig.Eye.parent != null ? rig.Eye.parent.GetComponent<CharacterController>() : null;
        }
        return cachedPlayer;
    }

    // Set every frame while the player is near (a controller turned off and on at every hide loses an ignored pair: GUESS from
    // Unity's docs, cheap to restate); undone when the player leaves or the chair is disabled.
    void SetIgnorePlayer(CharacterController player, bool ignore)
    {
        if (box == null) return;
        if (ignoredWith != null && ignoredWith != player)
        {
            if (ignoringPlayer) Physics.IgnoreCollision(ignoredWith, box, false);
            ignoringPlayer = false;
            ignoredWith = null;
        }
        if (player == null) return;
        Physics.IgnoreCollision(player, box, ignore);
        ignoredWith = player;
        ignoringPlayer = ignore;
    }
}
