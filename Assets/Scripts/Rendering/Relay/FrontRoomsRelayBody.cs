using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The production Relay body, "Night Shift" (research/hunter/production_b/10_plan.md sections 1-5): one skinned mesh
/// (Resources/Creatures/Relay_NightShift.fbx, LOD0/1/2 on one 36-bone armature) posed every frame by
/// <see cref="FrontRoomsRelayRig"/>, which keeps its public API and only forwards to this when the asset exists.
///
/// Per frame, in the body's own model space:
///   1. room pose     low / std / tall keys blended from the smoothed CeilingHeight (folds in 0.25 s, unfolds in
///                    1.0 s); in std the Listen key (right glove on a ceiling tile) while listening or searching;
///                    every pinned key twice, neck long and face +0.3, blended by faceLift (Red's open neck call);
///   2. door squeeze  door_in -> door_mid -> door_out from DoorSqueeze and its direction of change, plus a rig-only
///                    lintel probe that starts the duck before the map's value rises (the hood leads the nav axis);
///   3. layers        gait arm swing, BreakDoor hammer, Stagger, latched Listen/Search head snaps (15 deg, holds of
///                    0.4-0.9 s, 0.08 s snaps), the Run head-lock, the catch (camera clearance and the reach);
///   4. constraints   the ceiling pin (pelvis moved so the shrug sits 0.02 m under the ceiling, the knees take it),
///                    foot locking and two-bone leg IK, so no stance foot slides;
///   5. lens          FrontRoomsRelayLens (state only, never distance) into a per-material property block and a
///                    shadowless spot (1.0 m in Walk, none on WebGL; 3 m in Run; none while breaking a door);
///   6. contacts      Step for every boot that lands, 0.05 s before it does (12-20), CeilingBrush at the step's peak while pinned
///                    (>= 0.5 s apart), Squeeze from real collider contact (fallback: the old threshold rule).
///   V6 window step   (C12, only while the run's sashPry flag is on: FrontRoomsRelayRig feeds SetWindowStep) the hunter's
///                    0.6 s frame step over a broken or pried window: the door keys through the opening on the true distance
///                    to the wall line, a stoop and duck under the 2.0 m head, the lead boot then the trail boot over the sill.
/// No allocation per frame after Bind. No colliders on the body.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsRelayBody : MonoBehaviour
{
    public const string ResourcePath = "Creatures/Relay_NightShift";
    public const string PosesPath = "Creatures/Relay_NightShift_Poses";
    public const string ChildName = "RELAY BODY / Night Shift";
    public static readonly string[] Slots = { "Creature_TwillSpruce", "Creature_LensOpal", "Creature_TapeSilver" };
    public const int LensMaterialIndex = 1;

    /// <summary>The viewer for the head-lock and the camera clearance (tools and tests). Null: the active game camera.</summary>
    public static Transform ViewerOverride;
    /// <summary>Tools and tests: run the lintel probe and the squeeze contacts in edit mode too (play mode always does).</summary>
    public static bool PhysicsInEditMode;
    /// <summary>Tools: log every bind head when the axis map fails.</summary>
    public static bool LogBindDetail;

    static readonly int EmissionColorId = Shader.PropertyToID("_EmissionColor");

    // ------------------------------------------------------------------ bound data
    FrontRoomsRelayPoseSet set;
    Transform[] bones;
    Vector3[] bindPos;
    Quaternion[] bindRot;
    int[] parent;
    int boneCount;
    List<FrontRoomsRelayPoseSet.Key> keys;
    float modelScale = 1f;
    Vector3 up = Vector3.up, forward = Vector3.forward, left = Vector3.left;

    int bRoot, bPelvis, bChest, bShrug, bNeck1, bNeck2, bNeck3, bHead;
    int bThighL, bShinL, bFootL, bToeL, bThighR, bShinR, bFootR, bToeR, bArmL, bArmR, bHandR, bFingersR;   // bHandL: the pull-out
    int[] subPelvis, subNeck2, subNeck3, subHead, subArmL, subArmR, subChest;
    float thighLen, shinLen;

    struct Locator { public int bone; public Vector3 offset; public Vector3 dir; }
    Locator locLens, locHoodTop, locHoodLow, locHoodCentre, locBallL, locBallR, locShoulderR, locHips;
    Locator[] topMarkers;

    FrontRoomsRelayPoseSet.Key kStdL, kStdF, kListenL, kListenF, kLowL, kLowF, kTall, kDoorIn, kDoorMid, kDoorOut;
    readonly FrontRoomsRelayPoseSet.Key[] slotKey = new FrontRoomsRelayPoseSet.Key[12];
    readonly float[] slotW = new float[12];
    int slotCount;

    // per-frame working arrays
    Quaternion[] D;
    Vector3[] O, P;
    Quaternion[] R;

    SkinnedMeshRenderer[] renderers;
    bool[] lensSlot;
    LODGroup lodGroup;
    Light lensLight;
    MaterialPropertyBlock block;
    float lastLensLevel = -1f;
    FrontRoomsRelayGlassMirror mirror;

    // ------------------------------------------------------------------ state
    readonly FrontRoomsRelayLens lens = new FrontRoomsRelayLens();
    bool initialised;
    Vector3 lastWorldPos;
    float speed;
    Vector3 velocityDir;
    float smoothHeight = 2.9f;
    float listenW;
    float time;
    FrontRoomsRelayRig.MotionState lastState;

    // door
    bool crossing;
    int crossingSign;           // -1 approaching (door ahead), +1 leaving (door behind)
    float lastSqueeze, peakSqueeze, doorS = -10f, doorW, probeDist = -1f, probeAge = 10f, probeTimer;
    // squeeze contacts
    float squeezeTimer, squeezeRaisedAt;
    bool squeezeRaised, squeezeContact;
    Vector3 squeezePoint;
    readonly Collider[] overlap = new Collider[8];
    readonly RaycastHit[] rayHits = new RaycastHit[8];

    // gait
    float phase, gaitW;
    readonly bool[] stance = { true, true };
    readonly Vector3[] lockWorld = new Vector3[2];
    readonly Vector3[] swingFrom = new Vector3[2];
    readonly Vector3[] footTarget = new Vector3[2];
    readonly float[] lastFootPhase = { 0f, .5f };
    readonly bool[] landed = new bool[2];
    // Step (Red 12-20 12:3x, via 声音设计: the steps did not match the boots): every boot that visibly lands raises one, StepLeadSeconds
    // before it does, so the sound (about 50 ms behind the call: FMOD's output buffer) arrives with the boot.
    public const float StepLeadSeconds = .05f;
    readonly bool[] stepDue = new bool[2], stepEarly = new bool[2], rescuing = new bool[2];
    readonly Vector3[] stepAt = new Vector3[2];
    bool settleArmed;
    void StepDue(int i, Vector3 at) { stepDue[i] = true; stepAt[i] = at; }
    bool gaitLocked;
    float brushCooldown;
    bool brushArmed;

    // ---- V6 (C12): the frame step over a window sill (FrontRoomsMapHunter.WindowStepProgress through FrontRoomsRelayRig) ----
    /// <summary>
    /// The frame step's pose, at its middle (each comes in and goes out on sin(pi u) over the 0.6 s): the sill's height
    /// (ModuleUnits.WindowSill) and each boot's clearance over it, where the lead and trail boots land past the wall line (the
    /// hunter's body lands 0.75 m past it), the duck of the pelvis (the knees take it, as the ceiling pin), the stoop of the chest
    /// and the bow of the hood under the window head (2.0 m: 0.1 m under the doorway the door keys fit), the arms' reach through
    /// the frame. Metres and degrees.
    /// </summary>
    public const float StepSill = FrontRooms.Map.ModuleUnits.WindowSill, StepClearance = .10f, StepLeadLanding = .38f, StepTrailLanding = .62f;
    public const float StepDuck = .10f, StepStoop = 12f, StepBow = 8f, StepReach = 16f;

    float stepU = -1f, stepDrop;
    int stepLead;
    Vector3 stepCrossing, stepNormal;
    readonly Vector3[] stepFrom = new Vector3[2];
    readonly Vector3[] stepLast = new Vector3[2];

    /// <summary>In the frame step now (tests).</summary>
    public bool WindowStepping => stepU >= 0f;

    /// <summary>
    /// V6 (C12): the hunter's frame step, set by the rig before each Tick while the run's sashPry flag is on: progress 0-1
    /// (below 0: none), the opening's crossing point on the wall line (world, floor height) and the opening's normal in the
    /// direction of the step (world, flat). Picture only: nothing in the hunter reads it.
    /// </summary>
    // ---- 12-19 (game visual; the hiding line's pull-out tail, local_43f753ec; Red held the Windows build for it): the pull-out.
    // Clip pass 12-19 (Red 17:06:14: the caught and hiding cutscenes never clip, in any case): the knees take the crouch (the boots
    // no longer sink through the floor), a small stoop under a desk, the hands solved two-bone to the target and stopped where the
    // camera, the furniture or the floor would be touched (r2_relay_body.md rows 1-4, 8; research in W/structures_assets/relay_clip).
    /// <summary>The pull-out of a hidden player: u 0..1 through the tail (1.4 s from a closet or a storage corner, 1.6 s from under
    /// a desk), -1 none; low: under a desk. Fed every frame by FrontRoomsRelayRig.PullOut / PullLow.</summary>
    public void SetPull(float u, bool low, Vector3 target) { pullU = u; pullLow = low; pullTarget = target; }
    float pullU = -1f, pullW;
    bool pullLow;
    Vector3 pullTarget;   // world: where the hands reach (the game: FrontRooms3DGame.HidePullTarget)
    int bHandL = -1, bForeL = -1, bForeR = -1, bFingersL = -1;
    int[] subForeL, subForeR;
    /// <summary>The pull-out's body: the chest stoops at spine_01 by PullStoop* degrees at the reach's end (the hood bows 0.4 of it;
    /// it comes back past upright as it hauls), the hips go down to PullHip* m over the floor (the knees take it; the boots stay
    /// where the key has them), the pelvis goes back PullHaul m as it hauls. Under a desk it bends PullStoopDesk: with 10 deg the
    /// shoulders stayed 1.9 m up and the hands stopped at the desk's edge, 0.43 m short (film 12-20); with 40 they come down into the
    /// opening 0.40-0.47 m up, 0.32 m from the eye, from every place and under a low lamp, every part 9 mm or more clear of the desk
    /// and the hood 0.56 m from the eye (relay_clip/review_0020/scratch/desk/deskscan.py).</summary>
    public const float PullStoopCloset = 20f, PullStoopDesk = 40f, PullHipCloset = 1.00f, PullHipDesk = .80f, PullHaul = .18f;
    /// <summary>The hands: each goes to the target PullSide across, the elbow down and PullPoleOut outward; the reach is the most of it
    /// (bisected from the hanging arm) that keeps every glove vertex PullClearHand from the camera and every other arm vertex
    /// GuardClear, every bone of the arm out of colliders and the gloves PullFloorGap over the floor.</summary>
    public const float PullSide = .15f, PullPoleOut = .5f, PullClearHand = .30f, PullFloorGap = .02f;

    // The pull-out over its tail: the reach in (0-0.30 of it), the grab (a snap at 0.28-0.44), the haul back (0.42-0.70, fast), then
    // the weight of what it holds (0.70-1). The rotations here (before Forward); the crouch, the haul and the hands in PullAim.
    void PullLayer(float dt)
    {
        pullW = Mathf.MoveTowards(pullW, pullU >= 0f ? 1f : 0f, dt / .12f);
        pullDt = dt;
        if (pullW <= 0f) { pullReach = pullHaul = pullAfter = 0f; return; }
        var u = pullU >= 0f ? Mathf.Clamp01(pullU) : 1f;
        pullReach = Smooth(0f, .30f, u);
        var grab = Smooth(.28f, .34f, u) * (1f - Smooth(.34f, .44f, u));
        pullHaul = Smooth(.42f, .70f, u);
        pullAfter = Smooth(.70f, 1f, u);
        var stoop = (pullLow ? PullStoopDesk : PullStoopCloset) * (pullReach - 1.15f * pullHaul + .1f * pullAfter);
        var w = pullW;
        // the stoop bends at the lower spine (spine_01)
        if (subSpine1 == null) { var s1 = set != null ? set.IndexOf("spine_01") : -1; subSpine1 = s1 >= 0 ? Subtree(s1) : subChest; }
        if (subSpine1 != null && subSpine1.Length > 0) RotateSubtree(subSpine1, Quaternion.AngleAxis(-stoop * w, left));
        RotateSubtree(subHead, Quaternion.AngleAxis(-.4f * stoop * w, left));
        // the grab's snap (the reach itself is the two-bone solve in PullAim)
        var snap = 7f * grab * w;
        if (snap > 0f)
        {
            RotateSubtree(subArmL, Quaternion.AngleAxis(snap, left));
            RotateSubtree(subArmR, Quaternion.AngleAxis(snap, left));
        }
    }

    int[] subSpine1;
    float pullReach, pullHaul, pullAfter, pullDt;
    Vector3 pullShift;                              // model: this frame's crouch and haul (Legs keeps the boots out of them)
    readonly float[] pullKept = { 1f, 1f };         // the share of each hand's reach kept (1 = at the target)

    // After Forward and the pin: the crouch and the haul move the body (the knees take them in Legs), then each hand is solved to
    // the target as far as the camera, the furniture and the floor allow; held through the haul (it hauls on what it holds).
    void PullAim()
    {
        pullShift = Vector3.zero;
        if (pullW <= 0f) { pullKept[0] = pullKept[1] = 1f; if (pullBeatU >= 0f) PullBeats(); return; }
        var hip = .5f * (Vector3.Dot(P[bThighL], up) + Vector3.Dot(P[bThighR], up));
        var drop = Mathf.Max(0f, hip - (pullLow ? PullHipDesk : PullHipCloset) / Wpm) * pullReach * (1f - .6f * pullHaul) * pullW;
        var back = PullHaul / Wpm * pullHaul * (1f - .3f * pullAfter) * pullW;
        pullShift = -up * drop - forward * back;
        if (drop > 0f || back > 0f) ShiftSubtree(subPelvis, pullShift);
        var a = pullW * pullReach;
        if (a <= 0f) { PullBeats(); return; }
        var t = transform.InverseTransformPoint(pullTarget);
        var side = left * (PullSide / Wpm);
        PullArm(0, t + side, a);
        PullArm(1, t - side, a);
        PullBeats();
    }

    /// <summary>The pull-out's beats for the sound line (it binds them; nothing plays here): the reach begins, the grab's snap, the
    /// haul begins, the pull-out ends (its last frame, or cut short). Raised once each per pull-out with the hands' middle (world) and
    /// whether it is a desk's.</summary>
    public enum PullBeat { Reach, Grab, Haul, End }
    public static event Action<FrontRoomsRelayBody, PullBeat, Vector3, bool> PullBeatReached;
    float pullBeatU = -1f;

    void PullBeats()
    {
        var u = pullU;
        var was = pullBeatU;
        pullBeatU = u;
        if (PullBeatReached == null || set == null || bHandL < 0 || bHandR < 0) return;
        var at = transform.TransformPoint(.5f * (P[bHandL] + P[bHandR]));
        if (u >= 0f && was < 0f) PullBeatReached(this, PullBeat.Reach, at, pullLow);
        if (u >= .28f && was < .28f && was >= -.5f) PullBeatReached(this, PullBeat.Grab, at, pullLow);
        if (u >= .42f && was < .42f && was >= -.5f) PullBeatReached(this, PullBeat.Haul, at, pullLow);
        if ((u >= 1f && was < 1f && was >= 0f) || (u < 0f && was >= 0f && was < 1f)) PullBeatReached(this, PullBeat.End, at, pullLow);
    }

    void PullArm(int side, Vector3 goal, float a)
    {
        var upper = side == 0 ? bArmL : bArmR;
        var fore = side == 0 ? bForeL : bForeR;
        var hand = side == 0 ? bHandL : bHandR;
        var sub = side == 0 ? subArmL : subArmR;
        var subF = side == 0 ? subForeL : subForeR;
        if (upper < 0 || fore < 0 || hand < 0 || sub == null || subF == null) return;
        SaveChain(sub);
        var rest = P[hand];
        var pole = -up + left * (side == 0 ? PullPoleOut : -PullPoleOut);
        var want = rest + (goal - rest) * a;
        // the reach may drop at once (a camera coming near, a door swinging past); it comes back at 3/s. The most of it that is clear,
        // looked for from there down (tenths, then halved): the hanging arm may itself touch something at the start (an open leaf
        // beside it) while the reach is clear
        var most = Mathf.MoveTowards(pullKept[side], 1f, pullDt * 3f);
        var kept = 0f;
        for (var r = most; r > .02f; r -= .1f)
        {
            RestoreChain(sub);
            TwoBone(sub, subF, upper, fore, hand, rest + (want - rest) * r, pole);
            if (!ArmClear(side, PullClearHand, true)) continue;
            kept = r;
            if (r >= most) break;
            var hi = r + .1f;
            for (var it = 0; it < 4; it++)
            {
                var mid = .5f * (kept + hi);
                RestoreChain(sub);
                TwoBone(sub, subF, upper, fore, hand, rest + (want - rest) * mid, pole);
                if (ArmClear(side, PullClearHand, true)) kept = mid; else hi = mid;
            }
            break;
        }
        pullKept[side] = kept;
        if (kept >= most && kept > 0f) return;   // posed at it already
        RestoreChain(sub);
        TwoBone(sub, subF, upper, fore, hand, rest + (want - rest) * kept, pole);
    }

    // Two-bone solve after Forward: the upper arm turns at its head and the forearm at the elbow so the hand bone's head reaches
    // `goal` (clamped to the arm's length), the elbow bending toward `pole`. Positions and rotations of both chains follow.
    void TwoBone(int[] sub, int[] subF, int upper, int fore, int hand, Vector3 goal, Vector3 pole)
    {
        var s = P[upper];
        var e0 = P[fore];
        var l1 = (e0 - s).magnitude;
        var l2 = (P[hand] - e0).magnitude;
        if (l1 < 1e-4f || l2 < 1e-4f) return;
        var to = goal - s;
        var dist = to.magnitude;
        var d = dist > 1e-5f ? to / dist : forward;
        var dd = Mathf.Clamp(dist, Mathf.Abs(l1 - l2) + 1e-3f, l1 + l2 - 1e-3f);
        var cosA = Mathf.Clamp((l1 * l1 + dd * dd - l2 * l2) / (2f * l1 * dd), -1f, 1f);
        var sinA = Mathf.Sqrt(Mathf.Max(0f, 1f - cosA * cosA));
        var p = pole - d * Vector3.Dot(pole, d);
        if (p.sqrMagnitude < 1e-8f) p = -up - d * Vector3.Dot(-up, d);
        if (p.sqrMagnitude < 1e-8f) p = forward;
        p.Normalize();
        var e = s + d * (l1 * cosA) + p * (l1 * sinA);
        var w = s + d * dd;
        RotateChainAt(sub, s, Quaternion.FromToRotation(e0 - s, e - s));
        var e1 = P[fore];
        RotateChainAt(subF, e1, Quaternion.FromToRotation(P[hand] - e1, w - e1));
    }

    void RotateChainAt(int[] sub, Vector3 pivot, Quaternion g)
    {
        for (var i = 0; i < sub.Length; i++)
        {
            var c = sub[i];
            D[c] = g * D[c];
            R[c] = g * R[c];
            P[c] = pivot + g * (P[c] - pivot);
        }
    }

    Vector3[] savedP;
    Quaternion[] savedD, savedR;

    void SaveChain(int[] sub)
    {
        for (var i = 0; i < sub.Length; i++) { var c = sub[i]; savedP[c] = P[c]; savedD[c] = D[c]; savedR[c] = R[c]; }
    }

    void RestoreChain(int[] sub)
    {
        for (var i = 0; i < sub.Length; i++) { var c = sub[i]; P[c] = savedP[c]; D[c] = savedD[c]; R[c] = savedR[c]; }
    }

    public void SetWindowStep(float progress, Vector3 crossing, Vector3 normal)
    {
        if (progress < 0f)
        {
            if (stepU >= 0f) EndWindowStep();
            return;
        }
        if (stepU < 0f)
        {
            stepCrossing = crossing;
            normal.y = 0f;
            stepNormal = normal.sqrMagnitude > 1e-6f ? normal.normalized : transform.forward;
            for (var i = 0; i < 2; i++) stepFrom[i] = stepLast[i] = initialised ? transform.TransformPoint(footTarget[i]) : transform.position;
            // the boot further from the wall line leads (it is free to swing; the nearer one is the stance boot)
            stepLead = Vector3.Dot(stepFrom[0] - crossing, stepNormal) <= Vector3.Dot(stepFrom[1] - crossing, stepNormal) ? 0 : 1;
        }
        stepU = Mathf.Clamp01(progress);
    }

    // The step is over: the gait takes both boots where they landed, standing (no pop back to its old locks).
    void EndWindowStep()
    {
        stepU = -1f;
        stepDrop = 0f;
        for (var i = 0; i < 2; i++) { lockWorld[i] = stepLast[i]; stance[i] = true; }
        gaitLocked = true;
    }

    static float StepArc(float u) => Mathf.Sin(Mathf.PI * Mathf.Clamp01(u));

    // The door keys through the opening on the true signed distance to the wall line (the map raises no DoorSqueeze for a
    // window); past the step, UpdateDoor's own dead reckoning carries the body out of them as after a door.
    void StepDoor(float dt)
    {
        var rel = transform.position - stepCrossing;
        rel.y = 0f;
        var s = Vector3.Dot(rel, stepNormal);
        crossing = true;
        crossingSign = s > 0f ? 1 : -1;
        peakSqueeze = 1f;
        doorS = s;
        probeDist = -1f;
        var target = doorS <= 0f ? 1f - Smooth(1.10f, 1.60f, -doorS) : 1f - Smooth(.60f, .95f, doorS);
        doorW = dt > 0f ? Mathf.MoveTowards(doorW, target, dt / .12f) : target;
    }

    // The upper body under the head: the chest stoops (the top comes forward and down: negative about `left`, as the hold's hood
    // lift is positive), the hood bows, both arms reach forward through the frame.
    void StepLayers()
    {
        var a = StepArc(stepU);
        if (a <= 0f) return;
        if (bChest >= 0) RotateSubtree(subChest, Quaternion.AngleAxis(-StepStoop * a, left));
        RotateSubtree(subHead, Quaternion.AngleAxis(-StepBow * a, left));
        RotateSubtree(subArmL, Quaternion.AngleAxis(StepReach * a, left));
        RotateSubtree(subArmR, Quaternion.AngleAxis(StepReach * a, left));
    }

    // One boot over the sill: the lead boot over the first 0.04-0.58 of the step, the trail boot over 0.40-0.96, each from where it
    // stood at the step's start to its landing past the wall line (its own side offset kept), on an arc that clears the sill.
    Vector3 StepFoot(int i, Vector3 gaitPos, Vector3 neutralWorld)
    {
        var lead = i == stepLead;
        var t = lead ? Smooth(.04f, .58f, stepU) : Smooth(.40f, .96f, stepU);
        var side = Vector3.Cross(Vector3.up, stepNormal);
        var body = transform.position - stepCrossing;
        var lateral = Vector3.Dot(body, side) + Vector3.Dot(neutralWorld - transform.position, side);
        var land = stepCrossing + stepNormal * (lead ? StepLeadLanding : StepTrailLanding) + side * lateral;
        land.y = neutralWorld.y;
        var from = stepFrom[i];
        var p = Vector3.Lerp(from, land, t);
        var floor = Mathf.Lerp(from.y, land.y, t);
        p.y = floor + (StepSill + StepClearance) * StepArc(t);
        // never through the sill: within the wall's band (0.16 m) and a boot's half length of it, the boot is over the sill's top
        var along = Vector3.Dot(p - stepCrossing, stepNormal);
        if (t > 0f && t < 1f && Mathf.Abs(along) < .22f) p.y = Mathf.Max(p.y, neutralWorld.y + StepSill + .04f);
        stepLast[i] = p;
        return p;
    }

    // ---- the ceiling lamps (research/hunter/production_b/40_ceiling_lamps.md, Red's call PL01): the body reads the lamps the
    // kits registered (FrontRoomsTrofferKit.LampsNear). The true top (the mesh's, not the locators') stays SkinClear under the
    // tile or a lamp's frame over it; a deep fixture (an Office pendant, a back-of-house wrap) folds the room pose, met
    // LookAhead s ahead; the Listen glove rests ON a plain ceiling tile; and under a lit lens the contact reads (C): the lamp's
    // light on the body's top, the body's shade on the floor. The lamps themselves never change.
    /// <summary>Tools and tests: false = the body ignores the lamps (the pin, glove and light as before PL01).</summary>
    public static bool LampRules = true;
    /// <summary>The true top keeps this clear of the tile or a lamp's frame over it; it ramps in over SkinRamp round a fixture.
    /// For it the pin may reach PinExtra under its old -0.12 m floor (the door blow under a lamp in a 2.4 m room needs 18 mm
    /// more; 40_ceiling_lamps.md section 2).</summary>
    public const float SkinClear = .003f, SkinRamp = .05f, PinExtra = .04f;
    /// <summary>A fixture whose bottom hangs more than DeepFixture under its plane folds the room pose (pendant, wrap); it counts
    /// within DeepMargin of a top marker (the shoulders' reach round them), now or LookAhead s ahead along the ground velocity.</summary>
    public const float DeepFixture = .05f, DeepMargin = .22f, LookAhead = .6f;
    /// <summary>"Under a lamp" = a top marker within LampMargin of the fixture (tools).</summary>
    public const float LampMargin = .10f;
    /// <summary>The Listen glove: GloveMargin off every fixture, turned at the shoulder in GloveYawStep steps, at most GloveMaxYaw
    /// outward and GloveMaxYawIn inward; lifted until its top is GloveTouch under the tile, at most GloveMaxLift.</summary>
    public const float GloveMargin = .08f, GloveMaxYaw = 50f, GloveMaxYawIn = 20f, GloveYawStep = 5f, GloveTouch = .004f, GloveMaxLift = .16f;
    const int GloveSearchTicks = 6;
    float gloveGoal;
    int gloveSearch;
    /// <summary>C: the lamp's light on the body's top (a spot ContactHeight over the lens centre with the lens as its aperture
    /// cookie, reaching ContactReach past the top, ContactGain of the lamp's intensity, full within ContactSoft of the lens and
    /// while the top is within ContactGap of the fixture), and the floor shade under the body (ShadeStrength at the lamp's full
    /// light, ShadeHalfX / ShadeHalfZ half extents).</summary>
    public static float ContactHeight = .30f, ContactReach = .70f, ContactGain = .35f, ContactSoft = .30f, ContactGap = .08f;
    public static float ShadeStrength = .5f, ShadeHalfX = .95f, ShadeHalfZ = 1.1f;
    const float LampQueryRadius = 2.2f;

    // Q2 (A111): two L11 hang where one L03 hung, so about twice the lamps come within the query's reach (LampsNear stops at the
    // buffer's length): 24 holds the 2.2 m reach plus the look-ahead under the densest ceiling.
    readonly FrontRoomsTrofferKit.LiveLamp[] lamps = new FrontRoomsTrofferKit.LiveLamp[24];
    int lampCount;
    float underTop, gloveYaw, gloveLift, contactLevel, shadeLevel, foldDrop, skinTopModel, skinNeed = 99f, smoothTile = 2.9f;
    Vector3 skinTopPos;
    Vector3[] gloveBuf;
    Light contactLight;
    MeshRenderer shade;
    MaterialPropertyBlock shadeBlock;
    static readonly int BaseColorId = Shader.PropertyToID("_BaseColor");
    static Texture2D shadeTexture;
    static Mesh shadeMesh;

    /// <summary>Tests and tools: how far the room pose folds under the room's ceiling for a deep fixture (m), the glove's turn
    /// (deg) and lift (m), how far a top marker is under a lamp (0-1), the contact light (its intensity) and the floor shade
    /// (alpha), the lamps found by the last Tick, the true top after the pin (model space, m) and the hull's vertex count.</summary>
    public float LampFold => foldDrop;
    public float GloveYaw => gloveYaw;
    public float GloveLift => gloveLift;
    public float UnderLamp => underTop;
    public float ContactLevel => contactLevel;
    public float ShadeLevel => shadeLevel;
    public int LampsFound => lampCount;
    public float SkinTop => skinTopModel;
    public int SkinMarkers => skinCount;
    public Light ContactLight => contactLight;

    static float InsideWeight(Vector3 p, Rect r, float margin)
    {
        // max(a, 0, b) as Mathf.Max(params float[]) takes it (the first, then each later one only if greater), written out: the three-
        // argument calls bound to Max(params) and made two float[3] a call, every lamp in reach every frame (Q2 doubles the lamps;
        // the kit's LampsNear wrote its own the same way). The same result bit for bit, NaN included.
        var dx = r.xMin - p.x;
        if (0f > dx) dx = 0f;
        var dxFar = p.x - r.xMax;
        if (dxFar > dx) dx = dxFar;
        var dz = r.yMin - p.z;
        if (0f > dz) dz = 0f;
        var dzFar = p.z - r.yMax;
        if (dzFar > dz) dz = dzFar;
        var d = Mathf.Sqrt(dx * dx + dz * dz);
        return d <= 0f ? 1f : 1f - Smooth(0f, margin, d);
    }

    // Before the room pose: the lamps round the body (the top markers as last posed, now and LookAhead s ahead) give the ceiling
    // the pose folds under (a deep fixture's bottom, ramped in over DeepMargin) and how far a top marker is under a lamp.
    float LampCeiling(float ceiling, float dt)
    {
        lampCount = 0;
        underTop = 0f;
        foldDrop = 0f;
        // the tiles' own height, smoothed as the room pose smooths it (the glove rests on the tiles, not on a fold)
        smoothTile = dt > 0f ? Mathf.Lerp(smoothTile, ceiling, 1f - Mathf.Exp(-dt / (ceiling < smoothTile ? .25f : 1f))) : ceiling;
        if (!LampRules || !initialised || topMarkers == null) return ceiling;
        var ahead = velocityDir * (speed * LookAhead);
        ahead.y = 0f;
        lampCount = FrontRoomsTrofferKit.LampsNear(transform.position + ahead * .5f, LampQueryRadius + ahead.magnitude * .5f, lamps);
        var floorY = transform.position.y;
        var fold = ceiling;
        for (var m = 0; m <= topMarkers.Length; m++)
        {
            var loc = m < topMarkers.Length ? topMarkers[m] : locHoodTop;
            var w = transform.TransformPoint(LocatorModel(loc));
            for (var k = 0; k < 2; k++)
            {
                var p = k == 0 ? w : w + ahead;
                for (var i = 0; i < lampCount; i++)
                {
                    var lamp = lamps[i];
                    var deep = lamp.ceiling - lamp.bottom > DeepFixture;
                    var bottom = lamp.bottom - floorY;
                    // "under a lamp" is where the markers are now (the look-ahead is the deep fold's)
                    if (k == 0 && m < topMarkers.Length) underTop = Mathf.Max(underTop, InsideWeight(p, lamp.outer, LampMargin));
                    if (!deep) continue;
                    var wd = InsideWeight(p, lamp.outer, DeepMargin);
                    if (wd > 0f) fold = Mathf.Min(fold, Mathf.Lerp(ceiling, bottom, wd));
                }
            }
        }
        foldDrop = ceiling - fold;
        return fold;
    }

    // ---- the true top. The locators (top_*) ride one bone each and sit about 7 mm over the mesh in the walk, but in the lock-on
    // hold and the door blow the mesh rises 8-20 mm past them (40_ceiling_lamps.md section 1), so the pin also reads the mesh:
    // the LOD0 vertices on the hull of the upper body (spine_02, chest, shrug, clavicles, neck_01; extremes over a 7.5 x 10 deg
    // grid of directions) and of the right glove, skinned here as the GPU skins them (four weights each).
    int skinCount, gloveFrom, gloveCount;
    int[] skinBone;
    float[] skinWeight;
    Vector3[] skinOffset;
    static readonly string[] SkinUpper = { "spine_02", "chest", "shrug", "clavicle_L", "clavicle_R", "neck_01" };
    static readonly string[] SkinGlove = { "hand_R", "fingers_R", "thumb_R" };

    void BuildSkin(FrontRoomsRelayPoseSet poses)
    {
        skinCount = gloveFrom = gloveCount = 0;
        SkinnedMeshRenderer lod0 = null;
        for (var i = 0; i < renderers.Length; i++)
            if (renderers[i] != null && renderers[i].name.EndsWith("_LOD0", StringComparison.Ordinal)) { lod0 = renderers[i]; break; }
        var mesh = lod0 != null ? lod0.sharedMesh : null;
        if (mesh == null || !mesh.isReadable) return;
        var verts = mesh.vertices;
        var weights = mesh.boneWeights;
        var bindposes = mesh.bindposes;
        var smrBones = lod0.bones;
        if (weights.Length != verts.Length || smrBones.Length != bindposes.Length) return;
        var map = new int[smrBones.Length];
        for (var i = 0; i < smrBones.Length; i++) map[i] = smrBones[i] != null ? poses.IndexOf(smrBones[i].name) : -1;
        var kind = new int[boneCount];
        foreach (var n in SkinUpper) { var b = poses.IndexOf(n); if (b >= 0) kind[b] = 1; }
        foreach (var n in SkinGlove) { var b = poses.IndexOf(n); if (b >= 0) kind[b] = 2; }
        // each vertex's bind position in model space (the bones are at bind while Bind runs)
        var model = new Vector3[verts.Length];
        var cls = new int[verts.Length];
        for (var v = 0; v < verts.Length; v++)
        {
            var k = weights[v].boneIndex0;
            var pb = k >= 0 && k < map.Length ? map[k] : -1;
            if (pb < 0 || kind[pb] == 0 || smrBones[k] == null) continue;
            cls[v] = kind[pb];
            model[v] = transform.InverseTransformPoint(smrBones[k].localToWorldMatrix.MultiplyPoint3x4(bindposes[k].MultiplyPoint3x4(verts[v])));
        }
        var picked = new List<int>();
        var seen = new HashSet<int>();
        for (var c = 1; c <= 2; c++)
        {
            if (c == 2) gloveFrom = picked.Count;
            for (var el = -30f; el <= 90.01f; el += 7.5f)
            {
                var steps = el >= 89.99f ? 1 : 36;
                for (var az = 0; az < steps; az++)
                {
                    var a = az * 10f * Mathf.Deg2Rad;
                    var e = el * Mathf.Deg2Rad;
                    var d = up * Mathf.Sin(e) + (forward * Mathf.Cos(a) + left * Mathf.Sin(a)) * Mathf.Cos(e);
                    var best = -1;
                    var bestDot = float.MinValue;
                    for (var v = 0; v < verts.Length; v++)
                    {
                        if (cls[v] != c) continue;
                        var dot = Vector3.Dot(model[v], d);
                        if (dot > bestDot) { bestDot = dot; best = v; }
                    }
                    if (best >= 0 && seen.Add(best)) picked.Add(best);
                }
            }
        }
        gloveCount = picked.Count - gloveFrom;
        skinCount = picked.Count;
        gloveBuf = new Vector3[Mathf.Max(1, gloveCount)];
        skinBone = new int[skinCount * 4];
        skinWeight = new float[skinCount * 4];
        skinOffset = new Vector3[skinCount * 4];
        for (var i = 0; i < skinCount; i++)
        {
            var v = picked[i];
            var bw = weights[v];
            for (var j = 0; j < 4; j++)
            {
                var k = j == 0 ? bw.boneIndex0 : j == 1 ? bw.boneIndex1 : j == 2 ? bw.boneIndex2 : bw.boneIndex3;
                var w = j == 0 ? bw.weight0 : j == 1 ? bw.weight1 : j == 2 ? bw.weight2 : bw.weight3;
                var b = k >= 0 && k < map.Length ? map[k] : -1;
                skinBone[i * 4 + j] = w > 0f ? b : -1;
                skinWeight[i * 4 + j] = b >= 0 ? w : 0f;
                skinOffset[i * 4 + j] = b >= 0 ? model[v] - bindPos[b] : Vector3.zero;
            }
        }
        BuildGuard(poses, verts, weights, bindposes, smrBones, map);
    }

    Vector3 SkinModel(int i)
    {
        var p = Vector3.zero;
        var sum = 0f;
        for (var j = 0; j < 4; j++)
        {
            var b = skinBone[i * 4 + j];
            if (b < 0) continue;
            var w = skinWeight[i * 4 + j];
            p += w * (P[b] + D[b] * skinOffset[i * 4 + j]);
            sum += w;
        }
        return sum > 1e-5f ? p / sum : p;
    }

    // What the pin may be at most so that every upper-body hull vertex is SkinClear under what is over it: the smoothed room
    // ceiling, or the bottom of a lamp's fixture (ramped in over SkinRamp round it). Also sets the true top.
    float SkinNeed(float h)
    {
        skinTopModel = float.MinValue;
        if (gloveFrom <= 0) { skinNeed = 99f; return 99f; }
        var floorY = transform.position.y;
        var need = 99f;
        for (var i = 0; i < gloveFrom; i++)
        {
            var p = SkinModel(i);
            var y = Vector3.Dot(p, up);
            if (y > skinTopModel) { skinTopModel = y; skinTopPos = p; }
            if (y < h - .30f) continue;
            var ceil = h;
            if (lampCount > 0)
            {
                var w = transform.TransformPoint(p);
                for (var k = 0; k < lampCount; k++)
                {
                    var bottom = lamps[k].bottom - floorY;
                    if (bottom >= ceil) continue;
                    var wk = InsideWeight(w, lamps[k].outer, SkinRamp);
                    if (wk > 0f) ceil = Mathf.Min(ceil, Mathf.Lerp(h, bottom, wk));
                }
            }
            need = Mathf.Min(need, ceil - SkinClear - y);
        }
        skinNeed = need;
        return need;
    }

    // the glove's hull as posed now (model space) into gloveBuf; returns the index of its highest point
    int GloveHull()
    {
        var best = 0;
        var bestY = float.MinValue;
        for (var k = 0; k < gloveCount; k++)
        {
            var p = SkinModel(gloveFrom + k);
            gloveBuf[k] = p;
            var y = Vector3.Dot(p, up);
            if (y > bestY) { bestY = y; best = k; }
        }
        return best;
    }

    // The pitch at the shoulder (pivot) that raises `point` by `lift`, in the vertical plane through both (identity if none).
    Quaternion GlovePitch(Vector3 pivot, Vector3 point, float lift)
    {
        var v = point - pivot;
        var len = v.magnitude;
        if (len < .1f || Mathf.Abs(lift) < 1e-4f) return Quaternion.identity;
        var y = Vector3.Dot(v, up);
        var flat = v - up * y;
        if (flat.sqrMagnitude < 1e-6f) return Quaternion.identity;
        var phi = Mathf.Asin(Mathf.Clamp(y / len, -1f, 1f));
        var phi2 = Mathf.Asin(Mathf.Clamp((y + lift) / len, -1f, 1f));
        if (Mathf.Abs(phi2 - phi) < 1e-5f) return Quaternion.identity;
        var to = flat.normalized * (Mathf.Cos(phi2) * len) + up * (Mathf.Sin(phi2) * len);
        return Quaternion.FromToRotation(v, to);
    }

    // The glove placed: its hull (gloveBuf, as posed) turned by yaw about the vertical through the shoulder, then pitched until its
    // highest point is GloveTouch under the tiles (`want`, trimmed if another point of the glove rises past them). True when every
    // point of the placed glove is GloveMargin off every fixture; `lift` is what the pitch raises the top point by.
    bool GlovePlaced(Vector3 shoulder, float yaw, int top, float want, out float lift)
    {
        var g = Quaternion.AngleAxis(yaw, up);
        var t = shoulder + g * (gloveBuf[top] - shoulder);
        lift = want;
        var pitch = Quaternion.identity;
        var limit = smoothTile - GloveTouch;
        for (var pass = 0; pass < 3; pass++)
        {
            pitch = GlovePitch(shoulder, t, lift);
            var maxY = float.MinValue;
            for (var k = 0; k < gloveCount; k++) maxY = Mathf.Max(maxY, Vector3.Dot(shoulder + pitch * (g * (gloveBuf[k] - shoulder)), up));
            var over = maxY - limit;
            if (over <= .0005f) break;
            lift -= over;
        }
        for (var k = 0; k < gloveCount; k++)
        {
            var w = transform.TransformPoint(shoulder + pitch * (g * (gloveBuf[k] - shoulder)));
            for (var i = 0; i < lampCount; i++)
                if (InsideWeight(w, lamps[i].outer, GloveMargin) > 0f) return false;
        }
        return true;
    }

    // In the Listen key the right glove rests ON a plain ceiling tile (today it stays about 0.10 m under the tiles,
    // over a lens or not). The arm turns about the vertical through its shoulder by the smallest step whose glove, turned AND
    // lifted, is GloveMargin off every fixture (none within GloveMaxYaw: it stays where it is and is not lifted), then pitches at
    // the shoulder until the glove's highest point is GloveTouch under the tiles. The lift waits for the turn and comes in with the
    // cube of the Listen key's weight (the turn with the weight), so the glove never rises through a fixture on its way.
    void GloveRule(float dt, float weight)
    {
        var live = weight > 0f && gloveCount > 0 && subArmR != null && subArmR.Length > 0;
        var liftGoal = 0f;
        var clear = false;
        if (live)
        {
            var shoulder = P[subArmR[0]];
            var top = GloveHull();
            var want = Mathf.Clamp(smoothTile - GloveTouch - Vector3.Dot(gloveBuf[top], up), -.05f, GloveMaxLift);
            float l;
            // the last goal holds while it stays clear; every GloveSearchTicks (or when it fails) the smallest clear turn is sought
            if (--gloveSearch > 0 && GlovePlaced(shoulder, gloveGoal, top, want, out l)) { liftGoal = l; clear = true; }
            else
            {
                // outward first (the hand moves aside, away from the body's midline), inward at most GloveMaxYawIn (further in,
                // the forearm would cross the face)
                gloveSearch = GloveSearchTicks;
                var outward = Vector3.Dot(Quaternion.AngleAxis(10f, up) * forward, -left) > 0f ? 1f : -1f;
                for (var s = 0f; s <= GloveMaxYaw + .01f && !clear; s += GloveYawStep)
                {
                    if (GlovePlaced(shoulder, outward * s, top, want, out l)) { gloveGoal = outward * s; liftGoal = l; clear = true; }
                    else if (s > 0f && s <= GloveMaxYawIn + .01f && GlovePlaced(shoulder, -outward * s, top, want, out l)) { gloveGoal = -outward * s; liftGoal = l; clear = true; }
                }
            }
        }
        else { gloveGoal = 0f; gloveSearch = 0; }
        gloveYaw = dt > 0f ? Mathf.Lerp(gloveYaw, gloveGoal, 1f - Mathf.Exp(-dt / .15f)) : gloveGoal;
        var settle = 1f - Smooth(1.5f, 6f, Mathf.Abs(gloveYaw - gloveGoal));
        var liftTarget = liftGoal * settle;
        gloveLift = dt > 0f ? Mathf.Lerp(gloveLift, liftTarget, 1f - Mathf.Exp(-dt / (liftTarget < gloveLift ? .05f : .12f))) : liftTarget;
        // never past the tiles: liftGoal is the exact lift to them for the pose as it is now (the smoothing never lags above it)
        if (clear) gloveLift = Mathf.Min(gloveLift, liftGoal);
        if (!live) return;
        var a = gloveYaw * weight;
        if (Mathf.Abs(a) > .01f) RotateArmAtShoulder(subArmR, Quaternion.AngleAxis(a, up));
        var lift = gloveLift * weight * weight * weight;
        if (Mathf.Abs(lift) < 1e-4f) return;
        // the pitch for the glove as turned now, through its highest point (the same point the placement measured)
        var at = GloveHull();
        var pitch = GlovePitch(P[subArmR[0]], gloveBuf[at], lift);
        if (pitch != Quaternion.identity) RotateArmAtShoulder(subArmR, pitch);
    }

    // The share of its Light the lamp lamps[i] carries: its lens area over the lens area of every lamp in the buffer under the same
    // Light (Q2's pair: both L11 lie within 1.5 m of a body pressed under either, inside the query's 2.2 m reach). 1 alone.
    float LightShare(int i)
    {
        var light = lamps[i].light;
        var own = lamps[i].lens.width * lamps[i].lens.height;
        if (light == null || own <= 0f) return 1f;
        var all = 0f;
        for (var k = 0; k < lampCount; k++)
            if (ReferenceEquals(lamps[k].light, light)) all += lamps[k].lens.width * lamps[k].lens.height;
        return all > own ? own / all : 1f;
    }

    // The contact: the lamp's light on the body's top, and the floor shade under it. The light is a spot ContactHeight over the lens centre
    // with the lens as its aperture cookie (a near-field stand-in for the lens's area: its fall-off over the shrug and hood is
    // soft; the ceiling, the lens and the frame, which face down, take none of it, and the return walls sit outside the
    // aperture), aimed down, at the lamp's own colour and ContactGain of its intensity as the map drives it (flicker, dim, dead,
    // warning, blackout, the player's light radius), times how far the top is under the lens. The shade darkens the floor under
    // the body by the share of that lamp's light the body takes. The lamp itself never changes (10_plan.md records Red's
    // staged-warning decision: lamps never change where the Relay is). WebGL: the shade only (its tier keeps the Chase light alone).
    void Contact(float pinW)
    {
        var best = -1;
        var bestW = 0f;
        var cover = 0f;
        var topW = Vector3.zero;
        if (LampRules && lampCount > 0 && gloveFrom > 0)
        {
            // the true top's vertex (SkinNeed, after the pin)
            topW = transform.TransformPoint(skinTopPos);
            for (var i = 0; i < lampCount; i++)
            {
                var l = lamps[i].light;
                if (lamps[i].shape == FrontRoomsTrofferKit.LampShape.Pendant || l == null || !l.isActiveAndEnabled || l.intensity <= 0f) continue;
                var gap = lamps[i].bottom - topW.y;
                var c = InsideWeight(topW, lamps[i].lens, ContactSoft) * (1f - Smooth(.02f, ContactGap, gap)) * pinW;
                if (c * l.intensity > bestW) { bestW = c * l.intensity; best = i; cover = c; }
            }
        }
        contactLevel = 0f;
        shadeLevel = 0f;
        if (best >= 0)
        {
            var lamp = lamps[best];
            // Q2 (A111): one Light stands for both L11 of a cell. The contact is the near field of the lens the top presses under:
            // an L11 at the same drive is as bright as an L03 and its aperture cookie is already its own size, so the contact keeps
            // the Light's full level. The floor shade is the body blocking that lens: its share of the Light, by lens area among the
            // lenses that share it (a pair: half each; L03, a lamp alone: all of it).
            var share = LightShare(best);
            contactLevel = ContactGain * lamp.light.intensity * cover;
            shadeLevel = ShadeStrength * cover * share * Mathf.Clamp01(lamp.light.intensity / 5f);
#if UNITY_WEBGL && !UNITY_EDITOR
            contactLevel = 0f;
#endif
            if (contactLight != null && contactLevel > 0f)
            {
                // the light stands ContactHeight over the lens centre (a near-field stand-in for the lens's area), its cookie the lens
                // as the light sees it at the body's top: light lands only where the lens could light the body, never on the
                // fixture's return walls (they sit just outside the aperture) or on the tiles round it
                var o = lamp.lens;
                var longZ = o.height >= o.width;
                var depth = ContactHeight + Mathf.Max(0f, lamp.ceiling - lamp.bottom) + SkinClear;
                var fx = (longZ ? o.width : o.height) * .5f / depth;
                var fy = (longZ ? o.height : o.width) * .5f / depth;
                var t = Mathf.Sqrt(fx * fx + fy * fy) * 1.04f;
                var at = new Vector3(o.center.x, lamp.ceiling + ContactHeight, o.center.y);
                contactLight.transform.SetPositionAndRotation(at, Quaternion.LookRotation(Vector3.down, longZ ? Vector3.forward : Vector3.right));
                var angle = 2f * Mathf.Atan(t) * Mathf.Rad2Deg;
                if (Mathf.Abs(contactLight.spotAngle - angle) > .01f) { contactLight.spotAngle = angle; contactLight.innerSpotAngle = angle - 1f; }
                var cookie = ApertureCookie(fx / t, fy / t);
                if (contactLight.cookie != cookie) contactLight.cookie = cookie;
                contactLight.color = lamp.light.color;
                contactLight.intensity = contactLevel;
                contactLight.range = depth + ContactReach;
            }
            if (shade != null)
            {
                var c = new Vector3(lamp.lens.center.x, transform.position.y + .006f, lamp.lens.center.y);
                c = Vector3.Lerp(new Vector3(transform.position.x, c.y, transform.position.z), c, .35f);
                shade.transform.SetPositionAndRotation(c, Quaternion.Euler(0f, transform.eulerAngles.y, 0f));
                shade.transform.localScale = new Vector3(ShadeHalfX * 2f, 1f, ShadeHalfZ * 2f);
                shadeBlock.SetColor(BaseColorId, new Color(0f, 0f, 0f, shadeLevel));
                shade.SetPropertyBlock(shadeBlock);
            }
        }
        if (contactLight != null && contactLight.enabled != (contactLevel > 0f)) contactLight.enabled = contactLevel > 0f;
        if (shade != null && shade.enabled != (shadeLevel > .001f)) shade.enabled = shadeLevel > .001f;
    }

    // The aperture cookie: a rectangle of half-extents fx, fy (fractions of the cone's tangent square), soft just inside its edge.
    static readonly Dictionary<int, Texture2D> apertureCookies = new Dictionary<int, Texture2D>();

    static Texture2D ApertureCookie(float fx, float fy)
    {
        var key = Mathf.RoundToInt(fx * 200f) * 1000 + Mathf.RoundToInt(fy * 200f);
        Texture2D tex;
        if (apertureCookies.TryGetValue(key, out tex) && tex != null) return tex;
        const int n = 128;
        tex = new Texture2D(n, n, TextureFormat.RGBA32, false, true) { name = "Relay lamp contact aperture", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.DontSave };
        var px = new Color32[n * n];
        for (var j = 0; j < n; j++)
        for (var i = 0; i < n; i++)
        {
            var x = Mathf.Abs((i + .5f) / n * 2f - 1f);
            var y = Mathf.Abs((j + .5f) / n * 2f - 1f);
            var v = (1f - Smooth(fx * .86f, fx * .99f, x)) * (1f - Smooth(fy * .93f, fy * .995f, y));
            var b = (byte)Mathf.RoundToInt(255f * v);
            px[i + j * n] = new Color32(b, b, b, b);
        }
        tex.SetPixels32(px);
        tex.Apply(false, true);
        apertureCookies[key] = tex;
        return tex;
    }

    void SetUpContact()
    {
        if (contactLight == null)
        {
            var go = new GameObject("lamp contact light");
            go.hideFlags = gameObject.hideFlags;
            go.transform.SetParent(transform, false);
            contactLight = go.AddComponent<Light>();
            // 技术美术调研 row 16, option D (Red 2026-11-04 14:14, "按推荐"): soft-shadow filter Low set explicitly.
            UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(contactLight).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;
            contactLight.type = LightType.Spot;
            contactLight.spotAngle = 120f;
            contactLight.innerSpotAngle = 60f;
            contactLight.shadows = LightShadows.None;
            contactLight.renderMode = LightRenderMode.ForcePixel;
            contactLight.enabled = false;
        }
        if (shade == null)
        {
            var soil = Resources.Load<Material>("Props/Troffer/Materials/Troffer_L03_Soil");
            if (soil == null) return;
            if (shadeTexture == null)
            {
                const int n = 64;
                shadeTexture = new Texture2D(n, n, TextureFormat.RGBA32, false, true) { name = "Relay lamp shade", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.DontSave };
                var px = new Color32[n * n];
                for (var y = 0; y < n; y++)
                for (var x = 0; x < n; x++)
                {
                    var u = (x + .5f) / n * 2f - 1f;
                    var v = (y + .5f) / n * 2f - 1f;
                    var r = Mathf.Sqrt(u * u + v * v);
                    var a = 1f - Smooth(.15f, 1f, r);
                    px[x + y * n] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(255f * a * a));
                }
                shadeTexture.SetPixels32(px);
                shadeTexture.Apply(false, true);
            }
            if (shadeMesh == null)
            {
                shadeMesh = new Mesh { name = "Relay lamp shade", hideFlags = HideFlags.DontSave };
                shadeMesh.vertices = new[] { new Vector3(-.5f, 0f, -.5f), new Vector3(.5f, 0f, -.5f), new Vector3(.5f, 0f, .5f), new Vector3(-.5f, 0f, .5f) };
                shadeMesh.uv = new[] { new Vector2(0f, 0f), new Vector2(1f, 0f), new Vector2(1f, 1f), new Vector2(0f, 1f) };
                shadeMesh.triangles = new[] { 0, 2, 1, 0, 3, 2 };
                shadeMesh.normals = new[] { Vector3.up, Vector3.up, Vector3.up, Vector3.up };
                shadeMesh.bounds = new Bounds(Vector3.zero, new Vector3(1f, .1f, 1f));
            }
            var go = new GameObject("lamp floor shade");
            go.hideFlags = gameObject.hideFlags;
            go.transform.SetParent(transform, false);
            go.AddComponent<MeshFilter>().sharedMesh = shadeMesh;
            shade = go.AddComponent<MeshRenderer>();
            var mat = new Material(soil) { name = "Relay lamp shade", hideFlags = HideFlags.DontSave };
            mat.SetTexture("_BaseMap", shadeTexture);
            mat.SetColor(BaseColorId, new Color(0f, 0f, 0f, 0f));
            shade.sharedMaterial = mat;
            shade.shadowCastingMode = ShadowCastingMode.Off;
            shade.receiveShadows = false;
            shade.enabled = false;
            shadeBlock = new MaterialPropertyBlock();
        }
    }

    // head
    float headYaw, headYawTarget, latchTimer, snapFrom, snapT = 1f;
    int latchCount;
    float clearance, catchW, lensFacing;
    Transform viewer;
    float viewerRefresh;
#if FRONTROOMS_RELAY_V2
    // ---- Relay v2's picture (production_b/20_build.md "relay_rig_v2"; RELAY 8; C37). All SP.
    /// <summary>The neck's limit, degrees off the body (the map's HeadLimitDegrees; 0.35 of it at neck_03, the rest at the head).</summary>
    public const float HeadLimitDegrees = 70f;
    /// <summary>The tracked head: smoothing while it walks and in a hold, and its top speed (degrees per second).</summary>
    public const float WalkTrackSeconds = .12f, HoldTrackSeconds = .07f, HeadTopSpeed = 260f;
    /// <summary>The square-up comes in with the freeze and goes out with the strike; the "almost" stop is this share of it.</summary>
    public const float SquareInSeconds = .2f, SquareOutSeconds = .22f, AlmostShare = .35f;
    /// <summary>A freeze ends the arm swing this fast; the glove leaves a ceiling tile this fast in the lock-on (never in "almost").</summary>
    public const float FreezeSeconds = .12f, GloveDownSeconds = .28f;
    /// <summary>The pose, degrees. The hood comes up off its bowed read (the neck, then the head) to the height of the look point, never
    /// past HoodLiftMax or below it (Tall's hood is already level); the back straightens over spine_02, the arms come off the thighs.
    /// The freeze takes all but HoodBeatShare of the lift; that share and BeatBackLift come over the longest hold (C37's 1.7 s).</summary>
    public const float HoodLiftMax = 24f, HoodBeatShare = .2f, BackLift = 4f, BeatBackLift = 1.5f, ArmsOut = 8f, BeatSeconds = 1.7f;
    /// <summary>A planted foot steps when the body has turned this far over it; the step's seconds and lift; planted feet give back to the gait in this long.</summary>
    public const float PlantTurnDegrees = 50f, PlantStepSeconds = .16f, PlantStepLift = .05f, PlantOutSeconds = .22f;

    FrontRoomsRelayRig.HoldKind hold, holdNow;
    int[] subSpine2;
    float squareW, beatTime, headYawVelocity;
    bool planted, feetKnown;
    float plantW;
    readonly Vector3[] footWorld = new Vector3[2];
    readonly Vector3[] plantWorld = new Vector3[2];
    readonly Vector3[] plantFrom = new Vector3[2];
    readonly float[] plantYaw = new float[2];
    readonly float[] plantT = { 1f, 1f };

    /// <summary>Set by the rig before each Tick (FrontRoomsRelayRig.HoldNow). Counts only in IdleListen.</summary>
    public void SetHold(FrontRoomsRelayRig.HoldKind kind) => hold = kind;
    /// <summary>The square-up's weight after the last Tick: 0, AlmostShare in the "almost" stop, 1 in the lock-on's hold.</summary>
    public float SquareWeight => squareW;
    /// <summary>The steps planted feet took under a turn (tests).</summary>
    public int PlantSteps { get; private set; }
#endif

    // outputs
    public bool PressesCeiling { get; private set; }
    public float LensLevel => lens.Level;
    public FrontRoomsRelayLens Lens => lens;
    public float SmoothedCeiling => smoothHeight;
    public float DoorWeight => doorW;
    public float ListenWeight => listenW;
    public float DoorPhaseS => doorS;
    /// <summary>BreakDoor's leaf guard (tools): how far the body stands back (m), the leaf found ahead of the feet (m, -1 none) and
    /// the body's front lead over its feet before the guard (m).</summary>
    public float BreakBack => breakBack;
    public float BreakLeaf => breakLeaf;
    public float BreakFront => breakFront;
    public float BreakArm => breakArm;
    public float Top { get; private set; }
    public float PinOffset { get; private set; }
    public float Speed => speed;
    public bool Bound => set != null;
    public int TransitionsInWindow => lens.TransitionsInWindow;
    /// <summary>Wall-clock cost of the last Tick in ms (for the budget check; UNDER LOAD numbers compare only relatively).</summary>
    public double LastTickMs { get; private set; }

    Action<int, Vector3> onStep;
    Action<Vector3> onBrush;
    Action<Vector3, float> onSqueeze;
    readonly System.Diagnostics.Stopwatch watch = new System.Diagnostics.Stopwatch();

    // ------------------------------------------------------------------ creation
    /// <summary>The prefab and pose file, or null (the rig then keeps the primitive body).</summary>
    public static GameObject LoadPrefab() => Resources.Load<GameObject>(ResourcePath);

    /// <summary>Instantiates the body under the rig. Null when the asset or its pose file is missing or does not bind.</summary>
    public static FrontRoomsRelayBody Create(Transform rig, bool preview)
    {
        var prefab = LoadPrefab();
        var json = Resources.Load<TextAsset>(PosesPath);
        if (prefab == null || json == null) return null;
        var poses = FrontRoomsRelayPoseSet.Load(json);
        if (poses == null) return null;
        var go = Instantiate(prefab, rig, false);
        go.name = ChildName;
        go.transform.localPosition = Vector3.zero;
        go.transform.localRotation = Quaternion.identity;
        go.transform.localScale = Vector3.one;
        if (preview) SetHideFlags(go, HideFlags.DontSave);
        var body = go.AddComponent<FrontRoomsRelayBody>();
        if (preview) body.hideFlags = HideFlags.DontSave;
        if (!body.Bind(poses))
        {
            if (Application.isPlaying) Destroy(go); else DestroyImmediate(go);
            return null;
        }
        return body;
    }

    static void SetHideFlags(GameObject go, HideFlags flags)
    {
        go.hideFlags = flags;
        foreach (Transform t in go.transform) SetHideFlags(t.gameObject, flags);
    }

    public void SetCallbacks(Action<int, Vector3> step, Action<Vector3> brush, Action<Vector3, float> squeeze)
    {
        onStep = step; onBrush = brush; onSqueeze = squeeze;
    }

    // ------------------------------------------------------------------ bind
    /// <summary>Finds the bones, measures the Blender -> model axis map and converts every key.</summary>
    public bool Bind(FrontRoomsRelayPoseSet poses)
    {
        set = null;
        boneCount = poses.BoneCount;
        bones = new Transform[boneCount];
        var found = new Dictionary<string, Transform>();
        foreach (var t in GetComponentsInChildren<Transform>(true)) if (!found.ContainsKey(t.name)) found[t.name] = t;
        for (var i = 0; i < boneCount; i++)
        {
            if (!found.TryGetValue(poses.BoneNames[i], out bones[i]))
            {
                Debug.LogWarning("[FrontRoomsRelayBody] bone " + poses.BoneNames[i] + " is missing from " + name + "; the primitive Relay stays.");
                return false;
            }
        }
        parent = poses.Parent;
        bindPos = new Vector3[boneCount];
        bindRot = new Quaternion[boneCount];
        var inv = Quaternion.Inverse(transform.rotation);
        for (var i = 0; i < boneCount; i++)
        {
            bindPos[i] = transform.InverseTransformPoint(bones[i].position);
            bindRot[i] = inv * bones[i].rotation;
        }
        if (!poses.MeasureAxes(bindPos, out var axes, out modelScale, out var origin, out var residual))
        {
            if (LogBindDetail)
                for (var i = 0; i < boneCount; i++)
                    Debug.Log("[FrontRoomsRelayBody] bind " + poses.BoneNames[i] + " blender " + FrontRoomsRelayPoseSet.V(poses.Data.bones[i].bind).ToString("F3") + " model " + bindPos[i].ToString("F3") + " parent " + (bones[i].parent != null ? bones[i].parent.name : "-"));
            Debug.LogWarning("[FrontRoomsRelayBody] the bind heads do not match the pose file (residual " + residual.ToString("0.0000") + " m); the primitive Relay stays.");
            return false;
        }
        up = axes.MultiplyVector(new Vector3(0f, 0f, 1f)).normalized;
        forward = axes.MultiplyVector(new Vector3(0f, -1f, 0f)).normalized;      // the figure faces Blender -Y
        left = axes.MultiplyVector(new Vector3(1f, 0f, 0f)).normalized;          // its left is Blender +X
        if (Vector3.Dot(up, Vector3.up) < .99f || Vector3.Dot(forward, Vector3.forward) < .99f)
            Debug.LogWarning("[FrontRoomsRelayBody] unexpected model axes up " + up + " forward " + forward + " (expected +Y / +Z).");
        keys = poses.Convert(axes, modelScale, origin);
        kStdL = Find("std", 0); kStdF = Find("std", 1);
        kListenL = Find("listen_std", 0); kListenF = Find("listen_std", 1);
        kLowL = Find("low", 0); kLowF = Find("low", 1);
        kTall = Find("tall", 0);
        kDoorIn = Find("door_in", 0); kDoorMid = Find("door_mid", 0); kDoorOut = Find("door_out", 0);
        if (kStdL == null || kLowL == null || kTall == null || kDoorIn == null || kDoorMid == null || kDoorOut == null)
        {
            Debug.LogWarning("[FrontRoomsRelayBody] the pose file lacks a key; the primitive Relay stays.");
            return false;
        }
        if (kStdF == null) kStdF = kStdL;
        if (kListenL == null) kListenL = kStdL;
        if (kListenF == null) kListenF = kListenL == kStdL ? kStdF : kListenL;
        if (kLowF == null) kLowF = kLowL;

        bRoot = poses.IndexOf("root"); bPelvis = poses.IndexOf("pelvis"); bChest = poses.IndexOf("chest"); bShrug = poses.IndexOf("shrug");
        bNeck1 = poses.IndexOf("neck_01"); bNeck2 = poses.IndexOf("neck_02"); bNeck3 = poses.IndexOf("neck_03"); bHead = poses.IndexOf("head");
        bThighL = poses.IndexOf("thigh_L"); bShinL = poses.IndexOf("shin_L"); bFootL = poses.IndexOf("foot_L"); bToeL = poses.IndexOf("toe_L");
        bThighR = poses.IndexOf("thigh_R"); bShinR = poses.IndexOf("shin_R"); bFootR = poses.IndexOf("foot_R"); bToeR = poses.IndexOf("toe_R");
        bArmL = poses.IndexOf("upperarm_L"); bArmR = poses.IndexOf("upperarm_R"); bHandR = poses.IndexOf("hand_R"); bHandL = poses.IndexOf("hand_L"); bFingersR = poses.IndexOf("fingers_R");
        bForeL = poses.IndexOf("forearm_L"); bForeR = poses.IndexOf("forearm_R"); bFingersL = poses.IndexOf("fingers_L");
        if (bRoot < 0 || bPelvis < 0 || bHead < 0 || bThighL < 0 || bThighR < 0 || bFootL < 0 || bFootR < 0 || bArmL < 0 || bArmR < 0 || bNeck2 < 0 || bNeck3 < 0)
        {
            Debug.LogWarning("[FrontRoomsRelayBody] the armature lacks a required bone; the primitive Relay stays.");
            return false;
        }
        subPelvis = Subtree(bPelvis); subNeck2 = Subtree(bNeck2); subNeck3 = Subtree(bNeck3); subHead = Subtree(bHead);
        subArmL = Subtree(bArmL); subArmR = Subtree(bArmR); subChest = Subtree(bChest);
        subForeL = bForeL >= 0 ? Subtree(bForeL) : null; subForeR = bForeR >= 0 ? Subtree(bForeR) : null;
#if FRONTROOMS_RELAY_V2
        var spine2 = poses.IndexOf("spine_02");
        subSpine2 = spine2 >= 0 ? Subtree(spine2) : subChest;
#endif
        thighLen = .5f * ((bindPos[bShinL] - bindPos[bThighL]).magnitude + (bindPos[bShinR] - bindPos[bThighR]).magnitude);
        shinLen = .5f * ((bindPos[bFootL] - bindPos[bShinL]).magnitude + (bindPos[bFootR] - bindPos[bShinR]).magnitude);

        set = poses;
        var locs = poses.Data.locators ?? Array.Empty<FrontRoomsRelayPoseSet.LocatorData>();
        var tops = new List<Locator>();
        foreach (var l in locs)
        {
            var b = poses.IndexOf(l.bone);
            if (b < 0) continue;
            var loc = new Locator
            {
                bone = b,
                offset = modelScale * axes.MultiplyVector(FrontRoomsRelayPoseSet.V(l.pos) - FrontRoomsRelayPoseSet.V(poses.Data.bones[b].bind)),
                dir = axes.MultiplyVector(FrontRoomsRelayPoseSet.V(l.dir)).normalized
            };
            switch (l.name)
            {
                case "lens": locLens = loc; break;
                case "hood_front_top": locHoodTop = loc; break;
                case "hood_front_low": locHoodLow = loc; break;
                case "hood_centre": locHoodCentre = loc; break;
                case "ball_L": locBallL = loc; break;
                case "ball_R": locBallR = loc; break;
                case "shoulder_R": locShoulderR = loc; break;
                case "hips": locHips = loc; break;
                default: if (l.name.StartsWith("top_", StringComparison.Ordinal)) tops.Add(loc); break;
            }
        }
        // the shrug and hood tops always count
        tops.Add(new Locator { bone = bShrug >= 0 ? bShrug : bChest, offset = Vector3.zero, dir = up });
        topMarkers = tops.ToArray();

        D = new Quaternion[boneCount]; O = new Vector3[boneCount]; P = new Vector3[boneCount]; R = new Quaternion[boneCount];
        savedP = new Vector3[boneCount]; savedD = new Quaternion[boneCount]; savedR = new Quaternion[boneCount];
        if (!Bodies.Contains(this)) Bodies.Add(this);   // the chairs feel its legs (edit mode calls no OnEnable on this script)
        SetUpRenderers();
        BuildSkin(poses);
        initialised = false;
        lastLensLevel = -1f;
        return true;
    }

    FrontRoomsRelayPoseSet.Key Find(string keyName, int face)
    {
        foreach (var k in keys) if (k.name == keyName && k.faceLift == face) return k;
        return null;
    }

    int[] Subtree(int root)
    {
        var list = new List<int> { root };
        for (var i = 0; i < boneCount; i++)
        {
            var p = parent[i];
            while (p >= 0) { if (p == root) { list.Add(i); break; } p = parent[p]; }
        }
        return list.ToArray();
    }

    void SetUpRenderers()
    {
        renderers = GetComponentsInChildren<SkinnedMeshRenderer>(true);
        lensSlot = new bool[renderers.Length];
        if (block == null) block = new MaterialPropertyBlock();
        lodGroup = GetComponentInChildren<LODGroup>(true);
        var mats = new Material[Slots.Length];
        for (var i = 0; i < Slots.Length; i++) mats[i] = FrontRoomsSurfaces.TryGet(Slots[i]);
        // the pose bounds: x +-1.0, y 0-3.4, z +-1.2 (plan section 4), widened for the 80 deg door yaw and the reach
        var corners = new Vector3[8];
        var k = 0;
        for (var ix = 0; ix < 2; ix++) for (var iy = 0; iy < 2; iy++) for (var iz = 0; iz < 2; iz++)
            corners[k++] = new Vector3(ix == 0 ? -1.35f : 1.35f, iy == 0 ? -.05f : 3.5f, iz == 0 ? -1.35f : 1.45f);
        for (var ri = 0; ri < renderers.Length; ri++)
        {
            var r = renderers[ri];
            var shared = r.sharedMaterials;
            lensSlot[ri] = shared.Length > LensMaterialIndex;
            for (var s = 0; s < shared.Length && s < mats.Length; s++)
                if (mats[s] != null && (shared[s] == null || shared[s].name.StartsWith(Slots[s], StringComparison.Ordinal) || shared[s].shader == null || shared[s].shader.name != "FrontRooms/Surface")) shared[s] = mats[s];
            r.sharedMaterials = shared;
            r.updateWhenOffscreen = false;
            r.skinnedMotionVectors = true;
            var space = r.rootBone != null ? r.rootBone : r.transform;
            var b = new Bounds(space.InverseTransformPoint(transform.TransformPoint(corners[0])), Vector3.zero);
            for (var c = 1; c < 8; c++) b.Encapsulate(space.InverseTransformPoint(transform.TransformPoint(corners[c])));
            r.localBounds = b;
            var lod2 = r.name.EndsWith("_LOD2", StringComparison.Ordinal);
            r.shadowCastingMode = lod2 ? ShadowCastingMode.Off : ShadowCastingMode.On;
        }
#if UNITY_WEBGL && !UNITY_EDITOR
        // WebGL tier (production_b section 4): LOD1 at most, so no LOD0 skinning; Mac / Windows untouched.
        if (lodGroup != null)
        {
            var lods = lodGroup.GetLODs();
            if (lods.Length >= 3)
            {
                foreach (var r0 in lods[0].renderers) if (r0 != null) r0.enabled = false;
                lodGroup.SetLODs(new[] { new LOD(lods[1].screenRelativeTransitionHeight, lods[1].renderers), new LOD(0f, lods[2].renderers) });
            }
        }
#endif
        if (lodGroup != null)
        {
            // never culled: a lit lens at 30 m must still draw (darkness is never cover)
            var lods = lodGroup.GetLODs();
            if (lods.Length > 0 && lods[lods.Length - 1].screenRelativeTransitionHeight > 0f)
            {
                lods[lods.Length - 1].screenRelativeTransitionHeight = 0f;
                lodGroup.SetLODs(lods);
            }
        }
        if (lensLight == null)
        {
            var lightGo = new GameObject("lens light");
            lightGo.hideFlags = gameObject.hideFlags;
            lightGo.transform.SetParent(transform, false);
            lensLight = lightGo.AddComponent<Light>();
            UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(lensLight).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;   // row 16 option D
            lensLight.type = LightType.Spot;
            lensLight.spotAngle = 140f;
            lensLight.innerSpotAngle = 70f;
            // No shadow: the number of shadowed lights is Red's. Nothing but its range then stops it at a wall, so the lens keeps
            // it inside its own reach: 1.0 m in Walk, off while breaking a door (Lighting's V6 / W10, 20_light_leaks.md 4.3;
            // FrontRoomsRelayLens.WalkLightRange and LightAllowed). Run keeps 3 m.
            lensLight.shadows = LightShadows.None;
            lensLight.color = FrontRoomsRelayLens.LightColour;
            lensLight.renderMode = LightRenderMode.ForcePixel;
            lensLight.enabled = false;
        }
        SetUpContact();
    }

    /// <summary>Re-activation or a relay jump: gait, contacts, door latch and lens reset; the Listen pose with the lens on standby.</summary>
    public void ResetArrival(float ceiling)
    {
        initialised = true;
        lastWorldPos = transform.position;
        speed = 0f;
        velocityDir = transform.forward;
        smoothHeight = ceiling;
        listenW = 1f;
        crossing = false; crossingSign = 0; lastSqueeze = 0f; peakSqueeze = 0f; doorS = -10f; doorW = 0f; probeDist = -1f; probeAge = 10f;
        squeezeRaised = false; squeezeContact = false;
        phase = 0f; gaitW = 0f; gaitLocked = false; stance[0] = stance[1] = true;
        lastFootPhase[0] = 0f; lastFootPhase[1] = .5f;
        headYaw = headYawTarget = 0f; latchTimer = 0f; snapT = 1f; latchCount = 0;
        brushCooldown = 0f; brushArmed = false;
        gloveYaw = 0f; gloveLift = 0f; gloveGoal = 0f; gloveSearch = 0; foldDrop = 0f;
        EndShove(); standOff = 0f; walkBack = 0f; tuckNow[0] = tuckNow[1] = 0f; tuckTurn[0] = tuckTurn[1] = Quaternion.identity;
        armReach[0] = armReach[1] = 1f; camTurned[0] = camTurned[1] = false;
#if FRONTROOMS_RELAY_V2
        squareW = 0f; beatTime = 0f; headYawVelocity = 0f; planted = false; plantW = 0f; feetKnown = false;
        plantT[0] = plantT[1] = 1f;
#endif
        lens.Reset();
    }

    /// <summary>Re-activation (the rig's OnEnable): the next Tick is an arrival.</summary>
    public void Rearm() { initialised = false; }

    public void DoorBlow(int blow, int blowCount, bool reduceFlashing)
    {
        var final = blow >= blowCount - 1;
        lens.DoorBlow(final, reduceFlashing);
        blowImpulse = 1f;
        finalBlow = final;
    }

    float blowImpulse;
    bool finalBlow;

    // ------------------------------------------------------------------ tick
    public void Tick(float deltaTime, FrontRoomsRelayRig.MotionState state, bool moving, float ceiling, float doorSqueeze, Vector3? listenTarget, float faceLift, bool reduceFlashing)
    {
        if (set == null) return;
        watch.Restart();
        var dt = Mathf.Clamp(deltaTime, 0f, .1f);
        var world = transform.position;
        if (!initialised || (world - lastWorldPos).sqrMagnitude > 9f) ResetArrival(ceiling);
        time += dt;
        var playing = Application.isPlaying || PhysicsInEditMode;

        // ---- measured ground speed (the cadence follows it, not speedScale)
        rootMove = Vector3.zero;
        if (dt > 0f)
        {
            var delta = world - lastWorldPos;
            delta.y = 0f;
            rootMove = delta;
            var v = delta.magnitude / dt;
            speed = Mathf.Lerp(speed, v, 1f - Mathf.Exp(-dt / .12f));
            if (delta.sqrMagnitude > 1e-8f) velocityDir = delta.normalized;
        }
        lastWorldPos = world;
        var walking = moving && speed > .15f;

        // ---- smoothed ceiling and room weights (a deep lamp over the body may fold it lower: 40_ceiling_lamps.md)
        ceiling = LampCeiling(ceiling, dt);
        var tau = ceiling < smoothHeight ? .25f : 1f;
        smoothHeight = dt > 0f ? Mathf.Lerp(smoothHeight, ceiling, 1f - Mathf.Exp(-dt / tau)) : smoothHeight;
        var h = smoothHeight;
        var low = 1f - Smooth(2.4f, 2.9f, h);
        var tall = Smooth(4.0f, 5.2f, h);
        var std = Mathf.Max(0f, 1f - low - tall);
        // 12-19: never the Listen glove on the tile while it pulls someone out
        var listening = (state == FrontRoomsRelayRig.MotionState.IdleListen || state == FrontRoomsRelayRig.MotionState.Search) && pullU < 0f && shoveT < 0f;
#if FRONTROOMS_RELAY_V2
        UpdateHold(dt, state);
        // the glove comes off the tile for the lock-on; the "almost" stop moves nothing but the head, wherever the glove was
        var lockOn = holdNow == FrontRoomsRelayRig.HoldKind.LockOn;
        var almost = holdNow == FrontRoomsRelayRig.HoldKind.Almost;
        listenW = Mathf.MoveTowards(listenW, lockOn ? 0f : almost ? listenW : listening ? 1f : 0f, dt / (lockOn ? GloveDownSeconds : .25f));
#else
        listenW = Mathf.MoveTowards(listenW, listening ? 1f : 0f, dt / .25f);
#endif

        // ---- door phase
        UpdateDoor(dt, doorSqueeze, playing, moving, state == FrontRoomsRelayRig.MotionState.BreakDoor);
        if (stepU >= 0f) StepDoor(dt);   // V6: a window's frame step

        // ---- blend
        var f = Mathf.Clamp01(faceLift);
        slotCount = 0;
        var room = 1f - doorW;
        AddSlot(kLowL, room * low * (1f - f)); AddSlot(kLowF, room * low * f);
        AddSlot(kStdL, room * std * (1f - listenW) * (1f - f)); AddSlot(kStdF, room * std * (1f - listenW) * f);
        AddSlot(kListenL, room * std * listenW * (1f - f)); AddSlot(kListenF, room * std * listenW * f);
        AddSlot(kTall, room * tall);
        if (doorW > 0f)
        {
            FrontRoomsRelayPoseSet.Key a, b;
            float u;
            var sIn = set.Data.door.sIn; var sOut = set.Data.door.sOut;
            if (doorS <= 0f) { a = kDoorIn; b = kDoorMid; u = Smooth(sIn, 0f, doorS); }
            else { a = kDoorMid; b = kDoorOut; u = Smooth(0f, sOut, doorS); }
            AddSlot(a, doorW * (1f - u)); AddSlot(b, doorW * u);
        }
        Blend();
        AnkleLift();

        // ---- additive layers (model-space rotations of whole subtrees at their root joint)
        var run = state == FrontRoomsRelayRig.MotionState.Run;
#if FRONTROOMS_RELAY_V2
        gaitW = Mathf.MoveTowards(gaitW, walking ? 1f : 0f, dt / (lockOn || almost ? FreezeSeconds : .3f));
#else
        gaitW = Mathf.MoveTowards(gaitW, walking ? 1f : 0f, dt / .3f);
#endif
        var stepLen = StepLength(low, std, tall, run);
        var amp = gaitW * (1f - .7f * doorW) * (run ? 1.6f : 1f);
        var swing = Mathf.Sin(phase * 2f * Mathf.PI);
        if (amp > 0f)
        {
            RotateSubtree(subArmL, Quaternion.AngleAxis(-swing * 13f * amp, left));
            RotateSubtree(subArmR, Quaternion.AngleAxis(swing * 13f * amp, left));
            if (bChest >= 0) RotateSubtree(subChest, Quaternion.AngleAxis(swing * 3f * amp, up));
        }
        blowImpulse = Mathf.Max(0f, blowImpulse - dt * (finalBlow ? 2.2f : 4f));
        if (state == FrontRoomsRelayRig.MotionState.BreakDoor)
        {
            // the forearm-and-fist hammer on the leaf's upper panel; the same on every blow (02 section 2.6)
            var raise = 62f - 46f * blowImpulse;
            RotateSubtree(subArmR, Quaternion.AngleAxis(raise, left));
            if (bChest >= 0) RotateSubtree(subChest, Quaternion.AngleAxis(blowImpulse * (finalBlow ? 22f : 14f), left));
        }
        if (state == FrontRoomsRelayRig.MotionState.Stagger)
        {
            var jerk = Mathf.Sin(time * 16f) * 9f;
            RotateSubtree(subHead, Quaternion.AngleAxis(jerk, up) * Quaternion.AngleAxis(Mathf.Sin(time * 13f) * 6f, forward));
            RotateSubtree(subArmL, Quaternion.AngleAxis(Mathf.Sin(time * 7f) * 8f, forward));
            RotateSubtree(subArmR, Quaternion.AngleAxis(-Mathf.Sin(time * 6f) * 8f, forward));
        }
        PullLayer(dt);                   // 12-19: the pull-out (nothing while pullU < 0 and its weight is out)
        if (stepU >= 0f) StepLayers();   // V6: a window's frame step
#if FRONTROOMS_RELAY_V2
        SquareUp();
#endif
        UpdateViewer();
        UpdateHead(dt, state, listenTarget, reduceFlashing);

        // ---- forward kinematics, then the ceiling pin
        Forward();
        var topBefore = MeasureTop();
        var pinW = Smooth(.4f, .6f, low + std) * (1f - doorW);
        var pinWant = (h - .02f) - topBefore;
        var pinLow = -.12f;
        if (LampRules)
        {
            // the mesh's true top SkinClear under the tile or a lamp's frame; under a deep fixture the knees take what the low
            // key cannot (the room pose is already folded to it)
            pinWant = Mathf.Min(pinWant, SkinNeed(h));
            pinLow -= PinExtra + Mathf.Max(0f, 2.4f - h);
        }
        var pin = Mathf.Clamp(pinWant, pinLow, .02f) * pinW;
        PinOffset = pin;
        if (pin != 0f) ShiftSubtree(subPelvis, up * pin);
        Top = topBefore + pin;
        if (LampRules) skinTopModel += pin;
        PressesCeiling = pinW >= .5f && (h - Top) <= .05f;
        // V6: the duck under a window's head (the knees take it in Legs, as they take the pin)
        stepDrop = stepU >= 0f ? -StepDuck * StepArc(stepU) : 0f;
        if (stepDrop != 0f) ShiftSubtree(subPelvis, up * stepDrop);
        // the Listen glove on a plain tile
        if (LampRules) GloveRule(dt, listenW * std * room * pinW);
        Wpm = Mathf.Max(1e-3f, transform.lossyScale.y);
        shellWalls = playing && (pullW > 0f || catchW > 0f || state == FrontRoomsRelayRig.MotionState.IdleListen);
        PullAim();   // 12-19: the crouch and both hands (after the pose and the pin, before the legs)
        ShoveLayer(dt, state);   // the chairs: the boot sweeps a chair in the way aside (during the look)

        // ---- the catch: the reveal and the reach (Run or Listen, camera within 1.5 m of the head)
        Catch(state);

        // ---- clip pass 12-19: the body stands back from what is ahead (before the legs, which step with it), the arms come off
        // colliders, then every vertex off the camera (the arms turn away, the head chain is pushed away)
        WalkGuard(dt, state, playing);
        ArmWorldGuard(dt, playing && state != FrontRoomsRelayRig.MotionState.BreakDoor);
        CameraGuard(state);
        ReachRoom(dt, state, playing);

        // ---- gait: foot locking and leg IK
        Legs(dt, walking, stepLen, run);
        // ---- BreakDoor: the leaf guard (the whole body stands back from the shut leaf it hammers)
        BreakGuard(dt, state, playing);
        // ---- clip pass: what the arms and the head could not clear, the whole body gives way (after the legs, on the final pose)
        StandOff(dt, state, playing);

        // ---- write the bones
        var rootRot = transform.rotation;
        for (var i = 0; i < boneCount; i++)
            bones[i].SetPositionAndRotation(transform.TransformPoint(P[i]), rootRot * R[i]);
        Contact(pinW);

        // ---- lens and light
#if UNITY_WEBGL && !UNITY_EDITOR
        lens.AllowWalkLight = false;   // WebGL tier: the Chase light only
#endif
        lens.Tick(dt, state, reduceFlashing);
        ApplyLens();

        // ---- contacts
        Contacts(dt, moving, doorSqueeze, playing, state);
        lastState = state;
        watch.Stop();
        LastTickMs = watch.Elapsed.TotalMilliseconds;
    }

    static float Smooth(float a, float b, float x)
    {
        if (Mathf.Approximately(a, b)) return x >= b ? 1f : 0f;
        var t = Mathf.Clamp01((x - a) / (b - a));
        return t * t * (3f - 2f * t);
    }

    float StepLength(float low, float std, float tall, bool run)
    {
        var g = set.Data.gait;
        return run ? low * g.stepLowRun + std * g.stepStdRun + tall * g.stepTallRun
                   : low * g.stepLow + std * g.stepStd + tall * g.stepTall;
    }

    void AddSlot(FrontRoomsRelayPoseSet.Key k, float w)
    {
        if (k == null || w <= 1e-5f || slotCount >= slotKey.Length) return;
        for (var i = 0; i < slotCount; i++) if (slotKey[i] == k) { slotW[i] += w; return; }
        slotKey[slotCount] = k;
        slotW[slotCount] = w;
        slotCount++;
    }

    void Blend()
    {
        if (slotCount == 0) { AddSlot(kStdL, 1f); }
        var total = 0f;
        var best = 0;
        for (var i = 0; i < slotCount; i++) { total += slotW[i]; if (slotW[i] > slotW[best]) best = i; }
        var inv = total > 0f ? 1f / total : 0f;
        var refKey = slotKey[best];
        for (var b = 0; b < boneCount; b++)
        {
            var r = refKey.delta[b];
            float x = 0f, y = 0f, z = 0f, w = 0f;
            var o = Vector3.zero;
            for (var i = 0; i < slotCount; i++)
            {
                var k = slotKey[i];
                var q = k.delta[b];
                var wi = slotW[i] * inv;
                if (q.x * r.x + q.y * r.y + q.z * r.z + q.w * r.w < 0f) wi = -wi;
                x += q.x * wi; y += q.y * wi; z += q.z * wi; w += q.w * wi;
                o += k.offset[b] * (slotW[i] * inv);
            }
            var m = Mathf.Sqrt(x * x + y * y + z * z + w * w);
            D[b] = m > 1e-6f ? new Quaternion(x / m, y / m, z / m, w / m) : r;
            O[b] = o;
        }
    }

    // How far a mix of keys leaves each ankle off the height the keys themselves have it at (model): mixed thigh and shin turns make a
    // straighter leg than either key's, and the boots sank up to 49 mm into the carpet between the 2.4 m and the 2.9 m pose (the clip
    // probe, 12-19 22:5x; fk: std + low at 0.5). Legs puts them back; the knees take it.
    readonly float[] ankleLift = new float[2];

    void AnkleLift()
    {
        ankleLift[0] = ankleLift[1] = 0f;
        if (slotCount < 2) return;
        var total = 0f;
        for (var i = 0; i < slotCount; i++) total += slotW[i];
        if (total <= 0f) return;
        for (var side = 0; side < 2; side++)
        {
            var foot = side == 0 ? bFootL : bFootR;
            if (foot < 0) continue;
            var keys = 0f;
            for (var i = 0; i < slotCount; i++) keys += Vector3.Dot(KeyPoint(slotKey[i], foot), up) * (slotW[i] / total);
            var mix = Vector3.zero;
            for (var b = foot; b >= 0; b = parent[b]) mix += parent[b] < 0 ? O[b] : D[parent[b]] * O[b];
            ankleLift[side] = keys - Vector3.Dot(mix, up);
        }
    }

    // A bone's head in one key alone (model).
    Vector3 KeyPoint(FrontRoomsRelayPoseSet.Key k, int bone)
    {
        var p = Vector3.zero;
        for (var b = bone; b >= 0; b = parent[b]) p += parent[b] < 0 ? k.offset[b] : k.delta[parent[b]] * k.offset[b];
        return p;
    }

    void RotateSubtree(int[] sub, Quaternion g)
    {
        for (var i = 0; i < sub.Length; i++) D[sub[i]] = g * D[sub[i]];
    }

    void ShiftSubtree(int[] sub, Vector3 by)
    {
        for (var i = 0; i < sub.Length; i++) P[sub[i]] += by;
    }

    void Forward()
    {
        for (var b = 0; b < boneCount; b++)
        {
            var p = parent[b];
            P[b] = p < 0 ? O[b] : P[p] + D[p] * O[b];
            R[b] = D[b] * bindRot[b];
        }
    }

    Vector3 LocatorModel(Locator l) => P[l.bone] + D[l.bone] * l.offset;
    Vector3 LocatorDir(Locator l) => D[l.bone] * l.dir;

    float MeasureTop()
    {
        var top = float.MinValue;
        for (var i = 0; i < topMarkers.Length; i++) top = Mathf.Max(top, Vector3.Dot(LocatorModel(topMarkers[i]), up));
        // the hood shell is the top in the tall pose: its front top point
        top = Mathf.Max(top, Vector3.Dot(LocatorModel(locHoodTop), up));
        return top;
    }

    // ------------------------------------------------------------------ the leaf guard (never through a door's leaf)
    // Red 2026-12-06 13:47:20 (the store's door_break_00): the Relay's arm, hood and torso pass through the still-shut leaf it
    // hammers. The hunter stands 0.45 m off the door line to break a door (FrontRoomsMapHunter, the level line's) while this body's
    // room pose leads its feet by about a metre (the stoop, the hood, the last stride's boot). So:
    //  - a probe looks ahead along the facing (10 Hz, dead-reckoned between probes): at 1.2 and 1.8 m up for a door's leaf (the
    //    map's "Door leaf" collider), in any state; while breaking also at 2.6 m for the wall above the door (its face is the leaf's
    //    plane within a few cm), and any collider counts;
    //  - the whole body stands back until its front (every joint with the flesh round it, the hood's front points and lens with
    //    its shell) keeps LeafClear in front of the leaf: it eases back as it walks up to a shut leaf (StandBackSpeed follows a run)
    //    and in again at StandInSpeed once the leaf is gone (broken, open, swung aside), so it walks through as before;
    //  - while breaking, the front is the most it reached in this break without the hammering arm (it stands back once, not with
    //    each blow), and the hammering arm (the right, 02 section 2.6) swings as before but stops at the leaf: past it, the arm
    //    turns back about the shoulder until the fist's knuckles meet the leaf's face, so each blow lands on the leaf.
    const float LeafClear = .04f, HoodShell = .04f, FistReach = .10f, StandBackMax = 1.4f, StandBackSpeed = 5f, StandInSpeed = 1.2f;
    const string LeafName = "Door leaf";
    float breakBack, breakLeaf = -1f, breakFront, breakArm, breakReach, breakProbe;
    bool[] inArmR;
    bool wasBreaking;
    // Whether a collider is a door's leaf, asked once a collider (its name read once: no allocation per probe after that).
    readonly Dictionary<Collider, bool> leafKnown = new Dictionary<Collider, bool>(16);

    void BreakGuard(float dt, FrontRoomsRelayRig.MotionState state, bool playing)
    {
        var breaking = state == FrontRoomsRelayRig.MotionState.BreakDoor && playing;
        var want = 0f;
        var fwdW = transform.forward;
        fwdW.y = 0f;
        if (playing && fwdW.sqrMagnitude > 1e-6f)
        {
            fwdW.Normalize();
            breakProbe -= dt;
            // the break's end (the leaf bursts open or apart) is probed in its own frame, not up to 0.1 s later
            if (wasBreaking != breaking) breakProbe = 0f;
            wasBreaking = breaking;
            if (breakLeaf > 0f) breakLeaf = Mathf.Max(.01f, breakLeaf - Mathf.Max(0f, Vector3.Dot(rootMove, fwdW)));   // the boots' own move (WalkGuard)
            if (breakProbe <= 0f)
            {
                breakProbe = .1f;
                var o = transform.position;
                breakLeaf = -1f;
                for (var k = 0; k < (breaking ? 3 : 2); k++)
                {
                    var hit = NearestLeaf(o + Vector3.up * (k == 0 ? 1.2f : k == 1 ? 1.8f : 2.6f), fwdW, 1.8f, !breaking);
                    if (hit > 0f && (breakLeaf < 0f || hit < breakLeaf)) breakLeaf = hit;
                }
            }
            if (breakLeaf > 0f)
            {
                if (inArmR == null)
                {
                    inArmR = new bool[boneCount];
                    if (subArmR != null) for (var i = 0; i < subArmR.Length; i++) inArmR[subArmR[i]] = true;
                }
                // the body's front over its feet, in metres along the facing (before any stand-back of this frame)
                var front = Mathf.Max(Lead(LocatorModel(locHoodTop), fwdW), Lead(LocatorModel(locHoodLow), fwdW)) + HoodShell;
                front = Mathf.Max(front, Lead(LocatorModel(locLens), fwdW) + HoodShell);
                var arm = float.MinValue;
                for (var i = 0; i < boneCount; i++)
                {
                    var f = Lead(P[i], fwdW) + FistReach;
                    if (inArmR[i]) arm = Mathf.Max(arm, f); else front = Mathf.Max(front, f);
                }
                breakFront = front;
                if (breaking) breakReach = Mathf.Max(breakReach, front);   // the hammering arm stops at the leaf instead
                else
                {
                    breakReach = 0f;
                    front = Mathf.Max(front, arm);
                }
                want = Mathf.Clamp((breaking ? breakReach : front) - (breakLeaf - LeafClear), 0f, StandBackMax);
            }
            else breakReach = 0f;
        }
        else
        {
            breakLeaf = -1f;
            breakReach = 0f;
            breakProbe = 0f;
            wasBreaking = false;
        }
        if (!breaking || breakLeaf <= 0f) breakArm = 0f;
        breakBack = dt > 0f ? Mathf.MoveTowards(breakBack, want, dt * (want > breakBack ? StandBackSpeed : StandInSpeed)) : want;
        if (breakBack > 0f)
        {
            var shift = transform.InverseTransformVector(-fwdW * breakBack);
            for (var i = 0; i < boneCount; i++) P[i] += shift;
        }
        if (breaking && breakLeaf > 0f && subArmR != null && subArmR.Length > 0 && bArmR >= 0) StopArmAtLeaf(fwdW);
    }

    // The nearest hit ahead: only a door's leaf (leafOnly), or anything but this body (Nearest's rule).
    float NearestLeaf(Vector3 from, Vector3 dir, float length, bool leafOnly)
    {
        if (!leafOnly) return Nearest(from, dir, length);
        var n = Physics.RaycastNonAlloc(from, dir, rayHits, length, ~0, QueryTriggerInteraction.Ignore);
        var best = -1f;
        for (var i = 0; i < n; i++)
        {
            var c = rayHits[i].collider;
            if (c == null) continue;
            if (!leafKnown.TryGetValue(c, out var isLeaf))
            {
                if (leafKnown.Count > 96) leafKnown.Clear();
                isLeaf = c.gameObject.name.StartsWith(LeafName, System.StringComparison.Ordinal);
                leafKnown[c] = isLeaf;
            }
            if (!isLeaf) continue;
            if (best < 0f || rayHits[i].distance < best) best = rayHits[i].distance;
        }
        return best;
    }

    // The hammering arm stops at the leaf: if its front (a joint with the glove round it) is past the leaf's face, the arm turns back
    // about the shoulder (about the body's left axis, the hammer's own) until the front meets the face. Bisection over 0-100 degrees
    // (14 steps, about 0.01 degree), always back down: with the arm near level a small trial turn said up, and it whipped back over the
    // top, through a low ceiling (review 12-20).
    void StopArmAtLeaf(Vector3 fwdW)
    {
        var limit = breakLeaf - LeafClear;
        var armFront = ArmFront(fwdW);
        breakArm = armFront;
        if (armFront <= limit) return;
        var pivot = P[bArmR];
        const float sign = -1f;
        float lo = 0f, hi = 100f;
        if (ArmFrontTurned(fwdW, pivot, sign * hi) > limit) lo = hi;   // cannot reach the face: the full turn
        else
            for (var it = 0; it < 14; it++)
            {
                var mid = .5f * (lo + hi);
                if (ArmFrontTurned(fwdW, pivot, sign * mid) > limit) lo = mid; else hi = mid;
            }
        var q = Quaternion.AngleAxis(sign * (lo == 100f ? lo : hi), left);
        for (var i = 0; i < subArmR.Length; i++)
        {
            var b = subArmR[i];
            P[b] = pivot + q * (P[b] - pivot);
            D[b] = q * D[b];
            R[b] = D[b] * bindRot[b];
        }
        breakArm = ArmFront(fwdW);
    }

    float ArmFront(Vector3 fwdW)
    {
        var f = float.MinValue;
        for (var i = 0; i < subArmR.Length; i++) f = Mathf.Max(f, Lead(P[subArmR[i]], fwdW) + FistReach);
        return f;
    }

    float ArmFrontTurned(Vector3 fwdW, Vector3 pivot, float degrees)
    {
        var q = Quaternion.AngleAxis(degrees, left);
        var f = float.MinValue;
        for (var i = 0; i < subArmR.Length; i++) f = Mathf.Max(f, Lead(pivot + q * (P[subArmR[i]] - pivot), fwdW) + FistReach);
        return f;
    }

    // A model-space point's lead over the feet (the body's origin) along the facing, in world metres.
    float Lead(Vector3 model, Vector3 fwdW) => Vector3.Dot(transform.TransformVector(model), fwdW);

    // ------------------------------------------------------------------ door
    void UpdateDoor(float dt, float d, bool playing, bool moving, bool breaking)
    {
        // BreakDoor: the leaf is shut in front of it, so no squeeze into the doorway (the squeeze leads the hood ~0.9 m into the
        // opening: through the leaf it hammers, Red 12-06 13:47:20); the crossing starts over from the door's own squeeze after.
        if (breaking)
        {
            probeDist = -1f;
            crossing = false;
            crossingSign = 0;
            doorS = -10f;
            doorW = dt > 0f ? Mathf.MoveTowards(doorW, 0f, dt / .12f) : 0f;
            lastSqueeze = d;
            return;
        }
        // The header probe (rig-only). The std hood leads the nav axis by ~0.9 m and the body is 2.86 m tall, so it must be
        // squeezing before the map's DoorSqueeze rises (0.6 m reach), and under every low header, not only doors: the map's
        // doorless arches (1.1-1.8 m wide, top 2.2 m) never raise DoorSqueeze at all. A header is a wall band at 2.3 m that
        // runs past at least one edge of an opening (a ray 0.95 m to the side hits the same plane) over a gap clear at
        // 1.95 m and 1.0 m. A hanging sign, a cubicle or a plain wall is not. Probed at 10 Hz while moving; the distance is
        // dead-reckoned between probes; at the plane a crossing starts and is dead-reckoned through, as after a door.
        probeAge += dt;
        if (probeDist > 0f) probeDist = Mathf.Max(0f, probeDist - Mathf.Max(speed, 0f) * dt);
        if (playing && moving)
        {
            probeTimer -= dt;
            if (probeTimer <= 0f)
            {
                probeTimer = .1f;
                var origin = transform.position;
                var fwd = transform.forward; fwd.y = 0f;
                if (fwd.sqrMagnitude > 1e-6f)
                {
                    fwd.Normalize();
                    var side = Vector3.Cross(Vector3.up, fwd);
                    const float range = 2.3f;
                    var head = Nearest(origin + Vector3.up * 2.3f, fwd, range);
                    if (head > 0f)
                    {
                        var l = Nearest(origin + Vector3.up * 2.3f - side * .95f, fwd, range);
                        var r = Nearest(origin + Vector3.up * 2.3f + side * .95f, fwd, range);
                        var mid = Nearest(origin + Vector3.up * 1.95f, fwd, range);
                        var lo = Nearest(origin + Vector3.up * 1.0f, fwd, range);
                        var band = (l > 0f && Mathf.Abs(l - head) < .3f) || (r > 0f && Mathf.Abs(r - head) < .3f);
                        var open = (mid < 0f || mid > head + .4f) && (lo < 0f || lo > head + .4f);
                        // the hit is the near wall face: the opening's plane is half a wall (0.08 m) further
                        if (band && open) { probeDist = head + .08f; probeAge = 0f; }
                    }
                }
            }
        }
        if (probeAge > .35f && probeDist > .2f) probeDist = -1f;   // turned away: the header is no longer ahead

        var reach = .6f;
        if (d > .02f)
        {
            // a map door: DoorSqueeze is exact (1 on the door line, 0 from 0.6 m) and its change gives the side
            if (!crossing) { crossing = true; crossingSign = -1; peakSqueeze = d; }
            peakSqueeze = Mathf.Max(peakSqueeze, d);
            if (crossingSign < 0 && peakSqueeze > .85f && d < peakSqueeze - .03f) crossingSign = 1;
            doorS = crossingSign * reach * (1f - d);
            probeDist = -1f;
        }
        else if (crossing && crossingSign > 0)
        {
            // past the opening's plane: dead-reckon the distance behind it until the body is clear
            doorS += Mathf.Max(speed, .4f) * dt;
            if (doorS > 1.05f) { crossing = false; crossingSign = 0; doorS = -10f; }
        }
        else if (probeDist >= 0f && probeDist <= .12f && moving)
        {
            // at a header the map does not report (an arch): the crossing starts here
            crossing = true;
            crossingSign = 1;
            doorS = 0f;
            probeDist = -1f;
        }
        else
        {
            crossing = false;
            crossingSign = 0;
            doorS = probeDist > 0f ? -probeDist : Mathf.MoveTowards(doorS, -10f, dt * 3f);
        }
        lastSqueeze = d;
        // the std hood and gloves lead the nav axis by ~0.9 m: the squeeze is fully on 1.1 m before the door line
        var target = doorS <= 0f ? 1f - Smooth(1.10f, 1.60f, -doorS) : 1f - Smooth(.60f, .95f, doorS);
        doorW = dt > 0f ? Mathf.MoveTowards(doorW, target, dt / .12f) : target;
    }

    float Nearest(Vector3 from, Vector3 dir, float length)
    {
        var n = Physics.RaycastNonAlloc(from, dir, rayHits, length, ~0, QueryTriggerInteraction.Ignore);
        var best = -1f;
        for (var i = 0; i < n; i++)
        {
            var c = rayHits[i].collider;
            if (c == null || c is CharacterController || c.transform.IsChildOf(transform.parent != null ? transform.parent : transform)) continue;
            if (best < 0f || rayHits[i].distance < best) best = rayHits[i].distance;
        }
        return best;
    }

    // ------------------------------------------------------------------ head
    void UpdateViewer()
    {
        if (ViewerOverride != null) { viewer = ViewerOverride; return; }
        viewerRefresh -= Time.unscaledDeltaTime;
        if (viewer != null && viewer.gameObject.activeInHierarchy && viewerRefresh > 0f) return;
        viewerRefresh = 1f;
        viewer = null;
        var main = Camera.main;
        if (main != null && main.isActiveAndEnabled && main.targetTexture == null) { viewer = main.transform; return; }
        var bestDepth = float.MinValue;
        var count = Camera.allCamerasCount;
        if (count > cams.Length) cams = new Camera[count];
        count = Camera.GetAllCameras(cams);
        for (var i = 0; i < count; i++)
        {
            var c = cams[i];
            if (c == null || !c.isActiveAndEnabled || c.targetTexture != null) continue;
            if (c.depth > bestDepth) { bestDepth = c.depth; viewer = c.transform; }
        }
    }

    Camera[] cams = new Camera[8];

    void UpdateHead(float dt, FrontRoomsRelayRig.MotionState state, Vector3? listenTarget, bool reduceFlashing)
    {
        var listening = (state == FrontRoomsRelayRig.MotionState.IdleListen || state == FrontRoomsRelayRig.MotionState.Search) && pullU < 0f;
#if FRONTROOMS_RELAY_V2
        // Tracked, not latched: walking (the body keeps its heading) and in a hold, the head follows the hunter's LookPoint.
        // One headYaw through every state, so a change of state never pops it; the map clamps LookYaw from Heading, this clamps
        // it from the body, which lags Heading in a turn. The bearing from the axis is LookYaw itself (the point stands 6 m out).
        var held = holdNow != FrontRoomsRelayRig.HoldKind.None;
        if (listenTarget.HasValue && (held || state == FrontRoomsRelayRig.MotionState.Walk))
        {
            latchTimer = 0f;
            snapT = 1f;
            var aim = transform.InverseTransformPoint(listenTarget.Value);
            // in a doorway the hood stays on the door keys' line (the slab is 0.96 m wide): it comes forward as the squeeze comes on
            var goal = Mathf.Clamp(Mathf.Atan2(aim.x, aim.z) * Mathf.Rad2Deg, -HeadLimitDegrees, HeadLimitDegrees) * (1f - doorW);
            if (dt > 0f) headYaw = Mathf.SmoothDamp(headYaw, goal, ref headYawVelocity, held ? HoldTrackSeconds : WalkTrackSeconds, HeadTopSpeed, dt);
            headYaw = Mathf.Clamp(headYaw, -HeadLimitDegrees, HeadLimitDegrees);
            headYawTarget = headYaw;
        }
        else
#endif
        if (listening)
        {
            // latched: hold 0.4-0.9 s, then snap (0.08 s) to the next 15 deg step toward the noise
            latchTimer -= dt;
            if (latchTimer <= 0f)
            {
                latchCount++;
                latchTimer = .4f + .5f * Hash01(latchCount);
                float yaw;
                if (listenTarget.HasValue)
                {
                    var local = transform.InverseTransformPoint(listenTarget.Value);
                    yaw = Mathf.Clamp(Mathf.Atan2(local.x, local.z) * Mathf.Rad2Deg, -70f, 70f);
                }
                else yaw = (Hash01(latchCount * 7 + 3) - .5f) * 50f;
                yaw = Mathf.Round(yaw / 15f) * 15f;
                if (!Mathf.Approximately(yaw, headYawTarget))
                {
                    snapFrom = headYaw;
                    headYawTarget = yaw;
                    snapT = 0f;
                    lens.SearchSnap(reduceFlashing);
                }
            }
            if (snapT < 1f)
            {
                snapT = Mathf.Min(1f, snapT + dt / .08f);
                headYaw = Mathf.Lerp(snapFrom, headYawTarget, snapT);
            }
        }
        else
        {
            latchTimer = 0f;
            var target = 0f;
            if (state == FrontRoomsRelayRig.MotionState.Run && viewer != null)
            {
                // the head-lock: direction only (never brightness), within +-70 deg
                var local = transform.InverseTransformPoint(viewer.position);
                target = Mathf.Clamp(Mathf.Atan2(local.x, local.z) * Mathf.Rad2Deg, -70f, 70f);
            }
            headYaw = Mathf.MoveTowards(headYaw, target, dt * (state == FrontRoomsRelayRig.MotionState.Run ? 240f : 120f));
            headYawTarget = headYaw;
        }
#if FRONTROOMS_RELAY_V2
        if (!(listenTarget.HasValue && (held || state == FrontRoomsRelayRig.MotionState.Walk))) headYawVelocity = 0f;
        // the hood comes up off its bowed read, under the yaw so it lifts about its own side axis
        var w = SquareShare();
        if (w > 0f && listenTarget.HasValue)
        {
            var from = LocatorDir(locLens);
            var to = transform.InverseTransformPoint(listenTarget.Value) - LocatorModel(locLens);
            var pitchNow = Mathf.Atan2(Vector3.Dot(from, up), new Vector2(from.x, from.z).magnitude) * Mathf.Rad2Deg;
            var pitchGoal = Mathf.Atan2(Vector3.Dot(to, up), new Vector2(to.x, to.z).magnitude) * Mathf.Rad2Deg;
            var share = 1f - HoodBeatShare * (1f - Smooth(SquareInSeconds, BeatSeconds, beatTime));
            var lift = w * share * Mathf.Clamp(pitchGoal - pitchNow, 0f, HoodLiftMax);
            RotateSubtree(subNeck2, Quaternion.AngleAxis(lift * .3f, left));
            RotateSubtree(subNeck3, Quaternion.AngleAxis(lift * .3f, left));
            RotateSubtree(subHead, Quaternion.AngleAxis(lift * .4f, left));
        }
#endif
        if (Mathf.Abs(headYaw) > .01f)
        {
            RotateSubtree(subNeck3, Quaternion.AngleAxis(headYaw * .35f, up));
            RotateSubtree(subHead, Quaternion.AngleAxis(headYaw * .65f, up));
        }
    }

#if FRONTROOMS_RELAY_V2
    // ------------------------------------------------------------------ the hold: the freeze and the square-up (RELAY 8, C37)
    static float Ease(float t) => t * t * (3f - 2f * t);

    /// <summary>
    /// The hold's clocks. The lens has no part in this: it keeps following the MotionState alone (a hold is IdleListen: 0.06),
    /// so the square-up can never turn into a distance read. The body's turn is the transform's (Heading, in the game).
    /// </summary>
    void UpdateHold(float dt, FrontRoomsRelayRig.MotionState state)
    {
        holdNow = state == FrontRoomsRelayRig.MotionState.IdleListen ? hold : FrontRoomsRelayRig.HoldKind.None;
        var lockOn = holdNow == FrontRoomsRelayRig.HoldKind.LockOn;
        var goal = lockOn ? 1f : holdNow == FrontRoomsRelayRig.HoldKind.Almost ? AlmostShare : 0f;
        squareW = Mathf.MoveTowards(squareW, goal, dt / (goal > squareW ? SquareInSeconds : SquareOutSeconds));
        if (lockOn) beatTime += dt;
        else if (squareW <= 0f) beatTime = 0f;
        var held = holdNow != FrontRoomsRelayRig.HoldKind.None;
        if (held && !planted && feetKnown)
        {
            // the freeze: each foot stays where the frame caught it, mid-stride
            planted = true;
            plantW = 1f;
            var yaw = transform.eulerAngles.y;
            for (var i = 0; i < 2; i++)
            {
                plantWorld[i] = footWorld[i];
                plantYaw[i] = yaw;
                plantT[i] = 1f;
            }
        }
        else if (!held) planted = false;
        if (!planted) plantW = Mathf.MoveTowards(plantW, 0f, dt / PlantOutSeconds);
    }

    // The pose's weight: off in a doorway's keys, and off with the camera in the catch's reach (a touch lock-on), where the catch's
    // own reveal and clearance hold the hood: lifted, the lens would come over the camera (last frame's catch weight).
    float SquareShare() => Ease(squareW) * (1f - doorW) * (1f - catchW);

    /// <summary>The upper body of the square-up (the hood's lift is in UpdateHead): the back straightens, the arms come off the thighs.</summary>
    void SquareUp()
    {
        var w = SquareShare();
        if (w <= 0f) return;
        RotateSubtree(subSpine2, Quaternion.AngleAxis(w * (BackLift + BeatBackLift * Smooth(SquareInSeconds, BeatSeconds, beatTime)), left));
        RotateSubtree(subArmL, Quaternion.AngleAxis(-ArmsOut * w, forward));
        RotateSubtree(subArmR, Quaternion.AngleAxis(ArmsOut * w, forward));
    }

    /// <summary>The gait's foot position given way to the plant. Under a turn a foot takes a short step back under the body, one foot at a time.</summary>
    Vector3 PlantFoot(int i, Vector3 pos, Vector3 neutralWorld, float dt)
    {
        if (planted)
        {
            var p = plantWorld[i];
            p.y = Mathf.MoveTowards(p.y, neutralWorld.y, dt * 1.5f);    // a swinging foot comes down where it is
            var yaw = transform.eulerAngles.y;
            if (plantT[i] < 1f)
            {
                var was = plantT[i];
                plantT[i] = Mathf.Min(1f, plantT[i] + dt / PlantStepSeconds);
                var due = 1f - StepLeadSeconds / PlantStepSeconds;   // a step on the spot as it turns: heard as it comes down
                if (plantW > .5f && was < due && plantT[i] >= due) StepDue(i, neutralWorld);
                var t = plantT[i];
                p = Vector3.Lerp(plantFrom[i], neutralWorld, Ease(t)) + Vector3.up * (PlantStepLift * modelScale * Mathf.Sin(t * Mathf.PI));
                if (t >= 1f) plantYaw[i] = yaw;
            }
            else if (plantT[1 - i] >= 1f && Mathf.Abs(Mathf.DeltaAngle(plantYaw[i], yaw)) > PlantTurnDegrees)
            {
                plantFrom[i] = p;
                plantT[i] = 0f;
                PlantSteps++;
            }
            plantWorld[i] = p;
        }
        if (plantW > 0f) pos = Vector3.Lerp(pos, plantWorld[i], plantW);
        footWorld[i] = pos;
        if (i == 1) feetKnown = true;
        return pos;
    }

#endif
    static float Hash01(int n)
    {
        unchecked
        {
            var x = (uint)n * 747796405u + 2891336453u;
            x = ((x >> (int)((x >> 28) + 4u)) ^ x) * 277803737u;
            x = (x >> 22) ^ x;
            return (x & 0xFFFFFF) / 16777216f;
        }
    }

    // ------------------------------------------------------------------ the catch
    // How much of its reach each arm keeps: a wall that turns it, or that it still stands in once it is off the camera, takes it away at
    // 6 a second, and it comes back at 1.5. With the whole reach, the wall and the camera each threw the arm into the other (review 12-20).
    readonly float[] armReach = { 1f, 1f };

    void ReachRoom(float dt, FrontRoomsRelayRig.MotionState state, bool playing)
    {
        for (var side = 0; side < 2; side++)
        {
            var none = playing && state == FrontRoomsRelayRig.MotionState.Run && (tuckNow[side] > 1f || camTurned[side] && ArmHitsWorld(side));
            armReach[side] = Mathf.MoveTowards(armReach[side], none ? 0f : 1f, dt * (none ? 6f : 1.5f));
        }
    }

    void Catch(FrontRoomsRelayRig.MotionState state)
    {
        clearance = 0f;
        var w = 0f;
        if (viewer != null && (state == FrontRoomsRelayRig.MotionState.Run || state == FrontRoomsRelayRig.MotionState.IdleListen))
        {
            var cam = transform.InverseTransformPoint(viewer.position);
            var headPos = P[bHead];
            var dist = (cam - headPos).magnitude;
            w = 1f - Smooth(1.0f, 1.5f, dist);
        }
        catchW = w;
        if (w <= 0f) return;
        var camM = transform.InverseTransformPoint(viewer.position);
        // the reveal: the hood looks straight at you (only here may it pitch up)
        var lensPos = LocatorModel(locLens);
        var lensDir = LocatorDir(locLens);
        var toCam = camM - lensPos;
#if FRONTROOMS_RELAY_V2
        // Only at someone it has: in plain Listen the viewer may be behind it, or behind a door's lite, which is opaque to it (A42).
        // The clearance below stays: that one is for the camera, not for the Relay.
        if (toCam.sqrMagnitude > 1e-4f && (state == FrontRoomsRelayRig.MotionState.Run || holdNow != FrontRoomsRelayRig.HoldKind.None))
#else
        if (toCam.sqrMagnitude > 1e-4f)
#endif
        {
            var turn = Quaternion.FromToRotation(lensDir, toCam.normalized);
            turn.ToAngleAxis(out var angle, out var axis);
            if (angle > 180f) angle -= 360f;
            angle = Mathf.Clamp(angle, -30f, 30f) * w;
            if (Mathf.Abs(angle) > .01f && axis.sqrMagnitude > .5f)
            {
                var g = Quaternion.AngleAxis(angle, axis);
                var pivot = P[bHead];
                for (var i = 0; i < subHead.Length; i++)
                {
                    var c = subHead[i];
                    D[c] = g * D[c];
                    R[c] = g * R[c];
                    P[c] = pivot + g * (P[c] - pivot);
                }
                lensPos = LocatorModel(locLens);
            }
        }
        // camera clearance: CameraGuard after this (every vertex, any state; the head chain is pushed away from the camera)
        // the reach: both gloves rise toward the frame edges in Run, one beside a wall only as far as it has room (armReach)
        if (state == FrontRoomsRelayRig.MotionState.Run)
            for (var side = 0; side < 2; side++)
            {
                var g = w * armReach[side];
                RotateArmAtShoulder(side == 0 ? subArmL : subArmR, Quaternion.AngleAxis(48f * g, left) * Quaternion.AngleAxis((side == 0 ? -12f : 12f) * g, forward));
            }
    }

    void RotateArmAtShoulder(int[] sub, Quaternion g)
    {
        var pivot = P[sub[0]];
        for (var i = 0; i < sub.Length; i++)
        {
            var c = sub[i];
            D[c] = g * D[c];
            R[c] = g * R[c];
            P[c] = pivot + g * (P[c] - pivot);
        }
    }

    // ------------------------------------------------------------------ clip pass 12-19: the guards
    // Red 12-19 17:06:14: the caught and hiding cutscenes never clip, in any case. The body has no collider (the map moves a 0.30 m
    // capsule), so the picture is kept clear here: the camera guard keeps every LOD0 vertex (a hull of them per bone, skinned as
    // the GPU skins them) off the live camera; the arm guard turns an arm off any collider it would stand in (the yanked closet
    // leaf, a door, a desk); the walk guard stands the body back from what is ahead at its hands', elbows' and hood's heights.

    /// <summary>Every vertex this far from the camera at least (the near rectangle reaches 0.183 m on 32:9 at near 0.06: the clip
    /// audit's bound 0.188 m), the lens LensClear; GuardMargin covers the hull's sampling and a frame of camera motion. The head
    /// chain is pushed at most GuardHeadPushMax; what is still short makes the whole body stand off, at most StandOffMax, easing
    /// back at StandOffOutSpeed.</summary>
    public const float GuardClear = .20f, GuardMargin = .02f, LensClear = .30f, GuardHeadPushMax = .70f, StandOffMax = 1.2f, StandOffOutSpeed = 1.2f;
    const int ClassTorso = 0, ClassHead = 1, ClassArmL = 2, ClassArmR = 3, ClassLegs = 4, ClassCount = 5;
    float Wpm = 1f;   // world metres per model unit (the rig's scale)

    // every LOD0 vertex that has a bone, sorted by its dominant bone (the culling unit), with its four weights
    int gCount;
    int[] gBone;
    float[] gWeight;
    Vector3[] gOffset;
    int[] boneFrom, boneTo;                     // per bone: its vertices' range
    Vector3[] boneCentroid;                     // per bone: its vertices' centroid (bind, from the bone's head, model axes)
    float[] boneRadius;                         // per bone: the farthest of its vertices from that centroid
    bool[] boneGlove, boneArm;
    int[][] classBones;
    const float GuardSlack = .25f;              // what the other three weights can move a vertex off its bone's rigid place (culling only)
    float bodyReach = 4f;                       // model: every vertex is within this of the pelvis bone (+ margin)
    readonly float[] segR = new float[8];       // arm capsules: per side upper (far part), forearm, hand, fingers
    readonly Vector3[] tipOffset = new Vector3[2];   // a fingertip in its fingers bone's frame (bind, model axes)
    readonly Collider[] armOverlap = new Collider[16];
    Collider armHit;
    // An arm's skin as spheres, per side (12-19 23:1x): each bone's own vertices in bins along it, the smallest sphere round each bin
    // (bone-local centre, bind). The capsules above only find what is near: their radius is the farthest vertex's (0.25 m at the upper
    // arm), and cut a reach that touched nothing; the spheres hold every vertex and stand 5 cm off the skin at most (fk/chain_guard.py).
    const int ArmBalls = 16;
    readonly int[] ballBone = new int[ArmBalls * 2], ballCount = new int[2];
    readonly Vector3[] ballAt = new Vector3[ArmBalls * 2];
    readonly float[] ballR = new float[ArmBalls * 2];
    float headPush, standOff, guardShort;
    Vector3 standOffDir;
    readonly float[] armTuck = new float[2];

    static int ClassOf(string n)
    {
        if (n == "neck_02" || n == "neck_03" || n == "head" || n == "cord_L" || n == "cord_R") return ClassHead;
        var arm = n.StartsWith("upperarm_", StringComparison.Ordinal) || n.StartsWith("forearm", StringComparison.Ordinal)
                  || n.StartsWith("hand_", StringComparison.Ordinal) || n.StartsWith("fingers_", StringComparison.Ordinal) || n.StartsWith("thumb_", StringComparison.Ordinal);
        if (arm) return n.EndsWith("_L", StringComparison.Ordinal) ? ClassArmL : ClassArmR;
        if (n.StartsWith("thigh_", StringComparison.Ordinal) || n.StartsWith("shin_", StringComparison.Ordinal) || n.StartsWith("foot_", StringComparison.Ordinal) || n.StartsWith("toe_", StringComparison.Ordinal)) return ClassLegs;
        return ClassTorso;
    }

    static bool IsGlove(string n) => n.StartsWith("hand_", StringComparison.Ordinal) || n.StartsWith("fingers_", StringComparison.Ordinal) || n.StartsWith("thumb_", StringComparison.Ordinal);

    // The guard's vertices: every LOD0 vertex with a bone (as the GPU skins it, four weights), sorted by its dominant bone; per bone the
    // centroid and radius for culling (a hull of extremes missed concave places by up to 0.25 m: the hood's opening, the armpits).
    // The arm capsules' radii are measured on every vertex the arm's bones dominate (bind pose).
    void BuildGuard(FrontRoomsRelayPoseSet poses, Vector3[] verts, BoneWeight[] weights, Matrix4x4[] bindposes, Transform[] smrBones, int[] map)
    {
        gCount = 0;
        var n = verts.Length;
        var model = new Vector3[n];
        var dom = new int[n];
        for (var v = 0; v < n; v++)
        {
            var k = weights[v].boneIndex0;
            var pb = k >= 0 && k < map.Length ? map[k] : -1;
            dom[v] = pb;
            if (pb >= 0 && smrBones[k] != null) model[v] = transform.InverseTransformPoint(smrBones[k].localToWorldMatrix.MultiplyPoint3x4(bindposes[k].MultiplyPoint3x4(verts[v])));
            else dom[v] = -1;
        }
        var byBone = new List<int>[boneCount];
        for (var b = 0; b < boneCount; b++) byBone[b] = new List<int>();
        for (var v = 0; v < n; v++) if (dom[v] >= 0) byBone[dom[v]].Add(v);
        var total = 0;
        for (var b = 0; b < boneCount; b++) total += byBone[b].Count;
        gBone = new int[total * 4];
        gWeight = new float[total * 4];
        gOffset = new Vector3[total * 4];
        boneFrom = new int[boneCount];
        boneTo = new int[boneCount];
        boneCentroid = new Vector3[boneCount];
        boneRadius = new float[boneCount];
        boneGlove = new bool[boneCount];
        boneArm = new bool[boneCount];
        var cls = new List<int>[ClassCount];
        for (var c = 0; c < ClassCount; c++) cls[c] = new List<int>();
        var i = 0;
        var reach = 0f;
        for (var b = 0; b < boneCount; b++)
        {
            boneFrom[b] = i;
            var list = byBone[b];
            var sum = Vector3.zero;
            foreach (var v in list)
            {
                var bw = weights[v];
                for (var j = 0; j < 4; j++)
                {
                    var k = j == 0 ? bw.boneIndex0 : j == 1 ? bw.boneIndex1 : j == 2 ? bw.boneIndex2 : bw.boneIndex3;
                    var w = j == 0 ? bw.weight0 : j == 1 ? bw.weight1 : j == 2 ? bw.weight2 : bw.weight3;
                    var bb = k >= 0 && k < map.Length ? map[k] : -1;
                    gBone[i * 4 + j] = w > 0f ? bb : -1;
                    gWeight[i * 4 + j] = bb >= 0 ? w : 0f;
                    gOffset[i * 4 + j] = bb >= 0 ? model[v] - bindPos[bb] : Vector3.zero;
                }
                sum += model[v];
                reach = Mathf.Max(reach, (model[v] - bindPos[bPelvis]).magnitude);
                i++;
            }
            boneTo[b] = i;
            var centroid = list.Count > 0 ? sum / list.Count : bindPos[b];
            var r = 0f;
            foreach (var v in list) r = Mathf.Max(r, (model[v] - centroid).magnitude);
            boneCentroid[b] = centroid - bindPos[b];
            boneRadius[b] = r;
            boneGlove[b] = IsGlove(poses.BoneNames[b]);
            boneArm[b] = ClassOf(poses.BoneNames[b]) == ClassArmL || ClassOf(poses.BoneNames[b]) == ClassArmR;
            if (list.Count > 0) cls[ClassOf(poses.BoneNames[b])].Add(b);
        }
        gCount = i;
        classBones = new int[ClassCount][];
        for (var c = 0; c < ClassCount; c++) classBones[c] = cls[c].ToArray();
        bodyReach = reach + .6f;
        // the arm capsules (each side): the upper arm from 0.35 of its length (the shoulder's bulk is the torso's), the forearm with
        // its twist bone, the hand, the fingers to their farthest vertex
        for (var side = 0; side < 2; side++)
        {
            var sfx = side == 0 ? "_L" : "_R";
            int up_ = poses.IndexOf("upperarm" + sfx), fo = poses.IndexOf("forearm" + sfx), tw = poses.IndexOf("forearm_twist" + sfx);
            int ha = poses.IndexOf("hand" + sfx), fi = poses.IndexOf("fingers" + sfx), th = poses.IndexOf("thumb" + sfx);
            if (up_ < 0 || fo < 0 || ha < 0 || fi < 0) continue;
            var tip = bindPos[fi];
            var tipD = 0f;
            foreach (var v in byBone[fi]) { var dd = (model[v] - bindPos[fi]).sqrMagnitude; if (dd > tipD) { tipD = dd; tip = model[v]; } }
            tipOffset[side] = tip - bindPos[fi];
            segR[side * 4 + 0] = SegRadius(byBone[up_], model, bindPos[up_], bindPos[fo], .35f);
            var rf = SegRadius(byBone[fo], model, bindPos[fo], bindPos[ha], 0f);
            if (tw >= 0) rf = Mathf.Max(rf, SegRadius(byBone[tw], model, bindPos[fo], bindPos[ha], 0f));
            segR[side * 4 + 1] = rf;
            segR[side * 4 + 2] = SegRadius(byBone[ha], model, bindPos[ha], bindPos[fi], 0f);
            var rFi = SegRadius(byBone[fi], model, bindPos[fi], tip, 0f);
            if (th >= 0) rFi = Mathf.Max(rFi, SegRadius(byBone[th], model, bindPos[fi], tip, 0f));
            segR[side * 4 + 3] = rFi;
            ballCount[side] = 0;
            AddBalls(side, up_, byBone, model, bindPos, bindPos[up_], bindPos[fo], .35f, 3);
            AddBalls(side, fo, byBone, model, bindPos, bindPos[fo], bindPos[ha], 0f, 4);
            if (tw >= 0) AddBalls(side, tw, byBone, model, bindPos, bindPos[fo], bindPos[ha], 0f, 2);
            AddBalls(side, ha, byBone, model, bindPos, bindPos[ha], bindPos[fi], 0f, 2);
            AddBalls(side, fi, byBone, model, bindPos, bindPos[fi], tip, 0f, 2);
            if (th >= 0) AddBalls(side, th, byBone, model, bindPos, bindPos[th], bindPos[th], 0f, 1);
        }
        // the legs' capsules for the chairs (thigh, shin, foot to toe)
        for (var side = 0; side < 2; side++)
        {
            var sfx = side == 0 ? "_L" : "_R";
            int thi = poses.IndexOf("thigh" + sfx), shi = poses.IndexOf("shin" + sfx), foo = poses.IndexOf("foot" + sfx), toe = poses.IndexOf("toe" + sfx);
            if (thi < 0 || shi < 0 || foo < 0) continue;
            legR[side * 3] = SegRadius(byBone[thi], model, bindPos[thi], bindPos[shi], 0f);
            legR[side * 3 + 1] = SegRadius(byBone[shi], model, bindPos[shi], bindPos[foo], 0f);
            var rFoot = SegRadius(byBone[foo], model, bindPos[foo], toe >= 0 ? bindPos[toe] : bindPos[foo], 0f);
            if (toe >= 0) rFoot = Mathf.Max(rFoot, SegRadius(byBone[toe], model, bindPos[foo], bindPos[toe], 0f));
            legR[side * 3 + 2] = rFoot;
        }
    }

    // A bone's own vertices past `from` of the segment a-b, in `bins` along it: one sphere round each bin (its box's middle, then steps
    // toward the farthest vertex, the smallest sphere's centre in the limit).
    void AddBalls(int side, int bone, List<int>[] byBone, Vector3[] model, Vector3[] bindPos, Vector3 a, Vector3 b, float from, int bins)
    {
        var list = byBone[bone];
        var ab = b - a;
        var l2 = Mathf.Max(1e-8f, ab.sqrMagnitude);
        for (var j = 0; j < bins && ballCount[side] < ArmBalls; j++)
        {
            var lo = from + (1f - from) * j / bins;
            var hi = j == bins - 1 ? float.MaxValue : from + (1f - from) * (j + 1) / bins;
            if (j == 0 && from <= 0f) lo = float.MinValue;
            var min = Vector3.one * 1e6f;
            var max = -min;
            var n = 0;
            foreach (var v in list)
            {
                var t = Vector3.Dot(model[v] - a, ab) / l2;
                if (t < lo || t >= hi) continue;
                min = Vector3.Min(min, model[v]);
                max = Vector3.Max(max, model[v]);
                n++;
            }
            if (n == 0) continue;
            var c = .5f * (min + max);
            var r = 0f;
            for (var it = 0; it <= 40; it++)
            {
                var far = c;
                r = 0f;
                foreach (var v in list)
                {
                    var t = Vector3.Dot(model[v] - a, ab) / l2;
                    if (t < lo || t >= hi) continue;
                    var d = (model[v] - c).magnitude;
                    if (d > r) { r = d; far = model[v]; }
                }
                if (it < 40) c += (far - c) / (it + 2);
            }
            var i = side * ArmBalls + ballCount[side]++;
            ballBone[i] = bone;
            ballAt[i] = c - bindPos[bone];
            ballR[i] = r;
        }
    }

    // An arm's sphere k on this frame's pose, in the model's frame and metres; a glove's BallClear off the skin (the sleeves' stand 1-5 cm
    // off it as it is).
    const float BallClear = .008f;

    Vector3 Ball(int side, int k, out float r)
    {
        var i = side * ArmBalls + k;
        r = ballR[i] * Wpm + (boneGlove[ballBone[i]] ? BallClear : 0f);
        return P[ballBone[i]] + D[ballBone[i]] * ballAt[i];
    }

    static bool Convex(Collider c) => c is BoxCollider || c is SphereCollider || c is CapsuleCollider || (c is MeshCollider mc && mc.convex);

    // Whether the arm's skin (its spheres) is in a collider, at the collider's transform as it stands now (a door swinging this frame).
    bool BallsTouch(int side, Collider c)
    {
        var convex = Convex(c);
        var at = c.transform.position;
        var turn = c.transform.rotation;
        for (var k = 0; k < ballCount[side]; k++)
        {
            var w = transform.TransformPoint(Ball(side, k, out var r));
            if (convex)
            {
                if ((Physics.ClosestPoint(w, c, at, turn) - w).sqrMagnitude < r * r) return true;
                continue;
            }
            if (c.bounds.SqrDistance(w) >= r * r) continue;
            var n = Physics.OverlapSphereNonAlloc(w, r, ballOverlap, ~0, QueryTriggerInteraction.Ignore);
            for (var i = 0; i < n; i++) if (ballOverlap[i] == c) return true;
        }
        return false;
    }

    readonly Collider[] ballOverlap = new Collider[16];

    // The largest distance of the listed vertices from the segment a-b (only those past `from` of its length).
    static float SegRadius(List<int> list, Vector3[] model, Vector3 a, Vector3 b, float from)
    {
        var ab = b - a;
        var l2 = Mathf.Max(1e-8f, ab.sqrMagnitude);
        var r = 0f;
        foreach (var v in list)
        {
            var t = Vector3.Dot(model[v] - a, ab) / l2;
            if (t < from) continue;
            var c = a + ab * Mathf.Clamp01(t);
            r = Mathf.Max(r, (model[v] - c).magnitude);
        }
        return r;
    }

    Vector3 SkinGuard(int i)
    {
        var p = Vector3.zero;
        var sum = 0f;
        for (var j = 0; j < 4; j++)
        {
            var b = gBone[i * 4 + j];
            if (b < 0) continue;
            var w = gWeight[i * 4 + j];
            p += w * (P[b] + D[b] * gOffset[i * 4 + j]);
            sum += w;
        }
        return sum > 1e-5f ? p / sum : p;
    }

    // Whether any vertex of bone b may be within `reach` of p (model): its rigid centroid, radius and the slack of the other weights.
    bool BoneNear(int b, Vector3 p, float reach)
    {
        var c = P[b] + D[b] * boneCentroid[b];
        var r = reach + boneRadius[b] + GuardSlack;
        return (c - p).sqrMagnitude < r * r;
    }

    // How much a class is inside its clearance (m, model; <= 0: clear): gloves `handClear`, the rest GuardClear, plus GuardMargin.
    float ClassShort(int cls, Vector3 cam, float handClear)
    {
        var worst = float.MinValue;
        var hc = (handClear + GuardMargin) / Wpm;
        var ac = (GuardClear + GuardMargin) / Wpm;
        var bones = classBones[cls];
        for (var k = 0; k < bones.Length; k++)
        {
            var b = bones[k];
            var c = boneGlove[b] ? hc : ac;
            if (!BoneNear(b, cam, c)) continue;
            for (var i = boneFrom[b]; i < boneTo[b]; i++) worst = Mathf.Max(worst, c - (SkinGuard(i) - cam).magnitude);
        }
        return worst;
    }

    // Whether an arm keeps its gloves `handClear` and its other vertices GuardClear from the camera, its gloves PullFloorGap over the
    // floor and (world) its bones out of every collider.
    bool ArmClear(int side, float handClear, bool world)
    {
        if (gCount == 0) return !world || !(Application.isPlaying || PhysicsInEditMode) || !ArmHitsWorld(side);
        var bones = classBones[side == 0 ? ClassArmL : ClassArmR];
        var hasCam = viewer != null;
        var cam = hasCam ? transform.InverseTransformPoint(viewer.position) : Vector3.zero;
        var hc = (handClear + GuardMargin) / Wpm;
        var ac = (GuardClear + GuardMargin) / Wpm;
        var floor = PullFloorGap / Wpm;
        for (var k = 0; k < bones.Length; k++)
        {
            var b = bones[k];
            var c = boneGlove[b] ? hc : ac;
            var nearCam = hasCam && BoneNear(b, cam, c);
            var lowGlove = false;
            if (boneGlove[b])
            {
                var centre = P[b] + D[b] * boneCentroid[b];
                lowGlove = Vector3.Dot(centre, up) - boneRadius[b] - GuardSlack < floor;
            }
            if (!nearCam && !lowGlove) continue;
            for (var i = boneFrom[b]; i < boneTo[b]; i++)
            {
                var v = SkinGuard(i);
                if (lowGlove && Vector3.Dot(v, up) < floor) return false;
                if (nearCam && (v - cam).sqrMagnitude < c * c) return false;
            }
        }
        return !world || !(Application.isPlaying || PhysicsInEditMode) || !ArmHitsWorld(side);
    }

    // An arm against the world: anything but a character controller, a trigger, this rig, or a floor (a collider whose top is under the
    // boots + 0.06 m). Its bones' capsules find what is near, its spheres say whether the skin is in it. The first one met is kept in armHit.
    bool ArmHitsWorld(int side)
    {
        armHit = null;
        if (segR[side * 4 + 1] <= 0f) return false;
        var floorTop = transform.position.y + .06f;
        var root = transform.parent != null ? transform.parent : transform;
        for (var k = 0; k < 4; k++)
        {
            ArmSegment(side, k, out var a, out var b);
            var r = segR[side * 4 + k] * Wpm;
            var n = Physics.OverlapCapsuleNonAlloc(transform.TransformPoint(a), transform.TransformPoint(b), r, armOverlap, ~0, QueryTriggerInteraction.Ignore);
            for (var i = 0; i < n; i++)
            {
                var c = armOverlap[i];
                if (c == null || c is CharacterController || c.transform.IsChildOf(root) || c == shoveIgnore) continue;
                if (c.bounds.max.y < floorTop) continue;
                if (IsShell(c) ? !(shellWalls && ShellTouch(side, c, out _, out _)) : !BallsTouch(side, c)) continue;
                armHit = c;
                return true;
            }
        }
        return false;
    }

    // The map's chunk collision: floors, walls, ceilings and posts in one non-convex MeshCollider named "Collision"
    // (FrontRoomsMapWorld chunk build). Only its walls count for an arm (ShellTouch), and only in a look, a pull-out or a catch
    // (shellWalls: the body stands there; walking along a wall an arm would turn in and out of it): the floor is the gloves' floor
    // gap, the ceiling the Listen glove's own rule (GloveRule). Asked once a collider (its name read once).
    bool shellWalls;
    const float ShellPast = .6f;   // m past a sphere: a wall seen at a flat angle (the arm ahead, the wall beside it) lies that far on
    readonly Dictionary<Collider, bool> shellKnown = new Dictionary<Collider, bool>(16);

    bool IsShell(Collider c)
    {
        if (!(c is MeshCollider mc) || mc.convex) return false;
        if (!shellKnown.TryGetValue(c, out var shell))
        {
            if (shellKnown.Count > 64) shellKnown.Clear();
            shell = c.gameObject.name == "Collision";
            shellKnown[c] = shell;
        }
        return shell;
    }

    // Where an arm is deepest in the shell's walls: a level ray at each sphere's height from the body's axis (the hunter's capsule
    // keeps it clear) through the sphere and ShellPast on finds the wall there, and the sphere's depth is measured straight at that wall; level rays meet no floor and no ceiling. False when no wall is met.
    bool ShellTouch(int side, Collider shell, out Vector3 q, out Vector3 nOut)
    {
        q = Vector3.zero;
        nOut = Vector3.zero;
        var deepest = 0f;
        for (var k = 0; k < ballCount[side]; k++)
        {
            var pm = Ball(side, k, out var r);
            var from = transform.TransformPoint(up * Vector3.Dot(pm, up));
            var ball = transform.TransformPoint(pm);
            var to = ball - from;
            to.y = 0f;
            var len = to.magnitude;
            if (len < 1e-3f || !shell.Raycast(new Ray(from, to / len), out var hit, len + ShellPast)) continue;
            var n = hit.normal;
            n.y = 0f;
            if (n.sqrMagnitude < .25f) continue;
            n.Normalize();
            var deep = r - Vector3.Dot(ball - hit.point, n);
            if (deep <= deepest) continue;
            deepest = deep;
            q = pm;
            nOut = transform.InverseTransformDirection(n);
        }
        return deepest > 0f;
    }

    void ArmSegment(int side, int k, out Vector3 a, out Vector3 b)
    {
        var upper = side == 0 ? bArmL : bArmR;
        var fore = side == 0 ? bForeL : bForeR;
        var hand = side == 0 ? bHandL : bHandR;
        var fingers = side == 0 ? bFingersL : bFingersR;
        switch (k)
        {
            case 0: a = Vector3.Lerp(P[upper], P[fore], .35f); b = P[fore]; break;
            case 1: a = P[fore]; b = P[hand]; break;
            case 2: a = P[hand]; b = fingers >= 0 ? P[fingers] : P[hand]; break;
            default: a = fingers >= 0 ? P[fingers] : P[hand]; b = fingers >= 0 ? P[fingers] + D[fingers] * tipOffset[side] : a; break;
        }
    }

    // V3 and more: an arm standing in a collider (the yanked closet leaf beside the hanging glove in a 2.4 m room, a door, a desk)
    // turns at the shoulder, about the axis that carries its touching point out along the collider's outward direction, by the
    // least angle that clears it (15 deg steps up to 90, then halved; none clears: left as it is, ArmTuck* = -1 for the tests and the probe).
    // It keeps turning the way it turned a frame ago while that clears it, and comes back at TuckBackSpeed once it is free: chosen anew
    // each frame, the turn jumped from one way round a panel's end to the other and the glove 0.3-0.4 m with it (review 12-20).
    // Not while it breaks a door: the hammer swings at the leaf, and the leaf guard (BreakGuard, after the legs) stops it there.
    // Drawn, the turn goes at TuckTopSpeed at most: a wall counts from the moment it stops or reaches, and the arm beside it, up to half a
    // metre in by then, came out 0.7-1.6 m in one frame (review 12-20).
    const float TuckBackSpeed = 300f, TuckTopSpeed = 900f;
    readonly Vector3[] tuckAxis = new Vector3[2];
    readonly float[] tuckNow = new float[2];
    readonly Quaternion[] tuckTurn = { Quaternion.identity, Quaternion.identity };   // the turn as drawn

    void ArmWorldGuard(float dt, bool playing)
    {
        armTuck[0] = armTuck[1] = 0f;
        for (var side = 0; side < 2; side++)
        {
            var sub = side == 0 ? subArmL : subArmR;
            if (sub == null || sub.Length == 0) continue;
            SaveChain(sub);   // the arm as posed
            if (playing) TurnArm(side, sub, dt);
            else tuckNow[side] = 0f;
            var goal = tuckNow[side] > 0f ? Quaternion.AngleAxis(tuckNow[side], tuckAxis[side]) : Quaternion.identity;
            tuckTurn[side] = dt > 0f ? Quaternion.RotateTowards(tuckTurn[side], goal, TuckTopSpeed * dt) : goal;
            RestoreChain(sub);
            RotateChainAt(sub, P[sub[0]], tuckTurn[side]);
        }
    }

    // The turn the arm needs now (tuckNow about tuckAxis; 0: none), from the chain just saved. The chain is left anywhere.
    void TurnArm(int side, int[] sub, float dt)
    {
        var touching = ArmHitsWorld(side);
        var was = tuckNow[side];
        var back = was - TuckBackSpeed * dt;
        tuckNow[side] = 0f;
        if (!touching && back < .5f) return;
        var met = armHit;
        var sh = P[sub[0]];
        if (!touching)
        {
            // free where it is posed now (it walked past, or it reaches on): back to that pose, twice as fast while what it kept off still
            // stands on the way there
            RotateChainAt(sub, sh, Quaternion.AngleAxis(back, tuckAxis[side]));
            if (ArmHitsWorld(side) && (back -= TuckBackSpeed * dt) < .5f) return;
            tuckNow[side] = armTuck[side] = back;
            return;
        }
        var turned = 0f;
        var axis = TouchOut(side, met, out var q, out var nOut) ? Vector3.Cross(q - sh, nOut) : Vector3.zero;
        var fresh = axis.sqrMagnitude >= 1e-8f;
        if (fresh) axis.Normalize();
        if (was >= .5f)
        {
            // the old way round, easing toward the one that suits where it touches now
            if (fresh && Vector3.Dot(axis, tuckAxis[side]) > 0f) tuckAxis[side] = Vector3.Slerp(tuckAxis[side], axis, 1f - Mathf.Exp(-6f * dt)).normalized;
            if (TurnClear(side, sub, sh, tuckAxis[side], Mathf.Max(0f, back), out turned))
            {
                tuckNow[side] = armTuck[side] = turned;
                return;
            }
        }
        if (!fresh) return;
        if (TurnClear(side, sub, sh, axis, 0f, out turned))
        {
            tuckAxis[side] = axis;
            tuckNow[side] = armTuck[side] = turned;
            return;
        }
        // no turn clears it (reported: -1): left as it is, or as it was turned
        armTuck[side] = -1f;
        if (was >= .5f) tuckNow[side] = was;
    }

    // The least angle from `from` up that clears the arm, turned about the axis at the shoulder from the chain just saved; the arm is left there.
    bool TurnClear(int side, int[] sub, Vector3 sh, Vector3 axis, float from, out float angle)
    {
        angle = from;
        RestoreChain(sub);
        if (from > 0f)
        {
            RotateChainAt(sub, sh, Quaternion.AngleAxis(from, axis));
            if (!ArmHitsWorld(side)) return true;
        }
        var hi = -1f;
        for (var a = from + 15f; a <= 90f && hi < 0f; a += 15f)
        {
            RestoreChain(sub);
            RotateChainAt(sub, sh, Quaternion.AngleAxis(a, axis));
            if (!ArmHitsWorld(side)) hi = a;
        }
        if (hi < 0f) return false;
        var lo = hi - 15f;
        for (var it = 0; it < 5; it++)
        {
            var mid = .5f * (lo + hi);
            RestoreChain(sub);
            RotateChainAt(sub, sh, Quaternion.AngleAxis(mid, axis));
            if (ArmHitsWorld(side)) lo = mid; else hi = mid;
        }
        RestoreChain(sub);
        RotateChainAt(sub, sh, Quaternion.AngleAxis(hi, axis));
        angle = hi;
        return true;
    }

    // The arm's sphere deepest in (or nearest) the collider and the collider's outward direction there, model space.
    bool TouchOut(int side, Collider c, out Vector3 q, out Vector3 nOut)
    {
        q = Vector3.zero;
        nOut = Vector3.zero;
        if (c == null) return false;
        if (IsShell(c)) return ShellTouch(side, c, out q, out nOut);
        var best = float.MaxValue;
        var convex = Convex(c);
        var at = c.transform.position;
        var turn = c.transform.rotation;
        var shoulder = transform.TransformPoint(P[side == 0 ? bArmL : bArmR]);
        for (var k = 0; k < ballCount[side]; k++)
        {
            var pm = Ball(side, k, out var r);
            var pw = transform.TransformPoint(pm);
            var n = pw - (convex ? Physics.ClosestPoint(pw, c, at, turn) : c.bounds.ClosestPoint(pw));
            var d = n.magnitude;
            if (d < 1e-4f) { n = WayOut(c, pw, shoulder, out var exit); d = -exit; }
            if (d - r >= best) continue;
            best = d - r;
            q = pm;
            nOut = transform.InverseTransformDirection(n);
        }
        if (nOut.sqrMagnitude < 1e-8f) return false;
        nOut.Normalize();
        return true;
    }

    // Out of a collider from a point inside it, level: a box through its side the shoulder is on, the nearest such (a door's leaf is
    // thin: along its length no turn of the arm would ever clear it, and through its far side the arm would cross it); any other shape
    // away from its middle. exit: how far.
    static Vector3 WayOut(Collider c, Vector3 p, Vector3 shoulder, out float exit)
    {
        exit = 0f;
        var n = Vector3.zero;
        if (c is BoxCollider box)
        {
            var t = box.transform;
            var l = t.InverseTransformPoint(p) - box.center;
            var s = t.InverseTransformPoint(shoulder) - box.center;
            var h = box.size * .5f;
            var least = float.MaxValue;
            for (var a = 0; a < 3; a++)
            {
                var w = t.TransformVector(a == 0 ? Vector3.right : a == 1 ? Vector3.up : Vector3.forward);
                var len = w.magnitude;
                if (len < 1e-6f || Mathf.Abs(w.y) > .7f * len) continue;   // over it or under it is no way out
                var beside = Mathf.Abs(s[a]) > h[a];
                var sign = (beside ? s[a] : l[a]) >= 0f ? 1f : -1f;
                var e = (h[a] - l[a] * sign) * len;
                if (e + (beside ? 0f : 100f) >= least) continue;
                least = e + (beside ? 0f : 100f);
                exit = e;
                n = w * (sign / len);
            }
        }
        if (n.sqrMagnitude < 1e-8f) n = p - c.bounds.center;
        n.y = 0f;
        return n;
    }

    // Every vertex off the live camera: each arm too near turns at the shoulder away from the camera (the least angle, bisected),
    // then the head chain is pushed back (its hull and the lens), re-checked after every pass (4 at most, 0.70 m in all).
    void CameraGuard(FrontRoomsRelayRig.MotionState state)
    {
        headPush = 0f;
        bool wasL = camTurned[0], wasR = camTurned[1];
        camTurned[0] = camTurned[1] = false;
        if (viewer == null || gCount == 0) return;
        var cam = transform.InverseTransformPoint(viewer.position);
        if ((cam - P[bPelvis]).magnitude > bodyReach) return;
        var handClear = pullW > 0f || state == FrontRoomsRelayRig.MotionState.Run ? PullClearHand : GuardClear;
        // a catch asks the camera alone: beside a wall no small turn clears both, and the arm went up and back by 2 m from frame to frame
        var world = state != FrontRoomsRelayRig.MotionState.Run;
        for (var side = 0; side < 2; side++)
            if (!ArmClear(side, handClear, false)) camTurned[side] = TuckArm(side, cam, handClear, world, side == 0 ? wasL : wasR);
        for (var iter = 0; iter < 4; iter++)
        {
            var need = Mathf.Max(ClassShort(ClassHead, cam, GuardClear), (LensClear + GuardMargin) / Wpm - (LocatorModel(locLens) - cam).magnitude);
            if (need <= 0f) break;
            var step = Mathf.Min(need + .02f / Wpm, GuardHeadPushMax / Wpm - headPush);
            if (step <= 0f) break;
            // back along the hood's own flat facing (after the head-lock and the reveal): -forward straight on, away from a camera to
            // the side, continuous in the camera's place (camera -> hood flips forward at the hood's depth, 0.6-0.7 m: the clip pass's
            // catch FK, research/catch_fk.md, variant rec); never up (the pin keeps the top under the tile)
            var dir = LocatorDir(locLens);
            dir -= up * Vector3.Dot(dir, up);
            if (dir.sqrMagnitude < 1e-6f) dir = forward;
            dir = -dir.normalized;
            var third = dir * (step / 3f);
            ShiftSubtree(subNeck2, third);
            ShiftSubtree(subNeck3, third);
            ShiftSubtree(subHead, third);
            headPush += step;
        }
        clearance = headPush;
    }

    readonly bool[] camTurned = new bool[2];       // the arm turned off the camera this frame, about camAxis
    readonly Vector3[] camAxis = new Vector3[2];

    bool TuckArm(int side, Vector3 cam, float handClear, bool world, bool was)
    {
        var sub = side == 0 ? subArmL : subArmR;
        var bones = classBones[side == 0 ? ClassArmL : ClassArmR];
        if (sub == null || sub.Length == 0) return false;
        var sh = P[sub[0]];
        var near = sh;
        var nd = float.MaxValue;
        var reach = (Mathf.Max(handClear, GuardClear) + GuardMargin) / Wpm;
        for (var k = 0; k < bones.Length; k++)
        {
            var b = bones[k];
            if (!BoneNear(b, cam, reach)) continue;
            for (var i = boneFrom[b]; i < boneTo[b]; i++) { var v = SkinGuard(i); var d = (v - cam).sqrMagnitude; if (d < nd) { nd = d; near = v; } }
        }
        var axis = Vector3.Cross(near - sh, cam - sh);
        if (axis.sqrMagnitude < 1e-8f) axis = left;
        axis.Normalize();
        // a turn of -angle about axis carries `near` away from the camera's direction; the side it turned to a frame ago first, while that
        // still clears it (chosen anew each frame it swapped sides)
        SaveChain(sub);
        if (was && Vector3.Dot(axis, camAxis[side]) <= 0f && TurnOff(side, sub, sh, camAxis[side], handClear, world)) return true;
        if (!TurnOff(side, sub, sh, axis, handClear, world)) return false;
        camAxis[side] = axis;
        return true;
    }

    // The least turn of the chain just saved (15 deg steps, then halved) that clears the camera and, with world, puts the arm into no wall,
    // leaf or floor; none up to 120 deg: left as it was, the stand-off takes it.
    bool TurnOff(int side, int[] sub, Vector3 sh, Vector3 axis, float handClear, bool world)
    {
        var hi = 0f;
        for (var a = 15f; a <= 120f && hi <= 0f; a += 15f)
        {
            RestoreChain(sub);
            RotateChainAt(sub, sh, Quaternion.AngleAxis(-a, axis));
            if (ArmClear(side, handClear, world)) hi = a;
        }
        if (hi <= 0f) { RestoreChain(sub); return false; }
        var lo = hi - 15f;
        for (var it = 0; it < 5; it++)
        {
            var mid = .5f * (lo + hi);
            RestoreChain(sub);
            RotateChainAt(sub, sh, Quaternion.AngleAxis(-mid, axis));
            if (ArmClear(side, handClear, world)) hi = mid; else lo = mid;
        }
        RestoreChain(sub);
        RotateChainAt(sub, sh, Quaternion.AngleAxis(-hi, axis));
        return true;
    }

    // On the final pose (after the legs and the leaf guard): what is still inside the clearance (the torso or the legs at a camera
    // that came into the body, or an arm or the head past what turning and pushing could do) moves the whole body away from the
    // camera, flat, by the least shift that leaves no vertex too near and the camera outside the body; it comes in at once and
    // eases out. Straight away from the camera through the body's root when there is room behind it, else the smallest of the
    // turned ways that has room; none has: straight away all the same (the picture first).
    void StandOff(float dt, FrontRoomsRelayRig.MotionState state, bool playing)
    {
        guardShort = 0f;
        var want = 0f;
        if (viewer != null && gCount > 0)
        {
            var cam = transform.InverseTransformPoint(viewer.position);
            if ((cam - P[bPelvis]).magnitude <= bodyReach)
            {
                var handClear = pullW > 0f || state == FrontRoomsRelayRig.MotionState.Run ? PullClearHand : GuardClear;
                var s = (LensClear + GuardMargin) / Wpm - (LocatorModel(locLens) - cam).magnitude;
                for (var c = 0; c < ClassCount; c++) s = Mathf.Max(s, ClassShort(c, cam, handClear));
                guardShort = s * Wpm;
                if (s > 0f || CameraInside(cam))
                {
                    var away = -cam;
                    away -= up * Vector3.Dot(away, up);
                    if (away.sqrMagnitude < 1e-6f) away = -forward;
                    away.Normalize();
                    standOffDir = away;
                    want = ShiftToClear(cam, away, handClear);
                    if (playing && !RoomBehind(away, want))
                    {
                        var best = float.MaxValue;
                        for (var t = 0; t < 4; t++)
                        {
                            var d = Quaternion.AngleAxis((t < 2 ? 60f : 120f) * (t % 2 == 0 ? 1f : -1f), up) * away;
                            var shift = ShiftToClear(cam, d, handClear);
                            if (shift < best && RoomBehind(d, shift)) { best = shift; standOffDir = d; }
                        }
                        if (best < float.MaxValue) want = best;
                    }
                }
            }
        }
        standOff = Mathf.Max(want, dt > 0f ? Mathf.MoveTowards(standOff, 0f, dt * StandOffOutSpeed / Wpm) : 0f);
        if (standOff <= 0f) return;
        var by = standOffDir * standOff;
        for (var i = 0; i < boneCount; i++) P[i] += by;
    }

    // Whether the body can move `shift` (model) along d (model, flat) without meeting anything: at the walk probe's heights, the drawn
    // body's reach that way plus the shift against the nearest collider.
    bool RoomBehind(Vector3 d, float shift)
    {
        var dW = transform.TransformDirection(d);
        for (var k = 0; k < 3; k++)
        {
            var y = WalkProbeHeights[k];
            var lead = 0f;
            for (var b = 0; b < boneCount; b++)
            {
                if (boneTo[b] <= boneFrom[b]) continue;
                var c = P[b] + D[b] * boneCentroid[b];
                var r = boneRadius[b] + GuardSlack;
                if (Mathf.Abs(Vector3.Dot(c, up) * Wpm - y) > r * Wpm + WalkBandHalf || Vector3.Dot(c, d) + r <= lead) continue;
                for (var i = boneFrom[b]; i < boneTo[b]; i++)
                {
                    var v = SkinGuard(i);
                    if (Mathf.Abs(Vector3.Dot(v, up) * Wpm - y) <= WalkBandHalf) lead = Mathf.Max(lead, Vector3.Dot(v, d));
                }
            }
            if (Nearest(transform.position + Vector3.up * y, dW, (lead + shift) * Wpm + WalkClear) > 0f) return false;
        }
        return true;
    }

    // Whether a point (model) is inside the torso (a capsule round the pelvis-to-shrug axis) or the hood (round neck_03-to-head), each
    // well inside the mesh (radius 0.6 of the bones' own vertex radius): there the vertex test alone may see nothing near.
    bool CameraInside(Vector3 at)
    {
        var top = bShrug >= 0 ? bShrug : bChest;
        if (top >= 0 && SegmentDistance(at, P[bPelvis], P[top]) < .6f * Mathf.Min(boneRadius[bPelvis], boneRadius[top])) return true;
        return bNeck3 >= 0 && SegmentDistance(at, P[bNeck3], P[bHead]) < .6f * boneRadius[bHead];
    }

    static float SegmentDistance(Vector3 p, Vector3 a, Vector3 b)
    {
        var ab = b - a;
        var t = Mathf.Clamp01(Vector3.Dot(p - a, ab) / Mathf.Max(1e-8f, ab.sqrMagnitude));
        return (p - (a + ab * t)).magnitude;
    }

    // The least shift along d (model, unit, flat; at most StandOffMax) after which every vertex keeps its clearance from the camera,
    // the lens its own, and the camera is outside the body. A vertex u = v - cam is too near while the shift is between the two roots
    // of |u + x d| = c: step past the farthest of the roots that hold x, until none does (2-5 passes). Past every vertex at once is
    // too much: an arm reaching past a camera to the side threw the body 0.9 m back where 0.09 m clears it (fk/standoff_compare.py).
    float ShiftToClear(Vector3 cam, Vector3 d, float handClear)
    {
        var cap = StandOffMax / Wpm;
        var x = 0f;
        for (var pass = 0; pass < 32 && x < cap; pass++)
        {
            var past = PastNear(cam, d, x, handClear);
            if (past > x) x = past + 1e-4f;
            else if (CameraInside(cam - d * x)) x += .05f / Wpm;
            else break;
        }
        return Mathf.Min(x + .01f / Wpm, cap);
    }

    // The farthest root of what is too near the camera at shift x (x itself when nothing is).
    float PastNear(Vector3 cam, Vector3 d, float x, float handClear)
    {
        var far = x;
        var hc = (handClear + GuardMargin) / Wpm;
        var ac = (GuardClear + GuardMargin) / Wpm;
        var at = cam - d * x;
        for (var b = 0; b < boneCount; b++)
        {
            if (boneTo[b] <= boneFrom[b]) continue;
            var c = boneGlove[b] ? hc : ac;
            if (!BoneNear(b, at, c)) continue;
            for (var i = boneFrom[b]; i < boneTo[b]; i++) far = Mathf.Max(far, PastRoot(SkinGuard(i) - cam, d, c, x));
        }
        return Mathf.Max(far, PastRoot(LocatorModel(locLens) - cam, d, (LensClear + GuardMargin) / Wpm, x));
    }

    // The far root of |u + x d| = c when x lies between the two, else x.
    static float PastRoot(Vector3 u, Vector3 d, float c, float x)
    {
        var ud = Vector3.Dot(u, d);
        var disc = ud * ud - u.sqrMagnitude + c * c;
        if (disc <= 0f) return x;
        var r = Mathf.Sqrt(disc);
        return -ud - r < x && -ud + r > x ? -ud + r : x;
    }

    // ---- V5d: the stand-back for the walk to a spot and the turn there (and any walk): in Walk, IdleListen and Search the drawn
    // body (half width 0.72-0.81 m, the hood 0.78-0.93 m ahead of its boots) stands back from any collider ahead at its hands',
    // elbows', hood's and top's heights, as the leaf guard does for a shut leaf: its hull's front in each height band keeps WalkClear
    // in front of what the probe met. Not while it pulls someone out (the hands reach into the spot) or breaks a door (the leaf
    // guard has that). Shifted before the legs: the boots step with it.
    static readonly float[] WalkProbeHeights = { .6f, 1.2f, 1.8f };
    const float WalkClear = .05f, WalkProbeLength = 1.8f, WalkBandHalf = .35f, WalkBackMax = .8f;   // past 0.8 m the place is too tight for the body
    readonly float[] walkHit = { -1f, -1f, -1f };
    readonly float[] walkFront = new float[3];
    readonly float[] walkLo = new float[3], walkHi = new float[3];   // the met collider's height over the boots (world m)
    readonly bool[] walkShell = new bool[3];   // it is the chunk's shell, whose walls the arms' own guard leaves out in a walk
    float walkBack, walkProbe;
    Vector3 rootMove;   // the root's flat move this frame

    // The nearest hit ahead (as Nearest: anything but a character controller or this rig; nor a task chair, which rolls off its legs: standing
    // back from one put it out of its own boot's reach) and the met collider's height band over the boots (world m; its bounds, so the
    // chunk shell's wall reads floor to ceiling). -1: nothing.
    float NearestBand(Vector3 from, Vector3 dir, float length, out float lo, out float hi, out bool shell)
    {
        lo = 0f;
        hi = 0f;
        shell = false;
        var n = Physics.RaycastNonAlloc(from, dir, rayHits, length, ~0, QueryTriggerInteraction.Ignore);
        var best = -1f;
        Collider bestC = null;
        for (var i = 0; i < n; i++)
        {
            var c = rayHits[i].collider;
            if (c == null || c is CharacterController || c.transform.IsChildOf(transform.parent != null ? transform.parent : transform) || IsChair(c)) continue;
            if (best < 0f || rayHits[i].distance < best) { best = rayHits[i].distance; bestC = c; }
        }
        if (bestC != null)
        {
            var b = bestC.bounds;
            var feet = transform.position.y;
            lo = b.min.y - feet;
            hi = b.max.y - feet;
            shell = IsShell(bestC);
        }
        return best;
    }

    // Whether a collider is a task chair's, asked once a collider.
    readonly Dictionary<Collider, bool> chairKnown = new Dictionary<Collider, bool>(16);
    bool IsChair(Collider c)
    {
        if (chairKnown.TryGetValue(c, out var chair)) return chair;
        if (chairKnown.Count > 96) chairKnown.Clear();
        return chairKnown[c] = c.GetComponentInParent<FrontRoomsCasterChair>() != null;
    }

    /// <summary>A closet's door about to be pulled open, or swinging open: its hinge (world), how far its free edge reaches from it and its
    /// top (world y); reach 0: none. The body holds back from the swing from the walk up on (12-19 23:3x: from its place in front of a
    /// closet the hood, 0.9 m ahead of its boots, stood in the door's way). Fed every frame by FrontRoomsRelayRig.DoorAhead.</summary>
    public void SetDoorSwing(Vector3 hinge, float reach, float top) { swingHinge = hinge; swingReach = reach; swingTop = top; }
    Vector3 swingHinge;
    float swingReach, swingTop;

    // The least way back along its facing that leaves no vertex under the door's top within the swing (m).
    float SwingBack(Vector3 fwdW)
    {
        if (swingReach <= 0f) return 0f;
        var hinge = transform.InverseTransformPoint(swingHinge);
        var f = transform.InverseTransformDirection(fwdW);
        var r = (swingReach + WalkClear) / Wpm;
        var top = (swingTop - transform.position.y) / Wpm;
        var back = 0f;
        for (var b = 0; b < boneCount; b++)
        {
            if (boneTo[b] <= boneFrom[b]) continue;
            var c = P[b] + D[b] * boneCentroid[b];
            var rr = boneRadius[b] + GuardSlack;
            var u = c - hinge;
            u -= up * Vector3.Dot(u, up);
            if (u.magnitude - rr >= r || Vector3.Dot(c, up) - rr > top) continue;
            for (var i = boneFrom[b]; i < boneTo[b]; i++)
            {
                var v = SkinGuard(i);
                if (Vector3.Dot(v, up) > top) continue;
                var d = v - hinge;
                d -= up * Vector3.Dot(d, up);
                var d2 = d.sqrMagnitude;
                if (d2 >= r * r) continue;
                var along = Vector3.Dot(d, f);
                back = Mathf.Max(back, along + Mathf.Sqrt(along * along - d2 + r * r));
            }
        }
        return back * Wpm;
    }

    void WalkGuard(float dt, FrontRoomsRelayRig.MotionState state, bool playing)
    {
        // while the boot sweeps a chair aside too: the door is pulled open in the same beat (review 12-20: it went through the hood)
        var active = playing && pullW <= 0f && gCount > 0
                     && (state == FrontRoomsRelayRig.MotionState.Walk || state == FrontRoomsRelayRig.MotionState.IdleListen || state == FrontRoomsRelayRig.MotionState.Search);
        var want = 0f;
        var fwdW = transform.forward;
        fwdW.y = 0f;
        if (active && fwdW.sqrMagnitude > 1e-6f)
        {
            fwdW.Normalize();
            walkProbe -= dt;
            var any = false;
            if (walkProbe <= 0f)
            {
                walkProbe = .1f;
                for (var k = 0; k < 3; k++) walkHit[k] = NearestBand(transform.position + Vector3.up * WalkProbeHeights[k], fwdW, WalkProbeLength, out walkLo[k], out walkHi[k], out walkShell[k]);
            }
            else
            {
                // by the boots' own move: the smoothed speed ran on after a dead stop, and the body was thrown back half a metre and came
                // forward again (the floor 1 glass, review 12-20)
                var step = Mathf.Max(0f, Vector3.Dot(rootMove, fwdW));
                for (var k = 0; k < 3; k++) if (walkHit[k] > 0f) walkHit[k] = Mathf.Max(.01f, walkHit[k] - step);
            }
            for (var k = 0; k < 3; k++) { walkFront[k] = float.MinValue; if (walkHit[k] > 0f) any = true; }
            if (any)
            {
                var fwdM = transform.InverseTransformDirection(fwdW);
                var nearest = float.MaxValue;
                for (var k = 0; k < 3; k++) if (walkHit[k] > 0f) nearest = Mathf.Min(nearest, walkHit[k]);
                for (var b = 0; b < boneCount; b++)
                {
                    if (boneTo[b] <= boneFrom[b]) continue;
                    // only bones whose reach comes within the probe's band and near the nearest thing met
                    var c = P[b] + D[b] * boneCentroid[b];
                    var rr = (boneRadius[b] + GuardSlack) * Wpm;
                    if (Vector3.Dot(c, fwdM) * Wpm + rr < nearest - WalkClear) continue;   // cannot reach into the clearance
                    var cy = Vector3.Dot(c, up) * Wpm;
                    var inBand = false;
                    for (var k = 0; k < 3; k++) if (walkHit[k] > 0f && cy + rr >= walkLo[k] && cy - rr <= walkHi[k]) inBand = true;
                    if (!inBand) continue;
                    for (var i = boneFrom[b]; i < boneTo[b]; i++)
                    {
                        var v = SkinGuard(i);
                        var y = Vector3.Dot(v, up) * Wpm;
                        var lead = Vector3.Dot(v, fwdM) * Wpm;
                        for (var k = 0; k < 3; k++)
                            if (walkHit[k] > 0f && (walkShell[k] || !boneArm[b]) && y >= walkLo[k] && y <= walkHi[k] && lead > walkFront[k]) walkFront[k] = lead;
                    }
                }
                for (var k = 0; k < 3; k++)
                    if (walkHit[k] > 0f && walkFront[k] > float.MinValue) want = Mathf.Max(want, walkFront[k] - (walkHit[k] - WalkClear));
            }
            want = Mathf.Clamp(Mathf.Max(want, SwingBack(fwdW)), 0f, WalkBackMax);
        }
        else
        {
            walkProbe = 0f;
            for (var k = 0; k < 3; k++) walkHit[k] = -1f;
        }
        walkBack = dt > 0f ? Mathf.MoveTowards(walkBack, want, dt * (want > walkBack ? StandBackSpeed : StandInSpeed)) : want;
        if (walkBack > 0f) ShiftSubtree(subPelvis, transform.InverseTransformVector(-fwdW * walkBack));
    }

    // ------------------------------------------------------------------ legs
    void Legs(float dt, bool walking, float stepLen, bool run)
    {
        // neutral ankles = the blended key's (before the pin), on the floor
        // the pull-out's crouch and haul too (clip pass): the boots stay where the key has them and the knees take it
        var pinShift = up * (PinOffset + stepDrop) + pullShift + shoveShift;
        var nL = P[bFootL] - pinShift + up * ankleLift[0];
        var nR = P[bFootR] - pinShift + up * ankleLift[1];
        var beta = run ? .40f : .62f;
        var lift = set.Data.gait.swingLift * (1f - .7f * doorW);
        var ahead = velocityDir * (beta * stepLen) ;
        if (walking)
        {
            if (!gaitLocked)
            {
                gaitLocked = true;
                lockWorld[0] = transform.TransformPoint(nL);
                lockWorld[1] = transform.TransformPoint(nR);
                stance[0] = stance[1] = true;
            }
            phase = Mathf.Repeat(phase + speed / Mathf.Max(2f * stepLen, .2f) * dt, 1f);
        }
        var rate = walking ? speed / Mathf.Max(2f * stepLen, .2f) : 0f;
        // as it stops, the feet come home while the gait fades: one step for each boot that still has a way to go
        var settleNow = !walking && settleArmed && gaitLocked && gaitW <= StepLeadSeconds / .3f;
        if (walking) settleArmed = true;
        for (var i = 0; i < 2; i++)
        {
            var neutralWorld = transform.TransformPoint(i == 0 ? nL : nR);
            var p = Mathf.Repeat(phase + .5f * i, 1f);
            landed[i] = false;
            Vector3 pos;
            if (!gaitLocked) pos = neutralWorld;
            else
            {
                var inStance = p < beta;
                var landing = neutralWorld + ahead;
                landing.y = neutralWorld.y;
                if (inStance && !stance[i])
                {
                    stance[i] = true;
                    lockWorld[i] = landing;
                    landed[i] = true;
                    if (walking && !stepEarly[i]) StepDue(i, landing);   // (a frame longer than the lead: on the landing itself)
                    stepEarly[i] = false;
                }
                else if (!inStance && stance[i])
                {
                    stance[i] = false;
                    swingFrom[i] = lockWorld[i];
                    stepEarly[i] = false;
                    rescuing[i] = false;   // lifted before it was home: its own landing is the step
                }
                if (!stance[i] && !stepEarly[i] && walking && 1f - p <= rate * StepLeadSeconds) { stepEarly[i] = true; StepDue(i, landing); }
                if (stance[i])
                {
                    // a rescue step if the body turned or stopped far from the locked foot: heard as the boot comes down again
                    var off = lockWorld[i] - neutralWorld; off.y = 0f;
                    if (off.magnitude > beta * stepLen + .35f) { lockWorld[i] = Vector3.MoveTowards(lockWorld[i], neutralWorld, dt * 2.5f); rescuing[i] = true; }
                    else if (rescuing[i]) { rescuing[i] = false; StepDue(i, lockWorld[i]); }
                    pos = lockWorld[i];
                }
                else
                {
                    var t = (p - beta) / (1f - beta);
                    var s = t * t * (3f - 2f * t);
                    pos = Vector3.Lerp(swingFrom[i], landing, s) + Vector3.up * (lift * Mathf.Sin(t * Mathf.PI) * modelScale);
                }
                if (gaitW < 1f) pos = Vector3.Lerp(neutralWorld, pos, gaitW);
                if (settleNow) { var home = pos - neutralWorld; home.y = 0f; if (home.magnitude > .06f) StepDue(i, neutralWorld); }
                if (!walking && gaitW <= 0f) gaitLocked = false;
            }
#if FRONTROOMS_RELAY_V2
            pos = PlantFoot(i, pos, neutralWorld, dt);
#endif
            if (stepU >= 0f) pos = StepFoot(i, pos, neutralWorld);   // V6: over a window's sill
            if (shoveLegW > 0f && i == shoveSide) pos = Vector3.Lerp(pos, shoveFootW, shoveLegW);   // the chairs: the boot's sweep
            footTarget[i] = transform.InverseTransformPoint(pos);
            lastFootPhase[i] = p;
        }
        if (settleNow) settleArmed = false;
        SolveLeg(bThighL, bShinL, bFootL, bToeL, footTarget[0]);
        SolveLeg(bThighR, bShinR, bFootR, bToeR, footTarget[1]);
    }

    void SolveLeg(int thigh, int shin, int foot, int toe, Vector3 target)
    {
        var hip = P[thigh];
        var kneeKey = P[shin];
        var ankleKey = P[foot];
        var toeOff = toe >= 0 ? P[toe] - ankleKey : Vector3.zero;
        var to = target - hip;
        var dist = to.magnitude;
        if (dist < 1e-4f) return;
        var dir = to / dist;
        var dMin = Mathf.Abs(thighLen - shinLen) + 1e-3f;
        var dMax = thighLen + shinLen - 1e-3f;
        var d = Mathf.Clamp(dist, dMin, dMax);
        var cosA = Mathf.Clamp((thighLen * thighLen + d * d - shinLen * shinLen) / (2f * thighLen * d), -1f, 1f);
        var sinA = Mathf.Sqrt(1f - cosA * cosA);
        var pole = (kneeKey - hip) - dir * Vector3.Dot(kneeKey - hip, dir);
        if (pole.sqrMagnitude < 1e-6f) pole = forward - dir * Vector3.Dot(forward, dir);
        pole.Normalize();
        var knee = hip + dir * (thighLen * cosA) + pole * (thighLen * sinA);
        var ankle = hip + dir * d;
        var gThigh = Quaternion.FromToRotation(kneeKey - hip, knee - hip);
        var gShin = Quaternion.FromToRotation(ankleKey - kneeKey, ankle - knee);
        R[thigh] = gThigh * R[thigh]; D[thigh] = gThigh * D[thigh];
        R[shin] = gShin * R[shin]; D[shin] = gShin * D[shin];
        P[shin] = knee;
        P[foot] = ankle;
        if (toe >= 0) P[toe] = ankle + toeOff;
    }

    // ------------------------------------------------------------------ lens
    void ApplyLens()
    {
        var level = lens.Level;
        if (Mathf.Abs(level - lastLensLevel) > .0005f)
        {
            lastLensLevel = level;
            var c = FrontRoomsRelayLens.FullEmission.linear * level;
            block.Clear();
            block.SetVector(EmissionColorId, new Vector4(c.r, c.g, c.b, 1f));
            for (var i = 0; i < renderers.Length; i++)
                if (renderers[i] != null && lensSlot[i]) renderers[i].SetPropertyBlock(block, LensMaterialIndex);
        }
        if (lensLight != null)
        {
            var on = lens.LightOn;
            if (lensLight.enabled != on) lensLight.enabled = on;
            if (on)
            {
                lensLight.intensity = lens.LightIntensity;
                lensLight.range = lens.LightRange;
                var lp = LocatorModel(locLens);
                var ld = LocatorDir(locLens);
                // just ahead of the opening: behind it, the hem would catch the spot at 10 cm and turn into a white bezel
                lensLight.transform.SetPositionAndRotation(transform.TransformPoint(lp + ld * .03f), transform.rotation * Quaternion.LookRotation(ld, up));
            }
        }
    }

    // ------------------------------------------------------------------ contacts
    void Contacts(float dt, bool moving, float d, bool playing, FrontRoomsRelayRig.MotionState state)
    {
        // Step: every boot that lands (the gait's, a step on the spot as it turns, a rescue, the feet home as it stops), StepLeadSeconds
        // before it does, where it lands
        if (onStep != null && dt > 0f)
            for (var i = 0; i < 2; i++)
                if (stepDue[i]) { stepDue[i] = false; onStep(i, stepAt[i]); }
        // CeilingBrush: at the step's peak (mid-swing) while pinned and moving, >= 0.5 s apart
        brushCooldown -= dt;
        var midSwing = false;
        for (var i = 0; i < 2; i++) if (!stance[i] && gaitLocked) midSwing = true;
        if (PressesCeiling && moving && speed > .2f && midSwing && brushArmed && brushCooldown <= 0f)
        {
            brushCooldown = .5f;
            brushArmed = false;
            var top = transform.TransformPoint(LocatorModel(topMarkers[topMarkers.Length - 1]));
            top.y = transform.position.y + smoothHeight;
            onBrush?.Invoke(top);
        }
        if (!midSwing) brushArmed = true;

        // Squeeze: real contact with the jamb (overlap spheres at 10 Hz), again each +0.3 of DoorSqueeze
        if (d <= .01f)
        {
            squeezeRaised = false;
            squeezeContact = false;
            squeezeTimer = 0f;
            return;
        }
        if (playing)
        {
            squeezeTimer -= dt;
            if (squeezeTimer <= 0f)
            {
                squeezeTimer = .1f;
                if (Probe(LocatorModel(locShoulderR), .12f) || Probe(LocatorModel(locHoodCentre), .18f) || Probe(LocatorModel(locHips), .15f))
                    squeezeContact = true;
            }
        }
        var raise = false;
        if (!squeezeRaised) raise = squeezeContact || d > .5f || !playing;
        else if (d >= squeezeRaisedAt + .3f) raise = true;
        if (raise)
        {
            squeezeRaised = true;
            squeezeRaisedAt = Mathf.Max(d, .01f);
            var point = squeezeContact ? squeezePoint : transform.position + Vector3.up * 1.5f;
            onSqueeze?.Invoke(point, d);
        }
    }

    bool Probe(Vector3 model, float radius)
    {
        var w = transform.TransformPoint(model);
        var n = Physics.OverlapSphereNonAlloc(w, radius * modelScale, overlap, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = overlap[i];
            if (c == null || c is CharacterController) continue;
            if (c.transform.IsChildOf(transform.parent != null ? transform.parent : transform)) continue;
            squeezePoint = c.ClosestPoint(w);
            return true;
        }
        return false;
    }

    // ------------------------------------------------------------------ glass mirror
    /// <summary>Ray-traced glass (G14) registers MeshRenderers only: in Play on a supported Mac a hidden baked mirror stands in.</summary>
    public void EnsureGlassMirror()
    {
        if (!Application.isPlaying || mirror != null) return;
        mirror = FrontRoomsRelayGlassMirror.Create(this);
    }

    public SkinnedMeshRenderer MirrorSource()
    {
        if (renderers == null) return null;
        foreach (var r in renderers) if (r != null && r.name.EndsWith("_LOD1", StringComparison.Ordinal)) return r;
        return renderers.Length > 0 ? renderers[0] : null;
    }

    // ------------------------------------------------------------------ the caster chairs (Red 12-19 19:38:16, clip pass)
    // Chairs (FrontRoomsCasterChair) feel the live bodies' legs and roll off them; the rig asks for a boot sweep of a chair that
    // stands between the Relay and the spot it looks into (a desk's), during the look.
    public static readonly List<FrontRoomsRelayBody> Bodies = new List<FrontRoomsRelayBody>(2);

    // Edit mode calls no OnEnable / OnDisable on this script: Bind registers it too, OnDestroy and the chairs (which skip bodies not
    // active and enabled, and drop destroyed ones) keep the list right.
    void OnEnable() { if (!Bodies.Contains(this)) Bodies.Add(this); }
    void OnDisable() { if (Application.isPlaying) Bodies.Remove(this); }

    /// <summary>World ground velocity (m/s, flat) as measured from the root's moves.</summary>
    public Vector3 GroundVelocity => velocityDir * speed;

    /// <summary>The legs as world capsules (thigh, shin, foot to toe, each side): ends into a / b, radii into r (each at least 6
    /// long); the count. The radii are measured on the mesh at Bind.</summary>
    public int LegCapsules(Vector3[] a, Vector3[] b, float[] r)
    {
        if (set == null || a == null || b == null || r == null || a.Length < 6 || b.Length < 6 || r.Length < 6) return 0;
        var k = 0;
        for (var side = 0; side < 2; side++)
        {
            var th = side == 0 ? bThighL : bThighR;
            var sh = side == 0 ? bShinL : bShinR;
            var ft = side == 0 ? bFootL : bFootR;
            var to = side == 0 ? bToeL : bToeR;
            if (th < 0 || sh < 0 || ft < 0) continue;
            a[k] = transform.TransformPoint(P[th]); b[k] = transform.TransformPoint(P[sh]); r[k] = legR[side * 3] * Wpm; k++;
            a[k] = transform.TransformPoint(P[sh]); b[k] = transform.TransformPoint(P[ft]); r[k] = legR[side * 3 + 1] * Wpm; k++;
            a[k] = transform.TransformPoint(P[ft]); b[k] = transform.TransformPoint(to >= 0 ? P[to] : P[ft]); r[k] = legR[side * 3 + 2] * Wpm; k++;
        }
        return k;
    }

    readonly float[] legR = { .22f, .153f, .16f, .22f, .153f, .16f };

    /// <summary>The shove, the chair-side boot sweeping the chair's base aside during the look (a hand on the backrest needs the hips
    /// 0.46 m lower and a 20 deg stoop, which puts the hood into the chair in 56-70 % of shoves: research/chair_design.md 2.4). Seconds
    /// from the look's start: ShoveCommit (it has turned to the spot), the foot lifts to its wind-up and the hips dip ShoveDip m and lean
    /// ShoveLean m over the planted foot by ShoveWound, contact at ShoveContact (the chair is shoved, FrontRoomsChairPush.RelayShove), the
    /// sweep through ShoveFollow m by ShoveSwept, the foot back on the floor and the hips up by ShoveSeconds. The hunter is unchanged.</summary>
    public const float ShoveCommit = .25f, ShoveWound = .50f, ShoveContact = .55f, ShoveSwept = .70f, ShoveSeconds = 1.10f;
    public const float ShoveDip = .10f, ShoveDipMax = .25f, ShoveLean = .06f, ShoveFollow = .22f, ShoveLift = .12f, ShoveBaseReach = .28f;
    float shoveDipNow = .10f;                   // model: this shove's dip (the least that lets the boot reach, ShoveDip-ShoveDipMax)
    FrontRoomsCasterChair shoveChair;
    Collider shoveIgnore;
    Vector3 shoveTo, shoveP, shoveA, shoveE;   // world: the lane's end, the push (flat), the ankle at contact and at the sweep's end
    float shoveT = -1f, shoveLegW;
    float shoveCut;                             // > 0: the look ended first (a chase, a walk off, a pull-out): the beat comes out
    const float ShoveCutSeconds = .15f;
    int shoveSide;                              // the kicking foot: 0 left, 1 right
    bool shovePushed;
    Vector3 shoveFootW;                         // this frame's foot goal (world) for Legs
    Vector3 shoveShift;                         // model: the dip and the lean (Legs keeps the planted boot out of it)

    /// <summary>Shove a chair out of the lane to <paramref name="toward"/> (world) with the boot on its side. Ignored while a pull-out
    /// runs or another shove is under way, when neither side of the lane is free, or when the boot cannot reach the base.</summary>
    public bool ShoveChair(FrontRoomsCasterChair chair, Vector3 toward)
    {
        if (chair == null || set == null || shoveT >= 0f || pullW > 0f) return false;
        var me = transform.position;
        var p = chair.AsideDirection(me, toward, 1.0f, out var free);
        if (!free || p.sqrMagnitude < 1e-6f) return false;
        p.y = 0f;
        p.Normalize();
        // the foot on the lane's side of the base (an inside-foot sweep, never across the body): the hip nearer the ankle's goal across
        var a = ShoveAnkle(chair, p);
        var aL = transform.InverseTransformPoint(a);
        var dL = Mathf.Abs(Vector3.Dot(aL - P[bThighL], left));
        var dR = Mathf.Abs(Vector3.Dot(aL - P[bThighR], left));
        var side = dL <= dR ? 0 : 1;
        // the dip that lets the leg (at 97 % of its length) reach the goal, 0.10-0.25 m; beyond that no beat
        var hip0 = P[side == 0 ? bThighL : bThighR];
        var reach = (thighLen + shinLen) * .97f;
        var flat = aL - hip0;
        var down = Vector3.Dot(flat, up);
        flat -= up * down;
        var h2 = reach * reach - flat.sqrMagnitude;
        if (h2 <= 0f) return false;
        var dip = Mathf.Clamp(-down - Mathf.Sqrt(h2), ShoveDip / Wpm, ShoveDipMax / Wpm);
        if (new Vector3(flat.x, -down - dip, flat.z).magnitude > reach + 1e-3f && (-down - dip) > Mathf.Sqrt(h2) + 1e-3f) return false;
        shoveDipNow = dip;
        shoveChair = chair;
        shoveIgnore = chair.GetComponent<Collider>();
        shoveTo = toward;
        shoveP = p;
        shoveSide = side;
        shoveT = 0f;
        shoveCut = 0f;
        shovePushed = false;
        return true;
    }

    // The ankle's goal at contact: the boot's side on the base's side that faces the lane (the base's tips at 0.318 m), the ankle about
    // 0.16 m up so the sole clears the carpet.
    Vector3 ShoveAnkle(FrontRoomsCasterChair chair, Vector3 p)
    {
        var c = chair.transform.position - p * ShoveBaseReach + Vector3.up * .10f;
        return c - p * .10f + Vector3.up * .06f;
    }

    /// <summary>The shove's time (s, -1 none), and whether the chair was pushed.</summary>
    public float ShoveTime => shoveT;
    public bool ShovePushed => shovePushed;
    /// <summary>The chair this body's boot is sweeping now (null: none): the sweep owns that contact's cause and sound (the chair still
    /// gives way to the boot, silently).</summary>
    public FrontRoomsCasterChair ShovingChair => shoveT >= 0f ? shoveChair : null;

    // After the pin (with the pull-out's place in Tick): the dip and the lean (positions), and this frame's foot goal for Legs.
    void ShoveLayer(float dt, FrontRoomsRelayRig.MotionState state)
    {
        shoveShift = Vector3.zero;
        shoveLegW = 0f;
        if (shoveT < 0f) return;
        shoveT += dt;
        // (its walk in still reads in speed as the look begins, a fifth of a second: by ShoveCommit it stands)
        if (shoveCut > 0f || state != FrontRoomsRelayRig.MotionState.IdleListen || pullW > 0f || speed > .5f && shoveT > ShoveCommit) shoveCut += dt;
        if (shoveChair == null || shoveT >= ShoveSeconds || shoveCut >= ShoveCutSeconds) { EndShove(); return; }
        var keep = 1f - Smooth(0f, ShoveCutSeconds, shoveCut);
        var t = shoveT;
        var dip = Smooth(ShoveCommit, ShoveWound, t) * (1f - Smooth(ShoveSwept, ShoveSeconds, t)) * keep;
        if (dip > 0f)
        {
            // down, and over the planted foot (away from the kicking one)
            shoveShift = -up * (shoveDipNow * dip) + left * ((shoveSide == 1 ? 1f : -1f) * ShoveLean / Wpm * dip);
            ShiftSubtree(subPelvis, shoveShift);
        }
        if (!shovePushed)
        {
            shoveA = ShoveAnkle(shoveChair, shoveP);
            shoveE = shoveA + shoveP * ShoveFollow;
        }
        var wind = shoveA - shoveP * .12f + Vector3.up * .05f;
        if (!shovePushed && t >= ShoveContact && shoveCut <= 0f)
        {
            shovePushed = true;
            var lane = shoveChair.ClearOfLane(transform.position, shoveTo, FrontRoomsRelayRig.ShoveCorridor, shoveP);
            var v0 = Mathf.Clamp(Mathf.Sqrt(2f * FrontRoomsCasterChair.Friction * lane), .6f, 2.0f);
            var spin = (Vector3.Dot(Vector3.Cross(shoveTo - transform.position, shoveP), Vector3.up) >= 0f ? 1f : -1f) * 60f;
            shoveChair.Shove(shoveP * v0, spin, FrontRoomsChairPush.RelayShove, shoveA + shoveP * .10f - Vector3.up * .06f);
        }
        Vector3 goal;
        if (t < ShoveWound) { var s = Smooth(ShoveCommit, ShoveWound, t); goal = wind + Vector3.up * (ShoveLift * 4f * s * (1f - s)); shoveLegW = s; }
        else if (t < ShoveContact) { goal = Vector3.Lerp(wind, shoveA, Smooth(ShoveWound, ShoveContact, t)); shoveLegW = 1f; }
        else if (t < ShoveSwept) { goal = Vector3.Lerp(shoveA, shoveE, Smooth(ShoveContact, ShoveSwept, t)); shoveLegW = 1f; }
        else { var s = Smooth(ShoveSwept, ShoveSeconds, t); goal = shoveE + Vector3.up * (.08f * 4f * s * (1f - s)); shoveLegW = 1f - s; }
        shoveLegW *= keep;
        shoveFootW = goal;
    }

    void EndShove()
    {
        shoveT = -1f;
        shoveCut = 0f;
        shoveChair = null;
        shoveIgnore = null;
    }

    void OnDestroy()
    {
        Bodies.Remove(this);
        if (mirror != null)
        {
            if (Application.isPlaying) Destroy(mirror.gameObject); else DestroyImmediate(mirror.gameObject);
        }
    }

    // ------------------------------------------------------------------ test access
    /// <summary>Model-space bone position after the last Tick (tests).</summary>
    public Vector3 BoneModel(string bone) { var i = set != null ? set.IndexOf(bone) : -1; return i >= 0 ? P[i] : Vector3.zero; }
    public Vector3 LensWorld => transform.TransformPoint(LocatorModel(locLens));
    public Vector3 LensDirWorld => transform.TransformDirection(LocatorDir(locLens));
    public float Clearance => clearance;
    /// <summary>Clip pass (tests, the clip probe): what the camera guard found short on the final pose before the stand-off (m),
    /// the stand-off, the walk guard's stand-back, each arm's tuck off a collider (deg), each hand's reach kept in a pull-out (0-1),
    /// the guard hull's vertex count, the head chain's push (m).</summary>
    public float GuardShortfall => guardShort;
    public float StandOffNow => standOff * Wpm;
    public float WalkBack => walkBack;
    public float ArmTuckLeft => armTuck[0];
    public float ArmTuckRight => armTuck[1];
    public float PullReachLeft => pullKept[0];
    public float PullReachRight => pullKept[1];
    public int GuardHullCount => gCount;
    public float HeadPush => headPush * Wpm;
    public float CatchWeight => catchW;
    public float HeadYaw => headYaw;
    public SkinnedMeshRenderer[] Renderers => renderers;
    public Light LensLight => lensLight;
    public int BoneCount => boneCount;
    public float ModelScale => modelScale;
    public Vector3 ModelUp => up;
    public Vector3 ModelForward => forward;
}
