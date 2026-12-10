using UnityEngine;

/// <summary>
/// The pad notice's curves (FrontRoomsPadNotice; A89 piece 2, the connected-pad card): the every-screen rule's card deal,
/// ESC 2 (Red 2026-12-05 18:43:46, "吧所有都改了，手机的还有其他screen得也是按照这个底层motion design 逻辑（板式照旧"), as
/// 交互设计 wrote it in ~/FrontRoomsInteractionWork/settings_motion/esc/design/DESIGN.md section 11 and as the desktop screens
/// already build it (FrontRooms3DGame.CardIn / CardOut, the title prompt's cards; the touch layer's A89 piece 1 card,
/// FrontRoomsTouchControlsView.TickControlsSwitch). The notice is "a lone card" (section 11 rule 3), so it is ONE card: no
/// stagger, no landing tick (the tick is a list divider's, and a card on the HUD has none). The numbers here are the game's own,
/// copied rather than called (FrontRooms3DGame's are private to 关卡设计's file), so the card moves exactly as every other screen:
///  - in: the first card's start 0.04 s after the switch clock, x = 2.34 % of the card's width (24 px of the settings list's 1026)
///    x (1 - OutQuart(u / 0.14)), alpha OutCubic(u / 0.10) as plain alpha (SPEC 7.12: the deal is written as alpha);
///  - out: right from where it stands, x0 + 1.75 % of its width (18 of 1026) over 0.05 s, linear, alpha a0 (1 - u / 0.05)^2.5;
///  - turned back (a Show while it leaves; section 4.1 mid-motion): x0 to 0 over 0.14 s OutQuart, alpha to 1 over 0.10 s OutCubic;
///  - Reduce Motion (CAMERA MOTION 0 %, iOS Reduce Motion; section 11 rule 6): nothing moves; in Pa(OutCubic((t - 0.02) / 0.10)),
///    out Pa(a0^(1/2.2) (1 - OutCubic(u / 0.06))), Pa = what the eye reads as an alpha (seen^2.2: the canvas blends in linear light,
///    the desktop sheet's Pa, SPEC 2.6, as FrontRooms3DGame.CardPa).
/// The clock: t is seconds since the switch clock started, which starts a frame early (min(dt, 1/60 s)), so the frame of the call
/// already draws its first step (SPEC 7.1). Photosensitive limits: nothing here flashes; the card is a small part of the screen and
/// its alpha only rises once and falls once per notice. Pure functions, no state, no allocation.
/// </summary>
public static class FrontRoomsPadNoticeMotion
{
    /// <summary>The in and out distances as a share of the card's own width (DESIGN.md section 11 rules 3 and 4: 2.34 % and 1.75 %,
    /// the sheet's 24 px and 18 px of its 1026 px list).</summary>
    public const float InShare = 24f / 1026f, OutShare = 18f / 1026f;
    /// <summary>In: the card's start after the switch clock, its x ease and its alpha ease (seconds).</summary>
    public const float InAt = .04f, InX = .14f, InA = .10f;
    /// <summary>Out: the leave's length (seconds).</summary>
    public const float OutS = .05f;
    /// <summary>Turned back mid-leave: the x and alpha eases (seconds; section 4.1, "x0 -> 0 over 0.14 s OutQuart, alpha -> 1 over
    /// 0.10 s OutCubic").</summary>
    public const float BackX = .14f, BackA = .10f;
    /// <summary>Reduce Motion: in from 0.02 s over 0.10 s, out over 0.06 s (section 11 rule 6; SPEC 7.11).</summary>
    public const float ReducedInAt = .02f, ReducedInS = .10f, ReducedOutS = .06f;

    public static float OutCubic(float t) { t = Mathf.Clamp01(t); var u = 1f - t; return 1f - u * u * u; }

    public static float OutQuart(float t) { t = Mathf.Clamp01(t); var u = 1f - t; return 1f - u * u * u * u; }

    /// <summary>What the eye reads, as an alpha (the canvas blends in linear light; FrontRooms3DGame.CardPa).</summary>
    public static float Pa(float seen) => Mathf.Pow(Mathf.Clamp01(seen), 2.2f);

    /// <summary>Pa's inverse: the share seen at an alpha.</summary>
    public static float Seen(float alpha) => Mathf.Pow(Mathf.Clamp01(alpha), 1f / 2.2f);

    /// <summary>The card arriving, t seconds after the switch clock started: its x offset from rest (canvas units, to the right)
    /// and its alpha. width is the card's width in canvas units.</summary>
    public static void In(float t, float width, bool reduced, out float x, out float alpha)
    {
        if (reduced)
        {
            x = 0f;
            alpha = Pa(OutCubic((t - ReducedInAt) / ReducedInS));
            return;
        }
        var u = t - InAt;
        x = width * InShare * (1f - OutQuart(u / InX));
        alpha = u <= 0f ? 0f : OutCubic(u / InA);
    }

    /// <summary>When the card has arrived (x at rest and alpha 1), seconds after the switch clock started.</summary>
    public static float InSeconds(bool reduced) => reduced ? ReducedInAt + ReducedInS : InAt + Mathf.Max(InX, InA);

    /// <summary>The card leaving right from x0 and a0, u seconds after its leave started.</summary>
    public static void Out(float u, float width, bool reduced, float x0, float a0, out float x, out float alpha)
    {
        if (reduced)
        {
            x = x0;
            alpha = Pa(Seen(a0) * (1f - OutCubic(u / ReducedOutS)));
            return;
        }
        var t = Mathf.Clamp01(u / OutS);
        x = x0 + width * OutShare * t;
        alpha = Mathf.Clamp01(a0) * Mathf.Pow(1f - t, 2.5f);
    }

    /// <summary>How long a leave takes.</summary>
    public static float OutSeconds(bool reduced) => reduced ? ReducedOutS : OutS;

    /// <summary>The card turned back while it left (a new Show), u seconds after the turn, from x0 and a0 to rest.</summary>
    public static void Back(float u, bool reduced, float x0, float a0, out float x, out float alpha)
    {
        // x eases home either way (under Reduce Motion nothing moved, so x0 is already 0); Reduce Motion fades by what is seen
        x = x0 * (1f - OutQuart(u / BackX));
        alpha = reduced ? Pa(Mathf.Lerp(Seen(a0), 1f, OutCubic((u - ReducedInAt) / ReducedInS))) : Mathf.Lerp(Mathf.Clamp01(a0), 1f, OutCubic(u / BackA));
    }

    /// <summary>How long a turn back takes.</summary>
    public static float BackSeconds(bool reduced) => reduced ? Mathf.Max(BackX, ReducedInAt + ReducedInS) : Mathf.Max(BackX, BackA);

    /// <summary>When a notice of <paramref name="seconds"/> starts to leave, after its switch clock started: the leave ends at
    /// <paramref name="seconds"/>, so the card is gone when the flash line it replaces would have been (FrontRoomsInput.NoticeSeconds,
    /// 2.5 s: "hold about as long as ChangeLine").</summary>
    public static float LeaveAt(float seconds, bool reduced) => Mathf.Max(0f, seconds - OutSeconds(reduced));
}
