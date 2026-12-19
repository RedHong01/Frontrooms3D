using System;
using UnityEngine;

/// <summary>
/// The phone's interference while the Relay is near (W7, 交互设计, 2026-12-17). Red, 12-17 00:1x in 总控's chat, quoting the
/// proposal "重新打开 W7：敌人靠近时，办公室的 CRT 和你的手机屏出现干扰。……Jinqi 自己也提过“它来时手机闪屏”。这样你的玩家体验
/// 目标第 1 条才能成立：玩家知道停下来看地图有代价，还是停下来看了。" and then "就这么改".
///
/// One cue, one meaning: the screens break up when it is near. The phone reads the signal the office CRTs read
/// (FrontRoomsInterference, 游戏视觉's: Level 0.4 at warning stage 1, 1 at stage 2 or a lock-on; the shared tears at stage 2;
/// Soft under REDUCE FLASHING). It says near and nearer, never where (rule 11), and only as noise on the phone's own glass,
/// never as a reading. The cost is unease and a blurred moment, never a lockout: a band crosses the glass in at most half a
/// second and the map is clean between bands.
///
/// Two kinds of band, one look:
/// - a light band of its own below stage 2 (no tears there): short, one dot of shift, a quarter to a third of its ink dropped,
///   every 1.8 to 3.2 s (sooner as the level rises);
/// - a strong band in step with each shared tear (FrontRoomsInterference.TearCount moves): the CRTs and the phone break up
///   together, one cause. Taller, two or three dots of shift, about half its ink dropped, across the glass in the tear's 0.42 s.
///   At stage 2 these are the only bands: a band of its own could start within MinGap before a tear and make the phone miss
///   it (游戏视觉, 12-17: the stage-2 bursts start on the tears; the tears' own gap, 1.6 to 3.2 s, keeps MinGap, and the first
///   tear waits FrontRoomsInterference.FirstTearWait, 0.9 s, once tears are allowed, so no stage-1 band falls within it).
///
/// The look grows from what the screen already does (rule 9): a band of rows rolls down the glass, its rows shifted by whole
/// dots as PlanGarbled shifts its bands (spec 7.5), some of their ink dropped, a dotted row at each edge in the landing tick's
/// dots (spec 6.1). It uses only the panel's own ink and field, and it passes through the panel's response (spec 2.4), which
/// smears it as the LCD smears everything. It touches the matrix only (the strip and the docked screen keep still).
///
/// Photosafety: one band crosses any point of the glass once, and two bands never start within MinGap (0.9 s) of each other,
/// so no part of the screen changes more than about once a second (WCAG 2.3.1 allows three flashes a second); the dropped
/// ink is scattered, never a stripe pattern; no colour of its own. REDUCE FLASHING (the signal's Soft) and REDUCE SCREEN
/// EFFECTS: no motion at all. Still snow stands in: a few dots and dotted streak rows on the clear field, never within a dot of
/// the ink (the words stay whole), in steps of the level, changed at most once a second, each step adding dots to the last
/// (the same pattern, never a new one).
/// The reader holds the world: nothing shows on it (a band already crossing ends on time).
/// </summary>
internal sealed class FrontRoomsPhoneNoise
{
    /// <summary>Under this level nothing shows.</summary>
    public const float Threshold = .05f;
    /// <summary>The shortest time from one band's start to the next, whatever started them.</summary>
    public const float MinGap = .9f;
    /// <summary>A strong band's crossing: the shared tear's length (FrontRoomsInterference.TearSeconds).</summary>
    public const float StrongSeconds = .42f, LightSeconds = .5f;
    /// <summary>PlanGarbled's band offsets (spec 7.5), read two rows a step, scaled by the band's reach.</summary>
    static readonly int[] Shifts = { 0, 2, 0, -1, 1, 0, -2, 1, 0, -1 };

    // the band
    bool burst;
    float burstAt = -10f, burstLength, nextAt = -1f;
    int bandRows, reach, seed, tearsSeen = -1;
    float drop;
    // the still scatter (REDUCE FLASHING, REDUCE SCREEN EFFECTS)
    int veil;
    float veilAt = -10f;
    // what the last frame showed: a frame like it needs no upload
    int shownTop = int.MinValue;
    bool shownSteady;

    /// <summary>Anything shows this frame (a band, or the still scatter).</summary>
    public bool Shows { get; private set; }
    /// <summary>The band's first row this frame (dots, may lie above the glass), while a band shows.</summary>
    public int BandTop { get; private set; }
    public int BandRows => bandRows;
    /// <summary>The band showing is a shared tear's.</summary>
    public bool Strong { get; private set; }
    public bool Steady { get; private set; }

    /// <summary>Forget everything (a run's start, the phone put away).</summary>
    public void Clear()
    {
        burst = false;
        nextAt = -1f;
        tearsSeen = -1;
        veil = 0;
        veilAt = -10f;
        Shows = false;
        shownTop = int.MinValue;
    }

    /// <summary>
    /// Once a frame. <paramref name="level"/> and <paramref name="tearCount"/> are the shared signal's (Level, TearCount);
    /// <paramref name="tearStage"/> true at its stage 2, where the tears come and no band of its own starts;
    /// <paramref name="steady"/> the still variant (Soft, or REDUCE SCREEN EFFECTS); <paramref name="mayStart"/> false while the
    /// phone is down or the world is held (the reader, a pause): no band starts then, one running ends on time, and a tear
    /// missed is not made up. Returns true when this frame looks different from the last (the mask goes up again).
    /// </summary>
    public bool Tick(float now, float level, int tearCount, bool tearStage, bool steady, bool mayStart)
    {
        level = Mathf.Clamp01(level);
        var wasShowing = Shows;
        var wasTop = shownTop;
        var wasSteady = shownSteady;
        var wasVeil = veil;
        // a tear is the count going up; a drop is the signal's Clear (a run's start), not a tear
        var newTear = tearsSeen >= 0 && tearCount > tearsSeen;
        tearsSeen = tearCount;
        Steady = steady;
        if (steady)
        {
            burst = false;
            nextAt = -1f;
            // steps of the level (stage 1 settles at 0.4, stage 2 at 1); a change waits a second after the last one
            var want = level < Threshold ? 0 : level < .3f ? 1 : level < .7f ? 2 : 3;
            if (want != veil && now - veilAt >= 1f)
            {
                veil = want;
                veilAt = now;
            }
            Shows = veil > 0;
            shownTop = veil;
            shownSteady = true;
            return Shows != wasShowing || veil != wasVeil || !wasSteady;
        }
        veil = 0;
        if (level < Threshold) nextAt = -1f;                                   // it went away: no new light band
        else if (nextAt < 0f) nextAt = now + .2f + .6f * Rand01(++seed);       // it came near: the first light band soon
        if (burst && now - burstAt >= burstLength) burst = false;
        var spaced = now - burstAt >= MinGap;
        if (mayStart && spaced && newTear && level >= Threshold)
        {
            // a shared tear: the CRTs break up now, the phone with them
            Begin(now, true, level);
            nextAt = Mathf.Max(nextAt, now + 1.2f);
        }
        else if (!burst && !tearStage && mayStart && spaced && nextAt >= 0f && now >= nextAt && level >= Threshold)
        {
            Begin(now, false, level);
            nextAt = now + Mathf.Lerp(3.2f, 1.8f, level) * (.85f + .3f * Rand01(seed * 7 + 3));
        }
        Shows = burst;
        if (burst)
        {
            // the band's top rolls from above the glass to below it
            var p = Mathf.Clamp01((now - burstAt) / burstLength);
            BandTop = Mathf.RoundToInt(-bandRows + p * (FrontRoomsPhoneCanvas.H + bandRows));
            shownTop = BandTop;
        }
        else shownTop = int.MinValue;
        shownSteady = false;
        return Shows != wasShowing || (Shows && shownTop != wasTop) || wasSteady;
    }

    void Begin(float now, bool strong, float level)
    {
        burst = true;
        Strong = strong;
        burstAt = now;
        seed++;
        if (strong)
        {
            bandRows = Mathf.RoundToInt(Mathf.Lerp(22f, 30f, level));
            burstLength = StrongSeconds;
            reach = level >= .85f ? 3 : 2;
            drop = Mathf.Lerp(.45f, .6f, level);
        }
        else
        {
            bandRows = Mathf.RoundToInt(Mathf.Lerp(10f, 16f, level));
            burstLength = LightSeconds;
            reach = 1;
            drop = Mathf.Lerp(.25f, .35f, level);
        }
    }

    /// <summary>
    /// One row of the mask with the interference over it: <paramref name="src"/> from <paramref name="srcAt"/> to
    /// <paramref name="dst"/> at <paramref name="dstAt"/>, <paramref name="mw"/> bytes; <paramref name="row"/> is the row in
    /// half-dots (its dot is row / <paramref name="d"/>). Ink is 1, the field 0.
    /// </summary>
    public void CopyRow(byte[] src, int srcAt, byte[] dst, int dstAt, int mw, int row, int d)
    {
        var y = row / d;
        if (Steady)
        {
            Buffer.BlockCopy(src, srcAt, dst, dstAt, mw);
            if (veil <= 0 || y < FrontRoomsPhoneCanvas.MatrixTop) return;
            // Still snow on the clear field, never on the words (the capture pass of 12-17: dropping even 14 % of the ink read
            // E as F, M as N and 0 as 6, so the still variant adds and never takes away). A dot lights where its hash is under
            // the step's share and no ink stands within two dots of it along the line, one across; a few whole rows carry a
            // dotted streak the same way.
            // The same dots at every step: a higher step adds to the last.
            var share = veil == 1 ? 10 : veil == 2 ? 18 : 26;               // per mille of the clear dots
            var streak = (int)(Hash(0, y, 99) % 1000u) < veil * 7;        // 0.7, 1.4, 2.1 % of the rows
            var mh = src.Length / mw;
            for (var x = 0; x < mw; x += d)
            {
                var dot = x / d;
                if (dot < FrontRoomsPhoneCanvas.Margin || dot >= FrontRoomsPhoneCanvas.W - FrontRoomsPhoneCanvas.Margin) continue;
                var lit = streak ? ((dot + y) & 1) == 0 : (int)(Hash(dot, y, 0) % 1000u) < share;
                if (!lit || !ClearAround(src, mw, mh, row - row % d, x, d)) continue;
                for (var h = 0; h < d; h++) dst[dstAt + x + h] = 1;
            }
            return;
        }
        var k = y - BandTop;
        if (!Shows || k < 0 || k >= bandRows || y < FrontRoomsPhoneCanvas.MatrixTop)
        {
            Buffer.BlockCopy(src, srcAt, dst, dstAt, mw);
            return;
        }
        // the band's rows: shifted by whole dots, two rows a step, PlanGarbled's offsets scaled to the burst's reach
        var step = Shifts[(k / 2 + seed) % Shifts.Length];
        var dx = step * reach / 2 * d;
        if (step != 0 && dx == 0) dx = (step > 0 ? 1 : -1) * d;
        for (var x = 0; x < mw; x++)
        {
            var sx = x - dx;
            dst[dstAt + x] = sx >= 0 && sx < mw ? src[srcAt + sx] : (byte)0;
        }
        // a share of the band's ink drops, scattered (the leading half more, so the band reads as moving down)
        var share2 = Mathf.RoundToInt(100f * drop * (k >= bandRows / 2 ? 1f : .6f));
        for (var x = 0; x < mw; x++)
            if (dst[dstAt + x] != 0 && (int)(Hash(x / d, y, seed) % 100u) < share2) dst[dstAt + x] = 0;
        // the band's edges: one dotted row each, every second dot (the landing tick's), within the margins
        if (k == 0 || k == bandRows - 1)
        {
            var phase = (k == 0 ? 0 : 1) + seed;
            for (var x = 0; x < mw; x++)
            {
                var dot = x / d;
                if (dot < FrontRoomsPhoneCanvas.Margin || dot >= FrontRoomsPhoneCanvas.W - FrontRoomsPhoneCanvas.Margin) continue;
                if (((dot + phase) & 1) == 0) dst[dstAt + x] = 1;
            }
        }
    }

    // No ink in the 5 x 3 dots around the dot whose top-left half-dot is (x, row) (a dot is d x d half-dots): two dots clear on
    // each side along a line, so no snow stands beside a word like a stop or a colon.
    static bool ClearAround(byte[] src, int mw, int mh, int row, int x, int d)
    {
        for (var r = row - d; r < row + 2 * d; r++)
        {
            if (r < 0 || r >= mh) continue;
            var at = r * mw;
            for (var c = x - 2 * d; c < x + 3 * d; c++)
                if (c >= 0 && c < mw && src[at + c] != 0) return false;
        }
        return true;
    }

    static float Rand01(int n) => (Hash(n, 17, 91) & 0xFFFFu) / 65536f;

    // A small integer hash (no UnityEngine.Random: the game's generator stays untouched).
    static uint Hash(int x, int y, int s)
    {
        unchecked
        {
            var h = (uint)x * 374761393u + (uint)y * 668265263u + (uint)s * 2246822519u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return h ^ (h >> 16);
        }
    }
}
