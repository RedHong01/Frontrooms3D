using System;
using System.Collections.Generic;
using System.IO;

using Unity.Collections;
using Unity.Mathematics;
using UnityEngine;

/// <summary>
/// A recording of the office's paint coming off its drywall (Resources/WallDamage/office_*.bytes): the film that cracks and stays, the sheets and
/// crumbs that come off, and the board under them. Red approved it on film (2026-12-20: 「进主工程」); the game plays it back and simulates
/// nothing. Recorded from the approved prototype and made by Work/FrontRoomsVisualWork/structures_assets/threat_marks/prod/office/bake.py,
/// which also describes the layout. Parse touches no Unity object, so it may run on a worker thread.
/// </summary>
public sealed class FrontRoomsWallPaintBake : FrontRoomsWallRecording
{
    /// <summary>A piece that moves by itself: a plate of the film, a sheet, a crumb.</summary>
    public struct Part
    {
        /// <summary>0 the film that stays, 1 what comes off.</summary>
        public int mesh;
        /// <summary>It lies on the floor at the end.</summary>
        public bool falls;
        public int points, keys;
        /// <summary>Where its points, its times and its keys start in the shared arrays.</summary>
        public int pointAt, timeAt, keyAt;
        /// <summary>Its triangles (for the normals), in the mesh's list sorted by part.</summary>
        public int triAt, tris;
        /// <summary>The points its normals are worked out for: its own and the ones its triangles share with the film at rest.</summary>
        public int rimAt, rims;
        /// <summary>Hidden before and after (s); it moves between first and last.</summary>
        public float born, gone, first, last;
        public float3 min, size;
    }

    /// <summary>One of the three meshes: 0 the film, 1 what comes off, 2 what is under them.</summary>
    public sealed class Layer
    {
        public int points;
        /// <summary>Each point's place on the whole wall: metres from the panel's origin.</summary>
        public float2[] rest;
        /// <summary>Triangles by material, counter-clockwise from the room. Film and pieces: the paint, dry to damp, then the triangles whose back can show.</summary>
        public ushort[][] groups;
        public NativeArray<float2> restData;
        /// <summary>All front triangles, part by part (the film's that never move are left out).</summary>
        public ushort[] byPart;
        public NativeArray<ushort> byPartData;
    }

    public const int Tints = 4;
    /// <summary>How damp the paint of each group is at the end, of the full 18 / 21 / 32 % darker.</summary>
    public static readonly float[] Damp = { 0f, .21f, .5f, .82f };
    /// <summary>The paint's face in front of the wall's own (m).</summary>
    public const float Face = .0015f;

    /// <summary>The stretch of wall it takes (m, panel frame); where along a wall it was recorded: the board's joints are every 1.2 m of the wall's planar metres.</summary>
    public float x0, x1, y0, y1, u0;
    public float ceiling;
    public Layer[] layers;
    /// <summary>How far in front of the wall each group under the paint lies (m).</summary>
    public float[] depth;
    public Part[] parts;

    float[] times;
    ushort[] points, keys, rims;
    public NativeArray<Part> partData;
    public NativeArray<float> timeData;
    public NativeArray<ushort> pointData, keyData, rimData;
    int uploaded;

    public override bool Paint => true;
    public override float HalfWidth => Mathf.Max(-x0, x1);
    public override float Room => ceiling;

    public static FrontRoomsWallPaintBake Parse(byte[] data, string name, bool endOnly)
    {
        var raw = Unpack(data, name);
        var at = 0;
        int I() { at += 4; return BitConverter.ToInt32(raw, at - 4); }
        float F() { at += 4; return BitConverter.ToSingle(raw, at - 4); }
        if (I() != 1 || I() != 1) throw new InvalidDataException("wall damage: " + name + " has another version");
        var b = new FrontRoomsWallPaintBake { name = name, EndOnly = endOnly, duration = F(), ceiling = F(), x0 = F(), x1 = F(), y0 = F(), y1 = F(), u0 = F() };
        b.moments = new Moment[I()];
        for (var i = 0; i < b.moments.Length; i++) b.moments[i] = new Moment { time = F(), kind = I(), at = new Vector2(F(), F()) };
        b.layers = new Layer[3];
        for (var k = 0; k < 3; k++)
        {
            var l = b.layers[k] = new Layer { points = I() };
            float lx = F(), ly = F(), sx = F(), sy = F();
            l.rest = new float2[l.points];
            for (var i = 0; i < l.points; i++, at += 4)
                l.rest[i] = new float2(lx + BitConverter.ToUInt16(raw, at) * sx / 65535f, ly + BitConverter.ToUInt16(raw, at + 2) * sy / 65535f);
            l.groups = new ushort[I()][];
            for (var g = 0; g < l.groups.Length; g++)
            {
                l.groups[g] = new ushort[I()];
                Buffer.BlockCopy(raw, at, l.groups[g], 0, 2 * l.groups[g].Length);
                at += 2 * l.groups[g].Length;
            }
        }
        b.depth = new[] { F(), F(), F(), F() };
        b.parts = new Part[I()];
        var times = new List<float>();
        var points = new List<ushort>();
        var keys = new List<ushort>();
        for (var k = 0; k < b.parts.Length; k++)
        {
            var p = new Part { mesh = I(), falls = I() != 0, points = I(), keys = I(), born = F(), gone = F(), pointAt = points.Count, timeAt = times.Count, keyAt = keys.Count };
            p.min = new float3(F(), F(), F());
            p.size = new float3(F(), F(), F());
            b.Reach = Mathf.Max(b.Reach, p.min.z + p.size.z);
            for (var i = 0; i < p.keys; i++) times.Add(F());
            p.first = times[p.timeAt];
            p.last = times[p.timeAt + p.keys - 1];
            for (var i = 0; i < p.points; i++, at += 2) points.Add(BitConverter.ToUInt16(raw, at));
            int row = 3 * p.points, all = row * p.keys, lo = at, hi = at + all;
            var now = new ushort[row];
            for (var f = 0; f < p.keys; f++)
            {
                for (var i = 0; i < row; i++) now[i] = unchecked((ushort)(now[i] + (raw[lo + f * row + i] | raw[hi + f * row + i] << 8)));
                if (!endOnly || f == p.keys - 1) keys.AddRange(now);
            }
            at += 2 * all;
            if (endOnly)
            {
                times.RemoveRange(p.timeAt, p.keys);
                times.Add(p.last);
                p.first = p.last;
                p.keys = 1;
            }
            b.parts[k] = p;
        }
        b.times = times.ToArray();
        b.points = points.ToArray();
        b.keys = keys.ToArray();
        b.SortTriangles();
        return b;
    }

    // Which triangles turn with which part, and whose normals change with them: made once, off the main thread.
    void SortTriangles()
    {
        var rim = new List<ushort>();
        for (var m = 0; m < 2; m++)
        {
            var l = layers[m];
            var owner = new int[l.points];
            for (var i = 0; i < l.points; i++) owner[i] = -1;
            for (var k = 0; k < parts.Length; k++)
                if (parts[k].mesh == m) for (var i = 0; i < parts[k].points; i++) owner[points[parts[k].pointAt + i]] = k;
            // a film's point at rest that shares a triangle with a moving one turns with that part too
            var near = (int[])owner.Clone();
            for (var g = 0; g < Tints; g++)
            {
                var t = l.groups[g];
                for (var i = 0; i < t.Length; i += 3)
                {
                    int o = owner[t[i]] >= 0 ? owner[t[i]] : owner[t[i + 1]] >= 0 ? owner[t[i + 1]] : owner[t[i + 2]];
                    if (o < 0) continue;
                    for (var c = 0; c < 3; c++) if (near[t[i + c]] < 0) near[t[i + c]] = o;
                }
            }
            var count = new int[parts.Length];
            int Of(ushort[] t, int i) => near[t[i]] >= 0 ? near[t[i]] : near[t[i + 1]] >= 0 ? near[t[i + 1]] : near[t[i + 2]];
            for (var g = 0; g < Tints; g++) for (var i = 0; i < l.groups[g].Length; i += 3) { var o = Of(l.groups[g], i); if (o >= 0) count[o]++; }
            var sum = 0;
            for (var k = 0; k < parts.Length; k++)
            {
                if (parts[k].mesh != m) continue;
                parts[k].triAt = sum;
                parts[k].tris = count[k];
                sum += count[k];
                count[k] = parts[k].triAt;
            }
            l.byPart = new ushort[3 * sum];
            for (var g = 0; g < Tints; g++)
                for (var i = 0; i < l.groups[g].Length; i += 3)
                {
                    var o = Of(l.groups[g], i);
                    if (o < 0) continue;
                    var to = 3 * count[o]++;
                    for (var c = 0; c < 3; c++) l.byPart[to + c] = l.groups[g][i + c];
                }
            for (var k = 0; k < parts.Length; k++) if (parts[k].mesh == m) count[k] = 0;
            for (var i = 0; i < l.points; i++) if (near[i] >= 0) count[near[i]]++;
            var first = rim.Count;
            for (var k = 0; k < parts.Length; k++)
            {
                if (parts[k].mesh != m) continue;
                parts[k].rimAt = first;
                parts[k].rims = count[k];
                first += count[k];
                count[k] = parts[k].rimAt;
            }
            while (rim.Count < first) rim.Add(0);
            for (var i = 0; i < l.points; i++) if (near[i] >= 0) rim[count[near[i]]++] = (ushort)i;
        }
        rims = rim.ToArray();
    }

    public override bool StepUpload()
    {
        switch (uploaded++)
        {
            case 0: keyData = new NativeArray<ushort>(keys, Allocator.Persistent); keys = null; return false;
            case 1:
                partData = new NativeArray<Part>(parts, Allocator.Persistent);
                timeData = new NativeArray<float>(times, Allocator.Persistent);
                pointData = new NativeArray<ushort>(points, Allocator.Persistent);
                rimData = new NativeArray<ushort>(rims, Allocator.Persistent);
                return false;
            case 2:
                foreach (var l in layers)
                {
                    l.restData = new NativeArray<float2>(l.rest, Allocator.Persistent);
                    if (l.byPart != null) l.byPartData = new NativeArray<ushort>(l.byPart, Allocator.Persistent);
                }
                return true;
        }
        return true;
    }

    public override void Dispose()
    {
        if (keyData.IsCreated) keyData.Dispose();
        if (partData.IsCreated) partData.Dispose();
        if (timeData.IsCreated) timeData.Dispose();
        if (pointData.IsCreated) pointData.Dispose();
        if (rimData.IsCreated) rimData.Dispose();
        foreach (var l in layers)
        {
            if (l.restData.IsCreated) l.restData.Dispose();
            if (l.byPartData.IsCreated) l.byPartData.Dispose();
        }
        uploaded = 3;
    }
}
