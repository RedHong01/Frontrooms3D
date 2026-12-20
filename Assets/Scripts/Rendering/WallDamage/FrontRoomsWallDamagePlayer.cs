using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>Where a wall breaks: the middle of the stretch at the floor, along it (cross(up, normal)), out of it, and the room's height there.</summary>
public struct FrontRoomsWallFrame
{
    public Vector3 origin, along, normal;
    public float floorY, ceilingY;
}

/// <summary>
/// One wall whose paper comes off, played back from a recording (<see cref="FrontRoomsWallDamageBake"/>). It draws only what ever moves:
/// the paper's face (the wall's own material, with the wall's planar metres as UVs, so at rest it cannot be told from the wall behind it), its back (Resources/WallDamage/paper_back), and under them the bare board (paper_under).
/// Cost: while something moves and is seen, one Burst job a moving strip on the workers (positions between two keys, drawn at twice the
/// sheet's density so folds stay round, normals and tangents) and one vertex upload the frame after; otherwise the clock alone. Nothing is
/// allocated after <see cref="StepBuild"/>. The driver is FrontRoomsWallDamage.
/// </summary>
public sealed class FrontRoomsWallDamagePlayer : MonoBehaviour
{
    const float Face = .0015f, Board = .0007f;      // the paper's face and the bare board in front of the wall's own surface (m)
    const float ReliefFade = .5f;                   // loose paper keeps its print, not the relief of the board it was on (s)

    static readonly int MeshUvId = Shader.PropertyToID("_MeshUV"), SnapId = Shader.PropertyToID("_FR_PlanarSnap"), CeilingId = Shader.PropertyToID("_CeilingHeight"),
        ReliefId = Shader.PropertyToID("_SubstrateScale"), ReliefToneId = Shader.PropertyToID("_SubstrateShade");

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

    /// <summary>One strip's sheet at a moment: the keys' points, the rest of the sheet glued flat, drawn at twice its density.</summary>
    [BurstCompile(FloatMode = FloatMode.Fast)]
    struct Pose : IJob
    {
        [ReadOnly] public NativeArray<ushort> q, index;
        [ReadOnly] public NativeArray<int> drawn;      // the drawn grid's points, in the mesh's order
        public NativeArray<float3> sheet, fine;        // nx x ny; (2 nx - 1) x (2 ny - 1)
        [WriteOnly] public NativeArray<Vert> verts;    // the faces, then the backs
        public int nx, ny, points, keyA, keyB, rowFrom, rowTo;
        public float between, x0, foot;
        public float3 min, size;
        public bool mirrored;

        public void Execute()
        {
            int a = keyA * 3 * points, b = keyB * 3 * points;
            var k = size / 65535f;
            for (var m = 0; m < points; m++)
            {
                var pa = new float3(q[a + m], q[a + points + m], q[a + 2 * points + m]);
                var pb = new float3(q[b + m], q[b + points + m], q[b + 2 * points + m]);
                sheet[index[m]] = min + math.lerp(pa, pb, between) * k;
            }
            int cx = 2 * nx - 1, cy = 2 * ny - 1;
            // across, then up: a cubic through the sheet's points
            for (var r = rowFrom; r <= rowTo; r++)
            {
                int i = r * nx, o = 2 * r * cx;
                for (var c = 0; c < nx; c++) fine[o + 2 * c] = sheet[i + c];
                for (var c = 0; c < nx - 1; c++)
                {
                    float3 p = sheet[i + c], s = sheet[i + c + 1];
                    var before = c > 0 ? sheet[i + c - 1] : 2f * p - s;
                    var after = c < nx - 2 ? sheet[i + c + 2] : 2f * s - p;
                    fine[o + 2 * c + 1] = (9f * (p + s) - before - after) * .0625f;
                }
            }
            for (var r = rowFrom; r < rowTo; r++)
            {
                var o = (2 * r + 1) * cx;
                for (var c = 0; c < cx; c++)
                {
                    float3 p = fine[o - cx + c], s = fine[o + cx + c];
                    var before = r > rowFrom ? fine[o - 3 * cx + c] : 2f * p - s;
                    var after = r < rowTo - 1 ? fine[o + 3 * cx + c] : 2f * s - p;
                    fine[o + c] = (9f * (p + s) - before - after) * .0625f;
                }
            }
            for (var i = 2 * rowFrom * cx; i < (2 * rowTo + 1) * cx; i++)
            {
                var p = fine[i];
                fine[i] = new float3(p.x, math.max(p.y, .002f - foot), math.max(p.z, Face));   // never in the wall, never under the floor
            }
            int n = drawn.Length, lowest = 2 * rowFrom, highest = 2 * rowTo;
            for (var i = 0; i < n; i++)
            {
                int g = drawn[i], c = g % cx, r = g / cx;
                var du = fine[c < cx - 1 ? g + 1 : g] - fine[c > 0 ? g - 1 : g];
                var dv = fine[r < highest ? g + cx : g] - fine[r > lowest ? g - cx : g];
                var normal = math.normalizesafe(math.cross(du, dv), new float3(0f, 0f, 1f));
                var tangent = math.normalizesafe(du, new float3(1f, 0f, 0f));
                var p = fine[g];
                p.x += x0;
                p.y += foot;
                if (mirrored)
                {
                    p.x = -p.x;
                    normal.x = -normal.x;
                    tangent = new float3(tangent.x, -tangent.y, -tangent.z);   // the wall's u still grows along the wall
                }
                var sn = math.round(normal * 32767f);
                var st = math.round(tangent * 32767f);
                var v = new Vert { position = p, nx = (short)sn.x, ny = (short)sn.y, nz = (short)sn.z, tx = (short)st.x, ty = (short)st.y, tz = (short)st.z, tw = 32767 };
                verts[i] = v;
                v.nx = (short)-v.nx;
                v.ny = (short)-v.ny;
                v.nz = (short)-v.nz;
                v.tw = -32767;
                verts[n + i] = v;
            }
        }
    }

    /// <summary>The drawn points' places on the wall in the wall shader's planar metres (u along it, v the height): the print runs on.</summary>
    [BurstCompile]
    struct Metres : IJob
    {
        [ReadOnly] public NativeArray<int> drawn;
        [WriteOnly] public NativeArray<float2> uv;
        public int across;
        public float u0, v0, dx, dy;

        public void Execute()
        {
            for (var i = 0; i < drawn.Length; i++)
            {
                var at = new float2(u0 + drawn[i] % across * dx, v0 + drawn[i] / across * dy);
                uv[i] = at;
                uv[drawn.Length + i] = at;
            }
        }
    }

    sealed class Sheet
    {
        public FrontRoomsWallDamageBake.Strip strip;
        public NativeArray<float3> sheet, fine;
        public NativeArray<Vert> verts;
        public NativeArray<float2> uv;
        public int key;
        public Mesh mesh;
        public MeshRenderer renderer;
        public Material face;
        public Material[] materials;
        public JobHandle job, metres;
        public bool running, stale, shadow;
        public float shown = -1f;         // the clock its vertices show
    }

    FrontRoomsWallDamageBake bake;
    readonly List<Sheet> sheets = new List<Sheet>();
    Mesh board;
    MeshRenderer boardRenderer;
    MaterialPropertyBlock block;
    Bounds panelBounds;
    FrontRoomsWallFrame frame;
    Vector2[] boardUv, boardAt;
    Material paperMaterial, backMaterial, boardMaterial;
    bool mirrored;
    int built, nextMoment;
    bool coming, disposed;
    float clock, reliefScale, reliefTone;

    /// <summary>A tear or a strip landing came up in the recording (0 or 1; its place in the world). Raised whether it is seen or not.</summary>
    public event Action<Vector3, int> Broke;

    public FrontRoomsWallDamageBake Bake => bake;
    public bool Mirrored => mirrored;
    public bool Ready { get; private set; }
    public bool Placed { get; private set; }
    /// <summary>Its first picture is drawn (a frame after <see cref="Place"/>).</summary>
    public bool Shown => Placed && !coming;
    public bool Cleared { get; private set; }
    /// <summary>The recording's second it is at.</summary>
    public float Clock => clock;
    /// <summary>Nothing moves any more.</summary>
    public bool Still => clock >= bake.duration;
    public FrontRoomsWallFrame Frame => frame;
    /// <summary>The box everything stays in, world.</summary>
    public Bounds WorldBounds
    {
        get
        {
            var b = new Bounds(transform.TransformPoint(panelBounds.center), Vector3.zero);
            for (var i = 0; i < 8; i++)
                b.Encapsulate(transform.TransformPoint(panelBounds.center + Vector3.Scale(panelBounds.extents, new Vector3((i & 1) * 2 - 1, (i >> 1 & 1) * 2 - 1, (i >> 2) * 2 - 1))));
            return b;
        }
    }

    /// <summary>The main thread's time of the last <see cref="Tick"/> (ms; tools).</summary>
    public float LastTickMs { get; private set; }

    /// <param name="paper">Any wallpaper of the zone: its copies for the strips are made ahead, the wall's own values come with <see cref="Place"/>.</param>
    public static FrontRoomsWallDamagePlayer Create(Transform parent, FrontRoomsWallDamageBake bake, bool mirrored, Material paper, Material back, Material board)
    {
        var go = new GameObject("Wall damage " + bake.name + (mirrored ? " mirrored" : ""));
        go.SetActive(false);
        go.transform.SetParent(parent, false);
        var p = go.AddComponent<FrontRoomsWallDamagePlayer>();
        p.bake = bake;
        p.mirrored = mirrored;
        p.paperMaterial = paper;
        p.backMaterial = back;
        p.boardMaterial = board;
        p.block = new MaterialPropertyBlock();
        p.panelBounds = new Bounds(new Vector3(0f, .5f * (bake.foot + bake.height), .5f * bake.Reach), new Vector3(2f * bake.HalfWidth + .1f, bake.height + .1f, bake.Reach + .1f));
        return p;
    }

    /// <summary>Builds one strip (or the board): call it once a frame until it returns true.</summary>
    public bool StepBuild()
    {
        if (Ready) return true;
        if (built < bake.strips.Length) BuildSheet(bake.strips[built]);
        else BuildBoard();
        built++;
        Ready = built > bake.strips.Length;
        return Ready;
    }

    void BuildSheet(FrontRoomsWallDamageBake.Strip s)
    {
        int nx = s.nx, ny = s.ny, n = s.drawn.Length, t = s.faces.Length / 2;
        var sh = new Sheet
        {
            strip = s, sheet = new NativeArray<float3>(s.rest, Allocator.Persistent), fine = new NativeArray<float3>((2 * nx - 1) * (2 * ny - 1), Allocator.Persistent),
            verts = new NativeArray<Vert>(2 * n, Allocator.Persistent, NativeArrayOptions.UninitializedMemory), uv = new NativeArray<float2>(2 * n, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
        };
        sh.mesh = new Mesh { name = "Wallpaper strip " + s.role };
        sh.mesh.MarkDynamic();
        sh.mesh.SetVertexBufferParams(2 * n, Layout);
        sh.mesh.SetIndexBufferParams(2 * t, IndexFormat.UInt16);
        sh.mesh.SetIndexBufferData(mirrored ? s.facesMirrored : s.faces, 0, 0, 2 * t, Quiet);
        sh.mesh.subMeshCount = 2;
        sh.mesh.SetSubMesh(0, new SubMeshDescriptor(0, t) { vertexCount = n, bounds = panelBounds }, Quiet);
        sh.mesh.SetSubMesh(1, new SubMeshDescriptor(t, t) { firstVertex = n, vertexCount = n, bounds = panelBounds }, Quiet);
        sh.mesh.bounds = panelBounds;
        sh.renderer = Child("Strip " + s.role, sh.mesh);
        sh.face = new Material(paperMaterial) { name = paperMaterial.name + " (coming off)" };
        sh.materials = new[] { sh.face, backMaterial };
        sh.renderer.sharedMaterials = sh.materials;
        sheets.Add(sh);
    }

    void BuildBoard()
    {
        var at = bake.board;
        int n = at.Length / 2;
        boardAt = new Vector2[4 * n];
        boardUv = new Vector2[4 * n];
        var v = new Vector3[4 * n];
        var normals = new Vector3[4 * n];
        var tangents = new Vector4[4 * n];
        var tri = new int[6 * n];
        for (var i = 0; i < n; i++)
        {
            Vector2 a = at[2 * i], b = at[2 * i + 1];
            for (var k = 0; k < 4; k++)
            {
                var p = new Vector2((k & 1) == 0 ? a.x : b.x, (k & 2) == 0 ? a.y : b.y);
                if (mirrored) p.x = -p.x;
                boardAt[4 * i + k] = p;
                v[4 * i + k] = new Vector3(p.x, p.y, Board);
                normals[4 * i + k] = Vector3.forward;
                tangents[4 * i + k] = new Vector4(1f, 0f, 0f, 1f);
            }
            int o = 4 * i, j = 6 * i;
            tri[j] = o; tri[j + 1] = o + (mirrored ? 2 : 1); tri[j + 2] = o + (mirrored ? 1 : 2);
            tri[j + 3] = o + 1; tri[j + 4] = o + (mirrored ? 2 : 3); tri[j + 5] = o + (mirrored ? 3 : 2);
        }
        board = new Mesh { name = "Bare board" };
        board.vertices = v;
        board.normals = normals;
        board.tangents = tangents;
        board.uv = boardUv;
        board.triangles = tri;
        board.bounds = panelBounds;
        boardRenderer = Child("Bare board", board);
        boardRenderer.sharedMaterial = boardMaterial;
    }

    MeshRenderer Child(string name, Mesh mesh)
    {
        var go = new GameObject(name);
        go.layer = gameObject.layer;
        go.transform.SetParent(transform, false);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.shadowCastingMode = ShadowCastingMode.Off;
        return r;
    }

    /// <summary>On a wall, whole (until the clock runs it cannot be told from it), or <paramref name="atEnd"/> as it stays.</summary>
    public void Place(FrontRoomsWallFrame where, Material wall, bool atEnd)
    {
        if (!Ready) throw new InvalidOperationException("wall damage: not built yet");
        frame = where;
        transform.SetPositionAndRotation(new Vector3(where.origin.x, where.floorY, where.origin.z), Quaternion.LookRotation(where.normal, Vector3.up));
        clock = atEnd ? bake.duration : 0f;
        nextMoment = atEnd ? bake.moments.Length : 0;
        Cleared = false;
        Placed = true;
        // the wall shader's planar metres: u along the wall, v the height
        var u0 = Vector3.Dot(where.origin, where.along);
        foreach (var sh in sheets)
        {
            sh.face.CopyPropertiesFromMaterial(wall);
            sh.face.EnableKeyword("_FR_MESH_UV");
            if (sh.face.HasProperty(MeshUvId)) sh.face.SetFloat(MeshUvId, 1f);
            if (sh.face.HasProperty(SnapId)) sh.face.SetFloat(SnapId, 1f);
            sh.renderer.shadowCastingMode = ShadowCastingMode.Off;
            sh.renderer.enabled = true;
            int cx = 2 * sh.strip.nx - 1;
            float dx = bake.width / (cx - 1), side = mirrored ? -1f : 1f;
            sh.metres = new Metres
            {
                drawn = sh.strip.drawnData, uv = sh.uv, across = cx, u0 = u0 + side * sh.strip.x0, v0 = where.floorY + bake.foot, dx = side * dx, dy = bake.height / (2 * sh.strip.ny - 2),
            }.Schedule();
            sh.key = 0;
            sh.shown = -1f;
            sh.stale = true;
            sh.shadow = false;
        }
        reliefScale = wall.HasProperty(ReliefId) ? wall.GetFloat(ReliefId) : 0f;
        reliefTone = wall.HasProperty(ReliefToneId) ? wall.GetFloat(ReliefToneId) : 0f;
        for (var i = 0; i < boardUv.Length; i++) boardUv[i] = new Vector2(u0 + boardAt[i].x, where.floorY + boardAt[i].y);
        board.uv = boardUv;
        // what a shell wall's own block holds (FrontRoomsMapWorld.AddRenderer), so the grime under the ceiling runs on; the snap keeps
        // the shader's frame of a tilted piece steady
        block.SetFloat(SnapId, 1f);
        block.SetFloat(CeilingId, where.ceilingY);
        foreach (var sh in sheets) sh.renderer.SetPropertyBlock(block);
        boardRenderer.SetPropertyBlock(block);
        // its first picture comes from the workers; the next Tick shows it, lying on the wall
        foreach (var sh in sheets) Schedule(sh);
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

    /// <summary>Game time goes on. <paramref name="seen"/>: it may be in the picture; unseen, only the clock runs.</summary>
    public void Tick(float dt, bool seen)
    {
        var t0 = Time.realtimeSinceStartupAsDouble;
        if (coming) Show();
        clock = Mathf.Min(clock + dt, bake.duration);
        for (; nextMoment < bake.moments.Length && bake.moments[nextMoment].time <= clock; nextMoment++)
        {
            var m = bake.moments[nextMoment];
            Broke?.Invoke(transform.TransformPoint(new Vector3(mirrored ? -m.at.x : m.at.x, m.at.y, .05f)), m.kind);
        }
        foreach (var sh in sheets)
        {
            if (sh.running) Finish(sh);
            if (Cleared && sh.strip.falls) continue;
            if (!seen) continue;
            if (!sh.stale && Covers(sh.strip, sh.shown, clock)) continue;
            Schedule(sh);
        }
        JobHandle.ScheduleBatchedJobs();
        LastTickMs = (float)((Time.realtimeSinceStartupAsDouble - t0) * 1000.0);
    }

    // Nothing of the strip moves between the two moments.
    static bool Covers(FrontRoomsWallDamageBake.Strip s, float from, float to)
    {
        if (from == to) return true;
        float first = s.times[0], last = s.times[s.keys - 1];
        return from >= last || to <= first;
    }

    void Schedule(Sheet sh)
    {
        var s = sh.strip;
        var t = clock;
        while (sh.key > 0 && s.times[sh.key] > t) sh.key--;
        while (sh.key < s.keys - 2 && s.times[sh.key + 1] <= t) sh.key++;
        var b = Mathf.Min(sh.key + 1, s.keys - 1);
        var span = s.times[b] - s.times[sh.key];
        sh.job = new Pose
        {
            q = s.keyData, index = s.pointData, drawn = s.drawnData, sheet = sh.sheet, fine = sh.fine, verts = sh.verts, nx = s.nx, ny = s.ny, points = s.points,
            keyA = sh.key, keyB = b, rowFrom = s.rowFrom, rowTo = s.rowTo, between = span > 1e-5f ? Mathf.Clamp01((t - s.times[sh.key]) / span) : 1f,
            x0 = s.x0, foot = bake.foot, min = s.min, size = s.size, mirrored = mirrored,
        }.Schedule();
        sh.running = true;
        sh.stale = false;
        sh.shown = t;
        // it stands off the wall from its first release on; the strip that comes down leaves the board's relief behind
        if (!sh.shadow && t > s.times[0]) { sh.shadow = true; sh.renderer.shadowCastingMode = ShadowCastingMode.On; }
        if (s.run < 0f) return;
        var loose = 1f - Mathf.Clamp01((t - s.run) / ReliefFade);
        sh.face.SetFloat(ReliefId, reliefScale * loose);
        sh.face.SetFloat(ReliefToneId, reliefTone * loose);
    }

    static void Finish(Sheet sh)
    {
        if (!sh.running) return;
        sh.job.Complete();
        sh.running = false;
        sh.mesh.SetVertexBufferData(sh.verts, 0, 0, sh.verts.Length, 0, Quiet);
    }

    /// <summary>To the end at once: the wall as it stays.</summary>
    public void JumpToEnd()
    {
        if (coming) Show();
        clock = bake.duration;
        nextMoment = bake.moments.Length;
        foreach (var sh in sheets)
        {
            Finish(sh);
            Schedule(sh);
            Finish(sh);
        }
    }

    /// <summary>What lies on the floor is gone; the stripped wall and what still hangs stay.</summary>
    public void ClearLanded()
    {
        if (Cleared) return;
        Cleared = true;
        foreach (var sh in sheets)
        {
            if (sh.strip.falls) sh.renderer.enabled = false;
        }
    }

    /// <summary>Off the wall, back to the pool.</summary>
    public void Hide()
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

    void OnDestroy() => Dispose();

    /// <summary>Frees what it holds. Unity calls OnDestroy only on an object that has been active once, so the driver calls this for every wall.</summary>
    public void Dispose()
    {
        if (disposed) return;
        disposed = true;
        foreach (var sh in sheets)
        {
            if (sh.running) sh.job.Complete();
            sh.metres.Complete();
            sh.sheet.Dispose();
            sh.fine.Dispose();
            sh.verts.Dispose();
            sh.uv.Dispose();
            if (sh.mesh != null) Destroy(sh.mesh);
            if (sh.face != null) Destroy(sh.face);
        }
        sheets.Clear();
        if (board != null) Destroy(board);
    }
}
