using System;
using System.Collections.Generic;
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
/// - The desk (Red 2026-12-09, chat 钥匙箱逻辑设计; FrontRoomsMapWorld.ReceptionDesk.cs; 教程设计's beats, research/tutorial/10_proposal.md
///   §3b, without the cradle Red ruled out; Red's answer relayed by 教程设计, 12-09: the cabinet locked at first, unlocked by an unlock
///   step inside the computer, the TV silent once the computer is used, the phone on the desk to take any time): with the station's
///   keys in its wall key cabinet both keys hang there, shut until Unlock key cabinet at the terminal on the guard's side of the counter (since Red's 12-09 move; E . SIGN IN on
///   it until the sign-in: ReceptionTerminalPrompt), which works only with the last guard's phone in the hand; the read (D1) gates the
///   door key on its hook as it did on the counter. ReceptionHoldCabinet (before HoldStation) keeps the cabinet shut from the first
///   build; it unlatches the moment the terminal's close-up shuts (CabinetUnlatched, the hook for 声音设计's solenoid sound and
///   caption, 教程设计's RT6) and swings open once its face is in the camera's view, or CabinetSwingWait after the unlatch
///   (UpdateReception; 教程设计 (c), 12-09, since the terminal's reader faces away from the cabinet). The station TV falls silent from the terminal's
///   first use (FrontRoomsScreenSound.BeaconMuted, floor 1 only; the picture plays on until the stair key's take). The run has no
///   phone until the guard's phone is taken off the guard's desk (FrontRoomsPhoneLink.HoldIssue): the take stores the plan if it was read,
///   and the launch's first plain take raises the phone on this floor's map (every platform: the key hints beside it name the keys,
///   on touch PUT AWAY and the edge mark; not under the harness, not when 游戏视觉's hand-off close-up shows it). -signInOff (desktop,
///   Editor): the cabinet open and the phone in the hand from the start. Events CSV: "took phone", "signed in", "cabinet unlocked",
///   "cabinet unlatched" ("the close-up shut" or "at once (no close-up)"), "cabinet opened" (what swung it, "in view" or the wait,
///   and the seconds after the unlatch; or "opened directly"), "tried cabinet before sign-in", "tv muted", "behind counter" (the
///   first step onto the guard's side of the counter, once a run).
/// - Stage 3 (Red 2026-12-19 "做第三步"; 教程设计's OP3 and OP4): the raise is the sign-in. The terminal says E . SIGN IN; E before the
///   raise is refused (ReceptionRefusesInspect, asked by the close-up's commit) and the prompt names the raise from then on
///   ("TAB  .  HOLD UP THE VISITOR PHONE", a pad's button, on touch the words alone); the phone held up at the reader signs in
///   (FrontRoomsMapWorld.TickRaiseSignIn, every frame in play), and the sign-in stores the route as before. The set piece's beat
///   (SetPiecePlaying, Walk..Leave) is the floor check: Unlock lobby door made then waits until it stops, at most 30 s
///   (SetReceptionFloorCheck); the terminal keeps set 20 until the raise signs in (SetReceptionRaiseGate), so set 21's MAIN confirms it. -raiseSignInOff (desktop, Editor) gives stage 2's sign-in back. Events CSV: "sign-in refused",
///   "signed in by raise", "lobby door held", "lobby door released".
/// - TW1 (教程设计's P2, option B, per run, 12-19): the take's own raise never signs in (the hand-off shot lands the phone raised beside
///   the terminal, which signed the player in about 1.6 s after E); the map follows it (TickTakeRaise, every frame in play before
///   TickRaiseSignIn) until the phone is down again, so every sign-in is a raise the player made: after E was refused (the usual
///   path, OP3's words) or before any E (a player doing what set 20's CRT says). The raise is read at the base eye, as the aim is.
///   "signed in by raise" says which ("after E was refused" or "before any E").
/// </summary>
public sealed partial class FrontRooms3DGame
{
    // D3 (Red 2026-11-22, once per launch): the read was done in a run of this launch (a Play session in the Editor).
    static bool receptionReadThisLaunch;
    // The guard's phone was taken in a run of this launch: only the first take raises it on the map (as the first key's close-up).
    static bool receptionPhoneTaughtThisLaunch;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetReceptionStatics()
    {
        receptionReadThisLaunch = false;
        receptionPhoneTaughtThisLaunch = false;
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
    // The guard's phone was taken this run and waits to rise on the map once it runs (the launch's first take, desktop and pad).
    bool receptionPhoneRaise;
    // Red 2026-12-09: the station TV is silent from the terminal's first use in this run (floor 1).
    bool receptionTvMuted;
    // 教程设计 (c), 12-09: when the cabinet unlatched (elapsed, or -1), what swung it open ("in view" or the wait), and whether the
    // player has stepped behind the counter yet in this run (the events row "behind counter").
    float receptionUnlatchAt = -1f;
    string receptionSwingBy = "";
    bool receptionBehindCounter;
    // The unlock was made inside the terminal's close-up (its memo), not by the tools or the fallbacks: the unlatch row says so.
    bool receptionUnlockInCloseUp;
    // The unlatched cabinet's door swings at the latest this long after the unlatch, seen or not.
    const float CabinetSwingWait = 8f;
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

    // The run's switches: the profile, then the tools' command line (desktop and the Editor).
    // One door (Red 2026-12-18): on in every build; -receptionTwoDoors in the Editor and a desktop player gives E2 back (A/B).
    static bool ReceptionOneDoorNow()
    {
#if UNITY_EDITOR || UNITY_STANDALONE
        if (System.Array.IndexOf(System.Environment.GetCommandLineArgs(), "-receptionTwoDoors") >= 0) return false;
#endif
        return true;
    }

    // Stage 2 (Red 2026-12-18 / 12-19, the notes' section 11): the terminal unlocks E1 with the stair key in the hand, no door key, no
    // cabinet; on in every build. -receptionDoorKey in the Editor and a desktop player gives the door key's flow back (A/B; its words
    // read the terminal's now).
    static bool ReceptionTerminalUnlockNow()
    {
#if UNITY_EDITOR || UNITY_STANDALONE
        if (System.Array.IndexOf(System.Environment.GetCommandLineArgs(), "-receptionDoorKey") >= 0) return false;
#endif
        return true;
    }

    // Stage 3 (Red 2026-12-19 "做第三步"; 教程设计's OP3): the raise signs in at the terminal, on in every build with the terminal's
    // unlock. -raiseSignInOff in the Editor and a desktop player gives stage 2's sign-in back (E opens the terminal, the pass signs in).
    static bool ReceptionRaiseSignInNow()
    {
#if UNITY_EDITOR || UNITY_STANDALONE
        if (System.Array.IndexOf(System.Environment.GetCommandLineArgs(), "-raiseSignInOff") >= 0) return false;
#endif
        return true;
    }

    /// <summary>Stage 3 (OP3): the terminal's prompt once E was refused before the raise (叙事设计's signed row, 12-19).</summary>
    public const string ReceptionHoldUpWords = "HOLD UP THE VISITOR PHONE";

    // Stage 3: the raise signs in this run (the terminal's unlock, not -raiseSignInOff); E was refused once (the prompt names the raise).
    bool receptionRaiseSignIn, receptionRaiseAsked;

    /// <summary>{LOBBY_DOOR} (stage 2, FrontRooms3DGame.Anomalies.cs GuardToken): the map's word, an English key.</summary>
    string ReceptionLobbyDoorWord => map != null ? map.LobbyDoorWord : FrontRoomsMapWorld.LobbyDoorLockedWord;

    void ReceptionSwitches(FrontRoomsLevelProfile profile, out bool doors, out bool gate, out bool signIn,
        out FrontRoomsLevelProfile.ReceptionReadRepeat repeat, out string why)
    {
        doors = profile != null && profile.receptionDoors;
        gate = profile != null && profile.receptionReadGate;
        // Red 2026-12-09: the sign-in at the terminal opens the key cabinet (only a station whose keys are in its cabinet has one).
        signIn = true;
        receptionMode = profile != null ? profile.receptionRead : FrontRoomsLevelProfile.ReceptionReadMode.CloseUp;
        repeat = profile != null ? profile.receptionReadRepeat : FrontRoomsLevelProfile.ReceptionReadRepeat.OncePerLaunch;
        why = "";
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = Environment.GetCommandLineArgs();
        if (Array.IndexOf(args, "-receptionDoorsOff") >= 0) { doors = false; why += " (-receptionDoorsOff)"; }
        if (Array.IndexOf(args, "-readGateOff") >= 0) { gate = false; why += " (-readGateOff)"; }
        if (Array.IndexOf(args, "-readGateLook") >= 0) receptionMode = FrontRoomsLevelProfile.ReceptionReadMode.Look;
        if (Array.IndexOf(args, "-readGateEveryRun") >= 0) repeat = FrontRoomsLevelProfile.ReceptionReadRepeat.EveryRun;
        if (Array.IndexOf(args, "-signInOff") >= 0) { signIn = false; why += " (-signInOff)"; }
#endif
    }

    // Before HoldStation (StartRunInPlace, PrebuildRun): floor 1's key cabinet stays shut from the station's first build until the
    // sign-in (Red 2026-12-09), so no key is hung in it before ReceptionRunBegin hands the map the desk.
    void ReceptionHoldCabinet(FrontRoomsLevelProfile profile)
    {
        if (map == null) return;
        ReceptionSwitches(profile, out var doors, out _, out var signIn, out _, out _);
        map.ReceptionCabinetHeld = doors && signIn;
    }

    // The run's start (StartRunInPlace, right after HoldStation, before Begin): the switch, the map's gate, the HUD's seam, the events.
    void ReceptionRunBegin(FrontRoomsLevelProfile profile)
    {
        // The floor-1 set piece behind the reception's glass (FrontRooms3DGame.SetPiece.cs), with the station just held.
        SetPieceRunBegin();
        receptionOn = false;
        receptionRaiseSignIn = receptionRaiseAsked = false;
        receptionCloseUp = receptionLook = 0f;
        receptionUnlockAt = -1f;
        receptionCloseUpOpen = false;
        receptionPhoneRaise = false;
        receptionTvMuted = false;
        receptionUnlatchAt = -1f;
        receptionSwingBy = "";
        receptionBehindCounter = false;
        receptionUnlockInCloseUp = false;
        receptionReadBy = receptionFallbackWhy = "";
        receptionPlacard = null;
        receptionPlacardSearchAt = 0f;
        ReceptionReadProgress01 = 0f;
        ReceptionReadCounting = false;
        FrontRoomsDoorShot.HandsOffToHud = null;
        // Red 2026-12-09: the run's phone is in the hand from the start unless the guard's phone lies on the guard's desk (set below).
        FrontRoomsPhoneLink.HoldIssue(false);
        if (map == null || stationPlan == null) return;
        ReceptionSwitches(profile, out var doors, out var gate, out var signIn, out var repeat, out var why);
        var readBefore = gate && repeat == FrontRoomsLevelProfile.ReceptionReadRepeat.OncePerLaunch && receptionReadThisLaunch;
        // The guard's phone lies on the guard's desk where the phone is in the build and the sign-in stands (-signInOff: in the hand).
        var loosePhone = signIn && FrontRoomsPhoneLink.Phone != null && FrontRoomsPhoneHost.WillRun;
        // One door (Red 2026-12-18, "第一个房间的时候不应该有2道门"): E2 a wall, E1 the reception's way out (-receptionTwoDoors: both, as before).
        receptionOn = doors && map.SetReception(true, gate && !readBefore, signIn, loosePhone, ReceptionOneDoorNow(), ReceptionTerminalUnlockNow());
        if (!receptionOn)
        {
            // Never a shut cabinet without the reception's terminal: its keys go on their hooks now.
            map.OpenStationCabinet();
            if (doors) Log("RECEPTION · the map refused the reception doors; E1 and E2 stay arches");
            return;
        }
        FrontRoomsPhoneLink.HoldIssue(map.LoosePhoneWaiting);
        // Each handler once, however many runs the same map serves.
        map.ReceptionSignedInSet -= OnReceptionSignedIn;
        map.ReceptionSignedInSet += OnReceptionSignedIn;
        map.CabinetUnlocked -= OnReceptionCabinetUnlocked;
        map.CabinetUnlocked += OnReceptionCabinetUnlocked;
        map.CabinetUnlatched -= OnReceptionCabinetUnlatched;
        map.CabinetUnlatched += OnReceptionCabinetUnlatched;
        map.CabinetOpened -= OnReceptionCabinetOpened;
        map.CabinetOpened += OnReceptionCabinetOpened;
        map.CabinetTried -= OnReceptionCabinetTried;
        map.CabinetTried += OnReceptionCabinetTried;
        map.LoosePhoneTaken -= OnReceptionPhoneTaken;
        map.LoosePhoneTaken += OnReceptionPhoneTaken;
        // TWO-KEYS (RG7, the game visual line's two-key panel): the door key flies into the key panel like the stair key (home
        // while it is the only key, else slot 2), so HandsOffToHud stays null (the coordinator's OK, journal 16:05).
        map.ReceptionPlanReadSet -= OnReceptionPlanRead;
        map.ReceptionPlanReadSet += OnReceptionPlanRead;
        map.DoorKeyRefused -= OnDoorKeyRefused;
        map.DoorKeyRefused += OnDoorKeyRefused;
        map.ReceptionDoorTried -= OnReceptionDoorTried;
        map.ReceptionDoorTried += OnReceptionDoorTried;
        map.ReceptionUnlockedBy -= OnReceptionUnlocked;
        map.ReceptionUnlockedBy += OnReceptionUnlocked;
        map.ReceptionReleaseRefused -= OnReceptionReleaseRefused;
        map.ReceptionReleaseRefused += OnReceptionReleaseRefused;
        map.ReceptionRaiseSignedIn -= OnReceptionRaiseSignedIn;
        map.ReceptionRaiseSignedIn += OnReceptionRaiseSignedIn;
        map.ReceptionReleaseHeldSet -= OnReceptionReleaseHeld;
        map.ReceptionReleaseHeldSet += OnReceptionReleaseHeld;
        map.ReceptionHoldEnded -= OnReceptionHoldEnded;
        map.ReceptionHoldEnded += OnReceptionHoldEnded;
        receptionRaiseSignIn = receptionOn && map.ReceptionTerminalUnlock && ReceptionRaiseSignInNow();
        receptionRaiseAsked = false;
        var l = stationPlan.layout;
        Log("RECEPTION · " + (map.ReceptionOneDoor ? "E1 " + l.e1In + "-" + l.e1Out + " is the one door (E2 " + l.e2In + "-" + l.e2Out + " a wall)"
                + (map.LessonCloset != null ? ", the lesson closet facing the set piece's glass" : "") + "; "
                : "E1 " + l.e1In + "-" + l.e1Out + " and E2 " + l.e2In + "-" + l.e2Out + " are doors on one lock; ")
            + (map.ReceptionTerminalUnlock ? "the terminal unlocks it with the stair key in hand (no door key, no cabinet; the stair key on its plate)"
                + (map.ReceptionTerminal != null ? " (the terminal on the guard's desk behind the counter, content set " + map.ReceptionTerminal.ContentKey + ")" : " (no terminal: the stair key's take unlocks)")
                + (map.LoosePhoneWaiting ? "; the guard's phone lies on the guard's desk beside the keyboard, no phone until it is taken" : "")
              : map.KeysInCabinet ? "both keys hang in the wall key cabinet, " + (map.CabinetShutNow ? "shut until the sign-in at the terminal" : "open")
                + (map.ReceptionTerminal != null ? " (the terminal on the guard's desk behind the counter, content set " + map.ReceptionTerminal.ContentKey + ")" : " (no terminal)")
                + (map.LoosePhoneWaiting ? "; the guard's phone lies on the guard's desk beside the keyboard, no phone until it is taken" : "")
                : "the door key lies on the counter")
            + (map.DoorKeySpot(out var at, out _, out var cell) ? " (the door key's spot " + cell + ", " + map.transform.InverseTransformPoint(at).ToString("F2") + " in the map)" : "")
            + " · read gate " + (map.ReceptionReadGate ? "on, " + (receptionMode == FrontRoomsLevelProfile.ReceptionReadMode.CloseUp
                ? "the placard's close-up " + ReceptionCloseUpSeconds.ToString("0", CultureInfo.InvariantCulture) + " s in all" : "the look " + ReceptionLookSeconds.ToString("0", CultureInfo.InvariantCulture) + " s")
                : readBefore ? "met earlier in this launch (once per launch)" : "off" + why)
            + " · the onboarding's clock starts at the unlock");
    }

    // Every frame of map play (Playing or a close-up): count the read while it is pending.
    void UpdateReception()
    {
        // Stage 3 (OP3 / OP4): the raise at the reader signs in; the set piece's beat is the floor check that holds Unlock lobby door.
        if (receptionOn && map != null && phase == Phase.Playing)
        {
            map.SetReceptionRaiseGate(receptionRaiseSignIn && FrontRoomsPhoneLink.Present);
            // TW1: the take's own raise never signs in; a plain take's game raise still to come (receptionPhoneRaise) counts as the take's.
            map.TickTakeRaise(FrontRoomsPhoneLink.Raised, receptionPhoneRaise);
            // The base eye, as the aim's (never the take's pose or a lean).
            if (map.ReceptionRaiseGate && cam != null)
                map.TickRaiseSignIn(FrontRoomsPhoneLink.Raised, rig != null ? rig.BaseEye.position : cam.transform.position, Time.deltaTime);
            // OP4: the floor check is the set piece's SetPiecePlaying (Walk..Leave, 一楼遭遇's one definition); any stop ends it, a skip too.
            map.SetReceptionFloorCheck(SetPiecePlaying, Time.deltaTime);
        }
        // Red 2026-12-09: the unlock is made inside the terminal's close-up (the world paused). Since Red moved the terminal behind the
        // counter its reader faces away from the cabinet, so (教程设计 (c), 12-09) the cabinet unlatches the moment the close-up shuts
        // (CabinetUnlatched: the hook for 声音设计's solenoid sound from the cabinet, behind the reader; silent until that lands) and its door swings the first time its face is
        // in the camera's view, or CabinetSwingWait after the unlatch. Only in play: a pause over the close-up (focus lost, the app
        // paused, the pad gone) keeps it open, and the cabinet waits for its shut.
        if (receptionOn && map != null && phase == Phase.Playing)
        {
            if (map.CabinetUnlatchPending)
            {
                if (map.UnlatchStationCabinet()) receptionUnlatchAt = elapsed;
            }
            else if (map.CabinetSwingPending)
            {
                var seen = cam != null && map.CabinetFaceBounds(out var cabinetFace) && FrontRoomsDeskStill.InView(cam, cabinetFace);
                if (seen || receptionUnlatchAt < 0f || elapsed - receptionUnlatchAt >= CabinetSwingWait)
                {
                    receptionSwingBy = seen ? "in view" : "the " + CabinetSwingWait.ToString("0", CultureInfo.InvariantCulture) + " s wait";
                    map.OpenStationCabinet();
                }
            }
        }
        // 教程设计 12-09: the playtest's time-to-terminal: the first step onto the guard's side of the counter, once a run.
        if (receptionOn && !receptionBehindCounter && floor == 1 && map != null && playerRoot != null && map.OnGuardSide(playerRoot.position))
        {
            receptionBehindCounter = true;
            Event("behind counter", "first entry to the guard's side");
            Log("RECEPTION · behind the counter (the guard's side) at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space");
        }
        // The launch's first take of the guard's phone: it rises on this floor's map once it runs (the key hints beside it name the keys).
        if (receptionPhoneRaise && FrontRoomsPhoneLink.Present && phase == Phase.Playing)
        {
            receptionPhoneRaise = false;
            FrontRoomsPhoneLink.RaiseOnMap(floor);
        }
        // Red 2026-12-09: the station TV falls silent from the terminal's first use, on floor 1 only (the picture plays on).
        var deskTerminal = receptionOn && map != null ? map.ReceptionTerminal : null;
        if (!receptionTvMuted && floor == 1 && deskTerminal != null && deskTerminal.Reading)
        {
            receptionTvMuted = true;
            Event("tv muted", "the terminal used");
            Log("RECEPTION · the station TV falls silent: the terminal used at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space");
        }
        var muted = receptionTvMuted && floor == 1;
        if (FrontRooms.Audio.FrontRoomsScreenSound.BeaconMuted != muted) FrontRooms.Audio.FrontRoomsScreenSound.BeaconMuted = muted;
        // The unlock is always the player's own step at the terminal (教程设计 12-09, on Red's answer): a player who leaves before it
        // meets the cabinet's LOCKED  ·  UNLOCK AT TERMINAL, and the item is on the terminal's menu whenever it is used again.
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

    void OnReceptionReleaseRefused()
    {
        Event("lobby door refused", "no stair key in hand");
        Log("RECEPTION · Unlock lobby door refused at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space: no stair key in hand (signed in)");
    }

    void OnReceptionRaiseSignedIn()
    {
        Event("signed in by raise", receptionRaiseAsked ? "after E was refused" : "before any E");
        Log("RECEPTION · the visitor phone held up at the reader: signed in at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture)
            + " s after Space (the CRT's Authenticating... VISITOR confirmed.)");
    }

    void OnReceptionReleaseHeld()
    {
        Event("lobby door held", "floor check in progress (" + SetPieceNow + ")");
        Log("RECEPTION · Unlock lobby door made during the floor check (the set piece's " + SetPieceNow + ") at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture)
            + " s after Space: E1 waits for its end, at most " + FrontRoomsMapWorld.ReleaseHoldCap.ToString("0", CultureInfo.InvariantCulture) + " s");
    }

    void OnReceptionHoldEnded(bool byCap)
    {
        Event("lobby door released", byCap ? "the floor check's cap" : "the floor check ended");
        Log("RECEPTION · E1 released after the floor check at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space ("
            + (byCap ? "the " + FrontRoomsMapWorld.ReleaseHoldCap.ToString("0", CultureInfo.InvariantCulture) + " s cap" : "the beat at " + SetPieceNow) + ")");
    }

    void OnReceptionDoorTried(FrontRoomsMapWorld.Door door, Vector3 lockPoint) =>
        Event("tried reception locked", ReceptionDoorName(door) + (map.DoorKeyHeld ? " (door key in hand)" : ""));

    void OnReceptionUnlocked(FrontRoomsMapWorld.Door door)
    {
        receptionUnlockAt = elapsed;
        Event("reception unlocked", ReceptionDoorName(door) + (map != null && map.ReceptionTerminalUnlock ? " at the terminal (stair key in hand)" : " by the door key"));
        Log("RECEPTION · unlocked at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space (" + ReceptionDoorName(door)
            + "; both doors, the door key left in the lock); the onboarding's clock starts now (" + FrontRoomsMapHunter.StationExploreCells + " cells or "
            + FrontRoomsMapHunter.StationSendSeconds.ToString("0", CultureInfo.InvariantCulture) + " s)");
    }

    // UpdateAim, right before PhoneAim (Red 2026-12-09): the guard's phone on the guard's desk and the shut key cabinet take the aim when
    // nothing else has it and the phone is not raised (FrontRoomsMapWorld.DeskTargetOnRay). E, a pad's A and the touch USE reach them
    // through UseDoor, as the phone's targets.
    void DeskAim(Ray ray)
    {
        if (!receptionOn || map == null || FrontRoomsPhoneLink.Raised || prompt != null || inspectAimed != null || aimed != null || playerRoot == null) return;
        var c = map.DeskTargetOnRay(ray, Reach, playerRoot);
        if (c == null) return;
        prompt = map.Describe(c, out aimedHold);
        if (prompt == null) return;
        aimed = c;
        aimKind = map.Kind(c, playerRoot.position, out aimKeyZone, out aimKeyHeld);
    }

    // UpdateAim: the reception's terminal says E . SIGN IN until the sign-in (its READ target's prompt otherwise); null: not it.
    string ReceptionTerminalPrompt(FrontRoomsInspectable target)
    {
        if (!receptionOn || map == null || map.ReceptionSignedIn || !map.IsReceptionTerminalTarget(target)) return null;
        // Stage 3 (OP3): once E was refused, the prompt names the raise.
        return receptionRaiseAsked && ReceptionRaiseWanted ? ReceptionRaisePrompt() : FrontRoomsLanguage.T(FrontRoomsMapWorld.TerminalSignInPrompt);
    }

    // Stage 3: the sign-in waits for the raise: the terminal's unlock with the raise on, the guard's phone in the hand, no sign-in yet.
    bool ReceptionRaiseWanted => receptionOn && receptionRaiseSignIn && map != null && map.ReceptionNeedsRaise && FrontRoomsPhoneLink.Present;

    // Stage 3 (OP3): "<the raise's input>  .  HOLD UP THE VISITOR PHONE", the input as the phone's own prompt row names it (PhoneChipWords:
    // a keyboard's key, a pad's button); on touch the words alone (the touch layer's PHONE chip is the control).
    string ReceptionRaisePrompt()
    {
        var mode = mobileTouch != null ? mobileTouch.Mode : FrontRoomsTouchControls.InputMode.Touch;
        var device = (FrontRoomsHandheld.Active ? mode == FrontRoomsTouchControls.InputMode.Gamepad : FrontRoomsInput.PadInUse) ? 1
            : !FrontRoomsHandheld.Active || mode == FrontRoomsTouchControls.InputMode.Keyboard ? 0 : 2;
        var control = device == 1 ? FrontRoomsPhoneLink.PadName : device == 0 ? FrontRoomsPhoneLink.KeyName : null;
        var words = FrontRoomsLanguage.T(ReceptionHoldUpWords);
        return string.IsNullOrEmpty(control) ? words : control + "  ·  " + words;
    }

    // Stage 3 (OP3), asked by the close-up's commit (FrontRooms3DGame.cs): E on the reception's terminal before the raise is refused and
    // the prompt names the raise from then on. True swallows the press (E, a pad's A and a touch tap all commit there).
    bool ReceptionRefusesInspect(FrontRoomsInspectable t)
    {
        if (!ReceptionRaiseWanted || !map.IsReceptionTerminalTarget(t)) return false;
        if (!receptionRaiseAsked)
        {
            receptionRaiseAsked = true;
            Event("sign-in refused", "hold up the visitor phone");
            Log("RECEPTION · E on the terminal refused at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space: the raise signs in (\"" + ReceptionHoldUpWords + "\")");
        }
        return true;
    }

    void OnReceptionSignedIn()
    {
        // Stage 2 (教程设计 section 3c, 叙事设计's memo 0): the sign-in puts this floor's way to the EXIT on the phone, the station plan the
        // placard's read stored before (D1 gone).
        if (map != null && map.ReceptionTerminalUnlock) OnPhoneReceptionRead();
        Event("signed in", map != null && map.ReceptionPlanRead ? "after the read" : map != null && map.ReceptionReadGate ? "read asked" : "no read asked");
        Log("RECEPTION · signed in at the terminal at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space (the guard's phone registered)");
    }

    void OnReceptionCabinetUnlocked()
    {
        receptionUnlockInCloseUp = map != null && map.ReceptionTerminal != null && map.ReceptionTerminal.Reading;
        Event("cabinet unlocked", map != null && map.ReceptionPlanRead ? "after the read" : "before the read");
        Log("RECEPTION · the key cabinet unlocked at the terminal at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space; it unlatches as the close-up shuts and swings open once seen ("
            + CabinetSwingWait.ToString("0", CultureInfo.InvariantCulture) + " s at most)");
    }

    void OnReceptionCabinetUnlatched(Vector3 at)
    {
        Event("cabinet unlatched", receptionUnlockInCloseUp ? "the close-up shut" : "at once (no close-up)");
        Log("RECEPTION · the key cabinet unlatched at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space (" + (receptionUnlockInCloseUp ? "as the terminal's close-up shut" : "at once, no close-up") + "; 声音设计's solenoid hook); its door swings once seen");
    }

    void OnReceptionCabinetOpened(Vector3 at)
    {
        var swing = receptionSwingBy.Length > 0 && receptionUnlatchAt >= 0f
            ? receptionSwingBy + ", " + (elapsed - receptionUnlatchAt).ToString("0.0", CultureInfo.InvariantCulture) + " s after the unlatch" : "opened directly";
        Event("cabinet opened", swing + "; " + (map != null && map.LoosePhoneWaiting ? "the guard's phone still on the guard's desk" : "the phone taken"));
        Log("RECEPTION · the key cabinet open at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space (" + swing + "): the door key and the stair key on their hooks");
    }

    void OnReceptionCabinetTried(Vector3 at)
    {
        Event("tried cabinet before sign-in", "");
        Log("RECEPTION · the key cabinet tried while locked (" + FrontRoomsMapWorld.CabinetLockedPrompt + ") at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s");
        // Never a deadlock: with no terminal that can be read, E on the cabinet with the phone in hand unlocks it (it opens next frame).
        var terminal = map != null ? map.ReceptionTerminal : null;
        if (map != null && (terminal == null || !terminal.Readable) && map.UnlockCabinetForTools())
            Log("RECEPTION · no terminal can be read: the cabinet unlocked at the cabinet");
    }

    void OnReceptionPhoneTaken(Vector3 at, bool presented)
    {
        var read = map != null && map.ReceptionPlanRead;
        Event("took phone", (read ? "after the read" : "before the read") + (map != null && map.ReceptionSignedIn ? ", signed in" : "") + (presented ? ", shown" : ""));
        Log("RECEPTION · the guard's phone taken at " + elapsed.ToString("0.0", CultureInfo.InvariantCulture) + " s after Space" + (presented ? " (shown by the hand-off close-up)" : "")
            + "; the phone " + (FrontRoomsPhoneLink.Present ? "runs now" : "is NOT running"));
        // 40_phone_teaching.md beat 1: a plan read before the phone was in the hand goes on it now, as at the read count.
        // The phone runs from this take: the room it is in goes to it now (UpdatePhoneMap would enter it only next frame), so the plan
        // filed below names SECURITY DESK as every other filing does.
        if (phoneRun && FrontRoomsPhoneLink.Present && map != null && playerRoot != null)
        {
            phoneHasCell = true;
            phoneCell = map.CellOf(playerRoot.position);
            PhoneEnter(phoneCell);
        }
        if (read) OnPhoneReceptionRead();
        // The hand-off close-up (游戏视觉's, LoosePhonePresenter) offers the raise itself (教程设计's R2).
        if (presented) receptionPhoneTaughtThisLaunch = true;
        // On every platform (教程设计 12-09, parity): on touch the raised phone's PUT AWAY, then the edge mark, teach the stroke.
        if (receptionPhoneTaughtThisLaunch || HarnessRunning) return;
        receptionPhoneTaughtThisLaunch = true;
        receptionPhoneRaise = true;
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
        keyHud.SetAimReceptionDoor(HudIdentity(FrontRoomsMapWorld.DoorKeyZone), aimKind == FrontRoomsMapWorld.AimKind.LockedHaveKey, map.ReceptionReleaseHeld);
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
    // The desk (Red 2026-12-09, the keys in the cabinet): round the counter's east end (its west end while the lesson closet fills the
    // east gap, AutoReceptionLegsBehind) to the terminal's stand on the guard's side, the
    // guard's phone first (Look + E beside the terminal's keyboard on the guard's desk: taken, the phone runs), then the terminal from
    // the same stand (Red's 12-09 move; the row records the READ aim and the side), unlocked there with UnlockCabinetForTools as Unlock key cabinet would make it (under the harness its close-up never
    // opens; the cabinet then waits to open, as after the close-up), then straight to the cabinet, the door key (it refuses before the
    // read, which sends the walk to the placard and back), then E1's door as before. The stair key stays in the cabinet for the
    // station take.
    enum AutoReception { Idle, KeyWalk, KeyFace, KeyPressed, ReadWalk, ReadFace, DoorWalk, DoorFace, DoorPressed, PhoneWalk, PhoneFace, PhonePressed, SignWalk, SignFace, Done }
    AutoReception autoReception;
    // The desk walk: the station's keys are in its cabinet (set at the walk's start), and the legs a walk takes round the counter.
    bool autoReceptionCabinet;
    readonly List<Vector3> autoReceptionLegs = new List<Vector3>();
    // Round the SECURITY counter (Station_FrontDesk_4x4: x 8.9-10.85, z 7.2-7.8), in station metres: its west end's front, and the
    // east gap's front and back (x 10.85-12). The back leg stands north of the guard desk behind the counter (Red 2026-12-09 13:52:
    // "这里应该换一张新桌子，然后把键盘和鼠标等都fit到上面"; its front edge at z 8.56, its east end at x 10.82), so the walk on to the
    // terminal's stand (z 9.02) runs 0.45 m off the desk, the 0.3 m body clear of it; from z 8.5 it came 0.23 m from the desk's corner.
    static readonly Vector3 AutoCounterWestFront = new Vector3(8.3f, 0f, 6.7f), AutoCounterEastFront = new Vector3(11.42f, 0f, 6.7f),
        AutoCounterEastBack = new Vector3(11.42f, 0f, 9f);
    // Round the west end to the guard's side instead, where the first room's lesson closet fills the east gap (LessonClosetRow2Local,
    // Red 2026-12-20): past the counter's end, then between the guard's chair (z 9.26) and the riser (z 9.9).
    static readonly Vector3 AutoCounterWestBack = new Vector3(8.3f, 0f, 9.62f), AutoCounterChairBack = new Vector3(10.05f, 0f, 9.62f);
    // South of this (station metres) the player stands on the visitor's side of the counter.
    const float AutoCounterFrontZ = 7f;
    float autoReceptionSince, autoReceptionFacingSince, autoReceptionPressAt, autoReceptionStartedAt = -1f, autoReceptionDoneAt = -1f;
    int autoReceptionPressFrame = -1, autoReceptionRefusals, autoReceptionUnlocks, autoReceptionShotsSeen;
    // Unlock shots started while the reception walk ran (AutoShotStarted): the door key's in E1; the keys-off row allows them.
    int autoReceptionUnlockShots;
    bool autoReceptionHooked, autoReceptionExpectRefusal, autoReceptionShot;
    // 教程设计 (c): the cabinet's unlatches and when it unlatched and swung (autopilot clock), and whether its row is written.
    int autoReceptionUnlatches;
    float autoReceptionUnlatchAt = -1f, autoReceptionOpenAt = -1f;
    bool autoReceptionSwingRow;
    Transform autoReceptionKey;
    Vector3 autoReceptionStand;
    string autoReceptionAim = "";
    // The stands: off the counter's visitor face from the key's spot, in front of the placard, inside E1 from its crossing.
    const float AutoReceptionKeyStand = .75f, AutoReceptionReadStand = 1.4f, AutoReceptionDoorStand = 1.1f, AutoReceptionWalkSeconds = 8f;
    // The desk's stands: off a guard's phone on the visitor's ledge (one on the guard's desk is taken from the terminal's stand) and in
    // front of the terminal's screen (on its axis: since Red's
    // 12-09 move the screen faces the guard's seat, so its reader stands behind the counter, where 游戏视觉 found READ at 0.6-1.0 m).
    const float AutoReceptionPhoneStand = .7f, AutoReceptionSignStand = .75f;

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
        AutoReceptionLegsFor(step);
    }

    // The desk walk's legs round the counter (straight steering would walk into it): to the placard from the visitor's side by the
    // counter's west end; to the cabinet from the visitor's side by the east gap; to the terminal by whichever side its reader stands
    // on (since Red's 12-09 move the guard's side, so by the east gap as to the cabinet; a terminal facing the visitor, as before,
    // from behind the counter by its west end). The east gap filled by the lesson closet: the west end both times.
    void AutoReceptionLegsFor(AutoReception step)
    {
        autoReceptionLegs.Clear();
        if (!autoReceptionCabinet || map == null || playerRoot == null) return;
        var front = AutoInFrontOfCounter();
        // The terminal and the guard's phone: by whichever side their reader stands on (behind the counter since Red's 12-09 moves).
        var y = playerRoot.position.y;
        bool? standFront = null;
        if (step == AutoReception.SignWalk && AutoTerminalStand(y, out var signAt)) standFront = AutoFrontOfCounter(signAt);
        else if (step == AutoReception.PhoneWalk && map.LoosePhonePoint(out var phoneAt)) standFront = AutoFrontOfCounter(AutoPhoneStand(phoneAt, y));
        if (standFront.HasValue)
        {
            if (front && !standFront.Value) AutoReceptionLegsBehind(true);
            else if (!front && standFront.Value) AutoReceptionLeg(AutoCounterWestFront);
            return;
        }
        if (step == AutoReception.ReadWalk && front) AutoReceptionLeg(AutoCounterWestFront);
        else if (step == AutoReception.KeyWalk && front) AutoReceptionLegsBehind(false);
    }

    // To the guard's side: by the counter's east gap, or round its west end while the lesson closet stands in the gap; on to the desk,
    // past the guard's chair.
    void AutoReceptionLegsBehind(bool toDesk)
    {
        var closet = map.LessonCloset;
        if (closet == null || !map.StationPointForTools(AutoCounterEastFront, out var gap) || HideFlat(closet.transform.position - gap).sqrMagnitude > 1f)
        {
            AutoReceptionLeg(AutoCounterEastFront);
            AutoReceptionLeg(AutoCounterEastBack);
            return;
        }
        AutoReceptionLeg(AutoCounterWestFront);
        AutoReceptionLeg(AutoCounterWestBack);
        if (toDesk) AutoReceptionLeg(AutoCounterChairBack);
    }

    // The ledge's back edge (station metres, z): a guard's phone north of it lies on the guard's side and is taken from there.
    const float AutoCounterBackZ = 7.5f;

    // The guard's phone's stand: on the counter's ledge, AutoReceptionPhoneStand south of it (the visitor's side); on the guard's side
    // (beside the terminal: Red's (b), 12-09), the terminal's reading stand when there is a terminal, else AutoReceptionPhoneStand north.
    Vector3 AutoPhoneStand(Vector3 phoneAt, float y)
    {
        if (!AutoPhoneOnGuardSide(phoneAt)) return AutoDeskStand(phoneAt, AutoReceptionPhoneStand, y);
        if (AutoTerminalStand(y, out var stand)) return stand;
        var north = map.transform.rotation * Vector3.forward;
        north.y = 0f;
        return new Vector3(phoneAt.x, y, phoneAt.z) + north.normalized * AutoReceptionPhoneStand;
    }

    // The guard's phone lies north of the counter's ledge, on the guard's side.
    bool AutoPhoneOnGuardSide(Vector3 phoneAt) =>
        map.StationPointForTools(new Vector3(0f, 0f, AutoCounterBackZ), out var back) && map.transform.InverseTransformPoint(phoneAt).z > map.transform.InverseTransformPoint(back).z;

    // The terminal's reader stands AutoReceptionSignStand in front of its screen, on the axis the monitor faces; false with no terminal.
    bool AutoTerminalStand(float y, out Vector3 stand)
    {
        stand = Vector3.zero;
        if (map == null || !map.ReceptionTerminalPoint(out var screen, out var turn)) return false;
        var ahead = turn * Vector3.forward;
        ahead.y = 0f;
        if (ahead.sqrMagnitude < 1e-4f) return false;
        stand = new Vector3(screen.x, y, screen.z) + ahead.normalized * AutoReceptionSignStand;
        return true;
    }

    void AutoReceptionLeg(Vector3 local)
    {
        if (map.StationPointForTools(local, out var at)) autoReceptionLegs.Add(at);
    }

    // The player stands on the visitor's side of the counter (south of AutoCounterFrontZ in station metres).
    bool AutoInFrontOfCounter() => AutoFrontOfCounter(playerRoot.position);

    // A world point is on the visitor's side of the counter (south of AutoCounterFrontZ in station metres).
    bool AutoFrontOfCounter(Vector3 world) =>
        map.StationPointForTools(new Vector3(0f, 0f, AutoCounterFrontZ), out var line) && map.transform.InverseTransformPoint(world).z < map.transform.InverseTransformPoint(line).z;

    // Each frame (AutopilotStation, before the stair key's take): start once past the start door, then move the walk on and write its rows.
    void AutoReceptionTick()
    {
        if (!receptionOn || floor != 1 || map == null || !map.ReceptionDoorsOn || autoReception == AutoReception.Done || playerRoot == null) return;
        if (!autoReceptionHooked)
        {
            autoReceptionHooked = true;
            map.DoorKeyRefused += _ => autoReceptionRefusals++;
            map.ReceptionUnlockedBy += _ => autoReceptionUnlocks++;
            map.CabinetUnlatched += _ => { autoReceptionUnlatches++; autoReceptionUnlatchAt = autoPlayClock; };
            map.CabinetOpened += _ => { if (autoReceptionOpenAt < 0f) autoReceptionOpenAt = autoPlayClock; };
        }
        // 教程设计 (c): one row when the cabinet swings: unlatched once (at once under the harness, which opens no close-up), then
        // swung open once seen or after its wait.
        if (autoReceptionOpenAt >= 0f && !autoReceptionSwingRow)
        {
            autoReceptionSwingRow = true;
            var delay = autoReceptionUnlatchAt >= 0f ? autoReceptionOpenAt - autoReceptionUnlatchAt : -1f;
            var swungOk = autoReceptionUnlatches == 1 && delay >= 0f && delay <= CabinetSwingWait + .25f && receptionSwingBy.Length > 0;
            AutoStationCheck(swungOk, "reception: the cabinet unlatched " + autoReceptionUnlatches + "x (CabinetUnlatched, 声音设计's solenoid hook; at once under the harness, which opens no close-up), then swung open "
                + (delay >= 0f ? AutoF(delay) + " s later" : "WITHOUT an unlatch") + " (" + (receptionSwingBy.Length > 0 ? receptionSwingBy : "not by the game's swing") + "; "
                + AutoF(CabinetSwingWait, "0") + " s at most)");
        }
        var feet = playerRoot.position;
        var here = map.CellOf(feet);
        if (rig != null && rig.InShot) autoReceptionShot = true;
        switch (autoReception)
        {
            case AutoReception.Idle:
                if (inStartRooms || !map.InStation(here) || (here == startDoorCell && Vector3.Dot(feet - startDoorPoint, AutoExitNorthOf(feet)) < 2.2f)) return;
                if (map.ReceptionUnlocked) { AutoReceptionGo(AutoReception.Done); return; }
                autoReceptionCabinet = map.KeysInCabinet || map.ReceptionTerminalUnlock;
                if (!autoReceptionCabinet) AutoReceptionGo(AutoReception.KeyWalk);
                else AutoReceptionGo(map.LoosePhoneWaiting ? AutoReception.PhoneWalk : AutoReceptionAfterPhone());
                return;
            case AutoReception.KeyWalk:
            case AutoReception.ReadWalk:
            case AutoReception.DoorWalk:
            case AutoReception.PhoneWalk:
            case AutoReception.SignWalk:
                // The stair key's take (begun at the cabinet) steers first: the walk's clock waits for it.
                if (autoStationTake >= 1 && autoStationTake <= 3) { autoReceptionSince = autoPlayClock; return; }
                if (autoPlayClock - autoReceptionSince > AutoReceptionWalkSeconds)
                    AutoReceptionFail("the walk never reached its stand " + autoReceptionStand.ToString("F2") + " in " + AutoF(AutoReceptionWalkSeconds, "0") + " s (step " + autoReception + ")");
                return;
            case AutoReception.KeyFace:
                AutoReceptionKeyFace();
                return;
            case AutoReception.KeyPressed:
                AutoReceptionKeyPressed();
                return;
            case AutoReception.PhoneFace:
                AutoReceptionPhoneFace();
                return;
            case AutoReception.PhonePressed:
                AutoReceptionPhonePressed();
                return;
            case AutoReception.SignFace:
                AutoReceptionSignFace();
                return;
            case AutoReception.ReadFace:
                if (map.ReceptionPlanRead)
                {
                    AutoStationCheck(true, "reception: the evacuation plan read (" + receptionReadBy + ") " + AutoF(autoPlayClock - autoReceptionSince) + " s after facing it from "
                        + AutoF(AutoReceptionReadStand) + " m; the door key prompt now \"E  ·  TAKE KEY\"" + (autoReceptionCabinet ? " (on its hook in the cabinet)" : "") + "; mode " + receptionMode);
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

    // The desk walk after the guard's phone: the terminal until signed in, then the cabinet (the door key refuses before the read,
    // which sends the walk to the placard and back, as on the counter).
    AutoReception AutoReceptionAfterPhone() => map.ReceptionTerminalUnlock ? (map.ReceptionUnlocked ? AutoReception.Done : AutoReception.SignWalk)
        : map.CabinetUnlockedNow ? AutoReception.KeyWalk : AutoReception.SignWalk;

    void AutoReceptionPhoneFace()
    {
        var onPhone = aimed != null && map.IsDeskTarget(aimed) && map.DeskAim == FrontRoomsMapWorld.DeskTarget.LoosePhone && aimKind == FrontRoomsMapWorld.AimKind.TakeKey;
        if (!onPhone)
        {
            autoReceptionFacingSince = -1f;
            if (autoPlayClock - autoReceptionSince > 3f)
                AutoReceptionFail("facing the guard's phone for 3 s, the aim never read TakeKey on it (aim " + aimKind + " on " + (aimed != null ? aimed.name : "nothing") + ", prompt \"" + (prompt ?? "") + "\")");
            return;
        }
        if (autoReceptionFacingSince < 0f) autoReceptionFacingSince = autoPlayClock;
        if (autoPlayClock - autoReceptionFacingSince < .25f) return;
        autoReceptionAim = "\"" + (prompt ?? "") + "\" (Kind " + aimKind + ")";
        autoKeyEFrame = autoReceptionPressFrame = Time.frameCount;
        autoReceptionPressAt = autoPlayClock;
        AutoReceptionGo(AutoReception.PhonePressed);
    }

    void AutoReceptionPhonePressed()
    {
        if (Time.frameCount <= autoReceptionPressFrame) return;
        var taken = !map.LoosePhoneWaiting;
        if (!taken && autoPlayClock - autoReceptionPressAt <= .5f) return;
        var built = FrontRoomsPhoneLink.Phone != null && FrontRoomsPhoneHost.WillRun;
        var ok = taken && (!built || FrontRoomsPhoneLink.Present) && !FrontRoomsPhoneLink.IssueHeld && !FrontRoomsPhoneLink.Raised
            && autoReceptionAim.StartsWith("\"" + FrontRoomsMapWorld.PhoneGrabPrompt + "\"", StringComparison.Ordinal);
        AutoStationCheck(ok, "reception: the guard's phone taken by Look + E: the aim read " + autoReceptionAim + "; taken " + taken + ", the phone "
            + (!built ? "not in this build" : FrontRoomsPhoneLink.Present ? "runs" : "does NOT run") + ", the issue held " + FrontRoomsPhoneLink.IssueHeld
            + ", raised " + FrontRoomsPhoneLink.Raised + " (never under the harness)");
        if (!taken) map.TakeLoosePhone();
        AutoReceptionGo(AutoReceptionAfterPhone());
    }

    void AutoReceptionSignFace()
    {
        // The aim on the terminal's READ target with E . SIGN IN for 0.25 s (at most 3 s): since Red's 12-09 move it is read from the
        // guard's side, behind the counter. Under the harness UpdateAim shows no close-up target (CanShowInspect is off while
        // HarnessRunning), so the row asks the registry itself as UpdateAim would for a player: Find on the game's aim ray from the
        // base eye (to the physics hit plus SurfaceSlack, else Reach), the terminal's own reach and approach angle, and CanOpen (the
        // close-up's framing). Then the unlock as the close-up's Unlock key cabinet would make it (the harness never opens it).
        var terminal = map.ReceptionTerminal;
        var aimEye = rig != null ? rig.BaseEye : new Pose(cam.transform.position, cam.transform.rotation);
        var aimRay = new Ray(aimEye.position, aimEye.rotation * Vector3.forward);
        var aimHit = AimCast(aimRay, out var aimHitInfo);
        var found = FrontRoomsInspect.Find(aimRay, aimHit ? aimHitInfo.distance + FrontRoomsInspect.SurfaceSlack : Reach, out var aimTarget);
        var onScreen = terminal != null && found && map.IsReceptionTerminalTarget(aimTarget) && FrontRoomsInspect.CanOpen(aimTarget, rig);
        if (!onScreen) autoReceptionFacingSince = -1f;
        else if (autoReceptionFacingSince < 0f) autoReceptionFacingSince = autoPlayClock;
        var settled = onScreen && autoPlayClock - autoReceptionFacingSince >= .25f;
        if (!settled && autoPlayClock - autoReceptionSince <= 3f) return;
        var signPrompt = FrontRoomsLanguage.T(FrontRoomsMapWorld.TerminalSignInPrompt);
        var wouldSay = settled ? ReceptionTerminalPrompt(aimTarget) ?? aimTarget.Prompt : null;
        autoReceptionAim = settled ? "\"" + (wouldSay ?? "") + "\" (READ on the terminal, as UpdateAim would show it)"
            : "NOT the terminal (the registry's aim found " + (found && aimTarget != null ? aimTarget.name + (map.IsReceptionTerminalTarget(aimTarget) ? ", its close-up would not open" : "") : "nothing")
              + ", the physics aim " + (aimHit ? aimHitInfo.collider.name + " at " + AutoF(aimHitInfo.distance) + " m" : "nothing") + ")";
        var aimOk = terminal == null || settled && wouldSay == signPrompt;
        var eye = rig != null ? rig.BaseEye.position : cam.transform.position;
        var side = AutoInFrontOfCounter() ? "the visitor's side" : "behind the counter (the guard's side)";
        var reach = map.ReceptionTerminalPoint(out var screenAt, out _) ? AutoF(Vector3.Distance(eye, screenAt)) + " m from the screen" : "no screen";
        if (map.ReceptionTerminalUnlock)
        {
            // Stage 3 (OP3): the raise from where the run reads the terminal (the harness holds up no phone: the map's own count, at once).
            var raiseOk = true;
            var raiseSays = "";
            if (receptionRaiseSignIn && map.ReceptionNeedsRaise)
            {
                // TW1: the harness's take raises nothing, so the take's raise is over by now (the frame's tick ended it); made sure here.
                map.TickTakeRaise(false, false);
                raiseOk = map.RaiseReaches(eye) && map.TickRaiseSignIn(true, eye, FrontRoomsMapWorld.RaiseSignInSeconds);
                raiseSays = raiseOk ? "signed in by the raise from the reader's stand; " : "the raise would NOT reach the reader from the stand; ";
            }
            // Stage 2: the sign-in, then Unlock lobby door as the tools make it (the stair key is the station walk's, later in the run).
            var refusedFirst = !map.ReleaseReceptionForTools(true) && !map.ReceptionUnlocked;
            var released = map.ReleaseReceptionForTools(false) || map.ReceptionUnlocked;
            var okRelease = aimOk && raiseOk && map.ReceptionSignedIn && released && (map.HoldsKeyKind(FrontRoomsKeyKind.Stair) || refusedFirst)
                && (terminal == null || terminal.ContentKey == FrontRoomsMapWorld.TerminalSetUnlock);
            AutoStationCheck(okRelease, "reception (stage 2): " + raiseSays + "signed in at the terminal with the guard's phone in hand; Unlock lobby door "
                + (refusedFirst ? "refused without the stair key, then made by the tools' path" : "made with the stair key in hand") + " (the harness never opens its close-up): the aim read "
                + autoReceptionAim + " from " + side + ", " + reach + "; " + (terminal == null ? "NO terminal" : "content set " + terminal.ContentKey) + ", signed in "
                + map.ReceptionSignedIn + ", E1 " + (map.ReceptionUnlocked ? "unlocked" : "still LOCKED"));
            if (!map.ReceptionUnlocked) map.UnlockReceptionForTools();
            AutoReceptionGo(AutoReception.Done);
            return;
        }
        var shutBefore = map.CabinetShutNow;
        var unlocked = map.UnlockCabinetForTools();
        var ok = aimOk && unlocked && map.ReceptionSignedIn && shutBefore && map.CabinetOpenPending
            && (terminal == null || terminal.ContentKey == FrontRoomsMapWorld.TerminalSetUnlock);
        AutoStationCheck(ok, "reception: the cabinet unlocked at the terminal with the guard's phone in hand, as Unlock key cabinet would (the harness never opens its close-up): the aim read "
            + autoReceptionAim + " from " + side + ", " + reach + "; "
            + (terminal == null ? "NO terminal" : "content set " + terminal.ContentKey) + ", signed in " + map.ReceptionSignedIn + ", the cabinet "
            + (shutBefore ? "shut before" : "NOT shut before") + " and " + (map.CabinetOpenPending ? "waiting to swing open" : map.CabinetShutNow ? "still SHUT" : "open"));
        if (!map.CabinetUnlockedNow)
        {
            if (map.LoosePhoneWaiting) map.TakeLoosePhone();
            map.UnlockCabinetForTools();
        }
        AutoReceptionGo(AutoReception.KeyWalk);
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
        // Since TWO-KEYS (RG7, 12-05) the door key flies into the key panel like the stair key (home while it is the only key), so
        // the panel's state is reported, not required (the check before RG7 wanted it hidden without the stair key).
        var takeOk = map.DoorKeyTaken && map.DoorKeyHeld && announced && gone && !map.ReceptionReadPending
            && map.HoldsKeyKind(FrontRoomsKeyKind.Door) && autoReceptionAim.StartsWith("\"E  ·  TAKE KEY\"", StringComparison.Ordinal);
        AutoStationCheck(takeOk, "reception: the door key taken by Look + E: the aim read " + autoReceptionAim + "; DoorKeyTaken " + map.DoorKeyTaken + ", DoorKeyHeld " + map.DoorKeyHeld
            + ", KeyTaken (the door key) " + announced + ", the key gone " + gone + ", kind Door held " + map.HoldsKeyKind(FrontRoomsKeyKind.Door) + "; the key panel "
            + (keyHud == null ? "none" : keyHud.PanelShown ? "shown (the stair key held " + map.FloorKeyHeld + ")" : "not shown"));
        if (!map.DoorKeyHeld && !map.ReceptionUnlocked)
        {
            map.GiveKeyForTools(FrontRoomsMapWorld.DoorKeyZone);
            Log("AUTOPILOT RECEPTION · the door key given as a tool would (its take did not hold)");
        }
        // The stair key hangs beside it on the cabinet's KeySpot, beyond AutopilotStation's reach from E1's stand where this walk ends:
        // its take starts here (it steers first in AutopilotSteer; DoorWalk waits for it).
        if (autoReceptionCabinet && autoStationTake == 0 && relay != null && !relay.Released
            && map.StationAnchor(ModuleMarkerKind.KeySpot, out var stairAt, out var stairTurn, out _))
            AutoStationTakeBegin(stairAt, stairTurn);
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
            + autoReceptionUnlocks + "x, both doors unlocked (E1 " + (door != null && map.IsUnlockedForTools(door)) + ", E2 " + (map.ReceptionOneDoor ? "a wall (one door)" : other == null ? "not built" : map.IsUnlockedForTools(other).ToString())
            + "), the key left in the lock (held " + map.DoorKeyHeld + "), the leaf at " + (door != null ? AutoF(door.angle, "0") : "-") + " deg " + AutoF(after) + " s after E; the onboarding's clock from "
            + AutoF(receptionUnlockAt, "0.0") + " s");
        if (!map.ReceptionUnlocked) map.UnlockReceptionForTools();
        AutoReceptionGo(AutoReception.Done);
    }

    // A FAIL row, then what the step could not do, done as a tool would: the run never stalls in the reception.
    void AutoReceptionFail(string why)
    {
        AutoStationCheck(false, "reception: " + why);
        if (map.LoosePhoneWaiting) map.TakeLoosePhone();
        if (map.ReceptionReadPending) map.MarkReceptionPlanRead();
        if (map.KeysInCabinet && !map.CabinetUnlockedNow) map.UnlockCabinetForTools();
        map.OpenStationCabinet();
        if (map.KeysInCabinet && autoStationTake == 0 && map.StationAnchor(ModuleMarkerKind.KeySpot, out var keyAt, out _, out _)
            && Vector2.Distance(Flat(playerRoot.position), Flat(keyAt)) > AutoStationKeyReach)
            AutoStationTakeFail("the reception walk failed before the stair key's take at the cabinet");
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
        // The desk walk's legs round the counter come first (AutoReceptionLegsFor).
        if (autoReceptionLegs.Count > 0 && (autoReception == AutoReception.KeyWalk || autoReception == AutoReception.ReadWalk || autoReception == AutoReception.SignWalk
            || autoReception == AutoReception.PhoneWalk))
        {
            var leg = new Vector3(autoReceptionLegs[0].x, feet.y, autoReceptionLegs[0].z);
            if (Flat(leg - feet).magnitude > .3f)
            {
                AutoSteerAt(dt, leg, false, out local);
                return true;
            }
            autoReceptionLegs.RemoveAt(0);
            autoReceptionSince = autoPlayClock;
            return true;
        }
        switch (autoReception)
        {
            case AutoReception.PhoneWalk:
                if (!map.LoosePhonePoint(out var phoneAt))
                {
                    AutoReceptionGo(AutoReceptionAfterPhone());
                    return true;
                }
                autoReceptionStand = AutoPhoneStand(phoneAt, feet.y);
                if (AutoReceptionWalk(dt, out local)) return true;
                AutoReceptionGo(AutoReception.PhoneFace);
                return true;
            case AutoReception.SignWalk:
                if (!AutoTerminalStand(feet.y, out var signStand))
                {
                    AutoReceptionGo(AutoReception.SignFace);
                    return true;
                }
                autoReceptionStand = signStand;
                if (AutoReceptionWalk(dt, out local)) return true;
                AutoReceptionGo(AutoReception.SignFace);
                return true;
            case AutoReception.PhoneFace:
            case AutoReception.PhonePressed:
                if (map.LoosePhonePoint(out var phonePoint)) AutoReceptionLookAt(dt, phonePoint);
                return true;
            case AutoReception.SignFace:
                if (map.ReceptionTerminalPoint(out var screenPoint, out _)) AutoReceptionLookAt(dt, screenPoint);
                return true;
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

    // A stand on the visitor's side of the counter, this far from a point on it (the station's south: the visitor faces north).
    Vector3 AutoDeskStand(Vector3 point, float off, float y)
    {
        var south = map.transform.rotation * Vector3.back;
        south.y = 0f;
        var stand = new Vector3(point.x, y, point.z) + south.normalized * off;
        return stand;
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
