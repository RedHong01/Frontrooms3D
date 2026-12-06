# Lamp glare (眩光): the eye's veil when the player looks straight at a light

| | |
|---|---|
| Line | Lighting (ledger key `lighting`, job `glare_build`, workflow wf_32e9a090-19c), account B, session local_c4ae4aef-4c2b-4a66-8801-c49ddf072c7c |
| Stage | Build spec. Research and design came from workflow wf_ce42d75c-fa1 (5 research lines, a design, 3 refuters), record `~/FrontRoomsVisualWork/lighting/glare/research_result.json`. Staged code goes to `~/FrontRoomsVisualWork/apply/lighting_glare/`. Nothing is in main; no Unity run. The code review's fixes (evening of 2026-12-05) are folded in: §3.3, §3.5, §3.6, §3.8, §3.9, §7 |
| Date | 2026-12-05 |
| Filed as | `Frontrooms3D/Documentation/research/light_design/40_glare.md`, Lighting's own doc (`progress.py docs find` 18:4x: no lamp-glare doc exists) |
| Binding inputs | Red's words (§0); the refuters' 16 corrections (C1-C16), folded into §3 and overriding design A where they differ; 游戏视觉's review of 18:2x; the code review of the staged package (same evening) |
| Marks | [EST] estimate, method named. [REPLICA] computed with the replica of URP 17.6's grade and ACES (`W/lighting/glare/glare_review/urp_post.py`) on the measured Level 0 ceiling (8-bit 112 / 91 / 63 = 0.19 / 0.13 / 0.06 linear); script and output `W/lighting/glare/glare_spec/`. "Levels" = 8-bit red after the film look. `file:line` = main on 2026-12-05 |

## 0. Red's words

- 2026-12-05 16:11:15, Lighting's chat (queued_command, origin human; transcript 0d9a19f3): "同时我希望如果玩家直接正对着光源看的话会有那种眩光，也希望你能够县调研看一下这种眩光都是怎么做的，然后给它添加在我的游戏里" (县 is his typo for 先, kept verbatim).
- 2026-12-05 18:10:46, the same chat (queued_command, origin human): "我希望你整套都以默认高动态范围去做，然后玩家设置更改成非hdr了再变成低动态范围"
- 2026-12-05 18:2x, the same chat: "你可以直接开始做研究好的眩光部分"
- Earlier decisions this design keeps: 2026-10-31 "选择L03但是我希望灯罩亮度可以是1.8" (VISUAL_STANDARD.md:23); 2026-11-10 15:49:04 "保持现在亮度" and 2026-11-11 12:54:32 "保持现在（推荐）" (lens and exposure stay); 2026-12-04 "看起来雾有点太重了", then "第 3 档 · 一半" (haze at half, 30_air.md:152, :189); 2026-12-05 16:24:52 "按建议压暗" (glints: MoteCeiling 0.4, knee 0.2).
- Reading: glare when the player faces a lamp; research first (done, §1-§2), then build with the recommendations as defaults (§3-§4). Everything is HDR by default (the game already is: FrontRoomsSettingsMenu.cs:364, HDR RENDER DefaultIndex 1); LDR exists only as the player's HDR RENDER off case (FrontRooms3DGame.cs:3746).

## 1. What glare is

- **Eye, not camera.** Disability (veiling) glare is light scattered inside the eye. CIE 146:2002 models it as a glare spread function, L_veil = E_glare × Ψ(θ), Ψ(θ) = 10/θ³ + (5/θ² + 0.1p/θ)(1 + (A/62.5)⁴) + 0.0025p sr⁻¹, θ in degrees from 0.1° to 100°, A age, p pigmentation [1, 2, 3]. For an extended lens the veil is the lens image convolved with Ψ. It is a power law (local slope −2.7 at 1°, −2.0 at 10°), not a Gaussian, with no rings; for a young eye 10 % of the source's light lands beyond 0.5°, 7.7 % beyond 1°, 4.5 % beyond 5°. It roughly doubles by age 65, pupil size moves it by at most 0.2 log units [4, 5], and it takes the source's own colour [6].
- **Our troffer** [CALC, physiology line]. The 0.51 × 1.12 m lens hangs 1.23 m above a 1.62 m eye. Overhead it spans about 22 × 48° (0.34 sr); 3 m ahead 0.022 sr; 5 m down a corridor 0.005 sr; 10 m 0.0007 sr. At the 76° vertical FOV (FrontRooms3DGame.cs:521) the screen centre has about 12 px per degree at 1080p. For a real lens (lens:surround 80, young eye; design.py) the honest veil ÷ surround is 1.47 / 0.98 / 0.53 / 0.31 / 0.17 / 0.12 at +1 / 2 / 5 / 10 / 20 / 30° beyond the edge under the lamp at pitch 75°; 0.91 / 0.47 / 0.16 / 0.06 at +1 / 2 / 5 / 10° for a lamp 3 m ahead, centred; 0.54 / 0.21 / 0.05 / 0.014 at 6 m. Contrast falls as C × Lb / (Lb + Lveil): grid lines or a figure within 1-2° of a lens at 5 m lose 25-40 %. Discomfort glare is felt from about 5 m and strongly from 3 m (UGR about 22 at 5 m and 28 at 3 m for a 4,000 cd/m² lens on a 30-50 cd/m² surround) [13].
- **Our game lens is not a real lens.** L03's drive is 1.8 gamma (about 3.6-4.1 linear) and its lens map mean is 0.45 of the drive (LW3, 10_research.md); the lens is 4-9× the floor where a real troffer is 35-130×. In HDR its mean (1.6-2.3 linear) reads about 226-235 levels [REPLICA]. The 205-213 "cream panel" of earlier stills came from the 8-bit capture harness (FrontRoomsAirCapture.cs:2114 ARGB32; URP gives the intermediate the target's format, UniversalRenderPipelineCore.cs:1537, 1595-1604).
- **Why no starbursts or flares.** The eye's ciliary corona (needles a few arcminutes wide) and lenticular halo (a 2.5-3.8° ring) [8] average into the smooth veil once the source is wider than about 0.1-0.3° and longer than about 1°; even at 10 m our lens is at least 0.4° wide and 3.6° long. Diffraction spikes belong to intense point sources and depend on the background [11]. Camera effects are camera-only and invisible from a troffer in a lit room: veiling glare about 1 % (VGI 0.3-0.6 %) [15], multicoated ghosts about 0.01 cd/m² against 25-50 cd/m² walls, CCD smear at most 0.2 %, and ghosts collapse onto a centred source. In first person, lens flare reads as a camera [17]; the A24 Backrooms film kept clean optics outside its found footage [16].
- **Payoff.** Rendered glare makes a source look 20-35 % brighter, and a smooth kernel works as well as the eye's PSF, while ring-like halos cut the gain [10]. That is how the clipped lens reads brighter without touching L03 1.8. A good veil even narrows the player's real pupil [12].

## 2. How games and engines do it; URP 17.6; why A

- **Bloom is view-independent.** CoD AW's mip pyramid [19], URP's Gaussian, Dual and Kawase filters, Unreal's sum of Gaussians and its FFT convolution bloom (cinematics, high-end) [23] all bloom a lamp the same at the screen edge as at the centre. URP's coarsest bloom texel is 64 output pixels, 3.7-6.4° depending on the device, so bloom cannot reach the 10-30° veil; today's bloom (1.05 / 0.55 / 0.72, FrontRoomsPost.asset:41-80) already gives part of the 0.25-8° rim [26].
- **Glare that answers gaze is per light.** Source's sun glow ramps from 0 at 40° off axis to full on axis, times occlusion queries [20]; INSIDE places flare sprites whose visibility comes from depth samples and treats wide glare as atmospheric scattering [21]; HPL halos and Doom 3's deform flare [22] follow lamp facing. Auto exposure (Unreal, HDRP) reacts to gaze but dims the whole frame; URP has fixed exposure only [25].
- **URP 17.6 options** (package source [28]): Bloom Lens Dirt, a centre-weighted gain on bloom (not per lamp, short reach, nearly gone in SDR, whitens the lens, and against what we told Red, "不加强泛光"); Lens Flare (SRP), screen-aligned sprites per light with a square screen curve, blind to light.intensity, 128 occlusion slots, and the open UUM-136070 one-frame full-screen flash on iPhone, Android and macOS [24]; Screen Space Lens Flare, camera ghosts and streaks whose ghosts vanish at the screen centre (vignetteEffect 1), plus a Bloom-intensity alias (PostProcess.cs:184-185); the legacy Lens Flare and Halo, Built-in only; a Full Screen Pass, with no access to the bloom pyramid. What remains is a custom render-graph pass on FrontRoomsAir's pattern.
- **Why A, the eye veil.** Only A's strength depends on how directly the player faces a lamp and on its real projected size and brightness. It is the eye's own model (CIE 146) fitted to our lens. It is lamp-driven, so it works in SDR and at BLOOM LOW and ignores reflections, glass, screens and glints. It keeps L03 1.8, exposure and bloom; it stays an eye view; its files are Lighting's; it runs the same on desktop, iPhone, iPad and WebGL2 with no compute. B (camera flare) reads as a camera and is weakest when the lamp is centred; C (bloom dirt) is not lamp-specific.

## 3. The design

Design A with C1-C16 folded in. Poses used below: S1 under a lamp at pitch 75° (the look limit, FrontRooms3DGame.cs:2561); S1b a lamp 1.5 m ahead, centred; S2 the walk-up film pose, P1 in the glint spec (stopped under the lens's near end, pitch 40°, far edge 7.8° above the view centre); S2+ the same at pitch 55°; S4c a lamp 6 m ahead, centred; S4 a corridor at level gaze; D1 a lone lit lamp among dead ones.

### 3.1 What one frame computes

```
per lamp i, per veil texel ray d (angles in degrees):
  (u, v)  azimuthal-equidistant coordinates of d round the mean direction c_i of the lens's 4 corners (u across, v along it)
  edges   uL, uR at the pixel's v and vB, vT at its u, lerped between the projected corners, each pulled toward its middle
          by s_k^2 / (s_k^2 + half span^2) and bowed by its fitted parabola                trapezoid-aware edges, per octave
  K_i(d) = sum_k g_k f_k [Phi((u-uL)/s_k) - Phi((u-uR)/s_k)] [Phi((v-vB)/s_k) - Phi((v-vT)/s_k)]
  V_i(d) = G * L_i * a_i * w_i * fade_i * slot_i * look * vis_i * K_i(d) * colour_i      a_i: 1 for L03, else opening share
V = sum_i V_i                     RGB; the caps act on its luminance and scale the colour
V = C tanh(V / C),  C = 0.75 (B + 0.05)        B: local base luminance from a 1/16 copy of the frame, lens taps left out
V = vmax tanh(V / vmax),  vmax 0.6 (HDR; 0.5 at bloom threshold <= 1.0) or 0.35 (LDR)
frame += V * (1 - 0.9 m)          m = 1 only on lens pixels, computed per pixel at full resolution
```

### 3.2 Kernel

- Octave Gaussians fitted to CIE 146 (age 25, p 0.5): σ_k = 1 / 2 / 4 / 8° (glow) and 16 / 32° (skirt), f_k = 1.9 / 1.2 / 0.95 / 0.95 % and 0.47 / 2.3 % of the lens's light; g_k = 1 for the glow, 0.3 for the skirt (§3.7). The 8-term fit (with σ 0.25 and 0.5°) is within −7 / +17 % of CIE from 0.5° to 40°; σ 0.25° and 0.5° are left to today's bloom.
- Each term is the exact convolution of a uniform rectangle with a Gaussian, so the glow hugs the lens and rounds out beyond about 4°. Against the CIE integral the recipe holds ±10 % at 3 m or more and off the lens, ±20 % under a lamp from +1° to +20°, and runs 25-38 % low at the screen edges under a lamp, where the skirt is turned down anyway.
- Φ by a closed-form approximation (absolute error under 1e-3). A σ level whose peak for a lamp is under 3e-4 linear (a fifth of a level on the darkest lit ceiling) is skipped, so far lamps cost 2-3 levels.

### 3.3 Source luminance and calibration (C2, C14, C16)

- L_i = 10 × the luminance of the lens's current linear emission, read each frame, read-only, from the 'Lens' renderer's MaterialPropertyBlock (`_EmissionColor`, `.linear`), exactly what WriteEmission writes (FrontRoomsMapWorld.cs:4999-5007; the factor is max(0.04, level × held), :4758). Flicker, dimming, death, the per-lamp flash limiter (FlashStep 0.10, FlashDark 0.80, at most 6 transitions in 1 s; :5118-5122) and REDUCE FLASHING reach the veil through the lens, never through the Light or its handheld budget. A lamp is a candidate only while its Light is on (URP's visible lights), so a dead lamp's strike enters as a new slot (§3.9).
- k = 10 lifts the in-game lens:room ratio (4-9) to a real troffer's (35-130). L stays at the drive and the shipped strength is G = 0.2 (G_eff). For L03 at 1.8 with the Troffer_Lens tint ((2.2, 2.1, 1.8) × 1.8 / 2.2; Unity's .linear takes x^2.2 above 1) the lens is 3.30 in linear luminance, so L = 33. For L03, whose map mean is 0.45 of the drive, that is 0.2 / 0.45 ≈ 0.44 of the honest veil, the "about half" Red chose for the haze. Same thing written the other way: L = 10 × drive × kit mean with G ≈ 0.44.
- Calibrated against the real Level 0 ceiling (0.19 linear just under the lens, 0.06 farther out), not the 0.48 the design assumed, which had made its numbers 2.5-8× too small. v1 keeps one G for all three kits. The pendant's 1.4 drive is about 0.58× L03's 1.8 in linear light, and a non-L03 source is also scaled by its luminous opening over its box (§3.5: the pendant 0.30, the wrap 0.94). A per-kit factor is the knob if the pendant or the wrap reads off on the strip. Red sees G 0.1 / 0.2 / 0.4.
- colour_i is the lens's own emission colour pulled 30 % toward its luminance (chroma 0.7), so after ACES the veil keeps the lamp's cream and never reads yellower than the lens; never the bloom tint (1, .93, .78). No rainbow.
- The lens, bloom (threshold 1.05, intensity 0.55, scatter 0.72, tint) and every exposure stay as they are (C16).

### 3.4 Staring weight (C3)

- w_i = smoothstep(12°, 3°, θ_i), θ_i = angle between the view axis and the nearest lens point (0 when the axis passes through the lens): 1 at 3° or less, 0.45 at 7.8° (S2), 0.06 at 10.6°, 0 from 12°. Not Guth's 1/p², whose tail kept 0.24-0.67 on every corridor lamp 6-20° up.
- θ comes from the 4 lens corners on the CPU (axis inside the quad, else the nearest edge point). When some occlusion taps are hidden, the shader takes θ from the nearest visible tap.
- w is eased per lamp (rise τ 0.10 s, fall τ 0.20 s), so a fast sweep cannot strobe a veil; position, shape and occlusion are never smoothed. Easing runs for the game camera only; tool and warm-up renders use the instantaneous w (ToolTime −1), or the ToolCamera's own easing advanced by ToolTime's change (ToolTime ≥ 0, for films).
- At level gaze [REPLICA, G 0.2, with the distance fade]: the lamp 6 m ahead (10.6° up) adds +1.7 levels 0.5° from its lens, the 7 m lamp (9.2°) +4.0, the 8 m lamp +2.7, nothing past 9.5 m. Corridors look as today; lamps 10° or more up stay within +3.

### 3.5 Footprint and lens mask (C4)

- Trapezoid-aware source: the CPU projects the 4 lens corners into azimuthal-equidistant degrees round their mean direction, turned so the long edges run along v, and sends them with one fitted bow per edge pair. The shader lerps the edges at the pixel (the u edges at its v, the v edges at its u, so the maths stays separable), pulls each toward its middle by σ² / (σ² + half span²) as the octave outgrows the lens, and bows it by its parabola, because a straight lens edge is a great circle. One mean rectangle was off beside the lens corners by up to +79 % at S2 and −49 % at S1b (keystone.py). Linear edges alone missed the ±15 % acceptance at S2 by 5 % and ran 20-25 % low under a lamp. Against the sphere integral 0.5-5° outside the lens (`glare_build/port_final.py`): S2 0.96-1.03, S1b 0.93-1.07, S1 0.98-1.01, 3 m 0.96-1.05, 6 m 1.00-1.01. Sheared and diagonal views keep a median of 1.0 with worst spots 14-25 % low (a lamp 2 m right and 2 m ahead: 0.75-1.08). The 3-strip fallback was not needed.
- The low-resolution veil carries no mask. The full-resolution composite decides per pixel. A pixel is lens when its ray passes through the lens opening (the box's lowest face: point-in-quad of the 4 projected corners, 1.5 px soft edge inside the rim) and its scene depth along that ray lies inside the lens box, from 3 cm in front of the opening to 3 cm behind its top, both ends fading over 1.5 cm more. L03's plate sits 19.5 mm above its opening, inside the lit return walls (40_ceiling_lamps.md:63). A 3 cm band round the opening alone lost the plate for every lens point lower than 40.5° (1.5 m ahead at the 2.9 m ceiling), so a lamp ahead took its full veil on the lens, with a hard line across it where the band ran out. Only lens pixels are scaled by 0.1, so no moat forms round the rim, the plate and the lit walls are lens at every view angle, and a wall, door, held item or figure in front of a lens keeps its full veil.
- The source rectangle is the lens's box at its lowest face (fixtures turn only by 0° or 90°). For a kit lens it is the kit's desktop 'Lens' mesh on every tier, read through the lens's transform: L03 0.510 × 1.124 m, with the opening 20.5 mm and the plate 1 mm under the ceiling; the O-C pendant 0.27 × 2.43 m between its side strips, 0.545-0.504 m down. The phone tier (iPhone, iPad, every WebGL player) builds the lens renderer with the kit's phone mesh, whose box takes in the frame and T-bar (L03 0.624 × 1.224 m, down to 22.5 mm) or the body (the pendant, 5.5 cm lower). With that box the veil was 1.3-2.5× desktop's and the frame was masked into a dark ring on 3 of the 4 platforms. Other lenses (the wrap) use the renderer's box. Until O1, a non-L03 source is scaled by its luminous opening over its box (FrontRoomsLampLens.AreaOf: the pendant 0.195 / 0.655 = 0.30, the wrap 0.29 / 0.309 = 0.94). Without it the pendant, which glows from two 40 mm side strips, was about 3× too strong.

### 3.6 Lamp selection and occlusion (C5, C14)

- Candidates: URP's visible spot lights whose parent's name starts with "Fixture ", pointing down (forward.y ≤ −0.99), with a child renderer "Lens" (the air's test, FrontRoomsAir.Lamps.cs:276-317, without its wall-rows gate and without stream rooms' "fluorescent diffuser" lenses). That is the map's "Fixture (x, y)" and the structure kits' "Fixture (L03)" (FrontRoomsStructuresKit.cs:1488, FrontRoomsStructuresHub.cs:88): Level 0 structure rooms, hubs, KitRow / Beyond and SP1's pool grid, the same L03 lamp, the grid at its 0.4 lens level (a faint veil). Dropping them would make the same lamp glare in a map cell and not in a structure room. Cached per Light, dropped when the Light is destroyed. Kept only with the eye below the lens plane, θ < 12°, on screen, within 9.5 m, and with the Light on: a dead lamp's Light is off between strikes (FrontRoomsMapWorld.cs:4946). Red emergency lights, exit signs, Run! strips and twin heads, pool fixtures ("Light (x, y)") and screens never qualify.
- Score s_i = L_i × a_i × R_i × w_i × fade_i, where R_i is the kernel 0.5° outside the middle of the lens's long edge (the peak rim term), not the solid angle: a far lamp's rim is as visible as a near one's.
- The same N = 6 on every platform. Soft cut: weight_i × saturate((s_i − s_7) / (0.25 s_6)), carried as the target of the slot fade, so the cut never steps. An incumbent keeps its slot until a newcomer scores 1.2× (20 % hold). A newcomer waits for a free slot, at most one slot fade, rather than cut off a visible fading veil (above 0.05 gain). Slots fade in over 0.15 s and out over 0.20 s; the arrays hold 8 slots (6 ranked plus 2 fading out).
- Distance fade, identical everywhere: fade_i = 1 − smoothstep(6.0 m, 9.5 m, eye-to-lens distance): 1.0 at 6 m, 0.80 at 7 m, 0.39 at 8 m, 0.055 at 9 m, 0 at 9.5 m, eye to lens (0.76 / 0.35 / 0.04 at 7 / 8 / 9 m measured along the floor). It ends inside the handheld light budget (22 lit Lights, a lens on screen counted 2 m nearer; FrontRoomsMapWorld.cs:4886-4902), so desktop and phones show the same veils.
- Occlusion, per lamp in the veil pass's vertex shader (as URP's GLES3 lens-flare path does): 8 taps (16 for the top 2) on an 8-rooks pattern (each tap in its own row and column) inset 15 % from the lens edges, pushed 5 cm toward the eye, tested against `_CameraDepthTexture` with the frame's GPU view-projection; visible when scene depth ≥ tap depth − (2 cm + 1 % of distance); off-screen taps are skipped, and no tap on screen means 0. The visible fraction reaches the fragments as flat values in the same frame.
- The depth texture is complete before AfterRenderingTransparents on both renderers (desktop and WebGL: SSAO's DepthNormals prepass; handheld: the copy after the skybox), so held items occlude and glass does not. The raised phone is not tested in v1 (C9): 游戏视觉's phone pass at +1 draws over the veil.

### 3.7 Glow and skirt (C6)

- Two gains: the glow G on σ 1-8° (0.2) and the skirt on σ 16-32° at 0.3 × G (range 0.25-0.4). At full skirt, the σ 16-32° terms were 98 % of the veil 20° from an overhead lens [REPLICA] and lifted the whole frame like haze, the milkiness Red cut from the air. At 0.3 they add +2 levels at 20° and +1 at 30° under a lamp.

### 3.8 Dark-surround cap (C7)

- V ≤ c × (B + 0.05), c = 0.75, applied softly (V ← C tanh(V / C)). B is the local base luminance from a 1/16-resolution copy of the frame taken right after the air composite: 16 bilinear taps per texel, each clamped to 0.5 linear. A tap whose scene point (camera depth) lies on a drawn lamp's lens box, grown by 2 px across for the resolved rim and by 3 cm up and down, is left out. The copy keeps the sum and the count of the rest (RG16F) and the veil divides after filtering, so lens light never enters B. An occluder in front of a lens is kept: it is the surround there. With lens light in B (the first build), B 0.5-1° from the rim was 0.16-0.23 at 1080p against a 0.015 dark ceiling, so the near-rim cap barely acted. It also swung 14-18 levels as the rim crossed the copy's screen-fixed 16 px grid: a halo that differed by screen and crawled as the player turned.
- D1 at G 0.2 [REPLICA, the shipped maths: `glare_build/review_fix/darkcap_fixed.py`], S1 pose, dark ceiling at 40 levels, +0.5 / 1 / 2 / 5 / 10° from the lens: uncapped 102 / 90 / 74 / 56 / 47, capped 67 / 66 / 64 / 55 / 47. The capped values are the same at 1080p and 2160p, with no swing as the rim crosses the grid (`crawl_fixed.py`). In a lit room (B the 0.19 ceiling) the cap keeps 91 % of the veil at +1° and at least 96 % from +2°. The lamp's own frame counts as surround, so where it reads darker than the ceiling it tightens the cap at the rim; the S1 and D1 stills show it.
- On the test list (§7): D1 (looking up and at level gaze, at two resolutions, and a slow turn), D2 a dead lamp's strike in darkness, D3 a dim lamp.

### 3.9 Flicker and timing (C8)

- Per lamp, the veil follows the lens level through an asymmetric low-pass, attack 60 ms and decay 90 ms, within the eye's temporal integration; 300 ms both ways under REDUCE FLASHING (FrontRoomsSettings.ReduceFlashing, :37). A failing or stuttering lamp keeps its Light on (a failing lamp never drops under level 0.0125, a stutter dip under half its level), so its veil follows the low-pass: a one-frame flash at 60 fps reaches about 24 % of its veil. A dead lamp's Light is off between strikes (0.06-0.18 s every 8-28 s), so each strike enters as a new slot. Its gain rises with the weight easing and the slot fade, (1 − e^(−t/0.10)) × min(1, t/0.15): 1.7 % after one frame, and 22 / 54 / 84 % by the end of a 67 / 117 / 183 ms strike, against 67 / 86 / 95 % from the low-pass alone. That is softer, and safer for flashing; F5 shows it.
- Geometry and occlusion are instant: the veil moves rigidly with its lens and is gone in the frame a wall or door covers it. Nothing ever freezes the veil; the design's glare-load limiter is dropped. If flash_check fails on two adjacent failing lamps, the fix is a smooth gain scale, never a hold.
- No pupil dip, afterimage or squint in v1: exposure stays as Red approved.

### 3.10 Pass order, hooks and files (C10)

- No FrontRoomsAir file is edited. Glare has its own hook, candidate test and material.
- Order: [air haze] [air composite] [glare base + glare veil] [glare composite] [phone pass at +1]. FrontRoomsAir subscribes to RenderPipelineManager.beginCameraRendering once, at RuntimeInitializeLoadType.BeforeSceneLoad (FrontRoomsAir.cs:225-233, guarded by `hooked`, unhooked only at SubsystemRegistration :189-192 and on quit), and enqueues at AfterRenderingTransparents (FrontRoomsAir.Pass.cs:82). FrontRoomsGlare subscribes at AfterSceneLoad, which Unity always runs after BeforeSceneLoad, and unhooks in its own SubsystemRegistration reset, so a play session without domain reload re-subscribes it after the air again. A C# multicast delegate calls handlers in subscription order, so glare's EnqueuePass follows the air's on every camera; URP's stable sort (ScriptableRenderer.cs:960, 1240) keeps that order inside the event. The phone pass is one event later (FrontRoomsPhoneBody.cs:1538-1541); desktop GlassRT's end pass, a renderer feature enqueued after every hook, sorts after glare.
- If the order ever flipped, the veil would pass under the air composite (transmittance at least 0.97 over 10 m): at most 3 % on the veil, no phone pixel. 游戏视觉 (18:2x) asks not to rely on hook order. The hardening is a public `AirEnqueued` event that the glint package (Lighting's own sub-chat) can add to FrontRoomsAir before it lands; glare then enqueues from it while the air runs and from its own hook only when the air does not. The glare package itself never touches FrontRoomsAir.
- Everything runs at AfterRenderingTransparents, before STP, bloom, ACES and the grade, so the veil is exposed and graded like the room. One ScriptableRenderPass, "FrontRoomsGlare", records three raster passes: base (1/16 target, reads the camera colour and depth), veil (veil target, reads depth and base), composite (camera colour, Blend One One; reads the veil, whose alpha carries the base for the dither, and depth). ConfigureInput(Depth), requiresIntermediateTexture, try/catch fail-closed in hook and record, and the air's camera test (base Game camera with no target texture, or ToolCamera; FrontRoomsAir.cs:256-262). Uniforms are material-local: no global property, no keyword.
- Files, all new and Lighting's: `Assets/Scripts/Lighting/FrontRoomsGlare.cs` (statics, hook, lamp list, weights, smoothing), `Assets/Scripts/Lighting/FrontRoomsGlare.Pass.cs` (render graph), `Assets/Resources/Lighting/FrontRoomsGlare.shader` (3 passes, no keywords). Each has a .meta with a fresh 32-hex GUID; LF; ASCII; staged under `~/FrontRoomsVisualWork/apply/lighting_glare/files/Assets/...`. No other file changes.

### 3.11 HDR and LDR paths (C1; 游戏视觉's ask)

- HDR, the default: the camera colour is R11G11B10 float; the veil target is RGBA16F and the base RG16F (sum and count); soft cap vmax 0.6 linear pre-exposure (0.5 wherever the camera's resolved bloom threshold is 1.0 or lower, which is the Run_B grade). At G 0.2 the veil peaks at about 0.14 linear next to an overhead lens, so ceiling plus veil (about 0.33) stays far under bloom's knee (0.557): no milk, no extra bloom.
- LDR, HDR RENDER off: the colour target is 8-bit and clamps at 1.0, so the lens reads about 210 / 208 / 196 after the film look [REPLICA]. Glare takes this path whenever the colour target is not a float format: vmax 0.35 linear (soft), so the near-lens ceiling plus a full-cap veil reads 176 / 171 / 152, 34 levels under the clamped lens; a 0.6 cap would read 197 and merge the lens into its glow. The dither shrinks to one 8-bit step. Kernel, weights, mask and G are unchanged; at G 0.2 the LDR cap binds only on the G 0.4 strip.
- Every capture renders into an ARGBHalf or DefaultHDR target, sRGB-encoded on readback, and one harness frame is matched against an in-game screenshot (a TODAY lens must read above 217).

### 3.12 Per-platform parity and cost

- Same pass, maths, N, fade, weights, kernel, smoothing and upsample on desktop, iPhone, iPad and WebGL2. Angles come from each pixel's own ray, so the iPad's 87.5-92.3° and the Duo inner's 89° vertical FOV (FrontRoomsHandheld.cs:569-574) show the same angular glow as the 76° desktop and phone. The veil buffer is sized in degrees, not as a share of the backbuffer: 3 texels per degree (405 × 228 at 16:9, 494 × 228 on iPhone, 369 × 277 on iPad 13, 380 × 267 on the Duo inner), so a Retina window or a devicePixelRatio-2 canvas costs no more. 4-tap B-spline bicubic upsample everywhere; no #if UNITY_WEBGL; about 95 of WebGL2's 224 uniform vectors.
- What still differs by device is not glare's: bloom's reach (3.7-6.4° per coarsest texel), and STP on iPad and the Duo inner. The veil is drawn before STP at render resolution; with σ ≥ 1° it has nothing to alias, and any lag stays inside the 60 / 90 ms low-pass.
- Cost [EST, measured in the combined test; 游戏视觉 asked for the iPhone figure]. CPU at most 0.05 ms. Veil (about 0.1 M texels, up to 8 lamps, about 450 FMA per lamp unpruned): 0.05-0.15 ms on iPhone 15 Pro for the usual 1-2 lamps, 0.3-0.5 ms worst case; at most 0.07 ms on the M3 Max, 0.25 ms on iPad Pro M4. Base: about 0.01-0.02 ms (16 taps per texel, each with a depth read and 8 lens-box tests, at 1/256 of the pixels) plus resolving the 4× MSAA colour for the read (0.1-0.2 ms on iPhone; none on iPad, where STP turns MSAA off). Composite at full resolution: 0.1-0.2 ms on iPhone. iPhone total about 0.3-0.8 ms.
- The binding order puts the veil target between the air composite and the glare composite, which ends the native render pass: one more store and load of the 4× MSAA HDR colour, about 48 MB each way at iPhone resolution, roughly 1-2 ms on iPhone and 0.3-1.1 ms at 1440p desktop (FrontRooms measured 1.07 ms for the comparable GlassRT split, later inside noise). Budgets for the combined test: desktop 0.2 ms, iPhone, iPad and WebGL 0.6 ms, and no new native-pass split; if one shows, fallback F1 (§8).

### 3.13 Inspect, shots and title (C15)

- Off in inspect close-ups and shot looks: the gain is multiplied by 1 − max(FrontRoomsInspectLook.ShotWeight, FrontRoomsShotLook.UnlockWeight, FrontRoomsShotLook.GlassWeight) (FrontRoomsInspectLook.cs:70; FrontRoomsShotLook.cs:44-45), read-only, so the veil fades as those looks blend in and nothing is enqueued at full weight (their Adapt of up to +2.25 EV would otherwise scale it).
- On in the maze and in the title. Title stream rooms' lamps ("fluorescent diffuser N", driven by RoomStream) are not map fixtures, so they are not sources in v1; map fixtures seen from the title are. The title camera never stands under a lamp looking up, and level corridor shots get at most +4 levels beside lamps 6-9 m ahead, so the title looks as today.
- Warm-up: the shader compiles on first use unless 游戏视觉 sets FrontRoomsGlare.ToolCamera beside FrontRoomsAir.ToolCamera in FrontRoomsWarmPass.Twin.cs (:2848-2867 set and restore, :3073 clear) and 着色器预加载优化 collects FrontRoomsGlare (§6).

### 3.14 Settings statics and tools hooks (C11)

- `FrontRoomsGlare.Enabled` (default true), `GlareForQuality` and `GlareForTools` (int; −1 unset, 0 off, 1 on). Wanted = GlareForTools ≥ 0 ? GlareForTools > 0 : GlareForQuality ≥ 0 ? GlareForQuality > 0 : Enabled, the AirForQuality pattern (FrontRoomsQuality.cs:361). 设置菜单与画质预设's later row writes GlareForQuality.
- Tools only, for captures: StrengthForTools (G), SkirtForTools, ToolCamera, ToolTime (the ToolCamera's smoothing clock: −1, the default, renders every still instantaneous, so the same frame renders the same twice; ≥ 0 runs the ToolCamera's own easing and low-pass, advanced by ToolTime's change, for films; the game camera's easing never moves for a tool render), and the read-outs LampsActive, FramesDrawn, LastProblem. No game key: Shift is the slow walk, and a hidden key would ship.
- Off is exact: when glare is not wanted, or a look is at full weight, nothing is enqueued, so those frames are byte-identical to TODAY. When no lamp is active the pass records nothing. With the air off, glare's enqueue alone still asks URP for the depth texture and the intermediate colour, so §7 byte-compares that case.

## 4. Parameters

| Parameter | Default | Range | Note |
|---|---|---|---|
| Glow strength G (σ 1-8°) | 0.2 | 0.1-0.4; Red's strip 0.1 / 0.2 / 0.4 | ≈ 0.44 of the honest veil for L03 |
| Skirt (σ 16-32°) | 0.3 × G | 0.25-0.4 × G | |
| Kernel σ | 1, 2, 4, 8 / 16, 32° | fixed | CIE 146, age 25, p 0.5 |
| Kernel energy | 1.9, 1.2, 0.95, 0.95 / 0.47, 2.3 % | fixed | older eye (v2): 2.7, 1.9, 1.7, 1.8 / 1.1, 4.2 % |
| Source L | 10 × lens linear emission (L03: 33) | k fixed | from the lens's property block; × the opening share a_i for non-L03 lenses (pendant 0.30, wrap 0.94) |
| Lens box | the kit's desktop Lens mesh on every tier (L03, pendant); else the renderer's box | | lowest face = the lit opening |
| Staring weight | smoothstep(12°, 3°, θ_nearest) | outer 10-16°, inner 2-5° | replaces Guth 1/p² |
| Weight easing | rise τ 0.10 s, fall τ 0.20 s | 0-0.2 / 0-0.3 s | game camera only |
| Distance fade | 1 − smoothstep(6, 9.5 m, d) | end 9-10 m | every platform |
| Lamp slots | 6 ranked + 2 fading out | the same N everywhere | |
| Soft rank cut | saturate((s_i − s_7) / (0.25 s_6)) | | the slot fade's target; a newcomer waits for a free slot |
| Rank hold | 20 % | 10-30 % | |
| Slot fades | in 0.15 s, out 0.20 s | 0.15-0.2 s | |
| Rank score | L × a × rim term at +0.5° × w × fade | | not solid angle |
| Flicker low-pass | attack 60 ms, decay 90 ms | 40-100 / 60-150 ms | REDUCE FLASHING: 300 / 300 ms |
| Occlusion taps | 8 (16 for the top 2), 8-rooks, inset 15 % | 8-16 | instant |
| Tap offset, tolerance | 5 cm toward the eye; 2 cm + 1 % of distance | 3-8 cm | |
| Lens mask | × 0.1 where the pixel is lens (its ray through the opening's quad, scene depth inside the lens box ± 3 cm, ends soft over 1.5 cm), 1.5 px edge | × 0-0.2; 2-5 cm | full-resolution composite |
| Dark cap | V ≤ 0.75 (B + 0.05), soft | c 0.5-1.0 | B from the 1/16 copy |
| Base copy | 1/16 per axis, RG16F (sum, count), 16 taps clamped at 0.5 linear; taps on a drawn lens box (+2 px) left out | | after the air composite |
| HDR cap | 0.6 linear, soft | 0.4-0.8 | 0.5 at bloom threshold ≤ 1.0 (the Run_B grade) |
| LDR cap | 0.35 linear, soft | 0.25-0.45 | HDR RENDER off |
| Veil buffer | 3 texels per degree, RGBA16F | 2.5-4 | at most about 0.11 M texels |
| Upsample | 4-tap B-spline bicubic | fixed | every platform |
| Dither | ±0.5 step of the target format at the local level | | a zero veil adds exactly 0 |
| Colour | the lens's colour, chroma 0.7 | 0.4-1.0 | never the bloom tint (1, .93, .78) |
| σ pruning | skip a level whose peak is under 3e-4 linear | 1e-4-5e-4 | |
| Look gate | × (1 − max(inspect shot, unlock, glass weights)) | | off in close-ups and shots |
| Settings statics | Enabled true; GlareForQuality −1; GlareForTools −1 | | row comes later |
| Tools statics | StrengthForTools −1; SkirtForTools −1; ToolCamera null; ToolTime −1 | | captures only; ToolTime −1 instantaneous, ≥ 0 the ToolCamera's own clock |

## 5. Interactions

- **Glints (C12).** At S2 the veil lifts the band under the lens's far edge by +19 / +15 / +9 levels at 0.5 / 1 / 2° (G 0.2, w 0.45) [REPLICA], so glint contrast falls there. Glare is tuned only after glint part 1 lands with MoteCeiling 0.4 and knee 0.2 (Red 16:24:52). Whether glints still read under the lamp is judged by eye on P1 crops (spec §6.9-§6.10), not by the C6 metrics, which are being re-measured in HDR; Red's page has one strip of glare and glints together at S2. Knobs: G and the σ 1-2° weights (0.5-1.0); the glint constants stay with the sub-chat.
- **Air.** The veil is added after the air composite, so the haze does not dim it. The air's HG(0.6) cushion already brightens toward lamps; with the 12° staring cone and the skirt at 0.3 the two do not stack into milk. Judged on Red's strip with the air at his setting (half, σ 0.003).
- **Bloom.** Untouched (threshold 1.05 → 1.113 linear, knee from 0.557; intensity 0.55; scatter 0.72; tint). The veil stays under the knee except right at the lens edge, so it feeds no bloom; in HDR the lens passes 30-52 % of the knee, in LDR about 9 %.
- **CA, 游戏视觉's open decision** (wf_e5e83776-bcb: their recommendation, CA off at 0.001, waits on Red; main has 0.06). The veil has no edge for CA to fringe (游戏视觉 18:2x: nothing special). Stills and films are labelled with the CA in main when shot.
- **STP on iPad and the Duo inner:** §3.12.
- **Failing lamps** (stutter 20 %, failing 10 %, dead 5 %, dim 3 % of lamps). The veil reads the lens after the map's limiter and through the 60 / 90 ms low-pass, so strobes swing it less than the lens. A dead lamp's strike enters as a new slot and reaches 22-84 % of its veil by the strike's end (§3.9). A dead lens keeps 4 % (WriteEmission's floor) with its Light off, so it is no source between strikes. D1-D3 and two adjacent failing lamps are on the film and flash list.
- **Run!** No glare in v1: Run! strips (R-B, lens map mean 0.28), twin-head sealed beams (lens ×8 as passed), red tubes, red Lights and exit signs are not map fixtures. The brightest lamps in the game therefore show none during Run!. One Run! still shows Red v1; v2 is his call (a compact-source profile, σ 0.25-1°, white heads only, behind flash_check); red sources never, because of the red-flash rule. Pool metal-halide heads are v2 as well.
- **Title:** §3.13. **Reflections, glass, screens:** never sources.

## 6. Owners and contracts

- **Lighting:** the three new files and this doc. The package lands only after glint part 1 (C12), through the gate (§7) and `fr land` with CLAIM and LANDED.
- **游戏视觉** (local_9027ee72) reviews before anything lands (its 16:3x request); its 18:2x review is applied here (order §3.10, CA §5, inspect and shots off §3.13, iPhone cost §3.12, HDR off §3.11). It keeps, untouched: the post profiles, flash_check.py (run read-only), FrontRoomsInspectLook and FrontRoomsShotLook (read-only), FrontRoomsPhoneBody. One batched ask: the warm-pass line (FrontRoomsWarmPass.Twin.cs:2848-2867, :3073) and its view on the `AirEnqueued` event via the glint package.
- **设置菜单与画质预设:** one inbox request for a later package. Row LAMP GLARE / 看灯眩光, Off / On, on by default on every platform and in every preset; Low Power keeps it on (cheap, lamp-driven) unless the measured cost says otherwise; RESET GRAPHICS covers it; PipelineKey bit 14 (free) so FrontRoomsWarmPass re-warms when it flips; Apply writes FrontRoomsGlare.GlareForQuality; REDUCE FLASHING already softens glare (§3.9). Strings in the nine language tables through 叙事设计, the CJK re-cut, IA.md and DISPLAY_SETTINGS.md rows. The row must not follow BLOOM (no OFF there, and it is a cost tier) and must not be confused with the phone's glass glare under REDUCE SCREEN EFFECTS.
- **关卡设计:** no change. A read-only contract to record in briefs/map.md: the "Fixture (x, y)" and "Lens" names, the Light over the cell centre with the lens up to 0.30 m off, `_EmissionColor` as WriteEmission writes it, LightBudgetHandheld 22. Phase 2 options: a read-only visible-lens accessor for exact handheld parity, and `FrontRoomsGlare.RegisterLens(Renderer lens, Light light)` so other owners (StairShell's wraps, RunRig) can opt in.
- **交互设计:** nothing in v1 (no phone occlusion, no key). **着色器预加载优化:** collect FrontRoomsGlare.shader (3 passes, no keywords). **Lighting · 光照优化:** lands glint part 1 first and may add `AirEnqueued`.
- No other line's file changes in this package.

## 7. Verification (lean, rules 25-26) and what Red sees

- **Gate:** `cd /Users/redwang/FrontRoomsVisualWork && ./tools/fr gate --staging /Users/redwang/FrontRoomsVisualWork/apply/lighting_glare` must end COMPILE OK for macOS and iOS (it writes GATE.txt); a WebGL-define compile only if an #if UNITY_WEBGL branch is ever added (none planned); the `fr land` dry run.
- **Red's A/B in HDR**, captured in `general` or the workstation 总控 assigns, after glint part 1 lands, never Unity on main; stills framed with shotframe.py, films marked with recording_mark.py, all silent; images saved in `light_design/images/` and sent to Red as previews.
  - Stills TODAY | G 0.1 | G 0.2 | G 0.4 at S1, S2, S2+, S4c, S4, D1 and O1 (an Office pendant overhead); one Run! still; one pool still (v1: no metal-halide glare; SP1's L03 grid, if in frame, glares faintly at its 0.4 lens level); one structure still (a Level 0 structure room's "Fixture (L03)" lamps); S1 with HDR RENDER off (the LDR cap); S1 and S1b on the phone tier (FrontRoomsTrofferKit.DebugForcePhoneTier set before the chunks build), which must match desktop with no dark ring on the frame; D1 at 1920 × 1080 and at 3840 × 2160, which must read the same.
  - Films TODAY | glare at G 0.2: F1 the walk-up path, tilting 40° to 60° over 1.5 s, holding 2 s and back; F2 a yaw sweep at pitch 45° at 60°/s and 180°/s; F3 a forced-Failing lamp overhead, 6 s; F4 two adjacent Failing lamps; F5 a dead lamp's strike in darkness (D2; the strike enters as a new slot, §3.9); F6 a forced-Stutter lamp; F7 a 12 m corridor walk at level gaze; F8 a slow turn at D1, where the near-rim cap must not crawl.
  - The glints + glare strip at S2: TODAY | glare G 0.2 | G 0.2 with σ 1-2° at 0.5, with a 1:1 crop of the band under the lens.
- **flash_check.py** (游戏视觉's, read-only) on F2-F6 from the same frames, desktop and the phone tier (handheld asset, LightBudgetForTools 22), REDUCE FLASHING off and on: at most 3 general and 3 red flashes in any second (screen rule), and no more WCAG window warnings than TODAY.
- **Byte compares:** GlareForTools 0 against TODAY, identical. GlareForTools 1 at a lamp-free pose (a level corridor with no lamp within 12° and 9.5 m), with the air on and with it off, against TODAY: the pass records nothing there, and the compare shows whether glare's enqueue alone (depth texture, intermediate colour) changes a byte when the air does not draw.
- **Device cost** inside the combined test's device build (iOS only when Red asks, rule 12): Xcode GPU captures on iPhone 15 Pro, iPad Pro M4 and the M3 Max, timing the glare passes and showing whether a new native-pass split appears; WebGL2 with EXT_disjoint_timer_query_webgl2 or an uncapped GPU-bound run (median of at least 600 frames).
- Nothing else is a gate: the design's numeric checks are the author's look notes. At landing, one line goes to handoff/lighting.md §7.

## 8. Risks and open points

1. **Native-pass split** (§3.12), likely the largest cost. Fallback F1, inside glare's own file: record base + veil from a second hook subscribed at AfterAssembliesLoaded (before the air's BeforeSceneLoad), so they sit next to the air's haze where the frame already breaks; the composite stays after the air composite. The pixels change only through B, then taken before the air (a few percent of the cap's input). It departs from C10's listed order, so it needs 总控's word after the device capture.
2. **Hook order** rests on subscription timing until `AirEnqueued` exists; a flip costs at most 3 % of the veil.
3. **Handheld light budget:** in an open hall a lamp 8-9.5 m away in view can lose its Light on iPhone, iPad and WebGL (22 lit, 2 m bonus) while the desktop keeps it; the fade (at most 0.35 there) and the 0.2 s slot fade soften the pop. Check L0room_1 at level gaze with LightBudgetForTools 22; if it shows, take the Phase 2 lens accessor.
4. **Glints:** the band Red wants to sparkle gets +9 to +19 levels at S2; decided together on the strip, after part 1.
5. **Dark zones:** at G 0.2 the cap mostly trims the near rim; the D1 still decides, and honest dark-zone glare stays an option for Red.
6. **Pendant shape:** the O-C pendant's emitters are its side strips, not a bottom face. v1 uses its desktop Lens box's lowest face on every tier, with the source scaled by its opening share (0.30), and its mask never holds, because the strips sit on the box's sides. O1 decides whether it needs a per-kit factor.
7. **Not sources in v1:** title stream rooms, StairShell's wraps (outside "Fixture"), Run!, pool metal-halide heads; RegisterLens is the later route. The structure kits' "Fixture (L03)" troffers are sources: the same L03 lamp, and SP1's pool grid glares faintly at its 0.4 lens level.
8. **No player switch** until 设置菜单与画质预设's row lands; until then glare is on, with GlareForQuality as the only lever.
9. **Numbers:** every level and millisecond here is [EST] or [REPLICA] until the HDR captures; the HDR harness fix (ARGBHalf) must be in before any A/B goes to Red.
10. **Kernel:** ±20 % under a lamp and low at the screen edges; acceptable with the skirt at 0.3.
11. **Pupil dip:** not in v1 (LW3's fixed exposure per zone); it stays Red's decision and could be shown as a 3 s clip later.

## 9. 给 Red 的说明

**你会看到什么。** 正对一盏灯看时（最明显的是站在灯下抬头），灯罩本身不变，还是你定的 L03 1.8；但灯罩四周的天花板会蒙上一层和灯同色的柔光：贴着灯最亮，往外慢慢变淡，灯旁边的龙骨、格子、站在灯下的东西会发白、看不太清。这是人眼自己的眩光（光在眼球里散射），不是相机效果，所以没有星芒、没有一串彩色光斑、没有横向光条，也没有彩虹圈。平视走在走廊里，画面和现在几乎一样，只有正前方 6-9 米的几盏灯边上多一圈很细的光（最多亮 4 级）。灯被墙或门挡住的那一帧，眩光就消失；灯闪的时候眩光跟着闪，但更柔一点，不会增加闪光次数；坏灯偶尔亮一下时眩光来得更慢，灯要亮 0.2 秒左右才看得出来。

**按你说的"直接开始做"，用研究推荐的默认值：**
- 类型：A，人眼眩光。
- 强度 0.2，约等于真实人眼的 0.44 倍，接近你给雾选的"一半"；同时给你看 0.1 / 0.2 / 0.4 三档。站在灯下抬头（0.2 档，估算）：离灯罩边 1° 的天花板亮 27 级，5° 亮 9 级，10° 亮 5 级，20° 只亮 2 级。走近停在灯下、抬头 40°（你在看的那个镜头）：灯边亮 15 级，画面中心 3 级。
- 只在正对时出现：灯离视线中心 3° 以内全强度，12° 以外完全没有。外面那层很大的"裙边"只用内圈的 0.3，免得整个画面像起雾。
- v1 没有瞳孔收缩，曝光完全按你批准的不动。
- v1 只有天花板灯具里的灯：地图格子里和结构房间里的 Level 0 格栅灯（SP1 泳池那片格栅灯亮度只有 0.4，眩光很淡）、Office 的吊灯、后勤区的包边灯。Run! 的大头灯、泳池的金卤灯放到 v2，看完 v1 再决定；红色应急灯和出口灯永远不加（红色闪光有更严格的规定）。
- 默认 HDR；玩家关掉 HDR 后自动换成低动态范围版本，眩光上限压低，灯罩仍然是画面里最亮的，不会和周围的光糊成一片。
- 周围灯都坏了、只剩一盏亮着时会压住上限，不会把黑暗变成一大块奶白；灯边那圈光在任何屏幕上都一样，转头时不会抖。
- 电脑、iPhone、iPad、网页版的眩光完全一样：手机档的灯具模型带边框，眩光只按发光的灯罩算，边框不会变成一圈黑边。
- 设置里会加一行"看灯眩光 LAMP GLARE"，默认开，所有平台一样（由设置菜单与画质预设那条线另外做）。检视特写和开门之类的镜头里眩光自动关；迷宫和标题画面里开着。

**你会收到：** HDR 下的 现在 | 0.1 | 0.2 | 0.4 静帧（灯下抬头、走近停下、走近后再抬到 55°、正看 6 米外的灯、平视走廊、黑暗里的一盏灯、Office 吊灯，加一张 Run! 和一张泳池说明 v1 那里没有金卤灯眩光、一张结构房间里的灯，再加一张关掉 HDR 的；另有手机档的灯下抬头和正看 1.5 米外的灯，要和电脑版一样；黑暗里那盏灯在两种分辨率下各一张，要一样）；现在 | 眩光 的对比视频（走近抬头、转头扫过一排灯、闪烁的灯、两盏一起闪、黑暗里坏灯突然亮一下、一盏抖闪的灯、平视走廊、黑暗里慢慢转头）；还有一条"眩光 + 灰尘高光点"放在一起的对比，就在走近停下的位置，让你一次定两者的平衡。视频全部静音。

**看完以后还可以改：** 强度（任意值，不只三档）；外圈大小；"正对"的角度范围；黑暗区域的上限；要不要加 Run! 和泳池的灯；要不要短暂的瞳孔收缩；眩光和灰尘高光点的平衡；设置行的名字和默认值。上面的数字都是估算，以 HDR 实拍为准。

## 10. Sources

1. CIE 146:2002 and CIE 147:2002, glare collection: https://cie.co.at/publications/cie-collection-glare-2002
2. Vos, J.J. (2003), disability glare and its dependence on angle, age and pigmentation (TNO): https://repository.tno.nl/SingleDoc?docId=8955
3. The CIE general disability glare equation as used in arXiv 2212.09103: https://arxiv.org/pdf/2212.09103
4. Franssen, Tabernero, Coppens, van den Berg (2007), pupil size and straylight, IOVS: https://lo.um.es/lo.um/wp-content/uploads/2007/03/2007_IOVS_Pupil_Franssen.pdf
5. Straylight and age (review): https://pmc.ncbi.nlm.nih.gov/articles/PMC4646552
6. Whitaker, Steen, Elliott (1993), little wavelength dependence of intraocular scatter: https://www.bentham.co.uk/knowledge/tools-resources/papers-citations/light-scatter-in-the-normal-young-elderly-and-cataractous-eye-demonstrates-little-wavelength-dependency-1071/
7. Meethal et al. (2021), pupil response to an LED panel, Sci Rep: https://pmc.ncbi.nlm.nih.gov/articles/PMC8548319/
8. Spencer, Shirley, Zimmerman, Greenberg (1995), physically based glare effects for digital images: https://w1.graphics.cornell.edu/pubs/1995/SSZG95.pdf
9. Ritschel et al. (2009), Temporal Glare: https://resources.mpi-inf.mpg.de/hdr/TemporalGlare
10. Yoshida, Ihrke, Mantiuk, Seidel (2008), brightness of the glare illusion: https://www.cl.cam.ac.uk/~rkm38/pdfs/yoshida08bgi.pdf
11. Sun, Baranoski (2025), ACM TOG 44(6), glare spikes: https://api.crossref.org/works/10.1145%2F3763356
12. Laeng, Endestad (2012), bright illusions reduce the eye's pupil, PNAS: https://pmc.ncbi.nlm.nih.gov/articles/PMC3277565
13. UGR and the Guth position index: https://en.wikipedia.org/wiki/Glare_(vision) ; https://raytools.readthedocs.io/en/latest/_modules/raytools/evaluate/positionindex.html
14. Kakimoto et al. (2005), glare generation based on wave optics: https://doi.org/10.1111/j.1467-8659.2005.00842.x
15. Imatest, veiling glare: https://docs.imatest.com/docs/veilingglare
16. ASC, The Backrooms cinematography (Jeremy Cox): https://theasc.com/article/backrooms-cinematography-cox/
17. PC Gamer, six graphical effects that need to stop: https://www.pcgamer.com/six-terrible-graphical-effects-that-need-to-stop
18. Tiffen diffusion guide (Black Pro-Mist): https://tiffen.com/pages/diffusion-guide
19. Jimenez (2014), post-processing in Call of Duty: Advanced Warfare: https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/
20. Source SDK 2013, glow_overlay.cpp: https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/client/glow_overlay.cpp
21. Gjøl, Svendsen (GDC 2016), the rendering of INSIDE: https://gdcvault.com/play/1023002/Low-Complexity-High-Fidelity-INSIDE
22. Doom 3, tr_deform.cpp: https://raw.githubusercontent.com/id-Software/DOOM-3/master/neo/renderer/tr_deform.cpp
23. Unreal Engine, bloom: https://dev.epicgames.com/documentation/en-us/unreal-engine/bloom-in-unreal-engine
24. Unity issue UUM-136070, lens flare one-frame screen flash: https://issuetracker.unity.com/issues/4586/lens-flare-causes-one-frame-screen-flash-when-screen-space-occlusion-is-enabled
25. Unity, choose a lens flare type; URP feature comparison (exposure: fixed): https://docs.unity.com/en-us/engine/current/manual/visual-effects/lens-flares/lens-flare/choose-a-lens-flare-type ; https://docs.unity.com/en-us/engine/6000.6/manual/render-pipelines/choose-a-render-pipeline/feature-comparison
26. Bruneton (2020), bloom fitted to the eye's PSF: https://arxiv.org/html/2010.08735v1
27. WCAG 2.2, SC 2.3.1 three flashes or below threshold: https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html
28. URP and SRP Core 17.6.0 source, `Frontrooms3D/Library/PackageCache/com.unity.render-pipelines.universal@327d93d1cbc8` and `…core@02d75770e4b3`: PostProcess.cs:163-205, ScriptableRenderer.cs:960, 1240, BloomPostProcessPass.cs:96-97, Bloom.shader:106-112, UniversalRenderPipelineCore.cs:1537, 1595-1604, LensFlareCommonSRP.cs.
29. Project: the research record and scripts in `~/FrontRoomsVisualWork/lighting/glare/` (glare/, glare_design/design.py, glare_review/, glare_spec/); `10_research.md` (LW3), `30_air.md`, `~/FrontRoomsVisualWork/lighting/air/review/SPEC_air_motion_glints.md` §6.9-§6.10; code at the file:line cited above.
