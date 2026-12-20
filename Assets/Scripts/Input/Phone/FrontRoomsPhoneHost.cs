using System;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Runs the player phone in a map run (交互设计, 2026-12-03; CONTRACT.md section 1): made at FrontRooms3DGame.MapRunStarted,
/// gone at MapRunEnded. Each frame, before the game reads its input (the world lock is FrontRoomsInput's, while
/// FrontRoomsPhone.LocksWorld): the raise input (TOGGLE or HOLD, A72; on touch the two strokes' direction-checked commits, A78)
/// and RUN's set-aside (A79), whether the run is live for the phone, the raise, the battery and the cradle (A68, A69), the
/// walk-away grab, and the rooms walked. The view reads the same frame.
/// The Relay's catch is heard only to put the phone down; nothing else of the Relay is read (rule 11).
/// </summary>
[DefaultExecutionOrder(-480)]
[AddComponentMenu("")]
public sealed class FrontRoomsPhoneHost : MonoBehaviour
{
    static FrontRoomsPhoneHost current;

    FrontRoomsMapWorld map;
    FrontRoomsMapHunter hunter;
    FrontRoomsPhoneView view;
    bool paused, inspecting, caught;
    bool physHeldWas;    // N30: the physical PHONE key or button was held on the last live frame (RaiseInput; A78, review F7)
    bool runHeldWas;     // A79: RUN was held, and not refused as winded, on the host's last frame (live or not)
    bool sprintHeldWas;  // 2026-12-05c: RUN itself was held on the host's last frame, winded or not (live or not)
    int floor = 1;
    bool hasLastCell;
    GridCoord lastCell;
    int lastCellFloor;
    Vector3 lastPlayerPosition;
    bool hasPlayerPosition;

    /// <summary>The player's speed on the floor, m/s (the reader opens only standing still).</summary>
    public static float PlayerSpeed { get; private set; }
    /// <summary>The player's position and yaw (degrees, 0 = north, clockwise), for the facing arrow.</summary>
    public static bool HasPlayer { get; private set; }
    public static Vector3 PlayerPosition { get; private set; }
    public static float PlayerYaw { get; private set; }
    /// <summary>The run's map (for cell positions), or null.</summary>
    public static FrontRoomsMapWorld Map => current != null ? current.map : null;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Hook()
    {
        // Enter Play Mode without a domain reload keeps static handlers: take them off before adding them.
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.Inspecting -= OnInspecting;
        FrontRooms3DGame.Inspecting += OnInspecting;
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        // The deepest record (交互设计, 2026-12-17): every run's floors count, with or without a phone in hand.
        FrontRooms3DGame.MapRunStarted -= RecordRunStarted;
        FrontRooms3DGame.MapRunStarted += RecordRunStarted;
        FrontRooms3DGame.FloorChanged -= RecordFloor;
        FrontRooms3DGame.FloorChanged += RecordFloor;
    }

    // A run starts on LEVEL 0 (floor 1); FloorChanged then names each floor below it (2 = LEVEL B1 ...).
    static void RecordRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter hunter)
    {
        FrontRoomsRecord.BeginRun();
        FrontRoomsRecord.Reach(1);
    }

    static void RecordFloor(FrontRoomsMapWorld map, FrontRoomsMapHunter hunter, int floor) => FrontRoomsRecord.Reach(floor);

    static bool CommandLineOff()
    {
        try
        {
            var args = Environment.GetCommandLineArgs();
            for (var i = 0; i < args.Length; i++)
                if (string.Equals(args[i], "-phoneOff", StringComparison.OrdinalIgnoreCase)) return true;
        }
        catch (Exception) { }
        return false;
    }

    /// <summary>Map runs get the phone: FrontRoomsPhone.Enabled and no -phoneOff (what OnRunStarted asks). The game lays the
    /// reception's guard's phone only when this is true (关卡设计, 2026-12-09).</summary>
    public static bool WillRun => FrontRoomsPhone.Enabled && !CommandLineOff();

    static void OnRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter hunter)
    {
        OnRunEnded();
        if (!WillRun) return;
        // Red 2026-12-09 (关卡设计, MAP_GENERATION.md "Reception gate"): floor 1's reception hands the phone out at its terminal.
        // While the game holds the issue the run has no phone (FrontRoomsPhone.Active false, as with -phoneOff); the take from the
        // cradle releases it and the host is made then, with this run's map and Relay.
        if (FrontRoomsPhoneLink.IssueHeld)
        {
            waitingMap = map;
            waitingHunter = hunter;
            FrontRoomsPhoneLink.IssueReleased -= OnIssueReleased;
            FrontRoomsPhoneLink.IssueReleased += OnIssueReleased;
            return;
        }
        MakeHost(map, hunter);
    }

    static FrontRoomsMapWorld waitingMap;
    static FrontRoomsMapHunter waitingHunter;

    static void OnIssueReleased()
    {
        FrontRoomsPhoneLink.IssueReleased -= OnIssueReleased;
        var map = waitingMap;
        var hunter = waitingHunter;
        waitingMap = null;
        waitingHunter = null;
        if (map == null || current != null) return;
        MakeHost(map, hunter);
    }

    static void MakeHost(FrontRoomsMapWorld map, FrontRoomsMapHunter hunter)
    {
        var go = new GameObject("FrontRooms Phone");
        current = go.AddComponent<FrontRoomsPhoneHost>();
        current.Begin(map, hunter);
    }

    static void OnRunEnded()
    {
        // A run that ends with the phone still in its cradle: nothing waits for the issue any more.
        FrontRoomsPhoneLink.IssueReleased -= OnIssueReleased;
        waitingMap = null;
        waitingHunter = null;
        if (current == null)
        {
            FrontRoomsPhone.EndRun();
            return;
        }
        var host = current;
        current = null;
        host.Finish();
        if (host != null) Destroy(host.gameObject);
    }

    static void OnPaused(bool on)
    {
        if (on) FrontRoomsPhoneHints.SaveIfPending();   // N30: the learned flags at the next pause or menu (08:52)
        if (current == null) return;
        current.paused = on;
        // HOLD after the settings page: the phone is down unless the input is held (设置菜单 IA section 8).
        if (on) FrontRoomsPhone.RaisedByCall = false;
    }

    static void OnInspecting(bool on) { if (current != null) current.inspecting = on; }

    static void OnFloorChanged(FrontRoomsMapWorld map, FrontRoomsMapHunter hunter, int floor)
    {
        if (current == null) return;
        current.floor = floor;
        current.hasLastCell = false;
        current.hasPlayerPosition = false;
        FrontRoomsPhone.Records.CurrentFloor = floor;
        if (current.view != null) current.view.FloorChanged(floor);
    }

    void Begin(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        map = world;
        hunter = relay;
        floor = 1;
        paused = inspecting = caught = physHeldWas = false;
        // A79 for a host made mid-run (the reception's take, OnIssueReleased): a RUN already held in this frame is not a press, so a
        // raise in the same frame (the first take's RaiseOnMap) waits for RUN's next press, as with a host made at the run's start.
        var held = FrontRoomsInput.RawFrame();
        sprintHeldWas = held.SprintHeld;
        runHeldWas = held.SprintHeld && !FrontRooms3DGame.PlayerWinded;
        FrontRoomsPhone.BeginRun();
        FrontRoomsPhone.Records.CurrentFloor = floor;
        // Only to put the phone down at the end (rule 11).
        if (hunter != null) hunter.Caught += OnCaught;
        view = gameObject.AddComponent<FrontRoomsPhoneView>();
        view.Begin();
        gameObject.AddComponent<FrontRoomsPhoneHints>();   // N30: the key hints beside the phone (their LateUpdate after the view's)
    }

    void Finish()
    {
        if (hunter != null) hunter.Caught -= OnCaught;
        hunter = null;
        if (view != null) view.Finish();
        FrontRoomsPhone.EndRun();
        HasPlayer = false;
        PlayerSpeed = 0f;
        FrontRoomsPhoneHints.SaveIfPending();   // N30: a run's learned flags, before whatever comes next
    }

    // N30: the learned flags reach the disk when the app is put away (iOS may end it there), as X2's do.
    void OnApplicationPause(bool pausing)
    {
        if (pausing) FrontRoomsPhoneHints.SaveIfPending();
    }

    void OnDestroy()
    {
        if (current == this)
        {
            current = null;
            Finish();
        }
    }

    void OnCaught()
    {
        caught = true;
        FrontRoomsPhone.Live = false;
        // The run ends: the phone comes down and out of any cradle (it is never left behind).
        FrontRoomsPhone.Lower();
        FrontRoomsPhone.Undock(false);
    }

    void Update()
    {
        if (!FrontRoomsPhone.Active) return;
        FrontRoomsPhoneHints.ClearUsed();   // N30: this frame's key uses start empty (RaiseInput, then the view's TickInput)
        TrackPlayer();
        var live = !paused && !inspecting && !caught && !FrontRoomsInput.SuspendGameplay && !FrontRooms3DGame.InspectingNow;
        FrontRoomsPhone.Live = live;
        var raw = FrontRoomsInput.RawFrame();
        // A79: RUN is pressed this frame only after a frame without it, live or not, so a run held through a pause, a close-up
        // or the raise waits for its next press. Winded the run is refused, so a RUN held through the winded beat counts as its
        // press when breath is back (as a touch thumb still past the run line runs again then).
        var run = raw.SprintHeld && !FrontRooms3DGame.PlayerWinded;
        var runPressed = run && !runHeldWas;
        runHeldWas = run;
        // 系统设计's ruling 2026-12-05c (A79): winded, RUN's press still puts the raised phone away, and no run starts: "RUN puts
        // the phone away" has no exception, and a winded player who sees the Relay is not left at the raised slow walk. The press
        // is RUN's own (a frame with it after one without), so a RUN held into the raise while winded still waits; the run stays
        // refused by the game's sprint rule (FrontRooms3DGame.UpdateMapPlay: sprinting needs !winded), so the player walks at the
        // normal walk until breath allows a run. On touch a winded run-line crossing or RUN tap with the phone up is that press
        // for its frame alone (FrontRoomsTouchControls).
        var sprintHeld = raw.SprintHeld;
        var windedPressed = sprintHeld && !sprintHeldWas && FrontRooms3DGame.PlayerWinded && FrontRoomsPhone.Raised;
        sprintHeldWas = sprintHeld;
        // I1: 游戏视觉's hold on the raise input (their take shot of the guard's phone), asked before the input acts.
        if (live) RaiseInput(raw, runPressed || windedPressed, FrontRoomsPhone.RaiseInputHeld);
        FrontRoomsPhone.TickPose();
        // The drawn lift for this frame, before 游戏视觉's body reads it in its own Update (review 12-04: it read the last frame's).
        if (view != null) view.TickLift();
        if (view != null) view.TickInput(raw, live);
        // World seconds: nothing drains or charges while the world stops (paused, a close-up, the reader's hold).
        FrontRoomsPhone.TickBattery(live ? Time.deltaTime : 0f);
        if (FrontRoomsPhone.Docked) FrontRoomsPhoneView.UpdateDockedScreen();
        if (live) WalkAway();
        if (live) TrackRooms();
    }

    void RaiseInput(FrontRoomsInput.FrameSnapshot raw, bool runPressed, bool inputHeld)
    {
        // N30 from the physical frame only (A78, review F7; GESTURE_SPEC 7; 08:52 "Never in touch mode"): the input mode is no
        // proof (a finger on the phone or in the band keeps a pad's mode) and the frame's hold is merged (the touch thumb OR-ed
        // with the key's), so only the devices' own frame (FrontRoomsInput.PhysicalFrame, read once a frame) marks the PHONE
        // hint: TOGGLE's press of a key or a button, or HOLD's release of one held on the host's last live frame (or pressed and
        // released inside this one); never a touch commit, also with a pad in hand. Not the drop after a pause (OnPaused clears
        // RaisedByCall) or after TOGGLE was switched to HOLD there.
        var phys = FrontRoomsInput.PhysicalFrame();
        var keyActed = physHeldWas || phys.PhoneDown;
        physHeldWas = phys.PhoneHeld;
        // A79 (Red 2026-12-04 23:55, "方案3，不自动拿回"): RUN while raised is the set-aside. The phone goes down as the raise
        // input puts it down, here, before the game reads this frame, so the rules switch at the press and the run reaches the
        // world in this frame (nothing locks it); nothing brings the phone back. Every RUN arrives as the frame's SprintHeld:
        // the run key, a pad's run, the touch run line and RUN button. The reader shuts with it (Lower). In HOLD the phone stays
        // down while the input stays held; the release does nothing, the next press raises it. Not a use of the PHONE hint.
        // Winded the same, with no run (系统设计 2026-12-05c; Update's windedPressed).
        if (runPressed && FrontRoomsPhone.Raised)
        {
            FrontRoomsPhone.Lower();
            return;
        }
        // I1 (游戏视觉's ask, 2026-12-11 04:4x): while FrontRoomsPhone.RaiseInputHold says so (their take shot of the guard's phone,
        // from E-down to the landing), every press and touch commit of the raise input is dropped, never queued: TOGGLE and HOLD act
        // on presses only, so a press held through it waits for its next press. RUN's set-aside above and a raise or lower from code
        // are not affected; the touch layer starts no bring-back meanwhile (FrontRoomsTouchControls.BandLive).
        if (inputHeld) return;
        if (FrontRoomsPhoneSettings.HoldToRaise)
        {
            // HOLD: up while held; release lowers at once (also mid-raise), but never closes an open reader: BACK does, then
            // the phone follows the input. A press while docked grabs it and raises it. A raise from code (RaiseOnMap) stays
            // up until the input's next press, which hands the phone back to the hold. On touch (A78, GESTURE_SPEC 7) the hold is
            // the thumb that brought the phone in: its drag's crossing of the commit point is the raise (PhoneRaiseDown; docked,
            // the timed raise's PhoneDown), its lift the release; a set-aside stroke (PhoneLowerDown) lowers at once, closing an
            // open reader (rule i) and ending a raise from code.
            var raise = raw.PhoneDown || raw.PhoneRaiseDown;
            if (raise) FrontRoomsPhone.RaisedByCall = false;
            if (raw.PhoneLowerDown && FrontRoomsPhone.Raised)
            {
                FrontRoomsPhone.RaisedByCall = false;
                FrontRoomsPhone.Lower();
            }
            else if (raise && raw.PhoneHeld && !FrontRoomsPhone.Raised)
            {
                RaiseByInput();
                // TW3: a raise by a key's or a button's own hold teaches the way back, never a finger
                if (phys.PhoneDown && FrontRoomsPhone.Raised) FrontRoomsPhoneHints.RaisedByOwnInput(FrontRoomsInput.PadInUse);
            }
            else if (!raw.PhoneHeld && FrontRoomsPhone.Raised && !FrontRoomsPhone.ReaderOpen && !FrontRoomsPhone.RaisedByCall)
            {
                FrontRoomsPhone.Lower();
                // N30: the key or the button put it away (its release), never a finger
                if (keyActed) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Phone, FrontRoomsInput.PadInUse);
            }
            return;
        }
        // TOGGLE: a key's or a button's press toggles, and so do PH3's chip, the close-up band and the docked bring-back (the
        // frame's PhoneDown). A touch commit is direction-checked (A78, GESTURE_SPEC 7; review F6): a set-aside lowers only while
        // raised, a bring-back raises only while down, so it never toggles the wrong way. A key pressed in a touch commit's frame
        // wins (the touch layer drops that frame's intents: GESTURE_SPEC 4.5).
        if (raw.PhoneDown)
        {
            if (FrontRoomsPhone.Raised)
            {
                FrontRoomsPhone.Lower();
                // N30: the input put it away: a key or a button, never a finger
                if (phys.PhoneDown) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Phone, FrontRoomsInput.PadInUse);
            }
            else
            {
                FrontRoomsPhone.Raise();
                // TW3: a raise by a key's or a button's own press teaches the way back (never a finger, PH3's chip or the band)
                if (phys.PhoneDown && FrontRoomsPhone.Raised) FrontRoomsPhoneHints.RaisedByOwnInput(FrontRoomsInput.PadInUse);
            }
            return;
        }
        if (raw.PhoneLowerDown)
        {
            if (FrontRoomsPhone.Raised) FrontRoomsPhone.Lower();
        }
        else if (raw.PhoneRaiseDown && !FrontRoomsPhone.Raised) RaiseByInput();
    }

    // A78: a raise by the input: from where a touch commit left the phone (RaiseFrom: on the aside axis 游戏视觉's IN continues from
    // the release's Lift and speed, GESTURE_SPEC 5.3), else a key's (Raise: their key curve from rest, or the interruption rule).
    static void RaiseByInput()
    {
        if (FrontRoomsPhone.DriveCommittedThisFrame) FrontRoomsPhone.RaiseFrom(FrontRoomsPhone.Lift);
        else FrontRoomsPhone.Raise();
    }

    void TrackPlayer()
    {
        var player = map != null ? map.Player : null;
        if (player == null)
        {
            HasPlayer = false;
            PlayerSpeed = 0f;
            return;
        }
        var p = player.position;
        var dt = Time.deltaTime;
        if (hasPlayerPosition && dt > 0f)
        {
            var d = p - lastPlayerPosition;
            d.y = 0f;
            PlayerSpeed = d.magnitude / dt;
        }
        else if (!hasPlayerPosition) PlayerSpeed = 0f;
        lastPlayerPosition = p;
        hasPlayerPosition = true;
        HasPlayer = true;
        PlayerPosition = p;
        var forward = player.forward;
        var cam = Camera.main;
        if (cam != null && cam.transform.IsChildOf(player)) forward = cam.transform.forward;
        forward.y = 0f;
        if (forward.sqrMagnitude > .0001f)
        {
            // The map is north up in the map's own frame: turn the facing into it.
            var local = map != null ? map.transform.InverseTransformDirection(forward) : forward;
            PlayerYaw = Mathf.Atan2(local.x, local.z) * Mathf.Rad2Deg;
        }
    }

    void WalkAway()
    {
        if (!FrontRoomsPhone.Docked || !HasPlayer) return;
        var d = PlayerPosition - FrontRoomsPhone.DockPoint;
        d.y = 0f;
        if (d.magnitude > FrontRoomsPhone.WalkAwayMeters) FrontRoomsPhone.Undock(true);
    }

    /// <summary>The phone's own room tracking until a host names rooms (FrontRoomsPhoneRecords.EnterRoom): the cell the player
    /// stands on, its four edges as built, its room being its zone (the fiction's ceiling sensors, room level only).</summary>
    void TrackRooms()
    {
        var records = FrontRoomsPhone.Records;
        if (!records.AutoRooms || map == null || !HasPlayer || map.Cache == null) return;
        GridCoord cell;
        try { cell = map.CellOf(PlayerPosition); }
        catch (Exception) { return; }
        if (hasLastCell && cell == lastCell && lastCellFloor == floor) return;
        try
        {
            var zone = map.ZoneOf(cell);
            var c = new FrontRoomsPhoneCell(cell, zone.id,
                map.EffectiveEdge(cell, new GridCoord(cell.x + 1, cell.y)),
                map.EffectiveEdge(cell, new GridCoord(cell.x, cell.y + 1)),
                map.EffectiveEdge(new GridCoord(cell.x - 1, cell.y), cell),
                map.EffectiveEdge(new GridCoord(cell.x, cell.y - 1), cell));
            records.WalkCell(floor, c, ZoneWord(zone));
            hasLastCell = true;
            lastCell = cell;
            lastCellFloor = floor;
        }
        catch (Exception)
        {
            // A cell whose chunk is not generated yet: tried again next frame.
        }
    }

    // 叙事设计's signed room words (97 section 3.1), kept as English keys: the view draws them through the language tables.
    static string ZoneWord(ZoneInfo zone)
    {
        switch (zone.theme)
        {
            case ZoneTheme.Office: return "OFFICE";
            case ZoneTheme.PoolClub:
            case ZoneTheme.PoolLevel:
            case ZoneTheme.PoolDark: return "POOL";
        }
        return zone.height == ZoneHeight.Tall ? "HALL" : "ROOM";
    }
}
