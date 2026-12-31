# Interaction design (交互设计): how the player's hands work on the world

Owner: the 交互设计 session (since 2026-10-22; Red: "我需要你给我专门开一个窗口叫做交互设计，负责处理交互类的问题"). This file holds the interaction rules: doors, windows, keys, E prompts and the touch layer. Touch details stay in `TOUCH_CONTROLS.md`. System-level decisions are recorded by 系统设计 in `system_design/systems.json`; this file holds the rules derived from them and how they are built.

Code that other lines own lands through its owner: door code through 关卡设计 (`FrontRoomsMap/*`, `FrontRooms3DGame*.cs`, `FrontRoomsShots/*`), door/lock/key models through 游戏视觉, door Foley through 声音设计.

---

## A12 · Doors swing away from the player (double-acting doors)

**Status 2026-10-22:** **in main since 15:11** (关卡设计's landing, LANDINGS 15:11; see "In main" below). First built and verified in the private clone `W/proj_a12`.

**Red's request (2026-10-22, in the 系统设计 chat):** "当前门在被打开的时候我需要它应该是玩家反方向打开，现在门的打开方向直接是对着玩家打开的这一点不合理，每次玩家都会撞到门".

**Red's decision (2026-10-22, in the 交互设计 chat):** "全部按推荐：A 双向门，保留把手，站在门板那边关门时照现在让一步，Alpha 之后上。" Recorded by 系统设计 as A19 (A12 points to it).

### What was wrong

Map doors were single-acting, with the swing side a 50/50 hash per edge (`FixedSwing`), so about half of all opens came toward the player. A pull stepped the player aside for up to 0.35 s, but under the Relay's sight or a chase the step was skipped and the leaf stopped on the player's body.

### Options Red saw

| Option | What | Cost | Verdict |
|---|---|---|---|
| **A** | Double-acting everywhere: no stops, top/bottom pivots, radius hinge stile, seal fins (the researched Option B, `research/interactables/04_door_re8_gap.md` §5) | map code ~1 day; 游戏视觉 ≈ 1.5 days for 3 frames + 6 leaves | **chosen** |
| B | Free doors double-acting, locked doors single-acting as built | 游戏视觉 ≈ 0.75–1 day | a locked door pulls again on the way back |
| C | Code only, the single-acting look kept | cheapest | the leaf cuts through the stops and the hinge jamb |

Sub-calls, all as recommended: keep the handles (lever on free doors, knob + deadbolt on locked ones; a game liberty, since real double-acting doors rarely latch); shutting from the leaf's side keeps today's step aside; after the Alpha.

### The rules

1. **From the frame, away from the opener.** While a leaf is latched, its swing side becomes the far side of whoever moves it (`FrontRoomsMapWorld.SwingAwayFrom`): every open, a locked rattle (the jolts go away from the trier), a key turn, and a Relay break (the hunter calls it as the break begins).
2. **Opens never pull.** No pull beat, no `DoorPulled` on an open. `door.pull` is false after an open.
3. **A leaf out of the frame goes on away from its opener.** Caught mid-shut, or resting on a body: with the opener behind it (their bearing from the hinge in the door plan short of the leaf's angle), it turns back open; with the opener ahead of it, it runs back through the frame at the open's starting speed (345°/s) and opens to the far side (`DoorMotion.Through`, one `DoorMoved`, no `DoorLatched` on the way, never resting at 0° for more than a frame). **Body doors, 11-04 (Red: "再去碰门就没有那种能够把门给挤关闭上"):** a slow or walking body pressing the face a leaf hangs toward takes it back to its frame and latches it (push-shut: SLOW follows the body and stays where left, a walk pushes it ahead of the body, a run into its face slams it). Only a run into the doorway still carries it through. See `research/interaction/doors/20_design.md` §2b.
4. **The side is kept.** `doorSides[edge]` remembers where each leaf last went, so open and broken doors are rebuilt on their side through rebuilds and revisit shifts. A door never opened rests on `FixedSwing`.
5. **Doors stay where they are left.** No self-centring and no closer (the Foley rule: normal wooden doors).
6. **Shutting** is unchanged: the leaf returns to the frame on its own side. From the side the leaf is open to, with the body inside its return sweep (≈ 1.35 m from the hinge), `DoorPulled` gives a clear spot and the game steps the player there (≤ 0.35 s at 4 m/s); under the Relay's sight or a chase there is no step and the leaf waits on the body. From the other side the leaf never reaches the player. **Body doors, 11-04 (Red: "要，选 B", decision 14):** this shut, step included, is what a facing press on the face you pushed of an open leaf does (touch-close, `research/interaction/doors/20_design.md` §2b.6); no button shuts a map door.
7. **Unlock.** The key turn makes the shut leaf swing away from the key's side, so every unlock is the push path: the knob turns at 0.92 s and the leaf leaves the frame at 1.00 s, away from the camera. The 1.55 s pull branch stays in `FrontRoomsDoorShot` for a leaf out of the frame and is never reached from the game.
8. **Faces.** `FaceOf` is geometric: S = the door root's +X face, P = −X (the kit's authored faces; the double-acting rig is not mirrored).
9. **The Relay.** A shut leaf bursts away from the Relay, into the room it breaks into; it shoulders the door in front of the opening. An opened door is never broken: when a leaf opened from the far side swings toward the Relay (it can rest on its body short of 70°), the Relay steps clear of the sweep and walks through once the leaf passes 70°, and a break in progress ends the moment the door is opened. v2's OPEN leaves the door ajar on the side away from the Relay; the player's E on an ajar leaf follows rule 3. Path and hearing costs read only how far a door is open, never its side.
10. **Bodies.** A moving leaf never enters a body: it stops on the player or the Relay and goes on once they are clear (`LimitByBodies`). A caster chair in a leaf's way is moved out of it first (12-20, `LimitByChairs`); a leaf being shut on a chair that cannot go rests on it, ajar, after 0.5 s. Both faces of every door already keep a 1.2 m strip clear of collider props, and the 0.98 m leaf cannot reach the side walls.
11. **Both platforms.** It is a map rule, not platform-gated. The touch USE button and tapping a door both go through `UseDoor`, as E does.
12. **The EXIT and the stairwell doors** follow the same rule (关卡设计's C22 builds the EXIT as an ordinary map door).

### Hardware (游戏视觉, D1.6)

Double-acting everywhere as 10-02 Option B: the 3 frames and 6 leaves rebuilt stopless with pivot caps, a radius hinge stile, 3 mm gaps, seal fins on the centre plane, the sleeve, a 12 mm saddle, casing on both faces, LOD0/1/2; no self-centring; surface closers off on map doors; no A2 hinge offset. Lever on free doors; knob + deadbolt on locked doors with the keyhole ≈ 1.0 m on both faces. `DoorFace` geometric, `door.swing` set by the map at each open, the rig turning ±angle about the pivot. The single-acting mode stays a dormant rig parameter.

### Sound (声音设计)

No new layers. `FrontRoomsDoorSound` reads an unsigned hinge angle, so either swing direction works unchanged. A push-through crosses 0° at speed and never rests there, so no LatchStrike or Handle fires at the crossing. The butt hinges become pivots (the creak takes may need a re-audit). Note in `briefs/sound.md` Inbox.

### Verification (clone `W/proj_a12`, 2026-10-22)

- **Suite** (关卡设计's `suite.sh`, run in the clone): MapInteractionTests 177 passed, 0 failed (26 new double-acting checks: opens from alternating sides, rebuilds and shifts, both faces, the turn-over from the leaf's old side and from beside the hinge, the shut step, the resting leaf turning back, the push-through, the Relay's body; the opener is never touched); Relay navigation 60/60 with 23 breaks, all bursting away from the Relay; DoorShotTests 234 passed (every unlock is a push, from either face); glass 20, rig 33, director 5, captions 9, fixture 28, seeds 100/100, designer 140; autopilot 2554, 20388, glass and doors PASS with 0 errors (the leaf-side unlock opens at 1.012 s with the latch drawn, into the cell beyond the player); touch playtest all passed. Roslyn: 0 errors for macOS and iOS.
- **Capture:** VL348 and `research/interaction/a12/A12_capture.md` (first-person video, 20.5 s).
- **Hand-off:** one diff with every test rewrite went to 关卡设计 against the LANDINGS bases (r2 after its W1 hotfix); it landed 2026-10-22 15:11, once Red lifted the Alpha gate.

### In main (关卡设计's landing, 2026-10-22 15:11)

- **What landed:** our r1 code and tests plus 关卡设计's review fixes, 3-way onto M2 and the phone top band, with r2's MAP_GENERATION hunk. MapWorld 6041880b, Game 3b8f1cfd, Hunter 080fe83f, KitSeam dba67c53, DoorShot b2014396, MapInteractionTests 4d3dbe9b, DoorShotTests abc598da, RelayNavTest 8ebd41f4, MAP_GENERATION.md 75802604, LEVEL_MODULE_SPEC.md 53ef2ea1. Review: `~/FrontRoomsMapWork/notes/a12_review_20261022.md` (no blocker or major).
- **What 关卡设计 added to our package:**
  - `SwingAwayFrom` before every `JoltForBlow`, by edge, so the Relay's blows follow rule 1 too;
  - `FrontRoomsMapWorld.DoubleActingDoors => true`, which 关卡设计调研's bots read (Baseline flags);
  - stale comments fixed: Game `OnDoorPulled`, the pull step and `BeginUnlock`; DoorShot `UnlockStepIn` and the pull branch; MapWorld `DoorHandleTurned`, `JoltLeaf` and `NearestClosedDoorForTools`;
  - tests: `RelayRipsHeldLeaf` (6 checks, mutation-proved), the navigation rule `breaksFromSwingSideLatched == 0`, DoorShotTests `PullBranch`.
- **MAP_GENERATION.md** states the same rules: every unlock is a push, the Relay bursts a shut door away from itself, and the autopilot's door case 3 is "unlock (leaf side)" (frames `NN_door_unlock_leafside_tNNN.png`).
- **Checks on the landing:** interaction 190/190, Relay navigation 60/60, DoorShotTests 245/245, `-autopilotDoors` 2554 PASS (the leaf-side unlock is a push); Roslyn macOS + iOS on main.

---

## C14 on phones · Keys are taken on purpose (look + tap)

**Status 2026-10-22:** the touch part is in main (`FrontRooms3DGame.Mobile.cs` handheld block, the touch playtest). It is inert until 关卡设计's one line `map.KeyPickupNeedsE = true` lands in `FrontRooms3DGame.cs`. A12 landed at 15:11 without it; 关卡设计 lands the line last in its post-Alpha chain (after C22), as a `git apply` on the final Game.cs. It applies clean on Game 3b8f1cfd and was verified with A12 in the clone `W/proj_caught` (15:2x). Until it lands, phones keep walk-over keys.

**Decisions:** Red, 2026-10-21, in the 系统设计 chat: "系统设计这边也全部按推荐（包括更正）" (C14 = look + E for every key; phones once the tap can target a key). Red, 2026-10-22, in the 交互设计 chat: "接着做下一项：手机上看着钥匙点按就能拿。"

### The rules

1. **USE:** with the dot on a key, USE says TAKE; a press takes it through `UseDoor` → `map.Use` (`KeyTaken`).
2. **Tap on the key itself** (Apple HIG direct touch), with the dot anywhere: `HandleMobileLookTap` asks `map.KeyOnRay` first (a key is a trigger, which the solid raycast ignores), then `AimCast` for doors.
3. **Finger target:** when nothing usable is under the finger, a key within 22 pt of the tap is taken. Two rings of 8 rays at 11 and 22 pt give Apple's 44 pt minimum.
4. **Same road as E:** a shot that takes USE swallows the tap.
5. **Walking over a key leaves it** (as on desktop since 10-21).

### Verification

Package `~/FrontRoomsInteractionWork/keytap/package/` (KEYTAP_CONTRACT.md). With the line: touch playtest 83/83 in `W/proj_keytap`, 91/91 in `W/proj_broken` (run b3). On main today the key-tap steps skip with a note.

---

## C11 on phones · A broken door: USE says BROKEN

**Status 2026-10-22:** in main.

**Red's request (2026-10-22, in the 交互设计 chat):** "做下一项：手机上对着被撞坏的门时，USE 按钮显示门已经坏了。" The strings were already decided (C11, Red 2026-10-22: "the phone verb is BROKEN"; `research/desktop_ui/FIX_CARD_VL217.md` §B).

### The rules

1. **USE's verb comes from the map's `AimKind`** (H4 in `research/computer_ui/30_crosshair_grammar.md`), never from the prompt's words: Open, Shut, TakeKey → TAKE, Locked, Broken, Glass / GlassTap → hold. `LockedHaveKey` keeps OPEN until the A22 strings land (then UNLOCK).
2. **Finding the broken door:** `Describe` gives a broken door no prompt, so `UpdateAim` leaves `aimed` empty. When nothing usable is aimed (and no close-up target), the handheld block casts the same base-eye ray (`AimCast`, within reach), and only a broken door counts there.
3. **It looks like LOCKED** (both refuse): the verb in muted ink on the solid disc, the ring at 30 %. A press never fills yellow; the ring flashes to full paper.
4. **A press, or a tap on the leaf, is the won't-shut try:** `UseDoor` → `map.Use` → `UseResult.Broken` + `DoorBrokenTried`. There is no door verb and no Relay noise, and the map's 0.55 s guard (`BrokenDoor.Duration`) drops a repeat. A key under or near the finger wins over a broken door. If a later Game.cs aims at broken doors itself (游戏视觉's KeyHud wiring does), `UpdateAim` makes the try and the handheld block does not.
5. **The answer** comes from the map's event, so it obeys the same guard:
   - one soft knock (Gameplay channel, soft 0.6) at +90 ms, duller than the locked rattle's two rigid jolts;
   - USE swings once round its top point, like the leaf on its hinge: B·4's won't-shut curve (Red 10-14), 4° in 90 ms, then 2.6 Hz with damping 0.3, still by 550 ms, only for the door USE names;
   - LOCKED keeps its sideways shake. Reduce Motion: no swing.
6. **Still to come (游戏视觉, after the Alpha):** the crosshair's B·4 door glyph and the BROKEN / WON'T SHUT words under the dot, on both platforms.

### Verification

VL353 (Figma `3520:7362`), re-shot on main 5acc5147 + this landing: touch playtest iPhone 85/85 and Android 20:9 85/85, with 7 broken-door checks. Desktop autopilot 2554 PASS, 0 errors, the same start timings, no touch line in the log. Roslyn: 0 errors for macOS and iOS.

---

## X2 on phones · Hints live on the controls, not on a card

**Status 2026-10-22:** in main (20:1x). Step 1, M1, landed jointly at 17:3x: 关卡设计's Game.cs side and my Mobile.cs hunk took the calm card out. Then came 平面视觉's phone HUD hunks (Game a2e212ef, 938b0ee9), the Bayon "·" fallback (游戏视觉, Bayon-Regular.ttf.meta c68a3a3b), and X2 itself: the Mobile.cs handheld block and the touch view, controls, sprites and playtest driver.

**Why.** The phone used to explain itself with the desktop's calm-hint card: a dark card at the bottom of the screen with a sentence about the stick. It covered the room, it was the only dark card left in the HUD, and it told the player the slow gait's rule once, far from the thumb that uses it. Phones keep a rule desktop does not have: the slow gait is silent to the Relay (TOUCH_CONTROLS §2.1). X2 teaches that rule where it happens, on the stick, and lists the controls on the title and pause screens.

**Decisions:** the spec `~/FrontRoomsInteractionWork/x2/X2_PHONE_HINTS_SPEC.md` v3.3 (5996e632), reviewed by 总控 (v1 → v3), approved to build by 教程设计 (v3.1, 2026-10-22 12:2x), strings signed by 叙事设计 (SLOW · UNHEARD, 10:0x: on the condition that the creep stays silent in any shipped hunter), type and the Figma board `3564:7362` signed by 平面视觉 (~15:20). The calm card's removal lands with 关卡设计 as M1 (one joint landing).

### The rules

1. **No calm-hint card on phones.** The phone hint strings and `CurrentCalmHint` are gone (M1). An empty hint hides the context card, so nothing dark is drawn at the bottom.
2. **One legend on the title and the pause screen**, word for word, IBM Plex Mono 11 caps (iPad 12), glyphs 22 pt centred on the caps:
   - row A: MOVE · DRAG · LOOK · SLOW · UNHEARD · PAST THE RING · RUN (RUN BUTTON in BUTTON mode);
   - row B: USE · DOOR · HOLD USE · BREAK GLASS.
   Ink on the pause frost; on the title, paper with the 1 pt keyline. The title lockup is TAP TO START (Bayon 17 paper, keyline, no chip) centred at master y 306, row A's cap top 16 pt under its baseline, row B a glyph box + 8 pt lower.
3. **The stick's label slot** carries one word at a time, by priority: WINDED (paper) > the running RUN (yellow, STICK mode only) > the RUN preview (paper; STICK mode, thumb ahead between the ring and the line, while it still teaches) > SLOW · UNHEARD (paper, both modes, while it still teaches). Every word is Bayon 17 with the keyline and no chip.
4. **Handover:** a higher word cuts the current one at once and fades in over 0.14 s; an equal or lower word (or none) waits for the current word to fade out (0.10 s) where it stands; the preview becomes the running RUN in place (the colour turns yellow, no fade). SLOW · UNHEARD shows after 0.25 s of continuous Slow and leaves after 0.20 s without, so walk starts never flash it.
5. **Where it draws** is decided at touch-down: above the thumb if the word's rectangle, swept over every thumb position it can show at, clears the screen edges and insets, the HUD's top band, key line and captions, the pause button and (BUTTON mode) the RUN button; otherwise hung under the ring (cap top at origin − 60·Scale − 14, fixed); otherwise hidden for that touch. The x is never clamped.
6. **The teaching words retire.** SLOW · UNHEARD after 1.5 s of counted creep (Slow, moving ≥ 0.5 m/s, in play, not winded) while it shows, and only once the Relay has been released this run. The RUN preview after the first real crossing of the run line or 4 s shown in all (the clock sits beside the flags and restarts when the flag is cleared). The flags are PlayerPrefs `FrontRooms.Touch.Taught.Slow` / `.Run`, saved at the next pause or menu, or when the app is paused. Settings › TOUCH › STICK HINTS (ON / OFF) shows whether a word the current mode can show still teaches; ON clears both flags, OFF sets both.
7. **Name clash:** INTERACTION ASSIST's planned value SLOW is renamed STEADY, so SLOW means only the gait.
8. **Step 2, in 关卡设计's file (Game.cs):** the glass `Flash()` line loses its dark card and yellow rule on phones too (A6): paper with the keyline, centred, sitting on the slot's bottom edge 29 pt up, so a second line grows upward. Phones break the glass flash before TO (平面视觉; the words are unchanged).
9. **The phone HUD under the dot** (same hunk, 平面视觉 2026-10-22): the dashes are 20 × 5 on a 25 pt pitch and the hold bar is 100 × 3 (desktop's sizes at the ×0.85 ramp). The caption card hangs from a fixed top 66 pt under the dot and grows down, 10 + 20 × lines tall. So it stays 5.5 pt under the dashes on every aspect, and two lines end at least 7 pt above a two-line flash (below about 8 pt the instruction reads as a third caption line). Pinned at bottom 99 and growing upward, one line touched the dashes and two covered them.

### Verification

Touch playtest run land3 in `W/proj_x2land` (main after M1 + the Bayon fallback + Game 938b0ee9 + X2, the files that landed): iPhone 16 Pro 153/153, Android 20:9 153/153, iPad 11 153/153. Roslyn on main: 0 errors for macOS and iOS. Desktop autopilot 2554 PASS (ended by time; same maze and EXIT as main; no handheld line in its log). VL415 (the stick's words, Figma 3616:7760), VL416 (title, pause, no calm card, 3616:7771) and VL417 (the phone HUD: sizes, captions, flash, 3616:7782) compare each build frame with the signed board `3564:7362`; the spec masters in `2528:5403` were updated to the build the same day.

---

## EXAMINE on phones · Close-ups by touch

**Status 2026-10-22:** T1–T7 of the touch contract (`research/inspect/contracts/touch_inspect.md`) in main (T1–T5 21:10, T6/T7 after). C7 is in main since 2026-10-24 (the zoom works on the desktop and on touch; landed by 交互设计 while 关卡设计 is stopped). The region heads arrived with 游戏视觉's inspect_regions (2026-10-24 12:04); a head that its region's first line repeats is said once (平面视觉). Open: the object moves into the left 64 % when the panel opens once 游戏视觉 adds a reframe. T1–T5 were built by 交互设计 on account B (20:2x–20:31), verified and landed on account A.

**Decisions:** the EXAMINE design (`research/inspect/10_design.md`, 游戏视觉) and 平面视觉's G10 (`research/desktop_ui/EXAMINE_TEXT_G9_G10.md`): touch words, not new glyphs; READ as the phone verb for plans, screens and signs (FIX_CARD §B); BACK on the USE disc, moved to the lower right.

### The rules

1. **Open by touch, as by E:** a tap on the target opens it through the game's own gate (`FrontRoomsInspect.Find` → `CanShowInspect` → `CanPressInspect`); aimed at it, USE says READ (EXAMINE on an object, WATCH on the playing station TV, A44, PEEK on a door's glass within 1.0 m of a shut leaf, C36) and a press does the same. The open is felt: one light tick.
2. **A close-up has one control:** USE becomes BACK at the lower right, clear of the framed plan and the transcript panel's space; the stick, pause and RUN button fade out; no frost.
3. **Three ways out:** BACK, the left-zone pull-back (the desktop S) and Android Back.
4. **Look and zoom like a photo:** drag to look, pinch to zoom (continuous). One more tap shows the content alone, full bleed, with none of the room around it and no controls, and one more (or Android Back) goes back (Red 2026-10-30). The tap that opened a close-up never counts (0.25 s). The right mouse button, a left click and RT do the same.
5. **Desktop gets the same zoom:** the wheel steps it (one step per gesture), the right button toggles it (with C7).
6. **Text on a phone, on request:** a close-up with a transcript offers TEXT in the pause slot; it opens a reading panel at the right 36 % of the safe area for that close-up only. A drag on the panel scrolls it; heads, lines and glow lines follow 平面视觉's G9.
7. **Only reading pauses (A43, Red 2026-10-30):** a close-up with more than one line to read stops time and offers TEXT. Any other close-up runs live, with the same controls and no TEXT. The pull-back that leaves it is one move: its finger stays on the stick and walks on backwards, as a held S does on the desktop. A reading close-up keeps the C25 latch. No close-up has a pause button on any platform: BACK or Esc leaves, then the pause.
8. **A close-up faces its target square on (Red 2026-10-30):** from any approach the prompt allows, the camera ends on the face's normal, at the face's height. It leaves the normal only when the straight path is blocked (±20°). The way back turns further, so its rotation takes longer in proportion (the old peak of a 35° swing). The station TV keeps its traditional angle (Red 2026-10-30); its full view is square on.
9. **A terminal is read by touching its picture (TT1′):** a tap moves the bar, a tap on the lit item opens it, a swipe pages, and soft keys sit in row 25. BACK leaves; Android Back steps back and leaves from MAIN. The rest of the screen keeps its close-up roles.

### Verification

T6/T7 runs r2 (2026-10-24, rebased onto main after the iPhone Duo + corners landings, clone W/proj_t67): touch iPhone 152/158, the 6 failures all in the broken-door block, whose code the package does not touch (today's map hands the stand an edge-on leaf the crosshair loses; the desktop prompt is empty too; followed up separately); EXAMINE focus iPad 39/39, Android 41/41, Duo outer 41/41 (real corners + camera). On the 10-22 main: iPhone 151/151, Android 151/151, iPad 148/148, desktop autopilot 2554 PASS. T1–T5: runs g1 + h1, 2026-10-22, on main after X2 (Game 938b0ee9) + this landing, without 关卡设计's C7 (the zoom then offers no step, so the pinch and double-tap checks skip): touch iPhone 16 Pro 141 / 141 (EXAMINE 10 / 10), and again EXAMINE-only on main after 游戏视觉's placard_phase0 (21:03): 10 / 10; desktop autopilot 2554 PASS; 游戏视觉's FrontRoomsInspectPlaytest 116 passed, 0 failed. With C7 simulated (W/proj_ex_c7) the EXAMINE checks were 12 / 12 on iPhone, pinch and double tap included.

---

## The pause is the settings sheet (Red, 2026-10-24: desktop, then phones)

`Esc` opens the settings sheet directly; there is no PAUSED card any more, and leaving the sheet (`Esc`, RESUME) resumes the run. END RUN (and `R`) goes back to the title at once (Red, 2026-10-30: "在回退标题前不用确认一下"; until then it was RESTART, which asked once). The card's controls legend became CONTROLS › KEYBOARD & MOUSE, the key map (§ Key map below; HOLD E was already the BREAK GLASS row); O SETTINGS is gone. Phones too (Red, same day: "手机页直接进设置…"): the pause button opens the sheet; RESUME (the old BACK) and END RUN sit in its top-right corner; END RUN goes back to the title at once since 2026-10-30 (from 10-24 it asked END THIS RUN? with CANCEL · RESTART and QUIT TO TITLE); Back from the sheet resumes; the touch legend is CONTROLS › GESTURES. The caught card's TRY AGAIN is the retry everywhere. Details: `DISPLAY_SETTINGS.md`, `TOUCH_CONTROLS.md` §2 and §6.

## Key map: CONTROLS › KEYBOARD & MOUSE (desktop, 2026-10-29)

Red, in the 交互设计 chat (10-29): a mapping graph for keyboard and mouse, researched against current AAA games, as CONTROLS' second-level page, in the settings type and grid; then "同时在这个界面里，应该可以让玩家可以自己remap键位，也应该有相应的 motion design 候选".

- **Where:** CONTROLS › KEYS holds KEYBOARD & MOUSE, whose keycaps preview the walk, SPRINT, SLOW and USE as bound, then (since 2026-10-31) CONTROLLER (§ CONTROLLER map below), then BREAK GLASS. Enter, →, a click or a pad's A opens a row. The four read-only key rows are gone: the keys are said once, on the map.
- **The page** (`Input/FrontRoomsKeyMapView.cs`, hosted by `FrontRoomsDesktopSettingsView`): a keyline keyboard (tenkeyless, arrows) and mouse in columns 1–8, the breadcrumb CONTROLS / KEYBOARD & MOUSE where a section header sits, the chosen action's explanation in columns 9–12, BACK and DEFAULTS in the corner. Keys in use are paper, free keys a 25 % keyline, the chosen action yellow (focus). Each action is a Bayon 20 word with a Plex Mono 13 note and a 1 px leader through the key gutters. Fixed actions carry a padlock: SETTINGS (Esc), START (Space or Enter on the title), the arrows' MOVE, ZOOM STEP (the wheel), LOOK (the mouse). A changed action carries the settings' changed dot. The keys in use are read from `FrontRoomsInput`, never from a picture of the defaults.
- **Choosing:** arrows or W A S D move to the nearest action that way; the mouse chooses by hover. Esc or BACK returns to CONTROLS. A pad works the page too (since 2026-10-31): the d-pad or the left stick chooses, A changes, X puts the chosen action back, Y is DEFAULTS, B goes back (§ Pads on the desktop sheet).
- **Remapping** (`FrontRoomsInput` Bind API): Enter or a second click on the chosen action listens for a key or mouse button (left, right, middle, side buttons); listening starts once the opening press is released, Esc cancels, and while listening the game reads no input (`SuspendGameplay`), so the key being bound does not also restart or pause. MOVE asks for FORWARD, BACK, LEFT and RIGHT in turn. Esc, the wheel and the mouse look are never bound; the arrows (MOVE), Right Ctrl (SPRINT; Right Option on Apple keyboards), Right Shift (SLOW) and, since 2026-10-31, LEFT CLICK (ZOOM: a left click is the close-up's full-view tap since 10-30 21:38, so the map draws it in use and only ZOOM may take it) are locked second keys, so the walk, the run, the slow walk and the full view can never be lost. A key another action holds is asked about first: SWAP WITH END RUN? (Enter swaps, Esc cancels; both keys outlined). A swap never hands over a locked key (2026-10-31): with ZOOM on LEFT CLICK (or SPRINT on Right Ctrl), a key USE holds is not offered and the note says LEFT CLICK IS ZOOM'S, and a one-action reset sends the other action to its own default instead. Esc cancels at once, even before the opening press is released. Backspace puts the chosen action back to its default; DEFAULTS (or Delete) asks first, then puts every key back. Saved at once in PlayerPrefs `FrontRooms.KeyBindings` ("Use=<Keyboard>/f|…"). A saved key that a newer default now uses (2026-10-30: Left Ctrl for SPRINT, Left Shift for SLOW) goes back to its own default when the keys load, and the save is rewritten; a swap the player made (E and R traded) stays, and a saved key that is now locked (Right Ctrl, Right Shift, LEFT CLICK) is ignored, once, and the save is rewritten without it. That is the LEFT CLICK migration of 2026-10-31: from 10-29 the capture took LEFT CLICK for any action (the 10-29 snapshot builds have the page), so a player who put USE (or any action but ZOOM) on it finds that action back on its default key after this change. A saved entry under a name the game does not write (a number, an unknown target) is skipped. The close-up's step back follows MOVE BACK. While a map page is open the END RUN key does nothing (`FrontRoomsInput.SuspendRestart`, 2026-10-31): R pressed while browsing the map used to end the run at once; the sheet's END RUN button still does. The capture's words (ESC IS FIXED, SHIFT IS SLOW'S, the swap sentence) go through the language tables like the rest of the page.
- **Prompts follow the bindings:** `DisplayPrompt` names the bound USE key on the desktop ("F  ·  OPEN DOOR", HOLD F, TAP F, F TURN OFF); the BREAK GLASS row reads HOLD F / TAP F; the sheet's key line names the bound END RUN key. Key names are the player's keyboard's letters (physical keys, AZERTY shows A on Q's key) and words where Bayon has no glyph (UP, COMMA, LEFT CLICK).
- **Labels follow keys:** each label place belongs to a default key, so swapping E and R swaps the USE and END RUN labels and both leaders stay straight; a key with no place of its own keeps its label and gets a leader routed by A* through the gutters, around every keycap, label and other leader.
- **SPRINT, SLOW and END RUN** (Red, 2026-10-30, Q9/Q10: "电脑版要加慢走，目前整个游戏的系统需要三端保持一致，在电脑版慢走的逻辑是按下shift触发，然后在回退标题前不用确认一下，奔跑时目前可以只能向前奔跑", then "按住 Ctrl 奔跑"): hold Shift is SLOW, the walk the Relay never hears (the phone's SLOW · UNHEARD), labelled in SPRINT's old place with the note HOLD · UNHEARD; hold Ctrl is SPRINT, forward only, labelled under the board like START with HOLD · FORWARD ONLY; the old RESTART is END RUN (note STRAIGHT TO THE TITLE): in the pause it goes to the title at once, and on the caught card the same key is TRY AGAIN. Code: `FrameSnapshot.SlowHeld` (the constructor's last parameter), `FrontRoomsInput.SlowHeld`, action "Slow" on Left and Right Shift, SPRINT on Left and Right Ctrl (on Apple keyboards Right Option stands for Right Ctrl since 10:57, `FrontRoomsInput.AppleKeys`; the pad kept LB and L3 then and had no SLOW button: for its buttons today see § The page and the pad's buttons as they are now), `Bind.Slow` after SPRINT on the map. The CONTROLS row previews W A S D CTRL SHIFT E; the sheet's button and key line say END RUN.
- **Operating-system shortcuts on Ctrl** (no code; noted for Red): on macOS, Ctrl + ← / → switch Spaces, Ctrl + ↑ opens Mission Control and Ctrl + ↓ App Exposé, even over a full-screen game, so running on the locked arrows with Right Ctrl leaves the game; Ctrl + click is a right click (only matters if the left button is ever bound). On Windows, Ctrl + Esc opens Start (running, then Esc to pause). In a browser (the WebGL build), Ctrl + W, Ctrl + T and Ctrl + N belong to the browser and cannot be blocked outside full-screen Keyboard Lock, so running forward with Ctrl + W closes the tab on Windows and Linux.
- **Motion** (the recommended candidates of Figma lane KEY MAP · MOTION): A1 the row's keycaps travel to their keys (240 ms OutCubic), the board fades in, leaders draw (120 ms, 24 ms apart) and labels rise 8 px; B1 the focus bar slides (160 ms); C1 the key being changed empties to a yellow keyline (120 ms) and its note pulses at 1 Hz; D1 the new key settles (0.92 → 1, 100 ms OutBack) and its leader is drawn again (160 ms); D2b a taken key is asked about before the swap. Reduce Motion: fades only. **Since 2026-12-20 C1 is gone:** listening, the question and a change look as § The page and the pad's buttons as they are now says, on this page too.
- **Research** (subagent report 10-29, sources on PCGamingWiki): only Assassin's Creed Shadows draws a keyboard and mouse in game ("Default Controls Preview", a second-level row under Customize Controls); Silent Hill 2, Resident Evil Requiem, Monster Hunter Wilds, The Last of Us Part I and others use lists with a padlocked Esc; conflicts are asked about (Swap / Cancel), required actions are never left unbound, Esc is never captured, prompts must follow the bindings (Xbox Accessibility Guideline 107).
- **Figma:** section 3688:7842, lane KEY MAP: K1 3743:8453 (CONTROLS with the row), K2 3744:8 (the map), K2b 3749:41 (a fixed action), K3 3749:293 (capture), K4 3749:545 (the swap question), K4b 3749:797 (swapped); lane KEY MAP · MOTION 3756:18: A1–A3 open, B1–B2 choose, C1–C3 capture, D1–D2b commit (A1, B1, C1, D1 and D2b are built). VL472 3762:8543. The SPRINT / SLOW / END RUN frames were brought up to the build on 10-30 at 11:25 (VL473 3784:8666). The CONTROLLER page has no Figma frames yet: 交互设计 draws them from the built page after the landing, and 平面视觉 audits the type.
- **Tests:** `Editor/Input/FrontRoomsKeyBindingTests` (96 checks since 2026-10-31: names, checks incl. the Ctrl and Shift locks, assign, swap, persistence, step back, resets, suspension and SlowHeld, saved keys from before the 10-30 defaults, both keyboard layouts; then the pad targets' defaults, Xbox and PlayStation names, locks, swaps, resets and saves beside the keys', LEFT CLICK and its migration, the legend helper and SuspendRestart, and locked keys kept out of swaps and resets). The run pins English and the pad's names itself (`FrontRoomsInput.PlayStationPadOverride`, `FrontRoomsLanguage.PreviewForTest`) and reads the legend's letters as the keyboard in use prints them, so it reads the same from the menu with a pad paired, an AZERTY keyboard or the Editor in another language. The desktop capture states K1–K7 in a clone harness (W/proj_t12), with P1–P7 for the CONTROLLER page to add (a virtual pad added for them).

## CONTROLLER map (desktop, 2026-10-31)

Red, in the 交互设计 chat (10-31 16:39): "然后我需要你吧键盘/手柄映射页加上语言选择页面做完，然后合并到主游戏包里". The keyboard page was built on 10-29; the CONTROLLER half of Red's 10-29 references (a controller callout diagram, reWASD's gamepad screen) was not. Decisions taken by 交互设计 (Red may still change them): D-K1 map and remap, with the keyboard page's rules; D-K2 Mac, Windows and WebGL now, iPhone and iPad as wave 2; D-K3 the built motion (A1, B1, C1, D1, D2b) reused.

- **Where:** CONTROLS › KEYS › CONTROLLER, the sibling of KEYBOARD & MOUSE. Its caps preview USE, SPRINT, BACK, ZOOM, SLOW and PHONE as bound, named as the pad in hand prints them (with the defaults of 2026-12-20 A LS B RT LT Y; CROSS L3 CIRCLE R2 L2 TRIANGLE on PlayStation). The breadcrumb reads CONTROLS / CONTROLLER.
- **The page** (`Input/FrontRoomsKeyMapView.cs` with its pad part `FrontRoomsKeyMapView.Pad.cs`): the keyboard page's drawing system, type, leaders, padlocks and motion, on a keyline pad (front view, shoulders and triggers above): a 25 % keyline body with grips and stick wells; sticks, face buttons, VIEW, MENU, shoulders and triggers as masks; the d-pad as four keycaps. Face buttons read A B X Y, or ✕ ○ □ △ drawn as keyline glyphs on a PlayStation pad; shoulders and triggers read LB RB LT RT or L1 R1 L2 R2 (`FrontRoomsInput.PadName`). Labels sit in a left column (SLOW, SPRINT, MOVE, ZOOM STEP; SPRINT and MOVE share the left stick), a right column (ZOOM, PHONE, BACK, USE, LOOK; B is BACK, not STEP BACK, which the body doors' STEP BACK · SHUT DOOR uses for walking backwards) and over MENU (SETTINGS); every default leader is one straight 1-unit line onto a control's middle row or column, but for the two on the left stick: SPRINT's meets its cap over the middle row and MOVE's under it (on a handheld MOVE keeps the middle row and SPRINT's bends once).
- **Fixed** (padlocked): MENU (SETTINGS: pauses and goes back; never bound), the left stick's tilt (MOVE; under half a tilt is the slow walk the Relay cannot hear), the right stick's tilt (LOOK), the d-pad's up and down (ZOOM STEP). VIEW is PHONE's locked second button. A stick's click is a button like any other: L3 was SPRINT's locked second button until 2026-12-20 and is its default now. START (A or MENU on the title) is fixed in code and said in SETTINGS' explanation. The menus keep their own buttons whatever the bindings: A chooses, B goes back, X resets, Y is DEFAULTS, LB/RB change tab.
- **Remapping** (`FrontRoomsInput` Bind API, pad targets `PadUse`, `PadSprint`, `PadBack`, `PadZoom`, `PadSlow`, `PadPhone` after the keyboard's): A (or Enter, or a second click) on an action listens; listening starts once the opening press is released and takes pad buttons only (A B X Y, LB RB LT RT, LS RS, VIEW, the d-pad); MENU or Esc cancels at once. A button another action holds asks SWAP WITH X? (A swaps, B cancels), unless the swap would hand over PHONE's VIEW: then the note says VIEW IS PHONE'S and nothing changes. X (or Backspace) puts one action back; Y (or Delete, or DEFAULTS) asks first, then puts every pad button back and leaves the keys alone, as the keyboard's DEFAULTS now leaves the pad. Saved at once in the same PlayerPrefs key, `FrontRooms.KeyBindings`, under the new names ("Use=<Keyboard>/f|PadUse=<Gamepad>/buttonWest"); the keyboard's entries are written as before. A saved button on MENU, on a stick's tilt, on the wrong device or on PHONE's VIEW is ignored when the keys load (and the save rewritten), and one that clashes with a default goes back to its own default. Without a pad, the page still shows the map; A, Enter or a second click says CONNECT A CONTROLLER on the chosen action and does not listen (in a browser PRESS A BUTTON: the Gamepad API shows a pad only after one of its buttons is pressed). A pad unplugged while the page listens or asks ends the capture (nothing changes) with the same words.
- **Free by default:** X, LB, RB, RS (R3) and the d-pad's left and right (LB since 2026-12-20; LT is SLOW's since 2026-12-11). Y is PHONE (A90, Red 2026-12-06 13:25:07: Y raises and lowers the phone in place of RB; rebindable since 2026-12-11) and VIEW its locked second button; the page draws PHONE beside Y from the bindings. LB and RB page the raised phone's screens and yield that to any action bound to them. In a close-up Y is only the phone's: TEXT on an iPhone or an iPad is on SLOW's button.
- **Names:** with no PlayStation pad the names are Xbox's (MFi and others too), the stick presses LS and RS (L3 and R3 on PlayStation); a Nintendo pad's buttons as that pad prints them (B south, A east; since 2026-11-03). A DualShock 4's select button is SHARE, a DualSense's CREATE. The names come from what the device reports: under Steam Input, and in a browser (WebGL), a PlayStation pad usually reports as a generic pad and is named A B X Y. Names that are words (LEFT STICK, CROSS, VIEW) follow the language since 2026-12-11; letters and marks (A, LB, LS, L3) stay as printed.
- **Two pads:** the last pad used is the one named, read by the menus and captured (`Gamepad.current`); a press on the other one makes it current, and the board's names follow at once.

### The page and the pad's buttons as they are now (Red, 2026-12-20; built 2026-12-24)

This supersedes the older lines wherever they differ. Two parts, one landing:

- **The states.** Red could not tell the cursor, the listening and the swap question apart, and picked 「B 原地（推荐）」 out of three mock-ups. They hold on this page, on the desktop and in a handheld's CONTROLLER row, and on the desktop's KEYBOARD & MOUSE (a handheld's keyboard has a list of rows, `FrontRoomsBindCapture`).
- **The buttons.** Red's yes to the new default layout: 「同意推荐」 (the sheet: `~/FrontRoomsInteractionWork/pad_remap/sheets/06_part2_layout.jpg`).

**The states, in place**

- **One yellow fill on screen is the cursor.** While the cursor is inside the map, the open row's bar is a 2 px paper bar; it is the yellow bar again once the row itself has the focus. The open tab keeps its yellow.
- **A fixed action is never a stop.** The cursor, the pointer and a tap pass over it and its words read quieter; the padlock stays. On an iPhone, whose labels have no note line, a tap on one shows its note for a moment.
- **What A does stands in the cursor's bar:** A CHANGE here, ENTER CHANGE on the keyboard page.
- **Listening** turns the label into a dark socket in a breathing accent frame, with [now] → [?]. The rest of the map dims, and on the desktop the sheet round it too. On this page the free controls stay lit, outlined and named (FREE X LB RB RS ← → by default). MENU (Esc) cancels. There is no countdown: B's mock-up drew a draining line, but games of 2024 to 2026 run none, so it was dropped.
- **A taken button** frames its owner as well and asks SWAP WITH X? under the socket. Its two answers, SWAP and CANCEL, can be clicked or tapped; a click anywhere else answers nothing, and on a handheld a tap anywhere else cancels. No frame and no question ever stands on the two controls it is about: where the page is narrow the glyphs move up beside the action word, then shrink, then take the note's line; the question looks for a place under and over the socket, then under and over the owner's frame, then beside.
- **After a change** the label shows [old] → [new] for 2 s, a swapped owner its own. Then a dot stays on every label off its default. The cursor stays on the action.
- **The drawing never moves with a state:** it is placed by its labels at rest. On an iPad or an iPhone Duo, whose list the labels fill, a swap that sends a long note to the other column slides the drawing there in 0.22 s (at once under Reduce Motion).

**The pad's default buttons** (Xbox names; other pads by place: LB is L1 or L, LT is L2 or ZL, A is CROSS or a Nintendo pad's lower button). New in bold.

| Button | On foot | Phone up | Close-up | Terminal |
|---|---|---|---|---|
| Left stick | MOVE; under half tilt, quiet steps | the quiet walk | – | moves the bar |
| Left stick clicked (LS; L3 on PlayStation) | **SPRINT** | **puts the phone away and runs** | – | – |
| Right stick | LOOK | LOOK | turns the view | – |
| LB | **free** | **the screen before** | – | the page before |
| RB | free | the next screen | – | the next page |
| LT | SLOW, held (SLOW · TOGGLE: pressed) | – | **TEXT** on an iPhone or an iPad | **TEXT**, where a handheld offers it |
| RT | – | – | ZOOM: the full view and back | – |
| A | USE; held, it breaks glass | places a stamp, opens an item, leaves the reader | leaves | selects |
| B | BACK out of a camera shot | back | leaves | back; from MAIN it leaves |
| X | free | the next stamp | – | leaves |
| Y (VIEW too, locked) | PHONE | puts the phone away | PHONE, once the plan is stored | PHONE, on the stored FLOOR PLAN |
| MENU | the pause | the pause; in the reader, back | leaves | leaves |
| D-pad up, down | – | map zoom, lists, the reader | ZOOM STEP | moves the bar |
| D-pad left, right | free | the floor below, above | – | moves the bar |

The menus' buttons did not change.

**How the click runs** (`FrontRoomsInput.ReadGait`)

- One click runs; nothing is held down. It counts if, within 0.25 s, the stick points ahead (within 70°) at half tilt or more and the player has breath, wherever the stick was when it was clicked: backing off, strafing or at rest.
- The run ends when the tilt eases under half, on a stop, a move sideways or back, no breath, the phone coming up, a close-up, a SLOW press, a hiding spot or a new run. A second click while running does nothing, so a thumb clicking in a panic never ends its own escape. For the same 0.25 s after a click the stick may dip under half tilt and come back: pressing a stick in makes it wobble, and that wobble costs no run.
- A click that starts no run is still RUN's press for its frame, so a raised phone goes away (A79).
- HOLD and TOGGLE (the SPRINT row) are for keys and for any button SPRINT is moved to. A TOGGLE run begun on a pad's button also ends under half tilt, once it has run.

**What moved from where**

- SPRINT, from LB to the left stick's click. LB is free on foot.
- L3's lock is gone. It was SPRINT's second button, held; on a default button a lock only undid the swap a player asked for.
- With the phone up, LB goes from "put it away and run" to the screen before. LB and RB both wrap, and both in one frame do nothing.
- TEXT on a handheld, from Y to SLOW's button, wherever SLOW is moved: Y opened the phone from a stored plan, so a pad never reached the words there. In a terminal the press is dropped when SLOW's button is one the terminal reads.

**Names.** A stick's click is drawn as the stick's cap with a press mark over its name (LS, RS; L3, R3 on PlayStation). Where only words can stand, the title and pause legend, it reads CLICK LS.

**Saves.** Defaults are not saved, so every tester on the defaults changes at once. Only the buttons a player moved are saved. Those stay; a button still on its default moves with the defaults, in a partly changed layout too (ZOOM moved, SPRINT untouched: the run is the left stick's click now and LB is free). A SPRINT moved off LB stays where it is and loses the L3 it also had.

## Pads on the desktop sheet (2026-10-31)

The desktop settings sheet (Mac, Windows, WebGL) reads a pad the way the touch sheet does (§ Pads and keyboards on phones and iPads; Red 10-30: "三端保持一致"). `FrontRoomsInput.ReadPadMenu()` gives each frame's menu input: the d-pad or the left stick past half a tilt as arrows (again after 0.35 s, then every 0.12 s), A = Enter (and, as on the touch sheet, A on a GRAPHICS row with a picture opens its preview), B = Esc (back one level, and from the sheet's top it resumes), X = Backspace (the focused row or action back to its default), Y = Space on GRAPHICS (PREVIEW) and DEFAULTS on a map page, LB/RB = Q/E (tabs). MENU stays the pause key: it opens and closes the sheet and goes back from a page. The touch sheet takes the same X and Y since the same day.

- **Presses that do not leak:** a direction already held when the sheet opens (a walk carried into the pause) waits for its release, so pausing mid-walk never steps QUALITY or moves the focus; the press that resumes or ends the run (A or Enter on RESUME or END RUN, B at the top) is swallowed for the rest of that frame (`FrontRoomsInput.ConsumeFrame`), so A on RESUME never opens the door ahead or breaks the glass, and B never cancels the shot the pause came from; a d-pad direction being bound on CONTROLLER never repeats into the map once it is bound (`HoldPadMenu`).
- **Choosing on CONTROLLER:** ↑ ↓ stay in a column and ← → cross to the other one (each label is read at the edge its column hangs from, not its centre).
- **Pad words beyond the hint line:** the tab row's keycaps read LB and RB (L1 R1), the GRAPHICS picture's line Y  PREVIEW and the full-screen preview's line B  BACK while a pad is in use.
- **The corner:** ↓ past the last row moves the focus to RESUME, ← → reach END RUN, ↑ goes back to the rows, and A or Enter presses the focused button (yellow with its word in ink, as the touch sheet's chips). Space never does: on GRAPHICS it is PREVIEW, and END RUN asks nothing, so a Space meant for the preview must not end the run. The keyboard's arrows do the same now, so ↓ at the last row no longer wraps to the first (and ↑ at the first stays there).
- **Words follow the device in use** (`FrontRoomsInput.PadInUse`: a pad's stick, trigger or button makes it the pad; a key, a click or a mouse move makes it the keyboard again): the sheet's key line, the map pages' hint lines and the detail column's key lines name pad buttons while a pad is in use, and the prompt under the dot does too: A · OPEN DOOR, B · BACK, RT · CLOSER, RIGHT STICK · TURN, with the buttons as bound on CONTROLLER. The BREAK GLASS row reads HOLD A / TAP A.
- **For other lines' legends** (notes sent 2026-10-31): `FrontRoomsInput.ControlsLegend()` builds the T5 line for the device in use with the player's bindings (exactly `WASD  MOVE    MOUSE  LOOK    CTRL  SPRINT    SHIFT  SLOW    E  USE` on a keyboard with the defaults), `TryAgainLine()` the caught card's line, `WithControlNames()` a prompt with the USE control in hand. 关卡设计's title/pause legend, its R lines and the desktop caught card's pad retry, and 游戏视觉's KeyHud pad words, adopt them in their own files.
- **Phones and iPads:** the two map pages are not on the touch sheet yet (wave 2): the 1176 × 716 map would be drawn at about half size on a 742 pt card, the touch sheet has no page rows, and a capture there would leak input through the touch layer's merged frame. **Since 2026-11-03 CONTROLLER's map is there** (E4c): it unfolds in its row, fitted to the list (`FrontRoomsTouchControlsView.TickPadMap`). KEYBOARD & MOUSE stays a list of rows.

---

## Pads and keyboards on phones and iPads (Red, 2026-10-29)

Red: "然后我希望在手机/ipad上都可以用手柄/键盘游玩，如果玩家用手机玩的话虚拟摇杆就不会显示。"

1. **The device in your hands decides.** The first pad or key use hides the stick, USE, RUN and pause. A touch brings them back, except a look drag, so a keyboard's move can go with a finger's look on an iPad.
2. **One rule for the gait.** The pad's tilt is the stick's ring: a small tilt is the slow, unheard walk, and a full tilt is the walk. Run: a click of the left stick on a pad (LB or L3, held, until 2026-12-20; § The page and the pad's buttons as they are now), Ctrl held on a keyboard (Shift until 2026-10-30, now the keyboard's slow walk; § One gait rule below).
3. **The menus take the same focus as touch.** It is the sheet's yellow rule. B and Esc go back one step: they resume from the sheet. A on END RUN goes back to the title at once. Since 2026-10-31, as on the desktop sheet, X (or Backspace) puts the focused row back to its default and Y opens GRAPHICS' preview.
4. **The words name what you hold.** Prompts say A · OPEN DOOR with a pad (CROSS on PlayStation) and E · OPEN DOOR with a keyboard. Touch keeps its glyphs. The mode starts afresh with every scene (2026-10-31): after TRY AGAIN or END RUN a player who goes on by touch no longer sees the last run's pad words.
5. **iOS keyboards through GameController.** Unity has no iOS keyboard, so GCKeyboard feeds an Input System Keyboard (iOS 14 and later).

### Verification

The touch playtest's pad and keyboard block (`ExternalInputChecks`):

- a stick tilt switches to pad play and the controls fade out;
- a full tilt walks 3.2 m/s, and a small tilt is the slow gait;
- the prompt names A;
- MENU opens the sheet with its first row in focus, the d-pad moves the focus, RB changes tab, up reaches RESUME and B resumes;
- a touch brings the controls back;
- W switches to keyboard play and walks, and the prompt keeps E.

---

## One gait rule on every platform (Red, 2026-10-30)

Red, in the 总控 A chat (10-30 10:24, answering Q9, Q10 and the forward-only run): "电脑版要加慢走，目前整个游戏的系统需要三端保持一致，在电脑版慢走的逻辑是按下shift触发，然后在回退标题前不用确认一下，奔跑时目前可以只能向前奔跑。" Then, for the run key: "按住 Ctrl 奔跑".

1. **Three gaits everywhere, at the touch stick's speeds.** Slow 1.44 m/s and unheard; walk 3.2 m/s, each step heard 9 m away (12.6 m at tier 1's hearing); run 5.5 m/s, heard 26 m away. The desktop walk used to be silent; now it is heard as a phone's is, and Shift is its quiet walk.
2. **What picks the gait.**
   - Desktop and a phone's keyboard: hold Shift to walk slowly, hold Ctrl to run.
   - Pads: a tilt under half is the slow walk at the slow speed, anything more the full walk; LT walks slowly at any tilt (2026-12-11); a click of the left stick runs until the tilt eases under half (2026-12-20; LB or L3, held, until then).
   - Touch: the stick's rings, unchanged (TOUCH_CONTROLS §2.1).
   - `GaitMove` sizes every player move to 0.45 or 1; `GaitOf` reads that size the same way on every platform.
3. **The run goes ahead only.** It starts within ±70° of straight ahead (the touch run line's angle) and stops when the move turns sideways or back (`RunAhead`). A small pad tilt never runs. With Ctrl and Shift both held, the run wins while it may run (ahead, with breath); otherwise Shift's slow walk holds.
4. **No question before the title.** END RUN (the touch sheet's chip, the desktop page's button, `R` in the pause) goes back to the title at once. The caught card's TRY AGAIN is still the retry.
5. **OS shortcuts on Ctrl** are listed in the key map section above. Since 10:57, SPRINT's locked second key on Apple keyboards (Mac, iPhone, iPad) is Right Option rather than Right Ctrl: MacBook and iPad keyboards have no Right Ctrl, and Option + arrows triggers nothing system-wide (`FrontRoomsInput.AppleKeys`).
6. **Follow-ups sent the same day:**
   - 关卡设计调研: the Relay baselines need a re-run, because desktop walking is now heard;
   - 系统设计: Relay v2's "walking is quiet / walk gain 0" and its desktop legend;
   - the store line: the Mac description's "It cannot hear you walk";
   - 平面视觉 and 教程设计: the T5 legend is now `WASD  MOVE    MOUSE  LOOK    CTRL  SPRINT    SHIFT  SLOW    E  USE`.

### Verification

The touch playtest (iPhone, iPad):

- a pad's small tilt is the slow gait at 1.44 m/s;
- on a keyboard, Shift + W is the slow gait at 1.44 m/s, Ctrl + A walks and never runs, and Ctrl + W runs;
- last, END RUN from the pause reaches the title, which waits for a tap.

The desktop autopilot covers Game.cs: `-autopilotExit 2554`.

Results: iPhone 205/0 and iPad 205/0 (2026-10-29).

---

## W7 on the phone · RULES · RECORD (Red, 2026-12-17)

Red in 总控's chat, 12-17 00:1x, quoting two proposals and then "就这么改":
- "重新打开 W7：敌人靠近时，办公室的 CRT 和你的手机屏出现干扰。……Jinqi 自己也提过“它来时手机闪屏”。这样你的玩家体验目标第 1 条才能成立：玩家知道停下来看地图有代价，还是停下来看了。"
- "加跨局保留的东西。最深纪录、手机里的规则图鉴。一个无尽往下走的游戏需要这个。"

### The phone breaks up when it is near (W7, the phone half)

1. **One cue, one meaning.** The phone reads the signal the office CRTs read (`FrontRoomsInterference`, 游戏视觉's: Level 0.4 at warning stage 1, 1 at stage 2 or a lock-on; the shared tears at stage 2; Soft under REDUCE FLASHING). It says near and nearer, never where (rule 11), and only as noise on its own glass.
2. **Two kinds of band, one look** (`FrontRoomsPhoneNoise`): a light band of its own below stage 2 (one dot of shift, a quarter to a third of its ink dropped, every 1.8 to 3.2 s), and at stage 2 only a strong band with each shared tear (two or three dots, about half the ink, across the glass in the tear's 0.42 s), so the CRTs and the phone break up together; a band of its own there could start within 0.9 s before a tear and make the phone miss it.
3. **The look grows from the screen's own parts** (rule 9): a band of rows rolls down the glass, its rows shifted by whole dots as PlanGarbled shifts its bands (spec 7.5), some ink dropped, a dotted row at each edge in the landing tick's dots (spec 6.1), through the panel's own response (spec 2.4). The panel's ink and field only; the strip and the docked screen keep still.
4. **A cost, never a lockout.** A band crosses in at most 0.5 s; between bands the map is clean. No band starts while the phone is down or the world is held (the reader, a pause).
5. **Photosafety.** Two bands never start within 0.9 s of each other, so no part of the glass changes more than about once a second (WCAG 2.3.1: three flashes a second). The dropped ink is scattered, never stripes. REDUCE FLASHING and REDUCE SCREEN EFFECTS: no motion; still snow instead, a few dots and dotted streak rows on the clear field and never within a dot of the ink, in steps of the level, changed at most once a second, each step the last one's dots plus more. (Dropping ink was tried first: even 14 % of it read E as F, M as N and 0 as 6, since the face's strokes are one dot wide.) The reader holds the world, so its page stays clean.
6. It goes over the mask at upload (`FrontRoomsPhoneCanvas.Upload`), so the page, the deal and every hit test stay as drawn.

### RULES, kept across runs

1. **`FrontRoomsCodex.Learn(FrontRoomsRule)`**: one line for any line's event, idempotent, true only the first time ever; saved in PlayerPrefs (`FrontRooms.Codex.Learned`, the order learned; `FrontRooms.Codex.Unread`). `FrontRoomsRule` is append-only, saved by number.
2. **Nine rules** (English drafts; nine languages as AI drafts marked UNSIGNED until 叙事设计 signs them; the eighth and ninth signed 12-19):
   - IT COMES TO SOUND. (this line: a noise of the player's brought it and the player saw it come within 12 s, or the call that caught them was a noise of theirs: learned at `End`, before the caught card is laid)
   - WHERE THE WALLS ARE TORN, IT HAS BEEN. BARE WALLS HAVE NOTHING LEFT FOR YOU. (this line, CS6 2026-12-19, its words and signs 2026-12-20: the player saw a wall that came down where it lingered (`FrontRoomsWallDamage`, by the wall's own test: within 20 m, ahead, a clear line; S3's behind the sealed glass counts), or walked into a room stripped while they were away (`FrontRoomsWallDamageAreas.LevelAt` when their cell changes, in a Level 0 or Office zone: the others keep their walls). Paper and paint alike, so the words say walls, with the verb of the caption `[WALL TEARS]`. The words say what the walls mean since Red's 12-20 ruling (`systems.json` A115, RULES rule 11): every room it has walked through is stripped while the player is away, and a room that still holds something keeps its paper. UNSIGNED drafts in ten languages, for 叙事设计; its signed words of 12-19, WHERE THE WALLS ARE FRESHLY TORN, IT HAS BEEN., named the fresh trace alone and were never in the game. Until then WHERE THE LIGHTS ARE OUT, IT HAS BEEN., learned when a circuit it darkened went out in sight; Red 12-19 「暗电路交给 W1 的痕迹」 and 「确认 (c)，关掉 territoryShed」. Saved by number, so a machine that learned it shows the new words, with its dot once: `FrontRooms.Codex.Words`)
   - CLOSE DOORS BEHIND YOU. (this line: the player held a door against it, or saw it stop to open one; the placard's own words)
   - AN ALARM ZONE TRIPS THE ALARM. MAKE FOR THE LIT DOOR. (the Run! line, at the first trip)
   - HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN. (躲藏; TR15: only from a hide with the Relay on the map, or in floor 1's lesson window. TW10, 2026-12-19, 教程设计's plan section 3d H3: TR22's words, signed by 叙事设计 in ten languages, in place of HIDE WHEN IT COMES., which named the moment when going in is already heard or seen. Saved by number, so a machine that learned it shows the new words, with its dot once: `FrontRooms.Codex.Words`, one bit a word change)
   - IT GOES TO A RINGING PHONE. (一楼遭遇, the floor-1 set piece or a ringing-phone anomaly; TR15 asks: only once the ring was heard or seen, with TR14)
   - IT MAKES ITS ROUNDS. NOISE BRINGS IT STRAIGHT TO YOU. (TR19, 2026-12-17, `FrontRoomsRule.MakesItsRounds`; the director's line, at a sweep the player perceived; English signed by 叙事设计 12-17: the guard's own idiom, NOISE as the player's own)
   - WHEN THE LIGHTS FLICKER, IT IS NEAR. (TW11, `FrontRoomsRule.FlickerMeansNear`; this line: the lamp over the player flickered because of it (`FrontRoomsWarnLook.Lamp`, under 0.7 of its own light) and within 12 s it was in their sight; on floor 1 the set piece's staged one counts; signed by 叙事设计 12-19)
   - IN THE GRAY, THE WALL ARROWS POINT TO IT, NOT THE WAY OUT. (TW13, `FrontRoomsRule.GrayArrowsPointToIt`; Red's D4, 「指向怪物」; this line: the player stood a second in its black and white (`FrontRoomsWarnLook.Grey`) with the paper's arrows round them pointing at it (`FrontRoomsWayCueDriver.TowardOf`); never from the Office's paint or a room stripped bare, which carry no arrows; signed by 叙事设计 12-19)
3. **Where it shows: a RULES page in DOCUMENTS, read in the reader** (not a fourth soft key: four keys would leave every language's keys with words or icons alone, spec 6.1). It lists once a rule is shown or a record stands below LEVEL 0. Its place line reads `2 OF 7 · RECORD B4`; the reader lists the rules in the order learned, numbered, the rest as `? ? ?`. It stands under the run's pages until a rule learned in the run is released (item 4), then over the pages filed so far, its card dealt in as a filing's; its unread dot (and the heading's `1 NEW`) stays from run to run until it is opened, and while it is unread the DOCS soft key carries the same dot on every page, in its icon's place (or before its word when the keys drop their icons).
4. **Each rule named at the next safe moment** (TR15, 教程设计's 12-17 review, P0; rule 11: nothing at the moment of a Relay event). `Learn` stores a rule at once but holds it from every screen. The held rules come out (`FrontRoomsCodex.Release`; `FrontRoomsCodexLines` says them) at:
   - **the next landing:** the flash line shows the record line, then `RULE · IT COMES TO SOUND.` for each rule learned since the last landing, 4 s each, one after another as the flash line comes free;
   - **the caught card:** its alarm log names one rule before NEXT, `RULE: IT COMES TO SOUND.` (both labels' English signed by 叙事设计 12-17), the newest held at the catch (the one the catch taught, else the last learned since the landing), on desktop and touch alike (the colons in one column); any other held rule goes to the phone unread;
   - **the next run's start** (a run quit to the title): silently, unread.
   Until then nothing shows it: not the RULES page, its count, its dots, nor a card dealt in while DOCUMENTS is up. It is the view's own document, never filed in the records (a filing marks the room it was read in).

### The legend's plan row and the battery's remedy (TW5, TW6; 教程设计's plan section 3d, 2026-12-19)

Red 12-19 19:15 「全部按推荐」 in 教程设计's chat; words signed by 叙事设计 12-19 19:23 (research/narrative/97_player_phone.md section 9).
1. **TW5, the plan row says how the plan came.** The legend's third row reads `PLAN STORED` while the shown floor's YOU ARE HERE came from a plan a terminal stored (`FrontRoomsPhonePlan.stored`, set by 关卡设计's binding for the reception's and the office terminals' plans: the player read no paper), else `PLAN YOU READ`. The row takes the room of the taller word, so the map's area holds still when the reception's sign-in stores the plan a moment after a raise.
2. **TW6, the first warnings name the remedy.** While the warn bar shows (`LOW BATTERY`, `RECHARGE`), a line under it reads `CHARGE AT AN OUTLET` (centred, wrapped, ink on the field), until the player docks the phone while warned (a charge started after a warning; `FrontRooms.Touch.Taught.PhoneCharge`, per machine; PHONE HINTS OFF retires it, ON gives it back). In double type, where it wraps to two or three lines, it heads the content of Notes, Documents and the reader and scrolls away with it (信息设计's sign-off, PHONE_SCREEN_SPEC §6.1); one line stays pinned. The tone's reach stays on the charger card and the caught card.

### The way back on keys and pads (TW3; 教程设计's plan section 3d P3, TR18, 2026-12-19)

Red 12-19 19:15 「全部按推荐」 in 教程设计's chat. While the phone is down, the edge mark's twin stands at the right edge: the phone's chip and PHONE (`[TAB] PHONE`, `[Y] PHONE`; `HOLD [TAB] PHONE` in HOLD), right-aligned 24 u from the right edge on the raised glass's middle height, in N30's chip, face and keyline (游戏视觉's first-take guide design 17.4-17.6, structures_assets/phone_take_shot/design.md). It comes 0.40 s after the phone is down, fades in as N30's lines, leaves with a raise in 0.10 s (at once on pause, a close-up, caught, the run's end); during the guide's beat B its trio comes in from behind the frame's right edge to rest at the line's end (no accent on keys and pads). Learned per device after two raises by that device's own key or button (`FrontRooms.Touch.Taught.PhoneBackKeys` / `.PhoneBackPad`); PHONE HINTS OFF retires it, ON gives it back. Never in touch mode (touch has the edge mark), never in the settings preview.

### RECORD, kept across runs

1. **`FrontRoomsRecord`**: the deepest floor any run reached (`FrontRooms.Record.Deepest`, 1 = LEVEL 0), set at every floor change (`FrontRoomsPhoneHost` hears MapRunStarted and FloorChanged; no phone needed).
2. **Title:** one more legend row, `RECORD B4`, under the keys and the door lesson, the same face, paper, keyline and deal (desktop `FrontRooms3DGame`, handheld `FrontRoomsTouchControlsView`), once some run got below LEVEL 0.
3. **Phone:** the RULES page's place line.
4. **Landings:** each floor's arrival flashes `B3 · RECORD B4` in the flash line (paper and keyline, no card), or `B5 · NEW RECORD` past the record the run started with; nothing on a first run. The ID plates are baked from glyph atlases with 0-9 and B only, and the stair's `StencilPainter` hook waits for 平面视觉's numeral, so the line is the HUD's.
5. A clone that plays carries a private productName (RULES 18): test prefs never reach Red's.

### Verification

- Gate: Roslyn macOS + iOS, 0 errors (`fr gate`, both packages; 12-17 TR15/TR19: `land_rule7`, `land_rule_moments`).
- Capture pass, 2026-12-17 (clone `proj_r6unfold`, the clone-only harness `FrontRoomsCodexShot`, silent, a private productName, the codex and the record in memory only, 游戏视觉's staged `w7_signal` forced to stage 2), desktop 1920 × 1080 and iPhone 16 Pro, in the shot format: `~/FrontRoomsInteractionWork/codex/shots/framed/` (`w7_codex_record_desktop1080.jpg`, `w7_codex_record_iphone16pro.jpg`, `w7_glass_zoom_desktop1080.jpg`). The title's RECORD row (desktop third legend row; handheld under the legend), the landing flash `B3 · RECORD B4`, a strong band with the shared tear (level 1.00, tear 2, rows 32-62), DOCUMENTS with RULES (`1 NEW`, the unread dot, `3 OF 6 · RECORD B4`), the RULES reader. One finding, fixed and run once more: REDUCE FLASHING's first still variant dropped ink and misread words (above); the snow keeps every word whole.
- The handset's 3D body does not draw into a batch texture render, so in these shots the dots stand over the world; in play they stand on the panel.
- TR15 / TR19 check, 2026-12-17 (clone `proj_r6unfold`, the clone-only harness `FrontRoomsRuleMomentsShot`, silent, English, the codex and the record in memory only): logic 18 of 18 (a learn is held and changes nothing shown; the landing's lines in order, record 3 s then RULE 4 s; release once; MarkRead keeps a held rule unread; the caught log `LOCATED / RULE / NEXT` in one colon column, the newest held rule; a record the codex never saw draws its own lines; a run's start lets held rules out silently; rule 7 is the seventh), then desktop 1920 × 1080 and iPhone 16 Pro: the landing's record and RULE lines, the DOCS key's dot, DOCUMENTS with RULES (`3 OF 7`), the caught card's RULE line, PASS, in the shot format: `~/FrontRoomsInteractionWork/codex/tr15/shots/framed/` (`tr15_rule_moments_desktop1080.jpg`, `tr15_rule_moments_iphone16pro.jpg`, `tr15_zoom_desktop1080.jpg`). The first run stalled on synchronous shader compiles (the harness had async compilation off); the rerun compiles asynchronously and waits for it.

## The caught screen on the desktop: an old TV (Red, 2026-12-19 / 20)

Caught, the player finds that the frame they were seeing is the screen of an old TV: the picture bends into a tube's face, the camera backs away from it into a dark room, and the words come in row after row. It replaces the paper card on the desktop (keys, mouse, pad). Phones, iPads and WebGL keep the card, and so does any catch where a part of the TV is missing.

**Which set, by the place of the catch** (Red, 12-20: "这3个可以取决于玩家在哪个地方死的"; `FrontRoomsCaughtTvPlace`):

| Caught in | Set | Words |
| --- | --- | --- |
| the guard's room where the key is (`map.InStation`, floor 1's reception included) | the wall TV, seen from below | under it |
| an Office zone | the desk monitor with the binders | on its glass |
| everywhere else (Level 0, pools, start rooms, stairs) | the TV on its cart | beside it |

A hidden player's place is the spot's.

**One catch.** The card is laid by the game as before and goes unseen in the same frame (its canvas group; it stays active, so its lift still times the reload). Seconds after the picture stands: the picture keeps still; 0.2 the glass's black lifts; 0.35 it swells; 0.85 to 1.05 the camera starts back, one move of 3.4 to 5.3 s; the words from 4.25 (cart), 5.4 (wall), 3.1 (monitor): `CAUGHT`, the line under it, the numbers, the sentence, the log, `TRY AGAIN`, 0.13 s a row with the settings sheet's RE-DEAL easings (Red: "更阶梯性一些"). The log's labels stand on the left edge, their values in one column (Red: "left aligned"). No marker before `TRY AGAIN` (Red). The numbers are in `FrontRoomsCaughtTvPlan`.

**TRY AGAIN** works at every moment, also before the words: R or the bound key, the pad's button (after 0.6 s, as before), a click on the line. The restart is the game's own.

**The way back** (Red, 12-20: "电视机里换台，然后变成最开始的无限流房间，镜头反方向回到电视里然后reverse整套"; `FrontRoomsCaughtTvReturn`). Once the words have begun to come, `TRY AGAIN` belongs to the TV first: the words leave as they came, the last first; the set changes channel, 04 an empty office, 61 the furniture sale of the game's own station and, by a plain cut, its ident, a still card under which the scene reloads (1 to 2 s); then 00, the new run's first room, live; the camera goes back onto the glass in 2.1 s, the tube flattens, the colour comes last. About 4 s and the load. The player's input is held until then; any press on the way hurries it. A press before the first word, Reduce Motion, or a picture missing: the restart at once, as before. `REDUCE FLASHING` and `REDUCE SCREEN EFFECTS`: plain cuts between the channels.

**Settings.** Reduce Motion (CAMERA MOTION 0 %): no move, the end framing in 0.5 s, the words at once at 0.6 s. REDUCE FLASHING or REDUCE SCREEN EFFECTS: no snow, hum or bend.

**Files** (交互设计): `Assets/Scripts/Input/CaughtTv/` (`FrontRoomsCaughtTv` the order of a catch, `...Picture` the kept frame, `...Place`, `...Plan`, `...Stage` the set and its room 200 m under the map, `...Words`), `Assets/Resources/Input/CaughtTv/` (three shaders), `Assets/Editor/FrontRoomsMap/FrontRoomsCaughtTv{Stage,Place,Words}Tests.cs`. No line of `FrontRooms3DGame` changed. For tools: `FrontRoomsCaughtTv.ForTools = false` keeps today's card; a film that draws the game camera alone turns black once the TV stands. For the warning look when it lands: `ApproachTube`, `ApproachSnow`, `TakingWide`.

**To switch it back:** `FrontRoomsCaughtTv.Hook` returns at once when `SystemInfo.graphicsDeviceType` is `Null`; a `return` there brings the paper card back everywhere, nothing else changes.
