using System;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The reception gate, the game's side (Red 2026-11-22; research/tutorial/10_proposal.md section 3a, 20_requests.md "Reception gate"
/// RG1-RG3, RG8, RG9; MAP_GENERATION.md "Reception gate"; the map's side is FrontRoomsMapWorld.Reception.cs).
/// - The switch (ReceptionRunBegin, right after the station is held, before Begin): the profile's receptionDoors (-receptionDoorsOff
///   on desktop and in the Editor) makes floor 1's E1 and E2 map doors on one lock with the door key on the SECURITY counter; its
///   receptionReadGate (-readGateOff, the tools' switch: the key takes at once and nothing is counted, so seeded replays stay the
///   same) makes the key wait for the read. D3 (Red 2026-11-22, once per launch): the read is asked of the first run after the game
///   starts; a later run in the same launch keeps the key free (a static flag, never PlayerPrefs; -readGateEveryRun for tools).
/// - The read (UpdateReception, every frame of map play): D1 (Red 2026-11-22, "the close-up, 5 s in all"): the station placard's
///   close-up open 5 s in all, in unscaled time (the close-up pauses the game), any view (the plan, the full view, T's text),
///   visits added up, read from FrontRoomsInspect's public Active / Closing / Current / Dt (nothing in Scripts/Rendering/Inspect is
///   touched). Never a deadlock: where that close-up cannot open (no placard close-up in the station, the game refusing it, the
///   harness, under which EXAMINE never opens) the look counts instead: facing the placard within 2.4 m for 2 s (game time). The
///   Look mode (the profile, -readGateLook) is that rule alone. No countdown on screen; ReceptionReadProgress01 and
///   ReceptionReadCounting are the read-outs the close-up's cue may grow from (RG4, 游戏视觉).
/// - A40 (RG8): the onboarding's fallback clock (StationFallbackClock, 180 s) counts from the reception's unlock, not the start
///   door's shut; the 150-cell count is unchanged (the station's cells never counted). The Relay's first call stays held until then.
/// - Events CSV (PT1): "read plan" opened / counted, "tried key before read", "took door key", "tried reception locked",
///   "reception unlocked". A locked reception door's rattle is the keyless locked door's (camera, sound, phone) with no Relay noise
///   or Attention: a try costs nothing.
/// - The HUD: until 游戏视觉's two-key panel (RG7) the door key never enters the key panel (it names the stair key): its presented key
///   drops into the pocket (FrontRoomsDoorShot.HandsOffToHud) and the instant pickup plays no glyph. A locked reception door shows
///   the padlock with LOCKED alone (the key HUD has no line for KEY AT SECURITY DESK yet; the words are the map's Describe, shown on
///   touch's USE); with the door key it shows the USE line E . UNLOCK, never STAIR KEY.
/// - The autopilot (Editor): every autopilot on floor 1, the Relay baselines too, does the gate in one walk (AutoReceptionTick from
///   AutopilotStation, AutoReceptionSteer from AutopilotSteer before the EXIT walker, the tools' routes and the bots).
/// </summary>
public sealed partial class FrontRooms3DGame
{
    // D3 (Red 2026-11-22, once per launch): the read was done in a run of this launch (a Play session in the Editor).
    static bool receptionReadThisLaunch;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetReceptionStatics()
    {
        receptionReadThisLaunch = false;
        ReceptionReadProgress01 = 0f;
        ReceptionReadCounting = false;
    }

    /// <summary>D1 (Red 2026-11-22): the placard's close-up open this long in all reads the plan (unscaled seconds).</summary>
    public const float ReceptionCloseUpSeconds = 5f;
    /// <summary>The look: facing the placard this long (game seconds), within ReceptionLookReach, the eye at least ReceptionLookFront in front of it and the view within ReceptionLookConeDeg of its centre.</summary>
    public const float ReceptionLookSeconds = 2f, ReceptionLookReach = Reach, ReceptionLookFront = .3f, ReceptionLookConeDeg = 20f;

    bool receptionOn;
    FrontRoomsLevelProfile.ReceptionReadMode receptionMode;
    float receptionCloseUp, receptionLook, receptionUnlockAt = -1f, receptionPlacardSearchAt;
    bool receptionCloseUpOpen;
    string receptionReadBy = "", receptionFallbackWhy = "";
    FrontRoomsInspectable receptionPlacard;

    /// <summary>The read's progress for the close-up's cue (RG4): 0..1 of the rule in force (1 once read); 0 with no gate.</summary>
    public static float ReceptionReadProgress01 { get; private set; }
    /// <summary>True on a frame the read was counted (the placard's close-up open, or the look's fallback facing it).</summary>
    public static bool ReceptionReadCounting { get; private set; }

    /// <summary>Floor 1's reception doors stand this run (the map's ReceptionDoorsOn on floor 1).</summary>
    public bool ReceptionOn => receptionOn;
    /// <summary>What counts as the read this run (D1).</summary>
    public FrontRoomsLevelProfile.ReceptionReadMode ReceptionReadModeNow => receptionMode;
    /// <summary>The close-up's seconds and the look's seconds counted so far this run.</summary>
    public float ReceptionCloseUpCounted => receptionCloseUp;
    public float ReceptionLookCounted => receptionLook;
    /// <summary>When the reception was unlocked (elapsed, s after Space), or -1: the onboarding's clock starts there (RG8).</summary>
    public float ReceptionUnlockAt => receptionUnlockAt;

    // RG8: the onboarding's clock starts at the reception's unlock on floor 1 with the reception doors, else at the start door's shut.
    float StationClockStart => receptionOn && floor == 1 ? receptionUnlockAt : startDoorShutAt;

    /// <summary>
    /// RG8 (A40's anchor, the reception gate): seconds on floor 1's onboarding clock (the first send's 180 s fallback) at
    /// <paramref name="elapsed"/>: since the reception's unlock with the reception doors (0 until it comes, however long ago the
    /// start door shut), else since the start door's shut (0 before it). Pure; StationFallbackClock reads it, MIT tests it.
    /// </summary>
    public static float OnboardingClock(float elapsed, float startDoorShutAt, bool receptionDoors, float receptionUnlockAt)
    {
        var start = receptionDoors ? receptionUnlockAt : startDoorShutAt;
        return start >= 0f ? elapsed - start : 0f;
    }

    // The run's start (StartRunInPlace, right after HoldStation, before Begin): the switch, the map's gate, the HUD's seam, the events.
    void ReceptionRunBegin(FrontRoomsLevelProfile profile)
    {
        receptionOn = false;
        receptionCloseUp = receptionLook = 0f;
        receptionUnlockAt = -1f;
        receptionCloseUpOpen = false;
        receptionReadBy = receptionFallbackWhy = "";
        receptionPlacard = null;
        receptionPlacardSearchAt = 0f;
        ReceptionReadProgress01 = 0f;
        ReceptionReadCounting = false;
        FrontRoomsDoorShot.HandsOffToHud = null;
        if (map == null || stationPlan == null) return;
        var doors = profile != null && profile.receptionDoors;
        var gate = profile != null && profile.receptionReadGate;
        receptionMode = profile != null ? profile.receptionRead : FrontRoomsLevelProfile.ReceptionReadMode.CloseUp;
        var repeat = profile != null ? profile.receptionReadRepeat : FrontRoomsLevelProfile.ReceptionReadRepeat.OncePerLaunch;
        var why = "";
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = Environment.GetCommandLineArgs();
        if (Array.IndexOf(args, "-receptionDoorsOff") >= 0) { doors = false; why += " (-receptionDoorsOff)"; }
        if (Array.IndexOf(args, "-readGateOff") >= 0) { gate = false; why += " (-readGateOff)"; }
        if (Array.IndexOf(args, "-readGateLook") >= 0) receptionMode = FrontRoomsLevelProfile.ReceptionReadMode.Look;
        if (Array.IndexOf(args, "-readGateEveryRun") >= 0) repeat = FrontRoomsLevelProfile.ReceptionReadRepeat.EveryRun;
#endif
        var readBefore = gate && repeat == FrontRoomsLevelProfile.ReceptionReadRepeat.OncePerLaunch && receptionReadThisLaunch;
        receptionOn = doors && map.SetReception(true, gate && !readBefore);
        if (!receptionOn)
        {
            if (doors) Log("RECEPTION · the map refused the reception doors; E1 and E2 stay arches");
            return;
        }
        // TWO-KEYS (RG7, the game visual line's two-key panel): the door key flies into the key panel like the stair key (home
        // while it is the only key, else slot 2), so HandsOffToHud stays null (the coordinator's OK, journal 16:05).
        map.ReceptionPlanReadSet += OnReceptionPlanRead;
        map.DoorKeyRefused += OnDoorKeyRefused;
        map.ReceptionDoorTried += OnReceptionDoorTried;
        map.ReceptionUnlockedBy += OnReceptionUnlocked;
        var l = stationPlan.layout;
        Log("RECEPTION · E1 " + l.e1In + "-" + l.e1Out + " and E2 " + l.e2In + "-" + l.e2Out + " are doors on one lock; the door key lies on the counter"
            + (map.DoorKeySpot(out var at, out _, out var cell) ? " (" + cell + ", " + map.transform.InverseTransformPoint(at).ToString("F2") + " in the map)" : "")
            + " · read gate " + (map.ReceptionReadGate ? "on, " + (receptionMode == FrontRoomsLevelProfile.ReceptionReadMode.CloseUp
                ? "the placard's close-up " + ReceptionCloseUpSeconds.ToString("0", CultureInfo.InvariantCulture) + " s in all" : "the look " + ReceptionLookSeconds.ToString("0", CultureInfo.InvariantCulture) + " s")
                : readBefore ? "met earlier in this launch (once per launch)" : "off" + why)
            + " · the onboarding's clock starts at the unlock");
    }

    // Every frame of map play (Playing or a close-up): count the read while it is pending.
    void UpdateReception()
    {
        if (!receptionOn || map == null || playerRoot == null || floor != 1 || !map.ReceptionReadPending)
        {
            ReceptionReadCounting = false;
            receptionCloseUpOpen = false;
            return;
        }
        var placard = ReceptionPlacard();
        var open = phase == Phase.Inspect && FrontRoomsInspect.Active && !FrontRoomsInspect.Closing && placard != null && FrontRoomsInspect.Current == placard;
        if (open && !receptionCloseUpOpen) Event("read plan", "opened");
        receptionCloseUpOpen = open;
        var counting = false;
        var closeUp = receptionMode == FrontRoomsLevelProfile.ReceptionReadMode.CloseUp;
        if (closeUp && open)
        {
            receptionCloseUp += FrontRoomsInspect.Dt;
            counting = true;
        }
        // Never a deadlock: the look counts only where the close-up can never open (the Look mode, no placard close-up in the
        // station, or the harness, under which EXAMINE never opens). A close-up the game refuses from where the player stands
        // (framing, a glass shot, a climb, a threat) does not count: a step or a moment later it opens, so Red's D1 (the
        // close-up 5 s in all) stays the only way in normal play (tutorial design, 2026-11-22).
        if (phase == Phase.Playing && FacingPlacard())
        {
            var refused = closeUp ? CloseUpRefusedWhy(placard) : null;
            if (refused != null) receptionFallbackWhy = refused;
            if (!closeUp || refused != null)
            {
                receptionLook += Time.deltaTime;
                counting = true;
            }
        }
        ReceptionReadCounting = counting;
        ReceptionReadProgress01 = Mathf.Clamp01(Mathf.Max(closeUp ? receptionCloseUp / ReceptionCloseUpSeconds : 0f, receptionLook / ReceptionLookSeconds));
        if (closeUp && receptionCloseUp >= ReceptionCloseUpSeconds)
            ReceptionReadDone("the placard's close-up open " + receptionCloseUp.ToString("0.0", CultureInfo.InvariantCulture) + " s in all");
        else if (receptionLook >= ReceptionLookSeconds)
            ReceptionReadDone(closeUp ? "the look, " + ReceptionLookSeconds.ToString("0", CultureInfo.InvariantCulture) + " s (the close-up's fallback: " + receptionFallbackWhy + ")"
                : "the look, " + ReceptionLookSeconds.ToString("0", CultureInfo.InvariantCulture) + " s facing the placard");
    }

    void ReceptionReadDone(string how)
    {
        receptionReadBy = how;
        map.MarkReceptionPlanRead();
    }

    // Why the placard's close-up can never count here (null: it counts once it is open). A refusal from where the player
    // stands is not a reason: it passes.
    string CloseUpRefusedWhy(FrontRoomsInspectable placard)
    {
        if (HarnessRunning) return "the harness: EXAMINE never opens under the autopilot";
        if (placard == null) return "no placard close-up in the station";
        return null;
    }

    // The station placard's close-up target (FrontRoomsPlacardMount's frame under the station set), searched once a second until found.
    FrontRoomsInspectable ReceptionPlacard()
    {
        if (receptionPlacard != null) return receptionPlacard;
        if (map.Station == null || Time.unscaledTime < receptionPlacardSearchAt) return null;
        receptionPlacardSearchAt = Time.unscaledTime + 1f;
        foreach (var t in map.Station.GetComponentsInChildren<FrontRoomsInspectable>(true))
            if (t != null && t.Kit == FrontRoomsPlacard.KitName) return receptionPlacard = t;
        return null;
    }

    // The look: the base eye within ReceptionLookReach of the placard's anchor, in front of it, the view within the cone of its centre.
    bool FacingPlacard()
    {
        if (!map.StationAnchor(ModuleMarkerKind.Placard, out var at, out var turn, out _)) return false;
        var eye = rig != null ? rig.BaseEye : new Pose(cam.transform.position, cam.transform.rotation);
        var to = at - eye.position;
        if (to.magnitude > ReceptionLookReach) return false;
        var front = turn * Vector3.forward;
        front.y = 0f;
        if (front.sqrMagnitude < 1e-6f || Vector3.Dot(eye.position - at, front.normalized) < ReceptionLookFront) return false;
        return Vector3.Angle(eye.rotation * Vector3.forward, to) <= ReceptionLookConeDeg;
    }

    void OnReceptionPlanRead()
    {
        receptionReadThisLaunch = true;
        ReceptionReadProgress01 = 1f;
        Event("read plan", "counted (" + receptionReadBy + ")");
        Log("RECEPTION · the evacuation plan read at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space: " + receptionReadBy + "; the door key takes now");
    }

    void OnDoorKeyRefused(Vector3 at)
    {
        Event("tried key before read", "door key");
        Log("RECEPTION · the door key refused before the read (" + FrontRoomsMapWorld.ReceptionReadPrompt + ") at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s");
    }

    void OnReceptionDoorTried(FrontRoomsMapWorld.Door door, Vector3 lockPoint) =>
        Event("tried reception locked", ReceptionDoorName(door) + (map.DoorKeyHeld ? " (door key in hand)" : ""));

    void OnReceptionUnlocked(FrontRoomsMapWorld.Door door)
    {
        receptionUnlockAt = elapsed;
        Event("reception unlocked", ReceptionDoorName(door) + " by the door key");
        Log("RECEPTION · unlocked at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space (" + ReceptionDoorName(door)
            + "; both doors, the door key left in the lock); the onboarding's clock starts now (" + FrontRoomsMapHunter.StationExploreCells + " cells or "
            + FrontRoomsMapHunter.StationSendSeconds.ToString("0", CultureInfo.InvariantCulture) + " s)");
    }

    // The door key's take (OnKeyTaken): its row in the events CSV.
    void OnDoorKeyTaken() => Event("took door key", map != null && map.ReceptionReadGate ? "after the read" : "no read asked");

    string ReceptionDoorName(FrontRoomsMapWorld.Door door)
    {
        if (door == null || map == null) return "a reception door";
        map.ReceptionDoorCells(0, out var a, out var b);
        return (door.a == a && door.b == b) || (door.a == b && door.b == a) ? "E1" : "E2";
    }

    // The key HUD on a locked reception door (UpdateHud): the padlock with LOCKED alone without the door key, the USE line with it
    // (never NEEDS STAIR KEY or STAIR KEY, which name the other key). False: not a locked reception door.
    bool ReceptionHudAim()
    {
        if (!receptionOn || aimed == null || !map.IsReceptionDoorLeaf(aimed)) return false;
        // TWO-KEYS (RG7, parity): the padlock with the door key's tag and its own line 2 on every input: LOCKED / KEY AT SECURITY
        // DESK without the door key, E . UNLOCK / DOOR KEY with it (FrontRoomsKeyHud.SetAimReceptionDoor)
        if (aimKind != FrontRoomsMapWorld.AimKind.Locked && aimKind != FrontRoomsMapWorld.AimKind.LockedHaveKey) return false;
        keyHud.SetAimReceptionDoor(HudIdentity(FrontRoomsMapWorld.DoorKeyZone), aimKind == FrontRoomsMapWorld.AimKind.LockedHaveKey);
        return true;
    }

    // TWO-KEYS (RG7): the door key on the key HUD (UpdateHud, beside the stair key's SetHeldKey): held, and not being presented
    // (or already handed off to the HUD's flight at KeyPickup.HoldUntil).
    bool ReceptionDoorKeyShown(bool hudOn)
    {
        if (!receptionOn || map == null || !hudOn || inStartRooms || !map.DoorKeyHeld) return false;
        var presenting = doorShot != null && doorShot.Presenting(FrontRoomsMapWorld.DoorKeyZone);
        return !presenting || doorShot.HandedOff(FrontRoomsMapWorld.DoorKeyZone);
    }

#if UNITY_EDITOR
    // ---------- The autopilot's reception (every autopilot on floor 1 with the reception doors; the Relay baselines too) ----------
    // The walk: the door key first (before the read it must refuse: READ THE EVACUATION PLAN, E answered None, DoorKeyRefused once),
    // then the placard, faced from AutoReceptionReadStand until the read counts (under the harness EXAMINE never opens, so the look
    // counts, as the close-up's fallback), the door key again (Look + E: taken), then E1's door (E with the key: the unlock shot, both
    // doors unlocked, the key in the lock, the body door's crack); then the run goes on as before (the stair key's take, the EXIT).
    // With -readGateOff: the key, then the door. A step that fails writes a FAIL row and does what it could not as a tool would
    // (MarkReceptionPlanRead, UnlockReceptionForTools), so no run stalls in the reception.
    enum AutoReception { Idle, KeyWalk, KeyFace, KeyPressed, ReadWalk, ReadFace, DoorWalk, DoorFace, DoorPressed, Done }
    AutoReception autoReception;
    float autoReceptionSince, autoReceptionFacingSince, autoReceptionPressAt, autoReceptionStartedAt = -1f, autoReceptionDoneAt = -1f;
    int autoReceptionPressFrame = -1, autoReceptionRefusals, autoReceptionUnlocks, autoReceptionShotsSeen;
    bool autoReceptionHooked, autoReceptionExpectRefusal, autoReceptionShot;
    Transform autoReceptionKey;
    Vector3 autoReceptionStand;
    string autoReceptionAim = "";
    // The stands: off the counter's visitor face from the key's spot, in front of the placard, inside E1 from its crossing.
    const float AutoReceptionKeyStand = .75f, AutoReceptionReadStand = 1.4f, AutoReceptionDoorStand = 1.1f, AutoReceptionWalkSeconds = 8f;

    /// <summary>The reception's walk runs (or waits to start) on this run: the gate stands and the walk is not done.</summary>
    bool AutoReceptionActive => receptionOn && floor == 1 && map != null && map.ReceptionDoorsOn && autoReception != AutoReception.Done;

    /// <summary>Game seconds the reception's walk has taken (from its start to Done): the run's play limit is that much longer.</summary>
    float AutoReceptionSeconds => autoReceptionStartedAt < 0f ? 0f : (autoReceptionDoneAt >= 0f ? autoReceptionDoneAt : autoPlayClock) - autoReceptionStartedAt;

    void AutoReceptionGo(AutoReception step)
    {
        if (autoReceptionStartedAt < 0f && step != AutoReception.Idle) autoReceptionStartedAt = autoPlayClock;
        if (step == AutoReception.Done && autoReceptionDoneAt < 0f) autoReceptionDoneAt = autoReceptionStartedAt >= 0f ? autoPlayClock : -1f;
        autoReception = step;
        autoReceptionSince = autoPlayClock;
        autoReceptionFacingSince = -1f;
    }

    // Each frame (AutopilotStation, before the stair key's take): start once past the start door, then move the walk on and write its rows.
    void AutoReceptionTick()
    {
        if (!receptionOn || floor != 1 || map == null || !map.ReceptionDoorsOn || autoReception == AutoReception.Done || playerRoot == null) return;
        if (!autoReceptionHooked)
        {
            autoReceptionHooked = true;
            map.DoorKeyRefused += _ => autoReceptionRefusals++;
            map.ReceptionUnlockedBy += _ => autoReceptionUnlocks++;
        }
        var feet = playerRoot.position;
        var here = map.CellOf(feet);
        if (rig != null && rig.InShot) autoReceptionShot = true;
        switch (autoReception)
        {
            case AutoReception.Idle:
                if (inStartRooms || !map.InStation(here) || (here == startDoorCell && Vector3.Dot(feet - startDoorPoint, AutoExitNorthOf(feet)) < 2.2f)) return;
                if (map.ReceptionUnlocked) { AutoReceptionGo(AutoReception.Done); return; }
                AutoReceptionGo(AutoReception.KeyWalk);
                return;
            case AutoReception.KeyWalk:
            case AutoReception.ReadWalk:
            case AutoReception.DoorWalk:
                if (autoPlayClock - autoReceptionSince > AutoReceptionWalkSeconds)
                    AutoReceptionFail("the walk never reached its stand " + autoReceptionStand.ToString("F2") + " in " + AutoF(AutoReceptionWalkSeconds, "0") + " s (step " + autoReception + ")");
                return;
            case AutoReception.KeyFace:
                AutoReceptionKeyFace();
                return;
            case AutoReception.KeyPressed:
                AutoReceptionKeyPressed();
                return;
            case AutoReception.ReadFace:
                if (map.ReceptionPlanRead)
                {
                    AutoStationCheck(true, "reception: the evacuation plan read (" + receptionReadBy + ") " + AutoF(autoPlayClock - autoReceptionSince) + " s after facing it from "
                        + AutoF(AutoReceptionReadStand) + " m; the door key prompt now \"E  ·  TAKE KEY\"; mode " + receptionMode);
                    AutoReceptionGo(AutoReception.KeyWalk);
                }
                else if (autoPlayClock - autoReceptionSince > 8f)
                {
                    AutoStationCheck(false, "reception: facing the placard for 8 s, the read never counted (look " + AutoF(receptionLook) + " s, close-up " + AutoF(receptionCloseUp) + " s)");
                    map.MarkReceptionPlanRead();
                    AutoReceptionGo(AutoReception.KeyWalk);
                }
                return;
            case AutoReception.DoorFace:
                AutoReceptionDoorFace();
                return;
            case AutoReception.DoorPressed:
                AutoReceptionDoorPressed();
                return;
        }
    }

    void AutoReceptionKeyFace()
    {
        if (autoReceptionKey == null && map.DoorKeySpot(out var spot, out _, out _))
        {
            var key = map.NearestKeyForTools(spot, out var zone, out _);
            if (key != null && zone == FrontRoomsMapWorld.DoorKeyZone) autoReceptionKey = key;
        }
        var onKey = autoReceptionKey != null && aimKind == FrontRoomsMapWorld.AimKind.TakeKey && aimed != null && aimed.gameObject == autoReceptionKey.gameObject;
        if (!onKey)
        {
            autoReceptionFacingSince = -1f;
            if (autoPlayClock - autoReceptionSince > 3f)
                AutoReceptionFail("facing the door key for 3 s, the aim never read TakeKey on \"" + FrontRoomsMapWorld.DoorKeyName + "\" (aim " + aimKind + " on " + (aimed != null ? aimed.name : "nothing")
                    + ", the key " + (autoReceptionKey != null ? "at " + autoReceptionKey.position.ToString("F2") : "NOT found at its spot") + ")");
            return;
        }
        if (autoReceptionFacingSince < 0f) autoReceptionFacingSince = autoPlayClock;
        if (autoPlayClock - autoReceptionFacingSince < .25f) return;
        autoReceptionExpectRefusal = map.ReceptionReadPending;
        autoReceptionAim = "\"" + (prompt ?? "") + "\" (Kind " + aimKind + ")";
        autoReceptionRefusals = 0;
        autoKeyEFrame = autoReceptionPressFrame = Time.frameCount;
        autoReceptionPressAt = autoPlayClock;
        AutoReceptionGo(AutoReception.KeyPressed);
    }

    void AutoReceptionKeyPressed()
    {
        if (Time.frameCount <= autoReceptionPressFrame) return;
        var gone = autoReceptionKey == null || !autoReceptionKey.gameObject.activeInHierarchy;
        if (autoReceptionExpectRefusal)
        {
            var ok = autoReceptionRefusals == 1 && !map.DoorKeyTaken && !map.DoorKeyHeld && !gone && map.ReceptionReadPending
                && autoReceptionAim.StartsWith("\"" + FrontRoomsMapWorld.ReceptionReadPrompt + "\"", StringComparison.Ordinal);
            AutoStationCheck(ok, "reception: the door key before the read: the aim read " + autoReceptionAim + "; E refused it (DoorKeyRefused " + autoReceptionRefusals
                + "x, taken " + map.DoorKeyTaken + ", the key still on the counter " + !gone + ")");
            AutoReceptionGo(AutoReception.ReadWalk);
            return;
        }
        var announced = autoKeyAnnounced.Contains(FrontRoomsMapWorld.DoorKeyZone);
        if ((!announced || !gone) && autoPlayClock - autoReceptionPressAt <= FrontRoomsShotTimings.KeyPickup.HoldUntil + .25f) return;
        var takeOk = map.DoorKeyTaken && map.DoorKeyHeld && announced && gone && !map.ReceptionReadPending
            && map.HoldsKeyKind(FrontRoomsKeyKind.Door) && autoReceptionAim.StartsWith("\"E  ·  TAKE KEY\"", StringComparison.Ordinal)
            && (keyHud == null || !keyHud.PanelShown || map.FloorKeyHeld);
        AutoStationCheck(takeOk, "reception: the door key taken by Look + E: the aim read " + autoReceptionAim + "; DoorKeyTaken " + map.DoorKeyTaken + ", DoorKeyHeld " + map.DoorKeyHeld
            + ", KeyTaken (the door key) " + announced + ", the key gone " + gone + ", kind Door held " + map.HoldsKeyKind(FrontRoomsKeyKind.Door) + "; the key panel "
            + (keyHud == null ? "none" : keyHud.PanelShown ? "shown (the stair key held " + map.FloorKeyHeld + ")" : "not shown (it names the stair key only, RG7)"));
        if (!map.DoorKeyHeld && !map.ReceptionUnlocked)
        {
            map.GiveKeyForTools(FrontRoomsMapWorld.DoorKeyZone);
            Log("AUTOPILOT RECEPTION · the door key given as a tool would (its take did not hold)");
        }
        AutoReceptionGo(AutoReception.DoorWalk);
    }

    void AutoReceptionDoorFace()
    {
        var door = map.ReceptionDoor(0);
        if (door == null)
        {
            AutoReceptionFail("E1's reception door is not built");
            return;
        }
        var onLeaf = aimed != null && map.DoorOf(aimed) == door && aimKind == FrontRoomsMapWorld.AimKind.LockedHaveKey;
        if (!onLeaf)
        {
            autoReceptionFacingSince = -1f;
            if (autoPlayClock - autoReceptionSince > 3f)
                AutoReceptionFail("facing E1's door for 3 s, the aim never read LockedHaveKey (aim " + aimKind + " on " + (aimed != null ? aimed.name : "nothing") + ")");
            return;
        }
        if (autoReceptionFacingSince < 0f) autoReceptionFacingSince = autoPlayClock;
        if (autoPlayClock - autoReceptionFacingSince < .25f) return;
        autoReceptionAim = "\"" + (map.Describe(aimed, out _) ?? "") + "\", Kind " + aimKind + ", key " + (aimKeyZone == FrontRoomsMapWorld.DoorKeyZone ? "the door key" : aimKeyZone.ToString()) + " held " + aimKeyHeld;
        autoReceptionUnlocks = 0;
        autoReceptionShot = false;
        autoKeyEFrame = autoReceptionPressFrame = Time.frameCount;
        autoReceptionPressAt = autoPlayClock;
        AutoReceptionGo(AutoReception.DoorPressed);
    }

    void AutoReceptionDoorPressed()
    {
        var door = map.ReceptionDoor(0);
        var other = map.ReceptionDoor(1);
        var after = autoPlayClock - autoReceptionPressAt;
        var cracked = door != null && (map.BodyDoors ? door.angle >= FrontRoomsMapWorld.BodyDoorUnlockDegrees - .1f : door.angle >= FrontRoomsMapWorld.DoorPassableDegrees)
            && (doorShot == null || !doorShot.Live);
        if (!(map.ReceptionUnlocked && cracked) && after <= 5f) return;
        var ok = map.ReceptionUnlocked && cracked && autoReceptionUnlocks == 1 && !map.DoorKeyHeld && map.DoorKeyTaken && autoReceptionShot && receptionUnlockAt >= 0f
            && door != null && map.IsUnlockedForTools(door) && (other == null || map.IsUnlockedForTools(other))
            && autoReceptionAim.StartsWith("\"" + FrontRoomsMapWorld.UnlockPrompt + "\"", StringComparison.Ordinal);
        AutoStationCheck(ok, "reception: E1's door unlocked with the door key: the aim read " + autoReceptionAim + "; E turned it (the unlock shot seen " + autoReceptionShot + "), ReceptionUnlockedBy "
            + autoReceptionUnlocks + "x, both doors unlocked (E1 " + (door != null && map.IsUnlockedForTools(door)) + ", E2 " + (other == null ? "not built" : map.IsUnlockedForTools(other).ToString())
            + "), the key left in the lock (held " + map.DoorKeyHeld + "), the leaf at " + (door != null ? AutoF(door.angle, "0") : "-") + " deg " + AutoF(after) + " s after E; the onboarding's clock from "
            + AutoF(receptionUnlockAt, "0.0") + " s");
        if (!map.ReceptionUnlocked) map.UnlockReceptionForTools();
        AutoReceptionGo(AutoReception.Done);
    }

    // A FAIL row, then what the step could not do, done as a tool would: the run never stalls in the reception.
    void AutoReceptionFail(string why)
    {
        AutoStationCheck(false, "reception: " + why);
        if (map.ReceptionReadPending) map.MarkReceptionPlanRead();
        if (!map.ReceptionUnlocked) map.UnlockReceptionForTools();
        AutoReceptionGo(AutoReception.Done);
    }

    /// <summary>
    /// The reception's walk (AutopilotSteer, right after the stair key's take and before the EXIT walker, the tools' routes and the
    /// bots): to each stand, then facing the key, the placard or E1's leaf from the base eye. False while it waits to start or is done.
    /// </summary>
    bool AutoReceptionSteer(float dt, out Vector2 local)
    {
        local = Vector2.zero;
        if (!AutoReceptionActive || autoReception == AutoReception.Idle) return false;
        var feet = playerRoot.position;
        switch (autoReception)
        {
            case AutoReception.KeyWalk:
                if (!map.DoorKeySpot(out var spot, out var turn, out _)) return false;
                var outward = turn * Vector3.forward;
                outward.y = 0f;
                autoReceptionStand = new Vector3(spot.x, feet.y, spot.z) + outward.normalized * AutoReceptionKeyStand;
                if (AutoReceptionWalk(dt, out local)) return true;
                AutoReceptionGo(AutoReception.KeyFace);
                return true;
            case AutoReception.ReadWalk:
                if (!map.StationAnchor(ModuleMarkerKind.Placard, out var at, out var face, out _))
                {
                    map.MarkReceptionPlanRead();
                    AutoReceptionGo(AutoReception.KeyWalk);
                    return true;
                }
                var front = face * Vector3.forward;
                front.y = 0f;
                autoReceptionStand = new Vector3(at.x, feet.y, at.z) + front.normalized * AutoReceptionReadStand;
                if (AutoReceptionWalk(dt, out local)) return true;
                AutoReceptionGo(AutoReception.ReadFace);
                return true;
            case AutoReception.DoorWalk:
                map.ReceptionDoorCells(0, out var inside, out var outside);
                var cross = map.CrossingPoint(inside, outside);
                var inward = map.CellCenter(inside) - map.CellCenter(outside);
                inward.y = 0f;
                autoReceptionStand = new Vector3(cross.x, feet.y, cross.z) + inward.normalized * AutoReceptionDoorStand;
                if (AutoReceptionWalk(dt, out local)) return true;
                AutoReceptionGo(AutoReception.DoorFace);
                return true;
            case AutoReception.KeyFace:
            case AutoReception.KeyPressed:
                if (autoReceptionKey != null) AutoReceptionLookAt(dt, autoReceptionKey.position);
                else if (map.DoorKeySpot(out var keyAt, out _, out _)) AutoReceptionLookAt(dt, keyAt);
                return true;
            case AutoReception.ReadFace:
                if (map.StationAnchor(ModuleMarkerKind.Placard, out var plan, out _, out _)) AutoReceptionLookAt(dt, plan);
                return true;
            case AutoReception.DoorFace:
            case AutoReception.DoorPressed:
                map.ReceptionDoorCells(0, out var din, out var dout);
                AutoReceptionLookAt(dt, map.CrossingPoint(din, dout) + Vector3.up * ModuleUnits.DoorHandleHeight);
                return true;
        }
        return true;
    }

    // To the stand (false once there), arriving gently.
    bool AutoReceptionWalk(float dt, out Vector2 local)
    {
        local = Vector2.zero;
        if (Flat(autoReceptionStand - playerRoot.position).magnitude <= .12f) return false;
        AutoSteerAt(dt, autoReceptionStand, true, out local);
        return true;
    }

    // Standing, the base eye turned toward a point (yaw at the walk's turn rate, pitch as the stair key's take turns it).
    void AutoReceptionLookAt(float dt, Vector3 point)
    {
        var eye = rig != null ? rig.BaseEye.position : cam.transform.position;
        var to = point - eye;
        var flat = new Vector2(to.x, to.z).magnitude;
        yaw = Mathf.MoveTowardsAngle(yaw, Mathf.Atan2(to.x, to.z) * Mathf.Rad2Deg, autoTurnRate * dt);
        pitch = Mathf.MoveTowards(pitch, Mathf.Atan2(-to.y, Mathf.Max(flat, .01f)) * Mathf.Rad2Deg, 120f * dt);
    }

    // AutopilotFinish: a run whose reception stood must have walked it.
    void AutoReceptionFinish()
    {
        if (!receptionOn || autoReception == AutoReception.Done) return;
        AutoStationCheck(false, "reception: the walk never got through the reception (step " + autoReception + ")");
    }
#endif
}
