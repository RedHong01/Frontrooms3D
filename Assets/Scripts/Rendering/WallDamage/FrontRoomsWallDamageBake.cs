using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Text;
using Unity.Collections;
using Unity.Mathematics;
using UnityEngine;

/// <summary>
/// A recording of wallpaper coming off a wall (Resources/WallDamage/paper_*.bytes): four strips of paper, every point that ever moves, at
/// the moments a straight line between neighbours would miss. Red approved the motion on film (2026-12-20: 「可以，这个墙纸没问题了。直接进入
/// 主项目」); the game plays it back and simulates nothing. Made by the sheet simulation outside the game
/// (Work/FrontRoomsVisualWork/structures_assets/threat_marks/prod/paper: export.py, bake.py).
/// Parse touches no Unity object, so it may run on a worker thread; StepUpload then hands the keys to the jobs, once for all walls. File: 'FRWZ', int32 length, gzip of the layout read below.
/// Panel frame: x along the wall from the middle of the four strips (cross(up, out of the wall)), y up from the floor, z out of the wall.
/// </summary>
public sealed class FrontRoomsWallDamageBake
{
    /// <summary>One strip of paper: an nx x ny sheet, of which the points in <see cref="index"/> move.</summary>
    public sealed class Strip
    {
        /// <summary>0 the lead that hangs, 1 the one that comes down, 2 the folded corner, 3 the outer strip that stays.</summary>
        public int role;
        /// <summary>It lies on the floor at the end.</summary>
        public bool falls;
        public int nx, ny, points, keys;
        /// <summary>Its left edge in the panel frame; when it comes down (s; -1 never).</summary>
        public float x0, run;
        public Vector3 min, size;
        public float[] times;
        public ushort[] index;
        /// <summary>Positions, (key * 3 + axis) * points + point, in 1/65535 of <see cref="size"/> over <see cref="min"/>, strip-local.</summary>
        public ushort[] q;
        /// <summary><see cref="q"/> and <see cref="index"/> for the jobs, shared by every wall that plays this recording (<see cref="StepUpload"/>).</summary>
        public NativeArray<ushort> keyData, pointData;
        /// <summary>What is drawn: the sheet at twice its density, only where it ever moves. The points (row * (2 nx - 1) + column), the
        /// triangles of the faces and then of the backs (counter-clockwise from the room), the same mirrored, and the sheet's rows they need.</summary>
        public int[] drawn;
        public ushort[] faces, facesMirrored;
        public int rowFrom, rowTo;
        public float3[] rest;
        public NativeArray<int> drawnData;
    }

    public struct Moment
    {
        public float time;
        /// <summary>0 the paper tears, 1 a strip has come down.</summary>
        public int kind;
        public Vector2 at;
    }

    public string name;
    /// <summary>Until nothing moves any more (s); the strips' foot over the floor; their height and width (m).</summary>
    public float duration, foot, height, width;
    public Strip[] strips;
    public Moment[] moments;
    /// <summary>The bare board under all that moves: rectangles, two corners each (panel frame).</summary>
    public Vector2[] board;

    /// <summary>Half the stretch of wall the four strips take (m).</summary>
    public float HalfWidth => .5f * width * strips.Length;
    /// <summary>How far the paper comes out of the wall (m).</summary>
    public float Reach { get; private set; }
    /// <summary>The height of the room it was recorded in (m).</summary>
    public float Room => height + .02f;
    /// <summary>It holds only the end (phones, Reduce Motion).</summary>
    public bool EndOnly { get; private set; }

    /// <param name="endOnly">Keep only the last key of each strip (phones and Reduce Motion show the end and never move).</param>
    public static FrontRoomsWallDamageBake Parse(byte[] data, string name, bool endOnly)
    {
        if (data == null || data.Length < 16 || Encoding.ASCII.GetString(data, 0, 4) != "FRWZ") throw new InvalidDataException("wall damage: " + name + " is no recording");
        var raw = new byte[BitConverter.ToInt32(data, 4)];
        using (var gz = new GZipStream(new MemoryStream(data, 8, data.Length - 8), CompressionMode.Decompress))
            for (int n = 0, got; n < raw.Length; n += got)
                if ((got = gz.Read(raw, n, raw.Length - n)) <= 0) throw new InvalidDataException("wall damage: " + name + " is cut short");
        var at = 0;
        int I() { at += 4; return BitConverter.ToInt32(raw, at - 4); }
        float F() { at += 4; return BitConverter.ToSingle(raw, at - 4); }
        if (I() != 1 || I() != 0) throw new InvalidDataException("wall damage: " + name + " has another version");
        var b = new FrontRoomsWallDamageBake { EndOnly = endOnly, name = name, duration = F(), foot = F(), height = F(), width = F() };
        b.strips = new Strip[I()];
        b.moments = new Moment[I()];
        for (var i = 0; i < b.moments.Length; i++) b.moments[i] = new Moment { time = F(), kind = I(), at = new Vector2(F(), F()) };
        for (var k = 0; k < b.strips.Length; k++)
        {
            var s = new Strip { role = I(), falls = I() != 0, nx = I(), ny = I(), points = I(), keys = I(), x0 = F(), run = F() };
            s.min = new Vector3(F(), F(), F());
            s.size = new Vector3(F(), F(), F());
            b.Reach = Mathf.Max(b.Reach, s.min.z + s.size.z);
            s.times = new float[s.keys];
            for (var i = 0; i < s.keys; i++) s.times[i] = F();
            s.index = new ushort[s.points];
            Buffer.BlockCopy(raw, at, s.index, 0, 2 * s.points);
            at += 2 * s.points;
            // each key minus the one before, the low bytes first, then the high bytes
            int row = 3 * s.points, all = row * s.keys, lo = at, hi = at + all;
            var now = new ushort[row];
            s.q = new ushort[endOnly ? row : all];
            for (var f = 0; f < s.keys; f++)
            {
                for (var i = 0; i < row; i++) now[i] = unchecked((ushort)(now[i] + (raw[lo + f * row + i] | raw[hi + f * row + i] << 8)));
                if (!endOnly) Array.Copy(now, 0, s.q, f * row, row);
            }
            at += 2 * all;
            if (endOnly)
            {
                Array.Copy(now, s.q, row);
                s.times = new[] { s.times[s.keys - 1] };
                s.keys = 1;
            }
            b.strips[k] = s;
            b.Prepare(s);
        }
        b.PrepareBoard();
        return b;
    }

    // The sheet's cells that ever move, and one more round them: only these are drawn, and only under these is the board laid bare.
    static bool[] Cells(Strip s)
    {
        int nx = s.nx, ny = s.ny;
        var moves = new bool[nx * ny];
        foreach (var i in s.index) moves[i] = true;
        var cells = new bool[(nx - 1) * (ny - 1)];
        for (var r = 0; r < ny - 1; r++)
            for (var c = 0; c < nx - 1; c++)
                for (var j = Mathf.Max(0, r - 1); j <= Mathf.Min(ny - 1, r + 2) && !cells[r * (nx - 1) + c]; j++)
                    for (var i = Mathf.Max(0, c - 1); i <= Mathf.Min(nx - 1, c + 2); i++)
                        if (moves[j * nx + i]) { cells[r * (nx - 1) + c] = true; break; }
        return cells;
    }

    // The drawn mesh of a strip, the same for every wall that plays it: made once, off the main thread.
    void Prepare(Strip s)
    {
        int nx = s.nx, ny = s.ny, cx = 2 * nx - 1, cy = 2 * ny - 1;
        var cells = Cells(s);
        var map = new int[cx * cy];
        var points = new List<int>(cx * cy);
        var tris = new List<int>();
        int first = ny, last = 0;
        int Use(int g)
        {
            if (map[g] == 0) { points.Add(g); map[g] = points.Count; }
            return map[g] - 1;
        }
        for (var r = 0; r < ny - 1; r++)
            for (var c = 0; c < nx - 1; c++)
            {
                if (!cells[r * (nx - 1) + c]) continue;
                first = Math.Min(first, r);
                last = Math.Max(last, r + 1);
                for (var j = 0; j < 2; j++)
                    for (var i = 0; i < 2; i++)
                    {
                        var g = (2 * r + j) * cx + 2 * c + i;
                        int a = Use(g), b = Use(g + 1), d = Use(g + cx), e = Use(g + cx + 1);
                        tris.Add(a); tris.Add(b); tris.Add(d); tris.Add(b); tris.Add(e); tris.Add(d);
                    }
            }
        int n = points.Count, t = tris.Count;
        s.drawn = points.ToArray();
        s.rowFrom = Math.Max(0, first - 1);
        s.rowTo = Math.Min(ny - 1, last + 1);
        s.faces = new ushort[2 * t];
        s.facesMirrored = new ushort[2 * t];
        for (var i = 0; i < t; i += 3)
            for (var side = 0; side < 2; side++)
            {
                var to = side == 0 ? s.faces : s.facesMirrored;
                int a = tris[i], b = tris[i + 1 + side], c = tris[i + 2 - side];
                to[i] = (ushort)a; to[i + 1] = (ushort)b; to[i + 2] = (ushort)c;
                to[t + i] = (ushort)(n + a); to[t + i + 1] = (ushort)(n + c); to[t + i + 2] = (ushort)(n + b);
            }
        s.rest = new float3[nx * ny];
        for (var i = 0; i < nx * ny; i++) s.rest[i] = new float3(i % nx * width / (nx - 1), i / nx * height / (ny - 1), .0015f);
    }

    // Under the cells that move, as few rectangles as rows allow: runs of cells, joined upwards while they stay the same.
    void PrepareBoard()
    {
        var at = new List<Vector2>();
        foreach (var s in strips)
        {
            var cells = Cells(s);
            int w = s.nx - 1, h = s.ny - 1;
            float dx = width / w, dy = height / h;
            for (var r = 0; r < h; r++)
                for (var c = 0; c < w; c++)
                {
                    if (!cells[r * w + c]) continue;
                    int c1 = c, r1 = r;
                    while (c1 + 1 < w && cells[r * w + c1 + 1]) c1++;
                    for (var same = true; same && r1 + 1 < h;)
                    {
                        for (var i = c; i <= c1 && same; i++) same = cells[(r1 + 1) * w + i];
                        if (same) r1++;
                    }
                    for (var j = r; j <= r1; j++) for (var i = c; i <= c1; i++) cells[j * w + i] = false;
                    at.Add(new Vector2(s.x0 + c * dx, foot + r * dy));
                    at.Add(new Vector2(s.x0 + (c1 + 1) * dx, foot + (r1 + 1) * dy));
                }
        }
        board = at.ToArray();
    }

    int uploaded;

    /// <summary>Main thread: one strip's keys to where the jobs read them; true when all are there.</summary>
    public bool StepUpload()
    {
        if (uploaded >= strips.Length) return true;
        var s = strips[uploaded++];
        s.keyData = new NativeArray<ushort>(s.q, Allocator.Persistent);
        s.pointData = new NativeArray<ushort>(s.index, Allocator.Persistent);
        s.drawnData = new NativeArray<int>(s.drawn, Allocator.Persistent);
        s.q = null;
        return uploaded >= strips.Length;
    }

    public void Dispose()
    {
        foreach (var s in strips)
        {
            if (s.keyData.IsCreated) s.keyData.Dispose();
            if (s.pointData.IsCreated) s.pointData.Dispose();
            if (s.drawnData.IsCreated) s.drawnData.Dispose();
        }
        uploaded = strips.Length;
    }
}
