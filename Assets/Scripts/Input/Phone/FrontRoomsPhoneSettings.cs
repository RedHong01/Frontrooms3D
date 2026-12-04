using System;
using UnityEngine;

/// <summary>
/// The player phone's settings (system spec player_phone.md section 11; 交互设计's CONTRACT.md section 4, 2026-12-03).
/// 设置菜单与画质预设's FrontRoomsSettings owns the values and PlayerPrefs and pushes them here with <see cref="Set"/> at load
/// and on every change; the phone only reads them. Until that line wires its rows, the defaults hold (100 %, 100 %, effects
/// on, flicker warning, TOGGLE, no facing arrow). REDUCE FLASHING (FrontRoomsSettings.ReduceFlashing) also gives the steady
/// warning and takes the flicker away, as the spec's P2 and P4 ask, and stills the docked screen's charging chase; the
/// scanlines and glare are REDUCE SCREEN EFFECTS' alone (IA section 8.2; review 12-03).
/// </summary>
public static class FrontRoomsPhoneSettings
{
    /// <summary>PHONE TEXT SIZE, 100..200 %: 100 % is the XAG 101 body height on the player's screen.</summary>
    public static int TextPercent { get; private set; } = 100;
    /// <summary>PHONE SIZE, 80..130 %: the raised phone's height; text size is separate.</summary>
    public static int SizePercent { get; private set; } = 100;
    /// <summary>REDUCE SCREEN EFFECTS: no scanlines, glare or flicker on the phone's screen.</summary>
    public static bool ReduceEffects { get; private set; }
    /// <summary>The low warning dims the backlight once, smoothly, instead of a two-frame flicker.</summary>
    public static bool SteadyWarning { get; private set; }
    /// <summary>RAISE PHONE: HOLD (up while held) instead of TOGGLE.</summary>
    public static bool HoldToRaise { get; private set; }
    /// <summary>PHONE MAP ARROW: the facing arrow in the current room (the assist A66 offers).</summary>
    public static bool MapArrow { get; private set; }

    /// <summary>Bumped on every change: the phone's view rebuilds its layout when it moves.</summary>
    public static int Version { get; private set; }
    public static event Action Changed;

    /// <summary>REDUCE SCREEN EFFECTS: the phone's scanlines and glare off. Its own switch only (IA section 8.2: REDUCE
    /// FLASHING gives the steady warning instead, and keeps them; review 12-03).</summary>
    public static bool EffectsOff => ReduceEffects;
    /// <summary>Nothing on the phone moves for show: the docked screen's charging chase stands still. Either switch.</summary>
    public static bool MotionOff => ReduceEffects || FrontRoomsSettings.ReduceFlashing;
    /// <summary>The steady dim instead of the flicker: its own switch or REDUCE FLASHING.</summary>
    public static bool WarningSteady => SteadyWarning || FrontRoomsSettings.ReduceFlashing;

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

    /// <summary>Back to the defaults (tests and a settings reset).</summary>
    public static void ResetToDefaults() => Set(100, 100, false, false, false, false);
}
