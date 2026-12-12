// FrontRoomsPhoneGuideTests: the first-take guide on the touch layer's own marks (interaction design, 2026-12-11; game visual's
// design 17.12 of structures_assets/phone_take_shot/design.md, its numbers in 17.3-17.6, and their 12-11 19:0x calls on beat B).
// EditMode, no scene, no Play mode. Batch: -executeMethod FrontRoomsPhoneGuideTests.RunBatch -quit. Menu: FrontRooms > Tests >
// Phone Guide. What it checks (FrontRoomsPhoneGuide, pure):
//   - the timetable's constants;
//   - beat A on the iPhone 16 Pro's measured numbers (design 17.5: the shell's left edge 466.3, the lit panel 524.0-805.7, the
//     screen 874): the trio at rest 470.3-498.9, the lead under the panel at about 0.66 s, out in accent at about 0.77 s, off the
//     edge by 0.90 s, the rear gone by 1.04 s; nothing drawn over the panel but behind it; the accent on the lead only and only
//     past the panel; the second push, the still, period 2's compression without a fade, the still after three periods; ACROSS;
//     Reduce Motion (alpha only, at rest, no accent) and REDUCE FLASHING (no accent);
//   - beat B: the run kept 4 pt off USE's disc (16 Pro, 16 Pro Max, 15 Pro, 16e) and 110 pt where USE is clear (13 mini, the SE,
//     the iPads); the lead's growth, the arrivals, the accent window, the fade, the resting chevron's return, PHONE out once a
//     period, HOLD's longer cycle, Reduce Motion;
//   - the beat's moves: the deal, a touch push and its commit (beat B 0.45 s later), a key's put-away (0.40 s), a raise ending beat
//     B, End.
// ASCII only, no tuples. Nothing here makes a sound.
using System;
using System.Collections.Generic;
using System.Globalization;
using UnityEditor;
using UnityEngine;
using Mark = FrontRoomsPhoneGuide.Mark;

public static class FrontRoomsPhoneGuideTests
{
    static readonly List<string> lines = new List<string>();
    static int passed, failed;
    static float fakeNow;

    public static void RunBatch()
    {
        var ok = Run();
        EditorApplication.Exit(ok ? 0 : 1);
    }

    [MenuItem("FrontRooms/Tests/Phone Guide")]
    public static void RunFromMenu() => Run();

    static bool Run()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode)
        {
            Debug.LogWarning("[PhoneGuideTests] not run: stop Play mode first");
            return false;
        }
        lines.Clear();
        passed = failed = 0;
        var savedClock = FrontRoomsTouchMotion.EditorClock;
        try
        {
            Constants();
            BeatA();
            BeatAVariants();
            BeatB();
            Moves();
        }
        catch (Exception e)
        {
            Check(false, "no exception: " + e.GetType().Name + " " + e.Message + " " + e.StackTrace);
        }
        finally
        {
            FrontRoomsTouchMotion.EditorClock = savedClock;
            FrontRoomsPhoneGuide.End();
        }
        var verdict = (failed == 0 ? "PASS: " : "FAIL: ") + passed + " passed, " + failed + " failed";
        var report = "[PhoneGuideTests] " + verdict + "\n" + string.Join("\n", lines.ToArray());
        if (failed == 0) Debug.Log(report); else Debug.LogError(report);
        return failed == 0;
    }

    static void Check(bool ok, string what)
    {
        if (ok) passed++; else failed++;
        lines.Add((ok ? "PASS " : "FAIL ") + what);
    }

    static bool Near(double a, double b, double tolerance) => Math.Abs(a - b) <= tolerance;

    static string F(double v) => v.ToString("0.###", CultureInfo.InvariantCulture);

    // The iPhone 16 Pro of design 17.5 (film 3 f300): the shell's left edge 466.3, the lit panel 524.0-805.7, the screen 874 wide.
    static FrontRoomsPhoneGuide.TrackA Track16(bool across = false) => new FrontRoomsPhoneGuide.TrackA
    {
        TrioLeft = 466.3f + FrontRoomsPhoneGuide.ShellClip, PanelLeft = 524f, PanelRight = 805.7f, ScreenRight = 874f, Across = across
    };

    static void Constants()
    {
        Check(Near(FrontRoomsPhoneGuide.WordIn, .14, 1e-5) && Near(FrontRoomsPhoneGuide.WordRise, 6, 1e-5) && Near(FrontRoomsPhoneGuide.TrioIn, .14, 1e-5)
            && Near(FrontRoomsPhoneGuide.TrioSlide, 5, 1e-5) && Near(FrontRoomsPhoneGuide.PushAt, .24, 1e-5) && Near(FrontRoomsPhoneGuide.Run, .70, 1e-5)
            && Near(FrontRoomsPhoneGuide.Stagger, .05, 1e-5) && Near(FrontRoomsPhoneGuide.PushEvery, 1.40, 1e-5) && Near(FrontRoomsPhoneGuide.StillAt, 2.80, 1e-5)
            && Near(FrontRoomsPhoneGuide.Period, 5.20, 1e-5) && FrontRoomsPhoneGuide.Periods == 3,
            "17.6, beat A: word 0.14 s and 6 pt, trio 0.14 s and 5 pt, push at 0.24 s over 0.70 s 0.05 s apart, again at 1.40, still at 2.80, period 5.20, three");
        Check(Near(FrontRoomsPhoneGuide.Size, 1.25, 1e-5) && Near(FrontRoomsPhoneGuide.PitchRest, 9.4, 1e-5) && Near(FrontRoomsPhoneGuide.PitchTight, 6.9, 1e-5)
            && Near(FrontRoomsPhoneGuide.HiddenRun, 40, 1e-5) && Near(FrontRoomsPhoneGuide.WordGap, 8, 1e-5) && Near(FrontRoomsPhoneGuide.ShellClip, 4, 1e-5),
            "17.5 and 17.6: 1.25 x, pitch 9.4 at rest and 6.9 compressed, 40 pt behind the panel, the word 8 pt left of the shell, the clip 4 pt in");
        Check(Near(FrontRoomsPhoneGuide.CycleB, 1.40, 1e-5) && Near(FrontRoomsPhoneGuide.ArriveB, .55, 1e-5) && Near(FrontRoomsPhoneGuide.LeadGrow, .10, 1e-5)
            && Near(FrontRoomsPhoneGuide.AccentB, .65, 1e-5) && Near(FrontRoomsPhoneGuide.AccentEndB, .79, 1e-5) && Near(FrontRoomsPhoneGuide.FadeEndB, .91, 1e-5)
            && Near(FrontRoomsPhoneGuide.RestIn, .14, 1e-5) && Near(FrontRoomsPhoneGuide.HoldLonger, .6, 1e-5) && Near(FrontRoomsPhoneGuide.StillB, 2.4, 1e-5)
            && Near(FrontRoomsPhoneGuide.TrackB, 110, 1e-5) && Near(FrontRoomsPhoneGuide.TrackB, FrontRoomsPhoneGesture.CommitPoints, 1e-5),
            "17.6 and 12-11 19:0x, beat B: cycle 1.40 s, arrive 0.55 s, the lead grows over 0.10 s, accent 0.65-0.79, fade to 0.91, rest back in 0.14 s, HOLD + 0.6 s, still 2.4 s, the run the commit distance (110)");
        Check(Near(FrontRoomsPhoneGuide.AfterTouchCommit, .45, 1e-5) && Near(FrontRoomsPhoneGuide.AfterKeyCommit, .40, 1e-5) && Near(FrontRoomsPhoneGuide.RedealWait, .3, 1e-5)
            && Near(FrontRoomsPhoneGuide.Out, .10, 1e-5) && Near(FrontRoomsPhoneGuide.ReducedFade, .108, 1e-5),
            "17.3: beat B 0.45 s after a touch commit and 0.40 s after a key's, dealt again 0.3 s after the way back, out in 0.10 s, Reduce Motion's 108 ms");
    }

    static readonly Mark[] trio = new Mark[3];

    static void BeatA()
    {
        var g = Track16();
        float wa, wd;
        FrontRoomsPhoneGuide.PoseA(30f, g, false, false, out wa, out wd, trio);
        var left = trio[2].X - FrontRoomsPhoneGuide.HalfWidth;
        var right = trio[0].X + FrontRoomsPhoneGuide.HalfWidth;
        Check(Near(left, 470.3, .05) && Near(right, 498.9, .2) && trio[0].Alpha > .999f && wa > .999f,
            "16 Pro, beat A at rest (the still): the trio " + F(left) + "-" + F(right) + " (design 17.5: 470.3-498.8), the word in");

        // The lead's moments: wholly under the panel, out past it (in accent), off the screen's edge; the rear gone.
        float under = -1f, outAt = -1f, offAt = -1f, rearGone = -1f;
        var overPanel = false;
        var accentElsewhere = false;
        for (var i = 0; i <= 140; i++)
        {
            var t = i / 100f;
            FrontRoomsPhoneGuide.PoseA(t, g, false, false, out wa, out wd, trio);
            var lead = trio[0];
            if (under < 0f && lead.Behind) under = t;
            if (outAt < 0f && lead.Accent) outAt = t;
            if (offAt < 0f && t > .5f && lead.Alpha > 0f && lead.X - FrontRoomsPhoneGuide.HalfWidth >= 874f) offAt = t;
            if (offAt < 0f && t > .5f && lead.Alpha <= 0f) offAt = t;
            if (rearGone < 0f && t > .5f && trio[2].Alpha <= 0f) rearGone = t;
            for (var j = 0; j < 3; j++)
            {
                var m = trio[j];
                if (m.Alpha <= 0f || m.Behind) continue;
                if (m.X > 524f + FrontRoomsPhoneGuide.HalfWidth + .01f && m.X < 805.7f - FrontRoomsPhoneGuide.HalfWidth - .01f) overPanel = true;
                if (m.Accent && (j != 0 || m.X < 805.7f - FrontRoomsPhoneGuide.HalfWidth - .01f)) accentElsewhere = true;
            }
        }
        Check(Near(under, .66, .03), "16 Pro: the lead is wholly under the lit panel at " + F(under) + " s (design 17.6: on the left plastic to 0.64)");
        Check(Near(outAt, .77, .03), "16 Pro: the lead comes out past the panel in accent at " + F(outAt) + " s (design 17.6: 0.79)");
        Check(Near(offAt, .90, .03), "16 Pro: the lead is off the screen's edge by " + F(offAt) + " s (design 17.6: about 0.90)");
        Check(Near(rearGone, 1.05, .02), "16 Pro: the rear is gone by " + F(rearGone) + " s (design 17.6: by 1.04)");
        Check(!overPanel, "16 Pro: nothing of the trio is drawn over the lit panel; there it is behind it (the clips' rule)");
        Check(!accentElsewhere, "the accent is the lead's alone, and only once it has come out past the panel");

        FrontRoomsPhoneGuide.PoseA(.07f, g, false, false, out wa, out wd, trio);
        Check(wa > .3f && wa < 1f && wd > 0f && wd < 6f && trio[0].Alpha > 0f && trio[0].Alpha < 1f && trio[0].X < FrontRoomsPhoneGuide.TightX(g, 0),
            "beat A arrives: PUT AWAY fading in and rising (drop " + F(wd) + " pt), the trio fading in at its start pose sliding from the left");
        FrontRoomsPhoneGuide.PoseA(.20f, g, false, false, out wa, out wd, trio);
        Check(Near(trio[0].X, FrontRoomsPhoneGuide.TightX(g, 0), 1e-3) && Near(trio[2].X, FrontRoomsPhoneGuide.TightX(g, 2), 1e-3) && trio[1].Alpha > .999f,
            "beat A holds 0.14-0.24 s at the start pose, compressed (pitch 6.9)");
        FrontRoomsPhoneGuide.PoseA(1.20f, g, false, false, out wa, out wd, trio);
        Check(trio[0].Alpha <= 0f && trio[1].Alpha <= 0f && trio[2].Alpha <= 0f && wa > .999f && wd < 1e-3, "1.04-1.40 s: the trio gone, PUT AWAY stays still");
        FrontRoomsPhoneGuide.PoseA(1.40f + .20f, g, false, false, out wa, out wd, trio);
        Check(Near(trio[0].X, FrontRoomsPhoneGuide.TightX(g, 0), 1e-3) && trio[0].Alpha > .999f, "the second push holds at the start pose at 1.60 s");
        FrontRoomsPhoneGuide.PoseA(3.5f, g, false, false, out wa, out wd, trio);
        Check(Near(trio[0].X, FrontRoomsPhoneGuide.RestX(g, 0), 1e-3) && trio[0].Alpha > .999f && !trio[0].Accent, "2.80-5.20 s: the still, the trio at rest");
        FrontRoomsPhoneGuide.PoseA(5.20f + .07f, g, false, false, out wa, out wd, trio);
        Check(trio[0].Alpha > .999f && trio[0].X < FrontRoomsPhoneGuide.RestX(g, 0) && trio[0].X > FrontRoomsPhoneGuide.TightX(g, 0),
            "period 2's first push compresses the rest pose without a fade");
        FrontRoomsPhoneGuide.PoseA(20f, g, false, false, out wa, out wd, trio);
        Check(Near(trio[1].X, FrontRoomsPhoneGuide.RestX(g, 1), 1e-3) && trio[1].Alpha > .999f, "after three periods (15.6 s) the still stays until beat A ends");
        FrontRoomsPhoneGuide.PoseA(-.1f, g, false, false, out wa, out wd, trio);
        Check(wa <= 0f && trio[0].Alpha <= 0f, "before its clock (a re-deal's 0.3 s) beat A draws nothing");
    }

    static void BeatAVariants()
    {
        float wa, wd;
        var rm = true;
        var anyAccent = false;
        var moved = false;
        for (var i = 0; i <= 300; i++)
        {
            var t = i / 20f;
            FrontRoomsPhoneGuide.PoseA(t, Track16(), true, false, out wa, out wd, trio);
            for (var j = 0; j < 3; j++)
            {
                if (trio[j].Accent) anyAccent = true;
                if (!Near(trio[j].X, FrontRoomsPhoneGuide.RestX(Track16(), j), 1e-3)) moved = true;
            }
            if (wd != 0f) rm = false;
        }
        FrontRoomsPhoneGuide.PoseA(.05f, Track16(), true, false, out wa, out wd, trio);
        var mid = wa;
        FrontRoomsPhoneGuide.PoseA(.11f, Track16(), true, false, out wa, out wd, trio);
        Check(rm && !anyAccent && !moved && mid > 0f && mid < 1f && wa > .999f && trio[0].Alpha > .999f,
            "Reduce Motion: PUT AWAY and the trio at rest, alpha in over 108 ms, no rise, no run, no accent");
        var flash = false;
        for (var i = 0; i <= 140; i++)
        {
            FrontRoomsPhoneGuide.PoseA(i / 100f, Track16(), false, true, out wa, out wd, trio);
            if (trio[0].Accent) flash = true;
        }
        Check(!flash, "REDUCE FLASHING: the lead never turns accent");
        // ACROSS: one track over the glass, the accent past the panel's right edge, off the screen's edge by about 0.90 s.
        var g = Track16(true);
        float offAt = -1f, litAt = -1f;
        var behind = false;
        for (var i = 0; i <= 140; i++)
        {
            var t = i / 100f;
            FrontRoomsPhoneGuide.PoseA(t, g, false, false, out wa, out wd, trio);
            if (trio[0].Behind) behind = true;
            if (litAt < 0f && trio[0].Accent) litAt = t;
            if (offAt < 0f && t > .5f && (trio[0].Alpha <= 0f || trio[0].X - FrontRoomsPhoneGuide.HalfWidth >= 874f)) offAt = t;
        }
        Check(!behind && Near(offAt, .90, .03) && litAt > .5f && litAt < offAt,
            "ACROSS: the trio runs over the glass (never behind it), accent from the panel's right edge at " + F(litAt) + " s, off the edge by " + F(offAt) + " s");
    }

    static readonly Mark[] trail = new Mark[3];

    static void BeatB()
    {
        // The run per device (L2's row, USE's centre and disc at 100 %): kept 4 pt off USE where the row meets its disc.
        var r16 = FrontRoomsPhoneGuide.RunB(874f, 104f, 15.5f, new Vector2(740f, 140f), 36f);
        var rMax = FrontRoomsPhoneGuide.RunB(956f, 123f, 15.5f, new Vector2(822f, 140f), 36f);
        var r15 = FrontRoomsPhoneGuide.RunB(852f, 99.5f, 15.5f, new Vector2(721f, 140f), 36f);
        var r16e = FrontRoomsPhoneGuide.RunB(844f, 98f, 15.5f, new Vector2(725f, 140f), 36f);
        var rMini = FrontRoomsPhoneGuide.RunB(812.5f, 90.5f, 15.5f, new Vector2(690.5f, 140f), 36f);
        var rSe = FrontRoomsPhoneGuide.RunB(667f, 193f, 15.5f, new Vector2(595f, 119f), 36f);
        var rPad = FrontRoomsPhoneGuide.RunB(1180f, 248.2f, 15.5f, new Vector2(1090.4f, 156.6f), 43.2f);
        Check(r16 < 110f && r16 > 70f && rMax < r16 && r15 < 110f && r16e < 110f, "beat B's run kept 4 pt off USE's disc: 16 Pro " + F(r16) + ", 16 Pro Max "
            + F(rMax) + ", 15 Pro " + F(r15) + ", 16e " + F(r16e) + " pt in from the chevron");
        Check(Near(rMini, 110, 1e-3) && Near(rSe, 110, 1e-3) && Near(rPad, 110, 1e-3), "beat B's run is the commit distance where USE is clear: 13 mini, SE, iPad Air 11");
        foreach (var r in new[] { r16, rMax, r15, r16e })
        {
            // The lead's arrival box against USE's disc (centre and radius per device above): checked on the 16 Pro's numbers.
            if (!Near(r, r16, 1e-4)) continue;
            var leadX = 874f - 15.5f - r;
            var dx = Mathf.Max(0f, Mathf.Abs(leadX - 740f) - FrontRoomsPhoneGuide.HalfWidth);
            var dy = Mathf.Max(0f, Mathf.Abs(104f - 140f) - 8.5f);
            Check(Mathf.Sqrt(dx * dx + dy * dy) >= 36f + 3.99f, "16 Pro: the lead at the run's end stays 4 pt off USE's disc");
        }

        var restX = -15.5f;
        var run = 110f;
        var lead = FrontRoomsPhoneGuide.WordLeadB;
        float rest;
        bool word;
        FrontRoomsPhoneGuide.PoseB(.05f, false, false, false, restX, run, trail, out rest, out word);
        Check(!word && rest > .999f && trail[0].Alpha <= 0f && Near(lead, .10, 1e-5), "each period opens with PHONE going out for 0.10 s, the resting chevron home, no trail yet");
        FrontRoomsPhoneGuide.PoseB(lead, false, false, false, restX, run, trail, out rest, out word);
        Check(Near(trail[0].X, restX, 1e-3) && Near(trail[0].Size, 1, 1e-3) && trail[0].Alpha > .999f && rest <= 0f && !word && trail[1].Alpha <= 0f,
            "beat B at 0: the resting chevron is the lead (it takes the rest's place at 1.0 x), the others not born, PHONE out");
        FrontRoomsPhoneGuide.PoseB(lead + .10f, false, false, false, restX, run, trail, out rest, out word);
        Check(Near(trail[0].Size, 1.25, 1e-3) && trail[1].Alpha > 0f && trail[2].Alpha <= 0f, "at 0.10 s the lead has grown to 1.25 x, the second is born, the third not yet");
        FrontRoomsPhoneGuide.PoseB(lead + .66f, false, false, false, restX, run, trail, out rest, out word);
        Check(Near(trail[0].X, restX - run, .05) && Near(trail[1].X, restX - run + 9.4f, .05) && Near(trail[2].X, restX - run + 18.8f, .3) && trail[0].Accent && !trail[1].Accent,
            "by 0.65 s all three have arrived at the rest pitch behind the lead, which is in accent");
        FrontRoomsPhoneGuide.PoseB(lead + .85f, false, false, false, restX, run, trail, out rest, out word);
        var fading = trail[0].Alpha;
        FrontRoomsPhoneGuide.PoseB(lead + .92f, false, false, false, restX, run, trail, out rest, out word);
        Check(fading > 0f && fading < 1f && trail[0].Alpha <= .001f && rest > 0f && rest < 1f, "0.79-0.91 s the trail fades; from 0.91 the resting chevron fades back in");
        FrontRoomsPhoneGuide.PoseB(lead + 1.10f, false, false, false, restX, run, trail, out rest, out word);
        Check(rest > .999f && !word, "the rest is back by 1.05 s; PHONE stays out through both cycles");
        FrontRoomsPhoneGuide.PoseB(lead + 2.9f, false, false, false, restX, run, trail, out rest, out word);
        Check(word && rest > .999f && trail[0].Alpha <= 0f, "the period's still (2.80-5.20 s): L2 alone, PHONE back");
        FrontRoomsPhoneGuide.PoseB(5.3f + lead + .2f, false, false, false, restX, run, trail, out rest, out word);
        Check(!word && trail[0].Alpha > 0f, "period 2: PHONE out again once, the trail runs");
        FrontRoomsPhoneGuide.PoseB(lead + 1.2f, true, false, false, restX, run, trail, out rest, out word);
        var holdAccent = trail[0].Accent;
        Check(holdAccent && Near(FrontRoomsPhoneGuide.CycleLengthB(true), 2.0, 1e-5) && Near(FrontRoomsPhoneGuide.PeriodB(true), 6.5, 1e-5)
            && Near(FrontRoomsPhoneGuide.PeriodB(false), 5.3, 1e-5),
            "HOLD: the lead holds in accent 0.6 s longer (1.20 s still lit), a 2.0 s cycle, a 6.5 s period (5.3 s without HOLD, with PHONE's 0.10 s lead-in)");
        FrontRoomsPhoneGuide.PoseB(lead + .70f, false, false, true, restX, run, trail, out rest, out word);
        Check(!trail[0].Accent, "REDUCE FLASHING: no accent on beat B's lead");
        FrontRoomsPhoneGuide.PoseB(.05f, false, true, false, restX, run, trail, out rest, out word);
        var a0 = trail[0].Alpha;
        FrontRoomsPhoneGuide.PoseB(1f, false, true, false, restX, run, trail, out rest, out word);
        Check(a0 > 0f && a0 < 1f && trail[0].Alpha > .999f && Near(trail[0].X, restX - run - 2f, 1e-3) && rest > .999f && word && !trail[0].Accent,
            "Reduce Motion: the trio at rest just past the run's end, alpha only; the resting chevron and PHONE stay");
    }

    static void Moves()
    {
        FrontRoomsTouchMotion.EditorClock = () => fakeNow;
        fakeNow = 100f;
        FrontRoomsPhoneGuide.Deal(FrontRoomsPhoneGuide.Beat.PutAway, fakeNow);
        Check(FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.PutAway && Near(FrontRoomsPhoneGuide.Clock, 0, 1e-4), "the take's deal: beat A, its clock at 0");
        fakeNow = 103f;
        FrontRoomsPhoneGuide.OnAsideDragStarted();
        Check(FrontRoomsPhoneGuide.Pushing, "a touch push on beat A: it goes out (Pushing)");
        FrontRoomsPhoneGuide.OnLowerStarted();
        Check(FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.BringBack && Near(FrontRoomsPhoneGuide.ClockFrom, 103.45, 1e-3) && !FrontRoomsPhoneGuide.Pushing,
            "the push's commit: beat B, 0.45 s after the commit (clock from " + F(FrontRoomsPhoneGuide.ClockFrom) + ")");
        FrontRoomsPhoneGuide.OnRaiseStarted();
        Check(FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.None, "a raise answers beat B: the guide ends");
        FrontRoomsPhoneGuide.Deal(FrontRoomsPhoneGuide.Beat.PutAway, fakeNow);
        fakeNow = 104f;
        FrontRoomsPhoneGuide.OnLowerStarted();
        Check(FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.BringBack && Near(FrontRoomsPhoneGuide.ClockFrom, 104.40, 1e-3),
            "a key's, a pad's or RUN's put-away: beat B 0.40 s later");
        FrontRoomsPhoneGuide.OnLowerStarted();
        Check(Near(FrontRoomsPhoneGuide.ClockFrom, 104.40, 1e-3), "a lower outside beat A deals nothing");
        FrontRoomsPhoneGuide.OnAsideDragStarted();
        Check(!FrontRoomsPhoneGuide.Pushing, "a push outside beat A is not beat A's");
        FrontRoomsPhoneGuide.End();
        Check(FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.None, "End: nothing taught");
        FrontRoomsPhoneGuide.Deal(FrontRoomsPhoneGuide.Beat.BringBack, fakeNow);
        Check(FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.BringBack, "a take that left the phone away deals beat B at once");
        FrontRoomsPhoneGuide.End();
    }
}
