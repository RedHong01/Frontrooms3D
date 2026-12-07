using System.Collections.Generic;
using System;
using System.IO;
using System.Linq;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>
/// One-step URP setup for FrontRooms: the pipeline asset (Forward+, soft
/// shadows on every fixture, HDR), the renderer with SSAO, the global post
/// stack, and one editable material asset per room surface. Re-running it
/// updates the generated values in place and keeps every asset GUID, so it is
/// safe to run after changing a texture or a number below.
/// Menu: FrontRooms → Rendering → Set up URP, post and surfaces.
/// Batch: -executeMethod FrontRoomsRenderSetup.RunBatch
/// </summary>
public static class FrontRoomsRenderSetup
{
    const string SettingsDir = "Assets/Settings";
    const string PipelinePath = SettingsDir + "/FrontRooms_URP.asset";
    const string RendererPath = SettingsDir + "/FrontRooms_URP_Renderer.asset";
    const string PostPath = "Assets/Resources/Rendering/FrontRoomsPost.asset";
    const string SurfaceDir = "Assets/Resources/Surfaces";
    const string TextureDir = SurfaceDir + "/Textures";

    // World tile sizes. Each divides the room stream's 192 m rebase.
    // Metric module grid (LEVEL_MODULE_SPEC P0b): every repeat divides the
    // room stream's 192 m rebase and lines up with the map's 3 m cells.
    const float Roll = .75f;             // one wallpaper roll width
    const float FourFoot = 1.2f;         // ceiling sheet of 2 x 0.6 m tiles / 2 x 0.6 m carpet tiles / 4 x 0.3 m VCT

    [MenuItem("FrontRooms/Rendering/Set up URP, post and surfaces")]
    public static void SetUp()
    {
        Directory.CreateDirectory(SettingsDir);
        Directory.CreateDirectory(Path.GetDirectoryName(PostPath));
        var pipeline = EnsurePipeline();
        EnsurePost();
        EnsureSurfaces();
        EnsureGlassMaterials();
        FrontRoomsGlassSetup.EnsureAll(); // GLASS HOOK (G1-G4): glass materials and Prop_Glass/Prop_BottleBlue use FrontRooms/Glass.
        EnsureCutoutMaterials();
        EnsureOfficePost();
        ConvertSceneMaterials();
        GraphicsSettings.defaultRenderPipeline = pipeline;
        var activeLevel = QualitySettings.GetQualityLevel();
        for (var i = 0; i < QualitySettings.names.Length; i++)
        {
            QualitySettings.SetQualityLevel(i, false);
            QualitySettings.renderPipeline = pipeline;
        }
        QualitySettings.SetQualityLevel(activeLevel, false);
        FrontRoomsHandheldPipeline.Sync(pipeline); // HANDHELD HOOK: the handheld URP pair follows this one (settings line).
        AssetDatabase.SaveAssets();
        AssetDatabase.Refresh();
        Debug.Log("[FrontRoomsRender] URP pipeline, post profile and " + SurfaceDefs.Length + " surface materials are up to date.");
    }

    public static void RunBatch() => SetUp();

    static UniversalRenderPipelineAsset EnsurePipeline()
    {
        var renderer = AssetDatabase.LoadAssetAtPath<UniversalRendererData>(RendererPath);
        if (renderer == null)
        {
            // URP's own factory fills in the post-process data and shader references.
            var factory = typeof(UniversalRenderPipelineAsset).GetMethod("CreateRendererAsset", BindingFlags.Static | BindingFlags.NonPublic);
            if (factory != null)
                renderer = factory.Invoke(null, new object[] { RendererPath, RendererType.UniversalRenderer, false, "Renderer" }) as UniversalRendererData;
            if (renderer == null)
            {
                renderer = ScriptableObject.CreateInstance<UniversalRendererData>();
                AssetDatabase.CreateAsset(renderer, RendererPath);
            }
        }
        renderer.renderingMode = RenderingMode.ForwardPlus;
        EditorUtility.SetDirty(renderer);
        EnsureSsao(renderer);

        var pipeline = AssetDatabase.LoadAssetAtPath<UniversalRenderPipelineAsset>(PipelinePath);
        if (pipeline == null)
        {
            pipeline = UniversalRenderPipelineAsset.Create(renderer);
            AssetDatabase.CreateAsset(pipeline, PipelinePath);
        }
        var so = new SerializedObject(pipeline);
        Set(so, "m_SupportsHDR", true);
        Set(so, "m_MSAA", 4);
        Set(so, "m_RenderScale", 1f);
        Set(so, "m_RequireDepthTexture", true);
        Set(so, "m_MainLightShadowsSupported", true);
        Set(so, "m_AdditionalLightsRenderingMode", (int)LightRenderingMode.PerPixel);
        Set(so, "m_AdditionalLightsPerObjectLimit", 8);
        Set(so, "m_AdditionalLightShadowsSupported", true);
        Set(so, "m_AdditionalLightsShadowmapResolution", 4096);
        Set(so, "m_ShadowDistance", 40f);
        Set(so, "m_ShadowCascadeCount", 2);
        Set(so, "m_SoftShadowsSupported", true);
        Set(so, "m_SoftShadowQuality", (int)SoftShadowQuality.High);
        Set(so, "m_ShadowDepthBias", .6f);
        Set(so, "m_ShadowNormalBias", .6f);
        Set(so, "m_ColorGradingMode", (int)ColorGradingMode.HighDynamicRange);
        Set(so, "m_ColorGradingLutSize", 32);
        so.ApplyModifiedPropertiesWithoutUndo();
        EditorUtility.SetDirty(pipeline);
        return pipeline;
    }

    static void EnsureSsao(UniversalRendererData renderer)
    {
        var ssaoType = typeof(ScreenSpaceAmbientOcclusion);
        var feature = renderer.rendererFeatures.FirstOrDefault(f => f != null && f.GetType() == ssaoType);
        if (feature == null)
        {
            feature = (ScriptableRendererFeature)ScriptableObject.CreateInstance(ssaoType);
            feature.name = "Screen Space Ambient Occlusion";
            AssetDatabase.AddObjectToAsset(feature, renderer);
            AssetDatabase.SaveAssets();
            AssetDatabase.TryGetGUIDAndLocalFileIdentifier(feature, out _, out long localId);
            var rso = new SerializedObject(renderer);
            var list = rso.FindProperty("m_RendererFeatures");
            var map = rso.FindProperty("m_RendererFeatureMap");
            list.arraySize++;
            list.GetArrayElementAtIndex(list.arraySize - 1).objectReferenceValue = feature;
            map.arraySize = list.arraySize;
            map.GetArrayElementAtIndex(map.arraySize - 1).longValue = localId;
            rso.ApplyModifiedPropertiesWithoutUndo();
        }
        // Room-scale contact shadows: corners, baseboards, furniture legs, the
        // gap under doors. Radius is in metres.
        var fso = new SerializedObject(feature);
        Set(fso, "m_Settings.Source", 1);        // depth normals
        Set(fso, "m_Settings.NormalSamples", 2); // high
        Set(fso, "m_Settings.Intensity", 1.6f);
        Set(fso, "m_Settings.DirectLightingStrength", .35f);
        Set(fso, "m_Settings.Radius", .45f);
        Set(fso, "m_Settings.Falloff", 40f);
        Set(fso, "m_Settings.Samples", 1);       // medium: 8 samples look the same as 12 (tech_art 20_ranked_changes 3.3)
        Set(fso, "m_Settings.BlurQuality", 0);   // high
        fso.ApplyModifiedPropertiesWithoutUndo();
        EditorUtility.SetDirty(feature);
        EditorUtility.SetDirty(renderer);
    }

    /// <summary>
    /// The film look: practical fluorescents only, a slightly green-yellow
    /// white balance, soft halation on the tubes, a haze that lifts the blacks
    /// like a CRT, fine grain and a little lens falloff. No glossy contrast.
    /// </summary>
    // Office zones: the measured target is a low-key, desaturated olive/green-grey
    // under 4000 K tubes (research/10_synthesis.md §6.4). Only the differences
    // from the global film look are overridden.
    const string OfficePostPath = "Assets/Resources/Rendering/FrontRoomsPost_Office.asset";

    static void EnsureOfficePost()
    {
        var profile = AssetDatabase.LoadAssetAtPath<VolumeProfile>(OfficePostPath);
        if (profile == null)
        {
            profile = ScriptableObject.CreateInstance<VolumeProfile>();
            AssetDatabase.CreateAsset(profile, OfficePostPath);
        }
        var white = Get<WhiteBalance>(profile);
        white.temperature.Override(2f);
        white.tint.Override(-10f);
        var color = Get<ColorAdjustments>(profile);
        color.postExposure.Override(.32f);
        color.contrast.Override(4f);
        color.saturation.Override(-18f);
        color.colorFilter.Override(new Color(.97f, 1f, .98f));
        var lgg = Get<LiftGammaGain>(profile);
        lgg.lift.Override(new Vector4(.98f, 1f, .98f, .02f));
        var smh = Get<ShadowsMidtonesHighlights>(profile);
        smh.shadows.Override(new Vector4(.95f, 1f, 1f, 0f));
        smh.highlights.Override(new Vector4(1f, 1f, .97f, 0f));
        var grain = Get<FilmGrain>(profile);
        grain.intensity.Override(.18f);
        var ca = Get<ChromaticAberration>(profile);
        ca.intensity.Override(.03f);
        EditorUtility.SetDirty(profile);
    }

    static void EnsurePost()
    {
        var profile = AssetDatabase.LoadAssetAtPath<VolumeProfile>(PostPath);
        if (profile == null)
        {
            profile = ScriptableObject.CreateInstance<VolumeProfile>();
            AssetDatabase.CreateAsset(profile, PostPath);
        }

        var tone = Get<Tonemapping>(profile);
        tone.mode.Override(TonemappingMode.ACES);

        var bloom = Get<Bloom>(profile);
        bloom.threshold.Override(1.05f);
        bloom.intensity.Override(.55f);
        bloom.scatter.Override(.72f);
        bloom.tint.Override(new Color(1f, .93f, .78f));
        bloom.highQualityFiltering.Override(true);

        var white = Get<WhiteBalance>(profile);
        white.temperature.Override(9f);
        white.tint.Override(-7f); // toward green: Cox's "warm green-yellow"

        var color = Get<ColorAdjustments>(profile);
        color.postExposure.Override(.15f);
        color.contrast.Override(-6f);
        color.saturation.Override(-8f);

        var lgg = Get<LiftGammaGain>(profile);
        lgg.lift.Override(new Vector4(1f, .99f, .94f, .035f)); // lifted, slightly warm blacks: the haze

        var smh = Get<ShadowsMidtonesHighlights>(profile);
        smh.shadows.Override(new Vector4(.97f, 1f, .94f, 0f));
        smh.highlights.Override(new Vector4(1f, .99f, .93f, 0f));

        var vignette = Get<Vignette>(profile);
        vignette.intensity.Override(.26f);
        vignette.smoothness.Override(.45f);
        vignette.color.Override(new Color(.05f, .045f, .03f));

        var grain = Get<FilmGrain>(profile);
        grain.type.Override(FilmGrainLookup.Medium3);
        grain.intensity.Override(.22f);
        grain.response.Override(.75f);

        var ca = Get<ChromaticAberration>(profile);
        ca.intensity.Override(.06f);

        var lens = Get<LensDistortion>(profile);
        lens.intensity.Override(-.04f); // wide-lens barrel, very slight
        lens.scale.Override(1.01f);

        EditorUtility.SetDirty(profile);
    }

    static T Get<T>(VolumeProfile profile) where T : VolumeComponent
    {
        if (!profile.TryGet<T>(out var component))
        {
            component = profile.Add<T>(true);
            component.name = typeof(T).Name;
            AssetDatabase.AddObjectToAsset(component, profile);
        }
        component.active = true;
        return component;
    }

    // ---------------------------------------------------------------- surfaces

    sealed class SurfaceDef
    {
        public string name;          // material asset name, also FrontRoomsSurfaces key
        public string texture;       // texture stem in Surfaces/Textures, or null for a plain colour
        public Vector2 tile;         // metres per texture repeat
        public bool meshUV;
        public Color tint = Color.white;
        public float bump = 1f, smooth = 1f, metallic, occlusion = .8f;
        public float macroTone = .3f, macroDirt = .2f, stain, wet, floorGrime, ceilingGrime;
        public float ceilingHeight = 2.9f;
        public Color stainColor = new Color(.42f, .31f, .16f);
        public string emission;      // emission texture stem
        public Color emissionColor = Color.black;
        public Vector4 st = new Vector4(1, 1, 0, 0); // texture scale/offset after the metre tile
        // Print layer (wallpaper sandwich, FrontRooms/Surface _FR_PRINT). With print set, the
        // texture stem is the PAPER: _BaseMap = <texture>_M (linear modulation), _N, _S paper-only;
        // _PrintTex = <print> (frame 0, R density, G cream, linear). Colours come from the palette.
        public string print;
        public Color inkGround, inkMid, inkDeep, inkCream;
        public float printAmount = 1f;
        // Hung paper (FrontRooms/Surface, research/wall_material), print materials only.
        // sheet = seam position in the print tile, pattern mismatch mm, lap mm, seam dirt;
        // seam = band half-width mm, ridge height mm, hairline mm, open chance;
        // strip = edgeshade, lot + wall tone, gloss, emboss;
        // wearSheen = dirt dull, damp dull, seam gloss, grime height jitter (m).
        public Vector4 sheet, seam, strip, wearSheen;
        public float substrate = 1f, substrateShade, embossShade;
        // Exit-sign lamp field (FrontRooms/Surface _FR_LAMP_FIELD): texture stem of the linear
        // field map (R lamp A, G lamp B, B DC pair, A transmission). Needs emission.
        public string lampField;
        // Door break (research/door_break/50_rethink.md 3.8, production P2): the _FR_DAMAGE onset mask's texture stem
        // (<stem>_O onset, <stem>_N normal) and the stage this material shows (0.25 M, 0.5 D1, 0.75 D2, 1 TORN).
        public string damage;
        public float damageStage;
        public Color damageFines = new Color(.38f, .25f, .13f);
        // the onset map's rect in leaf metres (z0, y0, 1/dz, 1/dy): the wood window Y 0.80..1.40; the steel leaf's (P3) its
        // window Y 0.50..1.22
        public Vector4 damageRect = new Vector4(.595f, .80f, 1f / .40f, 1f / .60f);
        public SurfaceDef Clone() => (SurfaceDef)MemberwiseClone();
    }

    // Door break stage materials (production P2, 50_rethink 3.8): each face surface a broken leaf can wear (the walnut
    // Door_Veneer, Red's 10-30 pick, and the Ward leaf's Prop_WoodLaminate) x the four damaged stages = 8 shared
    // materials, the face's own settings plus the onset mask. Shared by every damaged door (no MaterialPropertyBlock,
    // so the SRP batcher holds); the break's mirror lives in the object matrix, so one set serves both burst sides.
    // P3 (2026-10-30): + Door_Enamel, the hollow-metal leaf's face, with its own onset map (crazing, chips to the red-oxide-grey
    // primer: the fines colour) over the steel window. 12 shared materials.
    // RG7 A8 follow-ups (2026-12-05): + Prop_SteelBrown, the 8'0" reception leaves' dark bronze (their break base's face slot takes
    // the intact leaf's surface: FrontRoomsDoorBreakVisual.IsMapMemberFace), with the steel onset map over the same window (the A8
    // base shares the steel cassettes at their heights: Kit_DoorLeafBreak_ReceptionTall_DA.json window Z 0.60-0.995, Y 0.50-1.22;
    // its lite's frame starts 69 mm above) and its chips to a grey shop primer. 16 shared materials.
    static readonly string[] DoorBreakFaces = { "Door_Veneer", "Prop_WoodLaminate", "Door_Enamel", "Prop_SteelBrown" };
    static string DoorBreakOnset(string face) => face == "Door_Enamel" || face == "Prop_SteelBrown" ? "Door_Damage_Enamel" : "Door_Damage_Veneer";
    static readonly string[] DoorBreakStages = { "M", "D1", "D2", "TORN" };
    public static string DoorBreakStageMaterial(string face, int stage) => face + "_Damage_" + DoorBreakStages[Mathf.Clamp(stage, 0, 3)];

    static List<SurfaceDef> DoorBreakDefs()
    {
        var list = new List<SurfaceDef>();
        foreach (var face in DoorBreakFaces)
        {
            SurfaceDef baseDef = null;
            foreach (var d in SurfaceDefs) if (d.name == face) baseDef = d;
            if (baseDef == null) foreach (var d in ManifestDefs()) if (d.name == face) baseDef = d;
            if (baseDef == null) continue;
            for (var k = 0; k < DoorBreakStages.Length; k++)
            {
                var c = baseDef.Clone();
                c.name = DoorBreakStageMaterial(face, k);
                c.damage = DoorBreakOnset(face);
                c.damageStage = .25f * (k + 1);
                if (face == "Door_Enamel")
                {
                    // Stored as is in an sRGB colour, so the GPU gets (.059, .028, .013) = sRGB 69 46 30, blended at most 55 % into the
                    // paint: chips read as darker taupe paint. Red kept this look 12-05 (option A, keep) over the
                    // intended warm primer sRGB 142 118 96, which faded into the almond / grey paints (door_break_followups look 2).
                    c.damageFines = new Color(.270f, .181f, .117f);
                    c.damageRect = new Vector4(.595f, .50f, 1f / .40f, 1f / .72f);
                }
                else if (face == "Prop_SteelBrown")
                {
                    // a dark field coat goes on over a grey shop primer (a red-oxide or white one would ghost through it): linear
                    // 0.150 0.150 0.145, the A8 base's own Prop_SteelBrown palette primer entry (its grit and flakes) and the zone
                    // doors' leaf-wear chip; stored sRGB-encoded (sRGB 108 108 106: a Color is linearised on upload in this project)
                    c.damageFines = new Color(.4236f, .4236f, .4169f);
                    c.damageRect = new Vector4(.595f, .50f, 1f / .40f, 1f / .72f);
                }
                list.Add(c);
            }
        }
        return list;
    }

    /// <summary>Door break (production P2, P3): write only the door break's surfaces (the cut faces Door_CoreWood /
    /// Door_CoreStile / Door_CoreSteel / Door_CoreGypsum and the 16 stage materials), leaving every other material untouched. Tools and the
    /// break's film harness call it; SetUp writes them with the rest.</summary>
    public static void EnsureDoorBreakSurfaces()
    {
        var shader = Shader.Find("FrontRooms/Surface");
        if (shader == null) { Debug.LogError("[FrontRoomsRender] FrontRooms/Surface missing; door-break surfaces not written."); return; }
        Directory.CreateDirectory(SurfaceDir);
        var macro = Tex("MacroWear_M");
        var n = 0;
        foreach (var d in SurfaceDefs) if (d.name.StartsWith("Door_Core", System.StringComparison.Ordinal)) { WriteSurface(shader, macro, d); n++; }
        foreach (var d in DoorBreakDefs()) { WriteSurface(shader, macro, d); n++; }
        AssetDatabase.SaveAssets();
        Debug.Log("[FrontRoomsRender] door-break surfaces written: " + n);
    }

    // Level 0 print palettes (gen_surfaces.py LOBBY_PALETTE / COLD_PALETTE); Shift is the Lobby
    // run under its own tint. One paper and one print serve all three wallpapers.
    static Color Hex(string hex) => ColorUtility.TryParseHtmlString(hex, out var c) ? c : Color.magenta;
    // The print's four inks pulled a quarter of the way toward the print's mean ink colour (Red 2026-11-12 14:21:14, the Level 0 paper's
    // light-dark contrast -25 %: research/stairwell/80_stairwell_a_production.md 6.21; before: #D2C27C / #AC9A52 / #766A34 / #E3D594).
    static SurfaceDef LobbyPrint(SurfaceDef d) { d.texture = "Wallpaper_Paper"; d.print = "Wallpaper_Print_P"; d.inkGround = Hex("#CEBE78"); d.inkMid = Hex("#B1A059"); d.inkDeep = Hex("#8D8047"); d.inkCream = Hex("#DBCC8B"); return d; }
    // The same -25 % for the cold print (before: #AFC0B6 / #87998F / #56655E / #C5D3C9).
    static SurfaceDef ColdPrint(SurfaceDef d) { d.texture = "Wallpaper_Paper"; d.print = "Wallpaper_Print_P"; d.inkGround = Hex("#ABBCB2"); d.inkMid = Hex("#8D9F95"); d.inkDeep = Hex("#6D7C75"); d.inkCream = Hex("#BCCBC1"); return d; }

    static readonly SurfaceDef[] SurfaceDefs =
    {
        // Level 0 family: Lobby, Shift (stained), Exit (cold print run).
        // Wallpaper = paper x print (P0 of research/wallpaper_motion). The pre-split one-layer
        // textures (Wallpaper_Chevron, Wallpaper_Chevron_Cold) are test references only and live
        // outside Resources (Assets/Editor/Rendering/PrintP0/Ref), so builds do not ship them.
        LobbyPrint(new SurfaceDef { name = "L0_Wallpaper", tile = new Vector2(Roll, Roll * 1.5f), smooth = 2.2f, macroTone = .7f, macroDirt = .45f, stain = .24f, floorGrime = .8f, ceilingGrime = .5f, sheet = new Vector4(.35f, 4f, 13f, .5f), seam = new Vector4(10f, .6f, .8f, .1f), strip = new Vector4(.035f, .04f, .05f, .3f), wearSheen = new Vector4(.12f, .12f, .12f, .03f), substrate = .8f, substrateShade = 1.5f, embossShade = 2f }),
        LobbyPrint(new SurfaceDef { name = "L0_Wallpaper_Shift", tile = new Vector2(Roll, Roll * 1.5f), tint = new Color(.9f, .88f, .8f), bump = .8f, smooth = 1.7f, macroTone = .85f, macroDirt = .7f, stain = .55f, floorGrime = .9f, ceilingGrime = .85f, sheet = new Vector4(.35f, 6f, 13f, .8f), seam = new Vector4(12f, 1f, 1f, .6f), strip = new Vector4(.04f, .055f, .04f, .2f), wearSheen = new Vector4(.14f, .16f, .1f, .04f), substrate = 1.1f, substrateShade = 2.2f, embossShade = 1.6f }),
        new SurfaceDef { name = "L0_Carpet", texture = "Carpet_LoopPile", tile = Vector2.one, macroTone = .4f, macroDirt = .35f, wet = .55f },
        new SurfaceDef { name = "L0_Carpet_Shift", texture = "Carpet_LoopPile", tile = Vector2.one, tint = new Color(.92f, .9f, .84f), macroTone = .5f, macroDirt = .5f, wet = .85f },
        new SurfaceDef { name = "L0_Ceiling", texture = "Ceiling_Fissured", tile = new Vector2(FourFoot, FourFoot), macroTone = .25f, stain = .22f },
        new SurfaceDef { name = "L0_Ceiling_Shift", texture = "Ceiling_Fissured", tile = new Vector2(FourFoot, FourFoot), tint = new Color(.93f, .92f, .86f), macroTone = .45f, stain = .55f },
        ColdPrint(new SurfaceDef { name = "Exit_Wallpaper", tile = new Vector2(Roll, Roll * 1.5f), smooth = 2f, macroTone = .35f, macroDirt = .2f, floorGrime = .4f, ceilingGrime = .2f, stainColor = new Color(.30f, .34f, .32f), sheet = new Vector4(.35f, 3f, 13f, .3f), seam = new Vector4(10f, .6f, .8f, .1f), strip = new Vector4(.025f, .03f, .04f, .25f), wearSheen = new Vector4(.1f, .1f, .1f, .03f), substrate = .7f, substrateShade = 1.2f, embossShade = 1.6f }),
        new SurfaceDef { name = "Exit_Carpet", texture = "Carpet_LoopPile", tile = Vector2.one, tint = new Color(.66f, .72f, .74f), macroTone = .35f, wet = .3f },

        // Level 4 / Office.
        new SurfaceDef { name = "Office_Wall", texture = "Office_Drywall", tile = new Vector2(FourFoot, FourFoot), bump = .8f, macroTone = .3f, macroDirt = .2f, floorGrime = .4f, ceilingGrime = .2f },
        new SurfaceDef { name = "Office_Carpet", texture = "Office_CarpetTile", tile = new Vector2(FourFoot, FourFoot), bump = .8f, macroTone = .3f, macroDirt = .3f, wet = .15f },
        new SurfaceDef { name = "Office_Ceiling", texture = "Office_Ceiling2x2", tile = new Vector2(FourFoot, FourFoot), macroTone = .25f, stain = .3f },
        new SurfaceDef { name = "Office_Fabric", texture = "Office_CubicleFabric", tile = Vector2.one, meshUV = true, macroTone = .2f },
        new SurfaceDef { name = "Office_Louver", texture = "Office_Louver", tile = new Vector2(FourFoot * .5f, FourFoot * .5f), meshUV = true, metallic = .85f, macroTone = 0f, macroDirt = 0f, emission = "Office_Louver", emissionColor = new Color(1.6f, 1.55f, 1.4f) },
        new SurfaceDef { name = "Office_BlackedGlass", tint = new Color(.018f, .02f, .022f), smooth = .95f, macroTone = .1f },

        // Level ! / Run: a hospital corridor lit red by its exit signs.
        new SurfaceDef { name = "Run_Wall", texture = "Run_HospitalWall", tile = new Vector2(FourFoot, FourFoot), bump = .6f, macroTone = .25f, macroDirt = .25f, floorGrime = .45f, ceilingGrime = .15f },
        new SurfaceDef { name = "Run_Floor", texture = "Run_VCT", tile = new Vector2(FourFoot, FourFoot), macroTone = .2f, macroDirt = .35f },
        new SurfaceDef { name = "Run_Ceiling", texture = "Office_Ceiling2x2", tile = new Vector2(FourFoot, FourFoot), tint = new Color(1.04f, 1.04f, 1.04f), macroTone = .2f, stain = .2f },
        // The sign faces are quads whose U runs right-to-left as seen from the
        // front, so the print is flipped back with a -1 scale and +1 offset.
        // smooth .38: there is no mask, so the scale IS the smoothness (1.0 was a perfect mirror; glass/rt/11a M2).
        new SurfaceDef { name = "Run_ExitSign", texture = "Run_ExitSign", tile = new Vector2(.36f, .18f), meshUV = true, smooth = .38f, macroTone = 0f, macroDirt = 0f, emission = "Run_ExitSign", emissionColor = new Color(3.2f, 3.2f, 3.2f), st = new Vector4(-1, 1, 1, 0) },
        // The 1990 EXIT sign family (research/exit_sign/10_spec.md §6-§7; Kit_ExitSign*): white enamel
        // pan (tiling), the stamped frame + stencil plate (decal over the 0.346 x 0.212 face), and the red
        // diffuser behind the letter holes (decal over the 0.320 x 0.186 opening). Smoothness comes from
        // the masks (means .50 / .42 / .55): no mirrors. Emission only on the lit diffuser, shaped by the
        // lamp field; the _Dead copy has no emission keyword at all.
        // The diffuser gives the room's light back red only, as a red sheet over a white box does: metallic 1
        // with a red tint (G/B x .05 linear) turns its reflection into the albedo's red, and smooth .3 makes it
        // frosted (.17). A plain dielectric sent a white sheen back, and under room light the lit letters went
        // salmon (hue 13.6, sat .54 at 3 m; research/exit_sign/60_fix1.md, exit_sign_fix1).
        new SurfaceDef { name = "ExitSign_Housing", texture = "ExitSign_Enamel", tile = new Vector2(.40f, .40f), meshUV = true, macroTone = .04f, macroDirt = .04f },
        new SurfaceDef { name = "ExitSign_Face", texture = "ExitSign_Face", tile = new Vector2(.346f, .212f), meshUV = true, macroTone = 0f, macroDirt = .03f },
        new SurfaceDef { name = "ExitSign_Diffuser", texture = "ExitSign_Diffuser", tile = new Vector2(.320f, .186f), meshUV = true, tint = new Color(1f, .248f, .248f), smooth = .3f, metallic = 1f, macroTone = 0f, macroDirt = 0f, emission = "ExitSign_Diffuser", emissionColor = new Color(3.2f, .013f, .006f), lampField = "ExitSign_Diffuser_F" },
        new SurfaceDef { name = "ExitSign_Diffuser_Dead", texture = "ExitSign_Diffuser", tile = new Vector2(.320f, .186f), meshUV = true, tint = new Color(1f, .248f, .248f), smooth = .3f, metallic = 1f, macroTone = 0f, macroDirt = 0f },

        // Hunter B "Night Shift", the Relay's body (research/hunter/production_b/10_plan.md section 1.4): mesh-UV atlases on a
        // moving body, so every world-projected term (macro tone and dirt, stains, damp, floor and ceiling grime) is 0.
        // The lens glows only through the body's property block (black at rest, so the _EMISSION variant stays in builds).
        // Sheen and per-texel metal (_FR_SHEEN) are set by FrontRoomsCreatureImport after this runs.
        new SurfaceDef { name = "Creature_TwillSpruce", texture = "Creature_TwillSpruce", tile = Vector2.one, meshUV = true, occlusion = 1f, macroTone = 0f, macroDirt = 0f },
        new SurfaceDef { name = "Creature_LensOpal", texture = "Creature_LensOpal", tile = Vector2.one, meshUV = true, occlusion = 1f, macroTone = 0f, macroDirt = 0f, emission = "Creature_LensOpal", emissionColor = Color.black },
        new SurfaceDef { name = "Creature_TapeSilver", texture = "Creature_TapeSilver", tile = Vector2.one, meshUV = true, occlusion = 1f, macroTone = 0f, macroDirt = 0f },

        // Shared construction.
        // Door wood (Red 2026-10-30: option 4, plain-sliced walnut, book match, satin lacquer, 15 % lighter; textures from
        // Tools/lookdev/gen_door_wood.py, research/door_wood/40_for_red.md). One leaf tile covers a whole leaf (no
        // repeat); the frame stock matches it: V grain for Kit_DoorFrame_Wood* (swapped from Prop_WoodWalnut at spawn),
        // U grain for the title double door's casing (FrontRoomsDoubleDoorKit, U along the casing).
        new SurfaceDef { name = "Door_Veneer", texture = "DoorVeneer", tile = new Vector2(1.25f, 2.75f), meshUV = true, macroTone = .08f, macroDirt = .08f },
        new SurfaceDef { name = "Door_Frame", texture = "DoorFrame", tile = new Vector2(.5f, 2f), meshUV = true, macroTone = .08f, macroDirt = .08f },
        new SurfaceDef { name = "Door_FrameU", texture = "DoorFrameU", tile = new Vector2(2f, .5f), meshUV = true, macroTone = .08f, macroDirt = .08f },
        // Door break cut faces (research/door_break/50_rethink.md 3.8; Tools/door_break/make_core_textures.py), metre mesh UVs
        // (U = depth across the 44 mm leaf, V along the grain): the five-ply cross-section strip (walnut veneer, glue,
        // crossband, fine and coarse particleboard), the hardwood stile's long-fibre split face, and the hollow-metal leaf's
        // seam (18 ga skin, primer, kraft honeycomb; P3).
        new SurfaceDef { name = "Door_CoreWood", texture = "Door_CoreWood", tile = new Vector2(.044f, .5f), meshUV = true, macroTone = .08f, macroDirt = .06f },
        new SurfaceDef { name = "Door_CoreStile", texture = "Door_CoreStile", tile = new Vector2(.05f, .25f), meshUV = true, macroTone = .06f, macroDirt = .05f },
        new SurfaceDef { name = "Door_CoreSteel", texture = "Door_CoreSteel", tile = new Vector2(.044f, .25f), meshUV = true, macroTone = .06f, macroDirt = .05f },
        // P3 (2026-10-30): the broken gypsum core behind a frame's anchors (the steel break's crumbs; random metric UV offsets)
        new SurfaceDef { name = "Door_CoreGypsum", texture = "Door_CoreGypsum", tile = new Vector2(.05f, .05f), meshUV = true, macroTone = .04f, macroDirt = .04f },
        new SurfaceDef { name = "Painted_Metal", texture = "PaintedMetal", tile = Vector2.one, meshUV = true, macroTone = .15f, macroDirt = .15f },
        // D1.6 (RD10, d16/10_design.md sec. 9): the steel leaf's almond enamel (PaintedMetal textures, mean albedo sRGB 214/207/185 =
        // luminance 0.65, mean smoothness 0.50; fix 1: x1.16 over 05's 205/197/176 so a locked door keeps +1 stop over the
        // veneer door in a dim Level 0 cell, T6), the key tags' and number plates' printed tokens (Courier Prime atlas, 10 x 10),
        // the engraved door signs (2 x 2 atlas), and the door and key hardware's satin chrome (US26D: the kits' polished
        // Prop_Chrome reads black with nothing to reflect), and the key's worn satin brass (smoothness 0.45; Prop_Brass at 0.6 reads
        // near black held flat to the lens), and the door plates' brushed stainless (US32D; metallic .45 stands in for the brushed
        // grain's wide scatter: a metal-1 plate at the foot of a door reflects only the carpet and reads 3 stops under the leaf).
        // Atlas cells are picked per renderer (MaterialPropertyBlock _BaseMap_ST).
        new SurfaceDef { name = "Door_Enamel", texture = "PaintedMetal", tile = Vector2.one, meshUV = true, tint = new Color(1.129f, 1.116f, 1.079f), smooth = .957f, macroTone = .12f, macroDirt = .12f },
        new SurfaceDef { name = "Prop_KeyTagNo", texture = "Prop_KeyTagNo", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = .03f },
        new SurfaceDef { name = "Prop_SignEngraved", texture = "Prop_SignEngraved", tile = Vector2.one, meshUV = true, macroTone = .02f, macroDirt = .04f },
        new SurfaceDef { name = "Prop_ChromeSatin", tint = new Color(.80f, .80f, .80f), smooth = .50f, metallic = 1f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_BrassSatin", tint = new Color(.69f, .541f, .29f), smooth = .45f, metallic = 1f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_StainlessSatin", tint = new Color(.85f, .85f, .85f), smooth = .45f, metallic = .45f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Troffer_Lens", texture = "TrofferLens", tile = new Vector2(FourFoot * .5f, FourFoot), meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "TrofferLens", emissionColor = new Color(2.2f, 2.1f, 1.8f) },
        new SurfaceDef { name = "Troffer_Lens_Cool", texture = "TrofferLens", tile = new Vector2(FourFoot * .5f, FourFoot), meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "TrofferLens", emissionColor = new Color(1.989f, 2.121f, 2.210f) },
        new SurfaceDef { name = "Cove_Base", tint = new Color(.23f, .19f, .14f), smooth = .38f, macroTone = .2f },

        // Prop kit slots (Tools/Blender/frontrooms_kit): CC0 scans packed by
        // Tools/lookdev/import_cc0_textures.py, regraded to the measured
        // targets in research/10_synthesis.md §5.2. Mesh UVs are in metres,
        // so tile = the scan's physical size. Painted steel is dielectric.
        new SurfaceDef { name = "Prop_WoodCherry", texture = "Prop_WoodCherry", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_WoodOak", texture = "Prop_WoodOak", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_WoodTeak", texture = "Prop_WoodTeak", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_WoodDark", texture = "Prop_WoodDark", tile = new Vector2(2.0f, 2.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_WoodEbony", texture = "Prop_WoodEbony", tile = new Vector2(2.0f, 2.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_WoodWalnut", texture = "Prop_WoodWalnut", tile = new Vector2(1.8f, 1.8f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_WoodLaminate", texture = "Prop_WoodLaminate", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_Plywood", texture = "Prop_Plywood", tile = new Vector2(0.5f, 0.5f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_Chipboard", texture = "Prop_Chipboard", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_PinePallet", texture = "Prop_PinePallet", tile = new Vector2(1.4f, 1.4f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.15f, macroDirt = 0.2f },
        new SurfaceDef { name = "Prop_Studs", texture = "Prop_Studs", tile = new Vector2(0.5f, 0.5f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_LaminateBeige", tint = new Color(.71f, .64f, .51f), smooth = 0.43f, metallic = 0.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_PlasticBeige", texture = "Prop_PlasticBeige", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.1f, macroDirt = 0.1f },
        new SurfaceDef { name = "Prop_PlasticWhite", texture = "Prop_PlasticWhite", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.1f, macroDirt = 0.1f },
        new SurfaceDef { name = "Prop_PlasticBlack", texture = "Prop_PlasticBlack", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0f, macroDirt = 0.05f },
        new SurfaceDef { name = "Prop_PlasticGrey", texture = "Prop_PlasticGrey", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.04f, macroDirt = 0.05f },
        new SurfaceDef { name = "Prop_Rubber", tint = new Color(0.02f, 0.02f, 0.02f), smooth = 0.15f, metallic = 0.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_SteelPutty", texture = "Prop_SteelPutty", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.1f, macroDirt = 0.1f },
        new SurfaceDef { name = "Prop_SteelBrown", texture = "Prop_SteelBrown", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.06f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_SteelBlack", texture = "Prop_SteelBlack", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.04f, macroDirt = 0.06f },
        new SurfaceDef { name = "Prop_Aluminium", texture = "Prop_Aluminium", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 1.0f, bump = 1.0f, macroTone = 0f, macroDirt = 0.06f },
        new SurfaceDef { name = "Prop_Chrome", tint = new Color(0.847f, 0.847f, 0.847f), smooth = 0.85f, metallic = 1.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_Brass", tint = new Color(0.69f, 0.541f, 0.29f), smooth = 0.6f, metallic = 1.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        // W2 fixes 1-2 (2026-10-22): two torchiere-only finishes (research/office_and_film/w2_props/20_build.md sec. 12, 14).
        // Prop_BrassPolished: polished, lacquered brass (Sears 1993 p.319 N), hue set after the grade; Prop_Brass reads bronze on a
        // vertical pole in the game's rooms. Prop_FrostedGlass: the opaque satin-etched bowl, no normal map.
        new SurfaceDef { name = "Prop_BrassPolished", tint = new Color(0.95f, 0.72f, 0.32f), smooth = 0.72f, metallic = 1.0f, occlusion = 1f, meshUV = true, macroTone = 0f, macroDirt = 0f },
        new SurfaceDef { name = "Prop_FrostedGlass", tint = new Color(0.92f, 0.905f, 0.87f), smooth = 0.68f, metallic = 0.0f, occlusion = 1f, meshUV = true, macroTone = .03f, macroDirt = .03f },
        new SurfaceDef { name = "Prop_FabricCubicle", texture = "Prop_FabricCubicle", tile = new Vector2(0.27f, 0.27f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.12f, macroDirt = 0.12f },
        new SurfaceDef { name = "Prop_FabricBeige", texture = "Prop_FabricBeige", tile = new Vector2(0.27f, 0.27f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_FabricChair", texture = "Prop_FabricChair", tile = new Vector2(0.27f, 0.27f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.03f, macroDirt = 0.04f },
        new SurfaceDef { name = "Prop_FabricTeal", texture = "Prop_FabricTeal", tile = new Vector2(0.27f, 0.27f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_FabricCharcoal", texture = "Prop_FabricCharcoal", tile = new Vector2(0.27f, 0.27f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_FabricNavy", texture = "Prop_FabricNavy", tile = new Vector2(0.27f, 0.27f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_VelvetPink", texture = "Prop_VelvetPink", tile = new Vector2(0.28f, 0.28f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_FabricFloral", texture = "Prop_FabricFloral", tile = new Vector2(0.5f, 0.5f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.08f, macroDirt = 0.08f },
        new SurfaceDef { name = "Prop_Vinyl", texture = "Prop_Vinyl", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.03f, macroDirt = 0.04f },
        new SurfaceDef { name = "Prop_GlassCRT", tint = new Color(0.059f, 0.078f, 0.071f), smooth = 0.84f, metallic = 0.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_Cardboard", texture = "Prop_Cardboard", tile = new Vector2(1.0f, 1.0f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0.15f, macroDirt = 0.15f },
        new SurfaceDef { name = "Prop_TapeBlue", texture = "Prop_TapeBlue", tile = new Vector2(0.3f, 0.3f), meshUV = true, metallic = 0.0f, bump = 1.0f, macroTone = 0f, macroDirt = 0.04f },
        new SurfaceDef { name = "Prop_Paper", tint = new Color(0.863f, 0.847f, 0.8f), smooth = 0.24f, metallic = 0.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_LampShade", tint = new Color(0.886f, 0.847f, 0.753f), smooth = 0.1f, metallic = 0.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        new SurfaceDef { name = "Prop_Ceramic", tint = new Color(0.353f, 0.227f, 0.141f), smooth = 0.8f, metallic = 0.0f, meshUV = true, macroTone = .05f, macroDirt = .06f },
        // Round-1 requests: non-metallic finishes, coloured plastics, emissive
        // indicators (emission without a map: emission = ""), and decal sets.
        new SurfaceDef { name = "Prop_PVCEdge", tint = new Color(.10f, .07f, .05f), smooth = .55f, meshUV = true, macroTone = 0f, macroDirt = .05f },
        new SurfaceDef { name = "Prop_Backer", texture = "Prop_Cardboard", tile = Vector2.one, meshUV = true, tint = new Color(.62f, .52f, .42f), macroTone = .1f, macroDirt = .1f },
        new SurfaceDef { name = "Prop_SteelAlmond", texture = "Prop_SteelPutty", tile = Vector2.one, meshUV = true, tint = new Color(1.04f, .98f, .86f), macroTone = .1f, macroDirt = .1f },
        new SurfaceDef { name = "Prop_PlasticPutty", texture = "Prop_PlasticBeige", tile = Vector2.one, meshUV = true, tint = new Color(.82f, .80f, .74f), macroTone = .08f, macroDirt = .08f },
        new SurfaceDef { name = "Prop_Hardboard", texture = "Prop_Chipboard", tile = Vector2.one, meshUV = true, tint = new Color(.55f, .40f, .30f), bump = .3f, macroTone = .1f, macroDirt = .1f },
        new SurfaceDef { name = "Prop_PlasticRed", tint = new Color(.55f, .06f, .05f), smooth = .5f, meshUV = true, macroTone = 0f, macroDirt = .04f },
        new SurfaceDef { name = "Prop_PlasticBlue", tint = new Color(.06f, .16f, .45f), smooth = .5f, meshUV = true, macroTone = 0f, macroDirt = .04f },
        new SurfaceDef { name = "Prop_CeramicGlaze", tint = new Color(.86f, .85f, .80f), smooth = .85f, meshUV = true, macroTone = 0f, macroDirt = .04f },
        new SurfaceDef { name = "Prop_FoamPU", tint = new Color(.03f, .03f, .03f), smooth = .25f, meshUV = true, macroTone = 0f, macroDirt = .03f },
        new SurfaceDef { name = "Prop_LEDGreen", tint = new Color(.05f, .3f, .08f), smooth = .7f, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "", emissionColor = new Color(.2f, 2.2f, .35f) },
        new SurfaceDef { name = "Prop_LEDAmber", tint = new Color(.3f, .15f, .02f), smooth = .7f, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "", emissionColor = new Color(2.2f, 1.1f, .1f) },
        new SurfaceDef { name = "Prop_LEDRed", tint = new Color(.3f, .03f, .02f), smooth = .7f, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "", emissionColor = new Color(2.2f, .12f, .08f) },
        new SurfaceDef { name = "Prop_LCD", tint = new Color(.45f, .50f, .38f), smooth = .6f, meshUV = true, macroTone = 0f, macroDirt = .03f },
        new SurfaceDef { name = "Prop_PhoneKeys", texture = "Prop_PhoneKeys", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = .04f },
        new SurfaceDef { name = "Prop_VendingHeader", texture = "Prop_VendingHeader", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "Prop_VendingHeader", emissionColor = new Color(1.6f, 1.5f, 1.4f) },
        new SurfaceDef { name = "Prop_LampShadeLit", tint = new Color(.95f, .88f, .70f), smooth = .1f, meshUV = true, macroTone = 0f, macroDirt = .05f, emission = "", emissionColor = new Color(1.4f, 1.1f, .65f) },
        new SurfaceDef { name = "Prop_BulbLit", tint = new Color(1f, .95f, .85f), smooth = .3f, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "", emissionColor = new Color(4f, 3.5f, 2.6f) },
        new SurfaceDef { name = "Prop_ScreenCRT", texture = "Prop_ScreenCRT", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = 0f },
        new SurfaceDef { name = "Prop_ScreenCRT_On", texture = "Prop_ScreenCRT", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "Prop_ScreenCRT", emissionColor = new Color(1.3f, 1.15f, .9f) },
        new SurfaceDef { name = "Prop_VendingFront", texture = "Prop_VendingFront", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = 0f, emission = "Prop_VendingFront", emissionColor = new Color(1.5f, 1.45f, 1.3f) },
        new SurfaceDef { name = "Prop_CopierPanel", texture = "Prop_CopierPanel", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = .05f },
        new SurfaceDef { name = "Prop_KeyboardKeys", texture = "Prop_KeyboardKeys", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = .05f },
        new SurfaceDef { name = "Prop_Label", texture = "Prop_Label", tile = Vector2.one, meshUV = true, macroTone = 0f, macroDirt = 0f },
        // Q16 evacuation placard: the printed sheet (research/placard/10_spec.md §3.1). The phosphor legend's mask is the
        // emission map; FrontRoomsPlacardGlow drives _EmissionColor on one instance per placard (black at rest, so the
        // _EMISSION variant stays in builds). Matte offset print; the lens carries the sheen. No macro stain on the print.
        new SurfaceDef { name = "Prop_EvacPlan", texture = "Prop_EvacPlan", tile = Vector2.one, meshUV = true, smooth = .15f, macroTone = 0f, macroDirt = .02f, emission = "Prop_EvacPlan", emissionColor = Color.black },
        // Q16: the placard's snap frame, clean clear-anodised satin aluminium (placard 35_fix.md §4). Its own slot, so the
        // shared Prop_Aluminium (macro dirt, occlusion 0.8, albedo 0.72) stays as it is on every other kit.
        new SurfaceDef { name = "Prop_AluminiumAnodised", tint = new Color(.91f, .92f, .92f), smooth = .62f, metallic = 1f, occlusion = 1f, meshUV = true, macroTone = 0f, macroDirt = 0f },
        // Level transitions (production 2026-10-22; FrontRoomsTransitionKit). Frame: the satin binder bar on every border
        // line (Prop_Aluminium's maps, darker and less glossy than mill finish at grazing angles).
        new SurfaceDef { name = "Trans_AluminiumSatin", texture = "Prop_Aluminium", tile = Vector2.one, meshUV = true, tint = new Color(.80f, .80f, .78f), smooth = .80f, metallic = 1f, macroTone = 0f, macroDirt = .06f },
        // Renovation (Tools/lookdev/gen_transition_surfaces.py; tiles divide 192 m). Wall stages, world-projected.
        new SurfaceDef { name = "Office_Wall_Fresh", texture = "Wall_FreshPaint", tile = new Vector2(1.2f, 1.2f), bump = .8f, macroTone = .10f, macroDirt = .05f, floorGrime = .10f, ceilingGrime = .03f },
        new SurfaceDef { name = "Office_Wall_CutIn", texture = "Wall_CutIn", tile = new Vector2(1.2f, 1.2f), bump = .8f, macroTone = .10f, macroDirt = .05f, floorGrime = .10f, ceilingGrime = .03f },
        new SurfaceDef { name = "Wall_Primer", texture = "Wall_Primer", tile = new Vector2(2.4f, 2.4f), bump = .9f, macroTone = .10f, macroDirt = .08f, floorGrime = .18f, ceilingGrime = .05f },
        new SurfaceDef { name = "Wall_Stripped", texture = "Wall_Stripped", tile = new Vector2(2.4f, 2.4f), bump = 1f, macroTone = .25f, macroDirt = .22f, floorGrime = .40f, ceilingGrime = .30f },
        new SurfaceDef { name = "Wall_Compound", texture = "Wall_Compound", tile = new Vector2(1.2f, 1.2f), bump = .9f, macroTone = .06f, macroDirt = .06f, floorGrime = .15f },
        new SurfaceDef { name = "Paper_Backing", texture = "Paper_Backing", tile = new Vector2(.6f, .6f), bump = .7f, macroTone = .15f, macroDirt = .10f },
        // The torn paper on the floor and the strips peeled off the wall are today's Level 0 paper: L0_Wallpaper's print
        // sandwich (Wallpaper_Paper + Wallpaper_Print_P, the live _FR_Print through the print driver's globals) on mesh UVs,
        // with its hung-paper numbers (wall_material, 2026-10-30).
        // The scraps carry no wall grime (they lie on the floor); the peel keeps the wall's.
        LobbyPrint(new SurfaceDef { name = "Paper_Scrap", tile = new Vector2(Roll, Roll * 1.5f), meshUV = true, bump = .8f, macroTone = .45f, macroDirt = .3f, stain = .18f, sheet = new Vector4(.35f, 4f, 13f, .5f), seam = new Vector4(10f, .6f, .8f, .1f), strip = new Vector4(.035f, .04f, .05f, .3f), wearSheen = new Vector4(.12f, .12f, .12f, .03f), substrate = .8f, substrateShade = 1.5f, embossShade = 2f }),
        LobbyPrint(new SurfaceDef { name = "Paper_Peel", tile = new Vector2(Roll, Roll * 1.5f), meshUV = true, bump = .8f, macroTone = .45f, macroDirt = .3f, stain = .18f, floorGrime = .6f, ceilingGrime = .5f, sheet = new Vector4(.35f, 4f, 13f, .5f), seam = new Vector4(10f, .6f, .8f, .1f), strip = new Vector4(.035f, .04f, .05f, .3f), wearSheen = new Vector4(.12f, .12f, .12f, .03f), substrate = .8f, substrateShade = 1.5f, embossShade = 2f }),
        // Floor and ceiling at a renovated crossing.
        new SurfaceDef { name = "Slab_Adhesive", texture = "Slab_Adhesive", tile = new Vector2(2.4f, 2.4f), bump = 1f, macroTone = .30f, macroDirt = .30f },
        new SurfaceDef { name = "Office_Ceiling_New", texture = "Office_Ceiling2x2", tile = new Vector2(1.2f, 1.2f), tint = new Color(1.06f, 1.06f, 1.06f), macroTone = .06f, macroDirt = .02f },
        new SurfaceDef { name = "L0_CeilingTile_Loose", texture = "Ceiling_Fissured", tile = new Vector2(1.2f, 1.2f), meshUV = true, macroTone = .25f, stain = .22f },
        new SurfaceDef { name = "Office_CarpetTile_Loose", texture = "Office_CarpetTile", tile = new Vector2(1.2f, 1.2f), meshUV = true, bump = .8f, macroTone = .10f, macroDirt = .10f },
        new SurfaceDef { name = "Plenum_Dark", tint = new Color(.055f, .052f, .048f), smooth = .12f, macroTone = .3f, macroDirt = .2f },
        new SurfaceDef { name = "Chalk_Blue", tint = new Color(.40f, .50f, .64f), smooth = .05f, macroTone = .2f, macroDirt = .1f },
        // Work-prop slots (Tools/Blender/frontrooms_kit/assets/trans_*.py).
        new SurfaceDef { name = "Prop_Compound", texture = "Wall_Compound", tile = new Vector2(.6f, .6f), meshUV = true, bump = .8f, macroTone = .04f, macroDirt = .05f },
        new SurfaceDef { name = "Prop_PaintWet", tint = new Color(.64f, .65f, .59f), smooth = .78f, meshUV = true, macroTone = 0f, macroDirt = 0f },
        new SurfaceDef { name = "Prop_RollerNap", texture = "Prop_RollerNap", tile = new Vector2(.15f, .15f), meshUV = true, bump = 1f, macroTone = .04f, macroDirt = .05f },
        new SurfaceDef { name = "Prop_Canvas", texture = "Prop_Canvas", tile = new Vector2(1f, 1f), meshUV = true, bump = 1f, macroTone = .06f, macroDirt = .08f },
        new SurfaceDef { name = "Prop_TapeBeige", texture = "Prop_TapeBeige", tile = new Vector2(.15f, .15f), meshUV = true, bump = .7f, macroTone = .02f, macroDirt = .04f },
    };

    /// <summary>The level-transition surfaces (FrontRoomsTransitionKit), regenerated alone by EnsureTransitionSurfaces.</summary>
    static readonly string[] TransitionSurfaces =
    {
        "Trans_AluminiumSatin", "Office_Wall_Fresh", "Office_Wall_CutIn", "Wall_Primer", "Wall_Stripped", "Wall_Compound", "Paper_Backing",
        "Paper_Scrap", "Paper_Peel", "Slab_Adhesive", "Office_Ceiling_New", "L0_CeilingTile_Loose", "Office_CarpetTile_Loose", "Plenum_Dark",
        "Chalk_Blue", "Prop_Compound", "Prop_PaintWet", "Prop_RollerNap", "Prop_Canvas", "Prop_TapeBeige",
    };

    /// <summary>
    /// Write only the level-transition materials from their rows (the same code as EnsureSurfaces), leaving every other
    /// material untouched. Tools: FrontRoomsTransitionAssets.Prepare.
    /// </summary>
    public static int EnsureTransitionSurfaces()
    {
        Directory.CreateDirectory(SurfaceDir);
        var shader = Shader.Find("FrontRooms/Surface");
        if (shader == null) { Debug.LogError("[FrontRoomsRender] FrontRooms/Surface shader is missing."); return 0; }
        var macro = Tex("MacroWear_M");
        var names = new HashSet<string>(TransitionSurfaces);
        var n = 0;
        foreach (var d in SurfaceDefs)
            if (names.Contains(d.name)) { WriteSurface(shader, macro, d); n++; }
        AssetDatabase.SaveAssets();
        return n;
    }

    // Transparent prop slots use URP Lit (FrontRooms/Surface is opaque).
    static readonly (string name, Color color, float smooth)[] GlassDefs =
    {
        ("Prop_Glass", new Color(.82f, .88f, .88f, .16f), .92f),
        ("Prop_BottleBlue", new Color(.36f, .58f, .80f, .42f), .9f),
        ("Prop_LensNonGlare", new Color(0f, 0f, 0f, .04f), .55f),   // Q16: the placard's 1 mm non-glare lens (placard 10_spec §3.2)
    };

    static void EnsureCutoutMaterials()
    {
        // Prop_StencilBlack: spray stencil on crates; RGBA art, alpha-clipped.
        var shader = Shader.Find("Universal Render Pipeline/Lit");
        if (shader == null) return;
        var path = SurfaceDir + "/Prop_StencilBlack.mat";
        var m = AssetDatabase.LoadAssetAtPath<Material>(path);
        if (m == null) { m = new Material(shader) { name = "Prop_StencilBlack" }; AssetDatabase.CreateAsset(m, path); }
        m.shader = shader;
        m.SetTexture("_BaseMap", TexOptional("Prop_StencilBlack_A"));
        m.SetColor("_BaseColor", Color.white);
        m.SetFloat("_AlphaClip", 1f);
        m.SetFloat("_Cutoff", .5f);
        m.SetFloat("_Smoothness", .2f);
        m.EnableKeyword("_ALPHATEST_ON");
        m.renderQueue = (int)UnityEngine.Rendering.RenderQueue.AlphaTest;
        EditorUtility.SetDirty(m);
    }

    static void EnsureGlassMaterials()
    {
        var shader = Shader.Find("Universal Render Pipeline/Lit");
        if (shader == null) return;
        foreach (var (name, color, smooth) in GlassDefs)
        {
            var path = SurfaceDir + "/" + name + ".mat";
            var m = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (m == null)
            {
                m = new Material(shader) { name = name };
                AssetDatabase.CreateAsset(m, path);
            }
            m.shader = shader;
            m.SetFloat("_Surface", 1f);
            m.SetFloat("_Blend", 0f);
            m.SetFloat("_SrcBlend", (float)UnityEngine.Rendering.BlendMode.SrcAlpha);
            m.SetFloat("_DstBlend", (float)UnityEngine.Rendering.BlendMode.OneMinusSrcAlpha);
            m.SetFloat("_ZWrite", 0f);
            m.SetFloat("_Smoothness", smooth);
            m.SetColor("_BaseColor", color);
            m.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
            m.renderQueue = (int)UnityEngine.Rendering.RenderQueue.Transparent;
            m.SetShaderPassEnabled("DepthOnly", false);
            if (name == "Prop_LensNonGlare")
            {
                // A black base at alpha 0.04 that keeps its full specular (URP "Preserve Specular Lighting": the ROP
                // multiply moves into the shader). out = specular + dst x 0.96: the lens takes ~4 % and adds only its
                // sheen, so it can never veil the paper. No shadow caster: a shadowing lamp would print the lens's
                // shadow onto the sheet 1 mm below (placard 10_spec §3.2).
                m.SetFloat("_BlendModePreserveSpecular", 1f);
                m.SetFloat("_SrcBlend", (float)UnityEngine.Rendering.BlendMode.One);
                m.SetFloat("_SrcBlendAlpha", (float)UnityEngine.Rendering.BlendMode.One);
                m.SetFloat("_DstBlendAlpha", (float)UnityEngine.Rendering.BlendMode.OneMinusSrcAlpha);
                m.EnableKeyword("_ALPHAPREMULTIPLY_ON");
                m.SetOverrideTag("RenderType", "Transparent");
                m.SetShaderPassEnabled("ShadowCaster", false);
            }
            EditorUtility.SetDirty(m);
        }
    }

    static void EnsureSurfaces()
    {
        Directory.CreateDirectory(SurfaceDir);
        var shader = Shader.Find("FrontRooms/Surface");
        if (shader == null)
        {
            Debug.LogError("[FrontRoomsRender] FrontRooms/Surface shader is missing; surface materials were not generated.");
            return;
        }
        var macro = Tex("MacroWear_M");
        var defs = new List<SurfaceDef>(SurfaceDefs);
        defs.AddRange(ManifestDefs());
        defs.AddRange(DoorBreakDefs());
        foreach (var d in defs) WriteSurface(shader, macro, d);
    }

    static void WriteSurface(Shader shader, Texture macro, SurfaceDef d)
    {
        {
            var path = SurfaceDir + "/" + d.name + ".mat";
            var m = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (m == null)
            {
                m = new Material(shader) { name = d.name };
                AssetDatabase.CreateAsset(m, path);
            }
            m.shader = shader;
            if (d.texture != null)
            {
                m.SetTexture("_BaseMap", Tex(d.texture + (d.print != null ? "_M" : "_A")));
                m.SetTexture("_BumpMap", TexOptional(d.texture + "_N"));
                m.SetTexture("_MaskMap", TexOptional(d.texture + "_S"));
            }
            else
            {
                m.SetTexture("_BaseMap", null);
                m.SetTexture("_BumpMap", null);
                m.SetTexture("_MaskMap", null);
            }
            m.SetColor("_BaseColor", d.tint);
            m.SetTextureScale("_BaseMap", new Vector2(d.st.x, d.st.y));
            m.SetTextureOffset("_BaseMap", new Vector2(d.st.z, d.st.w));
            m.SetVector("_TileSize", new Vector4(d.tile.x <= 0 ? 1 : d.tile.x, d.tile.y <= 0 ? 1 : d.tile.y, 0, 0));
            m.SetFloat("_BumpScale", d.bump);
            m.SetFloat("_Smoothness", d.smooth);
            m.SetFloat("_Metallic", d.metallic);
            m.SetFloat("_OcclusionStrength", d.occlusion);
            m.SetTexture("_MacroMap", macro);
            m.SetFloat("_MacroTone", d.macroTone);
            m.SetFloat("_MacroDirt", d.macroDirt);
            m.SetColor("_StainColor", d.stainColor);
            m.SetFloat("_StainStrength", d.stain);
            m.SetFloat("_WetStrength", d.wet);
            m.SetFloat("_FloorGrime", d.floorGrime);
            m.SetFloat("_CeilingGrime", d.ceilingGrime);
            m.SetFloat("_CeilingHeight", d.ceilingHeight);
            m.SetFloat("_MeshUV", d.meshUV ? 1f : 0f);
            if (d.meshUV) m.EnableKeyword("_FR_MESH_UV"); else m.DisableKeyword("_FR_MESH_UV");
            ApplyPrint(m, d);
            if (d.emission != null)
            {
                // emission = "" glows the tint colour without a map (LEDs, lit shades).
                m.SetTexture("_EmissionMap", d.emission.Length == 0 ? null : Tex(d.emission + "_E"));
                m.SetColor("_EmissionColor", d.emissionColor);
                m.SetFloat("_UseEmission", 1f);
                m.EnableKeyword("_EMISSION");
                m.globalIlluminationFlags = MaterialGlobalIlluminationFlags.RealtimeEmissive;
            }
            else
            {
                m.SetFloat("_UseEmission", 0f);
                m.DisableKeyword("_EMISSION");
            }
            // Exit-sign lamp field: written only where it is used, so other materials stay untouched.
            if (d.lampField != null && d.emission != null)
            {
                m.SetTexture("_LampFieldMap", Tex(d.lampField));
                m.SetVector("_LampField", new Vector4(1f, 1f, 0f, 0f));
                m.SetFloat("_UseLampField", 1f);
                m.EnableKeyword("_FR_LAMP_FIELD");
            }
            else if (m.IsKeywordEnabled("_FR_LAMP_FIELD"))
            {
                m.SetTexture("_LampFieldMap", null);
                m.SetFloat("_UseLampField", 0f);
                m.DisableKeyword("_FR_LAMP_FIELD");
            }
            // Door break onset mask: written only on the stage materials, so other materials stay untouched.
            if (d.damage != null)
            {
                m.SetTexture("_FR_DamageMap", Tex(d.damage + "_O"));
                m.SetTexture("_FR_DamageNormal", Tex(d.damage + "_N"));
                m.SetFloat("_FR_DamageStage", d.damageStage);
                m.SetVector("_FR_DamageRect", d.damageRect);
                m.SetColor("_FR_DamageFines", d.damageFines);
                m.SetFloat("_UseDamage", 1f);
                m.EnableKeyword("_FR_DAMAGE");
            }
            else if (m.IsKeywordEnabled("_FR_DAMAGE"))
            {
                m.SetFloat("_UseDamage", 0f);
                m.DisableKeyword("_FR_DAMAGE");
            }
            EditorUtility.SetDirty(m);
        }
    }

    /// <summary>
    /// The print layer: keyword, frame 0 and palette, or all of it off. Every material gets the
    /// properties written, so regeneration always leaves the keyword and values consistent.
    /// </summary>
    static void ApplyPrint(Material m, SurfaceDef d)
    {
        var on = d.print != null;
        m.SetTexture("_PrintTex", on ? Tex(d.print) : null);
        m.SetTextureScale("_PrintTex", Vector2.one);
        m.SetTextureOffset("_PrintTex", Vector2.zero);
        m.SetColor("_InkGround", on ? d.inkGround : Hex("#D2C27C"));
        m.SetColor("_InkMid", on ? d.inkMid : Hex("#AC9A52"));
        m.SetColor("_InkDeep", on ? d.inkDeep : Hex("#766A34"));
        m.SetColor("_InkCream", on ? d.inkCream : Hex("#E3D594"));
        m.SetFloat("_PrintAmount", d.printAmount);
        m.SetFloat("_UsePrint", on ? 1f : 0f);
        if (on) m.EnableKeyword("_FR_PRINT"); else m.DisableKeyword("_FR_PRINT");
        if (!on) return;
        m.SetVector("_SheetParams", d.sheet);
        m.SetVector("_SeamParams", d.seam);
        m.SetVector("_StripVar", d.strip);
        m.SetVector("_WearSheen", d.wearSheen);
        m.SetTexture("_SubstrateMap", Tex("Wallpaper_Substrate_N"));
        m.SetFloat("_SubstrateScale", d.substrate);
        m.SetFloat("_SubstrateShade", d.substrateShade);
        m.SetFloat("_EmbossShade", d.embossShade);
    }

    /// <summary>
    /// The scene stores a few materials inline (the Relay rig's body, head and
    /// detail). Move any that still use the built-in Standard shader to URP
    /// Lit, keeping colour, smoothness, metal and emission.
    /// </summary>
    static void ConvertSceneMaterials()
    {
        const string scenePath = "Assets/Scenes/FrontRooms3D.unity";
        if (!File.Exists(scenePath)) return;
        var lit = Shader.Find("Universal Render Pipeline/Lit");
        if (lit == null) return;
        // Never swap the scene under someone working in the editor: convert
        // the open scene in place, and only open it automatically in batch mode.
        var scene = UnityEngine.SceneManagement.SceneManager.GetActiveScene();
        if (scene.path != scenePath)
        {
            if (!Application.isBatchMode)
            {
                Debug.LogWarning("[FrontRoomsRender] Open " + scenePath + " and run the setup again to convert its inline materials.");
                return;
            }
            scene = UnityEditor.SceneManagement.EditorSceneManager.OpenScene(scenePath, UnityEditor.SceneManagement.OpenSceneMode.Single);
        }
        var converted = 0;
        foreach (var renderer in UnityEngine.Object.FindObjectsByType<Renderer>(FindObjectsInactive.Include, FindObjectsSortMode.None))
        {
            foreach (var m in renderer.sharedMaterials)
            {
                if (m == null || m.shader == null || m.shader.name != "Standard") continue;
                var color = m.HasProperty("_Color") ? m.GetColor("_Color") : Color.white;
                var gloss = m.HasProperty("_Glossiness") ? m.GetFloat("_Glossiness") : .3f;
                var metal = m.HasProperty("_Metallic") ? m.GetFloat("_Metallic") : 0f;
                var emissive = m.IsKeywordEnabled("_EMISSION");
                var emission = m.HasProperty("_EmissionColor") ? m.GetColor("_EmissionColor") : Color.black;
                var tex = m.HasProperty("_MainTex") ? m.GetTexture("_MainTex") : null;
                m.shader = lit;
                m.SetColor("_BaseColor", color);
                if (tex != null) m.SetTexture("_BaseMap", tex);
                m.SetFloat("_Smoothness", gloss);
                m.SetFloat("_Metallic", metal);
                if (emissive) { m.EnableKeyword("_EMISSION"); m.SetColor("_EmissionColor", emission); }
                converted++;
            }
        }
        // Ambient and fog are applied at runtime by FrontRoomsLook, so the
        // scene (owned by the map work) is only saved when a material changed.
        FrontRoomsLook.ApplyAmbient();
        if (converted > 0)
        {
            UnityEditor.SceneManagement.EditorSceneManager.MarkSceneDirty(scene);
            UnityEditor.SceneManagement.EditorSceneManager.SaveScene(scene);
        }
        Debug.Log("[FrontRoomsRender] Scene materials moved to URP Lit: " + converted);
    }

    // Imported CC0 assets (Tools/Blender/frontrooms_kit/ingest_cc0.py) append
    // their materials here; each becomes a FrontRooms/Surface mesh-UV material.
    const string ManifestPath = "Assets/Resources/Props/materials_manifest.json";

    [Serializable] sealed class ManifestEntry { public string name; public string texture; public float[] tile; public bool meshUV = true; public float smooth = 1f, metallic, bump = 1f, macroTone = .05f, macroDirt = .06f; public float[] tint; }
    [Serializable] sealed class ManifestList { public ManifestEntry[] items; }

    static IEnumerable<SurfaceDef> ManifestDefs()
    {
        if (!File.Exists(ManifestPath)) yield break;
        var list = JsonUtility.FromJson<ManifestList>("{\"items\":" + File.ReadAllText(ManifestPath) + "}");
        if (list?.items == null) yield break;
        foreach (var e in list.items)
        {
            if (string.IsNullOrEmpty(e.name)) continue;
            yield return new SurfaceDef
            {
                name = e.name,
                texture = string.IsNullOrEmpty(e.texture) ? null : e.texture,
                tile = e.tile != null && e.tile.Length >= 2 ? new Vector2(e.tile[0], e.tile[1]) : Vector2.one,
                meshUV = e.meshUV,
                smooth = e.smooth,
                metallic = e.metallic,
                bump = e.bump,
                macroTone = e.macroTone,
                macroDirt = e.macroDirt,
                tint = e.tint != null && e.tint.Length >= 3 ? new Color(e.tint[0], e.tint[1], e.tint[2]) : Color.white,
            };
        }
    }

    static Texture2D TexOptional(string stem) => AssetDatabase.LoadAssetAtPath<Texture2D>(TextureDir + "/" + stem + ".png");

    static Texture2D Tex(string stem)
    {
        var path = TextureDir + "/" + stem + ".png";
        var t = AssetDatabase.LoadAssetAtPath<Texture2D>(path);
        if (t == null) Debug.LogWarning("[FrontRoomsRender] Missing surface texture " + path);
        return t;
    }

    static void Set(SerializedObject so, string path, object value)
    {
        var p = so.FindProperty(path);
        if (p == null)
        {
            Debug.LogWarning("[FrontRoomsRender] " + so.targetObject.GetType().Name + " has no serialized field " + path + "; kept its default.");
            return;
        }
        switch (p.propertyType)
        {
            case SerializedPropertyType.Boolean: p.boolValue = Convert.ToBoolean(value); break;
            case SerializedPropertyType.Float: p.floatValue = Convert.ToSingle(value); break;
            case SerializedPropertyType.Integer: p.intValue = Convert.ToInt32(value); break;
            case SerializedPropertyType.Enum: p.intValue = Convert.ToInt32(value); break;
            default: Debug.LogWarning("[FrontRoomsRender] Unsupported field type for " + path); break;
        }
    }
}

/// <summary>
/// Import rules for the generated surface textures: albedo/emission (_A, _E) in
/// sRGB, normals (_N) as normal maps, everything else linear: masks (_S), the
/// macro wear and paper modulation (_M) and the wallpaper print frame (_P).
/// Full mip chain, trilinear and 16x anisotropy, repeat, so floors, ceilings
/// and the print stay sharp at grazing angles. The print frame (_P: R density, G cream;
/// the file's B is the reserved phosphor channel and 0) is 2048 x 2048 since Q1b, slice 0
/// of _FR_Print (FrontRoomsPrintArray writes it from K00). It takes the array's import
/// rules (FrontRoomsPrintArray.ConfigurePlatforms): Standalone tab
/// FrontRoomsPrintArray.DesktopFormat, WebGL tab only R8G8 at half size, so the static
/// frame and slice 0 decode to the same texels on every platform. Its mips are rebuilt by
/// FrontRoomsPrintMips (cream-weighted density). Every other texture's WebGL settings
/// belong to the WebGL track and are not touched here.
/// </summary>
public sealed class FrontRoomsSurfaceTextureImporter : AssetPostprocessor
{
    void OnPreprocessTexture()
    {
        if (!assetPath.Replace('\\', '/').Contains("/Resources/Surfaces/Textures/")) return;
        Configure((TextureImporter)assetImporter, Path.GetFileNameWithoutExtension(assetPath));
    }

    void OnPostprocessTexture(Texture2D texture)
    {
        // Prints in Resources, plus the P0 test's CC0 frame 0 (Editor/Rendering/PrintP0/Ref, never shipped).
        var path = assetPath.Replace('\\', '/');
        if (!path.Contains("/Resources/Surfaces/Textures/") && !path.Contains("/Editor/Rendering/PrintP0/Ref/")) return;
        if (Path.GetFileNameWithoutExtension(path).EndsWith("_P")) FrontRoomsPrintMips.Apply(texture, path);
    }

    /// <summary>The import rules for one surface texture (also used for test references kept outside Resources).</summary>
    internal static void Configure(TextureImporter importer, string stem)
    {
        // The print frame: the same per-platform format as _FR_Print (desktop up to 4096, so the
        // 2048 x 3072 CC0 test reference in PrintP0/Ref keeps its size; WebGL 1024).
        if (stem.EndsWith("_P")) FrontRoomsPrintArray.ConfigurePlatforms(importer, 4096, FrontRoomsPrintArray.WebGLSliceSize);
        importer.mipmapEnabled = true;
        importer.filterMode = FilterMode.Trilinear;
        importer.anisoLevel = 16;
        // Decals clamp so their edges never bleed at far mips (the tiling ExitSign_Enamel repeats).
        importer.wrapMode = stem.StartsWith("Run_ExitSign") || stem.StartsWith("ExitSign_Face") || stem.StartsWith("ExitSign_Diffuser")
            ? TextureWrapMode.Clamp : TextureWrapMode.Repeat;
        importer.maxTextureSize = 4096;
        importer.textureCompression = TextureImporterCompression.CompressedHQ;
        importer.alphaSource = TextureImporterAlphaSource.FromInput;
        if (stem.EndsWith("_N"))
        {
            importer.textureType = TextureImporterType.NormalMap;
            importer.sRGBTexture = false;
        }
        else
        {
            importer.textureType = TextureImporterType.Default;
            importer.sRGBTexture = stem.EndsWith("_A") || stem.EndsWith("_E");
        }
        // Door break data maps (production P1/P2): the _FR_DAMAGE onset (_O) and normal are projected over a 0.40 x 0.60 m
        // rect (clamped, no aniso on a mask); the dust atlases (_D: wisp frames with gutters, grain silhouettes) are
        // linear and clamped.
        if (stem.StartsWith("Door_Damage_") || stem.StartsWith("Door_DustWisp") || stem.StartsWith("Door_Grain"))
        {
            importer.wrapMode = TextureWrapMode.Clamp;
            importer.anisoLevel = stem.StartsWith("Door_Grain") ? 0 : 4;
            importer.filterMode = FilterMode.Bilinear;
            if (!stem.EndsWith("_N")) importer.sRGBTexture = false;
            if (stem.StartsWith("Door_Grain")) importer.textureCompression = TextureImporterCompression.Uncompressed;
            // P5 phone tier (54 4.8): the wisp atlas at 512 x 256 ASTC 6x6 on iOS and Android (about 0.08 MB with mips);
            // the desktop and WebGL tabs never change.
            if (stem.StartsWith("Door_DustWisp"))
                foreach (var plat in new[] { "iPhone", "Android" })
                {
                    var ps = importer.GetPlatformTextureSettings(plat);
                    ps.overridden = true;
                    ps.maxTextureSize = 512;
                    ps.format = TextureImporterFormat.ASTC_6x6;
                    importer.SetPlatformTextureSettings(ps);
                }
        }
        if (stem.StartsWith("Prop_EvacPlan"))
        {
            // Q16 placard artwork (placard 10_spec §3.3, 35_fix.md §6): Tools/lookdev/pack_evac_plan.py already stretched
            // the 2592 x 1676 sheet to 4096 x 2048, because Unity 6 keeps a non-power-of-two texture with mips
            // UNCOMPRESSED on every platform (measured 2026-10-08: RGBA32 / RGB24, 40 MB for the pair). Never rescaled
            // again here (npotScale None), clamped at the sheet edge. _A: sRGB BC7. _E: the phosphor mask is coverage,
            // so LINEAR (an sRGB decode would thin the anti-aliased glyph edges), BC1. Desktop: 16.8 MB with mips.
            importer.npotScale = TextureImporterNPOTScale.None;
            importer.wrapMode = TextureWrapMode.Clamp;
            var mask = stem.EndsWith("_E");
            importer.sRGBTexture = !mask;
            importer.textureCompression = mask ? TextureImporterCompression.Compressed : TextureImporterCompression.CompressedHQ;
            // WebGL tab only (its own track; the desktop tabs never change): capped at 1024, i.e. 1024 x 512 DXT1,
            // 0.35 MB with mips per map (placard 10_spec §6, D16).
            var web = importer.GetPlatformTextureSettings("WebGL");
            web.overridden = true;
            web.maxTextureSize = 1024;
            web.format = TextureImporterFormat.Automatic;
            web.textureCompression = TextureImporterCompression.Compressed;
            importer.SetPlatformTextureSettings(web);
        }
    }
}

/// <summary>
/// Mips for a wallpaper print (R density, G cream; FrontRooms/Surface _FR_PRINT): the
/// "cream-weighted density" rule. The shader composes lerp(InkRamp(d), cream, 0.55 c) after
/// the GPU has filtered d and c separately, so box mips of d and c brighten every footprint
/// that mixes cream with ink (about +1.4 levels at mip 6, i.e. walls 16-30 m away). Here cream
/// is box-filtered as usual and density is averaged with the weight (1 - 0.55 c):
///     c' = box(c),   d' = box((1 - 0.55 c) d) / box(1 - 0.55 c).
/// The composed colour of every mip texel is then the box average of the mip-0 colours, for
/// any palette, wherever the footprint stays on one side of the ramp's mid stop (across it,
/// one density cannot hold three ink weights; that residue is the ramp's own curvature).
/// B (reserved phosphor) and A are box-filtered. The same rule must build every _FR_Print
/// slice's mips (ApplySlice), or the static frame 0 and the live slices filter differently.
/// </summary>
public static class FrontRoomsPrintMips
{
    public const float CreamMix = .55f;   // FR_CREAM_MIX in FrontRoomsSurface.shader

    /// <summary>The whole chain from mip 0 (row-major, linear values): index 0 is mip0 itself.</summary>
    public static List<Color[]> Build(Color[] mip0, int width, int height, int mipCount)
    {
        var levels = new List<Color[]> { mip0 };
        int n = width * height, w = width, h = height;
        // Accumulators: weight (1 - 0.55 c), weighted density, cream, B, A.
        var acc = new float[5][];
        for (var k = 0; k < 5; k++) acc[k] = new float[n];
        for (var i = 0; i < n; i++)
        {
            var c = mip0[i];
            var wgt = 1f - CreamMix * c.g;
            acc[0][i] = wgt; acc[1][i] = wgt * c.r; acc[2][i] = c.g; acc[3][i] = c.b; acc[4][i] = c.a;
        }
        for (var m = 1; m < mipCount; m++)
        {
            int tw = Math.Max(1, w >> 1), th = Math.Max(1, h >> 1);
            var next = new float[5][];
            for (var k = 0; k < 5; k++) next[k] = new float[tw * th];
            for (var y = 0; y < th; y++)
            {
                int y0 = y * h / th, y1 = Math.Max(y0 + 1, (y + 1) * h / th);
                for (var x = 0; x < tw; x++)
                {
                    int x0 = x * w / tw, x1 = Math.Max(x0 + 1, (x + 1) * w / tw);
                    var inv = 1f / ((x1 - x0) * (y1 - y0));
                    for (var k = 0; k < 5; k++)
                    {
                        var s = 0f;
                        for (var yy = y0; yy < y1; yy++)
                            for (var xx = x0; xx < x1; xx++) s += acc[k][yy * w + xx];
                        next[k][y * tw + x] = s * inv;
                    }
                }
            }
            acc = next; w = tw; h = th;
            var level = new Color[tw * th];
            for (var i = 0; i < level.Length; i++)
                level[i] = new Color(Mathf.Clamp01(acc[1][i] / Mathf.Max(1e-6f, acc[0][i])), acc[2][i], acc[3][i], acc[4][i]);
            levels.Add(level);
        }
        return levels;
    }

    /// <summary>Rebuilds mips 1..n of an imported print (AssetPostprocessor.OnPostprocessTexture).</summary>
    public static void Apply(Texture2D texture)
    {
        if (texture.mipmapCount < 2) return;
        var levels = Build(texture.GetPixels(0), texture.width, texture.height, texture.mipmapCount);
        for (var m = 1; m < levels.Count; m++) texture.SetPixels(levels[m], m);
    }

    /// <summary>
    /// As Apply, from the source file: when a platform's max size (the WebGL tab) hands the
    /// importer a resampled mip 0, every level, mip 0 included, is taken from the rule chain
    /// of the full-size source instead, so the reduced print is exactly the chain's lower
    /// levels, like the reduced _FR_Print tier. At full size this equals Apply(texture).
    /// </summary>
    public static void Apply(Texture2D texture, string sourcePath)
    {
        if (texture.mipmapCount >= 1 && File.Exists(sourcePath))
        {
            var src = FrontRoomsPrintArray.LoadPng(sourcePath, out var sw, out var sh);
            var skip = FrontRoomsPrintArray.Skip(sw, texture.width);
            if (skip > 0 && (sw >> skip) == texture.width && Math.Max(1, sh >> skip) == texture.height)
            {
                var levels = Build(FrontRoomsPrintArray.ToColors(src), sw, sh, FrontRoomsPrintArray.MipCount(sw, sh));
                for (var m = 0; m < texture.mipmapCount && m + skip < levels.Count; m++) texture.SetPixels(levels[m + skip], m);
                return;
            }
        }
        Apply(texture);
    }

    /// <summary>Fills one _FR_Print slice (all mips) from its mip 0; call Apply(false) on the array afterwards.</summary>
    public static void ApplySlice(Texture2DArray array, int slice, Color[] mip0)
    {
        var levels = Build(mip0, array.width, array.height, array.mipmapCount);
        for (var m = 0; m < levels.Count; m++) array.SetPixels(levels[m], slice, m);
    }
}
