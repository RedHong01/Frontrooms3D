# Player phone · system spec (N8, N9, I7, L9)

*Owner: 系统设计 (the data in `systems.json` and this spec). Status 2026-12-04d: in main since 2026-12-03, on in every map run from 23:22 on desktop, iPad and iPhone, on the fixed dot grid since 12-04 08:30, NO CHARGER since 14:24, its settings rows since 14:54, its key hints since 17:18, their PHONE HINTS row since 18:01 and double type since 18:54 and the set's hand-off close-up since 18:57; not yet played. Red decided the research's proposal and nine questions on 2026-12-03 with "全部按推荐" (A64–A73), and A74 (the body), A76 (the view's dim) and A77 (PHONE TEXT SIZE on an iPhone) on 2026-12-04, again "全部按推荐". A75 (charging set, starting charge, stairwells) was settled by 关卡设计 on 12-03 under Red's delegation; Red can overrule. Red decided A79 (the phone's sway, its put-away and RUN) on 2026-12-04 23:55: option 3 without the automatic return; and A78's last three questions with A79's bring-back order on 2026-12-05 00:39 ("全部按推荐", 交互设计's chat). Research: `../research/reports/游戏内 随身智能设备 界面调研.md` and its notes in `../research/research_notes/游戏内 随身智能设备 界面调研/`. Every number marked "start value" is a starting point for playtests, not a sourced fact.*

Red's ask (2026-12-03, this line's chat): "我目前需要做一个游戏内的UI，一个能够随时拿出来看的手机。就像是黑暗欺骗里的那个用来显示玩家在哪的平板电脑一样，但是这个东西它有电量限制，因此玩家如果一直拿出来保持查看的话，会导致手机的电量逐步耗尽，届时玩家就不能使用手机并且需要寻找电源，我目前在游戏里因为做了很多power outlets，玩家在office/security区域找到charging set之后，就能够利用level 0里随处可见的power outlet充电。"

## 0. Rules that bind every part

- **Never a radar (rule 11), widened by A69, A70, A72 and A73.** The Relay and its state are never on the HUD, and nothing the phone does may vary with the Relay: not its map, sounds, drain, glitches, nor whether it stays raised. A phone that buzzes, flickers, drains or drops in step with the Relay is a radar by another name.
- **Only careful reading pauses (A43), sharpened by A67.** The wall plan's close-up pauses because the player stands at it; its stored copy on the phone does not.
- **Era lock.** Nothing after 1993, no real brands; the in-game date is today's month and day in 1990.
- **Three platforms, one phone.** Screens, states and numbers are identical on desktop, iPhone and iPad; only input differs.
- **Darkness is never cover.** The screen's glow neither reveals nor hides the player; the phone is not a light.
- **Audio contract.** Game code only posts events; 声音设计 owns the sounds.

## 1. The device (A65; A74)

- A retro-futurist handheld. The test for every detail: could a fictional maker have built it by 1990? No real brand, no signal: it cannot call, text or go online.
- A backlit monochrome LCD. This is the era's own reason for a short battery: backlit handhelds of 1989–90 emptied their cells in hours, while unlit ones ran for days.
- **Body (A74, Red 12-04: the handset).** A cellular handset of the period (antenna, keypad) carrying a bigger screen than real 1990 handsets had. This keeps Red's 手机, and "no signal" explains why it only maps and files. The other options were a palmtop organiser, more true to the period but less readable as a phone, and a security data terminal.
- **How it knows the room** (fiction for 叙事设计 to write): the building's ceiling sensors tell it which room it is in, at room level only, as the 1989–92 infrared badge systems did. It knows nothing about anyone else in the building.
- The player carries it from the start.

## 2. What it offers (A64)

| Screen | What it holds | Decision |
|---|---|---|
| Map | Plans the player has read and rooms the player has walked; the current room lit; the walked trail; stamps; marks for things seen (section 7) | A66 |
| Notes | One writer-authored line per document read, struck through when used (section 8) | A71 |
| Documents | The full text of every plan, memo and terminal page read, newest first, with floor and room; unread entries marked | A71 |
| Status line | Battery segments and a clock showing the in-game 1990 date | A69 |
| Not offered | Camera, calls or messages, any threat sensing, a flashlight | A64 |

Functions arrive as the world hands them out. The map wakes with floor 1's plan at the forced first-room read. Notes and Documents file the first memo read. Charging starts when the set is taken (section 6).

**Changing screens (A85; Red 12-05 16:18, "B 点阵版", after picking the settings' 4 · RE-DEAL, A84, and asking for the same motion language on the phone):** the new rows jump in from the side of the key pressed in two character steps (12 → 6 → 0 dots; 24 px on desktop, as the settings), and the old rows jump one step aside, then two, in a wave from the top, staying until a new row covers them, so no frame is blank; under each landing list item a dotted tick, dense then sparse, for 4 frames (a new screen mark, agreed by 信息设计 12-05 16:24: one dot whatever the type, mask ink, only under list items drawn whole). Over in about 0.2 s; no key or tap waits for it, and a new press always wins. It deals on keys 1 2 3, the pad's Y (always from the right), a soft-key tap, OPEN on a stored plan, the reader's open (from the right) and BACK (from the left), a floor step on the map (the map area alone, the floor name cuts) and a newly filed document (its card alone). It stays today's cut for in-page moves (selection, scroll, zoom, pan, stamps), phone events, the raise (in, then on), the settings preview, and taking the stairs with the Map up (the world's floor change covers it; 系统设计 confirmed 12-05 16:2x). Off with CAMERA MOTION 0 %, iOS Reduce Motion, REDUCE SCREEN EFFECTS or REDUCE FLASHING: nothing moves, the rows are rewritten in place top to bottom within 0.06 s (系统设计 confirmed). The same seconds and dots on desktop, iPhone, iPad and Duo, in every language. In main since 12-05 17:23 (交互设计, land_phonedeal; its phone_motion SPEC §6-§8); not yet run in Unity.

## 3. Handling (A72)

- One input raises and lowers the phone on every platform. It is a toggle by default, with an optional hold mode in settings. Lowering is instant in its rules: from the press the player has full speed, no drain and nothing to read; the screen goes dark at the press (0.10 s, on every platform) and the phone then retracts (游戏视觉's 0.30 s) (A79; 系统设计's ruling, 12-04). Bringing it back is the mirror, "in, then on": the phone returns dark and its screen starts to light in the last ~50 ms before it settles, half lit at 0.08 s (A79, Red 12-05 00:39). Raising takes 0.35 s, a start value, because no source gave timings.
- While raised, the player moves at slow-walk speed (Shift's speed) and cannot pick things up. RUN puts the phone away (the same put-away) and the run starts at once; the phone stays away until the player brings it back (A79, Red 12-04 23:55: "方案3，不自动拿回"). Nothing else lowers the phone, and nothing lowers it by itself: not a hit, a chase, low charge or zero (RUN is the player's own input). As built 12-05 01:36 (交互设计): RUN works so on every input; in hold mode the phone stays down while the key is held; a dead phone behaves as a live one; an open reader shuts with the same press; a run held into a raise yields to the raise. Winded: 系统设计's ruling (12-05 01:38, Red can overrule) is that RUN still lowers the phone, with no run, so the rule has no exception; built 12-05 06:13 (交互设计, land_held).
- The held phone sways and tilts with the walk and leans with the turn's momentum; putting it away reads as putting it away, the screen dark first and then the phone retracting, on the set-aside and on RUN alike (A79, Red 12-04 23:43; the motion is 游戏视觉's, the drive 交互设计's). As built 12-05 02:29 (游戏视觉, path A by Red 02:17:59): the hand swings the phone to the body side, shrinking to ×0.77 as it leaves, and brings it back dark, waking as it settles. The sway follows the direction of travel (Red 02:19:35): walking ahead the bob is larger than the side sway (16 against 6 px on an iPhone 16 Pro, lowest at each footfall), a sidestep sways across (14 px), a turn on the spot sways across only (21 px, no bob); RUN darkens the phone and it swings off with the first steps' bounce. Desktop keeps the vertical lower (D1) for now. The dark beat is live in play; the sway shows once 交互设计's A78 build lands. At zero the screen dies and the phone stays in hand until the player lowers it.
- Body-opening a door still works, because it is walking. Pulling a door shut, touch-close and peeks with the phone up are for 交互设计 to propose (section 14).
- The raised phone keeps a fixed on-screen size that does not shrink with field of view. On desktop it sits at the right as well (A1, Red 12-05 08:07 "右边 + D2": the body 24 px from the right edge, a third of the key hints showing, at 100 %), and it is set aside sideways like the handhelds (D2); this replaces the slide from 125 % (A78 1b, 12-04 20:45). In main since 12-05 10:00 (交互设计, land_deskright; 游戏视觉's body follow-ups 10:03, WebGL's desktop keeps the aside too). On iPhone and iPad it sits at the far right, never over the left stick, and leaves at least 50 % of the picture in view, so the player reads the map while walking (A78, Red 12-04). Red picked option A of 交互设计 + 信息设计's proposal (20:39; `../research/interaction/phone/handheld_place.md`): the whole body never past the screen's middle, one size per display (every iPhone unchanged; the Duo's outer display 341.7 pt, the iPad mini 574.5 pt; larger iPads and the Duo's inner display unchanged at 100 %, growing only to the middle). It stays at the right always, never mirrored (20:37), and the LEFT-HANDED switch goes, so the movement stick is always on the left (20:45; gone since 20:52, 设置菜单与画质预设). Narrow iPad windows (Slide Over, a narrow Split View) are not capped for now (20:45). In main since 12-05 04:35 (交互设计, land_a78). Its text sits on one 144 x 192 dot grid on every platform (交互设计, 12-04). On an iPhone (A77, C) the default is the grid's own size (on today's glass 0.10 in, about 11 lines on a sideways iPhone; the numbers follow A78's glass); past what the glass fits, PHONE TEXT SIZE gives double type (0.20 in, about 5 lines, the reader scrolls), so XAG 101's 0.18 in holds there once the player raises the size. In main since 12-04 18:54 (交互设计): STANDARD · LARGE on every iPhone, the iPad mini and the Duo's outer display, 100 % · 125 % · LARGE on an iPad 11 and the Duo's inner display, 100 % to 175 % and LARGE on a 13-inch iPad; landscape desktops unchanged (an upright window gets LARGE at 200 %); 100 % never doubles.
- The view around the raised phone darkens to x0.80, slightly and constantly (A76, Red 12-04; SCP – Containment Breach darkens its world by half). It never varies with anything.
- In Run! rooms the phone still works at slow walk; the wall arrows carry the chase.

## 4. Pace (A67, extends A43)

- The map, lists, notes and status line run live.
- A document opened full-screen pauses the world, as a memo close-up on the wall does. It opens only while the player stands still; otherwise the phone shows `STAND STILL TO READ`. Closing it returns to the live phone.
- The wall plan's close-up pauses as it does today. The plan's stored copy on the phone never pauses.
- The settings menu stays the player's own pause.
- Drain stops whenever the world stops.

## 5. Battery (A69; the start A75)

- It drains only while the phone is raised. There is no idle drain.
- A full charge is **240 s** of raised time (start value, inside A69's 3–5 min). It shows as **8 segments** of 30 s on the phone's own screen. There is no battery bar on the HUD.
- **Warning:** entering the last segment (12.5 %) flickers the backlight once and sounds one beep (a noise, section 9). With reduce flashing on, a steady dim replaces the flicker (P2, P4).
- **Zero:** the screen dies, and every plan, note, document and stamp is kept, as a 1990 palmtop's backup cell kept its memory. Raising a dead phone shows the dead screen and costs nothing. Zero triggers nothing else.
- **Start (A75, settled by 关卡设计):** 105 s of raised time (`StartCharge01` 0.4375; the gauge shows half), so a segment goes out within the first 15 s raised (教程设计 `40_phone_teaching.md` §3.2).

## 6. Charging (A68; A75)

- **The charging set** is a wall transformer and a drop-in cradle, in the style of the empty two-way-radio charger on the security counter (title vignette: `FrontRoomsTitleVignettes.Waiting.cs`). A75 (settled by 关卡设计, 12-03): it lies at every station below LEVEL 0, in its empty radio charger's spot, one per run; floor 1's reception keeps its radio charger as a prop. An office off the arrows on floor 1 would be found only by explorers (`research/outlets/10_spec.md` §10.1). Taking it is a pick-up and needs the phone lowered. The player carries the set from then on. The first take opens a paused close-up: the set and its charger card come up together, the card square on and readable, and the card is filed as the player leaves (游戏视觉's shot and 关卡设计's Inspect entry, in main since 12-04 18:57; Auto by default, 教程设计 may choose Examine; a take under a perceivable threat stays plain).
- **Docking:** face any placed outlet within reach and use it (tap the prompt on touch). The cradle plugs in and the phone drops in. While docked the phone cannot be used; the player can still look and move. Before the set is taken, an aimed outlet says NO CHARGER: the dot and the words, no glyph and no touch USE; the use input does nothing and makes no sound (PH6, ruled by 系统设计 on 12-04, on in main since 14:24 by `FrontRoomsPhoneLink.NoChargerRefusal`; Red can overrule).
- **Speeds:** 0 → 75 % in **18 s** (fast), then 75 → 100 % in **60 s** more (slow, like 1990 rapid-then-trickle chargers). Both are start values.
- **Grabbing:** the same use input, or walking away, takes phone and cradle back at once and keeps the partial charge. The phone is never left behind.
- **Outlets:** every placed receptacle docks the phone (outlets `10_spec.md` D9: one per 4.0 m of Level 0 room wall and one per 10.5 m of corridor wall). Outlets are never scarce, so the cost of charging is its time, its exposure and its noise.
- **Stairwells (A75):** one receptacle inside each stairwell, and charging there is safe (A27). That gives each floor a rhythm: exposed charging out on the floor, safe charging between floors. Not built yet (PH9, 游戏视觉).
- Using the phone on a cord while it charges is a playtest variant only (A68).

## 7. Map (A66)

**Where the data comes from**
- A floor's plan is stored when the player reads an evacuation plan of that floor: the forced first-room read, the lost-player sheet, or a stairwell copy. The copy shows what the paper shows (rooms, the printed red route, the legend) and nothing more.
- Rooms walked are recorded on every floor, at room level.

**Room states:** unknown (not drawn), on a read plan (drawn), walked (filled), current (lit).
- Before a floor's plan is read, only walked rooms and the current room are drawn.
- The current room is lit at room level: there is no dot and no facing. An optional assist in settings adds a facing arrow.
- **Trail:** the rooms walked, in order, as a line through room centres. 信息设计 sets how many rooms it keeps.
- **Marks the game adds, only for things the player saw:** a locked door tried, the EXIT seen, a stair door seen, the security station, and the room a read memo or terminal page came from.
- **Never drawn:** the Relay, rooms not on a read plan and not walked, items not seen, or any route of the phone's own. The only route is the one printed on a stored plan.
- **Stamps (the player's):** door, key, note and question, placed on a room (the current room by default) and removable. On touch, tap a stamp and then a room; on desktop, click.
- **Floors:** one map per floor. The map opens on the current floor and has a floor switcher.
- North-up, no rotation (there is no facing). Zoom by pinch, mouse wheel or on-screen buttons.

## 8. Notes and documents (A71)

- Every plan, memo and terminal page the player reads is filed in Documents. The office terminal's memos file since 12-04 20:24 (游戏视觉): once per run, in the player's language, even with a dead or docked phone; players meet them once 关卡设计's L2 puts terminals in map runs.
- Each document carries one writer-authored note line (叙事设计), which is filed in Notes. The line is struck through when its use happens (a key taken, a door opened, a code entered); the condition is authored with the line.
- The phone never records what the player did not read or see, and never writes a conclusion.
- If code puzzles come, their codes are generated per seed, so the notes help the player and a walkthrough does not.
- Any audio gets a transcript line. A short typed label on a stamp is optional and low priority.
- Reading a document full-screen pauses the world (section 4).

## 9. Sound and the Relay (A70)

| Event | Relay hearing (path metres) | Attention | When |
|---|---|---|---|
| Dock click | 3 m | +1 | once per dock |
| Charger hum | 3 m | 0 | while docked |
| Low-battery beep | 6 m (as easing a door) | +1 | once, entering the last segment |
| Raise, lower, keys, tabs, reading | silent to the Relay | 0 | cosmetic sounds allowed |

All of these are start values, set in the same units as the door verbs (`views.json` verbs_objects, glossary "Attention"). No phone sound or effect varies with the Relay's distance or state, and the screen's glow has no detection cost. An in-world manual page teaches the rule (叙事设计).

## 10. Phone events (A73)

- Rare and authored by 叙事设计. Each is tied to a place or a story beat and is seen only when the player raises the phone there. Examples: the stored plan garbled in one room, a note the player did not write, the 1990 date wrong for a moment.
- An event is never tied to the Relay and never makes an unprompted sound.
- Start value: at most one per floor, and none before the charging set is taken (教程设计, `../research/tutorial/40_phone_teaching.md` §3.2: with the set at the stations below LEVEL 0, the battery's lessons come before the screen misbehaves on purpose; built so by 叙事设计's events, `HasCharger`).

## 11. Platforms (parity)

- **Touch:** no phone button (Red 12-04 20:39-20:41): on the raised phone's area a left-to-right swipe sets it aside, and a swipe in from the screen's right edge brings it back; both ways the motion reads as the phone taken aside and not looked at (游戏视觉). Aside is the lowered state for every rule (系统设计's ruling; Red can overrule). Where the swipe works (Red 12-05 00:39, A78): on the map a swipe pans the picture in every direction, so the phone is pushed away by its plastic, its top row or its keys; on Notes, Documents and the reader any quick swipe right puts it away. First-time cues: »» PUT AWAY on the phone's left plastic at the first raises, and after the first set-asides a groove with ‹ at the right edge (PHONE for 4 s), gone after two returns; PHONE HINTS brings both back. A TOUCH settings row PHONE BY TAP, off by default: a tap on the groove brings the phone, a tap on its plastic puts it away (Apple's guidelines: a custom gesture is never the only way). The row is in main since 12-05 00:47, with its words in nine languages since 00:50 (设置菜单与画质预设); it acts once 交互设计's A78 build lands. Finger-sized rows, pinch-zoom on the map, and dock and grab by tapping the outlet prompt. In main since 12-05 04:35 (交互设计, land_a78): the PHONE chip is gone.
- **Desktop:** one key (交互设计 picks it), mouse and wheel on the map, and optional number keys for the screens. With a keyboard or a pad, up to three key hints beside the raised phone name the current screen's keys (N30, 交互设计, in main since 12-04 17:18: only while the phone is up, each gone at its first use or after 60 s on screen; none on touch, none on the glass; words signed by 叙事设计).
- **Settings** (设置菜单与画质预设, `../research/interaction/settings/IA.md` §8): PHONE TEXT SIZE (A77), PHONE SCREEN (looks A and B), reduce screen effects (scanlines, glare, flicker), hold or toggle, the facing-arrow assist and PHONE HINTS (PH12). The phone's size has no row since the fixed grid (12-04). In main since 12-04 14:54: PHONE TEXT SIZE, PHONE SCREEN (AUTO · LIGHT · DARK) and REDUCE SCREEN EFFECTS under COMFORT's PHONE header, RAISE PHONE (TOGGLE · HOLD) under CONTROLS and PHONE MAP ARROW under ASSIST; since 18:54 an iPhone's PHONE TEXT SIZE row shows STANDARD · LARGE (double type, A77 C); PHONE HINTS (default ON) under CONTROLS since 18:01 (desktop after RAISE PHONE, touch after STICK HINTS, shown only with the phone); its words, like the hints', wait for 叙事设计's signature.

## 12. Start values

| Value | Start | Decided range |
|---|---|---|
| Raised time per full charge | 240 s | 3–5 min (A69) |
| Segments | 8 × 30 s | — |
| Warning | last segment, 12.5 % | 10–15 % (A69) |
| Starting charge | 105 s (0.4375) | A75 (关卡设计, 12-03) |
| Dock, fast stage | 0 → 75 % in 18 s | 15–20 s to about 3/4 (A68) |
| Dock, slow stage | 75 → 100 % in 60 s | about 1 min (A68) |
| Raise / lower | 0.35 s / 0.10 s screen dark + 0.30 s retract | the rules switch at the press; back: in, then on (A72, A79) |
| Speed while raised | slow walk; RUN puts the phone away | A72, A79 |
| Noise radii | 3 m click, 3 m hum, 6 m beep | A70 |
| Phone events | ≤ 1 per floor | A73 |

## 13. Who builds what (rule 3 ownership; ledger state on 2026-11-22)

| Line | Part | Their files |
|---|---|---|
| 交互设计 | Raise and lower input, the movement lock, dock and grab, phone UI navigation (screens, lists, reader, stamps, zoom), touch layout | `Scripts/Input/*`, handheld blocks |
| 关卡设计 | Map data (floors, rooms, current room, walked set, plan-read events, marks), charging set placement (A75), outlets as dock points, posting the three noises into Attention and path hearing, the reading-pause gate | `Scripts/FrontRoomsMap/*`, `FrontRooms3DGame*.cs` |
| 游戏视觉 | The device in hand (A74), the screen's look in 3D, the set, cradle and docked models, the view around the raised phone, ceiling sensors | `Scripts/Rendering`, `Scripts/Office`, `Resources/Props` |
| 平面视觉 · 信息设计 | Screen graphics: map language, the LCD's type (rule 9: a derived type system for this medium), segments, clock, dead and low states. **Resumed for the phone only (Red 12-03)** | `info_type` |
| 叙事设计 | Fiction (maker, no signal, sensors), note lines, the manual page, phone events | `research/narrative` |
| 声音设计 | The three noises and cosmetic sounds. **Resumed for the phone only (Red 12-03)** | `Scripts/Audio/*`, `FMOD/` |
| 教程设计 | Teaching beats: the map waking at the forced plan read, the first warning, the set, the first dock | `research/tutorial` |
| 设置菜单与画质预设 | The settings in section 11 | `FrontRoomsSettings` |
| 系统设计 | Data (N8, N9, I7, L9; A64–A79, A85) and this spec | `system_design/*` |

## 14. Open items

- **Nothing open for Red today.** Decided 12-04 ("全部按推荐"): A74 the handset, A76 x0.80, A77 C. A78 (the handheld phone's place): Red picked option A, the phone always at the right, the swipe in place of a PHONE key (20:37-20:41), and the rest as recommended (20:45: no LEFT-HANDED switch, the desktop slide from 125 %, narrow iPad windows uncapped); in main since 12-05 04:35 (交互设计), with 游戏视觉's motion since 02:29. A79 (the phone's sway, its put-away and RUN): Red 12-04 23:43 and 23:55, option 3 without the automatic return; RUN's rule in main since 12-05 01:36 (交互设计), the winded case to follow (系统设计's ruling), the sway and the put-away motion with 游戏视觉. A78's last three questions (where the swipe works, the first-time cues, PHONE BY TAP) and A79's bring-back order (in, then on): Red 12-05 00:39, "全部按推荐" in 交互设计's chat. A75 was settled by 关卡设计 (12-03; Red can overrule); PH6 (NO CHARGER at an outlet before the set) by 系统设计 (12-04; Red can overrule).
- **Who builds it:** the owning lines above (Red 12-03 in this line's chat: each line researches, settles and builds its part).
- **Door actions with the phone raised** (pull shut, touch-close, peek): 交互设计 proposes.
- **The view around the raised phone:** x0.80 (A76, decided).
- **In-world screen or screen-space phone:** 游戏视觉 and 交互设计 decide. Either way it meets the XAG sizes at every field of view.

## Sources

- The research: `../research/reports/游戏内 随身智能设备 界面调研.md` (214 links) and six notes files in `../research/research_notes/游戏内 随身智能设备 界面调研/`.
- House rules: `Documentation/Takeover_2026-10-18/RULES.md` rule 11; A43 and A27 in `systems.json`.
- Outlets: `../research/outlets/10_spec.md` D9. First room and forced plan read: `../research/tutorial/10_proposal.md` §3a. Station dressing: `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.Waiting.cs`.
