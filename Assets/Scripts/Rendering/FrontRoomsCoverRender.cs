using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

// H10: no 3D render under a whole cover on handhelds (tech_art's Frontrooms3D/Documentation/research/tech_art/50_handheld.md,
// section 3 row H10 and section 4; Red 2026-12-10 16:00:40, all as recommended). Owner: the game visual line. ASCII only.
//
// What. While an opaque full-screen cover hides every pixel of the game camera's screen image, that camera's screen render is
// skipped on handhelds: the touch Settings sheet (FrontRoomsWarmPass.ScreenCovered, which FrontRoomsTouchControlsView sets
// exactly while the sheet is whole over its frozen frame and its opaque base, CoversScreen, and clears a frame before any way
// out), CAUGHT's frost once the interaction line sets the same flag for it, and a Hold of ours (the EXIT unlock's still
// close-up at Camera motion Off, FrontRoomsExitUnlockCut). Logic, sound, the Relay and every other camera go on; the covers
// are drawn as before. The first frame after a cover is drawn under the cover still whole (the owners' rule), so every
// per-render table (the air's lamp table, the held item's fill) is fresh by the first frame seen.
//
// How (URP 17.6, com.unity.render-pipelines.universal@327d93d1cbc8, Runtime/):
//  - Not camera.enabled = false: Camera.main (25 call sites across the lines), FrontRoomsHeldItem.ViewCamera and the Settings
//    GRAPHICS preview and frost capture (TouchControlsView.RenderPreview and CaptureFrost: cam.Render() on this very camera in
//    LateUpdate, into their own targets) need it enabled. Not removing it from the context's list either: URP reads
//    cameras.Count before BeginContextRendering (UniversalRenderPipeline.cs:579).
//  - For this one render context only, the camera's UniversalAdditionalCameraData.renderType is Overlay: URP never renders a
//    standalone Overlay camera (RenderCameraStack returns at :1108; no begin/endCameraRendering, no culling, no pass, nor its
//    stack). Base again at endContextRendering, so the next frame's LateUpdate renders (the preview, the frost) find it as
//    today; a context that never ended (an exception inside a render) is unwound at the next frame's first context.
//  - SupportedRenderingFeatures.active.rendersUIOverlay = false for that context: URP hands the screen-space overlay UI to the
//    last base camera of the context (AdjustUIOverlayOwnership :2912, called at :581; UniversalCameraData.cs:384;
//    UniversalRendererRenderGraph.cs:1503), which is now none that draws to the screen, so nobody would draw the cover; false
//    makes the engine draw the overlay UI after URP, as URP's own comment at :2924 allows from beginContextRendering. URP
//    sets the flag again at the next context (:581); a context nested in a skipped one (a render request inside it) sets it
//    true at its start, so it is put back to false at that nested context's end.
//  - Renderer.isVisible as the render leaves it: the skipped camera is still culled, with URP's culling parameters for it
//    (TryGetCullingParameters :880-904, the camera's shadow distance :1863-1885, UniversalRenderer.SetupCullingParameters),
//    and nothing is drawn. The map's lamp budget (a lens on screen ranks BudgetSeenMetres nearer and a chosen lamp holds by
//    BudgetHoldMetres, so a seen-bonus lost for a few frames could hand a lamp's light to another for good), the screens'
//    decoders (FrontRoomsScreenVideo), the door lites' fades and the structures' lenses read Renderer.isVisible: they read
//    what they read today. Planar water draws in its own context (Application.onBeforeRender) and is untouched.
//  - When: in the outermost context of a frame, on handhelds (FrontRoomsHandheld.Active), with the cover whole this frame, no
//    warm-pass tour or re-warm moving the camera (FrontRoomsWarmPass.Running), the twin not running (it budgets on the
//    title's own frame time), and FrontRoomsHeldItem.ViewCamera in the context's list drawing to the screen as a Base camera.
//  - The re-warm under a cover (FrontRoomsWarmPass: after a pipeline key change it poses this camera inside its own screen
//    renders, starting from that camera's beginCameraRendering a second after the change) needs the camera drawn. So the
//    ScreenCovered skip waits for proof that none is due: a covered frame drawn as today at least RewarmSettleSeconds after
//    the last key change (once per session too), and the next frame still reads Running false (a due re-warm would have
//    begun in that render). A key change takes the proof back. A Hold alone needs none: the re-warm runs only under
//    ScreenCovered.
// Desktop players register nothing (UNITY_EDITOR, UNITY_IOS and UNITY_ANDROID only); the Editor skips only with
// FrontRoomsHandheld.Active (a forced handheld run or the touch preview). WebGL keeps today's path (RULES 5). No allocation
// per frame. Nothing here sounds.
public static class FrontRoomsCoverRender
{
    /// <summary>Tools: true draws the game camera under every cover, as before H10.</summary>
    public static bool OffForTools;

    /// <summary>The frames whose game camera screen render was skipped (since the start; tools and tech_art's probes).</summary>
    public static int SkippedFrames { get; private set; }

    /// <summary>The frame (Time.frameCount) last skipped, -1 before any.</summary>
    public static int LastSkippedFrame { get; private set; } = -1;

    /// <summary>True between the begin and the end of a skipped render context (inside rendering only).</summary>
    public static bool Skipping => !ReferenceEquals(flipped, null);

    /// <summary>The covered frames drawn as today to prove that no re-warm is due (tools).</summary>
    public static int ProofFrames { get; private set; }

    /// <summary>The ScreenCovered skip may begin: no re-warm due since the last pipeline key change (tools).</summary>
    public static bool RewarmClear => rewarmClear;

    /// <summary>WarmPass's TourSettleSeconds (1 s, private there) and a margin.</summary>
    public const float RewarmSettleSeconds = 1.5f;

    static UniversalAdditionalCameraData flipped;
    static int depth, depthFrame = -1, holdFrame = -1, provingFrame = -10;
    static object holdOwner;
    static bool rewarmClear, hooked, errorLogged;
    static float keyChangedAt = -1000f;

    /// <summary>
    /// The owner of an opaque picture that covers the whole screen (every pixel, alpha 1, nothing of the game camera's image
    /// showing) says so for this frame's render: call it every frame the picture is whole, before rendering (LateUpdate);
    /// a frame without the call draws as today, so a picture that goes, or an owner that stops calling, never leaves the
    /// skip behind. <paramref name="whole"/> false takes back this owner's claim for this frame.
    /// </summary>
    public static void Hold(object owner, bool whole)
    {
        if (whole)
        {
            holdFrame = Time.frameCount;
            holdOwner = owner;
        }
        else if (ReferenceEquals(holdOwner, owner))
        {
            holdFrame = -1;
            holdOwner = null;
        }
    }

    /// <summary>A claim (Hold) stands for this frame's render.</summary>
    public static bool Held => holdFrame == Time.frameCount;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Unhook();
        OffForTools = false;
        SkippedFrames = 0;
        LastSkippedFrame = -1;
        ProofFrames = 0;
        flipped = null;
        depth = 0;
        depthFrame = -1;
        holdFrame = -1;
        holdOwner = null;
        provingFrame = -10;
        rewarmClear = false;
        errorLogged = false;
        keyChangedAt = -1000f;
    }

#if UNITY_EDITOR || UNITY_IOS || UNITY_ANDROID
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Register()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        if (hooked) return;
        RenderPipelineManager.beginContextRendering += OnBeginContext;
        RenderPipelineManager.endContextRendering += OnEndContext;
        FrontRoomsQuality.PipelineKeyChanged += OnKeyChanged;
        hooked = true;
#endif
    }
#endif

    static void Unhook()
    {
        if (!hooked) return;
        RenderPipelineManager.beginContextRendering -= OnBeginContext;
        RenderPipelineManager.endContextRendering -= OnEndContext;
        FrontRoomsQuality.PipelineKeyChanged -= OnKeyChanged;
        hooked = false;
    }

    // A pipeline key change may make a re-warm due (FrontRoomsWarmPass.OnKeyChanged): the proof starts again.
    static void OnKeyChanged()
    {
        keyChangedAt = Time.realtimeSinceStartup;
        rewarmClear = false;
        provingFrame = -10;
    }

    static void OnBeginContext(ScriptableRenderContext context, List<Camera> cameras)
    {
        var frame = Time.frameCount;
        if (depth > 0 && depthFrame != frame)
        {
            // a context of an earlier frame never ended: the camera back first
            Restore();
            depth = 0;
        }
        depth++;
        if (depth > 1) return;   // a nested context never skips; the outer one's skip stands
        depthFrame = frame;
        if (holdFrame != frame) holdOwner = null;   // an old claim keeps no owner alive
        try
        {
            TrySkip(context, cameras, frame);
        }
        catch (System.Exception e)
        {
            Restore();
            if (!errorLogged)
            {
                errorLogged = true;
                Debug.LogException(e);
            }
        }
    }

    static void OnEndContext(ScriptableRenderContext context, List<Camera> cameras)
    {
        if (depth <= 0) return;
        depth--;
        if (depth > 0)
        {
            // the nested context's URP set rendersUIOverlay true at its start: the outer skip still wants the engine's UI
            if (!ReferenceEquals(flipped, null)) SupportedRenderingFeatures.active.rendersUIOverlay = false;
            return;
        }
        Restore();
    }

    static void TrySkip(ScriptableRenderContext context, List<Camera> cameras, int frame)
    {
        if (OffForTools || !Application.isPlaying || cameras == null || !FrontRoomsHandheld.Active) return;
        var covered = FrontRoomsWarmPass.ScreenCovered;
        if (!covered && holdFrame != frame) return;
        if (FrontRoomsWarmPass.Running || FrontRoomsWarmPass.TwinRunning) return;
        // a screen game camera in the list first (a texture render, as the GRAPHICS preview's, holds none), then the view
        var screen = false;
        for (var i = 0; i < cameras.Count; i++)
        {
            var c = cameras[i];
            if (c != null && c.targetTexture == null && c.cameraType == CameraType.Game) { screen = true; break; }
        }
        if (!screen) return;
        var view = FrontRoomsHeldItem.ViewCamera;
        if (view == null) return;
        var listed = false;
        for (var i = 0; i < cameras.Count; i++)
            if (ReferenceEquals(cameras[i], view)) { listed = true; break; }
        if (!listed || !view.TryGetComponent(out UniversalAdditionalCameraData data) || data.renderType != CameraRenderType.Base) return;
        if (covered && !RewarmProven(frame)) return;
        CullAsRendered(context, view, data);
        data.renderType = CameraRenderType.Overlay;
        SupportedRenderingFeatures.active.rendersUIOverlay = false;
        flipped = data;
        if (LastSkippedFrame != frame) SkippedFrames++;
        LastSkippedFrame = frame;
    }

    // See the header: true once a covered frame was drawn as today, settled past the last key change, and this frame (the
    // next) still reads Running false (TrySkip returned before here otherwise). Else this frame is drawn as today and, once
    // settled, is the proving frame.
    static bool RewarmProven(int frame)
    {
        if (rewarmClear) return true;
        if (provingFrame == frame - 1)
        {
            rewarmClear = true;
            return true;
        }
        if (Time.realtimeSinceStartup - keyChangedAt >= RewarmSettleSeconds)
        {
            provingFrame = frame;
            ProofFrames++;
        }
        return false;
    }

    // The culling URP would run for this camera (UniversalRenderPipeline.RenderSingleCamera :925-952 and :1026), so every
    // Renderer.isVisible reads as after a drawn frame; the results are dropped, nothing draws.
    static void CullAsRendered(ScriptableRenderContext context, Camera cam, UniversalAdditionalCameraData data)
    {
        if (!cam.TryGetCullingParameters(false, out var p)) return;
        var asset = UniversalRenderPipeline.asset;
        if (asset != null)
        {
            // the camera's shadow distance (InitializeAdditionalCameraData :1863-1885)
            var anyShadows = asset.supportsMainLightShadows || asset.supportsAdditionalLightShadows;
            var maxShadow = Mathf.Min(asset.shadowDistance, cam.farClipPlane);
            if (!anyShadows || maxShadow < cam.nearClipPlane || !data.renderShadows) maxShadow = 0f;
            // UniversalRenderer.SetupCullingParameters: no shadow casters without shadows; textureless probes skipped
            if (!anyShadows || Mathf.Approximately(maxShadow, 0f)) p.cullingOptions &= ~CullingOptions.ShadowCasters;
            p.cullingOptions |= CullingOptions.SkipTexturelessReflectionProbes;
            p.shadowDistance = maxShadow;
            p.conservativeEnclosingSphere = asset.conservativeEnclosingSphere;
            p.numIterationsEnclosingSphere = asset.numIterationsEnclosingSphere;
        }
        context.Cull(ref p);
    }

    static void Restore()
    {
        var d = flipped;
        flipped = null;
        if (d != null) d.renderType = CameraRenderType.Base;
    }
}
