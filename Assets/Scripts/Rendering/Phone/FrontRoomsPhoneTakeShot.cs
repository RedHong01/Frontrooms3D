using System;
using System.Collections.Generic;
using System.Reflection;
using UnityEngine;
using U = FrontRoomsShotTimings.Unlock;

/// <summary>
/// The guard's phone's take shot, TAKE PHONE (game visual line; structures_assets/phone_take_shot/design.md, for the interaction
/// line's close-up audit gap #1 and Red's turns of 12-11 01:2x in its chat: "...那些交互没有对应的close up的 micro cutscene，就像是开锁开门
/// 一样", "比如说当前拿取手机就没有，我需要你添加上"). The unlock's language: the camera and the object act, no hands; the world keeps running.
/// E (a pad's A, the touch USE) on the guard's phone: the camera leans toward the desk (pose D, fixed in the world at E-down: 0.20 m
/// below the eye, looking 52 degrees down, FOV 12 degrees narrower), the handset lifts its near end off the desk and stands up to face
/// the lens, and at the commit (0.55 s) it comes to the hand: FrontRoomsPhoneBody draws it from that frame (the same
/// Kit_Phone_Handset, the same pixels at s = 0) and flies it to the drawn phone's registered pose by 1.10 s, where the interaction
/// line's core takes the raise over in hand (I2); a stand-in copy of the world handset, posed where the body draws the phone and
/// always under it, keeps the handset's contact darkening on the desk (URP's SSAO) and shrinks it away by s = 0.35, and the dark glass
/// is drawn as the undriven world panel's until the wake. The camera returns
/// from the commit and is home at 1.35 s. Every take of a launch ends so by default, the later runs as the first (Red's turn of 12-11
/// 16:3x in this line's chat, design section 17.1: every take flies to the hand, no pocket ending on later runs). The pocket ending
/// stays as the other end of Red's switch LaterRuns and as the fallback with no body to fly the phone (the world handset first up
/// off the desk toward the lens, then right and down out through the frame's lower-right corner region, the player's right pocket,
/// by about 0.87 s; while it is in view its lowest point never sinks below where the lift left it and is 5 cm over the desk it lay on
/// from mid-pocket on, whatever stands there); that fallback then raises the phone the normal way, from the right edge
/// (FrontRoomsPhoneLink.RaiseOnMap). A run during the flight still puts the phone away (A79: no raise).
/// - The first-take guide's signal (design 17.3 and 17.12): the interaction line drives its own marks (L3, L2, N30); this take deals
///   them GuideDeal once a take: PutAway GuideDealSeconds after the phone stands Up with its Map (1.40 s into a normal take),
///   BringBack at the End of a take that left the phone away. The take's clock runs on past its End for it (paused: held).
/// - The hook (the level line's FrontRoomsMapWorld.LoosePhonePresenter, set at MapRunStarted when free or ours, cleared at
///   MapRunEnded): called at the take, after the issue is released, with the handset already under the map. True = ours: the map
///   keeps the handset and the game raises nothing itself; closed() is called exactly once (the shot's end, a cancel's end, or at once
///   on an abort). False = the plain take, exactly today's: no rig slot (FrontRoomsRigSlot, the level line's L1), no renderers, the
///   Editor's autopilot (-autopilot*), a take already running, or anything thrown (everything undone).
/// - The camera is one rig shot on the game's own rig (FrontRoomsRigSlot.Rig), so the game's locks, HUD fade, input swallow and
///   cancels, the Relay cancel and the pause are the rig's: E, S (a pad's A, B; the touch USE) are swallowed, and after 0.20 s before
///   the commit finish the shot fast (never back onto the desk: the map's take ran at the press). Move and look are held to the commit.
/// - In place (no camera move, no FOV; the objects still act) at Camera motion 0 % and while the map is not settled (the unlock's rule).
///   Under FrontRoomsHandheld.ReduceMotion the object's extras go: no hand roll, no arc, a plain 0.30 s flight (0.25 s pocket).
/// - The interaction line's two calls are bound by name (FrontRoomsPhoneBody.CoreLink's grammar), so either line lands first: I2
///   FrontRoomsPhone.RaiseOnMapInHand(int) at the body's landing (until it exists: FrontRoomsPhoneLink.RaiseOnMap at the landing while
///   the body holds the landed pose; never for the no-body fallback, which nothing drew in flight), I1 FrontRoomsPhone.RaiseInputHold
///   (until it exists: a raise this shot did not start makes it yield).
/// - Nothing here reads the Relay (rule 11): the rig's own cancel does it; the hunter's Caught is heard only to end the shot.
/// - No per-frame allocation: cached delegates, reused lists, no LINQ or closures in the tick.
/// </summary>
public static class FrontRoomsPhoneTakeShot
{
    // ---------------------------------------------------------------- Red's two switches (design section 12)
    /// <summary>How a take ends: in the pocket (the phone Away) or raised in the hand.</summary>
    public enum TakeEnd { Pocket, Raise }
    /// <summary>Red (12-11 16:3x, design 17.1): the later runs of a launch end raised in the hand like the first (the default: every take
    /// flies to the hand); Pocket is the switch's other end (the world handset into the right pocket, the phone Away, no raise).</summary>
    public const TakeEnd DefaultLaterRuns = TakeEnd.Raise;
    public static TakeEnd LaterRuns = DefaultLaterRuns;
    /// <summary>Red: the tutorial line's R2.1 card close-up after the launch's first take (off: today's behaviour). Until its card kit,
    /// its words and the level line's L4 exist, on behaves as off (logged once).</summary>
    public const bool DefaultCardCloseUp = false;
    public static bool CardCloseUp = DefaultCardCloseUp;

    // ---------------------------------------------------------------- the beats, for the sound line and the post (section 13)
    public enum TakeBeat { Lift, Commit, Land, Pocket, End }
    /// <summary>A beat of the take, once each, at the handset (or the landed phone's world place); a shortened shot raises the beats it
    /// skips as it passes them (the DoorBeat grammar). Nothing we run makes a sound (rule 24).</summary>
    public static event Action<TakeBeat, Vector3> Beat;

    // ---------------------------------------------------------------- the first-take guide's deal (design 17.3, 17.12)
    /// <summary>The guide's two beats: PutAway (the phone up in the hand: how to put it away) and BringBack (the phone away: how to bring
    /// it back).</summary>
    public enum GuideBeat { PutAway, BringBack }

    /// <summary>
    /// The take deals the first-take guide its beat (design 17.3; since 17.12 the interaction line draws it on its own marks, L3, L2 and
    /// N30, and decides whether the lesson is still to be taught for the input in hand). Raised at most once a take, from this class's
    /// LateUpdate (order 1000), on the take's clock: the rig shot's Age while it runs, then the take's own, which runs on past the take's
    /// End (the normal take's deal comes 0.05 s after it) and stands still while the game is paused, so nothing is ever raised paused.
    /// - PutAway: GuideDealSeconds after the phone stands Up in the hand after the take: after I2's raise at the body's landing that is
    ///   the landing itself (1.10 s, so 1.40 s, f84 of a normal take; a cancel's landing comes 0.35 s after the cancel, and the deal
    ///   0.3 s after that); after the core's own raise (the no-body fallback's FrontRoomsPhoneLink.RaiseOnMap at the pocket's end, I2
    ///   absent, or a raise of the player's own that the take yielded to) the first frame FrontRoomsPhoneLink.Up reads true, within
    ///   T.GuideUpWait of the raise (else nothing). On a take that ran its full length (no cancel, no yield) never before the HUD is
    ///   back, T.GuideHudBack (1.25 s): Reduce Motion's 0.30 s flight lands at 0.85 s and deals at 1.25 s.
    /// - BringBack: at the End of a take that asked no raise and so left the phone away: a run during the flight (A79) bent it aside;
    ///   also the pocket ending (LaterRuns = Pocket).
    /// - Nothing for a refused take (the map's plain take), and nothing once the take is torn down before the moment (the hunter's
    ///   Caught, the run's end or start, the rig dropping the shot, an exception: Abort).
    /// Each handler is called on its own, in a try (FrontRoomsMapWorld.RaiseChunkShifted's way); the handler list is read once at the
    /// deal (no per-frame allocation). Reset (null) at SubsystemRegistration with the other statics: subscribe later than that
    /// (BeforeSceneLoad, AfterSceneLoad, MapRunStarted or a component's OnEnable).
    /// </summary>
    public static event Action<GuideBeat> GuideDeal;

    /// <summary>The guide's wait after the phone stands Up with its Map (N30's and L3's 0.3 s), seconds: PutAway's delay (T.GuideDeal),
    /// for the interaction line's reference.</summary>
    public static float GuideDealSeconds => T.GuideDeal;

    /// <summary>The beats in seconds from E-down (metres and degrees where named): one table, tuned on the capture.</summary>
    public static class T
    {
        // ---- the camera (section 3)
        /// <summary>Pose D: DipDrop below the eye, looking DipPitchDeg down at the subject, at most DipMaxIn closer than the eye's flat
        /// distance, at least DipMinFlat out from the subject, never backing away.</summary>
        public const float DipDrop = .20f, DipPitchDeg = 52f, DipMaxIn = .60f, DipMinFlat = .30f;
        /// <summary>The dip's travel: TravelBase + TravelPerMetre per metre, held to TravelMin..TravelMax (the rig's cubic).</summary>
        public const float TravelBase = .30f, TravelPerMetre = .12f, TravelMin = .35f, TravelMax = .55f;
        /// <summary>The FOV's narrowing, over max(travel, FovSeconds) (MinFovChangeSeconds and more).</summary>
        public const float FovDeltaDeg = -12f, FovSeconds = .45f;
        /// <summary>The handheld drift (the unlock's 0.1 degree Perlin), in over DriftInStart..End, out over DriftOutStart..End.</summary>
        public const float DriftDeg = .1f, DriftInStart = .35f, DriftInEnd = .45f, DriftOutStart = .55f, DriftOutEnd = .65f, DriftNoiseHz = 1.3f;
        // ---- the handset on the desk (section 4)
        /// <summary>The fixed-point step's first guess for the subject: the lying glass centre raised this much.</summary>
        public const float SubjectRaise = .12f;
        /// <summary>The near end rises LiftMetres over LiftStart..LiftEnd (min-jerk). 50 mm (the fix round of 12-11, design section 5): the
        /// handset stands clear of the desk at the commit, so little contact darkening is left to change when the body takes it over.</summary>
        public const float LiftStart = .28f, LiftEnd = .46f, LiftMetres = .050f;
        /// <summary>The turn about the near end to face the lens, TurnStart..TurnEnd (min-jerk), with a HandRollDeg roll swinging out.</summary>
        public const float TurnStart = .30f, TurnEnd = .55f, HandRollDeg = 1.5f;
        public const float Commit = .55f;
        // ---- the flight into the hand (section 5)
        /// <summary>The flight (min-jerk) and its arc (NDC, up, 4s(1 - s)); under Reduce Motion a plain smoothstep and no arc. 0.55 s on
        /// every platform (design section 16; the fix round of 12-11: at 0.40 s the iPhone's glass, far larger at rest, more than tripled
        /// in 0.1 s mid-flight).</summary>
        public const float FlightSeconds = .55f, FlightArc = .04f, ReduceFlightSeconds = .30f;
        public const float Land = Commit + FlightSeconds;
        /// <summary>The HUD stays faded to the landing (the rig's hudUntil).</summary>
        public const float HudUntil = Land;
        /// <summary>The return from the commit (the rig's EndShot, cubic): the position and the FOV together, the camera home
        /// HomeAfterLand after the landing (0.80 s with the 0.55 s flight).</summary>
        public const float HomeAfterLand = .25f, BlendOut = FlightSeconds + HomeAfterLand;
        /// <summary>The flight's stand-in (section 5): a copy of the world handset that the body poses under the drawn phone (the
        /// same pose at s = 0), so the handset's contact darkening on the desk (URP's SSAO, which reads its depth) does not drop at the
        /// switch; shrunk away (smoothstep) from s = 0 to s = StandInUntil, then destroyed.</summary>
        public const float StandInUntil = .35f;
        // ---- the pocket (section 6)
        /// <summary>The pocket, camera-relative from the commit (the clearance round of 12-11): up off the desk first, then right and
        /// down, one gesture. The glass centre comes PocketNear x d toward the lens over the first PocketNearUntil of the pocket
        /// (min-jerk: the hand lifts the phone off the desk toward the body), and goes PocketRight x the reference half width right
        /// (u^PocketRightPow) and PocketDown x the reference half height down (u^PocketDownPow), out through the frame's lower-right corner
        /// region (the player's right pocket). The reference frame is the 16:9 frame at d with the field of view and the aspect of the
        /// commit's frame: its drawn half height, or the half width's 16:9 height where the view is narrower than 16:9 (the iPad keeps
        /// 16:9's width and draws taller), so the path is the same in the world on every screen. The turn on u^PocketTurnPow: tipping
        /// PocketTipDeg (the top toward the lens, the face toward the body: upright into the pocket) and PocketTwistDeg about the view axis
        /// (positive clockwise; -20: the top toward the body's midline), late, so the tipping base end stays high until it is clear. The
        /// beat at PocketBeatShare of it.</summary>
        public const float PocketSeconds = .35f, ReducePocketSeconds = .25f, PocketBeatShare = (.80f - Commit) / PocketSeconds;
        public const float PocketNear = .44f, PocketNearUntil = .80f, PocketRight = .90f, PocketRightPow = 3f, PocketDown = 1.60f, PocketDownPow = 4.5f;
        public const float PocketTipDeg = 45f, PocketTwistDeg = -20f, PocketTurnPow = 3f;
        /// <summary>The pocket's clearance, whatever stands on the desk: while the handset is in view its lowest point (its kit box)
        /// stays PocketClear above the height it lay at (the take's rest height); where the path would take it lower it is lifted straight
        /// up. The floor starts where the pocket starts (the commit's tilt can leave a corner a few millimetres under PocketClear: 41 mm on
        /// the canonical take) and reaches PocketClear by PocketClearRise of the pocket (min-jerk), never a step.</summary>
        public const float PocketClear = .05f, PocketClearRise = .5f;
        public const float End = Commit + BlendOut;
        // ---- finishing fast (section 9): the lift and turn completed, then the flight or the pocket; the yield's pocket
        public const float FastComplete = .10f, FastFlight = .25f, FastPocket = .20f, YieldPocket = .15f;
        // ---- the first-take guide's deal (design 17.3)
        /// <summary>PutAway is dealt GuideDeal after the phone stands Up with its Map (N30's and L3's wait: 1.40 s into a normal take); on
        /// a take that ran its full length never before GuideHudBack, the HUD back (HudUntil and the rig's HudFadeSeconds: 1.25 s). After
        /// a raise of the core's own the phone has GuideUpWait to stand Up, else nothing is dealt.</summary>
        public const float GuideDeal = .30f, GuideHudBack = HudUntil + FrontRoomsShotTimings.HudFadeSeconds, GuideUpWait = 1f;
    }

    /// <summary>The hook's value, one delegate (compared to tell ours from another presenter).</summary>
    public static readonly Func<Transform, Action, bool> Presenter = Present;

    /// <summary>The names the interaction line's calls are bound by (their asks I2 and I1, design section 8); OnMapName names the core's
    /// own raise from code (FrontRoomsPhoneLink.RaiseOnMap) in LastRaise.</summary>
    public const string InHandName = "RaiseOnMapInHand", HoldName = "RaiseInputHold", OnMapName = "RaiseOnMap";

    // ---------------------------------------------------------------- readings (harness, post, tests)
    /// <summary>A take is being shown (from E-down to its end or abort).</summary>
    public static bool Running => state != State.Idle;
    /// <summary>The take's clock (s from E-down): the rig shot's age, then its own while a shortened shot's tail runs.</summary>
    public static float Clock => t;
    /// <summary>The share of the take's look on screen, 0..1: the shot's eased weight x Camera motion; 0 in place or with none.</summary>
    public static float Weight => handle != null && !handle.Ended && !inPlace ? handle.EasedWeight * Mathf.Clamp01(FrontRoomsSettings.CameraMotionScale) : 0f;
    /// <summary>The rig shot's kind: ShotKind.PhoneTake once the level line appends it (L3), else KeyPickup (no listener reacts to it).</summary>
    public static ShotKind TakeKind { get { ResolveKind(); return takeKind; } }
    /// <summary>The ending of the take that runs (or ran last).</summary>
    public static TakeEnd Ending => ending;
    /// <summary>The take that runs (or ran last) was the launch's first.</summary>
    public static bool FirstTake => firstTake;
    /// <summary>One line on the last take begun (pose D, travel, ending, the calls bound), for harnesses.</summary>
    public static string LastTake { get; private set; } = "";
    /// <summary>The camera's dip target of the take that runs (world), and the subject it looks at.</summary>
    public static Pose PoseDNow => poseD;
    public static Vector3 Subject => subject;
    /// <summary>The handset's rest height of the take that runs (or ran last): its lowest point (world y) where it lay at E-down.</summary>
    public static float RestHeight => restY;
    /// <summary>The largest straight-up lift the pocket's clearance gave the handset in a frame it stayed in view (m; 0 when the path
    /// itself kept PocketClear), for the pocket that runs (or ran last).</summary>
    public static float PocketLift { get; private set; }
    /// <summary>The interaction line's I2 and I1 are in this build (bound by name).</summary>
    public static bool InHandBound { get { BindCore(); return raiseInHand != null; } }
    public static bool HoldBound { get { BindCore(); return holdField != null || holdProp != null; } }
    /// <summary>The raise the take that runs (or ran last) called: InHandName (I2, at the body's landing), OnMapName (the core's own
    /// raise, FrontRoomsPhoneLink.RaiseOnMap: the no-body fallback, or the landing while I2 is absent), or "" (none: a pocket ending, a
    /// run's bend, a yield, an abort), for tests and harnesses.</summary>
    public static string LastRaise { get; private set; } = "";
    /// <summary>A GuideDeal is armed and not yet raised.</summary>
    public static bool GuidePending => deal != Deal.None;
    /// <summary>The take's clock (s from E-down, run on past the End) when GuideDeal was raised for the take that runs (or ran last), and
    /// the beat; -1 when none was.</summary>
    public static float LastGuideAt { get; private set; } = -1f;
    public static GuideBeat LastGuideBeat { get; private set; }

    enum State { Idle, Desk, Fast, Flight, Pocket, Tail }
    static State state;
    static TakeEnd ending;
    static bool firstTake, launchTakeSeen, cardWarned;
    static FrontRoomsMapWorld map;
    static FrontRoomsMapHunter hunter;
    static int floor = 1;
    static bool gamePaused;
    static FrontRoomsCameraRig rig;
    static Camera cam;
    static ShotHandle handle;
    static Action closeCall;
    static bool closedCalled;
    // the clock and the beats landed (bits of TakeBeat)
    static float t;
    static int landed;
    // the camera: the eye at E-down, pose D, the travel and the FOV's ramp, in place, the FOV released, the return sped up
    static Pose eyeAtDown, poseD;
    static Vector3 subject, faceTarget;
    static float travel, fovIn, lastWeight;
    static bool inPlace, fovReleased, fovHeldBack, sightFallback;
    // the handset: its object, renderers, the kit's frame (pivot and glass centre, kit metres), its scale, its pose at the start and at
    // the end of its lift and turn
    static Transform handset;
    static readonly List<Renderer> renderers = new List<Renderer>(8);
    static readonly List<LODGroup> lods = new List<LODGroup>(2);
    static Vector3 pivotKit, lcdKit, kitScale = Vector3.one, pivotWorld0, endPos;
    // the kit's box (kit metres) and the handset's rest height (its lowest point where it lay at E-down, world y)
    static Vector3 kitMin, kitMax;
    static float restY;
    static Quaternion rot0 = Quaternion.identity, endRot = Quaternion.identity;
    // leaving the desk: the start of the flight or the pocket, its length and curve, the body flying it, the run's bend
    static float leaveStart, leaveSeconds, bendFrom;
    static bool leaveSmooth, bending, committed, holdRaise, ownRaise, yielded, raiseAtPocketEnd, pocketBeat, pocketHidden;
    static FrontRoomsPhoneBody flyingBody;
    // the guide's deal (design 17.3): the take left the desk by a fast finish (a cancel: no HUD floor), it asked for a raise (ours
    // or the yield's: no BringBack), the deal's state, beat, clock (the take's, run on past the End), moment and the latest the phone
    // may stand Up, whether the HUD floor holds, and whether this take has dealt
    enum Deal { None, WaitUp, Due }
    static Deal deal;
    static GuideBeat dealBeat;
    static float dealClock, dealAt, dealUpBy;
    static bool leftFast, raiseAsked, dealHudFloor, dealDone;
    static readonly Func<bool> LinkUp = () => FrontRoomsPhoneLink.Up;
    /// <summary>The phone stands Up (FrontRoomsPhoneLink.Up), read while PutAway waits for it; tests replace it (reset at
    /// SubsystemRegistration; declared after LinkUp, which it starts as).</summary>
    internal static Func<bool> PhoneUp = LinkUp;
    // the pocket, camera-local from where it began: the glass centre, the rotation, the distance and the reference frame's half height
    // and width there; the clearance floor's shortfall at its start
    static Vector3 pocketFrom;
    static Quaternion pocketFromRot = Quaternion.identity;
    static float pocketD, pocketHalfH, pocketHalfW, pocketFloorShort;
    // the flight's stand-in (section 5): the copy of the world handset's LOD0 renderers the body poses under the drawn phone; the lists
    // are reused (filled once, at the commit)
    static GameObject standIn;
    static readonly List<Renderer> standInSkip = new List<Renderer>(8);
    static readonly List<MeshFilter> standInFilters = new List<MeshFilter>(8);
    // finishing fast: where the handset stood when the shot was cut short
    static float fastStart;
    static Vector3 fastFromLcd;
    static Quaternion fastFromRot = Quaternion.identity;
    static Vector3 camPos, lastPlace;
    static Quaternion camRot = Quaternion.identity;
    static ShotKind takeKind;
    static bool kindResolved;
    static int autopilotSeen = -1;
    static Runner runner;
    static readonly RaycastHit[] hits = new RaycastHit[16];
    static readonly Func<Pose> TakePoseFn = TakePose;
    static readonly Func<float> TakeFovFn = TakeFov;
    static readonly Func<bool> RaiseHoldFn = RaiseHeld;
    // the interaction line's calls, by name (once)
    static bool coreLooked;
    static Action<int> raiseInHand;
    static FieldInfo holdField;
    static PropertyInfo holdProp;

    static float Motion => Mathf.Clamp01(FrontRoomsSettings.CameraMotionScale);
    static bool Reduce => FrontRoomsHandheld.ReduceMotion;

    // ---------------------------------------------------------------- wiring (FrontRoomsPhoneSetShot's pattern)
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Cleanup();
        closeCall = null;
        closedCalled = false;
        Unhook();
        map = null;
        gamePaused = false;
        launchTakeSeen = cardWarned = false;
        LaterRuns = DefaultLaterRuns;
        CardCloseUp = DefaultCardCloseUp;
        LastTake = "";
        // the guide's deal: nothing armed, no listener kept from a play before (domain reload off), the phone's own Up
        DisarmDeal();
        dealDone = raiseAsked = leftFast = false;
        GuideDeal = null;
        PhoneUp = LinkUp;
        LastRaise = "";
        LastGuideAt = -1f;
        LastGuideBeat = GuideBeat.PutAway;
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
        FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        FrontRoomsPhoneLink.PhoneRaiseStarted -= OnRaiseStarted;
        FrontRoomsPhoneLink.PhoneRaiseStarted += OnRaiseStarted;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        // Anything left from an earlier run is over (its map's closed() files nothing once that map is gone).
        CallClosed();
        Abort();
        Unhook();
        map = world;
        hunter = relay;
        floor = 1;
        gamePaused = false;
        // Only to end the shot at a catch; nothing here reads the Relay's state (rule 11).
        if (hunter != null) hunter.Caught += OnCaught;
        if (map != null)
        {
            // The hook is the level line's: set it only when free or already ours, never over another presenter.
            if (map.LoosePhonePresenter == null || map.LoosePhonePresenter == Presenter) map.LoosePhonePresenter = Presenter;
            map.LoosePhoneTaken -= OnLoosePhoneTaken;
            map.LoosePhoneTaken += OnLoosePhoneTaken;
        }
        BindCore();
        SetRaiseHold(true);
    }

    static void OnMapRunEnded()
    {
        // Teardown: closed() still due is called before the pieces go (the map's closure guards its own end).
        CallClosed();
        Abort();
        if (map != null)
        {
            if (map.LoosePhonePresenter == Presenter) map.LoosePhonePresenter = null;
            map.LoosePhoneTaken -= OnLoosePhoneTaken;
        }
        SetRaiseHold(false);
        Unhook();
        map = null;
        gamePaused = false;
    }

    static void Unhook()
    {
        if (!ReferenceEquals(hunter, null)) hunter.Caught -= OnCaught;
        hunter = null;
    }

    static void OnPaused(bool paused) => gamePaused = paused;

    static void OnFloorChanged(FrontRoomsMapWorld world, FrontRoomsMapHunter relay, int newFloor) => floor = newFloor;

    // Any take of the launch, presented or plain: the launch's first take is spent (a first take that stayed plain still counts).
    static void OnLoosePhoneTaken(Vector3 at, bool presented) => launchTakeSeen = true;

    // A catch ends the shot at once (the run is over).
    static void OnCaught() => Abort();

    // ---------------------------------------------------------------- the take
    /// <summary>
    /// The level line's hook (FrontRoomsMapWorld.LoosePhonePresenter), inside the take in the press frame: the handset (under the map,
    /// its world pose kept) and what to call once the shot is over. True: the shot is ours (the map keeps the handset; the game raises
    /// nothing itself). False: the plain take. Never throws.
    /// </summary>
    public static bool Present(Transform handsetTransform, Action closed)
    {
        if (handsetTransform == null || state != State.Idle || Autopilot()) return false;
        var r = FrontRoomsRigSlot.Rig;
        if (r == null) return false;
        try
        {
            bool first;
            var end = ChooseEnding(out first);
            // In place only while what the shot shows is still building (the level line's SettledForShots: on handhelds the needed-now
            // chunks, never the prefetch row; equal to Settled elsewhere), so H6's stepped build never makes a phone play in place.
            var settled = map == null || map.SettledForShots;
            return Begin(handsetTransform, closed, r, CameraOf(r), !settled, end, first);
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            Undo();
            return false;
        }
    }

    // The launch's first take ends raised (or, with R2.1 on and built, in the pocket); later ones as Red's switch says (raised by
    // default since 12-11 16:3x, design 17.1: first now decides only CardCloseUp and the LastTake text).
    static TakeEnd ChooseEnding(out bool first)
    {
        first = !launchTakeSeen;
        if (!first) return LaterRuns;
        if (CardCloseUp && !cardWarned)
        {
            cardWarned = true;
            Debug.Log("[FrontRoomsPhoneTakeShot] CardCloseUp is on, but the tutorial line's R2.1 card close-up is not built (no card kit, no words, "
                + "no level line L4): the launch's first take ends raised, as with it off.");
        }
        return TakeEnd.Raise;
    }

    static Camera CameraOf(FrontRoomsCameraRig r)
    {
        var c = r != null && r.Eye != null ? r.Eye.GetComponentInChildren<Camera>() : null;
        return c != null ? c : Camera.main;
    }

    /// <summary>
    /// The take's start (Present's body; tests call it with their own rig): pose D from the eye at E-down and the handset's end pose (one
    /// fixed-point step), the sight line, the rig shot, LOD0 forced. False with nothing changed when it cannot run.
    /// </summary>
    internal static bool Begin(Transform h, Action closed, FrontRoomsCameraRig r, Camera c, bool place, TakeEnd end, bool first)
    {
        if (h == null || r == null || c == null || state != State.Idle) return false;
        renderers.Clear();
        h.GetComponentsInChildren(true, renderers);
        if (renderers.Count == 0) return false;
        EnsureRunner();
        rig = r;
        cam = c;
        handset = h;
        inPlace = place;
        ending = end;
        firstTake = first;
        KitFrame(out var pivotBase, out var pivotTop, out lcdKit, out kitMin, out kitMax);
        kitScale = h.lossyScale;
        rot0 = h.rotation;
        restY = LowestY(h.position, h.rotation);
        PocketLift = 0f;
        eyeAtDown = rig.BaseEye;
        var e = eyeAtDown.position;
        // The pivot: the end nearer the eye (from the guard's side the base end; from across the desk the top end).
        pivotKit = Flat(h.TransformPoint(pivotBase), e) <= Flat(h.TransformPoint(pivotTop), e) ? pivotBase : pivotTop;
        pivotWorld0 = h.TransformPoint(pivotKit);
        var motion = inPlace ? 0f : Motion;
        // The subject, one fixed-point step: the lying glass centre raised SubjectRaise, pose D for it, the end pose facing it.
        var d0 = PoseD(h.TransformPoint(lcdKit) + Vector3.up * T.SubjectRaise, e);
        EndPose(Vector3.Lerp(e, d0.position, motion), out endPos, out endRot);
        subject = LcdAt(endPos, endRot);
        poseD = PoseD(subject, e);
        sightFallback = !SightClear(poseD.position, subject);
        // A blocked sight line: the camera stays at the eye, looking at the subject (the FOV only).
        if (sightFallback) poseD = new Pose(e, LookAt(subject - e));
        faceTarget = Vector3.Lerp(e, poseD.position, motion);
        EndPose(faceTarget, out endPos, out endRot);
        travel = Travel(Vector3.Distance(poseD.position, e));
        fovIn = Mathf.Max(travel, T.FovSeconds);
        // LOD0 from E-down: no level swaps in while it moves at the eye (the body forces it on its own handset too).
        lods.Clear();
        h.GetComponentsInChildren(true, lods);
        for (var i = 0; i < lods.Count; i++)
            if (lods[i] != null) lods[i].ForceLOD(0);
        lods.Clear();
        t = 0f;
        landed = 0;
        committed = fovReleased = fovHeldBack = bending = yielded = raiseAtPocketEnd = pocketBeat = pocketHidden = false;
        flyingBody = null;
        // a new take: its own guide's deal (a pending one from a take before is superseded)
        DisarmDeal();
        dealDone = raiseAsked = leftFast = false;
        LastRaise = "";
        LastGuideAt = -1f;
        closeCall = closed;
        closedCalled = false;
        holdRaise = true;
        // The state before the rig's ShotStarted, so the post's listener knows the shot is ours.
        state = State.Desk;
        handle = rig.BeginShot(new ShotSpec
        {
            kind = TakeKind, focus = subject,
            target = inPlace ? null : TakePoseFn,
            fov = inPlace ? null : TakeFovFn,
            blendIn = 0f,                                     // our curves bring the camera in
            blendOut = T.BlendOut,                            // the return from the commit (EndShot)
            lockMove = true, lockLook = true,                 // to the commit (the rig frees them as the shot ends)
            cancel = ShotCancel.PlayerInput | ShotCancel.Relay,
            duration = 0f, hudUntil = T.HudUntil, fullPose = false, ease = ShotEase.Cubic,
        });
        lastWeight = handle != null ? handle.Weight : 1f;
        lastPlace = subject;
        LastTake = "take: " + (first ? "the launch's first" : "a later run's") + ", ending " + end + (inPlace ? ", in place" : "")
            + ", eye " + e.ToString("F3") + ", subject " + subject.ToString("F3") + ", pose D " + poseD.position.ToString("F3")
            + (sightFallback ? " (sight line blocked: at the eye)" : "") + ", " + Vector3.Distance(subject, poseD.position).ToString("F3") + " m from the subject"
            + ", travel " + travel.ToString("F3") + " s, FOV in " + fovIn.ToString("F3") + " s, pivot " + (pivotKit == pivotBase ? "base" : "top")
            + ", motion " + motion.ToString("F2") + ", I2 " + (InHandBound ? "bound" : "absent (RaiseOnMap)") + ", I1 " + (HoldBound ? "bound" : "absent (yield)")
            + ", body " + (FrontRoomsPhoneBody.Current != null ? "present" : "none");
        return true;
    }

    // ---------------------------------------------------------------- pure parts (tests)
    /// <summary>
    /// Pose D (design section 3) for subject <paramref name="s"/> and eye <paramref name="e"/>: DipDrop below the eye, on the flat line
    /// from the subject toward the eye at the flat distance that looks DipPitchDeg down at it, held to at most DipMaxIn closer than the
    /// eye, at least DipMinFlat out, and never farther than the eye (never backing away); looking at the subject, no yaw of its own.
    /// </summary>
    public static Pose PoseD(Vector3 s, Vector3 e)
    {
        var flat = new Vector3(e.x - s.x, 0f, e.z - s.z);
        var flatLength = flat.magnitude;
        var h = flatLength > 1e-4f ? flat / flatLength : Vector3.forward;
        var y = e.y - T.DipDrop;
        var dStar = (y - s.y) / Mathf.Tan(T.DipPitchDeg * Mathf.Deg2Rad);
        var d = Mathf.Min(flatLength, Mathf.Max(dStar, Mathf.Max(flatLength - T.DipMaxIn, T.DipMinFlat)));
        var position = new Vector3(s.x, y, s.z) + h * d;
        return new Pose(position, LookAt(s - position));
    }

    /// <summary>The dip's travel for a distance (m): TravelBase + TravelPerMetre per metre, held to TravelMin..TravelMax.</summary>
    public static float Travel(float metres) => Mathf.Clamp(T.TravelBase + T.TravelPerMetre * metres, T.TravelMin, T.TravelMax);

    /// <summary>The share of a move of <paramref name="seconds"/> after <paramref name="elapsed"/> s, 0..1, reaching 1 within 1e-4 s of its
    /// end: the take's clock sums 1/60 s steps in float, so the move's last frame can read a hair short of it and the landing would come
    /// a frame late (the commit's own tolerance).</summary>
    public static float Share(float elapsed, float seconds)
    {
        seconds = Mathf.Max(seconds, 1e-3f);
        return elapsed + 1e-4f >= seconds ? 1f : Mathf.Clamp01(elapsed / seconds);
    }

    /// <summary>Minimum jerk on 0..1: 10x^3 - 15x^4 + 6x^5 (clamped).</summary>
    public static float MinJerk(float x)
    {
        x = Mathf.Clamp01(x);
        return x * x * x * (10f + x * (-15f + 6f * x));
    }

    /// <summary>The hand's roll (degrees) at the turn's linear share x: HandRollDeg sin(2 pi x)(1 - x), 0 outside the turn.</summary>
    public static float RollAt(float x) => x <= 0f || x >= 1f ? 0f : T.HandRollDeg * Mathf.Sin(2f * Mathf.PI * x) * (1f - x);

    static Quaternion LookAt(Vector3 d) =>
        d.sqrMagnitude > 1e-10f ? Quaternion.LookRotation(d, Mathf.Abs(Vector3.Dot(d.normalized, Vector3.up)) > .999f ? Vector3.forward : Vector3.up) : Quaternion.identity;

    static float Flat(Vector3 a, Vector3 b)
    {
        a.y = 0f;
        b.y = 0f;
        return Vector3.Distance(a, b);
    }

    // ---------------------------------------------------------------- the handset's frame and poses (section 4)
    // The kit's ends at its back face (the pivots), its glass centre and its box, kit metres: the sidecar's bounds and lcd anchor, else
    // Kit_Phone_Handset's own numbers.
    static void KitFrame(out Vector3 pivotBase, out Vector3 pivotTop, out Vector3 lcd, out Vector3 min, out Vector3 max)
    {
        var info = FrontRoomsKitLibrary.GetInfo(FrontRoomsMapWorld.LoosePhoneKit);
        min = info != null ? info.Min : new Vector3(-.033f, 0f, -.023f);
        max = info != null ? info.Max : new Vector3(.034f, .1976f, .0152f);
        if (max.y - min.y < .01f) { min = new Vector3(-.033f, 0f, -.023f); max = new Vector3(.034f, .1976f, .0152f); }
        pivotBase = new Vector3(0f, min.y, min.z);
        pivotTop = new Vector3(0f, max.y, min.z);
        if (info == null || !info.TryAnchor("lcd", out lcd)) lcd = new Vector3(0f, .1455f, .013f);
    }

    static Vector3 Scaled(Vector3 kit) => Vector3.Scale(kit, kitScale);

    // The handset's lowest point (world y) at a pose: the lowest corner of its kit box, exact for any rotation (no allocation).
    static float LowestY(Vector3 position, Quaternion rotation)
    {
        var centre = position + rotation * Scaled((kitMin + kitMax) * .5f);
        var half = Scaled((kitMax - kitMin) * .5f);
        return centre.y - Mathf.Abs((rotation * Vector3.right).y * half.x) - Mathf.Abs((rotation * Vector3.up).y * half.y)
            - Mathf.Abs((rotation * Vector3.forward).y * half.z);
    }

    static Vector3 LcdAt(Vector3 position, Quaternion rotation) => position + rotation * Scaled(lcdKit);

    // The end of the lift and turn: the pivot LiftMetres up, the shortest turn about it that points the face (kit +Z) at the target
    // from the glass centre (the centre moves with the turn: three steps settle it).
    static void EndPose(Vector3 target, out Vector3 position, out Quaternion rotation)
    {
        var pivot = pivotWorld0 + Vector3.up * T.LiftMetres;
        var face0 = rot0 * Vector3.forward;
        rotation = rot0;
        for (var i = 0; i < 3; i++)
        {
            var dir = target - (pivot + rotation * Scaled(lcdKit - pivotKit));
            if (dir.sqrMagnitude < 1e-8f) break;
            rotation = Quaternion.FromToRotation(face0, dir.normalized) * rot0;
        }
        position = pivot - rotation * Scaled(pivotKit);
    }

    // The handset on the desk at shot time: lifted at its pivot, turned toward its end pose about the pivot, the hand's roll about its
    // glass centre (none under Reduce Motion).
    static void DeskPose(float time, out Vector3 position, out Quaternion rotation)
    {
        var lift = T.LiftMetres * MinJerk((time - T.LiftStart) / (T.LiftEnd - T.LiftStart));
        var x = (time - T.TurnStart) / (T.TurnEnd - T.TurnStart);
        rotation = Quaternion.Slerp(rot0, endRot, MinJerk(x));
        position = pivotWorld0 + Vector3.up * lift - rotation * Scaled(pivotKit);
        var roll = Reduce ? 0f : RollAt(x);
        if (roll == 0f) return;
        var lcd = LcdAt(position, rotation);
        rotation = Quaternion.AngleAxis(roll, rotation * Vector3.forward) * rotation;
        position = lcd - rotation * Scaled(lcdKit);
    }

    static bool SightClear(Vector3 from, Vector3 to)
    {
        var d = to - from;
        var length = d.magnitude;
        if (length < 1e-3f) return true;
        var body = rig != null && rig.Eye != null ? rig.Eye.parent : null;
        var n = Physics.RaycastNonAlloc(from, d / length, hits, Mathf.Max(0f, length - .03f), ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = hits[i].collider;
            if (c == null || c is CharacterController) continue;
            if (body != null && c.transform.IsChildOf(body)) continue;
            if (handset != null && c.transform.IsChildOf(handset)) continue;
            return false;
        }
        return true;
    }

    // ---------------------------------------------------------------- the camera (section 3; the rig calls these inside its Tick)
    static Pose TakePose()
    {
        var e = rig != null ? rig.BaseEye : eyeAtDown;
        var time = handle != null ? handle.Age : t;
        var k = FrontRoomsCameraRig.Ease(Mathf.Clamp01(time / Mathf.Max(travel, 1e-3f)));
        var drift = DriftAt(time);
        var rotation = poseD.rotation * Quaternion.Euler(drift.x, drift.y, 0f);
        return new Pose(Vector3.Lerp(e.position, poseD.position, k), Quaternion.Slerp(e.rotation, rotation, k));
    }

    static float TakeFov()
    {
        // Cut short (the rig's Consume or the Relay this frame, a yield, a return sped up): the delta goes to ReleaseFov (0.4 s).
        if (fovHeldBack || (handle != null && handle.Cancelled))
        {
            ReleaseFovOnce();
            return 0f;
        }
        var time = handle != null ? handle.Age : t;
        return T.FovDeltaDeg * FrontRoomsCameraRig.Ease(Mathf.Clamp01(time / Mathf.Max(fovIn, 1e-3f)));
    }

    // The FOV a shortened shot showed eases back over MinFovChangeSeconds, whatever its pose does (the unlock's rule).
    static void ReleaseFovOnce()
    {
        fovHeldBack = true;
        if (fovReleased || inPlace || rig == null) return;
        fovReleased = true;
        rig.ReleaseFov(rig.ShotFovDelta, FrontRoomsShotTimings.MinFovChangeSeconds);
    }

    // A tenth of a degree of handheld drift on pitch and yaw while the handset stands up.
    static Vector2 DriftAt(float time)
    {
        var fade = Mathf.SmoothStep(0f, 1f, (time - T.DriftInStart) / (T.DriftInEnd - T.DriftInStart))
            * (1f - Mathf.SmoothStep(0f, 1f, (time - T.DriftOutStart) / (T.DriftOutEnd - T.DriftOutStart)));
        if (fade <= 0f) return Vector2.zero;
        return new Vector2(Mathf.PerlinNoise(time * T.DriftNoiseHz, .37f) * 2f - 1f, Mathf.PerlinNoise(.71f, time * T.DriftNoiseHz) * 2f - 1f) * (T.DriftDeg * fade);
    }

    static void ResolveKind()
    {
        if (kindResolved) return;
        kindResolved = true;
        takeKind = ShotKind.KeyPickup;
        try
        {
            if (Enum.IsDefined(typeof(ShotKind), "PhoneTake")) takeKind = (ShotKind)Enum.Parse(typeof(ShotKind), "PhoneTake");
        }
        catch (Exception) { takeKind = ShotKind.KeyPickup; }
    }

    // ---------------------------------------------------------------- the tick (the runner's LateUpdate, after the game's Update)
    /// <summary>One frame of the take: after the rig's Tick (the game's Update), before any camera renders. Then the guide's deal, which
    /// may come after the take's end (its clock runs on there).</summary>
    internal static void Step(float dt)
    {
        var running = state != State.Idle;
        if (running)
        {
            try
            {
                // The clock: the shot's age while the rig runs it (the pause freezes it), then its own for a shortened shot's tail.
                if (handle != null && !handle.Ended) t = handle.Age;
                else if (!gamePaused) t += Mathf.Max(0f, dt);
                switch (state)
                {
                    case State.Desk: TickDesk(); break;
                    case State.Fast: TickFast(); break;
                    case State.Flight: TickFlight(); break;
                    case State.Pocket: TickPocket(); break;
                    default: TickTail(); break;
                }
                WatchReturn(dt);
            }
            catch (Exception e)
            {
                Debug.LogException(e);
                Abort();
            }
        }
        if (deal != Deal.None) TickDeal(dt, running);
    }

    static void TickDesk()
    {
        if (handset == null) { Abort(); return; }
        // Cut short by the rig (S or a second E after 0.2 s, the Relay): finish fast, never back onto the desk.
        if (handle != null && handle.Cancelled) { BeginFast(); return; }
        // Dropped by the rig without a cancel (a run start, a teleport): over at once.
        if (handle == null || handle.Ended) { Abort(); return; }
        if (t + 1e-4f >= T.LiftStart) Raise(TakeBeat.Lift, LcdAt(handset.position, handset.rotation));
        if (t + 1e-4f >= T.Commit)
        {
            Commit(false);
            return;
        }
        DeskPose(t, out var position, out var rotation);
        handset.SetPositionAndRotation(position, rotation);
    }

    // The commit (0.55 s, or a fast finish's end): the handset at its end pose, the camera's return (EndShot), then the hand or the pocket.
    static void Commit(bool fast)
    {
        committed = true;
        Vector3 p;
        Quaternion r;
        if (!fast) DeskPose(T.Commit, out p, out r);
        else
        {
            p = endPos;
            r = endRot;
        }
        handset.SetPositionAndRotation(p, r);
        if (handle != null && !handle.Ended) rig.EndShot(handle);
        Raise(TakeBeat.Lift, LcdAt(p, r));
        Raise(TakeBeat.Commit, LcdAt(p, r));
        Leave(fast);
    }

    static void Leave(bool fast)
    {
        leaveStart = t;
        leftFast = fast;
        raiseAtPocketEnd = false;
        if (ending == TakeEnd.Raise)
        {
            var body = FrontRoomsPhoneBody.Current;
            ReadCamera();
            if (body != null && body.BeginFlight(handset, cam))
            {
                flyingBody = body;
                // Its contact darkening stays and goes with it: a stand-in copy, posed by the body under the drawn phone (s = 0: the
                // handset's own pose, the same depth for the SSAO) and shrunk away by StandInUntil.
                MakeStandIn(handset);
                if (standIn != null) body.SetFlightStandIn(standIn.transform, T.StandInUntil);
                // The body draws it from this frame (s = 0: the same pixels); the world handset goes from the frame.
                handset.gameObject.SetActive(false);
                leaveSeconds = fast ? T.FastFlight : Reduce ? T.ReduceFlightSeconds : T.FlightSeconds;
                leaveSmooth = Reduce;
                bending = false;
                bendFrom = 0f;
                state = State.Flight;
                flyingBody.SetFlight(0f, 0f, 0f);
                return;
            }
            // No body to fly it (none made, switched off): the pocket, then the core's own raise, from the right edge (design sections 5
            // and 17.1; WebGL's last case).
            raiseAtPocketEnd = true;
        }
        BeginPocket(fast ? T.FastPocket : Reduce ? T.ReducePocketSeconds : T.PocketSeconds);
    }

    // ---------------------------------------------------------------- finishing fast (section 9)
    static void BeginFast()
    {
        ReleaseFovOnce();
        state = State.Fast;
        fastStart = t;
        fastFromLcd = LcdAt(handset.position, handset.rotation);
        fastFromRot = handset.rotation;
        Raise(TakeBeat.Lift, fastFromLcd);
    }

    static void TickFast()
    {
        if (handset == null) { Abort(); return; }
        var k = Mathf.SmoothStep(0f, 1f, (t - fastStart) / T.FastComplete);
        var rotation = Quaternion.Slerp(fastFromRot, endRot, k);
        var lcd = Vector3.Lerp(fastFromLcd, LcdAt(endPos, endRot), k);
        handset.SetPositionAndRotation(lcd - rotation * Scaled(lcdKit), rotation);
        if (k >= 1f) Commit(true);
    }

    // ---------------------------------------------------------------- the flight (section 5; the body draws it)
    static void TickFlight()
    {
        if (flyingBody == null || !flyingBody.Flying) { Abort(); return; }
        var x = Share(t - leaveStart, leaveSeconds);
        var s = leaveSmooth ? Mathf.SmoothStep(0f, 1f, x) : MinJerk(x);
        // The stand-in has shrunk away (the body holds it off from StandInUntil): gone.
        if (standIn != null && s >= T.StandInUntil) DestroyStandIn();
        // A run during the flight puts the phone away (A79): the target slides to the aside pose over what is left, and no raise.
        if (!bending && FrontRooms3DGame.PlayerSprinting)
        {
            bending = true;
            bendFrom = s;
        }
        var b = !bending ? 0f : bendFrom >= .999f ? 1f : Mathf.Clamp01((s - bendFrom) / (1f - bendFrom));
        var arc = leaveSmooth ? 0f : T.FlightArc * 4f * s * (1f - s);
        flyingBody.SetFlight(s, arc, b);
        lastPlace = flyingBody.transform.position;
        // A close-up opened over the tail (only after a shortened shot): the flight is done at once.
        if (x >= 1f || FrontRooms3DGame.InspectingNow) LandFlight(bending);
    }

    static void LandFlight(bool bent)
    {
        var body = flyingBody;
        flyingBody = null;
        holdRaise = false;
        KillHandset();
        if (bent || body == null)
        {
            if (body != null) body.EndFlight(false);
            Raise(TakeBeat.Pocket, lastPlace);
        }
        else
        {
            // The landed pose held until the core's Lift reads 1, then the core drives as after any raise.
            body.EndFlight(true);
            var up = RaiseInHand(true);
            Raise(TakeBeat.Land, body.transform.position);
            // The guide's PutAway: 0.3 s after the phone stands Up (at once after I2: 1.40 s), not before the HUD is back.
            ArmPutAway(up, !leftFast);
        }
        state = State.Tail;
    }

    // The take's raise. In hand (the body's landing): I2, or until it exists the core's raise from code (the body holds the landed pose
    // while its IN runs). Not in hand (the no-body fallback, design 17.1): the core's own raise, FrontRoomsPhoneLink.RaiseOnMap, so the
    // phone comes up the normal way, from the right edge; I2 would set it Up at Lift 1 with no IN, in the hand, where no flight was
    // drawn. True when the phone stands Up from this call (I2's contract: the rules Up and Lift 1 in the call).
    static bool RaiseInHand(bool inHand)
    {
        BindCore();
        ownRaise = true;
        raiseAsked = true;
        var up = false;
        try
        {
            if (inHand && raiseInHand != null)
            {
                LastRaise = InHandName;
                raiseInHand(floor);
                up = true;
            }
            else
            {
                LastRaise = OnMapName;
                FrontRoomsPhoneLink.RaiseOnMap(floor);
            }
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            up = false;
            try
            {
                LastRaise = OnMapName;
                FrontRoomsPhoneLink.RaiseOnMap(floor);
            }
            catch (Exception e2) { Debug.LogException(e2); }
        }
        finally { ownRaise = false; }
        return up;
    }

    // ---------------------------------------------------------------- the pocket (section 6)
    static void BeginPocket(float seconds)
    {
        state = State.Pocket;
        leaveStart = t;
        leaveSeconds = Mathf.Max(.05f, seconds);
        pocketBeat = pocketHidden = false;
        ReadCamera();
        var inverse = Quaternion.Inverse(camRot);
        pocketFrom = inverse * (LcdAt(handset.position, handset.rotation) - camPos);
        pocketFromRot = inverse * handset.rotation;
        pocketD = Mathf.Max(.1f, pocketFrom.z);
        // The reference frame at d (design section 6, Appendix B): the 16:9 frame with the field of view and the aspect of this frame,
        // fixed from here, so the target stays where the hand puts it while the camera's return widens the view. Its half height is the
        // drawn one, or the half width's 16:9 height where the view is narrower than 16:9 (the iPad keeps 16:9's width and draws
        // taller): the path is the same in the world on every screen (what clears the desk on one clears it on all) and leaves through
        // the lower-right corner region of each (on a view wider than 16:9, the iPhone's, through its bottom edge's right part).
        var halfH = pocketD * Mathf.Tan(Mathf.Clamp(cam != null ? cam.fieldOfView : 76f, 1f, 179f) * .5f * Mathf.Deg2Rad);
        var halfW = halfH * Mathf.Clamp(cam != null ? cam.aspect : 16f / 9f, .25f, 4f);
        pocketHalfH = Mathf.Min(halfH, halfW * (9f / 16f));
        pocketHalfW = pocketHalfH * (16f / 9f);
        // The clearance's floor starts where the pocket does when that is under PocketClear (the commit's tilt; a yield from the desk).
        pocketFloorShort = Mathf.Max(0f, restY + T.PocketClear - LowestY(handset.position, handset.rotation));
    }

    static void TickPocket()
    {
        if (handset == null) { EndPocket(); return; }
        ReadCamera();
        var x = Share(t - leaveStart, leaveSeconds);
        var lift = PocketPose(x, out var lcd, out var rotation);
        handset.SetPositionAndRotation(lcd - rotation * Scaled(lcdKit), rotation);
        lastPlace = lcd;
        if (!pocketBeat && x + 1e-4f >= T.PocketBeatShare)
        {
            pocketBeat = true;
            Raise(TakeBeat.Pocket, lcd);
        }
        // Hidden once wholly out of the frame (the station set would show adopted renderers again: the object goes inactive).
        if (!pocketHidden && OutOfView())
        {
            pocketHidden = true;
            handset.gameObject.SetActive(false);
        }
        if (!pocketHidden && lift > PocketLift) PocketLift = lift;
        if (x >= 1f || FrontRooms3DGame.InspectingNow) EndPocket();
    }

    // The pocket's pose at share x (design section 6), from where it began in the camera: toward the lens first (min-jerk over
    // PocketNearUntil: up off the desk toward the body), right and down late (u^PocketRightPow, u^PocketDownPow) out through the frame's
    // lower-right corner region, one gesture whose speed rises every frame; the turn late (u^PocketTurnPow). Then the clearance, whatever
    // stands on the desk: the handset's lowest point never under PocketFloor (lifted straight up where the path would go lower).
    // Returns the lift (m, 0 when the path itself is clear).
    static float PocketPose(float x, out Vector3 lcd, out Quaternion rotation)
    {
        var near = MinJerk(x / T.PocketNearUntil);
        var across = Mathf.Pow(x, T.PocketRightPow);
        var down = Mathf.Pow(x, T.PocketDownPow);
        var turn = Mathf.Pow(x, T.PocketTurnPow);
        var z = Mathf.Max(.08f, pocketFrom.z - T.PocketNear * pocketD);
        var local = new Vector3(pocketFrom.x + T.PocketRight * pocketHalfW * across,
            pocketFrom.y + (-T.PocketDown * pocketHalfH - pocketFrom.y) * down,
            pocketFrom.z + (z - pocketFrom.z) * near);
        rotation = camRot * (Quaternion.AngleAxis(-T.PocketTwistDeg * turn, Vector3.forward) * Quaternion.AngleAxis(-T.PocketTipDeg * turn, Vector3.right) * pocketFromRot);
        lcd = camPos + camRot * local;
        var lift = PocketFloor(x) - LowestY(lcd - rotation * Scaled(lcdKit), rotation);
        if (lift <= 0f) return 0f;
        lcd.y += lift;
        return lift;
    }

    // The clearance's floor (world y) at share x: the rest height + PocketClear, from where the pocket began when that was lower
    // (min-jerk up to it by PocketClearRise: never a step).
    static float PocketFloor(float x) => restY + T.PocketClear - pocketFloorShort * (1f - MinJerk(x / T.PocketClearRise));

    static void EndPocket()
    {
        holdRaise = false;
        if (!pocketBeat) { pocketBeat = true; Raise(TakeBeat.Pocket, lastPlace); }
        KillHandset();
        state = State.Tail;
        // No body to fly the raise ending (design 17.1): the core's own raise, FrontRoomsPhoneLink.RaiseOnMap, so the phone comes up the
        // normal way, from the right edge, never I2's in-hand snap (a raise of the player's own has yielded it). The guide's PutAway 0.3 s
        // after its Up.
        if (raiseAtPocketEnd && !yielded)
        {
            RaiseInHand(false);
            ArmPutAway(false, !leftFast);
        }
        raiseAtPocketEnd = false;
    }

    // The handset's renderers' bounds wholly below or right of the frame.
    static bool OutOfView()
    {
        if (cam == null) return false;
        var any = false;
        var b = new Bounds();
        for (var i = 0; i < renderers.Count; i++)
        {
            var r = renderers[i];
            if (r == null || !r.enabled) continue;
            if (!any) { b = r.bounds; any = true; }
            else b.Encapsulate(r.bounds);
        }
        if (!any) return true;
        var c = b.center;
        var e = b.extents;
        var minY = float.MaxValue;
        var maxY = float.MinValue;
        var minX = float.MaxValue;
        for (var i = 0; i < 8; i++)
        {
            var corner = c + new Vector3((i & 1) == 0 ? -e.x : e.x, (i & 2) == 0 ? -e.y : e.y, (i & 4) == 0 ? -e.z : e.z);
            var v = cam.WorldToViewportPoint(corner);
            if (v.z <= 0f) continue;
            minY = Mathf.Min(minY, v.y);
            maxY = Mathf.Max(maxY, v.y);
            minX = Mathf.Min(minX, v.x);
        }
        return maxY < -.005f || minX > 1.005f || maxY == float.MinValue;
    }

    // ---------------------------------------------------------------- the end
    static void TickTail()
    {
        // Over once the rig has the camera home (the shot removed: 1.35 s, or a shortened shot's end).
        if (handle != null && !handle.Ended) return;
        Raise(TakeBeat.End, lastPlace);
        holdRaise = false;
        // A take that asked no raise left the phone away (a run's bend in the flight, the pocket ending): the guide's way back from its
        // End (design 17.3), raised by TickDeal after this frame's closed().
        if (!raiseAsked) ArmBringBack();
        Cleanup();
        CallClosed();
    }

    // ---------------------------------------------------------------- the guide's deal (design 17.3, 17.12; see GuideDeal)
    // PutAway after the take's raise: due T.GuideDeal after the phone stands Up (upNow: in this frame, I2's contract; else when PhoneUp
    // first reads true, within T.GuideUpWait), on a take that ran its full length never before T.GuideHudBack. Once a take.
    static void ArmPutAway(bool upNow, bool hudFloor)
    {
        if (dealDone || deal != Deal.None) return;
        dealBeat = GuideBeat.PutAway;
        dealHudFloor = hudFloor;
        dealClock = t;
        if (upNow) DueAfterUp();
        else
        {
            deal = Deal.WaitUp;
            dealUpBy = t + T.GuideUpWait;
        }
    }

    static void DueAfterUp()
    {
        deal = Deal.Due;
        dealAt = dealClock + T.GuideDeal;
        if (dealHudFloor) dealAt = Mathf.Max(dealAt, T.GuideHudBack);
    }

    // BringBack at the End of a take that left the phone away: due now (raised in this frame unless the game is paused).
    static void ArmBringBack()
    {
        if (dealDone || deal != Deal.None) return;
        dealBeat = GuideBeat.BringBack;
        dealClock = dealAt = t;
        deal = Deal.Due;
    }

    // Nothing armed (a teardown, a new take, the statics' reset).
    static void DisarmDeal() => deal = Deal.None;

    // The deal's frame, after the take's: its clock is the take's while the take ran this frame (the shot's Age, or the tail's own),
    // then its own, which stands still while the game is paused; nothing is raised paused. No allocation (PhoneUp is a cached delegate).
    static void TickDeal(float dt, bool ranThisFrame)
    {
        if (ranThisFrame) dealClock = t;
        else if (!gamePaused) dealClock += Mathf.Max(0f, dt);
        if (gamePaused) return;
        if (deal == Deal.WaitUp)
        {
            var probe = PhoneUp ?? LinkUp;
            var up = false;
            try { up = probe(); }
            catch (Exception e) { Debug.LogException(e); }
            if (up) DueAfterUp();
            else
            {
                // never stood Up (the core refused the raise, or no phone runs): nothing to deal
                if (dealClock > dealUpBy) deal = Deal.None;
                return;
            }
        }
        if (deal != Deal.Due || dealClock + 1e-4f < dealAt) return;
        deal = Deal.None;
        dealDone = true;
        LastGuideBeat = dealBeat;
        LastGuideAt = dealClock;
        RaiseGuide(dealBeat);
    }

    // Each handler on its own, in a try (FrontRoomsMapWorld.RaiseChunkShifted's way); the list is read once a take, never a frame.
    static void RaiseGuide(GuideBeat beat)
    {
        var handlers = GuideDeal;
        if (handlers == null) return;
        foreach (Action<GuideBeat> handler in handlers.GetInvocationList())
        {
            try { handler(beat); }
            catch (Exception e) { Debug.LogException(e); }
        }
    }

    // After the commit the rig returns over BlendOut; a Relay that shortens it (CancelForRelay on an ending shot) speeds the pose, so
    // the FOV is handed to ReleaseFov there (never faster than MinFovChangeSeconds).
    static void WatchReturn(float dt)
    {
        if (handle == null || handle.Ended)
        {
            lastWeight = 0f;
            return;
        }
        var w = handle.Weight;
        if (committed && !fovHeldBack && lastWeight - w > Mathf.Max(dt, 1e-3f) / T.BlendOut * 1.5f + 1e-3f) ReleaseFovOnce();
        lastWeight = w;
    }

    // ---------------------------------------------------------------- a raise this shot did not start (the I1 fallback)
    static void OnRaiseStarted()
    {
        if (ownRaise || state == State.Idle || state == State.Tail) return;
        try
        {
            yielded = true;
            // That raise brings the phone up: the guide's PutAway 0.3 s after its Up (no HUD floor: the shot is cut short).
            raiseAsked = true;
            ArmPutAway(false, false);
            switch (state)
            {
                case State.Desk:
                case State.Fast:
                    // Before the commit: the camera back fast, the handset into the pocket over YieldPocket, no raise of ours.
                    ReleaseFovOnce();
                    if (handle != null && !handle.Ended) rig.CancelShot(handle, U.CancelCameraBack);
                    committed = true;
                    if (handset != null)
                    {
                        Raise(TakeBeat.Lift, LcdAt(handset.position, handset.rotation));
                        Raise(TakeBeat.Commit, LcdAt(handset.position, handset.rotation));
                        BeginPocket(T.YieldPocket);
                    }
                    else Abort();
                    break;
                case State.Flight:
                    // The body lands it at once and holds the landed pose while the core's IN runs: never two phones.
                    var body = flyingBody;
                    flyingBody = null;
                    holdRaise = false;
                    KillHandset();
                    if (body != null)
                    {
                        body.EndFlight(true);
                        Raise(TakeBeat.Land, body.transform.position);
                    }
                    state = State.Tail;
                    break;
                case State.Pocket:
                    // The pocket of the world handset goes from the frame now (the drawn phone comes in); no raise of ours at its end.
                    raiseAtPocketEnd = false;
                    if (handset != null && !pocketHidden)
                    {
                        pocketHidden = true;
                        handset.gameObject.SetActive(false);
                    }
                    break;
            }
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            Abort();
        }
    }

    // ---------------------------------------------------------------- I1: the raise input held (by name)
    static bool RaiseHeld() => holdRaise && state != State.Idle;

    static void BindCore()
    {
        if (coreLooked) return;
        coreLooked = true;
        try
        {
            var phone = typeof(FrontRoomsPhoneTakeShot).Assembly.GetType("FrontRoomsPhone");
            if (phone == null) return;
            const BindingFlags flags = BindingFlags.Public | BindingFlags.Static;
            var m = phone.GetMethod(InHandName, flags, null, new[] { typeof(int) }, null);
            if (m != null && m.ReturnType == typeof(void)) raiseInHand = (Action<int>)Delegate.CreateDelegate(typeof(Action<int>), m);
            holdField = phone.GetField(HoldName, flags);
            if (holdField != null && (holdField.FieldType != typeof(Func<bool>) || holdField.IsInitOnly || holdField.IsLiteral)) holdField = null;
            if (holdField == null)
            {
                holdProp = phone.GetProperty(HoldName, flags);
                if (holdProp != null && (holdProp.PropertyType != typeof(Func<bool>) || !holdProp.CanRead || !holdProp.CanWrite)) holdProp = null;
            }
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            raiseInHand = null;
            holdField = null;
            holdProp = null;
        }
    }

    // The core's hold set to ours at a run's start when free or ours, and given back at its end (never over another's).
    static void SetRaiseHold(bool on)
    {
        BindCore();
        if (holdField == null && holdProp == null) return;
        try
        {
            var now = holdField != null ? holdField.GetValue(null) : holdProp.GetValue(null);
            var ours = now != null && RaiseHoldFn.Equals(now);
            object want;
            if (on) { if (now != null && !ours) return; want = RaiseHoldFn; }
            else { if (!ours) return; want = null; }
            if (holdField != null) holdField.SetValue(null, want);
            else holdProp.SetValue(null, want);
        }
        catch (Exception e) { Debug.LogException(e); }
    }

    // ---------------------------------------------------------------- closing, aborting, cleaning
    /// <summary>The map's closed(), once (closedCalled; the map's own flag is the second guard). Its exceptions stay here.</summary>
    static void CallClosed()
    {
        if (closedCalled) return;
        var call = closeCall;
        closeCall = null;
        if (call == null) return;
        closedCalled = true;
        try { call(); }
        catch (Exception e) { Debug.LogException(e); }
    }

    /// <summary>Over at once (a catch, the run's end or start, the rig dropping the shot, an exception): the handset destroyed, the
    /// body's flight off, the raise hold released, the camera back fast, closed(). No beats are raised, and the guide's deal is
    /// dropped, also when it waits past the take's End (the take itself already over).</summary>
    internal static void Abort()
    {
        DisarmDeal();
        if (state == State.Idle) return;
        try
        {
            if (handle != null && !handle.Ended && rig != null)
            {
                ReleaseFovOnce();
                rig.CancelShot(handle, U.CancelCameraBack);
            }
        }
        catch (Exception e) { Debug.LogException(e); }
        Cleanup();
        CallClosed();
    }

    // Present threw: whatever it began is taken back (the shot dropped at once, the handset left to the map's plain take).
    static void Undo()
    {
        try
        {
            if (handle != null && !handle.Ended && rig != null) rig.CancelShot(handle, 0f);
        }
        catch (Exception) { }
        handset = null;
        closeCall = null;
        closedCalled = false;
        DisarmDeal();
        Cleanup();
    }

    static void Cleanup()
    {
        if (flyingBody != null)
        {
            try { flyingBody.EndFlight(false); }
            catch (Exception e) { Debug.LogException(e); }
        }
        flyingBody = null;
        KillHandset();
        state = State.Idle;
        holdRaise = false;
        // The rig and the handle stay known: a shot cut short still blends out on the rig, asking TakePose and TakeFov (and Weight).
        renderers.Clear();
    }

    static void KillHandset()
    {
        DestroyStandIn();
        var h = handset;
        handset = null;
        if (h == null) return;
        if (Application.isPlaying) UnityEngine.Object.Destroy(h.gameObject);
        else UnityEngine.Object.DestroyImmediate(h.gameObject);
    }

    // ---------------------------------------------------------------- the flight's stand-in (section 5)
    // At the commit the world handset leaves the frame for the body's flight, and with it the soft contact darkening round it on the
    // desk (the switch frame's halo). The handset casts no shadow-map shadow (FrontRoomsKitLibrary turns shadows off for kits under
    // 0.3 m): the halo is URP's SSAO, which reads the handset in the depth (the desktop's depth-normals prepass, the handheld's depth
    // copied after the opaques). So a copy of its LOD0 renderers (the same meshes, materials and settings: it draws as the handset did)
    // stays in the world for the flight's first third: the body poses it in the game camera exactly where and as large as it draws the
    // phone (at s = 0 the handset's own pose: the same depth, the same SSAO), so the drawn phone always covers it, and shrinks it about
    // the glass centre to nothing by StandInUntil while it rises toward the lens off the desk: the darkening goes with the phone. Made
    // once, at the commit (its few objects then; nothing a frame); destroyed on every end (KillHandset: the landing, a run's bend, a
    // yield, an abort, Caught, the run's end) and once it has shrunk away.
    static void MakeStandIn(Transform h)
    {
        DestroyStandIn();
        if (h == null) return;
        try
        {
            // the levels the handset does not draw (its LOD groups were forced to 0 at E-down)
            standInSkip.Clear();
            lods.Clear();
            h.GetComponentsInChildren(true, lods);
            for (var i = 0; i < lods.Count; i++)
            {
                if (lods[i] == null) continue;
                var levels = lods[i].GetLODs();
                for (var l = 1; l < levels.Length; l++)
                    if (levels[l].renderers != null) standInSkip.AddRange(levels[l].renderers);
            }
            lods.Clear();
            standInFilters.Clear();
            h.GetComponentsInChildren(false, standInFilters);
            GameObject root = null;
            var toLocal = h.worldToLocalMatrix;
            for (var i = 0; i < standInFilters.Count; i++)
            {
                var mf = standInFilters[i];
                if (mf == null || mf.sharedMesh == null) continue;
                var mr = mf.GetComponent<MeshRenderer>();
                if (mr == null || !mr.enabled || standInSkip.Contains(mr)) continue;
                if (root == null)
                {
                    // a plain scene object (it goes with the scene at a reload, as the handset does), out of the hierarchy view
                    root = new GameObject("FrontRoomsPhoneTakeShot stand-in") { hideFlags = HideFlags.HideInHierarchy };
                    root.transform.SetPositionAndRotation(h.position, h.rotation);
                    root.transform.localScale = h.lossyScale;
                }
                var rel = toLocal * mf.transform.localToWorldMatrix;
                var part = new GameObject(mf.name) { hideFlags = root.hideFlags, layer = mf.gameObject.layer };
                part.transform.SetParent(root.transform, false);
                part.transform.localPosition = rel.GetColumn(3);
                part.transform.localRotation = rel.rotation;
                part.transform.localScale = rel.lossyScale;
                part.AddComponent<MeshFilter>().sharedMesh = mf.sharedMesh;
                var copy = part.AddComponent<MeshRenderer>();
                copy.sharedMaterials = mr.sharedMaterials;
                copy.shadowCastingMode = mr.shadowCastingMode;
                copy.receiveShadows = mr.receiveShadows;
                copy.lightProbeUsage = mr.lightProbeUsage;
                copy.reflectionProbeUsage = mr.reflectionProbeUsage;
                copy.renderingLayerMask = mr.renderingLayerMask;
                copy.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
                copy.allowOcclusionWhenDynamic = false;
            }
            standInSkip.Clear();
            standInFilters.Clear();
            standIn = root;
        }
        catch (Exception e)
        {
            // no stand-in is a lesser picture, never a failed take
            Debug.LogException(e);
            DestroyStandIn();
        }
    }

    static void DestroyStandIn()
    {
        var c = standIn;
        standIn = null;
        if (flyingBody != null) flyingBody.SetFlightStandIn(null, T.StandInUntil);
        if (c == null) return;
        if (Application.isPlaying) UnityEngine.Object.Destroy(c);
        else UnityEngine.Object.DestroyImmediate(c);
    }

    static void Raise(TakeBeat beat, Vector3 at)
    {
        var bit = 1 << (int)beat;
        if ((landed & bit) != 0) return;
        landed |= bit;
        try { Beat?.Invoke(beat, at); }
        catch (Exception e) { Debug.LogException(e); }
    }

    static void ReadCamera()
    {
        if (cam == null) return;
        var ct = cam.transform;
        camPos = ct.position;
        camRot = ct.rotation;
    }

    static bool Autopilot()
    {
#if UNITY_EDITOR
        if (autopilotSeen < 0)
        {
            autopilotSeen = 0;
            try
            {
                var args = Environment.GetCommandLineArgs();
                for (var i = 0; i < args.Length; i++)
                    if (args[i] != null && args[i].StartsWith("-autopilot", StringComparison.OrdinalIgnoreCase)) { autopilotSeen = 1; break; }
            }
            catch (Exception) { }
        }
        return autopilotSeen == 1;
#else
        return false;
#endif
    }

    static void EnsureRunner()
    {
        if (runner != null || !Application.isPlaying) return;
        // Hidden, kept across R restarts (it holds no state of its own), like the set shot's.
        var go = new GameObject("FrontRoomsPhoneTakeShot runner") { hideFlags = HideFlags.HideAndDontSave };
        UnityEngine.Object.DontDestroyOnLoad(go);
        runner = go.AddComponent<Runner>();
    }

    /// <summary>After the game's Update (the rig has ticked) and the phone view's LateUpdate; before any camera renders.</summary>
    [AddComponentMenu("")]
    [DefaultExecutionOrder(1000)]
    sealed class Runner : MonoBehaviour
    {
        void LateUpdate() => Step(Time.deltaTime);

        void OnDestroy()
        {
            if (runner == this) runner = null;
        }
    }
}
