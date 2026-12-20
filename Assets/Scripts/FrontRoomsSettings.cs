using System;
using UnityEngine;

/// <summary>
/// The player's comfort, assist and input settings (the pause screen's
/// settings panel), remembered across runs in PlayerPrefs. Static, so the
/// camera rig, the post stack, the lamps and the captions can read them
/// without a game reference. Load() runs once in FrontRooms3DGame.Awake.
/// </summary>
public static class FrontRoomsSettings
{
    const string CameraMotionKey = "FrontRooms.Comfort.CameraMotion";
    const string ReduceFlashingKey = "FrontRooms.Comfort.ReduceFlashing";
    const string TapToBreakKey = "FrontRooms.Input.TapToBreak";
    const string CaptionsKey = "FrontRooms.Assist.Captions";
    const string RelayReadoutKey = "FrontRooms.Assist.RelayReadout";
    // AIM ASSIST (交互设计; research/interaction/controls_settings/20_design.md): a mouse's and a pad's, on by default.
    const string AimAssistKey = "FrontRooms.Assist.AimAssist";
    const string TouchScaleKey = "FrontRooms.Touch.Scale";
    const string TouchOpacityKey = "FrontRooms.Touch.Opacity";
    const string TouchLookSpeedKey = "FrontRooms.Touch.LookSpeed";
    const string TouchInvertLookKey = "FrontRooms.Touch.InvertLook";
    // The desktop's look (Red 12-11, research/interaction/controls_settings/10_research.md §5 items 1-3): Mac, Windows, WebGL.
    const string MouseSensitivityKey = "FrontRooms.Desktop.MouseSensitivity";
    const string InvertMouseKey = "FrontRooms.Desktop.InvertMouse";
    const string PadLookSpeedKey = "FrontRooms.Desktop.PadLookSpeed";
    const string InvertPadKey = "FrontRooms.Desktop.InvertPad";
    // SPRINT and SLOW: HOLD or TOGGLE for a keyboard's and a pad's run and slow walk, on every platform (10_research.md §5 items
    // 4 and 7). Touch keeps its own RUN row.
    const string SprintToggleKey = "FrontRooms.Input.SprintToggle";
    const string SlowToggleKey = "FrontRooms.Input.SlowToggle";
    // The look's fine tuning (10_research.md §5 items 8, 9 and 16): a pad's dead zone and response, the vertical speed against
    // the horizontal for every look, and the gyro's speed on a handheld.
    const string PadDeadZoneKey = "FrontRooms.Input.PadDeadZone";
    const string PadResponseKey = "FrontRooms.Input.PadResponse";
    const string VerticalLookKey = "FrontRooms.Input.VerticalLook";
    const string TouchGyroSpeedKey = "FrontRooms.Touch.GyroSpeed";
    // CONTROLLER TYPE (10_research.md §5 item 17): the pad family the player picked, for one a browser or Steam reports as generic.
    const string PadFamilyKey = "FrontRooms.Input.PadFamily";
    // CONTROLLER VIBRATION (10_research.md §5 item 15): a pad's rumble on the world's moments, and its strength.
    const string PadRumbleKey = "FrontRooms.Input.PadRumble";
    const string PadRumbleStrengthKey = "FrontRooms.Input.PadRumbleStrength";
    const string TouchFloatingStickKey = "FrontRooms.Touch.FloatingStick";
    const string TouchSprintSocketKey = "FrontRooms.Touch.SprintSocket";
    const string TouchHapticsKey = "FrontRooms.Touch.Haptics";
    const string TouchHapticsControlsKey = "FrontRooms.Touch.HapticsControls";
    // HAPTICS › STRENGTH (10_research.md §5 item 15: touch haptics had on and off only).
    const string TouchHapticsStrengthKey = "FrontRooms.Touch.HapticsStrength";
    const string TouchGyroKey = "FrontRooms.Touch.Gyro";
    const string TouchPhoneByTapKey = "FrontRooms.Touch.PhoneByTap";
    const string PhoneTextKey = "FrontRooms.Phone.TextPercent";
    const string PhoneScreenKey = "FrontRooms.Phone.Screen";
    const string PhoneReduceKey = "FrontRooms.Phone.ReduceEffects";
    const string PhoneHoldKey = "FrontRooms.Phone.HoldToRaise";
    const string PhoneArrowKey = "FrontRooms.Phone.MapArrow";

    /// <summary>Camera motion in shots and shakes: 0 (off: takeovers play in place, look stays free), 50 or 100.</summary>
    public static int CameraMotionPercent { get; private set; } = 100;
    public static float CameraMotionScale => CameraMotionPercent / 100f;
    /// <summary>No exposure flashes or colour pulses; slower lamp stutter where the lamps read it.</summary>
    public static bool ReduceFlashing { get; private set; }
    /// <summary>Glass breaks with taps of E instead of a hold (never faster than the hold).</summary>
    public static bool TapToBreak { get; private set; }
    /// <summary>Captions for sounds that matter (read by the captions when they land).</summary>
    public static bool Captions { get; private set; }
    /// <summary>The Relay's state and distance on the HUD: an assist, off by default (Red, 2026-10-03).</summary>
    public static bool RelayReadout { get; private set; }
    /// <summary>AIM ASSIST: with a mouse or a pad, a small usable thing the centre just misses is aimed all the same
    /// (FrontRoomsAimAssist reads it; touch keeps its own tap rings). On by default (Red, 2026-12-09).</summary>
    public static bool AimAssist { get; private set; } = true;

    /// <summary>Mobile touch preferences, kept here so scene reloads preserve the player's layout.</summary>
    public static int TouchControlsScalePercent { get; private set; } = 100;
    public static int TouchOpacityPercent { get; private set; } = 34;
    public static int TouchLookSpeedPercent { get; private set; } = 100;
    public static bool TouchInvertLook { get; private set; }
    /// <summary>Desktop MOUSE SENSITIVITY (%): the mouse's turn per count against the game's own (100). Handhelds keep LOOK SPEED.</summary>
    public static int MouseSensitivityPercent { get; private set; } = 100;
    /// <summary>Desktop INVERT MOUSE: moving the mouse up looks down.</summary>
    public static bool InvertMouse { get; private set; }
    /// <summary>Desktop CONTROLLER LOOK SPEED (%): the right stick's turn rate against FrontRoomsInput.StickLookRate (160°/s at full tilt).</summary>
    public static int PadLookSpeedPercent { get; private set; } = 100;
    /// <summary>Desktop INVERT CONTROLLER: pushing the right stick up looks down.</summary>
    public static bool InvertPad { get; private set; }
    /// <summary>SPRINT · TOGGLE: a keyboard's or a pad's SPRINT press starts a run and the next ends it (FrontRoomsInput.GaitLatch).
    /// Off (HOLD) by default.</summary>
    public static bool SprintToggle { get; private set; }
    /// <summary>SLOW · TOGGLE: a keyboard's or a pad's SLOW press starts the slow walk and the next ends it. Off (HOLD) by default.</summary>
    public static bool SlowToggle { get; private set; }
    /// <summary>CONTROLLER DEAD ZONE (%): how far both sticks move before they count (the inner dead zone; Unity's own is 12.5).</summary>
    public static int PadDeadZonePercent { get; private set; } = 12;
    /// <summary>CONTROLLER RESPONSE: the right stick's tilt to turn rate, 0 LINEAR, 1 CURVED (the squared curve, default), 2 PRECISE.</summary>
    public static int PadResponse { get; private set; } = 1;
    /// <summary>VERTICAL LOOK (%): the up and down turn against the left and right one, for the mouse, a pad and the touch drag.</summary>
    public static int VerticalLookPercent { get; private set; } = 100;
    /// <summary>GYRO SPEED (%): the gyro's turn against the phone's own (100 = 1:1).</summary>
    public static int TouchGyroSpeedPercent { get; private set; } = 100;
    /// <summary>CONTROLLER TYPE: 0 AUTO (the pad's own report, default), 1 XBOX, 2 PLAYSTATION, 3 NINTENDO (FrontRoomsInput.PickedFamily).</summary>
    public static int PadFamilyPick { get; private set; }
    /// <summary>CONTROLLER VIBRATION: a pad in use rumbles on the world's moments (FrontRoomsMobileHaptics.PadPulse). On by default,
    /// as the touch sheet's GAMEPLAY haptics.</summary>
    public static bool PadRumble { get; private set; } = true;
    /// <summary>VIBRATION STRENGTH (%): 25 · 50 · 75 · 100, 100 by default.</summary>
    public static int PadRumblePercent { get; private set; } = 100;
    /// <summary>The touch sheet's HAPTICS › STRENGTH (%): 25 · 50 · 75 · 100 of each pulse's own intensity, 100 by default.</summary>
    public static int TouchHapticsPercent { get; private set; } = 100;
    public static bool TouchFloatingStick { get; private set; } = true;
    public static bool TouchSprintSocket { get; private set; } = true;
    /// <summary>Gameplay haptics (doors, glass, the Relay's lock-on, caught).</summary>
    public static bool TouchHaptics { get; private set; } = true;
    /// <summary>Control haptics (the sprint socket latching, USE and button presses); a separate switch, like Alien: Isolation's.</summary>
    public static bool TouchHapticsControls { get; private set; } = true;
    /// <summary>0 off, 1 while a look/use finger is down, 2 always.</summary>
    public static int TouchGyroMode { get; private set; }
    /// <summary>PHONE BY TAP (A78 on touch, 交互设计's question 3; Red, 2026-12-05 00:39: "全部按推荐"): a tap on the groove at the
    /// right edge brings the phone, a tap on its plastic puts it away, the same timed moves as a key. Off by default; 交互设计's
    /// touch layer reads it directly.</summary>
    public static bool TouchPhoneByTap { get; private set; }

    // The in-game phone's settings (research/interaction/settings/IA.md section 8), pushed to the phone at load and after
    // every change (PushPhone).
    /// <summary>PHONE TEXT SIZE, 100..200: the phone draws a value at or above FrontRoomsPhoneView.DoubleTypeStep in double
    /// type, so LARGE is stored as 200 and stays LARGE on any screen and in any language.</summary>
    public static int PhoneTextPercent { get; private set; } = 100;
    /// <summary>What PHONE TEXT SIZE reads until the player changes it: 100, or LARGE (200) on an iPhone or iPad whose system
    /// text size is above its default, as CAMERA MOTION follows Reduce Motion.</summary>
    public static int PhoneTextDefault { get; private set; } = 100;
    public static FrontRoomsPhoneScreenLook PhoneScreen { get; private set; } = FrontRoomsPhoneScreenLook.Auto;
    public static bool PhoneReduceEffects { get; private set; }
    /// <summary>RAISE PHONE: HOLD (up only while the input is held) instead of TOGGLE.</summary>
    public static bool PhoneHoldToRaise { get; private set; }
    /// <summary>PHONE MAP ARROW: on by default since TR17 (2026-12-17, 交互设计; was an assist, off): the player's own mark on the
    /// phone's map, the facing arrow in the lit room. A stored choice stands.</summary>
    public static bool PhoneMapArrow { get; private set; } = true;
    /// <summary>The phone's low warning as one steady dim: REDUCE FLASHING or REDUCE SCREEN EFFECTS.</summary>
    public static bool PhoneSteadyWarning => ReduceFlashing || PhoneReduceEffects;

    /// <summary>Raised after any setting changes.</summary>
    public static event Action Changed;

    public static void Load()
    {
        FrontRoomsLanguage.Load();
        // First launch on a handheld with the OS Reduce Motion switch on starts CAMERA MOTION at off (desktop always starts at 100).
        CameraMotionPercent = Snap(PlayerPrefs.GetInt(CameraMotionKey, FrontRoomsHandheld.Active && FrontRoomsHandheld.OsReduceMotion ? 0 : 100));
        ReduceFlashing = PlayerPrefs.GetInt(ReduceFlashingKey, 0) != 0;
        TapToBreak = PlayerPrefs.GetInt(TapToBreakKey, 0) != 0;
        Captions = PlayerPrefs.GetInt(CaptionsKey, 0) != 0;
        RelayReadout = PlayerPrefs.GetInt(RelayReadoutKey, 0) != 0;
        AimAssist = PlayerPrefs.GetInt(AimAssistKey, 1) != 0;
        TouchControlsScalePercent = SnapTouchScale(PlayerPrefs.GetInt(TouchScaleKey, 100));
        TouchOpacityPercent = SnapTouchOpacity(PlayerPrefs.GetInt(TouchOpacityKey, 34));
        TouchLookSpeedPercent = SnapTouchLookSpeed(PlayerPrefs.GetInt(TouchLookSpeedKey, 100));
        TouchInvertLook = PlayerPrefs.GetInt(TouchInvertLookKey, 0) != 0;
        MouseSensitivityPercent = SnapMouseSensitivity(PlayerPrefs.GetInt(MouseSensitivityKey, 100));
        InvertMouse = PlayerPrefs.GetInt(InvertMouseKey, 0) != 0;
        PadLookSpeedPercent = SnapPadLookSpeed(PlayerPrefs.GetInt(PadLookSpeedKey, 100));
        InvertPad = PlayerPrefs.GetInt(InvertPadKey, 0) != 0;
        SprintToggle = PlayerPrefs.GetInt(SprintToggleKey, 0) != 0;
        SlowToggle = PlayerPrefs.GetInt(SlowToggleKey, 0) != 0;
        PadDeadZonePercent = SnapTo(PlayerPrefs.GetInt(PadDeadZoneKey, 12), PadDeadZoneStops);
        PadResponse = Mathf.Clamp(PlayerPrefs.GetInt(PadResponseKey, 1), 0, 2);
        VerticalLookPercent = SnapTo(PlayerPrefs.GetInt(VerticalLookKey, 100), VerticalLookStops);
        TouchGyroSpeedPercent = SnapTo(PlayerPrefs.GetInt(TouchGyroSpeedKey, 100), GyroSpeedStops);
        PadFamilyPick = Mathf.Clamp(PlayerPrefs.GetInt(PadFamilyKey, 0), 0, 3);
        PadRumble = PlayerPrefs.GetInt(PadRumbleKey, 1) != 0;
        PadRumblePercent = SnapTo(PlayerPrefs.GetInt(PadRumbleStrengthKey, 100), PadRumbleStops);
        TouchHapticsPercent = SnapTo(PlayerPrefs.GetInt(TouchHapticsStrengthKey, 100), PadRumbleStops);
        TouchFloatingStick = PlayerPrefs.GetInt(TouchFloatingStickKey, 1) != 0;
        TouchSprintSocket = PlayerPrefs.GetInt(TouchSprintSocketKey, 1) != 0;
        TouchHaptics = PlayerPrefs.GetInt(TouchHapticsKey, 1) != 0;
        TouchHapticsControls = PlayerPrefs.GetInt(TouchHapticsControlsKey, 1) != 0;
        TouchGyroMode = Mathf.Clamp(PlayerPrefs.GetInt(TouchGyroKey, 0), 0, 2);
        TouchPhoneByTap = PlayerPrefs.GetInt(TouchPhoneByTapKey, 0) != 0;
        FrontRoomsMobileHaptics.GameplayEnabled = TouchHaptics;
        FrontRoomsMobileHaptics.ControlsEnabled = TouchHapticsControls;
        PhoneTextDefault = FrontRoomsHandheld.Active && SystemTextScale() > 1.001f ? 200 : 100;
        PhoneTextPercent = Mathf.Clamp(PlayerPrefs.GetInt(PhoneTextKey, PhoneTextDefault), 100, 200);
        PhoneScreen = (FrontRoomsPhoneScreenLook)Mathf.Clamp(PlayerPrefs.GetInt(PhoneScreenKey, 0), 0, 2);
        PhoneReduceEffects = PlayerPrefs.GetInt(PhoneReduceKey, 0) != 0;
        PhoneHoldToRaise = PlayerPrefs.GetInt(PhoneHoldKey, 0) != 0;
        PhoneMapArrow = PlayerPrefs.GetInt(PhoneArrowKey, 1) != 0;
        PushPhone();
    }

    /// <summary>The next camera motion step (off, 50 %, 100 %): −1 / +1 stop at the ends, 2 cycles (100 % → off).</summary>
    public static void StepCameraMotion(int direction)
    {
        var steps = new[] { 0, 50, 100 };
        var i = Array.IndexOf(steps, CameraMotionPercent);
        i = (i < 0 ? 2 : i) + (direction >= 0 ? 1 : -1);
        i = direction > 1 ? i % steps.Length : Mathf.Clamp(i, 0, steps.Length - 1);
        CameraMotionPercent = steps[i];
        Save(CameraMotionKey, CameraMotionPercent);
    }

    /// <summary>Settings sliders and segments set a value directly (snapped to the row's stops).</summary>
    public static void SetCameraMotion(int percent) { CameraMotionPercent = Snap(percent); Save(CameraMotionKey, CameraMotionPercent); }
    public static void SetTouchLookSpeed(int percent) { TouchLookSpeedPercent = SnapTouchLookSpeed(percent); Save(TouchLookSpeedKey, TouchLookSpeedPercent); }
    public static void SetTouchControlsScale(int percent) { TouchControlsScalePercent = SnapTouchScale(percent); Save(TouchScaleKey, TouchControlsScalePercent); }
    public static void SetTouchOpacity(int percent) { TouchOpacityPercent = SnapTouchOpacity(percent); Save(TouchOpacityKey, TouchOpacityPercent); }
    public static void SetTouchGyro(int mode) { TouchGyroMode = Mathf.Clamp(mode, 0, 2); Save(TouchGyroKey, TouchGyroMode); }

    public static void SetReduceFlashing(bool on) { ReduceFlashing = on; Save(ReduceFlashingKey, on ? 1 : 0); }
    public static void SetTapToBreak(bool on) { TapToBreak = on; Save(TapToBreakKey, on ? 1 : 0); }
    public static void SetCaptions(bool on) { Captions = on; Save(CaptionsKey, on ? 1 : 0); }
    public static void SetRelayReadout(bool on) { RelayReadout = on; Save(RelayReadoutKey, on ? 1 : 0); }
    public static void SetAimAssist(bool on) { AimAssist = on; Save(AimAssistKey, on ? 1 : 0); }
    public static void SetPhoneTextPercent(int percent) { PhoneTextPercent = Mathf.Clamp(percent, 100, 200); Save(PhoneTextKey, PhoneTextPercent); }
    public static void SetPhoneScreen(FrontRoomsPhoneScreenLook look) { PhoneScreen = (FrontRoomsPhoneScreenLook)Mathf.Clamp((int)look, 0, 2); Save(PhoneScreenKey, (int)PhoneScreen); }
    public static void SetPhoneReduceEffects(bool on) { PhoneReduceEffects = on; Save(PhoneReduceKey, on ? 1 : 0); }
    public static void SetPhoneHoldToRaise(bool on) { PhoneHoldToRaise = on; Save(PhoneHoldKey, on ? 1 : 0); }
    public static void SetPhoneMapArrow(bool on) { PhoneMapArrow = on; Save(PhoneArrowKey, on ? 1 : 0); }

    public static void StepTouchControlsScale(int direction)
    {
        TouchControlsScalePercent = Step(TouchControlsScalePercent, new[] { 80, 100, 120, 140 }, direction);
        Save(TouchScaleKey, TouchControlsScalePercent);
    }

    public static void StepTouchOpacity(int direction)
    {
        TouchOpacityPercent = Step(TouchOpacityPercent, new[] { 20, 34, 50, 65 }, direction);
        Save(TouchOpacityKey, TouchOpacityPercent);
    }

    public static void StepTouchLookSpeed(int direction)
    {
        TouchLookSpeedPercent = Step(TouchLookSpeedPercent, new[] { 60, 80, 100, 120, 150 }, direction);
        Save(TouchLookSpeedKey, TouchLookSpeedPercent);
    }

    public static void SetTouchInvertLook(bool on) { TouchInvertLook = on; Save(TouchInvertLookKey, on ? 1 : 0); }
    public static void SetMouseSensitivity(int percent) { MouseSensitivityPercent = SnapMouseSensitivity(percent); Save(MouseSensitivityKey, MouseSensitivityPercent); }
    public static void SetInvertMouse(bool on) { InvertMouse = on; Save(InvertMouseKey, on ? 1 : 0); }
    public static void SetPadLookSpeed(int percent) { PadLookSpeedPercent = SnapPadLookSpeed(percent); Save(PadLookSpeedKey, PadLookSpeedPercent); }
    public static void SetInvertPad(bool on) { InvertPad = on; Save(InvertPadKey, on ? 1 : 0); }
    public static void SetSprintToggle(bool on) { SprintToggle = on; Save(SprintToggleKey, on ? 1 : 0); }
    public static void SetSlowToggle(bool on) { SlowToggle = on; Save(SlowToggleKey, on ? 1 : 0); }
    public static void SetPadDeadZone(int percent) { PadDeadZonePercent = SnapTo(percent, PadDeadZoneStops); Save(PadDeadZoneKey, PadDeadZonePercent); }
    public static void SetPadResponse(int response) { PadResponse = Mathf.Clamp(response, 0, 2); Save(PadResponseKey, PadResponse); }
    public static void SetVerticalLook(int percent) { VerticalLookPercent = SnapTo(percent, VerticalLookStops); Save(VerticalLookKey, VerticalLookPercent); }
    public static void SetTouchGyroSpeed(int percent) { TouchGyroSpeedPercent = SnapTo(percent, GyroSpeedStops); Save(TouchGyroSpeedKey, TouchGyroSpeedPercent); }
    public static void SetPadFamilyPick(int family) { PadFamilyPick = Mathf.Clamp(family, 0, 3); Save(PadFamilyKey, PadFamilyPick); }
    public static void SetPadRumble(bool on) { PadRumble = on; Save(PadRumbleKey, on ? 1 : 0); }
    public static void SetPadRumbleStrength(int percent) { PadRumblePercent = SnapTo(percent, PadRumbleStops); Save(PadRumbleStrengthKey, PadRumblePercent); }
    public static void SetTouchHapticsStrength(int percent) { TouchHapticsPercent = SnapTo(percent, PadRumbleStops); Save(TouchHapticsStrengthKey, TouchHapticsPercent); }
    public static void SetTouchFloatingStick(bool on) { TouchFloatingStick = on; Save(TouchFloatingStickKey, on ? 1 : 0); }
    public static void SetTouchSprintSocket(bool on) { TouchSprintSocket = on; Save(TouchSprintSocketKey, on ? 1 : 0); }
    public static void SetTouchPhoneByTap(bool on) { TouchPhoneByTap = on; Save(TouchPhoneByTapKey, on ? 1 : 0); }

    public static void SetTouchHaptics(bool on)
    {
        TouchHaptics = on;
        FrontRoomsMobileHaptics.GameplayEnabled = on;
        Save(TouchHapticsKey, on ? 1 : 0);
    }

    public static void SetTouchHapticsControls(bool on)
    {
        TouchHapticsControls = on;
        FrontRoomsMobileHaptics.ControlsEnabled = on;
        Save(TouchHapticsControlsKey, on ? 1 : 0);
    }

    public static void StepTouchGyro(int direction)
    {
        TouchGyroMode = (TouchGyroMode + (direction > 1 ? 1 : direction >= 0 ? 1 : -1) + 3) % 3;
        Save(TouchGyroKey, TouchGyroMode);
    }

    static int Snap(int percent) => percent <= 25 ? 0 : percent < 75 ? 50 : 100;
    static int SnapTouchScale(int percent) => SnapTo(percent, 80, 100, 120, 140);
    static int SnapTouchOpacity(int percent) => SnapTo(percent, 20, 34, 50, 65);
    static int SnapTouchLookSpeed(int percent) => SnapTo(percent, 60, 80, 100, 120, 150);
    /// <summary>MOUSE SENSITIVITY's stops (IA.md: 25-200 %; XAG 107 asks at least half and one and a half times).</summary>
    public static readonly int[] MouseSensitivityStops = { 25, 50, 75, 100, 125, 150, 200 };
    /// <summary>CONTROLLER LOOK SPEED's stops (half to one and a half times 160°/s).</summary>
    public static readonly int[] PadLookSpeedStops = { 50, 75, 100, 125, 150 };
    /// <summary>CONTROLLER DEAD ZONE's stops: 4 % for a tight new pad to 25 % for a worn one that drifts.</summary>
    public static readonly int[] PadDeadZoneStops = { 4, 8, 12, 16, 20, 25 };
    /// <summary>VERTICAL LOOK's stops (half to one and a half times the horizontal turn).</summary>
    public static readonly int[] VerticalLookStops = { 50, 75, 100, 125, 150 };
    /// <summary>VIBRATION STRENGTH's stops.</summary>
    public static readonly int[] PadRumbleStops = { 25, 50, 75, 100 };
    /// <summary>GYRO SPEED's stops (half to twice the phone's own turn).</summary>
    public static readonly int[] GyroSpeedStops = { 50, 75, 100, 150, 200 };
    static int SnapMouseSensitivity(int percent) => SnapTo(percent, MouseSensitivityStops);
    static int SnapPadLookSpeed(int percent) => SnapTo(percent, PadLookSpeedStops);

    static int SnapTo(int value, params int[] steps)
    {
        var closest = steps[0];
        var distance = Mathf.Abs(value - closest);
        for (var i = 1; i < steps.Length; i++)
        {
            var nextDistance = Mathf.Abs(value - steps[i]);
            if (nextDistance < distance)
            {
                closest = steps[i];
                distance = nextDistance;
            }
        }
        return closest;
    }

    static int Step(int current, int[] steps, int direction)
    {
        var i = Array.IndexOf(steps, current);
        if (i < 0) i = 0;
        if (direction > 1) return steps[(i + 1) % steps.Length];
        return steps[Mathf.Clamp(i + (direction >= 0 ? 1 : -1), 0, steps.Length - 1)];
    }

    static void Save(string key, int value)
    {
        PlayerPrefs.SetInt(key, value);
        PlayerPrefs.Save();
        PushPhone();
        Changed?.Invoke();
    }

    // The phone only reads what it is pushed (research/interaction/phone/CONTRACT.md section 4); the size argument retired
    // with the fixed dot grid. Both calls do nothing when nothing changed.
    static void PushPhone()
    {
        FrontRoomsPhoneSettings.Set(PhoneTextPercent, 100, PhoneReduceEffects, PhoneSteadyWarning, PhoneHoldToRaise, PhoneMapArrow);
        FrontRoomsPhoneSettings.SetScreen(PhoneScreen);
    }

    // The system's text size on iPhone and iPad (Dynamic Type) against its default, a 17 pt body; read at launch. 1 elsewhere.
#if UNITY_IOS && !UNITY_EDITOR
    [System.Runtime.InteropServices.DllImport("__Internal")] static extern float FrontRoomsPreferredBodyPointSize();
    static float SystemTextScale() => FrontRoomsPreferredBodyPointSize() / 17f;
#else
    static float SystemTextScale() => 1f;
#endif
}
