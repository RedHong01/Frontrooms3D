using FrontRooms.Map;
using UnityEngine;

// How the turning runs on: in bursts, halts and slow stretches instead of at one even speed (Red 2026-12-20 12:0x: 「目前整体我认为蔓延的速度和逻辑可能有一点太过于平滑了，我希望能有一些参数，比如说是否整个区域被转化的
// 时候中间会有一些随机的停顿，提速和降速等」). The squares halt and run together (beatTogether of them; the others in their own time), and what the rest of the game reads (NumberAt, Grey: the pass, the sound, the
// screen) is what is shown. With beatPause, beatSurge, beatRush, beatJumble, beatBack and beatSteps at 0 it is as even as it was.
public sealed partial class FrontRoomsWarnLook
{
    struct Beat
    {
        public uint rng;
        public float run, pace;       // what is left of this burst (s of an even turning), and how much faster than even it goes
        public float hold, held;      // what is left of the halt after it (s), and how long it is
    }

    readonly Beat[] beats = new Beat[Slots];     // a square's own
    readonly float[] even = new float[Slots];    // a square's number as it runs; number[] is what is shown of it
    Beat shared;
    float march, marched;                        // the shared beat's clock (s of an even turning), and how far it came this frame

    /// <summary>How fast the turning runs now, as a share of its even speed: 0 while the whole of it halts (telemetry; the sound may listen to it).</summary>
    public float Pace => shared.hold > 0f ? 0f : shared.run > 0f ? shared.pace : 1f;

    static uint Seed(GridCoord c, uint salt)
    {
        var h = (uint)c.x * 1597334673u ^ (uint)c.y * 3812015801u ^ salt * 2798796415u;
        h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
        return h | 1u;
    }

    static float Draw(ref uint rng)
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (rng & 0xFFFFFFu) / 16777216f;
    }

    // a number of a square's own, 0 .. 1, always the same
    static float Own(GridCoord c, uint salt) { var h = Seed(c, salt); return Draw(ref h); }

    static bool Together(GridCoord c, FrontRoomsWarnTuning t) => t.beatTogether >= 1f || Own(c, 7u) < t.beatTogether;

    // how far an even turning would have to run to be where this one is after dt
    static float Run(ref Beat b, float dt, FrontRoomsWarnTuning t)
    {
        if (t.beatPause <= 0f && t.beatSurge <= 0f) { b.run = b.hold = 0f; return dt; }
        var got = 0f;
        for (var i = 0; i < 16 && dt > 1e-6f; i++)
        {
            if (b.hold > 0f)
            {
                var h = Mathf.Min(dt, b.hold);
                b.hold -= h;
                dt -= h;
                continue;
            }
            if (b.run <= 0f)
            {
                if (b.rng == 0u) b.rng = 1u;
                b.run = Mathf.Max(.05f, t.beatEvery) * (.4f + 1.2f * Draw(ref b.rng));
                b.pace = Mathf.Pow(2f, 1.6f * t.beatSurge * (2f * Draw(ref b.rng) - 1f));
            }
            var go = Mathf.Min(dt * b.pace, b.run);
            got += go;
            b.run -= go;
            dt -= go / b.pace;
            if (b.run > 1e-5f) continue;
            b.run = 0f;
            b.hold = b.held = t.beatPause * (.3f + 1.4f * Draw(ref b.rng));
        }
        return got;
    }

    void BeatTick(float dt)
    {
        marched = Run(ref shared, dt, FrontRoomsWarnTuning.Active);
        march += marched;
    }

    void ClearBeat()
    {
        shared = default;
        march = marched = 0f;
    }

    // when a square starts to turn, the k-th of the way: one after another; with beatRush slowly at first and in a rush at the end (five squares take as long as before), with beatJumble a little out of
    // their order
    void Begin(GridCoord c, int k, float each)
    {
        var t = FrontRoomsWarnTuning.Active;
        float r = k;
        if (k > 0 && Mathf.Abs(t.beatRush) > .01f)
        {
            var f = Mathf.Pow(2f, -.75f * t.beatRush);
            r = Mathf.Min(3f * k, 5f * (1f - Mathf.Pow(f, k)) / (1f - Mathf.Pow(f, 5f)));
        }
        if (k > 0 && t.beatJumble > 0f) r = Mathf.Max(0f, r + 1.8f * t.beatJumble * (2f * Own(c, 3u) - 1f));
        panelStart[c] = new Vector2(clock + each * r, march + each * r);
    }

    // what is shown of a square's number: how far it has got; half way, while it halts, a little less (it gives way); with beatSteps only how far it had got at the last of so many moments a second
    float Shown(int s, GridCoord c, float shown, float dt)
    {
        var t = FrontRoomsWarnTuning.Active;
        var now = even[s];
        var p0 = P0;
        if (t.beatBack <= 0f && t.beatSteps < .5f || now > p0 + 3.99f || now < p0 - 6.99f || FrontRoomsSettings.ReduceFlashing) return now;
        var ours = Together(c, t);
        if (t.beatBack > 0f)
        {
            var b = ours ? shared : beats[s];
            if (b.hold > 0f && b.held > 0f)
                now += (panelSet.Contains(c) ? 1f : -1f) * 1.6f * t.beatBack * Mathf.Sin(Mathf.PI * (1f - b.hold / b.held)) * Mathf.Clamp01((p0 + 4f - now) / 1.5f) * Mathf.Clamp01((now - p0 + 4f) / 1.5f);
        }
        if (t.beatSteps >= .5f && shown < p0 + 4.01f)
        {
            var at = ours ? 0f : Own(c, 13u);
            if (Mathf.Floor(clock * t.beatSteps + at) == Mathf.Floor((clock - dt) * t.beatSteps + at)) return shown;      // between two steps
        }
        return now;
    }
}
