using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// Each lamp by its own distance (Red 2026-12-19: 「只按距离连续闪：越近越不对劲」 picked 22:3x, after 18:17: not one behaviour a ring). A lamp reads its closeness s from the Relay's way to it: 0 at
// 27 m, 1 at 7.5 m, held at its highest for 3 s, then down by .25 a second. Its flicker runs through four states in that closeness: s 0 nearly calm, .31 tired, .615 (15 m) failing, 1 the worst;
// nearer than 7.5 m the tube dies (a dropout, one try, out) and strikes again once the Relay has left. A failing tube does not blink on a beat: every lamp has its own health, a slow storm makes
// spells busier and calmer, the gaps are exponential. Photosafety: at most three deep changes a second a lamp; Reduce Flashing: no flicker, only a slow dimming.
// The square lamps of a cell (Q2) are two, each with its own distance and its own flicker; the cell's one real light is at their mean and never darker than at 15 m while it burns at all, so the way
// stays readable. The map asks for the levels in its own tick (ILampLook.Lamp), after a lamp's own level and every override.
public sealed partial class FrontRoomsWarnLook
{
    struct Zone { public float level, road, rate, depthMin, depthMax, twitch, flutter, dropout, stutter, brown; }

    // a lamp at 27 m, half way to 15 m, at 15 m, at 7.5 m
    static readonly Zone Far0 = new Zone { level = .97f, road = .97f, rate = .08f, depthMin = .15f, depthMax = .3f, twitch = .85f, flutter = .15f };
    static readonly Zone Tired = new Zone { level = .85f, road = .85f, rate = .425f, depthMin = .3f, depthMax = .6f, twitch = .45f, flutter = .3f, dropout = .175f, stutter = .075f };
    static readonly Zone Failing = new Zone { level = .38f, road = .38f, rate = 1.15f, depthMin = .5f, depthMax = .97f, twitch = .125f, flutter = .3f, dropout = .25f, stutter = .2f, brown = .125f };
    static readonly Zone Worst = new Zone { level = .18f, road = .38f, rate = 1.6f, depthMin = .7f, depthMax = 1f, twitch = .05f, flutter = .25f, dropout = .35f, stutter = .2f, brown = .15f };
    const float Random = .825f, Memory = 3f;

    sealed class Bulb
    {
        public Vector3 at;
        public uint rng;
        public float phase, health, now = 1f, lens = 1f, light = 1f;
        public int ring, held;
        public float heldUntil = -1f, deathAt = -9f, backAt = -9f;
        public float close, closeUntil = -1f, waitRate, waitFrom;
        // the event under way and the next
        public float start = -1f, next = -1f, length, depth, deepWindow = -9f, strike, f1, f2, f3, p1, p2, p3;
        public int kind, tries, deep;
        public readonly float[] t = new float[6];
    }

    sealed class LampCell
    {
        public GridCoord cell;
        public bool pair;
        public readonly Bulb a = new Bulb(), b = new Bulb();
        public float light = 1f;
    }

    readonly Dictionary<GridCoord, LampCell> lampCells = new Dictionary<GridCoord, LampCell>();
    readonly Stack<LampCell> lampPool = new Stack<LampCell>();
    readonly List<GridCoord> lampGone = new List<GridCoord>();

    /// <summary>Lamps it has put out now, and those that flicker because of it (telemetry, tools).</summary>
    public int LampsOut { get; private set; }
    public int LampsWrong => lampCells.Count - LampsOut;

    void ClearLamps()
    {
        foreach (var kv in lampCells) lampPool.Push(kv.Value);
        lampCells.Clear();
        LampsOut = 0;
    }

    /// <summary>FrontRoomsMapWorld.ILampLook: what a cell's lamp shows now, as shares of its own level: the cell's light, the south lens (or the only one), the north one.</summary>
    public bool Lamp(GridCoord cell, out float light, out float south, out float north)
    {
        light = south = north = 1f;
        if (lampCells.Count == 0 || !lampCells.TryGetValue(cell, out var l)) return false;
        light = l.light;
        south = l.a.lens;
        north = l.pair ? l.b.lens : l.a.lens;
        return true;
    }

    static float Next01(Bulb u)
    {
        u.rng ^= u.rng << 13; u.rng ^= u.rng >> 17; u.rng ^= u.rng << 5;
        return (u.rng & 0xFFFFFFu) / 16777216f;
    }

    static void Fresh(Bulb u, GridCoord c, Vector3 at)
    {
        u.at = at;
        u.rng = (uint)(c.x * 73856093 ^ c.y * 19349663 ^ (int)(at.x * 1013f) ^ (int)(at.z * 7919f)) | 1u;
        u.phase = Next01(u);
        u.health = Next01(u);
        u.now = u.lens = u.light = 1f;
        u.ring = u.held = 0;
        u.heldUntil = u.closeUntil = u.start = u.next = -1f;
        u.deathAt = u.backAt = u.deepWindow = -9f;
        u.close = u.waitRate = u.waitFrom = 0f;
        u.deep = 0;
    }

    void LampsTick(bool on, float dt)
    {
        // the lamps it reaches: every cell of the tables within the alert ring that has one
        if (on)
            for (var i = 0; i < live; i++)
            {
                var c = cells[list[i]];
                if (Dist(c) > Alert + Hyst || lampCells.ContainsKey(c)) continue;
                var lenses = map.LampLenses(c);
                if (lenses == 0) continue;
                var l = lampPool.Count > 0 ? lampPool.Pop() : new LampCell();
                l.cell = c;
                l.pair = lenses == 2;
                l.light = 1f;
                var cc = map.CellCenter(c);
                Fresh(l.a, c, l.pair ? cc + new Vector3(0f, 0f, -.6f) : cc);
                if (l.pair) Fresh(l.b, c, cc + new Vector3(0f, 0f, .6f));
                lampCells[c] = l;
            }
        if (lampCells.Count == 0) { LampsOut = 0; return; }
        var calm = FrontRoomsSettings.ReduceFlashing;
        var dead = 0;
        lampGone.Clear();
        foreach (var kv in lampCells)
        {
            var l = kv.Value;
            var d = on ? Dist(l.cell) : float.PositiveInfinity;
            BulbTick(l.a, l.pair && on ? LampDist(l.cell, l.a.at, d) : d, dt, calm);
            if (l.pair)
            {
                BulbTick(l.b, on ? LampDist(l.cell, l.b.at, d) : d, dt, calm);
                l.light = .5f * (l.a.light + l.b.light);
            }
            else l.light = l.a.light;
            if (l.a.held == 3) dead++;
            if (Rested(l.a) && (!l.pair || Rested(l.b))) lampGone.Add(kv.Key);
        }
        LampsOut = dead;
        foreach (var c in lampGone)
        {
            lampPool.Push(lampCells[c]);
            lampCells.Remove(c);
        }
    }

    bool Rested(Bulb u) => u.held == 0 && u.close <= 0f && u.now > .995f && u.start < 0f && clock - u.backAt > .5f && u.lens > .99f;

    // a lamp off its cell's middle measures through its own cell and the open neighbours, so the row of them resolves finer than a cell
    float LampDist(GridCoord c, Vector3 at, float dCell)
    {
        var best = dCell + Flat(at, map.CellCenter(c));
        for (var k = 0; k < 4; k++)
        {
            if (Kind(c, k) == 0) continue;
            var n = Beside(c, k);
            var dn = Dist(n);
            if (!float.IsInfinity(dn)) best = Mathf.Min(best, dn + Flat(at, map.CellCenter(n)));
        }
        return best;
    }

    static int RingOf(float d, float more) => d <= Core + more ? 3 : d <= Near + more ? 2 : d <= Alert + more ? 1 : 0;

    void BulbTick(Bulb u, float d, float dt, bool calm)
    {
        int raw = RingOf(d, 0f), loose = RingOf(d, Hyst), was = u.held;
        u.ring = Mathf.Min(Mathf.Max(u.ring, raw), loose);
        if (u.ring >= u.held) { u.held = u.ring; u.heldUntil = clock + Memory; }
        else if (clock >= u.heldUntil) { u.held = Mathf.Max(u.held - 1, u.ring); u.heldUntil = clock + Memory * .5f; }
        if (u.held == 3 && was < 3) u.deathAt = clock;
        if (u.held < 3 && was == 3) u.backAt = clock;
        // how near it is, as this lamp remembers it
        var s = float.IsInfinity(d) ? 0f : Mathf.Clamp01((Alert - d) / (Alert - Core));
        if (s >= u.close) { u.close = s; u.closeUntil = clock + Memory; }
        else if (clock >= u.closeUntil) u.close = Mathf.Max(s, u.close - .25f * dt);
        var wrong = u.held < 3 && u.close > 0f;
        var z = wrong ? ZoneAt(u.close) : default;
        var target = u.held == 3 ? 0f : wrong ? z.level : 1f;
        var tau = target < u.now ? (calm ? 1f : .1f) : calm ? 1.6f : 1.6f;
        u.now += (target - u.now) * (1f - Mathf.Exp(-dt / tau));
        var m = u.now;
        if (!calm)
        {
            if (wrong) m = Flicker(u, m, z);
            m = DeathAndReturn(u, m);
        }
        u.lens = Mathf.Clamp01(m);
        // the cell's real light follows the lamp, its flicker riding on it, on a level that never goes under the one at 15 m
        u.light = target > 1e-3f ? Mathf.Clamp01(m * (u.held == 3 ? 0f : wrong ? z.road : 1f) / target) : u.lens;
    }

    const float Middle = (Alert - Near) / (Alert - Core);      // .615

    static Zone ZoneAt(float s)
    {
        if (s < Middle * .5f) return Mix(Far0, Tired, s / (Middle * .5f));
        if (s < Middle) return Mix(Tired, Failing, (s - Middle * .5f) / (Middle * .5f));
        return Mix(Failing, Worst, (s - Middle) / (1f - Middle));
    }

    static Zone Mix(in Zone a, in Zone b, float k) => new Zone
    {
        level = Mathf.Lerp(a.level, b.level, k), road = Mathf.Lerp(a.road, b.road, k), rate = Mathf.Lerp(a.rate, b.rate, k), depthMin = Mathf.Lerp(a.depthMin, b.depthMin, k), depthMax = Mathf.Lerp(a.depthMax, b.depthMax, k),
        twitch = Mathf.Lerp(a.twitch, b.twitch, k), flutter = Mathf.Lerp(a.flutter, b.flutter, k), dropout = Mathf.Lerp(a.dropout, b.dropout, k), stutter = Mathf.Lerp(a.stutter, b.stutter, k), brown = Mathf.Lerp(a.brown, b.brown, k),
    };

    // a lamp the Relay reaches dies as a tube does (a dropout, one try, out); one it leaves comes back with a strike
    float DeathAndReturn(Bulb u, float m)
    {
        var a = clock - u.deathAt;
        if (a >= 0f && a < .05f) return .06f;
        if (a >= .05f && a < .12f) return Mathf.Max(m, .55f);
        var v = clock - u.backAt;
        if (v >= 0f && v < .14f) return 0f;
        if (v >= .14f && v < .2f) return .7f;
        if (v >= .2f && v < .32f) return .12f;
        return m;
    }

    static float Wait(Bulb u) => -Mathf.Log(Mathf.Max(1e-4f, 1f - Next01(u)));
    static float Around(Bulb u, float mean, float by) => mean * Mathf.Exp(by * (Next01(u) * 2f - 1f));

    float Flicker(Bulb u, float b, in Zone z)
    {
        var bad = 1f - u.health;
        var own = Mathf.Lerp(1f, Mathf.Lerp(.25f, 2.2f, bad * bad), Random);
        var storm = 1f + Random * .9f * (Mathf.PerlinNoise(u.phase * 97f, clock * .28f) * 2f - 1f);
        var rate = Mathf.Max(.02f, z.rate * own * storm);
        if (u.start < 0f)
        {
            if (u.next < 0f) { u.next = clock + Wait(u) / rate; u.waitRate = rate; u.waitFrom = clock; }
            else if (clock < u.next && u.waitRate > 0f && rate > 1.5f * u.waitRate)
            {
                // it is coming: a wait drawn when it was far is drawn again at the new rate
                u.next = Mathf.Max(clock, u.waitFrom) + Wait(u) / rate;
                u.waitRate = rate;
            }
            if (clock < u.next) return b;
            Begin(u, z);
        }
        var t = clock - u.start;
        if (t < u.length) return b * Shape(u, t);
        u.start = -1f;
        u.waitFrom = clock + Mathf.Lerp(.25f, .05f, Random) * (.5f + Next01(u));
        u.next = u.waitFrom + Wait(u) / rate;
        u.waitRate = rate;
        return b;
    }

    // one event: 0 a twitch (one shallow dip), 1 a flutter (5-15 Hz, shallow), 2 a dropout (out, then perhaps a try or two), 3 a stutter (2-3 quick dips at uneven gaps), 4 a brownout (a slow sag)
    void Begin(Bulb u, in Zone z)
    {
        var x = Next01(u) * Mathf.Max(1e-4f, z.twitch + z.flutter + z.dropout + z.stutter + z.brown);
        int kind;
        if (x < z.twitch) kind = 0;
        else if ((x -= z.twitch) < z.flutter) kind = 1;
        else if ((x -= z.flutter) < z.dropout) kind = 2;
        else if ((x -= z.dropout) < z.stutter) kind = 3;
        else kind = 4;
        if (clock - u.deepWindow > 1f) { u.deepWindow = clock; u.deep = 0; }
        var by = Mathf.Lerp(.25f, .9f, Random);
        if (kind == 3)
        {
            u.tries = 2 + (Next01(u) < .5f ? 0 : 1);
            if (u.deep + u.tries > 3) kind = u.deep < 3 ? 2 : 0;
        }
        if (kind == 2 && u.deep >= 3) kind = 0;
        u.kind = kind;
        u.start = clock;
        var t = u.t;
        switch (kind)
        {
            case 0:
                u.depth = Mathf.Lerp(z.depthMin, z.depthMax, Next01(u)) * .7f;
                t[0] = .02f + .02f * Next01(u); t[1] = Around(u, .07f, by); t[2] = .05f + .08f * Next01(u);
                u.length = t[0] + t[1] + t[2];
                break;
            case 1:
                u.depth = Mathf.Lerp(.15f, .4f, Next01(u));
                u.length = Around(u, .35f, by);
                u.f1 = 5f + 10f * Next01(u); u.f2 = 5f + 10f * Next01(u); u.f3 = 2f + 3f * Next01(u);
                u.p1 = Next01(u) * 6.2832f; u.p2 = Next01(u) * 6.2832f; u.p3 = Next01(u) * 6.2832f;
                break;
            case 2:
                u.deep++;
                u.depth = Mathf.Lerp(.8f, .97f, Next01(u));
                t[0] = .02f; t[1] = Around(u, .16f, by);
                u.tries = Next01(u) < .55f ? (Next01(u) < .5f ? 1 : 2) : 0;
                t[2] = .05f + .1f * Next01(u); t[3] = .03f + .03f * Next01(u); t[4] = .07f;
                u.strike = Mathf.Lerp(.55f, .95f, Next01(u));
                u.length = t[0] + t[1] + u.tries * (t[2] + t[3]) + t[4];
                break;
            case 3:
                u.deep += u.tries;
                u.depth = Mathf.Lerp(.5f, .95f, Next01(u));
                var at = 0f;
                for (var k = 0; k < u.tries; k++) { t[k] = at; at += .07f + Mathf.Lerp(.08f, .25f, Next01(u)); }
                u.length = at;
                break;
            default:
                u.depth = Mathf.Lerp(.35f, .7f, Next01(u));
                t[0] = Mathf.Lerp(.2f, .6f, Next01(u)); t[1] = Around(u, .45f, by); t[2] = Mathf.Lerp(.3f, .9f, Next01(u));
                u.length = t[0] + t[1] + t[2];
                break;
        }
    }

    static float Shape(Bulb u, float t)
    {
        var w = u.t;
        switch (u.kind)
        {
            case 0:
                return 1f - u.depth * Step(0f, 1f, t < w[0] ? t / w[0] : t < w[0] + w[1] ? 1f : 1f - (t - w[0] - w[1]) / w[2]);
            case 1:
            {
                var fade = Mathf.Clamp01(t / .04f) * Mathf.Clamp01((u.length - t) / .04f);
                var n = (Mathf.Sin(6.2832f * u.f1 * t + u.p1) + Mathf.Sin(6.2832f * u.f2 * t + u.p2) + .6f * Mathf.Sin(6.2832f * u.f3 * t + u.p3)) / 2.6f;
                return 1f - u.depth * fade * (.5f + .5f * n);
            }
            case 2:
            {
                if (t < w[0]) return 1f - u.depth * (t / w[0]);
                if (t < w[0] + w[1]) return 1f - u.depth;
                var x = t - w[0] - w[1];
                for (var k = 0; k < u.tries; k++)
                {
                    if (x < w[2]) return 1f - u.depth;
                    x -= w[2];
                    if (x < w[3]) return u.strike;
                    x -= w[3];
                }
                return 1f - u.depth * (1f - Mathf.Clamp01(x / w[4]));
            }
            case 3:
            {
                var v = 1f;
                for (var k = 0; k < u.tries; k++)
                {
                    var d = t - w[k];
                    if (d < 0f || d >= .07f) continue;
                    v = Mathf.Min(v, 1f - u.depth * Step(0f, 1f, d < .02f ? d / .02f : 1f - (d - .02f) / .05f));
                }
                return v;
            }
            default:
                return 1f - u.depth * (t < w[0] ? Step(0f, 1f, t / w[0]) : t < w[0] + w[1] ? 1f : 1f - Step(0f, 1f, (t - w[0] - w[1]) / w[2]));
        }
    }
}
