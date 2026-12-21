using System;
using System.Reflection;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

#if ENABLE_UPSCALER_FRAMEWORK
// Standalone (Windows, Mac, the Editor) compiles with URP 17.6's upscaler framework since 2026-12-20 (Red: "给我合并到主项目",
// for DLSS's SUPER RESOLUTION); iOS and WebGL compile without it. The framework marks UpscalingFilterSelection obsolete; this
// file maps it onto the framework's upscaler names (ReadFilter, WriteUpscaler), so the warnings say nothing new.
#pragma warning disable 618
#endif

/// <summary>
/// Render-quality presets and details (Settings › GRAPHICS), on every platform (Red, 2026-10-24: "我希望在游戏build里
/// （mac/iphone/ipad全平台）都有调整不同渲染质量预设/细节参数的选择"). Research, numbers and the preset ladder:
/// Documentation/research/interaction/settings/ (README §1, IA §3 and §7).
///
/// The shipped look is the reference: a value equal to the pipeline asset's own is never written, so the desktop at
/// ULTRA (its default) draws byte for byte as before. Writes go to the active URP asset at runtime and are undone when
/// play stops (the Editor keeps the asset file as it was). RESOLUTION AUTO gives every handheld screen the same
/// rendered-pixel budget, recomputed on every fold, unfold and rotation: the iPhone Duo's inner display (5.0 Mpx)
/// renders at 80 %, which brings it back to about the outer display's cost (probe v3, 2026-10-24).
///
/// iPhone and iPad draw with their own URP pair, FrontRooms_URP_Handheld (技术美术调研 20_ranked_changes §3.13, Red
/// 2026-11-04 "全部按推荐"): SSAO from depth after the opaques, so URP needs no depth prepass there; Medium samples; bloom
/// from a quarter of the resolution; STP instead of FSR 1 below 100 % once FrontRooms/Surface writes motion vectors.
/// It is the iPhone's quality level (Handheld, excluded on desktop and WebGL); the Editor's handheld preview switches to
/// it at boot and back when play stops. Writes for a handheld go to that asset only.
/// </summary>
public static class FrontRoomsQuality
{
    public enum Preset { Low, Medium, High, Ultra }

    const string Prefix = "FrontRooms.Quality.";
    /// <summary>Rendered megapixels a handheld screen gets under RESOLUTION AUTO (LOW: 2.0, else 3.2).</summary>
    const float AutoBudget = 3.2e6f, AutoBudgetLow = 2.0e6f;

    public static readonly int[] HandheldFrameRates = { 30, 60 };
    /// <summary>ProMotion displays (Red, 2026-10-24, D4 · B): 40 is a steady step on a 120 Hz panel (120 ÷ 3); 120 costs
    /// the most battery and heat, and iOS drops it in Low Power Mode or when hot. Needs Enable ProMotion Support.</summary>
    public static readonly int[] ProMotionFrameRates = { 30, 40, 60, 120 };
    /// <summary>Desktop FRAME RATE: 0 follows the display (vsync, as shipped), then caps; -1 is MAX (no cap, no vsync).</summary>
    public static readonly int[] DesktopFrameRates = { 0, 30, 60, 120, -1 };

    public static Preset CurrentPreset { get; private set; } = Preset.Ultra;
    /// <summary>0 AUTO, 1 FIXED.</summary>
    public static int Resolution { get; private set; }
    /// <summary>RENDER SCALE when FIXED: 50–100 in steps of 5.</summary>
    public static int RenderScalePercent { get; private set; } = 100;
    /// <summary>0 SHARP (FSR 1), 1 SOFT (bilinear).</summary>
    public static int Upscaling { get; private set; }
    /// <summary>Index into HandheldFrameRates or DesktopFrameRates.</summary>
    public static int FrameRate { get; private set; }
    /// <summary>0 OFF, 1 LOW (MSAA 2×), 2 HIGH (MSAA 4×).</summary>
    public static int AntiAliasing { get; private set; } = 2;
    /// <summary>0 LOW (SSAO at half resolution), 1 HIGH (full resolution, as shipped).</summary>
    public static int AmbientOcclusion { get; private set; } = 1;
    /// <summary>0 LOW, 1 MEDIUM, 2 HIGH (as shipped).</summary>
    public static int Shadows { get; private set; } = 2;
    /// <summary>0 LOW (no high-quality filtering), 1 HIGH (as shipped).</summary>
    public static int Bloom { get; private set; } = 1;
    /// <summary>VOLUMETRIC LIGHT, the Lighting line's air (FrontRoomsAir): 0 LOW (the analytic form, A), 1 HIGH (the march, B).</summary>
    public static int Air { get; private set; } = 1;
    /// <summary>0 FOLLOW iOS Low Power Mode (30 FPS and LOW while it is on), 1 IGNORE.</summary>
    public static int LowPower { get; private set; }
    /// <summary>VSYNC on a desktop player and in the Editor (Red, 2026-12-20 15:28: "目前从画质选项上来说，还需要增加超分辨率+垂直同步等
    /// 选项"): 1 ON, the quality level's vsync as shipped; 0 OFF. FRAME RATE's caps ride on it: ON holds a cap as a whole share
    /// of the display's refresh (vSyncCount 2 for 60 on a 120 Hz screen), OFF caps with targetFrameRate and may tear. A handheld
    /// (iOS always syncs) and WebGL (the browser paces the frames) have no row: there FRAME RATE keeps its VSYNC segment.
    /// Outside the presets, so QUALITY never reads CUSTOM for it; RESET GRAPHICS turns it back ON.</summary>
    public static int VSync { get; private set; } = 1;
    /// <summary>SUPER RESOLUTION (Red, same words: "超分辨率windows端点利用 Nvidia"; 16:42 "mac上则是metal的上采样"): 0 OFF, then
    /// 1 DLAA on Windows / NATIVE on a Mac (every pixel, smoothed), 2 QUALITY, 3 BALANCED, 4 PERFORMANCE: NVIDIA DLSS in a Windows
    /// player on an RTX card, Apple MetalFX on a Mac (SuperResolutionAvailable, SuperResolutionEngine); elsewhere the stored pick
    /// waits and nothing changes.
    /// Outside the presets; RESET GRAPHICS turns it OFF.</summary>
    public static int SuperResolution { get; private set; }

    /// <summary>The details differ from the last preset picked: QUALITY reads CUSTOM.</summary>
    public static bool IsCustom => !Matches(CurrentPreset);
    /// <summary>The render scale the game draws at now (AUTO resolved for this screen).</summary>
    public static float EffectiveRenderScale { get; private set; } = 1f;
    /// <summary>The frame rate the game is drawing at, smoothed (frames per unscaled second).</summary>
    public static float MeasuredFps { get; private set; } = 60f;
    /// <summary>The frame rate this platform aims for now (the display's on desktop vsync).</summary>
    public static int TargetFps { get; private set; } = 60;
    /// <summary>iOS Low Power Mode is on and FOLLOW holds the game at 30 FPS and LOW.</summary>
    public static bool LowPowerActive { get; private set; }
    /// <summary>SSAO's half-resolution switch could be reached (else AMBIENT OCCLUSION is hidden).</summary>
    public static bool AmbientOcclusionAvailable => SsaoDownsampleField() != null;
    /// <summary>UPSCALING SHARP means STP (temporal) here, not FSR 1: a handheld below 100 % under RESOLUTION AUTO, outside
    /// Low Power Mode, once FrontRooms/Surface writes motion vectors. Never on desktop.</summary>
    public static bool SharpIsTemporal { get; private set; }
    /// <summary>STP draws the picture now (SharpIsTemporal and SHARP picked); MSAA is off, since STP does not run with it.</summary>
    public static bool TemporalUpscaling { get; private set; }
    /// <summary>VSYNC is a row here: a desktop player or the Editor, not a handheld or WebGL.</summary>
    public static bool VSyncRow => !Handheld && !WebPlayer;
    /// <summary>A temporal upscaler can draw here, so SUPER RESOLUTION is a row: DLSS in a Windows player (compiled for the Windows
    /// target only) on a card whose driver offers DLSS (URP's own check, DLSSIUpscaler), or MetalFX on a Mac and in a Mac Editor
    /// whose GPU runs it (FrontRoomsMetalFX.Ready). False until the pipeline exists, on a handheld and in WebGL.</summary>
    public static bool SuperResolutionAvailable
    {
#if ENABLE_UPSCALER_FRAMEWORK
        get => !Handheld && FindDlss();
#else
        get => false;
#endif
    }
    /// <summary>DLSS draws the picture now (SUPER RESOLUTION picked and available): it sets the drawn size itself and smooths the
    /// edges, so RENDER RESOLUTION, RENDER SCALE, UPSCALING and ANTI-ALIASING step aside and MSAA is off.</summary>
    public static bool SuperResolutionDrawing { get; private set; }
    /// <summary>The engine behind SUPER RESOLUTION here, for the menu's words: "DLSS" (a Windows player on an NVIDIA RTX card),
    /// "MetalFX" (a Mac whose GPU runs Apple's temporal scaler) or "" where there is none.</summary>
    /// <summary>SUPER RESOLUTION is Apple MetalFX here (a Mac), so the menu names its modes NATIVE etc.</summary>
    public static bool SuperResolutionIsMetalFX => SuperResolutionEngine == "MetalFX";
    public static string SuperResolutionEngine
    {
        get
        {
#if ENABLE_UPSCALER_FRAMEWORK
            return !SuperResolutionAvailable ? string.Empty : srMetalFX ? "MetalFX" : "DLSS";
#else
            return string.Empty;
#endif
        }
    }
    // For the run log (技术美术's H1, 50_handheld.md; 遥测 reads them): what draws now, not the picks.
    /// <summary>FRAME RATE as picked, in frames per second (FrameRate is the index into FrameRates): 30, 40, 60 or 120 on a
    /// handheld; on a desktop 0 follows the display and -1 is MAX. The rate in effect is TargetFps (Low Power Mode holds 30).</summary>
    public static int FrameRateFps => FrameRates[Mathf.Clamp(FrameRate, 0, FrameRates.Length - 1)];
    /// <summary>The upscaling filter Apply wrote to the URP asset (Auto until the first Apply).</summary>
    public static UpscalingFilterSelection EffectiveUpscaling { get; private set; }
    /// <summary>The upscaler drawing the picture now, for logs (no allocation): "DLSS", "STP", "FSR" or "bilinear"; "none" at 100 %,
    /// where URP runs no scaling pass for Auto or bilinear (it runs DLSS, STP and FSR even at 100 %).</summary>
    public static string UpscalerName => SuperResolutionDrawing ? FilterNames[SrKeyFilter]
        : EffectiveUpscaling == UpscalingFilterSelection.STP || EffectiveUpscaling == UpscalingFilterSelection.FSR
        || EffectiveRenderScale < .999f ? FilterNames[(int)EffectiveUpscaling] : "none";
    /// <summary>MSAA samples of the game camera's targets as Apply wrote them (1 = off); 0 until the first Apply. The iOS
    /// drawable's own count is H8's (SingleSampleDrawable).</summary>
    public static int MsaaSamples { get; private set; }
    /// <summary>iOS Low Power Mode is on (the OS switch, polled on iPhone and iPad; false elsewhere), whether or not FOLLOW
    /// acts on it (LowPowerActive).</summary>
    public static bool LowPowerModeOn { get; private set; }
    /// <summary>CPU main-thread, CPU render-thread and GPU time per frame in ms, from Unity's FrameTimingManager, smoothed over
    /// about half a second like MeasuredFps. -1 when nothing is measured: on desktop and WebGL (the recorders start only on a
    /// handheld), before the first frames report, and GPU where the platform gives no GPU time.</summary>
    public static float CpuMainMs { get; private set; } = -1f;
    public static float CpuRenderMs { get; private set; } = -1f;
    public static float GpuMs { get; private set; } = -1f;

    public static event Action Changed;

    /// <summary>
    /// What the game camera's shader variants and Metal pipeline states depend on, among the settings: MSAA samples, HDR,
    /// the upscaling filter and whether the picture is scaled, the shadow cascades (desktop and WebGL only: a handheld has no
    /// shadowed directional light and keys none, H15), bloom's filtering and the air's method
    /// (VOLUMETRIC LIGHT: the air's shader draws a different pass for each). URP keys a
    /// pipeline by its target's sample count and colour format and by the keywords these switch, so a new key pays
    /// first-time pipeline work on its first frames. Metal keeps the states for the app session, so equal keys draw with
    /// states already made. Render scale, shadow map sizes, SSAO's resolution and the frame rate change only target sizes
    /// or timing and are left out. 0 until the first Apply.
    /// </summary>
    public static int PipelineKey { get; private set; }

    /// <summary>
    /// Raised each time PipelineKey changes, on the title and in play, once the new values are written: a preset,
    /// ANTI-ALIASING, SHADOWS (desktop and WebGL), BLOOM, VOLUMETRIC LIGHT, RESOLUTION or UPSCALING, HDR RENDER (the menu,
    /// or the game's H key),
    /// Low Power Mode, or a handheld fold or rotation that takes AUTO across 100 %. Not raised for the first key.
    /// 游戏视觉's FrontRoomsWarmPass runs again on it, since a preset change would otherwise bring the start door's hitch back
    /// once (技术美术's title loading, Documentation/research/tech_art/40_title_loading.md §4; Red, 2026-12-04 23:5x:
    /// "全部按推荐"). Stepping through the menu raises it at every step: the subscriber decides when a pass runs.
    /// </summary>
    public static event Action PipelineKeyChanged;

    static bool loaded;
    static bool Handheld => FrontRoomsHandheld.Active;

    /// <summary>iOS's Low Power Mode can be read here (iPhone and iPad; not Android).</summary>
    public static bool LowPowerSupported => Application.platform == RuntimePlatform.IPhonePlayer || (Application.isEditor && Handheld);

    public static Preset DefaultPreset => Handheld ? Preset.High : Preset.Ultra;

    /// <summary>VOLUMETRIC LIGHT for a preset on this device (Red, 2026-12-05 00:06, Lighting · 光照优化's chat, his words in
    /// research/light_design/30_air.md §11: "全部用B，但是iPhone和网页默认a" and any platform may be raised to B): HIGH, the march, at
    /// every desktop preset; iPhone, iPad and WebGL run LOW, the analytic form, unless raised, a handheld by ULTRA, every
    /// platform by the row. The iPad counts as mobile with the iPhone, as FrontRoomsAir.PlatformDefault has it.</summary>
    public static int AirFor(Preset p) => WebPlayer ? 0 : Handheld ? (p == Preset.Ultra ? 1 : 0) : 1;

    static bool WebPlayer => Application.platform == RuntimePlatform.WebGLPlayer;

    // ------------------------------------------------------------- state

    public static void Load()
    {
        loaded = true;
        if (!PlayerPrefs.HasKey(Prefix + "Preset"))
        {
            SetDetailsFrom(DefaultPreset);
            CurrentPreset = DefaultPreset;
        }
        else
        {
            CurrentPreset = (Preset)Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Preset"), 0, 3);
            SetDetailsFrom(CurrentPreset);
            Resolution = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Resolution", Resolution), 0, 1);
            RenderScalePercent = SnapScale(PlayerPrefs.GetInt(Prefix + "RenderScale", RenderScalePercent));
            Upscaling = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Upscaling", Upscaling), 0, 1);
            // Stored as frames per second, so a 40 or 120 saved on a ProMotion display lands on the nearest step elsewhere.
            if (PlayerPrefs.HasKey(Prefix + "FrameRateFps")) FrameRate = RateIndex(PlayerPrefs.GetInt(Prefix + "FrameRateFps"));
            AntiAliasing = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "AntiAliasing", AntiAliasing), 0, 2);
            AmbientOcclusion = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "AmbientOcclusion", AmbientOcclusion), 0, 1);
            Shadows = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Shadows", Shadows), 0, 2);
            Bloom = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Bloom", Bloom), 0, 1);
            Air = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "Air", Air), 0, 1);
        }
        LowPower = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "LowPower", 0), 0, 1);
        // A record from before the VSYNC row: FRAME RATE's caps and MAX ran without vsync, its VSYNC segment (stored 0) with it.
        VSync = PlayerPrefs.HasKey(Prefix + "VSync") ? Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "VSync"), 0, 1)
            : VSyncRow && PlayerPrefs.GetInt(Prefix + "FrameRateFps", 0) != 0 ? 0 : 1;
        SuperResolution = Mathf.Clamp(PlayerPrefs.GetInt(Prefix + "SuperResolution", 0), 0, DlssModes.Length);
        FrontRoomsQualityRunner.Ensure();
    }

    public static int[] FrameRates => Handheld ? (ProMotion ? ProMotionFrameRates : HandheldFrameRates) : DesktopFrameRates;

    /// <summary>A 120 Hz handheld display (iPhone Pro, iPhone Duo, iPad Pro); the Editor's handheld preview counts as one.</summary>
    public static bool ProMotion => Handheld && (Application.isEditor
        || (Application.platform == RuntimePlatform.IPhonePlayer && Screen.currentResolution.refreshRateRatio.value >= 119.0));

    static int RateIndex(int fps)
    {
        var rates = FrameRates;
        var best = 0;
        for (var i = 1; i < rates.Length; i++) if (Mathf.Abs(rates[i] - fps) < Mathf.Abs(rates[best] - fps)) best = i;
        return best;
    }

    /// <summary>Picks a preset: every detail takes its value.</summary>
    public static void PickPreset(Preset preset)
    {
        CurrentPreset = preset;
        SetDetailsFrom(preset);
        SaveAll();
    }

    /// <summary>Back to this device's default (RESET GRAPHICS), VSYNC ON and SUPER RESOLUTION OFF with it.</summary>
    public static void ResetToDefault()
    {
        VSync = 1;
        SuperResolution = 0;
        PickPreset(DefaultPreset);
    }

    public static void SetResolution(int value) { Resolution = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetRenderScale(int percent) { RenderScalePercent = SnapScale(percent); Resolution = 1; SaveAll(); }
    public static void SetUpscaling(int value) { Upscaling = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetFrameRate(int index) { FrameRate = Mathf.Clamp(index, 0, FrameRates.Length - 1); SaveAll(); }
    public static void SetAntiAliasing(int value) { AntiAliasing = Mathf.Clamp(value, 0, 2); SaveAll(); }
    public static void SetAmbientOcclusion(int value) { AmbientOcclusion = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetShadows(int value) { Shadows = Mathf.Clamp(value, 0, 2); SaveAll(); }
    public static void SetBloom(int value) { Bloom = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetAir(int value) { Air = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetLowPower(int value) { LowPower = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetVSync(int value) { VSync = Mathf.Clamp(value, 0, 1); SaveAll(); }
    public static void SetSuperResolution(int value) { SuperResolution = Mathf.Clamp(value, 0, DlssModes.Length); SaveAll(); }

    static void SetDetailsFrom(Preset p)
    {
        // ULTRA is the shipped look: full resolution everywhere. Below it a handheld renders AUTO; a desktop uses a
        // fixed share of its window (it has no pixel budget problem at ULTRA or HIGH).
        if (p == Preset.Ultra) { Resolution = Handheld ? 1 : 0; RenderScalePercent = 100; }
        else if (Handheld) { Resolution = 0; RenderScalePercent = 100; }
        else { Resolution = p == Preset.High ? 0 : 1; RenderScalePercent = p == Preset.Low ? 70 : p == Preset.Medium ? 85 : 100; }
        Upscaling = 0;
        FrameRate = Handheld ? RateIndex(p == Preset.Low ? 30 : 60) : 0;
        AntiAliasing = p == Preset.Low ? 0 : p == Preset.Medium ? 1 : 2;
        AmbientOcclusion = p == Preset.Low || p == Preset.Medium ? 0 : 1;
        Shadows = p == Preset.Low ? 0 : p == Preset.Medium ? 1 : 2;
        Bloom = p == Preset.Low || p == Preset.Medium ? 0 : 1;
        Air = AirFor(p);
    }

    static bool Matches(Preset p)
    {
        var resolution = Resolution; var scale = RenderScalePercent; var up = Upscaling; var fr = FrameRate;
        var aa = AntiAliasing; var ao = AmbientOcclusion; var sh = Shadows; var bl = Bloom; var air = Air;
        SetDetailsFrom(p);
        var same = resolution == Resolution && (Resolution == 0 || scale == RenderScalePercent) && up == Upscaling && fr == FrameRate
            && aa == AntiAliasing && ao == AmbientOcclusion && sh == Shadows && bl == Bloom && air == Air;
        Resolution = resolution; RenderScalePercent = scale; Upscaling = up; FrameRate = fr;
        AntiAliasing = aa; AmbientOcclusion = ao; Shadows = sh; Bloom = bl; Air = air;
        return same;
    }

    static int SnapScale(int percent) => Mathf.Clamp(Mathf.RoundToInt(percent / 5f) * 5, 50, 100);

    static void SaveAll()
    {
        PlayerPrefs.SetInt(Prefix + "Preset", (int)CurrentPreset);
        PlayerPrefs.SetInt(Prefix + "Resolution", Resolution);
        PlayerPrefs.SetInt(Prefix + "RenderScale", RenderScalePercent);
        PlayerPrefs.SetInt(Prefix + "Upscaling", Upscaling);
        PlayerPrefs.SetInt(Prefix + "FrameRateFps", FrameRates[Mathf.Clamp(FrameRate, 0, FrameRates.Length - 1)]);
        PlayerPrefs.SetInt(Prefix + "AntiAliasing", AntiAliasing);
        PlayerPrefs.SetInt(Prefix + "AmbientOcclusion", AmbientOcclusion);
        PlayerPrefs.SetInt(Prefix + "Shadows", Shadows);
        PlayerPrefs.SetInt(Prefix + "Bloom", Bloom);
        PlayerPrefs.SetInt(Prefix + "Air", Air);
        PlayerPrefs.SetInt(Prefix + "LowPower", LowPower);
        PlayerPrefs.SetInt(Prefix + "VSync", VSync);
        PlayerPrefs.SetInt(Prefix + "SuperResolution", SuperResolution);
        PlayerPrefs.Save();
        Apply();
        Changed?.Invoke();
    }

    // ------------------------------------------------------------- apply

    sealed class Originals
    {
        public UniversalRenderPipelineAsset Asset;
        public float RenderScale;
        public UpscalingFilterSelection Upscaling;
#if ENABLE_UPSCALER_FRAMEWORK
        /// <summary>The framework's own pick as the asset shipped it ("Bilinear" when the asset never had one), put back as it was.</summary>
        public string UpscalerName;
#endif
        public int Msaa, MainShadowRes, AddShadowRes, Cascades;
        public float ShadowDistance;
        public int VSync;
        public ScriptableRendererFeature Ssao;
        public bool SsaoDownsample;
        /// <summary>The asset carries STP (only the handheld one), so the build kept STP's compute shaders, and this
        /// device can run it.</summary>
        public bool StpBuilt;
    }

    static Originals orig;
    static GameObject bloomVolumeObject;
    static VolumeProfile bloomProfile;
    static UnityEngine.Rendering.Universal.Bloom bloomOverride;

    const string HandheldPipelineName = "FrontRooms_URP_Handheld";
    static RenderPipelineAsset bootPipeline;
    static bool pipelineSwapped;

#if UNITY_EDITOR
    /// <summary>Tools (游戏视觉 B 12-11, its STP check): the Editor's handheld preview draws as an iPad does. The Standalone target leaves
    /// the Handheld quality level out, so ChooseRenderer found no handheld asset and the preview upscaled with FSR 1; and STP waited
    /// for FrontRooms/Surface to have drawn once before it trusted the shader's MotionVectors pass. Set this from the harness's own
    /// SubsystemRegistration hook (or start the Editor with -frHandheldRenderer) and a forced handheld preview loads the handheld
    /// asset from Assets/Settings and lets STP run at once. Editor only: a build never sees it.</summary>
    public static bool HandheldRendererForTools;

    static bool HandheldRendererWanted
    {
        get
        {
            if (HandheldRendererForTools) return true;
            foreach (var arg in System.Environment.GetCommandLineArgs()) if (arg == "-frHandheldRenderer") return true;
            return false;
        }
    }
#endif

    /// <summary>Picks the handheld URP asset before the first scene loads. A device already boots on it (the iPhone's
    /// quality level); the Editor's handheld preview swaps it into the current level and RestoreRenderer swaps back.</summary>
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void ChooseRenderer()
    {
        if (!Handheld) return;
        StartFrameTimings();
        var current = QualitySettings.renderPipeline;
        if (current == null || current.name != HandheldPipelineName)
        {
            for (var i = 0; i < QualitySettings.count; i++)
            {
                var candidate = QualitySettings.GetRenderPipelineAssetAt(i);
                if (candidate == null || candidate.name != HandheldPipelineName) continue;
                bootPipeline = current;
                QualitySettings.renderPipeline = candidate;
                pipelineSwapped = true;
                Application.quitting -= RestoreRenderer;
                Application.quitting += RestoreRenderer;
                break;
            }
#if UNITY_EDITOR
            // No quality level carries it on this target (Standalone): the tools hook takes it from the project (游戏视觉 12-11).
            if (!pipelineSwapped && HandheldRendererWanted)
            {
                var asset = UnityEditor.AssetDatabase.LoadAssetAtPath<RenderPipelineAsset>("Assets/Settings/" + HandheldPipelineName + ".asset");
                if (asset != null)
                {
                    bootPipeline = current;
                    QualitySettings.renderPipeline = asset;
                    pipelineSwapped = true;
                    Application.quitting -= RestoreRenderer;
                    Application.quitting += RestoreRenderer;
                    Debug.Log("[FrontRooms] QUALITY - tools: the handheld renderer from Assets/Settings (this target has no Handheld quality level)");
                }
            }
#endif
        }
        // Its STP is there for the build only: until Apply runs, full resolution draws without an upscaling pass.
        var urp = Asset;
        if (urp == null || urp.name != HandheldPipelineName) return;
        if (orig == null || orig.Asset != urp) Capture(urp);
        if (ReadFilter(urp) == UpscalingFilterSelection.STP) WriteUpscaler(urp, UpscalingFilterSelection.Auto, false);
    }

    static void RestoreRenderer()
    {
        if (!pipelineSwapped) return;
        pipelineSwapped = false;
        QualitySettings.renderPipeline = bootPipeline;
    }

    // ------------------------------------------------------------- the screen's samples (技术美术's H8)

    // One sample on an iPhone or iPad screen (research/tech_art/50_handheld.md §3 H8 and §4; Red, 2026-12-10: "全部按推荐").
    // URP asks for the asset's MSAA on the screen each time it makes its pipeline (UniversalRenderPipeline.cs:370-377), from the
    // asset's count at that moment (4 on a QUALITY or ULTRA launch); FrontRoomsQuality's later writes never reach the screen.
    // The game camera draws through its intermediates (HDR and post) and only copies its resolved picture there, so those
    // samples are memory and stores for nothing (about 45-92 MB, ESTIMATE). The intermediates keep the asset's MSAA, so
    // ANTI-ALIASING is untouched. Not through the asset's m_MSAA: Sync would copy the desktop's 4 back and orig.Msaa would read 1.
    // iOS players only: the Editor's Game view has one sample already (UniversalRenderer.cs:792-796), and desktop, WebGL and
    // Android compile none of it. The overlay UI is drawn into the screen after the copy, so a UI shape whose edge is its quad's
    // own loses the 4x smoothing it had: 交互设计 feathered those strokes first (技术美术 12-11, option a), so nothing shows.

    /// <summary>Tools and 技术美术's H2 A/B (50_handheld.md §6): the iOS screen's samples, 1 (H8); 4 gives the screen a QUALITY
    /// launch had before H8. Takes effect at the next Apply (and the runner's next 2 s poll).</summary>
    public static int ScreenSamplesForTools = 1;

#if UNITY_IOS && !UNITY_EDITOR
    static float screenAskedAt = -10f;
    static bool screenBackLogged;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookScreenSamples()
    {
        RenderPipelineManager.activeRenderPipelineCreated -= OnPipelineCreated;
        RenderPipelineManager.activeRenderPipelineCreated += OnPipelineCreated;
        if (RenderPipelineManager.currentPipeline != null) OnPipelineCreated();
    }

    // Raised right after a pipeline is made, so after URP's constructor asked for the asset's samples and before that
    // pipeline draws a frame.
    static void OnPipelineCreated()
    {
        var urp = Asset;
        if (!Handheld || urp == null || urp.name != HandheldPipelineName) return;
        var want = Mathf.Clamp(ScreenSamplesForTools, 1, 8);
        Debug.Log("[FrontRooms] QUALITY - screen MSAA " + Mathf.Max(1, Screen.currentBackbufferMSAASamples) + " -> " + want
            + " (H8); intermediates MSAA " + urp.msaaSampleCount);
        screenAskedAt = Time.realtimeSinceStartup;
        Screen.SetMSAASamples(want);
    }
#endif

    /// <summary>Keeps an iOS screen at ScreenSamplesForTools (1, H8): asks again when a surface rebuilt on a rotation, a fold or
    /// a resume, or a pipeline made outside the event, came back with another count. Apply and the runner call it; in the
    /// Editor, on desktop, WebGL and Android it does nothing.</summary>
    internal static void ApplyScreenSamples()
    {
#if UNITY_IOS && !UNITY_EDITOR
        var urp = Asset;
        if (!Handheld || urp == null || urp.name != HandheldPipelineName || RenderPipelineManager.currentPipeline == null) return;
        var want = Mathf.Clamp(ScreenSamplesForTools, 1, 8);
        var now = Mathf.Max(1, Screen.currentBackbufferMSAASamples);
        if (now == want) return;
        // A request from under a second ago may not have reached the screen yet; later than that, the screen came back.
        if (want == 1 && !screenBackLogged && Time.realtimeSinceStartup - screenAskedAt > 1f)
        {
            screenBackLogged = true;
            Debug.Log("[FrontRooms] QUALITY - screen MSAA back at " + now + ", asking for 1 again (H8)");
        }
        screenAskedAt = Time.realtimeSinceStartup;
        Screen.SetMSAASamples(want);
#endif
    }

    static UniversalRenderPipelineAsset Asset => GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;

    // SHADOWS HIGH on a desktop: a 8192 atlas holds 64 lamps at tier High (1024), so a room with 17-23 shadowed lamps keeps every
    // shadow at full size instead of URP halving them all to make 4096 fit (游戏视觉, 2026-10-31; about 128 MB at 16-bit). Handhelds
    // and WebGL keep the asset's 4096: the memory is the desktop reference's, not theirs.
    static int HighAdditionalShadowAtlas => Handheld || Application.platform == RuntimePlatform.WebGLPlayer ? orig.AddShadowRes : Mathf.Max(8192, orig.AddShadowRes);

    // SHADOWS LOW and Low Power Mode keep MEDIUM's lamp atlas (Lighting, 2026-12-04, research/light_design/20_light_leaks.md W6).
    // At 1024 a room's shadowed lamps get 128-256 px slices, and URP's bias grows with the texel and the soft kernel
    // (ShadowUtils.GetShadowBias) until it passes the 0.16 m walls: lines of light along wall bases. LOW still saves its
    // shorter distance, its one cascade (desktop and WebGL; a handheld keeps the asset's cascades, H15) and the smaller
    // main-light map.
    const int LeastAdditionalShadowAtlas = 2048;

    /// <summary>Additional-light shadow slices URP draws per camera on this device (Lighting, 2026-12-04, 20_light_leaks.md
    /// W5): URP 17.6 keeps light data in uniform buffers (RenderingUtils.useStructuredBuffer is false), so the slices stop at
    /// its visible-light cap: 128 on iPhone and iPad (Packages/com.unity.render-pipelines.universal-config, embedded 2026-12-11;
    /// 32 before), 32 on WebGL2 and Android (16 on GLES 3.0), 256 on desktop. A spot lamp takes one slice, a
    /// point light six. Past the cap URP drops the farthest soft shadows at once, with no fade, and those lamps light through
    /// walls until the view changes.</summary>
    public static int ShadowSliceCap => UniversalRenderPipeline.maxVisibleAdditionalLights;

    // How many map lamps cast at once is the map's (关卡设计's M2 tick, agreed 2026-12-04): FrontRoomsMapWorld.ShadowLampsDesktop
    // and ShadowLampsHandheld, N + 4 while fades run; WebGL keeps its hash. On a handheld the presets set it through
    // ShadowLampsForQuality since D1's wall rows (12-04) stop the leaks the full count hid (技术美术's H30, Red's decision E,
    // 2026-12-10 "全部按推荐"; research/tech_art/50_handheld.md §3, §5.1): by the effective SHADOWS, LOW 2 (BATTERY and Low
    // Power Mode), MEDIUM 4 (BALANCED), HIGH 8 (QUALITY, ULTRA), so a CUSTOM sheet follows its SHADOWS row. The desktop and
    // WebGL leave it at -1 and keep the map's own count.
    static int HandheldShadowLamps(int shadows) => shadows == 0 ? 2 : shadows == 1 ? 4 : 8;

    /// <summary>Applies the effective settings (call after Load, and whenever the screen or Low Power Mode changes).</summary>
    public static void Apply()
    {
        if (!Application.isPlaying) return;
        if (!loaded) Load();
        var urp = Asset;
        if (urp == null) return;
        if (orig == null || orig.Asset != urp) Capture(urp);
        // FOLLOW + Low Power Mode on: 30 FPS and LOW, without touching what the player picked.
        var useLow = LowPowerActive;
        var aa = useLow ? 0 : AntiAliasing;
        var ao = useLow ? 0 : AmbientOcclusion;
        var sh = useLow ? 0 : Shadows;
        var bl = useLow ? 0 : Bloom;
        var air = useLow ? 0 : Air;

        // SUPER RESOLUTION: DLSS picks the drawn size from its mode, so the asset's own scale stays at 100 % under it and the
        // filter below is the one full resolution has (no spatial pass); EffectiveRenderScale reports DLSS's share for the logs.
        SuperResolutionDrawing = SuperResolution > 0 && !useLow && SuperResolutionAvailable && SetDlssMode(SuperResolution);
        var spatialScale = SuperResolutionDrawing ? 1f : ResolveScale(useLow);
        EffectiveRenderScale = SuperResolutionDrawing ? DlssShare() : spatialScale;
        Write(urp.renderScale, spatialScale, v => urp.renderScale = v);
        // URP runs STP (and FSR) even at 100 %, so the handheld asset's STP becomes Auto there: full resolution keeps MSAA.
        SharpIsTemporal = Handheld && !useLow && Resolution == 0 && spatialScale < .999f && orig.StpBuilt && MotionVectorsKnown();
        TemporalUpscaling = SharpIsTemporal && Upscaling == 0;
        var filter = TemporalUpscaling ? UpscalingFilterSelection.STP
            : spatialScale < .999f ? (Upscaling == 0 ? UpscalingFilterSelection.FSR : UpscalingFilterSelection.Linear)
            : orig.Upscaling == UpscalingFilterSelection.STP ? UpscalingFilterSelection.Auto : orig.Upscaling;
        WriteUpscaler(urp, filter, SuperResolutionDrawing);
        EffectiveUpscaling = filter;

        // DLSS, like STP, smooths the edges from its own jittered frames and does not run with MSAA.
        var msaa = TemporalUpscaling || SuperResolutionDrawing || aa == 0 ? 1 : aa == 1 ? 2 : orig.Msaa;
        if (urp.msaaSampleCount != msaa) urp.msaaSampleCount = msaa;
        MsaaSamples = msaa;
        // That count is the intermediates' only; an iOS screen stays at one sample (H8), also after a rotation or a fold.
        ApplyScreenSamples();

        var distance = sh == 0 ? 25f : orig.ShadowDistance;
        // A handheld keeps the asset's cascades at every SHADOWS level (技术美术's H15, 50_handheld.md; P10, L10): no directional
        // light casts there (the fill's shadows are None), so URP takes its empty main-light path and the flip drew nothing
        // differently; it only moved PipelineKey and cost a re-warm. Desktop and WebGL keep LOW's one cascade.
        var cascades = sh == 0 && !Handheld ? 1 : orig.Cascades;
        var mainRes = sh == 0 ? Mathf.Min(1024, orig.MainShadowRes) : orig.MainShadowRes;
        var addRes = sh == 2 ? HighAdditionalShadowAtlas : Mathf.Min(LeastAdditionalShadowAtlas, orig.AddShadowRes);
        Write(urp.shadowDistance, distance, v => urp.shadowDistance = v);
        if (urp.shadowCascadeCount != cascades) urp.shadowCascadeCount = cascades;
        if (urp.mainLightShadowmapResolution != mainRes) urp.mainLightShadowmapResolution = mainRes;
        if (urp.additionalLightsShadowmapResolution != addRes) urp.additionalLightsShadowmapResolution = addRes;
        FrontRoomsMapWorld.ShadowLampsForQuality = Handheld && !WebPlayer ? HandheldShadowLamps(sh) : -1;

        SetSsaoDownsample(ao == 0 ? true : orig.SsaoDownsample);
        SetBloomOverride(bl == 0, Handheld);
        ApplyFrameRate(useLow);

        // VOLUMETRIC LIGHT. The air draws only where the map's wall rows are on, and WebGL players keep them off by default, so
        // a WebGL player turns them on for it (Lighting · 光照优化, 2026-12-05 00:3x: the rows run on the main thread there within
        // WallRowBudgetMs; FrontRooms/Surface keeps them compiled out, and room tone and the scene's fill stay as they are).
        FrontRoomsAir.AirForQuality = (int)(air == 1 ? FrontRoomsAirMethod.March : FrontRoomsAirMethod.Analytic);
        if (WebPlayer) FrontRoomsMapWorld.WallRowsForQuality = 1;

        appliedKey = (msaa & 15) | ((SuperResolutionDrawing ? SrKeyFilter : (int)filter) & 15) << 4 | (EffectiveRenderScale < .999f ? 1 << 8 : 0)
            | (Handheld ? 0 : (cascades & 7) << 9) | (bl == 0 ? 1 << 12 : 0) | (air == 1 ? 1 << 13 : 0);
        keyApplied = true;
        NotePipelineKey();
    }

    // PipelineKey's bits: what Apply writes (MSAA 0-3, upscaling filter 4-7 (DLSS 5 and MetalFX 6, after the enum's STP 4), scaled 8,
    // cascades 9-11 on desktop and WebGL only (0 on a handheld, which has no shadowed directional light: H15), bloom LOW 12,
    // air march 13) and HDR (15), the game camera's own switch (FrontRooms3DGame.ApplyHdrMode). DLSS's mode changes only the
    // drawn size, so it is left out like RENDER SCALE.
    const int HdrKeyBit = 1 << 15;
    const int DlssKeyFilter = 5, MetalFXKeyFilter = 6;
    static readonly string[] FilterNames = { "auto", "bilinear", "point", "FSR", "STP", "DLSS", "MetalFX" };

    // The temporal upscaler drawing SUPER RESOLUTION, as PipelineKey's filter value and its name in logs.
    static int SrKeyFilter
    {
        get
        {
#if ENABLE_UPSCALER_FRAMEWORK
            return srMetalFX ? MetalFXKeyFilter : DlssKeyFilter;
#else
            return DlssKeyFilter;
#endif
        }
    }
    static int appliedKey;
    static bool keyApplied, keyKnown;

    /// <summary>Recomputes PipelineKey and raises PipelineKeyChanged when it moved. Apply calls it; so does the runner
    /// every frame, because HDR changes outside this class (the menu's row and the game's H key both call
    /// FrontRooms3DGame.ApplyHdrMode).</summary>
    internal static void NotePipelineKey()
    {
        if (!keyApplied) return;
        var hdr = FrontRoomsSettingsMenu.HdrGet;
        var key = appliedKey | (hdr != null && hdr() ? HdrKeyBit : 0);
        if (keyKnown && key == PipelineKey) return;
        var was = PipelineKey;
        var moved = keyKnown;
        PipelineKey = key;
        keyKnown = true;
        if (!moved) return;
        Debug.Log("[FrontRooms] QUALITY - pipeline key " + DescribePipelineKey(was) + " -> " + DescribePipelineKey(key));
        PipelineKeyChanged?.Invoke();
    }

    /// <summary>A pipeline key in words, for log lines: "MSAA 4, HDR, auto, 4 cascades, bloom high, air march".</summary>
    public static string DescribePipelineKey(int key)
    {
        var filter = key >> 4 & 15;
        return "MSAA " + (key & 15) + ((key & HdrKeyBit) != 0 ? ", HDR, " : ", SDR, ")
            + (filter < FilterNames.Length ? FilterNames[filter] : filter.ToString()) + ((key & 1 << 8) != 0 ? " scaled, " : ", ")
            + ((key >> 9 & 7) == 0 ? "cascades not keyed" : (key >> 9 & 7) + " cascades") + ", bloom " + ((key & 1 << 12) != 0 ? "low" : "high")
            + ((key & 1 << 13) != 0 ? ", air march" : ", air analytic");
    }

    static float ResolveScale(bool useLow) => ResolveScale(useLow, Resolution);

    static float ResolveScale(bool useLow, int resolution)
    {
        // The drawable in pixels (on a device the screen; under a harness the profile it forces).
        var pixels = FrontRoomsHandheld.ScreenPixels;
        var px = Mathf.Max(1f, pixels.x * pixels.y);
        if (Handheld)
        {
            if (resolution == 1 && !useLow) return RenderScalePercent / 100f;
            // Heat's 2.0 Mpx step comes with H28's AUTO frame rate (FrontRoomsCadence, dark until switched on).
            var budget = useLow || FrontRoomsCadence.HeatBudget || CurrentPreset == Preset.Low && !IsCustom ? AutoBudgetLow : AutoBudget;
            // Quantised to 5 % so a small resize does not reallocate every target: the Duo's inner panel (5.0 Mpx)
            // renders at 80 %, an iPad 11" at 90 %, the outer display and phones at 100 %.
            return Mathf.Clamp(Mathf.Round(Mathf.Sqrt(budget / px) * 20f) / 20f, .5f, 1f);
        }
        return resolution == 1 ? RenderScalePercent / 100f : orig != null ? orig.RenderScale : 1f;
    }

    // RESOLUTION's and RENDER SCALE's notes are the pixels drawn, on every platform (display group 12-11, research/display_group.md):
    // the output (the window, or the handheld's screen) times the scale, rounded, "2560×1600" without spaces so it fits a cell.
    // One note each, under the current choice: two 9-character notes overlapped under the touch sheet's AUTO and FIXED (59 pt
    // notes on centres 55.5 pt apart) and touched on the desktop in shorter languages (12-11 review). A sheet asks for its rows
    // every frame, so the strings are made only when the screen, the scale, the choice or the stop moved.
    static readonly string[] resolutionNotes = { string.Empty, string.Empty };
    static Vector2 resolutionNotesScreen;
    static float resolutionNotesScale = -1f;
    static int resolutionNotesFor = -1;
    static string[] scaleNotes = new string[0];
    static Vector2 scaleNotesScreen;
    static int scaleNotesStop = -1;

    /// <summary>RESOLUTION's notes: one, under the current choice, the pixels the game draws now (AUTO's; FIXED's at RENDER
    /// SCALE; Low Power Mode's while FOLLOW holds it), "" under the other.</summary>
    public static string[] ResolutionPixelNotes
    {
        get
        {
            var screen = FrontRoomsHandheld.ScreenPixels;
            var scale = ResolveScale(LowPowerActive, Resolution);
            if (screen == resolutionNotesScreen && Mathf.Approximately(scale, resolutionNotesScale) && Resolution == resolutionNotesFor) return resolutionNotes;
            resolutionNotesScreen = screen;
            resolutionNotesScale = scale;
            resolutionNotesFor = Resolution;
            for (var i = 0; i < resolutionNotes.Length; i++) resolutionNotes[i] = i == Resolution ? DrawnPixels(screen, scale) : string.Empty;
            return resolutionNotes;
        }
    }

    /// <summary>RENDER SCALE's notes: one, the pixels drawn at the current stop (<paramref name="index"/>), "" under the others.</summary>
    public static string[] ScalePixelNotes(int[] stops, int index)
    {
        var screen = FrontRoomsHandheld.ScreenPixels;
        if (scaleNotes.Length != stops.Length) { scaleNotes = new string[stops.Length]; scaleNotesStop = -1; }
        if (index == scaleNotesStop && screen == scaleNotesScreen) return scaleNotes;
        scaleNotesStop = index;
        scaleNotesScreen = screen;
        for (var i = 0; i < stops.Length; i++) scaleNotes[i] = i == index ? DrawnPixels(screen, stops[i] / 100f) : string.Empty;
        return scaleNotes;
    }

    static string DrawnPixels(Vector2 screen, float scale) => Mathf.RoundToInt(screen.x * scale) + "×" + Mathf.RoundToInt(screen.y * scale);

    static void ApplyFrameRate(bool useLow)
    {
        if (Handheld)
        {
            var rates = FrameRates;
            // H28: AUTO's rung only while FrontRoomsCadence runs and FRAME RATE reads AUTO (dark: the player's rate as before);
            // Low Power Mode FOLLOW keeps its 30 ahead of it.
            var fps = useLow ? 30 : FrontRoomsCadence.Govern(rates[Mathf.Clamp(FrameRate, 0, rates.Length - 1)]);
            if (Application.targetFrameRate != fps) Application.targetFrameRate = fps;
            TargetFps = fps;
            return;
        }
        var cap = DesktopFrameRates[Mathf.Clamp(FrameRate, 0, DesktopFrameRates.Length - 1)];
        var refresh = RefreshHz;
        if (!VSyncRow)
        {
            // WebGL as before the VSYNC row: FRAME RATE's first segment is the quality level's vsync, a cap or MAX turns it off.
            if (cap == 0)
            {
                // As shipped: the quality level's vsync and the game's 60.
                if (QualitySettings.vSyncCount != orig.VSync) QualitySettings.vSyncCount = orig.VSync;
                if (Application.targetFrameRate != 60) Application.targetFrameRate = 60;
                TargetFps = orig.VSync > 0 ? refresh / orig.VSync : 60;
            }
            else
            {
                if (QualitySettings.vSyncCount != 0) QualitySettings.vSyncCount = 0;
                if (Application.targetFrameRate != cap) Application.targetFrameRate = cap;
                TargetFps = cap > 0 ? cap : Mathf.Max(60, refresh);
            }
            return;
        }
        if (VSync == 1)
        {
            // VSYNC ON. DISPLAY and MAX: the quality level's vsync as shipped (1 at Ultra, the level a desktop boots), at least 1.
            // A cap: the whole share of the refresh nearest to it (Unity drops targetFrameRate while vsync runs on a desktop),
            // so 60 on a 120 Hz screen syncs every second refresh, 30 on a 60 Hz one too, 120 on a 60 Hz one stays at 60.
            var every = cap > 0 ? Mathf.Clamp(Mathf.RoundToInt((float)refresh / cap), 1, 4) : Mathf.Max(1, orig.VSync);
            if (QualitySettings.vSyncCount != every) QualitySettings.vSyncCount = every;
            if (Application.targetFrameRate != 60) Application.targetFrameRate = 60;
            TargetFps = refresh / every;
        }
        else
        {
            // VSYNC OFF: frames go out as soon as they are drawn (they may tear). DISPLAY caps at the refresh, MAX does not cap.
            var fps = cap == 0 ? refresh : cap;
            if (QualitySettings.vSyncCount != 0) QualitySettings.vSyncCount = 0;
            if (Application.targetFrameRate != fps) Application.targetFrameRate = fps;
            TargetFps = fps > 0 ? fps : Mathf.Max(60, refresh);
        }
    }

    /// <summary>The display's refresh in whole hertz (59.94 reads 60), at least 30.</summary>
    static int RefreshHz => Mathf.Max(30, Mathf.RoundToInt((float)Screen.currentResolution.refreshRateRatio.value));

    static int refreshNoteHz = -1;
    static string refreshNote = string.Empty;

    /// <summary>FRAME RATE DISPLAY's note on a desktop with the VSYNC row: the refresh it follows, "120 HZ" (digits, untranslated).</summary>
    public static string RefreshNote
    {
        get
        {
            var hz = RefreshHz;
            if (hz != refreshNoteHz) { refreshNoteHz = hz; refreshNote = hz + " HZ"; }
            return refreshNote;
        }
    }

    static void Write(float current, float value, Action<float> set)
    {
        if (Mathf.Abs(current - value) > .0005f) set(value);
    }

    static void Capture(UniversalRenderPipelineAsset urp)
    {
        orig = new Originals
        {
            Asset = urp,
            RenderScale = urp.renderScale,
            Upscaling = ReadFilter(urp),
#if ENABLE_UPSCALER_FRAMEWORK
            UpscalerName = urp.upscalerName,
#endif
            Msaa = urp.msaaSampleCount,
            ShadowDistance = urp.shadowDistance,
            Cascades = urp.shadowCascadeCount,
            MainShadowRes = urp.mainLightShadowmapResolution,
            AddShadowRes = urp.additionalLightsShadowmapResolution,
            VSync = QualitySettings.vSyncCount,
        };
        foreach (var data in urp.rendererDataList)
        {
            if (data == null) continue;
            foreach (var f in data.rendererFeatures) if (f is ScreenSpaceAmbientOcclusion) { orig.Ssao = f; break; }
            if (orig.Ssao != null) break;
        }
        orig.SsaoDownsample = GetSsaoDownsample();
        orig.StpBuilt = orig.Upscaling == UpscalingFilterSelection.STP && STP.IsSupported();
        Application.quitting -= Restore;
        Application.quitting += Restore;
    }

    /// <summary>Puts the asset back as it shipped (play stops in the Editor; harmless in a player).</summary>
    static void Restore()
    {
        if (orig == null || orig.Asset == null) return;
        var urp = orig.Asset;
        urp.renderScale = orig.RenderScale;
        urp.upscalingFilter = orig.Upscaling;
#if ENABLE_UPSCALER_FRAMEWORK
        SetUpscalerName(urp, orig.UpscalerName);
#endif
        urp.msaaSampleCount = orig.Msaa;
        urp.shadowDistance = orig.ShadowDistance;
        urp.shadowCascadeCount = orig.Cascades;
        urp.mainLightShadowmapResolution = orig.MainShadowRes;
        urp.additionalLightsShadowmapResolution = orig.AddShadowRes;
        SetSsaoDownsample(orig.SsaoDownsample);
        QualitySettings.vSyncCount = orig.VSync;
        SuperResolutionDrawing = false;
        orig = null;
        keyApplied = keyKnown = false;
        PipelineKey = 0;
    }

    // SSAO's settings class is internal (URP 17.3): its half-resolution switch is reached by reflection. Only the
    // render-target size changes, so no shader variant is involved (turning SSAO off would ask for a stripped one).
    static FieldInfo settingsField, downsampleField;

    static FieldInfo SsaoDownsampleField()
    {
        if (downsampleField != null) return downsampleField;
        try
        {
            settingsField = typeof(ScreenSpaceAmbientOcclusion).GetField("m_Settings", BindingFlags.Instance | BindingFlags.NonPublic);
            downsampleField = settingsField?.FieldType.GetField("Downsample", BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public);
        }
        catch (Exception) { downsampleField = null; }
        return downsampleField;
    }

    static bool GetSsaoDownsample()
    {
        if (orig?.Ssao == null || SsaoDownsampleField() == null) return false;
        var s = settingsField.GetValue(orig.Ssao);
        return s != null && (bool)downsampleField.GetValue(s);
    }

    static void SetSsaoDownsample(bool on)
    {
        if (orig?.Ssao == null || SsaoDownsampleField() == null) return;
        var s = settingsField.GetValue(orig.Ssao);
        if (s == null || (bool)downsampleField.GetValue(s) == on) return;
        downsampleField.SetValue(s, on);
    }

    static Shader surfaceShader;
    static bool surfaceMotionVectors;

    // Motion vectors come from the surface shader's MotionVectors pass (游戏视觉's, in main since 2026-11-04 22:4x); without
    // it STP would smear every moving door and prop, so FSR 1 stays. Until a shader has drawn once Unity reports one pass and
    // no tags (游戏视觉's probe, 21:47), so a false answer is asked again (RecheckMotionVectors) and a true one is kept.
    static bool SurfaceWritesMotionVectors()
    {
        if (surfaceMotionVectors) return true;
        if (surfaceShader == null) surfaceShader = Shader.Find("FrontRooms/Surface");
        if (surfaceShader == null) return false;
        var lightMode = new ShaderTagId("LightMode");
        var motionVectors = new ShaderTagId("MotionVectors");
        for (var i = 0; i < surfaceShader.passCount; i++)
            if (surfaceShader.FindPassTagValue(i, lightMode) == motionVectors) return surfaceMotionVectors = true;
        return false;
    }

    // The surface shader's motion vectors, known: asked of the shader, or taken as written under the tools hook, whose harness has
    // the shader drawing from the first frame (游戏视觉 12-11).
    static bool MotionVectorsKnown()
    {
#if UNITY_EDITOR
        if (HandheldRendererWanted) return true;
#endif
        return SurfaceWritesMotionVectors();
    }

    // Runner: a handheld whose asset carries STP asks again until the surface shader shows its MotionVectors pass, then
    // applies once, so SHARP turns into STP a moment after the first frames instead of never.
    internal static void RecheckMotionVectors()
    {
        if (!Handheld || surfaceMotionVectors || orig == null || !orig.StpBuilt || !SurfaceWritesMotionVectors()) return;
        Apply();
        Changed?.Invoke();
    }

    // ------------------------------------------------------------- SUPER RESOLUTION (NVIDIA DLSS on Windows, Apple MetalFX on a Mac)

    // URP 17.6 carries NVIDIA DLSS as an upscaler of its upscaler framework (com.unity.render-pipelines.core, DLSSIUpscaler), compiled
    // only with ENABLE_UPSCALER_FRAMEWORK (a scripting define) and the NVIDIA module (ENABLE_NVIDIA_MODULE, from the package
    // com.unity.modules.nvidia) on a Windows target (ENABLE_NVIDIA). Main carries both since 2026-12-20 (Red: "给我合并到主项目"):
    // the define in the Standalone scripting defines (Windows, Mac and the Editor; not iOS or WebGL, which keep the enum) and the
    // module in Packages/manifest.json, so every Windows build from the project has DLSS. On a Mac and in the Editor the framework
    // runs without DLSS: SUPER RESOLUTION is no row there and the spatial filters (Automatic, Bilinear, FSR 1) draw as before.
    // With the framework the asset's upscaler is a name (upscalerName, m_SelectedUpscalerName: the two URP assets in
    // Assets/Settings carry the name of their old filter, Automatic and Spatial-Temporal Post-Processing, so the Editor's handheld
    // preview keeps its STP) instead of the enum, hence ReadFilter and WriteUpscaler. DLSS is picked by name only after URP's own check passed (DLSSIUpscaler.m_DLSSReady: the
    // plugin loaded, an NVIDIA card, the driver offers DLSS); a pick it cannot run would draw nothing. Its mode goes into the
    // framework's options (DLSSOptions.dlssQualityMode, a QualityMode resolution): DLSS then sets the drawn size itself, and the
    // framework makes a new DLSS context when the mode changes. Every game camera draws through it, as with FSR 1 and RENDER SCALE.
    static readonly string[] DlssModes = { "DLAA", "MaximumQuality", "Balanced", "MaximumPerformance" };

    static UpscalingFilterSelection ReadFilter(UniversalRenderPipelineAsset urp)
    {
#if ENABLE_UPSCALER_FRAMEWORK
        if (!FrameworkInUrp) return urp.upscalingFilter;
        switch (urp.upscalerName)
        {
            case FrameworkBilinear: return UpscalingFilterSelection.Linear;
            case FrameworkPoint: return UpscalingFilterSelection.Point;
            case FrameworkFsr: return UpscalingFilterSelection.FSR;
            case FrameworkStp: return UpscalingFilterSelection.STP;
            default: return UpscalingFilterSelection.Auto;
        }
#else
        return urp.upscalingFilter;
#endif
    }

    static void WriteUpscaler(UniversalRenderPipelineAsset urp, UpscalingFilterSelection filter, bool dlss)
    {
#if ENABLE_UPSCALER_FRAMEWORK
        if (SetUpscalerName(urp, dlss && dlssName != null ? dlssName : FrameworkName(filter))) return;
#endif
        if (urp.upscalingFilter != filter) urp.upscalingFilter = filter;
    }

#if ENABLE_UPSCALER_FRAMEWORK
    // Names and reflection only below, no framework type in a declaration: the Roslyn gate compiles this file against package
    // assemblies that a reference clone built before the define was in main (no Upscaling, IUpscaler or UpscalerOptions there,
    // and upscalerName without a setter), while Unity compiles the packages with the define. So the code compiles either way and
    // asks at run time: the setter of upscalerName is there only when URP has the framework (FrameworkInUrp); without it the
    // enum path above is the right one.

    // URP's names for its own upscalers (UniversalRenderPipeline.k_UpscalerName_*, internal).
    const string FrameworkAuto = "Automatic", FrameworkBilinear = "Bilinear", FrameworkPoint = "Nearest-Neighbor";
    const string FrameworkFsr = "FidelityFX Super Resolution 1.0", FrameworkStp = "Spatial-Temporal Post-Processing";

    static string FrameworkName(UpscalingFilterSelection filter) => filter == UpscalingFilterSelection.Linear ? FrameworkBilinear
        : filter == UpscalingFilterSelection.Point ? FrameworkPoint : filter == UpscalingFilterSelection.FSR ? FrameworkFsr
        : filter == UpscalingFilterSelection.STP ? FrameworkStp : FrameworkAuto;

    static PropertyInfo upscalerNameSetter;
    static bool upscalerNameLooked;

    static bool FrameworkInUrp
    {
        get
        {
            if (!upscalerNameLooked)
            {
                upscalerNameLooked = true;
                var property = typeof(UniversalRenderPipelineAsset).GetProperty("upscalerName", BindingFlags.Instance | BindingFlags.Public);
                upscalerNameSetter = property != null && property.CanWrite ? property : null;
            }
            return upscalerNameSetter != null;
        }
    }

    // The asset's upscaler by name; false when URP has no framework (the caller writes the enum instead).
    static bool SetUpscalerName(UniversalRenderPipelineAsset urp, string name)
    {
        if (!FrameworkInUrp || string.IsNullOrEmpty(name)) return false;
        if (urp.upscalerName != name) upscalerNameSetter.SetValue(urp, name);
        return true;
    }

    static object dlssFramework;          // UnityEngine.Rendering.Upscaling
    static object dlssUpscaler;           // DLSSIUpscaler, an IUpscaler
    static object dlssOptions;            // DLSSOptions, an UpscalerOptions
    static string dlssName;
    static PropertyInfo dlssQualityProperty;
    static MethodInfo dlssResolutionInfo;  // IUpscaler.GetResolutionInfo(Vector2Int, UpscalerOptions)
    static FieldInfo dlssQualityResolution; // UpscalerResolutionInfo.qualityModeResolution
    static int dlssModeSet = -1;
    static bool dlssLooked, dlssReady, dlssHooked;
    // The Mac's engine (FrontRoomsMetalFX, a custom upscaler of the framework over Assets/Plugins/macOS/libFrontRoomsMetalFX.dylib;
    // Red 2026-12-20 16:42 「mac上则是metal的上采样」): found by name like DLSS, its mode set through FrontRoomsMetalFX.SetMode.
    static bool srMetalFX;

    // Looks once per pipeline (URP makes the framework and its DLSS in the pipeline's constructor, so not before the first
    // frame draws); a new pipeline (a quality level or an asset switch) is looked at again.
    static bool FindDlss()
    {
        if (dlssLooked) return dlssReady;
        if (!(RenderPipelineManager.currentPipeline is UniversalRenderPipeline)) return false;
        if (!dlssHooked)
        {
            dlssHooked = true;
            RenderPipelineManager.activeRenderPipelineCreated += ForgetDlss;
        }
        dlssLooked = true;
        dlssReady = false;
        dlssUpscaler = null; dlssOptions = null; dlssName = null; dlssQualityProperty = null; dlssResolutionInfo = null; dlssModeSet = -1;
        srMetalFX = false;
        var why = "the upscaler framework has neither DLSS (a Windows player) nor MetalFX (a Mac)";
        try
        {
            var field = typeof(UniversalRenderPipeline).GetField("upscaling", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public);
            dlssFramework = field != null ? field.GetValue(null) : null;
            var framework = dlssFramework != null ? dlssFramework.GetType() : null;
            var names = framework != null ? framework.GetProperty("upscalerNames")?.GetValue(dlssFramework) as System.Collections.IEnumerable : null;
            var byName = framework != null ? framework.GetMethod("GetIUpscalerByName", new[] { typeof(string) }) : null;
            var globalOptions = framework != null ? framework.GetMethod("GetGlobalOptions") : null;
            if (dlssFramework == null) why = "URP's upscaler framework was not found";
            else if (names == null || byName == null || globalOptions == null) why = "URP's upscaler framework has another shape";
            else
            {
                foreach (var entry in names)
                {
                    var name = entry as string;
                    var upscaler = name != null ? byName.Invoke(dlssFramework, new object[] { name }) : null;
                    if (upscaler == null || upscaler.GetType().Name != "DLSSIUpscaler") continue;
                    var type = upscaler.GetType();
                    var ready = type.GetField("m_DLSSReady", BindingFlags.Instance | BindingFlags.NonPublic);
                    var options = globalOptions.Invoke(dlssFramework, new[] { upscaler });
                    var quality = options != null ? options.GetType().GetProperty("dlssQualityMode") : null;
                    MethodInfo info = null;
                    foreach (var method in type.GetMethods(BindingFlags.Instance | BindingFlags.Public))
                        if (method.Name == "GetResolutionInfo" && method.GetParameters().Length == 2) { info = method; break; }
                    if (ready == null || !(bool)ready.GetValue(upscaler)) why = "no DLSS on this card or driver (URP's check, see the line above)";
                    else if (quality == null || !quality.PropertyType.IsEnum) why = "DLSS's options have no quality mode";
                    else if (info == null) why = "DLSS gives no resolution info";
                    else
                    {
                        dlssUpscaler = upscaler; dlssOptions = options; dlssName = name; dlssQualityProperty = quality; dlssResolutionInfo = info;
                        dlssQualityResolution = info.ReturnType.GetField("qualityModeResolution");
                        var mode = options.GetType().GetProperty("resolutionMode");
                        if (mode != null && mode.CanWrite && mode.PropertyType.IsEnum) mode.SetValue(options, Enum.Parse(mode.PropertyType, "QualityMode"));
                        dlssReady = true;
                    }
                    break;
                }
#if UNITY_STANDALONE_OSX || UNITY_EDITOR_OSX
                if (!dlssReady)
                {
                    var listed = false;
                    foreach (var entry in names) if (entry as string == FrontRoomsMetalFX.UpscalerName) { listed = true; break; }
                    if (!listed) why = "MetalFX is not in URP's upscaler list (it registers before the pipeline is made)";
                    else if (!FrontRoomsMetalFX.Ready) why = "MetalFX is listed but not ready (see the MetalFX line above)";
                    else { dlssName = FrontRoomsMetalFX.UpscalerName; srMetalFX = true; dlssReady = true; }
                }
#endif
            }
        }
        catch (Exception e) { why = e.GetType().Name + ": " + e.Message; dlssReady = false; }
        Debug.Log("[FrontRooms] QUALITY - SUPER RESOLUTION " + (dlssReady ? "available: " + dlssName + " (" + SystemInfo.graphicsDeviceName + ")" : "not available: " + why));
        return dlssReady;
    }

    // A new pipeline made its own framework and DLSS, which have not been checked yet: until the runner looks again (within half a
    // second) the asset names the filter full resolution has, never a DLSS that might not run.
    static void ForgetDlss()
    {
        var urp = Asset;
        if (urp != null && dlssName != null && urp.upscalerName == dlssName) SetUpscalerName(urp, FrameworkName(EffectiveUpscaling));
        SuperResolutionDrawing = false;
        dlssLooked = false; dlssReady = false; dlssFramework = null; dlssUpscaler = null; dlssOptions = null; dlssName = null; dlssModeSet = -1;
        srMetalFX = false;
    }

    // The mode into DLSS's options (1 DLAA, 2 QUALITY, 3 BALANCED, 4 PERFORMANCE) or MetalFX's share (1 NATIVE, 2-4 the same
    // steps); false if it would not take it.
    static bool SetDlssMode(int pick)
    {
        if (!dlssReady || pick < 1 || pick > DlssModes.Length) return false;
        if (pick == dlssModeSet) return true;
#if UNITY_STANDALONE_OSX || UNITY_EDITOR_OSX
        if (srMetalFX)
        {
            if (!FrontRoomsMetalFX.SetMode(pick)) return false;
            dlssModeSet = pick;
            return true;
        }
#endif
        try
        {
            dlssQualityProperty.SetValue(dlssOptions, Enum.Parse(dlssQualityProperty.PropertyType, DlssModes[pick - 1]));
            dlssModeSet = pick;
            return true;
        }
        catch (Exception e)
        {
            // Taken as no DLSS for this pipeline: the row goes, the picture stays at RENDER RESOLUTION, no retry loop.
            Debug.LogWarning("[FrontRooms] QUALITY - SUPER RESOLUTION mode " + DlssModes[pick - 1] + " refused, DLSS off: " + e.Message);
            dlssReady = false;
            return false;
        }
    }

    // The size DLSS draws for the game camera now (its quality mode's, from the driver); the screen's own until it answers.
    static Vector2Int DlssDrawn(Vector2Int screen)
    {
#if UNITY_STANDALONE_OSX || UNITY_EDITOR_OSX
        if (dlssReady && srMetalFX) return FrontRoomsMetalFX.Drawn(screen);
#endif
        if (!dlssReady || dlssQualityResolution == null) return screen;
        try
        {
            var info = dlssResolutionInfo.Invoke(dlssUpscaler, new object[] { screen, dlssOptions });
            var size = (Vector2Int)dlssQualityResolution.GetValue(info);
            return size.x > 0 && size.y > 0 ? size : screen;
        }
        catch (Exception) { return screen; }
    }
#else
    static bool SetDlssMode(int pick) => false;
    static Vector2Int DlssDrawn(Vector2Int screen) => screen;
#endif

    static Vector2Int ScreenSize => new Vector2Int(Mathf.Max(1, Screen.width), Mathf.Max(1, Screen.height));

    // DLSS's drawn width as a share of the screen's, for EffectiveRenderScale (logs and the run log's snapshot).
    static float DlssShare() { var screen = ScreenSize; return Mathf.Clamp01((float)DlssDrawn(screen).x / screen.x); }

    static readonly string[] superResolutionNotes = { string.Empty, string.Empty, string.Empty, string.Empty, string.Empty };
    static Vector2Int superResolutionNotesScreen;
    static int superResolutionNotesFor = -1;

    /// <summary>SUPER RESOLUTION's notes: one, under the current choice, the pixels DLSS draws ("2560×1440"; DLAA the screen's
    /// own), "" under the others and under OFF, whose pixels RENDER RESOLUTION shows. Digits, untranslated, as RESOLUTION's.</summary>
    public static string[] SuperResolutionPixelNotes
    {
        get
        {
            var screen = ScreenSize;
            var pick = SuperResolutionDrawing ? SuperResolution : 0;
            if (screen == superResolutionNotesScreen && pick == superResolutionNotesFor) return superResolutionNotes;
            superResolutionNotesScreen = screen;
            superResolutionNotesFor = pick;
            var drawn = DlssDrawn(screen);
            for (var i = 0; i < superResolutionNotes.Length; i++) superResolutionNotes[i] = i == pick && i > 0 ? drawn.x + "×" + drawn.y : string.Empty;
            return superResolutionNotes;
        }
    }

    // Runner, every half second: the pipeline (and with it DLSS) exists only once the first frame draws, after the first Apply,
    // so a stored pick takes effect as soon as DLSS has been looked at, and again after a new pipeline.
    internal static void RecheckSuperResolution()
    {
#if ENABLE_UPSCALER_FRAMEWORK
        if (Handheld || orig == null) return;
        var looked = dlssLooked;
        var want = SuperResolution > 0 && FindDlss();
        if (looked == dlssLooked && want == SuperResolutionDrawing) return;
        if (!dlssLooked) return;
        Apply();
        Changed?.Invoke();
#endif
    }

    // A global override volume above the film look and the zone grades. BLOOM LOW overrides one parameter only. A handheld
    // also starts bloom at a quarter of the resolution with one step fewer: about 75 % fewer bloom pixels, and the smallest
    // step stays the same size (1/64 of the frame), so the glow reaches as far (技术美术调研 20 §3.13).
    static void SetBloomOverride(bool low, bool quarter)
    {
        if (!low && !quarter)
        {
            if (bloomVolumeObject != null) bloomVolumeObject.SetActive(false);
            return;
        }
        if (bloomVolumeObject == null)
        {
            bloomVolumeObject = new GameObject("Post / quality override");
            UnityEngine.Object.DontDestroyOnLoad(bloomVolumeObject);
            var volume = bloomVolumeObject.AddComponent<Volume>();
            volume.isGlobal = true;
            volume.priority = 100f;
            bloomProfile = ScriptableObject.CreateInstance<VolumeProfile>();
            bloomProfile.name = "Quality override (runtime)";
            bloomOverride = bloomProfile.Add<UnityEngine.Rendering.Universal.Bloom>(false);
            volume.sharedProfile = bloomProfile;
        }
        bloomOverride.highQualityFiltering.Override(false);
        bloomOverride.highQualityFiltering.overrideState = low;
        bloomOverride.downscale.Override(BloomDownscaleMode.Quarter);
        bloomOverride.downscale.overrideState = quarter;
        bloomOverride.maxIterations.Override(5);
        bloomOverride.maxIterations.overrideState = quarter;
        bloomVolumeObject.SetActive(true);
    }

    // ------------------------------------------------------------- runner hooks

    internal static void Tick(float unscaledDelta)
    {
        if (unscaledDelta > 0f)
        {
            var fps = 1f / unscaledDelta;
            MeasuredFps = Mathf.Lerp(MeasuredFps, fps, 1f - Mathf.Exp(-unscaledDelta / .5f));
            if (timingsOn) SampleFrameTimings(unscaledDelta);
            // H28's AUTO frame rate (dark until switched on): each frame's shown time and work; a moved rung or heat budget
            // re-applies.
            if (FrontRoomsCadence.Enabled && Handheld && FrontRoomsCadence.Sample(unscaledDelta * 1000f, timingsOn ? lastWorkMs : -1f)) Apply();
        }
    }

    // Frame timings (技术美术's H1, 50_handheld.md; P5): recorders on Unity's FrameTimingManager counters. A recorder on one of
    // them switches the manager on in a release player too, where Frame Timing Stats (ProjectSettings enableFrameTimingStats)
    // is off; the Editor and development players run it anyway. ChooseRenderer starts them behind the handheld gate, so a
    // desktop or WebGL player never does; Tick reads them once a frame, with no allocation.
    static Unity.Profiling.ProfilerRecorder cpuMainRecorder, cpuRenderRecorder, gpuRecorder;
    static bool timingsOn, renderTimingOn, gpuTimingOn;
    static double timingMsPerUnit = 1e-6;
    // The last frame's work in ms, the slowest of the three counters (H28's governor reads it); -1 when unknown.
    static float lastWorkMs = -1f;

    static void StartFrameTimings()
    {
        StopFrameTimings();
        const Unity.Profiling.ProfilerRecorderOptions options =
            Unity.Profiling.ProfilerRecorderOptions.Default | Unity.Profiling.ProfilerRecorderOptions.StartImmediately;
        cpuMainRecorder = new Unity.Profiling.ProfilerRecorder("CPU Main Thread Frame Time", 1, options);
        cpuRenderRecorder = new Unity.Profiling.ProfilerRecorder("CPU Render Thread Frame Time", 1, options);
        gpuRecorder = new Unity.Profiling.ProfilerRecorder("GPU Frame Time", 1, options);
        timingsOn = cpuMainRecorder.Valid;
        renderTimingOn = cpuRenderRecorder.Valid;
        gpuTimingOn = gpuRecorder.Valid;
        if (timingsOn) timingMsPerUnit = cpuMainRecorder.UnitType == Unity.Profiling.ProfilerMarkerDataUnit.TimeNanoseconds ? 1e-6 : 1.0;
        Application.quitting -= StopFrameTimings;
        Application.quitting += StopFrameTimings;
        Debug.Log("[FrontRooms] QUALITY - frame timings " + (timingsOn ? "on (" + cpuMainRecorder.UnitType + ")" : "off")
            + ", render thread " + (renderTimingOn ? "on" : "off") + ", GPU " + (gpuTimingOn ? "on" : "off"));
    }

    static void StopFrameTimings()
    {
        timingsOn = renderTimingOn = gpuTimingOn = false;
        if (cpuMainRecorder.Valid) cpuMainRecorder.Dispose();
        if (cpuRenderRecorder.Valid) cpuRenderRecorder.Dispose();
        if (gpuRecorder.Valid) gpuRecorder.Dispose();
        CpuMainMs = CpuRenderMs = GpuMs = -1f;
    }

    // The counters' last values in ms, smoothed like MeasuredFps. A zero is a frame the manager has not finished (the first
    // frames; GPU time arrives a few frames late) and is skipped.
    static void SampleFrameTimings(float unscaledDelta)
    {
        var main = (float)(cpuMainRecorder.LastValueAsDouble * timingMsPerUnit);
        if (main <= 0f) { lastWorkMs = -1f; return; }
        var k = 1f - Mathf.Exp(-unscaledDelta / .5f);
        CpuMainMs = Smoothed(CpuMainMs, main, k);
        var render = renderTimingOn ? (float)(cpuRenderRecorder.LastValueAsDouble * timingMsPerUnit) : 0f;
        if (renderTimingOn) CpuRenderMs = Smoothed(CpuRenderMs, render, k);
        var gpu = gpuTimingOn ? (float)(gpuRecorder.LastValueAsDouble * timingMsPerUnit) : 0f;
        if (gpu > 0f) GpuMs = Smoothed(GpuMs, gpu, k);
        lastWorkMs = Mathf.Max(main, Mathf.Max(render, gpu));
    }

    static float Smoothed(float current, float sample, float k) => current < 0f ? sample : current + (sample - current) * k;

    // Only a handheld's AUTO resolution depends on the screen (a fold, an unfold, a rotation); the desktop keeps its writes.
    // A move of the AUTO scale is announced, so the run log's settings snapshot holds the scale drawn now (H1).
    internal static void ScreenChanged()
    {
        if (!Handheld) return;
        var scale = EffectiveRenderScale;
        Apply();
        if (EffectiveRenderScale != scale) Changed?.Invoke();
    }

    internal static void LowPowerChanged(bool on)
    {
        LowPowerModeOn = on;
        var active = on && LowPower == 0;
        if (active == LowPowerActive) return;
        LowPowerActive = active;
        Apply();
        Changed?.Invoke();
    }
}

/// <summary>Keeps FrontRoomsQuality current: the screen size (fold, unfold, rotation), Low Power Mode, the measured frame rate
/// and, on a handheld, the frame timings.</summary>
public sealed class FrontRoomsQualityRunner : MonoBehaviour
{
    static FrontRoomsQualityRunner instance;
    int lastW, lastH;
    float nextPowerPoll, nextMotionPoll;

    public static void Ensure()
    {
        if (instance != null || !Application.isPlaying) return;
        var go = new GameObject("FrontRooms quality");
        go.hideFlags = HideFlags.HideInHierarchy;
        DontDestroyOnLoad(go);
        instance = go.AddComponent<FrontRoomsQualityRunner>();
    }

    void Update()
    {
        FrontRoomsQuality.Tick(Time.unscaledDeltaTime);
        FrontRoomsQuality.NotePipelineKey();
        var pixels = FrontRoomsHandheld.ScreenPixels;
        var w = Mathf.RoundToInt(pixels.x);
        var h = Mathf.RoundToInt(pixels.y);
        if (w != lastW || h != lastH)
        {
            var first = lastW == 0;
            lastW = w; lastH = h;
            if (!first) FrontRoomsQuality.ScreenChanged();
        }
        if (Time.unscaledTime >= nextMotionPoll)
        {
            nextMotionPoll = Time.unscaledTime + .5f;
            FrontRoomsQuality.RecheckMotionVectors();
            FrontRoomsQuality.RecheckSuperResolution();
        }
        if (Time.unscaledTime >= nextPowerPoll)
        {
            nextPowerPoll = Time.unscaledTime + 2f;
#if UNITY_IOS && !UNITY_EDITOR
            FrontRoomsQuality.LowPowerChanged(UnityEngine.iOS.Device.lowPowerModeEnabled);
            FrontRoomsQuality.ApplyScreenSamples();
#endif
        }
    }
}

// ------------------------------------------------------------- AUTO frame rate (H28), dark until switched on

/// <summary>
/// H28's AUTO frame rate for iPhone and iPad (技术美术 research/tech_art/50_handheld.md §3 H28, §4, §5.2; decision B, Red
/// 2026-12-10 "全部按推荐"). DARK: Enabled is false and nothing sets it, so Sample and Heat return at once and Govern hands
/// back the player's rate: the game paces exactly as before. 技术美术 (12-11 06:1x): no soak (Red's 12-11 short-test rule);
/// switch it on once the device walk shows H1's ms values on the device, starting at the top rung and stepping down from the
/// measured work (fast down, slow up). The switch-on also brings FRAME RATE's AUTO segment, the presets' AUTO, a PlayerPrefs
/// step, the thermal feed (Heat, from the native read) and Unity's own thermal clamp off in the same landing (one heat
/// controller). The ladder follows the panel as the FRAME RATE menu does: 60 / 40 / 30 on ProMotion (40 is three refreshes of
/// 120 Hz), 60 / 30 elsewhere. The highest rung whose period the measured work holds: down fast (more than 10 % of frames
/// late for 3 s), up slowly (p95 work under 0.8 of the higher rung's period for 10 s), never below the real cost, so while
/// no rung holds it keeps the 60 request (a 30 lock turns 41.7 ms frames into 66.7 ms ones). Heat: Serious one rung down,
/// then AUTO's 2.0 Mpx budget if frames still miss; Critical 30 and 2.0 Mpx; back one step at a time after a cool hold at
/// Fair or Nominal. Low Power Mode FOLLOW (30) and the player's own FRAME RATE pick come first (ApplyFrameRate). The frame
/// rate is not part of PipelineKey, so a rung never re-warms; the heat budget can (a phone at 100 % turns to STP).
/// </summary>
static class FrontRoomsCadence
{
    /// <summary>The switch: false until the device walk shows H1's frame times. Nothing sets it yet.</summary>
    internal static bool Enabled { get; set; }
    /// <summary>FRAME RATE reads AUTO (its segment, the presets' AUTO and the saved value come with the switch).</summary>
    internal static bool AutoPicked { get; set; }
    /// <summary>Heat asks for AUTO's 2.0 Mpx budget (FrontRoomsQuality.ResolveScale reads it).</summary>
    internal static bool HeatBudget { get; private set; }
    /// <summary>The current rung's frame rate.</summary>
    internal static int Rate => ladder[rung];

    static readonly int[] ProMotionLadder = { 60, 40, 30 }, PanelLadder = { 60, 30 };
    // C3's windows: a frame is late past 1.2 x its rung's period (the next refresh on a 120 Hz or a 60 Hz panel is later than
    // that); a 0.5 s bucket is late when more than 10 % of its frames are. A frame over 250 ms is a stall (a resume, a load):
    // it resets the bucket and the late run instead of counting. CoolSeconds is a placeholder until the device walk.
    const float LateFactor = 1.2f, LateShare = .10f, DownSeconds = 3f, UpShare = .8f, UpSeconds = 10f, CoolSeconds = 30f,
        BucketSeconds = .5f, StallMs = 250f;

    static int[] ladder = PanelLadder;
    static int rung, top, thermal = -1;
    static int frames, lateFrames, workFrames;
    static float bucket, lateRun, upRun, coolRun;
    static readonly float[] work = new float[256];

    /// <summary>The rate to ask for: the rung while AUTO runs, else the player's own.</summary>
    internal static int Govern(int playerFps) => Enabled && AutoPicked ? Rate : playerFps;

    /// <summary>(Re)starts on this panel's ladder at its top rung, 60 (技术美术 12-11: step down from the measured work).</summary>
    internal static void Begin(bool proMotion)
    {
        ladder = proMotion ? ProMotionLadder : PanelLadder;
        rung = top = 0; thermal = -1; HeatBudget = false;
        frames = lateFrames = workFrames = 0;
        bucket = lateRun = upRun = coolRun = 0f;
    }

    /// <summary>One frame: how long it showed and its work (the slowest of main thread, render thread and GPU, from H1's
    /// FrameTimingManager read; below 0 when unknown), in ms. True when the rung or the heat budget moved.</summary>
    internal static bool Sample(float shownMs, float workMs)
    {
        if (!Enabled || !AutoPicked) return false;
        if (shownMs > StallMs)
        {
            bucket = lateRun = 0f;
            frames = lateFrames = workFrames = 0;
            return false;
        }
        frames++;
        if (shownMs > LateFactor * 1000f / Rate) lateFrames++;
        if (workMs >= 0f && workFrames < work.Length) work[workFrames++] = workMs;
        bucket += shownMs * .001f;
        if (bucket < BucketSeconds) return false;
        var span = bucket;
        var late = lateFrames > LateShare * frames;
        var p95 = -1f;
        if (workFrames > 0)
        {
            System.Array.Sort(work, 0, workFrames);
            p95 = work[Mathf.Min(workFrames - 1, (int)(.95f * workFrames))];
        }
        bucket = 0f; frames = lateFrames = workFrames = 0;
        return Step(span, late, p95);
    }

    /// <summary>NSProcessInfoThermalState: 0 nominal, 1 fair, 2 serious, 3 critical. True when the rung or the budget moved.</summary>
    internal static bool Heat(int state)
    {
        if (!Enabled || !AutoPicked || state < 0 || state == thermal) return false;
        var was = rung; var budget = HeatBudget;
        if (state >= 3) { top = ladder.Length - 1; HeatBudget = true; }
        else if (state == 2 && thermal < 2) top = Mathf.Min(Mathf.Max(top, rung + 1), ladder.Length - 1);
        thermal = state;
        coolRun = 0f;
        if (rung < top) rung = top;
        return rung != was || HeatBudget != budget;
    }

    static bool Step(float span, bool late, float p95)
    {
        var was = rung; var budget = HeatBudget;
        var last = ladder.Length - 1;
        // Down fast. Under Serious, still late at its rung: the 2.0 Mpx budget first. Otherwise the highest lower rung the
        // work fits; when none fits, back to the top request heat allows. Work unknown: one rung down, never back up.
        lateRun = late ? lateRun + span : 0f;
        if (lateRun >= DownSeconds)
        {
            lateRun = upRun = 0f;
            if (thermal >= 2 && !HeatBudget) HeatBudget = true;
            else
            {
                var next = rung + 1;
                if (p95 < 0f) { if (next <= last) rung = next; }
                else
                {
                    while (next <= last && p95 > 1000f / ladder[next]) next++;
                    rung = next <= last ? next : top;
                }
            }
        }
        // Up slowly, never above heat's top.
        if (rung > top && p95 >= 0f && p95 < UpShare * 1000f / ladder[rung - 1]) upRun += span; else upRun = 0f;
        if (upRun >= UpSeconds) { upRun = 0f; rung--; }
        // Cool: one step back after each hold at Fair or Nominal, the budget first, then a rung of headroom.
        if (thermal >= 0 && thermal < 2 && (HeatBudget || top > 0)) coolRun += span; else coolRun = 0f;
        if (coolRun >= CoolSeconds) { coolRun = 0f; if (HeatBudget) HeatBudget = false; else top--; }
        return rung != was || HeatBudget != budget;
    }
}
