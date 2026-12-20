using System;
using System.Runtime.InteropServices;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// One office wall whose paint cracks and comes off (FrontRoomsWallPaintBake), drawn in front of the wall it is on: the paint's film (1.5 mm) with
/// the wall's own material, what is under it in its gaps (0.7 mm), and the sheets and crumbs that come off. Cost while it moves: one job a mesh on
/// the workers for the parts that move now, and their vertex upload the frame after; otherwise the clock alone. Nothing is simulated.
/// </summary>
public sealed class FrontRoomsWallPaintPlayer : FrontRoomsWallDamagePiece
{
    /// <summary>What lies under and behind the paint (Resources/WallDamage/office_*.mat).</summary>
    public sealed class Materials
    {
        public Material film, primer, crack, joint, under, back;
        public bool Complete => film != null && primer != null && crack != null && joint != null && under != null && back != null;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct Vert
    {
        public float3 position;
        public short nx, ny, nz, nw, tx, ty, tz, tw;
    }

    static readonly VertexAttributeDescriptor[] Layout =
    {
        new VertexAttributeDescriptor(VertexAttribute.Position, VertexAttributeFormat.Float32, 3, 0),
        new VertexAttributeDescriptor(VertexAttribute.Normal, VertexAttributeFormat.SNorm16, 4, 0),
        new VertexAttributeDescriptor(VertexAttribute.Tangent, VertexAttributeFormat.SNorm16, 4, 0),
        new VertexAttributeDescriptor(VertexAttribute.TexCoord0, VertexAttributeFormat.Float32, 2, 1),
    };

    const MeshUpdateFlags Quiet = MeshUpdateFlags.DontRecalculateBounds | MeshUpdateFlags.DontValidateIndices | MeshUpdateFlags.DontNotifyMeshUsers | MeshUpdateFlags.DontResetBoneBounds;
    const float Never = -1e9f;
    static readonly int MeshUvId = Shader.PropertyToID("_MeshUV"), SnapId = Shader.PropertyToID("_FR_PlanarSnap"), CeilingId = Shader.PropertyToID("_CeilingHeight"), ColorId = Shader.PropertyToID("_BaseColor");
    // the damp's colour at its darkest, of the paint's own (the approved film's)
    static readonly Color Wet = new Color(.82f, .79f, .68f);

    /// <summary>Some parts of a mesh at a moment: their points between two keys, then normals and tangents from their triangles.</summary>
    [BurstCompile(FloatMode = FloatMode.Fast)]
    struct Pose : IJob
    {
        [ReadOnly] public NativeArray<FrontRoomsWallPaintBake.Part> parts;
        [ReadOnly] public NativeArray<float> times;
        [ReadOnly] public NativeArray<ushort> points, keys, rims, triangles;
        [ReadOnly] public NativeArray<float2> rest;
        [ReadOnly] public NativeArray<int> now;
        public NativeArray<float3> at, normals, tangents;
        public NativeArray<Vert> verts;         // the faces, then the backs
        public int count, size;
        public float time;
        public bool mirrored, cleared;

        public void Execute()
        {
            for (var a = 0; a < count; a++)
            {
                var p = parts[now[a]];
                if (time < p.born || p.gone >= 0f && time >= p.gone || cleared && p.falls)
                {
                    var away = new float3(p.min.x, p.min.y, -.05f);             // one point inside the wall: nothing is drawn
                    for (var i = 0; i < p.points; i++) at[points[p.pointAt + i]] = away;
                }
                else
                {
                    int k = 0, last = p.keys - 1;
                    while (k < last - 1 && times[p.timeAt + k + 1] <= time) k++;
                    var b = math.min(k + 1, last);
                    float ta = times[p.timeAt + k], tb = times[p.timeAt + b], w = tb > ta ? math.saturate((time - ta) / (tb - ta)) : 1f;
                    int qa = p.keyAt + 3 * k * p.points, qb = p.keyAt + 3 * b * p.points, n = p.points;
                    var s = p.size / 65535f;
                    for (var i = 0; i < n; i++)
                        at[points[p.pointAt + i]] = p.min + s * math.lerp(new float3(keys[qa + i], keys[qa + n + i], keys[qa + 2 * n + i]), new float3(keys[qb + i], keys[qb + n + i], keys[qb + 2 * n + i]), w);
                }
                for (var i = 0; i < p.rims; i++) { int v = rims[p.rimAt + i]; normals[v] = 0f; tangents[v] = 0f; }
                for (var i = p.triAt; i < p.triAt + p.tris; i++)
                {
                    int x = triangles[3 * i], y = triangles[3 * i + 1], z = triangles[3 * i + 2];
                    float3 e = at[y] - at[x], f = at[z] - at[x];
                    var n = math.cross(e, f);
                    float2 d = rest[y] - rest[x], g = rest[z] - rest[x];
                    var t = (e * g.y - f * d.y) * math.sign(d.x * g.y - g.x * d.y);
                    normals[x] += n; normals[y] += n; normals[z] += n;
                    tangents[x] += t; tangents[y] += t; tangents[z] += t;
                }
                for (var i = 0; i < p.rims; i++)
                {
                    int v = rims[p.rimAt + i];
                    var q = at[v];
                    var n = math.normalizesafe(normals[v], new float3(0f, 0f, 1f));
                    var t = math.normalizesafe(tangents[v] - n * math.dot(n, tangents[v]), new float3(1f, 0f, 0f));
                    if (mirrored) { q.x = -q.x; n.x = -n.x; }
                    // the face: u grows along the wall; the back keeps the recording's own place
                    Put(v, q, n, mirrored ? new float3(t.x, -t.y, -t.z) : t, 1f);
                    Put(size + v, q, -n, mirrored ? new float3(-t.x, t.y, t.z) : t, mirrored ? 1f : -1f);
                }
            }
        }

        void Put(int i, float3 q, float3 n, float3 t, float side)
        {
            n = math.round(n * 32767f);
            t = math.round(t * 32767f);
            verts[i] = new Vert { position = q, nx = (short)n.x, ny = (short)n.y, nz = (short)n.z, tx = (short)t.x, ty = (short)t.y, tz = (short)t.z, tw = (short)(side * 32767f) };
        }
    }

    /// <summary>The faces carry the wall shader's planar metres (the paint's own texture runs on), the backs their place in the recording.</summary>
    [BurstCompile]
    struct Metres : IJob
    {
        [ReadOnly] public NativeArray<float2> rest;
        [WriteOnly] public NativeArray<float2> uv;
        public float u0, v0, side;

        public void Execute()
        {
            for (var i = 0; i < rest.Length; i++)
            {
                uv[i] = new float2(u0 + side * rest[i].x, v0 + rest[i].y);
                uv[rest.Length + i] = rest[i];
            }
        }
    }

    sealed class Sheet
    {
        public FrontRoomsWallPaintBake.Layer layer;
        public int kind, count;
        public Mesh mesh;
        public MeshRenderer renderer;
        public NativeArray<float3> at, normals, tangents;
        public NativeArray<Vert> verts;
        public NativeArray<float2> uv;
        public NativeArray<int> now;
        public JobHandle job, metres;
        public bool running;
    }

    FrontRoomsWallPaintBake bake;
    Materials materials;
    readonly Sheet[] sheets = new Sheet[2];
    Mesh under;
    MeshRenderer underRenderer;
    Material[] faces;
    Color dry = Color.white;
    MaterialPropertyBlock block;
    float[] shown;                   // the moment each part's points show
    float damp = -1f, looseFrom;
    int built, nextMoment;
    bool coming, disposed;

    public override FrontRoomsWallRecording Recording => bake;
    public override bool Shown => Placed && !coming;

    /// <param name="wall">The office's wall material: its copies for the paint are made ahead, the wall's own values come with <see cref="Place"/>.</param>
    public static FrontRoomsWallPaintPlayer Create(Transform parent, FrontRoomsWallPaintBake bake, bool mirrored, Material wall, Materials materials)
    {
        var go = new GameObject("Wall damage " + bake.name + (mirrored ? " mirrored" : ""));
        go.SetActive(false);
        go.transform.SetParent(parent, false);
        var p = go.AddComponent<FrontRoomsWallPaintPlayer>();
        p.bake = bake;
        p.Mirrored = mirrored;
        p.materials = materials;
        p.block = new MaterialPropertyBlock();
        p.faces = new Material[FrontRoomsWallPaintBake.Tints];
        for (var i = 0; i < p.faces.Length; i++) p.faces[i] = new Material(wall) { name = wall.name + (i == 0 ? " (coming off)" : " (coming off, damp " + i + ")") };
        p.box = new Bounds(new Vector3(0f, .5f * bake.y1, .5f * bake.Reach), new Vector3(2f * bake.HalfWidth + .1f, bake.y1 + .2f, bake.Reach + .1f));
        p.shown = new float[bake.parts.Length];
        p.looseFrom = float.MaxValue;
        foreach (var q in bake.parts) if (q.mesh == 1) p.looseFrom = Mathf.Min(p.looseFrom, q.first);
        return p;
    }

    public override bool StepBuild()
    {
        switch (built++)
        {
            case 0: sheets[0] = Build(0, "Paint", materials.film); return false;
            case 1: sheets[1] = Build(1, "Loose paint", materials.back); return false;
            case 2: BuildUnder(); return true;
        }
        return true;
    }

    Sheet Build(int kind, string name, Material back)
    {
        var l = bake.layers[kind];
        int n = l.points, tints = FrontRoomsWallPaintBake.Tints, all = 0;
        foreach (var g in l.groups) all += g.Length;
        if (kind == 1) all *= 2;                                  // every sheet shows its back
        var sh = new Sheet
        {
            layer = l, kind = kind, at = new NativeArray<float3>(n, Allocator.Persistent), normals = new NativeArray<float3>(n, Allocator.Persistent), tangents = new NativeArray<float3>(n, Allocator.Persistent),
            verts = new NativeArray<Vert>(2 * n, Allocator.Persistent), uv = new NativeArray<float2>(2 * n, Allocator.Persistent), now = new NativeArray<int>(bake.parts.Length, Allocator.Persistent),
        };
        for (var i = 0; i < n; i++)
        {
            var p = new float3(l.rest[i], FrontRoomsWallPaintBake.Face);
            sh.at[i] = p;
            if (Mirrored) p.x = -p.x;
            sh.verts[i] = new Vert { position = p, nz = 32767, tx = 32767, tw = 32767 };
            sh.verts[n + i] = new Vert { position = p, nz = -32767, tx = (short)(Mirrored ? -32767 : 32767), tw = (short)(Mirrored ? 32767 : -32767) };
        }
        var index = new ushort[all];
        var mesh = new Mesh { name = name };
        mesh.MarkDynamic();
        mesh.SetVertexBufferParams(2 * n, Layout);
        mesh.SetIndexBufferParams(all, IndexFormat.UInt16);
        mesh.SetVertexBufferData(sh.verts, 0, 0, 2 * n, 0, Quiet);
        var parts = new SubMeshDescriptor[tints + 1];
        var at = 0;
        for (var g = 0; g < tints; g++)
        {
            parts[g] = new SubMeshDescriptor(at, l.groups[g].Length) { vertexCount = n, bounds = box };
            Copy(l.groups[g], index, ref at, Mirrored, 0);
        }
        var from = at;
        if (kind == 0) Copy(l.groups[tints], index, ref at, !Mirrored, n);
        else for (var g = 0; g < tints; g++) Copy(l.groups[g], index, ref at, !Mirrored, n);
        parts[tints] = new SubMeshDescriptor(from, at - from) { firstVertex = n, vertexCount = n, bounds = box };
        mesh.SetIndexBufferData(index, 0, 0, all, Quiet);
        mesh.subMeshCount = tints + 1;
        for (var i = 0; i <= tints; i++) mesh.SetSubMesh(i, parts[i], Quiet);
        mesh.bounds = box;
        sh.mesh = mesh;
        sh.renderer = Child(name, mesh);
        sh.renderer.sharedMaterials = new[] { faces[0], faces[1], faces[2], faces[3], back };
        return sh;
    }

    static void Copy(ushort[] from, ushort[] to, ref int at, bool turned, int plus)
    {
        for (var i = 0; i < from.Length; i += 3)
        {
            to[at++] = (ushort)(from[i] + plus);
            to[at++] = (ushort)(from[i + (turned ? 2 : 1)] + plus);
            to[at++] = (ushort)(from[i + (turned ? 1 : 2)] + plus);
        }
    }

    // What is under the paint never moves and keeps its place in the recording: one mesh, once.
    void BuildUnder()
    {
        var l = bake.layers[2];
        var v = new Vector3[l.points];
        var normals = new Vector3[l.points];
        var tangents = new Vector4[l.points];
        var uv = new Vector2[l.points];
        for (var i = 0; i < l.points; i++)
        {
            v[i] = new Vector3(Mirrored ? -l.rest[i].x : l.rest[i].x, l.rest[i].y, bake.depth[0]);
            normals[i] = Vector3.forward;
            tangents[i] = Mirrored ? new Vector4(-1f, 0f, 0f, -1f) : new Vector4(1f, 0f, 0f, 1f);
            uv[i] = l.rest[i];
        }
        for (var g = 0; g < l.groups.Length; g++) foreach (var i in l.groups[g]) v[i].z = bake.depth[g];
        under = new Mesh { name = "Under the paint", vertices = v, normals = normals, tangents = tangents, uv = uv, subMeshCount = l.groups.Length };
        for (var g = 0; g < l.groups.Length; g++)
        {
            var t = new ushort[l.groups[g].Length];
            var at = 0;
            Copy(l.groups[g], t, ref at, Mirrored, 0);
            under.SetIndices(t, MeshTopology.Triangles, g, false);
        }
        under.bounds = box;
        under.UploadMeshData(true);
        underRenderer = Child("Under the paint", under);
        underRenderer.sharedMaterials = new[] { materials.primer, materials.crack, materials.joint, materials.under };
    }

    public override void Place(FrontRoomsWallFrame where, Material wall, bool atEnd)
    {
        if (built < 3) throw new InvalidOperationException("wall damage: not built yet");
        Frame = where;
        transform.SetPositionAndRotation(new Vector3(where.origin.x, where.floorY, where.origin.z), Quaternion.LookRotation(where.normal, Vector3.up));
        Clock = atEnd ? bake.duration : 0f;
        nextMoment = atEnd ? bake.moments.Length : 0;
        Cleared = false;
        Placed = true;
        foreach (var f in faces)
        {
            f.CopyPropertiesFromMaterial(wall);
            f.EnableKeyword("_FR_MESH_UV");
            if (f.HasProperty(MeshUvId)) f.SetFloat(MeshUvId, 1f);
            if (f.HasProperty(SnapId)) f.SetFloat(SnapId, 1f);
        }
        dry = wall.HasProperty(ColorId) ? wall.GetColor(ColorId) : Color.white;
        damp = -1f;
        Tint();
        // what a shell wall's own block holds (FrontRoomsMapWorld.AddRenderer), so the grime under the ceiling runs on
        block.SetFloat(SnapId, 1f);
        block.SetFloat(CeilingId, where.ceilingY);
        var u0 = Vector3.Dot(where.origin, where.along);
        for (var k = 0; k < shown.Length; k++) shown[k] = Never;
        foreach (var sh in sheets)
        {
            sh.renderer.SetPropertyBlock(block);
            sh.renderer.shadowCastingMode = ShadowCastingMode.Off;
            sh.metres = new Metres { rest = sh.layer.restData, uv = sh.uv, u0 = u0, v0 = where.floorY, side = Mirrored ? -1f : 1f }.Schedule();
            Schedule(sh);
        }
        underRenderer.SetPropertyBlock(block);
        JobHandle.ScheduleBatchedJobs();
        coming = true;
    }

    void Show()
    {
        coming = false;
        foreach (var sh in sheets)
        {
            Finish(sh);
            sh.metres.Complete();
            sh.mesh.SetVertexBufferData(sh.uv, 0, 0, sh.uv.Length, 1, Quiet);
        }
        gameObject.SetActive(true);
    }

    public override void Tick(float dt, bool seen)
    {
        var t0 = Time.realtimeSinceStartupAsDouble;
        if (coming) Show();
        Clock = Mathf.Min(Clock + dt, bake.duration);
        for (; nextMoment < bake.moments.Length && bake.moments[nextMoment].time <= Clock; nextMoment++)
        {
            var m = bake.moments[nextMoment];
            Raise(transform.TransformPoint(new Vector3(Mirrored ? -m.at.x : m.at.x, m.at.y, .05f)), m.kind);
        }
        foreach (var sh in sheets)
        {
            Finish(sh);
            if (seen) Schedule(sh);
        }
        if (seen) Tint();
        JobHandle.ScheduleBatchedJobs();
        LastTickMs = (float)((Time.realtimeSinceStartupAsDouble - t0) * 1000.0);
    }

    // The damp comes through in the recording's first seconds, before anything cracks.
    void Tint()
    {
        var k = Mathf.SmoothStep(0f, 1f, (Clock - .5f) / 2f);
        if (k == damp) return;
        damp = k;
        for (var i = 0; i < faces.Length; i++)
        {
            if (!faces[i].HasProperty(ColorId)) return;
            var c = dry * Color.Lerp(Color.white, Wet, k * FrontRoomsWallPaintBake.Damp[i]);
            c.a = dry.a;
            faces[i].SetColor(ColorId, c);
        }
    }

    // The parts whose points are not where the clock has them.
    void Schedule(Sheet sh)
    {
        sh.count = 0;
        var parts = bake.parts;
        for (var k = 0; k < parts.Length; k++)
        {
            if (parts[k].mesh != sh.kind || shown[k] == Clock) continue;
            float from = Mathf.Min(shown[k], Clock), to = Mathf.Max(shown[k], Clock);
            var moved = from == Never || to > parts[k].first && from < parts[k].last || from < parts[k].born && to >= parts[k].born || parts[k].gone >= 0f && from < parts[k].gone && to >= parts[k].gone;
            if (moved) sh.now[sh.count++] = k;
            shown[k] = Clock;
        }
        if (sh.count == 0) return;
        sh.job = new Pose
        {
            parts = bake.partData, times = bake.timeData, points = bake.pointData, keys = bake.keyData, rims = bake.rimData, triangles = sh.layer.byPartData, rest = sh.layer.restData, now = sh.now,
            at = sh.at, normals = sh.normals, tangents = sh.tangents, verts = sh.verts, count = sh.count, size = sh.layer.points, time = Clock, mirrored = Mirrored, cleared = Cleared,
        }.Schedule();
        sh.running = true;
        if (sh.kind == 1 && Clock > looseFrom && sh.renderer.shadowCastingMode == ShadowCastingMode.Off) sh.renderer.shadowCastingMode = ShadowCastingMode.On;
    }

    static void Finish(Sheet sh)
    {
        if (!sh.running) return;
        sh.job.Complete();
        sh.running = false;
        sh.mesh.SetVertexBufferData(sh.verts, 0, 0, sh.verts.Length, 0, Quiet);
    }

    public override void JumpToEnd()
    {
        if (coming) Show();
        Clock = bake.duration;
        nextMoment = bake.moments.Length;
        Tint();
        Now();
    }

    public override void ClearLanded()
    {
        if (Cleared) return;
        Cleared = true;
        if (coming) Show();
        for (var k = 0; k < shown.Length; k++) if (bake.parts[k].falls) shown[k] = Never;
        Now();
    }

    void Now()
    {
        foreach (var sh in sheets)
        {
            Finish(sh);
            Schedule(sh);
            Finish(sh);
        }
    }

    public override void Hide()
    {
        foreach (var sh in sheets)
        {
            Finish(sh);
            sh.metres.Complete();
        }
        coming = false;
        Placed = false;
        gameObject.SetActive(false);
    }

    public override void Dispose()
    {
        if (disposed) return;
        disposed = true;
        foreach (var sh in sheets)
        {
            if (sh == null) continue;
            if (sh.running) sh.job.Complete();
            sh.metres.Complete();
            sh.at.Dispose();
            sh.normals.Dispose();
            sh.tangents.Dispose();
            sh.verts.Dispose();
            sh.uv.Dispose();
            sh.now.Dispose();
            if (sh.mesh != null) Destroy(sh.mesh);
        }
        if (faces != null) foreach (var f in faces) if (f != null) Destroy(f);
        if (under != null) Destroy(under);
    }
}
