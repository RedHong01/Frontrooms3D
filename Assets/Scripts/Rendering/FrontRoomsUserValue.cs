// Handheld row H5 (research/tech_art/50_handheld.md; Red 2026-12-10 16:00:40, all as recommended): on iPhone and iPad a shell's
// ceiling height and planar snap, and a lamp lens's level and dip, ride in the renderer's shader user value
// (MeshRenderer.SetShaderUserValue) instead of a MaterialPropertyBlock, so those renderers stay in the SRP batcher (a block takes a
// renderer out of it: one SetPass and one constant upload each). The lens's colour at full level (its drive) moves into one shared
// material per lens material and drive (one per zone colour); the user value carries the factor and the dip. FrontRooms/Surface
// decodes it (Assets/Resources/Rendering/FrontRoomsUserValue.hlsl, which holds the bit layout) only in a mobile compile; the
// desktop, WebGL and the Editor's handheld preview keep their blocks: Enabled is false there, and nothing here runs.
// Lamp logic is untouched: the same levels reach the same pixels through another channel.
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

public static class FrontRoomsUserValue
{
    public const uint KindNone = 0u, KindShell = 1u, KindLens = 2u;
    /// <summary>The factor's scale in the lens value: 16384 is exactly 1 (bits 29-15, 0 .. 1.99994).</summary>
    public const float FactorScale = 16384f;
    /// <summary>The dip's scale in the lens value: 32767 is exactly 1 (bits 14-0).</summary>
    public const float DipScale = 32767f;
    /// <summary>The most drives one lens material gets (a zone colour each); past it a caller keeps its block.</summary>
    public const int MaxDrivesPerLens = 32;

    /// <summary>Tools only: the user-value path in the Editor or a desktop player, for a test whose FrontRooms/Surface was
    /// compiled with the handheld branches (a clone's forced FrontRoomsUserValue.hlsl). Never set by the game.</summary>
    public static bool ForceForTools;

#if (UNITY_IOS || UNITY_ANDROID) && !UNITY_EDITOR
    static bool deviceChecked, deviceDecodes;
#endif

    /// <summary>
    /// True where FrontRooms/Surface decodes the user value: iOS and Android players whose graphics API compiles FR_HANDHELD
    /// (Metal, Vulkan; not OpenGL ES), or a tool that forced it. False on the desktop, on WebGL and in the Editor (whose
    /// handheld preview runs the desktop shaders), so their renderers keep their blocks.
    /// </summary>
    public static bool Enabled
    {
        get
        {
            if (ForceForTools) return true;
#if (UNITY_IOS || UNITY_ANDROID) && !UNITY_EDITOR
            if (!deviceChecked)
            {
                var api = SystemInfo.graphicsDeviceType;
                deviceDecodes = api == GraphicsDeviceType.Metal || api == GraphicsDeviceType.Vulkan;
                deviceChecked = true;
            }
            return deviceDecodes && FrontRoomsHandheld.Active;
#else
            return false;
#endif
        }
    }

    /// <summary>Whether a shell's ceiling at this world height fits the value (mm, -32.768 .. 32.767 m); else keep the block.</summary>
    public static bool ShellFits(float ceilingWorldY)
    {
        var mm = Mathf.RoundToInt(ceilingWorldY * 1000f);
        return mm >= -32768 && mm <= 32767;
    }

    /// <summary>A shell's value: its ceiling's world height (to the mm) and the planar snap. 0 (none) when it does not fit.</summary>
    public static uint Shell(float ceilingWorldY, bool snap)
    {
        if (!ShellFits(ceilingWorldY)) return 0u;
        var mm = Mathf.RoundToInt(ceilingWorldY * 1000f);
        return (KindShell << 30) | (snap ? 1u << 16 : 0u) | (uint)(mm + 32768);
    }

    /// <summary>A lens's value: the factor on its material's drive (0 .. 1.99994; exactly 1 at full level) and its dip (0 .. 1).</summary>
    public static uint Lens(float factor, float dip)
    {
        var f = (uint)Mathf.Clamp(Mathf.RoundToInt(factor * FactorScale), 0, 32767);
        var d = (uint)Mathf.Clamp(Mathf.RoundToInt(Mathf.Clamp01(dip) * DipScale), 0, 32767);
        return (KindLens << 30) | (f << 15) | d;
    }

    // ------------------------------------------------------------------------------------------------------ shared lens materials
    sealed class Drives
    {
        public bool eligible;
        public readonly List<Color> colors = new List<Color>();
        public readonly List<Material> materials = new List<Material>();
    }

    static readonly Dictionary<Material, Drives> byLens = new Dictionary<Material, Drives>();
    static readonly Dictionary<Material, Material> lensOf = new Dictionary<Material, Material>();
    static readonly int EmissionColorId = Shader.PropertyToID("_EmissionColor");
    static Shader surface;

    /// <summary>
    /// What MaterialPropertyBlock.SetColor puts on the GPU for a colour: Color.linear in a linear project (sRGB to linear per
    /// channel, pow 2.2 from 1 up), the colour itself in a gamma project. Material.SetColor does not do this for the [HDR]
    /// _EmissionColor: it passes the colour through unconverted (read back on Metal 12-11: 1.8 reaches the GPU as 1.8 from
    /// Material.SetColor, as 3.644 from the block), so a drive set with it drew a full lens at half its light. The shared lens
    /// material takes this value through SetVector (no conversion), the block's own GPU value.
    /// </summary>
    public static Vector4 DriveOnGpu(Color drive)
    {
        var c = QualitySettings.activeColorSpace == ColorSpace.Linear ? drive.linear : drive;
        return new Vector4(c.r, c.g, c.b, c.a);
    }

    /// <summary>
    /// The shared material for a lens at a drive (its gamma colour at full level, as a block is given it; the material holds
    /// what the block put on the GPU, DriveOnGpu): one instance per lens material and exact drive, made on first use. A
    /// FrontRooms/Surface material with _EMISSION only; any other lens (another shader, no emission, over MaxDrivesPerLens
    /// drives) comes back as it was given, and its renderer keeps its block (IsLens tells). Passing one of these instances
    /// again finds its own lens material first.
    /// </summary>
    public static Material LensMaterial(Material lens, Color drive)
    {
        if (lens == null) return null;
        if (lensOf.TryGetValue(lens, out var baseLens) && baseLens != null) lens = baseLens;
        if (!byLens.TryGetValue(lens, out var drives))
        {
            if (surface == null) surface = Shader.Find("FrontRooms/Surface");
            drives = new Drives();
            drives.eligible = surface != null && lens.shader == surface && lens.IsKeywordEnabled("_EMISSION") && lens.HasProperty(EmissionColorId);
            byLens[lens] = drives;
        }
        if (!drives.eligible) return lens;
        for (var i = 0; i < drives.colors.Count; i++)
            if (drives.colors[i].Equals(drive) && drives.materials[i] != null) return drives.materials[i];
        if (drives.colors.Count >= MaxDrivesPerLens) return lens;
        var m = new Material(lens) { name = lens.name + " (lens drive " + drives.colors.Count + ")", hideFlags = HideFlags.DontSave };
        m.SetVector(EmissionColorId, DriveOnGpu(drive));
        drives.colors.Add(drive);
        drives.materials.Add(m);
        lensOf[m] = lens;
        return m;
    }

    /// <summary>Whether this material is one of LensMaterial's shared instances (its renderer takes a lens value).</summary>
    public static bool IsLens(Material m) => m != null && lensOf.ContainsKey(m);

    /// <summary>
    /// Writes a value to a renderer: its property block goes first (a block left on would set the drive twice, and it would keep
    /// the renderer out of the SRP batcher). MeshRenderer and SkinnedMeshRenderer only (Unity's SetShaderUserValue); false for any
    /// other renderer, which keeps its block.
    /// </summary>
    public static bool Write(Renderer r, uint value)
    {
        if (r is MeshRenderer mr)
        {
            if (mr.HasPropertyBlock()) mr.SetPropertyBlock(null);
            mr.SetShaderUserValue(value);
            return true;
        }
        if (r is SkinnedMeshRenderer sr)
        {
            if (sr.HasPropertyBlock()) sr.SetPropertyBlock(null);
            sr.SetShaderUserValue(value);
            return true;
        }
        return false;
    }

    /// <summary>Whether Write can give this renderer a value (Unity's SetShaderUserValue: MeshRenderer, SkinnedMeshRenderer).</summary>
    public static bool CanWrite(Renderer r) => r is MeshRenderer || r is SkinnedMeshRenderer;

    /// <summary>Back to no value (kind 0) on a renderer that takes its block again; the block itself is the caller's.</summary>
    public static void Clear(Renderer r)
    {
        if (r is MeshRenderer mr)
        {
            if (mr.GetShaderUserValue() != 0u) mr.SetShaderUserValue(0u);
        }
        else if (r is SkinnedMeshRenderer sr)
        {
            if (sr.GetShaderUserValue() != 0u) sr.SetShaderUserValue(0u);
        }
    }

    /// <summary>Tools: the shared lens materials made so far.</summary>
    public static int LensMaterials => lensOf.Count;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        foreach (var m in lensOf.Keys)
            if (m != null) Object.DestroyImmediate(m);
        lensOf.Clear();
        byLens.Clear();
#if (UNITY_IOS || UNITY_ANDROID) && !UNITY_EDITOR
        deviceChecked = false;
#endif
        surface = null;
    }
}
