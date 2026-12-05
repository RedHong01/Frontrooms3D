using System;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;
using UnityEngine.Rendering.RenderGraphModule;
using UnityEngine.Rendering.Universal;

// THE AIR, the render graph pass (see FrontRoomsAir.cs). ASCII only.
//
// Enqueued from beginCameraRendering for the game camera at AfterRenderingTransparents: after the transparents (no split of
// URP's merged opaque + transparent native pass, the GlassRT lesson), before depth of field, TAA, bloom, tone mapping and
// grade, so the air is graded with the scene; and BEFORE the raised phone, which FrontRoomsPhoneBody draws at the same event
// (its world dim, depth punch and handset; layer 29 is in no depth texture, so air drawn after it would fog the handset with
// the room behind). At one event URP keeps the enqueue order (ScriptableRenderer's stable sort), and this hook subscribes
// before the scene loads, so before the phone's OnEnable: the air always comes first. (A held key is safe either way: it is
// in the camera depth, 0.3-0.5 m from the eye, so it gets almost no air.) Two raster passes:
//   1. "FrontRoomsAir haze": the march (desktop) or the analytic form (handhelds) into a reduced RGBA16F target, out
//      (in-scatter, transmittance), reading the camera depth.
//   2. "FrontRoomsAir composite": onto the camera colour, the depth-aware upsample (Blend One SrcAlpha), then the motes
//      (additive, soft depth test against the camera depth).
public static partial class FrontRoomsAir
{
    const int ShaderPassMarch = 0, ShaderPassAnalytic = 1, ShaderPassComposite = 2, ShaderPassMotes = 3;

    static readonly int IdDepth = Shader.PropertyToID("_AirDepth");
    static readonly int IdDepthSize = Shader.PropertyToID("_AirDepthSize");
    static readonly int IdInvVP = Shader.PropertyToID("_AirInvVP");
    static readonly int IdVP = Shader.PropertyToID("_AirVP");
    static readonly int IdHaze = Shader.PropertyToID("_AirHaze");
    static readonly int IdHazeSize = Shader.PropertyToID("_AirHazeSize");
    static readonly int IdCamPos = Shader.PropertyToID("_AirCamPos");
    static readonly int IdCamRight = Shader.PropertyToID("_AirCamRight");
    static readonly int IdCamUp = Shader.PropertyToID("_AirCamUp");
    static readonly int IdCamFwd = Shader.PropertyToID("_AirCamFwd");
    static readonly int IdScreen = Shader.PropertyToID("_AirScreen");

    sealed class HazeData
    {
        public Material mat;
        public MaterialPropertyBlock props;
        public int shaderPass;
        public TextureHandle depth;
        public Matrix4x4 view, proj;
        public Vector4 depthSize, camPos, camRight, camUp, camFwd, screen;
    }

    sealed class CompositeData
    {
        public Material mat;
        public MaterialPropertyBlock props;
        public TextureHandle depth, haze, color;
        public Matrix4x4 view, proj;
        public Vector4 depthSize, hazeSize, camPos, camRight, camUp, camFwd, screen;
        public int motes;
    }

    // Unity's render textures keep OpenGL's bottom-left origin (the projection is flipped on Metal and D3D when rendering into
    // one): GL.GetGPUProjectionMatrix(proj, true) then gives the matrix the target was drawn with.
    static Matrix4x4 GpuViewProjection(Matrix4x4 view, Matrix4x4 proj, bool renderIntoTexture)
    {
        return GL.GetGPUProjectionMatrix(proj, renderIntoTexture) * view;
    }

    static void SetCameraProps(MaterialPropertyBlock props, Vector4 camPos, Vector4 camRight, Vector4 camUp, Vector4 camFwd, Vector4 screen)
    {
        props.SetVector(IdCamPos, camPos);
        props.SetVector(IdCamRight, camRight);
        props.SetVector(IdCamUp, camUp);
        props.SetVector(IdCamFwd, camFwd);
        props.SetVector(IdScreen, screen);
    }

    sealed class AirPass : ScriptableRenderPass
    {
        Material mat;
        FrontRoomsAirMethod method;
        readonly MaterialPropertyBlock hazeProps = new MaterialPropertyBlock();
        readonly MaterialPropertyBlock compositeProps = new MaterialPropertyBlock();

        public AirPass()
        {
            renderPassEvent = RenderPassEvent.AfterRenderingTransparents;
            profilingSampler = new ProfilingSampler("FrontRoomsAir");
            ConfigureInput(ScriptableRenderPassInput.Depth);
            requiresIntermediateTexture = true;
        }

        public void Setup(Material material, FrontRoomsAirMethod airMethod, Camera cam)
        {
            mat = material;
            method = airMethod;
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            // an exception escaping URP's record aborts the camera's frame: fail closed instead
            try { Record(renderGraph, frameData); }
            catch (Exception e) { Problem("record", e); }
        }

        void Record(RenderGraph renderGraph, ContextContainer frameData)
        {
            if (mat == null) return;
            var motes = MoteCount;
            if (method == FrontRoomsAirMethod.Off && motes <= 0) return;
            var resources = frameData.Get<UniversalResourceData>();
            var cameraData = frameData.Get<UniversalCameraData>();
            var lightData = frameData.Get<UniversalLightData>();
            if (resources.isActiveTargetBackBuffer) return;
            var depth = resources.cameraDepthTexture;
            var color = resources.activeColorTexture;
            if (!depth.IsValid() || !color.IsValid()) return;
            var cam = cameraData.camera;
            if (cam == null) return;
            var t = cam.transform;
            var p = t.position;
            PrepareFrame(mat, cam, p, lightData.visibleLights, method);

            var desc = cameraData.cameraTargetDescriptor;
            var fw = Mathf.Max(1, desc.width);
            var fh = Mathf.Max(1, desc.height);
            var scale = ResolutionFor(method);
            var w = Mathf.Max(1, Mathf.RoundToInt(fw * scale));
            var h = Mathf.Max(1, Mathf.RoundToInt(fh * scale));
            var td = new TextureDesc(w, h)
            {
                format = GraphicsFormat.R16G16B16A16_SFloat,
                filterMode = FilterMode.Point,
                wrapMode = TextureWrapMode.Clamp,
                name = "FrontRoomsAir haze",
                clearBuffer = false,
                msaaSamples = MSAASamples.None,
            };
            var hazeTex = renderGraph.CreateTexture(td);
            var view = cameraData.GetViewMatrix();
            var proj = cameraData.GetProjectionMatrix();
            var depthSize = new Vector4(fw, fh, 1f / fw, 1f / fh);
            var r = t.right;
            var u = t.up;
            var f = t.forward;
            var camPos = new Vector4(p.x, p.y, p.z, 0f);
            var camRight = new Vector4(r.x, r.y, r.z, 0f);
            var camUp = new Vector4(u.x, u.y, u.z, 0f);
            var camFwd = new Vector4(f.x, f.y, f.z, 0f);
            var tanHalf = Mathf.Abs(proj.m11) > 1e-6f ? 1f / Mathf.Abs(proj.m11) : Mathf.Tan(cam.fieldOfView * .5f * Mathf.Deg2Rad);
            var screen = new Vector4(fw, fh, tanHalf, 0f);

            if (method == FrontRoomsAirMethod.Off)
            {
                // the haze off (option 2): only the motes, lit by the same lamps through the same wall rows
                using (var builder = renderGraph.AddRasterRenderPass<CompositeData>("FrontRoomsAir motes", out var data, profilingSampler))
                {
                    builder.SetRenderAttachment(color, 0, AccessFlags.ReadWrite);
                    builder.UseTexture(depth, AccessFlags.Read);
                    data.mat = mat;
                    data.props = compositeProps;
                    data.depth = depth;
                    data.color = color;
                    data.view = view;
                    data.proj = proj;
                    data.depthSize = depthSize;
                    data.camPos = camPos;
                    data.camRight = camRight;
                    data.camUp = camUp;
                    data.camFwd = camFwd;
                    data.screen = screen;
                    data.motes = motes;
                    builder.AllowPassCulling(false);
                    builder.SetRenderFunc((CompositeData d, RasterGraphContext ctx) =>
                    {
                        Texture depthTex = d.depth;
                        d.props.SetTexture(IdDepth, depthTex);
                        d.props.SetVector(IdDepthSize, d.depthSize);
                        var colorFlipped = ctx.GetTextureUVOrigin(d.color) == TextureUVOrigin.BottomLeft;
                        d.props.SetMatrix(IdVP, GpuViewProjection(d.view, d.proj, colorFlipped));
                        SetCameraProps(d.props, d.camPos, d.camRight, d.camUp, d.camFwd, d.screen);
                        ctx.cmd.DrawProcedural(Matrix4x4.identity, d.mat, ShaderPassMotes, MeshTopology.Triangles, d.motes * 6, 1, d.props);
                    });
                }
                MarkDrawn();
                return;
            }

            using (var builder = renderGraph.AddRasterRenderPass<HazeData>("FrontRoomsAir haze", out var data, profilingSampler))
            {
                builder.SetRenderAttachment(hazeTex, 0, AccessFlags.Write);
                builder.UseTexture(depth, AccessFlags.Read);
                data.mat = mat;
                data.props = hazeProps;
                data.shaderPass = method == FrontRoomsAirMethod.Analytic ? ShaderPassAnalytic : ShaderPassMarch;
                data.depth = depth;
                data.view = view;
                data.proj = proj;
                data.depthSize = depthSize;
                data.camPos = camPos;
                data.camRight = camRight;
                data.camUp = camUp;
                data.camFwd = camFwd;
                data.screen = screen;
                builder.AllowPassCulling(false);
                builder.SetRenderFunc((HazeData d, RasterGraphContext ctx) =>
                {
                    var flipped = ctx.GetTextureUVOrigin(d.depth) == TextureUVOrigin.BottomLeft;
                    Texture depthTex = d.depth;
                    d.props.SetTexture(IdDepth, depthTex);
                    d.props.SetVector(IdDepthSize, d.depthSize);
                    d.props.SetMatrix(IdInvVP, GpuViewProjection(d.view, d.proj, flipped).inverse);
                    SetCameraProps(d.props, d.camPos, d.camRight, d.camUp, d.camFwd, d.screen);
                    ctx.cmd.DrawProcedural(Matrix4x4.identity, d.mat, d.shaderPass, MeshTopology.Triangles, 3, 1, d.props);
                });
            }

            using (var builder = renderGraph.AddRasterRenderPass<CompositeData>("FrontRoomsAir composite", out var data, profilingSampler))
            {
                builder.SetRenderAttachment(color, 0, AccessFlags.ReadWrite);
                builder.UseTexture(hazeTex, AccessFlags.Read);
                builder.UseTexture(depth, AccessFlags.Read);
                data.mat = mat;
                data.props = compositeProps;
                data.depth = depth;
                data.haze = hazeTex;
                data.color = color;
                data.view = view;
                data.proj = proj;
                data.depthSize = depthSize;
                data.hazeSize = new Vector4(w, h, 1f / w, 1f / h);
                data.camPos = camPos;
                data.camRight = camRight;
                data.camUp = camUp;
                data.camFwd = camFwd;
                data.screen = screen;
                data.motes = motes;
                builder.AllowPassCulling(false);
                builder.SetRenderFunc((CompositeData d, RasterGraphContext ctx) =>
                {
                    var flipped = ctx.GetTextureUVOrigin(d.depth) == TextureUVOrigin.BottomLeft;
                    Texture depthTex = d.depth;
                    Texture hazeT = d.haze;
                    d.props.SetTexture(IdDepth, depthTex);
                    d.props.SetTexture(IdHaze, hazeT);
                    d.props.SetVector(IdDepthSize, d.depthSize);
                    d.props.SetVector(IdHazeSize, d.hazeSize);
                    d.props.SetMatrix(IdInvVP, GpuViewProjection(d.view, d.proj, flipped).inverse);
                    var colorFlipped = ctx.GetTextureUVOrigin(d.color) == TextureUVOrigin.BottomLeft;
                    d.props.SetMatrix(IdVP, GpuViewProjection(d.view, d.proj, colorFlipped));
                    SetCameraProps(d.props, d.camPos, d.camRight, d.camUp, d.camFwd, d.screen);
                    ctx.cmd.DrawProcedural(Matrix4x4.identity, d.mat, ShaderPassComposite, MeshTopology.Triangles, 3, 1, d.props);
                    if (d.motes > 0) ctx.cmd.DrawProcedural(Matrix4x4.identity, d.mat, ShaderPassMotes, MeshTopology.Triangles, d.motes * 6, 1, d.props);
                });
            }
            MarkDrawn();
        }
    }
}
