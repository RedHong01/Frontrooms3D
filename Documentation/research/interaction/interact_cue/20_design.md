# Interact cue · H1 frob lift with a gradual rise (交互设计, 2026-12-09)

## Ask and decision

- **Problem.** QA's 12-06 playtest (iPad with a pad): small usable things (the key in the cabinet, the TV) were hard to find and
  hard to aim at; nothing set them apart from the rest of the room.
- **Red, 2026-12-09, 交互设计's chat (plain turns).** First: a highlight and an outline for usable objects, filmed for a choice.
  Then: "我希望你试试不同的高亮和描边的风格" and "首先调研都有哪些主流的游戏的高亮和描边风格，然后再做视频演示". The survey and its
  ten-style shortlist (H1-H5 highlights, O1-O5 outlines) are in `10_research.md`; the ten were filmed on one look path.
- **The pick:** "选择H1，但是这个提亮我希望能够是渐变提亮，而不是直接就亮" (H1, but the lift rises gradually instead of switching on),
  then, after a film of four ramp lengths (0.1, 0.3, 0.6, 1.0 s): "0.5秒即可".

## What the player sees

- Only the object under the crosshair lights up a little: its colour x 1.30, plus 0.04 of paper (#F4F1E8) as self-light, so a
  key in shadow still answers. Nothing else in the room is marked; no line, no glow, no motion.
- **Timing.** It rises over 0.5 s and falls over 0.25 s (half the rise, as in the films). The level runs on a linear clock and is
  drawn through smoothstep, so it eases in and out. Looking away mid-rise dims it from where it got to; looking back mid-fall
  brightens it again from there. Nothing pops.
- **A glance does not flash.** A crosshair crossing a key in two frames (0.07 s) lifts it to about 5 %; the survey's 100 ms
  default (The Dark Mod) gave 74 %. Measured on the prototype at 0.1 / 0.3 / 0.6 s: +6.7 / +1.1 / +0.2 (of 255) on the key.
- **What counts as aimed:** a close-up target (the TV, a plan, the terminal), a key, a door (its leaf; a target over 1.2 m gets
  half the lift), the phone and the sets on the desk: whatever the game's aim picks, as the prompt does.
- **Never:** glass or a pane or latch being held (rule 11), anything behind a wall (the lift is depth-tested), anything in a pause,
  a close-up or a caught frame (the game does not aim then).

## How it is built

- `Assets/Scripts/Input/Cue/FrontRoomsInteractCue.cs` (交互设计). `Aim(thing, map)` once a frame: the thing's renderers (a close-up
  target's own; a collider's door leaf through `map.DoorOf`, its own renderers, or for a small trigger with none its parent's
  under 1.5 m; any other component or GameObject: its renderers), cached per object. Mesh renderers only; never one with a glass
  material, a screen's picture (FrontRooms/ScreenVideo, PhoneLCD, PhoneDots: the casing lifts, the picture does not, so a dark
  screen never reads as coming on) or renderingLayerMask 0 (URP skips those on purpose: a glass RT body proxy, the Relay's glass
  mirror); never layer 30 (游戏视觉's review, 12-09 14:5x). They carry rendering-layer bit 12 while aimed and bit 13 while fading
  out. Light layers are off in both URP assets, so the bits change no lighting; bits in use elsewhere: 0 default, 1 the station
  dressing, 29 and 30 the glass RT. `FrontRoomsInteractCue.Bits` is public: code that copies a renderer's mask into a new
  renderer clears it (游戏视觉: the placard's key line, the station paper's overlay), or the copy keeps the lift.
- One URP raster pass at `AfterRenderingTransparents`, enqueued from `beginCameraRendering` for Base game cameras only, and only
  while something is lifted: at most four renderer lists with an override material (aimed and fading, times two passes).
  The render graph pools pass data: the pass clears its list of handles each time (a reused one held an earlier frame's handles in
  the prototype: "RendererList already executed" in every capture).
- `Assets/Resources/Input/Cue/FrontRoomsCueLift.shader` (`Hidden/FrontRooms/CueLift`): pass 0 `Blend DstColor One` (dst x (1 + k)),
  pass 1 `Blend One One` (paper x 0.04); ZTest LEqual, ZWrite Off, Offset -1, -1. In Resources so `Shader.Find` has it in a build.
- **The hook** (关卡设计's file, with their OK): in `FrontRooms3DGame.UpdateAim`, after `PhoneAim(ray)`:
  `FrontRoomsInteractCue.Aim(inspectAimed != null ? (UnityEngine.Object)inspectAimed : aimedHold ? null : aimed, map);`.
  `UpdateAim` runs only while Playing.
- `FrontRoomsInteractCue.Enabled` turns it off (no settings row yet).
- **Prewarm:** nothing draws `Hidden/FrontRooms/CueLift` before the first aim, so its first draw may hitch on Metal / WebGL; asked
  of 着色器预加载优化 (briefs/shader_prewarm.md, 12-09).

## Not in main

- The other nine styles, the survey's films and the film modes of the touch playtest driver stay in 交互设计's work folder
  (`~/FrontRoomsInteractionWork/controls_settings/`: `proto/`, `films_for_red/` 4-7, `film/run6`, `run8`).
- Aim assist (the same 12-09 ask): a prototype, waiting on Red's feel.

## Check (rule 25: in the combined test)

- Desktop and iPad: aim at the stair key in the key cabinet: it lifts over about half a second; look away: it dims in a quarter.
- Sweep fast across the cabinet: no key flashes. Aim at a door: its leaf lifts at half. Aim at window glass: nothing.
- Pause, a close-up, the caught card: no lift. A floor change: no lift left on anything.
