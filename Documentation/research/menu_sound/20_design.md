# Menu sound · 20 · Design for FrontRooms

Line: 声音设计, 2026-11-03, refreshed 2026-12-11. Research and sources: `10_research.md`, `SOURCES.md`. Status: decided by Red 2026-11-03 ("全部按推荐": M1 B, M2 B, M3 B); the build was paused by Red the same day ("先暂停这条线") and is parked, not in main (`~/FrontRoomsSoundWork/menu/park/PARK.txt`). The 12-11 refresh fits it to today's menus: the transition in and out (§3) now has times and curves, the vocabulary gains Deal, Gather, Limit, Reset and Question (§2), and haptics have a table (§5b). Changes since 11-03 are marked **(12-11)**. The code hook (§4) is the settings line's and 交互设计's to raise; the sound line voices it.

## 1. The idea in one line

The menus sound like the office the game is set in, c.1990: paper, index cards, a manila folder, a rocker switch, a rotary selector's detent, a desk keyboard, the keychain the language charms hang on. Quiet, short, never a tone (the Relay's lock-on stays the only chime in the game). The world fades out under the menu along the glass's own curve and the building stays faintly behind it, instead of cutting to digital silence. **(12-11)** The sheet now frosts and then deals its rows like cards, so a hand dealt sounds like index cards dealt.

## 2. The vocabulary (one sound per meaning, lightest to heaviest)

All 2D on the UI bus (never paused, never ducked by the pause), levels relative to `UI/HudKeyLand` (0 dB). Length is the sound's, never longer than the motion it answers.

| Cue | When | Sound (the object) | Level | Length | Repeats |
|---|---|---|---|---|---|
| Focus | focus moves to another row or button: keys, pad (each repeat of a held stick), ↓ past the last row to RESUME, the corner's ← →; the mouse only when the pointer comes to a new row **(12-11)**. Not on touch | a rotary selector's detent, the lightest tick | -14 | 20-40 ms | at most every 45 ms; ±0.5 st |
| Limit **(12-11)** | ↑ at the first row; ← → at the end of a Segments row, a Picker or a slider that cannot go further | the selector at its end stop: the detent, duller | -16 | 20-40 ms | at most every 150 ms |
| Step | a Segments row or a Picker (MONITOR, WINDOW MODE, ASPECT RATIO, RESOLUTION **(12-11)**) changes value; ← → in a phone row's peek | the same detent, heavier, with the switch's spring | -8 | 40-70 ms | one per step |
| Slider tick | a Slider passes a step (dragged, keys, pad) | the detent, pitched by the value (-2 st at 0, +2 st at 1) | -12 | 20-40 ms | at most every 40 ms; a fast drag is a few ticks, not a buzz |
| Switch on / off | a Switch row toggles | a rocker switch: on is the bright snap, off the lower one | -6 | 60-100 ms | one |
| Commit | an Action (RESET GRAPHICS), APPLY, KEEP, a bind's swap, a page's entry, a language pick's confirm; END RUN takes the heaviest take **(12-11)** | a push button seated, with its click | -4 | 80-150 ms | one |
| Back | leave a page, close a sub-view; REVERT, Esc on KEEP THIS DISPLAY?, its 20 s timeout, a bind cancelled **(12-11)** | the commit's button released: duller, 2-3 st lower | -7 | 60-120 ms | one |
| Refused | a row that cannot change now, a locked bind target **(12-11)** | a locked desk drawer's short bump: dull, wooden, no rattle (never the door's `Locked` rattle, which means a locked door) | -6 | 80-120 ms | at most every 300 ms |
| Reset **(12-11)** | Backspace, Delete or pad RESET puts a row back to its default; DEFAULTS puts a whole list back (heavier take, -5) | the selector spun back to its home detent: two or three quick detents | -8 | 80-120 ms | at most every 150 ms |
| Deal **(12-11, replaces Tab and the menu's sheet slide)** | the sheet opens (ESC, the pause key on touch) and a tab is dealt (Q / E / Tab / bumpers, a tab clicked or tapped) | one riffle of index cards for the whole hand, never one per row (the rows are 12 ms apart); from +0.04 s with the first card; panned 20 % to the side the rows come from (E and the open from the right, Q from the left) | -9 | about 0.2 s, ends as the last row lands (0.24 s) | a new deal takes over the old one: hammering Q / E eight times a second gives one riffle per press, never a pile-up |
| Gather **(12-11)** | the sheet closes (ESC, RESUME, B, the touch RESUME chip, a tap on the frost) | the hand swept up and squared | -10 | 60-100 ms | one |
| Question **(12-11)** | KEEP THIS DISPLAY? appears after APPLYING; a bind's SWAP WITH …? | one card set down in front of you | -8 | 100-150 ms | one |
| Page open / close | key map, pad map open / close; LANGUAGE's grid unfolds / folds (smaller take) **(12-11)** | a sheet slid out of / back into a folder | -8 | 200-300 ms | one |
| Bind listening / captured | the key map waits for a key / takes it | silence while it waits; on capture a desk keyboard's keystroke (the key's travel and bottoming) | -6 | 60-100 ms | one |
| Charm hover / pick | the language strip: a charm swings (hover, and each ← → along the rail **(12-11)**) / flies onto the key | the keyring's small tinkle / the keys landing (the same keys as HUD B's `HudKeyLand`, so the strip and the HUD speak one language) | -14 / -4 | 100-300 ms | hover at most every 150 ms |
| Charm swing **(12-11)** | the charms swing once as ASSIST is dealt | the same tinkle, barely there | -22 | 100-200 ms | once per arrival |

Not voiced: the frost itself (the world's fade is its sound, §3), the APPLYING wait, KEEP THIS DISPLAY?'s 20 s countdown (no clock tick: in this game a tick would read as a threat), the frame-rate meter, the Space peek (the world under it is the sound), text input, the mouse wheel and the touch column's scrolling, a press on the tab already shown, the title's start (the title door and TV already carry it).

Rules: no tones, chimes or musical stingers; no reverb on menu sounds (they are close to the hand); mono sources, centred, but for Deal's pan **(12-11)**; each cue 2-3 takes, picked without repeat; nothing on a timer, only on an action. Every cue sounds the same with keys, pad, mouse and touch; only which cues happen differs (touch has no Focus, Limit is rare there).

## 3. The transition in and out (rewritten 12-11)

**Today:** on the Esc press frame `OnPaused(true)` pauses SFX, Ambience, Music and Subjective at once (`FrontRoomsSoundDirector.cs:903-917`): digital silence on the first frame, while the glass needs 0.32 s to frost. On RESUME everything comes back on the press frame at full level while the glass is still lifting.

**Proposed: fade first, then pause, on the menu's own curves.** The UI bus is never part of it.

| Moment | The world (Foley, Mechanism, Relay, Subjective, stingers, screens, the phone) | The room tone (HumBed, AirBed) | When the world's buses pause |
|---|---|---|---|
| Desktop open (ESC 2: glass a = OutCubic(t / 0.32)) | fades out along the same curve, gain (1 - a): -5 dB at 0.06 s, -18 dB at 0.16 s, silent at 0.32 s | 14 dB down and low-passed from open to 1.2 kHz along a (M2 B) | at 0.32 s, when the glass is whole: inaudible, so every sound resumes where it stopped |
| Desktop close (glass lifts a0 (1 - u / 0.32)^2.5, fast first) | unpaused at the close press and raised as the glass lifts, gain 1 - (1 - u / 0.32)^2.5: -3 dB by 0.13 s, full at 0.32 s; the run is live from the press, so it rises fast | back to 0 dB, the low-pass opening on the same curve | (none) |
| Touch sheet (frost 240 ms OutCubic in, 160 ms out) | the same shapes over 0.24 s in, 0.16 s out | the same | at 0.24 s |
| CAMERA MOTION off (Reduce Motion) | 0.12 s each way: still a fade, never a cut | the same | at 0.12 s |
| ESC again mid-open or mid-close | turns from where it stands, as the glass does | the same | only once fully out |
| Settings over the title (no run, nothing to pause) | nothing pauses: the title TV and the room duck 10 dB and low-pass to 2.5 kHz on the same curves | (as left) | never |
| Focus lost, app in the background | unchanged: an instant pause; it is not a menu | | |

How: the director runs the curve on unscaled time from `FrontRooms3DGame.Paused` (in a run) and from the hook's Deal / Gather on the title; one global `Pause` parameter (0-1) drives the buses' levels and the low-pass on HumBed and AirBed (the parked build has it), so every frame of it renders in FMOD NRT for the checks. The menu's Deal starts at +0.04 s, so the menu's first sound and the world's fade overlap instead of queueing.

## 4. The hook (code contract, same shape as HUD B)

- New enum `FrontRoomsMenuSoundCue { Focus, Step, SliderTick, SwitchOn, SwitchOff, Commit, Back, Refused, Tab, PageOpen, PageClose, MenuOpen, MenuClose, BindCaptured, CharmHover, CharmPick, Limit, Reset, Deal, Gather, Question, CharmSwing }` (append only; the last six are 12-11's; Tab, MenuOpen and MenuClose stay and are voiced as Deal and Gather).
- One static event raised by the menus: `public static event Action<FrontRoomsMenuSoundCue, float> SoundCue;` (the float is the slider's value 0-1, Deal's side -1 left / +1 right, else 0), on the menus' own clock at the start of each motion, like `FrontRoomsKeyHud.SoundCue`.
- Raised by: `FrontRoomsDesktopSettingsView` and `FrontRoomsSettingsMenu` (settings line; DISPLAY's APPLY and question included), the touch settings sheet and the bind capture (交互设计), `FrontRoomsLanguageStrip` (settings line). The rate limits of §2 live in the sound line's director (and the events' Cooldown), so the menus raise every event and never count.
- The director plays `UI/Menu*` events (2D, UI bus) and runs §3. Nothing in the menus' behaviour changes; with the sound line's side not landed, the events are raised to nobody.

## 5. Player control (XAG 105)

An AUDIO group in settings (the settings line's rows; the VCAs exist): MASTER, EFFECTS (`VCA SFX`), AMBIENCE (`VCA Ambience`), MUSIC (`VCA Music`), MENU SOUNDS (on / off: the UI bus's menu events only, never HUD B or captions), MONO (a stereo-to-mono downmix). RELAY 9.5's "Warning cue volume" can join it later. Same rows on desktop, iPhone and iPad. **(12-11)** The settings line lists a SOUND tab as optional; where the group goes is theirs. Each volume slider plays one short sample of what it sets 0.2 s after its last step (EFFECTS a door latch, AMBIENCE a second of room tone, MENU SOUNDS the focus tick); VIBRATION STRENGTH and HAPTICS › STRENGTH preview their pulse the same way (theirs and 交互设计's to raise).

## 5b. Haptics on iPhone and Android **(12-11)**

Fired from the same cue in the same frame as its sound (S24: co-designed, never out of sync), scaled by HAPTICS › STRENGTH, switched by HAPTICS › CONTROLS, at most one per 30 ms (the touch layer's limit). iPad has none, so its sound carries every cue. The touch layer owns the patterns (`TOUCH_CONTROLS.md` §7, agreed 10-03): this table is a proposal to 交互设计.

| Cue | Haptic (our `FrontRoomsMobileHaptics` style; Android's constant where one fits) |
|---|---|
| Step, Slider tick, Deal, Limit | selection tick (SEGMENT_TICK); a fast drag no denser than its sound's ticks |
| Switch on / off | light 0.5 |
| Commit, Question | light 0.6 / 0.4 (CONFIRM for Commit) |
| Back, Gather | soft 0.4 |
| Refused | rigid 0.5 twice, 80 ms apart (REJECT) |
| Reset | selection twice, 40 ms apart |
| Focus, Page open / close, the frost | none |

A pad gives no rumble in the menus (CONTROLLER VIBRATION is for the world's moments), apart from VIBRATION STRENGTH's own preview.

## 6. Decisions for Red

**Decided 2026-11-03, Red in 声音设计: "全部按推荐" = M1 B (download office-hardware CC0 takes), M2 B (the building stays under the pause), M3 B (the AUDIO group).** Then "先暂停这条线" (11-03 17:1x).

**M1 · Where the sounds come from.**
- A · Only what the library has now (CC0, already in the repo): a CRT set's power relay (637870), a latch tick (757195), the keyring (616835), cloth (611276). Works at once. The menu then sounds like small metal switches and clicks: clean, but no paper, no folder, no keyboard, so tabs and pages use cloth swishes. Cost: about half a day.
- B · **(recommended, chosen)** Download about 8 to 10 CC0 recordings of real office hardware from Freesound (a rocker switch, a rotary selector, an old desk keyboard, a push button, a manila folder, paper sheets, a desk drawer), outside the repo, credited in AUDIO_LICENSES. The menu then sounds like the paper menu it looks like. Nothing is played on speakers (rule 24); Red can audition them on the listening page. Cost: about one day. **(12-11)** Eight HQ previews are parked; the originals need Red's Freesound login in the browser pane. The deal and the gather want index cards: the parked paper takes are cut for them first, and a card riffle joins the list only if they fall short (any new download is Red's OK).

**M2 · The pause.** A · keep today's dead silence. B · **(recommended, chosen)** the building stays faintly under the pause (§3), as EXAMINE already does. C · a quiet pause bed of its own.

**M3 · Player volume controls.** A · none (today). B · **(recommended, chosen)** the AUDIO group of §5, built by the settings line with the sound line's buses.

**Open 12-11 · R1, resume the build?** The line is paused by Red's 11-03 word; everything above is ready to build. Yes resumes §7; no keeps today's cut.

## 7. Order of work once Red resumes it

1. Sound line: merge the parked menu work onto main (code .31: the phone's events are new since the park), the `UI/Menu*` events and takes incl. the five of 12-11, the director's listener with the rate limits, the transition of §3 (M2). Lands inert (no menu raises yet). Gate: Roslyn mac + iOS, dry run; renders by FMOD NRT, never speakers.
2. Settings line and 交互设计: raise `SoundCue` at the points of §2 (desktop sheet incl. DISPLAY, touch sheet, bind capture, language strip); the AUDIO group (M3); §5b's haptics to 交互设计.
3. Combined test (rule 25), silent: a capture walk through every row with keys, pad, mouse and touch; each cue once per action; rate limits hold on a held key, a fast slider drag and Q / E hammered; the world fades out in 0.32 s (touch 0.24 s, Reduce Motion 0.12 s) and is back by 0.32 s after RESUME; the room tone 14 dB down under the sheet; nothing plays under the frame meter.
