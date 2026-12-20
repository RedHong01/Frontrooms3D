using UnityEngine;

/// <summary>
/// TR17, the phone map's legend (交互设计 side session interaction_map, 2026-12-17; 教程设计's second teaching review,
/// research/tutorial/10_proposal.md section 15 and 20_requests.md TR17, done on Red's 12-17 "开子对话做最急的 5 条"). Players took
/// the plan's YOU ARE HERE ring, drawn where the paper hangs, for themselves (Jinqi 12-07 "圆圈是什么意思"; 12-06 "我不知道我在哪",
/// twice). So the plan's spot is drawn with the plan glyph (FrontRoomsPhoneMapDots.PlanGlyph, the Map key's floor plan), the
/// facing arrow is on by default (PHONE MAP ARROW), and three rows under the floor switcher name the signs on the map's first
/// views (FrontRoomsPhoneScreens.ScreenMap): the lit room with the arrow, YOU ARE HERE; the padlock, LOCKED DOOR; the plan
/// glyph, PLAN YOU READ, or PLAN STORED where a terminal stored the plan (TW5, 2026-12-19: the reception's sign-in, an office
/// terminal's FLOOR PLAN; 教程设计's plan section 3d P5, 叙事设计's words).
/// A view is a stretch of frames with the Map up and on the glass (raised, live, not dead, no reader open). Whether a view has the
/// legend is decided as it starts and kept to its end, so the map never resizes under the player's eyes. The legend's time on
/// the glass adds up over views, runs and launches (PlayerPrefs, beside the key hints' learned flags); once past RetireAfter it
/// retires from the next view on. PHONE HINTS' ON gives it back and its OFF retires it (FrontRoomsPhoneHints.SetPhoneHintsTaught),
/// as the playtest kit sets PHONE HINTS ON between players. Double type (D21) has room for one row at a time: the rows take
/// turns, RowSeconds each, in a band as tall as the tallest. Never in the settings preview. Nothing here reads the Relay (rule 11).
/// </summary>
internal static class FrontRoomsPhoneLegend
{
    /// <summary>Seconds the legend has stood on the glass in all views (a float), under the touch hints' prefix.</summary>
    public const string Pref = "FrontRooms.Touch.Taught.PhoneLegend";
    /// <summary>The legend retires once it has stood this long on the glass in all (a start value for the playtest).</summary>
    public const float RetireAfter = 30f;
    /// <summary>Double type: each row stands this long, then the next.</summary>
    public const float RowSeconds = 2.5f;
    /// <summary>The legend's rows: YOU ARE HERE, LOCKED DOOR, PLAN YOU READ (or PLAN STORED, TW5).</summary>
    public const int Rows = 3;

    static bool inView, legendView, dirty;
    static float total, viewSeconds;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        inView = legendView = dirty = false;
        total = viewSeconds = 0f;
    }

    /// <summary>The seconds it has stood in all, as saved (read from PlayerPrefs on every call, as the key hints' flags are).</summary>
    public static float Seconds => PlayerPrefs.GetFloat(Pref, 0f);

    /// <summary>Not yet retired: the next view gets it.</summary>
    public static bool On => Seconds < RetireAfter;

    /// <summary>It stands in the view on the glass now.</summary>
    public static bool Shows => inView && legendView;

    /// <summary>What the Map draws of it at this type scale: -1 nothing; <see cref="Rows"/> every row (single type); 0 to
    /// Rows - 1 the row whose turn it is (double type).</summary>
    public static int RowFor(int typeScale)
    {
        if (!Shows) return -1;
        return typeScale >= 2 ? (int)(viewSeconds / RowSeconds) % Rows : Rows;
    }

    /// <summary>The run's view, once a frame before it draws (FrontRoomsPhoneView.LateUpdate): whether the Map is up and on the
    /// glass, whether the last draw drew the legend (a floor with NO PLAN STORED draws none), and the frame's unscaled time.
    /// A view's start decides the legend for that view; its end writes the time (no Save: that waits, as the hints' does).</summary>
    public static void Tick(bool mapShown, bool drawn, float dt)
    {
        if (mapShown && !inView)
        {
            total = Seconds;
            legendView = total < RetireAfter;
            viewSeconds = 0f;
        }
        else if (!mapShown && inView && dirty)
        {
            PlayerPrefs.SetFloat(Pref, total);
            dirty = false;
        }
        inView = mapShown;
        if (!inView || !legendView || !drawn || dt <= 0f) return;
        viewSeconds += dt;
        total += dt;
        dirty = true;
    }

    /// <summary>PHONE HINTS' write (FrontRoomsPhoneHints.SetPhoneHintsTaught): learned (OFF) retires the legend, not learned (ON)
    /// gives it back with its whole time. A view under way keeps what it showed (the settings sheet pauses the run, so none is).</summary>
    public static void SetTaught(bool learned)
    {
        total = learned ? RetireAfter : 0f;
        dirty = false;
        PlayerPrefs.SetFloat(Pref, total);
    }
}
