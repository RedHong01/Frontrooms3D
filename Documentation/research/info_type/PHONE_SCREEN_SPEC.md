# Phone screen · type, map and layout (平面视觉 · 信息设计)

*Owner: 平面视觉 · 信息设计 (line `graphic_info`, account E, local_d530433e), started 2026-12-03. Red's words in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行" and "选项 1：两条都恢复，只做手机这部分。"*

*Who follows it:*
- *交互设计's `FrontRoomsPhoneView` draws every screen from this spec.*
- *游戏视觉 owns the handset and its glass.*
- *关卡设计 provides the room's lamp modes.*
- *设置菜单与画质预设 owns PHONE TEXT SIZE and REDUCE SCREEN EFFECTS.*
- *教程设计 owns the LOW BATTERY and RECHARGE beats.*

*Reference renderer: `W/info_type/phone/lcd_render.py`, with the dot face `lcd_face.py` and the sheets `look_sheet.py` and `state_sheet.py`. Every picture in VL513–VL515 is its output. Nothing here has been seen in Unity yet.*

## 0. Decisions (newest first)

- **2026-12-03, Red, in this line's chat:** "可以黑色模式是在断电/游戏内光源不够的情况下的显示状态，因此所有黑色底的本质上需要有一套不是黑色底的作为ab组合".
  - The screen has two looks. **A** (PH-A, dark dots on blue-green) shows in a lit room. **B** (PH-B, lit dots on black) shows when the room's lamps are off.
  - Every screen and state exists in both looks (VL514, VL515). B's trigger is §2.2.
- **2026-12-03:** VL513 showed four looks (TODAY, PH-A, PH-B, PH-C) and recommended PH-A. Red's answer is the entry above.

## 1. What the research says (sources in §12)

- **Size (XAG 101).**
  - Text is measured by its body height, from the lowest descender to the highest ascender.
  - Minimums: 18 px at 1080p on PC (26 px on console). On mobile, 18 px at 100 DPI, which is 0.18 in, scaling linearly with DPI.
  - Text must scale to 200 %.
  - Spacing: line spacing at least 1.5 × the body, paragraph spacing at least 2 × the line spacing.
  - Lines of text are set in sentence case; labels of one or two words are exempt.
- **Contrast (XAG 102):** at least 4.5 : 1 (3 : 1 for large text), and 7 : 1 when high contrast is asked for.
- **Dot-matrix legibility (FHWA/ANSI signs; DTIC and Virginia Tech display studies):**
  - 5 × 7 works for capitals and figures; 7 × 9 or more for continuous reading.
  - Strokes are one dot, and at least one clear dot separates characters.
- **Handhelds of 1985–1993** (Psion Organiser II and Series 3, Atari Portfolio, HP 95LX, Sharp Wizard, Nokia 1011, Motorola MicroTAC):
  - Text sat in 6 × 8 cells.
  - Status words (NO SVC, ROAM, IN USE) were fixed printed segments in their own row outside the matrix, and battery was a bar of segments.
  - Positive yellow-green STN was the common phone look. Blue-green electroluminescent (EL) backlighting, as in Timex's Indiglo of 1992, was the premium one.
  - Negative-mode panels (light dots on dark) need their backlight and read best in the dark.
- **Small-screen maps to 1993** (Etak, fire-alarm graphic annunciators, Game Boy maps):
  - The plan is north-up and fixed, with rooms as outlines and labels always horizontal.
  - Each zoom step adds detail; alarm zones are shown lit or filled.
- **Done items (Psion):** struck through and kept on the list.

## 2. Looks A and B

### 2.1 Colours

| | Field | Dots | Contrast | Off-dot tint (inside the matrix) |
|---|---|---|---|---|
| **A** (PH-A) | `#7ECEBE` (126, 206, 190), the EL glow | `#0B2428` (11, 36, 40) | 8.83 : 1 | field −5 % |
| **B** (PH-B) | `#06100F` (6, 16, 15) | lit `#70E2CA` (112, 226, 202) | 12.3 : 1 | field +6 % |

- **Inverse parts** swap the two colours. These are the title bar, the selected row, the warn bar, the active soft key, the current room and stamp tiles.
- **Unlit strip segments** are ghosted at 7.5 % of the dot colour over the field, in both looks.
- **Grain and vignette** (reference renderer):
  - A: grain σ 2.0, vignette 0.07.
  - B: grain σ 1.5, vignette 0.10.
- **Backlight scaling** (wake, low battery):
  - A mixes toward `#141918` (20, 25, 24).
  - B mixes toward `#050808` (5, 8, 8).
- **The phone's colours mean only the phone.** Its blue-green is not the terminal's glow-ink yellow-green, not alarm red and not decision yellow.

### 2.2 When B shows

- **B shows when the current room is dark by its lamps' modes.** That means one of two things:
  - every lamp cell of the room, as `EnterRoom` reports it, has `FrontRoomsMapWorld.LampModeOf` = `Dead` or `Off`;
  - or the room has no lamp at all.
- **Reserved cells do not count.** These are the start area and X, for which `LampModeOf` reports `Off`. A room made only of reserved cells stays in A.
- **`Dim` counts as lit (A) for now.** If the A panel glares in Dim rooms in the combined test, Dim joins Dead and Off.
- **Rule 11: modes, never levels.**
  - The Relay's warning (W1, `FrontRoomsWarnLamps`) dips the player's room's lamp levels. Its M1 hold moves Failing to Dim and Stutter to Steady, and `LampBaseLevel` follows that hold. The chase wave dips levels too.
  - The lamp mode never changes. In the code's own words: "Their mode (LampModeOf) never changes".
  - So a phone that read light levels would show the Relay's approach. One that reads modes cannot.
  - Lamp overrides (`Dip`, `Sag`, `Warn`), the C22 floor-change blackout and the lamps' flicker never switch the look.
- **"断电" (power out).** If the game ever cuts power for a reason other than the Relay, it should set the lamps' modes to `Off`, and the phone follows by itself. A cut caused by the Relay must never change modes.
- **When the look is decided:**
  - on every `EnterRoom`;
  - at floor start;
  - whenever 关卡设计 changes a mode (`SetLampMode`).
  - The docked phone follows the dock room in the same way.
- **The swap:**
  - It is a single inversion in one frame: an LCD inverts at once, with no fade.
  - At most one swap per second. A second change waits, so it can never become a flash pattern (WCAG 2.3.1 allows at most three a second).
  - A raise (wake) starts in the current room's look from its first frame.
  - REDUCE SCREEN EFFECTS: a 0.4 s crossfade instead of the instant inversion.
- **Proposal for 设置菜单 (not decided):** a setting PHONE SCREEN: AUTO (default) / ALWAYS A / ALWAYS B.
  - Light-on-dark text blurs for players with astigmatism.
  - A bright panel can hurt photophobic players.

## 3. The dot grid

### 3.1 Dot size

- **One dot is P screen pixels.** The body is 9 dots: cap height 7 plus descender 2.
- **P = `BaseTextPixels(view)` × PHONE TEXT SIZE / 100 / 9.** `BaseTextPixels` is 交互设计's:
  - Desktop: 18 × view height / 1080 (XAG PC), which gives P 2 at 1080p and 100 %.
  - Handheld: 0.18 in × the device's pixels per inch (XAG mobile). That gives P 9.2 on a 460 ppi iPhone and P 5.28 on a 264 ppi iPad.
- **P may be fractional.** The dot shader computes exact box coverage per pixel, so dots stay even at P 2.5 or 2.67, with no alternating 2/3 px beat.
- **Dot gap:**
  - none when the dot is under 3 px;
  - 1 px when it is under 6 px;
  - otherwise 0.12 × the dot.

### 3.2 Screen size

`FrontRoomsPhoneView.Measure` keeps deciding the screen rectangle in pixels: 3 : 4, the D7 height, the safe area, the reader's growth and PHONE SIZE.

- **Converting to dots.** The view takes W = floor(rect width / P) and H = floor(rect height / P) dots, and centres a glass of W·P × H·P px in the rectangle.
- **Measure's constants in dots:**

  | Constant | Dots |
  |---|---|
  | character | 6 |
  | line | 14 |
  | status | 14 |
  | soft keys | 15 |
  | margin | 4 |
  | minimum width (19 characters) | 122 |

- **Sizes this gives:**

  | Device | Setting | Screen (dots) | P |
  |---|---|---|---|
  | 1080p | 100 % | 146 × 194 | 2 |
  | 1080p | 125 % to 200 % | 122 × 162 (19 columns, 3 : 4) | 2.5 to 4 |
  | iPhone 15 Pro, landscape | 100 % | about 122 × 102 | 9.2 |
  | iPad 10th gen, landscape | 100 % | about 122 × 131 | 5.28 |

- **The world screen** (the docked phone on its cradle) is always 146 × 194 dots. PHONE TEXT SIZE does not apply to it.
- **Short screens (H under 150 dots, handhelds in landscape):**
  - the map drops its room-name line (the current room is still drawn solid);
  - the reader's head scrolls with the memo instead of staying pinned.
- **Minimums:** W at least 122 dots. H gets at least the status, the soft keys and one line (Measure's own floor).

## 4. Layers

### 4.1 The annunciator strip

The strip takes rows 0–11, with 2 clear rows below it, so the matrix starts at row 14. It is drawn as vector shapes or sprites, outside the matrix.

- **Battery:**
  - outline 27 × 9 dots, 1-dot stroke, corner radius 0.8;
  - nub 1.7 × 3.8;
  - 8 bars, each 2.15 × 5.2, at a pitch of 2.95. `Segments` of them are lit and the rest ghosted.
- **Date:**
  - 7-segment MM-DD-YY;
  - digit 5 × 9, advance 7, slant 0.10, stroke 1.15, gap 0.3. The dash is segment g.
  - Centred, or centred between the battery and the legend.
- **Legend:**
  - `NO SVC` in Oswald Bold, cap 7 dots, tracking 0.55;
  - zh `无服务` in Noto Sans SC Bold at 8.84 dots.
  - When the strip is too narrow, the legend gives way first (122 dots is too narrow).

### 4.2 The matrix

The matrix takes rows 14 to H−1. Each dot has three values: 0 off, 1 on, 2 pattern. Pattern dots draw as on; the value only marks the walked-room fill.

### 4.3 CJK (double density)

- CJK glyphs sit on half-dots (P/2). Each is 16 × 16 half-dots, and Latin inside a CJK line uses the same font's half-width glyphs.
- Fonts:
  - zh-Hans and zh-Hant: Unifont 17 (SIL OFL 1.1, dual with GPL 2+ and the font exception);
  - ja: Shinonome 16 (public domain);
  - ko: neodgm (OFL 1.1).
- A glyph's top sits at 2 × (line top) + 6 half-dots.
- At P 2 a CJK glyph is 16 px tall. That is FrontRoomsLanguage's MetaFloor for dense CJK on desktop.

## 5. Type

### 5.1 The VISITOR face (`lcd_face.py`)

- 226 glyphs, Latin and Cyrillic, taken from the terminal's C20 hand.
- **Cell:** advance 6, with ink in columns 0–4 and column 5 clear. The cell has 12 rows:

  | Rows | Content |
  |---|---|
  | 0–1 | accents |
  | 2–8 | capitals |
  | 4–8 | x-height (5) |
  | 9–10 | descenders |
  | 11 | clear |

- Strokes are one dot.
- Look-alikes are kept apart:
  - 0 is slashed and O is plain;
  - 1 has a flag and foot, I has serifs, l has a flag and tail;
  - | is broken.

### 5.2 Spacing and case

- **Line pitch 14 dots,** with text drawn 1 row into the line, so capitals sit on rows 3–9. That is 1.56 × the body; XAG asks for at least 1.5.
- A blank line between paragraphs makes the paragraph pitch 2 × the line pitch.
- **Labels** (MAP, NOTES, LEVEL 0, STAND STILL TO READ) are in capitals. Notes and memos keep the writer's case, which is sentence case.

### 5.3 Wrapping

- **Body text** wraps by words. A `·` separator never starts a line: it stays at the end of the line before, or is dropped when it would overflow.
- **Titles and places** (`R.M., Facilities · Remodeling`, `LEVEL 0 · COPY ROOM`) break between their `·` parts first and drop the `·` at a break. A part longer than the line wraps by words.
- **Header fields** (`FROM:`, `TO:`, `发件:`) hang a wrapped value under the value, not under the field name.
- **CJK** breaks anywhere except before closing punctuation, and a Latin run stays whole. A `·` at a break is dropped, and no line starts with a space.

### 5.4 Strike

- A done note keeps a 1-dot strike through the middle of the x-height: row 5 of the cell for capitals, row 6 for mixed case.
- In CJK the strike is 2 half-dots through the middle of the glyph. It is trimmed to the last ink, so it never runs through a final 。.

## 6. Screens (layout in dots, y down from the top of the glass)

### 6.1 Shared parts

- **Warn bar** (`LOW BATTERY`, `RECHARGE`):
  - an inverse band at rows 14–26 with the word centred;
  - the content moves down 14.
- **Soft keys:**
  - a rule at H−15, with the keys at H−13 to H−1;
  - each key is a 7-dot icon, 4 dots of space, then the word;
  - the keys are equal widths when every word fits its share. Otherwise each key is its content plus an equal share of what is left. Only if even that fails do all keys drop their words together;
  - the active key is inverse, with 1-dot gaps between keys.
  - The reader has one key, `← BACK` (zh `返回`).
- **Heading** (`NOTES 5`, `DOCUMENTS 4`):
  - the title sits at the left margin (4) and the count at the right;
  - a rule runs at the line's last row, and the content starts 2 rows below it.
- **Scroll bar:** 3 dots at the right edge, made of a dotted track (1 on, 1 off) and a solid thumb of at least 6 dots.

### 6.2 Map

From the top:

1. The floor switcher, `◀ LEVEL n ▶` (zh `第 n 层`), with 4 × 7 triangles at the margins.
2. The map area.
3. The current room's name line: a `■` mark, then the name. Short screens drop it.
4. The stamp palette: 4 keys, each 11 × 11 at a pitch of 13, with the selected one inverse. It shows on every platform: Q cycles and E places.
5. On touch only, the zoom keys − + (11 × 11 each) at the right of the palette row.
6. The soft keys.

**NO PLAN STORED** keeps the switcher and the palette, and centres the words in the map area.

### 6.3 Notes

- Notes run newest first.
- A bullet sits at margin + 1 and the text at margin + 7; items are 4 dots apart.
- Done notes are struck.
- **ForeignNote** adds one more line on top in the same style. It is not struck and not stored.

### 6.4 Documents

- Documents run newest first.
- The unread dot sits at the margin, and the title and place lines start at margin + 8. Both lines use the label wrap.
- The selected item is inverse up to W−4; items are 3 dots apart.

### 6.5 Reader

From the top:

1. The inverse title bar (label wrap); the bar ends one row early.
2. The place line.
3. A dotted rule.
4. The memo. Header fields hang their wrapped value, and paragraphs are a blank line apart.

On tall screens the head stays put and the memo scrolls under it. On short screens the head scrolls with the memo.

### 6.6 Toast (`STAND STILL TO READ`, 1.5 s, on OPEN while the player moves)

- An edge-to-edge band with a double rule above and below the words. The rules sit at rows 0, 2, h−3 and h−1 of the band, and h = lines × 14 + 6.
- The words are centred. If they need two lines, the break is balanced: `STAND STILL / TO READ`.
- The band replaces whole rows:
  - in Documents, the selected item's rows;
  - anywhere else, the content's middle, grown until no text line is cut.
- Everything under the band is cleared, so a glyph is never sliced.

### 6.7 Docked (the world screen on the cradle)

- The strip, then the battery drawn large:
  - a double 1-dot outline, 100 × 30 dots, with a 4 × 12 nub;
  - 8 bars, each 10 × 22, at a pitch of 12.
- Charged bars are solid. The next bar rises in 4 steps of 0.4 s each and repeats.
- Under REDUCE SCREEN EFFECTS that bar is drawn as an outline, steady: an outline means charging, solid means charged.
- When full, all 8 bars are solid and steady.

## 7. Map language

### 7.1 View and scale

- The map is north-up. Zoom is 5, 8 (the default) or 12 dots per 3 m cell.
- The view follows the current room. If the whole floor fits, it is centred instead. There is a 2-dot margin.

### 7.2 Rooms and walls

- **Walked rooms:** one dot in nine, on dots where x and y are both 1 mod 3, inside the walls.
- **Current room:** solid, with one clear dot inside its walls. Everything drawn inside it inverts.
- **Walls** are 1 dot. Exterior walls are 2 dots, outward, once a plan is stored.
- **Doors** are gaps that keep stubs of max(2, round(cell / 4)) dots at each end.
- **Glass** is the boundary line, one clear dot, then a line 2 dots outward.
- **Arches** are open.

### 7.3 Route and trail

- **The printed route:**
  - 2 × 2 dashes (3 on, 2 off) through the cells' centres;
  - its end is pulled back by cell / 2 + 1 so it stays clear of the stair glyph;
  - then an arrowhead 6, 4 and 2 dots wide.
- **The trail:**
  - the last 9 rooms walked, drawn door to door along each room's centre lines in orthogonal legs;
  - offset 2 dots right of and 2 below those lines, so it runs beside the route;
  - it ends at the current room's door.

### 7.4 Glyphs, marks and stamps

- **The plan's own glyphs** (stairs, exits, the plan's YOU ARE HERE) sit at their own cells with a 1-dot halo.
- **Room marks and stamps** sit side by side on the room's centre, 3 dots apart. Stamps are inverse tiles: the glyph, 2 dots of padding and a 1-dot clear ring.
- **The PHONE MAP ARROW** (facing) goes first in the current room's row. It is never drawn over a mark.
- **Door marks** (a locked door that was tried) sit at the door's edge midpoint.

### 7.5 PlanGarbled

- Bands 1.5 cells tall are shifted by whole cells: 0, 2, 0, −1, 1, 0, −2, 1, 0, −1.
- The fifth band is read from two bands above it.
- It is one still frame, then the plan is drawn right again.

## 8. States and timings (the same in A and B; triggers are `FrontRoomsPhone`'s)

| State | Trigger | Screen | Time | REDUCE SCREEN EFFECTS |
|---|---|---|---|---|
| Wake | `RaiseStarted` | backlight 0 → 50 % → 100 % | 50 % at 0.08 s, 100 % at 0.15 s | same ramp (one rise, not a flash) |
| Low · flicker | `LowWarning` | backlight 35 % for 2 frames, then back | about 33 ms | steady dim to 60 % for 0.6 s, back over 0.3 s |
| LOW BATTERY | `Segments` ≤ 1 (≤ 12.5 %) | warn bar under the strip until docked; strip shows 1 bar | — | same |
| RECHARGE | `SecondsLeft` ≤ 5 | warn bar `RECHARGE`; strip shows 0 bars, all ghosted | 5 s | same |
| Dead | `Died` | dark glass: nothing driven, no backlight (memory kept) | — | same |
| Docked · charging | `Docked`, `Charging` | §6.7, the bar rises | 4 × 0.4 s, looped | outline bar, steady |
| Docked · full | `ChargeFull` | 8 solid bars | steady | same |
| DateWrong (E1, E4) | `PlayEvent` | the strip's date shows the event text (E4: one year back, -89) | 3 s | same, no transition |
| PlanGarbled (E2) | `PlayEvent` | one still wrong frame (§7.5), then right; with no plan stored, the walked rooms are drawn wrong | 2 s | same: at most two changes, never a loop |
| ForeignNote (E3, E5) | `PlayEvent` | one more line on top of NOTES (`LEVEL B3 · YOU ARE HERE`, `LEVEL 0 · YOU ARE HERE`) | 5 s | same |

- **Events are the device's own fault, never a threat.** They use the same type and the same colours, with no glitch noise, no colour of their own and no sound (97 §6).
- **Rule 11:** nothing on the screen reads, shows or varies with the Relay, and that includes the A/B look (§2.2).

## 9. Settings (answer to 设置菜单与画质预设)

- **PHONE TEXT SIZE 100–200 %** scales P.
  - At 1080p:

    | Setting | P | Screen (dots) |
    |---|---|---|
    | 100 % | 2 | 146 × 194 |
    | 125 % | 2.5 | 122 × 162 |
    | 150 % | 3 | 122 × 162 |
    | 175 % | 3.5 | 122 × 162 |
    | 200 % | 4 | 122 × 162 |

  - From 125 % up the layout in dots is identical, and only P grows.
  - On a 122-dot strip NO SVC gives way, and the soft keys keep both icon and word.
- **CJK** is 16 px at 100 % on 1080p. That is the existing MetaFloor and is below XAG's 18 px figure for a Latin body. If the combined test finds it tight, CJK languages could start at 125 % (P 2.5, 20 px).
- **REDUCE SCREEN EFFECTS:**
  - the low warning is a steady dim, not a flicker;
  - the docked bar is an outline, steady;
  - PlanGarbled is one still frame;
  - the A/B swap is a 0.4 s crossfade;
  - there is no smear and no ghost on scroll (the screen has none anyway).
  - The strip's ghosted segments stay, because they never move.
- **PHONE MAP ARROW:** §7.4.

## 10. Assets and hand-off

### 10.1 What 平面视觉 bakes from the reference renderer

The bake is delivered as a `W/apply/` package.

- **`VisitorFace`:**
  - a 1-bit atlas of 6 × 12 cells, with a metrics JSON;
  - made by `lcd_face.write_atlas`.
- **`PhoneIcons`:** a 1-bit atlas of:
  - soft-key icons;
  - floor triangles;
  - marks and stamps;
  - facing arrows (8 directions);
  - zoom keys;
  - the bullet, unread and here marks.
- **CJK atlases, one per language:**
  - only the glyphs the phone can show: every string in 97 §3, the notes, the memos and the room names;
  - 16 × 16 half-dots each.
- **Strip sprites:**
  - the battery outline and bar, the 7 segments, and the NO SVC legend per language;
  - baked at 8 px per dot with mipmaps.

### 10.2 Proposed Unity pipeline (交互设计 decides)

- Draw the content into a W × H texture: R8, point-sampled, 0/1/2. CJK languages use a 2W × 2H texture.
- A two-colour shader draws each texel as a dot box with the §3.1 gap, by exact coverage. It also applies the off-dot tint, the backlight scale and the A/B colours.
- The strip sprites sit above the texture.

### 10.3 Where it lands

The proposal is `Assets/Resources/Phone/`, landed by 交互设计 (rule 3). This is to be agreed by inbox.

## 11. Findings for peers

- **Font subset:** the game's Noto Sans SC subset (`Resources/Fonts/NotoSansSC-Regular.ttf`, 301 KB) lacks 笔, 租 and 注.
  - The staged zh-Hans phone therefore shows tofu in the 笔记 soft key and heading, in the NOTE stamp, and in memo text containing 租.
  - The dot atlases end this for the phone. The HUD's subset still needs those glyphs.
- **Line pitch:** the staged view's pitch of round(fs × 1.34) becomes 14 dots (1.56 × the body).
- **Trail:** the staged trail runs through room centres. The spec's trail runs door to door along room centre lines (§7.3).
- **LOW BATTERY / RECHARGE:** the bar sits under the strip, not in the status line.

## 12. Sources

The full notes, with quotes and access status, are in `W/info_type/phone/research_notes.md`.

- **XAG 101:**
  - https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/101
  - https://docs.xbox.com/build/game-principles/accessibility/xag-deep-dives/xag-101-text-display
- **XAG 102:** https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/102
- **Dot-matrix legibility:**
  - https://apps.dtic.mil/sti/pdfs/AD0702491.pdf
  - https://apps.dtic.mil/sti/pdfs/ADA235033.pdf
  - https://apps.dtic.mil/sti/pdfs/ADA281401.pdf
  - https://journals.sagepub.com/doi/abs/10.1177/001872087802000412
  - https://vtechworks.lib.vt.edu/items/28a91140-994c-4730-b78f-eb34b3a7cd39
  - https://vtechworks.lib.vt.edu/items/6873d55a-4ab8-4b2b-ae2a-bc22f15ab667
  - https://vtechworks.lib.vt.edu/items/b791388b-cc6e-476d-9875-cf1dd6e3f285
- **Handhelds:**
  - https://en.wikipedia.org/wiki/Psion_Organiser
  - https://en.wikipedia.org/wiki/Psion_Series_3
  - https://old-organizers.com/Manuals/Psion/3C_en.pdf
  - https://en.wikipedia.org/wiki/Atari_Portfolio
  - https://en.wikipedia.org/wiki/HP_95LX
  - https://en.wikipedia.org/wiki/Sharp_Wizard
  - https://en.wikipedia.org/wiki/Nokia_1011
  - https://en.wikipedia.org/wiki/Motorola_MicroTAC
  - https://manualslib.com/manual/851478/Nokia-121.html?page=9
  - https://spectrum.ieee.org/consumer-electronics/gadgets/the-consumer-electronics-hall-of-fame-motorola-advisor-pager
- **Panels and backlights:**
  - https://en.wikipedia.org/wiki/STN_display
  - https://displaydaily.com/super-twisted-nematic-stndstn-lcs/
  - https://orientdisplay.com/knowledge-base/lcd-basics/types-of-monochrome-lcds/
  - https://focuslcds.com/journals/electroluminescence-panel-elp-backlighting/
  - https://en.wikipedia.org/wiki/Indiglo
- **Maps:**
  - https://en.wikipedia.org/wiki/Etak
  - https://ethw.org/First-Hand:ETAK,_an_early_vehicle_navigation_system
  - https://fdo.wwu.edu/division-28-fire-graphics-map
  - https://en.wikipedia.org/wiki/Game_Boy

## 13. Log (newest first)

- **2026-12-03 22:5x:** spec written.
  - Red's A/B pick, and B tied to lamp modes, not levels.
  - The grid, layers, type, screens, map language, states, settings and assets.
  - Built in the reference renderer while making VL514/VL515:
    - the toast became a double-ruled band that never slices a glyph;
    - the arrow sits beside the marks;
    - soft keys keep their words at 200 %;
    - label and `·` wrapping;
    - hanging header fields;
    - the short-screen rules;
    - the docked outline under REDUCE SCREEN EFFECTS.
