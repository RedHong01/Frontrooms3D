using System;
using System.Diagnostics;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The picture's one hardware cursor (game visual, 2026-12-09; power_on 20_design section 3.3: "VGA's underline cursor: scan lines
/// 13-14 of the 16-line cell, columns 0-7, the cell's foreground"; "The raster has no cursor today (FrontRoomsTerminalRaster.shader);
/// [game visual] adds it as the picture's one cursor (column, row, on)"). Only the PC's boot lights it, under the BIOS and DOS lines
/// (FrontRoomsTerminalBoot.Cursor); the program switches it off (41 section 3.5 holds: a machine's own prompt is where one types).
/// Its blink is the boot's clock (0.34 s a state): each state is one render of the picture, never a shader time.
/// </summary>
public struct TerminalCursor
{
    public int col, row;
    public bool on;

    public TerminalCursor(int col, int row, bool on)
    {
        this.col = col;
        this.row = row;
        this.on = on;
    }

    /// <summary>No cursor (every program's state).</summary>
    public static readonly TerminalCursor Off = default;

    /// <summary>Lit, and on a cell of the 80 x 25 grid.</summary>
    public bool Shows => on && col >= 0 && row >= 0 && col < FrontRoomsTerminalGrid.Cols && row < FrontRoomsTerminalGrid.Rows;

    /// <summary>The same picture: both unlit, or both lit on the same cell.</summary>
    public bool Same(in TerminalCursor other) => Shows == other.Shows && (!Shows || (col == other.col && row == other.row));
}

/// <summary>
/// The terminal's picture (41 section 3.1): the 80 x 25 grid as VGA text mode, 720 x 400 at 2x = 1440 x 800, whole
/// pixels, with mips. Rendered only when the grid changes (a key, the clock's minute, a face swap): never per frame.
/// The power-on (2026-12-09) adds the picture's one cursor (<see cref="TerminalCursor"/>): a render's third input, in both paths;
/// with no cursor every pixel is as before.
///   GPU (default): the cells (80 x 25 RGBA8, 8 KB) are uploaded and one offscreen procedural draw of
///     Hidden/FrontRooms/TerminalRaster fills a 1440 x 800 sRGB RenderTexture, then its mips are generated on the GPU.
///     5.9 MiB per picture, GPU only (no CPU copy).
///   CPU (fallback: no graphics device, or the raster shader unsupported): <see cref="RasterCpu"/> into a readable
///     Texture2D with CPU mips. About twice the memory (CPU and GPU copies) and slower; the harness also uses it as the
///     reference the GPU picture is checked against, pixel for pixel.
/// The picture is a plain texture for the CRT tube (FrontRoomsScreenVideo.ShowTerminal), which stretches it to the
/// desk monitor's 276 x 207 mm underscan picture as the hardware did (pixels taller than wide).
/// </summary>
public sealed class FrontRoomsTerminalRaster : IDisposable
{
    public const int Scale = 2, DotW = 9, DotH = 16;
    public const int Width = FrontRoomsTerminalGrid.Cols * DotW * Scale;    // 1440
    public const int Height = FrontRoomsTerminalGrid.Rows * DotH * Scale;   // 800
    public const string ShaderPath = "Rendering/FrontRoomsTerminalRaster";

    static Material material;
    static bool shaderTried;
    static readonly int CellsId = Shader.PropertyToID("_TermCells");
    static readonly int FontId = Shader.PropertyToID("_TermFont");
    static readonly int PaletteId = Shader.PropertyToID("_TermPalette");
    static readonly int CursorId = Shader.PropertyToID("_TermCursor");
    /// <summary>The cursor's scan lines in the 16-line cell (VGA's default underline) and its dots (0-7; the 9th column stays blank).</summary>
    public const int CursorTop = 13, CursorBottom = 14, CursorDots = 8;

    readonly bool gpu;
    RenderTexture rt;
    Texture2D cells;
    Color32[] cellPixels;
    MaterialPropertyBlock props;
    CommandBuffer cmd;
    readonly Vector4[] palette = new Vector4[16];
    Texture2D cpuTexture;
    Color32[] cpuPixels;

    /// <summary>The picture to bind on the tube (a RenderTexture on the GPU path, a Texture2D on the CPU path).</summary>
    public Texture Picture => gpu ? (Texture)rt : cpuTexture;
    public bool Gpu => gpu;
    /// <summary>Renders since creation (the harness counts them: one per screen change).</summary>
    public int Renders { get; private set; }
    /// <summary>CPU time of the last and of the slowest render (ms), the GPU path's upload and command recording included.</summary>
    public float LastCpuMs { get; private set; }
    public float MaxCpuMs { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        if (material != null) UnityEngine.Object.Destroy(material);
        material = null;
        shaderTried = false;
    }

    /// <summary>Whether the GPU path runs here (a graphics device and a supported raster shader).</summary>
    public static bool GpuSupported
    {
        get
        {
            if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null) return false;
            if (!shaderTried)
            {
                shaderTried = true;
                var shader = Resources.Load<Shader>(ShaderPath);
                if (shader != null && shader.isSupported) material = new Material(shader) { name = "FrontRooms terminal raster", hideFlags = HideFlags.DontSave };
                else UnityEngine.Debug.LogWarning("[FrontRoomsTerminalRaster] raster shader " + (shader == null ? "missing" : "unsupported") + "; terminals use the CPU raster.");
            }
            return material != null && SystemInfo.graphicsShaderLevel >= 35 && SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.ARGB32);
        }
    }

    /// <summary>Bytes of one picture with its mips (1440 x 800 x 4 B, 11 levels).</summary>
    public static long PictureBytes
    {
        get
        {
            long sum = 0;
            int w = Width, h = Height;
            while (true)
            {
                sum += (long)w * h * 4;
                if (w == 1 && h == 1) break;
                w = Mathf.Max(1, w / 2);
                h = Mathf.Max(1, h / 2);
            }
            return sum;
        }
    }

    /// <summary>Bytes this raster holds: GPU = the picture + the cells texture; CPU = the picture twice (CPU and GPU copies) + its buffer.</summary>
    public long Bytes => gpu ? PictureBytes + 80 * 25 * 4 * 2 : PictureBytes * 2 + (long)Width * Height * 4;

    public FrontRoomsTerminalRaster(bool forceCpu = false)
    {
        gpu = !forceCpu && GpuSupported;
        if (gpu)
        {
            var desc = new RenderTextureDescriptor(Width, Height, RenderTextureFormat.ARGB32, 0)
            {
                sRGB = true, useMipMap = true, autoGenerateMips = false, msaaSamples = 1,
            };
            rt = new RenderTexture(desc)
            {
                name = "FrontRooms terminal picture", filterMode = FilterMode.Trilinear, anisoLevel = 4,
                wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.DontSave,
            };
            rt.Create();
            cells = new Texture2D(FrontRoomsTerminalGrid.Cols, FrontRoomsTerminalGrid.Rows, TextureFormat.RGBA32, false, true)
            {
                name = "FrontRooms terminal cells", filterMode = FilterMode.Point, wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.DontSave,
            };
            cellPixels = new Color32[FrontRoomsTerminalGrid.Cols * FrontRoomsTerminalGrid.Rows];
            props = new MaterialPropertyBlock();
            cmd = new CommandBuffer { name = "FrontRooms terminal raster" };
        }
        else
        {
            cpuTexture = new Texture2D(Width, Height, TextureFormat.RGBA32, true, false)
            {
                name = "FrontRooms terminal picture (CPU)", filterMode = FilterMode.Trilinear, anisoLevel = 4,
                wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.DontSave,
            };
            cpuPixels = new Color32[Width * Height];
        }
    }

    /// <summary>The GPU picture's content was lost (a device reset on some platforms): the owner renders it again.</summary>
    public bool Lost => gpu && rt != null && !rt.IsCreated();

    public void Render(FrontRoomsTerminalGrid grid, FrontRoomsTerminalFace face) => Render(grid, face, TerminalCursor.Off);

    /// <summary>The grid as the picture, with the picture's one cursor (<see cref="TerminalCursor"/>; Off: no cursor).</summary>
    public void Render(FrontRoomsTerminalGrid grid, FrontRoomsTerminalFace face, TerminalCursor cursor)
    {
        if (grid == null || face == null) return;
        var sw = Stopwatch.StartNew();
        if (gpu)
        {
            if (rt == null) return;
            if (!rt.IsCreated()) rt.Create();
            grid.CopyTo(cellPixels);
            cells.SetPixelData(cellPixels, 0);
            cells.Apply(false, false);
            for (var i = 0; i < 16; i++)
            {
                var c = ((Color)FrontRoomsTerminalPalette.Vga[i]).linear;
                palette[i] = new Vector4(c.r, c.g, c.b, 1f);
            }
            props.SetTexture(CellsId, cells);
            props.SetTexture(FontId, face.GlyphTexture);
            props.SetVectorArray(PaletteId, palette);
            // a uniform, no keyword: (column, row, lit) of the one cursor; z 0 draws none
            props.SetVector(CursorId, cursor.Shows ? new Vector4(cursor.col, cursor.row, 1f, 0f) : Vector4.zero);
            cmd.Clear();
            cmd.SetRenderTarget(rt, 0);
            cmd.DrawProcedural(Matrix4x4.identity, material, 0, MeshTopology.Triangles, 3, 1, props);
            cmd.GenerateMips(rt);
            Graphics.ExecuteCommandBuffer(cmd);
        }
        else
        {
            if (cpuTexture == null) return;
            RasterCpu(grid, face, cpuPixels, cursor);
            cpuTexture.SetPixelData(cpuPixels, 0);
            cpuTexture.Apply(true, false);
        }
        Renders++;
        LastCpuMs = (float)sw.Elapsed.TotalMilliseconds;
        MaxCpuMs = Mathf.Max(MaxCpuMs, LastCpuMs);
    }

    /// <summary>
    /// The text-mode raster on the CPU (the shader's twin): dst = Width x Height in Unity texture order (row 0 = the
    /// picture's bottom). Each dot is 2 x 2 pixels; the 9th dot column follows the VGA rule for CP437 0xC0-0xDF. A full-width
    /// glyph (W18) is 16 dots in its two 9-dot cells with one blank dot each side: its left half on dots 1-8 of the left
    /// cell, its right half on dots 0-7 of the right cell.
    /// </summary>
    public static void RasterCpu(FrontRoomsTerminalGrid grid, FrontRoomsTerminalFace face, Color32[] dst) => RasterCpu(grid, face, dst, TerminalCursor.Off);

    /// <summary>The CPU raster with the picture's one cursor: its cell's dots 0-7 on scan lines 13-14 in the cell's foreground
    /// (the shader's rule, whatever the glyph or the cell's kind).</summary>
    public static void RasterCpu(FrontRoomsTerminalGrid grid, FrontRoomsTerminalFace face, Color32[] dst, TerminalCursor cursor)
    {
        var line = new Color32[Width];
        var lit = cursor.Shows;
        for (var row = 0; row < FrontRoomsTerminalGrid.Rows; row++)
        {
            for (var fy = 0; fy < DotH; fy++)
            {
                var cursorLine = lit && row == cursor.row && fy >= CursorTop && fy <= CursorBottom;
                for (var col = 0; col < FrontRoomsTerminalGrid.Cols; col++)
                {
                    var code = grid.Glyph(col, row);
                    var kind = grid.Kind(col, row);
                    var a = grid.Attr(col, row);
                    var fg = FrontRoomsTerminalPalette.Fg(a);
                    var bg = FrontRoomsTerminalPalette.Bg(a);
                    var bits = face.Row(code, fy);
                    var nine = FrontRoomsTerminalFace.NinthColumn(code) && (bits & 1) != 0;
                    var under = cursorLine && col == cursor.col;
                    var x0 = col * DotW * Scale;
                    for (var x = 0; x < DotW; x++)
                    {
                        bool on;
                        if (kind == FrontRoomsTerminalGrid.WideLeft) on = x >= 1 && (bits >> (8 - x) & 1) != 0;
                        else if (kind == FrontRoomsTerminalGrid.WideRight) on = x < 8 && (bits >> (7 - x) & 1) != 0;
                        else on = x < 8 ? (bits >> (7 - x) & 1) != 0 : nine;
                        if (under && x < CursorDots) on = true;
                        var c = on ? fg : bg;
                        line[x0 + x * 2] = c;
                        line[x0 + x * 2 + 1] = c;
                    }
                }
                var yTop = row * DotH * Scale + fy * Scale;
                Array.Copy(line, 0, dst, (Height - 1 - yTop) * Width, Width);
                Array.Copy(line, 0, dst, (Height - 2 - yTop) * Width, Width);
            }
        }
    }

    public void Dispose()
    {
        Kill(rt); rt = null;
        Kill(cells); cells = null;
        Kill(cpuTexture); cpuTexture = null;
        cpuPixels = null;
        cmd?.Release(); cmd = null;
    }

    static void Kill(UnityEngine.Object o)
    {
        if (o == null) return;
        if (o is RenderTexture r) r.Release();
        if (Application.isPlaying) UnityEngine.Object.Destroy(o); else UnityEngine.Object.DestroyImmediate(o);
    }
}
