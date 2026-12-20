using System;
using System.IO;
using System.IO.Compression;
using System.Text;
using UnityEngine;

/// <summary>
/// A recording of a wall coming apart, played back on a wall of the game (FrontRoomsWallDamage): wallpaper (FrontRoomsWallDamageBake) or the
/// office's paint (FrontRoomsWallPaintBake). Panel frame: x along the wall (cross(up, out of the wall)), y up from the floor, z out of the wall.
/// </summary>
public abstract class FrontRoomsWallRecording
{
    public struct Moment
    {
        public float time;
        /// <summary>0 it tears or cracks, 1 something has come down.</summary>
        public int kind;
        public Vector2 at;
    }

    public string name;
    /// <summary>Until nothing moves any more (s).</summary>
    public float duration;
    public Moment[] moments;

    /// <summary>The office's paint, not Level 0's wallpaper.</summary>
    public abstract bool Paint { get; }
    /// <summary>Half the stretch of wall it takes (m).</summary>
    public abstract float HalfWidth { get; }
    /// <summary>The height of the room it was recorded in (m).</summary>
    public abstract float Room { get; }
    /// <summary>How far what comes off stands out of the wall (m).</summary>
    public float Reach { get; protected set; }
    /// <summary>It holds only the end (phones, Reduce Motion).</summary>
    public bool EndOnly { get; protected set; }

    /// <summary>Main thread: a part of its keys to where the jobs read them; true when all are there.</summary>
    public abstract bool StepUpload();
    public abstract void Dispose();

    /// <summary>'FRWZ', int32 length, gzip.</summary>
    protected static byte[] Unpack(byte[] data, string name)
    {
        if (data == null || data.Length < 16 || Encoding.ASCII.GetString(data, 0, 4) != "FRWZ") throw new InvalidDataException("wall damage: " + name + " is no recording");
        var raw = new byte[BitConverter.ToInt32(data, 4)];
        using (var gz = new GZipStream(new MemoryStream(data, 8, data.Length - 8), CompressionMode.Decompress))
            for (int n = 0, got; n < raw.Length; n += got)
                if ((got = gz.Read(raw, n, raw.Length - n)) <= 0) throw new InvalidDataException("wall damage: " + name + " is cut short");
        return raw;
    }
}

/// <summary>One broken wall: a recording on a place of the map. FrontRoomsWallDamagePlayer plays the paper, FrontRoomsWallPaintPlayer the paint.</summary>
public abstract class FrontRoomsWallDamagePiece : MonoBehaviour
{
    public abstract FrontRoomsWallRecording Recording { get; }
    /// <summary>A tear or a landing came up in the recording (0 or 1; its place in the world). Raised whether it is seen or not.</summary>
    public event Action<Vector3, int> Broke;
    protected void Raise(Vector3 at, int kind) => Broke?.Invoke(at, kind);

    public bool Mirrored { get; protected set; }
    public bool Placed { get; protected set; }
    /// <summary>Its first picture is drawn (a frame after <see cref="Place"/>).</summary>
    public abstract bool Shown { get; }
    public bool Cleared { get; protected set; }
    /// <summary>The recording's second it is at; nothing moves any more.</summary>
    public float Clock { get; protected set; }
    public bool Still => Clock >= Recording.duration;
    public FrontRoomsWallFrame Frame { get; protected set; }
    /// <summary>The box everything stays in, local and in the world.</summary>
    protected Bounds box;
    public Bounds WorldBounds
    {
        get
        {
            var b = new Bounds(transform.TransformPoint(box.center), Vector3.zero);
            for (var i = 0; i < 8; i++)
                b.Encapsulate(transform.TransformPoint(box.center + Vector3.Scale(box.extents, new Vector3((i & 1) * 2 - 1, (i >> 1 & 1) * 2 - 1, (i >> 2) * 2 - 1))));
            return b;
        }
    }
    /// <summary>The main thread's time of the last <see cref="Tick"/> (ms; tools).</summary>
    public float LastTickMs { get; protected set; }

    /// <summary>Builds a part: call it once a frame until it returns true.</summary>
    public abstract bool StepBuild();
    /// <summary>On a wall, whole (until the clock runs it cannot be told from it), or <paramref name="atEnd"/> as it stays.</summary>
    public abstract void Place(FrontRoomsWallFrame where, Material wall, bool atEnd);
    /// <summary>Game time goes on. <paramref name="seen"/>: it may be in the picture; unseen, only the clock runs.</summary>
    public abstract void Tick(float dt, bool seen);
    /// <summary>To the end at once: the wall as it stays.</summary>
    public abstract void JumpToEnd();
    /// <summary>What lies on the floor is gone; the bare wall and what still hangs stay.</summary>
    public abstract void ClearLanded();
    /// <summary>Off the wall, back to the pool.</summary>
    public abstract void Hide();
    /// <summary>Frees what it holds. Unity calls OnDestroy only on an object that has been active once, so the driver calls this for every wall.</summary>
    public abstract void Dispose();

    void OnDestroy() => Dispose();

    protected MeshRenderer Child(string name, Mesh mesh)
    {
        var go = new GameObject(name);
        go.layer = gameObject.layer;
        go.transform.SetParent(transform, false);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
        return r;
    }
}
