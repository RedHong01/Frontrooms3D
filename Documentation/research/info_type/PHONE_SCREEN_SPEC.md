# Phone screen · type, map and layout (平面视觉 · 信息设计)

*Owner: 平面视觉 · 信息设计 (line `graphic_info`, account E, local_d530433e), started 2026-12-03. Red's words in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行" and "选项 1：两条都恢复，只做手机这部分。"*

*Who follows it:*
- *交互设计's `FrontRoomsPhoneView` draws every screen from this spec.*
- *游戏视觉 owns the handset and its glass.*
- *关卡设计 provides the room's lamp modes.*
- *设置菜单与画质预设 owns PHONE TEXT SIZE and REDUCE SCREEN EFFECTS.*
- *教程设计 owns the LOW BATTERY and RECHARGE beats.*

*Reference renderer: `W/info_type/phone/lcd_render.py`, with the dot face `lcd_face.py`, the sheets `look_sheet.py`, `state_sheet.py`, `type_sheet.py`, `lang_sheet.py`, `double_sheet.py`, `faces_sheet.py`, `touch_palette_sheet.py`, `docked_runs_sheet.py`, `strip_filter_sheet.py` and `marks_toast_sheet.py`, and the asset bake `bake_assets.py` (§10). Every picture in VL513–VL523 is its output. Nothing here has been seen in Unity yet.*

## 0. Decisions (newest first)

- **2026-12-19 21:16, this line, on 交互设计 · 手机与规则教学's ask (A, local_0613a2e9; 教程设计's 12-19 plan, Red's 「全部按推荐」 19:15 in its chat as they relay it): TW5 signed; TW6 signed for single type and one-line double type, one change asked for longer double type (§6.1, §6.2).** TW5: the legend's third row reads PLAN STORED where a terminal stored the plan, PLAN YOU READ otherwise, in a band the taller word sets, so the map never moves. TW6: the remedy line CHARGE AT AN OUTLET under the warn bar. In double type, where it wraps to two or three lines (en, fr, pt-BR, ru 2; de 3), the staged Notes, Documents and reader pin it under the warn bar and keep 0-1 lines of their room (3 under a heading with the warn bar, §3.4); asked: let it head the page's content and scroll away with it, as the reader's head does. Nothing lands before Red's 批准落地 in 交互设计's chat.
- **2026-12-11 22:29, Red in this line's chat (plain turn, the reply to VL591's question): "留在16:9框内" (§3.3, VL591 DONE).** On a view wider than 16:9 the raised desktop phone keeps its 16:9 place: the place is measured in the centred 16:9 frame of the view's height, so a 21:9 or 32:9 player reads it where a 16:9 player does (0.66 view heights from the crosshair, 17.5° at 70 cm). 16:9 and 16:10 do not change; handhelds keep A78. 交互设计 builds it (Measure's desktop branch, DesktopFitDot); 游戏视觉's aside (D2) still leaves by the view's own edge.
- **2026-12-11 21:0x, this line, on 设置菜单's FYI (main 20:42, ASPECT RATIO AUTO · 16:9 · 16:10 · 21:9 · 32:9): the phone keeps its size at every ratio; its place on a wide display waits on Red (§3.2, §3.3, VL591 WAIT-RED).** A 32:9 strip on a 1920-wide display would halve the dots; 设置菜单 took this line's 720-px floor for the lists (landed 21:05). On a view wider than 16:9 this line proposes the right edge of the centred 16:9 frame for the place.
- **2026-12-11 03:1x, this line, on 游戏视觉's sheet 2: a date digit's pass through the union of its old and new segments is kept (§2.4).** 09 → 10 reads 08 for about 0.1 s (17–83 ms), as a 7-segment STN does; the date keeps the glass's one pair of rates. REDUCE SCREEN EFFECTS switches it in one frame.
- **2026-12-10 14:28, this line, on 平面视觉's and 游戏视觉's finding: a lit room's light on the glass is accepted (§2.1).** At the reception, lamps up, the cells read dE2000 2.6 warmer than A's, the dots unchanged, the text 8.2–8.3 : 1 (table 7.96). The table stays the panel's own colours, checked on a REDUCE SCREEN EFFECTS frame.
- **2026-12-09 16:46 (the reach 16:53), Red's picks in 平面视觉's chat (plain user turns, checked in transcript e9db336e): the panel's response at this line's rates, on the whole phone screen (§2.4, §6.8).** 16:37:17, "选择这个", with one image: the right half of 平面视觉's `research/power_on/video/phone_boot_panel_response.mp4` at the boot's HALVERSON / VISITOR card, with its trails, captioned "STN 反应约 200 ms（模型，占位）". A dot that inks moves 0.30 of the way a 60 Hz frame, one that clears 0.18 (time constants 46.7 and 84.0 ms), now the spec's values, no longer placeholders. 16:43:35, "整个手机屏幕", answering 平面视觉's "the whole phone screen, or only the boot?": every screen, and the whole glass, the strip's segments with the matrix's dots. REDUCE SCREEN EFFECTS turns it off (§9's "no smear"). 游戏视觉 wires `FrontRoomsPhoneLCDResponse`.
- **2026-12-09 11:17, this line with 平面视觉 and 交互设计: the phone's boot is 平面视觉's storyboard (§6.8, §8).** Red asked 平面视觉 for the phone's and the terminal's power-on as motion (12-09 10:28) and opened this line with it (10:40). 平面视觉 drew cold, warm and calm on this grid; this line withdrew its own draft (10:5x) and adopted theirs. On this line's VL557 the full-matrix checker gave way to the lamp test and the 1-dot edge frame. 交互设计 set the skip, the calm gate (the first screen cut in after the backlight) and who plays it. When it plays is 系统设计's or Red's question (proposed: cold at each run's first raise, warm after a dead pack).
- **2026-12-05 16:23, this line, on 交互设计's ask: the landing tick is agreed (§6.1).** Red picked option B · 点阵版 for the phone's page switch (12-05 16:18:01 in 交互设计's chat, plain turn, checked: "B 点阵版"). The tick is the one new mark on the glass; nothing else in this spec changes.
- **2026-12-05 08:07, Red's pick in 游戏视觉's chat (08:07:22, plain turn, checked 12-11): "右边 + D2" (§3.3).** The desktop phone stands at the right, as on a handheld, with a third of the body below the glass in view, and is set aside along the same axis (D2). It replaced the bottom centre and B15's slide from 125 % (12-04 20:44). Main has had it since 12-05 (FrontRoomsPhoneView.Measure); this spec caught up 12-11.
- **2026-12-05 00:5x, this line, on 系统设计's 00:0x ask: the green comparison variant's colours and ink check (§2.3, VL546 PENDING).** Not a decision: Red asked to compare (12-04 23:58), and A and B stay. GA, lit room: Red's measured green on the off-dot cells, dots `#102C0A`, 7.59 : 1 (A 7.96). GB, lamps off: the LED's lime `#9CC420` on olive-black, 8.64 : 1. Sent to 游戏视觉 (their preview build and videos) and the cost lines to 系统设计, who puts them to Red beside the videos.
  - §2.1's sentence on the glow ink is reworded: the terminals are VGA blue and grey; the taken colour is the glow ink's.
- **2026-12-04 20:43, Red's A78 (12-04 20:39 in 系统设计's chat, plain turn, checked): option A, the raised phone at the far right on every handheld, its body never past the picture's middle (§3.2, §3.3).** The cap is this line's floored closed form with D21's 1.5 px margin and one size per display, as confirmed to 交互设计 at 20:2x (VL526). Red also dropped the PHONE key while the phone is up: a left-to-right swipe sets it aside. Red's "其余按推荐" (20:44, plain turn, checked) settled the rest: the desktop slides right from 125 % (1b), the LEFT-HANDED switch goes, narrow iPad windows are not capped for now.
- **2026-12-04 16:47, this line, on 游戏视觉's proposal B (their 13:53 note): the dot gap sits after the dot (§3.2).** A dot covers [kP, (k+1)P − gap) on each axis, so the gap is right of it and under it, as PhoneDots draws it since main 16:45 (`FRPD_GAP_LEAD` 0, `fr land player_phone_gap_lead`).
  - **Why.** At a whole P the dot now covers whole pixels and the gap is one whole pixel; the centred box drew the gap as two half pixels. On the reader (en, look A), the share of lit pixels only part-covered, centred → after: P 4 75 % → 0, P 5 64 % → 0, P 6 56 % → 0, P 7 49 % → 0, P 8 44 % → 22 %, P 9 40 % → 23 %. Fractional P is no softer (5.34: 58 % / 59 %; 7.55: 44 % / 44 %). zh-Hans half-dots at P 8 (4 px): 75 % → 0.
  - **What changes.** Rendered pixels only, and only where the drawn dot is 4 px or more (P ≥ 4; CJK P ≥ 8). Every dot mask, every run and the bake are unchanged: `regress_single.py`, 240 cases at P 2, 0 differing. `lcd_render.py` 37a22d76 → 330d37ab (`_axis`). Sheets made before keep the centred gap; they are not remade.
- **2026-12-04 15:23, this line, on its own 14:59 finding: the trail walks the rooms' own cells (§7.2, §7.3, VL525 PENDING).**
  - **The fault.** Legs ran along each room's centre lines, and in a room that is not a rectangle those lines cross walls and other rooms. On 交互设计's T hall, hall → K2 ran through K's top row.
    - The game's rooms are its zones, and its record keeps only the cells stepped on (`TrackRooms`), so few rooms are rectangles.
    - `trail_floors.py` models this: BSP rooms with doors under the zones, one site an 8-cell chunk, as `FrontRoomsMap.Zone`. It is a model, not dumps from the game.
    - On 400 of its walks, 2,219 of 3,200 legs (69 %) left their room or crossed a wall.
  - **Doors chosen one pair at a time were not enough.** A room's recorded cells come in pieces.
    - Legs through each room's own cells, with `door_between`'s doors, still failed in 553 legs: the least door out was often in another piece than the door in.
    - Taking each door out nearest the door in left 259.
  - **The rule (§7.3).** One walk through each run of rooms, cell to cell through each room's own cells, the fewest cells, then turns. A clean rectangle keeps its centre lines between the doors the walk takes.
    - Now 0 of the 3,200 legs leave their room or cross a wall.
    - 47 of 400 runs start from another cell than the first room's centre cell, and no run fell back.
  - **(B) narrows.** The walk picks the trail's doors: 1,052 of 3,200 differ from the least (y, x, side). `door_between` keeps (B)'s rule for a run that cannot be walked. 交互设计 ports the walk (§11).
  - **Unchanged, dot for dot:** the sample floor (every room a clean rectangle, one door a pair) and the 240 single-type cases. door_between's 26,254 random pairs are unchanged too.
  - **Open sides** now exist in the reference (`'O'`, the port's `EdgeKind.Open`): they draw nothing and count as doors (§7.2).
- **2026-12-04 14:59, this line, on 交互设计's (B) (14:46): the trail's door between two rooms is the least by (y, x, side) (§7.3).**
  - **Why.** The reference took the first door or arch in its edge table, and that table's order is only the order the floor was built in. The game's record holds no edge order (a hall's cells arrive breadth-first), so the port takes the least: the cell on the leaving room's side, south to north, then west to east, then side E, N, W, S. The two agreed only on floors built row by row from the south-west. 交互设计 counted 285 differing runs on a T hall built bar first, and 2,155 of their checker's 9,000 cases. Now the reference takes the least too, as the ink did in D22's Q2 (§0, 11:42).
  - **Checked** (`door_check.py`, scratch): 3,000 random floors, L, T and split rooms included, each built two ways (cells in order, doors after `finish`; cells shuffled, doors before it). That gives 26,254 pairs of touching rooms, 2,966 of them joined by two or more doors or arches. The new rule gives the same door both ways in every pair, and that door equals the port's `DoorBetween`/`EdgeBefore`/`CompareCells` transcribed. The old rule differed in 3,861 pairs. The T hall's door into K is now the stem's, (6.0, 3.5), whichever arm is listed first. The 240 single-type cases are unchanged (the sample floor's rooms meet by one door each).
  - **Found on the way, open (§11).** In a room that is not a rectangle, a leg along the room's centre lines can leave the room. On the T hall, hall → K2 runs through K's top row; with the stem to the north, hall → K cuts through K's corner. Neither rule of door prevents it. The game's rooms are its zones (each cell's nearest site), so few of them are rectangles. §7.3's legs stay as they are until a fix lands here.
- **2026-12-04 14:44, this line, on Red's C (A77) and 交互设计's two asks (14:35): the soft hyphens live in a phone-only list (§3.4).**
  - **Red's pick.** Red answered 系统设计's "这三项都按推荐吗？（A74 选 A，A76 暗两成，A77 选 C）" with "全部按推荐" (14:05, a plain user turn in 系统设计's chat, transcript 2089a5a4, checked here). So an iPhone past the fit draws double type, and an iPhone's default stays the grid's size (C, not C′).
  - **Where the marks live.** Marks in the tables would show as a hyphen in the close-up's TEXT panel and as `?` on the terminal (叙事设计's finding, 14:34). So they live in `Assets/Resources/Phone/PhoneHyphens.txt`, in this package's folder:
    - 交互设计 lands it with the double type;
    - 叙事设计 owns its words (97 §3.5);
    - the reference applies the same list before `split_long`.
  - **Checked** against every string the phone shows, in ten languages: no forced break and no piece under two letters. VL518 is unchanged pixel for pixel.
  - **`Phone.json` takes no double metrics.** The port carries the `t = 2` constants from the reference, and the C# reads no layout from `Phone.json`.
- **2026-12-04 13:17, this line, on 交互设计's 13:13: the rooms with stamps in the game's order too (§7.4).** Their checker found the reference and the port alike in every case but one kind: the order of the rooms that have stamps. The game takes those rooms by room id, south to north, then west to east, where a room's id is its south-west-most cell. The reference took them in the order of each room's first stamp. The order shows wherever two rooms' rows meet: the later row draws on top, and a row that took in its room's marks changes what the rows after it give way to. Now the reference sorts them as the game does.
  - Over 1,101 cases of two neighbouring rooms with two stamps each (zoom 5, 8 and 12, with and without a tried lock), the reference now draws both orders of stamping alike, and draws what d0a605b7 drew when given the game's order. Given the order as placed, d0a605b7 differed in 226 of them. The 240 single-type cases and VL523's counts do not change: their stamps lie in one room.
  - My 09:32 note to 交互设计 said "the order of rooms does not matter". That holds only where no two rows meet.
- **2026-12-04 11:42, this line, on 交互设计's port of VL523 (their 11:28): the reference takes the game's order where it kept its own.** Their port draws every case as the reference does except in two places, where the reference followed an order the game does not keep. Both are now the game's (VL524).
  - **Where a window meets another edge, the ink wins (§7.2; D22's Q2, signed).** Every window's clear row goes down first and every edge's ink after it. So a wall or a door's stub beside a window closes the window's end, and no window cuts a notch into a wall line, whatever order the floor was built in. A plan draws a window the same way, set between solid jambs. Drawn edge by edge, the reference's result hung on the order the rooms were built in. On the sample floor at zoom 8, three window ends each took the second dot of the wall or door stub beside them, so one of the main entrance's two jambs was a dot short.
  - **A room's stamps stand in the palette's order: door, key, note, ? (§7.4).** The game keeps a room's stamps as bits, one of a kind. The reference took them in the order placed. Now a row reads in the palette's order however the player stamped it, so each stamp keeps its place in every room.
  - **VL523 counted again in that order (VL524).** The locks that lose dots fall from 1,625 to 128 (106, 18 and 4 at zoom 5, 8 and 12), none of them in the row's own room. The plan's glyphs covered fall from 856 to 179. Rows move in 1,849 cases, 81 % of them by a cell or less.
    - These counts equal 交互设计's port case for case.
    - Of the 22 at zoom 8 and 12, 18 sit beside a room of one or two cells; the other 4 lie under a row of two stamps in a larger room.
    - The 08:30 map hid 5 of the lock's 33 dots in VL523's office case, not 3.
    - The rule stands.
- **2026-12-04 09:30, this line, on 交互设计's two choices (their 08:36): a cell's mark under a room's row, and the Notes toast.**
  - **A room's row gives way to what stands on a cell (§7.4, VL523).** A room's row may stand anywhere in its room, but a tried lock, a seen exit or stair door and the plan's own glyphs only on their cell. So where the row on the room's centre would touch one, the row moves and the mark stays. Moving the mark instead, off the row or into its room's row, hides none but takes 1,646 of 7,398 locks off their cell, 1,158 or 1,453 of them past its edge.
  - Over every cell within 2 cells of a room on two floors (7,398 cases: 0, 1 or 2 stamps, zoom 5, 8 and 12), the locks that lose dots fall from 1,623 (21.9 %) to 126 (1.7 %), none of them in the row's own room. 106 of the 126 are at zoom 5, where a cell is 5 dots and a 7-dot glyph seldom clears its neighbour; of the 20 at zoom 8 and 12, all but one sit beside a room of one or two cells. The plan's glyphs covered fall from 856 to 163, and 84 % of the moves are a cell or less. (Counted with the stamps in the order placed. The palette's order, as the game keeps them, is counted in the 11:42 entry above.)
  - **The toast covers the note USE acted on (§6.3, §6.6, VL523),** as in Documents, and grows over whole lines and whole notes. Their rule (the middle band, grown over the note once it reaches the note's text rows) leaves a note as a head or a tail in 34 of 54 cases (every note in ten languages, single and double type, and none acted on) and misses the note acted on in 13 of 34; this one in none.
  - **The same growth mends Documents (§6.6).** A band taller than the item acted on cut the heading or the next item in 8 of 62 cases: the two-line bands of de and ru over the first document, and ru, ja and ko in double type. None now.
  - **A tried lock stands on the cell in front of its door, on the side it was tried from (§7.4),** as the game records it (`PhoneLockCell`), not at the door's edge. The reference's sample floor follows.
  - Checked: single type 240 cases, 60 differing, all of them maps and only where the sample's lock moved to its cell; no row moved in them. Notes, Documents, the reader and the docked screen are unchanged dot for dot. `lcd_render.py` is ee48c0bd (SHA-1) and `lcd_face.py` is unchanged. The bake reads none of the changed code, so the package stands.
- **2026-12-04 06:30, this line, on 游戏视觉's correction (their 05:48): the strip as the held phone's shader samples it.**
  - **The strip takes a 4 × 4 box, not one tex2D (§10.2, VL522).** The strip is composed at 12 px a dot and drawn at P 1.33 to 5.34. One tex2D blends a mip finer and a mip coarser than the pixel, each read bilinearly, so its read reaches past the pixel: at 720p and 1080p the lit segments keep 0.84 and 0.90 of their ink, and the date reads soft. Sixteen taps over the pixel, at the mip whose texels are a quarter of it, keep 0.988 or more, within 15 levels over a dot of the exact coverage at every P a player meets (worded 09:43 on 游戏视觉's review; it said "two mips coarser than the screen").
  - This line answered at 23:43 that trilinear was enough. That answer rested on a mean (0.03) and is withdrawn; 游戏视觉's per-pixel measure showed it.
  - **The strip texture is read as stored (§10.1).** RG16, linear, mips by `Apply(true)`, trilinear, clamp. PhoneStrip.json's note now says so.
  - **The reference's strip layout no longer moves with P (§10.1).** `strip_layers` measures the legend at 48 px a dot, the bake's size, so the date and the legend sit where the game puts them at every P. Before, the date moved by up to 0.13 dot in de, es and ru. The bake's check falls from 0.0317 to 0.0230.
  - Checked: dots, runs and modes unchanged in all 240 single-type cases, and the renders differ in the strip's rows only. The bake is byte-identical but for PhoneStrip.json's note. The package is regenerated; the dry run passed at 06:29.
- **2026-12-04 06:09, this line, on 交互设计's review (their 05:44): the touch palette, the docked bars, long Latin runs in CJK text, a CJK dot floor on desktop, the strip's wording and the key hints.**
  - **N14, the palette on touch (§6.2, VL520).** The four stamps and zoom − + take one 24-dot column each, every box centred in its column. A key is 39.8 pt wide on an iPhone SE and 42.7 on a 16 Pro, where the 13-dot pitch gave 21.6. Desktop and pad keep the 13-dot pitch. This is 交互设计's option A.
  - **O4.1, the docked bars (§6.7, VL521).** The bars sit at x 23 + 12k, as 交互设计 proposed, and the outline grows a dot each side (102 × 30), so every bar keeps 2 clear dots to it, as between bars, instead of their proposal's 1.
  - **N40, long Latin runs (§5.3, VL521).** A run wider than a line breaks as a Latin word does, filling its line only where no word is forced apart that a new line keeps whole.
  - **N21, CJK on desktop (§3.2).** P is at least min(2, the fit), as 交互设计 proposed.
  - **N59, the strip (§10.1).** The wording changes, not the bake: the bake's own check measured 0.0317 too, and §10.1 had rounded it to 0.03.
  - **N30, key hints (§11).** Yes on desktop and with a pad, off the glass; 教程设计 decides when.
  - **Q1, Q4, Q5** (seen exits, stair doors and tried locks back at their own places): this line agrees (§7.4).
  - Checked: single type 240 cases, 40 differing, all of them the touch map (20) or the docked screen (20); double type differs only on the docked screen; 560 map canvases with 0 faults. The package is regenerated for Phone.json's dot note (N21); the dry run passed at 06:07.

- **2026-12-04 04:41, this line, on 交互设计's ask (04:20): the faces hold every character the phone can show (§5.5, VL519).** The phone files the terminals' OFFICE MEMOs as documents, but the faces were baked from the language tables alone, so the grid port drew what they lacked as `?` (`收件: 全体?户`).
  - The bake now takes its character set from three sources: the tables, the memo sets, and the drill's day and month names the terminal puts in them.
  - Added: ja 58, ko 25, zh-Hans 55 and zh-Hant 60 glyphs, among them 星期二's 星 and 二 (the drill is always a Tuesday). VISITOR gains U+00A0 (`Treppe A` drew `Treppe?A` in five languages) and a § as a guard.
  - The package is regenerated: 11 of 34 files change; names, formats and GUIDs do not. The dry run passed at 04:39.

- **2026-12-04 00:5x, this line: double type is specified and checked (§3.4, VL518).** It is 交互设计's option C for PHONE TEXT SIZE on an iPhone (`briefs/system.md` 00:16). Between A, B and C, 系统设计 or Red decides.
  - This line recommends C, as 交互设计 and 设置菜单 do. If Red wants XAG 101's default size on an iPhone, C′ (double type from the first launch) meets it (§9).
  - Nothing is cut in ten languages. 15 long words in the sample texts break at soft hyphens (§3.4).
  - Single type is unchanged: 240 screens compared dot for dot before and after.

- **2026-12-03 23:40, 游戏视觉: 144 × 192 taken, and §10.2's split with one change of place.** Their `FrontRooms/PhoneDots` shades the dots at native resolution on 交互设计's RawImage; their 3D panel draws the field, the backlight and the dead panel. They withdrew 120 × 160, the yellow-green ink and the multiply composite.
  - Their Q2 changed §2.1: B's off-dots sit 6 % of the way to the dot colour, (12, 29, 26), since field × 1.06 is under one level.
- **2026-12-03 23:43, this line: the assets are packaged** (`W/apply/phone_screen_assets.sh`, §10.3); proposed by inbox that 交互设计 lands them with the dot pipeline.
- **2026-12-03 23:4x, 叙事设计's 97 §3.3 words (signed 23:16, in the tables 23:23):** the Documents heading's `{0} NEW`, the empty lists and `UNTITLED` (§6.3, §6.4). es NO SVC is now `SIN SEÑAL` and fits one line; fr `HORS RÉSEAU` stacks (§4.1). The look draws no OPEN (answered to 设置菜单).
- **2026-12-03 23:01–23:12, 关卡设计 and 交互设计: the room's darkness is in main** as `FrontRoomsPhone.RoomDark` (§2.2).
- **2026-12-03 23:1x, this line: one fixed grid, 144 × 192 dots, on every platform** (§3). PHONE TEXT SIZE scales the dot, never the grid.
  - It matches 游戏视觉's 3D panel (42 × 56 mm active area): a dot is 0.2917 mm. Their first proposal was 120 × 160; this line answered with 144 × 192 (§3.1 says why).
  - Proposed to 游戏视觉 at 23:00 with the split of work in §10.2; taken 23:40 (above).
- **2026-12-03 23:00, this line, to 关卡设计:** a room-dark flag sent with `EnterRoom`, judged by lamp modes only (§2.2). Sent from 23:01 (above).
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
| **B** (PH-B) | `#06100F` (6, 16, 15) | lit `#70E2CA` (112, 226, 202) | 12.3 : 1 | 6 % toward the dots, (12, 29, 26); text 11.1 : 1 against it |

- **Inverse parts** swap the two colours. These are the title bar, the selected row, the warn bar, the active soft key, the current room and stamp tiles.
- **Unlit strip segments** are ghosted at 7.5 % of the dot colour over the field, in both looks.
- **Grain and vignette** (reference renderer):
  - A: grain σ 2.0, vignette 0.07.
  - B: grain σ 1.5, vignette 0.10.
- **Backlight scaling** (wake, low battery):
  - A mixes toward `#141918` (20, 25, 24).
  - B mixes toward `#050808` (5, 8, 8).
- **In game, a lit room's light lands on the glass** (12-10: 游戏视觉's raised plates at the reception's take stand, lamps up, the phone seen about 53° down; 平面视觉's sheets `W/iconography/power_on/out/phone_frames_desk/compare_raised_desk1080.png` and `_iphone16pro.png`).
  - The cells read (136, 197, 180) against A's (120, 196, 181), the field −5 %: dE2000 2.6, the hue 175° against 180°, the chroma 23 against 27. The dots stay (14, 35, 39), dE2000 0.9, so the light lands where the cells are clear, as on a transflective panel, and the text reads 8.2–8.3 : 1 against the table's 7.96 on its cells.
  - **Accepted (this line, 12-10 14:28).** It is the room's light, which a player there sees on everything; it raises the contrast rather than lowering it; and the glass stays the phone's blue-green, dE2000 22 from the glow ink and 16 from GA's cells. Glare that lands on the dots too (smudges, §2.3) is what lowers contrast, and that stays the measure.
  - The table stays the panel's own colours. Check them on a REDUCE SCREEN EFFECTS frame, which has no glare and only the bloom (+2 to +5 R by 游戏视觉's estimate).
  - Checked 12-10 17:3x (VL574): the REDUCE frame confirms the table. The field reads +3.9 / +2.2 / +1.3 (desk) and +3.8 / +2.1 / +1.3 (iPhone 16 Pro) over the table × vignette (117.3, 191.7, 176.8), inside the bloom window; the ink +0.7 / +0.3 / +0.2.
- **The phone's colours mean only the phone.** Its blue-green is not the glow ink's pale yellow-green, not alarm red and not decision yellow.
  - The glow ink means the building's guidance in the dark: the evacuation placard's legend glows in it when its room's lamps fail (`FrontRoomsPhosphor`, ZnS:Cu, sRGB (199, 242, 148)).
  - The terminals keep out of the same colours: they are VGA blue and grey (`research/computer_ui/20_design.md` §8.7). (Until 12-05 this line said "the terminal's glow-ink yellow-green", which read as if the terminals were green.)

### 2.2 When B shows

- **B shows when the current room is dark by its lamps' modes.** That means one of two things:
  - every lamp cell of the room, as `EnterRoom` reports it, has `FrontRoomsMapWorld.LampModeOf` = `Dead` or `Off`;
  - or the room has no lamp at all.
- **Who computes it:** 关卡设计's `FrontRoomsMapWorld.PhoneRoomDark(cells)`, sent as `FrontRoomsPhoneLink.SetRoomDark` at every room entry, at a dock and an undock, and within a second of a mode change (landed 23:01); the view reads `FrontRoomsPhone.RoomDark` (交互设计, 23:12). 游戏视觉's body turns it into the A/B mix with the swap rules below.
- **Pools** are reserved cells today, so a pool room reads A. When pools join runs, a pool room is judged by the pool family's own lamps like any room: B when they are `Dead` or `Off` or it has none, A when one works. The reservation's `Off` never decides it.
  - Agreed by 关卡设计 (23:50). They build it when the pools land: no run makes a pool yet (`FrontRoomsPoolPlan.Plan` has no caller, so pools exist only in scene 4). Until then the rule waits in their state file beside card 7.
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
  - It is a single inversion in one frame, with no fade. The dots' response (§2.4) acts on their ink under the look's colours, so it does not slow the swap.
  - At most one swap per second. A second change waits, so it can never become a flash pattern (WCAG 2.3.1 allows at most three a second).
  - A raise (wake) starts in the current room's look from its first frame.
  - REDUCE SCREEN EFFECTS: a 0.4 s crossfade instead of the instant inversion.
- **PHONE SCREEN (taken by 设置菜单 12-04 00:27, IA §8.2):** AUTO (default) · LIGHT · DARK. LIGHT keeps A and DARK keeps B in every room, the docked screen too. The row shows once look B draws.
  - Why (设置菜单's sources, IA §8.2): XAG 102 asks for a high-contrast mode, light, dark or both, and both looks pass 7 : 1. NN/g finds light reads better for most people and dark faster for some with cloudy eye media, so people should be able to switch.
  - The astigmatism reason this line first gave was not verified, so it is dropped.

### 2.3 The green comparison variant (a preview for Red, 2026-12-05; not a decision)

- **Red, 12-04 23:58, 系统设计's chat (plain user turn, three images, checked):** "同时我喜欢这种绿色的上面也带有屏幕脏污的感觉，在保留你当前做的蓝色的这种UI和板式设计的情况下，我也希望你做一个你之前这种绿色的材质但是应用现在这种UI的版本比对一下。"
  - His images are 游戏视觉's first in-game look of 12-03 (`research/research_notes/游戏内 随身智能设备 界面调研/images/green_smudge_ref_*`).
  - A and B stay exactly as §2.1 gives them. 游戏视觉 builds the variant behind a preview switch and records the videos; Red compares first.
- **The colours** (display sRGB, as §2.1; `W/info_type/phone/out/green_variant/palette.json`, VL546):

| | Field | Dots | Off-dot cells | Unlit (backlight lerp, dead) | Text on its cells |
|---|---|---|---|---|---|
| **GA**, lit room | `#AECB85` (174, 203, 133) | `#102C0A` (16, 44, 10) | field −5 % = `#A5C17E` (165, 193, 126), Red's frame as measured | `#4E6B44` (78, 107, 68), his screen-off glass | 7.59 : 1 (A 7.96), APCA 61 (A 61) |
| **GB**, lamps off | `#071202` (7, 18, 2) | `#9CC420` (156, 196, 32), the LED's lime | 6 % toward the dots, (16, 29, 4) | `#050704` (5, 7, 4) | 8.64 : 1 (B 11.1), APCA 63 (B 76) |

- **Why GA's cells, not its field, carry Red's green.** Below 4 px a dot no gap is drawn (§3.2), so a 1080p player sees the cells around every stroke; the field shows in the strip band and, from P 4, in the gaps.
- **Why the ink is darker than in his frame.** His ink, (48, 80, 34), reads 4.59 : 1, and his smudges would take it under 4.5 : 1 on 55 % of the glass. At `#102C0A` the variant reads at A's tier, so Red compares the material, not the contrast; a real STN's selected dots pass only about 3.5 % of the LED.
- **GB is needed.** B shows in every room whose lamps are Off or Dead (§2.2), and Red's 12-03 rule pairs a dark look with a light one. Without GB a video would keep GA glaring in the dark or fall back to B, two materials in one phone.
- **Smudges** (游戏视觉's window layer) stay as in his frame: a neutral reflection of +0.03 linear luminance at a typical blotch and +0.085 at the strongest, the old clear coat's hotspot left out. GA's text then keeps 5.60 and 3.96 : 1 (A 5.76 and 4.01); 4.5 : 1 fails on 0.5 % of the glass (A 0.4 %). The window reflects little in a dark room, so GB shows almost none.
- **The cost (§2.1, one colour, one meaning).**
  - In a lit room it is small: the placard's glow ink does not glow there, and GA reads as a lit LCD, dE2000 11.7 from the ink's tint on its cells (9.2 on the strip band's field).
  - With the lamps off the green phone lights the glow ink's family of colour in the player's hand, where the evacuation plan's legend glows in the same darkness.
  - Red's own green lit on black would be the ink's chromaticity (Δu'v' 0.007). GB's saturated lime is five times further (dE2000 14.2, and 17.3 from TROUBLE yellow), but still a yellow-green. Only a dark look that gives up the green would separate them.

### 2.4 The panel's response (Red's pick, 2026-12-09 16:37)

*Red, 2026-12-09 16:37:17 PST, 平面视觉's chat (account A, local_0cd8e297, transcript e9db336e, plain user turn): "选择这个", with one image: the right half of `research/power_on/video/phone_boot_panel_response.mp4` at the HALVERSON / VISITOR card, captioned "STN 反应约 200 ms（模型，占位）". The left half was the game as it is today, every dot switching in one frame. 平面视觉 re-rendered the clip 12-09 17:3x with the final captions; its strip still switches in one frame, where the game's eases.*

*16:43:35, same chat (a plain user turn, the reply button): "整个手机屏幕", answering 平面视觉's "Apply the slow response to the whole phone screen, or only the boot?" (the other answer offered: "只在开机时"). 平面视觉 had put it to Red as the LCD panel's own property ("液晶面板本身的特性").*

- **The rule** (this line's model, `W/info_type/phone/power_on.py`: `RATE`, `respond()`): each frame, every dot's shown ink moves toward the content's ink. A dot that inks moves 0.30 of the way a 60 Hz frame, one that clears 0.18. It never passes its target.
- **Frame-rate independent:** time constants τ = 46.7 ms inking and 84.0 ms clearing. A frame of Δt seconds moves a = 1 − exp(−Δt / τ) of the way: 0.30 / 0.18 at 60 Hz, 0.51 / 0.33 at 30 Hz, 0.16 / 0.09 at 120 Hz. 10–90 % takes 0.10 s inking and 0.18 s clearing; 99 %, 0.22 s and 0.39 s.
- **Where: the whole phone screen** (Red, 16:43). Every screen the LCD shows, the boot one of them, and the whole glass: every driven dot of the matrix and every segment of the strip (§4.1: the battery's outline and bars, the date's cells, the legend), each one's lit amount easing at the same rates. This line reads 整个 as the whole glass: the strip is part of that screen, and the response was put to Red as the panel's own. The preview switched the strip at once; it changes seldom (the battery, the date, the legend, the boot's lamp test, the docked bar), so the difference is small.
- **What it leaves alone:**
  - the look: it acts on the dots' ink, under the look's colours, so the A/B swap stays one frame (§2.2) and REDUCE's crossfade stays 0.4 s;
  - the backlight (the wake's ramp, the low warning's flicker) and the ghosted segments (7.5 %, never driven);
  - every screen's layout, state, trigger and timer (§6, §8). It only slows each dot's change and never carries it past the content, so it adds no change of its own: the boot's flash count passed through these rates (VL560).
- **What it changes in motion** (at 60 Hz):
  - 交互设计's deal: a card held 1/30 s at each step reaches 51 % ink before it moves on, so the steps leave trails, as in Red's frame. A page has settled (old ink under 10 %, new over 90 %) about 0.18 s after its last card lands.
  - The landing tick (§6.1) becomes a soft dotted pulse: its every-fourth dots peak at 76 %, the others at 51 %, and it fades over about 0.2 s instead of going after 4 frames. There is still no tick under the reduce settings.
  - The lost arrow's 1 Hz blink (§7.4) keeps its contrast: 100 % at the end of the on half, 0.3 % at the end of the off half.
  - A line scroll or a moved selection shows both places for about 0.1–0.2 s, and a held scroll smears. A still screen is as crisp as before.
  - A date digit passes through the union of its old and new segments, since a new segment inks faster than an old one clears. 09 → 10 reads 08 from 17 to 83 ms: the new lower-left segment has 51–88 % of its ink while the old middle one keeps 67–30 %. 13 → 14 and 14 → 15 pass a 9, and 16 → 17 an 8; E4's -90 → -89 shows -88 for the same tenth of a second at each end. **Kept** (this line's call, 12-11, on 游戏视觉's sheet 2, VL575):
    - a 7-segment STN does this, and the glass is one panel at one pair of rates (Red's 整个手机屏幕);
    - the date changes only at local midnight, at the boot's lamp test and at E1's and E4's edges, and a DateWrong holds 3 s, so a tenth of a second reads as the change, not as a date;
    - a rate shared by a digit's segments still shows the 8 at half ink; only switching the date's places at once removes it, and that would also stop the lamp test fading into the date;
    - REDUCE SCREEN EFFECTS switches it in one frame.
- **REDUCE SCREEN EFFECTS: off** (§9's "no smear"; 设置菜单's IA §8.2 already has it: the ON state "drops … the panel's response"): every dot switches in one frame, as before. REDUCE FLASHING alone keeps it (IA §8.2 gives that row only the steady warning and the still docked bar), since it only slows changes.
- **Wiring** (游戏视觉's: `FrontRoomsPhoneLCDResponse` in main, `_FR_LCDRate` = this frame's a for inking and clearing; this line's reading of main at 16:4x, for them to confirm):
  - the content's codes become ink first: the view's mask holds 1 or 2 for an inked dot, so the target is 1 for any texel that is not 0, not the texel's value;
  - the shown texture keeps fractions (16-bit float): at 8 bits, with rounding, a clearing dot sticks at 2/255;
  - both readers take the shown ink as it is. Today `FrontRoomsPhoneDots.shader`'s `FRPD_DOT` (`step(1e-4, …)`) and `FrontRoomsPhoneLCD.shader`'s `FRPhoneMaskDot` (`step(0.5 / 255, …)`) round it to on or off, which would ink a dot at once and hold a clearing one full for about 0.3 s, then drop it. The dots' maths (`FrontRoomsPhoneDots.hlsl`) already mixes a fractional ink as the preview did (display values, weighted by coverage);
  - under REDUCE SCREEN EFFECTS, a = 1: the content as it is.
- **The strip** (in since 16:43's whole screen). 游戏视觉 picks the way on cost: a pass on `_StripTex` that rebuilds its mips, or a per-part ease in 交互设计's `FrontRoomsPhoneStrip.Compose`. Either is right for the glass if:
  - only the lit coverage (R) eases, toward each part's target, at the dots' rates; the ghost coverage (G) composes as it is and never eases;
  - what the glass reads is eased at every size it is read at (the mips PhoneDots samples), so near and far agree;
  - a part going from ghost to lit shows 30 % on its first 60 Hz frame, never under its ghost, and one going from lit to ghost fades from full to 7.5 %.
- **History** (this line's rule for the look; asked by 游戏视觉's wiring, 17:23):
  - the response eases only changes in what the glass shows. Where a texture is rebuilt or swapped (each dock's set, A78's hand-over between the layer and the raised panel), the history carries over or starts from the picture already shown, so nothing eases in or out because of how it is drawn;
  - where the content itself changes (a page, a blank, a set-aside), it eases like any change;
  - Dead: the drive stops, so the dots clear at the clearing rate while the backlight goes out at once (§8). In a dark room none of it shows; if it costs more than it shows, at once is acceptable;
  - the settings preview may take it or not: it shows sizes and looks, not motion.
- **Checked in game** (12-10 17:3x by this line on account A; written 12-11 after the drive's rebuild; VL574 PASS). 游戏视觉's before / after sheets of 12-10 17:20-17:27, with main's `FrontRoomsPhoneLcd.cs` 941fb7e0 (the first-raise fix in) and `FrontRoomsPhoneView.cs` 060732bf, read against this section:
  - page change in look A (Notes to Documents, the B deal with ticks): the old rows' steps leave a doubled ghost from the first frame, the pages overlap mid-switch, and at 250 ms (50 ms after the last change) Documents reads with faint remnants;
  - the landing tick: a soft dotted line at 117-167 ms, still fading at 250 ms;
  - a held scroll (a line a frame for 133 ms) smears while it moves and reads at 250 ms; the reader's 14-line jump shows both texts for about 0.1 s, the new one dominant by 117-167 ms;
  - the cold boot's edge frame: each band fades in (30 % on its first frame) and is complete by 250 ms;
  - look B: the trails are lit instead of dark; the page reads at 250 ms, and the lit ghosts on black are a little more noticeable than A's dark ones (told to Red 12-10);
  - iPhone 16 Pro: partly inked dots stay dots on the grid, with no bleed into the gaps;
  - REDUCE SCREEN EFFECTS is crisp (`Response Active False, StripResponse Active False`), and its colours confirm §2.1's table;
  - the strip by GPU readback, 114 / 114: lighting 30, 51, 66, 83, 92, 97, 99.5 % at 17-250 ms; going out 83, 70, 59, 42, 31, 20, 12 % down to the 7.5 % ghost, which never eases; settled in 0.65 s; exactly this section's model.
  - Dead: 游戏视觉 chose "at once", which the History allows.
  - The sheets: `research/info_type/images/vl574_phone_response_desk1080.jpg` and `vl574_phone_response_iphone16pro.jpg` (游戏视觉's, restored 12-11 from A's copy on the internal disk).
- **Checked in game, sheet 2** (12-11 03:1x by this line on account B; VL575 FLAG, PASS after one re-run at 05:2x). 游戏视觉's sheets of 12-11 02:54 (main b79643ab, their run 352 / 0), read once against this section:
  - the strip: a battery bar, the date and the strip going off follow the curve within 0.3 points in both looks at both sizes (look A's 6th bar 29.9 / 50.9 / 65.7 / 75.9 / 88.2 / 94.3 / 98.0 / 99.6 %); at rest within 0.5 levels of the table × vignette;
  - the dock: a charge step on the curve in look B and 3–5 points ahead in look A, where the docked glass's own glare lifts the dark dots more than the field (optics, not the response); at rest the picture without the response;
  - the far view: the matrix keeps the near curve and settles within 1 level by 250 ms from 0.12 to 1.70 m, crouched and standing too; the glass's mean at rest holds within 1 level;
  - two faults, 游戏视觉's, each to one short re-run: A78's crossfade pales the text for two frames each way (A up to 63 levels lighter, B 25 darker; the response-off row shows it too, so it is the crossfade's); from 0.30 m the strip reads up to 27 levels heavier (47 on the battery) while it eases and steps back when it settles;
  - the re-run (12-11 05:2x, read once by this line): both faults are fixed. 游戏视觉's packages `phone_lcd_crossfade` (`FrontRoomsPhoneLCD.shader` e11be8b4) and `phone_lcd_far_strip` (`FrontRoomsPhoneLcd.cs` 4aafed1a, `FrontRoomsPhoneLCDResponse.shader` 9318d130) landed 05:19, and their run rerun1_0508 used sheet 2's clone, harness, stage and frames (89 checks, 0 failed). The crossfade frames are within 1 level of the two pictures alone in both looks on both screens (wanted within 2); look A's ink at RW 1/3 and 2/3 is the layer alone's (11.4 / 35.7 / 39.6), and the RW 0 and RW 1 frames are byte for byte sheet 2's. The far strip, the response on against off, is within 1 level at every view and every column up to 617 ms, the strip's last eased frame, so nothing steps when it settles; the matrix and the crisp strip are byte for byte sheet 2's. Each of the shown strip's levels 1 and below is now the strip's own CPU mip plus the eased difference, which is 0 wherever nothing changes. Its top level is as before, so the strip read near (1:1, 50 %) is unchanged; the docked strip at a distance is the far set itself;
  - the date's 08 is kept (What it changes in motion, above);
  - flag, accepted for the bench: in its lit room the docked glass's glare lands on the dots and puts the text at 5.6 : 1 (the table 7.96, the held glass 7.8), above 4.5 : 1; a game room's dock is read in E01's frames if they show one;
  - the sheets: `research/player_phone/sheets/phone_lcd_response_desk1080.jpg` and `phone_lcd_response_iphone16pro.jpg`, and the re-run's before / after `phone_lcd_fixes_before_after.jpg`. Their date's -93 is the harness's own text; the game prints -90.

## 3. The dot grid

### 3.1 One grid: 144 × 192 dots

- **The screen is 144 dots wide and 192 tall (3 : 4) everywhere:** desktop, iPhone, iPad, and the docked world screen.
- **On 游戏视觉's panel** (42 × 56 mm active area) a dot is 0.2917 mm, about a Game Boy's dot.
- **Why 144 × 192:**
  - at 1080p and 100 % a dot is 2 px, so the body is XAG's 18 px exactly and the glass is 288 × 384 px, about D7's 36 % of the view height;
  - it holds 10 lines of 22 columns (notes: 20), and the strip keeps NO SVC beside the date;
  - every screen is laid out once and checked once in ten languages (VL517), with no reflow between sizes;
  - a real panel has one electrode grid, so the dot count never changes.
- **Not 120 × 160** (游戏视觉's first proposal): 8 lines, 17–18 columns, and NO SVC never fits. Its only gain is text 20 % larger on an iPhone in landscape.
- **Not Measure's variable grid** (146 × 194 at 100 %, 122 × 162 from 125 %): two layouts to check in every language, and a dot count no panel has.

### 3.2 Dot size

- **One dot is P screen pixels.** The body is 9 dots: cap height 7 plus descender 2.
- **Desktop: P = 18 × view height / 1080 × PHONE TEXT SIZE / 100 / 9.** That gives P 2 at 1080p and 100 %, and P 4 at 200 %.
  - **On a CJK screen P is at least min(2, the fit)**, the fit being the largest P whose glass fits the view. A half-dot is then never under 1 px where the glass fits (N21, 12-04).
  - Without the floor, a 720 px window gave P 1.33 and half-dots of 0.67 px, and the 16-dot faces turned grey. With it, the phone takes about 53 % of that window's height instead of 36 %: legible type wins over proportion.
  - **Short views from ASPECT RATIO** (设置菜单, main 12-11 20:42): a ratio wider than the display gets the largest crisp size of its shape, with bars. 32:9 on a 1920-wide display would be 1920 × 540: Latin P 1.0 (a 9 px body, dots without gaps), CJK P 1.6 (the place's fit, so the floor of 2 cannot hold; half-dots 0.8 px), PHONE TEXT SIZE up to 160 % before the type doubles; the worst case before was the 720 px window. On this line's ask 设置菜单 offers a shape only where its crisp size is at least min(720, the display's height) tall, plus the shape already on screen (landed 12-11 21:05, `FrontRoomsDisplay.AspectOffered`), so 1920 × 540 is gone. The short views left are 2560 × 720 at 32:9 (Latin 1.33, CJK 2) and 1920 × 822 at 21:9 (Latin 1.52, CJK 2), no worse than the 720 px window (VL591).
- **Handhelds: P = the smaller of the text size and the fit.**
  - Text size: 0.18 in × pixels per inch × PHONE TEXT SIZE / 100 / 9 (XAG mobile).
  - Fit: the largest P whose 144P × 192P glass fits the height the handset may take (Measure's safe area and D7), and since A78 the cap that keeps the phone's body out of the left half of the picture (§3.3).
  - iPhone 15 Pro in landscape (1179 px tall, 460 ppi): if the glass may take 85 % of the height, P is about 5.2. The body is then about 47 device px, 0.10 in (2.6 mm), close to iOS body text (17 pt). No 3 : 4 panel of 192 rows can reach 0.18 in on that height, and the text-size setting cannot raise it.
  - iPad 10th gen in landscape (1640 px tall, 264 ppi): P 5.28 at 100 % (XAG's 0.18 in), with room up to about 135 %.
- **P may be fractional.** The dot shader computes exact box coverage per pixel, so dots stay even at P 2.5 or 2.67, with no alternating 2/3 px beat.
- **Dot gap** (changed 23:1x):
  - none when the dot is under 4 px;
  - 1 px from 4 to 8 px;
  - above that, 0.12 × the dot.
  - The first rule put a 1 px gap on a 3 px dot (150 %): a third of every dot went, and the text turned grey (VL516).
  - **Where:** after the dot, right of it and under it: a dot covers [kP, (k+1)P − gap) on each axis. At a whole P the dot is whole pixels and the gap one whole pixel (游戏视觉's proposal B, taken 16:47; PhoneDots `FRPD_GAP_LEAD` 0, main 12-04 16:45). The centred box before drew the gap as two half pixels.

### 3.3 Measure

`FrontRoomsPhoneView.Measure` decides P (§3.2) and places a glass of 144P × 192P px. **On a handheld it stands at the far right (A78 option A, Red 12-04 20:39):** its right edge on the bleed safe area's right edge, its bottom where Measure put it before (on the Duo lifted clear of the corner and camera: the outer display's turn 4 to 78 pt, the inner to 55 pt), never mirrored (Red 20:35: "这个不对，肯定是手机要在右侧，因为移动虚拟摇杆一直在左侧"). **The desktop stands at the right too** (Red 12-05 08:07:22, "右边 + D2", §0; it replaced the bottom centre and the slide from 125 % of Red's 12-04 20:44): the body's right edge 24/384 of the glass's height in from the view's right edge, and a third of the body's reach below the glass in view (the glass's bottom 2.104 h / 3 over the frame's bottom), every term scaled with the glass, so 1080p at 100 % is (1526, 269, 288 × 384). The glass grows with PHONE TEXT SIZE while that place holds (DesktopFitDot: its top under the frame's top less the 2.6 % gap, the body's box 20 u right of the middle, u the HUD's unit); past it the type doubles (from 175 % at 16:9). The LEFT-HANDED switch is gone (the stick is always on the left), and narrow iPad windows are not capped for now.
- **The cap** (D21's `HandheldGlassCap = BodyHalf`): the phone's body never crosses the picture's middle. P ≤ floor(192 × (safe.xMax − view.x / 2 − 1.5) / (72 + 192 × BodyLeftOfHeight)) / 192, one more term of P_fit, the smallest over both hands and, on the Duo, both turns (one size per display). Text at the cap and the steps under it: VL526 and 交互设计's `research/interaction/phone/handheld_place.md` §2.2, §10. It reads at every cap: no device goes below the iPhones' own sizes, which C was decided on.
- **No PHONE key while the phone is up** (Red 20:39: "OptionA，并且按钮不应该是Phone，而是直接在手机覆盖的区域作为trigger area，然后从左向右滑把手机暂时撇在一边。"): a swipe from left to right on the phone sets it aside; 交互设计 builds it, 游戏视觉 the sideways motion. Nothing on the glass changes.
- **Wide displays** (ASPECT RATIO, 设置菜单 main 12-11 20:42; VL591 DONE). The phone's canvas is ConstantPixelSize 1 and P follows the view's height, so at 100 % the glass is 35.6 % of the height on every ratio. The HUD's ScaleWithScreenSize (41 % larger against the height at 32:9 until 关卡设计's hud_match_wide, 12-11 21:16, made it follow the height on wide views) does not reach it; only DesktopFitDot's crosshair margin is in the HUD's u, which it reads as √(x/1920 · y/1080). On a view wider than 16:9 that is no longer the HUD's unit, but there the tall bound binds first at every height, so the margin never acts (交互设计's note, 12-11 22:3x; kept). The place keeps to the view's right edge, so the glass's centre stands 0.66 view heights from the crosshair at 16:9, 0.57 at 16:10, 0.94 to 0.96 at 21:9 and 1.55 at 32:9: on 27", 34" and 49" panels seen from 70 cm, 17.5°, 24.6° and 36.6°. **Red's pick (12-11 22:29, "留在16:9框内", §0):** on a view wider than 16:9 the place is measured in the centred 16:9 frame of the same height: safe.xMax becomes min(safe.xMax, floor(view.x / 2 + 8 / 9 × view.y)) in Measure's desktop branch and in DesktopFitDot (built: 交互设计's land_phone_wide, 12-11 22:35, as `DeskRight` = min(safe.xMax, floor((9x + 16y) / 18)); their GestureTests DesktopWideFrame gives the glass below exactly), so the phone stands where 16:9 players read it (0.66 h, 17.5°); 16:9 and 16:10 do not change. Expected glass (x, y from the bottom, w, h) at 100 %: 2560 × 1080 (1846, 269, 288, 384), 3440 × 1440 (2474, 359, 384, 512), 5120 × 1440 (3314, 359, 384, 512). The aside still runs to the view's own edge (FrontRoomsPhone.AsideTravelPx = Screen.width − BodyRect.xMin + 3 % of its width), so on a wide view it travels further: about 1,100 px at 3440 × 1440 and 1,940 at 5120 × 1440 against 660 at 2560 × 1440; 游戏视觉 keeps its time on every aspect (12-11 22:3x: the aside 0.30 s, the return 0.35 s, 0.20 s under Reduce Motion), and as their follow-up (FrontRoomsPhoneBody only; AsideTravelPx and 交互设计's timing stay) the sideways travel on a desktop view wider than 16:9 stops at the 16:9 frame's right edge plus the phone's width while the hand lowers it below the view's bottom, so it leaves out of the frame's bottom right as at 16:9 and never streaks across the side area. 游戏视觉's body follows the core's ScreenRect, so the hand-over stays registered. 关卡设计, whose HUD it is, builds its content frame on this same rule (12-11 23:0x, on Red's ask to them for a centred content container on ultrawide, as they report): the centred 16:9 of the view's height, whole at 16:9 and narrower, handhelds untouched; the HUD, the settings sheet and the phone line up. Their 32:9 capture comes to this line for one alignment check. Numbers: `W/info_type/phone/aspect_place.py`; sheet: `research/info_type/images/vl591_phone_aspect_ratios.jpg`.

- The reader no longer grows: it has the same 10 lines and scrolls.
- A separate PHONE SIZE setting would do the same as PHONE TEXT SIZE, so the two become one (§9).
- **Short screens.** The renderer still knows the rules for screens under 150 dots tall (the map drops its name line, the reader's head scrolls). The fixed grid uses them only in double type (§3.4).

### 3.4 Double type (past the fit; option C, Red's pick 2026-12-04 14:05)

- **When.** PHONE TEXT SIZE may ask for a bigger dot than the glass allows. On every iPhone held sideways that happens from the first step above 100 %. The dot then stays at the largest the glass allows and the letters double, so the phone never shrinks as text grows. Where single type reaches the asked size (desktop, and an iPad up to its fit), nothing changes.
- **What doubles:**
  - every letter: the VISITOR face's 5 × 11 bitmaps drawn 2 × 2 in 12 × 24 cells. The body is 18 dots, 0.20 in on an iPhone 16 Pro;
  - every icon that stands with words: soft keys, floor triangles, the bullet, the unread dot, the stamps, the zoom keys;
  - CJK: the same 16-dot faces, set on whole dots (16 × 16) instead of half-dots.
- **What stays single:** the strip, the map's drawing and its marks, the desktop pointer (the map's 7-dot arrow: not type, and it stands with no words; confirmed to 交互设计 19:02), rules and hairlines, the 4-dot margins and the scroll bar.
- **Metrics:**
  - the line pitch is 28 dots, 1.56 × the body as in single type;
  - the soft-key band is 28 dots and a heading 30;
  - room: 5 lines under the strip, 4 under a heading, 3 with the warn bar too;
  - columns: 11 in the reader and the toast, 10 in notes and documents (the bullet or the unread dot takes the first), 8–9 CJK characters.
- **Screens:**
  - **Map.** The heading and its triangles double. The drawing keeps 100 of its 120 rows. The room's name line gives way, as on the old short screens; the drawing's here mark stays. The stamps sit in 18-dot boxes; on touch the six keys take the 24-dot columns, 6 dots apart (§6.2).
  - **Notes.** Each wraps at 10 columns, so one note may fill the room; the list scrolls.
  - **Documents.** The list shows titles only; the place heads the reader. It scrolls line by line and keeps the selected title whole.
    - The heading keeps the unread count in every language: DOCUMENTS and its words, DOCUMENTS and the dot, then the tab's own word (DOCS, ДОКУМ.) with the words or the dot.
    - In VL518: en `DOCS 1 NEW`; de `AKTEN 1 NEU`; es, fr, pt-BR and ru the tab's word and the dot; CJK the words.
  - **Reader.** The head is not pinned; it scrolls with the text. No hanging indent: at 11 columns it left one-word lines. A document's first screen is mostly its head.
  - **Soft keys.** Latin languages show icons alone; CJK languages show words alone.
  - **Warn bar and toast.** Every LOW BATTERY and RECHARGE fits one line (11 letters at most). STAND STILL TO READ takes 1–3 lines; ja and ko take two, balanced (§6.6).
- **Long words.** The view breaks a word only where the word is longer than its line: after a hyphen it has; else at a soft hyphen (U+00AD, drawn as -); else before the last column, adding a hyphen.
  - **The soft hyphens come from a phone-only list, not from the text.** 交互设计 chose this at 14:35 on 叙事设计's finding; this line agrees (14:44).
    - `Assets/Resources/Phone/PhoneHyphens.txt`, beside `Phone.json`, holds 叙事设计's signed words: 97 §3.5, 87 words (de 37, ru 18, fr 16, es 9, pt-BR 7), one language a line, `·` = U+00AD.
    - 交互设计 lands it with the double-type build. 叙事设计 owns the words; this package's apply script writes only its own paths, so it never touches the file.
  - **Why not in the tables.** The same table rows and OFFICE MEMO sets feed two renderers that do not know U+00AD:
    - the close-up's TEXT panel (legacy `UI.Text`) draws IBM Plex Mono's and Source Serif 4's hyphen for it, and Bayon's empty box;
    - the terminal's grid draws `?`.
    So the tables and the memo sets carry no soft hyphen.
  - **How the view uses it.** In a token longer than its line, it looks up each run of letters in the screen language's list: an inner apostrophe is part of the run (' and ’ alike), any case matches, and only a whole word counts.
    - A match takes U+00AD at its marks. Its case, the punctuation around it and a U+00A0 stay as they are.
    - Then the rule above runs, taking the last mark that fits. A word missing from the list breaks as before.
  - **The reference does the same** (`lcd_render.mark_word`, in `Canvas.wrap` before `split_long`). It reads main's `PhoneHyphens.txt`, or 97 §3.5's block until that lands (sha1 5399f9c1, the same 15 lines).
  - **Checked against every string the phone shows** (12-04 14:42, `long_words.py`, `out/phone_long_words_check.txt`).
    - The scan covers 97 §4.3's documents, the room names, the ForeignNote lines and the screen words, in each language. Each string is wrapped at the width it is shown at: 10 columns in Notes and Documents, 11 in the reader and the toast.
    - 70 tokens in five languages are longer than their line: de 30, fr 12, ru 11, pt-BR 9, es 8. None in en or CJK.
    - With the list, no break is forced and no piece is under two letters.
    - 32 of the list's words never reach a place where they are longer than their line in this scan: plan bodies, which the phone never draws, or words that fit the reader. A mark acts only on a word longer than its line, so they do no harm.
  - **VL518 now reads the list** (`double_sheet.py`). It renders pixel for pixel as it did with its own sample marks, with the same fit report. Its 15 words break where 叙事设计 signed them.
- **What reading costs.** The charger card takes about 2 screens in single type. In double type it takes 8–10 screens in Latin languages and 4–6 in CJK.
- **Checked (VL518, `out/phone_double_type_fit.txt`).** Covered: ten languages; the map, notes, documents, the reader, the warn bar with the toast, the empty lists, NO PLAN STORED and the B3 floor label.
  - Nothing is cut and no break is forced.
  - The floor labels clear their triangles, and on touch every key keeps 6 clear dots to the next (§6.2).
- **Renderer:** `lcd_render.build(..., t=2)`.

## 4. Layers

### 4.1 The annunciator strip

The strip takes rows 0–11, with 2 clear rows below it, so the matrix starts at row 14. It is drawn as vector shapes or sprites, outside the matrix. Each segment lights and clears through the panel's response (§2.4), as the matrix's dots do; the ghosted ones stay at 7.5 %.

- **Battery:**
  - outline 27 × 9 dots, 1-dot stroke, corner radius 0.8;
  - nub 1.7 × 3.8;
  - 8 bars, each 2.15 × 5.2, at a pitch of 2.95. `Segments` of them are lit and the rest ghosted.
- **Date:**
  - 7-segment MM-DD-YY;
  - digit 5 × 9, advance 7, slant 0.10, stroke 1.15, gap 0.3. The dash is segment g.
  - Centred, or centred between the battery and the legend.
- **Legend: printed glass, one per market**, from the language table's `NO SVC`.
  - Latin and Cyrillic: Oswald Bold, cap 7 dots, tracking 0.55. CJK: Noto Sans SC, TC, JP or KR Bold, ideographs 6.2 dots tall.
  - The room it has is from the date's end + 5 to the right margin, 42 dots, with the date pushed left if it must be.
  - **One line** when it fits: en `NO SVC`, de `KEIN NETZ`, es `SIN SEÑAL`, ru `НЕТ СЕТИ`, ja `圏外`, zh `无服务` / `無服務`.
  - **Set narrower**, down to 85 %, when it is up to 15 % too long: ko `통화권 이탈` (about 98 %).
  - **Two words stacked** in small capitals (cap 4 dots, baselines 5.4 and 10.9) when it is longer still: fr `HORS / RÉSEAU`, pt-BR `SEM / SERVIÇO`.
  - A single word that fits none of these is left off.
  - 叙事设计's short forms (97 §3.3) brought es to one line. A form of at most 42 dots (about 9 Oswald capitals) would do the same for fr and pt-BR; stacked, they read well as they are.

### 4.2 The matrix

The matrix takes rows 14 to H−1. Each dot has three values: 0 off, 1 on, 2 pattern. Pattern dots draw as on; the value only marks the walked-room fill.

### 4.3 CJK (double density)

- CJK glyphs sit on half-dots (P/2). Each is 16 × 16 half-dots. Latin inside a CJK line uses half-width glyphs (8 × 16 half-dots).
- Each language has the 16-dot bitmap face of its own period (VL516):
  - zh-Hans and zh-Hant: Unifont 17, 16 × 16 song style (SIL OFL 1.1, dual with GPL 2+ and the font exception);
  - ja: Shinonome 16, JIS X 0208 (public domain), the X11 and PC-98 lineage;
  - ko: Neodgm (OFL 1.1), the DOS Dunggeunmo lineage, with its own half-width Latin.
  - Anything a face lacks comes from Unifont, so a line never shows a box. Japanese half-width Latin is Unifont's.
- A glyph's top sits at 2 × (line top) + 6 half-dots.
- At P 2 a CJK glyph is 16 px tall. That is FrontRoomsLanguage's MetaFloor for dense CJK on desktop.

## 5. Type

### 5.1 The VISITOR face (`lcd_face.py`)

- 234 glyphs, Latin and Cyrillic, taken from the terminal's C20 hand. With `\ { } ° × •` (23:3x) every character of the six Latin and Cyrillic tables has one; `×` is 3 × 3, smaller than `x`.
- **Added 12-04 (§5.5):**
  - U+00A0, the no-break space the memos set in `Treppe A`: blank, as the space.
  - **§**, a guard (no shown text sets it yet). It stays in the 5 × 7 box, as a 1990s LCD sets it: two open s-curves round a loop, four bars. S has three bars and 8 has closed sides.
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
- **Notes with a `·`** break at it when the part after it fits a line of its own: `LEVEL B3` / `YOU ARE HERE`, not `LEVEL B3 · YOU ARE` / `HERE`.
- **Numbered lines** (the charger card's 1–4) hang from their number, as header fields do.
- **Chinese and Japanese** break between any two characters, and a Latin run stays whole unless it is wider than the line (below). No line starts with closing punctuation, a small kana (ぁぃぅぇぉっゃゅょゎ, ァィゥェォッャュョヮヵヶ), ー or ・. A `·` at a break is dropped, and no line starts with a space.
  - **Nothing hangs past the column (12-04, 交互设计's 18:55).** Where such a character would start a line, the character before it goes down with it (追い出し), with any such characters between them; the shorter line stays short. Hanging it at the line's end, as before, let 。, ）, ー or っ reach the scroll bar (148 lines in each Chinese and 142 in Japanese of every string the phone shows, at t 1 and 2; now 0). Only a line of one token still hangs.
- **Korean** breaks between words (어절), as its text is spaced; a word longer than the line breaks anywhere.
- **A Latin run wider than a line in CJK text** (a tag, a code; N40, 12-04, VL521) breaks as a Latin word does: after a hyphen of its own, else before the last column with a hyphen added.
  - It fills the line it starts on when it can break there at a hyphen of its own, or when even a fresh line would have to force the break.
  - Otherwise, or with under 3 columns left, it starts the next line, so a word is never forced apart that a new line keeps whole.
  - Korean uses the same rule for a Latin run; its own long words still break anywhere. Nothing runs off the glass.

### 5.4 Strike

- A done note keeps a 1-dot strike through the middle of the x-height: row 5 of the cell for capitals, row 6 for mixed case.
- In CJK the strike is 2 half-dots through the middle of the glyph. It is trimmed to the last ink, so it never runs through a final 。.

### 5.5 Character set (12-04, VL519)

- **Every face holds every character the phone can show in its languages.** The bake reads three sources from main (`bake_assets.py`, `shown()`):
  - **The language tables:** the translations, and the English keys a missing translation falls back to. Room names, LEVELs, plans, the charger card and their notes come through them. Comment lines (`#`) and the note column are never shown, so they are skipped.
  - **The OFFICE MEMO sets** the phone files as documents: `WorldText/<lang>/Terminal/Content` and the English `Terminal/Content`, every string but `_about`.
  - **The drill's day and month names** that `FrontRoomsTerminalContent` puts in the memos, with their `:U` capitals. They live in code, so a scan of the files misses them.
- **Guards:** § in every face, and U+3000 in the CJK faces. No shown text sets them yet.
- **Controls and format characters are not drawn.** A soft hyphen (U+00AD) is a break, which the layout draws as `-`.
- **A character VISITOR lacks stops the bake,** and it is drawn in `lcd_face.py`. The CJK faces take theirs from their bitmap fonts.
- **A changed table, memo set or name list needs a rebake,** or its new characters draw as `?`.

## 6. Screens (layout in dots, y down from the top of the glass)

### 6.1 Shared parts

- **Warn bar** (`LOW BATTERY`, `RECHARGE`):
  - an inverse band at rows 14–26 with the word centred;
  - the content moves down 14.
- **Remedy line** (TW6, 交互设计 · 手机与规则教学 staged 12-19; 教程设计's plan §3d P6; 叙事设计's words, ten languages; signed here 21:16 with one change):
  - `CHARGE AT AN OUTLET` under the warn bar, ink on the field, each line centred and wrapped between the 4-dot margins as NO PLAN STORED; the page starts under it;
  - it comes and goes with the warn bar (or once learned: a dock while warned), so it moves nothing the warn bar does not move;
  - single type: one line in every language (the Map's area top 119 → 126 at zoom 8);
  - the Map draws it only where the map keeps at least 24 dots (three cells of the middle zoom) between the switcher and the name line (the palette in double type): every language in single type, the one-line languages (zh, ja, ko) in double type; the others leave it to the list pages;
  - **asked (12-19):** in double type a remedy of two or three lines must not be pinned on Notes, Documents or the reader, where it would leave 0–1 lines of their room; it heads the page's content and scrolls away with it, as the reader's head does (§3.4). A one-line remedy stays pinned.
- **Soft keys:**
  - a rule at H−15, with the keys at H−13 to H−1;
  - each key is a 7-dot icon, 4 dots of space, then the word;
  - the keys are equal widths when every word fits its share. Otherwise each key is its content plus an equal share of what is left;
  - if even that fails, every key shows its word alone (equal, then proportional): de `KARTE NOTIZEN AKTEN`, ru `КАРТА ЗАМЕТКИ ДОКУМ.`;
  - only if that fails too do all keys show their icon alone (no language does today; VL516);
  - the active key is inverse, with 1-dot gaps between keys.
  - The reader has one key, `← BACK` (zh `返回`).
- **Heading** (`NOTES 5`, `DOCUMENTS 4`):
  - the title sits at the left margin (4) and the count at the right;
  - a rule runs at the line's last row, and the content starts 2 rows below it.
- **Scroll bar:** 3 dots at the right edge, made of a dotted track (1 on, 1 off) and a solid thumb of at least 6 dots.
- **Landing tick** (a mark in motion only; 交互设计's page switch, option B · 点阵版, Red 12-05 16:18; this line agreed at 16:23):
  - a one-dot dotted rule in the reader rule's own dots: every second dot from x 4 to 138 for 1/30 s, then every fourth dot from x 4 to 136 for 1/30 s (the binary fade), from 2/30 s after its item is written (on the glass the panel's response softens it into a dotted pulse, §2.4);
  - on the second row of the gap under each list item that lands whole (Notes' 4-row gap; the middle row of Documents' 3-row gap), the same ink as the dots, one dot thick in double type too, whole dots (2 × 2 half-dots) on a CJK screen;
  - never under a heading, on the Map, in the reader, under an item the list's bottom cuts off, or in the settings preview; none under Reduce Motion, REDUCE SCREEN EFFECTS or REDUCE FLASHING;
  - checked on every list in ten languages, single and double type (plain, foreign note, low battery, selection): no tick row holds ink, and at least one clear dot row stands above and below it.
  - The deal itself (bands, card steps, timings) is 交互设计's (`~/FrontRoomsInteractionWork/phone_motion/final/SPEC.md` §8). Its mid-switch frames clip text at the glass's edges by up to 12 dots (a heading's `1 NEW` reads `1 NE` for a frame or two) and show old rows cut by new bands for one or two frames (half a map under the first note, a lone line); Red saw them in the clips when he chose B. This line agrees to them too (16:24): they last at most about 0.1 s in the mask, in motion, and change no glyph or layout. On the glass the panel's response (§2.4) leaves the cut rows fading for about 0.18 s more, with trails behind each card step. They cannot read as PlanGarbled, which is one still wrong frame held 2 s.

### 6.2 Map

From the top:

1. The floor switcher, `◀ LEVEL n ▶` (zh `第 n 层`), with 4 × 7 triangles at the margins. Where the word and the floor would come within 2t dots of a triangle, the floor stands alone (`◀ B10 ▶`): in double type fr NIVEAU B10–B99, and floors 101 and up in five languages (12-04, 交互设计's 18:55). Every language and floor from B99 to 199 clears by 2t in single and double type.
2. The map area.
3. The current room's name line: a `■` mark, then the room word from 叙事设计's list (97 §3.1). A word too long to follow the mark gives the mark up and keeps its words.
4. The stamp palette: 4 keys, each 11 × 11, with the selected one inverse. It shows on every platform: Q cycles and E places. On desktop and with a pad the keys sit at a pitch of 13 from the left margin (x 4 + 13k).
5. **On touch** the zoom keys − + join the row, and the six keys take one 24-dot column of the glass each: the soft keys' equal shares halved (N14, 12-04, VL520).
   - Each box is centred in its column, to the floor as every centring here: x 6 + 24k in single type, 3 + 24k in double (18-dot boxes).
   - The column is the key's hit width: 39.8 pt on an iPhone SE and 42.7 on a 16 Pro. The 13-dot pitch gave 21.6; Apple asks for 44 and its floor is 28.
   - The row keeps its rows, so the map keeps its height.
   - No rule or gap sets the zoom pair apart: the − and + and the stamps' inverse selection tell the two kinds apart. A dotted rule was tried; it cannot centre in double type's 6-dot gap.
6. The soft keys.

**NO PLAN STORED** keeps the switcher and the palette. The words wrap and centre in the map area.

**The legend** (TR17, 交互设计's side session interaction_map, in main 12-17; recorded here 12-19): three rows under the switcher on the Map's first views, each an icon and words: the lit room with the arrow, YOU ARE HERE; the padlock, LOCKED DOOR; the plan glyph, PLAN YOU READ, or **PLAN STORED** where a terminal stored the plan (TW5, staged 12-19, signed here). A dotted rule closes it. Whether a view has it is decided as the view starts, so the map never resizes under the player's eyes; it retires after 30 s on the glass in all (PHONE HINTS ON gives it back). Double type has room for one row at a time: the rows take turns, 2.5 s each, in a band as tall as the tallest, and a wrapped row's second line starts under its words, the icon hanging. The third row keeps the taller of its two words' room, so the map's area is the same whichever shows (TW5: the map at (2, 140) in all ten languages at zoom 12).

### 6.3 Notes

- Notes run newest first.
- A bullet sits at margin + 1 and the text at margin + 7; items are 4 dots apart.
- Done notes are struck.
- **ForeignNote** adds one more line on top in the same style. It is not struck and not stored.
- The heading shows the count of notes at the right.
- **The selected note** (keys and pad; 交互设计's decision 10, N32) is inverse up to W−4, from the row above its first line over its drawn lines, as Documents' item is. The ForeignNote line is never selected. The note USE acted on is kept whether or not the selection is shown, and the toast covers it (§6.6; 12-04, VL523).
- **Empty:** `NO NOTES` (97 §3.3) centred in the list's room, as the map's NO PLAN STORED; no count, no scroll bar.

### 6.4 Documents

- Documents run newest first.
- The unread dot sits at the margin, and the title and place lines start at margin + 8. Both lines use the label wrap.
- A title that ends in the floor it was found on drops that floor: `EVACUATION PLAN · LEVEL 0`, found on `LEVEL 0 · HALL`, lists as `EVACUATION PLAN`.
- The selected item is inverse up to W−4; items are 3 dots apart.
- **The heading:** `{0} NEW` (97 §3.3) at the right while there are unread pages. Where it does not fit beside the title with one column between, the unread dot and the figure stand in for it (pt-BR `NÃO LIDOS:` at 10 and over).
- **Empty:** `NO DOCUMENTS` centred in the list's room.
- **No title:** the row reads `UNTITLED`.

### 6.5 Reader

From the top:

1. The inverse title bar (label wrap); the bar ends one row early.
2. The place line.
3. A dotted rule.
4. The memo. Header fields hang their wrapped value, and paragraphs are a blank line apart.

The head stays put and the memo scrolls under it.

### 6.6 Toast (`STAND STILL TO READ`, 1.5 s, on OPEN while the player moves)

- An edge-to-edge band with a double rule above and below the words. The rules sit at rows 0, 2, h−3 and h−1 of the band, and h = lines × 14 + 6.
- The words are centred. If they need two lines, the break is balanced: `STAND STILL / TO READ`.
  - Korean balances between words: `멈춰 서야 / 읽을 수 있음`.
  - Japanese and Chinese balance between characters, never before a closing mark, a small kana or ー. A break after punctuation, or in Japanese where kana meets kanji or katakana (the edge of a phrase), wins over a more even one: `立ち止まると / 読めます`, not `立ち止まると読め / ます`.
- The band replaces whole rows (12-04, VL523):
  - **in Notes and Documents, the rows of the item USE acted on,** whether or not the selection is shown. Where the item is shorter than the band, the band grows evenly about it and is kept inside the list, from the row above the list's first item to the row over the soft keys' rule;
  - **anywhere else, or with no item acted on,** the content's middle.
  - Either way it then grows over every text line it touches and, in a list, over every item whose text rows it reaches (the item's block less its first and last row), until nothing more is touched. So no glyph is sliced and no note or document is left as a head or a tail. Over a tall item the words stand in blank rows.
- Everything under the band is cleared.

### 6.7 Docked (the world screen on the cradle)

- The strip, then the battery drawn large:
  - a double 1-dot outline, 102 × 30 dots from x 19, with a 4 × 12 nub;
  - 8 bars, each 10 × 22, at x 23 + 12k: 2 clear dots to the inner outline on every side, as between bars (O4.1, 12-04, VL521). At 100 dots the 8th bar met the outline, and a full phone read as seven bars and a thick end.
- Charged bars are solid. The next bar rises in 4 steps of 0.4 s each and repeats.
- Under REDUCE SCREEN EFFECTS that bar is drawn as an outline, steady: an outline means charging, solid means charged.
- When full, all 8 bars are solid and steady.

### 6.8 Boot (the power-on; 平面视觉's storyboard, agreed 2026-12-09)

*Red, 2026-12-09 10:28 PST, chat 游戏视觉和平面视觉开机界面 (account A, local_6e14c9d0, transcript 68d5fcf6, plain user turn): "同时我希望你打开游戏视觉和平面视觉两个对话，让平面视觉做一个手机最开始开机的界面和电脑开机的界面（界面指的不只是一个静帧，也是开机的motion transition）。" At about 10:40, same chat: "信息设计也一起打开". 平面视觉 leads the storyboard and its timings, drawn on this grid through this line's renderer and 交互设计's deal (both imported read only): `W/iconography/power_on/tools/phone_boot.py` (it imports this line's `power_on.py` read only for the strip's parts and the panel's response), build data in `W/iconography/power_on/out/build/phone_boot/` (the one source for 游戏视觉 and 交互设计: `timeline.json`, `layers/`, `ref/cold|warm|calm/`), design and previews in `Frontrooms3D/Documentation/research/power_on/20_design.md` §1–§2 and `video/`. This line checks it on the glass and keeps it here. This line's own draft of 10:5x (`W/info_type/phone/power_on.py`, `boot/`) is withdrawn; its tools stay for checks.*

- **When it plays** is 系统设计's or Red's question, asked through 平面视觉 with one recommendation. Proposed by 平面视觉 and this line: **cold** at each run's first raise (a catch sends the player to LEVEL 0 in a new building, so the guard's phone is new too); **warm** at the first raise after the pack ran out, ending on the first screen (the docked screen while charging stays §6.7's); **calm** in place of either under the calm gate. Every other raise keeps the wake (§8).
- **The clock:** seconds from the glass's first light. The raise stays "in, then on" (A79): the phone comes up dark, and the backlight takes the wake's ramp (50 % at 0.08 s, 100 % at 0.15 s).
- **Cold, the beats:**

  | t (s) | Matrix | Strip |
  |---|---|---|
  | 0.00 | clear | **ghosted:** every printed part at 7.5 % (outline, 8 bars, the 8 date cells, the legend), nothing driven |
  | 0.15–0.65 | **the matrix's edges:** a 1-dot frame round rows 14–191 (x 0–143), written top first a band a frame from 0.15 and cleared the same way from 0.65 | **lamp test:** every printed segment lit (the battery outline and its 8 bars, `88888888`, the legend) |
  | 0.90 / 0.95 | **the mark** dealt in from the right in B's two character steps (12 → 6 → 0 dots): HALVERSON in doubled VISITOR capitals (caps rows 52–65), then VISITOR single, tracked 3 (caps rows 74–80) | the live battery and date |
  | 1.20 / 1.30 / 1.40 | **the memory rows**, one at a time: the Map, Notes and Documents icons (x 34), a leader in the reader rule's dots (every second dot on the baseline row, from x 45) and the count, right-aligned at x 110 (rows 104, 118, 132). The counts are the phone's live records at the boot: 0 at a first take, MAP 1 when floor 1's plan was read before the take (教程设计's 10_proposal R2.2) | |
  | 1.60–2.00 | **the search:** one, two, three dots (2 × 2, at y 158, x 64, 71, 78), a step each 0.133 s, then none | |
  | 2.00 | | the legend lights: no base station found |
  | 2.20 | **the first screen** (the Map: floor 1, `LEVEL 0`, with the reception alone, SECURITY DESK, lit) dealt in from the right by 交互设计's B deal, the boot screen as its old hand | live |

- **Warm** (after the pack ran out): no edge frame; the lamp test 0.15–0.45; the mark at 0.50 / 0.55; the rows at 0.80, 0.90 and 1.00, their counts the plans, notes and documents the memory cell kept (§5 of the system spec: zero keeps everything); the search 1.15–1.55; the legend at 1.55; the first screen at 1.75.
- **Calm** (交互设计's gate and call, 12-09 11:1x, as their View's calm path: Reduce Motion, that is the OS's Reduce Motion or CAMERA MOTION at 0 % (`FrontRoomsHandheld.ReduceMotion`), or the phone's MotionOff, that is REDUCE SCREEN EFFECTS or REDUCE FLASHING; 平面视觉's 20_design §2.3 and `timeline.json` say the same since 17:3x): the strip ghosted and the matrix blank under the backlight's ramp, then at 0.15 s the first screen and the live strip cut in at once. No lamp test, no mark, rows, search or legend step, no travel.
- **Skip** (交互设计's call, 12-09 11:1x): any phone input during the boot cuts it to its end at once (the first screen in place, the soft keys in, no travel) and then acts as it would on that screen, so one press does both ("a new press always wins"); a tap on the glass likewise. RUN sets the phone aside (A79) and ends the boot; in HOLD, releasing the key lowers it.
  - **Open between 教程设计 and 交互设计: the phone key during the boot** (in TOGGLE). 交互设计 (to this line, 12-09 11:1x): it lowers the phone, dark first, as at any time. 教程设计 (10_proposal R2.2): it skips to the Map and keeps the phone up, because a first-timer pressing Tab again should land on the Map, not in the pocket. 平面视觉 recommends the skip. A play question for 系统设计 or Red; this line's glass is the same either way.
- **The panel's response, final** (Red 12-09, 平面视觉's chat: 16:37 "选择这个" for the rates, 16:43 "整个手机屏幕" for the reach; §2.4). Each dot and segment eases toward the content: 0.30 of the way a 60 Hz frame inking, 0.18 clearing. Frame-rate independent: τ 46.7 ms inking, 84.0 ms clearing, so a frame of Δt moves 1 − exp(−Δt / τ); 10–90 % in 0.10 s and 0.18 s. It covers the whole phone screen, so the boot is one screen among all, its strip with its matrix: the lamp test lights over about 0.1 s and the parts it leaves fade over about 0.2 s. Every "at once" and "cut in" in this section is the content's; the glass shows it through the response, except under REDUCE SCREEN EFFECTS (off there, §9). The boot's masks and timeline do not change; 游戏视觉 wires it (`FrontRoomsPhoneLCDResponse`).
- **Who plays it** (交互设计's call): the dot screen's timeline is FrontRoomsPhoneView's (their grammar and input); the backlight's ramp is 游戏视觉's body (its wake, ScreenLight). N30's key hints and the touch cue stay hidden until the first screen is up. The build waits for the wayfinding session's landings in `Input/Phone/*` and goes through 交互设计's inbox.
- **No words of its own.** HALVERSON and VISITOR are the body's printed names (97), maker's marks that stay English in every language (localization's L3, Red 12-09). The counts are digits, and the legend and the first screen are the phone's own localised parts. So nothing waits on a signature, no face is rebaked, and a CJK screen doubles each dot (288 × 384 half-dots).
- **The dot test is dropped (平面视觉, 12-09 11:2x, on this line's VL557 FLAG).** As first drawn, a 1-dot checker covered the matrix from 0.15, its inverse from 0.40, clear from 0.65. On the panel's response (about 200 ms) the two phases never settle: look A showed grey bands, look B brightened the whole glass to a grey-green wash and back. And it reversed a fine high-contrast pattern (about 72 light-dark pairs across) over the matrix, which is about a quarter of an iPhone 16 Pro's landscape screen (the glass is about 18 % of an iPad's and the Duo inner's frame since A91). The strip's lamp test is now the test beat, with the matrix's 1-dot edge frame.
- **Checked (12-09 11:25, `W/info_type/phone/boot_take_check.py`, VL560 PASS).** 平面视觉's rebuilt cold and warm went through this line's glass (looks A and B, the strip by part) with the panel's response (the rates Red picked at 16:37, §2.4). Each was laid on an iPhone 16 Pro landscape screen (the glass 24.9 % of it, the largest share any device gives) and on desktop 1080p (5.3 %), with half a second of dark glass first, as the raise comes up dark.
  - The project's flash count (`Frontrooms3D/Tools/lookdev/flash_check.py`, the screen rule of Red's 2026-11-12 pick) passes all eight takes, and all twelve with calm on 平面视觉's final rebuild (11:5x): no flash, red or general. At most 2.8 % of the screen changes in one frame (the Map's hand-over in look A), against the rule's 25 %.
  - Those takes switched the strip's segments at once. Through the response they only change more slowly, and the strip is at most 1.6 % of a screen (12 of the glass's 192 rows), so the counts hold.
  - In look A the glass's mean luminance rises once, with the backlight (the wake's ramp), and never falls by 0.1 afterwards. In look B it never moves by 0.1. A lone rise cannot make a flash, and the count only scores a fall after a rise.
  - Calm passes too (the ghosted strip and blank matrix under the ramp, the first screen at 0.15 s). The lamp test lights every date cell as 8 and the first light ghosts the outline and the legend: PhoneDots shades whatever the strip texture holds (游戏视觉, 12-09), so it is 交互设计's composer that must light the 8 cells as 8 (the dash cells' a-f too) and ghost or light the outline, bars, date and legend part by part, as `timeline.json`'s strip states give them (noted in `briefs/interaction.md`, 12-09).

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
  - Every glass's clear dots go down before any edge's ink. So where a window meets a wall, a door's stub or another edge, the ink wins: the window's end is closed and the wall line has no notch (12-04, D22's Q2, VL524).
- **Arches** are open.
- **Open sides** draw nothing: two rooms that meet with nothing between them (the port's `EdgeKind.Open`; the reference's `'O'`, 12-04). A walker crosses them, as a door or an arch.

### 7.3 Route and trail

- **The printed route:**
  - 2 × 2 dashes (3 on, 2 off) through the cells' centres;
  - its end is pulled back by cell / 2 + 1 so it stays clear of the stair glyph;
  - then an arrowhead 6, 4 and 2 dots wide.
- **A route that runs past its sheet** (关卡设计's `FrontRoomsPhoneFloorRecord.RouteContinues`, a landing copy):
  - the arrowhead sits at the last known cell's far edge, with no pull-back;
  - then 2 × 2 dots, 2 on and 2 off, for one more cell in the same direction, each in a 1-dot clear ring so it reads over a walked room's fill.
- **The trail** (12-04 15:23, VL525): the last 9 rooms walked, drawn as the player could have walked them.
  - **One walk a run** (`Floor.trail`, `walk_through`). A run is a stretch of those rooms in which each room has a side into the next that a walker crosses: a door, an arch or an open side, not a wall or glass. As the port's `EdgeOf`, a side is the stronger of its two cells' copies. A room with no such side into the next ends the run, and the trail starts again at the next room's centre.
  - **Where it goes.** It starts at the cell under the run's first room's centre (§7.4's centre). From there it steps cell to cell through each room's own known cells in turn, crossing only such sides, into the next room's cells. It ends on the side of the last but one room's cell that opens into the last room.
  - **Which walk.** The fewest cells, then the fewest turns; the turn out into the last room counts, the first step's does not. Among equals, each step takes the heading first in E, N, W, S, and the last step the side first in that order. Where the centre cell cannot reach the end, the walk starts at the first of the room's cells, south to north, then west to east, that gives the least.
  - **Each room's leg** runs from the door in (in a run's first room, its centre) to the door out.
    - In a clean rectangle it runs along the room's centre lines in orthogonal legs, as before. A clean rectangle's known cells fill their bounding box, and no side between two of them is anything but open.
    - In any other room it runs through the centres of the cells walked.
    - So no leg leaves its room or crosses a wall.
  - **A run that cannot be walked so** (none in 400 game-like walks) takes `door_between`'s doors and the centre lines, as before 12-04.
  - offset 2 dots right of and 2 below those lines, so it runs beside the route;
  - it ends at the current room's door.
- **`door_between`** (12-04, 交互设计's (B)), now only for a run that cannot be walked: the least door, arch or open side by the cell on the side of the room it leaves, south to north, then west to east, then side E, N, W, S. With none, it takes the least other edge. It comes out the same however the floor was built or its cells are held.

### 7.4 Glyphs, marks and stamps

- **The plan's own glyphs** (stairs, exits, the plan's YOU ARE HERE) sit at their own cells with a 1-dot halo.
- **Room marks and stamps** sit side by side in a row, 3 dots apart, centred on the room's centre, once the room is known. The centre is the mean of the room's cell centres or, where that falls outside the room (an L-shaped hall), the centre of its nearest cell. Stamps are inverse tiles: the glyph, 2 dots of padding and a 1-dot clear ring.
  - A room's stamps come after its marks, in the palette's order: door, key, note, ?. Each stamp shows at most once, whatever order the player placed them in. The game keeps a room's stamps as bits (12-04, D24, VL524).
  - The rooms with stamps take their rows south to north, then west to east, by each room's south-west-most cell (the game's room id), after the rows the marks began. Where two rooms' rows meet, the later one draws on top, so this order is part of the drawing (12-04, 交互设计's 13:13).
- **The PHONE MAP ARROW** (facing) goes first in the current room's row.
  - **While the player is lost** (the lost watch's stage 1 and up; 交互设计's `land_phonemap_lost`, 12-09, on Red's "全部按推荐" to the lost-help proposals), it shows whatever PHONE MAP ARROW says and blinks at 1 Hz: 0.5 s on, 0.5 s off, steady under REDUCE SCREEN EFFECTS or REDUCE FLASHING. 1 Hz on a 7 × 7 glyph is far inside the flash limits.
  - **Its slot stays while it is off** (this line's review, 12-09; in main 11:09, the wayfinding session's `land_phonemap_review`: PhoneView 5ca5ff62, MapDots 48fc254b, Screens 752d57ae). The row is laid out and placed with the arrow in both halves of the blink, and the off half leaves the arrow's box and halo as the room shows there. As built (12-09 10:22) the row is rebuilt without the arrow, so every other mark and stamp in it moves 5 dots each half second (the reference with a mark and a stamp in the current room: x 14 → 9 and 24 → 19; `W/info_type/phone/lost_review_sheet.py`).
- **A known EXIT outside the view** (a plan's glyph, or the mark of a seen one; the same landing) is pinned at the view's edge, on the line from the view's centre toward it.
  - **It carries the route's arrowhead** (6, 4 and 2 dots wide, §7.3) on its outer side, pointing along that line, snapped to 8 directions (this line's review, 12-09; in main 11:09 with the blink's fix: the wedge 6 dots out from the glyph's centre, one 1-dot clear box under both). The glyph and the arrowhead share one 1-dot clear halo, and the glyph stands 5 dots further in than the edge pin, to make room.
  - **Why.** A pin with the glyph alone reads as an EXIT standing where it is drawn. In the review's case (zoom 12) it sat on the corridor's east end, 3.2 cells short of the real EXIT. The arrowhead is the map's own "this way"; two dotted dots (the route-past-its-sheet mark) were too faint at P 2.
- **A tried lock** sits at the cell in front of the door, on the side the player tried it from, as the game records it (`FrontRoomsMapWorld.PhoneLockCell`, 12-04), not at the door's edge. That is the player's own cell unless they tried the door from the next cell along the wall, so a lock never stands beside the wrong stretch of wall, and a locked EXIT's lock shares its cell with the EXIT mark.
- **Marks for a seen exit or stair door** sit at their own cell, as the plan's glyphs do. One within a cell of a plan's glyph is not drawn twice.
  - With the tried locks, they show before their room is known, and two locks in one room both show.
  - This is CONTRACT §4 and the live map. 交互设计's review restored it on 12-04 (Q1, Q4, Q5), and this line agrees.
- **A room's row gives way to what stands on a cell (12-04, VL523).** A row may stand anywhere in its room; a cell's mark or a plan glyph only on its cell.
  1. Where the row on the centre would touch a dot of a plan glyph or a cell's mark (the row's items with their halo or clear ring, against the glyph's own box), the row moves by half cells to the first place that touches none. The nearest place comes first, then the more upright move, up before down, left before right. The row's centre stays inside its room: every cell it touches is the room's.
  2. Where no place clears everything, the row takes the first place that touches nothing of another room's, and the room's own marks it touches join it, after its marks and before its stamps. The row is then placed again.
  3. Where no such place exists either, it stays on the centre.
  - Cells' marks draw first and rooms' rows over them, so a row hides a mark only where nothing in its room clears it: a room of one or two cells, or zoom 5.

### 7.5 PlanGarbled

- Bands 1.5 cells tall are shifted by whole cells: 0, 2, 0, −1, 1, 0, −2, 1, 0, −1.
- The fifth band is read from two bands above it.
- It is one still frame, then the plan is drawn right again.

## 8. States and timings (the same in A and B; triggers are `FrontRoomsPhone`'s)

| State | Trigger | Screen | Time | REDUCE SCREEN EFFECTS |
|---|---|---|---|---|
| Boot (§6.8, 平面视觉's) | cold: each run's first raise; warm: the first raise after the pack ran out (proposed; 系统设计 / Red) | the wake's ramp; the strip's lamp test with the matrix's 1-dot edge frame; the HALVERSON / VISITOR mark dealt in; the memory rows; the search dots; the legend lit; the first screen dealt in; any phone input cuts to the first screen and acts | cold: the first screen dealt at 2.20 s; warm 1.75 s | the first screen cut in after the backlight's ramp (交互设计) |
| Any dot's or segment's change (§2.4) | the content changes, on any screen, the strip too | its ink eases toward it (the panel's response) | 10–90 %: 0.10 s inking, 0.18 s clearing (τ 46.7 / 84.0 ms) | off: every dot switches in one frame |
| Wake | `RaiseStarted` | backlight 0 → 50 % → 100 % | 50 % at 0.08 s, 100 % at 0.15 s | same ramp (one rise, not a flash) |
| Low · flicker | `LowWarning` | backlight 35 % for 2 frames, then back | about 33 ms | steady dim: 0.3 s down to 60 %, hold 0.6 s, 0.3 s back (游戏视觉's numbers) |
| LOW BATTERY | `Segments` ≤ 1 (≤ 12.5 %) | warn bar under the strip until docked; strip shows 1 bar | — | same |
| RECHARGE | `SecondsLeft` ≤ 5 | warn bar `RECHARGE`; strip shows 0 bars, all ghosted | 5 s | same |
| Dead | `Died` | nothing driven, no backlight (memory kept). In a dark room the glass is dark; in a lit room it is 游戏视觉's unlit grey-green panel | — | same |
| Docked · charging | `Docked`, `Charging` | §6.7, the bar rises | 4 × 0.4 s, looped | outline bar, steady |
| Docked · full | `ChargeFull` | 8 solid bars | steady | same |
| DateWrong (E1, E4) | `PlayEvent` | the strip's date shows the event text (E4: one year back, -89) | 3 s | same, no transition |
| PlanGarbled (E2) | `PlayEvent` | one still wrong frame (§7.5), then right; with no plan stored, the walked rooms are drawn wrong | 2 s | same: at most two changes, never a loop |
| ForeignNote (E3, E5) | `PlayEvent` | one more line on top of NOTES (`LEVEL B3 · YOU ARE HERE`, `LEVEL 0 · YOU ARE HERE`) | 5 s | same |

- **Events are the device's own fault, never a threat.** They use the same type and the same colours, with no glitch noise, no colour of their own and no sound (97 §6).
- **Rule 11:** nothing on the screen reads, shows or varies with the Relay, and that includes the A/B look (§2.2).

## 9. Settings (answer to 设置菜单与画质预设)

- **PHONE TEXT SIZE 100–200 %** scales the dot. The layout is the same 144 × 192 dots at every step, so 200 % is the same screen twice the size.

  | Setting | P at 1080p | Glass (px) | Share of the view height |
  |---|---|---|---|
  | 100 % | 2 | 288 × 384 | 36 % |
  | 125 % | 2.5 | 360 × 480 | 44 % |
  | 150 % | 3 | 432 × 576 | 53 % |
  | 175 % | 3.5 | 504 × 672 | 62 % |
  | 200 % | 4 | 576 × 768 | 71 % |

  - A separate PHONE SIZE would be the same knob: merge it into PHONE TEXT SIZE.
  - On handhelds P stops at the fit (§3.2). On an iPhone held sideways the fit is reached below 100 %, so on the grid as written the setting changes nothing there. What happens past the fit is 系统设计's decision (below); IA §8.7 gives the menu for each choice.
- **PHONE TEXT SIZE on an iPhone: this line's input to 系统设计's decision** (交互设计's A, B and C, `briefs/system.md` 12-04 00:16; 设置菜单's menu for each, IA §8.7).
  - **What XAG 101 asks on mobile:**
    - 18 px at 100 DPI, scaling linearly with DPI (0.18 in of body height), as the minimum "upon game launch";
    - text the player can resize to 200 % (0.36 in) without loss; scrolling one way is fine; icons scale with the text;
    - a system magnifier does not count. The player may still choose smaller.
  - **What each choice gives on an iPhone 16 Pro held sideways** (1206 px tall, 460 ppi; the glass takes 85 % of the height):

    | Choice | Default | Largest | Columns × lines at the largest | What it costs |
    |---|---|---|---|---|
    | A, variable screen | 0.18 in | 0.36 in | 18 × 2 | At 200 % the phone covers the stick, PHONE and BACK (IA §8.6). The dot count changes with the setting, which no panel does (§3.1). |
    | B, grid as written | 0.10 in | 0.10 in | 22 × 10 | The setting does nothing on an iPhone. |
    | C, grid + double type past the fit | 0.10 in | 0.20 in | 11 × 5 | At LARGE a document takes 4–5 times the scrolling; the map loses its name line (§3.4). |
    | C′, double type from the first launch | 0.20 in | 0.20 in | 11 × 5 | Every iPhone player pays C's reading cost. Single type becomes a step down. |

  - **The angle.** People hold a phone about 32–36 cm from the eye (Bababekova 2011).
    - There, 0.10 in subtends 0.44°, as XAG's own desktop minimum does: 18 px on a 24-inch 1080p monitor at 60 cm is 0.47°.
    - It is also about iOS's default body text (17 pt, about 0.105 in from descender to ascender).
    - XAG's mobile figure asks 1.7 times that angle. C's default reads like XAG's desktop minimum, not its mobile one.
  - **First launch** follows the iOS text size (IA §8.2). Under C a system size above the default starts at LARGE, so a player who needs large text everywhere gets it without opening the menu.
  - **LARGE on each handheld** (double type at the fit's dot):

    | Device, sideways | Single type at the fit | LARGE | LARGE against XAG's 0.18 in |
    |---|---|---|---|
    | iPhone SE (3rd) | 0.09 in | 0.18 in | 102 % |
    | iPhone 16e / 15 Pro / 16 Pro | 0.10 in | 0.20 in | 113–116 % |
    | iPad mini (326 ppi) | 0.18 in (fit at 101 %) | 0.36 in | 202 % |
    | iPad 11" (264 ppi) | 0.25 in (fit at 138 %) | 0.50 in | 275 % |
    | iPad Pro 13" | 0.31 in (fit at 173 %) | 0.62 in | 346 % |

    On an iPad the single-type steps reach the fit first, and LARGE then lies past 200 %.
  - **This line's recommendation: C**, with IA §8.7's menu: an iPhone offers STANDARD · LARGE; an iPad offers its single-type steps up to the fit, then LARGE. 交互设计 and 设置菜单 recommend the same.
    - Every choice offered changes the screen, and LARGE is twice the default.
    - VL518 shows it fits in ten languages. The cost is the soft hyphens (叙事设计's 87 words, a phone-only list) and the view's hyphen rule (交互设计, §3.4).
  - **Red's pick: C** (2026-12-04 14:05, "全部按推荐", via 系统设计). An iPhone's default stays single type, and LARGE is double type (§3.4).
  - **What C does not meet:** XAG 101 on an iPhone. The default is 0.10 in and the largest 0.20 in, not 0.36 in.
    - If Red wants XAG's default on an iPhone, C′ meets it (0.20 in ≥ 0.18 in) and is the same build as C with one different default.
    - Nothing on the 3 : 4 glass reaches 200 % on an iPhone. The only place is a reader drawn past the glass while the world is held (设置菜单's note, IA §8.7). That is a second layout for one screen; this line can draw and check it if 系统设计 asks.
- **CJK** is 16 px at 100 % on 1080p, the existing MetaFloor, below XAG's 18 px figure for a Latin body. If the combined test finds it tight, CJK languages could start at 125 % (P 2.5, 20 px).
- **REDUCE SCREEN EFFECTS** (this line's list and 游戏视觉's, merged):
  - the low warning is a steady dim (0.3 s down to 60 %, hold 0.6 s, 0.3 s back), not a flicker;
  - the docked bar is an outline, steady: an outline means charging, solid means charged;
  - PlanGarbled is one still frame;
  - the A/B swap is a 0.4 s crossfade;
  - there is no smear and no ghost on scroll: the panel's response (§2.4) is off, so every dot switches in one frame;
  - the strip's ghosted segments stay, because they never move.
- **PHONE SCREEN: AUTO · LIGHT · DARK** (taken by 设置菜单 12-04 00:27, §2.2). The REDUCE SCREEN EFFECTS list above is in IA §8.2 too.
- **PHONE MAP ARROW:** §7.4.

## 10. Assets and hand-off

### 10.1 What 平面视觉 bakes from the reference renderer

`W/info_type/phone/bake_assets.py` writes them and `W/apply/phone_screen_assets.sh` packages them (§10.3). Each JSON's `note` gives its format.

- **`Phone.json`:** the grid, the layout constants (§6), looks A and B (§2.1), the dot size and gap (§3.2), look B's rule (§2.2), the backlight timings (§8).
- **`VisitorFace`:** 6 × 12 cells, white ink on black, 234 glyphs (`lcd_face.write_atlas`); the em dash fills its sixth column.
- **`Faces/<ja|ko|zh-Hans|zh-Hant>`:** the 16-dot faces in half-dots (ja Shinonome, ko Neodgm, zh Unifont; Unifont for anything a face lacks).
  - 8 × 16 slots in Terminal/Faces' scheme: half-width first, then full-width on even slot pairs, 64 slots a row.
  - Every character the phone can show in the language (§5.5), plus ASCII and the guards. Until 12-04 the faces held the table's characters only, which missed the memos (VL519).
- **`PhoneIcons`:** 29 icons by name, rects in dots.
- **`PhoneStrip` and `PhoneLegends`:** the strip's parts (battery outline, 8 bars, the 7 segments of a digit) at 12 px a dot, 16 samples a px, and each language's printed NO SVC and digit positions.
  - 交互设计's view composes lit and ghost from them on a change of battery, date or language.
  - The composite differs from `strip_layers()` by at most 0.023 on average (P 2, 3, 4 and 5.25; ten languages; three states).
  - The worst is 0.0230, at P 2, where the parts are drawn smallest (6 : 1 from their 12 px a dot). At the 99th percentile a pixel differs by 0.25 at most. What is left is sampling: the reference draws at P with 4 × 4 samples a pixel, the bake at 12 px a dot with 16 a pixel, minified.
  - Until 12-04 06:2x the reference measured the legend at each P, so its date moved with P in de, es and ru. The check then gave 0.0317 (99th 0.50), and 交互设计's review measured 0.0317 too. This line said 0.03 until 12-04 (N59).
  - The view uploads the composite as stored: RG16, linear (not sRGB), mips by `Apply(true)` (the 2 × 2 box), trilinear, clamp. An sRGB texture would thin every edge, and differently where a platform has no sRGB RG8.
- **Checks** (`W/info_type/phone/out/phone_bake_check.txt`): every atlas read back equals the renderer's glyphs; no character the phone can show lacks a glyph (§5.5; the bake exits 1 if one does); every GUID is fixed per path and unused in the project.
- **The memos through the atlases** (`faces_sheet.py`, VL519): every memo in every language, read as the loader reads them (half, wide, then VISITOR, then `?`), shows no `?`.

### 10.2 The Unity pipeline (游戏视觉 took it at 23:40)

- **The content is a dot mask.** 交互设计's view draws every screen into a 144 × 192 R8 texture (0 off, 1 on, 2 pattern); CJK languages use 288 × 384. The mask is the same in A and B.
- **The strip** is composed by the view on change into one two-channel texture (lit, ghost) with mips (§10.1).
- **How PhoneDots samples the strip (12-04, VL522).** Each output pixel is a 4 × 4 box of trilinear taps over its own footprint, at LOD max(0, log2(texels a pixel ÷ 4)), not one tex2D.
  - One tex2D, at LOD log2(12 / P), blends a mip finer and a mip coarser than the pixel, each read bilinearly, so its read reaches past the pixel. It is exact only where the pixels sit on a mip's texels: 12 / P a power of two and the glass on whole pixels (P 1.5, 3, 6). Lit segments keep 0.84 of their ink at 720p, 0.90 at 1080p, 0.96 on the iPhone SE and at 2160p and 0.98 on the 16 Pro, and the date reads soft.
  - The box keeps 0.988 or more and stays within 11 levels over a dot of the exact coverage for the battery and the date, and 15 for the legend, at every P a player meets (1.33 to 5.34). Only the strip's rows take the taps (12 P of 192 P).
  - **In main since 12-04 08:29** (游戏视觉's `player_phone_strip_filter`). In game, at nine screens from 720p to the iPhone 16 Pro, the battery and the date keep 0.988 of their ink at 720p and 0.991 at 1080p, within 11 levels over a dot; one tex2D lost up to 76. The combined test looks at the date by eye (`handoff/visual_combined_test.md`, PF-2).
  - The 3D panel's docked screen keeps tex2D: its footprint is the scene's, not a pixel's.
  - The numbers for every P, with a 3 × 3 box for comparison, are in `W/info_type/phone/out/phone_strip_filter_check.txt`, measured against an area mean at the true P (12-04 09:43, on 游戏视觉's review). VL522's slide of 06:28 used a box resize at rounded P, which is an area mean only at P 2, 2.4, 3 and 4; against the true mean the box reads within a level of the game.
- **游戏视觉's `FrontRooms/PhoneDots`** shades both on 交互设计's RawImage at native resolution, after post: `coverage()` per output pixel, the off-dot tint, the strip, the dot colour per look, the vignette and the backlight lerp. It is premultiplied, so the 3D panel shows wherever nothing is drawn.
- **游戏视觉's 3D panel**, in the scene: the field per look × the vignette, the backlight's lerp toward the unlit colours, the unlit grey-green panel when dead, the recess and the glass.
- **The docked world screen:** the 3D panel shades the same mask with the same include.
- **One shared state:** `_FR_PhoneScreen` (x = 1 − backlight, y = the A/B mix, z = dead). 游戏视觉's body sets it from `RoomDark` and 交互设计's events, with §2.2's swap rules and §8's timings.
- **The handset, its glass and the light it throws** are 游戏视觉's.

### 10.3 Where it lands

- `Assets/Resources/Phone/`, a new folder, landed by 交互设计 with the view's dot pipeline (rule 3; proposed by inbox at 23:43).
- `bash W/apply/phone_screen_assets.sh` is the dry run (OK against main at 23:41; the 12-04 rebake's at 04:39; with N21's dot note at 06:07; with the strip texture's contract in PhoneStrip.json's note at 06:29); `--apply` writes.
- 34 new files. Texture metas are cloned from `Terminal/TerminalFace.png.meta` (readable, point, uncompressed, no mips).

## 11. Findings for peers

- **iPhone size:** no 3 : 4 panel of 192 rows reaches XAG's 0.18 in on an iPhone in landscape; about 0.10 in is the most in single type (§3.2). Double type gives 0.20 in on the same glass (§3.4); A, B, C and C′ are compared in §9.
- **C is picked** (Red, 12-04 14:05; §3.4):
  - 交互设计's view: the double metrics (line pitch 28, soft keys 28, heading 30), the docs list's titles only, the docs heading's fallback order, and the hyphen rule (a word breaks only where it is longer than its line: after its own hyphen, else at a soft hyphen, else before the last column with a hyphen added). The renderer's `t=2` path is the reference. Being built since 14:35, with the phone-only list's lookup.
  - 叙事设计: soft hyphens in every word the phone may show that is longer than its line. Done: 97 §3.5 signs 87 words, kept in `PhoneHyphens.txt` rather than in the tables (§3.4).
- **The tables' `4 STAIR DOORS ARE LOCKED…`** is line 4 of the onboarding placard (`research/narrative/40_floors_exit_tutorial_strings.md`); every language keeps the 4 as a list number. A note that records the line drops the number.

- **Font subset:** the game's Noto Sans SC subset (`Resources/Fonts/NotoSansSC-Regular.ttf`, 301 KB) lacks 笔, 租 and 注.
  - The staged zh-Hans phone therefore shows tofu in the 笔记 soft key and heading, in the NOTE stamp, and in memo text containing 租.
  - The dot atlases end this for the phone. The HUD's subset still needs those glyphs.
- **Line pitch:** the staged view's pitch of round(fs × 1.34) becomes 14 dots (1.56 × the body).
- **Trail:** the staged trail runs through room centres. The spec's trail runs door to door along room centre lines (§7.3).
- **Trail: the walk (12-04, VL525):** ported (交互设计, main 19:41, MapDots aea1f85e): on the 400 trail floors 400 trails, 3,200 legs and 1,200 maps equal bit for bit, none leaving its room; two designed differences on game data those floors never hold (a fallback run takes their DoorBetween where a side's two copies differ or one is missing; a room that follows itself is ignored). Their `DoorBetween` stays for a run that cannot be walked. Their thall family and checker cases will differ from ref5 by design wherever a room on the trail is not a clean rectangle or two rooms share more than one opening.
  - **Open, this line's: the trail and walls look alike on a walked-only map.** On the game's own record (cells stepped on, walls as built), walls are short 1-dot lines, and the trail is a 1-dot line too (VL525, section 2). A distinct trail stroke is a separate decision; nothing changes here yet.
- **LOW BATTERY / RECHARGE:** the bar sits under the strip, not in the status line.
- **Key hints (N30, with 教程设计):** the glass carries no key names.
  - The glass is the device in the world, and its soft keys are at capacity: de and ru already drop their icons.
  - This line wants hints back on desktop and with a pad, off the glass, in the game's own key-hint style. They show the current screen's controls: 1 2 3, Q E, PageUp PageDown and BACK, or the pad's.
  - 教程设计 decides when they show and when they stop; 交互设计 places them. Touch needs none: its keys are the targets.
  - **Built** (交互设计, main 12-04 17:18, `land_hints`; their 20_design D25, sheet `research/interaction/phone/images/phone_key_hints.jpg`): the USE line's chips beside the raised phone, off the glass, on desktop and with a pad; none on touch. Their four open points, as this line reads them (no change asked, 17:27): the mouse stays words (SCROLL · ZOOM, SCROLL · CHOOSE, HOLD RIGHT CLICK · POINTER), and their 16 × 24 wheel glyph (their sheet's tile 8) stays an option for 平面视觉; LEVEL's ← → on the d-pad as built; the chips beside the phone and PH3's words in the plan close-up may both stay (教程设计's to bring together if it wants); PHONE TEXT SIZE does not lift the hints, which keep the HUD's size as the USE line does.
- **DockedScreen:** the contract's 48 × 80 texture is 3 : 5, and the panel is 3 : 4. The docked screen should be the same 144 × 192 mask (§6.7), as 游戏视觉 asks too.
- **交互设计's handheld large-text layout** (their next package) is not needed on the fixed grid: a handheld's P stops at the fit (§3.2). Under C the large text is double type on the same grid (§3.4).

## 12. Sources

The full notes, with quotes and access status, are in `W/info_type/phone/research_notes.md`.

- **XAG 101:**
  - https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/101
  - https://docs.xbox.com/build/game-principles/accessibility/xag-deep-dives/xag-101-text-display
- **XAG 102:** https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/102
- **Phone reading distance:** Bababekova Y. et al. (2011), "Font size and viewing distance of handheld smart phones", *Optometry and Vision Science* 88(7): 795–797: a mean 36.2 cm for text messages and 32.2 cm for web pages. https://pubmed.ncbi.nlm.nih.gov/21499163/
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

- **2026-12-19 21:16:** §6.1 the remedy line (TW6, signed with one change for double type), §6.2 the legend (TR17, recorded) and its plan row (TW5, signed); §0.
- **2026-12-11 23:0x:** §3.3: 关卡设计 builds the HUD's content frame on the phone's 16:9 rule (Red's ask to them); the phone, the HUD and the settings sheet line up.
- **2026-12-11 22:3x:** §3.3: the 16:9-frame place is in main (交互设计 land_phone_wide 22:35, DeskRight; the six rects exact in their test; read once here); DesktopFitDot's crosshair unit kept (it never binds on wide views).
- **2026-12-11 22:3x:** §3.3: 游戏视觉's aside on wide views: it keeps its time, and (their follow-up) leaves down and right inside the 16:9 frame.
- **2026-12-11 22:3x:** §0, §3.3: Red picked the 16:9 frame for the desktop phone on wide views ("留在16:9框内"; VL591 DONE); sent to 交互设计 (build) and 游戏视觉 (the aside).
- **2026-12-11 21:1x:** §0, §3.2, §3.3: 设置菜单 took the 720-px floor (landed 21:05), so 1920 × 540 is gone; 关卡设计's possible HUD 16:9 frame noted (the phone would share it).
- **2026-12-11 21:0x:** §0, §3.2, §3.3: 设置菜单's ASPECT RATIO choices checked (VL591 WAIT-RED): the size holds; a 32:9 strip on a 1920-wide display halves the dots (a 720-px floor proposed to 设置菜单); the place on 21:9 and 32:9 proposed at the 16:9 frame, for Red. §3.3's desktop place brought up to Red's 12-05 "右边 + D2" (it still said bottom centre).
- **2026-12-11 05:2x:** §2.4: 游戏视觉's re-run of sheet 2's two faults read once: both fixed (the crossfade within 1 level of the two pictures alone, the far strip within 1 level at every column); VL575 PASS.
- **2026-12-11 03:1x:** §0, §2.4: 游戏视觉's sheet 2 checked (VL575 FLAG: the response as specified; two faults theirs, A78's crossfade and the far strip); the date's 08 between 09 and 10 kept.
- **2026-12-11 01:16:** §2.4: the in-game check's sheets are back (restored by 游戏视觉 from A's internal copy), in `images/` and VL574.
- **2026-12-11 01:12:** §2.4 checked in game (12-10 17:3x, VL574 PASS; written after the drive's rebuild); §2.1: the REDUCE frame confirms the table.
- **2026-12-10 14:28:** §2.1: a lit room's light on the glass, measured on 游戏视觉's raised plates and accepted; §0.
- **2026-12-09 17:25:** §6.8: calm's gate in the View's words (Reduce Motion = the OS's or CAMERA MOTION 0 %, or MotionOff = REDUCE SCREEN EFFECTS or REDUCE FLASHING), as 平面视觉 aligned theirs; §2.4: the cited clip re-rendered.
- **2026-12-09 17:23:** §2.4: what the strip's ease must do (游戏视觉 picks the way on cost) and the response's history (rebuilt or swapped textures carry it over; Dead clears at the clearing rate). §6.1: the deal's cut rows on the glass.
- **2026-12-09 16:53:** the response's reach, Red 16:43 "整个手机屏幕" (checked): the whole phone screen, the strip's segments too: §0, §2.4, §4.1, §6.1 (the tick on the glass), §6.8 (the rates and the reach final), §8.
- **2026-12-09 16:46:** §2.4 new: the panel's response, Red's pick at 16:37 (the rates final, where it applies, what it changes in motion, REDUCE off, the wiring notes); §2.2, §6.8, §8 and §9 follow; §0.
- **2026-12-09 12:11:** §6.8: 游戏视觉's answers: the panel response stays unwired (crisp; a later look decision), the strip's boot states are the composer's (交互设计).
- **2026-12-09 12:10:** §6.8: the memory rows are live counts (教程设计 R2.2); the phone key during the boot is open between 教程设计 and 交互设计; the panel's response is not wired in main yet.
- **2026-12-09 11:50:** §6.8 to 平面视觉's rebuild: the first light ghosts every printed part (this line's `Strip`), calm cuts the first screen in at 0.15 s; the source paths.
- **2026-12-09 11:25:** §6.8: the boot's takes checked (VL560 PASS: flash_check on iPhone 16 Pro and 1080p, looks A and B, cold and warm; `boot_take_check.py`).
- **2026-12-09 11:17:** §6.8 settled with 平面视觉 (edge frame for the dot test, cold each run, LEVEL 0) and 交互设计 (skip, calm, who plays); §7.4: the lost-help fixes in main 11:09 (`land_phonemap_review`); §0.
- **2026-12-09 11:0x:** §7.4: the lost-help review 交互设计 asked (inbox 12-09 10:2x): the lost arrow's slot stays while it blinks off; a pinned EXIT carries the route's arrowhead (`W/info_type/phone/lost_review_sheet.py`, `out/lost_review_raw.png`).
- **2026-12-09 11:13:** §6.8, §8, §0 rewritten to 平面视觉's storyboard (cold, warm, calm); this line's draft withdrawn; the dot test flagged (VL557, `W/info_type/phone/dot_test_sheet.py`).
- **2026-12-09 10:59:** §6.8 (new), §8 (Boot row), §0: the phone's boot, drafted with 平面视觉 (`W/info_type/phone/power_on.py`, frames and `timeline.json` in `boot/<lang>/`, previews in `boot/preview/`, `boot/check.txt`).
- **2026-12-05 16:24:** §6.1: the page switch's edge clipping and cut old rows agreed too (交互设计's ask).
- **2026-12-05 16:23:** §6.1 the landing tick (agreed for 交互设计's page switch B · 点阵版), §0.
- **2026-12-05 00:5x:** §2.3 (new): the green comparison variant GA / GB for 游戏视觉's preview build (VL546; `W/info_type/phone/green_variant.py`, `green_sheet.py`, `out/green_variant/palette.json`; three independent palettes compared, faithful, period physics and meaning first). §2.1: the glow-ink sentence reworded.
- **2026-12-04 20:51:** The floor alone beside the triangles (§6.2) and the CJK carry-down (§5.3) are in the port (交互设计, main 20:50: Canvas.Type 3f61dacb, Screens a05bc955, View 293ee345): the 1,800 phone strings at t 1 and 2 equal the reference (lines past their column 57 → 0), and an independent checker's 3.5 M CJK wraps equal it.
- **2026-12-04 20:46:** The rest of A78 (Red 20:44, "其余按推荐"): the desktop slide from 125 %, no LEFT-HANDED switch, no cap for narrow iPad windows (§0, §3.3).
- **2026-12-04 20:43:** A78 decided (Red 20:39, option A): §0, §3.2, §3.3 say the far right and the cap.
- **2026-12-04 19:43:** The trail walk is ported (交互设计, main 19:41): §11.
- **2026-12-04 19:02:** On 交互设计's 18:55 (D21 in main 18:54): the desktop pointer stays single (§3.4); CJK text carries a character down instead of hanging it past the column (§5.3); the floor stands alone where its word would crowd the triangles (§6.2); the charger card's line 4 keeps the tables' no-break spaces, so the reference draws it translated as the game does. lcd_render e972b2af; 240 single-type cases: 36 differ, all readers showing the card or a CJK memo and the ja notes; VL517 and VL518 rebuilt.
- **2026-12-04 18:11:** The reference skips a known room with no cells (it divided by zero laying out the room's row; the game never records one: 交互设计's harness, 18:08). lcd_render 61247ef3 (`Floor.centre` returns None, map_view drops the room's row); 240 single-type cases unchanged. 交互设计's counts against a886b5fb equal the reference in every family (their 18:08, an independent check reproduced them); their stale room key is in main (MapDots ea6cab05).
- **2026-12-04 17:27:** N30 is built (交互设计, main 17:18, D25): §11 records it and this line's reading of their four open points (no change asked).
- **2026-12-04 16:47:** The dot gap sits after the dot (§0, §3.2), on 游戏视觉's proposal B; PhoneDots follows in main (16:45). lcd_render 330d37ab (`_axis`); 240 single-type cases unchanged (P 2 has no gap).
- **2026-12-04 15:23:** The trail walks the rooms' own cells (§0, §7.2, §7.3, §11; VL525 PENDING). lcd_render 37a22d76: `Floor.trail`, `walk_through`, `opens_into`, `clean_rect`, `passable`, `centre_leg`; open sides `'O'`. `trail_floors.py` (a game-like model) and `trail_sheet.py`.
- **2026-12-04 14:59:** 交互设计's (B) answered: the trail's door between two rooms is the least by (y, x, side), as the port's (§7.3, §0). lcd_render `door_between`. The legs' leaving a room that is not a rectangle is listed open (§11).
- **2026-12-04 14:44:** Red's C for A77 recorded (§0, §3.4, §9, §11). The soft hyphens live in 叙事设计's phone-only list, `PhoneHyphens.txt` (交互设计's 14:35 choice, agreed here).
  - The reference reads the list (`lcd_render` 536f02f1: `hyphens`, `mark_word`).
  - `long_words.py` (63ada09b) checks it against every string the phone shows: no forced break in ten languages.
  - VL518 reads the list and is unchanged pixel for pixel (`double_sheet.py` 69842922).
- **2026-12-04 13:17:** 交互设计's 13:13 taken: the rooms with stamps now in the game's order, south to north, then west to east by the south-west-most cell (§7.4, §0). `rows_yield` records where a row ends (a row that took in its marks and went back to its centre kept its first move). lcd_render 4731c5d0.
- **2026-12-04 11:42:** 交互设计's port of VL523 (main 11:26, their 11:28) taken. The reference now draws in the game's order. Where a window meets another edge the ink wins (§7.2, D22's Q2 signed), and a room's stamps stand in the palette's order (§7.4). VL523 was counted again in that order, and the counts equal the port's (§0, VL524). lcd_render d0a605b7.
- **2026-12-04 09:43:** 游戏视觉's 09:39 review taken: one tex2D's loss worded as trilinear's (a mip finer and a mip coarser than the pixel, exact only where 12 / P is a power of two), the strip check's target made an area mean at the true P, and the in-game numbers added (§0 06:30, §10.2).
- **2026-12-04 09:36:** §7.4 and §0: the tried lock's cell worded as the game records it, the cell in front of the door on the side it was tried from (关卡设计's note); the VL523 decision is unchanged.
- **2026-12-04 09:30:** 交互设计's two choices (08:36) answered: a room's row gives way to what stands on a cell (§7.4), and the toast covers the note USE acted on and grows over whole lines and whole notes, which also mends the Documents toast (§6.3, §6.6); VL523.
- **2026-12-04 06:30:** 游戏视觉's correction (05:48) followed up: the strip under one tex2D emulated at every P a player meets, soft below P 3; a 4 × 4 box asked of 游戏视觉 (§10.2, VL522). The texture contract is in PhoneStrip.json's note; the reference's legend is measured at 48 px a dot (§10.1). Package regenerated, dry run 06:29.
- **2026-12-04 06:09:** 交互设计's review (05:44) answered: N14, O4.1 and N40 drawn in the reference renderer (§6.2, §6.7, §5.3; VL520, VL521); N21, N30 and N59 decided (§3.2, §11, §10.1); Q1, Q4 and Q5 agreed (§7.4).
  - Checked: single type 240 cases, 40 differing, all of them the touch map or the docked screen; 560 map canvases (both types, ten languages, both looks, touch or not, 7 states) with 0 faults; long runs in all four CJK languages in both types, none off the glass.
  - Only Phone.json's dot note changes in the package (N21); the dry run is OK (06:07).

- **2026-12-04 04:41:** the faces are rebaked with every character the phone can show (§5.5, VL519), on 交互设计's 04:20 ask.
  - Their table of missing memo characters is all in. Three gaps their scan could not see are closed too: the drill names, U+00A0 in VISITOR, and the claim in §10.1 that the tables were a superset.
  - § is only in the memo files' `_about` and the tables' notes; it is added as a guard.
  - Single type is unchanged: 240 cases, 0 differing. The package is regenerated and the dry run is OK.

- **2026-12-04 00:5x:** double type (§3.4) for 交互设计's option C, checked in ten languages (VL518); this line's input on A, B, C and C′ (§9); findings for the view and the tables (§11); the reading-distance source (§12).
  - Built in the reference renderer (`build(..., t=2)`, sheet `double_sheet.py`): the docs list line by line with titles only, the docs heading's short-title fallback, no hanging indent in the reader, the hyphen rule with soft hyphens, and the CJK toast's balanced break (§6.6; VL518 rebuilt 00:57).
  - Single type is unchanged: 240 screens (ten languages, both looks, every view) compared dot for dot before and after.

- **2026-12-03 23:50:** 关卡设计 agreed the pool rule (§2.2) and builds it when pools join runs. Nothing changes for the look or the package.
- **2026-12-03 23:4x:** the asset package (§10), 游戏视觉's answer (§10.2) and B's off-dot tint (§2.1), RoomDark (§2.2), 97 §3.3's words (§6.3, §6.4), the face's last six table characters (§5.1).
  - Found and fixed: the reference renderer's Shinonome reader stopped after its first glyph (most `ENDCHAR` lines carry a comment), so every ja picture before 23:3x showed Unifont. VL516 and VL517 are rebuilt in Shinonome.
  - Sheets VL514, VL515 and VL517 rebuilt (the empty lists, `1 NEW`, B's off-dots); VL516 rebuilt (Shinonome; the strip's captions read from the render).
- **2026-12-03 23:1x:** one fixed grid, 144 × 192 (§3), and ten languages.
  - Words read from the game's language tables; ja, ko and zh each on their own 16-dot face.
  - Soft keys fall back to words alone; the NO SVC legend narrows or stacks per market; Korean wraps between words, Japanese keeps small kana off a line's start.
  - Notes break at their `·`; numbered lines hang; a long room word gives up its mark; a title drops a repeated floor.
  - The route that runs past its sheet (RouteContinues); the dot gap starts at 4 px.
  - Sheets VL514 and VL515 rebuilt, VL516 (type sheet) and VL517 (ten languages) built.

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
