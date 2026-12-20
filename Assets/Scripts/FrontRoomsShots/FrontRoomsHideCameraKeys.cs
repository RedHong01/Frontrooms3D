using UnityEngine;

/// <summary>
/// One key of a hide camera table (FrontRoomsHideCamera; Documentation/research/hide_animation/10_aaa_reference.md 3.1-3.4), in the
/// spot frame: x across the opening (+ = the room viewer's right), y up from the floor, z along the opening's normal (+ = out into the
/// room; 0 = the door plane or the desk's front edge). yaw 0 = facing into the spot, 180 = facing out, + = turning right; pitch + = up;
/// roll + = right side down; fov absolute (the layer adds fov - 76). sw / hw: the share of (real - design) stand eye / hidden eye the
/// key follows (0 / 0 = the number as written in the spot frame).
/// </summary>
public struct FrontRoomsHideKey
{
    public float t, x, y, z, yaw, pitch, roll, fov, sw, hw;

    public FrontRoomsHideKey(float t, float x, float y, float z, float yaw, float pitch, float roll, float fov, float sw, float hw)
    {
        this.t = t; this.x = x; this.y = y; this.z = z; this.yaw = yaw; this.pitch = pitch; this.roll = roll; this.fov = fov; this.sw = sw; this.hw = hw;
    }
}

/// <summary>The hide camera's contact frames (FrontRoomsHideCamera.Beat). Append-only: sound reads it by name.</summary>
public enum FrontRoomsHideCamBeat : byte { Anticipate, Step, Cross, Turn, Reach, Latch, Settled, Push, Clear, Stand, LookDown, Crouch, Sit, Scoot, Edge, KneesUp, Duck, Knee, Hand, Back, Grip }

/// <summary>A beat of a table: its table time, the beat, a pitch kick (degrees, + = down; seconds) and a dip (metres down; seconds), both
/// through the rig (Kick, AddOffset), and whether a closet's real door fires it (the latch) instead of the table time.</summary>
public struct FrontRoomsHideBeatAt
{
    public float t;
    public FrontRoomsHideCamBeat beat;
    public float kickDeg, kickSeconds, dipMetres, dipSeconds;
    public bool doorKeyed;

    public FrontRoomsHideBeatAt(float t, FrontRoomsHideCamBeat beat, float kickDeg = 0f, float kickSeconds = 0f, float dipMetres = 0f, float dipSeconds = 0f,
        bool doorKeyed = false)
    {
        this.t = t; this.beat = beat; this.kickDeg = kickDeg; this.kickSeconds = kickSeconds; this.dipMetres = dipMetres; this.dipSeconds = dipSeconds;
        this.doorKeyed = doorKeyed;
    }
}

/// <summary>One move's key table (going in or coming out of one kind of spot).</summary>
public sealed class FrontRoomsHideTable
{
    public string name;
    public bool entering;
    /// <summary>The eyes the keys were written for (spot frame). A design eye off the middle (x not 0) is mirrored with the turn.</summary>
    public Vector3 standDesign, hideDesign;
    /// <summary>In: "counted as entered", laid on the game's Hidden frame. Out: "move input back", laid on EndHide.</summary>
    public float gate;
    /// <summary>A closet with a door: hold the clock at doorGateT until Closet.Open01 &gt;= doorGateOpen (0: none).</summary>
    public float doorGateT, doorGateOpen;
    /// <summary>Past the gate key the table plays at Max(k, tailScale) game seconds a table second (0: k throughout, as the closet
    /// and corner tables). 1: the picture-only tail after Hidden (or the rise after EndHide) plays as written at every E and L. A table
    /// with tailScale above 0 is written for the B rules (FrontRoomsHideCamera: the look catch keeps the table's own first move).</summary>
    public float tailScale;
    public FrontRoomsHideKey[] keys;
    public FrontRoomsHideBeatAt[] beats;
    /// <summary>The last key's time (0 for a table built at LEAVE, which has no keys: its path's End is the length).</summary>
    public float End => keys != null && keys.Length > 0 ? keys[keys.Length - 1].t : 0f;
}

/// <summary>
/// One table resolved for one move (the real stand and hidden eyes, the turn), with its PCHIP slopes baked: preallocated and reused,
/// so sampling allocates nothing. Channels: X, Y, Z (spot frame), Yaw, Pitch, Roll (research degrees, the turn's sign applied), Fov
/// (absolute) and Hw (0 out .. 1 in).
/// </summary>
public sealed class FrontRoomsHidePath
{
    public const int Channels = 8;
    public const int X = 0, Y = 1, Z = 2, Yaw = 3, Pitch = 4, Roll = 5, Fov = 6, Hw = 7;
    /// <summary>Keys a path holds (the B desk tables have 55; Resolve keeps the first MaxKeys).</summary>
    public const int MaxKeys = 64;
    public FrontRoomsHideTable table;
    public int n, turn = 1;
    public readonly float[] t = new float[MaxKeys];
    public readonly float[,] v = new float[Channels, MaxKeys], m = new float[Channels, MaxKeys];
    public float End => n > 0 ? t[n - 1] : 0f;

    /// <summary>
    /// The table's keys for these eyes (spot frame) and turn (+1 as written, -1 mirrored across the opening): X = turn x + sw dS.x +
    /// hw dH.x, Y and Z likewise without the turn, Yaw and Roll times the turn; dS / dH = the real eye minus the design eye mirrored
    /// with the turn (so a table written for an eye off the middle, the B desk's D-B, ends exactly at it either way; a design x of 0,
    /// every closet and corner table, resolves as before). Then the slopes. In tables start exactly at the stand eye and end exactly at
    /// the hidden eye; Out tables the reverse.
    /// </summary>
    public void Resolve(FrontRoomsHideTable tb, Vector3 standEye, Vector3 hideEye, int turn)
    {
        table = tb;
        this.turn = turn < 0 ? -1 : 1;
        n = tb != null && tb.keys != null ? Mathf.Min(tb.keys.Length, MaxKeys) : 0;
        if (n == 0) return;
        float s = this.turn;
        var dS = standEye - new Vector3(s * tb.standDesign.x, tb.standDesign.y, tb.standDesign.z);
        var dH = hideEye - new Vector3(s * tb.hideDesign.x, tb.hideDesign.y, tb.hideDesign.z);
        for (var i = 0; i < n; i++)
        {
            var k = tb.keys[i];
            t[i] = k.t;
            v[X, i] = s * k.x + k.sw * dS.x + k.hw * dH.x;
            v[Y, i] = k.y + k.sw * dS.y + k.hw * dH.y;
            v[Z, i] = k.z + k.sw * dS.z + k.hw * dH.z;
            v[Yaw, i] = s * k.yaw;
            v[Pitch, i] = k.pitch;
            v[Roll, i] = s * k.roll;
            v[Fov, i] = k.fov;
            v[Hw, i] = k.hw;
        }
        for (var c = 0; c < Channels; c++) Slopes(c);
    }

    /// <summary>A path written key by key (FrontRoomsHidePathBuilder: t and v filled, times rising): its table, turn and length, then
    /// the slopes.</summary>
    public void Bake(FrontRoomsHideTable tb, int turn, int count)
    {
        table = tb;
        this.turn = turn < 0 ? -1 : 1;
        n = Mathf.Clamp(count, 0, MaxKeys);
        if (n == 0) return;
        for (var c = 0; c < Channels; c++) Slopes(c);
    }

    // PCHIP (Fritsch-Carlson with Fritsch-Butland weights): an interior slope is 0 where the neighbouring secants differ in sign or
    // either is 0, else the weighted harmonic mean; the end slopes are 0, so every move eases in and out. It never overshoots between
    // keys: overshoots and ducks are written as keys.
    void Slopes(int c)
    {
        m[c, 0] = 0f;
        m[c, n - 1] = 0f;
        for (var i = 1; i < n - 1; i++)
        {
            var h0 = t[i] - t[i - 1];
            var h1 = t[i + 1] - t[i];
            var d0 = (v[c, i] - v[c, i - 1]) / h0;
            var d1 = (v[c, i + 1] - v[c, i]) / h1;
            if (d0 == 0f || d1 == 0f || (d0 > 0f) != (d1 > 0f)) { m[c, i] = 0f; continue; }
            var w1 = 2f * h1 + h0;
            var w2 = h1 + 2f * h0;
            m[c, i] = (w1 + w2) / (w1 / d0 + w2 / d1);
        }
    }

    /// <summary>One channel at table time tau (clamped to 0..End): a linear search over the keys, then the cubic Hermite basis.</summary>
    public float Sample(int channel, float tau)
    {
        if (n <= 0) return 0f;
        if (n == 1 || tau <= t[0]) return v[channel, 0];
        if (tau >= t[n - 1]) return v[channel, n - 1];
        var i = 0;
        while (i < n - 2 && tau > t[i + 1]) i++;
        var h = t[i + 1] - t[i];
        var s = (tau - t[i]) / h;
        var s2 = s * s;
        var s3 = s2 * s;
        return (2f * s3 - 3f * s2 + 1f) * v[channel, i] + (s3 - 2f * s2 + s) * h * m[channel, i]
            + (-2f * s3 + 3f * s2) * v[channel, i + 1] + (s3 - s2) * h * m[channel, i + 1];
    }

    /// <summary>The eye (X, Y, Z, spot frame) at table time tau.</summary>
    public Vector3 Eye(float tau) => new Vector3(Sample(X, tau), Sample(Y, tau), Sample(Z, tau));
}

/// <summary>
/// A path written channel by channel (the B desk's back-out, built at LEAVE by FrontRoomsHideCamera): each channel's keys (times
/// rising, the turn already applied) get their own PCHIP, sampled at the union of every channel's key times, and the rows are baked
/// into a FrontRoomsHidePath. Preallocated and reused: nothing allocates.
/// </summary>
public sealed class FrontRoomsHidePathBuilder
{
    /// <summary>Keys one channel holds (the turn-out's eye channels carry DeskOut's keys from its head-and-shoulders-out on: 25).</summary>
    public const int MaxChannelKeys = 32;
    const int C = FrontRoomsHidePath.Channels;
    readonly float[,] kt = new float[C, MaxChannelKeys], kv = new float[C, MaxChannelKeys], km = new float[C, MaxChannelKeys];
    readonly int[] kn = new int[C], at = new int[C];

    public void Clear()
    {
        for (var c = 0; c < C; c++) kn[c] = 0;
    }

    /// <summary>One key of one channel; a key at the last one's time replaces it.</summary>
    public void Key(int channel, float t, float value)
    {
        var n = kn[channel];
        if (n > 0 && Mathf.Abs(t - kt[channel, n - 1]) < 1e-6f)
        {
            kv[channel, n - 1] = value;
            return;
        }
        if (n >= MaxChannelKeys) return;
        kt[channel, n] = t;
        kv[channel, n] = value;
        kn[channel] = n + 1;
    }

    /// <summary>The rows (the union of the channels' key times, within 0.05 ms) into <paramref name="into"/>, baked as
    /// <paramref name="table"/>'s path with <paramref name="turn"/>.</summary>
    public void Build(FrontRoomsHidePath into, FrontRoomsHideTable table, int turn)
    {
        for (var c = 0; c < C; c++)
        {
            Slopes(c);
            at[c] = 0;
        }
        var n = 0;
        while (n < FrontRoomsHidePath.MaxKeys)
        {
            var next = float.PositiveInfinity;
            for (var c = 0; c < C; c++)
                if (at[c] < kn[c] && kt[c, at[c]] < next) next = kt[c, at[c]];
            if (float.IsPositiveInfinity(next)) break;
            for (var c = 0; c < C; c++)
                while (at[c] < kn[c] && kt[c, at[c]] <= next + 5e-5f) at[c]++;
            into.t[n] = next;
            for (var c = 0; c < C; c++) into.v[c, n] = Sample(c, next);
            n++;
        }
        into.Bake(table, turn, n);
    }

    // FrontRoomsHidePath's PCHIP on one channel's own keys.
    void Slopes(int c)
    {
        var n = kn[c];
        if (n <= 0) return;
        km[c, 0] = 0f;
        km[c, n - 1] = 0f;
        for (var i = 1; i < n - 1; i++)
        {
            var h0 = kt[c, i] - kt[c, i - 1];
            var h1 = kt[c, i + 1] - kt[c, i];
            var d0 = (kv[c, i] - kv[c, i - 1]) / h0;
            var d1 = (kv[c, i + 1] - kv[c, i]) / h1;
            if (d0 == 0f || d1 == 0f || (d0 > 0f) != (d1 > 0f)) { km[c, i] = 0f; continue; }
            var w1 = 2f * h1 + h0;
            var w2 = h1 + 2f * h0;
            km[c, i] = (w1 + w2) / (w1 / d0 + w2 / d1);
        }
    }

    float Sample(int c, float tau)
    {
        var n = kn[c];
        if (n <= 0) return 0f;
        if (n == 1 || tau <= kt[c, 0]) return kv[c, 0];
        if (tau >= kt[c, n - 1]) return kv[c, n - 1];
        var i = 0;
        while (i < n - 2 && tau > kt[c, i + 1]) i++;
        var h = kt[c, i + 1] - kt[c, i];
        var s = (tau - kt[c, i]) / h;
        var s2 = s * s;
        var s3 = s2 * s;
        return (2f * s3 - 3f * s2 + 1f) * kv[c, i] + (s3 - 2f * s2 + s) * h * km[c, i]
            + (-2f * s3 + 3f * s2) * kv[c, i + 1] + (s3 - s2) * h * km[c, i + 1];
    }
}

/// <summary>
/// The hide camera's tables (research 3.2-3.4 and 3.11; the numbers are the research's unless a comment says CHANGED; the desk's are
/// B, the standard crawl, Red 12-19, W/structures_assets/hide_cam/b_desk_spec.md). Columns: t, x, y, z, yaw, pitch, roll, fov, sw, hw.
/// Which kind of spot uses which (FrontRoomsHideCamera): a closet with a door ClosetIn (turned toward its moving door's hinge only: +1,
/// research +yaw, for a hinge at the room viewer's right) and ClosetOut; a storage corner the same tables with no door (either turn);
/// a desk DeskIn, then DeskInNear, at the turn of its hidden eye's side (D-B: the head at the open end), and DeskOut with the In move's
/// turn. The closet's tables are written straight down the middle of the way in. The steel wardrobe (H-A, 12-19) needs no keys of its own:
/// its stand point lies 0.2125 m to one side of the middle of its 0.425 m opening (a lesson closet's in front of it) and its hidden eye
/// 0.0375 m to the other, and sw and hw spread that over the steps (going in x -0.13 at the first, -0.02 at the door plane, 0 to 0.04
/// inside; coming out 0.01 at the door plane).
/// </summary>
public static class FrontRoomsHideCameraKeys
{
    /// <summary>The In tables end at the base's settle (FrontRooms3DGame.Hide.cs HideSettlePitch: 6 down, code + = down); the batch test
    /// checks the copy.</summary>
    public const float AssumedSettlePitch = 6f;

    static FrontRoomsHideKey K(float t, float x, float y, float z, float yaw, float pitch, float roll, float fov, float sw, float hw) =>
        new FrontRoomsHideKey(t, x, y, z, yaw, pitch, roll, fov, sw, hw);

    static FrontRoomsHideBeatAt B(float t, FrontRoomsHideCamBeat beat, float kickDeg = 0f, float kickSeconds = 0f, float dipMetres = 0f,
        float dipSeconds = 0f, bool doorKeyed = false) => new FrontRoomsHideBeatAt(t, beat, kickDeg, kickSeconds, dipMetres, dipSeconds, doorKeyed);

    /// <summary>Closet, going in (research 3.2): in, turn toward the hinge, the door shut in front; 1.30 counted as entered.</summary>
    public static readonly FrontRoomsHideTable ClosetIn = new FrontRoomsHideTable
    {
        name = "closet_in",
        entering = true,
        standDesign = new Vector3(0f, 1.62f, 1.00f),
        hideDesign = new Vector3(0f, .95f, -.40f),
        gate = 1.30f,
        doorGateT = .35f,
        doorGateOpen = .78f,
        keys = new[]
        {
            K(0.00f, 0.00f, 1.62f,  1.00f,   0f,   0f, 0f, 76f, 1.0f, 0.0f),   // E at the stand point
            K(0.10f, 0.00f, 1.60f,  0.96f,   3f,  -4f, 0f, 76f, 1.0f, 0.0f),   // anticipation: weight forward, the eye to the handle
            K(0.35f, 0.04f, 1.52f,  0.68f,   8f,  -6f, 1f, 76f, 0.8f, 0.0f),   // first step (the door gate holds here)
            K(0.60f, 0.04f, 1.32f,  0.05f,  40f, -10f, 2f, 76f, 0.3f, 0.0f),   // second step at the door plane, the head ducks, the turn starts
            K(0.85f, 0.00f, 1.15f, -0.30f, 120f,  -8f, 3f, 75f, 0.0f, 0.0f),   // turning inside, toward the hinge side
            K(1.05f, 0.00f, 1.00f, -0.40f, 180f,  -6f, 1f, 73f, 0.0f, 0.4f),   // facing out, squatting, the arm reaches. CHANGED pitch -4 -> -6
            K(1.30f, 0.00f, 0.92f, -0.42f, 180f,  -8f, 0f, 72f, 0.0f, 1.0f),   // counted as entered (latch key), 3 cm undershoot. CHANGED pitch -2 -> -8
            K(1.60f, 0.00f, 0.95f, -0.40f, 180f,  -6f, 0f, 71f, 0.0f, 1.0f),   // settled at Red's louvre eye. CHANGED pitch 0 -> -6 (the base's settle)
        },
        beats = new[]
        {
            B(.10f, FrontRoomsHideCamBeat.Anticipate), B(.35f, FrontRoomsHideCamBeat.Step), B(.60f, FrontRoomsHideCamBeat.Cross),
            B(.85f, FrontRoomsHideCamBeat.Turn), B(1.05f, FrontRoomsHideCamBeat.Reach),
            B(1.30f, FrontRoomsHideCamBeat.Latch, .3f, .15f, 0f, 0f, true), B(1.60f, FrontRoomsHideCamBeat.Settled),
        },
    };

    /// <summary>Closet, coming out (research 3.3, adapted to an eye close behind the shut door: it draws back while the door opens, and
    /// is never nearer to it than at rest); 0.70 gives the move input back.</summary>
    public static readonly FrontRoomsHideTable ClosetOut = new FrontRoomsHideTable
    {
        name = "closet_out",
        entering = false,
        standDesign = new Vector3(0f, 1.62f, 1.00f),
        hideDesign = new Vector3(0f, .95f, -.12f),
        gate = .70f,
        doorGateT = .40f,
        doorGateOpen = .75f,
        keys = new[]
        {
            K(0.00f, 0f, 0.950f, -0.12f, 180f,  0f, 0.0f, 71f, 0.0f, 1.0f),   // LEAVE
            K(0.12f, 0f, 0.920f, -0.14f, 180f, -3f, 0.0f, 71f, 0.0f, 1.0f),   // anticipation: the hand pushes, the head draws back. CHANGED
            K(0.40f, 0f, 1.020f, -0.02f, 180f, -2f, 1.0f, 72f, 0.0f, 0.5f),   // door open (the gate), the eye at the door plane. CHANGED
            K(0.70f, 0f, 1.500f,  0.45f, 180f,  2f, 1.5f, 74f, 0.5f, 0.0f),   // rising, stepping out: move input back
            K(0.85f, 0f, 1.635f,  0.90f, 180f,  0f, 0.0f, 76f, 1.0f, 0.0f),   // standing, 1.5 cm overshoot
            K(0.95f, 0f, 1.620f,  1.00f, 180f,  0f, 0.0f, 76f, 1.0f, 0.0f),   // settled = the stand eye
        },
        beats = new[]
        {
            B(.12f, FrontRoomsHideCamBeat.Push), B(.40f, FrontRoomsHideCamBeat.Clear), B(.70f, FrontRoomsHideCamBeat.Step),
            B(.85f, FrontRoomsHideCamBeat.Stand), B(.95f, FrontRoomsHideCamBeat.Settled),
        },
    };

    // ---------------------------------------------------------------- the desk, B ("standard crawl", Red 12-19), END POSE D-B (Red 12-19 18:37)
    // Written with the desk's open end at +x and the turn to the right; a D-B desk (its open end at the spot frame's -x) resolves them
    // with turn -1 (FrontRoomsHidePath.Resolve mirrors the design eyes with the turn). b_design/b_tables.py made these lines.
    static readonly FrontRoomsHideBeatAt[] DeskInBeats =
    {
        B(0.02f, FrontRoomsHideCamBeat.LookDown), B(0.70f, FrontRoomsHideCamBeat.Knee, 0.60f, 0.22f, 0.02f, 0.22f),
        B(0.88f, FrontRoomsHideCamBeat.Knee, 0.40f, 0.20f, 0.012f, 0.20f),
        B(1.02f, FrontRoomsHideCamBeat.Hand, 0.40f, 0.16f, 0.012f, 0.18f),
        B(1.08f, FrontRoomsHideCamBeat.Hand, 0.30f, 0.15f, 0.008f, 0.16f), B(1.20f, FrontRoomsHideCamBeat.Duck),
        B(1.40f, FrontRoomsHideCamBeat.Edge), B(1.62f, FrontRoomsHideCamBeat.Hand, 0.30f, 0.15f, 0.01f, 0.18f),
        B(1.85f, FrontRoomsHideCamBeat.Knee, 0.50f, 0.20f, 0.008f, 0.20f), B(1.92f, FrontRoomsHideCamBeat.Turn),
        B(2.41f, FrontRoomsHideCamBeat.Turn), B(2.90f, FrontRoomsHideCamBeat.Turn),
        B(3.30f, FrontRoomsHideCamBeat.KneesUp, 0.00f, 0.00f, 0.006f, 0.20f), B(3.44f, FrontRoomsHideCamBeat.Settled),
    };

    /// <summary>Desk, going in (B, the standard crawl): look down, one knee, the other, both hands, duck under the edge (1.40, the eye 5 cm
    /// inside the front edge, counted as entered), one push, the turn in three 60 deg segments, the legs in; D-B: lying along the knee,
    /// the head at the open end turned to the room.</summary>
    public static readonly FrontRoomsHideTable DeskIn = new FrontRoomsHideTable
    {
        name = "desk_in",
        entering = true,
        standDesign = new Vector3(0.00f, 1.65f, 0.75f),
        hideDesign = new Vector3(0.222f, 0.50f, -0.271f),
        gate = 1.40f,
        tailScale = 1f,
        keys = new[]
        {
            K(0.00f,    0.00f,   1.65f,    0.75f,   0.00f,  -5.00f,  0.00f, 76.00f,  1.00f,  0.00f),   // E: at the stand point (the walk is the base's own)
            K(0.16f,    0.00f,   1.65f,    0.75f,   0.00f, -24.00f,  0.00f, 76.00f, 0.689f,  0.00f),   // pitch -24 (key)
            K(0.34f,    0.00f,   1.65f,    0.75f,   0.00f, -24.00f,  0.00f, 76.00f,  0.25f,  0.00f),   // sw 0.25 (key)
            K(0.40f,    0.00f,   1.65f,    0.75f,   0.00f, -24.00f,  0.00f, 76.00f, 0.207f,  0.00f),   // pitch -24 (key)
            K(0.42f,    0.00f,   1.65f,    0.75f,   0.00f, -24.30f,  0.00f, 76.00f, 0.195f,  0.00f),   // roll 0 (key)
            K(0.46f,    0.00f,   1.65f,    0.75f,   0.00f, -26.00f,  0.52f, 76.00f, 0.172f,  0.00f),   // held through the look down (B0) and its hold; the first knee
            K(0.52f,  0.0053f, 1.5492f,  0.7331f,   0.00f, -28.00f,  1.85f, 76.00f, 0.143f,  0.00f),   // pitch -28 (key)
            K(0.54f,  0.0082f, 1.4938f,  0.7235f,   0.00f, -28.00f,  2.00f, 76.00f, 0.135f,  0.00f),   // roll 2 (key)
            K(0.57f,   0.012f,   1.42f,    0.71f,   0.00f, -28.00f,  1.69f, 76.00f, 0.123f,  0.00f),   // dropping onto the right knee
            K(0.66f,  0.0221f, 1.2266f,  0.6641f,   0.00f, -28.00f,  0.00f, 76.00f, 0.092f,  0.00f),   // roll 0 (key)
            K(0.70f,   0.024f,   1.17f,   0.655f,   0.00f, -28.00f,  0.00f, 76.00f,  0.08f,  0.00f),   // first knee down (Z done)
            K(0.73f,   0.024f,   1.15f,   0.655f,   0.00f, -28.00f,  0.00f, 76.00f, 0.071f,  0.00f),   // eye height settles last
            K(0.77f,   0.024f,   1.15f,   0.655f,   0.00f, -28.00f,  0.00f, 76.00f, 0.059f,  0.00f),   // pitch -28 (key)
            K(0.82f,   0.024f,   1.15f,   0.655f,   0.00f, -33.18f,  0.00f, 76.00f, 0.044f,  0.00f),   // stop (the weight on the right knee); the second knee
            K(0.83f,  0.0233f, 1.1479f,  0.6536f,   0.00f, -34.82f,  0.00f, 76.00f, 0.041f,  0.00f),   // roll 0 (key)
            K(0.88f,   0.012f,   1.10f,    0.62f,   0.00f, -40.00f, -1.85f, 76.00f, 0.028f,  0.00f),   // second knee down
            K(0.89f,   0.011f, 1.0871f,  0.6096f,   0.00f, -40.00f, -2.00f, 76.00f, 0.025f,  0.00f),   // roll -2 (key)
            K(0.97f,   0.006f,   0.93f,    0.46f,   0.00f, -40.00f,  0.00f, 76.00f, 0.009f,  0.00f),   // tipping forward
            K(1.07f,    0.00f,   0.75f,    0.27f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // both hands on the floor (Z done)
            K(1.10f,    0.00f,   0.73f,    0.27f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // on all fours, eye height settled
            K(1.15f,    0.00f,   0.73f,    0.27f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // pitch -40 (key)
            K(1.20f,    0.00f,   0.73f,    0.27f,   0.00f, -30.22f,  0.00f, 76.00f,  0.00f,  0.00f),   // stop (the hands' hold); the duck
            K(1.26f,    0.00f,  0.655f,    0.20f,   0.00f, -14.51f,  0.00f, 76.00f,  0.00f, 0.072f),   // the head goes down before it goes under
            K(1.27f,    0.00f, 0.6429f,   0.185f,   0.00f, -14.00f,  0.00f, 76.00f,  0.00f, 0.095f),   // pitch -14 (key)
            K(1.35f,    0.00f,  0.556f,   0.035f,   0.00f, -14.00f,  0.00f, 76.00f,  0.00f, 0.341f),   // under the edge
            K(1.40f,    0.00f,  0.537f,   -0.05f,   0.00f, -14.00f,  0.00f, 76.00f,  0.00f,  0.50f),   // OCCLUSION: the eye 5 cm inside the front edge (the gate)
            K(1.43f,    0.00f,  0.535f,   -0.05f,   0.00f, -14.00f,  0.00f, 75.98f,  0.00f, 0.607f),   // eye height settled under the apron
            K(1.47f,    0.00f,  0.535f,   -0.05f,   0.00f, -14.00f,  0.00f, 75.92f,  0.00f, 0.782f),   // pitch -14 (key)
            K(1.52f,    0.00f,  0.535f,   -0.05f,   0.00f, -12.00f,  0.00f, 75.78f,  0.00f, 0.962f),   // roll 0 (key)
            K(1.55f,    0.00f,  0.535f,   -0.05f,   0.00f, -10.42f,  0.63f, 75.68f,  0.00f,  1.00f),   // stop (a breath under the edge); the hand reaches
            K(1.57f,   0.002f,  0.534f, -0.0579f,   0.00f, -10.00f,  1.37f, 75.61f,  0.00f,  1.00f),   // pitch -10 (key)
            K(1.60f,   0.008f,  0.531f, -0.0821f,   0.00f, -10.00f,  2.00f, 75.50f,  0.00f,  1.00f),   // roll 2 (key)
            K(1.62f,    0.01f,   0.53f,   -0.09f,   0.00f, -10.00f,  1.78f, 75.43f,  0.00f,  1.00f),   // the right hand planted
            K(1.66f,    0.01f,   0.53f,   -0.09f,   0.00f, -10.00f,  0.59f, 75.28f,  0.00f,  1.00f),   // a beat on the hand
            K(1.68f,  0.0095f, 0.5303f, -0.0974f,   0.00f, -10.00f,  0.00f, 75.22f,  0.00f,  1.00f),   // roll 0 (key)
            K(1.76f,  0.0019f, 0.5354f, -0.2195f,   0.00f, -10.00f, -2.00f, 75.03f,  0.00f,  1.00f),   // roll -2 (key)
            K(1.80f, -0.0024f, 0.5383f, -0.2889f,   0.00f, -10.00f, -1.00f, 75.00f,  0.00f,  1.00f),   // FOV 75 (key)
            K(1.84f, -0.0049f, 0.5399f, -0.3281f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // roll 0 (key)
            K(1.85f,  -0.005f,   0.54f,   -0.33f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // the left knee brings the body in (the lurch; Z done)
            K(1.88f,    0.00f,  0.535f,   -0.33f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // eye height settled
            K(1.92f,    0.00f,  0.535f,   -0.33f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // yaw 0 (key)
            K(2.02f,    0.00f,  0.535f,   -0.33f,  15.56f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // stop; the eye follows the look into the turn (0.10 s behind it)
            K(2.22f,  0.0889f, 0.5313f,   -0.33f,  60.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // yaw 60 (key)
            K(2.31f,  0.1196f,   0.53f,   -0.33f,  60.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // FOV 75 (key)
            K(2.32f,    0.12f,   0.53f,   -0.33f,  60.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // segment 1: the head swings toward the open end (yaw 60)
            K(2.41f,    0.12f,   0.53f,   -0.33f,  60.00f, -10.00f,  0.00f, 74.77f,  0.00f,  1.00f),   // yaw 60 (key)
            K(2.51f,    0.12f,   0.53f,   -0.33f,  75.56f, -10.00f,  0.00f, 74.25f,  0.00f,  1.00f),   // stop; segment 2
            K(2.71f,  0.2311f, 0.5167f, -0.3189f, 120.00f, -10.00f,  0.00f, 73.50f,  0.00f,  1.00f),   // yaw 120, FOV 73.5 (key)
            K(2.81f,    0.27f,  0.512f,  -0.315f, 120.00f, -10.00f,  0.00f, 73.50f,  0.00f,  1.00f),   // segment 2: the body along the knee's width, the head at the open end (yaw 120)
            K(2.90f,    0.27f,  0.512f,  -0.315f, 120.00f, -10.00f,  0.00f, 73.50f,  0.00f,  1.00f),   // yaw 120, pitch -10 (key)
            K(3.00f,    0.27f,  0.512f,  -0.315f, 135.56f,  -8.96f,  0.00f, 73.50f,  0.00f,  1.00f),   // stop; segment 3, the legs come in
            K(3.20f,  0.2344f, 0.4883f, -0.2824f, 180.00f,  -6.00f,  0.00f, 72.75f,  0.00f,  1.00f),   // yaw 180, pitch -6 (key)
            K(3.30f,   0.222f,   0.48f,  -0.271f, 180.00f,  -6.00f,  0.00f, 72.23f,  0.00f,  1.00f),   // segment 3: the head to the room (yaw 180), 2 cm under the D-B eye (Z done)
            K(3.40f,   0.222f,  0.496f,  -0.271f, 180.00f,  -6.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // FOV 72 (key)
            K(3.44f,   0.222f,   0.50f,  -0.271f, 180.00f,  -6.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // settled: the hidden eye (D-B)
        },
        beats = DeskInBeats,
    };

    /// <summary>Desk, going in past a chair between the stand point and the knee: the step in at standing height while the look goes
    /// down, the knees 0.09 m nearer the edge, then DeskIn from 1.34 on.</summary>
    public static readonly FrontRoomsHideTable DeskInNear = new FrontRoomsHideTable
    {
        name = "desk_in_near",
        entering = true,
        standDesign = new Vector3(0.00f, 1.65f, 0.75f),
        hideDesign = new Vector3(0.222f, 0.50f, -0.271f),
        gate = 1.40f,
        tailScale = 1f,
        keys = new[]
        {
            K(0.00f,    0.00f,   1.65f,    0.75f,   0.00f,  -5.00f,  0.00f, 76.00f,  1.00f,  0.00f),   // E: at the stand point (the walk is the base's own)
            K(0.16f,    0.00f,   1.65f,    0.74f,   0.00f, -24.00f,  0.00f, 76.00f, 0.705f,  0.00f),   // pitch -24 (key)
            K(0.40f,    0.00f,   1.65f,  0.6951f,   0.00f, -24.00f,  0.00f, 76.00f,  0.10f,  0.00f),   // pitch -24, sw 0.1 (key)
            K(0.42f,    0.00f,   1.65f,  0.6902f,   0.00f, -24.30f,  0.00f, 76.00f, 0.089f,  0.00f),   // roll 0 (key)
            K(0.46f,    0.00f,   1.65f,    0.68f,   0.00f, -26.00f,  0.52f, 76.00f, 0.068f,  0.00f),   // stepped in at standing height, past a chair (sw 0.1)
            K(0.52f,  0.0053f, 1.5492f,  0.6527f,   0.00f, -28.00f,  1.85f, 76.00f, 0.041f,  0.00f),   // pitch -28 (key)
            K(0.54f,  0.0082f, 1.4938f,  0.6411f,   0.00f, -28.00f,  2.00f, 76.00f, 0.033f,  0.00f),   // roll 2 (key)
            K(0.57f,   0.012f,   1.42f,   0.625f,   0.00f, -28.00f,  1.69f, 76.00f, 0.022f,  0.00f),   // dropping onto the right knee
            K(0.66f,  0.0221f, 1.2266f,  0.5745f,   0.00f, -28.00f,  0.00f, 76.00f, 0.002f,  0.00f),   // roll 0 (key)
            K(0.70f,   0.024f,   1.17f,   0.565f,   0.00f, -28.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // first knee down, 0.09 m nearer the edge (Z done; sw 0 from here)
            K(0.73f,   0.024f,   1.15f,   0.565f,   0.00f, -28.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // eye height settles last
            K(0.77f,   0.024f,   1.15f,   0.565f,   0.00f, -28.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // pitch -28 (key)
            K(0.82f,   0.024f,   1.15f,   0.565f,   0.00f, -33.18f,  0.00f, 76.00f,  0.00f,  0.00f),   // stop (the weight on the right knee); the second knee
            K(0.83f,  0.0233f, 1.1479f,  0.5636f,   0.00f, -34.82f,  0.00f, 76.00f,  0.00f,  0.00f),   // roll 0 (key)
            K(0.88f,   0.012f,   1.10f,    0.53f,   0.00f, -40.00f, -1.85f, 76.00f,  0.00f,  0.00f),   // second knee down
            K(0.89f,   0.011f, 1.0871f,  0.5201f,   0.00f, -40.00f, -2.00f, 76.00f,  0.00f,  0.00f),   // roll -2 (key)
            K(0.97f,   0.006f,   0.93f,    0.39f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // tipping forward
            K(1.07f,    0.00f,   0.75f,    0.25f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // both hands on the floor (Z done)
            K(1.10f,    0.00f,   0.73f,    0.25f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // on all fours, eye height settled
            K(1.15f,    0.00f,   0.73f,    0.25f,   0.00f, -40.00f,  0.00f, 76.00f,  0.00f,  0.00f),   // pitch -40 (key)
            K(1.20f,    0.00f,   0.73f,    0.25f,   0.00f, -30.22f,  0.00f, 76.00f,  0.00f,  0.00f),   // stop (the hands' hold); the duck
            K(1.26f,    0.00f,  0.655f,   0.185f,   0.00f, -14.51f,  0.00f, 76.00f,  0.00f, 0.072f),   // the head goes down before it goes under
            K(1.27f,    0.00f, 0.6429f,  0.1713f,   0.00f, -14.00f,  0.00f, 76.00f,  0.00f, 0.095f),   // pitch -14 (key)
            K(1.35f,    0.00f,  0.556f,   0.035f,   0.00f, -14.00f,  0.00f, 76.00f,  0.00f, 0.341f),   // under the edge
            K(1.40f,    0.00f,  0.537f,   -0.05f,   0.00f, -14.00f,  0.00f, 76.00f,  0.00f,  0.50f),   // OCCLUSION: the eye 5 cm inside the front edge (the gate)
            K(1.43f,    0.00f,  0.535f,   -0.05f,   0.00f, -14.00f,  0.00f, 75.98f,  0.00f, 0.607f),   // eye height settled under the apron
            K(1.47f,    0.00f,  0.535f,   -0.05f,   0.00f, -14.00f,  0.00f, 75.92f,  0.00f, 0.782f),   // pitch -14 (key)
            K(1.52f,    0.00f,  0.535f,   -0.05f,   0.00f, -12.00f,  0.00f, 75.78f,  0.00f, 0.962f),   // roll 0 (key)
            K(1.55f,    0.00f,  0.535f,   -0.05f,   0.00f, -10.42f,  0.63f, 75.68f,  0.00f,  1.00f),   // stop (a breath under the edge); the hand reaches
            K(1.57f,   0.002f,  0.534f, -0.0579f,   0.00f, -10.00f,  1.37f, 75.61f,  0.00f,  1.00f),   // pitch -10 (key)
            K(1.60f,   0.008f,  0.531f, -0.0821f,   0.00f, -10.00f,  2.00f, 75.50f,  0.00f,  1.00f),   // roll 2 (key)
            K(1.62f,    0.01f,   0.53f,   -0.09f,   0.00f, -10.00f,  1.78f, 75.43f,  0.00f,  1.00f),   // the right hand planted
            K(1.66f,    0.01f,   0.53f,   -0.09f,   0.00f, -10.00f,  0.59f, 75.28f,  0.00f,  1.00f),   // a beat on the hand
            K(1.68f,  0.0095f, 0.5303f, -0.0974f,   0.00f, -10.00f,  0.00f, 75.22f,  0.00f,  1.00f),   // roll 0 (key)
            K(1.76f,  0.0019f, 0.5354f, -0.2195f,   0.00f, -10.00f, -2.00f, 75.03f,  0.00f,  1.00f),   // roll -2 (key)
            K(1.80f, -0.0024f, 0.5383f, -0.2889f,   0.00f, -10.00f, -1.00f, 75.00f,  0.00f,  1.00f),   // FOV 75 (key)
            K(1.84f, -0.0049f, 0.5399f, -0.3281f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // roll 0 (key)
            K(1.85f,  -0.005f,   0.54f,   -0.33f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // the left knee brings the body in (the lurch; Z done)
            K(1.88f,    0.00f,  0.535f,   -0.33f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // eye height settled
            K(1.92f,    0.00f,  0.535f,   -0.33f,   0.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // yaw 0 (key)
            K(2.02f,    0.00f,  0.535f,   -0.33f,  15.56f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // stop; the eye follows the look into the turn (0.10 s behind it)
            K(2.22f,  0.0889f, 0.5313f,   -0.33f,  60.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // yaw 60 (key)
            K(2.31f,  0.1196f,   0.53f,   -0.33f,  60.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // FOV 75 (key)
            K(2.32f,    0.12f,   0.53f,   -0.33f,  60.00f, -10.00f,  0.00f, 75.00f,  0.00f,  1.00f),   // segment 1: the head swings toward the open end (yaw 60)
            K(2.41f,    0.12f,   0.53f,   -0.33f,  60.00f, -10.00f,  0.00f, 74.77f,  0.00f,  1.00f),   // yaw 60 (key)
            K(2.51f,    0.12f,   0.53f,   -0.33f,  75.56f, -10.00f,  0.00f, 74.25f,  0.00f,  1.00f),   // stop; segment 2
            K(2.71f,  0.2311f, 0.5167f, -0.3189f, 120.00f, -10.00f,  0.00f, 73.50f,  0.00f,  1.00f),   // yaw 120, FOV 73.5 (key)
            K(2.81f,    0.27f,  0.512f,  -0.315f, 120.00f, -10.00f,  0.00f, 73.50f,  0.00f,  1.00f),   // segment 2: the body along the knee's width, the head at the open end (yaw 120)
            K(2.90f,    0.27f,  0.512f,  -0.315f, 120.00f, -10.00f,  0.00f, 73.50f,  0.00f,  1.00f),   // yaw 120, pitch -10 (key)
            K(3.00f,    0.27f,  0.512f,  -0.315f, 135.56f,  -8.96f,  0.00f, 73.50f,  0.00f,  1.00f),   // stop; segment 3, the legs come in
            K(3.20f,  0.2344f, 0.4883f, -0.2824f, 180.00f,  -6.00f,  0.00f, 72.75f,  0.00f,  1.00f),   // yaw 180, pitch -6 (key)
            K(3.30f,   0.222f,   0.48f,  -0.271f, 180.00f,  -6.00f,  0.00f, 72.23f,  0.00f,  1.00f),   // segment 3: the head to the room (yaw 180), 2 cm under the D-B eye (Z done)
            K(3.40f,   0.222f,  0.496f,  -0.271f, 180.00f,  -6.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // FOV 72 (key)
            K(3.44f,   0.222f,   0.50f,  -0.271f, 180.00f,  -6.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // settled: the hidden eye (D-B)
        },
        beats = DeskInBeats,
    };

    /// <summary>Desk, coming out (B, careful) from D-B: look out, head and shoulders out from the open-end side, a hand on the floor,
    /// one push, a hand on the desk edge, stand; 0.85 gives the move input back, the rest of the rise plays after it.</summary>
    public static readonly FrontRoomsHideTable DeskOut = new FrontRoomsHideTable
    {
        name = "desk_out",
        entering = false,
        standDesign = new Vector3(0.00f, 1.65f, 0.75f),
        hideDesign = new Vector3(0.222f, 0.50f, -0.271f),
        gate = 0.85f,
        tailScale = 1f,
        keys = new[]
        {
            K(0.00f,   0.222f,   0.50f,  -0.271f, 180.00f,   0.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // LEAVE (the D-B eye)
            K(0.06f,   0.222f,   0.50f,  -0.271f, 180.00f,   0.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // a breath
            K(0.18f,   0.215f,   0.49f,   -0.24f, 180.00f,   0.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // look out: the head forward and down to the edge's shadow (Z done)
            K(0.21f,   0.215f,  0.488f,   -0.24f, 180.00f,   0.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // eye height settled
            K(0.24f,   0.215f,  0.488f,   -0.24f, 180.00f,   0.00f,  0.00f, 72.00f,  0.00f,  1.00f),   // pitch 0 (key)
            K(0.30f,   0.215f,  0.488f,   -0.24f, 180.00f,  -7.59f,  0.00f, 72.00f,  0.00f,  1.00f),   // stop (listening); head and shoulders out
            K(0.32f,  0.2134f, 0.4891f, -0.2302f, 180.00f,  -9.00f,  0.00f, 72.01f,  0.00f, 0.964f),   // pitch -9 (key)
            K(0.40f,    0.19f,  0.505f,   -0.10f, 180.00f,  -9.00f,  0.00f, 72.18f,  0.00f,  0.50f),   // half way out, low under the apron
            K(0.42f,  0.1819f, 0.5102f, -0.0642f, 180.00f,  -9.00f,  0.00f, 72.25f,  0.00f, 0.384f),   // roll 0 (key)
            K(0.47f,  0.1567f, 0.5259f,  0.0348f, 180.00f,  -9.00f,  0.50f, 72.47f,  0.00f, 0.077f),   // roll 0.5 (key)
            K(0.50f,    0.15f,   0.53f,    0.06f, 180.00f,  -9.00f,  0.25f, 72.62f,  0.00f,  0.00f),   // out: the edge leaves the frame; the hand on the floor (Z done)
            K(0.53f,    0.15f,  0.528f,    0.06f, 180.00f,  -9.00f,  0.00f, 72.78f,  0.00f,  0.00f),   // eye height settled
            K(0.60f,    0.15f,  0.528f,    0.06f, 180.00f,  -9.00f,  0.00f, 73.17f,  0.00f,  0.00f),   // pitch -9 (key)
            K(0.65f,    0.15f,  0.528f,    0.06f, 180.00f,  -6.00f,  0.00f, 73.43f,  0.00f,  0.00f),   // stop (the hand's hold); the push
            K(0.70f,  0.1375f, 0.5773f,  0.0959f, 180.00f,  -3.00f,  0.00f, 73.67f,  0.00f,  0.00f),   // pitch -3 (key)
            K(0.84f,  0.0706f, 0.8762f,  0.2883f, 180.00f,  -3.00f,  0.00f, 74.00f,  0.00f,  0.00f),   // FOV 74 (key)
            K(0.85f,    0.07f,  0.885f,    0.29f, 180.00f,  -3.00f,  0.00f, 74.00f,  0.00f,  0.00f),   // pushed up to kneeling (Z done): the move input back here (the gate)
            K(0.88f,    0.07f,   0.90f,    0.29f, 180.00f,  -3.00f,  0.00f, 74.00f,  0.00f,  0.00f),   // eye height settled
            K(0.94f,    0.07f,   0.90f,    0.29f, 180.00f,  -3.00f,  0.00f, 74.00f,  0.00f,  0.00f),   // pitch -3 (key)
            K(0.98f,    0.07f,   0.90f,    0.29f, 180.00f,  -2.90f,  0.00f, 74.00f,  0.00f,  0.00f),   // stop; the hand on the desk edge, the stand
            K(1.04f,  0.0683f, 0.9189f,  0.3014f, 180.00f,  -2.43f, -0.50f, 74.04f,  0.01f,  0.00f),   // roll -0.5 (key)
            K(1.12f,  0.0614f, 0.9938f,  0.3464f, 180.00f,  -1.43f,  0.00f, 74.18f, 0.047f,  0.00f),   // roll 0 (key)
            K(1.20f,  0.0509f,  1.109f,  0.4157f, 180.00f,  -0.30f,  0.00f, 74.41f,  0.10f,  0.00f),   // sw 0.1 (key)
            K(1.36f,  0.0253f, 1.3888f,  0.5839f, 180.00f,   1.00f,  0.00f, 75.00f, 0.435f,  0.00f),   // pitch 1 (key)
            K(1.56f,  0.0017f, 1.6461f,  0.7386f, 180.00f,   0.00f,  0.00f, 75.72f, 0.955f,  0.00f),   // pitch 0 (key)
            K(1.62f,    0.00f,  1.665f,    0.75f, 180.00f,   0.00f,  0.00f, 75.87f,  1.00f,  0.00f),   // standing, 1.5 cm overshoot
            K(1.74f,    0.00f,   1.65f,    0.75f, 180.00f,   0.00f,  0.00f, 76.00f,  1.00f,  0.00f),   // settled = the stand eye
        },
        beats = new[]
        {
            B(0.02f, FrontRoomsHideCamBeat.Anticipate), B(0.46f, FrontRoomsHideCamBeat.Clear),
            B(0.50f, FrontRoomsHideCamBeat.Hand, 0.30f, 0.15f, 0.01f, 0.18f), B(0.65f, FrontRoomsHideCamBeat.Push),
            B(0.98f, FrontRoomsHideCamBeat.Grip, 0.30f, 0.15f), B(1.62f, FrontRoomsHideCamBeat.Stand),
            B(1.74f, FrontRoomsHideCamBeat.Settled),
        },
    };
}
