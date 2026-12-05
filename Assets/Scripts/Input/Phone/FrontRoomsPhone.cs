using System;
using UnityEngine;

/// <summary>
/// The player phone's core (交互设计, 2026-12-03): its state, battery, dock and events, the surface every other line reads
/// (Documentation/research/interaction/phone/CONTRACT.md). The design is 系统设计's spec player_phone.md (Red 2026-12-03,
/// "全部按推荐", A64-A73). FrontRoomsPhoneHost runs it in a map run; FrontRoomsPhoneView draws it.
///
/// Rule 11, widened by A69, A70, A72 and A73: nothing here reads, shows or varies with the Relay. The Relay's catch is heard
/// only to put the phone down when the run ends.
/// </summary>
public static class FrontRoomsPhone
{
    /// <summary>Lowered (in the pocket), being raised (0.35 s), up, or in the cradle at an outlet.</summary>
    public enum Pose { Away, Raising, Up, Docked }

    // ------------------------------------------------------------------ start values (spec section 12)
    /// <summary>Raised seconds a full charge lasts (A69: 3-5 min).</summary>
    public const float FullSeconds = 240f;
    public const int SegmentCount = 8;
    /// <summary>The warning: entering the last segment.</summary>
    public const float WarningAt = 1f / SegmentCount;
    public const float RaiseSeconds = .35f;
    /// <summary>The drawn phone drops in this long; control is the player's the same frame (A72: lowering is instant).</summary>
    public const float LowerDrawSeconds = .15f;
    /// <summary>A lower's screen goes dark in this long from the press, before the phone moves (A79; 系统设计's ruling 12-04:
    /// dark at the press over 0.10 s, then the move, the rules at the press; Red 23:43 "先关上再收起来（屏幕熄灭，整个手机再缩回去）").
    /// 游戏视觉's body runs the off curve on LowerStarted; FrontRoomsPhoneView holds the drawn lift this long first, only while
    /// that body runs it.</summary>
    public const float ScreenOffSeconds = .1f;
    /// <summary>The screen reads from this far into the raise (about 0.25 s).</summary>
    public const float ReadableLift = .72f;
    public const float FastChargeTo = .75f;
    public const float FastChargeSeconds = 18f;
    public const float SlowChargeSeconds = 60f;
    /// <summary>USE's reach (FrontRooms3DGame.Reach 2.4 m) and 0.3 m: walking further from the dock grabs the phone.</summary>
    public const float WalkAwayMeters = 2.7f;
    /// <summary>A phone event waits this long for a raise, then lapses.</summary>
    public const float EventWaitSeconds = 20f;
    /// <summary>The last raised seconds, in which LOW BATTERY reads RECHARGE (教程设计 40 PH4 c).</summary>
    public const float RechargeWordSeconds = 5f;
    /// <summary>SegmentsShown's step while charging (教程设计 40 PH4 b). The docked screen's rising bar keeps its own 0.4 s
    /// steps (FrontRoomsPhoneView.DockedScreen).</summary>
    public const float ChargeStepSeconds = .3f;

    // ------------------------------------------------------------------ switches for hosts and tests
    /// <summary>Whether map runs have the phone. Off until 关卡设计's FrontRoomsPhoneBinding turns it on (its Bind, before the
    /// scene loads): a phone that cannot be charged, filed or stored to would drain to dead with nothing to show (review 12-03).
    /// False before a run starts: that run has no phone (tests; desktop <c>-phoneOff</c> wins over it).</summary>
    public static bool Enabled;
    /// <summary>The charge a run starts with: 0.4375, 105 raised seconds, three and a half segments (A75, 关卡设计 12-03).
    /// Set it before the run starts.</summary>
    public static float StartCharge01 = .4375f;
    /// <summary>关卡设计 sets this once its own reading pause holds the world while <see cref="ReaderOpen"/>; until then the phone
    /// holds it itself with Time.timeScale 0, as a careful-reading close-up does (A67).</summary>
    public static bool HostHoldsWorld;
    /// <summary>关卡设计's gate for the reader (FrontRoomsPhoneLink.ReaderMayOpen: a map run in play, no shot or climb, under
    /// 0.25 m/s for 0.15 s). Null: the phone's own check (no move input, under 0.35 m/s). Asked when a memo or page opens;
    /// false shows STAND STILL TO READ.</summary>
    public static Func<bool> ReaderMayOpen;
    /// <summary>关卡设计's bridge (SetRoomDark, 12-03): the room the phone is in is dark by its lamps' modes (the player's room,
    /// or the dock's while docked). Sent at every room entry, dock and undock, and within a second of a mode change. One value
    /// for the phone, for 平面视觉 · 信息设计's looks A and B (PHONE_SCREEN_SPEC.md section 2.2): PHONE SCREEN's AUTO follows it
    /// (<see cref="ScreenDark"/>). False after a run ends; not cleared at a run's start, so a first entry sent before the host
    /// begins holds.</summary>
    public static bool RoomDark;
    /// <summary>The screen shows look B (lit dots on black): PHONE SCREEN DARK, or AUTO in a room dark by its lamps
    /// (<see cref="RoomDark"/>, the dock room's while docked); LIGHT keeps look A (设置菜单 IA section 8.2, 12-04). 游戏视觉's
    /// body and cradle take the look from this; RoomDark stays the level line's input.</summary>
    public static bool ScreenDark => FrontRoomsPhoneSettings.Screen == FrontRoomsPhoneScreenLook.Dark
        || (FrontRoomsPhoneSettings.Screen == FrontRoomsPhoneScreenLook.Auto && RoomDark);

    /// <summary>This build has the phone (设置菜单 hides its rows when false).</summary>
    public static bool Exists => true;
    /// <summary>The raise key's name for RAISE PHONE's words.</summary>
    public static string KeyName => FrontRoomsInput.KeyName("<Keyboard>/tab");
    /// <summary>The pad's raise button's name, in the pad's family.</summary>
    public static string PadName => FrontRoomsInput.PadName(FrontRoomsInput.PadButton.RightShoulder);

    // ------------------------------------------------------------------ state (read only)
    /// <summary>A map run with the phone is on.</summary>
    public static bool Active { get; private set; }
    public static Pose Current { get; private set; }
    /// <summary>Hands on the phone: the slow walk only, no USE in the world; RUN puts it away (A79, FrontRoomsPhoneHost).</summary>
    public static bool Raised => Current == Pose.Raising || Current == Pose.Up;
    /// <summary>0..1, the drawn pose: rises over 0.35 s, falls in 0.15 s (after ScreenOffSeconds held while 游戏视觉's body
    /// darkens the screen, A79).</summary>
    public static float Lift { get; internal set; }
    public static bool Docked => Current == Pose.Docked;
    public static bool HasCharger { get; private set; }
    public static float Charge01 { get; private set; }
    public static bool Dead => Active && Charge01 <= 0f;
    /// <summary>Lit segments, 0..8.</summary>
    public static int Segments => SegmentsOf(Charge01);
    public static float SecondsLeft => Charge01 * FullSeconds;
    public static bool Charging => Docked && Charge01 < 1f;
    /// <summary>A document is open full-screen: the world is held.</summary>
    public static bool ReaderOpen { get; private set; }
    /// <summary>The run is live for the phone: a map run, not paused, not in a close-up, not caught.</summary>
    public static bool Live { get; internal set; }
    public static Vector3 DockPoint { get; private set; }
    public static Vector3 DockNormal { get; private set; }
    /// <summary>Where the raised phone's screen draws, screen pixels, bottom-left origin, at Lift 1.</summary>
    public static Rect ScreenRect { get; internal set; }
    /// <summary>Where the raised phone's whole visible body draws, screen pixels, bottom-left origin, at Lift 1.</summary>
    public static Rect BodyRect { get; internal set; }
    /// <summary>The screen the phone shows.</summary>
    public static FrontRoomsPhonePage Showing { get; private set; }
    /// <summary>The desktop pointer is out (the right mouse button held): the view stops turning.</summary>
    public static bool PointerActive { get; internal set; }
    /// <summary>A BACK is offered on the phone (the reader is open, or a stamp is picked): touch shows BACK in USE's place.</summary>
    public static bool BackOffered { get; internal set; }

    /// <summary>LOW BATTERY stands on the status line: from LowWarning until the phone is docked (教程设计 40 PH4 a), and again
    /// when it leaves the cradle still in the last segment (a dock too short to fill it; 教程设计 12-03).</summary>
    public static bool LowBatteryShown { get; private set; }
    /// <summary>The status line's warning word reads RECHARGE: raised, not dead, in the last five raised seconds.</summary>
    public static bool RechargeShown => Active && Raised && !Dead && SecondsLeft <= RechargeWordSeconds;
    /// <summary>A raise from code (RaiseOnMap) holds the phone up in HOLD as in TOGGLE, until the raise input's next press.</summary>
    internal static bool RaisedByCall;

    /// <summary>The segments lit by the docked screen as it was before the grid (教程设计 40 PH4 b): the stored ones, and while
    /// charging one more every ChargeStepSeconds from there to the top, then again; the stored ones only with MotionOff.
    /// Nothing in the view reads it now: FrontRoomsPhoneView.DockedScreen draws the stored bars solid and the next one rising
    /// from its bottom in 4 steps of 0.4 s (a steady outline with MotionOff; N10), all eight when full. Kept for a host that
    /// still reads it.</summary>
    public static int SegmentsShown
    {
        get
        {
            var stored = Segments;
            if (!Active || !Docked || !Charging || FrontRoomsPhoneSettings.MotionOff) return stored;
            var free = SegmentCount - stored;
            if (free <= 0) return stored;
            return stored + Mathf.FloorToInt(Time.time / ChargeStepSeconds) % (free + 1);
        }
    }

    /// <summary>The input layer's world lock: while true the world reads the slow walk, no run, no USE, no close-up keys. A RUN
    /// press never meets it: the host puts the phone away at the press first (A79).</summary>
    public static bool LocksWorld => Active && (Raised || ReaderOpen);
    /// <summary>The dock prompt may show on an aimed outlet: the set taken, the phone lowered, not docked, the run live.</summary>
    public static bool CanDock => Active && HasCharger && Current == Pose.Away && Live;

    /// <summary>The phone's memory (kept at zero charge; cleared each run).</summary>
    public static readonly FrontRoomsPhoneRecords Records = new FrontRoomsPhoneRecords();

    // ------------------------------------------------------------------ events (game code only posts audio events; A70)
    public static event Action RaiseStarted;
    /// <summary>A lower begins: posted once at the press of every lower (the raise input in TOGGLE or HOLD, a pad, RUN per A79, a
    /// lower from code), in the frame the rules switch, just before Lowered. 游戏视觉's body runs the screen's 0.10 s off curve
    /// on it (ScreenOffSeconds; 系统设计's ruling 12-04, Red 23:43 "先关上再收起来").</summary>
    public static event Action LowerStarted;
    public static event Action Lowered;
    public static event Action<int> SegmentLost;
    public static event Action LowWarning;
    public static event Action Died;
    /// <summary>Cradle in, phone in: point (the receptacle's face) and normal (out of the wall).</summary>
    public static event Action<Vector3, Vector3> DockedAt;
    /// <summary>The phone left the cradle: true when the player walked away from it.</summary>
    public static event Action<bool> Undocked;
    public static event Action ChargeFull;
    public static event Action<bool> ReaderChanged;
    public static event Action<FrontRoomsPhonePage> ScreenChanged;
    public static event Action ChargerGiven;
    public static event Action<int> PlanStored;
    public static event Action<string> Filed;

    static float raiseStartedAt;
    /// <summary>The last lower's press in unscaled time (LowerStarted's frame): the view's screen-off hold counts from it, also
    /// for the catch's lower, which comes after the view's tick in its frame (A79).</summary>
    internal static float LowerStartedAt { get; private set; }
    static int lastSegments;
    static bool timeHeld;
    static float timeScaleBefore = 1f;

    static FrontRoomsPhone()
    {
        Records.PlanStoredHook = floor => { if (PlanStored != null) PlanStored(floor); };
        Records.FiledHook = id => { if (Filed != null) Filed(id); };
    }

    public static int SegmentsOf(float charge01) => Mathf.Clamp(Mathf.CeilToInt(charge01 * SegmentCount - .0001f), 0, SegmentCount);

    // ------------------------------------------------------------------ calls the hosts make (CONTRACT section 4)

    /// <summary>The charging set was taken (a pick-up, so the phone is lowered then).</summary>
    public static void GiveCharger()
    {
        if (HasCharger) return;
        HasCharger = true;
        if (ChargerGiven != null) ChargerGiven();
    }

    /// <summary>USE on an aimed outlet: the cradle plugs in and the phone drops in. False when it cannot dock now.</summary>
    public static bool Dock(Vector3 point, Vector3 normal)
    {
        if (!CanDock) return false;
        Current = Pose.Docked;
        Lift = 0f;
        DockPoint = point;
        DockNormal = normal.sqrMagnitude > .0001f ? normal.normalized : Vector3.forward;
        LowBatteryShown = false;
        // The note condition "dock" is 关卡设计's to post, in its OnPhoneDocked (教程设计 12-03: one owner for every condition).
        if (DockedAt != null) DockedAt(DockPoint, DockNormal);
        return true;
    }

    /// <summary>USE on the docked phone (TAKE PHONE): phone and cradle back at once, the partial charge kept.</summary>
    public static bool Grab() => Undock(false);

    /// <summary>A raise from code (教程设计 40 PH3: the PHONE chip of a stored plan's close-up). Raises the phone, out of the
    /// cradle when docked, on the Map at <paramref name="floor"/>, and posts ScreenChanged(Map) even when the Map was showing.
    /// Call it as the close-up shuts. In HOLD it stays up until the raise input is pressed again.</summary>
    public static void RaiseOnMap(int floor)
    {
        if (!Active) return;
        if (ReaderOpen) SetReader(false);
        if (!Raised) Raise();
        RaisedByCall = true;
        var was = Showing;
        // The view's page change posts ScreenChanged itself; the Map already showing is posted here.
        FrontRoomsPhoneView.ShowMapFloor(floor);
        if (Showing != FrontRoomsPhonePage.Map) SetShowing(FrontRoomsPhonePage.Map);
        else if (was == FrontRoomsPhonePage.Map && ScreenChanged != null) ScreenChanged(FrontRoomsPhonePage.Map);
    }

    /// <summary>叙事设计's phone event (A73, 97 section 6): DateWrong while the phone is up, PlanGarbled while the Map shows,
    /// ForeignNote while Notes shows; never with a document open or the screen dead. Waits up to 20 s, then lapses; a run's
    /// end drops it. Only while a run has the phone. DateWrong's <paramref name="text"/> is the date as MM-DD-YY (the station
    /// paper's stamp); a time after a space ("12-03-90 2:00 AM") is allowed but is the first thing to go where the status line
    /// is short, and on handhelds it always is.</summary>
    public static void PlayEvent(FrontRoomsPhoneEvent e, float seconds, string text)
    {
        if (!Active) return;
        FrontRoomsPhoneView.QueueEvent(e, seconds, text);
    }

    // ------------------------------------------------------------------ the host's side (FrontRoomsPhoneHost)

    internal static void BeginRun()
    {
        Records.Clear();
        Active = true;
        Current = Pose.Away;
        Lift = 0f;
        HasCharger = false;
        Charge01 = Mathf.Clamp01(StartCharge01);
        lastSegments = Segments;
        LowBatteryShown = false;
        RaisedByCall = false;
        ReaderOpen = false;
        Live = false;
        PointerActive = false;
        BackOffered = false;
        Showing = FrontRoomsPhonePage.Map;
        FrontRoomsPhoneView.ClearEvents();
        ReleaseTime();
    }

    internal static void EndRun()
    {
        if (!Active) return;
        if (ReaderOpen) SetReader(false);
        if (Docked) Undock(false);
        if (Raised) Lower();
        Active = false;
        Live = false;
        PointerActive = false;
        BackOffered = false;
        LowBatteryShown = false;
        RaisedByCall = false;
        RoomDark = false;
        // The view dies in the same teardown, so its drop never finishes: the hand is down between runs.
        Lift = 0f;
        FrontRoomsPhoneView.ClearEvents();
        ReleaseTime();
        Records.Clear();
    }

    internal static void Raise()
    {
        if (!Active || Raised) return;
        if (Docked) Undock(false);
        Current = Pose.Raising;
        raiseStartedAt = Time.unscaledTime;
        FrontRoomsPhoneView.RaiseBegins();
        if (RaiseStarted != null) RaiseStarted();
    }

    /// <summary>Instant for control (A72): the player is free this frame; the view draws the drop (A79: the screen dark first
    /// under 游戏视觉's body, then the drop).</summary>
    internal static void Lower()
    {
        if (!Raised) return;
        if (ReaderOpen) SetReader(false);
        Current = Pose.Away;
        PointerActive = false;
        BackOffered = false;
        RaisedByCall = false;
        LowerStartedAt = Time.unscaledTime;
        if (LowerStarted != null) LowerStarted();
        if (Lowered != null) Lowered();
    }

    internal static bool Undock(bool walkedAway)
    {
        if (!Docked) return false;
        Current = Pose.Away;
        // The word without the warning: no flicker and no beep, which belong to entering the last segment.
        LowBatteryShown = Charge01 > 0f && Charge01 <= WarningAt;
        if (Undocked != null) Undocked(walkedAway);
        return true;
    }

    /// <summary>The raise's progress (0..1) in real time: the raise is the hand's, not the world's.</summary>
    internal static void TickPose()
    {
        if (Current == Pose.Raising && Time.unscaledTime - raiseStartedAt >= RaiseSeconds) Current = Pose.Up;
    }

    internal static float RaiseProgress => Current == Pose.Up ? 1f : Current == Pose.Raising ? Mathf.Clamp01((Time.unscaledTime - raiseStartedAt) / RaiseSeconds) : 0f;

    /// <summary>Drain while raised and charge while docked, in world seconds (the caller passes 0 while the world is stopped).</summary>
    internal static void TickBattery(float worldSeconds)
    {
        if (!Active || worldSeconds <= 0f) return;
        if (Raised && !ReaderOpen && Charge01 > 0f)
        {
            var before = Charge01;
            Charge01 = Mathf.Max(0f, Charge01 - worldSeconds / FullSeconds);
            var now = Segments;
            if (now < lastSegments && SegmentLost != null) SegmentLost(now);
            if (before > WarningAt && Charge01 <= WarningAt && Charge01 > 0f) FireLowWarning();
            if (Charge01 <= 0f)
            {
                // Zero triggers nothing else (A69): the screen dies, the memory stays, the phone stays in hand.
                Charge01 = 0f;
                if (Died != null) Died();
            }
        }
        else if (Docked && Charge01 < 1f)
        {
            var c = Charge01;
            var t = worldSeconds;
            if (c < FastChargeTo)
            {
                var fast = FastChargeTo / FastChargeSeconds;
                var need = (FastChargeTo - c) / fast;
                if (t <= need) { c += t * fast; t = 0f; }
                else { c = FastChargeTo; t -= need; }
            }
            if (t > 0f && c >= FastChargeTo) c += t * (1f - FastChargeTo) / SlowChargeSeconds;
            Charge01 = Mathf.Min(1f, c);
            if (Charge01 >= 1f && ChargeFull != null) ChargeFull();
        }
        lastSegments = Segments;
    }

    static void FireLowWarning()
    {
        LowBatteryShown = true;
        FrontRoomsPhoneView.NoteLowWarning();
        if (LowWarning != null) LowWarning();
    }

    internal static void SetReader(bool open)
    {
        if (ReaderOpen == open) return;
        ReaderOpen = open;
        if (open) HoldTime(); else ReleaseTime();
        if (ReaderChanged != null) ReaderChanged(open);
    }

    internal static void SetShowing(FrontRoomsPhonePage screen)
    {
        if (Showing == screen) return;
        Showing = screen;
        if (ScreenChanged != null) ScreenChanged(screen);
    }

    // The reading pause (A67) until 关卡设计's own gate holds the world: time stops as for a careful-reading close-up, and is
    // given back only if it is still the phone's hold.
    static void HoldTime()
    {
        if (HostHoldsWorld || timeHeld) return;
        if (Time.timeScale <= 0f) return;
        timeScaleBefore = Time.timeScale;
        Time.timeScale = 0f;
        timeHeld = true;
    }

    static void ReleaseTime()
    {
        if (!timeHeld) return;
        timeHeld = false;
        if (Time.timeScale <= 0f) Time.timeScale = timeScaleBefore > 0f ? timeScaleBefore : 1f;
    }

    /// <summary>Tests only: a fresh phone with a given charge, docked or not.</summary>
    public static void SetChargeForTests(float charge01)
    {
        Charge01 = Mathf.Clamp01(charge01);
        lastSegments = Segments;
        LowBatteryShown = Charge01 > 0f && Charge01 <= WarningAt;
    }
}
