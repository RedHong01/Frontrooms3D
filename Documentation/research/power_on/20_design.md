# Power-on sequences · the guard's phone and the office terminal

*平面视觉 (line `graphic`, account A, session local_0cd8e297), started 2026-12-09. Stage: designed, rendered and specified; nothing is in the game. 平面视觉 · 信息设计 took the phone half into `PHONE_SCREEN_SPEC.md` §6.8 (12-09) after its VL557 flag replaced my first dot test; the changes it asked for are in. No game file was changed, no Unity was run, nothing was downloaded. The phone is drawn through 平面视觉 · 信息设计's reference renderer (`W/info_type/phone/lcd_render.py`, read only) and the last step of its boot through 交互设计's B deal (`~/FrontRoomsInteractionWork/phone_motion/final/tools/native/deal.py`, read only). The terminal is drawn through the C20 atlas (`Assets/Resources/Terminal/TerminalFace.png`) on an 80 × 25 grid, with a numpy port of 游戏视觉's tube shader (`Assets/Resources/Rendering/FrontRoomsScreenVideo.shader`) applied once. Every string is a placeholder for 叙事设计.*

**Red's ask** (2026-12-09 10:28 PST, chat 游戏视觉和平面视觉开机界面, transcript 68d5fcf6, plain user turn): "同时我希望你打开游戏视觉和平面视觉两个对话，让平面视觉做一个手机最开始开机的界面和电脑开机的界面（界面指的不只是一个静帧，也是开机的motion transition）。"

**Reused, not redone:** the phone's look, grid, type, strip and states (`research/info_type/PHONE_SCREEN_SPEC.md`), its motion grammar (交互设计's phone_motion `SPEC.md` §8, A85 "B 点阵版"), its rules (`system_design/player_phone.md`), its fiction (`research/narrative/97_player_phone.md`: HALVERSON VISITOR, tilt switch, memory cell, `NO SVC`), the first raise at the reception (`research/tutorial/10_proposal.md` R0–R3). The terminal's raster and program (`research/computer_ui/41_c19_period_interaction.md` §3–§4), period facts (`computer_ui/10_research.md`: MS-DOS 4.01, the `C>` prompt and `PROMPT $P$G`, NetWare's LOGIN from F:), the tube and its power-on (`SCREENS_VISUAL_SYSTEM.md` §3 layer 3; `FrontRoomsScreenVideo.EvaluateTube`). New sources are in `SOURCES.md`.

## 0. The short version

| | Phone (HALVERSON VISITOR) | Office terminal (VISITOR REGISTER, OFFICE MEMO) |
|---|---|---|
| From | the dark glass, at the raise's "on" | the dark tube, at the power switch |
| To | the first usable screen (LEVEL 0's Map, the reception lit) | the program's MAIN, ready for READ |
| Length | cold 2.38 s · warm 1.93 s · calm 0.15 s (the wake, then the first screen cut in) | boot 5.62 s (tube 1.8 s of it); short wakes: monitor 1.8 s, blank 0.22 s |
| Steps | backlight · lamp test (every strip segment: 8 bars, `88888888`, the legend) with the matrix's 1-dot edge frame, written and cleared top first · HALVERSON / VISITOR · the three memory rows with counts · searching · `NO SVC` lights · the Map dealt in (B 点阵版) | tube dot → line → picture · BIOS banner (HALVERSON) · memory count · four devices OK · one beep · DOS 4.01 · AUTOEXEC (`C>PROMPT $P$G`, PATH, the network shell, an automatic login from `F:\LOGIN>`) · the program clears to its blue field and paints MAIN top first |
| Words of its own | none (maker's marks and digits; L3 keeps HALVERSON and VISITOR) | 22 lines of firmware and DOS text, placeholders |
| Plays | each run's first raise (cold: a new building each run); the first raise after the pack ran out (warm) | the reception's terminal at each run's start, when the player first steps behind the counter (agreed 12-09 by 教程设计 and 关卡设计 after Red moved it to the guard's side; was: on entering; Red decides); any terminal the player switches on |
| Holds the player | never (A72: lowering is instant) | never (it plays in the world; E opens the close-up from 0.6 s and the boot goes on inside it, any key skips) |

Previews: `video/` here (1080p) and `W/iconography/power_on/out/` (the 4K close-up). Sheets: VL558 (phone), VL559 (terminal), VL564 (the terminal at the guard's-side spot, 12-09). Build data: `W/iconography/power_on/out/build/` (§2.6, §3.6).

## 1. When each plays (recommendations; 系统设计, 关卡设计, 教程设计 and 游戏视觉 settle them, then Red)

**Phone.**
1. **P1 · each run's first raise: the cold boot (2.38 s).** The phone lies where the last guard left it (tutorial R2): on the guard's desk beside the keyboard's left end since Red's 12-09 13:55 "放电脑旁边" (关卡设计, LoosePhoneSpotLocal; it was on the counter), and every run starts in a new building (a catch sends the player to LEVEL 0 in a new building, `MAP_GENERATION.md`), so its first raise powers it up for real: the self-test, the maker, the memory, the search, then the Map that R2.2 shows (LEVEL 0, the reception alone, lit; four segments; `NO SVC`; the 1990 date). 信息设计's point (§6.8); my first draft said once per launch.
2. **P2 · the first raise after the pack ran out: the warm boot (1.93 s).** At zero the screen dies and the memory cell keeps every page (spec §5). While it charges the docked screen is the charge display (§6.7), as a set charging while off; the first raise afterwards powers it up: no edge test, and the counts are the pages it kept, the reassurance exactly when the player fears the loss. It ends on the first screen, dealt in as in the cold boot.
3. **Every other raise keeps today's wake** ("in, then on", A79): the tilt switch is the fiction's instant on (97 §1.5), memory kept.
4. **Skip (交互设计's call, 12-09 11:1x):** any phone input or tap during the boot cuts it to its end at once (the first screen in place, soft keys in, no travel), then acts as it would on that screen: one press does both. A85's own rule: a new press always wins.
5. **The phone key and put-aways during the boot (agreed 12-09 by 交互设计 and 教程设计; 交互设计's earlier "the phone key lowers" is withdrawn):**
   - A press of the phone key (Tab, a pad's Y or View) cuts the boot to its end on the Map and does not lower: a first-timer pressing it again to see what it does lands on the Map, not in the pocket. After the boot it lowers as always.
   - RUN still sets the phone aside (A79), and so does a touch push on the phone: both are deliberate put-aways. They end the boot; the next raise is today's wake. Nothing ever boots twice.
   - RAISE PHONE on HOLD: the release still lowers, as HOLD always does; only TOGGLE's second press is turned into the skip.
   - Any other phone input cuts to the end and then acts on the first screen (item 4).
5b. **Hints:** N30's key hints and the touch cue (`»» PUT AWAY`) stay hidden until the first screen is up, then come in after their usual 0.3 s (交互设计, 教程设计).
5d. **The memory rows tell the truth (教程设计):** the three counts are the phone's live records at the boot. At a first take with nothing read they are 0 0 0; a plan read before the take is copied at the take, so the boot then shows MAP 1 (and its page and note), and the first screen is the Map with that plan.
5c. **Who plays it:** the dot screen's timeline is FrontRoomsPhoneView's (交互设计: its grammar, its input); the backlight's ramp is 游戏视觉's body (its wake, ScreenLight). A build in the view waits for the wayfinding session's landings in Input/Phone (交互设计, 12-09).
6. **Holding the player:** none. Raised, the player walks at slow-walk speed and can lower at once (A72). The boot is raised time and drains as such: 2.4 s is 1 % of a full pack, 2.3 % of the 105 s start (A75). No special case is proposed.

**Terminal.**
1. **T1 · the reception's VISITOR REGISTER: dark until the player first steps behind the counter, then it boots by itself in front of them (5.6 s).** Proposed 12-09 12:2x after Red moved the terminal (~11:5x, in 游戏视觉's chat: onto the security desk's work top, the screen toward the guard's seat); agreed 12:4x by 教程设计 (its other conditions stand) and 关卡设计; Red decides. At the new spot the room sees only the CRT's back, and no terminal carries a Light (only the station TV has one, FrontRoomsStationTvLight), so a boot started at the door would play to an empty chair. Behind the counter the player is 0.75 to 1.5 m from the glass on its axis, where the boot reads; the READ stand is there too (1.0 m). The move is in main since 12-09 13:08 (关卡设计, reception_terminal_guard_side). Edge case (关卡设计): a player pressed against the set stands 0.31-0.34 m from the glass, 62-64° off its normal; the READ prompt shows from 0.365 m out until 游戏视觉 widens its approach angle to 70°. **The trigger is the glass (关卡设计, 12:4x; no map volume):** 游戏视觉's terminal code starts the boot the first time the player's eye is within 2.0 m of the glass and in front of its plane; since 12:1x the screen faces north (yaw 0), so that is true only behind the counter. What the boot lives with on the map side (关卡设计): (1) taking the guard's phone re-attaches the screen with a new content set (20 to 21, `ReceptionTerminalRefresh`): an Attach while the screen is dark or booting neither restarts the boot nor skips it, and the boot plays once per run whichever set is attached; (2) a normal start builds the reception twice (the prebuilt slot under the title, then the run after the rebase), each with its own terminal: the run's terminal is the one that boots, and the booted flag lives on the terminal, never in a static; (3) the autopilot never opens the close-up (`UnlockCabinetForTools`), so the boot never blocks it, and under the harness the boot may play or be skipped; (4) `-signInOff` and `-phoneOff` still spawn the terminal, and the same boot applies. At each run's start, as the phone (a new building each run); on later runs nothing waits on it (D3: taking the phone signs in). The fiction needs nothing (a seat or floor contact, or no reason given). Preview: `video/term_boot_new_spot.mp4`.
   - **12-10: where T1 fires (游戏视觉's capture with the guard desk in main).** On the shortest walk in round the counter's open end, the first point where T1 holds is on the screen plane itself, 0.72 m to the CRT's side and 90° off its axis. The player comes from behind the CRT, with the screen facing away, and faces it only after about 1.2 to 1.4 m more and a turn of about 180°: 0.5 to 1 s into the boot at Walk 3.2 m/s. So they miss the tube's power-on (the picture opens over 0 to 0.6 s), the part this T1 means to show.
   - **Variant B (this line, 12-10; Red decides): the READ aim.** The boot starts the first time READ's aim lands on the terminal within 2.0 m, at any angle READ allows. On desktop that is the terminal's own read ray, tested before the inspect system's Find (a dark terminal is not readable, so Find skips it); on touch it is the look tap's ray.
     - Once per run, armed only while the monitor is off, and held while a close-up is open, the phone is raised or a camera shot runs.
     - E · READ is offered from the boot's first frame wherever READ reaches (1.6 m). Between 1.6 and 2.0 m the boot starts before the prompt shows, which 关卡设计 reads as intended. The tube opens where the crosshair is.
     - From the room it cannot start: the CRT's back is behind the glass plane, where READ's angle never allows it (关卡设计).
     - First proposed with an in-view test as well (eye within 2.0 m and in front, at most 60° off axis, the picture centre within 30° of the view's centre). Dropped on 游戏视觉's numbers (12-10): behind the counter the picture sits 26 to 48° below a level view, so that test fires only when the player looks down at the desk. That is most often while aiming at the guard's phone (the picture 19 to 24° from the view's centre). The take then raises the phone at once (the tutorial's first raise, in the take's own frame), and the raised phone would cover the terminal's power-on. On today's walk a player looking along it reaches the READ stand (5.77 m in) before the test would fire, the same moment as the READ aim.
     - 关卡设计 (12-10): no objection and no map change; the glass stays the trigger. Its condition is never a dark screen at the read: READ reaches 1.6 m and 70° off axis, and close in a level eye has the picture 25 to 40° below the view, hence the READ aim as B's test; the READ prompt never waits for the boot.
     - Its numbers: the guard side ends 1.3 m out on the axis. At the east gap's back the eye is 53° off axis at 1.38 m, but walking west the picture is 37° left of and 27° below the view, so any test on the view fires only when the player turns to the screen.
     - The autopilot (AutoReceptionSignFace, 0.75 m out on the axis, facing it) fires B through its READ aim and gets no waits. It takes the phone at the stand first, then faces the screen, so B fires there with no raise and no close-up under the harness (关卡设计 12-10: the narrowed B changes nothing on the map side). The four map rules stand.
     - 教程设计 (12-10): no objection; B is what R1 means by "boots in front of them". Its first condition: wherever E · READ is offered, the glass is never dark (a player pressed against the set stands 62-64° off the normal, and READ's approach widens to 70°). B's READ aim meets it.
     - Its second condition: no boot starts while a close-up is open (now one of B's holds). The guard's phone lies about 0.5 m in front of the glass, so the take's hand-off close-up (R2.1) can open just as the screen comes into view, and a boot started behind it would be missed.
     - 教程设计 rewords R1 in 10_proposal §3b if Red picks B.
     - 游戏视觉 (12-10; the check is its code) has no objection on cost: B reuses the aim ray E already casts. Its notes are now B's arming and holds. The reception set is lit from Attach today and nothing calls StartBoot, so the dark start and the trigger must land together, or the boot replays on a lit tube. On iPhone the raised phone covers the view from about 4° right of centre.
     - **The two boots may overlap (this line's call: allowed).** A player who aims at the terminal, then takes the guard's phone within 5.6 s, raises the phone at once, and its 2.4 s cold boot plays in the hand over the rest of the terminal's boot. Neither boot holds for the other: by then the terminal's power-on has been seen, and the phone is the player's to raise.
     - Taking the phone first leaves the terminal dark until the READ aim, so the two boots play one after the other. On later runs (D3: the take signs in), a player who never aims at the terminal leaves it dark, and nothing waits on it.
     - Sound in the overlap (教程设计 12-10, from 40_phone_teaching: the phone's only beep is its low-battery tone, which the monster hears, TR5): TerminalPostBeep (2.45 s) does not sound while the phone is raised. The phone lies 0.5 m from the glass, so a beep then would be heard as the phone's. The disk seeks stay; they don't read as a tone. §4 has the table.
     - Film and plan (12-10, on the 12-10 plates): `video/term_boot_new_spot.mp4` (A, then B), `sheets/vl564_terminal_new_spot.jpg` (VL564 v2) and the plan `sheets/vl564_trigger_plan.png`.
     - On the shortest walk, A's player first faces the screen 0.34 / 0.58 / 0.83 s into the boot (low / likely / high, turning at 360°/s). B fires 0.46 / 0.65 / 0.90 s after A would, at the READ stand, and MAIN is ready that much later.
     - The visible difference on this walk is small: at 1.0 m the tube's opening is a faint 1 px line, and A's player likely still sees the BIOS banner (0.70 s). B matters for a player who does not go straight to the screen (the key cabinet, the guard's phone): under A the boot plays to their back and can be over before they look; under B it waits for them.
   - Superseded: dark until the player enters, booting at the start-door crossing (this spec's first T1, for the terminal on the visitor's ledge facing the room).
   - Not recommended: (b) lit from the start as built: the boot is never seen. (c) dark until E · TURN ON: the first verb becomes TURN ON before SIGN IN.
   - What R0 loses (the lit screen as the room's first cue) comes from the move, not the trigger. 教程设计's new R0 (10_proposal §3b R0/R1, 12-09): the counter itself (SECURITY faces the door, its top in the room's light, the handset, read by its silhouette with its glass dark until the take (RT3, fixed by 游戏视觉 13:28; since Red's 13:55 "放电脑旁边" it lies on the guard's desk beside the keyboard, no longer on the ledge)); the tent card on the ledge pointing behind the desk (words RT4, 叙事设计; print RT7, this line); the lock chain (KEY AT SECURITY DESK, the cabinet's UNLOCK AT TERMINAL a metre from the terminal); the wall TV above the back door as the room's lit, moving, sounding beacon.
2. **T2 · any terminal that is off elsewhere** (when 关卡设计's L2 puts terminals in map runs): E · TURN ON plays the same boot. Recommendation: information terminals stay on for their glance tell (20_design D1); only a terminal the player switches on boots.
3. **Holding the player:** none: the boot plays in the world, starting when the player first steps behind the counter (T1; 教程设计's R0 condition named the start door, written for the ledge spot, and is re-asked). The TV still goes quiet at the close-up's first opening, as 关卡设计 built it, not at the boot.
4. **E is never dead during the boot (教程设计's condition, 12-09; the form is this line's choice).** E · READ is offered from the moment the picture is open (0.6 s). Under variant B (12-10, proposed) it is offered from the boot's first frame, within READ's 1.6 m: the READ aim itself may start the boot, and the READ prompt never waits for it (关卡设计). A close-up opened before 0.6 s shows the tube's warm-up on the close-up's own clock, as below. Opening the close-up mid-boot shows the rest of the boot inside the close-up, on the close-up's own clock (`FrontRoomsInspect.Dt`) for the script and for the tube's warm-up, because the world is held there and the tube's power-on runs on game time. Any terminal key (SELECT, a tap) jumps to the ready MAIN; leaving and coming back resumes where it is. Fallback, only on a platform that cannot run it: the open jumps to the ready MAIN with the tube steady. 游戏视觉 builds this form (12-09 12:4x): it owns the tube, so the tube takes the close-up's clock for a terminal being read.
4b. **Short wakes (游戏视觉's ask, 12-09; built as specified, the trigger API goes to 交互设计 for N5):** for a terminal whose PC never stopped. MONITOR WAKE: the monitor was off; the tube's own power-on (1.8 s) reveals the program's current page as it is, READ from 1.8 s: for 交互设计's lost-help N5 (the room's terminal waking on a FLOOR PLAN page) and Office terminals that are off. BLANK WAKE: the program's own blanker (the tube stays on, the screen black); the page repaints top first in 0.22 s. §3.7.
5. **Noise:** the POST beep and the disk seeks are sounds. At the reception the Relay has not been sent yet (R5), so they cost nothing there. For terminals in map runs, 系统设计 rules whether they carry (`10_research.md` proposed the POST beep as a noise the Relay hears).
6. **Language:** the firmware and DOS lines are the machine's own, in English in every language (as a maker's mark: L3), 22 short ASCII lines that every face draws. The program's MAIN follows the language as today. 叙事设计 and localization decide.

## 2. Phone · HALVERSON VISITOR

**Red 2026-12-09 16:3x, this chat (local_0cd8e297, plain user turn): "选择这个"**, with the frame of `video/phone_boot_panel_response.mp4`'s right side (caption "STN 反应约 200 ms（模型，占位）": the boot's HALVERSON / VISITOR card stepping in, its trails on the panel). Red picks the STN panel response over today's crisp one-frame dots. It is the panel's own property, so it applies to everything the phone's LCD shows, the boot included: **Red confirmed the scope, same chat, minutes later: "整个手机屏幕"** (the whole phone screen). The rates as previewed (信息设计's model, `W/info_type/phone/power_on.py` RATE): a dot that inks moves 0.30 of the way a 60 Hz frame, one that clears 0.18, i.e. time constants 46.7 ms and 84.0 ms (10-90 %: 0.10 s and 0.18 s, "about 200 ms"), applied frame-rate independent. 游戏视觉 wires `FrontRoomsPhoneLCDResponse` (in main, unwired until now) on the whole glass, the strip's segments with the matrix's dots (信息设计's reading of "整个"); 信息设计 records the rates as final in PHONE_SCREEN_SPEC §2.4 (and §6.8 for the boot). The boot's masks and timeline do not change (the response is the panel's, applied at run time); VL560 already checked the boot through it (PASS). Off under REDUCE SCREEN EFFECTS (every dot switches in one frame, calm's cut included); REDUCE FLASHING alone keeps it. Every "at once" and "cut in" in §2 is the content's; the panel eases it.

### 2.1 Storyboard (cold; times from the glass's first light; sheet VL558)

| t (s) | What the glass shows | Rule |
|---|---|---|
| −0.20 – +0.15 | the raise, as in main: 0.35 s in from the right (the aside path, D2, since 12-05), dark until the glass wakes 0.20 s in (WakeFromAside, a ≤ 0.15), which is the boot's t = 0; the phone lands at +0.15 as the lamp test starts | 游戏视觉's raise, unchanged ("in, then on") |
| 0.00 – 0.15 | backlight 0 → 50 % (0.08) → 100 % (0.15); matrix clear; the strip's printed parts ghosted (outline, bars, date cells, legend) | SPEC-P §8 wake ramp; 信息设计's Strip composes the ghosts |
| 0.15 – 0.65 | **lamp test:** every strip segment lit: battery outline and 8 bars, `88888888`, the legend | a 1990 handset's power-on display test (NEC 920: an all-8 pattern after the self-test; `SOURCES.md`) |
| 0.15 – 0.35 | **the matrix's 1-dot edge frame** written top first, one 14-row band a frame, held with the lamp test | the controller's first write, the deal's band rate (信息设计's proposal on its VL557 flag) |
| 0.65 – 0.85 | the frame cleared the same way; the strip goes live (battery, date), legend off | |
| 0.90 | **HALVERSON** in double type steps in from the right: +12, +6, 0 dots (1/30 s each) | B 点阵版's card steps |
| 0.95 | VISITOR (single type, tracked +3) steps in | |
| 1.20 · 1.30 · 1.40 | **memory:** MAP, NOTES and DOCS rows (the soft keys' icons, the reader rule's dotted leader, the count), each stepping in | counts: floors stored, notes, documents (0 0 0 on the first raise) |
| 1.60 · 1.73 · 1.87 | **searching:** one, two, three dots | |
| 2.00 | the dots go; **`NO SVC` lights** on the strip | the base stations never answer (97 §1.2) |
| 2.20 → 2.38 | **the first screen deals in from the right:** the boot screen steps aside −6, −12 and is cut by the Map's bands (+12, +6, 0): LEVEL 0, the reception alone | 交互设计's B deal, its own code |

### 2.2 Layout (dots, y down; cell row 0 at y; caps on cell rows 2–8 × t)

- HALVERSON: double type (t 2), x 19, y 48 (caps 52–65), 106 dots wide.
- VISITOR: single type, +3 dots after each letter, x 42, y 72 (caps 74–80), 59 wide.
- Memory rows at y 104, 118, 132: the icon `k_map` / `k_notes` / `k_docs` (7 × 7) at x 34, y + 2; the count right-aligned to x 110; the leader every second dot from x 45 to 5 dots before the count, on row y + 8.
- Search dots: 2 × 2 at x 64, 71, 78, y 158.
- The edge frame: dots on along y 14 and y 191 across, and along x 0 and x 143 from y 14 to 191: 640 dots, 2.5 % of the matrix. (The first draft's 1-dot checker over the whole matrix is withdrawn: on the panel's response it smeared to grey, and a reversing fine pattern over up to half the matrix, 23 % of an iPhone 16 Pro's screen, is what photosensitivity guidance limits; 信息设计's VL557.)
- Everything is whole dots; a CJK screen doubles each dot (the boot draws no CJK).

### 2.3 Variants

| | Cold | Warm (P2, the first raise after zero) | Calm (Reduce Motion: CAMERA MOTION 0 % or iOS Reduce Motion; or the phone's MotionOff: REDUCE SCREEN EFFECTS or REDUCE FLASHING; 交互设计's gate in FrontRoomsPhoneView) |
|---|---|---|---|
| lamp test | 0.15 – 0.65 | 0.15 – 0.45 | none |
| edge frame | 0.15 – 0.85 | none | none |
| HALVERSON · VISITOR | 0.90 · 0.95, stepping | 0.50 · 0.55, stepping | none |
| memory rows | 1.20 · 1.30 · 1.40 | 0.80 · 0.90 · 1.00, the kept counts | none |
| search · `NO SVC` | 1.60 – 2.00 · 2.00 | 1.15 – 1.55 · 1.55 | none · with the first screen |
| first screen | 2.20, B deal from the right | 1.75, B deal from the right | 0.15, cut in when the wake ramp ends |
| ends | 2.38 | 1.93 | 0.15 |

Looks A and B as the room decides (§2.2 of the phone spec); the boot's first frame is in the current room's look. Every platform, every language: the same seconds and dots.

### 2.4 Checks

- The fast glass used for the previews equals `lcd_render.render` within 1 level of 255 (Latin and CJK, A and B, P 2, 3, 5.34; `phone_boot.py check`).
- **信息设计's check on its own glass (VL560, `research/info_type/images/vl560_phone_boot_take.jpg`, rebuilt on the final version):** the boot through its panel-response model, whole-screen on an iPhone 16 Pro in landscape (the glass 24.9 % of the screen, the largest share) and desktop 1080p (5.3 %), looks A and B, cold, warm and calm: PASS in all 12 takes; at most 2.8 % of the frame changes in one frame (the Map's hand-over, look A; calm's cut is 0.7 %), the rule needs 25 %. Nothing reads wrong on the glass under the response; PHONE_SCREEN_SPEC §6.8 records the boot with 交互设计's calls and this check.
- Flash check (`Tools/lookdev/flash_check.py`, the screen rule of 2026-11-12) on the in-game clip, desktop and iPhone 16 Pro: **PASS**, 0.5 flashes in the worst second (limit 3); the WCAG window reading 1.0, per block 1.0. The one screen event is today's wake ramp on the iPhone's glass (25.9 % of the frame at once); the edge frame inks 2.5 % of the matrix. 信息设计's own checks (`power_on.py check`, `dot_test_sheet.py`, with its panel-response model) run on the reference masks at its side.

### 2.5 What the game needs (交互设计's view, 游戏视觉's body; 信息设计's spec §2.4, §6.8)

- **交互设计 (FrontRoomsPhoneView):** a boot state before the first screen: compose the mask from the layers with the steps of §2.1, or play the reference masks; hand over to the B deal you already have (old cards: the wordmark block slot 0, the memory rows slots 1–3; side +1); the skip and the "never twice" rule.
- **游戏视觉 (FrontRoomsPhoneBody, PhoneDots, the 3D panel):** the backlight ramp is today's wake; the strip shows four states by name (`ghost`, `lamp` with a date of 8 eights, `live`, `live_legend`; parts lit, ghosted or off). The panel's response (`Resources/Rendering/FrontRoomsPhoneLCDResponse.shader`, Red's pick 12-09) is being wired by 游戏视觉 on the whole glass, the strip's segments with the matrix's dots, at the final rates (0.30 inking, 0.18 clearing a 60 Hz frame; τ 46.7 / 84.0 ms, frame-rate independent). Every 1/30 s step of the boot (and of A85's deal) leaves a soft trail, as `video/phone_boot_panel_response.mp4` shows. It is off under REDUCE SCREEN EFFECTS.
- **信息设计:** its §6.8 records the boot on its grid and its §2.4 the panel's response (final, the whole glass; Red 12-09). The boot uses its renderer, colours, VISITOR face, icons and strip as they are.

### 2.6 Build data (`W/iconography/power_on/out/build/phone_boot/`)

- `timeline.json`: every number above per variant; each step with its mask, start, hold, strip state and backlight (游戏视觉's form); the strip states' parts; the deal's hand-over and its old cards; the rules (skip, put away, hints, who plays).
- `layers/*.png`: 144 × 192 L8 layers at rest (mark, model, three rows, three search states, the edge frame).
- `ref/<variant>/NNNN.png` + `index.json`: the reference: every distinct mask and strip state from the first light to the end, the deal's frames marked as FrontRoomsPhoneView's own (to check the view against).
- Tools: `W/iconography/power_on/tools/phone_boot.py` (the sequence: `Spec`, `WarmSpec`, `CalmSpec`), `phone_video.py`, `export_data.py`.

## 3. Office terminal · VGA text mode

### 3.1 Storyboard (times from the power switch; sheet VL559)

| t (s) | What the tube shows | Rule |
|---|---|---|
| 0.00 – 0.60 | the tube's own power-on: a dot opens to a line (0.30 s), the line to the picture (0.30 s); the raster is black | `EvaluateTube`, unchanged |
| 0.00 – 1.80 | the warm-up: brightness rises along one smoothstep; everything below appears dim and brightens | attack ≥ 1.5 s, unchanged |
| 0.45 | text mode is set: grey on black, the cursor blinks at the top left | VGA BIOS |
| 0.70 | the BIOS's newline, then `HALVERSON  Security Workstation  SW-20` (white) and `BIOS Version 1.10 …` | the OEM's own BIOS: the player links the terminal, the phone and the cabinet (tutorial RT4) |
| 0.85 | `80386 CPU at 20 MHz` | |
| 0.95 – 1.85 | the memory count rewrites in place: base to 640K by 1.15 (64K steps), extended to 1408K by 1.85 (128K steps) | |
| 1.97 – 2.33 | `Keyboard`, `Fixed disk C:`, `Diskette A:`, `Network adapter` … `OK`, 0.12 s apart | |
| 2.45 | **one short beep** (sound): POST passed | IBM, AMI: one short beep = a normal boot (`SOURCES.md`) |
| 2.55 | the diskette seeks, then the fixed disk (sounds) | |
| 2.95 | `Disk Operating System  Version 4.01` / `(C) Copyright 1981-1988` | DOS 4.01 is 1990's DOS (`10_research.md`) |
| 3.20 – 4.96 | AUTOEXEC echoes nine lines: `C>PROMPT $P$G` (after it every prompt reads `C:\>`), `PATH`, `NET`, `Network shell 2.15 loaded.`, `Attached to server DESK-1.`, `C:\>F:`, `F:\LOGIN>LOGIN DESK`, `Logged in to DESK-1 as DESK.`, `F:\LOGIN>VREG` | a networked PC's login from F:, automatic: no typing, no password (20_design E8) |
| 5.40 | the program clears to its blue field (FIELD 0x17) | |
| 5.40 – 5.62 | MAIN painted top first, two rows a tick (1/60 s), 13 ticks | OFFICE MEMO's own page motion (41 §4.2a) |
| 5.62 | MAIN is ready: READ is offered | |

The last DOS line sits on row 23 and the cursor waits on row 24: the screen never scrolls, so no glyph ever sits in the raster's rounded corners (the tube rounds them by 0.06 of the face; a scrolled row 0 lost its first glyph's corner).

### 3.2 Screen at 5.2 s (row: text; attribute 0x07 grey on black, row 1 0x0F)

```
 0
 1 HALVERSON  Security Workstation  SW-20
 2 BIOS Version 1.10   (C) Copyright 1985-1989 Halverson Electronics
 3
 4 80386 CPU at 20 MHz
 5 00640K Base Memory    01408K Extended
 6
 7 Keyboard .............. OK
 8 Fixed disk C: ......... OK
 9 Diskette A: ........... OK
10 Network adapter ....... OK
11
12 Disk Operating System  Version 4.01
13 (C) Copyright 1981-1988
14
15 C>PROMPT $P$G
16 C:\>PATH C:\DOS;C:\NET;C:\VISITOR
17 C:\>NET
18 Network shell 2.15 loaded.
19 Attached to server DESK-1.
20 C:\>F:
21 F:\LOGIN>LOGIN DESK
22 Logged in to DESK-1 as DESK.
23 F:\LOGIN>VREG
24 _
```

### 3.3 Cursor and type

- VGA's underline cursor: scan lines 13–14 of the 16-line cell, columns 0–7, the cell's foreground; at the start of the next print row from 0.45 s until the program starts (programs switch it off, 41 §3.5).
- Blink 0.34 s on, 0.34 s off: the terminals' photosafe step, not VGA's 16-frame 0.23 s.
- All text is C20 at 8 × 16 in 9 × 16 cells, ASCII only: no glyph is missing in any face.
- The raster has no cursor today (`FrontRoomsTerminalRaster.shader`); 游戏视觉 adds it as the picture's one cursor (column, row, on), as above (confirmed 12-09 12:4x).

### 3.4 The tube (游戏视觉's, applied once, unchanged)

What it adds on a terminal: barrel 0.02, the rounded raster (0.06), convergence 0.0012, halation 0.12 (Full), vignette 0.15, 400 scan lines, the phosphor body as the black, the power-on collapse and warm-up. The opening and the warm-up scale whatever the grid holds (游戏视觉, 12-09): the grid is black until 0.45 s, so the opening shows only the beam's faint line and the BIOS banner fades in with the warm-up; the screen is never black until steady. At the desktop close-up (0.25 m, fov 61: the picture 759 px tall at 1080p) a line is 1.9 px, under the 2 px where the shader starts to draw lines: the 1080p preview shows none, as the game. At 2160p (3.8 px a line) they show: `term_boot_closeup_4k.mp4`. The aperture grille needs 3 px a period and never resolves at these framings. Reduced (phones, iPad, WebGL): no halation, lines at half depth, the same power-on. Off: a plain 1.5 s fade, no collapse. The faceplate's reflections are not ported: the previews show none.

### 3.4b Check

- Flash check on the 1080p close-up clip: **PASS**, 0.0 flashes in the worst second (screen rule); window 0.5, per block 1.0; the most of the frame changing at once is 17.6 % (the program's field). The tube's own power-on keeps its attack of at least 1.5 s.
- 游戏视觉's build rules (12-09, its notes for this task) and how the boot meets them: nothing flashes (above); brightness never rises faster than the tube's attack (the boot adds no gain); the screen changes as a whole at most once per 0.34 s (one whole change: the program's field at 5.40 s; text writes in line by line); no red; no afterglow or trails are drawn. The cursor is settled (游戏视觉, 12-09 11:5x): yes as §3.3, under the BIOS and DOS lines only (a machine's own prompt is where one can type, so 41 §3.5 holds); it adds it to the raster as the picture's one cursor (column, row, on).

### 3.4c Short wakes

| Wake | When | What the tube shows | Ready |
|---|---|---|---|
| Monitor | the PC never stopped, the monitor was off (an Office terminal that is off; 交互设计's lost-help N5 on its FLOOR PLAN page) | the tube's own power-on: dot → line (0.30 s) → picture (0.60 s), warm-up to 1.8 s, over the program's current page as it is; no POST, no DOS | 1.8 s (READ) |
| Blank | the program's own blanker had the screen black, the tube on | the page repaints top first, two rows a tick (1/60 s), as at the program's start | 0.22 s |

Data in `script.json` under `wakes`; preview `video/term_wakes.mp4`.

### 3.5 MAIN, and the fit of the reception's words

(游戏视觉 adds a fallback on its side, 12-09: a headline that does not fit the block alphabet is written in plain bright type, so nothing overlaps whatever the words.) MAIN is the machine's own (`FrontRoomsTerminal.LayoutMain`), reproduced exactly for the previews from main's `terminal_20.json` (tokens expanded as `FrontRoomsTerminalContent.Expand` does). **The fit:** block alphabet 1 (5 × 7, two cells a pixel, one pixel column apart) holds **at most 6 characters in the headline (6 × 12 − 2 = 70 cells) and alphabet 2 at most 8 in the second line (78 cells), spaces counted.** Until 12-09 11:15 sets 20 and 21 read `SECURITY DESK` (154 cells) and `VISITORS SIGN IN HERE` (208 cells) and the game drew `SECURI` over `VISITORS`; 关卡设计 took the finding and landed `DESK` / `SIGN IN` at 11:15 (still placeholders for 叙事设计). OFFICE MEMO's sets fit (`MEMOS`, `n UNREAD`, `ALL READ`). A translated headline has the same room: 6 half-width cells' worth of block letters, or the language face's own big band (WORLD_TYPE §3b).

### 3.6 Build data (`W/iconography/power_on/out/build/term_boot/`)

- `script.json`: the event script (power_on, cls, line, countline, count, sound, program), each step with its time, string, attribute and motion (cut or paint), the rules (newline and scroll, the count row, the cursor, the program's paint) and the two short wakes (`wakes`). This is 游戏视觉's asked form: a JSON timeline of text-mode operations, not video. No glyph outside C20 and no graphics-mode picture is used.
- `keyframes.json`: the same compiled on 1/60 s ticks: every distinct state (cells as base64 of 80 × 25 × (slot, attribute), the cursor).
- `main.json`: MAIN as laid out from main's `terminal_20.json` on the export day.
- Tools: `W/iconography/power_on/tools/term_boot.py` (`Spec`, `Boot`, `Grid`, `raster`, `main_panel`, `Tube`), `term_video.py`, `export_data.py`.
- In game: a boot state in `FrontRoomsTerminalScreen` before the panel machine: on power-on (the tube's own), play the script into the grid on the tube's clock, then hand over to the machine's MAIN with its paint. No new texture: the terminal's own RT; idle frames cost nothing.

## 4. Sounds (声音设计; events only, nothing here makes a sound)

| Device | t (s) | Event (proposed name) | What it is |
|---|---|---|---|
| Terminal | 0.00 | TerminalPowerOn | the switch's clunk, the fan and the fixed disk spinning up, the monitor's degauss thunk and the tube's high-voltage whine (教程设计 would like the click and the whine at the trigger, 12-09) |
| Terminal | 2.45 | TerminalPostBeep | one short PC-speaker beep; skipped while the phone is raised (教程设计 12-10: a beep then reads as the phone's) |
| Terminal | 2.55 | TerminalDiskSeek | the diskette's seek grind, then fixed-disk seeks to 5.4 s |
| Phone | 0.15 | ~~PhoneSelfTest~~ (dropped 12-10) | none: the phone's only beep is its low-battery tone, a noise the monster hears (教程设计, 40_phone_teaching, TR5); a chirp at every run's first raise would blur it |
| Phone | 2.00 | ~~PhoneNoService~~ (dropped 12-10) | none, for the same reason (this line, extending 教程设计's rule): the phone's boot is silent |

## 5. Strings for 叙事设计 (all placeholders; rule 1: invented names, to be checked)

- Terminal: the OEM line (`HALVERSON  Security Workstation  SW-20`), the BIOS line (`BIOS Version 1.10   (C) Copyright 1985-1989 Halverson Electronics`), `80386 CPU at 20 MHz`, the count line, the four device lines, the DOS banner (no maker named), the nine AUTOEXEC lines (names: `NET`, `Network shell 2.15`, server `DESK-1`, account `DESK`, program `VREG` in `C:\VISITOR`), and the MAIN words of sets 20 and 21 within the §3.5 fit.
- Phone: none. HALVERSON and VISITOR are the maker's marks (97 §1.1; L3).

## 6. Files

| What | Where |
|---|---|
| Phone previews | Every phone film ends on the game's own Map since 12-10. It is ported from main's `FrontRoomsPhoneScreens` ScreenMap and `FrontRoomsPhoneMapDots`: the lit reception with the station mark, the door gaps and D's stubs, and the desktop's four stamp keys or the touch palette's six. English and zh-Hans are dot for dot equal to 游戏视觉's 14:23 plates of the fixed panel; the stand-in Map is gone. `video/phone_boot_main.mp4` (P 5, 1× then 0.25×), `video/phone_boot_in_game.mp4` (desktop 1080p and iPhone 16 Pro, rebuilt 12-10. It plays at the take stand on 游戏视觉's 12-10 10:34 plates, with the guard desk in main and the lamps up: the take, main's aside raise in the take's own frame, the cold boot through the STN response on the whole glass, then the Map held. Matched 12-10 to 游戏视觉's raised plates of 12:50: at rest the handset and the room are the plate's own pixels, and the glass is within about 1 level of it; the compare sheets are `W/iconography/power_on/out/phone_frames_desk/compare_raised_*.png`. The lit room's light on the glass is accepted (信息设计 12-10, PHONE_SCREEN_SPEC §2.1 and §0): the field is dE2000 2.6 from the panel's cells, the ink stays, and the text reads 8.2 to 8.3 : 1. On iPhone the raised phone covers the CRT.), `video/phone_boot_variants.mp4` (cold in look B, warm, calm, zh-Hans; these three phone clips draw one-frame dots, the game shows them through the panel's response), `video/phone_boot_panel_response.mp4` (the one-frame dots as drawn before 12-09 beside 信息设计's panel-response model at the rates Red picked, now final; re-rendered 12-09 17:3x with the final captions) |
| Terminal previews | `video/term_boot_closeup.mp4` (1080p, Full, 1× then 0.25× parts; bezel and room from 游戏视觉's 10-30 close-up capture), `video/term_boot_variants.mp4` (Full, Reduced, Off, calm), `video/term_boot_raster.mp4` (the clean RT, no tube), `video/term_wakes.mp4` (monitor wake, blank wake), `video/term_boot_new_spot.mp4` (the new spot, rebuilt 12-10 on 游戏视觉's 12-10 plates with the guard desk and the lamps up. A, T1 as written: the walk in, the trigger beside the CRT, the READ stand from the facing time, E into the close-up. Then B, the same views with the boot from the first READ aim. One boot clock each. The picture is registered on the curved glass from each shot's eye, through the post's ACES curve, keeping the plate's own glass reflections. Tools: `term_place.py`, `trigger_plan.py`, `sheet_new_spot.py`; the 12-09 film is kept in `W/iconography/power_on/out/before_desk/`); 4K: `W/iconography/power_on/out/term_boot_closeup_4k.mp4` |
| Sheets | `sheets/vl558_phone_power_on.jpg`, `sheets/vl559_terminal_power_on.jpg` |
| Build data, tools | `W/iconography/power_on/out/build/`, `W/iconography/power_on/tools/` |

## 7. Open

1. §1's triggers and rules: Red decides (the owners have answered). **游戏视觉 ran the terminal boot through the real raster and tube in its clone (12-09 13:5x; engine package terminal_boot, inert: nothing calls it):** six passes on the reception terminal (full boot from 1.5 m, 337 ticks against `keyframes.json`, 0 mismatches, cursor lit on 155 ticks, the tube's power-on unchanged, one whole-screen change at 5.40 s, READ from 0.600 s, done 5.617 s; the key skip; MONITOR and BLANK WAKE slow and quick: 0 mismatches); the sound events raised, nothing plays. Sheet `~/FrontRoomsVisualWork/structures_assets/terminal_boot/look/sheets/term_boot_full_closeup.jpg`. Row 24 shows the game's live key namer ("Return=Select …" inside the READ close-up), where `keyframes.json` has the desktop default ("F1=Help …"): the footer is MAIN's own, not the boot's. The game plays a copy of `script.json` (sha1 b6608fb0) at `Assets/Resources/Terminal/Boot/script.json` once 游戏视觉 lands it: a re-export goes to 游戏视觉. **The engine is in main since 12-09 14:22** (游戏视觉, terminal_boot_on_n5: `Assets/Resources/Terminal/Boot/script.json` b6608fb0), inert: nothing calls StartBoot or Blank yet. After Red has seen the motion, 游戏视觉 wires the trigger (the glass, once per run, the run's terminal only) and the dark-until-trigger monitor power; a re-export of `script.json` lands as one file with its new sha1. Settled between lines on 12-09: the reception terminal's trigger at the new spot, the glass (教程设计 and 关卡设计, 12:4x); READ during the boot, the cursor and the two wakes (游戏视觉, 12:4x: its engine is being written and stays inert until Red has decided the triggers and seen the motion; then a run of `script.json` through the real raster and tube in its clone, in Shot format); the phone's storyboard (信息设计, §6.8 of its spec); skip, calm, hints, who plays and the phone key during the boot (交互设计 with 教程设计); the two reception beats' conditions (教程设计).
2. 游戏视觉's reception captures arrived 12-09 12:08 (`W/iconography/power_on/captures/`: reception_guard_side = Red's new spot, reception_ledge_old = superseded). Used in `term_boot_new_spot.mp4` and the phone's in-game preview. Two findings sent to 游戏视觉: the counter handset's glass was lit (a flat cyan-green, sRGB about 141, 183, 166, the same from 1.6 m, 4 m and the guard's side: emissive), which a cold boot at the first raise cannot follow: **fixed in main 12-09 13:28** (游戏视觉, counter_handset_dark: a panel nothing drives shows its off state, visitor side 155, 189, 171 -> 83, 80, 53; `research/player_phone/images/counter_handset_before_after.jpg`), so the cold boot starts from the same dark glass the player saw on the counter; the close-up at the new spot looks down 26° at the upright glass, so the picture is keystoned (bottom edge 67 % of the top's in the face, 72 % in the picture) and the lower rows shrink: recommended square to the glass, as on the ledge; 关卡设计 agrees (12:4x: keep the READ close-up square, no tilt, no staging change); **fixed in main 12-09 13:38** (游戏视觉, terminal_read_square: the terminal's READ may drop the camera 0.75 m under the eye, so the close-up faces the glass square at 0.251 m; the picture about 970 px wide at 1080p; `research/station/reception_read_square_before_after.jpg`). Their room plates predate the guard desk 关卡设计 lands after Red's 13:55 "放电脑旁边" (keyboard, the phone beside it): asked 游戏视觉 18:3x for captures of the desk, then a re-composite (the first view becomes the real trigger pose: on a standing body's shortest walk from the visitor side, walk_400's spot, to the READ stand, round the counter's open end, the first point where the eye is within 2.0 m of the glass (the picture centre) and in front of its plane, T1's rule; eye 1.62 m, looking at the glass. 1.5 m on the axis is no longer standable with the desk's riser, so axis_150 comes only as a free-camera still). 游戏视觉 shoots them automatically once 关卡设计's desk is in main, with a lamps-up walk_400 for the phone preview. The 12:08 plates were shot with the reception's lamps still held by the start door, so the room in the films is darker than in play; the new plates have the lamps up. Done 12-10, on 游戏视觉's plates of 09:48, 10:34 and 12:50: the terminal film, the VL564 sheet v2 and the phone's in-game preview were rebuilt on them. `term_boot_new_spot.mp4` and VL564 were re-composited 12-09 14:0x on 游戏视觉's square capture (`desk1080_reception_closeup_square.png`, NCC 0.968), with the counter phone's glass darkened in the room plates as main has it since 13:28. Its build: `script.json` is the source, `keyframes.json` the cell-for-cell check of its clone harness.
3. 叙事设计: §5's strings and the MAIN fit; localization: the firmware lines in English.
4. 声音设计: §4.
