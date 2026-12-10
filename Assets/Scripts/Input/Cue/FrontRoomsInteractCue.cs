// The interact cue (交互设计, 2026-12-09). From QA's 12-06 playtest (iPad + pad: small usable things were hard to find and aim
// at) Red asked for a highlight or outline on usable objects; after a survey of how games mark them and films of ten styles
// (Documentation/research/interaction/interact_cue/), Red, in 交互设计's chat: "选择H1，但是这个提亮我希望能够是渐变提亮，而不是
// 直接就亮", then "0.5秒即可". H1 is Thief's "frob" lift: the object under the crosshair lights up a little, nothing else is marked.
//
// Each frame FrontRooms3DGame.UpdateAim hands over what the crosshair is on (a close-up target, a key, a door, the phone or a
// set on the desk; never glass or a pane being broken: rule 11). Its renderers carry a spare rendering-layer bit (12; 13 for the
// object just left while it fades; light layers are off, so the bits change no lighting), and one URP pass after transparents
// draws them again with Hidden/FrontRooms/CueLift: colour x 1.30 plus 0.04 paper self-light, depth-tested (never through a wall).
// The lift rises over 0.5 s and falls over 0.25 s on a linear clock drawn through smoothstep. Leaving mid-rise falls from where it
// was, and coming back mid-fall rises again from there, so nothing pops; a crosshair passing over a key for two frames lifts it
// about 5 % (100 ms ramps: 74 %). A large target (bounds over 1.2 m: a door) gets half. Nothing is drawn in a frame the game does
// not aim (a pause, a close-up, a caught frame).
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.RenderGraphModule;
using UnityEngine.Rendering.RendererUtils;
using UnityEngine.Rendering.Universal;

public static class FrontRoomsInteractCue
{
    /// <summary>Seconds for the lift to rise and to fall (Red 2026-12-09: 0.5 s up; down at half, as in the films).</summary>
    public const float RiseSeconds = .5f, FallSeconds = .25f;
    /// <summary>The lift at full: colour x (1 + Amount), plus Lift of paper.</summary>
    const float Amount = .30f, Lift = .04f;
    const int AimBit = 12, FadeBit = 13;
    /// <summary>The cue's rendering-layer bits. Code that copies a renderer's renderingLayerMask into a new renderer clears these
    /// (游戏视觉 12-09: the placard's key line, the station paper's overlay), or the copy carries the lift wherever anything is
    /// aimed.</summary>
    public const uint Bits = (1u << AimBit) | (1u << FadeBit);
    static readonly Color Paper = new Color(.957f, .945f, .910f, 1f);   // #F4F1E8

    /// <summary>False: nothing is lifted (for a future ASSIST row or a test).</summary>
    public static bool Enabled = true;

    static readonly HashSet<Renderer> aimNow = new HashSet<Renderer>();
    static readonly HashSet<Renderer> fadeNow = new HashSet<Renderer>();
    static readonly List<Renderer> want = new List<Renderer>();
    static readonly List<Renderer> scratch = new List<Renderer>();
    static readonly List<Renderer> keep = new List<Renderer>();
    static readonly Dictionary<Object, Renderer[]> renderersOf = new Dictionary<Object, Renderer[]>();
    // Levels 0..1 on a linear clock: the aimed set rises at 1 / RiseSeconds per second, the set just left falls at 1 / FallSeconds.
    static float aimLevel, fadeLevel, aimScale = 1f, fadeScale = 1f;
    static int lastFrame = -10, levelFrame = -1;
    static CuePass pass;
    static bool hooked;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Hook()
    {
        if (hooked) return;
        hooked = true;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
    }

    static float Smooth(float x) { x = Mathf.Clamp01(x); return x * x * (3f - 2f * x); }

    /// <summary>Once a frame, after the game's aim: what the crosshair is on, or null. A FrontRoomsInspectable, a Collider (a door
    /// lifts its leaf), or any other component or GameObject (its renderers: 关卡设计's desk targets, the guard's phone and the
    /// shut key cabinet, which the aim reaches through a proxy trigger).</summary>
    public static void Aim(UnityEngine.Object thing, FrontRoomsMapWorld map)
    {
        lastFrame = Time.frameCount;
        want.Clear();
        if (Enabled && thing != null) want.AddRange(RenderersOf(thing, map));
        var same = want.Count == aimNow.Count;
        if (same) foreach (var r in want) if (!aimNow.Contains(r)) { same = false; break; }
        if (!same)
        {
            // The object just left falls from the level it had reached; coming back to it rises again from its level.
            var back = want.Count > 0 && want.Count == fadeNow.Count;
            if (back) foreach (var r in want) if (!fadeNow.Contains(r)) { back = false; break; }
            var resume = back ? fadeLevel : 0f;
            Mark(fadeNow, null, FadeBit);
            fadeLevel = 0f;
            foreach (var r in aimNow)
                if (r != null && !want.Contains(r) && fadeNow.Add(r)) r.renderingLayerMask |= 1u << FadeBit;
            if (fadeNow.Count > 0) { fadeLevel = aimLevel; fadeScale = aimScale; }
            Mark(aimNow, want, AimBit);
            aimLevel = resume;
            aimScale = Scale(aimNow);
        }
        if (levelFrame != Time.frameCount)
        {
            levelFrame = Time.frameCount;
            var dt = Time.deltaTime;
            if (aimNow.Count > 0) aimLevel = Mathf.Min(1f, aimLevel + dt / RiseSeconds);
            fadeLevel = Mathf.Max(0f, fadeLevel - dt / FallSeconds);
        }
        if (fadeNow.Count > 0 && fadeLevel <= 0f) Mark(fadeNow, null, FadeBit);
    }

    static void Mark(HashSet<Renderer> now, List<Renderer> wanted, int bit)
    {
        var mask = 1u << bit;
        scratch.Clear();
        foreach (var r in now) if (r == null || wanted == null || !wanted.Contains(r)) scratch.Add(r);
        foreach (var r in scratch)
        {
            now.Remove(r);
            if (r != null) r.renderingLayerMask &= ~mask;
        }
        if (wanted == null) return;
        foreach (var r in wanted) if (r != null && now.Add(r)) r.renderingLayerMask |= mask;
    }

    static float Scale(HashSet<Renderer> set)
    {
        var any = false;
        var b = new Bounds();
        foreach (var r in set)
        {
            if (r == null) continue;
            if (!any) { b = r.bounds; any = true; } else b.Encapsulate(r.bounds);
        }
        return any && b.size.magnitude > 1.2f ? .5f : 1f;
    }

    // A close-up target: its renderers. A collider: its door leaf (the hinge's renderers), its own renderers or, for a small
    // trigger with none (a key on its hook), its parent's when they span under 1.5 m. Any other component or a GameObject: its
    // renderers. Mesh renderers only; never glass; never a screen's picture (a lift there reads as the screen coming on: the casing
    // lifts, the picture does not); never a renderer with mask 0 (URP skips those on purpose: a glass RT body proxy, the Relay's
    // glass mirror; a cue bit would make it draw); never the player's own layer (30). Cached per object; a destroyed renderer
    // refreshes the entry.
    static Renderer[] RenderersOf(Object o, FrontRoomsMapWorld map)
    {
        if (renderersOf.TryGetValue(o, out var cached) && cached != null && System.Array.TrueForAll(cached, r => r != null)) return cached;
        if (renderersOf.Count > 512) renderersOf.Clear();
        Renderer[] found = null;
        if (o is FrontRoomsInspectable t) found = t.GetComponentsInChildren<Renderer>();
        else if (o is Collider c)
        {
            var door = map != null ? map.DoorOf(c) : null;
            if (door != null && door.hinge != null) found = door.hinge.GetComponentsInChildren<Renderer>();
            else
            {
                found = c.GetComponentsInChildren<Renderer>();
                if ((found == null || found.Length == 0) && c.transform.parent != null)
                {
                    var parent = c.transform.parent.GetComponentsInChildren<Renderer>();
                    var b = new Bounds();
                    var any = false;
                    foreach (var r in parent) if (r != null) { if (!any) { b = r.bounds; any = true; } else b.Encapsulate(r.bounds); }
                    if (any && b.size.magnitude < 1.5f) found = parent;
                }
            }
        }
        else if (o is Component comp) found = comp.GetComponentsInChildren<Renderer>();
        else if (o is GameObject go) found = go.GetComponentsInChildren<Renderer>();
        keep.Clear();
        if (found != null)
            foreach (var r in found)
            {
                if (r == null || !(r is MeshRenderer || r is SkinnedMeshRenderer) || r.gameObject.layer == 30) continue;
                if (r.renderingLayerMask == 0u || Unlifted(r)) continue;
                keep.Add(r);
            }
        var arr = keep.ToArray();
        renderersOf[o] = arr;
        return arr;
    }

    // Glass and the screens' pictures (游戏视觉 12-09: the CRT terminal and the TV, the phone's LCD and dot panel, which Red's RT3
    // keeps dark until the take) on any of the renderer's materials.
    static bool Unlifted(Renderer r)
    {
        foreach (var m in r.sharedMaterials)
        {
            if (m == null || m.shader == null) continue;
            var n = m.shader.name;
            if (n.Contains("Glass") || n == "FrontRooms/ScreenVideo" || n == "FrontRooms/PhoneLCD" || n == "FrontRooms/PhoneDots") return true;
        }
        return false;
    }

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        // Only while the game aims (this frame or the last) and something is lifted.
        if (aimNow.Count + fadeNow.Count == 0 || Time.frameCount - lastFrame > 1 || camera == null || camera.cameraType != CameraType.Game) return;
        if ((camera.cullingMask & 1) == 0) return;   // a camera that draws no world (a HUD capture)
        var data = camera.GetUniversalAdditionalCameraData();
        if (data == null || data.renderType != CameraRenderType.Base) return;
        var renderer = data.scriptableRenderer;
        if (renderer == null) return;
        if (pass == null) pass = new CuePass { renderPassEvent = RenderPassEvent.AfterRenderingTransparents };
        renderer.EnqueuePass(pass);
    }

    sealed class CuePass : ScriptableRenderPass
    {
        static readonly ShaderTagId[] Tags = { new ShaderTagId("UniversalForward"), new ShaderTagId("UniversalForwardOnly"), new ShaderTagId("SRPDefaultUnlit") };
        sealed class DrawData { public readonly List<RendererListHandle> lists = new List<RendererListHandle>(); }
        Material aimMat, fadeMat;
        bool shaderMissing;

        public CuePass() { profilingSampler = new ProfilingSampler("FR InteractCue"); }

        Material Make()
        {
            var s = Shader.Find("Hidden/FrontRooms/CueLift");
            if (s == null || !s.isSupported)
            {
                if (!shaderMissing) { shaderMissing = true; UnityEngine.Debug.LogWarning("[FrontRooms] Interact cue: Hidden/FrontRooms/CueLift missing or unsupported; no lift."); }
                return null;
            }
            var m = CoreUtils.CreateEngineMaterial(s);
            m.SetFloat("_CueAmount", Amount);
            m.SetColor("_CueColor", Paper);
            m.SetFloat("_CueLift", Lift);
            return m;
        }

        static void Add(RenderGraph rg, UniversalRenderingData rd, Camera cam, IRasterRenderGraphBuilder b, DrawData d, int bit, Material m, int passIndex)
        {
            var desc = new RendererListDesc(Tags, rd.cullResults, cam)
            {
                renderQueueRange = RenderQueueRange.all,
                sortingCriteria = SortingCriteria.CommonOpaque,
                renderingLayerMask = 1u << bit,
                overrideMaterial = m,
                overrideMaterialPassIndex = passIndex,
            };
            var h = rg.CreateRendererList(desc);
            b.UseRendererList(h);
            d.lists.Add(h);
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            var res = frameData.Get<UniversalResourceData>();
            if (!res.activeColorTexture.IsValid() || !res.activeDepthTexture.IsValid()) return;
            if (aimMat == null) aimMat = Make();
            if (fadeMat == null) fadeMat = Make();
            if (aimMat == null || fadeMat == null) return;
            var gA = aimNow.Count > 0 ? Smooth(aimLevel) * aimScale : 0f;
            var gF = fadeNow.Count > 0 ? Smooth(fadeLevel) * fadeScale : 0f;
            if (gA <= 0f && gF <= 0f) return;
            aimMat.SetFloat("_CueGain", gA);
            fadeMat.SetFloat("_CueGain", gF);
            var cam = frameData.Get<UniversalCameraData>().camera;
            var rd = frameData.Get<UniversalRenderingData>();
            using (var b = renderGraph.AddRasterRenderPass<DrawData>("FR Interact cue", out var d, profilingSampler))
            {
                d.lists.Clear();   // pass data is pooled: a reused DrawData still holds an earlier frame's handles
                b.SetRenderAttachment(res.activeColorTexture, 0, AccessFlags.ReadWrite);
                b.SetRenderAttachmentDepth(res.activeDepthTexture, AccessFlags.Read);
                for (var p = 0; p < 2; p++)   // 0 multiply, 1 paper lift
                {
                    if (gA > 0f) Add(renderGraph, rd, cam, b, d, AimBit, aimMat, p);
                    if (gF > 0f) Add(renderGraph, rd, cam, b, d, FadeBit, fadeMat, p);
                }
                b.AllowPassCulling(false);
                b.SetRenderFunc((DrawData x, RasterGraphContext ctx) => { foreach (var h in x.lists) ctx.cmd.DrawRendererList(h); });
            }
        }
    }
}
