# 光影水反 · light_design · sources and media candidates

Sources and media candidates of `10_research.md` in this folder (line 光影水反, ledger key `water`, 2026-11-06). Ids `F` are project files, `S` web sources; how each was read is in its row. Nothing listed under media candidates was downloaded: each download needs Red's OK with its name, source and size.

## SOURCES

Path keys: `M` = `Frontrooms3D` (the main project); `S` = `M/Assets/Scripts`; `RR` = `M/Assets/Resources/Rendering`; `R` = `M/Documentation/research`; `D` = `Documentation/Takeover_2026-10-18`; `W` = `/Users/redwang/FrontRoomsVisualWork`; `U` = `M/Library/PackageCache/com.unity.render-pipelines.universal@327d93d1cbc8` (URP 17.6.0); `CORE` = the matching `com.unity.render-pipelines.core` 17.6 package. Line numbers are as read on 2026-11-05.

| id | Source | Used for |
|---|---|---|
| F00 | This line's research notes, `W/water/light_design/research_notes/光影水反 AAA 照明设计研究/`: `frontrooms_current_stack.md` (read-only audit of main, 2026-11-05, with texture means measured by 128 × 128 downsampling), `gi_colour_bleeding.md`, `interior_lighting_design.md`, `volumetric_light.md`, `water_reflection_interplay.md`, `windows_daylight_glass.md` | [EST] arithmetic, measured texture means, inferences |
| F01 | `M/Assets/Settings/FrontRooms_URP.asset:19-31, 45-82` | desktop and WebGL URP asset; probe blending 0, box projection 0 (:55-57) |
| F02 | `M/Assets/Settings/FrontRooms_URP_Handheld.asset:19-82`; `FrontRooms_URP_Handheld_Renderer.asset:72-83` | handheld pair; SSAO after opaque from depth |
| F03 | `M/ProjectSettings/QualitySettings.asset:187, 293, 347, 394-398` | platform defaults; realtime probes off on Handheld |
| F04 | `S/FrontRoomsQuality.cs:26-30, 150-162, 259-318, 454-483` | presets; handheld 3.2 Mpx budget |
| F05 | `RR/FrontRoomsSurface.shader:246-283, 294-316, 830-831, 2749-2750, 2789-2823` | Surface keywords, SH-only indirect, height fog, pool layers |
| F06 | `S/Rendering/FrontRoomsLook.cs:12-32, 46-64` | Level 0 Trilight, fog, reflection level, DeadLamp cube choice |
| F07 | `M/Assets/Scenes/FrontRooms3D.unity:17-39, 53-54, 2255-2296` | scene ambient, no lightmaps, the fill light |
| F08 | `S/Rendering/ZoneLook/FrontRoomsZoneLook.cs:8-36, 589-593`; `RR/ZoneLook/FrontRoomsZoneLook_<zone>.asset:15-34` | pool-zone ambient; `SetLampShare` unused by the map |
| F09 | `S/FrontRoomsMap/FrontRoomsMapWorld.cs:3716-3765, 3895-3935, 4798, 4859, 7012-7047` | map lamps, the 22-lamp handheld budget, zone volumes, lamp colours |
| F10 | `S/Rendering/FrontRoomsZoneReflection.cs:10-48, 131` | seven zone cubes, cap 0.5 |
| F11 | `RR/Reflections/capture_manifest.txt:2-13`; `M/Assets/Editor/Rendering/FrontRoomsReflectionCapture.cs:15-35, 432-434` | capture date and conditions |
| F12 | `S/Rendering/FrontRoomsTrofferKit.cs:5-42` | lens drive 1.8 (gamma); Relay lens below the troffers' p99 |
| F13 | `RR/FrontRoomsPost.asset:13-313`; `RR/FrontRoomsPost_<zone>.asset` | film look, bloom, exposure, white balance, zone grades |
| F14 | `S/FrontRoomsRoomStream.cs:101-103, 1243-1267, 2063-2069` | beams removed; corridor lamps; dust shafts opt-in and unused |
| F15 | `RR/FrontRoomsDustShaft.shader:1-17` | the dust shaft |
| F16 | `RR/FrontRoomsWater.shader:4-23, 191-197, 266-291` | reflection-only water; per-lamp glints on the probe tier |
| F17 | `S/Rendering/Water/FrontRoomsWaterPlanar.cs:10-79` | planar mirror tiers |
| F18 | `RR/FrontRoomsWaterSubmerged.hlsl:10-42, 490-676` | submerged light, thrown light, the water-light mirror and bounce |
| F19 | `S/Rendering/Water/FrontRoomsWaterSubmerged.cs:473-625` | statics default and "Recommended" |
| F20 | `S/FrontRoomsRoomStream.TitleRooms.cs:800-869`; `S/FrontRoomsMap/Structures/FrontRoomsStructuresWater.cs:101-123` | who switches the water light on |
| F21 | `R/bathroom_rooms/70_look_build.md` §2.3, §4.3, §6.8 (:776), §7.6-7.7, §12 (:1278-1388) | lens 1.25 × floor, water-light shares and costs, pool look |
| F22 | `R/bathroom_rooms/17_water.md` §0, §4.2, §10 | water cues, POOLS, GlassRT and water, s10b renders |
| F23 | `R/tech_art/13_lighting.md` §0, §1.3, §2, §5.2, §6 (L101-L113) | probes, shadows, light budgets, rows L102-L112 |
| F24 | `W/tech_art/MEASURED.md:3-74` | measured pixel changes and draws |
| F25 | `R/tech_art/21_measured.md:84-104` | Mac player timings under load |
| F26 | `R/interaction_audit/03_rendering_quality.md` §0, §3, §5, §6 | October audit rows and cost classes |
| F27 | `R/interactables/window_landing/05_for_red.md` §0, §2.7, §3, §5 | window counts, mini-blind kit, A2, GlassRT costs |
| F28 | `S/Office/FrontRoomsInteractableKit.Window.cs:12-26`; `S/FrontRoomsMap/FrontRoomsMapWorld.cs:2375-2379, 3270-3320` | interior windows between cells |
| F29 | `S/Rendering/FrontRoomsMetalGlassRTRendererFeature.cs:1-24`; `S/Rendering/GlassRT/FrontRoomsGlassRTSystem.cs:204-228, 923, 1229, 1263`; `S/Rendering/Glass/FrontRoomsGlassBreakable.cs:882-908` | GlassRT scope and receivers |
| F30 | `R/glass/rt/03_research.md` §3, §5 | pane Fresnel, the one-way mirror, shipped RT glass |
| F31 | `R/glass/11_reflections_and_raytracing.md` §0, §2.5 | probe re-render costs |
| F32 | `D/handoff/visual.md:15-30` | P1-A and P2-A pending, photosafety flash count, water-light fix |
| F33 | `D/VISUAL_STANDARD.md:12-13, 23` | desktop reference; Red's lens 1.8 |
| F34 | `W/water/light/for_water_line.md` (lines 9, 16, 36, 39) | water-light constants and costs |
| F35 | `S/Rendering/FrontRoomsRunRig.cs:206-209, 1725-1790, 2752-2772` | per-renderer SH in the Run! rig |
| F36 | `U`: `ShaderLibrary/GlobalIllumination.hlsl:35-41, 423-494`; `ShaderLibrary/UnityInput.hlsl:110-177`; `ShaderLibrary/RealtimeLights.hlsl:54-79`; `ShaderLibrary/Lighting.hlsl:48-70`; `Runtime/UniversalRenderPipelineCore.cs:1683-1691`; `Runtime/RendererFeatures/SurfaceCacheGIRendererFeature/SurfaceCacheGIRendererFeature.cs:1`; `Runtime/Overrides/` | URP 17.6 behaviour |
| F37 | `CORE`: `Runtime/Lighting/ProbeVolume/ProbeVolume.hlsl:988-993`; `ShaderLibrary/CommonLighting.hlsl:269-342`; `Editor/Lighting/IESImporter.cs:29-105` | normalisation, occlusion helpers, IES import |
| F38 | `R/codex_audit/30_fix_other_visual.md:53` | wallpaper raster mean albedo, 2026-10-08 |
| F39 | `S/FrontRoomsMap/FrontRoomsMapWorld.Pool.cs:818-918, 1042-1106` | pool lamp stand-ins |
| F40 | `R/zone_lamps/30_for_red.md:3, 50-51`; `R/zone_lamps/10_office.md:134-142` | Red's P1-A and P2-A picks; troffer luminance by angle |
| F41 | project memory `three-platform-parity.md` (Red, 2026-10-30) | "三端保持一致" |
| S01 | [Wikipedia, Fresnel equations](https://en.wikipedia.org/wiki/Fresnel_equations) | water reflectance by angle (computed) |
| S02 | [iadpython, Integrating sphere basics](https://iadpython.readthedocs.io/en/stable/sphere-basics.html) | interreflection gain, bounce colour |
| S03 | [Cooper Lighting, Metalux 2G-240A125 photometric report (2020 reissue)](https://webtools.cooperlighting.com/Public/files/ies/instabase/METALUX/RECESSED%20STATIC/G/2%20X%204/2G-240A125.pdf) | period 2 × 4 lensed troffer: candela, lens luminance |
| S04 | [Adobe, The PBR Guide part 2](https://www.adobe.com/learn/substance-3d-designer/web/the-pbr-guide-part-2) | dielectric F0 2-5 %, base-colour range |
| S05 | [Architect Magazine, Richard Kelly's three tenets](https://www.architectmagazine.com/projects/richard-kellys-three-tenets-of-lighting-design_o) (search summary) | Kelly's three layers |
| S06 | [EC&M, Psychology of light](https://www.ecmag.com/magazine/articles/article-detail/lighting-psychology-light) (search summary) | Flynn's studies |
| S07 | [Bernecker, LEDucation 2020, Luminance and Exitance](https://leducation.org/wp-content/uploads/2023/06/LEDucation2020-Luminance-and-Exitance.pdf) | Cuttle's mean room surface exitance |
| S08 | [Building, Office lighting, 2004-12-07](https://www.building.co.uk/office-lighting/3044112.article) | CIBSE LG7 wall and ceiling targets, reflectances |
| S09 | [EC&M, Knisley, Making office lighting work, 2004](https://www.ecmweb.com/content/making-office-lighting-work) | IES RP-1 ratios and ambient goal |
| S10 | [Wikipedia, CIECAM02](https://en.wikipedia.org/wiki/CIECAM02) | degree of adaptation, white balance |
| S11 | [Zucconi, Valve's flickering lights, 2021](https://www.alanzucconi.com/2021/06/15/valve-flickering-lights/) | Quake light styles |
| S12 | [80.lv, Learning lighting for video games (Betancourt)](https://80.lv/articles/learning-lighting-for-video-games/) | key-first practice |
| S13 | [GDC Vault, Ding 2014, In-Game and Cinematic Lighting of The Last of Us](https://gdcvault.com/play/1020475/In-Game-and-Cinematic-Lighting) | three TLOU lighting techniques |
| S14 | [Game Developer, Remedy and brutalism in Control, 2019](https://gamedeveloper.com/design/how-remedy-harnessed-the-ethereal-beauty-of-brutalism-to-shape-i-control-i-) | bare walls carried by lighting |
| S15 | [GDC Vault, Goudreault 2023, Dead Space: light and darkness](https://gdcvault.com/play/1029020/-Dead-Space-Harnessing-the) | fixture as a system |
| S16 | [80.lv, Lighting environments: tips and tricks (Yue)](https://80.lv/articles/lighting-environments-tips-and-tricks) | lock exposure early |
| S17 | [Awards Daily, Severance cinematography, 2022-06-10](https://awardsdaily.com/?p=176012) | about 90 SkyPanels |
| S18 | [Wikipedia, The Backrooms](https://en.wikipedia.org/wiki/The_Backrooms) | the 2002 photograph |
| S19 | [Sweets, Armstrong TechZone with Optima](https://sweets.construction.com/manufacturer/armstrong-world-industries--inc-nst3824/products/techzone-with-optima--1410---acoustical-ceiling-tile-nst584346-p) (search summary) | ceiling tile reflectance |
| S20 | [physicallybased.info API](https://api.physicallybased.info/materials) | porcelain, concrete albedo |
| S21 | [McGuire, DDGI overview, 2019](https://morgan3d.github.io/articles/2019-04-01-ddgi/overview.html) | DDGI cost and lag |
| S22 | [Epic, Lumen technical details](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) | Lumen cost, walls, forward shading |
| S23 | [Epic, Lumen GI and reflections](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine) | propagation time |
| S24 | [Unity Discussions, Surface Cache GI preview](https://discussions.unity.com/t/surface-cache-gi-preview/1720494) | Surface Cache GI status |
| S25 | [Wccftech, Kingdom Come: Deliverance SVOGI, 2015](https://wccftech.com/kingdom-come-deliverance-gets-svogi-onoff-comparison-performance-hit-is-minimal/) (search summary) | SVOGI hit and lag |
| S26 | [Kaplanyan, Light Propagation Volumes, SIGGRAPH 2009](https://advances.realtimerendering.com/s2009/Light_Propagation_Volumes.pdf) (search summary) | LPV budget |
| S27 | [Unity 6000.6, Enlighten realtime GI](https://docs.unity.com/en-us/engine/6000.6/manual/lighting-overview/direct-and-indirect-lighting/lightmapping/realtime-gi-using-enlighten/enlighten) | Enlighten limits |
| S28 | [Valve, Shading in Valve's Source Engine, SIGGRAPH 2006](https://cdn.akamai.steamstatic.com/apps/valve/2006/SIGGRAPH06_Course_ShadingInValvesSourceEngine.pdf) | ambient cube |
| S29 | [GDC Vault, Stefanov 2016, GI in The Division](https://gdcvault.com/play/1023273/Global-Illumination-in-Tom-Clancy) (search summary) | relightable transfer probes |
| S30 | [GDC Vault, Deferred Radiance Transfer Volumes (Far Cry 3), 2012](https://gdcvault.com/play/1015326/Deferred-Radiance-Transfer-Volumes-Global) | relit probes |
| S31 | [Unity 6000.6, render pipeline feature comparison](https://docs.unity.com/en-us/engine/6000.6/manual/render-pipelines/choose-a-render-pipeline/feature-comparison) | URP feature gaps |
| S32 | [Unity 6000.6, LightProbes scripting reference](https://docs.unity.com/en-us/engine/6000.6/script-reference/unityengine/lightprobes) | runtime probe edits |
| S33 | [Unity 6000.6, Moving light probes](https://docs.unity.com/en-us/engine/6000.6/manual/lighting-overview/direct-and-indirect-lighting/light-probes/moving) | runtime probe moves |
| S34 | [Unity Asset Store, Radiant GI](https://assetstore.unity.com/packages/slug/225934) (search summary) | commercial SSGI |
| S35 | [c0de517e, Envmap lighting, 2014](https://c0de517e.blogspot.com/2014/06/oh-envmap-lighting-how-do-we-get-you.html) | why cubes look wrong |
| S36 | [Lazarov, Black Ops II, SIGGRAPH 2013 slides v2](https://blog.selfshadow.com/publications/s2013-shading-course/lazarov/s2013_pbs_black_ops_2_slides_v2.pdf) | reflection normalisation |
| S37 | [Activision, Rendering of COD: Infinite Warfare, 2017](https://www.activision.com/cdn/research/2017_DD_Rendering_of_COD_IW.pdf) (search summary) | probe scaling by light grid |
| S38 | [Lagarde, IBL and parallax-corrected cubemap, 2012](https://seblagarde.wordpress.com/2012/09/29/image-based-lighting-approaches-and-parallax-corrected-cubemap/) | normalisation survey, seams |
| S39 | [Epic, Reflection captures](https://dev.epicgames.com/documentation/en-us/unreal-engine/reflections-captures-in-unreal-engine) | lightmap mixing, smooth surfaces |
| S40 | [HDRP 17.0, Probe Volumes options override](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/probevolumes-options-override-reference.html) | decrease-only normalisation |
| S41 | [Unity Graphics, CommonLighting.hlsl](https://raw.githubusercontent.com/Unity-Technologies/Graphics/master/Packages/com.unity.render-pipelines.core/ShaderLibrary/CommonLighting.hlsl) | specular and horizon occlusion |
| S42 | [UploadVR, POOLS VR review, 2025-06-03](https://www.uploadvr.com/pools-vr-review/) | one-eye reflections |
| S43 | [PC Games Hardware, The Last of Us Part II PC, p.2, 2025](https://www.pcgameshardware.de/The-Last-of-Us-Part-2-Remastered-Spiel-74482/Specials/PC-Release-Review-Steam-Test-Benchmarks-1469049/2/) | cube-map water, SSR for characters |
| S44 | [NVIDIA, Alan Wake 2 full ray tracing, 2023](https://www.nvidia.com/en-us/geforce/news/alan-wake-2-dlss-3-5-full-ray-tracing-out-this-week/) (vendor) | path tracing, flickering lights |
| S45 | [Digital Trends, Alan Wake 2 PC performance, 2023](https://www.digitaltrends.com/computing/alan-wake-2-pc-performance/) | puddles without RT |
| S46 | [Recreation Management, Natatorium lighting design, 2019](https://recmanagement.com/articles/152591/natatorium-lighting-design) | pool-hall lighting practice |
| S47 | [Lagarde, Water drop 3b, 2013](https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/) | wet-surface model |
| S48 | [Lagarde, Water drop 2b, 2013](https://seblagarde.wordpress.com/2013/01/03/water-drop-2b-dynamic-rain-and-its-effects/) | puddles, rain cost |
| S49 | [ColinLeung-NiloCat, URP mobile screen-space planar reflection](https://github.com/ColinLeung-NiloCat/UnityURP-MobileScreenSpacePlanarReflection) (search summary) | SSPR cost on a phone |
| S50 | [Wronski, Volumetric fog, SIGGRAPH 2014](https://bartwronski.com/wp-content/uploads/2014/08/bwronski_volumetric_fog_siggraph2014.pdf) | AC4 froxels |
| S51 | [Hillaire, Unified volumetric rendering in Frostbite, 2015](https://www.slideshare.net/DICEStudio/physically-based-and-unified-volumetric-rendering-in-frostbite) | Frostbite froxels and costs |
| S52 | [Epic, Volumetric fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine) | UE cost, trails, water fog |
| S53 | [Epic, Rendering features for mobile](https://dev.epicgames.com/documentation/unreal-engine/rendering-features-for-mobile-games-in-unreal-engine) | no volumetric fog on mobile |
| S54 | [HDRP 17.0, Fog volume override](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/fog-volume-override-reference.html) | HDRP fog controls |
| S55 | [HDRP 17.5, Volumetric lighting](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.5/manual/Volumetric-Lighting.html) | reprojection and dynamic lights |
| S56 | [Glatzel, Volumetric lighting in Lords of the Fallen, 2014](https://www.slideshare.net/slideshow/volumetric-lighting-for-many-lights-in-lords-of-the-fallen/34507223) | per-light march cost |
| S57 | [Valient, Killzone Shadow Fall graphics, GDC 2014](https://www.guerrilla-games.com/media/News/Files/GDC2014_Valient_Killzone_Graphics.pdf) | half-resolution shafts |
| S58 | [GPU Gems 3, ch. 13, Volumetric light scattering post-process](https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-13-volumetric-light-scattering-post-process) | screen-space god rays |
| S59 | [ACM SIGGRAPH Blog, volumetric effects of TLOU Part II, 2021](https://blog.siggraph.org/?p=11909) | over 5 M froxels |
| S60 | [Remedy, How Northlight makes Alan Wake 2 shine](https://www.remedygames.com/article/how-northlight-makes-alan-wake-2-shine) | fog with transparents and water |
| S61 | [GameSpot, Dead Space remake](https://www.gamespot.com/articles/dead-space-remake-will-cut-some-elements-that-dont-work/1100-6494338/) | room depth and air |
| S62 | [Valve Developer Wiki, env_volumetric_fog_controller](https://developer.valvesoftware.com/wiki/Env_volumetric_fog_controller) | Alyx fog volumes |
| S63 | [Valve Developer Wiki, light_environment (Source 2)](https://developer.valvesoftware.com/wiki/Light_environment_(Source_2)) | Alyx volumetric lights |
| S64 | [mamoniem, Behind the Pretty Frames: Resident Evil, 2022](https://mamoniem.com/?p=2601) | RE Engine stages |
| S65 | [EPA, BASE study, 100 office buildings](https://www.epa.gov/sites/default/files/2014-08/documents/base_a2_395.pdf) | office PM2.5 |
| S66 | [EPA, IMPROVE Appendix C](https://www.epa.gov/sites/default/files/2015-05/documents/appc.pdf) | extinction efficiencies |
| S67 | [Wikipedia, Visibility](https://en.wikipedia.org/wiki/Visibility) | Koschmieder relation |
| S68 | [IIBEC, natatorium paper, 2025](https://iibec.org/wp-content/uploads/2025/09/Smegal-FINAL.pdf) | pool-hall humidity |
| S69 | [AMS Glossary, Steam fog](https://glossary.ametsoc.org/wiki/Steam_fog) | when mist forms |
| S70 | [Andrews et al., JGR 2006](https://gml.noaa.gov/aftp/aerosol/doc/articles/Andrews_2006_JGR_AIOP_asymmetry.pdf) | aerosol anisotropy |
| S71 | [AMS Glossary, Asymmetry factor](https://glossary.ametsoc.org/wiki/Asymmetry_factor) | droplet anisotropy |
| S72 | [Unity Discussions, URP 6.3 still has no native volumetric fog, 2026-08-31](https://discussions.unity.com/t/urp-6-3-still-has-no-native-volumetric-fog/1735239) | URP status |
| S73 | [CristianQiu, Unity-URP-Volumetric-Light](https://github.com/CristianQiu/Unity-URP-Volumetric-Light) | MIT URP volumetric pass |
| S74 | [CristianQiu, issue #7 (WebGL)](https://github.com/CristianQiu/Unity-URP-Volumetric-Light/issues/7) | browser freeze |
| S75 | [Unity Asset Store, Volumetric Light Beam](https://assetstore.unity.com/packages/vfx/shaders/volumetric-light-beam-99888) | beams on every platform |
| S76 | [LBNL, Robinson and Selkowitz, Tips for Daylighting with Windows, 2013](https://www.osti.gov/servlets/purl/1167562) | daylit depth, placement, WWR |
| S77 | [Wikipedia, Lux](https://en.wikipedia.org/wiki/Lux) | outdoor and indoor light levels |
| S78 | [PPG, Monolithic glass comparisons (2005)](https://syracuseglass.com/E-DOCS/Architectural%20Glass/EDOCS/PPG%20Monolithic%20Glass%20Comparisons.pdf) | VLT and reflectance of clear and tinted glass |
| S79 | [Sweets / Vitro, Solarcool](https://sweets.construction.com/swts_content_files/510/P142032.htm) | reflective coatings, 1972 |
| S80 | [Biddle, A short history of the mirrored glass façade, PIN-UP](https://archive.pinupmagazine.org/articles/panorama-a-short-history-of-the-mirrored-glass-facade-buildings-ouida-biddle) | mirror-glass offices |
| S81 | [GSA lighting documents, CDC Stacks](https://stacks.cdc.gov/view/cdc/179853) (search summary) | post-1973 federal light levels |
| S82 | [Unity 6.6, Light component](https://docs.unity.com/en-us/engine/current/manual/lighting-overview/lighting/light-component) | cookies, area lights, wide spots |
| S83 | [Heitz et al., LTC, SIGGRAPH 2016](https://www.advances.realtimerendering.com/s2016/s2016_ltc_rnd.pdf) (search summary) | rectangle lights |
| S84 | [van Dongen, Interior mapping, 2018](https://joostdevblog.blogspot.com/2018/09/interior-mapping-real-rooms-without.html) | views out |
| S85 | [PC Games Hardware, Hitman 3 ray tracing, 2022-06-01](https://www.pcgameshardware.de/Hitman-3-Spiel-72804/Specials/Hitman-3-Raytracing-Nvidia-Geforce-AMD-Intel-Benchmarks-Review-1396024/) | planar and RT glass |
| S86 | [Game Developer, GDC 2016: Mirror's Edge Catalyst lighting](https://www.gamedeveloper.com/programming/gdc-2016-see-how-the-striking-look-of-i-mirror-s-edge-catalyst-i-was-achieved) | realtime radiosity |
| S87 | [Backrooms Wiki, Level 4](https://backrooms-wiki.wikidot.com/level-4) | blacked-out windows |
| S88 | [Backrooms Wiki, Level 684](https://backrooms-wiki.wikidot.com/level-684) (search summary) | unreachable view |
| S89 | [cpu-monkey, Apple M3 Max 40-core GPU](https://www.cpu-monkey.com/en/igpu-apple_m3_max_40_core) | FP32, bandwidth |
| S90 | [cpu-monkey, A17 Pro vs M4 Pro](https://www.cpu-monkey.com/en/compare_cpu-apple_a17_pro-vs-apple_m4_pro_12_cpu_16_gpu) | A17 Pro throughput |
| S91 | [cpu-monkey, Apple M4 10-core GPU](https://www.cpu-monkey.com/en/igpu-apple_m4_10_core) | iPad throughput |
| S92 | [GDC Vault, Rendering the World of Far Cry 4](https://gdcvault.com/play/1022234/Rendering-the-World-of-Far) (second-hand, search summary) | relit cube maps |
| S93 | [HDRP 17.4, Troubleshoot fog](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.4/manual/troubleshoot-fog.html) | flicker fix, memory |
| S94 | [Epic, Auto exposure](https://dev.epicgames.com/documentation/en-us/unreal-engine/auto-exposure-in-unreal-engine) (search summary) | adaptation speeds |
| S95 | [General Glass International, wire glass data sheet, 2022](https://www.generalglass.com/wp-content/uploads/2022/08/GGI-Wire-Glass_Data-Sheet.pdf) (search summary) | wired glass VLT |
| S96 | [Valve Developer Wiki, env_volumetric_fog_volume](https://developer.valvesoftware.com/wiki/Env_volumetric_fog_volume) | Alyx fog clamped to volumes |

## Media candidates

Nothing below was downloaded. Each download needs Red's OK with its name, source and size; "page" means a web page whose images can be viewed in a browser without saving anything.

| # | What it shows | Source | Size | Helps |
|---|---|---|---|---|
| M1 | polar plot, lens luminance and CU tables of a period 2 × 4 lensed troffer | [Metalux 2G-240A125 PDF](https://webtools.cooperlighting.com/Public/files/ies/instabase/METALUX/RECESSED%20STATIC/G/2%20X%204/2G-240A125.pdf) | 309 KB | LW3 |
| M2 | the same for a three-lamp T8 lensed 2 × 4 | [Metalux 2GR8-332A125MIN PDF](https://webtools.cooperlighting.com/Public/files/ies/instabase/METALUX/RECESSED%20STATIC/GR8/2%20X%204/2GR8-332A125MIN.pdf) | 312 KB | LW3 |
| M3 | room-exitance scale, luminance renderings, rating charts | [Bernecker, LEDucation 2020 PDF](https://leducation.org/wp-content/uploads/2023/06/LEDucation2020-Luminance-and-Exitance.pdf) | 2.0 MB | LW2, LW3 |
| M4 | office lighting quality report (scanned, unread) | [NIST IR 5119 PDF](https://nvlpubs.nist.gov/nistpubs/Legacy/IR/nistir5119.pdf) | 4.9 MB | background |
| M5 | the 2002 Oshkosh photograph | [Wikipedia, The Backrooms](https://en.wikipedia.org/wiki/The_Backrooms) | page | look reference |
| M6 | liminal-space photographs and Backrooms stills | [ArchDaily, why liminal spaces are eerie](https://www.archdaily.com/996668/why-) | page | look reference |
| M7 | before/after lit interiors in the Prey and Alien: Isolation manner | [80.lv, Mimicking Prey and Alien: Isolation lighting](https://80.lv/articles/mimicking-prey-and-alien-isolation-lighting-in-ue4/) | page | LW2, LW3 |
| M8 | talk videos on TLOU and Dead Space lighting (may need membership) | [GDC Vault, TLOU](https://gdcvault.com/play/1020475/In-Game-and-Cinematic-Lighting); [GDC Vault, Dead Space](https://gdcvault.com/play/1029020/-Dead-Space-Harnessing-the) | video | LW3 |
| M9 | animated light-style strings | [Zucconi 2021](https://www.alanzucconi.com/2021/06/15/valve-flickering-lights/) | page | LW3 |
| M10 | Cycles renders of measured materials (porcelain, concrete, paper) | [physicallybased.info renders, 600 px](https://raw.githubusercontent.com/AntonPalmqvist/physically-based-api/main/images/renders/cycles/600/porcelain.jpeg) | about 600 px each | LW2 |
| M11 | Severance's Lumon ceiling of soft panels | [Awards Daily, 2022-06-10](https://awardsdaily.com/?p=176012) | page | LW3 |
| M12 | froxel fog: temporal jitter before/after (p60), sky light in fog (p52-54) | [Wronski, SIGGRAPH 2014 PDF](https://bartwronski.com/wp-content/uploads/2014/08/bwronski_volumetric_fog_siggraph2014.pdf) | ≈5.5 MB | LW6 |
| M13 | AC4 fog in interiors and exteriors | [Wronski, GDC 2014 PDF](https://bartwronski.com/wp-content/uploads/2014/03/ac4_gdc.pdf) | ≈4.1 MB | LW6 |
| M14 | froxel diagrams, local-light volumetric shadows, 8 × 8 against 16 × 16 | [Hillaire 2015 slides](https://www.slideshare.net/DICEStudio/physically-based-and-unified-volumetric-rendering-in-frostbite) | slides | LW6 |
| M15 | interleaved sampling before/after blur, half against quarter resolution | [Glatzel, Lords of the Fallen slides](https://www.slideshare.net/slideshow/volumetric-lighting-for-many-lights-in-lords-of-the-fallen/34507223) | slides | LW6 |
| M16 | TLOU Part II sharp shafts and fog with transparents | [Naughty Dog, SIGGRAPH 2020 page](https://www.naughtydog.com/blog/naughty_dog_at_siggraph_2020) | ≈1.2 GB slides | LW6 |
| M17 | INSIDE's local shadowed volumetrics and dithering | [Playdead slides PDF](https://loopit.dk/rendering_inside.pdf); [GDC Vault video](https://gdcvault.com/play/1023783/Low-Complexity-High-Fidelity-INSIDE) | over 10 MB | LW6 |
| M18 | half-resolution volumetric pass and bilateral upscale | [Killzone Shadow Fall GDC 2014 PDF](https://www.guerrilla-games.com/media/News/Files/GDC2014_Valient_Killzone_Graphics.pdf) | unknown | LW6 |
| M19 | Hellblade 2's low-resolution fog artefacts | [Digital Foundry review via a mirror](https://venvegame.netlify.app/host-https-www.eurogamer.net/digitalfoundry-2024-senuas-saga-hellblade-2-is-a-defining-moment-in-the-evolution-of-real-time-graphics) | page, video | LW6 |
| M20 | Alan Wake 2 fog with transparents | [Remedy Northlight article](https://www.remedygames.com/article/how-northlight-makes-alan-wake-2-shine) | page | LW6 |
| M21 | URP shafts from spot and point lights | [CristianQiu README](https://github.com/CristianQiu/Unity-URP-Volumetric-Light) | page | LW6 |
| M22 | soft-intersection beams on mobile and WebGL | [Volumetric Light Beam store page](https://assetstore.unity.com/packages/vfx/shaders/volumetric-light-beam-99888) | videos | LW6 |
| M23 | shadowed god rays in a browser | [three-good-godrays demo](https://github.com/ameobea/three-good-godrays) | page | LW6 (WebGL) |
| M24 | POOLS: sharp HDR mirror over a dark body (13 frames) | [Steam store](https://store.steampowered.com/app/2663530/POOLS/) | page | LW1, LW4 |
| M25 | POOLS VR reflections | [UploadVR review](https://www.uploadvr.com/pools-vr-review/) | page | LW4 |
| M26 | path-traced neon in reflections, coloured bounce | [NVIDIA, Cyberpunk 2077 Overdrive](https://www.nvidia.com/en-us/geforce/news/cyberpunk-2077-ray-tracing-overdrive-update-launches-april-11/) | page, video | LW9 |
| M27 | Alan Wake 2 path tracing on/off; puddles with and without RT | [NVIDIA](https://www.nvidia.com/en-us/geforce/news/alan-wake-2-dlss-3-5-full-ray-tracing-out-this-week/); [Digital Trends](https://www.digitaltrends.com/computing/alan-wake-2-pc-performance/) | pages | LW4 |
| M28 | cube-map water reflections and rain ribbons in TLOU Part II | [PCGH, p.2](https://www.pcgameshardware.de/The-Last-of-Us-Part-2-Remastered-Spiel-74482/Specials/PC-Release-Review-Steam-Test-Benchmarks-1469049/2/) | page | LW4 |
| M29 | one mesh under three bakes before and after normalisation (slides 14-16) | [Lazarov 2013 slides v2 PDF](https://blog.selfshadow.com/publications/s2013-shading-course/lazarov/s2013_pbs_black_ops_2_slides_v2.pdf) | ≈3.2 MB | LW4 |
| M30 | reflection capture shapes and lightmap mixing | [Epic, Reflection captures](https://dev.epicgames.com/documentation/en-us/unreal-engine/reflections-captures-in-unreal-engine) | page | LW4 |
| M31 | APV normalisation on/off on a kitchen cabinet (page not confirmed) | [HDRP 17.0, APV use](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/probevolumes-use.html) | page | LW4 |
| M32 | puddles, ripples, wet surfaces; parallax-corrected cube diagrams | [Lagarde 2b](https://seblagarde.wordpress.com/2013/01/03/water-drop-2b-dynamic-rain-and-its-effects/); [Lagarde 3b](https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/); [Lagarde 2012](https://seblagarde.wordpress.com/2012/09/29/image-based-lighting-approaches-and-parallax-corrected-cubemap/) | pages | LW4, LW8 |
| M33 | mobile screen-space planar reflection GIFs | [SSPR README](https://github.com/ColinLeung-NiloCat/UnityURP-MobileScreenSpacePlanarReflection) | page | LW1 (handheld mirror) |
| M34 | stochastic SSR (Mirror's Edge Catalyst) | [slides](https://www.slideshare.net/slideshow/stochastic-screenspace-reflections/51840375) | slides, unopened | LW4 |
| M35 | real-time underwater caustics | [80.lv, Timothy Cole](https://80.lv/articles/working-with-underwater-caustics-in-real-time) | page, unopened | LW5 |
| M36 | daylight penetration, strip against punched windows, shading, clerestory, light shelf (Figures 4, 5, 9, 11-14) | [LBNL 2013 PDF](https://www.osti.gov/servlets/purl/1167562) | 5.2 MB | LW7 |
| M37 | interior with and without light portals; rectangle-light examples | [Epic, Lightmass portals](https://dev.epicgames.com/documentation/unreal-engine/lightmass-portals-in-unreal-engine); [Epic, Rect lights](https://dev.epicgames.com/documentation/en-us/unreal-engine/rectangular-area-lights-in-unreal-engine) | pages | LW7 |
| M38 | interior mapping diagrams and GIFs; Spider-Man's parallax windows | [van Dongen 2018](https://joostdevblog.blogspot.com/2018/09/interior-mapping-real-rooms-without.html); [Kotaku 2018](https://kotaku.com/spider-mans-windows-are-amazing-1828975723) | pages | LW7 |
| M39 | Hitman 3 RT on/off on glass, mirrors and puddles | [PCGH 2022-06-01](https://www.pcgameshardware.de/Hitman-3-Spiel-72804/Specials/Hitman-3-Raytracing-Nvidia-Geforce-AMD-Intel-Benchmarks-Review-1396024/) | page | LW7 |
| M40 | Mirror's Edge Catalyst lighting talk | [GDC Vault video](https://www.gdcvault.com/play/1023284/Lighting-the-City-of-Glass); [DICE slides](https://de.slideshare.net/DICEStudio/lighting-the-city-of-glass) | video, slides | LW7 |
| M41 | mirrored-glass façades (Bell Labs, Century City, Bonaventure) | [PIN-UP](https://archive.pinupmagazine.org/articles/panorama-a-short-history-of-the-mirrored-glass-facade-buildings-ouida-biddle) | page | LW7 |
| M42 | blacked-out and unreachable office windows (fan canon) | [Level 4](https://backrooms-wiki.wikidot.com/level-4); [Level 684](https://backrooms-wiki.wikidot.com/level-684) | pages | LW7 |
| M43 | VLT and reflectance table for clear and tinted glass | [PPG table PDF](https://syracuseglass.com/E-DOCS/Architectural%20Glass/EDOCS/PPG%20Monolithic%20Glass%20Comparisons.pdf) | 84 KB | LW7 |

## Lighting line (`lighting`), 2026-12-04: sources of `20_light_leaks.md`

Added by Lighting (account B, `local_c4ae4aef`). Ids: A = film and architecture, G = game level lighting and engines, P = runtime light in generated levels; each was gathered once by one research sub-agent (reports in `~/FrontRoomsVisualWork/lighting/research/R1-R3_*.md`, work notes). "search summary" = only the search engine's summary was seen. Nothing was downloaded.

### Film and architecture (A)

| id | title | author or publisher | URL | how read |
|---|---|---|---|---|
| A01 | What is motivated lighting | Kyle DeGuzman, StudioBinder, 2021-03-28 | https://www.studiobinder.com/blog/what-is-motivated-lighting/ | read |
| A02 | What Is Motivated Lighting in Film? Definition and Techniques for Filmmakers | Jason Hellerman, No Film School, 2023-09-15 | https://nofilmschool.com/motivated-lighting | read |
| A03 | Unmotivated Light as a Storytelling Tool: When Is It Appropriate? | Mascha Deikova, CineD, 2024-09-06 | https://www.cined.com/unmotivated-light-as-a-storytelling-tool-when-is-it-appropriate/ | read (first 100,000 characters of the page) |
| A04 | Lighting a Set (from Reflections: 21 Cinematographers at Work, ASC Press 2002) | Benjamin Bergery, workshop with Stephen H. Burum, ASC; theasc.com, 2019-10-01 | https://theasc.com/article/lighting-a-set/ | read |
| A05 | Negative Fill: One Lighting Technique All Cinematographers Should Know | Renée, No Film School, 2018-11-04 | https://nofilmschool.com/2018/11/negative-fill-one-lighting-technique-all-cinematographers-should-know | read |
| A06 | Taming the Harsh Elements of Softlight | Andy Ciddor, TV Technology, 2005-07-06 | https://www.tvtechnology.com/opinions/taming-the-harsh-elements-of-softlight | read |
| A07 | Shaping and cutting light | Rubidium Wu, PremiumBeat, 2019-07-26 | https://www.premiumbeat.com/blog/shaping-and-cutting-light-filmmaking/ | read |
| A08 | The Gaffer's Dictionary: A Glossary of Lighting & Grip Equipment | Jason Hellerman, No Film School, 2025-08-22 | https://nofilmschool.com/the-gaffers-dictionary | read |
| A09 | Set Lighting Technician's Handbook, 5th edition (table of contents) | Harry C. Box; Routledge, via O'Reilly listing | https://www.oreilly.com/library/view/set-lighting-technicians/9780429749346/ | search summary (fetch refused, HTTP 403) |
| A10 | Motion Picture and Video Lighting, 4th edition (table of contents) | Blain Brown; Routledge, 2024 | https://www.routledge.com/Motion-Picture-and-Video-Lighting/Brown-Brown/p/book/9781032370347 | read (publisher page) |
| A11 | Corridors and Kitchens | Neil Oseman (DP), neiloseman.com, 2022-02-28 | https://neiloseman.com/corridors-and-kitchens/ | read |
| A12 | Severance production feature ("Divided attention") | Definition magazine, May 2022 (byline Lee Renwick on the newsletter edition, p. 38: https://online.bright-publishing.com/view/260664318/38) | https://online.bright-publishing.com/view/919302380/41/ | read (web edition p. 41 and newsletter edition p. 38) |
| A13 | Shedding Light on Continuity Lighting Tips | NFS Staff (quoting David Mullen, ASC), No Film School, 2020-10-27 | https://nofilmschool.com/shedding-light-continuity-lighting-tips | read |
| A14 | "Natural" lighting continuity when a subject leaves the "main light" (forum thread) | Roger Deakins forum: Roger Deakins, David Mullen ASC and members, 2024-11-25 | https://www.rogerdeakins.com/?p=216512 | read |
| A15 | Flashback: All the President's Men | Gordon Willis, ASC; American Cinematographer May 1976, theasc.com 2019-02-04 | https://theasc.com/articles/flashback-all-the-presidents-men | read |
| A16 | Flashback: Zodiac | David E. Williams; American Cinematographer April 2007, theasc.com 2018-03-24 | https://theasc.com/article/flashback-zodiac/ | read |
| A17 | The Office lighting trick would get you fired from other shows, Randall Einhorn said | Fred Topel, Showbiz Cheat Sheet, 2023-03-22 (from the Off the Beat podcast, 2021) | https://www.cheatsheet.com/news/the-office-lighting-trick-would-get-you-fired-from-other-shows-randall-einhorn-said.html | read |
| A18 | Fill Light: The Underdog of Lighting | Art Adams (DP), ProVideo Coalition, 2011-09-27 | https://www.provideocoalition.com/fill-light-the-underdog-of-lighting/ | read |
| A19 | What is Book Lighting: Techniques for Photography & Film | Kyle DeGuzman, StudioBinder, 2023-09-17 | https://www.studiobinder.com/blog/what-is-book-lighting-definition/ | read |
| A20 | Flashback: Fight Club | Christopher Probst, ASC; American Cinematographer November 1999, theasc.com 2019-04-18 | https://theasc.com/article/flashback-fight-club/ | read |
| A21 | The 20th Anniversary of Office Space: DP Tim Suhrstedt Weighs In On Its Oral History | Stacey Wilson Hunt, Entertainment Weekly; repost by Innovative Artists, 2019-01-29 | https://innovative-production.com/production/production-headlines/suhrstedt-tim-office-space-20th-anniversary/ | read |
| A22 | US 5,008,791 A, Low direct glare and wall wash parabolic lighting grid | Ronald N. Caferro; filed 1990-07-19, granted 1991-04-16 (Google Patents) | https://patents.google.com/patent/US5008791 | read |
| A23 | Prismatic Versus Parabolic Fixtures | Jeffrey Kahn, FacilitiesNet, 2009-04-01 | https://www.facilitiesnet.com/lighting/article/Prismatic-Versus-Parabolic-Fixtures--10712 | read |
| A24 | Lighting the Computerized Office (CUergo lighting study) | Alan Hedge, William R. Sims Jr., Franklin D. Becker, Cornell University, reports 1989-1990 | https://ergo.human.cornell.edu/lighting/lilstudy/lilstudy.htm | read |
| A25 | Corridor (Healthcare light guide) | Fagerhult, knowledge hub, undated (page footer 2026) | https://fagerhult.com/knowledge/light-guides/healthcare/corridor | read |
| A26 | IES Guideline and CCT Brochure (illuminance table after the IES Lighting Handbook, 10th edition) | Orion Lighting | https://files.orionlighting.com/resources/RESOURCES/IES%20Brochure/IES%20Guideline%20and%20CCT%20Brochure.pdf | search summary (PDF not readable as text by the fetch tool) |
| A27 | Lighting circulation areas (light study) | ERCO | https://www.erco.com/en_us/designing-with-light/mediaassetpool/light-studies/lighting-circulation-areas-6421/ | search summary (fetch refused, HTTP 429) |
| A28 | Radiance | Wikipedia | https://en.wikipedia.org/wiki/Radiance | read |
| A29 | Effects of inter-reflections on the chromatic structure of the light field | C. Yu, E. Eisemann, S. Pont; Lighting Research & Technology 55(2), 2023 (online 2022), doi 10.1177/14771535211058202 | https://research.tudelft.nl/files/150214483/14771535211058202.pdf | search summary |
| A30 | Lighting principles for older adults (with AARP) | Lighting Research Center, Rensselaer Polytechnic Institute | https://www.lrc.rpi.edu/programs/lightHealth/AARP/designers/lightingOlderAdults/lightingPrinciples.asp | search summary (fetch returned 404) |
| A31 | Illuminating the means of egress | M. Scott Gibbs, PE, Consulting-Specifying Engineer, 2020-03-09 | https://www.csemag.com/articles/illuminating-the-means-of-egress/ | read |
| A32 | Ten things to know about emergency illumination | Sara Schonour, Consulting-Specifying Engineer, 2017-03-23 | https://www.csemag.com/ten-things-to-know-about-emergency-illumination/ | read |
| A33 | Architectural lighting design | Wikipedia | https://en.wikipedia.org/wiki/Architectural_lighting_design | read (first 100,000 characters of the page) |
| A34 | Instrument schedule | Wikipedia | https://en.wikipedia.org/wiki/Instrument_schedule | read |
| A35 | Why Cinematographers Should Hand-Draw Lighting Plots | Jon Fusco, No Film School, 2017-06-07 (DP Ben Smithard) | https://nofilmschool.com/2017/06/cinematographer-lighting-plots | read |
| A36 | 26 51 00.01 Interior lighting fixture schedule (template) | Chicago Public Schools, facilities standards, infrastructure handbook | https://www.cps.edu/globalassets/cps-pages/services-and-supports/school-facilities/facilities-standards/cps-infrastructure-handbook/electrical-new/26-51-00.01-interior-lighting-fixture-schedule.pdf | search summary |

### Game level lighting and engines (G)

| id | title | author or publisher | URL | how read |
|---|---|---|---|---|
| G01 | Lighting (Book 1, Process) | The Level Design Book | https://book.leveldesignbook.com/process/lighting | read |
| G02 | GDC 2018: How to light a level, slides and notes (talk with David Shaver, Naughty Dog, GDC 2018 Level Design Workshop "Invisible Intuition") | Robert Yang, Radiator Blog | https://www.blog.radiator.debacle.us/2018/03/gdc-2018-how-to-light-level-slides-and.html | read |
| G03 | Adding Light | Valve Developer Community | https://developer.valvesoftware.com/wiki/Adding_Light | search summary (fetch refused, HTTP 403) |
| G04 | Developer commentary / Half-Life 2: Episode One (transcript of Valve's commentary nodes) | Combine OverWiki | https://combineoverwiki.net/wiki/Developer_commentary/Half-Life_2:_Episode_One | read |
| G05 | Developer commentary / Half-Life 2: Episode Two | Combine OverWiki | https://combineoverwiki.net/wiki/Developer_commentary/Half-Life_2:_Episode_Two | read (first 100,000 of 119,187 characters) |
| G06 | Lighting Encyclopedia from Joey Lenz | 80.lv | https://80.lv/articles/lighting-encyclopedia-from-joey-lenz/ | read |
| G07 | What is motivated lighting / What is practical lighting | StudioBinder | https://www.studiobinder.com/blog/what-is-motivated-lighting/ | search summary |
| G08 | Environment storytelling in Dishonored 2 (interview with Geoffrey Rosin) | 80.lv | https://80.lv/articles/environment-storytelling-in-dishonored-2/ | read |
| G09 | See how level design lighting helped make The Last of Us more immersive (Peter Tunik's analysis) | 80.lv | https://80.lv/articles/see-how-level-design-lighting-helped-make-the-last-of-us-more-immersive | read |
| G10 | Visually Directing User's Attention in Interactive 3D Environments, SIGGRAPH 2004 poster | Magy Seif El-Nasr, Chinmay Rao (ACM SIGGRAPH History Archives) | https://history.siggraph.org/?p=99418 | read (abstract) |
| G11 | Yellow paint debate | Wikipedia | https://en.wikipedia.org/wiki/Yellow_paint_debate | read |
| G12 | Doom3 Source Code Review: Renderer (Part 3 of 6) | Fabien Sanglard | https://fabiensanglard.net/doom3/renderer.php | read |
| G13 | Dynamic Lighting Principles (idTech4) | KatsBits | https://www.katsbits.com/site/dynamic-lighting-principles/ | read |
| G14 | Basic lighting (Doom III tutorial) | ModDB | https://www.moddb.com/games/doom-iii/tutorials/basic-lighting | search summary |
| G15 | Using Lighting Channels in Unreal Engine (UE 5.9 docs) | Epic Games | https://dev.epicgames.com/documentation/en-us/unreal-engine/using-lighting-channels-in-unreal-engine | read |
| G16 | Using Light Functions in Unreal Engine | Epic Games | https://dev.epicgames.com/documentation/en-us/unreal-engine/using-light-functions-in-unreal-engine | search summary |
| G17 | Stationary Light Mobility in Unreal Engine | Epic Games | https://dev.epicgames.com/documentation/en-us/unreal-engine/stationary-light-mobility-in-unreal-engine | read |
| G18 | Viewport Modes in Unreal Engine | Epic Games | https://dev.epicgames.com/documentation/en-us/unreal-engine/viewport-modes-in-unreal-engine | read |
| G19 | MegaLights in Unreal Engine | Epic Games | https://dev.epicgames.com/documentation/en-us/unreal-engine/megalights-in-unreal-engine | read |
| G20 | Light going through walls (forum thread, 2026-02-03/04) | Epic Developer Community Forums | https://forums.unrealengine.com/t/light-going-through-walls/2696930 | read |
| G21 | Point Lights Bleeding Through Walls (forum thread, answer by bgolus) | Unity Discussions | https://discussions.unity.com/t/point-lights-bleeding-through-walls/826464 | read |
| G22 | Troubleshooting shadows in URP (Unity 6.6 manual) | Unity Technologies | https://docs.unity.com/en-us/engine/6000.6/manual/lighting-overview/lighting/shadows-in-urp/shadows-troubleshooting-urp | read |
| G23 | ShadowCastingMode (Unity 6.6 scripting reference) | Unity Technologies | https://docs.unity.com/en-us/engine/6000.6/script-reference/unityengine/rendering/shadowcastingmode | read |
| G24 | Troubleshooting Light Probes (Unity 6.6 manual) | Unity Technologies | https://docs.unity.com/en-us/engine/6000.6/manual/lighting-overview/direct-and-indirect-lighting/light-probes/troubleshooting | read |
| G25 | Reflection Probes in URP; Reflection Probe component reference (Unity 6.6 manual) | Unity Technologies | https://docs.unity.com/en-us/engine/6000.6/manual/lighting-overview/lighting/reflection-probes/introduction ; https://docs.unity3d.com/Manual/class-ReflectionProbe.html | search summary |
| G26 | Light Explorer window (Unity 6.2 manual) | Unity Technologies | https://docs.unity3d.com/6000.2/Documentation/Manual/LightingExplorer.html | read |
| G27 | Rendering Debugger window reference for URP (Unity 6.6 manual) | Unity Technologies | https://docs.unity.com/en-us/engine/6000.6/manual/analysis/graphics-performance-profiling/in-urp/understand-performance/rendering-debugger/reference | read |
| G28 | Light3D class reference (Godot stable) | Godot Engine documentation | https://docs.godotengine.org/en/stable/classes/class_light3d.html | read |
| G29 | URP 17.6.0 editor source: `Editor/Lighting/UniversalRenderPipelineLightUI.Skin.cs` lines 24-25 (Culling Mask tooltip and warning) | Unity Technologies (local package cache `Frontrooms3D/Library/PackageCache/com.unity.render-pipelines.universal@327d93d1cbc8/`) | local file | read (grep) |
| G30 | FrontRooms shaders: `Frontrooms3D/Assets/Resources/Rendering/FrontRoomsSurface.shader` lines 312-313 and 937-1058; `FrontRoomsDoorGrit.shader` lines 1-9 and 36-81 | FrontRooms project | local file | read (grep) |
| G31 | Creative Assembly stays true to the first movie as Alien: Isolation 2 focus on atmosphere over scale (Archie Whitehead), 2026-09-30 | Shacknews | https://www.shacknews.com/article/150831/creative-assembly-stays-true-to-the-first-movie-as-alien-isolation-2-focus-on-atmosphere-over-scale | read |
| G32 | Report of AMD's video interview with Alien: Isolation lead engine programmer Michael Bailey | DSOGaming | https://dsogaming.com/?p=73877 | search summary (fetch refused, HTTP 403) |
| G33 | The Witcher 4 design lead says the problem with yellow paint in games is subtlety (Miles Tost) | GamesRadar+ | https://www.gamesradar.com/games/the-witcher-4-design-lead-says-the-problem-with-yellow-paint-in-games-is-subtlety-someone-went-into-this-specific-spot-and-painted-a-yellow-line-at-that-point-its-not-necessarily-believable | search summary |
| G34 | Lighting theory for 3D games, part 5: the rise and fall of the cult of hard shadows, 2017-03-29 | Robert Yang, Radiator Blog | https://www.blog.radiator.debacle.us/2017/03/lighting-theory-for-3d-games-part-5.html | read |
| G35 | URP 17.6.0 runtime and shader source: `Runtime/Passes/AdditionalLightsShadowCasterPass.cs` lines 56, 186, 213, 437-460, 517-522; `ShaderLibrary/Lighting.hlsl` lines 345-390; `ShaderLibrary/RealtimeLights.hlsl` lines 245-278 (the shadow and cookie are sampled inside `GetAdditionalLight`, before the layer test); `Runtime/UniversalAdditionalLightData.cs` lines 123-193 | Unity Technologies (same local package cache as L29) | local file | read (grep) |

### Runtime light in generated levels (P)

| id | title | author or publisher | URL | how read |
|---|---|---|---|---|
| P01 | light_dynamic (Source entity page) | Valve Developer Community | https://developer.valvesoftware.com/wiki/light_dynamic | search summary (page returned 403) |
| P02 | Point Lights Bleeding Through Walls (thread, 2021) | Unity Discussions | https://discussions.unity.com/t/point-lights-bleeding-through-walls/826464 | read |
| P03 | Light Leaking With Point Lights (thread) | Epic Developer Community Forums | https://forums.unrealengine.com/t/light-leaking-with-point-lights/2669383 | read |
| P04 | Using Lighting Channels in Unreal Engine | Epic Games documentation | https://dev.epicgames.com/documentation/en-us/unreal-engine/using-lighting-channels-in-unreal-engine | search summary |
| P05 | Lighting effects leak through walls when playing the build (UUM-59476) | Unity Issue Tracker | https://issuetracker.unity.com/issues/13608/lighting-effects-leak-through-walls-when-playing-the-build | read |
| P06 | Atmosphere: Lighting, Shadows and Optimisation (Recursion devlog, 2025-08-19) | Sonetti, itch.io | https://itch.io/devlog/1008191/atmosphere-lighting-shadows-and-optimisation | read |
| P07 | Stationary Light Mobility in Unreal Engine | Epic Games documentation | https://dev.epicgames.com/documentation/en-us/unreal-engine/stationary-light-mobility-in-unreal-engine | read |
| P08 | Doom3 Source Code Review: Renderer (Part 3 of 6) | Fabien Sanglard | https://mail.fabiensanglard.net/doom3/renderer.php | read |
| P09 | Making DOOM 3 Mods: Vis Portals | id Software (iddevnet, dhewm3 mirror) | https://iddevnet.dhewm3.org/doom3/visportals.html | read |
| P10 | func_areaportal | Valve Developer Community | https://developer.valvesoftware.com/wiki/Func_areaportal | search summary |
| P11 | Graph coloring | Wikipedia | https://en.wikipedia.org/wiki/Graph_coloring | read (first 100,000 characters) |
| P12 | Using objects in Rooms and Portals (Godot 3.6) | Godot Engine documentation | https://docs.godotengine.org/en/3.6/tutorials/3d/portals/using_objects_in_rooms_and_portals.html | read |
| P13 | Clip Volumes (CRYENGINE 3 manual) | Crytek | https://cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/19379670 | read |
| P14 | Light | Minecraft Wiki | https://minecraft.wiki/w/Light | read (first 100,000 characters) |
| P15 | Sector (light levels and lighting effects in Doom) | Doom Wiki and Doom community pages | https://doomwiki.org/wiki/Sector | search summary (site returned 403) |
| P16 | 2D Visibility (2012, updated 2018 and 2020) | Amit Patel, Red Blob Games | https://www.redblobgames.com/articles/visibility/ | read |
| P17 | Thin wall field of view (2021) | Red Blob Games | https://www.redblobgames.com/x/2128-thin-wall-fov/ | read |
| P18 | Fast 2D shadows in Unity using 1D shadow mapping (2018-02-26) | Rob Ware, Game Developer | https://www.gamedeveloper.com/programming/fast-2d-shadows-in-unity-using-1d-shadow-mapping | read |
| P19 | 2D Pixel Perfect Shadows | Matt DesLauriers, lwjgl-basics wiki | https://github.com/mattdesl/lwjgl-basics/wiki/2D-Pixel-Perfect-Shadows | read |
| P20 | A Fast Voxel Traversal Algorithm for Ray Tracing (Eurographics 1987) | John Amanatides, Andrew Woo | https://diglib.eg.org/handle/10.2312/egtp19871000 | search summary |
| P21 | DOOM (2016) - Graphics Study | Adrian Courrèges | https://www.adriancourreges.com/blog/2016/09/09/doom-2016-graphics-study/ | read |
| P22 | Rendering the Hellscape of Doom Eternal (SIGGRAPH 2020 Advances) | Jean Geffroy, Axel Gneiting, Yixin Wang (id Software) | https://advances.realtimerendering.com/s2020/RenderingDoomEternal.pdf | search summary (PDF over the fetch size limit) |
| P23 | Practical Clustered Shading (SIGGRAPH 2013 course; CEDEC 2013) | Emil Persson (Avalanche Studios) | https://www.humus.name/Articles/PracticalClusteredShading.pdf | search summary (PDF had no extractable text) |
| P24 | More Efficient Virtual Shadow Maps for Many Lights (IEEE TVCG 2015) | Ola Olsson, Markus Billeter, Erik Sintorn, Viktor Kämpe, Ulf Assarsson | https://research.chalmers.se/en/publication/214871 | search summary |
| P25 | Lightning in a backrooms game (thread) | Epic Developer Community Forums | https://forums.unrealengine.com/t/lightning-in-a-backrooms-game/1930877 | read |
| P26 | Anemoiapolis (game page) | Andrew Quist, itch.io | https://q-andrew.itch.io/anemoiapolis | read |
| P27 | Kane Parsons on how he created the Backrooms film (2026-05-26) | Film Shrine / The Tab | https://thetab.com/filmshrine/filmshrine/2026/05/26/kane-parsons-how-he-created-the-backrooms-nightmare-world-film-interview/ | read |
| P28 | How 'Backrooms' Used Blender and Practical Locations to Build a Horrifying World on the Big Screen | No Film School | https://nofilmschool.com/backrooms-blender | read |
| P29 | Backrooms (web series) | Wikipedia | https://en.wikipedia.org/wiki/Backrooms_(web_series) | read |
| P30 | The Backrooms 1998: app info (detected technologies) | SteamDB | https://steamdb.info/app/1985930/info | search summary (page returned 403) |
| P31 | internal: URP 17.6.0 package source, `Runtime/ForwardLights.cs` 685-700 and 770-850, `Runtime/RenderingLayerUtils.cs` 125-133, `Runtime/UniversalAdditionalLightData.cs` 116-208, `ShaderLibrary/RealtimeLights.hlsl` 155-171, `ShaderLibrary/Lighting.hlsl` 147-153 | Unity Technologies (installed package `Frontrooms3D/Library/PackageCache/com.unity.render-pipelines.universal@327d93d1cbc8/`) | local files | read (grep and line ranges) |
| P32 | internal: FrontRooms code, `Assets/Resources/Rendering/FrontRoomsSurface.shader` 49, 279, 312, 929-966; `Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.cs` 4008-4030, 4198-4310; `Assets/Scripts/FrontRoomsMap/FrontRoomsMap.cs` 57 | FrontRooms main project (read only) | local files | read (grep and line ranges) |
| P33 | New P.T.-style game set in a Japanese underground passageway (The Exit 8) | 80.lv | https://80.lv/articles/new-p-t-style-game-set-in-a-japanese-underground-passageway/ | read |
| P34 | Escape the Backrooms | Wikipedia | https://en.wikipedia.org/wiki/Escape_the_Backrooms | read |
| P35 | `neo/renderer/RenderWorld_portals.cpp` (Doom 3 GPL source, dhewm3) | id Software / dhewm3, Debian sources | https://sources.debian.org/src/dhewm3/1.5.1~pre%2Bgit20200905%2Bdfsg-1/neo/renderer/RenderWorld_portals.cpp | read |
| P36 | Light shines through walls when technology is set to Future (thread) | Roblox Developer Forum | https://devforum.roblox.com/t/light-shines-through-walls-when-technology-is-set-to-future/2452508 | read |
| P37 | Troubleshooting light probes (Unity 6.6 manual) | Unity Technologies | https://docs.unity3d.com/Manual/light-probes-troubleshooting.html | search summary |
| P38 | Behind PikPok's real-time lighting setup for Into the Dead: Our Darkest Days | Unity Technologies (case study) | https://unity.com/resources/pikpok-into-the-dead-our-darkest-days | read |
| P39 | [Released] Corgi Cached Shadows for URP (asset thread) | Unity Discussions | https://discussions.unity.com/t/released-corgi-cached-shadows-for-urp-bake-your-real-time-shadows-for-mobile-games/914013 | read |
| P40 | URP Rendering Layers OK on webgl?! Because manual says no on openGL (thread, Unity 6.3) | Unity Discussions | https://discussions.unity.com/t/urp-rendering-layers-ok-on-webgl-because-manual-says-no-on-opengl/1714166 | read |
| P41 | Lighting System - Optimization (Slimegeon devlog, April 2023) | zaklev, itch.io | https://zaklev.itch.io/slimegeon/devlog/523128/lighting-system-optimization | read |

## Lighting · 光照优化 (sub-chat of `lighting`), 2026-12-04: sources of `30_air.md` and `media_candidates.md`

Six research agents of the sub-chat read these on 2026-12-04 (notes kept in `~/FrontRoomsVisualWork/lighting/air/research/H1-H6`, digest H0). "how read": read = fetched and read; search summary = only a search engine's summary was seen. Rows are as the notes recorded them; where two ids name the same source both are kept (H146 = H201, H139 = H307, H141 = H308, H136 = H312, H137 = H311, H145 = H304, H110 = H305, H203 = H303, H208 = H301, H210 = H319, H219 = H324, H402 = H509, H424 = H646). Ids of the other sections of this file (S, F, M, A, G, P) are cited in `30_air.md` by their own ids and not repeated here.

### Film and photography haze (H101-H147)

| id | what | URL | how read | licence |
|---|---|---|---|---|
| H101 | Theatrical smoke and fog; Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Theatrical_fog | read | CC BY-SA 4.0 |
| H102 | Haze machine; Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Haze_machine | read | CC BY-SA 4.0 |
| H103 | How smoke can make your shots look magical; Neil Oseman (DP), RedShark News; 2024-02-11 ("Replay" of an earlier piece) | https://www.redsharknews.com/how-smoke-can-make-your-shots-look-magical | read | publisher copyright |
| H104 | DF-50 Diffusion Hazer (product page); Reel EFX; undated page; linked SDS 2017 | https://www.reelefx.com/product.125 | read | manufacturer copyright |
| H105 | DF-50 DMX Cracked Oil Machine (rental listing); Panavision / Panalux; undated | https://www.panavision.com/lighting/lighting-products/lighting-accessories/product-detail/xrf72a1-df-50-dmx-cracked-oil-machine | read | publisher copyright |
| H106 | ATMOSPHERE APS / ATMe hazers (0.5-0.7 micron, MDG Neutral mineral-oil fluid); MDG; undated | https://www.mdgfog.com/en/atmosphereaps?market=1 | search summary (fetch refused by the tool) | manufacturer copyright |
| H107 | Unique 2.1 DMX Hazer (rental listing); Panavision / Panalux (maker Look Solutions); undated | https://www.panavision.com/lighting/lighting-products/lighting-accessories/product-detail/xmmmoaz-unique-2-1-dmx-hazer | read | publisher copyright |
| H108 | Filmmaking diffusion: haze, fog, smoke; Rubidium Wu, PremiumBeat; 2019-07-31 | https://www.premiumbeat.com/blog/filmmaking-diffusion-haze-fog-smoke/ | read | publisher copyright |
| H109 | ANSI E1.5-2009 (R2024), Theatrical Fog Made With Aqueous Solutions of Di- and Trihydric Alcohols; ESTA, via ANSI webstore; 2009, reaffirmed 2024 | https://webstore.ansi.org/standards/esta/ansie12009r2024 | search summary (standard sold; listing only) | standard is copyrighted by ESTA |
| H110 | Smoke and haze (Equity safe and sanitary regulations); Actors' Equity Association; undated (same page as H305) | https://www.actorsequity.org/resources/Producers/safe-and-sanitary/smoke-and-haze/ | read | publisher copyright |
| H111 | Smoke and haze: frequently asked questions; Actors' Equity Association; undated | https://actorsequity.org/resources/producers/safe-and-sanitary/smoke-and-haze/faqs | read | publisher copyright |
| H112 | Safety Bulletin #10 (atmospheric fog and haze), with Addendum A and 10A awareness sheet; Industry-Wide Labor-Management Safety Committee, CSATF; revised 2019 | https://www.csatf.org/safety_bulletin_10/ | search summary (PDF did not read as text) | publisher copyright |
| H113 | Uncanny Valley: Blade Runner 2049; Rachael Bosley, American Cinematographer (December 2017 issue); theasc.com 2018-03-06; 2017 / 2018 | https://theasc.com/article/uncanny-valley-blade-runner-2049/ | read | ASC copyright |
| H114 | Blade Runner: Cronenweth's photography; Herb A. Lightman and Richard Patterson; American Cinematographer July 1982; theasc.com 2020-08-14; 1982 / 2020 | https://theasc.com/article/blade-runner-cronenweths-photography/ | read | ASC copyright |
| H115 | Darkness Descends on The X-Files (John Bartley); American Cinematographer, June 1995, pp. 30-34 (nxtbook digital edition); 1995 | https://nxtbook.com/nxtbooks/ac/ac199506/index.php?startid=32 | search summary (page refused, HTTP 403) | ASC copyright |
| H116 | Hazed and confused: atmospheric vs camera filter; Barry Andersson (director and DP), Rosco Spectrum blog; 2016-07-12 | https://spectrum.rosco.com/index.php/2016/07/hazed-and-confused-atmospheric-vs-camera-filter | read | Rosco copyright |
| H117 | Alien and Its Photographic Challenges; Derek Vanlint (first person; byline ASC Staff); American Cinematographer August 1979 (vol. 60 no. 8); theasc.com 2017-07-04; 1979 / 2017 | https://theasc.com/article/alien-and-its-photographic-challenges/ | read | ASC copyright |
| H118 | Flashback: Seven (1995) ("Seven: Sins of a Serial Killer"); David E. Williams; American Cinematographer October 1995; theasc.com 2017-06-01; 1995 / 2017 | https://theasc.com/article/flashback-seven-1995/ | read | ASC copyright |
| H119 | Continuity with Haze (forum thread; Deakins' reply 2024-04-20); Roger Deakins and members, rogerdeakins.com Lighting forum; 2024-04-18 to 2024-04-20 | https://www.rogerdeakins.com/?p=215776 | read | forum post copyright |
| H120 | Lives Under Siege: The Goldfinch and 1917; Rachael Bosley, interview with Roger Deakins ASC BSC; theasc.com; 2020-01-13 | https://theasc.com/article/lives-under-siege-the-goldfinch-and-1917/ | read | ASC copyright |
| H121 | Roger Deakins, ASC, BSC: Lighting Sicario (The Film Book blog, companion to AC October 2015); Benjamin B, theasc.com; 2015-10-16 | https://theasc.com/blog/the-film-book/sicario-interview-with-roger-deakins-asc-bsc | read | ASC copyright |
| H122 | Using Mist (filters) (forum thread; Deakins' reply 2023-04-02); Roger Deakins and members, rogerdeakins.com Camera forum; 2023-03-29 to 2023-04-02 | https://www.rogerdeakins.com/?p=199361 | read | forum post copyright |
| H123 | Hatching a Franchise (Alien retrospective); British Cinematographer; undated | https://britishcinematographer.co.uk/?p=34349 | search summary (page refused, HTTP 403) | publisher copyright |
| H124 | In Camera: John Bartley shoots The X-Files on the edge of darkness; interview transcribed on EatTheCorn (TenThirteen interviews database); original print source not named; 1995-08-01 | https://www.eatthecorn.com/?p=1911 | read | original publisher copyright |
| H125 | Production: Severance; Katie Kasperson, Definition magazine; 2025-05-13 | https://definitionmagazine.com/features/production-severance/ | read | publisher copyright |
| H126 | Tyndall Effect; Bella Mody, Chemistry LibreTexts; undated | https://chem.libretexts.org/Bookshelves/Physical_and_Theoretical_Chemistry_Textbook_Maps/Supplemental_Modules_(Physical_and_Theoretical_Chemistry)/Physical_Properties_of_Matter/Solutions_and_Mixtures/Colloid/Tyndall_Effect | read | CC BY-NC-SA 4.0 |
| H127 | Tyndall effect; Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Tyndall_effect | read | CC BY-SA 4.0 |
| H128 | Fragments of Science, 6th edition, essay V "Dust and Disease"; John Tyndall; Project Gutenberg eBook 24527; 1879 edition | https://www.gutenberg.org/cache/epub/24527/pg24527.txt | read (characters 300,000-400,000 of the text, the luminous-beam passages) | public domain |
| H129 | Crepuscular rays (section 3.2.3.11.4); WMO International Cloud Atlas; 2017 edition | https://cloudatlas.wmo.int/en/crepuscular-rays.html | read | WMO copyright |
| H130 | Crepuscular rays; Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Crepuscular_rays | read | CC BY-SA 4.0 |
| H131 | The Science of Smoke; Neil Oseman (DP), neiloseman.com; 2018-07-16, updated 2022-01-19 | https://neiloseman.com/?p=10366 | read | author copyright |
| H132 | Smoke and Fog (Shot Craft column); Jay Holben, American Cinematographer / theasc.com; 2018-10-28 | https://theasc.com/blog/shot-craft/smoke-and-fog | read | ASC copyright |
| H133 | Gregory Crewdson's epic effects; Smithsonian Magazine; undated in summary | https://www.smithsonianmag.com/arts-culture/gregory-crewdsons-epic-effects-48744461/ | search summary (page refused, HTTP 403) | publisher copyright |
| H134 | Interior view of Grand Central Terminal, New York, N.Y. (object 2013/2.88); University of Michigan Museum of Art; print dated 1930-1950 | https://umma.umich.edu/objects/interior-view-of-grand-central-terminal-new-york-n-y-2013-2-88 | search summary (page refused, HTTP 403) | museum record; image rights with holder |
| H135 | Veiling glare (Wikipedia); ISO 9358:1994 Optics and optical instruments, Veiling glare of image forming systems (ISO listing); Wikipedia; ISO; accessed 2026-12-04; standard 1994, confirmed 2019 | https://en.wikipedia.org/wiki/Veiling_glare and https://www.iso.org/standard/17042.html | read (Wikipedia); search summary (ISO page refused, HTTP 403) | Wikipedia CC BY-SA 4.0; ISO copyright |
| H136 | Anti-halation backing; Wikipedia; accessed 2026-12-04 (same source as H312) | https://en.wikipedia.org/wiki/Anti-halation_backing | read | CC BY-SA 4.0 |
| H137 | Kodak Enhances Vision3; Bill Desowitz, American Cinematographer / theasc.com; 2025-08-22 (same article as H311) | https://theasc.com/article/kodak-enhances-vision3/ | read | ASC copyright |
| H138 | CineStill 800T retailer and review pages (red halation around point sources); various (search result summaries); 2025-2026 | https://petapixel.com/2026/09/11/a-glowing-endorsement-of-cinestills-super-popular-800t-film/ | search summary | publisher copyright |
| H139 | On the cause of disability glare and its dependence on glare angle, age and ocular pigmentation; J. J. Vos, Clinical and Experimental Optometry 86(6):363-370, doi 10.1111/j.1444-0938.2003.tb03080.x (TNO repository record); 2003 (same paper as H307) | https://repository.tno.nl/SingleDoc?docId=8955 | read (abstract) | publisher copyright |
| H140 | equivalent veiling luminance (ILV 17-22-104); CIE e-ILV; current | https://cie.co.at/node/6840 | read | CIE copyright |
| H141 | Contrast as a depth cue; R. P. O'Shea, S. G. Blackburn, H. Ono; Vision Research 34(12):1595-1604, doi 10.1016/0042-6989(94)90116-3 (Murdoch University research portal); 1994 (same source as H308) | https://researchportal.murdoch.edu.au/esploro/outputs/journalArticle/Contrast-as-a-depth-cue/991005543080007891 | read (abstract) | publisher copyright |
| H142 | The foggy effect of egocentric distance in a nonverbal paradigm; B. Dong, A. Chen, Y. Zhang, Y. Zhang, M. Zhang, T. Zhang; Scientific Reports 11:14398, doi 10.1038/s41598-021-93380-9; 2021 | https://pmc.ncbi.nlm.nih.gov/articles/PMC8277830 | read; re-read by H0 on 2026-12-04 for its review of fog-chamber studies (20-30 % by day, 55-60 % at night) | CC BY 4.0 |
| H143 | PureHaze Fluid (product page); Le Maitre Ltd; undated | https://lemaitreltd.com/products/smoke-fog-haze/smoke-fog-haze-fluids/purehaze-fluid | read | manufacturer copyright; claims are the maker's own |
| H144 | The Cinematography of "Chernobyl"; Neil Oseman (DP), neiloseman.com (first on RedShark News); 2020-08-27 | https://neiloseman.com/?p=11320 | read | author copyright |
| H145 | Journal abstract on personal exposures to theatrical fogs and hazes in the entertainment industry (doi 10.1080/15459620590952215; title, authors and journal not verified), and the related report "Atmospheric Effects in the Entertainment Industry" (University of British Columbia for SHAPE, 2003); publisher abstract page (Informa / Taylor & Francis); ASEPO-hosted report; 2005; 2003 (same DOI as H304, which names the paper) | https://informahealthcare.com/doi/abs/10.1080/15459620590952215 and https://asepo.wildapricot.org/resources/Documents/SHAPE%20Report%202003.pdf | search summary (abstract page refused, HTTP 403; report not opened) | publisher copyright |
| H146 | Workplace smoking policies in the United States: results from a national survey of more than 100,000 workers; K. K. Gerlach, D. R. Shopland, A. M. Hartman, J. T. Gibson, T. F. Pechacek; Tobacco Control 6(3):199-206; 1997 (data 1992-93) (same source as H201) | https://pmc.ncbi.nlm.nih.gov/articles/PMC1759575 | read | open access (PMC) |
| H147 | Home photography ideas: atmospheric rays of light using a fog machine; James Paterson, Digital Camera World; updated 2020-07-23 | https://www.digitalcameraworld.com/tutorials/home-photography-ideas-atmospheric-rays-of-light-using-a-fog-machine | read (excerpt) | publisher copyright |

### Air of US offices c.1985-1993 (H201-H235)

| id | what | URL | how read | licence |
|---|---|---|---|---|
| H201 | Workplace smoking policies in the United States: results from a national survey of more than 100,000 workers; Gerlach KK, Shopland DR, Hartman AM, Gibson JT, Pechacek TF; Tobacco Control 6(3):199-206; 1997-09 (same source as H146) | https://pmc.ncbi.nlm.nih.gov/articles/PMC1759575 | read (abstract page; full text not seen) | BMJ copyright; numbers only |
| H202 | 1986 Surgeon General's Report: The Health Consequences of Involuntary Smoking (MMWR Perspectives); CDC, MMWR; 1986 | https://www.cdc.gov/mmwr/preview/mmwrhtml/00000837.htm | read | US government work, public domain |
| H203 | Indoor Air Quality; Proposed Rule, 59 FR 15968-16039 (withdrawn 66 FR 64946, 2001-12-17, search summary); OSHA, US Department of Labor (Federal Register); 1994-04-05 (same document as H303) | https://www.govinfo.gov/content/pkg/FR-1994-04-05/html/94-7619.htm | read (full text fetched and grepped); see H303 for the H0 re-check of the 18-95 ug/m3 attribution | public domain |
| H204 | Challenges in developing ventilation and indoor air quality standards: the story of ASHRAE Standard 62; Andrew Persily (NIST); Building and Environment 91; 2015 | https://pmc.ncbi.nlm.nih.gov/articles/PMC6605073 | read | NIST author manuscript, US government work |
| H205 | Indoor Air Facts No. 4 (revised): Sick Building Syndrome; US EPA, Air and Radiation (reprint EPA 402-F-94-001); 1991-02 | https://www.epa.gov/sites/default/files/2014-08/documents/sick_building_factsheet.pdf | read (pages 2-4 as extracted text); page 1 search summary | public domain |
| H206 | Respiratory Health Effects of Passive Smoking: Lung Cancer and Other Disorders, EPA/600/6-90/006F; US EPA; 1992-12 (release 1993-01-07) | https://archive.epa.gov/epa/indoor-air-quality-iaq/respiratory-health-effects-passive-smoking.html | search summary | public domain |
| H207 | Why cigarette smoke is blue or white (A Moment of Science); Don Glass; Indiana Public Media (WFIU/WTIU, Indiana University); 2019-09-16 | https://www.ipm.org/amomentofscience/why-cigarette-smoke-is-blue-or-white/ | read | copyright Trustees of Indiana University |
| H208 | Determining Size-Specific Emission Factors for Environmental Tobacco Smoke Particles; Klepeis NE, Apte MG, Gundel LA, Sextro RG, Nazaroff WW; Aerosol Science & Technology 37:780-790; 2003-10 (same source as H301) | https://eta-publications.lbl.gov/publications/determining-size-specific-emission | search summary | journal copyright; LBNL preprint on eScholarship |
| H209 | Passive Smoking in a Displacement Ventilated Room; Erik Bjorn, Peter V. Nielsen; Indoor Air '96 Nagoya; Aalborg University report no. 69; 1996 (report 1997) | https://vbn.aau.dk/en/publications/passive-smoking-in-a-displacement-ventilated-room-2 | read (repository abstract page) | Aalborg University repository |
| H210 | Method of Predicting Smoke Movement in Atria With Application to Smoke Management, NISTIR 5516; John H. Klote, NIST; 1994-11 (same source as H319) | https://nvlpubs.nist.gov/nistpubs/Legacy/IR/nistir5516.pdf | read (text extracted, PDF not kept) | US government work |
| H211 | PTEAM study: "Personal exposure to airborne particles and metals: results from the Particle TEAM study in Riverside, California" (Ozkaynak et al. 1996) and Clayton et al. 1993; RTI International and US EPA; Journal of Exposure Analysis and Environmental Epidemiology; 1993, 1996 (fieldwork fall 1990) | https://www.rti.org/publication/personal-exposure-airborne-particles-and-metals-results-particle-team-study-riverside | search summary | journal copyright |
| H212 | Level 0; Backrooms Wiki (wikidot), community authors; revision 51, 2026-11-07 | https://backrooms-wiki.wikidot.com/level-0 | read | CC BY-SA 3.0; paraphrased only |
| H213 | Assessment of indoor fine aerosol contributions from environmental tobacco smoke and cooking with a portable nephelometer; authors per search records Brauer M, Hirtle R, Lang B, Ott W (not seen on the page); J Expo Anal Environ Epidemiol 10:136-144; 2000 | https://www.nature.com/articles/7500076 | search summary (page needs login) | journal copyright |
| H214 | Passive Smoking: Beliefs, Attitudes, and Exposures -- United States, 1986; CDC, MMWR; about 1988 | https://www.cdc.gov/mmwr/preview/mmwrhtml/00000014.htm | read | public domain |
| H215 | What does mold smell like?; US EPA; updated 2026-09-08 | https://www.epa.gov/node/217605 | read | public domain |
| H216 | Mold Remediation in Schools and Commercial Buildings Guide, Chapter 1 (EPA 402-K-01-001); US EPA; 2001, reprinted 2008-09 | https://19january2025snapshot.epa.gov/mold/mold-remediation-schools-and-commercial-buildings-guide-chapter-1 | read (chapter page); 48-hour rule search summary | public domain |
| H217 | Hygroscopic effects on the mobility and mass of cigarette smoke particles; authors not seen; British Library catalogue record; 2015-08 | https://eld.bl.uk/catalog/100056002084_0x000001 | search summary | journal copyright |
| H218 | The "sick" building syndrome in the office environment: the Danish town hall study; Peter Skov, Ole Valbjorn (Danish Indoor Climate Study Group); Environment International 13(4-5):339-349, DOI 10.1016/0160-4120(87)90190-5; 1987 | https://www.aivc.org/resource/sick-building-syndrome-office-environment-danish-town-hall-study | search summary | journal copyright (Elsevier) |
| H219 | Aerosol formulae (industrial hygiene handout); T. Peters, University of Iowa; undated (same source as H324) | https://myweb.uiowa.edu/tpeters/IH1/Aerosols/AerosolFormulae.pdf | search summary | course material |
| H220 | Ventilation and Air Quality in Offices (fact sheet; reprint 402-F-94-003); US EPA, Air and Radiation; revised 1990-07 | https://www.epa.gov/sites/default/files/2014-08/documents/ventilation_factsheet.pdf | read (text extracted, PDF not kept) | public domain |
| H221 | Deposition of Tobacco Smoke Particles in a Low Ventilation Room; Mindi Xu, Matty Nematollahi, Richard G. Sextro, Ashok J. Gadgil, William W. Nazaroff; Aerosol Science and Technology 20(2), DOI 10.1080/02786829408959676; 1994-01 | https://indoor.lbl.gov/publications/deposition-tobacco-smoke-particles | read (abstract page) | journal copyright |
| H222 | Thirdhand Smoke; Washington State Department of Health; undated | https://doh.wa.gov/tr/node/9089 | search summary | state government page |
| H223 | US 4,248,162 A, Table with electrostatic air purifier/cleaner; S. Merrill Skeist; Spellman High Voltage Electronics Corp.; filed 1979-07-26, granted 1981-02-03 | https://patents.google.com/patent/US4248162 | read | US patent, public record |
| H224 | Healthy Buildings newsletter ("Health & Comfort" issue) on smoking in offices and the 585-office survey; Healthy Buildings International (HBI); 1991-09/10 | https://aivc.org/sites/default/files/airbase_5444.pdf | read (OCR text extracted, PDF not kept) | industry newsletter; tobacco-industry funding per H225 |
| H225 | Manufacturing Credibility: The National Energy Management Institute and the Tobacco Institute's Strategy for Indoor Air Quality; Rebecca B. Campbell, Edith D. Balbach; American Journal of Public Health 101(3):497-503; 2011-03 | https://pmc.ncbi.nlm.nih.gov/articles/PMC3036691 | read | journal copyright (PMC copy) |
| H226 | Controlled experiments measuring personal exposure to PM2.5 in close proximity to cigarette smoking (with Ott et al. 2014 bus-stop figures from the same search); Acevedo-Bolton V et al.; Indoor Air 24; 2014 | https://pubmed.ncbi.nlm.nih.gov/23808850/ | search summary | journal copyright |
| H227 | Slide Logic: The Emergence of Presentation Software and the Prehistory of PowerPoint; Computer History Museum (blog); undated in summary | https://computerhistory.org/blog/slide-logic-the-emergence-of-presentation-software-and-the-prehistory-of-powerpoint/ | search summary | museum blog |
| H228 | Smoke-filled room; Wikipedia; live page | https://en.wikipedia.org/wiki/Smoke-filled_room | search summary | CC BY-SA 4.0 |
| H229 | A history of PowerPoint; J. B. Crawford (computer.rip newsletter); 2021-06-02 | https://computer.rip/2021-06-02-a-history-of-powerpoint.html | search summary | author's newsletter |
| H230 | 3M overhead projectors began new era of classroom visual aids; EdTech Magazine; 2017-02-14 | https://edtechmagazine.com/k12/article/2017/02/3m-overhead-projectors-began-new-era-classroom-visual-aids | search summary | magazine copyright |
| H231 | Article on the history of the "smoke-filled room"; Time; undated in summary | https://time.com/4324031/smoke-filled-room-history/ | search summary | Time copyright |
| H232 | Mauna Loa CO2 annual mean (co2_annmean_mlo.txt); NOAA Global Monitoring Laboratory (early data C. D. Keeling, Scripps); live data file | https://gml.noaa.gov/webdata/ccgg/trends/co2/co2_annmean_mlo.txt | read | NOAA data, public domain; citation requested |
| H233 | ASHRAE 62-1989 Appendix D CO2 relationship (about 0.30 L/min per person at 1.2 met; 1,000 ppm vs 15 cfm with 300 ppm outdoors) as summarised in AIVC papers (Mudarri; airbase 13642); AIVC; undated in summary | https://www.aivc.org/sites/default/files/airbase_10533.pdf | search summary | AIVC library |
| H234 | USDA directive DR 4400-006 citing the GSA Smoking Regulation of 1987-02-02 (with CIA reading-room memos of 1986-87, not opened); US Department of Agriculture; about 1987 (archived 2009) | https://webarchive.library.unt.edu/web/20090115164845/http:/www.ocio.usda.gov/directives/doc/DR4400-006.pdf | search summary | public domain |
| H235 | Indoor air pollutants: exposure and health effects (WHO EURO Reports and Studies 78, Nordlingen meeting 8-11 June 1982); WHO Regional Office for Europe (AIVC catalogue record); 1983 | https://www.aivc.org/resource/indoor-air-pollutants-exposure-and-health-effects | search summary (catalogue and ASHRAE handbook summary) | WHO copyright |

### Physics and perception of light in indoor air (H301-H334)

| id | what | URL | how read | licence |
|---|---|---|---|---|
| H301 | Determining size-specific emission factors for environmental tobacco smoke particles (Aerosol Sci. Technol. 37:780-790); N. E. Klepeis, M. G. Apte, L. A. Gundel, R. G. Sextro, W. W. Nazaroff; LBL; 2003 (same source as H208) | https://eta-publications.lbl.gov/publications/determining-size-specific-emission | read (abstract page) | publisher ©; abstract only |
| H302 | Review of aerosol mass scattering efficiencies from ground-based measurements since 1990 (JGR 112, D16203); J. L. Hand, W. C. Malm; 2007 | https://doi.org/10.1029/2007JD008484 | search summary | AGU ©; coarse-mode values not obtained |
| H303 | Indoor Air Quality, proposed rule, Federal Register 59(65), section III.C.3(d); US Occupational Safety and Health Administration; 1994-04-05 (same document as H203) | https://www.govinfo.gov/content/pkg/FR-1994-04-05/html/94-7619.htm | read (characters 100,000-200,000 of the page); the 18-95 ug/m3 attribution re-checked in the full text by H0 on 2026-12-04 (measured in smoker-occupied residences; offices judged about the same) | US government work, public domain |
| H304 | Exposures to atmospheric effects in the entertainment industry (J. Occup. Environ. Hyg. 2:277-284); K. Teschke et al.; 2005 (same DOI as H145) | https://informahealthcare.com/doi/abs/10.1080/15459620590952215 | search summary | publisher ©; the related 2003 report gives a range up to 17.1 mg/m³ |
| H305 | Theatrical Smoke and Haze Regulations; Actors' Equity Association; page undated (PDFs revised 2026-08-31) (same page as H110) | https://actorsequity.org/resources/producers/safe-and-sanitary/smoke-and-haze | read | © AEA |
| H306 | How we measure visibility; Met Office; undated | https://weather.metoffice.gov.uk/guides/observations/how-we-measure-visibility | read | Crown copyright |
| H307 | On the cause of disability glare and its dependence on glare angle, age and ocular pigmentation (Clin. Exp. Optom. 86:363-370); J. J. Vos; 2003 (same paper as H139) | https://umcg-anes.netlify.app/publications/vos03 | read (abstract with the age-adjusted Stiles-Holladay equation) | publisher ©; CIE general equation constants not read |
| H308 | Contrast as a depth cue (Vision Res. 34:1595-1604); R. P. O'Shea, S. G. Blackburn, H. Ono; 1994 (same source as H141) | https://researchportal.murdoch.edu.au/esploro/outputs/journalArticle/Contrast-as-a-depth-cue/991005543080007891 | read (abstract) | Elsevier © |
| H309 | Physically-based glare effects for digital images (SIGGRAPH 95, pp. 325-334); G. Spencer, P. Shirley, K. Zimmerman, D. P. Greenberg; 1995 | https://en-cg-web.coecis.cornell.edu/pubs/1995/SSZG95.html | search summary (page timed out) | ACM © |
| H310 | Veiling glare in high dynamic range imaging (SIGGRAPH 2007); E.-V. Talvala, A. Adams, M. Horowitz, M. Levoy; 2007 | https://graphics.stanford.edu/papers/glare_removal/ | read (project page) | ACM © |
| H311 | Kodak Enhances Vision3; Bill Desowitz, American Cinematographer (theasc.com); 2025-08-22 (same article as H137) | https://theasc.com/articles/kodak-enhances-vision3 | read | ASC © |
| H312 | Anti-halation backing; Wikipedia; accessed 2026-12-04 (same source as H136) | https://en.wikipedia.org/wiki/Anti-halation_backing | read | CC BY-SA |
| H313 | Distance perception of vehicle rear lights in fog (Human Factors 43:442-451); V. Cavallo, M. Colomb, J. Doré; 2001 | https://swov.nl/en/publicatie/distance-over-estimation-vehicle-rear-lights-fog | search summary (SWOV abstract); the 55-60 % night-time range is confirmed through H142's review (re-read by H0, 2026-12-04) | publisher © |
| H314 | Speed perception fogs up as visibility drops (Nature 392:450); R. J. Snowden, N. Stimpson, R. A. Ruddle; 1998 | https://ideas.repec.org/a/nat/nature/v392y1998i6675d10.1038_33049.html | search summary (via citing papers) | Nature © |
| H315 | Foggy perception slows us down (eLife 1:e00031); P. Pretto, J.-P. Bresciani, G. Rainer, H. H. Bülthoff; 2012 | https://elifesciences.org/articles/00031 | search summary (page did not load) | CC BY |
| H316 | A power law for contrast discrimination (Vision Res. 21:457-467); G. E. Legge; 1981 | https://legge.dl8.umn.edu/sites/legge.psych.umn.edu/files/files/media/legge81_a_power_law_for_contrast_discrimination.pdf | search summary | Elsevier ©, author copy |
| H317 | A computational and experimental investigation of the human thermal plume (J. Fluids Eng. 128:1251); B. A. Craven, G. S. Settles; 2006 | https://asmedc.silverchair.com/fluidsengineering/article-abstract/128/6/1251/478021/A-Computational-and-Experimental-Investigation-of | search summary | ASME © |
| H318 | ANSI/ASHRAE Standard 55, addenda d-g (air speed, draft) and the 3 °C / 4 °C vertical temperature limit; ASHRAE; 2004-2021 addenda | https://www.ashrae.org/File%20Library/Technical%20Resources/Standards%20and%20Guidelines/Standards%20Addenda/55-2004_ad55d_e_f_g.pdf | search summary | ASHRAE © |
| H319 | Method of predicting smoke movement in atria with application to smoke management (NISTIR 5516); J. H. Klote, NIST; 1994 (same source as H210) | https://nvlpubs.nist.gov/nistpubs/Legacy/IR/nistir5516.pdf | search summary (with Klote's 1999 HPAC article) | US government work |
| H320 | Atmospheric scattering; Andrew T. Young, SDSU green-flash pages; 2004-2025 | https://aty.sdsu.edu/explain/optics/scatter.html | read | © A. T. Young |
| H321 | Crepuscular Rays, India (Image of the Day); NASA Earth Observatory; 2011-10-31 | https://science.nasa.gov/earth/earth-observatory/crepuscular-rays-india-76261/ | read | NASA, generally not copyrighted |
| H322 | Human contrast threshold and astronomical visibility (MNRAS 442:2600; arXiv:1405.4209); A. Crumey; 2014 | https://arxiv.org/abs/1405.4209 | read (abstract only; the PDF could not be parsed) | arXiv licence |
| H323 | Absorption and Scattering of Light by Small Particles (Wiley), BHMIE listing; Draine's port; C. F. Bohren, D. R. Huffman; B. T. Draine (port); 1983 | https://www.astro.princeton.edu/~draine/scat/bhmie/bhmie.f | search summary | book Wiley ©; port free for research |
| H324 | Aerosol formulae (industrial hygiene course sheet); T. Peters, University of Iowa; undated (same source as H219) | https://myweb.uiowa.edu/tpeters/IH1/Aerosols/AerosolFormulae.pdf | search summary | educational |
| H325 | Turbulent gravitational convection from maintained and instantaneous sources (Proc. R. Soc. A 234:1); B. R. Morton, G. I. Taylor, J. S. Turner; 1956 | https://ntrs.nasa.gov/api/citations/19930007195/downloads/19930007195.pdf (citing report; original not reached) | search summary | Royal Society © |
| H326 | On the blue colour of the sky, the polarization of skylight, and on the polarization of light by cloudy matter generally (Proc. R. Soc. 17:223-233); J. Tyndall; 1869 | https://doi.org/10.1098/rspl.1868.0033 | search summary | public domain by age |
| H327 | Richard Zsigmondy, facts and presentation speech, Nobel Prize in Chemistry 1925; Nobel Prize Outreach; 1925 / web | https://www.nobelprize.org/prizes/chemistry/1925/zsigmondy/facts/ | search summary | © Nobel Prize Outreach |
| H328 | Application of Fourier analysis to the visibility of gratings (J. Physiol. 197:551-566); F. W. Campbell, J. G. Robson; 1968 | https://pmc.ncbi.nlm.nih.gov/articles/PMC1351748 | search summary | publisher © |
| H329 | The glare effect and the perception of luminosity (Perception 30:209); also Yoshida et al., Brightness of the glare illusion (2008); D. Zavagno, G. Caputo; A. Yoshida et al.; 2001; 2008 | https://acnpsearch.tweb-dev.unibo.it/singlejournalindex/80993235 ; https://www.cl.cam.ac.uk/~rkm38/pdfs/yoshida08bgi.pdf | search summary (Yoshida's numbers only partly seen, not used) | publishers © |
| H330 | A Ghost Story: Haunted House; Jon Witmer, American Cinematographer (theasc.com); 2017-08-08 | https://theasc.com/articles/a-ghost-story-haunted-house | read | ASC © |
| H331 | Contrast thresholds of the human eye (JOSA 36:624-643); H. R. Blackwell; 1946 | https://www.ncbi.nlm.nih.gov/pubmed/20274431 | search summary (no numbers obtained) | Optica © |
| H332 | Guide to Instruments and Methods of Observation (CIMO Guide), Part I ch. 9, Measurement of visibility, preliminary 2018 edition; World Meteorological Organization; 2018 | https://old.wmo.int/extranet/pages/prog/www/IMOP/publications/CIMO-Guide/Prelim_2018_ed/8_I_9_en_MR_tc.pdf | search summary (PDF could not be parsed) | WMO © |
| H333 | ASHRAE Handbook, HVAC Applications, ch. 58 Room air distribution; ASHRAE; 2019 | https://handbook.ashrae.org/Handbooks/A19/IP/a19_ch58/a19_ch58_ip.aspx | search summary | ASHRAE © |
| H334 | Indoor air pollution, tobacco smoke, and public health (Science 208:464-472); J. L. Repace, A. H. Lowrey; 1980 | https://scilit.net/publications/5522788c90fd126f9217fd1a32ac1a5a | search summary (its numbers taken via H303) | AAAS © |

### Games with air, and airless counter-examples (H401-H441)

| id | what | URL | how read | licence |
|---|---|---|---|---|
| H401 | Low Complexity, High Fidelity: INSIDE Rendering (slides, OCR text); Playdead (Mikkel Gjoel, Mikkel Svendsen), GDC 2016; Internet Archive item; 2016 (uploaded 2016-10-17) (same talk as H507 (slide text; H507 is the session page)) | https://archive.org/details/GDC2016Gjoel (text: https://dn790000.ca.archive.org/0/items/GDC2016Gjoel/GDC2016-Gjoel_djvu.txt); official PDF https://github.com/playdeadgames/publications/blob/master/INSIDE/rendering_inside_gdc2016.pdf not opened (13.3 MB) | read (OCR text of the slides) | Playdead copyright |
| H402 | INSIDE Presentations; Playdead blog; not dated (c.2016-2018) (same page as H509) | https://blog.playdead.com/articles/inside_presentations/inside_publications.html | read | Playdead copyright |
| H403 | The Lighting of INSIDE; Marek Bogdan, Playdead blog; 2016 | https://blog.playdead.com/articles/the_lighting_of_inside/lighting_of_inside.html | read | Playdead copyright |
| H404 | GDC 2016: Limbo devs share tips on coding games with striking art styles; Game Developer; 2016-01-04 | https://www.gamedeveloper.com/programming/gdc-2016-i-limbo-i-devs-share-tips-on-coding-games-with-striking-art-styles | read | publisher copyright |
| H405 | Limbo (video game); Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Limbo_(video_game) | read (first 100,000 characters) | CC BY-SA 4.0 |
| H406 | Bringing 1979's hide and seek horror to 2014 with Alien: Isolation; Sinan Kubba, Engadget; 2014-01-07 | https://www.engadget.com/2014-01-07-bringing-1979s-hide-and-seek-horror-to-2014-with-alien-isolati.html | read | publisher copyright |
| H407 | Tube TVs, VCRs and magnets give Alien: Isolation its signature look; Timothy J. Seppala, Engadget; 2014-10-07 | https://www.engadget.com/2014-10-07-alien-isolation-launch-interview.html | read | publisher copyright |
| H408 | First Look: Behind the Terror of Alien: Isolation; Sid Shuman (answers by the creative lead), PlayStation Blog; 2014-03-26 | https://blog.playstation.com/2014/03/26/first-look-behind-the-terror-of-alien-isolation/ | read | publisher copyright |
| H409 | AMD and Creative Assembly Collaborate to Deliver the Ultimate Alien: Isolation Experience; AMD (press release); 2014-08-23 | https://ir.amd.com/news-events/press-releases/detail/550/amd-and-creative-assembly-collaborate-to-deliver-the-ultimate-alien-isolationtm-experience | read | AMD copyright |
| H410 | Creative Assembly says Alien: Isolation 2's custom tech enabled a realistic atmosphere Unreal Engine 5 couldn't; Demi Williams with Rob Dwiar, TechRadar; 2026-09-22 | https://www.techradar.com/gaming/creative-assembly-says-alien-isolation-2s-custom-tech-enabled-a-realistic-atmosphere-unreal-engine-5-couldnt-we-felt-that-a-custom-solution-would-give-us-that-perfect-frame-response-that-you-want-in-that-kind-of-really-really-dark-environment | read | publisher copyright |
| H411 | Multi-Scale Global Illumination in Quantum Break (course notes); Ari Silvennoinen, Ville Timonen (Remedy), SIGGRAPH 2015 Advances in Real-Time Rendering; 2015 | https://www.advances.realtimerendering.com/s2015/SIGGRAPH_2015_Remedy_Notes.pdf | search summary (PDF over 10 MB) | Remedy copyright |
| H412 | Volumetric Effects of The Last of Us: Part Two (talk entry and abstract); Artem Kovalovs (Naughty Dog); ACM SIGGRAPH History Archives; SIGGRAPH 2020 | https://history.siggraph.org/learning/volumetric-effects-of-the-last-of-us-part-two-by-kovalovs | read | ACM / author copyright |
| H413 | Creating the Atmospheric World of Red Dead Redemption 2: A Complete and Integrated Solution (course page and abstract); Fabian Bauer (Rockstar), SIGGRAPH 2019 Advances in Real-Time Rendering; 2019-07-29 | https://advances.realtimerendering.com/s2019/index.htm | read (abstract; 232 MB PPTX not opened) | Rockstar / course copyright |
| H414 | Kak v Red Dead Redemption 2 ustroeny vizualnye effekty (summary of the SIGGRAPH 2019 talk, in Russian); Artyom Kaleev, DTF; 2019-08-06 | https://dtf.ru/gamedev/62607-kak-v-red-dead-redemption-2-ustroeny-vizualnye-effekty | read (secondary) | publisher copyright |
| H415 | Silent Hill 2 remake revealed, first gameplay details and design changes announced; Motoi Okamoto (Konami) and Mateusz Lenart (Bloober Team), PlayStation Blog; 2022-10-19 | https://blog.playstation.com/2022/10/19/silent-hill-2-remake-revealed-first-gameplay-details-and-design-changes-announced/ | read | publisher copyright |
| H416 | Digital Foundry findings on Silent Hill 2 remake PS5 performance (864p in heavy fog), as reported by the press; Tech4Gamers and other outlets reporting Digital Foundry; 2024-10 | https://tech4gamers.com/?p=280531 | search summary | publisher copyright |
| H417 | GDC 13: Kojima: photorealism requires an artist's eye; MCV staff, MCV/Develop; 2013-03-27 | https://www.mcvuk.com/development-news/gdc-13-kojima-photorealism-requires-artists-eye/ | read | publisher copyright |
| H418 | Metal Gear Solid V: Graphics Study; Adrian Courreges; 2017-12-15 | http://www.adriancourreges.com/blog/2017/12/15/mgs-v-graphics-study | read (secondary frame analysis) | author copyright |
| H419 | Inside Dead Space #1: Remaking a Classic; EA (Motive); not dated (c.2022) | https://www.ea.com/inside-ea/news/inside-dead-space-1-remaking-a-classic | read | EA copyright |
| H420 | Motive Shares Details on the Development of Dead Space Remake; 80.lv; 2021-07-26 | https://80.lv/articles/motive-shares-details-on-the-development-of-dead-space-remake | read (reports Motive's written interview) | publisher copyright |
| H421 | 'Dead Space': Harnessing the Power of Light and Darkness (session page); Guillaume Goudreault (EA Motive), GDC Vault; GDC 2023 (same talk as light_design S15) | https://gdcvault.com/play/1029020/-Dead-Space-Harnessing-the | read (session page; same talk as light_design S15) | GDC / UBM copyright |
| H422 | env_volumetric_fog_controller key values (Valve Developer Community) and VolumetricFogParameters (s&box API); Valve Developer Community; Facepunch (s&box); accessed 2026-12-04 | https://developer.valvesoftware.com/wiki/Env_volumetric_fog_controller ; https://sbox.game/dev/api/Sandbox.VolumetricFogParameters | search summary (wiki returned 403) | wiki content licence not checked |
| H423 | The making of Senua's Saga: Hellblade 2 - Ninja Theory interviewed; Ian Dean, Creative Bloq; 2024-08-21 | https://www.creativebloq.com/3d/video-game-design/the-making-of-senua-s-saga-hellblade-2 | search summary (body did not load) | publisher copyright |
| H424 | The Backrooms; Wikipedia; accessed 2026-12-04 (same page as H646 and light_design S18) | https://en.wikipedia.org/wiki/The_Backrooms | read (first 100,000 characters; same page as light_design S18, re-read for the photo) | CC BY-SA 4.0 |
| H425 | Backrooms (web series); Wikipedia; last edited 2026-11-26 (same page as light_design P29) | https://en.wikipedia.org/wiki/Backrooms_(web_series) | read (same page as light_design P29, re-read for the look) | CC BY-SA 4.0 |
| H426 | How Production Designer Danny Vermette Made Backrooms Real: Portals, Platforms, and Practical Terror; Susannah Edelbaum, The Credits (Motion Picture Association); 2026-06-10 | https://www.motionpictures.org/2026/06/how-production-designer-danny-vermette-made-backrooms-real-portals-platforms-practical-terror/ | read | publisher copyright |
| H427 | Backrooms (film); Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Backrooms_(film) | read (first 100,000 characters) | CC BY-SA 4.0 |
| H428 | POOLS (game page and developer reply); tensori, itch.io; accessed 2026-12-04 | https://tensori.itch.io/pools | read | developer copyright |
| H429 | Structural deviations drive an uncanny valley of physical places (Journal of Environmental Psychology 82, 101844); Alexander Diel, Michael Lewis (Cardiff University); 2022 | https://orca.cardiff.ac.uk/id/eprint/151790 | search summary (repository returned 403) | CC BY (per search summary) |
| H430 | Developer commentary/Portal (transcript); Combine OverWiki (commentary by Valve); accessed 2026-12-04 | https://combineoverwiki.net/wiki/Developer_commentary/Portal | read | commentary text Valve copyright; wiki licence not checked |
| H431 | The Unique Lighting of Mirror's Edge (slide transcript); David Larsson (Illuminate Labs), Henrik Halen (EA DICE), GDC 2009, on SlideShare; 2009 | https://www.slideshare.net/slideshow/henrikgdc09-compat/3128065 | read (transcript truncated) | authors' copyright |
| H432 | Severance Cinematographer On Using Light And Darkness To Create That Eerie Innie Aesthetic [Interview]; Vanessa Armstrong, /Film; updated 2026-06-16 | https://www.slashfilm.com/871990/severance-cinematographer-on-using-light-and-darkness-to-create-that-eerie-innie-aesthetic-interview | read | publisher copyright |
| H433 | The Stanley Parable (searches for developer statements on its office lighting; none found); Wikiquote, Wikipedia and search results; accessed 2026-12-04 | https://en.wikiquote.org/wiki/The_Stanley_Parable ; https://en.wikipedia.org/wiki/The_Stanley_Parable | search summary | CC BY-SA (Wikimedia) |
| H434 | How Were Backrooms' Found Footage Scenes Shot? Director Kane Parsons Explains How It Compares To His YouTube Series; Sarah El-Mahmoud, CinemaBlend; updated 2026-05-26 | https://www.cinemablend.com/movies/how-were-backrooms-found-footage-scenes-shot-director-kane-parsons-compares-youtube-series-interview | read | publisher copyright |
| H435 | Vertical bleeding or smearing from a saturated portion of an image; Teledyne Vision Solutions (formerly FLIR) knowledge base; 2015-06-29 | https://teledynevisionsolutions.com/support/support-center/troubleshooting/iis/vertical-bleeding-or-smearing-from-a-saturated-portion-of-an-image | read | Teledyne copyright |
| H436 | VHS; Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/VHS | read (first 100,000 characters) | CC BY-SA 4.0 |
| H437 | Silent Hill (video game); Wikipedia; accessed 2026-12-04 | https://en.wikipedia.org/wiki/Silent_Hill_(video_game) | read (first 100,000 characters) | CC BY-SA 4.0 |
| H438 | Stylistic fog from Firewatch with Unity's PostFX v2; Alex Vanden Abeele, AVA blog (based on Jane Ng's GDC 2015 talk The Art of Firewatch); 2018-08-02 | https://grrava.blogspot.com/2018/08/stylistic-fog-from-firewatch-with.html | read (secondary) | author copyright |
| H439 | Alien: Isolation is still a terrifying audiovisual masterpiece; PC Gamer; not seen | https://www.pcgamer.com/alien-isolation-is-still-a-terrifying-audiovisual-masterpiece/ | search summary (page body did not load) | publisher copyright |
| H440 | Control remains one of the best showcases for ray tracing (settings and performance analysis); PC Gamer; not seen | https://www.pcgamer.com/control-system-requirements-settings-benchmarks-and-performance-analysis/ | search summary | publisher copyright |
| H441 | 24 Things We Learned from Kane Parsons' Backrooms Commentary; Bloody Disgusting; not seen | https://bloody-disgusting.com/editorials/3977110/24-things-we-learned-from-kane-parsons-backrooms-commentary/ | search summary (page returned 403) | publisher copyright |

### Techniques for URP 17.6, costs, occlusion (H501-H556)

| id | what | URL | how read | licence |
|---|---|---|---|---|
| H501 | Unity-URP-Volumetric-Light: README and source (VolumetricFogRenderPass.cs, VolumetricFog.hlsl, VolumetricShadows.hlsl, VolumetricFogVolumeComponent.cs, VolumetricFogRenderPassEvent.cs); CristianQiu (GitHub); repo pushed 2026-10-16 | https://github.com/CristianQiu/Unity-URP-Volumetric-Light | read (README and code at main; repo metadata via api.github.com) | MIT |
| H502 | Universal RP 17.6.0 package source: Core.hlsl, RealtimeLights.hlsl, Clustering.hlsl, ForwardLights.cs, AdditionalLightsShadowCasterPass.cs, UniversalRenderPipeline.cs, ShaderConfig.cs (universal-config), UniversalRendererData.cs, ValidationHandler.cs, UniversalRendererRenderGraph.cs, CHANGELOG.md; Unity Technologies; 17.6.0 (installed) | local package cache of the project (com.unity.render-pipelines.universal@17.6.0) | read | Unity Companion License |
| H503 | Publications (entry: Volumetric fog: Unified, compute shader based solution to atmospheric scattering, SIGGRAPH 2014); Bartlomiej Wronski; page undated; talk 2014 | https://bartwronski.com/publications/ | read | author's site |
| H504 | Atmospheric scattering and volumetric fog algorithm, part 1; Bartlomiej Wronski, Game Developer; 2014-12-08 | https://gamedeveloper.com/programming/atmospheric-scattering-and-volumetric-fog-algorithm-part-1 | read | publisher's site |
| H505 | Fog Volumes arrive in Godot 4; Clay John, Godot Engine blog; 2022-07-06 | https://godotengine.org/article/fog-volumes-arrive-in-godot-4 | read | Godot site |
| H506 | Volumetric fog and fog volumes (stable docs); Godot Engine documentation; current (read 2026-12-04) | https://docs.godotengine.org/en/stable/tutorials/3d/volumetric_fog.html | read | CC BY 3.0 (Godot docs) |
| H507 | Low Complexity, High Fidelity - INSIDE Rendering (session overview); Mikkel Gjoel, Mikkel Svendsen (Playdead), GDC Vault; GDC 2016 (same talk as H401 (session page; H401 is the slide text)) | https://gdcvault.com/play/1023002/Low-Complexity-High-Fidelity-INSIDE | read (overview only; slide PDF too large for the fetch tool) | GDC Vault |
| H508 | Depth Aware Upsampling; Mikkel Gjoel (personal blog); undated | https://pixelmager.github.io/depth_aware_upsampling/upsampling | read | author's site |
| H509 | INSIDE Presentations; Playdead blog; undated (same page as H402) | https://blog.playdead.com/articles/inside_presentations/inside_publications.html | read (list only; "INSIDE Shipping on iOS" PDF not decodable) | Playdead |
| H510 | GPU Gems 3, ch. 23: High-Speed, Off-Screen Particles; Iain Cantlay, NVIDIA; 2007 | https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-23-high-speed-screen-particles | read | NVIDIA online edition |
| H511 | A Practical Analytic Single Scattering Model for Real Time Rendering (project page); Bo Sun, Ravi Ramamoorthi, Srinivasa Narasimhan, Shree Nayar; ACM TOG / SIGGRAPH 2005 | https://www.cs.columbia.edu/%7ebosun/sig05.htm | read (page; paper PDF not parseable by the fetch tool) | authors' page |
| H512 | Participating Media: Single Scattering Model (project page); CMU ILIM; 2005 | https://www.cs.cmu.edu/~ILIM/projects/LT/scattering_model/scattering_model.html | read | CMU page |
| H513 | In-Scattering Demo; Miles Macklin; 2010-05-29 | https://blog.mmacklin.com/2010/05/29/in-scattering-demo/ | read | author's blog |
| H514 | An Analytical Solution to Single Scattering in Homogeneous Participating Media (CGF 28(2) 329-335); follow-up Pegoraro, Schott, Parker EGSR 2010; HPG poster; Vincent Pegoraro, Steven G. Parker (Eurographics); 2009 | https://diglib.eg.org/handle/10.2312/CGF.v28i2pp329-335 | search summary (publisher page returned 403) | publisher |
| H515 | fog (article); Inigo Quilez; undated | https://iquilezles.org/articles/fog/ | read | author's site |
| H516 | Exponential Height Fog in Unreal Engine; Epic Games documentation; current (read 2026-12-04) | https://dev.epicgames.com/documentation/en-us/unreal-engine/exponential-height-fog-in-unreal-engine | read | Epic docs |
| H517 | Volumetric Light Beam documentation (home); Tech Salad (saladgamer.com); v2.2.10 | https://saladgamer.com/vlb-doc/ | read | vendor docs |
| H518 | Buto - Volumetric Fog and Volumetric Lighting for URP (Asset Store); OccaSoftware; v7.13.1, 2026-08-18 | https://assetstore.unity.com/packages/vfx/shaders/fullscreen-camera-effects/buto-2022-volumetric-fog-volumetric-lighting-height-fog-urp-258881 | read | Standard Unity Asset Store EULA |
| H519 | Buto documentation (home); OccaSoftware; read 2026-12-04 | https://docs.occasoftware.com/buto | read | vendor docs |
| H520 | Buto documentation, Additional Lights; OccaSoftware; read 2026-12-04 | https://docs.occasoftware.com/buto/additional-lights | read | vendor docs |
| H521 | [RELEASED] Buto, Volumetric Fog and Volumetric Lighting (thread); OccaSoftware and users, Unity Discussions; 2022-11-29 onward | https://discussions.unity.com/t/released-buto-volumetric-fog-and-volumetric-lighting/901596 | read | forum |
| H522 | Volumetric Fog & Mist 2 (Asset Store); Kronnect; v31.4.6 (as displayed), 2026-11-12 | https://assetstore.unity.com/packages/tools/gui/volumetric-fog-mist-2-162694 | read | Standard Unity Asset Store EULA |
| H523 | Volumetric Fog & Mist 2 (Fab listing); Kronnect; undated | https://www.fab.com/listings/09590198-c602-4ee8-9982-0026575c7a0d | read | listing |
| H524 | Volumetric Light Beam (Asset Store); Tech Salad; v2.2.10, 2026-11-12 | https://assetstore.unity.com/packages/vfx/shaders/volumetric-light-beam-99888 | read | Standard Unity Asset Store EULA |
| H525 | VLB docs, Dynamic Occlusion (Depth Buffer) SD; Tech Salad; read 2026-12-04 | https://saladgamer.com/vlb-doc/comp-dynocclusion-sd-depthbuffer/ | read | vendor docs |
| H526 | VLB docs, Volumetric Shadow HD; Tech Salad; read 2026-12-04 | https://saladgamer.com/vlb-doc/comp-shadow-hd/ | read | vendor docs |
| H527 | VLB docs, Optimization; Tech Salad; read 2026-12-04 | https://saladgamer.com/vlb-doc/optimization/ | read | vendor docs |
| H528 | Ethereal URP 2026 - Volumetric Lighting & Fog (Asset Store); ARTnGAME; v2.9.3, 2026-10-18 | https://assetstore.unity.com/packages/tools/particles-effects/ethereal-urp-2026-volumetric-lighting-fog-274279 | read | Standard Unity Asset Store EULA |
| H529 | Ethereal URP developer posts (spot light shadows from URP 11, per-light power, light array); ARTnGAME, Unity Discussions thread 822663; various | https://discussions.unity.com/t/95-off-3-sale-save-600-bundle-offer-ethereal-urp-volumetric-lighting-atmosphere-and-fog-system-for-the-urp/822663 | search summary (page 225 read: no technical content) | forum |
| H530 | Render Pipelines strategy for 2026 (first post); oliverschnabel, Unity Discussions (official thread); 2026-02-23 | https://discussions.unity.com/t/render-pipelines-strategy-for-2026/1710004 | read | forum |
| H531 | Render Pipelines strategy for 2026, post #219; Matjio, Unity Discussions; 2026-02-27 | https://discussions.unity.com/t/render-pipelines-strategy-for-2026/1710004/219 | read | forum |
| H532 | Unity roadmap: Rendering & Visual Effects; Unity; read 2026-12-04 | https://unity.com/roadmap/unity-platform/rendering-visual-effects | read (no fog card in captured text) | Unity |
| H533 | HDRP 17.5 System Requirements; Unity documentation; 17.5 | https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.5/manual/System-Requirements.html | read | Unity docs |
| H534 | Create a texture in the render graph system (6000.3); Unity documentation; 6000.3 | https://docs.unity.com/en-us/engine/6000.3/manual/render-pipelines/universal-render-pipeline/customizing-urp/render-graph/working-with-textures/create-a-texture | read | Unity docs |
| H535 | Injection points reference (6000.3); Unity documentation; 6000.3 | https://docs.unity.com/en-us/engine/6000.3/manual/render-pipelines/universal-render-pipeline/customizing-urp/inject-a-render-pass/custom-pass-injection-points | read | Unity docs |
| H536 | Harness Apple GPUs with Metal (WWDC20 session 10602); Apple; 2020 | https://developer.apple.com/videos/play/wwdc2020/10602/ | read (transcript) | Apple |
| H537 | MacBook Pro (16-inch, Nov 2023) - Tech Specs; Apple Support; 2023 | https://support.apple.com/en-us/117737 | read | Apple |
| H538 | iPad Pro 11-inch (M4) - Tech Specs; Apple Support; 2024 | https://support.apple.com/en-us/119892 | read | Apple |
| H539 | A17 Pro specifications (LowEndMac tech specs; cpu-monkey A17 Pro GPU); LowEndMac; cpu-monkey; 2026 / undated | https://lowendmac.com/2026/apple-a17-pro-tech-specs/ ; https://www.cpu-monkey.com/en/igpu-apple_a17_pro_6_gpu_cores | search summary (cpu-monkey returned 403 to direct fetch) | third-party aggregators |
| H540 | Clustered volumetric fog; Panagiotis Christopoulos Charitos, Arm Community blog; 2017-05-30 | https://developer.arm.com/community/arm-community-blogs/b/mobile-graphics-and-gaming-blog/posts/clustered-volumetric-fog | read | Arm |
| H541 | WebGL2 (Unity 7.0 alpha manual page); Unity documentation; 7000.0 | https://docs.unity.com/en-us/engine/7000.0/manual/platform-specific/webgl/develop/graphics/web-gl2 | read | Unity docs |
| H542 | Compare WebGPU and WebGL2 (6000.6); Unity documentation; 6000.6 | https://docs.unity.com/en-us/engine/6000.6/manual/platform-specific/webgl/develop/graphics/web-graphics-apis-intro | read | Unity docs |
| H543 | Limitations of the WebGPU graphics API (6000.6); Unity documentation; 6000.6 | https://docs.unity.com/en-us/engine/6000.6/manual/platform-specific/webgl/develop/graphics/web-gpu/limitations | read | Unity docs |
| H544 | Unity 6.6 adds WebGPU, build analysis and CoreCLR prep (and similar coverage); AlternativeTo; Cinevva; 2026-09 | https://alternativeto.net/news/2026/9/unity-6-6-adds-webgpu-build-analysis-and-coreclr-prep/ | search summary | third-party news |
| H545 | EXT_color_buffer_float; Khronos WebGL extension registry; rev. 8, 2017-04-19 | https://registry.khronos.org/webgl/extensions/EXT_color_buffer_float/ | read | Khronos |
| H546 | WebGL best practices; MDN Web Docs; read 2026-12-04 | https://developer.mozilla.org/en-US/docs/Web/API/WebGL_API/WebGL_best_practices | read | CC BY-SA 2.5 (MDN) |
| H547 | Optimize a render graph (6000.5); Unity documentation; last updated 2026-09-15 | https://docs.unity.com/en-us/engine/6000.5/manual/render-pipelines/universal-render-pipeline/customizing-urp/render-graph/optimize.md | read | Unity docs |
| H548 | VLB docs, Volumetric Dust Particles; Tech Salad; read 2026-12-04 | https://saladgamer.com/vlb-doc/comp-dustparticles/ | read | vendor docs |
| H549 | Particle System GPU instancing (6000.3); Unity documentation; 6000.3 | https://docs.unity.com/en-us/engine/6000.3/manual/materials-and-shaders/built-in/shader-built-in-birp/shader-standard-particle-shaders/particle-system-optimization/part-sys-instancing | read | Unity docs |
| H550 | Visual Effect Graph 17.3, System Requirements; Unity documentation; 17.3 | https://docs.unity3d.com/Packages/com.unity.visualeffectgraph@17.3/manual/System-Requirements.html | read | Unity docs |
| H551 | URP Particles Lit / Unlit shader pages (soft particles and camera fading need the Depth Texture); Unity documentation; 6000.6 | https://docs.unity3d.com/Manual/urp/particles-lit-shader.html | search summary | Unity docs |
| H552 | Free blue noise textures; Christoph Peters, Moments in Graphics; 2016-12-22 (updated 2017-01-31) | https://momentsingraphics.de/BlueNoise.html | read | textures CC0 |
| H553 | Real-time Volumetric Lighting in Participating Media (EG 2009 short paper); Balazs Toth, Tamas Umenhoffer (Eurographics); 2009 | https://diglib.eg.org/handle/10.2312/egs.20091048.057-060 | search summary | publisher |
| H554 | Removing Banding in Linelight; Mikkel Gjoel (personal blog); 2022-01-22 | https://pixelmager.github.io/linelight/banding | read | author's site |
| H555 | Understanding SC 2.3.1: Three Flashes or Below Threshold (WCAG 2.2); W3C WAI; current | https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html | read | W3C document licence |
| H556 | Cascaded Light Propagation Volumes (Kaplanyan, Dachsbacher, I3D 2010) and LPV-based multiple scattering (Billeter, Sintorn, Assarsson); TU Wien news; Chalmers; 2010 | https://informatics.tuwien.ac.at/news/329 ; https://www.cse.chalmers.se/~uffe/multi_scatter.pdf | search summary | publishers |

### Reference media sources (H601-H649; the candidates themselves are in `media_candidates.md`)

| id | what | URL | how read | licence |
|---|---|---|---|---|
| H601 | Blade Runner [FILMGRAB] (gallery of 60 frames); FILMGRAB (film-grab.com); posted 2010-06-23 | https://film-grab.com/2010/06/23/blade-runner/ | read (HTML parsed; frames looked at as thumbnails in a local contact sheet) | frames (c) the film's rights holder; site gives no licence |
| H602 | Alien [FILMGRAB] (65 frames); FILMGRAB; posted 2013-07-24 | https://film-grab.com/2013/07/24/alien/ | read (same method) | as H601 |
| H603 | The Post [FILMGRAB] (65 frames; DP Janusz Kaminski per page); FILMGRAB; posted 2020-03-09 | https://film-grab.com/2020/03/09/the-post/ | read (same method) | as H601 |
| H604 | Se7en [FILMGRAB] (65 frames); FILMGRAB; posted 2013-09-09 | https://film-grab.com/2013/09/09/seven/ | read (same method) | as H601 |
| H605 | The Hudsucker Proxy [FILMGRAB] (65 frames; DP Roger Deakins per page); FILMGRAB; posted 2014-10-06 | https://film-grab.com/2014/10/06/the-hudsucker-proxy/ | read (same method) | as H601 |
| H606 | Close Encounters of the Third Kind [FILMGRAB] (65 frames); FILMGRAB; posted 2012-11-20 | https://film-grab.com/2012/11/20/close-encounters-of-the-third-kind/ | read (same method) | as H601 |
| H607 | Tinker Tailor Soldier Spy [FILMGRAB] (64 frames); FILMGRAB; posted 2013-10-02 | https://film-grab.com/2013/10/02/tinker-tailor-soldier-spy/ | read (same method) | as H601 |
| H608 | The Silence of the Lambs [FILMGRAB] (65 frames); FILMGRAB; posted 2013-07-03 | https://film-grab.com/2013/07/03/the-silence-of-the-lambs/ | read (same method) | as H601 |
| H609 | The Goldfinch [FILMGRAB] (65 frames; DP Roger Deakins per page); FILMGRAB; posted 2026-06-19 | https://film-grab.com/2026/06/19/the-goldfinch/ | read (same method) | as H601 |
| H610 | All The President's Men [FILMGRAB] (55 frames; DP Gordon Willis per page); FILMGRAB; posted 2024-02-13 | https://film-grab.com/2024/02/13/all-the-presidents-men/ | read (same method) | as H601 |
| H611 | Zodiac [FILMGRAB] (63 frames); FILMGRAB; posted 2010-06-23 | https://film-grab.com/2010/06/23/zodiac/ | read (same method) | as H601 |
| H612 | Playtime [FILMGRAB] (59 frames; DP Jean Badal per page); FILMGRAB; posted 2023-02-01 | https://film-grab.com/2023/02/01/playtime/ | read (same method) | as H601 |
| H613 | The Apartment [FILMGRAB] (44 frames; DP Joseph LaShelle per page); FILMGRAB; posted 2022-05-26 | https://film-grab.com/2022/05/26/the-apartment/ | read (same method) | as H601 |
| H614 | Brazil [FILMGRAB] (62 frames); FILMGRAB; posted 2010-10-04 | https://film-grab.com/2010/10/04/brazil/ | read (same method) | as H601 |
| H615 | Steam store appdetails JSON (screenshots, trailers) for apps 304430, 214490, 870780, 2531310, 2124490, 1693980, 2663530, 2653790, 1703340, 480490; Valve (Steam store); fetched 2026-12-04 | https://store.steampowered.com/api/appdetails?appids=304430 | read (JSON) | store data; screenshots (c) each publisher |
| H616 | INSIDE store page (10 screenshots, 3 trailers); Playdead / Steam; released 2016-07-07 | https://store.steampowered.com/app/304430/INSIDE/ | read via H615; screenshots looked at as 600x338 thumbnails | (c) Playdead |
| H617 | Alien: Isolation store page (8 screenshots); Creative Assembly, SEGA / Steam; released 2014-10-06 | https://store.steampowered.com/app/214490/Alien_Isolation/ | read via H615; thumbnails looked at | (c) SEGA |
| H618 | CONTROL Ultimate Edition store page (8 screenshots); Remedy Entertainment / Steam; released 2020-08-27 (game 2019) | https://store.steampowered.com/app/870780/Control_Ultimate_Edition/ | read via H615; thumbnails looked at | (c) Remedy |
| H619 | SILENT HILL 2 (2024) store page (10 screenshots); Bloober Team, KONAMI / Steam; released 2024-10-07 | https://store.steampowered.com/app/2124490/SILENT_HILL_2/ | read via H615; thumbnails looked at | (c) KONAMI |
| H620 | Dead Space (2023) store page (10 screenshots); Motive, Electronic Arts / Steam; released 2023-01-27 | https://store.steampowered.com/app/1693980/Dead_Space/ | read via H615; thumbnails looked at | (c) Electronic Arts |
| H621 | POOLS store page (13 screenshots; already in light_design SOURCES as M24 for water); Tensori / Steam; released 2024-04-26 (also light_design M24) | https://store.steampowered.com/app/2663530/POOLS/ | read via H615; thumbnails looked at | (c) Tensori |
| H622 | The Exit 8 store page (5 screenshots); KOTAKE CREATE, PLAYISM / Steam; released 2023-11-29 | https://store.steampowered.com/app/2653790/The_Exit_8/ | read via H615; thumbnails looked at | (c) KOTAKE CREATE |
| H623 | The Stanley Parable: Ultra Deluxe store page (6 screenshots); Crows Crows Crows / Steam; released 2022-04-27 | https://store.steampowered.com/app/1703340/The_Stanley_Parable_Ultra_Deluxe/ | read via H615; thumbnails looked at | (c) Crows Crows Crows |
| H624 | The Last of Us Part II Remastered store page (14 screenshots); Naughty Dog, Nixxes / PlayStation Publishing / Steam; released 2025-04-03 | https://store.steampowered.com/app/2531310/The_Last_of_Us_Part_II_Remastered/ | read via H615; thumbnails looked at | (c) Sony Interactive Entertainment |
| H625 | File:Chicago Union Station 1943.jpg ("In the waiting room of the Union Station"); Jack Delano (FSA/OWI) via Wikimedia Commons; 1943-01 | https://commons.wikimedia.org/wiki/File:Chicago_Union_Station_1943.jpg | read (Commons API metadata; thumbnail looked at) | public domain |
| H626 | File:Grand Central rays of sunlight.jpg; unknown author, published 1950, via Wikimedia Commons; published 1950 | https://commons.wikimedia.org/wiki/File:Grand_Central_rays_of_sunlight.jpg | read (API metadata; thumbnail) | public domain (Commons: first freely licensed version of this view) |
| H627 | File:Grand Central sculpt of light - Photograph by Anthony Angel.jpg; Angelo Rizzuto ("Anthony Angel"), via Wikimedia Commons; 1953-08 | https://commons.wikimedia.org/wiki/File:Grand_Central_sculpt_of_light_-_Photograph_by_Anthony_Angel.jpg | read (API metadata; thumbnail) | public domain |
| H628 | File:Hammershøi Dust motes dancing.jpg ("Dust Motes Dancing in the Sunbeams"); Vilhelm Hammershoi (painting) via Wikimedia Commons; 1900 | https://commons.wikimedia.org/wiki/File:Hammersh%C3%B8i_Dust_motes_dancing.jpg | read (API metadata; thumbnail) | public domain |
| H629 | File:Hammershoi sunlight.jpg ("Sunbeams or Sunlight"); Vilhelm Hammershoi (painting) via Wikimedia Commons; 1900 | https://commons.wikimedia.org/wiki/File:Hammershoi_sunlight.jpg | read (API metadata; thumbnail) | public domain |
| H630 | File:Popelnice & hra prachu 20250511 184320.jpg; user VANOCE2022, Wikimedia Commons; 2025-05-11 | https://commons.wikimedia.org/wiki/File:Popelnice_%26_hra_prachu_20250511_184320.jpg | read (API metadata; thumbnail) | CC0 |
| H631 | File:Lyubertsy, A. A. Skochinsky Mining Institute - interior (16781901395).jpg; Gennady Grachev, Wikimedia Commons (from Flickr); 2015-02-17 | https://commons.wikimedia.org/wiki/File:Lyubertsy,_A._A._Skochinsky_Mining_Institute_-_interior_(16781901395).jpg | read (API metadata; thumbnail) | CC BY 2.0 |
| H632 | File:Forchtenberg Backhaus Backstube.JPG; Krämer.Rolf, Wikimedia Commons; 2014-09-19 | https://commons.wikimedia.org/wiki/File:Forchtenberg_Backhaus_Backstube.JPG | read (API metadata; thumbnail) | CC BY-SA 4.0 |
| H633 | File:St Augustine's Church, Edgbaston - Divine Service with sunbeams.jpg; ProCivitate, Wikimedia Commons; 2013-11-03 | https://commons.wikimedia.org/wiki/File:St_Augustine%27s_Church,_Edgbaston_-_Divine_Service_with_sunbeams.jpg | read (API metadata; thumbnail) | CC BY-SA 3.0 |
| H634 | File:HagiaSophia1959.jpg; Harry Pot for Anefo (Nationaal Archief) via Wikimedia Commons; 1959-10-29 | https://commons.wikimedia.org/wiki/File:HagiaSophia1959.jpg | read (API metadata; thumbnail) | CC0 |
| H635 | File:Firefighters navigate a smoke-filled room. (8696786470).jpg; U.S. Navy via Wikimedia Commons; 2013-04-15 | https://commons.wikimedia.org/wiki/File:Firefighters_navigate_a_smoke-filled_room._(8696786470).jpg | read (API metadata; thumbnail) | public domain (US government work) |
| H636 | File:Informatics computer room wide view.jpg; Jonathan Schilling, Wikimedia Commons; 1983-10 | https://commons.wikimedia.org/wiki/File:Informatics_computer_room_wide_view.jpg | read (API metadata; thumbnail) | CC BY-SA 4.0 |
| H637 | File:2004-06-21-044olcolwinghallway.jpg; Gun Ship (English Wikipedia user) via Wikimedia Commons; 2004-06-21 (upload 2006) | https://commons.wikimedia.org/wiki/File:2004-06-21-044olcolwinghallway.jpg | read (API metadata; thumbnail) | public domain (per Commons) |
| H638 | File:Empty Office 183306.jpg; Mark Hillary, Wikimedia Commons (from Flickr); 2010-04-04 | https://commons.wikimedia.org/wiki/File:Empty_Office_183306.jpg | read (API metadata; thumbnail) | CC BY 2.0 |
| H639 | File:Lorain High School hallway.jpg; Matt Dempsey, Wikimedia Commons; 2009-05-02 | https://commons.wikimedia.org/wiki/File:Lorain_High_School_hallway.jpg | read (API metadata; thumbnail) | CC BY-SA 2.0 |
| H640 | Modernist office interior, Washington, D.C. (LCCN 2011633414); Carol M. Highsmith, Library of Congress; photographed 1980s (LoC date 1980-01-01) | https://www.loc.gov/item/2011633414/ | read (LoC item JSON; IIIF thumbnail looked at) | LoC: no known restrictions on publication |
| H641 | File:P.T.Lisa.png (screenshot used in the P.T. article); English Wikipedia (non-free file); n.d. | https://en.wikipedia.org/wiki/File:P.T.Lisa.png | read (API metadata; image looked at) | fair use on en.wikipedia only |
| H642 | File:HobbyTown USA Oshkosh interior under construction 2002 (The Backrooms).jpg; Wikimedia Commons; photographer "Bill" or store owner Bob Mazza per file page; 2002-06-12 | https://commons.wikimedia.org/wiki/File:HobbyTown_USA_Oshkosh_interior_under_construction_2002_(The_Backrooms).jpg | read (API metadata incl. description; image looked at) | Commons: "Copyrighted free use"; authorship disputed on the page |
| H643 | File:Dsc00159.jpg (second of the two Backrooms source photos); Wikimedia Commons; same attribution as H642; 2002-06-12 | https://commons.wikimedia.org/wiki/File:Dsc00159.jpg_B%E1%BB%A9c_%E1%BA%A3nh_th%E1%BB%A9_2_trong_2_b%E1%BB%A9c_%E1%BA%A3nh_ngu%E1%BB%93n_g%E1%BB%91c_c%E1%BB%A7a_The_Backrooms.jpg | read (API metadata; image looked at) | Commons: "Copyrighted free use" |
| H644 | File:The Backrooms (Kane Pixels Depiction).jpg; Kane Parsons, English Wikipedia (non-free file); n.d. | https://en.wikipedia.org/wiki/File:The_Backrooms_(Kane_Pixels_Depiction).jpg | read (API metadata; image looked at) | fair use on en.wikipedia only |
| H645 | "The Backrooms (Found Footage)" (YouTube video and its oEmbed record); Kane Pixels (Kane Parsons), YouTube; 2022-01 (about 9 min; date varies 6-7 Jan by source) | https://www.youtube.com/watch?v=H4dGpz6cnHo | read (oEmbed JSON confirms title and channel; thumbnail looked at; video not played, no-sound rule) | (c) Kane Parsons |
| H646 | The Backrooms (article; image list via API); Wikipedia; current revision, read 2026-12-04 (same page as H424 and light_design S18) | https://en.wikipedia.org/wiki/The_Backrooms | read (API image list only); already cited in light_design SOURCES as S18 | CC BY-SA text |
| H647 | P.T. (video game) (article; image list via API); Wikipedia; current revision, read 2026-12-04 | https://en.wikipedia.org/wiki/P.T._(video_game) | read (API image list only) | CC BY-SA text |
| H648 | Wikimedia Commons API (search, categorymembers, imageinfo) and categories Tyndall effect in buildings (113 files), Crepuscular rays in churches (139), The Backrooms (721), Liminal spaces (2,513), Dropped ceilings (2,521); Wikimedia Foundation; queried 2026-12-04 | https://commons.wikimedia.org/wiki/Category:Tyndall_effect_in_buildings | read (JSON); file counts are category sizes from the API | files carry their own licences |
| H649 | Library of Congress JSON API (photos search, item records); Library of Congress; queried 2026-12-04 | https://www.loc.gov/photos/?q=%22photographed+during+the+1980s%22+office&fo=json | read (JSON) | item-level rights statements |
