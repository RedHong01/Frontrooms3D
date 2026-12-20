using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;
using UnityEngine.Rendering.RenderGraphModule;
using UnityEngine.Rendering.Universal;

// The look in the frame: one pass queued from beginCameraRendering for the game's camera alone, after URP's post-processing (so the film look's white balance and grade never tint the grey), and only
// while a square of it is in view or something of it is on the screen. No Relay near: no pass, no copy, no extra target. In order:
//   1. the Relay's own eye depth, into a half-float target of the picture's size, while it stands in the black and white (all of its pixels go by the place it stands on);
//      and the same of the walls that have lost their paper, where one is in view: bare board is plain black, without print or arrows;
//   2. the raised phone's pixels (FrontRoomsPhoneBody's own view and projection), which the surface pass leaves as they are;
//   3. the surfaces (FrontRoomsWarnSurface.shader), the camera's colour into a new one;
//   4. the screen (FrontRoomsWarnScreen.shader), into another.
// URP's final blit, the HUD, the phone's screen layer and the captions come after. The caught TV's copy of the frame (FrontRoomsCaughtTv) is taken after it too.
// WebGL: the lamps only, no pass (its own track, RULES 5).
public sealed partial class FrontRoomsWarnLook
{
    const string SurfaceShader = "Hidden/FrontRooms/WarnSurface", ScreenShader = "Hidden/FrontRooms/WarnScreen";
    static Material surfaceMat, screenMat;
    static bool looked;

    static Material SurfaceMaterial { get { LoadPass(); return surfaceMat; } }
    static Material ScreenMaterial { get { LoadPass(); return screenMat; } }

    /// <summary>Frames the look was drawn in this session (tools and tests: none while no Relay is near).</summary>
    public static int FramesDrawn { get; private set; }

    static void BootPass()
    {
        looked = false;
        FramesDrawn = 0;
        paper = null;
        paperLooked = false;
#if !UNITY_WEBGL || UNITY_EDITOR
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
#endif
    }

    static void LoadPass()
    {
        if (looked) return;
        looked = true;
#if !UNITY_WEBGL || UNITY_EDITOR
        surfaceMat = Make(SurfaceShader);
        screenMat = Make(ScreenShader);
        var bedN = Resources.Load<Texture2D>("Rendering/WarnLook/SlotBedN");
        var bedM = Resources.Load<Texture2D>("Rendering/WarnLook/SlotBedM");
        if (bedN == null || bedM == null) Debug.LogWarning("[FrontRoomsWarnLook] no pixel bed (Resources/Rendering/WarnLook/SlotBedN, SlotBedM)");
        foreach (var m in new[] { surfaceMat, screenMat })
        {
            if (m == null) continue;
            m.SetTexture(BedNId, bedN);
            m.SetTexture(BedMId, bedM);
        }
        // the Level 0 wallpaper's print and where it lies on a wall (the surface shader's metres / _TileSize x _BaseMap_ST x _PrintTex_ST)
        var wall = Paper();
        if (surfaceMat == null || wall == null || !wall.HasProperty("_PrintTex") || !wall.HasProperty("_TileSize")) return;
        var tile = wall.GetVector("_TileSize");
        Vector2 bs = wall.GetTextureScale("_BaseMap"), bo = wall.GetTextureOffset("_BaseMap"), ps = wall.GetTextureScale("_PrintTex"), po = wall.GetTextureOffset("_PrintTex");
        surfaceMat.SetTexture(PrintTexId, wall.GetTexture("_PrintTex"));
        surfaceMat.SetVector(PrintStId, new Vector4(bs.x / Mathf.Max(tile.x, 1e-3f) * ps.x, bs.y / Mathf.Max(tile.y, 1e-3f) * ps.y, bo.x * ps.x + po.x, bo.y * ps.y + po.y));
#endif
    }

    static Material Make(string name)
    {
        var shader = Shader.Find(name);
        if (shader != null && shader.isSupported) return new Material(shader) { name = name, hideFlags = HideFlags.HideAndDontSave };
        Debug.LogWarning("[FrontRoomsWarnLook] " + name + (shader == null ? " not found" : " not supported on this device") + ": that part of the look is off");
        return null;
    }

#if !UNITY_WEBGL || UNITY_EDITOR
    static LookPass pass;
    // the first frames of a run draw both passes once over nothing, behind the curtain, so that their pipelines are made there and not at the first approach
    int warm = 2;

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        var look = Current;
        if (look == null || look.map == null || camera == null || camera.cameraType != CameraType.Game || !Application.isPlaying) return;
        // (the caught TV takes one wider frame of the place right after the catch: the look stays out of that one,
        // and once its own picture covers the screen, when the game camera draws nothing any more)
        if (!ReferenceEquals(camera, look.cam) || FrontRoomsCaughtTv.TakingWide || camera.cullingMask == 0) return;
        try
        {
            var surface = SurfaceMaterial != null && (look.warm > 0 || look.InView(camera));
            var screen = ScreenMaterial != null && (look.warm > 0 || look.ScreenOn);
            if (!surface && !screen) return;
            if (look.warm > 0)
            {
                look.warm--;
                if (!look.ScreenOn) screenMat.SetVector(AgeWId, new Vector4(-1f, 1f, 1f, 0f));
            }
            var data = camera.GetUniversalAdditionalCameraData();
            if (data == null || data.renderType != CameraRenderType.Base || data.scriptableRenderer == null) return;
            if (pass == null) pass = new LookPass();
            pass.look = look;
            pass.surface = surface;
            pass.screen = screen;
            data.scriptableRenderer.EnqueuePass(pass);
        }
        catch (Exception e) { Problem("camera", e); }
    }

    static bool told;
    static void Problem(string where, Exception e)
    {
        if (told) return;
        told = true;
        Debug.LogWarning("[FrontRoomsWarnLook] " + where + ": " + e);
    }

    static readonly int SizeId = Shader.PropertyToID("_ZD_Size"), DepthSizeId = Shader.PropertyToID("_ZD_DepthSize"), BodyTexId = Shader.PropertyToID("_ZD_Body"), BodyVpId = Shader.PropertyToID("_ZD_BodyVP"),
        BareTexId = Shader.PropertyToID("_ZD_Bare"), BareOnId = Shader.PropertyToID("_ZD_BareOn"), HandTexId = Shader.PropertyToID("_ZD_Hand"), HandOnId = Shader.PropertyToID("_ZD_HandOn"), BlitTexId = Shader.PropertyToID("_BlitTexture"), BlitScaleId = Shader.PropertyToID("_BlitScaleBias");

    // the Relay's renderers (its glove, its lens and all): looked up anew every second
    readonly List<Renderer> bodyParts = new List<Renderer>();
    float bodyPartsAt = -1f;

    bool BodyParts()
    {
        if (rig == null || relayLoss <= 0f || !(haveA || staged)) return false;
        if (bodyParts.Count == 0 || clock >= bodyPartsAt) { rig.GetComponentsInChildren(true, bodyParts); bodyPartsAt = clock + 1f; }
        for (var i = 0; i < bodyParts.Count; i++) if (Drawn(bodyParts[i]) && bodyParts[i].isVisible) return true;
        return false;
    }

    // the walls coming off (FrontRoomsWallDamage): its renderers; a material with the wallpaper's print, or the office's paint (_DetailKind 1), is what is still on the wall, every other one bare
    static readonly int DetailKindId = Shader.PropertyToID("_DetailKind");
    static bool Covered(Material m) => m.IsKeywordEnabled("_FR_PRINT") || m.IsKeywordEnabled("_FR_DETAIL") && m.HasProperty(DetailKindId) && Mathf.Approximately(m.GetVector(DetailKindId).x, 1f);
    readonly List<MeshRenderer> bareParts = new List<MeshRenderer>();
    float barePartsAt = -1f;

    bool BareParts()
    {
        if (clock >= barePartsAt)
        {
            // (only the child of the map that holds its walls; null until the first one)
            barePartsAt = clock + .5f;
            var root = FrontRoomsWallDamage.Surfaces;
            if (root != null) root.GetComponentsInChildren(false, bareParts); else bareParts.Clear();
        }
        for (var i = 0; i < bareParts.Count; i++) if (Drawn(bareParts[i]) && bareParts[i].isVisible) return true;
        return false;
    }

    static bool Drawn(Renderer r) => r != null && r.enabled && r.gameObject.activeInHierarchy && (r is SkinnedMeshRenderer || r is MeshRenderer);

    sealed class LookPass : ScriptableRenderPass
    {
        public FrontRoomsWarnLook look;
        public bool surface, screen;
        readonly MaterialPropertyBlock surfaceProps = new MaterialPropertyBlock(), screenProps = new MaterialPropertyBlock();
        static readonly List<Material> slots = new List<Material>();

        public LookPass()
        {
            renderPassEvent = RenderPassEvent.AfterRenderingPostProcessing;
            profilingSampler = new ProfilingSampler("FrontRoomsWarnLook");
            ConfigureInput(ScriptableRenderPassInput.Depth);
            requiresIntermediateTexture = true;
        }

        sealed class BodyData
        {
            public Material material;
            public Matrix4x4 vp;
            public readonly List<Renderer> parts = new List<Renderer>();
            public readonly List<int> slots = new List<int>(), passes = new List<int>();

            public void Clear() { parts.Clear(); slots.Clear(); passes.Clear(); }
            public void Add(Renderer r, int slot, int pass) { parts.Add(r); slots.Add(slot); passes.Add(pass); }
        }

        sealed class HandData
        {
            public RendererListHandle list;
            public TextureHandle target;
            public Matrix4x4 view, proj, camView, camProj;
        }

        sealed class DrawData
        {
            public Material material;
            public MaterialPropertyBlock props;
            public TextureHandle source, depth, body, hand, bare;
            public Vector4 size, depthSize, edge6;
            public float bareBlack;
        }

        public override void RecordRenderGraph(RenderGraph graph, ContextContainer frame)
        {
            // an exception escaping URP's record aborts the camera's frame: this one stays out instead
            try { Record(graph, frame); }
            catch (Exception e) { Problem("record", e); }
        }

        void Record(RenderGraph graph, ContextContainer frame)
        {
            var resources = frame.Get<UniversalResourceData>();
            var cameraData = frame.Get<UniversalCameraData>();
            if (look == null || look.map == null || resources.isActiveTargetBackBuffer) return;
            var color = resources.cameraColor;
            var depth = resources.cameraDepthTexture;
            if (!color.IsValid() || surface && !depth.IsValid()) return;
            var desc = graph.GetTextureDesc(color);
            desc.clearBuffer = false;
            desc.msaaSamples = MSAASamples.None;
            desc.bindTextureMS = false;
            desc.useMipMap = false;
            desc.autoGenerateMips = false;
            var size = new Vector4(desc.width, desc.height, 1f / Mathf.Max(1, desc.width), 1f / Mathf.Max(1, desc.height));
            if (surface)
            {
                var dd = graph.GetTextureDesc(depth);
                var body = look.BodyParts() ? DrawDepths(graph, cameraData, desc.width, desc.height, false) : TextureHandle.nullHandle;
                var bare = look.BareParts() ? DrawDepths(graph, cameraData, desc.width, desc.height, true) : TextureHandle.nullHandle;
                var hand = DrawHand(graph, cameraData, desc.width, desc.height);
                desc.name = "FR warn surfaces";
                var to = graph.CreateTexture(desc);
                using (var builder = graph.AddRasterRenderPass<DrawData>("FrontRoomsWarnLook surfaces", out var d, profilingSampler))
                {
                    builder.SetRenderAttachment(to, 0, AccessFlags.WriteAll);
                    builder.UseTexture(color);
                    builder.UseTexture(depth);
                    if (body.IsValid()) builder.UseTexture(body);
                    if (hand.IsValid()) builder.UseTexture(hand);
                    if (bare.IsValid()) builder.UseTexture(bare);
                    d.bare = bare;
                    d.bareBlack = FrontRoomsWarnTuning.Active.bareBlack;
                    d.material = surfaceMat;
                    d.props = surfaceProps;
                    d.source = color;
                    d.depth = depth;
                    d.body = body;
                    d.hand = hand;
                    d.size = size;
                    d.depthSize = new Vector4(dd.width, dd.height, 1f / Mathf.Max(1, dd.width), 1f / Mathf.Max(1, dd.height));
                    d.edge6 = new Vector4(body.IsValid() ? 1f : 0f, 0f, look.relayLoss, 0f);
                    builder.SetRenderFunc(static (DrawData x, RasterGraphContext ctx) =>
                    {
                        x.props.Clear();
                        x.props.SetTexture(BlitTexId, x.source);
                        x.props.SetVector(BlitScaleId, new Vector4(1f, 1f, 0f, 0f));
                        x.props.SetVector(SizeId, x.size);
                        x.props.SetVector(DepthSizeId, x.depthSize);
                        x.props.SetVector(Edge6Id, x.edge6);
                        x.props.SetFloat(HandOnId, x.hand.IsValid() ? 1f : 0f);
                        if (x.body.IsValid()) x.props.SetTexture(BodyTexId, x.body);
                        if (x.hand.IsValid()) x.props.SetTexture(HandTexId, x.hand);
                        x.props.SetVector(BareOnId, new Vector4(x.bare.IsValid() ? 1f : 0f, x.bareBlack, 0f, 0f));
                        if (x.bare.IsValid()) x.props.SetTexture(BareTexId, x.bare);
                        ctx.cmd.DrawProcedural(Matrix4x4.identity, x.material, 0, MeshTopology.Triangles, 3, 1, x.props);
                    });
                }
                color = to;
            }
            if (screen)
            {
                desc.name = "FR warn screen";
                desc.filterMode = FilterMode.Bilinear;
                var to = graph.CreateTexture(desc);
                using (var builder = graph.AddRasterRenderPass<DrawData>("FrontRoomsWarnLook screen", out var d, profilingSampler))
                {
                    builder.SetRenderAttachment(to, 0, AccessFlags.WriteAll);
                    builder.UseTexture(color);
                    d.material = screenMat;
                    d.props = screenProps;
                    d.source = color;
                    d.size = size;
                    builder.SetRenderFunc(static (DrawData x, RasterGraphContext ctx) =>
                    {
                        x.props.Clear();
                        x.props.SetTexture(BlitTexId, x.source);
                        x.props.SetVector(BlitScaleId, new Vector4(1f, 1f, 0f, 0f));
                        x.props.SetVector(SizeId, x.size);
                        ctx.cmd.DrawProcedural(Matrix4x4.identity, x.material, 0, MeshTopology.Triangles, 3, 1, x.props);
                    });
                }
                color = to;
            }
            resources.cameraColor = color;
            FramesDrawn++;
        }

        // 1. the Relay, or the walls coming off: how far from the eye each of their pixels is, with the camera's own matrices
        TextureHandle DrawDepths(RenderGraph graph, UniversalCameraData cameraData, int w, int h, bool bare)
        {
            var target = graph.CreateTexture(new TextureDesc(w, h) { format = GraphicsFormat.R16_SFloat, filterMode = FilterMode.Point, name = bare ? "FR warn bare walls" : "FR warn Relay", clearBuffer = true, clearColor = Color.clear });
            var z = graph.CreateTexture(new TextureDesc(w, h) { format = GraphicsFormat.D32_SFloat, name = bare ? "FR warn bare walls depth" : "FR warn Relay depth", clearBuffer = true });
            using (var builder = graph.AddRasterRenderPass<BodyData>(bare ? "FrontRoomsWarnLook bare walls" : "FrontRoomsWarnLook Relay", out var d, profilingSampler))
            {
                builder.SetRenderAttachment(target, 0, AccessFlags.Write);
                builder.SetRenderAttachmentDepth(z, AccessFlags.Write);
                d.material = surfaceMat;
                d.vp = GL.GetGPUProjectionMatrix(cameraData.GetProjectionMatrix(), true) * cameraData.GetViewMatrix();
                d.Clear();
                if (bare)
                    foreach (var r in look.bareParts)
                    {
                        if (!Drawn(r)) continue;
                        r.GetSharedMaterials(slots);
                        for (var i = 0; i < slots.Count; i++) if (slots[i] != null) d.Add(r, i, Covered(slots[i]) ? 4 : 3);
                    }
                else
                    foreach (var r in look.bodyParts)
                    {
                        if (!Drawn(r)) continue;
                        r.GetSharedMaterials(slots);
                        for (var i = 0; i < slots.Count; i++) d.Add(r, i, 1);
                    }
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc(static (BodyData x, RasterGraphContext ctx) =>
                {
                    ctx.cmd.SetGlobalMatrix(BodyVpId, x.vp);
                    for (var i = 0; i < x.parts.Count; i++) ctx.cmd.DrawRenderer(x.parts[i], x.material, x.slots[i], x.passes[i]);
                });
            }
            return target;
        }

        // 2. the phone in the hand: no depth texture holds it
        TextureHandle DrawHand(RenderGraph graph, UniversalCameraData cameraData, int w, int h)
        {
            if (!FrontRoomsPhoneBody.MaskList(graph, cameraData.camera, surfaceMat, 2, out var list, out var view, out var proj)) return TextureHandle.nullHandle;
            var target = graph.CreateTexture(new TextureDesc(w, h) { format = GraphicsFormat.R8_UNorm, filterMode = FilterMode.Point, name = "FR warn hand", clearBuffer = true, clearColor = Color.clear });
            using (var builder = graph.AddRasterRenderPass<HandData>("FrontRoomsWarnLook hand", out var d, profilingSampler))
            {
                builder.SetRenderAttachment(target, 0, AccessFlags.Write);
                builder.UseRendererList(list);
                d.list = list;
                d.target = target;
                d.view = view;
                d.proj = proj;
                d.camView = cameraData.GetViewMatrix();
                d.camProj = cameraData.GetProjectionMatrix();
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc(static (HandData x, RasterGraphContext ctx) =>
                {
                    var flip = ctx.GetTextureUVOrigin(x.target) == TextureUVOrigin.BottomLeft;
                    RenderingUtils.SetViewAndProjectionMatrices(ctx.cmd, x.view, GL.GetGPUProjectionMatrix(x.proj, flip), false);
                    ctx.cmd.DrawRendererList(x.list);
                    RenderingUtils.SetViewAndProjectionMatrices(ctx.cmd, x.camView, GL.GetGPUProjectionMatrix(x.camProj, flip), false);
                });
            }
            return target;
        }
    }
#endif
}
