# 70 · Monster-approach warning look: render pipeline and cost (技术美术, phase 1)

Line `tech_art_warn`, a side session of 技术美术 (account E, `local_94d66e4d`, started from 箭头遮罩与去色处理 `local_147a3e1b`).
Red, 2026-12-19 16:03:40 PST, Red's own turn in that chat:
「我也需要你开启一个技术美术的对话，去思考如果是同样的画面目的，如何能够在系统渲染管线优化上，还有性能上有更聪明的做法，但是不要马上就直接改动另一个对话的策略，视觉对话需要在不惜代价和成本的情况下先落地内容，保证内容准确无误之后，你再对内容进行优化。」

Status: **phase 1, read only.** Nothing here changes the visual chats' approach or files, and nothing was sent to them. Phase 2 starts
only after the warning look has landed in main and Red says, in this line's chat, that the content is right (§7).
Read 2026-12-19 16:10-17:05: `W/lighting_zones` r6-r8 (README, `ZonesDesat.shader` of 16:08 and its r8 of 16:37,
`FrontRoomsZoneLookProto.cs`, `cue_bold/`), `W/structures_assets/snow_tv` (shader, feature, driver header), main's FrontRooms/Surface cue
block, `FrontRoomsCueInk.cs`, `FrontRoomsPostStack.cs`, `FrontRoomsLook.cs`, `FrontRoomsQuality.cs`, `ZoneLook/`, the URP assets and
renderers, and the URP 17.6 and Core RP package source (`Library/PackageCache/com.unity.render-pipelines.universal@327d93d1cbc8` = "URP",
`...core@02d75770e4b3` = "Core"). A read-only research sweep (workflow `wf_76222bf6-6f6`, three explorers: TBDR and Render Graph, URP
extension points and pipeline states, CPU and memory; 16:31-17:03) corrected the first draft; its findings are folded in with their
sources. No run, no capture, no device: every size and time below is an ESTIMATE unless marked otherwise.

## 0. Short answer

1. As prototyped, the warning look adds work only after URP's post-processing. The grey pass makes uber write an intermediate instead
   of the screen, copies it, draws, and makes URP add a final blit; the snow pass adds another copy and draw while it is live. On the Mac
   and the iPhone (4x MSAA at 100 %) that intermediate and the copy are **4x MSAA**, because URP copies the camera colour's descriptor.
   The grey runs for every camera, every frame of a run, grey or not, and switching the passes on or off rebuilds the renderer.
   Upper bound, uncompressed: iPhone 16 Pro 2.7 ms a frame for the grey and 4.9 ms with the snow, plus about 126 MB of extra targets
   while it runs; iPad Pro 11" 0.9-1.5 ms; Mac 0.3-1.8 ms by window size (§3). Apple's lossless compression may cut the 4x part a lot,
   since the four samples are equal (not measured).
2. It forces no new depth texture or depth copy anywhere: both URP assets already ask for depth, SSAO already makes it (a prepass on the
   desktop, a copy after the skybox on handhelds) and STP reads it on the iPads.
3. The arrows need no mask in post: r7 writes their value into the cue slices (ZonesCueBold through the forged channel), so
   FrontRooms/Surface draws dark arrows on a light wall exactly where the ink is, and the grey keeps luminance. Its cost is memory
   (+10.7 MiB on iOS, +42.7 MiB on the Mac). A mask in post would have to rebuild each wall's print UV and slice and would still miss at
   edges (§3.4).
4. Same picture, cheaper (phase 2): **O1** the grey only for the game camera and only while something is grey, switched without a
   renderer rebuild; **O2** the grey once per pixel and the snow after it, single-sample, no copies, the last pass writing the screen;
   **O4** no first-use stall at the first warning; **O5** no per-frame garbage or bulk CPU work; **O6/O7** two unused slices out of the
   cue sheets and one array tap per arrow pixel, with the Surface edit the bold channel needs anyway. On the iPhone: from ~291 to ~63 MB a
   frame while grey and snow show (4.9 → 1.05 ms upper bound), ~164 → ~38 MB with the grey alone, and nothing while nothing is grey.
   **O3b / O3** (the grey read back from the screen in place, or inside URP's own uber pass) only if the device still runs over budget.
5. Out, because the picture would change: the grey written by FrontRooms/Surface (the film look's grade re-tints it; glass, haze, lenses
   and the Relay keep colour), an ink mark (stencil, alpha, rendering layers), passes before post or before STP, ZoneLook or the LUT for a
   per-cell grey, a half-resolution amount (§5).
6. Found while mapping, correctness not cost: under STP the grey pass reads the depth at the wrong place (its screen uv divides by the
   render size while it draws at the output size): on an iPad at 90 % the grey lands up to 11 % of the screen off at the far edges (33 % at
   75 %). Desktop, the iPhone at 100 % and the FSR path are right. A one-line fix in the visual chat's shader (§6 C1).

## 1. The picture to keep

- **Lamps** (lighting_zones r5/r6): rings by the Relay's path distance (core out, near dim with hard flicker, alert dips), flicker `Bn2h`;
  each cell keeps one real light whatever its lens layout (iOS light budget); extra lenses (Q1/Q2/Q4, L11 squares) are lens units only.
- **Grey** (r6; Red 12-19 15:41 「目前的任何变色就不要再是色相上的变化了，而是从有颜色变成黑白」): `Hidden/FrontRooms/ZonesDesat`, a
  FullScreenPassRendererFeature at AfterRenderingPostProcessing, Fetch Color Buffer, Depth required, added at run time to every renderer
  but Water. Per pixel: depth at the lens-distorted uv (URP's DistortUV re-implemented for the film look's -0.04 / 1.01), world position,
  a normal from ddx/ddy of it, a push off the surface, the 3 m cell in `_ZD_Cells` (64 x 64 RGBA8, toroidal: r loss of colour, g open
  edges), blends across open edges only, Rec.709 luminance kept. r8 (16:37; Red 16:3x, softer edges) adds a smooth field (D1-D4) and edge
  styles: D2 a 4.5 cm halftone screen on the surfaces, D3 2 px signal rows with a chroma bleed that reads the pixel 3 px to the left, D4
  ink-bleed noise; D0 is r6 unchanged. Everything below holds for every style unless it says otherwise.
- **Arrows** (r7; Red 12-19 16:00 「目前变成灰色之后，我认为应该有目的性的调整灰色区域的黑白关系，让箭头变得更佳显眼，避免直接desaturated之后导致的 visualcommunication 问题」):
  `cue_bold/build_cue_bold.py` re-encodes the turn slices for value (chevrons deep ink, panel ground lifted toward cream, stripes faint);
  the near ring's cells are written as message 2 and `_FR_CueForged` is held on that sheet while the look runs. In affected zones every
  arrow points at the monster.
- **Snow TV** (雪花效果与屏幕干扰（怪物逼近）, `research/lamp_warn/40_snow_tv.md`): `Hidden/FrontRooms/SnowTvProto` after post, game camera
  only, enqueued only while live: grey by luma in a sqrt space, gain, contrast, zero-mean snow (a new field 30 times a second), scan lines or
  monitor stripes, a hum bar, corners; option B adds a ghost, a chroma fringe and sync tears; round 3 a bend. Red:
  「黑白和雪花应该是在能够保证玩家可以看的清路的情况下去做的」.
- **Film look** (`Resources/Rendering/FrontRoomsPost.asset`, `FrontRoomsPostStack.ConfigureCamera`): lens distortion -0.04 (scale 1.01),
  chromatic aberration 0.06, HQ bloom 0.55, vignette 0.26 (warm colour), the LUT (white balance temp 9 / tint -7, saturation -8, contrast -6,
  split shadows / midtones / highlights, lift, ACES), film grain Medium3 0.22 (response 0.75), camera dithering on, camera AA none,
  pipeline MSAA 4x. Low Power Mode turns bloom, AO, shadows and the air off (`FrontRoomsQuality.cs:456-460`), so its picture differs anyway.
- "Same picture" below means the landed look frame for frame: A|B films on the same route, seed and camera (with the game's sound), a pixel
  diff whose differences stay at rounding level (at most 2 of 255, none structured), and the same flash-check results.

## 2. The stack as URP 17.6 draws it (source read)

A game frame with the warning on: shadows → opaques and skybox → depth (desktop: SSAO's Depth Normals prepass; handhelds: an R32F copy
after the skybox for SSAO After Opaque, five depth-reading transparents and STP) → SSAO → transparents, air → [STP on iPads and other
handhelds below 100 %] → bloom → **uber** (lens distortion, chromatic aberration, bloom, vignette, LUT, then grain and dither) →
**AfterRenderingPostProcessing: grey (copy + draw), snow (copy + draw, while live)** → [FSR path only: final post = EASU, RCAS, grain,
dither] → **URP's final blit** → overlay UI.

| # | fact | where |
|---|---|---|
| S1 | Any pass between AfterRenderingPostProcessing and AfterRendering (read from the active queue, per camera, per frame) sets `hasPassesAfterPostProcessing`; uber then writes `_CameraColorAfterPostProcessing` instead of the back buffer, and the final blit is added. Without such a pass uber writes the screen itself, as it does today on every path but FSR. | URP `UniversalRendererRenderGraph.cs:1404, 1435, 1490-1496` |
| S2 | That target is `CreateTexture(sourceTexture)`, which copies the camera colour's whole descriptor, MSAA count included (URP's own TODO says so). On 4x paths it is a 4x B10G11R11 texture. | URP `Passes/PostProcess/UberPostProcessPass.cs:139-146`; Core `RenderGraph/RenderGraph.cs:714-722` |
| S3 | Fetch Color Buffer: `AddBlitPass` becomes `AddCopyPass`, a framebuffer-fetch copy merged into uber's native pass, per sample (CopyMS) on MSAA; the draw then binds the camera colour with `AccessFlags.Write`, not `WriteAll`, so the target is loaded (all four samples stored by uber and loaded again on 4x paths). | URP `RendererFeatures/FullScreenPassRendererFeature.cs:177-184, 251`; Core `RenderGraph/RenderGraphUtilsBlit.cs:414-424`, `Compiler/NativePassCompiler.cs:1401-1420` |
| S4 | A final post pass exists only for FXAA, FSR 1, or TAA with sharpening above 0. STP turns TAA on but skips its sharpening; there is no final pass under STP only because the game camera's sharpening is 0. Grain and dither run in uber unless that pass exists. | URP `UniversalRendererRenderGraph.cs:1397-1400`; `UberPostProcessPass.cs:203-207` |
| S5 | `_ScaledScreenParams` is set once per camera at the render size; after STP URP updates `_ScreenSize` only, and post runs at the output size. | URP `ScriptableRenderer.cs:304`; `Passes/PostProcess/UpscalerPostProcessPass.cs:230-250`, from `StpPostProcessPass.cs:82` |
| S6 | A project pass may write the back buffer itself (`UniversalResourceData.SwitchActiveTexturesToBackbuffer`, public); URP then adds no final blit. Render-graph intermediates are bottom-left, the Metal back buffer top-left: a pass that writes the screen samples with URP's scale-bias flip. | URP `FrameData/UniversalResourceData.cs:39-50`; `UniversalRendererRenderGraph.cs:1488-1496`; `PostProcessUtils.cs:386-392` |
| S7 | `SetDirty` on renderer data (what both prototypes call after adding or removing their features) rebuilds the whole UniversalRenderer on next use: every feature's `Create()` (SSAO's included), every post pass and the LUT pass. A feature authored in the asset and switched with `SetActive`, or a pass enqueued from `beginCameraRendering`, switches for free. FullScreenPassRendererFeature itself skips only Preview and Reflection cameras. | URP `ScriptableRendererData.cs:59-66`; `Data/UniversalRenderPipelineAsset.cs:915-931`; `ScriptableRenderer.cs:1145-1167`; `FullScreenPassRendererFeature.cs:97-102` |
| S8 | The render-graph pool frees a texture unused for more than 10 frames, so each warning onset after a pause allocates its targets again (about 63 MB each on the 4x paths at 3.16 Mpx). | Core `RenderGraph/RenderGraphResourcePool.cs:45, 211-220` |
| S9 | Grain = input x (1 + g x i x f(Luminance(input))): one scalar for all three channels. Dither adds one noise value to all three channels in sRGB space. | URP `Shaders/PostProcessing/Common.hlsl:169-185, 188-203` |
| S10 | A renderer may name its own PostProcessData (`uberPostPS` is the uber shader); both FrontRooms renderers use URP's default (guid 41439944…). | URP `Runtime/Data/PostProcessData.cs:175`; `PostProcess.cs:68`; `UniversalRendererData.cs:134`; `Assets/Settings/FrontRooms_URP_Renderer.asset:32` |
| S11 | Project assets: both URP assets `m_RequireDepthTexture: 1`, HDR 32-bit (B10G11R11, no alpha), LUT 32, MSAA 4; `FrontRoomsQuality` keeps MSAA 4 at the default anti-aliasing (Mac, iPhone at 100 %), 1 under STP and Low Power; desktop renderer SSAO Depth Normals as a prepass; handheld renderer SSAO Depth, After Opaque; handheld depth D32 without stencil (H15). Tile-only mode (`m_TileOnlyMode`) forbids the final blit and sampled intermediates: unusable here. | `Assets/Settings/FrontRooms_URP*.asset`; `FrontRoomsQuality.cs:452-476`; URP `UniversalRendererData.cs:157` |

## 3. What the prototype costs, per platform

### 3.1 Passes, sizes, depth

| | Mac (reference) | iPad Pro 11" QUALITY | iPhone 16/17 Pro QUALITY | Low Power Mode (any handheld) |
|---|---|---|---|---|
| frame | 100 %, MSAA 4x, window size (1920x1080 in this line's measurements; 3456x2234 on a 16" MacBook Pro panel) | 90 % = 2178x1501 + STP → 2420x1668, 1x | 100 % = 2622x1206, MSAA 4x | 2.0 Mpx + FSR 1, 1x, 30 fps |
| post and the warning passes | output size, after-post chain at 4x | output size, 1x | output size, after-post chain at 4x | render size, before FSR; grain after the snow |
| passes added (grey; + snow while live) | copy, grey, final blit; + copy, snow | same | same | copy, grey; + copy, snow (FSR's pass already writes the screen) |
| depth texture | SSAO's prepass | R32F copy after the skybox | copy after the skybox (MSAA resolved) | copy after the skybox |
| new depth or copy forced | no | no | no | no |
| when | grey: every frame, every game-type camera on the main and handheld renderers (the warm-pass twin included); snow: game camera, while live | same | same | same |

### 3.2 Traffic and time (ESTIMATE)

Bytes a pixel after uber, against today's 4 (uber writes the screen): prototype grey +28 at 1x and +52 at 4x (§2 S2-S3: uber stores all
four samples, the copy, the draw's load, the final blit); the snow +16-20 at 1x and +40 at 4x; O2 +12 (grey, any path; with the snow
+12 at 1x, +20 at 4x); O3 +4 (the depth read). Depth counted at its own size. Over DRAM bandwidth (A18 Pro ~60 GB/s as in 50 §2.4; M4
~120 GB/s; M3 Max ~400 GB/s), uncompressed: an upper bound. Shader work comes on top: about 0.1-0.3 ms an effect on handhelds, under
0.1 ms on the Mac, and the 4x copy shades every sample (instruction counts; no GPU timer in a batch Editor on this Mac).

| platform | grey, as prototyped | grey + snow, as prototyped | O2 grey | O2 grey + snow | O3 grey |
|---|---|---|---|---|---|
| Mac 1920x1080, 4x | 108 MB, 0.27 ms | 191 MB, 0.48 ms | 25 MB, 0.06 ms | 41 MB, 0.10 ms | 8 MB, 0.02 ms |
| Mac 3456x2234, 4x | 401 MB, 1.00 ms | 710 MB, 1.78 ms | 93 MB, 0.23 ms | 154 MB, 0.39 ms | 31 MB, 0.08 ms |
| iPad Pro 11", STP 90 %, 1x | 110 MB, 0.92 ms | 183 MB, 1.52 ms | 45 MB, 0.38 ms | 45 MB, 0.38 ms | 13 MB, 0.11 ms |
| iPad Pro 13", STP 75 %, 1x | 149 MB, 1.24 ms | 251 MB, 2.09 ms | 58 MB, 0.49 ms | 58 MB, 0.49 ms | 13 MB, 0.11 ms |
| iPhone 16 Pro, 100 %, 4x | 164 MB, 2.74 ms | 291 MB, 4.85 ms | 38 MB, 0.63 ms | 63 MB, 1.05 ms | 13 MB, 0.21 ms |
| Low Power, FSR, 1x | 40 MB, 0.67 ms | 76 MB, 1.27 ms | 8 MB, 0.13 ms | 24 MB, 0.40 ms | 8 MB, 0.13 ms |

Memory while the prototype runs: about 40 bytes a pixel of MSAA and resolve targets on the 4x paths (about 126 MB on the iPhone, about
236 MB at a 5.9 Mpx Mac window), about 8-12 on 1x paths. Against the handheld frame (50 §1: the iPad's play frame is just over 33 ms; the
iPhone is likely over budget at 60), the grey alone is several percent of every frame of a run, and the full stack more in the moments
that matter most (the chase).

### 3.3 Normal reconstruction, cell reads, CPU

- **Normal**: ddx/ddy of the rebuilt position, a few instructions. Wrong on 1-pixel silhouettes (2 x 2 quads across a depth edge). After
  STP the render-size depth is point-sampled at the output size, so about 1 column and row in 10 at 90 % (1 in 4 at 75 %) repeats a depth
  texel and gets an iso-depth "normal": the push off the surface goes the wrong way there. It shows only where neighbouring cells differ.
  A sturdier reconstruction (the nearer neighbour on each axis, 2-4 more depth reads) would change those pixels: a look-QA item for the
  owners, not a saving.
- **Lens**: URP's DistortUV re-implemented, ~20-30 instructions, exact for a centred, unit-axis distortion (the film look's); inside uber
  the distorted uv already exists. Chromatic aberration's three taps take one grey amount, from the centre tap, in every route below.
- **Cells**: one LOAD plus up to four for open edges, from a 16 KB texture that stays in cache: negligible. (Surface's CueInk takes its cell
  0.5 m along the face normal, the grey 0.35 m, or 0.15 m in r8's D styles, along the depth normal; both land in the room a wall faces.)
- **CPU (prototype, UNMEASURED)**: every LateUpdate loops over every fixture (1,597 on the zones test floor) through reflection and a
  non-generic `IDictionary`, boxing each entry: about 3.2k heap objects, roughly 100 KB of garbage a frame, probably the warning's largest
  main-thread cost on handhelds through the GC. `ZdTick` rebuilds all 63 x 63 = 3,969 cells and uploads 16 KB every frame (also with the
  Relay away), and every 0.5 s re-reads every cell's open edges (thousands of map queries in one frame, the same frame that builds lens
  units). The zones' arrow override and the cue driver both write `_FR_WayCells`: two uploads a frame where both hold a cell. Own lens
  units (Q2/Q4, L11 squares) get a MaterialPropertyBlock every frame, changed or not; on handhelds that keeps them off the SRP Batcher path
  H5 opened for lenses (50 §2.3: the slow path was 92-95 % of ApplyShader time); the desktop keeps blocks on every lens anyway
  (`FrontRoomsUserValue.Enabled` is false there). Every look start and stop rebuilds the renderers (S7).

### 3.4 An arrow mask in post (what it would need; r7 makes it unnecessary)

To know in post whether a pixel is arrow ink, a pass would need the world position (from depth), the face normal (from depth derivatives,
wrong on silhouettes), the cell (0.5 m along the face normal, as CueInk), the cell's cue texel (message, direction, states, cross-fade),
the print UV (PlanarFrame metres over `_TileSize`, the material's `_PrintTex_ST`, the roll strips, the hung sheet's shift: per-material
values post does not have), the slice and its mip from UV derivatives at the render size, and the screen position undone through lens
distortion and three chromatic-aberration taps. That is +3-6 texture reads and +50-100 instructions a pixel plus a per-material table, still
off by a pixel at edges, through STP and through bloom. r7 avoids all of it: the value is in the slice, and Surface already taps both cue
arrays for every message pixel and keeps one (`FrontRoomsSurface.shader:2749-2756`), so binding the bold sheet costs no extra tap.

### 3.5 First-use pipeline states and loads

A pipeline state is the shader variant plus the whole native render pass it runs in (every attachment's format, sample count, load and
store action, subpass). Only `OSX_Metal.graphicsstate` ships (no IOS_Metal yet, H3), so the iPhone and the iPad warm none from a collection.
The first warning frame on the Mac builds four it has never used: uber on {B10G11R11 x4, B10G11R11 x4} subpass 0, the CopyMS copy, the grey
pass on a loaded 4x target, and URP's final blit on the drawable; the snow's onset adds three more. The iPhone needs the same set at 4x,
the iPad at 1x. ESTIMATE tens to hundreds of ms of stall at the first approach of a run, the moment that matters most (50 §1.1: the
3,017 ms STALL X1 came 2-5 s before the arrows turned for the Relay). On top: each onset after more than 10 quiet frames allocates its
targets again (S8), and r7's sheet is loaded synchronously at look start (`Resources.Load`: 10.7 MiB ASTC 4x4 at 1024 px on iOS, 42.7 MiB
BC5 at 2048 px on the Mac) and never unloaded.

## 4. Options that keep the picture

**O1 · Only for the game camera, only while something is grey, without a renderer rebuild.**
- What: the grey pass enqueued from `beginCameraRendering` (or a feature authored in the renderer asset with a camera and grey check in
  `AddRenderPasses`, as the snow feature does) for the game camera only, and only while some cell in `_ZD_Cells` has a loss above zero (the
  CPU writes that texture, so it knows). Never features added or removed at run time with `SetDirty` (S7): built that way, O1 would rebuild
  the renderers at every grey on and off, as the monster arrives.
- Same picture: yes. Off, uber writes the screen exactly as main does today; on, as the prototype; the switch moves pixels by at most 1-2 of
  255 (one B10G11R11 rounding). Proof: pixel diff of frames with nothing grey, prototype on vs off; an A|B film across the onset.
- Saves: the whole grey cost while nothing is grey (most of a run) and on every other camera (screens' back feed, the warm-pass twin, the
  exit cut): per frame iPhone 164 MB (2.7 ms upper bound), iPad 110 MB (0.9 ms), Mac 108-401 MB; plus the rebuilds at look start and stop.
  Touches: whoever lands the grey pass (游戏视觉's renderer code; the renderer assets only if authored there). Risks: none for variants; the
  onset needs O4. **Recommended, first.**

**O2 · The grey once per pixel, the snow after it, single-sample, no copies, the last pass writing the screen.**
- What, by the rules the source sets (S2, S3, S6, S8): never bind uber's output as a render target with `Write` (sample it, or read it as a
  framebuffer-fetch input); give every new texture `msaaSamples = 1` explicitly (never the camera colour's descriptor); write the screen
  with `WriteAll` and the scale-bias flip; keep project targets as RTHandles made once and imported each frame. Shape: the grey reads uber's
  output once, with the depth and `_ZD_Cells`. Grey alone: it writes the screen (`SwitchActiveTexturesToBackbuffer`) wherever URP's own
  predicate says no final post pass follows (S4: test the predicate, not "STP on"); on the FSR path it writes a 1x texture swapped in as
  the camera colour for FSR. Grey + snow: the grey writes a 1x texture and the snow samples it at its taps and writes the screen. On 1x paths
  (iPads under STP, Low Power) the grey can be a framebuffer-fetch subpass merged into uber's native pass, so uber's output never leaves the
  tile (Core `RenderGraphUtilsBlit.cs` AddCopyPass works the same way). Not the grey at every snow tap inside one shader: that is 4-6x the
  depth work, and the tear's per-row shift enters the ddx/ddy normal, so it would not be the same picture.
- Same picture: yes, by construction: the same math in the same order (grey, then snow reading the greyed image), one B10G11R11 rounding
  less (at most 1 of 255). The 4x targets held identical samples (every pass after uber is a full-screen triangle), so dropping to 1x changes
  no value. Proof: pixel diff of A|B frames (0 expected outside rounding), the flash checks identical, and the Render Graph Viewer's
  load/store list before and after on a device build.
- Saves while it shows: iPhone 291 → 63 MB (4.85 → 1.05 ms upper bound), grey alone 164 → 38 MB; iPad Pro 11" 183 → 45 MB (1.5 → 0.38 ms);
  Mac at 3456x2234 710 → 154 MB; memory on the iPhone ~126 MB → one 1x target (12.6 MB; uber's own 4x target stays allocated on the 4x
  paths, resolve-only, unless O3b/O3). New pipeline states at the onset: two instead of four (seven with the snow).
- Touches: 游戏视觉 (the pass and its shader; Scripts/Rendering, Resources/Rendering); each driver keeps writing its own uniforms (the zone
  code's lander; 雪花效果). Works for every r8 style, D3's neighbour tap included. Risks: mirroring URP's final-post predicate, capture
  actions, HDR output and the sRGB encode before writing the screen, re-checked at each URP upgrade; the safe fallback is "1x texture +
  URP's final blit" (+8 bytes a pixel). No Surface change, no new variant (uniform branches).
  **Recommended, second, once the snow look is picked and both have landed.**

**O3b · The grey in place on the screen, through framebuffer fetch (grey-alone frames; to test).**
- What: the grey enqueued at AfterRendering, which URP does not count as after-post (S1): uber keeps writing the screen with `WriteAll`; the
  grey pass binds the screen as `ReadWrite`, merges into uber's native pass and reads its own pixel through the legacy `inout half4 :
  SV_Target` framebuffer fetch. No intermediate, no 4x target, no copy, no final blit: the extra is the depth read (+4 bytes a pixel; on the
  iPhone 164 → 13 MB and ~126 MB less memory than the prototype).
- Same picture: conditional. It reads the 8-bit sRGB screen value (after uber's grain and dither) instead of the B10G11R11 intermediate, so
  pixels may differ by 1 of 255; prove by pixel diff. Not on the FSR path (AfterRendering comes after FSR, RCAS and grain), not for D3 (a
  neighbour read), and only if Unity's Metal HLSL path compiles that fetch (`UNITY_FRAMEBUFFER_FETCH_AVAILABLE`; the sources do not show it
  for macOS). Touches: 游戏视觉. **A short clone test in phase 2, only if O1 + O2 leave the device over budget; preferred over O3, since it
  forks nothing.**

**O3 · The grey inside URP's uber pass (a project PostProcessData).**
- What: a project copy of URP's PostProcessData whose `uberPostPS` is a renamed copy of UberPost.shader with the grey at the end of its
  colour chain, after grain and dither (the prototype greys the dithered output), behind a uniform branch (S10). Uber already has the
  distorted uv and keeps writing the screen; nothing runs after post while only the grey shows. The snow's tap-free colour stage can run
  there too; with taps it follows as O2's pass, replacing the final blit.
- Same picture: yes for D0, D1, D2, D4 (grain is one scalar for the three channels and a luminance-keeping grey commutes with it, S9; one
  B10G11R11 rounding less); not for D3, which reads a neighbour's post-uber colour. Proof: pixel diff.
- Saves: grey-alone frames cost one depth read (iPhone 13 MB, 0.2 ms upper bound; iPad 0.1 ms) and no new pipeline state at the onset.
- Touches: 游戏视觉 (the shader copy), 设置菜单与画质预设 (the two renderer assets' Post-processing Data field). Risks: a fork of a URP shader:
  every URP upgrade must re-copy UberPost and re-apply the change (as the embedded universal-config must be re-embedded); every uber pipeline
  becomes a new shader, so the OSX_Metal trace is redone and the first IOS_Metal trace must include it. **Last resort.**

**O4 · No first-use stall at the first warning.**
- What: the warning's pipeline states (§3.5, for the route that lands) enter the platform collections: OSX_Metal re-traced with one Relay
  approach under the warning, and the first IOS_Metal trace (H3) walking into one approach with the warning on and off (the recorded state
  includes the render pass, so both must be seen). Project targets made once and imported (no re-allocation at each onset, S8). The bold
  sheet (or whatever lands for the arrows) loaded with the run's other cue arrays, asynchronously at run start as
  `FrontRoomsCueInk.BindForged` does, and released with them.
- Same picture: yes. Proof: a development build with cache-miss tracing on reports no pipeline built at the onsets. Saves: the stall at the
  first approach (§3.5) and a 10.7-42.7 MiB synchronous load. Touches: 着色器预加载 `shader_prewarm` (its collections, under its lease),
  游戏视觉 (CueInk binding). **Recommended, with the landing.**

**O5 · No per-frame garbage or bulk CPU work.**
- What: the landed tick reads the fixtures through typed fields (no reflection, no boxing: about 100 KB of garbage a frame gone); lamp units
  ticked only while they are in the rings or not yet back at rest (held ring 0, base level 1, grey 0: a unit keeps changing for seconds after
  it leaves, so "rings only" would freeze lamps halfway back); `_ZD_Cells` kept between frames, texels written where a loss changed, open
  edges recomputed when `FrontRoomsMapWorld.PassageRevision` changes, uploaded only when dirty; the arrow override encoded by the cue driver
  itself (one writer, one upload); lens blocks written only on change, and on handhelds the lens units through the Renderer Shader User Value
  path (H5) instead.
- Same picture: bit for bit, except the user value's quantisation of the lens factor (H5's 0.04-1.0), checked by pixel diff on lenses.
- Saves: UNMEASURED; ESTIMATE about 0.2-0.6 ms a frame plus a 0.5-2 ms burst twice a second on handheld main threads, and the GC slices the
  garbage triggers; more with Q2/Q4 layouts. Touches: the zone code's lander (lighting_zones is not a registered line; typed fixture access
  and PassageRevision are 关卡设计's `FrontRoomsMapWorld.cs`; the arrow override is `FrontRoomsWayCueDriver.cs`, the map line's; lenses are
  游戏视觉's kit). **Recommended, at or right after the landing.**

**O6 · Two unused slices out of the cue sheets (memory).**
- What: under message 2 CueInk reads only slices 0-2 and 4-6; F4 and F8 are copies kept for the importer's 4-column sheet. A 7 x 1 sheet
  without the last copy needs no shader edit (-12.5 %); a 6-slice sheet with CueInk's -u offset changed from 3 to 2 saves 25 %.
- Same picture: yes (the same slices, mips per slice, compression per block). Keep the sheet's own mip path: in the clone the bold sheet
  gets Unity's box mips, not the cue's print mips; moving it under `Resources/Print` would change distant arrows.
- Saves: per array 10.7 → 9.3 or 8.0 MiB on iOS, 42.7 → 37.3 or 32.0 MiB on the Mac; again for the forged array on floors B2 and deeper,
  where cue + forged + bold would otherwise hold 42.7 MiB on handhelds and 171 MiB on the Mac. Touches: each sheet's builder and import
  settings (the bold sheet's lander; the forged sheet's `Tools/print/ink/art_from_graphic/cue_states/cue_forged.py`, whose owner rule 3
  names), the CueInk constant for the 6-slice form.

**O7 · One array tap per arrow pixel, and a message of the bold set's own (with the Surface edit the bold channel needs).**
- What: CueInk samples both cue arrays for every pixel of a message cell and keeps one ("no new branch for the compiler"). A branch on the
  per-cell message (uniform across a 3 m cell) samples only the array it selects: one anisotropic array tap instead of two (two instead of
  four during the 0.35 s fades), on every wall of the near ring while the warning runs, and on all cue walls at any time. The same edit lets
  the bold set take its own message (3) and slot without a third tap and without replacing the forged sets (§6 C5).
- Same picture: bit for bit for the plain cue; at most 1 float ulp on forged and bold cells. Proof: pixel diff.
- Saves: GPU bandwidth and texture work on message walls; moderate on handhelds while the player is in the near ring, small on the Mac.
  Touches: FrontRooms/Surface (游戏视觉; a 25 min cold compile, no new variant), `FrontRoomsCueInk` (a bind for the bold set), the message
  encoding (the cue driver or the zones code). **Recommended only together with the Surface edit the landed bold channel needs.**

## 5. Options that change the picture (out; look questions for Red only if wanted)

- **X1 · The grey written by FrontRooms/Surface.** It knows the world position and the cell exactly, and walls would block for free, but its
  output then goes through bloom, the LUT (white balance temp 9 / tint -7, split toning, lift, saturation -8, ACES) and grain: the grey comes
  out warm-tinted, not black and white, and glass, haze, dust, lens halos, the Relay and every other shader keep their colour. A different
  look, not an optimisation (and a Surface edit: 25 min cold compile).
- **X2 · An ink mark from Surface (stencil, alpha, rendering-layer bit).** Not needed after r7, and costly: B10G11R11 has no alpha (RGBA16F
  would double every colour transfer); handhelds have had no stencil since H15, and after STP the post is at the output size while a stencil
  stays at the render size; the rendering-layers target is a URP keyword (Surface's variants double) and a second render target for every
  opaque draw.
- **X3 · The passes before post or before STP.** Cheaper under STP (19 % fewer pixels at 90 %, 44 % at 75 %), but the grade would re-tint the
  grey and STP's history would smear the snow (a new field 30 times a second is what it rejects as flicker).
- **X4 · ZoneLook or the LUT for the per-cell grey.** ZoneLook writes one set of values per render context by the camera's position (ambient,
  fog, height fog; its grade is a Volume); a LUT cannot vary by screen position. Neither can grey by cell.
- **X5 · The grey amount at half resolution.** Smooth inside rooms but stepped at walls: half resolution bleeds grey across wall silhouettes.

## 6. Found while mapping (correctness and facts; for the owners at landing)

- **C1 · Under STP the grey reads the depth at the wrong place.** `ZonesDesat.shader` takes its uv as
  `input.positionCS.xy / _ScaledScreenParams.xy`. After STP the pass draws at the output size while `_ScaledScreenParams` keeps the render
  size (S5), so the uv runs to 1/0.9 = 1.11: the grey lands about 5.6 % of the screen off at the centre and 11 % at the far edges, and the
  last tenth of the screen reads the edge's depth (at 75 %: 1.33, 33 %). r8's D3 offset (3 px over `_ScaledScreenParams.x`) has the same
  scale error. Affected: iPad Pro 11", iPad 11"/Air and iPhone Pro Max at QUALITY (90 %), iPad Pro 13" and the Duo's inner screen (75 %), any
  AUTO step below 100 % with SHARP. Not affected: desktop (no STP), iPhone 16/17 Pro at QUALITY (100 %), the FSR path (the pass runs before
  the upscale, at the render size). Fix: `input.texcoord`, the blit uv (and `_ScreenSize` or the blit texture's size for pixel offsets).
  INFERENCE from the source; not run on a device. The visual chats' films are desktop films, so they cannot show it.
- **C2 · The grey runs for every game-type camera** on the main and handheld renderers (FullScreenPassRendererFeature skips only Preview and
  Reflection cameras): the screens' back feed (`FrontRoomsBackFeed`), the warm pass's twin (`FrontRoomsWarmPass.Twin`) and the exit unlock
  cut (`FrontRoomsExitUnlockCut`) are greyed by the cells they look at and pay for it. O1 fixes it.
- **C3 · The FSR path draws the stack in another order:** both passes run before FSR's upscale and before the grain, so the snow's cells and
  stripes are resampled and sharpened by EASU and RCAS, its "whole output pixel" rows are no longer whole pixels (a photosafety limit,
  40_snow_tv.md §5), and grain lands on the snow instead of under it. A look check for the owners on Low Power Mode, whose picture already
  has no bloom, AO, shadows or air.
- **C4 · 40_snow_tv.md §7's cost note** ("about six full-screen transfers", 1.5-2.3 ms on an A18 Pro, "about 0.6 of that at render scale
  0.75") counts single-sample transfers and holds for the scale only on the FSR path: on the Mac and the iPhone the forced intermediate and
  the copy are 4x (S2, S3), and under STP everything after post runs at the output size whatever the render scale.
- **C5 · r7 rides the forged channel:** on a floor with real forged sets (C29, B2 and deeper) both would draw bold, and `BoldRelease`
  restores a forged array it captured before the asynchronous forged load had finished. The landed version needs a channel of its own (O7).
- **C6 · 40_snow_tv.md §7's plan to move the snow's colour stage into a URP Volume is not its prototype's picture:** the LUT applies its
  channel mixer before the coloured split toning and lift, uber applies the warm vignette colour before the LUT, and URP's contrast works
  in ACEScc, while the prototype greys after all of that. A look change for its owners and Red, not a free saving; O2 or O3 keep the
  prototype's order.
- **C7 · Seen in passing, not this look:** the Mac's screen probably carries 4x MSAA every frame (URP asks `Screen.SetMSAASamples` for the
  asset's 4; H8's fix is iOS-only), storing and resolving four samples a pixel every frame although every full-screen pass makes them equal.
  To check on a Mac player (`Screen.currentBackbufferMSAASamples`) by the main tech_art line; the overlay UI's edges would lose screen MSAA,
  as on iOS (H8), so it is Red's call.

## 7. Phase 2 (only after the landing and Red's word in this chat)

1. Build O1 + O2 + O4 + O5 as one package from the landed main, in a free workstation (`fr ws list`; ask before taking one; never mkclone),
   with O6 and O7 inside whatever Surface edit the landed bold channel brings. O3b only if step 3 asks for it, O3 after that.
2. Prove the picture: A|B films on the same route, seed and camera (the ladder and the fork), with the game's sound (`fr test --audio-film`,
   audio stream checked with ffprobe); a pixel diff (max, share above 2 of 255, a heat map); the tile flash check and
   `snow_tv/pixel_flash.py`; for C1, frames in the Editor's iPad profile (STP 90 %); the Render Graph Viewer's load/store list.
3. Measure once: the device walk (FR Perf build) reads H1's GPU ms with the warning on and off, on the iPad and the iPhone, and a development
   build's cache-miss trace across the first onset; the Mac only as the reference.
4. Land through 游戏视觉 (and 设置菜单 / shader_prewarm / 关卡设计 where touched) with Red's 「批准落地」 in this chat; tell each owner before
   and after.

## Sources (read 2026-12-19)

- Prototypes: `W/lighting_zones/{README.md, ZonesDesat.shader (16:08 and r8 16:37), ZonesTvSnow.shader, FrontRoomsZoneLookProto.cs (1-60,
  300-380, 717-800, 1045-1410), cue_bold/build_cue_bold.py, cue_bold/ZonesCueBold.png.meta}`; `W/structures_assets/snow_tv/
  {FrontRoomsSnowTvProto.shader, FrontRoomsSnowTvFeature.cs, FrontRoomsSnowTvProto.cs (header)}`.
- Main: `Assets/Resources/Rendering/FrontRoomsSurface.shader` (cue block 2508-2547, CueInk 2720-2795, Frag 3540), `Assets/Scripts/Rendering/
  {FrontRoomsCueInk.cs, FrontRoomsPostStack.cs, FrontRoomsLook.cs, ZoneLook/FrontRoomsZoneLook.cs}`, `Assets/Scripts/FrontRoomsQuality.cs`
  (452-476), `Assets/Settings/FrontRooms_URP{,_Handheld}{,_Renderer}.asset`, `Assets/Resources/Rendering/FrontRoomsPost.asset`,
  `Assets/Resources/ShaderPrewarm/OSX_Metal.graphicsstate` (the sweep's reading).
- URP 17.6 (`Runtime/`): `UniversalRendererRenderGraph.cs` 1375-1500, `ScriptableRenderer.cs` 285-312, `ScriptableRendererData.cs` 59-66,
  `Passes/PostProcess/{UberPostProcessPass.cs 110-210, UpscalerPostProcessPass.cs 205-275, StpPostProcessPass.cs 60-100,
  FinalPostProcessPass.cs}`, `RendererFeatures/FullScreenPassRendererFeature.cs` 97-255, `FrameData/UniversalResourceData.cs`,
  `Data/PostProcessData.cs`, `PostProcess.cs`, `UniversalRendererData.cs`, `Shaders/PostProcessing/Common.hlsl` 169-203. Core RP: `RenderGraph/
  RenderGraph.cs` 714-722, `RenderGraph/RenderGraphUtilsBlit.cs` 414-424, `RenderGraph/Compiler/NativePassCompiler.cs`,
  `RenderGraph/RenderGraphResourcePool.cs`.
- This line's earlier notes: `50_handheld.md` (§1, §2), `14_post_upscale_tiers.md` (§1), `research/shader_prewarm/10_spec.md`;
  游戏视觉's `research/lamp_warn/40_snow_tv.md` (§5, §7).
