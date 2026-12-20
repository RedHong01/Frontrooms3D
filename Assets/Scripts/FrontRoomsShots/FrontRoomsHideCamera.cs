using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.UI;
using Debug = UnityEngine.Debug;

/// <summary>
/// The hide camera, stage 1 (game visual line, 2026-12-19; Red: the hide animations are not organic and the player's camera changes
/// nothing): going into and coming out of every kind of hide spot from the player's own eye, as key tables
/// (FrontRoomsHideCameraKeys; Documentation/research/hide_animation/10_aaa_reference.md 3.0-3.4, 3.9-3.11), played as a picture-only
/// layer held on the game's rig (IFrontRoomsHeldLayer, FrontRoomsCameraRig.HeldLayer). Gameplay still reads BaseEye only.
/// - Wiring (FrontRoomsPhoneTakeShot's pattern): bound to FrontRoomsRigSlot.Rig at MapRunStarted when the rig holds no layer, unbound
///   at MapRunEnded; a floor change resets it. The hiding line (FrontRooms3DGame.Hide.cs) owns the hide; nothing of it is changed. The
///   layer reads only public members: HideEntering / HideLeaving (a note of the press, before the body moves), HideEnterSecondsFor /
///   HideLeaveSecondsFor, and the Relay's mirror of the phase and spot (FrontRoomsMapHunter.HidePhase / HidingIn, FRONTROOMS_RELAY_V2; no
///   v2, no Relay: the layer stays idle). It copies two of the hiding line's private numbers (GameWalkSpeed, GameWalkCap) and its
///   settle pitch (FrontRoomsHideCameraKeys.AssumedSettlePitch); the batch test watches them. No reflection.
/// - The time rule: the table starts when the walk to the stand point ends (W, as BeginHide makes it) and plays at k = max(0.75,
///   E / gate) game seconds per table second, so its gate key ("counted as entered", "move input back") lands on the game's Hidden
///   frame or EndHide whenever the game's seconds allow; at today's 0.6 / 0.5 the picture finishes up to 0.375 s into Hidden. Past
///   its gate a table with tailScale 1 (the desk's B tables, 12-19) plays at max(k, 1): the picture-only tail after Hidden (the
///   push, the turn, the settle) and the rise after EndHide play as written at every E and L.
/// - The picture: World(path eye) for the position (the walk is the base's own), a rotation spring (14 rad/s, 0.7) on research yaw,
///   pitch and roll, absolute while Entering (the hiding line overwrites the look then) and relative to the player's own look after;
///   FOV offsets from the table. A closet's door gates the clock (In 0.35 until 78 % open, Out 0.40 until 75 %) and its real shut fires
///   the latch beat. A path is probed once at the press (a 0.1 m sphere along it, the rig's clamp at the hide's near plane, and
///   camera-only proxies for the parts with no collider: the desk's cross brace and rails); when every candidate is blocked, and at
///   an undressed desk (its knee is not probed: a bin there is drawn with no collider), the move is the dip to black and the cut,
///   as at camera motion 0 (never the base's own slide, which goes through the desk top).
/// - A closet (the steel two-door wardrobe, H-A, Red 12-19 18:37) brings its own numbers (FrontRoomsHideCloset); none are kept here. The
///   frame stands in the middle of the moving door's opening, on the door plane (OpeningWorld); the turn goes toward that door's hinge;
///   the near plane's band is the cabinet and the door's sweep; inside its Inner the door never reaches the eye. The stand point lies
///   0.2125 m to one side of the opening's middle (a lesson closet's in front of it) and the hidden eye 0.0375 m to the other; sw and hw
///   carry the tables across, and the eye meets the door plane within 4 cm of the middle. Nothing of the cabinet, its moving door
///   included, ever comes nearer to the eye than the shut doors do at rest, 0.106 m (HideBack less a door's thickness): in, out, and
///   back in from a way out (FrontRoomsInteractionWork/clip/land_hide_ha/work/cam/prove_ha.py).
/// - The desk (B, the standard crawl, Red 12-19, W/structures_assets/hide_cam/b_desk_spec.md; end pose D-B, Red 12-19 18:37): look
///   down, one knee, the other, both hands, duck under the edge (the occlusion key 1.40 is the gate), one push, the turn in three
///   60 degree segments, the legs in; lying along the knee, the head at the open end turned to the room
///   (FrontRoomsHideDress.OfficeDeskHideEye). The tables are written with the open end at +x and resolve with the hidden eye's side.
///   LEAVE in its tail (from the first Hidden frame to Rest) builds a back-out from the current picture: BACK (out under the edge
///   the way it came, then up while the head turns the rest of the way), TURN-OUT (the head to the room, then DeskOut) or DeskOut;
///   never a spin or a carry.
/// - The stand eye is where the hide stands the body (FrontRooms3DGame.HideStandFeet: the stand point raised by the body's skin),
///   and the way out ends at FrontRooms3DGame.HideWayOutFeet (beside a chair the dress rolled onto the stand point).
/// - Camera motion: 1 everything; 0.5 the same path with roll and FOV halved; 0 a dip to black and a cut (research 3.1): the move's
///   hold from the press frame, its end picture from the full-black frame, so the layer moves the picture on that frame only.
/// - Every discontinuity (LEAVE in the In move's lag, a hide cut short, a moved spot, a shot, a motion change, the turn to the player's
///   own look) blends with a carry: the difference between the picture the old rule gives this frame and the new one, faded over
///   0.25 s (pose) and 0.4 s (FOV). A big carry fades longer so it never turns faster than CarryMaxTurn or moves faster than
///   CarryMaxSpeed (LEAVE on the first Hidden frame at today's constants carries about 125 degrees). A carry is camera motion: none
///   runs at camera motion 0 and none starts in a cut move (the picture steps).
/// - The near plane goes to 0.02 m (FrontRoomsInspect.PeekNear) in a closet's band (its shut doors are 0.106 m ahead of the hidden eye:
///   never cut; the rig's clamp passes the moving door by while the camera stays inside the closet) and in a desk's band (the rig's
///   clamp sphere grows with the near plane, FrontRoomsCameraRig.ClampRadiusFor: at 0.02 it is 0.1 m on every screen, so the B
///   crawl's 0.124 m under the apron is never held). Put back only while it is still ours.
/// - No allocation per frame: static buffers, preallocated paths, a dip overlay made once. Logs: "HIDECAM \u00b7 ..." lines.
/// ASCII only, no tuples (RULES 13).
/// </summary>
public sealed class FrontRoomsHideCamera : IFrontRoomsHeldLayer
{
    // ---------------------------------------------------------------- tools and listeners

    /// <summary>Tools: false = today's camera exactly (the harness's _base films). A move under way is dropped at once.</summary>
    public static bool Enabled = true;
    /// <summary>Tools: the time rule's floor (game seconds per table second); below 0: MinTimeScale (0.75).</summary>
    public static float MinTimeScaleForTools = -1f;
    /// <summary>The batch test's fake hide (phase and spot); null = the Relay's mirror.</summary>
    public static Func<FrontRoomsHideCamState> StateForTools;
    static FrontRoomsHideCamDebug last;
    /// <summary>The bound layer as of its last Apply (tools, the harness's hide.tsv).</summary>
    public static FrontRoomsHideCamDebug Last { get { return last; } private set { last = value; } }
    /// <summary>0 out .. 1 in (the path's Hw; 1 at rest): the post's exposure may read it later (research 3.2: -0.3 EV).</summary>
    public static float Inside01 { get; private set; }
    /// <summary>Contact frames of the hide camera, raised inside the rig's Tick (as FrontRoomsDoorShot.Beat). Sound binds by name.
    /// Subscribe later than SubsystemRegistration (BeforeSceneLoad, AfterSceneLoad, MapRunStarted or OnEnable): Install clears it.</summary>
    public static event Action<FrontRoomsHideCamBeat, FrontRoomsHideSpot> Beat;

    // ---------------------------------------------------------------- numbers

    /// <summary>The time rule's floor: never faster than 1.33 times the research.</summary>
    public const float MinTimeScale = .75f;
    /// <summary>Copies of the hiding line's private walk speed (FrontRooms3DGame.cs Walk) and its walk cap (FrontRooms3DGame.Hide.cs
    /// BeginHide): W = Min(cap, flat distance / speed), bit for bit. The batch test watches the speed.</summary>
    public const float GameWalkSpeed = 3.2f, GameWalkCap = .6f;
    /// <summary>The FOV the tables are written at (absolute); the layer adds fov - DesignFov.</summary>
    public const float DesignFov = 76f;
    /// <summary>The look catches the table's first key over max(W, this); a layer joined mid-hide ramps to the rest FOV over FollowRamp.</summary>
    public const float LookCatchSeconds = .25f, FollowRamp = FrontRoomsShotTimings.MinFovChangeSeconds;
    /// <summary>A carry fades over these (pose, FOV); a big one longer, so its fade never turns or moves faster than these.</summary>
    public const float CarryPoseSeconds = .25f, CarryFovSeconds = FrontRoomsShotTimings.MinFovChangeSeconds, CarryMaxTurn = 600f, CarryMaxSpeed = 4f;
    /// <summary>The rotation spring (research 3.1: about 0.1 s of lag) on game time, substeps a second; settled below these.</summary>
    public const float SpringOmega = 14f, SpringZeta = .7f, SpringSubsteps = 120f, SettleDegrees = .01f, SettleDegreesPerSecond = .1f;
    /// <summary>Camera motion 0: half the dip to black.</summary>
    public const float DipHalf = .06f;
    /// <summary>The clamp sweeps from the last picture while it is this near the eye, else from the eye (a teleport). The farthest
    /// honest lag: the body out at a stand point 1.25 m out or beside a chair while the picture is still under the desk, 2.73 m (at
    /// 1.5 m a LEAVE late in the turn swept from the standing eye and stuck on the desk's top for a frame: H6c, 12-19).</summary>
    public const float ClampReach = 2.8f;
    /// <summary>The probe's step (table seconds).</summary>
    public const float ProbeStep = 1f / 40f;
    /// <summary>The near plane in a closet's band (the inspect peek's).</summary>
    public const float HideNear = FrontRoomsInspect.PeekNear;
    /// <summary>The rest eye's offset from the hidden eye (spot frame), picture only: zero keeps Red's 12-19 louvre view; the research's
    /// closet rest at z -0.40 would be (0, 0, HideBack - 0.40).</summary>
    public static readonly Vector3 RestNudgeCloset = Vector3.zero, RestNudgeDesk = Vector3.zero;
    // A closet's band for the near plane: its own box and its moving door's sweep in front of it, and this much more round them.
    const float ClosetBandMargin = .1f;
    // A storage corner's frame starts this far in front of its hidden feet: its own number, where its tables were fitted to it
    // (FrontRoomsHideSpots.ClosetPeekBack, which it took until the wardrobe, is the closet's HideBack now).
    const float CornerFront = .14f;
    // A desk's band (the spot frame): the knee, the stand tries and the ways out beside them.
    const float DeskBandX = 1.3f, DeskBandTop = 1.9f, DeskBandBack = -.9f, DeskBandFront = 2.2f;
    /// <summary>The body's skin when it has no CharacterController (the batch test's temp body; the player's is 0.03 too).</summary>
    public const float DefaultSkin = .03f;
    /// <summary>The way out's end (FrontRooms3DGame.HideWayOutFeet) is taken when it lies this near the stand feet (its tries reach
    /// 0.86 m); else, or with no note of this leave, the stand feet.</summary>
    public const float WayOutReach = 1f;
    // The desk's origin: the desk top's front edge over the knee's middle, from the hidden feet under D-B's eye (0.271 m in from the
    // front edge, 0.222 m toward the open end).
    static readonly float DeskFrontOverEye = FrontRoomsHideDress.OfficeDeskKnee.max.z - FrontRoomsHideDress.OfficeDeskHideEye.z;
    static readonly float DeskKneeAcrossEye = FrontRoomsHideDress.OfficeDeskHideEye.x - FrontRoomsHideDress.OfficeDeskKnee.center.x;
    // A desk's hidden eye this far off the knee's middle is one-sided (D-B): its tables turn toward that side only.
    const float DeskSideX = .05f;
    // The back-out (B desk, LEAVE in the tail; table seconds): a breath with the roll levelling, the look down at the floor, the eye
    // out from under the edge at BackSpeed, a hold on all fours, the turn in segments of at most TurnSegDegrees (TurnSegSeconds each,
    // TurnGap apart, as the In's); the turn-out's one segment at TurnOutRate, then DeskOut from its head-and-shoulders-out on.
    const float BackLead = .06f, BackFloorPitch = -14f, BackSpeed = .9f, BackHold = .12f, TurnSegSeconds = .30f, TurnSegDegrees = 60f,
        TurnGap = .19f, TurnOutRate = 150f, TurnOutFrom = .30f;
    const int MaxBuiltBeats = 12;
    // Camera-only proxies for parts drawn with no collider (W/structures_assets/hide_cam/b_desk_spec.md 13; the interaction line's
    // r3_spot_geometry 1.1): Kit_OfficeDesk's cross brace, end rails and back rail (desk-local min / max). The probe keeps its sphere
    // off them as off a collider. A closet has none: its jambs, head, sill and doors are solid, and what is only drawn (the louvres, the
    // shut door's lip, the hinges, the coats) lies well clear of the tables' path.
    static readonly Vector3[] DeskProxyMin =
    {
        new Vector3(.185f, .6885f, -.3185f), new Vector3(.6995f, .6605f, -.311f), new Vector3(-.7245f, .6605f, -.311f), new Vector3(-.692f, .6605f, -.3435f),
    };
    static readonly Vector3[] DeskProxyMax =
    {
        new Vector3(.215f, .7105f, .314f), new Vector3(.7245f, .7105f, .311f), new Vector3(-.6995f, .7105f, .311f), new Vector3(.692f, .7105f, -.3185f),
    };
    static readonly string[] DeskProxyNames = { "desk cross brace (no collider)", "desk end rail (no collider)", "desk end rail (no collider)", "desk back rail (no collider)" };

    // ---------------------------------------------------------------- state

    enum Mode : byte { Idle, In, Rest, Out, Settle, Follow }
    enum Kind : byte { Closet, Corner, Desk }
    static readonly string[] ModeNames = { "Idle", "In", "Rest", "Out", "Settle", "Follow" };

    static FrontRoomsMapHunter hunter;
    static FrontRoomsHideCamera bound;
    static bool paused;
    // the press note: HideEntering / HideLeaving fire inside BeginHide / BeginLeaveHide, before the body moves
    static FrontRoomsHideSpot noteSpot;
    static bool noteEntering, noteUsed = true;
    static int noteFrame;
    static Vector3 noteBody;
    static Pose noteEye;
    static float noteDrop;
    static readonly RaycastHit[] hits = new RaycastHit[16];
    static readonly Collider[] overlaps = new Collider[8];
    static readonly Stopwatch watch = new Stopwatch();
    static readonly List<Collider> toolIgnore = new List<Collider>(4);
    static readonly FrontRoomsHidePath toolPath = new FrontRoomsHidePath();
    static readonly FrontRoomsHideTable[] candTables = new FrontRoomsHideTable[4];
    static readonly int[] candTurns = new int[4];
    // the back-out, built at LEAVE: the builder and its two tables (their gate and beats written at the press)
    static readonly FrontRoomsHidePathBuilder builder = new FrontRoomsHidePathBuilder();
    static readonly FrontRoomsHideTable BackTable = new FrontRoomsHideTable { name = "desk_back", tailScale = 1f, beats = new FrontRoomsHideBeatAt[MaxBuiltBeats] };
    static readonly FrontRoomsHideTable TurnOutTable = new FrontRoomsHideTable { name = "desk_turnout", tailScale = 1f, beats = new FrontRoomsHideBeatAt[MaxBuiltBeats] };
    // the dip overlay (made once, when first needed)
    static GameObject dipRoot;
    static Image dipImage;
    static float dipShown;

    readonly FrontRoomsCameraRig rig;
    readonly Transform body;
    readonly Camera cam;
    // the body's controller (its skin raises the stand feet: FrontRooms3DGame.HideStandFeet), found once
    CharacterController bodyController;
    float skin = DefaultSkin;
    Mode mode;
    FrontRoomsHideSpot spot;
    Kind kind;
    FrontRoomsHideCloset closet;
    // the spot frame and the eyes in it; the Out move's stand feet (the way out's end) while it is set
    Vector3 origin, ex, ez, standEye, hideEye, outFeet;
    float yawIn, yawOut, standDrop;
    bool outFeetSet;
    // the move's path and the probe's scratch (swapped when a candidate wins); spare holds DeskOut for a turn-out being built
    FrontRoomsHidePath path = new FrontRoomsHidePath(), scratch = new FrontRoomsHidePath();
    readonly FrontRoomsHidePath spare = new FrontRoomsHidePath();
    bool hasPath, fellBack, rel, outEnded, doneLogged;
    bool backIn;   // following the body back in from a way out cut short (the flinch)
    // the way out run back over the body's own flinch: from this table time to 0, in these seconds
    bool backing;
    float backFrom, backClock, backSeconds;
    // LEAVE in a desk's In move: the In table's time then (its path waits in scratch), to go on from when the flinch has run the way out
    // back; -1: LEAVE at rest
    float leaveTau = -1f;
    Vector3 settleFrom;   // the body's eye as the way out became the settle
    // the last LEAVE's form (out, back, turnout) and the written yaw it was built from
    string leaveForm = "";
    float leavePsi;
    // a blocked back-out's cut holds the picture as it was at LEAVE until the dip is black
    bool cutHold;
    Vector3 cutFrom;
    Quaternion cutHoldRot = Quaternion.identity;
    int approachTurn = 1, inTurn;
    string tableName = "";
    // the In clock: the walk, the game's seconds, the scale, the clocks, table time, the beats' table time, the press look
    float walk, enter, k = 1f, inClock, prevClock, tau, beatTau = -1f, lag, psiP, thetaP, probeMs;
    bool first, sameFrame;
    Pose pressEye;
    // the Out clock
    float leave, kOut = 1f, outClock;
    // the door
    bool doorGatePending, gateHeld, seenOpen, latched;
    float gateHeldSeconds;
    FrontRoomsHideBeatAt latchBeat;
    bool hasLatch;
    // the rotation spring (research yaw, pitch, roll)
    readonly float[] sx = new float[3], sv = new float[3], sPrev = new float[3], sTgt = new float[3];
    bool springSettled;
    // the carry (one slot) and its weights this frame
    Vector3 cP;
    Quaternion cQ = Quaternion.identity;
    float cF, cAge, cPoseSeconds = CarryPoseSeconds, kp, kf;
    bool cOn;
    // camera motion 0
    bool cut, cutDone;
    float cutAt, dip;
    // what the last Apply saw
    FrontRoomsHidePhase lastPhase;
    float lastMotion = -1f, followSeconds;
    bool lastInShot;
    // the clamp
    readonly List<Collider> ignore = new List<Collider>(4);
    Vector3 lastPos;
    bool lastPosValid, acted, leafInside;
    // the near plane
    float nearSaved;
    bool nearSet;
    // peaks and beats (logs, Last)
    Quaternion lastRot = Quaternion.identity;
    bool lastRotValid;
    float lastDt, peakSpeed, peakTurn;
    int beats;
    FrontRoomsHideCamBeat lastBeat;

    FrontRoomsHideCamera(FrontRoomsCameraRig rig)
    {
        this.rig = rig;
        var eye = rig != null ? rig.Eye : null;
        body = eye != null ? eye.parent : null;
        cam = eye != null ? eye.GetComponentInChildren<Camera>(true) : null;
        if (body != null) body.TryGetComponent(out bodyController);
        skin = bodyController != null ? bodyController.skinWidth : DefaultSkin;
    }

    // ---------------------------------------------------------------- wiring (FrontRoomsPhoneTakeShot's pattern)

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Install()
    {
        Enabled = true;
        MinTimeScaleForTools = -1f;
        StateForTools = null;
        last = default(FrontRoomsHideCamDebug);
        Inside01 = 0f;
        Beat = null;
        hunter = null;
        bound = null;
        paused = false;
        ClearNote();
        DestroyDip();
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
        FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.HideEntering -= OnHideEntering;
        FrontRooms3DGame.HideEntering += OnHideEntering;
        FrontRooms3DGame.HideLeaving -= OnHideLeaving;
        FrontRooms3DGame.HideLeaving += OnHideLeaving;
    }

    // The game attaches a new rig each run (FrontRoomsRigSlot.Rig is set before MapRunStarted) and TRY AGAIN reloads the scene, so
    // the layer never outlives its rig. A rig that already holds a layer keeps it.
    static void OnMapRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        Unbind();
        hunter = relay;
        var r = FrontRoomsRigSlot.Rig;
        if (r == null || r.HeldLayer != null) return;
        bound = new FrontRoomsHideCamera(r);
        r.HeldLayer = bound;
    }

    static void OnMapRunEnded()
    {
        Unbind();
        hunter = null;
    }

    // A floor change is a teleport (a hide cannot span one): a hard reset.
    static void OnFloorChanged(FrontRoomsMapWorld world, FrontRoomsMapHunter relay, int newFloor)
    {
        hunter = relay;
        if (bound != null) bound.Reset();
    }

    static void OnPaused(bool isPaused)
    {
        paused = isPaused;
        ShowDip(dipShown);
    }

    static void OnHideEntering(FrontRoomsHideSpot s) { Note(s, true); }

    static void OnHideLeaving(FrontRoomsHideSpot s) { Note(s, false); }

    static void Note(FrontRoomsHideSpot s, bool entering)
    {
        if (bound == null || s == null) return;
        noteSpot = s;
        noteEntering = entering;
        noteUsed = false;
        noteFrame = Time.frameCount;
        noteBody = bound.body != null ? bound.body.position : Vector3.zero;
        noteEye = bound.rig.BaseEye;
        noteDrop = bound.rig.StanceDrop;
    }

    static void ClearNote()
    {
        noteSpot = null;
        noteUsed = true;
        noteFrame = 0;
    }

    static void Unbind()
    {
        if (bound == null) return;
        bound.Reset();
        if (bound.rig != null && ReferenceEquals(bound.rig.HeldLayer, bound)) bound.rig.HeldLayer = null;
        bound = null;
    }

    /// <summary>The batch test: bind to a rig without a run (null when the rig holds another layer).</summary>
    public static FrontRoomsHideCamera BindForTools(FrontRoomsCameraRig r)
    {
        Unbind();
        if (r == null || r.HeldLayer != null) return null;
        bound = new FrontRoomsHideCamera(r);
        r.HeldLayer = bound;
        return bound;
    }

    public static void UnbindForTools() { Unbind(); }

    // ---------------------------------------------------------------- the rig's calls

    public bool Apply(float dt, float motion, Pose baseEye, bool inShot, ref Vector3 position, ref Quaternion rotation, ref float fov,
        ref Vector3 clampFrom, ref bool lockLook)
    {
        lockLook = false;   // stage 1 never holds the look (the hook is stage 2's)
        acted = false;
        leafInside = false;
        lastDt = dt;
        FrontRoomsHideSpot stateSpot;
        var phase = ReadState(out stateSpot);
        if (!Enabled)
        {
            if (mode != Mode.Idle || cOn || nearSet || dip > 0f) Reset();
            Track(phase, motion, inShot);
            return false;
        }
        if (lastMotion < 0f)
        {
            lastMotion = motion;
            lastInShot = inShot;
        }

        // 1. This frame under the rules in force (last frame's phase, motion and shot), and that picture with the carry already
        //    running: what the camera shows when nothing changes, and where a carry that starts this frame starts from (so a carry is
        //    zero when nothing jumps).
        Advance(dt, lastPhase);
        Vector3 eP;
        Quaternion eQ;
        float eF;
        bool eHold;
        Evaluate(baseEye, lastPhase, lastMotion, lastInShot, out eP, out eQ, out eF, out eHold);
        var oP = eP;
        var oQ = eQ;
        var oF = eF;
        // No carry runs at camera motion 0 (a carry is camera motion): one still fading from a higher setting is dropped.
        if (motion <= 0f) cOn = false;
        if (cOn)
        {
            cAge += dt;
            CarryWeights();
            oP += cP * kp;
            oQ = Quaternion.Slerp(Quaternion.identity, cQ, kp) * oQ;
            oF += cF * kf;
        }

        // 2. Transitions.
        var request = false;
        var changed = false;
        Transitions(dt, phase, stateSpot, baseEye, motion, inShot, ref request, ref changed);

        // 3. The picture under the rules now in force, and the carry.
        var tP = eP;
        var tQ = eQ;
        var tF = eF;
        var hold = eHold;
        if (changed) Evaluate(baseEye, phase, motion, inShot, out tP, out tQ, out tF, out hold);
        // Nor does one start at motion 0 or into or inside a cut move (latched for the move): there the picture steps to the new
        // rule's. Started from this frame's old picture, it would follow the base that already moved and creep after the cut.
        if (request && !cut && motion > 0f)
        {
            var dP = oP - tP;
            var dQ = oQ * Quaternion.Inverse(tQ);
            var dF = oF - tF;
            if (cOn || dP.sqrMagnitude > 1e-10f || Mathf.Abs(dF) > 1e-4f || !TinyRotation(dQ))
            {
                cP = dP;
                cQ = dQ;
                cF = dF;
                cAge = 0f;
                cOn = true;
                cPoseSeconds = CarrySecondsFor(dP, dQ);
                CarryWeights();
            }
        }
        if (cOn)
        {
            tP += cP * kp;
            tQ = Quaternion.Slerp(Quaternion.identity, cQ, kp) * tQ;
            tF += cF * kf;
            if (kp <= 0f && kf <= 0f) cOn = false;
        }

        // 4. Beats, the door's latch, the dip, the near plane, the tools' view.
        FireBeats();
        DoorLatch();
        ShowDip(dip);
        var any = mode != Mode.Idle || cOn || hold;
        var zero = tP.sqrMagnitude < 1e-12f && Mathf.Abs(tF) < 1e-5f && TinyRotation(tQ);
        UpdateNear(baseEye.position + tP);
        UpdateInside();
        UpdateLast(tP, tF);
        if (!any || zero)
        {
            lastRotValid = false;
            return false;
        }

        // 5. Out to the rig.
        position += tP;
        rotation = tQ * rotation;
        fov += tF;
        if (hold) clampFrom = position;   // a cut's hold: these poses are checked, no sweep
        else if (tP.sqrMagnitude < 1e-6f) clampFrom = baseEye.position;   // as today: the walk, the rest pose
        else clampFrom = lastPosValid && (lastPos - baseEye.position).sqrMagnitude < ClampReach * ClampReach ? lastPos : baseEye.position;
        leafInside = kind == Kind.Closet && closet != null && closet.Leaf != null && BehindDoor(clampFrom) && BehindDoor(position);
        if (lastRotValid && dt > 0f)
        {
            var turnRate = Quaternion.Angle(lastRot, rotation) / dt;
            if (turnRate > peakTurn) peakTurn = turnRate;
        }
        lastRot = rotation;
        lastRotValid = true;
        last.peakTurn = peakTurn;
        acted = true;
        return true;
    }

    public bool ClampIgnores(Collider c)
    {
        if (!acted || c == null) return false;
        for (var i = 0; i < ignore.Count; i++)
            if (ignore[i] == c) return true;
        // Inside the closet the moving door can never reach the eye (it swings out); only the 0.1 m sphere could touch it.
        return leafInside && closet != null && closet.Leaf != null && c.transform.IsChildOf(closet.Leaf);
    }

    public void Rendered(bool applied, Vector3 renderedAt)
    {
        if (applied && lastPosValid && lastDt > 0f)
        {
            var speed = (renderedAt - lastPos).magnitude / lastDt;
            if (speed > peakSpeed) peakSpeed = speed;
            last.peakSpeed = peakSpeed;
        }
        lastPos = renderedAt;
        lastPosValid = applied;
    }

    public void Reset()
    {
        mode = Mode.Idle;
        spot = null;
        closet = null;
        hasPath = fellBack = rel = outEnded = doneLogged = outFeetSet = cutHold = backing = false;
        inTurn = 0;
        tableName = "";
        leaveForm = "";
        tau = 0f;
        beatTau = -1f;
        inClock = prevClock = outClock = 0f;
        doorGatePending = gateHeld = seenOpen = latched = hasLatch = false;
        gateHeldSeconds = 0f;
        for (var i = 0; i < 3; i++) sx[i] = sv[i] = sPrev[i] = sTgt[i] = 0f;
        springSettled = false;
        cOn = false;
        cP = Vector3.zero;
        cQ = Quaternion.identity;
        cF = cAge = kp = kf = 0f;
        ignore.Clear();
        lastPosValid = acted = leafInside = false;
        RestoreNear();
        cut = cutDone = false;
        dip = 0f;
        ShowDip(0f);
        followSeconds = 0f;
        lastRotValid = false;
        peakSpeed = peakTurn = 0f;
        last = default(FrontRoomsHideCamDebug);
        last.beats = beats;   // the beat count stays monotonic for the bound layer (tools diff it)
        last.lastBeat = lastBeat;
        Inside01 = 0f;
        ClearNote();
    }

    // ---------------------------------------------------------------- reading the hide (no snapshot yet, no reflection)

    // The phase and spot: the tools' fake, else the Relay's mirror (the game copies them every frame in HideKeepUp and at once in
    // SetHidePhase, so the rig's Tick sees this frame's). When the hiding line's snapshot lands (HidePhaseNow, HideSpotNow,
    // HidePhaseSeconds, HideWalkSecondsNow), read it here and take W from it: nothing else changes.
    static FrontRoomsHidePhase ReadState(out FrontRoomsHideSpot s)
    {
        if (StateForTools != null)
        {
            var st = StateForTools();
            s = st.spot;
            return s == null ? FrontRoomsHidePhase.None : st.phase;
        }
#if FRONTROOMS_RELAY_V2
        if (hunter != null)
        {
            s = hunter.HidingIn;
            return s == null ? FrontRoomsHidePhase.None : hunter.HidePhase;
        }
#endif
        s = null;
        return FrontRoomsHidePhase.None;
    }

    // H:622's rule: HidePublish may swap the spot object for the same place.
    static bool SamePlace(FrontRoomsHideSpot a, FrontRoomsHideSpot b) =>
        a != null && b != null && (a.HidePoint - b.HidePoint).sqrMagnitude < .0025f;

    static bool FreshNote(FrontRoomsHideSpot s, bool entering) =>
        !noteUsed && noteSpot != null && noteEntering == entering && noteFrame >= Time.frameCount - 1 && SamePlace(noteSpot, s);

    void Track(FrontRoomsHidePhase phase, float motion, bool inShot)
    {
        lastPhase = phase;
        lastMotion = motion;
        lastInShot = inShot;
    }

    // ---------------------------------------------------------------- transitions (in order)

    void Transitions(float dt, FrontRoomsHidePhase phase, FrontRoomsHideSpot stateSpot, Pose baseEye, float motion, bool inShot,
        ref bool request, ref bool changed)
    {
        // Any change of phase: the picture under the new phase (a carry, zero when nothing jumps).
        if (phase != lastPhase) request = changed = true;
        // The spot changed under a move: another place is a new spot (follow it); the same place another object (rebind quietly).
        if (mode != Mode.Idle && mode != Mode.Settle && stateSpot != null && !ReferenceEquals(stateSpot, spot))
        {
            if (!SamePlace(stateSpot, spot))
            {
                StartFollow(stateSpot);
                request = changed = true;
            }
            else
            {
                var was = standEye;
                Bind(stateSpot, standDrop);
                if ((standEye - was).sqrMagnitude > .0004f) request = true;
                changed = true;
            }
        }
        // Going in: the phase turns Entering, or a fresh note of this entry (EndHide and a new HIDE in one frame).
        if (phase == FrontRoomsHidePhase.Entering && stateSpot != null && (lastPhase == FrontRoomsHidePhase.None || FreshNote(stateSpot, true)))
        {
            BeginIn(stateSpot, baseEye, motion, dt);
            request = changed = true;
        }
        // In, the phase past Entering: the rotation turns relative (the player's own look); zero when the base settled as assumed.
        else if (mode == Mode.In && phase != FrontRoomsHidePhase.Entering && !rel)
        {
            rel = true;
            request = changed = true;
            if (phase == FrontRoomsHidePhase.Hidden)
                Debug.Log("HIDECAM \u00b7 hidden " + spot + ": lag " + F3(hasPath ? Mathf.Max(0f, (path.table.gate - tau) * k) : 0f) + " s (tau " + F3(tau) + ")");
        }
        // Coming out (this covers LEAVE on the first Hidden frame).
        if (phase == FrontRoomsHidePhase.Leaving && stateSpot != null && (lastPhase == FrontRoomsHidePhase.Entering || lastPhase == FrontRoomsHidePhase.Hidden))
        {
            BeginOut(stateSpot, baseEye, motion, dt);
            request = changed = true;
        }
        // Back in from a way out under way (the hiding line's flinch as the Relay's look begins, FrontRooms3DGame.HideFlinchSeconds): the
        // picture runs its way out back to the hidden eye and holds it until the body is there; out of a cut (camera motion 0, a blocked
        // way out) it steps there.
        if (mode == Mode.Out && phase == FrontRoomsHidePhase.Hidden && lastPhase == FrontRoomsHidePhase.Leaving && stateSpot != null)
        {
            changed = true;
            if (cut || !hasPath || fellBack)
            {
                StartFollow(stateSpot);
                backIn = true;
                request = false;
            }
            else
            {
                // the same path back (nothing on it that the way out did not pass), in the time the hiding line gives the body
                backing = true;
                backFrom = tau;
                backClock = 0f;
                backSeconds = Mathf.Max(.12f, FrontRooms3DGame.HideFlinchSeconds * Mathf.Clamp01(outClock / Mathf.Max(.01f, leave)));
            }
        }
        else if (backing && backClock >= backSeconds)
        {
            if (leaveTau >= 0f)
            {
                // LEAVE had cut the way in short, its head still outside the desk: that way in goes on (a straight line from there to the
                // hidden eye went through the desk's front edge: review 12-20)
                Swap();
                backing = outEnded = doneLogged = springSettled = false;
                mode = Mode.In;
                rel = true;
                tableName = path.table.name;
                tau = beatTau = leaveTau;
                sx[1] -= FrontRoomsHideCameraKeys.AssumedSettlePitch;   // BeginOut's offset taken back
                sPrev[1] -= FrontRoomsHideCameraKeys.AssumedSettlePitch;
                sTgt[1] -= FrontRoomsHideCameraKeys.AssumedSettlePitch;
            }
            else
            {
                StartFollow(stateSpot ?? spot);
                backIn = true;
                followSeconds = FollowRamp;   // its picture is the rest's already
            }
            request = changed = true;
        }
        if (phase == FrontRoomsHidePhase.None)
        {
            // EndHide: the rest of the out table rides the body (continuous: the base is at the stand eye on that frame). In a cut the
            // Settle keeps only its clock, so the out table's last beats (the closet's Step, Stand, Settled; the desk's Stand, Settled)
            // still fire for sound: its picture is
            // the base with no carry, so the camera is BaseEye from this frame. When the hiding line leaves the body off the stand eye
            // (a built closet: 3 cm higher) that is the base's own one-frame step, which today's camera shows on the same frame;
            // fading it would be camera motion, which motion 0 turns off.
            if (mode == Mode.Out)
            {
                settleFrom = baseEye.position;
                if (hasPath && tau < path.End) mode = Mode.Settle;
                else
                {
                    GoIdle();
                    Done();
                }
                request = changed = true;
            }
            // A hide cut short (the run's end, a reset of the hiding line): fade out (camera motion 0: one step, no carry).
            else if (mode == Mode.In || mode == Mode.Rest || mode == Mode.Follow)
            {
                GoIdle();
                request = changed = true;
            }
        }
        else if (mode == Mode.Idle && stateSpot != null)
        {
            // Joined mid-phase (Enabled turned on, a reset mid-hide): follow it.
            StartFollow(stateSpot);
            request = changed = true;
        }
        // The moves' own ends.
        if (mode == Mode.In && hasPath && tau >= path.End && phase == FrontRoomsHidePhase.Hidden)
        {
            mode = Mode.Rest;
            request = changed = true;
            Done();
        }
        if (mode == Mode.Out && hasPath && !outEnded && tau >= path.End)
        {
            // Out at its end while still Leaving (held at the stand point by a pull-out): offset 0.
            outEnded = true;
            request = changed = true;
            Done();
        }
        if (mode == Mode.Settle && tau >= path.End)
        {
            GoIdle();
            request = changed = true;
            Done();
        }
        // The motion setting or a shot changed under a move.
        if (mode != Mode.Idle && (Mathf.Abs(motion - lastMotion) > 1e-4f || inShot != lastInShot)) request = changed = true;
        Track(phase, motion, inShot);
    }

    // Idle: no move, so no dip and no cut (a hide cut short at camera motion 0 inside its dip would else keep the black on screen).
    void GoIdle()
    {
        mode = Mode.Idle;
        cut = cutDone = false;
        dip = 0f;
    }

    void StartFollow(FrontRoomsHideSpot s)
    {
        outFeetSet = false;
        Bind(s, 0f);
        mode = Mode.Follow;
        backIn = backing = false;
        hasPath = fellBack = rel = cutHold = false;
        cut = cutDone = false;
        dip = 0f;
        inTurn = 0;
        tableName = "follow";
        followSeconds = 0f;
        CollectIgnores();
    }

    // ---------------------------------------------------------------- the spot frame (research 3.1)

    // x across the opening (+ = the room viewer's right), y up from the floor, z along Out (0 = the door plane or the desk's front edge).
    static void FrameOf(FrontRoomsHideSpot s, out Vector3 o, out Vector3 across, out Vector3 outward, out Kind kindOf)
    {
        outward = s.Out;
        across = Vector3.Cross(outward, Vector3.up);
        if (s.Kind == FrontRoomsHideKind.Desk)
        {
            // the desk top's front edge over the knee's middle, from the hidden feet under D-B's eye (FrontRoomsHideDress
            // .OfficeDeskHideEye, desk-local (0.419, 0.50, 0.110)): 0.271 m out and 0.222 m across (across = desk-local -x)
            kindOf = Kind.Desk;
            o = s.HidePoint + outward * DeskFrontOverEye + across * DeskKneeAcrossEye;
        }
        else if (s.Closet != null)
        {
            // the closet's own: the middle of the moving door's opening, on the door plane (off the planned box's middle and front)
            kindOf = Kind.Closet;
            if (!s.Closet.OpeningWorld(out o, out _, out _, out _, out _)) o = s.Doorway.position;
        }
        else
        {
            kindOf = Kind.Corner;
            o = s.HidePoint + outward * CornerFront;
        }
        o.y = s.HidePoint.y;
    }

    static Vector3 ToFrame(Vector3 o, Vector3 across, Vector3 outward, Vector3 p)
    {
        var d = p - o;
        return new Vector3(Vector3.Dot(d, across), d.y, Vector3.Dot(d, outward));
    }

    static Vector3 ToWorld(Vector3 o, Vector3 across, Vector3 outward, Vector3 q) => o + across * q.x + Vector3.up * q.y + outward * q.z;

    Vector3 World(Vector3 q) => ToWorld(origin, ex, ez, q);

    Vector3 Dir(Vector3 q) => ex * q.x + Vector3.up * q.y + ez * q.z;

    // The frame and the real eyes: stand eye = where the hide stands the body (FrontRooms3DGame.HideStandFeet: the stand point raised
    // by the body's skin, as the walk in, the crawl's start and EndHide put it; the way out's end for an Out move) plus the eye less
    // the press's stance drop; hidden eye = the spot's.
    void Bind(FrontRoomsHideSpot s, float drop)
    {
        spot = s;
        standDrop = drop;
        FrameOf(s, out origin, out ex, out ez, out kind);
        closet = kind == Kind.Closet ? s.Closet : null;
        yawIn = Mathf.Atan2(-ez.x, -ez.z) * Mathf.Rad2Deg;
        yawOut = yawIn + 180f;
        if (bodyController == null && body != null) body.TryGetComponent(out bodyController);
        skin = bodyController != null ? bodyController.skinWidth : DefaultSkin;
        var feet = outFeetSet ? outFeet : FrontRooms3DGame.HideStandFeet(s, skin);
        standEye = ToFrame(origin, ex, ez, feet) + new Vector3(0f, ModuleUnits.PlayerEye - drop, 0f);
        hideEye = ToFrame(origin, ex, ez, s.HidePoint) + new Vector3(0f, s.EyeHeight, 0f);
    }

    // A desk's turn: its hidden eye's side when it is off the knee's middle (D-B: the head goes to the open end), else the approach's.
    static int DeskTurn(float hideX, int approach) => hideX < -DeskSideX ? -1 : hideX > DeskSideX ? 1 : approach;

    // A closet's turn: toward the side its moving door hangs on, away from the shut door and the coats; with no closet +1.
    static int HingeTurn(FrontRoomsHideCloset c, Vector3 o, Vector3 across) =>
        c != null && c.Hinge != null && Vector3.Dot(c.Hinge.position - o, across) < 0f ? -1 : 1;

    // The skin of a body (its CharacterController's), DefaultSkin when it has none.
    static float SkinOf(Transform bodyOf)
    {
        CharacterController cc = null;
        if (bodyOf != null) bodyOf.TryGetComponent(out cc);
        return cc != null ? cc.skinWidth : DefaultSkin;
    }

    Vector3 RestNudge => kind == Kind.Desk ? RestNudgeDesk : RestNudgeCloset;

    static float MinScale => MinTimeScaleForTools >= 0f ? MinTimeScaleForTools : MinTimeScale;

    // ---------------------------------------------------------------- the moves

    void BeginIn(FrontRoomsHideSpot s, Pose baseEye, float motion, float dt)
    {
        backing = false;
        // The press: the note when it is this entry's (body, eye and stance drop before the body moved), else now.
        var useNote = FreshNote(s, true);
        var bodyAt = useNote ? noteBody : body != null ? body.position : baseEye.position;
        pressEye = useNote ? noteEye : baseEye;
        var drop = useNote ? noteDrop : rig.StanceDrop;
        sameFrame = useNote && noteFrame == Time.frameCount;
        if (useNote) noteUsed = true;
        cutHold = false;
        leaveForm = "";
        outFeet = WalkEnd(s, useNote, FrontRooms3DGame.HideWayInFeet);
        outFeetSet = true;
        Bind(s, drop);
        var f = pressEye.rotation * Vector3.forward;
        var pressYaw = Mathf.Atan2(f.x, f.z) * Mathf.Rad2Deg;
        psiP = Mathf.DeltaAngle(yawIn, pressYaw);
        thetaP = Mathf.Asin(Mathf.Clamp(f.y, -1f, 1f)) * Mathf.Rad2Deg;
        // W as FrontRooms3DGame.Hide.cs BeginHide makes it (HideFlat, Walk, the 0.6 cap), bit for bit: to where its walk in ends.
        var d = outFeet - bodyAt;
        walk = Mathf.Min(GameWalkCap, new Vector3(d.x, 0f, d.z).magnitude / GameWalkSpeed);
        enter = FrontRooms3DGame.HideEnterSecondsFor(s);
        // The turn: a closet with a door toward its hinge only; a desk toward its hidden eye's side (D-B: the open end); else the short
        // way, as the base's LerpAngle turns.
        approachTurn = kind == Kind.Closet ? HingeTurn(closet, origin, ex) : Mathf.DeltaAngle(pressYaw, yawOut) >= 0f ? 1 : -1;
        var oneSided = kind == Kind.Desk && Mathf.Abs(hideEye.x) > DeskSideX;
        var natural = kind == Kind.Desk ? DeskTurn(hideEye.x, approachTurn) : approachTurn;
        CollectIgnores();
        var count = Candidates(kind, false, natural, oneSided);
        var casts = 0;
        // An undressed desk (read in the camera's view: the kit's one box holds the hidden eye, so the probe and the clamp pass it by)
        // may have things drawn in its knee that no probe sees (a bin has no collider): the dip and the cut, never a path through it.
        var undressed = kind == Kind.Desk && ignore.Count > 0;
        string blocker = undressed ? "the undressed desk's knee" : null;
        var blockTau = 0f;
        var won = -1;
        watch.Reset();
        watch.Start();
        for (var i = 0; i < count && won < 0 && !undressed; i++)
        {
            scratch.Resolve(candTables[i], standEye, hideEye, candTurns[i]);
            int c;
            string b;
            float bt;
            if (Probe(scratch, origin, ex, ez, kind, body, closet, ignore, out c, out b, out bt)) won = i;
            else if (blocker == null) { blocker = b; blockTau = bt; }
            casts += c;
        }
        watch.Stop();
        probeMs = (float)watch.Elapsed.TotalMilliseconds;
        fellBack = won < 0;
        if (fellBack) path.Resolve(candTables[0], standEye, hideEye, candTurns[0]);   // the cut's clock, the FOV's and the beats' still run on it
        else Swap();
        var winner = fellBack ? 0 : won;
        tableName = candTables[winner].name + (candTurns[winner] != natural ? "~" : "") + (fellBack ? "+cut" : "");
        inTurn = path.turn;
        hasPath = true;
        k = Mathf.Max(MinScale, enter / path.table.gate);
        lag = path.table.gate * k - enter;
        // The spring at the press look, the clocks at the press.
        sx[0] = sPrev[0] = sTgt[0] = psiP;
        sx[1] = sPrev[1] = sTgt[1] = thetaP;
        sx[2] = sPrev[2] = sTgt[2] = 0f;
        sv[0] = sv[1] = sv[2] = 0f;
        springSettled = false;
        inClock = prevClock = 0f;
        tau = 0f;
        beatTau = -1f;
        first = true;
        doorGatePending = closet != null && path.table.doorGateT > 0f && closet.Open01 < path.table.doorGateOpen;
        gateHeld = seenOpen = latched = false;
        gateHeldSeconds = 0f;
        FindLatch();
        // Camera motion 0, and a move with every candidate blocked (the base's own slide would go through the desk top): the dip and the
        // cut, so nothing is ever passed through.
        cut = motion <= 0f || fellBack;
        cutDone = false;
        dip = 0f;
        // pressed while the last way out still rises: the dip begins from the picture on screen, not from the body's eye
        if (cut && mode != Mode.Idle && lastPosValid && lastRotValid) pressEye = new Pose(lastPos, lastRot);
        mode = Mode.In;
        rel = outEnded = doneLogged = false;
        lastRotValid = false;
        peakSpeed = peakTurn = 0f;
        AdvanceIn(dt, true);
        if (!fellBack)
            Debug.Log("HIDECAM \u00b7 in " + s + ": " + tableName + " turn " + (path.turn > 0 ? "+1" : "-1") + " W " + F3(walk) + " E " + F3(enter) + " k "
                + F3(k) + " lag " + F3(lag) + ", probe " + casts + " casts " + F2(probeMs) + " ms" + (cut ? " (motion 0: the cut)" : ""));
        else
            Debug.Log("HIDECAM \u00b7 in " + s + ": FALLBACK to the dip and the cut (" + candTables[0].name + " blocked by " + (blocker ?? "?") + " at tau "
                + F3(blockTau) + "; " + count + " candidates, " + casts + " casts " + F2(probeMs) + " ms) W " + F3(walk) + " E " + F3(enter) + " k " + F3(k));
    }

    // Where the body stands at the open end of the move: where the hiding line put it for this entry or this leave (HideWayInFeet,
    // HideWayOutFeet, set just before its event: the stand feet, or beside something that stands on them); with no note of it, or a value
    // far from the stand point (left from an earlier one, a tool's fake), the stand feet.
    Vector3 WalkEnd(FrontRoomsHideSpot s, bool noted, Vector3 told)
    {
        if (bodyController == null && body != null) body.TryGetComponent(out bodyController);
        skin = bodyController != null ? bodyController.skinWidth : DefaultSkin;
        var standFeet = FrontRooms3DGame.HideStandFeet(s, skin);
        var flat = new Vector3(told.x - standFeet.x, 0f, told.z - standFeet.z);
        return noted && flat.sqrMagnitude <= WayOutReach * WayOutReach && Mathf.Abs(told.y - standFeet.y) <= .3f ? told : standFeet;
    }

    // A task chair pushed aside by hand as this move begins (the hiding line's push: Red 12-19 19:38) is off the path before the eye comes
    // down there, but still rolling through it now: the path's probe passes it by. The clamp does not: one that stopped short still
    // holds the picture off.
    static bool RollsOff(Collider c)
    {
        var chair = c.GetComponentInParent<FrontRoomsCasterChair>();
        return chair != null && chair.LastPush == FrontRoomsChairPush.Hand && chair.RollVelocity.sqrMagnitude > .01f;
    }

    void BeginOut(FrontRoomsHideSpot s, Pose baseEye, float motion, float dt)
    {
        backing = false;
        leaveTau = -1f;
        var useNote = FreshNote(s, false);
        sameFrame = useNote && noteFrame == Time.frameCount;
        if (useNote) noteUsed = true;
        // LEAVE in a B desk table's In move or at its rest (from the first Hidden frame on): the back-out from the picture as it is
        // (b_desk_spec.md 8), never DeskOut from the rest pose with a carry across the turn. Read the In path before it is replaced.
        var tail = (mode == Mode.In || mode == Mode.Rest) && hasPath && !fellBack && !cut && kind == Kind.Desk && motion > 0f
            && path.table != null && path.table.entering && path.table.tailScale > 0f;
        var tauL = tau;
        var x0 = 0f;
        var y0 = 0f;
        var z0 = 0f;
        var yaw0 = 0f;
        var pitch0 = 0f;
        var roll0 = 0f;
        var fov0 = 0f;
        var hw0 = 0f;
        var tailTurn = 1;
        if (tail)
        {
            x0 = path.Sample(FrontRoomsHidePath.X, tauL);
            y0 = path.Sample(FrontRoomsHidePath.Y, tauL);
            z0 = path.Sample(FrontRoomsHidePath.Z, tauL);
            yaw0 = path.Sample(FrontRoomsHidePath.Yaw, tauL);
            // the In pitch less the settle pitch is the Out tables' pitch (both offsets from the player's own look once relative)
            pitch0 = path.Sample(FrontRoomsHidePath.Pitch, tauL) + FrontRoomsHideCameraKeys.AssumedSettlePitch;
            roll0 = path.Sample(FrontRoomsHidePath.Roll, tauL);
            fov0 = path.Sample(FrontRoomsHidePath.Fov, tauL);
            hw0 = path.Sample(FrontRoomsHidePath.Hw, tauL);
            tailTurn = path.turn;
            leaveTau = mode == Mode.In ? tauL : -1f;
            // a blocked back-out cuts from the picture as it is now, held until the dip is black
            cutFrom = new Vector3(x0, y0, z0);
            cutHoldRot = Picture(baseEye, rel, -FrontRoomsHideCameraKeys.AssumedSettlePitch, motion) * baseEye.rotation;
        }
        // The stand eye once out (EndHide drops no stance): the way out's end.
        outFeet = WalkEnd(s, useNote, FrontRooms3DGame.HideWayOutFeet);
        outFeetSet = true;
        Bind(s, 0f);
        leave = FrontRooms3DGame.HideLeaveSecondsFor(s);
        var turnOut = inTurn != 0 ? inTurn : kind == Kind.Desk ? DeskTurn(hideEye.x, 1) : HingeTurn(closet, origin, ex);
        var table = kind == Kind.Desk ? FrontRoomsHideCameraKeys.DeskOut : FrontRoomsHideCameraKeys.ClosetOut;
        CollectIgnores();
        leaveForm = "out";
        leavePsi = 180f;
        var bounded = false;
        if (tail)
        {
            // the written yaw at LEAVE (the turn's progress): BACK below 90, TURN-OUT from 90, DeskOut from the eye at 180
            leavePsi = yaw0 * tailTurn;
            if (leavePsi >= 179.5f)
            {
                scratch.Resolve(FrontRoomsHideCameraKeys.DeskOut, standEye, new Vector3(x0, y0, z0), tailTurn);
                table = FrontRoomsHideCameraKeys.DeskOut;
            }
            else if (leavePsi < 90f)
            {
                leaveForm = "back";
                BuildBack(x0, y0, z0, yaw0, pitch0, roll0, fov0, hw0, leavePsi, tailTurn);
                table = BackTable;
                bounded = true;
            }
            else
            {
                leaveForm = "turnout";
                BuildTurnOut(x0, y0, z0, yaw0, pitch0, roll0, fov0, hw0, leavePsi, tailTurn);
                table = TurnOutTable;
                bounded = true;
            }
        }
        else scratch.Resolve(table, standEye, hideEye, turnOut);
        int casts;
        string blocker;
        float blockTau;
        watch.Reset();
        watch.Start();
        var ok = Probe(scratch, origin, ex, ez, kind, body, closet, ignore, out casts, out blocker, out blockTau);
        // an undressed desk: the dip and the cut (BeginIn)
        if (kind == Kind.Desk && ignore.Count > 0)
        {
            ok = false;
            blocker = "the undressed desk's knee";
        }
        watch.Stop();
        probeMs = (float)watch.Elapsed.TotalMilliseconds;
        Swap();
        fellBack = !ok;
        tableName = table.name + (fellBack ? "+cut" : "");
        hasPath = true;
        // The back-out is for getting out: never slower than written before its gate (its rise past the gate at max(k, 1) as any B table).
        kOut = bounded ? Mathf.Min(Mathf.Max(MinScale, leave / table.gate), 1f) : Mathf.Max(MinScale, leave / table.gate);
        lag = table.gate * kOut - leave;
        if (tail)
        {
            // the spring keeps its state (the picture is continuous at the press); its pitch becomes the Out tables' offset
            sx[1] += FrontRoomsHideCameraKeys.AssumedSettlePitch;
            sPrev[1] += FrontRoomsHideCameraKeys.AssumedSettlePitch;
            sTgt[1] += FrontRoomsHideCameraKeys.AssumedSettlePitch;
        }
        else
        {
            // the spring at the path's first key
            sx[0] = sPrev[0] = sTgt[0] = path.v[FrontRoomsHidePath.Yaw, 0];
            sx[1] = sPrev[1] = sTgt[1] = path.v[FrontRoomsHidePath.Pitch, 0];
            sx[2] = sPrev[2] = sTgt[2] = path.v[FrontRoomsHidePath.Roll, 0];
            sv[0] = sv[1] = sv[2] = 0f;
        }
        springSettled = false;
        outClock = 0f;
        tau = 0f;
        beatTau = -1f;
        first = true;
        doorGatePending = !tail && closet != null && table.doorGateT > 0f && closet.Open01 < table.doorGateOpen;
        gateHeld = false;
        gateHeldSeconds = 0f;
        hasLatch = false;
        // camera motion 0 and a blocked way out: the dip and the cut (a blocked back-out from the picture as it was at LEAVE)
        cut = motion <= 0f || fellBack;
        cutHold = tail && fellBack;
        cutDone = false;
        dip = 0f;
        mode = Mode.Out;
        rel = true;
        outEnded = doneLogged = false;
        lastRotValid = false;
        peakSpeed = peakTurn = 0f;
        AdvanceOut(dt, true);
        Debug.Log("HIDECAM \u00b7 out " + s + ": " + tableName + (tail ? " (" + leaveForm + ", written yaw " + F2(leavePsi) + " at tau " + F3(tauL) + ")" : "")
            + " k " + F3(kOut) + " L " + F3(leave) + " lag " + F3(lag) + ", probe " + casts + " casts " + F2(probeMs) + " ms"
            + (fellBack ? " (blocked by " + (blocker ?? "?") + " at tau " + F3(blockTau) + ": the dip and the cut)" : "") + (motion <= 0f ? " (motion 0: the cut)" : ""));
    }

    // R3: table times to the millisecond, as the back-out's design rounds them (b_sim.py).
    static float R3(float v) => Mathf.Round(v * 1000f) / 1000f;

    // The beats of a table built at LEAVE: kept in order of time (a later one at the same time after), the slots after them never fire.
    static int AddBeat(FrontRoomsHideTable tb, int n, FrontRoomsHideBeatAt b)
    {
        if (n >= tb.beats.Length) return n;
        var at = n;
        while (at > 0 && tb.beats[at - 1].t > b.t)
        {
            tb.beats[at] = tb.beats[at - 1];
            at--;
        }
        tb.beats[at] = b;
        return n + 1;
    }

    static int AddBeat(FrontRoomsHideTable tb, int n, float t, FrontRoomsHideCamBeat beat) => AddBeat(tb, n, new FrontRoomsHideBeatAt(t, beat));

    static void EndBeats(FrontRoomsHideTable tb, int n)
    {
        for (var i = n; i < tb.beats.Length; i++) tb.beats[i] = new FrontRoomsHideBeatAt(float.PositiveInfinity, FrontRoomsHideCamBeat.Settled);
    }

    // BACK (the written yaw under 90): out from under the edge the way it came (under the edge at 0.4 of the eye's x, out, on all fours
    // outside: the gate, move input back) with the look down at the floor and the yaw held (the head stays turned as it was); a hold;
    // then up (kneeling, standing 1.5 cm over at the turn's end, settled) while the head turns the rest of the way to the room in
    // segments of at most 60 degrees, 0.30 s each and 0.19 s apart (the In's); the look back to level, the FOV to 76 over 0.40 s or
    // more. Rows in the spot frame as resolved (the turn applied), from the In picture's state at LEAVE.
    void BuildBack(float x0, float y0, float z0, float yaw0, float p0, float r0, float fov0, float hw0, float psiW, int turn)
    {
        var b = builder;
        b.Clear();
        var nb = AddBeat(BackTable, 0, .02f, FrontRoomsHideCamBeat.Anticipate);
        b.Key(FrontRoomsHidePath.X, 0f, x0);
        b.Key(FrontRoomsHidePath.Y, 0f, y0);
        b.Key(FrontRoomsHidePath.Z, 0f, z0);
        b.Key(FrontRoomsHidePath.X, BackLead, x0);
        b.Key(FrontRoomsHidePath.Y, BackLead, y0);
        b.Key(FrontRoomsHidePath.Z, BackLead, z0);
        // the way out under the edge, only the points still ahead of the eye
        var wx0 = .4f * x0;
        var take0 = .035f > z0 + .01f;
        var take1 = .20f > z0 + .01f;
        var take2 = .27f > z0 + .01f;
        var lx = x0;
        var ly = y0;
        var lz = z0;
        var tot = 0f;
        if (take0) { tot += Dist(lx, ly, lz, wx0, .545f, .035f); lx = wx0; ly = .545f; lz = .035f; }
        if (take1) { tot += Dist(lx, ly, lz, 0f, .655f, .20f); lx = 0f; ly = .655f; lz = .20f; }
        if (take2) { tot += Dist(lx, ly, lz, 0f, .73f, .27f); lx = 0f; ly = .73f; lz = .27f; }
        float gate;
        if (take0 || take1 || take2)
        {
            nb = AddBeat(BackTable, nb, BackLead, FrontRoomsHideCamBeat.Back);
            var tWay = Mathf.Max(.20f, tot / BackSpeed);
            var acc = 0f;
            var px = x0;
            var py = y0;
            var pz = z0;
            gate = BackLead;
            for (var j = 0; j < 3; j++)
            {
                if ((j == 0 && !take0) || (j == 1 && !take1) || (j == 2 && !take2)) continue;
                var wx = j == 0 ? wx0 : 0f;
                var wy = j == 0 ? .545f : j == 1 ? .655f : .73f;
                var wz = j == 0 ? .035f : j == 1 ? .20f : .27f;
                acc += Dist(px, py, pz, wx, wy, wz);
                var u = R3(BackLead + tWay * acc / tot);
                b.Key(FrontRoomsHidePath.X, u, wx);
                b.Key(FrontRoomsHidePath.Y, u, wy);
                b.Key(FrontRoomsHidePath.Z, u, wz);
                if (j == 0) nb = AddBeat(BackTable, nb, u, FrontRoomsHideCamBeat.Clear);
                px = wx;
                py = wy;
                pz = wz;
                gate = u;
            }
        }
        else
        {
            gate = .10f;
            b.Key(FrontRoomsHidePath.X, gate, x0);
            b.Key(FrontRoomsHidePath.Y, gate, y0);
            b.Key(FrontRoomsHidePath.Z, gate, z0);
        }
        // a hold on all fours (the hands' push), then up while the head turns the rest of the way
        var rise0 = R3(gate + BackHold);
        b.Key(FrontRoomsHidePath.X, rise0, lx);
        b.Key(FrontRoomsHidePath.Y, rise0, ly);
        b.Key(FrontRoomsHidePath.Z, rise0, lz);
        var dTotal = 180f - psiW;
        var nseg = Mathf.Max(1, Mathf.CeilToInt(dTotal / TurnSegDegrees - 1e-5f));
        var dseg = dTotal / nseg;
        b.Key(FrontRoomsHidePath.Yaw, 0f, yaw0);
        b.Key(FrontRoomsHidePath.Yaw, rise0, yaw0);
        var at = rise0;
        var yv = yaw0;
        var turnEnd = rise0;
        for (var i = 0; i < nseg; i++)
        {
            var a = R3(at);
            var e = R3(a + TurnSegSeconds * dseg / TurnSegDegrees);
            if (i > 0) b.Key(FrontRoomsHidePath.Yaw, a, yv);
            yv += turn * dseg;
            b.Key(FrontRoomsHidePath.Yaw, e, yv);
            nb = AddBeat(BackTable, nb, a, FrontRoomsHideCamBeat.Turn);
            at = e + TurnGap;
            turnEnd = e;
        }
        var kneel = R3(rise0 + .06f + .30f);
        var stood = R3(Mathf.Max(rise0 + .06f + .70f, turnEnd));
        var settled = R3(stood + .12f);
        if (ly < 1.05f)
        {
            b.Key(FrontRoomsHidePath.X, kneel, .5f * lx + .5f * standEye.x);
            b.Key(FrontRoomsHidePath.Y, kneel, 1.10f);
            b.Key(FrontRoomsHidePath.Z, kneel, Mathf.Max(lz, .45f));
        }
        b.Key(FrontRoomsHidePath.X, stood, standEye.x);
        b.Key(FrontRoomsHidePath.Y, stood, standEye.y + .015f);
        b.Key(FrontRoomsHidePath.Z, stood, standEye.z);
        b.Key(FrontRoomsHidePath.X, settled, standEye.x);
        b.Key(FrontRoomsHidePath.Y, settled, standEye.y);
        b.Key(FrontRoomsHidePath.Z, settled, standEye.z);
        b.Key(FrontRoomsHidePath.Yaw, settled, yv);
        b.Key(FrontRoomsHidePath.Pitch, 0f, p0);
        b.Key(FrontRoomsHidePath.Pitch, BackLead, p0 + .25f * (BackFloorPitch - p0));
        b.Key(FrontRoomsHidePath.Pitch, R3(BackLead + .12f), BackFloorPitch);
        b.Key(FrontRoomsHidePath.Pitch, rise0, BackFloorPitch);
        b.Key(FrontRoomsHidePath.Pitch, stood, 0f);
        b.Key(FrontRoomsHidePath.Pitch, settled, 0f);
        b.Key(FrontRoomsHidePath.Roll, 0f, r0);
        b.Key(FrontRoomsHidePath.Roll, BackLead, 0f);
        b.Key(FrontRoomsHidePath.Roll, settled, 0f);
        var fovEnd = R3(Mathf.Min(rise0 + Mathf.Max(.40f, stood - rise0), settled));
        b.Key(FrontRoomsHidePath.Fov, 0f, fov0);
        b.Key(FrontRoomsHidePath.Fov, rise0, fov0);
        b.Key(FrontRoomsHidePath.Fov, fovEnd, DesignFov);
        if (settled > fovEnd + 1e-6f) b.Key(FrontRoomsHidePath.Fov, settled, DesignFov);
        b.Key(FrontRoomsHidePath.Hw, 0f, hw0);
        b.Key(FrontRoomsHidePath.Hw, gate, 0f);
        b.Key(FrontRoomsHidePath.Hw, settled, 0f);
        nb = AddBeat(BackTable, nb, stood, FrontRoomsHideCamBeat.Stand);
        nb = AddBeat(BackTable, nb, settled, FrontRoomsHideCamBeat.Settled);
        EndBeats(BackTable, nb);
        BackTable.gate = gate;
        b.Build(scratch, BackTable, turn);
    }

    // TURN-OUT (the written yaw from 90): the head turns the rest of the way to the room in one segment (150 deg/s written) while the
    // eye goes to DeskOut's look out, a 0.19 s hold, then DeskOut from its head-and-shoulders-out (0.30) on; its gate shifted.
    void BuildTurnOut(float x0, float y0, float z0, float yaw0, float p0, float r0, float fov0, float hw0, float psiW, int turn)
    {
        var o = spare;
        o.Resolve(FrontRoomsHideCameraKeys.DeskOut, standEye, hideEye, turn);
        var b = builder;
        b.Clear();
        const float a = .04f;
        var e = R3(a + Mathf.Max(.20f, (180f - psiW) / TurnOutRate));
        var shift = R3(e + TurnGap - TurnOutFrom);
        b.Key(FrontRoomsHidePath.X, 0f, x0);
        b.Key(FrontRoomsHidePath.X, a, x0);
        b.Key(FrontRoomsHidePath.X, e, o.Sample(FrontRoomsHidePath.X, TurnOutFrom));
        b.Key(FrontRoomsHidePath.Y, 0f, y0);
        b.Key(FrontRoomsHidePath.Y, a, y0);
        b.Key(FrontRoomsHidePath.Y, e, o.Sample(FrontRoomsHidePath.Y, TurnOutFrom));
        b.Key(FrontRoomsHidePath.Z, 0f, z0);
        b.Key(FrontRoomsHidePath.Z, a, z0);
        b.Key(FrontRoomsHidePath.Z, e, o.Sample(FrontRoomsHidePath.Z, TurnOutFrom));
        b.Key(FrontRoomsHidePath.Yaw, 0f, yaw0);
        b.Key(FrontRoomsHidePath.Yaw, a, yaw0);
        b.Key(FrontRoomsHidePath.Yaw, e, turn * 180f);
        b.Key(FrontRoomsHidePath.Pitch, 0f, p0);
        b.Key(FrontRoomsHidePath.Pitch, a, p0);
        b.Key(FrontRoomsHidePath.Pitch, e, o.Sample(FrontRoomsHidePath.Pitch, TurnOutFrom));
        b.Key(FrontRoomsHidePath.Roll, 0f, r0);
        b.Key(FrontRoomsHidePath.Roll, a, 0f);
        b.Key(FrontRoomsHidePath.Roll, e, 0f);
        b.Key(FrontRoomsHidePath.Hw, 0f, hw0);
        b.Key(FrontRoomsHidePath.Hw, e, o.Sample(FrontRoomsHidePath.Hw, TurnOutFrom));
        for (var i = 0; i < o.n; i++)
        {
            if (o.t[i] < TurnOutFrom - 1e-6f) continue;
            var u = R3(o.t[i] + shift);
            b.Key(FrontRoomsHidePath.X, u, o.v[FrontRoomsHidePath.X, i]);
            b.Key(FrontRoomsHidePath.Y, u, o.v[FrontRoomsHidePath.Y, i]);
            b.Key(FrontRoomsHidePath.Z, u, o.v[FrontRoomsHidePath.Z, i]);
            b.Key(FrontRoomsHidePath.Yaw, u, o.v[FrontRoomsHidePath.Yaw, i]);
            b.Key(FrontRoomsHidePath.Pitch, u, o.v[FrontRoomsHidePath.Pitch, i]);
            b.Key(FrontRoomsHidePath.Roll, u, o.v[FrontRoomsHidePath.Roll, i]);
            b.Key(FrontRoomsHidePath.Hw, u, o.v[FrontRoomsHidePath.Hw, i]);
        }
        var mid = Mathf.Max(fov0, 74f);
        b.Key(FrontRoomsHidePath.Fov, 0f, fov0);
        b.Key(FrontRoomsHidePath.Fov, e, fov0);
        b.Key(FrontRoomsHidePath.Fov, R3(.66f + shift), mid);
        b.Key(FrontRoomsHidePath.Fov, R3(.98f + shift), mid);
        b.Key(FrontRoomsHidePath.Fov, R3(o.End + shift), DesignFov);
        var nb = AddBeat(TurnOutTable, 0, .02f, FrontRoomsHideCamBeat.Turn);
        var outBeats = FrontRoomsHideCameraKeys.DeskOut.beats;
        for (var i = 0; outBeats != null && i < outBeats.Length; i++)
        {
            if (outBeats[i].t < TurnOutFrom) continue;
            var moved = outBeats[i];
            moved.t = R3(moved.t + shift);
            nb = AddBeat(TurnOutTable, nb, moved);
        }
        EndBeats(TurnOutTable, nb);
        TurnOutTable.gate = R3(FrontRoomsHideCameraKeys.DeskOut.gate + shift);
        b.Build(scratch, TurnOutTable, turn);
    }

    static float Dist(float ax, float ay, float az, float bx, float by, float bz)
    {
        var dx = bx - ax;
        var dy = by - ay;
        var dz = bz - az;
        return Mathf.Sqrt(dx * dx + dy * dy + dz * dz);
    }

    void Swap()
    {
        var t = path;
        path = scratch;
        scratch = t;
    }

    void FindLatch()
    {
        hasLatch = false;
        var bs = path.table.beats;
        for (var i = 0; bs != null && i < bs.Length; i++)
        {
            if (!bs[i].doorKeyed) continue;
            latchBeat = bs[i];
            hasLatch = true;
            return;
        }
    }

    void Done()
    {
        if (doneLogged) return;
        doneLogged = true;
        Debug.Log("HIDECAM \u00b7 done: peaks " + F2(peakSpeed) + " m/s " + F2(peakTurn) + " deg/s, gate held " + F3(gateHeldSeconds) + " s (" + tableName + ")");
    }

    // The candidates in order: a closet with a door ClosetIn (toward its hinge); a storage corner ClosetIn either way; a one-sided desk
    // (D-B) DeskIn then DeskInNear at its side's turn (the other way would turn the head into the pedestal); a centred desk DeskIn,
    // DeskIn other way, DeskInNear, DeskInNear other way. Out: one table.
    static int Candidates(Kind kindOf, bool leaving, int turn, bool oneSided)
    {
        if (leaving)
        {
            candTables[0] = kindOf == Kind.Desk ? FrontRoomsHideCameraKeys.DeskOut : FrontRoomsHideCameraKeys.ClosetOut;
            candTurns[0] = turn;
            return 1;
        }
        if (kindOf == Kind.Closet)
        {
            candTables[0] = FrontRoomsHideCameraKeys.ClosetIn;
            candTurns[0] = turn;
            return 1;
        }
        if (kindOf == Kind.Corner)
        {
            candTables[0] = candTables[1] = FrontRoomsHideCameraKeys.ClosetIn;
            candTurns[0] = turn;
            candTurns[1] = -turn;
            return 2;
        }
        if (oneSided)
        {
            candTables[0] = FrontRoomsHideCameraKeys.DeskIn;
            candTables[1] = FrontRoomsHideCameraKeys.DeskInNear;
            candTurns[0] = candTurns[1] = turn;
            return 2;
        }
        candTables[0] = candTables[1] = FrontRoomsHideCameraKeys.DeskIn;
        candTables[2] = candTables[3] = FrontRoomsHideCameraKeys.DeskInNear;
        candTurns[0] = candTurns[2] = turn;
        candTurns[1] = candTurns[3] = -turn;
        return 4;
    }

    // The colliders round the hidden eye (an undressed desk keeps the kit's one box, which holds the hidden eye): the probe and the clamp
    // pass them by, and a desk that has them takes the dip and the cut. A dressed desk, a closet or a corner gives none.
    void CollectIgnores()
    {
        ignore.Clear();
        Ignores(World(hideEye), body, ignore);
    }

    static void Ignores(Vector3 at, Transform bodyOf, List<Collider> into)
    {
        into.Clear();
        var n = Physics.OverlapSphereNonAlloc(at, .02f, overlaps, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = overlaps[i];
            if (c == null || (bodyOf != null && c.transform.IsChildOf(bodyOf))) continue;
            into.Add(c);
        }
    }

    // A 0.1 m sphere along the path (the rig's clamp sphere at the hide's near plane: FrontRoomsCameraRig.ClampRadiusFor at 0.02 or
    // 0.03 is 0.1 on every screen), ProbeStep table seconds a cast, from the stand eye to the hidden eye (the walk is the base's own):
    // anything but the body, the ignore set, the closet's leaf (the door gate's and the clamp's) and a peeked door's leaf blocks,
    // a hit at distance 0 too; and so does a camera-only proxy of a part with no collider (ProxyBlock).
    static bool Probe(FrontRoomsHidePath p, Vector3 o, Vector3 across, Vector3 outward, Kind kindOf, Transform bodyOf, FrontRoomsHideCloset closetOf,
        List<Collider> skip, out int casts, out string blocker, out float blockTau)
    {
        casts = 0;
        blocker = null;
        blockTau = 0f;
        var end = p.End;
        var leaf = closetOf != null ? closetOf.Leaf : null;
        var peekLite = FrontRoomsInspect.PeekLite;
        var peekLeaf = peekLite != null ? peekLite.LeafCollider : null;
        var a = ToWorld(o, across, outward, p.Eye(0f));
        var tauA = 0f;
        for (var guard = 0; tauA < end && guard < 400; guard++)
        {
            var tauB = tauA + ProbeStep;
            if (tauB > end - 1e-4f) tauB = end;
            var b = ToWorld(o, across, outward, p.Eye(tauB));
            var dv = b - a;
            var dist = dv.magnitude;
            var dir = dist > 1e-5f ? dv / dist : Vector3.up;
            var n = Physics.SphereCastNonAlloc(a, FrontRoomsShotTimings.WorldClampRadius, dir, hits, Mathf.Max(dist, 1e-4f), ~0, QueryTriggerInteraction.Ignore);
            casts++;
            for (var i = 0; i < n; i++)
            {
                var c = hits[i].collider;
                if (c == null || (bodyOf != null && c.transform.IsChildOf(bodyOf)) || (peekLeaf != null && c == peekLeaf)) continue;
                if (leaf != null && c.transform.IsChildOf(leaf)) continue;
                if (RollsOff(c)) continue;
                var skipped = false;
                for (var j = 0; j < skip.Count && !skipped; j++) skipped = skip[j] == c;
                if (skipped) continue;
                blocker = c.name;
                blockTau = tauA + (dist > 1e-5f ? hits[i].distance / dist * (tauB - tauA) : 0f);
                return false;
            }
            int proxy;
            float at01;
            if (ProxyBlock(kindOf, p.Eye(tauA), p.Eye(tauB), FrontRoomsShotTimings.WorldClampRadius, out proxy, out at01))
            {
                blocker = DeskProxyNames[proxy];
                blockTau = tauA + at01 * (tauB - tauA);
                return false;
            }
            a = b;
            tauA = tauB;
        }
        return true;
    }

    // The camera-only proxies (spot frame, the frame's own coordinates): a segment of the path from a to b comes within r of one of
    // them, sampled every centimetre. A desk's are desk-local (x = knee middle - frame x, z = front edge + frame z); a closet and a
    // storage corner have none.
    static bool ProxyBlock(Kind kindOf, Vector3 a, Vector3 b, float r, out int which, out float at01)
    {
        which = -1;
        at01 = 0f;
        if (kindOf != Kind.Desk) return false;
        var steps = Mathf.Clamp(Mathf.CeilToInt((b - a).magnitude / .01f), 1, 64);
        for (var s = 0; s <= steps; s++)
        {
            var u = s / (float)steps;
            var q = a + (b - a) * u;
            var d = ProxyDistance(kindOf, q, out which);
            if (d < r)
            {
                at01 = u;
                return true;
            }
        }
        which = -1;
        return false;
    }

    // The least distance from a point (spot frame) to the kind's proxies, and which.
    static float ProxyDistance(Kind kindOf, Vector3 q, out int which)
    {
        which = -1;
        if (kindOf != Kind.Desk) return float.MaxValue;
        var lo = DeskProxyMin;
        var hi = DeskProxyMax;
        var local = new Vector3(FrontRoomsHideDress.OfficeDeskKnee.center.x - q.x, q.y, FrontRoomsHideDress.OfficeDeskKnee.max.z + q.z);
        var best = float.MaxValue;
        for (var i = 0; i < lo.Length; i++)
        {
            var dx = Mathf.Max(0f, Mathf.Max(lo[i].x - local.x, local.x - hi[i].x));
            var dy = Mathf.Max(0f, Mathf.Max(lo[i].y - local.y, local.y - hi[i].y));
            var dz = Mathf.Max(0f, Mathf.Max(lo[i].z - local.z, local.z - hi[i].z));
            var d = Mathf.Sqrt(dx * dx + dy * dy + dz * dz);
            if (d < best)
            {
                best = d;
                which = i;
            }
        }
        return best;
    }

    // ---------------------------------------------------------------- clocks and the spring

    void Advance(float dt, FrontRoomsHidePhase phase)
    {
        switch (mode)
        {
            case Mode.In:
                AdvanceIn(dt, phase == FrontRoomsHidePhase.Entering);
                break;
            case Mode.Rest:
                inClock += dt;
                if (cut) AdvanceCut(inClock);
                StepSpring(dt, path.v[FrontRoomsHidePath.Yaw, path.n - 1], path.v[FrontRoomsHidePath.Pitch, path.n - 1], path.v[FrontRoomsHidePath.Roll, path.n - 1]);
                break;
            case Mode.Out:
                AdvanceOut(dt, phase == FrontRoomsHidePhase.Leaving);
                break;
            case Mode.Settle:
                outClock += dt;
                tau = path.table != null && path.table.tailScale > 0f ? AdvTau(tau, dt, kOut, path.table.gate, path.End, path.table.tailScale)
                    : Mathf.Min(tau + dt / kOut, path.End);
                if (cut) AdvanceCut(outClock);
                StepSpring(dt, path.Sample(FrontRoomsHidePath.Yaw, tau), path.Sample(FrontRoomsHidePath.Pitch, tau), path.Sample(FrontRoomsHidePath.Roll, tau));
                break;
            case Mode.Follow:
                followSeconds = phase == FrontRoomsHidePhase.Hidden ? followSeconds + dt : 0f;
                break;
        }
    }

    // The In clock equals the hiding line's hideTime through the phase (the first frame: 0 when the press ran in this frame's
    // UpdateAim, else dt), and runs on after it. The table starts once the walk is done; a closet's door holds it at 0.35 until open
    // (while Entering lasts: a door that never opens must not strand the picture outside once the body is in).
    void AdvanceIn(float dt, bool ownPhase)
    {
        float step;
        if (first)
        {
            first = false;
            prevClock = 0f;
            inClock = sameFrame ? 0f : dt;
            step = inClock;
        }
        else
        {
            prevClock = inClock;
            inClock += dt;
            step = dt;
        }
        var b = path.table != null && path.table.tailScale > 0f;
        var dtau = 0f;
        if (inClock > walk)
        {
            var g = inClock - Mathf.Max(walk, prevClock);
            dtau = b ? AdvTau(tau, g, k, path.table.gate, path.End, path.table.tailScale) - tau : g / k;
        }
        GateAndStep(dtau, step, ownPhase);
        if (cut) AdvanceCut(inClock);
        var psi = path.Sample(FrontRoomsHidePath.Yaw, tau);
        var theta = path.Sample(FrontRoomsHidePath.Pitch, tau);
        var phi = path.Sample(FrontRoomsHidePath.Roll, tau);
        // The look catches the table's first key from the press look over the walk (at least LookCatchSeconds). A B table: only the
        // press look's offset from its first key fades, so its own first move (the look down into the knee hole) plays as written; the
        // closet and corner tables as before (their first moves fade in with the catch).
        var catchSeconds = Mathf.Max(walk, LookCatchSeconds);
        if (inClock < catchSeconds)
        {
            var c = Mathf.SmoothStep(0f, 1f, inClock / catchSeconds);
            if (b)
            {
                psi += (psiP - path.v[FrontRoomsHidePath.Yaw, 0]) * (1f - c);
                theta += (thetaP - path.v[FrontRoomsHidePath.Pitch, 0]) * (1f - c);
                phi -= path.v[FrontRoomsHidePath.Roll, 0] * (1f - c);
            }
            else
            {
                psi = Mathf.Lerp(psiP, psi, c);
                theta = Mathf.Lerp(thetaP, theta, c);
                phi *= c;
            }
        }
        StepSpring(step, psi, theta, phi);
    }

    // A B table's time rule (b_desk_spec.md 1.4): step game seconds from tau, k a table second before the gate key and
    // Max(k, tailScale) after it (split inside the step that crosses it), so the tail past the gate plays as written at every E and L.
    static float AdvTau(float tau, float step, float k, float gate, float end, float tailScale)
    {
        var kt = Mathf.Max(k, tailScale);
        if (tau < gate)
        {
            var toGate = (gate - tau) * k;
            if (step <= toGate) return Mathf.Min(tau + step / k, end);
            return Mathf.Min(gate + (step - toGate) / kt, end);
        }
        return Mathf.Min(tau + step / kt, end);
    }

    void AdvanceOut(float dt, bool ownPhase)
    {
        float step;
        if (first)
        {
            first = false;
            outClock = sameFrame ? 0f : dt;
            step = outClock;
        }
        else
        {
            outClock += dt;
            step = dt;
        }
        if (backing)
        {
            backClock += dt;
            tau = backFrom * (1f - Mathf.SmoothStep(0f, 1f, backClock / backSeconds));
            StepSpring(step, path.Sample(FrontRoomsHidePath.Yaw, tau), path.Sample(FrontRoomsHidePath.Pitch, tau), path.Sample(FrontRoomsHidePath.Roll, tau));
            return;
        }
        var dtau = path.table != null && path.table.tailScale > 0f ? AdvTau(tau, step, kOut, path.table.gate, path.End, path.table.tailScale) - tau : step / kOut;
        GateAndStep(dtau, step, ownPhase);
        if (cut) AdvanceCut(outClock);
        StepSpring(step, path.Sample(FrontRoomsHidePath.Yaw, tau), path.Sample(FrontRoomsHidePath.Pitch, tau), path.Sample(FrontRoomsHidePath.Roll, tau));
    }

    void GateAndStep(float dtau, float step, bool ownPhase)
    {
        if (!hasPath) return;
        gateHeld = false;
        if (doorGatePending && tau + dtau >= path.table.doorGateT)
        {
            if (ownPhase && closet != null && closet.Open01 < path.table.doorGateOpen)
            {
                tau = path.table.doorGateT;
                dtau = 0f;
                gateHeld = true;
                gateHeldSeconds += step;
            }
            else doorGatePending = false;
        }
        tau = Mathf.Min(tau + dtau, path.End);
    }

    // Camera motion 0: the dip to black over DipHalf, the cut on the full-black frame, the dip back over DipHalf. No carry runs in a cut
    // move (Apply drops it at motion 0 and starts none in a cut); clearing it here too is only a guard, so the picture from the cut
    // frame on is the move's end picture exactly.
    void AdvanceCut(float clock)
    {
        if (!cutDone)
        {
            if (clock >= DipHalf)
            {
                cutDone = true;
                cutAt = clock;
                dip = 1f;
                cOn = false;
            }
            else dip = Mathf.Clamp01(clock / DipHalf);
        }
        else dip = Mathf.Clamp01(1f - (clock - cutAt) / DipHalf);
    }

    // One spring a channel (research yaw, pitch, roll), the target interpolated from last frame's across the substeps.
    void StepSpring(float step, float yaw, float pitch, float roll)
    {
        sTgt[0] = yaw;
        sTgt[1] = pitch;
        sTgt[2] = roll;
        if (step > 0f)
        {
            var n = Mathf.Max(1, Mathf.CeilToInt(step * SpringSubsteps));
            var h = step / n;
            var w2 = SpringOmega * SpringOmega;
            var damp = 2f * SpringZeta * SpringOmega;
            for (var c = 0; c < 3; c++)
            {
                var from = sPrev[c];
                var to = sTgt[c];
                var x = sx[c];
                var v = sv[c];
                for (var i = 0; i < n; i++)
                {
                    var tgt = from + (to - from) * ((i + 1) / (float)n);
                    v += (w2 * (tgt - x) - damp * v) * h;
                    x += v * h;
                }
                sx[c] = x;
                sv[c] = v;
            }
        }
        springSettled = true;
        for (var c = 0; c < 3; c++)
        {
            sPrev[c] = sTgt[c];
            if (Mathf.Abs(sx[c] - sTgt[c]) >= SettleDegrees || Mathf.Abs(sv[c]) >= SettleDegreesPerSecond) springSettled = false;
        }
        if (!springSettled) return;
        for (var c = 0; c < 3; c++)
        {
            sx[c] = sTgt[c];
            sv[c] = 0f;
        }
    }

    // ---------------------------------------------------------------- what each mode aims for

    void Evaluate(Pose baseEye, FrontRoomsHidePhase phase, float sm, bool inShot, out Vector3 tP, out Quaternion tQ, out float tF, out bool hold)
    {
        tP = Vector3.zero;
        tQ = Quaternion.identity;
        tF = 0f;
        hold = false;
        if (mode == Mode.Idle || inShot) return;
        if (cut)
        {
            // Camera motion 0 (latched for the move): the cut's holds, no FOV, no roll; the rest and the settle are the base's.
            EvaluateCut(baseEye, phase, out tP, out tQ, out hold);
            return;
        }
        switch (mode)
        {
            case Mode.In:
                if (!fellBack)
                {
                    if (inClock >= walk) tP = World(path.Eye(tau)) - baseEye.position;
                    tQ = Picture(baseEye, rel, -FrontRoomsHideCameraKeys.AssumedSettlePitch, sm);
                }
                tF = (path.Sample(FrontRoomsHidePath.Fov, tau) - DesignFov) * sm;
                break;
            case Mode.Rest:
                if (!fellBack)
                {
                    tP = Dir(RestNudge);
                    tQ = Picture(baseEye, true, -FrontRoomsHideCameraKeys.AssumedSettlePitch, sm);
                }
                tF = (path.v[FrontRoomsHidePath.Fov, path.n - 1] - DesignFov) * sm;
                break;
            case Mode.Out:
                if (!fellBack)
                {
                    if (!(outEnded && phase == FrontRoomsHidePhase.Leaving)) tP = World(path.Eye(tau)) - baseEye.position;
                    tQ = Picture(baseEye, true, 0f, sm);
                }
                tF = (path.Sample(FrontRoomsHidePath.Fov, tau) - DesignFov) * sm;
                break;
            case Mode.Settle:
                if (!fellBack)
                {
                    // walked off sideways or back at once: over the body's own axis, which its capsule keeps clear, within 0.9 m
                    // (0.4 m was a lunge of 9-15 m/s; straight out it plays as written)
                    var left = path.Eye(tau) - path.Eye(path.End);
                    var off = baseEye.position - settleFrom;
                    var keep = 1f - Mathf.SmoothStep(0f, 1f, (Mathf.Abs(Vector3.Dot(off, ex)) + Mathf.Max(0f, -Vector3.Dot(off, ez))) / .9f);
                    left.x *= keep;
                    left.z *= keep;
                    tP = Dir(left);
                    tQ = Picture(baseEye, true, 0f, sm);
                }
                tF = (path.Sample(FrontRoomsHidePath.Fov, tau) - DesignFov) * sm;
                break;
            case Mode.Follow:
                // Back in from a way out: the hidden eye until the body is there too (a carry onto the body, which comes back by way of the
                // duck point, dived to the carpet under a desk).
                if (backIn)
                {
                    tP = World(hideEye + RestNudge) - baseEye.position;
                    if (tP.sqrMagnitude < 1e-4f) backIn = false;
                    else hold = sm <= 0f;
                }
                if (phase == FrontRoomsHidePhase.Hidden)
                {
                    var table = kind == Kind.Desk ? FrontRoomsHideCameraKeys.DeskIn : FrontRoomsHideCameraKeys.ClosetIn;
                    var restFov = table.keys[table.keys.Length - 1].fov;
                    tF = (restFov - DesignFov) * sm * Mathf.SmoothStep(0f, 1f, followSeconds / FollowRamp);
                }
                break;
        }
    }

    // The picture's rotation as an offset from the base: absolute while Entering (the hiding line overwrites the look anyway), else
    // relative to the player's own look (its yaw and pitch from BaseEye, code pitch + = down); exact identity once settled at the end.
    Quaternion Picture(Pose baseEye, bool relative, float thetaEnd, float sm)
    {
        var psi = sx[0];
        var theta = sx[1];
        var phi = sx[2] * sm;
        Quaternion q;
        if (!relative) q = Quaternion.Euler(-theta, yawIn + psi, -phi);
        else
        {
            var dPsi = psi - 180f * path.turn;
            var dTheta = theta - thetaEnd;
            if (Mathf.Abs(dPsi) < 1e-6f && Mathf.Abs(dTheta) < 1e-6f && Mathf.Abs(phi) < 1e-6f) return Quaternion.identity;
            var f = baseEye.rotation * Vector3.forward;
            var baseYaw = Mathf.Atan2(f.x, f.z) * Mathf.Rad2Deg;
            var basePitch = -Mathf.Asin(Mathf.Clamp(f.y, -1f, 1f)) * Mathf.Rad2Deg;
            q = Quaternion.Euler(basePitch - dTheta, baseYaw + dPsi, -phi);
        }
        return q * Quaternion.Inverse(baseEye.rotation);
    }

    void EvaluateCut(Pose baseEye, FrontRoomsHidePhase phase, out Vector3 tP, out Quaternion tQ, out bool hold)
    {
        tP = Vector3.zero;
        tQ = Quaternion.identity;
        hold = false;
        if (mode == Mode.In && phase == FrontRoomsHidePhase.Entering)
        {
            // The press pose while the dip goes to black, then the rest pose (equal to the base at Hidden) until Hidden.
            hold = true;
            if (!cutDone)
            {
                tP = pressEye.position - baseEye.position;
                tQ = pressEye.rotation * Quaternion.Inverse(baseEye.rotation);
            }
            else
            {
                tP = World(hideEye + RestNudge) - baseEye.position;
                tQ = Quaternion.Euler(FrontRoomsHideCameraKeys.AssumedSettlePitch, yawOut, 0f) * Quaternion.Inverse(baseEye.rotation);
            }
        }
        else if (mode == Mode.Out && phase == FrontRoomsHidePhase.Leaving)
        {
            // The hidden eye, then the stand eye (the way out's end), both with the base's rotation (the mouse stays live), until
            // EndHide. A blocked back-out (LEAVE in a B desk's tail) holds the picture as it was at LEAVE until the dip is black.
            hold = true;
            if (cutHold && !cutDone)
            {
                tP = World(cutFrom) - baseEye.position;
                tQ = cutHoldRot * Quaternion.Inverse(baseEye.rotation);
            }
            else tP = World(cutDone ? standEye : hideEye) - baseEye.position;
        }
    }

    // ---------------------------------------------------------------- the carry

    void CarryWeights()
    {
        kp = 1f - Mathf.SmoothStep(0f, 1f, cAge / cPoseSeconds);
        kf = 1f - Mathf.SmoothStep(0f, 1f, cAge / CarryFovSeconds);
    }

    // CarryPoseSeconds, longer for a big carry: a smoothstep's peak rate is 1.5 times its average.
    static float CarrySecondsFor(Vector3 dP, Quaternion dQ)
    {
        var angle = Quaternion.Angle(Quaternion.identity, dQ);
        return Mathf.Max(Mathf.Max(CarryPoseSeconds, 1.5f * angle / CarryMaxTurn), 1.5f * dP.magnitude / CarryMaxSpeed);
    }

    static bool TinyRotation(Quaternion q) => q.x * q.x + q.y * q.y + q.z * q.z < 1e-12f;

    // ---------------------------------------------------------------- beats and the latch

    // Every beat in (beatTau, tau], in order (a jump fires the beats it skips); in a cut and a fallback too, and on the frame a move
    // ends (its last beat). A closet's latch is its door's; a storage corner's comes at its table time as a crouch.
    void FireBeats()
    {
        if (!hasPath || tau <= beatTau) return;
        var bs = path.table.beats;
        for (var i = 0; bs != null && i < bs.Length; i++)
        {
            var b = bs[i];
            if (b.t <= beatTau || b.t > tau) continue;
            if (b.doorKeyed && kind == Kind.Closet) continue;
            if (b.doorKeyed && kind == Kind.Corner) FireBeat(FrontRoomsHideCamBeat.Crouch, .2f, .15f, 0f, 0f);
            else FireBeat(b.beat, b.kickDeg, b.kickSeconds, b.dipMetres, b.dipSeconds);
        }
        beatTau = tau;
    }

    // A closet with a door, going in and at rest: the first frame its leaf is back at the hidden view (Open01 0: shut) after it was open
    // fires the latch (found going in, the door stays open and nothing fires). The leaf moves on raw time: one frame of lag is allowed.
    void DoorLatch()
    {
        if (kind != Kind.Closet || closet == null || !hasLatch || (mode != Mode.In && mode != Mode.Rest)) return;
        var o = closet.Open01;
        if (o >= .5f) seenOpen = true;
        if (!seenOpen || latched || o > .001f) return;
        latched = true;
        FireBeat(latchBeat.beat, latchBeat.kickDeg, latchBeat.kickSeconds, latchBeat.dipMetres, latchBeat.dipSeconds);
    }

    void FireBeat(FrontRoomsHideCamBeat b, float kick, float kickSeconds, float dipMetres, float dipSeconds)
    {
        // a cut move's picture is held (the dip, a fallback): its beats fire for sound only, no kick or dip (motion 0 has none anyway)
        if (!cut && kick != 0f) rig.Kick(kick, kickSeconds);
        if (!cut && dipMetres > 0f) rig.AddOffset(new Vector3(0f, -dipMetres, 0f), dipSeconds);
        var handler = Beat;
        if (handler != null)
        {
            try { handler(b, spot); }
            catch (Exception e) { Debug.LogException(e); }
        }
        lastBeat = b;
        beats++;
    }

    // ---------------------------------------------------------------- the near plane (closets with a door, desks)

    void UpdateNear(Vector3 picture)
    {
        if (cam == null) return;
        var want = false;
        if (mode != Mode.Idle || cOn)
        {
            if (kind == Kind.Closet && closet != null)
            {
                // its box (its middle lies OpeningCentreX across the frame) and, in front, as far as the moving door reaches: its opening's
                // width, half of OpeningW
                var q = ToFrame(origin, ex, ez, picture);
                want = Mathf.Abs(q.x - closet.OpeningCentreX) <= FrontRoomsHideCloset.BodyW * .5f + ClosetBandMargin
                    && q.y <= FrontRoomsHideCloset.BodyH + ClosetBandMargin && q.z >= -FrontRoomsHideCloset.BodyD - ClosetBandMargin
                    && q.z <= FrontRoomsHideCloset.OpeningW * .5f + ClosetBandMargin;
            }
            else if (kind == Kind.Desk && spot != null)
            {
                // the rig's clamp sphere is the near rectangle's reach (FrontRoomsCameraRig.ClampRadiusFor: 0.118-0.188 m at 0.06 on 16:9
                // to 32:9); at 0.02 it is 0.1 m, so the crawl under the apron (0.124 m) is never held off it
                var q = ToFrame(origin, ex, ez, picture);
                want = Mathf.Abs(q.x) <= DeskBandX && q.y <= DeskBandTop && q.z >= DeskBandBack && q.z <= DeskBandFront;
            }
        }
        // another owner moved it since we lowered it (the hiding line's own near clip puts it back at EndHide): no longer ours
        if (nearSet && Mathf.Abs(cam.nearClipPlane - HideNear) >= 1e-6f) nearSet = false;
        if (want && !nearSet)
        {
            if (cam.nearClipPlane <= HideNear) return;
            nearSaved = cam.nearClipPlane;
            cam.nearClipPlane = HideNear;
            nearSet = true;
        }
        else if (!want && nearSet) RestoreNear();
    }

    // Put the near plane back, but only while it is still ours (never clobber another owner's value).
    void RestoreNear()
    {
        if (!nearSet) return;
        nearSet = false;
        if (cam != null && Mathf.Abs(cam.nearClipPlane - HideNear) < 1e-6f) cam.nearClipPlane = nearSaved;
    }

    // Inside the closet: its Inner begins behind the farthest in that the moving door comes at any angle of its swing.
    bool BehindDoor(Vector3 p) => closet.Inner.Contains(closet.transform.InverseTransformPoint(p));

    // ---------------------------------------------------------------- the dip overlay (camera motion 0)

    // Under every HUD canvas (captions on top, FrontRoomsExitUnlockCut's order); hidden while paused; films (Render3D) do not draw it.
    static void ShowDip(float alpha)
    {
        dipShown = alpha;
        if (dipRoot == null && alpha <= 0f) return;
        if (dipRoot == null) MakeDip();
        var on = alpha > 0f && !paused;
        if (dipRoot.activeSelf != on) dipRoot.SetActive(on);
        if (!on) return;
        var c = dipImage.color;
        if (c.a == alpha) return;
        c.a = alpha;
        dipImage.color = c;
    }

    static void MakeDip()
    {
        dipRoot = new GameObject("hidecam dip") { hideFlags = HideFlags.HideAndDontSave };
        if (Application.isPlaying) UnityEngine.Object.DontDestroyOnLoad(dipRoot);
        var canvas = dipRoot.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = -50;
        var black = new GameObject("hidecam dip black", typeof(RectTransform)) { hideFlags = HideFlags.HideAndDontSave };
        black.transform.SetParent(dipRoot.transform, false);
        dipImage = black.AddComponent<Image>();
        dipImage.color = new Color(0f, 0f, 0f, 0f);
        dipImage.raycastTarget = false;
        var rect = dipImage.rectTransform;
        rect.anchorMin = Vector2.zero;
        rect.anchorMax = Vector2.one;
        rect.offsetMin = Vector2.zero;
        rect.offsetMax = Vector2.zero;
        dipRoot.SetActive(false);
    }

    static void DestroyDip()
    {
        if (dipRoot != null)
        {
            if (Application.isPlaying) UnityEngine.Object.Destroy(dipRoot);
            else UnityEngine.Object.DestroyImmediate(dipRoot);
        }
        dipRoot = null;
        dipImage = null;
        dipShown = 0f;
    }

    // ---------------------------------------------------------------- the tools' view

    void UpdateInside()
    {
        var inside = 0f;
        switch (mode)
        {
            case Mode.In:
                inside = hasPath && inClock >= walk ? Mathf.Clamp01(path.Sample(FrontRoomsHidePath.Hw, tau)) : 0f;
                break;
            case Mode.Rest:
                inside = 1f;
                break;
            case Mode.Out:
            case Mode.Settle:
                inside = hasPath ? Mathf.Clamp01(path.Sample(FrontRoomsHidePath.Hw, tau)) : 0f;
                break;
            case Mode.Follow:
                inside = Mathf.SmoothStep(0f, 1f, followSeconds / FollowRamp);
                break;
        }
        Inside01 = inside;
    }

    void UpdateLast(Vector3 tP, float tF)
    {
        last.table = tableName;
        last.mode = ModeNames[(int)mode];
        last.turn = hasPath ? path.turn : 0;
        last.fellBack = fellBack;
        last.cut = cut;
        last.gateHeld = gateHeld;
        last.walk = walk;
        last.k = mode == Mode.Out || mode == Mode.Settle ? kOut : k;
        last.tau = tau;
        last.lag = lag;
        last.carry = cOn ? Mathf.Max(Quaternion.Angle(Quaternion.identity, Quaternion.Slerp(Quaternion.identity, cQ, kp)), (cP * kp).magnitude * 100f) : 0f;
        last.inside = Inside01;
        last.dip = dip;
        last.near = cam != null ? cam.nearClipPlane : 0f;
        last.probeMs = probeMs;
        last.fovOffset = tF;
        last.peakSpeed = peakSpeed;
        last.peakTurn = peakTurn;
        last.offset = tP;
        last.lastBeat = lastBeat;
        last.beats = beats;
    }

    // ---------------------------------------------------------------- tools

    /// <summary>
    /// The harness's census: would this spot's move get a table path, which ("closet_in", "desk_in~": the other turn than the spot's
    /// own, "desk_out"), or the dip and cut and why (the first blocking collider or camera proxy and its table time). In: a corner or
    /// a centred desk tries the +1 turn first, a closet only its hinge's, a one-sided desk (D-B) its side's; Out: the turn the In would
    /// get. Never binds or moves anything; the player's body (the game's rig) is passed by.
    /// </summary>
    public static bool ValidateForTools(FrontRoomsHideSpot spot, bool leaving, out string table, out string why)
    {
        table = "";
        why = "";
        if (spot == null)
        {
            why = "no spot";
            return false;
        }
        Vector3 o, across, outward;
        Kind kindOf;
        FrameOf(spot, out o, out across, out outward, out kindOf);
        var slot = FrontRoomsRigSlot.Rig;
        var bodyOf = slot != null && slot.Eye != null ? slot.Eye.parent : null;
        var stand = ToFrame(o, across, outward, FrontRooms3DGame.HideStandFeet(spot, SkinOf(bodyOf))) + new Vector3(0f, ModuleUnits.PlayerEye, 0f);
        var hide = ToFrame(o, across, outward, spot.HidePoint) + new Vector3(0f, spot.EyeHeight, 0f);
        var closetOf = kindOf == Kind.Closet ? spot.Closet : null;
        Ignores(ToWorld(o, across, outward, hide), bodyOf, toolIgnore);
        var oneSided = kindOf == Kind.Desk && Mathf.Abs(hide.x) > DeskSideX;
        var natural = kindOf == Kind.Desk ? DeskTurn(hide.x, 1) : HingeTurn(closetOf, o, across);
        var count = Candidates(kindOf, false, natural, oneSided);
        if (kindOf == Kind.Desk && toolIgnore.Count > 0)
        {
            // an undressed desk (the kit's box holds the hidden eye): the dip and the cut both ways (BeginIn, BeginOut)
            table = (leaving ? FrontRoomsHideCameraKeys.DeskOut.name : candTables[0].name) + "+cut";
            why = "an undressed desk (the kit's box holds the hidden eye; its knee is not probed): the dip and the cut";
            return false;
        }
        var inTurnOf = 0;
        var inName = "";
        string firstBlocker = null;
        var firstTau = 0f;
        var totalCasts = 0;
        for (var i = 0; i < count && inTurnOf == 0; i++)
        {
            toolPath.Resolve(candTables[i], stand, hide, candTurns[i]);
            int c;
            string b;
            float bt;
            if (Probe(toolPath, o, across, outward, kindOf, bodyOf, closetOf, toolIgnore, out c, out b, out bt))
            {
                inTurnOf = candTurns[i];
                inName = candTables[i].name + (candTurns[i] != natural ? "~" : "");
            }
            else if (firstBlocker == null)
            {
                firstBlocker = b;
                firstTau = bt;
            }
            totalCasts += c;
        }
        if (!leaving)
        {
            if (inTurnOf != 0)
            {
                table = inName;
                return true;
            }
            table = candTables[0].name + "+cut";
            why = "blocked by " + (firstBlocker ?? "?") + " at tau " + F3(firstTau) + " (" + count + " candidates, " + totalCasts + " casts)";
            return false;
        }
        Candidates(kindOf, true, inTurnOf != 0 ? inTurnOf : natural, oneSided);
        var outTable = candTables[0];
        toolPath.Resolve(outTable, stand, hide, candTurns[0]);
        int casts;
        string blocker;
        float blockTau;
        if (Probe(toolPath, o, across, outward, kindOf, bodyOf, closetOf, toolIgnore, out casts, out blocker, out blockTau))
        {
            table = outTable.name;
            return true;
        }
        table = outTable.name + "+cut";
        why = "blocked by " + (blocker ?? "?") + " at tau " + F3(blockTau) + " (" + casts + " casts)";
        return false;
    }

    /// <summary>The layer's own spot frame (hide.tsv): the origin on the floor, across (+ = the room viewer's right) and Out.</summary>
    public static bool FrameForTools(FrontRoomsHideSpot spot, out Vector3 origin, out Vector3 across, out Vector3 outward)
    {
        origin = across = outward = Vector3.zero;
        if (spot == null) return false;
        Kind kindOf;
        FrameOf(spot, out origin, out across, out outward, out kindOf);
        return true;
    }

    /// <summary>The batch test: the least distance from a world point to the spot kind's camera-only proxies (a desk's cross brace and
    /// rails: parts drawn with no collider, which the probe keeps its sphere off); float.MaxValue for a closet or a storage corner.</summary>
    public static float ProxyDistanceForTools(FrontRoomsHideSpot spot, Vector3 world)
    {
        if (spot == null) return float.MaxValue;
        Vector3 o, across, outward;
        Kind kindOf;
        FrameOf(spot, out o, out across, out outward, out kindOf);
        int which;
        return ProxyDistance(kindOf, ToFrame(o, across, outward, world), out which);
    }

    /// <summary>The batch test: the stand eye the layer uses for a spot (spot frame): HideStandFeet with the given skin plus PlayerEye.</summary>
    public static Vector3 StandEyeForTools(FrontRoomsHideSpot spot, float skinWidth)
    {
        if (spot == null) return Vector3.zero;
        Vector3 o, across, outward;
        Kind kindOf;
        FrameOf(spot, out o, out across, out outward, out kindOf);
        return ToFrame(o, across, outward, FrontRooms3DGame.HideStandFeet(spot, skinWidth)) + new Vector3(0f, ModuleUnits.PlayerEye, 0f);
    }

    static string F2(float v) { return v.ToString("0.00", CultureInfo.InvariantCulture); }

    static string F3(float v) { return v.ToString("0.000", CultureInfo.InvariantCulture); }
}

/// <summary>The hide as the layer reads it (FrontRoomsHideCamera.StateForTools).</summary>
public struct FrontRoomsHideCamState
{
    public FrontRoomsHidePhase phase;
    public FrontRoomsHideSpot spot;
}

/// <summary>The bound layer as of its last Apply (FrontRoomsHideCamera.Last).</summary>
public struct FrontRoomsHideCamDebug
{
    /// <summary>The move's table ("closet_in", "desk_in_near~": ~ = the other turn than the spot's own; "+cut": every candidate blocked,
    /// the dip and the cut; "desk_back", "desk_turnout": a back-out built at LEAVE in the desk's tail) and the mode (Idle In Rest Out
    /// Settle Follow).</summary>
    public string table, mode;
    public int turn;
    public bool fellBack, cut, gateHeld;
    /// <summary>walk W (s), the time scale k, table time tau, the predicted lag of the gate key behind the game's (s), the carry this
    /// frame (the larger of its rotation in degrees and its position in centimetres), Inside01, the dip (0..1), the camera's near plane,
    /// the probe's milliseconds, the FOV offset, the peak speed (m/s) and turn (deg/s) of the move.</summary>
    public float walk, k, tau, lag, carry, inside, dip, near, probeMs, fovOffset, peakSpeed, peakTurn;
    /// <summary>The position offset from BaseEye (world).</summary>
    public Vector3 offset;
    public FrontRoomsHideCamBeat lastBeat;
    public int beats;
}
