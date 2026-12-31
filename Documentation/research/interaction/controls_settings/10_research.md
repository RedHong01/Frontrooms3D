# CONTROLS settings: what is standard, what FrontRooms has, what is missing

**Status 2026-12-11 (Red's pick in 交互设计's chat, "先做前三项"):** §5 items 1-3 are built (land_desktop_look): MOUSE SENSITIVITY
and INVERT MOUSE in the desktop CONTROLS tab's LOOK group; CONTROLLER LOOK SPEED and INVERT CONTROLLER there and in the handheld
CONTROLLER list (the pad turns alike on every platform). Red's "继续做调研里剩下的设置项" (12-11): items 4 and 7 are built
(land_gait_toggles): SPRINT and SLOW, HOLD · TOGGLE, for keys and pads (desktop KEYS group; the handheld's pad or keyboard
list), and the pad's own SLOW button, LT by default (rebindable on the CONTROLLER map). Items 8, 9, 16 and 17 are built
(land_pad_type): CONTROLLER DEAD ZONE (4-25 %, 12 by default), VERTICAL LOOK (50-150 %, every look but the gyro), CONTROLLER
RESPONSE (LINEAR · CURVED · PRECISE) and GYRO SPEED (touch), CONTROLLER TYPE (AUTO · XBOX · PLAYSTATION · NINTENDO). Item 5 is
Red's own 12-09 ask (an ASSIST row, on by default, that snaps onto small interactables for a pad and a fast mouse): built
2026-12-20 as ASSIST > AIM ASSIST, see `20_design.md`. The rest of §5 is open or asked of Red.

**Status 2026-12-24 (Red 12-20, 「同意推荐」):** the pad's default buttons changed: SPRINT is a click of the left stick, L3's lock is
gone, LB is free on foot and turns the raised phone back a screen, and a handheld's TEXT is on SLOW's button. The CONTROLLER row of
§1.1 is today's and supersedes the 12-09 lines on LB, L3 and the free buttons (§5 item 4). HOLD and TOGGLE (item 7) are for keys and
for a button SPRINT is moved to. The layout: `INTERACTION_DESIGN.md` § The page and the pad's buttons as they are now.

Research notes, 2026-12-09. Read-only on the project: nothing in the course folder was changed. Code read at the course folder's
`Frontrooms3D` working tree as of today (no build or Unity run). Web sources were opened with the fetch tool unless marked
**[search summary]** (only a search engine's summary was seen) or **[community]** (forum or fan source). Source IDs `[Sn]` are
listed in section 7. Numbers marked **(computed)** were worked out here from the code's constants, not measured in the game.

**In one paragraph.** The touch sheet has a fairly complete CONTROLS tab (look speed, invert, gyro, stick type, run method,
size, opacity, haptics, hold/tap and toggle/hold choices). The desktop sheet (Mac, Windows, WebGL) has only the two remap maps,
BREAK GLASS, RAISE PHONE and PHONE HINTS: **no mouse sensitivity, no invert, no controller look sensitivity, no dead zone and no
field of view**. In the eight first-person horror/exploration PC games sampled, mouse sensitivity, mouse invert and controller
sensitivity are in all eight, controller invert in seven and an in-game FOV in five (dead zones are not tracked there); the
Xbox Accessibility Guidelines and the Game Accessibility Guidelines ask for sensitivity, inversion and FOV. For a game whose
verbs are precise looks at small objects, the second big gap is an **interaction assist for pads** (slow-down or a selection
cone near interactables); only an automatic key-pitch nudge exists today. The third is that the **slow, unheard walk has no
digital or toggle form** on keyboard or pad (Shift held, or a held half tilt).

---

## 1. What the game has today

### 1.1 Desktop sheet (Mac, Windows, WebGL): CONTROLS tab

`FrontRoomsSettingsMenu.Controls` (desktop branch). The scheme in use is listed first (pad or keyboard, latched as the list
opens). Both map rows unfold the mapping graph in the list (`research/desktop_ui/SETTINGS_MOTION.md`).

| Group › Row | Control and choices | Default | Notes |
|---|---|---|---|
| KEYS › KEYBOARD & MOUSE | Map row: choose an action, press a key or mouse button; a key another action holds asks SWAP first; Backspace resets one action, DEFAULTS (or Delete) asks then resets all | W A S D, SPRINT Left Ctrl, SLOW Left Shift, USE E, END RUN R, ZOOM right mouse button | Rebindable targets (9): FORWARD, BACK, LEFT, RIGHT, SPRINT, SLOW, USE, END RUN, ZOOM. Fixed: Esc (pause), mouse look, wheel (close-up zoom step), Space/Enter (start), Tab (PHONE). Locked second keys: arrows (MOVE), Right Ctrl or Right Option on Apple keyboards (SPRINT), Right Shift (SLOW), left click (ZOOM). Saved in `FrontRooms.KeyBindings`. Prompts follow the bindings. |
| KEYS › CONTROLLER | Map row, same rules; listens for pad buttons only; without a pad it says CONNECT A CONTROLLER | USE A, SPRINT the left stick's click (LS; L3 on PlayStation), BACK B, ZOOM RT, SLOW LT, PHONE Y | Rebindable targets (6): USE, SPRINT, BACK, ZOOM, SLOW, PHONE. Fixed: MENU (pause), left stick's tilt (move; processed tilt under 0.5 is the slow, unheard gait), right stick's tilt (look), d-pad up/down (zoom step), View (PHONE's locked second). Free by default: X, LB, RB, RS, d-pad left/right. A handheld's TEXT is on SLOW's button and moves with it. Names follow the pad family (Xbox, PlayStation, Nintendo). |
| BREAK GLASS | Segments HOLD {use control} · TAP {use control} (reads HOLD E / TAP E, or HOLD A / TAP A with a pad) | HOLD | Hold = 1.0 s on the pane; TAP banks 0.35 s per tap, counted at most every 0.3 s; also drives the sash-latch pry. |
| RAISE PHONE | Segments TOGGLE · HOLD | TOGGLE | Only with the phone in the build. Tab, or a pad's Y / View. |
| PHONE HINTS | Switch OFF · ON | ON | Key hints beside the raised phone; reads ON while one is unlearned. |

### 1.2 Touch sheet (iPhone, iPad, iPhone Duo; Android planned): CONTROLS tab

`FrontRoomsSettingsMenu.Controls` (handheld branch) drawn by `FrontRoomsTouchControlsView`. A pad's or keyboard's own list
heads the tab when that scheme was in use as the list opened; otherwise it follows the touch rows when that device is connected.

| Group › Row | Control and choices | Default | Applies to |
|---|---|---|---|
| CONTROLLER (header: pad family · ACTIVE / CONNECTED) › CONTROLLER, DEFAULTS | Map row (per its code comment, its callouts rebind a button as on desktop) and RESET (press twice) | as desktop | Pad on a handheld |
| KEYBOARD (header) › one bind row per keyboard action (the 9 targets of §1.1), DEFAULTS | Choose, then press a key; swap asks first | as desktop | Keyboard on a handheld |
| GESTURES (read-only) › MOVE · STICK; LOOK · DRAG; SLOW · INSIDE THE RING (SLOW · QUIET STEPS with body doors); USE · DOOR · USE (DOORS · BODY with body doors); PHONE · SWIPE | Explanations only | — | Touch |
| LOOK › LOOK SPEED | Slider 60 · 80 · 100 · 120 · 150 % (0.12° to 0.30° of turn per point dragged) | 100 % = 0.20° per pt | Touch drag; also scales a connected pad's look on a handheld (`MergePhysical`) |
| LOOK › INVERT LOOK | Switch OFF · ON | OFF | Touch drag, gyro pitch, and a pad's look on a handheld |
| LOOK › GYRO LOOK | Segments OFF · WHILE TOUCHING · ALWAYS | OFF | Device rotation 1:1 (no gyro speed of its own) |
| MOVE › STICK | Segments FLOATING · FIXED | FLOATING | Touch |
| MOVE › RUN | Segments STICK (push past the ring, 84 pt line, ahead ±70°) · BUTTON (a RUN toggle above the stick) | STICK | Touch |
| MOVE › BREAK GLASS | Segments HOLD USE · TAP USE | HOLD | Touch (same value as desktop) |
| MOVE › RAISE PHONE | Segments TOGGLE · HOLD (swipe wording on touch) | TOGGLE | All handheld inputs |
| MOVE › PHONE BY TAP | Switch OFF · ON | OFF | Touch |
| MOVE › STICK HINTS | Switch OFF · ON | ON | Touch teaching words |
| MOVE › PHONE HINTS | Switch OFF · ON | ON | Keyboard / pad hints and the touch marks |
| LAYOUT › CONTROLS SIZE | Slider 80 · 100 · 120 · 140 % | 100 % | Stick, USE, buttons |
| LAYOUT › CONTROLS OPACITY | Slider 20 · 34 · 50 · 65 % | 34 % | Idle controls (a control with a word stays solid) |
| HAPTICS › GAMEPLAY (not on iPad) | Switch OFF · ON | ON | Doors, glass, being seen, caught |
| HAPTICS › CONTROLS (not on iPad) | Switch OFF · ON | ON | Run click, USE, menu presses |

No LEFT-HANDED row since 2026-12-04 (decided: the stick always left, the raised phone always right).

### 1.3 Input-adjacent rows in other tabs (desktop and touch)

| Tab › Row | Choices | Default |
|---|---|---|
| COMFORT › CAMERA MOTION | Slider OFF · 50 % · 100 % (close-ups, shakes, dips, FOV changes; also the held phone's sway and the key-pitch assist) | 100 % (OFF at first launch on a handheld with iOS Reduce Motion) |
| COMFORT › REDUCE FLASHING | Switch | OFF |
| ASSIST › CAPTIONS, THREAT READOUT, PHONE MAP ARROW | Switches | all OFF |

### 1.4 Fixed input values that have no row (from code)

| What | Value | Where |
|---|---|---|
| Mouse look gain | Input System mouse delta × 2.1, no smoothing, no acceleration added by the game. The old code was legacy `GetAxisRaw("Mouse X") × 2.1` with the project's legacy axis sensitivity 0.1 (≈ 0.21° per count); whether the new delta unit matches the old one was **not verified** | `FrontRoomsInput.DesktopLookScale` |
| Pad look rate | 160°/s yaw, 110°/s pitch at full tilt, squared response (e.g. 6.4°/s yaw at 20 % processed tilt, **computed**) | `FrontRoomsInput.StickLookRate` |
| Pad stick dead zone | Unity default radial `stickDeadzone` 0.125–0.925 [S27]; no project override found | Input System defaults |
| Pad slow-gait threshold | processed tilt < 0.5 = slow (1.44 m/s, unheard) | `FrontRooms3DGame.SlowTilt` |
| Touch stick dead zone | 12 % of the stick radius | `FrontRoomsTouchLayout.StickDeadZone` |
| Pitch limit | ±75° | `UpdateMapPlay` |
| Field of view | 76° vertical. ≈ 108.5° horizontal at 16:9, 102.7° at 16:10, 123.3° at 21:9 (**computed**). Handhelds squarer than 16:9 widen the vertical to keep 16:9's horizontal (cap 100° vertical); an iPhone at 19.5:9 keeps 76° vertical ≈ 118.9° horizontal (**computed**) | `FrontRooms3DGame` camera, `FrontRoomsHandheld.AspectFov` |
| Interaction aim | One thin ray from the base eye, reach 2.4 m (glass 1.2 m); READ/EXAMINE eye within 1.6 m and 60° of the face normal (1.7 m / 65° hysteresis) | `AimCast`, `FrontRoomsShotTimings` |
| Target padding | EXAMINE aim boxes +2 cm per side, at least 8 cm; key triggers posed bounds +2 cm, at least 0.16 × 0.12 × 0.08 m | `FrontRoomsInspectable`, `FrontRoomsKeyAssembly.AddTrigger` |
| Existing aim help | After a key is presented: base pitch drawn toward it, at most 6° (× CAMERA MOTION) over 0.2 s, only with the key within 30° of the view and the mouse idle | `FrontRoomsDoorShot.AimAssistStep` |
| Touch tap-to-use | Tap on a door or key; if nothing is under the finger, rays in two rings at 11 and 22 pt find a key (44 pt finger target) | `INTERACTION_DESIGN.md` C14 |
| Pad rumble | None (no `SetMotorSpeeds` anywhere) | grep |
| Head bob / motion blur | None on the camera (the held phone's sway follows CAMERA MOTION); no motion blur anywhere | `FrontRoomsPhoneBody`, `FrontRoomsShotLook` |
| Interactable signal | No outline or world highlight: the centre dot changes state (the eye for READ / EXAMINE; LOCKED and BROKEN have their own glyph reactions) and a prompt line names the verb; decoration gets no state | `research/computer_ui/30_crosshair_grammar.md` |

### 1.5 Non-input tabs, one line each

- **GRAPHICS:** QUALITY preset (desktop LOW–ULTRA, handheld BATTERY–ULTRA, CUSTOM) with FRAME RATE NOW meter, RESOLUTION, RENDER SCALE, UPSCALING, FRAME RATE, ANTI-ALIASING, AMBIENT OCCLUSION, SHADOWS, VOLUMETRIC LIGHT, BLOOM, HDR RENDER, LOW POWER MODE (iOS), RESET GRAPHICS.
- **COMFORT:** CAMERA MOTION, REDUCE FLASHING, and a PHONE group (PHONE TEXT SIZE, PHONE SCREEN, REDUCE SCREEN EFFECTS).
- **ASSIST:** LANGUAGE (first row), CAPTIONS, THREAT READOUT, PHONE MAP ARROW.
- No SOUND tab yet (planned in `research/interaction/settings/IA.md` §2).

### 1.6 Doc and code disagreements noticed (not fixed)

- `IA.md` §2 lists **MOUSE SENSITIVITY (new, slider 25–200 %, P2)** and **INVERT LOOK (new on desktop, P2)**: neither is in `FrontRoomsSettingsMenu` today.
- `TOUCH_CONTROLS.md` §2.4 (10-31) says a handheld has no page to rebind its pad; `FrontRoomsSettingsMenu.PadList` (11-01) puts the CONTROLLER map row and DEFAULTS on the touch sheet. Which is current on a device was not checked.
- `FrontRoomsTouchControls.MergePhysical`'s comment says a pad's slow gait is under 0.7 tilt; the game uses `SlowTilt = 0.5`.
- Planned and not built (no disagreement, noted for context): INTERACTION ASSIST and EDIT LAYOUT (`TOUCH_CONTROLS.md` §6, §8); the assist's planned values were OFF / STEADY / SNAP (`INTERACTION_DESIGN.md` X2 rule 7; `research/touch/02_guidelines_patterns_unity.md` R11c).

---

## 2. What a CONTROLS section is generally expected to contain

"8 PC horror games" = the PCGamingWiki input and video tables of Alien: Isolation, Amnesia: The Bunker, Outlast, Phasmophobia,
Firewatch, Resident Evil 7, Resident Evil Village and Dying Light [S22]. Relevance is for this game: first person, no shooting,
precise looks at small objects (keys, notes, outlets, glass, the TV), a held phone with a map, a chase, stealth by gait.

### 2.1 Remapping, schemes and device handling

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Keyboard and mouse remapping | Rebind every action | GAG Basic [S5][S7]; XAG 107 asks for all controls including Esc on PC [S1]; Apple HIG asks to let players customise key bindings [S14]; 8 of 8 PC horror games [S22] | Yes: KEYBOARD & MOUSE (9 targets; Esc, Tab PHONE, look and wheel fixed) | Medium: exists; only the locked PHONE key and Esc fall short of XAG |
| Controller remapping | Rebind pad buttons, ideally by action, all buttons | XAG 107 (in game, regardless of platform remap) [S1]; GAG: system remap is a safety net only [S7]; God of War Ragnarök remaps 14 buttons by action [S20]; The Last of Us Part II remaps every command [S18]; in the 8 PC games only 3 offer it, 4 use presets [S22]; iOS/iPadOS 16+ let players customise a controller's buttons per game in Settings [S15]; macOS 13+ has Game Controllers settings (per-game remap on a Mac not confirmed) [S16] | Yes: CONTROLLER (6 targets since 2026-12-11; the sticks' tilts, MENU, d-pad up/down and View fixed) | Small: every verb and PHONE (Y; View is its locked second button) |
| Reset to defaults | One action or all, per device | Checklist [S26] | Yes: Backspace / X per action, DEFAULTS per device | Done |
| Prompts follow bindings | Hints name the bound control | XAG 107 [S1] | Yes (`DisplayPrompt`, legends) | Done |
| Control presets / one-handed schemes | Ready-made layouts (left hand, right hand) | TLOU II: Right Hand Only, Left Hand Only, 3 custom [S18]; God of War: Left-Handed, Right-Handed and more [S20]; Alien: Isolation 4 pad presets, 2 left-handed [S22]; XAG 107: avoid requiring two sticks [S1] | No | Low–medium: one-handed play needs look on buttons, which nothing offers |
| Swap sticks (southpaw) | Move on right stick, look on left | TLOU II, God of War [S18][S20]; RE7 and Dying Light presets swap sticks [S22]; XAG 107 asks for per-stick axis control [S1] | No (both sticks padlocked) | Medium: cheap; helps left-handed pad players |
| Digital look (look on keys or buttons) | Turn with keys instead of the mouse | XAG 107 (Grounded: arrow keys look) [S1] | No (arrows are MOVE's locked second keys) | Low–medium |
| Simultaneous input and switching | Pad and keys both work; prompts follow the last used | Checklist [S26]; 4 of 8 PC games yes, 3 no [S22]; Google Play's optional Level Up program requires full play with a pad and with K&M, menus included, where those inputs exist [S17] | Yes (both read; prompts follow `DeviceInUse`) | Done |
| Button-prompt family override | Force Xbox / PlayStation / Nintendo names | Several PC games lack PS prompts without mods (RE7, RE Village) [S22]; reported in some games, considered and deferred here (`research/interaction/device_prompts/10_research.md` §4) | No (automatic only) | Low–medium: under Steam Input and in a browser a PS pad reports as generic and is named A B X Y (`INTERACTION_DESIGN.md`) |

### 2.2 Look and camera input

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Mouse sensitivity | Scales turn per mouse count | XAG 107: per analog device, adjustable by at least 50 % either way [S1]; GAG Basic, wide range, may also reduce sickness [S6]; checklist [S26]; 8 of 8 PC games [S22] | **No** (fixed × 2.1; planned P2 as 25–200 %) | **High**: the main desktop look control; DPI and preference vary widely |
| Separate horizontal / vertical sensitivity | Different gain per axis | XAG 117 (Halo Infinite) [S2]; checklist: keep X and Y separate [S26] | No (touch LOOK SPEED is one value; pad has a fixed 160/110 split) | Medium |
| Invert Y, mouse | Up looks down | 8 of 8 PC games [S22]; XAG 107 per axis [S1]; checklist: inverts separate per device [S26] | **No** on desktop (touch INVERT LOOK only) | **High**: cheap and expected; some players cannot play without it |
| Invert X | Left looks right | XAG 107 [S1]; Phasmophobia, RE Village offer it [S22] | No | Low |
| Controller look sensitivity | Scales the right stick's turn rate | XAG 107 [S1]; 8 of 8 PC games [S22] (Phasmophobia shares the mouse value) | Handheld: via LOOK SPEED. Desktop: **no** | **High**: 160°/s at full tilt is fixed on Mac/Windows/WebGL |
| Controller invert Y | | 7 of 8 PC games [S22]; XAG 107 [S1] | Handheld: via INVERT LOOK. Desktop: **no** | **High** |
| Stick dead zones (inner, outer) | Ignore drift near centre; reach full input before the rim | Halo Infinite: centre dead zone and max input threshold per stick [S40, search summary]; dead-zone shape guidance in project research §4.2 [S41]; Unity defaults 0.125 / 0.925 [S27] | No (Unity default; touch 12 %) | Medium: worn pads drift the view; the pad's slow gait (< 0.5 tilt) rides on the same processed value |
| Response curve / look acceleration (pad) | Curve shape; ramp-up of turn speed at full tilt | RE7 has a camera-acceleration option for pads [S22]; Halo Infinite look acceleration [S40, search summary] | No (fixed squared curve, no ramp) | Low–medium |
| Mouse acceleration, smoothing, raw input | Off by default; raw device deltas | PCGamingWiki: acceleration is undesirable for camera control; raw input preferred [S23]; GAG: offer an off switch for mouse smoothing [S9]; only Firewatch has an acceleration toggle in the 8, Dying Light a smoothing setting; Alien and Outlast needed fixes [S22] | No row; the game adds no acceleration or smoothing. Whether macOS deltas reach Unity unaccelerated is **unverified** [S29]; browsers offer Pointer Lock `unadjustedMovement` (limited support) [S28], not checked for Unity WebGL | Low: no row needed unless a raw path exists to switch |
| Gyro aiming and its sensitivity | Tilt to look; speed, smoothing | God of War: motion-sensor H/V speed 0.1–3.0, acceleration 0–10, small-motion filter 0–30°/s [S20]; TLOU Part I motion-sensor aiming [S19]; Android Level Up treats gyro-only aiming as an exception class [S17] | Partly: GYRO LOOK (touch, 1:1, no speed or filter) | Low: off by default, touch only |

### 2.3 Holds, toggles and timing

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Sprint hold / toggle | Toggle or auto-sprint instead of holding | XAG 107 toggles and auto-holds [S1]; GAG holds [S5]; TLOU II and Part I Hold/Toggle [S18][S19]; God of War Press/Hold/Auto plus a delay 0–5 s [S20]; Amnesia: The Bunker toggle and semi-toggle (2024 patch) [S24] | Touch: RUN · BUTTON is a toggle. Keyboard and pad: **hold only** | Medium: runs last at most 5 s and only ahead, but Ctrl is a pinky hold |
| Slow walk / crouch hold / toggle, and a digital slow on pads | Toggle the quiet gait; a button instead of a held half tilt | XAG 107: any analog requirement needs a single-press digital option; toggles for long holds [S1]; Dying Light crouch toggle [S22]; TLOU listen mode Hold/Toggle [S18] | Keyboard: Shift **hold only**. Pad: **only a held tilt under half**, no button. Touch: the inner ring | **High**: creeping unheard is the core stealth verb and is held for long stretches |
| Interaction holds | Hold-to-use alternatives | XAG 107 (The Long Dark converts holds to presses; flags holds of 2–3 s) [S1]; Amnesia: The Bunker interact toggles [S24]; God of War fast menu holds [S20] | Yes: BREAK GLASS (HOLD / TAP; hold is 1.0 s), RAISE PHONE (TOGGLE / HOLD) | Done |
| Repeated-press alternatives | Mashing → hold | Spider-Man 2 [S21]; Alien mobile Rapid Tap Assist [S25] | n/a (no mashing; TAP mode is opt-in) | Done |

### 2.4 Feedback

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Controller vibration on/off and strength | | XAG 110 (off and strength) [S3]; GAG Basic [S12]; God of War 0–10 [S20]; TLOU Part I 1–100 per category [S19]; 7 of 8 PC horror games use pad haptics [S22]; checklist: stop rumble while K&M is used [S26] | No pad rumble exists | Medium as a feature gap (horror pads are expected to rumble); the row follows once rumble exists. Unity's Gamepad page lists rumble for PS4 pads on Mac/Windows and Xbox pads on Windows, and does not list iOS [S27] |
| Separate haptic channels | One control per purpose | GAG [S12]; Alien mobile gameplay vs virtual-controller vibration [S25] | Yes: HAPTICS › GAMEPLAY and CONTROLS (iPhone) | Done |
| Haptic strength (touch) | | XAG 110 [S3]; GAG [S12] | No (on/off only) | Low–medium |
| Adaptive triggers toggle | | PS5 first-party titles (not verified here) | n/a (not used) | Low |

### 2.5 Interaction assists

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Aim / target assist for interaction | Slow the view or pull it toward an interactable; or pick the best target in a cone | GAG assist modes (Intermediate) [S8]; God of War Puzzle Aim Assist snaps to puzzle targets [S20]; Alien mobile Off / On (slows near targets) / Auto-Aim [S25]; Amnesia: The Bunker adjustable aim-assist strength [S24]; TLOU lock-on strength 1–10 [S18][S19] | Only the automatic key-pitch nudge (§1.4); touch tap rings. INTERACTION ASSIST planned, not built | **High** for pads: targets are 2–4° wide (§3) |
| Auto pick-up | Collect items by walking over | TLOU II and Part I [S18][S19]; God of War Off / Essentials / Economy / Full [S20]; XAG 107 (Diablo Immortal) [S1] | No: keys are taken on purpose since C14 (walk-over was the old behaviour) | Low–medium: only as an off-by-default assist |
| Auto-open doors | | Shooter mobile ports (project research `touch/01_shipped_games.md`) | No, by design (shutting a door on the Relay is a choice) | Low |
| Prompt / icon size | Larger in-world prompts and markers | God of War Icon size Small–X-Large [S20] | No (PHONE TEXT SIZE only) | Medium: the prompt under the dot is the interaction signal |
| Centre dot / crosshair options | Size, colour, hide; persistent dot | GAG Intermediate [S5][S13]; God of War dot Off/Small/Medium/Large in 7 colours [S20]; TLOU Part I persistent dot, said to ease motion sickness [S19]; Amnesia: The Bunker hide crosshair, or a plain dot instead of detailed interaction icons [S24] | No options; the dot is always on in play | Medium: the dot is the only interactable indicator; it must read on lit and dark walls |
| Interactable highlight / high contrast | Colour or outline interactables | TLOU High Contrast Display, 3 settings, colours allies, enemies, items, interactive objects [S18][S19]; God of War interact colour inside its high-contrast palettes [S20]; XAG 102 high-contrast intent [S4]; GAG Intermediate [S11] | No | Medium (see §4) |
| Navigation assist | Turn toward the objective | TLOU II, God of War [S18][S20] | Partly: PHONE MAP ARROW (ASSIST) | Low |

### 2.6 First-person comfort that usually sits next to controls

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Field of view | Wider or narrower view | GAG Basic: sensible default (about 60° for TV, 90° for a monitor; axis not stated) and GAG Intermediate: adjustable [S10]; XAG 117 (Halo Infinite, Minecraft up to 110°) [S2]; checklist [S26]; 5 of 8 PC games in game (e.g. Amnesia: The Bunker up to 115° horizontal at 16:9, Phasmophobia and RE7 70–90°, Dying Light up to 75° vertical), 3 only by mods [S22] | **No**: fixed 76° vertical (≈ 108.5° horizontal at 16:9, **computed**) | Medium–high: first person, long sessions, sickness-prone players; desktop players expect it |
| Camera shake / additive motion | | XAG 117 (Halo Infinite 0–100 %, Cyberpunk 2077) [S2]; God of War 0–10 shake and sway [S20]; TLOU 1–10 [S18] | Yes: CAMERA MOTION (OFF / 50 % / 100 %) | Done |
| Head bob | | XAG 117 (Elder Scrolls Online slider) [S2]; GAG [S9] | n/a: no camera bob; the held phone's sway follows CAMERA MOTION | Done |
| Motion blur | | XAG 117 [S2] | n/a: none rendered | Done |
| Game speed | Slow the game | GAG Basic (Motor) [S5]; Spider-Man 2 70 / 50 / 30 % [S21] | No | Low: in a chase game this is difficulty; THREAT READOUT is the existing assist |

### 2.7 Touch-specific

| Setting | What it does | How common / who recommends it | Do we have it | Relevance |
|---|---|---|---|---|
| Layout editor | Move and resize each control; presets | XAG 107: size, spacing, position, presets, accessible editor [S1]; Call of Duty: Mobile, Fortnite presets [S1]; Alien mobile editor (drag, pinch, opacity, 5 presets, left/right reset) [S25]; GAG rearrange and resize [S5] | Partly: CONTROLS SIZE and CONTROLS OPACITY; EDIT LAYOUT not built; LEFT-HANDED removed by decision | Medium: USE's position decides thumb reach on the many screen shapes the game supports |
| Control size | | XAG 107: 15 mm phone, 24 mm tablet minimum [S1]; Apple 44 pt (28 pt for menus) [S14] | Yes: CONTROLS SIZE | Done |
| Opacity / hide when idle | | Apple: fade controls at rest [S14]; Alien mobile [S25] | Yes: CONTROLS OPACITY | Done |
| Floating or fixed stick | | Apple: stick where the thumb lands [S14] | Yes: STICK | Done |
| Touch look sensitivity (and per axis) | | XAG 107: swipe sensitivity (Call of Duty: Mobile per-camera sliders) [S1] | Yes, one value: LOOK SPEED | Done (per-axis: see §2.2) |
| Look input type | Trackpad drag vs virtual stick | Apple: direct touch for the camera [S14]; Alien mobile offers both [S25] | Trackpad only | Low |
| Touch stick dead zone | | Feral exposes it in Alien mobile (project research §4.2) [S41] | No (12 %) | Low |
| Sprint method | | Apple's WWDC touch sessions: sprint by a big stick tilt (as cited in project research §4.5) [S41] | Yes: RUN | Done |

---

## 3. Aim and target assist for interaction (not shooting)

### 3.1 The problem here

Every verb is aimed with one thin ray from the screen centre, reach 2.4 m. Targets are small: an 8 cm EXAMINE box at 1.6 m
spans 2.9°, a 12 cm key face at 2.4 m 2.9°, a 16 cm key at 2.4 m 3.8° (**computed**). A mouse lands these easily. A pad turns at
up to 160°/s with a squared curve (6.4°/s at 20 % processed tilt), so it can, but it takes fine thumb control, often while the
Relay closes in. Touch already has tap-on-object with padded rings. Pads have no help except the key-pitch nudge after a key
is presented.

### 3.2 Techniques games and research use

1. **Selection cone ("bubble" choice).** Instead of one ray, gather candidates near the view and take the one nearest the
   view line, then re-check line of sight. Valve's Source engine does this for its use key: first a straight trace ahead, then
   a box (32 units, ≈ 0.81 m, wide; 72 units long) swept at 10°, 15°, 20°, 30° and 45° down and 10° and 15° up; then, for
   objects flagged as usable in a radius, a sphere of 80 units (≈ 2.03 m at Source's nominal 1 unit = 1 inch) around the eye,
   keeping candidates whose nearest point lies within the cone where cos ≥ 0.8 (≈ 36.9° off the view axis); the one closest to
   the view line wins, and a ray to it must be clear [S30]. Unity's XR Interaction Toolkit ships cone casts with
   defaults of 6° (ray interactor) and 3° (curve caster), sphere radius 0.1 m [S31]. HCI names: area cursor, bubble cursor
   (project research §4.11) [S41][S36].
2. **Padded hit volumes.** Grow the target, not the cursor. The game already pads EXAMINE boxes (+2 cm, min 8 cm) and key
   triggers (+2 cm, min 16 × 12 × 8 cm); Apple's 44 pt minimum and the 11 / 22 pt tap rings are the touch version [S14].
3. **Slow-down, friction, sticky targets.** Lower the look gain while the dot is on or near a target, so it is wider in motor
   space. Research figures: stickiness = 1 − gain on the target; in a lab study of relative ray casting (Wiimote-style distant
   pointing: position control, so nearer to mouse or gyro look than to a rate-controlled stick) 0.2 was the highest level not
   perceptibly different from none and 0.6 the highest before gains plateaued; motor-space assists cut targeting time by
   about a third and errors by more than two thirds [S32]. Small gain reductions already help and go unnoticed until much
   larger [S33]. An older-adults study cut mouse gain to one third over an icon (in its adaptive version only while the
   pointer moved slower than 30 % of that movement's peak speed); combined with an area cursor it about halved their time on
   the smallest targets [S34]. Games:
   Alien mobile's middle level slows the reticle near targets [S25]; God of War's aim assist adds target friction [S20].
4. **Magnetism, gravity, snap.** Pull the view toward the target. Lab gravity levels (that study's formula: the cursor is
   drawn toward each target with a weight ∝ area ÷ distance² × G): users noticed only the two highest of ten levels (14.1 and
   39.8); 0.03 was chosen as the low level and 5.0 as high assist without high perceptibility [S32]. Games: God of War's Puzzle Aim Assist snaps the reticle to
   nearby puzzle targets [S20]; TLOU lock-on with strength 1–10 [S18]; Alien mobile Auto-Aim [S25]; this game's key-pitch nudge
   (≤ 6°, 0.2 s, key within 30°, mouse idle). In an FPS study, area cursor and bullet magnetism held up in game-like scenes and
   other assists were too noticeable [S35, abstract via search only].
5. **Feedback on the selected object.** Visual, tactile or audio confirmation alone did not speed selection in the lab
   study [S32], but it is how the player knows what E will do; here the dot's state and the prompt do that.

### 3.3 Typical numbers

| Item | Value | Source |
|---|---|---|
| Source engine use cone | 80 units ≈ 2.03 m; ≤ 36.9° off axis (cos 0.8); nearest to the view line; line of sight re-checked | [S30] |
| Unity XRI cone cast defaults | 6° (opposite sides) ray interactor; 3° curve caster; sphere radius 0.1 m (curve caster 0.01–0.25 m); ray 30 m | [S31] (defaults read from the package source mirror; the docs omit them) |
| Sticky target, imperceptible | stickiness 0.2 (gain 0.8 on target) | [S32] |
| Sticky target, strongest useful | stickiness 0.6 (gain 0.4) | [S32] |
| Sticky icons (mouse, older adults) | gain 1/3 on the icon (adaptive version: only below 30 % of the movement's peak speed) | [S34] |
| Gravity (lab units) | 0.03 low level; 5.0 high assist; noticed only at 14.1 and 39.8 | [S32] |
| Game strength scales | TLOU lock-on 1–10; God of War aim assist Off / Classic / Classic+; Alien mobile Off / On / Auto-Aim | [S18][S20][S25] |
| Project's own touch proposal (not built) | within about 3–5° of a handle, look gain × ≈ 0.5; levels Off / STEADY / SNAP | project research R11c [S41]; **derived, unverified** |
| This game now | ray 2.4 m; boxes +2 cm (min 8 cm); key nudge ≤ 6° in 0.2 s within 30° | code (§1.4) |

**Not found:** a documented "interaction prompt radius" in degrees or screen fraction from a shipped first-person horror game.

### 3.4 Constraints this game already sets (from its own docs)

- The crosshair shows what E will do here, now, from one predicate (`30_crosshair_grammar.md` §1): a cone or padded pick has
  to feed the dot, the prompt and E together, or the HUD could disagree with the action.
- No state may change because of hidden Relay state (same doc): an assist must not prefer or reveal anything the player cannot
  see; Source's line-of-sight re-check is the model [S30].
- The existing nudge already scales with CAMERA MOTION; any pull (magnetism) moves the camera without input, which GAG asks to
  be avoidable [S9]; slow-down (friction) does not move the camera on its own.

---

## 4. Telling interactable from non-interactable objects

### 4.1 The usual approaches

| Approach | Examples | Source |
|---|---|---|
| Cursor or crosshair changes on an interactable | This game: dot → eye / padlock / other glyphs plus a prompt line; Amnesia (Frictional) shows a hand icon over usable objects; Amnesia: The Bunker added an option to use a plain dot instead of detailed interaction icons | `30_crosshair_grammar.md`; [S39, community]; [S24] |
| Prompt or icon shown near the object when close | Resident Evil 4 remake: small, faint icons that stand out once the player is next to the object; Apple: show and hide controls with gameplay, and let players tap objects instead of a selection button; a WWDC example puts the pick-up button next to the item | [S38]; [S14]; [S41] |
| Outline | Unity's accessibility course game outlines every interactive object in yellow, chosen for contrast, and suggests letting players pick the colour; XAG 102 cites Eagle Island's outline characters and outline platforms options | [S37]; [S4] |
| Glint, sparkle, glow | Unity's course adds a yellow sparkle to items (not to characters); GAG lists a glow, an icon or a mouseover effect as signifiers; this game's fallback key cube glows | [S37]; [S11]; code |
| Diegetic paint or tape | Resident Evil 4 remake's yellow paint on breakable crates and barrels, widely debated as immersion-breaking | [S38] |
| High-contrast mode | TLOU II and Part I High Contrast Display (3 settings) mutes the scene and colours allies, enemies, items and interactive objects, togglable by a touchpad swipe; God of War has an interact colour among its palettes and 7 presets | [S18][S19]; [S20] |
| Visual-search "highlights" as an assist | Listed as a balancing assist for visual search tasks | [S36] |

### 4.2 Accessibility notes

- GAG: give a clear indication that interactive elements are interactive (Cognitive and Vision, Intermediate), with consistent
  differences in style or contrast, or added signifiers [S11].
- Never by colour alone (GAG Basic [S5]; XAG 102 [S4]; Unity course [S37]). The game's dot states are shapes, which meets this.
- Contrast: 4.5 : 1 for standard elements, 3 : 1 for large ones, 7 : 1 in a high-contrast mode; a high-contrast mode exists to
  separate important from unimportant elements, not just light from dark [S4].
- One fixed highlight colour fails in some scenes; offer a choice [S37]. GAG also asks for crosshair colour and design choice [S13].
- Bigger prompts and markers help (God of War icon size) [S20]; a persistent centre dot can ease motion sickness [S19].
- Haptics or sound may confirm, never alone [S3].
- For this game: today the signal is the dot's state and the prompt only, which is the prompt-only family above. It keeps the
  horror look, but the only cue is a small glyph at the centre. A high-contrast or outline assist, off by default, is the
  standard accessible addition (as in TLOU and God of War); it would have to follow the crosshair grammar's one predicate.

---

## 5. Gaps, ranked for this game

1. **Mouse sensitivity on desktop** (slider; XAG: at least ±50 %; already planned as 25–200 %). Every sampled game has it. [S1][S22]
2. **Invert look on desktop**, mouse and pad, ideally separate per device. [S1][S22][S26]
3. **Controller look sensitivity on desktop** (handhelds already apply LOOK SPEED to a pad; Mac, Windows and WebGL are fixed at 160°/s). [S1][S22]
4. **A digital, toggleable slow walk**: SLOW: HOLD / TOGGLE on keys and pad, and a bindable pad button (there are free buttons: X, RB, LT, RS, d-pad left/right). The core stealth verb is now a sustained Shift hold or a held half tilt. [S1]
5. **Interaction assist for pads** (and the planned touch one): friction near interactables (gain about 0.4–0.8 on or near a target per the lab range) and/or a selection cone feeding the one predicate; off / low / high levels as in Alien and TLOU. [S25][S32][S18]
6. **Field of view** slider (at least desktop): fixed 76° vertical ≈ 108.5° horizontal at 16:9, and wider on ultrawide windows. [S2][S10][S22]
7. **RUN: HOLD / TOGGLE** on keyboard and pad (touch already toggles in BUTTON mode). [S1][S18][S24]
8. **Stick dead zone** (inner, ideally outer) for pads. [S40][S27]
9. **Separate horizontal and vertical look sensitivity** (mouse, pad, touch). [S2][S26]
10. **Centre dot options and prompt size** (dot size and colour; larger prompts), since the dot and prompt are the only interaction cues. [S13][S20][S24]
11. **High-contrast interactables** (outline or colour), off by default. [S4][S11][S18]
12. **Touch layout editing** (at least moving USE; presets). [S1][S25]
13. **Swap sticks** and pad presets (left-handed). [S18][S20][S22]
14. **Locked controls**: PHONE on Tab and Y / View cannot be rebound; Esc fixed; no keyboard look. [S1]
15. **Vibration**: pad rumble does not exist; if added, needs on/off and strength, off while K&M is in use; touch haptics have no strength. [S3][S12][S26]
16. **Pad response curve or look acceleration**, and a gyro speed. [S20][S22]
17. **Prompt-family override** for generic pads (WebGL, Steam Input). [S22]
18. **Auto-pick-up keys** and other walk-over assists (conflict with C14; assist only). [S18][S20]
19. **Raw mouse input** (macOS behaviour unverified; WebGL `unadjustedMovement`). [S23][S28][S29]
20. **Game speed** (difficulty rather than controls here). [S5][S21]

---

## 6. Limits and what was not verified

- No build, Unity run or device test; all current-state facts are from code and docs as read today.
- Mouse look units: whether Input System mouse delta × 2.1 equals the old legacy-axis feel (≈ 0.21° per count) was not checked; whether macOS deltas reach Unity with OS acceleration applied was not established [S29].
- Whether iOS's system controller remap applies to Unity's iOS pad backend was not checked [S15].
- PCGamingWiki HTML returns 403 to the fetch tool; its wikitext was read through the MediaWiki parse API [S22]. Values are the wiki's, not tested.
- Halo Infinite's official settings guide returned 403 [S40]; Spider-Man 2's Insomniac support page returned 403 (the PlayStation Blog post was used) [S21]; the Vicencio-Moreira CHI 2014 paper was seen only as an abstract via search [S35]; the Frictional forum and the Fragments of Him devblog (outline colours by range and facing) were seen only as search summaries and are not relied on.
- GAG's FOV default does not say horizontal or vertical [S10].
- Adaptive-trigger toggles on PS5 first-party games: not verified here.

---

## 7. Sources

Guidelines and platform guidance
- [S1] Xbox Accessibility Guideline 107, Input (archived page, updated 2026-12-02; current copy on docs.xbox.com): https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107
- [S2] XAG 117, Visual distractions and motion: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117
- [S3] XAG 110, Haptic feedback: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/110
- [S4] XAG 102, Contrast: https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/102
- [S5] Game Accessibility Guidelines, full list (titles, categories, levels): https://gameaccessibilityguidelines.com/full-list/
- [S6] GAG, Include an option to adjust the sensitivity of controls: https://gameaccessibilityguidelines.com/include-an-option-to-adjust-the-sensitivity-of-controls/
- [S7] GAG, Allow controls to be remapped / reconfigured: https://gameaccessibilityguidelines.com/allow-controls-to-be-remapped-reconfigured/
- [S8] GAG, Include assist modes such as auto-aim and assisted steering: https://gameaccessibilityguidelines.com/include-assist-modes-such-as-auto-aim-and-assisted-steering/
- [S9] GAG, Avoid (or provide option to disable) any difference between controller movement and camera movement: https://gameaccessibilityguidelines.com/avoid-or-provide-option-to-disable-any-difference-between-controller-movement-and-camera-movement/
- [S10] GAG, FOV default: https://gameaccessibilityguidelines.com/if-the-game-uses-field-of-view-3d-engine-only-set-an-appropriate-default-for-the-expected-viewing-environment/ and FOV adjustable (title from the full list): https://gameaccessibilityguidelines.com/if-the-game-uses-field-of-view-3d-engine-only-allow-a-means-for-it-to-be-adjusted/
- [S11] GAG, Give a clear indication that interactive elements are interactive: https://gameaccessibilityguidelines.com/give-a-clear-indication-that-interactive-elements-are-interactive/
- [S12] GAG, Include toggle/slider for any haptics: https://gameaccessibilityguidelines.com/include-toggle-slider-for-any-haptics/
- [S13] GAG, Provide a choice of cursor / crosshair colours / designs [search summary]: https://gameaccessibilityguidelines.com/provide-a-choice-of-cursor-crosshair-colours-designs/
- [S14] Apple Human Interface Guidelines, Game controls (read from the HIG data feed; change log 2025-06-09): https://developer.apple.com/design/human-interface-guidelines/game-controls
- [S15] Apple Support, Connect a wireless game controller (customise buttons per game, iOS/iPadOS 16+) [search summary]: https://support.apple.com/en-us/111099 ; https://support.apple.com/guide/iphone/connect-a-game-controller-iph9d38dd45f/ios
- [S16] Apple Support, Connect a game controller to Mac (System Settings › Game Controllers, macOS 13+) [search summary]: https://support.apple.com/guide/games/connect-a-game-controller-devf8cec167c/mac
- [S17] Android, Google Play Games Level Up user-experience guidelines (LU-IC-GAA, LU-IC-EAD): https://developer.android.com/games/guidelines

First-party accessibility menus
- [S18] Naughty Dog, The Last of Us Part II accessibility features detailed: https://www.naughtydog.com/blog/the_last_of_us_part_ii_accessibility_features_detailed
- [S19] PlayStation Blog, The Last of Us Part I full list of accessibility features (2022-08-26): https://blog.playstation.com/2022/08/26/the-last-of-us-part-i-full-list-of-accessibility-features/
- [S20] PlayStation, God of War Ragnarök accessibility options: https://www.playstation.com/en-gb/games/god-of-war-ragnarok/accessibility/
- [S21] PlayStation Blog, Marvel's Spider-Man 2 accessibility: https://blog.playstation.com/?p=384830

PC conventions and horror games
- [S22] PCGamingWiki input and video tables (wikitext via https://www.pcgamingwiki.com/w/api.php?action=parse&page=TITLE&prop=wikitext): https://www.pcgamingwiki.com/wiki/Alien:_Isolation , https://www.pcgamingwiki.com/wiki/Amnesia:_The_Bunker , https://www.pcgamingwiki.com/wiki/Outlast , https://www.pcgamingwiki.com/wiki/Phasmophobia , https://www.pcgamingwiki.com/wiki/Firewatch , https://www.pcgamingwiki.com/wiki/Resident_Evil_7:_Biohazard , https://www.pcgamingwiki.com/wiki/Resident_Evil_Village , https://www.pcgamingwiki.com/wiki/Dying_Light
- [S23] PCGamingWiki, Glossary: Mouse acceleration (also covers raw input and smoothing): https://www.pcgamingwiki.com/wiki/Glossary:Mouse_acceleration
- [S24] Can I Play That?, Amnesia: The Bunker ramps up accessibility in recent patch (2024-01-11): https://caniplaythat.com/2024/01/11/amnesia-the-bunker-ramps-up-accessibility-in-recent-patch/
- [S25] Feral Interactive, Alien: Isolation (Android) FAQ: https://www.feralinteractive.com/en/faqs/alienisolation/latest/android/
- [S26] K. Giguere, Create better game settings options (handy checklist), Game Developer, 2018-11-12: https://www.gamedeveloper.com/design/create-better-game-settings-options-handy-checklist-

Engines and platforms
- [S27] Unity Input System: Gamepad manual (dead zones, rumble support) https://docs.unity3d.com/Packages/com.unity.inputsystem@1.14/manual/Gamepad.html ; InputSettings (defaultDeadzoneMin 0.125, Max 0.925, press point 0.5) https://docs.unity3d.com/Packages/com.unity.inputsystem@1.14/api/UnityEngine.InputSystem.InputSettings.html
- [S28] MDN, Element.requestPointerLock (unadjustedMovement): https://developer.mozilla.org/en-US/docs/Web/API/Element/requestPointerLock
- [S29] Unity discussions and issue tracker on raw and macOS mouse delta [search summaries]: https://discussions.unity.com/t/new-input-system-get-raw-mouse-delta-from-wm_input/857382 ; https://issuetracker.unity.com/issues/23806/pointer-delta-under-reports-movement-when-compared-to-pointer-position-on-macos
- [S30] Valve, Source SDK 2013, `CBasePlayer::FindUseEntity` and `PLAYER_USE_RADIUS`: https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/baseplayer_shared.cpp , https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/baseplayer_shared.h
- [S31] Unity XR Interaction Toolkit, XRRayInteractor (cone cast, sphere cast) https://docs.unity3d.com/Packages/com.unity.xr.interaction.toolkit@3.1/api/UnityEngine.XR.Interaction.Toolkit.Interactors.XRRayInteractor.html ; default values from the package source mirror https://github.com/needle-mirror/com.unity.xr.interaction.toolkit (Runtime/Interaction/Interactors/XRRayInteractor.cs, Runtime/Interaction/Interactors/Casters/CurveInteractionCaster.cs)

Research
- [S32] S. Bateman, R. Mandryk, C. Gutwin, Investigation of Targeting-Assistance Techniques for Distant Pointing with Relative Ray Casting, Univ. of Saskatchewan TR 2009-03: https://www.cs.usask.ca/documents/technical-reports/2009/TR-2009-03.pdf
- [S33] R. Mandryk, C. Gutwin, Perceptibility and utility of sticky targets, Graphics Interface 2008: https://graphicsinterface.org/proceedings/gi2008/gi2008-9
- [S34] A. Worden et al., Making computers easier for older adults to use: area cursors and sticky icons, CHI 1997: https://sites.cc.gatech.edu/gvu/people/faculty/hudson/papers/older_adults/cursors_paper.html
- [S35] R. Vicencio-Moreira et al., The effectiveness (or lack thereof) of aim-assist techniques in first-person shooter games, CHI 2014, doi:10.1145/2556288.2557308 [abstract via search only]
- [S36] J. Jandali Refai, S. Bateman, M. Fleming, External Assistance Techniques That Target Core Game Tasks for Balancing Game Difficulty, Frontiers in Computer Science 2020: https://www.frontiersin.org/article/10.3389/fcomp.2020.00017/full

Interactable signalling
- [S37] Unity Learn, Practical game accessibility: Important information and communication: https://learn.unity.com/course/practical-game-accessibility/unit/design-and-development/tutorial/important-information-and-communication
- [S38] Dread Central, Why does Resident Evil 4 Remake have yellow paint? (2023-04-13): https://www.dreadcentral.com/editorials/492159/why-does-resident-evil-4-remake-have-yellow-paint/
- [S39] Frictional Games forum, Amnesia hand cursor [community, search summary]: https://forum.frictionalgames.com/printthread.php?tid=53661
- [S40] Halo Waypoint, Guide to Halo Infinite game settings (centre dead zone, max input threshold) [search summary; page 403]: https://support.halowaypoint.com/hc/en-us/articles/4407649252116-Guide-to-Halo-Infinite-Game-Settings

Project research already in the repository (course folder, `Frontrooms3D/Documentation/`)
- [S41] `research/touch/02_guidelines_patterns_unity.md` (§4.2 dead zones, §4.3 look gain, §4.11 interaction magnetism, R11c, R16), `research/touch/01_shipped_games.md`, `research/interaction/settings/IA.md`, `research/interaction/settings/reports/R3_access_components.md`, `research/interaction/device_prompts/10_research.md`, `research/computer_ui/30_crosshair_grammar.md`, `TOUCH_CONTROLS.md`, `INTERACTION_DESIGN.md`, `DISPLAY_SETTINGS.md`.
