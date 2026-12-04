# Phone sound · 10 · Research and design (声音设计, 2026-12-03)

*Line `sound` (声音设计), account E, session local_526c4166, a sub-chat of 系统设计. One file for the phone's sounds, updated in place: the research (§2–§3), the decisions and why (§4), what the game posts and plays (§5), the measured levels (§6), open points (§7), sources (§8).*

Red, 2026-12-03, in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行"; then, on resuming this line: "选项 1：两条都恢复，只做手机这部分。" Scope: the phone's sounds only (brief `Documentation/Takeover_2026-10-18/briefs/sound.md`, 2026-12-03 21:24). Menu sounds, body-door sounds and the pool stay paused.

Design inputs: 系统设计's spec `system_design/player_phone.md` §9 (A70); 交互设计's `research/interaction/phone/CONTRACT.md` §3 (16de381d); 叙事设计's `research/narrative/97_player_phone.md` §1, §5 (1190eab3: HALVERSON VISITOR, a cordless handset on the building's base stations, NiCd, tilt switch, drop-in cradle, CLASS 2 wall transformer 120 V 60 Hz); 教程设计's `research/tutorial/40_phone_teaching.md` (cb333d04).

## 1. The constraint: what the Relay hears and what the player hears

| Moment | Relay (A70, 关卡设计 posts it) | What the player must take from the sound |
|---|---|---|
| Dock click | 3 m, +1 Attention, once | a hard click that obviously carries across a small room |
| Charger hum | 3 m, 0, while docked | a steady, close, mains hum that is clearly *there* the whole time |
| Low-battery beep | 6 m, +1 ("as easing a door"), once | the loudest of the three: a device tone that rings in the room |
| Raise, lower, keys, reading, unplug | silent | close, soft, under the player's own steps: "only I hear this" |

The charger card (97 §5) teaches the rule in words: "the cradle's click and the charger's hum carry about 10 ft (3 m), the low-battery tone about 20 ft (6 m). Nothing else on the VISITOR carries." The sounds have to say the same thing without the card. No phone sound varies with the Relay's distance or state (rule 11, A70).

## 2. The period device, 1988–92

- **Low-battery warnings were single short beeps, repeated minutes or seconds apart.** GE handset sound-signal tables list the low-battery warning as one beep every 7 s or every 14 s; consumer handsets chirped every 15 or 30 s; NEC business handsets beep every 3 s on a call. The VISITOR warns once per crossing (40 §2.7 compresses the repeats into one beep plus the `LOW BATTERY` label that stays). The beep is a piezo element's tone: a small disc driven by a square wave.
- **Piezo pitch.** A handset's controller of the period ran from a 32.768 kHz watch crystal; a divider chain gives 4096 Hz (÷8) or 2048 Hz (÷16), and a patent of the period drives a piezo buzzer straight from such a divider. 1–2 kHz reads "tinny, horn-like", 4–8 kHz sits in the speech sibilants. The game already owns 3.1 kHz (the exit alarm's piezo horn, `Mechanism/Alarm/DoorHorn`) and the lock-on chime (the only chime, RELAY 9.4). So the phone takes **2048 Hz**: an octave and a half below the horn, and a square drive's odd partials, never a bell.
- **Keys.** Handset keypads were silicone rubber domes with carbon pills: the click is the rubber web snapping (a 40–60 % snap ratio gives the feel), a soft mechanical "thup", not a tone. Many handsets also beeped on each key; the VISITOR does not, because its only tone is the warning (40: "The phone's only beep is the warning").
- **The drop-in cradle.** Cordless bases charge through spring contacts that press pads on the handset as it seats in a moulded pocket. Dropping a handset in is a plastic-on-plastic seat (ABS into a pocket) and the springs' small metallic give; lifting it out is a slide with the springs letting go. Dropping is the loud half; lifting is quiet.
- **The wall transformer.** A CLASS 2 plug-in transformer on 60 Hz mains hums at 120 Hz (magnetostriction: the core changes length twice per cycle). A charger that rectifies only one half-wave puts DC through the winding, magnetises the core asymmetrically and adds a 60 Hz component; loose laminations add a buzz higher up. That 60 Hz growl over the 120 Hz family is what separates a charger from the building's fluorescent ballasts, which hum at 120 Hz alone.
- **Rapid then trickle.** Motorola's desktop rapid chargers of the period lit red while fast and green at the switch to trickle (40 §2.7, T84; Motorola CP/GP manuals). No period charger was found to beep at the switch, so ours is silent at 75 % (40); the hum stays the same for the whole dock.

## 3. How games teach a sound a monster hears

- **Thief (1998).** The audio lead: "we had to make it clear that what you were hearing was hearable by other people"; guards' steps follow the same surface rules as the player's. Loud floors sound loud. The lesson: the player's own sounds are the teacher, so what carries must sound like it carries.
- **Alien: Isolation (2014).** The motion tracker's soft beeps are heard by the alien at close range; players learn it by being found in lockers. A beep that sounds small but carries feels unfair. Ours does the reverse: the three noises sound projected, the rest sound small.
- **Amnesia: The Bunker (2023).** The dynamo flashlight's pull-cord crank is loud and draws the beast; the loudness itself is the rule. Our click and beep are short and hard in the same way.
- **Phasmophobia.** A ghost senses electronics held during a hunt; players learn it from wikis, not from the game. FrontRooms prints the rule on the charger card and makes the sounds agree with it.

So: **loudness and hardness map to reach.** The three noises have hard onsets, mid-band energy and a little room on them; the cosmetic ones are soft, short, dull and dry, under the player's own steps.

## 4. Decisions and why

| # | Decision | Why |
|---|---|---|
| P1 | **The beep:** one 0.22 s piezo tone at 2048 Hz (square drive through the element's resonance: odd partials, a weak 2nd), on in 2 ms, off in 6 ms with a faint ring; the weak pack sags 1.5 dB across it. The phone's only tone. Played at the hand. | Period form (§2); one meaning per cue (40); distinct from the 3.1 kHz exit horn and the lock-on chime. |
| P2 | **The dock:** the plug's blades into the receptacle and the plug body seating (t 0), the cradle set on the carpet (0.2 s), the handset dropped in: a hard ABS seat with the two spring contacts' give (0.42 s). The seat is the loud part. | The card's "cradle's click"; dropping is loud, lifting is not (§2). |
| P3 | **The hum:** a 60 Hz-locked transformer buzz (120 Hz family + the half-wave's 60 Hz growl + a lamination rattle at 120 Hz), looped on whole mains cycles, rising over 0.35 s as the handset seats; the same level until unplugged; no change at 75 %. | Period physics (§2). Every partial is a multiple of 60 Hz, so it never beats against the room's 120 Hz hum: the room tone's beating is the danger cue (Tension, W1), and a charger must never fake it. Doppler stays off for the same reason. |
| P4 | **Raise:** a cloth draw and the grip, then the tilt switch's tiny ball tick as the screen wakes (about 0.25 s, the contract's ReadableLift). **Lower:** a quicker cloth stow and the tick. | 97 §1.5: a tilt switch turns the VISITOR on when it is held up. |
| P5 | **Keys** (a screen change): a rubber-dome key, soft and mechanical; never a beep. | §2; one meaning per cue. |
| P6 | **Reading:** opening a document is the READ key's firmer press and the hand settling to read; closing is a lighter key. No paper sound: it is an LCD. | The contract calls it "page"; the device has no page. |
| P7 | **Unplug:** the handset lifted out (the springs let go), then the plug drawn out. Soft. At the outlet when taken by USE; beside the player when they walk away with it. | Lifting is quiet (§2); A70 makes it silent to the Relay. |
| P8 | **Buses:** the handset's sounds on a new `Phone` bus (under SFX); the cradle's and charger's on `Mechanism`. The reading pause takes the EXAMINE close-up's mix (Foley, Mechanism, Music, Subjective held; the Relay bus -6 dB; the room tone -10 dB); the Phone bus stays live, so the keys and reading sounds still play. | A67: a document full-screen pauses the world "as a memo close-up on the wall does". The charger is part of the world, so a wall close-up while docked holds its hum with the room. |
| P9 | **Captions** (settings line's rows): `[CRADLE CLICKS]` at the dock, `[CHARGER HUMS]` with it, `[LOW-BATTERY TONE]` at the beep. The cosmetic sounds get none. | The card's own nouns (click, hum, tone); the three matter to play. |
| P10 | **No download.** Every phone sound is synthesized from the physics above, with contacts cut from the library's CC0 takes. | Rule 7; nothing new to ask Red. |

## 5. Events (交互设计's static events; game code only posts them)

| `FrontRoomsPhone` event | FMOD event | Where | Bus | Relay (关卡设计) | Caption |
|---|---|---|---|---|---|
| `RaiseStarted` | `Phone/Raise` | the hand (2D) | Phone | silent | — |
| `Lowered` | `Phone/Lower` | the hand (2D); not at a catch or run end | Phone | silent | — |
| `ScreenChanged(FrontRoomsPhonePage)` | `Phone/Key` | the hand (2D) | Phone | silent | — |
| `ReaderChanged(true / false)` | `Phone/ReadOpen` / `Phone/ReadClose` | the hand (2D) | Phone | silent | — |
| `LowWarning` | `Phone/LowBattery` | the hand (2D) | Phone | 6 m, +1 | `[LOW-BATTERY TONE]` |
| `DockedAt(point, normal)` | `Phone/Dock`, then `Phone/ChargerHum` (loop) from 0.4 s, when the handset seats | the outlet (3D, out to 10 m / 6 m) | Mechanism | click 3 m, +1; hum 3 m, 0 | `[CRADLE CLICKS]`; `[CHARGER HUMS]` every 2.5 s while the ears are within 4 m |
| `Undocked(walkedAway)` | `Phone/Unplug`; the hum stops 0.2 s in, with the plug's draw | the outlet, or 0.5 m under the ears when walked away | Mechanism | silent | — |
| `SegmentLost`, `Died`, `ChargeFull` | none | | | | |
| `FrontRooms3DGame.ReaderHolding(true / false)` (关卡设计) | none: the EXAMINE mix while it holds (Foley, Mechanism, Music, Subjective held; the Relay -6 dB; the room -10 dB) | | Phone stays live | | |

The binding is `Assets/Scripts/Audio/FrontRoomsPhoneSound.cs` (this line's), added by the director beside itself; nothing in it reads the Relay. The phone also fires its events when a run ends or the player is caught (it comes down and out of the cradle then): the sounds wait for the frame's end and play only while the run is on and nobody was caught. An unplug and a raise in the same press are one handling: the unplug plays, the raise does not. A key sounds only while the phone is up; a reader shut by the lower is the lower's sound. The reading pause is the director's own: it follows 关卡设计's `FrontRooms3DGame.ReaderHolding`, the world's hold itself (timeScale 0, the doors, the Relay; let go under a pause and taken again on resume), and takes the EXAMINE close-up's mix with the Phone bus live (code 2026-12-03.30, in main now: it acts as soon as the reader can open).

Landed on 2026-12-03: the FMOD events, the `Phone` bus and the 23 takes (`AudioSource/FMOD_Library/Phone/`) at 22:16 (code .29, 95 events); the reading pause on `ReaderHolding` at 22:24 (code .30); the binding at 23:2x (code .31), after 交互设计's core (23:05). The phone's events fire only while a run has the phone, which starts once 关卡设计's binding sets `FrontRoomsPhone.Enabled`; until then nothing here sounds.

## 6. Levels (FMOD NRT renders, `fmod_check.py render-one phone`)

Ears at the player, the outlet 1.5 m away at floor level (`PHONE_OUTLET`), the handset at the hand. L50 = the loudest 50 ms RMS after a 100 Hz high-pass; LA100 = the loudest 100 ms, A-weighted (dB FS). Event volumes are `PHONE_DB` in `Tools/audio/fmod_frontrooms.py`.

| Sound | Where | L50 | LA100 | Against |
|---|---|---|---|---|
| The player's step (reference) | the feet | -34.7 | -44.4 | |
| `Door/EaseClick` (A70: the beep is "as easing a door") | 1 m | -26.0 | -28.4 | |
| `Phone/LowBattery` | the hand | -29.8 | -28.7 | -3.8 / -0.4 dB re the ease click at 1 m: as loud as easing a door to the A-weighted ear |
| `Phone/Dock`, the seat | the outlet | -35.1 | -37.8 | -5.8 / -6.4 dB re an ease click at the same point: half the beep's reach, as A70 has it |
| `Phone/Dock`, plug and cradle | the outlet | -44.4 | -48.6 | under the seat by 9-11 dB |
| `Phone/Unplug` | the outlet | -43.3 | -46.1 | soft: under a step |
| `Phone/Raise`, `Lower`, `Key`, `ReadOpen`, `ReadClose` | the hand | -46.1 to -42.4 | -48.0 to -45.6 | 7.6-11.3 dB under a step (L50), 1.3-3.7 dB (A): "only I hear this" |

`Phone/ChargerHum` against the room tone (-47.3 dB A-weighted RMS), 4 s at each distance:

| Distance | 1.5 m | 2 m | 3 m | 4 m |
|---|---|---|---|---|
| A-weighted RMS re the room | +4.8 | +1.3 | -2.2 | -4.7 |
| 2 kHz octave (the laminations' buzz) re the room | +10.9 | +7.4 | +3.9 | +1.4 |

So the hum is plainly over the room within 2 m, at the room's own level near 3 m (the card's 10 ft), and its buzz still stands out of the room's upper band to about 4 m, where its caption stops. Its partials are all multiples of 60 Hz (the room's mains at 60.01 Hz, 240 whole cycles a loop): no beating against the 120 Hz room hum, which stays the danger cue's alone.

## 7. Open points

- **Bound** (code .31) to 交互设计's core, `Assets/Scripts/Input/Phone/FrontRoomsPhone.cs` (CONTRACT 13ed7126 §3: the event names are final): `RaiseStarted`, `Lowered`, `ScreenChanged(FrontRoomsPhonePage)`, `ReaderChanged(bool)`, `LowWarning`, `DockedAt(Vector3, Vector3)`, `Undocked(bool)` and its `Active`, `Raised`, `ReaderOpen`, `Docked`; its row and section are in `AUDIO_CONTRACT.md`. 交互设计: a raise on a docked phone fires `Undocked(false)` and then `RaiseStarted` in the same frame (the unplug plays, the raise does not); `Lowered` also fires at the catch and the run's end (no sound then). Not yet run in Unity: the combined test (rule 25) covers it.
- 关卡设计 posts the A70 noises into Attention; the player-side levels here follow the same three distances.
- Whether sounding screens' pictures hold under the phone's reading pause is 游戏视觉's (C26 world hold); until they say so, the screens' sound is not held by the phone's reader (it is by a wall close-up).

## 8. Sources

- Cordless low-battery signals: Techwalla, "Low battery symptoms on cordless phones", https://techwalla.com/articles/low-battery-symptoms-on-cordless-phones ; GE handset sound signals, https://www.manualslib.com/manual/734862/Ge-27956.html?page=44 and https://www.manualslib.com/manual/57421/Ge-16.html?page=43 ; Uniden low-battery indicator, https://www.manualslib.com/manual/334471/Uniden-Xc645.html?page=25 ; NEC Dterm, https://www.manualslib.com/manual/1015674/Nec-Dterm.html?page=37
- Period devices' warnings (Psion Organiser II, Nokia 121, a Motorola radio): 教程设计's 40 §2.7, T79–T81.
- Transformer hum: HyperPhysics, magnetostriction, https://hyperphysics.gsu.edu/hbase/Solids/magstrict.html ; "Audible Noise: Whine, Hum & Buzz" (DC bias and 60 Hz), https://applied-ee.github.io/ee-notebook/docs/fundamentals/magnetics-in-practice/audible-noise
- Rapid chargers' lamps: Motorola CP140 desktop rapid charger, https://manualslib.com/manual/741256/Motorola-Cp140.html?page=12 ; Motorola CP200 desktop chargers, https://www.manualslib.com/manual/106964/Motorola-Cp200.html?page=20
- Charging contacts in cradles: US6356053B1, https://patents.google.com/patent/US6356053 ; US7316592B2, https://patents.google.com/patent/US7316592
- Piezo tones: Same Sky, "Buzzer basics", https://th.element14.com/site/binaries/content/assets/common/storefront-pdfs/same-sky/buzzer-basics-tecnologies-tones-and-drive-circuits.pdf ; US4396909 (a divider chain drives a piezo buzzer), https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/4396909 ; GlobalSpec, audio transducers and buzzers, https://www.globalspec.com/learnmore/video_imaging_equipment/meters_readouts_indicators/audio_transducers_buzzers
- Keypads: Wikipedia, "Silicone rubber keypad", https://en.wikipedia.org/wiki/Silicone_rubber_keypad ; Epec, conductive and non-conductive rubber keypads, https://www.epectec.com/articles/conductive-and-non-conductive-rubber-keypad-comparison.html
- Thief: PC Gamer, "In 1998, Thief: The Dark Project defined the stealth game", https://pcgamer.com/20-years-ago-thief-the-dark-project-defined-the-stealth-game ; Shacknews, "Thief dev answers your questions on sound, stealth, and more", https://www.shacknews.com/article/79782/thief-dev-answers-community-questions
- Alien: Isolation: Kotaku, "Tips for playing Alien: Isolation", https://kotaku.com/tips-for-playing-alien-isolation-1643391269 ; PC Gamer hands-on, https://www.pcgamer.com/alien-isolation-hands-on/2
- Amnesia: The Bunker: God is a Geek review, https://www.godisageek.com/reviews/amnesia-the-bunker-review ; GamesRadar, https://www.gamesradar.com/amnesia-the-bunker-generator
- Phasmophobia: Phasmophobia Wiki, "Hunt", https://phasmophobia.fandom.com/wiki/Hunt
