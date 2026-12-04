# FrontRooms system design data

*Owner of the data: 系统设计 (system design). Owner of every visual made from it: 平面视觉 · 信息设计 (information design). Red, 2026-10-15: "这部分的任务应该交给平面视觉·信息设计来负责，你只提供系统本身的元数据和信息".*

## Files

| File | What it holds |
|---|---|
| `systems.json` | **8 groups** (id, name, purpose, map position hint); **61 systems** (id, group, name, status, status class, one-line summary, owner, needs, open decisions (`open_decisions`), closed note); **78 dependency edges** (source → target means the target needs the source; `cross_group` is flagged); **123 decisions**: C01–C45 (system, reference, question, a short recommendation, and an optional `rationale`; 2 still open on 2026-11-04b) and A01–A78, items that never had a C id (answered ones carry `answer` and `date`; all answered on 2026-12-04c); a **glossary** of 10 terms; **the landing order** (`landing_order_proposed`, confirmed by Red on 2026-10-21: `landing_order_confirmed`) |
| `views.json` | Data for the single-question views: **encounter timeline** (4 lanes, illustrative seconds); **knowledge layers** (who knows what, plus the flows between layers); **verbs × objects** (noise and Attention per action and object); **Relay states** (9 states and 10 transitions) |
| **Live view** | **System Atlas** (平面视觉 · 信息设计), generated from these files. **Two links, one per Claude account** (Red, 2026-10-22, in the 信息设计 chat: keep both). Account A: https://claude.ai/artifact/FEPpCB6X8syv17wWXE1P3y. Account B: https://claude.ai/artifact/ErXVG51q42vUcJ7ns9GGEJ. Each account's session republishes only its own link, and neither account can open the other's. **The link on the account Red is using is current; check the data date at the top of the page.** It is rebuilt by `~/FrontRoomsVisualWork/info_type/atlas/build.py`, which also lints the data. The A0 sheet (Figma 3239:126) is frozen, and will be kept only if Red wants a print version |

**2026-12-04c (Red: the handheld phone's place, A78):**
- Red's own requirement (12-04 14:58, 设置菜单与画质预设's chat): on iPhone and iPad the raised phone sits at the far right, never over the left stick, and leaves at least 50 % of the picture in view, as on desktop. 交互设计 and 信息设计 research its size, place and touch together (from 15:08); their proposal comes to this line and to 设置菜单与画质预设. Not built.

**2026-12-04b (Red: A74, A76 and A77 as recommended):**
- Red answered "全部按推荐" (12-04 14:05, this line's chat) to A74 (the handset, as built), A76 (the view's dim x0.80, as built) and A77 (PHONE TEXT SIZE on an iPhone: C, double type past what the glass fits; not built yet). N8 has no open decision. Since 12-04 08:30 交互设计's fixed 144 x 192 dot grid is in main with looks A and B. The crosshair grammar gains the phone's rows (`../research/computer_ui/30_crosshair_grammar.md`): NO CHARGER is on (PH6).

**2026-12-04a (the phone as built; A75 settled by 关卡设计):**
- N9 is LIVE; N8, I7 and L9 are PARTLY_LIVE: in main since 2026-12-03, on in every map run from 23:22, not yet played. Missing: look B in play (交互设计's grid package), the office terminals' memo filing, the set's hand-off close-up and the stairwell receptacle (PH9). A75 was settled by 关卡设计 under Red's 12-03 delegation (Red can overrule): the set at every station below LEVEL 0, a 105 s start, one receptacle inside each stairwell. New open decisions for Red: A76 (the view's dim, x0.80 recommended) and A77 (PHONE TEXT SIZE on an iPhone, C recommended). A74 (the body) stays open; the handset is built as recommended.

**2026-12-03a (the in-game phone, Red's ask in this line's chat):**
- New systems N8 Pocket phone, N9 Phone map, I7 Phone notes and documents and L9 Charging set and outlets (all DESIGN, not built), with 12 new edges; N8 also feeds B4's noise meter. A64–A73 are Red's "全部按推荐" (12-03) to the phone research's function table and nine questions. A74 (the body) and A75 (where the charging set lies, the starting charge, stairwell charging) are open. Spec: `player_phone.md`; research: `../research/reports/游戏内 随身智能设备 界面调研.md`.

**2026-11-01a (peers' landings of 10-31 recorded as built; 系统设计 catch-up under 总控):**
- V6 (sash pry), V7a (foil), V7b (alarm door) and the Run! map hooks are BUILT_OFF behind their profile flags (sashPry, foil, alarmDoor, runRooms; the Level0 asset holds sashPry 0 and no key for the others). V5 and C37's 9 m run under FRONTROOMS_RELAY_V2, which has been in the Standalone, WebGL and iPhone defines since 10-31 21:01 (C44 asks Red). R5's B-floor stations are LIVE: N6 is LIVE and A35 ends. N2's chevron signs are not settled by R5.
- A60 (Red's Run! rethink, "全部按推荐", 11-03 23:18) and A61 (系统设计's rulings on the Run! cards: gates, order T, door numbers, rule 11, T5 door loudness 7.8 m / 35.1 m) are in 2026-11-04a; A62 (world text follows the language, EXIT = 出口) and A63 (decision 14, touch-close, "要，选 B"), the red tube's yes (A60 item 6, A61 item 6) and L8 as BUILT_OFF in scene 4 are in 2026-11-04b; RELAY §6 and its Decided block carry the rules.
- A58 (Red lifted the pool pause 11-03 14:19; R4 dates moved one day, 系统设计's) and A59 (Red's four-scene rule: new structures are built in main's fourth scene and enter the game on his word) are in 2026-11-03a; the playtest build 20261103-1434 (Relay v2 on) is noted on schedule R1 and B2.
- A51 to A55 are 系统设计's rulings on the peers' readings (V5 1-6, V7a 1-8, V7b 1-9 and its edge case, the Run! items, V6): not Red's words. A50 (Red's body-door picks) and C44 (keep Relay v2 on for the playtest? Red 11-02: "用 v2，测试过了才用") are in this version too, with C45 (the climb out of a basin, about 1.0 s). A56 is 系统设计's ruling on the bathroom dates (also not Red's word): schedule R4a about 11-07, R4b about 11-13 and the new R4c about 11-17 are the bathroom line's uncalibrated estimates for about 284–433 planned hours, and the pool stays paused by Red (11-01 17:34) until he lifts it. A57 is 系统设计's ruling on RELAY section 10 (also not Red's word): the player's door verbs are contact gaits after Red's body-door picks (A50), with the 2.0 s slam window and the 0.15 s barge carry in place of V5's 0.5 s grace for the player; what is built and live, what is behind a flag, and door row 12 (unanswered by Red) are recorded there.

**2026-10-30 (Red's answers and landings):**
- 30a–j: A36–A43, C19, C20 and C36 answered; Relay v2 steps V0 to V3b recorded; S5 and D7 LIVE, B3 and I3 BUILT_OFF.
- 30k: C37 opened (HR16: the catch distance, with the first test data). As built: C32's W fix, the sweep's waypoint 1 and devices queued in a chase (V3c). I2 corrected: A43's Game side is not in yet, so every close-up still pauses. I3 has its face and strings. N7 and B7 carry the B1 and define-on numbers.
- 30l: A44, the station TV's prompt is E · WATCH TV (Red in 叙事设计's chat).
- 30m: A43 is live (15:22), so only reading pauses now; WATCH TV is in on desktop (15:23); the terminal has its input branch and three more memo sets, and still waits for a desk (L2).
- 30n: the touch side of A43 and A44 is in (15:31): WATCH on the phone's USE disc, and no TEXT chip on a live close-up.
- 30o: terminal touch is in (15:42): tap and swipe on the picture. The terminal still waits for a desk (L2).
- 30p: S2 BUILT_OFF (V4a hearing, behind the define); the door-break look is in main (D3, A41).
- 30q: C37 = 3 (Red in this chat): the catch stays 0.7 m, and an encounter's first lock-on within 6 m holds 1.7 s. D3 is LIVE (door break, 17:40).
- 30r: new system P6 Languages and A45 (Red: "全部按推荐"). Door vision panels and PEEK are live (D1, A42, C36; the Run doors wait for M8). Door-break sounds (D3); the live mix on a live close-up (I2).
- 30t: S3 and S4 BUILT_OFF (V4b, with C37's long hold); P6 BUILT_OFF (in main, hidden); A46 on close-ups.
- 30u: A47 on L1, level transitions at top detail on desktop, the highest that holds frame rate on mobile.
- 30v: phones have turn-only wall arrows (W6, C34); no device measure yet.
- 30w: the language page is now one strip in the settings (P6, A45).
- 30x: Run doors belong to the Run! rooms, not to corridors by geometry (D1, A42, M8).
- 30y: new systems L7 Run! rooms and L8 Bathroom rooms, A48, and a new top-level `schedule` with target dates (Red asked for both to be dated; 系统设计's estimates, not course deadlines).
- 30z: A49, stations below LEVEL 0 in the next batch (Red: "排进下一批"); schedule item R5, later items one day back. A14, A40, N6 and N7 corrected: the take still calls a Relay that is out; A40 only held back the first send.
- 30z1, z2: the whole schedule moved up at Red's request, on the measured pace; account A is reserve quota, not parallel capacity.

**2026-10-29 (Red's answers and landings):**
- 29a–b: C34 (phone arrows: turn-only first, then measure full ones), C35 (the look-eye only on the playing station TV), A29–A34 (the 10-29 audit; Red in 总控's chat: "全部按推荐").
- 29c–e: HUD key B live, with its sounds (I4, I5). The first room is in main, switched off: the station, the floor key and the locked EXIT, the route to the station TV (N1, N3, N6, N7, D9, W6). The 150 s fallback counts from the start door's shut. A35 = A26-Q1 b: in a station run, no zone keys below LEVEL 0 (Red: "B"). C02 notes that Red started the v2 build (17:51).
- 29f: C33 = 2 (Red in this chat): a door or arch into every Tall hall, so the arrows reach them (关卡设计's generator rule, not built yet).

**2026-10-22 (Red's answers):**
- 22a–d: C23 (a LIT-locked sign over the EXIT now, chevron signs in its zone later), C24 = A (the route points at the floor's EXIT), A12 (doors swing away from the player; replaces A09 calls 2 and 3), and the landings of W1, the 33° fix and desktop look + E.
- 22e: the tutorial (Red in the 教程设计 chat: "全部按推荐（T1=A，T2=E1，T3 静止屏，T5 去掉文字卡，T6 标题电视带声音）"). New systems N6 Station and TV beacon and N7 Tutorial floor, 12 new edges, A13–A18. C15's key rule is replaced by one floor key per floor; the EXIT is locked; I6 becomes Desk monitors (still screens in the maze).

**2026-10-21c to f (Red's answers):**
- 21c–e: C27 = (d) and C18 = the EXAMINE defaults, from Red's "全部按推荐。" to 游戏视觉's own list (in the 游戏视觉 chat); D3, I4, D4, N2 and L6 follow tonight's landings.
- 21f: Red in the 系统设计 chat, "系统设计这边也全部按推荐（包括更正）". Answered: C01–C04, C06, C07, C10, C12–C17 and C22; new A09 (the doors + windows proposal defaults), A10 (fix the 33° aim bug) and A11 (door-shot details at 关卡设计's defaults); the landing order is confirmed. N1 is DESIGN now.
- Still open: C05, C08, C09, C11, C19, C20, C23, C24, C25, C26.

**2026-10-21a and b (re-opened 系统设计; b corrects the C10, C14, C15 and C22 costs with 关卡设计 and puts W1 first in the order):**
- real recommendations for C11, C14, C19, C22 and C25 (C14 and C22 carry a `rationale` with costs);
- C21 is answered (the motion family Red picked on 10-14); the one open part, the unlock-shot timing, is C27;
- D7 is BUILT_OFF, not BUILDING (the models are in main and unplaced); B2 notes the rules its core predates;
- `landing_order_proposed` is revised for the Alpha (exit, warnings bridge and small door fixes first). Red has not confirmed it.

**Since 2026-10-15b:**
- each timeline segment carries an intensity from 0 to 3, and each lane says what its intensity means (`intensity_note`);
- verbs × objects cells are objects (`text`, `effect`, `noise_m`, `attention`, `calls_relay`, `relay_only`);
- `systems.json` has a `glossary`;
- answered decisions stay, with `status`, `answer` and `date`.

**Words:** a *call* is only the director sending the Relay (see the glossary). Red’s open items are *decisions*, in the data and in every message.

**Status values:** LIVE, PARTLY_LIVE, BUILDING, BUILT_OFF, CLONE_ONLY, DESIGN, OPTION, NOT_DESIGNED. Each has a class: `in_game`, `built` or `not_built`.

**Sources:** `RELAY_PURSUIT_REDESIGN.md`, `research/computer_ui/*`, `research/computer_ui/00_interaction_inventory.md` (verified 10-08), the audit of 10-15, and Red's answers to date.

## Update protocol

- **Data changes:** 系统设计 edits these files. Examples: a system lands, a decision is answered, a dependency changes. `updated` is bumped and 信息设计 is told what changed.
- **Visual changes:** layout, type, grid, encoding and the choice of views belong to 信息设计 alone.
- **Who reads the files:** 信息设计 builds from them and never re-types data by hand.

## Why the A0 sheet (Figma 3239:126) reads poorly: 系统设计's analysis for 信息设计

The analysis is based on the research notes in `research/research_notes/游戏系统图 常见形式/`. The notes that matter most are `production_maps_and_review.md` (Librande, graph readability, Tufte) and `ai_pacing_horror.md`.

1. **One sheet tries to answer nine questions.**
   - Librande's SimCity practice split the work into three linked artefacts: an overview diagram, a sortable spreadsheet, and a grouped list carried into meetings. All three were cross-linked, not merged.
   - The published production diagrams in the notes each answer one question.
   - The A0 sheet merges A, A2, B, C, D, E, F, G and H onto one canvas, so there is no single entry point and no reading path.
2. **The same 52 systems appear three times.** They are the cards in A, the rows and columns in A2, and the rows in B.
   - The reader matches IDs across zones by eye: split attention, with no visual link between the three.
3. **The medium fights the viewing situation.**
   - Type at 1:1 reading size on an A0 canvas works on a printed wall. On a screen in Figma you get either the whole sheet, where the text is a few pixels tall, or a fragment, which loses its context.
   - Overview and detail are never readable at the same zoom.
4. **No pre-attentive hierarchy in the map.**
   - Each of the 52 cards carries four marks at similar weight: a status tag, an ID, a name and a decision badge.
   - Status is read from the word inside a 7 pt tag. Position, value and size are not used.
   - The node-link readability findings in the notes put the limit at around 20 dense nodes, and A shows 52 cards.
5. **The DSM is correct, but hard to read on screen.**
   - The cells are 10 pt, the labels are 7 pt, and the column IDs are rotated.
   - Finding one row-column pair needs a ruler or hover, and print has no hover.
6. **Too many weak distinctions.**
   - About five greys, four line weights (0.25 / 0.5 / 0.75 / 1 pt), dashed versus solid, and ink versus grey dots. Several pairs are too close to tell apart at a glance.
   - The key sits in the header, far from the marks it explains.
7. **Reading order and labels.**
   - The zone letters don't follow the layout. The left column runs A, H, D, then E, F with A2 and G inside it, and B and C sit on the right.
   - The zone questions are prose, and the cells use system jargon (G3 gate, W ≥ 42 m, Attention) that needs the design doc.
8. **The purpose is buried.**
   - The sheet exists so Red can decide (C01–C26), yet the decisions sit in the lower right and as small yellow badges elsewhere.

**Options for 信息设计** (yours to choose):
- **A linked set instead of one poster:**
  - an overview readable at screen size: 8 groups, status class shares, open-call counts, group-to-group links;
  - one detail sheet per group, all in the same layout (small multiples), each with its own decisions;
  - the ledger as a sortable table, not a poster;
  - one frame per single-question view (timeline, layers, verbs × objects, states).
- **Decisions as the primary layer** for review.
- **Status by position or value**, not by reading a word.
