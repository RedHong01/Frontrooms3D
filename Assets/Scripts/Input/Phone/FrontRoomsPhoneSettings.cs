using System;
using UnityEngine;

/// <summary>PHONE SCREEN (设置菜单 IA section 8.2, 12-04 00:27): AUTO follows the room (look B when its lamps are off),
/// LIGHT keeps look A and DARK look B in every room, the docked screen too (PHONE_SCREEN_SPEC.md section 2.2).</summary>
public enum FrontRoomsPhoneScreenLook { Auto, Light, Dark }

/// <summary>
/// The player phone's settings (system spec player_phone.md section 11; 交互设计's CONTRACT.md section 4, 2026-12-03).
/// 设置菜单与画质预设's FrontRoomsSettings owns the values and PlayerPrefs and pushes them here with <see cref="Set"/> and
/// <see cref="SetScreen"/> at load and on every change; the phone only reads them. Until that line wires its rows, the
/// defaults hold (100 %, effects on, flicker warning, TOGGLE, the facing arrow (on since TR17, 2026-12-17), AUTO). On the
/// fixed dot grid (12-04, PHONE_SCREEN_SPEC.md sections 3 and 9) REDUCE SCREEN EFFECTS gives the steady low warning, the
/// docked charging bar as a still outline and the A/B swap as a crossfade; REDUCE FLASHING (FrontRoomsSettings.ReduceFlashing)
/// also gives the steady warning and stills the docked bar (IA section 8.2).
/// </summary>
public static class FrontRoomsPhoneSettings
{
    /// <summary>PHONE TEXT SIZE, 100..200 %: scales the screen's dot; the layout is the same 144 x 192 dots at every step.
    /// 100 % is the XAG 101 body height on a desktop's view; the dot stops where the glass fills the height it may take
    /// (spec section 3.2: every iPhone held sideways is there at 100 %), and a step above 100 % that asks for over 2 % more
    /// draws double type at that dot (spec section 3.4; D21, option C), so the steps from there draw the same
    /// (FrontRoomsPhoneView.TextSteps and DoubleTypeStep).</summary>
    public static int TextPercent { get; private set; } = 100;
    /// <summary>PHONE SIZE, 80..130 %: retired with the fixed grid (spec section 3.3: it merges into PHONE TEXT SIZE). The
    /// value is kept so a stored one does no harm; nothing reads it.</summary>
    public static int SizePercent { get; private set; } = 100;
    /// <summary>REDUCE SCREEN EFFECTS: the low warning a steady dim, the docked charging bar a still outline, the A/B swap
    /// a 0.4 s crossfade (spec section 9).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool ReduceEffects { get; private set; }
    /// <summary>The low warning dims the backlight once, smoothly, instead of a two-frame flicker.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool SteadyWarning { get; private set; }
    /// <summary>RAISE PHONE: HOLD (up while held) instead of TOGGLE.</summary>
    public static bool HoldToRaise { get; private set; }
    /// <summary>PHONE MAP ARROW: the facing arrow in the current room (the assist A66 offered; on by default since TR17,
    /// 2026-12-17: the player's own mark, named by the map's legend, FrontRoomsPhoneLegend).</summary>
    public static bool MapArrow { get; private set; } = true;
    /// <summary>PHONE SCREEN: AUTO (default), LIGHT or DARK. FrontRoomsPhone.ScreenDark gives the look it resolves to.</summary>
    public static FrontRoomsPhoneScreenLook Screen { get; private set; } = FrontRoomsPhoneScreenLook.Auto;

    /// <summary>Bumped on every change: the phone's view rebuilds its layout when it moves.</summary>
    public static int Version { get; private set; }
    public static event Action Changed;

    // [Preserve] on the five 游戏视觉's body binds by name (FrontRoomsPhoneBody.CoreLink: EffectsOff, WarningSteady and MotionOff,
    // and ReduceEffects and SteadyWarning where the first two are missing): iOS strips managed code at Low, and a member only
    // reflection reads may go (FrontRoomsMapWorld.KeepClearAtStart's convention).
    /// <summary>REDUCE SCREEN EFFECTS alone: 游戏视觉's body crossfades the A/B swap and its cradle draws the charging bar
    /// as an outline (spec section 9).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool EffectsOff => ReduceEffects;
    /// <summary>Nothing on the phone moves for show: the docked screen's charging bar stands still as an outline. Either
    /// switch.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool MotionOff => ReduceEffects || FrontRoomsSettings.ReduceFlashing;
    /// <summary>The steady dim instead of the flicker: its own switch, REDUCE SCREEN EFFECTS or REDUCE FLASHING (spec
    /// section 9 and IA section 8.2 agree; until 12-04 REDUCE SCREEN EFFECTS alone still flickered).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool WarningSteady => SteadyWarning || ReduceEffects || FrontRoomsSettings.ReduceFlashing;

    /// <summary>One call for all six values (设置菜单's IA.md section 8.3 names). Out-of-range values are clamped.</summary>
    public static void Set(int textPercent, int sizePercent, bool reduceEffects, bool steadyWarning, bool holdToRaise, bool mapArrow)
    {
        textPercent = Mathf.Clamp(textPercent, 100, 200);
        sizePercent = Mathf.Clamp(sizePercent, 80, 130);
        if (textPercent == TextPercent && sizePercent == SizePercent && reduceEffects == ReduceEffects && steadyWarning == SteadyWarning
            && holdToRaise == HoldToRaise && mapArrow == MapArrow) return;
        TextPercent = textPercent;
        SizePercent = sizePercent;
        ReduceEffects = reduceEffects;
        SteadyWarning = steadyWarning;
        HoldToRaise = holdToRaise;
        MapArrow = mapArrow;
        Version++;
        if (Changed != null) Changed();
    }

    /// <summary>PHONE SCREEN's value (a row of its own, 设置菜单 12-04): bumps <see cref="Version"/> and fires
    /// <see cref="Changed"/> when it changes.</summary>
    public static void SetScreen(FrontRoomsPhoneScreenLook look)
    {
        if (look < FrontRoomsPhoneScreenLook.Auto || look > FrontRoomsPhoneScreenLook.Dark) look = FrontRoomsPhoneScreenLook.Auto;
        if (look == Screen) return;
        Screen = look;
        Version++;
        if (Changed != null) Changed();
    }

    /// <summary>Back to the defaults (tests and a settings reset).</summary>
    public static void ResetToDefaults()
    {
        Set(100, 100, false, false, false, true);
        SetScreen(FrontRoomsPhoneScreenLook.Auto);
    }
}
