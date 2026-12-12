using UnityEngine;
using Ease = FrontRoomsTouchMotion.Ease;

/// <summary>
/// The first-take guide on the marks that already stand there (交互设计, 2026-12-11; 游戏视觉's design 17.12 of
/// structures_assets/phone_take_shot/design.md, its numbers in 17.3-17.6). Red, 12-11 17:50:29 in 交互设计's chat, on the guide's
/// first film: "为什么不直接引用PHONE字样位置的箭头去做现在做的motion transition而是新添加一个下方的箭头组合呢？". So the guide draws
/// nothing of its own: one lesson in two beats, dealt by the take (FrontRoomsPhoneTakeShot.GuideDeal) and moved on by the phone's
/// own events.
/// - Beat A, PUT AWAY, while the phone is up after the take's landing: on touch L3 (PUT AWAY beside the shell, its trio on the
///   left plastic) runs its trio along L3's row, under the lit panel and out past the screen's right edge, the lead in accent as
///   it comes out (FrontRoomsTouchControlsView); keys and pads, N30's PHONE line (FrontRoomsPhoneHints).
/// - Beat B, the way back, from that put-away until the first bring-back: on touch a trail of three out of L2's chevron on L2's
///   own row, its resting chevron the lead (游戏视觉, 12-11 19:0x); keys and pads, N30's line at the right edge.
/// This class keeps the beat and its clock and works out the poses; the drawers apply their own gates (per input, until learned:
/// touch TaughtPhoneAside / TaughtPhoneEdge, keys and pads N30's PHONE bit) and draw nothing while the phone is not live (Caught,
/// pause, a close-up, a menu, the run's end): on the way back the beat is dealt again 0.3 s later, its motion from period 1.
/// Nothing here allocates per frame or makes a sound.
/// </summary>
public static class FrontRoomsPhoneGuide
{
    public enum Beat { None, PutAway, BringBack }

    // =================================================================== the timetable (design 17.6; 游戏视觉 12-11 19:0x)

    /// <summary>Beat A: PUT AWAY rises 6 pt and fades in over 0.14 s (X2's words); the trio fades in at its start pose (compressed
    /// at the left clip) sliding 5 pt from the left over 0.14 s; it holds to 0.24 s; then each chevron runs the track InCubic over
    /// 0.70 s, the lead first, the others 0.05 s apart, so the trio stretches as it speeds up. The second push 1.40 s after the
    /// first; the still (the trio at rest) from 2.80 s; a period is 5.20 s; three periods, then the still until the beat ends.</summary>
    public const float WordIn = .14f, WordRise = 6f, TrioIn = .14f, TrioSlide = 5f, PushAt = .24f, Run = .70f, Stagger = .05f,
        PushEvery = 1.40f, StillAt = 2.80f, Period = 5.20f;
    public const int Periods = 3;
    /// <summary>The track's stretch behind the lit panel, points (one virtual track: the left plastic, 40 pt hidden, the right
    /// plastic, off the edge). The track is long enough that the lead leaves the screen's edge at 0.66 s of its 0.70 s run:
    /// InCubic(0.66 / 0.70) = 0.838 of it (16 Pro: under the panel at 0.66 s from the deal, out at 0.77 in accent, off the edge
    /// at 0.90, the rear gone by 1.04).</summary>
    public const float HiddenRun = 40f, ExitShare = .838f;
    /// <summary>The glyph: A78's chevron at 1.25 x (12.5 pt between the cap centres, arms 5.25 across, a 2.5 pt stroke), pitch
    /// 9.4 pt at rest and 6.9 compressed; its half width with the HUD keyline.</summary>
    public const float Size = 1.25f, PitchRest = 9.4f, PitchTight = 6.9f, HalfWidth = 4.9f;
    /// <summary>L3's place (design 17.5): PUT AWAY right-aligned 8 pt left of the shell's edge, its caps on L2's row; the trio at
    /// rest from 4 pt inside the shell's edge (12 pt after the word), the left clip there.</summary>
    public const float WordGap = 8f, ShellClip = 4f;
    /// <summary>Dealt again this long after the way back (a resume, a close-up shut, a spring-back's Up, a change of input).</summary>
    public const float RedealWait = .3f;
    /// <summary>Out in 0.10 s, InCubic (a push, a key, RUN, the end).</summary>
    public const float Out = .10f;
    /// <summary>Reduce Motion: a still mark, alpha in and out over at most 108 ms; no rise, no run, no accent.</summary>
    public const float ReducedFade = .108f;

    /// <summary>Beat B (游戏视觉 12-11 19:0x on design 17.6): each cycle (1.40 s) L2's resting chevron is the lead: it leaves its rest,
    /// growing 1.0 to 1.25 x over 0.10 s (OutCubic), and runs in along L2's row over 0.55 s (OutCubic); the other two are born at the
    /// rest 0.05 and 0.10 s later at 1.25 x, so all three have arrived by 0.65 s, at the rest pitch behind the lead; the lead is in
    /// accent 0.65-0.79; the three fade 0.79-0.91 (InCubic); a new resting chevron fades in at 1.0 x from 0.91 (0.14 s, OutCubic).
    /// In HOLD the lead holds 0.6 s longer in accent. A period is two cycles and 2.4 s with L2 alone; three periods or the first
    /// bring-back. PHONE goes out once a period, as its first cycle starts (0.10 s), and comes back with the still (0.14 s).</summary>
    public const float CycleB = 1.40f, ArriveB = .55f, LeadGrow = .10f, BornIn = .08f, AccentB = .65f, AccentEndB = .79f, FadeEndB = .91f,
        RestIn = .14f, HoldLonger = .6f, StillB = 2.4f;
    /// <summary>Each period opens with PHONE going out (0.10 s) before the trail leaves: the lead reaches the word 20 ms into its run,
    /// so a word still fading under it read as a clash on the 12-11 frames; the two cycles follow.</summary>
    public const float WordLeadB = .10f;
    /// <summary>The run's length in from the chevron's rest: the commit distance (FrontRoomsPhoneGesture.CommitPoints), less where
    /// USE's disc would meet the lead (it keeps UseGap from the disc: the 16 Pro and 16 Pro Max, whose island rule sets L2's row at or
    /// inside USE's disc).</summary>
    public const float TrackB = 110f, UseGap = 4f;
    /// <summary>Beat B begins this long after the put-away's commit: a touch stroke's (once L2's 0.4 s birth is done), a key's, a
    /// pad's or RUN's (once the 0.10 s dark and the 0.30 s aside are done).</summary>
    public const float AfterTouchCommit = .45f, AfterKeyCommit = .40f;

    // =================================================================== the beat in play

    /// <summary>The beat in play (None: nothing to teach now).</summary>
    public static Beat Current { get; private set; }
    /// <summary>When the beat's clock reads 0, on FrontRoomsTouchMotion's clock; after now while the beat waits.</summary>
    public static float ClockFrom { get; private set; }
    /// <summary>The beat's clock: seconds since ClockFrom (negative while it waits).</summary>
    public static float Clock => FrontRoomsTouchMotion.Now - ClockFrom;
    /// <summary>A touch push is under way on beat A (AsideDragStarted, neither cancelled nor committed): beat A goes out in 0.10 s.</summary>
    public static bool Pushing { get; private set; }
    /// <summary>The guide was hidden (the phone not live) and is waiting for the way back.</summary>
    public static bool Halted { get; private set; }

    static bool pushSeen, redealOnUp;
    static int lastMode = -1, tickFrame = -1;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Current = Beat.None;
        ClockFrom = 0f;
        Pushing = Halted = pushSeen = redealOnUp = false;
        lastMode = tickFrame = -1;
    }

    // The take's own event is reset at SubsystemRegistration with its statics; this subscribes after that, once a launch (and once a
    // play session in the Editor with domain reload off).
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Subscribe()
    {
        FrontRoomsPhoneTakeShot.GuideDeal -= OnDeal;
        FrontRoomsPhoneTakeShot.GuideDeal += OnDeal;
        FrontRoomsPhone.AsideDragStarted -= OnAsideDragStarted;
        FrontRoomsPhone.AsideDragStarted += OnAsideDragStarted;
        FrontRoomsPhone.AsideDragCancelled -= OnAsideDragCancelled;
        FrontRoomsPhone.AsideDragCancelled += OnAsideDragCancelled;
        FrontRoomsPhone.LowerStarted -= OnLowerStarted;
        FrontRoomsPhone.LowerStarted += OnLowerStarted;
        FrontRoomsPhone.RaiseStarted -= OnRaiseStarted;
        FrontRoomsPhone.RaiseStarted += OnRaiseStarted;
        FrontRooms3DGame.MapRunEnded -= End;
        FrontRooms3DGame.MapRunEnded += End;
    }

    static void OnDeal(FrontRoomsPhoneTakeShot.GuideBeat beat) =>
        Deal(beat == FrontRoomsPhoneTakeShot.GuideBeat.PutAway ? Beat.PutAway : Beat.BringBack, FrontRoomsTouchMotion.Now);

    /// <summary>Deals <paramref name="beat"/> with its clock at 0 at <paramref name="at"/> (the take's deal; the tests' too).</summary>
    public static void Deal(Beat beat, float at)
    {
        Current = beat;
        ClockFrom = at;
        Pushing = pushSeen = redealOnUp = Halted = false;
    }

    /// <summary>Ends the guide (the run's end, a bring-back, beat B's three periods).</summary>
    public static void End()
    {
        Current = Beat.None;
        Pushing = pushSeen = redealOnUp = Halted = false;
    }

    /// <summary>A touch push recognised on the raised phone (FrontRoomsPhone.AsideDragStarted).</summary>
    public static void OnAsideDragStarted()
    {
        if (Current != Beat.PutAway) return;
        Pushing = true;
        pushSeen = true;
    }

    /// <summary>A short push sprang back: beat A is dealt again 0.3 s after the phone stands Up.</summary>
    public static void OnAsideDragCancelled()
    {
        if (Current != Beat.PutAway) return;
        Pushing = false;
        redealOnUp = true;
    }

    /// <summary>The put-away (a touch commit, a key, a pad, RUN): beat A ends and beat B waits for the phone to be aside.</summary>
    public static void OnLowerStarted()
    {
        if (Current != Beat.PutAway) return;
        var after = pushSeen ? AfterTouchCommit : AfterKeyCommit;
        Deal(Beat.BringBack, FrontRoomsTouchMotion.Now + after);
    }

    /// <summary>A raise by any input: beat B has been answered.</summary>
    public static void OnRaiseStarted()
    {
        if (Current == Beat.BringBack) End();
    }

    /// <summary>Once a frame from each drawer (the touch view, N30), before it reads the beat: the phone not live halts the guide
    /// (its drawers draw nothing in that frame) and its return deals it again 0.3 s later; a spring-back's Up deals beat A again;
    /// beat B ends after its three periods. <paramref name="hold"/>: RAISE PHONE is HOLD (beat B's longer cycle).</summary>
    public static void Tick(bool hold)
    {
        if (tickFrame == Time.frameCount) return;
        tickFrame = Time.frameCount;
        if (Current == Beat.None) return;
        var now = FrontRoomsTouchMotion.Now;
        if (!FrontRoomsPhone.Live) { Halted = true; return; }
        if (Halted)
        {
            Halted = false;
            Pushing = false;
            ClockFrom = now + RedealWait;
        }
        if (redealOnUp && FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up && FrontRoomsPhone.Lift >= 1f)
        {
            redealOnUp = false;
            ClockFrom = now + RedealWait;
        }
        if (Current == Beat.BringBack && now - ClockFrom >= Periods * PeriodB(hold)) End();
    }

    /// <summary>The drawer of <paramref name="mode"/> (0 touch, 1 keys, 2 pad) draws the beat this frame: a change of input deals the
    /// beat again for the new one, 0.3 s later.</summary>
    public static void Draws(int mode)
    {
        if (lastMode == mode) return;
        var first = lastMode < 0;
        lastMode = mode;
        if (!first && Current != Beat.None) ClockFrom = FrontRoomsTouchMotion.Now + RedealWait;
    }

    // =================================================================== the poses

    /// <summary>One chevron of a pose: its centre's x in points (beat A: from the view's left; beat B: from the view's right edge,
    /// negative inward), its alpha, its size (1 = A78's 10 pt chevron), whether it is drawn in accent, and whether it is behind the
    /// lit panel (beat A; the clip hides it there anyway).</summary>
    public struct Mark
    {
        public float X, Alpha, Size;
        public bool Accent, Behind;
    }

    /// <summary>Beat A's track on L3's row, points from the view's left: the trio's left edge at rest (the left clip), the lit panel's
    /// edges, the screen's right edge; Across: 游戏视觉's second film, the trio running across the glass instead of under it.</summary>
    public struct TrackA
    {
        public float TrioLeft, PanelLeft, PanelRight, ScreenRight;
        public bool Across;
    }

    /// <summary>The chevron j's (0 the lead, the rightmost; 2 the rear) centre at rest and compressed.</summary>
    public static float RestX(TrackA g, int j) => g.TrioLeft + HalfWidth + (2 - j) * PitchRest;
    public static float TightX(TrackA g, int j) => g.TrioLeft + HalfWidth + (2 - j) * PitchTight;

    /// <summary>The visible run on the left plastic from chevron j's start until it is wholly under the panel.</summary>
    public static float LeftRun(TrackA g, int j) => Mathf.Max(0f, g.PanelLeft + HalfWidth - TightX(g, j));

    /// <summary>The track's length: the lead's left run, the hidden stretch and the right plastic until off the edge, over ExitShare.</summary>
    public static float TrackLength(TrackA g)
    {
        if (g.Across) return Mathf.Max(1f, g.ScreenRight + HalfWidth - TightX(g, 0)) / ExitShare;
        var right = g.ScreenRight + HalfWidth - (g.PanelRight - HalfWidth);
        return Mathf.Max(1f, LeftRun(g, 0) + HiddenRun + right) / ExitShare;
    }

    /// <summary>Chevron j <paramref name="s"/> points along the track: its x, and whether it is behind the panel.</summary>
    public static float TrackX(TrackA g, int j, float s, out bool behind)
    {
        behind = false;
        var x0 = TightX(g, j);
        if (g.Across) return x0 + s;
        var left = LeftRun(g, j);
        if (s <= left) return x0 + s;
        if (s <= left + HiddenRun)
        {
            behind = true;
            return Mathf.Lerp(g.PanelLeft + HalfWidth, g.PanelRight - HalfWidth, (s - left) / HiddenRun);
        }
        return g.PanelRight - HalfWidth + (s - left - HiddenRun);
    }

    /// <summary>
    /// Beat A at clock <paramref name="t"/> (seconds from the deal): PUT AWAY's alpha and how far under its place it stands (its 6 pt
    /// rise), and the three chevrons in <paramref name="trio"/> (length 3). Reduce Motion: the word and the trio at rest, alpha only.
    /// <paramref name="noAccent"/>: REDUCE FLASHING (no accent anywhere).
    /// </summary>
    public static void PoseA(float t, TrackA g, bool reduced, bool noAccent, out float wordAlpha, out float wordDrop, Mark[] trio)
    {
        for (var j = 0; j < 3; j++) trio[j] = new Mark { X = RestX(g, j), Alpha = 0f, Size = Size };
        wordAlpha = 0f;
        wordDrop = 0f;
        if (t < 0f) return;
        if (reduced)
        {
            var a = Mathf.Clamp01(t / ReducedFade);
            wordAlpha = a;
            for (var j = 0; j < 3; j++) trio[j].Alpha = a;
            return;
        }
        var w = FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, t / WordIn);
        wordAlpha = w;
        wordDrop = WordRise * (1f - w);
        var k = Mathf.FloorToInt(t / Period);
        if (k >= Periods)
        {
            for (var j = 0; j < 3; j++) trio[j].Alpha = 1f;
            return;
        }
        var tp = t - k * Period;
        if (tp >= StillAt)
        {
            var e = FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (tp - StillAt) / TrioIn);
            for (var j = 0; j < 3; j++) trio[j].Alpha = e;
            return;
        }
        var n = tp < PushEvery ? 0 : 1;
        var c = tp - n * PushEvery;
        var length = TrackLength(g);
        for (var j = 0; j < 3; j++)
        {
            var tight = TightX(g, j);
            if (c < TrioIn)
            {
                var e = FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, c / TrioIn);
                // A later period's first push compresses the still's rest pose (no fade); every other push fades in at the start
                // pose, sliding 5 pt from the left.
                if (n == 0 && k > 0) trio[j] = new Mark { X = Mathf.Lerp(RestX(g, j), tight, e), Alpha = 1f, Size = Size };
                else trio[j] = new Mark { X = tight - TrioSlide * (1f - e), Alpha = e, Size = Size };
                continue;
            }
            var u = c - PushAt - j * Stagger;
            if (u <= 0f) { trio[j] = new Mark { X = tight, Alpha = 1f, Size = Size }; continue; }
            if (u > Run) { trio[j] = new Mark { X = g.ScreenRight + HalfWidth, Alpha = 0f, Size = Size }; continue; }
            var s = length * FrontRoomsTouchMotion.Evaluate(Ease.InCubic, u / Run);
            var x = TrackX(g, j, s, out var behind);
            var lit = j == 0 && !noAccent && (g.Across ? x > g.PanelRight - HalfWidth : s > LeftRun(g, 0) + HiddenRun);
            trio[j] = new Mark { X = x, Alpha = 1f, Size = Size, Accent = lit, Behind = behind };
        }
    }

    /// <summary>Beat B's cycle and period, seconds (HOLD's longer cycle with <paramref name="hold"/>).</summary>
    public static float CycleLengthB(bool hold) => CycleB + (hold ? HoldLonger : 0f);
    public static float PeriodB(bool hold) => WordLeadB + 2f * CycleLengthB(hold) + StillB;

    /// <summary>How far in from L2's chevron the lead runs on a layout: TrackB, less where USE's disc would meet it on L2's row
    /// (centre <paramref name="row"/>, the chevron's half height at 1.25 x), keeping UseGap; never under 30 pt.</summary>
    public static float RunB(float frameX, float row, float restIn, Vector2 use, float useRadius)
    {
        // The chevron's half height at 1.25 x with its keyline: 15 pt overall, 1 unit round it.
        var half = 8.5f;
        var reach = TrackB;
        var dy = Mathf.Max(0f, Mathf.Abs(row - use.y) - half);
        var r = useRadius + UseGap;
        if (dy < r)
        {
            // The disc's right edge at the chevron's nearest height, in from the view's right edge.
            var chord = Mathf.Sqrt(r * r - dy * dy);
            var discIn = frameX - (use.x + chord);
            reach = Mathf.Min(reach, discIn - restIn - HalfWidth);
        }
        return Mathf.Max(30f, reach);
    }

    /// <summary>
    /// Beat B at clock <paramref name="t"/>: the trail in <paramref name="trail"/> (length 3, x from the view's right edge,
    /// negative inward; the lead's size grows 1.0 to 1.25), the resting chevron's alpha (L2's own, 1 when it stands as always), and
    /// whether PHONE stands (it goes out once a period). <paramref name="restX"/>: L2's chevron (-15.5); <paramref name="run"/>:
    /// RunB. Reduce Motion: the trio at rest just past the run's end, alpha only, no accent.
    /// </summary>
    public static void PoseB(float t, bool hold, bool reduced, bool noAccent, float restX, float run, Mark[] trail, out float restAlpha,
        out bool wordOn)
    {
        var end = restX - run;
        for (var j = 0; j < 3; j++) trail[j] = new Mark { X = end + j * PitchRest, Alpha = 0f, Size = Size };
        restAlpha = 1f;
        wordOn = true;
        if (t < 0f) return;
        if (reduced)
        {
            var a = Mathf.Clamp01(t / ReducedFade);
            for (var j = 0; j < 3; j++) trail[j] = new Mark { X = end - 2f + j * PitchRest, Alpha = a, Size = Size };
            return;
        }
        var cycle = CycleLengthB(hold);
        var period = PeriodB(hold);
        var k = Mathf.FloorToInt(t / period);
        if (k >= Periods) return;
        var tp = t - k * period;
        if (tp < WordLeadB) { wordOn = false; return; }
        tp -= WordLeadB;
        if (tp >= 2f * cycle) return;
        wordOn = false;
        var c = tp - (tp < cycle ? 0f : cycle);
        var hl = hold ? HoldLonger : 0f;
        var fadeFrom = AccentEndB + hl;
        var fadeTo = FadeEndB + hl;
        var fade = c <= fadeFrom ? 1f : 1f - FrontRoomsTouchMotion.Evaluate(Ease.InCubic, (c - fadeFrom) / (fadeTo - fadeFrom));
        for (var j = 0; j < 3; j++)
        {
            var born = j * Stagger;
            if (c < born) { trail[j] = new Mark { X = restX, Alpha = 0f, Size = Size }; continue; }
            var e = FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (c - born) / ArriveB);
            var size = j == 0 ? Mathf.Lerp(1f, Size, FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, c / LeadGrow)) : Size;
            var birth = j == 0 ? 1f : FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (c - born) / BornIn);
            var lit = j == 0 && !noAccent && c >= AccentB && c < fadeFrom;
            trail[j] = new Mark { X = Mathf.Lerp(restX, end + j * PitchRest, e), Alpha = birth * fade, Size = size, Accent = lit };
        }
        restAlpha = c < fadeTo ? 0f : FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (c - fadeTo) / RestIn);
    }
}
