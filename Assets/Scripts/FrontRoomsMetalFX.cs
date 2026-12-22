#if ENABLE_UPSCALER_FRAMEWORK && (UNITY_STANDALONE_OSX || UNITY_EDITOR_OSX)
using System;
using System.Runtime.InteropServices;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;
using UnityEngine.Rendering.RenderGraphModule;

/// <summary>
/// SUPER RESOLUTION on a Mac: Apple MetalFX temporal upscaling (settings line; Red 2026-12-20 16:42 「DLSS只有在windows上才有，
/// mac上则是metal的上采样。」 and 16:5x 「Build MetalFX now」). Unity 6.6 has no MetalFX of its own, so it is a custom upscaler of
/// URP 17.6's upscaler framework (FrontRoomsMetalFXUpscaler, registered before the pipeline is made) over the native plugin
/// Assets/Plugins/macOS/libFrontRoomsMetalFX.dylib (source and build script: Tools/metalfx/). FrontRoomsQuality finds it as it
/// finds DLSS on Windows, and sets its mode through <see cref="SetMode"/>. Compiled only where the framework is on and the
/// target or the Editor is macOS; the dylib is imported for the Editor on a Mac and the Mac player only.
/// </summary>
public static class FrontRoomsMetalFX
{
    public const string UpscalerName = "Apple MetalFX";
    const string Plugin = "FrontRoomsMetalFX";

    [DllImport(Plugin)] static extern int FRMetalFX_Status();
    [DllImport(Plugin)] static extern void FRMetalFX_ScaleRange(out float minScale, out float maxScale);
    [DllImport(Plugin)] static extern IntPtr FRMetalFX_GetTextureRenderEventFunc();
    [DllImport(Plugin)] static extern long FRMetalFX_Stat(int id);
    [DllImport(Plugin)] static extern int FRMetalFX_CopyLastError(byte[] buffer, int length);

    /// <summary>The drawn share of the screen per SUPER RESOLUTION mode: 1 NATIVE (every pixel, edges smoothed), 2 QUALITY,
    /// 3 BALANCED, 4 PERFORMANCE; the same steps as DLSS's modes on Windows.</summary>
    public static readonly float[] ModeShares = { 1f, .67f, .58f, .5f };

    // Signs for the conventions URP and MetalFX each use, kept apart so the clone-only probe can check them on the GPU.
    // Motion: URP stores current minus previous in UV units, already top-down on Metal (MotionVectorsCommon.hlsl); MetalFX
    // wants pixels pointing at the previous frame, so the scale is minus the texture's size (sign 1 here). Jitter: MetalFX takes
    // URP's subpixel jitter as it is. Both measured 2026-12-20 on an M3 Max against a native 4x MSAA frame (mean squared error
    // of the luminance): jitter as it is 329, with y flipped 938, x flipped 1112, both 580; motion as set 2831 over four moving
    // frames, any flip 6478-6715 (visible smearing).
    public static float MotionSignX = 1f, MotionSignY = 1f, JitterSignX = 1f, JitterSignY = 1f;

    static bool looked, ready;
    static float minScale = 1f, maxScale = 2f;
    static IntPtr eventFunc;
    static float renderShare = .67f;

    /// <summary>The plugin is loaded, Unity draws with Metal and this GPU runs MetalFX's temporal scaler (checked once).</summary>
    public static bool Ready
    {
        get
        {
            if (looked) return ready;
            looked = true;
            var why = "";
            try
            {
                var status = FRMetalFX_Status();
                FRMetalFX_ScaleRange(out minScale, out maxScale);
                eventFunc = FRMetalFX_GetTextureRenderEventFunc();
                ready = (status & 3) == 3 && eventFunc != IntPtr.Zero && SystemInfo.graphicsDeviceType == GraphicsDeviceType.Metal;
                if (!ready) why = (status & 1) == 0 ? "the plugin got no Metal interface from Unity" : (status & 2) == 0 ? "this GPU has no MetalFX temporal scaler" : "Unity does not draw with Metal";
            }
            catch (DllNotFoundException) { why = "libFrontRoomsMetalFX.dylib is not in this build"; ready = false; }
            catch (EntryPointNotFoundException) { why = "libFrontRoomsMetalFX.dylib is an older build"; ready = false; }
            if (!ready) Debug.Log("[FrontRooms] QUALITY - MetalFX not ready: " + why);
            return ready;
        }
    }

    internal static IntPtr EventFunc => eventFunc;

    /// <summary>Sets the mode (1-4, as <see cref="ModeShares"/>); false for any other value.</summary>
    public static bool SetMode(int pick)
    {
        if (pick < 1 || pick > ModeShares.Length) return false;
        renderShare = ClampShare(ModeShares[pick - 1]);
        return true;
    }

    /// <summary>The drawn share now, within this GPU's scale range.</summary>
    public static float RenderShare => renderShare;

    // MetalFX takes output / input between this GPU's min and max scale (1 to 3 on an M3 Max): the share stays within it.
    static float ClampShare(float share) => Mathf.Clamp(share, 1f / Mathf.Max(1f, maxScale), 1f / Mathf.Max(1f, minScale));

    /// <summary>The size MetalFX draws for a screen of this size at the current mode.</summary>
    public static Vector2Int Drawn(Vector2Int screen) => new Vector2Int(Mathf.Max(1, Mathf.RoundToInt(screen.x * renderShare)), Mathf.Max(1, Mathf.RoundToInt(screen.y * renderShare)));

    /// <summary>Counters for tools: 0 encodes, 1 skipped frames, 2 scalers made, 3 failures; -1 when the plugin is missing.</summary>
    public static long Stat(int id)
    {
        try { return FRMetalFX_Stat(id); } catch (Exception) { return -1; }
    }

    /// <summary>The plugin's last error text, for logs and tools ("" when none).</summary>
    public static string LastError()
    {
        try
        {
            var buffer = new byte[512];
            var n = FRMetalFX_CopyLastError(buffer, buffer.Length);
            return n > 0 ? System.Text.Encoding.UTF8.GetString(buffer, 0, Mathf.Min(n, buffer.Length - 1)) : string.Empty;
        }
        catch (Exception) { return string.Empty; }
    }

    // One frame's data for the render thread, laid out as FrontRoomsMetalFX.mm's Frame (72 bytes). A ring of slots, so a slot is
    // not written again while the GPU side may still read it (Unity keeps at most a few frames in flight).
    const int FrameSize = 72, FrameSlots = 16;
    static IntPtr frames;
    static int nextSlot;

    internal static void Issue(CommandBuffer cmd, FrontRoomsMetalFXUpscaler.PassData d)
    {
        RTHandle color = d.color, depth = d.depth, motion = d.motion, output = d.output;
        var c = color != null ? color.rt : null;
        var dp = depth != null ? depth.rt : null;
        var mv = motion != null ? motion.rt : null;
        var o = output != null ? output.rt : null;
        if (c == null || dp == null || mv == null || o == null || eventFunc == IntPtr.Zero) return;

        // Pass Metal textures directly. A RenderGraph color attachment's RenderBuffer is not a safe
        // source of an Objective-C texture pointer in the standalone Metal renderer.
        var colorTexture = c.GetNativeTexturePtr();
        var depthTexture = dp.graphicsFormat == GraphicsFormat.None ? dp.GetNativeDepthBufferPtr() : dp.GetNativeTexturePtr();
        var motionTexture = mv.GetNativeTexturePtr();
        var outputTexture = o.GetNativeTexturePtr();
        if (colorTexture == IntPtr.Zero || depthTexture == IntPtr.Zero || motionTexture == IntPtr.Zero || outputTexture == IntPtr.Zero)
        {
            Blitter.BlitCameraTexture(cmd, color, output, 0f, true);
            return;
        }

        if (frames == IntPtr.Zero) frames = Marshal.AllocHGlobal(FrameSize * FrameSlots);
        var slot = frames + FrameSize * nextSlot;
        nextSlot = (nextSlot + 1) % FrameSlots;
        Marshal.WriteIntPtr(slot, 0, colorTexture);
        Marshal.WriteIntPtr(slot, 8, depthTexture);
        Marshal.WriteIntPtr(slot, 16, motionTexture);
        Marshal.WriteIntPtr(slot, 24, outputTexture);
        Marshal.WriteInt32(slot, 32, d.contextId);
        Marshal.WriteInt32(slot, 36, d.contentWidth);
        Marshal.WriteInt32(slot, 40, d.contentHeight);
        Marshal.WriteInt32(slot, 44, d.reset);
        Marshal.WriteInt32(slot, 48, BitConverter.SingleToInt32Bits(d.jitterX));
        Marshal.WriteInt32(slot, 52, BitConverter.SingleToInt32Bits(d.jitterY));
        Marshal.WriteInt32(slot, 56, BitConverter.SingleToInt32Bits(d.motionX));
        Marshal.WriteInt32(slot, 60, BitConverter.SingleToInt32Bits(d.motionY));
        Marshal.WriteInt32(slot, 64, d.depthReversed);
        Marshal.WriteInt32(slot, 68, d.autoExposure);
        cmd.IssuePluginEventAndData(eventFunc, 1, slot);
    }

    internal static void Release(CommandBuffer cmd, int contextId)
    {
        if (eventFunc == IntPtr.Zero) return;
        if (cmd != null) cmd.IssuePluginEventAndData(eventFunc, 2, (IntPtr)contextId);
    }
}

/// <summary>Apple MetalFX's temporal scaler as an upscaler of URP's framework: a fixed drawn size per mode (FrontRoomsMetalFX's
/// share), Halton jitter as DLSS's, and one pass that hands URP's colour, depth and motion vectors to the plugin and takes its
/// output at the screen's size as the camera's colour.</summary>
public sealed class FrontRoomsMetalFXUpscaler : AbstractUpscaler
{
    // Read by FrontRoomsQuality, as DLSSIUpscaler.m_DLSSReady is on Windows.
    readonly bool m_Ready;

    public FrontRoomsMetalFXUpscaler() { m_Ready = FrontRoomsMetalFX.Ready; }

    public override string name => FrontRoomsMetalFX.UpscalerName;
    public override bool isTemporal => true;
    public override bool supportsSharpening => false;
    public override bool hasQualityMode => true;

    public override IUpscalerContext CreateContext(UpscalerOptions options, Vector2Int displayResolution)
        => m_Ready ? new FrontRoomsMetalFXContext(displayResolution) : null;

    public override void CalculateJitter(int frameIndex, float upscaleRatio, out Vector2 jitter, out bool allowScaling)
    {
        // DLSSIUpscaler's sequence: about 8 × ratio² phases of Halton (2, 3), centred.
        var phases = Mathf.Max(1, Mathf.FloorToInt(8f * upscaleRatio * upscaleRatio + .5f));
        var index = frameIndex % phases + 1;
        jitter = new Vector2(Halton(index, 2) - .5f, Halton(index, 3) - .5f);
        allowScaling = false;
    }

    static float Halton(int index, int radix)
    {
        float result = 0f, fraction = 1f / radix;
        while (index > 0)
        {
            result += index % radix * fraction;
            index /= radix;
            fraction /= radix;
        }
        return result;
    }

    public override UpscalerResolutionInfo GetResolutionInfo(Vector2Int displayResolution, UpscalerOptions options)
        => m_Ready ? UpscalerResolutionInfo.Fixed(FrontRoomsMetalFX.Drawn(displayResolution)) : UpscalerResolutionInfo.Fixed(displayResolution);

    internal sealed class PassData
    {
        public TextureHandle color, depth, motion, output;
        public int contextId, contentWidth, contentHeight, reset, depthReversed, autoExposure;
        public float jitterX, jitterY, motionX, motionY;
    }

    static readonly ProfilingSampler Sampler = new ProfilingSampler("Apple MetalFX");

    public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
    {
        var io = frameData.Get<UpscalingIO>();
        var context = io.context as FrontRoomsMetalFXContext;
        if (!m_Ready || context == null) return;

        TextureHandle output;
        {
            var desc = io.cameraColor.GetDescriptor(renderGraph);
            desc.width = io.postUpscaleResolution.x;
            desc.height = io.postUpscaleResolution.y;
            desc.msaaSamples = MSAASamples.None;
            desc.useMipMap = false;
            desc.autoGenerateMips = false;
            desc.useDynamicScale = false;
            desc.anisoLevel = 0;
            desc.discardBuffer = false;
            desc.enableRandomWrite = true;   // MetalFX writes its output from a compute pass
            desc.name = "_MetalFXOutputTarget";
            desc.clearBuffer = false;
            desc.filterMode = FilterMode.Bilinear;
            output = renderGraph.CreateTexture(desc);
        }

        using (var builder = renderGraph.AddUnsafePass<PassData>("Apple MetalFX", out var pass, Sampler))
        {
            var toPrevious = io.motionVectorDirection == UpscalingIO.MotionVectorDirection.PreviousFrameToCurrentFrame ? -1f : 1f;
            var ndc = io.motionVectorDomain == UpscalingIO.MotionVectorDomain.NDC;
            pass.motionX = toPrevious * (ndc ? io.motionVectorTextureSize.x : 1f) * FrontRoomsMetalFX.MotionSignX;
            pass.motionY = toPrevious * (ndc ? io.motionVectorTextureSize.y : 1f) * FrontRoomsMetalFX.MotionSignY;
            pass.jitterX = io.subpixelJitter.x * FrontRoomsMetalFX.JitterSignX;
            pass.jitterY = io.subpixelJitter.y * FrontRoomsMetalFX.JitterSignY;
            pass.contextId = context.Id;
            pass.contentWidth = io.preUpscaleResolution.x;
            pass.contentHeight = io.preUpscaleResolution.y;
            pass.reset = io.resetHistory ? 1 : 0;
            pass.depthReversed = io.invertedDepth ? 1 : 0;
            pass.autoExposure = io.hdrInput ? 1 : 0;

            builder.UseTexture(io.cameraColor);
            builder.UseTexture(io.cameraDepth);
            builder.UseTexture(io.motionVectorColor);
            builder.UseTexture(output, AccessFlags.Write);
            pass.color = io.cameraColor;
            pass.depth = io.cameraDepth;
            pass.motion = io.motionVectorColor;
            pass.output = output;
            builder.SetRenderFunc((PassData data, UnsafeGraphContext ctx) => FrontRoomsMetalFX.Issue(CommandBufferHelpers.GetNativeCommandBuffer(ctx.cmd), data));
        }

        io.cameraColor = output;
    }
}

/// <summary>One MetalFX scaler per camera: the plugin keeps it under this id and makes it again when a size or a format
/// changes; a new mode (a new share) asks the framework for a new context, which drops the old history.</summary>
sealed class FrontRoomsMetalFXContext : IUpscalerContext
{
    static int nextId;
    public readonly int Id = ++nextId;
    readonly float share = FrontRoomsMetalFX.RenderShare;

    public FrontRoomsMetalFXContext(Vector2Int displayResolution) { createdForDisplayResolution = displayResolution; }

    public Vector2Int createdForDisplayResolution { get; }
    public int lastUsedFrame { get; set; }
    public bool IsValidForOptions(UpscalerOptions options) => Mathf.Approximately(share, FrontRoomsMetalFX.RenderShare);
    public void Cleanup(CommandBuffer cmd) => FrontRoomsMetalFX.Release(cmd, Id);
}

/// <summary>Puts MetalFX in URP's upscaler registry before a pipeline is made: in the Editor right after each domain load, in
/// a Mac player before the first frame (the pipeline builds its list of upscalers in its constructor).</summary>
static class FrontRoomsMetalFXRegistration
{
#if UNITY_EDITOR
    [UnityEditor.InitializeOnLoadMethod]
#endif
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Register() => UpscalerRegistry.Register<FrontRoomsMetalFXUpscaler>(FrontRoomsMetalFX.UpscalerName);
}
#endif
