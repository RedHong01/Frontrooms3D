using System;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>How the air is drawn on a tier (FrontRoomsAir.AirForQuality / AirForTools hold these values as ints).</summary>
public enum FrontRoomsAirMethod
{
    /// <summary>No air: today's look (the exp2 fog stays).</summary>
    Off = 0,
    /// <summary>The cheap tier: closed-form single scattering per lamp, no march, no drift (phones, iPad by budget).</summary>
    Analytic = 1,
    /// <summary>The full look: a ray march of the lit, drifting medium at reduced resolution (desktop).</summary>
    March = 2,
}

/// <summary>
/// THE AIR (the Lighting line; research/light_design/30_air.md). A classmate found the game's light "dead", air with no
/// circulation; research and clone captures showed why: the air carried no light (the exp2 fog is one unlit colour and all but
/// absent indoors). Red saw TODAY and four options (images/vl530_air_options.jpg), found option B a little heavy and picked step 3
/// of its lighter ladder on 2026-12-04 19:4x (images/vl538_air_lighter.jpg; his words in 30_air.md 8): B at sigma 0.003.
///
/// What it draws, for the game camera only and only where walls stop its lamps: while the map's wall rows are on
/// (FrontRoomsMapWorld.WallRows.cs; the global _FR_WallRowsOn) for the map's lamps, and while the title stream's gate is on
/// (FrontRoomsStreamLight, D-T1 = A; _FR_StreamGateOn) for the stream rooms' lamps (Red 2026-12-05 08:13: the air in the title's
/// rooms too, 30_air.md 11.7), so the air never glows behind a wall:
///  - a participating medium (scattering sigma_s 0.003 /m, albedo 0.9) lit by every live map lamp with URP's own colour,
///    intensity, range and spot falloff (flicker, dimming and death follow the lamp), from the lamp's lens rectangle, stopped by
///    the lamp's wall row; phase 0.85 HG(0.6) + 0.15 HG(-0.15); the ambient in-scatter follows room tone per cell;
///    a slow 2-octave drift (contrast 0.45, 0.3 /m, wind 0.05, 0.015, 0.03 m/s);
///  - about 3000 dust motes, 2.5 mm, lit per lamp with HG 0.85, on every tier;
///  - after the transparents and before the raised phone and post (bloom, tone map and grade apply), at reduced resolution
///    with a depth-aware upsample; the exp2 fog is held at
///    density 0 while the camera renders with air (the medium replaces it; the fog keyword and its variants stay).
///
/// Tiers (Red, 2026-12-05 00:1x, his words in 30_air.md 11): March (B) is the full spec on every
/// platform; the game's default is March on desktop and Analytic (A) on iPhone, iPad and WebGL, and a quality preset or the
/// player's settings may raise any of them to March (AirForQuality and friends below; tools win through AirForTools). The
/// settings line (quality presets) picks each preset's method from the device timings. Motes on every tier.
/// The look round of the same night (Red: keep the fog as it is, add floating dust and its glints, the feel of option D; asked
/// which reading, he answered: build both and compare them on film): the exp2 fog may stay as it is (KeepFog), the lamps' own
/// dust shafts of option D may light up under the troffers (Dust: FrontRoomsDustShaft, the visual line's, driven here from the
/// live lamps), the motes may glint (Glint: a
/// share of them are flakes that catch a lamp as they tumble), and the lit haze itself may be off (AirForQuality 0) while the
/// motes and the dust stay. Option 1 = haze + fog kept + dust + glints; option 2 = the same without the haze. Red saw both on
/// film and picked option 1 (2026-12-05 00:2x, 30_air.md 11.5): the defaults below.
///
/// Code. Runs from a static hook (no scene object, no renderer asset entry): RenderPipelineManager.beginCameraRendering enqueues
/// one render graph pass (FrontRoomsAir.Pass.cs) on the camera's renderer; the pass reads URP's visible lights, keeps the map
/// lamps, builds per-cell lamp lists round the camera (FrontRoomsAir.Lamps.cs) and draws Hidden/FrontRooms/Air
/// (Resources/Lighting/FrontRoomsAir.shader). Fails closed: an exception skips the air for that frame and is logged once.
/// ASCII only.
/// </summary>
public static partial class FrontRoomsAir
{
    // ================================================================================================ the look (Red's pick)

    /// <summary>Scattering coefficient sigma_s (1/m) of the medium: half of option B's first density (Red, step 3).</summary>
    public const float Density = .003f;
    /// <summary>Single-scattering albedo: sigma_t = sigma_s / albedo.</summary>
    public const float Albedo = .9f;
    /// <summary>Drift: the density's contrast (lerp(1, 2 noise, amount)) and the noise's frequency (1/m).</summary>
    public const float NoiseAmount = .45f, NoiseScale = .3f;
    /// <summary>Drift of the density field and the motes (m/s).</summary>
    public static readonly Vector3 Wind = new Vector3(.05f, .015f, .03f);
    /// <summary>Phase: LobeMix x HG(G1) + (1 - LobeMix) x HG(G2).</summary>
    public const float G1 = .6f, G2 = -.15f, LobeMix = .85f;
    /// <summary>Scale on the ambient in-scatter (the veil), as approved (1).</summary>
    public const float AmbientScale = 1f;
    /// <summary>The air is integrated up to this distance (m).</summary>
    public const float MaxDistance = 40f;
    /// <summary>The analytic tier's lamp gain, so its level matches the march's (30_air.md 7: A at lamp 2).</summary>
    public const float AnalyticLampGain = 2f;
    /// <summary>Dust motes: count on every tier unless a preset says otherwise, world size (m), gain, phase g.</summary>
    public const int MoteCountDefault = 3000;
    public const float MoteSize = .0025f, MoteGain = 1f, MoteG = .85f;
    /// <summary>Motes: never drawn under this many pixels (energy kept), fade within / beyond (m), tile wrapped round the camera (m).</summary>
    public const float MoteMinPixels = 1.2f, MoteNearFade = .4f, MoteFarFade = 7f, MoteTile = 10f;
    /// <summary>Glinting motes: the share of motes that are flakes, the glint's gain over a mote's own scatter, its sharpness
    /// (Phong power: about 14 degrees across) and the flakes' tumble (rad/s, each flake 0.6-1.4 times it). A glint lasts about a
    /// tenth of a second on a 1-2 px mote: a sparkle, never a flash of any area.</summary>
    public const float GlintShare = .35f, GlintGain = 10f, GlintPower = 48f, GlintSpin = .9f;
    /// <summary>March defaults (desktop): steps and the haze target's scale of the camera target; analytic's scale.</summary>
    public const int MarchStepsDefault = 16;
    public const float MarchResolutionDefault = .35f, AnalyticResolutionDefault = .25f;

    // ================================================================================================ tiers and tools

    /// <summary>Tools (A/B captures): -1 the game's choice, else a FrontRoomsAirMethod (0 off, 1 analytic, 2 march). Wins over AirForQuality.</summary>
    public static int AirForTools = -1;
    /// <summary>A quality preset's say (the settings line): -1 the game's choice (PlatformDefault), else a FrontRoomsAirMethod.</summary>
    public static int AirForQuality = -1;
    /// <summary>A preset's march steps (4..64); -1 MarchStepsDefault.</summary>
    public static int MarchStepsForQuality = -1;
    /// <summary>A preset's haze target scale of the camera target (0.1..1); -1 the method's default.</summary>
    public static float ResolutionForQuality = -1f;
    /// <summary>A preset's mote count (0 none, at most 20000); -1 MoteCountDefault.</summary>
    public static int MotesForQuality = -1;
    /// <summary>Tools: a mote count that wins over MotesForQuality (-1: none given).</summary>
    public static int MotesForTools = -1;
    /// <summary>Option D's dust shafts under the troffers: tools / a preset, -1 the game's choice (DustDefault), 0 off, 1 on.</summary>
    public static int DustForTools = -1, DustForQuality = -1;
    /// <summary>Glinting motes: tools / a preset, -1 the game's choice (GlintDefault), 0 off, 1 on.</summary>
    public static int GlintForTools = -1, GlintForQuality = -1;
    /// <summary>The exp2 fog while the air draws: tools / a preset, -1 the game's choice (KeepFogDefault), 0 held at density 0
    /// (the medium replaces it), 1 kept as it is.</summary>
    public static int KeepFogForTools = -1, KeepFogForQuality = -1;
    /// <summary>The game's choices: Red's option 1 (2026-12-05 00:2x): the haze per the tiers above, the exp2 fog kept, option D's
    /// dust under the troffers, glinting motes.</summary>
    public const bool DustDefault = true, GlintDefault = true, KeepFogDefault = true;

    /// <summary>Whether option D's dust shafts light up under the troffers now.</summary>
    public static bool DustWanted => DustForTools >= 0 ? DustForTools > 0 : DustForQuality >= 0 ? DustForQuality > 0 : DustDefault;
    /// <summary>Whether a share of the motes glint.</summary>
    public static bool GlintWanted => GlintForTools >= 0 ? GlintForTools > 0 : GlintForQuality >= 0 ? GlintForQuality > 0 : GlintDefault;
    /// <summary>Whether the exp2 fog stays as it is while the air draws.</summary>
    public static bool KeepFog => KeepFogForTools >= 0 ? KeepFogForTools > 0 : KeepFogForQuality >= 0 ? KeepFogForQuality > 0 : KeepFogDefault;

    /// <summary>The game's choice where neither tools nor a preset say (Red 2026-12-05 00:1x): March on desktop, Analytic on
    /// iPhone, iPad and WebGL. The air still draws only where the map's wall rows are on (WebGL players need a preset that turns
    /// them on: FrontRoomsMapWorld.WallRowsForQuality).</summary>
    public static FrontRoomsAirMethod PlatformDefault
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return FrontRoomsAirMethod.Analytic;
#else
            return FrontRoomsHandheld.Active ? FrontRoomsAirMethod.Analytic : FrontRoomsAirMethod.March;
#endif
        }
    }

    /// <summary>The method wanted now: tools, else the preset, else the platform's default. The air draws only while the map's
    /// wall rows are on as well (see Running).</summary>
    public static FrontRoomsAirMethod MethodWanted
    {
        get
        {
            var v = AirForTools >= 0 ? AirForTools : AirForQuality >= 0 ? AirForQuality : (int)PlatformDefault;
            return v <= 0 ? FrontRoomsAirMethod.Off : v == 1 ? FrontRoomsAirMethod.Analytic : FrontRoomsAirMethod.March;
        }
    }

    /// <summary>March steps in effect.</summary>
    public static int MarchSteps => MarchStepsForQuality > 0 ? Mathf.Clamp(MarchStepsForQuality, 4, 64) : MarchStepsDefault;

    /// <summary>The haze target's scale of the camera target for a method.</summary>
    public static float ResolutionFor(FrontRoomsAirMethod method)
    {
        if (ResolutionForQuality > 0f) return Mathf.Clamp(ResolutionForQuality, .1f, 1f);
        return method == FrontRoomsAirMethod.Analytic ? AnalyticResolutionDefault : MarchResolutionDefault;
    }

    /// <summary>Mote count in effect.</summary>
    public static int MoteCount => MotesForTools >= 0 ? Mathf.Min(MotesForTools, 20000) : MotesForQuality >= 0 ? Mathf.Min(MotesForQuality, 20000) : MoteCountDefault;

    /// <summary>Tools: a camera rendering into a texture (a capture camera) that should get the air like the game camera.</summary>
    public static Camera ToolCamera;
    /// <summary>Tools: the drift clock in seconds for deterministic stills and films (-1: Time.time).</summary>
    public static float ToolTime = -1f;
    /// <summary>Tools: sigma_s for a density strip (-1: Density).</summary>
    public static float DensityForTools = -1f;

    /// <summary>True when the air drew for a camera in the last rendered frame.</summary>
    public static bool Running => Time.frameCount - lastDrawnFrame <= 1;

    /// <summary>Counters for tools and the log: frames drawn, cell-list rebuilds, lamps in the last upload, map lamps the last
    /// frame had to leave out (more than the lamp table holds), the last problem met (null: none).</summary>
    public static int FramesDrawn, CellRebuilds, LampsUploaded, LampsDropped;
    public static string LastProblem;

    // ================================================================================================ hook

    static readonly int RowsOnId = Shader.PropertyToID("_FR_WallRowsOn");
    static readonly int StreamGateOnId = Shader.PropertyToID("_FR_StreamGateOn");
    static bool hooked;
    static int lastDrawnFrame = -100;
    static Shader shader;
    static Material material;
    static AirPass pass;
    static bool shaderMissingLogged, shaderSearched;
    static string loggedProblem;

    // the exp2 fog held for the camera rendering with air
    static bool fogHeld;
    static Camera fogCamera;
    static float fogDensityHeld;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Unhook();
        ReleaseResources();
        AirForTools = -1;
        AirForQuality = -1;
        MarchStepsForQuality = -1;
        ResolutionForQuality = -1f;
        MotesForQuality = -1;
        MotesForTools = -1;
        DustForTools = -1;
        DustForQuality = -1;
        GlintForTools = -1;
        GlintForQuality = -1;
        KeepFogForTools = -1;
        KeepFogForQuality = -1;
        ToolCamera = null;
        ToolTime = -1f;
        DensityForTools = -1f;
        FramesDrawn = 0;
        CellRebuilds = 0;
        LampsUploaded = 0;
        LampsDropped = 0;
        LastProblem = null;
        loggedProblem = null;
        shaderMissingLogged = false;
        shaderSearched = false;
        lastDrawnFrame = -100;
        fogHeld = false;
        fogCamera = null;
        ResetLamps();
        ResetDust();
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Boot()
    {
        if (hooked) return;
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        RenderPipelineManager.endCameraRendering += OnEndCamera;
        Application.quitting += OnQuit;
        hooked = true;
    }

    static void Unhook()
    {
        if (!hooked) return;
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.endCameraRendering -= OnEndCamera;
        Application.quitting -= OnQuit;
        hooked = false;
    }

    static void OnQuit()
    {
        ReleaseFog();
        Unhook();
        ReleaseDust();
        ReleaseResources();
    }

    /// <summary>Tools: switch every dust shaft off now (a capture of another option in the same frame must not show them).</summary>
    public static void HideDustForTools() { HideDust(); }

    /// <summary>The game camera (a base Game camera drawing to the screen) or the tools' capture camera.</summary>
    static bool Eligible(Camera cam)
    {
        if (cam.cameraType != CameraType.Game) return false;
        if (cam.targetTexture != null && cam != ToolCamera) return false;
        if (!cam.TryGetComponent(out UniversalAdditionalCameraData data)) return false;
        return data.renderType == CameraRenderType.Base;
    }

    static void OnBeginCamera(ScriptableRenderContext context, Camera cam)
    {
        if (!Application.isPlaying || cam == null) return;
        try
        {
            if (!Eligible(cam)) return;
            var method = MethodWanted;
            var dust = DustWanted;
            if (method == FrontRoomsAirMethod.Off && MoteCount <= 0 && !dust) { HideDust(); return; }
            if (Shader.GetGlobalFloat(RowsOnId) < .5f && Shader.GetGlobalFloat(StreamGateOnId) < .5f) { HideDust(); return; }   // no wall test: no air
            if (!EnsureResources()) return;
            if (!cam.TryGetComponent(out UniversalAdditionalCameraData data)) return;
            var renderer = data.scriptableRenderer;
            if (renderer == null) return;
            if (method != FrontRoomsAirMethod.Off && !KeepFog) HoldFog(cam);
            if (dust) UpdateDust(); else HideDust();
            pass.Setup(material, method, cam);
            renderer.EnqueuePass(pass);
        }
        catch (Exception e)
        {
            Problem("camera hook", e);
        }
    }

    static void OnEndCamera(ScriptableRenderContext context, Camera cam)
    {
        if (fogHeld && cam == fogCamera) ReleaseFog();
    }

    // The medium replaces the exp2 fog for this camera: density 0 (not fog off, which would switch every fogged draw to other
    // variants than the warmed-up ones), given back when the camera ends. FrontRoomsLook sets the fog once at boot and
    // FrontRoomsZoneLook (pool zones) per render context, outside this camera's begin/end, so both find their own value back.
    static void HoldFog(Camera cam)
    {
        if (fogHeld) ReleaseFog();
        fogDensityHeld = RenderSettings.fogDensity;
        fogCamera = cam;
        fogHeld = true;
        RenderSettings.fogDensity = 0f;
    }

    static void ReleaseFog()
    {
        if (!fogHeld) return;
        RenderSettings.fogDensity = fogDensityHeld;
        fogHeld = false;
        fogCamera = null;
    }

    static bool EnsureResources()
    {
        if (material != null && pass != null) return true;
        if (shader == null && !shaderSearched)
        {
            shaderSearched = true;
            shader = Shader.Find("Hidden/FrontRooms/Air");
        }
        if (shader == null || !shader.isSupported)
        {
            if (!shaderMissingLogged)
            {
                shaderMissingLogged = true;
                LastProblem = shader == null ? "shader Hidden/FrontRooms/Air not found" : "shader Hidden/FrontRooms/Air not supported on this device";
                Debug.LogWarning("FrontRoomsAir: " + LastProblem + "; the air is off.");
            }
            return false;
        }
        if (material == null) material = new Material(shader) { name = "FrontRooms air", hideFlags = HideFlags.HideAndDontSave };
        if (pass == null) pass = new AirPass();
        return true;
    }

    static void ReleaseResources()
    {
        if (material != null)
        {
            if (Application.isPlaying) UnityEngine.Object.Destroy(material); else UnityEngine.Object.DestroyImmediate(material);
        }
        material = null;
        pass = null;
        shader = null;
        shaderSearched = false;
        ReleaseLampResources();
    }

    /// <summary>Records a problem; logs each different one once (the air is skipped for that frame, the game goes on).</summary>
    static void Problem(string where, Exception e)
    {
        LastProblem = where + ": " + e.GetType().Name + " " + e.Message;
        if (loggedProblem == LastProblem) return;
        loggedProblem = LastProblem;
        Debug.LogWarning("FrontRoomsAir: " + LastProblem + "\n" + e.StackTrace);
    }

    static void MarkDrawn()
    {
        lastDrawnFrame = Time.frameCount;
        FramesDrawn++;
    }

    /// <summary>One line for logs and harnesses.</summary>
    public static string Describe()
    {
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        return "air " + MethodWanted + (Running ? " running" : " idle") + ", rows " + (Shader.GetGlobalFloat(RowsOnId) > .5f ? "on" : "off")
            + ", stream gate " + (Shader.GetGlobalFloat(StreamGateOnId) > .5f ? "on (" + streamLamps.Count + " stream lamps)" : "off")
            + ", sigma " + (DensityForTools > 0f ? DensityForTools : Density).ToString("0.####", inv)
            + ", steps " + MarchSteps + ", res " + ResolutionFor(MethodWanted).ToString("0.##", inv) + ", motes " + MoteCount
            + (GlintWanted ? " glint" : "") + ", fog " + (KeepFog ? "kept" : "held") + ", dust " + (DustWanted ? DustShaftCount + " shafts" : "off")
            + ", lamps " + LampsUploaded + (LampsDropped > 0 ? " (dropped " + LampsDropped + ")" : "")
            + ", cell rebuilds " + CellRebuilds + ", frames " + FramesDrawn
            + (string.IsNullOrEmpty(LastProblem) ? "" : ", problem: " + LastProblem);
    }
}
