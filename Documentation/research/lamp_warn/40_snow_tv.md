# Snow TV: the picture turns into an old snowy TV as the Relay nears (options)

Line 游戏视觉 (game visual), side session visual_snow (`local_54b79c14`, account E), 2026-12-19 (America/Los_Angeles); section 10 added 2026-12-24.

**Outcome: Red picked 平衡版 (12-19). This full-screen prototype itself never landed; its balanced snow, lines and bend are in main since 2026-12-20 inside the warning look, with the snow and the lines drawn on the walls and the floor (10.8).** Sections 1-9 are rounds 1 and 2 as they stood on 12-19.

## 1. The ask

- Red, 12-19 10:37 in 游戏光照分区设计 (`local_e48c84f4`), the third of three points: 「同时在怪物迫近的时候，可以试着让整体画面的颜色变得更像是那种老式雪花电视的那种感觉，怪物越靠近你，整体的颜色越接近黑白二色，并且开始出现雪花纹路等，然后给我录制对应视频。」
- Red, 12-19 10:55 in 游戏视觉 (`local_e781f716`): 「雪花效果和屏幕干扰我需要你开单独一个子对话来开始做」.
- The lighting chat had already started a TV pass (its r4: `W/lighting_zones/ZonesTvSnow.shader`, looks T1-T3 on `proj_zones`). It handed the work over at 11:0x and sends its zonesR5 films (T0-T3) to Red as they are. This doc continues from there.

## 2. The options (filmed, with the game's sound)

Two looks pass every check and go to Red: **A** and **B**. A third, **C** (black and white only, a two-tone crush), was filmed twice and withdrawn for photosafety (section 5).

| | What changes as the Relay nears |
|---|---|
| **A** 黑白 + 雪花 | The colour drains to black and white (a slightly cool B/W tube white): it starts at about 30 m and is complete by about 13 m. TV snow grows from about 21 m to its strongest at 3 m: fine, zero-mean, a new field 30 times a second, each line with its own phase. Faint static scan lines, the set's gain lifting the picture a little, a small fade toward a lifted grey, darker corners. |
| **B** 黑白 + 雪花 + 信号干扰 | A, plus signal trouble from about 13 m: a faint ghost (a double 1.2 % of the width to the right), a soft hum bar rolling up the picture once in 16.7 s (+-4 %), a small colour fringe while colour remains (gone by 16 m), and now and then a sync tear: a hook near the top of the picture that steps sideways and decays down the screen, about 0.27 s long, at least 5 s apart, on W7's shared tear (the desk screens and the phone tear at the same moment). |
| **B, Reduce Flashing** | Only the shift to black and white, the fade and the corners: no snow, scan lines, ghost, bar, fringe or tears, and no gain. |
| T0 (reference) | Today's v2: lamps by distance, the violet grade; no TV. |

The films (29.5 s each, the ladder: the Relay from 45 m down a corridor to the catch; every run replays the identical Relay path, so they play in sync) are in `~/FrontRooms_Internal/visual/films/snowTV_deliver/`:

- `1_四宫格_走廊逼近_现在v2-A-B-B减少闪烁_声音v2启辉声.mp4`: T0 | A / B | B with Reduce Flashing.
- `2_四宫格_墙上箭头_现在v2-A-B_声音v2启辉声.mp4`: the arrows film (the view held on a wall whose arrows have turned, back down the corridor inside 6 m): T0 | A / B, with a legend.
- The singles: A, B and B with Reduce Flashing on the ladder; A and B on the arrows; T0 for both.

Sound: the game's own mix, written offline by FMOD (`fr test --audio-film`), the clone's v2 sound set with 声音设计's lamp-strike patch (启辉声), named so in every file and strip. In A and B the v2 violet grade is off (the TV does the colour); T0 keeps it. The runs: `~/FrontRooms_Internal/visual/films/snowTv{t0,a,b,brf,c,at0,aa,ab,ac}` (round 2) and `snowTv*_r1` (round 1).

## 3. What drives it (one input)

- **The Relay's straight-line (horizontal) distance to the player**, while it is on the map (released, not Away, Arrive or Dormant), through the v2 field's own curve: severity `s = smoothstep((34 - d) / 31)`: 0 at 34 m, 0.52 at 18 m, 0.80 at 12 m, 1 at 3 m. It is the number that sets the v2 lamps, so the lamps and the picture always agree.
- Eased 0.6 s up and 1.2 s down (Reduce Flashing 1.0 / 1.5 s), and **held**: once it has risen it may not fall for 3 s. A player dodging at 13-15 m from a still Relay would otherwise pump the picture up and down more than once per 3 s (code review, confirmed; with the hold, one rise and no falls in 30 s of dodging).
- Why not W1's stages (30 m and 18 m): Red asked for "the nearer, the more"; the stages give three steps. The one exception is the tear in option B, which follows W7's shared sync tear (itself on W1's stage 2), so the whole picture tears together with the desk screens and the phone, from one cause.
- Rule 11: one value for the whole screen. It says "near", never where or which way, and it shows no position. Like the lamps, it counts through walls ("something is near"), not along the walking path.

## 4. How it is built (clone-only)

Files in `W/structures_assets/snow_tv/` (copies in `proj_unlock/Assets/Scripts/Rendering/`, inert unless `SS_SNOW` is set; the visual session agreed they stay):

| File | What it is |
|---|---|
| `FrontRoomsSnowTvProto.shader` | `Hidden/FrontRooms/SnowTvProto`: one full-screen pass after URP's post-processing. Grey and tint, the set's gain, the two-tone crush (C), the fade, zero-mean snow from an integer hash (no textures), static scan lines, the hum bar, the ghost and the fringe (B), the tear hook (B), the corners. No keywords, uniform branches only; FrontRooms/Surface untouched. |
| `FrontRoomsSnowTvFeature.cs` | URP's `FullScreenPassRendererFeature`, for the game camera only, and not enqueued at all while every amount is zero (severity under 0.05). |
| `FrontRoomsSnowTvProto.cs` | The driver: attaches itself when `SS_SNOW=a|b|c` is set, finds the game, computes the severity, writes the uniforms, takes W7's tears, switches v2's violet grade off (the TV does the colour), logs one row per film frame to `snow_log.tsv`. |
| `snow_preview.py` | The pass in numpy, the same math, for offline tuning and checks on real film frames. |
| `snow_strip.py`, `pixel_flash.py`, `run_snow_options.zsh` | The films' strip (Chinese titles, the TV values, the game's sound), the per-pixel flash screen, the film runs. |

The film harness is untouched: `SS_SNOW` switches the look and the harness's own `SS_TAG` names the film.

## 5. Photosafety

The house limits: at most one flash pair per burst and at least 3 s between flashes; WCAG 2.3.1's general flash rule. Every film's frames (1280 x 720 JPG, 30 fps) went through two screens:

- `warn_look/flash_check.py` (the line's own): tile means one third of the frame; a flash is two opposing changes of 0.10 in relative luminance with the darker state under 0.80; the most flashes in any 1 s.
- `snow_tv/pixel_flash.py` (new, because the research showed tile means cancel balanced snow and sparkle): the same rule per pixel after a 4 x 4 box (about 0.1 deg on a 27-inch screen at 60 cm; the film's pixels are coarser than any real screen's, so this errs strict), then the share of a 10-degree tile that flashes more than 3 times a second (WCAG fails at 25 %), and the share at 2 or more.

| Film (round 2) | Tile check: flashes/s at 0.10 | Per pixel: over 3/s | Per pixel: 2+/s |
|---|---|---|---|
| T0 ladder (today's v2) | 1 (the catch, 28.3 s) | 0.0 % | 0.1 % |
| A ladder | 1 (the catch) | 0.1 % | 3.0 % |
| B ladder | 1 (the catch) | 0.0 % | 3.1 % |
| B ladder, Reduce Flashing | 0 | 0.0 % | 0.2 % |
| T0 arrows | 1 (the catch) | 0.0 % | 2.1 % |
| A arrows | 1 (the catch) | 0.1 % | 9.8 % |
| B arrows | 1 (the catch) | 0.0 % | 9.4 % |
| C ladder (withdrawn) | 1 | 0.4 % | **33.3 %** |
| C arrows (withdrawn) | 1 (2 at 0.05) | **10.8 %** | **83.7 %** |
| C ladder, round 1 | **2** | **69.2 %** | 92.9 % |

What the rounds taught:

- **Round 1 (11:22-11:36):** A and B already matched T0. C's hard two-tone turned v2's lamp strikes near the Relay into 2 flashes a second (tile), and its snow-dithered threshold flickered over 69 % of a tile per pixel. The code review confirmed it (the crush amplified sub-threshold lamp dips about 30 times) and also found that a player dodging at 13-15 m would pump C's dim areas more than once per 3 s.
- **The research's limits, applied to every look for round 2** (side-session notes `research_notes/snow_tv/r1_photosafety.md` and `00_synthesis.md`): snow cells from whole output pixels (2 px rows on a desk screen, 3 on a handheld: under 0.1 deg, WCAG's fine-pattern size), zero-mean; scan lines at most 0.04 deep (dark lines at 92 % of the light ones in linear light, under ITU-R BT.1702's and XAG 118's pattern contrast), static, never alternating; no per-row jitter (the 1977 TV-epilepsy study's line-jitter mechanism); tears at most 5 % of the height, stepping in and out (a slide is a 9-21 Hz local flicker), at least 5 s apart; the hum bar +-4 % at 16.7 s a pass; the gain at most 1.2 (about 1.27 with the fade, in linear light); the 3 s hold; C's edge wider, its crush capped, no moving dither.
- **Round 2 (12:03-12:14):** A, B and Reduce Flashing pass both screens with margin. C still flickers twice a second over a third of a tile (ladder) and over 3 times a second over a tenth of a tile on the arrows wall: any curve steep enough to look two-tone amplifies v2's lamp flicker. The research synthesis also recommends dropping it (r2: it has no weak-signal TV analogue). Withdrawn.

Still open: on a bright wall, A's and B's snow flashes twice a second per pixel over about 10 % of a tile (the arrows films; far under WCAG). The synthesis' cap (the snow at most 0.06 linear sigma per pixel, so thinner on bright pixels) removes that; it goes in the next round once Red picks.

Reduce Flashing keeps only the colour shift (grey, the fade, the corners). For landing: default it on from iOS/macOS "Dim Flashing Lights" (`MADimFlashingLightsEnabled`, a small native call; Apple's Unity accessibility plug-in exposes only Reduce Motion).

## 6. Readability (the wall arrows)

- In black and white the arrows lose their hue (the green phosphor glow) and read by luminance alone. In A and B they stay readable through about 7 m; at contact (3.4 m, where v2's lamps are down to x0.07) they read, but faintly, under the snow. With Reduce Flashing they read best (no snow).
- C made them the most readable (hard white chevrons), which is why it was tried; it failed photosafety.
- If more is wanted: the snow must not avoid the arrows (that would point at them). Thinner snow on bright pixels (section 5) and a little less snow at contact are the levers. On the lighting chat's always-lit zones the picture under the TV would be brighter at contact.

## 7. Mobile (iPhone, iPad)

- The prototype uses URP's `FullScreenPassRendererFeature` with Fetch Color Buffer. On a tile-based GPU that is about six full-screen transfers while it runs (a colour copy, the draw, a forced final blit): roughly 1.5-2.3 ms at 2868 x 1320 on an A18 Pro by the research's estimate (r3), about 0.6 of that at render scale 0.75. Fine for films; too costly to ship.
- To ship (r3): the colour stage (grey, tint, contrast, corners) as a URP Volume (Channel Mixer mono with a slight blue gain, Contrast, Vignette), which costs about nothing because URP rebuilds its LUT every frame anyway; then the custom pass runs only from snow onset (about 21 m), and Reduce Flashing costs nothing. The snow and interference as a raster pass that writes a new texture and swaps the camera colour (four transfers), or one that writes the back buffer (two). Injected for the game camera with `beginCameraRendering` + `EnqueuePass`, not by adding renderer features at run time (that rebuilds the renderer and edits the asset in the Editor). Colour math in half, coordinates and the hash in float/uint. The snow rows stay whole output pixels at any render scale.
- Option B reads up to four texels per pixel (picture, two fringe channels, ghost); A and C read one.

## 8. Compared with the lighting chat's r4 (T1-T3)

Same family. r4 drives by the walking-path distance through its zone rings (27 m to 7.5 m); this one by the v2 curve (34 m to 3 m), so it agrees with the v2 lamps. r4's T3 re-randomises its tears 7 times a second and jitters every line each frame; both are out here (the research's photosafety limits). r4's snow is a blend toward uniform noise up to 0.55; here it is zero-mean, finer and lighter, so the picture survives at contact (the fair catch).

The lighting chat's own audit of its zonesR5 TV films (12-19, sent here after the films went to Red; films in `~/FrontRooms_Internal/lighting_zones/films/zonesR5/`, T1-T3 = `R4.Bn1T{1,2,3}.Q4`): all pass the tile flash check, but per pixel T3's snow flickers more than 3 times a second over 71-83 % of a one-third-frame box (WCAG fails at 25 %), so T3 should not be picked as it is; T1's "grey" darkens the picture (median luminance 0.71 of T0 at 18 m, 0.27 at 12 m) instead of desaturating it, so black and white only arrives when the picture is already black; the snow is strong enough to hide the Relay from about 13 m and the scene from about 12 m; its values step every third frame (the path field rebuilds every 0.1 s), a possible faint 10 Hz pulse. A and B here desaturate by Rec.709 luma (no darkening), keep the snow light and zero-mean, and ease every frame.

## 9. For Red (rounds 1 and 2; answered, see 10.8)

1. A or B. B adds the screen interference Red named in the visual chat; A is the calmer one.
2. Strength: more or less snow, an earlier or later start (now grey from about 30 m, snow from about 21 m, interference from about 13 m).
3. Which lamps underneath: these films sit on v2 (the lamps fail as it nears, very dark at contact). On the lighting chat's always-lit zones the snow would read as snow on a lit picture.
4. After Red picks, landing needs: the shipping route in section 7, the snow cap on bright pixels, Reduce Flashing from the OS setting, an on-device cost check on iPhone and iPad, and Red's 「批准落地」 in this session's chat.

## 10. Round 3: an old monitor's vertical stripes, a distorted picture, and Red's two new rules

### 10.1 The asks

- Red, 12-19 15:2x in this side session's chat: 「同时我希望可以看一下是否能够做那种，老师显示器的竖纹，以及distorted的那种感觉，但是要做平衡能够让玩家看的清路。」 (老师 is a pinyin slip for 老式: an old-style monitor's vertical stripes, and that distorted feeling, balanced so the player can still see the way.)
- Red, 15:4x in 游戏光照分区设计 (forwarded): 「目前黑白和雪花应该是在能够保证玩家可以看的清路的情况下去做的。」 A rule for the whole effect, not one frame.
- Red, 15:5x in 游戏光照分区设计 (forwarded): 「目前的任何变色就不要再是色相上的变化了，而是从有颜色变成黑白」. Colour only drains to grey; no tint, no hue shift.

### 10.2 What changed

| | Round 3 |
|---|---|
| Every look | Neutral grey: the cool tube tint is gone (the rule above), and so is B's colour fringe. The snow is lighter (0.07 -> 0.05 at the catch) and capped on bright pixels: the step +-a at perceptual level q is at most 0.02 / q, so one pixel's snow never swings 0.08 of relative luminance (a flash needs 0.10), and bright arrows and signs keep less snow on them. Corners 0.30 -> 0.15. Nothing in the pass darkens the road (the zone lamps already do near the Relay). |
| **竖纹 (s)** | Fine vertical stripes fixed to the glass: a sinusoid on whole output columns (6 px on the 1280 x 720 film and a desk, 5 on a handheld), added last, zero-mean, in the perceptual (gamma-2) space, with the grey ramp (from about 30 m). The step is capped by the pixel's level, d = min(0.010, max(0.0064, 0.026 q)): visible on dark walls, where a multiplicative stripe vanished (offline crops 15:3x), and under ITU-R BT.1702's harmful-pattern luminance on any display. The dark stripes thin the snow by up to 60 %, so the snow shows through the light ones, as through a tube's grille. The scan lines are off while the stripes are on (one pattern). Off when the pass draws below output resolution (render scale under 1 without STP). |
| **扭曲 (w)** | The bend: each line shifts sideways by a smooth wave down the screen, as a set's picture bends with its hum: one cycle per height riding up with the hum bar (0.06 Hz) plus a 1.5-cycle ripple drifting down (0.10 Hz: research r6/r7, under the 0.2-0.4 Hz band where visual sway sickens most). 0.7 % of the width at the picture's sides at the catch (verticals tilt at most about 5 degrees), from about 20 m (severity 0.45). None in the middle 35 % of the width, growing to full at the outer 7.5 % (research r7: readability comes from a still centre, not a small amplitude). Its amplitude is slewed (full in 4 s at the fastest). The stripes do not move with it. |
| B in round 3 | The ghost 0.20 -> 0.10 (research r7: a same-shape double that close hides far arrows). |
| Reduce Flashing | Colour shift only, as before: no snow, stripes, bend or interference. An OS Reduce Motion switch should drop the bend too (for landing). |

`SS_SNOW` takes the modifiers after the option letter: `as`, `aw`, `asw`, `bsw`.

### 10.3 Presets (Red, 16:3x: 「除了你现在录制的，我也希望你录制平衡板，激进版，保守版这几个预览」)

`SS_SNOW_LEVEL` 1, 2 (default) or 3. Every level keeps Red's two rules and the flash limits; the middle 35 % stays still at every level.

| | 保守版 (1) | 平衡版 (2) | 激进版 (3) |
|---|---|---|---|
| Base | A + stripes + bend | A + stripes + bend | B (ghost, hum bar, tears) + stripes + bend |
| Snow at the catch | 0.035, from about 20 m | 0.05, from about 21.6 m | 0.07 (round 2's), from about 26 m; the bright-pixel cap holds |
| Corners | 0.10 | 0.15 | 0.25 |
| Stripes' largest step / dark-wall floor | 0.007 / 0.0045 | 0.010 / 0.0064 | 0.016 / 0.0064 (the floor is the 3000 cd/m2 bound) |
| Snow thinned on the dark stripes | 50 % | 60 % | 75 % |
| Bend at the sides | 0.4 % W, from about 17 m | 0.7 % W, from about 20 m | 1.0 % W, from about 23 m, full in 5 s at the fastest |

### 10.4 Photosafety

The stripes' bound (derived; review 12-19 checked it). A perceptual step +-d at level p gives light and dark stripes 4pd apart in linear light and Michelson about 2d/p (2.2 d/p on a gamma-2.2 panel). Above the floor, d <= 0.026 p keeps Michelson under 1/17 at any brightness; at the floor (0.0064) the dark stripes' difference stays under 20 cd/m2 up to a 3000 cd/m2 screen while the darker stripe is under 160. A fixed 0.010, the first draft, reached BT.1702's pattern luminance on an iPhone outdoors at 2000 cd/m2 (review). Where the picture is near black the contrast is high but the light stripe is a few cd/m2.

The bend (review 12-19, three reviewers, confirmed): its own frequencies bound how fast the picture moves, not how often a pixel over fine detail changes, since a pixel crosses every edge the shift sweeps over. warp_chart.py, full-contrast black and white stripes moved by the bend alone (the 2 and 4 px bands cancel in the 0.1-degree box; the outer columns the bend pulls past the edge are left out). Balanced (0.7 % W), held and with the severity stepping from 0 to 1 (the slew's case), the same: at the sides at most 1 flash in any second for every period; in any 3 s, 1 for 12 px and wider, 2 for 6-8 px, 4 for the 3 px band; in the middle none at all. Aggressive (1.0 % W): at the sides at most 2 in a second (3 px band), 3 in 3 s at 6 px, 1 from 12 px; none in the middle. Before the review's fixes (0.8 % W, a 0.25 Hz ripple, a quarter kept in the middle, no slew) a severity step gave 3 flashes in a second on 3 px content. WCAG's 3 a second is not reached; the house's one per 3 s is not met on 3-8 px full-contrast detail at the sides, and only a near-still bend could meet it. The films below are the measure for the game's own pictures.

Films (round 3, final code; the tile check = flash_check.py, flashes a second at 0.10; per pixel = pixel_flash.py after the 4 x 4 box, share of a 10-degree tile):

| Film | Tile check | Per pixel over 3/s | Per pixel 2+/s |
|---|---|---|---|
| Ladder: A (round 3 base) | 1 (the catch, 28.3 s) | 0.0 % | 4.4 % |
| Ladder: A + stripes | 1 (the catch) | 0.0 % | 4.3 % |
| Ladder: A + bend | 1 (the catch) | 0.0 % | 4.1 % |
| Ladder: A + stripes + bend (平衡版) | 1 (the catch) | 0.0 % | 4.2 % |
| Ladder: B + stripes + bend | 1 (the catch) | 0.0 % | 4.3 % |
| Ladder: A + stripes + bend, Reduce Flashing | 0 | 0.0 % | 0.5 % |
| Arrows: A + stripes + bend | 1 (the catch) | 0.0 % | 13.2 % |
| Arrows: B + stripes + bend | 1 (the catch) | 0.0 % | 13.2 % |
| Ladder: 保守版 (level 1) | 1 (the catch) | 0.0 % | 4.4 % |
| Ladder: 激进版 (level 3, B) | 1 (the catch) | 0.0 % | 3.2 % |
| Arrows: A (round 3 base) | 1 (the catch) | 0.0 % | 12.0 % |
| Arrows: 保守版 | 1 (the catch) | 0.1 % | 14.0 % |
| Arrows: 激进版 | 1 (the catch) | 0.1 % | 12.4 % |

Over the whole frame, round 3's A has 0.8 % of pixels that ever reach 2 flashes a second, against 1.2 % for round 2's A (mostly near the catch, where v2's lamps strike; the set's gain lifts the picture and so its flicker a little). The 2+/s share on the arrows wall (13 %, round 2 9.8 %) sits on the bright wall in the middle of the frame.

### 10.5 Readability (Red's rule)

`snow_tv/read_check.py`: every run replays the same Relay path, so a film's frame k and T0's frame k are the same moment. In the road box (the middle 40 % of the width, the lower 55 % of the height), for the frames at severity 0.75 and over (13 m and closer) and at 1 (3 m and closer): the mean light against T0 (1.0 = no darker) and the correlation of the two films' edges after a 4 x 4 box (1.0 = every edge where it was).

| Film | Light vs T0 (13 m- / 3 m-) | Edges kept (13 m- / 3 m-) |
|---|---|---|
| Ladder: A, round 2 | 2.05 / 2.06 | 0.75 / 0.67 |
| Ladder: A, round 3 base | 2.20 / 2.21 | 0.85 / 0.78 |
| Ladder: A + stripes | 2.28 / 2.28 | 0.91 / 0.86 |
| Ladder: A + bend | 2.20 / 2.21 | 0.85 / 0.78 |
| Ladder: A + stripes + bend (平衡版) | 2.28 / 2.28 | 0.91 / 0.86 |
| Ladder: B + stripes + bend | 2.29 / 2.30 | 0.89 / 0.84 |
| Ladder: Reduce Flashing | 1.71 / 1.67 | 0.97 / 0.98 |
| Arrows: A, round 2 | 2.05 / 2.06 | 0.67 / 0.67 |
| Arrows: A + stripes + bend | 2.27 / 2.28 | 0.86 / 0.86 |
| Ladder: 保守版 | 2.29 / 2.30 | 0.94 / 0.91 |
| Ladder: 激进版 | 2.25 / 2.26 | 0.84 / 0.78 |
| Arrows: A, round 3 base | 2.20 / 2.21 | 0.78 / 0.78 |
| Arrows: 保守版 | 2.29 / 2.30 | 0.91 / 0.91 |
| Arrows: B + stripes + bend | 2.29 / 2.30 | 0.84 / 0.84 |
| Arrows: 激进版 | 2.25 / 2.26 | 0.77 / 0.78 |

All round-3 films and these readings are under the old long troffer L03 (main at 12-19 10:07). Red chose the square L11 in the Q2 layout for the whole game on 12-19 18:27 (系统设计, A111; research/relay_pursuit/50_lamp_territory.md section 10): re-check the 3 m edges and the light under L11 Q2 before this look lands (done in round 4, 10.8) (Q2 keeps one Light per cell, so the floor changes little; the lenses change).

The pass never darkens the road (light 1.7-2.3 times T0's; v2's lamps fail near the Relay, the TV's gain and lifted grey bring the road back). The still centre means the bend costs the road box nothing (A + bend = A). The stripes help: their dark columns thin the snow.

### 10.6 Films

On the drive, `Work/FrontRoomsVisualWork/structures_assets/snow_tv/deliver_r3/` (every film with the game's own sound, v2 + the tubes' strike; built by `snow_tv/deliver_r3.zsh`, captions by `snow_strip.py restrip`): grids 4 and 5 compare the presets (保守版 | 平衡版 | 激进版 | today's v2) on the ladder and on the arrows wall; grids 1-3 the round-3 looks; eleven singles; a close-up still of the stripes at 18, 12 and 3 m (own size and 3x). Run folders: `Work/FrontRooms_Internal/visual/films/snowTv{a3,as,aw,asw,bsw,aswrf,aasw,absw,aa3,l1,l3,al1,al3}`, T0 in `snowTv{t0,at0}` (round 2). The balanced films (asw, aasw) were filmed before `SS_SNOW_LEVEL` existed; level 2 keeps their values, so they carry the 平衡版 caption. Captions redrawn 18:1x without Unity (`snow_strip.py restrip`): the preset or look as a tag, a line that ends before the time read-out, the held notes in Chinese.

### 10.7 For Red

Asked in this side session's chat (account A, local_64eff215), 12-19 18:2x; nothing said in the E chat (local_54b79c14) carries over (rule 14):

1. Which preset: 保守版, 平衡版 (recommended: closest to 「要做平衡能够让玩家看的清路」, stripes and bend visible, road edges 86 % at 3 m) or 激进版 (strongest, B's interference, road edges 78 % at 3 m). This also answers round 2's A-or-B question: 保守版 and 平衡版 are A, 激进版 is B; a mix is possible.
2. Whether the whole-screen grey should start later or stop short of full grey, so the lighting chat's local desaturation near the Relay stays visible inside 13 m (recommended: keep as is: the local grey reads at 13-30 m, the whole screen says "it is close" inside 13 m).
3. Landing into the game only on Red's own 「批准落地」 in that chat.

Red's answers are in 10.8.

Research for this round: `Work/FrontRoomsVisualWork/structures_assets/snow_tv/research_r3/` r5 (what Red means), r6 (limits for stripes and a slow bend), r7 (readability). A synthesis (r8) was cut by the 16:27 reboot and is not needed: the parameters were settled from r5-r7 and the code review (workflow wf_647fa2f1, three reviewers and a verifier for each), whose findings were all fixed before the final films.

### 10.8 Outcome (written 2026-12-24)

- **Round 3 went to Red** 12-19 18:21-18:22 (account A, local_64eff215). Asked whether the presets should be filmed again once the new lamps exist, Red said 18:49: 「到时重拍」.
- **Round 4** (account B, local_ff903ff8, sent 22:28): the three presets over the square L11 lamps in the Q2 layout, beside the lamps alone, on the approach and at a fork (`snow_tv/deliver_r4/`, numbers in `snow_tv/scratch_r4/checks_r4.txt`).

| Against the new lamps alone | 保守版 | 平衡版 | 激进版 | The lamps alone |
|---|---|---|---|---|
| Approach: per pixel over 3/s (WCAG fails at 25 %) | 0.2 % | 0.1 % | 0.1 % | 0.1 % |
| Fork: per pixel over 3/s | 12.9 % | 11.0 % | 12.7 % | 11.3 % |
| Approach / fork: road edges kept, 13 m and closer (median) | 0.98 / 0.96 | 0.98 / 0.94 | 0.97 / 0.92 | |
| Approach / fork: road light (median; lowest frame) | 1.53; 0.64 / 1.40; 0.60 | 1.52; 1.41 / 1.39; 0.61 | 1.49; 0.65 / 1.36; 0.55 | |

  The tile check gives at most 1 flash a second for all of them. At the fork the flicker is the lamps' own.
- **Red's pick**, 12-19 22:31: 「这个先阶段性选择平衡板，然后再按照我之前和你说的那个思路进行优化」. 平衡版, then worked on by the idea Red had given the same evening: an effect lies on the walls and the floor and follows the model, it does not float on the screen.
- **What is in main.** This full-screen prototype never landed. Its balanced values did, inside the warning look (警戒画面), on Red's 「我预览了目前这样可以，给我直接合并到主工程。」 (12-20 02:06): landed 12-20 03:47, then 12:26, 12:32 and 14:44 (LANDINGS). The snow (0.05) and the upright lines (0.010) are drawn on the walls and the floor of the black and white squares (`FrontRoomsWarnSurface.shader`, `ZdSurfTv`), with this round's caps word for word: the snow at most 0.02 / q, the lines min(0.010, max(0.0064, 0.026 q)), the snow thinned by up to 60 % on the dark lines. The bend (0.007, 4 s slew) stays on the screen. Reduce Flashing drops all three; Reduce Motion drops the bend.
- **Where to change them now:** `snow`, `lines` and `bend` in `Tools/warn_look/params.py`, or Red's tuning console. State and open points: `Work/FrontRoomsVisualWork/lighting_zones/README.md`.
- `FrontRoomsSnowTv*` stays in `Work/FrontRoomsVisualWork/structures_assets/snow_tv/` as the record. It is out of `proj_unlock` (checked 12-24).

## Sources

The research behind the limits is in the side-session notes, outside the repo: `research_notes/snow_tv/r1_photosafety.md` (WCAG 2.3.1, ITU-R BT.1702, Ofcom, XAG 118, the TV-epilepsy literature), `r2_analog_tv_look.md` (snow, AGC, sync, ghosting, P4 phosphor), `r3_mobile_cost.md` (URP 17 Render Graph on Apple GPUs), `r4_game_precedents.md` (Slender, Dead by Daylight, Alien: Isolation, Silent Hill and others), each with its own SOURCES list. The code review's findings and verdicts are in this session's workflow journal.
