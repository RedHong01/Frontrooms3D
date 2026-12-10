# First-room signs: hand-off to 游戏视觉

> Repo copy of `~/FrontRoomsVisualWork/info_type/stair_signs/out/first_room/README.md` (2026-10-22 16:4x, 平面视觉 · 信息设计). Relative paths below are relative to that W folder, where the generator `stair_signs.swift` and the art live. Edit the W file, then re-copy.

From 平面视觉 · 信息设计, 2026-10-22.
- Strings: 叙事设计, `narrative/40_floors_exit_tutorial_strings.md` v1.2 §9, after Red's "按推荐，第一个房间选方案 1" (叙事设计 chat, 15:2x).
- Faces and lettering: this line. 游戏视觉 mounts them.
- Generator: `../../stair_signs.swift`, the same system as the stair plates.

To re-bake:
```
cd ~/FrontRoomsVisualWork/info_type/stair_signs && swiftc -O stair_signs.swift -o stair_signs && ./stair_signs out 0 firstroom
```

## 1. `business_hours`: the door plate

| | |
|---|---|
| Text | `THIS DOOR TO REMAIN` / `UNLOCKED DURING` / `BUSINESS HOURS` |
| Rule | UBC 1991 §3304(c) exception 1 (叙事's source P01): a durable sign on or beside the main exit door, letters at least 1 in high on a contrasting background |
| Size | **18 × 6 in (457.2 × 152.4 mm)**, corner radius 3.2 mm |
| Type | TeX Gyre Heros Bold, caps 1 in (25.4 mm), tracking +0.02 em, three lines centred, 0.5 in between lines. Ink widths 410.6 / 353.6 / 322.7 mm |
| Colour | Pale, like the other door notices: white cap (236, 234, 228), letters engraved through to the black core (29, 28, 26) |
| Build | Two-ply engraved plastic, 1.6 mm thick. Letters 0.3 mm deep, 45° bevel 1.0 mm showing the black core, no screws (adhesive on a door leaf) |
| Mount | **Moved 2026-10-22 (FD-b layout, A26 B3c; 叙事 40 §9 11a6cf2e):** on the latch-side liner wall beside door D, room side, plate centre 1525 mm above the floor. Its door-side edge sits 50–100 mm from the frame's outer edge, so it reads as the door's notice (UBC: "on or adjacent to" the door). It needs at least 560 mm of clear, flat wall from the frame's edge (457 mm plate plus the gaps); nothing tall within 50 mm of its far edge. Fixed with adhesive, like the door plates. The art is unchanged. If the liner wall is narrower than 560 mm, send me its width: the code's 1 in letters can't fit a narrower plate, so we would look at another spot instead |

**Size approved by Red: "457 毫米可以，就按这个尺寸" (信息设计 chat, 2026-10-22 15:33).** Why 457 mm and not your 305 mm limit: The code's 1-inch letters make the longest line about 411 mm wide in Bold. At 305 mm the text breaks into four or five choppy lines, or the letters drop below the code minimum. On a standard 914 mm (36 in) leaf, the 457 mm plate leaves about 228 mm on each side. The size is final; no fallback is needed.

Files:
- `business_hours_albedo.png`;
- `business_hours_height.png`: grey 255 = 3.2 mm off the leaf. The plate face is 1.6 mm (128) and the letters 1.3 mm (≈104); the bevel is stepped, then blurred 0.3 mm;
- `business_hours_mask.png`: white = the engraved letters, smoothness about 0.25;
- all at 4 px/mm, 1832 × 612 px (rounded up to a multiple of 4).

## 2. `security_letters`: the desk-front letters

| | |
|---|---|
| Text | `SECURITY` (one name for one thing: the placard says SECURITY DESK; never LOBBY or STATION) |
| Choice | Individual flat-cut letters, not a plate. Pin-mounted metal letters in a Helvetica-family face were the 1980s–90s lobby and reception look, and they read better under the set's light |
| Type | TeX Gyre Heros Bold, caps 4 in (101.6 mm), tracking +0.06 em. Ink 758.4 × 104.9 mm. The baseline is 1.67 mm above the ink bottom, because S, C and U overshoot. (The "900 × 120 mm limit" once written here had no source on file; since 2026-12-09 the copy area is 70 % of the 1.90 m fascia between the gables, 1.33 m: the nine-language section below.) |
| Material | Aluminium 1/4 in (6.35 mm) thick, satin brushed finish with a horizontal grain, square cut edges |
| Mount | Pin-mounted 1/2 in (12.7 mm) off the fascia, so each letter casts its own small shadow. Centred on the counter's front fascia, facing the entry door, baseline about 750 mm above the floor (cap top about 852 mm on a 1.07 m fascia) |

Files:
- `security_letters.svg`: one path per letter (`L1_S` … `L8_Y`), in mm, y down, viewBox = the word's ink box. Extrude each path 6.35 mm;
- `security_letters_mask.png`: white = metal, 4 px/mm, 3036 × 420 px; for a decal stand-in or a check;
- `layout.json`: every size above, plus each letter's ink box in mm from the word's left ink edge and the baseline.

## Check

Once they're mounted in the first-room blockout, send me lit frames:
- the plate at about 1 m and 3 m;
- the letters from the entry door.

I check legibility and the metal-on-fascia contrast. If a mount number changes, send the delta and I'll re-bake.

## World text: W10 in nine languages (2026-11-03)

- **What and why:** the BUSINESS HOURS plate follows the language (Red 11-03, `research/narrative/95_world_text_localization.md`). 平面视觉 pointed out that the plate art in main is this line's, so W10 is localized here.
- **Where:** `Resources/WorldText/<code>/Surfaces/Textures/Prop_PlateBusinessHours_{A,N,S}.png` for all nine languages, at the base size (1832 x 612). Package `W/apply/world_text_w10_business_hours`, LANDED 11-03 18:2x.
- **Words:** each table's row (95 §5).
- **Line breaks** (this line's; signed by 叙事 11-03 18:3x, pt-BR re-broken by them):

| Language | Rows |
|---|---|
| zh-Hans | 营业时间内 / 此门不得上锁 |
| zh-Hant | 營業時間內 / 此門不得上鎖 |
| ja | 営業時間中は / 施錠しないこと |
| ko | 영업시간 중 이 문을 / 잠그지 마십시오 |
| de | DIESE TÜR WÄHREND / DER GESCHÄFTSZEIT / NICHT VERSCHLIESSEN |
| fr | CETTE PORTE DOIT RESTER / DÉVERROUILLÉE PENDANT / LES HEURES D'OUVERTURE |
| es | ESTA PUERTA DEBE / PERMANECER SIN LLAVE / EN HORARIO COMERCIAL |
| pt-BR | ESTA PORTA DEVE / FICAR DESTRANCADA / NO HORÁRIO COMERCIAL (叙事 18:3x: NO stays with its noun, as in es) |
| ru | В РАБОЧЕЕ ВРЕМЯ / ДВЕРЬ НЕ ЗАПИРАТЬ |

- **Type** (`research/localization/WORLD_TYPE.md` §3, shared with 平面视觉):
  - CJK: body = the 1 in cap / 0.70, no tracking, 1.3 em apart.
  - Latin: the English 1 in cap, 0.5 in apart. A notice of equal rows takes one face, so the whole block is in Heros Bold Condensed when any row overruns in Bold. fr's first row is at 25.2 of 25.4 mm (the last resort).
  - ru: Roboto Condensed Bold until PT Sans is allowed.
- **Textures:** A is the plate's albedo. _N and _S follow 游戏视觉's `make_station_surfaces.py` derivation (height to normal by central differences; smoothness 0.45 on the face, 0.25 in the letters). `W/info_type/stair_signs/world_bh.py` replays it, and on English it reproduces main's three textures exactly.
- **Record:** VL496 (`images/vl496_w10_business_hours_9_languages.jpg`).

## W11 desk letters in nine languages (2026-12-09, audit E01)

*Red, 2026-12-09 in the localization chat (transcript aab41128, plain user turns): 10:37:36 "全部按推荐" to L1 (the graphic hold lifted for the localization list, reception first), 11:18:01 "三条美术线都开工". The words are 叙事设计's, 95 §5 desk row; the faces and sizes WORLD_TYPE §2–§3.*

| Code | Word | Face | Ink (mm) | Baseline above the ink bottom (mm) | Pieces | Studs |
|---|---|---|---|---|---|---|
| zh-Hans | 保安 | Noto Sans SC Bold | 279.6 × 137.2 | 0.44 | 4 | 7 |
| zh-Hant | 警衛 | Noto Sans TC Bold | 282.9 × 136.7 | 0.29 | 10 | 13 |
| ja | 警備 | Noto Sans JP Bold | 282.6 × 137.2 | 0.73 | 9 | 12 |
| ko | 경비 | Noto Sans KR Bold | 244.0 × 134.8 | 0.29 | 4 | 8 |
| de | SICHERHEITSDIENST | Heros Cn Bold at 99.5 % | 1329.4 × 107.0 | 2.69 | 17 | 34 |
| fr | SÉCURITÉ | Heros Bold | 752.7 × 130.0 | 1.67 | 10 | 18 |
| es | SEGURIDAD | Heros Bold | 888.1 × 104.9 | 1.67 | 9 | 18 |
| pt-BR | SEGURANÇA | Heros Bold | 955.1 × 135.2 | 31.92 (the Ç's cedilla) | 9 | 18 |
| ru | ОХРАНА | PT Sans Bold | 567.1 × 105.7 | 2.03 | 6 | 12 |

- **Size.** Latin and Cyrillic keep the English letters' 4 in cap and +0.06 em. CJK and Hangul: em = cap ÷ 0.70 (the ideograph about 1.29 × the cap), no tracking, the reference ideograph's ink bottom (国, 回 …) on the baseline, as the plates set it.
- **Fit.** The counter front is 1.90 m between its gables (survey `W/info_type/localization/survey/A_fascia.md` §1c). The copy may take 70 % of it, 1.33 m, centred where SECURITY is (x 9.875, baseline 0.75 m). Only German runs past it in Heros Bold (1576 mm); by WORLD_TYPE §3 it takes Heros Cn Bold (1336 mm), then the widest 0.1 % narrowing that fits, 99.5 %: 1329.4 mm, 285 mm clear of each gable. No shorter word or smaller size was needed.
- **Pieces and studs.** Each character is cut as its separate aluminium parts (an outline with its counters, an accent, each part of a CJK character). Each part is held by Ø 3 mm pins behind metal, at least 3 mm from every edge: two on a part 40 mm or taller (one in each half), one on an accent; none needed a thinner pin. The English kit's hard-coded studs suit SECURITY only (11 of its 16 sit in open counters, LOD0).
- **Files** (one folder per language, `W/info_type/localization/security_letters/<code>/`): `security_letters.svg` (absolute M L C Z, overlaps removed, quadratics raised to cubic, the English format), `layout.json` (the baseline, every letter's box, its pieces and studs), `mask.png`. Generator: `build.sh` (`letters.swift`, which reproduces the English SVG exactly, then `studs.py`).
- **Hand-off:** 游戏视觉 builds `WorldText/<code>/Props/Models/Kit_SecurityLetters` copies and a follower; their kit script reads the baseline and studs from `layout.json` under the contract `W/apply/security_letters_world_contract/` (inert for English).
- **Sheet:** VL562 (`images/vl562_reception_letters_nine_languages.jpg`): the counter front to scale in each language, and the word as a 1080p player reads it from the start door (7.6 m) and 4 m in.
