# Snow TV: the picture turns into an old snowy TV as the Relay nears (options)

Line 游戏视觉 (game visual), side session visual_snow (`local_54b79c14`, account E), 2026-12-19 (America/Los_Angeles).
A clone-only prototype on `W/proj_unlock`. Nothing is landed; landing needs Red's 「批准落地」 in this session's chat.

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

## 9. For Red

1. A or B. B adds the screen interference Red named in the visual chat; A is the calmer one.
2. Strength: more or less snow, an earlier or later start (now grey from about 30 m, snow from about 21 m, interference from about 13 m).
3. Which lamps underneath: these films sit on v2 (the lamps fail as it nears, very dark at contact). On the lighting chat's always-lit zones the snow would read as snow on a lit picture.
4. After Red picks, landing needs: the shipping route in section 7, the snow cap on bright pixels, Reduce Flashing from the OS setting, an on-device cost check on iPhone and iPad, and Red's 「批准落地」 in this session's chat.

## Sources

The research behind the limits is in the side-session notes, outside the repo: `research_notes/snow_tv/r1_photosafety.md` (WCAG 2.3.1, ITU-R BT.1702, Ofcom, XAG 118, the TV-epilepsy literature), `r2_analog_tv_look.md` (snow, AGC, sync, ghosting, P4 phosphor), `r3_mobile_cost.md` (URP 17 Render Graph on Apple GPUs), `r4_game_precedents.md` (Slender, Dead by Daylight, Alien: Isolation, Silent Hill and others), each with its own SOURCES list. The code review's findings and verdicts are in this session's workflow journal.
