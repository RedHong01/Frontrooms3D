using UnityEngine;

/// <summary>
/// Natural door swings (game visual line, 2026-11-12; Red 18:21:55: the opening was stiff and too precise, with no rebound
/// once a leaf reached its widest angle; research/double_doors/30_build.md "Natural door swing"). Pure, closed-form maths
/// shared by the title stream's pair (FrontRoomsRoomStream, ours), the map doors (FrontRoomsMapWorld, the level design
/// line's) and the body-contact doors (FrontRoomsBodyDoorContact, the interaction line's): every value is a function of the
/// time since the leaf started, so it is the same at 20, 60 or 120 Hz, needs no state and allocates nothing.
/// The physics (W.1 of the section): a free leaf keeps almost all of its launch speed (hinge friction and air take a few
/// per cent), so a pushed door reaches its stop still moving; the stop throws it back (restitution, lower for a harder hit),
/// whatever holds a leaf open (a hold-open, a leaning axis, a pivot cam) brings it back, and it taps again, smaller, until a
/// contact is too slow to bounce. A coast here keeps a share of its launch speed at the stop (keep): 1 is a free leaf,
/// 0 is today's curve, which brakes the leaf to exactly zero exactly at its rest.
/// A shut keeps today's clock (its latch moment, which the close Foley and the Relay's events read) and only arrives in the
/// frame with speed instead of easing to zero there (ShutShare: arrival 0 is today's smoothstep).
/// </summary>
public static class FrontRoomsDoorSwing
{
    /// <summary>How a leaf meets its stop and settles back onto it.</summary>
    public struct Stop
    {
        /// <summary>Restitution of a slow contact (the share of the speed a contact throws back).</summary>
        public float restitution;
        /// <summary>deg/s at which the restitution has halved: e = restitution / (1 + speed / softSpeed).</summary>
        public float softSpeed;
        /// <summary>deg/s^2 pulling the leaf back onto its stop (the hold-open, the pivot's cam).</summary>
        public float hold;
        /// <summary>deg/s^2 of friction against the motion; less than hold, so the leaf leaves fast and comes back slower.</summary>
        public float drag;
        /// <summary>Degrees: the first bounce never comes further off the stop than this (a harder hit is held more firmly).</summary>
        public float maxRebound;
        /// <summary>deg/s: a bounce that would leave slower than this lands and stays.</summary>
        public float restSpeed;
    }

    /// <summary>A coasting open from where the leaf is to its stop.</summary>
    public struct Open
    {
        /// <summary>Degrees on the side it opens to; from below stop.</summary>
        public float from, stop;
        /// <summary>deg/s once the push is done.</summary>
        public float launch;
        /// <summary>Seconds the push takes to bring the leaf to its launch speed (0: an impulse, the leaf leaves at launch).</summary>
        public float push;
        /// <summary>Share of the launch speed the leaf still has at the stop (0..1).</summary>
        public float keep;
        public Stop stopping;
    }

    const int MaxBounces = 8;

    // ------------------------------------------------------------------ presets (W.3 of the section)

    /// <summary>The map's double-acting leaf (D1.6, 0.98 x 2.08 m) meeting the casing at its 95 deg rest, held there by its
    /// floor pivot's cam: about 3 deg back from a walk's push, 7 deg (the cap) from a sprint's barge, one bounce, back on the
    /// stop in 0.25-0.3 s. One bounce only (restSpeed 40): a second tap is under a degree, and at 30 Hz its turn read as a new
    /// motion to the door sound's detector (FrontRoomsDoorSound: still 0.05 s, then moving again).</summary>
    public static Stop MapStop => new Stop { restitution = .42f, softSpeed = 1200f, hold = 380f, drag = 90f, maxRebound = 7f, restSpeed = 40f };

    /// <summary>The title pair's leaves (1.2 m, DA spring hinges with a hold-open just shy of the side returns): a livelier
    /// stop and a firm spring hold, 5.3-7.2 deg back from the stream's push (sized so the knock reads from the title camera,
    /// which sees the open leaves almost edge-on: about 20 px at the free edge in a 1080p frame), a second tap of about 2 deg
    /// some 0.4 s later, then rest (restSpeed 24 cuts a third tap of under half a degree, which at 30 Hz would read as a new
    /// motion to the door sound's detector), 0.57-0.66 s after the contact; never more than 9.</summary>
    public static Stop StreamStop => new Stop { restitution = .68f, softSpeed = 1200f, hold = 320f, drag = 60f, maxRebound = 9f, restSpeed = 24f };

    /// <summary>Share of the launch speed an EASE (a walk's push) keeps at the stop.</summary>
    public const float EaseKeep = .40f;
    /// <summary>Share of the launch speed a BARGE (a sprint's shoulder) keeps at the stop.</summary>
    public const float BargeKeep = .55f;
    /// <summary>A shut's speed into the frame, as a share of its span over its clock: an EASE's pull or push clicks into the
    /// latch (today 0: it eased to zero); a SLAM keeps its own curve.</summary>
    public const float EaseShutArrival = .45f;

    // ------------------------------------------------------------------ the stop

    /// <summary>The restitution of a contact at this speed (deg/s).</summary>
    public static float Restitution(in Stop s, float speed) => s.restitution / (1f + Mathf.Max(0f, speed) / Mathf.Max(1f, s.softSpeed));

    /// <summary>
    /// Degrees off the stop (0 or more, toward shut) t seconds after a contact at impactSpeed (deg/s); rest once a bounce
    /// would leave slower than restSpeed. Each bounce leaves at e times its landing speed, rises against hold + drag and
    /// falls back on hold - drag (a parabola each), so the bounces get smaller and shorter, as a dropped thing settles.
    /// </summary>
    public static float Bounce(float impactSpeed, float t, in Stop s, out bool rest)
    {
        rest = false;
        if (impactSpeed <= 0f) { rest = true; return 0f; }
        if (t <= 0f) return 0f;
        var v = Restitution(s, impactSpeed) * impactSpeed;
        if (v < s.restSpeed) { rest = true; return 0f; }
        Arcs(v, s, out var up, out var down);
        for (var i = 0; i < MaxBounces; i++)
        {
            var rise = v / up;
            var height = v * v / (2f * up);
            var fall = Mathf.Sqrt(2f * height / down);
            if (t < rise) return v * t - .5f * up * t * t;
            if (t < rise + fall)
            {
                var f = t - rise;
                return height - .5f * down * f * f;
            }
            t -= rise + fall;
            var land = down * fall;
            v = Restitution(s, land) * land;
            if (v < s.restSpeed) break;
        }
        rest = true;
        return 0f;
    }

    /// <summary>Seconds from a contact at impactSpeed until the leaf rests on its stop.</summary>
    public static float BounceSeconds(float impactSpeed, in Stop s)
    {
        if (impactSpeed <= 0f) return 0f;
        var v = Restitution(s, impactSpeed) * impactSpeed;
        if (v < s.restSpeed) return 0f;
        Arcs(v, s, out var up, out var down);
        var total = 0f;
        for (var i = 0; i < MaxBounces; i++)
        {
            var height = v * v / (2f * up);
            var fall = Mathf.Sqrt(2f * height / down);
            total += v / up + fall;
            var land = down * fall;
            v = Restitution(s, land) * land;
            if (v < s.restSpeed) break;
        }
        return total;
    }

    /// <summary>The furthest the first bounce comes off the stop (degrees) for a contact at impactSpeed.</summary>
    public static float FirstRebound(float impactSpeed, in Stop s)
    {
        if (impactSpeed <= 0f) return 0f;
        var v = Restitution(s, impactSpeed) * impactSpeed;
        if (v < s.restSpeed) return 0f;
        Arcs(v, s, out var up, out _);
        return v * v / (2f * up);
    }

    // The arcs' rise and fall accelerations for a first bounce leaving at v: a harder hit than maxRebound allows is held more
    // firmly (both scaled, so the rise stays quicker than the fall).
    static void Arcs(float v, in Stop s, out float up, out float down)
    {
        up = Mathf.Max(1f, s.hold + s.drag);
        down = Mathf.Max(.5f, s.hold - s.drag);
        var height = v * v / (2f * up);
        if (s.maxRebound > 0f && height > s.maxRebound)
        {
            var k = height / s.maxRebound;
            up *= k;
            down *= k;
        }
    }

    // ------------------------------------------------------------------ the open

    /// <summary>
    /// The leaf's angle t seconds after it starts: the push (a raised-cosine rise to launch over push seconds), the coast
    /// (a constant deceleration that leaves keep x launch at the stop), the contact, the bounces, the rest on the stop.
    /// </summary>
    public static float OpenAngle(in Open o, float t, out bool rest)
    {
        rest = false;
        var span = o.stop - o.from;
        if (span <= 1e-4f) { rest = true; return Mathf.Max(o.from, o.stop); }
        if (t <= 0f) return o.from;
        Coast(o, span, out var launch, out var push, out var travel, out var brake, out var hitAt);
        if (t < push) return o.from + launch * .5f * (t - push / Mathf.PI * Mathf.Sin(Mathf.PI * t / push));
        var tau = t - push;
        if (tau < hitAt) return o.from + travel + launch * tau - .5f * brake * tau * tau;
        var off = Bounce(Mathf.Clamp01(o.keep) * launch, tau - hitAt, o.stopping, out rest);
        return o.stop - off;
    }

    /// <summary>Seconds from the start until the leaf first meets its stop, and its speed then (deg/s).</summary>
    public static float ContactTime(in Open o, out float contactSpeed)
    {
        var span = o.stop - o.from;
        if (span <= 1e-4f) { contactSpeed = 0f; return 0f; }
        Coast(o, span, out var launch, out var push, out _, out _, out var hitAt);
        contactSpeed = Mathf.Clamp01(o.keep) * launch;
        return push + hitAt;
    }

    /// <summary>Seconds from the start until the leaf rests on its stop.</summary>
    public static float OpenSeconds(in Open o)
    {
        var contact = ContactTime(o, out var speed);
        return contact + BounceSeconds(speed, o.stopping);
    }

    /// <summary>The launch speed (deg/s) that brings a leaf from rest at from to its stop in contactSeconds with this push and
    /// keep (the stream's fixed clock: its pair meets the stops where its Foley's swing ends).</summary>
    public static float LaunchFor(float from, float stop, float push, float keep, float contactSeconds)
    {
        var span = Mathf.Max(1e-3f, stop - from);
        keep = Mathf.Clamp01(keep);
        contactSeconds = Mathf.Max(.05f, contactSeconds);
        // push + 2 (span - launch push / 2) / (launch (1 + keep)) = contact  =>  launch = 2 span / ((1 + keep)(contact - push) + push)
        push = Mathf.Clamp(push, 0f, contactSeconds * .5f);
        return 2f * span / ((1f + keep) * (contactSeconds - push) + push);
    }

    static void Coast(in Open o, float span, out float launch, out float push, out float travel, out float brake, out float hitAt)
    {
        launch = Mathf.Max(1f, o.launch);
        // The push covers at most half the span (it travels launch x push / 2).
        push = Mathf.Clamp(o.push, 0f, span / launch);
        travel = launch * push * .5f;
        var coast = Mathf.Max(1e-4f, span - travel);
        var keep = Mathf.Clamp01(o.keep);
        brake = launch * launch * (1f - keep * keep) / (2f * coast);
        hitAt = 2f * coast / (launch * (1f + keep));
    }

    // ------------------------------------------------------------------ the shut

    /// <summary>
    /// The share of a full swing still open at phase p of a shut's clock (1: a full swing's start, at rest; 0: in the frame),
    /// arriving with arrival x (span / clock) of speed: p (k + p (3 - 2k + p (k - 2))). arrival 0 is today's smoothstep;
    /// every arrival in 0..1.5 is monotonic and starts from rest.
    /// </summary>
    public static float ShutShare(float p, float arrival)
    {
        p = Mathf.Clamp01(p);
        var k = Mathf.Clamp(arrival, 0f, 1.5f);
        return p * (k + p * (3f - 2f * k + p * (k - 2f)));
    }

    /// <summary>The phase whose ShutShare is share (to restart a shut from where a leaf stands).</summary>
    public static float ShutPhase(float share, float arrival)
    {
        share = Mathf.Clamp01(share);
        float lo = 0f, hi = 1f;
        for (var i = 0; i < 26; i++)
        {
            var mid = (lo + hi) * .5f;
            if (ShutShare(mid, arrival) < share) lo = mid; else hi = mid;
        }
        return (lo + hi) * .5f;
    }

    /// <summary>A pull's 0..1 progress along its clock u (0: start, 1: in the frame) for the same shape: 1 - ShutShare(1 - u).</summary>
    public static float ShutProgress(float u, float arrival) => 1f - ShutShare(1f - Mathf.Clamp01(u), arrival);

    // ------------------------------------------------------------------ the slab's ring (render-only)

    /// <summary>The slab's ring after a hard contact (degrees about its pivot, signed toward the stop first): the leaf flexes
    /// for a moment where a gameplay angle cannot show it. Size from the contact speed; 0 below 60 deg/s and after 0.25 s.</summary>
    public static float ContactRing(float contactSpeed, float t)
    {
        if (t < 0f || t >= RingSeconds || contactSpeed < 60f) return 0f;
        var a = RingDeg * Mathf.Clamp01((contactSpeed - 60f) / 540f);
        return a * Mathf.Exp(-t / RingDecay) * Mathf.Sin(2f * Mathf.PI * RingHz * t);
    }

    public const float RingDeg = .7f, RingHz = 15f, RingDecay = .045f, RingSeconds = .25f;
}
