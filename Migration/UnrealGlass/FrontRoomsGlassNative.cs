using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using Vertex = FrontRoomsGlassFractureMeshes.Vertex;

public static unsafe class FrontRoomsGlassNative
{
    const int AbiVersion = 1;

    sealed class Fracture
    {
        public FrontRoomsGlassFracture Pattern;
        public FrontRoomsGlassFractureMeshes Meshes;
        public ushort[] Teeth;
        public Shard[] Shards;
        public HullPoint[] Hull;
        public byte[] Json;

        public (Vertex[], ushort[]) Stage(int stage) => stage switch
        {
            1 => (Meshes.Stage1.Vertices, Meshes.Stage1.Indices),
            2 => (Meshes.Stage2.Vertices, Meshes.Stage2.Indices),
            3 => (Meshes.Stage2.Vertices, Teeth),
            _ => throw new ArgumentOutOfRangeException(nameof(stage))
        };
    }

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassAbiVersion")]
    public static int Version() => AbiVersion;

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassCreate")]
    public static nint Create(uint seed, double rootX, double rootY, double rotation, int side,
        int profileIndex, int band, float keyA, float keyB)
    {
        try
        {
            var profileName = profileIndex switch
            {
                0 => FrontRoomsGlassProfileData.Annealed6,
                1 => FrontRoomsGlassProfileData.Annealed6WebGL,
                2 => FrontRoomsGlassProfileData.Annealed6Cinematic,
                3 => FrontRoomsGlassProfileData.Tempered6,
                _ => throw new ArgumentOutOfRangeException(nameof(profileIndex))
            };
            var profile = FrontRoomsGlassProfileData.BuiltinShared(profileName);
            // GenerateAtRoot uses a thread cache whose result is normally reused.
            // Each native handle owns its own result to support concurrent panes.
            var pattern = FrontRoomsGlassFracturePattern.GenerateAtRoot(profile, seed, rootX, rootY,
                rotation, side, band == 0 ? "band" : "stop", new FrontRoomsGlassFracture());
            var meshes = new FrontRoomsGlassFractureMeshes();
            meshes.Begin(pattern, new FrontRoomsGlassFractureMeshes.Options { keyA = keyA, keyB = keyB, bevel = double.NaN });
            meshes.Finish();

            var teeth = new List<ushort>();
            for (var k = 0; k < meshes.PieceIds.Count; k++)
            {
                if (pattern.pieces[meshes.PieceIds[k]].kind != GlassPieceKind.Tooth) continue;
                AppendRange(meshes.PieceSides[k], meshes.Stage2.Indices, teeth);
            }
            for (var k = 0; k < meshes.PieceIds.Count; k++)
            {
                if (pattern.pieces[meshes.PieceIds[k]].kind != GlassPieceKind.Tooth) continue;
                AppendRange(meshes.PieceFaces[k], meshes.Stage2.Indices, teeth);
            }
            CollectShards(pattern, meshes, out var shards, out var hull);
            return GCHandle.ToIntPtr(GCHandle.Alloc(new Fracture
            {
                Pattern = pattern, Meshes = meshes, Teeth = teeth.ToArray(), Shards = shards, Hull = hull
            }));
        }
        catch
        {
            return 0;
        }
    }

    static void AppendRange(FrontRoomsGlassRTRange range, ushort[] indices, List<ushort> output)
    {
        for (var i = 0; i < range.indexCount; i++)
            output.Add(checked((ushort)(indices[range.indexStart + i] + range.baseVertex)));
    }

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassDestroy")]
    public static void Destroy(nint handle)
    {
        if (handle != 0) GCHandle.FromIntPtr(handle).Free();
    }

    static Fracture Result(nint handle) => (Fracture)GCHandle.FromIntPtr(handle).Target;

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassMeshSize")]
    public static int MeshSize(nint handle, int stage, int* vertices, int* indices)
    {
        if (handle == 0 || vertices == null || indices == null) return 0;
        try
        {
            var mesh = Result(handle).Stage(stage);
            *vertices = mesh.Item1.Length;
            *indices = mesh.Item2.Length;
            return 1;
        }
        catch
        {
            return 0;
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassReadMesh")]
    public static int ReadMesh(nint handle, int stage, Vertex* vertices, int vertexCapacity, ushort* indices,
        int indexCapacity)
    {
        if (handle == 0) return 0;
        try
        {
            var data = Result(handle).Stage(stage);
            if (vertexCapacity < data.Item1.Length || indexCapacity < data.Item2.Length ||
                (data.Item1.Length != 0 && vertices == null) || (data.Item2.Length != 0 && indices == null)) return 0;
            data.Item1.AsSpan().CopyTo(new Span<Vertex>(vertices, data.Item1.Length));
            data.Item2.AsSpan().CopyTo(new Span<ushort>(indices, data.Item2.Length));
            return 1;
        }
        catch
        {
            return 0;
        }
    }


    [StructLayout(LayoutKind.Sequential)]
    public struct Shard
    {
        public int Id, SideStart, SideCount, FaceStart, FaceCount, HullStart, HullCount, Wave;
        public float CenterX, CenterY, CenterZ, CentroidX, CentroidY, Area, Milliseconds, Speed;
    }

    [StructLayout(LayoutKind.Sequential)]
    public readonly struct HullPoint(float x, float y, float z)
    {
        public readonly float X = x, Y = y, Z = z;
    }

    static void CollectShards(FrontRoomsGlassFracture pattern, FrontRoomsGlassFractureMeshes meshes,
        out Shard[] shards, out HullPoint[] hull)
    {
        var all = new List<Shard>();
        var points = new List<HullPoint>();
        var polygon = new List<GlassV2>(32);
        var inset = new List<GlassV2>(32);
        for (var k = 0; k < meshes.PieceIds.Count; k++)
        {
            var pieceIndex = meshes.PieceIds[k];
            var piece = pattern.pieces[pieceIndex];
            if (piece.kind != GlassPieceKind.Shard) continue;
            var center = FrontRoomsGlassFractureMeshes.StagePoint(pattern, pieceIndex,
                new FrontRoomsGlassFractureMeshes.Vector3d(piece.centroid.x, piece.centroid.y, 0));
            var side = meshes.PieceSides[k];
            var face = meshes.PieceFaces[k];
            var start = points.Count;
            pattern.GetPoly(pieceIndex, polygon);
            FrontRoomsGlassFractureMeshes.InsetConvex(polygon, FrontRoomsGlassFractureMeshes.PieceInset, inset);
            var hullPolygon = inset.Count >= 3 ? inset : polygon;
            for (var sign = 1; sign >= -1; sign -= 2)
            {
                foreach (var point in hullPolygon)
                {
                    var pose = FrontRoomsGlassFractureMeshes.StagePoint(pattern, pieceIndex,
                        new FrontRoomsGlassFractureMeshes.Vector3d(point.x, point.y, sign * pattern.slabT * .5));
                    points.Add(new HullPoint((float)pose.x, (float)pose.y, (float)pose.z));
                }
            }
            all.Add(new Shard
            {
                Id = piece.id,
                SideStart = side.indexStart,
                SideCount = side.indexCount,
                FaceStart = face.indexStart,
                FaceCount = face.indexCount,
                HullStart = start,
                HullCount = points.Count - start,
                Wave = piece.releaseWave,
                CenterX = (float)center.x,
                CenterY = (float)center.y,
                CenterZ = (float)center.z,
                CentroidX = (float)piece.centroid.x,
                CentroidY = (float)piece.centroid.y,
                Area = (float)piece.area,
                Milliseconds = (float)(piece.hasRelease ? piece.releaseMs : 0.0),
                Speed = (float)(piece.hasRelease ? piece.releaseSpeed : 2.0)
            });
        }
        shards = all.ToArray();
        hull = points.ToArray();
    }

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassDebrisSize")]
    public static int DebrisSize(nint handle, int* shards, int* hullPoints)
    {
        if (handle == 0 || shards == null || hullPoints == null) return 0;
        var data = Result(handle);
        *shards = data.Shards.Length;
        *hullPoints = data.Hull.Length;
        return 1;
    }

    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassReadDebris")]
    public static int ReadDebris(nint handle, Shard* shards, int shardCapacity, HullPoint* hullPoints, int hullCapacity)
    {
        if (handle == 0) return 0;
        var data = Result(handle);
        if (shardCapacity < data.Shards.Length || hullCapacity < data.Hull.Length ||
            (data.Shards.Length != 0 && shards == null) || (data.Hull.Length != 0 && hullPoints == null)) return 0;
        data.Shards.AsSpan().CopyTo(new Span<Shard>(shards, data.Shards.Length));
        data.Hull.AsSpan().CopyTo(new Span<HullPoint>(hullPoints, data.Hull.Length));
        return 1;
    }
    [UnmanagedCallersOnly(EntryPoint = "FrontRoomsGlassReadPatternJson")]
    public static int ReadPatternJson(nint handle, byte* output, int capacity)
    {
        if (handle == 0) return -1;
        try
        {
            var fracture = Result(handle);
            var json = fracture.Json ??= Encoding.UTF8.GetBytes(FrontRoomsGlassFracturePattern.ToJson(fracture.Pattern));
            if (output != null && capacity >= json.Length)
                json.AsSpan().CopyTo(new Span<byte>(output, json.Length));
            return json.Length;
        }
        catch
        {
            return -1;
        }
    }
}
