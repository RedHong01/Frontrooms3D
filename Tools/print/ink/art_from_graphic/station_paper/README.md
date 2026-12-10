# Station paper: Prop_StationPaper_A and the STAIR KEY plate (平面视觉)

The security desk's paper in one 4096 × 4096 atlas, 4 × 4 cells in the order of `_station_common.py`'s `PAPER_CELLS`: the visitor register (two pages), the tent card, the NIGHT DESK log (DAR), the key sign-out sheet, the KEY CONTROL card, the phone list, four notices, the POST ORDERS spine and a blank sheet. The STAIR KEY plate is `Prop_StationKeyPlate_A.png`.

| File | sha1 | Into |
|---|---|---|
| `Prop_StationPaper_A.png` | a43c16c4… (RT7, 12-09) | `Prop_StationPaper`, 4096², sRGB. Paper is white: keep the material's `_BaseColor` #DCD8CC as the tint |
| `Prop_StationKeyPlate_A.png` | 42d6785e… | `Prop_StationKeyPlate`, 2048 × 1024, sRGB, decal UVs over the 0.30 × 0.10 plate; it carries its own colours (cap #2B2925, core #E2DDCF), so the material's `_BaseColor` is white |
| `date_slots.json` | 3b3f258e… | the three live date slots (below) |

- **Each cell is stretched into its square.** The kits map the whole cell onto the quad, so the art looks squashed in the atlas and right on the prop.
- **Dates.** The first row of the register and of the sign-out sheet, and the DAR's date field, are empty: those dates follow the live clock (`research/station/01_research.md` §6). `date_slots.json` gives the three slots; the game draws MM-DD-90 there (`Assets/Resources/Surfaces/Textures/Prop_StationPaper_Dates.json`, `Tools/lookdev/gen_station_paper_dates.py`) on texels that every language's atlas keeps equal to English.
- **Plate type:** `STAIR KEY` cap 26 mm, the warning line cap 11 mm; on the 688 px/m reference the warning reaches 12 px at about 0.63 m (up close and in EXAMINE), line 1 at about 1.5 m.
- **Words.** English as signed by 叙事 (BS10, 10-31; `research/narrative/80_form_and_station_paper_signoff.md` §3); the languages' words from `research/narrative/95_world_text_localization.md` §5.3 and the game tables, which win (`words95.py`).

## The tent card (RT7, 12-09)

教程设计 re-planned the reception's first beat after Red moved the reception terminal behind the counter: the card on the visitor's ledge no longer says PLEASE SIGN IN, it points behind the desk. Its words are the tables' row `AFTER HOURS · SIGN IN AT THE TERMINAL BEHIND THE DESK →` (all nine tables since 12-09 12:52), read live; English is the key, a placeholder of 教程设计's, and the nine rows are unsigned drafts (zh-Hans 教程设计's). A row that changes stops the build until its break points are marked again in `TENT_BREAKS` (each row's sha1 is there).

- **Two parts split at " · "**, which is not printed: the head (AFTER HOURS) on a smaller line above, cap 8.2 mm tracked 0.8 mm; the instruction below, cap 11.0 mm tracked 0.5 mm, in phrase lines (English: SIGN IN / AT THE TERMINAL / BEHIND THE DESK →); line pitch 1.5 caps, head to first line 1.75 caps, CJK × 1.18. The arrow ends the last line and points right: to the visitor's right, the counter's open east end.
- **The arrow is constructed** at the line's own upright stem: a shaft and an open 90° head, every end square to its stroke, 1.20 × the letter height long, its head 0.86 × high, centred on the capitals (CJK: on the line's ink band). The faces' own U+2192 are lighter (Heros Bold 67 %, Cn Bold 70 %, Noto Sans CJK 79-81 % of the stem; Heros's sits on the math axis) and PT Sans has none, so one arrow serves all ten cards.
- **Fitting, WORLD_TYPE §3:** one face, one width and one size for the card's lines: Heros Bold (ru PT Sans Bold; CJK Noto Sans Bold) in as few lines as hold it at full width (at most English's three), else the condensed cut, else narrowed (85 % at most, the least narrowing), else smaller; lines break only between phrases (no article, preposition or a word that belongs to the next at a line end, no single Korean syllable); the frame (6 mm in, 0.8 mm) and the 176 mm measure are English's of 11-03, and the block keeps 6 mm inside the frame top and bottom. Latin and Cyrillic lines are kerned with their face's GPOS pairs (`faces/HeadKerning.json`).
- **Set (12-09):** en, de, pt-BR, ru three lines at full width; fr Heros Cn Bold at 96.3 %, es at 91.0 % (three lines); zh-Hans, zh-Hant, ja, ko two lines at full width. The fit log names every line, its face, width and room.
- **Both leaves.** `Kit_TentCard` maps this cell on both outer leaves with u running the same way, so from behind the desk the card reads mirrored (游戏视觉's kit; README of the work folder, RT7).

## Languages

`build_atlas_lang.py <out dir> <lang> [fit log]` keeps every cell, rule, hand and slot and changes the words. The faces are SIL OFL 1.1 or (TeX Gyre) the GUST Font License, except the English hand, Rock Salt (Apache 2.0, in game since 10-30); they are read from outside the repository and only baked pixels enter it (Nanum Pen Script's licence reserves the name Nanum for modified fonts: none is made, the face is read as it is).

| | Heads, R1/R3 | Typed, R2 | Hand, R4 |
|---|---|---|---|
| en, de, fr, es, pt-BR | TeX Gyre Heros Bold, Cn Bold | Courier Prime | Rock Salt, a blue ballpoint line |
| ru | PT Sans Bold, Narrow Bold | PT Mono with its plain zero (a cut) | Caveat 400 |
| zh-Hans | Noto Sans SC 700 | Zhuque Fangsong on a lead-type typewriter's grid | Long Cang |
| zh-Hant | Noto Sans TC Bold | Noto Serif TC on the same grid | LXGW WenKai Mono TC Light, initials and figures in Caveat |
| ja | Noto Sans JP Bold | Noto Serif JP as a word processor prints it | Yomogi, its own initials and figures (12-09) |
| ko | Noto Sans KR Bold | Noto Serif KR as a word processor prints it | Nanum Pen Script, its own initials and figures (12-09) |

CJK em = the Latin cap ÷ 0.70, no tracking. Every typed stem is laid on to Courier Prime's (0.126 cap) and every hand to Rock Salt's ballpoint line (0.072 cap plus the 1 px stroke the English hand lays on; zh-Hans since RT7, before it 0.087). The language atlases live outside the repository in `~/FrontRoomsVisualWork/iconography/station_paper_lang/out/<lang>/`; 游戏视觉 packs them (`Tools/lookdev/pack_world_text_patch.py`, or a full copy).

**The ja and ko hands (12-09).** Each writes its own initials and figures, one writer's hand a line (214号室, 第3倉庫, 階段A; 214호, 3번 창고, 계단 A). Yomogi (pen 0.0417 em) sets its Latin in half-width cells and its period at the left of its cell, so the period is closed up to its ink, its own left bearing either side (`HAND_CLOSE`): T.R., not T. R. Nanum Pen Script (pen 0.0617 em) draws its Hangul at 0.61 of its em, where the other hands' characters fill 0.77-0.89, and its figures and capitals 0.124 em above its baseline: it is drawn at 1.38 × the em, so its Hangul stand 0.85 em as Yomogi's kana and kanji do (1.21 × the cap; at the rule's em they would stand 0.88 × the cap, under the English capitals), and set down 0.124 of its own em onto the line (`HAND_EM`, `HAND_DROP`). A Korean word space is half an em (`HAND_SPACE`, WORLD_TYPE §3). Until 12-09 the two hands were interim (LXGW WenKai Mono TC with Caveat figures; Noto Sans KR Regular) and were never packed.

## Rebuild

```
PY=/Users/redwang/FrontRoomsVisualWork/venv/bin/python          # Python 3.9 with Pillow 10.4 and numpy (the user site)
/usr/local/bin/python3 -I -B make_face_cuts.py                  # fontTools Python: the cuts and the kerning, into W/.../station_paper_lang/faces/
$PY -I -B build_atlas_lang.py <out dir> en [fit log]            # English: Prop_StationPaper_A.png (this file), date_slots.json, the plate
$PY -I -B build_atlas_lang.py <out dir> <lang> [fit log]        # de fr es pt-BR ru zh-Hans zh-Hant ja ko
$PY -I -B check_slots.py <English atlas> <language atlas> ...   # the live date slots equal English texel for texel
/usr/local/bin/python3 -I -B check_coverage.py                  # every character in the face that sets it, in a glyph with ink, all ten languages
```

`-I` because faces outside the repository are opened; each script adds the user site itself. `make_face_cuts.py` writes its cuts (half-width Noto Serif JP and KR, PT Mono with its plain zero) and the head faces' kerning to the work folder, never here: no font file enters the repository. The English atlas is drawn by `build_atlas_lang.py en` since RT7; `build_atlas.py` is the 10-30 English generator, kept as BS7's record, and still draws PLEASE SIGN IN. `plate_lang.py` draws the languages' plates (in game since 11-03).
