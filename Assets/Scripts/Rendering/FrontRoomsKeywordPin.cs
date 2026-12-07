using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.RenderGraphModule;
using UnityEngine.Rendering.Universal;

// The keyword pin (title-time loading L1: tech_art's plan Frontrooms3D/Documentation/research/tech_art/40_title_loading.md
// section 4, "keyword pin"; Red 2026-12-04 23:55 in the tech_art chat, all as recommended). ASCII only.
//
// Why. Metal builds a pipeline state the first time a draw needs it. The game camera drew the title with neither
// _LIGHT_COOKIES nor _SHADOWS_SOFT, so the first soft-shadowed lamp after Space (+_SHADOWS_SOFT, 4,690 ms in the probe) and
// the start door's swing (+_LIGHT_COOKIES with the station TV's light, 5,452 ms) switched the keyword set of nearly every
// draw at once. Pinned, both keywords hold from the game camera's first frame for the whole session (title, play, every
// floor, retries), so no later light changes the set again; what is left (per material, mesh and target) the warm pass
// (FrontRoomsWarmPass) draws under the title's curtain.
//
// How, with no shadow slice anywhere (Lighting's review via tech_art, 12-05 00:1x), from URP 17.6's code (package
// com.unity.render-pipelines.universal@327d93d1cbc8, Runtime/):
//  - _SHADOWS_SOFT. URP writes it only after a RENDERED soft slice: AdditionalLightsShadowCasterPass.cs:812-882 (the loop
//    over rendered slices, then ShadowUtils.SetSoftShadowQualityShaderKeywords, ShadowUtils.cs:680-688); its empty-shadowmap
//    path never sets it (:1069-1076), and a light whose culling volume holds no caster renders no slice (Setup skips it on
//    GetShadowCasterBounds, :536-547). Every visible spot or point with a shadow still takes an atlas resolution request,
//    casters or not (AdditionalLightsShadowAtlasLayout.cs:117-160 via ShadowUtils.IsValidShadowCastingLight), packed last,
//    which with the lamp rows exactly full doubles the trimmed atlas. So no light can hold the keyword without a slice.
//    Instead, the KEYWORD PASS: a render-graph pass with no attachment at AfterRenderingShadows, recorded right after both
//    shadow passes and the camera set-up that follows them (UniversalRendererRenderGraph.cs:789-826), turns _SHADOWS_SOFT on
//    for the rest of the camera (URP clears it at the next camera, ScriptableRenderer.cs:1184). No light, no atlas request,
//    no slice, no caster pass: it can never cause URP's "Reduced additional punctual light shadows resolution" log.
//    Output-identical: a light with no slice returns 1 before any sampling (ShaderLibrary/Shadows.hlsl:405-410), and with
//    the keyword a light whose soft flag is 0 takes exactly the sample it takes without it (Shadows.hlsl:326-336); soft
//    lights set the keyword themselves anyway. _SHADOWS_SOFT_LOW/MEDIUM/HIGH stay off (per-light quality, ShadowUtils.cs:683).
//  - _LIGHT_COOKIES. URP enables it whenever a visible spot or point light has a cookie, shadow or not
//    (LightCookieManager.cs:388-426, 533-592). The KEYWORD LAMP: a black (colour 0) shadowless spot with a 4 x 4 white
//    cookie, a child of the game camera with a 0.12 m range (just past the 0.06 m near plane), so it is in every view and
//    adds exactly 0 to every pixel. With a cookie light present the main light's cookie reads "none" and every other light
//    reads cookie 1: the state the reception's TV light makes today.
// Only the game camera (FrontRooms3DGame.BackdropCamera, every render of it, any target) is pinned, and, while it lives, the
// warm pass's hidden twin (FrontRoomsWarmPass.Twin.cs: PinTwin / UnpinTwin), which draws the start level into its own target
// on the visible title and must meet the very keyword set of play: it gets its own keyword lamp (on the twin's layer, which
// its slices' culling mask holds: a camera culls lights by their object's layer) and the keyword pass. The structures, level
// designer and ads scenes keep today's state. WebGL keeps today's path (RULES 5). Off with -keywordPinOff, with
// -titleLoadingOff or FrontRooms3DGame.TitleLoadingForTools = 0 (today's start: the probe's baseline), or PinForTools = 0
// (the twin unpinned too, as the game camera).
// Nothing here sounds, reads the Relay or allocates per frame (the pass data is pooled by the render graph).
public static class FrontRoomsKeywordPin
{
    /// <summary>Tools: -1 as built (on wherever title-time loading is), 0 off, 1 on.</summary>
    public static int PinForTools = -1;

    public const string LampName = "FrontRooms keyword lamp";
    public const string PassName = "FrontRooms keyword pin";
    public const string OffArgument = "-keywordPinOff";
    /// <summary>The lamp's least range: past the game camera's 0.06 m near plane (FrontRooms3DGame.CreateCamera).</summary>
    public const float LampRange = .12f;

    // Made in Register (BeforeSceneLoad, main thread), not in a static initialiser (cf. FrontRoomsMetalGlassRTRendererFeature).
    static GlobalKeyword softShadows;
    static bool keywordReady;

    static PinPass pass;
    static Texture2D cookie;
    static Light lamp;
    static Camera known;
    static UniversalAdditionalCameraData knownData;
    static readonly HashSet<EntityId> rejected = new HashSet<EntityId>();
    static bool hooked, argsRead, pinOffArg, titleOffArg, announced, offAnnounced;
    static int lampChecks;

    /// <summary>True while the pin holds the game camera's keywords (the switches allow it and the camera has rendered).</summary>
    public static bool Holding { get; private set; }

    /// <summary>The game camera's lamp, or null (tools).</summary>
    public static Light Lamp => lamp;

    /// <summary>The warm pass's hidden twin while it lives (FrontRoomsWarmPass sets it), else null.</summary>
    internal static Camera Twin { get; private set; }
    static Light twinLamp;

    /// <summary>The warm pass's twin is made: pin it from its first render (its own lamp now, the pass at each render).</summary>
    internal static void PinTwin(Camera twin)
    {
        Twin = twin;
        if (twin != null && Allowed) EnsureTwinLamp(twin);
    }

    /// <summary>The twin ends (its run's finally): its lamp goes, nothing of the twin is pinned any more.</summary>
    internal static void UnpinTwin()
    {
        DropTwinLamp();
        Twin = null;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Unhook();
        PinForTools = -1;
        Twin = null;
        twinLamp = null;
        lamp = null;
        known = null;
        knownData = null;
        rejected.Clear();
        argsRead = false;
        announced = false;
        offAnnounced = false;
        lampChecks = 0;
        Holding = false;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Register()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        ReadArgs();
        if (!keywordReady) { softShadows = GlobalKeyword.Create("_SHADOWS_SOFT"); keywordReady = true; }
        if (pass == null) pass = new PinPass();
        if (hooked) return;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        Application.quitting += Unhook;
        hooked = true;
#endif
    }

    static void Unhook()
    {
        if (!hooked) return;
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        Application.quitting -= Unhook;
        hooked = false;
    }

    static void ReadArgs()
    {
        if (argsRead) return;
        argsRead = true;
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = Environment.GetCommandLineArgs();
        pinOffArg = Array.IndexOf(args, OffArgument) >= 0;
        titleOffArg = Array.IndexOf(args, "-titleLoadingOff") >= 0;
#endif
    }

    /// <summary>The switches: tools first, then the command line and the game's title-time loading switch.</summary>
    public static bool Allowed
    {
        get
        {
            if (PinForTools >= 0) return PinForTools > 0;
            if (pinOffArg) return false;
            var tools = FrontRooms3DGame.TitleLoadingForTools;
            if (tools == 0) return false;
            return tools > 0 || !titleOffArg;
        }
    }

    /// <summary>
    /// The game camera: a Game camera under a FrontRooms3DGame that is its BackdropCamera (FrontRoomsWarmPass asks too).
    /// Cameras outside a game are remembered as not ours (one hierarchy walk per camera for the session); per frame the cost
    /// is a reference compare.
    /// </summary>
    internal static bool IsGameCamera(Camera camera)
    {
        if (camera == null) return false;
        if (ReferenceEquals(camera, known)) return true;
        var id = camera.GetEntityId();
        if (rejected.Contains(id)) return false;
        var game = camera.GetComponentInParent<FrontRooms3DGame>();
        if (game == null) { rejected.Add(id); return false; }
        var backdrop = game.BackdropCamera;
        if (backdrop == null) return false;   // the game's Awake has not found its camera yet: ask again next render
        if (backdrop != camera) { rejected.Add(id); return false; }
        known = camera;
        knownData = null;
        return true;
    }

    static void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (!Application.isPlaying || camera == null || camera.cameraType != CameraType.Game) return;
        try
        {
            // The twin first: it is no game camera (IsGameCamera would remember it as rejected).
            var isTwin = Twin != null && ReferenceEquals(camera, Twin);
            if (!isTwin && !IsGameCamera(camera)) return;
            if (!Allowed)
            {
                if (isTwin)
                {
                    DropTwinLamp();
                    return;
                }
                if (lamp != null) DropLamp();
                Holding = false;
                if (!offAnnounced)
                {
                    offAnnounced = true;
                    Debug.Log("[FrontRooms] KEYWORDS - pin off (" + (PinForTools == 0 ? "PinForTools 0" : pinOffArg ? OffArgument
                        : FrontRooms3DGame.TitleLoadingForTools == 0 ? "TitleLoadingForTools 0" : "-titleLoadingOff") + "): the keywords follow the lights, as before");
                }
                return;
            }
            if (isTwin)
            {
                // The game camera's state stays its own (Holding, the announcement, the lamp check).
                if (!camera.TryGetComponent(out UniversalAdditionalCameraData twinData)) return;
                var twinRenderer = twinData.scriptableRenderer;
                if (twinRenderer == null) return;
                EnsureTwinLamp(camera);
                twinRenderer.EnqueuePass(pass);
                return;
            }
            if (knownData == null && !camera.TryGetComponent(out knownData)) return;
            var renderer = knownData.scriptableRenderer;
            if (renderer == null) return;
            EnsureLamp(camera);
            renderer.EnqueuePass(pass);
            Holding = true;
            if (!announced)
            {
                announced = true;
                Debug.Log("[FrontRooms] KEYWORDS - pin on for " + camera.name + " from frame " + Time.frameCount
                    + ": _LIGHT_COOKIES (black shadowless lamp, range " + lamp.range.ToString("0.00") + " m) and _SHADOWS_SOFT (keyword pass, no light, no shadow slice)");
            }
        }
        catch (Exception e)
        {
            Debug.LogException(e);
        }
    }

    // The keyword lamp under the camera: made once per camera (a scene reload makes a new camera, so a new lamp), kept
    // enabled and in range; colour 0, so whatever it touches gets exactly nothing from it.
    static void EnsureLamp(Camera camera)
    {
        if (lamp != null && lamp.transform.parent != camera.transform) DropLamp();
        if (lamp == null)
        {
            lamp = MakeLamp(camera.transform);
            lampChecks = 8;
        }
        KeepLamp(lamp, camera);
    }

    static void DropLamp()
    {
        if (lamp != null) UnityEngine.Object.Destroy(lamp.gameObject);
        lamp = null;
    }

    // The twin's keyword lamp: the game camera's values on a lamp of its own under the twin. A camera culls lights by their
    // object's layer, so the lamp stands on the twin's layer (the scratch layer, the only one its slices' mask holds) while
    // the twin's mask holds it, else on the lowest layer the mask holds (the twin's views use the game camera's mask).
    static void EnsureTwinLamp(Camera camera)
    {
        if (twinLamp != null && twinLamp.transform.parent != camera.transform) DropTwinLamp();
        if (twinLamp == null) twinLamp = MakeLamp(camera.transform);
        var mask = camera.cullingMask;
        var layer = camera.gameObject.layer;
        if ((mask & (1 << layer)) == 0)
            for (var i = 0; i < 32; i++)
                if ((mask & (1 << i)) != 0) { layer = i; break; }
        if (twinLamp.gameObject.layer != layer) twinLamp.gameObject.layer = layer;
        KeepLamp(twinLamp, camera);
    }

    static void DropTwinLamp()
    {
        if (twinLamp != null) UnityEngine.Object.Destroy(twinLamp.gameObject);
        twinLamp = null;
    }

    static Light MakeLamp(Transform parent)
    {
        var go = new GameObject(LampName);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = Vector3.zero;
        go.transform.localRotation = Quaternion.identity;
        var l = go.AddComponent<Light>();
        l.type = LightType.Spot;
        l.color = Color.black;
        l.intensity = 1f;
        l.spotAngle = 90f;
        l.innerSpotAngle = 60f;
        l.shadows = LightShadows.None;
        l.renderMode = LightRenderMode.ForcePixel;
        l.cookie = Cookie();
        return l;
    }

    // Kept enabled and in range (just past the camera's near plane); colour 0.
    static void KeepLamp(Light l, Camera camera)
    {
        var range = Mathf.Max(LampRange, camera.nearClipPlane * 2f);
        if (l.range != range) l.range = range;
        if (!l.enabled) l.enabled = true;
        if (l.color != Color.black) l.color = Color.black;
    }

    static Texture2D Cookie()
    {
        if (cookie != null) return cookie;
        cookie = new Texture2D(4, 4, TextureFormat.R8, false, true)
        {
            name = "FrontRooms keyword lamp cookie",
            wrapMode = TextureWrapMode.Clamp,
            filterMode = FilterMode.Bilinear,
            hideFlags = HideFlags.DontSave,
        };
        var px = new Color32[16];
        for (var i = 0; i < px.Length; i++) px[i] = new Color32(255, 255, 255, 255);
        cookie.SetPixels32(px);
        cookie.Apply(false, true);
        return cookie;
    }

    // The first frames after a lamp is made: say once whether URP counted it as a visible light (the cookie keyword needs it).
    static void CheckLamp(ContextContainer frameData)
    {
        lampChecks--;
        if (lamp == null) { lampChecks = 0; return; }
        var lights = frameData.Get<UniversalLightData>().visibleLights;
        for (var i = 0; i < lights.Length; i++)
        {
            if (lights[i].light != lamp) continue;
            lampChecks = 0;
            Debug.Log("[FrontRooms] KEYWORDS - pin lamp is a visible light (" + lights.Length + " visible): _LIGHT_COOKIES holds");
            return;
        }
        if (lampChecks == 0)
            Debug.LogWarning("[FrontRooms] KEYWORDS - pin lamp was not among the game camera's visible lights in 8 renders: _LIGHT_COOKIES will still follow the lights");
    }

    sealed class PinData { }

    sealed class PinPass : ScriptableRenderPass
    {
        public PinPass()
        {
            renderPassEvent = RenderPassEvent.AfterRenderingShadows;
            profilingSampler = new ProfilingSampler(PassName);
        }

        public override void RecordRenderGraph(RenderGraph renderGraph, ContextContainer frameData)
        {
            if (lampChecks > 0) CheckLamp(frameData);
            // URP strips every soft variant that has no shadow keyword (Editor/ShaderScriptableStripper.cs:1096-1106). Our
            // renderers keep URP's Strip Shadows Off Variants (on, UniversalRendererData.cs:394-395), so the empty-shadowmap
            // path keeps _MAIN_LIGHT_SHADOWS / _ADDITIONAL_LIGHT_SHADOWS on whenever the asset has shadows: the pinned soft
            // keyword always meets a shadow keyword. Without shadows at all (a device or an asset with none) no pin.
            var shadows = frameData.Get<UniversalShadowData>();
            if (!shadows.supportsMainLightShadows && !shadows.supportsAdditionalLightShadows) return;
            using (var builder = renderGraph.AddRasterRenderPass<PinData>(PassName, out var data, profilingSampler))
            {
                builder.AllowPassCulling(false);
                builder.AllowGlobalStateModification(true);
                builder.SetRenderFunc(static (PinData d, RasterGraphContext c) => c.cmd.SetKeyword(softShadows, true));
            }
        }
    }
}
