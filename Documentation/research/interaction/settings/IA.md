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

### ASSIST

| Row | Component | Values | Phase |
|---|---|---|---|
| CAPTIONS | Switch | OFF · ON | exists |
| RELAY READOUT | Switch | OFF · ON (off by default, Red 2026-10-03) | exists |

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

## 8. The in-game phone's settings (plan, 2026-12-03; not built)

Red decided the phone on 2026-12-03 ("全部按推荐", A64–A73); 系统设计 gave this line its settings (`../../../system_design/player_phone.md` §3, §5, §11). 交互设计's contract (`../phone/CONTRACT.md`) keeps this section's names and fixes the code surface. Its code (`Assets/Scripts/Input/Phone/`) and 游戏视觉's body (`../../player_phone/20_design.md`) are in main since 2026-12-03 23:05 and 22:58; these settings are built when 系统设计 says so. Sources: `SOURCES.md` R5 and the phone report `../../reports/游戏内 随身智能设备 界面调研.md`.

### 8.1 Rows (settled here)

| Row | Tab and place | Component | Values (default first) | `PlayerPrefs` |
|---|---|---|---|---|
| PHONE TEXT SIZE | COMFORT, new PHONE header | Slider | 100 · 125 · 150 · 175 · 200 % | `FrontRooms.Phone.TextPercent` |
| PHONE SIZE | COMFORT › PHONE | Slider | default 100; stops 80 · 90 · 100 · 115 · 130 % | `FrontRooms.Phone.SizePercent` |
| REDUCE SCREEN EFFECTS | COMFORT › PHONE | Switch | OFF · ON | `FrontRooms.Phone.ReduceEffects` |
| RAISE PHONE | CONTROLS, after BREAK GLASS (desktop: KEYS group; touch: MOVE group) | Segments | TOGGLE · HOLD | `FrontRooms.Phone.HoldToRaise` |
| PHONE MAP ARROW | ASSIST, after THREAT READOUT | Switch | OFF · ON | `FrontRooms.Phone.MapArrow` |

- **Same on desktop, iPhone, iPad and both Duo displays.** Rows apply at once, show the changed dot and reset with Backspace / X. Quality presets, RESET GRAPHICS and Low Power never touch them. A build without the phone (`FrontRoomsPhone.Exists` false) hides them (rule 1); WebGL shows them only if it gets the phone.
- **Placement by kind, no fifth tab** (principle 2). A PHONE tab was weighed: the touch header already gives up its heading in long languages and has four tab slots, and the tab would pull a control and an assist out of their groups. The PHONE header keeps the three look rows together.

### 8.2 What each option means

**PHONE TEXT SIZE**
- Scales every word and icon on the phone's own screens: map labels and stamps, lists, notes, documents (the full-screen reader too), tabs, status line, `STAND STILL TO READ` (XAG 101: up to 200 %, icons with the text). Text reflows and scrolls one way only, never truncated (XAG 101, Apple Larger Text). Map zoom stays separate.
- 100 % is the XAG 101 minimum or larger, **measured on the player's screen** (contract §4: `Screen.dpi` on handhelds, 18 px at 1080 on desktop), so PHONE SIZE changes how much fits, never how small the words are.
- XAG 101 body height at 100 % / 200 %: desktop 1080p 18 / 36 px; iPhone (460 ppi, @3x) 27.6 / 55 pt; iPad 11" (264 ppi) 24 / 48 pt; iPad mini (326 ppi) 29 / 59 pt. In the core an iPhone 16 Pro shows 6.3 lines between the status line and the soft keys at 100 %, 2.0 at 200 % (§8.6).
- First launch on iPhone and iPad follows the system text size (nearest stop, never under 100 %), as CAMERA MOTION follows Reduce Motion. API: `UnityEngine.Accessibility.AccessibilitySettings.fontScale` (Android and iOS only). Needs `com.unity.modules.accessibility` in `Packages/manifest.json` (absent today). Unity gives no value range: check on a device. Desktop starts at 100.

**PHONE SIZE**
- The raised phone's footprint against its designed size, anchored bottom centre, still independent of field of view. GAG: a good default, still adjustable, some players want less covered.
- The slider ends at `FrontRoomsPhoneView.LargestSizePercentFor(PhoneTextPercent)` (the core's query, contract §4); the stored value is kept (a Duo unfold brings it back). Where that is the first stop, the row is greyed with the note THE PHONE IS AS LARGE AS THIS SCREEN ALLOWS (draft). On every iPhone and the iPad 11" that is so even at 100 % text (§8.6); the PHONE SIZE row works on desktop (and 130 % on the iPad mini and Duo inner adds 3 pt).

**REDUCE SCREEN EFFECTS**
- ON removes scanlines, glare, LCD ghosting and every flicker on the phone's screen. The low-battery warning becomes one steady dim; authored phone events (A73) show still. Content, segments and the dead screen stay. XAG 117 asks for a way to disable moving or flashing content on a UI with text.
- As built (the core's `EffectsOff`, `MotionOff`, `WarningSteady`; 游戏视觉 `20_design.md` D9): the layer drops scanlines and glare; the 3D body drops the window's reflection and the panel's response and halves the dot grid; the warning is one steady dip (REDUCE FLASHING also gives it and stills the docked screen's charging chase). Kept: the ×0.80 world dim while raised, the low backlight, the dead look, the docked lamps.
- The steady warning applies when **REDUCE FLASHING or REDUCE SCREEN EFFECTS** is on (the spec names only the first; a player who removed flicker should not get one).
- OFF (default) still stays inside the photosensitivity limits, for 游戏视觉's LCD look: no high-contrast stripe pattern over about 20 % of the screen (XAG 118: contrast above 10 % fails; GAG: more than 8 static stripes), no more than 3 flashes in a second. Never worded "epilepsy safe" (GAG).

**RAISE PHONE**
- TOGGLE is the default (A72; GAG and XAG 107 on holds). HOLD: up only while the phone input is held; release lowers at once, also mid-raise.
- Fixed by the contract (§4, §6): release never closes the open reader, whose world is paused (BACK does; then the phone follows the input); after the settings page the phone is down unless the input is held; while docked the input grabs the phone and raises it (TOGGLE) or raises it while held (HOLD), because a dead press reads as broken (this line had proposed nothing happens); on touch the map has + and − buttons and one finger pans. Inputs, fixed in the first build: Tab; RB or View / Select; the touch phone button.

**PHONE MAP ARROW**
- ON draws an arrow in the lit current room on the map screen (north-up): which way the player faces. No position inside the room, never on stored documents, nothing of the Relay. Off by default, as THREAT READOUT.

### 8.3 Code and screens

- `FrontRoomsSettings`: `PhoneTextPercent`, `PhoneSizePercent`, `PhoneReduceEffects`, `PhoneHoldToRaise`, `PhoneMapArrow`, each with its `Set…`, all raising `Changed`; `PhoneSteadyWarning => ReduceFlashing || PhoneReduceEffects`. It pushes them into the phone with one call at load and on every change, REDUCE FLASHING included: `FrontRoomsPhoneSettings.Set(PhoneTextPercent, PhoneSizePercent, PhoneReduceEffects, PhoneSteadyWarning, PhoneHoldToRaise, PhoneMapArrow)`.
- `FrontRoomsSettingsMenu`: five `Key`s appended; rows in `Comfort`, `Controls`, `Assist`, hidden unless `FrontRoomsPhone.Exists`; the four look rows `Visual`. RAISE PHONE's words name `FrontRoomsPhone.KeyName` (TAB) or `PadName` (RB, through the pad families); on touch "the phone button". No rebinding row in the first build.
- **Preview** (Red's 10-24 note, §0: visual settings get a preview and a full-screen peek). `FrontRoomsPhoneView.Preview(parent, rect)` draws the raised phone at the current settings on a fixed sample screen (a stored plan, a long note, the map for the arrow), reading and changing nothing of the run; `Preview(null, default)` removes it. As built: `rect` stands for the player's whole screen (the phone keeps its share, so PHONE SIZE shows; with the whole screen it sits where the game draws it), nothing opaque is drawn behind it, a second call replaces the first, `Preview(parent, rect, page)` holds one page (Notes suits PHONE TEXT SIZE, Map the others), and it draws the placeholder handset (the 3D body is not in the menus). Desktop sheet (this line): picture column on COMFORT and ASSIST while a phone row is focused, the live world picture under the phone; call again after each change, remove when the row loses focus or the sheet closes; click, Space or Y peeks with the whole screen as `rect`; Enter / A still flips switches (today the peek is GRAPHICS only). Touch: 交互设计 builds these `Visual` rows' preview in its files.
- **Sharpness, from this line:** the phone's screen is drawn at the display's native resolution after upscaling, on every preset, RESOLUTION, STP / FSR / bilinear and Low Power. A screen inside the scaled game camera fails XAG 101 below 100 % and may ghost under STP.

### 8.4 Strings (drafts; 叙事设计 signs; nine tables and font re-cut at build)

| Key | Explanation | Second-line notes |
|---|---|---|
| PHONE (header) | | |
| PHONE TEXT SIZE | Makes the words and icons on the phone larger, up to twice the size. Long pages scroll. | STANDARD · · · · DOUBLE |
| PHONE SIZE | How large the raised phone is on your screen. Words on it keep their own size. | SMALLEST · · · · LARGEST |
| REDUCE SCREEN EFFECTS | Takes the glare, scanlines and smear off the phone's screen and softens its dot grid. Its low battery warning dims once instead of flickering. | FULL LOOK · PLAIN |
| RAISE PHONE · TOGGLE · HOLD | Keys: TOGGLE: {0} raises the phone, {0} again lowers it. HOLD: it stays up only while you hold {0}. Touch: TOGGLE: tap the phone button to raise it, tap again to lower it. HOLD: it is up only while you hold the button. | PRESS UP · DOWN / WHILE HELD |
| PHONE MAP ARROW | Adds an arrow to your room on the phone's map, showing which way you face. An assist; off by default. | · YOUR FACING |
| REDUCE FLASHING (new text) | Lamp strobes become soft dips, dead tubes stop blinking and the phone's warning dims. It reduces flashing; some bright changes remain. | unchanged |

### 8.5 Build order and checks

1. On 系统设计's word (the code is in main): `FrontRoomsSettings` (values and the push), `FrontRoomsSettingsMenu` rows (PHONE SIZE greyed as above), the desktop sheet's picture and peek, `com.unity.modules.accessibility` in the manifest, strings, `DISPLAY_SETTINGS.md`; gate macOS + iOS; land.
2. Needed from others: 交互设计: its touch preview of these rows; §8.6's options. 叙事设计: strings.
3. Combined test: five rows on desktop, iPhone, iPad, Duo outer and inner in ten languages; values survive a restart; nothing clipped at 200 %; either reduce switch gives the steady dim; HOLD release is instant and a docked press grabs in both modes; the preview drains nothing and makes no noise; phone text stays sharp at LOW, under STP and in Low Power.

### 8.6 The footprint on touch screens (checked 2026-12-03 against main, for 游戏视觉)

From the code, not a device: `FrontRoomsPhoneView.Measure` / `BodyBox` / `TouchesPhone`, `FrontRoomsPhoneBody.Pose`, `FrontRoomsTouchLayout`. Sheet: `images/phone_size_iphone.png`; scripts in `~/FrontRoomsInteractionWork/settings/phone_footprint/`. Duo: 460 ppi assumed. The touch box is where a finger counts as the phone (a control's own hit still wins); a negative gap means the control lies under it.

At 100 % text and CONTROLS SIZE 100 %, **every PHONE SIZE step draws the same phone** on every iPhone and the iPad 11": the 19 columns already put it at the safe height.

| Screen | phone screen, pt | touch box, % of width | 3D body drawn, % | stick rest | PHONE button | BACK |
|---|---|---|---|---|---|---|
| iPhone 16 / 17 Pro | 349 × 322 | 22–78 | 63 | −16 | −42 | +16 |
| iPhone 17 Pro Max | 349 × 359 | 24–76 | 57 | +17 | −9 | +49 |
| iPhone 16e | 349 × 310 | 21–79 | 65 | −14 | −40 | +18 |
| iPhone 13 mini | 361 × 296 | 20–80 | 70 | −36 | −62 | −4 |
| iPhone SE (3rd) | 372 × 310 | 12–88 | 88 | −66 | −93 | −35 |
| Duo outer | 349 × 371 | 19–94 | 81 | −105 | −131 | −73 |
| Duo inner | 349 × 465 | 21–79 | 58 | +54 | +27 | +85 |
| iPad 11" | 302 × 404 | 30–70 | 40 | +156 | +120 | +201 |
| iPad mini | 372 × 495 | 24–76 | 52 | +79 | +42 | +123 |

- Larger text on an iPhone 16 Pro: touch box 17–83 % at 125 %, 12–88 % at 150 %, 4–96 % at 200 % (39 pt a side). On an SE from 150 % it covers the whole width: with the phone up no touch can start the stick or the look (pause, PHONE and BACK still answer). CONTROLS SIZE 140 % moves the controls inward: stick −64, PHONE −101, BACK −20 on the 16 Pro at 100 % text.
- The rect on an iPhone is wider than the panel's 3 : 4 by more than the body's 12 % stretch, so the 3D body grows whole: its shell reaches about 31 pt a side past the touch box (16 Pro), the panel passes the screen's top and bottom, and the antenna is above the screen.
- 游戏视觉's thumb-zone rule (the outer 35 % each side free) cannot be met at XAG 101 text on an iPhone: a 3 : 4 phone inside it holds about 8 columns. The real controls are the better test.
- Options sent to 交互设计 (its files): **A**, on touch let `TouchesPhone` take the screen plus 8 pt (16 Pro: 29–71 %, stick +45, PHONE +19, BACK +77; the SE and the Duo outer still cover some controls); **C**, with A, on touch keep the screen at most 45 % wide and wrap at fewer columns (200 % on the 16 Pro: 27–73 %, stick +22, PHONE −4, 10 columns instead of 18). Fewer columns alone (15 or 12) narrow it to 26–74 % or 28–72 % but give PHONE SIZE almost nothing.

