# Always lit: lamps steady by default, flicker only when the Relay comes (proposal)

Status, 2026-12-20: **B1 and B2 are in main** with the black and white round the Relay (Red 02:06 in the lighting_zones chat: 「我预览了目前这样可以，给我直接合并到主工程。」): while `FrontRoomsWarnLook` runs no map lamp flickers, fails or strikes by itself (`FrontRoomsMapWorld.LampsSteady`; a Dead one burns Dim), and every lamp within 27 m of the Relay's way to it flickers by its own distance, out within 7.5 m. The level profile's `warnLook` (or `-warnLookOff`) switches all of it. Still a proposal: A1, A2, A3 (areas dark until reached), B4-B6. The text below is the proposal of 2026-12-19 as written, 游戏视觉 (visual line). Red asked for it through the course session (local_bfb187e4):

> 「基于灯光的原理，我希望之前玩家走到特定的区域的时候灯光才亮的这个逻辑可以优化，变成所有区域默认常亮，并且如果没有怪物则不会闪烁，只有怪物迫近之后才会闪烁。」

How this was checked:
- Read-only code read of main on 12-19, 08:0x–08:2x. Several lines were landing at the same time; `FrontRoomsWarnLamps.cs` was read at its 08:04 version.
- Line numbers are main's at that time. The key items were re-checked by hand: start lamps, `lightRadius`, the tier odds, `territoryShed`, the handheld light budget and `Level()`.
- Anything marked *(code read)* was read in code but not run.

Names (12-19, the course session's note): **the lamp warning** is systems.json W1, today's 30 m / 18 m brownout; **the wall W1** is the chase-signals research's wall change (live round the Relay, and its traces).

## 1. Today: what keeps an area dark, and what flickers without the Relay

### A. Dark until reached

The map itself is never "dark until you get there" by a trigger. No map door, sign-in, terminal or anomaly cues a lamp. The darkness comes from four places.

| # | What | Where | Behaviour |
|---|---|---|---|
| A1 | Title and start stream rooms | `FrontRoomsRoomStream.cs` (`ResetRoomLights` :2007, `ScheduleRoomLight` :1026, `ConfigureLightProfile` :2021); `Rendering/Title/*` | Every lamp starts off.<br>When the door into the room finishes its swing, each lamp strikes after 0.4–2.2 s, with 0–5 flicks, then rises over 0.45–1.6 s.<br>Some lamps are dead or failing by odds: Lobby 2 % / 10 %; title families 0–10 % dead, 0–14 % unstable.<br>An unlit room is black: lamp light stops at its walls (`Lighting/FrontRoomsStreamLight.cs`), and the fill light is held off (`Lighting/FrontRoomsFillHold.cs`). |
| A2 | Map lamps round the start area | `FrontRooms3DGame.cs` :1230 and :2186 set `StartLampsNorth/South = 0`; rises at :2264 (start door, 0.6 s) and :2433 (leaving the start rooms, 1.2 s) | Floor 1's reception is behind the start door, so its lamps wait for that door. |
| A3 | Distance | `lightRadius` 16 m (`Assets/Levels/FrontRoomsLevel0.asset` :51); room tone floor 0.3 | A lamp's real light is on only within 16 m; past that only its lens glows. Far areas therefore read dark until approached *(code read)*. |
| A4 | Floor change | `ExitLamps` → 0 over 0.3 s, then the floor changes in the dark | A transition cut, not a fault. |

### B. Flicker, failure or darkness with no Relay near

| # | What | Where | Behaviour |
|---|---|---|---|
| B1 | Map lamp temperament | `FrontRoomsMapWorld.BuildFixture` :4660, `Level()` :5308; odds per tier in `FrontRoomsLevel0.asset` :81ff | T1: .84 steady, .05 stutter, .04 failing, .03 dead; rising to T5: .64 / .12 / .10 / .09. The rest are Dim.<br>Stutter: a dip every 5–20 s. Failing: sways 0.25–0.70 with drop-outs. Dead: dark, with a strike every 8–28 s.<br>Steady lamps carry a ±2 % shimmer; Dim lamps ±3 %. |
| B2 | Authored lamp tables | `Assets/Levels/Modules/*.asset`, e.g. Tall_PillarHall: 10 Dead and 1 Failing | Rooms built with dead or failing lamps on purpose. |
| B3 | Floor bands (floors 2+) | MapWorld :7985 | Pressure lamps are Dim (lit, darker). |
| B4 | Pool metal-halide lamps | `FrontRoomsLampKit.cs` :454, MapWorld :8345 | A Failing one goes out every 32–58 s, then takes 8 s to cool and 24 s to warm. |
| B5 | Run! rooms | `RunRig.cs` :498, :739 | The armed room's tube stutters. The alarm trip (player-caused) gives 0.35 s of black, red, then 12 dark pulses. |
| B6 | Stream rooms' failing lamps | `FrontRoomsRoomStream.cs` :1035 | Sway 0.16–0.46 forever, with drop-outs. |

Reduce Flashing (Settings, off by default) already calms B1, B5 and B6. Stutter and failing become one slow sag, and Dead strikes stop.

### C. The Relay's own (kept)

- **The lamp warning** (systems.json W1, `FrontRoomsWarnLamps.cs`): stage 1 at W ≤ 30 m and stage 2 at W ≤ 18 m (exit past 36 / 24 m). Each burst sags the room set's lamps to ×0.30–0.40.
  - During a warning it already holds the room's Stutter/Failing lamps steady and its Dead lamps dark. Today's game already mutes ambient flicker while warning, but only in the player's room.
- **v2 field** (clone only, filmed 12-19): each lamp follows its own distance to the Relay. It flickers harder and dims toward out from 34 m. Ambient flicker is silenced.
- **Territory shed** (`FrontRoomsTerritoryLamps.cs`; `territoryShed: 1` in `FrontRoomsLevel0.asset` :69, Red 12-16):
  - A circuit goes dark where the Relay lingers.
  - It stays dark until the Relay's last presence plus 45–90 s (at least 20 s).
  - At most 6 circuits per floor.

## 2. The change

The rule: **a lamp is steady at its own level unless the Relay is coming.** Only the Relay's warnings (the lamp warning's 30 m and 18 m stages, or the v2 field if Red takes it) make lamps flicker, dim or go out.

| Item | Today | Proposed | Code owner (RULES rule 3) |
|---|---|---|---|
| A1 stream / title rooms | Dark until the door opens, strike flicks, dead/failing odds | Lit when built (`ActivateRoomLightImmediately`), no strike flicks, odds 0; `DimRoom` keeps rooms lit | 游戏视觉 (`FrontRoomsRoomStream.cs`, `Rendering/Title/`) |
| A2 start lamps | Held at 0 until the start door / leaving the start rooms | Lit from the first frame | 关卡设计 (`FrontRooms3DGame*.cs`) |
| A3 far areas | 16 m of real light, room tone floor 0.3 | Keep 16 m of real light. Raise the room-tone floor (0.3 → about 0.45, to be filmed) so far rooms read lit (§5) | 关卡设计 (`FrontRoomsMap/`), number signed by 游戏视觉 |
| A4 floor-change cut | 0.3 s to black | Keep: a transition, not a fault | — |
| B1 temperament | Stutter / Failing / Dead by tier; ±2–3 % shimmer | All Steady or Dim; no shimmer. Tier odds → stutter 0, failing 0, dead 0 (`FrontRoomsLevel0.asset` + `Defaults()`) | 关卡设计 (`Assets/Levels/`, `FrontRoomsMap/`); numbers signed by 游戏视觉 |
| B2 authored tables | Dead / Failing lamps in modules | Dead → Dim, Failing → Steady (the room keeps its darker corners) | 关卡设计 |
| B3 floor bands | Pressure lamps Dim | Keep: Dim is lit and steady | — |
| B4 metal-halide | Failing cycle | Steady. Keep the knock-out by a lamp-warning sag (the Relay's) | 游戏视觉 (`Rendering/`) / 关卡设计 (MapWorld) |
| B5 Run! rooms | Stuttering tube; alarm pulses | Tube steady. The alarm trip is the player's doing, not a fault: keep it (Reduce Flashing already removes the pulses) — **Red's call** | 关卡设计 |
| B6 stream failing lamps | Sway forever | Steady | 游戏视觉 |
| The lamp warning's hold of ambient flicker | Needed (room lamps can flicker) | No longer needed: nothing to hold | 关卡设计 |

Code that assumes dark or broken lamps exist, to check when building it:
- RelayLit: the Relay is perceivable only where the lamp level is ≥ 0.15 within 16 m.
- The DeadLamp reflection cubes (`FrontRooms3DGame.cs` :3068).
- The show stop and the floor-1 set piece (they use the territory shed).
- Inspect exposure.

## 2b. What the player sees when the Relay comes: a flicker, never "all the lights dim at once"

Under always-lit the only lamp warning is a **flicker**. The lamps nearest the Relay flicker first and hardest. They never all sag together, and they never go fully out.

- **Today's lamp-warning brownout** (systems.json W1) sags every live lamp in the player's room set to ×0.30–0.40 at once for 1.0–1.5 s. That is "all the lights dim at once".
- **v2** flickers each lamp by its own distance to the Relay. The lamps near it dip deeper and more often, so the room reads as flickering toward one side, not as one dimmer switch.
- **The chase-signals decisions settle the rest.**
  - Red, 12-19 09:00 「全部按推荐」 and 09:13 「暗电路交给 W1 的痕迹」 (chase-signals chat): the lamps only flicker and never go fully out, and no circuit goes dark for it.
  - So v2 needs a floor. Today it falls to ×0.04 at the Relay; it should stop at about ×0.12–0.2, to be filmed.
  - The darkness it used to leave behind becomes the wall traces (the wall W1).
- **The words must match.** 教程设计 set S3's line as "When the lights flicker, hide.". The placard's line 3, its line 2 and the arrows' legend will say "flicker" (words by 叙事设计).
  - Red's 07:57 placard line 3, "IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA OR HIDE.", describes today's brownout and no longer matches.
  - 叙事设计 waits for Red's pick here before changing it.

## 3. Territory shed: the conflict, for Red

**Decided (chase-signals chat): Red 09:13 「暗电路交给 W1 的痕迹」, confirmed 09:56:24 「确认 (c)，关掉 territoryShed」: the shed goes; the wall traces (the wall W1) replace it.** The switch (`FrontRoomsLevel0.asset` territoryShed) is 关卡设计's territory_off package, which lands with CS2 and CS6. FrontRoomsShedLook.cs (A97 item 7) is this line's to retire. That is option (c) below, with the traces in place of the darkness. The table is kept as the reasoning.


Red turned the shed on on 12-16. It leaves a circuit dark for 45–90 s after the Relay has gone. Under the new rule a dark room would mean only "it is here or coming". Darkness after it has left breaks that, because the player cannot tell "it is coming" from "it was here a minute ago".

| | What | Meaning of a dark room |
|---|---|---|
| (a) | Keep the shed as it is | It is near, **or** it was here in the last 1–1.5 min |
| (b) | Relight when the Relay is past the warning's outer edge (36 m, or 34 m with v2) plus about 5 s | It is near, or was here moments ago |
| (c) | Turn it off; with v2 the field already darkens the lamps round it live | It is near (only) |

Recommendation was: **(c) with v2, (b) with today's lamp warning.** Red took (c) on 12-19 (confirmed 09:56), with the wall traces. 教程设计 moved S3 and the show stop to the wall W1 and its traces (its 10_proposal §3c, CS1–CS5), so no separate dark moment is needed.

## 4. Effects on v2 and the lens fill

- **v2 becomes clearer.** v2 already silences ambient flicker while it runs. With always-lit as the default, every flicker the player sees is the Relay's, which is exactly the read Red wants.
- **The lens fill is unchanged.** It is keyed to the darkness of the Relay's own cell. Under always-lit that darkness comes only from the Relay's own field (or a shed circuit), so the fill shows only round the Relay.
- **The arrows' glow** in the dark (and the keyed glow being filmed now) shows only where the Relay has darkened the lamps.
- **RelayLit** reads the lamp level. With v2 the Relay's own surroundings go dark, so it can hide within about 6 m (P8). The lens fill answers that. Always-lit does not change it.

## 5. Performance (iPhone, iPad)

- **Real lights within 16 m: no change.**
  - Every map lamp within `lightRadius` is already a real spot light.
  - At most 93–94 lamps fall within 16 m, against the iOS budget of 118 (`FrontRoomsMapWorld.LightBudgetHandheld`: URP's 128 less 10, from the project's URP config).
  - Dead lamps turned steady add a few lights (3 % at T1, 9 % at T5), well inside the budget.
  - Shadows stay on the nearest lamps (8 on handheld HIGH).
- **Stream / title rooms: keep the existing culling.**
  - A stream room has 12 spots, 4 of them shadowed; the title lights only the current and next room.
  - "Lit when built" should not switch on rooms further away. Lit-looking from far is the lens glow plus room tone, not more real lights.
- **Far areas: room tone, not radius.**
  - Raising `lightRadius` to about 22 m would put about 170 lamps in range, which binds the iOS budget and doubles per-pixel lighting.
  - A higher room-tone floor costs nothing on the GPU.
- **To measure before landing:** one tech_art FR Perf build on the iPad and an iPhone.
  - The start area and a floor-2 Tall hall, with the shimmer removed and the start lamps on from frame 0.
  - Frame time against today's build. Nothing has been measured yet.

## 6. Photosafety

- Removing ambient flicker removes most of the flashes a player sees today: Failing drop-outs, Dead strikes, stutter dips, the stream rooms' strike flicks and the Run! tube.
- What remains is the Relay's warning:
  - The lamp warning's flash rule (W1-B) stays: one flash pair per burst, at most one flash every 3 s.
  - The v2 films checked 0–1 flashes in their worst second (tile approximation), the same as today's films.
- Reduce Flashing still turns the warning into level only.
- One thing to watch: steady, brighter rooms make the warning's drop from lit to dark larger. v2's 0.35 s low-pass keeps it a fade, not a flash. Re-run the flash check on the first always-lit films.

## 7. Owners and who has to agree

- **Red: the design.**
  - Always-lit itself.
  - The territory shed (§3).
  - The Run! alarm (B5).
  - The room-tone floor, once filmed.
- **游戏视觉 (this line): code and numbers.**
  - `FrontRoomsRoomStream.cs` and `Rendering/Title/` (A1, B6) and the lamp kit (B4).
  - It signs 系统设计's numbers (Red, 12-19): the tier odds, the room-tone floor and the module table changes.
- **关卡设计: the map's code and data.** `FrontRoomsMap/`, `FrontRooms3DGame*.cs` and `Assets/Levels/` (A2, A3, B1–B5, the lamp warning's hold).
- **Lighting: the stream light standard.**
  - `Lighting/FrontRoomsStreamLight.cs` and `FrontRoomsFillHold.cs` have no owner in the RULES rule 3 table.
  - The `lighting` line (B) has been quiet since 12-06.
  - Under always-lit these two files need no change: rooms are lit when built, so the gate and the fill hold simply see lit rooms.
- **`zone_lamps` and `system`:** quiet for weeks.
  - `zone_lamps`: the pool lamps are B4.
  - `system`: its numbers are signed here now.
  - Neither has to act unless Red wants them to.

## 8. How it would be checked

1. Clone-only films, with the game's sound: the ladder, the retreat and the start area, before and after.
2. The flash check on each film.
3. One device build for frame time (§5).
4. Only then a landing package, on Red's 「批准落地」.
