# 10 — Glass and zone reflections: implementation (G1–G4, G6, G14 hook)

Date: 2026-10-02/03; fix pass 2026-10-03 11:00–12:15. Status: **in the clone, NOT signed off, not promoted.** The
verification is `20_verification.md` (run 3). Red still has to judge it. The promotion list and the hand-merges are
in `30_final.md`. Nothing in `Frontrooms3D/` was changed except this folder.

All work is in the private clone
`/private/tmp/claude-501/-Users-redwang-Desktop-ArtCenter-Fall26T7-EGAM-401A-01-Individual-Game-Project/5656cffd-bc90-45f6-86a3-09b26549df8d/scratchpad/proj_glass`
(**the clone**; paths below are relative to its root). Values and plan come from `interaction_audit/10_audit_report.md`
§4.1–4.3 and `Documentation/VISUAL_CHAT_TASKS.md` rows G1–G4, G6, G14.

Tags: **UNVERIFIED** = not confirmed by a run, the code, or a page I read.

---

## 0. What the fix pass changed (2026-10-03)

| Critic issue | Verdict | What was done |
|---|---|---|
| 1 G14 hook missing | true | Hook added (`FrontRoomsGlass.shader:101-106, 161-163, 168-178, 453-485`). The critic's plain uniform branch was **not** bit-identical: 49/90 checks failed by ≤ 9.5e-7. So the hook sits behind the global keyword `_FR_GLASS_RT`, the critic's fallback. Proof: 175/175 against today's shader and again against the final shader (`20_verification.md` §8.2) |
| 2 F5 merge / stale ambient | true | `FrontRoomsLook.cs` = main's 10:23 file + 2 code lines + comments (§2). G10 re-run: B = C within noise |
| 3 reflection energy ~3× low | true (arithmetic re-done: 0.082 / 0.109 / 0.157 / 0.385) | `#define _SPECULAR_SETUP 1` (`:127`), `_PaneF0` .08 (`:423`); window alpha .11 + .89 F⁵; props .12 + .88; bottle .30 + .70; `_ReflectionMin` 1.0 |
| 4 RT study wrong | true | `11_reflections_and_raytracing.md`: correction box, §0.1, §1 heading, §1.2, §1.5, §4.1 RT row, §4.2 (single hook), §4.3 (new IDs G15–G18) |
| 5 hook contract gaps | true | Contract in §8.1. Depth tag implemented in the one texture (A > 1 = 1 + eye depth); `_RTReceive`. Registration tested at render scale 1 and 0.75 |
| 6 `_ReflectionMin` divisor | true | Divides by `_FR_ZoneReflNominal` (`:258-263`, `FrontRoomsZoneReflection.cs:240, 252`). Dip test: glass now dips with the world (§6.3). Probe keywords added as `multi_compile_fragment` like URP Lit, **not** the critic's `#define` (reason in §3.1). `ReflectionProbe.intensity` measured: applied in **gamma** |
| 7 global cap in gamma | true | Zone intensities stored linear: `ZoneLinear` {.5, .5, .45, .5}, `MaxLinear` .5 (`FrontRoomsZoneReflection.cs:45-48`). The slider gets `LinearToGamma` (`:131`) |
| 8 pane does not read; grime cues wrong | true | Specks fade with distance, smears widened, rim .12 / corner .3 / 6 cm, scatter 1 (window) / .5 (props), faces offset, `_DustFilm` for props. The frame cue is map work (W1.4) |
| 9 stale cubes | true | The capture now draws panes as `Glass_Window`, writes `capture_manifest.txt`, and `WarnIfStale()` checks it. Cubes recaptured with the F5 ambient. RoomStream title hook (1 line) |
| 10 robustness | true | Scene-load reset, early-return re-check, Play-mode-stop release, capture-step/unscaled time, `FlipY = !graphicsUVStartsAtTop`. All tested in play mode (§6.3) |
| 11 WebGL / variants | partly done | Dead SH pragma and interpolator removed; RT keyword stripped from WebGL builds; shards tested and fixed. **Not done:** a WebGL build variant count and RGB9e5 in browsers (no WebGL build was made) |

---

## 1. Short answer

| Row | Result |
|---|---|
| G1 shader | `FrontRooms/Glass` (HLSL, URP lighting, 498 lines):<br>• transparent, premultiplied "Alpha + Preserve Specular", **specular workflow with two-surface reflectance `_PaneF0` .08**, ZWrite off, no shadow caster, Cull Back;<br>• grime laid out in pane metres; crack and palm hooks;<br>• the G14 RT/planar input behind `_FR_GLASS_RT`.<br>Compiles offline for WebGL 2 (GLES3x) and Metal, including the hook and probe-blending sets (`logs/compile_check_fixpass.txt`) |
| G2 grime maps | 6 CC0 ambientCG scans packed into 2 textures. Desktop: BC7 1024 / 512. WebGL: DXT5 at half size |
| G3 materials | `Glass_Window` (glass + grime), `Glass_Edge` (URP Lit opaque), `Glass_Shard` (URP Lit opaque, **base 0.85 × the Level 0 carpet**), and new `Glass_ShardClear` (transparent glass for desktop debris). Made by `FrontRoomsGlassSetup`, plus a one-line hook in RenderSetup |
| G4 prop glass | `Prop_Glass` and `Prop_BottleBlue` on `FrontRooms/Glass`, no grime. **Correction:** the run-2 "kit look holds" was wrong. The hutch read as solid doors. Run 3 fixes it with physical reflectance + a light dust film (`20_verification.md` §7) |
| G6 reflections | Four 256 px HDR cubes captured in the real map with the game's lamps and the **F5 ambient**, with panes drawn as `Glass_Window`. `SetZoneReflection` works at runtime (play-mode test, §6.3). Intensities are linear (0.5) |
| G14 hook | `_FR_GlassRTReflection` + `_FR_GlassRTWeight`. Keyword off = bit-identical (proved). Contract §8.1 |

Findings that change how to read the audit:

1. **Unity applies both reflection-intensity knobs in gamma:**
   - the Lighting slider: measured ratio 0.230 for a 0.735 → 0.368 halving, predicted 0.223
     (`logs/reflection_test_fixpass.txt`);
   - `ReflectionProbe.intensity`: 1 → 0.5 gives 0.216; gamma predicts 0.214, linear 0.5.

   The audit's "≤ 0.5" meant half the captured light. In the run-2 code it was 0.214. Main's
   `FrontRoomsLook.ReflectionIntensity` .3 is 0.073 linear.
2. **A pane has two surfaces.** One-surface F0 .04 (run 2) reflected a third of what real glass does (§3.3 of 20). With
   physical values the pane reflects ~8 % face-on and 14 % at 60°. Face-on it stays quiet in evenly lit rooms, as
   real glass does. The outline cue (glazing stop) is map-side.
3. **WebGL's automatic format for an HDR cube is DXT1 (LDR).** The cubes override WebGL to RGB9e5 (HDR, 4 B/px).
   Whether it loads in Chrome/Safari is UNVERIFIED (no WebGL build).

---

## 2. Files (all in the clone)

| File | New / changed | Lines | What |
|---|---|---|---|
| `Assets/Resources/Rendering/FrontRoomsGlass.shader` | new | 498 | `FrontRooms/Glass` |
| `Assets/Resources/Rendering/FrontRoomsReflectionBlend.shader` | new | 78 | `Hidden/FrontRooms/ReflectionBlend`: cube crossfade, one face and mip per draw |
| `Assets/Resources/Rendering/Reflections/Refl_{Level0,Office,Tall,DeadLamp}.exr` (+ .meta, folder .meta) | new | | 1.1–1.3 MB EXR each, recaptured 11:57 |
| `Assets/Resources/Rendering/Reflections/capture_manifest.txt` (+ .meta) | new | | what the cubes were captured from |
| `Assets/Scripts/Rendering/FrontRoomsZoneReflection.cs` | new | 391 | runtime zone reflection (snap, fade, dip, retarget), linear intensities, `_FR_ZoneReflNominal`, scene-load reset |
| `Assets/Scripts/Rendering/FrontRoomsZoneReflectionDriver.cs` | new | 14 | hidden `LateUpdate` tick: capture step if set, else unscaled time |
| `Assets/Scripts/Rendering/FrontRoomsGlassPane.cs` | new | 55 | map helpers: `ImpactUV`, `SetCrack`, material names |
| `Assets/Scripts/Rendering/FrontRoomsLook.cs` | **hand merge** | 62 | main's 10:23 file (F5 constants and comment kept) + `FrontRoomsZoneReflection.Set(zone, blendSeconds);` in `SetZoneReflection` (`:40`) + `FrontRoomsZoneReflection.Reapply();` after `DynamicGI.UpdateEnvironment();` (`:60`) + comments. **Never copy the clone's pre-fix file over main** |
| `Assets/Scripts/FrontRoomsRoomStream.cs` | **one line** (+1 comment) | `:351-352` | `if (Application.isPlaying) FrontRoomsLook.SetZoneReflection(FrontRoomsLook.ReflectionZone.Level0, 0f);` at the end of `Initialize`. Title rooms reflect the Level 0 cube until title cubes exist |
| `Assets/Editor/Rendering/FrontRoomsRenderSetup.cs` | **one line** | `:44` | `FrontRoomsGlassSetup.EnsureAll(); // GLASS HOOK (G1-G4) …` after `EnsureGlassMaterials();` |
| `Assets/Editor/Rendering/FrontRoomsGlassSetup.cs` | new | 257 | materials + importers; menu *FrontRooms → Rendering → Set up glass materials*; batch `RunBatch`; ends with `WarnIfStale()` |
| `Assets/Editor/Rendering/FrontRoomsReflectionCapture.cs` | new | 438 | cube capture in the real map (panes as `Glass_Window`, RT weight 0), manifest, `WarnIfStale` menu |
| `Assets/Editor/Rendering/FrontRoomsGlassVerification.cs` | new | 747 | play-mode proof (`RunReflectionTestBatch`, run **without** `-quit`), window/prop look-dev |
| `Assets/Editor/Rendering/FrontRoomsGlassCompileCheck.cs` | new | 82 | hook-order check + offline WebGL/Metal compile, including the RT and probe keyword sets |
| `Assets/Editor/Rendering/FrontRoomsGlassRTStripper.cs` | new | 27 | `IPreprocessShaders`: removes `_FR_GLASS_RT` variants of `FrontRooms/Glass` from WebGL builds only |
| `Assets/Resources/Surfaces/Glass_Window.mat`, `Glass_Edge.mat`, `Glass_Shard.mat`, `Glass_ShardClear.mat` (+ .meta) | new | | |
| `Assets/Resources/Surfaces/Prop_Glass.mat`, `Prop_BottleBlue.mat` | changed (GUID kept; .meta unchanged) | | on `FrontRooms/Glass` |
| `Assets/Resources/Surfaces/Textures/GlassGrime_M.png`, `GlassSmear_N.png` (+ .meta) | new | | packed maps |
| `Tools/lookdev/pack_glass_grime.py` | new | 73 | packs the CC0 scans |

**Promotion.**
- **`FrontRoomsLook.cs`:** main changed it at 10:23 (F5), so the old note "both patches apply cleanly" is **false**.
  Copying the clone's pre-fix copy would have raised the ground ambient by 55 %. The clone now holds the merged file:
  main's file plus the two calls. Promote by applying the two lines to main's file, not by copying.
- **`FrontRoomsRenderSetup.cs` and `FrontRoomsRoomStream.cs`:** their only difference from main is the hook lines
  (checked by diff at 12:1x).
- **Not promoted:** `Assets/Editor/Audit/*` (the G10 harness, `G10/FrontRoomsGlassBaseline.shader`, the BEFORE
  material copies).
- Exact list with md5: `30_final.md` §4.

---

## 3. G1 — `FrontRooms/Glass`

### 3.1 Render state, lighting and variants

- **Render state.** `Blend One OneMinusSrcAlpha`, `ZWrite Off`, `Cull [_Cull]` (Back) (`:91-93`). One pass,
  `UniversalForward`; no ShadowCaster, DepthOnly or MotionVectors pass.
- **Plain defines (no variants):** `_SURFACE_TYPE_TRANSPARENT`, `_ALPHAPREMULTIPLY_ON`, and since the fix pass
  `_SPECULAR_SETUP` (`:125-127`). With premultiply, URP multiplies only the diffuse by alpha (`BRDF.hlsl:71`), which
  is "Preserve Specular". With the specular setup, `InitializeBRDFData` uses `_PaneF0` for both the environment and the
  lamp highlights.
- **Lighting** is URP's `UniversalFragmentPBR`, with the `FrontRooms/Surface` keyword set minus SSAO. That includes
  Forward+ (`_CLUSTER_LIGHT_LOOP`), cookies, light layers and fog.
- **Ambient.** Per-pixel `SampleSH` (`:417`). The `EVALUATE_SH_MIXED/VERTEX` pragma and the `vertexSH` interpolator
  were removed. They were filled but never read.
- **Probe keywords (G7).** `multi_compile_fragment` for `_REFLECTION_PROBE_BLENDING`, `_BOX_PROJECTION` and `_ATLAS`
  (`:113-115`), exactly as URP Lit (`Lit.shader:142-144`).
  - Why not the critic's `#define _REFLECTION_PROBE_BLENDING 1`: it would force the cluster probe path even when the
    URP asset has blending off (`FrontRooms_URP.asset:54` today). URP then requests per-object probes instead
    (`UniversalRenderPipeline.cs:2092-2098`), so glass would read the wrong source.
  - The keywords follow the asset like Lit, and URP strips them while no asset enables them
    (`ShaderScriptableStripper.cs:578-585`).
  - The critic's underlying point is right and verified: without the keyword, `GlobalIllumination.hlsl:34-35` defines
    blending as 0, and Forward+ with blending on does not request per-object probes. So glass would have ignored G7's
    room probes.
- **G14 keyword.** `#pragma multi_compile_fragment _ _FR_GLASS_RT` (`:105`). It is a global keyword: the RT/planar
  source enables it only for the camera it feeds.
- **Fog** is applied for premultiplied output: toward fog colour × alpha (`:487`).
- **SRP Batcher.** Every material property sits in one `UnityPerMaterial` cbuffer (`:131-164`, 220 bytes compiled).
  Each texture has its own sampler (WebGL/GLES).

### 3.2 Values and where they act

| Input | Window (`Glass_Window`) | Shader |
|---|---|---|
| Reflectance | `_PaneF0` .08 (two surfaces), specular setup; URP's Pow4 Fresnel → 0.095 at 50°, 0.137 at 60°, 0.358 at 75° | `:423` |
| Alpha | `_AlphaFace` .11 + `_AlphaFresnel` .89 × F⁵ (+ .25 × dust, + .05 × smudge, cracks). T = .89 face-on | `:393` |
| Base | linear (.02, .025, .022) → `_DustColor` linear (.42, .40, .34) by dust | `:391` |
| Smoothness | .96 → .62 by smudge; → .45 by dust × .6 | `:388-390` |
| Normal | flat + the pane's heat-treatment shape (`FrontRoomsGlassWave.hlsl`) + smear normal × .012 within 2.5 m; see "The balanced office glass (2026-11-12)" | `:334-337, 364-365` |
| Reflection floor | `_ReflectionMin` 1.0 linear = the full captured light (physical: the cubes were captured under the game's own lamps); divided by the steady zone intensity `_FR_ZoneReflNominal` | `:258-263, 442-452` |
| Grime scatter | `_Scatter` 1 (was 3) | `:431-432` |
| Edge faces | `_AutoEdge`: linear (.28, .42, .34), alpha .92, smoothness .6 | `:397-401` |
| RT receiver | `_RTReceive` 1 | `:161-163` |

Props:
- `Prop_Glass`: alpha .12 + .88 F⁵, smoothness .94, `_DustFilm` .12, `_Scatter` .5, `_ReflectionMin` 1, `_RTReceive` 0.
- `Prop_BottleBlue`: sRGB (.36, .58, .80), alpha .30 + .70 F⁵, smoothness .90.
- `Glass_ShardClear`: as `Prop_Glass` without the dust film and scatter.

Setup code: `FrontRoomsGlassSetup.cs:84-142`.

**Pane frame (any pane size).** In the vertex stage the thinnest scaled object axis is the pane normal, *v* is object
up and *u* the rest (`:235-243`). The map's pane is a scaled unit cube. A Y rotation is fine, because the axes come
from the object matrix. A mesh modelled in metres sets `_PaneSize`.

**Grime layout** (`_FR_GLASS_GRIME`, windows only, `:339-367`):

- **Dust:**
  - a thin film everywhere (.14);
  - dense in the bottom 14 cm and in the corners (12 cm, weight .3);
  - along the glazing stop (6 cm ramp, weight .12);
  - broken up by mottling.
- **Specks:** full strength at 0.8 m, gone by 2 m (`speckNear`, `:355-357`). Further out they read as marks on the
  floor behind the pane, and the thresholded mip shimmers.
- **Smears:** 0.80–1.65 m above `_FloorY`, in wider patches (`smoothstep(.35, .70)`, `:359`).
- **Prints:** within 22 cm of the side edges, 0.85–1.75 m high.
- **Per pane:** a random offset. **Per face:** an offset of ±0.53 m by the face sign (`:343`), so the two sides of a
  pane differ.

### 3.3 Art-directed terms that remain

- **`_Scatter` (window 1, props .5).** Dust and smudges add room light from both sides as emission (`:431-432`).
  It is worth about 0.6–1.0 ΔY face-on (`20_verification.md` §4).
- **`_DustFilm` (props .12).** An even dust film on kit glass. Kit meshes have no pane frame for the grime layout.
  Without the film, clear glass over a dark interior vanishes (the run-2 hutch).
- **`_ReflectionMin` is no longer art-directed:** 1.0 is the physical value. It exists only because the world's
  default reflection is capped at 0.5 linear (frozen print, no parallax yet; §6.1).
- `_GrimeDebug` (`:489`) shows the masks: R dust, G smudge, B crack.

### 3.4 Crack and palm hooks (placeholder until GD3's baked masks)

- **`_Crack` (0–1)** is the reach of 9–14 radial cracks from `_ImpactUV` (`CrackMask`, `:266`). Rings appear at .30 /
  .55 / .80, with a crushed spot at the impact, and the wedges tilt by up to ±0.03.
- **`_Palm` (0–1)** draws a hand smudge at `_ImpactUV` (`PalmMask`, `:299`).
- Both are ALU only and sit behind a uniform branch.
- The map drives them with `FrontRoomsGlassPane.SetCrack(renderer, crack, FrontRoomsGlassPane.ImpactUV(pane,
  hit.point), seed, palm)`, which uses a property block on that one renderer.
- GD3 plans to replace `CrackMask` with baked fracture meshes (`destruction/10_glass_destruction_plan.md` §4.2).

---

## 4. G2 — grime maps

- **Sources:** ambientCG, CC0 1.0, approved by Red on 2026-10-02 and listed in
  `Frontrooms3D/Tools/lookdev/cc0_src/SOURCES.txt`: Smear007, Fingerprints002, SurfaceImperfections001, 007, 013
  and 015. URLs `https://ambientcg.com/a/<name>` are taken from SOURCES.txt and were not re-opened.
- **Packing:** `python Tools/lookdev/pack_glass_grime.py <cc0_src> Assets/Resources/Surfaces/Textures` stretches each
  channel between its 2nd and 99.5th percentiles.

| Texture | Channels | Desktop import | WebGL override |
|---|---|---|---|
| `GlassGrime_M.png` 1024² RGBA, linear | R Smear007 opacity · G Fingerprints002 opacity · B max(SI007, 0.7·SI013) specks · A 0.6·SI015 + 0.4·SI001 mottling | BC7, 1024, mips, trilinear, aniso 4 | DXT5, 512 |
| `GlassSmear_N.png` 512² | Smear007 NormalGL | normal map, BC7, 512 | DXT5, 256 |

## 5. G3, G4 — materials

`FrontRoomsGlassSetup.EnsureAll()` writes every material in place, keeping the GUIDs. Colours are `Color.gamma` of the
linear values.

| Material | Shader | Values |
|---|---|---|
| `Glass_Window` | FrontRooms/Glass + `_FR_GLASS_GRIME` | §3.2 |
| `Glass_Edge` | URP Lit, opaque | base lin (.28, .42, .34), smoothness .6 |
| `Glass_Shard` | URP Lit, opaque | **base lin (.214, .162, .074) = 0.85 × the Level 0 carpet's mean albedo**, smoothness .95. The audit's near-black base read as black chips (97.6 % of shard pixels on Level 0 carpet). On Office carpet this base reads as pale chips, so other floors need their own instance (`30_final.md` §6). Shard meshes: faces `Glass_Shard`, edges `Glass_Edge` |
| `Glass_ShardClear` | FrontRooms/Glass, no grime | clear shard faces for desktop debris; reads as glass on both carpets tested (shard/carpet 0.96–0.98) |
| `Prop_Glass` | FrontRooms/Glass, no grime | §3.2 |
| `Prop_BottleBlue` | FrontRooms/Glass, no grime | §3.2 |

**G4.** The old generator `FrontRoomsRenderSetup.EnsureGlassMaterials` still runs first and writes URP Lit with
SrcAlpha. The hook then overrides it. `FrontRoomsGlassCompileCheck` ran exactly that order
(`logs/compile_check_fixpass.txt`). `EnsureGlassMaterials` and `GlassDefs` are dead code. Delete them once the
wallpaper workflow's RenderSetup edits have landed (owner: visual).

**Kit look.** Run 3 ([g10r3_07](images/g10r3_07_props.jpg)):
- the hutch's arched panes and the cabinet's shelves read as glass again;
- the bottle reads as before;
- the vending front is clearer;
- the desk tumbler shows a faint rim.

The run-2 sentence "the kit look holds" was wrong for the hutch.

---

## 6. G6 — zone reflection cubes and `SetZoneReflection`

### 6.1 Capture (`FrontRoomsReflectionCapture.RunBatch`, recaptured 2026-10-03 11:57)

1. An edit-mode build of the shipped profile's map (seed 20261001, 25 chunks, 1,597 lamps) through the map's own
   `BuildForCapture`. That path runs `FrontRoomsLook.ApplyAmbient`, which now uses main's F5 values.
2. **Every built pane (11) is drawn as the game will draw it:** `Glass_Window`, 6 mm, no shadow, via a capture copy
   with no floor (`SwapPanes`, `:147`). The old cyan `TransparentGlass` is no longer baked in. The RT weight and the
   nominal intensity are forced to 0 during the bake (`:100-102`).
3. One cell per zone type (`logs/reflection_capture_fixpass.txt`): Level0 (1, 4), Office (−5, 21), Tall (14, −15),
   DeadLamp (1, 6). The lamps are lit with the map's own `TickFixtures`.
4. A 256 px HDR cube is baked at eye height (1.62 m) with a Custom `ReflectionProbe` through
   `Lightmapping.BakeReflectionProbe`. First bounce only, no post.
5. Importer: Cube, specular convolution, 9 mips, BC6H 256 on desktop, RGB9e5 128 on WebGL.
6. **`capture_manifest.txt`** (`:210`) records:
   - the seed and the cells;
   - the pane material and count (`Glass_Window x11`);
   - the lens materials (**`Map / Level 0 lens, Troffer_Lens`**: Level 0 still has the map's own lens);
   - the wallpaper print state (static paper);
   - the ambient and fog constants;
   - the Surface shader md5;
   - the level profile.

   `WarnIfStale()` (`:246`, menu *Check zone reflection cubes are current*, also run at the end of the glass setup)
   warns when the ambient, fog, surface shader or profile differ.

**Recapture after:** the map's switch to `Glass_Window`; the Level 0 lens change to `Troffer_Lens` (F10, ×1.5 picked
by the visual chat); any wallpaper print change; any `FrontRoomsLook` ambient change.

**Caveat: frozen print (rewritten).** Each cube holds a frozen copy of the wallpaper print, and the print will animate
later.
- On window glass the frozen print shows at the pane's reflectance: about 8 % face-on, but **10–40 % at grazing
  angles** (two-surface Fresnel: 0.109 at 50°, 0.157 at 60°, 0.385 at 75°). The earlier "≈ 4 % face-on" understated
  it.
- On walls and floors the world reflection is capped at 0.5 linear. At that level the cube is barely visible in
  frames 01/34/35/37 (`20_verification.md` §5).
- A live print in glass needs a live reflection source: the RT path (G14, Mac) or the planar (G15).
- Everywhere else, either accept the frozen print or capture one cube per print state and crossfade them like the
  zones (`FrontRoomsZoneReflection.Draw` already lerps two cubes).

### 6.2 Runtime (`FrontRoomsZoneReflection.cs`)

- **How it reaches URP 17.** `RenderSettings.defaultReflectionMode = Custom` and `customReflectionTexture = cube`.
  - With probe blending off (today), renderers without a probe sample it as `unity_SpecCube0`.
  - With blending on (G7), URP binds it per camera as `_GlossyEnvironmentCubeMap`.
- **Intensities are linear** fractions of the captured light:
  - `ZoneLinear` {Level0 .5, Office .5, Tall .45, DeadLamp .5}, clamped to `MaxLinear` .5 (`:45-48`);
  - the slider gets `LinearToGamma(linear)` (`:131`); fades lerp in linear;
  - raise toward 1.0 linear once G7 box probes land, for the zones whose dead-lamp handling is right.
- **`_FR_ZoneReflNominal`** (global): the steady linear intensity.
  - Blend mode: the current value.
  - Dip mode: the *from* value before the midpoint and the *to* value after (`:240, 252`).
  - Reset to 0 on a scene load.
  - The glass reflection floor divides by it (shader `:258-263`), so glass dips with the world instead of cancelling
    the dip.
  - With G7 probes, give every room probe `intensity = LinearToGamma(zone linear)`. Probe intensity is applied in
    gamma (measured, §6.3), so the ratio stays valid.
- **Blend mode (desktop).** One HDR cube render texture (RGB111110Float, 256 px, 9 mips, ~2.1 MB) stays bound. A zone
  change redraws it each frame as lerp(from, to) for every face and mip (54 draws per frame, only while fading). A
  retarget mid-fade freezes the current mix first, so nothing pops.
- **Dip mode (WebGL, or no HDR render texture).** Intensity fades to 0, the cube is swapped at the midpoint, and
  intensity fades back.
- **Robustness (fix pass):**
  - `ResetStatics` at `SubsystemRegistration` (`:90`): releases old RTs, `FlipY = !SystemInfo.graphicsUVStartsAtTop`.
  - A Single scene load (R restart, `FrontRooms3DGame.cs:1567` in main) forgets the zone, so the run-start call snaps.
  - `Application.quitting → Release` (fires when Play mode stops in the editor), so no HideAndDontSave RTs or driver
    leak per Play session.
  - A same-zone call re-applies if something rewrote `RenderSettings` (`:140-145`).
  - The driver steps by `Time.captureDeltaTime` when a capture step is set, otherwise by unscaled time
    (`FrontRoomsZoneReflectionDriver.cs:13`). So a fade finishes while paused (`timeScale` 0) and lasts its real
    length in recordings.
- **API.**
  - `SetZoneReflection(zone, blendSeconds = .5f)`: the first call, any call outside Play mode, and `blendSeconds` 0
    snap. A same-zone call is a no-op.
  - `SetImmediate(zone)` always snaps.
  - `ApplyAmbient()` re-applies the zone (`FrontRoomsLook.cs:60`), so the map can call the two in either order.

### 6.3 Play-mode proof (`FrontRoomsGlassVerification.RunReflectionTestBatch`, Metal, M3 Max; `logs/reflection_test_fixpass.txt`, 12:09)

| Check | Result |
|---|---|
| Before any call | Skybox, `defaultTexture` = Default-Skybox-Cubemap |
| First `SetZoneReflection(Level0)` | Custom, our render texture; 11.6 /255 from the sky |
| Same zone again | no fade |
| 0.5 s fade to Office | t = 0 identical to A (0.00 /255); t = 0.25 s between A and B; finished after 40 frames |
| Render-texture path vs the plain cube asset | **0.06 /255, max 1** (orientation and HDR decode correct on Metal; FlipY true gives 5.67) |
| Slider halved 0.735 → 0.368 | ratio 0.230 / 0.223 (predicted gamma 0.223) |
| Linear intensities | Level0: slider 0.7354 = LinearToGamma(0.5), decode x 0.500, nominal 0.500; Tall: decode 0.450 |
| `ApplyAmbient()` after | identical (0.00 /255) |
| Dip mode | mid-dip mirror (0.031, 0.023, 0.008) vs end (0.226, 0.190, 0.092); dip end vs the RT path 0.04 /255 |
| **Glass in the dip** (a `FrontRooms/Glass` sphere, `_ReflectionMin` 1) | dip / steady: world mirror 0.017, **glass 0.037**: glass now dips with the world. The old divisor would have scaled the glass by min/decode ≈ 0.6/0.002 = 300× at mid-dip, keeping the reflection while the cube swapped (computed from the old code, not re-measured) |
| Retarget Office → Tall mid-fade | frame before = after (0.00); end = Tall snapped (0.00) |
| Fade with `timeScale` 0 | finishes, both with the capture step (45 frames) and in wall time (0.70 s, no capture step) |
| Same zone after `RenderSettings` was rewritten | back to Custom |
| R restart (scene-load handler invoked) | `Active` false, nominal 0; the next call snaps |
| `ReflectionProbe.intensity` 1 → 0.5 (Custom probe, Office cube) | ratio **0.216 / 0.214: gamma**, like the slider |

---

## 7. WebGL notes

- **Per pane.** One transparent draw (SRP Batcher), no depth, shadow or motion pass. Fragment cost: URP lighting +
  3 grime samples + 1 normal + 1 extra cube sample (the floor). The heaviest WebGL variant uses 7 of 16 texture
  units. Cost scales with pixels covered.
- **Variants.**
  - One local keyword (`_FR_GLASS_GRIME`, `shader_feature_local_fragment`).
  - The three probe keywords, as URP Lit. URP strips them per asset. Note that `FrontRooms_URP.asset:56` has the atlas
    on, so `_REFLECTION_PROBE_ATLAS` variants may ship.
  - `_FR_GLASS_RT`, stripped from WebGL builds by `FrontRoomsGlassRTStripper`.
  - The removed SH pragma takes out up to 3× vertex variants on tiers whose URP asset picks vertex/mixed SH.
  - **The real variant count in a WebGL build was not measured** (no WebGL build; the clone has one URP asset).
    Run it once with URP's shader variant log on, before the WG budget is signed.
- **Memory.**
  - WebGL: cubes 4 × 128 px RGB9e5 ≈ 4 × 0.52 MB; grime ≈ 0.44 MB.
  - Desktop: cubes 4 × 0.52 MB BC6H + the 2.1 MB blend texture.
- **Web reflections:** one global cube per zone type, crossfaded by the dip. A Relay-only overlay (G16) is the one live
  reflection the Web may get. It needs the stripper removed (`11_reflections_and_raytracing.md` §4.2).
- **Not verified:** the dip and blend paths in a browser, RGB9e5 in Chrome/Safari, `FlipY` on D3D12/Vulkan (run
  `RunReflectionTestBatch` there before the High tier ships on Windows), and frame time.

---

## 8. Contracts for other chats

### 8.1 G14 / planar track: the ONE reflection input

The shader side is done and proven (`20_verification.md` §8.2). The writer must follow this contract:

1. **Texture `_FR_GlassRTReflection`** (global; RGBAHalf or RGBAFloat, screen-sized):
   - **RGB** = the *unweighted* reflected radiance in linear HDR scene units, the same units as the camera colour
     buffer before post. Apply **no Fresnel and no strength**: the shader applies `_PaneF0` + URP's Fresnel and fades
     the input under smudges, dust, cracks and on the edge faces. With the thin-glass double image, RGB = the mean of
     the front- and back-surface reflections.
   - **A:**
     - 0 = none;
     - 0 < A ≤ 1 = coverage. This is the Relay-only overlay: the hook is then exactly lerp(cube, rt, A) inside the
       Fresnel;
     - A > 1 = 1 + the linear eye depth (m) of the glass surface the texel was traced for, coverage 1. A pane at
       another depth (more than 0.02 m + 1 % of the depth away) keeps its own cube reflection. This stops the near
       pane's reflection leaking onto a far pane, a vending front or a bottle seen through it.
2. **`_FR_GlassRTWeight`** (global float): 0 does nothing. **And the global keyword `_FR_GLASS_RT`:**
   - Enable it only while driving the glass. With it off, the output is bit-identical to the shader without the hook.
     With it on and weight 0, only the last float bits differ (≤ 3.8e-6).
   - Write the texture in a RenderGraph pass **at or before `RenderPassEvent.BeforeRenderingTransparents`**, inside
     that camera's graph, with `SetGlobalTexture` / `SetGlobalFloat` and the keyword (for example
     `GlobalKeyword.Create("_FR_GLASS_RT")` with the command buffer's `SetKeyword`).
   - In `RenderPipelineManager.beginCameraRendering`, set weight 0 and the keyword off for every camera except the
     ready main game camera, and also when the plugin is missing or not ready. This covers probe bakes, the
     reflection capture tool (which already forces weight 0), planar cameras and scene views.
   - Today's prototype must stop:
     - baking `mix(0.15, 1, fresnel) * strength` into the colour (`FrontRoomsMetalGlassRT.mm:300` in main);
     - writing alpha 1 (`:301`);
     - compositing after post (`FrontRoomsMetalGlassRTRendererFeature.cs:17`).
3. **Receivers only:** `_RTReceive` 1 on `Glass_Window`; 0 on `Prop_Glass`, `Prop_BottleBlue`, `Glass_ShardClear`
   (`FrontRoomsGlassSetup.cs:104`, and `Reset` at `:171` sets 0).
4. **Registration.** The shader samples at `GetNormalizedScreenSpaceUV(positionCS)`. The proof wrote a 2×2 texture with
   only the top-left texel covered, and only the screen's top-left quadrant changed, at render scale 1 and 0.75.
   **Acceptance test for the RT writer:** a screen-UV gradient written by the plugin must read back identically at the
   four corners, at render scale 1 and 0.75. This checks G14's suspected vertical flip and its FOV-as-radians defect.
5. **WebGL:** the stripper removes the keyword. When G16 (the Web overlay) lands, delete the stripper.

### 8.2 Map chat (G9 / W1.4)

- **Panes:**
  - Load `Resources.Load<Material>("Surfaces/Glass_Window")` (`FrontRoomsGlassPane.Window`) for panes and
    `Surfaces/Glass_Edge` for any separate edge or stop-side glass faces. Keep `TransparentGlass` only as a fallback.
  - The pane is a scaled unit-cube mesh, **6 mm** thick (`GlassThickness` .03 → .006), **shadows off**, and Y rotation
    only. A mesh modelled in metres sets `_PaneSize` on a material instance.
  - W1.4's 1.391 × 1.642 slab as a child of the pane works if the slab itself is the scaled unit cube.
  - Keep `FrontRoomsMetalGlassTarget` on whatever renderer is the visible glass.
- **Glazing stop / frame** (audit §4.1): 18 × 12 mm stops on both faces and four sides. This is now the largest
  missing cue (`20_verification.md` §9).
- **The smear band** assumes the floor is at world y = `_FloorY` (0).
- **Calls:**
  - `FrontRoomsLook.ApplyAmbient()` (already in Awake in main; it changes nothing on screen since F5) and
    `FrontRoomsLook.SetZoneReflection(zone)` at run start, then on zone and dead-lamp changes. Every frame is fine.
  - Pick DeadLamp from the local light level, not from one cell's lamp (`20_verification.md` §6).
- **Cracks:** `FrontRoomsGlassPane.SetCrack` / `ImpactUV` until GD3's meshes land.

### 8.3 Not done

| Item | Why / where |
|---|---|
| G5 `Kit_InteriorWindow` on the glass shader | queued |
| G7 per-room probes | desktop tier. The shader is ready (probe keywords). Probes need `intensity = LinearToGamma(zone linear)`. Enable blending + box projection in the desktop URP asset |
| G8 fracture variants, G12 staged fracture | in GD3 / superseded by GD3 |
| Title-stream cubes (Lobby, Shift, Office, Run, Exit) | the RoomStream hook uses Level0 until they exist |
| A WebGL build: variant count, RGB9e5 in Chrome/Safari | not run here |
| `FlipY` on D3D12/Vulkan | not run (no Windows machine) |
| Promotion to `Frontrooms3D/` | not done by this workflow (`30_final.md`) |

---

## 9. Sources and method

- **Package source** (clone `Library/PackageCache`, URP `@37e0d4fc2503`):
  - `UniversalRenderPipeline.cs:2085-2098`
  - `ShaderLibrary/GlobalIllumination.hlsl:34-40, 286-330, 420-455`
  - `Shaders/Lit.shader:142-144`
  - `Editor/ShaderScriptableStripper.cs:578-585`
  - `Runtime/Data/UniversalRenderPipelineAsset.cs:1418-1425`
  - `ShaderLibrary/BRDF.hlsl:65-72`
- **Offline Unity 6000.3 docs** (`/Applications/Unity/Hub/Editor/6000.3.10f1/Documentation/en/`):
  - `ScriptReference/Rendering.RayTracingAccelerationStructure.html` (re-read 2026-10-03)
  - `Manual/low-level-native-plugin-rendering-extensions.html` (read 2026-10-03)
  - earlier: `RenderSettings-customReflection.html`, `Lightmapping.BakeReflectionProbe.html`,
    `ReflectionProbe-defaultTexture*.html`, `TextureImporter.GetAutomaticFormat.html`,
    `Manual/texture-formats-reference.html`, `Manual/webgl-texture-compression.html`
- **Main, read-only** (12:0x):
  - `Assets/Scripts/Rendering/FrontRoomsLook.cs` (md5 2e3ae3bb…, 10:23)
  - `NativePlugin/FrontRoomsMetalGlassRT.mm:290-301`
  - `Assets/Scripts/Rendering/FrontRoomsMetalGlassRTRendererFeature.cs:17`
  - `FrontRooms3DGame.cs:280-296, 1567`
  - `FrontRoomsMapWorld.cs` (diff against the clone)
- **Web:** none this pass.
- **Runs this pass** (clone; logs copied to `logs/`):
  - hook proof ×3 (uniform branch, keyword vs today's shader, keyword vs the final shader);
  - glass setup ×4;
  - compile check;
  - cube capture;
  - G10 run 3 ×2 (the first had a contaminated BEFORE and was discarded);
  - reflection play-mode test ×2 (the first exposed the unscaled-time driver racing the test's capture step; fixed).

## Flat glass: keeping detail, reading flat (2026-11-12)

Red, 2026-11-12 16:19:55 (this line's chat): "目前的办公室玻璃效果蛮不错的，但是波纹有点太明显，以至于从远看这个玻璃非常不像是一个平的玻璃，而是有太多凸起和凹陷的波纹，我需要你平衡这个部分的细节，并且research怎么处理能够保留细节的同时使其足够自然"
(the office glass looks good, but its ripples are too obvious: from a distance it does not read as flat glass but as
many bumps and dents; balance this detail, and research how to keep the detail while making it natural enough).

The office glass is `Glass_Window` (SP4's 12 mm guard panes, the raking glass, the boardroom storefront; the map's
windows use the same material).

### F1 Short answer

1. **Our roll is far outside real glass.** `Glass_Window` tilts the normal by 0.020 rad with a 0.37 m period. Real
   heat-treated glass has 0.8–3.1 mrad (F2.2). That is 6–24× too steep. In curvature it is 679 mD against real glass's
   33–140 mD. Every other half-wave is a concave mirror with a 1.5 m focal length. Anything reflected more than about
   3 m away therefore folds into inverted bands. That folding is the "bumps and dents" Red sees from a distance (F2.4).
2. **The second roll term is not glass.** It is a 0.010 rad wave with a 1.0 m period, on a diagonal. Real roller wave is
   one-dimensional. A second wave crossing the first makes an egg-crate of bumps. The sum of the two terms is also not
   the slope field of any surface (its curl is not zero, F2.4), so its reflections twist in a way no pane does.
3. **What real glass shows.** Up close, the detail comes from grime: smears, prints and dust, seen as gloss and haze.
   On top of that there is a faint one-dimensional roller wave, a kink near two edges, and slightly different bow and tilt
   from pane to pane. A clean flat pane reads flat because its curvature is tiny, not because its detail fades out.
4. **Renderers (F3).** Low-frequency waviness stays geometry (normal tilt), at physical size. High-frequency detail goes
   into roughness and haze as soon as it is smaller than a pixel. That is the Toksvig / LEAN / frequency-domain / NDF
   filtering line of work. For our numbers, the variance-to-roughness term is negligible (F3.2). The practical rule is
   therefore: keep grime in smoothness and haze, and give the normal only physically sized, low-frequency terms.
5. **Recommendation (F4):**
   - **Roll:** one-dimensional, crests parallel to the sill. Slope 1.5 mrad at 5 m, held at a physical size:
     s = clamp(0.0075 / L, 0.0005, 0.003) rad for camera distance L. Period 0.37 m.
   - **Cross term:** removed.
   - **New:** per-pane bow of ±0.5–1.5 mm, and optionally a 0.10 mm × 60 mm edge kink.
   - **Smudge normal:** 0.05 → 0.012, faded to zero by 2.5 m.
   - **RT roll scale:** 0.075 → 1, so both reflection paths see the same pane.

### F2 Real glass

#### F2.1 Float, heat-treated, and which panes are which

- **Annealed float glass** comes off the tin bath fire-polished and flat. Distortion is a product of heat treatment:
  - ASTM C1651 §5.3: roll wave is inherent in any glass heat-treated on a roller conveyor.
  - The GGF says toughened glass cannot be as flat as annealed glass (GGF 4.4 §4.3.4.1).
- **Office partitions and storefronts** are safety glazing, so they are tempered (fully toughened). Our SP4 guard panes are
  12 mm. Thicker glass shows less distortion (Vitro).
- **Annealed windows and kit glass** (cabinet fronts, `Prop_Glass`) have no roller wave. They have only bow and frame
  stress.

#### F2.2 Roller wave: what the industry measures and allows

- **What it is.** A periodic, one-dimensional wave. Its crests run parallel to the furnace rolls, so it varies along the
  direction of travel (NGA FB18-08).
- **Wavelength.** "often, but not always" equal to the circumference of the conveyor rolls (C1651, Note 1):
  - The 63.5 and 95.25 mm rollers in Bartoe's Table 1 have circumferences of 0.20 and 0.30 m.
  - The flat-bottom gauge must be at least 305 mm long and between one and two roll circumferences (C1651 §6.2).
  - C1651's worked example has crests 0.21 m apart, with depths 0.038, 0.084 and 0.056 mm. So crest depth varies by
    about ×2 along one pane.
- **Optical power** from the peak-to-valley depth W and the wavelength L, in metres: D = 4π²W/L² dioptres (C1651 §4).
  Bartoe gives the same formula for GANA's RW factor. This is the reflection power of the crest. Per C1651's appendix,
  a curvature radius R gives 2/R. The IIBEC table agrees: R = 20 m gives 100 mD.

| Source | Value | As slope s = πW/L (at L = 0.30 m) |
|---|---|---|
| Vitrum TrueForm (premium) | ≤ 0.003 in (0.076 mm) PV in the middle, 0.008 in at the leading and trailing edges | 0.80 mrad, 33 mD |
| IIBEC 2024, common criterion | 0.08 mm at the centre, 0.20 mm at the leading and trailing edges (no standard sets it) | 0.84 mrad, 35 mD |
| Vitro: "often specified" | 0.005 in (0.127 mm) | 1.33 mrad, 56 mD |
| BauNetz: practical rule "half the standard" | 0.15 mm / 300 mm | 1.57 mrad, 66 mD |
| Vitrum: "industry typical tempered" | ≤ 0.008 in (0.20 mm) | 2.13 mrad, 89 mD |
| EN 12150 / 14179 / 1863 limit (BauNetz) | 0.3 mm / 300 mm | 3.14 mrad, 132 mD |
| GANA proposal examples (Bartoe) | RW 13 mD acceptable, 66 mD outside the proposed spec | – |
| Full-field instruments | a float supplier asks ≤ ±100 mD over > 95 % of the surface; one surface's 95th percentile was 303 mD (IIBEC); up to ~140 mD in reflection on 6 mm FT (GPD 2025) | – |

Real heat-treated panes therefore sit at about 0.8–3 mrad of slope and 30–140 mD of reflection power. NGA FB18-08 states
that no industry-wide standard sets acceptable optical distortion. The exact EN 12150-1:2015+A1 clause 6.3.7 table was
not read (paywalled). The 0.3 mm/300 mm figure is BauNetz's quote of it.

#### F2.3 Bow and edge kink

- **Overall bow.** For horizontally toughened float glass, at most 0.003 mm/mm (3 mm per m) under EN 12150 (GGF 4.4
  Table 3). Local bow is at most 0.5 mm per 300 mm, measured 25 mm in from the edge. Vertically toughened (tong) glass
  allows 0.005 and 1.0 mm.
  - The GGF notes that overall bow can in general be accommodated by the framing system. How much an installed pane
    keeps is not given; this section assumes b ≈ 0.5–1.5 mm over 2.4 m (UNVERIFIED).
  - A sag of b = 1 mm across a 2.4 m pane, as a half sine, has a maximum slope of πb/H = 1.3 mrad and 3.4 mD at the
    centre: negligible as a lens.
  - Its visible effect is that the reflections of neighbouring panes do not line up at the joint.
- **Edge kink (lift)** is an abrupt departure from flat near the leading and trailing edges (NGA FB18-08).
  - Criteria: ≤ 0.20 mm at those edges against 0.08 mm at the centre (IIBEC, Vitrum).
  - The affected zone is 25–75 mm from the edge (AGNORA). C1651 skips the first 305 mm or one wavelength for this
    reason (§7.2.1).
  - Example: a 0.10 mm lift over 60 mm has a slope of 3.3 mrad at the edge and about 111 mD locally. That makes it the
    most visible distortion a good tempered pane has, confined to a band near two edges.

#### F2.4 What a person sees, and why (the formulas behind every number here)

- **Reflection.** Tilting the normal by δ turns the reflected ray by 2δ for a tilt in the plane of incidence, or
  2δ·cos θ out of it. A reflected point at distance D behind the pane therefore moves by 2δD. The workflow's starting
  estimate is right: 0.020 rad moves a point 15 m away by 60 cm.
- **But uniform movement is invisible. What shows is its variation, which is the curvature.**
  - A crest with slope amplitude s and wavenumber k = 2π/λ has curvature κ = s·k. Its reflection power is P = 2κ at
    normal incidence; this is C1651's 4π²W/L².
  - At incidence θ (Coddington): P_t = 2κ/cos θ when the curvature lies in the plane of incidence (tangential), and
    P_s = 2κ·cos θ when it lies across it (sagittal).
- **Derivation (1D).** Eye at distance L in front of the pane, reflected object at distance D behind it. A ray leaving the
  eye with slope u lands at X(u) = (L + D)u + 2D·s(Lu). Then:
  - dX/du changes sign, so the image folds into inverted bands, when 2κ·D* ≥ 1 face-on, with D* = L·D/(L + D). A
    tangential crest folds already at 2κ·D* ≥ cos θ; a sagittal one only at 2κ·D* ≥ 1/cos θ.
  - Before that, the local magnification varies by m ≈ 2κ·D*. For D = L this is m = s·k·L.
  - A straight reflected edge then wiggles by about s / (pixel angle) pixels: s × 935 px at 1080p with a 60° vertical FOV.
- **Distance.** D* grows with both distances, so waviness grows the farther the viewer and the reflected scene are from
  the pane. That is why roller wave is a facade problem: the reflection of the neighbouring building (BauNetz). Indoors,
  with D* of 1–5 m, a good pane looks flat.
- **Grazing angle.** Reflectance rises (our pane as drawn: 0.08 face-on, 0.14 at 60°, 0.36 at 75°, §3.2), and the
  tangential power rises as 1/cos θ.
  - Viewed down a corridor (horizontal plane of incidence), crests parallel to the sill are sagittal (×cos θ).
  - Crests across the corridor are tangential (×1/cos θ). Between the two orientations that is a factor of cos²θ: 4× at
    60°, 15× at 75°.
  - Vitro recommends installing heat-treated glass with the roller wave parallel to the sill or header. Our current roll
    varies along u, so its crests are vertical: the bad orientation for the office's long horizontal sightlines.
- **Motion.** As the viewer walks, the wiggle travels along reflected lines: the reflection "swims". The eye is very
  sensitive to this, which is why a strong roll reads as liquid rather than glass.
- **The background behind the pane decides how much of this is seen.** Reflection (8–36 %) competes with what the pane
  transmits. Our dim rooms put a dark field behind many panes, so their reflection and its distortion are more visible
  than in a lit office.
- **Transmission barely moves.** Tempering does not change the thickness. The GPD 2025 study found the transmitted lens
  effect of roller wave imperceptible even at 60° of incidence.
  - Our numbers: through 6–12 mm glass, a tilt of 0.0015 moves the see-through image by 0.003–0.017 mm. Even 0.020 moves
    it by ≤ 0.22 mm.
  - A bent plate's transmitted power is 0.0007 mD.
  - So the pane faces must carry no refraction offset, and ours do not (straight alpha blend).

#### F2.5 Smudges, prints and wipe marks

- **They are thin.** A fresh fingermark's residue mounds are about 200 nm high, about 100 nm after 3 days (DelRio & Cook,
  NIST, on silicon). Spread over a 0.1 mm ridge, that is ≤ 2 mrad. Over a screen pixel (≥ 1 mm at ≥ 1 m) it averages to
  about 0.
- **They show as optics, not geometry.** Smudges are distorted droplets of oil and fatty acids, transparent but optically
  different. They are seen through the reflectance they change, most at oblique angles (US 9,110,280).
  - Fingerprint oil took glass haze from 0.00 % to > 3.5 % (Corning, Easy-to-Clean Surfaces). That figure comes from
    the search engine's excerpt; the PDF itself returned HTTP 403.
- **What a smear is, then:** a duller, blurred, slightly hazy reflection, plus a faint veil where light strikes it. It
  does not bend the reflection.
- **Our shader already does most of this:** smoothness .96 → .62 under smudges, `_Scatter` haze, and dust → .45. The
  smear normal is the odd one out.
  - Today it is 0.1 × the smear map's xy: tilt std 6/13 mrad (x/y), p99 21/40 mrad. That is 10–20× a smear's
    physical slope.
  - Its energy sits at 3.5–9 mm periods (GlassSmear_N's spectrum: one 512² tile over 0.9 m, 1.76 mm per texel; a texel
    is one pixel at 1.65 m). So from about 1.6 m (2 px per 3.5 mm period) to 8 m (1 px per 9 mm period) it sits at the
    pixel scale, and the traced (RT) mirror rays take it at full strength there.

### F3 How renderers keep detail and still read flat

#### F3.1 The frequency split

Detail moves from geometry to normals to the BRDF as it shrinks on screen:

- Detail larger than a few pixels stays geometry (here, normal tilt), at physical size.
- Detail smaller than a pixel becomes a wider specular lobe (roughness) and haze. It does not become bumps.

This is the common thread in:
- Toksvig (2004/05): the length of a mip-averaged normal gives its variance, which lowers the specular exponent.
- Han et al. (2007): the normal map's mips are filtered as normal distributions (vMF lobes) convolved with the BRDF.
- LEAN (Olano & Baker 2010, shipped in Civilization V): linearly filterable slope moments; the variance widens the
  highlight.
- LEADR (Dupuy et al. 2013): displacement turns into the NDF at a distance.
- Kaplanyan et al. (HPG 2016): the pixel footprint is projected into slope space and the NDF is filtered over it,
  including geometric curvature.
- Tokuyoshi & Kaplanyan (JCGT 2021): a more stable version of the same.

Shipped and engine forms:
- Ready at Dawn (The Order: 1886): pre-computed vMF frequency-domain filtering. Pettineo's sample compares it with LEAN,
  CLEAN, Toksvig and pre-computed Toksvig.
- Call of Duty: WWII (Chan 2018): gloss mips rebuilt from the normals' distribution. The normals are shortened, averaged,
  and the length is turned into gloss.
- Unreal: Composite Texture writes normal-map roughness into a roughness channel.
- Unity HDRP: Geometric Specular AA, a smoothness offset from screen-space normal variance with a threshold clamp.
- Filament: specularAntiAliasing, variance 0.15, threshold 0.2.
- The JCGT paper notes the 2016 method is in Unity 2018.2+ and Lumberyard.

Hill's warning (Self Shadow 2011) applies to micro-detail: fading bumps with distance alone makes a surface look
*glossier*. Lost normal variance belongs in roughness. For a macro feature such as a roller wave the opposite holds. Its
variance is far below the lobe width, so fading or keeping it changes nothing but the visible waviness.

#### F3.2 Applied to our glass

- **Roll variance.** A sinusoid's slope variance is s²/2: 1.1e-6 at 1.5 mrad. URP floors roughness² at HALF_MIN
  (6.1e-5; clean glass at .96 is 2.6e-6). The roll's variance therefore cannot change the lobe, and a variance-to-roughness
  term for it would draw nothing.
- **Smear normal variance.** 1.2e-5 at the recommended strength (2.1e-4 today), against the smudge lobe's
  α² = (1 − .62)⁴ = 0.021. Also negligible: the smudge's own smoothness already carries its far-field look.
  Toksvig, LEAN or vMF maps are not needed for this material.
- **What would help instead:**
  1. Normal terms only at physical, low-frequency sizes.
  2. A fade for the one high-frequency normal (smear) before it reaches pixel size.
  3. An anti-alias fade for analytic waves once a period spans fewer than about 8–16 px.
- **Distance fades in practice.** Unreal's detail-normal intensity is commonly driven by PixelDepth (Epic's detail
  texture guide; forum practice). Our own speck fade (full at 0.8 m, gone by 2 m) is the same idea.
- **Reflection-only tilt.** A thin parallel pane cancels its own refraction (F2.4), so the tilt belongs only in the
  reflection direction, which is how `FrontRooms/Glass` works. If panes ever get a scene-colour refraction, it must not
  use the roll.
- **Both reflection paths see true distances now.**
  - The cube path is parallax-corrected: box projection has been on in both URP assets since 11-12 10:43, which is
    Lagarde & Zanuttini's parallax-corrected cubemap. D in F2.4 is then the distance to the probe box.
  - The GlassRT path traces the true D.
  - The physical roll therefore applies to both. The old split (0.02 on the cube path, × 0.075 under RT; RT design
    `rt/10_rt_glass_design.md`: "5–15× the tempered limit") is no longer needed.

### F4 Recommendation for `FrontRooms/Glass` (numbers for BUILD)

#### F4.1 Our roll against real glass

The wiggle column assumes a reflected edge as far behind the pane as the camera is in front of it (face-on, in-plane),
at 1080p with a 60° vertical FOV.

| Case | λ (m) | s (mrad) | PV (mm) | P (mD) | Crest focus (m) | 2sD at 1 / 5 / 15 m | m (L = D) at 1 / 5 / 15 m | Edge wiggle |
|---|---|---|---|---|---|---|---|---|
| **Now**, `Glass_Window` term 1 | 0.37 | 20 | 2.36 | 679 | 1.5 | 4 / 20 / 60 cm | 34 / **170 / 509 %** (folds when L = D ≥ 2.9 m; 1.5 m tangential at 60°) | 19 px |
| **Now**, term 2 (diagonal) | 1.00 | 10 | 3.18 | 126 | 8.0 | 2 / 10 / 30 cm | 6 / 31 / 94 % | 9 px |
| Now, where RT covers (× 0.075) | 0.37 | 1.5 | 0.18 | 51 | 19.6 | 0.3 / 1.5 / 4.5 cm | 3 / 13 / 38 % | 1.4 px |
| Premium, 0.003 in @ 0.30 m | 0.30 | 0.80 | 0.076 | 33 | 29.9 | 0.2 / 0.8 / 2.4 cm | 2 / 8 / 25 % | 0.7 px |
| "Often specified", 0.005 in | 0.30 | 1.33 | 0.127 | 56 | 18.0 | 0.3 / 1.3 / 4.0 cm | 3 / 14 / 42 % | 1.2 px |
| Industry typical, 0.008 in | 0.30 | 2.13 | 0.203 | 89 | 11.2 | 0.4 / 2.1 / 6.4 cm | 4 / 22 / 67 % | 2.0 px |
| EN 12150 limit, 0.3 mm / 300 | 0.30 | 3.14 | 0.30 | 132 | 7.6 | 0.6 / 3.1 / 9.4 cm | 7 / 33 / 99 % | 2.9 px |
| **Rec. A** (constant) | 0.37 | 1.5 | 0.18 | 51 | 19.6 | 0.3 / 1.5 / 4.5 cm | 3 / 13 / 38 % | 1.4 px |
| **Rec. B** (distance-held) | 0.37 | 3.0 / 1.5 / 0.5 | 0.35 / 0.18 / 0.06 | 102 / 51 / 17 | 9.8 / 19.6 / 59 | 0.6 / 1.5 / 1.5 cm | 5 / 13 / 13 % | 2.8 / 1.4 / 0.5 px |

- m is face-on. It is ×2 tangential and ×0.5 sagittal at 60°, and the image folds when the tangential m reaches 100 %.
- The starting estimate holds: 0.020 is 10–19× the slope of a 0.1–0.2 mm / 300 mm roller wave. It moves far reflections
  by tens of centimetres.
- The decisive number, though, is the crest focus: 1.5 m against ≥ 7.6 m for any pane the EN limit allows.

#### F4.2 Per term

| Term | Now | Recommended amplitude | Period, shape | Distance behaviour | Filtering |
|---|---|---|---|---|---|
| **Roller wave** (replaces both cos terms) | tilt.x = 0.020·cos(k·u + φ), crests vertical | s_ref **0.0015 rad** = `_RollStrength` (PV 0.18 mm, 51 mD: a good 12 mm tempered pane; the value RT already uses). Material range 0.0010–0.0020 | **1D, crests parallel to the sill: the slope runs along pane v.** λ = `_RollPeriod` **0.37 m** (keep; real 0.20–0.30 m, and a longer period at equal curvature is gentler). Per-pane phase φ as now. Crest depth varies ±25 % (0.75 + 0.25·cos(0.23·k·v + 3.1φ); C1651's crests differ ×2) | **B (recommended):** s = s_ref · clamp(5 m / L, 1/3, 2), i.e. 3.0 mrad at ≤ 2.5 m, 1.5 at 5 m, 0.5 at ≥ 15 m. The waviness then holds at m ≈ 13 % from 2.5 to 15 m: neither gone up close nor folding far. Every band stays inside real glass: near, 102 mD, under the EN limit's 132; far, 17 mD, a premium pane. **A (fallback):** constant s_ref | Analytic. Anti-alias fade when a crest spans < 16 px, zero at 8 px (rollPx = λ / fwidth(m.y); face-on that is beyond 22–43 m at 1080p). No variance-to-roughness term (F3.2) |
| **Cross wave** (tilt.y, 1.0 m diagonal) | 0.010 | **0, remove** | – | – | – |
| **Per-pane bow** (new) | – | sag b = **±0.5–1.5 mm** from the per-pane hash (misc.z) | Half sine across the pane height H, zero at the top and bottom edges: slope_v = −b·π/H·cos(π(v + H/2)/H). ≤ 2.0 mrad at the top and bottom of a 2.4 m pane, 3.4 mD at the centre | None (pane scale) | None |
| **Per-pane tilt** (optional) | – | ±0.5 mrad about the vertical axis (UNVERIFIED: an assumed installation tolerance; no source read) | Constant per pane; reflected lines step by 2τD at vertical joints (1 cm at 10 m) | None | None |
| **Edge kink** (new, optional) | – | lift **0.10 mm** (≤ 0.20: IIBEC / Vitrum edge criteria) over **w = 60 mm** (zone 25–75 mm, AGNORA): slope 2h/w·(1 − d/w), **3.3 mrad at the edge** | Top and bottom edge bands: the leading and trailing edges, parallel to the crests. Both lift toward the same face (per-pane random face) | None | Fade when the band spans < 6 px, zero at 3 px (kinkPx = w / fwidth(m.y)) |
| **Smudge normal** | `_SmudgeNormal` 0.05 (× 2 in code: std 6/13, p99 21/40 mrad) | **0.012** (× 2 = 0.024: std 1.5/3.1, p99 5/9.5 mrad) | Map as now (wuv / 0.9) | **Full ≤ 1.0 m, zero ≥ 2.5 m:** saturate((2.5 − L)/1.5); a texel is one pixel at 1.65 m | Mips plus aniso 16 as imported. No Toksvig: σ² 1.2e-5 ≪ the smudge lobe's α² 0.021 |
| **Smudge / print / dust gloss and haze** | smoothness .96 → .62 (smudge), → .45 (dust × .6); `_Scatter` 1 | **Keep.** This is what carries grime from afar. Optional: smudge smoothness modulated by the smear density, .55–.75, for streaks that survive distance as gloss | – | None (gloss is the far-field look) | – |
| Palm, sleeve wipe, impact bow, fracture facets, foil | event terms | unchanged | – | – | – |
| Refraction of the see-through image | none | **keep none** on pane faces (F2.4) | – | – | – |

#### F4.3 Shader sketch

This goes into both ForwardLit and FRGlassRTPrepass. The shader says to keep the two in sync. The sketch adds no new
material property, so the UnityPerMaterial cbuffer stays identical in both passes:

```hlsl
// camDist: the camera distance already computed for speckNear (move it above the roll).
float camDist = length(input.positionWS - GetCameraPositionWS());
float paneFace = sign(dot(nGeo, cross(input.axisU, input.axisV)));   // +1 / -1 (0 on edge faces): one bent sheet

// Roller wave: 1D, crests parallel to the sill (slope along pane v), held at a physical size (option B).
float k = TWO_PI / max(_RollPeriod, 0.05);
half distGain = (half)clamp(5.0 / max(camDist, 0.05), 0.3333, 2.0);   // option A: distGain = 1
float rollPx = _RollPeriod / max(fwidth(m.y), 1e-6);                  // before any divergent branch
half rollAA = (half)saturate(rollPx / 8.0 - 1.0);                     // 0 at <= 8 px, 1 at >= 16 px
half depthVar = 0.75h + 0.25h * (half)cos(m.y * k * 0.23 + ph * 3.1);
tilt.y += roll * distGain * rollAA * depthVar * (half)cos(m.y * k + ph);   // roll = _RollStrength (0.0015)

// Per-pane bow: half sine across the height (zero at the top and bottom edges, deepest at mid-height), sag +-0.5..1.5 mm.
float paneH = max(2.0 * halfSize.y, 0.1);
float sag = (input.misc.z * 2.0 - 1.0) * 0.0015;
sag = (sag >= 0.0 ? 1.0 : -1.0) * max(abs(sag), 0.0005);
tilt.y += (half)(-sag * PI / paneH * cos(PI * (m.y + halfSize.y) / paneH) * paneFace);

// Edge kink (optional): 0.10 mm over 60 mm at the top and bottom edges, both toward one face.
float kinkPx = 0.06 / max(fwidth(m.y), 1e-6);
half kinkAA = (half)saturate(kinkPx / 3.0 - 1.0);
float kinkSide = frac(input.misc.y * 13.7) > 0.5 ? 1.0 : -1.0;   // decorrelated from the roll phase and the bow
float pTop = saturate(1.0 - (halfSize.y - m.y) / 0.06);
float pBot = saturate(1.0 - (m.y + halfSize.y) / 0.06);
tilt.y += (half)(kinkSide * paneFace * (2.0 * 0.0001 / 0.06) * (pBot - pTop)) * kinkAA;

// Smudge normal (inside _FR_GLASS_GRIME): near only.
half smudgeNear = (half)saturate((2.5 - camDist) / 1.5);
tilt += sn.xy * (_SmudgeNormal * 2.0h) * smudge * smudgeNear;     // _SmudgeNormal 0.012
```

The `fwidth` calls must run before any divergent branch, as the foil's do. The bow and kink are multiplied by the face
sign, as the impact bow is (`BowSlope(m) * dot(nGeo, nPane)`), so both faces form one bent sheet.

#### F4.4 Values outside the shader

| Where | Now | Recommended |
|---|---|---|
| `Glass_Window.mat` `_RollStrength` | 0.02 | **0.0015** |
| `Glass_Window.mat` `_SmudgeNormal` | 0.05 | **0.012** |
| `Glass_Window.mat` `_RollPeriod` | 0.37 | 0.37 (unchanged) |
| `FrontRoomsGlassSetup.cs:84` `SetGlass(window, …, .02f)` and `:89` `_SmudgeNormal .05f` | .02 / .05 | **.0015 / .012**. Otherwise the next EnsureAll() puts the old values back |
| Shader property defaults (`_RollStrength` 0.02, `_SmudgeNormal` 0.05) | – | 0.0015 / 0.012 (new materials only) |
| `FrontRoomsMetalGlassRTRendererFeature.RollScale` (`:101`) | .075 | **1**. Both paths then draw the same pane. The hook's coverage code becomes a no-op and can stay |
| `Glass_Tempered` / `Glass_TemperedDark` / `Glass_Wired` / `Prop_Glass` / CRT faceplate | roll 0 | unchanged. Optional later: 0.0010 on the tempered door lites (one crest per lite, barely visible) |

#### F4.5 What BUILD can check with its own eyes

- **A reflected straight edge.** Use a troffer edge or the ceiling grid, with the camera and the reflected edge equally
  far from the pane. It should wiggle by about s × 935 px at 1080p:
  - today: 19 px, and it folds beyond ~3 m;
  - B: 2.8 px at 1 m, 1.4 px at 5 m, 0.5 px at 15 m.
- **No folds.** No inverted or doubled bands anywhere up to 20 m, including down the raking glass at grazing angles.
- **RT on = RT off.** Frames with GlassRT on and off show the same waviness (same normal in both paths).
- **Near detail.** Within 1 m the smear streaks still show in the reflection. At 3 m the smudge band reads as soft gloss
  loss, not ripples. The pane edges show the kink's bend within 6 cm.

### F5 Sources

Real glass (read 2026-11-12):

- **ASTM International, C1651-11 (2018), "Standard Test Method for Measurement of Roll Wave Optical Distortion in
  Heat-Treated Flat Glass."**
  - Read from a copy hosted at https://learn.glas-pro.com/wp-content/uploads/2021/02/C1651-11-Measurement-of-Roll-Wave-Optical-Distortion-in-Heat-Treated-Flat-Glass1.pdf.
    Catalogue: https://standards.iteh.ai/catalog/standards/astm/218ad7af-266e-4d36-b9cd-5759a3a1faea/astm-c1651-11-2018.
  - Gives: D = 4π²W/L²; the wavelength is often the roll circumference; gauge ≥ 305 mm; end effects excluded; the
    worked example (crests 0.21 m apart, 0.038–0.084 mm).
- **R. D. Bartoe (Vesuvius McDanel), "The Dynamics of Ceramic Rollers and Operating and Maintenance Practices to
  Produce Quality Tempered Glass," Glass Processing Days 2001.**
  - https://www.aisglass.com/wp-content/uploads/2020/10/AIS-366.pdf
  - Gives: GANA's RW factor (same formula); examples of 13 mD acceptable and 66 mD outside the proposal; causes (sag
    between rolls, roll run-out); roll diameters 63.5 / 95.25 mm.
- **National Glass Association, Glass Technical Paper FB18-08 (2023), "Methods of Measuring Optical Distortion in
  Heat-Treated Flat Architectural Glass."**
  - https://glass.org/sites/default/files/2023-06/FB18-08_2023_Methods_Measuring_Optical_Distortion_Heat-Treated_Flat_Glass.pdf
  - Gives: definitions of roll wave, edge kink / lift and hammer distortion; mD as the accepted unit; no industry-wide
    acceptance values; C1652 cameras resolve 5 mD per square inch.
- **A. Rosen and E. Hegstrom, "Glass Distortion: Not Such a Clear View," IIBEC Interface, May/June 2024.**
  - https://iibec.org/publication-post/glass-distortion-not-such-a-clear-view/
  - Gives: 0.003 in centre / 0.008 in edge criteria; the ±100 mD over > 95 % supplier criterion; a 303 mD 95th
    percentile; the mD = 2/R table.
- **Vitro Architectural Glass, "Glass Distortion and Anisotropy" (Glass Education Center, 2024, updated 2026).**
  - https://glassed.vitroglazings.com/topics/understanding-glass-distortion-and-anisotropy
  - Gives: 0.005 in often specified; no standard; recommends an mD specification; roller wave parallel to the sill or
    header; thicker glass distorts less; anisotropy is not a defect.
- **BauNetz Wissen (Heinze), glossary "Rollerwaves."**
  - https://www.baunetzwissen.de/glossar/r/rollerwaves-51501?thema=altbau
  - Gives: EN 12150 / 14179 / 1863 allow 0.3 mm per 300 mm; the practical rule of half the standard, 0.15 mm; most
    visible in reflections of straight structures.
- **Glass and Glazing Federation, Data Sheet 4.4 (Oct 2004), "GGF Standard for the Quality of Thermally Toughened Safety
  Glass for Building."**
  - https://cdn.shopify.com/s/files/1/0622/2749/files/GGF_Standard_Data_Sheet_4.4.pdf
  - Gives: toughened glass cannot be as flat as annealed; overall bow 0.003 mm/mm, local bow 0.5 mm/300 mm (horizontal,
    float); vertical 0.005 and 1.0.
- **Vitrum Glass Group, "TrueForm Tempered" product sheet (2024).**
  - https://www.vitrum.ca/wp-content/uploads/2023/04/TrueformTempered-070424web.pdf
  - Gives: industry-typical tempered ≤ 0.008 in PV; premium 0.003 in middle / 0.008 in at the leading and trailing edges.
- **L. Moreau, A. Betanzos and G. Casas Gonzalez, "Measuring See-Through Distortion," GPD 2025 proceedings, republished
  by glassonweb, 3 July 2026.**
  - https://www.glassonweb.com/article/measuring-see-through-distortion
  - Gives: roller wave up to ~140 mD in reflection on 6 mm FT; the transmitted lens effect is imperceptible even at
    60°; the zebra board test at 9 m.
- **AGNORA, "Distortion in heat treated glass: understanding roller wave, edge lift and bow"** (fabricator article,
  secondary).
  - https://agnora.com/distortion-in-heat-treated-glass-understanding-roller-wave-edge-lift-and-bow/
  - Gives: roller wave spacing 100–300 mm; edge-lift zone 25–75 mm, limit 0.20 mm; most visible in reflection.
- **K. Kuusela (Glaston), "Practical advice on how to reduce roller wave," Glastory, 3 Jan 2015** (secondary).
  - https://www.glastory.net/practical-advices-on-how-to-solve-tempered-glass-quality-problems-roller-wave/
  - Gives: a longer roller pitch makes a larger PV; glass near 650 °C sags between rolls.
- **F. W. DelRio and R. F. Cook, "Quantitative Scanning Probe Microscopy for Nanomechanical Forensics," Experimental
  Mechanics (2016/2017).**
  - https://pmc.ncbi.nlm.nih.gov/articles/PMC5647587
  - Gives: fingermark residue mounds ~200 nm high on day 0, ~100 nm after 3 days (on Si).
- **Google Technology Holdings / Motorola, US 9,110,280 B2 (2015), "Viewable surface having unnoticeable smudges."**
  - https://patents.google.com/patent/US9110280B2/en
  - Gives: smudges are distorted oil droplets, transparent but optically different, seen through the reflectance they
    change; most noticeable at oblique angles.
- **Corning, "Easy-to-Clean Surfaces for Mobile Devices"** (white paper).
  - https://www.corning.com/microsites/csm/gorillaglass/PI_Sheets/WP_Easy_to_Clean_Surfaces.pdf
  - Gives: haze 0.00 % → > 3.5 % after fingerprint oil. The page returned HTTP 403; the figure is from the search
    engine's excerpt.

Rendering:

- **M. Toksvig, "Mipmapping Normal Maps," NVIDIA technical brief 2004; Journal of Graphics Tools 10(3), 2005.**
  - https://developer.download.nvidia.com/whitepapers/2006/Mipmapping_Normal_Maps.pdf
  - Gives: averaged-normal length → variance → lower specular power.
- **C. Han, B. Sun, R. Ramamoorthi and E. Grinspun, "Frequency Domain Normal Map Filtering," SIGGRAPH 2007 (ACM TOG
  26(3)).**
  - https://history.siggraph.org/?p=115337
  - Gives: normal-map mips as NDFs convolved with the BRDF (vMF).
- **M. Olano and D. Baker (Firaxis), "LEAN Mapping," I3D 2010.**
  - https://userpages.cs.umbc.edu/olano/papers/lean/
  - Gives: linearly filterable slope moments; the variance widens the highlight; shipped in Civilization V.
- **J. Dupuy et al., "Linear Efficient Antialiased Displacement and Reflectance Mapping," SIGGRAPH Asia 2013 (ACM TOG).**
  - https://perso.liris.cnrs.fr/victor.ostromoukhov/publications/pdf/SAsia2013-LEADR.pdf
  - Gives: displacement becomes the NDF at a distance.
- **A. S. Kaplanyan, S. Hill, A. Patney and A. Lefohn, "Filtering Distributions of Normals for Shading Antialiasing,"
  HPG 2016 (Eurographics).**
  - https://research.nvidia.com/sites/default/files/pubs/2016-06_Filtering-Distributions-of/NDFFiltering.pdf
  - Gives: the pixel footprint in slope space filters the NDF; covers curvature; combinable with normal-map filtering.
- **Y. Tokuyoshi and A. S. Kaplanyan, "Stable Geometric Specular Antialiasing with Projected-Space NDF Filtering," JCGT
  10(2), 2021.**
  - https://www.jcgt.org/published/0010/02/02/paper-lowres.pdf
  - Gives: the improved estimate; the 2016 method in Unity 2018.2+ and Lumberyard.
- **S. Hill, "Specular Showdown in the Wild West," Self Shadow, 2011.**
  - https://blog.selfshadow.com/2011/07/22/specular-showdown/
  - Gives: fading bumps alone makes a surface glossier; bake Toksvig / variance into gloss; LEAN / CLEAN costs.
- **D. Neubelt and M. Pettineo (Ready at Dawn), "Crafting a Next-Gen Material Pipeline for The Order: 1886," SIGGRAPH
  2013 PBS course notes.**
  - https://blog.selfshadow.com/publications/s2013-shading-course/rad/s2013_pbs_rad_notes.pdf
  - M. Pettineo, "SIGGRAPH Follow-Up" (2013): https://therealmjp.github.io/posts/siggraph-follow-up
  - Gives: shipped pre-computed vMF specular AA; the comparison of LEAN, CLEAN, Toksvig and vMF.
- **D. Chan (Activision), "Material Advances in Call of Duty: WWII," SIGGRAPH 2018 Advances in Real-Time Rendering.**
  - https://www.advances.realtimerendering.com/s2018/MaterialAdvancesInWWII.pdf
  - Gives: gloss mips modified from the normal distribution (shorten, average, convert length to gloss).
- **Unity, HDRP manual, "Geometric Specular Anti-aliasing."**
  - https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@16.0/manual/Geometric-Specular-Anti-Aliasing.html
  - Gives: a smoothness offset from curvature; Screen Space Variance and Threshold.
- **Google, Filament Materials guide, specularAntiAliasing / Variance / Threshold.**
  - https://google.github.io/filament/main/materials.html
  - Gives: a screen-space specular AA filter; defaults 0.15 / 0.2.
- **Epic Games, Unreal Engine API, ECompositeTextureMode (CTM_NormalRoughnessToRed/Green/Blue/Alpha).**
  - https://docs.unrealengine.com/4.27/en-US/API/Runtime/Engine/Engine/ECompositeTextureMode/index.html
  - Gives: normal-map roughness composited into a roughness channel. The page was seen only in search results; the
    Composite Texture guide returned HTTP 403.
- **Epic Games, "Adding Detail Textures to Unreal Engine Materials."**
  - https://dev.epicgames.com/documentation/unreal-engine/adding-detail-textures-to-unreal-engine-materials
  - Gives: detail-normal intensity input. The PixelDepth distance fade is forum practice
    (https://discussions.unity.com/t/normal-map-intensity-based-on-camera-distance/502502).
- **S. Lagarde and A. Zanuttini, "Local Image-based Lighting With Parallax-corrected Cubemap," SIGGRAPH 2012 Talks.**
  - https://history.siggraph.org/?p=140207
  - Gives: parallax-corrected (box-projected) cubemaps; the finite D of our cube path.

Our own files (read only):
- `Assets/Resources/Rendering/FrontRoomsGlass.shader` (roll :612–638, smudge normal :665–666, prepass :1251–1279)
- `Assets/Resources/Surfaces/Glass_*.mat`
- `Assets/Resources/Surfaces/Textures/GlassSmear_N.png` (spectrum and statistics measured)
- `Assets/Editor/Rendering/FrontRoomsGlassSetup.cs:84–89, 178–189`
- `Assets/Scripts/Rendering/FrontRoomsMetalGlassRTRendererFeature.cs:96–101`
- `rt/10_rt_glass_design.md`, the "Roll wave" note (line 226: 0.02 swings a true-parallax reflection by 2.3°, 5–15× the
  tempered limit; hence G-3's 0.075)
- URP package source (`Library/PackageCache`): `com.unity.render-pipelines.universal@327d93d1cbc8/ShaderLibrary/BRDF.hlsl:59-60`
  (roughness ≥ HALF_MIN_SQRT 0.0078, roughness² ≥ HALF_MIN) and `com.unity.render-pipelines.core@02d75770e4b3/ShaderLibrary/Macros.hlsl:50-51`
  (HALF_MIN 6.1e-5)

## The balanced office glass (2026-11-12)

**Red's pick, 2026-11-12 21:22:35 (游戏视觉's chat, after the sheet `images/glass_flat_ab.jpg`): "选balanced".** The balanced glass below is the office glass (landed 20:52); today's roll and B4 (the stronger near wave) stay rejected.

Red, 2026-11-12 16:19:55 (游戏视觉 chat, plain user turn): "目前的办公室玻璃效果蛮不错的，但是波纹有点太明显，以至于从远看这个玻璃非常不像是一个平的玻璃，而是有太多凸起和凹陷的波纹，我需要你平衡这个部分的细节，并且research怎么处理能够保留细节的同时使其足够自然"
(the office glass looks good, but its ripples are too obvious: from a distance it does not read as flat glass but as many bumps
and dents; balance this detail, and research how to keep the detail while making it natural enough).

**Result.** The balanced glass (option B below) makes every office pane read flat from afar: at 5-17 m, wherever the panes reflect
the atrium, the reflection moves 0.2-2.1 px against perfectly flat glass on the desktop and 0.0-0.5 px on the phone, where today's
moves 12-48 px and a quarter to a half of it scrambles. Up close the pane keeps its grime, untouched, and a faint wave (0.6-2.5 px). The traced reflection (GlassRT, desktop
High) draws the same flat pane. Built and measured in the clone W/proj_unlock only; nothing in main, no git, no download, nothing
played aloud.

### B1 What the research and the diagnosis found (merged)

- **The bumps are the roll, and only the roll.** `Glass_Window`'s long-wave roll (0.020 rad at a 0.37 m period, plus a 0.010 rad
  diagonal wave at 1.0 m) makes 98-100 % of the reflection's movement at every view, desktop and phone (diagnosis, 20_verification.md).
  The smear normal moves 0.0-0.2 px; the grime changes haze, not shape.
- **Why it reads as bumps from afar.** 0.020 rad is 6-24 x the slope of real heat-treated glass (0.8-3.1 mrad: ASTM C1651, EN 12150 /
  GGF 4.4, IIBEC, Vitro, Vitrum). Each crest is a curved mirror with a 1.5 m focus (679 mD against 33-140 mD for real panes), so
  anything reflected from beyond about 3 m folds into inverted bands. The crests were vertical, the bad orientation for the office's
  long horizontal sightlines, and at 10-15 m the 0.37 m wave spans only 3-5 px a period on screen, so it aliased into irregular dents.
  The rough figure the workflow started from holds: a 0.02 tilt turns the reflected ray by 0.04 rad and moves things 5-15 m behind
  the pane by 20-60 cm; but a uniform shift is invisible, and what shows is the curvature.
- **What real glass shows, and how renderers keep detail.** Up close a pane's detail is grime seen as gloss and haze, a faint
  one-dimensional roller wave with its crests parallel to the sill, a kink near two edges, and slightly different bow from pane to
  pane. Detail that is larger than a few pixels stays a normal tilt at its physical size; detail smaller than a pixel belongs in
  roughness and haze (Toksvig, LEAN, NDF filtering). For our numbers the variance-to-roughness term draws nothing (the roll's slope
  variance 1.1e-6 sits below URP's roughness floor), so the rule is: grime in smoothness and haze, physically sized low-frequency
  terms in the normal, and every analytic wave faded before it aliases.
- **Scene 4 has no traced glass.** GlassRT registers only the game map's chunks, the Relay and explicit calls, so SP4's panes always
  showed the box-projected probe with the full 0.020 roll; in the game the traced map windows already used 0.0015 (0.020 x 0.075).

### B2 What changed, per term

| Term | Before | Now | Where |
|---|---|---|---|
| Roller wave | two waves: `tilt.x += 0.020 cos(k u + ph)` (crests vertical) and `tilt.y += 0.010 cos(...)` on a 1 m diagonal (an egg-crate; the pair is not the slope field of any surface) | ONE wave, crests parallel to the sill: `tilt.y += s cos(k v + ph)`, s = `_RollStrength` 0.0015 rad (0.18 mm peak to valley at 0.37 m, 51 mD: a good 12 mm tempered pane), each crest's depth +-25 % (C1651's example differs x 2), per-pane phase as before. **Held at a physical size on screen (option B)**: s x clamp(5 m / camera distance, 1/3, 2) = 3 mrad at 2.5 m or nearer, 1.5 at 5 m, 0.5 at 15 m or farther (102 / 51 / 17 mD, all real grades of glass); faded out before it aliases (full at 16 px a period, gone at 8 px) | `FrontRoomsGlassWave.hlsl` (new), both passes |
| Cross wave | 0.010 rad, 1.0 m, diagonal | removed (real roller wave is one-dimensional) | shader |
| Bow (new) | none | per pane, a half sine across the height, peak slope 0.5-1.5 mrad either way (b = 0.16-0.49 mm on SP4's 1.025 m guards): neighbouring panes' reflections no longer line up exactly at a joint | `FrontRoomsGlassWave.hlsl` |
| Edge kink (new) | none | 0.10 mm lift over 60 mm at the top and bottom edges (the leading and trailing edges, parallel to the crests), both toward one face per pane, 3.3 mrad at the edge; faded when the band spans fewer than 6 px | `FrontRoomsGlassWave.hlsl` |
| Smear normal | `_SmudgeNormal` 0.05 (x 2 in code: tilt std 6 / 13 mrad), at every distance | 0.012 (std 1.5 / 3.1 mrad), full within 1.0 m, gone by 2.5 m (a 1.76 mm texel is one pixel at 1.65 m); a smear's residue is 0.1-0.2 um, so from afar it shows only as the gloss loss and haze it already had | shader, both passes |
| Grime: dust, smears, prints, specks, haze, the two faces, the green edges | as they were | unchanged (this is what carries the detail from afar) | - |
| Palm, sleeve wipe, impact bow, fracture facets, crushed glass, foil | event terms | unchanged | - |
| Traced reflection (GlassRT) | roll x `_FR_GlassRTRollScale` 0.075 where traced | RollScale 1: the material's wave is physical now, so the traced and the box-projected reflections draw the same pane (the ForwardLit hook's scale becomes a no-op and stays) | `FrontRoomsMetalGlassRTRendererFeature.cs` |
| Materials | `Glass_Window` roll 0.02, smudge normal 0.05 | 0.0015 / 0.012 (`_RollPeriod` 0.37 kept); `FrontRoomsGlassSetup.EnsureAll` writes the same values (else the next URP setup run would put the old ones back); shader defaults 0.0015 / 0.012 | `Glass_Window.mat`, `FrontRoomsGlassSetup.cs`, shader `Properties` |
| Panes with roll 0 (door lites `Glass_Tempered` / `_Wired` / dark twins, `Prop_Glass`, `Prop_BottleBlue`, shards, the CRT faceplate) | flat | still exactly flat: the bow and the kink scale with `saturate(_RollStrength / 0.0015)` | - |

Rules kept: no new material property and no new keyword (the UnityPerMaterial cbuffer is identical in both passes, the debris test
R9's property list and the stages test's pragma comparison hold); the derivative (`fwidth` of pane v) is taken before any divergent
branch, in the prepass before its clips (the prepass renders at the camera's full size, so both passes fade the wave at the same
distance); every tilt is signed by the face, so the two faces of a pane are one bent sheet. ALU only: no texture, no sampler. Not
built (the research marks them optional): the per-pane tilt about the vertical (an unverified installation tolerance) and a smudge
smoothness following the smear density.

### B3 Four settings, rendered side by side; B recommended

All four carry the same bow, edge kink and grime; each was swapped onto the panes at runtime (clone-only shader copies or a property
block) in the same run as the package's own shader, so every column shares one scene, one camera and one light.

| Setting | What it is | Verdict |
|---|---|---|
| A, constant | the wave at 1.5 mrad at every distance | reads flat everywhere (0.0-1.0 px); calmer than B up close. Defensible; not chosen because the pane's faint life up close is then about half of B's |
| **B, held at a physical size (recommended, the package)** | 3 mrad within 2.5 m, 1.5 at 5 m, 0.5 at 15 m | reads flat from afar (0.2-2.1 px desktop, 0.0-0.5 px phone) and keeps a faint wave up close (0.6-2.5 px, strain at most 0.07); the reflection's local magnification varies by about the same 13 % at every distance |
| B4, a stronger near hold | x clamp(5 m / distance, 1/3, 4): 6 mrad within 1.25 m | rejected: on the guards seen from above at 0.6-1.5 m the reflected lamps wave and scramble again (6.6-18 px, strain 0.44-0.74, up to 9 % of the reflection scrambled) |
| B + today's smear relief | `_SmudgeNormal` 0.05 instead of 0.012, still gone by 2.5 m | rejected as pointless: at most 2 levels on any pixel at 0.5-1.5 m, the same wobble to the second decimal |

### B4 The A/B on the desktop (scene 4, SP4 NEW; the diagnosis' views)

Method, as the diagnosis measured it (20_verification.md, "Office glass flatness"): reflection-only frames (base, dust and edge colours
black, alpha 1, scatter 0), each against the FLAT frame of the same run (no normal term at all), block matching (32 px blocks, NCC);
two fixes to the measure, applied to every column alike: (1) the smallest displacement whose NCC is within 0.015 of the best peak
(`analyse.py --robust 0.015`: along a speckled lamp streak the NCC ridge is nearly flat and the global peak slid by up to the 48 px
search radius; B's first n0g number, 12.7 px, was such a slide along a streak that had moved 2-3 px across it); (2) the p90 is taken
over every textured block, a block that no longer matches counted at the 48 px search radius (`d_p90c_px`: TODAY at f15 matched only
its still blocks and read 0.3 px, though a third of the reflection was scrambled). Desktop Ultra 1920 x 1080, vertical FOV 76,
GlassRT at High (it traces none of scene 4's glass), steady lamps, grain and dithering off. Numbers: renders/glass_flat/ab.tsv,
ab_summary.tsv; frames renders/glass_flat/ab_desk (132 stills + 4 walks of 300 frames, 18:10-18:16). In this run f05 looked at the
neighbour of the diagnosis' pane (centre x 17.25 instead of 15.75, a tie in the nearest-pane pick), 1.5 m along the same guard run;
the near run and the phone run used the diagnosis' own pane.

p90 shift of the reflection against FLAT, px (the share of scrambled blocks, or the strain p90):

| View | Dist (m) | TODAY | A constant | B (rec.) | floor |
|---|---|---|---|---|---|
| n0sf: near: storefront 1 m face on | 1.1 | 16 (1 % scr.) | 0.6 (str. 0.01) | 0.7 (str. 0.02) | 0.1 (str. 0.00) |
| n45sf: near: storefront 1 m at 45 deg | 1.1 | 17 (2 % scr.) | 0.3 (str. 0.01) | 0.6 (str. 0.02) | 0.0 (str. 0.00) |
| n0g: near: guard 1.5 m, looking down | 1.5 | 25 (8 % scr.) | 1.0 (str. 0.03) | 2.5 (str. 0.07) | 0.0 (str. 0.00) |
| n45g: near: guard 1.5 m at 45 deg | 1.5 | 46 (44 % scr.) | 0.6 (str. 0.02) | 1.2 (str. 0.03) | 0.0 (str. 0.00) |
| f05: far: guard run 5 m, 10 deg grazing (neighbour pane) | 5.1 | 41 (35 % scr.) | 0.8 (str. 0.02) | 2.1 (str. 0.06) | 0.0 (str. 0.00) |
| f10: far: guard run 10 m, 10 deg grazing | 10.1 | 48 (36 % scr.) | 0.5 (str. 0.02) | 0.7 (str. 0.05) | 0.1 (str. 0.00) |
| f15: far: guard run 15 m, 10 deg grazing | 15.0 | >= 48 (33 % scr.) | 0.3 (str. 0.01) | 0.2 (str. 0.01) | 0.1 (str. 0.00) |
| s00: arrival: guard 0.8 m + atrium 10-17 m | - | 39 (35 % scr.) | 0.5 (str. 0.02) | 0.7 (str. 0.03) | 0.1 (str. 0.01) |
| s08: storefront from inside 7.6 m | - | 0.3 (0 % scr.) | 0.2 (str. 0.01) | 0.1 (str. 0.01) | 0.1 (str. 0.01) |
| s09: gallery guard 1.5 m + storefront 16 m | - | 42 (38 % scr.) | 0.4 (str. 0.03) | 0.3 (str. 0.02) | 0.1 (str. 0.00) |
| gv: band guard 8 m grazing | 8.1 | 25 (42 % scr.) | 0.6 (str. 0.04) | 0.5 (str. 0.03) | 0.3 (str. 0.00) |
| x15: storefront across the atrium 15 m | 15.0 | 43 (52 % scr.) | 0.5 (str. 0.04) | 0.5 (str. 0.04) | 0.2 (str. 0.01) |

- By eye (every frame looked at): TODAY's guard runs and the far storefront lites show the wavy bands and broken lamp reflections Red
  described; under B the same glass reads as flat sheets with straight reflected lines, and the lamp glints on the storefront at 1 m
  are round where TODAY stretches them into slits. B and FLAT differ only in a faint wave up close.
- TODAY in this run reproduces the game: against the diagnosis' own TODAY frames of the same camera (s00, n0sf, x15) the look differs by
  0.05-0.07 levels on average, at most 0.1 % of pixels by more than 4 levels.
- The walk past (walkS, 5 s at 60 fps along the south walkway's guards): main's `Tools/lookdev/flash_check.py` (449c6631), screen rule:
  0.5 flashes in the worst second for TODAY, A, B and FLAT alike (window warning 1.5 each, per block 6.0; every one PASS): the glass
  adds no flash and takes none away. The walk's one large change (62.4 % of the frame within one frame at 1.517 s) is the same in
  FLAT, so it belongs to the walk, not the glass. Film: renders/glass_flat/films/walk_ab_desk.mp4 (TODAY, A, B, FLAT, |TODAY - FLAT|
  x 4, |B - FLAT| x 4; chin mark, no audio).

### B5 Up close: B against a stronger near wave (B4) and today's smear relief

Rendered in ONE run (renders/glass_flat/ab_near: 104 stills + 4 walks, 20:26-20:31, desktop as above), including two views closer
than the diagnosis went (0.5-0.6 m from the glass):

| View | Dist (m) | TODAY | B (rec.) | B4 near x4 | B + smear .05 | floor |
|---|---|---|---|---|---|---|
| n05sf: close: storefront 0.5 m face on | 0.6 | 23 (0 % scr.) | 0.7 (str. 0.03) | 0.7 (str. 0.06) | 0.7 (str. 0.03) | 0.1 (str. 0.00) |
| n06g: close: guard 0.6 m, looking down | 1.2 | >= 48 (39 % scr.) | 1.0 (str. 0.03) | 6.6 (9 % scr.) | 1.0 (str. 0.03) | 0.0 (str. 0.00) |
| n0sf: near: storefront 1 m face on | 1.1 | 16 (1 % scr.) | 0.7 (str. 0.02) | 0.7 (str. 0.04) | 0.7 (str. 0.02) | 0.1 (str. 0.00) |
| n45sf: near: storefront 1 m at 45 deg | 1.1 | 17 (2 % scr.) | 0.6 (str. 0.02) | 0.7 (str. 0.06) | 0.6 (str. 0.02) | 0.0 (str. 0.00) |
| n0g: near: guard 1.5 m, looking down | 1.5 | 25 (8 % scr.) | 2.5 (str. 0.07) | 12 (str. 0.44) | 2.5 (str. 0.07) | 0.0 (str. 0.00) |
| n45g: near: guard 1.5 m at 45 deg | 1.5 | 46 (44 % scr.) | 1.2 (str. 0.03) | 18 (8 % scr.) | 1.2 (str. 0.03) | 0.0 (str. 0.00) |
| f05: far: guard run 5 m, 10 deg grazing (the diagnosis' pane) | 5.1 | 45 (33 % scr.) | 0.6 (str. 0.02) | 0.7 (str. 0.02) | 0.6 (str. 0.02) | 0.1 (str. 0.00) |
| s00: arrival: guard 0.8 m + atrium 10-17 m | - | 39 (35 % scr.) | 0.7 (str. 0.03) | 0.7 (str. 0.03) | 0.7 (str. 0.03) | 0.1 (str. 0.01) |

(Dist is to the pane's centre.)

- **B4 brings the bumps back on the guards.** The guards are seen from above at 27-43 deg from their plane and reflect lamps several
  metres away, and both multiply a wave's effect (research F2.4: the tangential magnification grows as 1/cos of the incidence, the
  shift with the reflected distance). At 6 mrad the reflected lamp streak bends into waves again and part of it scrambles; on the
  storefront lites, which are seen nearly face on, B4 moves no more than B (0.7 px) at twice B's strain.
- **The smear relief strength changes nothing visible.** B with 0.05 against B with 0.012: at most 2 levels on any pixel at every view,
  0.5 m included. The smear's detail is its gloss loss and haze (smoothness .96 -> .62, `_Scatter`), which both keep; the normal stays
  at the physical 0.012.
- The five views both desktop runs share (s00, n0sf, n45sf, n0g, n45g) reproduced TODAY's and B's numbers to the digit, two hours and
  two clone syncs apart.
- Walk (TODAY, B, B4, FLAT): flash_check.py, screen rule: 0.5 flashes in the worst second for all four (window 1.5, per block 6.0),
  every one PASS. Film: renders/glass_flat/films/walk_ab_near.mp4.

### B6 Phone (the iPhone Pro profile, FrontRooms_URP_Handheld 2622 x 1206, FOV 92, GlassRT off)

One run, the same twelve views and the walk (renders/glass_flat/ab_phone: 156 stills + 4 walks, 20:31-20:37):

| View | Dist (m) | TODAY | A constant | B (rec.) | B4 near x4 | floor |
|---|---|---|---|---|---|---|
| n0sf: near: storefront 1 m face on | 1.1 | 15 (2 % scr.) | 0.6 (str. 0.02) | 0.7 (str. 0.03) | 0.7 (str. 0.06) | 0.0 (str. 0.00) |
| n45sf: near: storefront 1 m at 45 deg | 1.1 | 16 (1 % scr.) | 0.4 (str. 0.01) | 0.6 (str. 0.02) | 1.5 (str. 0.05) | 0.0 (str. 0.00) |
| n0g: near: guard 1.5 m, looking down | 1.5 | 6.6 (0 % scr.) | 0.2 (str. 0.01) | 0.2 (str. 0.01) | 0.2 (str. 0.01) | 0.2 (str. 0.01) |
| n45g: near: guard 1.5 m at 45 deg | 1.5 | 14 (31 % scr.) | 0.1 (str. 0.01) | 0.2 (str. 0.01) | 0.2 (str. 0.01) | 0.1 (str. 0.00) |
| f05: far: guard run 5 m, 10 deg grazing | 5.1 | 21 (36 % scr.) | 0.5 (str. 0.03) | 0.5 (str. 0.02) | 0.5 (str. 0.02) | 0.1 (str. 0.00) |
| f10: far: guard run 10 m, 10 deg grazing | 10.1 | 13 (30 % scr.) | 0.3 (str. 0.02) | 0.3 (str. 0.02) | 0.3 (str. 0.02) | 0.2 (str. 0.02) |
| f15: far: guard run 15 m, 10 deg grazing | 15.0 | 0.2 (9 % scr.) | 0.0 (str. 0.00) | 0.0 (str. 0.00) | 0.0 (str. 0.00) | 0.0 (str. 0.00) |
| s00: arrival: guard 0.8 m + atrium 10-17 m | - | 27 (28 % scr.) | 0.3 (str. 0.01) | 0.2 (str. 0.01) | 0.2 (str. 0.01) | 0.1 (str. 0.01) |
| s08: storefront from inside 7.6 m | - | 0.1 (0 % scr.) | 0.1 (str. 0.00) | 0.1 (str. 0.00) | 0.1 (str. 0.00) | 0.1 (str. 0.00) |
| s09: gallery guard 1.5 m + storefront 16 m | - | 34 (24 % scr.) | 0.2 (str. 0.02) | 0.2 (str. 0.01) | 0.2 (str. 0.01) | 0.1 (str. 0.01) |
| gv: band guard 8 m grazing | 8.1 | 12 (30 % scr.) | 0.3 (str. 0.01) | 0.2 (str. 0.01) | 0.2 (str. 0.01) | 0.1 (str. 0.01) |
| x15: storefront across the atrium 15 m | 15.0 | 35 (25 % scr.) | 0.4 (str. 0.01) | 0.4 (str. 0.02) | 0.4 (str. 0.02) | 0.1 (str. 0.00) |

- The phone's wider view puts fewer pixels on each pane, so every number is smaller than on the desktop, TODAY's too; the pattern is
  the same: TODAY scrambles a quarter to a third of the far reflections, B moves them 0.0-0.5 px. By eye, the clearest case is f05's
  upper storefront lites: TODAY breaks their reflected lamps into vertical streaks and zig-zag bands; B shows round lamps and a
  straight ceiling grid, as FLAT does.
- Walk (TODAY, A, B, FLAT): 0.5 flashes in the worst second for all four (window 1.5, per block 4.5), every one PASS. Film:
  renders/glass_flat/films/walk_ab_phone.mp4.

### B7 GlassRT: the traced path draws the same pane

Scene 4 traces none of its glass, so the traced path was checked in the game with main's own GlassRT verify harness
(`FrontRoomsGlassRTVerify`, e7000649, `-frVerifyOnly views`) run in the clone with the package in place (20:37-20:42; frames and
log: renders/glass_flat/rt_views, 38 frames): the game scene from the seeded start (run seed 516574485), a Level 0 map window on
`Glass_Window`, five views at 1.5 m (head on at eye level and at the centre, 50 and 65 deg off the normal) and 0.55 m (the pane fills
the frame), each with GlassRT Off, High and Ultra and the harness's planar-mirror reference.

- Traced on every view with no miss: IoU(prepass, raster) 0.997-0.999, IoU(traced, prepass) 0.989-0.997.
- Inside the glass RT High differs from Off by a mean of -1.25 to +0.74 levels (the traced room replaces the cube, weighted by the
  glass's own Fresnel). Against the flat mirror, 85-98 % of the 64 px glass blocks are within 0.9-1.1 of its luminance (median ratio
  1.004-1.015, views 1-3); the run of 11-02 (main's shader, the 0.0015 two-way roll under RT, another window of the same map) read
  78-94 % and 1.043-1.049: the traced pane now sits closer to a flat mirror.
- The harness's inert check (RT traced at weight 0 must equal Off bit for bit): 0 px on views 1, 2, 3 and 5; on view 4 (65 deg) 32 px
  differ by one level, every one on the opaque wallpaper beyond the doorway (x 101-246; the glass spans x 853-1162), none on glass,
  so outside the glass shader's reach (the same view read 0 px on 11-02 and 212 px on 10-14).
- By eye: Off and High show the same flat pane; the traced room and the reflection-only body reflect as straight, steady shapes, with
  no wave, fold or seam.

### B8 Gates (rule 25)

- **Roslyn macOS + iOS, 0 errors:** `fr gate --staging staging/glass_flat` PASS, refreshed on main as it is at 20:51 (fingerprint
  8a339e04b92a; at 20:01 f6d75af89af4 too; 2 overrides: `FrontRoomsGlassSetup.cs`, `FrontRoomsMetalGlassRTRendererFeature.cs`); and on the clone's whole tree
  with the package and the clone-only harnesses at every take.
- **Shader compiles, offline, both passes** (clone-only `FrontRoomsGlassFlatChecks`, edit mode): `ForwardLit` 16 / 16 stage variants
  and `FRGlassRTPrepass` 8 / 8 on **Metal macOS, Metal iOS and D3D11**; `ForwardLit` 16 / 16 on **GLES3x (WebGL 2)** (the prepass,
  stripped from WebGL builds, also compiles: 8 / 8, not judged). Keyword sets: none; grime; grime + main and additional light
  shadows, soft shadows, cluster loop, cookies, fog; + instancing; + `_FR_GLASS_RT`; + probe blending and box projection; + box
  projection and the probe atlas; the wired lite with LOD cross-fade. The UnityPerMaterial cbuffer is 416 B in every variant, as
  main's; the compiled code is +1.5 % (ForwardLit) and +3 % (prepass) against main's shader compiled the same way. In every Unity run
  of this stage the glass shaders imported with no error and the logs hold 0 shader errors and 0 compile errors.
- **The glass editor tests** (their own `Run` by reflection): `FrontRoomsGlassDebrisTests` 16 / 16 PASS, R9 included (57 properties,
  the same list as main); `FrontRoomsGlassStagesTests` 13 / 14: S1a PASS (the keyword pragmas are identical to main's: 20 lines, read
  against a lab reference copy of main's shader), S1c, S1d WebGL 2 6 / 6 and Metal 20 / 20, M1-M8 PASS. **S1b FAIL is the test's,
  not the package's:** it calls `ShaderUtil.GetVariantCount(shader, false)` by reflection, which read 491533 = 491533 on Unity
  6000.3.10f1 (10-14). On 6000.6.3f1 the method is `bool GetVariantCount(Shader s, bool usedBySceneOnly, out ulong outCount)` (a probe
  in the A/B harness listed it; it returns True for the package and for main's copy), so the two-argument call throws inside the
  test's try and both counts read 0. With S1a identical and the compiles above, the variant space cannot differ. The fix belongs in
  the test (pass the third argument and read it back); `FrontRoomsGlassStagesTests.cs` is not part of this package.
  `FrontRoomsGlassCompileCheck` (the URP setup hook plus GLES3x / Metal) 28 variant stages OK, the glass materials stay on
  FrontRooms/Glass. `FrontRoomsGlassRTCoreGateTest` 96 PASS (the package does not touch the GlassRT default rule). Main's
  `FrontRoomsGlassRTVerify` views phase: B7.
- **Package:** `W/apply/glass_flat` (mkapply): DRY RUN OK on main at 18:54, 20:01 and 20:51 (every base matches); a rehearsal
  `--apply` on a scratch copy gives MANIFEST OK and a rerun ALREADY APPLIED. `fr land staging/glass_flat` (dry run) OK at 18:54.
  **LANDED 2026-11-12 20:52** by account E (local_9cd27fc4): LANDINGS / MERGED rows, MANIFEST OK.

### B9 Files (package `W/apply/glass_flat`, against main as of 2026-11-12 20:51)

| Path | Main | Package |
|---|---|---|
| `Assets/Resources/Rendering/FrontRoomsGlass.shader` | 4fb9fad6 | 702c70d8 |
| `Assets/Resources/Rendering/FrontRoomsGlassWave.hlsl` (+ `.meta`, guid 07f751ba...) | absent | e8677831 (+ ff998851) |
| `Assets/Resources/Surfaces/Glass_Window.mat` | b274e51a | 0eb2e8ce |
| `Assets/Editor/Rendering/FrontRoomsGlassSetup.cs` | 36fd8861 | 2486afbf |
| `Assets/Scripts/Rendering/FrontRoomsMetalGlassRTRendererFeature.cs` | d4ced531 | 24069419 |

All five are this line's (rule 3: `Resources/Rendering`, `Resources/Surfaces`, `Editor/Rendering`, `Scripts/Rendering`). The four
existing `.meta` files are kept (GUIDs unchanged). The clone-only A/B and check harness lives in
`W/structures_assets/kits/glass_flat/harness_ab` and was moved out of the clone after every batch.

### B10 Not done, not measured

- WebGL was compiled (GLES3x), not rendered. Frame time was not measured (ALU only; +1.5 % compiled code).
- The game's Office-zone windows were not rendered on their own: the GlassRT check used a Level 0 map window (the same material, the
  same shader path).
- The edge kink sits mostly behind the guards' shoe and cap rail and the storefront's frame in SP4, so it is barely visible there.
- On the thin edge faces of a pane the face sign is `sign()` of a dot product that is zero only up to rounding, so those 6-12 mm strips
  may take the wave and bow at either sign (a few mrad on a strip a few pixels wide; nothing showed in any frame). Testing the dot
  against 0.5 instead would make "no tilt on the edges" exact: a one-line follow-up for the next change to the glass shader.
- Red's own pick between B and the calmer A is open; B is what the package carries.
