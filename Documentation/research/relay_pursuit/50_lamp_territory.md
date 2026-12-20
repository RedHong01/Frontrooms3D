# 50 · Its ground: the lamp warning, and darkness as the Relay's territory (build spec)

*Owner: 系统设计 (line `system`). Status 2026-12-09: **decided, not built**. Decisions `system_design/systems.json` A97, A98, A99 (2026-12-09b); **12-19: numbers signed by 游戏视觉 for 系统设计 on Red's word ("系统设计的数字由游戏视觉来签"): A102-A103, A107-A108; open for Red: A104 (the first warning's distance), A105 (the restrike), A106 (the lamp warning v2, which would replace §3.1's bursts on the lamps, silence §3.2's ambient tiers and reverse §2.7 for the lamps)**; `RELAY_PURSUIT_REDESIGN.md` decisions block and §9.7; `Takeover_2026-10-18/RULES.md` rule 11. Real sources: `SOURCES.md` in this folder. The research behind it (eight notes with file:line and URLs) is in the system line's work folder `~/FrontRoomsVisualWork/system_catchup/lamp_territory/`: 10 layout and coverage, 20 the warning signal (+ frequency tables), 30 learning and history, 35 the 12-06 playtest, 40 and 50 precedents, 60 theory and period facts, 70 the territory design, 80 the minimum design. Numbers marked SP are starting points for playtest.*

## 0. Red's words and the decisions

- Red, 2026-12-09, in 系统设计's chat 灯光怪物指示逻辑: "当前的灯光indicate怪物在哪里的逻辑没有明确的被玩家感知到…现在很多玩家并没有感受到我的游戏里，灯光灭掉/灯光扇动本质上是怪正在迫近的indicator".
- His diagnosis to test: lit coverage is not bound to danger ("玩家在目前的游戏中似乎完全不会走到完全黑暗的区域，而是大部分情况下都是一直保持在，人走到哪，等就会亮到哪的一个状态"), and lamp density is uncontrolled ("玩家时刻都感觉目前游戏的灯光是类似于恒定照明…可能在不远处，有一片灯光完全暗了，那个地方不对的这种感受"). He asked whether games already do this.
- After the study, four decisions were put to him (L1 the meaning of full darkness, L2 the clean-up so that "off" belongs to the Relay, L3 the first lesson, L4 the Dec 10 baseline). Red, the same chat, a plain user turn: **"全部按推荐"**.
  - L1 = **A97**: variant B in two steps (§2, §5).
  - L2 = **A98**: the clean baseline (§3).
  - L3 = **A99**: the staged first sighting and a learning window (§4).
  - L4: the Dec 10 department playtest as a baseline (`Documentation/Course/DIARY12.md`, playtest kit: no hints on lights, sounds or arrows; Q5b and Q5c; events CSVs kept; captions on for every second player).

## 1. Why players miss it (the findings, in order of weight)

1. **The light change never happens with the monster.** W1 dips only the player's room set and leaves out every lamp within 2 cells of the Relay or in its room (`FrontRoomsWarnLamps.cs:47`, `:339`); no burst starts once it locks on (`:117`); the lamp chase wave was never built (the only runtime caller of `SetLampOverride` is `FrontRoomsWarnLamps.cs:231`). From stage 1 the room's Stutter and Failing lamps are even held steady (M1), so the lights round the player are calmest when the Relay is seen. Of about 20 precedents, this game is the only one that switches its light cue off round the monster.
2. **The warning looks like ambient decoration.** Ambient Stutter runs on W1's own 0.55 s slot ("the 0.5 s slot plus W1's 0.05 s guard", `FrontRoomsMapWorld.cs:5130`) and dips deeper (x0.50-0.60 against W1's x0.55-0.75); 35 % (T1) to 49 % (T5) of lamps are non-steady by their own roll. A player sees minutes of "flicker, nothing happens" first: latent inhibition and learned irrelevance predict the warning is then learned slowly, if at all.
3. **The warning is small and brief.** Measured 10-22: the frame dims 15-24 % in linear light (about 2-5 L* steps) and stays past half depth for about 0.12-0.16 s; the lenses themselves dim 0.7-6.6 % (they sit on the tonemapper's shoulder). The lens-dip hook `_FR_LampDip` is written every frame (`FrontRoomsMapWorld.cs:4723`, `:5003`) but no shader reads it (V1 was agreed 10-22, never built). The ballast groan is a 5 dB, 70-cent dip of the hum bed, never measured on phone speakers.
4. **Darkness never happens, and means other things (Red's H1, confirmed).** One lamp per 3 m cell (`FrontRoomsMapWorld.cs:3340`, `:4466`); Lights only within 16 m of the player, faded over 13-16 m (`:4749`), 22 lamps on handhelds; room tone counts only lit lamps and never drops below 0.3 (`FrontRoomsMapWorld.WallRows.cs:100`). So "the light comes on where I walk" is the engine's light culling, and far space looks the same whatever its lamps do (only the lenses show a far lamp's state). A dead lamp keeps about 63 % of its floor light from its neighbours; a readable dark spot needs a 3 x 3 block off (5 x 5 in a Tall hall), which random rolls never make (about 2e-12). Darkness today means wear, nearness to the EXIT (the Pressure band: all Dim, one in four Off), the station key take, the phone's raise (x0.80), the floor change.
5. **Warnings are rare and rarely followed by anything.** Plain-walker bots (10-31 builds): about 1.5 warning episodes and 3 bursts per 10 min after the first send, the Relay off the map about 88 % of the time, 0-1 of 14-17 episodes ending in a lock-on for 10-minute survivors. 12-06: one player met it once in 23 minutes (lured by glass) and never saw it.
6. **The arrows take the meaning.** The first warning arrives bundled with the first arrow turn, which comes 0.5-1 s before the first burst in every local log; on 12-06 a player read the arrows as the chase's sign.
7. **Nothing teaches it.** Only placard line 3 "IF THE LIGHTS DIM, LEAVE THE AREA.", which ordinary flicker also satisfies; the floor-1 demonstration was dropped with A40; on 12-06 Red had to explain the two cues aloud.

**H2, corrected.** Density is already the maximum (one lamp per cell), and more lamps would hide a single outage further (pools overlap). What is missing is structure: lamps that go out together in blocks, and a far field that shows lit places as lit, so a dark block has something to contrast with. Sight lines are short (median farthest visible cell 10.8 m, p90 29.6 m; measured 10-02), so a block 20-40 m off is seen mainly along corridors, through door vision panels, from Tall halls and through windows.

**Precedents (SOURCES.md).** Darkness as the monster's domain: Don't Starve (Charlie attacks only in complete darkness), Minecraft (monsters spawn at light 0), Alan Wake (light is a haven), Amnesia: The Bunker (the Beast less likely to come out with the lights on, sees you better in the dark), FNAF (power out, then Freddy), Dead by Daylight's Nightfall, the Backrooms canon's blackout zones, Escape the Backrooms (lights flicker, go off, Smilers come). Lights failing near a moving threat: Phasmophobia, Minecraft's Warden, Content Warning, SOMA, Silent Hill's radio as the audio analogue. Not found: a distant patch of ceiling lights going dark to show where a roaming monster lingers (nearest: Doctor Who's darkening corridor), so that part is new and needs its own playtest. Lessons: the change happens at the monster; it uses a form ordinary light never uses and nothing else; it is first shown with the monster in a safe moment; a perfectly reliable cue becomes a radar (DbD's Lights Out mode, without its heartbeat, was praised as finally feeling like horror).

**Period fact (60_ C).** c.1985-93 US offices switched lights by zone through 24 V low-voltage relays and time-clock sweeps; a 1984 patent (US 4,461,977) blinks a zone's lights for a fraction of a second as a warning that the zone will go dark about two minutes later; on power failure battery twin-head units light the egress. A zone dropping at once is a circuit; one tube cycling is decay. The creature's name is the device that switches the zone.

## 2. The design: two lamp signs (A97, variant B)

*12-19: §2.2-2.5 (the circuits, the shed, its look and its hold) are retired. Red at 09:56: 「确认 (c)，关掉 territoryShed」. territory_off landed at 19:00 on his 「批准落地」, and the dwell count lives on as the wall traces (A110). Rule 11 was rewritten at 19:5x (§2.7, A113): no circuit stays dark after the Relay leaves. These sections are kept as the record of what was built and switched off. §2.1's meanings now read: lit = normal; flicker = it is coming, nearer lamps more wrong in the zone look; out = the core of the zone look, never its ground.*

### 2.1 One meaning per light state

| State | Extent | Look | Meaning |
|---|---|---|---|
| **W1-B, the brown-out** (§3.1) | the player's room set | every lamp sags together to x0.30-0.40 for 1.0-1.5 s, comes back; never off | it is near you |
| **Shed circuit** (§2.2-§2.5) | a 4 x 4-cell block, a room or a Tall hall | every lamp fully off with a clack, the hum gone, two warm emergency beams | its ground: it is working there, or was within a minute or two |
| Ambient decay (§3.2) | one lamp, never two side by side | Dim, Dead, a Failing tube, a single Stutter blink | an old tube |
| The EXIT band (§3.3) | the last third of the route to the EXIT | Dim, no lamp off | an older wing toward the way out |
| Station and module design | a room | authored Dim lamps | the room's design |

### 2.2 Circuits
- 4 x 4-cell blocks (12 m), aligned to chunk origins (a chunk's 8 x 8 cells = 2 x 2 blocks).
- A carved or module room of at most 16 cells is one circuit (its cells leave their blocks): a room is never half dark. A Tall hall is one circuit (Tall halls hide outages: a 3 x 3 dead cluster still leaves about 27 %). The station's footprint is one circuit. Block fragments under 4 cells join the neighbouring circuit of the same zone, by cell order.
- **Never sheddable:** the start area, X, the EXIT's 5 x 5 Approach (its exit lamp hold stays Steady so the way out and a Relay at the EXIT door stay readable), pool cells, a Run! room while armed or tripped (its own look).
- A pure function of the floor seed, the chunk and its rooms, computed at chunk generation: every platform and every bot meets the same circuits. A revisit shift recomputes a shifted chunk's circuits.

### 2.3 Presence and the shed
- While the Relay is OnMap, the circuit under its feet gains **presence** p: **1.0 / s standing** (below 0.3 m/s: Listen, a look, the canvass, the give-up beat, a WALL door's listen, the "almost" stop, the lock-on hold, a door break); **0.6 / s at slow work** (up to 2.2 m/s: search walk, patrol, sweep); **0 travelling** (2.5 m/s and over: investigate, withdraw, chase). Out of it p decays **0.1 / s**.
- **A circuit sheds at p = 3.0** (about 3 s standing, 5 s of slow work). The 1.5 s step-in Listen never reaches it, so the arrival point is never marked. A search at a noise sheds the 1-3 circuits round it 5-15 s after it arrives; a sweep's patrol leaves a lagging trail of dark blocks; a chase or a walk sheds nothing.
- Built on the override layer, never `SetLampMode` (a mode change would flip the phone's dark-room look into a remote detector, `FrontRooms3DGame.Phone.cs:405-410`): a new kind **`LampFx.Shed`**, multiplier 0, held until released. Overrides compose by the lowest multiplier, so a W1 sag in a shed cell shows nothing and only its sound plays.
- **The drop:** every lamp of the circuit to 0 in 0.25 s with a 0-0.15 s per-lamp stagger by cell hash (0.5 s under Reduce flashing, the layer's floor). No flicker before it: a circuit drops; a tube cycles.

### 2.4 The shed look: emergency power
- Lenses fall to their 0.04 floor and stop blooming; a pendant's ceiling glow goes dark with it.
- **Battery twin-head emergency units** come on: one unit per shed circuit at about 2.3 m by its main opening, heads aimed along the longest walk, hard warm pools; dark in normal power except a tiny pilot lamp. The kit exists (`Kit_EmergencyTwinHead` and its remote plate, `FrontRoomsLampKit.cs:24-28`); the Run! study's "EMERGENCY POWER" direction already drew this look (`research/room_visuals/11_run_dir_emergency_power.md`).
- **Targets (captures, SP):** the floor in the emergency pools at 6-12 % of normal; the walkable path never under about 1 %; the Relay's silhouette at least 3 : 1 against the nearest pool; lit against shed between neighbouring circuits at least 8 : 1 (W1 today reaches 1.3-1.8 : 1). The 0.3 room-tone floor alone gives about 0.6 % of a lit floor, so the heads' spill (or a shed-only ambient floor) must supply the rest.
- **The Relay in its dark:** its standby lens glow rises from 0.06 to about 0.15 inside its shed circuits (游戏视觉's call; under the troffers' p99), so a still Relay reads as a lens in the dark.

### 2.5 Hold, cap, relight, lifecycle
- **Hold:** dark while the Relay is in it with p > 0, then until its last presence + U(45, 90) s, drawn per circuit, and never less than 20 s after the drop. Relights never coincide with the Away moment (RESTORE stays audio only).
- **Hysteresis:** p decays slowly, so a Relay that steps out and back re-sheds within a second or two; a relit circuit needs the full 3.0 again.
- **Cap:** at most 6 shed circuits on a floor; a seventh relights the oldest trace early (never one the Relay is in or touched in the last 20 s). Bots report the share of built cells under shed; the cap is tuned on it.
- **Relight:** each lamp ramps 0 to its own level over 0.8 s (1.0 s or more under Reduce flashing), staggered 0-1.2 s; the heads go dark at the end; the hums swell back. No starter blinks.
- **Lifecycle:** NextFloor clears every shed (the change already runs in the dark); a chunk drop keeps the overrides and a rebuild shows them; a revisit shift releases the shifted chunk's sheds; Reset and CAUGHT keep what is shed behind the card.

### 2.6 Fairness and the perception rules
- **RelayLit** (`FrontRoomsMapHunter.cs:109-113`, `:378-388`) is also true when the Relay stands in a shed circuit within 16 m (its lens and the pools light it); PlayerPerceivesRelay (the director's Pressure) and RelayOnScreen (the prompt gates) follow. Without this a visible Relay in its dark would count as unseen (already today under one Dead lamp the lit score is 0.08 against the 0.15 bar).
- Its sight still has no light term: darkness never hides the player (rule 11) and never hides it (the heads, its lens).
- The G3 gate still demands at least 3 s of stage 1 and 1 s of stage 2 before any lock-on, so a shed never replaces the ladder.
- A shed changes no door, route or rule; it is information. The way out stays readable (the Approach never sheds; the EXIT sign is lit-locked).

### 2.7 Not a radar (rule 11 on Red's word)

**12-19: the new rule 11, agreed by Red at 19:5x in 系统设计's chat (a plain user turn: 「按这段改」) and written into RULES.md (A113).** It is built from 游戏视觉's 10:1x draft (`briefs/system.md`) and was handed to this line by the course chat at 19:3x. It has three changes:
- the A112 exception for the arrows;
- the shed, which has been off in main since 19:00;
- Red's own words on the core lamps: 08:55 in the lighting chat, 「…分成怪物最近的半径，直接就是灯光全灭…」, and 19:35 in 分区光照's chat, 「…当灯关掉的时候，我认为墙上的壁纸应该还是能保持一个类似于黑白2分的那种反色的一个效果的…」. The draft said the lamps "never go fully out".

The numbers in it are 游戏视觉's, signed (A110). Since 19:5x this text is rule 11 in RULES.md. RELAY §9.6-9.7 and §2.2-2.5 here are aligned to it: the never-mark rule is the arrows' only, and the shed is retired. The bullets after the quote are the 12-09 shed's, kept as its record.

**12-20: the Walls bullet has changed in RULES.md (A115), on Red's words** (02:18:20 and 02:19:07 in 游戏视觉 · 墙面脱落's chat, 「只用墙纸提示」 at 02:20:48 in 总控's). The traces are no longer gone after 45-90 s: every room the Relay has walked through loses its wallpaper while the player is away and stays stripped until the floor changes, except where something is still left for the player. The quote below is the text Red agreed to on 12-19, kept as it was.

> 11. **Relay and cues.** Darkness is never cover, for you or for it: where lamps go out near it, its own lens light keeps it visible. Cues show where it is only in the world and only near it. Nothing shows it on the HUD, the phone, the plan or the map. Cues never point at windows or glass. Photosensitive limits apply. **What may show the Relay (Red, 2026-12-19: 「rule 11 改，墙面变化选 W1」, 「暗电路交给 W1 的痕迹」, 「指向怪物」):**
> - *Walls (the wall W1, the chase-signals research).* The walls round it change while it is within 12 m **and** the player can see it: in the same open space, or through glass, but never through a door or a wall.
>   - Where it has lingered 3 s or more, it leaves fresh traces (12 m or one room). They age and are gone 45-90 s after it leaves, and are seen only in line of sight.
>   - The change never flickers, stays still under Reduce Motion, and never covers a turning arrow cell.
> - *Lamps.* They warn of its approach by its path distance, the way it would walk, so through doors but never through walls. That is the lamp warning (systems.json W1, with its two stages), or the zone look if A106 takes it.
>   - In the zone look, the nearer a lamp is to it, the more wrong the lamp looks, and in the core the lamps may go out.
>   - A lamp's mode (Off, Dead) never changes for it, so the phone's dark style never reads it.
>   - No circuit stays dark after it leaves (Red 09:56 「确认 (c)，关掉 territoryShed」).
> - *Arrows.* They guide the way out and never point at the Relay, with one exception. Inside the zone look's near ring and core, every arrow points one step along the path toward it (A112).
> - *Glass.* A wall change seen behind glass is not a cue pointing at the glass.
>
> (RELAY §9.6-9.7; systems.json A97, A106, A110, A112; Documentation/Course/CHASE_SIGNALS_RESEARCH.md §3.2.)

- **Coarse:** a 12 m block, a whole room or a whole Tall hall, never a cell.
- **Lagged:** about 3 s standing or 5 s of slow work first; travel paints nothing.
- **Persistent, so ambiguous:** a dark circuit means "here now, or within the last minute or two".
- **Line of sight only:** nothing on the HUD, the phone, the plan, the map or the phone map; no 2D cue; the clack heard within about 15 m of path (once a run, the show stop's about 30 m: §4.1).
- **The dark never lies; the light does not promise:** a lit circuit can hold a Relay that has just arrived or is passing through.
- **Bot test G-g (关卡设计调研):** over bot runs the Relay stands outside every shed circuit for at least 40 % of its on-map time, and an observer who sees every shed circuit in the built area cannot place it within 12 m more than 50 % of the time. If either fails, raise the threshold or the circuit size.

### 2.8 Sound (声音设计; the line is paused, so the visual sign must stand alone)
- At the shed: one dry relay clack at the circuit's centre, positional, muffled by openings like the steps, heard within about 15 m of path; every fixture hum in the circuit stops (per-fixture hums already follow lamp level); the fixture tick one-shots fire as lamps cross 0.15, rate-limited.
- While shed: inside it the room-tone hum is missing ("the hum stops ahead" carries round corners), and the Relay's steps are unmasked.
- At relight: the hums swell back.
- Never a 2D or global cue, a stinger, or any shed sound past the clack's reach. Player-facing text never says "relay".
- Captions (assist, off by default): "[lights cut out nearby]", "[hum stops]", "[lights come back on]" (叙事设计's words).
- With W1-B (§3.1): the hum drops with each sag (M6: about -15 dB / -150 cents in 50 ms or less, held with the sag, audible on phone speakers), still driven only by WarnBurst. *12-19 (A103, signed, built by 声音设计, not landed): -15 dB and -150 cents within 0.05 s, held while WarnBursting, out over 0.3 s; measured -16.0 dB. The 12-18 proposal's first-burst extras (the hum to -30 dB on the dropout, a strike at the two nearest lamps on the restrike, a starved-ballast buzz) hold only while W1's bursts drive the lamps.*

### 2.9 Parameters (SP; the same at every tier: the tiers make the Relay better, never the warnings shorter)

| Parameter | Value |
|---|---|
| Circuit | 4 x 4 cells; room of at most 16 cells = 1; Tall hall = 1; station = 1; fragments under 4 merge |
| Presence | +1.0 / s standing; +0.6 / s up to 2.2 m/s; 0 from 2.5 m/s; decay 0.1 / s |
| Shed threshold | p = 3.0 |
| Drop | 0.25 s, stagger 0-0.15 s (Reduce flashing 0.5 s); one clack |
| Emergency light | one twin-head unit per shed circuit |
| Targets | pools 6-12 % of normal; path at least ~1 %; Relay at least 3 : 1; circuits at least 8 : 1 |
| Hold | last presence + U(45, 90) s; at least 20 s after the drop |
| Cap | 6 shed circuits a floor; the oldest trace relights first |
| Relight | 0.8 s ramp per lamp (Reduce flashing at least 1.0 s), stagger 0-1.2 s |
| Never shed | start area, X, the EXIT's 5 x 5, pool, an armed or tripped Run! room |
| Clack reach | about 15 m of path (the show stop, once a run: about 30 m) |

## 3. The clean baseline: "off" and "all at once" belong to the Relay (A98, and A97's warning fixes)

### 3.1 W1-B, the room brown-out ("near")
- One sag per burst, replacing the 2-3 dips: attack 0.08 s, hold U(1.0, 1.5) s at U(0.30, 0.40) x the lamp's level, release 0.5 s with the existing exponential tail; every lamp within +-40 ms (the cell-hash jitter, unchanged). Gaps unchanged (3-6.5 s at stage 1, 2.5-4 s at stage 2; first burst 0.3-1.0 s into stage 1; the stage-2 re-arm unchanged); no new burst after lock-on.
- **All or none:** while the Relay stands in the player's room set (or the widened set), the burst is audio only; otherwise every live lamp of the set sags. Lamps outside the set never sag. This replaces "drop the lamps within 2 cells" (`FrontRoomsWarnLamps.cs:339`), whose lit patch next to a wall would point at the Relay once the sag is deep and held. Never below x0.30, so fully off stays the ground's.
- Reduce Flashing: one slow sag to x0.50 (0.6 s down, 1.0 s hold, 0.6 s back).
- Photosafety: one flash pair per burst, at most one flash every 3 s; the per-pixel re-check still runs. *12-19: the 12-18 proposal's optional restrike (two opposing pairs within about 2 s, once an episode; within the 3-a-second limit) is A105, open, recommended no.*
- **A switch for the A/B:** a profile field (warn form Classic / Brownout) and a desktop flag (e.g. `-warnClassic`), so old and new W1 can be played and captured side by side.
- **V1, the lenses dim:** lens emission x pow(_FR_LampDip, k), k from 2.5 (sweep 1.5-4), calibrated so the rendered lens loses at least 0.8 x (1 - dip) of its display-linear luminance (the 10-22 lamp check's target); desktop first, handhelds with it, WebGL decided apart (RULES 5).
- **Lamps first, arrows second:** at a stage 0 -> 1 entry the room set's arrow turn waits until the episode's first burst has ended (about 1.6-2.0 s after its onset; after the sound if the burst is audio only). Room-set changes inside an episode, stage 2, the chase wave and the lost lean (A96) are unchanged.
- Re-measure targets (游戏视觉's lookdev, per-pixel method, Reduce Flashing off and on, every lit room type): frame mean drop during the hold at least 30 % linear; rendered lens at least 50 % linear; at least 3 x the view's ambient p95; at most one flash per burst. If missed: the room light follows the lamps (ambient and zone reflection scaled with the lamp-weighted level near the camera; room-tone fill following the override), then the "emergency lattice" variant.

### 3.2 Ambient decay thinned and given its own form
- Tier rows in `FrontRoomsLevel0.asset` (steady / stutter / failing / dead; dim the rest; the caps unchanged):

| Tier | steady | stutter | failing | dead | dim | non-steady, today -> new |
|---|---|---|---|---|---|---|
| T1 | .84 | .05 | .04 | .03 | .04 | 38 % -> 16 % |
| T2 | .80 | .06 | .05 | .04 | .05 | 42 % -> 20 % |
| T3 | .75 | .08 | .06 | .06 | .05 | 44 % -> 25 % |
| T4 | .70 | .10 | .08 | .07 | .05 | 46 % -> 30 % |
| T5 | .64 | .12 | .10 | .09 | .05 | 49 % -> 36 % |

- A Stutter episode becomes **one** dip to x0.65-0.80 (episode dips 1; floor .65, spread .15), ramps, hold and gap unchanged: no ambient event ever has W1's 2-3 dips 0.55 s apart. Reduce Flashing's ambient sag becomes x0.85 (today x0.7, the same as the warning's). Failing keeps its form, thinned; Dead keeps its rare strike.
- **Decay is single:** outside a module or station, a Dead or Off lamp never sits orthogonally next to another (the validator re-rolls the second to Steady), so two dark lenses side by side mean the Relay and nothing else.
- **Authored darkness reviewed:** `Tall_PillarHall_6x5`'s two straight columns of Dead lamps (10 of 30) become Dim; station modules keep their Dim lamps (their "Off" cells have no fixture at all).
- The mood moves to the hum, Dim and Dead single tubes and the deeper tiers. The Backrooms source text has steady lights "at maximum hum-buzz", so a steady grid is on-genre.

### 3.3 The EXIT band: Dim, no Off
- `BandLampMode` (`FrontRoomsMapWorld.cs:7772-7780`) at Strong: every Pressure lamp Dim, none Off (today one in four Off). "Lighting may point the way to the EXIT" (Red, 11-12) still holds, as an older, dimmer wing; scattered dark lenses no longer stand near the EXIT as a broken-up ground. Calm, the fork and the Approach unchanged.

### 3.4 The station key take dims nothing, and the first send waits
- At the take the set still dies for good (`FrontRoomsStationDress.OnKeyTaken`: the TV light's fall and PowerOffForGood), but the room must not read as its lights going down: 游戏视觉 decides how (the set's light kept to a screen glow, or the room's lamps carry the room). SP: the frame mean at the station drops 10 % or less at the take.
- 系统设计's reading of the same intent: the run's first send steps in only once the player stands at least 2 cells outside the station room (A26's N = 2), or 12 s after the take, whichever comes first. So the first warning is never inside the dim station, never within about 8 s of the player's own take, and (with §3.1's order) never after the arrows. Floor 1 for explorers (A40's 150 cells / 180 s) is unchanged.

### 3.5 Placard line 3
- "3 IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA." (zh-Hans: "3 所有灯同时变暗时，离开该区域。"), both approved by Red; the other eight languages (de, es, fr, ja, ko, pt-BR, ru, zh-Hant) are 叙事设计's to sign (`Assets/Resources/Language/*.txt`). The printed placard: Red, 12-09 in 系统设计's chat, asked whether the running 平面视觉 session should update it: "Yes, update it" (his OK for this item despite the 11-10 hold on graphic work; sent to 平面视觉). The TEXT panel follows the strings.
- **In the game 12-09** (游戏视觉 16:57 code, 16:59 art; A98 (d) built, systems.json 2026-12-09e): every W1 placard and the lost-player EGRESS sheet, all ten languages, the TEXT panel on the new keys. The strings: a new row in all nine tables (localization 11:31, `fr land step2_line3`; marked UNSIGNED until 叙事设计 signs). The printed plan: generator and art 14:01 (平面视觉, VL572/VL573; one bake with TR4 below). No game script uses the old line any more (grep 12-09 17:0x); only an editor-only touch-playtest fixture (`Assets/Scripts/Input/FrontRoomsTouchPlaytestDriver.cs`, 交互设计's) still holds the old placard text as its test transcript.
- The ground's fiction is 叙事设计's (a proposal: under EGRESS, the panel puts the compartment being checked on emergency power, "ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM"; so a dark, emergency-lit room is a room being checked: keep out). Nothing may say or imply that darkness hides you or it.
- The legend line for the ground, proposed by 教程设计 (12-09, `research/tutorial/10_proposal.md` §6; words 叙事设计's): "EMERGENCY LIGHTS ONLY: AREA BEING CHECKED. KEEP OUT." Held until the shed circuits exist (教程设计 12-09 11:43). 教程设计's TR4 shares the reprint with line 3: Red approved it 12-09 in 教程设计's chat ("改", recorded by 教程设计, LANDINGS 11:43): line 1 "1 WALK SLOWLY AND QUIETLY. DO NOT RUN." (was "WALK, DO NOT RUN.") and the legend item "WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM" (was "POINT THE WAY OUT"); in the tables 11:47, baked 14:01 (VL572), in the game 16:57/16:59.

## 4. The first lesson and the learning window (A99)

### 4.1 The show stop: the run's first encounter
- Where: wherever the run's first send happens (floor 1 after A40's threshold for an explorer, else B1 after the floor-key take, with §3.4's wait).
- An extra rung in front of the first-send ladder, for the run's first encounter only. After the unseen step-in (every Arrive rule kept: W 22-30 m, never seen appearing, never within 2 cells of the FLOW route), the Relay's first destination is a **show circuit** that:
  - the player can see from their cell or from the next 2-4 cells of their route, through an open edge, an arch, a door's vision panel or a window;
  - lies 15-30 m away in a straight line, beyond its 12 m calm sight (it cannot spot the player there, and never through a vision panel);
  - keeps C32's far-side rule (off the FLOW route, more than 2 cells from it, on the far side from the FLOW target);
  - has lit cells between it and the player, so the hole reads.
- It stands there 4 s with a head canvass: presence passes 3.0, the circuit clacks off, the heads snap on, its lens is lit. Then it goes about its real call. Stage 1 runs meanwhile (W at most 30 m), so the player's room sags: "there", "near" and the way out in one moment, with the Relay visible while its dark is on.
- Its clack carries about 30 m of path this once (onsets draw the eye; it comes from where the Relay is).
- Fallback: no show circuit within 10 s -> today's ladder, logged "show: none"; the next encounter tries again (at most 3 encounters).
- Not now: a floor-1 glimpse behind a vision panel (it needs a Relay that cannot chase on floor 1 and an explicit A40 ruling).

### 4.2 The learning window
- From the run's first send until 3 warning episodes or 10 minutes: dry spell 120 s at T1 (240 s today; T5 unchanged); the quiet-player sweep's nearest waypoint at W 16-20 m (21-30 m today), so it brushes stage 2 and its steps are heard; no lock-on beyond 9 m (the spotting meter held under 0.9 unless the player is within 9 m, the G3 gate's mechanism in `FrontRoomsMapHunter.V4b.cs`). "Almost" still plays its scuff-and-turn.
- Targets: at least 3 warning episodes in the window, at least 2 followed within 10 s by evidence (stage 2 for 3 s with steps, a sighting, an "almost" or a chase), at most 1 empty; 0 lock-ons beyond 9 m. Afterwards today's numbers (G8: at least 1 stage-1 encounter per 10 min at T1, 2 at T5).
- After the window the sheds keep it honest: every search and sweep sheds, so the ground stays reliable without staging (partial pairing then resists extinction).
- A40 ("我不希望在玩家onboarding的时候就被追逐") stands: these are sightings and near passes, not chases.

## 5. Step 2, decided after step 1's playtest: far pools
- One more channel in the room-tone table (the 128 x 128 world-cell table FrontRooms/Surface already samples): the cell's own lamp level, overrides included, for lamps whose Light is off (past 16 m or past the handheld budget), plus a 4-bit open-edge mask. The shader draws a soft pool on the floor and lower walls from it, crossfaded over the real light's 13-16 m fade (handhelds: the budget's fade), never through a wall.
- Far lit cells then look lit and far shed cells dark: Red's "a patch over there went dark" reads at 20-30 m, and the floor ahead no longer "comes on as I walk".
- Desktop, iPhone, iPad (room tone runs there). WebGL keeps the lens holes (F0) unless its own track takes it (RULES 5).
- Requirement: at 25 m a lit cell's floor at least 3 x a shed cell's (captures). Then, only if bots find shed circuits rarely in view, a generator bias for one straight 15 m run per zone (关卡设计's call).

## 6. Build list, step 1 (sizes: S a day or less, M a few days, L a week or more; ESTIMATE)

| # | Owner | Work | Files | Size |
|---|---|---|---|---|
| 1 | 关卡设计 | **LANDED 12-11 01:37 `lamp_decay_thin` (MAP_GENERATION.md).** Tier rows; Stutter one dip; RF ambient x0.85; the no-adjacent-decay validator; bands Dim only (§3.2, §3.3) | `FrontRoomsLevel0.asset`, `FrontRoomsMapWorld.cs`, `FrontRoomsMapValidator.cs` | S |
| 2 | 关卡设计 | **LANDED 12-11 01:45 `w1_brownout` and 01:51 `arrows_after_burst` (MAP_GENERATION.md "Warning lamps").** W1-B with all-or-none, the Classic / Brownout switch; arrows after the first burst (§3.1) | `FrontRoomsWarnLamps.cs`, `FrontRoomsWayCueDriver.cs` (tell 交互设计, who is in it for the lost lean) | S |
| 3 | 关卡设计 + the telemetry line | **LANDED 12-09 11:41 by the telemetry line** (gate mac + iOS, one independent check, its 12 findings fixed; `research/player_data/CONTRACT.md` §7): rows stage (W, straight metres), lock-on (sight or touch, metres, G3 runs, the hold), seen / seen end (PlayerSeesRelay per frame with RelayLit and metres), probe (each burst onset and +1..+3 s; random controls every 20-40 s, never within 4 s after a burst, marked contaminated if one lands inside), fair catch (yes / no / unknown with the failed parts); run.json danger_s, near_unwarned_s, relay_seen_lit_s and catches[]. Everything it needed was already public, so 关卡设计 adds nothing now; only CircuitShed / CircuitRelit (circuit, centre, lamps, in view) come with item 6, then shed / relit rows and the shed-cell danger term. As designed: telemetry, through the telemetry line's run log (`Assets/Scripts/RunLog/`, LANDED 12-09, its own; API in `research/player_data/CONTRACT.md`: `FrontRoomsRunLog.Row`, `Column`, `Block`; it already reads phone raise and lower, settings, input and the lost watch by itself). 关卡设计 only raises the public events and getters it lacks: WarnStage changes with W; PlayerSeesRelay on and off edges with RelayLit and metres; later CircuitShed / CircuitRelit with the circuit and whether it is in view. The telemetry line writes the rows: "stage", "seen", "probe" at each burst onset and +1, +2, +3 s and at random control times (speed, yaw change, pitch, gait, phone raised, in the room set), "shed" and "relit". Nobody else edits `Scripts/RunLog/*` | `FrontRooms3DGame.cs`, `FrontRoomsMapHunter.cs` (events); the run log (its line) | S |
| 4 | 关卡设计 | **LANDED 12-11 01:41 `first_send_wait`.** First send waits 2 cells out of the station or 12 s (§3.4) | `FrontRoomsMapHunter` first-send code | S |
| 5 | 游戏视觉 | V1 lens dim; the take's light (§3.4); the pillar hall's columns Dim | the lens shader (`FrontRoomsSurface.shader` or the lamp-kit lens), `FrontRoomsStationDress` / `FrontRoomsStationTvLight`, `Tall_PillarHall_6x5` | S-M |
| 6 | 关卡设计 | **LANDED 12-11 07:00 `territory_lamps`, switched OFF by default (`territoryShed`; `-territoryOn` on desktop) until items 7 and 11 (MAP_GENERATION.md "The Relay's ground").** Circuits per chunk; `FrontRoomsTerritoryLamps` (a sibling of FrontRoomsWarnLamps: presence, shed, hold, relight via `LampFx.Shed`, the cap, NextFloor / shift / Reset hooks, events `CircuitShed(circuit, centre, lamps)` and `CircuitRelit`); RelayLit; G7 / G7b tests; the ink burst gate must not read Shed as a burst (tell the ink's owner) | `FrontRoomsMapWorld.cs`, new `FrontRoomsTerritoryLamps.cs`, `FrontRoomsMapHunter.cs` | M |
| 7 | 游戏视觉 | The shed look: twin-head units placed per circuit (real unshadowed spots on desktop; faked on handhelds and WebGL: emissive heads, beam cards, floor decals), the pilot lamp, the Relay's standby glow in its circuits | lamp kit, Relay lens | M |
| 8 | 关卡设计 | **LANDED 12-11 09:58 `a97_item8` (MAP_GENERATION.md "The first lesson"): the learning window ON by default (`learningWindow`; `-learningWindowOff`), the show stop live only with the territory lamps on.** The show rung (§4.1) and the learning window (§4.2) | `FrontRoomsMapHunter`, `FrontRoomsMapHunter.V4b.cs`, `FrontRoomsRelayDirectorPolicy.cs`, `FrontRoomsTierV2` data | M-L |
| 9 | 教程设计 | The beat with 关卡设计 (what the player should take from it), the legend line, the playtest questions | research/tutorial | S |
| 10 | 叙事设计 | Placard line 3 in the other eight languages (drafts in the tables since 12-09 11:31, UNSIGNED), the fiction line, the captions' words, optional CAUGHT line | `Assets/Resources/Language/*.txt`, research/narrative | S |
| 11 | Lighting | Captures against §2.4's and §3.1's targets on desktop, iPhone, iPad, WebGL, in Standard, Low, Office and Tall | captures | M |
| 12 | 关卡设计调研 | Bots: episodes and pairings in the window, RelaySeenInTerritory (PlayerSeesRelay while the Relay's cell is shed), shed in view before stage 2, show-stop success, share of cells under shed, G-g; the PVS re-run with circuits | bot harness | M |
| 13 | 声音设计 (paused) | The clack, the hum loss in a shed circuit and with each sag (M6), the relight swell, captions; a phone-speaker check | `Tools/audio`, FMOD | S-M |

Order: 1-4 first (small, independent, and they make the Dec 10 lessons testable in the next round), 5 with them; then 6-7 together (the ground needs its look), then 8 with 9; 10 and 11 alongside; 12 after 6 and 8; 13 when the sound line returns. Rule 25 holds: gate each landing (Roslyn mac + iOS), one combined test at the stopping point.

## 7. Tests and measurement
- **Definitions for the reports (for the telemetry line, 12-09):**
  - **A danger sample:** WarnStage at least 1, or a lock-on or chase in progress (stage 3 latched), or (from the ground's build) the player's cell inside a shed circuit. The Relay within 30 m in a straight line without a stage is logged as "near, unwarned" beside it, not as danger: the player cannot perceive it.
  - **A fair catch:** the lock-on that began the fatal chase met G3 (at least 3 s of continuous stage 1 and at least 1 s of stage 2 before it; touch lock-ons noted apart), the encounter had at least one W1 burst, and the Relay was on screen (PlayerSeesRelay with RelayLit) for at least 1.0 s in total within the 5 s before the catch. Report the share of fair catches and, for the others, which part failed (no warning, no burst, never seen). The 12-06 catch ("你没看见他在你后边") would fail the last part.
- **Round 1's questions** are in `research/tutorial/30_playtest_plan.md` §6 "Round 1 of the lamp build" (教程设计, 12-09): Q5, Q5b, Q5c and the no-hint rule kept; Q5d (the emergency-lit area), Q5e (the show stop recalled), Q5f (would you walk into it) added.
- **Tests (MIT, 关卡设计):** G7 as amended and G7b (RELAY §3.2): no shed without presence 3.0; every shed relit by last presence + 90 s; nothing sheds while not OnMap; never the excluded cells; no burst lamp in the Relay's room and none while it is in the player's room set; at most one change per lamp per 20 s from Shed (0 added flashes); "no ambient Stutter on 0.55 s slots"; NextFloor clears.
- **Captures (Lighting, 游戏视觉):** §2.4 and §3.1's targets.
- **Bots (关卡设计调研):** §6 item 12; G-g must pass before the playtest.
- **Round 0, Dec 10 (no build):** the kit in DIARY12 (no hints on lights, sounds or arrows; Q5, then Q5b "Did the lights ever do something that meant something to you? What did it mean?" and Q5c "Did you notice lights flickering on their own? Did that mean anything?"; events CSVs kept; captions on for every second player). Captions-on players reading the lights much better means a noticing gap (size, §3.1); both halves equal means a meaning gap (pairing, §4). Code the video at every "w1 burst" row against control moments. This is the baseline. The placard is one of its conditions: a build cut from main before 12-09 16:59 prints the old line 3 ("IF THE LIGHTS DIM"); one cut after it prints the reprint (lines 1 and 3 and the wall-arrow item, VL572), a written cue for the lights and the arrows. The build number written on each file tells which.
- **Round 1, after step 1:** Classic vs Brownout in one build, alternating players, plus the ground. Targets (SP): at least 50 % name the lights unprompted (Q5); at least 70 % say "near / coming" when asked (Q5b); at most 20 % read ambient flicker as a warning (Q5c); "What did it mean when an area's lights were out?" at least 6 of 9 say "it was there / its area"; a reaction within 3 s of a burst exceeds the control rate by 0.3 or more from the 3rd burst; at least 2 paired trials per player in the window; at least 90 % of catches preceded by a burst; no "chased too early" complaint. Record viewing conditions (12-06: an iPad outdoors).

## 8. What this changes elsewhere (all recorded 2026-12-09)

| Rule (source) | Now |
|---|---|
| Red 10-03: "The lights do not dim where the monster is" (RELAY header) | Holds for W1's bursts only; its circuits go dark where it lingers (A97) |
| RELAY §3.1 "Lamps never dim where the Relay is" | Narrowed to W1 |
| G7 "no burst lamp within 2 cells of the Relay" | No burst lamp in its room, none while it is in the player's room set; G7b added |
| §9.2 "Never at the Relay", "lamps mean only near" | W1 never at the Relay; lamps also mean "its ground" |
| §9.6 "Never: marks the Relay's position" | Stays for the walls; the arrows wait for the first burst |
| Rule 11 "Cues are never a radar" | The ground as in §2.7 is not a radar (RULES 11, Red's word); live position still is |
| §9.2 EGRESS stage 1 fiction ("the panel switches your compartment to emergency power") | Emergency power marks its compartment; W1 needs its own line (叙事设计) |
| Floor bands, Strong (Red 11-12) | Pressure Dim only, no Off |
| The station take's dim (research/narrative/60_onboarding_floor1_copy.md §3) | The set dies; the room does not go dark |
| RelayLit (RELAY §8) | True in its own shed circuit within 16 m |
| Ambient lamp odds (RELAY §12) | §3.2's rows; Stutter one dip |

## 9. Open (not decided)
- The arrows' calm route +30 m per shed cell (default: unchanged).
- A floor-1 glimpse under A40 (not now).
- M5, the chase sag (the §9.4 chase wave built as a sag of the player's room set at x0.5): a later playtest arm if chases feel unlit.
- The phone's raise dim (x0.80, A76 is Red's) as a vignette instead, so "the world dims" means only the lamps: not decided.
- ~~A CAUGHT line naming the cause after the run.~~ Decided 12-09 (A100, Red in 教程设计's chat: "Q2 加，用报警记录的口吻"): the card says why it came, how it found you and what happens next, in the alarm-log voice (`research/tutorial/20_requests.md` TR5). Captions never turn on by themselves (A101).
- Step 2's far pools, and the straight-run bias: after step 1's playtest.
- ~~The printed placard.~~ Red 12-09: "Yes, update it": the running 平面视觉 session reprinted line 3, with TR4's lines (Red "改" in 教程设计's chat); art in main 14:01 (VL572), in the game 16:57/16:59 (游戏视觉; §3.5).

## 10. The square lamps (L11, Q2) across the game (Red 12-19; A111)

- **Red's words.** 12-19 10:37 (the lighting chat, E local_e48c84f4): 「…可以让灯比如说在室内的环境（并非高楼层）变成正方形的小一些的灯，然后让等的排列变得更加密集一些」. 18:12 (lighting_zones chat local_1976b70b, on the zonesR9 a_lamps film): 「这个选择Q2」. 18:27 (系统设计's chat, a plain user turn): 「另外的对话目前已经把游戏做成了小正方形的方灯，然后我需要你基于这个去把整个游戏的光照烘焙替换成小的心布局的方灯，同时通知所有对话还在利用旧的长方形灯的替换成新灯。」 (心 read as 新).
- **What exists (read-only sweep 12-19 18:35-19:00; `~/FrontRoomsVisualWork/system_catchup/square_lamp/sweep_result.json`).** Main has the L03 troffer only (2'x4', one a 3 m cell). L11, the 2'x2' version (lens 0.510 x 0.524 m on one 0.6 m tile, Blender-baked lens maps, a desktop depth lens, a 66-tri phone lens), is staged in `W/zone_lamps/lamp_square/stage`, not landed, no 批准落地 yet. Q2 exists only as clone-only prototype code in `W/proj_zones` (`Assets/Scripts/CloneOnly/FrontRoomsZoneLookProto.cs`: it builds L03, hides it and hangs two L11 near the player); there is no production placement. The square lamps are in the films, not yet in the game.
- **What "the bake" is.** The lamps are realtime: one spot Light a cell (`FrontRoomsMapWorld.BuildFixture`). The only stored lighting bake is the four map zone reflection cubes in `Assets/Resources/Rendering/Reflections` (Refl_Level0, Refl_DeadLamp, Refl_Office, Refl_Tall), captured under L03 on 12-05; they also show in the title rooms, the start rooms and the floor 1 station. The pool cubes, the stair and Run! probes, the cover render and the shed look hold no troffer. L11's own lens maps are Blender bakes (lamp_square's, done).
- **Rulings (系统设计, 12-19):**
  1. **A lamp in every rule is a cell:** one `Fixture (x, y)`, one Light over the cell centre, one mode, level and override list. In a Q2 cell two L11 lenses hang under it at cell-local (1.5, 0.9) and (1.5, 2.1), both named `Lens` (the first kept as `panel`, which tools read by reflection), driven by the same property block. Light counts and budgets (22 on handhelds, 118 on iOS), wall rows, room tone, W1's sets, the circuits, RelayLit, the way cues and telemetry stay per cell; telemetry calls them 'lamp cells'. No Light per L11: it would double the Lights within 16 m past iOS's 118, and a second lit Light in a cell gets no wall row.
  2. **Two dark lenses side by side still mean only the Relay (A98):** in Q2 cells an ambient Dead reads Dim, as always-lit has it (`research/lamp_warn/30_always_lit.md`, Red's ask, a proposal); the rule is moot once always-lit lands. Q2 lands with always-lit or after it, which is what Red saw in the films (`zones_map_patch.py`).
  3. **Scope:** every L03 under the Tall height in the whole game: map cells (stations and pool rooms come through BuildFixture), the start room and title corridor (`FrontRoomsRoomStream`), the title vignettes, and the structure scenes at standard heights. Tall halls (5.4 m) and tall structure ceilings (e.g. SP1's grid) keep L03 (「并非高楼层」, as filmed). Pendants, wraps, stair lamps, the emergency heads and the Relay's lens keep their own. zone_lamps' table entry "L03 in the title corridor, start rooms and station" is superseded. For the 12 m stream rooms 游戏视觉 lays the L11 out in Q2's look: squares on tile centres, every other tile on the lamp columns, about the map's density, one Light for each of today's Lights.
  4. **No build round is held.** 总控 confirmed this at 19:1x. Red has asked it for incremental builds, rebuilt as content lands, and its watcher rebuilds after every build-relevant landing once LANDINGS has been quiet for 10 min. The switch therefore goes into the first build after it lands, and the App Store media are re-recorded after it (`handoff/store.md` §3).
- **Build list (each part through its own gate and owner OK, then one combined test, rule 25; Red's 批准落地 where the row needs it):**

| # | Owner | Work |
|---|---|---|
| Q1 | lamp_square (local_1976b70b) | Finish and land the L11 kit: the lens v2 fixes, the maps, the gate, the check run, the A\|B sheet to Red, 游戏视觉's owner OK, Red's 批准落地. Give L11 users `IsSquareLens` beside `IsKitLens`; record the dust-shaft gap; sync proj_zones' kit to the stage; hand the Q2 rule (offsets, the Tall and pendant exclusions, squareGain) to 关卡设计; update the zone-lamp table in `W/zone_lamps`. |
| Q2 | 关卡设计 (map, local_6d3db2ae) | Production Q2 in `BuildFixture` (one Fixture, one Light, two L11 lenses; Tall keeps L03; pendants kept); the Fixture record's second lens (WriteEmission, LensDue, the tool checks); Q2 variants in the structures kit and hub at standard heights and both lenses in the Look lamp list; Dead reads Dim in Q2 cells until always-lit; the plan view; the title-time preloads; the fixture tests run once. |
| Q3 | 游戏视觉 (visual, local_b614ae2a) | `FrontRoomsLampKit.ForCell` returns Square for non-Tall troffer cells; GlassRT's `LampRec.lens` as a list; RoomStream (start room, title corridor) and the title vignettes on L11; Office room markers and the renovation crossings keep out the two L11 tiles; the Relay body's lamp buffer (12 to about 24, contact per L11); dust shafts per lens; the warm pass warms both lens slots; V1's k and the Relay's lens re-measured against L11's p99. |
| Q4 | Lighting (lighting) | The air's lamp table reads both L11 lenses at their own size; `LIGHTING_SPEC.md` and `research/light_design` for two L11 a cell. |
| Q5 | 游戏视觉 | **The re-bake:** once Q1-Q3 are in, recapture the four map cubes (FrontRooms > Rendering > Capture zone reflection cubemaps, or `FrontRoomsReflectionCapture.RunBatch`, in a clone with graphics) and add the lens materials to `WarnIfStale`, which today cannot see a lamp change. Refl_PoolLevel waits on Red's pool pick. |
| Q6 | shader_prewarm | Re-trace the prewarm set (it lacks `FrontRooms/TrofferLensDepth`) after the landing. |
| Q7 | tech_art_warn (local_7a015855) | Frame time on an iPhone and an iPad before and after (lamp renderers per non-Tall cell go from 3 to 6 on desktop, 1 to 2 on phones); the per-pixel flash check on the landing build (the Q2 films read 18.8 % of a tile, the limit is 25 %). |
| Q8 | telemetry | Name the counts 'lamp cells' in `research/player_data/CONTRACT.md`. |

- **Until it lands** every film and capture shows L03; lines that film say so when they send to Red, and re-sync their clones after the landing before they film lamps again.
- **Told 12-19 19:0x (系统设计):**
  - Tasks, sent to the chats and delivered: lamp_square + lighting_zones (local_1976b70b, Q1); 游戏视觉 (local_b614ae2a, Q3 and Q5); 关卡设计 (local_6d3db2ae, Q2); 总控 (local_5fbb5d4f: the build round, the App Store media, its own rows); tech_art_warn (local_7a015855, Q7).
  - FYI, sent: visual_snow and visual_threat_marks, delivered; map_chase + map_firstroom (local_61ba45b3), delivered; interaction_caught and interaction_clip (local_16101491), queued.
  - Inboxes: lighting (Q4), shader_prewarm (Q6), telemetry (Q8), modeling, level_space, with copies for map, visual and store.
  - Not told: zone_lamps and water, which have no inbox (their briefs are their own state files). lamp_square takes zone_lamps' table.
  - Not affected: sound (one Light a cell), settings_quality, tutorial, narrative, the graphic lines, wayfinding, playtest, map_events, map_run, course, hide_cabinet and desk_quake, visual_chase_t2, and promo (its door-only stills).
- **Accepted 19:1x:**
  - **Q1, lamp_square.** Its order: the lens v2 review, the rebuild, the gate, the proj_zones check run (after the zonesR11 films, about 19:35), the A|B sheet to Red, 游戏视觉's owner review, then Red's 批准落地 with A3 as "land it with the map switch". It sends 关卡设计 the Q2 spec once the kit's API is final, then does the zone table. IsSquareLens is already staged.
  - **Q2, 关卡设计.** A read-only study of every map-side site comes first. The package follows once Q1 is in main, landing on Red's 批准落地 in its chat.
  - **Q3 and Q5, 游戏视觉.** The L11 owner review stays in its own chat. The readers and the re-bake go to a 游戏视觉 sub-chat, which 总控 starts or assigns and which reports to this line.
  - **总控.** No build held. The App Store media are re-recorded after the switch. None of its rows films ceilings.
- **Where it stands at 21:0x (nothing in main yet):**
  - Q1, lamp_square: the v2b fixes are running (wf_041e26d9-9cb). Then the maps, the gate, a message to visual_square_q2, 游戏视觉's owner review, the proj_zones check after zonesR12, the A|B sheet and a walking film to Red, and Red's 批准落地.
  - Q3 and Q5: the 游戏视觉 sub-chat visual_square_q2 (local_7044998a, since 19:15). 总控 also gave it Lighting's `FrontRoomsAir.Lamps` / `.Dust` contract (`~/FrontRoomsVisualWork/apply/square_q2_air_contract`), so Q4's air comes in its package.
  - Q2, 关卡设计: q2_square (13 files; plan `~/FrontRoomsMapWork/integration/q2_square/PLAN.md`). It lands together with visual_square_q2's 15 files and the air contract after Q1, 游戏视觉's files first. The four cubes are re-captured under the v2 lens.
  - Q6-Q8 wait on that landing.
- **Open for Red:** the Tall rule as filmed (Tall halls keep the long lamp); wraps and pendants stay as they are; 批准落地 for L11 (lamp_square) and for Q2.
