# Settings: one information architecture for Mac, Windows, iPhone, iPad and iPhone Duo (proposal, 2026-10-24)

Status: **BUILT 2026-10-24** on Red's word ("目前我希望你把这个做到当前的build里"), with Red's same-morning notes folded in (below). Was: proposal. Research behind each rule: `README.md` §2 (R1 PC/console, R2 mobile, R3 accessibility and components, R4 Unity runtime). Build waits for Red's pick (decision page). Type and sizes are provisional until 平面视觉 signs off. Figma: section `3688:7842` (page 2099:76), under DUO FLOWS. §8 (2026-12-03): the in-game phone's settings, planned, not built.

## 0. Red's notes while it was built (2026-10-24, this line's chat)

- "这里放这些数字有些不知所云，用户很难知道具体这些数值是什么含义，我希望能够直接放更简单直的horizontal scroll bar" → no numbers in segments: CONTROLS SIZE, CONTROLS OPACITY, LOOK SPEED, CAMERA MOTION and RENDER SCALE are plain sliders; ANTI-ALIASING reads OFF · LOW · HIGH.
- "如果用户调整的是视觉相关的设置，我希望在右侧可以有一个预览图直接清楚的给玩家overview当前设置下的游戏状态，玩家点击之后能够直接暂时退出设置菜单，在点击一下之后回归" → GRAPHICS shows a live preview at the top of the right column; a tap (desktop: a click or SPACE) sets the sheet aside to show the game full screen; another tap brings it back. Narrow sheets offer the same from the explanation under the row.
- Outer display per Figma H2 (`3697:8211`) and the Duo give-way / safe-area records; every edge part per the rounded-corner spec (`research/interaction/duo/rounded_corners`: 16 pt from the curve).

## 1. Principles

1. **One system.** Same tabs, same order, same words on every device. A row that cannot work on a device is hidden, never greyed out (as HAPTICS on iPad today).
2. **Groups are tabs; one group per page.** GRAPHICS · COMFORT · SOUND · CONTROLS · ASSIST. Desktop: a tab row under the title, switched with Q / E (LB / RB on a controller). Touch: the same tab row in the sheet's header, tapped.
3. **A component per kind of row; tap-to-cycle only for two values.**
   - On/off → SWITCH. The word ON / OFF always shows; state never by position or colour alone.
   - 2–5 named choices → SEGMENTED. Every choice visible; one tap or one ← → per step.
   - An ordered number range with more than 5 steps → SLIDER with visible steps, a taller tick at the default, the value in Plex Mono, and tap-to-step (tap left or right of the thumb, or a tick). Fewer steps → SEGMENTED, even for numbers (Microsoft: under four values use radio buttons, not a slider; XAG 107: give an alternative to drag paths).
   - A long list (desktop window size) → LIST that opens in place. Language is a second-level page instead: `research/localization/README.md` §7.
   - The preset → PRESET STRIP (segmented, the width of the control column) + FRAME METER.
   - An action → TEXT BUTTON (RESET GRAPHICS, KEEP / REVERT).
4. **Every row explains itself.** The focused (or last touched) row shows what it does, what it costs and its default: desktop, iPad and the Duo's inner display in a right-hand column; iPhone and the Duo's outer display in a two-line strip under the list.
5. **Changed rows show it.** A row that differs from the device default shows a small ● before its control (shape, not colour). RESET GRAPHICS (and each tab's reset) is held for 1 s, not a lone tap button (God of War hold-to-reset; NN/g on reset buttons). Backspace / X resets the focused row.
6. **Changes apply at once.** Only the desktop's DISPLAY MODE and WINDOW SIZE ask KEEP / REVERT with a 15 s countdown (reverts by itself).
7. **See it before leaving.** Hold PEEK (desktop: Space; touch: press and hold the sheet's title) to hide the sheet and see the game with the new setting, with the measured frame time.
8. **Presets set the details; touching a detail makes CUSTOM.** The other details stay as they were. Picking a preset again overwrites every detail.
9. **The desktop is the visual reference.** ULTRA = the shipped desktop look. Handheld presets are reductions of it; WebGL keeps its own tier and never shares these rows' code paths (rule: WebGL is a separate track).

## 2. Tabs and rows

Legend: ● shown · — hidden · (new) not in the game today · P1/P2 build phase.

### GRAPHICS

| Row | Component | Values (default first) | Mac | Win | iPhone | iPad | Duo | Phase |
|---|---|---|---|---|---|---|---|---|
| QUALITY | Preset strip; RECOMMENDED under the device's default | LOW · MEDIUM · HIGH · ULTRA · CUSTOM | ● ULTRA | ● ULTRA | ● HIGH | ● HIGH | ● HIGH | P1 |
| FRAME | Frame meter (read-only) | measured ms of a 60 fps frame | ● | ● | ● | ● | ● | P1 |
| RESOLUTION (new) | Segmented | AUTO · FIXED | ● AUTO | ● AUTO | ● AUTO | ● AUTO | ● AUTO | P1 |
| RENDER SCALE (new) | Slider (only when FIXED) | 50–100 % in 5 % steps | ● | ● | ● | ● | ● | P1 |
| UPSCALING (new) | Segmented (only below 100 %) | SHARP (FSR 1) · SOFT (bilinear) | ● | ● | ● | ● | ● | P1 |
| FRAME RATE (new) | Segmented | handheld 30 · 60; desktop 30 · 60 · 120 · MAX | ● 60 | ● 60 | ● 60 | ● 60 | ● 60 | P1 |
| ANTI-ALIASING (new) | Segmented | OFF · LOW (2×) · HIGH (4×) | ● | ● | ● | ● | ● | P1 |
| AMBIENT OCCLUSION (new) | Segmented | LOW (half res) · HIGH (no OFF: its variant is stripped) | ● | ● | ● | ● | ● | P1 |
| SHADOWS (new) | Segmented | LOW · MEDIUM · HIGH | ● | ● | ● | ● | ● | P1 |
| BLOOM (new) | Segmented | LOW · HIGH | ● | ● | ● | ● | ● | P1 |
| HDR RENDER | Switch | ON · OFF | ● | ● | ● | ● | ● | moves here |
| GLASS REFLECTIONS (new) | Switch | ON · OFF (ray-traced glass, Metal desktop) | ● | — | — | — | — | P2 |
| DISPLAY MODE (new) | Segmented | FULL SCREEN · WINDOW | ● | ● | — | — | — | P2 |
| WINDOW SIZE (new) | List | the display's sizes | ● | ● | — | — | — | P2 |
| VSYNC (new) | Switch | ON · OFF | ● | ● | — | — | — | P2 |
| LOW POWER MODE (new) | Segmented | FOLLOW · IGNORE (iOS Low Power Mode or a hot device → 30 fps + LOW, one step at a time with hysteresis; Apple B4/B5) | — | — | ● | ● | ● | P2 |
| RESET GRAPHICS | Text button, held 1 s | back to the device's default | ● | ● | ● | ● | ● | P1 |

**RESOLUTION AUTO** keeps the same rendered-pixel budget on every handheld screen: render scale = min(100 %, √(3.2 Mpx ÷ display pixels)), recomputed on every fold, unfold and rotation. Result: Duo outer 100 %, iPhone 17 Pro 100 %, iPad 11" 90 %, **Duo inner 80 %**, iPad 13" 75 %. On desktop AUTO = 100 %. This is the targeted fix for the inner display (see the frame-rate answer).

### COMFORT

| Row | Component | Values | Where | Phase |
|---|---|---|---|---|
| CAMERA MOTION | Slider | OFF · 50 % · 100 % (iOS Reduce Motion → OFF at first launch) | all | built |
| REDUCE FLASHING | Switch | OFF · ON; the explanation says exactly what is reduced (lamp strobes become soft dips) and never claims to be "epilepsy safe" (GAG) | all | P1 |
| PHONE header: PHONE TEXT SIZE · PHONE SCREEN · REDUCE SCREEN EFFECTS | §8.1 | §8.1 | builds with the phone | built (§8) |

### SOUND (new, needs 声音设计: FMOD buses or VCAs)

| Row | Component | Values | Phase |
|---|---|---|---|
| MASTER | Slider | 0–100 % in 10 % steps | P2 |
| EFFECTS | Slider | 0–100 % | P2 |
| AMBIENCE | Slider | 0–100 % | P2 |

Hidden until built (rule 1). Captions stay in ASSIST.

### CONTROLS

| Row | Component | Desktop | Touch | Phase |
|---|---|---|---|---|
| MOUSE SENSITIVITY (new) | Slider 25–200 % | ● | — | P2 |
| INVERT LOOK (new on desktop) | Switch | ● | ● | P2 / exists |
| LOOK SPEED | Slider, five stops 60 · 80 · 100 · 120 · 150 % | — | ● | built |
| GYRO LOOK | Segmented OFF · WHILE TOUCHING · ALWAYS | — | ● | exists → segmented |
| STICK | Segmented FLOATING · FIXED | — | ● | exists → segmented |
| RUN | Segmented STICK · BUTTON | — | ● | exists → segmented |
| STICK HINTS | Switch | — | ● | exists |
| CONTROLS SIZE | Slider 80 · 100 · 120 · 140 % | — | ● | built |
| CONTROLS OPACITY | Slider 20 · 34 · 50 · 65 % | — | ● | built |
| LEFT-HANDED | Switch | — | ● | exists |
| HAPTICS · GAMEPLAY | Switch | — | ● (not iPad) | exists |
| HAPTICS · CONTROLS | Switch | — | ● (not iPad) | exists |
| BREAK GLASS | Segmented HOLD · TAP | ● (E) | ● (USE) | exists → segmented, moves from INPUT |
| RAISE PHONE | Segmented TOGGLE · HOLD (§8) | ● | ● (phone button) | built (§8) |

### ASSIST

| Row | Component | Values | Phase |
|---|---|---|---|
| CAPTIONS | Switch | OFF · ON | exists |
| RELAY READOUT | Switch | OFF · ON (off by default, Red 2026-10-03) | exists |
| PHONE MAP ARROW | Switch | OFF · ON (§8) | built (§8) |

## 3. Presets (render-quality ladder)

Values map to the one URP asset, the SSAO renderer feature and the post volume. "Today" = what every platform ships now.

| Detail | LOW | MEDIUM | HIGH | ULTRA (desktop reference) | Today |
|---|---|---|---|---|---|
| Resolution | AUTO, budget 2.0 Mpx | AUTO, 3.2 Mpx | AUTO, 3.2 Mpx | 100 % | 100 % |
| Upscaling | SHARP (FSR 1) | SHARP | SHARP | — | — |
| Frame rate | 30 | 60 | 60 | 60 (desktop may pick 120 / MAX) | 60 |
| Anti-aliasing (MSAA) | OFF | 2× | 4× | 4× | 4× |
| Ambient occlusion | OFF | LOW (half res, 8 samples) | HIGH (full res, 12) | HIGH | HIGH |
| Shadows | LOW (soft low, 25 m) | MEDIUM (soft medium, 40 m) | HIGH (soft high, 40 m) | HIGH | HIGH |
| Bloom | LOW | LOW | HIGH | HIGH | HIGH |
| HDR render | ON | ON | ON | ON | ON |
| Glass reflections (Mac) | — | — | — | ON | ON (Mac) |

**Defaults per device:** Mac and Windows ULTRA. iPhone, iPad and iPhone Duo HIGH with RESOLUTION AUTO (on the Duo's inner display this renders at 80 %). The probe estimates the inner display at HIGH + AUTO at about the outer display's cost today. LOW is the battery and heat choice.

## 4. Input behaviour per component

| | Keyboard | Mouse | Controller (later) | Touch |
|---|---|---|---|---|
| Tabs | Q / E (and Tab / Shift-Tab) | click a tab | LB / RB | tap a tab |
| Rows | ↑ ↓ (W S); wraps at the ends | hover focuses | D-pad / left stick | tap the label: focus + explanation |
| Switch | Enter / Space or ← → | click the row | A | tap anywhere on the row |
| Segmented | ← → one step (stops at the ends) | click a cell | D-pad ← → | tap a cell (44 pt target) |
| Slider | ← → one step; hold repeats (timing to tune; no source fixes it) | drag the thumb, click the track | ← → directly (rows are stacked vertically, so focus is never trapped) | drag horizontally on the track; a vertical drag scrolls the list; tap left / right of the thumb to step; tap a tick to jump |
| Preset strip | ← → | click | ← → | tap |
| Reset this row | Backspace | — | X | — (RESET GRAPHICS button) |
| Peek | hold Space | hold Space | hold Y | press and hold the title |
| Back | Esc | click BACK | B | BACK, Android Back |

Focus is the 4 px yellow bar on the row's left edge plus the label in full paper; yellow means focus or the primary action only.

## 5. Layout per display (existing grids)

- **Desktop 1920 × 1080** (12 columns of 126 px, 24 px gutters, 72 px margin, 24 px rhythm): title row (Bayon 88/80) at the margin; tab row 24 px below; list in columns 1–7 (rows 48 px: label Bayon 20, control column in columns 5–7); detail in columns 9–12 (row name Bayon 20, explanation Source Serif 24, cost and default in Plex Mono 13); key hints at the bottom margin in Plex Mono 13.
- **iPad and Duo inner landscape** (Touch/Tablet styles): header (SETTINGS · tabs · BACK); list on the left 60 %, detail on the right 40 %.
- **Duo inner upright, iPhone, Duo outer** (Touch/Phone or Tablet styles): header; one list; a two-line detail strip above the home inset.
- All handheld sheets keep the Duo rules: full bleed, black frost at 86 %, rows give way only where they meet a camera or corner (`TOUCH_CONTROLS.md` §3.1).

## 6. Who builds what (after Red picks)

- Settings data + preset logic (`FrontRoomsSettings.cs`, new `FrontRoomsQuality`): 交互设计 with 游戏视觉 for every URP / renderer-feature write (render paths are 游戏视觉's).
- Desktop panel (`FrontRooms3DGame.cs`): 关卡设计 owns the file; the panel code goes through it.
- Touch sheet (`Input/FrontRoomsTouchControlsView.cs`): 交互设计.
- SOUND rows: 声音设计 (FMOD VCAs).
- Type and component visuals: 平面视觉 review before build.

## 7. How it is built in Unity 6 URP (from R4; build waits for Red)

- **Desktop is the reference and gets zero writes.** Mac and Windows keep `FrontRooms_URP.asset` and its renderer exactly as they are; the ULTRA / reference preset writes nothing. New graphics code is guarded to handhelds (`FrontRoomsHandheld.Active` / `#if UNITY_IOS`), so the desktop stays byte-identical until a desktop player changes a desktop row.
- **Handheld tiers are their own URP assets** (iOS/iPadOS only, excluded from desktop builds): HIGH, MEDIUM, LOW, each with two renderers, `Full` (SSAO) and `Lite` (no SSAO, no glass RT). The current build strips SSAO's off variant (`m_PrefilteringModeScreenSpaceOcclusion: 2`), so AMBIENT OCCLUSION OFF must pick the `Lite` renderer (`SetRenderer`), not disable the feature. Tier changes rebuild the pipeline: apply them behind the paused sheet's frost.
- **Fine rows use public setters on the tier asset:** render scale, upscaling filter, MSAA, HDR, shadow distance / resolution / cascades take effect next frame (render targets reallocate). Soft-shadow quality is per light. Bloom quality goes through a second, higher-priority global Volume that stays disabled on desktop.
- **A preset is a tier + a sparse override table.** Saved as `presetId` + only the rows the player changed (PlayerPrefs); CUSTOM shows when overrides exist; picking a preset clears them. Re-applied on every start.
- **RESOLUTION AUTO** is a render-scale setter run on every fold, unfold and rotation; the UI stays at native size (render scale does not touch the canvas).
- **Upscaling:** FSR 1 (SHARP) or bilinear (SOFT). There is no MetalFX in Unity 6.3; STP forces MSAA off and is untested with the glass feature, so it stays off the menu.
- **Device health:** Low Power Mode is `UnityEngine.iOS.Device.lowPowerModeEnabled`; thermal state needs a small native plugin (no Apple Adaptive Performance provider in 6.3). Step down with hysteresis, frame cap first, then render scale; never swap tiers by itself.
- **Frame rate:** iOS ignores vSync; `Application.targetFrameRate` 30 / 60. 40 and 120 need `appleEnableProMotion` (decision D4).
- **Tests before relying on it** (R4 list): tier-asset stripping, `SetRenderer` hitch on a device, 40 fps with ProMotion, a desktop pixel diff before and after.

## 8. The in-game phone's settings (built 2026-12-04; combined test pending)

Red decided the phone on 2026-12-03 ("全部按推荐", A64–A73); 系统设计 gave this line its settings (`../../../system_design/player_phone.md` §3, §5, §11). 交互设计's contract (`../phone/CONTRACT.md`) keeps this section's names and fixes the code surface. The phone is in main, with 平面视觉 · 信息设计's fixed dot grid (144 × 192, `../../info_type/PHONE_SCREEN_SPEC.md`) since 2026-12-04 08:30 (contract 0565907b). For PHONE TEXT SIZE on that grid (D21, §8.7) Red picked **C** (A77) on 2026-12-04 14:05 ("全部按推荐", in 系统设计's chat). Built the same afternoon on 系统设计's word (account E), all but PHONE HINTS (教程设计's PH12), which waits for 交互设计's flags (N30). Sources: `SOURCES.md` R5 and the phone report `../../reports/游戏内 随身智能设备 界面调研.md`.

### 8.1 Rows (settled here)

| Row | Tab and place | Component | Values (default first) | `PlayerPrefs` |
|---|---|---|---|---|
| PHONE TEXT SIZE | COMFORT, new PHONE header | Segments STANDARD · LARGE where the screen has one single step; else a slider over the single steps, LARGE last where the phone doubles its type; hidden where there is one size (§8.2) | 100 % (LARGE on a handheld with larger system text) | `FrontRooms.Phone.TextPercent` (100–200; LARGE = 200) |
| PHONE SCREEN | COMFORT › PHONE | Segments | AUTO · LIGHT · DARK | `FrontRooms.Phone.Screen` (0–2) |
| REDUCE SCREEN EFFECTS | COMFORT › PHONE | Switch | OFF · ON | `FrontRooms.Phone.ReduceEffects` |
| RAISE PHONE | CONTROLS, after BREAK GLASS (desktop: KEYS group; touch: MOVE group) | Segments | TOGGLE · HOLD | `FrontRooms.Phone.HoldToRaise` |
| PHONE HINTS (not built) | CONTROLS, after RAISE PHONE (touch: after STICK HINTS) | Switch | ON · OFF | none of this line's: 交互设计's learned flags |
| PHONE MAP ARROW | ASSIST, after THREAT READOUT | Switch | OFF · ON | `FrontRooms.Phone.MapArrow` |

- **No PHONE SIZE row** (gone with the fixed grid, 12-04): on one grid it and PHONE TEXT SIZE would be one knob (spec §3.3). The core keeps a stored value that nothing reads, and `LargestSizePercent` returns 80, so a stale binding greys.
- **Same on desktop, iPhone, iPad and both Duo displays.** Rows apply at once, show the changed dot and reset with Backspace / X. Quality presets, RESET GRAPHICS and Low Power never touch them. A build without the phone (`FrontRoomsPhone.Exists` false) hides them (rule 1); WebGL shows them only if it gets the phone.
- **Placement by kind, no fifth tab** (principle 2). A PHONE tab was weighed: the touch header already gives up its heading in long languages and has four tab slots, and the tab would pull a control and an assist out of their groups. The PHONE header keeps the look rows together.

### 8.2 What each option means

**PHONE TEXT SIZE**
- Scales the screen's dot, never the 144 × 192 grid: the glass and everything on it (words, icons, the map) grow together, and short of double type the layout is the same at every step (10 lines of 22 columns; long pages scroll; nothing is truncated; XAG 101, Apple Larger Text). LARGE draws double type on that grid: 11 columns, 5 lines under the strip, 4 under a heading (PHONE_SCREEN_SPEC §9). The map's zoom stays its own control.
- 100 % is the XAG 101 body height as 9 dots, **measured on the player's screen** (contract §4: points per inch, `Screen.dpi` ÷ the UIKit scale, on handhelds; 18 px at 1080 on desktop), until the glass fills the height it may take. A desktop reaches 200 % (a dot of 2 px at 1080p, 4 px at 200 %). On every iPhone held sideways the glass is full below XAG's size already at 100 % (about 0.10 in); LARGE doubles it (§8.7).
- **Choices.** The menu reads `FrontRoomsPhoneView.TextSteps()` and `DoubleTypeStep`. 交互设计's rules (12-04 14:26): `DoubleTypeStep` is the first of 125 / 150 / 175 / 200 whose asked dot is more than 2 % above the largest dot the glass allows in the current language, 0 when all fit, never 100; `TextSteps()` lists single steps at least 2 % apart up to the fit, then `DoubleTypeStep`. The row offers the single steps below `DoubleTypeStep` as percents, then LARGE, stored as 200: any value at or above `DoubleTypeStep` draws double type, so LARGE stays LARGE after a language change or on the Duo's other display. A stored value shows as the largest offered step not above it, and stays stored. Notes: STANDARD under the first stop, DOUBLE under a single 200 %, 5 LINES under LARGE; two choices are the segments STANDARD (10 LINES) · LARGE (5 LINES). Asked when the screen, its safe area or the language changes, and at most once a second (it measures and allocates). Until 交互设计's double type is in main `DoubleTypeStep` is 0, so an iPhone has one size and shows no row.
- So (computed, not run): a 1080p desktop offers all five percents; in CJK 100 · 150 · 175 · 200 at 1366 × 768 and 100 · 175 · 200 at 720p; with double type, every iPhone and the iPad mini STANDARD · LARGE, the iPad 11" 100 · 125 · LARGE.
- **First launch.** On iPhone and iPad a system text size above iOS's default (body font above 17 pt, read at each start by `Assets/Plugins/iOS/FrontRoomsTextSize.mm`) makes LARGE the row's default, as CAMERA MOTION follows Reduce Motion; before LARGE exists, the largest single step. Until the player changes the row it follows the system at each start; Backspace / X returns to that default. Desktop and WebGL start at 100. (The Unity accessibility module planned here is not used: one number does not earn a package, and the compile gate's reference project lacks it.) Check the value on a device.

**REDUCE SCREEN EFFECTS**
- ON (the core's `EffectsOff`, `MotionOff`, `WarningSteady`; PHONE_SCREEN_SPEC §9; 游戏视觉 `20_design.md` D9): the 3D body drops the window's reflection and the panel's response and halves the dot grid, and the A/B swap is a 0.4 s crossfade; the low-battery warning is one steady dim (0.3 s down to 60 %, hold 0.6 s, 0.3 s back); the docked charging bar stands as a still outline (solid when full); authored phone events (A73) show still. Content, segments, the dead screen, the strip's ghost segments (they never move), the ×0.80 world dim while raised, the low backlight and the docked lamps stay. The dot layer has no scanlines or glare of its own. XAG 117 asks for a way to disable moving or flashing content on a UI with text.
- REDUCE FLASHING also gives the steady warning and stills the docked bar; the core reads it itself. The steady warning pushed is either row's (`PhoneSteadyWarning`), not a row of its own.
- OFF (default) still stays inside the photosensitivity limits, for 游戏视觉's LCD look: no high-contrast stripe pattern over about 20 % of the screen (XAG 118: contrast above 10 % fails; GAG: more than 8 static stripes), no more than 3 flashes in a second. Never worded "epilepsy safe" (GAG).

**PHONE SCREEN** (added 2026-12-04: 信息设计's proposal, taken by this line)
- AUTO (default) is the screen as Red set it on 12-03: look A (dark dots on blue-green) in a lit room, look B (lit dots on black) when the room's lamps are off (PHONE_SCREEN_SPEC §2.2). LIGHT keeps A, DARK keeps B, in every room, the docked screen too. Notes: BY LAMPS · BRIGHT · BLACK.
- Why: XAG 102 says a high-contrast mode, light, dark or both, should be provided, and both looks pass 7 : 1 (A 8.8 : 1, B 12.3 : 1). NN/g: light reads better for most people, some with cataract or cloudy eye media read faster in dark, and people should be able to switch (R5-S11, S12). The often-quoted astigmatism claim was not verified, so no player line says it.
- It gives and takes no game information: AUTO follows the lamps' modes only (rule 11), which the player sees in the world.
- `FrontRoomsPhoneSettings.SetScreen(FrontRoomsPhoneScreenLook.Auto | Light | Dark)`, resolved as `FrontRoomsPhone.ScreenDark` (DARK, or AUTO in a dark room; LIGHT never), which the dots, 游戏视觉's panel and cradle, the placeholder and the preview follow. The row is not gated on `FrontRoomsPhoneView.LooksAB`: that is true only while a run's layer has its material, so it is false on the title screen and between runs.

**RAISE PHONE**
- TOGGLE is the default (A72; GAG and XAG 107 on holds). HOLD: up only while the phone input is held; release lowers at once, also mid-raise. Notes: STAYS UP · IF HELD. The words name the control in hand (`FrontRoomsPhone.KeyName`, TAB, or `PadName`, RB, through the pad families); in touch, the phone button.
- Fixed by the contract (§4, §6): release never closes the open reader, whose world is paused (BACK does; then the phone follows the input); after the settings page the phone is down unless the input is held; while docked the input grabs the phone and raises it (TOGGLE) or raises it while held (HOLD), because a dead press reads as broken (this line had proposed nothing happens); on touch the map has + and − buttons and one finger pans. Inputs, fixed in the first build: Tab; RB or View / Select; the touch phone button.

**PHONE HINTS** (added 12-04 for 教程设计's PH12; `../../tutorial/40_phone_teaching.md` §4 "Key hints beside the phone", 3ce9b212; not built: its call comes with 交互设计's hint build, N30)
- With a keyboard or a pad, 交互设计 names the phone's keys beside the raised phone (信息设计's N30), never on the glass and never in touch mode: at most three at a time, each retired at its key's first use or after 60 s shown, kept across launches, keyboard and pad learned apart.
- The row works as STICK HINTS (X2 §3.5): ON gives every phone hint back, keyboard and pad; OFF retires them all. It reads ON while a hint for the input in hand is not yet learned; with touch in hand, which has none, while any keyboard or pad hint is not. Resetting the row sets ON.
- The same on desktop, iPhone and iPad: the hints follow the input in hand, so a pad or keyboard on an iPhone gets them.
- No preview, as STICK HINTS: it changes only the teaching beside the phone in play. Presets never touch it.

**PHONE MAP ARROW**
- ON draws an arrow in the lit current room on the map screen (north-up): which way the player faces. No position inside the room, never on stored documents, nothing of the Relay. Off by default, as THREAT READOUT.

### 8.3 Code and screens

- `FrontRoomsSettings`: `PhoneTextPercent` (with `PhoneTextDefault`), `PhoneScreen`, `PhoneReduceEffects`, `PhoneHoldToRaise`, `PhoneMapArrow`, each with its `Set…`, all raising `Changed`; `PhoneSteadyWarning => ReduceFlashing || PhoneReduceEffects`. Pushed into the phone at load and on every save: `FrontRoomsPhoneSettings.Set(PhoneTextPercent, 100, PhoneReduceEffects, PhoneSteadyWarning, PhoneHoldToRaise, PhoneMapArrow)` (nothing reads the size argument) and `FrontRoomsPhoneSettings.SetScreen(PhoneScreen)`.
- PHONE HINTS is no `FrontRoomsSettings` value: as STICK HINTS (`SetTaught`), the row will read and write 交互设计's flags through a call it names when it builds the hints (read: on while a hint for the input in hand is unlearned, or with touch in hand any; write: all keyboard and pad hints, given back or retired). 交互设计 agreed (12-04 09:03).
- `FrontRoomsSettingsMenu`: keys `PhoneTextSize`, `PhoneScreen`, `PhoneReduce`, `RaisePhone`, `PhoneArrow` (appended); the PHONE header and its rows in `Comfort` (after REDUCE FLASHING), RAISE PHONE in `Controls`, the arrow in `Assist`; none without `FrontRoomsPhone.Exists`. REDUCE FLASHING's words add the phone's low warning when the phone exists. The four picture rows carry `Row.PhonePage` (Notes for PHONE TEXT SIZE, Map for the others); they are `Visual` on desktop, and on handhelds only once `FrontRoomsSettingsMenu.TouchPhonePreview` is set (until then a tap or pad A there would peek at the world without a phone). No rebinding row in the first build.
- **Desktop preview** (this line; Red's 10-24 note, §0): while a picture row is focused on COMFORT or ASSIST, the picture column shows the live world with the raised phone over it at the player's screen proportions (`FrontRoomsPhoneView.Preview(parent, rect, page)`); it fades in over 0.16 s (not under Reduce Motion), leaves when focus moves, a page or list opens or the sheet closes, and follows every change and window resize. Click, Space or Y peeks with the whole screen as `rect`; Enter / A still flips switches.
- The preview as 交互设计 built it: two of the run's own sheets (`EVACUATION PLAN · LEVEL 0` at STAIR A, `· LEVEL B1` at the LANDING, with their item-4 notes), reading and changing nothing of the run; it redraws on a language change and places itself in the same call; `rect` stands for the player's whole screen (the phone keeps its share, so PHONE TEXT SIZE shows); nothing opaque behind it; a second call replaces the first; `Preview(null, default)` removes it and frees its textures. Its glass is lit, in `ScreenDark`'s look, with the placeholder handset (the 3D body is not in the menus). Keep it out of any stencil `Mask` (`RectMask2D` is fine).
- **Touch preview:** 交互设计 builds it in its files for these rows, then sets `TouchPhonePreview`.
- **Sharpness, from this line:** the phone's screen is drawn at the display's native resolution after upscaling, on every preset, RESOLUTION, STP / FSR / bilinear and Low Power. A screen inside the scaled game camera fails XAG 101 below 100 % and may ghost under STP.

### 8.4 Strings (in the nine tables since 12-04; AI drafts for 叙事设计 to sign)

| Key | Explanation | Second-line notes |
|---|---|---|
| PHONE (header; key reused) | | |
| PHONE TEXT SIZE · LARGE | with LARGE: Makes the phone's words larger. LARGE doubles the letters, so half as many lines fit. Long pages scroll. Without: Makes the phone's screen and everything on it larger. Long pages scroll. | STANDARD · … · DOUBLE or 5 LINES; two choices: 10 LINES · 5 LINES |
| PHONE SCREEN · AUTO · LIGHT · DARK | AUTO turns the screen dark when the room's lamps are off. LIGHT or DARK keeps one look in every room. | BY LAMPS · BRIGHT · BLACK |
| REDUCE SCREEN EFFECTS | Takes the glare off the phone's screen. The low-battery warning is one soft dim, the charging bar stands still and the screen fades between light and dark. | FULL LOOK · PLAIN |
| RAISE PHONE · TOGGLE · HOLD | Keys: TOGGLE: {0} raises the phone, {0} again lowers it. HOLD: it stays up only while you hold {0}. Touch: TOGGLE: tap the phone button to raise it, tap again to lower it. HOLD: it is up only while you hold the button. | STAYS UP · IF HELD |
| PHONE HINTS (draft, not in the tables) | Words beside the raised phone that name its keys, when you play with a keyboard or a pad. ON shows them again. | · KEYS BESIDE THE PHONE |
| PHONE MAP ARROW | Adds an arrow to your room on the phone's map, showing which way you face. An assist; off by default. | · YOUR FACING |
| REDUCE FLASHING (with the phone) | Lamp strobes become soft dips, dead tubes stop blinking and the phone's low warning dims smoothly. It reduces flashing; some bright changes remain. | unchanged |

### 8.5 Built, waiting and checks

1. **Built 2026-12-04** (account E): `FrontRoomsSettings` (values, push), `FrontRoomsSettingsMenu` rows, the desktop sheet's preview and peek, `FrontRoomsTextSize.mm`, 28 strings in each of nine tables, the twelve CJK faces re-cut (new glyphs for the strings; three characters no table uses any more left SC and TC), `DISPLAY_SETTINGS.md`. Compile gate macOS + iOS 0 errors, also with the iOS player branch on; not run in Unity (rule 25: the combined test).
2. **Waiting on others:** 交互设计: double type (`DoubleTypeStep`), its touch preview of these rows (then `TouchPhonePreview`), and PHONE HINTS' call (that row comes with N30). 叙事设计: signs the strings. Double type's soft hyphens need nothing in the tables: they live in a phone-only list (叙事设计's `../../narrative/97_player_phone.md` §3.5, landing as `Assets/Resources/Phone/PhoneHyphens.txt` with 交互设计's double type; 交互设计 14:35, 信息设计 agreed 14:44).
3. **Combined test:** the phone rows on desktop, iPhone, iPad, Duo outer and inner in ten languages; values survive a restart; nothing clipped at the largest text; every PHONE TEXT SIZE choice draws differently and the choices follow a language change; with double type, iPhones and the iPad mini show STANDARD · LARGE, LARGE holds on the Duo's other display, and a fresh profile on an iOS device with larger system text starts at LARGE; LIGHT and DARK hold in a lit and a dead room; either reduce switch gives the steady dim; HOLD release is instant and a docked press grabs in both modes; the map arrow shows facing in the lit current room only; the desktop preview and peek on each picture row, with no phone left behind on another row or tab; (after N30) PHONE HINTS reads ON on a fresh profile, OFF retires every phone hint and ON gives them back, with a keyboard and with a pad on all three platforms; the preview drains nothing and makes no noise; phone text stays sharp at LOW, under STP and in Low Power; on a Duo outer screen turned camera top left, a tap on PHONE's centre lowers the phone at CONTROLS SIZE 100, 120 and 140, and on an iPhone SE at 140 a drag on the list's scroll bar under PHONE scrolls (§8.6). CJK at 100 % on 1080p is 16 px: if it reads tight, CJK languages start at 125 % (PHONE_SCREEN_SPEC §9).

### 8.6 PHONE over the raised phone's glass on touch (checked 12-04; the Duo fix in main since 09:01)

交互设计 (08:36) left capping CONTROLS SIZE while the phone is up to this line. Computed from the code, not run (`FrontRoomsPhoneView.Measure` / `EnsureMetrics` / `TouchesGlass`, `FrontRoomsTouchLayout`, `FrontRoomsHandheld.ComputeShape`; script `~/FrontRoomsInteractionWork/settings/phone_footprint/phone_button_grid.py`). The glass takes a touch before PHONE's hit circle, so a drag on the scroll bar under the button scrolls. The table is main from 08:30 to 09:01.

| Right-handed | CONTROLS SIZE 100 | 120 | 140 |
|---|---|---|---|
| iPhone SE (3rd) | clear | clear | the disc meets the glass's margin by 1.6 pt |
| other iPhones, Duo inner, iPad 11", iPad mini | clear | clear | clear |
| Duo outer at launch, camera bottom right / top left | clear | clear | 15.9 / 3.3 pt of the disc on the glass, centre off it |
| **Duo outer, camera top left, settled** | **13.7 pt of the disc on the glass** | **PHONE's centre on the glass** | **PHONE's centre on the glass** |

- Left-handed: the SE as above, the Duo outer at launch 16.3 / 3.3 pt at 140.
- **The cause on the settled Duo outer:** the phone centres its glass in iOS's safe area, which folds the camera's 84 pt band in, while the touch controls use the bleed safe area, which gives it back (`FrontRoomsTouchControls.cs`, `Shape.BleedSafe`). The glass moves 42 pt toward PHONE; from 120 % a tap on the button's centre goes to the screen and only its outer edge lowers the phone. Sheet: `images/phone_button_duo.jpg`.
- **Fixed by 交互设计 at 09:01** on this line's suggestion (`FrontRoomsPhoneView` 271e4671: `EnsureMetrics` and `TextSteps` centre the glass in the bleed safe area; only the Duo differs). From the same script, every Duo outer turn is then clear at 100 and 120; at 140, 25 pt of the disc lies on the glass (the launch turns had 15.9 / 3.3 pt before), centre off it. Other screens are unchanged.
- **This line's call: no cap on CONTROLS SIZE.** PHONE now covers the glass by more than its margin only on the Duo outer at 140 %, a size the player chooses, and its centre stays off it. Look again at the combined test's pictures.
- The variable screen's footprint before the grid (12-03 23:16; its option A landed 12-04 00:15) is in `images/phone_size_iphone.png`.

### 8.7 The fixed grid and the menu (D21, with 系统设计)

**Decided 2026-12-04: C** (A77; Red, 14:05, "全部按推荐" in 系统设计's chat). The menu is built for C; the double type itself is 交互设计's.

One screen of 144 × 192 dots on every platform, in main since 12-04 08:30: PHONE TEXT SIZE scales the dot, never the grid (PHONE_SCREEN_SPEC §3, §9). On a sideways iPhone the dot fills the glass's height at 100 %: text about 0.10 in, under XAG 101's 0.18 in. 交互设计 asked 系统设计 to choose (系统设计's inbox, 12-04 00:16; sheet `../phone/images/phone_grid_choice.jpg`): **A** go back to the variable screen; **B** the grid as landed; **C** the grid, plus double type where the setting asks for more than the glass gives. 信息设计 added **C′** (00:53): C with an iPhone starting at LARGE. What the menu does in each case:

| Choice | PHONE TEXT SIZE, desktop | iPhone | iPad | PHONE SIZE |
|---|---|---|---|---|
| A, back to the variable screen | 100–200 % | 100–200 % | 100–200 % | back, desktop only, only stops that differ |
| B, the grid as landed | 100–200 % (CJK fewer on small screens) | greyed, with its note | up to the fit (100 · 125 · 150 on the iPad 10th gen) | gone |
| C, grid + double type | 100–200 % | STANDARD · LARGE | its single-type steps up to the fit, then LARGE | gone |
| C′, C with LARGE as the iPhone's default | 100–200 % | LARGE (default) · STANDARD | as C | gone |

LARGE on a device held sideways (PHONE_SCREEN_SPEC §9; double type at the fit's dot):

| Device | single type at the fit | LARGE |
|---|---|---|
| iPhone SE (3rd) | 0.09 in | 0.18 in |
| iPhone 16e / 15 Pro / 16 Pro | 0.10 in | 0.20 in |
| iPad mini (offers 100 % · LARGE) | 0.18 in (fit at 101 %) | 0.36 in |
| iPad 11" | 0.25 in (fit at 138 %) | 0.50 in |
| iPad Pro 13" | 0.31 in (fit at 173 %) | 0.62 in |

At LARGE an iPhone reads 11 columns × 5 lines: a document scrolls 4–5 times as much, the map drops its room-name line and Latin soft keys show icons only (spec §3.4; VL518 fits ten languages).

- The core names the steps that draw differently (`TextSteps()`, `DoubleTypeStep`, §8.2), and the menu offers only those. Under C an iOS system text size above the default starts at LARGE; under C′ nothing would have seeded STANDARD, as the system never takes the phone below its default (§8.2).
- **This line recommended C, and Red took it.** Every offered choice changes something, and iOS Larger Text reaches LARGE without opening the menu. It does not meet XAG 101 on an iPhone: the default is under 0.18 in and the largest is 0.20 in, not 0.36. Only A does. **C′** is the one to take if XAG's default must hold on an iPhone (0.18–0.20 in), at the price of 5-line reading for every iPhone player. If 200 % must hold on the grid, the screen that can take larger type without costing a control is the full-screen reader, whose world is held (contract §4).
- **Apple's Larger Text label** (R5-S5, re-read 12-04; this section had called C's LARGE the 200 % it asks, which said more than the page does). It asks for text up to 200 % of "the default size" (or the system's maximum), by Dynamic Type or an app's own control, without saying whose default. Read as the app's, C passes (LARGE is twice STANDARD) and C′ cannot (nothing above its default). Read as the system's, as its Dynamic Type note suggests, LARGE on an iPhone is about 1.8–2.0 × iOS body text under either (0.18–0.20 against about 0.10–0.105 in): at or just short. Only A is clear of the question. Claim it for an iPhone only after a verbatim re-read and a measure on a device.

