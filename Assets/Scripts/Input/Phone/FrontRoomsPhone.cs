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
    /// <summary>The drawn phone drops in this long, after the screen's off beat; control is the player's the same frame (A72:
    /// lowering is instant). 0.30 s, as a key's aside on a handheld (系统设计's ruling 12-04 23:53: "0.1 s screen off + 0.30 s
    /// away, rules at the press"; Red 12-05 07:54: the phone must not seem to vanish; it was 0.15 s, which read as a vanish).</summary>
    public const float LowerDrawSeconds = .30f;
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
    /// <summary>I1 (游戏视觉's ask, 2026-12-11 04:4x; their take shot of the guard's phone, Red 12-11 01:2x "比如说当前拿取手机就没有，
    /// 我需要你添加上"): while it returns true the raise input is dropped on every device, never queued: the phone key's and the pad's
    /// presses in TOGGLE and HOLD, the touch commits, and the touch band (FrontRoomsTouchControls.BandLive is false: no bring-back
    /// starts, and one under way ends with no decision). A press held into the frame it turns false waits for its next press. RUN's
    /// set-aside (A79) and a raise or lower from code are not affected. Null or false: today's input. 游戏视觉 sets it at
    /// MapRunStarted (their shot holds it from E-down to the landing, or to the pocket's end) and gives it back at MapRunEnded;
    /// nothing here clears it. An exception in it is logged and reads false. [Preserve]: their shot binds it by name.</summary>
    [UnityEngine.Scripting.Preserve]
    public static Func<bool> RaiseInputHold;

    /// <summary>RaiseInputHold asked now: the host before its raise input, the touch layer's BandLive.</summary>
    internal static bool RaiseInputHeld
    {
        get
        {
            var hold = RaiseInputHold;
            if (hold == null) return false;
            try { return hold(); }
            catch (Exception e) { Debug.LogException(e); }
            return false;
        }
    }
    /// <summary>关卡设计's bridge (SetRoomDark, 12-03): the room the phone is in is dark by its lamps' modes (the player's room,
    /// or the dock's while docked). Sent at every room entry, dock and undock, and within a second of a mode change. One value
    /// for the phone, for 平面视觉 · 信息设计's looks A and B (PHONE_SCREEN_SPEC.md section 2.2): PHONE SCREEN's AUTO follows it
    /// (<see cref="ScreenDark"/>). False after a run ends; not cleared at a run's start, so a first entry sent before the host
    /// begins holds.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool RoomDark;
    /// <summary>The screen shows look B (lit dots on black): PHONE SCREEN DARK, or AUTO in a room dark by its lamps
    /// (<see cref="RoomDark"/>, the dock room's while docked); LIGHT keeps look A (设置菜单 IA section 8.2, 12-04). 游戏视觉's
    /// body and cradle take the look from this; RoomDark stays the level line's input.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool ScreenDark => FrontRoomsPhoneSettings.Screen == FrontRoomsPhoneScreenLook.Dark
        || (FrontRoomsPhoneSettings.Screen == FrontRoomsPhoneScreenLook.Auto && RoomDark);

    /// <summary>This build has the phone (设置菜单 hides its rows when false).</summary>
    public static bool Exists => true;
    /// <summary>The raise key's name for RAISE PHONE's words.</summary>
    public static string KeyName => FrontRoomsInput.ControlName(FrontRoomsInput.Bind.Phone);   // Tab unless rebound (12-11)
    /// <summary>The pad's raise button's name, in the pad's family.</summary>
    public static string PadName => FrontRoomsInput.ControlName(FrontRoomsInput.Bind.PadPhone);   // A90: Y (was RB), unless rebound (12-11)
    /// <summary>TW2 (交互设计, 2026-12-19; 教程设计's plan section 3d P2): touch's name for the raise, SWIPE (叙事设计's signed row, the
    /// settings' touch PHONE row's word), as KeyName and PadName name the key and the button: the reception terminal's refusal
    /// reads SWIPE  ·  HOLD UP THE VISITOR PHONE on touch (关卡设计's line). The edge mark is the gesture's own sign.</summary>
    public static string TouchName => FrontRoomsLanguage.T("SWIPE");

    // ------------------------------------------------------------------ state (read only)
    // [Preserve] on each member here that 游戏视觉's body binds by name (FrontRoomsPhoneBody.CoreLink: its Member, Optional, First
    // and Hook lists; RoomDark and ScreenDark above, LowWarning below; Live too, in its Optional list since 游戏视觉's
    // 2026-12-05 10:03:51 landing, their held sway settling while it is false): iOS strips managed code at Low, and a
    // member only reflection reads may go (FrontRoomsMapWorld.KeepClearAtStart's convention).
    /// <summary>A map run with the phone is on.</summary>
    public static bool Active { get; private set; }
    public static Pose Current { get; private set; }
    /// <summary>Hands on the phone: the slow walk only, no USE in the world; RUN puts it away (A79, FrontRoomsPhoneHost), winded
    /// too, with no run (系统设计's ruling 2026-12-05c). 游戏视觉's body reads it by name for the dark beat (their ask, 12-05 01:36).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool Raised => Current == Pose.Raising || Current == Pose.Up;
    /// <summary>0..1, the drawn pose (1 up, 0 away): on the vertical axis it rises over 0.35 s and falls in LowerDrawSeconds
    /// (OutCubic); on the aside axis (A78, LiftAxis; the desktop's too since D2, Red 2026-12-05 08:07:22 "右边 + D2") it is published
    /// raw, follows the thumb, then 游戏视觉's completions, and is exactly 0.0 or 1.0 at rest (CONTRACT section 2). A key's, a pad's
    /// or RUN's lower holds it ScreenOffSeconds first while 游戏视觉's body darkens the screen (A79), on either axis; under the
    /// thumb there is no hold.</summary>
    [UnityEngine.Scripting.Preserve]
    public static float Lift { get; internal set; }
    [UnityEngine.Scripting.Preserve]
    public static bool Docked => Current == Pose.Docked;
    public static bool HasCharger { get; private set; }
    [UnityEngine.Scripting.Preserve]
    public static float Charge01 { get; private set; }
    [UnityEngine.Scripting.Preserve]
    public static bool Dead => Active && Charge01 <= 0f;
    /// <summary>Lit segments, 0..8.</summary>
    [UnityEngine.Scripting.Preserve]
    public static int Segments => SegmentsOf(Charge01);
    public static float SecondsLeft => Charge01 * FullSeconds;
    public static bool Charging => Docked && Charge01 < 1f;
    /// <summary>A document is open full-screen: the world is held.</summary>
    public static bool ReaderOpen { get; private set; }
    /// <summary>The run is live for the phone: a map run, not paused, not in a close-up, not caught.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool Live { get; internal set; }
    [UnityEngine.Scripting.Preserve]
    public static Vector3 DockPoint { get; private set; }
    [UnityEngine.Scripting.Preserve]
    public static Vector3 DockNormal { get; private set; }
    /// <summary>Where the raised phone's screen draws, screen pixels, bottom-left origin, at Lift 1.</summary>
    [UnityEngine.Scripting.Preserve]
    public static Rect ScreenRect { get; internal set; }
    /// <summary>Where the raised phone's whole visible body draws, screen pixels, bottom-left origin, at Lift 1.</summary>
    [UnityEngine.Scripting.Preserve]
    public static Rect BodyRect { get; internal set; }

    // ------------------------------------------------------------------ A78: the aside axis (GESTURE_SPEC section 5.5)
    // 游戏视觉's spec section 7, adopted as is at 12-04 23:10 (runs/a78/motion_iface.md section 1): their body binds these by name
    // through reflection, silently on a missing optional one, so the names are the contract. Read only for peers, written once a
    // frame by FrontRoomsPhoneView.TickLift (the host's Update, order -480). [Preserve]: iOS strips managed code at Low and the
    // body reads them by reflection only (FrontRoomsMapWorld.KeepClearAtStart's convention).

    /// <summary>The axis a lower or a raise runs on: Vertical, the slide up and down; Aside, to the view's right edge and back (Red
    /// 2026-12-04 20:41: "手机在暂时被拿到一边"; on the desktop too since 2026-12-05 08:07:22 "右边 + D2"). [Preserve]: their body
    /// parses its member Aside by name (CoreLink's Enum.Parse).</summary>
    [UnityEngine.Scripting.Preserve]
    public enum Axis { Vertical = 0, Aside = 1 }
    /// <summary>The axis of the current or last lower or raise: set as one starts (a stroke's drive included), kept until Lift is
    /// 0 or 1. While FrontRoomsPhoneView.AsideBodyReady is true every lower and raise is Aside, on a handheld (the swipes, RB or
    /// View, a key, RUN, a raise from code, the cradle's raise) and on the desktop alike (D2: Tab, a pad's RB or View, RUN, a raise
    /// from code, the cradle's raise; a mouse has no stroke); Vertical everywhere while it is false (GESTURE_SPEC 5.7: until
    /// 游戏视觉's body maps the axis a stroke drives nothing and its commit plays the vertical raise or drop).</summary>
    [UnityEngine.Scripting.Preserve]
    public static Axis LiftAxis { get; internal set; }
    /// <summary>LiftAxis is Aside (their body binds a Func&lt;bool&gt; with no boxing).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool LiftAside => LiftAxis == Axis.Aside;
    /// <summary>The aside travel in Screen px (ScreenRect's space): Screen.width - BodyRect.xMin + 3 % of BodyRect.width, so 游戏视觉's
    /// body is fully out of view by a = 0.92-0.96 (motion_iface.md section 2); 0 while ScreenRect is not valid. The pose's x shift
    /// is exactly a x AsideTravelPx, a = 1 - Lift.</summary>
    [UnityEngine.Scripting.Preserve]
    public static float AsideTravelPx { get; internal set; }
    /// <summary>Ours, their body need not bind it: a finger drives Lift this frame.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool LiftHeld { get; internal set; }
    /// <summary>Ours: Lift's speed, Lift/s, signed (the interruption rule projects it on a new direction, MS 1.5).</summary>
    [UnityEngine.Scripting.Preserve]
    public static float LiftVelocity { get; internal set; }
    /// <summary>Ours: the rules say raised. It rises at RaiseStarted and falls at LowerStarted, in the frame the rules switch (a
    /// stroke's commit, a key's press). The content rule's key (GESTURE_SPEC 5.4): while it is false the screen the view hands
    /// 游戏视觉's panel (FrontRoomsPhoneView.RaisedScreen, StripTexture) carries nothing to read on the aside path or under a
    /// thumb; γ's in-hand hand-over (the held sway) carries what the flat layer draws, through the 0.10 s dark beat too (check
    /// F1, 12-05). Their body may key a dark incoming panel to it. runs/heldmotion may make it fall earlier, never later.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool ScreenAwake { get; internal set; }
    /// <summary>The Lift a raise started from: a touch commit's (RaiseFrom), else 0 (a key, a pad, PH3, the cradle). The aside axis
    /// continues from the published Lift whatever it says; kept for the view.</summary>
    internal static float RaiseStartLift { get; private set; }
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
    /// <summary>TW6 (交互设计, 2026-12-19; 教程设计's plan section 3d P6): the warn bar names the remedy, CHARGE AT AN OUTLET,
    /// until the player has docked the phone while LOW BATTERY stood (a charge started after a warning), per machine, under
    /// the touch hints' prefix: PHONE HINTS OFF retires it and ON gives it back (FrontRoomsPhoneHints.SetPhoneHintsTaught).</summary>
    public const string RemedyPref = "FrontRooms.Touch.Taught.PhoneCharge";
    /// <summary>The remedy is not learned on this machine (read from PlayerPrefs on every call, as the hints' flags are).</summary>
    public static bool RemedyUnlearned => PlayerPrefs.GetInt(RemedyPref, 0) == 0;
    /// <summary>The dock's write and PHONE HINTS': learned, or given back. No Save: that waits, as the hints' does.</summary>
    public static void SetRemedyTaught(bool learned) => PlayerPrefs.SetInt(RemedyPref, learned ? 1 : 0);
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
    // [Preserve] on the ones 游戏视觉's body hooks by name (CoreLink.Hook and HookOptional: RaiseStarted, LowWarning, LowerStarted;
    // A78 delta d, their ask (2) of 12-05 01:36): iOS strips managed code at Low.
    /// <summary>A raise begins, in the frame the rules switch: a key's or a pad's press, a raise from code, the cradle's raise, a
    /// touch bring-back's commit (its release, or in HOLD the frame its drag crosses the commit point; A78).</summary>
    [UnityEngine.Scripting.Preserve]
    public static event Action RaiseStarted;
    /// <summary>A lower begins: posted once at the press of every lower (the raise input in TOGGLE or HOLD, a pad, RUN per A79, a
    /// lower from code; A78: a touch set-aside's commit, its release or the frame the thumb reaches the view's edge, and HOLD's
    /// lift), in the frame the rules switch, just before Lowered. 游戏视觉's body runs the screen's 0.10 s off curve on it
    /// (ScreenOffSeconds; 系统设计's ruling 12-04, Red 23:43 "先关上再收起来").</summary>
    [UnityEngine.Scripting.Preserve]
    public static event Action LowerStarted;
    [UnityEngine.Scripting.Preserve]
    public static event Action Lowered;
    /// <summary>A78: a set-aside stroke is recognised (the touch layer's push starts its drive on the raised phone at rest): 游戏视觉's
    /// body darkens the screen over 0.10 s while the body follows the thumb 1:1, with no hold (Red 2026-12-04 23:43 "先关上再收起来";
    /// their answers in runs/heldmotion/final/HELD_MOTION_SPEC.md sections 2-3: "never wait for dark"). Once a stroke, only on the
    /// aside axis (a handheld whose body maps it, FrontRoomsPhoneView.AsideBodyReady). The rules do not switch: a stroke that has
    /// not committed is still raised (系统设计); its commit posts LowerStarted.</summary>
    [UnityEngine.Scripting.Preserve]
    public static event Action AsideDragStarted;
    /// <summary>A78: that stroke springs back (released short, flicked back, or ended by a menu with the rules still raised): their
    /// body wakes the screen as the phone settles. Posted by the view's TickLift as the completion back up starts, once for each
    /// AsideDragStarted that did not end in a lower.</summary>
    [UnityEngine.Scripting.Preserve]
    public static event Action AsideDragCancelled;
    public static event Action<int> SegmentLost;
    [UnityEngine.Scripting.Preserve]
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

    // A78: the drive (GESTURE_SPEC 5.2). The touch layer writes it at order -500 (Drive each frame a finger drives, DriveEnd at the
    // release); the view's TickLift reads it at -480, the frame's Lift. Nothing here changes a rule: the commit reaches the host
    // as the frame's PhoneRaiseDown or PhoneLowerDown (FrontRoomsPhoneHost.RaiseInput).
    static bool driveOn;            // a drive started and has not ended
    static bool driveHeld;          // its last Drive was a finger's (LiftHeld)
    static bool driveSetAside;      // it started while the rules said raised (Lift falls with the thumb); else a bring-back
    static bool driveTold;          // AsideDragStarted was posted for it
    static bool driveNudge;         // the last drive was the touch layer's nudge (held false) and the rules have not switched since
    static float driveLift;
    static int driveFrame = -1;     // the frame of its last Drive
    static int driveEndFrame = -1;  // the frame it ended in
    static bool driveEndCommitted;
    static float driveEndVelocity;  // Lift/s at its end, signed
    // its own samples (time, Lift), for its speed when the touch layer gives none (a key mid-stroke, a lapse)
    const int DriveSampleCount = 16;
    static readonly float[] driveTimes = new float[DriveSampleCount], driveLifts = new float[DriveSampleCount];
    static int driveSamples, driveSampleNext;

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
        // TW6: a charge started while LOW BATTERY stood teaches the remedy
        if (LowBatteryShown && RemedyUnlearned) SetRemedyTaught(true);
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

    /// <summary>I2 (游戏视觉's ask, 2026-12-11 04:4x): the guard's phone's take shot (their FrontRoomsPhoneTakeShot; Red 12-11 01:2x
    /// "比如说当前拿取手机就没有，我需要你添加上", the close-up audit's gap #1) has brought the phone to the hand, and this is the raise from
    /// code that starts there. As RaiseOnMap: RaisedByCall (HOLD keeps it up until the raise input's next press), the Map on
    /// <paramref name="floor"/> with ScreenChanged(Map), RaiseStarted posted in this call (游戏视觉's body runs a run's first raise's
    /// cold boot on it, as on any first raise). Except the drawn pose: the rules are Up and Lift 1.0 with LiftVelocity 0 is published
    /// in this call, before RaiseStarted, on either axis (RaiseProgress 1: no rise and no IN; the view's next TickLift finds the phone
    /// at rest). Only while Active, not raised and not docked; else nothing. Their shot calls it once, from its LateUpdate, in the
    /// frame the flight lands. [Preserve]: they bind it by name.</summary>
    [UnityEngine.Scripting.Preserve]
    public static void RaiseOnMapInHand(int floor)
    {
        if (!Active || Raised || Docked) return;
        BeginRaise(1f, true);
        RaisedByCall = true;
        var was = Showing;
        // The view's page change posts ScreenChanged itself; the Map already showing is posted here (as RaiseOnMap).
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
        ClearAside();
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
        ClearAside();
        FrontRoomsPhoneView.ClearEvents();
        ReleaseTime();
        Records.Clear();
    }

    // A78: the aside axis and the drive start each run clean (the view and 游戏视觉's body are made again).
    static void ClearAside()
    {
        LiftAxis = Axis.Vertical;
        AsideTravelPx = 0f;
        LiftHeld = false;
        LiftVelocity = 0f;
        ScreenAwake = false;
        RaiseStartLift = 0f;
        driveOn = driveHeld = driveSetAside = driveTold = driveNudge = driveEndCommitted = false;
        driveLift = driveEndVelocity = 0f;
        driveFrame = driveEndFrame = -1;
        driveSamples = driveSampleNext = 0;
    }

    /// <summary>A key's, a pad's, PH3's or the cradle's raise (a raise from rest, or the interruption rule while the phone moves).</summary>
    internal static void Raise() => BeginRaise(0f);

    /// <summary>A78: a touch bring-back's raise at its commit (GESTURE_SPEC 5.3 item 4): the same checks as Raise, then Raising with
    /// the Lift it started from kept for the view (RaiseStartLift); RaiseBegins and RaiseStarted as Raise. On the aside axis the
    /// view runs 游戏视觉's IN from the release's a and speed; on the vertical axis (the interim) the raise is today's, from 0.</summary>
    internal static void RaiseFrom(float lift) => BeginRaise(Mathf.Clamp01(lift));

    static void BeginRaise(float fromLift, bool inHand = false)
    {
        if (!Active || Raised) return;
        if (Docked) Undock(false);
        // I2 (RaiseOnMapInHand): in the hand the rules are Up at once and the pose is published at rest, before the listeners hear it.
        Current = inHand ? Pose.Up : Pose.Raising;
        raiseStartedAt = Time.unscaledTime;
        RaiseStartLift = fromLift;
        ScreenAwake = true;
        driveNudge = false;
        if (inHand)
        {
            Lift = 1f;
            LiftVelocity = 0f;
        }
        FrontRoomsPhoneView.RaiseBegins();
        if (RaiseStarted != null) RaiseStarted();
    }

    /// <summary>Instant for control (A72): the player is free this frame; the view draws the drop (A79: the screen dark first
    /// under 游戏视觉's body, then the drop; A78: on the aside axis the move to the right edge).</summary>
    internal static void Lower()
    {
        if (!Raised) return;
        if (ReaderOpen) SetReader(false);
        Current = Pose.Away;
        PointerActive = false;
        BackOffered = false;
        RaisedByCall = false;
        ScreenAwake = false;
        driveNudge = false;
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

    /// <summary>The raise's progress (0..1) in real time: the raise is the hand's, not the world's. A78: on the aside axis the view
    /// settles the raise instead (SettleUp), when Lift is exactly 1.0 with nothing driving and no completion running.</summary>
    internal static void TickPose()
    {
        if (LiftAxis == Axis.Aside) return;
        if (Current == Pose.Raising && Time.unscaledTime - raiseStartedAt >= RaiseSeconds) Current = Pose.Up;
    }

    /// <summary>How far into the raise: 1 when Up; while Raising, the time over RaiseSeconds on the vertical axis and the published
    /// Lift on the aside axis (A78: the keys' readable gate at ReadableLift, PV TickInput, keeps its meaning); 0 otherwise.</summary>
    internal static float RaiseProgress => Current == Pose.Up ? 1f : Current == Pose.Raising
        ? (LiftAxis == Axis.Aside ? Mathf.Clamp01(Lift) : Mathf.Clamp01((Time.unscaledTime - raiseStartedAt) / RaiseSeconds)) : 0f;

    /// <summary>A78: the view's TickLift on the aside axis, Lift exactly 1.0 with nothing driving or running: Raising becomes Up.</summary>
    internal static void SettleUp()
    {
        if (Current == Pose.Raising) Current = Pose.Up;
    }

    // ------------------------------------------------------------------ A78: the drive (the touch layer's side, GESTURE_SPEC 5.2)

    /// <summary>
    /// A finger (or, with <paramref name="held"/> false, the touch layer's own nudge) drives Lift this frame to
    /// <paramref name="lift"/> (FrontRoomsPhoneGesture.DriveLift: from the Lift it caught, 1:1 with the thumb). Call it each frame
    /// the finger drives, at order -500; the first call starts the drive. A drive that starts while the rules say raised is a
    /// set-aside (a push, or the nudge), else a bring-back. A set-aside stroke a finger drives posts AsideDragStarted once, on the
    /// aside axis only. The rules never change here (a stroke that has not committed keeps the state it started in, 系统设计). On
    /// the vertical axis (until 游戏视觉's body maps the aside axis) the view ignores the value: a stroke drives nothing (GESTURE_SPEC
    /// 5.7). Only the touch layer drives, so a desktop never does: its aside axis (D2) runs the keys' timed moves alone. A frame
    /// with no Drive while a drive is on ends it with no decision (the view's TickLift), so a drive is never left on.
    /// </summary>
    internal static void Drive(float lift, bool held)
    {
        if (!Active) return;
        var now = Time.unscaledTime;
        if (!driveOn)
        {
            driveOn = true;
            driveSamples = driveSampleNext = 0;
            // The rules alone tell the stroke: a bring-back starts while they say away (the band is live only then), a set-aside
            // while they say raised. Not "Lift exactly 1.0" as well: a push may start during L4's 6 pt nudge, Lift then just under
            // 1 (check D3, 12-05), and read as a bring-back it would post no AsideDragStarted and turn its release speed around.
            driveSetAside = Raised;
            driveTold = held && driveSetAside && FrontRoomsHandheld.Active && FrontRoomsPhoneView.AsideBodyReady;
            driveNudge = !held;
            if (driveTold && AsideDragStarted != null) AsideDragStarted();
        }
        driveLift = Mathf.Clamp01(lift);
        driveHeld = held;
        driveFrame = Time.frameCount;
        driveTimes[driveSampleNext] = now;
        driveLifts[driveSampleNext] = driveLift;
        driveSampleNext = (driveSampleNext + 1) % DriveSampleCount;
        driveSamples = Mathf.Min(driveSamples + 1, DriveSampleCount);
    }

    /// <summary>
    /// The drive ends (at order -500): the release, or the edge frame, with <paramref name="committed"/> as
    /// FrontRoomsPhoneGesture.Commits decided (the rules switch through the frame's PhoneRaiseDown or PhoneLowerDown, which the
    /// touch layer sets with it); in HOLD at the commit point's crossing (committed; the thumb then holds without driving); a key
    /// or pad press during the stroke, a menu, a cancelled touch: committed false, <paramref name="vToward"/> 0 (no decision:
    /// GESTURE_SPEC 4.5). <paramref name="vToward"/>: the thumb's release speed toward the stroke's goal, pt/s (right for a
    /// set-aside, left for a bring-back; negative away from it), the value Commits took. The view's TickLift then runs 游戏视觉's
    /// OUT or IN toward the rules' rest from where the phone is, at that speed projected on the new direction (0: the drive's
    /// own speed, MS 1.5's interruption rule).
    /// </summary>
    internal static void DriveEnd(bool committed, float vToward)
    {
        if (!driveOn) return;
        driveOn = false;
        driveEndFrame = Time.frameCount;
        driveEndCommitted = committed;
        var travelPt = AsideTravelPx / Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        driveEndVelocity = vToward != 0f && travelPt > 0f
            ? (driveSetAside ? -vToward : vToward) / travelPt
            : DriveSpeed();
    }

    // The drive's own Lift speed: the least-squares slope of its last FrontRoomsPhoneGesture.VelocityWindow (GESTURE_SPEC 4.1),
    // else the last frame's.
    static float DriveSpeed()
    {
        var since = Time.unscaledTime - FrontRoomsPhoneGesture.VelocityWindow;
        var inWindow = 0;
        for (var i = 0; i < driveSamples; i++) if (driveTimes[i] >= since) inWindow++;
        return inWindow >= 2 ? FrontRoomsPhoneGesture.Slope(driveTimes, driveLifts, driveSamples, since) : LiftVelocity;
    }

    /// <summary>A drive is on (started, not ended).</summary>
    internal static bool DriveActive => driveOn;
    /// <summary>The drive was written this frame: TickLift publishes its value.</summary>
    internal static bool DrivenThisFrame => driveOn && driveFrame == Time.frameCount;
    internal static float DriveValue => driveLift;
    internal static bool DriveHeld => driveHeld;
    /// <summary>The last drive (on or ended) started while the rules said raised (a set-aside); DriveToldStart: AsideDragStarted was
    /// posted for it and no AsideDragCancelled since.</summary>
    internal static bool DriveSetAside => driveSetAside;
    internal static bool DriveToldStart => driveTold;
    /// <summary>A78 (check D3, 12-05): the phone's only motion is L4's nudge, the touch layer's 6 pt dip on a plastic tap (a drive held
    /// false), or the completion back to 1.0 that follows it, with the rules raised throughout. The view's touch tests take new
    /// fingers then as at rest: the nudge is not the phone moving aside (GESTURE_SPEC 5.4), and refusing them would drop a tap on a
    /// key or the glass for about 0.3 s after every plastic tap. A finger's drive, a key or a raise ends it.</summary>
    internal static bool NudgeMotion => driveNudge && Raised;
    /// <summary>A drive ended this frame, and how: committed (the host raises with RaiseFrom), its Lift speed at the end.</summary>
    internal static bool DriveEndedThisFrame => driveEndFrame == Time.frameCount;
    internal static bool DriveCommittedThisFrame => driveEndFrame == Time.frameCount && driveEndCommitted;
    internal static float DriveEndVelocity => driveEndVelocity;

    /// <summary>The view's TickLift: a drive with no Drive this frame ends with no decision (the touch layer ends each drive itself;
    /// this keeps GESTURE_SPEC 4.5's invariant should one be left on).</summary>
    internal static void DriveLapsed() => DriveEnd(false, 0f);

    /// <summary>The view's TickLift: the set-aside stroke that posted AsideDragStarted springs back (the rules still raised).</summary>
    internal static void PostAsideDragCancelled()
    {
        if (!driveTold) return;
        driveTold = false;
        if (AsideDragCancelled != null) AsideDragCancelled();
    }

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
