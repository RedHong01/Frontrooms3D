# FrontRooms system design data

*Owner of the data: 系统设计 (system design). Owner of every visual made from it: 平面视觉 · 信息设计 (information design). Red, 2026-10-15: "这部分的任务应该交给平面视觉·信息设计来负责，你只提供系统本身的元数据和信息".*

## Files

| File | What it holds |
|---|---|
| `systems.json` | **8 groups** (id, name, purpose, map position hint); **63 systems** (id, group, name, status, status class, one-line summary, owner, needs, open decisions (`open_decisions`), closed note); **85 dependency edges** (source → target means the target needs the source; `cross_group` is flagged); **159 decisions**: C01–C45 (system, reference, question, a short recommendation, and an optional `rationale`; 2 still open on 2026-11-04b) and A01–A115 (no A109), items that never had a C id (answered ones carry `answer` and `date`; A104, A105 and A106 open on 2026-12-19h); a **glossary** of 10 terms; **the landing order** (`landing_order_proposed`, confirmed by Red on 2026-10-21: `landing_order_confirmed`) |
| `views.json` | Data for the single-question views: **encounter timeline** (4 lanes, illustrative seconds); **knowledge layers** (who knows what, plus the flows between layers); **verbs × objects** (noise and Attention per action and object); **Relay states** (9 states and 10 transitions) |
| **Live view** | **System Atlas** (平面视觉 · 信息设计), generated from these files. **Two links, one per Claude account** (Red, 2026-10-22, in the 信息设计 chat: keep both). Account A: https://claude.ai/artifact/FEPpCB6X8syv17wWXE1P3y. Account B: https://claude.ai/artifact/ErXVG51q42vUcJ7ns9GGEJ. Each account's session republishes only its own link, and neither account can open the other's. **The link on the account Red is using is current; check the data date at the top of the page.** It is rebuilt by `~/FrontRoomsVisualWork/info_type/atlas/build.py`, which also lints the data. The A0 sheet (Figma 3239:126) is frozen, and will be kept only if Red wants a print version |

**2026-12-20c (the Office's paint):** 游戏视觉 · 墙面脱落 landed it at 03:37: Office rooms lose their paint as Level 0 rooms lose their paper, in ragged patches, and teach the codex's rule 2 too. A115, W1 and RULES rule 11 say so. 2026-12-20d: the rule's words cover paper and paint (land_walls, 03:42): WHERE THE WALLS ARE TORN, IT HAS BEEN. BARE WALLS HAVE NOTHING LEFT FOR YOU. 159 decisions, lint clean.

**2026-12-20b (rooms, and in main):** A115 as landed: the stripped place is a room (it ends at its doorways), not a 12 m block, and it changes only while the player is 5 m or more from it with no bare stretch in view. In main: the stripped rooms since 03:21:56 (游戏视觉 · 墙面脱落), the codex's rule 2 since 03:28 (land_cs6m; words UNSIGNED). The rule is learned from what really came off the walls: a wall that came down, seen, or a stripped room walked into. RULES rule 11, A110, A113, W1, RELAY §9.6 and the spec's §2.7 say room. 159 decisions, lint clean.

**2026-12-20a (bare walls mean it has been here):** Red, 12-20, plain user turns: 02:18:20 and 02:19:07 in 游戏视觉 · 墙面脱落's chat (transcript 6ef83135): 「…在怪物去过的地方，如果玩家再回来，就会发现它整个区域的墙纸都会随机的大面积的脱落。…如果是怪物巡逻过的地方的话，可能再回去就没有什么好处了。对。」 and 「…如果玩家就是3番5次去到同一个区域的话，它最终会脱落到整个屋子就是只有原始的墙面，没有任何的墙纸。」; 02:20:48 in 总控's chat (transcript 99abd9e1): 「只用墙纸提示」 = A115 under W1.
- Every area the Relay has walked through loses its wallpaper while the player is away: 55 % of the rolls, then 75 %, 90 %, and all of them from the player's fourth visit on. It stays until the floor changes.
- An area that still holds something for the player keeps its paper, and nothing is taken out of the game. So bare walls always mean: it has been through here, nothing left for you.
- This replaces the traces' end after 45-90 s (A110, A113) and, for the paper, 'never from travel'. A110's numbers still time the live change and the fresh trace.

RULES rule 11 (Walls, a note at Arrows), RELAY §9.6 and the spec's §2.7 say so. In main since 02:17: one wall comes down where it lingers 3 s. The areas are built, not in main yet. 159 decisions, lint clean.

**2026-12-19l (landings recorded, 21:0x):** Three landings since 19:57 touch this data.
- A114 under W2 came with 声音设计's 20:20 landing (`fr land land`, 258 files, on Red's 批准落地 in its chat): B3, the chase's signals. The lock-on chime stays the only 'seen' cue. The chase's start is the Relay's own 3D body sound, with the 2D chase bed. On losing it, 3 s fades and nothing else. 游戏视觉 signed the numbers for 系统设计 on Red's 「系统设计的数字由游戏视觉来签」. The same landing added a B3 line to the RELAY decisions block. Both are kept as written.
- The wall W1's live trigger counts glass as sight, in main since 20:46 (`live_glass`, 关卡设计 · 第一间房与追逐信号, on Red's 批准落地 at 20:34:21 in its chat). This closes A110's open point, as A113 has it.
- The zone look's hooks `WarnStageNow` and `WarnPositionNow` are in main since 20:02 (`warn_now`, 关卡设计). The zone look itself has not landed: A104-A106 are open, and A112's arrows wait for it.

158 decisions, lint clean.

**2026-12-19k (rule 11 rewritten):** Red, 12-19 19:5x in 系统设计's chat: 「按这段改」, to the text in `research/relay_pursuit/50_lamp_territory.md` §2.7 = A113 under W1, now RULES rule 11. The rule covers four things:
- Cues show the Relay only in the world and only near it.
- The walls change round it within 12 m while it is in sight, and leave traces where it lingered.
- The lamps warn by its path distance; in the zone look the core's lamps may go out, while its lens light keeps it visible.
- The arrows guide the way out, with A112's exception.

No circuit stays dark: W9 is now BUILT_OFF (retired with territory_off, 19:00). A106 keeps the core's floor and the lens fill as its look call. RELAY §9.6-9.7 and the spec's §2.2-2.5 are aligned. 157 decisions, lint clean.

**2026-12-19j (arrows toward the Relay inside the zone rings):** Red, 12-19 19:27:17 in 分区光照's chat (checked in its transcript), to 灰色区域里的箭头：指向怪物，还是指向出路？: 「指向怪物」 = A112 under W6. Inside the zone look's near ring and core the wall arrows point one step along the path toward the Relay; everywhere else the cue's rules hold. This reverses RELAY §9.6's never-mark rule and the 10-22 pressure-route ruling inside the rings, and 教程设计's D4 there. RULES rule 11 carries the exception. Not built (the zone look is clone-only). 156 decisions, lint clean.

**2026-12-19i (the build round):** A111 (5) settled by 总控 at 19:1x. Red has asked it for incremental builds rebuilt as content lands, so no build round waits for the switch; the switch goes into the first build after it lands, and the App Store media are re-recorded after it. The owners took their rows the same hour: Q1 lamp_square, Q2 关卡设计, and Q3 and Q5 游戏视觉 (the readers and the re-bake through a sub-chat). 155 decisions, lint clean.

**2026-12-19h (the square lamps across the game):** Red, 12-19 18:27 in 系统设计's chat: 「另外的对话目前已经把游戏做成了小正方形的方灯，然后我需要你基于这个去把整个游戏的光照烘焙替换成小的心布局的方灯，同时通知所有对话还在利用旧的长方形灯的替换成新灯。」 = A111 under W1: the square L11 in Red's Q2 layout (18:12, two a cell) under every non-Tall troffer ceiling in the game; a lamp in the rules stays a cell (one Fixture, one Light); in Q2 cells an ambient Dead reads Dim; Tall keeps L03; the four map zone cubes, the game's only stored lighting bake, are recaptured after. Not built (main has L03 only); build list and owners in `research/relay_pursuit/50_lamp_territory.md` §10. Also fixed: S6 and W1 now list their open decisions (A104; A105, A106), so the lint is clean again. 155 decisions.

**2026-12-19a-g:** A102-A110 were written for this line by 游戏视觉 (E, local_e781f716) on Red's word 「系统设计的数字由游戏视觉来签」 (12-19 00:3x, the course chat); their notes are in `systems.json`.

**2026-12-09e (the placard in the game):** A98 (d) built: the reprinted evacuation plan, line 3 "IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA.", is in the game in all ten languages on every W1 placard and the lost-player EGRESS sheet, with the TEXT panel on the new keys (游戏视觉 16:57 code, 16:59 art; 平面视觉's art, VL572/VL573), together with TR4's line 1 and wall-arrow legend item. W1's summary notes it; (a)-(c) not built. 146 decisions, lint clean.

**2026-12-09d (the placard reprint):** Red, 12-09 in 系统设计's chat, to "Should the 平面视觉 session that's running now also update line 3 of the printed plan?": "Yes, update it". A98's answer amended; sent to 平面视觉 (graphic-a). 146 decisions.

**2026-12-09c (the caught card and captions):** Red, 12-09 in 教程设计's chat (relayed by that session, quoted in `research/tutorial/20_requests.md`): "Q2 加，用报警记录的口吻" = A100 under W4: after a catch the card says, in the building's alarm-log voice, why it came, how it found you and what happens next (TR5; not built). "字母由assit 选项里开，永远不要自动开" = A101 under P2: captions stay off by default and only the player turns them on (TR6, no change). 63 systems, 85 edges, 146 decisions (open C25, C26).

**2026-12-09b (darkness becomes the Relay's ground):** Red, 12-09 in 系统设计's chat 灯光怪物指示逻辑, "全部按推荐" to the lamp-warning ask after an 8-agent study (players do not read lamp dips as the Relay closing in). New system W9 "Its ground: dark circuits" (group 3, DESIGN; needs L1 and B1, two new edges). A97 under W9: lamp circuits go dark where the Relay lingers (variant B in two steps; step 2's far pools after a playtest); W1 becomes a whole-room brown-out that never goes out, the lenses dim (V1), the arrows wait for the first burst. A98 under W1: ambient flicker thinned and given its own form, no Off lamps in the EXIT band, the key take dims nothing, placard line 3 "IF ALL THE LIGHTS DIM AT ONCE". A99 under B3: a staged first sighting and a 10-minute learning window. Rule 11 read on Red's word: the ground is not a radar (RULES 11 amended). Summaries of W1, W6, N6, B2 and B3 updated. Spec `research/relay_pursuit/50_lamp_territory.md`. The Dec 10 playtest kit changed too (Course/DIARY12.md: no hints on lights, Q5b and Q5c). 63 systems, 85 edges, 144 decisions (open C25, C26).

**2026-12-09a (office guidance and lost help, after the 12-06 playtest):** Red, 12-09 in 交互设计's chat 墙纸箭头引导机制 (relayed by that session, quoted in `research/interaction/wayfinding/20_design.md` §10-11): "目前办公室的引路逻辑只有电脑" and "开始让对应对话推进这两个" = A95 under N5: the Office terminals (I3) get placed, one per Office zone, with a FLOOR PLAN page (N5) that is stored in the phone and wakes for a lost player; not built yet. "全部按推荐" = A96 under W6: the print leans for a lost player at warning stage 0 (in main 10:24), the lost watch v2 (in main), the phone map's clear "you" and pinned EXIT (in main 10:22), the lost sheet's fixes (queued); a sound lead toward the goal "先不做". A96 amends RELAY §9.6's "never because the player seems lost" (the full arrow stays the Relay's). Summaries of I3, N5, W6 and N9 updated. 62 systems, 83 edges, 141 decisions (open C25, C26).

**2026-12-06i (A94 ruled):** after research (Apple's edge protect, UIKit and Unity's deferral, iPadOS 26.1's Slide Over), 系统设计 ruled the iPad's bring-back swipe: a 48 pt band on the iPad and the Duo's inner display, a 0.5 s start, ±45°, and the right edge's system gestures deferred while a run is in play with the phone aside; 交互设计 builds. 62 systems, 83 edges, 139 decisions (open C25, C26).

**2026-12-06h (A93: the desktop key panel stays):** Red, 14:54:28: "电脑版不动" = only the touch platforms' key panel moves up; the desktop's stays bottom left. 62 systems, 83 edges, 139 decisions (open C25, C26, A94).

**2026-12-06g (Red's 13:44 list, for the next login):** the key panel moves up into the room label's band on every platform (A93, under I5); the iPad's right-edge bring-back swipe is too strict, to be researched against Apple's practice and ruled (A94, open, under N8); the phone drawn as dots without its body, on nearly every platform, goes to 游戏视觉 as a fault. Red 13:46: written up for the next login. 62 systems, 83 edges, 139 decisions (open C25, C26, A94).

**2026-12-06f (the handheld phone: whole in view; look first while walking):** Red, 13:41 in 系统设计's chat with five screenshots: the raised phone is never cut by the screen's right edge, slightly smaller on the iPhone Duo (A91), and while the stick walks a drag that starts on the phone turns the view, a tap still goes to the phone (A92); both under N8, not built yet (交互设计, with 游戏视觉 for the body). 62 systems, 83 edges, 137 decisions.

**2026-12-06e (the phone on Y in main):** Red 13:30 "现在就做"; 交互设计 landed the key change at 13:32 (land_padphoney): Y raises and lowers the phone, RB pages while it is up; the key map's labels and the docs follow. 62 systems, 83 edges, 135 decisions.

**2026-12-06d (the phone on a pad's Y):** Red, 13:25 in 交互设计's chat: a pad's Y raises and lowers the phone; 系统设计's ruling with 交互设计's proposal: RB pages while it is up and no longer raises it, View stays a second key, LB stays RUN (A90, under N8); not built yet. 62 systems, 83 edges, 135 decisions.

**2026-12-06c (A89's transition in main):** Red 13:21 "直接开始做就可以"; 交互设计 landed the touch controls' transition at 13:24 (land_padswitch: out right as one card, back dealt from the right); the connected-pad icon is still to build. 62 systems, 83 edges, 134 decisions.

**2026-12-06b (A89 narrowed):** Red, 12-06 13:20:45: the touch controls keep hiding only on the pad's first use, but with a transition, and a motion icon shows that a pad is connected (in place of the bare CONNECTED flash). To build: 交互设计 (its next login), the icon drawn by 游戏视觉. 62 systems, 83 edges, 134 decisions.

**2026-12-06a (a pad hides the touch controls):** Red, 12-06 13:16 in 系统设计's chat, sharpening his 10-29 word: when a pad connects on a phone or iPad, every touch control leaves at once with the new motion, and a notice says the game is now played with the controller (A89, under P1); today they hide only once the pad is used. To build: 交互设计. 62 systems, 83 edges, 134 decisions.

**2026-12-05r (A88 detail):** with the room label gone, a touch on its old place turns the view (the keep-out freed, 交互设计 told); 关卡设计's combined test row 73. 62 systems, 83 edges, 133 decisions.

**2026-12-05q (touch cards in; the room label out):** 交互设计's touch pause card, caught card and TAP TO START take the motion since 19:43 (A87; touch draws no run-end screen); the close-up's hint line leaves with it since 19:36-19:39 (关卡设计, 游戏视觉); the HUD's top-left room label is out of play on every floor and platform since 19:44 (A88, 关卡设计). Not yet run in Unity. 62 systems, 83 edges, 133 decisions.

**2026-12-05p (the HUD's room label goes):** Red, 19:37 in 系统设计's chat, with a screenshot: "同时我需要你把这个在全项目去掉，以后不需要这个UI部分了。" = the top-left room label (LEVEL 0 / THE MAZE and its ZONE line) leaves every floor and platform (A88, under L1); handed to 关卡设计, not done yet. 62 systems, 83 edges, 133 decisions.

**2026-12-05o (A87: the phones are the touch platforms):** Red, 19:37 in 系统设计's chat: "是，触屏版" = A87's "手机的" means the touch platforms; the in-game phone's raise and reader keep their motion (its screen change already deals, A85). 62 systems, 83 edges, 132 decisions.

**2026-12-05n (every screen takes the new motion):** Red, 12-05 18:43 (设置菜单与画质预设's chat): all screens, the phones' and the others, follow the same motion logic with their layouts unchanged; 19:15 (交互设计's chat): every platform finished to it and landed (A87, under P3). In main: the ESC sheets (A86: desktop 18:57, touch 19:18), the desktop title prompt 19:24 and the caught and pause cards 19:29 (关卡设计); the touch cards being built (交互设计). 62 systems, 83 edges, 132 decisions.

**2026-12-05m (A86 settled):** Red, 18:37 in 交互设计's chat, on the 0.32 s frost re-render: "可以，就这个"; A86 says so, with the close as 交互设计 and 设置菜单与画质预设 set it (the game back at once, the frost fading out over 0.32 s). 62 systems, 83 edges, 131 decisions.

**2026-12-05l (ESC opens the settings by frost, then deal):** Red, 12-05 18:00 in 交互设计's chat: option 2 · 先结霜再发牌 (recommended), the frame fading in place and only the rows dealt in as on E (A84), and the frost slowed to just faster than the slow preview (0.32 s): A86 under P3, not built yet (desktop 设置菜单与画质预设, touch 交互设计). 62 systems, 83 edges, 131 decisions.

**2026-12-05k (the phone's page switch in main):** 交互设计 landed A85 (B · dot-matrix) at 17:23 (land_phonedeal), with 信息设计's tick terms (agreed 16:24); not yet run in Unity. A85's answer, N8's summary and `player_phone.md` §2 say so. 62 systems, 83 edges, 130 decisions.

**2026-12-05j (the re-deal motion; the desktop phone at the right in main):** Red, 12-05 in 交互设计's chat: 12:21 "选4redeal" = the settings menu's group change deals the rows in (A84, under P3; in main: desktop 12:47-14:11, 设置菜单与画质预设; touch 15:42, 交互设计); 16:18 "B 点阵版" = the phone's screen change carries it to the dot-matrix LCD in two character steps, no blank frame (A85, under N8; being built, 交互设计), off under CAMERA MOTION 0 %, iOS Reduce Motion, REDUCE SCREEN EFFECTS or REDUCE FLASHING (rows rewritten in place within 0.06 s), the stairs' floor change still a cut (both confirmed by 系统设计). The desktop phone at the right with the sideways put-away (A1 + D2) is in main since 10:00 (交互设计; 游戏视觉's body 10:03): A78, A79, N8 and `player_phone.md` say so. 62 systems, 83 edges, 130 decisions.

**2026-12-05i (the reception gate's key C and A8 doors in main):** 3D建模 landed RG7 12-05 08:24-08:25 in three packages on 关卡设计's, 游戏视觉's and Lighting's terms (the kits; key C on the SECURITY counter with its HUD; the A8 openings carved 2.438 m, the wall rows' door head per door) and the tall door-break models at 09:25. D10 is now LIVE: all four of Red's picks (A80-A83) are in main; not yet run in Unity (关卡设计's combined test row 66); 游戏视觉 still fixes three break details. A82's answer and D10's summary say so. 62 systems, 83 edges, 128 decisions.

**2026-12-05h (the reception gate, D10):** Recorded at last (its 11-22 inbox note; Red 12-05 08:18 "让它们继续"): new system D10 Reception gate (group 4, PARTLY_LIVE; needs D1, D9, I1, I2; N7 needs it), with A80 (the read: the placard's close-up 5 s in all, Red 11-22), A81 (once per launch, Red 11-22), A82 (key C and doors A8, Red 12-05 01:15; not built yet, 3D建模's RG7) and A83 (read cue B, Red 12-05 08:09; in main 08:11); A40's onboarding clock counts from the gate's unlock. 62 systems, 83 edges, 128 decisions.

**2026-12-05g (Red: the desktop phone at the right):** Red, 12-05 08:07 (游戏视觉's chat): "右边 + D2": the desktop phone sits at the right too (A1: 24 px from the right edge, a third of the key hints showing, at 100 %), replacing the slide from 125 %, and is set aside sideways like the handhelds (D2). Not built yet (交互设计). A78's and A79's answers, N8's summary and `player_phone.md` §3 say so.

**2026-12-05f (as built: land_held):** 交互设计 landed `land_held` (12-05 06:13, gate and independent check passed): a winded player's RUN lowers the raised phone on every input and starts no run (this line's 01:38 ruling), and the raised screen goes to 游戏视觉's panel for the held sway. A79's answer, N8's summary and `player_phone.md` §3 say so.

**2026-12-05e (as built: A78):** 交互设计 landed A78 (12-05 04:35, `land_a78`, 28 files, gate and independent check passed): on every iPhone and iPad the raised phone sits at the far right with its cap (option A); no PHONE key; a push on the phone sets it aside, a swipe in from the right edge brings it back; the map pans; the first-time cues and PHONE BY TAP work; the desktop slides right from 125 %; A79 kept. The held sway and the winded RUN follow in `land_held`. Compiled; not yet played. A78's answer, N8's summary and `player_phone.md` §11 and §14 say so.

**2026-12-05d (as built: the phone's motion, path A and the gait):** Red, 12-05 02:17:59 (this line's chat): path A for the put-away (游戏视觉's question 6; desktop D1 for now), and 02:19:35: the held sway follows the direction of travel (ahead: bob larger than sway; a turn on the spot: sway only). 游戏视觉 landed it 02:29 (`player_phone_aside`: body, LCD and its shader): dark first on every lower (live now with land_a79's hold), the swing to the body side to ×0.77, the dark bring-back, the bob and sway (16 / 6 px ahead, 14 px sidestep, 21 px turn on an iPhone 16 Pro), RUN's swing-off. The sway shows once 交互设计's A78 build lands. A79's answer, N8's summary and `player_phone.md` §3 say so.

**2026-12-05c (as built: A79's rule; the winded ruling):** 交互设计 landed A79 (12-05 01:36, `land_a79`, 12 files, gate and independent check passed): RUN's press on every input lowers the raised phone and the run starts in the same frame; nothing brings it back; hold mode, a dead phone, the reader and a run held into a raise as in A79's answer; the 0.10 s off phase acts once 游戏视觉's body publishes the screen light; the LEFT-HANDED swap is gone. This line ruled 01:38 (Red can overrule) that a winded player's RUN still lowers the phone, with no run (built today as doing nothing). A79's answer, N8's summary and `player_phone.md` §3 and §14 say so.

**2026-12-05b (as built: PHONE BY TAP):** 设置菜单与画质预设 landed the TOUCH row PHONE BY TAP, off by default (12-05 00:47, `stage_phone_by_tap`, `FrontRoomsSettings.cs`), then the touch rows' words in nine languages and CJK font fixes (00:50, `stage_touch_phone_rows`) and its IA (00:51). Compiled for macOS and iOS; it acts once 交互设计's A78 build lands, so nothing is run yet. N8's summary and `player_phone.md` §11 say so.

**2026-12-05a (Red: A78's last questions and the bring-back):** Red, 12-05 00:39 (交互设计's chat): "全部按推荐" to its four choices of 00:12. On the map a swipe pans the picture in every direction, so the phone is pushed away by its plastic, its top row or its keys (a quick swipe right on Notes, Documents and the reader); first-time cues in both places (»» PUT AWAY on the phone, a ‹ groove at the right edge after the first set-asides), which PHONE HINTS brings back; a TOUCH row PHONE BY TAP, off by default; the phone comes back dark and lights as it settles ("in, then on"). The off phase is 0.10 s on every platform (交互设计's land_a79). A78's and A79's answers, N8's summary and `player_phone.md` §3, §11, §12 and §14 say so. Not built yet.

**2026-12-04n (Red: the phone's sway, put-away and RUN, A79):** Red, 12-04 23:43 (交互设计's chat): the held phone sways and tilts with the run and leans with the turn; putting it away on a handheld darkens the screen first, then the phone retracts. A72 let nobody run with the phone up, so 交互设计 asked him to choose (1 keep A72 / 2 run with the phone up / 3 RUN puts it away); 23:55 (this line's chat): "方案3，不自动拿回". RUN while raised plays the same put-away and the run starts at once; the phone stays away until the player brings it back. The rules switch at the press; the screen goes dark in about 0.1 s (this line's ruling), then 游戏视觉's 0.30 s retract. New decision A79 (124 decisions); A72's answer notes the amendment; N8's summary and `player_phone.md` §3, §12 and §14 say so. Not built yet (交互设计 the drive, 游戏视觉 the motion).

**2026-12-04m (as built: the LEFT-HANDED switch is gone):** 设置菜单与画质预设 removed the LEFT-HANDED row and its strings (12-04 20:52, `stage_left_handed_out`); `FrontRoomsSettings.TouchLeftHanded` always reads false, so every player's stick is on the left at once (交互设计 removes the swap itself inside its A78 landing). A78 is in its IA §8 (20:55). Compiled for macOS and iOS; not yet run. N8's summary says so.

**2026-12-04l (Red: the rest of A78):** Red, 12-04 20:45 (this line's chat): "其余按推荐": the LEFT-HANDED switch goes (the movement stick is always on the left); the desktop phone slides right from 125 % (100 % unchanged); narrow iPad windows are not capped for now. 交互设计 builds A78 whole; 设置菜单与画质预设 removes the LEFT-HANDED row with them, writes A78 into its IA and, also by Red's word, picks the light's air tiers. A78's answer and N8's summary say so.

**2026-12-04k (Red: A78 option A; the phone set aside by a swipe):**
- On 交互设计 + 信息设计's joint proposal (`../research/interaction/phone/handheld_place.md`), Red picked option A (12-04 20:39, this line's chat): on iPhone and iPad the raised phone sits at the far right, its whole body never past the screen's middle, one size per display (every iPhone unchanged; the Duo's outer display 341.7 pt, the iPad mini 574.5 pt). It stays at the right always, never mirrored (20:37).
- No PHONE key (20:39-20:40): on the phone's area a left-to-right swipe sets it aside; a swipe in from the screen's right edge brings it back. The motion reads as the phone taken aside and not looked at, both ways (20:41; 游戏视觉). 系统设计's ruling, Red can overrule: aside is the lowered state for every rule (full speed, no drain, no reading).
- Then asked of Red: the desktop slide from 125 % (1b), the LEFT-HANDED switch (it swaps the stick to the right), narrow iPad windows; answered 20:45 (2026-12-04l). A78's answer and N8's summary say so; 123 decisions; open C25, C26.

**2026-12-04j (as built: memo filing, I7):**
- 游戏视觉 landed the office terminal's memo filing (12-04 20:24, `player_phone_memo_filing`): each memo files into the phone's Documents when it opens in Read Memo (title FROM · RE, the body, and the note line by 叙事设计's index table), once per run with the first place kept, in the player's language from the terminal sets; nothing without a phone, while a dead or docked phone still files. Checked in its clone (449 checks, 0 failures). Players meet it only once terminals stand in map runs: 关卡设计's parked L2 (host desks) and 游戏视觉's V2 (I3 stays BUILT_OFF). Compiled for macOS and iOS; not yet played.
- I7's summary says so; no decision changed (123 decisions; open C25, C26).

**2026-12-04i (correction):** the PHONE TEXT SIZE steps in 2026-12-04g follow `../research/interaction/phone/20_design.md` D21: the iPad mini and the Duo's outer display also get STANDARD · LARGE, and a 13-inch iPad gets 100 % to 175 % and LARGE (not five steps). N8's summary and the spec say so.

**2026-12-04h (as built: the set's hand-off close-up is live):**
- 关卡设计 added its public entry into the Inspect phase (12-04 18:57, `inspect_handoff`: `FrontRooms3DGame.HandOff.cs` plus three one-line calls, 游戏视觉's spec), so 游戏视觉's close-up (18:55) now runs: the first take of the charging set pauses the world, brings the set and its charger card up together, the card square on and readable, then files it as the player leaves (Auto by default; 教程设计, not running on B, may choose Examine; a take under a perceivable threat stays plain). The same line landed Lighting's M1-M4 (18:04-18:11; rendering, not tracked here). Compiled for macOS and iOS; 游戏视觉 then ran the close-up end to end in a clone synced with main (259 checks, 0 failures, no console errors: both takes open it, every exit closes it, the card is filed once, an abandoned run records nothing); not yet played.
- L9's summary says so; still missing PH9 (the stairwell receptacle). No decision changed (123 decisions; open C25, C26).

**2026-12-04g (as built: double type, A77 C; the set's close-up code):**
- 交互设计 landed double type (12-04 18:54, `land_double`; `../research/interaction/phone/20_design.md` D21, D26): the fixed 144 x 192 grid everywhere, and past what the glass fits the letters double on the same glass (100 % never doubles). PHONE TEXT SIZE now gives STANDARD · LARGE on every iPhone, the iPad mini and the Duo's outer display, 100 % · 125 % · LARGE on an iPad 11 and the Duo's inner display, 100 % to 175 % and LARGE on a 13-inch iPad; landscape desktops as before (an upright desktop window gets LARGE at 200 %). With it 叙事设计's phone-only soft hyphens (`Assets/Resources/Phone/PhoneHyphens.txt`) and A78's cap as a parameter (`HandheldGlassCap`, off until Red decides A78). Compiled for macOS and iOS; not yet run.
- 游戏视觉 landed the charging set's hand-off close-up code (12-04 18:55, `player_phone_closeup_code`): inert until 关卡设计 adds its public entry into the Inspect phase; until then every take stays plain and the charger card is filed unseen.
- N8's and L9's summaries say so; no decision changed (123 decisions; open C25, C26).

**2026-12-04f (as built: the PHONE HINTS row):**
- 设置菜单与画质预设 built the PHONE HINTS row (12-04 18:01, `stage_shadow_tiers_hints`): under CONTROLS (desktop after RAISE PHONE, touch after STICK HINTS, shown only with the phone), default ON; it reads `FrontRoomsPhoneHints.PhoneHintsOn` and writes `SetPhoneHintsTaught`. Three strings in the nine tables; 叙事设计 signs them with the hints' words. The same landing keeps handheld lamp shadows inside URP's limits (Lighting's Q1 and Q2): a 2048 atlas at SHADOWS LOW and in Low Power Mode, and URP's cap of 32 shadowed lights; by 18:12 the count of shadowed map lamps per frame is 关卡设计's own (16 on desktop, 8 on iPhone and iPad, `FrontRoomsMapWorld.ShadowLampsDesktop` / `ShadowLampsHandheld`), part of its Lighting fixes M1-M4 (18:04-18:11). Rendering, not tracked in this data. Compiled for macOS and iOS; not yet run.
- N8's summary says so; no decision changed (123 decisions; open C25, C26).

**2026-12-04e (as built: the phone's key hints, N30):**
- 交互设计 landed the key hints (12-04 17:18, `land_hints`; `../research/interaction/phone/20_design.md` D25, CONTRACT §4): with a keyboard or a pad, up to three lines beside the raised phone name the current screen's keys, in the game's key-chip style, on 教程设计's rules (only while the phone is up; each gone at its first use or after 60 s on screen; none on touch, none on the glass). 8 rows in each of the nine tables, AI drafts until 叙事设计 signs them. The PHONE HINTS row (bring them back, or retire them by hand) is 设置菜单与画质预设's, not built yet. Compiled for macOS and iOS; not yet run.
- N8's summary says so; no decision changed (123 decisions; open C25, C26).

**2026-12-04d (as built: NO CHARGER on; the phone's settings rows):**
- 关卡设计 turned PH6 on (12-04 14:24, `phone_no_charger_on`): `FrontRoomsPhoneLink.NoChargerRefusal` is true, so an outlet aimed before the charging set is taken says NO CHARGER from the same aim as CHARGE PHONE: the dot and the words, no glyph and no touch USE; E does nothing and posts no noise. Ruled by this line (the crosshair grammar's phone rows, 12-04); Red can overrule. Compiled for macOS and iOS; not yet run.
- 设置菜单与画质预设 built the phone's settings rows (12-04 14:54): under COMFORT a PHONE header with PHONE TEXT SIZE (A77 C), PHONE SCREEN (AUTO · LIGHT · DARK) and REDUCE SCREEN EFFECTS; under CONTROLS, RAISE PHONE (TOGGLE · HOLD); under ASSIST, PHONE MAP ARROW. STEADY WARNING is a pushed value (from REDUCE FLASHING or REDUCE SCREEN EFFECTS), not a row. Until double type is in main an iPhone shows no PHONE TEXT SIZE row. PHONE HINTS waits for 交互设计's key hints (N30). 28 strings in the nine tables; compiled for macOS and iOS; not yet run.
- N8's and L9's summaries say so; no decision changed (123 decisions; open C25, C26).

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
