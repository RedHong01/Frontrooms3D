# Ad type system (平面视觉 · 广告)

Owner: 平面视觉 · 广告, since the split of 2026-10-15 (`GRAPHIC_VISUAL_SPLIT.md`).

Red's principle: the P1 deck styles are the base, and each medium derives its own system from them. A derived system is improved for its purpose but stays in one design language. Prints / Presentations owns the base; Information Design owns the Info system (`INFO_TYPE_SYSTEM.md`).

This file is the Ad derivative. It covers:
- in-world broadcast: the programme (agency) layer and WXRM's station layer on every in-game screen;
- the alarm slate's layout on those screens;
- out-of-world marketing;
- logo and wordmark usage.

**Figma:** file `0tCbAiVUlrPId3RWd9LRif`, page `2099:76`, section **FRONTROOMS · SCREENS · BROADCAST SYSTEM v2 · STATION + AD TYPE** `3226:7267` (x −1109, y 18920).
- **Slides:**
  - S09 `3227:9136`: the style specimen at 1×;
  - S10 `3227:9028`: WXRM rebuilt;
  - S11 `3227:9067`: off air;
  - S12 `3227:9113`: the dealer tag.
- **Masters (components, 640 × 480 at 1×):** station ID `3227:7273`, ID with slogan `3227:7287`, stand-by `3227:7295`, sign-off `3227:7310`, bars + clock `3227:7322`, dealer tag `3227:7352`.
- **The v1 system** (Ad_02's cards, 2026-10-08) stays in `2800:6096`.
- **Verification:** VL287 `3230:8391`.

**Generator:** `Tools/screens/` (`out/` holds what it rendered).
- `broadcast.py` renders Ad_02 (v1) and, since 2026-10-22, Ad_03 with the v3 station layer: the CG renderer, the EG 1-1990 bars and the v3 states.
- `offair.py` renders the off-air bars v3.2: the plate and the live clock's key (§3.6).
- `ad_lang.py` renders Ad_03 in the nine other languages (§1.3).
- `still_desk.py` renders the still desk frames.
- The dev copy `~/FrontRoomsVisualWork/screens_dev/` is superseded; its `test/check_safe.py` checks every CG line against title safe.

**Research:** `~/FrontRoomsVisualWork/reference/ad_reference/`. Each topic has a NOTES.md with numbered sources:
- `station_1990`: 156 sources;
- `analog_horror`: 83;
- `inworld_ads`;
- `args_channels`: 108.

## 1. Derivation

**Carried over from the base:**
- **Roles.** Display (few big words), Label (spaced caps), Meta (mono: IDs, numbers, tags). In-world, Display becomes the agency headline and price, Label the spaced caps under a logotype, and Meta the station CG. Text has no in-world role: a 1990 spot has no body copy.
- **Colour.** One ink (#0A0A0A), the deck's chip yellow (#F4DF3B, which becomes the price yellow) and cream (#F4F0EC).
- **Colour space.** The Ad system is RGB: broadcast, screens, video and store assets. Figma uses plain black only (#0A0A0A, or #000 for CG edges). Any printed campaign piece belongs to the Print system, where InDesign uses Rich Black (C60 M40 Y40 K100). Red, 10-15: rich black is for InDesign only, never in Figma.
- **The logo,** with its relay S rule (§6).

**Derived:**
- **Faces.** In-world registers use only the Period1990 stand-ins (`FONTS_PERIOD_1990.md`). The base faces are post-2010 designs and would break 1990. Marketing uses only the base faces.
- **Units.** In-world sizes are raster px on the 640 × 480 broadcast master, the generator's unit and Figma's unit at 1×.
- **Edges.** Period conventions replace flat deck type:
  - CG lines get a 2-line black edge and a 4-line hard drop shadow;
  - agency supers get a 2–6 px hard shadow;
  - prices and phone numbers also get a 2–3 px black outline.
- **Boxes.** The HUD's "keylines, not dark cards" rule is for game UI. A 1990 spot puts supers on solid ink bars, so in-world graphics keep the period's boxes.

### 1.1 The raster
- **Master:** 640 × 480, 4:3, square pixels.
- **Safe areas: SMPTE RP 27.3-1989** (approved 29 Mar 1989), with rounded corners:
  - action safe x 32–608, y 24–456, corner radius 115;
  - title safe x 66–574, y 48–432, corner radius 101.
- **Overscan.** Sets of the period overscan about 4–5 % per edge, up to 10 % on a badly adjusted set. Nothing that must be read goes outside title safe; crawls may run edge to edge.
- **Levels.** Colours stay broadcast-legal: bars are 75 %, large fields 75–85 %, and CG colours come from the VP-2's 512 (3 bits a channel).

### 1.2 Reading distance: the rule behind every in-world size
The camera's vertical FOV is 76° (`FrontRooms3DGame.cs:280`), and `Kit_CRTMonitor`'s face is 0.19 m tall for 480 raster lines. On a 1080-line display, one raster px is 0.274 ÷ d display px at d metres. A line reads once its cap height reaches about 10 display px, allowing for the tube's blur.

**Reading distance (m, 1080p) = raster cap height × 0.0274.** It doubles on a 4K display. `Kit_CRTTV`'s larger screen only helps.

| Tier | Raster cap height | Reads from | What may use it |
|---|---|---|---|
| FAR | ≥ 92 px | ≥ 2.5 m | One item per card: the price, the phone number |
| MID | ≥ 48 px | ≥ 1.3 m | Headline, script brand, station numeral |
| NEAR | ≥ 18 px | 0.5–0.9 m, walk-up and EXAMINE | Supers, CG lines, slate lines |
| — | < 18 px | never | Only parts of a logotype, seen as shape |

The floor of 18 is the VP-2's own smallest standard size (Helvetica Medium, 18 lines).

Cap heights per em, measured from the shipped files:

| Face | Cap height / em |
|---|---|
| Anton | 0.860 |
| Archivo Black (and Italic) | 0.688 |
| Yellowtail | 0.729 |
| Michroma | 0.750 |
| TeX Gyre Heros Bold | 0.729 |
| Courier Prime Bold | 0.580 |
| VT323 | 0.560 |

### 1.3 The spot in the player's language (world text W19, 2026-11-03; re-set 2026-12-09)
Red, 2026-11-03, 叙事设计 chat: "目前切换成不同的语言，应该游戏里比如说对应的广告，平面视觉的type应该也需要做对应的改变，也就是所有的diegetic narratives 需要adapt 语言的变化。" Then "全部按推荐" (`research/narrative/95_world_text_localization.md` §6): frame A, a dubbed film. The same American spot plays and only its words change. The voice stays English.
Red, 2026-12-09 10:37, localization chat (transcript aab41128, a plain human turn): "全部按推荐" to L1-L4 of `research/localization/README.md` §10.7. L1 lifts the graphic hold for the localization list; this spot is its row E10 (English in all nine languages in the game today, because the game still plays the one English file).

- **What changes.** The supers of cards 1–4, and the CG lines of the station states: STAY TUNED., the stand-by card, Thought For Today and the dealer tag's hours. Only cards 1–4 and the station ID are in the game's loop; the states are not in a normal run.
  - Strings come from the game's own tables (`Assets/Resources/Language/<lang>.txt`, 95 §5.4); on 12-09 they were unchanged since 11-03.
  - The store's logotype, the prices, the phone number, the proper names and the whole station ID card stay.
  - The sign-off pages have no translated strings yet; they are not on screen.
- **Generator.** `Tools/screens/ad_lang.py` writes `out/FrontRooms_Ad_03/<lang>/` (the loop mp4, cards, states), plus `lang_sheet.png` and `lang_fit.txt`. With `--stream DIR` it also writes each loop under the game's name, `FrontRooms_Ad_01_<code>.mp4` (below).
  - Same 16 s and cuts at 3/7/10/14 s, so 声音设计's S1 loop lines up.
  - Faces come from the repo (Period1990 and `Resources/Fonts`), except PT Sans for the Russian CG: `~/FrontRoomsVisualWork/iconography/fonts_world/ptsans/` (OFL, downloaded 11-10 by 平面视觉 for the signs; `FR_WORLD_FONTS` points elsewhere). The renders ship as pixels; no font enters the build.
  - A glyph a face lacks is reported as MISSING in `lang_fit.txt`; none on 12-09.
- **Faces per script.** Each word keeps its English role, place, colour and shadow.

| Role (English face) | Latin: de, fr, es, pt-BR | Cyrillic: ru | CJK: zh-Hans, zh-Hant, ja, ko |
|---|---|---|---|
| Headline (Anton) | Anton | Oswald Bold, emboldened 1.8 % | Noto Sans CJK Bold, 长体 85 %, emboldened 1.5 % |
| Supers (Archivo Black Italic) | Archivo Black Italic; Condensed Black Italic to fit | Libre Franklin Black Italic | Noto Sans CJK Bold, slanted 10° (斜体), emboldened 1.5 % |
| Flag (Archivo Black) | Archivo Black; Condensed Black to fit | Libre Franklin Black | Noto Sans CJK Bold, emboldened 1.5 % |
| CG Bold / Regular (Heros) | Heros; Heros Cn to fit | PT Sans Bold / Regular; PT Sans Narrow Bold to fit | Noto Sans CJK Bold / Regular, set solid |

- **Why these faces.**
  - A 1990 dub studio set local supers on a phototypesetter, whose lenses made condensed (長体) and slanted (斜体) settings of gothic.
  - CJK, Hangul and Cyrillic signage of the period used gothic (sans) faces (95 §4).
  - Libre Franklin is a period American grotesque (Franklin Gothic), and Oswald takes Anton's condensed role.
  - The CG is the station's Helvetica role, which on the signs is Heros; for Cyrillic the signs took PT Sans on 11-10 (`research/localization/WORLD_TYPE.md` §2), so the CG follows it (Roboto Condensed stood in until 12-09).
  - The CG lines go through the CG renderer in every script: no smoothing, scan-line steps, the 2-line edge and the 4-line shadow.
- **Weight of the CJK stand-ins (12-09).** Bold emboldened 3 % (11-03) closed the counters of dense characters (請 電 賣 倉 點 總) at 640 × 480: they read as white blots, worse through the tube. At 1.5 % the counters stay open and the supers keep their heavy telop colour. The 斜体 supers and the emboldening stay, as 平面视觉 asked on 11-03 (the ad's own voice).
- **Sizes and setting (`research/localization/WORLD_TYPE.md` §3, shared with the signs, 12-09).**
  - Latin and Cyrillic faces match the English cap height by their H.
  - A CJK em is the English cap ÷ 0.70 (the ideograph stands about 1.25 × the cap), set solid, with no tracking. On the CG too: `broadcast.CG_EM` sizes a CJK line by rule and places its ink's centre where the cap's centre would be.
  - A Latin token in a CJK line (90, 9, 3, $899) keeps the English slot's face and size on its baseline: Archivo Black Italic in the supers, Anton in the headline. Where the table puts a space between the CJK and the token, the gap is a quarter of the CJK em; where it puts none (ja 朝9時, ko 90일) the two meet.
- **Fit (§3 order).** A line wider than its slot first takes the narrower cut (Latin, Cyrillic CG), then 长体 down to 85 % (in a mixed line only the CJK runs), then a smaller size down to 75 %; never a cut. The card-4 line stays on one line while that fits at full size (English sets it on one line), else it breaks where the table does. A CG line takes the narrower cut before the next CG step (36, 30, 24); the three lines of the thought share one face and size.
  - Results are in `lang_fit.txt` (12-09): 153 lines, 6 narrowed, 2 shrunk, none over, no missing glyph.
  - Narrowed: the fr WAS line and the pt-BR card-4 line (Archivo Condensed Black Italic), the ru headline (长体 96.7 %), fr STAY TUNED. and PLEASE STAND BY (Heros Cn), ru STAY TUNED. (PT Sans Narrow Bold). Shrunk: ja STAY TUNED. and PLEASE STAND BY to CG 30 (states only; no CJK narrow cut on the CG).
  - The pink flag grows with its word but never past title safe (ru).
  - de and es loops are byte-identical to 11-03's: nothing in them needed a change.
- **Layout notes.** French has no NOW word (`$499 AU LIEU DE $899`), so its price stands alone. A WAS line too long to start where English did ends at title safe, and its strike follows the line.
- **The game's files (proposed to 游戏视觉 12-09, `briefs/visual.md`).** `Assets/StreamingAssets/FrontRooms_Ad_01_<code>.mp4`, `<code>` exactly `FrontRoomsLanguage.Language.Code`; English keeps `FrontRooms_Ad_01.mp4`. Each is a drop-in for Ad_01: 640 × 480, 30 fps, 480 frames, 16.000 s, H.264 Main yuv420p, tv range, tagged smpte170m / bt709 / bt709, no audio track. A staging folder for `fr land` (the nine files and fresh-GUID metas) is `~/FrontRoomsVisualWork/ad_system/ad_by_language/stream/`; 游戏视觉 lands it with its picker.
- **Why one video per language, not an overlay layer.** The supers are burned into the mp4: every card is a PNG, and `broadcast.py` cuts the loop from them.
  - **One video per language (chosen, landed 2026-11-03 17:16).** Our side is done; a changed string means re-running `ad_lang.py` (about half a minute for all nine) and landing again. It adds 9 files of 133–151 KB, about 1.28 MB, to the desktop and iOS builds; WebGL can leave them out. 游戏视觉 picks the file by language and falls back to English, which is a small change to the screen bank (one file name) plus its test. There is still one decoder, the picture matches the approved Ad_03 pipeline exactly (scan-line steps, edges, slants), and 声音设计's loop keeps its cuts.
  - **An overlay layer (not chosen).** We would ship a text-free loop plus a per-card layout spec for ten languages, and every script's face would have to reach the TV path. 游戏视觉 would have to build a runtime text compositor on the set: synced to the loop's clock at 3/7/10/14 s, drawing the CG's unsmoothed steps, edges and shadows, slanting and condensing CJK, and compositing in sRGB. That is days of work and risk, plus a texture update on every playing set.
  - **What the overlay buys.** Edits without a re-render, but these strings change rarely and a re-render takes a minute. An overlay pays only for text that changes while the game runs, which is why the off-air clock uses one (§3.6).
- **The runtime** (the current language only; WebGL stays English) is 游戏视觉's: `briefs/visual.md`, 2026-11-03 and 2026-12-09 (the file name above, picked by `FrontRoomsWorldText.AppliedCode` with English as fallback, as localization's E10 proposes).

## 2. Programme: the agency layer

Ad_02's settings (Red approved Ad_02 on 10-14), now named as local text styles. Sizes are raster px.

| Style | Face | Size | Track | Edge in the generator | Cap | Reads to |
|---|---|---|---|---|---|---|
| Ad / Programme / Phone | Anton | 132 | 0 | 3 outline + 6 shadow | 113.5 | 3.1 m |
| Ad / Programme / Price | Anton | 124, with the $ at 44 raised to the cap line | 0 | 3 outline + 5 shadow | 106.6 | 2.9 m |
| Ad / Programme / Brand Script | Yellowtail | 84 | 0 | 3 shadow | 61.2 | 1.7 m (read as shape) |
| Ad / Programme / Headline | Anton | 58 | 0 | 3 shadow | 49.9 | 1.4 m |
| Ad / Programme / Lead | Archivo Black Italic | 44 | 0 | 3 shadow | 30.3 | 0.8 m |
| Ad / Programme / Super | Archivo Black Italic | 31 | 0 | 3 shadow, or reversed on an ink bar | 21.3 | 0.6 m |
| Ad / Programme / Support | Archivo Black Italic | 28 | 0 | 2 shadow | 19.3 | 0.5 m |
| Ad / Programme / Flag | Archivo Black | 28 | +4 % | on a flag colour | 19.3 | 0.5 m |
| Ad / Programme / Brand Caps | Archivo Black | 20 | +40 % | none | 13.8 | logotype part only |

**Rules:**
- One FAR item per card.
- Supers sit on a full-width ink bar inside title safe, or carry a hard shadow, never a soft one.
- The $ (and cents, when used) is raised to the cap line at about 35 % of the figure size.
- **FRONT ROOMS FURNITURE's identity** is a 1990 lockup, never the game's logo: the 55° chevron mark (cream / pink / grey bands), the Yellowtail script and Archivo Black FURNITURE spaced +40 %.

## 3. Station: WTCZ-TV 61's CG and its states (was WXRM)

> **2026-10-22: the station is now WTCZ-TV 61** (city of licence FAIRVIEW). WXRM was a real call sign (WXRM-LP, NJ), so 叙事设计 renamed it under rule 11 (no real stations; `research/screens/30_screen_strings.md` v2.1, check record in `AD_TYPE_SYSTEM.md` §7.1). Red confirmed it on 10-22 in the 广告 chat. Older mentions of WXRM in this file mean the same fictional station. The game has shown WTCZ since 10:03 that day: 游戏视觉 swapped Ad_03 in (StreamingAssets `FrontRooms_Ad_01.mp4`, sha1 8bde2101).


### 3.1 How a 1990 UHF independent looked
Research: `station_1990/NOTES.md` §1.

- **The channel number is the brand.** Call letters come second: "TV 38", "Chicago 66", "Boston's movie station". No source shows "UHF" on screen, so WXRM never says it.
- **Legal ID** (47 CFR 73.1201, unchanged 1983–91):
  - the call letters immediately followed by the city of licence. Only the licensee name or the channel number may go between them;
  - visual-only IDs are legal;
  - required at sign-on, at sign-off and hourly at a natural break;
  - "TRI-COUNTY" and "STAY TUNED." sit outside that string. The city of licence is FAIRVIEW (叙事设计 v2.1), so the legal ID reads `WTCZ-TV 61 FAIRVIEW`.
- **No permanent corner bug.** The US networks adopted them in autumn 1993. **No corner time and temperature** either: in 1990 the time showed only over the off-air bars (WFLD 32, 1988–89). WeatherStar was cable only. The power-off "burn-in ghost of the station bug" is gone for the same reason.
  - The KTTV tape of 7 Dec 1989 (board AD-R3) shows the one exception: a FOX 11 logo keyed lower right during a news cut-in, and none over the movie. The game has no news, so no logo appears at all.
  - Corner marks on the archive tapes are the uploaders' ("31", "Stolen from 31 Rewind", "www.FuzzyMemories.TV"). They are not station bugs.
- **Off-air bars as aired** (WFLD, 17 Dec 1989; board AD-R2): the station logo keyed at top centre-right; the date `12-17-89` and a running clock keyed bottom right in a blocky, segment-style face. That face came from a time-and-date inserter, not the CG's Helvetica. Our v3.1 bars centred the call, time and date in the CG face. **v3.2 (2026-11-03) moves them to the WFLD layout (§3.6).** The inserter's face is drawn by the generator from the WFLD frames, so the font check found nothing to download.
  - **Since 2026-10-22 the in-game date and clock are live** (Red's live-clock rule, below in §3.4), so they can't be baked into the video. v3.2 therefore delivers two things: a bars plate (bars + logo, no date or time), and a keying spec for the runtime date and clock (face, size, position, tick). 游戏视觉's screen code keys them on the set. The public pieces (CAMPAIGN_PLAN B1, B3) are rendered video, so their clocks stay scripted.
- **Stand-by:** the ID slide or a text card with "TECHNICAL DIFFICULTIES / PLEASE STAND BY", silent or over a music bed, for 20–90 s. Sometimes a few seconds of bars or a frozen bumper come first.
- **Sign-off order:**
  1. the late movie;
  2. PSAs;
  3. Thought For Today;
  4. the sign-off notice (standards line, "mechanically reproduced", home reception, legal ID, return time);
  5. the anthem or "America the Beautiful" over scenic film;
  6. bars with time and date, or carrier off to snow.
- **Dealer tag:** the last 3–7 s of a 30-second spot: store name in the CG face (often in colour), address, town, a 7-digit phone number, then hours.

### 3.2 The character generator
A Chyron VP-2-class unit, the common local CG of the late 1980s.
- **Resolution.** 1,510 positions across × 482 scan lines, so type steps in whole scan lines down the screen.
- **Faces.** Helvetica Medium and Bold, the VP-2's standard faces. TeX Gyre Heros is the shipping stand-in (`FONTS_PERIOD_1990.md`).
- **Sizes on the real unit** (checked 2026-10-22 in the VP-2 Operator Handbook, p. 4-10 and the Font Library card; board AD-R3):
  - a VP-2 shipped with an 18-line Helvetica Medium and a 30-line Helvetica Bold;
  - the library lists Bold at 30, 44 and 58 lines, and Medium at 18, 30, 44 and 58;
  - a chip's size is "the number of vertical scanlines they occupy", so its cap height is smaller. My estimate for Helvetica is about 0.7 of the line count; not measured.
  - **Our ladder (§3.3) is not copied from the chips.** Its caps of 18–48 lines are set for reading at desk distance on a 0.19 m face. This is a deliberate departure, recorded here. Earlier text that called CG 30 and CG 18 "the VP-2's sizes" was wrong and has been removed.
- **Edges.** A 2-line black edge plus a 4-line hard drop shadow (Dubner's presets).
  - The VP-2 sets one edge type per character: none, single, continuous (a shadow out to X pixels across and Y lines down) or bordered. Its handbook example is continuous, X 2, Y 4 (Fig. 4-5).
  - Our edge-plus-shadow therefore follows the Dubner units, not the VP-2.
- **Colour.** 16 colours from 512. CG white is (219, 219, 219); CG yellow is (219, 219, 36).
- **No smoothing.** A cheap unit has no anti-aliasing. The generator renders at CG resolution and box-filters across only, so scan-line steps stay.
- **VT323 retires from the station layer.** It is a terminal face. The office monitors' face is Information Design's (D10).

### 3.3 Styles
Sizes are cap heights in scan lines.

**Figma stand-in:** Arimo, since Heros and Helvetica can't load in Figma. It is sized to Heros' em (cap 0.729), so line widths match the generator, and Arimo's own caps come out about 6 % shorter. Every CG node carries a 2 px black stroke (OUTSIDE) and the effect style **Ad / Station / CG Shadow**: a hard black shadow 4 px across and 4 px down.

| Style | Generator face | Lines (cap) | Figma size | Track | Reads to |
|---|---|---|---|---|---|
| Ad / Station / ID Numeral | Michroma (Eurostile-type logo face) | 72 px type, cap 54 | 72 | 0 | 1.5 m |
| Ad / Station / ID Call | Michroma | 40 px type, cap 30 | 40 | +8 % | 0.8 m |
| Ad / Station / CG 48 | Heros Bold | 48 | 65.8 | +4 % | 1.3 m |
| Ad / Station / CG 36 | Heros Bold | 36 | 49.4 | +4 % | 1.0 m |
| Ad / Station / CG 30 | Heros Bold | 30 | 41.2 | +5 % | 0.8 m |
| Ad / Station / CG 24 | Heros Regular | 24 | 32.9 | +6 % | 0.66 m |
| Ad / Station / CG 18 | Heros Regular | 18, the floor | 24.7 | +8 % | 0.49 m |

### 3.4 States (v3, in the dev generator and the Figma masters)

| State | Layout |
|---|---|
| Station ID | The 61 ring (the numeral now inside it; Ad_02's ran over it), WTCZ-TV, the CG 30 market line, and the legal ID `WTCZ-TV 61 FAIRVIEW` at CG 18 (47 CFR 73.1201 form) |
| Station ID, slogan | The same, with CG 36 "STAY TUNED." in CG yellow |
| Stand-by | The ID slide at 72 %, CG 36 "PLEASE STAND BY" over CG 24 "TECHNICAL DIFFICULTIES" |
| Thought For Today | The late card before sign-off: title at CG 30 in CG yellow, three lines at CG 24 (叙事设计 v2.1: THE STEADY WALKER / GOES FARTHER THAN / THE ONE WHO RUNS.) |
| Sign-off, page 1 | The ID slide at 60 %, `THIS CONCLUDES OUR` / `BROADCAST DAY.` at CG 30, and the legal ID at CG 18 |
| Sign-off, page 2 | The notice, six lines at CG 24 (the standards line, `WE RETURN AT 6 AM.`, `GOOD NIGHT.`) |
| Off air | **v3.2 (§3.6):** SMPTE EG 1-1990 bars (§3.5), the WTCZ-TV 61 logo keyed in the upper half, and the date over a running clock, bottom right, in a time-and-date inserter's face (v3.1 centred `WTCZ-TV 61` at CG 30, the clock at CG 48 and the date at CG 30). **In the game both are live:** the real time, and the real month and day in 1990 (weekday from the 1990 calendar; a real Feb 29 shows `02-28-90`, because 1990 has none and the date never runs ahead of the real one); the sign-off and bars play only between 02:00 and 06:00 local time. The v3.1 master and `states/bars_clock.png` show a sample (`2:00 AM`, `12-01-90`), as v3.2's previews do (`12-01-90`, `03:48:27`); neither is a fixed night. v2.1's fixed night of Friday 11-30-90 is retired (叙事设计, `30_screen_strings.md` §4.1, after Red's rule of 2026-10-22, 游戏视觉 chat: "…新的钟表是可以正常走动，并且呼应现实世界的时间的（…还有游戏里面的电脑等一系列有时间显示相关的设备的）") |
| Dealer tag | FRONT ROOMS (CG 36) / FURNITURE (CG 24, +20 %) in CG yellow; `RT. 41 AT MAIN ST.` and `FAIRVIEW` (CG 24); the phone number (CG 48); `OPEN 9 TO 9` (CG 24) |
| Power off | Dark glass only |

**Check:** VL287 (v3, 15 lines) and v3.1 on 10-22 (spec `W/screens_dev/spec/wtcz_v3.json`, 27 lines): all inside title safe, measured from the generator's own ink.

**Figma masters (v3.1):** ID 3227:7273, slogan 3227:7287, stand-by 3227:7295, Thought For Today 3499:7341, sign-off page 1 3227:7310, page 2 3499:7349, bars 3227:7322, dealer tag 3227:7352.

### 3.5 Colour bars: SMPTE EG 1-1990
Approved 28 March 1990, revising ECR 1-1978.

**Rows:**

| Row | Height | Pixel rows at 640 × 480 | Contents, left to right |
|---|---|---|---|
| Bars | 67 % | 0–321 | Gray, yellow, cyan, green, magenta, red, blue (75 %). Columns 0 / 91 / 183 / 274 / 366 / 457 / 549 / 640 |
| Reverse castellations | 8 % | 322–359 | Blue, black, magenta, black, cyan, black, gray |
| Bottom | 25 % | 360–479 | −I, 100 % white, +Q and black (each 5/4 bar wide), then the PLUGE in thirds under red, then black. Columns 0 / 114 / 229 / 343 / 457 / 488 / 518 / 549 / 640 |

**Levels, as a calibrated monitor shows them:**
- setup maps to 0;
- the 75 % bars are 191;
- −I is (0, 15, 61) and +Q is (34, 0, 94);
- the PLUGE −4 step sits at black and the +4 step shows at 11.

**Tone:** a steady 1 kHz, or silence. Never next to the alarm slate.

### 3.6 Off-air bars v3.2: the plate and the live key (2026-11-03)
**Files:** `Tools/screens/out/offair_bars/`, whose README is the request to 游戏视觉 (with a reference compose sketch). **Generator:** `Tools/screens/offair.py`. **Reference:** WFLD 32, 17 Dec 1989 (`frames/A1_wfld_bars_0125*.png`, board AD-R2).

**The plate** (`bars_plate.png`, `@2x`): §3.5's bars, byte for byte v3.1's, with the logo keyed in the upper half. There is no date and no time.
- The ID slide's ring and numeral at 0.66 (ring 112 px, numeral 47.5 px), then `WTCZ-TV` in Michroma at 26.4 px.
- Under it, the city of licence `FAIRVIEW` in Michroma caps at 13.2 px, tracked 1.14 em to the call letters' width.
- Call letters then city make the key a visual legal ID all night (47 CFR 73.1201), as WFLD's "WFLD · CHICAGO" was. Both strings come from 叙事设计's spec (`station_call`, `legal_id`).
- Cream with a 1.5 px black edge and a 3 px hard shadow. WFLD's key had about 1.4 px of edge and a 2–3 px shadow.
- Centred. WFLD's logo sat a little right of centre, but our ring lockup is symmetric, and off the axis it reads as misplaced.

**The inserter's face** (`clock_glyphs.png`, `@2x`): drawn by the generator, not set from a font, so nothing is downloaded.
- **Grid.** 3 × 5 blocks, one block 5 px × 5 scan lines, so a glyph is 15 px × 25 lines.
  - WFLD's block is 4 px × 4.2 rows at 448 × 336, or 5.7 × 6.0 at 640 × 480.
  - A 5-line block keeps WFLD's proportions (a 3-block gap between the rows) inside title safe and 4 lines under the castellations. A 6-line block would fit only with the row gap cut to 1.2 blocks.
- **Slant.** 6° (tan 0.105), one scan line at a time.
- **Glyphs, as aired.** '1' is one right-hand stroke. The middle bar of '3' stops short. '7' has a short hook under its bar. '9' has no tail. The colon sits low (block rows 3 and 5), at the left of its cell.
- **Cells.** Every character takes one 4-block cell (20 px), so the date's dashes line up with the time's colons. Ours reads `12-0 1-90 / 03: 48: 27`, as WFLD's read `12- 17-89 / 0 1: 25: 36`.
- **Edge.** Inserter white (219, the CG's white) with a 1-line black border. It is drawn at 1,510 positions across and box-filtered across only, like the CG (§3.2).

**The key** (`offair_key.json`), all at 1× (double for `@2x`):

| | Date row | Time row |
|---|---|---|
| Format | `MM-dd-90`: the real month and day in 1990; a real Feb 29 shows `02-28-90` | `HH:mm:ss`: local time, 24-hour, leading zeros (in the window 24-hour and 12-hour read the same) |
| First cell, top-left | x 413, y 364 | x 413, y 404 |
| Cells | 8 at a 20 px pitch; the 24 × 29 sprite goes at (x + 20 i − 2, y − 2) | the same |

- **Ink.** The clock is at x 412–572, y 363–430; the logo at x 223–418, y 65–247. Both are inside title safe (x 66–574, y 48–432).
- **Tick.** Read the clock every frame and redraw a row only when its string changes. Hard cuts, no blink.
- **Window.** 02:00–06:00 local time only (§3.4).
- **Compositing.** Composite in sRGB-encoded 8-bit values, never in linear light: out = plate × (1 − a) + rgb × a. Linear-light blending is what lightened the in-game S2 (§6).

**Not this line's call:**
- Sound in the window. The period's answer is a 1 kHz tone or silence, but the set is also the floor's sound beacon. 声音设计 and 系统设计 decide.
- Whether the sign-off pages play before the bars. The screen code decides.

## 4. Alarm slate (layout here; the face is Information Design's signage)

| Style | Face | Size | Track | Treatment | Cap | Reads to |
|---|---|---|---|---|---|---|
| Ad / Alarm / Slate | TeX Gyre Heros Bold, the placard's EGRESS face (Figma: Arimo at Heros' em, 46.0) | 46 | +6 % | EXIT green (199, 242, 148), phosphor bloom | 33.5 | 0.9 m |

From across a room the slate is read as an event: the cut to green. Its words are for walk-up.

**C09 = 1 (Red, 2026-10-22): screens do not join the warning language in v1,** so the slate stays a proposal. If it ever returns and the words must read at 2 m, the cap must reach 73, so size ≈ 100 with one line per card. That is a timing change for Information Design and 系统设计.

**Hard rules for the slate and anything alarm-like** (`analog_horror/NOTES.md` §1.7, §4). The FCC fines simulated alert tones even in obvious fiction: the Olympus Has Fallen trailer, $1.93M; ABC, $395K; ESPN, $147K in 2024.
- **Voice.** The slate speaks only for the building, never for a region or an authority.
  - No EBS/EAS/WEA words: "test", "not a test", "we interrupt", "civil emergency", "take shelter", "issued by".
  - No area lists, expiry times, seals or agency names, real or invented.
  - "STAY TUNED." stays on station IDs only.
- **Look.** No red EAS-style crawl, no WARNING banner, no Civil Defense triangle, no plain white-on-black EBS card, no phone alert look.
- **Sound** (with 声音设计). A period building bell or horn.
  - Never 853 / 960 Hz, 1050 Hz, data-burst chirps or the WEA cadence.
  - Never alarm effects sourced from YouTube.
- **Marketing.** The slate appears only inside a TV in game footage, under a burned-in title and fiction mark. Never full-screen, never the first frame, never a standalone loop.

## 5. Marketing (out of world)

The base faces only, re-derived per format. These settings come from the App Store chat's `~/FrontRoomsVisualWork/appstore/tools/captions.py` (landscape set, 10-14). Every value is base × u:
- u = frame height ÷ 1320 for landscape phone;
- u = frame height ÷ 1600 for 4:3 tablet;
- u = frame height ÷ 1440 for 16:10 Mac (2880 × 1800 gives u = 1.25: headline 148, line 72, tick 120 × 5). Reviewed and approved 2026-10-15.

| Style | Face | Size | Colour | Setting | From the base |
|---|---|---|---|---|---|
| Ad / Market / Headline | Bayon | 118u | paper #F4F1E8 | caps; +3 %; one line, never wrapped | P1 Title (88 at 1080, so 107.6 at 1320) +10 % for phone viewing |
| Ad / Market / Line | Source Serif 4, opsz 20 | 58u | paper #F4F1E8 | one sentence, one line | P1 Statement (50 at 1080, so 61 at 1320) × 0.95 |
| Ad / Market / Tick | rule, 96u × max(3, 4u) | — | #F4DF3B | its top 30u above the headline's ink top | the deck's yellow chip, reduced to a rule |

**Layout:**
- The stack sits at x = 128u.
- The line's ink bottom sits 112u above the frame bottom.
- 26u from the headline's ink bottom to the line's ink top.

**Scrim:** #0E0E0D, alpha 0 down to 52 % of the frame height, then 0.72 × t^1.6 to the bottom. It never runs under the logo.

**No chips.** A solid chip with paper Bayon is the game's UI (TAP TO START).

**Open with Red:** Codex's 10-10 portrait screenshots use Anton + Crimson Pro, the in-world faces, and are probably still live in App Store Connect. The App Store chat and I recommend the landscape set.

**Campaign rules** (`inworld_ads`, `analog_horror` and `args_channels` NOTES):
- **Ordinary in-world spots** (a furniture ad, a station ID) may run unbranded, as Stranger Things 3's 1985 Starcourt Mall spot did. A caption line or end slate ties them to the game.
- **Anything alarm-like, glitched or takeover-like** carries a burned-in "FRONTROOMS · a video game · fiction" mark on every frame. The mark must survive 9:16, 4:5 and 1:1 crops.
- **Each spot sells one real mechanic,** as Portal 2's Investment Opportunity ads and Fallout 4's S.P.E.C.I.A.L. films do.
- **In-world numbers** come only from 555-0100–0199. No 800 or 900 numbers and no URLs on 1990 screens.
- **IP distance.** WXRM is broadcast TV. Stay out of Kane Pixels' camcorder and Async grammar and Local 58's seals. Never use "the Frontrooms" in its Backrooms-lore sense in copy.
  - Kane Pixels' Async story is set partly in 1990, and its episode 25, "Everything Must Go" (18 Aug 2026), has a furniture-store set: Cap'n Clark's Ottoman Empire (印刷与演示, track C §1.7).
  - FRONT ROOMS FURNITURE therefore stays a 1990 *local broadcast* advertiser: agency layer, station CG, dealer tag. Never camcorder or found footage of a store set, and never that episode's title, which the narrative chat had already dropped.
  - **A24's *Backrooms* film campaign already ran our format** (Apr–May 2026; ARGNet, 27 May 2026; 印刷与演示 track A §4.3).
    - It opened with a grainy *local furniture-store TV commercial*, "Cap'n Clark's Ottoman Empire", with a fax icon by its number.
    - Faxing the number printed store flyers dated 17–18 May 1990, then pointed to a 1991 BBS. A24 sells the store's tee.
    - So a 1990 local furniture spot on a TV in a Backrooms-like room now reads as a riff on A24, even though ours came independently from the same Oshkosh furniture-store origin.
    - **Rules until Red decides:**
      - no fax, BBS or retail-flyer endpoints;
      - any phone or paper endpoint speaks for the building (EGRESS, fire safety, building management), never for the store;
      - public pieces lead with WXRM's station identity and the building's voice, not the furniture spots;
      - whether FRONT ROOMS FURNITURE changes category is Red's call, with the narrative chat.

## 6. Logo and wordmark usage

**The relay S rule (Red, 10-08):** each echo S fades from the background into the logo's ink. S1 reaches full ink from a stop at 0.15; S2 reaches 25 %.

**Versions by background (Red's, in Figma):**
- white on black: the game SVGs and icon 2687:10459;
- black on white: 2235:44;
- white on yellow: 2687:10454;
- yellow on black, with an opaque black start: 2687:10464;
- photo or pattern: a transparent start, 2687:10469.

**System screenshots: the watermark (Red, 2026-10-22, via 平面视觉: "以后所有这种图片，首先需要打上Frontroomsss的这个logo水印，然后有一个固定格式").** It applies to verification images and comparison grids; the ad and broadcast art, promos, store media and Figma boards are exempt. Make them with the shared tool `W/tools/shotframe/shotframe.py` (spec `SHOT_FORMAT.md`), never with hand-drawn captions.
- The white version sits on the ink header band, at the right end, never over the evidence.
- The echoes start transparent, so they fade from the band: S1 to full ink, S2 to 25 %.
- The letters are as tall as the title's caps, measured on the ink, not the PNG canvas. The tool already crops the logo's transparent padding when it loads it (`shotframe.py` `_logo()`, line 47). 平面视觉 measured 42 px letters against 42.3 px caps (10-22). My earlier note that the padding made the letters about 25 % short was wrong: I had measured the raw asset, not the tool's output.
- Clear space: at least half the letter height between the logo and the title or chip (`SHOT_FORMAT.md` §4).
- Keep at least half the letter height clear between the logo and the title or chip.

**Video (Red, 10-14):** the 16:9 master's lockup, centred, with height = frame height ÷ 7.5.

**Compositing:** composite in display (gamma) space, as Figma does. Unity's linear-light UI lifts S2 to about 50 %. Video uses signal-space compositing; the promo's `_SignalDecode` is the reference.

**Never:**
- flip the ramp;
- run S2 to full ink;
- use the white version on a light ground;
- add outlines or glows;
- put the game's logo inside the 1990 world.

**Audit, 2026-10-15** (all 17 instances on page 2099:76):
- The questionnaire chip had S2 at 100 %. 系统设计's nine SD sheets are fixed and verified. The playtest form v1 (2946:7087, now in 印刷与演示's section) keeps the old chip as history; v2 (3207:7280 canary, 3227:7424 white) uses Red's light-paper lockup and passes.
- Everything else passes.

**Adopted (Red, 2026-10-22, in the 平面视觉 · 广告 chat: "C09 选 1，其余全部按推荐"):**
- Portrait video: lockup width = 0.72 × frame width.
- Clear space ≥ 0.5 × lockup height.
- Minimum lockup height: 12 px on screen, 4 mm in print.
- **The in-game title's relay S, measured 2026-10-22 (VL419, Figma 3630:7752; clone proj_s2meas, main db790e30).**
  - The game blends UI in linear light (Linear colour space), so the echoes read brighter than in Figma. Over the title scene: S2's far end shows **42 %** in game against the designed 21 % (25 % sits at the viewBox edge), and S1 mid-ramp 55 % against 39 %.
  - **Proposed fix (waits for Red):** gamma-corrected stops in the in-game SVGs only (`Assets/Resources/Brand/FrontRoomsLogo_S1.svg`, `_S2.svg`). The master logo files, print and Figma keep the rule's stops.
    - S1: (0.15, 0), (0.3625, 0.134), (0.575, 0.326), (0.7875, 0.614), (1, 1).
    - S2: (0, 0), (0.25, 0.023), (0.5, 0.047), (0.75, 0.070), (1, 0.088).
    - Simulated in the same run: S2's far end 21.5 %, S1 mid 39.4 %. The stops suit the title's dark wall, which is the only place the in-game logo is shown.
  - **Snapshot builds show the S flat (found the same day).** A `-nographics` batch import leaves the gradient atlas uninitialised (0xCD), so both S render as a flat ~49 % white.
    - Affected: `W/proj_build`'s Library, and the Alpha player 20261022-1330 (3 × 64 KB of 0xCD in `resources.assets`).
    - Not affected: Red's project and the iPhone build folder.
    - Fix: re-import the brand SVGs with graphics (`W/ad_system/s2_measure/FrontRoomsSvgReimport.cs`, tested). It was handed to App Store · 构建; a rebuild needs Red's yes.

## 7. Decisions and open items

**Answered, Red, 2026-10-22, in the 平面视觉 · 广告 chat: "C09 选 1，其余全部按推荐":** C09 = 1 (no screens in the warnings in v1); Ad_03 approved; WTCZ confirmed; A24 option 1; the tube look after the Alpha (requested from 游戏视觉); the 12 downloads approved; no rented phone line; the logo size rules adopted (§6).

**Rule, Red, 2026-10-22 14:17, in the 游戏视觉 chat:** every clock and every device that shows a time runs on real-world time. For this system: the in-game off-air date and clock are live and keyed at runtime (§3.1, §3.4); today's in-game loop (Ad_03) shows no time, so nothing on screen changes now; the public B1/B3 clocks stay scripted.

### 7.1 Call-sign checks for the WXRM replacement (2026-10-22, 平面视觉 · 广告)

**Method.** FCC query pages on transition.fcc.gov, with a prefix match on the call (so `-LP`, `-TV`, `-FM` and similar suffixes are included):
- `fmq` covers FM, LPFM and FM translators;
- `amq` covers AM;
- `tvq` covers full-power, Class A, LPTV and translators.

Each URL is `https://transition.fcc.gov/fcc-bin/<fmq|amq|tvq>?call=<CALL>&list=4&size=9`. A web search covers other or recent uses. **Current records only:** 1990 assignments were not checked.

| Call | FCC result | Other or recent use | Verdict |
|---|---|---|---|
| WXRM | FM: **WXRM-LP**, Cape May Court House NJ, facility 197239, licensed 2017 | — | taken |
| WZRM | FM: **WZRM** 97.7, Brockton MA, facility 19633 | — | taken |
| WQRM | AM: **WQRM**, Duluth MN, facility 74191 | — | taken |
| WJRM | AM: **WJRM** 1390, Troy NC, facility 43632 | — | taken |
| WVRM | 0 records in FM, AM and TV | Fairmont WV AM 1490 was WVRM from 3 Aug 2025 to 25 Feb 2026 (Wikipedia "WBKE (AM)"). A Montclair NJ micro station calls itself WVRM. A licensee company is named "WVRM, Inc." (NJ) | not clean |
| WTCZ | 0 records (WTC* prefix: FM, AM, TV) | none found ("WTCZ" exact; near misses KTCZ, WZTC only) | **clean** |
| WTCU | 0 records (WTC* prefix: FM, AM, TV) | none found ("WTCU" exact; near miss WUTC only) | **clean** |
| WTCP | 0 records (WTC* prefix) | not web-checked; "TCP" also reads as the network protocol | clean but not preferred |
| WFRP, WFRJ | 0 records (WFR* prefix) | not web-checked; WFRV-TV is in Green Bay WI, near the founding photo's region | avoid |

"TC" = Tri-County, the station's market line. The name itself is 叙事设计's call; the strings follow `research/screens/30_screen_strings.md`.

- **WXRM's name.** WXRM-LP is a licensed low-power FM station: Cape May Court House, NJ, South Jersey Christian Academy, facility 197239, licensed 2017. No TV station holds WXRM.
  - In-game use is low risk.
  - A public campaign would point players at a real school's station.
  - The real channel 61 of the period was WTIC-TV, Hartford.
- **Strings for the narrative chat:**
  - a city of licence;
  - the off-air time and date;
  - the sign-off notice and Thought For Today;
  - the dealer tag's town.
- **Adoption.** v3 replaces Ad_02's station card and adds the new states. Red approves; then the generator moves into `Tools/screens` and 游戏视觉 swaps the StreamingAssets file.
