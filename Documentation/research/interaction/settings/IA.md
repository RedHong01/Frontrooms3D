# Settings: one information architecture for Mac, Windows, iPhone, iPad and iPhone Duo (proposal, 2026-10-24)

Status: **BUILT 2026-10-24** on Red's word ("目前我希望你把这个做到当前的build里"), with Red's same-morning notes folded in (below). Was: proposal. Research behind each rule: `README.md` §2 (R1 PC/console, R2 mobile, R3 accessibility and components, R4 Unity runtime). Build waits for Red's pick (decision page). Type and sizes are provisional until 平面视觉 signs off. Figma: section `3688:7842` (page 2099:76), under DUO FLOWS. §8 (2026-12-03): the in-game phone's settings, planned, not built.

## 0. Red's notes while it was built (2026-10-24, this line's chat)

- "这里放这些数字有些不知所云，用户很难知道具体这些数值是什么含义，我希望能够直接放更简单直的horizontal scroll bar" → no numbers in segments: CONTROLS SIZE, CONTROLS OPACITY, LOOK SPEED, CAMERA MOTION and RENDER SCALE are plain sliders; ANTI-ALIASING reads OFF · LOW · HIGH.
- "如果用户调整的是视觉相关的设置，我希望在右侧可以有一个预览图直接清楚的给玩家overview当前设置下的游戏状态，玩家点击之后能够直接暂时退出设置菜单，在点击一下之后回归" → GRAPHICS shows a live preview at the top of the right column; a tap (desktop: a click or SPACE) sets the sheet aside to show the game full screen; another tap brings it back. Narrow sheets offer the same from the explanation under the row.
- Outer display per Figma H2 (`3697:8211`) and the Duo give-way / safe-area records; every edge part per the rounded-corner spec (`research/interaction/duo/rounded_corners`: 16 pt from the curve).

## 1. Principles

1. **One system.** Same tabs, same order, same words on every device. A row that cannot work on a device is hidden, never greyed out (as HAPTICS on iPad today).
2. **Groups are tabs; one group per page.** GRAPHICS · COMFORT · SOUND · CONTROLS · ASSIST. Desktop: a tab row under the title, switched with Q / E (LB / RB on a controller). Touch: the same tab row in the sheet's header, tapped.
   - **The switch deals the new group in (4 · 重新发牌, RE-DEAL).** Red, 2026-12-05 12:21 in 交互设计's chat: "选4redeal" (plain turn, checked), of 交互设计's four directions (their settings_motion `SPEC.md`, §4 · 4). The rows are cards: the new group's come in one by one from the key's side (Q from the left, E from the right; a clicked tab by where it lies), 24 px over 0.14 s (2.3 % of the list's width, so less on a window narrower than 16:9), the first 0.04 s after the press and the rest 14 ms apart at most, all landed by 0.24 s; a leading section header comes with the first row and the picture column with it. The old rows slide 18 px (1.75 %) the other way in the same wave, each just ahead of the new row at its height, so the list is never empty; an open map leaves as one card. The yellow bar cuts to the new focused row on the press frame, drawn apart from the cards; each landing row's divider ticks once; LANGUAGE's charms swing as their row lands. Tab words, the rule and the chips cut; out of a map the corner's boxes stay and only their words fade through. A press mid-switch turns the arriving rows round from where they are. Reduce Motion: one plain hand-over within 0.12 s, nothing moves. The tab already shown does nothing when clicked. Desktop in `FrontRoomsDesktopSettingsView` (SetTab) since 12-05 12:47, brought to 交互设计's checked build notes (their SPEC §7) at 14:11; the charms' swing in `FrontRoomsLanguageStrip.Deal`; touch by 交互设计.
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
| VOLUMETRIC LIGHT (12-05, after SHADOWS) | Segmented | LOW (the analytic air, still) · HIGH (the marched air, drifting) | ● HIGH | ● HIGH | ● LOW | ● LOW | ● LOW | P1 (built) |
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
| MOUSE SENSITIVITY | Slider 25 · 50 · 75 · 100 · 125 · 150 · 200 % | ● | — | built 12-11 (Red's pick, LOOK group after the maps) |
| INVERT MOUSE | Switch | ● | — | built 12-11 |
| CONTROLLER LOOK SPEED | Slider 50 · 75 · 100 · 125 · 150 % (160°/s at 100) | ● | ● (CONTROLLER list) | built 12-11 |
| INVERT CONTROLLER | Switch | ● | ● (CONTROLLER list) | built 12-11 |
| CONTROLLER RESPONSE | Segmented LINEAR · CURVED · PRECISE (the right stick's curve; CURVED = squared, as before) | ● | ● (CONTROLLER list) | built 12-11 |
| CONTROLLER DEAD ZONE | Slider 4 · 8 · 12 · 16 · 20 · 25 % (both sticks' inner dead zone) | ● | ● (CONTROLLER list) | built 12-11 |
| VERTICAL LOOK | Slider 50 · 75 · 100 · 125 · 150 % (up and down against left and right; mouse, pad, drag) | ● (LOOK, last) | ● (LOOK, after INVERT LOOK) | built 12-11 |
| CONTROLLER TYPE | Segmented AUTO · XBOX · PLAYSTATION · NINTENDO (names; NINTENDO also swaps the menus' confirm and back) | ● (KEYS, under the maps) | ● (CONTROLLER list) | built 12-11 |
| INVERT LOOK | Switch (the touch drag; a mouse on a handheld) | — | ● | exists |
| LOOK SPEED | Slider, five stops 60 · 80 · 100 · 120 · 150 % | — | ● | built |
| GYRO LOOK | Segmented OFF · WHILE TOUCHING · ALWAYS | — | ● | exists → segmented |
| GYRO SPEED | Slider 50 · 75 · 100 · 150 · 200 % (1:1 at 100) | — | ● | built 12-11 |
| STICK | Segmented FLOATING · FIXED | — | ● | exists → segmented |
| RUN | Segmented STICK · BUTTON | — | ● | exists → segmented |
| STICK HINTS | Switch | — | ● | exists |
| CONTROLS SIZE | Slider 80 · 100 · 120 · 140 % | — | ● | built |
| CONTROLS OPACITY | Slider 20 · 34 · 50 · 65 % | — | ● | built |
| ~~LEFT-HANDED~~ | — | — | — | removed 2026-12-04 20:52 (Red, 20:45 in 系统设计's chat: the stick always on the left, the raised phone always at the right; A78, §8) |
| HAPTICS · GAMEPLAY | Switch | — | ● (not iPad) | exists |
| HAPTICS · CONTROLS | Switch | — | ● (not iPad) | exists |
| SPRINT | Segmented HOLD · TOGGLE (keys and a pad; TOGGLE ends on a stop, turning back, breath out, the phone up) | ● (KEYS, after the maps) | ● (the pad's or keyboard's list) | built 12-11 |
| SLOW | Segmented HOLD · TOGGLE (keys and a pad; a run ends TOGGLE; the pad's own button LT) | ● (KEYS) | ● (the pad's or keyboard's list) | built 12-11 |
| BREAK GLASS | Segmented HOLD · TAP | ● (E) | ● (USE) | exists → segmented, moves from INPUT |
| RAISE PHONE | Segmented TOGGLE · HOLD (§8) | ● | ● (A78's swipes, §8.2) | built (§8) |

### ASSIST

| Row | Component | Values | Phase |
|---|---|---|---|
| CAPTIONS | Switch | OFF · ON | exists |
| RELAY READOUT | Switch | OFF · ON (off by default, Red 2026-10-03) | exists |
| AIM ASSIST | Switch | OFF · ON (on by default, Red 2026-12-09; a mouse and a pad; `controls_settings/20_design.md`) | built 12-20 |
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
| Volumetric light (12-05) | desktop HIGH; handheld, WebGL LOW | desktop HIGH; handheld, WebGL LOW | desktop HIGH; handheld, WebGL LOW | HIGH (handheld too); WebGL LOW | none (new) |
| HDR render | ON | ON | ON | ON | ON |
| Glass reflections (Mac) | — | — | — | ON | ON (Mac) |

**VOLUMETRIC LIGHT** (in the game 2026-12-05 00:42; the Lighting line's air, `research/light_design/30_air.md` §11). Red, 2026-12-05 00:06, Lighting · 光照优化's chat (plain turn, checked in that transcript): "全部用B，但是iPhone和网页默认a，但是也保留可以开启B的借口（相当于所有移动端都是可以调整到最高规格的，只不过游戏默认以特定画质预设运行如果不额外设置的话）". B, the march (HIGH), is the full spec everywhere; A, the analytic form (LOW: closed-form scattering per lamp, no drift), is the default on iPhone, iPad and WebGL; any platform can be raised. So: every desktop preset HIGH; a handheld LOW at LOW, MEDIUM and HIGH and HIGH at ULTRA ("the highest spec"); WebGL LOW at every preset, its default being ULTRA; the row raises any of them. The iPad counts as mobile with the iPhone (Red named iPhone and web; FrontRoomsAir.PlatformDefault has the iPad on A too): one line in `FrontRoomsQuality.AirFor` if he meant the iPad on B. Low Power Mode (FOLLOW) runs LOW. A WebGL player turns the map's wall rows on (`FrontRoomsMapWorld.WallRowsForQuality = 1`), since the air draws only where they are on: up to 1.5 ms of main-thread rows a frame there; FrontRooms/Surface keeps them compiled out and room tone and the scene's fill stay off and on as before. Dust motes, option D's dust shafts, glints and the kept exp2 fog (Red's option 1) are on at both levels. Desktop LOW and MEDIUM keep HIGH: the haze target is a share of the camera target, so their 70 % and 85 % render scales already cut its cost by about half and a quarter. Cost on an M3 Max at 1440p (Lighting, worst view): HIGH +4.0 ms, LOW +1.0 ms; phones and iPads need a device build before any handheld preset moves. Cost bars: 2 of 3. Its method is part of `FrontRoomsQuality.PipelineKey`, so a change re-runs the warm pass.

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

Red decided the phone on 2026-12-03 ("全部按推荐", A64–A73); 系统设计 gave this line its settings (`../../../system_design/player_phone.md` §3, §5, §11). 交互设计's contract (`../phone/CONTRACT.md`) keeps this section's names and fixes the code surface. The phone is in main, with 平面视觉 · 信息设计's fixed dot grid (144 × 192, `../../info_type/PHONE_SCREEN_SPEC.md`) since 2026-12-04 08:30 (contract 0565907b). For PHONE TEXT SIZE on that grid (D21, §8.7) Red picked **C** (A77) on 2026-12-04 14:05 ("全部按推荐", in 系统设计's chat). Built the same afternoon on 系统设计's word (account E); PHONE HINTS (教程设计's PH12) followed at 18:01 on 交互设计's N30 calls (account B). Sources: `SOURCES.md` R5 and the phone report `../../reports/游戏内 随身智能设备 界面调研.md`.

**A78, where the raised phone stands** (Red, 2026-12-04 20:37-20:45 in 系统设计's chat, recorded in `Documentation/Takeover_2026-10-18/briefs/interaction.md` 20:40 and `briefs/settings_quality.md` 20:46; 交互设计 + 信息设计's proposal `../phone/handheld_place.md`, option A with Red's changes):
- on iPhone and iPad the raised phone stands at the far right, its body never past the screen's middle, one size per display;
- always at the right: LEFT-HANDED is gone (§2), the stick is always on the left;
- no PHONE key on touch: on the phone's own area a left-to-right swipe sets it aside, a swipe in from the screen's right edge brings it back, with 游戏视觉's sideways motion; aside is the lowered state for every rule (系统设计, 20:41). Refined by Red's 2026-12-05 00:39 answers (below): on the map the picture keeps its pan, so the phone is pushed away by its plastic, its top row or the keys; on Notes, Documents and the reader any quick swipe right puts it away;
- on a desktop the phone slid right from 125 % (question 1b), 100 % staying where it was; replaced on 12-05 by the desktop at the right (below);
- narrow iPad windows (Slide Over, a narrow Split View) are not capped for now.

交互设计 builds the place, the cap and the gestures in its files, 游戏视觉 the motion. What A78 changes in the rows is in §8.2, §8.3 and §8.5-8.7.

**A78 on touch, the rows** (Red, 2026-12-05 00:39:16 in 交互设计's chat, a plain user turn: "全部按推荐" on their four questions; `~/FrontRoomsInteractionWork/phone/runs/a78/final/GESTURE_SPEC.md` §7, §16, §17, §21; relayed in `briefs/settings_quality.md` 00:41). In main 00:47 (the setting) and 00:50 (rows, nine tables, CJK faces):
- RAISE PHONE keeps the row and its meaning on touch, with swipe words (§8.2);
- GESTURES gains PHONE · SWIPE (交互设计's L6), a read-only row after USE;
- PHONE HINTS reaches the first-time touch marks too (Red's Q2 = option 3: »» PUT AWAY on the plastic at the first raises, a groove with ‹ at the right edge after the first set-asides, gone after two returns), and says so on handhelds;
- PHONE BY TAP, a touch switch, off by default (Red's Q3 yes): taps on the groove and on the plastic as well;
- LEFT-HANDED's two inert members leave `FrontRoomsSettings` in 交互设计's land_a79 (this line's OK, 00:47);
- A79 (Red 23:55, 系统设计's A79): RUN while the phone is up puts it away and runs at once; no row of this line says otherwise.

**The desktop at the right** (Red, 2026-12-05 08:07:22 in 游戏视觉's chat, a plain user turn: "右边 + D2", the button answer to their question 7, the desktop phone at the right (A1) and set aside as on touch (D2); built by 交互设计 in `land_deskright`, main 10:00:08; `~/FrontRoomsInteractionWork/phone/land_deskright/CHANGES.md` §1, §3, §4):
- on a desktop the raised phone stands at the right at every PHONE TEXT SIZE, where 游戏视觉's body composes it: the body's right edge h / 16 from the frame's (h the glass's height), a third of the body below the glass in view, the body's box at least 20 u right of the middle; A78's slide from 125 % is gone;
- it goes aside to the right and comes back from the right as on touch (D2): Tab, a pad's RB or View, and RUN (dark for 0.10 s, then 0.30 s aside), 0.35 s back, 0.20 s under Reduce Motion (CAMERA MOTION 0 %); a mouse has no strokes;
- the glass grows with PHONE TEXT SIZE only while that place holds, then the type doubles (交互设计's choice C1), so a desktop's row ends at LARGE too (§8.2). This line chose C1 on 12-05 (why in §8.2) and 游戏视觉 left the call to this line (10:1x: either way is fine for them while the glass stays whole in frame), so it is settled;
- with the phone raised at the pause, the desktop peek shows one phone: the preview's glass on 游戏视觉's handset, no placeholder plastic (P-A, §8.3).

### 8.1 Rows (settled here)

| Row | Tab and place | Component | Values (default first) | `PlayerPrefs` |
|---|---|---|---|---|
| PHONE TEXT SIZE | COMFORT, new PHONE header | Segments STANDARD · LARGE where the screen has one single step; else a slider over the single steps, LARGE last where the phone doubles its type; hidden where there is one size (§8.2) | 100 % (LARGE on a handheld with larger system text) | `FrontRooms.Phone.TextPercent` (100–200; LARGE = 200) |
| PHONE SCREEN | COMFORT › PHONE | Segments | AUTO · LIGHT · DARK | `FrontRooms.Phone.Screen` (0–2) |
| REDUCE SCREEN EFFECTS | COMFORT › PHONE | Switch | OFF · ON | `FrontRooms.Phone.ReduceEffects` |
| RAISE PHONE | CONTROLS, after BREAK GLASS (desktop: KEYS group; touch: MOVE group) | Segments | TOGGLE · HOLD | `FrontRooms.Phone.HoldToRaise` |
| PHONE BY TAP (A78, 12-05) | CONTROLS › MOVE, touch only, after RAISE PHONE | Switch | OFF · ON | `FrontRooms.Touch.PhoneByTap` |
| PHONE HINTS | CONTROLS, after RAISE PHONE (touch: after STICK HINTS) | Switch | ON · OFF | none of this line's: 交互设计's learned flags |
| PHONE (A78, 12-05) | CONTROLS › GESTURES, touch only, after USE | Read-only gesture row | SWIPE | none |
| PHONE MAP ARROW | ASSIST, after THREAT READOUT | Switch | OFF · ON | `FrontRooms.Phone.MapArrow` |

- **No PHONE SIZE row** (gone with the fixed grid, 12-04): on one grid it and PHONE TEXT SIZE would be one knob (spec §3.3). The core keeps a stored value that nothing reads, and `LargestSizePercent` returns 80, so a stale binding greys.
- **Same on desktop, iPhone, iPad and both Duo displays.** Rows apply at once, show the changed dot and reset with Backspace / X. Quality presets, RESET GRAPHICS and Low Power never touch them. A build without the phone (`FrontRoomsPhone.Exists` false) hides them (rule 1); WebGL shows them only if it gets the phone.
- **Placement by kind, no fifth tab** (principle 2). A PHONE tab was weighed: the touch header already gives up its heading in long languages and has four tab slots, and the tab would pull a control and an assist out of their groups. The PHONE header keeps the look rows together.

### 8.2 What each option means

**PHONE TEXT SIZE**
- Scales the screen's dot, never the 144 × 192 grid: the glass and everything on it (words, icons, the map) grow together, and short of double type the layout is the same at every step (10 lines of 22 columns; long pages scroll; nothing is truncated; XAG 101, Apple Larger Text). LARGE draws double type on that grid: 11 columns, 5 lines under the strip, 4 under a heading (PHONE_SCREEN_SPEC §9). The map's zoom stays its own control.
- 100 % is the XAG 101 body height as 9 dots, **measured on the player's screen** (contract §4: points per inch, `Screen.dpi` ÷ the UIKit scale, on handhelds; 18 px at 1080 on desktop), until the glass fills the height it may take. On a desktop the glass grows while its place at the right holds (12-05, §8 above): at 16:9 up to 150 % (a dot of 2 px at 1080p, 3 px at 150 %); LARGE then doubles the type at a dot of 3.2 px, letters at 6.4 px a dot where the old 200 % gave 4. On every iPhone held sideways the glass is full below XAG's size already at 100 % (about 0.10 in); LARGE doubles it (§8.7).
- **Choices.** The menu reads `FrontRoomsPhoneView.TextSteps()` and `DoubleTypeStep`. 交互设计's rules (12-04 14:26): `DoubleTypeStep` is the first of 125 / 150 / 175 / 200 whose asked dot is more than 2 % above the largest dot the glass allows in the current language, 0 when all fit, never 100; `TextSteps()` lists single steps at least 2 % apart up to the fit, then `DoubleTypeStep`. The row offers the single steps below `DoubleTypeStep` as percents, then LARGE, stored as 200: any value at or above `DoubleTypeStep` draws double type, so LARGE stays LARGE after a language change or on the Duo's other display. A stored value shows as the largest offered step not above it, and stays stored. Notes: STANDARD under the first stop, DOUBLE under a single 200 % (no listed screen has one since 12-05), 5 LINES under LARGE; two choices are the segments STANDARD (10 LINES) · LARGE (5 LINES). Asked when the screen, its safe area or the language changes, and at most once a second (it measures and allocates). Double type is in main since 12-04 18:54 (D21), so every iPhone shows the row.
- So (computed, not run; 交互设计's table in `land_deskright` CHANGES 1.1): since 12-05 10:00 a desktop ends at LARGE. Latin: every 16:9 and 16:10 window and the ultrawides 100 · 125 · 150 % · LARGE (LARGE from 175 %), 4:3 and 5:4 windows 100 · 125 % · LARGE, an upright 1080 × 1920 window STANDARD · LARGE. CJK: 1366 × 768 and 1280 × 800 100 · 150 % · LARGE, 1280 × 1024 100 · 125 % · LARGE, 720p and 1024 × 768 STANDARD · LARGE, the other listed windows as Latin. Before it a 1080p desktop offered all five percents (in CJK 100 · 150 · 175 · 200 at 1366 × 768 and 100 · 175 · 200 at 720p). A stored 175 or 200 now draws LARGE and the row shows LARGE; the value stays stored. Handhelds with double type: every iPhone, the iPad mini and the Duo outer STANDARD · LARGE; the iPad 11" and the Duo inner 100 · 125 · LARGE; a 13" iPad 100 · 125 · 150 · 175 % · LARGE. Under A78's cap (§8.7; in main since 12-05 04:35) the iPad 11" and the Duo inner offer STANDARD · LARGE and a 13" iPad 100 · 125 · LARGE.
- **Where the phone stands (A78).** On handhelds the body never passes the middle, so the cap can shrink the glass at 100 %: the Duo outer 396 → 341.7 pt, the iPad mini 626 → 574.5 pt; every iPhone and the larger iPads keep their 100 % (`../phone/handheld_place.md` §2.2, §10). On a desktop the phone stands at the right at every step (12-05, §8 above): at 1080p the glass is 288 × 384 px at 100 %, 360 × 480 at 125 %, 432 × 576 at 150 % and 462 × 617 at LARGE, and the body's box starts about 59 % across the view at LARGE (75 % at 100 %), so the crosshair and the picture's left part stay clear at every step. From 150 % at 16:9 only the glass is kept in view: the shell's top and the antenna knob stand above the frame's top. **Why C1** (this line, 12-05): the other way lowers the glass where it would leave the frame, keeping 175 % a single step and putting LARGE at 200 %, but it shows less of the body and its box reaches the crosshair's margin at LARGE, about half the picture. C1 keeps one rule on every platform (the glass stops growing at its place, then the type doubles: Red's C), a smaller phone over the world while walking with it up, and a larger LARGE (letters at 6.4 px a dot at 1080p, against the old 200 %'s 4); its cost is the 175 % step between 150 % and LARGE. 游戏视觉 (12-05 10:1x): either way is fine visually while the glass stays whole in frame, and they accept the shell's top and knob above the frame from 150 % for the reading's sake.
- **First launch.** On iPhone and iPad a system text size above iOS's default (body font above 17 pt, read at each start by `Assets/Plugins/iOS/FrontRoomsTextSize.mm`) makes LARGE the row's default, as CAMERA MOTION follows Reduce Motion; before LARGE exists, the largest single step. Until the player changes the row it follows the system at each start; Backspace / X returns to that default. Desktop and WebGL start at 100. (The Unity accessibility module planned here is not used: one number does not earn a package, and the compile gate's reference project lacks it.) Check the value on a device.

**REDUCE SCREEN EFFECTS**
- ON (the core's `EffectsOff`, `MotionOff`, `WarningSteady`; PHONE_SCREEN_SPEC §9; 游戏视觉 `20_design.md` D9): the 3D body drops the window's reflection and the panel's response and halves the dot grid, and the A/B swap is a 0.4 s crossfade; the low-battery warning is one steady dim (0.3 s down to 60 %, hold 0.6 s, 0.3 s back); the docked charging bar stands as a still outline (solid when full); authored phone events (A73) show still. Content, segments, the dead screen, the strip's ghost segments (they never move), the ×0.80 world dim while raised, the low backlight and the docked lamps stay. The dot layer has no scanlines or glare of its own. XAG 117 asks for a way to disable moving or flashing content on a UI with text.
- REDUCE FLASHING also gives the steady warning and stills the docked bar; the core reads it itself. The steady warning pushed is either row's (`PhoneSteadyWarning`), not a row of its own.
- **No picture** (Q-a, 交互设计's question, this line's call, 12-04 21:19): its effects live on the 3D handset only, which no preview draws (contract A15), so a picture of it would never change. It is a plain row on every platform: no picture column, no peek, no TAP HERE, no PREVIEW chip.
- OFF (default) still stays inside the photosensitivity limits, for 游戏视觉's LCD look: no high-contrast stripe pattern over about 20 % of the screen (XAG 118: contrast above 10 % fails; GAG: more than 8 static stripes), no more than 3 flashes in a second. Never worded "epilepsy safe" (GAG).

**PHONE SCREEN** (added 2026-12-04: 信息设计's proposal, taken by this line)
- AUTO (default) is the screen as Red set it on 12-03: look A (dark dots on blue-green) in a lit room, look B (lit dots on black) when the room's lamps are off (PHONE_SCREEN_SPEC §2.2). LIGHT keeps A, DARK keeps B, in every room, the docked screen too. Notes: BY LAMPS · BRIGHT · BLACK.
- Why: XAG 102 says a high-contrast mode, light, dark or both, should be provided, and both looks pass 7 : 1 (A 8.8 : 1, B 12.3 : 1). NN/g: light reads better for most people, some with cataract or cloudy eye media read faster in dark, and people should be able to switch (R5-S11, S12). The often-quoted astigmatism claim was not verified, so no player line says it.
- It gives and takes no game information: AUTO follows the lamps' modes only (rule 11), which the player sees in the world.
- `FrontRoomsPhoneSettings.SetScreen(FrontRoomsPhoneScreenLook.Auto | Light | Dark)`, resolved as `FrontRoomsPhone.ScreenDark` (DARK, or AUTO in a dark room; LIGHT never), which the dots, 游戏视觉's panel and cradle, the placeholder and the preview follow. The row is not gated on `FrontRoomsPhoneView.LooksAB`: that is true only while a run's layer has its material, so it is false on the title screen and between runs.

**RAISE PHONE**
- TOGGLE is the default (A72; GAG and XAG 107 on holds). HOLD: up only while the phone input is held; release lowers at once, also mid-raise. Notes: STAYS UP · IF HELD. The words name the control in hand (`FrontRoomsPhone.KeyName`, TAB, or `PadName`, RB, through the pad families); in touch, A78's swipes.
- Fixed by the contract (§4, §6): release never closes the open reader, whose world is paused (BACK does; then the phone follows the input); after the settings page the phone is down unless the input is held; while docked the input grabs the phone and raises it (TOGGLE) or raises it while held (HOLD), because a dead press reads as broken (this line had proposed nothing happens); on touch the map has + and − buttons and one finger pans. Inputs, fixed in the first build: Tab; RB or View / Select; the touch phone button.
- **Touch under A78** (decided 2026-12-05 00:39; GESTURE_SPEC §7): TOGGLE (default): the swipe in from the right edge raises at its commit, the push to the right lowers at its commit. HOLD: the phone stays up only while the thumb that brought it in stays down; lifting that thumb sets it aside. The open reader and a raise from code keep their exceptions (PH:190-195): the reader stays up after the lift until BACK or a set-aside stroke, a raise from code until the next set-aside stroke. Touch words (in main 00:50, 叙事设计 signs): "TOGGLE: swipe in from the right edge to bring the phone, push it right to put it aside. HOLD: it stays up only while your thumb holds it in." The keys and the pad keep TOGGLE and HOLD as above.

**PHONE HINTS** (added 12-04 for 教程设计's PH12; `../../tutorial/40_phone_teaching.md` §4 "Key hints beside the phone", 3ce9b212; built 12-04 18:01 on 交互设计's N30 calls, CONTRACT §4)
- With a keyboard or a pad, 交互设计 names the phone's keys beside the raised phone (信息设计's N30), never on the glass and never in touch mode: at most three at a time, each retired at its key's first use or after 60 s shown, kept across launches, keyboard and pad learned apart.
- The row works as STICK HINTS (X2 §3.5): ON gives every phone hint back, keyboard and pad; OFF retires them all. It reads ON while a hint for the input in hand is not yet learned; with touch in hand, which has none, while any keyboard or pad hint is not. Resetting the row sets ON.
- The same on desktop, iPhone and iPad: the hints follow the input in hand, so a pad or keyboard on an iPhone gets them.
- No preview, as STICK HINTS: it changes only the teaching beside the phone in play. Presets never touch it.
- **A78's touch marks** (12-05): on a handheld the row also gives back or retires 交互设计's first-time marks, the groove with ‹ at the right edge and »» PUT AWAY on the plastic (their flags `FrontRooms.Touch.Taught.PhoneEdge`, `.PhoneAside`, read and written by 交互设计's `FrontRoomsPhoneHints`; this line's row only calls it). Its handheld words add: "On touch, the marks that show where the phone comes back and how to put it away."; desktop keeps its line.

**PHONE BY TAP** (A78 on touch, Red's yes 2026-12-05 00:39, 交互设计's Q3)
- Off by default; a touch row only. On: the groove at the right edge is drawn always, a tap on it brings the phone and a tap on the phone's plastic puts it away, the same timed moves as a key. `FrontRoomsSettings.TouchPhoneByTap` (bool) and `SetTouchPhoneByTap(bool)`, saved as `FrontRooms.Touch.PhoneByTap`, read directly by 交互设计's touch layer (no by-name read on iOS). No preview; presets never touch it.

**GESTURES › PHONE · SWIPE** (A78, 交互设计's L6): the touch sheet's gesture list names the phone's gesture after USE: "Swipe in from the right edge to bring the phone. Push it to the right to put it aside." Read-only, like MOVE, LOOK, SLOW and USE; only where the phone exists.

**PHONE MAP ARROW**
- ON draws an arrow in the lit current room on the map screen (north-up): which way the player faces. No position inside the room, never on stored documents, nothing of the Relay. Off by default, as THREAT READOUT.

### 8.3 Code and screens

- `FrontRoomsSettings`: `PhoneTextPercent` (with `PhoneTextDefault`), `PhoneScreen`, `PhoneReduceEffects`, `PhoneHoldToRaise`, `PhoneMapArrow`, each with its `Set…`, all raising `Changed`; `PhoneSteadyWarning => ReduceFlashing || PhoneReduceEffects`. Pushed into the phone at load and on every save: `FrontRoomsPhoneSettings.Set(PhoneTextPercent, 100, PhoneReduceEffects, PhoneSteadyWarning, PhoneHoldToRaise, PhoneMapArrow)` (nothing reads the size argument) and `FrontRoomsPhoneSettings.SetScreen(PhoneScreen)`.
- PHONE HINTS is no `FrontRoomsSettings` value: as STICK HINTS (`SetTaught`), the row reads `FrontRoomsPhoneHints.PhoneHintsOn` each time it is built (ON while a hint for the input in hand is unlearned; with touch in hand, any keyboard or pad hint) and writes `FrontRoomsPhoneHints.SetPhoneHintsTaught(index == 0)`: OFF retires every keyboard and pad hint, ON gives them all back and restarts their 60 s; it saves at once (交互设计 12-04 17:21, `../phone/CONTRACT.md` §4). Key `PhoneHints` (appended), `PhoneHintsRow()` in `Controls`: desktop after RAISE PHONE, touch after STICK HINTS, only with `FrontRoomsPhone.Exists`; default ON, so the row's reset gives the hints back.
- `FrontRoomsSettingsMenu`: keys `PhoneTextSize`, `PhoneScreen`, `PhoneReduce`, `RaisePhone`, `PhoneArrow` (appended); the PHONE header and its rows in `Comfort` (after REDUCE FLASHING), RAISE PHONE in `Controls`, the arrow in `Assist`; none without `FrontRoomsPhone.Exists`. REDUCE FLASHING's words add the phone's low warning when the phone exists. The three picture rows carry `Row.PhonePage` (Notes for PHONE TEXT SIZE, Map for PHONE SCREEN and PHONE MAP ARROW; REDUCE SCREEN EFFECTS has none since 12-04 21:19, §8.2); they are `Visual` on desktop and, since 交互设计 set `FrontRoomsSettingsMenu.TouchPhonePreview` (12-04 21:06), on handhelds. No rebinding row in the first build.
- **Desktop preview** (this line; Red's 10-24 note, §0): while a picture row is focused on COMFORT or ASSIST, the picture column shows the live world with the raised phone over it at the player's screen proportions (`FrontRoomsPhoneView.Preview(parent, rect, page)`); it fades in over 0.16 s (not under Reduce Motion), leaves when focus moves, a page or list opens or the sheet closes, and follows every change and window resize. Click, Space or Y peeks with the whole screen as `rect`; Enter / A still flips switches. In a phone row's peek ← → (or ↑ ↓, as the iPhone's card list) step the row's choice, clamped, with the keys or a pad, and the phone redraws at once; the bar shows BACK · CHANGE there (Red's D-TP1 a with this line's Q-b, 12-04 21:1x, so a pad does the same on every platform; `PeekStepRow`, the same rows as the card: a phone row with two choices or more, never REDUCE SCREEN EFFECTS). GRAPHICS' peek only looks. The preview puts the phone where play does, at the right of the screen it stands for at every step (12-05), so stepping PHONE TEXT SIZE grows the glass in place, and LARGE doubles its type there.
- The preview as 交互设计 built it: two of the run's own sheets (`EVACUATION PLAN · LEVEL 0` at STAIR A, `· LEVEL B1` at the LANDING, with their item-4 notes), reading and changing nothing of the run; it redraws on a language change and places itself in the same call; `rect` stands for the player's whole screen (the phone keeps its share, so PHONE TEXT SIZE shows); nothing opaque behind it; a second call replaces the first; `Preview(null, default)` removes it and frees its textures. Its glass is lit, in `ScreenDark`'s look, with the placeholder handset in the column (the 3D body is not drawn into the menus' pictures). One phone at a time (P-A, `land_deskright`, 12-05 10:00): in the peek, with the phone raised at the pause, the preview lays no placeholder plastic and its glass sits on 游戏视觉's handset in the live world; with the phone down or docked, and in every column, the placeholder as before. On WebGL the camera itself draws 游戏视觉's handset, so their body hides it for any texture render (this preview, a pause's frost) and shows it again after (`player_phone_desk_right`, 12-05 10:03): a column shows one phone there too. Keep it out of any stencil `Mask` (`RectMask2D` is fine).
- **Touch preview** (交互设计, in main 12-04 21:06; `TouchPhonePreview` set in `FrontRoomsTouchControlsView.Awake`): a tablet's picture column (iPad, Duo inner) shows the live game with the phone over it for the chosen phone row; on a narrow sheet (iPhone, Duo outer) the open row offers TAP HERE; a tap, pad A (not on a switch), Y or Space shows the phone full screen where play raises it. On a narrow sheet that peek carries the ROW CARD, the row's choices beside the phone: a tap on a choice, or ← → / ↑ ↓ with a pad or the keys, sets it at once (Red's D-TP1 a, 12-04 21:1x; 交互设计's `PeekRowCard`). On a pictures sheet (iPad, and the Duo inner when the sheet is 700 pt or wider, so not its upright pose) the phone row's full-screen peek has no card but steps the same way since 12-05 07:09 (交互设计's `land_peekstep`, `FrontRoomsTouchControls.PicturesPeekSteps`; agreed with this line 12-05 05:0x): ← or ↑ the previous choice, → or ↓ the next, clamped, with a pad or the keys; the same rows as the card and the desktop's `PeekStepRow` (a phone row with two choices or more, never REDUCE SCREEN EFFECTS, never GRAPHICS); CHANGE stands in the peek's bar where the card would put it (beside BACK, or 28 pt above it) and fades with BACK; the row changes only by leaving the peek. A held direction repeats there (0.35 s, then every 0.12 s), as a pad does on the desktop sheet; the desktop sheet's keys step once per press, as everywhere on that sheet. With a keyboard, Space previews and Enter never does, GRAPHICS included. It draws the phone through `EnsureMetrics` and `Measure`, so under A78 it shows the phone at the right edge, at its one size, by itself (`../phone/handheld_place.md` §13 step 3); its full-screen peek, with the phone raised at the pause, shows one phone too (P-A).
- **Sharpness, from this line:** the phone's screen is drawn at the display's native resolution after upscaling, on every preset, RESOLUTION, STP / FSR / bilinear and Low Power. A screen inside the scaled game camera fails XAG 101 below 100 % and may ghost under STP.

### 8.4 Strings (in the nine tables since 12-04; AI drafts for 叙事设计 to sign)

| Key | Explanation | Second-line notes |
|---|---|---|
| PHONE (header; key reused) | | |
| PHONE TEXT SIZE · LARGE | with LARGE: Makes the phone's words larger. LARGE doubles the letters, so half as many lines fit. Long pages scroll. Without: Makes the phone's screen and everything on it larger. Long pages scroll. | STANDARD · … · DOUBLE or 5 LINES; two choices: 10 LINES · 5 LINES |
| PHONE SCREEN · AUTO · LIGHT · DARK | AUTO turns the screen dark when the room's lamps are off. LIGHT or DARK keeps one look in every room. | BY LAMPS · BRIGHT · BLACK |
| REDUCE SCREEN EFFECTS | Takes the glare off the phone's screen. The low-battery warning is one soft dim, the charging bar stands still and the screen fades between light and dark. | FULL LOOK · PLAIN |
| RAISE PHONE · TOGGLE · HOLD | Keys: TOGGLE: {0} raises the phone, {0} again lowers it. HOLD: it stays up only while you hold {0}. Touch (12-05, A78): TOGGLE: swipe in from the right edge to bring the phone, push it right to put it aside. HOLD: it stays up only while your thumb holds it in. | STAYS UP · IF HELD |
| PHONE HINTS | Words beside the raised phone that name its keys, when you play with a keyboard or a pad. ON shows them again. Handhelds (12-05): the same with "On touch, the marks that show where the phone comes back and how to put it away." before the last sentence. | · KEYS BESIDE THE PHONE |
| PHONE BY TAP (12-05) | A tap on the groove at the right edge brings the phone; a tap on its plastic puts it away. | none |
| PHONE · SWIPE (GESTURES, 12-05) | Swipe in from the right edge to bring the phone. Push it to the right to put it aside. | none |
| PHONE MAP ARROW | Adds an arrow to your room on the phone's map, showing which way you face. An assist; off by default. | · YOUR FACING |
| REDUCE FLASHING (with the phone) | Lamp strobes become soft dips, dead tubes stop blinking and the phone's low warning dims smoothly. It reduces flashing; some bright changes remain. | unchanged |

### 8.5 Built, waiting and checks

1. **Built 2026-12-04** (account E): `FrontRoomsSettings` (values, push), `FrontRoomsSettingsMenu` rows, the desktop sheet's preview and peek, `FrontRoomsTextSize.mm`, 28 strings in each of nine tables, the twelve CJK faces re-cut (new glyphs for the strings; three characters no table uses any more left SC and TC), `DISPLAY_SETTINGS.md`. Compile gate macOS + iOS 0 errors, also with the iOS player branch on; not run in Unity (rule 25: the combined test). PHONE HINTS the same evening (account B, 18:01): the row and its three strings in all nine tables (AI drafts for 叙事设计; ja プレイする and zh 一侧 / 一側 keep to the faces' characters, so no re-cut; check: 612 rows a table, only `AS HIGH` missing); gate macOS + iOS 0 errors.
2. **From others, in main:** 交互设计's A78 (`land_a78`, 12-05 04:35: the handheld place, `HandheldGlassCap = BodyHalf`, the gestures, the touch marks and PHONE BY TAP's reading; this line's touch rows and words had been in main since 00:50), the tablet peek's stepping (`land_peekstep`, 07:09) and the desktop at the right with D2 and P-A (`land_deskright`, 10:00); 游戏视觉's body (`FrontRoomsPhoneBody`) turns the aside on where it is made and, on WebGL, keeps the handset out of texture renders (`player_phone_desk_right`, 10:03; §8.3). **Waiting:** 叙事设计 signs the strings. C1 is settled (§8.2). Double type landed 12-04 18:54 (D21); its soft hyphens live in a phone-only list, `Assets/Resources/Phone/PhoneHyphens.txt` (叙事设计's `../../narrative/97_player_phone.md` §3.5), nothing in the tables.
3. **Combined test:** the phone rows on desktop, iPhone, iPad, Duo outer and inner in ten languages; values survive a restart; nothing clipped at the largest text; every PHONE TEXT SIZE choice draws differently and the choices follow a language change; with double type, iPhones and the iPad mini show STANDARD · LARGE, LARGE holds on the Duo's other display, and a fresh profile on an iOS device with larger system text starts at LARGE; LIGHT and DARK hold in a lit and a dead room; either reduce switch gives the steady dim; HOLD release is instant and a docked press grabs in both modes; the map arrow shows facing in the lit current room only; the desktop preview and peek on each picture row, with no phone left behind on another row or tab; in the desktop peek of PHONE TEXT SIZE, PHONE SCREEN and PHONE MAP ARROW, ← → / ↑ ↓ and a pad's d-pad step the choice (clamped, BACK · CHANGE in the bar) and GRAPHICS' peek does not; on an iPhone and the Duo outer the card's choices set the row at a tap and with a pad; REDUCE SCREEN EFFECTS shows no picture, peek or TAP HERE on any platform; (after N30) PHONE HINTS reads ON on a fresh profile, OFF retires every phone hint and ON gives them back, with a keyboard and with a pad on all three platforms; the preview drains nothing and makes no noise; phone text stays sharp at LOW, under STP and in Low Power; (after A78) on every handheld at 100 % and at its largest step the phone's body stays right of the middle; PHONE TEXT SIZE offers STANDARD · LARGE on the iPad mini, the iPad 11" and both Duo displays, and 100 · 125 · LARGE on a 13" iPad; the touch preview shows the phone at the right edge; set aside and brought back, the phone keeps every phone row's value; RAISE PHONE on touch does what 交互设计's answer says; on a desktop the phone stands at the right at every step in play, in the column and in the peek, Tab and RUN set it aside to the right, and a 16:9 desktop's PHONE TEXT SIZE offers 100 · 125 · 150 % · LARGE (a stored 175 shows and draws LARGE); with the phone raised at the pause the desktop and touch peeks show one phone, no plastic over the handset (`land_deskright` CHANGES §5). CJK at 100 % on 1080p is 16 px: if it reads tight, CJK languages start at 125 % (PHONE_SCREEN_SPEC §9). A78 on touch (12-05): RAISE PHONE's touch words read the swipes; HOLD keeps the phone up only under the thumb that brought it; GESTURES lists PHONE · SWIPE after USE; PHONE BY TAP is OFF on a fresh profile, ON draws the groove and takes the two taps, a relaunch keeps it; PHONE HINTS ON brings the groove and PUT AWAY back, OFF retires them; every new line fits in ten languages (no tofu in ja/ko/zh).

### 8.6 PHONE over the raised phone's glass on touch (12-04; superseded by A78)

A78 removes the touch PHONE key (Red, 12-04 20:39), so this section's question is gone with it: PHONE's disc over the centred glass, and whether CONTROLS SIZE needs a cap while the phone is up. This line's call stands: **no cap on CONTROLS SIZE.** Where the other touch controls give way to the phone at the right edge (pause among them) is 交互设计's A78 design.

What the morning's check found (computed from the code, not run; 交互设计 asked at 08:36): on the Duo outer, turned camera top left and settled, PHONE's centre lay on the glass from CONTROLS SIZE 120 %, because the phone centred its glass in iOS's safe area and the touch controls used the bleed safe area. 交互设计 fixed that at 09:01 on this line's suggestion (`FrontRoomsPhoneView` 271e4671: the glass centred in the bleed safe area). Sheet: `images/phone_button_duo.jpg`; script: `~/FrontRoomsInteractionWork/settings/phone_footprint/phone_button_grid.py`. The variable screen's footprint before the grid (12-03 23:16) is in `images/phone_size_iphone.png`.

### 8.7 The fixed grid and the menu (D21, with 系统设计)

**Decided 2026-12-04: C** (A77; Red, 14:05, "全部按推荐" in 系统设计's chat). The menu is built for C; the double type itself is 交互设计's.

One screen of 144 × 192 dots on every platform, in main since 12-04 08:30: PHONE TEXT SIZE scales the dot, never the grid (PHONE_SCREEN_SPEC §3, §9). On a sideways iPhone the dot fills the glass's height at 100 %: text about 0.10 in, under XAG 101's 0.18 in. 交互设计 asked 系统设计 to choose (系统设计's inbox, 12-04 00:16; sheet `../phone/images/phone_grid_choice.jpg`): **A** go back to the variable screen; **B** the grid as landed; **C** the grid, plus double type where the setting asks for more than the glass gives. 信息设计 added **C′** (00:53): C with an iPhone starting at LARGE. What the menu does in each case:

| Choice | PHONE TEXT SIZE, desktop | iPhone | iPad | PHONE SIZE |
|---|---|---|---|---|
| A, back to the variable screen | 100–200 % | 100–200 % | 100–200 % | back, desktop only, only stops that differ |
| B, the grid as landed | 100–200 % (CJK fewer on small screens) | greyed, with its note | up to the fit (100 · 125 · 150 on the iPad 10th gen) | gone |
| C, grid + double type | 100–200 % | STANDARD · LARGE | its single-type steps up to the fit, then LARGE | gone |
| C′, C with LARGE as the iPhone's default | 100–200 % | LARGE (default) · STANDARD | as C | gone |

Since 12-05 10:00 a desktop ends at LARGE as well: with the phone at the right its glass stops growing where that place holds (§8.2), so the desktop column reads 100 · 125 · 150 % · LARGE at 16:9 today.

LARGE on a device held sideways (PHONE_SCREEN_SPEC §9; double type at the fit's dot), as D21 landed and under A78's cap (`../phone/handheld_place.md` §10: the 9-dot letter at each panel's real density; the Duo at 326 dpi, as main ships):

| Device | 100 % letter: D21 → A78 | largest single step: D21 → A78 | LARGE letter: D21 → A78 | choices under A78 |
|---|---|---|---|---|
| iPhone SE (3rd) | 0.092 in, unchanged | 100 % | 0.183 in (125 %), unchanged | STANDARD · LARGE |
| iPhone 16e / 15 Pro / 16 Pro | 0.101-0.104 in, unchanged | 100 % | 0.203-0.209 in (125 %), unchanged | STANDARD · LARGE |
| Duo outer | 0.122 → 0.105 in | 100 % | 0.244 → 0.210 in (125 %) | STANDARD · LARGE |
| Duo inner | 0.128 in, unchanged | 125 % → 100 % | 0.348 (150 %) → 0.296 in (125 %) | STANDARD · LARGE |
| iPad mini 6 | 0.180 → 0.165 in | 100 % | 0.364 → 0.330 in (125 %) | STANDARD · LARGE |
| iPad 10th / Air 11 | 0.180 in, unchanged | 125 % → 100 % | 0.495 (150 %) → 0.425 in (125 %) | STANDARD · LARGE |
| iPad Pro 11 (M4) | 0.180 in, unchanged | 125 % → 100 % | 0.503 (150 %) → 0.436 in (125 %) | STANDARD · LARGE |
| iPad Air 13 / Pro 13 | 0.180 in, unchanged | 175 % → 125 % | 0.618-0.623 (200 %) → 0.492-0.496 in (150 %) | STANDARD · 125 % · LARGE |

Under A78 every iPhone keeps the figures Red decided C on. The Duo outer and the iPad mini read 8-14 % smaller; 信息设计 confirmed the grid reads at every cap (12-04 20:3x), none below the iPhones' own figures. At 100 % the iPad mini (0.165 in) now joins the iPhones and the Duo under XAG 101's 0.18 in; every device passes it at LARGE.

At LARGE an iPhone reads 11 columns × 5 lines: a document scrolls 4–5 times as much, the map drops its room-name line and Latin soft keys show icons only (spec §3.4; VL518 fits ten languages).

- The core names the steps that draw differently (`TextSteps()`, `DoubleTypeStep`, §8.2), and the menu offers only those. Under C an iOS system text size above the default starts at LARGE; under C′ nothing would have seeded STANDARD, as the system never takes the phone below its default (§8.2).
- **This line recommended C, and Red took it.** Every offered choice changes something, and iOS Larger Text reaches LARGE without opening the menu. It does not meet XAG 101 on an iPhone: the default is under 0.18 in and the largest is 0.20 in, not 0.36. Only A does. **C′** is the one to take if XAG's default must hold on an iPhone (0.18–0.20 in), at the price of 5-line reading for every iPhone player. If 200 % must hold on the grid, the screen that can take larger type without costing a control is the full-screen reader, whose world is held (contract §4).
- **Apple's Larger Text label** (R5-S5, re-read 12-04; this section had called C's LARGE the 200 % it asks, which said more than the page does). It asks for text up to 200 % of "the default size" (or the system's maximum), by Dynamic Type or an app's own control, without saying whose default. Read as the app's, C passes (LARGE is twice STANDARD) and C′ cannot (nothing above its default). Read as the system's, as its Dynamic Type note suggests, LARGE on an iPhone is about 1.8–2.0 × iOS body text under either (0.18–0.20 against about 0.10–0.105 in): at or just short. Only A is clear of the question. Claim it for an iPhone only after a verbatim re-read and a measure on a device.

