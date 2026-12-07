using UnityEngine;

/// <summary>
/// Natural door swings (game visual line, 2026-11-12; Red 18:21:55: the opening was stiff and too precise, with no rebound
/// once a leaf reached its widest angle; research/double_doors/30_build.md "Natural door swing"). Pure, closed-form maths
/// shared by the title stream's pair (FrontRoomsRoomStream, ours), the map doors (FrontRoomsMapWorld, the level design
/// line's) and the body-contact doors (FrontRoomsBodyDoorContact, the interaction line's): every value is a function of the
/// time since the leaf started, so it is the same at 20, 60 or 120 Hz, needs no state and allocates nothing.
/// The animator's pass (2026-12-05; Red in the interaction line's chat: the swing's damping was stiff and mechanical, with no
/// smooth acceleration or deceleration; research/double_doors/30_build.md "Door motion, animator's pass"): no curve here
/// has a jump in speed any more except the knock itself.
/// 1. The push eases in: a raised cosine from a start speed to the launch speed (from rest for a hand's push, a key's
///    release, the Relay's shove; a body's own speed when a walk carries the leaf, which must stay ahead of the body).
/// 2. The carry keeps its momentum and brakes progressively (the floor pivot's backcheck): w = L - (L - keep L) (tau/tc)^carry,
///    so the braking starts at zero where the push ends and grows toward the stop (carry 1 is the 11-12 constant braking).
/// 3. The knock throws the leaf back by a restitution that falls as the hit gets harder.
/// 4. The leaf floats off the stop on a damped spring (the hold-open cam and the pivot's damping) and lands back on it softly:
///    x(t) = v / wd e^(-z w t) sin(wd t), so it leaves fast, turns, and comes home at a few deg/s instead of stopping dead.
/// A shut keeps its clock (its latch moment, which the close Foley and the Relay's events read) and arrives in the frame with
/// speed (ShutShare). A leaf moved to an angle with no stop to meet (the key's crack, a leaf easing back onto its stop off a
/// body) follows its target on a damped spring (Approach): it starts with no speed and no acceleration, carries a hair past
/// and settles; the Relay's OPEN and settle, whose clock the hunter reads, ease in and out in exactly that clock (EaseInOut).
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
        /// <summary>rad/s: the natural frequency of the float off the stop (the hold-open cam's spring on the leaf).</summary>
        public float floatRate;
        /// <summary>Damping ratio of the float (under 1: the leaf turns and comes home, slower than it left, and lands softly).</summary>
        public float damping;
        /// <summary>Degrees: the first float never comes further off the stop than this (a harder hit is held more firmly).</summary>
        public float maxRebound;
        /// <summary>deg/s: a float that would leave slower than this lands and stays.</summary>
        public float restSpeed;
    }

    /// <summary>A swing from where the leaf is to its stop: the push, the carry, the knock and the floats.</summary>
    public struct Open
    {
        /// <summary>Degrees on the side it opens to; from below stop.</summary>
        public float from, stop;
        /// <summary>deg/s once the push is done.</summary>
        public float launch;
        /// <summary>Seconds the push takes to bring the leaf from start to its launch speed (0: the leaf leaves at launch).</summary>
        public float push;
        /// <summary>Share of the launch speed the leaf still has at the stop (0..1).</summary>
        public float keep;
        /// <summary>deg/s as the push begins: 0 from rest (a hand, a key's release, the Relay); a restart's speed now.</summary>
        public float start;
        /// <summary>How the carry's braking grows toward the stop: w = L - (L - keep L) (tau / tc)^carry. 0 means Carry; 1 is the
        /// 11-12 constant braking.</summary>
        public float carry;
        public Stop stopping;
    }

    /// <summary>A leaf easing to an angle with no stop to meet: a damped spring following a target that moves there in ramp
    /// seconds (so the leaf starts with no speed and no acceleration).</summary>
    public struct Settle
    {
        /// <summary>rad/s: the spring's natural frequency.</summary>
        public float rate;
        /// <summary>Damping ratio (under 1: a hair past the target, then home).</summary>
        public float damping;
        /// <summary>Seconds the target takes to move from the start to the end.</summary>
        public float ramp;
    }

    const int MaxBounces = 8;

    // ------------------------------------------------------------------ presets (30_build.md, "Door motion, animator's pass")

    /// <summary>The map's double-acting leaf (D1.6, 0.98 x 2.08 m) meeting the casing at its 95 deg rest, held there by its
    /// floor pivot's cam: about 2.4 deg back from a walk's push (2.6 from a hand's push from rest), 6 from a barge, 7 at most;
    /// one float, home 0.32 s after the contact at a few deg/s. One float only (restSpeed 12): a second would be under half a
    /// degree, and at 30 Hz its turn would read as a new motion to the door sound's detector (FrontRoomsDoorSound).</summary>
    public static Stop MapStop => new Stop { restitution = .74f, softSpeed = 1200f, floatRate = 13f, damping = .65f, maxRebound = 7f, restSpeed = 12f };

    /// <summary>The title pair's leaves (1.2 m, DA spring hinges with a hold-open just shy of the side returns): a livelier stop
    /// on a softer spring, 5.3-6.4 deg back from the stream's push (sized so the knock reads from the title camera, which sees
    /// the open leaves almost edge-on), a second, smaller float of about 1.8 deg, home about 0.8 s after the contact; never
    /// more than 9.</summary>
    public static Stop StreamStop => new Stop { restitution = .86f, softSpeed = 1200f, floatRate = 8.5f, damping = .30f, maxRebound = 9f, restSpeed = 10f };

    /// <summary>The carry's braking exponent (Open.carry 0): the braking grows with the square of the time into the carry.</summary>
    public const float Carry = 2f;

    /// <summary>Share of the launch speed an EASE (a walk's push) keeps at the stop.</summary>
    public const float EaseKeep = .27f;
    /// <summary>Share of the launch speed a BARGE (a sprint's shoulder) keeps at the stop.</summary>
    public const float BargeKeep = .40f;
    /// <summary>Seconds a hand's push from rest takes to bring the leaf to its launch speed (an E, a key's release).</summary>
    public const float EasePush = .12f;
    /// <summary>Seconds a shoulder's push from rest takes (an E while fast, without body doors).</summary>
    public const float BargePush = .05f;
    /// <summary>The Relay's shove of an Ajar leaf on to its stop: its push, the share it keeps at the stop, and the seconds
    /// until the contact (the passage turns Open about 0.11 s after the shove from 30 deg; the ease-out did at 0.15).</summary>
    public const float RelayPush = .05f, RelayKeep = .30f, RelayContact = .19f;
    /// <summary>A shut's speed into the frame, as a share of its span over its clock: an EASE's pull or push clicks into the
    /// latch (today 0: it eased to zero); a SLAM keeps its own curve.</summary>
    public const float EaseShutArrival = .45f;

    /// <summary>The key's crack (body doors: drawing the latch cracks the leaf 10 deg): 10 deg in about 0.24 s, 0.9 deg past at
    /// 0.31 s, home by 0.5 s (the unlock shot's ajar beat: FrontRoomsShotTimings.Unlock.AjarDeg in 0.25 s, AjarOvershootDeg).</summary>
    public static Settle UnlockCrack => new Settle { rate = 15.7f, damping = .6f, ramp = .10f };

    /// <summary>Any other move to an angle that used to ease out over these seconds (a leaf easing back onto its stop off a body,
    /// a broken leaf's return): there at about the same time, from rest, a hair past, home.</summary>
    public static Settle SettleOver(float seconds)
    {
        seconds = Mathf.Max(.05f, seconds);
        return new Settle { rate = 4.2f / seconds, damping = .8f, ramp = .25f * seconds };
    }

    // ------------------------------------------------------------------ the stop

    /// <summary>The restitution of a contact at this speed (deg/s).</summary>
    public static float Restitution(in Stop s, float speed) => s.restitution / (1f + Mathf.Max(0f, speed) / Mathf.Max(1f, s.softSpeed));

    // The float's peak is K(z) v / w: K = e^(-z phi / r), phi = atan(r / z), r = sqrt(1 - z^2).
    static float PeakFactor(float z)
    {
        var r = Mathf.Sqrt(1f - z * z);
        return Mathf.Exp(-z * Mathf.Atan2(r, z) / r);
    }

    static float Damping(in Stop s) => Mathf.Clamp(s.damping, .05f, .95f);

    // The first float's spring for a float leaving at v: a harder hit than maxRebound allows is held more firmly.
    static float FloatRate(float v, in Stop s)
    {
        var w = Mathf.Max(.5f, s.floatRate);
        if (s.maxRebound > 0f)
        {
            var peak = PeakFactor(Damping(s)) * v / w;
            if (peak > s.maxRebound) w = PeakFactor(Damping(s)) * v / s.maxRebound;
        }
        return w;
    }

    /// <summary>
    /// Degrees off the stop (0 or more, toward shut) t seconds after a contact at impactSpeed (deg/s); rest once a float would
    /// leave slower than restSpeed. Each float leaves at e times its landing speed, turns on the damped spring and lands back
    /// at exp(-z pi / sqrt(1 - z^2)) of its leaving speed, so the floats get smaller and the last one comes home softly.
    /// </summary>
    public static float Bounce(float impactSpeed, float t, in Stop s, out bool rest) => Bounce(impactSpeed, t, s, out rest, out _);

    /// <summary>Bounce, with the leaf's speed off the stop (deg/s, positive toward shut) at that moment.</summary>
    public static float Bounce(float impactSpeed, float t, in Stop s, out bool rest, out float speed)
    {
        rest = false;
        speed = 0f;
        if (impactSpeed <= 0f) { rest = true; return 0f; }
        if (t <= 0f) return 0f;
        var v = Restitution(s, impactSpeed) * impactSpeed;
        if (v < s.restSpeed) { rest = true; return 0f; }
        var z = Damping(s);
        var r = Mathf.Sqrt(1f - z * z);
        var w = FloatRate(v, s);
        for (var i = 0; i < MaxBounces; i++)
        {
            var wd = w * r;
            var length = Mathf.PI / wd;
            if (t < length)
            {
                var e = Mathf.Exp(-z * w * t);
                speed = v * e * (Mathf.Cos(wd * t) - z / r * Mathf.Sin(wd * t));
                return v / wd * e * Mathf.Sin(wd * t);
            }
            t -= length;
            var land = v * Mathf.Exp(-z * w * length);
            v = Restitution(s, land) * land;
            if (v < s.restSpeed) break;
            // Later floats are small: the stop's own spring.
            w = Mathf.Max(.5f, s.floatRate);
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
        var z = Damping(s);
        var r = Mathf.Sqrt(1f - z * z);
        var w = FloatRate(v, s);
        var total = 0f;
        for (var i = 0; i < MaxBounces; i++)
        {
            var length = Mathf.PI / (w * r);
            total += length;
            var land = v * Mathf.Exp(-z * w * length);
            v = Restitution(s, land) * land;
            if (v < s.restSpeed) break;
            w = Mathf.Max(.5f, s.floatRate);
        }
        return total;
    }

    /// <summary>The furthest the first float comes off the stop (degrees) for a contact at impactSpeed.</summary>
    public static float FirstRebound(float impactSpeed, in Stop s)
    {
        if (impactSpeed <= 0f) return 0f;
        var v = Restitution(s, impactSpeed) * impactSpeed;
        if (v < s.restSpeed) return 0f;
        return PeakFactor(Damping(s)) * v / FloatRate(v, s);
    }

    // ------------------------------------------------------------------ the open

    // The push (start to launch over push seconds, covering at most 45 % of the span) and the carry to the stop.
    static void Shape(in Open o, float span, out float start, out float launch, out float push, out float carry, out float contactSpeed,
        out float pushed, out float carryTime)
    {
        start = Mathf.Max(0f, o.start);
        launch = Mathf.Max(1f, o.launch);
        push = Mathf.Max(0f, o.push);
        if (push > 0f)
        {
            var cover = (start + launch) * .5f * push;
            if (cover > .45f * span) push = .45f * span / Mathf.Max(1e-3f, (start + launch) * .5f);
        }
        else start = launch;
        carry = o.carry > 0f ? o.carry : Carry;
        contactSpeed = Mathf.Clamp01(o.keep) * launch;
        pushed = (start + launch) * .5f * push;
        var rest = Mathf.Max(1e-4f, span - pushed);
        carryTime = (carry + 1f) * rest / (carry * launch + contactSpeed);
    }

    /// <summary>
    /// The leaf's angle t seconds after it starts: the push (a raised-cosine rise from start to launch over push seconds), the
    /// carry (braking that grows toward the stop, keeping keep x launch there), the contact, the floats, the rest on the stop.
    /// </summary>
    public static float OpenAngle(in Open o, float t, out bool rest) => OpenAngle(o, t, out rest, out _);

    /// <summary>OpenAngle, with the leaf's speed toward the stop (deg/s; negative while a float takes it back toward shut).</summary>
    public static float OpenAngle(in Open o, float t, out bool rest, out float speed)
    {
        rest = false;
        speed = 0f;
        var span = o.stop - o.from;
        if (span <= 1e-4f) { rest = true; return Mathf.Max(o.from, o.stop); }
        Shape(o, span, out var start, out var launch, out var push, out var carry, out var contactSpeed, out var pushed, out var carryTime);
        if (t <= 0f) { speed = start; return o.from; }
        if (t < push)
        {
            var c = Mathf.PI / push;
            speed = start + (launch - start) * .5f * (1f - Mathf.Cos(c * t));
            return o.from + start * t + (launch - start) * .5f * (t - Mathf.Sin(c * t) / c);
        }
        var tau = t - push;
        if (tau < carryTime)
        {
            var q = tau / carryTime;
            var qn = Mathf.Pow(q, carry);
            speed = launch - (launch - contactSpeed) * qn;
            return o.from + pushed + launch * tau - (launch - contactSpeed) * carryTime / (carry + 1f) * qn * q;
        }
        var off = Bounce(contactSpeed, tau - carryTime, o.stopping, out rest, out var back);
        speed = -back;
        return o.stop - off;
    }

    /// <summary>Seconds from the start until the leaf first meets its stop, and its speed then (deg/s).</summary>
    public static float ContactTime(in Open o, out float contactSpeed)
    {
        var span = o.stop - o.from;
        if (span <= 1e-4f) { contactSpeed = 0f; return 0f; }
        Shape(o, span, out _, out _, out var push, out _, out contactSpeed, out _, out var carryTime);
        return push + carryTime;
    }

    /// <summary>Seconds from the start until the leaf rests on its stop.</summary>
    public static float OpenSeconds(in Open o)
    {
        var contact = ContactTime(o, out var speed);
        return contact + BounceSeconds(speed, o.stopping);
    }

    /// <summary>The launch speed (deg/s) that brings a leaf from rest at from to its stop in contactSeconds with this push and
    /// keep on the carry Carry (the stream's fixed clock: its pair meets the stops where its Foley's swing ends).</summary>
    public static float LaunchFor(float from, float stop, float push, float keep, float contactSeconds) =>
        LaunchFor(from, stop, push, keep, contactSeconds, Carry, 0f);

    /// <summary>LaunchFor on a given carry and from a given start speed:
    /// push + (n + 1) (span - (start + L) push / 2) / (L (n + keep)) = contact, solved for L.</summary>
    public static float LaunchFor(float from, float stop, float push, float keep, float contactSeconds, float carry, float start)
    {
        var span = Mathf.Max(1e-3f, stop - from);
        keep = Mathf.Clamp01(keep);
        carry = carry > 0f ? carry : Carry;
        contactSeconds = Mathf.Max(.05f, contactSeconds);
        push = Mathf.Clamp(push, 0f, contactSeconds * .5f);
        var launch = (carry + 1f) * (span - Mathf.Max(0f, start) * push * .5f)
            / ((carry + keep) * (contactSeconds - push) + (carry + 1f) * push * .5f);
        return Mathf.Max(1f, launch);
    }

    /// <summary>The launch for a push from rest that meets the stop when the same swing leaving at impulseLaunch would (a hand's
    /// push from rest that keeps the swing's timing: the contact, and so the swing lock's release, where they were).</summary>
    public static float RestLaunch(float from, float stop, float impulseLaunch, float push, float keep)
    {
        var impulse = new Open { from = from, stop = stop, launch = impulseLaunch, keep = keep };
        return LaunchFor(from, stop, push, keep, ContactTime(impulse, out _), Carry, 0f);
    }

    // ------------------------------------------------------------------ to an angle, with no stop

    // The unit step response of the spring, and its integral from 0 (closed form).
    static float Step(float t, float w, float z, float r)
    {
        if (t <= 0f) return 0f;
        var wd = w * r;
        return 1f - Mathf.Exp(-z * w * t) * (Mathf.Cos(wd * t) + z / r * Mathf.Sin(wd * t));
    }

    static float StepArea(float t, float w, float z, float r)
    {
        if (t <= 0f) return 0f;
        var wd = w * r;
        return t - 2f * z / w + Mathf.Exp(-z * w * t) * (2f * z / w * Mathf.Cos(wd * t) + (2f * z * z - 1f) / wd * Mathf.Sin(wd * t));
    }

    /// <summary>
    /// The angle t seconds after a leaf at rest at from starts toward to (Settle): the target moves from to to linearly over
    /// ramp seconds and the leaf follows it on the damped spring, so it starts with no speed and no acceleration, carries a
    /// little past, and settles. done once the remainder is under 0.1 % of the move (ApproachSeconds); then it is exactly to.
    /// </summary>
    public static float Approach(float from, float to, float t, in Settle s, out bool done)
    {
        done = false;
        if (t <= 0f) return from;
        if (t >= ApproachSeconds(s)) { done = true; return to; }
        var w = Mathf.Max(.5f, s.rate);
        var z = Mathf.Clamp(s.damping, .05f, .95f);
        var r = Mathf.Sqrt(1f - z * z);
        float g;
        if (s.ramp <= 1e-4f) g = Step(t, w, z, r);
        else g = (StepArea(t, w, z, r) - StepArea(t - s.ramp, w, z, r)) / s.ramp;
        return from + (to - from) * g;
    }

    /// <summary>The minimum-jerk ease, 10u^3 - 15u^4 + 6u^5: from rest with no acceleration to rest with none, in exactly its clock
    /// (the Relay's OPEN, latched to Ajar, and its settle back to Ajar: the hunter times both acts at RelayOpenSeconds, so the
    /// leaf must stand at Ajar when the act ends; it creeps away from the frame and slows into Ajar).</summary>
    public static float EaseInOut(float u)
    {
        u = Mathf.Clamp01(u);
        return u * u * u * (10f + u * (6f * u - 15f));
    }

    /// <summary>Seconds until an Approach is done (the remainder under 0.1 % of its move).</summary>
    public static float ApproachSeconds(in Settle s)
    {
        var w = Mathf.Max(.5f, s.rate);
        var z = Mathf.Clamp(s.damping, .05f, .95f);
        return Mathf.Max(0f, s.ramp) + 6.9f / (z * w);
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
