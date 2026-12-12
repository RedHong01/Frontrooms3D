# Menu sound · 10 · Research: how games voice their menus

Line: 声音设计 (sound). First pass 2026-11-03; refreshed 2026-12-11 for the menus as they are now (§5). Asked by Red in this line's chat, 2026-11-03: "现有的声音设计也需要做一个新的调研线路，就是在和设置菜单时交互是否有触发音" and "如果有，一整套触发音一般3A/我这种题材的游戏都是怎么做的，调研之后给我的游戏菜单交互触发音优化". Refresh asked by Red 2026-12-11 22:5x in 总控's chat, relayed by 总控 (B, `local_5f104a43`): 「同时在进入UI设置界面的时候，我希望从声音设计的角度来说，应该让进入设置菜时游戏世界的声音消失有一个过渡，而不是直接掐灭声音，同时3A游戏普遍的做法是给游戏设置菜单做那种触发音，比如说每一个按钮和菜单内容在被选中时，移动选择时等有不同的assigned 音频，我希望你能够给我去research这部分。」 Sources in `SOURCES.md` (S1–S27). The design for FrontRooms is `20_design.md`.

## 1. Does FrontRooms make any sound in its menus today? Still no (checked in main 2026-12-11)

| Surface | Interactions | Sound today |
|---|---|---|
| Title | Space / TAP TO START, the title TV | the TV's broadcast only (`Screen/TitleTV`); the start makes no UI sound |
| Pause = the desktop settings sheet (Red 10-24) | Esc opens it with ESC 2 (frost 0.32 s, then the rows dealt; settings line 12-05), RESUME, END RUN, Space peek | none. On the Esc press frame the director pauses every bus but UI and Phone (`FrontRoomsSoundDirector.cs:903-917`, `OnPaused`: SFX, AMB, Music, Subjective), so the world cuts to digital silence on the first frame while the glass is still frosting. This is the cut Red hears |
| Settings rows (`FrontRoomsSettingsMenu`, 4 tabs) | focus move (keys, pad with repeat after 0.35 s then every 0.12 s, mouse hover), Q / E / Tab / bumpers RE-DEAL the tab (12-05), Switch, Segments, Slider, Action, Page, Language, Picker (12-11), reset a row (Backspace, Delete, pad RESET), A on a row with a picture peeks | none |
| DISPLAY group (desktop, 12-11) | MONITOR, WINDOW MODE, ASPECT RATIO, RESOLUTION pickers; APPLY, then APPLYING, then KEEP THIS DISPLAY? (KEEP · REVERT, 20 s countdown; Esc, any close or the timeout reverts) | none |
| Key map / pad map pages, rebinding (`FrontRoomsBindCapture`) | open page, listen for a key, capture, a control another target has asks SWAP WITH …?, a locked target is refused | none |
| Language strip (charms on the key) | hover swings a charm, ← → walk the rail, a pick flies it onto the key, the grid unfolds; the charms swing once when ASSIST is dealt (12-05) | none |
| Touch sheet (iPhone, iPad) | frost 240 ms in / 160 ms out (`TOUCH_CONTROLS.md` §10), taps, slider drags, tab chips, RESUME chip, a tap on the frost | none; on iPhone every menu chip or row press plays one selection haptic (`TOUCH_CONTROLS.md` §7, HAPTICS › CONTROLS) |
| In-game HUD B, the phone | key flight, land, padlock tug, unlock drop, broken door; the phone's keys and reader | yes: HUD B's six real-Foley cues (`UI/Hud*`) and the phone's nine events on its own bus (code .31) |

There is still **no audio section in settings** (the settings line lists a SOUND tab as optional). The FMOD project has the three VCAs a volume page would drive (`VCA Music`, `VCA SFX` incl. UI, `VCA Ambience`).

## 2. What large games do (the common grammar)

1. **A small, fixed vocabulary, one sound per meaning.** Focus (move), commit (select/confirm), back (cancel/close), refused (error, unavailable), value change (slider step, toggle), page/tab change, open/close of the menu. Platform holders write this into their accessibility rules: sounds for different key events must be distinct (XAG 105 via the Game Accessibility Guidelines, S3, S4), and Xbox itself lets players mute "focus blips" and "page whooshes" (S5). Engines ship the split by default: a button style has separate hovered and pressed sounds, and Unreal's CommonUI adds one per state, a locked button's press included (S22).
2. **A hierarchy of weight.** Focus is the lightest (a tick: the cursor moved); commit is brighter or heavier; back is duller or falls; refused is distinct in timbre, not just louder (S1, S2; Civilization VII's GDC talk is built on "hierarchies and design principles", S6; Formosa's GDC 2025 talk on UI sound "with intention": clarity and function first, then character, S7).
3. **Short, and never longer than the motion.** A sound that outlasts its transition makes the menu feel slow (S2). Typical lengths: focus 20–80 ms, commit 80–250 ms, open/close up to the animation's length.
4. **Repeats are limited and varied.** Held keys, a scrolled list and a dragged slider fire many events: rate-limit them (one tick per step, at most every 40–60 ms) and vary pitch slightly so they never machine-gun (S1, S2). FMOD carries the limit on the event itself: an instance started inside its Cooldown does not start; Max Instances steals or refuses (S23).
5. **The world ducks under the menu.** A pause snapshot lowers and low-passes the game rather than cutting it, so the place is still felt and the UI reads on top (§5.1). In this project the EXAMINE close-up already does this (room tone 10 dB down, after SOMA's Safe Mode, AUDIO_CONTRACT); the pause does not.
6. **Players control it.** Separate volumes for music, voice, effects, ambience, and often a UI slider (Grounded's six sliders are XAG 105's example, S3); a mono option; on Xbox a system switch to mute navigation sounds (S5). The Last of Us Part II goes further: menu narration and an audio glossary of every cue (S8).
7. **On phones the sound rides with haptics.** Match a haptic to its animation, synchronise sound with it, keep feedback for moments that matter (S9, S10, S24; §5.3).

## 3. What horror games do (the genre's own rule: the menu belongs to the world)

- **Diegetic or period hardware, not abstract bleeps.** Alien: Isolation built its whole interface from 1979 technology: UI recorded to VHS and played back on tube TVs, sound made with "quarter inch tape, razor blades and all things analogue" (S11, S12). Dead Space put the inventory and the store inside Isaac's RIG (GDC 2013, S13). The menu sounds like an object of that world, so opening it does not break the dread.
- **Restraint.** Silent Hill 2 (2024) lets the player switch every UI element off and lets sound do the guiding (S14). Horror menus are quiet: the tension is the world's, the menu only answers.
- **No musical stingers in the menus.** Tonal blips teach the ear a meaning; horror keeps tonal cues for threat. *[Our observation of RE2 (2019), RE Village, Alien: Isolation, Amnesia: menus answer with clicks, paper and machine noise, not tones; not from a published source.]*
- **Pause rarely cuts to digital silence.** Either the room tone stays under the menu (SOMA's Safe Mode, already our model for EXAMINE) or the menu has its own bed (RE's save-room music) (S15).

## 4. What follows for FrontRooms (constraints from our own rules)

- **The only tonal chime in the game is the Relay's lock-on** (RELAY 9.4). No menu sound may be a chime, a beep or a musical tone, or the ear learns the wrong thing.
- **Era lock ≤ 1993, an American office of c.1990, no brands.** The menu's paper look (keyline buttons, paper words, the canary yellow focus) asks for the sounds of that office: paper, index cards, a manila folder, a rocker switch, a rotary selector's detent, a desk keyboard, the keychain the language charms hang on.
- **Three-platform parity.** The same events on desktop, iPhone and iPad. Touch has no focus, so it hears commits, steps and pages only; keys and pad hear focus too. iPad has no haptics, so there the sound carries every cue.
- **Rule 24.** Every check of these sounds by capture and measurement, never through Red's speakers.
- **Game code only posts events** (AUDIO_CONTRACT): the menus raise cues, the sound line voices them, as HUD B does with `FrontRoomsKeyHud.SoundCue`.

## 5. Refresh 2026-12-11: the transition, today's controls, inputs and haptics

### 5.1 How the world should leave and come back
- **A pause is a mixer state, not a stop.** A snapshot is recalled when pause is pressed: in-game sounds fall silent while they keep running, and another snapshot brings them back, so nothing has to be stopped and restarted (Garry Taylor, Sony, Develop 2010, S17). A typical pause snapshot pauses effects and ambience and low-passes the music; the gameplay snapshot sets everything back (Greg Lester, S18). Prototype 2's cutscene snapshot paused in-game sound and dialogue but left the HUD's sounds alone (Rob Bridgett, 2012, S16): the split our UI bus already makes.
- **The engines build the fade in.** FMOD snapshots apply by intensity, which an AHDSR modulator or a game parameter ramps (S19); Wwise's Pause and Stop actions take a fade time and a curve (S20); Unity's `AudioMixerSnapshot.TransitionTo` interpolates over a given time (S21).
- **No published source gives standard times or curves** (searched 12-11; the readable sources describe the states, not the timing). Our own rule settles them: a sound never outlasts the motion it answers (§2.3), so the audio takes the menu's motion as built: the desktop glass frosts in 0.32 s (OutCubic) and lifts in 0.32 s, fast first (settings line 12-05 18:57); the touch frost is 240 ms in, 160 ms out; with CAMERA MOTION off everything is done by 0.12 s.
- **What stays:** the room tone (§3, SOMA's Safe Mode); in this game also nothing tonal and nothing that could pass for the Relay.

### 5.2 Controls added since 11-03
- **The deal.** ESC 2 opens the sheet by frosting the glass and then dealing the rows from the right, 12 ms apart, all landed by 0.24 s; Q / E deal the next tab from the key's side (RE-DEAL), and closing sweeps the hand away in a 0.04 s wave. A hand of cards wants one sound per hand, never one per row (12 ms apart would be a buzz).
- **DISPLAY (12-11):** four pickers that step through values, APPLY, an APPLYING wait, and a KEEP THIS DISPLAY? question with a 20 s countdown that reverts by itself.
- **Reset a row** (Backspace, Delete, pad RESET), the rebind's SWAP WITH …? question, the charms' swing when ASSIST is dealt, the phone rows' peek steps.

### 5.3 Mouse, pad, touch and haptics
- **Mouse:** hover is the lightest cue; a pointer sweeping over rows must not rattle (rate limit; only a row it lands on). **Pad:** the held stick repeats after 0.35 s, then every 0.12 s; each repeat is a step and ticks. **Touch:** no focus and no hover; taps and drags only.
- **Haptics, Android's principles (read in full, S24):** effects on very frequent events "should be very subtle"; important events stronger than a toggle or a scroll; "less is more"; co-design visual, audio and haptic effects, since haptics out of sync are unsettling; given buzzy haptics or none, choose none; a keyclick 10–20 ms. Android names CONFIRM and REJECT, and SEGMENT_TICK for items in a list or points on a slider, lighter or suppressed for dense sets (S25). Apple's selection feedback signals a change of selection (S26). Today every menu press on iPhone is the same selection tick (§1).
- **Previews:** a volume or vibration-strength slider that plays a sample of what it sets is a common convention; no accessibility source requires it (XAG asks for separate volumes and a master, S3; XAG's version history recommends previewing a setting's effect, visually, S27).
