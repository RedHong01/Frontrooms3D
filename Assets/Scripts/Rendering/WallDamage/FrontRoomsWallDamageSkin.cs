using System.Collections.Generic;
using System.Runtime.InteropServices;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The walls of one room with the paper or the paint off (FrontRoomsWallDamageAreas), as one mesh a chunk: worked out on a worker thread from the
/// shell's own wall triangles, so openings, corners and the bead's rounds fit by themselves.
/// - The paper comes off by the roll: cut at its seams. Neighbours tend to go together, in stretches of two to four rolls. A roll that came off
///   last may have torn: its lower part still sticks to the wall, or its upper part, with a ragged line between. The next time that is gone too.
/// - What makes it paper and not a painted stripe (detail, not on phones): along the seams and the torn lines the paper that stayed has let go a
///   little and curls off the wall, its back showing; here and there a scrap of it still sticks to the board.
/// - Every roll has one fixed number, from the map's seed and its place on the map: bare when the number is under the level's share. So a higher
///   level keeps all that was bare, and a chunk that comes back looks as it did.
/// - The office's paint does not come by the roll: it flakes in ragged patches, large ones with small ones round them (a fixed field over each wall,
///   bare where it is under the level's share), and the film along their edges stands off in chips.
/// Three submeshes: the bare board, the paper's face (the print runs on: UV0 is the wall shader's planar metres), the paper's back.
/// No Unity object is touched here.
/// </summary>
public sealed class FrontRoomsWallDamageSkin
{
    /// <summary>Wall triangles of a chunk: a shell renderer's mesh, or (phones, where those cannot be read) the chunk's collision.</summary>
    public sealed class Shell
    {
        public readonly List<Vector3> vertices = new List<Vector3>(), normals = new List<Vector3>();
        public readonly List<int> triangles = new List<int>();
        public Matrix4x4 toWorld;
    }

    /// <summary>A stretch of wall that has, or had, its own broken paper (FrontRoomsWallDamage).</summary>
    public struct Stretch
    {
        public Vector3 origin, along, normal;
        public float half;
    }

    struct P { public float u, v, w; }          // along the wall, up, out of it: world metres

    struct Roll
    {
        public int kind;                        // 0 papered, 1 bare, 2 bare above the torn line, 3 bare below it
        public float line, slope, middle;
        public int seed;
    }

    sealed class Piece { public float u0 = float.MaxValue, u1 = float.MinValue, v0 = float.MaxValue, v1 = float.MinValue, w0 = float.MaxValue, w = float.MinValue, area; public int facing, seed; }

    // What it is given.
    public readonly List<Shell> shells = new List<Shell>();
    public int used;
    public readonly Dictionary<GridCoord, float> ceilings = new Dictionary<GridCoord, float>();      // the room's cells, with the world height of their ceiling
    public readonly List<Stretch> keep = new List<Stretch>();
    /// <summary>Stretches whose broken paper has gone (the pool took it for another wall): what was bare there stays bare, all of it.</summary>
    public readonly List<Stretch> bared = new List<Stretch>();
    /// <summary>Things that hang on the walls (outlet plates, a lost player's sheet): the middle, and how far round it no loose edge may stand (m).</summary>
    public readonly List<(Vector3 at, float clear)> clear = new List<(Vector3, float)>();
    /// <summary>The cells on both sides of a door or a window: the wall's thickness there is lined with wood, not paper.</summary>
    public readonly HashSet<(GridCoord, GridCoord)> lined = new HashSet<(GridCoord, GridCoord)>();
    public Matrix4x4 toMap = Matrix4x4.identity;
    public float roll = .75f, seam, floorY, top, before, share;
    public int seed, scraps;
    public bool detail;
    /// <summary>The office: its paint, in patches.</summary>
    public bool paint;
    /// <summary>The shells are a chunk's collision: its boxes stand for floors and ceilings too.</summary>
    public bool solid;

    // What it makes.
    public readonly List<Vector3> vertices = new List<Vector3>(), faces = new List<Vector3>();
    public readonly List<Vector4> tangents = new List<Vector4>();
    public readonly List<Vector2> uvs = new List<Vector2>();
    public readonly List<int>[] triangles = { new List<int>(), new List<int>(), new List<int>() };
    /// <summary>A point in front of every stretch that is bare now: none may be in the picture when it is shown.</summary>
    public readonly List<Vector3> spots = new List<Vector3>();
    public Bounds bounds;

    /// <summary>A point of the finished mesh as the graphics card takes it: 28 bytes.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct Vert
    {
        public Vector3 position;
        public sbyte nx, ny, nz, nw, tx, ty, tz, tw;
        public Vector2 uv;
    }

    public static readonly VertexAttributeDescriptor[] Layout =
    {
        new VertexAttributeDescriptor(VertexAttribute.Position, VertexAttributeFormat.Float32, 3),
        new VertexAttributeDescriptor(VertexAttribute.Normal, VertexAttributeFormat.SNorm8, 4),
        new VertexAttributeDescriptor(VertexAttribute.Tangent, VertexAttributeFormat.SNorm8, 4),
        new VertexAttributeDescriptor(VertexAttribute.TexCoord0, VertexAttributeFormat.Float32, 2),
    };

    /// <summary>The finished mesh: its points, its indices (16 bit while they fit), where each submesh's begin.</summary>
    public Vert[] points = new Vert[0];
    public ushort[] index16 = new ushort[0];
    public uint[] index32 = new uint[0];
    public readonly int[] from = new int[4];
    public bool Wide => vertices.Count > 65535;

    void Pack()
    {
        var n = vertices.Count;
        if (points.Length < n) points = new Vert[n + n / 4];
        for (var i = 0; i < n; i++)
        {
            Vector3 a = faces[i];
            var t = tangents[i];
            points[i] = new Vert { position = vertices[i], nx = Small(a.x), ny = Small(a.y), nz = Small(a.z), tx = Small(t.x), ty = Small(t.y), tz = Small(t.z), tw = Small(t.w), uv = uvs[i] };
        }
        from[0] = 0;
        for (var s = 0; s < 3; s++) from[s + 1] = from[s] + triangles[s].Count;
        if (Wide && index32.Length < from[3]) index32 = new uint[from[3] + from[3] / 4];
        if (!Wide && index16.Length < from[3]) index16 = new ushort[from[3] + from[3] / 4];
        for (var s = 0; s < 3; s++)
            for (var i = 0; i < triangles[s].Count; i++)
                if (Wide) index32[from[s] + i] = (uint)triangles[s][i];
                else index16[from[s] + i] = (ushort)triangles[s][i];
    }

    static sbyte Small(float x) => (sbyte)Mathf.RoundToInt(Mathf.Clamp(x, -1f, 1f) * 127f);

    const float Lift = .0005f, LooseLift = .001f, Slice = .03f, Step = .08f, Thick = .35f;
    static readonly Vector3[] Out = { Vector3.right, Vector3.left, Vector3.forward, Vector3.back };

    readonly List<P> poly = new List<P>(), cut = new List<P>(), slice = new List<P>();
    readonly Dictionary<(int, int, int), Piece> pieces = new Dictionary<(int, int, int), Piece>();
    readonly int[] shift = new int[4];
    readonly float[] start = new float[4];
    float[] left = new float[0], right = new float[0];
    readonly P[] cross = new P[4];
    readonly bool[] leaves = new bool[4];
    Vector3 n, along;
    int facing;

    public void Cut()
    {
        vertices.Clear(); faces.Clear(); tangents.Clear(); uvs.Clear(); spots.Clear(); pieces.Clear();
        foreach (var t in triangles) t.Clear();
        // a roll's number belongs to its place on the map, not in the world (the map's root may have been moved, by whole cells)
        var zero = toMap.MultiplyPoint3x4(Vector3.zero);
        for (var f = 0; f < 4; f++)
        {
            start[f] = Vector3.Dot(zero, Vector3.Cross(Vector3.up, Out[f]));
            shift[f] = Mathf.RoundToInt(start[f] / roll);
        }
        for (var s = 0; s < used; s++)
        {
            var shell = shells[s];
            var t = shell.triangles;
            for (var i = 0; i + 2 < t.Count; i += 3)
            {
                Vector3 a = shell.toWorld.MultiplyPoint3x4(shell.vertices[t[i]]), b = shell.toWorld.MultiplyPoint3x4(shell.vertices[t[i + 1]]), c = shell.toWorld.MultiplyPoint3x4(shell.vertices[t[i + 2]]);
                var flat = Vector3.Cross(b - a, c - a);
                if (flat.sqrMagnitude < 1e-12f) continue;
                // each half of a corner's round carries its own face's normal, and that face's print
                var face = shell.normals.Count > 0 ? shell.toWorld.MultiplyVector(shell.normals[t[i]]) : flat.normalized;
                if (Mathf.Abs(face.y) > .5f)
                {
                    if (face.y < 0f && share >= 1f && (!solid || a.y > floorY + 1f && a.y < top - .1f)) Below(a, b, c);
                    continue;
                }
                // the side of a floor's or a ceiling's slab is no wall
                if (solid && (Mathf.Max(a.y, Mathf.Max(b.y, c.y)) < floorY + .02f || Mathf.Min(a.y, Mathf.Min(b.y, c.y)) > top - .02f)) continue;
                facing = Mathf.Abs(face.x) > Mathf.Abs(face.z) ? (face.x > 0f ? 0 : 1) : (face.z > 0f ? 2 : 3);
                n = Out[facing];
                along = Vector3.Cross(Vector3.up, n);
                if (!paint) Wall(At(a), At(b), At(c));
                else if (i + 5 < t.Count && t[i + 3] == t[i] && (t[i + 4] == t[i + 2] || t[i + 5] == t[i + 1])          // two triangles of one face
                    && Patches(At(a), At(b), At(c), At(shell.toWorld.MultiplyPoint3x4(shell.vertices[t[i + 4] == t[i + 2] ? t[i + 5] : t[i + 4]])))) i += 3;
                else Patch(At(a), At(b), At(c));
            }
        }
        if (detail && scraps > 0) foreach (var p in pieces) Scraps(p.Value);
        if (vertices.Count == 0) return;
        Vector3 min = vertices[0], max = min;
        foreach (var v in vertices) { min = Vector3.Min(min, v); max = Vector3.Max(max, v); }
        bounds = new Bounds((min + max) * .5f, max - min);
        Pack();
    }

    P At(Vector3 p) => new P { u = Vector3.Dot(p, along), v = p.y, w = Vector3.Dot(p, n) };

    Vector3 World(float u, float v, float w) => along * u + Vector3.up * v + n * w;

    // One triangle of a wall, roll by roll.
    void Wall(P a, P b, P c)
    {
        float u0 = Mathf.Min(a.u, Mathf.Min(b.u, c.u)), u1 = Mathf.Max(a.u, Mathf.Max(b.u, c.u));
        if (u1 - u0 < 1e-4f || u1 - u0 < Thick && Lined(.5f * (u0 + u1), a.w)) return;
        if (u1 - u0 < Thick)
        {
            // a jamb between two rooms: each half is its own room's
            var line = Line(.5f * (u0 + u1));
            if (line > u0 + .002f && line < u1 - .002f)
            {
                Rolls(a, b, c, u0, line);
                Rolls(a, b, c, line, u1);
                return;
            }
        }
        edgeU0 = u0; edgeU1 = u1;
        edgeV0 = Mathf.Min(a.v, Mathf.Min(b.v, c.v)); edgeV1 = Mathf.Max(a.v, Mathf.Max(b.v, c.v));
        Rolls(a, b, c, u0, u1);
    }

    // The border between two cells that is nearest to this place along the wall.
    float Line(float u) => Mathf.Round((u + start[facing]) / MapGrid.CellSize) * MapGrid.CellSize - start[facing];

    void Rolls(P a, P b, P c, float u0, float u1)
    {
        int k0 = Mathf.FloorToInt((u0 - seam) / roll + 1e-4f), k1 = Mathf.FloorToInt((u1 - seam) / roll - 1e-4f);
        for (var k = k0; k <= k1; k++)
        {
            poly.Clear();
            poly.Add(a); poly.Add(b); poly.Add(c);
            ClipU(poly, cut, Mathf.Max(u0, seam + k * roll), 1f);
            ClipU(cut, poly, Mathf.Min(u1, seam + (k + 1) * roll), -1f);
            if (poly.Count < 3) continue;
            float cu = 0f, cw = 0f, low = float.MaxValue, high = float.MinValue;
            foreach (var p in poly) { cu += p.u; cw += p.w; low = Mathf.Min(low, p.v); high = Mathf.Max(high, p.v); }
            cu /= poly.Count; cw /= poly.Count;
            if (!Room(cu, cw, out var across, out var ceiling)) continue;
            if (share < 1f && Held(cu, cw) >= 1.2f) continue;            // the recording there draws only what moves: the rest is this wall's paper
            var r = Of(k, across, ceiling, cw);
            if (r.kind == 0) continue;
            if (high - low > .3f && u1 - u0 > .05f) spots.Add(World(cu, Mathf.Clamp(floorY + 1.3f, low + .05f, high - .05f), cw + .15f));
            if (r.kind == 1)
            {
                Flat(poly);
                Count(k, across, r);
            }
            else Torn(r, a, b, c, u0, u1);
        }
        if (!detail) return;
        for (var k = k0 + 1; k <= k1; k++) Seam(seam + k * roll, k, a, b, c, u0, u1);
    }

    // The side of an opening with a door or a window in it: a narrow face that looks along the wall.
    bool Lined(float u, float w)
    {
        if (lined.Count == 0 || Mathf.Abs(u - Line(u)) > .05f) return false;
        GridCoord a = FrontRoomsMapWorld.CellAt(toMap.MultiplyPoint3x4(World(u + .6f, 0f, w + .1f))), b = FrontRoomsMapWorld.CellAt(toMap.MultiplyPoint3x4(World(u - .6f, 0f, w + .1f)));
        return lined.Contains((a, b)) || lined.Contains((b, a));
    }

    // What looks down (the soffit of an arch, a bulkhead's underside): bare with the last paper, as one flat piece.
    void Below(Vector3 a, Vector3 b, Vector3 c)
    {
        // an arch's is as deep as the wall and lies across the line between two rooms: each half is its own room's
        Vector3 low = Vector3.Min(a, Vector3.Min(b, c)), high = Vector3.Max(a, Vector3.Max(b, c)), zero = toMap.MultiplyPoint3x4(Vector3.zero);
        for (var k = 0; k < 2; k++)
        {
            var x = k == 0;
            float from = x ? low.x : low.z, to = x ? high.x : high.z, shift = x ? zero.x : zero.z;
            var line = Mathf.Round((.5f * (from + to) + shift) / MapGrid.CellSize) * MapGrid.CellSize - shift;
            if (to - from > Thick || line < from + .002f || line > to - .002f) continue;
            for (var side = -1f; side < 2f; side += 2f)
            {
                Down(a, b, c);
                Half(x, line, side);
                Below();
            }
            return;
        }
        Down(a, b, c);
        Below();
    }

    readonly List<P> under = new List<P>(), half = new List<P>();       // u and w stand for x and z here

    void Down(Vector3 a, Vector3 b, Vector3 c)
    {
        under.Clear();
        under.Add(new P { u = a.x, v = a.y, w = a.z }); under.Add(new P { u = b.x, v = b.y, w = b.z }); under.Add(new P { u = c.x, v = c.y, w = c.z });
    }

    void Half(bool x, float line, float side)
    {
        half.Clear();
        for (var i = 0; i < under.Count; i++)
        {
            P p = under[i], q = under[(i + 1) % under.Count];
            float dp = ((x ? p.u : p.w) - line) * side, dq = ((x ? q.u : q.w) - line) * side;
            if (dp >= 0f) half.Add(p);
            if (dp > 0f && dq < 0f || dp < 0f && dq > 0f) half.Add(Mix(p, q, dp / (dp - dq)));
        }
        under.Clear();
        under.AddRange(half);
    }

    void Below()
    {
        if (under.Count < 3) return;
        var m = Vector3.zero;
        foreach (var p in under) m += new Vector3(p.u, p.v, p.w) / under.Count;
        if (!ceilings.ContainsKey(FrontRoomsMapWorld.CellAt(toMap.MultiplyPoint3x4(m)))) return;
        // the head of a door or a window is lined with wood
        for (var k = 0; k < 2 && lined.Count > 0; k++)
        {
            var across = k == 0 ? Vector3.right : Vector3.forward;
            GridCoord p = FrontRoomsMapWorld.CellAt(toMap.MultiplyPoint3x4(m + across * .6f)), q = FrontRoomsMapWorld.CellAt(toMap.MultiplyPoint3x4(m - across * .6f));
            if (lined.Contains((p, q)) || lined.Contains((q, p))) return;
        }
        var first = vertices.Count;
        foreach (var p in under) Vertex(new Vector3(p.u, p.v - Lift, p.w), Vector3.down, Vector3.right, 1f, new Vector2(p.u, p.w));
        for (var k = 1; k + 1 < under.Count; k++) Triangle(0, first, first + k, first + k + 1);
    }

    // The cell this stretch of wall faces, when it is one of the room's.
    bool Room(float u, float w, out int across, out float top)
    {
        var cell = FrontRoomsMapWorld.CellAt(toMap.MultiplyPoint3x4(World(u, 0f, w + .3f)));
        across = facing < 2 ? cell.x : cell.y;
        return ceilings.TryGetValue(cell, out top);
    }

    // ---------- paint: patches ----------

    const float Fine = .075f, Coarse = .12f, Ends = .1f;
    float edgeU0, edgeU1, edgeV0, edgeV1;       // the rectangle being worked on

    // How early the paint goes at this place, 0 first .. 1 last, spread even: large patches, their ragged edges, crumbs.
    float Field(float u, float v, int across)
    {
        float m = u + start[facing];
        var s = Seed(across, facing, 5);
        var x = .52f * Wave(m / .95f, v / .80f, s) + .31f * Wave(m / .34f, v / .30f, s + 1) + .17f * Wave(m / .13f, v / .12f, s + 2);
        return 1f / (1f + Mathf.Exp(-14.3f * (x - .5f)));
    }

    // How far inside a stretch that was broken this place is (m; 0: outside).
    float Bared(float u, float w)
    {
        var deep = 0f;
        foreach (var k in bared)
        {
            if (Vector3.Dot(k.normal, n) < .9f) continue;
            var d = World(u, k.origin.y, w) - k.origin;
            if (Mathf.Abs(Vector3.Dot(d, k.normal)) < .1f) deep = Mathf.Max(deep, k.half - Mathf.Abs(Vector3.Dot(d, k.along)));
        }
        return deep;
    }

    // Round a wall that has its own broken paint the film holds: no patch of ours runs into its edge.
    float Held(float u, float w)
    {
        var held = 0f;
        foreach (var k in keep)
        {
            if (Vector3.Dot(k.normal, n) < .9f) continue;
            var d = World(u, k.origin.y, w) - k.origin;
            if (Mathf.Abs(Vector3.Dot(d, k.normal)) > .1f) continue;
            held = Mathf.Max(held, 1.2f * Mathf.Clamp01(1f - (Mathf.Abs(Vector3.Dot(d, k.along)) - k.half) / .4f));
        }
        return held;
    }

    static float Wave(float x, float y, int seed)
    {
        int i = Mathf.FloorToInt(x), j = Mathf.FloorToInt(y);
        float f = x - i, g = y - j;
        f = f * f * (3f - 2f * f);
        g = g * g * (3f - 2f * g);
        unchecked
        {
            int a = seed + i * 1597334677 + j * 912931183, b = a + 1597334677;
            return Mathf.Lerp(Mathf.Lerp(Hash(a), Hash(b), f), Mathf.Lerp(Hash(a + 912931183), Hash(b + 912931183), f), g);
        }
    }

    // A wall's rectangle (a face of a box): a grid over it, bare where the field is under the share. False: it is no rectangle.
    bool Patches(P a, P b, P c, P d)
    {
        float u0 = Mathf.Min(Mathf.Min(a.u, b.u), Mathf.Min(c.u, d.u)), u1 = Mathf.Max(Mathf.Max(a.u, b.u), Mathf.Max(c.u, d.u)), v0 = Mathf.Min(Mathf.Min(a.v, b.v), Mathf.Min(c.v, d.v)), v1 = Mathf.Max(Mathf.Max(a.v, b.v), Mathf.Max(c.v, d.v));
        float w0 = 0f, w1 = 0f;
        for (var k = 0; k < 4; k++)
        {
            var p = k == 0 ? a : k == 1 ? b : k == 2 ? c : d;
            bool low = p.u - u0 < 1e-4f, high = u1 - p.u < 1e-4f;
            if (!low && !high || p.v - v0 > 1e-4f && v1 - p.v > 1e-4f) return false;
            if (low) w0 = p.w;
            if (high) w1 = p.w;
        }
        if (u1 - u0 < 1e-5f || v1 - v0 < 1e-4f || u1 - u0 < Thick && Lined(.5f * (u0 + u1), w0)) return true;
        edgeU0 = u0; edgeU1 = u1; edgeV0 = v0; edgeV1 = v1;
        var step = detail ? Fine : Coarse;
        int i0 = Mathf.FloorToInt(u0 / step + 1e-3f), i1 = Mathf.CeilToInt(u1 / step - 1e-3f), j0 = Mathf.FloorToInt(v0 / step + 1e-3f), j1 = Mathf.CeilToInt(v1 / step - 1e-3f), rows = j1 - j0;
        float U(int i) => Mathf.Clamp(i * step, u0, u1);
        float V(int j) => Mathf.Clamp((j0 + j) * step, v0, v1);
        float W(float u) => Mathf.Lerp(w0, w1, (u - u0) / (u1 - u0));
        if (left.Length < rows + 1) { left = new float[rows + 1]; right = new float[rows + 1]; }
        const int None = int.MinValue;
        int open = None, known = None;                    // the columns of a stretch that is bare from end to end; the column `right` was worked out for
        for (var i = i0; i <= i1; i++)
        {
            float ua = U(i), ub = U(i + 1), um = .5f * (ua + ub);
            var here = i < i1 && Room(um, W(um), out _, out _);
            if (share >= 1f)
            {
                if (here && open == None) open = i;
                if (here || open == None) continue;
                float ul = U(open), ur = U(i);
                Rectangle(ul, ur, v0, v1, W(ul), W(ur));
                for (var s = ul + .3f; s < ur; s += 1.2f) spots.Add(World(s, Mathf.Clamp(floorY + 1.3f, v0, v1), W(s) + .15f));
                open = None;
                continue;
            }
            if (!here) continue;
            Room(um, W(um), out var across, out _);
            if (known == i) (left, right) = (right, left);
            else Column(left, ua);
            Column(right, ub);
            known = i + 1;
            var run = -1;
            for (var j = 0; j <= rows; j++)
            {
                bool a0 = false, b0 = false, b1 = false, a1 = false;
                if (j < rows) { a0 = left[j] < share; b0 = right[j] < share; b1 = right[j + 1] < share; a1 = left[j + 1] < share; }
                if (a0 && b0 && b1 && a1) { if (run < 0) run = j; continue; }
                if (run >= 0)
                {
                    Rectangle(ua, ub, V(run), V(j), W(ua), W(ub));
                    if (i % 10 == 0 && j - run > 4) spots.Add(World(um, .5f * (V(run) + V(j)), W(um) + .15f));
                    run = -1;
                }
                if (a0 || b0 || b1 || a1) Edge(i, j0 + j, ua, ub, V(j), V(j + 1), W(ua), W(ub), left[j], right[j], right[j + 1], left[j + 1], across);
            }

            void Column(float[] to, float u)
            {
                var held = Held(u, W(u));
                var whole = 1f - Mathf.Clamp01(Bared(u, W(u)) / .9f);          // towards the middle of a stretch once broken the film goes first
                for (var j = 0; j <= rows; j++) to[j] = Field(u, V(j), across) * whole + held;
            }
        }
        return true;
    }

    // A corner's round and the like: bare when its middle is.
    void Patch(P a, P b, P c)
    {
        float u = (a.u + b.u + c.u) / 3f, v = (a.v + b.v + c.v) / 3f, w = (a.w + b.w + c.w) / 3f;
        if (!Room(u, w, out var across, out _) || share < 1f && Field(u, v, across) * (1f - Mathf.Clamp01(Bared(u, w) / .9f)) + Held(u, w) >= share || Lined(u, w)) return;
        poly.Clear();
        poly.Add(a); poly.Add(b); poly.Add(c);
        Flat(poly);
    }

    void Rectangle(float ua, float ub, float va, float vb, float wa, float wb)
    {
        if (ub - ua < 1e-5f || vb - va < 1e-5f) return;
        poly.Clear();
        poly.Add(new P { u = ua, v = va, w = wa }); poly.Add(new P { u = ub, v = va, w = wb }); poly.Add(new P { u = ub, v = vb, w = wb }); poly.Add(new P { u = ua, v = vb, w = wa });
        Flat(poly);
    }

    // A square of the grid that a patch's edge runs through: what is bare of it, and the film along the edge, standing off in chips.
    void Edge(int i, int j, float ua, float ub, float va, float vb, float wa, float wb, float f0, float f1, float f2, float f3, int across)
    {
        P at(int k) => k == 0 ? new P { u = ua, v = va, w = wa } : k == 1 ? new P { u = ub, v = va, w = wb } : k == 2 ? new P { u = ub, v = vb, w = wb } : new P { u = ua, v = vb, w = wa };
        float of(int k) => k == 0 ? f0 : k == 1 ? f1 : k == 2 ? f2 : f3;
        poly.Clear();
        var m = 0;
        for (var k = 0; k < 4; k++)
        {
            var q = (k + 1) & 3;
            bool b0 = of(k) < share, b1 = of(q) < share;
            if (b0) poly.Add(at(k));
            if (b0 == b1) continue;
            var x = Mix(at(k), at(q), Mathf.Clamp((share - of(k)) / (of(q) - of(k)), .02f, .98f));
            poly.Add(x);
            cross[m] = x;
            leaves[m++] = b0;
        }
        if (poly.Count >= 3) Flat(poly);
        for (var k = 0; k < m; k++) if (leaves[k]) Chip(cross[k], cross[(k + 1) % m]);

        // from a patch's edge, the bare on its left: the film to the right of it stands off
        void Chip(P e0, P e1)
        {
            if (!detail) return;
            float du = e1.u - e0.u, dv = e1.v - e0.v, length = Mathf.Sqrt(du * du + dv * dv);
            if (length < .008f) return;
            var s = Seed(i >> 1, j >> 1, across * 4 + facing);
            var off = .62f * Hash(s) + .48f * Wave((e0.u + start[facing]) / .30f, e0.v / .30f, Seed(across, facing, 6));
            // none at the foot, where the base covers the wall
            if (off < .55f || Mathf.Min(e0.v, e1.v) < floorY + .17f) return;
            // it stands on film that is there: none at an opening's edge
            const float Most = .04f;
            float cu = .5f * (e0.u + e1.u) + dv / length * (Most + .012f), cv = .5f * (e0.v + e1.v) - du / length * (Most + .012f);
            if (cu < edgeU0 + Ends || cu > edgeU1 - Ends || cv < edgeV0 + (edgeV0 > floorY + .02f ? .07f : 0f) || cv > edgeV1 - (edgeV1 < top - .02f ? .07f : 0f)) return;
            if (Mathf.Min(e0.u, e1.u) < edgeU0 + Ends || Mathf.Max(e0.u, e1.u) > edgeU1 - Ends) return;
            Loose(e0.u, e0.v, e1.u, e1.v, dv / length, -du / length, .5f * (e0.w + e1.w), off, off - .06f + .12f * Hash(s + 1), Most, 1.25f);
        }
    }

    // ---------- which rolls ----------

    Roll Of(int k, int across, float top, float w)
    {
        var m = k + shift[facing];
        // neighbours go together: a mean of three, spread even over 0..1 again
        var x = (Number(m - 1, across, facing, 0) + 2f * Number(m, across, facing, 0) + Number(m + 1, across, facing, 0)) * .25f;
        var r = 1f / (1f + Mathf.Exp(-9.6f * (x - .5f)));
        var d = new Roll { seed = Seed(m, across, facing), middle = seam + (k + .5f) * roll };
        var broken = Bared(d.middle, w) > 0f;
        if (r >= share && !broken) return d;
        d.kind = 1;
        if (broken || r < before || share >= 1f) return d;                // it was bare before, or the last paper goes
        var tear = Number(m, across, facing, 1);
        if (tear < .5f) return d;
        var high = top - floorY;
        var h = .65f * Number(Mathf.FloorToInt(m / 2f), across, facing, 2) + .35f * Number(m, across, facing, 3);      // the line runs on over a seam, more or less
        d.slope = (Number(m, across, facing, 4) - .5f) * .7f;
        d.kind = tear < .8f ? 2 : 3;
        d.line = d.kind == 2 ? floorY + high * (.1f + .42f * h) : top - high * (.12f + .38f * h);
        return d;
    }

    float Line(in Roll r, float u) => r.line + r.slope * (u - r.middle) + .11f * (Wave(u * 5f, r.seed) - .5f) + .045f * (Wave(u * 17f, r.seed + 7) - .5f) + .02f * (Wave(u * 41f, r.seed + 13) - .5f);

    bool Bare(in Roll r, float u, float v) => r.kind == 1 || r.kind == 2 && v > Line(r, u) || r.kind == 3 && v < Line(r, u);

    int Seed(int a, int b, int c) => unchecked(a * 374761393 + b * 668265263 + c * 974711 + seed * 1540483477);

    float Number(int a, int b, int c, int what) => Hash(Seed(a, b, c) ^ unchecked(what * 1103515245));

    static float Hash(int seed)
    {
        unchecked
        {
            var h = (uint)seed;
            h = (h ^ (h >> 16)) * 0x7feb352du;
            h = (h ^ (h >> 15)) * 0x846ca68bu;
            return ((h ^ (h >> 16)) & 0xffffff) / 16777216f;
        }
    }

    static float Wave(float x, int seed)
    {
        var i = Mathf.FloorToInt(x);
        var f = x - i;
        f = f * f * (3f - 2f * f);
        return Mathf.Lerp(Hash(unchecked(seed + i * 1597334677)), Hash(unchecked(seed + (i + 1) * 1597334677)), f);
    }

    // ---------- the board ----------

    void Flat(List<P> p)
    {
        var first = vertices.Count;
        foreach (var q in p) Vertex(World(q.u, q.v, q.w + Lift), n, along, 1f, new Vector2(q.u, q.v));
        for (var j = 1; j + 1 < p.Count; j++) Triangle(0, first, first + j, first + j + 1);
    }

    void Vertex(Vector3 at, Vector3 normal, Vector3 tangent, float side, Vector2 uv)
    {
        vertices.Add(at);
        faces.Add(normal);
        tangents.Add(new Vector4(tangent.x, tangent.y, tangent.z, side));
        uvs.Add(uv);
    }

    void Triangle(int sub, int a, int b, int c)
    {
        var t = triangles[sub];
        t.Add(a); t.Add(b); t.Add(c);
    }

    void Count(int k, int across, in Roll r)
    {
        if (!detail || scraps == 0) return;
        if (!pieces.TryGetValue((k, across, facing), out var p)) pieces[(k, across, facing)] = p = new Piece { facing = facing, seed = r.seed };
        var area = 0f;
        for (var i = 0; i < poly.Count; i++)
        {
            P q = poly[i], s = poly[(i + 1) % poly.Count];
            area += q.u * s.v - s.u * q.v;
            p.u0 = Mathf.Min(p.u0, q.u); p.u1 = Mathf.Max(p.u1, q.u);
            p.v0 = Mathf.Min(p.v0, q.v); p.v1 = Mathf.Max(p.v1, q.v);
            p.w0 = Mathf.Min(p.w0, q.w); p.w = Mathf.Max(p.w, q.w);
        }
        p.area += Mathf.Abs(area) * .5f;
    }

    // A roll that tore: slices across it, each cut at the line.
    void Torn(in Roll r, P a, P b, P c, float end0, float end1)
    {
        float u0 = float.MaxValue, u1 = float.MinValue;
        foreach (var p in poly) { u0 = Mathf.Min(u0, p.u); u1 = Mathf.Max(u1, p.u); }
        var side = r.kind == 2 ? 1f : -1f;
        for (var i = Mathf.FloorToInt(u0 / Slice + 1e-3f); i * Slice < u1 - 1e-5f; i++)
        {
            float ua = Mathf.Max(u0, i * Slice), ub = Mathf.Min(u1, (i + 1) * Slice);
            if (ub - ua < 1e-5f) continue;
            float la = Line(r, ua), lb = Line(r, ub);
            ClipU(poly, cut, ua, 1f);
            ClipU(cut, slice, ub, -1f);
            if (slice.Count < 3) continue;
            cut.Clear();
            for (var j = 0; j < slice.Count; j++)
            {
                P p = slice[j], q = slice[(j + 1) % slice.Count];
                float dp = (p.v - Mathf.LerpUnclamped(la, lb, (p.u - ua) / (ub - ua))) * side, dq = (q.v - Mathf.LerpUnclamped(la, lb, (q.u - ua) / (ub - ua))) * side;
                if (dp >= 0f) cut.Add(p);
                if (dp > 0f && dq < 0f || dp < 0f && dq > 0f) cut.Add(Mix(p, q, dp / (dp - dq)));
            }
            if (cut.Count >= 3) Flat(cut);
            if (!detail) continue;
            // the paper at the line has let go: once a slice, from the triangle its middle is in
            float um = .5f * (ua + ub), vm = .5f * (la + lb);
            if (um < end0 + Ends || um > end1 - Ends || !Within(um, vm, a, b, c)) continue;         // clear of casings
            float e0 = Wave(ua * 3.1f, r.seed + 31), e1 = Wave(ub * 3.1f, r.seed + 31);
            Loose(ua, la, ub, lb, 0f, -side, Depth(um, vm, a, b, c), e0, e1, .075f, 2.5f);
        }
    }

    // ---------- the paper that stayed ----------

    // A seam between two rolls inside this triangle: where one side is bare and the other is not, the paper's edge has let go.
    void Seam(float at, int k, P a, P b, P c, float u0, float u1)
    {
        float v0 = float.MaxValue, v1 = float.MinValue, w = 0f;
        for (var i = 0; i < 3; i++)
        {
            P p = i == 0 ? a : i == 1 ? b : c, q = i == 0 ? b : i == 1 ? c : a;
            if (p.u < at == q.u < at) continue;
            var m = Mix(p, q, (at - p.u) / (q.u - p.u));
            v0 = Mathf.Min(v0, m.v); v1 = Mathf.Max(v1, m.v); w = m.w;
        }
        if (v1 - v0 < .02f || !Room(at, w, out var across, out var top)) return;
        Roll left = Of(k - 1, across, top, w), right = Of(k, across, top, w);
        if (left.kind == right.kind && left.kind < 2) return;
        var s = Seed(k + shift[facing], across, facing + 8);
        for (var i = Mathf.FloorToInt(v0 / Step); i * Step < v1; i++)
        {
            float va = Mathf.Max(v0, i * Step), vb = Mathf.Min(v1, (i + 1) * Step);
            if (vb - va < .004f) continue;
            var vm = .5f * (va + vb);
            bool bl = Bare(left, at - .004f, vm), br = Bare(right, at + .004f, vm);
            if (bl == br) continue;
            var side = bl ? 1f : -1f;                                   // where the paper is
            if (side > 0f ? u1 - at < Ends + .05f : at - u0 < Ends + .05f) continue;
            Loose(at, va, at, vb, side, 0f, w, Wave(va * 1.9f, s), Wave(vb * 1.9f, s), .05f, 2.1f);
        }
    }

    // A stretch of a paper's edge that came off the wall: from its root (into the paper, at du, dv) it bends out, up to `bend` at the edge. Its
    // face carries the wall's own print, its back is the paper's back; the board runs on under it.
    void Loose(float ua, float va, float ub, float vb, float du, float dv, float w, float e0, float e1, float most, float bend)
    {
        e0 = Mathf.Clamp01((e0 - .34f) / .5f);
        e1 = Mathf.Clamp01((e1 - .34f) / .5f);
        if (e0 <= 0f && e1 <= 0f) return;
        var mid = World(.5f * (ua + ub), .5f * (va + vb), w);
        foreach (var s in keep)
        {
            var d = mid - s.origin;
            if (Vector3.Dot(s.normal, n) > .9f && Mathf.Abs(Vector3.Dot(d, s.normal)) < .1f && Mathf.Abs(Vector3.Dot(d, s.along)) < s.half + most) return;
        }
        foreach (var t in clear) if ((mid - t.at).sqrMagnitude < (t.clear + most) * (t.clear + most)) return;
        // clear of where this piece of wall ends: there a casing may stand over it, up to 10 cm wide and 4 cm proud
        float far = .008f + most * Mathf.Max(e0, e1), low = Mathf.Min(va, vb) + Mathf.Min(0f, dv * far), high = Mathf.Max(va, vb) + Mathf.Max(0f, dv * far);
        if (Mathf.Min(ua, ub) + Mathf.Min(0f, du * far) < edgeU0 + Ends || Mathf.Max(ua, ub) + Mathf.Max(0f, du * far) > edgeU1 - Ends) return;
        if (edgeV0 > floorY + .02f && low < edgeV0 + Ends || edgeV1 < top - .02f && high > edgeV1 - Ends) return;
        var bent = Mathf.Max(e0, e1);
        var parts = bent > .55f && !paint ? 3 : bent > .2f ? 2 : 1;
        // in the wall's plane (along, up), a quad edge -> edge -> root turns left or right
        var left = (ub - ua) * dv - (vb - va) * du > 0f;
        var board = vertices.Count;
        for (var j = 0; j < 2; j++)
        {
            float u = j == 0 ? ua : ub, v = j == 0 ? va : vb, wide = .008f + most * (j == 0 ? e0 : e1);
            Vertex(World(u, v, w + Lift), n, along, 1f, new Vector2(u, v));
            Vertex(World(u + du * wide, v + dv * wide, w + Lift), n, along, 1f, new Vector2(u + du * wide, v + dv * wide));
        }
        if (left) { Triangle(0, board, board + 2, board + 3); Triangle(0, board, board + 3, board + 1); }
        else { Triangle(0, board, board + 3, board + 2); Triangle(0, board, board + 1, board + 3); }
        var first = vertices.Count;
        var way = along * -du + Vector3.up * -dv;                        // from the root to the edge
        for (var back = 0; back < 2; back++)
            for (var j = 0; j < 2; j++)
            {
                float e = j == 0 ? e0 : e1, u = j == 0 ? ua : ub, v = j == 0 ? va : vb, wide = .008f + most * e, turn = .12f + bend * e * e;
                for (var i = 0; i <= parts; i++)
                {
                    float s = wide * i / parts, a = turn * i / parts, x = wide / turn * Mathf.Sin(a), z = wide / turn * (1f - Mathf.Cos(a));
                    float ru = u + du * wide, rv = v + dv * wide;
                    var at = World(ru - du * x, rv - dv * x, w + LooseLift + z);
                    var normal = n * Mathf.Cos(a) - way * Mathf.Sin(a);
                    var tangent = along - du * ((Mathf.Cos(a) - 1f) * way + Mathf.Sin(a) * n);
                    Vertex(at, back == 0 ? normal : -normal, tangent, back == 0 ? 1f : -1f, new Vector2(ru - du * s, rv - dv * s));
                }
            }
        for (var i = 0; i < parts; i++)
        {
            int p = first + i, q = first + parts + 1 + i, o = 2 * (parts + 1);
            // root side p, q; towards the edge p + 1, q + 1
            if (left) { Two(1, p + 1, q + 1, q, p); Two(2, p + o, q + o, q + 1 + o, p + 1 + o); }
            else { Two(1, p, q, q + 1, p + 1); Two(2, p + 1 + o, q + 1 + o, q + o, p + o); }
        }
    }

    void Two(int sub, int a, int b, int c, int d)
    {
        Triangle(sub, a, b, c);
        Triangle(sub, a, c, d);
    }

    // Bits of paper that still stick to a bare stretch, each on a rim of its own torn core.
    void Scraps(Piece p)
    {
        float du = p.u1 - p.u0, dv = p.v1 - p.v0;
        // one whole flat stretch (no opening in it, no second wall behind it)
        if (du < .4f || dv < .6f || p.area < .97f * du * dv || p.area > 1.03f * du * dv || p.w - p.w0 > .01f) return;
        facing = p.facing;
        n = Out[facing];
        along = Vector3.Cross(Vector3.up, n);
        var count = Mathf.FloorToInt(Hash(p.seed + 101) * (scraps + 1));
        for (var i = 0; i < count; i++)
        {
            var s = unchecked(p.seed + 977 * (i + 1));
            float big = Hash(s + 1), rx = .018f + .1f * big * big, ry = rx * (.8f + 1.6f * Hash(s + 2));
            // at a seam more often than in the middle
            float at = Hash(s + 3), cu = at < .35f ? p.u0 + rx * .5f : at < .7f ? p.u1 - rx * .5f : Mathf.Lerp(p.u0 + rx, p.u1 - rx, Hash(s + 4));
            var cv = Mathf.Lerp(p.v0 + .04f, p.v1 - ry, Hash(s + 5));
            var centre = World(cu, cv, p.w);
            var kept = false;
            foreach (var k in keep)
                kept |= Vector3.Dot(k.normal, n) > .9f && Mathf.Abs(Vector3.Dot(centre - k.origin, k.normal)) < .1f && Mathf.Abs(Vector3.Dot(centre - k.origin, k.along)) < k.half + .2f;
            if (kept) continue;
            const int Around = 14;
            for (var layer = 0; layer < 2; layer++)
            {
                var first = vertices.Count;
                var lift = layer == 0 ? .001f : .0013f;
                Vertex(World(cu, cv, p.w + lift), n, along, 1f, new Vector2(cu, cv));
                for (var j = 0; j < Around; j++)
                {
                    var a = j * 2f * Mathf.PI / Around;
                    var r = .5f + .65f * Hash(s + 20 + j) * (.6f + .4f * Hash(s + 60 + j / 3));
                    var rim = layer == 0 ? .003f + .006f * Hash(s + 90 + j) : 0f;
                    float u = Mathf.Clamp(cu + Mathf.Cos(a) * (rx * r + rim), p.u0 + .001f, p.u1 - .001f), v = Mathf.Clamp(cv + Mathf.Sin(a) * (ry * r + rim), p.v0 + .001f, p.v1 - .001f);
                    Vertex(World(u, v, p.w + lift), n, along, 1f, new Vector2(u, v));
                }
                for (var j = 0; j < Around; j++) Triangle(layer == 0 ? 2 : 1, first, first + 1 + j, first + 1 + (j + 1) % Around);
            }
        }
    }

    // ---------- plane geometry ----------

    static P Mix(P a, P b, float t) => new P { u = a.u + (b.u - a.u) * t, v = a.v + (b.v - a.v) * t, w = a.w + (b.w - a.w) * t };

    // What lies on the side of the line u = at that `side` points to.
    static void ClipU(List<P> from, List<P> to, float at, float side)
    {
        to.Clear();
        for (var i = 0; i < from.Count; i++)
        {
            P p = from[i], q = from[(i + 1) % from.Count];
            float dp = (p.u - at) * side, dq = (q.u - at) * side;
            if (dp >= 0f) to.Add(p);
            if (dp > 0f && dq < 0f || dp < 0f && dq > 0f) to.Add(Mix(p, q, dp / (dp - dq)));
        }
    }

    static float Cross(P a, P b, float u, float v) => (b.u - a.u) * (v - a.v) - (b.v - a.v) * (u - a.u);

    static bool Within(float u, float v, P a, P b, P c)
    {
        float x = Cross(a, b, u, v), y = Cross(b, c, u, v), z = Cross(c, a, u, v);
        return x >= 0f && y >= 0f && z >= 0f || x <= 0f && y <= 0f && z <= 0f;
    }

    // How far out the wall is at that point of the triangle (a corner's round is not flat).
    static float Depth(float u, float v, P a, P b, P c)
    {
        float all = Cross(a, b, c.u, c.v);
        if (Mathf.Abs(all) < 1e-9f) return a.w;
        return (Cross(b, c, u, v) * a.w + Cross(c, a, u, v) * b.w + Cross(a, b, u, v) * c.w) / all;
    }
}
