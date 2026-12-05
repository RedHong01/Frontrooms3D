// The linked Unity mesh builder writes its arrays into this CPU buffer in
// place of UnityEngine.Mesh. The geometry builder itself is unchanged.
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using UnityEngine.Rendering;

namespace UnityEngine
{
    [StructLayout(LayoutKind.Sequential)]
    public readonly struct Vector2(float x, float y)
    {
        public readonly float x = x, y = y;
    }

    [StructLayout(LayoutKind.Sequential)]
    public readonly struct Vector3(float x, float y, float z)
    {
        public readonly float x = x, y = y, z = z;
        public static Vector3 zero => default;
    }

    [StructLayout(LayoutKind.Sequential)]
    public readonly struct Vector4(float x, float y, float z, float w)
    {
        public readonly float x = x, y = y, z = z, w = w;
    }

    [StructLayout(LayoutKind.Sequential)]
    public readonly struct Color32(byte red, byte green, byte blue, byte alpha)
    {
        public readonly byte r = red, g = green, b = blue, a = alpha;
    }

    public struct Matrix4x4
    {
        public float m03, m13, m23;
    }

    public static class Mathf
    {
        public static float Floor(float value) => MathF.Floor(value);
        public static int RoundToInt(float value) => (int)MathF.Round(value);
        public static int Clamp(int value, int minimum, int maximum) => Math.Clamp(value, minimum, maximum);
    }

    public readonly struct Bounds(Vector3 center, Vector3 size)
    {
        public readonly Vector3 Center = center, Size = size;
    }

    public static class Application
    {
        public static bool isPlaying => false;
    }

    public static class Object
    {
        public static void Destroy(Mesh mesh) => mesh.Clear();
        public static void DestroyImmediate(Mesh mesh) => mesh.Clear();
    }

    public sealed class Mesh
    {
        public string name;
        public int subMeshCount;
        public Bounds bounds;
        public FrontRoomsGlassFractureMeshes.Vertex[] Vertices { get; private set; } = [];
        public ushort[] Indices { get; private set; } = [];

        public void MarkDynamic() {}

        public void Clear()
        {
            Vertices = [];
            Indices = [];
        }

        public void SetVertexBufferParams(int count, VertexAttributeDescriptor[] _) =>
            Vertices = new FrontRoomsGlassFractureMeshes.Vertex[count];

        public void SetIndexBufferParams(int count, IndexFormat _) => Indices = new ushort[count];

        public void SetVertexBufferData(List<FrontRoomsGlassFractureMeshes.Vertex> vertices,
            int sourceStart, int destinationStart, int count, int stream, MeshUpdateFlags flags) =>
            vertices.CopyTo(sourceStart, Vertices, destinationStart, count);

        public void SetIndexBufferData(List<ushort> indices, int sourceStart,
            int destinationStart, int count, MeshUpdateFlags flags) =>
            indices.CopyTo(sourceStart, Indices, destinationStart, count);

        public void SetSubMesh(int index, SubMeshDescriptor subMesh, MeshUpdateFlags flags)
        {
            if (index != 0 || subMeshCount != 1 || subMesh.indexStart != 0 ||
                subMesh.indexCount != Indices.Length || subMesh.vertexCount != Vertices.Length)
                throw new InvalidOperationException("The Unity glass builder changed its mesh upload contract.");
        }
    }
}

namespace UnityEngine.Rendering
{
    public enum VertexAttribute { Position, Normal, Color, TexCoord0, TexCoord1 }
    public enum VertexAttributeFormat { Float32, UNorm8 }
    public enum IndexFormat { UInt16 }

    [Flags]
    public enum MeshUpdateFlags
    {
        DontRecalculateBounds = 1,
        DontValidateIndices = 2,
        DontNotifyMeshUsers = 4
    }

    public readonly struct VertexAttributeDescriptor(VertexAttribute attribute, VertexAttributeFormat format, int dimension)
    {
        public readonly VertexAttribute Attribute = attribute;
        public readonly VertexAttributeFormat Format = format;
        public readonly int Dimension = dimension;
    }

    public struct SubMeshDescriptor(int start, int count)
    {
        public int indexStart = start, indexCount = count, vertexCount;
        public UnityEngine.Bounds bounds;
    }
}

// The authoritative mesh builder's range describes one contiguous piece.
public struct FrontRoomsGlassRTRange
{
    public int indexStart, indexCount, baseVertex;
}
