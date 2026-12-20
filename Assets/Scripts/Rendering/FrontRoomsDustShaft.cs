using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Dust in lamp light (技术美术调研 row 9, research/tech_art/20_ranked_changes.md 3.9; Red 2026-11-04 12:49 in its chat,
/// "全部按推荐": the corridor's 60 additive beams go, and depth- and view-angle-faded shafts come back only in the room
/// families that want dust). A shaft is a box below a lamp's lens that the lamp's light fills: its shader
/// (Resources/Rendering/FrontRoomsDustShaft) marches the view ray through the box in a few jittered steps and stops at the
/// scene depth, so the dust ends softly where the floor, a desk or a wall begins; it is brightest just under the lens,
/// spreads from the lens's rectangle with a smooth tail (no flat side, so nothing shows edge-on), glows most when the eye
/// looks toward the lamp, drifts slowly in thin layers, and fades to nothing inside the box. 1990 office air: faint; dust
/// in lamp light seen from eye height, never a cone of fog.
/// One material for every shaft and no MaterialPropertyBlock: the lamp's colour, level and a seed ride in the renderer's
/// shader user value (MeshRenderer.SetShaderUserValue), so shafts stay in the SRP Batcher, one SetPass for all of them. The
/// box sizes ride in the shared mesh (one per lamp shape). Nothing is built until something asks for dust: the stream's
/// rooms through FrontRoomsRoomStream.SetRoomDust (no room family asks today); other lamps (a vignette's own fixtures) can
/// use Build and Drive directly. WebGL builds none (its own track). Handhelds march fewer steps.
/// Handhelds also draw a shaft whose box the camera is outside by its near faces, depth-tested, so a shaft behind a wall or
/// a shut door is rejected before its march runs, with the same dust (row H13: the block at the end).
/// </summary>
public static class FrontRoomsDustShaft
{
    public const string ShaderResource = "Rendering/FrontRoomsDustShaft";
    /// <summary>The 2'x4' troffer's lens (L03, FrontRoomsTrofferKit), half sizes across (x) and along (z), metres.</summary>
    public const float TrofferLensHalfX = .27f, TrofferLensHalfZ = .56f;
    /// <summary>The 2'x2' troffer's lens (L11, FrontRoomsTrofferKit.BuildSquare: 0.510 x 0.524 m), half sizes as L03's are taken
    /// (15 mm past the lens's edge): Q2 hangs one shaft under each L11 of a pair (A111), not one L03 box over both.</summary>
    public const float SquareLensHalfX = .27f, SquareLensHalfZ = .27f;
    /// <summary>How far below a troffer's lens its shaft's box reaches: 1.7 m, to about 1.2 m above the floor (ceiling
    /// 2.9 m; the light has fallen to a tenth at eye height).</summary>
    public const float TrofferShaftLength = 1.7f;
    // Sideways the lit dust spreads from the lens's rectangle with a tail whose width is 5 cm at the lens and grows 24 cm a
    // metre down; the box holds the tail to 2.2 widths, where it is down to 4 % (the shader fades it to 0 at the box).
    const float Spread = .24f, BlurAtLens = .05f, BoxReach = 2.2f;
    const int NoiseSize = 32;

    static Material material;
    static Texture3D noise;
    static bool missing;
    static readonly Dictionary<long, Mesh> meshes = new Dictionary<long, Mesh>();

    /// <summary>False on WebGL players: no shaft is built there.</summary>
    public static bool Supported
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return false;
#else
            return SystemInfo.supports3DTextures;
#endif
        }
    }

    /// <summary>The one material every shaft shares (null when the shader is missing or on WebGL).</summary>
    public static Material Material
    {
        get
        {
            if (material != null || missing || !Supported) return material;
            var shader = Resources.Load<Shader>(ShaderResource);
            if (shader == null || !shader.isSupported)
            {
                missing = true;
                Debug.LogWarning("[FrontRooms3D] FrontRooms/DustShaft is unavailable; rooms stay without dust shafts.");
                return null;
            }
            // Queue 3100: after the other transparents, so the shafts draw back to back (one SRP batch, one SetPass) instead
            // of being sorted among the glass and signs (each break a SetPass); the dust only adds light, so order does not
            // change what it adds.
            material = new Material(shader) { name = "FrontRooms / dust shaft", renderQueue = 3100 };
            material.SetTexture("_DustNoise", Noise());
            // Handhelds: fewer steps (the dust is smooth along the ray and the shafts are faint; the jitter hides the steps).
            if (FrontRoomsHandheld.Active) material.SetFloat("_Steps", 5f);
            return material;
        }
    }

    /// <summary>
    /// A shaft below a lens: a child of <paramref name="parent"/> at <paramref name="lensCentre"/> (the lens face's centre,
    /// parent space), running <paramref name="length"/> metres down the parent's -Y. Built switched off: Drive lights it.
    /// Returns null (nothing built) on WebGL or without the shader.
    /// </summary>
    public static MeshRenderer Build(Transform parent, Vector3 lensCentre, float lensHalfX, float lensHalfZ, float length, string name)
    {
        var shared = Material;
        if (shared == null || parent == null) return null;
        var go = new GameObject(string.IsNullOrEmpty(name) ? "dust shaft" : name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = lensCentre;
        go.AddComponent<MeshFilter>().sharedMesh = ShaftMesh(lensHalfX, lensHalfZ, length);
        var renderer = go.AddComponent<MeshRenderer>();
        renderer.sharedMaterial = shared;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        renderer.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        renderer.SetShaderUserValue(0u);
        renderer.enabled = false;
        if (FrontRoomsHandheld.Active) Register(renderer);
        return renderer;
    }

    /// <summary>
    /// The shader user value for a shaft: its lamp's colour (a tint up to 1, RGB565 in linear), its level (0..1: the
    /// lamp's output times the room's dust, 8 bit) and a per-shaft seed (0..255) that keeps neighbouring shafts' dust apart.
    /// A level under half a step packs as 0 (off).
    /// </summary>
    public static uint Pack(Color color, float level, int seed)
    {
        var step = Mathf.RoundToInt(Mathf.Clamp01(level) * 255f);
        if (step <= 0) return 0u;
        var c = color.linear;
        var r = (uint)Mathf.RoundToInt(Mathf.Clamp01(c.r) * 31f);
        var g = (uint)Mathf.RoundToInt(Mathf.Clamp01(c.g) * 63f);
        var b = (uint)Mathf.RoundToInt(Mathf.Clamp01(c.b) * 31f);
        return (r << 27) | (g << 21) | (b << 16) | ((uint)step << 8) | ((uint)seed & 255u);
    }

    /// <summary>Writes a packed value (Pack) to a shaft; drawn only while its level is above 0.</summary>
    public static void Drive(MeshRenderer shaft, uint packed)
    {
        if (shaft == null) return;
        shaft.SetShaderUserValue(packed);
        shaft.enabled = ((packed >> 8) & 255u) != 0u;
    }

    // The dust: a 32^3 tiling value noise (two octaves, 8 and 16 cells a tile), made once on the CPU (about 0.3 M hash
    // steps, a few ms) the first time a room asks for dust; 32 KB, R8, repeat, bilinear. No asset, no download.
    static Texture3D Noise()
    {
        if (noise != null) return noise;
        var n = NoiseSize;
        var data = new byte[n * n * n];
        for (var z = 0; z < n; z++)
            for (var y = 0; y < n; y++)
                for (var x = 0; x < n; x++)
                {
                    var v = .62f * Octave(x, y, z, 4, 17) + .38f * Octave(x, y, z, 2, 101);
                    data[(z * n + y) * n + x] = (byte)Mathf.RoundToInt(Mathf.Clamp01(v) * 255f);
                }
        noise = new Texture3D(n, n, n, TextureFormat.R8, false)
        {
            name = "FrontRooms / dust noise",
            wrapMode = TextureWrapMode.Repeat,
            filterMode = FilterMode.Bilinear,
            anisoLevel = 0,
            hideFlags = HideFlags.DontSave
        };
        noise.SetPixelData(data, 0);
        noise.Apply(false, true);
        return noise;
    }

    // Value noise on a lattice of NoiseSize / period cells that wraps, smoothstepped between cells.
    static float Octave(int x, int y, int z, int period, int salt)
    {
        var cells = NoiseSize / period;
        int ix = x / period, iy = y / period, iz = z / period;
        float fx = (x % period) / (float)period, fy = (y % period) / (float)period, fz = (z % period) / (float)period;
        fx = fx * fx * (3f - 2f * fx); fy = fy * fy * (3f - 2f * fy); fz = fz * fz * (3f - 2f * fz);
        int x1 = (ix + 1) % cells, y1 = (iy + 1) % cells, z1 = (iz + 1) % cells;
        var a = Mathf.Lerp(Mathf.Lerp(Lattice(ix, iy, iz, salt), Lattice(x1, iy, iz, salt), fx), Mathf.Lerp(Lattice(ix, y1, iz, salt), Lattice(x1, y1, iz, salt), fx), fy);
        var b = Mathf.Lerp(Mathf.Lerp(Lattice(ix, iy, z1, salt), Lattice(x1, iy, z1, salt), fx), Mathf.Lerp(Lattice(ix, y1, z1, salt), Lattice(x1, y1, z1, salt), fx), fy);
        return Mathf.Lerp(a, b, fz);
    }

    static float Lattice(int x, int y, int z, int salt)
    {
        unchecked
        {
            var h = (uint)(x * 73856093) ^ (uint)(y * 19349663) ^ (uint)(z * 83492791) ^ (uint)(salt * 668265263);
            h ^= h >> 13;
            h *= 0x5bd1e995u;
            h ^= h >> 15;
            return (h & 0xffffu) / 65535f;
        }
    }

    // One closed box per lamp shape, its far faces drawn by the shader (Cull Front). The shape rides in every vertex:
    // uv0 = (lens half x, lens half z, length, spread), uv1 = (box half x, box half z, blur width at the lens, 0).
    static Mesh ShaftMesh(float lensHalfX, float lensHalfZ, float length)
    {
        var key = ((long)Mathf.RoundToInt(lensHalfX * 1000f) << 40) ^ ((long)Mathf.RoundToInt(lensHalfZ * 1000f) << 20) ^ Mathf.RoundToInt(length * 1000f);
        Mesh mesh;
        if (meshes.TryGetValue(key, out mesh) && mesh != null) return mesh;
        var reach = BoxReach * (BlurAtLens + Spread * length);
        var bx = lensHalfX + reach;
        var bz = lensHalfZ + reach;
        var corners = new Vector3[8];
        for (var i = 0; i < 8; i++)
            corners[i] = new Vector3((i & 1) == 0 ? -bx : bx, (i & 2) == 0 ? -length : 0f, (i & 4) == 0 ? -bz : bz);
        // Faces as corner quads; each triangle wound clockwise seen from outside (Unity's front face), checked below.
        int[][] faces =
        {
            new[] { 0, 2, 3, 1 }, // -Z
            new[] { 5, 7, 6, 4 }, // +Z
            new[] { 4, 6, 2, 0 }, // -X
            new[] { 1, 3, 7, 5 }, // +X
            new[] { 0, 1, 5, 4 }, // -Y (bottom)
            new[] { 2, 6, 7, 3 }, // +Y (lens plane)
        };
        var tris = new List<int>(36);
        var centre = new Vector3(0f, -length * .5f, 0f);
        for (var f = 0; f < faces.Length; f++)
        {
            var q = faces[f];
            var a = corners[q[0]];
            var n = Vector3.Cross(corners[q[1]] - a, corners[q[2]] - a);
            var outward = (a + corners[q[2]]) * .5f - centre;
            if (Vector3.Dot(n, outward) >= 0f) tris.AddRange(new[] { q[0], q[1], q[2], q[0], q[2], q[3] });
            else tris.AddRange(new[] { q[0], q[2], q[1], q[0], q[3], q[2] });
        }
        var shape = new Vector4(lensHalfX, lensHalfZ, length, Spread);
        var shape2 = new Vector4(bx, bz, BlurAtLens, 0f);
        var uv0 = new List<Vector4>(8);
        var uv1 = new List<Vector4>(8);
        for (var i = 0; i < 8; i++) { uv0.Add(shape); uv1.Add(shape2); }
        mesh = new Mesh { name = "Dust shaft box " + lensHalfX.ToString("0.00") + " x " + lensHalfZ.ToString("0.00") + " x " + length.ToString("0.00") };
        mesh.SetVertices(corners);
        mesh.SetUVs(0, uv0);
        mesh.SetUVs(1, uv1);
        mesh.SetTriangles(tris, 0);
        mesh.RecalculateBounds();
        mesh.UploadMeshData(true);
        meshes[key] = mesh;
        return mesh;
    }

    // ------------------------------------------------------------------ handhelds: a shaft seen from outside its box (row H13)
    //
    // research/tech_art/50_handheld.md row H13 (Red 2026-12-10, every row as recommended). Material draws a shaft's far faces
    // with no depth test, the one way a camera inside the box still sees it once; so every shaft in view runs its march, also
    // one behind a wall or a shut door, where the march adds 0. On handhelds a camera outside a shaft's box, grown by the reach
    // of its near plane, draws the shaft with Outside instead: the same shader and values, near faces (Cull Back), ZTest
    // LEqual, so a shaft behind the scene is rejected by the depth test before its march runs. The dust is the same: outside
    // a convex box every view ray enters through a near face in front of the camera, the fragment marches the same segment of
    // its own pixel's ray, and a near face behind the scene depth is exactly the case where the march adds nothing (b <= a);
    // the dust is 0 on the box's faces, so the depth test's precision at a contact line adds nothing either. Only a box wholly
    // nearer than the far plane goes Outside (with Material its far faces past the far plane draw nothing). Every shaft built
    // while FrontRoomsHandheld.Active registers here, the air's (FrontRoomsAir.Dust) and the stream's alike; before a game or
    // scene-view camera culls, every live shaft gets the material that camera needs, assigned only when it changes. Other
    // cameras (reflection probes, water mirrors, previews), orthographic, oblique or mirrored ones, and Active false get
    // Material back. The desktop registers nothing, so nothing here runs there.

    sealed class Registered
    {
        public MeshRenderer renderer;
        public Transform transform;
        public Vector3 min, max;    // the box in the shaft's own space (its mesh's bounds)
        public bool outside;        // drawn with Outside now
    }

    // Metres added to the near plane's reach (rounding, a camera nudged after the test) and kept from the far plane.
    const float Slack = .05f;
    static List<Registered> registry;
    static Material outside;
    static int outsideCount, outsideFrame = -1, layers;
    static bool hooked;

    static void Register(MeshRenderer renderer)
    {
        var filter = renderer.GetComponent<MeshFilter>();
        if (filter == null || filter.sharedMesh == null) return;
        var box = filter.sharedMesh.bounds;
        if (registry == null) registry = new List<Registered>(128);
        registry.Add(new Registered { renderer = renderer, transform = renderer.transform, min = box.min, max = box.max });
        layers |= 1 << renderer.gameObject.layer;
        if (hooked) return;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        hooked = true;
    }

    // Before the camera culls: every live shaft gets Outside while this camera is outside its grown box, else Material.
    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (camera == null || registry == null || (camera.cullingMask & layers) == 0) return;
        var shared = material;
        float reach = 0f, far = 0f;
        var seen = shared != null && FrontRoomsHandheld.Active && Plain(camera, out reach, out far) ? OutsideMaterial(shared) : null;
        if (seen == null)
        {
            if (outsideCount > 0) Restore();
            return;
        }
        var view = camera.transform;
        var eye = view.position;
        var forward = view.forward;
        for (var i = registry.Count - 1; i >= 0; i--)
        {
            var s = registry[i];
            if (s.renderer == null) { Drop(i); continue; }
            var want = SeenFromOutside(s, eye, forward, reach, far);
            if (want == s.outside) continue;
            s.renderer.sharedMaterial = want ? seen : shared;
            s.outside = want;
            outsideCount += want ? 1 : -1;
        }
        if (registry.Count == 0) Unhook();
    }

    // Every shaft back on Material (another kind of camera, or the handheld path switched off in the Editor).
    static void Restore()
    {
        var shared = material;
        if (shared == null) return;
        for (var i = registry.Count - 1; i >= 0; i--)
        {
            var s = registry[i];
            if (s.renderer == null) { Drop(i); continue; }
            if (!s.outside) continue;
            s.renderer.sharedMaterial = shared;
            s.outside = false;
            outsideCount--;
        }
        if (registry.Count == 0) Unhook();
    }

    // A destroyed shaft leaves the registry (the last one takes its place; the loops run from the end).
    static void Drop(int i)
    {
        if (registry[i].outside) outsideCount--;
        var last = registry.Count - 1;
        registry[i] = registry[last];
        registry.RemoveAt(last);
    }

    static void Unhook()
    {
        if (hooked) RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        hooked = false;
        layers = 0;
        outsideCount = 0;
    }

    // A game or scene-view camera with a perspective projection as Camera builds one (an off-centre lens allowed, no oblique
    // clip plane) and an unmirrored view: its near and far planes sit at fixed view depths, read from the matrix. reach is
    // the farthest a point of the frustum in front of the near plane can be from the eye (a near-plane corner) plus Slack:
    // 0.18 m for the game camera (near 0.06, fov 76, FrontRooms3DGame.CreateCamera) on a 19.5:9 phone.
    static bool Plain(Camera camera, out float reach, out float far)
    {
        reach = 0f;
        far = 0f;
        var type = camera.cameraType;
        if ((type != CameraType.Game && type != CameraType.SceneView) || camera.orthographic) return false;
        var p = camera.projectionMatrix;
        if (p.m20 != 0f || p.m21 != 0f || p.m30 != 0f || p.m31 != 0f || p.m32 != -1f || p.m33 != 0f || !(p.m00 > 0f) || !(p.m11 > 0f)) return false;
        var v = camera.worldToCameraMatrix;
        var det = v.m00 * (v.m11 * v.m22 - v.m12 * v.m21) - v.m01 * (v.m10 * v.m22 - v.m12 * v.m20) + v.m02 * (v.m10 * v.m21 - v.m11 * v.m20);
        if (!(det < 0f)) return false;
        var n = p.m23 / (p.m22 - 1f);
        var f = p.m23 / (p.m22 + 1f);
        if (!(n > 0f) || !(f > n)) return false;
        var x = (1f + Mathf.Abs(p.m02)) / p.m00;
        var y = (1f + Mathf.Abs(p.m12)) / p.m11;
        reach = n * Mathf.Sqrt(1f + x * x + y * y) + Slack;
        far = f * .999f - Slack;
        return true;
    }

    // Whether the eye is outside the shaft's box grown by reach (world metres, whatever the shaft's scale) with the whole box
    // nearer than far along forward. The camera goes into the shaft's own space through the inverse of its matrix; a world
    // step of reach moves a point along local axis k by at most reach times the length of the inverse's row k.
    static bool SeenFromOutside(Registered s, Vector3 eye, Vector3 forward, float reach, float far)
    {
        var m = s.transform.localToWorldMatrix;
        float a = m.m00, b = m.m01, c = m.m02, d = m.m10, e = m.m11, f = m.m12, g = m.m20, h = m.m21, k = m.m22;
        float ca = e * k - f * h, cb = f * g - d * k, cc = d * h - e * g;
        var det = a * ca + b * cb + c * cc;
        if (!(Mathf.Abs(det) > 1e-12f)) return false;
        var inv = 1f / det;
        float i00 = ca * inv, i01 = (c * h - b * k) * inv, i02 = (b * f - c * e) * inv;
        float i10 = cb * inv, i11 = (a * k - c * g) * inv, i12 = (c * d - a * f) * inv;
        float i20 = cc * inv, i21 = (b * g - a * h) * inv, i22 = (a * e - b * d) * inv;
        float wx = eye.x - m.m03, wy = eye.y - m.m13, wz = eye.z - m.m23;
        var px = i00 * wx + i01 * wy + i02 * wz;
        var py = i10 * wx + i11 * wy + i12 * wz;
        var pz = i20 * wx + i21 * wy + i22 * wz;
        var gx = reach * Mathf.Sqrt(i00 * i00 + i01 * i01 + i02 * i02);
        var gy = reach * Mathf.Sqrt(i10 * i10 + i11 * i11 + i12 * i12);
        var gz = reach * Mathf.Sqrt(i20 * i20 + i21 * i21 + i22 * i22);
        if (px > s.min.x - gx && px < s.max.x + gx && py > s.min.y - gy && py < s.max.y + gy && pz > s.min.z - gz && pz < s.max.z + gz)
            return false;
        // The box's farthest view depth: forward . (M q + t - eye), largest at the corner picked per axis by the sign.
        float fx = a * forward.x + d * forward.y + g * forward.z;
        float fy = b * forward.x + e * forward.y + h * forward.z;
        float fz = c * forward.x + f * forward.y + k * forward.z;
        var depth = (fx > 0f ? fx * s.max.x : fx * s.min.x) + (fy > 0f ? fy * s.max.y : fy * s.min.y) + (fz > 0f ? fz * s.max.z : fz * s.min.z)
            - (forward.x * wx + forward.y * wy + forward.z * wz);
        return depth < far;
    }

    // Material's copy for a camera outside a shaft's box: near faces (Cull Back), ZTest LEqual. Made on first use on a
    // handheld; its values follow Material once a frame (a value set on Material, the air's for one, reaches both).
    static Material OutsideMaterial(Material shared)
    {
        if (outside == null)
        {
            outside = new Material(shared) { name = "FrontRooms / dust shaft, seen from outside its box" };
            outsideFrame = -1;
        }
        if (outsideFrame != Time.frameCount)
        {
            outsideFrame = Time.frameCount;
            outside.CopyPropertiesFromMaterial(shared);
            outside.renderQueue = shared.renderQueue;
            outside.SetFloat("_FR_DustCull", (float)CullMode.Back);
            outside.SetFloat("_FR_DustZTest", (float)CompareFunction.LessEqual);
        }
        return outside;
    }
}
