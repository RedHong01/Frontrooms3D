# Score and mix · 10 · Research: AAA game and film score and mix design, for FrontRooms

声音设计's research sub-chat (`sound_mix`), 2026-12-19. Red asked in 声音设计's chat at 20:2x: 「同时开启一个子对话去research3A级别的游戏/电影级的配乐的混音设计」.

How this was made:
- Five research passes on real sources:
  - dynamic and HDR mixing, FMOD and Wwise;
  - loudness standards and small speakers;
  - film mixing and silence;
  - horror-game scores, in two parts.
- The tags on a source:
  - **READ** means the page itself was read.
  - **SEEN** means it appeared only in search results, and is marked so wherever it is used.
  - Quotes are short and few.
- Our own FMOD renders were measured with ffmpeg; nothing was played (rule 24).
- The proposal built on this is `20_design.md`, and the sources are in `SOURCES.md`.

## 0. Findings in one screen

1. **Horror is mixed by meaning, not by loudness.**
   - DICE's HDR made loudness the priority, which suits a war game [MX6].
   - Naughty Dog rejected HDR for The Last of Us, because quiet sounds made easier to hear are less scary. It drove the range from game state instead [MX16].
   - Overwatch's and Returnal's mixes lift the threat that matters, and Returnal ranks the unseen threat above the seen one [GS69, GS41].
2. **A listener follows two and a half sounds of a kind and about five in all.** That is Murch's law [FM1]. Returnal's audio lead puts the limit at fewer than five sounds [GS41].
3. **One element leads at a time.**
   - Thom's baton [FM3, FM4].
   - Fury Road's composer pulled music for the effects, and its sound editor pulled engine tones that clashed with the score [FM35].
   - Chernobyl gave the score and the sound design the same brief and had to pull stems at the mix [FM21].
4. **Quiet before loud; silence on a slope.**
   - Lievsay [FM18], Murch [FM1].
   - A Quiet Place used digital zero three times [FM6].
   - Dropping music into dead silence often pulls an audience out; drones and room tone keep it in [GS80].
5. **The horror scores that work are sparse and live inside the world.**
   - No Country's tones were tuned to a refrigerator's 60 Hz [FM16].
   - RE7's musique concrète is kept at a level that only conveys atmosphere [GS36, GS39].
   - Alien: Isolation has "quite a lot of silence" [GS7]. LIMBO and INSIDE use sound as music [GS42-GS45].
   - Chernobyl used a power plant as the instrument [FM19]. The Bunker's tone is honest about the fuel [GS25].
6. **Music that follows the monster becomes a radar, and players learn it.**
   - Examples: Left 4 Dead [GS61-GS64], Dead by Daylight [GS65], Amnesia [GS24], Dead Space [GS13], Silent Hill [GS14], Jaws [FM26].
   - Alien: Isolation refused to tie music to distance, because it would give the alien away [GS5].
7. **Loudness for games** comes from Sony's ASWG-R001: home −24 LUFS ±2, portable −18 ±2, true peak ≤ −1 dBTP, at least 30 minutes of representative play, LRA ≤ 20 LU [LD9-LD12].
   - Streaming and online video sit at −14 to −16 LUFS [LD21-LD24]. Netflix uses −27 dialogue-gated with −2 dBTP [LD19].
8. **Small speakers barely play below 300-800 Hz** [LD28-LD31]. Mobile wants a narrower range [LD15, LD39], and AAA games offer small-speaker and night modes [AC1, AC16].
9. **FrontRooms today** is a quiet, very wide mix: −29.6 to −31.3 LUFS, LRA 12-15 LU [FR9].
   - Its true peaks already cross −1 dBTP, because the limiter reads samples.
   - In the phone band the steps and the room lose 9-16 LU, while the hits keep theirs [FR10].
10. **FMOD has the tools if they are used as designed** [MX12-MX15, MX21, MX25, MX26, MX30]:
    - snapshots with priority and fades, and snapshot instruments on events;
    - sidechain and spectral-sidechain modulators, bus to bus;
    - VCAs for sliders;
    - Multiband Dynamics;
    - a runtime loudness and true-peak meter.
11. **Players expect control** [AC8, AC9, AC5, AC14, AC15, AC3]:
    - separate music, active-effects and ambient-effects volumes;
    - mono;
    - captions with direction;
    - a cue-volume slider;
    - a tinnitus switch.
12. **Score and sound design merge best when one hand or one palette owns both**: Yamaoka [GS68], Andersen [GS42, GS51], Veca [GS13], Zimmer and King [FM12-FM14], Burwell and Lievsay [FM16]. In FrontRooms that hand is 声音设计 and the palette is the building.

## 1. FrontRooms today, measured (2026-12-19, after the December package landed)

What exists, from `AUDIO_CONTRACT.md`, the `SPEC` in `Tools/audio/fmod_frontrooms.py` and `FrontRoomsSoundDirector.cs` [FR1-FR3, FR4]:

- **Buses.** Master → AMB −2 dB (Hum, Air −4), SFX (Foley −2, Mechanism, Relay, Screen, Phone), Subjective −2, Music −3, UI 0. One Room Reverb return, fed by Foley −14, Mechanism −10, Relay −8 and Phone −14 dB; its decay and wet follow Zone. The master has one Limiter with a −1 dB ceiling. That ceiling is a sample-peak ceiling, not a true-peak one.
- **VCAs.** `VCA Music` (Music), `VCA SFX` (SFX, Subjective, UI) and `VCA Ambience` (AMB) are built, but nothing drives them. The AUDIO group of sliders was decided on 11-03 (menu_sound M3 B: MASTER, EFFECTS, AMBIENCE, MUSIC, MENU SOUNDS, MONO) and is not built.
- **Mix states are code, not snapshots.**
  - The pause pauses SFX, Ambience, Music and Subjective on the press frame. A fade then a pause was decided on 11-03 (menu_sound M2 B) and is not built.
  - EXAMINE and the phone's reader pause Foley, Mechanism, Music and Subjective, hold the Relay bus 6 dB down and the ambience 10 dB down.
  - The catch stops every bus at once and plays the tinnitus.
  - Screens duck 6 dB under a warning and 12 dB in a chase (`FrontRoomsScreenSound.DuckDb`).
  - After a felt warning the HumBed holds 3 dB down and 40 cents flat until RESTORE.
- **Layers that already work like a score.**
  - HumBed's Beat layer, a 118.5 Hz copy that beats against the 120 Hz hum, rises with Tension by stage: about −60, −37 and −18.5 dB at stages 0, 1 and 2, and −1 dB in a chase. This is C30, which Red chose on 10-22.
  - The chase bed (`Relay/ChaseBed`) is 2D, on the Music bus, and plays while a chase runs.
  - The heartbeat follows Arousal.
  - The catch cuts to silence and the tinnitus.
  - In the stairwell Tension drops to its floor and the Relay's hum stops.
- **Music.** `Music/Title` exists with 92 BPM markers. It is empty and nothing plays it.
  - The title's only music is diegetic: the TV's WTCZ loop, a 120 BPM jingle and ident 16 s long. Its bell and glockenspiel were removed under tutorial S1, so the lock-on chime stays the only tonal chime.
  - The Logic motif candidates M1-M3 (`AudioSource/Logic/source/FrontRooms_Motifs_v1.logicx`) have waited for a pick since 10-02. M1 uses Delicate Bells and M2 uses 80s Wave Bells.

**Measured** with ffmpeg `ebur128` (ITU-R BS.1770 K-weighting, true peak at 4× oversampling) on our own FMOD NRT renders; nothing was played. The table is `FrontRoomsSoundWork/score_mix/measure/renders_loudness.txt`. "Laptop" means the signal above 150 Hz and "phone" the signal above 400 Hz (two 2-pole high-passes in series).

| Render (December banks) | Integrated | Max short-term | True peak | Laptop band | Phone band |
|---|---|---|---|---|---|
| 游戏视觉's sound films, 54 s each, a catch at the end (README_c10) | −29.6 to −31.3 LUFS, LRA 12-15 LU | | sample peak to −0.3 dBFS | | |
| A chase: lock-on, start, run, lost (B3 demo, 19 s) | −21.6 LUFS, LRA 13.4 | −17.4 | −3.0 dBTP | −26.7 | −35.5 |
| The Relay walking up, 18 m to 3 m (A+B, 25 s) | −21.5, LRA 20.6 | −17.6 | −2.3 | −26.8 | −38.0 |
| The Relay passing (A+B) | −31.8, LRA 14.0 | −24.8 | −7.2 | −35.7 | −43.0 |
| The Relay opening a shut door and walking up to the player (A+B, 18 s) | −22.6, LRA 17.2 | −18.2 | **−0.5** | −27.2 | −37.2 |
| Old October banks, for scale only: the Relay breaking a door | −18.6 | −18.5 | −1.4 | −19.9 | −20.8 |
| The lock-on chime in stage 2's room tone | −37.9 | −36.8 | −23.6 | −39.0 | −44.0 |
| Old October banks, for scale only: the player's damp carpet walk | −29.8 | −29.5 | −10.2 | −38.7 | −42.5 |
| Old October banks: room tone with Tension rising | −35.1 | −31.8 | −23.4 | −34.8 | −42.2 |

What the numbers say:
1. **The game is quiet and very dynamic.** The films sit about 6-7 LU under the home-console target and 12-13 LU under the mobile one (§3). The loud moments reach about −17 LUFS short-term while the room sits near −43 to −35. That is a span of roughly 25 LU.
2. **The limiter lets true peaks through.** The Relay's last steps in the door scene reach −0.5 dBTP, although the limiter's ceiling is −1 dB. The overshoot is between samples, where a sample-peak limiter cannot see it, and an AAC encode of a film adds more.
3. **Small speakers lose the information and keep the hits.** In the phone band the Relay's walk loses 16.5 LU against the full band, the chase 13.9 LU and the player's own walk 12.7 LU. A door break loses only 2.2 LU (the October render). The steps and the room are what tell the player where it is and what they are doing, and on a phone they fall away first.

## 2. Dynamic and HDR mixing

### 2.1 HDR: loudness as priority (DICE, then Wwise)

- **Frostbite's HDR** came first, built by DICE for Battlefield: Bad Company and carried into Bad Company 2 [MX6, MX7, MX8].
  - Loudness is measured at the listener and every source is scaled to it, as HDR lighting scales light. The range is about 130 dB, from the quietest audible sound to the threshold of pain.
  - A window picks the loudest part of that range for output. Sounds below the window are culled, so fewer sounds play. Priority is loudness, which the authors call "a good stand-in for importance, especially in FPS", and designers may cheat a sound's loudness value for effect.
  - The waveform is not compressed; HDR acts on logical loudness values.
  - The authors list its limit: special cases such as first-person focus still need separate handling. Their summary is to play the right sounds, not all sounds [MX6].
  - Bad Company 2's audio director called it automatic mixing "based upon 1 rule of a dynamic loudness" [MX8].
- **Wwise HDR** has been in Wwise since 2013.1 [MX2, MX3].
  - It is a compressor on the logical volume of each voice, not on the summed signal. A sliding window maps the world's loudness to the output.
  - The window's top is set on the HDR bus and its range in the project settings. A loud voice above the bus threshold raises the window and ducks quieter voices in proportion; quiet voices can fall to virtual or be killed [MX1, MX3].
  - Ratio and release time live on the bus. Envelope tracking means only a loud sound's attack moves the window; without it, one impact holds the window up and leaves a hole after it. The "active range" and "tail threshold" (3-6 dB) limit how long a sound counts [MX2, MX3, MX4].
  - Audiokinetic's own advice is to start from a traditional mix and push only a few sounds above the threshold. It sums the idea up as "every sound is important, but not at the same time" [MX2].
  - In practice teams keep UI, non-diegetic music and critical dialogue out of HDR [MX3, MX4]. One audio director switched the HDR threshold by the player's speaker type, a dynamic-range option tied to HDR [MX4].
- **Where HDR went wrong.** Rocket League's HDR mix had "growing pains" in 2016. The team's earlier mixes had been made on top systems rather than the way most people listen; the 2019 mix was their first designed for headphones, and players then reported boosts too quiet and engines too loud [MX10, SEEN].

### 2.2 Mixing by meaning instead (Naughty Dog, Housemarque)

- **The Last of Us (2013)** rejected HDR on purpose. Naughty Dog's mix lead and audio programmer said that making quiet sounds easier to hear makes horror less scary [MX16].
  - Its "Parametric Dynamic Range" drives the range from tension and mood, that is from game state, not from loudness.
  - Falloff curves are set per sound. Dialogue and the Infected's vocals had separate curves, blended in combat and unblended after; the Infected never got distant-dialogue falloff, because they had to feel like an immediate threat.
  - Reverb portals let the player tell which room or door an enemy is near.
  - Human enemies and Infected never shared an area, so the cue vocabulary stayed unambiguous.
  - The mix started with the first sound placed. The final mix of a 16-hour game took about 20 hours. Their line is "things are scarier when you're straining to hear them!" [MX16].
  - The GDC 2014 abstract adds dynamic adjustment of the mix by game state, and using the environment to steer players [MX17].
- **Returnal (2021)**: enemies the player cannot see get a higher priority in the mix than visible ones. Positional "ear candy" is pushed into the background in combat so the player can turn and aim by reflex [GS40].
- **Overwatch (Blizzard, GDC 2016)** found that with HDR "the loudest sound wins", which is not good enough for reading the game [GS69].
  - Its importance system re-mixes by which enemy is the greatest threat: looking at you, shooting at you, near you.
  - It brings that enemy's sounds and steps forward and dims everything else.
- **Alien: Isolation** brings the player's and the alien's sounds forward and ducks or filters the ambience through runtime parameters [GS5, SEEN]. Its team lowered the soundtrack before a scare and mixed with a very high dynamic range [MX28, SEEN].
- **Dead Space 3** ran run-time mix engines with sidechain ducking (GDC 2013) [GS73].

### 2.3 State mixes, ducking and sidechains

- Wwise practice lists six mixing techniques: set-volume, state-based (snapshots), auto-ducking, RTPC, sidechaining and HDR. Not every game needs all of them [MX5].
- **Snapshots in shipped games.** Rob Bridgett's 2009 survey [MX31]:
  - Scarface ran about 150 snapshots.
  - LittleBigPlanet (FMOD) used one master snapshot and child snapshots, with looping sounds turned down on their own after a while (15 s, then a 30 s fade).
  - Heavenly Sword (FMOD) let the highest-priority snapshot win, pause over special move over default, so nothing had to be stored and restored.
  - Its cautions: check on small speakers, and players should not hear sounds being turned down.
- **FMOD Studio's snapshots** are the state-based tool [MX12]:
  - An **overriding** snapshot replaces the scoped properties. A **blending** snapshot adds its volume-type values (bus volume, send level, gain, reverb wet) and replaces the rest; the manual's example is −2 dB on the ambience during an explosion.
  - **Intensity** (0-100 %) is a wet/dry dial. It applies at once unless an AHDSR modulator on intensity fades it.
  - **Priority** follows the order in the snapshot browser, and a higher snapshot is applied over a lower one where their scopes overlap. Snapshots in one group share a priority and average.
  - A gotcha: a property sent to −∞ dB by a lower snapshot cannot be brought back by a higher blending one.
  - Snapshots start from code like events (`snapshot:/Name`), or from inside an event as a snapshot instrument on its timeline or parameter sheet.
  - The manual's dialogue-duck example scopes only the volumes of non-dialogue buses.
- **Sidechains in FMOD** [MX14, MX15]:
  - A Sidechain effect copies a bus's signal.
  - A Compressor can key from it (threshold −60 to 0 dB, ratio 1:1 to 50:1, attack 0.1-500 ms, release 10 ms-5 s).
  - The **Sidechain modulator** is an envelope follower that lowers a property as the key gets louder. Its parameters are Amount, attack 10-500 ms, release 10 ms-5 s and a threshold ribbon from −80 to +10 dB. A dB property can only be lowered, and the modulator connects bus to bus in the mixer.
  - A Spectral Sidechain modulator also exists.
- **FMOD snapshot instruments** [MX30]:
  - Each trigger starts a new snapshot instance, and leaving the region stops it.
  - The instrument's Intensity dial scales the instance. Fade curves ramp it in and out, on parameter sheets only.
  - So a chase event can carry its own ambience duck, and the duck lives in FMOD, not in game code.
- **Which end of the snapshot list is the highest priority** is not stated on the manual pages [MX12, MX29]. It has to be checked in the tool before the generator is written.

### 2.4 What players are offered

- **Volume groups.**
  - The Last of Us Part II: Effects, Dialogue, Music, Cinematics, Accessibility Audio Cues, Text-to-Speech [AC14].
  - God of War Ragnarök: Global, Effects, Dialogue, Music, Controller speaker, Accessibility audio cues, Screen Reader, with mono taken from the console's own setting [AC15].
  - Battlefield 6: master, effects, music, two VO groups, UI, in-world radios, voice chat, and a tinnitus slider [AC3].
- **Range and output presets.**
  - Bad Company 2: Headphones, Small Speakers, Hi-Fi, Home Cinema, War Tapes [AC1].
  - Call of Duty: Modern Warfare (2019): Home Theater, Dynamic Home Theater, Studio Reference (the team's flat reference), Midnight. Later entries add TV Speaker, Headphones, Night Mode and "Reduce Tinnitus Sound" [AC16, SEEN].
  - Battlefield 6: a Night mode [AC2, SEEN].
  - Returnal: Dynamic Range recommended from the device and the room, and Speaker Tuning EQ [GS41].
  - Rob Bridgett argues one mobile standard makes little sense. His proposal is runtime master compression that detects the output (speaker, headphones, AirPlay) and the room's noise, moving −24 → −18 → −16 LUFS while narrowing the range. Mix at "the idealised middle", headphones in a quiet room at −24, then tune the other states [LD39].
- **Guidelines.**
  - XAG 105: separate volumes for music, voice-over, active (gameplay-critical) effects, background effects, narration and voice chat; spatial audio for important sounds; a stereo-to-mono option [AC8].
  - XAG 104: captions for all important sounds, with a direction marker when the source is off-screen, and caption categories that can be switched separately [AC9].
  - Game Accessibility Guidelines: separate volume controls (basic); no essential information by sound alone (basic); a stereo/mono toggle (intermediate); distinct sound and music for each key object and event (intermediate) [AC5-AC7].
- **Platforms.**
  - iOS exposes the system's Mono Audio and Closed Captions settings to apps [AC10]. Apple's captions label expects an app to turn captions on when the system setting is on [AC11].
  - PS5's Audio Focus boosts quiet, high-pitched sounds such as footsteps for headphone players [AC12].

## 3. Loudness targets per platform

### 3.1 How loudness is measured

- **ITU-R BS.1770-5 (11/2023)** is the measuring standard [LD1, LD2].
  - K-weighting is a +4 dB high shelf near 1.5-1.7 kHz followed by a high-pass near 38 Hz. Sub-bass therefore counts for little, and content above about 2 kHz reads about 4 dB louder than on a flat meter [LD3, LD4].
  - Integrated loudness uses 400 ms blocks with 75 % overlap, an absolute gate at −70 LUFS and a relative gate 10 LU below the gated level.
  - True peak is read after oversampling (4× at 48 kHz).
- **EBU R 128** is at v5.0 (2023) [LD5, LD6]. Its broadcast target is −23 LUFS ±0.5 LU (±1 LU live) with a maximum of −1 dBTP.
- **EBU Tech 3341** (v4.0, 2023) defines the meter: momentary over 400 ms, short-term over 3 s [LD6, LD56].
- **EBU Tech 3342** (v4, 2023) defines loudness range (LRA) as the 95th minus the 10th percentile of the short-term values, gated at −70 LUFS absolute and −20 LU relative, and shown only after 60 s [LD3, LD57].
- **EBU Tech 3344** covers distribution and says lossy codecs may need a lower peak ceiling [LD7]. Tech 3343 (v4.0, 2023) holds the production guidelines [LD58].
- **What the gate means for a quiet game.** At about −30.5 LUFS integrated, blocks below about −40 LUFS do not count [LD3, our arithmetic].
  - FrontRooms' room tone (about −47 dB(A) [FR13]) sits under the gate. The integrated figure describes the walking, the warnings and the hits.
  - The room sets the bottom of the LRA, not the loudness.
  - Raising the floor therefore narrows the range more than it raises the number. Reaching a target means raising the body of the mix: the player's Foley, the steps at middle distance, the hum in a warning.

### 3.2 Games

- **Sony ASWG-R001** is the recommendation of Sony's Audio Standards Working Group [LD9, LD10, LD11, LD12].
  - Home console (PS4/PS5): −24 LUFS ±2 LU. Portable: −18 LUFS ±2 LU. Maximum true peak −1 dBTP.
  - Measure at least 30 minutes, with no maximum, of a representative cross-section of gameplay. Splash screens and credits are measured apart. Without a full playthrough, average several 30-minute captures. A capture biased towards, for example, combat skews the result.
  - The 2013 slides recommend LRA at most 20 LU. The average target holds however dynamic the game is; the range should suit the target system.
  - The 2012 version was −23 for PS3 and −18 for PS Vita; the home figure moved to −24 in 2013.
  - It is a recommendation, not a certification requirement. Garry Taylor notes that BS.1770 was designed for linear media, so measuring interactive play is inexact. A title is conformed by plain gain (1 LU = 1 dB).
  - ITU-R Report BS.2434 (2018) records the same practice: game audio typically about −24 LKFS on consoles and −18 on portables. It adds that portable devices in noisy places may need a higher target (content SEEN) [LD54].
  - In 2013 the IESD's levels were said to match Microsoft's and Nintendo's first-party practice; no public Microsoft or Nintendo document was found [LD49].
  - Gino Bollaert of Firelight Technologies, FMOD's maker, argued then that one integrated number fits games poorly, and suggested loudness range over a time window [LD49].
- **GANG IESD "Mix Reference Levels" v03.02 (2015)**: console titles at −24 LUFS, mobile and handheld at −16 LUFS, measured to BS.1770-3. We saw this only in search results; the PDF did not parse [LD14, SEEN].
- **Console versus mobile range.** Bernard Rodrigue of Audiokinetic [LD15]:
  - A mobile game wants a lower LRA, because buses, trains and cars mask quiet moments even on headphones, and phone speakers are weak and distort easily.
  - A first-person game in a quiet room, on a good system or headphones, can take a high LRA.
  - His scale: 5-10 LU is little difference between quiet and loud, 15-20 LU a great difference, and over 20 LU probably excessive.

### 3.3 Video and streaming (the course and trailer films)

- **YouTube** normalises to about −14 LUFS and only turns loud videos down; a quiet video is never turned up [LD23, LD24].
  - On phones and TVs its "Stable volume", on by default, narrows the range between quiet and loud sounds. A dynamic horror trailer will be squeezed by the player itself [LD25].
- **Spotify**: −14 LUFS normal, −11 loud, −19 quiet; turns quiet tracks up and loud ones down; masters below −1 dBTP, or −2 dBTP if louder than −14 LUFS [LD21].
- **Apple Podcasts**: −16 LKFS ±1, true peak ≤ −1 dBFS, normalise before encoding [LD22].
- **AES TD1004 (2015)**: −20 to −16 LUFS, never under −20 so streams stay audible on mobile, short-term at most target +5 LU, −1 dBTP (SEEN) [LD55]. **EBU R 128 s1** sets the same +5 LU short-term rule for short-form content [LD59].
- **AES TD1008 (2021, now AES77-2023)**: distribution loudness −18 LUFS for speech, assorted content and trailers, −16 for music; at most −1 dBTP at the codec input; lower bitrates may need a lower ceiling [LD16, LD17, LD18].
- **Netflix** (since 2018): −27 LKFS ±2 dialogue-gated, true peak −2 dBTP with limiters at −2.3 [LD19, LD20].
  - LRA guidance: 4-18 LU for stereo, dialogue LRA at most 7 LU.
  - Mike Thornton argues that 18-20 LU is too wide for living rooms and that about 10 LU is a better maximum [LD19].

### 3.4 True peak and codecs

- A sample-peak meter under-reads the peaks between samples, and consumer converters distort on them [LD27, SEEN].
- Lossy encoding raises peaks further. One test of a master limited to −1 dBTP found true peaks 1.73 dB higher after MP3 encoding; overshoot grows as the bitrate falls [LD26, LD18].
- So every source above implies a true-peak limit (oversampled) of −1 dBTP for playback, and −1 to −2 dBTP before AAC. FrontRooms' −1 dB sample-peak ceiling already lets −0.5 dBTP through (§1).

### 3.5 Small speakers

- **Microspeakers** in phones: a micro-speaker in a 1 cm³ sealed box has its F3 near 800 Hz and falls about 12 dB per octave below it [LD29]. A lab smartphone module's first resonance is near 1 kHz [LD30].
- **Tablets**: a 10-inch tablet's speaker was extended from 630 Hz down to 300 Hz only by a tuned port [LD28].
- **iPhone 15 Pro**, as Notebookcheck measured it: "nearly no bass" (100-315 Hz about 15 % under the median), mids and highs near the median, 79.4 dB(A) at most [LD31].
- **MacBook Air 13 (M3)**: "reduced bass" (100-315 Hz about 13 % under the median), mids and highs balanced [LD33]. No lab roll-off frequency was found for laptops in this pass.
- So the "phone band" in §1 (above 400 Hz) is if anything generous. On most phones the Relay's 150-600 Hz step weight is at the edge of what the speaker plays at all, and the 120 Hz hum is gone.
- **What mixers do for small speakers.**
  - A Quiet Place's stereo home mix raised quiet moments and limited the loudest ones [FM9].
  - Bad Company 2's "Small Speakers" mode reduced the dynamic range so small speakers would not distort [AC1].
  - Returnal's Dynamic Range option recommends a mode from the device, the listening loudness and the background noise; its Speaker Tuning EQ adapts the neutral mix to the room, headphones or speakers [GS41].
  - Returnal also puts every projectile's close-range threat layer at 4-6 kHz, a band small speakers carry well [GS41].

### 3.6 Range, compression and the anchor

- **Peak-to-loudness ratio (PLR).** The room between the loudness target and the true-peak ceiling is the largest PLR a mix can keep [LD47, our arithmetic]:
  - −24 LUFS with −1 dBTP leaves 23 dB;
  - −18 leaves 17 dB;
  - −16 leaves 15 dB.
  - FrontRooms' films today run about 30 dB (−30.5 LUFS against −0.3 dBFS sample peaks). Reaching the targets means bringing the body of the mix up under peaks that stay where they are.
- **Dolby's DRC profiles** are the old model of one mix with a choice of compression [LD42, LD43].
  - Film Standard, Film Light, Music Standard, Music Light, Speech and None each boost the quiet and cut the loud around a null band centred on the dialogue level.
  - Film Light boosts at most 6 dB, has a 20 dB null band, and cuts at 2:1 then 20:1.
  - Line mode serves TVs and receivers; RF mode compresses harder.
- **Netflix's anchor** is dialogue, the level viewers set their volume by [LD19]. FrontRooms has no dialogue, so its anchor is the player's own walk on carpet and the room tone. Fix those, then set everything else relative to them [LD19, our reading].
- **EBU R 128 s2 (2023)** allows −16 LUFS for streaming in limited-headroom (mobile) situations [LD45]. **CTA-2075** sets how a mobile or fixed device manages loudness and range for built-in speakers or external output (paywalled; numbers not confirmed) [LD46, SEEN].
- **Platforms do their own range control for media, but not for games.** Android 15's `LoudnessCodecController` adapts loudness and dynamic range to the phone speaker, headphones or a TV under CTA-2075, for media playback only; FMOD's output bypasses it [LD51]. A VR loudness study argues LRA matters more than the integrated level: too low tires the listener, too high forces volume changes [LD52].
- **Other device targets.** Meta's VR guidance: −16 LUFS on Quest, −18 over Link [LD40]. An Audiokinetic study of popular phones in China found the loudest game near −14.8 LKFS and "−16 LKFS is almost the max level" (SEEN) [LD41].
- **Do phone players have sound on?** The data is weak and conflicting:
  - a publisher's own data: more than half of hypercasual players play with sound on [LD34, LD35];
  - a 2,400-person survey panel: "over 91 %" play with sound off (SEEN) [LD36];
  - a 2013 figure: 73 % sound on (SEEN) [LD37];
  - King's GDC 2024 talk was about getting casual players to turn audio on (SEEN) [LD38].
  - No source measures horror players. Plan for a share at low volume or muted, which is one more reason captions carry every signal (GAG basic) [AC7].

## 4. Mix hierarchy, frequency territory and silence (film)

### 4.1 Murch: two and a half, and the spectrum

Walter Murch, "Dense Clarity – Clear Density" and "Womb Tone" [FM1]:
- **The Law of Two-and-a-Half.** A listener follows one or two separate sounds of one kind. At three they stop following each one and hear a group, so clarity holds at fewer than three layers of a kind. It began with the robot footsteps of THX 1138: sync mattered for one or two robots and stopped mattering at three.
- **Encoded to embodied.** Speech is encoded (violet), music embodied (red), and most effects sit between, partly language and partly music. Footsteps and knocks lean to the cool, linguistic end; room tones and atmospheres lean to the warm, musical end.
  - Within one colour about 2.5 layers fit. Spread across the spectrum, about five fit (dialogue, music, cool, warm and yellow effects).
  - Density should vary moment to moment like loudness, with layers coming and going as the dramatic focus moves.
  - In Apocalypse Now's helicopter attack he kept about five layers at a time out of over 175 tracks, then dropped the music entirely at one line, and nobody notices it is gone.
- **Silence.**
  - A fetus never hears silence, so to a newborn it means cessation; that is why radio treats a long gap as taboo.
  - Film can use silence, but the slope into it is everything: too fast jolts the audience out, too slow lets the tension go.
  - In the tiger scene he removed sound step by step, until one thin, glassy, insect-like tone was left.
  - "The ultimate metaphoric sound is silence": where sound is expected and withheld, the audience fills the gap with its own.
- **Music.** He compares music used to make emotion to steroids. Music should channel what the drama has already built.

### 4.2 Thom: one element leads

Randy Thom of Skywalker Sound [FM2, FM3, FM4]:
- The biggest mistake is filling every moment. The most memorable sequences are dominated by one element at a time, while the audience believes it hears everything.
- Decide early who holds the baton in each moment and "orchestrate that baton being handed back and forth".
  - In an explosion the effect carries the blast and the music the aftermath, landing slightly later.
  - Effects may take the bass while the score leans on brass and strings.
- Loud score and loud effects together is almost always a mistake. His dynamics rule: "If everything is loud, nothing is loud."
- Build sonic refuges, pauses where the level drops. Sometimes the best sound design is no sound or almost none.
- Cast Away runs about 45 minutes with no music and almost no dialogue. Morricone suggested the squeaking windmill as the music for the opening of Once Upon a Time in the West.

### 4.3 Horror and thriller precedents

- **A Quiet Place (2018)**, supervising sound editors Erik Aadahl and Ethan Van der Ryn [FM5-FM11]:
  - Deciding what not to play mattered more than what to play. A low, delicate noise floor makes small sounds frightening.
  - The deaf daughter's point of view is a low hum (blood and heartbeat). With her implant off there is digital silence, used three times. The team calls it shocking, because films almost never give zero sound.
  - The film builds contrast instead of building up with strings.
  - The creature has three readable modes: searching clicks, idle breathing and an attack screech.
  - The re-recording mixer had to make a separate stereo mix for home. He raised specific sounds, ambiences and music in the quiet moments so it would not feel almost silent, limited the loudest moments and checked it on headphones [FM9].
  - Marco Beltrami: in a film this quiet any musical gesture "calls attention to itself" [FM11]. For Part II he detuned the piano's black keys by a quarter tone and kept orchestral sounds for the humans and electronic sounds for the monsters.
- **Dunkirk (2017)** [FM12-FM15]:
  - Nolan's own pocket watch became the score's synth pulse. Richard King's boat sounds became an instrument, and the engines were cut in the music's tempo. Zimmer: "Very often I don't want you to know what is score and sound design."
  - The Shepard tone, an endless rise, shaped the script and the score.
  - The score avoided both silence and heroic swells: a continuous pulse, the opposite of A Quiet Place.
- **No Country for Old Men (2007)** [FM16-FM18]:
  - Carter Burwell wrote about 16 minutes of music, end credits included: "the quietest I've worked on".
  - Offered a percussion score or sustained tones that seem to come from the landscape, the Coens chose the tones; drums would have been an action cliché.
  - The tones rise out of the effects and sink back. Burwell tuned the swelling hum in the service-station scene to a refrigerator's 60 Hz.
  - On other Coen films he and Skip Lievsay split the spectrum in a scene, one taking the highs and the other the lows.
  - Lievsay: "you have to be quiet before you are loud". Craig Berkey: wind recordings cut in hard at section boundaries served as the score in the desert.
- **Chernobyl (2019)**, Hildur Guðnadóttir [FM19-FM21]:
  - The score was made only from recordings of a sister plant: "We intended to use the building as an instrument." A huge door's harmonics became a cue.
  - High material was slowed on tape into range. Pianos and pads were avoided, so the music would state facts rather than dramatise them.
  - The warning case: the score and the sound design got similar briefs and overlapped, and at the final mix a score stem or design tracks had to be pulled where they competed [FM21].
  - In the quiet control room the director wanted little or no sound.
- **Sicario (2015)**, Jóhann Jóhannsson [FM22, FM23]: low percussion, basses and the 32-ft pipes of a cathedral organ, "music that comes from below". The helicopter's rotor crescendos with the first cue, the effect absorbed into the score. On a phone or laptop almost none of that register plays.
- **Gravity (2013)**, Steven Price and Glenn Freemantle [FM27]: no percussion, Cuarón's rule from the start; pulses made from manipulated recorded sounds. The sound team took the low end (contact and vibration), and score and effects swapped cues so their ranges complemented each other.
- **Jaws (1975)** [FM24-FM26]: Williams "plays fair". The motif sounds only when the shark is really there, and a fake fin gets no theme. The climax brings the shark in with no music, cashing in the audience's trust. The motif's tempo tracks how close the shark is: a proximity device.
- **Jump scares** [FM28]: the startle needs a lead-up. In two experiments, scares without anticipatory cues were less expected and more startling. A music stinger would be a second tonal "chime" competing with FrontRooms' lock-on.
- **Mad Max: Fury Road (2015)** [FM35]: composer and sound supervisor met most mornings. Holkenborg lowered or removed music in the premix to make room for effects he liked; Mangini removed engine tones that clashed with the score's key.

### 4.4 Frequency territory and planes

- **Speech's band.** Consonants sit around 2-4 kHz, and 1-4 kHz carries intelligibility. A low-pass at 1 kHz drops it under 40 %, while a high-pass at 500 Hz costs only about 5 %. The practical rule is to cut competing music 5-10 dB there [FM32].
  - FrontRooms has no dialogue, but its information lives in the same band: step transients, latches, relay clicks, the lock-on chime. It is also the band phones play best [LD31, LD41].
- **Planes by attention** [FM33]:
  - foreground is what holds attention;
  - midground is what influences it without taking it;
  - background is everything else.
  - A background sound becomes midground when the foreground reacts to it.
- **Backgrounds are the bed** [FM34]. Skywalker's Tim Nielsen cuts them first, in three pairs: the base bed, the perspective cuts and the sweeteners. Backgrounds are the first thing cut when a film uses more music, and musical elements in them clash with the score: a score replaces some of the bed rather than sitting on it.
- **Splits in practice.**
  - Thom: effects in the bass, the score in brass and strings [FM3].
  - Burwell and Lievsay: one takes the highs, the other the lows [FM16].
  - Price and Freemantle: complementary ranges [FM27].
  - Mangini: engine tones out where they clash with the score's key [FM35].

### 4.5 Loud is not scary: cinema's own lesson

- Cinema's reference is pink noise at 85 dBC per speaker. Digital headroom then filled with louder effects and music [FM29].
- Trailers are capped at 85 Leq(m) by TASA, and the spread between the loudest and softest trailers narrowed from about 15 to about 5 dB [FM29].
- Eelco Grimm measured 24 films at −38 to −20 LUFS programme loudness [FM30]. Theatres play most films at fader 4-5.5 instead of 7, because audiences complain. Dialogue then goes soft while the effects stay loud: mixing hot defeats itself.
- Netflix anchors on dialogue at −27 LKFS. Its note: "Mixers need not use the full dynamic range just because it's available" [LD19].

## 5. Adaptive score in horror games

### 5.1 The techniques

- **Vertical layering.** Synced files are stacked and changed one by one with the game state. They are written so they need not all play together, which makes them more than mix stems [GS20].
- **Horizontal resequencing.** Discrete segments are reordered at marked points (a beat, a bar or a phrase) while time moves on [GS19].
- **In FMOD**, transition and magnet regions can be quantised to the beat or bar of a tempo marker; without one the grid defaults to 120 BPM, 4/4. Transition timelines bridge sections [MX18, MX19].
  - Wwise's exits run from Immediate to Next Beat, Next Bar or a custom cue [MX20].
- **For a signal, quantising costs time.** A bar at 92 BPM is 2.6 s. A chase cue must enter on its event's frame or within a beat; only exits can wait for a bar line [MX19, our reading].
- **Michael Sweet's eight techniques** [GS76]: horizontal resequencing, vertical remixing, real-time DSP, stingers (consonant with the current key), arrangement changes, tempo changes, harmonic adaptation, randomisation.
- **Winifred Phillips on suspense** [GS79-GS81]:
  - Relative silence, a sudden quiet inside established tension, carries the power, while absolute silence is unnatural.
  - "Jarring jolts" are hits and whooshes. She recommends them even with no visual cause, to keep players on edge; FrontRooms forbids exactly that.
  - "Drones of dread" are long low tones that imply something is wrong.
  - She cites a film sound designer: dropping music into silence often pulls the audience out, and drones and winds that come and go work better. So FrontRooms' quiet should keep its room tone. Digital zero stays the catch's alone.
- **Jason Graves on Dead Space** [GS70-GS72]: aleatoric strings and pitchless woodwinds, recorded section by section into four layers. He studied walkthrough footage without music and left space in the music so the effects could cut through.

### 5.2 Case studies

| Game | What its music does | Lesson for FrontRooms |
|---|---|---|
| **LIMBO / INSIDE** (Martin Stig Andersen) [GS1, GS42-GS45] | Sound design as music. Naturalistic sound turned abstract and musical hits harder than a background score, and environment-made "music" is more acceptable. INSIDE ran synths through a human skull so they would not read as synths. The game listens to the music: a heartbeat is a puzzle's metronome, the shockwave keeps its cycle through death. The pig chase has no music. LIMBO never normalises: every sound sits at its expected in-game maximum. Its footsteps fade with continuous movement (about 15 dB of passive mixing). | The building's own sounds can be the score, and one person or system should own sound and music together. Caution: LIMBO's habit of bringing an approaching obstacle forward before it appears is a proximity tell, fine for static hazards and wrong for the Relay. |
| **Alien: Isolation** (Creative Assembly) [GS4-GS8, GS46-GS48] | Music by The Flight and Christian Henson on Goldsmith's material: "quite a lot of silence with little bits of music". In-game layers rise as a threat closes or becomes aware (Stealth, Threat and an obstructed-distance parameter, SEEN). The team deliberately did not tie music straight to the alien's distance, because it would give its position away; a reviewer reports stings with nothing near (SEEN). Ambiguous noises that could be the alien are layered into the station's groans. A critic argues the dense, constant station sound becomes familiar and inert over a long game. | Loosen the coupling another way. FrontRooms may not cry wolf, so the score carries no proximity information at all. The constant 120 Hz hum risks going inert: it needs rooms where it fails or is absent. |
| **Dead Space (2008)** (Don Veca, Jason Graves) [GS9, GS13] | Fear emitters are designer-placed spheres, most often on enemies, that drive four layered music streams, ambience, reverb and mix by the player's distance. A "creepy ambi-patch" moves small sounds around the listener. Extreme loud/soft contrast; the near-silent zero-G section. Veca: music is "just sound design with a lot more rules". | Music by proximity is a monster radar through walls: the opposite of FrontRooms' rule. The contrast and silence lessons carry. |
| **Dead Space (2023)** (EA Motive) [GS10, GS11, GS49, GS50] | An Intensity Director with about 350 events and intensity curves, peaks and valleys. A.L.I.V.E. drives Isaac's heart and breathing from adrenaline, injury and exertion, and his lines come in regular, tired and injured deliveries. | A body layer driven by what the player really did is honest. FrontRooms' heartbeat already works that way. |
| **Amnesia: The Dark Descent / The Bunker, SOMA** (Frictional) [GS21-GS26] | In The Dark Descent every enemy carries danger, search and attack music: the player reads its state, and no music reads as safe. Thomas Grip: players learn and exploit explicit systems; cutting the jump scares to a few spaced ones made the study scarier; "In horror, less is often more." The Bunker ties a Shepard tone to the generator: it plays only while the generator runs and seems to fall forever as the fuel goes, barely audible. Flickering lights near the Stalker signal it. SOMA: sound given room to "breathe and live"; room-sized real recordings instead of added reverb. | A building tone that is honest about a real state (power, time) is the model for FrontRooms' hum. Monster-state music is what FrontRooms removed. |
| **Silent Hill 2** (Akira Yamaoka) [GS14-GS18] | One person makes all the music and effects. The radio's static warns of nearby enemies, a deliberate 2D proximity signal. Sound placed ahead of the image builds anxiety; after it, comfort. White noise under gaps; "lack of sound impresses people more than beautiful music". | The static is the contrast case: an honest radar that FrontRooms chose not to have. |
| **Resident Evil 7 / Village** (Capcom: Wataru Hachisako, Akiyuki Morimoto) [GS36-GS40, GS87] | Musique concrète, so the music feels inside the world; identity by timbre, not melody. "Music atmos" bridges everyday and frightening scenes. Music kept to a level that only conveys atmosphere. Early RE used music to say the coast was clear; in RE7 quiet means danger. The routine ambience (electrical hum, wind, the player's clothes and steps) is built so that disruptions are noticed. Village's 3D audio lets you hear a new enemy before you see it; a peaceful melody plays in the safe room. Village sorts its music into combat and event music, stage-prop music (TV and radio, in the world), title and inventory music, and "atmosphere music" between music and environment. | The nearest model for FrontRooms: a routine hum bed, sparse music inside the world, melody only where it is safe. |
| **The Last of Us (2013) / Part II (2020)** (Naughty Dog) [MX16, GS27-GS31] | Music used judiciously, inspired by No Country for Old Men; stems move with how long the player stays; "relatively low-key" action music. Part II's combat music (Mac Quayle) is "relentless tension". Brutality and horror kept as separate musical tones. Sound designers blew into pipes and added arrangements to Santaolalla's pieces. Stalkers go silent and do not show in Listen Mode, so the threat is present and unheard. | Silence that is honest (no information) is a tool; a fake cue is not. |
| **Hellblade** (Ninja Theory: David García) [GS32-GS35] | Binaural voices recorded around a dummy head are narrative, score and combat warning at once: players listen to the voices and the enemies' sounds. García was also co-composer. Best on headphones only, and the design can exclude players who hear less well. | The warning lives inside the fiction. Binaural alone fails FrontRooms' phone and laptop speakers. |
| **Control** (Remedy: Petri Alanko, Martin Stig Andersen) [GS51-GS53, GS57] | In-game music is stitched from thousands of small assets by rules in Wwise, "the game becomes the composer", driven by parameters such as health and the number of enemies. The Hiss's six-note motif bends out of tune as if near a strong gravity (corruption audible in the music). Music should never underline on-screen action. The chant fills the corridors but does not mean danger. | Detuning as meaning is exactly FrontRooms' grammar: the hum's beating is the danger cue, so a score must never detune by accident. |
| **Returnal** (Housemarque, Bobby Krlic) [GS40, GS41, GS54] | Each biome has a bed from which combat and in-biome shifts grow. Krlic chose to "accent the threat that surrounds her". Unseen enemies get a higher mix priority than visible ones; higher-priority threats duck lower ones. Couthier: the brain is the bottleneck, and fewer than five sounds can saturate understanding. | Priority by threat and meaning, and about five readable streams at most. |

### 5.3 Music as a radar (the contrast cases)

Some games make music a deliberate threat radar. They show what players learn from it.

- **Left 4 Dead (Valve)** [GS61-GS64]:
  - Music was made part of gameplay: a player who turns it down struggles more, and Valve's playtests found players did better with sound on.
  - The horde music has three layers: drums say a horde attacks, a collage's volume tracks the horde's proximity and size, and a synth answers the player's damage.
  - Each special infected has its own musical tell. The Witch's tune plays before you hear her sobbing, so players learn to switch the flashlight off when the music starts. Each player hears music for their own situation.
  - A large orchestral score was tried and dropped: it clashed with the weapons and zombies.
  - The Screamer was cut because players could not read it.
- **Dead by Daylight (Behaviour)** [GS65, GS66]:
  - The Terror Radius is a heartbeat plus music layers, one for each third of the radius, far to near. Chase music replaces the nearest layer in a chase.
  - Some killers are Undetectable, so silence is not safety. Others cast a Fake Terror Radius that sounds identical: the signal lies on purpose, as a killer's power.
  - The composers write around the heartbeat: the gameplay cue owns its slot and the music fits it.
- **Silent Hill 2's static** grows louder near enemies [GS14, GS15]. The 2024 remake keeps it silent for some enemies, a lie by omission, and offers an on-screen Radio State Indicator [GS74, GS75].
- **Amnesia: The Dark Descent** plays danger, search and attack music per enemy [GS24]. **Dead Space's** fear emitters drive four music layers by distance [GS13]. Dead Space's own sound designer says sound there often signals nothing, sometimes a scare and sometimes no warning: false alarms are part of the design [GS82].
- **Jaws** shows the honest version: Williams "plays fair", using the theme only when the shark is truly there. The film then saves the shark's one unannounced arrival for the climax [FM24-FM26].
- **A Quiet Place's own monster music** was a rising pulse "almost like an emergency beacon" (SEEN) [FM36]: a proximity signal, even in the film that removed the security blanket of music.
- **Transdiegetic sound** is Kristine Jørgensen's term for non-diegetic sound, such as a score, that passes game information to the player (SEEN) [GS86]. Once players learn that a score carries information, it becomes part of the interface.
- **What players learn**: music on = danger, music off = safe. RE7's audio director turned this round on purpose, so that in RE7 quiet means danger [GS37]. Frictional's warning applies: once players learn a system they optimise it, and the fear drains [GS22, GS23].
- **FrontRooms' place in this map**: FrontRooms has one honest signal per fact. The lock-on chime means seen; the body sound and the bed mean a chase. The path-based beat follows the stage, like the lamps. Nothing else is allowed to carry threat information. A score must therefore be built so it cannot be read as a radar.

## 6. What it means in FMOD here (FMOD Studio 2.03.15, the scripted project)

| Need | FMOD tool [source] | FrontRooms today | What would change |
|---|---|---|---|
| Mix states (pause, close-up, chase, hiding) | Snapshots: overriding or blending, priority by browser order, intensity with AHDSR, started from code (`snapshot:/…`) or from an event's timeline [MX12] | Code: `Bus.setPaused` and `Bus.setVolume` in `FrontRoomsSoundDirector` (pause, EXAMINE and reader, catch); `FrontRoomsScreenSound.DuckDb` [FR3] | `fmod_builder.js` learns to create snapshots from a `SPEC["snapshots"]` list. The director starts and stops snapshot instances. Pausing a bus stays in code, because a snapshot cannot pause. |
| A snapshot tied to a sound (the breath-hold after the chime) | A snapshot instrument on the event's timeline [MX12] | – | A snapshot instrument on `Relay/LockOn`, so the mix moves exactly with the sound. NRT renders hear it. |
| The Relay keeps the floor | A Sidechain effect on the Relay bus. Sidechain modulators on other buses' volumes, bus to bus, lower only, with attack, release and a threshold ribbon. A Spectral Sidechain (2.03) ducks one band only [MX14, MX15, MX25, MX26] | – | A Sidechain on `bus:/SFX/Relay`; modulators on AMB, Screen and Music. Its threshold sits above the room tone, so nothing moves until the Relay is clearly heard. |
| Small-speaker and night ranges | Compressor (threshold, ratio, attack, release) and Multiband Dynamics (2.03) on the master; a Limiter (ceiling −12 to 0 dB, sample peak) [MX14, MX26] | Master Limiter, ceiling −1 dB [FR2] | A RANGE snapshot scopes the master compressor, a low cut and bus offsets. The limiter ceiling drops to about −1.5 dB so that the true peak stays ≤ −1 dBTP (checked, not assumed). |
| Player volume sliders | VCAs, meant for the settings screen. `Studio::VCA::setVolume` is linear and multiplies the authored mix, so a slider maps through a dB curve [MX12, MX13] | `VCA Music`, `VCA SFX` (SFX, Subjective, UI), `VCA Ambience`, all unused [FR2] | `FrontRoomsAudioMix.SetVolume(group, 0..1)` for the settings line's rows (M3 B); optional `VCA Relay` (RELAY 9.5's cue volume). |
| Mono | `FMOD_DSP_CHANNELMIX_OUTPUTGROUPING_ALLMONO`. A speaker-mode change needs a re-init, and in mono speaker mode each channel plays "at unity", so a mono sum can run up to 6 dB hotter than the −3 dB downmix table. Or a mix matrix on the master channel group [MX21, MX22, MX23, MX32] | – | A Channel Mix on the master, bypassed unless MONO is on (to test once). On iOS the system's Mono Audio already sums, and `UIAccessibility.isMonoAudioEnabled` can preset the row [AC10]. |
| Measuring loudness | Studio's Loudness Meter effect (authoring only; bypassed at no cost when not live-connected) [MX14]. The Core DSP `FMOD_DSP_TYPE_LOUDNESS_METER`: momentary, short-term, integrated, 10th and 95th percentiles, max true peak [MX21, FR12] | `fmod_check.py render` writes WAVs (NRT). ffmpeg `ebur128` measures them [FR10] | `fmod_check.py loudness` (20_design §3). |
| Music transitions on bars (if a score is built) | Tempo markers, quantised transition and magnet regions, transition timelines [MX18, MX19] | `Music/Title` has a 92 BPM marker and two named rooms [FR2] | Entries on the event's frame; only exits wait for a bar. |
| Knowing the output device | `System::getDriverInfo` (the device's name) and the `DEVICELISTCHANGED` callback [FR12] | – | Lets RANGE follow headphones in and out (D2 C), to be tested on Mac, iPhone and iPad. |

Two cautions from the docs:
- **Blending and −∞.** A property sent to −∞ dB by a lower-priority snapshot cannot be brought back by a higher blending one [MX12]. The catch's hard cut stays code (stop all), not a snapshot.
- **Mobile output rate.** FMOD's docs give 24 kHz as the default mixer rate on mobile, to save CPU [MX22].
  - FrontRooms' iOS platform entry in `FMODStudioSettings.asset` inherits Default and leaves SampleRate at 0. `RuntimeManager` passes that 0 to `setSoftwareFormat`, so FMOD's own default applies.
  - If that default is 24 kHz on iPhone and iPad, nothing above 12 kHz exists there, for example the TV's 15.7 kHz whine.
  - One check settles it: `getSoftwareFormat` on a device build. It is a parity question for the sound line, not a mix decision.

## 7. What this means for FrontRooms (each lesson feeds a decision in 20_design)

1. **Mix by meaning, not by loudness** (→ D4).
   - HDR makes loud mean important [MX6, MX2]. That suits a war game.
   - Naughty Dog dropped HDR for horror, because quiet sounds made easier to hear are less frightening [MX16]. Returnal ranks the unseen threat above the visible one [GS40, GS41].
   - The Relay is rarely the loudest sound, but it is always the most important. Give it the floor through ducking keyed to it, not through a loudness window.
2. **Two and a half of a kind; about five in all** (→ D7).
   - Murch's law [FM1] and Couthier's remark that fewer than five sounds can saturate understanding [GS41] say the same thing.
   - FrontRooms already runs two streams of steps, the player's and the Relay's. A third step-like layer would turn the Relay's steps into texture: low drums or pulses in a score, or a busy Foley bed.
   - Across the spectrum the budget is about five streams: the room (warm), the player's body (cool), the Relay (yellow), at most one musical layer (red), and the UI or captions' sounds. Each change of state should take something away, not only add.
3. **One element leads at a time** (→ D3, D4, D7).
   - Thom's baton [FM3, FM4] and Chernobyl's collision, where score and sound design got the same brief and stems had to be pulled at the final mix [FM21], point the same way.
   - In a chase the Relay's body sound and steps lead; any musical layer steps back.
4. **Quiet before loud, and silence on a slope** (→ D3, D6).
   - Lievsay: "you have to be quiet before you are loud" [FM18]. Murch: approach silence on a slope and leave one thin sound standing [FM1]. In A Quiet Place digital zero comes three times and shocks [FM6].
   - FrontRooms has its zero already: the catch cuts to silence and the tinnitus. Its thin sound is the hum.
   - The lock-on's 1.1 s gap before a chase is a natural place for a slope.
5. **Horror scores that work stay sparse and live inside the world** (→ D5, D6).
   - Examples: No Country (about 16 minutes, tones tuned to a fridge's 60 Hz) [FM16]; RE7 (musique concrète, atmosphere only) [GS36-GS39]; Alien: Isolation ("quite a lot of silence") [GS7]; LIMBO and INSIDE (sound as music) [GS42-GS45]; Chernobyl (the building as an instrument) [FM19, FM20]; The Bunker (a generator tone honest about the fuel) [GS25].
   - FrontRooms' 120 Hz ballast is a ready instrument [FR6], but a constant hum goes inert [GS47]. It has to fail, thin out and fall silent in places.
6. **Music that tracks the monster becomes a radar, and players learn it** (→ D6, D7).
   - Examples: Amnesia's danger, search and attack music [GS24]; Dead Space's fear emitters [GS13]; Silent Hill's static [GS14, GS15]; Jaws' tempo [FM26]; Left 4 Dead and Dead by Daylight (§5.3); and early Resident Evil, whose music said the coast was clear [GS37].
   - Alien: Isolation loosened the link by refusing distance and, a reviewer says, by crying wolf [GS5, GS46]. FrontRooms forbids crying wolf, so its score must carry no proximity information at all.
   - The one honest exception is a signal that plays only when its fact is true: Williams "plays fair" [FM24], and so do FrontRooms' lock-on chime and chase bed.
7. **Detuning, beating and pitch bends are words in FrontRooms' language** (→ D7).
   - The hum's 1.5 Hz beating is the danger cue [FR2, FR11]. The burst's groan bends the hum flat [FR1]. Control uses detuning as corruption [GS52].
   - So any music must sit exactly on the hum's 60 Hz grid, or it says "danger" by accident.
8. **Loudness per platform** (→ D1).
   - ASWG-R001: home −24 ±2, portable −18 ±2, ≤ −1 dBTP, 30 minutes or more of representative play, LRA ≤ 20 LU [LD9-LD12].
   - FrontRooms' films sit 6-7 LU under home and 12-13 LU under portable [FR9], and the true peak already crosses −1 dBTP [FR10].
   - Raise the quiet more than the loud (A Quiet Place's home mix [FM9]). Limit true peaks, not sample peaks [LD26].
9. **Small speakers need their own range** (→ D2).
   - Phone speakers barely play below 300-800 Hz [LD28-LD31], and our phone band loses 9-16 LU of the steps and the room [FR10].
   - Lower the LRA for mobile [LD15]. Make a Small Speakers mode [AC1]. Recommend a range from the device [GS41].
10. **FMOD has every tool, if it is used as designed** (→ D3, D4, D8, and the check in 20_design §3).
    - Snapshots: overriding or blending, priority, intensity and AHDSR, snapshot instruments [MX12]. Sidechain and spectral-sidechain modulators, bus to bus [MX15, MX25, MX26]. VCAs for the settings sliders [MX12, MX13]. Multiband Dynamics [MX26].
    - A runtime LUFS and true-peak meter in the Core API [MX21] is already in our FMOD 2.03.15 wrapper [FR12].
11. **Player control is expected** (→ D2, D8).
    - Separate volumes for music, active effects and ambient effects (XAG 105) [AC8]. A mono toggle [AC6, AC8]. Captions for every important sound, with direction for off-screen sources (XAG 104) [AC9].
    - Make sound and music for key events distinct from each other (GAG) [AC5].
    - Dynamic-range presets (Battlefield, Returnal) [AC1, GS41]. A tinnitus slider (Battlefield 6) [AC3]. A cue-volume slider and a glossary of every cue (The Last of Us Part II) [AC4].
    - On iOS the system's Mono Audio and Closed Captions settings can be read [AC10, AC11].
12. **Score and sound design merge when one hand or one palette owns both** (→ D5, D6).
    - Examples: Yamaoka [GS17]; Andersen [GS42, GS51]; Veca's "music is really just sound design with a lot more rules" [GS13]; Zimmer and King [FM12-FM14]; Burwell and Lievsay [FM16]; Hellblade's García [GS33, GS35]; Naughty Dog's sound designers adding to Santaolalla's pieces [GS31].
    - For FrontRooms: 声音设计 owns both, and the material is the building.
