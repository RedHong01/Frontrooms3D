# Player phone · 交互设计's part: handling, dock, screens, touch

*Line 交互设计 (`interaction`), account E, session local_8cbd5f41 (sub-chat of 系统设计 E). Stage: built and landed (the core, 2026-12-03 23:05; the handheld package, 12-04 00:15; the fixed dot grid, 12-04 08:30; two fixes, 09:01; the rows giving way and the toast, 11:26; the faster row search, 15:13; LANDINGS.md); section 4 records what was settled while building. Started 2026-12-03 20:30. This file is updated in place; the peer surface is `CONTRACT.md` beside it.*

**Red's ask, 2026-12-03, in 系统设计's chat (plain user turn):** "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行". The design itself is Red's decision of the same day ("全部按推荐", A64–A73), written up by 系统设计 in `../../../system_design/player_phone.md` (the spec; § numbers below are its sections).

**Reused, not redone.** The research is 系统设计's report `../../reports/游戏内 随身智能设备 界面调研.md` (214 links) and its notes, chiefly `../../research_notes/游戏内 随身智能设备 界面调研/device_shell_handling.md` (raise, hold, navigate; diegetic UI; touch). Only the parts my decisions rest on are cited below, with the report's own sources. No new web research and no download; main read only; no Unity on main.

## 1. Settled here (each keeps the spec's recommendation unless a reason is written)

### D1. One input raises and lowers (A72): Tab · RB / View · the phone button
- **Desktop: Tab.** Free in play (the touch sheet's Tab is a menu key only). Next to the left hand's WASD and Shift, so a walking player raises without letting go of movement. Tab is the device key of several PC games (Subnautica's PDA, Alien: Isolation's tracker), so many players try it first.
- **Pad: RB, and View / Select.** RB is free in play (LB is sprint, and sprint is off while the phone is up), and a shoulder can be held while both sticks work, which HOLD mode needs (a face button or View cannot be held while walking and looking). View is the button many games put their map on, so it works too.
- **Touch: one phone button on USE's arc**, up and in from USE (iPhone: centre about (678, 218) pt bottom-up beside USE's (740, 140)), Ø56 pt drawn, Ø80 pt hit (Apple's 44 pt minimum; Hoober's preferred 23 pt / 8 mm). The right thumb already lives there; the left thumb keeps the stick (the report's §5 inference: "one thumb keeps movement"). It lights in the accent while the phone is up.
- Fixed in the first build; on the CONTROLS map with 平面视觉 once it is back.

### D2. Toggle by default, HOLD in settings (A72; GAG: holding needs more motor ability than pressing)
- Toggle: press raises, press lowers. HOLD: up while held, release lowers at once, also mid-raise.
- Raise 0.35 s (`Lift` eases up; the screen is readable from about 0.25 s); lowering is instant for control (the player is free the same frame), the drawn phone drops in 0.15 s. Fallout 76's players died to a lagging Pip-Boy close (report §"Real time is fair only if closing is instant").
- Nothing lowers it by itself (A72): not a hit, a chase, low charge or zero. Exceptions that are not the Relay: the catch (the run ends), a floor change keeps it up, a pause hides it under the pause sheet and it comes back as it was (HOLD: down unless the input is still held, 设置菜单's proposal).
- While docked the raise input grabs the phone and raises it (toggle) or raises it while held (HOLD). 设置菜单 proposed "docked ignores the input"; changed because a press that does nothing reads as broken, and the docked phone's own screen shows its charge, so nobody needs to grab to look.

### D3. What the raised phone takes (A72 + the report's Q8): the run, the USE, the pick-ups; the look stays
- **Slow walk only, no run:** done once in the input layer (`FrontRoomsInput.ReadFrame` gives the world SLOW held and SPRINT released while `FrontRoomsPhone.LocksWorld`), so every platform and every gait rule (GaitMove, RunAhead, the Relay's silent slow gait) follows with no change in the game's files.
- **USE goes to the phone, never to the world** (a pick-up, a close-up, a key, a PEEK, a locked try): the world reads USE released. On the phone, USE is OPEN / PLACE. One rule the player can say: *phone up, hands busy*.
- **The look stays live** on every device (mouse, right stick, a drag outside the phone on touch). GTA keeps walking during calls; Alien: Isolation keeps the view and shifts focus with a held button; Far Cry 2 and Metro hold the map up in real time (`device_shell_handling.md` §1). Freezing the look would make the phone a blindfold, and would differ by device (touch could still look with the second thumb), which breaks parity.
- **Desktop pointer: hold the right mouse button.** While held, the view stops turning and a pointer moves on the phone: click a tab, a row, a stamp, a room; drag pans the map. Release and the mouse looks again. This is Alien: Isolation's held focus shift turned round (`device_shell_handling.md` §1 A). Nothing needs the pointer: every action has a key (D8), so the hold is never required (GAG).

### D4. Doors with the phone up (spec §3, §14; ours to propose)
**Proposal: no door code. Every body verb works at the slow gait, every USE verb waits for the phone to come down.**
- Works, at the slow gait, because each is walking (Red 10-31: "都是玩家移动的时候，和门的碰撞体发生碰撞之后的结果"): opening by walking into a door (the quiet squeeze), leaving it ajar (your crack, the peek through a gap), push-shut from the face it hangs toward (SLOW squeezes it back and clicks shut within 3°), touch-close (the slow lean, 0.30 s; 0.40 s blind), the pull (the dot rests 0.3 s on the latch half, then step back: always the quiet EASE shut).
- Gone while the phone is up: the barge and the slam (they need a walk or a run), PEEK through a vision lite (a USE close-up), keys, unlocks, locked and broken tries (USE).
- So the phone costs a fleeing player nothing new at a door that the slow gait does not already cost, and a creeping player keeps every quiet door verb. 关卡设计's prompt filter (CONTRACT §4) hides USE prompts while raised; the pull's STEP BACK line stays, because it is not USE.

### D5. Dock and grab (A68)
- Dock only from a lowered phone: face an outlet within reach (2.4 m), USE (tap the prompt on touch). Consistent with "phone up, hands busy"; lowering is one instant press.
- Grab: USE on the docked phone ("TAKE PHONE"), the raise input (D2), or walking 2.7 m from the dock point (reach + 0.3 m). Partial charge kept. The phone is never left behind (the run ending takes it too).
- Charging runs on world time: 0→75 % in 18 s, 75→100 % in 60 s; nothing while paused.

### D6. The screen: screen-space content, framed by 游戏视觉's 3D body (spec §14, proposed to 游戏视觉)
- The content is a screen-space layer at a fixed size, bottom centre, drawn at the display's native resolution after upscaling (设置菜单's sharpness rule: a screen inside the scaled game camera fails XAG 101 below 100 % and ghosts under STP). It never shrinks with field of view, scales text to 200 % and reflows (XAG 101), and costs no render texture.
- 游戏视觉's device body frames `ScreenRect`; until it does, a flat placeholder bezel draws. With the body in (`DrawBezel` false) the layer draws the ink alone and the body's panel is the LCD (D18). If 游戏视觉 picks an in-world screen, the same layout renders into its texture (`FrontRoomsPhoneView.Target`).
- Draw order: above the HUD (the phone covers what is under it), under the touch controls and every menu; hidden under the pause sheet. Captions and the flash line live at the bottom centre today: ask to 关卡设计 (CONTRACT §4 addendum) to lift them above `BodyRect` while raised.

### D7. Size: ten lines at 100 %, never under the XAG height
- Text body height at 100 % = XAG 101: desktop 18 px at 1080 (scaled with height), handhelds 0.18 in from `Screen.dpi` (iPhone @3x ≈ 27.6 pt, iPad 11" ≈ 24 pt). PHONE TEXT SIZE multiplies it (100–200 %).
- The screen's height is the larger of ten lines at 100 % and 36 % of the view, capped by the safe area; PHONE SIZE (80–130 %) scales it; the screen keeps 3 : 4 portrait (A74); where 19 columns need more width it grows taller instead, up to the safe height (D18). Desktop 1080 at 100 %: 292 × 389 px (width × height), so the phone stays below the crosshair; iPhone: nearly the full safe height (the XAG size leaves no smaller choice; the covered view is the cost, as the report's view-cost inference says).

### D8. Screens and navigation (A64, A66, A67, A71; content graphics are placeholders until 平面视觉 · 信息设计 is back)
- **Layout (portrait):** status line on top (8 battery segments, then words in priority order: RECHARGE, a wrong date, LOW BATTERY, today's date as MM-DD-90, NO SVC; no time of day, D9), content, soft-key bar at the bottom with three keys MAP · NOTES · DOCS (the handset's soft keys; the bottom is nearest the thumbs). A screen's name heads its content when space allows.
- **Map:** north-up plan drawn from map cells (3 m): walls, doors as gaps, windows as double lines; rooms on a read plan outlined, walked rooms filled, the current room lit (inverse); the printed route dashed; the trail through walked rooms' centres; marks only for things seen; stamps DOOR · KEY · NOTE · ? on rooms; floor switcher `◀ LEVEL 0 ▶`; zoom 3 steps (+ / − buttons, pinch, wheel); pan by drag or the pointer; it follows the current room until the player pans, and recentres when they switch floors. `NO PLAN STORED` before anything is known. The facing arrow is drawn in the current room only with PHONE MAP ARROW on.
- **Notes:** one line per document read (叙事设计's), newest first, struck through when used. OPEN opens its document.
- **Documents:** newest first, title, floor and room, an unread dot. OPEN on a memo or page opens the reader if the player is standing still, else `STAND STILL TO READ` shows for 1.5 s; OPEN on a plan shows the map at that floor (the stored copy never pauses).
- **Reader:** full screen, the world held (A67), title, floor and room, the body scrolling one way, BACK. At 200 % it uses the full height.
- **Dead:** the screen dark, nothing else; raising costs nothing.
- **Warning:** one backlight flicker down to 35 %, 33 ms and two frames at the least (D20); with `SteadyWarning` one smooth dim instead (0.3 s down to 60 %, 0.6 s, 0.3 s back). Under 游戏视觉's body the warning is its panel's (D18).

| Action | Desktop | Pad | Touch |
|---|---|---|---|
| Raise / lower | Tab | RB or View | phone button |
| Screens | 1 2 3; click a soft key | Y next | tap a soft key |
| Lists | wheel; click a row | d-pad up / down | drag; tap a row |
| Open / place | E; click | A | tap |
| Back (reader, stamp) | E or S; RMB click | B | BACK (on USE's place) |
| Map zoom | wheel | d-pad up / down | pinch, + / − |
| Map pan | hold RMB, drag | — (follows you) | drag |
| Floor | [ ]; click the arrows | d-pad left / right | tap the arrows |
| Stamp | Q cycles, E places on your room; or click a stamp, then a room | X cycles, A places on your room | tap a stamp, then a room; tap a placed one to remove |

## 2. What drains and what pauses (A67, A69)
Drain only while raised, the run live, the reader closed, not paused, not in a close-up. The phone counts its own world time and stops it itself, so it never relies on `Time.timeScale` (the desktop pause holds the world by phase, not by time scale).

## 3. Build (files in 交互设计's paths; rule 3)
`Assets/Scripts/Input/Phone/`: `FrontRoomsPhone.cs` (the core: state, battery, dock, events; the surface in CONTRACT.md), `FrontRoomsPhoneHost.cs` (runs it in a map run: made at `MapRunStarted`, the raise input, the battery and cradle, the walk-away grab, the rooms walked), `FrontRoomsPhoneRecords.cs` (plans, rooms, marks, notes, documents), `FrontRoomsPhoneSettings.cs` (the values 设置菜单 pushes), `FrontRoomsPhoneView.cs` (screen-space layer, reader, preview), `FrontRoomsPhoneMapGraphic.cs` (the plan drawing), `FrontRoomsPhoneSprites.cs` (the placeholder's procedural sprites). `FrontRoomsInput.cs`: the raise action and the world lock. Touch: `FrontRoomsTouchLayout.cs` (the button's place), `FrontRoomsTouchControls.cs` (its press, touches on the phone, USE hidden while up), `FrontRoomsTouchControlsView.cs` (the button). Tests: `Assets/Editor/Input/FrontRoomsKeyBindingTests.cs` (Tab, RB and VIEW are PHONE's locked inputs). Gate: Roslyn mac + iOS 0 errors (RULES 25), land, one combined test.

## 4. Settled while building (peer asks and the review, 2026-12-03; the surface is CONTRACT.md §2–§4)

### D9. The status line: words in priority order, no time of day
- **Layout.** The battery bar comes first, then one line of words in priority order:
  1. `RECHARGE` (the last 5 raised seconds);
  2. a `DateWrong` date (叙事设计's event);
  3. `LOW BATTERY` (from the warning until the phone is docked);
  4. today's date as `MM-DD-90`;
  5. `NO SVC` (fixed).

  Whatever does not fit drops from the end. The two warning words stand in an inverse block.
- **No time of day, against the spec's "clock".** At 100 % on a 1080p desktop about 19 columns remain after the battery. The date (8), a time (7–8) and `NO SVC` (6), with their gaps, do not fit. The time would push off `NO SVC`, the one fixed word 叙事设计 signed (97: "an LCD annunciator that never changes"). E1 and E4 change the date, so the event still reads without a clock.
  - The look of the status line is 平面视觉 · 信息设计's. A time comes back if their type sheet makes room for it.
- **Words for the warnings.** `RECHARGE` and `LOW BATTERY` are 教程设计's PH4 c and a. They are words, not colour alone (GAG).

### D10. Events wait for their page and never move the player
- **Rules:**
  - `DateWrong` plays while the phone is up, `PlanGarbled` while the Map shows, and `ForeignNote` while Notes shows.
  - None plays with the reader open or the screen dead.
  - An event waits up to 20 s for its page, then lapses, and never switches pages.
  - It ends when its time is up, or when the player lowers the phone, opens the reader or leaves the page.
- **Why:**
  - A page switched by the game takes the phone out of the player's hands and reads as an outside force. Rule 11 says nothing on the phone may look like the Relay's doing.
  - An event on a page nobody is looking at is wasted.
  - Waiting keeps each event the device's own fault (97 §6).
- **`PlanGarbled`** keeps one garble for the whole event, so the wrong picture stands still. There is no flashing, so REDUCE SCREEN EFFECTS needs nothing extra.

### D11. A raise from code stays up in HOLD
- `RaiseOnMap(floor)` is 教程设计's PH3: the PHONE chip of a stored plan's close-up. It raises the phone on the Map at that floor.
- In TOGGLE it is an ordinary raise.
- In HOLD the raise input is not held when the close-up shuts, so the phone would drop on the same frame. Instead it stays up until the input is pressed again, which hands it back to the hold.
- Pausing and lowering drop the latch (设置菜单 IA §8: after the settings page the phone is down unless the input is held).

### D12. The settings preview is the whole screen, scaled
- In `Preview(parent, rect)`, `rect` is the player's whole screen, scaled down into the picture column. The phone stands at its bottom centre at its in-game share.
  - PHONE SIZE changes the phone's share of the screen, and only a whole-screen frame shows that. A phone drawn at a fixed preview size would look the same at 80 and 130 %.
  - Nothing opaque is drawn behind it, so 设置菜单's own picture shows through.
- The 2-argument form cycles Map, Notes and Documents every 2.6 s; with reduced motion it shows the Map only.
- `Preview(parent, rect, screen)` holds one screen: Notes for PHONE TEXT SIZE (the long note shows the reflow), the Map for the other rows.

### D13. PHONE SIZE ends where the phone stops growing
- `LargestSizePercent` is the largest step (80, 90, 100, 115, 130) that still makes the phone taller on this screen at the current text size.
- Why: on an iPhone the XAG height already fills nearly the whole safe height (D7), so 115 and 130 change nothing there. A slider step that changes nothing reads as broken.
- The stored value is kept, and the view caps the phone either way, so a stale value does no harm.
- A step counts only when it makes the phone at least 2 % taller than the last step that counted (D20).

### D14. The docked screen: one big battery, no words
- **What it is:** `DockedScreen` is a 48 × 80 point-filtered LCD texture for the handset in the cradle.
  - It shows the case outline, the nub and eight segments, with the stored ones lit.
  - While charging, the ones above fill in turn every 0.3 s.
  - With REDUCE SCREEN EFFECTS they stand still, and the one being filled shows in half tone.
- **Why no words:** it must read from standing height (教程设计 PH4 b), where text that size cannot be read. So it has no words, no date and no `NO SVC`.

### D15. Notes: listed once, struck by any copy
- These are 叙事设计's records rules (97 §8):
  - The same note on the same floor (a plan copied in two stairwells) is listed once, at its first filing.
  - It is struck when the use of any copy has happened.
  - A note whose use already happened is filed struck: `Happened` is kept for the whole run.
- Documents still lists every copy, since each is a separate read with its own room.

### D16. 关卡设计's hooks win over the phone's own guesses
- **The reader's gate:** `ReaderMayOpen`, when set, replaces the phone's own check (no move input, under 0.35 m/s). 关卡设计 knows shots, climbs and its own speed rule (under 0.25 m/s for 0.15 s), which the phone cannot see.
- **The reading pause:** the phone holds the world with `Time.timeScale` 0 until 关卡设计 sets `HostHoldsWorld`.
- **Re-cut rooms:** `EnterRoom` with cells replaces the room's walked cells, so a re-cut room loses its stale cells. A plan's copy of a cell comes back when the walked one goes.
- **Start charge:** `StartCharge01 = .4375` (105 s, 3.5 segments) is 关卡设计's A75 value of 12-03.
- **Touch:**
  - The PHONE button is up and inward of USE (D1). It shows only in a live run.
  - While the phone is up, RUN fades out and BACK takes USE's place when the phone offers it.
  - Fingers that start on the phone belong to the phone.

### D17. Papers gather, and room marks stand in the room (关卡设计 12-03)
- **A plan joins what the phone already holds; it does not replace it.** A part a paper does not show (null or empty) leaves what earlier papers showed.
  - Cells, exits and stairs gather.
  - The route, and whether it runs on past the paper (an arrowhead), is the latest paper's that prints one.
  - YOU ARE HERE is the latest paper's that marks one.
  - So a landing copy, a not-to-scale schematic with only YOU ARE HERE and STAIR A, never wipes the floor's route. The phone's memory is what the player has learned, and a later, poorer paper does not make them forget.
- **Two kinds of mark.**
  - `LockedDoor`, `Exit` and `StairDoor` are things at a spot, so they take a cell.
  - `Station` and `DocumentSource` take a room. The fiction's ceiling markers give the room, never the spot (97). Their glyph stands on the room's known cell nearest its middle, and is drawn only once the room is known.

### D18. In register with 游戏视觉's body (12-03, body A)
- **Moving together.** `Lift` is the eased pose the layer stands at. The layer and the body both stand (1 − `Lift`) × the body's top low. That top is the antenna knob, 0.430 × the panel's height above the panel (the screen's height when the screen is 3 : 4; D20). So screen and body move as one during the raise and the drop.
- **BodyRect follows the body** while `DrawBezel` is false, so captions clear the knob. (Until D20 the touch box followed it too, and a finger on the shell counted as on the phone.)
- **The screen keeps 3 : 4** (游戏视觉's ask C, taken).
  - When 19 columns need more width than 3 : 4 gives, the phone comes closer (taller) rather than wider: what a hand does with small print. Body A then frames the screen without stretching.
  - It widens only where the safe height stops it:
    - an iPhone in landscape: about 1.1 at 100 %, wider at larger text;
    - an iPad at 200 %: about 0.83.
  - It never passes the safe height. Before, at extreme sizes, it could.
  - The cost: at large text on a desktop the phone covers more of the view (200 % at 1080: 454 × 606 instead of 454 × 466), and PHONE SIZE may have nothing left to change (LargestSizePercent is 80 there).
- **Ink only under the body** (游戏视觉's ask A, inside 系统设计's 21:26 division).
  - With `DrawBezel` false, the body's 3D panel is the LCD: backlight, dot grid, glass, glare, lit, low and dead, and the low warning.
  - The layer draws the ink alone, and nothing while dead: at 92 % until D20, now at full opacity in look A's dot colour (游戏视觉's C2).
  - Inverse annunciators, rows and the zoom buttons keep their lit face on an ink block. True knock-out glyphs (a stencil) can come with 信息设计's look.
  - The settings preview always draws the placeholder handset: the 3D body is not in the menus.


### D19. What the review changed before landing (12-03 evening)
A review workflow read the staged core against the spec, CONTRACT.md and the peers' code. Of 42 findings it confirmed 40 and refuted 2; 35 are fixed, and 5 (three groups) wait for the next package. What changed:

- **Off until 关卡设计's binding turns it on.** `FrontRoomsPhone.Enabled` starts false; the binding's `Bind()` sets it true.
  - Why: landed alone, the phone would rise and drain, but nothing would give the charger, dock it, store a plan or file a read. A phone that only dies is worse than none.
- **Run boundaries clear it.** A queued event drops when a run begins or ends, `PlayEvent` with no run does nothing, and `Lift` is 0 after the run.
- **The world lock holds only while the run is `Live`.** A pause or a close-up entered with the phone up keeps its own exits (USE, BACK), which the lock would otherwise swallow. The reader's hold is not a close-up, so the lock stays while reading.
- **The phone's own keys yield to the player's bindings.** 1 2 3, Q, [ ] and the pad's Y, X and d-pad left and right are free on the key map, so a player may bind the walk, END RUN, USE or BACK to one of them.
  - That key stays the binding's. The phone's action moves to the key the binding left, following the chain (USE on X: X places, A cycles the stamps). With no key left, the action stays on the pointer and the touch screen.
  - The soft keys' hints and the reader's BACK hint name the key in use.
  - Why: one press did two things (USE on X armed a stamp and placed it in the same frame).
- **Touch.**
  - The resting finger of a pinch is not a tap, so a zoom no longer places or removes a stamp.
  - A tap after the screen died does nothing.
  - A tap in the look zone does not use the world while the phone locks it.
  - With a keyboard or pad in hand on an iPad or iPhone, a finger on the raised phone no longer switches to touch mode, which dropped a HOLD phone.
  - The forced slow walk while the phone is up no longer counts as the stick's SLOW lesson learned.
- **PLAN GARBLED is one still picture** (D10). Each wall's drop and jitter come from a hash of the seed and the wall's own place, and the stray lines stand at a fixed spot. Panning or zooming redraws the same wrong plan; a running random stream had redrawn a new one.
- **The arrow stands at the room's centre** (PHONE MAP ARROW): the phone knows the room, never the spot (97), as with the station marks (D17).
- **The Map opens on the current floor** at every raise; browsing other floors lasts while the phone is up.
- **Text size.**
  - On iOS 100 % uses the device's own points per inch (`Screen.dpi` ÷ the UIKit scale), not a fixed 153 or 132. An iPad mini and 326-ppi iPhones now reach XAG 101.
  - PHONE TEXT SIZE no longer zooms the map: the cell size is the 100 % size times the zoom step (IA §8.2: map zoom stays separate).
  - At the largest text the screen keeps the status line, one line and the soft keys, and never passes the safe height. The placeholder antenna stays on screen.
- **Nothing is cut with "…".**
  - Notes, document titles, the floor and room line and the reader's title wrap in full; the reader's title scrolls with its page.
  - The parts of a meta line join with a no-break space, so "· FLOOR" never starts a line.
  - The soft keys share the width equally. Where a word would be cut, they take widths in proportion to their words.
- **The status date comes from the game clock** (`FrontRoomsTerminalContent.Now`, so `ClockOverride` sets it), in invariant digits. 29 February shows as 02-28-90, since 1990 had none.
- **REDUCE FLASHING alone keeps the scanlines and glare.** `EffectsOff` is REDUCE SCREEN EFFECTS only, because the IA keeps the two switches apart. The new `MotionOff` is either switch: it stills the docked screen's charging fill. `WarningSteady` is unchanged.
- **Words.**
  - The KEY stamp has its own row, `KEY (door key)`, so it no longer shows the key map's keyboard key.
  - The settings preview shows two of the run's own plans (LEVEL 0 at STAIR A, LEVEL B1 at the LANDING, with their item-4 notes), so its words already have rows. It redraws on a language change.
  - Four words still have no rows: `UNTITLED`, `NO NOTES`, `NO DOCUMENTS`, `{0} NEW`.
- **No garbage per frame.** The status line, soft keys, toast, map labels and list counts are cached and compared field by field.
- **Smaller:** the reader's wheel scroll is proportional (no half-line minimum); the preview places itself at once; a desktop pointer drag is no longer pulled back to the selected row.
- **Left for the next package** (the handheld large-text layout):
  - at large text on an iPhone the phone's body reaches under the PHONE button and over the stick;
  - `NO SVC` never fits on an iPhone or iPad, where the date takes the room;
  - PH3: a close-up has no touch PHONE chip yet, and nothing calls `RaiseOnMap` yet.
- **Refuted:**
  - "Every pause drops a code-raised HOLD phone." Every pause in this game is the settings page, so D11's rule is what happens.
  - "REDUCE SCREEN EFFECTS leaves the low-warning flicker." 设置菜单 pushes `steadyWarning` as REDUCE FLASHING or REDUCE SCREEN EFFECTS (IA §8.3), so the warning is steady with either.

### D20. The handheld package (12-04 00:15)
D19's three open groups, five asks from peers that came after the core landed, and what a review of the package changed (a workflow of four lenses, each finding checked by a second agent: 8 findings, 6 confirmed and fixed, 2 refuted). What changed:

- **Only the glass takes a finger: the glass the player sees, plus 8 pt** (设置菜单's option A, 12-03 23:16).
  - Before, a finger anywhere on the drawn 3D body belonged to the phone. On an iPhone SE from 150 % text the raised body covered the stick's and the look's zones, so with the phone up the player could neither walk nor turn. That was live in main from the binding (12-03 23:22), which turned the phone on.
  - Now the shell round the glass is the stick's, the look's and the buttons'.
  - The glass is the one drawn. On an iPhone 游戏视觉's lit panel runs above and below the ink (46 pt each way on a 16 Pro at 100 %). A finger there, or one that slides off, acts on the ink's nearest point, so a thumb just under a soft key presses it. The review called this extra strip intended either way; it is kept, because lit glass that ignores a thumb reads as broken. The width is the ink's, so the stick, PHONE and BACK keep their room.
  - With a pad or keyboard in hand, a finger on the plastic off the look side does nothing. It keeps that mode, so a HOLD phone stays up under RB or Tab (the review: the first version switched to touch and dropped it). On the look side it looks, as a finger beside a pad does.
  - Not taken: their option C, a screen at most 45 % of the width. It costs columns, and the fixed grid (D21) narrows the phone anyway.
- **BodyRect and the raise's travel follow 游戏视觉's own rule.**
  - Their body stretches its 3 : 4 panel by at most 1.12 and grows it whole to cover a wider screen, up to 1.6 view heights.
  - The layer assumed a 3 : 4 screen. So on an iPhone BodyRect fell about 31 pt short of the shell on each side, and the layer slid out of register with the body during the raise. The review added the 1.6 cap, which large text on an iPhone reaches (76 pt apart at 175 % on a 16 Pro without it).
  - The box uses the kit's own bounds: 0.609 × the panel's height left of the centre and 0.589 right.
  - On a 3 : 4 screen, as on the fixed grid, the rule is the old one.
- **One lift per frame, before the body reads it.**
  - The phone host now ticks the drawn lift in its Update (order −480), right after the pose. 游戏视觉's body reads `Lift` in its own Update, which had run before the view's LateUpdate wrote it.
  - So the body stood one frame behind: 58 pt apart in the raise's fourth frame on a 16 Pro, and a blank body for a frame after the drop. This was in main before the package; the review found it.
- **PHONE SIZE counts a step only at 2 % growth** (设置菜单). On an iPad mini or a Duo's inner screen 130 % grew the phone by 3 pt, a step no one sees.
- **The warning flicker lasts 33 ms and two frames at the least** (教程设计).
  - Two frames alone are 17 ms at 120 fps, less uncapped, and nearly vanish. 33 ms is 信息设计's §8.
  - In this layer it is the placeholder's. Under 游戏视觉's body their panel (`FrontRoomsPhoneLcd.Warn`) flickers, still for two frames. The review confirmed that, and the same rule went to them with code.
- **LOW BATTERY after a short dock** (教程设计).
  - Taken from the cradle still in the last segment, the word is on again at once.
  - The warning itself (the flicker, the beep, the noise) stays tied to entering the last segment, so a short dock does not repeat it.
- **PH3 on touch: the close-up's PHONE chip** (关卡设计's `PhoneChipOffered` and `PhoneChipPressed`, 12-03 23:31).
  - A pill reading PHONE at the bottom centre of the close-up's free area, level with BACK.
  - It shows once every hint of the close-up is done. On touch the first hint is BACK's glyph on its button, with no words, so the hint line's text is empty for its 3.6 s while it runs. The chip waits until the line has been quiet, text and fade, for 0.3 s (the review: it came, went for TAP · CLOSER and came back).
  - It hides in the full view and while a keyboard or pad is in hand. It fades in with the hints (slower with REDUCE FLASHING) and takes a press only after 0.25 s, so the tap that opened the close-up cannot hit it.
  - Its touch area is at least 88 × 44 pt round the pill, plus 12 pt each side and down to the frame's bottom. There, the hidden stick's floating origin would have turned a near miss into the pull-back, which shuts the close-up as BACK. Until it takes taps, a finger there does nothing.
  - When TEXT reframes the close-up it glides with the plan: sine in-out over 0.475 s, slower at half CAMERA MOTION, at once with none or under Reduce Motion.
  - The press goes out on release as `PhoneDown`, the raise press itself, so `PhoneChipPressed` serves the keyboard, the pad and touch alike.
  - Why there: desktop and pad players read `TAB · PHONE` in the close-up's hint row at the bottom centre. BACK holds USE's place at the right and the TEXT chip the top right, so that spot is free on touch too.
- **游戏视觉's asks C1 and C2 (12-03 23:40).**
  - `FrontRoomsPhoneView.LooksAB` is false until this layer draws look B (with the dot mask), so their held panel stays in A meanwhile.
  - The ink is look A's dot colour, (11, 36, 40), at full opacity: 8.83 : 1 on their A field, where (20, 32, 29) at 92 % gave about 6.9 : 1.
- **Refuted by the review:** the body's left flank reaching 9 pt past BodyRect cannot misplace a caption, because the caption card is centred. The box takes the kit's bounds anyway, since the pad rule above reads it.
- **Not in it:** NO SVC on an iPhone or iPad. The fixed grid's strip prints it in every market (信息设计 §4.1), so it comes with the grid package.
- **信息设计 asked to hold this package (12-03 23:43),** since the fixed grid needs no large-text layout.
  - What it carries does not depend on the screen's size: touch, PH3, the warning, the dock and the lift's timing.
  - The rest agrees with the grid: on a 3 : 4 screen BodyRect's rule is the old one, and the 2 % rule only ends PHONE SIZE's row earlier.

### D21. Open: PHONE TEXT SIZE on an iPhone, on the fixed grid (asked of 系统设计, 12-04)
- **The conflict.**
  - 信息设计's grid (PHONE_SCREEN_SPEC §3, taken by 游戏视觉 at 23:40) is 144 × 192 dots, 3 : 4, everywhere. On a handheld the dot stops at the fit, so every iPhone held sideways shows about 0.10 in text at every PHONE TEXT SIZE.
  - D7 and 设置菜单's IA §8.2 promise 0.18 in at 100 % on a handheld (XAG 101).
- **Options** (sheet `images/phone_grid_choice.jpg`, to scale on an iPhone 16 Pro):
  - A: keep today's variable screen;
  - B: the grid as written;
  - C, recommended: the grid, plus double type past the fit. That is the 6 × 12 face with every dot doubled: 0.20 in, 11 columns, about 5 lines of room.
- **What waits on it:** only the text size on an iPhone. B and C share the grid's default, so the grid package goes ahead unless the answer is A.

### D22. The fixed dot grid (12-04 08:30)
平面视觉 · 信息设计's look on one grid of 144 × 192 dots: a C# port of their reference renderer (`lcd_render.py`), drawn as a dot mask that 游戏视觉's `FrontRooms/PhoneDots` shades. Four parts were built at once (type and assets, the strip, the map, the screens and view), joined by an integrator and compared with the reference screen by screen. A review followed (a workflow of five lenses, each finding checked by a second agent: 25 findings, 14 confirmed, 8 partly, 3 refuted), and 14 fixes went in. At 06:12 信息设计 answered four of our asks: three drawn in their reference, which moved from 7c477998 to 408ce7a7, and one in their spec. A second round ported all four and took a checker's one defect and two smaller points, before landing. What changed:

- **What the player gets.**
  - 信息设计's LCD: dark dots on blue-green in a lit room (look A), lit dots on black in a dark one (look B), or one look in every room with PHONE SCREEN.
  - The same 144 × 192 dots on every platform and in every language. Japanese, Korean and Chinese draw on half-dots (288 × 384), so their type stays sharp. On a desktop their dot is at least 2 px wherever the glass fits at that size, so a half-dot is a pixel or more.
  - A printed strip on top whose parts never change: the battery's 8 bars, the date on 8 seven-segment places and `NO SVC`, now on an iPhone and an iPad too. Since 游戏视觉's 08:29 landing PhoneDots reads it as a 4 × 4 box of taps, so the date stays sharp below P 3 (信息设计's ask, VL522). `LOW BATTERY` and `RECHARGE` stand in an inverse warn bar under it.
  - The map in dots: walls, doors, windows, the printed route, the trail, marks and stamps as icons, the facing arrow in eight directions, three zooms. On touch the four stamps and zoom − + stand under it one to each 24-dot column, and a thumb's key is its whole column.
  - Soft keys with an icon and a word. The reader's head stays put while the page scrolls under it.
  - In the cradle, one big battery whose charging bar rises in four steps of 0.4 s, under the same strip.
  - PHONE TEXT SIZE makes the whole glass larger, as far as the screen allows. At 1080p and 100 % the glass is 288 × 384 px. Every iPhone held sideways is at its largest already at 100 % (D21).
- **The 14 decisions** (交互设计's, binding on every part):
  - **1. One grid.** 144 × 192 dots, 3 : 4, everywhere. Text size scales the dot P, never the count. CJK screens use 288 × 384 half-dots. Single type only. Why: 信息设计's spec (PHONE_SCREEN_SPEC §3), which 游戏视觉 took; the double type waits on D21.
  - **2. P and the glass.** P = max(1, min(P_text, P_fit)). P_text is XAG 101's body height as 9 dots, times PHONE TEXT SIZE. P_fit keeps the glass within 85 % of the view's height, the safe height and 92 % of the safe width. On a CJK desktop P is at least min(2, P_fit) (N21, below). The glass is whole pixels at the bottom centre, 2.6 % of the view's height up: `ScreenRect`. Why: XAG 101's size wherever the screen has room for it, and never past the safe area; whole pixels give the shader an exact dot.
  - **3. The layer.** One RawImage over the glass: the R8 mask through PhoneDots, with the strip. `LooksAB` is true while that material exists; without the shader the layer shows a look-A copy of its mask. Why: one draw, with the looks, the backlight and the dead glass left to 游戏视觉's shader at native resolution. A missing shader still leaves a readable screen.
  - **4. Draw on change.** The mask is drawn and uploaded only when something it shows changes, and a steady frame allocates nothing. Why: the mask is drawn on the CPU, and most frames show the same picture.
  - **5. The strip.** The battery (the segments as bars, none while RECHARGE shows), the date (a DateWrong text on the 8 places, else today as MM-DD-90) and the baked `NO SVC`. Why: 信息设计 baked the strip at 12 px a dot, and its mipmaps scale it to any P without drawing it again.
  - **6. The warn bar.** RECHARGE, else LOW BATTERY, under the strip; the page moves down a line. Why: the reference's place for them, and words, not colour alone (D9).
  - **7. Docked.** `DockedScreen` is an R8 144 × 192 mask at density 1, the reference's docked screen, uploaded on change; `StripTexture` goes with it. Why: it has no words, so it needs no half-dots, and 游戏视觉's cradle shades it as it shades the held phone.
  - **8. Looks.** One mask for both looks. 游戏视觉's body resolves the held and docked look from `ScreenDark`; only the placeholder and the preview read it themselves. Why: one place decides the look, so the panel and the dots swap in the same frame.
  - **9. Input.** The targets come from the drawn layout, and a finger's pixel becomes a dot on the glass. Small keys grow for touch (the palette's to a 24-dot column each: N14, below). Why: what is drawn is what is hit, in every language and at every size, with no second layout to drift.
  - **10. Screens.** The reference's screens. The soft keys carry no key names and no unread dot; a selection shows only in key and pad navigation. Why: the glass is the device in the world, and its soft keys are already full (信息设计, N30).
  - **11. Map.** Zoom 5, 8 or 12 dots a cell, which text size never changes. The arrow snaps to 45°. A garble is one still frame. The desktop pointer is drawn into the dots and inverts what it covers. Why: the map's zoom stays its own (IA §8.2), the icon set has eight arrows, and a pointer in the dots keeps their pitch on either look.
  - **12. API kept.** Every member peers bind by name stays. New: `StripTexture`, `TextSteps()` and `DoubleTypeStep`. Why: 游戏视觉's body binds the view by reflection, so a rename would fail without a word.
  - **13. Preview.** Its own canvas, mask, strip and material: lit, alive and in `ScreenDark`'s look, on the same sample as before. Why: the preview shows the settings, not the held phone, which may be dead or dimmed.
  - **14. Words.** By English key through the language tables. U+00A0 draws as a space; a character a face lacks draws its '?'. Why: the faces were baked from the tables, and a missing glyph should show rather than vanish. Since 信息设计's rebake no memo draws a '?'.
- **What the review changed** (25 findings: 14 confirmed, 8 partly, 3 refuted). Fixed:
  - **Touch targets on an iPhone** (input-1, input-2; major). The stamp and zoom keys were 15 dots square: 24.9 pt on an SE. Now every key takes the rows from the map's name line to the soft keys (41.5 pt tall on an SE, in every language), and the floor switcher's targets run up to the glass's top. The map area does not grow. The keys' width came with 信息设计's N14 (below): 39.8 pt a key on an SE, where it was 21.6.
  - **The desktop pointer stays off the strip** (input-4, visual-10). Its tip is held to rows 14–191, checked in float32 for every glass from P 1 to 12.
  - **Every phone word reaches the checker** (api-1). The view's own `T()` wrapper is gone: each call gives `FrontRoomsLanguage.T` its key as a literal. 设置菜单's checker now counts 4 rows unused instead of 13: `DOOR`, `KEY (door key)` and `NOTE`, which the phone no longer draws, and `NO SVC`, which only the bake reads.
  - **PHONE SIZE greys** (api-2). `LargestSizePercent(For)` returns 80, the first stop, so a row still bound to it greys by the contract's rule. The brief's 100 would have offered three stops that change nothing.
  - **The first raise is warmed** (perf-1). Begin loads the language's faces, composes the strip and makes the mask texture, so the first raise does none of it in one frame. A warm that fails is logged, and the run starts anyway.
  - **Walking no longer redraws the lists** (perf-2). `Records.DocumentsVersion` goes up only when the documents change, and Notes and Documents key on it. Every walked cell had sorted, wrapped and uploaded them again.
  - **A pan within a dot draws nothing** (perf-3). The map's redraw key is the pan in whole dots.
  - **The preview frees at once** (perf-4). `Preview(null, default)` releases its textures and material. Before, only OnDestroy did, which Unity skips for an object that was never active.
  - **Quitting frees the strip and the docked screen** (perf-5, contract-2), with DestroyImmediate: a deferred Destroy may never run as the editor leaves play mode.
  - **Marks on their own cell** (visual-1, visual-2, visual-3; two of them major). A seen exit, a seen stair door and a tried lock draw on their cell at once, before their room is known, and the map's pan reaches them. Two locks in one room both show. A seen exit or stair door within one cell of a read plan's glyph is not drawn twice. The second round put them under the rooms' rows (below).
    - Why: the port had hidden a seen EXIT until its room was known, then put it in the room's middle: in an L-shaped hall, round the corner from the door. Today's map drew it at once on its cell. 信息设计 agreed (Q1, Q4, Q5; their §7.4).
  - **The placeholder's low warning dims** (visual-4). It dims the shader's backlight, and the flat field dims toward the look's dim colour, as 游戏视觉's panel does. It had faded the whole screen out, washing look A's text away.
  - **The glass before PHONE** (visual-5). On an iPhone SE at 140 % CONTROLS SIZE the PHONE button's hit circle reaches into the glass's right edge, over the list's scroll bar. The touch layer now tests the glass itself first (`TouchesGlass`), so a drag there scrolls instead of lowering the phone. In the 8 pt margin PHONE still comes first.
  - **The Notes toast** (visual-9). STAND STILL TO READ now covers the selected note whole once it reaches the note's text, as it covers a selected document. It had cut the note and left an inverse piece with no head. The second round narrowed when it grows (below).
  - **Sent on:** contract-1 (游戏视觉's body and `ScreenDark`) and visual-8 (the charger card's spaces), under "What waits", below. visual-6 (N21, the CJK floor), visual-7 (O4.1, the docked bars) and input-1's last step (N14, a wider key pitch) went to 信息设计, and their answers are in (below).
  - **Refuted:** input-3 (a pointer stuck when touch takes over: iOS has no mouse), perf-6 (the strip's atlas read cannot fail at its size), perf-7 (the redraw paths allocate only on a change, which the rule allows).
- **信息设计's answers of 06:12, in this package.** Their reference moved to 408ce7a7 (`lcd_face.py` da1fdec9). The port follows it, and every harness compares against it.
  - **N14, the touch palette** (input-1's last step). On touch the four stamps and zoom − + stand one to each 24-dot column of the glass (the soft keys' shares halved), each box centred in its column. A key's target is its whole column: 39.8 pt wide on an SE, where the 13-dot pitch gave 21.6. On the key rows every dot belongs to exactly one key, from edge to edge. Desktop and pad keep the 13-dot pitch. Why: 21.6 pt is under Apple's floor of 28 (it asks for 44).
  - **O4.1, the docked bars** (visual-7). The outline is 102 × 30 from x 19 and the bars stand at x 23 + 12k, so every bar keeps 2 clear dots to the outline, as between bars. Why: at 100 dots the 8th bar met the outline, and a full phone read as seven bars and a thick end.
  - **N40, a long Latin run in CJK text.** A run of Latin letters and digits wider than the line breaks as a Latin word does: at a hyphen of its own, else before the last column with a hyphen added. It fills the line it starts on when it can break there at its own hyphen, or when even a fresh line would have to force the break; otherwise, or with under 3 columns left, it starts the next line. Korean words still break anywhere. Before, such a run ran off its line in Chinese and Japanese, and broke between any two letters in Korean. No text the phone shows has one today (信息设计's check).
  - **N21, the CJK floor on desktop** (visual-6; their §3.2 and `Phone.json`'s note). A CJK screen's P is at least min(2, P_fit), so a half-dot is a pixel or more wherever the glass fits at P 2. At 720p and 100 % the glass is then 288 × 384 px, 53 % of the view's height; P was 1.33 there, and the 16-dot faces turned grey. Handhelds are over 2 already and keep their rule. `TextSteps()` follows the language, so a CJK desktop under 1080 px offers fewer steps (CONTRACT §4). Why: legible type wins over proportion (信息设计's §3.2).
- **The second round** (a checker read the 14 fixes again: 13 sound, one defect in the marks).
  - **The marks under the rooms' rows.** The cells' marks draw first, then the rooms' rows (their marks, the stamps, the facing arrow) over them, as the reference draws a door's mark before any room row. Why: the order the marks were recorded had decided which covered which. A lock tried beside the lit room's middle could hide the facing arrow or a stamp tile; the tile's tag still took the tap, so a tap on the lock removed the hidden stamp. The cost: a lock right under a room's row stays hidden there. D24 moves the row instead (信息设计's VL523): it gives way wherever its room has space.
  - **The toast grows from the note's text.** The band grows over the selected note only once it reaches the note's text rows; the note's padding rows alone do not pull it over. Why: a band that touched only the last padding row of a 4-line note cleared the whole note and sat high, with blank rows round the word. That case now draws as the reference does. D24 replaced it (信息设计's VL523): the band stands on the item USE acted on and grows over whole lines and whole items.
  - **The dim without the shader, once.** The look-A copy's alpha is the backlight, over a field held at look A's dim colour, so the glass shows the shader's own lerp once. The first round also faded the whole layer, so the copy dimmed twice.
- **The check before landing.**
  - The gate (08:30, run again after 游戏视觉's 08:29 landing): macOS and iOS, 0 errors, 12 overrides (the package's 10 files, plus the records and the touch layer that the fixes added; the host, unchanged, left the package).
  - Sheet `images/phone_grid_keys_dock.jpg`: N14's six keys under the touch map (en, zh-Hans, double type; the last panel shows each key's target, its whole column) and O4.1's docked battery, round 1 beside the landed port, both drawn through the reference at P 3.
  - The integration harness, against 408ce7a7 and 信息设计's assets as of 06:29: 780 cases. 709 equal the reference dot for dot. The other 71 each have a named reason: 13 designed differences (below), 41 from the marks on their cells and 17 from the Notes toast. The 98 cases with a model of a fix all equal it.
  - The type alone: 457,745 wraps in every language, lines and broken words, all equal to the reference's; 102,960 of them try N40.
  - The map alone: 533 cases at both densities, all equal to the reference with the designed differences.
  - The touch targets on 116 touch maps: six keys, one column each; every dot of the key rows answers exactly one key.
  - All ten languages load without a warning, and no memo draws a '?'.
  - Compiled only, so they go to the combined test: the warm-up, the preview's release, the release at quitting, the placeholder's dim with and without the shader, the glass before PHONE, the pointer's pixels, N21 on a CJK desktop, N14 on a device and the marks' layering in play.
- **Designed differences from the reference.** Each is a choice:
  - The reader stops at its last full page; the reference scrolls past it (11 cases, all CJK).
  - Documents scrolls by whole items (N35; 2 cases).
  - The map's pan reaches a cell's mark off the known floor: its extent takes in the marks' cells (14 cases at 76a6ae91). Marks on their own cells are the reference's own since 76a6ae91, with the rooms' rows giving way to them (D24).
  - Notes scrolls by lines and, with keys and a pad, keeps the selected note whole in view, as Documents keeps its item; the reference's single-type lists start at the top. The selection itself, and the toast over the note USE acted on, are the reference's own since 76a6ae91 (decision 10, N32; D24).
  - Where a window meets another edge, the ink wins, so window ends are closed and walls get no holes. The reference's result depended on the order the rooms were built in. 信息设计 signed it (Q2) at 11:46: since d0a605b7 their reference draws every window's clear row first and every edge's ink after it, as the game does. It is no longer a difference (D24).
  - Game data the reference never draws: an edge takes the stronger of its two sides' kinds; an open edge is a passage for the trail; walls double only where the plan shows the floor's outside; with no lit room the map centres the known floor. Where the sides agree, as on every reference floor, nothing changes. A room's stamps stand in the palette's order, door, key, note, ?, as the records keep them as bits; the reference took them in the order it was given until 信息设计 signed this order at 11:46, and since d0a605b7 it draws them so too (D24). The order of the rooms with stamps still differs: the game takes them by room id, the reference in the order of their first stamp (D24). An L-shaped room's centre on its nearest cell is the reference's own since 76a6ae91.
  - The strip: the GPU's mipmaps stand in for the reference's resize at each P (信息设计's check: a worst mean of 0.0230, within their 0.032). A DateWrong text keeps its first 8 places. The `NO SVC` legend is always printed.
  - No double type (decision 1; D21).
  - The desktop pointer is drawn in the dots; the reference has none.
- **What this replaces.**
  - D7's size (ten lines, 36 % of the view, PHONE SIZE): the dot P of decision 2. At 1080p and 100 % the glass is 288 × 384 px, where D7 gave 292 × 389.
  - D8 and D9's status line: the strip prints the battery, the date and `NO SVC` at all times, and the warn bar takes the two warnings. There is still no time of day.
  - D8's stamp words and zoom steps: icons, and 5, 8 or 12 dots a cell.
  - D12 and D13: PHONE SIZE is gone. The preview's whole-screen frame now shows PHONE TEXT SIZE, and `TextSteps()` carries the 2 % rule over to it.
  - D14: the docked screen is the 144 × 192 mask, its bar rising in 0.4 s steps or standing as an outline; no half tone. The strip runs above it, date and `NO SVC` included; the big battery still has no words. 游戏视觉's charger draws the same outline when no mask comes (their 08:29 landing).
  - D18 and D20: the ink-only layer gives way to the dots through PhoneDots, with the inverse parts knocked out in the mask, and `LooksAB` is true. The glass is always 3 : 4, so the widening and the blank lit glass round an iPhone's screen are gone.
  - D19: the reader's head is pinned (N12, the spec's side). The meta line joins with a plain " · ", as the reference does (N61), so a "·" may start a line. The four missing words have rows. The soft keys follow the spec's cascade. `WarningSteady` takes REDUCE SCREEN EFFECTS too (spec §9).
- **What waits, and on whom.**
  - **D21, the double type** (系统设计's A77, with Red). `DoubleTypeStep` is 0 and no double-type screen is built. Until it is answered, PHONE TEXT SIZE has one step on every iPhone.
  - **`ScreenDark` in 游戏视觉's body.** Bound already: their 05:43 landing reads it, with `RoomDark` under it. It takes effect as this package lands, so nothing is left to bind. 设置菜单's PHONE SCREEN row then needs only 系统设计's word, as their other phone rows do. It cannot wait on `LooksAB`, which is false outside a run (CONTRACT §4).
  - **The charger card's spaces** (visual-8): done 12-04 08:57–08:59. The rows hold a U+00A0 between number and unit (设置菜单), so does the card in 关卡设计's game file (`phone_card_nbsp`), and 叙事设计 checked the words; in the reader "(3 m)", "(6 m)", "(10 футов)" and "(20 футов)" stay whole.
  - **N30, key hints beside the phone** (信息设计, 06:12). On desktop and pad, off the glass, in the game's key-hint style; 交互设计 places them once 教程设计 decides when they show; none on touch. Until then nothing on screen teaches 1 / 2 / 3, Q, [ ], PageUp and PageDown or the right-button pointer. 教程设计 decided the when at 08:52 (keyboard and pad only, while the phone is up, at most three, each gone at its first use or after 60 s); 交互设计 builds it next.
  - **信息设计's word on the second round's two choices:** answered at 09:32 (VL523) and built in D24. A room's row gives way to a cell's mark, and the toast covers the note or document USE acted on; over a tall note the words in blank rows are meant.
  - **`NO SVC` in `passed_keys.txt`** (设置菜单): listed (line 276), so the checker no longer counts the row unused.
  - **The combined test:** the first raise; the low dim on the placeholder against the 3D body, and without the shader; the preview opened and closed many times; play entered and left twice, then quit, with no hidden-texture warning; a drag on the list's scroll bar under PHONE on an iPhone SE at 140 % CONTROLS SIZE; the six palette keys under a thumb on an iPhone; a raise in a lit and in a dark room (the panel and the dots swap in the same frame); a lock tried beside the lit room (the lock and the arrow whole, the row moved aside: D24); a dock at 3 bars (the 4th rises in four 0.4 s steps, 2 dots clear of the outline, and the strip shows the date and `NO SVC`); a CJK language (the held glass 288 × 384, the docked screen 144 × 192), also in a 720p and a 1366 × 768 window (P 2); the strip's mipmaps on an iPhone at its real P.

### D23. Two fixes after the grid (12-04 09:01)
Two peers each found one thing the grid got wrong, the morning it landed. Both fixes are in `FrontRoomsPhoneView.cs` alone (`fr land land_viewfix`; the gate at 09:00: macOS and iOS, 0 errors).

- **The docked battery counts whole segments** (教程设计, 08:52).
  - **What the player gets.** In the cradle the big battery shows the whole segments stored, solid (0 to 7), and the next one rising. All eight stand solid and still only at 100 %. The strip above it counts as it does in the hand: a part-filled segment is a bar.
  - **Why.** The big battery took the strip's count, which rounds a part-filled segment up. From 87.5 % on, the last 30 s of a top-up, a charging phone showed eight solid bars and nothing rising: it looked full, and a player could take that as the cue to leave. 信息设计's spec §6.7 counts whole segments, and so does 游戏视觉's charger when it draws without the mask.
  - **The check.** The rule in float32 over 200,001 charges from 0 to 1: eight solid only at full, the strip never more than one bar ahead of the solid ones, and one bar rising at every charge below full. The old rule showed eight solid from 87.501 %.
- **The glass keeps to the bleed safe area** (设置菜单, 08:51).
  - **What the player gets.** On the iPhone Duo's outer display the raised phone is one glass in all three of iOS's states (camera at the bottom, turned over, and settled): 297 × 396 pt, centred. PHONE's disc stays off it at CONTROLS SIZE 100 and 120; at 140 its edge reaches 25.3 pt onto the glass, its centre off it. Every other device is as before.
  - **Why.** The glass was centred in iOS's own safe area. On the Duo's outer display iOS folds the camera's band into it (84 pt on the left once it settles), so the glass stood 42 pt right of the centre the touch layout keeps clear, under PHONE: 13.7, 40.5 and 67.3 pt of the disc on the glass at 100, 120 and 140, its centre on the glass from 120 (设置菜单's script). The HUD and the touch layout already keep to the bleed safe area (`FrontRoomsHandheld.BleedSafeAreaPixels`: iOS's, less a camera band iOS folded in), so the glass now does too, in `EnsureMetrics` and `TextSteps`. The HUD reads that area every frame already, so it costs nothing.
  - **The check.** The glass's rule (`Measure`) in Python for the three states, on both areas: the glass is 124 pt or more from the camera in each (140 pt or more before), and it no longer moves or changes size when iOS settles (before: P 5.81, 5.28 and 6.19 px, in three places).
- **The combined test adds:** a dock above 87.5 % (seven solid and the eighth rising until 100 %, then eight still); the Duo's outer display in its three states at CONTROLS SIZE 100, 120 and 140 (one glass, PHONE clear of it to 120).

### D24. A room's row gives way; the toast covers what USE acted on (12-04 11:26)
平面视觉 · 信息设计 answered the second round's two choices (D22, "What waits") at 09:32: VL523, their spec §7.4, §6.3 and §6.6, and their reference, which moved from 408ce7a7 to 76a6ae91. Both answers are ported line for line, in `FrontRoomsPhoneMapDots.cs` and `FrontRoomsPhoneScreens.cs` alone (`fr land land_rowsgive`; the gate at 11:03: macOS and iOS, 0 errors, 2 overrides). No call, member or record changes. The tried lock still comes in through the 3-argument `AddMark`, on the cell 关卡设计's `PhoneLockCell` gives: in front of the door, on the side it was tried from. The 4-argument overload for the door's edge was stopped and will not land (our 09:34 note to 关卡设计). 信息设计's live file is now ee48c0bd, which changes one comment only. A second agent checked the staged port and found no defect. At 11:46 信息设计 signed two of the port's map choices (VL524; their spec §0, 11:42): where a window meets another edge the ink wins (D22's Q2), and a room's stamps stand in the palette's order, one of each kind. Their reference moved to d0a605b7 (`lcd_face.py` da1fdec9 unchanged), which draws both as the game does. It differs from 76a6ae91 only there and in ee48c0bd's comment. The port did not change. It was checked again against d0a605b7 as it stands, with nothing reordered or patched (The whole port, below).

- **A room's row gives way to a cell's mark** (信息设计 §7.4).
  - **What the player gets.** The same on desktop, iPhone and iPad. A tried lock, a seen EXIT or stair door, and the plan's stairs, exits and YOU ARE HERE stand on their cells. A room's row (the facing arrow, the room's station and document marks, its stamps) stands on the room's centre unless it would touch one of them. Then it moves by half cells to the nearest place in its room that touches none: the nearest first, then the more upright move, up before down, left before right. So they show whole wherever the room has space. On the sheet a corridor's row moves 1½ cells left, an office's ½ cell up, and a stairwell's a cell up off the plan's stair.
  - Where no place in the room clears everything, the row takes the nearest place that touches no plan glyph and no mark on another room's cells. Its own room's marks that it touches there join it, after its marks and before its stamps, one of each kind. Where no such place exists either, it stays on the centre: its own room's marks join it, and another room's mark or a plan glyph stays under it. That happens mostly at zoom 5, where a cell is 5 dots and a glyph 7, or beside a room of one or two cells.
  - The cells' marks still draw first and the rooms' rows over them, so no cell's mark covers the arrow or a stamp. Rooms' rows do not give way to each other.
  - A stamp tile answers a tap where it is drawn, moved or not (decision 9). Where two rooms' rows overlap, the tile drawn last answers; an arrow or a mark drawn over an earlier room's tile passes a tap on to that tile.
  - **Why.** 信息设计 counted every cell within 2 cells of a room on two floors: 7,398 cases, with 0, 1 or 2 stamps, at zoom 5, 8 and 12. With the room's row on top, as landed at 08:30, 1,623 locks lose dots (21.9 %). With the row giving way, 126 do (1.7 %), none in its own room; 106 of them are at zoom 5. The plan's glyphs covered fall from 856 to 163, and 84 % of the moves are a cell or less. Moving the lock instead hides none, but takes 1,646 locks off their cell, 1,158 (off the row) or 1,453 (into it) past the cell's edge into the next room. A lock off its cell no longer says which door.
  - **The check.**
    - 信息设计's 7,398 cases through the port: every mask equals their reference dot for dot, once the reference takes a room's stamps in the game's order (below). In that order the reference counts exactly what the port draws: 128 locks lose dots (106, 18 and 4 at zoom 5, 8 and 12), none in the row's own room; 179 plan glyphs are covered; 199 locks join their room's row, 174 of them past their cell's edge; a row moves in 1,849 cases, 1,494 of them by a cell or less. VL523's 126, 163, 194, 169, 1,866 and 1,560 are the same rule with the key stamp before the door. Since d0a605b7 the reference takes that order itself. Every mask equals it as it stands (14,796 runs), and so do the layouts, the moves and all seven counts, case for case. VL524 counts the same.
    - The map harness: 1,145 cases at both densities, all equal to the reference with the designed differences (below). They hold 2,921 rooms' rows. A row moves in 493 cases, a cell's row joins in 244 (372 joins), and an unknown room's row waits in 469. The checker's 600 cases made to break it: every layout equal item for item. Against d0a605b7 as it stands, 1,984 of the 2,290 runs equal it. The other 306 (153 cases) each have a mark off the known floor and equal it with the extent (below).
    - Touch: a tap on every dot of every stamp tile answers that tile: 677,718 taps over 7,398 tiles (4,921 on a row at its centre, 2,287 on a moved row, 190 where a cell's marks joined), and 289,418 on the map harness's cases. The checker's 9.76 million taps, one on every dot of every map area, all answer what is drawn there.
- **The toast covers what USE acted on** (信息设计 §6.3, §6.6).
  - **What the player gets.** The same on desktop, iPhone and iPad. STAND STILL TO READ stands over the note or document USE acted on: the selected one with keys or a pad, the one tapped with a finger. Notes now does as Documents did. The band covers whole lines and whole items. Where it is taller than the item, it grows evenly about it and stays inside the list, from the row above the first item to the row over the soft keys' rule, so it never takes the heading's rule. Then it takes in every line it touches and every note or document whose text it reaches. No line is sliced, and no note or document is left as a head or a tail. Over a tall note the words stand in blank rows, as 信息设计 means: the note acted on is cleared whole. With no item acted on in view, the band takes the content's middle and grows the same way.
  - **Why.** 信息设计 counted every note in ten languages, single and double type, and with none acted on: 54 cases. The rule as landed at 08:30 (the middle band, grown over the selected note once it reached the note's text) left a note as a head or a tail in 34 and missed the note acted on in 13 of 34; theirs does neither. In Documents a band taller than the item cut the heading's rule or the next item in 8 of 62 cases: the two-line bands of German and Russian over the first document, and Russian, Japanese and Korean in double type. None now.
  - **The check.**
    - 283 screens: Notes with the selection shown and hidden, with a ForeignNote line, with none acted on and a long list; Documents the same. 276 equal the reference. The other 7 show the selection, and our scroll keeps it in view (below); each equals the reference with that scroll. The reference itself cuts no item and no line in them, and covers the item acted on in every one.
    - The checker's 1,374 screens in six languages (long notes, the last note, a ForeignNote of one and of three lines, one-line lists, the warn bar, empty lists, none acted on, items past the last drawn, long Documents): 1,059 equal; the other 315, all with the selection shown, equal the reference with our scroll.
- **The whole port**, against 76a6ae91 and 信息设计's assets of 06:29. After 11:46 a verifier and a checker ran it again against d0a605b7 as it stands. The 7,398 cases, the map harness, the taps, the 283 toasts, the 780 screens and the type give the same counts (above and below). Both signed choices hold dot for dot. On VL524's sample map the window ends that changed (3 dots at zoom 5, 3 at zoom 8, 2 at zoom 12) are ink in the port. In 信息设计's 240 single-type cases the 60 that changed are map screens, and the port draws them as d0a605b7 does. On 1,200 dense small floors made to break it, at three zooms (3,600 cases), d0a605b7 draws the same in any edge order. There the port equals it at 42,824 of the 42,840 dots where a window's clear row meets another edge's ink; the other 16 lie under rooms' rows that the two order differently (below). On 24,633 sequences of one room's stamps, in every order and with repeats (3,312 groups), d0a605b7 draws each group alike, and the port equals it in every group.
  - The integration harness: 780 screens. 753 equal the reference dot for dot. The other 27 are designed: the reader's last full page 11, Documents by whole items 2, the map's extent 14. By page: Notes 146 of 146, Documents 133 of 135, the map 292 of 306.
  - The type alone: 456,929 wraps, all equal; 102,960 of them try N40.
  - A steady redraw allocates nothing. The map's table of moves is built once, at the first map drawn (about 51 KB).
  - The redraw on this Mac (a Release build, timed with the code fully optimised, as in a Unity build): 0.04 ms on the harness floors, as before; 0.21 ms on a whole floor of 81 chunks with 42 rooms' rows, 25 locks and 68 stamps (0.27 as landed at 11:26, 0.23 before the port). The 0.70 and 0.59 first given here were timed before .NET had optimised the code. It grows with the floor's marks and stamps, to 5.6 ms at zoom 5 on the worst floor timed, with a lock on every other cell and four stamps and a document in every room (12 before the port). Every whole floor timed is faster than before the port, at every zoom (What waits, below).
  - Sheet `images/phone_rows_give_way.jpg`: 11 cases, main as landed at 08:30 beside the port and the reference (look A, single type). Every port tile equals the reference's.
- **Designed differences from the reference, now** (D22's list, edited to match).
  - Gone, now the reference's own: marks on their own cells, with the rooms' rows giving way to them; the Notes selection, and the toast over the note acted on; an L-shaped room's centre on its nearest cell (the reference's `centre` is `RoomCentre` since 76a6ae91). Gone at 11:46, signed by 信息设计 and drawn so since d0a605b7: ink wins where a window meets another edge (D22's Q2); a room's stamps in the palette's order, door, key, note, ?, one of each kind, as the records keep them as bits.
  - Remain, each a choice:
    - the reader stops at its last full page (11 cases, all CJK);
    - the lists scroll, Documents by whole items and Notes by lines, and with keys and a pad each keeps the selected item whole in view; the reference's single-type lists start at the top (2 cases, and 7 of the 283 toast screens);
    - the map's extent takes in a mark's cell off the known floor, so the pan reaches it (14 cases);
    - the order of the rooms with stamps (found in the checks against d0a605b7). Rows form in the order they first appear, in the port and in the reference: the marks' rows as recorded, then the rooms with stamps, then the arrow's room. The records keep stamps as bits, with no order of placement, so the game takes those rooms by room id, south to north, then west to east. The reference takes them in the order of their first stamp and keeps that, as its floors have no room ids (信息设计, 11:46). The order decides which of two overlapping rows is on top, and at times where a row stands. The 7,398 cases, the map harness and the 780 screens never show it: they place stamps in that order, or the order moves nothing there. Placed against it, the reference differs in 44 of 655 random cases with stamps in two or more rooms (3 to 362 dots; in 7 a row stands elsewhere), in 175 of 900 cases made to break it (2 to 577 dots; in 24 a row stands elsewhere) and in 23 of the 3,600 dense ones (above). Given the rooms in the game's order, it draws exactly the port in all of them;
    - game data the reference never draws (D22's list);
    - the strip by mipmaps; no double type (D21); the desktop pointer.
- **One count for 信息设计.** VL523's office and counts place the key stamp before the door. The game cannot: a room's stamps are bits, drawn door, key, note, ?. On the office the reference's two orders differ by 162 dots, and the map landed at 08:30 hid 5 of the lock's 33 dots there, where VL523 shows 3. Whether VL523 is redrawn in the game's order is 信息设计's call; nothing in the port waits on it. Answered at 11:46: VL524 draws and counts VL523's cases again in the game's order (`game_order_sheet.py` ce47121a; rerun on our side with the same check text). Its counts are the port's (above). Its office row reads door, then key, and on its office the 08:30 map hides 5 of the lock's 33 dots, not 3.
- **What this replaces.**
  - D22's second round, "The marks under the rooms' rows": the order stays, but a room's row now moves off a cell's mark wherever its room has space. A lock stays under a row only where nothing in the room clears it, and never in the row's own room.
  - D22's review, "The Notes toast", and its second round, "The toast grows from the note's text": the band stands on the item USE acted on, shown or not, and grows over whole lines and whole items.
  - D22's "What waits", 信息设计's word on the two choices: answered here.
  - CONTRACT §4 says so: 关卡设计's `AddMark`, `Station` and `DocumentSource`; 平面视觉 · 信息设计; 设置菜单's PHONE MAP ARROW.
- **What waits.**
  - **The row search on a crowded floor:** done 12-04 15:13, in `FrontRoomsPhoneMapDots.cs` alone (`fr land land_rowsfast`; the gate at 15:13: macOS and iOS, 0 errors). The same on desktop, iPhone and iPad: a pan over a crowded floor is smooth again, with every dot and tap as landed at 11:26. Each redraw had scanned every mark and stamp on the floor at every place it tried for every room's row. On a whole floor at zoom 5 on this Mac, that took 92 ms with all four stamps in every room and every door locked, and 4.2 ms with 120 locks and 327 stamps. Now each room's row checks its places in one pass, against only the cells' marks and plan glyphs near its room. Every room's row is still searched, seen or not, as a join changes what later rows meet. Compiled side by side with the port as landed, every mask, tag and layout is the same: on the 1,145 map cases, 信息设计's 7,398 cases, the 600 made to break the port, the 780 screens, 147,054 draws of nine test floors, and a checker's 384,000 random floors and more (1.29 million draws). Two checkers tested it; the one defect, where dots pass the int range (no floor does), is fixed. Timed fully optimised (The whole port, above), those two floors now take 1.6 ms and 0.39 (3.0 and 0.61 before the port). The combined test's pan on the oldest iPhone (below) checks a device.
  - **VL523's stamp order:** 信息设计's (above). Answered at 11:46 (VL524); nothing waits.
- **The combined test adds:** a lock tried beside the lit room's middle with PHONE MAP ARROW on, at zoom 5, 8 and 12, on desktop, an iPhone and an iPad (the lock whole on its cell, the arrow and the stamps whole, the row moved inside the room; at zoom 5 a narrow room may still cover it); a stamp placed in a room whose middle holds a seen EXIT or the plan's stair (the glyph whole, the row moved off it); a one-cell room's locked door tried from inside, with a stamp placed (the lock joins the room's row, before the stamp); on an iPhone, a tap on a stamp tile of a moved row (that stamp comes off, and nothing else); USE on a note while walking, with keys or a pad and with a finger, also with a ForeignNote line showing (STAND STILL TO READ over that note, no note and no line cut; over a 4-line note the words in blank rows); USE on the first document while walking in German and in Russian (the heading's rule stays, no document cut); a pan at zoom 5 over a floor with many locks tried and many stamps, on the oldest iPhone we test (no hitch).

## Sources (from the report and its notes; read there)
- GTA phone mobility: https://www.grandtheftwiki.com/Mobile_Phone · Alien: Isolation tracker focus: https://www.thesixthaxis.com/?p=230119 [snippet] · Far Cry 2 map in hand: https://en.wikipedia.org/wiki/Far_Cry_2
- Fallout 76 Pip-Boy close lag: https://techissuestoday.com/fallout-76-pip-boy-lag [search summary]
- Hold vs toggle: https://gameaccessibilityguidelines.com/avoid-provide-alternatives-to-requiring-buttons-to-be-held-down/
- Text size and 200 %: https://learn.microsoft.com/gaming/accessibility/xbox-accessibility-guidelines/101
- Grips and targets: http://www.uxmatters.com/mt/archives/2013/02/how-do-users-really-hold-mobile-devices.php
