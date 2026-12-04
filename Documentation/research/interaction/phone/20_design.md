# Player phone · 交互设计's part: handling, dock, screens, touch

*Line 交互设计 (`interaction`), account E, session local_8cbd5f41 (sub-chat of 系统设计 E). Stage: built and landed (the core, 2026-12-03 23:05, LANDINGS.md); section 4 records what was settled while building. Started 2026-12-03 20:30. This file is updated in place; the peer surface is `CONTRACT.md` beside it.*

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
- **Warning:** one backlight flicker (two frames down to 35 %); with `SteadyWarning` one smooth dim instead (0.3 s down to 60 %, 0.6 s, 0.3 s back). Under 游戏视觉's body the warning is its panel's (D18).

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
- **Moving together.** `Lift` is the eased pose the layer stands at. The layer and the body both stand (1 − `Lift`) × the body's top low. That top is the antenna knob, 0.430 × the screen height above the screen. So screen and body move as one during the raise and the drop.
- **BodyRect and the touch box follow the body** while `DrawBezel` is false. Captions clear the knob, and a finger on the shell counts as on the phone.
- **The screen keeps 3 : 4** (游戏视觉's ask C, taken).
  - When 19 columns need more width than 3 : 4 gives, the phone comes closer (taller) rather than wider: what a hand does with small print. Body A then frames the screen without stretching.
  - It widens only where the safe height stops it:
    - an iPhone in landscape: about 1.1 at 100 %, wider at larger text;
    - an iPad at 200 %: about 0.83.
  - It never passes the safe height. Before, at extreme sizes, it could.
  - The cost: at large text on a desktop the phone covers more of the view (200 % at 1080: 454 × 606 instead of 454 × 466), and PHONE SIZE may have nothing left to change (LargestSizePercent is 80 there).
- **Ink only under the body** (游戏视觉's ask A, inside 系统设计's 21:26 division).
  - With `DrawBezel` false, the body's 3D panel is the LCD: backlight, dot grid, glass, glare, lit, low and dead, and the low warning.
  - The layer draws the ink alone at 92 %, and nothing while dead.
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

## Sources (from the report and its notes; read there)
- GTA phone mobility: https://www.grandtheftwiki.com/Mobile_Phone · Alien: Isolation tracker focus: https://www.thesixthaxis.com/?p=230119 [snippet] · Far Cry 2 map in hand: https://en.wikipedia.org/wiki/Far_Cry_2
- Fallout 76 Pip-Boy close lag: https://techissuestoday.com/fallout-76-pip-boy-lag [search summary]
- Hold vs toggle: https://gameaccessibilityguidelines.com/avoid-provide-alternatives-to-requiring-buttons-to-be-held-down/
- Text size and 200 %: https://learn.microsoft.com/gaming/accessibility/xbox-accessibility-guidelines/101
- Grips and targets: http://www.uxmatters.com/mt/archives/2013/02/how-do-users-really-hold-mobile-devices.php
