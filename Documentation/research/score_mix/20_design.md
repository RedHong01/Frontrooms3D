# Score and mix · 20 · Design for FrontRooms (a proposal for Red)

声音设计's research sub-chat, 2026-12-19. Research only: nothing here is built, and Red decides each item. Evidence is in `10_research.md` (cited as §) and sources in `SOURCES.md` (cited as [ID]). Red asked in 声音设计's chat on 2026-12-19 at 20:2x: 「同时开启一个子对话去research3A级别的游戏/电影级的配乐的混音设计」.

## 0. The idea in one line

**The building is the score, and the Relay always has the floor.**
- FrontRooms keeps one musical voice, the office's own hum. That voice uses only the partials the hum already has.
- The voice follows only what the player can already hear or see.
- Everything else makes room when the Relay sounds.
- The mix is loud enough for each device's speakers, and the scares keep their headroom.

## 1. Already decided, and kept (not asked again)

- **No cue says "near" through walls.** The Relay is heard by its own 3D sounds along its path (C10, RULES 11) [FR1]. The 2D stingers stay removed.
- **The lock-on chime is the game's only tonal chime.** There is no siren and no bell.
- **B3** (Red 2026-12-19 09:00, 「全部按推荐」) [FR5]: a chase starts with the Relay's body sound and the chase bed. There are no fake stings. Nothing plays for losing it; the bed fades out over 3 s.
- **C30** (Red 10-22, 「C30 选 1」) [FR1]: Tension follows the warning stage. The path decides the stage, as it does for the lamps, and the HumBed's beating rises with it.
- **menu_sound M2 B** (11-03) [FR4]: the building stays faintly under the pause.
- **menu_sound M3 B** (11-03) [FR4]: the AUDIO group (MASTER, EFFECTS, AMBIENCE, MUSIC, MENU SOUNDS, MONO).
- **Captions** for every sound that matters.
- **Three-platform parity**: the same systems and rows on desktop, iPhone and iPad. Only defaults may differ.
- **Artlist audio never enters the game.** Its licence does not cover games [FR14]. Music is original (Red's own, or built from our own CC0 library) or CC0.

## 2. Decisions

Each decision gives the background, the options as the player would hear them, the cost and a recommendation. "The sound line" is 声音设计 (`sound`), which builds what Red picks. Costs are its working days unless another line is named.

### D1 · How loud the game is, per platform

**Background.**
- Today the sound films measure −29.6 to −31.3 LUFS integrated [FR9]. The loudest moments reach about −17 LUFS short-term, and the room sits near −43 to −35 [FR10]. A true peak of −0.5 dBTP already passes the −1 dB limiter, because the limiter reads sample peaks [FR10].
- Sony's recommendation for games (ASWG-R001) is −24 LUFS ±2 at home and −18 LUFS ±2 on portables, at most −1 dBTP, measured over at least 30 minutes of representative play. It recommends an LRA of at most 20 LU [LD9-LD12]. An ITU report records the same −24 / −18 as game practice [LD54]. The IESD gives −24 for consoles and −16 for mobile [LD14].
- Players set their volume against what they heard last: YouTube and music sit at −14 to −16 [LD21-LD24]. A game 15 LU quieter makes them turn up, and then the hits arrive at the speaker's limit.
- On a phone in a noisy room the quiet half is gone. The phone band loses 9-16 LU of the steps and the room [FR10], and phones barely play below 300-800 Hz [LD28-LD31].
- The films for the course and trailers meet a different rule. YouTube turns loud videos down and never turns quiet ones up [LD23], and on phones its Stable volume squeezes them [LD25].

**Options, as the player hears them.**
- **A · Keep today's level (about −30 LUFS).**
  - With headphones in a quiet room it is very cinematic: a long hush, then hits at full force.
  - On a laptop at a normal volume the carpet, the hum and the far steps are near the floor of hearing. The player turns the volume up, and then a chase start or the Relay at the door comes very hard.
  - On an iPhone speaker outside a quiet room the player hears little but the hits.
  - Course and trailer films sound much quieter than any other video around them.
- **B · Targets per platform (recommended).**
  - Desktop (Mac, Windows; headphones and speakers): −24 LUFS ±2 over a 30-minute session. iPhone and iPad: −18 LUFS ±2, through the SPEAKERS range of D2, their default. True peak at most −1 dBTP everywhere. LRA up to 20 LU on desktop; about 10-12 LU on SPEAKERS, our own number following [LD15] and [LD19].
  - The quiet comes up more than the loud: roughly +5 to +7 dB for the body of the mix on desktop (the player's Foley, the steps at middle distance, the hum in a warning). The biggest hits stay where they are, held at −1 dBTP.
  - The room tone sits under the loudness gate, so lifting it narrows the range rather than raising the number. It comes up with SPEAKERS [LD3, 10 §3.1].
  - The room between peak and average narrows from about 30 dB today to at most 23 dB on desktop and 17 dB on SPEAKERS, the most those targets allow [LD47].
  - The anchor, as dialogue is for Netflix [LD19]: the player's own walk on carpet and the room tone sit at fixed levels, and everything else is set against them.
  - The session measurement sets the final gains, not this estimate.
  - Heard as: the building is there at a normal volume, the Relay's hits still jump out but no longer blast, and on an iPhone the room and the far steps survive a fan or a bus.
  - Films get their own master: −16 LUFS integrated and at most −1 dBTP (−2 dBTP below 192 kbps AAC), made from the film's audio after capture (a two-pass `loudnorm`). The game mix is never changed for a film [LD16, LD18, LD22].
- **C · One loud target everywhere (−16 LUFS).**
  - Everything is louder and flatter, like a phone game or an online video.
  - On headphones at a desk it is tiring, and the scares lose the room above the quiet that makes them land [FM4, FM18].

**Cost.** B: about 1.5 days for the sound line:
- gain staging in the SPEC;
- a true-peak-safe master (limiter ceiling near −1.5 dB, checked at 4×);
- the loudness step in `fmod_check.py` (§3).

The session itself is measured on one silent 30-minute capture at the next combined test, so no extra test round is needed. The film master is one step in the film pipeline (`fr test --audio-film`), for 游戏视觉 and 周志 · 课程交付 to adopt. A costs nothing. C costs about the same as B.

**Recommendation: B.** It is the published practice for games (Sony, IESD). It fixes the true-peak overs. It keeps the horror's wide range where the listening allows it.

### D2 · A RANGE row for the player's speakers

**Background.**
- Phone and laptop speakers cannot carry a wide range, and noisy places mask the quiet half [LD15, LD28-LD31].
- AAA games let the player choose. Bad Company 2 offers Headphones, Small Speakers (reduced range, so small speakers do not distort), Hi-Fi, Home Cinema and War Tapes [AC1]. Battlefield 6 adds a Night mode [AC2, SEEN]. Returnal's Dynamic Range option recommends a mode from the device, the listening loudness and the background noise [GS41]. Call of Duty offers Home Theater, Studio Reference and Midnight, and later TV Speaker, Headphones and Night [AC16, SEEN]. One Wwise team switched its HDR threshold by speaker type [MX4].
- Rob Bridgett argues for compression that follows the output route and the room's noise, moving −24 → −18 → −16 LUFS and narrowing the range. Mix at the "idealised middle" (headphones, quiet room, −24), then tune the other states [LD39].
- Three-platform parity means one row on all three devices; only the default may differ.
- Android's own media range control does not reach game audio through FMOD [LD51], so the game has to do this itself.

**Options.**
- **A · No row.** FULL on desktop and SPEAKERS on iPhone and iPad, fixed. A phone player with good headphones gets the squeezed mix; a laptop player gets the wide one on small speakers.
- **B · A RANGE row: FULL / SPEAKERS, defaulting by device (recommended).**
  - FULL keeps the deep quiet and the big hits for headphones and good speakers.
  - SPEAKERS lifts the room, your steps and the far steps, cuts the bass the speaker cannot play, holds the hits closer to the rest and makes the hum's danger beat audible above 400 Hz (see D6). A laptop or phone at an ordinary volume then still tells you everything.
- **C · B plus NIGHT, and RANGE follows the output.**
  - NIGHT is very narrow, for playing quietly late.
  - Following the output: headphones in switches to FULL, headphones out back to SPEAKERS. FMOD reports the output device's name and device changes [FR12]; it must be tested on Mac, iPhone and iPad.

**Cost.**
- B: one snapshot (master compressor, low cut, bus offsets) and a `FrontRoomsAudioMix.Range` call, about 0.5 day. The settings line adds the row; its two labels are words for 叙事设计 and rows for localization.
- C: one more snapshot and the device-following code, plus about 1 day and a check on each device.

**Recommendation: B**, with C's device-following later if players ask.

### D3 · The snapshot set (the game's mix states)

**Background.**
- Today the mix states are code: the pause, EXAMINE and the phone's reader pause buses and set two volumes; the screens duck by a number [FR3].
- FMOD snapshots are the tool made for this [MX12]:
  - overriding or blending;
  - priority by order;
  - fades through AHDSR on intensity;
  - started from code or from inside an event.
- Snapshots render in the NRT checks, so what we measure is what the game does. AAA horror mixes by state: The Last of Us adjusts the mix by game state [MX17], and Thom builds "sonic refuges" where the level drops [FM4].
- FMOD games have shipped this way for years. Heavenly Sword let the highest-priority snapshot win (pause over special move over default), and LittleBigPlanet used a master snapshot with children [MX31]. The order here follows that: PAUSE over TITLE MENU over EXAMINE over HIDE and CHASE over WARNED over RANGE.
- The same survey warns that players should not hear sounds being turned down, so every move below is a fade.
- The set, as proposed:

| Snapshot | When | What changes | Type |
|---|---|---|---|
| PAUSE | Esc, the touch sheet | M2 B as decided: the world fades along the glass curve, the room −14 dB and low-passed to 1.2 kHz; UI untouched. Buses pause in code once silent. | overriding, top |
| TITLE MENU | settings over the title | M2 B: the TV and the room −10 dB, low-passed to 2.5 kHz | overriding |
| EXAMINE | a reading close-up, the phone's reader | today's numbers: the Relay −6 dB, the room −10 dB; pausing stays in code | overriding |
| CHASE | while it chases | the room −4 dB, the TV −12 dB (today's duck), your Foley −2 dB, reverb sends −3 dB: its steps and body lead. In with the body sound, out with the bed's 3 s | blending |
| HIDE | inside a closet or under a desk | the office (Mechanism, room) −4 dB and low-passed near 2 kHz, the steel leaf; your breath and heart +2 dB. The Relay keeps exactly the muffle its own rules give: you must hear it come and go | blending |
| WARNED | a warning felt | today's screen duck −6 dB, as a snapshot | blending |
| SEEN (option C) | the lock-on chime | the room's air −8 dB for 1.2 s from the chime's end, then back on its own timer | blending, on `Relay/LockOn` |
| RANGE SPEAKERS / NIGHT | D2 | the master's range | overriding, bottom |

The catch stays code (stop everything, then the tinnitus), because a snapshot cannot bring back a sound sent to −∞ [MX12].

**Options.**
- **A · Keep the code mixes, and build M2 B's fade in code.** Nothing new is heard except the pause fading as decided. A chase and hiding sound as today.
- **B · Snapshots for the set above, without SEEN.**
  - A chase sounds focused: as the body sound hits, the room and the TV step back and your own steps soften, so its steps lead.
  - In a closet the office goes muffled and close and your breath comes forward, while its steps stay as clear as the closet allows.
  - Every move is a smooth fade.
- **C · B plus SEEN (recommended).**
  - After the chime the office air drops away for about a second, the building holding its breath, and the body sound lands into that hole.
  - It starts only from the chime and comes back on a fixed timer whether or not a chase follows, so it never says more than the chime did.

**Cost.**
- B: about 2 days. `fmod_builder.js` learns to make snapshots from a SPEC list; the director moves its ducks to snapshot instances; renders.
- C: plus 0.5 day.

**Recommendation: C.** Quiet before loud is the oldest rule in horror sound [FM18, FM1, FM6]. This one follows a signal the player already has, so it adds dread without adding information.

### D4 · How the rest makes room for the Relay

**Background.**
- HDR mixing makes loudness the priority: the loudest sound raises a window and quieter sounds are pushed down or culled [MX6, MX2, MX3].
- Naughty Dog rejected HDR for The Last of Us, because quiet sounds made easier to hear are less frightening. It drove the range from game state instead [MX16].
- Returnal gives unseen enemies the highest priority [GS40, GS41]. Overwatch found that with HDR "the loudest sound wins" and built an importance system that lifts the greatest threat and dims the rest [GS69]. Rocket League's HDR mix drew complaints [MX10].
- The Relay is rarely the loudest sound in FrontRooms (far steps sit 10-20 dB under a slam), but it is always the most important one.

**Options.**
- **A · State ducks only (D3's CHASE).** The room makes way in a chase. Otherwise a far step competes with the hum and the TV on its own.
- **B · A, plus a duck keyed to the Relay (recommended).**
  - Whenever its steps, hum or body sound are clearly heard, the hum, the air, the TV and any music dip 2-6 dB for that moment and come back as it goes quiet.
  - Built as a Sidechain on the Relay bus and Sidechain modulators on AMB, Screen and Music, lower-only, attack 20-50 ms, release 0.4-0.8 s, at most −6 dB [MX14, MX15].
  - Its threshold sits about 6 dB over the room tone, so faint, far steps move nothing: the dip can never come before you could hear the Relay. It is never a "near" cue.
  - The duck never touches the player's own Foley, because your own sounds tell you how much noise you make [FR13]. Only the CHASE state (D3) trims it 2 dB.
- **C · An HDR window over the whole mix.** Custom code; FMOD has none. The loudest sound always wins and quiet details vanish whenever something loud plays. Loud then means important, which is wrong for a horror game whose scariest things are quiet [MX16].

**Cost.** B: about 0.5-1 day: two effects in the builder, plus renders showing that no dip happens below the threshold. C: several days, and it fights FMOD.

**Recommendation: B.**

### D5 · The title: silence, a building theme or a tune

**Background.**
- The title is the corridor stream: the double doors open on a 92 BPM grid (one room is 4 bars, 10.43 s), the room hums, and the TV's WTCZ loop (a 120 BPM jingle) is heard as the camera passes [FR6, FR7].
- `Music/Title` has 92 BPM markers and nothing in it [FR2].
- Red was not satisfied with the October motif sketches (A, B). The Logic candidates M1-M3 were never picked, and M1 and M2 use bell sounds, which the only-chime rule now forbids [FR6].
- Precedents:
  - scores built from the setting's own sounds: No Country's tones tuned to a fridge's 60 Hz [FM16]; Dunkirk's watch turned into the pulse [FM12]; Chernobyl's power plant used as an instrument [FM19]; The Bunker's generator tone [GS25]; RE7's musique concrète [GS36];
  - Alien: Isolation's menu reused the film's "space whale" tone [GS4];
  - in a quiet work any musical gesture calls attention to itself [FM11].

**Options.**
- **A · Deliberate silence.** The title is the office itself: the hum, the air, the doors opening on their beat and the TV's jingle as you pass. No score anywhere; the first music you hear is inside the world. Cost: none.
- **B · A building theme (recommended).**
  - The hum opens into a slow chord of its own partials: exact multiples of 60 Hz, nothing off the grid, nothing above about 1.4 kHz (under the chime's band).
  - It changes on the room boundaries, so the doors land on its bar lines. It never resolves.
  - There are no bells, no drums and no melody. The TV's jingle stays the only tune, and the theme dips under it as you pass.
  - Its last two or three seconds can end the trailers and the course film as FrontRooms' sound logo.
  - Built from our own CC0 hum recording and library, so nothing is downloaded. Laid out as editable stems in a Logic project, so Red can change it.
- **C · A composed theme with a melody**, M1-M3 reworked without bells or written new.
  - A tune people remember from the title and the trailers.
  - But it plays at 92 BPM against the TV's 120 BPM jingle, so the TV goes quiet on the title. And the game has no tune after it, so the title promises a kind of game the play does not keep.

**Cost.** A: none. B: about 1 day for the sound line, plus Red's time if Red edits the stems. C: Red's composing time, plus about 1 day to place it.

**Recommendation: B.**

### D6 · Music in play: deliberate silence, a building score, or an adaptive score

**Background.**
- Play has no score today, but five things already act like one [FR1, FR2]:
  - the hum's danger beat rising with the stage (C30);
  - the chase bed;
  - the heartbeat;
  - the catch's cut to silence;
  - the stairwell's rest.
- The horror scores that work are sparse and live inside the world:
  - RE7 keeps music at a level that only conveys atmosphere [GS39];
  - Alien: Isolation has "quite a lot of silence" and refused to tie music to the alien's distance [GS7, GS5];
  - The Last of Us used music judiciously, after No Country [GS30];
  - No Country itself has about 16 minutes and none in the tension [FM16];
  - A Quiet Place took away the "security blanket of music" [FM6].
- Music that follows the monster becomes a radar the player reads: Amnesia [GS24], Dead Space [GS13], early Resident Evil [GS37], Left 4 Dead and Dead by Daylight (10 §5.3).
- Frictional's lesson is that players learn and exploit explicit systems, and that less is often more [GS23].
- A constant sound goes inert over a long game [GS47].
- Relative silence inside tension works, and dead silence often pulls players out; drones and room tone keep them in [GS79, GS80].
- Once a score carries game information it becomes part of the interface, "transdiegetic" (SEEN) [GS86]. Left 4 Dead made exactly that choice and told players to keep the music up [GS61].
- One measured fact: the danger beat is a 118.5 Hz copy against the 120 Hz hum [FR11]. On a phone, which barely plays 120 Hz, the slow beat is gone; only faster warbles of the upper partials remain [FR10, LD28-LD31].

**Options.**
- **A · Deliberate silence (today).**
  - You hear the office, your body and the Relay.
  - The only musical things are the hum starting to beat as the stage rises (by path, like the lamps), the bed in a chase and your heart. The quiet carries the dread. Cost: none.
- **B · The building score (recommended).** The same moments, composed as one piece out of the building:
  - As the stage rises, the hum gains a second and third layer of its own partials, and the danger beat is doubled at the 5th partial (600 vs 598.5 Hz) so a phone plays it too. These layers follow the stage by path only, as C30 does now.
  - In some rooms the hum thins with the lamps around it or fails, so that its presence means something.
  - The chase bed stays as B3 built it: off the mains grid, because it is the Relay's voice, not the building's.
  - The stairwell is the one place the chord settles.
  - The catch cuts everything to silence.
  - No melody, no drum, no sting, nothing that follows anything the player cannot hear or see.
- **C · A composed adaptive score.**
  - Strings and synths swell as it nears and drive in a chase, as in Alien: Isolation or Dead Space. More cinematic.
  - But the music then tells you it is near whenever the path says so, even when you cannot hear it. Players learn that silence means safe. The music and the steps fight for the same space.

**Cost.**
- B: about 2 days. Two or three loops are made from the hum recording by `recorded_library.py`, as the beat was. SPEC layers on the existing Tension and chase parameters, so no new game code. The hum's link to the lamps uses the director's fixture tracking. Then renders and the D7 checks.
- C: weeks of composing (Red), stems and transitions, and a change to G7 and to the rule that cues show the Relay only in the world.

**Recommendation: B.** It adds no new kind of information: the stage and the chase are already in the game. It gives play an authored, AAA-grade sound, and it fixes the danger beat on phones.

### D7 · How any music sits beside the Relay's cues (a contract)

**Background.**
- Whatever D5 and D6 decide, the game already has music: the TV's jingle and the chase bed, and soon perhaps a title theme or score.
- The research says what keeps them apart:
  - two and a half of a kind and about five streams in all [FM1, GS41];
  - one element leads [FM3, FM4];
  - a spectrum split between score and effects [FM3, FM16];
  - a cue vocabulary kept unambiguous [MX16];
  - distinct sounds for key events [AC5];
  - Chernobyl's lesson: score and sound design given the same brief collide [FM21];
  - Gravity's no-percussion rule [FM27];
  - Dead by Daylight's composers writing around the heartbeat, the gameplay cue owning its slot [GS66];
  - Fury Road's composer and sound editor taking turns by name [FM35];
  - the 1-4 kHz band that carries clicks and transients and that phones play best [FM32, LD31];
  - scares landing harder without a warning cue [FM28].
- In FrontRooms pitch already carries meaning: on the 60 Hz grid is the building, the beat is danger, and the flat bend is the groan [FR1, FR2, FR11].

**Options.**
- **A · The full contract (recommended)**, a new section in AUDIO_CONTRACT.md:
  1. **Drivers.** Music follows only what the player hears or sees, or what the path already shows: the stage (C30), a chase, the catch, the stairwell, the title and menus. It never follows Hunt, Search, Lost or Withdraw, a straight-line distance or the AI's intent.
  2. **It never lies.** No stings, no all-clear, no swell without its cause, and no music change before the sound or light that caused it.
  3. **Pitch.**
     - The building's music uses only exact multiples of 60 Hz. Off-grid pitch is the Relay's (its hum, the chase bed). Detuned beating is the danger cue and nothing else.
     - No bell, glockenspiel, chime, vibraphone or celesta sounds (the lock-on chime is the only tonal chime). No sustained tones between 1.5 and 6 kHz above the room's own level there.
     - No downward bend in the hum's register, because the groan says "warning".
  4. **Rhythm.**
     - No percussion, pulse or thump in 40-600 Hz that could pass for a step. The Relay's weight sits at 150-600 Hz, and with the player's steps there are already two step streams.
     - No 60 or 120 Hz on-off pulsing, which is the lamps' flicker.
  5. **Level.** In the laptop band, music sits at least 6 dB under the Relay's steps at the stage-2 entry and under the lock-on chime, and it ducks under the Relay (D4).
  6. **Timing.** A change caused by an event starts on that event's frame or within one beat. Only exits may wait for a bar line.
  7. **Captions.** Music has none, because it carries nothing the captioned sounds do not.
  8. **Checked** by `fmod_check.py` on every bank build: the spectrum and level rules on the renders.
  - The TV's broadcast is a sound in the world. It keeps S1's rules (no bell or glockenspiel) and its ducks. Rules 3-5 bind the score, the title theme and the chase bed.
  - Heard as: music and the Relay never sound alike. You never mistake a note for a step or the chime, and the music never tells you something you could not hear or see.
- **B · Ducking only (D4 B), with free composition.**
  - Any instrument is allowed, and the music dips when the Relay sounds. More freedom.
  - But a low drum or a bell can pass for a step or the chime in the instant before the dip, and a swell can announce what the player has not heard.
- **C · Time-sharing.** Music only where the Relay cannot be: the title, menus, the stairwell, a run's end and credits. Never in the maze. Simple and clear, but play has no musical layer beyond today's chase bed.

**Cost.** A: about 0.5 day (the contract section and the render checks). B and C: about the same.

**Recommendation: A.**

### D8 · The volume sliders: where the chase bed sits, and two more rows

**Background.**
- M3 B decided the AUDIO group: MASTER, EFFECTS (`VCA SFX`: SFX, Subjective, UI), AMBIENCE, MUSIC, MENU SOUNDS and MONO [FR4]. RELAY 9.5 planned a "Warning cue volume", with the lock-on never below room tone [FR8].
- Today the chase bed is on the Music bus [FR2], so MUSIC at 0 removes a chase signal.
- AAA practice:
  - XAG 105 asks for separate music, active-effects and ambient-effects volumes, and a mono option [AC8];
  - Battlefield 6 has a tinnitus slider [AC3];
  - The Last of Us Part II has its own "Accessibility Audio Cues" slider and a glossary where every cue can be heard [AC4, AC14];
  - God of War Ragnarök reads the console's mono setting [AC15], and Call of Duty: Black Ops 6 lists "Reduce Tinnitus Sound" [AC16, SEEN];
  - VCAs are FMOD's tool for these sliders [MX12, MX13].

**Options.**
- **A · M3 B as decided.** MUSIC at 0 also silences the chase bed; the body sound and the heartbeat still say "chase".
- **B · M3 B with the chase bed under EFFECTS.** MUSIC only ever controls music (the title, any score), so turning it down never takes a signal away.
- **C · B plus RELAY CUES and CATCH RINGING (recommended).**
  - RELAY CUES (RELAY 9.5) lifts the Relay's steps, hum, body sound and the lock-on by 0 to +6 dB, never below today. A player who hears less well can lift it above the room.
  - CATCH RINGING (on or off) is the 4.2 kHz ring after a catch, for players with tinnitus.

**Cost.**
- B: minutes in the SPEC (the bed's bus), plus renders.
- C: a `VCA Relay`, the ring's switch in the director, the settings line's two rows and their words (叙事设计) and table rows (localization); about 0.5 day for the sound line.

**Recommendation: C.**

## 3. What the sound line builds for each pick (FMOD terms)

- **Snapshots (D3).**
  - `SPEC["snapshots"]`: name, overriding or blending, scoped bus volumes and effect properties, intensity AHDSR, and order (= priority). `fmod_builder.js` creates them as it creates buses and VCAs now.
  - The director starts and stops them; bus pausing stays where it is.
  - SEEN is a snapshot instrument on `Relay/LockOn`.
- **Sidechain (D4).** A Sidechain effect on `bus:/SFX/Relay`; Sidechain modulators on the volumes of AMB, Screen and Music (2.03's global mixer modulation, bus to bus) [MX15, MX25].
- **Master and range (D1, D2).**
  - Master: compressor (bypassed in FULL) → limiter with a ceiling near −1.5 dB.
  - `Range/Speakers` (and `Range/Night`) are overriding snapshots of the master compressor, a 100 Hz low cut and bus offsets, at the lowest priority.
  - Gains set from the measured session.
- **Sliders (D8).** `FrontRoomsAudioMix` (new, `Scripts/Audio`):
  - `SetVolume(AudioGroup, float01)` through a dB curve onto the VCAs;
  - `SetRange(Full | Speakers)`;
  - `SetMono(bool)` (a Channel Mix on the master, bypassed unless on);
  - `SetRelayCues(float dB)`, `SetCatchRinging(bool)`.
  - The settings line calls it from its rows (the same shape as the menus' `SoundCue` hook).
- **Title and score (D5, D6).** New loops by `recorded_library.py` from the CC0 hum (454098) and the library; `Music/Title` filled on its 92 BPM markers; HumBed's layers on Tension; the hum's level linked to the nearby lit fixtures in the director.
- **The loudness check, `python3 fmod_check.py loudness [outdir]`.**
  1. Renders the reference moments in NRT (the room, a walk, warnings at stages 1 and 2, a door, the lock-on, a chase start to lost, hiding, a catch, the pause fade, EXAMINE, the title) in FULL and in SPEAKERS.
  2. Measures each with FMOD's Core loudness meter on the master (integrated, short-term, max true peak) [MX21, FR12], and cross-checks with ffmpeg `ebur128=peak=true` in three bands (full, above 150 Hz, above 400 Hz).
  3. Checks:
     - true peak ≤ −1 dBTP;
     - the moments' levels against the targets' plan;
     - the margins the contract names (lock-on ≥ +6 dB over the room in the laptop band; steps ≥ 6 dB over the bed and any music; the danger beat present above 400 Hz);
     - D7's spectrum rules on music.
     It exits 1 on a miss.
  4. The 30-minute session capture from the combined test (silent, WAVWRITER) is measured with the same code against −24 ±2 (FULL) and −18 ±2 (SPEAKERS), LRA and max true peak.
- **Contract.** AUDIO_CONTRACT.md gains "Mix states, loudness and music" (D1-D4, D7, D8). SOUND_COVERAGE_AUDIT.md notes the title.

## 4. Order of work, once Red picks

1. The loudness check (§3), first, so that every later step is measured.
2. Master true-peak fix (D1). It is small and safe and closes the −0.5 dBTP overs at once.
3. Snapshots (D3), sidechain (D4), RANGE (D2).
4. Building score and title (D6, D5), under the contract (D7).
5. Sliders' API (D8), then the settings line's rows.
6. Gains from the session capture at the next combined test (D1). Films mastered from then on.

Land as the sound line does: one package per step, gate, `fr land`.

## 5. If Red says 「全部按推荐」

That means D1 B, D2 B, D3 C, D4 B, D5 B, D6 B, D7 A, D8 C.
- The game measures −24 LUFS on desktop and −18 on iPhone and iPad, with true peak ≤ −1 dBTP.
- RANGE offers FULL and SPEAKERS.
- Chases, hiding and the breath after the chime get their own mixes, and the rest of the mix makes room for the Relay.
- The title and play get a building score made of the hum's own partials, with no tune, drum or bell.
- Any music obeys the contract.
- MUSIC never removes a signal, and RELAY CUES and CATCH RINGING join the AUDIO group.
- Total about 9 days for the sound line, plus small rows for the settings line, words for 叙事设计 and table rows for localization.
