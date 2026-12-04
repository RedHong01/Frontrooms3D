# 40 · The phone's first floors: map, warning, charger, dock

*Owner: 教程设计 (line `tutorial`). Status 2026-12-03: PLAN. 关卡设计's part (the set, the plan store, outlets, noises, playtest rows) landed at 21:47 and stays inert until 交互设计's phone lands (§9); the rest is not built. Asked by 系统设计 (local_2f2d0b2b) on Red's word of 2026-12-03 in 系统设计's chat: "目前这些决定，我认为你应该调起对应的子对话，比如说游戏视觉等来处理对应的决定。根绝决定的类别分类，然后做对应的research，结束之后开始执行". The phone's design is 系统设计's spec `../../system_design/player_phone.md` (A64–A73, Red "全部按推荐"); its code surface is 交互设计's `../interaction/phone/CONTRACT.md` (sha1 16de381d) and `../interaction/phone/20_design.md`. This file adds only the teaching: what the player meets, in what order, and why. Every number marked ESTIMATE or "start value" is for the playtest to settle. Sources: `SOURCES.md` T72 onward.*

## 0. The short version

- **Four beats.** (1) The map wakes at the forced plan read in floor 1's reception. (2) The first low-battery warning, usually on B1. (3) The charging set. (4) The first dock.
- **Floor 1 after the reception lasts seconds.** The EXIT stands 4 cells (12 m) north of the reception's north door, about 4 s at walking speed (3.2 m/s, `FrontRooms3DGame.cs:409`). The stair key hangs in the reception, and the stair door locks behind the player (C22). A first-timer raises the phone for perhaps 10–30 s on floor 1 (ESTIMATE). From a half charge the first warning (at 90 s of raised time) therefore comes on B1, not on floor 1.
- **So A75's floor-1 office does not teach the order it was chosen for.** The few players who explore floor 1 find the set before any need. The rest walk to the lit EXIT, never see the set, and lose it for the run, because floor 1 cannot be re-entered.
- **A75, settled by 关卡设计 on 12-03 with these numbers** (`../outlets/10_spec.md` §10.1). Red can overrule; systems.json still lists A75 as open:
  - **The set lies on the counter of the first station below LEVEL 0** (B1's, where a station fits), in the spot of the station's empty radio charger, plugged into the station's outlet. Any later station holds one while the player has none. The reception keeps only its empty radio charger, which shows the cradle's look before it matters.
  - **Start about half:** 105 s of raised time (4 segments, the top one part-used), so the first segment goes out within the first 15 s of looking.
  - **Stairwells charge:** one outlet inside each stairwell, for a safe dock (A27). It is not beside the landing's plan copy, as this line first proposed: that copy hangs outside, where the Relay can reach (关卡设计's correction).
- **What that buys.** Every B-floor station holds its floor's key, so the set is on the path every player walks, and nobody loses charging. Heavy users, Red's own case ("如果一直拿出来保持查看的话"), meet the warning on B1 shortly before the station and find power there. The first dock usually falls inside A40's onboarding window or in the next stairwell, so it is rehearsed while safe.
- **What the research adds (§2).** A one-time pick-up behind a one-way door is the classic "essential but unobtainable item" (Adams, T98; Gilbert, T95), and FNaF: Security Breach had to patch players leaving its security area without the flashlight (T90). Period rapid chargers lit red while fast and green at the switch to trickle (Motorola, 1988–91, T84), so beat 4's lamps are the period's own; two lamps rather than one keep the change readable without colour (XAG 103). `LOW BATTERY` is a period word (T79). In horror, flicker reads as a monster, so the battery's one flicker always comes with its beep and its word (T102).
- **Text the player sees** comes only in player-opened close-ups, crosshair prompts, and the phone's own screen while raised. No pop-ups, no camera moves except a first take's hand-off close-up, and nothing that varies with the Relay.

## 1. What the phone has to teach

| # | Lesson | Taught by | When |
|---|---|---|---|
| P1 | One input raises and lowers the phone (Tab · RB · the phone button) | The input in the read close-up's prompt row (beat 1); the touch button's word; the title and pause legend (交互设计) | Reception |
| P2 | The map holds the plans you read and the rooms you walk; the room you stand in is lit | The transfer at the read: the paper plan, then the same plan on the phone (beat 1); `NO PLAN STORED` before it | Reception |
| P3 | Phone up, hands busy: slow walk, no run, no USE in the world | Walking to the door key with the phone up: no prompt until it comes down (交互设计 D3) | Reception |
| P4 | Looking costs charge, shown as 8 segments on the phone | A segment going out during the first raises (start value 105 s) | Reception to B1 |
| P5 | The last segment warns once: a backlight flicker and a beep; the beep carries a few metres | The warning itself, then `LOW BATTERY` on the status line; the charger card says the beep carries | B1, usually |
| P6 | At zero the screen dies, and nothing stored is lost | The dead screen; the map back after a dock | Any time |
| P7 | The charging set makes every outlet a charger | The set at the station; `NO CHARGER` at an outlet before it, `E · CHARGE PHONE` after it | B1's station |
| P8 | Docking: fast to about three quarters, then slow; unusable while docked; grab at any time; it clicks and hums | The first dock: segments climbing on the docked phone, the cradle lamp red then green | B1's station or the next stairwell |
| P9 | The stairwell is a safe place to charge | The outlet inside each stairwell | Each stairwell |

P1 to P3 happen in the reception, the one room where no hunter can come (A40 counts from the unlock). P4 to P8 happen on B1 for most players. Notes and Documents get their first entry from the charger card (beat 3), so the Notes strike-through is first seen at the first dock (beat 4).

## 2. What the research says

### 2.1 A map that arrives from a fixed object
- The strongest precedent for a map that does not overreach is a blank map filled by fixed sources in the world: Alien: Isolation's map terminals, Breath of the Wild's towers, Gone Home's rooms (`research_notes/游戏内 随身智能设备 界面调研/era_fit_1990_devices.md` §inferences). FrontRooms' wall plans are that source, and the forced read is the first one.
- How the first transfer is staged (round A). Firewatch is the closest match: looking at the map printed on a supply cache's lid updates Henry's own map, with no card and no cutscene (T86). Super Metroid's map computer loads the area, and the map is a screen the player opens; nothing opens it for them (T87). Breath of the Wild leads Link to a pedestal and prints "Regional map extracted." (T88): the staging and text FrontRooms' rules exclude.
- Each precedent pays off twice: something visible at the object, and a map that is visibly partial afterwards (Super Metroid leaves hidden rooms blank). The phone does the same: it stores only what the plan prints, and the rest stays blank until walked (CONTRACT §4, `StorePlan`, `EnterRoom`). Beat 1.1's visible change at the object is the prompt row.

### 2.2 Devices handed over at the start, and the first raise
- Dark Deception (T72): the 12-03 phone report's notes describe a tablet handed over in Chapter 1 that a player could raise early. Round A could not confirm it (the wiki names a shard radar), so this line no longer leans on it.
- FNaF: Security Breach: Gregory takes his flashlight from a Freddy-head wall charging fixture at the Daycare security desk, so the charger is met at the moment the device is (T73). Its patch 1.05 (Feb 2022) fixed players leaving the security area without the flashlight, and added an instruction card for the watch's cameras "to further encourage using cameras" (T90; T74). An optional pick-up at a desk that the floor depends on had to be patched: the same risk A75's floor-1 office carries.
- Alien: Isolation hands its motion tracker over while the player is still safe, one step before the first hostile androids, and raising it blurs the room (T91). That is the order §3.2 C aims for: B1's station usually falls inside A40's window, one step before the first hunt.
- FrontRooms cannot raise the phone by itself (no camera moves, no pop-ups), so the first raise has to be the player's, at a moment that makes it obvious: the transfer at the read (§4 beat 1). Super Metroid's map, too, is opened only by the player (T87).

### 2.3 First low-battery warnings
- SCP – Containment Breach flashes `WARNING: LOW BATTERY` on its night-vision goggles at a tenth of charge, and the S-NAV map draws only while charge remains (T75).
- Vanilla Lethal Company appears to go from lit to dead with no warning (round B could not prove it either way); at least three mods add flicker or fading (T76). Players want warning before zero.
- Few horror games give one sharp first warning (round B). Amnesia's lantern only dims below a set oil level, then goes out with a sound; a hint appears only when the player tries to relight it with no oil (T100), the same shape as `NO CHARGER`. FNaF teaches power in the Night 1 call ("Gotta conserve power.") and has no separate low-power alarm (T101). One device-native cue at the last segment is period-true and fills a real gap.
- In horror, flicker often means a monster is near: Phasmophobia's flashlight never runs out, and its flicker means a hunt (T102). So the battery's flicker stays on the phone's own backlight, once, always with the beep and `LOW BATTERY`, and reads as the battery, never as a threat (rule 11).
- (Period device wording and lamps: §2.7.)

### 2.4 Chargers and first docks
- Half-Life's wall charger feeds only while use is held and stops a quarter-second after release; Security Breach's flashlight stations fill a circle while interact is held and keep a partial charge (T77, T73).
- Lethal Company's one ship coil fills an item in seconds, so its cost is the trip back (T76). FrontRooms' outlets are everywhere, so its cost is the time, the exposure and the noise at the outlet (A68).
- In 1990, rapid chargers stopped short of full and then trickled, and came as drop-in desktop pockets; a six-pocket gang charger stood in security and police squad rooms (T78). A cradle that fills fast, then slow, is period-true, and a security station is where such a charger lived.
- Half-Life's training course hurts the player with a fall, then teaches the health charger, and a spent charger dims: need first, then the charger, with its state shown on the object (T92). Half-Life 2 has Kleiner say where to charge (T93). FrontRooms has no ally voice, so the set's card and the outlet prompt carry it.
- A silent charger gets missed: a Prima Games writer assumed Lethal Company's dead gear had to be bought again and had no idea the coil was on the wall (T94). The set lies where the player already stands, beside the floor key.

### 2.5 Teaching at the point of need, and rehearsing once in safety
- This line's own rules (`01_research.md` §7): R2, rehearse the loop once, small and safe, before the Relay can hunt; R5, lock before key, so the solution has a purpose when it comes; R9, verbs may get a one-time prompt, direction never gets text.
- R2 and R5 pull apart here. A set handed over in the first room is safe to rehearse but comes before any need. A set found after the warning has a purpose but may be met in danger. The station on B1 satisfies both for most players: the need arrives near it, and A40's window usually still runs (§3).
- Round A backs R5. Ron Gilbert (1989) calls a solution met before its problem a backwards puzzle: let the player find the crevice before the rope (T95). Ernest Adams: Jak II taught the hover-board hours before it was needed, and a skill should be learned shortly before its use (T96). Daniel Cook: a skill with nothing worth using it on burns out (T97). A CHI 2012 study found teaching at the moment of need helped only the complex game (T99, search only). The phone has few verbs, so a verb prompt at the moment of need plus the card is likely enough.
- What it means for the set. For heavy users (Red's case) the warning comes before the set: Gilbert's order. For typical and light users the set comes first, a mild backwards puzzle. Three things blunt it. The drain is already seen: a segment goes out within 15 s of the first raise (P4). The set lies beside the key the player must take, so it is taken without needing a reason. Its use is right there: it is staged plugged in, and its note stays in Notes until the first dock. The playtest checks it (§7), and the start value is the dial (§3.2).

### 2.6 Missable unlocks behind one-way progress
- Floor 1's stair door locks behind the player (C22), so anything left on floor 1 is gone for the run.
- Gilbert: never require an item the player cannot go back for; give it a use where it is found (T95). Adams calls these Essential but Unobtainable Items, names one-way doors as their cause, and gives "once taken, never dropped" as one safeguard (T98). Security Breach patched exactly this case (T90). Hollow Knight keeps a second source for its missable map, a letter and then the shop; its humming and the letter were added after playtests (T89).
- §3.2 C follows them: the set has a use where it lies (its own outlet), a second copy waits at every later station while none is held, and once taken it is kept for the run.

### 2.7 Added from the 12-03 research round

**Period low-battery cues** (round B, T79–T83).
- Period devices warned with a short word on their own screen, shown with a short tone, and had a second, final stage before they switched off. The Psion Organiser II showed `LOW BATTERY` for a few seconds, then switched off (T79). The Nokia 121 (announced Dec 1992) showed `BATTERY LOW` with a tone, then `RECHARGE BATTERY`, and switched off within 10 s (T80). A Motorola radio of about 1991 chirped twice and repeated every 20 minutes (T81).
- So the warning's form is period-true: one word on the status line and one beep. `LOW BATTERY` is itself a period word.
- Real repeats came minutes apart. The last segment lasts only 30 s of raised time, so one beep per crossing is the compressed equivalent, and the label that stays on does the repeat's job.
- A second stage helps here for a reason of our own: A73's phone events make the screen misbehave on purpose, so a screen that simply goes dark can read as a scare. A last word before dark says it is the battery (proposal, PH4).
- No period device flickered its backlight as a warning. Lamps dimmed (the Game Boy's power light, T82) or blinked (the Atari Lynx II, 1991, T83). The flicker is a stylisation. STEADY WARNING's smooth dim is the more period-true of the two.

**Period chargers** (round B, T80, T84, T85).
- Rapid drop-in chargers of 1988–91 lit a red CHARGING lamp in rapid mode and a green COMPLETE lamp the moment they dropped to trickle (Motorola NTN4633: service bulletin 9/1988, manual 1991, T84). A mid-1990s Motorola manual says rapid charging "halts prior to reaching full charge" and then trickles: red for rapid, green for trickle (T85).
- Beat 4.1's lamps, red while fast and green from 75 % while the slow top-up runs, are therefore the period's own convention, down to the two separate lamps. "Green but not yet full" is authentic, not a bug.
- Flashing meant waiting (T85) or, on later chargers, a fault (search summaries in the notes). It never meant normal charging, so the lamps stay steady.
- The Nokia 121's own battery bars scrolled while it sat in the desk charger and stood still when full (T80). This is a device-native "still filling" cue. On our docked phone it keeps the slow 30 s per segment from looking stuck (beat 4.1, PH4).
- No period charger was found to beep at the switch to trickle, so ours stays silent at 75 %: the lamps say it.

**Precedents for the beats** (round A, T86–T99) are folded into §2.1, §2.2, §2.4, §2.5 and §2.6. Round B's games and accessibility guidance (T100–T105) are in §2.3 and §8.

## 3. Floor 1 is a minute long: timing and A75

### 3.1 A first-timer's raised time (ESTIMATE, for the playtest to measure)

Walking 3.2 m/s; slow walk with the phone up about 1.4 m/s (touch `SlowSpeedShare` .45; desktop similar, ESTIMATE). Close-ups pause the world, so no drain and no A40 clock while reading.

| Stretch | Time | Raised: light / typical / heavy |
|---|---|---|
| Reception before the read | 20–40 s | 0 / 0 / 5 s (`NO PLAN STORED`) |
| The read (close-up, paused) | 5–15 s | — |
| Reception after the read: door key, doors, stair key | 20–40 s | 0 / 10 / 15 s |
| Floor 1, north door to the EXIT (12 m) | 4–8 s | 0 / 3 / 8 s |
| Stairwell: the B1 plan copy (paused), the stairs | 10–20 s | 5 / 8 / 12 s |
| B1, arrival door to the station (10–20 cells, BS1) | 30–90 s | 10 / 30 / 55 s |
| **Raised at B1's station** | | **15 / 51 / 95 s** |

- From 120 s (A75's half): warning at 90 s raised, zero at 120 s. The heavy user is warned just before B1's station; the typical user after it, on the way to B1's EXIT or on B2.
- From 105 s (recommended): warning at 75 s, zero at 105 s. The heavy user is warned midway to B1's station; the typical user soon after it.
- A40: the first send waits 180 s of game time from the reception unlock (`FrontRooms3DGame.Reception.cs` `OnboardingClock`) and keeps C32's gentle arrival on B1 if the player has left floor 1. The player reaches B1's station about 50–120 s after the unlock (ESTIMATE), usually inside the window.

### 3.2 Where the set lies, as the player feels it

| | **A · A75 as recommended: an office near floor 1's security station, off the arrows** | **B · The reception counter** | **C · The first B-floor station's counter (recommended)** |
|---|---|---|---|
| Who finds it | Only players who explore floor 1 before taking the stairs | Everyone who looks at the counter; some skip an object they do not need yet | Everyone: it lies beside the floor key every B-floor player must take |
| When | In the first two minutes, before any need | In the first minute, with the plan and both keys | Near the first warning for heavy users; before it for the rest |
| The order learned | Set, then warning (explorers); nothing (the rest) | Set, then warning | Warning, then set (heavy users, Red's case); set, then warning (the rest) |
| If missed | Lost for the run: floor 1 cannot be re-entered (C22) | Lost for the run, as A | Waits on the next station (any later station holds one while the player has none) |
| Safety of the first dock | Safe (A40) but without a reason to dock | Safe, without a reason | Usually inside A40's window; else the next stairwell (A27) |
| First room's load | Unchanged | A fourth pick-up beside the plan and two keys | Unchanged |
| Red's words "在office/security区域找到" | Yes | Yes (security counter) | Yes (every station is a security post) |
| Cost (ESTIMATE) | One placement on floor 1 | One spot | One spot per station, reusing each station's radio-charger spot; a rule "only while the player has none" |

**Recommended: C.** It keeps A75's own aim, that drain, warning and charging come in that order, on the floor where the warning really falls; it keeps the reception's first minute as it is (one lesson at a time); and a missed set is never fatal.

Its honest costs:
- A B floor with no station fit plays as A35, so there the set waits for the next station.
- Once A40's window is over, taking a B-floor key calls the Relay to that station (A14), so a dock right there can be exposed. That is A68's intended cost, and W1's lamps warn first.
- B1's station is found by the TV and the arrows (A20), so "finding" the set is the station's own search rather than a separate detour.

**Start value.** Half, as A75 says, set to 105 s rather than 120 s. At 105 s the top segment is half used, so a segment goes out within the first 15 s of raised time and the player sees that looking costs before leaving the reception. On §3.1's estimates, heavy users are warned about 20 s of raised time before B1's station, and typical users about 25 s after it. A lower start puts the warning before the set for more players (Gilbert's order, §2.5), but it costs heavy users the map before they reach the set. At 90 s, heavy users reach zero just before the station (90 s against 95 s), while typical users are still warned after it (60 s against 51 s). So 90 s is not recommended. The playtest is the dial: if typical players leave the set behind or cannot say why they took it, go lower; if heavy users reach zero before B1's station, go higher.

**Stairwells.** Yes, as A75 recommends: one outlet inside each stairwell, where nothing can come and no noise from inside is heard. This line first proposed it beside the landing's plan copy, where the player already stops to read. 关卡设计 moved it inside, because the copy hangs outside on the floor's wall, in cells the Relay can reach. That makes the stairwell the safe dock and gives each floor A75's rhythm.

**A73 follow-on.** The start value "no phone event on floor 1 before the charging set is taken" becomes "no phone event before the charging set is taken" (系统设计's to reword).

## 4. The four beats, step by step

| # | When | What the player sees and hears | What it teaches | Who builds it |
|---|---|---|---|---|
| 1.0 | Reception, any raise before the read | The map shows only the reception, lit, and `NO PLAN STORED` (交互设计 D8) | The phone knows only what you read or walk (P2) | 交互设计 · in the design |
| 1.1 | The read counts: 5 s in the plan's close-up, the same frame the door key frees and RG4's cue grows | `PlanStored(1)`. The close-up's prompt row adds the phone's input: `TAB  ·  PHONE` (pad `RB  ·  PHONE`, touch a PHONE chip). In the fiction the plan's small infrared window copies its page to the phone in hand, and only once it is read (`../narrative/97_player_phone.md` §1.4) | P1; the plan is now on the phone | 关卡设计 (store at the count), 游戏视觉 Inspect + 关卡设计's prompt row + 交互设计 (the input) · PH2, PH3 |
| 1.2 | The player presses it | The close-up shuts and the phone rises (0.35 s) on floor 1's map: the plan as printed, the red route to STAIR A, the reception lit; the status line with 4 segments and the clock in 1990 | P2: the paper and the phone hold the same plan | 交互设计 · PH3 |
| 1.3 | The player walks to the door key with the phone up | No prompt on the key until the phone comes down (phone up, hands busy) | P3, in the safest room | 交互设计 D3 · in the design |
| 2.0 | Every raise | Segments go out while raised; from 105 s the first within 15 s (`SegmentLost`) | P4 | 交互设计; 系统设计's start value · PH11 |
| 2.1 | Entering the last segment (always while raised) | One backlight flicker (with STEADY WARNING one smooth dim) and one beep (6 m, +1, posted by 关卡设计). From then until docked the status line shows `LOW BATTERY` beside the last segment | P5 | 交互设计 (flicker, label PH4), 关卡设计 (noise), 声音设计 later (beep) |
| 2.2 | Zero | The screen goes dark; raising it costs nothing; everything stored stays. In the last 5 s of raised charge the status line's word changes to `RECHARGE` (signed by 叙事设计), text only, so the dark screen reads as the battery and not as an A73 event (§2.7) | P6 | 交互设计 · in the design; `RECHARGE` PH4 (c) |
| 3.0 | Reception, from the start | The empty radio charger on the counter (`Kit_RadioCharger`, live today) shows a period drop-in charger | The cradle's look, before it matters | Live |
| 3.1 | Before the set, aiming at an outlet within reach (lowered) | `NO CHARGER`, a Locked-style refusal: no eye, E swallowed | Lock before key (R5): outlets need something | 关卡设计 (prompt), 系统设计 (grammar row) · PH6, proposal |
| 3.2 | B1's station (found by the TV and the arrows) | On the counter, in the radio charger's spot: the set, its transformer in the station's outlet, its cradle lamp lit; the floor key on its hook beside it | Where power comes from | 关卡设计 (spot, rule), 游戏视觉 (look) · PH1, PH7 |
| 3.3 | `E  ·  TAKE CHARGER` (lowered) | The first take gets the hand-off close-up: the set and its card, `HALVERSON VISITOR · CHARGER` (a reading close-up, so the world pauses; the card's text is in §5). Closing it files the card in Documents (G1) and its note in Notes: "Charge in the cradle at any wall outlet.", the card's item 1 word for word (A71: a note never concludes) | P7; Notes and Documents' first entry | 关卡设计 (`GiveCharger` and the presenter hook: built), 游戏视觉 (the close-up), 叙事设计 (the card: signed) · PH1, PH7, PH8 |
| 4.0 | After the take, aiming at any outlet within reach (lowered, not docked) | `E  ·  CHARGE PHONE` (`CanDock`) | Every outlet works now | 关卡设计 · CONTRACT §4 |
| 4.1 | E at an outlet; the first is usually the station's own | The cradle sets down, the phone drops in; a click (3 m, +1) and a hum (3 m, 0). On the docked phone the segments climb, about one every 3 s, and the segment being filled scrolls while it charges; the cradle's red lamp is lit. At 75 % (6 segments, 18 s) the red lamp goes out and the green lamp beside it lights, and the last two segments take 60 s; at full the segments stand still. Both cues are the period's own (§2.7) | P8: fast, then slow, and it is heard | 交互设计 (the docked screen, PH4), 关卡设计 (noises), 游戏视觉 (lamp, PH7) |
| 4.2 | Any time while docked | `E  ·  TAKE PHONE` on the docked phone; Tab grabs and raises; walking 2.7 m away grabs. The partial charge is kept | Leaving early is allowed | 交互设计, 关卡设计 · CONTRACT §4 |
| 4.3 | The first dock | The note "Charge in the cradle at any wall outlet." is struck through (`Records.Happened("dock")`, posted on `Docked`) | How Notes keep count | 叙事设计 (noteUse, PH8), 关卡设计 (the post in `OnPhoneDocked`, as for `key:stair:n`; §9 gap 1) |
| 4.4 | Each stairwell | An outlet inside the stairwell: a dock where nothing can come, and its click and hum reach no one (the map posts no noise from a stairwell) | P9 | 关卡设计 (built), 游戏视觉 (draws and registers the receptacle) · PH9 |

**What each beat is checked against** (CONTRACT §2–§3, sha1 16de381d; 交互设计's note of 12-03 in this line's inbox):
- 1.0: `Raised` before `PlanStored(1)`. 1.1: `PlanStored(1)`. 1.2: `RaiseStarted`, then `ScreenChanged(Map)`.
- 2.0: `SegmentLost(left)`, `Segments`. 2.1: `LowWarning`. 2.2: `Died`, `Dead`.
- 3.3: `ChargerGiven`, `HasCharger`, and `Filed(id)` for the card.
- 4.0: `CanDock`. 4.1: `Docked(point, normal)`, `Charging`, `ChargeFull`. 4.2: `Undocked(walkedAway)`. 4.3: the note struck after `Docked`.
- Notes and Documents opened: `ScreenChanged`, `ReaderChanged`. The playtest events (PH10) hang off the same events.

**If the player does otherwise.**
- Never presses the phone input in the close-up: nothing is lost. The legend, the touch button's word and every later plan's close-up offer it again.
- Takes the set before any warning: fine. The warning later only says when; the card already said how.
- Reaches zero before the set: the map goes dark; outlets answer `NO CHARGER`; the station's set brings it back.
- Skips the set on B1: the next station holds one.
- Docks and walks off at once: the phone comes with them, partly charged.

## 5. Strings and grammar rows (words signed by 叙事设计 on 12-03, `../narrative/97_player_phone.md` §3 and §5, with zh-Hans drafts there; type 平面视觉, paused)

| Where | Words | When |
|---|---|---|
| Phone map | `NO PLAN STORED` (交互设计's, keep) | No plan stored for the floor shown |
| Plan close-up, prompt row | `TAB  ·  PHONE` · `RB  ·  PHONE` · touch chip `PHONE` | Once the plan is stored, on every stored plan's close-up |
| Phone status line | `LOW BATTERY` (a period word: the Psion Organiser II's, T79) | From the warning until docked |
| Phone status line | `RECHARGE` (the period's second stage, T80; built only if 交互设计 takes PH4 c) | The last 5 s of raised charge, then dark |
| Crosshair, the set | `E  ·  TAKE CHARGER` | Lowered |
| Crosshair, an outlet | `E  ·  CHARGE PHONE` | `CanDock` |
| Crosshair, an outlet | `NO CHARGER` (the words signed; the row waits on PH6) | No charger yet, lowered; refusal like `LOCKED` |
| Crosshair, the docked phone | `E  ·  TAKE PHONE` (交互设计's) | Docked |
| Touch phone button | the word `PHONE` on it | Always (R7: on-control words, Red 10-29) |
| The set's card (document G1, `paper_charger_card`) | `HALVERSON VISITOR · CHARGER` · "1 Charge in the cradle at any wall outlet." · "2 Red lamp: fast, to about three quarters. Green lamp: slow, to full." · "3 Lift the VISITOR out at any time. It cannot be used in the cradle." · "4 IN QUIET PLACES: the cradle's click and the charger's hum carry about 10 ft (3 m), the low-battery tone about 20 ft (6 m). Nothing else on the VISITOR carries." | Read at the set's first take |
| The card's note | "Charge in the cradle at any wall outlet." (item 1, word for word) · noteUse `dock` | Struck at the first dock |

叙事设计 changed four things in this line's draft card, all kept: the note is the card's item 1 word for word (A71); item 4 adds the cradle's click, the most avoidable of the three noises; its last sentence teaches the silent half of A70 (raising, the keys, reading). At this line's request (R6) that sentence reads "Nothing else on the VISITOR carries." and not "Nothing else carries.", because steps are heard (the legend's `SLOW · UNHEARD`) and the card must not read as "nothing I do is heard" (97 §5, 1190eab3); and distances are in ft (m), as a 1990 US print would give them. "At most four lines" in this line's draft meant four items, not four rendered lines. The card is first read in a paused close-up, so its length costs no danger. At large text sizes the phone's reader has to page or scroll it, as it must any longer memo (交互设计's reader).

Grammar rows for 系统设计 (`../computer_ui/30_crosshair_grammar.md` §2): the outlet (Use, `E · CHARGE PHONE`), the outlet without a charger (a Locked-like refusal, `NO CHARGER`: "E won't dock here; you lack the charger"), the docked phone (Use, `E · TAKE PHONE`), the set (a pick-up like a key). The grammar's one rule holds: each line says what E does here, now.

## 6. Asks

| ID | Owner | Ask | Why | Waits on |
|---|---|---|---|---|
| PH1 | 关卡设计 (A75) | Place the set as §3.2 C (or as Red decides A75): the first station below LEVEL 0, in its radio charger's spot, plugged into its outlet; any later station holds one while the player has none; one set per run, kept once taken (never dropped); `FrontRoomsPhone.GiveCharger()` at the take | §3, §2.6 | Built 12-03 21:47 (A75 settled by 关卡设计) |
| PH2 | 关卡设计 | `Records.StorePlan` at the read count: the forced read at the gate's 5 s; every other plan (stairwell copies, the lost-player sheet) at the same count, so the lesson stays true (R6); before the close-up shuts, so its prompt row can change | Beat 1.1 | Built 12-03 21:47 |
| PH3 | 游戏视觉 (Inspect) + 关卡设计 (prompt row) + 交互设计 (input) | In a stored plan's close-up, show the phone input in the prompt row (`TAB · PHONE`, pad `RB · PHONE`, touch a PHONE chip); pressing it shuts the close-up and raises the phone on that floor's map; same on desktop, iPhone, iPad. The contract has no call that raises the phone from code yet: 交互设计 picks how (a raise call at the close-up's exit, or the phone taking the same press once the close-up shuts) | The transfer the player causes is the map's first lesson | Core |
| PH4 | 交互设计 | The phone's own screen for beats 2 and 4: (a) `LOW BATTERY` on the status line from `LowWarning` until docked (placeholder look until 信息设计); (b) on the docked phone, the segment being filled scrolls while `Charging`, and all stand still at full (steady with REDUCE EFFECTS); (c) proposal: the second-stage word in the last 5 s of raised charge; (d) moved on 12-03 to 关卡设计, whose map posts every note condition: `Happened("dock")` in `OnPhoneDocked` (§9 gap 1) | (a) The warning is one flicker and one beep, and the label keeps its meaning; (b) the slow 30 s segments never look stuck; (c) the dark screen reads as the battery, not as an A73 event; (d) beat 4.3. (a)–(c) are period cues (§2.7) | Core |
| PH5 | 交互设计 | The touch phone button carries a word, `PHONE`, like the other touch controls | R7 (Red 10-29: phone hints are on-control words) | Core |
| PH6 | 关卡设计, 系统设计 (grammar) | Outlets: `E · CHARGE PHONE` while `CanDock` (contract); proposal: `NO CHARGER` refusal while no charger is held and the phone is down | Lock before key: the player who looks for power learns what is missing | Built 12-03 21:47, off (`FrontRoomsPhoneLink.NoChargerRefusal`) until 系统设计's ruling on the row |
| PH7 | 游戏视觉 | The set: wall transformer and drop-in cradle in the radio charger's family but clearly a handset's; staged plugged in with its lamp lit; lamp red while fast-charging, green from 75 % (`Charge01`), steady, never flashing. Two lamps side by side rather than one bi-colour lamp, so the change reads by place as well as colour for colour-blind players; this is the period's own form (a red CHARGING lamp and a green COMPLETE lamp at the switch to trickle, T84). No real brand: the fictional HALVERSON marks of `../narrative/97_player_phone.md` §2 are fine, and the lamps carry no words (the card names them); the docked phone's segments readable from standing height at an outlet; the set's hand-off close-up framing the card | Beats 3.2, 3.3, 4.1 | A74; the take's hook is in (`FrontRoomsMapWorld.PhoneSetPresenter`, 关卡设计 22:07) |
| PH8 | 叙事设计 | The §5 strings; the set's card (document, `noteUse` `dock`); the fiction of how a read plan reaches the phone | Beats 1, 3.3, 4.3 | Answered 12-03 21:03: all signed (97 §3, §5); the fiction is 97 §1.4; item 4's last sentence settled later that evening (97 1190eab3) |
| PH9 | 关卡设计 + 游戏视觉 | One outlet inside each stairwell (not beside the landing copy, which hangs where the Relay can reach) | A75's stairwell charging | Built 12-03 21:47 (关卡设计); 游戏视觉 draws and registers the receptacle |
| PH10 | 关卡设计 | Playtest events (as PT1's): plan stored (floor, source); first raise after a store (s); segment lost; low warning (floor, cell, inside A40's window); died; charger taken (floor, station); outlet refused; docked (floor, place: station, stairwell, room, corridor; charge); undocked (walked away, charge, seconds); the Relay sent while docked; Notes or Documents first opened (`ScreenChanged`), the card read on the phone (`ReaderChanged`) | §7 | Built 12-03 21:47, plus a row at 22:07 for how long the charger card's close-up stayed open; "the Relay sent while docked" has no row of its own: join the send rows with docked and undocked by time |
| PH11 | 系统设计 | Record A75 with this input; start 105 s (`StartCharge01` 0.4375 of 240 s); A73 reworded (§3.2); the grammar rows of §5 | §3, §5 | Red's A75 |

Nothing here asks 设置菜单与画质预设 for anything new: STEADY WARNING already covers the flicker.

## 7. How we will know it works

For the combined test (rule 25) and the next playtest (`30_playtest_plan.md` gets these once built):
- How many raise the phone from the read's close-up, and how long after the store the first raise comes.
- Whether players can say what the map shows ("the plan I read", "where I am").
- Whether anyone stands at the door key with the phone up, pressing E.
- At the first warning: can the player say what it meant and what to do? When the screen dies, can they say why, and do they think it is lost?
- Who takes the set at B1's station; who reads the card to the end.
- The first dock: where, at what charge, for how long; who leaves early; who notices the lamp turn green.
- Who docks in stairwells.
- How many leave B1 without the set, and how many reach zero before it.

Combined-test lines once built: beat 1 on desktop, iPhone and iPad (the close-up's phone input raises the stored plan; a pre-read raise shows `NO PLAN STORED`); the warning label; `NO CHARGER` before the set; the set on B1's station and not on floor 1; any later station holds one only while none is held; the lamp's colour at 75 %; the note struck at the first dock; stairwell outlets dock, and their click and hum post no noise.

## 8. Rules check

| Rule | How it is kept |
|---|---|
| Never a radar (rule 11, A69–A73) | Every cue here follows charge, reads and takes. Nothing follows the Relay. The cradle lamp follows `Charge01` only. The battery's flicker is the phone's backlight only, once, with the beep and the word, so it is not read as a monster cue (T102) |
| No pop-ups (T5) | Text appears only in a close-up the player opened, in crosshair prompts, or on the phone's own screen while it is raised |
| No camera moves | None, except the hand-off close-up of the set's first take, the same grammar as a key's |
| One meaning per cue | The phone's only beep is the warning. Nothing beeps at the plan store: the change shows in the prompt row |
| Darkness is never cover | The cradle lamp is a small indicator that lights nothing around it; the screen's glow has no detection cost (A70) |
| Two senses, never colour alone (XAG 103, GAG; T104, T105) | The warning is a flicker, a beep and a word that stays. The dock's click and hum come with the lamps and the docked screen. The cradle's change is one lamp out and the other lit, in two places, and the docked screen shows the count |
| Photosafety (WCAG 2.3.1, T103) | One flicker is one flash, far under three a second; or a smooth dim with STEADY WARNING; the lamps change once and never flash; the docked screen's filling segment moves slowly and stands still with REDUCE EFFECTS |
| Era lock | A drop-in rapid charger whose lamp turns from red to green at the switch to trickle (T84), the words `LOW BATTERY` (T79), a printed card: all period (§2.4, §2.7). The maker is fictional (HALVERSON, 97 §1.1): no real brand. The backlight flicker is our stylisation (§2.7) |
| Parity | The same beats and strings on desktop, iPhone and iPad; only the input names differ (Tab, RB, the phone button) |
| Audio contract | The game posts events only; 声音设计 is paused, so the beep, click and hum are events with placeholders |

## 9. Open items and what this line waits for

- **A75:** settled by 关卡设计 on 12-03 with this line's numbers (`../outlets/10_spec.md` §10.1): the set at every station below LEVEL 0 while none is held, a start of 105 s, an outlet inside each stairwell. Red can overrule; systems.json still lists A75 as open, and 系统设计 records it.
- **Build:** 关卡设计's part landed on 12-03 at 21:47 and 21:49 (`FrontRooms3DGame.Phone.cs`, `FrontRoomsMap/FrontRoomsMapWorld.Phone.cs`, `FrontRoomsPhoneLink.cs`, `FrontRoomsPhoneDocks.cs`). It stays inert until 交互设计's phone lands. This line read it against §4 (read, not run):
  - **Matches:**
    - Beat 1.1: the plan is stored at 5 s of close-up in all, before the close-up shuts, and at the reception gate's read.
    - Beats 3.2 and 3.3: the set is a USE target only while none is held, and only on floor stations; `GiveCharger` runs at the take, and the card is filed then with `noteUse` `dock`.
    - Beats 4.0–4.2: `E · CHARGE PHONE` shows only while `CanDock`, and `E · TAKE PHONE` grabs.
    - Beats 2.1, 4.1 and 4.4: the click, hum and beep are posted at the dock point and at the player, and nothing is posted from a stairwell.
    - Beat 3.1: `NO CHARGER` is built and switched off.
    - §7: the playtest rows are in.
  - **Gap 1, beat 4.3, closed 22:07 (read-checked):** `OnPhoneDocked` posts `FrontRoomsPhoneLink.Happen("dock")` at every dock, as the map posts `key:stair:n`. Records keep the condition for the run, so the card's note is struck at the first dock. PH4 (d) is done on the map's side.
  - **Gap 2, beat 3.3, the take's half closed 22:07 (read-checked):**
    - After `GiveCharger` the take calls `FrontRoomsMapWorld.PhoneSetPresenter`, using the key presenter's grammar.
    - When 游戏视觉's shot takes the set, the card is filed as its close-up shuts; with no shot, it is filed at the take.
    - Only the launch's first take is presented. Later takes after a lost run are plain, as later keys skip the EXAMINE hold; this is the same once-per-launch rhythm as the reception read (D3).
    - Until 游戏视觉 sets the presenter, every take is plain. The shot itself is PH7's.
  - **Open, as expected:** PH3's prompt row (游戏视觉's Inspect and 交互设计's input). Where the reception gate opens on its look fallback, no close-up is open at the store, so beat 1.1's prompt row cannot show. The map still holds the plan, and the player meets it at the first raise.
- **Still to come:** 交互设计's core (CONTRACT), then the rest of PH3–PH7 by their owners. This line checks each landing by reading it against §4, as it did for the reception gate.
- **RG4** (Red's pick of the read cue, `../inspect/30_for_red.md`): beat 1.1 sits beside it, not on it. 游戏视觉 asked whether option B (a line drawn under the plan's printed `KEY AT SECURITY DESK.`) breaks "direction never gets text": it does not. It adds no text, underlines words the plan already prints, and points to the counter in the same room, which the locked doors' line already names.
- **A73 events (97 §6)** wait for `HasCharger`, and E1 follows the run's first dock, so none of them falls on beats 1–4 under §3.2 C. `RECHARGE` still matters after that: from E1 on, a screen that misbehaves can be an event.
- **Paused lines:** 平面视觉 · 信息设计 (the status line, the map's look) and 声音设计 (the beep, click, hum): placeholders until they are back.
