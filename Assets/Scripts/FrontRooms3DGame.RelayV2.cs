#if FRONTROOMS_RELAY_V2
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

// Relay v2's game side (RELAY_PURSUIT_REDESIGN sections 4-6; step V3a), compiled only with FRONTROOMS_RELAY_V2. Without the
// define (main's default) none of this exists and the game's v1 release, leash and park run as before.
// - The director (FrontRoomsRelayDirector) is made with the hunter at the run's start and ticked before it.
// - It arms at each floor's start-door shut (systems design P2), never while hunterTuning.releaseDelaySeconds is at least
//   FrontRoomsRelayDirector.NeverArmDelaySeconds (the tools shim: the EXAMINE and glass RT harnesses set 1e6 and place the
//   Relay themselves). On floor 1 with a station its first call is held until the onboarding's gate (Red 2026-10-30: 150
//   cells explored or 180 s; StationGateNow). In a station run the run's first dispatch, on whichever floor it comes, is
//   placed through FirstSend (C32; the generic ladder below floor 1) and carries the first send's grace.
// - Disturb: a sprint step +3, a player door move +1 (not the swing after an unlock), a key unlock +1; handheld walking
//   is 0 (Mobile.cs is not touched: it never reports). Glass and the station take are devices. The stairwells are
//   sanctuaries (gains 0, the dry clock paused).
// - The autopilot (editor): a debug Summon AutoSummonSeconds after Armed (unless floor 1's first call is held); PASS
//   needs the Relay on the map once; the EXIT scenario checks "armed at the shut, on the map within the first dispatch".
// - Step V3b: the station take goes only to the director (it re-dispatches the Relay on the map, or queues the call; v1's
//   HuntStation is not called), and the logs and the autopilot report carry the door outcomes (OPEN, push, break, WALL)
//   and the on-map device calls (re-dispatches, handoffs, sweeps).
// - Step V3c: a trip in a chase or a break is heard and queued (out at the next Away); the first send's RELAY lines carry
//   W at the placement, and its first warning sample (at the step-in) is logged (FirstSendSample, C32's W fix).
// - Step V4a: noises reach the hunter at the v2 loudness (RelayNoise; hearing is the tier's, in the hunter): sprint 27,
//   glass 60, the station take as a device 45, the door noise at one loudness until V5 split it by verb (below). The
//   walk (9 m, the Walk gait) was already wired in Mobile.cs and stays off the director: Attention 0. Step V6 adds the sash
//   pry: loudness 8 and Attention +8 as the sash gives (OnSashPried, FrontRooms3DGame.cs).
// - Step V4b: each lock-on with its distance and hold (C37), each chase's start distance (G5) and each G3 gate hold go to the log; the hunter's latch
//   drives the warning lamps (FrontRooms3DGame.cs), and ChaseGrace is no longer read (the game still holds it for its rows).
// - Step V5 (RELAY 10): the door verbs. The fast test is input only: sprinting, or within FastAfterSprintSeconds of the last
//   sprint frame (never the pull step or the title glide; on a phone the Run gait); the map reads it (map.PlayerFast) for
//   every player open (BARGE) and shut (SLAM), both in FastSwing.SwingSeconds, else EASE; the swing lock is on
//   (map.SwingLock). Each door move is heard at its verb's loudness (ease 6, barge 18, slam 27, the unlock's open 6, the
//   map's own as an ease) and adds its Attention with its source (ease +1, barge +8, slam +12; the unlock's +1 came at the
//   key's turn; the map's and the Relay's never count). A locked door's rattle: 6 m, +1. Steps: stepTime restarts with a
//   sprint, and a step is heard (noise, Attention) only HeardStepMetres or more from the last heard one.
// - A97 item 8 (50_lamp_territory.md 4.1, 4.2): the learning window is the director's, on unless the level profile's
//   learningWindow is off or -learningWindowOff says so (LearningWindowNow); the director is ticked every frame of map play,
//   armed or not, so its clock is game time; its open and its close are logged. The show stop is the hunter's (it needs the
//   territory lamps on): one RELAY line a try.
// - TR19 with TR1 (C07, decided 2026-10-21: RELAY 6's CALLED and 9.4's RESTORE; 总控 12-17, for Red's 「开子对话做最急的 5 条」): the
//   panel is heard. A placed call the player caused (CallTicks: their noise, or a trip of theirs that waited in the queued slot) and
//   the stair key's take on every floor (at once; floor 1's call stays held, A40) raise RelayCallTick; RESTORE raises RelayHumReturns;
//   RelayWarningHeld is the director's WarningFelt. FrontRoomsSoundDirector plays them; one RELAY line each. A sweep perceived
//   (the guarantee's Perceived on a visit that came as a sweep) files RULES' seventh line (FrontRoomsCodex).
public sealed partial class FrontRooms3DGame
{
    FrontRoomsRelayDirector director;
    // When (elapsed) and on which floor the director last armed; -1 / 0 before.
    float relayArmedAt = -1f;
    int relayArmedFloor;
    // V5: seconds since the last sprint frame (the fast test), and where the last heard step was (none yet: the next is heard).
    float relaySinceSprint = NoSprintYet;
    Vector3 relayHeardStepAt;
    bool relayHeardStep;

    /// <summary>
    /// TR19 / TR1 (C07; RELAY 6's CALLED): why the panel ticks. Noise: a call of the player's noise went out (placed). Queued: a trip
    /// of the player's that waited in the queued slot went out (its device sounded at the trip). Take: the stair key's take signals the
    /// panel (its plate: SILENT ALARM: REMOVAL SIGNALS PANEL), at once, though floor 1's call stays held (A40).
    /// </summary>
    public enum RelayTickKind : byte { Noise, Queued, Take }

    /// <summary>TR19 / TR1: the panel ticked: why, and the call's point (the take's at a take). FrontRoomsSoundDirector plays the dry tick from the ceiling of the player's room, caption [ALARM PANEL CLICKS].</summary>
    public static event System.Action<RelayTickKind, Vector3> RelayCallTick;
    /// <summary>TR19 / TR1 (RELAY 9.4's RESTORE): it truly left after a felt warning. FrontRoomsSoundDirector brings the room hum back, caption [HUM RETURNS].</summary>
    public static event System.Action RelayHumReturns;
    // The game whose director RelayWarningHeld reads (a retry reloads the scene: a game that is gone reads false).
    static FrontRooms3DGame relayHumGame;
    /// <summary>TR19 / TR1: a warning was felt in the encounter now running (the armed director's WarningFelt): the room hum holds strained until RESTORE.</summary>
    public static bool RelayWarningHeld => relayHumGame != null && relayHumGame.director != null && relayHumGame.director.Armed && relayHumGame.director.Policy.WarningFelt;

    /// <summary>
    /// D3 (教程设计's plan §3d; Red 12-19 19:1x in its chat: 「全部按推荐」): the W1 stage the warning lamps take this frame, for
    /// 游戏视觉's zone look. The Relay's own once it is Released; before that the floor-1 set piece's staged warden (SetPieceWarnStage:
    /// stage 1 from Walk to ToPhone with the player in the reception); 0 with no game. Read-only, no allocation.
    /// </summary>
    public static int WarnStageNow =>
        relayHumGame != null && relayHumGame.relay != null ? (relayHumGame.relay.Released ? relayHumGame.relay.WarnStage : relayHumGame.SetPieceWarnStage) : 0;

    /// <summary>
    /// D3: where the warning lamps take the threat to be this frame: the Relay once it is Released; while the floor-1 set piece plays,
    /// its staged warden's feet (SetPieceWarnFrom); else the Relay's position. The origin with no game. A reader wanting a heading or
    /// a moving flag takes them from successive values.
    /// </summary>
    public static Vector3 WarnPositionNow =>
        relayHumGame != null && relayHumGame.relay != null
            ? (relayHumGame.relay.Released ? relayHumGame.relay.Position : relayHumGame.SetPieceWarnFrom(relayHumGame.relay.Position))
            : Vector3.zero;

    /// <summary>
    /// The floor-1 set piece is playing (Walk..Leave, its staged warden in view) and the Relay is not Released yet. For 游戏视觉's
    /// black and white round the Relay (asked 12-19; FrontRoomsWarnLook): the look runs then too, and gives no station cell an arrow
    /// direction (A112). False with no game. Read-only, no allocation.
    /// </summary>
    public static bool WarnStagedNow =>
        relayHumGame != null && relayHumGame.relay != null && !relayHumGame.relay.Released && relayHumGame.SetPiecePlaying;

    /// <summary>
    /// TR19 / TR1: whether a placed call ticks the panel: the player's noise (Attention), or a device call that waited in the queued
    /// slot (its device sounded at the trip), unless the device is a ringing desk phone (a call to it, never the player's). A sweep,
    /// floor 1's onboarding send (Gate), a tools Summon, a re-dispatch and a device's call that goes out at once (the device's own
    /// sound is the cue) never do.
    /// </summary>
    public static bool CallTicks(FrontRoomsRelayCallCause cause, bool queued, string deviceId) =>
        cause == FrontRoomsRelayCallCause.Attention
        || (cause == FrontRoomsRelayCallCause.Device && queued
            && (deviceId == null || !deviceId.StartsWith(FrontRoomsCaughtCause.PhoneDeviceTag + ":", System.StringComparison.Ordinal)));

    /// <summary>V5 (RELAY 10's fast test): a door verb is fast while sprinting or within this many seconds of the last sprint frame.</summary>
    public const float FastAfterSprintSeconds = .5f;
    /// <summary>V5 (RELAY 10, stamina row): a step is heard (noise, Attention) only this far (flat) from the last heard one.</summary>
    public const float HeardStepMetres = .5f;
    // Seconds since the last sprint frame before any (and the most it counts to).
    const float NoSprintYet = 1e6f;

    /// <summary>Tools: this run's Relay v2 director (null before a map run).</summary>
    public FrontRoomsRelayDirector RelayDirector => director;

    void StartRelayDirector()
    {
        relay.TierV2 = TierRules.V2At(tier);
        director = new FrontRoomsRelayDirector(relay, TierRules.DirectorRules(), tier);
        relayArmedAt = -1f;
        relayArmedFloor = 0;
        // V5 (RELAY 10): the swing lock, and the fast test fed every frame of map play (RelayGaitV5).
        relaySinceSprint = NoSprintYet;
        relayHeardStep = false;
        map.SwingLock = true;
        map.PlayerFast = false;
        director.PhaseChanged += p => Event("director", p.ToString());
        director.Called += (cause, explicitCall, at) => Event("called", cause + (explicitCall ? " (explicit)" : "") + " " + Flat(at));
        director.Dispatched += OnRelayDispatched;
        director.CallDropped += c =>
        {
            Event("call dropped", c.Cause.ToString());
            Log("RELAY - call dropped after PENDING (" + c.Cause + " to " + Flat(c.Estimate) + "): " + relay.LastArriveReport);
        };
        director.FadeBegan += r => Event("fade", r.ToString());
        director.Away += r =>
        {
            Event("relay away", r.ToString());
            Log("RELAY - away (" + r + ") - RELAX " + director.Policy.RelaxRemaining.ToString("0", CultureInfo.InvariantCulture) + " s, " + director.Calls + " calls, "
                + director.Drops + " dropped this run - " + RelayDoorTally() + " - " + relay.ChaseNumbers);
        };
        // V3b: on-map device calls (a walk or the handoff), and a queued trip's call going out (the CALLED tick).
        director.Redispatched += (c, handoff) =>
        {
            Event("redispatch", (handoff ? "handoff " : "walk ") + Flat(c.Estimate));
            Log("RELAY - " + (handoff ? "handoff (straight to Arrive)" : "re-dispatch on foot") + " for a device at " + Flat(c.Estimate) + " - " + director.Policy.Redispatches
                + " of the encounter's budget spent - " + (handoff ? relay.LastArriveReport : "the Relay " + relay.State + ", " + relay.DoorLicences));
        };
        director.QueuedCallOut += p => Event("called", "queued device " + Flat(p));
        // TR19 / TR1: RESTORE brings the room hum back; the stair key's take ticks the panel (placed calls tick in OnRelayDispatched).
        relayHumGame = this;
        director.Restore += OnRelayRestore;
        map.StationKeyTaken -= OnRelayTakeTick;
        map.StationKeyTaken += OnRelayTakeTick;
        relay.GaveUp += p => Event("gave up", Flat(p).ToString());
        // V3b's doors: OPEN (latch, 1.0 s to Ajar), the 0.4 s push through an Ajar door, a WALL (no licence, no way round).
        relay.RelayDoorOpened += p => Event("relay door", "OPEN " + Flat(p));
        relay.RelayDoorPushed += p => Event("relay door", "push " + Flat(p));
        relay.DoorWalled += p =>
        {
            Event("relay door", "WALL " + Flat(p));
            Log("RELAY - WALL at the door " + Flat(p) + " (" + relay.State + "): no licence and no way round within " + FrontRoomsMapHunter.WallReplanRatio.ToString("0.0", CultureInfo.InvariantCulture)
                + "x - it listens " + FrontRoomsMapHunter.WallListenSeconds.ToString("0", CultureInfo.InvariantCulture) + " s - " + RelayDoorTally());
        };
        // V4b: every lock-on, chase start and gate hold is logged (RELAY 8, section 14's G3 and G5, Red's C37).
        relay.TargetAcquired += OnRelayTargetAcquired;
        relay.ChaseStarted += metres =>
        {
            Event("chase", metres.ToString("0.0", CultureInfo.InvariantCulture) + " m");
            Log("RELAY - chase started at " + metres.ToString("0.0", CultureInfo.InvariantCulture) + " m, chase " + relay.ChaseStartMetres.Count + " this run, speed "
                + relay.ChaseSpeed.ToString("0.0", CultureInfo.InvariantCulture) + " m/s, catch " + relayTuning.catchDistance.ToString("0.0", CultureInfo.InvariantCulture) + " m");
        };
        relay.GateHoldLogged += line =>
        {
            Event("gate hold", line);
            Log("RELAY - G3 gate hold " + relay.GateHolds + " this run: " + line);
        };
        relay.AlmostSeen += p => Event("almost", Flat(p).ToString());
        map.DoorUnlocked += OnRelayDoorUnlocked;
        // A97 item 8 (50_lamp_territory.md 4.1, 4.2): the learning window (its open and close logged), and the show stop's one
        // line a try (the show itself runs only with the territory lamps on).
        director.LearningWindowEnabled = LearningWindowNow();
        director.LearningWindowChanged += OnLearningWindowChanged;
        // The guarantee (关卡设计 12-17; Red 12-17 00:0x in the coordinator's chat, 「就这么改」): no 3-4 minutes without the Relay
        // perceived. The director notes stage 2, sight, "almost", a lock-on and a chase; the game adds the W1 brownout in the
        // player's room and a territory shed in view, both only while it is out (TR19: the set piece's are not an encounter's).
        // One RELAY line at the first perception of an encounter, one at each step.
        director.GuaranteeEnabled = RelayGuaranteeNow();
        if (director.GuaranteeEnabled)
        {
            if (warnLamps != null) warnLamps.WarnBurst += OnRelayBurstPerceived;
            if (relayShedPerceived != null) FrontRoomsTerritoryLamps.CircuitShed -= relayShedPerceived;
            relayShedPerceived = info =>
            {
                // A handler of a game that is gone (a retry reloads the scene) takes itself off the static event.
                if (this == null) { FrontRoomsTerritoryLamps.CircuitShed -= relayShedPerceived; return; }
                // Only while it is out (as the brownout): a shed seen with no visit on the map (the floor-1 set piece behind its glass)
                // would mark the next encounter perceived before it begins.
                if (info.inView && director != null && relay != null && relay.OnMap) director.NotePerceived("shed in view");
            };
            FrontRoomsTerritoryLamps.CircuitShed += relayShedPerceived;
            director.Perceived += how =>
            {
                Event("perceived", how);
                Log("RELAY - perceived: " + how + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s (" + relay.State + ", stage " + relay.WarnStage + ") - the guarantee resets at this encounter's end");
                // TR19: a sweep perceived (the visit on the map came on its rounds, not to a call) files RULES' seventh line,
                // IT MAKES ITS ROUNDS (交互设计's FrontRoomsRule.MakesItsRounds); a call, floor 1's onboarding send (Gate) or the set piece never does.
                if (director.CaughtCause.VisitCause == FrontRoomsRelayCallCause.Sweep && FrontRoomsCodex.Learn(FrontRoomsRule.MakesItsRounds))
                    Log("RELAY - codex: " + FrontRoomsRule.MakesItsRounds + " learned at a perceived sweep (" + how + ")");
            };
            director.GuaranteeStepped += (step, perceived, skipRelax) =>
            {
                var inv = CultureInfo.InvariantCulture;
                var band = FrontRoomsMapHunter.SweepBandMinW(Mathf.Clamp(step + (director.LearningWindow.IsOpen ? 1 : 0), 0, 2)).ToString("0", inv) + "-"
                    + FrontRoomsMapHunter.SweepBandMaxW(Mathf.Clamp(step + (director.LearningWindow.IsOpen ? 1 : 0), 0, 2)).ToString("0", inv) + " m";
                Event("guarantee", "step " + step + (perceived ? " (perceived)" : " (not perceived)"));
                Log("RELAY - guarantee: " + (perceived ? "perceived (" + (director.Policy.PerceivedHow ?? "this encounter") + "): back to today's band, RELAX as ever"
                        : "nothing perceived " + (skipRelax ? "this encounter: no RELAX (BUILD-UP now, the dry spell " + director.Policy.DrySpellLimit.ToString("0", inv) + " s)" : "(a sweep dropped by PENDING)")
                        + ", " + director.Policy.UnperceivedStreak + " in a row")
                    + " - the next sweep's waypoint 1 at W " + band + " (step " + step + ") - floor " + floor + ", " + elapsed.ToString("0.0", inv) + " s");
            };
        }
        relay.ShowStopLogged += line =>
        {
            Event("show", line);
            Log("RELAY - " + line);
        };
    }

    // The guarantee's handler on FrontRoomsTerritoryLamps' static CircuitShed (set while the guarantee is on).
    System.Action<FrontRoomsTerritoryLamps.CircuitInfo> relayShedPerceived;

    // The guarantee's switch (12-17): on in every build; -relayGuaranteeOff in the Editor and a desktop player turns it off (A/B).
    static bool RelayGuaranteeNow()
    {
#if UNITY_EDITOR || UNITY_STANDALONE
        if (System.Array.IndexOf(System.Environment.GetCommandLineArgs(), "-relayGuaranteeOff") >= 0) return false;
#endif
        return true;
    }

    // The guarantee: a W1 burst that plays on lamps (the player's room set: a brownout they see; 0 lamps is audio only).
    void OnRelayBurstPerceived(Vector3 centre, int lamps)
    {
        if (lamps > 0 && director != null && relay != null && relay.OnMap) director.NotePerceived("brownout");
    }

    // A97 item 8's switch (50_lamp_territory.md 4.2): the level profile's learningWindow (on by default), or -learningWindowOff /
    // -learningWindowOn in the Editor and in a desktop player (off wins). iPhone and iPad read the profile.
    bool LearningWindowNow()
    {
        var on = map.Profile == null || map.Profile.learningWindow;
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = System.Environment.GetCommandLineArgs();
        if (System.Array.IndexOf(args, "-learningWindowOff") >= 0) on = false;
        else if (System.Array.IndexOf(args, "-learningWindowOn") >= 0) on = true;
#endif
        return on;
    }

    // A97 item 8: the learning window opened (the run's first placement: the first send in a station run; the director has set
    // LastCall and LastPlacement to it) or closed (its CloseEpisodes-th warning episode, or CloseSeconds): one RELAY line.
    void OnLearningWindowChanged(FrontRoomsLearningWindow w)
    {
        var inv = CultureInfo.InvariantCulture;
        Event("learning window", w.IsOpen ? "open" : "closed (" + w.ClosedBy + ")");
        if (w.IsOpen)
            Log("RELAY - the learning window opens at the run's first placement (" + (director.LastPlacement == FrontRoomsRelayPlacement.FirstSend ? "the first send"
                : director.LastCall != null && director.LastCall.Cause == FrontRoomsRelayCallCause.Sweep ? "a sweep" : director.LastPlacement + " dispatch")
                + (director.LastCall != null ? ", " + director.LastCall.Cause : "") + "; floor " + floor + ", " + elapsed.ToString("0.0", inv) + " s): the dry spell "
                + director.Policy.DrySpellLimit.ToString("0", inv) + " s at tier " + tier + ", the sweep's waypoint 1 at W " + FrontRoomsLearningWindow.SweepNearMinW.ToString("0", inv) + "-"
                + FrontRoomsLearningWindow.SweepNearMaxW.ToString("0", inv) + " m, no lock-on beyond " + FrontRoomsMapHunter.CloseLockOnMetres.ToString("0", inv) + " m - until warning episode "
                + FrontRoomsLearningWindow.CloseEpisodes + " begins or " + FrontRoomsLearningWindow.CloseSeconds.ToString("0", inv) + " s");
        else
            Log("RELAY - the learning window closes (" + (w.ClosedBy == FrontRoomsLearningWindow.CloseReason.Episodes ? "warning episode " + w.Episodes + " began"
                : FrontRoomsLearningWindow.CloseSeconds.ToString("0", inv) + " s") + ") after " + w.SecondsOpen.ToString("0.0", inv) + " s, " + w.Episodes + " episodes - floor " + floor
                + ", " + elapsed.ToString("0.0", inv) + " s; today's numbers from here");
    }

    void OnRelayTargetAcquired(Vector3 at)
    {
        var hold = relay.LastLockOnHoldSeconds.ToString("0.00", CultureInfo.InvariantCulture);
        Event("lock-on", (relay.LastLockOnReacquired ? "again " : "") + relay.LastLockOnMetres.ToString("0.0", CultureInfo.InvariantCulture) + " m, hold " + hold + " s");
        Log("RELAY - lock-on" + (relay.LastLockOnReacquired ? " (re-acquired)" : "") + (relay.LastLockOnTouch ? " (touch)" : "") + " at " + relay.LastLockOnMetres.ToString("0.0", CultureInfo.InvariantCulture)
            + " m, hold " + hold + " s" + (relay.LastLockOnLongHold ? " (long, " + relay.LongLockHolds + " this run)" : "") + ", stage " + relay.LastLockOnStage + ", runs " + relay.LastLockOnStage1Seconds.ToString("0.00", CultureInfo.InvariantCulture) + " / " + relay.LastLockOnStage2Seconds.ToString("0.00", CultureInfo.InvariantCulture)
            + " s, " + relay.State + ", " + relay.GateHolds + " gate holds this run");
    }

    // The floor's start door has fully shut (floor 1: the title's door, or no stream rooms; below it: the stairwell's north door).
    bool RelayStartDoorShut => floor <= 1 ? streamFade >= 0f || roomStream == null : floorStartShut;

    /// <summary>Each frame of map play, where v1 released and ticked the Relay: arm, the floor-1 gate, the director, then the hunter.</summary>
    void UpdateRelayV2(float dt)
    {
        var feet = playerRoot.position;
        var eye = rig != null ? rig.BaseEye.position : cam.transform.position;
        var forward = rig != null ? rig.BaseEye.rotation * Vector3.forward : cam.transform.forward;
        UpdateRelayTuning();
        relay.TierV2 = TierRules.V2At(tier);
        if (!director.Armed && RelayStartDoorShut && hunterTuning.releaseDelaySeconds < FrontRoomsRelayDirector.NeverArmDelaySeconds) ArmRelay();
        // The first send's grace (Red 2026-10-30: the run's first send wherever it comes): no chase before the first W1 burst
        // after it unless the player is within 6 m.
        UpdateFirstSendGrace();
        if (director.Armed)
        {
            if (director.FirstCallHeld && floor == 1 && stationPlan != null) UpdateStationGateV2(feet);
            if (takeCallWaiting) UpdateFirstSendWait(feet);
        }
        // Ticked armed or not (A97 item 8): disarmed (before the first shut, a floor change) it only runs the learning window's
        // clock, so that clock is game time.
        director.Tick(dt, tier, map.InStairwell(map.CellOf(feet)), feet, eye, forward);
        // Armed by the director, or placed on the map by tools (DebugPlace).
        if (!relay.Armed) return;
        // The Relay sees the player's base eye, never a shot or shake pose (RELAY 8, V2).
        relay.Tick(dt, feet, eye, forward);
        // C32's W fix: the run's first send's first warning sample (at its step-in), one RELAY line.
        FirstSendSample();
        // The hunter's Threat reading frees the player from any shot that allows it, at once (V2).
        if (rig != null && relay.Threat.Any) rig.CancelForRelay();
    }

    void ArmRelay()
    {
        var hold = floor == 1 && stationPlan != null;
        // The onboarding (Red 2026-10-30): a station run's first dispatch is gentle wherever it comes (the director keeps
        // the run-level FirstSendDone, so a later floor's Arm makes no FirstSend once it is done).
        director.Arm(hold, stationRun);
        relayArmedAt = elapsed;
        relayArmedFloor = floor;
        Event("relay", hold ? "armed, first call held" : "armed");
        Log("RELAY - armed at the start door's shut - floor " + floor + ", tier " + tier + ", " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s - RELAX "
            + director.Policy.RelaxRemaining.ToString("0", CultureInfo.InvariantCulture) + " s" + (hold ? " - first call held for the onboarding's gate (" + FrontRoomsMapHunter.StationExploreCells
            + " cells explored or " + FallbackSecondsNow.ToString("0", CultureInfo.InvariantCulture) + " s)" : "") + (director.FirstSendNext ? " - the run's first dispatch is gentle (FirstSend)" : ""));
    }

    /// <summary>
    /// A26 M7 under the director (V3a; the onboarding, Red 2026-10-30): floor 1's first call waits for the onboarding's gate
    /// (StationGateNow: 150 cells of the floor explored, or 180 s since the start door shut; never the key, never a zone
    /// count). Once due (it latches) the hold lifts: a device tripped meanwhile (glass, the station take), queued, goes out;
    /// with none a Gate call to the station's take point or spot. Placed through FirstSend (OnRelayDispatched). Taking the
    /// key while held only queues its device call.
    /// </summary>
    void UpdateStationGateV2(Vector3 feet)
    {
        if (stationSendDue) return;
        var cell = map.CellOf(feet);
        var why = StationGateNow(cell);
        if (why == FrontRoomsMapHunter.StationGate.Waiting) return;
        // A97 item 4: the first send also waits for FirstSendMayStep; the gate's reason is read again each frame meanwhile.
        if (director.FirstSendNext && !FirstSendMayStep(cell)) return;
        LatchStationGate(why, feet, cell);
        var estimate = map.StationKeyIsTaken ? map.StationTakePoint : map.StationTakeSpot(out var spot) ? spot : feet;
        var released = director.ReleaseFirstCall(estimate);
        Log("RELAY - floor 1's gate (onboarding) - " + StationGateName(why) + " at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s, " + stationSendExplored
            + " cells explored, the player " + stationSendPath + " path cells out, key " + (map.StationKeyIsTaken ? "taken" : "not taken") + " - first call "
            + (released ? director.Phase.ToString() : "NOT released"));
    }

    // A97 item 4 (Red 2026-12-09 "全部按推荐"; 50_lamp_territory.md §3.4, 系统设计's reading): the run's first send steps in only once
    // the player stands FirstSendCellsOut walking cells out of the station room (A26's N = 2), or FirstSendTakeWaitSeconds after
    // the station take, whichever comes first, so the first warning is never inside the dim station and never within about 8 s of
    // the player's own take. Floor 1's onboarding gate (150 cells / 180 s) is unchanged: only its release waits as well.
    const float FirstSendTakeWaitSeconds = 12f;
    const int FirstSendCellsOut = 2;
    float firstSendTakeClock = -1f;
    bool takeCallWaiting;
    Vector3 takeCallPoint;
    int takeCallFloor;

    // The floor-1 set piece holds the first send while it may still play, plays, and SetPieceHoldAfter after (FrontRooms3DGame.SetPiece.cs).
    // TR25 (Red 2026-12-18 in 关卡设计's chat, 「等玩家出门再派」): on floor 1, whose reception has one door since the same round, the
    // take's FirstSendTakeWaitSeconds never lets the first send step in: it waits until the player stands FirstSendCellsOut cells out.
    // Below floor 1 a station keeps both ways.
    bool FirstSendMayStep(GridCoord cell) => !SetPieceHoldsFirstSend && (
        map.StationPathDistance(cell, FirstSendCellsOut + 1) >= FirstSendCellsOut
        || (!(floor == 1 && receptionOn) && firstSendTakeClock >= 0f && map.StationKeyIsTaken && elapsed - firstSendTakeClock >= FirstSendTakeWaitSeconds));

    // The station take's call held back for the first send's rule: it goes out once the rule is met, or at once if the first send
    // came another way meanwhile (then it is an ordinary device call); a floor change drops it.
    void UpdateFirstSendWait(Vector3 feet)
    {
        if (takeCallFloor != floor)
        {
            takeCallWaiting = false;
            return;
        }
        var first = director.FirstSendNext;
        if (first && !FirstSendMayStep(map.CellOf(feet))) return;
        takeCallWaiting = false;
        Log("RELAY - the station take's call goes out (" + (first ? "the first send's rule met" : "the first send came another way") + ", "
            + (elapsed - firstSendTakeClock).ToString("0.0", CultureInfo.InvariantCulture) + " s after the take)");
        director.DeviceTrigger(takeCallPoint, "station");
    }

    void OnRelayDispatched(FrontRoomsRelayCall call, FrontRoomsRelayPlacement placement)
    {
        Event("dispatch", call.Cause + " " + placement);
        // TR19 / TR1: a call the player caused went out: the panel ticks.
        if (CallTicks(call.Cause, call.Queued, call.DeviceId)) RelayTick(call.Queued ? RelayTickKind.Queued : RelayTickKind.Noise, call.Estimate);
        if (placement != FrontRoomsRelayPlacement.FirstSend)
        {
            Log("RELAY - dispatched (" + call.Cause + ", " + placement + ") - " + relay.LastArriveReport);
            return;
        }
        // The run's first send (the onboarding, Red 2026-10-30): its grace counts W1 bursts from here.
        FirstSendPlaced();
        var s = relay.LastFirstSend;
        if (floor == 1 && stationPlan != null)
        {
            stationSentAt = elapsed;
#if UNITY_EDITOR
            autoStationLeg = relay.State;
            autoStationLegPoint = relay.ArriveHuntPoint;
#endif
            Log("RELAY - first send (M7, C32) - gate " + StationGateName(stationSendWhy) + " at " + stationSendAt.ToString("0.0", CultureInfo.InvariantCulture) + " s, placed "
                + (stationSentAt - stationSendAt).ToString("0.00", CultureInfo.InvariantCulture) + " s later (" + call.Cause + ") - rung " + s.rung + " (" + s.rung1 + "/" + s.rung2 + "/" + s.rung3
                + " cells), " + s.cell + ", " + s.cells + " walking cells, " + s.straight.ToString("0.0", CultureInfo.InvariantCulture) + " m straight, " + FirstSendWText(s) + ", " + FirstSendSide(s)
                + (s.unseen ? ", unseen" : ", SEEN") + " - steps in after " + relay.ArriveSecondsLeft.ToString("0.00", CultureInfo.InvariantCulture) + " s, then hunts to "
                + (s.hunt ? "the take point" : "the gate's estimate"));
#if UNITY_EDITOR
            // The station's row at the placement (the step-in comes the arrive delay later; the floor may be left before it).
            if (autopilot && autoStationPlanned && !autoStationSent) AutoStationSend(stationPlan.layout);
#endif
            return;
        }
        Log("RELAY - the run's first send on floor " + floor + " (" + FloorLabel(floor) + "; none on floor 1: left before the onboarding's gate) - " + call.Cause + " - rung " + s.rung
            + " (" + s.rung1 + "/" + s.rung2 + "/" + s.rung3 + " cells), " + s.cell + ", " + s.cells + " walking cells, " + s.straight.ToString("0.0", CultureInfo.InvariantCulture)
            + " m straight, " + FirstSendWText(s) + ", " + FirstSendSide(s) + (s.unseen ? ", unseen" : ", SEEN") + " - steps in after " + relay.ArriveSecondsLeft.ToString("0.00", CultureInfo.InvariantCulture)
            + " s, then hunts to the call's estimate; grace " + (relay.ChaseGrace ? "on" : "off") + FirstSendWalkText(s));
#if UNITY_EDITOR
        if (autopilot && autoStationPlanned) AutoFirstSendBelowRow();
#endif
    }

    // TR19 / TR1: the panel ticks (FrontRoomsSoundDirector plays it); one RELAY line.
    void RelayTick(RelayTickKind kind, Vector3 at)
    {
        Event("panel tick", kind + " " + Flat(at));
        Log("RELAY - panel tick: " + (kind == RelayTickKind.Noise ? "a call of the player's noise went out" : kind == RelayTickKind.Queued ? "a queued trip's call went out"
                : "the stair key's take signals the panel" + (director.FirstCallHeld ? " (its call held, A40)" : ""))
            + " - floor " + floor + ", " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s");
        RelayCallTick?.Invoke(kind, at);
    }

    // TR19 / TR1: the stair key's take (StationKeyTaken, every floor) ticks the panel at once while the director is armed.
    void OnRelayTakeTick(Vector3 at)
    {
        if (director != null && director.Armed) RelayTick(RelayTickKind.Take, at);
    }

    // TR19 / TR1 (RELAY 9.4's RESTORE): it truly left after a felt warning: the room hum returns.
    void OnRelayRestore()
    {
        Event("restore", "hum returns");
        Log("RELAY - restore: it left after a felt warning, the room hum returns - floor " + floor + ", " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s");
        RelayHumReturns?.Invoke();
    }

    // V3b: the run's door outcomes and on-map device calls so far, for the logs.
    string RelayDoorTally() => "doors " + relay.DoorsOpened + " OPENed, " + relay.DoorsPushed + " pushed, " + relay.DoorsBroken + " broken, " + relay.DoorsWalled + " WALLed; "
        + director.Redispatches + " re-dispatches (" + director.Handoffs + " handoffs), " + director.Sweeps + " sweeps, " + director.DevicesHeardOnly + " trips in a chase or a break (heard and queued), "
        + director.DevicesQueuedOnMap + " queued on the map; heard re-targets " + relay.HeardRetargets + " this encounter, " + relay.HeardRetargetsTotal + " this run";

    // ---------- V4a: what each noise carries (RELAY 7, 10) ----------

    // V5: the door noise is its verb's (Ease, Barge, Slam, Unlock, Rattle); V4a's one door loudness (doorNoiseRadius) is gone.
    // Append only. PhoneDock, PhoneHum, PhoneBeep: the player phone (A70, FrontRooms3DGame.Phone.cs), at its own metres.
    enum RelayNoiseKind : byte { Glass, Sprint, Device, Pry, Ease, Barge, Slam, Unlock, Rattle, PhoneDock, PhoneHum, PhoneBeep }

    float RelayLoudness(RelayNoiseKind kind)
    {
        switch (kind)
        {
            case RelayNoiseKind.Glass: return hunterTuning.glassLoudness;
            case RelayNoiseKind.Sprint: return hunterTuning.sprintLoudness;
            case RelayNoiseKind.Pry: return hunterTuning.pryLoudness;
            case RelayNoiseKind.Ease: return hunterTuning.easeLoudness;
            case RelayNoiseKind.Barge: return hunterTuning.bargeLoudness;
            case RelayNoiseKind.Slam: return hunterTuning.slamLoudness;
            case RelayNoiseKind.Unlock: return hunterTuning.unlockLoudness;
            case RelayNoiseKind.Rattle: return hunterTuning.rattleLoudness;
            case RelayNoiseKind.PhoneDock: return FrontRoomsPhoneLink.DockClickMetres;
            case RelayNoiseKind.PhoneHum: return FrontRoomsPhoneLink.HumMetres;
            case RelayNoiseKind.PhoneBeep: return FrontRoomsPhoneLink.LowBeepMetres;
            default: return hunterTuning.deviceLoudness;
        }
    }

    static bool IsDoorNoise(RelayNoiseKind kind) => kind >= RelayNoiseKind.Ease && kind <= RelayNoiseKind.Rattle;

    // A noise the Relay may hear, at the v2 loudness (the hunter multiplies by the tier's hearing). The walk is not here: it
    // reaches relay.Noise from Mobile.cs's WalkStepNoise at the same 9 m, the Walk gait only, and never reaches the director.
    void RelayNoise(RelayNoiseKind kind, Vector3 at)
    {
#if UNITY_EDITOR
        AutopilotNoise(IsDoorNoise(kind) ? AutoCauseDoor : kind == RelayNoiseKind.Glass ? AutoCauseGlass : kind == RelayNoiseKind.Sprint ? AutoCauseSprint : AutoCauseOther, at, RelayLoudness(kind));
#else
        relay?.Noise(at, RelayLoudness(kind));
#endif
    }

    // RELAY 6: a disturbance, at a point, by the player unless said (V5: Disturb carries its source; only Player counts);
    // nothing inside a sanctuary.
    void RelayDisturb(FrontRoomsRelayDisturbanceKind kind, Vector3 at, FrontRoomsRelayDisturbanceSource source = FrontRoomsRelayDisturbanceSource.Player)
    {
        if (director == null || map == null) return;
        director.Disturb(kind, at, source, map.InStairwell(map.CellOf(playerRoot != null ? playerRoot.position : at)));
    }

    // ---------- V5: the door verbs and the steps (RELAY 10) ----------

    /// <summary>
    /// A door's leaf started to move (DoorMoved; the map's LastSwingKind is its verb): heard at the verb's loudness, and the
    /// player's verbs add their Attention. EASE 6 m +1; BARGE 18 m +8; SLAM 27 m +12; the open after a key turn 6 m (its +1
    /// came at the turn, OnRelayDoorUnlocked); the map's own move (World: the EXIT's seal) is heard as an ease and its
    /// Disturb, source World, never counts; the Relay's own moves raise no DoorMoved.
    /// </summary>
    void RelayDoorMoved(Vector3 at)
    {
        var verb = map.LastSwingKind;
        Event("door verb", verb + " " + Flat(at));
        switch (verb)
        {
            case FrontRoomsMapWorld.DoorSwingKind.Barge:
                RelayNoise(RelayNoiseKind.Barge, at);
                RelayDisturb(FrontRoomsRelayDisturbanceKind.Barge, at);
                break;
            case FrontRoomsMapWorld.DoorSwingKind.Slam:
                RelayNoise(RelayNoiseKind.Slam, at);
                RelayDisturb(FrontRoomsRelayDisturbanceKind.Slam, at);
                break;
            case FrontRoomsMapWorld.DoorSwingKind.Unlock:
                RelayNoise(RelayNoiseKind.Unlock, at);
                break;
            case FrontRoomsMapWorld.DoorSwingKind.World:
                RelayNoise(RelayNoiseKind.Ease, at);
                RelayDisturb(FrontRoomsRelayDisturbanceKind.EaseDoor, at, FrontRoomsRelayDisturbanceSource.World);
                break;
            case FrontRoomsMapWorld.DoorSwingKind.Relay:
                break;
            default:
                RelayNoise(RelayNoiseKind.Ease, at);
                RelayDisturb(FrontRoomsRelayDisturbanceKind.EaseDoor, at);
                break;
        }
    }

    // A locked door tried (DoorRattled, at the lock on the trier's face): 6 m, +1 (RELAY 10, decided 2026-10-08).
    void RelayDoorRattled(Vector3 lockPoint)
    {
        RelayNoise(RelayNoiseKind.Rattle, lockPoint);
        RelayDisturb(FrontRoomsRelayDisturbanceKind.Rattle, lockPoint);
    }

    /// <summary>
    /// Each frame of map play, after the gait and before PlayerSprinting takes this frame's value: a sprint's start restarts
    /// stepTime (so its first step comes 0.3 s in, never at once), and the fast test goes to the map (PlayerFast):
    /// sprinting, or within FastAfterSprintSeconds of the last sprint frame. Input only: the pull step and the title glide
    /// never sprint.
    /// </summary>
    void RelayGaitV5(float dt, bool sprinting)
    {
        if (sprinting)
        {
            if (!PlayerSprinting) stepTime = 0f;
            relaySinceSprint = 0f;
        }
        else relaySinceSprint = Mathf.Min(relaySinceSprint + dt, NoSprintYet);
        if (map != null) map.PlayerFast = relaySinceSprint <= FastAfterSprintSeconds;
    }

    // A step's noise and Attention (RELAY 10: "needs 0.5 m of movement since the last"): only HeardStepMetres (flat) or more
    // from the last heard step, so sprinting into a wall makes none; the Foley step plays either way.
    bool RelayStepHeard(Vector3 feet)
    {
        if (relayHeardStep && (Flat(feet) - Flat(relayHeardStepAt)).sqrMagnitude < HeardStepMetres * HeardStepMetres) return false;
        relayHeardStep = true;
        relayHeardStepAt = feet;
        return true;
    }

    /// <summary>
    /// Tools (V5; DebugPlaceOnMap under the define): the director's DebugPlaceOnMap, facing the player: armed if not yet,
    /// a Relay out goes Away first, then on the map at <paramref name="feet"/> in the step-in's Listen, its encounter begun.
    /// </summary>
    bool RelayDebugPlaceOnMap(Vector3 feet)
    {
        if (director == null || relay == null) return false;
        var toPlayer = playerRoot != null ? playerRoot.position - feet : Vector3.zero;
        var placed = director.DebugPlaceOnMap(feet, toPlayer);
        Log("RELAY - tools: DebugPlaceOnMap at " + Flat(feet) + ": " + (placed ? relay.State + ", " + relay.LastArriveReport : "NOT placed (" + relay.State + ", " + director.Phase + ")"));
        return placed;
    }

    // A key unlock: +1 at the keyhole (the swing it starts is not counted again).
    void OnRelayDoorUnlocked(FrontRoomsMapWorld.Door door, GridCoord zone, Vector3 keyhole) =>
        RelayDisturb(FrontRoomsRelayDisturbanceKind.Unlock, keyhole);

#if UNITY_EDITOR
    // ---------- The autopilot under the define ----------

    /// <summary>V3a: the debug Summon comes this long after Armed, once a floor, while the Relay is Away and no first call is held.</summary>
    const float AutoSummonSeconds = 20f;
    /// <summary>The EXIT scenario's limit from a floor's shut to the Relay on the map: the Summon, PENDING's 10 s, the arrive delay and a margin.</summary>
    const float AutoOnMapLimitSeconds = AutoSummonSeconds + 10f + 3f + 7f;
    // When (play seconds) the Relay was first on the map this run (-1: never), the floor of the last Summon, and the EXIT row's floor.
    float autoV2OnMapAt = -1f;
    int autoV2SummonFloor, autoV2ExitArmFloor, autoV2ExitCallsAtShut;

    /// <summary>Each autopilot frame (from AutopilotTick): the Summon, and the latch PASS reads.</summary>
    void AutoRelayV2Tick()
    {
        if (relay == null || director == null) return;
        if (relay.OnMap && autoV2OnMapAt < 0f)
        {
            autoV2OnMapAt = autoPlayClock;
            Log("AUTOPILOT RELAY v2 - on the map at " + AutoF(autoPlayClock, "0.0") + " s (" + relay.State + ", " + director.Calls + " calls: " + (director.LastCall != null ? director.LastCall.Cause + ", " + director.LastPlacement : "none") + ")");
        }
        // The Relay baselines drive the director themselves (level-design research's v2 fields). A Relay held for the door scenario is
        // placed all the same and steps in once let go (Dispatch is not held; its Arrive tick is).
        if (autoBaseline || !director.Armed || director.FirstCallHeld || relayArmedFloor != floor || autoV2SummonFloor == floor) return;
        if (elapsed - relayArmedAt < AutoSummonSeconds || relay.State != HunterState.Away || director.Phase == FrontRoomsRelayDirectorPhase.Pending) return;
        autoV2SummonFloor = floor;
        var summoned = director.Summon(playerRoot.position);
        Log("AUTOPILOT RELAY v2 - debug Summon " + AutoF(elapsed - relayArmedAt, "0.0") + " s after Armed on floor " + floor + ": " + (summoned ? "pending" : "refused (" + director.Phase + ")"));
    }

    /// <summary>
    /// The EXIT scenario's last step on a floor below the first (V3a): the director armed at the start door's shut, and the
    /// Relay on the map within the first dispatch (the debug Summon's) and AutoOnMapLimitSeconds; then the floor's row.
    /// </summary>
    void AutoExitReleaseV2()
    {
        if (relay == null || director == null) { AutoExitFail("floor " + floor + ": no Relay or director"); return; }
        if (autoV2ExitArmFloor != floor)
        {
            autoV2ExitArmFloor = floor;
            autoV2ExitCallsAtShut = director.Calls;
            var armedAtShut = director.Armed && relayArmedFloor == floor && relayArmedAt >= 0f && elapsed - relayArmedAt < 1f;
            AutoExitCheck(armedAtShut, "floor " + floor + ": the director armed at the start door's shut (" + (relayArmedFloor == floor ? AutoF(elapsed - relayArmedAt) + " s before this check" : "NOT on this floor")
                + "), " + director.Phase + " " + AutoF(director.Policy.RelaxRemaining, "0") + " s; the Relay " + relay.State);
            if (!armedAtShut) return;
        }
        if (!relay.OnMap)
        {
            if (autoExitClock > AutoOnMapLimitSeconds)
                AutoExitFail("floor " + floor + ": the Relay was not on the map within " + AutoF(AutoOnMapLimitSeconds, "0") + " s of the start door's shut (director " + director.Phase + ", "
                    + (director.Calls - autoV2ExitCallsAtShut) + " calls, Relay " + relay.State + "; " + relay.LastArriveReport + ")");
            return;
        }
        var after = autoPlayClock - autoExitShutAt;
        var calls = director.Calls - autoV2ExitCallsAtShut;
        AutoExitCheck(calls == 1, "floor " + floor + ": armed at the shut; on the map " + AutoF(after) + " s after it, within the first dispatch (" + calls + " call"
            + (calls == 1 ? "" : "s") + ": " + (director.LastCall != null ? director.LastCall.Cause + ", " + director.LastPlacement : "none") + "; " + relay.LastArriveReport + ")");
        if (autoStationPlanned && floor >= 2) AutoStationBelowCheck();
        autoExitRows.Add("floor " + autoExitFloorFrom + " -> " + floor + " (" + FloorLabel(floor) + ", seed " + floorSeed + "): EXIT X " + autoExitX + ", " + autoExitDistance
            + " walking cells; route to N " + AutoF(autoExitRouteSeconds, "0.0") + " s; sealed at " + AutoF(autoExitSealDepthSeen) + " m into X; change " + AutoF(autoExitSwapMs, "0.0")
            + " ms (its frame " + AutoF(autoExitSwapFrameMs, "0.0") + " ms); north door held " + AutoF(floorHeldFor) + " s" + (floorOpenedLate ? " (limit)" : "") + "; shut "
            + AutoF(autoExitShutSeconds) + " s after opening; armed at the shut, on the map " + AutoF(after) + " s after it; tier " + tier + ", " + tierCells.Count + " cells, " + zonesVisited.Count + " zones");
        AutopilotLookFrom(startDoorPoint + AutoExitNorthOf(startDoorPoint) * 2.7f + Vector3.up * EyeHeight, startDoorPoint + Vector3.up * 1.3f,
            "exit_floor" + floor + "_start_door_from_floor");
        autoExitCycles++;
        if (autoExitCycles >= AutoExitFloors) { autoExitDone = true; return; }
        AutoExitNext(ExitRoute);
    }
#endif
}
#endif

#if !FRONTROOMS_RELAY_V2
// Builds without Relay v2 (Android, visionOS, tvOS, consoles): the floor-1 scene has no staged warden there, so its two readers (FrontRoomsWarnLook, FrontRoomsCodexWatch) find none.
public sealed partial class FrontRooms3DGame
{
    /// <summary>Relay v2's: the staged warden of the floor-1 set piece is in view. Never here.</summary>
    public static bool WarnStagedNow => false;
    /// <summary>Relay v2's: where the warning takes the threat to be while it is staged. Nowhere here.</summary>
    public static UnityEngine.Vector3 WarnPositionNow => UnityEngine.Vector3.zero;
}
#endif
