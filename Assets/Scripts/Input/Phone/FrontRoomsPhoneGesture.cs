using UnityEngine;

/// <summary>
/// A78's two strokes on a handheld, as pure math (交互设计, 2026-12-05; runs/a78/final/GESTURE_SPEC.md sections 4, 5 and 16;
/// BUILD_BRIEF section 3.1). With the phone up a stroke from left to right on the phone sets it aside; with it down (or docked)
/// a stroke in from the screen's right edge brings it back (Red 2026-12-04 20:39 "直接在手机覆盖的区域作为trigger area，然后从
/// 左向右滑把手机暂时撇在一边", 20:40 "从屏幕的右侧往左边滑，右侧边缘"). One place for the numbers, shared by the touch layer
/// (FrontRoomsTouchControls classifies and drives at order -500), the phone's view (FrontRoomsPhoneView.TickLift composes Lift
/// at -480) and the Editor tests, so the design's simulators (sim/classifier_fix.py, sim/lifecycle_sim.py) become test tables.
/// No state, no Unity object, nothing that sounds.
/// The curves are 游戏视觉's (their aside spec, "MS", sections 1.4, 1.5 and 2; adopted as is at 12-04 23:10, runs/a78/
/// motion_iface.md section 3), computed here with a = 1 - Lift, the share of the travel the phone stands aside. Units: points
/// for the thumb, travel/s for the phone's speed, unscaled seconds.
/// </summary>
public static class FrontRoomsPhoneGesture
{
    // =================================================================== the classifier's constants (GESTURE_SPEC 4.1; start values)

    /// <summary>A push: the first slop crossed this soon after touch-down (Android's back classifier, min(250 ms, long-press)).</summary>
    public const float PushWindow = .25f;
    /// <summary>The push's cone about +x, degrees (tighter than Android's dx > dy: pans and looks run diagonally).</summary>
    public const float PushConeDeg = 40f;
    /// <summary>The cone for a stroke that starts on a list or the reader (their own drag reads y only; review C11, R7).</summary>
    public const float ListConeDeg = 30f;
    /// <summary>The plastic's slop (TapSlop); the glass and its margin use the view's own (FrontRoomsPhoneView.TouchSlopPoints).</summary>
    public const float PlasticSlop = 8f;
    /// <summary>After the push window a resting thumb pushes only this fast (x speed over DeliberateWindow), on the glass and the
    /// PUT AWAY cue; a creeping grip is slower (review R6, C5).</summary>
    public const float DeliberateSpeed = 90f;
    /// <summary>The deliberate push's speed window (GESTURE_SPEC 4.1: "over the last 60 ms").</summary>
    public const float DeliberateWindow = .06f;
    /// <summary>The bring-back band's width (2026-12-11, Red in 交互设计's chat: "phone的呼出范围有一点小……并不符合手指大小和交互范围的
    /// 习惯，一般苹果做交互设计都有把可交互范围做大的习惯"; research_notes/游戏内 随身智能设备 界面调研/device_shell_handling.md, the
    /// edge band's last section): the view's right side inset, at least BandWidthMin and at most
    /// BandWidthMax. A thumb resting on the edge lands about 5 mm in (more with a case lip), where A94's 30 pt (5.0 mm on a
    /// 460 ppi iPhone) ended; 48 pt is the iPad's band since A94, over the HIG's 44 pt target (9.2 mm on an iPhone SE); on a Face
    /// ID iPhone the band is the whole side inset (59 pt, 62 on the Pro models, 9.8-10.3 mm), where no control lives, so the look
    /// keeps its whole safe area and USE's hit keeps 28 pt from it. The cap keeps a wide inset (the Air's 68) from eating the look.</summary>
    public const float BandWidthMin = 48f, BandWidthMax = 72f;
    /// <summary>The band's width for a view whose right side inset is <paramref name="safeRight"/> points (the layout's SafeRight,
    /// from the bleed safe area): 16 Pro 62, 15 Pro 59, 13 mini 50, 16e and SE 48, the Duo's displays and every iPad 48.</summary>
    public static float BandWidthFor(float safeRight) => Mathf.Clamp(safeRight, BandWidthMin, BandWidthMax);
    /// <summary>A band touch brings the phone when it goes this far inward within BandWindow, inside BandConeDeg about -x; else
    /// the held look (at most this far, 1.6 degrees at LOOK SPEED 100 %) is released into the look. A94: the window 0.25 -> 0.5 s
    /// (a thumb that rests before it moves no longer misses it) and the band's own cone 40 -> 45 degrees (the push cone on the
    /// raised phone stays PushConeDeg); the look's guards (lookHeld, the ratchet) are unchanged.</summary>
    public const float BandSlop = 8f;
    public const float BandWindow = .5f;
    public const float BandConeDeg = 45f;
    /// <summary>The ratchet guard (review C2, R2): a band touch this soon after a look finger lifted moving left at least this
    /// fast (pt/s, over its last 80 ms) is a look at once.</summary>
    public const float RatchetSeconds = .4f;
    public const float RatchetSpeed = -100f;
    /// <summary>The commit: thumb travel toward the goal of min(CommitShare x T, CommitPoints), or a release at min(FlickShare x
    /// T/s, FlickPoints pt/s) toward it (游戏视觉's 0.35 / 0.8, capped so every device asks about the same stroke: GESTURE_SPEC
    /// 5.3). A release that fast away from the goal cancels, even past the commit point.</summary>
    public const float CommitPoints = 110f;
    public const float CommitShare = .35f;
    public const float FlickPoints = 300f;
    public const float FlickShare = .8f;
    /// <summary>A set-aside also commits when the thumb comes this close to the view's right edge after EdgeCommitMinTravel of
    /// travel (review C7: a push from the glass's right part has no 110 pt of room; the 24 pt keeps a drifting tap out).</summary>
    public const float EdgeCommitPoints = 8f;
    public const float EdgeCommitMinTravel = 24f;
    /// <summary>The release speed: the least-squares slope of the samples of this last stretch (Android's VelocityTracker: 100 ms).</summary>
    public const float VelocityWindow = .08f;
    /// <summary>The travel's margin past the view's edge, of BodyRect's width (MS 7.1; motion_iface.md section 2: 3 %, no catch-up):
    /// FrontRoomsPhone.AsideTravelPx = Screen.width - BodyRect.xMin + TravelMargin x BodyRect.width.</summary>
    public const float TravelMargin = .03f;

    // =================================================================== 游戏视觉's curves (MS 1.4, 1.5, 2; motion_iface.md section 3)

    /// <summary>OUT ends at least this fast, travel/s.</summary>
    public const float OutEndSpeed = 6.77f;
    /// <summary>IN takes clamp(InSecondsPerRoot x sqrt(a), InMinSeconds, InMaxSeconds), and its normalised start speed V at most InMaxV.</summary>
    public const float InSecondsPerRoot = .35f;
    public const float InMinSeconds = .12f;
    public const float InMaxSeconds = .35f;
    public const float InMaxV = 2.5f;
    /// <summary>A key's, a pad's, PH3's and the cradle's timed moves: aside, the first 45 % of a minimum-jerk move (from rest, out of
    /// the frame at speed); back, its exact reverse (landing at rest).</summary>
    public const float KeyAsideSeconds = .30f;
    public const float KeyBackSeconds = .35f;
    /// <summary>Reduce Motion: a key's move is a smoothstep over this long, both ways (MS 2).</summary>
    public const float ReduceKeySeconds = .20f;

    // MS 1.4: a(t) = s(0.45 t / 0.30) / 0.40688 and Lift(t) = (s(0.55 + 0.45 t / 0.35) - 0.59312) / 0.40688, with 0.40688 and
    // 0.59312 = s(0.45) and s(0.55) to five places; the exact values make both curves end exactly on 0 and 1.
    const float KeyPart = .45f;
    static readonly float KeyShare = Jerk(KeyPart);

    // =================================================================== what a touch is (GESTURE_SPEC 4.2, 4.3)

    /// <summary>Where a touch on the raised phone started (GESTURE_SPEC 4.2): None, not on the phone; Plan, the map's plan (or its
    /// 8 pt margin, whose nearest ink is the plan: review C3), the view's at once; Glass; Margin, the rest of the 8 pt round the
    /// glass; Plastic, the body less the glass and its margin; Cue, the PUT AWAY cue's rect while it shows (review C5).</summary>
    public enum Region { None, Plan, Glass, Margin, Plastic, Cue }

    /// <summary>A touch's verdict: Pending (held, not yet decided); Push (sets the phone aside, the drive starts); BringBack (brings it
    /// back; in the dock and a close-up decided at the release); Theirs (the view's own: a pan, a scroll, a tap); Look (released into
    /// the look, its held displacement applied in that frame).</summary>
    public enum Verdict { Pending, Push, BringBack, Theirs, Look }

    /// <summary>A stroke on the raised phone (GESTURE_SPEC 4.2; sim/classifier_fix.py classify_up). <paramref name="d"/>: the thumb's
    /// displacement from touch-down, pt; <paramref name="age"/>: seconds since touch-down; <paramref name="slopPt"/>: the region's
    /// slop (the view's on the glass and its margin, PlasticSlop on the plastic and the cue); <paramref name="recentSpeedX"/>: the
    /// x speed over the last DeliberateWindow, pt/s; <paramref name="coneDeg"/>: PushConeDeg, or ListConeDeg on a list or the
    /// reader; <paramref name="company"/>: another finger came onto the phone before a verdict (one finger only, review C4: the
    /// glass and the margin are then the view's, the plastic and the cue a look).</summary>
    public static Verdict ClassifyUp(Region r, Vector2 d, float age, float slopPt, float recentSpeedX, float coneDeg, bool company)
    {
        if (r == Region.None || r == Region.Plan) return Verdict.Theirs;
        if (company) return r == Region.Glass || r == Region.Margin ? Verdict.Theirs : Verdict.Look;
        if (d.magnitude < slopPt) return Verdict.Pending;
        var cone = InCone(d, 1f, coneDeg);
        if (cone && age <= PushWindow) return Verdict.Push;
        // After a rest the plastic turns the view; the glass and the cue push only deliberately, never by creeping.
        if (r == Region.Plastic) return Verdict.Look;
        if (cone && recentSpeedX >= DeliberateSpeed) return Verdict.Push;
        return r == Region.Cue ? Verdict.Look : Verdict.Theirs;
    }

    /// <summary>A touch in the bring-back band (GESTURE_SPEC 4.3; sim/classifier_fix.py classify_down): a look at once while
    /// another finger holds the look (<paramref name="lookHeld"/>) or within RatchetSeconds of a look's lift at RatchetSpeed or
    /// faster (<paramref name="sinceLeftLookLift"/>, seconds; <paramref name="leftLookSpeedX"/>, pt/s; review C2); else held until
    /// BandSlop, then BringBack when that came inward within BandWindow inside BandConeDeg, else Look.</summary>
    public static Verdict ClassifyBand(Vector2 d, float age, float sinceLeftLookLift, float leftLookSpeedX, bool lookHeld)
    {
        if (lookHeld) return Verdict.Look;
        if (sinceLeftLookLift >= 0f && sinceLeftLookLift <= RatchetSeconds && leftLookSpeedX <= RatchetSpeed) return Verdict.Look;
        if (d.magnitude < BandSlop) return Verdict.Pending;
        return age <= BandWindow && InCone(d, -1f, BandConeDeg) ? Verdict.BringBack : Verdict.Look;
    }

    /// <summary>The first slop's direction lies within <paramref name="coneDeg"/> of +x (<paramref name="sign"/> 1) or -x (-1).</summary>
    public static bool InCone(Vector2 d, float sign, float coneDeg)
    {
        if (d.x * sign <= 0f) return false;
        return Mathf.Atan2(Mathf.Abs(d.y), Mathf.Abs(d.x)) * Mathf.Rad2Deg <= coneDeg;
    }

    // =================================================================== the release (GESTURE_SPEC 5.3)

    /// <summary>The commit point for a travel of <paramref name="travelPt"/> (T in points): min(0.35 T, 110 pt), 110 with no T.</summary>
    public static float CommitPoint(float travelPt) => travelPt > 0f ? Mathf.Min(CommitShare * travelPt, CommitPoints) : CommitPoints;

    /// <summary>The flick speed: min(0.8 T/s, 300 pt/s) (260 on the SE, 281 on the Duo outer), 300 with no T.</summary>
    public static float FlickSpeed(float travelPt) => travelPt > 0f ? Mathf.Min(FlickShare * travelPt, FlickPoints) : FlickPoints;

    /// <summary>Whether a release commits (GESTURE_SPEC 5.3; sim release_up / release_down). <paramref name="travel"/>: the thumb's
    /// x travel toward the stroke's goal since touch-down, pt (right for a set-aside, left for a bring-back); <paramref name="vToward"/>:
    /// its least-squares x speed over VelocityWindow toward that goal, pt/s (negative away from it); <paramref name="travelPt"/>: T,
    /// FrontRoomsPhone.AsideTravelPx over the point scale; <paramref name="edgeRoom"/>: the thumb's distance to the view's right
    /// edge, pt (the edge commit, a set-aside only, after EdgeCommitMinTravel). <paramref name="cancelled"/>: the release was a
    /// flick back (the speed at least the flick speed away from the goal). False and not cancelled: it springs back. The same
    /// <paramref name="vToward"/> is what FrontRoomsPhone.DriveEnd takes.</summary>
    public static bool Commits(float travel, float vToward, float travelPt, float edgeRoom, bool setAside, out bool cancelled)
    {
        var flick = FlickSpeed(travelPt);
        cancelled = vToward <= -flick;
        if (cancelled) return false;
        if (travel >= CommitPoint(travelPt) || vToward >= flick) return true;
        return setAside && edgeRoom <= EdgeCommitPoints && travel >= EdgeCommitMinTravel;
    }

    // =================================================================== the drive (GESTURE_SPEC 5.2)

    /// <summary>The Lift a thumb drives (GESTURE_SPEC 5.2, MS 7.3): p = max(0, d - slop) / T, linear after the slop, 1:1 with the
    /// thumb (no catch-up, no take-up); a set-aside lift0 - p, a bring-back lift0 + p, lift0 the Lift the drive caught (1 from
    /// rest; 0, or a running completion's, for a bring-back: review F4); clamped to 0..1, no rubber band below 0, held at 1 past
    /// 1. <paramref name="d"/>: the thumb's x travel toward the goal since touch-down, pt; <paramref name="slop"/>: the slop the
    /// classifier waited for, pt; <paramref name="travelPt"/>: T in points. No T (no layout yet): lift0.</summary>
    public static float DriveLift(float lift0, float d, float slop, float travelPt, bool setAside)
    {
        if (!(travelPt > 0f)) return Mathf.Clamp01(lift0);
        var p = Mathf.Max(0f, d - slop) / travelPt;
        return Mathf.Clamp01(setAside ? lift0 - p : lift0 + p);
    }

    /// <summary>The least-squares slope of <paramref name="values"/> over <paramref name="times"/> (the first <paramref name="count"/>
    /// samples, any order) for the samples at or after <paramref name="since"/>: the release speed of GESTURE_SPEC 4.1 (x over
    /// the last VelocityWindow of frames, unscaled time). 0 with fewer than two samples or no spread in time.</summary>
    public static float Slope(float[] times, float[] values, int count, float since)
    {
        if (times == null || values == null) return 0f;
        count = Mathf.Min(count, Mathf.Min(times.Length, values.Length));
        int n = 0;
        float st = 0f, sv = 0f;
        for (var i = 0; i < count; i++)
        {
            if (times[i] < since) continue;
            n++;
            st += times[i];
            sv += values[i];
        }
        if (n < 2) return 0f;
        var mt = st / n;
        var mv = sv / n;
        float num = 0f, den = 0f;
        for (var i = 0; i < count; i++)
        {
            if (times[i] < since) continue;
            var dt = times[i] - mt;
            num += dt * (values[i] - mv);
            den += dt * dt;
        }
        return den > 1e-9f ? num / den : 0f;
    }

    // =================================================================== the completions (MS 1.5; GESTURE_SPEC 5.3)

    /// <summary>OUT (a committed set-aside, a cancelled bring-back; toward a = 1): constant acceleration from <paramref name="v"/> to
    /// v_end = max(v, 6.77) travel/s; T = 2 (1 - a_r) / (v + v_end); a(t) = a_r + v t + (v_end - v) t^2 / (2 T). It never slows on
    /// screen and ends exactly on a = 1 (Lift 0.0). <paramref name="v"/>: travel/s toward a = 1 (a speed away counts as 0).</summary>
    public static float OutA(float aRelease, float v, float t, out bool done)
    {
        var a0 = Mathf.Clamp01(aRelease);
        v = Mathf.Max(0f, v);
        var vEnd = Mathf.Max(v, OutEndSpeed);
        var span = 2f * (1f - a0) / (v + vEnd);
        if (!(span > 0f) || t >= span)
        {
            done = true;
            return 1f;
        }
        done = false;
        t = Mathf.Max(0f, t);
        return Mathf.Clamp01(a0 + v * t + (vEnd - v) * t * t / (2f * span));
    }

    /// <summary>IN (a committed bring-back, a cancelled set-aside; toward a = 0): with x = a / a_r, tau = t / T, V = v T / a_r,
    /// x(tau) = 1 - V tau + (6V - 10) tau^3 + (15 - 8V) tau^4 + (3V - 6) tau^5, T = clamp(0.35 sqrt(a_r), 0.12, 0.35) s, and if V
    /// is over 2.5 then T = 2.5 a_r / v. It starts at the thumb's speed and lands exactly on a = 0 (Lift 1.0) with zero speed and
    /// acceleration, never overshooting. <paramref name="v"/>: travel/s toward a = 0.</summary>
    public static float InA(float aRelease, float v, float t, out bool done)
    {
        var a0 = Mathf.Clamp01(aRelease);
        if (a0 <= 1e-6f)
        {
            done = true;
            return 0f;
        }
        v = Mathf.Max(0f, v);
        var span = Mathf.Clamp(InSecondsPerRoot * Mathf.Sqrt(a0), InMinSeconds, InMaxSeconds);
        var big = v * span / a0;
        if (big > InMaxV)
        {
            span = InMaxV * a0 / v;
            big = InMaxV;
        }
        var tau = Mathf.Max(0f, t) / span;
        if (tau >= 1f)
        {
            done = true;
            return 0f;
        }
        done = false;
        var t2 = tau * tau;
        var t3 = t2 * tau;
        var x = 1f - big * tau + (6f * big - 10f) * t3 + (15f - 8f * big) * t3 * tau + (3f * big - 6f) * t3 * t2;
        return Mathf.Clamp01(a0 * x);
    }

    /// <summary>A key's aside from rest (MS 1.4): a(t) = s(0.45 t / 0.30) / s(0.45), s the minimum-jerk 10x^3 - 15x^4 + 6x^5; 0 at
    /// t 0, 1 from 0.30 s (at 60 fps: 50 ms 0.009, 100 ms 0.065, 150 ms 0.194, 200 ms 0.401, 250 ms 0.676, 300 ms 1.000).</summary>
    public static float KeyAsideA(float t)
    {
        if (t <= 0f) return 0f;
        if (t >= KeyAsideSeconds) return 1f;
        return Mathf.Clamp01(Jerk(KeyPart * t / KeyAsideSeconds) / KeyShare);
    }

    /// <summary>A key's raise from rest (MS 1.4), its exact reverse: Lift(t) = (s(0.55 + 0.45 t / 0.35) - s(0.55)) / s(0.45); 0 at
    /// t 0, 1 from 0.35 s, landing at rest (a at 60 fps: 50 ms 0.720, 100 ms 0.473, 150 ms 0.273, 200 ms 0.129, 250 ms 0.043,
    /// 300 ms 0.006, 350 ms 0).</summary>
    public static float KeyBackLift(float t)
    {
        if (t <= 0f) return 0f;
        if (t >= KeyBackSeconds) return 1f;
        return Mathf.Clamp01((Jerk(1f - KeyPart + KeyPart * t / KeyBackSeconds) - (1f - KeyShare)) / KeyShare);
    }

    /// <summary>Reduce Motion's key move (MS 2), both ways: 3u^2 - 2u^3 with u = t / 0.20 s, the share of the move done.</summary>
    public static float ReduceKey(float t)
    {
        var u = Mathf.Clamp01(t / ReduceKeySeconds);
        return u * u * (3f - 2f * u);
    }

    // The minimum-jerk curve s(x) = 10x^3 - 15x^4 + 6x^5 (MS 1.4).
    static float Jerk(float x)
    {
        x = Mathf.Clamp01(x);
        return x * x * x * (10f + x * (6f * x - 15f));
    }

    /// <summary>The move TickLift runs toward the rules' rest (GESTURE_SPEC 5.3, 5.6): OUT or IN after a touch (or a key while the
    /// phone moves), a key's curve from rest, Reduce Motion's key curve.</summary>
    public enum Curve { None, Out, In, KeyAside, KeyBack, ReduceAside, ReduceBack }

    /// <summary>One completion in progress: its curve, the unscaled time of its t = 0 (a key's aside may start after the screen's
    /// 0.10 s off beat: delta (e), A79's hold kept), a = 1 - Lift then, and its speed toward its rest then (travel/s, at least 0).</summary>
    public struct Completion
    {
        public Curve Kind;
        public float At;
        public float A0;
        public float V;

        public bool Running => Kind != Curve.None;
        /// <summary>Toward Lift 1.0 (IN and the raises); else toward 0.0.</summary>
        public bool TowardRaised => Kind == Curve.In || Kind == Curve.KeyBack || Kind == Curve.ReduceBack;
    }

    /// <summary>OUT or IN toward the rules' rest (IN when <paramref name="raised"/>) from <paramref name="lift"/>, its speed
    /// <paramref name="liftVelocity"/> (Lift/s, signed) projected on the new direction and never negative: MS 1.5's interruption
    /// rule (a release, a key during a stroke or a completion, a reversal).</summary>
    public static Completion Toward(bool raised, float lift, float liftVelocity, float now)
    {
        var a0 = 1f - Mathf.Clamp01(lift);
        return raised
            ? new Completion { Kind = Curve.In, At = now, A0 = a0, V = Mathf.Max(0f, liftVelocity) }
            : new Completion { Kind = Curve.Out, At = now, A0 = a0, V = Mathf.Max(0f, -liftVelocity) };
    }

    /// <summary>A key's, a pad's, PH3's or the cradle's move from rest (MS 1.4; ReduceKey under Reduce Motion), starting at
    /// <paramref name="at"/>.</summary>
    public static Completion Key(bool raised, bool reduce, float at) => new Completion
    {
        Kind = raised ? (reduce ? Curve.ReduceBack : Curve.KeyBack) : (reduce ? Curve.ReduceAside : Curve.KeyAside),
        At = at,
        A0 = raised ? 1f : 0f,
        V = 0f,
    };

    /// <summary>The aside axis's motion from frame to frame (FrontRoomsPhoneView.TickLift keeps one; a test keeps its own): the
    /// completion running, whether it followed a drive's end (such a completion snaps while the phone is hidden), the rules'
    /// state at the last tick, and how often the invariant had to act (GESTURE_SPEC 4.5: never in a correct build).</summary>
    public struct Motion
    {
        public Completion Completion;
        public bool FromDrive;
        public bool WasRaised;
        public int Repairs;
    }

    /// <summary>One frame's inputs to Tick, gathered after the host acted on the frame's input (order -480).</summary>
    public struct MotionInput
    {
        /// <summary>Unscaled seconds.</summary>
        public float Now;
        /// <summary>The rules: raised (Raising or Up), docked, and the run live for the phone (no pause, menu or close-up).</summary>
        public bool Raised, Docked, Live;
        /// <summary>The Lift and Lift/s published last frame.</summary>
        public float Lift, LiftVelocity;
        /// <summary>A finger (or the touch layer's nudge) drove Lift this frame, to DriveValue; DriveHeld: a finger's.</summary>
        public bool Driven, DriveHeld;
        public float DriveValue;
        /// <summary>A drive ended this frame (a release, a cancel, a key during the stroke, a lapse) at DriveEndVelocity, Lift/s.</summary>
        public bool DriveEnded;
        public float DriveEndVelocity;
        /// <summary>Reduce Motion: a key's move is ReduceKey (the thumb and the completions are unchanged, MS 2).</summary>
        public bool Reduce;
        /// <summary>When a key's aside from rest starts: the press + FrontRoomsPhone.ScreenOffSeconds while 游戏视觉's body darkens
        /// the screen (A79's hold, kept on the aside axis), else Now.</summary>
        public float KeyAsideAt;
    }

    /// <summary>
    /// One frame of the aside axis (GESTURE_SPEC 5.2-5.8; BUILD_BRIEF 3.5 items 2-6; sim/lifecycle_sim.py's tick, whose scenarios
    /// it reproduces): the Lift to publish. Docked: 0, no motion (review F14). A drive: its value, a caught completion dropped
    /// (review F4). Else, when a drive ended or the rules switched: from rest after a key (no drive ended) the key's curve;
    /// otherwise OUT or IN toward the rules' rest from where the phone is, at the release's speed (a drive's end) or the current
    /// one (a key while it moves), projected on the new direction (MS 1.5's interruption rule; review F3). With nothing driving
    /// and nothing running Lift must be the rules' rest; if not, the completion toward it starts and Repairs counts it. A
    /// completion that followed a drive snaps to the rest while the phone is hidden. <paramref name="held"/>: a finger drives Lift.
    /// <paramref name="settled"/>: Lift is the rules' rest, nothing driving or running (with the rules raised, Raising becomes Up:
    /// FrontRoomsPhone.SettleUp; the view chooses the axis again only then).
    /// </summary>
    public static float Tick(ref Motion m, MotionInput f, out bool held, out bool settled)
    {
        var rest = f.Raised ? 1f : 0f;
        var lift = Mathf.Clamp01(f.Lift);
        held = false;
        if (f.Docked)
        {
            m.Completion = default(Completion);
            lift = 0f;
        }
        else if (f.Driven)
        {
            m.Completion = default(Completion);
            lift = Mathf.Clamp01(f.DriveValue);
            held = f.DriveHeld;
        }
        else
        {
            var switched = f.Raised != m.WasRaised;
            if (f.DriveEnded || switched)
            {
                var fromRest = !f.DriveEnded && !m.Completion.Running && lift == (m.WasRaised ? 1f : 0f);
                m.Completion = switched && fromRest
                    ? Key(f.Raised, f.Reduce, f.Raised ? f.Now : f.KeyAsideAt)
                    : Toward(f.Raised, lift, f.DriveEnded ? f.DriveEndVelocity : f.LiftVelocity, f.Now);
                m.FromDrive = f.DriveEnded;
            }
            else if (!m.Completion.Running && lift != rest)
            {
                m.Repairs++;
                m.Completion = Toward(f.Raised, lift, 0f, f.Now);
                m.FromDrive = true;
            }
            if (m.Completion.Running)
            {
                if (m.FromDrive && !f.Live)
                {
                    m.Completion = default(Completion);
                    lift = rest;
                }
                else lift = Step(ref m.Completion, f.Now);
            }
        }
        m.WasRaised = f.Raised;
        settled = !f.Driven && !m.Completion.Running && lift == rest;
        return lift;
    }

    /// <summary>The Lift of <paramref name="c"/> at <paramref name="now"/>; once it ends, exactly 1.0 or 0.0, and Kind None.</summary>
    public static float Step(ref Completion c, float now)
    {
        var t = now - c.At;
        bool done;
        float lift;
        switch (c.Kind)
        {
            case Curve.Out: lift = 1f - OutA(c.A0, c.V, t, out done); break;
            case Curve.In: lift = 1f - InA(c.A0, c.V, t, out done); break;
            case Curve.KeyAside: done = t >= KeyAsideSeconds; lift = 1f - KeyAsideA(t); break;
            case Curve.KeyBack: done = t >= KeyBackSeconds; lift = KeyBackLift(t); break;
            case Curve.ReduceAside: done = t >= ReduceKeySeconds; lift = 1f - ReduceKey(t); break;
            case Curve.ReduceBack: done = t >= ReduceKeySeconds; lift = ReduceKey(t); break;
            default: return 0f;
        }
        if (done)
        {
            lift = c.TowardRaised ? 1f : 0f;
            c.Kind = Curve.None;
        }
        return Mathf.Clamp01(lift);
    }

    // =================================================================== the band and the edge mark (GESTURE_SPEC 4.1, 16)

    /// <summary>The bring-back band's foot: max(the safe bottom, 20) + this; the band's gap under pause's hit (back with pause at
    /// the right bleed, 2026-12-11; gone from A91 to then) and round a cutout.</summary>
    public const float BandFootRise = 8f, BandPauseGap = 8f, BandCutoutGap = 12f;

    /// <summary>The bring-back band, points, bottom-left origin (GESTURE_SPEC 4.1; sim/final_numbers.py final_state, F2): BandWidthFor
    /// the view's right side inset (48 to 72 pt, 2026-12-11; 30 pt, 48 on a large view, from A94 to then) in from the view's right
    /// edge, not the safe area's: on a Face ID iPhone it is the side inset itself, where no control lives. Its foot max(the safe
    /// bottom, 20) + 8, raised past the bottom-right corner's 45 degree point and past a cutout iOS reports (+ 12) that lies wholly
    /// below the view's middle and reaches the band (the Duo outer in turn 4: 78.3); its top under TL's top band, 8 under pause's
    /// hit (pause at the right bleed again since 2026-12-11; the band stopped under the top band only from A91 to then) and under
    /// the top-right corner's 45 degree point. 16 Pro 812-874 x 29-325.3, SE 619-667 x 28-311, iPad Air 11 1132-1180 x 28-756.</summary>
    public static Rect Band(FrontRoomsTouchLayout L, FrontRoomsHandheld.DisplayShape s)
    {
        var x0 = L.Frame.x - BandWidthFor(L.SafeRight);
        var foot = Mathf.Max(Mathf.Max(L.SafeBottom, 20f) + BandFootRise, CornerKeep(s.Corners.y));
        var middle = L.Frame.y * .5f;
        if (s.Cutouts != null)
            foreach (var c in s.Cutouts)
                if (c.xMax + BandCutoutGap > x0 && c.yMax + BandCutoutGap <= middle) foot = Mathf.Max(foot, c.yMax + BandCutoutGap);
        var pause = L.PauseCenter.y - L.PauseHitSize * .5f - BandPauseGap;
        var top = Mathf.Min(L.TopBandBottom, Mathf.Min(pause, L.Frame.y - CornerKeep(s.Corners.w)));
        return Rect.MinMaxRect(x0, foot, L.Frame.x, Mathf.Max(foot, top));
    }

    /// <summary>How far a rounded corner of radius <paramref name="r"/> reaches in along an edge at its 45 degree point: r (1 - 1/sqrt 2).</summary>
    public static float CornerKeep(float r) => r > 0f ? r * (1f - 1f / Mathf.Sqrt(2f)) : 0f;

    /// <summary>The edge mark (L2, GESTURE_SPEC 16): the groove 44 pt tall (half 22), the word PHONE right-aligned this far in from
    /// the view's edge, about this wide in Bayon 17 with its keyline (English, measured on the final mocks: fix_numbers.py WORD_W),
    /// 22 tall; it keeps 4 pt from USE's disc, and where it would not it stands 30 pt above USE's hit; where the side inset is 44 pt
    /// or more (a sensor housing may share the edge) no higher than the view's middle less 97 pt (a centred island's half-height
    /// 63 + 12 + the groove's half 22).</summary>
    public const float MarkHalfHeight = 22f, MarkWordInset = 23.5f, MarkWordWidth = 39f, MarkWordHalfHeight = 11f;
    public const float MarkUseGap = 4f, MarkAboveUse = 30f, MarkIslandInset = 44f, MarkIslandDrop = 97f;

    /// <summary>The edge mark's rect, points, bottom-left origin (GESTURE_SPEC 16 L2; sim/fix_numbers.py X3; review C8, F12): from
    /// the word's left edge to the view's right edge, MarkHalfHeight above and below its row. The row: USE's (under a centred island
    /// where the side inset is 44 pt or more), kept inside the band; where PHONE's box would come within 4 pt of USE's disc, USE.y +
    /// USE's hit radius + 30, inside the band (SE 193, Duo outer 227, Duo inner 262, iPads 248 at 100 %; the 16 Pro keeps 104). The
    /// touch layer reads it for the mark's tap (review m3) and the view draws the groove, the chevron and the word from its right
    /// edge. <paramref name="wordWidth"/>: the word as drawn, pt; 0 for the English measure (times the controls scale on a tablet).</summary>
    public static Rect MarkRect(FrontRoomsTouchLayout L, FrontRoomsHandheld.DisplayShape s, float wordWidth = 0f)
    {
        var band = Band(L, s);
        var use = L.UseCenter;
        var lo = band.yMin + MarkHalfHeight;
        var hi = band.yMax - MarkHalfHeight;
        var y = L.SafeRight >= MarkIslandInset ? Mathf.Min(use.y, L.Frame.y * .5f - MarkIslandDrop) : use.y;
        y = Mathf.Min(Mathf.Max(y, lo), hi);
        var w = wordWidth > 0f ? wordWidth : MarkWordWidth * (L.Tablet ? L.Scale : 1f);
        var x1 = L.Frame.x - MarkWordInset;
        var x0 = x1 - w;
        if (CircleRectGap(use, L.UseRadius, x0, y - MarkWordHalfHeight, x1, y + MarkWordHalfHeight) < MarkUseGap)
            y = Mathf.Min(Mathf.Max(use.y + L.UseHitRadius + MarkAboveUse, lo), hi);
        return Rect.MinMaxRect(x0, y - MarkHalfHeight, L.Frame.x, y + MarkHalfHeight);
    }

    // How far a disc's edge lies from a box (negative when they overlap).
    static float CircleRectGap(Vector2 c, float r, float x0, float y0, float x1, float y1)
    {
        var dx = Mathf.Max(x0 - c.x, Mathf.Max(0f, c.x - x1));
        var dy = Mathf.Max(y0 - c.y, Mathf.Max(0f, c.y - y1));
        return Mathf.Sqrt(dx * dx + dy * dy) - r;
    }
}
