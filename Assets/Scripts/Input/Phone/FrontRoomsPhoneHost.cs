using System;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Runs the player phone in a map run (交互设计, 2026-12-03; CONTRACT.md section 1): made at FrontRooms3DGame.MapRunStarted,
/// gone at MapRunEnded. Each frame, before the game reads its input (the world lock is FrontRoomsInput's, while
/// FrontRoomsPhone.LocksWorld): the raise input (TOGGLE or HOLD, A72) and RUN's set-aside (A79), whether the run is live for
/// the phone, the raise, the battery and the cradle (A68, A69), the walk-away grab, and the rooms walked. The view reads the
/// same frame.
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
    bool phoneHeldWas;   // N30: the PHONE input was held on the last live frame (RaiseInput)
    bool runHeldWas;     // A79: RUN was held, and not refused as winded, on the host's last frame (live or not)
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
    }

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

    static void OnRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter hunter)
    {
        OnRunEnded();
        if (!FrontRoomsPhone.Enabled || CommandLineOff()) return;
        var go = new GameObject("FrontRooms Phone");
        current = go.AddComponent<FrontRoomsPhoneHost>();
        current.Begin(map, hunter);
    }

    static void OnRunEnded()
    {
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
        paused = inspecting = caught = phoneHeldWas = runHeldWas = false;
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
        // or the raise waits for its next press. Winded the run is refused, so RUN presses nothing until breath is back (then a
        // RUN still held is a press, as a touch thumb still past the run line runs again then).
        var run = raw.SprintHeld && !FrontRooms3DGame.PlayerWinded;
        var runPressed = run && !runHeldWas;
        runHeldWas = run;
        if (live) RaiseInput(raw, runPressed);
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

    void RaiseInput(FrontRoomsInput.FrameSnapshot raw, bool runPressed)
    {
        // N30: the touch PHONE button arrives here as PhoneDown and PhoneHeld; a finger is no key (08:52 "Never in touch mode").
        var touch = FrontRoomsHandheld.Active && FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Touch;
        // N30: HOLD's put-away counts only a release the host saw while live, or a press and release inside this frame: not
        // the drop after a pause (OnPaused clears RaisedByCall) or after TOGGLE was switched to HOLD there.
        var keyActed = phoneHeldWas || raw.PhoneDown;
        phoneHeldWas = raw.PhoneHeld;
        // A79 (Red 2026-12-04 23:55, "方案3，不自动拿回"): RUN while raised is the set-aside. The phone goes down as the raise
        // input puts it down, here, before the game reads this frame, so the rules switch at the press and the run reaches the
        // world in this frame (nothing locks it); nothing brings the phone back. Every RUN arrives as the frame's SprintHeld:
        // the run key, a pad's run, the touch run line and RUN button. The reader shuts with it (Lower). In HOLD the phone stays
        // down while the input stays held; the release does nothing, the next press raises it. Not a use of the PHONE hint.
        if (runPressed && FrontRoomsPhone.Raised)
        {
            FrontRoomsPhone.Lower();
            return;
        }
        if (FrontRoomsPhoneSettings.HoldToRaise)
        {
            // HOLD: up while held; release lowers at once (also mid-raise), but never closes an open reader: BACK does, then
            // the phone follows the input. A press while docked grabs it and raises it. A raise from code (RaiseOnMap) stays
            // up until the input's next press, which hands the phone back to the hold.
            if (raw.PhoneDown) FrontRoomsPhone.RaisedByCall = false;
            if (raw.PhoneDown && raw.PhoneHeld && !FrontRoomsPhone.Raised) FrontRoomsPhone.Raise();
            else if (!raw.PhoneHeld && FrontRoomsPhone.Raised && !FrontRoomsPhone.ReaderOpen && !FrontRoomsPhone.RaisedByCall)
            {
                FrontRoomsPhone.Lower();
                // N30: the input put it away: its release (keyActed), never a finger's (touch)
                if (keyActed && !touch) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Phone, FrontRoomsInput.PadInUse);
            }
            return;
        }
        if (!raw.PhoneDown) return;
        if (FrontRoomsPhone.Raised)
        {
            FrontRoomsPhone.Lower();
            if (!touch) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Phone, FrontRoomsInput.PadInUse);   // N30: the input put it away
        }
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
