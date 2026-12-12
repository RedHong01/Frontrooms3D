// FrontRoomsPhoneGestureTests: A78, the phone set aside and brought back on touch (interaction design, 2026-12-05; the design is
// runs/a78/final/GESTURE_SPEC.md, the plan BUILD_BRIEF.md section 3.11). EditMode, no scene, no Play mode.
// Batch: -executeMethod FrontRoomsPhoneGestureTests.RunBatch -quit. Menu: FrontRooms > Tests > Phone Gestures.
// What it checks, against the design's own simulators (runs/a78/final/sim):
//   - the classifier (FrontRoomsPhoneGesture.ClassifyUp, ClassifyBand) and the commit rule (Commits) on every trace of
//     classifier_fix.out: the judge's 39, the reviews' R1-R7, and the fixes' C2-C7. For each: where it starts, the verdict, the
//     frame it is reached (one frame either way) and what the release does;
//   - the commit rule's caps per device (fix_numbers.out X1) and the edge commit (review C7);
//   - the release completions (OutA, InA) against the motion spec's section 1.5 checks, the key curves at 60 fps against its
//     section 1.4 table, Reduce Motion's smoothstep (section 2), and DriveLift (GESTURE_SPEC 5.2);
//   - every scenario of lifecycle_sim.out through a fake host and the view's own TickLift logic (FrontRoomsPhoneGesture.Tick):
//     each ends consistent, exactly at the rules' rest, and the invariant never has to repair Lift;
//   - Band and MarkRect per device profile against final_numbers.out F2 and fix_numbers.out X3 (PHONE's box at least 4 pt clear
//     of USE's disc: T28), the band as wide as the side inset (48 to 72 pt, 2026-12-11), and pause at the right bleed again
//     (2026-12-11; the left bleed from A91), the same with the phone up or down, hidden where the raised phone's box meets it;
//   - the glass at the right edge, as the view measures it, clear of the display's corners and cameras at every PHONE TEXT SIZE
//     step on every profile (build_now B1.4's top limit, an assert and this test in place of a branch; B1.3's lift);
//   - the touch layer's own parts: the three phone intents are one frame long (review F6), ClearTouchState lets HOLD's thumb go,
//     the speed trace, HOLD's and TOGGLE's intents through a fake host frame, and N30 marked only from the physical frame
//     (review F7).
// Traces are parallel arrays (no tuples) from the simulators' minimum-jerk strokes at 60 Hz, in double precision as Python's; the
// two rows the simulator jitters run without their jitter (their verdicts do not change). A row's routing (pause, the strip, the
// stick's side, the band's edges) is the touch layer's and is checked as the harness's region; only the plan's own pan is not
// asked of ClassifyUp (the touch layer gives a finger on the plan to the view at once, TouchOnPlan). ASCII only, no tuples (the
// landing check's editor-script rule, review F10). Nothing here makes a sound.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using Region = FrontRoomsPhoneGesture.Region;
using Verdict = FrontRoomsPhoneGesture.Verdict;

public static class FrontRoomsPhoneGestureTests
{
    const double Dt = 1.0 / 60.0;
    static readonly List<string> lines = new List<string>();
    static int passed, failed;

    public static void RunBatch()
    {
        var ok = Run();
        EditorApplication.Exit(ok ? 0 : 1);
    }

    [MenuItem("FrontRooms/Tests/Phone Gestures")]
    public static void RunFromMenu() => Run();

    static bool Run()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode || FrontRoomsHandheld.Forced)
        {
            Debug.LogWarning("[PhoneGestureTests] not run: stop Play mode and any forced-device harness first");
            return false;
        }
        lines.Clear();
        passed = failed = 0;
        try
        {
            Constants();
            JudgeRows();
            ReviewRows();
            FixRows();
            CommitCaps();
            Completions();
            KeyCurves();
            DriveLift();
            Lifecycle();
            Layouts();
            GlassClear();
            DesktopWideFrame();
            TouchLayer();
        }
        catch (Exception e)
        {
            Check(false, "no exception: " + e.GetType().Name + " " + e.Message + " " + e.StackTrace);
        }
        finally
        {
            FrontRoomsHandheld.ClearForce();
        }
        var verdict = (failed == 0 ? "PASS: " : "FAIL: ") + passed + " passed, " + failed + " failed";
        var report = "[PhoneGestureTests] " + verdict + "\n" + string.Join("\n", lines.ToArray());
        if (failed == 0) Debug.Log(report); else Debug.LogError(report);
        return failed == 0;
    }

    static void Check(bool ok, string what)
    {
        if (ok) passed++; else failed++;
        lines.Add((ok ? "PASS " : "FAIL ") + what);
    }

    static void Note(string what) => lines.Add("NOTE " + what);

    static bool Near(double a, double b, double tolerance) => Math.Abs(a - b) <= tolerance;

    static string F(double v) => v.ToString("0.###", CultureInfo.InvariantCulture);

    // =================================================================== constants (GESTURE_SPEC 4.1, the motion spec 1.4-1.5, 2)

    static void Constants()
    {
        Check(Near(FrontRoomsPhoneGesture.PushWindow, .25, 1e-5) && Near(FrontRoomsPhoneGesture.PushConeDeg, 40, 1e-5)
            && Near(FrontRoomsPhoneGesture.ListConeDeg, 30, 1e-5) && Near(FrontRoomsPhoneGesture.PlasticSlop, 8, 1e-5)
            && Near(FrontRoomsPhoneGesture.DeliberateSpeed, 90, 1e-5) && Near(FrontRoomsPhoneGesture.DeliberateWindow, .06, 1e-5),
            "constants: push window 0.25 s, cone 40 (30 on a list), plastic slop 8 pt, deliberate 90 pt/s over 60 ms");
        Check(Near(FrontRoomsPhoneGesture.BandWidthMin, 48, 1e-5) && Near(FrontRoomsPhoneGesture.BandWidthMax, 72, 1e-5)
            && Near(FrontRoomsPhoneGesture.BandSlop, 8, 1e-5) && Near(FrontRoomsPhoneGesture.BandWindow, .5, 1e-5)
            && Near(FrontRoomsPhoneGesture.BandConeDeg, 45, 1e-5) && Near(FrontRoomsPhoneGesture.BandPauseGap, 8, 1e-5)
            && Near(FrontRoomsPhoneGesture.RatchetSeconds, .4, 1e-5) && Near(FrontRoomsPhoneGesture.RatchetSpeed, -100, 1e-5),
            "constants (A94, 12-11): band 48 to 72 pt, 8 pt in 0.5 s within 45 deg, 8 pt under pause, ratchet guard 0.4 s at -100 pt/s");
        Check(Near(FrontRoomsPhoneGesture.BandWidthFor(0f), 48, 1e-5) && Near(FrontRoomsPhoneGesture.BandWidthFor(47f), 48, 1e-5)
            && Near(FrontRoomsPhoneGesture.BandWidthFor(50f), 50, 1e-5) && Near(FrontRoomsPhoneGesture.BandWidthFor(59f), 59, 1e-5)
            && Near(FrontRoomsPhoneGesture.BandWidthFor(62f), 62, 1e-5) && Near(FrontRoomsPhoneGesture.BandWidthFor(68f), 68, 1e-5)
            && Near(FrontRoomsPhoneGesture.BandWidthFor(90f), 72, 1e-5),
            "12-11: the band is the side inset, 48 to 72 pt: no inset (SE, iPads, Duo) 48, 16e 48, 13 mini 50, 15 Pro 59, 16 Pro 62, Air 68, wider 72");
        Check(Near(FrontRoomsPhoneGesture.CommitPoints, 110, 1e-5) && Near(FrontRoomsPhoneGesture.CommitShare, .35, 1e-5)
            && Near(FrontRoomsPhoneGesture.FlickPoints, 300, 1e-5) && Near(FrontRoomsPhoneGesture.FlickShare, .8, 1e-5)
            && Near(FrontRoomsPhoneGesture.EdgeCommitPoints, 8, 1e-5) && Near(FrontRoomsPhoneGesture.EdgeCommitMinTravel, 24, 1e-5)
            && Near(FrontRoomsPhoneGesture.VelocityWindow, .08, 1e-5) && Near(FrontRoomsPhoneGesture.TravelMargin, .03, 1e-5),
            "constants: commit 110 pt or 0.35 T, flick 300 pt/s or 0.8 T/s, the edge 8 pt after 24 pt, velocity over 80 ms, margin 3 %");
        Check(Near(FrontRoomsPhoneGesture.OutEndSpeed, 6.77, 1e-4) && Near(FrontRoomsPhoneGesture.InMinSeconds, .12, 1e-5)
            && Near(FrontRoomsPhoneGesture.InMaxSeconds, .35, 1e-5) && Near(FrontRoomsPhoneGesture.InMaxV, 2.5, 1e-5)
            && Near(FrontRoomsPhoneGesture.KeyAsideSeconds, .30, 1e-5) && Near(FrontRoomsPhoneGesture.KeyBackSeconds, .35, 1e-5)
            && Near(FrontRoomsPhoneGesture.ReduceKeySeconds, .20, 1e-5), "constants: the motion spec's OUT 6.77, IN 0.12-0.35 s and V 2.5, keys 0.30 / 0.35 s, Reduce 0.20 s");
    }

    // =================================================================== traces (classifier_sim.minjerk, cut_at_speed; classifier_fix.clip_at_edge)

    sealed class Trace
    {
        public readonly double[] T, X, Y;
        public readonly int N;

        public Trace(int n)
        {
            N = n;
            T = new double[n];
            X = new double[n];
            Y = new double[n];
        }
    }

    /// <summary>A minimum-jerk stroke of (dx, dy) in <paramref name="seconds"/> after <paramref name="rest"/> s still, sampled at 60 Hz
    /// from touch-down to the lift (classifier_sim.minjerk without its jitter).</summary>
    static Trace MinJerk(double x0, double y0, double dx, double dy, double seconds, double rest = 0.0)
    {
        var end = rest + seconds;
        var n = (int)Math.Round(end / Dt, MidpointRounding.ToEven);
        var tr = new Trace(n + 1);
        for (var i = 0; i <= n; i++)
        {
            var t = i * Dt;
            var s = 0.0;
            if (t > rest)
            {
                var tau = Math.Min(1.0, (t - rest) / seconds);
                s = 10 * tau * tau * tau - 15 * tau * tau * tau * tau + 6 * tau * tau * tau * tau * tau;
            }
            tr.T[i] = t;
            tr.X[i] = x0 + dx * s;
            tr.Y[i] = y0 + dy * s;
        }
        return tr;
    }

    static Trace Head(Trace tr, int count)
    {
        var n = Math.Max(1, Math.Min(tr.N, count));
        var head = new Trace(n);
        Array.Copy(tr.T, head.T, n);
        Array.Copy(tr.X, head.X, n);
        Array.Copy(tr.Y, head.Y, n);
        return head;
    }

    /// <summary>A flick lifts while still moving: the slow tail after the fastest step goes (classifier_sim.cut_at_speed).</summary>
    static Trace CutAtSpeed(Trace tr)
    {
        var best = 0.0;
        var k = tr.N - 1;
        for (var i = 1; i < tr.N; i++)
        {
            var v = Math.Abs(tr.X[i] - tr.X[i - 1]) / Dt;
            if (v > best) { best = v; k = i; }
        }
        return Head(tr, k + 2);
    }

    /// <summary>The finger leaves the glass at the edge: x held at <paramref name="edge"/>, the trace ends there (classifier_fix.clip_at_edge).</summary>
    static Trace ClipAtEdge(Trace tr, double edge)
    {
        var count = tr.N;
        for (var i = 0; i < tr.N; i++) if (tr.X[i] >= edge) { count = i + 1; break; }
        var clipped = Head(tr, count);
        for (var i = 0; i < clipped.N; i++) clipped.X[i] = Math.Min(clipped.X[i], edge);
        return clipped;
    }

    /// <summary>The least-squares slope of x over the samples up to <paramref name="upto"/> no older than <paramref name="window"/>
    /// (classifier_sim.velocity), points per second.</summary>
    static double Velocity(Trace tr, int upto, double window)
    {
        var now = tr.T[upto];
        int n = 0;
        double mt = 0, mx = 0;
        for (var i = 0; i <= upto; i++)
        {
            if (now - tr.T[i] > window + 1e-9) continue;
            mt += tr.T[i];
            mx += tr.X[i];
            n++;
        }
        if (n < 2) return 0;
        mt /= n;
        mx /= n;
        double num = 0, den = 0;
        for (var i = 0; i <= upto; i++)
        {
            if (now - tr.T[i] > window + 1e-9) continue;
            num += (tr.T[i] - mt) * (tr.X[i] - mx);
            den += (tr.T[i] - mt) * (tr.T[i] - mt);
        }
        return den > 0 ? num / den : 0;
    }

    // =================================================================== the harness's geometry and regions (classifier_fix.py)

    sealed class Geometry
    {
        public double W, H, G0, G1, G2, G3, BodyX0, PlanY0, PlanY1, Slop, Travel, BandW, BandY0, BandY1, PauseDownX, PauseDownY;
        public double Cue0, Cue1, Cue2, Cue3;
    }

    // The iPhone 16 Pro and the SE of classifier_fix.py (G16, GSE): the glass, the body's left edge, the plan's rows, the glass's slop,
    // T at 3 %, the band (as wide as the side inset since 2026-12-11: 62 and 48 pt), pause with the phone down (at the right bleed
    // again; with the phone up it hides under the phone, so the phone-up model has no pause), and PUT AWAY's rect.
    static readonly Geometry G16 = new Geometry
    {
        W = 874, H = 402, G0 = 555.7, G1 = 31.3, G2 = 812.0, G3 = 373.0, BodyX0 = 475.7, PlanY0 = 109.6, PlanY1 = 323.2, Slop = 8.8,
        Travel = 410.6, BandW = 62, BandY0 = 29.0, BandY1 = 325.3, PauseDownX = 830.5, PauseDownY = 355.3,
        Cue0 = 515.7 - 29.45, Cue1 = 202.2 - 21.0, Cue2 = 515.7 + 29.45, Cue3 = 202.2 + 21.0
    };

    static readonly Geometry GSE = new Geometry
    {
        W = 667, H = 375, G0 = 428.0, G1 = 10.0, G2 = 667.0, G3 = 329.0, BodyX0 = 353.0, PlanY0 = -1, PlanY1 = -1, Slop = 8.2,
        Travel = 325.5, BandW = 48, BandY0 = 28.0, BandY1 = 311.0, PauseDownX = 639, PauseDownY = 341,
        Cue0 = 390.5 - 29.45, Cue1 = 169.5 - 21.0, Cue2 = 390.5 + 29.45, Cue3 = 169.5 + 21.0
    };

    enum Spot { Pause, Plan, Glass, Margin, Cue, Plastic, Strip, Left, Band, Look }

    enum Want { Routing, Pan, Push, Theirs, Look, Tap, Company, BringBack, LookAtOnce }

    enum Release { None, Commit, Spring }

    static Spot SpotUp(Geometry g, double x, double y, string screen, bool cueShown)
    {
        var map = screen == "map";
        if (g.G0 <= x && x <= g.G2 && g.G1 <= y && y <= g.G3) return map && g.PlanY0 <= y && y <= g.PlanY1 ? Spot.Plan : Spot.Glass;
        if (g.G0 - 8 <= x && x <= g.G2 + 8 && g.G1 - 8 <= y && y <= g.G3 + 8)
        {
            // The view clamps a margin finger to the nearest ink (PV LocalOf): beside the plan it is the plan's (review C3).
            var yc = Math.Min(Math.Max(y, g.G1), g.G3);
            return map && g.PlanY0 <= yc && yc <= g.PlanY1 ? Spot.Plan : Spot.Margin;
        }
        if (g.BodyX0 <= x && x <= g.W)
            return cueShown && g.Cue0 <= x && x <= g.Cue2 && g.Cue1 <= y && y <= g.Cue3 ? Spot.Cue : Spot.Plastic;
        if (x >= g.W / 2 && y < g.H - 64) return Spot.Strip;
        return Spot.Left;
    }

    static Spot SpotDown(Geometry g, double x, double y)
    {
        if (Math.Abs(x - g.PauseDownX) <= 22 && Math.Abs(y - g.PauseDownY) <= 22) return Spot.Pause;
        if (x >= g.W - g.BandW && g.BandY0 <= y && y <= g.BandY1) return Spot.Band;
        return Spot.Look;
    }

    static Region RegionOf(Spot s)
    {
        switch (s)
        {
            case Spot.Plan: return Region.Plan;
            case Spot.Glass: return Region.Glass;
            case Spot.Margin: return Region.Margin;
            case Spot.Cue: return Region.Cue;
            case Spot.Plastic: return Region.Plastic;
            default: return Region.None;
        }
    }

    /// <summary>One phone-up row: the trace through ClassifyUp frame by frame (as the touch layer feeds it: the held displacement,
    /// the age, the region's slop, the x speed over the last 60 ms, the cone, company), then the release through Commits.</summary>
    static void UpRow(string name, Trace tr, string screen, Geometry g, Spot start, Want want, int ms, Release release,
        bool cueShown = false, bool otherOnPhone = false, double companyAt = -1)
    {
        var spot = SpotUp(g, tr.X[0], tr.Y[0], screen, cueShown);
        Check(spot == start, name + ": starts on " + start + " (" + spot + ")");
        if (spot != start || want == Want.Routing) return;
        var region = RegionOf(spot);
        var onGlass = spot == Spot.Plan || spot == Spot.Glass || spot == Spot.Margin;
        var slop = (float)(onGlass ? g.Slop : 8.0);
        var cone = (screen == "list" || screen == "reader") && (spot == Spot.Glass || spot == Spot.Margin) ? 30f : 40f;
        if (otherOnPhone)
        {
            // R4: a finger that lands while another is on the phone is never held: the touch layer makes it the view's (glass,
            // margin, plan) or gives it no role (plastic). The pure rule, asked with company at once, agrees.
            var v0 = FrontRoomsPhoneGesture.ClassifyUp(region, Vector2.zero, 0f, slop, 0f, cone, true);
            var expect = spot == Spot.Plastic || spot == Spot.Cue ? Verdict.Look : Verdict.Theirs;
            Check(v0 == expect, name + ": with company at once, " + expect + " (" + v0 + ")");
            return;
        }
        var verdict = Verdict.Pending;
        var at = -1;
        for (var i = 0; i < tr.N; i++)
        {
            var age = tr.T[i] - tr.T[0];
            var company = companyAt >= 0 && age >= companyAt - 1e-9;
            var d = new Vector2((float)(tr.X[i] - tr.X[0]), (float)(tr.Y[i] - tr.Y[0]));
            verdict = FrontRoomsPhoneGesture.ClassifyUp(region, d, (float)age, slop, (float)Velocity(tr, i, .06), cone, company);
            if (verdict != Verdict.Pending) { at = i; break; }
        }
        var atMs = at >= 0 ? (tr.T[at] - tr.T[0]) * 1000 : -1;
        if (want == Want.Pan)
        {
            Check(verdict != Verdict.Push && verdict != Verdict.BringBack, name + ": the plan's finger never pushes (" + verdict + ")");
            return;
        }
        if (want == Want.Tap)
        {
            Check(verdict == Verdict.Pending, name + ": no verdict before the lift: a tap (" + verdict + ")");
            return;
        }
        var wanted = want == Want.Push ? Verdict.Push : want == Want.Look ? Verdict.Look : Verdict.Theirs;
        Check(verdict == wanted && (ms < 0 || Near(atMs, ms, 17.5)), name + ": " + wanted + (ms >= 0 ? " at " + ms + " ms" : "")
            + " (" + verdict + (at >= 0 ? " at " + F(atMs) + " ms" : "") + ")");
        if (want != Want.Push || release == Release.None) return;
        var last = tr.N - 1;
        var travel = tr.X[last] - tr.X[0];
        var speed = Velocity(tr, last, .08);
        bool cancelled;
        var commit = FrontRoomsPhoneGesture.Commits((float)travel, (float)speed, (float)g.Travel, (float)(g.W - tr.X[last]), true, out cancelled);
        var got = commit ? Release.Commit : Release.Spring;
        Check(got == release && !(commit && cancelled), name + ": the release (" + F(travel) + " pt, " + F(speed) + " pt/s, last x " + F(tr.X[last])
            + ") " + release + " (" + got + (cancelled ? ", cancelled" : "") + ")");
    }

    /// <summary>One phone-down row: the band's guards at touch-down, then ClassifyBand frame by frame, then the release.</summary>
    static void DownRow(string name, Trace tr, Geometry g, Spot start, Want want, int ms, Release release, double ratchetGap = -1,
        double ratchetSpeed = 0, bool lookHeld = false)
    {
        var spot = SpotDown(g, tr.X[0], tr.Y[0]);
        Check(spot == start, name + ": starts on " + start + " (" + spot + ")");
        if (spot != start || want == Want.Routing) return;
        var since = ratchetGap >= 0 ? (float)ratchetGap : 1e6f;
        var first = FrontRoomsPhoneGesture.ClassifyBand(Vector2.zero, 0f, since, (float)ratchetSpeed, lookHeld);
        if (want == Want.LookAtOnce)
        {
            Check(first == Verdict.Look, name + ": a look at once, no hold (" + first + ")");
            return;
        }
        Check(first == Verdict.Pending, name + ": held at touch-down (" + first + ")");
        var verdict = Verdict.Pending;
        var at = -1;
        for (var i = 0; i < tr.N; i++)
        {
            var age = tr.T[i] - tr.T[0];
            var d = new Vector2((float)(tr.X[i] - tr.X[0]), (float)(tr.Y[i] - tr.Y[0]));
            verdict = FrontRoomsPhoneGesture.ClassifyBand(d, (float)age, 1e6f, 0f, false);
            if (verdict != Verdict.Pending) { at = i; break; }
        }
        var atMs = at >= 0 ? (tr.T[at] - tr.T[0]) * 1000 : -1;
        if (want == Want.Tap)
        {
            Check(verdict == Verdict.Pending, name + ": no verdict before the lift: a look tap (" + verdict + ")");
            return;
        }
        var wanted = want == Want.BringBack ? Verdict.BringBack : Verdict.Look;
        Check(verdict == wanted && (ms < 0 || Near(atMs, ms, 17.5)), name + ": " + wanted + (ms >= 0 ? " at " + ms + " ms" : "")
            + " (" + verdict + (at >= 0 ? " at " + F(atMs) + " ms" : "") + ")");
        if (want != Want.BringBack || release == Release.None) return;
        var last = tr.N - 1;
        var travel = tr.X[0] - tr.X[last];
        var speed = -Velocity(tr, last, .08);
        bool cancelled;
        var commit = FrontRoomsPhoneGesture.Commits((float)travel, (float)speed, (float)g.Travel, 1000f, false, out cancelled);
        var got = commit ? Release.Commit : Release.Spring;
        Check(got == release, name + ": the release (" + F(travel) + " pt, " + F(speed) + " pt/s) " + release + " (" + got + ")");
    }

    // =================================================================== A. the judge's table (classifier_sim UP / DOWN), FIXED

    static void JudgeRows()
    {
        var g = G16;
        UpRow("A1 map pan east, 120 pt in 0.30 s", MinJerk(700, 220, -120, 0, .30), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("A2 map pan west, quick, 125 pt in 0.25 s", MinJerk(620, 220, 125, 4, .25), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("A3 map pan west after a 0.3 s rest", MinJerk(620, 220, 120, 0, .35, .30), "map", g, Spot.Plan, Want.Pan, 383, Release.None);
        UpRow("A4 map pan north, 100 pt up in 0.3 s", MinJerk(680, 160, 0, 100, .30), "map", g, Spot.Plan, Want.Pan, 83, Release.None);
        UpRow("A5 map pan up-right at 30 deg", MinJerk(640, 160, 100, 58, .30), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("A6 set aside: fling from the left plastic", CutAtSpeed(MinJerk(515, 200, 220, 6, .22)), "map", g, Spot.Plastic, Want.Push, 50, Release.Commit);
        UpRow("A7 set aside: slow push from the plastic, 150 pt in 1 s", MinJerk(515, 200, 150, 5, 1.0), "map", g, Spot.Plastic, Want.Push, 200, Release.Commit);
        UpRow("A8 set aside: push on the floor row, 140 pt in 0.2 s", MinJerk(600, 350, 140, 3, .20), "map", g, Spot.Glass, Want.Push, 50, Release.Commit);
        UpRow("A9 set aside: push on the key row, 150 pt in 0.25 s", MinJerk(580, 70, 150, -4, .25), "map", g, Spot.Glass, Want.Push, 67, Release.Commit);
        UpRow("A10 set aside: push started on the plan (it pans)", MinJerk(600, 220, 160, 5, .22), "map", g, Spot.Plan, Want.Pan, 50, Release.None);
        UpRow("A11 set aside: a thumb resting 0.6 s on the keys, then 500 pt/s (deliberate)", MinJerk(600, 70, 150, 0, .30, .60), "map", g, Spot.Glass, Want.Push, 667, Release.Commit);
        UpRow("A12 set aside: the reader, a quick push right", MinJerk(640, 200, 140, 6, .22), "reader", g, Spot.Glass, Want.Push, 50, Release.Commit);
        UpRow("A13 reader scroll, 140 pt up in 0.35 s", MinJerk(660, 150, 5, 140, .35), "reader", g, Spot.Glass, Want.Theirs, 83, Release.None);
        UpRow("A14 set aside: Notes, a quick push right on a row", MinJerk(600, 250, 150, 8, .22), "list", g, Spot.Glass, Want.Push, 50, Release.Commit);
        UpRow("A15 pinch's first finger alone, spreading right", MinJerk(650, 200, 40, 10, .30), "map", g, Spot.Plan, Want.Pan, 117, Release.None);
        UpRow("A16 tap a soft key (0.10 s, 2 pt)", MinJerk(700, 50, 2, 1, .10), "map", g, Spot.Glass, Want.Tap, -1, Release.None);
        UpRow("A17 tap a stamp on the plan (0.12 s, 3 pt)", MinJerk(700, 200, 3, 0, .12), "map", g, Spot.Plan, Want.Pan, -1, Release.None);
        UpRow("A18 thumb resting on the glass 2 s, then lifts (no jitter)", MinJerk(790, 60, 1, 1, .2, 1.8), "map", g, Spot.Glass, Want.Tap, -1, Release.None);
        UpRow("A19 resting thumb creeping 12 pt over 1 s (no jitter)", MinJerk(780, 60, 12, 0, 1.0, .6), "map", g, Spot.Glass, Want.Theirs, -1, Release.None);
        UpRow("A20 right turn from the plastic, quick flick", MinJerk(510, 250, 120, 10, .20), "map", g, Spot.Plastic, Want.Push, 50, Release.Commit);
        UpRow("A21 right turn from the plastic after a 0.3 s rest", MinJerk(510, 250, 120, 10, .25, .30), "map", g, Spot.Plastic, Want.Look, 367, Release.None);
        UpRow("A22 left turn from the plastic", MinJerk(520, 250, -120, 4, .25), "map", g, Spot.Plastic, Want.Look, 67, Release.None);
        UpRow("A23 right turn from the strip left of the phone", MinJerk(452, 250, 140, 8, .25), "map", g, Spot.Strip, Want.Routing, -1, Release.None);
        UpRow("A24 list scroll, 120 pt up", MinJerk(680, 180, 6, 120, .30), "list", g, Spot.Glass, Want.Theirs, 67, Release.None);
        UpRow("A25 list scroll that wobbles right first (25 deg)", MinJerk(680, 180, 40, 18, .25), "list", g, Spot.Glass, Want.Push, 83, Release.Spring);
        UpRow("A26 list scroll at 60 deg", MinJerk(680, 160, 50, 87, .30), "list", g, Spot.Glass, Want.Theirs, 83, Release.None);

        DownRow("A27 edge swipe in, from 2 pt in", MinJerk(872, 200, -200, 4, .25), g, Spot.Band, Want.BringBack, 50, Release.Commit);
        DownRow("A28 edge swipe in, from 8 pt in", MinJerk(866, 200, -200, 4, .25), g, Spot.Band, Want.BringBack, 50, Release.Commit);
        DownRow("A29 edge swipe in, from 20 pt in", MinJerk(854, 200, -200, 4, .25), g, Spot.Band, Want.BringBack, 50, Release.Commit);
        // 12-11: the band is the side inset (62 pt on the 16 Pro): 35 and 50 pt in are in it now, 70 pt in is the look's.
        DownRow("A30 edge swipe in, from 35 pt in (in the band since 12-11)", MinJerk(839, 200, -200, 4, .25), g, Spot.Band, Want.BringBack, 50, Release.Commit);
        DownRow("A30b edge swipe in, from 50 pt in", MinJerk(824, 200, -200, 4, .25), g, Spot.Band, Want.BringBack, 50, Release.Commit);
        DownRow("A30c edge swipe in, from 70 pt in (outside the band)", MinJerk(804, 200, -200, 4, .25), g, Spot.Look, Want.Routing, -1, Release.None);
        DownRow("A31 slow edge swipe, 60 pt at 100 pt/s", MinJerk(866, 200, -60, 0, .6), g, Spot.Band, Want.BringBack, 167, Release.Spring);
        DownRow("A32 edge swipe let go mid-stroke at speed", CutAtSpeed(MinJerk(866, 200, -260, 0, .25)), g, Spot.Band, Want.BringBack, 50, Release.Commit);
        DownRow("A33 look drag near the edge, up-left (60 deg)", MinJerk(860, 150, -60, 104, .30), g, Spot.Band, Want.Look, 67, Release.None);
        // A34 was 40 pt/s, whose 8 pt came at 0.50 s: a look under the old 0.25 s window, a bring-back under A94's 0.5 s (the slow
        // start the ruling means to catch). At 30 pt/s the 8 pt come at 0.57 s: still a look.
        DownRow("A34 look drag from the band, slow (30 pt/s)", MinJerk(860, 200, -60, 0, 2.0), g, Spot.Band, Want.Look, 567, Release.None);
        DownRow("A35 thumb resting in the band 1 s, then a fast left turn", MinJerk(860, 200, -150, 0, .2, 1.0), g, Spot.Band, Want.Look, 1050, Release.None);
        DownRow("A36 quick left turn flicked from the band (a misread)", MinJerk(860, 200, -150, 0, .12), g, Spot.Band, Want.BringBack, 33, Release.Commit);
        DownRow("A37 tap in the band", MinJerk(865, 200, 1, 1, .10), g, Spot.Band, Want.Tap, -1, Release.None);
        DownRow("A38 edge swipe above the band (y 335, under pause)", MinJerk(866, 335, -200, 0, .25), g, Spot.Look, Want.Routing, -1, Release.None);
        DownRow("A39 edge swipe in the home band (y 20)", MinJerk(866, 20, -200, 0, .25), g, Spot.Look, Want.Routing, -1, Release.None);
        DownRow("A+ a band touch while another finger holds the look", MinJerk(860, 200, -150, 0, .25), g, Spot.Band, Want.LookAtOnce, -1, Release.None, -1, 0, true);
        // A94 (2026-12-06): a thumb that rests 0.3 s before it swipes (a look under the old 0.25 s window), and a swipe 42 deg off
        // the edge's normal (a look under the old 40 deg cone): both bring the phone now.
        DownRow("A94a thumb resting 0.3 s in the band, then an edge swipe", MinJerk(866, 200, -200, 0, .30, .30), g, Spot.Band, Want.BringBack, 367, Release.Commit);
        DownRow("A94b edge swipe 42 deg up and in", MinJerk(866, 150, -150, 135, .30), g, Spot.Band, Want.BringBack, 67, Release.Commit);
    }

    // =================================================================== B. the reviews' traces (review/sim_extra.py), FIXED

    static void ReviewRows()
    {
        var g = G16;
        // R1: ordinary left looks that start in the band are bring-backs by design (review C2's text).
        var looks = new[] { -150.0, .30, -200.0, .45, -120.0, .50, -60.0, .40 };
        var times = new[] { 67, 83, 117, 117 };
        foreach (var x0 in new[] { 848.0, 856.0, 866.0 })
            for (var k = 0; k < 4; k++)
                DownRow("R1 left look " + F(-looks[k * 2]) + " pt in " + F(looks[k * 2 + 1]) + " s from x " + F(x0), MinJerk(x0, 200, looks[k * 2], 6, looks[k * 2 + 1]), g,
                    Spot.Band, Want.BringBack, times[k], k == 3 ? Release.Spring : Release.Commit);
        // R2: a ratcheted turn's second stroke at x 852.
        var r2 = MinJerk(852, 210, -220, 10, .35);
        DownRow("R2 0.15 s after a look lifted at -900 pt/s", r2, g, Spot.Band, Want.LookAtOnce, -1, Release.None, .15, -900);
        DownRow("R2 0.35 s after a look lifted at -400 pt/s", r2, g, Spot.Band, Want.LookAtOnce, -1, Release.None, .35, -400);
        DownRow("R2 0.60 s after a left look (outside the guard)", r2, g, Spot.Band, Want.BringBack, 67, Release.Commit, .60, -600);
        DownRow("R2 0.15 s after a look that lifted at rest (-20 pt/s)", r2, g, Spot.Band, Want.BringBack, 67, Release.Commit, .15, -20);
        // R3: pans that land a few points off the glass, beside the plan: the plan's (review C3).
        UpRow("R3 pan west landing 4.7 pt left of the glass", MinJerk(551, 220, 125, 4, .25), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("R3 same, slower", MinJerk(551, 220, 125, 4, .40), "map", g, Spot.Plan, Want.Pan, 100, Release.None);
        UpRow("R3 pan west landing 2 pt left of the glass", MinJerk(553.7, 180, 90, 0, .30), "map", g, Spot.Plan, Want.Pan, 83, Release.None);
        UpRow("R3 pan east landing 3 pt right of the glass", MinJerk(815, 220, -120, 0, .30), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        // R4: a pinch-out whose second finger lands off the plan (another finger is already on the plan).
        UpRow("R4 second finger in the right margin", MinJerk(816, 230, 60, 6, .25), "map", g, Spot.Plan, Want.Company, -1, Release.None, false, true);
        UpRow("R4 second finger on the right plastic", MinJerk(832, 230, 70, 8, .20), "map", g, Spot.Plastic, Want.Company, -1, Release.None, false, true);
        UpRow("R4 second finger on the stamp row", MinJerk(700, 100, 55, -24, .25), "map", g, Spot.Glass, Want.Company, -1, Release.None, false, true);
        UpRow("R4 quick: second finger on the plastic", CutAtSpeed(MinJerk(832, 230, 90, 8, .12)), "map", g, Spot.Plastic, Want.Company, -1, Release.None, false, true);
        // R5: pushes from the glass's right part, the finger leaving the glass at the edge.
        var r5 = new[] { 780.0, .60, 780.0, 1.0, 760.0, 1.0, 740.0, .80 };
        var r5ms = new[] { 133, 217, 217, 167 };
        for (var k = 0; k < 4; k++)
            UpRow("R5 push from x " + F(r5[k * 2]) + " (150 pt in " + F(r5[k * 2 + 1]) + " s)", ClipAtEdge(MinJerk(r5[k * 2], 70, 150, 0, r5[k * 2 + 1]), g.W - 1),
                "map", g, Spot.Glass, Want.Push, r5ms[k], Release.Commit);
        // R6: PUT AWAY's spot: a thumb placed, still, then a deliberate push (150 pt in 0.40 s).
        var rests = new[] { 0.0, .10, .15, .20, .30, .50 };
        var r6ms = new[] { 83, 183, 233, 283, 383, 583 };
        for (var k = 0; k < rests.Length; k++)
            UpRow("R6 still " + F(rests[k]) + " s on PUT AWAY", MinJerk(516, 202, 150, 0, .40, rests[k]), "map", g, Spot.Cue, Want.Push, r6ms[k], Release.Commit, true);
        UpRow("R6 still 0.30 s, PUT AWAY retired (the plastic's look)", MinJerk(516, 202, 150, 0, .40, .30), "map", g, Spot.Plastic, Want.Look, 383, Release.None, false);
        // R7: flick-scrolls on Notes whose first slop leans right (the list's cone is 30 degrees, review C11). 30 degrees is the
        // cone's exact edge, where a float's rounding decides: not asked.
        var angles = new[] { 25.0, 35.0, 40.0, 45.0 };
        foreach (var angle in angles)
        {
            var rad = angle * Math.PI / 180.0;
            UpRow("R7 flick-scroll up-right at " + F(angle) + " deg", CutAtSpeed(MinJerk(660, 150, 160 * Math.Cos(rad), 160 * Math.Sin(rad), .16)), "list", g, Spot.Glass,
                angle < 30 ? Want.Push : Want.Theirs, 33, angle < 30 ? Release.Commit : Release.None);
        }
        Note("R7 at exactly 30 deg is the list cone's edge (classifier_fix.out: a push); not asked, a float's rounding decides it");
        UpRow("R7 a deliberate push right on a Notes row at 15 deg", MinJerk(600, 250, 145, 39, .22), "list", g, Spot.Glass, Want.Push, 50, Release.Commit);
    }

    // =================================================================== C. the fixes' own traces

    static void FixRows()
    {
        var g = G16;
        // C3: pans from 2-12 pt outside each edge of the plan.
        UpRow("C3 2 pt left, pan west", MinJerk(553.7, 200, 120, 0, .30), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("C3 8 pt left (the margin's edge), pan west", MinJerk(547.7, 200, 120, 0, .30), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("C3 10.7 pt left: the plastic, pan west (a push: the stated residual)", MinJerk(545.0, 200, 120, 0, .30), "map", g, Spot.Plastic, Want.Push, 67, Release.Commit);
        UpRow("C3 2 pt right, pan east", MinJerk(814, 200, -120, 0, .30), "map", g, Spot.Plan, Want.Pan, 67, Release.None);
        UpRow("C3 2.6 pt under the plan's foot (the stamp row), pan north", MinJerk(700, 107.0, 0, 90, .30), "map", g, Spot.Glass, Want.Theirs, 83, Release.None);
        // C4: a held finger that gets company 0.03 s after touching down is decided then.
        UpRow("C4 margin under the plan's foot, company at 0.03 s", MinJerk(700, 27, 60, -2, .25), "map", g, Spot.Margin, Want.Theirs, 33, Release.None, false, false, .03);
        UpRow("C4 keys, a quick push, company at 0.03 s", MinJerk(600, 70, 150, -4, .25), "map", g, Spot.Glass, Want.Theirs, 33, Release.None, false, false, .03);
        UpRow("C4 plastic, a quick push, company at 0.03 s", MinJerk(515, 200, 150, 5, .25), "map", g, Spot.Plastic, Want.Look, 33, Release.None, false, false, .03);
        UpRow("C4 the same push with no company", MinJerk(515, 200, 150, 5, .25), "map", g, Spot.Plastic, Want.Push, 50, Release.Commit);
        // C7: the SE, pushes from the glass's right part (glass 428-667 at the screen's edge).
        var se = GSE;
        var c7 = new[] { 560.0, 1.0, 600.0, 1.0, 620.0, .8, 600.0, .6, 640.0, .5 };
        var c7ms = new[] { 200, 200, 167, 133, 100 };
        for (var k = 0; k < 5; k++)
            UpRow("C7 SE push from x " + F(c7[k * 2]) + " (150 pt in " + F(c7[k * 2 + 1]) + " s)", ClipAtEdge(MinJerk(c7[k * 2], 60, 150, 0, c7[k * 2 + 1]), se.W - 1),
                "list", se, Spot.Glass, Want.Push, c7ms[k], Release.Commit);
        UpRow("C7 SE tap drifting 12 pt right at x 650 (no edge commit under 24 pt)", MinJerk(650, 200, 12, 1, .10), "list", se, Spot.Glass, Want.Push, 67, Release.Spring);
        UpRow("C7 SE short flick right from x 640", CutAtSpeed(MinJerk(640, 200, 40, 2, .10)), "list", se, Spot.Glass, Want.Push, 33, Release.Commit);
        // C2: the dock and a stored plan's close-up: a bring-back, decided at the release by the same commit rule.
        DownRow("C2 dock: a short left look from the band (stays in the cradle)", MinJerk(856, 200, -60, 6, .40), g, Spot.Band, Want.BringBack, 117, Release.Spring);
        DownRow("C2 dock: an edge swipe (the timed raise out of the cradle)", MinJerk(866, 200, -200, 4, .25), g, Spot.Band, Want.BringBack, 50, Release.Commit);
    }

    // =================================================================== the commit rule per device (fix_numbers.out X1) and the edge (C7)

    static void CommitCaps()
    {
        var names = new[] { "SE", "13 mini", "15 Pro", "16e", "16 Pro", "16 Pro Max", "Duo outer", "Duo inner", "iPad mini 6", "iPad 11 / 13" };
        var travels = new[] { 325.5, 375.0, 400.0, 385.3, 410.6, 443.8, 351.0, 426.1, 586.2, 517.2 };
        for (var i = 0; i < travels.Length; i++)
        {
            var t = (float)travels[i];
            var commitAt = Math.Min(.35 * t, 110.0);
            var flick = Math.Min(.8 * t, 300.0);
            bool c;
            var shortOf = FrontRoomsPhoneGesture.Commits((float)(commitAt - .5), 0f, t, 500f, true, out c);
            var past = FrontRoomsPhoneGesture.Commits((float)(commitAt + .5), 0f, t, 500f, true, out c);
            var slow = FrontRoomsPhoneGesture.Commits(10f, (float)(flick - 1), t, 500f, true, out c);
            var fast = FrontRoomsPhoneGesture.Commits(10f, (float)(flick + 1), t, 500f, true, out c);
            bool cancelled;
            var back = FrontRoomsPhoneGesture.Commits(150f, (float)(-flick - 1), t, 500f, true, out cancelled);
            Check(!shortOf && past && !slow && fast && !back && cancelled, names[i] + " (T " + F(t) + "): commits past " + F(commitAt)
                + " pt or at " + F(flick) + " pt/s; cancels flicked back at that speed, even past 110 pt");
        }
        bool x;
        var g = (float)G16.Travel;
        Check(FrontRoomsPhoneGesture.Commits(24f, 0f, g, 8f, true, out x) && !FrontRoomsPhoneGesture.Commits(23f, 0f, g, 8f, true, out x)
            && !FrontRoomsPhoneGesture.Commits(30f, 0f, g, 9f, true, out x), "review C7: a set-aside commits within 8 pt of the view's edge after 24 pt, not before");
        Check(!FrontRoomsPhoneGesture.Commits(30f, 0f, g, 0f, false, out x), "the edge commit is the set-aside's only: a bring-back at the edge does not commit");
        Check(FrontRoomsPhoneGesture.Commits(120f, 0f, g, 500f, false, out x), "a bring-back commits past 110 pt");
    }

    // =================================================================== the completions (the motion spec, section 1.5)

    /// <summary>Steps a completion every 0.5 ms until it reports done: when, whether it kept its shape (OUT never slows on screen:
    /// its steps never shrink; IN never overshoots its goal nor backs away past its start), and where it ended.</summary>
    static double Landing(bool outward, float aRelease, float v, out bool shapely, out double lastA)
    {
        shapely = true;
        lastA = aRelease;
        var prev = (double)aRelease;
        var prevStep = 0.0;
        for (var i = 1; i < 2000; i++)
        {
            var t = i * .0005f;
            bool done;
            var a = outward ? FrontRoomsPhoneGesture.OutA(aRelease, v, t, out done) : FrontRoomsPhoneGesture.InA(aRelease, v, t, out done);
            lastA = a;
            if (done) return t;
            var step = a - prev;
            if (outward) { if (step < -1e-6 || (i > 2 && step < prevStep - 1e-5)) shapely = false; }
            else if (a < -1e-4 || a > aRelease + 1e-4) shapely = false;
            prevStep = step;
            prev = a;
        }
        return -1;
    }

    static void Completions()
    {
        var outs = new[] { .35f, 0f, 192f, .45f, .8f, 145f, .6f, 3f, 82f, .4f, 8f, 75f };
        for (var k = 0; k < outs.Length; k += 3)
        {
            bool shapely;
            double lastA;
            var t = Landing(true, outs[k], outs[k + 1], out shapely, out lastA);
            Check(Near(t * 1000, outs[k + 2], 2) && shapely && Near(lastA, 1, 1e-5), "OUT from a " + F(outs[k]) + " at " + F(outs[k + 1]) + " travel/s: "
                + F(outs[k + 2]) + " ms, never slowing, ending on Lift 0.0 (" + F(t * 1000) + " ms, a " + F(lastA) + ")");
        }
        var ins = new[] { .25f, 0f, 175f, .6f, 0f, 271f, .95f, 1.5f, 341f, .3f, 6f, 125f };
        for (var k = 0; k < ins.Length; k += 3)
        {
            bool shapely;
            double lastA;
            var t = Landing(false, ins[k], ins[k + 1], out shapely, out lastA);
            Check(Near(t * 1000, ins[k + 2], 2) && shapely && Near(lastA, 0, 1e-5), "IN from a " + F(ins[k]) + " at " + F(ins[k + 1]) + " travel/s: "
                + F(ins[k + 2]) + " ms, landing on Lift 1.0 without overshoot (" + F(t * 1000) + " ms, a " + F(lastA) + ")");
        }
        // IN lands at rest (zero speed) and never overshoots for V up to 2.5 (and past it, where T shortens to keep V at 2.5).
        var ok = true;
        var worst = "";
        foreach (var aRelease in new[] { .1f, .3f, .6f, 1f })
            foreach (var bigV in new[] { 0f, .5f, 1f, 1.5f, 2f, 2.5f, 4f })
            {
                var tin = Mathf.Clamp(.35f * Mathf.Sqrt(aRelease), .12f, .35f);
                var v = bigV * aRelease / tin;
                bool shapely;
                double lastA;
                var t = Landing(false, aRelease, v, out shapely, out lastA);
                bool doneLate;
                var before = t > .002 ? FrontRoomsPhoneGesture.InA(aRelease, v, (float)t - .002f, out doneLate) : 1f;
                if (!shapely || t < 0 || !Near(lastA, 0, 1e-5) || before > .002f) { ok = false; worst = "a " + F(aRelease) + " V " + F(bigV); }
            }
        Check(ok, "IN for V 0 to 2.5 (and 4, capped): no overshoot, landing on 1.0 with zero speed" + (ok ? "" : " (fails at " + worst + ")"));
    }

    // =================================================================== the key curves (the motion spec, section 1.4) and Reduce Motion (section 2)

    static void KeyCurves()
    {
        var aside = new[] { .009, .065, .194, .401, .676, 1.000 };
        var back = new[] { .720, .473, .273, .129, .043, .006, 0.0 };
        var ok = true;
        var detail = "";
        for (var i = 0; i < aside.Length; i++)
        {
            var t = (i + 1) * .05f;
            var a = FrontRoomsPhoneGesture.KeyAsideA(t);
            if (!Near(a, aside[i], .0015)) { ok = false; detail += " aside " + F(t) + "s " + F(a); }
        }
        for (var i = 0; i < back.Length; i++)
        {
            var t = (i + 1) * .05f;
            var a = 1f - FrontRoomsPhoneGesture.KeyBackLift(t);
            if (!Near(a, back[i], .0015)) { ok = false; detail += " back " + F(t) + "s " + F(a); }
        }
        Check(ok, "the key curves at 60 fps: aside 0.30 s, back 0.35 s, as the motion spec's table" + detail);
        Check(Near(FrontRoomsPhoneGesture.KeyAsideA(0f), 0, 1e-4) && Near(FrontRoomsPhoneGesture.KeyBackLift(0f), 0, 1e-3)
            && Near(FrontRoomsPhoneGesture.KeyBackLift(.35f), 1, 1e-4), "the key curves start at rest and the back lands on Lift 1.0");
        Check(Near(FrontRoomsPhoneGesture.ReduceKey(0f), 0, 1e-5) && Near(FrontRoomsPhoneGesture.ReduceKey(.05f), .15625, 1e-4)
            && Near(FrontRoomsPhoneGesture.ReduceKey(.1f), .5, 1e-4) && Near(FrontRoomsPhoneGesture.ReduceKey(.2f), 1, 1e-5)
            && Near(FrontRoomsPhoneGesture.ReduceKey(.3f), 1, 1e-5), "Reduce Motion's key move: a 0.20 s smoothstep (3u^2 - 2u^3)");
    }

    // =================================================================== the drive (GESTURE_SPEC 5.2)

    static void DriveLift()
    {
        Check(Near(FrontRoomsPhoneGesture.DriveLift(1f, 8.8f + 41.06f, 8.8f, 410.6f, true), .9, 1e-4), "a set-aside 41 pt past the slop: Lift 0.9 (1 - p, linear)");
        Check(Near(FrontRoomsPhoneGesture.DriveLift(0f, 8f + 205.3f, 8f, 410.6f, false), .5, 1e-4), "a bring-back half the travel past the slop: Lift 0.5");
        Check(Near(FrontRoomsPhoneGesture.DriveLift(.34f, 8f + 41.06f, 8f, 410.6f, false), .44, 1e-4), "review F4: a caught phone drives from the Lift it caught (L0 + p)");
        Check(Near(FrontRoomsPhoneGesture.DriveLift(.3f, 5f, 8f, 410.6f, false), .3, 1e-5) && Near(FrontRoomsPhoneGesture.DriveLift(.3f, -20f, 8f, 410.6f, false), .3, 1e-5),
            "inside the slop, or back past the start, the drive holds its Lift");
        Check(Near(FrontRoomsPhoneGesture.DriveLift(.4f, 1000f, 8f, 410.6f, false), 1, 1e-5) && Near(FrontRoomsPhoneGesture.DriveLift(1f, 2000f, 8f, 410.6f, true), 0, 1e-5),
            "clamped: held at 1 past 1, no rubber band below 0");
    }

    // =================================================================== the lifecycle (lifecycle_sim.py) through a fake host and TickLift

    enum FakePose { Away, Raising, Up, Docked }

    enum FakeEvent { FingerDown, Classify, Release, Key, Dock }

    sealed class Step
    {
        public double At, X, Vx;
        public FakeEvent Kind;
        public bool Band;

        public Step(double at, FakeEvent kind, double x = 0, double vx = 0, bool band = false)
        {
            At = at;
            Kind = kind;
            X = x;
            Vx = vx;
            Band = band;
        }
    }

    /// <summary>
    /// A fake phone host: FrontRoomsPhone's rules (raised, away, docked; Raising turns Up when the view says Lift settled at 1.0), a
    /// finger's drive as the touch layer writes it (FrontRoomsPhoneGesture.DriveLift from the Lift it caught), a drive's end as
    /// FrontRoomsPhone.DriveEnd reports it (the drive's own Lift speed), and each frame the view's TickLift on the aside axis, which
    /// is FrontRoomsPhoneGesture.Tick (GESTURE_SPEC 5.2-5.8; the core's own logic, so the scenarios run it, not a copy).
    /// </summary>
    sealed class FakeHost
    {
        const float Travel = 410.6f, Slop = 8f;
        public FakePose Pose;
        public float Lift, LiftVelocity;
        public FrontRoomsPhoneGesture.Motion Motion;
        public bool Driving, DriveSetAside, DriveEnded;
        public float DriveL0, DriveX0, DriveEndVelocity;
        public double CaughtAt = -1, SettledAt = -1;
        public readonly List<string> Log = new List<string>();

        public FakeHost(bool raised)
        {
            Pose = raised ? FakePose.Up : FakePose.Away;
            Lift = raised ? 1f : 0f;
            Motion.WasRaised = raised;
        }

        public bool Raised => Pose == FakePose.Raising || Pose == FakePose.Up;

        public void Raise(double now) { if (Raised) return; Pose = FakePose.Raising; Log.Add(F(now) + " RaiseStarted"); }

        public void Lower(double now) { if (!Raised) return; Pose = FakePose.Away; Log.Add(F(now) + " Lowered"); }

        public void Dock(double now)
        {
            if (Pose != FakePose.Away) return;
            Pose = FakePose.Docked;
            Driving = false;
            Log.Add(F(now) + " Docked");
        }

        /// <summary>The drive ends (a release, a key during the stroke): TickLift completes toward the rules' rest from here.</summary>
        public void EndDrive()
        {
            if (!Driving) return;
            Driving = false;
            DriveEnded = true;
            DriveEndVelocity = LiftVelocity;
        }

        /// <summary>One frame of the view's TickLift after the host's rules (order -480).</summary>
        public void Frame(double now, bool fingerDrives, double fingerX)
        {
            var input = new FrontRoomsPhoneGesture.MotionInput
            {
                Now = (float)now,
                Raised = Raised,
                Docked = Pose == FakePose.Docked,
                Live = true,
                Lift = Lift,
                LiftVelocity = LiftVelocity,
                Driven = Driving && fingerDrives,
                DriveHeld = Driving && fingerDrives,
                DriveEnded = DriveEnded,
                DriveEndVelocity = DriveEndVelocity,
                Reduce = false,
                KeyAsideAt = (float)now,
            };
            if (input.Driven)
            {
                var d = (fingerX - DriveX0) * (DriveSetAside ? 1 : -1);
                input.DriveValue = FrontRoomsPhoneGesture.DriveLift(DriveL0, (float)d, Slop, Travel, DriveSetAside);
            }
            bool held, settled;
            var lift = FrontRoomsPhoneGesture.Tick(ref Motion, input, out held, out settled);
            DriveEnded = false;
            if (settled && Pose == FakePose.Raising)
            {
                Pose = FakePose.Up;
                SettledAt = now;
                Log.Add(F(now) + " SettleUp");
            }
            LiftVelocity = (float)((lift - Lift) / Dt);
            Lift = lift;
        }
    }

    /// <summary>lifecycle_sim.run: the host's events at their times, the finger moving at its speed, TickLift every frame.</summary>
    static FakeHost RunScenario(bool raised, Step[] steps, double end = 1.2)
    {
        var host = new FakeHost(raised);
        var hasFinger = false;
        var inert = false;
        double fingerX = 0, fingerX0 = 0, fingerVx = 0;
        var band = false;
        var next = 0;
        for (var frame = 0; frame * Dt <= end + 1e-9; frame++)
        {
            var t = frame * Dt;
            while (next < steps.Length && steps[next].At <= t + 1e-9)
            {
                var s = steps[next++];
                switch (s.Kind)
                {
                    case FakeEvent.FingerDown:
                        hasFinger = true;
                        inert = false;
                        fingerX = fingerX0 = s.X;
                        fingerVx = s.Vx;
                        band = s.Band;
                        break;
                    case FakeEvent.Classify:
                    {
                        var sign = band ? -1.0 : 1.0;
                        if (band && host.Motion.Completion.Running) host.CaughtAt = host.Lift;
                        host.Driving = true;
                        host.DriveSetAside = !band;
                        host.DriveL0 = host.Lift;
                        host.DriveX0 = (float)(fingerX - sign * 8.0);
                        host.Log.Add(F(t) + " drive from Lift " + F(host.Lift));
                        break;
                    }
                    case FakeEvent.Release:
                        if (host.Driving)
                        {
                            var sign = host.DriveSetAside ? 1.0 : -1.0;
                            var travel = (fingerX - fingerX0) * sign;
                            var speed = fingerVx * sign;
                            bool cancelled;
                            var commit = FrontRoomsPhoneGesture.Commits((float)travel, (float)speed, 410.6f, 1000f, host.DriveSetAside, out cancelled);
                            var bring = !host.DriveSetAside;
                            host.EndDrive();
                            if (commit) { if (bring) host.Raise(t); else host.Lower(t); }
                            host.Log.Add(F(t) + " release: " + (commit ? "commit" : "to the rules' rest") + " at " + F(travel) + " pt");
                        }
                        hasFinger = false;
                        break;
                    case FakeEvent.Key:
                    {
                        var wasDriving = host.Driving;
                        host.EndDrive();
                        if (host.Raised) host.Lower(t); else host.Raise(t);
                        host.Log.Add(F(t) + " key PhoneDown" + (wasDriving ? " (the drive ends with no decision)" : ""));
                        if (hasFinger) inert = true;
                        break;
                    }
                    case FakeEvent.Dock:
                        host.Dock(t);
                        break;
                }
            }
            if (hasFinger && !inert) fingerX += fingerVx * Dt;
            host.Frame(t, hasFinger && !inert, fingerX);
        }
        return host;
    }

    static void Scenario(string name, FakeHost host, FakePose pose, double caught, double settled)
    {
        var rest = host.Pose == FakePose.Up ? 1f : 0f;
        var consistent = !host.Driving && !host.Motion.Completion.Running && host.Lift == rest && host.Pose == pose;
        var caughtOk = caught < 0 || Near(host.CaughtAt, caught, .012);
        var settledOk = settled < 0 || Near(host.SettledAt, settled, Dt + 1e-6);
        Check(consistent && host.Motion.Repairs == 0 && caughtOk && settledOk, name + ": ends " + pose + " at Lift exactly " + F(rest)
            + (caught >= 0 ? ", caught at Lift " + F(caught) : "") + (settled >= 0 ? ", settles at " + F(settled) + " s" : "")
            + ", the invariant never repairs (" + host.Pose + " Lift " + F(host.Lift) + ", caught " + F(host.CaughtAt) + ", settled "
            + F(host.SettledAt) + ", repairs " + host.Motion.Repairs + "; " + string.Join(" / ", host.Log.ToArray()) + ")");
    }

    static void Lifecycle()
    {
        Scenario("F3a a bring-back drag, RB at 0.15 s, let go short at 0.25 s",
            RunScenario(false, new[] { new Step(0, FakeEvent.FingerDown, 860, -300, true), new Step(.05, FakeEvent.Classify), new Step(.15, FakeEvent.Key), new Step(.25, FakeEvent.Release) }),
            FakePose.Up, -1, .5);
        Scenario("F3b a set-aside drag, RB at 0.15 s, let go short at 0.25 s",
            RunScenario(true, new[] { new Step(0, FakeEvent.FingerDown, 520, 300), new Step(.05, FakeEvent.Classify), new Step(.15, FakeEvent.Key), new Step(.25, FakeEvent.Release) }),
            FakePose.Away, -1, -1);
        Scenario("F4 a set-aside's OUT caught in the band, then let go short",
            RunScenario(true, new[] { new Step(0, FakeEvent.FingerDown, 520, 900), new Step(.03, FakeEvent.Classify), new Step(.20, FakeEvent.Release),
                new Step(.25, FakeEvent.FingerDown, 860, -200, true), new Step(.29, FakeEvent.Classify), new Step(.45, FakeEvent.Release) }),
            FakePose.Away, .34, -1);
        Scenario("F4b the same catch, then committed (raised from the Lift it caught)",
            RunScenario(true, new[] { new Step(0, FakeEvent.FingerDown, 520, 900), new Step(.03, FakeEvent.Classify), new Step(.20, FakeEvent.Release),
                new Step(.22, FakeEvent.FingerDown, 860, -700, true), new Step(.24, FakeEvent.Classify), new Step(.45, FakeEvent.Release) }),
            FakePose.Up, .544, .583);
        Scenario("F14 docked 0.05 s into a set-aside's OUT",
            RunScenario(true, new[] { new Step(0, FakeEvent.FingerDown, 520, 900), new Step(.03, FakeEvent.Classify), new Step(.20, FakeEvent.Release), new Step(.25, FakeEvent.Dock) }),
            FakePose.Docked, -1, -1);
        Scenario("keys from rest: aside 0.30 s, then back 0.35 s",
            RunScenario(true, new[] { new Step(0, FakeEvent.Key), new Step(.5, FakeEvent.Key) }), FakePose.Up, -1, .85);
        Scenario("keys mid-motion: aside, back at 0.12 s from the current a",
            RunScenario(true, new[] { new Step(0, FakeEvent.Key), new Step(.12, FakeEvent.Key) }), FakePose.Up, -1, .267);
        Scenario("a bring-back from the band committed at 150 pt",
            RunScenario(false, new[] { new Step(0, FakeEvent.FingerDown, 860, -520, true), new Step(.03, FakeEvent.Classify), new Step(.30, FakeEvent.Release) }),
            FakePose.Up, -1, .6);
    }

    // =================================================================== Band, MarkRect and pause per device (final_numbers F2, fix_numbers X3)

    sealed class Device
    {
        public string Name;
        public FrontRoomsHandheld.Profile Profile;
        public Rect Glass;
        public Vector2 Pause;
        public float BandFoot, BandTop, MarkY, BandW;
        public bool Hides;
    }

    static Device Dev(string name, FrontRoomsHandheld.Profile profile, float g0, float g1, float g2, float g3, float pauseX, float pauseY, float foot, float top, float markY,
        float bandW, bool hides) =>
        new Device { Name = name, Profile = profile, Glass = Rect.MinMaxRect(g0, g1, g2, g3), Pause = new Vector2(pauseX, pauseY), BandFoot = foot, BandTop = top, MarkY = markY,
            BandW = bandW, Hides = hides };

    static FrontRoomsHandheld.Profile Phone(string name, int w, int h, float scale, float side, float bottom, float corner, bool tablet = false, int orientation = 0) =>
        new FrontRoomsHandheld.Profile(name, w, h, scale, side, side, 0f, bottom, tablet, new Rect[0], orientation, new Vector4(corner, corner, corner, corner));

    /// <summary>The design's devices as its harness models them (runs/handplace/footprint: pixels, points, insets; the corner radii the
    /// code reads on iOS 26, the guided model's MOCK_CORNERS); the Duo's outer display from the code's own profiles. Since A91
    /// (2026-12-06) the glass columns are the view's own Measure at 100 % (checked in Layouts; the Duo inner and the iPad mini had
    /// drifted from it). Since 2026-12-11 the pause column is pause at the right bleed again, the same with the phone up or down
    /// (F2's "pause down" from before A91), the band's top 8 under its hit again (F2's), the band as wide as the side inset (48 to
    /// 72 pt), and the last column says pause hides under the raised phone at 100 %. Since the safe-area audit's 3B (12-11 23:2x)
    /// a tablet's pause stands 44 pt in from the right and the top (its keycap 28 pt from both), so its band's top is 10 pt lower.</summary>
    static Device[] Devices() => new[]
    {
        Dev("iPhone SE", Phone("iPhone SE", 1334, 750, 2f, 0f, 0f, 0f), 397.5f, 10f, 601f, 281f, 639f, 341f, 28f, 311f, 193f, 48f, true),
        Dev("iPhone 13 mini", Phone("iPhone 13 mini", 2340, 1080, 1080f / 375f, 50f, 21f, 44f), 497.222f, 30.556f, 736.111f, 349.306f, 773.6f, 334.2f, 29f, 304.18f, 90.5f, 50f, true),
        Dev("iPhone 15 Pro", Phone("iPhone 15 Pro", 2556, 1179, 3f, 59f, 21f, 55f), 521.667f, 31.333f, 772.333f, 365.333f, 810.4f, 348.4f, 29f, 318.437f, 99.5f, 59f, true),
        Dev("iPhone 16e", Phone("iPhone 16e", 2532, 1170, 3f, 47f, 21f, 47.33f), 516.333f, 31f, 765f, 362.333f, 804.4f, 348.0f, 29f, 317.967f, 98f, 48f, true),
        Dev("iPhone 16 Pro", Phone("iPhone 16 Pro", 2622, 1206, 3f, 62f, 21f, 62f), 536.333f, 31.333f, 792.667f, 373f, 830.5f, 355.3f, 29f, 325.257f, 104f, 62f, true),
        Dev("iPhone 16 Pro Max", Phone("iPhone 16 Pro Max", 2868, 1320, 3f, 62f, 21f, 62f), 587f, 32.333f, 867.667f, 406.333f, 912.5f, 393.3f, 29f, 363.257f, 123f, 62f, true),
        Dev("iPhone Duo outer, turn 3", FrontRoomsHandheld.IPhoneDuoOuterFlipped, 404.333f, 46f, 611f, 321.667f, 635.3f, 420.2f, 42f, 390.183f, 227f, 48f, true),
        Dev("iPhone Duo outer, turn 4", FrontRoomsHandheld.IPhoneDuoOuter, 404.333f, 78.333f, 611f, 354f, 650f, 432f, 78.33f, 402f, 227f, 48f, true),
        Dev("iPhone Duo inner", Phone("iPhone Duo inner", 2670, 1878, 1878f / 669f, 0f, 34f, 55f, false, 4), 567.474f, 51.297f, 859.583f, 441.013f, 907.134f, 625f, 42f, 595f, 262.2f, 48f, true),
        Dev("iPad mini 6", Phone("iPad mini 6", 2266, 1488, 2f, 0f, 20f, 21.5f, true), 676.5f, 39.5f, 1025.5f, 504.5f, 1089f, 700f, 28f, 670f, 248.2f, 48f, true),
        Dev("iPad Air 11", Phone("iPad Air 11", 2360, 1640, 2f, 0f, 20f, 18f, true), 704f, 41.5f, 1068f, 526.5f, 1136f, 776f, 28f, 746f, 248.2f, 48f, false),
        Dev("iPad Pro 11", Phone("iPad Pro 11", 2420, 1668, 2f, 0f, 20f, 18f, true), 722.5f, 41.5f, 1095.5f, 539f, 1166f, 790f, 28f, 760f, 248.2f, 48f, false),
        Dev("iPad Air 13", Phone("iPad Air 13", 2732, 2048, 2f, 0f, 20f, 18f, true), 869.5f, 46.5f, 1249.5f, 553.5f, 1322f, 980f, 28f, 950f, 248.2f, 48f, false),
        Dev("iPad Pro 13", Phone("iPad Pro 13", 2752, 2064, 2f, 0f, 20f, 18f, true), 879.5f, 47f, 1259.5f, 554f, 1332f, 988f, 28f, 958f, 248.2f, 48f, false),
    };

    static float DiscGap(Vector2 centre, float radius, Rect box)
    {
        var dx = Mathf.Max(box.xMin - centre.x, 0f, centre.x - box.xMax);
        var dy = Mathf.Max(box.yMin - centre.y, 0f, centre.y - box.yMax);
        return Mathf.Sqrt(dx * dx + dy * dy) - radius;
    }

    static void Layouts()
    {
        foreach (var d in Devices())
        {
            FrontRoomsHandheld.Force(d.Profile);
            var frame = FrontRoomsHandheld.ScreenPoints;
            var shape = FrontRoomsHandheld.Shape;
            var scale = FrontRoomsHandheld.DeviceControlsScale;
            // A91 (2026-12-06): the table's glass is the view's own at 100 % (Measure), and the whole body round it stays on the
            // display, its right edge 8 pt inside the view's, its left in the right half (A78's cap).
            var measured = MeasuredGlass(100);
            Check(Near(measured.xMin, d.Glass.xMin, .5) && Near(measured.yMin, d.Glass.yMin, .5) && Near(measured.xMax, d.Glass.xMax, .5)
                && Near(measured.yMax, d.Glass.yMax, .5), d.Name + ": the raised glass at 100 % " + F(d.Glass.xMin) + "-" + F(d.Glass.xMax) + " x "
                + F(d.Glass.yMin) + "-" + F(d.Glass.yMax) + " (" + F(measured.xMin) + "-" + F(measured.xMax) + " x " + F(measured.yMin) + "-" + F(measured.yMax) + ")");
            var body = KitBody(d.Glass);
            Check(body.xMax <= frame.x - 8f + .5f && body.xMin >= frame.x * .5f - .5f, d.Name + ": A91, the whole body on the display, 8 pt in, in the right half ("
                + F(body.xMin) + "-" + F(body.xMax) + " of " + F(frame.x) + ")");
            var down = new FrontRoomsTouchLayout(frame, shape.BleedSafe, scale, false, FrontRoomsHandheld.IsTablet, 0f);
            var up = new FrontRoomsTouchLayout(frame, shape.BleedSafe, scale, false, FrontRoomsHandheld.IsTablet, 0f, false, body);

            // Pause (2026-12-11, Red: back at the right bleed, as before A91): the same with the phone up or down (the "pause" column),
            // its base 28 pt in from the right edge, its keycap on the screen. It hides where the raised phone's box and its 8 pt meet
            // its 44 pt hit (the "hides" column: every iPhone, the Duo and the iPad mini 6 at 100 %), and only there: where it shows,
            // its hit is off the box + 8 (T20), under either glass cap (BodyHalf, the default, and GlassHalf).
            var pause = up.PauseCenter;
            Check(Near(pause.x, d.Pause.x, .15) && Near(pause.y, d.Pause.y, .15), d.Name + ": pause at (" + F(d.Pause.x) + ", " + F(d.Pause.y)
                + ") (" + F(pause.x) + ", " + F(pause.y) + ")");
            Check((pause - down.PauseCenter).sqrMagnitude < 1e-6f && Mathf.Abs(down.PauseCenterBase.x - (frame.x - down.PauseBleed)) < .01f,
                d.Name + ": pause stands at the right bleed (on a tablet 44 pt in, 3B) and does not move when the phone rises (12-11)");
            Check(up.PauseMeetsPhone(body) == d.Hides, d.Name + (d.Hides ? ": pause hides under the raised phone" : ": pause shows beside the raised phone")
                + " (the body's top " + F(body.yMax) + ", pause's hit from " + F(pause.y - 22f) + ")");
            var square = new Rect(pause.x - 22f, pause.y - 22f, 44f, 44f);
            var savedCap = FrontRoomsPhoneView.HandheldGlassCap;
            FrontRoomsPhoneView.HandheldGlassCap = FrontRoomsPhoneView.GlassCapReading.GlassHalf;
            var wideBody = KitBody(MeasuredGlass(100));
            FrontRoomsPhoneView.HandheldGlassCap = savedCap;
            foreach (var b in new[] { body, wideBody })
            {
                var keep = Rect.MinMaxRect(b.xMin - 8f, b.yMin - 8f, b.xMax + 8f, b.yMax + 8f);
                var ox = Mathf.Min(square.xMax, keep.xMax) - Mathf.Max(square.xMin, keep.xMin);
                var oy = Mathf.Min(square.yMax, keep.yMax) - Mathf.Max(square.yMin, keep.yMin);
                var meets = ox > .01f && oy > .01f;
                Check(meets == up.PauseMeetsPhone(b), d.Name + ": pause hides exactly where its 44 pt hit meets the raised phone + 8 (T20; body "
                    + F(b.xMin) + "-" + F(b.xMax) + " x 0-" + F(b.yMax) + ")");
            }
            Check(pause.x + 16f <= frame.x + .01f && pause.y + 16f <= frame.y + .01f, d.Name + ": pause's keycap stays on the screen");
            Check(up.MeetsRaisedGlass(up.UseCenter, up.UseRadius) && !down.MeetsRaisedGlass(down.UseCenter, down.UseRadius),
                d.Name + ": USE's disc is under the raised phone + 8, so BACK there is not shown (B8)");

            // The band (GESTURE_SPEC 4.1): as wide as the view's side inset, 48 to 72 pt (2026-12-11; A94's 30 pt, 48 on a large view,
            // until then: the "band" column); its foot as F2 has it, its top 8 under pause's hit again (F2's, from before A91). Where
            // it is the side inset (the Face ID iPhones), USE's hit keeps at least 24 pt from it (the research's floor; 28 here).
            var band = FrontRoomsPhoneGesture.Band(down, shape);
            var bw = d.BandW;
            if (down.SafeRight >= FrontRoomsPhoneGesture.BandWidthMin)
                Check(band.xMin - (down.UseCenter.x + down.UseHitRadius) >= 24f, d.Name + ": USE's hit keeps " + F(band.xMin - (down.UseCenter.x + down.UseHitRadius))
                    + " pt from the band (24 or more)");
            Check(Near(band.xMin, frame.x - bw, .5) && Near(band.xMax, frame.x, .5) && Near(band.yMin, d.BandFoot, .2) && Near(band.yMax, d.BandTop, .2),
                d.Name + ": the band x " + F(frame.x - bw) + "-" + F(frame.x) + ", y " + F(d.BandFoot) + "-" + F(d.BandTop) + " (" + F(band.xMin) + "-" + F(band.xMax)
                + ", " + F(band.yMin) + "-" + F(band.yMax) + ")");

            // The edge mark (L2): X3's row, and PHONE's box (Bayon 17 with its keyline, 39 x 22 pt, right edge 23.5 pt in) at least
            // 4 pt clear of USE's disc (reviews C8, F12; T28).
            var mark = FrontRoomsPhoneGesture.MarkRect(down, shape);
            var row = mark.center.y;
            var word = Rect.MinMaxRect(frame.x - 23.5f - 39f, row - 11f, frame.x - 23.5f, row + 11f);
            var gap = DiscGap(down.UseCenter, down.UseRadius, word);
            Check(Near(row, d.MarkY, .5) && gap >= 3.95f, d.Name + ": the edge mark's row at y " + F(d.MarkY) + ", PHONE " + F(gap) + " pt clear of USE's disc (y "
                + F(row) + ")");
            Check(row - 22f >= band.yMin - .5f && row + 22f <= band.yMax + .5f, d.Name + ": the groove (44 pt) lies inside the band");
        }
        FrontRoomsHandheld.ClearForce();
    }

    // =================================================================== the glass at the right edge clears the display (build_now B1.3-B1.4)

    // The design's devices and the code's own profiles beside them: the settled Duo outer (its camera and keep-out reported), the
    // Duo inner at @3 and with its FaceTime camera running, an Android 20:9 phone, the Editor's iPhone and iPad.
    static FrontRoomsHandheld.Profile[] ShapeProfiles()
    {
        var list = new List<FrontRoomsHandheld.Profile>();
        foreach (var d in Devices()) list.Add(d.Profile);
        list.Add(FrontRoomsHandheld.IPhoneDuoOuterFlippedSettled);
        list.Add(FrontRoomsHandheld.IPhoneDuoInner);
        list.Add(FrontRoomsHandheld.IPhoneDuoInnerCameraOn);
        list.Add(FrontRoomsHandheld.Android20x9);
        list.Add(FrontRoomsHandheld.IPhonePro);
        list.Add(FrontRoomsHandheld.IPad11);
        return list.ToArray();
    }

    /// <summary>build_now B1.4, the top limit ("an assert plus an Editor test, not a branch"): the view's own glass (Measure, by
    /// reflection, as it is private) at every PHONE TEXT SIZE step stays on the display, its top out of the top-right corner, its
    /// bottom out of the bottom-right one (the lift, B1.3) and every camera 12 pt clear. A corner counts as
    /// FrontRoomsHandheld.ClearRect counts it and as the lift does: the glass's corner inside the corner's square and farther than
    /// r - 16 pt from the arc's centre (the square alone would fail the iPhone 16e, whose glass enters it by a third of a point,
    /// 20 pt from the arc's centre). With the cap it never binds on a listed device: the Duo outer's top 390 under 407 and 422.3
    /// under 466, the Duo inner's 537.9 at LARGE under 614 and under its FaceTime camera's 599.</summary>
    static void GlassClear()
    {
        var measure = typeof(FrontRoomsPhoneView).GetMethod("Measure", BindingFlags.NonPublic | BindingFlags.Static, null,
            new[] { typeof(Vector2), typeof(Rect), typeof(int), typeof(bool) }, null);
        Check(measure != null, "FrontRoomsPhoneView.Measure(Vector2, Rect, int, bool) is there to measure the glass");
        if (measure == null) return;
        var steps = new[] { 100, 125, 150, 175, 200 };
        foreach (var p in ShapeProfiles())
        {
            FrontRoomsHandheld.Force(p);
            var shape = FrontRoomsHandheld.Shape;
            var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
            var view = FrontRoomsHandheld.ScreenPixels;
            // The view's HandheldSafe: the bleed safe area, else iOS's own.
            var safe = FrontRoomsHandheld.BleedSafeAreaPixels;
            if (safe.width <= 0f || safe.height <= 0f) safe = FrontRoomsHandheld.SafeAreaPixels;
            string fault = null;
            var top = 0f;
            foreach (var step in steps)
            {
                var m = measure.Invoke(null, new object[] { view, safe, step, false });
                var px = (Rect)m.GetType().GetField("screen", BindingFlags.Public | BindingFlags.Instance).GetValue(m);
                var glass = new Rect(px.x / scale, px.y / scale, px.width / scale, px.height / scale);
                top = Mathf.Max(top, glass.yMax);
                var why = GlassMeets(glass, shape);
                // A91: the whole body on the display, 8 pt inside its right edge, its left in the right half
                var body = KitBody(glass);
                if (why == null && (body.xMax > shape.Frame.x - 8f + .5f || body.xMin < shape.Frame.x * .5f - .5f))
                    why = "A91: the body " + F(body.xMin) + "-" + F(body.xMax) + " is not whole on the display's right half";
                if (why != null && fault == null)
                    fault = step + " %: the glass " + F(glass.xMin) + "-" + F(glass.xMax) + " x " + F(glass.yMin) + "-" + F(glass.yMax) + " " + why;
            }
            Check(fault == null, p.Name + ": the glass at the right edge clears the corners and cameras at 100-200 % (its top at most "
                + F(top) + " of " + F(shape.Frame.y) + " pt)" + (fault == null ? string.Empty : "; " + fault));
        }
        FrontRoomsHandheld.ClearForce();
    }

    /// <summary>VL591 (Red 12-11 22:29 in the info design chat): on a desktop view wider than 16:9 the raised phone keeps its 16:9
    /// place, the right edge of the centred 16:9 frame of the view's height (FrontRoomsPhoneView.DeskRight). The glass at 100 %,
    /// (x, y from the bottom, w, h) in px, from the info design line's aspect_place.py (frame16), which mirrors Measure: 16:9 stays,
    /// 21:9 and 32:9 move in. 16:9 and 16:10 keep the safe area's own edge.</summary>
    static void DesktopWideFrame()
    {
        var measure = typeof(FrontRoomsPhoneView).GetMethod("Measure", BindingFlags.NonPublic | BindingFlags.Static, null,
            new[] { typeof(Vector2), typeof(Rect), typeof(int), typeof(bool) }, null);
        var deskRight = typeof(FrontRoomsPhoneView).GetMethod("DeskRight", BindingFlags.NonPublic | BindingFlags.Static);
        Check(measure != null && deskRight != null, "FrontRoomsPhoneView.Measure and DeskRight are there to place the desktop glass");
        if (measure == null || deskRight == null) return;
        FrontRoomsHandheld.ClearForce();
        // view w, view h, then the glass: x, y, w, h
        var cases = new[]
        {
            new[] { 1920, 1080, 1526, 269, 288, 384 },
            new[] { 2560, 1440, 2034, 359, 384, 512 },
            new[] { 2560, 1080, 1846, 269, 288, 384 },
            new[] { 3440, 1440, 2474, 359, 384, 512 },
            new[] { 5120, 1440, 3314, 359, 384, 512 },
            new[] { 1920, 822, 1390, 205, 219, 292 },
        };
        foreach (var c in cases)
        {
            var view = new Vector2(c[0], c[1]);
            var safe = new Rect(0f, 0f, c[0], c[1]);
            var m = measure.Invoke(null, new object[] { view, safe, 100, false });
            var g = (Rect)m.GetType().GetField("screen", BindingFlags.Public | BindingFlags.Instance).GetValue(m);
            var ok = Mathf.Abs(g.x - c[2]) < .5f && Mathf.Abs(g.y - c[3]) < .5f && Mathf.Abs(g.width - c[4]) < .5f && Mathf.Abs(g.height - c[5]) < .5f;
            Check(ok, "desktop " + c[0] + "x" + c[1] + " at 100 %: the glass (" + F(g.x) + ", " + F(g.y) + ", " + F(g.width) + " x " + F(g.height)
                + ") is (" + c[2] + ", " + c[3] + ", " + c[4] + " x " + c[5] + ")");
        }
        // 16:9 and 16:10: the 16:9 frame reaches the view's edge or past it, so the safe area's edge holds, exactly
        foreach (var v in new[] { new Vector2(1920f, 1080f), new Vector2(2560f, 1440f), new Vector2(3840f, 2160f), new Vector2(1920f, 1200f), new Vector2(2560f, 1600f) })
        {
            var edge = (float)deskRight.Invoke(null, new object[] { v, new Rect(0f, 0f, v.x, v.y) });
            Check(Mathf.Approximately(edge, v.x), "desktop " + F(v.x) + "x" + F(v.y) + ": DeskRight " + F(edge) + " is the view's own edge");
        }
    }

    // A91: the visual line's body round a glass in points, as FrontRoomsPhoneView.BodyBox has it (the kit's ratios; a 3 : 4 glass neither
    // stretches nor grows): 0.60893 h left of the glass's centre, 0.58929 h right, from the frame's bottom to 0.43036 h over its top.
    static Rect KitBody(Rect g) =>
        Rect.MinMaxRect(g.center.x - .60893f * g.height, 0f, g.center.x + .58929f * g.height, g.yMax + .43036f * g.height);

    // The view's own glass in points at PHONE TEXT SIZE <paramref name="step"/> on the forced profile (Measure, by reflection).
    static Rect MeasuredGlass(int step)
    {
        var measure = typeof(FrontRoomsPhoneView).GetMethod("Measure", BindingFlags.NonPublic | BindingFlags.Static, null,
            new[] { typeof(Vector2), typeof(Rect), typeof(int), typeof(bool) }, null);
        if (measure == null) return new Rect();
        var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        var safe = FrontRoomsHandheld.BleedSafeAreaPixels;
        if (safe.width <= 0f || safe.height <= 0f) safe = FrontRoomsHandheld.SafeAreaPixels;
        var m = measure.Invoke(null, new object[] { FrontRoomsHandheld.ScreenPixels, safe, step, false });
        var px = (Rect)m.GetType().GetField("screen", BindingFlags.Public | BindingFlags.Instance).GetValue(m);
        return new Rect(px.x / scale, px.y / scale, px.width / scale, px.height / scale);
    }

    // What a glass in points meets of the display's shape, or null.
    static string GlassMeets(Rect g, FrontRoomsHandheld.DisplayShape s)
    {
        const float slack = .01f;
        if (g.xMin < -slack || g.yMin < -slack || g.xMax > s.Frame.x + slack || g.yMax > s.Frame.y + slack) return "runs off the display";
        var tr = s.Corners.w;
        if (CornerMeets(g.xMax - (s.Frame.x - tr), g.yMax - (s.Frame.y - tr), tr)) return "meets the top-right corner (r " + F(tr) + ")";
        var br = s.Corners.y;
        if (CornerMeets(g.xMax - (s.Frame.x - br), br - g.yMin, br)) return "meets the bottom-right corner (r " + F(br) + ")";
        if (s.Cutouts != null)
            foreach (var c in s.Cutouts)
                if (c.xMax + 12f > g.xMin + slack && c.xMin - 12f < g.xMax - slack && c.yMax + 12f > g.yMin + slack && c.yMin - 12f < g.yMax - slack)
                    return "comes within 12 pt of a camera at " + F(c.xMin) + "-" + F(c.xMax) + " x " + F(c.yMin) + "-" + F(c.yMax);
        return null;
    }

    // A corner of radius r against a glass corner dx, dy inside its square: ClearRect's test with the HUD's 16 pt (HandheldLift's).
    static bool CornerMeets(float dx, float dy, float r)
    {
        if (r <= FrontRoomsHandheld.HudCornerGap || dx <= .01f || dy <= .01f) return false;
        var room = r - FrontRoomsHandheld.HudCornerGap;
        return dx * dx + dy * dy > room * room;
    }

    // =================================================================== the touch layer's own parts

    // A fake host frame (BUILD_BRIEF 3.4): TOGGLE: PhoneLowerDown lowers only while raised, PhoneRaiseDown raises only while not,
    // PhoneDown toggles. HOLD: PhoneDown or PhoneRaiseDown with PhoneHeld raises, PhoneLowerDown lowers, the hold's release lowers.
    // N30's PHONE hint is marked only from the physical frame (review F7): its PhoneDown in TOGGLE, its held key's release in HOLD.
    static bool HostFrame(bool hold, bool raised, FrontRoomsInput.FrameSnapshot merged, FrontRoomsInput.FrameSnapshot physical, ref bool physicalHeldWas,
        ref bool marked)
    {
        var physicalRelease = physicalHeldWas && !physical.PhoneHeld;
        physicalHeldWas = physical.PhoneHeld;
        if (hold)
        {
            if ((merged.PhoneDown || merged.PhoneRaiseDown) && merged.PhoneHeld && !raised) return true;
            if (merged.PhoneLowerDown && raised) return false;
            if (!merged.PhoneHeld && raised)
            {
                if (physicalRelease) marked = true;
                return false;
            }
            return raised;
        }
        if (merged.PhoneLowerDown) return false;
        if (merged.PhoneRaiseDown) return true;
        if (!merged.PhoneDown) return raised;
        if (raised && physical.PhoneDown) marked = true;
        return !raised;
    }

    static FrontRoomsInput.FrameSnapshot Frame(bool down = false, bool held = false, bool raise = false, bool lower = false) =>
        new FrontRoomsInput.FrameSnapshot(Vector2.zero, Vector2.zero, phoneDown: down, phoneHeld: held, phoneRaiseDown: raise, phoneLowerDown: lower);

    static void TouchLayer()
    {
        // The speed trace (the touch layer's): least squares over its window only.
        var trace = new FrontRoomsTouchControls.SpeedTrace();
        for (var i = 0; i <= 10; i++) trace.Add(i / 60f, 100f + 300f * i / 60f);
        Check(Near(trace.Slope(10 / 60f, .08f), 300, .5), "the speed trace: 300 pt/s over its last 80 ms (" + F(trace.Slope(10 / 60f, .08f)) + ")");
        trace.Clear();
        for (var i = 0; i <= 10; i++) trace.Add(i / 60f, i < 7 ? 0f : 90f * (i - 6) / 60f);
        Check(Near(trace.Slope(10 / 60f, .06f), 90, .5), "the speed trace's 60 ms window sees only the last move (" + F(trace.Slope(10 / 60f, .06f)) + ")");
        trace.Clear();
        trace.Add(0f, 5f);
        Check(trace.Slope(0f, .08f) == 0f, "the speed trace: one sample is no speed");

        // The three phone intents are one frame long (review F6), and ClearTouchState lets HOLD's thumb go.
        var root = new GameObject("PHONE GESTURE TEST") { hideFlags = HideFlags.HideAndDontSave };
        root.SetActive(false);
        try
        {
            var controls = root.AddComponent<FrontRoomsTouchControls>();
            var type = typeof(FrontRoomsTouchControls);
            const BindingFlags Private = BindingFlags.Instance | BindingFlags.NonPublic;
            var names = new[] { "framePhoneDown", "frameRaiseDown", "frameLowerDown" };
            var fields = new FieldInfo[names.Length];
            var found = true;
            for (var i = 0; i < names.Length; i++)
            {
                fields[i] = type.GetField(names[i], Private);
                if (fields[i] == null) found = false;
                else fields[i].SetValue(controls, true);
            }
            Check(found, "the touch layer has its three phone intents");
            if (found)
            {
                type.GetMethod("BeginFrame", Private).Invoke(controls, null);
                var cleared = true;
                foreach (var field in fields) if ((bool)field.GetValue(controls)) cleared = false;
                Check(cleared, "review F6: BeginFrame clears PhoneDown, PhoneRaiseDown and PhoneLowerDown");
                var hold = type.GetField("holdId", Private);
                hold.SetValue(controls, 3);
                fields[1].SetValue(controls, true);
                Check(controls.PhoneHeld, "HOLD's thumb down is FrameSnapshot.PhoneHeld");
                type.GetMethod("ClearTouchState", Private).Invoke(controls, null);
                Check(!controls.PhoneHeld && (int)hold.GetValue(controls) == -1 && !(bool)fields[1].GetValue(controls),
                    "ClearTouchState lets HOLD's thumb go and drops the intents");
            }
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(root);
        }

        // HOLD's and TOGGLE's intents through a fake host frame (GESTURE_SPEC section 7), N30 from the physical frame only (F7).
        var none = Frame();
        var heldWas = false;
        var marked = false;
        Check(HostFrame(false, true, Frame(raise: true), none, ref heldWas, ref marked), "TOGGLE: a bring-back's PhoneRaiseDown never lowers a raised phone");
        Check(!HostFrame(false, false, Frame(lower: true), none, ref heldWas, ref marked), "TOGGLE: a set-aside's PhoneLowerDown never raises a phone that is down");
        Check(HostFrame(false, false, Frame(down: true), none, ref heldWas, ref marked) && !HostFrame(false, true, Frame(down: true), none, ref heldWas, ref marked),
            "TOGGLE: PhoneDown (a key, PH3's chip, the dock's band, PHONE BY TAP) toggles");
        Check(!marked, "N30: a finger's stroke never marks the PHONE hint (review F7)");
        Check(HostFrame(true, false, Frame(raise: true, held: true), none, ref heldWas, ref marked), "HOLD: the bring-back's crossing with the thumb down raises");
        Check(HostFrame(true, true, Frame(held: true), none, ref heldWas, ref marked) && !HostFrame(true, true, none, none, ref heldWas, ref marked),
            "HOLD: up while the thumb holds, down at its lift");
        Check(!marked, "N30: HOLD's thumb lifting, with a pad in hand, marks nothing (review F7)");
        heldWas = false;
        HostFrame(true, false, Frame(down: true, held: true), Frame(down: true, held: true), ref heldWas, ref marked);
        HostFrame(true, true, none, none, ref heldWas, ref marked);
        Check(marked, "N30: a pad's held RB released marks the PHONE hint");
        marked = false;
        HostFrame(false, true, Frame(down: true), Frame(down: true), ref heldWas, ref marked);
        Check(marked, "N30: a key's PHONE that lowers marks the PHONE hint");
    }
}
