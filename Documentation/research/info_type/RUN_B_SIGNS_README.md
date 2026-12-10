# Run! B sign faces: 平面视觉 · 信息设计's answers (hand-off to 游戏视觉)

2026-10-31. Ask: `research/room_visuals/run_b_production/62_for_graphic.md` (routed by 平面视觉). The file paths are 游戏视觉's (`Assets/Resources/Surfaces/Textures/`): 游戏视觉 swaps files in place, with the same GUIDs.

| File | Answer |
|---|---|
| `Run_UnitLegend_A.png` (LIVE) | **New final face, in this folder.** 1024 × 1024 sRGB, no alpha; the same atlas and the same wording. See below |
| `Run_PlateNotice_A.png` | **Stand-in approved as is.** ANSI Z35.1 NOTICE layout; the header blue stays UNVERIFIED, as you noted |
| `Run_PlateElectrical_A.png` | **Stand-in approved as is.** The letters are pre-widened for the 10 × 7 in plate's 4.0 × 2.9 px/mm and read normally on the plate |
| `Run_PlateStaff_A.png` | **Stand-in approved as is**, for the same reason |
| `Run_StencilNotExit_A.png` | **Stand-in approved as is.** Heros Bold Condensed with bridges, like the stair stencils. The word EXIT appears only in OSHA 1910.37(b)(5)'s own negation; C41 bans EXIT signs and arrows, not this marking. If 叙事 reads C41 more strictly, the swap is theirs to sign |
| `Run_PlatePull_A.png` | **Stand-in approved as is.** The ▼ is the handle's operating arrow, not an exit arrow (C41 holds) |
| `Run_PlateExtinguisher_A.png` | **Stand-in approved as is.** The gauge's small green arc is a real gauge detail, not the glow-ink green |

## The unit legend (`Run_UnitLegend_A`)

It is a 1 × 4 atlas of 1024 × 256 cells (`run_twinhead.py`). Each cell is drawn at its quad's real size and scaled into the cell:

| Row | Quad | Text | Type |
|---|---|---|---|
| 0 | 200 × 50 mm | `EMERGENCY LIGHTING UNIT` / `6 V - 2 x 12 W SEALED BEAM - 90 MIN`, in a 0.5 mm keyline box | Heros Bold Condensed 8.5 mm caps / Heros Regular 4.2 mm |
| 1 | 52 × 13 mm | `AC ON` | Heros Bold Condensed 5 mm |
| 2 | 56 × 14 mm | `PUSH TO TEST` | Heros Bold Condensed 5 mm |
| 3 | 120 × 9 mm | `CHARGE RATE - TEST MONTHLY` | Heros Regular 3.4 mm |

**Fixed against the stand-in:**
- **Row 3 was drawn at normal proportions, so the 120 × 9 mm quad (13.3 : 1 against the cell's 4 : 1) stretched it 3.3× wide on the cabinet.** It is now pre-compressed and reads true.
- **Row 2 ran edge to edge** (ink x 25–1008 of 1024). It now sits centred with wide margins.
- Every cell keeps ≥ 4 px of almond at its edges, so Repeat wrap and mip bleed stay clean.

**Unchanged:** the wording (no signature needed), black ink (#1A1917) on almond (#E2DCCC, the stand-in's edge colour), and the faces (Heros, period-true for silk-screened equipment labels).

Re-bake: `cd ~/FrontRoomsVisualWork/info_type/stair_signs && swiftc -O stair_signs.swift -o stair_signs && ./stair_signs out 0 runb`, then strip the alpha (PIL `convert('RGB')`).

## NOT AN EXIT in nine languages (2026-12-09, audit E06)

*Red, 2026-12-09 in the localization chat (transcript aab41128, plain user turns): 10:37:36 "全部按推荐" to L1, 11:18:01 "三条美术线都开工". Words: `Language/<code>.txt` row "NOT AN EXIT" (95 §5, one word for one door, as the stair plate W7).*

| Code | Word | Face (WORLD_TYPE R1) | Fit (the English ink, 1988 px of 2048) | Ink (mm) | Counters tied |
|---|---|---|---|---|---|
| en | NOT AN EXIT | Heros Bold Condensed | as set | 543.6 × 79.8 | O, A |
| de | KEIN AUSGANG | Heros Bold Condensed | 85 %, then size 96.5 % | 542.5 × 77.1 | A, A |
| fr | PAS UNE SORTIE | Heros Bold Condensed | 85 %, then size 88 % | 542.0 × 70.5 | P, A, O, R |
| es | NO ES SALIDA | Heros Bold Condensed | 89 % | 543.3 × 79.8 | O, A, D, A |
| pt-BR | NÃO É SAÍDA | Heros Bold Condensed | 96.5 % | 542.8 × 99.3 | Ã, O, A, D, A |
| ru | НЕ ВЫХОД | PT Sans Narrow Bold | as set | 427.1 × 91.3 | В (2), Ы, О, Д |
| zh-Hans | 非出口 | Noto Sans SC Bold | as set | 309.5 × 102.0 | 口 |
| zh-Hant | 非出口 | Noto Sans TC Bold | as set | 311.2 × 103.4 | 口 |
| ja | 出口ではありません | Noto Sans JP Bold | 85 %, then size 66.5 % | 543.3 × 67.5 | 口, あ (2), は, ま |
| ko | 출구 아님 | Noto Sans KR Bold | as set | 407.4 × 100.9 | 아's ㅇ, 님's ㅁ |

- **The look is the English stand-in's** (游戏视觉's `gen_run_b_prod.py`): 2048 × 512 RGBA on the 560 × 140 mm quad, RGB 0.06, alpha = paint, blur 1.2 px, overspray blur 6 px × 0.35, `band(512, 2048, 60, 400, 501)` grain. The material clips at alpha 0.5, so the silhouette is what the player sees.
- **Size and fit (WORLD_TYPE §3).** Latin and Cyrillic at the English 76 mm cap, CJK em = cap ÷ 0.70, one line centred by ink, no wider than the English ink. A longer word is narrowed to the widest 0.5 % step that fits, down to 85 %; past that, with no shorter signed word (95 already holds KEIN AUSGANG and the polite 出口ではありません as the sign forms), it is set smaller.
- **Ties (the house rules, WORLD_TYPE §3 Stencils).** Every counter, found by flood fill, is tied: O top and bottom; A through the crossbar; a bowl on a stem (D P R В Ы) by the slit beside the stem; Д through its top and base; 口 and any counter of at least 0.06 em² top and bottom; a smaller counter once, through its thinnest stroke, at the middle of a side. Ties 4 mm (0.30 × the stems, all within 5 % of 13.1 mm) times the size, never under 3 mm. Every copy has no island left at the game's clip.
- **The English A is fixed in the same pass.** Today's base tied only O and A, and the A's tie sat inside its counter, so the counter stayed an island no stencil could hold. The new English base ties it through the crossbar; it is otherwise the stand-in (same face, size, spray), centred by ink (9 px left of today's).
- **Files:** `W/info_type/localization/stencil/stencil_world.py` (the generator), `out/<code>/Run_StencilNotExit_A.png` and `stencil.json` (each counter and the rule that tied it). Staged for 游戏视觉 in `W/apply/run_stencil_world/` (`files/` + `base/SHA1S.txt`): the English base in place (same path, same GUID) and the nine copies at `Assets/Resources/WorldText/<code>/Surfaces/Textures/Run_StencilNotExit_A.png` (swap copies; fresh-GUID metas cloned from the base's).
- **Sheet:** VL563 (`images/vl563_not_an_exit_stencil_nine_languages.jpg`).
- **In main 2026-12-09 13:32** (游戏视觉's `world_text_1209` landing; manifest d465f586 lists the nine swaps). In their clone the title's Run! door reads in en, zh-Hans, ja, de and ru at 1.2 m square on and at 2.5 m from 35 degrees, ja (the smallest, 66.5 %) included; the English is re-centred (ink centre 1023.5), no island or speck at mip 0-4 (frames `W/proj_unlock/Captures/run_stencil_look_after/title_<code>_{sq12,a35_25}.jpg`, until their next clone sync). Checked by this line 13:34.
