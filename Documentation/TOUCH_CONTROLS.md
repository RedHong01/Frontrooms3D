# Touch controls · iOS + Android

> **DONE, 2026-10-08 18:1x (interaction-design chat): Red's run redesign is in main and verified.** Push the stick past the ring to run; three gaits (slow / walk / run) that the Relay hears (§2, §2.1).
> - Verified: touch playtest run 19, 72 / 72 (§11); desktop autopilot seed 2554 with the new hooks, PASS with 0 errors and the same start timings (§11, run C); Mac and iOS compile.
> - Figma: TC16 RUN PAST THE RING, the five stick states, TC08, TC14, the flow board (S03 SLOW, S05 RUN, renumbered S01–S16); verification VL218.
> - It is ready for a mobile build when Red asks. (A "DONE" line written here at 17:21 by the Codex build session came before the code existed; it is replaced by this one.)
>
> 已完成（18:1x）：「推出圆盘即奔跑 + 慢走/正常/奔跑三档步态（Relay 能听到）」已进入 main 并通过验证：触控 playtest 72/72，桌面 autopilot 2554 PASS，Mac/iOS 编译通过。可按 Red 的要求出包。

Status: **revised and verified in the running game, 2026-10-07** (interaction-design chat). Codex's first pass (2026-10-04) is replaced; what was wrong with it is in §8. Everything below is built in `Assets/Scripts/Input/` and checked by a headless touch playtest on the real game and map (§11). Not yet run on a device, and no mobile build exists (builds only when Red asks). The build-side plan stays in [MOBILE_BUILD_PLAN.md](MOBILE_BUILD_PLAN.md).

- Figma: file `0tCbAiVUlrPId3RWd9LRif`, page 2099:76, section **FRONTROOMS · TOUCH CONTROLS · iOS + ANDROID** (`2528:5403`) at x 33937, y 2000.
  - Slides TC01–TC16 (1920×1080, P1 deck system); TC14 MOTION and TC15 FROST added 2026-10-07 from the playtest frames; TC16 RUN PAST THE RING (`2907:6556`, at section x 4200, y 6720) added 2026-10-08.
- Figma flow board: section **FRONTROOMS · TOUCH FLOWS · EVERY SCREEN · iOS + ANDROID** (`2889:6157`) at x 86017, y 2000 (2026-10-08).
  - S01–S16 cover every phone screen, as live instances of the TS masters with the state switched; S14 and S15 are edited copies. S03 SLOW was added 2026-10-08 and the later screens renumbered (WALK S04, RUN S05 … CAUGHT S16).
  - Lanes: START, USE, MENUS, END. Arrows carry the gesture.
  - Under each screen, its WAY BACK. iOS has no system Back, so every screen below the title has one on screen.
  - `TK · Touch kit masters · 1x pt` (2528:5495): the touch components.
  - `TS · Screen masters · 1x pt` (2530:5061): every screen as a component, 1 Figma px = 1 pt (iOS) / 1 dp (Android).
- Research: `Documentation/research/touch/01_shipped_games.md` (how shipped iOS/Android games map first-person verbs) and `02_guidelines_patterns_unity.md` (Apple HIG / WWDC, Android, ergonomics, accessibility, Unity facts). Media is URL-only until Red approves downloads; slides TC02–TC04 hold `media:<key>` slots.

## 1. Rules this design keeps

1. **Desktop does not change.** Mobile is a separate track, like WebGL ([WEBGL_BUILD.md](WEBGL_BUILD.md); Red's rule, 2026-10-02). One switch decides it: `FrontRoomsHandheld.Active` is true in iOS and Android players. In the Editor it is true only with FrontRooms 3D › Mobile › Touch preview (off by default) or inside the touch playtest. It is never true in batch mode or an autopilot run. It replaced `Application.isMobilePlatform`, which is also true for **WebGL on a phone** and would have pulled the WebGL track into the touch path. Editor Play Mode and Mac/Win/WebGL keep reading the same keys and mouse.
2. **Same design language.** Every touch element is built from parts the desktop HUD kit already has (UI MOCKUP 2256:8 · UI02):
   - the 4 px yellow rule `#F4DF3B` marks what matters;
   - the keycap outline (2 px paper `#F4F1E8`) becomes the USE button and the pause button;
   - the hold ring (paper @30 % track + 3.5 px yellow arc) becomes the stick's run line (paper dashes, yellow once you run) and USE's hold progress;
   - the yellow key chip (`Overlay / Key chip`) becomes the tappable chip; a pressed USE fills yellow the same way;
   - faces stay Bayon (labels), IBM Plex Mono (meta), Source Serif 4 (zone, hint).
3. **World first.** The HUD keeps to the top band and around the dot. Controls are ghosts until touched; USE exists only while the dot is on something.
4. **Thumbs don't scale, grip does.** Control sizes are set in pt/dp, not HUD units: phone primary hit areas ≈ 15 mm (Xbox Accessibility Guidelines 107; USE hit 88 pt = 14.6 mm), iPad controls start at 1.4× (XAG: 24 mm on tablets). Type and HUD follow the ramp in §4.

## 2. Input mapping

| Desktop | Verb | Touch |
|---|---|---|
| WASD | Move | Left thumb, floating stick: it centres where the thumb lands (left half, below the top band). |
| Mouse | Look | Right thumb drags anywhere that isn't a button. |
| Ctrl (hold; Shift until 2026-10-30) | Sprint | **Push past the ring** (Red, 2026-10-08; it replaced the socket latch). The thumb's distance from the stick's centre picks one of three gaits (§2.1). It runs once the thumb crosses the **run line**, 24 pt past the ring (84 pt from the centre), only within ±70° of straight ahead: one rigid haptic click, the line and thumb turn yellow, RUN shows. Back inside the ring (or a pull back, or lifting) walks again; between the ring and the line the gait holds, so a thumb resting near the edge never flickers. Alien: Isolation's sprint fired at the stick's edge itself and broke stealth (research 01 §3); ours needs a deliberate push past it, and the quiet gait is the inner circle. Optional RUN button (setting). Ahead only on every platform (Red, 2026-10-30: "奔跑时目前可以只能向前奔跑"): a desktop or pad run starts within ±70° of ahead and stops when the move turns sideways or back (`RunAhead`, Game.cs). |
| Shift (hold) | Slow walk | **The stick's inner circle** (§2.1). The desktop got its slow gait on 2026-10-30 (Red: "在电脑版慢走的逻辑是按下shift触发"), at the same 1.44 m/s and as unheard. |
| E | Door / key | **USE** button, shown only while the dot is on something; its label is the verb, keyed on the map's `AimKind` (OPEN / SHUT / TAKE / LOCKED / BROKEN / BREAK or TAP; 2026-10-22, H4). **A broken door** (the Relay broke it; it stays open for the run) shows **BROKEN** (C11, Red 2026-10-22): a press, or a tap on the leaf, is the won't-shut try (`UseResult.Broken`: no door verb, no noise, the map's 0.55 s guard); USE swings once and one soft knock is felt (§7, §10). **Keys on purpose (C14 on phones):** once 关卡设计's `KeyPickupNeedsE` line lands (with A12), USE says TAKE with the dot on a key, and a tap on the key, or within 22 pt of it (the 44 pt finger target), takes it; until then phones keep walk-over keys. **Tapping the door itself also works** (Apple HIG: tap objects instead of a selection button): a touch < ~200 ms that moves < ~3 mm on the look side, raycast from the tap point within reach. It takes the same road as E, the game's `UseDoor`: a shot that takes USE swallows the tap, and with the zone's key a locked door turns its key and starts the unlock shot (关卡设计, 2026-10-08). No auto-open: shutting a door on the Relay is a choice. |
| Hold E | Break glass | Hold USE; the ring fills **outside** the thumb (r 46 pt) and the bar under the dot. TAP mode (existing setting) = repeated taps on USE. |
| Walk into frame | Climb | Unchanged (stick into the broken frame). |
| S | Cancel a shot | Pull the stick back (same meaning as S). |
| Esc | Pause | Pause button top-left (since A91, 2026-12-06; top-right before) opens the settings sheet: the sheet is the pause (Red, 2026-10-24: "手机页直接进设置", no PAUSED card). Android Back steps back one screen everywhere (the sheet → play; caught → a new run once TRY AGAIN is live; at the title, the root, it leaves the app); Android back (target API 36 no longer delivers `onBackPressed`/`KEYCODE_BACK`: register a predictive-back `OnBackInvokedCallback`, test how Unity surfaces it); app losing focus (already `OnApplicationFocus`). |
| O | Settings | The sheet opens with the pause (no SETTINGS chip any more); rows are tappable. Way back is RESUME: the RESUME chip (the old BACK, top-right of the card, drawn above it), a tap on the frost outside the card, or Android Back; each resumes the run. |
| R | Restart | TRY AGAIN chip on the caught screen; RESTART on the pause screen asks to confirm (XAG 115: no one-tap destructive actions). |
| — | Quit to title | QUIT TO TITLE (Red's request, built by Codex; wording and treatment by 平面视觉, 2026-10-08) returns to the authored title corridor after a fresh scene reset. From 2026-10-24 it sat under END RUN's question (END THIS RUN? CANCEL · RESTART, QUIT TO TITLE under them). **Since 2026-10-30 END RUN (beside RESUME) goes back to the title at once**, with no question, on every platform (Red: "在回退标题前不用确认一下", answering open question 10; desktop: R or END RUN on the page). The caught card's TRY AGAIN is still the retry. The question's chips and their layout tests are kept in the touch layer, unused. |
| Space / Return | Start | Tap anywhere on the title. Under the logo, TAP TO START (Bayon 17 paper with the keyline, no chip, centred at master y 306) and the two legend rows (§2.2) fade in 3 s into the title, and on a cold start never before 1 s after the loads are in (§3.2); they fade out with the title when play begins (touch only). In a player a tap before the loads are in does nothing; in the Editor a title tap then starts the run early (`StartBeforeReady`). |
| H, T (settings shortcuts) | — | Not needed: rows are tappable. |

### 2.1 Three gaits and what the Relay hears (Red, 2026-10-08)

Red: "跑步-声音最大，正常行进-中等声音，慢慢走-几乎没有声音" (run loudest, walk medium, slow almost silent), and it changes how the Relay tracks you. Figma TC16 "RUN PAST THE RING" (`2907:6556`).

| Gait | Thumb (from the centre) | Speed | The Relay hears (tier 1, walking path) | Footsteps (声音设计) |
|---|---|---|---|---|
| Slow | 7–36 pt (inside the slow ring) | 1.44 m/s (0.45 × walk) | nothing; it can still see you | the walk step at −15 dB |
| Walk | 36 pt out to the run line | 3.2 m/s, the desktop walk | each step: `relay.Noise` radius 9 → 12.6 m; a shut door (+9 m) all but hides it | as before |
| Run | past the run line, ahead ±70° | 5.5 m/s for 5 s of stamina, the desktop sprint | each step: the sprint noise, radius 26 → 36.4 m | the run step |

- One speed per gait, not analog: the stick sends move 0.45 or 1.0 toward the thumb. The slow/walk edge moves ±2 pt (hysteresis).
- Winded: the line refuses the thumb (drawn back to the ring) until breath is back; a thumb still past the line then runs again, with its click. With the phone up, where any RUN press puts the phone away (A79: the line takes a fresh crossing and the RUN button stays), a winded crossing, or a winded RUN tap in BUTTON mode, is still that press for its frame alone: the phone goes away with no run, no click and no RUN word, and the player walks until breath allows a run (系统设计's ruling 2026-12-05c, since 2026-12-05 06:13). A thumb resting past the line is no press; the line re-arms as a run would end (inside the ring, a pull-back, a lift, or breath back).
- Game side (`FrontRooms3DGame.Mobile.cs`): `FrontRooms3DGame.PlayerGait` (`FrontRoomsGait { Still, Slow, Walk, Run }`, set every frame next to `PlayerSprinting`; the sound chat reads it); `WalkStepNoise()` makes the walk noise once per step. In Editor builds it goes through `AutopilotNoise(AutoCauseOther, …)` so a baseline can name the hunt (关卡设计调研). The walk radius is a const in Mobile.cs, owned by this chat (关卡设计 agreed, 2026-10-08).
- **Taught on the stick (X2, §2.2):** the label slot says SLOW · UNHEARD after 0.25 s of slow, until the player has crept for 1.5 s with the Relay out.
- **Every platform since 2026-10-30** (Red: "电脑版要加慢走，目前整个游戏的系统需要三端保持一致", answering open question 9; "按住 Ctrl 奔跑"). One rule in `FrontRooms3DGame.cs`: the player's move is sized to its gait on every input (`GaitMove`: SLOW held, i.e. Shift, or a stick tilt under 0.5 is the slow gait at 0.45, anything else the full walk), the run starts only ahead (`RunAhead`) and never from a small tilt, and `GaitOf` reads the size the same way everywhere. So the desktop walk is now heard (radius 9 m per step), as a phone's, and Shift is its quiet walk. The editor bots' steer is not sized. Follow-ups sent 2026-10-30: 关卡设计调研 (Relay baselines: desktop walking is now heard), 系统设计 (v2's "walking is quiet / walk gain 0" and the desktop legend), the store line (the Mac description's "It cannot hear you walk").

A finger that starts on USE may keep dragging to look (so the dot can stay on a pane while holding). A finger that starts in the look zone never presses USE (presses register on touch-down only).

### 2.2 Hints on the controls (X2, 2026-10-22)

The phone no longer explains itself on a card. The rules are in `INTERACTION_DESIGN.md` (X2 on phones); the spec is `~/FrontRoomsInteractionWork/x2/X2_PHONE_HINTS_SPEC.md` v3.3 (Figma board `3564:7362`, signed by 平面视觉).

- **No calm-hint card** (M1, landed jointly with 关卡设计): the phone hint strings and `CurrentCalmHint` are gone; an empty hint hides the context card.
- **One legend, title and pause**, IBM Plex Mono 11 caps (iPad 12), glyphs 22 pt centred on the caps, gaps 6 / 26 pt: row A `[move] MOVE  [drag] DRAG · LOOK  [slow] SLOW · UNHEARD  [run] PAST THE RING · RUN` (`[button] RUN BUTTON` in BUTTON mode), row B `[use] USE · DOOR  [hold] HOLD USE · BREAK GLASS`. Ink on the pause frost; paper with the keyline on the title.
- **The stick's label slot**, one word at a time: WINDED > the running RUN (yellow, STICK mode) > the RUN preview (paper, STICK mode, thumb ahead between the ring and the line) > SLOW · UNHEARD (after 0.25 s of slow; leaves 0.20 s after). Bayon 17 with the keyline, no chip. Placement is decided at touch-down: above the thumb if the swept word clears the edges, insets, the HUD's top band and captions, pause and the RUN button; else hung under the ring; else hidden for that touch.
- **They retire:** SLOW · UNHEARD after 1.5 s of counted creep (moving ≥ 0.5 m/s in Slow, in play, not winded) once the Relay has been released this run; the preview after the first real crossing or 4 s shown. PlayerPrefs `FrontRooms.Touch.Taught.Slow` / `.Run`, saved at the next pause or menu or when the app pauses. STICK HINTS (§6) brings them back.

### 2.3 EXAMINE close-ups by touch (contract T1–T5, 2026-10-22)

The rules are in `INTERACTION_DESIGN.md` (EXAMINE on phones); the contract is `research/inspect/contracts/touch_inspect.md`.

- **Opening:** tap the target (a plan, a screen, a sign), or aim at it and press USE, which then says **READ** (C14 / G10), **EXAMINE** on an object, **WATCH** on the playing station TV (A44, Red 2026-10-30: "改成 WATCH TV"; by the target's kit, never its words), or **PEEK** on a door's glass within 1.0 m of a shut leaf (`InspectKind.Peek`, C36; beyond that the leaf is OPEN). `CloseUpUseKind` picks the verb. The open is felt: one light tick (Gameplay 0.45).
- **In a close-up** (`MenuState.Inspect`): USE is **BACK**, moved to the lower right (`L.InspectBackCenter`: 28 pt × Scale right of USE and 44 pt × Scale above the safe bottom, kept inside the safe area by its hit radius (`KeepInsideSafe`), then clear of cameras and rounded corners (`ClearCircle`); (768, 337) from the top-left on the phone, Ø88 hit inside the safe area; on the iPad (×1.4) the disc sits 11 pt off the glass). The stick, pause and RUN button ease out (0.12 s); there is no frost.
- **Square on (Red 2026-10-30: "close up 是能够正视当前对象的"):** a close-up ends straight in front of its target from every approach, on every device, and the camera rises to the target's height (up to 0.85 m over the eye). It turns off the normal only when the straight path is blocked. The station TV keeps its traditional angle (Red 2026-10-30: "如果是这个电视，我希望能够保持之前的旧传统角度"): looked up at from where you stand, 25° at most to the side, the camera 0.10 m over the eye.
- **Leaving:** BACK, the left-zone pull-back (the hidden stick's S) or Android Back.
- **Close-ups that run live (A43, Red 2026-10-30: "所有暂停的逻辑只存在于，玩家操作任何需要仔细阅读的情况下"):** `FrontRoomsInspect.CurrentPauses` is false for a look target, a key, the station TV, a one-line sign and the door peek. The controls are the same, with three differences:
  - **No TEXT.** TEXT means reading, so it comes only with a pause.
  - **Backing away is one move.** Leaving for play keeps the left finger on the stick (`CloseUpRunsLive`, `ClearTouchStateButStick`), so the pull-back that leaves walks on backwards, and the thumb is already on the stick when a threat ends the close-up. On the desktop a held S does the same (`backLatch` stays off). A reading close-up keeps the C25 latch and starts clean.
  - **No pause button in any close-up, on any platform:** BACK or Esc leaves, then the pause. Losing focus or switching apps still pauses from a close-up, and the resume returns into it.
- **Terminals (TT1′, `research/computer_ui/41_c19_period_interaction.md` §5.4):** the picture is the input surface (`FrontRoomsInspectTerminal.PictureViewportRect`, `Role.TerminalPicture`). Its hit runs on below the picture, by 3 % of its height, for the soft keys. Everything resolves on touch-up:
  - **A tap** (≤ 8 pt, ≤ 0.22 s) goes to the 80 × 25 grid: a tap on an item moves the bar, a tap on the lit item opens it, and a quick double tap is simply those two taps.
  - **A swipe** (≥ 40 pt in ≤ 0.35 s, starting in body rows 4–23) pages on its main axis: up or left is next, down or right is previous. A drag from the top or bottom edge stays the system's, and a press on a soft key never reads as a swipe.
  - **Anything between does nothing.**
  - Outside the picture the left zone stays the hidden stick (its pull-back leaves) and the right zone still looks. BACK leaves from any panel. Android Back is CANCEL: one step back, and it leaves from MAIN. A touch on the picture takes the controls back from a pad or a keyboard. Phones have no TEXT here (Red 2026-10-30); iPads keep it.
  - Rows are 15.3 pt and items 30.6 pt, fixed by the raster: a written exception to the 44 pt rule, with its conditions in `briefs/visual.md` (2026-10-30 13:22). Scripted taps prove the mapping only; the human mis-tap rate needs a phone playtest item.
- **Look and zoom:** the right zone drags to look; a two-finger pinch zooms continuously (160 pt × Scale of spread per zoom step).
- **One more tap, the content alone (Red 2026-10-30: "如果再点一次，用户可以直接看到full bleed的只有显示内容的版本，而不是带有四周环境"):** a tap anywhere but BACK and TEXT, on either side of the screen, opens the full view of a flat close-up: square on, the content at 95 % of the screen side that limits it, the room behind plain dark bands (`FrontRoomsInspect.ToggleFullView`, `FrontRoomsInspectFullView`). It shows the sheet without its frame (`InspectDef.content`) and the TV's picture without the room, and nothing else: BACK and TEXT step aside. One more tap, or Android Back, returns to the close-up, where BACK leaves; E, S, Esc and the pull-back leave from either. A tap before 0.25 s of the close-up does not count, so the tap that opened it (or a double tap on the target) never also opens it. Terminals are not included: their picture takes its own taps. The right mouse button and RT do the same on a desktop and a pad, and so does a left click on a desktop.
- **Desktop (same input, T3):** the mouse wheel gives ±1 zoom step per gesture (re-armed after 0.2 s of real time without scrolling) and the right button toggles. The C7 line (`ZoomInputWired = true` in `Awake`, `Tick(…, input.Zoom, input.ZoomToggleDown)`) is in `FrontRooms3DGame.cs` since 2026-10-24 (landed by 交互设计 while 关卡设计 is stopped), so the close-up offers its zoom step and these inputs zoom on the desktop and on touch.
- **TEXT and the transcript panel (T6/T7, 平面视觉 G9/G10 in `research/desktop_ui/EXAMINE_TEXT_G9_G10.md`):** a close-up whose target has a transcript (`FrontRoomsInspectCatalog.Transcript`) shows a **TEXT** chip over the panel's right end, where pause was when G10 was signed (`L.TextChipCenterBase`: (778, 28) from the top-left on the phone, hit 44; pause is hidden in a close-up). Like the HUD it gives way to a rounded corner (16 pt) or a cutout (12 pt), down and in, eased (`L.TextChipCenter`, `ClearCornerBlock`). Off it is the paper word with the HUD keyline and no fill; on it is a paper chip with the word in ink. A tap turns `FrontRoomsInspect.ShowTranscript` on or off for that close-up only (leaving the close-up undoes the chip's toggle).
- **The panel** (`L.TranscriptPanel`): the right 36 % of the safe area, from 64 pt under the top (and at least 12 pt under the TEXT chip) to 13 pt above BACK's hit circle (phone x 542–812, y 64–280 from the top); a reading surface (#0E0E0D at 97 %); 16 pt padding; region heads (lines starting U+0002, 游戏视觉's format) in IBM Plex Mono 11/14 caps, and a region whose first line repeats its head word for word shows the head only (平面视觉 2026-10-24: IN CASE OF ALARM once; `LEGEND: …` stays, it only starts with the word); lines in Source Serif 4 17/20 (iPad 12/15 and 19/22: the ramp's meta and caption rows, §4); 12 pt between regions and 4 pt between lines; each text sits on its line box as on the board (Unity's first line is raised by half its natural-minus-pitch); glow lines (U+0001) in phosphor ink #D6DEBD with a 2 pt rule at the left, shown only below the ink gate (own light < 0.15). A drag that starts on the panel scrolls it; a drag elsewhere looks; a 12 pt fade where the text is cut, no scroll bar.
- **Open with 游戏视觉:** the close-up frames its object only when it opens, so turning the panel on mid-close-up does not yet move the object into the left 64 % (asked: a reframe when `ShowTranscript` changes); the region heads arrive with 游戏视觉's transcript follow-up (until then the panel shows the lines without heads).

### 2.4 A pad or a keyboard on a phone or an iPad (Red, 2026-10-29)

Red: "然后我希望在手机/ipad上都可以用手柄/键盘游玩，如果玩家用手机玩的话虚拟摇杆就不会显示。" The rules are in `INTERACTION_DESIGN.md` (Pads and keyboards on phones and iPads).

- **The switch** (`FrontRoomsTouchControls.Mode`: Touch, Gamepad, Keyboard; `FrontRoomsTouchControls.CurrentMode` for other HUD parts): a pad's stick, trigger or button, or a key, switches to pad or keyboard play, and the stick, USE, RUN and pause fade out (the controls group, 0.12 s). Any touch brings them back, except a drag that starts in the look zone while playing or in a close-up: a keyboard's move with a finger's look works on an iPad.
- **The input** (`FrontRoomsInput`): the pad and keyboard frame is merged into the touch frame (the larger move, both looks, either button). The pad's look runs at LOOK SPEED and honours INVERT LOOK.

| Action | Pad (Xbox / MFi · PlayStation) | Keyboard |
|---|---|---|
| Move (the tilt is the gait: under 0.5 the slow, unheard walk at 1.44 m/s; since 2026-10-30) | left stick | W A S D or the arrows |
| Slow walk | (the small tilt) | hold Shift (since 2026-10-30) |
| Look | right stick, 160 °/s across and 110 °/s up and down at full tilt, squared | a finger drag (no mouse on iOS) |
| Run (ahead only, ±70°) | hold LB or L3 · L1 or L3 | hold Ctrl (Shift until 2026-10-30) |
| Use (hold: break glass) | A · CROSS | E |
| Pause = the settings sheet | MENU · OPTIONS | Esc |
| Leave a close-up | B · CIRCLE (A too) | E, S or Esc |
| TEXT in a close-up | Y · TRIANGLE | T |
| Zoom in a close-up | RT · R2 toggles, d-pad up and down step | the pinch |
| Start on the title | A or MENU | Space or Enter |

- **Menus:** the sheet's rows take the focus as a touch does (the yellow rule and the yellow label). The d-pad, the left stick, the arrows or W/S move it, repeating after 0.35 s and then every 0.12 s. Left and right change a row, A, Enter or Space activates it (on a picture row Space shows it full screen instead, and so does A unless the row is a switch, as on the desktop; Enter never does), and LB/RB or Q/E/Tab change tab. Up past the first row reaches RESUME and END RUN (a focused chip is yellow with its word in ink); A on END RUN goes back to the title at once (2026-10-30). B resumes, and so does Esc, which is the game's own pause key. The caught card's TRY AGAIN takes A after its 0.6 s. Since 2026-10-31, as on the desktop sheet: X (or Backspace) puts the focused row back to its default, and Y opens a picture row's preview (any GRAPHICS row and, since 2026-12-04, the phone rows) and brings the sheet back; in the preview Esc, MENU and O bring the sheet back too, never the run. The press that hands the sheet from touch to the pad or the keyboard only shows the focus: X and Y act from the next press.
- **Words** (`DisplayPrompt`): with a pad the prompt names its button: A · OPEN DOOR (CROSS on PlayStation, since the HUD's Bayon has no ✕), B · BACK, RT · CLOSER, RIGHT STICK · TURN. With a keyboard the prompt keeps E. The title says PRESS A TO START or PRESS SPACE TO START. With either, the USE glyph before the prompt and the close-up's TEXT chip are hidden.
- **Platforms:** Unity's Input System has pads on iOS (MFi, Xbox, PS4 on iOS 13 and later) and on Android, and keyboards on Android. It has no iOS keyboard, so `Plugins/iOS/FrontRoomsHardwareKeyboard.mm` reads GameController's GCKeyboard (iOS 14 and later) for the keys the game uses. `Input/FrontRoomsHardwareKeyboard.cs` feeds them to an Input System Keyboard before every update.
- **Not yet:**
  - On a device: a real pad, and the iPad keyboard bridge. It only compiles here (clang arm64), so Red needs to try it.
  - A mouse on an iPad (pointer lock).
  - The KEYBOARD & MOUSE and CONTROLLER map pages on a phone or an iPad (wave 2, `INTERACTION_DESIGN.md` § CONTROLLER map): a compact layout for the touch card, page rows on CONTROLS while a pad or a keyboard is in use, a capture the touch layer's merged frame does not leak, and the iOS keyboard bridge's missing keys (Delete, F-keys, punctuation) or a map that leaves them out.
- **Done since:** the key HUD's own prompt line names the pad's button (游戏视觉, 2026-10-29 21:20, KeyHud 459d2e74). The desktop sheet takes a pad as this sheet does (2026-10-31, `INTERACTION_DESIGN.md` § Pads on the desktop sheet). A handheld has no page to rebind its pad yet, so it keeps the defaults; its prompts already name the pad's buttons as bound (`FrontRoomsInput.WithPadNames`), so the wave-2 page needs no prompt work. The input mode starts afresh with every scene (`FrontRoomsTouchControls.Awake` sets `CurrentMode`, 2026-10-31): after TRY AGAIN or END RUN, a run played by touch no longer shows the last run's pad words in the prompt or on the key HUD's line.
- **Verified** (2026-10-29, clone `W/proj_r6unfold`), by the touch playtest's `ExternalInputChecks`:
  - iPhone 205/0;
  - iPad 205/0 after one fix to the test. Its list-scroll check now accepts a list a few points too long that scrolls to its end.

## 3. Layout (phone, iPhone 16/17 Pro landscape, 874×402 pt)

Safe-area insets in landscape: L 62, R 62, B 21, T 0 (verify per model at runtime via `Screen.safeArea`).

| Element | Position (pt) | Size |
|---|---|---|
| Zone block (rule + meta + zone name) | top-left (78, 16). From 10-04 (c1f2d31a) to 10-22 the phone layout anchored it, the key line and the Relay readout to the bottom edge, so all three sat below the screen; 关卡设计 fixed the anchors (Game 5acc5147) and the playtest now checks the label is on screen | rule 3×40 |
| Key held | under the zone block (78, 72) — moved off the bottom-left, which belongs to the left thumb | 150×22 |
| Pause | centre 28 pt from the window's left edge (the bleed; A91, Red 2026-12-06 20:28:21 "可以，A + 方案 1"; the right bleed of Red 2026-10-24 until then), 34 pt under the safe top: (28, 34) from the top-left on the phone, drawn in along a rounded corner (the 16 Pro's 62 pt: (43.5, 46.7)); the same with the phone up or down, it never gives way to the raised phone; moves only for a rounded corner or a camera at the top left (right along its line, 12 pt clear: the Duo outer turned over, x 100.3) (§3.1) | 32 visual / 44 hit |
| Crosshair | centre | Ø12 white |
| Prompt / hold bar / stamina | under the dot (top edges): +13 / +47 / +55.5. The stamina dashes have their own line, centred 58 pt under the dot, always (平面视觉, 2026-10-22; Game b97aae15): at +21 they crossed the prompt whenever you were winded at a door. −48 is the hold bar's line (winded + hold to break glass is the chase escape) and −71 would enter the caption card. On phones the glass hold fades this whole group with the takeover, so the bar never shows beside the dashes; USE's ring carries the hold | bar 100×3, stamina 5 × 20×5 on a 25 pitch (row 120): desktop's 120×4 and 24×6 / 30 at the ×0.85 ramp (平面视觉, 2026-10-22; Game 938b0ee9; the build had ramped only the height) |
| Captions | centred, hanging from a fixed top 66 pt under the dot and growing downward: 5.5 pt under the dashes on every aspect, and two lines still end above a two-line flash (平面视觉, 2026-10-22; Game 938b0ee9). Until then the card sat on bottom 99 (MobileMotionVariations/SAFE_AREA_LAYOUT.md, 10-04) and grew upward, so one line touched the dashes and two covered them | 214 wide, 10 + 20 × lines tall (1–2 lines: 30 / 50) |
| Stick (resting ghost) | centre (150, 290) | base Ø120, slow ring Ø72, run line r 84 (±70° ahead), thumb Ø52 |
| USE | centre (740, 262) | Ø72 visual / Ø88 hit, hold ring r 46 |
| Stick label slot | above the thumb (+33·Scale + 14), or hung under the ring (cap top at origin − 60·Scale − 14), decided at touch-down (§2.2) | Bayon 17 + 1 pt keyline |
| Title lockup | TAP TO START centred at master y 306; legend row A's cap top 16 pt under its baseline, row B a glyph box + 8 pt lower | Plex Mono 11, glyphs 22 |
| Hint card | none on phones since X2 (§2.2): no calm hint. The slot carries only the glass flash line: paper with the keyline, no card (A6, X2 step 2), centred and sitting on the slot's bottom edge 29 pt up (8 above the iPhone's 21 pt safe area), so a second line grows upward; two captions end at least 7 pt above a two-line flash, so the instruction never reads as a third caption line; phones break the glass flash before TO (平面视觉, 2026-10-22) | 410 wide |
| Top band | y 0–64 | read only; the only control is pause |

Android 20:9 (915×412 dp): insets from `WindowInsets`; keep the stick's touch area ≥ 24 dp from the long edges, where the back gesture lives (both edges in landscape), and exclude at most the stick band from system gestures (Android limits exclusion to 200 dp per edge). iPad 11" (1180×820 pt): controls at 1.4× (stick base Ø168, USE Ø101 / hit Ø123), same corner positions; HUD uses the tablet ramp; margins 32–40 pt. iPadOS 26+ windowing and foldables mean the layout must re-flow on every size change.

### 3.1 iPhone Duo: full bleed, and only what meets a camera gives way (Red, 2026-10-24)

Red, on the Duo's outer display: everything stays full bleed; content that would collide with the camera is pushed away, and content that doesn't stays where it is, in every rotation and on the outer display alone. When a rotation or a scroll brings the camera onto something, it moves there with a motion transition. The pause button sits at the bleed (the right one until A91, the left one since 2026-12-06); the pause card is centred on the whole screen; settings is one black frosted sheet whose list runs to the bottom edge.

- **What iOS 27.1 reports (Duo simulator, measured):** outer display 678 × 466 pt @3. At launch its front camera is only a safe-area band along the edge it sits on (B 82 with the camera bottom right, T 82 turned over), with no region and no corner radii. Once iOS settles it moves the band to the side (L 84 turned over) and reports the camera as an occlusion region (37 × 37 pt) inside an 84 × 82 pt keep-out box (a second region), plus the corner radii (59 / 8). The home inset is 34. Inner display 951 × 669 pt @3, safe B 34, corners 55; its FaceTime camera is an occlusion region (58 × 37 pt at the top, landscape) that is active only while the camera runs; the fold is a division region, inactive when flat.
- **The display shape** (`FrontRoomsHandheld.Shape`): cutouts = the occluding elements themselves (of nested regions, the innermost: the camera, not its keep-out box) + the outer camera before iOS reports it (Ø37 pt, centre 47.83 pt from the native top and right edges, mapped per interface orientation); corners = iOS's, or until then the outer display's 8 pt hinge side / 59 pt far side; the **bleed safe area** = iOS's with every band a camera explains given back, on whichever edge iOS put it (the bottom keeps the home inset, 34). Only on the Duo's own displays: other phones keep the insets their signed masters use. Everything lays out on the bleed safe area.
- **Giving way** (`ClearRect` / `ClearCircle`): 12 pt clear of a cutout, 4 pt (controls) or 6 pt (text) inside a rounded corner; the in-play HUD's corner parts keep **16 pt from the curve** (`HudCornerGap`, Red 2026-10-24 on the inner display: the HUD sat on the curves; `research/interaction/duo/rounded_corners`): pause slides along the corner's diagonal (a camera at the top left moves it right along its line, as it moves the zone), and the zone text and threat readout move down and in along the corner (`ClearCornerBlock`: away from the top edge at most to the diagonal inset r − (r − 16)/√2, then sideways only as far as still needed), the key line moving with the zone; on touch the key panel (A93) also gives way sideways to pause's hit, 12 pt clear (A91: 46 pt on a display with no side inset, none on Face ID iPhones; `MobilePauseClearX`). The sheet's RESUME chip (the old BACK), anchored in the top-right corner, keeps the same 16 pt but gives way sideways only, so it stays on the header line with END RUN and the tabs; END RUN moves with it, 12 pt beside it (Red, 2026-10-24 on the Duo: RESUME had moved down and sat lower than END RUN; the outer display in landscape moves both 14 pt in, the inner display upright 10.7 pt). The SETTINGS heading keeps the same 16 pt while it gives way sideways (2026-10-24 08:2x, finishing option 1; it had kept the old 6 pt). Text moves sideways toward the middle; a settings row narrows from the side that meets the camera (its label and value keep their own edges); a round control slides along the corner's diagonal or out the shorter way. What meets nothing does not move.
- **Who gives way:** pause, USE / inspect BACK, RUN, the stick's rest and a floating stick's ring; the settings heading, BACK and every row, where it is scrolled to; the HUD's zone, key, threat readout and flash line, cleared from the text they draw (per frame, so a late corner radius, the inner camera turning on or a longer zone name all count). The stick's word keeps out of cutouts at touch-down.
- **Measured places:** outer, camera bottom right: nothing on the play screen moves (pause stays at the bleed, 8 pt corner); settings rows that reach the camera end 12 pt before it. Turned over: the zone and SETTINGS move right to 12 pt past the camera (the zone also 12.6 pt down for the 59 pt corner); since A91 pause, at the left bleed, steps right along its line to 12 pt past the camera (centre x 100.3), where until then it drew in along the right 59 pt corner. Inner (55 pt corners): the zone text sits 28.9 pt from the left and 27.4 pt from the top (was 26.8 / 16), the pause keycap 25.6 pt from the left (since A91; from the right before) and 28.6 pt from the top (was 16.1 / 21.2), each 16 pt from the curve (VL435).
- **Settings:** the veil turns black at 86 % over the blurred frame; the list runs to the bottom edge with no fade, its last row scrolling to the home inset + 8 pt; the heading keeps 10 pt under the safe top. A tall window shows every row and does not scroll.
- **Field of view:** views squarer than 16:9 keep 16:9's horizontal field (`FrontRoomsHandheld.AspectFov`, through the camera rig): 76° draws 87.6° on the outer display, 88.7° on the inner, 100° (the cap) upright. Wider views and desktop draw it as authored.
- **Unfolding mid-run pauses** (R6, Red 2026-10-29 "全部按推荐"; it replaces the 10-24 PAUSED-card pick, since the pause is now the settings page): when the view moves from the outer display to the inner one while playing, the controls press pause once, on the first frame laid out at the new size, so the settings page opens exactly as the pause button opens it (`FrontRoomsTouchControls.ApplyUnfoldPause`, `FrontRoomsHandheld.DuoDisplay`). A window that fills neither display in between still counts. Folding, the title, a reading close-up and any non-Duo resize never pause. A live close-up (A43) is still mid-run: the press leaves it first, as Esc does, and the next frame's press opens the page. The device check is Red's 3 in-play unfolds on the QA Duo (RED_ACTIONS §10).
- **Logs:** `[HandheldNative]` (UIKit's view, safe area, radii, regions) and `[HandheldLayout]` (what the layout is built from) print one line per fold, rotation or resize.
- **Figma:** `DUO FLOWS` (section `3655:7752`, page 2099:76, under TOUCH FLOWS): every Duo pose and state, with what gave way.

### 3.2 Handheld cold start: the logo first, then the room (Red, 2026-10-24)

Red: no long black screen on opening the app; show the logo at once, the game once its graphics are in, and TAP TO START and the small text only once everything is loaded.

- **The launch screen** (iOS, `Assets/Editor/FrontRoomsLaunchScreen.cs`, a post-build step): black, with the white FRONTROOMS wordmark (`Assets/Editor/iOS/LaunchLogo@2x/@3x.png`, rendered from `Resources/Brand/FrontRoomsLogo_Left.svg`) exactly where the title's vector lockup draws it before the trailing S relay (`ApplyMobileSafeAreaLayout`): centred across, its 965 × 192 box 14 pt above the middle, 540 pt wide or the width less 32 when narrower. It replaces Unity's black 1 × 1 launch image; iOS shows it from the tap. (Red, 07:05: the first version centred it, 14 pt below the game's logo; fixed, measured identical in landscape, VL436.)
- **Duo inner display held upright:** with `requiresFullScreen` on (since 06:34) iOS letterboxes the landscape-only game there, its 951 × 669 window scaled to the width (0.70) between black bars, while it draws the launch screen upright at full size. So the storyboard follows that letterbox in any portrait view: the logo box is 0.56782 × the width (380 pt) and its lift 0.025926 × its width (9.85 pt), exactly the letterboxed game's. Hidden helper views switch it on, since B = max(0, width − height) is 0 only in portrait (Red ~07:11: "现在这个内屏的位置是不对的"; 07:4x). Laid out in UIKit from the compiled storyboard on the Duo simulator: upright 379.67 pt, 9.83 pt above the middle; landscape 540 pt, 14.00 pt. The letterboxed game draws it at 148–489 pt across and 12.7 pt (painted) above the middle, which the storyboard matches.
- **The first frame** is the same picture: the logo on the startup curtain (black, in the logo's UI Toolkit panel). Awake builds only what the title needs; the room draws behind the curtain.
- **The order since 2026-12-05** (Red, 10:29:46 and 10:30:30: the curtain only over the first Level 0 room, no sound under it; 关卡设计's title_steps, 12:27): the curtain covers only the title's first room's drawing (the heap grown, the shaders quiet), then eases out over 0.6 s, the sound coming in on its ease (`FrontRoomsCurtainSilence` holds it silent while the curtain is up). The title then runs while the start level builds behind it: 0.65 s after the lift the map's first-use loads (`FrontRoomsMapWorld.Prewarm`), the start level's plan (`PrebuildRun`) and preloads, its budgeted build and the warm pass's hidden twin; only then is the game ready (`FrontRoomsHandheld.StartupReady`). TAP TO START and the legend come at the later of 3 s into the title and 1 s after ready. In a player a tap before ready does nothing (the game's gate, `TitlePromptReady`); in the Editor a title tap before ready starts the run early (`StartBeforeReady`). Without title-time loading (`-titleLoadingOff`): three frames, the lift, 0.65 s and Prewarm, then ready, with no slot planned. (Until 12-05 the room drew three frames, the curtain lifted, Prewarm ran and then the title started.) The touch playtest checks this order (§11).
- **Only on a handheld's cold start.** A retry (scene reload) and desktop start as before. The log prints each startup step: `READY · … · startup · look + fonts … ms · camera … · materials … · hud … · title room …` and `READY · handheld start · room shown at … s · map prewarm … ms`.
- **Measured (iOS 27.1 Duo simulator):** before, black from 0.3 s to 12.7 s after the tap, the room appearing with the prompts already on. After, the logo from 0.3 s. On the first launch after install (cold shader cache) the app came on screen at 8.7 s and the title started at 10.6 s; on the next launch the room showed at 3.0 s and the title at 4.5 s (Awake: materials 525 ms, title room 448 ms; map prewarm 914 ms after the reveal) (VL434).

### 3.3 Run logs off an iPhone or iPad (Red, 2026-12-09: "要，开放日志")

- **What:** every run writes `events-<date>-<time>.csv` (floors, keys, the Relay, the wall arrows, the lost watch's stages) to the app's Documents folder; it is saved at each floor change, when the player is caught, when the app goes to the background and at a quit. iOS builds share that folder (`Assets/Editor/FrontRoomsIOSFileSharing.cs`, a post-build step: `UIFileSharingEnabled`, `LSSupportsOpeningDocumentsInPlace`).
- **Copy them after a playtest:** on the device, Files › On My iPad (or On My iPhone) › FRONTROOMSSS, select the CSVs, then share or AirDrop them; or connect the device to the Mac, select it in Finder's sidebar, open the Files tab and drag the FRONTROOMSSS folder out. Send the app to the background first (Home), so the last run is saved.
- **Older logs:** an update keeps the app's folder, so the logs an earlier build wrote (the 12-06 playtest on build 23 included) show up once a build with this step is installed over it. Do not delete the app before that.
- Every iOS build carries it (TestFlight and the store are one binary); players can see the folder too. Desktop logs stay in `~/Library/Application Support/<company>/<product>/`.

## 4. Type ramp (handheld) — reviewed by 平面视觉, 2026-10-03

Rule: up to 24 px, keep the desktop's **angular** size at each device's viewing distance — phone ×0.85 (≈30 cm; 1 pt ≈ 0.166 mm on an iPhone 16 Pro, measured ×0.83), iPad ×0.95 (≈40 cm; 1 pt ≈ 0.193 mm, ×0.96) against a 24" 1080p monitor at 60 cm (1 px = 0.277 mm). Larger type is compressed so the zone name never covers a 402 pt-tall screen. Figma text styles `Touch/Phone/*`, `Touch/Tablet/*`.

| Role | Face | Desktop px | Phone pt | iPad pt |
|---|---|---|---|---|
| Meta | IBM Plex Mono | 13/16 | 11/14 | 12/15 |
| Label / prompt | Bayon (upper) | 20/20 | 17/17 | 19/19 |
| Caption (subtitles) | Source Serif 4 | 20/23 | 17/20 | 19/22 |
| Context / hint | Source Serif 4 | 24/26 | 20/22 | 23/25 |
| Zone name | Source Serif 4 | 50/42 | 26/26 | 36/32 |
| Screen title | Bayon | 88/80 | 48/44 | 64/58 |
| Key numeral | Courier Prime Bold | 25 | 21 | 23 |

Review rules (平面视觉):
- **Tracking 0** on every role: the HUD is Unity legacy `Text`, which has no letter-spacing. Revisit only if mobile moves to TextMeshPro.
- **11 pt is the floor** (iOS Caption 2 / Android label-small) on every device. Captions are accessibility text: ≥ 17 pt on phones.
- **Zone block lockup**: rule height = meta LH + zone LH (phone 14 + 26 = 40; iPad 15 + 32 = 47).
- **Numerals never in Bayon** in the HUD (it draws 1 as I and 0 as O). Key numbers use Courier Prime Bold at ×1.232 the label size (sized to Bayon's cap height); legacy Text sizes are integers. Settings values with digits use IBM Plex Mono (the HUD's number face) at the label size, phone 17 / iPad 19, so Plex's cap height (0.698 em) matches Bayon's (0.714 em); 15 only for a value alone in its own column (平面视觉).
- Figma previews Source Serif 4 with automatic optical size; Unity draws the variable font's default instance (opsz 20) at every size, so the 26/36 pt zone names preview slightly narrower and higher-contrast than devices. For pixel-true zone names, outline 20 pt text scaled up. Bayon's synthesised bold (threat state) can't be shown in Figma.

Unity mapping: a handheld `CanvasScaler` with 1 UI unit = 1 pt/dp; desktop keeps `ScaleWithScreenSize` 1920×1080. `Screen.dpi / 163` gives ≈ 0.94 pt per unit on current iPhones (≈153 pt/in), so read `UIScreen.nativeScale` through a small plugin (or accept UI ≈ 6 % small); Android uses `dpi / 160`.

Assets: phones are @3x, but `HUD_KeyGlyph` and the crosshair exist only at 1x/2x. Ask 游戏视觉 for @3x or vector sprites before T1.

## 5. Components (TK · Touch kit masters)

- `Touch / Stick` (2530:3828) — State = Idle (ghost) / Slow (slow ring lit) / Walk (slow ring dashed, run line dashed) / Run (thumb past the yellow run line, label RUN) / Winded (muted, label WINDED).
- `Touch / Use` — State = Open / Shut / Take / Locked / Hold / Tap mode / Pressed.
- `Touch / Prompt` — Tap (mini-USE glyph replaces the keycap E) / Hold (ring glyph) / Locked (no glyph, muted).
- `Touch / Pause`, `Touch / Chip` (text property Label), `Touch / Run button` (Off / On / Winded; it was `Touch / Sprint toggle`).
- `HUD·T / Zone`, `HUD·T / Key`, `HUD·T / Hint card`, `HUD·T / Captions` (Size = Phone / Tablet), `HUD·T / Crosshair`, `HUD·T / Stamina`, `HUD·T / Hold bar`.
- Device overlays (iPhone island + home indicator, Android punch-hole + handle, iPad home indicator) and safe-area guides.

## 6. Settings (tabs and a control per row, 2026-10-24)

Rebuilt 2026-10-24 by the settings line (设置菜单与画质预设) on Red's word in that chat ("目前我希望你把这个做到当前的build里"), with Red's notes the same morning: no numbers in segments, a plain horizontal bar instead; on visual settings a preview on the right, a tap leaves the menu to show the game and another tap returns; the outer display as Figma H2 (`3697:8211`); every edge part by the rounded-corner rule. Rows, values and explanations live in `FrontRoomsSettingsMenu` (shared with the desktop); the full row table is in `DISPLAY_SETTINGS.md`.

- **Tabs** beside SETTINGS in the header (Bayon 17, the open one in full paper over a 2 pt rule): GRAPHICS · COMFORT · CONTROLS · ASSIST. The heading and the tabs give way together, sideways, to a camera and keep 16 pt from a rounded corner (§3.1, `HudCornerGap`). Each tab's target is 44 pt tall.
- **Switching group: 4 · 重新发牌** (Red 2026-12-05 12:21:23, "选4redeal"; the touch half landed 15:42, the desktop's by 设置菜单; `settings_motion/final/SPEC.md` §8, `research/interaction/phone/20_design.md` D37): Q, E or Tab, a pad's LB / RB, or a tap on a tab. The new group's rows deal in from the side of the switch (E, Tab, RB or a tab to the right: from the right), each a card from 0.04 s, one slot apart, 2.34 % of the list to home over 0.14 s, seen over 0.10 s; a landing row's divider ticks (+0.30 paper at 0.07 s, falling over 0.16 s). The old rows leave 1.75 % of the list against the key in 0.05 s, never up or down; the focus bar stands at its row's place from the press with a pad or the keys. LANGUAGE's strip and a tablet's column travel with their rows. A press mid-deal acts at once: the old rows drop and the arriving ones turn round from where they are. Reduce Motion: no movement, stagger or tick; the new rows fade in over 0.10 s, the old out over 0.06 s.
- **One list per tab** (`FrontRoomsTouchLayout.SettingsListRect`), scrolling with inertia, full bleed to the bottom edge, its last row clear of the home inset. Rows keep 44 pt; each still narrows from the side that meets a camera or a corner, with the 0.28 s ease. LANGUAGE is as tall as its keychain strip (`FrontRoomsTouchLayout.SettingsRowHeightOf`: 64 pt on a phone, 70 on a tablet, 2026-10-31). Its charms keep 平面视觉's silhouette gaps, about 30–40 pt apart on a phone, so a touch picks by slide and lift: the press follows the finger along the strip, the lift picks the charm under it, a drag up or down scrolls the sheet, and the targets meet with no dead gap (each at least 24 pt wide).
- **Controls** (`FrontRoomsSettingsMenu.Touch` metrics, the kit `3692:7842`): SWITCH (ON/OFF word + a 40 × 22 keyline box; a tap anywhere on the row flips it); SEGMENTS (keyline cells, the chosen one paper with ink text; a tap on a cell sets it; digits in Plex Mono); SLIDER (a 170 pt track with a tick per stop, the default's tick taller, 3 pt fill, a 6 × 22 thumb, the value in Plex Mono; a tap on the track jumps to the nearest stop, a sideways drag moves it, an upward drag scrolls the list); the measured frame-rate meter; RESET (press twice). A changed row shows a dot before its control.
- **Explanation.** A tap on a row's label explains it. Sheets 700 pt wide or more (`SettingsDetailRect`, 38 % of the sheet) show it in a column on the right: the row's name, what it does (Source Serif 17/20) and its default. Narrower sheets (the Duo's outer display) open it under the touched row (Figma H2).
- **The pause** (Red, 2026-10-24: "手机页直接进设置，并且revise当前的设置菜单，把原本暂停页的内容也integrate到设置页里"): the sheet is the pause screen, as on the desktop. The card's top-right corner holds RESUME (the old BACK) and END RUN, both keyline chips on the tabs' line, 12 pt apart so their 6 pt hit margins meet without overlapping; a rounded corner moves both in sideways, never down (§3.1 Giving way). END RUN steps the sheet back for its question: the old card's PAUSED title and run line (level · time · tier) over the light frost, END THIS RUN?, CANCEL · RESTART, and QUIT TO TITLE under them; CANCEL (or Back) brings the sheet back. The old legend is CONTROLS › GESTURES, read only (MOVE STICK, LOOK DRAG, SLOW · UNHEARD INSIDE THE RING, USE · DOOR USE; a tap explains each); its PAST THE RING · RUN and HOLD USE · BREAK GLASS lines are the RUN and BREAK GLASS rows, so they are not repeated.
- **平面视觉's review** (`research/desktop_ui/SETTINGS_KIT_REVIEW_1024.md`, 09:26) is applied: RESUME (the old BACK) is a keyline chip with the word in paper and no fill (yellow means focus only on a settings page); the small Plex labels are at 75 % paper so they hold 4.5 : 1 over the frost (the review's alternative to a 97 % surface, since Red asked for the lighter black frost on 2026-10-24); no design notes in player strings, which go to 叙事设计 for review; percent reads `50%`.
- **Preview** (GRAPHICS): the column's top holds the game camera's live picture at the current settings (one extra camera render a frame, only while it shows). A tap on it, or on an explanation's "TAP HERE TO SEE IT FULL SCREEN" line, sets the sheet aside (`SettingsPeek`): the game full screen, with PREVIEW · TAP ANYWHERE TO RETURN and the measured frame rate at the HUD's corner (16 pt from the curve). A tap anywhere returns. **The phone rows** (2026-12-04, IA §8.3, `TouchPhonePreview`): PHONE TEXT SIZE (Notes), PHONE SCREEN and PHONE MAP ARROW (Map) are picture rows too; REDUCE SCREEN EFFECTS is a plain row everywhere since 设置菜单's Q-a (2026-12-04 21:19). A tablet's column shows the live game with the phone over it for the chosen row (`FrontRoomsPhoneView.Preview`, 0.16 s fade; the focused row with a pad or the keys, the open row with touch); a tap on it, or on the open row's TAP HERE line where there is no column, shows the phone full screen exactly where and as big as the game raises it, the title beside it, no frame rate. A tap anywhere returns, except on a narrow sheet's ROW CARD (iPhone, the Duo outer, where its column holds it; since 2026-12-04 21:14, Red's D-TP1 a): the open row's choices stand beside the phone, a tap on one sets it and the phone redraws at once, a tap off the card returns. With a pad or the keys the card steps, and so does a tablet's phone-row peek, which has no card (iPad, the Duo inner; `PicturesPeekSteps`, since 2026-12-05 07:09, agreed with 设置菜单): ← or ↑ the previous choice, → or ↓ the next, clamped at the ends (a held direction repeats), the phone redrawn at once, with ←→ CHANGE beside BACK in the bar (above it where the column is narrow), as the desktop's peek steps. The peek's own row only: rows change by leaving the peek (A, B, Y, Enter or Space; Esc, O or MENU).

| Tab | Row | Control | Values (default first) |
|---|---|---|---|
| CONTROLS · LOOK | LOOK SPEED | slider | 100% (60 · 80 · 100 · 120 · 150; 100% = 0.20° per pt dragged) |
| | INVERT LOOK | switch | OFF / ON |
| | GYRO LOOK | segments | OFF · WHILE TOUCHING · ALWAYS |
| CONTROLS · MOVE | STICK | segments | FLOATING · FIXED |
| | RUN | segments | STICK (push past the ring) · BUTTON (the PlayerPrefs key keeps its old name, `TouchSprintSocket`) |
| | BREAK GLASS | segments | HOLD USE · TAP USE |
| | STICK HINTS | switch | ON / OFF (X2): ON clears both taught flags, OFF sets both; the only row that can change by itself |
| CONTROLS · LAYOUT | CONTROLS SIZE | slider | 100% (80 · 100 · 120 · 140) |
| | CONTROLS OPACITY | slider | 34% (20 · 34 · 50 · 65); 34% draws the Figma state alphas exactly; a control that carries a word stays solid |
| CONTROLS · HAPTICS (not on iPad) | GAMEPLAY | switch | ON / OFF (door, glass, lock-on, caught) |
| | CONTROLS | switch | ON / OFF (the run click, USE, menus) |

Not built yet: INTERACTION ASSIST, EDIT LAYOUT (unchanged from before).

### 2.5 The player phone on touch: two strokes, no PHONE button (A78, 2026-12-05)

Red, 2026-12-04: "OptionA，并且按钮不应该是Phone，而是直接在手机覆盖的区域作为trigger area，然后从左向右滑把手机暂时撇在一边" (20:39) and "手机滑回来的方式是从屏幕的右侧往左边滑，右侧边缘" (20:40). The design is `runs/a78/final/GESTURE_SPEC.md` (交互设计's work folder); the contract peers read is `research/interaction/phone/CONTRACT.md`. The raised phone stands at the right on every handheld, its whole body on the display 8 pt inside the view's right edge and in the picture's right half (A91, Red 2026-12-06: A; the glass smaller where both cannot hold: the Duo inner 19 %, the Duo outer 20 %, the SE 15 %, the iPad mini 8 %, 11-inch iPads 2-4 %; 20_design D43); "aside" is the lowered state for every rule (系统设计), and a stroke that has not committed changes no rule.

- **Set aside:** with the phone up, a stroke from left to right on the phone (its plastic, its top row, its keys, a list or the reader; not the map's plan or its 8 pt margin, which keep their pan: Red's question 1, option 1) is held until it is decided: its first slop (the glass's own 8.2-14.8 pt, 8 pt on the plastic) to the right within ±40° (±30° on a list or the reader) inside 0.25 s is a push; a thumb that rested pushes only deliberately (90 pt/s) on the glass and on PUT AWAY, and turns the view on the rest of the plastic. Only one finger on the phone can push (a pinch never does). The release commits past 110 pt of travel or at 300 pt/s (each capped by 0.35 T and 0.8 T/s), or when the thumb reaches 8 pt from the view's right edge after 24 pt; else the phone settles back. The phone's area (`FrontRoomsPhoneView.OverBody`) is the glass with its 8 pt and the plastic round it; with 游戏视觉's body the plastic stops at the shell's top (`ShellTop`: `BodyShellAbove`, 0.25893 glass heights over the glass's top), not at the antenna knob's: the corners beside the knob are the world, and the knob is left out too, so a stroke that starts there is a look (since 2026-12-05 10:00, `land_deskright`: up to the knob's top across the body's width, a quick look to the right had set the phone aside on an 11- or 13-inch iPad and the Duo's inner display; `research/interaction/phone/20_design.md` D33). The placeholder's box never held its antenna and is unchanged.
- **Bring back:** with the phone down (away, docked, or still leaving), a touch in the **band**, the view's right 30 pt (48 pt on a large view: every iPad and the Duo's inner display; A94, 系统设计's ruling, 2026-12-06) from max(safe bottom, 20) + 8 to the top band's foot (64 pt under the safe top; until A91 8 pt under pause, which stood above it: 7-13 pt higher now on the iPhones with rounded corners, the Duo inner and the Duo outer turned over; the SE, the Duo outer in turn 4 and the iPads unchanged), is held as a look: 8 pt inward within 0.5 s, ±45° (A94; it was 0.25 s and ±40°), brings the phone under the thumb; anything else releases the held 8 pt (1.6°) into the look. A tap there on the phone still leaving after a set-aside reaches nothing behind it. Within 0.4 s of a quick left look's lift, or while another finger holds the look, the band is a look at once (the ratchet guard). Docked and in a stored plan's close-up (while PH3's chip is offered) the bring-back is decided at the release, then the timed raise out of the cradle or the chip's press.
- **Under the thumb:** the phone follows the thumb 1:1 on a second axis of `FrontRoomsPhone.Lift` (3 % margin, no catch-up), then 游戏视觉's completions; keys and pads keep Y, View and Tab with timed moves (A90, 2026-12-06: a pad's Y in place of RB) (0.30 s aside, 0.35 s back; Reduce Motion 0.20 s). Until 游戏视觉's body maps that axis (`FrontRoomsPhoneView.AsideBodyReady`) a stroke drives nothing and its commit plays the vertical raise or drop.
- **The commit's tick:** one light Controls pulse where the travel first crosses the commit point (or at a commit by speed or at the edge); not on iPads.
- **HOLD** (RAISE PHONE): the phone is up only while the thumb that brought it in stays down; it raises as that thumb crosses the commit point. A key or button pressed during a stroke ends the stroke with no decision and acts as the key; N30's key hints are learned from a physical key only.
- **Walking with the phone up** (A92, Red 2026-12-06 13:41:23): while the stick walks, a finger that begins on the raised phone (the glass, its margin, the map's plan too) is held to its slop; past it the finger turns the view (the plan does not pan, a list does not scroll, nothing is set aside); a tap, under the slop, still works the phone. RUN still sets the phone aside (A79). Not walking: as above.
- **The edge:** iOS defers the right edge only while the band is live (on an iPad a parked Slide Over then needs a second swipe); Android excludes one rect of at most 200 dp over the band.
- **Pause and BACK:** pause stands at the left bleed and never meets the raised phone (A91; until then it gave way to the raised glass and its 8 pt: down the right edge, outward or up, and landed on the body, past the top edge or into the corner); USE's BACK is under the phone, so the reader's soft key and the stick's pull-back go back.
- **First-time cues** (Red's question 2, option 3; `FrontRoomsTouchControls.PhoneCues`), words on the control with no disc, fill or card: **L2**, the edge mark while the phone is down, a groove 5 x 44 pt with a paper core, an inward chevron and PHONE (Bayon 17, keyline) for 4 s, born at each set-aside as a yellow line the glass's height where the phone left, kept clear of USE's disc (above USE's hit where there is no side inset), learned after two bring-backs from the band; a tap on it (groove, chevron or word, lifted within 0.5 s) nudges it and shows PHONE for 2 s, never a tap on the world behind it; a stroke from the word, beyond the band's 30 pt, is a look. **L3**, three chevrons over PUT AWAY on the raised phone's left plastic 0.3 s after it stands up, learned at the first set-aside by touch or after 60 s shown; a stroke from it pushes after a rest as on the glass. PHONE HINTS gives both back (`FrontRooms.Touch.Taught.PhoneEdge`, `.PhoneAside`). A tap on the plastic gives the phone 6 pt to the right and back (not under Reduce Motion); the phone takes taps and pushes meanwhile.
- **PHONE BY TAP** (TOUCH, off by default; Red's question 3): the groove stays drawn; a tap on it brings the phone and a tap on the phone's plastic (to the shell's top, as under Set aside) puts it away, timed as a key (in HOLD the groove held is the key held, and a tap on the word beyond the band only nudges the mark).

## 7. Haptics (event → pattern)

| Event (existing hook) | Pattern |
|---|---|
| Door opens (`OnDoorMoved`) | one light transient (≈0.5) at the latch |
| Locked rattle (`rattleJolts`, Rattle.Jolt1/Jolt2) | two firm transients on the camera jolts |
| Glass hold (`map.Hold` progress) | continuous 0.2→0.6, transients at ⅓ and ⅔, heavy 1.0 on `OnGlassBroken` |
| Run | a rigid click as the thumb crosses the run line; soft double when `winded` |
| Relay lock-on (pursuit redesign cue) | firm double pulse, chase only |
| Caught | 0.8 s heavy fade |

**iPad has no haptics**, so every haptic also exists as sound or picture (the ring, the bar).

As built (2026-10-07), `FrontRoomsMobileHaptics` plays these, with two switches (GAMEPLAY / CONTROLS) and at most one pulse per 30 ms per channel:

| Moment | Channel | Pattern |
|---|---|---|
| USE press, and tapping a door itself | Controls | rigid 0.55 |
| The thumb crosses the run line (or RUN goes on) | Controls | rigid 0.8 |
| A phone stroke crosses its commit point, or commits by speed or at the edge (A78; re-armed 8 pt back) | Controls | light 0.5 |
| Winded | Controls | soft 0.5, then soft 0.35 at +120 ms |
| A close-up opens (`FrontRoomsInspect.Opened`, EXAMINE T5) | Gameplay | light 0.45 |
| Menu chip or settings row | Controls | selection tick |
| A door near the player latches shut | Gameplay | light 0.5 |
| Locked rattle | Gameplay | rigid 0.8 on `Rattle.Jolt1` and `Jolt2` |
| A broken door won't shut (`DoorBrokenTried`) | Gameplay | soft 0.6 at +90 ms, as USE's swing meets the frame: duller than the locked rattle |
| Glass hold | Gameplay | light, rising 0.2 → 0.6, every 20 % of the hold |
| Glass cracks (stage 1, 2) | Gameplay | medium 0.7 / 0.8 |
| Glass shatters | Gameplay | heavy 1.0 |
| Relay lock-on (the chase starts) | Gameplay | medium 0.75 twice, 150 ms apart |
| Caught | Gameplay | heavy 1.0 → medium 0.65 (+180 ms) → soft 0.4 (+400) → soft 0.2 (+650) |

- iOS uses UIKit's feedback generators (impact light / medium / heavy / soft / rigid with intensity, and selection) through `Assets/Plugins/iOS/FrontRoomsHandheldNative.mm`. There are no AHAP files yet; Core Haptics remains the upgrade for a continuous glass buzz.
- Android uses `VibrationEffect.createPredefined` (TICK / CLICK / HEAVY_CLICK) on API 29+. On API 26–28 it plays short amplitude pulses, but only if `hasAmplitudeControl()`. Below that it plays nothing; the build's minSdk is 25.
- It never calls `Handheld.Vibrate`, which is a long buzz. One never-called reference stays in the code so that Unity adds the VIBRATE permission.

Ownership (agreed with 声音设计, 2026-10-03): this touch layer owns the haptic patterns and any AHAP files. Haptics fire from the **same game events** the sound listens to (DoorLatched, the rattle jolts, GlassCracked / GlassBroken, PlayerSprinting / PlayerWinded, Caught, the lock-on cue when it exists), never from FMOD/audio callbacks. Where a haptic must land on an audio transient (e.g. the crack's swap frame), 声音 documents the event time in AUDIO_CONTRACT.

## 8. Implementation status (revised 2026-10-07)

**What was wrong with the first pass** (Codex, 2026-10-04), and what replaced it:

- **Sprint never worked.** The stick read touches in raw screen pixels but sized the ring, socket and dead zone in points. On a 3× iPhone the socket it tested sat about 31 pt above the thumb, inside the ring, instead of at the drawn socket 92 pt up. Reaching for the drawn socket never sprinted, and an ordinary forward push could. Look speed also changed with the screen's pixel density, and the shot-cancel pull-back fired at the dead zone. Everything is now measured in points: `FrontRoomsHandheld.PointScale` is `UIScreen.nativeScale` on iOS (from the plug-in) and the display density on Android, and one geometry, `FrontRoomsTouchLayout`, serves both input and drawing.
- **No real motion.** States switched by linear fades of whole groups, all at one speed. Each element now has its own eased, staggered motion and springs (§10), plus a Reduce Motion version.
- **Builds broke.** The Mac/Win build didn't compile (CS0103 ×24, from an `#if` around a method still in use), and neither did Android (an `AndroidJavaProxy` stored in an `AndroidJavaObject` field).
- **Wrong platform test.** It used `Application.isMobilePlatform`, which is true for WebGL on a phone. It's now `FrontRoomsHandheld.Active` (§1).
- **Settings unreachable.** The touch card held only the nine touch rows. Captions, camera motion, reduce flashing, break glass, HDR and the Relay readout could only be changed with a keyboard. The card now shows the desktop rows plus TOUCH (§6).
- **Haptics.** It only had `Handheld.Vibrate` (a long buzz) and one switch. That's replaced by the patterns in §7.

**What exists now** (all in `Assets/Scripts/Input/` unless noted):

| Part | File | Does |
|---|---|---|
| Platform gate | `FrontRoomsHandheld.cs` | `Active`, point scale, safe area in pixels, iPad (tablet ×1.4 controls), Reduce Motion, haptics support; Editor preview and the playtest's forced profiles (iPhone 16 Pro, Android 20:9, iPad 11") |
| Native (iOS) | `Assets/Plugins/iOS/FrontRoomsHandheldNative.mm` | `nativeScale`, Reduce Motion, iPad check, impact / selection haptics (UIKit only, plain `int` returns) |
| Geometry | `FrontRoomsTouchLayout.cs` | §3 in points: stick (slow ring 36, ±2 hysteresis; run line 84; thumb reach 88), USE (Ø72 / hit Ø88), pause (32 / hit 44, giving way to the raised glass, §2.5), zones, settings card |
| Input | `FrontRoomsTouchControls.cs` | finger ownership by touch-down zone; floating / fixed stick; three gaits and the run line (§2.1: in at the line ahead ±70°, out inside the ring or on a pull-back or lift, refused while winded; with the phone up a fresh crossing, winded too, is RUN's press that puts the phone away, A79); RUN button mode; look (0.20° per pt × LOOK SPEED, gyro); USE tap / hold / locked; tap-the-door; pause; the phone's two strokes (§2.5: held fingers, the drive, the commit, the edge claim, the cues' flags); menus; settings rows and scroll; writes `FrontRoomsInput`'s virtual snapshot |
| Phone strokes (math) | `Phone/FrontRoomsPhoneGesture.cs` | §2.5's classifier, commit rule, drive, band, edge mark and 游戏视觉's completions, shared by the touch layer, the phone's view and the Editor tests |
| Picture and motion | `FrontRoomsTouchControlsView.cs`, `FrontRoomsTouchMotion.cs`, `FrontRoomsTouchSprites.cs` | the TK / TS masters drawn at device density, every transition in §10 |
| Game side | `FrontRooms3DGame.Mobile.cs` | the host (rows, pause meta, caught stats), prompt → USE verb, END RUN / QUIT TO TITLE (`ReturnToTitle`, at once since 2026-10-30), Back, tap-the-door, haptic hooks on the map's and Relay's own events, `PlayerGait` and the walk noise (§2.1) |
| Haptics | `FrontRoomsMobileHaptics.cs`, `FrontRoomsMobileInteractionEvents.cs` | §7 |
| Android Back | `FrontRoomsMobileBackBridge.cs` (Codex's, type fixed) | predictive-back callback → one step back (confirm → settings → pause ↔ play) |
| Playtest | `FrontRoomsTouchPlaytestDriver.cs`, `Assets/Editor/Input/FrontRoomsTouchPlaytest.cs` | §11 |

`FrontRooms3DGame.cs` changed only where 关卡设计调研 agreed: the platform test, the safe-area pixels, the prompt and hint strings shown on touch, and one `OnDestroyMobile()` call. Level profile, map start, autopilot and the Relay are untouched. The gaits (2026-10-08) add four one-line hooks, agreed with 关卡设计 (the file's owner) and 关卡设计调研: `PlayerGait = GaitOf(…)` after `PlayerSprinting = sprinting;`, `if (!sprinting) HandheldStepNoise();` in the footstep block, and `PlayerGait = FrontRoomsGait.Still;` at the two stamina resets.

**Mobile texture budget (游戏视觉, 2026-10-07).** The Q1b wallpaper print is in main:
- `_PrintTex` on iOS is now ASTC 4×4, about 5.3 MiB (it was uncompressed RGBA32, 32 MiB).
- `Resources/Print/FR_Print_HardEdge`, an 8-frame array, is ASTC 4×4 2048² × 8 on iOS, about 42.7 MiB. It sits in Resources, so it ships in the package.
- iOS was tested (slice 0 matches the static map, 0 of 262,144 samples differ); Android wasn't.
- Mobile import settings are at their defaults and belong to the mobile tier. Change only the iOS/Android tabs (e.g. ASTC 6×6 / 8×8, or 1024²) once device profiling says how much memory a phone can spare.

**Still to do:** run on devices (two thumbs, gyro, haptics, notch and island insets, Android `WindowInsets` and gesture exclusion), the EDIT LAYOUT editor, INTERACTION ASSIST, Core Haptics (AHAP) for the glass, FMOD mobile banks, the mobile render tier, and the export (`Assets/Editor/FrontRoomsMobileBuild.cs` has the menus; nothing has been built).

## 9. Open decisions for Red

1. ~~Sprint default: the socket latch or a button?~~ Decided by Red, 2026-10-08: push past the ring (§2), with a RUN button as an option.
2. Gyro look off by default (recommended)?
3. Frame target: 60 fps on a recent iPhone, or 30?
4. Landscape only (recommended)?
5. Bluetooth/MFi controllers on mobile in v1?
6. TestFlight / internal testing only, or the stores?
7. Break glass on touch: HOLD USE by default (recommended: a held button is natural on glass; XAG asks for holds under 2–3 s) or TAP USE?
8. Android needs Unity's new Input System project-wide: migrate desktop input too, verified to feel identical (recommended), or ship iOS first and decide later?
9. ~~Desktop parity for the gaits (§2.1)~~ **ANSWERED 2026-10-30** (Red, 总控 A chat): one rule on every platform; the desktop walks slowly on Shift and runs on Ctrl, and its walk is heard. Built 2026-10-30 (§2.1).
10. ~~QUIT TO TITLE confirmation~~ **ANSWERED 2026-10-30** (Red: "在回退标题前不用确认一下"): no confirmation on any platform; END RUN goes back to the title at once.

## 10. Motion (as built, 2026-10-07)

Rules: every change moves, nothing pops; controls answer within one frame (70–90 ms to full); menus build in reading order; springs (OutBack) only where a thumb lets go or something locks in. All motion runs on the touch layer's own unscaled clock (`FrontRoomsTouchMotion.Now`), so menus move while the game is paused. Curves: OutCubic (arrivals), InCubic (exits), OutBack / OutBackSoft (springs, overshoot constant 1.70 / 1.1), InOutSine (breathing).

**Reduce Motion** (iOS Reduce Motion, Android "remove animations" (animator duration scale 0), or CAMERA MOTION at 0 %): alpha only, every duration capped at 108 ms, no rises, scales, springs, shakes or pops, numbers appear at their value.

| Element | Moment | Motion |
|---|---|---|
| Controls layer | play starts / a menu opens | fade in 180 ms OutCubic / out 120 ms InCubic |
| Stick | thumb down | the live stick appears under the thumb: alpha 90 ms, scale 0.88 → 1 in 140 ms OutBackSoft; the resting ghost fades out 90 ms |
| Stick | thumb up | thumb springs home 160 ms OutBackSoft; live stick fades 180 ms InCubic; ghost returns 220 ms after 60 ms |
| Stick | slow | the slow ring (Ø72) goes from 25 % dashes to a solid 60 % ring in 100 ms, back in 140 ms |
| Run line | reaching | ahead of the ring the thumb follows the finger to just over the line (88 pt), and the dashed line firms from 35 % to 75 % as it nears |
| Run line | crossing | the line turns solid yellow and the thumb yellow in 120 ms; thumb pops 1.15 → 1 and the line 1.04 → 1 in 220 ms; RUN fades in 140 ms rising 6 pt above the thumb (after the preview it is already there and turns yellow in place); one rigid click |
| Run line | back inside the ring | yellow out 150 ms InCubic, label 100 ms |
| Edge mark (A78 L2) | a set-aside commits | a yellow line the glass's height at the edge shrinks into the groove over 0.4 s OutCubic, turning paper as the groove comes up; Reduce Motion: the mark fades in 150 ms |
| Edge mark | a finger in the band / a tap / a bring-back | the core brightens to 95 % and lengthens to 56 pt (80 ms) / the groove nudges 4 pt in and back over 0.3 s (none under Reduce Motion) and PHONE shows 2 s / the mark fades out 100 ms, back on a spring-back |
| PUT AWAY (A78 L3) | appears / a push starts | in 140 ms OutCubic rising 6 pt, 0.3 s after the phone stands up / out 100 ms |
| The phone (A78 L4) | a tap on its plastic | 6 pt to the right and back over 0.24 s (a sine); none under Reduce Motion |
| Stick | winded | tints to muted 200 ms; label becomes WINDED in paper with the keyline (muted vanished on lit wallpaper); the run line refuses the thumb (drawn back to the ring) until breath returns; with the phone up a winded crossing still puts the phone away (§2.1), with no run, no click and no RUN word |
| Stick label | SLOW · UNHEARD / the RUN preview (X2) | in 140 ms OutCubic rising 6 pt; SLOW only after 0.25 s of slow. A higher word cuts the current one at once (alpha 0 that frame) and fades in 140 ms; an equal or lower word waits for the current one to fade out (100 ms InCubic), frozen where it stands |
| USE | appears / goes | 160 ms alpha + scale 0.86 → 1 in 200 ms OutBack / 120 ms InCubic to 0.94 |
| USE | press / release | yellow fill and ink verb in 70 ms, scale 0.92 / fill out 140 ms, scale back 180 ms OutBack |
| USE | verb changes (OPEN ↔ SHUT) | crossfade 120 ms |
| USE | camera takeover (a door, unlock or glass shot) | fades with the desktop HUD (the rig's `HudFade`, 150 ms) over 120 ms and comes back with it, so it never shows a verb a press wouldn't do; presses still go to the rig. Not under a holding thumb: the glass hold is a takeover too, and its ring is the hold's feedback (关卡设计, 2026-10-08) |
| USE | locked press | shake 3 cycles, ±4 pt decaying, 240 ms, with the rattle haptics; the press never fills (no yellow "go"; a paper tint greyed the solid disc and took LOCKED to 2.6 : 1): its text-free ring flashes to full paper instead |
| USE | broken try (the map answers Broken for the door USE names) | swings once round its top point, the bottom inward: out to 4° in 90 ms, then it meets the frame and falls back, a 2.6 Hz swing with damping 0.3, still by 550 ms (B·4's won't-shut, `BrokenDoor.Duration`). The verb stays muted and the press never fills, as for LOCKED. Reduce Motion: no swing; the ring flash and the knock carry it |
| Hold ring | hold | track fades in 120 ms; the arc follows progress (60 ms smoothing), outside the thumb at r 46 |
| Pause keycap | press | scale 0.9 in 70 ms, back in 160 ms OutBackSoft |
| Frost | pause / settings / caught | fades in over the live frame in 240 ms (420 ms when caught) OutCubic, so the room frosts over; out 160 ms (see the backdrop note below) |
| Pause card | opens | title (+40 ms, rises 18 pt), meta (+70, 12), legend rows (+100 / +130, 10), chips RESUME / SETTINGS / RESTART (+160 / +190 / +220, rise 12, scale 0.96 → 1), QUIT TO TITLE below (+250, same chip motion); each 260 ms OutCubic |
| Restart question | opens | RESTART THIS RUN? (+40 ms), CANCEL / RESTART (+50 / +80) |
| Settings card | opens | card fades in 260 ms and scales 0.97 → 1 in 220 ms; rows rise 8 pt, 24 ms apart from +60 ms; BACK (+80 ms) |
| Settings row | press / change | pressed tint 60 ms in, 200 ms out; the value crossfades and slides 6 pt in 140 ms; the active row's yellow rule 120 ms |
| Touch column | scroll | inertia (velocity decays with a 220 ms time constant); a scroll bar shows while it moves and fades 400 ms after 600 ms still. Since 2026-10-24 the list runs on under the bottom edge with no fade (Red), so a row cut by the edge says it goes on |
| Give way | a camera or a rounded corner meets it (a rotation, a fold, a row scrolling past) | eases to its cleared place in 280 ms OutCubic, and back when it no longer has to; snaps off screen and under Reduce Motion (§3.1) |
| Caught card | opens | title (+80 ms, drops in 12 pt), subtitle OCCUPANT ACCOUNTED FOR (+160 ms, the same drop), the four numbers count up over 600 ms from +200 ms, rule (+300), sentence (+340); TRY AGAIN at +600 ms and ignores taps before then |
| Title | waiting | TAP TO START (paper with the keyline) and the legend rows fade in 3 s into the title, on a cold start no sooner than 1 s after the loads (§3.2) (600 ms InOutSine), then stay still. It doesn't breathe (平面视觉: no alpha ramp on words; the corridor already moves). Any future "waiting" signal may only be a hard on/off of a solid element, e.g. a paper block cursor 0.6 s on / 0.6 s off, stopped by REDUCE FLASHING |
| Any chip | press | scale 0.94 in 70 ms, back 160 ms OutBackSoft |

**The backdrop behind the cards is frost, not flat off-white** (Red, 2026-10-07: "a frosted wallpaper-texture mask over the actual paused frame, the UI on top").
- On the press, the touch layer renders the game camera once (the world only, no HUD) at half resolution and blurs it: halved down to 1/16 of the screen, then back up to 1/4, bilinear both ways.
- Three layers sit over that, under every card:
  - a paper veil, `WashColor` at 30 % (linear blend, as Unity blends UI: the room shows, and ink still reads at 6 : 1 or better);
  - `Resources/UI/Touch/TouchFrostPaper.png`, baked from the game's own wallpaper maps by `Tools/touch/bake_frost_paper.py`: the paper's texture only (fibres, tobacco stains, a fine matte grain), no print pattern (Red: texture, not pattern); one roll tile is drawn 280 pt wide;
  - the cards.
- Pause ↔ settings keep the frame they froze. The texture is released once the frost has faded out.
- With no camera, it falls back to the old 98 % paper wash.
- On this backdrop the text is solid ink: the pause meta line and the caught labels lose their 60 % / 55 % ink, which on a frosted room measured under 3 : 1. The settings card is opaque on touch, so the frost doesn't show through it like dirt.

**平面视觉's rule for all in-game UI (2026-10-07): no translucent ink or surfaces.**
- Unity blends UI alpha in linear light, so any alpha tint renders lighter than Figma shows.
- Hierarchy comes from face, size and tracking. A secondary tone is a solid colour that is ≥ 4.5 : 1 on both the darkest and the lightest backdrop.
- Approved: solid-ink pause meta and caught labels (about 7.9 : 1 at worst over the frost's L 0.37 floor), and the opaque settings card.

**Since X2 (平面视觉, 2026-10-22) the stick's label has no chip:** every slot word is Bayon 17 paper (RUN yellow) with a 1 pt `#141414` keyline at `FrontRoomsHudStyle.KeylineAlpha` (Unity `Outline`, distance 1 × Scale), and TAP TO START is drawn the same way. Before X2 it sat on a solid ink chip:
- fill `#0E0E0D` at 100 %, square corners;
- 4 pt above and below Bayon 17's caps and 7 pt either side;
- RUN in accent yellow, WINDED in paper `#F4F1E8`; it rides above the thumb;
- it fades in and out with the label.
- In code, the chip hugs the caps measured from the glyph quads (`Caps()`), not Bayon's line box.
- If the chip ever crowds the ring, drop the label to Bayon 15 before shrinking the padding.
- It replaces a 1 pt shadow: paper on lit Level 0 paper measured about 1.9 : 1, and shadows aren't part of the system.
- Figma: `Touch / Stick` State=Run and State=Winded (2530:3812, 2530:3823) carry the chip, and so does the Run screen master through its instance.
- The chip's height is Bayon's cap height (0.714 em) + 8 pt = 20.1 pt at 17 pt. Glyph quads and rasterised glyph bounds both carry padding (runs 11–12 drew 21.3 pt); only their middle is used.

**Text-bearing controls are solid (平面视觉, Q1, 2026-10-07).**
- The rule is about text and the ground under it, so text-free ghosts stay translucent and are scaled by CONTROLS OPACITY, as §1 rule 3 says.
- Anything that carries a word is solid:
  - the USE disc is `#0E0E0D` at 100 % behind its verb (paper; LOCKED in muted, 9.9 : 1);
  - the RUN button's disc is solid too (ink, or yellow when on);
  - TAP TO START was on the stick label's ink chip until X2; it is now paper with the keyline.
- Figma: `Touch / Use` (2530:3854) and `Touch / Run button` (2530:3877) discs are solid; the Title screen master (2532:5101) has the prompt on the chip.

## 11. Verification: the touch playtest

`FrontRoomsTouchPlaytest` plays the real game and map in Play Mode on a handheld profile, with multi-finger touches injected on a virtual touchscreen. It checks what each gesture did to the game, and captures composited frames (room, HUD and touch layer, blended exactly) at fixed 1/60 s steps, so every motion frame lands on its intended time.

- **Run it** in a private copy of the project, never in the copy Red has open:
  `Unity -batchmode -projectPath <copy> -buildTarget OSXUniversal -executeMethod FrontRoomsTouchPlaytest.RunBatch -touchProfile iphone|android|ipad -touchIsolatePrefs` (no `-quit`; it exits with 0 when every check passes). From the Editor: FrontRooms 3D › Mobile › Run touch playtest. Output goes to `Verification/touch-playtest/<profile>/`: the frames and `report.json` (checks, frame times, every haptic with channel, style and intensity).
- **Try it by hand** with FrontRooms 3D › Mobile › Touch preview in Play Mode (iPhone 16 Pro). The mouse becomes one finger; set the Game view to 2622 × 1206 for the true layout. The preview is off by default and never applies in batch or autopilot runs.
- **The phone's strokes (A78):** `PhoneGestureChecks`, in the full run after the pads and alone with `-touchFocus phone`: a look and a ratcheted turn from the band, the bring-back, the plan panned four ways and from its margin and pinched with a finger beside it, set-asides from the plastic, the keys row and Notes (a scroll there keeps the phone up), a short push let go (it springs back), a slow push from the glass's right part committing at the edge, HOLD, pause off the raised glass, and the cues learned; each read from the rules the stroke leaves, with the phone's events counted (LowerStarted once at each lower's commit; AsideDragStarted and AsideDragCancelled where the aside body is ready). The numbers behind them run in EditMode: `Assets/Editor/Input/FrontRoomsPhoneGestureTests.cs` (FrontRooms › Tests › Phone Gestures; batch `-executeMethod FrontRoomsPhoneGestureTests.RunBatch`); N30's column by side and view in `FrontRoomsPhoneHintsTests.cs`.
- **What it checks** (iPhone 16 Pro profile):
  - cold start (`ColdStartChecks`, 2026-12-05, today's order, §3.2; every frame from the start to ready sampled, every reflected read guarded, so a missing field is one FAIL naming it): the curtain is there and covers while fully up (a Note if the lift had begun); the startup finishes (a 150 s wait); no sound under the full curtain (held at Level ≥ .999); the curtain lifts before the start level's slot is planned and by ready; the curtain gone at ready; TAP TO START hidden while loading and at ready, fading in no sooner than 1 s after; no start while loading (read from the player's gate, `TitlePromptReady`: in the Editor a tap would start early); the silence let go once the curtain is gone;
  - title tap;
  - slow: near the centre the gait is Slow in the touch layer and the game, about 1.44 m/s, and no walk noise reaches the Relay;
  - walk: out to the ring walks at 3.2 m/s, and each step is a noise at radius 9; past the ring but short of the line still walks;
  - run: across the line runs at 5.5 m/s with exactly one rigid click on the controls channel; between the ring and the line it holds; back inside the ring it walks; a strafe past the line never runs;
  - winded: WINDED shows, the soft double haptic plays, the run stops, and a thumb still past the line runs again once breath is back (the phone down; with the phone up a winded crossing puts the phone away with no run, §2.1, which no playtest step checks yet: it waits for the combined test);
  - look: 100 pt = 20°; two thumbs at once;
  - pause, settings (the desktop rows tap, ‹ › step, the TOUCH column scrolls), resume; last, END RUN from the pause back to the title at once (a held title, not a retry; since 2026-10-30);
  - every way back: BACK is drawn on the card (its pixel colour is sampled, since a hidden chip once passed the tap test), BACK and a tap on the frost outside the card return to pause, Back on the title leaves the app, Back on the caught card waits 0.6 s and then retries (a retry goes straight back into play; only a fresh launch shows the title);
  - Android Back through the bridge's own queue: pause, close settings, cancel restart, resume;
  - tapping a shut door itself opens it (a shut leaf always faces the player); USE then shuts it, the verb crossfades and the latch is felt; a locked door rattles, is felt twice and shakes USE with a paper flash (the harness switches keys on for that step only, since the shipped profile has none); holding the zone's key, a tap on that door starts the unlock shot, which ends by itself;
  - HUD: the level label is on screen, in the top-left (2026-10-22; it had sat below the screen on phones since 10-04);
  - a broken door (the map's own BreakDoor, from the far side; never C22's EXIT door, and the doors and locked steps skip it too, since a stand inside the stairwell changes the floor): the stand is confirmed by the game's own crosshair (the gameplay eye `rig.BaseEye` through `AimCast`; the key steps use `KeyOnRay`), re-aimed once or moved to the next spot, because after C22 a leaf could sit near edge-on and the 0.25 m stand check let the 0.30 m controller shift; USE says BROKEN; a press is the map's Broken answer once, and a second press 0.25 s in is dropped; the door stays broken and open; USE swings once (≥ 3°) and rests; the press's click, then one soft knock about 0.09 s later; past 0.55 s a press tries again; a tap on the leaf is the same try;
  - keys (when `KeyPickupNeedsE` is on for handhelds; skipped with a note until 关卡设计's line lands): USE says TAKE on a key and takes it, a tap on the key takes it, walking over leaves it, a tap up to 22 pt off still takes it;
  - holding USE on a pane breaks it in 1 s, with the rising buzz, two cracks and the heavy hit (the stand matches the desktop autopilot's glass scenario);
  - takeovers: USE fades with the rig's HUD fade during the unlock shot and stays under the thumb that holds glass;
  - caught: the stats count up, an early tap is ignored, TRY AGAIN restarts; the subtitle sits under CAUGHT at master y 97; the third number is KEYS TAKEN (keys taken this run); the block below the subtitle is 10 pt lower (numbers 135, labels 164, rule 196, sentence 235) and TRY AGAIN with it, still ≥ 8 pt above the safe bottom; the sentence keeps a floor token's capitals ("Level B1 / The maze") and the start rooms' name ("Level 0 / Front Rooms");
  - Reduce Motion: the chips fade in place.
  - X2 hints (2026-10-22): no calm card in play; the title lockup (TAP TO START at master y 306, both legend rows on screen with ≥ 8 pt above the home inset, keyline on); the pause legend word for word; SLOW · UNHEARD after its dwell and never in 20 walk starts; it does not retire before the Relay is released, and does after 1.5 s of counted creep; the RUN preview in the reach band, turned yellow in place at the crossing and retired by it; a higher word cuts in (RUN full within 0.14 s); back in the slow band the yellow RUN only fades out; BUTTON mode with a fixed stick hangs SLOW under the ring; CONTROLS OPACITY never thins the words; a stick started high (132 pt × Scale under the top) puts every word below; STICK HINTS steps OFF / ON / OFF and its flags; the preview retires after 4 s shown, and STICK HINTS back ON gives it a fresh 4 s; the Relay's real release. The creep checks first face the longest free walk (a creep into a wall rightly never counts), and every stick offset scales with the controls (× 1.4 on iPad).
  - Phone HUD (2026-10-22, with 关卡设计's Game hunk): tired at a door, the dashes sit under the prompt; they are 20 on a 25 pitch, their row 1.2× the hold bar, the bar 3 to their 5; with a caption up, the card hangs 5.5 pt under the dashes, one line 32 tall; two captions during the glass flash, the 52 pt card ends above the flash text; the glass flash line is paper with the keyline, no dark card.
  - Motion checks read node positions: for example, the RESUME chip is still low at f08, nearly home at f18 and home at f30.
  - The Relay is held dormant for these steps (a runtime flag on that run's Relay; no game code changes). The steps teleport the player around a live map, and in run 9 the Relay caught it halfway. The caught step calls the game's `End()` itself.
  - EXAMINE TEXT (T6/T7, 2026-10-22, on a test transcript in 游戏视觉's format, put back after): the TEXT chip shows in the pause slot when the close-up has a transcript; TEXT opens the panel at the right 36 % of the safe area, ending above BACK's hit circle; on, the chip is paper with the word in ink; four region heads in Plex Mono and the lines in Source Serif; the glow line only below the ink gate, with its rule; a drag on the panel scrolls it and a drag beside it does not; TEXT again closes it; leaving the close-up turns the chip's transcript off.
  - EXAMINE (contract T1–T5, 2026-10-22): the stand is 1 m square to the nearest close-up target, turned 12° so it lands in the look zone, the camera settled two frames, read in viewport coordinates and aimed at the aim box (`BoxCentreWorld`), with the floor ray skipping the player's own capsule; a tap opens the close-up with one light tick; USE is BACK at `L.InspectBackCenter`; no frost, pause and stick gone; a pinch zooms continuously and a double tap toggles (when the zoom is wired, C7); BACK, the pull-back and Android Back each leave; a double tap on the target opens it without zooming it; aimed square, USE says READ and its press opens the close-up. `-touchFocus examine` runs only these checks after setup (for quick rounds; a full run lands).
  - Latest: T6/T7 runs r2 (2026-10-24, rebased onto main after the iPhone Duo + corners landings, clone W/proj_t67): touch iPhone 152/158, the 6 failures all in the broken-door block, whose code the package does not touch (today's map hands the stand an edge-on leaf the crosshair loses; the desktop prompt is empty too; followed up separately); EXAMINE focus iPad 39/39, Android 41/41, Duo outer 41/41 (real corners + camera). On the 10-22 main: iPhone 151/151, Android 151/151, iPad 148/148, desktop autopilot 2554 PASS. Before that, runs g1 + h1, 2026-10-22, on main after X2 (Game 938b0ee9) + this landing, without 关卡设计's C7 (the zoom then offers no step, so the pinch and double-tap checks skip): touch iPhone 16 Pro 141 / 141 (EXAMINE 10 / 10), and again EXAMINE-only on main after 游戏视觉's placard_phase0 (21:03): 10 / 10; desktop autopilot 2554 PASS; 游戏视觉's FrontRoomsInspectPlaytest 116 passed, 0 failed. With C7 simulated (W/proj_ex_c7) the EXAMINE checks were 12 / 12 on iPhone, pinch and double tap included. Before that, run land3, 2026-10-22, in `W/proj_x2land` = main after M1 + the Bayon "·" fallback + 平面视觉's phone HUD hunks (Game 938b0ee9) + X2, the files that landed at 20:1x: iPhone 16 Pro 153 / 153, Android 20:9 153 / 153, iPad 11 153 / 153; Roslyn on main 0 errors for macOS and iOS; desktop autopilot 2554 PASS (ended by time; the same maze and EXIT as main; no handheld line in its log). VL415–VL417 (Figma 3616:7760, 3616:7771, 3616:7782). Before that, runs c5–c6, 2026-10-22, on main after C22 (Game 670219ab) + the caught-card landing: iPhone 96 / 96 with 关卡设计's `KeyPickupNeedsE` line (the configuration that failed 6 broken-door checks in its run before the stand fix), Android 20:9 86 / 86 without it; desktop autopilot 2554 PASS. Before that, run r1, 2026-10-22, 85 / 85 checks on iPhone and 85 / 85 on Android 20:9, 85 frames, on main 5acc5147 + the touch landing (VL353, Figma 3520:7362): the level label on screen, the broken door, the key-tap steps skipped until 关卡设计's line. With that line (W/proj_broken, run b3), 91 / 91. Before that, run 22, 2026-10-08, 77 / 77 checks, 79 frames: USE fades with a camera takeover (alpha 0 during the key turn) and stays under a holding thumb (alpha 1 through the glass takeover). Run 21, 75 / 75 checks, 78 frames, on main with 关卡设计's door-shot build: the look tap goes through `UseDoor` like E, and with the zone's key a tap on a locked door starts the unlock shot, which ends by itself in 1.5 s. Run 20 (iPhone and Android 20:9, 73 / 73 each) checked QUIT TO TITLE and the hint wrap. Run 19, 2026-10-08, 72 / 72 checks, 77 frames (the run line and three gaits; VL218, sheet `research/touch/images/tc_run_gaits.jpg`, frames `~/FrontRoomsVisualWork/touch/run19_iphone`). Before that, run 18, 2026-10-08, 66 / 66 checks, 76 frames (the way-back fixes). Before that, run 16, 2026-10-07, 63 / 63 (the ink chips, the solid USE disc and the static title prompt). Frames are in `~/FrontRoomsVisualWork/touch/run16_iphone`; sheets are in `research/touch/images/tc_*.jpg` (VL128–VL132, VL144; Figma TC14, TC15).
  - The label audit adds two captures, 07z_label_*_dark: the same frame pushed down 6 EV by a temporary post volume, as a dark room for 平面视觉.
- **Two Editor facts** the harness works around, so nobody trips on them again:
  - In batch mode no Game view has focus, so the Input System withholds pointer and touch input from Play Mode. The harness swaps in a copy of the input settings that sends all input to the game (all devices, ignore focus) and restores the original afterwards.
  - The game lays the phone HUD out against the batch window's overlay scale (about 0.8), which put left-anchored HUD ~220 pt in. When the capture first switches the canvases to the profile's own pixels (as on the device, ×3), it calls the game's `ApplyMobileSafeAreaLayout(true)` again (2026-10-22), so frames match the device.
  - `Time.captureDeltaTime` steps game time but not unscaled time, and captures take real seconds. The touch layer therefore reads its own clock (`FrontRoomsTouchMotion.Now`), which the harness steps 1/60 s per frame. In players that clock is plain unscaled time.
- **Desktop unchanged** (关卡设计调研's condition 3, 2026-10-07): `FrontRoomsHandheld.Active` stays false in batch mode and autopilot runs, and the touch layer never appears in their logs. The desktop autopilot (`FrontRoomsMainScenePlaytest.RunBatch -autopilotSeed 2554`, private copy, timeout raised for the machine's load and a separate product name so Red's PlayerPrefs stay untouched) was run three times:
  - A: current main.
  - B: the same copy with only the touch files at their pre-revision state (279c144); FrontRooms3DGame.cs and FrontRoomsSettings.cs match 279c144 exactly.
  - B2: B again.

  | | A · current | B · pre-revision | B2 · pre-revision again |
  |---|---|---|---|
  | Verdict | PASS · ended by time | PASS · ended by time | PASS · ended by time |
  | Errors / caught | 0 / no | 0 / no | 0 / no |
  | Same maze (seed 2554, start door cell 21, 6) | yes | yes | yes |
  | Space · start door opened · left start rooms | 1.8 · 3.62 · 4.87 s | 1.8 · 3.62 · 4.87 s | 1.8 · 3.62 · 4.87 s |
  | Relay released | 10.05 s | 10.22 s | 10.25 s |
  | Cells · zones · doors opened | 71 · 7 · 1 | 78 · 10 · 8 | 69 · 10 · 4 |

  Run C (2026-10-08, the three gaits): a fresh copy of main plus the four game-file hooks. PASS · ended by time, 0 errors, not caught, seed 2554; space 1.8, start door opened 3.64, left the start rooms 4.89, start door shut 7.24 s; Relay released 10.23 s; 57 cells, 6 zones, 4 doors. The start timings match A, B and B2; the later path is inside their spread. No handheld line appears in its log. Report: `~/FrontRoomsVisualWork/touch/autopilot_compare/C_gaits/`.

  The paths differ after the start because the bot steps on real frame time. B and B2, with identical code, differ as much as A and B, so the touch revision does not change the desktop game. Reports: `~/FrontRoomsVisualWork/touch/autopilot_compare/`.
