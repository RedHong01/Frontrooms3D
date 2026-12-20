# Relay pursuit: audit and redesign (v2)

Status: **v2, approved by Red on 2026-10-21** (C02, with every §16 recommendation: "全部按推荐"). Red started the build on 2026-10-29 17:51 (总控's chat: "开始 Relay v2"). **Runtime v2 is not enabled:** it is built after the Alpha behind `FRONTROOMS_RELAY_V2`, and v1 stays the default until the bots pass (§13 step 4). *(Update 2026-11-01: the define has been in the Standalone, WebGL and iPhone defines since 2026-10-31 21:01, set by 交互设计 so that the body doors are honoured, so v2 up to V5 is compiled into the builds made from main; C02's gate has not been met, and Red decided C44 on 2026-11-02 11:08 (总控's chat on account E): "用 v2，测试过了才用", so v2 stays in the 11-03/04 playtest build only if the combined test's P0 chase and body-door rows pass, else the define comes off. V6, V7a, V7b and the Run! hooks stay off behind their profile flags. The playtest build 20261103-1434 (11-03 14:47, Mac and Windows) ships with v2 on: the P0 chase and body-door rows passed (总控); G1 to G8 are not graded. See the as-built bullets below.)* On 2026-10-04 the systems pass landed an isolated, pure-C# pacing policy core (`Assets/Scripts/FrontRoomsMap/FrontRoomsRelayDirectorPolicy.cs`); it is not wired to the current timed-release hunter and does not count as runtime v2. Every number in §4–§12 is a starting point for playtest (**SP**) unless it is marked **fixed**. v2 replaces v1 (same day) wholesale; §15 lists what changed and why.

**Systems landing 2026-10-04.** The policy core covers the director vocabulary and deterministic rules for `Arm`/first-run RELAX, Attention gains and decay, weighted call estimates, PENDING/drop handling, queued device calls, quiet-player sweep requests, Pressure, peak/cap → SUSTAIN → FADE, handoff budget, and `NotifyAway` → RESTORE/RELAX. It is deliberately an adapter seam: no old release/leash behavior, map navigation, sound implementation, lamp look, wallpaper, narrative, or mobile build was changed. Wiring waits for Step 0 and the map-owned path/Arrive contracts.

**Level-design Step 1 landing 2026-10-04.** `FrontRoomsMapPathField` now supplies the player-rooted 45 m octile field, opening costs, bounded source fields, Relay-rooted estimates, `WarningDistance`, hysteretic `WarnStage`, and the 10 Hz `PlayerSeesRelay` hook. These values are measurement-only: no v2 director, lamp, audio, sight-lock, or movement behavior is enabled. **Correction (2026-10-08, 系统设计):** one gameplay change did land with it. `Noise()` now tests **path** distance through the field (shut door +9, window +9, walls block) instead of the flat straight line (b5f381f / 6ca3b3c, 10-04 ~14:05, after the Step 0 runs at 12:22–13:00). The radii and hearing ×1.4 are still v1's. So the Oct 4 Step 0 reports are pure v1, and any run on main since then is "v1 + path hearing". The field invalidates on player-cell, streaming-topology, and door/window edge-state changes. Step 0 remains the only reconciled runtime evidence (54/54 PASS); Step 1 runtime acceptance is still pending the Unity compile/test pass.

Written by the chat 怪物追捕机制设计审计 (systems), with:
- **关卡设计** (map / Relay code owner): level design, feasibility. Peer chapter `research/relay_pursuit/20_level_design.md`.
- **Design the narrative of the phosphor wallpaper print** (narrative): fiction. Peer chapter `research/relay_pursuit/30_narrative.md`.
- v2 was produced by a workflow: code verification of every v1 claim, a research pass (sources in §17), three competing proposals, a judge panel (player experience, buildability, robustness), and a review round of 50+ findings. All blockers and majors from that round are applied here.

**Decided 2026-12-19, 19:5x: rule 11 rewritten.** Red, in 系统设计's chat (a plain user turn): 「按这段改」, to the text in `research/relay_pursuit/50_lamp_territory.md` §2.7 (`systems.json` A113). The new rule:
- Cues show where the Relay is only in the world and only near it, never on the HUD, the phone, the plan or the map.
- The walls change round it while it is within 12 m and in sight (through glass too, never through a door or a wall), and leave traces where it lingered.
- The lamps warn by its path distance. In the zone look, the nearer lamps look more wrong, and those in the core may go out, while its own lens light keeps it visible.
- The arrows guide the way out, with A112's exception inside the zone rings.
- No circuit stays dark after it leaves.

§9.7's dark circuits are retired: territory_off landed 12-19 19:00, and their dwell count moved to the wall traces (A110). §9.6's never-mark rule now holds for the arrows only.

**Decided 2026-12-19: the wall arrows point toward the Relay inside the zone look's rings (Red 19:27:17 in 分区光照's chat, a plain user turn checked in its transcript: 「指向怪物」, to 灰色区域里的箭头：指向怪物，还是指向出路？; `systems.json` A112).** Inside the near ring and the core every wall arrow points one step along the path toward the Relay. Outside them §9.6 holds as written. This reverses §9.6's "Never: marks the Relay's position" and the 10-22 pressure-route ruling inside the rings, and 教程设计's D4 there. RULES rule 11 carries the exception. Not built: the zone look is clone-only and lands with the lighting_zones package. Also 12-19 (A111): the ceiling lamp becomes two square L11 a cell (Q2) under every non-Tall troffer ceiling; a lamp in every rule stays a cell (`research/relay_pursuit/50_lamp_territory.md` §10).

**Decided 2026-12-09: darkness becomes the Relay's ground (Red, in 系统设计's chat 灯光怪物指示逻辑: "全部按推荐" to L1-L4; `systems.json` A97-A99; build spec `research/relay_pursuit/50_lamp_territory.md`).** Red's problem, the same day: "当前的灯光indicate怪物在哪里的逻辑没有明确的被玩家感知到". An 8-agent study (notes `~/FrontRoomsVisualWork/system_catchup/lamp_territory/` 10-80) found the lamps never change near the Relay (the exclusion below), ambient Stutter copies W1's rhythm and dips deeper, W1's dip is small and brief, light exists only within 16 m of the player, darkness means other things (the EXIT band, the key take), warnings are rare and rarely followed by a sighting, and nothing teaches it; the 12-06 playtest agrees.
- **A97 (L1), variant B in two steps.** Lamp circuits (4 x 4-cell blocks; a room of at most 16 cells or a Tall hall is one) go dark where the Relay lingers (presence 3.0: about 3 s standing, 5 s of slow work; travel and chase add nothing): all lamps off together, a relay clack, the hum gone, battery twin-head emergency lights on; relit 45-90 s after it leaves; at most 6 a floor; never the EXIT's 5 x 5, the start area, X, the pool or an armed Run! room. "Near" stays W1, rebuilt as a whole-room brown-out (x0.30-0.40, 1.0-1.5 s, never off, all or none), the lenses dim with it (V1), and the arrows wait for the first burst. Step 2 (far pools, so a dark block reads at 20-30 m), after step 1's playtest. §9.7.
- **What it reverses.** Red's 10-03 follow-up "The lights do not dim where the monster is" now holds for W1's bursts only; §3.1 and G7 amended, G7b added; "lamps mean only near" no longer holds (lamps also mean "its ground"); §9.6's "Never: marks the Relay's position" stays for the walls. Rule 11 ("Cues are never a radar"), read on Red's word: a coarse, lagged ground seen only in line of sight is not a radar (`T/RULES.md` rule 11 amended).
- **A98 (L2), "off" belongs to the Relay.** Ambient lamp trouble thinned (T1 non-steady 38 % -> 16 %) and Stutter becomes one dip, never W1's rhythm; no two dark lamps side by side; the EXIT band Dim only, no Off; the key take must not darken the room, and the first send waits until the player is 2 cells out of the station or 12 s; placard line 3 "IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA."
- **A99 (L3), the first lesson.** The run's first encounter opens with a staged sighting: the Relay stands 4 s in a circuit the player can see 15-30 m away, which sheds, while the player's room sags. Then a 10-minute learning window (dry spell 120 s at T1, sweeps to W 16-20 m, no lock-on beyond 9 m). A40 stands.
- **L4.** The Dec 10 playtest is the baseline: no hints on lights, sounds or arrows; Q5b and Q5c added; events CSVs kept; captions on for half (Course/DIARY12.md).

**Decided 2026-10-21 alongside v2 (系统设计 records them in `system_design/systems.json`):**
- **C10, warnings on v1 now.** Before the next playtest, W1 (your room's lamps) lands first, and W2 (muffled steps) follows when 声音设计 delivers it. The any-range 2D stingers, the release clicks and the straight-line heartbeat (§13 sound list items 1, 2 and 4) go in the same sound pass as W2; they no longer wait on `UsesArrive`. **C30 (Red, 2026-10-22, in the 系统设计 chat: "C30 选 1"):** items 3 and 5 go in that pass too. Tension follows the stage, and the presence drone plays only at stage ≥ 2 or in sight, with the steps' path gain and muffle, on a new `Relay/Hum` event until v2's coil hum. 声音设计's package applies it with `--c30 both`. **Landed 2026-10-22 15:23** with the WarnBurst hook (Game 380ff7d4): W1 and W2 now both run on v1.
- **C22, the exit** *(in main since 2026-10-22 15:39, 关卡设计: the EXIT planner, the stairwell and floors; the EXIT starts unlocked until the station's floor key lands)*. Each floor has an EXIT. **The stairwell is a safe zone (A27, Red, 2026-10-22, in the 游戏视觉 chat: "这种楼梯间其实是安全区").** It follows the sanctuary rules (§10 "Sanctuaries"): the Relay never plans into it, never catches or spots inside it, and never breaks its door; a chase that reaches it is lost at the door. 关卡设计 builds this on v1. A stairwell behind it leads one floor deeper, and a run still ends only when caught (Red's 10-02 rule holds). Once it is built, §9.6's calm FLOW route points at that EXIT (**C24, decided 2026-10-22, option A**): a path field seeded at the EXIT door with hearing's opening costs, glass impassable, never reading the Relay; while the EXIT's chunk is unbuilt, the nearest built border doorway that brings you closer to it. **Amended the same day (A20)**, after the tutorial made the EXIT locked: until the floor key is taken, the route points at the station (the beacon's path field), then at the EXIT. That way the arrows and the TV beacon never pull two ways. Map-side spec: `research/cue_driver/MAP_ROUTE_SPEC.md` (关卡设计调研).
- **Locks on v1.** The open after a key turn keeps v1's normal door noise, and trying a locked door stays silent. The 6 m unlock and rattle come with v2's verb table (§7).
- **Floor 1's first send is the one exception to §5's W ≥ 42 m Arrive rule (C32, decided 2026-10-22 in this chat; tutorial, after the Alpha).** *(Since 2026-10-30 (A40) this gentle arrival belongs to the run's first send wherever it happens, and the send no longer follows the key take: see the next bullet. The arrival rules below stand.)* One second after the Floor 1 station key is taken, the Relay arrives unseen at W 22–30 m, on the station's far side from the EXIT and never within 2 cells of the walk back. If no cell fits, the band widens to 18–34 m, then to ≥ 14 cells, and each fallback is logged. Stage 1 starts on arrival, so the first lamp burst comes 1.3–2 s after the take, before a prompt player reaches the EXIT. It is honest, because the Relay really is that near. The reason: hunt speed is 2.6 m/s against a 3.2 m/s walk, so from 42 m the gap never closes for a player who walks away, and W1 would never be taught. Every later send, and every floor from 2 on, keeps 42 m. **As built (10-29 15:08; live since the first-room switch-on, 10-29 19:17):** the first-send ladder is in `FrontRoomsMapHunter` (78cc5ec3). The 150 s fallback counts from the start door's shut, which is when v2 arms the Relay (§4); in main since 2026-10-29 16:58, live since 19:17. The shut is never the send itself (A26). Since M3/M6 (16:58) the send also needs the floor key taken. **W fix (V3c, in main since 2026-10-30 15:15, live on every path):** rungs 1 and 2 also need W ≤ 30 m at the cell, so stage 1 starts as it arrives. On seed 20388 the first stage 1 went from 51.3 s after the send to 0.02 s. **The bound stays 30 m, with no preference for nearer cells (ruled by 系统设计 on 2026-10-30 for 关卡设计).** Placements often sit at exactly W 30.0 (10 open cells). A player who walks away then drops stage 1 at its 4 s hold, after the first burst (0.3–1.0 s in). That is honest, and it teaches the right thing: walking away works. A margin of 2 m changes nothing for that walker, because W passes 36 m inside the hold from 27 m too. A hard bound would push more sends to rung 2, which gives up the far side.
- **No chase while the player learns Floor 1 (A40, Red 2026-10-30 in 关卡设计's chat: "我不希望在玩家onboarding的时候就被追逐，最开始的阶段应该是玩家开始熟悉游戏的阶段"; answers 按探索量延后 and 沿用到 B1).** Floor 1 sends no Relay until the player has explored 150 floor-1 cells outside the station, or 3 min after the start door shut. Taking the floor key no longer triggers that first send; the TV still dies. A Relay already out is still called to the station (A14: a hunt on v1, a device call on v2). *(Corrected 2026-10-30: this line said the take no longer sends it, which went beyond A40; the option Red picked ends "之后照常".)* The run's first send keeps C32's gentle arrival wherever it happens: on Floor 1 after the threshold, or on B1 if the player leaves Floor 1 first. It replaces A15's E1 gate on Floor 1, M7's leave-the-room gate and the 150 s fallback; the third-zone rung is dropped. **Step-in (ruled by 系统设计 on 2026-10-30 for 关卡设计):** the first send steps in after the tier's arrive delay (3 s at T1), not C32's 1 s, because that 1 s timed the send from the key take, which no longer sends. **The 3 min clock** is game time: it advances only in play, so close-ups and the settings menu stop it, the same clock as the tier (关卡设计, 10-30: `StationFallbackClock` = elapsed − the start door's shut). **Placement, re-anchored on the player** (proposed by 系统设计, accepted by 关卡设计 on 10-30): the first send arrives on the player's far side from the current FLOW target (the station before the take, else the EXIT), never within 2 cells of the player's FLOW route to it; the ladder is unchanged (22–30 m, then 18–34 m, then ≥ 14 cells, each step logged). This keeps C32's rule that the Relay never blocks the way the arrows point, wherever the first send happens. **As built 2026-10-30 12:41** (关卡设计; MapHunter dc88b1df, MapHunter.V2 c49809e6, RelayDirector 2c23228d, Game e51939cc, Game.RelayV2 7f56a6fb). `StationSendDue` fires on Explored or Fallback. Explored is `StationExploreCells` = 150, counted like the tier cells: no stream rooms, station or X. Fallback is `StationSendSeconds` = 180 s of play. The Left and third-zone gates never fire for players, and `StationSendNeedsKey` = false. The run's first send (`FirstSendDone`, kept through Park and Disarm) uses the station ladder on a station floor and `FirstSendPolicy.Generic()` elsewhere. Generic is anchored on the FLOW target (the TV before the take, else N): the far side by that target's field, no rung within 2 cells of the player's FLOW route, and behind the player when the target is past the 90 m field. On v1, floors ≥ 2 keep the release 3 s after the stairwell door shuts; on v2 the first dispatch is the first send. ChaseGrace follows the run's first send. Proof with the define off: plain 2554 sends nothing on Floor 1 (76 cells, 68 s); Floor 2's first send came on rung 1, 9 cells (27 m), far side, unseen, with grace on. **What it means for a direct player on Floor 1:** the Relay is not out yet, so the key take is answered only by the TV dying and the arrows turning to the EXIT, and the first threat comes on B1. The key plate must not promise a hunter (叙事设计's wording). **Measured** (关卡设计调研, 2026-10-30 13:14, `Verification/relay-baseline/onboard-20261030/SUMMARY.md`, 14 runs on main, v1, T1). An arrow-follower is at the EXIT 16.6 s after Space, so its first encounter is on B1; that round runs next with `-autopilotBotAfterExit`. Wanderers reach 150 cells 125–154 s after the shut, and noise never brings the send early. The first send is rung 1, 8–10 walking cells away (12–22 m straight), unseen, every time. Desktop walking (A36) was heard 0–3 times in 340–440 steps at T1. **Open: every first chase was a catch,** 8 of 8, the 0.6 s evader included. The chases started 3.1–8.2 m out at stage 2, 6 of 8 inside the 6 m near-grace, after 33–64 s of warning, and ended in 0.4–1.3 s. 关卡设计 measured the exact case on 10-30 with a clone-only log, and **the grace works as specified.** It ended at the first W1 burst, 15.6 s after the send and 0.6 s after stage 1 began, and M1 never held a burst back (7 bursts in the next 60 s). That chase started 5.7 m away with the grace already off, after 7 bursts. The close starts come from today's sight in the maze: the 12 m eye ray first sees the player at a corner or doorway. So the 8/8 goes to Red with HR16 (catch distance) and V4b's start distance. **C32 fix agreed** (系统设计, 10-30; 关卡设计 builds it after V3b): rungs 1–2 must also have W ≤ 30 m (WarnStage1Enter) at the placement. C32's band is on the path field, and stage 1 must start on arrival. In that run the send was 8 walking cells away but W > 30 m, so the first dip came 15 s late. Rung 3 and Arrive stay as fallbacks.
- **One gait rule on every platform (A36, Red 2026-10-30 in 总控's chat).** Desktop has the phone's three gaits: hold Shift for the slow gait (silent), walk (heard), hold Ctrl to run (ahead only, ±70°). So in v2 a normal walk is heard on every platform at every tier: loudness 9, heard only by the on-map Relay, while the panel's walk gain stays 0. The slow gait is the quiet verb. This replaces "walking is quiet" and the old walk loudness (0 at T1–T2, 3 / 4 / 5 m at T3–T5) below (ruled by 系统设计 on 2026-10-30 from A36). **As built 2026-10-30 12:29** (关卡设计, `FrontRoomsHunter.cs` 878fc0a7): one `walkLoudness` = 9 replaces walkLoudnessT3/T4/T5 and handheldWalkLoudness, so the v2 walk is 9 at every tier and on every platform. It is v2 data only and stays inert until `FRONTROOMS_RELAY_V2`.
- **V4b follows §4 as written (ruled by 系统设计 on 2026-10-30 for 关卡设计's V4b questions).** Pressure takes the highest applicable rate, not the sum of the rates, and a Chase adds +6/s (§4 Pressure). lockOnCap counts a lock-on only once its chase has lasted 5 s (§4), not at the chase's start.
- **V3b readings (关卡设计's build, 2026-10-30; confirmed or ruled by 系统设计 the same day).** (1) **Ajar is where the Relay leaves a door.** OPEN's leaf settles back to Ajar 30° over 1.0 s after the Relay passes. This is A12's "stays where it is left": the Relay leaves it ajar. A door the player moves stays where the player leaves it. (2) **A device tripped during a chase or a door break is heard and also queued.** Re-dispatch is never allowed in Chase or BreakDoor (§5), so the queued-trigger slot applies (§4: a device tripped when it cannot re-dispatch is queued; latest trip wins). It goes out when the Relay is Away, so an alarm tripped while fleeing still calls it later. The on-map ears may hear it too; Attention is not counted twice. *(Built 2026-10-30 15:15, V3c.)* (3) **A re-dispatch from the give-up beat's patrol is allowed,** within the encounter's budget. Patrol is neither a search after a sighting nor FADE. (4) **Withdraw's one OPEN may be any shut door on its own exit route,** not only the one it came through (§11). **The sweep's first leg (built 2026-10-30 15:15, V3c):** pick waypoint 1 from where the Relay can step in (关卡设计's option b), keeping every leg at W ≥ 21 m. Only when no waypoint passes that test does the placement fall back to rule (b) at the sweep's W. *(As built and confirmed: `PlaceV2` keeps soft rule (b) at every stage for waypoint 1, and the relaxed pick prefers it. It fired 0 times in the 6 test sweeps, so it has no test row; the game logs it when it fires.)* A sweep that ends at its step-in breaks G8 (quiet is not empty).
- **Vision panels in the doors (A42, Red 2026-10-30 in 游戏视觉's chat; C36, Red 2026-10-30 in this chat: live peek).** Every double-acting door, map doors included, gets a period vision panel. The player can walk up and peek through it. The peek uses the close-up's approach and button, but the world keeps running and there is no threat gate, so the player may watch the Relay through the glass. **The Relay can't see through a panel** (Red: "relay默认看不到"), so `RelayInView` and the Relay's own sight treat a panel as opaque. Hearing is unchanged: a panel is part of a shut door, which adds its opening cost. The wired-glass panel can't be broken (ruled by 系統设计 on 2026-10-30), so the glass verbs (§10) stay on windows. Building: 游戏视觉 (the panel's look and research, and the room loading behind the glass that Red asked about), 交互设计 (PEEK). **The general rule (A43, Red 2026-10-30 in this chat): only careful reading pauses the world** ("所有暂停的逻辑只存在于，玩家操作任何需要仔细阅读的情况下"). The plan, memos and terminal pages pause. Every close-up for looking runs live: the peek, and any close-up with nothing to read. The ThreatPerceivable gate (§8) is only needed where the world pauses. *(Landed 2026-10-30: the panels and the live PEEK 20:44 (游戏视觉), the touch side 20:51 (交互设计). Forms by zone, Red: "A 按区域四种". The map side landed 20:54: the peek skips the threat gate, and a lit door no longer counts as cover in the unseen tests. **A Run door is a door of a Run! room** (ruled by 系统设计 on 2026-10-30, M8): the alarm corridor, a trigger room and not a zone (`research/room_visuals/10_run_directions.md` §1.1; `interactables/10_spec.md` D5). It is not a corridor door picked by geometry, because Red's set A means the window's shape tells you where you are. Until those rooms exist no map door is a Run door, and M8 does not land. When they do: the goal door must latch and is never locked. It is RN-F as in main, with set A's F5 window (15 × 15 in), in the steel double-acting frame; RN-X is retired (游戏视觉, 10-31: every part of it is in main already or ruled out).)*
  - **Retimed by A26 (Red, 2026-10-22, in the 叙事设计 chat: "按推荐，第一个房间选方案 1").** Floor 1's station is now the first room, with the locked EXIT in view through its doorway. The first send comes when the player, with the key taken, is 2 cells out of that room (N = 2: Red, 10-22 21:11, in the 游戏视觉 chat; the start door's shut does not count), from the far side, with the 150 s fallback. C32's other rules stand: unseen, 22–30 m, never within 2 cells of the walk back, and ≥ 2 Steady lamps at the entrance. Floor 2+ is unchanged.
- **Doors swing away from the opener (A12 and A19, decided 2026-10-22 in the 交互设计 chat; in main since 2026-10-22 15:11, 关卡设计: MapWorld 6041880b, Game 3b8f1cfd).** Every door is double-acting, the EXIT and stairwell doors too. A leaf swings to the far side of whoever opens it and stays where it is left. For the Relay: a break throws the leaf away from the Relay, and v2's OPEN leaves it ajar on the side away from the Relay. Path and hearing costs are unchanged.
  - **An opened door is never broken** (derived by 交互设计 on 10-22; it follows from A12, so it needs no new decision from Red). A leaf opened from the far side swings toward a Relay standing in the opening and can come to rest on its body short of 70°. The hunter then treats it as a door to wait out: it steps clear of the leaf's sweep and walks through once the leaf is past 70°. A break in progress ends the moment the door is opened. Before A12 such a leaf read as shut and was broken. Baseline bot runs after this lands must log A12 as on.
- **C05, the baseline rerun: B (Red, 2026-10-22, in the 关卡设计调研 chat), the 8-run smoke only.** It ran the same day on v1 with path hearing and the W1 lamps: 8 PASS, 0 FAIL, stagesAgree 98.6–100 % (`Verification/relay-baseline/step1-20261022-0935-smoke/SUMMARY.md`). It shows the two v1 gaps v2 closes. On noisy T5 a lock-on came after only 2.0 s of stage ≥ 1, under G3's 3 s. Two of three first releases landed under Arrive's W ≥ 42 m (28.2 and 39 m). The full 120-case matrix needs Red's new yes.
- **C33, a door into every Tall hall (decided 2026-10-29 in this chat: "选 2，改地图生成规则…", then "不选1").** Every tall zone gets at least one door or arch to a non-tall neighbour, so the wall arrows reach Tall halls; they never point at glass (§9.6). It is a generator and validator rule; **it landed on 2026-10-29 at 19:33** (关卡设计: `FrontRoomsMapGenerator.TallExit` in FrontRoomsMap.cs 68095f8f, validator 6d570728). Each tall zone has exactly one doorless arch, at its cell nearest the zone site that has a lower neighbour, chosen by the seed alone; a tall zone walled in only by tall zones opens into them at one height. 100/100 seeds, 692/692 tall zones got their arch. R7 then fell from 41.9 % to 5.0 % of Tall cells with message 0 (Standard 0.5 %, Low 0.2 %; 关卡设计调研, 10-29). The windows stay a second way in (pry or break), so the window choice weighs less than the 10-03 design assumed, and no tall zone stays sealed. Land it before v2's first bot runs, so the bots measure the final map.
- **C04 lands on v1 before the flip** (ruled by 系统设计 on 2026-10-29 for 关卡设计's V1; landed 20:11). Red's C04 answer sets no timing, and its part c (TIER off the HUD and CAUGHT) is already live on v1. The 150-cell tier and the deletion of the 120 s stall rise go live define-free. Until the dry-spell sweep lands (V3), nothing replaces the stall rise on v1; the v1 Relay still roams. Seeds 2554 and 20388 re-run with V1.
- **V4a readings (关卡设计's build, 2026-10-30, behind the define; confirmed or ruled by 系统设计 the same day).** (1) Door noise stays v1's 14 m × tier hearing until V5 splits it into ease, barge and slam, so G5, which allows eased doors, gets its formal grade after V5. (2) A noise on an opening's own line lands on the far side from the Relay. A player on the Relay's side of that door makes the estimate one cell wrong, which is inside k's error, and the walk there passes them. (3) k rounds half up: k = 1 at exactly a quarter of the range. (4) **Ruled: a repeat halves k at most once per re-target.** Sprint steps come at 3.3 Hz, and that cadence must not sharpen the estimate; the 1.5 s limit exists to end it. The upgrade to a full search stays at once. (5) A repeat ignores the margin rule: it confirms the link, faint or loud. (6) A lone heard noise is a cautious look, one spot. A dispatch's look comes down to one spot with V4b, as §5's loop says, unless a repeat upgrades it. (7) A noise heard in Chase without sight obeys the margin rule and the limit, and sight drops the link. **Ruled for V4b: a door the Relay sees move counts as heard** (§5 BREAK). It is deaf in Chase with sight, so otherwise a player seen beyond a door could shut it and turn it into a WALL. **Ruled: Withdraw keeps one clock.** Its one look never restarts the 20 s timeout or the 25 s invariant (G6).
- **V4b readings (关卡设计's build, behind the define since 2026-10-30 22:21; confirmed by 系统设计 the same day).** C37's long hold and the four V4a rulings are in. (1) The 1.7 s hold gives time, not protection: a player who walks at the Relay through it can be caught on the chase's first tick. No catch during the hold still stands. (2) C37's distance is feet to feet, ≤ 6 m inclusive. A handoff keeps the visit, so it brings no second long hold. (3) Under FADE or Withdraw a lock-on only comes within 6 m, so a visit's first lock-on there always holds 1.7 s. (4) `ThreatPerceivable` reads chase as well as stage 3 (§8), and the way-out look counts toward lockOnCap in any phase (§11). (5) After a chase that broke through a heard door, the far-side pick can point back the way it came. It is rare and left as it is. The build's other readings stand as starting points; they are in `~/FrontRoomsMapWork/integration/s48_v4b/BUILD_LOG.md` §6. **First smoke, not a grade (seed 2554, 8 runs):** 6 chases, 2 lost and 4 caught. None was a bot trying to flee: the evader bots met no chase in their 4 runs, so G5 is still unread. G3 held, with the T5 first lock-on after 3.05 s. The long hold fired on 3 of 4 first lock-ons, so on this seed a close first sighting is the usual first sighting. The evader's reaction clock has to start at the cue before any round is read (Baseline.cs, 关卡设计调研).
- **C37, the catch distance and a close first sighting (decided 2026-10-30 in this chat, option 3: "选项 3：做选项 1，再加一条"撞见时愣一下""; HR16).** The catch stays 0.7 m, and V4b is built as designed with one addition: on the first lock-on of an encounter, if the Relay is within 6 m of the player at `TargetAcquired`, the hold is 1.7 s instead of 0.7 s (§8; built 2026-10-30 22:21). The data behind it: the first data (关卡设计调研, 2026-10-30, `Verification/relay-baseline/onboard-20261030/` and `v2smoke-20261030/`): 18 chases, median start 5.8 m, 15 under 10 m. Thirteen were bots that do not flee, so they say nothing about escaping. Of the five with an evading bot, one was caught before it could react, three were caught running, and the one escape started at 12 m. None of these runs had V4b, so there was no spotting meter, gate, 0.7 s hold or ramp. Worked estimate, not simulated: a player 3 m away at lock-on has 1.52 s after the cue to start running with a 0.7 m catch and 1.39 s with 1.3 m, against 0.55 s in today's game; with the longer hold it is 2.52 s. Known edge, accepted by Red: closer gets more time, 3.2 s at 5.9 m against 2.2 s at 6.1 m. An indicative round follows V4b; G5's formal grade follows V5, on more seeds. **Indicative round** (关卡设计调研, 2026-10-31 00:28, `Verification/relay-baseline/v4b-20261030/SUMMARY.md`; 128 runs, all PASS; under lure conditions and before V5, so not G5's grade). Escapes among the evaders' chases: the long 1.7 s hold (≤ 6 m) 15 of 31 (48 %, lock median 3.9 m); a first lock-on past 6 m with the 0.7 s hold, 4 of 16 (25 %); re-acquisitions (0.35 s), 9 of 14 (64 %). **So a close first sighting is now more escapable than a far one.** Paired what-if (evaderv2, 12 seeds × T1 and T5, clone-only constants): as built, 8 of 20 first chases escaped (40 %); with no extra hold, 3 of 20 (15 %; 5 escapes became catches, none the other way); with a 9 m radius, 10 of 20 (50 %; +2 escapes, none lost). By tier as built: T1 9 of 17 (53 %), T5 4 of 11 (36 %), near G5's bars. A plain walker almost never meets the Relay: 2–3 director calls in 10 min, off the map 85–95 % of the time, so the lure (a window broken while it is Away) was needed to get encounters at all. **Red widened it to 9 m on 10-31** (this chat: "全部按推荐"): a visit's first lock-on within 9 m holds 1.7 s, and re-acquisitions keep 0.35 s. 关卡设计 changes the constant.
- **Run! rooms, Red's rethink of 2026-11-03 (A60, A61; 系统设计's rulings 2026-11-04; designed in `research/level_space/71_run_room.md`, not built, and built inert until Red has walked scene 4: A59).** Length by depth and never by performance: 7 cells for the run's first Run!, then 9, 12 from T4, 14 at T5 where it fits, cap 14 cells (42 m). At most one Run! a floor, dealt from a per-floor deck by tier that holds "nothing", with the host zone's seed; a plain Run! before any twist and one twist per room (ramp from T3, Run door entrance from T3, receding end from T4 on B2 or deeper and at T5 on B3 or deeper); a calm zone beyond the goal door. **Fairness rules adopted (71 §7.6, §4.8):** F1 a telegraph readable before commit, from at least 5 m at a run; F2 the reveal never trips (a step back); F3 winnable from the trip with a full bar (the late bands are the stated exceptions); F4 the Relay never arrives ahead (no entry inside or just beyond the room, the goal door never on its route); F5 the goal door never locked, never the only route, never the key alone; F6 the same tempo every time, never reacting to the Relay; F7 no chains; F8 a death that teaches; F9 plain first; F10 rarity. The receding end arms at the compartment frame 9 m in (it bends "the room arms 1.5 m inside" for that variant) and nothing in it reads the Relay. The Run door (RN-F + F5) trips about 2.5 m inside and is readable from at least 5 m. 关卡设计's validator checks F4, F5 and F7. **Look B and the red tube (Red, 11-04):** Red said yes to the third, dark oxblood tube in each R-B strip, at the brightest level of 灯具适配's HDR sheet (tube linear 3, strip Light 3.5, halo .40): "加，用更亮档", then "用这个点位吧" (A60 item 6; the strip and rig landed 06:33). Look B (the alarm pulse) is the look, A the fallback, C in scene 4 only. The teaching room (the run's first Run! in look A, then B) no longer waits on the tube (A61 item 6). Nothing of it is on until `runRooms` is.
- **Before wiring the director core** (`FrontRoomsRelayDirectorPolicy.cs`, 04c3a6a), align it with the rules set 10-07 to 10-14: handheld walking gives Attention 0, an unlock or handle turn is 6 m and +1, the three sight tests, ThreatPerceivable, and broken doors that are never rehung.
- **As built 2026-10-31, recorded 2026-11-01 (系统设计), everything compile-gated and none of it played (rule 25: the combined test is pending); the statuses are in `systems.json` 2026-11-01a, the rulings on the builders' readings are A51 to A55 there (rulings of this line, not Red's words).** One bullet per package follows.
- **V6, the quiet sash pry and the Relay's window step (C12; 关卡设计, 2026-10-31 00:42; profile flag `sashPry` = 0 in `FrontRoomsLevel0.asset`, BUILT_OFF).** Hold E on the latch for 4 s, 8 m, +8, the sash stays open for good; a tap banks a third of the hold; the Relay steps over the sill by its own frame step (0 Attention, gated by the flag alone). Files: MapWorld 46edda02, Hunter 751e97a4, V4b 8d3f4f26 (comment), Profile a606a3ac, Game e3019fd6, RelayV2 22720666, Level0 9bf0bda2. Both rooms may pry and the pry is no device (A55). The latch look landed 2026-10-31 11:37 (游戏视觉); the flag flips after the combined test.
- **Run! map hooks CR-1 to CR-6 and M8 (关卡设计, 2026-10-31 01:07; master `runRooms` off, `runGoalDoorForced` true = C38, `runInOffice` true = C39, BUILT_OFF).** A plain-C# planner held by the cache (`FrontRoomsRunRooms` f8d19302, `FrontRooms3DGame.RunRooms` ddb394f6; MapWorld 1f2536b9, Map e8ef1b1f, Validator 8ff3e4c7, Game c1c17f01): a 1 x 9 corridor crossing one chunk border, T2+ after the run's first send, never the arrival zone, one host per chunk, the trip 1.5 m in from either opening, the goal door RN-F + F5 and never locked (RN-X retired, A54). It is the tier-2 kind in the one trigger budget. Far below one room per 2-3 zones; the table is not raised for Run! alone (A54). The playable room is not in the PT4 snapshot (11-05 at the earliest, an uncalibrated target of 系统设计); the calm route adds +30 m per entry into its armed area; Run! also avoids the B-floor station walk (to build, A54).
- **V5, the door verbs and step noise, with C37 at 9 m (关卡设计, 2026-10-31 11:40; behind `FRONTROOMS_RELAY_V2`).** §10's numbers as written: ease 0.55 s / 6 m / +1, barge 0.3 s / 18 m / +8, slam 0.3 s / 27 m / +12, unlock open 6 m, rattle 6 m / +1, a heard step needs 0.5 m (the walk step too), Disturb carries its source, and the swing lock lets go of a leaf resting on a body. `CloseLockOnMetres` is 9 in V4b e478d0c8 (base 8d3f4f26). Files: MapWorld 42d12c6d, Hunter e2ba98b1, Director a0ae1214, Game 72830e71, RelayV2 5b5d0439. Readings 1 to 6 confirmed (A51). **Superseded for the player by A50 (Red, 10-31 16:12):** contact gaits, a 2.0 s slam window and a 0.15 s barge carry replace the sprint test and its 0.5 s grace; the bots keep the grace. G5's formal grade is due with the bots after the combined test.
- **Section 10, the player's door verbs as body doors (系统设计, 2026-11-01; A57, with Red's picks A50 and the 10-31 17:14 Codex landing).** The verbs are contact gaits (squeeze or walking push = EASE; frontal sprint within 60° with a 0.15 s carry = BARGE; the pull = EASE or, within 2.0 s of sprinting through that door, SLAM); the pull was the only shut until 11-04 (push-shut and touch-close join it: A63) and USE moves no door; the numbers are V5's. Built and on in the builds since 10-31 21:01 (C44); not played by anyone; alarm doors and the stamina lever are behind flags; row 12 (watching the testers) is unanswered by Red and not approved.
- **R5, stations below LEVEL 0 (A49; 关卡设计 with 游戏视觉's BS4 modules, 2026-10-31 11:58; LIVE).** Floors B1 and below start at their own station (Station Waiting in Level 0 zones, Station Desk in Office zones) with a floor key and a locked EXIT (`FrontRoomsLevel0.asset` a5401276 -> 6fb270d3). A floor where no station fits plays as A35; N6 is LIVE. The chevron EXIT signs (N2) are not part of it.
- **V7a, foiled windows, the one trigger budget and the auto Relay entries (C13; 关卡设计, 2026-10-31 12:44; profile flag `foil` off, BUILT_OFF).** One `FrontRoomsTriggerBudget` per map: one roll per zone with Run!'s salt, 1/3, 1/2.5, 1/2, 1/1.75, 1/1.5 by the zone's stored tier, one device per slot by kind; Run! takes Standard zones' slots and foil Tall zones'. A foil only on a Tall zone's chunk-border windows, one per slot, tripping when the pane or sash gives (45 m, error 0, one call); entries: at least 2 per zone, 10 cells apart; the cover measure is reported only. Files: TriggerDevices b30ab1e1, Map fce46095, RunRooms 95419494, Profile 23a567ad, MapWorld 791531cd, Validator 94f2692d, Game 45f72250. Readings 1 to 8 confirmed (A52). The look landed 2026-11-01 20:54 (游戏视觉).
- **V7b, the alarm push-bar door (C16; 关卡设计, 2026-10-31 13:24; profile flag `alarmDoor` off, BUILT_OFF).** The third kind in the same budget: chunk-border doors only, a door is one zone's by edge hash, the lowest-ranked border door stays plain, Run! keeps first claim on a Standard zone's slot, a tier-1 kind with no first-send gate, tripping on the player's first opening of the floor from either face (the Relay never trips it). Files: TriggerDevices 9b174cc4, Map 91cf5c81, Profile cb9ac7a2, MapWorld 405e6484, Validator 4af6105d, Game bc503a26. Readings 1 to 9 confirmed and the edge case ruled: a Run! room planned later wins an already alarmed door, which turns plain with its slot spent (A53). The look and the crosshair case landed 2026-11-01 20:54 and the map contract for the 0.4 s bar push 21:10 (BodyDoors dec70df6).

Peer chapters: `20_level_design.md` was revised for v2 the same day, and `30_narrative.md` is at rev 3, aligned with §13 step 12. (Corrected 2026-10-21; this paragraph used to say both were out of date.)

Figma: design file `0tCbAiVUlrPId3RWd9LRif`, page 2099:76, section `FRONTROOMS · RELAY PURSUIT · AUDIT + REDESIGN` (2441:3804), now at x 7897, y 15097, frames RP01–RP08 (2441:3805 … 2441:3867). RP09 (2441:3875) and RP10 (2441:3883) were removed before 10-15. Red decided on 10-21 not to restore them: the decisions and the landing order now live in `Documentation/system_design/systems.json` and its System Atlas. **Updated to v2 on 2026-10-03**: every frame, with new diagrams from `research/relay_pursuit/sim/mksvg_v2.py` (octile path field, the W bands, the v2 approach timeline, the ±60° cone, the v2 Attention curve and pacing). The audit numbers keep the caveats in §2.3.

**Red's brief (2026-10-03).** Right now the player has no room to explore the Backrooms and has to keep running. Pursuit should follow a logic:
- the Relay starts tracking the player's sound only after something calls it, such as entering certain rooms or breaking glass;
- when it comes, the lamps where it is start to flicker irregularly.

**Red's follow-up, the same day.** Given in the wallpaper chat and relayed to this one; it replaces the second point.
- Make it a **staged warning**. The lights do **not** dim where the monster is.
  1. When it is fairly close, the lamps in the **player's** room flicker.
  2. Closer still, the player hears **muffled footsteps**.
  3. When it **sees** the player, a clear, recognisable but non-jarring sound says "you are targeted". Then the chase formally begins.
- All Relay state text stays off the HUD (assist only).
- The chase wave fires on CHASE only.
- Narrative: **EGRESS**.

---


> **Landed after this draft was written (2026-10-03, 关卡设计, uncommitted):**
> - **Lamp override v1, MapWorld side:**
>   - `LampLevel` / `LampBaseLevel` (NoLamp −1);
>   - a pure `LampModeOf`;
>   - persistent `SetLampMode`;
>   - `SetLampOverride` with `LampFx {Dip, Sag, Warn}`. Defaults Dip 0.3/1.2, Sag 0.6/1.5, Warn 0.08/0.2. Stacking is MIN; ReduceFlashing floors attack and release at 0.5 s;
>   - `LampDipped` and `FixtureChanged` (0.02 hysteresis);
>   - WebGL parity 28/28, MapInteractionTests 126/126.
>
>   The hunter side's Step 1 measurements (`WarnStage`, `PathDistanceToPlayer`, `PathOpeningCost`, `WarningDistance`, `PlayerSeesRelay`) are now landed. `TargetAcquired` and the Warn scheduler still wait for the v2 director/sight slices.
> - **The empty-stamina Shift leak is fixed:** a dry player is winded until 1 s of stamina is back.
> - The v1 doc is kept as `RELAY_PURSUIT_REDESIGN.v1.md`.
> - **Two Relay bugs fixed ahead of v2** (Red's go; landed in main 2026-10-03 ~22:53, uncommitted for Red to commit; by 关卡设计):
>   1. **Wander and search never break a door.** `planThroughDoors` is kept by every replan (`Replan`). A door shut across a no-doors leg is walked round; if there is no way round, the leg ends (Wander → Listen, Search → next spot). `TickSearch` skips spots it can no longer reach. `TickBreak` resumes the state that started the break.
>   2. **LoseTrack uses only what it saw.** The per-frame real-cell door feed is gone. A crossing counts only between two ticks that both saw the player. It follows through a door only if it saw the crossing within 1.0 s of its last sight; otherwise it goes to the last-seen point.
>
>   Verified by this chat on the copy whose hunter file is byte-identical to main: interaction tests 143/143 (7 new checks), RelayNavTest 60/60 with the rewritten door rule PASS (seen and unseen), autopilot 2554 PASS with 0 errors. 关卡设计 also reports 20388, the glass scenario, seeds 100/100 and the designer, fixture, rig and caption suites passing.
>
>   **Still true after the fix:** a door the player shuts *within earshot* is a 14 m noise that sends the Relay into Hunt, and a Hunt can break it. A door shut during the 1.5 s of chase without sight is not heard (§2.2). v2 §5 and §7 address both.

> - **Wallpaper hints are being redirected (Red, via the wallpaper and narrative chats):** the hint becomes the wallpaper pattern's own elements turning, not overlay glyphs (`research/wallpaper_motion/32_pattern_native_hints.md`). The timing and commit rules for the ink in §7 and §9 carry over; the glyph wording will follow that doc.

## 1. Summary

1. **Why the player always runs** (§2). The Relay never leaves. It is released on a timer, placed 27–45 m of walking behind you, and re-placed behind you the moment you outrun the built map. It hears a sprint step through any wall within 36 m and goes to your exact feet. It sees 360° with no reaction time. Every door you shut is both a beacon and something it breaks. Its 2D stingers, drone, heartbeat and tension bed tell you it is near at any range. Walking, the one quiet verb, is never taught.
2. **The rule the player learns:** *Noise and alarms call it; close to it even a walk is heard, so the slow gait is the quiet way (one rule on every platform, A36). Your room's lights, then its muffled steps, then one clear chime warn you before any chase. Once it loses you, it gives up and leaves.*
3. **Two brains** (§4), as in Alien: Isolation. A new pure-C# **director** (the 1990 alarm panel) owns the run's pacing: Attention, Pressure, phases, budgets, RELAX. The **hunter** owns senses and movement and never receives the player's position, only a call estimate.
4. **The loop** (§5): Dormant → Away → (called) Arrive → Investigate → cautious look, or lock-on → Chase → search → give-up → Withdraw → Away → RELAX. Three states are appended: Away 7, Arrive 8, Withdraw 9. Both leashes are deleted.
5. **What calls it** (§6): the panel's Attention (sprinting, barging and slamming doors add up; walking and easing doors are almost free), and readable alarm devices (glass, foiled windows, alarm doors, detector rooms…), which call to the **device**, never to you. A quiet player gets a supervisory sweep of a neighbouring zone after a dry spell (Red's Q2).
6. **Its ears** (§7): one path field, rooted at the player, serves hearing, the warnings and the Relay's audio. Sound gives an estimate, not GPS. Shut doors cost +9 m.
7. **Its eyes** (§8): a ±60° cone round a head it owns, a spotting meter, a gate that holds every lock-on until you have had ≥ 3 s of lamps and ≥ 1 s of steps, a fixed 0.7 s lock-on hold, and a lose meter that a glimpse no longer resets.
8. **The ladder** (§9): banded with hysteresis, never on at stage 0, never at the Relay's own lamps. Each cue has one meaning and one sound family; the lock-on chime is the only tonal chime in the game.
9. **It leaves** (§11), always: a Withdraw that cannot soft-lock (timeout and a terminal fallback), then a guaranteed RELAX of 100 s at tier 1 in which noise cannot call it.
10. **Tiers make it better, never the warnings shorter** (§12). Tier = unique cells explored / 150. The stall rise is deleted. TIER leaves the always-on HUD.
11. **Step 0 first** (§13): seeded bots measure today's game before any change. Every number here is a guess until then.

---

## 2. Audit, corrected

Every v1 claim was re-checked against the code. Line numbers are those of the brief (code at `aba5f77`, 12:26) unless marked *wt* (working tree, about 13:00). They drift; owners find code by symbol.

### 2.1 What the code does now

| # | Fact (corrected wording) | Where | Effect on the player |
|---|---|---|---|
| A1 | Released `releaseDelaySeconds` = 3 s (scene value; no tier changes it) after the start door has **fully** swung shut. The door only starts to shut once the player is outside the start rooms and 4 m past it. Release then waits for `Arrive` to find a valid spot. v1's "6.6–11.8 s into play" is dropped: the one kept report predates the door gating and shows 3.1 s. The tooltip "in the first furnished room" is stale | Game.cs:779-780, :124; MapHunter.cs:167-172; FrontRoomsHunter.cs:15 | No calm opening. |
| A2 | `Arrive` places it 9–15 cells (27–45 m) of walking from the player's cell, **counting shut doors as passable**, so it can start just behind a shut door. The spot must be built, fit its body, and keep its 1.6 m eye and 1.95 m head out of the player's view. Order: an entry marker behind the player; a random cell behind; the nearest entry marker anywhere in the band, **possibly ahead** (no behind test, added in c69c7d7); the nearest in-band cell | MapHunter.cs:405, :413-427, :429-441 | It can appear close in a straight line, or ahead of you. |
| A3 | `Noise(source, radius)` tests flat straight-line distance only; walls, doors and floors don't count. Walking is silent. Door and glass noises come from the door or window. Ignored in Dormant, Chase and BreakDoor. Tier 1: sprint step 26 × 1.4 = 36.4 m every 0.3 s; door open **or** shut 14 × 1.4 = 19.6 m; glass 40 × 1.4 = 56 m. Tier 5 (×1.6): 58 / 31 / 90 m. Hearing 1.4 and the radii are **serialized in the scene**; glass is a const | MapHunter.cs:289-296; FrontRooms3D.unity ~1062-1077; Game.cs:174 *wt* (`GlassNoiseRadius`) | Hears you through any wall. |
| A4 | A heard noise sends it to the exact source point | `HuntToward(world.CellOf(source), source)` | Sound is GPS. |
| A5 | Sight: one ray from its 1.6 m eye to the camera (1.62 m), 12 m in 3D, not tier-scaled, every direction, no reaction time, no light term. Any collider but the player or its rig blocks it, unbroken glass included. On the frame it sees you it switches to Chase and moves at chase speed. A door being broken is finished first; it resumes Chase only if the break began in Chase, else Hunt | MapHunter.cs:208-212, :248-249, :976-1002 | No "almost seen" moment. |
| A6 | **Fixed 2026-10-03 (see header); as audited:** Wander picks a cell 6–14 cells of walking from **itself**, avoiding shut doors at planning time only. `Follow` breaks any shut door on its route **in any state**; replans call `Plan` with `throughDoors = true`; `TickBreak` resumes Hunt for every state but Chase. So a wandering Relay breaks doors and turns into Hunt by itself | MapHunter.cs:473-487, :526, :559, :563-583, :570, :588, :953 | Idle roaming sounds like pursuit. |
| A7a | Timed leash: every second in Listen/Wander/Hunt/Search, if it has neither seen nor heard you for 45 s (**counted from release**) and is > 30 cells of door-ignoring walking away, or unreachable, it re-Arrives 9–15 cells from you | MapHunter.cs:91, :175-176, :193 | Getting away doesn't last. |
| A7b | **Unbuilt-cell leash (missing in v1):** in **any** state, Chase and BreakDoor included, it re-Arrives the same frame its cell stops being built. With buildRadius 2 that is 3 chunks off your chunk on one axis (17–24 cells, 51–72 m), so A7b binds long before A7a | MapHunter.cs:192; MapWorld.cs:687-694 | A tether that drags it behind you. |
| A8 | No state ever takes it off the map | state machine | No exploration window. |
| A9 | Tier = 1 + (new zones − 1) / 4: tier 2 on the **5th** new zone. It also rises after every 120 s without a new zone; the clock restarts after each rise and a rise is never undone, so a player who waits climbs T1→T5 in 8 min. Same-height zone borders are invisible. v1's "tier 3 at 60–74 s" can't be checked (no tierLog in the repo) | LevelProfile.cs:183; Game.cs:910-917, :1646-1650 | Lingering is punished, and so is walking on. |
| A10 | Each lamp's temperament is rolled once from the odds of the tier **at which its chunk was generated**. A chunk regenerated by a revisit shift (after 30 s) takes the tier current then. T1 62/20/10/5/3 (steady/stutter/failing/dead/dim), T5 40/25/18/12/5. Lights fade between 13 and 16 m (XZ) and are off beyond; the lens glow flickers at any range. No link to the Relay | MapWorld.cs:44-53, :1218-1223, :1388-1407 | Backtracking shows worse lamps; lamps mean nothing. |
| A11 | **Refuted as written.** The Relay readout (state text including CHASE and BREAKING DOOR, plus `RELAY nn M`) is already an assist, off by default, toggled with T in Display Settings (O), saved in PlayerPrefs. The HUD still shows `ZONE nn / TIER n / <height>` at all times | Game.cs:91-94, :333, :1597-1600; `roomMetaText` Game.cs:1845 *wt* | TIER reads as an escalation meter. |
| A12 | The CalmHint "Shift to sprint. About 5 seconds, and it hears every step" shows only for the first 9 s of the run, usually before release. The pause card also lists E DOOR and HOLD E BREAK GLASS, but both are noises (19.6 m and 56 m at T1) and shut doors get broken. Walking is silent and faster than hunt (3.2 vs 2.6 m/s) and is never taught | Game.cs:148-149, :1547, :1603 | The escape verb is also the beacon. |
| SPEEDS | Chase 4.2 m/s at T1, tier-scaled to 4.49 / 4.79 / 5.08 / **5.42** at T2–T5, against sprint 5.5 and walk 3.2. Hunt 2.6, wander 2.08 and search walk 1.82 are not tier-scaled | LevelProfile.cs:166-170; Game.cs:153 | Sprint margin falls from 1.3 to 0.08 m/s. |
| STAMINA | 5 s of stamina, refilling after 1 s at 1/s. **Since `ef061ae` (12:56):** run dry, the player is winded until 1 s of stamina is back, so holding Shift no longer leaks one-frame sprints | Game.cs:170-178, :939-953 *wt* | Best sustained average ≈ 4.25 m/s: below chase from T2. |
| LOSTSIGHT | **Door feed fixed 2026-10-03 (see header); as audited:** After 1.5 s without sight in Chase (any glimpse resets the timer) it runs LoseTrack. If the player crossed a door edge between 1 s before the last sighting and that moment, up to 1.5 s after it lost sight, it hunts through that door, breaking it if shut; else the last-seen point. `doorInto` is written every frame from the player's real cell: a live feed | MapHunter.cs:180-185, :207, :304-312 | Doors don't break pursuit. |
| SEARCH | Listens 1.1 s on arrival, walks (1.82 m/s) to up to 3 spots in that room, listens 1.1 s at each, gives up after 15 s, listens 2 s, wanders. Tiers stretch it ×1.15–1.6, up to 1.76 s per listen and 24 s | FrontRoomsHunter.cs:34-36; LevelProfile.cs:141-142 | It lingers one room away. |
| CATCH | `catchDistance` 0.7 m and requires `SeesPlayer` | MapHunter.cs | — |
| BREAKDOOR | T1: blows at 0.5, 1.0, 1.5, 2.0 and 2.4 s; the door gives at 2.5 s; it moves on at 2.75 s. Tiers: 2.2 / 1.9 / 1.6 / 1.3 s. A broken door can never be shut again | MapWorld.cs:1146-1156 | Each encounter strips cover. |
| S1 | The presence drone runs whenever Released, any state, within 30 m in a straight 3D line through walls; occlusion only −6 to −12 dB | RelaySound.cs:59, :62-71, :91-95, :114 | "It is near" all the time. |
| S2 | The 2D heartbeat follows straight-line proximity within 20 m, through walls | SoundDirector.cs:414-422 | Same. |

### 2.2 More causes the verifiers found

| Cause | Evidence | Effect |
|---|---|---|
| The unbuilt-cell re-Arrive (A7b) is a short tether | MapHunter.cs:192; MapWorld.cs:687-694 | After ~25 s of walking away, it is put back 27–45 m behind you. |
| A wandering or searching Relay breaks doors and becomes Hunt by itself | MapHunter.cs:563-583, :953; SoundDirector.cs:444, :526, :541-548 | Door blows, then Hunt, Search and Lost stingers with no player action. |
| Shutting a door on its wander route provokes it | Game.cs:813-816; MapWorld.cs:1882-1888 | The hide verb calls or invites it. |
| The 45 s leash clock starts at release; any noise resets it | MapHunter.cs:91, :175-176, :193, :294 | No grace built into the leash. |
| Arrive ignores shut doors; the entry fallback has no behind test | MapHunter.cs:405, :434-441 (c69c7d7) | It can appear just past a door or ahead. |
| Release clicks, presence, heartbeat and tension all start on release and never return to the floor | SoundDirector.cs:378-396, :414-422, :549-553; RelaySound.cs:59, :114 | Permanent "near". |
| Release doesn't depend on the player | MapHunter.cs:167-170; Game.cs:925-929 | The first sprint or door becomes a Hunt. |
| Holding Shift on an empty bar leaked sprint frames | Game.cs:869-879 (fixed by the winded rule in `ef061ae`) | A panicking player stayed a beacon. |
| A Shift tap is heard at once (`stepTime` carries over from walking); sprinting into a wall makes noise | Game.cs:887-894 | No short, safe burst. |
| Shutting a door is a beacon, not a barrier | MapWorld.cs:1882-1887; Game.cs:813-817; MapHunter.cs:391, :526 | Doors backfire. |
| 2D stingers say "it heard you" at any range | SoundDirector.cs:541-548; fmod_frontrooms.py:824 | The audio is a readout. |
| Tension never returns to calm after release; any Hunt lifts it | SoundDirector.cs:378-396; fmod_frontrooms.py:657 | No all-clear. |
| Relay footsteps carry 42 m straight-line through walls | fmod_frontrooms.py:801; RelaySound.cs:62-71 | Wander (59 % of its time) is audible. |
| Every proximity cue is straight-line | RelaySound.cs:114; SoundDirector.cs:383, :421 | Far behind a wall sounds close. |
| Latest noise wins: a sprint drags its target at 3.3 Hz, then a long search | MapHunter.cs:289-296 | Keep moving or run again. |
| Stalling raises the tier, and with it hearing | Game.cs:910-917; LevelProfile.cs:139, :167-170 | Standing still is punished too. |
| A misleading comment says hunter hearing uses a wall test | RelaySound.cs:88-89 | Tuning mistakes. |
| Tier scaling erases the sprint margin | LevelProfile.cs:166-170 | Running must start earlier and never stop. |
| A shut door delays a chase by ~2.75 s and LoseTrack follows through it | MapHunter.cs:304-312, :526 | Doors only slow it. |
| Broken doors stay open for good | MapWorld.cs:1146-1156 | Cover shrinks every encounter. |
| Hiding behind a door you shut calls it to that door | Game.cs:813-817; MapHunter.cs:291-295 | The worst move looks like the best. |
| A one-frame glimpse restarts the 1.5 s lose timer | MapHunter.cs:207 | Corners rarely work. |
| Search lingers in the room you fled into, longer at higher tiers | MapHunter.cs:319-341, :371-387 | It stays next door 15–24 s. |
| Chase starts at full speed with no "it saw me" beat | MapHunter.cs:208-212, :248-249 | Players move pre-emptively. |
| TIER and zone count on the HUD; stall rises have no in-world sign | Game.cs:1845 *wt*, :911-917 | "Keep moving". |
| Backtracking shows worse lamps; ambient ticks are false alarms | MapWorld.cs:1221; SoundDirector.cs:358-374 | Lamps mean nothing. |
| After the LoseTrack fix (Red's go, 2026-10-03), a door shut during the 1.5 s of chase without sight is not heard, because `Noise()` ignores Chase. The old real-cell door tracking used to hide this | MapHunter.cs `Noise` (State == Chase) | A shut door in that window goes unnoticed. v2 §7 covers it: in Chase without sight it hears, and only moves the last known point. |

### 2.3 Measurements: what each number is and is not

| v1 number | What it is | What it is not |
|---|---|---|
| Spawn median 24 m straight line (p10 17, p90 32) | The distribution of every cell in the 9–15-cell ring (`sim/hearing_stats.py`) | The real spawn distribution: Arrive's filters (built, body fit, visibility, behind preference, markers) are ignored. |
| "465 cells inside the sprint radius" | The area of a 36.4 m disc in 3 m cells (≈ π·12.1²) | A property of the map. |
| "98.5 % of spawn cells in earshot (min 85 %)" | Ring sampling, same caveat as above | Measured spawns. |
| "Sprint heard over a median of 30 cells (p90 42); glass ≈ 430 cells" under the new model | `sim/new_hearing.py` with +9 m on **every** door edge | Reality: open and Ajar doors and modules are not modelled; the real spread is larger. |
| Autopilot state shares (Wander 59 %, Listen 18 %, Hunt 13 %, Search 8 %, BreakDoor 1.5 %, Chase 0.5 %); 9/17 hunts at 13–19 s; 3/17 caught | A trace of 17 runs, 16 of them from other sessions' scratchpads (`figdata.json` is the only snapshot) | Difficulty data: the autopilot never hides or shuts doors; the route RNG is unseeded; the runs predate today's tier, readout and entry changes. |
| "Tier 3 at 60–74 s (20 seeds)" | 关卡设计's report | Checkable: no tierLog in the repo. |
| Map table (7 % dead ends, 16 loops per zone, 22 border edges and 7 doors per zone, 39 loops per 100 cells, zone median 63 cells) | The Python port `mapgen.py` on 20 seeds | The generator: modules, columns and keys are left out. |
| "A field recompute visits 300–700 cells, like one chase Plan" | An estimate | Profiled, on desktop or WebGL. Step 0 profiles it. |
| Arches 1.1–1.8 m × 2.2 m; 1.57 m panels don't block sight, 1.65 m would | Reported | Checked. The 1.65 m panel clears the 1.6/1.62 m ray by ~3 cm, and Arrive also tests a 1.95 m head. |
| v1 tier-1 cycle times and G1 targets (60 % / 35 % calm) | Design estimates | Predictions. No simulation. |
| "A warning burst touches ≤ 20 fixtures" | An estimate | Checked against large carved rooms or tall halls. |
| "Nav test 60/60", "map 100/100" | Last known results | Re-run for this doc. |
| Fire-alarm facts (verification, pre-alarm, door-holder release, coded chimes, glass-break detectors, ALARM WILL SOUND bars) | The narrative chapter's research, now checked (`30_narrative.md` §7, with URLs) | Verified for 1990: door-holders released on alarm, alarm verification, amber TROUBLE lamps, coded chimes, window foil and sash reed switches, combined fire and burglary panels, alarm push-bar exits, shock and acoustic glass-break detectors. Not verified: pre-alarm on US panels in 1990 (the concept exists from 1985), the exact wordings 'ALARM WILL SOUND' and 'WALK, DO NOT RUN' before 1990, and that foil was silver. The door-holder 'thunk' is a Foley choice: the magnet only lets go, and the sound comes from the closer and latch. |

### 2.4 What changed in the code today (after the brief)

- **`aba5f77` (12:26):** `FrontRoomsSettings` with **REDUCE FLASHING** and **CAPTIONS** rows; hunter, game, world and nav-test edits.
- **`ef061ae` (12:56): lamp override interface v1 has landed** in `FrontRoomsMapWorld`: `LampFx { Dip, Sag, Warn }`, `SetLampOverride(cell, kind, multiplier, hold, envelope?)`, `RemoveLampOverride`, `LampLevel`, `LampBaseLevel`, `SetLampMode`, `FixtureChanged`, `LampDipped` (fires on **every** override start). Level = temperament × the **lowest** active multiplier. Default envelopes Dip 0.3/1.2 s, Sag 0.6/1.5 s, Warn 0.08/0.2 s; with Reduce Flashing no attack or release is under 0.5 s. Nothing raises an override yet. AUDIO_CONTRACT lists these as "in main". The same commit added the **winded** stamina rule (above) and 154 lines of interaction tests.
- **Working tree, uncommitted:** `FrontRoomsCaptions.cs` (untracked) and a caption panel in `FrontRooms3DGame.cs`: up to three lines, each tagged AHEAD / LEFT / RIGHT / BEHIND from the player's view. Another session owns this; check before touching Game.cs.
- Step 1's measurement hooks (`WarnStage`, `WarnStageChanged`, `PathDistanceToPlayer`, `PathOpeningCost`, `WarningDistance`, `PlayerSeesRelay`) now exist in `FrontRoomsMapHunter`; nothing reads them yet. **Except hearing:** since 10-04 ~14:05, `Noise()` uses the path field (one-off source field, or the player field when the noise is at the player's cell; SourceFieldCap 90 m, which covers T5 glass at 89.6 m). Hearing through walls is therefore already attenuated in main, with v1's radii. `TargetAcquired`, `Attention`, `Summon` and the director remain absent.

### 2.6 Step 0 baseline, measured (2026-10-04 runs, audited 2026-10-07)

The full report is `Verification/relay-baseline/summary.md`. Two auditors checked it, and I recomputed the headline numbers. The Relay measured is the v1 hunter. The warning stages are v2's bands computed on v1 movement. n = 3 seeds per cell, so every figure is an order of magnitude.

| Measure | Value | Reading |
|---|---|---|
| Runs ending in a catch | 45 / 52 (the seed-7 door-spammer pair excluded) | The bots barely flee; this describes the rules, not players |
| Chases ending caught / lost | 45 / 9 of 54 | Escape is rare |
| Chase start distance | median 5.9 m walking, 7.7 m sprinting (2.2–12 m) | No warning before contact: 360° sight at 12 m |
| Chases with no call (from Wander or Listen) | 16 of 31 for walking bots | Half the walking player's chases have no cause to name (G2) |
| Quiet bot | caught 6/6; 6.4 chases and about 20 re-arrivals per 10 min | v1 never leaves a quiet player alone (G8) |
| Real hunts | 62 (reports say 110: 48 were door-break resumes): 32 door, 21 sprint (inferred), 9 after a lost chase | Sprint noise never reached the counters |
| Re-arrivals under 42 m walking | 51 of 86 (17 at ≤ 30 m) | v2's W ≥ 42 m rule is binding |
| Doors broken | 57, every attempt succeeded, 48 during Hunt | v2's licence and WALL rules target this |
| Evader escapes (chases > 0.6 s) | 0.3 s reaction: 2/3 T1, 1/3 T5; 0.6 s: 1/3 T1, 0/3 T5 | Below G5; T5 is hopeless under v1 |
| Stage-0 share, on map (pooled) | walking 0.81 T1 / 0.78 T5; sprinting 0.64 / 0.60; noisy 0.74 / 0.73 | The bands are not always on; the problem is sudden contact, not constant nearness |

**Not measured by Step 0:** glass (the noisy bot never tried a window), sealed zones (the closed-zone bot never shut a door), single-door spam, sprint as a logged cause, the G3 gate, and G8 stage-1 entries. The 15 measurement fixes are in `summary.md` §13 and were sent to 关卡设计. "54 PASS" checked only that the map ran and the Relay was released, not that each bot did its job.

### 2.5 What already works and is kept

- The Relay body, A* detours, door breaking and `CrossingPoint` routing (nav test, last known 60/60).
- The rig hooks: `SetListenTarget`, `DoorBlow`, `Step`, `DoorSqueeze`, `CeilingHeight`.
- Audio contract events `StateChanged`, `DoorBlow`, `Caught`, `Arrived` (exists, Hunter.cs:157; v2 moves when it fires, §5), `TierChanged` (exists, Game.cs:47).
- The lamp override layer from `ef061ae`, with base × MIN stacking (v2 builds on it unchanged, §9).
- Single-acting hinged doors (landed 2026-10-02).

---

## 3. Design goals, fixed constraints and tests

### 3.1 Fixed constraints (inputs, not choices)

- **Red's brief and staged warning** (header). Lamps never dim where the Relay is. *(Narrowed 2026-12-09, A97: this holds for W1's bursts only. The Relay's own lighting circuits go dark where it lingers, its ground, §9.7.)*
- **No Relay state on the HUD.** The readout is an assist, off by default. The phosphor ink's chase wave fires on CHASE only. Fiction: EGRESS.
- **Contracts.**
  - `HunterState` is append-only (Dormant 0 … Wander 6 keep their numbers); v2 adds Away 7, Arrive 8, Withdraw 9. The director's phase is not a `HunterState`. `Passage` gains `Ajar` at the end.
  - Sound only through C# events and read-only properties (`Documentation/AUDIO_CONTRACT.md`), no new AudioSources. 声音设计 owns `Assets/Scripts/Audio`; 关卡设计 owns `FrontRoomsMapHunter`, `FrontRooms3DGame`, `FrontRoomsMapWorld`; 游戏视觉 owns the lamp look; the wallpaper chat owns the ink.
  - WebGL-only optimisations are platform-gated; logic is identical on every platform.
  - Photosensitivity: ≤ 3 flashes per second with **default** settings.
- **Map facts:** 3 m cells, 8×8-cell chunks (24 m), buildRadius 2 (5×5 chunks built), ≈ one Voronoi zone per chunk (mean ≈ 64 cells), doors and windows only on zone borders (a tall zone's borders are windows, plus one doorless arch to a lower neighbour since C33 landed on 2026-10-29; tall–tall borders resolve to maze edges), arches inside zones.
- **Before any landing:** check Codex and other-session activity on the files touched (memory rule; three sessions edited Game.cs and MapWorld.cs today).

### 3.2 Goals

| Goal | Test (SP) |
|---|---|
| G1 **Room to explore** | Time at warning stage 0 (what the player perceives) ≥ 60 % at T1 and ≥ 35 % at T5 for the noisy bot; quiet and evader bots reported separately; the Away share reported beside it |
| G2 **Cause → effect** | Every call logged with its cause; ≥ 8/10 playtesters name the cause after a chase |
| G3 **Readable approach** | 100 % of lock-ons, re-acquisitions included, preceded by ≥ 3 s of continuous stage ≥ 1 **and** ≥ 1 s of continuous stage 2 (touch lock-ons logged separately); StateChanged(Chase) never before the cue ends |
| G4 **Sound is an estimate** | Estimate error grows with path distance and openings (§7) |
| G5 **Escape is a decision** | A quiet walker who breaks sight escapes ≥ 50 % of chases at T1 and ≥ 35 % at T5 **with a 0.6 s reaction delay and a 2 s stamina bar**, using corners and eased doors only (no sanctuaries in v2.0); "shut the door and walk away" ends an investigation |
| G6 **It leaves, and you can tell** | Every encounter ends in Away within budget; Withdraw reaches Away within 25 s; RESTORE plays exactly when stage ≥ 1 was felt and it is truly Away |
| G7 **The ladder never lies** | No stage while not OnMap; no Warn override and no WarnBurst at stage 0; no burst lamp within 2 cells of the Relay *(2026-12-09, A97: no burst lamp in the Relay's room, and no lamp burst at all while it stands in the player's room set (audio only))*; no stage-2 gap > 1.2 s; no 2D stinger calls; no wake reprint at stage 0 |
| G7b **Its ground never lies** (2026-12-09, A97) | No circuit sheds unless the Relay's presence reached 3.0 in it; nothing sheds while it is not OnMap; every shed circuit relights by its last presence + 90 s; Shed overrides may outlive stage 0 as traces; a shed adds no flash (one change per lamp, the relight at least 20 s later); never the EXIT's 5 x 5, the start area, X, the pool or an armed Run! room |
| G8 **Quiet is not empty** | Quiet bot: ≥ 1 stage-1 encounter per 10 min at T1 and ≥ 2 at T5 (needs the sweep, Q2) |
| G9 **No new contracts broken** | §3.1 |

---

## 4. Pacing director (new `FrontRoomsRelayDirector`)

**Rules.**
- **Two brains.** `FrontRoomsRelayDirector` is a new pure-C# class in `Assets/Scripts/FrontRoomsMap` (map chat), ticked by `FrontRooms3DGame` before the hunter, testable in EditMode. It owns Attention, Pressure, the phase, the encounter budget, the RELAX and first-run clocks, the dry-spell clock, the queued trigger and the sweep. The hunter owns senses, movement, the warning stage and **Arrive placement** (placement needs physics and the player's eye; it reads the player's position only to stay away from it, never to target it).
- **Interface** (on the hunter): `Arm()`, `Dispatch(estimate, errorCells, cause)`, `Sweep(zone)`, `SendAway(reason)`, plus events. The director hands the hunter a call estimate or a sweep zone, never the player's cell. The hunter still runs without a director (nav and interaction tests): no budget, no FADE, no sweep; Away only through Withdraw or a test call.
- **Phases** (director only; `Phase`, `PhaseChanged` for tests and bots):
  - **RELAX:** the Relay is Away. Noise adds **nothing** to Attention (it stays 20). Devices still call at once (RELAX protects you from noise, never from alarms you choose to trip). No dry clock.
  - **BUILD-UP:** Away. Attention at the threshold calls. The dry clock runs, paused in sanctuaries.
  - **PENDING:** a call is waiting for a valid Arrive (§5). Dry clock paused, no sweep, Attention held at the threshold. At most 10 s, then the fallback in §5. Every pending second is logged.
  - **ENCOUNTER:** from Arrive to the end of search or chase.
  - **SUSTAIN:** 4 s after a Pressure peak; whatever the Relay is doing continues.
  - **FADE:** no new calls or re-dispatches. The Relay finishes its current look or chase. Sight switches to the **Withdraw rules** (forward cone, spot time ×2, lock-on only within 6 m). A chase lost in FADE ends with a cautious look (1 spot), not a full search. A noise gets one cautious look at most. Speed never changes.
  - Then the give-up beat, a patrol from tier 3 (not after FADE), Withdraw, Away, RELAX.
- **Pressure** is fed only by cues the player perceived. Highest applicable rate: stage 1 +1/s; stage 2 +2.5/s; the player sees the Relay (`PlayerSeesRelay`, §8) +4/s; almost seen (meter ≥ 0.5, counted only while the stage-2 audio is audible or `PlayerSeesRelay`) +5/s; Chase +6/s; TargetAcquired +15 once. No decay inside an encounter; 0 when RELAX starts.
- **The encounter goes to FADE, or ends, on the first of:**
  - Pressure ≥ peak → SUSTAIN → FADE;
  - on-map seconds ≥ onMapCap → FADE; past **onMapCap + 15 s**, any chase ends on the first 0.5 s of broken sight, and Withdraw ignores lock-on and leaves on its first occluded frame (§11);
  - lock-ons reach lockOnCap (only chases lasting ≥ 5 s count) → FADE after that chase;
  - one chase lasts chaseCap → FADE, that chase's lose threshold drops to 1.0 s (a logged backstop);
  - the look or search finds nothing → give-up beat (the normal end);
  - Withdraw reaches Away, or the Relay's cell stops being built (→ Away at once).
- **Away reasons** (explicit): exit reached; build edge; unbuilt cell; watched 6 s then occluded; Withdraw timeout. A **handoff is not an Away** (§5).
- **On Away:** `Restore` if the player felt stage ≥ 1 this encounter (§9); Attention = 20; Pressure = 0; RELAX. After an unbuilt-cell Away (you outran it), RELAX is **half** length: running off is not the best reset.
- **Re-dispatches** are on-map device triggers and handoffs. Attention is frozen while the Relay is in Arrive or on the map; its own ears take over, so nothing is heard twice.
- **Queued trigger:** one slot. A device tripped when it cannot re-dispatch (budget spent, FADE, Withdraw) sounds at once and is queued; it goes out the moment the Relay is Away, with the CALLED tick (§9) so the arrival can be traced to it. Latest trip wins.
- **First run:** Dormant until the start door has fully shut, then `Arm()`: Armed and Away, and a 60 s RELAX. The 3 s timed release is deleted. No trigger rooms in the first zone. **Every floor** (ruled by 系统设计 on 2026-10-29 for 关卡设计's V3a, since C22 added floors): each floor's arrival door counts as its start door. The director stays Dormant until that door has fully shut behind you, then Arms with the same 60 s RELAX. Only the tier carries over (C22). No trigger rooms in the arrival zone. Devices still call at once, the station take included.
- **Predicates:** `Armed` = not Dormant (the autopilot reads it). `OnMap` = Listen, Wander, Hunt, Search, Chase, BreakDoor or Withdraw. `Released` becomes an alias of `OnMap`, read by the rig, the door leaf's Relay body, the audio and the assist.

**Numbers.**

| Parameter | T1 / T2 / T3 / T4 / T5 (SP) | Why |
|---|---|---|
| peakThreshold | 100 / 105 / 110 / 115 / 120 | At T1 ≈ 10 s of chase after a lock-on, or ≈ 40 s at stage 2, peaks it. |
| Pressure rates | stage 1 +1/s; stage 2 +2.5/s; you see it +4/s; almost +5/s; Chase +6/s; TargetAcquired +15; no decay in an encounter | Only perceived cues; no farming by dipping to stage 0. |
| sustainSeconds | 4 s | L4D Sustain Peak 3–5 s. |
| onMapCap | 75 / 80 / 90 / 100 / 110 s; hard end at cap + 15 s | A noisy player can never rebuild "never away". |
| Re-dispatch budget | 1 / 1 / 2 / 2 / 3 per encounter | Couvidou: cap resets. |
| lockOnCap | 2 / 2 / 2 / 3 / 3 (chases ≥ 5 s) | Getting tagged on purpose doesn't farm FADE. |
| chaseCap | 25 / 27 / 30 / 32 / 35 s | Logged backstop; never changes speed. |
| relaxSeconds | 100 / 90 / 80 / 70 / 60 s (half after an unbuilt-cell Away) | 60–120 s suits exploration (Q1). |
| Attention in RELAX | gains 0; stays 20 | No loaded call when RELAX ends. |
| First-run grace | 60 s RELAX from Armed, on every floor | A calm opening. |
| PENDING | ≤ 10 s, then fallback | No silent dead calls. |
| Calm share (estimate) | noisy T1 ≈ 70 %, quiet T1 ≈ 85 %, noisy T5 ≈ 50 % | From the cycle, not simulated; Step 0 measures. |

**Sources.** Booth, L4D (AIIDE 2009); Thompson, *The Perfect Organism* and *Revisiting the AI of Alien: Isolation*; MCV/Develop, *A tiger in the office*; Shacknews on Evolve; Couvidou, Dishonored 2 (Game AI Pro Online 2021).

---

## 5. Loop, states, Arrive, handoff and doors

**Rules.**
- **States** (append-only): Away 7, Arrive 8, Withdraw 9. Wander stays as PATROL (sweep and tier-3+ patrol only). Hunt stays as INVESTIGATE (docs name only).
- **Readout names for the in-between beats** (no new states): the lock-on hold reports the state it began in with `LockingOn = true`; the "almost" stop reports its state with `Spotting ≥ 0.5`; the give-up beat reports Listen and raises `GaveUp(pos)`.
- **Loop:**
  ```
  Dormant ─(start door shut: Arm)─▶ Away ─(call / sweep)─▶ [PENDING] ─▶ Arrive (backstage)
     ─(step-in: Arrived)─▶ Listen 1.5 s ─▶ Hunt (to the estimate)
     ─▶ Search: cautious look ── nothing ──▶ give-up beat ─▶ [Patrol T3+] ─▶ Withdraw ─▶ Away ─▶ RELAX
             │ meter full (gate passed)
             ▼
        lock-on hold 0.7 s (C37: 1.7 s) ─▶ Chase ⇄ BreakDoor ─(LoseTrack)─▶ full search ─▶ give-up beat …
  Warnings run beside every OnMap state (§9). Arrive and Away are stage 0.
  ```
- **Arrive is backstage**: placement plus the arrive delay. Not OnMap: rig hidden, no audio, stage 0. `Arrived(pos, tag)` fires at **step-in** (today it fires at placement; ping 声音设计).
- **Leashes:** the 45 s leash (A7a) and the unbuilt-cell re-Arrive (A7b) are deleted. An unbuilt cell under the Relay now means Away at once (outside Chase), or LoseTrack in Chase and Away if the last known point is unbuilt too. Only a fresh call, a budgeted handoff or the sweep places the Relay near the player.
- **Arrive placement** (in the hunter).
  - Hard rules, never relaxed: built; the body fits; unseen from the player's eye at its 1.6 m eye and 1.95 m head; warning distance **W ≥ 42 m** (§7: path field with shut doors at +9 m, or three times the straight line, whichever is less); a route from the entry to the estimate exists with **shut doors passable** (they become OPEN licences, below).
  - Soft rules, dropped in this order: (a) Relay entries before plain cells; (b) its route never comes closer to the player than the estimate; (c) ≥ 3 cells inside the built window; (d) far side of the estimate from the player; (e) outside the player's forward half-plane (dot < 0.3); (f) 8–16 cells of walking from the estimate, widened last to 6–20.
  - The behind-less nearest-entry fallback (MapHunter.cs:434-441) is removed.
  - Retry every 0.5 s while PENDING. At 10 s: the best candidate with all soft rules dropped and W ≥ 36 m (still beyond the stage-1 exit), unseen. If even that fails, the call is dropped and logged: Attention = threshold − 20 (no refund of the cue already played); a dropped device call goes to the queued-trigger slot.
  - Step-in re-check when the delay ends: W ≥ 39 m and unseen, else re-pick through the same retry.
- **Handoff** (replaces the leash): only while investigating; the new estimate (an on-map device trigger) is > 20 cells of walking away; the Relay is unseen, at stage 0 and W ≥ 30 m. It is a **direct OnMap → Arrive** transition: no Away hooks, no Restore, Pressure and the on-map clock kept, one re-dispatch spent. Otherwise it walks to the new target (also one re-dispatch). Never in Chase, BreakDoor, FADE, Withdraw or a search after a sighting.
- **Doors: three actions.**
  - **OPEN** (new): latch click and a 1.0 s push, leaving the door Ajar (30°). Heard by the player only under the stage-2 rules; source Relay (no Attention). Licensed for the doors that were shut on its route **at the moment of dispatch**, and for an exit door in Withdraw (§11). This is how a call reaches a zone the player has closed.
  - **BREAK** (blows, breakDoorSeconds, the door ends broken): licensed only by perception: in Hunt, a door the heard sound came through (on the route to a heard estimate at the moment of hearing); in Hunt or Chase, a door it saw the player cross, or saw or heard move ("saw" ruled 2026-10-30: it is deaf in Chase with sight).
  - **WALL**: any other shut door (one shut later, unperceived). Plan around if a route ≤ 1.5× exists. Otherwise stop at the door and listen 2 s, then: in Hunt, the give-up beat and Withdraw ("shut the door and walk away ends an investigation"); in Patrol, Search or Withdraw, drop that leg.
  - `Follow`'s replans keep the original plan's `throughDoors` flag. `TickBreak` resumes the state that started the break. A lock-on during BreakDoor abandons the break (door stays shut) and starts the hold. All asserted in the nav test.
- **Windows:** the Relay crosses a broken or pried window with a 0.6 s frame step, matching the player's 0.6 s climb.
- **Speeds:** investigate 2.6, patrol and sweep 2.1, search walk 1.8, withdraw 2.6 m/s, none tier-scaled; all below the 3.2 m/s walk. Chase per §8.
- **After a catch:** today a catch ends the run; the next run starts with the first-run grace. If catches stop being lethal: Away, a 120 s RELAX, the next entry different from the last two, a re-randomised search order.

**Numbers.**

| Parameter | Value (SP) | Why |
|---|---|---|
| arriveDelay T1..T5 | 3.0 / 2.75 / 2.5 / 2.25 / 2.0 s | Kept. |
| Arrive distance | W ≥ 42 m; ≥ 39 m at step-in; ≥ 36 m in the 10 s fallback | Outside the 36 m stage-1 exit: stage 1 always comes first. |
| From the estimate | 8–16 cells of walking (6–20 last) | It comes to the noise; the walk in takes ≈ 10–18 s. |
| PENDING | retry every 0.5 s; 10 s timeout; drop → Attention = threshold − 20 | No permanent dead call; noise is never free. |
| Listen on step-in | 1.5 s | A beat to orient. |
| Handoff | > 20 cells; unseen; stage 0; W ≥ 30 m; −1 re-dispatch; no Away hooks | One threshold everywhere (LD chapter's 30 goes). |
| OPEN | 1.0 s, latch audible under stage-2 rules, leaves Ajar 30° | Calls reach closed zones without breaking the door verb. |
| WALL door | replan if ≤ 1.5×, else listen 2 s, then give up (Hunt) or drop the leg | A shut door is a real barrier to what didn't perceive you. |
| Relay window step | 0.6 s | Windows are not a chase trap. |
| Speeds | 2.6 / 2.1 / 1.8 / 2.6 m/s | Walking escapes anything but a chase. |

**Sources.** Thompson (Alien: teleports twice in 12–18 h; backstage nudges); Vandal, RE2 Mr. X (walks the real path); Booth (Relax); Welsh, *Looking for Trouble*.

---

## 6. What calls it

**Rules.**
- **The panel** (Attention 0–100, in the director) hears the whole building only while the Relay is Away. The game reports `Disturb(kind, point, source)` with source Player, Relay or World; only Player counts. Door moves by the Relay (OPEN, push, break) and the timed swing after a key unlock are not Player.
- **Gains:** walking, turning, looking, picking up a key, crossing an open, broken or pried window: 0. Ease a door +1; key unlock +1; sprint step +3 (first 0.3 s into a sprint, then every 0.3 s; needs ≥ 0.5 m of movement); barge +8; slam +12; window pry +8; inside a sanctuary 0; anything during RELAX 0.
- **Decay:** −3/s at T1 down to −2/s at T5, 3 s after the last gain.
- **Calling (BUILD-UP):** Attention reaching threshold[tier] dispatches to an **estimate**: the strength-weighted centroid of the last 10 s of Player disturbances, **snapped to the nearest reachable disturbance cell** (never a wall, unbuilt cell, start area, sanctuary or sealed tall zone; since C33 landed on 2026-10-29, the generator leaves no tall zone sealed). Error by kind: sprint 2 cells, door or pry 1, device or glass 0. Each repeat call into the same zone within 180 s shrinks the error by 1 cell (Alien's tightening stalk).
- **CALLED** (outside Red's three stages; Q3b): an Attention call plays one dry, non-tonal relay latch tick from the ceiling of the player's room. The first 3 calls of a run add a short annunciator buzz (explicit first, subtle later). A device call plays the device's own local sound at the device instead. A queued device call plays the tick when it finally goes out.
- **Devices** (instant triggers), readable before you commit: smashing a window; a foiled window opened or broken; an alarm push-bar door; a detector room; an electrical room; a glass floor. They call to the **device** (error 0), and the device always sounds at once.
  - BUILD-UP or RELAX: dispatch now (no floor).
  - On the map in Listen, Hunt, Search or Patrol: a re-dispatch while the budget lasts.
  - In Chase or BreakDoor: heard only as a noise (moves the last known point when it has no sight); no budget.
  - Budget spent, FADE, Withdraw, PENDING: queued (§4). Worst case: the call goes out when the Relay is Away (≤ onMapCap + 15 s + the walk out after the trip).
- **Trigger kinds unlock by tier** (§12): windows plus the kind Red picks at tier 1 (Q6), then one more per tier. **Run! rooms (L7) are the tier-2 kind** (系统设计, 2026-10-31): they come only in zones generated at T2 or later, never before the run's first send (A40), and never in an arrival zone (P2). Like every trigger room, a Run! room keeps the shared tell at each entrance, the red-banded detector base and the ALARM ZONE card, beside B's own NOTICE plate: one vocabulary for every room that calls the Relay. Red's Run! calls (10-31, C38–C43): the room brings its own goal door, a forced Door edge the C22 way (RN-F + F5, never locked); Office zones may host one; no EXIT sign anywhere inside, so EXIT stays the floor's one way down; the goal window glows from one rig-held light; the title stream's Run room stays as it is. Its alarm look is B, the pulse, lit by a red tube in each strip (Red, 11-04: A60, A61).
- **The quiet player: a supervisory sweep** (Q2, asked before Step 0). After drySpell[tier] of BUILD-UP with no call, outside a sanctuary, the director sends a sweep to a zone next to the player's, **chosen along the player's recent heading** (so walking forward doesn't dodge it). Arrive hard rules apply. It patrols 4 waypoints for sweepSeconds; every waypoint and leg keeps W ≥ 21 m from the player when planned, the nearest at W 21–30 m: aimed at stage 1, planned to avoid stage 2. Ears and eyes work as usual; a sighting makes it an ordinary encounter. Then the give-up beat and Withdraw. No extra tell: the lamps are the tell.
- **Placement rules** (zone-local validator, landed before any trigger content):
  - a trigger room is never an articulation point of its zone's cell graph;
  - the zone key is never only inside a trigger room or a sanctuary;
  - an alarm door is never the only crossing of a keyed border;
  - every border between a tall zone and a neighbour that has windows keeps ≥ 1 plain window, and every tall zone keeps ≥ min(2, its window count) plain windows (§10);
  - foiled windows take a slot in the trigger budget; plain ones don't;
  - every zone has ≥ 2 Relay entries ≥ 10 cells apart (auto entries at dead ends and corridor ends);
  - no triggers in the first zone or within 15 cells of the start door;
  - the device is visible from 2 m outside an entrance; the room arms 1.5 m inside (except the receding Run! variant, which arms at its compartment frame 9 m in: A60, A61);
  - every trigger room carries one signature: a red-banded detector base and an emissive **ALARM ZONE** card at every entrance (readable in a dark room). No harmless detector props anywhere.
  No route is ever a forced call.

**Numbers.**

| Parameter | T1 / T2 / T3 / T4 / T5 (SP) | Why |
|---|---|---|
| callThreshold | 60 / 56 / 52 / 48 / 45 | One full 5 s sprint (≈ 48) never calls at T1; two within ≈ 15 s do. |
| Decay | −3.0 / −2.75 / −2.5 / −2.25 / −2.0 per s after 3 s | A short burst you walk away from is forgiven. |
| Gains | walk 0; ease +1; unlock +1; sprint step +3; barge +8; slam +12; pry +8; sanctuary 0; RELAX 0 | Quiet is free; the loud version of each verb costs. |
| Call error | sprint 2, door/pry 1, device 0 cells; −1 per repeat into the zone within 180 s; snapped to a reachable disturbance cell | Roughly known; repeats home in. |
| CALLED | latch tick per Attention call; buzz on the first 3; device sound at the device; tick when a queued call goes out | Every call traceable when it happens. |
| drySpell | 240 / 210 / 180 / 160 / 140 s | A quiet walker brushes stage 1 every ≈ 5–7 min (estimate). |
| Sweep | 40 / 45 / 50 / 55 / 60 s; 4 waypoints; W ≥ 21 m, nearest 21–30 m | Aims for stage 1; survivable by staying quiet. |

**Sources.** Thompson (director nudges toward the area; tightening radius); GamingBolt, Amnesia: The Bunker (tiered, readable noise); Walsh, Splinter Cell Blacklist (attributable calls, tiered feedback); Couvidou; Booth; PC Gamer, Kadoi (senses sharpen after a dry spell).

---

## 7. Hearing and the path field

**Rules.**
- **One propagation model** for AI hearing, the warnings and the Relay's audio (Walsh's TEAS, Thief's room database, Sharp's DX:IW). A Dijkstra in whole metres over the cell graph, **8-neighbour (octile)**: orthogonal steps 3 m; a diagonal step 4.24 m only when both orthogonal edges and both side cells are open (inside a room), so an open hall measures close to the straight line.
  - open edge, arch, open door, broken or pried window: +0; Ajar door +4; shut or locked door +9; intact window +9; walls block.
- **Player field F:** rooted at the player's cell, capped at 45 m, in its own persistent arrays (never the Plan scratch), rebuilt on a player cell change or any door or window edge change inside it. It gives `PathDistanceToPlayer`, `PathOpeningCost`, and the distance tests.
- **Warning distance W = min(F, 3 × straight-line 3D distance).** A Relay pacing behind a thin wall is near, and the ladder says so; a far-off one is never promoted. W drives the stages (§9), Arrive, the sweep and Withdraw. Hearing uses F alone.
- **Source fields:** door, window and device noises use a one-off field rooted at the edge's two cells (edge cost 0). Picking which side of an opening a heard estimate falls on uses a one-off **Relay-rooted** field.
- `Noise(point, radius)` stays, so the tests compile. Internally it uses F when the source is the player's cell and radius × hearing ≤ 45 m, else a one-off field.
- **Loudness** (metres of path, × hearing): **walk 9 m at every tier on every platform, heard only by the on-map Relay, never by the panel; the slow gait 0** (A36, 2026-10-30; was 0 at T1–T2 and 3 / 4 / 5 m at T3–T5); sprint step 27; ease 6; key unlock 6; barge 18; slam 27; pry 8; glass 60; foil or alarm device 45; anything the Relay causes: never. Heard when path d ≤ loudness × hearing.
- **Tuning and scene:** base hearing becomes 1.0. Re-serialize the scene hunter block (FrontRooms3D.unity ~1062-1077). `releaseDelaySeconds`, `sprintNoiseRadius` and `doorNoiseRadius` stay as `[HideInInspector]` legacy fields (still in `CopyFrom`), because the legacy `FrontRoomsHunterBrain`, `Editor/FrontRoomsStreamVerification.cs` and MapInteractionTests use them. The new loudness fields sit beside them. Glass moves from the `GlassNoiseRadius` const into `FrontRoomsHunterTuning`. Every new field goes into `CopyFrom`.
- **A sense link, not GPS.** A heard noise creates {estimate cell, time, margin = loudness·hearing − d}. Error k = round(2·d/(L·h)) cells, +1 through a shut opening when d > L·h/2, max 3. k = 0 is the exact point, so radius-1000 test noises stay exact.
- **Which noise wins:** a new noise replaces the link only if its margin ≥ current margin − 1.5 m/s × age; at most one re-target per 1.5 s. `DebugPlace(feet, facing)` clears the link (and the meter, gate, stage holds and lock-on), so nav trials don't inherit an old margin.
- **Repeated noise:** a second noise within 6 s and 2 cells of the estimate halves k, at most once per re-target (ruled 2026-10-30), and turns a cautious look into a full search at once.
- **When it listens:** Listen, Patrol, Hunt, Search; Chase without sight (moves the last known point only); BreakDoor (queued until the break ends); FADE (one cautious look at most); **Withdraw at half range** (one cautious look under FADE rules, then the walk out resumes). Deaf in Away, Arrive and in Chase with sight.
- **LoseTrack uses only what it perceived:** `doorInto` and `playerCellBefore` are deleted. It goes to the last-seen point, or to the far side of a door it saw the player cross in the last 1.0 s of sight, or one it heard move after losing sight. No intuition window (Welsh's 2–3 s considered, declined).
- **Tier hearing:** ×1.0 / 1.07 / 1.14 / 1.21 / 1.3.
- **Cost:** the field rebuild is unprofiled. Step 0 profiles it; any WebGL reduction is platform-gated and keeps the logic.

**Numbers.**

| Parameter | Value (SP) | Why |
|---|---|---|
| Graph | 8-neighbour, diagonal 4.24 m only through open cells | 12 m of sight is ≈ 12–15 m of F, not 17–21 m. |
| Opening costs | 0 / Ajar +4 / shut +9 / window +9 / wall ∞ | Sharp's ordering; one table for all. |
| W | min(F, 3 × straight line) | Warnings for a Relay behind a thin wall. |
| Loudness | walk 9 on the map, slow gait 0 (A36); sprint 27; ease 6; unlock 6; barge 18; slam 27; pry 8; glass 60; device 45 | On the map it tracks a sprint at about the stage-1 band; an eased door carries 2 cells. |
| Hearing | ×1.0 / 1.07 / 1.14 / 1.21 / 1.3 | Tiers lean on pacing, not ears. |
| Field F | player-rooted, 45 m cap, own storage, rebuilt on cell or edge change | Never stale after a shut. |
| Estimate error | k = round(2d/(L·h)), +1 through a shut opening past half range, max 3 | Far and muffled is vague. |
| Re-target | margin decay 1.5 m/s; ≤ 1 per 1.5 s | Ends the 3.3 Hz drag. |
| Withdraw hearing | half range; one cautious look | Noise behind it is never free. |

**Sources.** Walsh (TEAS); Leonard, Thief postmortem and *Building an AI Sensory System*; Sharp, DX:IW Dev Diary #2; Welsh, *Looking for Trouble*; Thompson, TLOU (noise grows with speed); Thompson, Alien (tightening radius).

---

## 8. Sight, lock-on, chase and search

**Rules.**
- **Head.** The hunter owns a logical `LookYaw`, clamped ±70° from the body. It canvasses with TLOU-style turns in Listen and Search, sweeps ±40° while walking, tracks the player once the meter reaches 0.5, locks forward in Chase. The rig draws it: **body follows `Heading`, head follows `LookYaw`** (today the body snaps to face the player on any glimpse).
- **Calm sight** (Listen, Patrol, Hunt, Search, BreakDoor): ±60° H, ±40° V around `LookYaw` (up to ±130° of the body; rear blind arc ≥ 100°), 12 m in 3D at every tier, no light term (dark is never cover), any collider but the player blocks it. `SeesPlayer` keeps meaning "ray and cone pass this frame".
- **Three named sight tests** (amended 2026-10-14; replaces "one test reused everywhere"; see `research/computer_ui/20_design.md` §6.1 and §6.6). They share their parts: `RelayInView(frustum)` means both Relay points, at 1.6 m and 1.95 m, project inside the frustum and are visible from the eye (2 rays, 10 Hz). `RelayLit` means XZ distance ≤ 16 m and the lamp level W ≥ 0.15 (ESTIMATE) over the Relay's cell and its 4 neighbours.
  - **`PlayerSeesRelay`** (fixed): `RelayInView` on a reference frustum (vertical 76°, 16:9, the camera's real yaw and pitch), out to `SightDistance`, with no light term. It is platform-identical, so bots and phones meet the same Relay. It is read by Withdraw and FADE ("never vanish in view"), Arrive ("never appear in view"), the stage-2 footstep rule and `NotifyPlayerSeesRelay`. These rules must hold whenever the Relay might be seen, so a dark Relay still counts; that is their safe side. Main's flat ±60° test with no pitch and a 46 m reach is replaced. Nothing in main reads it yet, so no live behaviour changes.
  - **`PlayerPerceivesRelay`** (new) = `PlayerSeesRelay && RelayLit`. It is platform-identical and is read by Pressure ("you see it" +4/s; the "almost" +5/s term reads "while the stage-2 audio is audible or `PlayerPerceivesRelay`"). Pressure is fed only by cues the player perceived (§4).
  - **`RelayOnScreen`** (new) = `RelayInView` on this device's own camera frustum `&& RelayLit`. It is per device and is read only by UI gates: every EXAMINE close-up's prompt gate, the Office terminal's gate, and the live-mode forced exit. A UI gate must match what this screen shows. Otherwise the band between a 16:9 screen (±54° across) and an iPad (±48°) becomes a detector on the narrower screen.
  - **The UI prompt gate `ThreatPerceivable`** hides a close-up prompt only for threats the player perceives: chase or stage 3; a door break whose blow is heard; v2 Spotting ≥ 0.5 while the steps are audible or the Relay is on screen; `RelayOnScreen`. After the threat ends, the prompt stays hidden until the player perceives a change: the chase bed fades out (3 s), the steps stop, the blows stop, or the Relay leaves the frame. A prompt that vanished or returned for no perceivable reason would be a detector. Never `SeesPlayer`. One contract for 关卡设计 (L4 in the terminal spec).
- **Touch:** within 1.5 m on the flat, 360°, only when the two cells are the same or joined by an **Open** passage (open, arch, broken, pried) **and** a capsule cast between the bodies is clear. Fills the meter at 4/s (never instant). Exempt from the gate. Off when `sightRange` is 0. Never through a shut or Ajar door or a window.
- **Spotting meter (0–1):** fills while the ray and cone pass, full in T(d) = (0.30 + 0.04·d) × spotMul[tier]. **Freeze:** half rate once the player has stood still ≥ 0.5 s at d > 6 m (taught on the pause card; kept only if Step 0 shows no abuse). Drains 0.5/s after a 0.3 s hold. **No fill while the player's cell is a sanctuary cell.**
- **"Almost" (meter 0.5):** the Relay stops and the head tracks you; one positional **scuff-and-turn** plays from its body (under the stage-2 path rules) and is captioned. If the meter drains from ≥ 0.5 without filling, it takes a cautious look at the glimpse point.
- **G3 gate, per lock-on:** the meter is held at ≤ 0.9 until stage ≥ 1 has been on **continuously** for ≥ 3 s **and** stage 2 continuously for ≥ 1.0 s (the run timers reset when the stage drops). Touch exempt. If the meter is held at the gate for > 1.5 s, the Relay drops the stare and takes a cautious look at the glimpse point (it walks closer, so the ladder catches up honestly). Every gate hold is logged.
- **Lock-on:**
  - The meter fills: `TargetAcquired(pos)` fires, the cue plays (0.6 s, §9), Pressure +15.
  - The Relay stands and squares up for **0.7 s at every tier** (cue + 0.1 s). It cannot catch during the hold, and the hold is committed: losing sight doesn't cancel it.
  - **A close first sighting holds longer (C37, Red 2026-10-30).** On the first lock-on of an encounter, if the Relay is within 6 m of the player (straight line, at `TargetAcquired`), the hold is **1.7 s**: the same cue, the same square-up, and one more second before `StateChanged(Chase)`. It is fixed at every tier, and touch lock-ons count. The G3 gate is unchanged. 6 m and the extra 1 s are starting points (**SP**).
  - At the end of the hold `StateChanged(Chase)` fires: chase bed, heartbeat, the chase wave. Speed ramps to chase speed over 0.6 s.
  - Re-acquisition in the same encounter: short cue (thunk only, 0.25 s), hold 0.35 s.
  - Camera shots cancel on `TargetAcquired` or `Spotting ≥ 0.5`, not on any glimpse.
- **Chase:** sight ±110° around the body, 15 m. **Lose meter:** fills 1/s while it can't see you, drains 0.5/s while it can; LoseTrack at **2.0 s at every tier** (1.0 s past chaseCap; 0.5 s of broken sight past onMapCap + 15 s). Also LoseTrack when F > 24 m for 1 s **and it does not see you**, with licensed doors counted at 0 for this test (it knows where you went). Breaks a door only with a licence (§5).
- **After LoseTrack**, outside FADE: walks at 2.6 m/s to the last known point, or through a licensed door; then the **full search**: spots hidden from that point, weighted to the half-plane ahead of the last heading it saw; the radius shrinks each pass; slightly sub-optimal order (second-best 30 % of the time, one backtrack); listens 1.2 s per spot; up to searchMax. Then the give-up beat, a patrol from T3, Withdraw. **In FADE:** LoseTrack → a cautious look (1 spot) → give-up beat → Withdraw.
- **Cautious look** (after a noise only, or a glimpse): walk to the estimate; listen 1.5 s with a head canvass; check 1 spot hidden from it; listen 1.2 s; give up. Uses the Search state.
- **Catch:** within 0.7 m on the flat, only in Chase, with sight or touch, never while the player's cell is a sanctuary cell.
- **Tier-5 escape, worked estimate (not simulated).** Lock-on at 9 m in a hall; the player has a 2 s bar and reacts 0.4 s after the cue starts. Hold 0.7 s: the player sprints for the last 0.3 s (gap 10.7 m). Ramp 0.6 s at ≈ 2.2 m/s average vs 5.5 (gap ≈ 12.6 m). 1.1 s of bar left (gap ≈ 13.8 m). Winded 2 s at 3.2 vs 4.4 (gap ≈ 11.4 m). The Relay needs ≈ 2.6 s to reach a corner the player rounds at that gap, beyond the 2.0 s lose threshold: **one corner within ≈ 12 m escapes, with ≈ 0.6 s to spare.** In an open hall with no corner, the player is caught. Hence: chase is capped at 4.4 m/s in v2.0, the lose threshold doesn't scale, and the validator measures every cell's distance to a sight-breaking edge (§12). Step 0 runs the evader bot with 0.3 and 0.6 s reaction delays; G5 at T5 must hold at 0.6 s.
- **Nav test door rule, rewritten:** start the Relay facing the player; keep the player in view long enough for the gate (3 s stage ≥ 1, 1 s stage 2), the spot and the hold; count the give-up Listen or Withdraw as giving up; keep "never within 6 m of where the player really went".

**Numbers.**

| Parameter | Value (SP) | Why |
|---|---|---|
| Calm cone and range | ±60° H, ±40° V round LookYaw; head ±70° of body; 12 m (fixed across tiers) | Approach from behind is possible. |
| Chase cone | ±110°, 15 m | Corners work. |
| Touch | 1.5 m; Open passage + capsule; 4/s; off when sightRange 0 | No lock-on through a door leaf. |
| spotMul T1..T5 | 1.0 / 0.95 / 0.9 / 0.85 / 0.8 (12 m: 0.78 → 0.62 s) | The tier term v1 lacked. |
| Freeze | ×0.5 when still ≥ 0.5 s, d > 6 m | A learnable verb. |
| Drain | 0.5/s after 0.3 s | Peeking adds up. |
| G3 gate | ≤ 0.9 until stage ≥ 1 for 3 s **and** stage 2 for 1 s, continuous; held > 1.5 s → cautious look | Red's order holds for every lock-on. |
| lockOnSeconds | 0.7 s every tier (fixed), 1.7 s on an encounter's first lock-on within 6 m (C37); re-acquire 0.35 s; ramp 0.6 s | The stage-3 window never shrinks. |
| Lose meter | fill 1/s, drain 0.5/s; LoseTrack at 2.0 s (fixed); 1.0 s past chaseCap; or F > 24 m for 1 s unseen | A glimpse no longer resets it. |
| chaseSpeed T1..T5 | 4.2 / 4.3 / 4.4 / 4.4 / 4.4 m/s (v2.0; T4–T5 may rise to 4.6 only after sanctuaries and a passing G5 at T5) | Sprint keeps ≥ 1.1 m/s. |
| Full search T1..T5 | 15 / 15 / 16 / 17 / 18 s; 3 / 3 / 3 / 4 / 4 spots | Searches better, not longer beside you. |
| Cautious look | 1.5 s, 1 spot, 1.2 s | Go, look, leave. |
| Catch | 0.7 m, Chase only, sight or touch, not in a sanctuary | No catch in the hold. |

**Sources.** CritPoints, *Stealth Game Spotting Deconstruction*; DBD Wiki, Chase; Couvidou; Welsh; Thompson, Alien (rear sensor, sub-optimal search); Metal Gear Informer, MGSV Reflex Mode; Dark Deception wiki, Murder Monkeys; Thompson, TLOU (canvassing).

---

## 9. Staged warnings, cues and photosafety

### 9.1 Stages

- From **W** (§7). Only while OnMap; Away and Arrive are stage 0. Same bands at every tier.
  - Stage 0: W > 36 m after hysteresis, or not on the map.
  - **Stage 1, lights:** enter W ≤ 30 m, leave > 36 m, hold ≥ 4 s.
  - **Stage 2, steps:** enter W ≤ 18 m, leave > 24 m, hold ≥ 3 s. Includes stage 1.
  - **What "hold" means** (clarified 2026-10-07): a **minimum time in the stage, counted from entry**, never a delay before entry.
    - A stage starts on the first field sample inside its band. If W jumps straight to ≤ 18 m (a door opens), stage 2 starts at once and the stage-1 run timer starts with it.
    - Once entered, stage 1 lasts ≥ 4 s and stage 2 ≥ 3 s.
    - After that, a stage ends once W has stayed above its exit band (36 / 24 m) for 1.0 s, to absorb ±3 m of cell jitter.
    - Stage 2 drops to 1. It goes straight to 0 only if W has also stayed above 36 m for the same 1.0 s.
    - The 1.0 s exit confirm is the same for both stages, and it may overlap the minimum time: if W has already stayed past the band for 1 s when the 4 s / 3 s ends, the stage ends then. Going up is never delayed: 1 → 2 happens the tick W ≤ 18, even inside stage 1's minimum time.
    - A 2 → 1 drop restarts stage 1's 4 s minimum. The G3 run timer for stage ≥ 1 keeps running; the stage-2 run timer resets.
    - Not on the map (Dormant, Away, Arrive, unbuilt cell) is stage 0 at once, with no hold. `DebugPlace` clears the holds.
    - **Landed** in main on 2026-10-08 by 关卡设计: `FrontRoomsMapHunter.StepWarnStage` / `EnterWarnStage` (~:1200-1250), `WarnRunSeconds` and `WarnStage2RunSeconds` for G3, and `DebugWarnSample` for tests. `FrontRoomsMapInteractionTests.WarnStages()` runs 10 checks; interaction passes 153/153. The baseline sampler (`AutoStageStep`) follows the same rule.
    - Why not an entry delay: the Relay walks in at about 2.6 m/s. A 4 s delay would start stage 1 near 20 m, and a 3 s delay would start the steps near 10 m, inside the 12 m calm sight. The G3 gate would then hold almost every lock-on, and the steps would come too late to warn.
  - **Stage 3, lock-on:** latched from `TargetAcquired` to the end of the chase.
- Shutting a door between you honestly adds 9 m.

### 9.2 Stage 1: your room's lamps

*(Amended 2026-12-09, A97 and A98; spec `research/relay_pursuit/50_lamp_territory.md` §2.4-§3. The burst below becomes W1-B, a whole-room brown-out: one sag per burst, attack 0.08 s, hold U(1.0, 1.5) s at U(0.30, 0.40) x the lamp's level, release 0.5 s with the existing tail, the same gaps; Reduce flashing one slow sag to x0.50. The exclusion becomes all or none: while the Relay stands in the player's room set the burst is audio only, otherwise every live lamp of the set dips; lamps fully off belong to the Relay's ground (§9.7), so W1 never goes below x0.30. The lenses dim with the burst (V1: emission x pow(_FR_LampDip, k)). Ambient Stutter leaves W1's rhythm (one dip to x0.65-0.80). The old numbers below stay as history until the build lands.)*

- **Your room** (v1 §7.1, kept): the intact carved or module room you stand in; otherwise a BFS over Open edges, depth ≤ 2, ≤ 9 cells, arches and doors as walls. Start rooms excluded. Recomputed on a cell change.
- **Never at the Relay:** remove from the set every lamp within 2 cells of the Relay's cell or in the Relay's room. Asserted.
- **Live lamps:** lamps in the set within `lightRadius` (16 m) whose mode is lit. Stutter and Failing lamps of the set are held from the stage-1 entry (M1, 关卡设计, built 2026-10-22): crossfaded over 0.3 s (0.5 s with Reduce flashing) from the level they show, Failing to Dim (0.42) and Stutter to Steady. Once fully held for 0.6 s they are live, count toward the 2 and dip with the rest; a burst due before then waits, whole. Their mode never changes. At stage 0 each lets go 2–6 s later (never on the stage-0 frame) over 1.2 s, back to its own mode, which plays its own events again only from a quiet moment; a lamp the player leaves behind lets go the same way. Dead and Off lamps stay out (Dead strikes are held dark by M2). *(Replaces the 10-22 W1 hotfix, in which they sat the bursts out.)* Fewer than 2 → widen within the zone over Open and Arch edges (depth 3, ≤ 12 cells) → else **audio only**. Inside a sanctuary: audio only (its circuit is dead).
- **Built on the landed layer, unchanged:** each dip is `SetLampOverride(cell, Warn, m, hold, envelope 0.05 / 0.30 s with a 0.09 s exponential release tail (M3; linear under Reduce flashing))` with base × MIN stacking (the caller passes the envelope; `DefaultEnvelope` stays). To stop an ambient stutter showing through, the set's Stutter and Failing lamps are held by a look crossfade in the lamp tick (`SetLampHold`; their mode is never changed) from the stage-1 entry and let go 2–6 s after stage 0 (M1). The ink's burst gate keeps working: it detects a Warn burst as `LampLevel` below `LampBaseLevel` with no ink override. Under the v2 burst, the 0.55 low-pass gate would never open (Ls stays 0.68–0.84), so the wallpaper chat retuned it by burst depth in `20_level_design_phosphor.md` rev 4: G ≈ 0.02 at 0.70×, 0.14 at 0.62×, 0.24 at 0.55×. That is one GROUND breath per burst, at ≤ 0.5 Hz. Its stage-0 power sags use attack 1.6 s / release 1.5 s, and its chase-wave dips 0.3 / 1.2 s, explicitly and on CHASE only.
- **Burst:** every live lamp dips together, ±40 ms jitter from its cell hash.
  - Stage 1: 2–3 dips; stage 2: 2 dips. The first dip of a burst goes to 0.55–0.62 × base, the later ones to 0.65–0.75 (visual chat may go to 0.45 after the V1/V2 re-measure): attack 0.05 s, hold 0.04–0.08 s, release 0.30 s with a 0.09 s exponential tail (≤ 0.43 s), dips start 0.55 s apart (they never merge). Burst ≤ 1.61 s (stage 1), ≤ 1.06 s (stage 2).
  - **Quiet gap after a burst ends:** stage 1 3–6.5 s; stage 2 2.5–4 s; random each time. First burst 0.3–1.0 s after stage 1 starts (0.9–1.0 s, 1.1 s with Reduce flashing, while a held lamp of the set settles); one burst on entering stage 2 if ≥ 2.5 s since the last ended.
  - A room-set limiter delays the **whole** burst together (never one lamp) if a lamp's flash budget is near.
- **Audio half (every mode):** `WarnBurst(roomCentre, lampCount)` drives a **ballast brown-out groan** on the 2D room-tone HumBed (−3 to −6 dB, −40 to −100 cents for the burst). The HumBed parameter is driven by `WarnBurst` only, never by ambient lamps. Per-fixture hums keep following their own level and are outside the invariant.
- **Ambient flicker** stays single-lamp, unsynced, with no HumBed change.
- **Invariant (test):** at stage 0, no Warn override is ever active and `WarnBurst` never fires; no two lamps of the room set start an override within 0.2 s of each other with an attack under 1.5 s. The ink's player-centred Sag and pressure-wave Dips must meet this (attack ≥ 1.5 s, or ≤ 1 lamp of the room set): the landed Dip default (0.3 s) does not, so the wallpaper chat passes its own envelope. An appended event `LampOverrideStarted(cell, pos, LampFx)` lets the sound chat buzz only for the right kind; `LampDipped` stays.
- **The wake reprint** ("where it just walked", v1 §7.5) is out of v2: no reprint at stage 0 (wallpaper chat).
- **Fiction:** pre-alarm (a concept since 1985; whether 1990 US panels had it is unverified): the panel switches your compartment to emergency power and tests it. "It draws power" is dropped.

### 9.3 Stage 2: its steps

- The Relay's steps play only at stage ≥ 2, or while `PlayerSeesRelay`.
- **Gain:** 0.55 + 0.45 × (1 − F/18) inside stage 2 (a floor, so the first steps are audible), fading to 0 across the 18–24 m exit. **Muffle** from `PathOpeningCost`: 0.3 Ajar, 0.55 one shut opening, 0.85 two or more; plus a distance low-pass always, so the first steps read muffled (Red's word). From its real position.
- The existing Presence instance becomes a continuous **coil hum** at stage 2, same gain and muffle (Q3d), so a still Relay (Listen, a look, a break wind-up, the hold) stays audible: no gap > 1.2 s.
- **FMOD:** the RelayFootstep (max 42 m) and RelayPresence (max 30 m) events lose their straight-line distance attenuation (bank change in `fmod_frontrooms.py`) and take a `PathGain` parameter; added to `fmod_check contract`.
- Acceptance: at the stage-2 entry distance through one shut door, step peaks are ≥ 3 dB above room tone (SP; sound chat measures).
- **2026-12-19, signed, not landed (A102: 游戏视觉 signing for 系统设计 on Red's word "系统设计的数字由游戏视觉来签"; built by 声音设计):** the steps play from stage 1 (WarnStage ≥ 1), not 2, as Red asked on 12-18 (heard sooner and placed). The far band F 18–30 gains 0.2 at 30, rising to 0.55 at 18, and is gone by 36 (stage 1's exit); far steps not seen are muffled at least 0.6; inside 18 m as above. The new acceptance, replacing the bullet above: at F 30 through a shut door ≥ +3 dB over the room tone (measured +5.5), and at the stage-2 entry ≥ +6 dB over the player's own step (measured +8.1), both in a 150 Hz high-passed laptop band. The first bullet's "only at stage ≥ 2" holds until it lands (Red's 批准落地 in 声音设计's chat).

### 9.4 Stage 3 and the cue sheet

- **Lock-on cue** (fired by `TargetAcquired`, never by `OnRelayState`): a magnetic door-holder release plus **one damped chime strike**. Door-holders released on alarm and coded chimes are both verified for 1990; the release 'thunk' itself is a Foley choice (the magnet only lets go; the closer and latch make the sound). 0.6 s, attack ≥ 15 ms, peak 3–6 dB above room tone, from the ceiling over you. The **only tonal chime in the game.**
- **B3 (Red 2026-12-19, signed by 游戏视觉 for 系统设计):** the lock-on chime stays the only tonal chime and still says only 'seen', at least 6 dB over the room tone in the laptop band (150 Hz high-pass; measured +6.7). The chase's start (StateChanged(Chase), from no chase) has its own sound from the Relay's body: 3D, heard as its steps are (the path's level, the muffle, darker behind); full, or short for a re-lock in the same encounter or within 30 s of a full one. The 2D chase bed starts with it. On losing it, bed and heartbeat fade over 3 s and nothing else plays. Hunt, Search, Lost and Withdraw never sound (G7 unchanged). `Relay/Stinger` is retired. (Documentation/Course/CHASE_SIGNALS_RESEARCH.md §4.3-4.4; AUDIO_CONTRACT.md "B3".)
- At lock-on: no new bursts; the current one finishes. The chase wave takes the lamps at chase start, **centred on the player's room set, never the Relay's cell** (v1 30_narrative §2 said "from its cell"; that breaks §3.1). Lamps never snap to steady as a "found" signal.
- Chase bed and heartbeat start at `StateChanged(Chase)` and fade over 3 s at LoseTrack. No Lost stinger.
- **RESTORE** (Q3c): only on a true Away, only if stage ≥ 1 was felt. **Audio only:** the HumBed returns to normal pitch and +3 dB over 1.5 s (the ballast recovering). No clunk, no lamp change.
- **Tension** follows the stage only: 0.05 / 0.2 / 0.4 / 1.0 for stage 0 / 1 / 2 / 3; rise 1/s, fall 0.25/s. Heartbeat from exertion and Chase only.

| Cue | Means | Sound family (one each) | Where | Caption |
|---|---|---|---|---|
| Lamp burst + ballast groan | it is near | brown-out groan (HumBed) | your room | [lights dip] |
| Steps + coil hum | it is close, there | heavy muffled steps, low hum | its position | [muffled heavy steps] |
| Scuff-and-turn | it nearly saw you | one foot scuff | its position | [it stops and turns] |
| Lock-on | it sees you | thunk + the only chime | ceiling over you | [alarm chime: you are seen] |
| CALLED | your noise called it | dry latch tick (+ buzz ×3) | ceiling of your room | [alarm panel clicks] |
| Device | you tripped this | the device's own sound | the device | [door alarm] / [glass breaks] … |
| RESTORE | it has left | hum returning | your room (2D) | [alarm panel resets] |
| Give-up beat | — (no cue: steps stop, then recede) | — | — | — |
| Tier rise | — (no sound; more devices are the tell) | — | — | — |

Player-facing text never uses the word "relay" for panel sounds. Captions feed the in-flight `FrontRoomsCaptions` (its AHEAD/LEFT/RIGHT/BEHIND tag applies to positional cues only).

### 9.5 Photosafety and accessibility

- **Limiters:** per fixture for ambient lamps; per room set for Warn. A change that would make a 4th flash in any 1 s window is delayed. A flash = a pair of opposing changes ≥ 10 % of full level with the darker state < 0.8 (WCAG 2.3.1). **Episode** = flashes less than 1 s apart; ≤ 5 s. Design target ≤ 2 flashes/s for every mode. Bit-identical when nothing is limited (fixture parity test).
- **Ambient lamps with default settings:** mode 1 (stutter, today PerlinNoise(t·23) between 0.95 and 0.05) becomes 2–3 dips on **0.5 s** slots, floor 0.5, 60–80 ms ramps, episode ≤ 1.5 s, then ≥ 2 s steady. Mode 2: dropouts held ≥ 0.34 s, ≤ 1/s. Mode 3: one strike, ≤ 1 per 4 s. **Landed 2026-10-22 15:02 (关卡设计 M2; MapWorld 223da401, WarnLamps 72c6c5f4).** As built:
  - Stutter plays 2–3 dips on **0.55 s** slots (not 0.5 s), floor 0.5 (+0.1 spread), 60–80 ms ramps, an episode ≤ 1.5 s, then ≥ 2 s steady.
  - Failing dropouts last ≥ 0.34 s, at most 1 a second. A Dead strike comes at most once every 4 s, never inside a warning room set.
  - Every mode is designed to stay at or under 2 flashes a second. A per-lamp limiter backs it up: at most 6 changes (3 flashes) in any 1 s, and the next change waits.
  - Steady, Dim and Off are bit-identical to before. Reduce Flashing keeps its single sag to 0.7 over 0.6 s.
  - Measured by 关卡设计: the Stutter maximum went from 14 to 2 flashes a second, and lamps over 3 a second from 1,596 to 0. Before the landing, 游戏视觉's lamp check had measured a Tall-hall Stutter lamp at 9 flashes a second during a warning.
  - M1 + M3 built 2026-10-22 20:47 (关卡设计 s18 kit, MapWorld ca24a280 / WarnLamps 8c3b2f11; M1 and M3 are named in 游戏视觉's lamp check). The warning set's Failing lamps cross-fade to Dim and Stutter lamps to Steady (≥ 0.3 s, ≥ 0.5 s with Reduce flashing, every frame step ≤ 0.10). They dip with the burst at ≤ 2 flashes/s (1 with Reduce flashing), so the limiter is never needed, and they cross back 2–6 s after stage 0 over 1.2 s. Measured on a 7-lamp room: own flicker inside a warning 501 → 0 changes; burst set 2 → 7 lamps. On CAUGHT the held lamps stay steady behind the card until the scene reloads (photosafe; no reset needed).
- **REDUCE FLASHING** (exists, `aba5f77` / `ef061ae`: overrides ramp ≥ 0.5 s; ambient soft dip to 70 %): a burst becomes one sag to 0.7 over 0.6 s and back; no ink gasp; the chase wave a static sag.
- **LAMPS STILL** (proposed third value): no lamp level changes; stage 1 by the groan only.
- Never "epilepsy safe"; name the effect.
- **Audio:** a "Warning cue volume" slider; the lock-on cue never below room tone.
- **Assists, off by default:** captions (existing row) in the classes above; "Visual sound cues", a small edge marker for stage-2 steps and device trips (Q3e); with captions on, a rumble or vignette pulse (never a flash) at lock-on.

### 9.6 The wallpaper arrow motion in pursuit (decided 2026-10-07 with 平面视觉)

Red wants the pattern-native hint in the game: the wall's arrows click round to point a route in three 30° ratchets, then the rows step along it. These rules govern it during pursuit:

**As built (2026-10-22 21:48):** `FrontRoomsWayfinding` and `FrontRoomsWayCueDriver` (关卡设计) drive `FrontRoomsCueInk` (游戏视觉) in main. The cue is live on desktop and, turn only, on phones (C34); WebGL keeps the plain print. Corrected 2026-11-12: the station phase is built (M5), so on a floor whose station still holds its key the calm route leads to the station TV, and to the EXIT after the take (`FrontRoomsWayCueDriver.SyncMapStation`). The arrows turn only in the moments below: never outside a warning or a chase, and never because the player seems lost. *(Amended 2026-12-09 by A96, Red's "全部按推荐" in 交互设计's chat after the 12-06 playtest: at warning stage 0 with no wave, the lost watch leans the player's room set one click (lost stage 1) or two (stages 2-3) toward the calm route, sweeping out from the player; the full arrow and the stepping stay the Relay's, and a warning raises leaning cells from where they stand. In main 12-09 10:24, `land_walllean`; spec `research/interaction/wayfinding/20_design.md` §10.)* The EXIT and the station are placed once per floor and never move. m3 was settled on 10-24 by 信息设计, the cue's owner (B): see **Retract keeps the step rule** below.

| Moment | Arrows | Why |
|---|---|---|
| Stage 1 and 2 (`WarnStage`) | Only the walls of the player's room set click round, never in the Relay's room or within 2 cells of it. They point the **calm FLOW route** (since 2026-10-22: the station, then the EXIT, per C24, A20 and `research/cue_driver/MAP_ROUTE_SPEC.md`; it never looks at the Relay). No stepping | A local warning about you, and no position readout (LD R5) |
| Lock-on hold (`TargetAcquired` → +0.7 s, or +1.7 s under C37) | No change | The chime is the only stage-3 signal |
| Chase (`StateChanged(Chase)`, after the hold) | A travelling wave from the player's room set outward at 8 m/s. The arrows may switch to the **pressure route** (doors away from it that you can shut; LD R6) and the rows step | The same moment as the LD chase wave |
| Chase ends (`StateChanged` Chase → Search) | The wave retracts over 2–3 s, back to the calm route | The hint lasts as long as the chase |
| Withdraw, Restore | No change | "It has gone" is audio only (Q3c); the paper is never an all-clear |

- **The pressure route never leads toward the Relay** (系统设计, 2026-10-22, ruling on 关卡设计调研's review F10 of 关卡设计's draft `FrontRoomsWayfinding.BuildPressure`). Along the pressure dirs, the Relay's path distance may never drop by more than one cell (3 m), so a shuttable door that can only be reached by passing the Relay is never a pressure target. The +6 m near-Relay cost alone allowed that. If no door qualifies, the room set keeps its calm turn and the rows do not step, because a stepping row must never urge the player toward the Relay. The wave still runs. This refines "doors away from it" in the Chase row; it adds no new decision. *(12-19, A112: this does not apply inside the zone look's near ring and core, where the arrows point toward the Relay on Red's 「指向怪物」.)*
- **Rhythm:** fixed, at 平面视觉's two step speeds. Never tied to the Relay's speed or distance, which would make the step rate a proximity readout.
- **Tiers:** no tier gate. Tiers make the Relay better, never the hints fewer. After it lands, the evader bots measure it; if chase escape is above 50 % at T1 or 35 % at T5, shorten the pressure-route reach at T4–T5.
- **Safety:** whole-wall stepping is a moving repeated pattern (Game Accessibility Guidelines). With Reduce Motion on, the arrows click round but never step, and the chase wave is a single static reveal.
- **Never:** marks the Relay's position, marks a trigger room, or reacts on walls the Relay walked past. *(This stays the walls' rule. Since 2026-12-09 (A97) the lamps, not the walls, show where it has lingered: a shed circuit, coarse and lagged, §9.7. At a stage 0 -> 1 entry the room set's turn waits until the episode's first burst has ended, so the lamps are the first cue and the arrows confirm them.)* *(12-19, A112: the one exception, on Red's 「指向怪物」 (19:27:17, 分区光照's chat). Inside the zone look's near ring and core every wall arrow points one step along the path toward the Relay. Everywhere else this rule holds.)* *(12-19 19:5x, rule 11 rewritten (A113): this bullet is the arrows' rule only. The wall surface itself may now show the Relay: the wall W1 changes round it within 12 m while it is in sight, and leaves traces where it lingered 3 s or more, never from travel. The shed's lamps no longer show where it lingered (retired, §9.7).)* *(12-20, A115, on Red's words at 02:18:20 and 02:19:07 in 游戏视觉 · 墙面脱落's chat and 「只用墙纸提示」 at 02:20:48 in 总控's: "never from travel" now holds only for the fresh trace, the one wall that comes down where it lingered. Every room it has walked through, at any speed, loses its wallpaper while the player is away, more at each return, and stays so until the floor changes; a room that still holds something for the player keeps its paper. Bare walls carry no print, so they show no arrows.)*

**Driver contract (checked 2026-10-07 against 平面视觉's `research/cue_driver/CUE_DRIVER_INTERFACE.md` v0.1, §3).** Its mapping matches the table above. These points make it exact:
- **Keys.** The wave keys on `StateChanged(Chase)`, which exists today. In v2 the same event fires at the end of the hold, so the driver never subscribes to `TargetAcquired`. Today Chase starts on first sight with no hold and no G3 gate, so a preview from the current build shows the wave without the warning ladder.
- **Chase ⇄ BreakDoor.** A door break inside a chase is still the chase. `StateChanged(BreakDoor)` changes nothing, and the `StateChanged(Chase)` that follows the break must not restart the wave (idempotent).
- **Retract on any exit from the chase**, not only Chase → Search. Today the unbuilt-cell re-arrive also takes Chase → Listen, and a test placement goes to Search. v2 deletes the re-arrive, but the driver should not depend on that.
- **Retract lands on the stage.** When the wave retracts while `WarnStage ≥ 1` (the usual case right after a chase), the room set ends on the calm FLOW route, turned and not stepping. Only cells outside the room set go back to 0. If the pressure dir and the FLOW dir differ, the cell turns back first, then makes the stage-1 turn.
- **Retract keeps the step rule** (m3 = B, 信息设计, 2026-10-24; `research/cue_driver/CUE_DRIVER_INTERFACE.md` v0.2.5 §3). During the 2 s retract, a stepping row settles in one click when its next step would bring the Relay more than one cell nearer, instead of finishing its 6-click loop unchecked (up to about 3.25 s). It is the pressure-route rule above, applied to the retract.
- **Precedence:** Caught (freeze) > wave > stage. A `WarnStageChanged(0)` during a wave is held until the wave has retracted, so the walls never jump mid-chase. Today the stage can drop during a long chase; in v2 stage 3 latches.
- **Stage 2 ↔ 1 changes nothing.** Only 0 turns the set back.
- **The room set follows the player.** It is the same function the stage-1 lamp burst uses (§9.2: the room you stand in, otherwise BFS over Open edges, depth ≤ 2, ≤ 9 cells, start rooms excluded), owned by 关卡设计 and shared, so lamps and walls always agree. The lamp widening rule (zone, depth 3) is for lamps only. When the player changes room set at stage ≥ 1, the old set turns back and the new set turns.
- **The Relay exclusion is tested when a cell starts to turn.** A turned cell holds when the Relay later comes within 2 cells. Turning back as it nears would be a position readout. The wave has no exclusion, because in a chase you can see it.
- **No route, no turn.** *(Superseded on 2026-10-22 by C24 and A20: once each floor has its station and EXIT, the calm FLOW target is the station until the floor key is taken, then the EXIT, as in the decisions block at the top. The map-side spec is `research/cue_driver/MAP_ROUTE_SPEC.md` v1.0.1 (关卡设计调研, 2026-10-22, sha1 a68ab957): targets, costs, frontier seeding for an unbuilt target, one field shared with the tutorial's M5 BeaconPath, tests R1–R8. It replaces the interim rule and its ladder below, which are **not to be built**: before C22's EXIT exists the route has no target, so the walls stay still and the lamps and groan carry stage 1 (spec §1, §7). The text below is kept as history.)* Until the exit (§4 Q1 of the driver doc) is defined, the interim FLOW target is the nearest unvisited threshold: a zone-border door or arch/open edge the player has not crossed (agreed with 关卡设计). Windows and pry-only edges never count, and a trigger room's armed area costs high, so the route never steers into a device. 关卡设计 keeps the set of crossed border edges. **Fallback ladder** (Tall zones border non-Tall zones only through windows; since C33 landed on 2026-10-29, each also has one doorless arch to a lower neighbour): (1) the nearest unvisited threshold anywhere in the player's walkable component (door, arch and open edges; not only the current zone); (2) else the nearest walkable threshold, visited or not, usually the way in; (3) else message 0, with lamps and groan only. The chase pressure route (shuttable doors away from it) falls back to the same ladder. **The cue never points at glass,** in any stage or in a chase. The share of stage ≥ 1 seconds with message 0 is logged by zone height; above ~25 % in Tall halls, revisit through a map rule (a Tall–non-Tall door), not the cue. *(It was 41.9 % of Tall cells on 2026-10-22, and Red adopted the map rule on 2026-10-29: C33 = 2, landed at 19:33; R7 then measured 5.0 %.)* The search covers built cells only (`IsBuilt`, about 40 cells across at buildRadius 2) and never makes the map generate; a threshold past the built edge falls to rung 2. The target is re-evaluated only on a player-cell or `PassageRevision` change, so it never flickers per frame; only cells whose dir changed turn back and re-turn. With `doorsNeedKeys` on, a door the player has no key for counts as a wall. With no target the cell stays at 0, and the lamps and groan still carry stage 1.
- **No darkness gate** for the pattern-native cue. Under the v2 burst, lamp level stays 0.68–0.84, so a 0.55 gate would never open in a lit room. It would also tie the cue to lamps, and v2 keeps lamps meaning only "near". The 0.55 gate belongs to the old glow-ink hint.
- **WebGL** may be turn only. That is the Reduce Motion path and carries the same information (direction), so the rules stay identical. Gate it by platform; desktop is unchanged.
- **Reset** to all-0 on run restart, map rebuild and `ResetWarningMetrics`.
- **Invariant (added to G7):** at stage 0 with no chase, every cell is at state 0 or retracting, or leaning for a lost player (one or two clicks, never the full turn or a step; A96, 2026-12-09). Ambient keyframes never use cue vocabulary.

**Numbers.**

| Parameter | Value (SP) | Why |
|---|---|---|
| Stage 1 band | enter W ≤ 30, leave > 36, hold ≥ 4 s (fixed across tiers) | DBD bands; never strobes at an edge. |
| Stage 2 band | enter W ≤ 18, leave > 24, hold ≥ 3 s (fixed) | Covers 12 m sight in F terms. |
| Dip | 0.55–0.70 ×; 0.10 / 0.06–0.15 / 0.22 s; starts 0.55 s apart | ≤ 1.8 flashes/s; dips never merge. |
| Burst | 2–3 dips ≤ 1.6 s (stage 1); 2 dips ≤ 1.05 s (stage 2) | Short episodes. |
| Quiet gap | 3–6.5 s (stage 1); 2.5–4 s (stage 2) | Two readable rates, not a radar; ≥ 2.5 s steady. |
| Exclusion | no burst lamp within 2 cells or in the Relay's room | Red: never where it is. |
| Widening | < 2 live lamps in 16 m → zone, depth 3, ≤ 12 cells → audio only | A warning never fails silently. |
| Ballast groan | −3 to −6 dB, −40 to −100 cents | Present in every mode. |
| Stage-2 audio | gain 0.55–1.0 inside, fade 18–24 m; muffle 0.3 / 0.55 / 0.85; gap ≤ 1.2 s | Audible from the first step. |
| Lock-on cue | 0.6 s, ≥ 15 ms attack, +3–6 dB, the only chime | Clear, never a jump scare. |
| RESTORE | hum +3 dB, pitch back over 1.5 s; audio only | Lamps mean only "near". |
| Ambient mode 1 | 0.5 s slots, floor 0.5, ≤ 1.5 s, then ≥ 2 s steady | Today's strobe fails by default. |

**Sources.** DBD Wiki, Terror Radius and Chase; PC Gamer, Kadoi and GamingBolt on Mr. X; Phasmophobia Steam thread; MCV/Develop, *18 things we learned about Alien: Isolation*; GosuGamers on Silent Hill; Leonard, Thief; Couvidou; Sharp; Walsh; W3C WCAG 2.3.1; Xbox XAG 118; Game Accessibility Guidelines; HardingFPA; Push Square on TLOU2 assists.

### 9.7 Its ground: dark circuits (decided 2026-12-09, A97; built 12-11, retired 12-19)

*Retired 2026-12-19. Red, 09:56 in the chase-signals chat: 「确认 (c)，关掉 territoryShed」. territory_off landed at 19:00 on his 18:57:42 「批准落地」 in the first-room chat. The dwell count moved from the lamps to the wall traces (A110). Rule 11 was rewritten at 19:5x on 「按这段改」 (A113): no circuit stays dark after the Relay leaves, and the walls, not the lamps, show where it lingered. The rest of this section is kept as the record of what was built and switched off.*

Red, 2026-12-09, in 系统设计's chat: "全部按推荐" (variant B in two steps). The full spec, with owners, numbers, tests and the research behind it, is `research/relay_pursuit/50_lamp_territory.md`; this section is its summary.

- **Two lamp signs, two meanings, never alike.** W1 (§9.2) = "it is near you": an event in your room, a sag that never goes out, never at the Relay. A shed circuit = "its ground: it is working there, or was a minute ago": a state at the Relay, seen from outside, fully off with emergency light.
- **Circuits.** 4 x 4-cell blocks aligned to chunks; a room of at most 16 cells, a Tall hall, or the station is one circuit; fragments under 4 cells join a neighbour of the same zone. A pure function of the floor seed and the chunk, the same on every platform. Never sheddable: the EXIT's 5 x 5, the start area, X, the pool, an armed or tripped Run! room.
- **Presence.** While OnMap, the circuit under the Relay gains presence: 1.0 / s standing (below 0.3 m/s), 0.6 / s at slow work (up to 2.2 m/s), 0 travelling (2.5 m/s and over, chase included); out of it presence decays 0.1 / s. At 3.0 the circuit sheds. So the dark marks where it works, never where it walks, and the 1.5 s step-in never marks the arrival.
- **The shed.** A new override kind (`LampFx.Shed`, multiplier 0, held until released): every lamp of the circuit to 0 in 0.25 s with a 0-0.15 s stagger (0.5 s under Reduce flashing), one relay clack at its centre heard within about 15 m of path, every fixture hum in it gone, battery twin-head emergency units on (`Kit_EmergencyTwinHead`). Targets: the floor in the emergency pools 6-12 % of normal, the walkable path never under about 1 %, the Relay's silhouette at least 3 : 1 against the nearest pool, lit against shed at least 8 : 1.
- **Hold and relight.** Dark while it is there, then until its last presence + U(45, 90) s, never less than 20 s after the drop; at most 6 shed circuits a floor (a seventh relights the oldest trace not touched in 20 s). Relight: a 0.8 s ramp per lamp (1.0 s under Reduce flashing), staggered 0-1.2 s, the heads off at the end, the hums back. NextFloor clears every shed; a revisit shift releases a shifted chunk's.
- **It never helps either side hide.** RelayLit is true for a Relay in its own shed circuit within 16 m (its lens and the emergency pools light it), so PlayerPerceivesRelay and the prompt gates follow; its standby lens glow rises to about 0.15 there. Its sight still has no light term (rule 11: darkness is never cover).
- **Not a radar (rule 11, on Red's word).** Coarse (12 m or a whole room), lagged (at least 3 s, never while it travels), persistent and so ambiguous (45-90 s after it has gone), seen only in line of sight, heard only near; nothing on the HUD, the phone, the plan or the map. The phone's dark-room look keeps following lamp modes only, so a shed never reaches it. Bots test it (G-g in the spec): the Relay stands outside every shed circuit for at least 40 % of its on-map time, and an observer of every shed circuit cannot place it within 12 m more than half the time; if either fails, the threshold or the circuit size goes up.
- **Composition.** W1 in a shed cell shows nothing (the lowest multiplier wins) and only its sound plays. Stage 2's steps are unmasked inside a shed circuit (no hum). Lock-on and chase change nothing in the lamps (no snap). The arrows' calm route ignores sheds (the +30 m per shed cell option is open). The ink's burst gate must not read a Shed override as a burst. The quiet-player sweep leaves a lagging trail of dark blocks; a device call's search sheds the place you made the noise.
- **Teaching.** The run's first encounter opens with the show stop (A99): the Relay stands 4 s in a circuit the player can see 15-30 m away while the player's room sags; its clack carries about 30 m this once. Then the learning window (A99).
- **Step 2, after step 1's playtest: far pools.** One more channel in the room-tone table (each cell's lamp level, overrides included, for lamps whose Light is off) drawn as a soft floor and lower-wall pool, crossfaded over the 13-16 m fade, never through a wall: far lit cells look lit, far shed cells look dark, and the light stops following the player. Desktop, iPhone and iPad; WebGL keeps the lens holes unless its own track takes it.

---

## 10. Player verbs

**Rules.**
- **Walk** at 3.2 m/s is silent to the panel at every tier and faster than every non-chase speed. From T3 the on-map Relay hears walking within 3–5 m of path (§7).
- **Handheld gaits** (Red, 2026-10-08, touch run redesign; iOS/Android only, while `FrontRoomsHandheld.Active`):
  - **Slow:** silent at every tier. This is the quiet option on touch.
  - **Walk:** heard by the on-map Relay only, never by the panel: loudness 9 m of path (× hearing, v2 base 1.0; today 9 × 1.4 = 12.6 m), once per 0.5 s step. Attention **0**. At T3–T5 it uses max(9, the desktop walk value).
  - **Run:** the sprint step, 27 m, +3.
  - Why Attention 0: +1 per step would be +2/s with no decay while walking, so a walk would summon the Relay in about 30 s. Walking may be heard up close, but it never calls.
  - This is a platform asymmetry, because desktop walking is silent at T1–T2. The Step-0 bots run on desktop, so the baseline does not cover it. A handheld bot mode is needed before G1 or G8 can be claimed for touch.
- **Speed classification** uses input-driven velocity only (walk or sprint wish), never the door pull step (`PullStepSpeed` 4 m/s) or the title glide.
- **Doors** (body doors since Red's picks of 2026-10-31, A50; the rulings are A57). **Nobody presses a button to move a door.** The player's verbs are contact gaits: the result of the body meeting the door's collider (Red, 交互设计 chat, 2026-10-31, in the transcript 11:57 PDT: "…这几种交互手法应该都是不需要玩家按下一个按钮去开门的，都是玩家移动的时候，和门的碰撞体发生碰撞之后的结果。"). E moves no door: it shows only a hint (WALK INTO DOOR; STEP BACK TO SHUT). The number rows are V5's and did not change; what changed is what triggers them.
  - **EASE:** a squeeze (the slow gait, after a short lean on the latch) or a walking push. A squeezed crack rests where the player stops (2A). The 0.55 s swing (unchanged, so `FrontRoomsShotTimings` and the door Foley segments hold) and a soft latch click. 6 m, +1.
  - **BARGE:** a frontal sprint contact within 60° (9A). Letting go of RUN up to **0.15 s** before contact still counts (the carry). A new 0.3 s swing. 18 m, +8. Outside the 60° cone a sprint contact is not a barge.
  - **The pull is the only shut** (Red's 1C, "只回头拉，完全没有关门按键"): turn back, rest the dot on the leaf for 0.3 s, step back for 0.12 s. It is an EASE, or a **SLAM** (0.3 s swing and a frame bang, 27 m, +12) when the player's feet crossed that door's line sprinting within the last **2.0 s** and the step back is at walk speed or more; a slow step back after a run is the quiet shut. A pull latches any Ajar leaf whole.
  - **The two windows are different things.** 2.0 s is a crossing record kept by door edge, for the pull. 0.15 s is a release carry, for the barge. Both replace V5's "sprinting, or within 0.5 s of the last sprint frame" for the player only (A57).
  - **One noise per verb:** one `DoorMoved` per verb and one verb per contact episode per door (the episode ends 0.5 s or 0.5 m after the body leaves), so inching never doubles a noise.
  - **Free, no noise and no Attention:** the lean on the latch (design values 0.12 s walk, 0.30 s slow, 0.40 s blind push, 交互设计's estimates), a slow try on a locked door (4A, silent), a broken door's wobble, a bump while the key is in hand, a blocked thud. A leaf at rest at 70° or more is a wall to the body.
  - **A held door breaks (3A):** a Relay OPEN or PUSH whose leaf has rested on the player for 0.6 s becomes a BREAK at once with no licence. A break throw stopped by the player's body outside a sanctuary is a catch. Holding a door buys about 0.6 s plus one break (1.9 to 2.5 s), then it is over (交互设计's estimates).
  - **Special doors:** the start door and the stairwell north door are body doors too (6B) and raise no Relay noise; their shut-behind stays scripted. An alarm bar (10A) opens only to a facing (60°), straight (30°) push held 0.4 s; a barge or a graze is a hard stop with ALARMED. The EXIT seal stays the only other door that shuts itself.
  - **The bots keep `TryOpenDoor`, `PlayerFast` and the 0.5 s** (an E-style open and shut), so G5 and every baseline stay comparable. They measure nothing about body doors until the `-autopilotBodyDoors` round (a human at a mouse, a pad or a thumb pays a stop, a turn and 0.12 s of step to shut a door; G5's grade says nothing about that). The stamina lever (0.4 s per slam, estimate, 0 by default) stays 系统设计's: if the chase slam needs more price it is the lever, never Attention.
  - **Built and live:** source-integrated by Codex on 2026-10-31 17:14 (doors only, dark; acceptance 17:20 in a silenced clone, no G1 to G8 grade). Switched on in the builds at 21:01 with `FRONTROOMS_RELAY_V2` and `bodyDoors = 1` (C44, answered by Red 11-02: "用 v2，测试过了才用"). 2026-11-01: hint strings 13:57, the door lesson on the title, pause card and touch legend 14:12, and a smoother barge at 21:13 (Red, 交互设计 chat, 18:52 PST: "然后目前门被撞开的这套逻辑实际体验特别卡卡的…"; measured in a clone, not run in Unity). **Nothing here has been played by anyone yet.** Behind a flag: alarm doors (`alarmDoor = 0`), the stamina lever. Not built, not approved: a USE SHUTS DOORS assist (O1) and the door-row-12 question (watching the 11-03/04 testers), which Red has not answered.
  - **Shut by touch too (Red, 11-04, decision 14: "要，选 B"; A63).** Two more ways to shut a leaf, still no button and no USE. **Push-shut** (built 06:43): a slow press on the face the leaf hangs toward squeezes it back, a walking press swings it shut and latches it, a sprint into that face slams it. **Touch-close** (built 06:57): a press on the face you pushed of a leaf open at rest (70° or more), with the view facing it, closes it after the walk lean; a quiet EASE, or a SLAM when you sprinted through that door within 2.0 s. The game steps the player clear (at most 0.35 s); under the Relay's sight or in a chase it does not, and the leaf waits on the body. The noise numbers are the pull's (ease 6 m / +1, slam 27 m / +12), so §7's and A61's door loudness stand. This softens "the pull is the only shut" above; the pull stays the way to shut a door from behind. Compile-gated, never played; row 12 (watching the testers) is unanswered.
  - A door can be swung again only once its swing has finished (no door spam).
  - A shut door is a barrier: +9 m to all hearing and warnings, blocks sight, a WALL to a Relay without a licence (§5).
  - **Ajar** (`Passage.Ajar`): a leaf at rest between 3° and 70°, whether the Relay's 30° OPEN, a crack the player left (2A) or the unlock's 10° (11B). +4 m, blocks sight. The Relay pushes through in 0.4 s (source Relay). The player moves it with the body (an ease) or pulls it shut whole (+9 m).
  - **Broken doors (Red, 2026-10-14: "a broken door cannot be shut, and the crosshair shows that it is broken").**
    - **What it is:** once the Relay breaks a door, the door is broken for the rest of the run. It stays open, hanging crooked. The player cannot shut, open, ease, barge, slam, lock or unlock it.
    - **What follows for the systems:**
      - It is an **Open** passage (`Passage.Open`). It costs 0 m for hearing and for the warning field. It never blocks sight. It is never a WALL and never needs a licence.
      - **A broken locked door is open to everyone.** Its zone lock no longer applies. The key still opens the zone's other doors.
      - It is lost as cover for good, so shutting doors keeps its value only while the Relay leaves them whole. v2's licences (§5) make breaks rare: the Relay only breaks a door it heard or saw you go through.
      - It is an honest trace of where the Relay has been. It reveals no position now.
    - **Persistence:** it is kept by edge for the whole run, through chunk drops, rebuilds and revisit shifts. Main already does this: `brokenDoors` (FrontRoomsMapWorld.cs:443, :1453-1456). It clears only with the run (Caught → restart is a new map) and through the test tool `ResetDoorForTools`.
    - **E on a broken door:** no door action (E never moved a door after A50; this is the hint and the reaction).
      - `Use` returns a new `UseResult.Broken`, appended to the enum (today it returns `None`, :2478).
      - The HUD plays a "won't shut" reaction. The crosshair motion is 平面视觉's.
      - The leaf may wobble for the player. 声音设计 can add a small hanging-leaf Foley through an event.
      - **The Relay hears nothing:** 0 m and Attention 0. It is a failed action, not a door verb, and the feedback must never cost the player anything.
      - The reaction cannot retrigger within its own length, like `Rattle.Duration`.
      - **HUD (Red picked B·4 "hangs off its hinge", 10-14; `hud_build/DECISIONS.md` #11):** on aim the dot becomes a door. The build is 800 ms: complete at 440 ms, then the leaf swing settles. The "won't shut" reaction is 550 ms, which is also the guard (repeat E within it is ignored). Leaving takes 300 ms back to the dot. The full grammar is in `research/computer_ui/30_crosshair_grammar.md`.
    - **Aim:** at the hanging leaf within the door reach (2.4 m).
      - `Describe` returns a broken prompt kind instead of null (today null, :2453). Return a kind, not a string, so the HUD keys its state on it.
      - The strings ("BROKEN" / "WON'T SHUT") are 平面视觉's to settle with Red.
      - Touch: the USE button shows the same state, and a tap plays the same reaction (touch chat).
    - **While the Relay is breaking it** (`IsBeingBroken`): no prompt, as today. The door is visibly and audibly being hit, so the HUD adds nothing.
    - **Tests:**
      - E on a broken door never changes its state and never emits a Relay noise.
      - A broken door stays broken after a chunk rebuild and a revisit shift.
      - Its passage is Open, with 0 m in the path field.
      - A broken locked door lets a keyless player through.
  - **No rehang** (Red, 2026-10-14, Q9: "门一直坏着"): broken doors are never repaired during a run. The v2 rehang (broken → Ajar during Away) is dropped.
- **Windows** (two targets, two inputs):
  - The **pane**: "HOLD E · BREAK GLASS", 1.0 s as today: an instant call.
  - The **sash latch** (its own collider on the meeting rail): "HOLD E · PRY SASH (quiet)", 4 s, 8 m, +8, leaves it open for good. Progress banks between holds; in TAP TO BREAK mode taps bank pry progress. Plain windows only.
  - **Foiled windows:** foil tape on the glass perimeter (detects breakage) and a magnetic reed contact on the sash (detects opening). Both are verified as common by 1987; that the foil was silver is not. Prompt on the latch: "HOLD E · PRY SASH · ALARMED". Any way through calls.
  - **Plain-window rule:** every tall–neighbour border with windows keeps ≥ 1 plain window; every tall zone keeps ≥ min(2, window count) plain. Foil is a pure function of the edge hash and the **tall zone's stored tier** (a window border always has exactly one tall side): rank the tall zone's window edges by hash and keep the lowest ones plain. Validator: identical across rebuild and revisit shift.
- **Stamina:** adopt the landed winded rule (empty → winded until 1.0 s of stamina is back, i.e. 1 s delay plus 1 s at 1/s); a held Shift resumes the sprint then (no fresh press). `stepTime` resets when a sprint starts; a sprint step needs ≥ 0.5 m of movement since the last.
- **Teaching walking** *(revised 2026-10-22: the live text hints are superseded by tutorial T5 (A17), and the legend is split by platform; source: 总控's X2 re-review, `Documentation/Takeover_2026-10-18/reviews/X2_rereview_v3_20261022.md (section "Merged from X2_rereview_v2_20261022.md")`)*:
  - **Placard, both platforms:** the evacuation plan at the start door, map side, with a copy at sanctuaries. Its numbered lines are sheet A's (Red 10-22), signed by 叙事设计: `WALK, DO NOT RUN.`, `CLOSE DOORS BEHIND YOU.`, and so on (narrative A.12 wording; the exact pre-1990 text of "WALK, DO NOT RUN" is unverified).
  - **No live text cards.** The planned CalmHints are dropped: "Walking is quiet. Running and slammed doors are heard." at Armed and at the first noise call, and "It's gone. Walk, and it may not come back." after the first RESTORE. T5 removed the text cards: the controls show once, on the title and on the pause card (A17, Red 10-22 in the 教程设计 chat). Since 10-24 the pause card is the settings menu, and its CONTROLS tab carries them (A17 amended).
  - **Legend, desktop** (title, and CONTROLS in the settings menu): as built on 2026-10-30, `WASD MOVE · MOUSE LOOK · CTRL SPRINT · SHIFT SLOW · E USE` (交互设计, A36). Desktop walking is heard since then, so "WALK quiet" is gone on every platform. v2's verb hints (ease quiet, slam when running, pry, glass calls it, stand still) are added as those verbs land.
  - **Legend, phones:** 交互设计's X2 handheld legend, which teaches `SLOW · UNHEARD` (in main since 2026-10-22 20:2x). On a phone a normal walk is heard at 9 m and only the slow gait is silent (`TOUCH_CONTROLS.md` gait table), so a phone never shows "WALK quiet". Since 2026-10-30 the desktop follows the same rule (A36).
  - The warnings are explained once, in the legend, never live.
- **Sanctuaries, "dead circuit" rooms** (v2.1; Q7c):
  - Props: an amber TROUBLE lamp, a detector hanging by its wires, a bell with no clapper, an OUT OF SERVICE tag, and an entrance placard "ALARM CIRCUIT OUT OF SERVICE · NO DETECTION IN THIS ROOM". One-time hint on first entry: "Dead circuit. It won't come in here."
  - ≤ 12 cells, one entrance, ≈ 1 per 3–4 zones at every tier, never a trigger room or next to one, ≥ 15 cells from the start, never the only place a key lies. **Placed by coordinate and stable through revisit shifts** (a shift may re-dress furniture, never add, remove or move it). Same for trigger rooms.
  - The Relay never plans into their cells. No catch and no spotting fill while you stand in one. Panel gains 0 inside; noises inside still reach its ears.
  - A chase that reaches one ends at the threshold: it watches up to 6 s in the "almost" pose (stage 2 goes on), then the give-up beat and Withdraw. Never straight to Away.
  - Stage 1 inside is audio only. The dry clock pauses inside.
- **Keys:** pick-up silent; an unlock is an ease; the timed swing is source World.
  - Decided 2026-10-08 for the landed door shot:
    - **The open after a key turn** (`DoorOpenSource.Unlock`): *(revised 2026-10-31, A50 11B)* the key turn leaves the leaf 10° ajar and raises no `DoorMoved`; the 6 m, +1 moves to the first body push (or a barge). It replaced today's 14 m DoorMoved on 2026-10-08.
    - **A locked-door rattle** (`OnDoorRattled`): 6 m, +1.
    - **Ajar** stays 30° for the Relay's own OPEN (one `Passage.Ajar` value, appended to the enum). It reads as open from a distance, so a door the Relay came through is an honest trace; 10° would be hard to read. *(Revised, A57: Ajar now also holds the player's crack and the unlock's 10°, so it no longer means only 'the Relay came through'. The playtest checks that a player can still read a trace from a door.)*
  - **Shot cancel in v2:** `FrontRoomsDoorShot.Threatened` takes `TargetAcquired` (stage 3) or `Spotting ≥ 0.5` (§8), not today's "sight within 6 m". `SeesPlayer` is silent in v2, so a shot that cancels on it would work as a Relay detector.

**Numbers.**

| Parameter | Value (SP) | Why |
|---|---|---|
| Ease / barge / slam | 0.55 s, 6 m, +1 / 0.3 s, 18 m, +8 / 0.3 s, 27 m, +12 (V5's numbers; triggers are contact gaits, A57) | Closing doors behind you is free; panic costs. |
| Fast test | Player: frontal sprint contact within 60° with a 0.15 s RUN-release carry (barge); pull is a slam if the feet crossed that door sprinting ≤ 2.0 s ago and the step back is ≥ walk speed. Bots: sprinting or ≤ 0.5 s after a sprint frame (unchanged) | Pull steps never read as slams; the bots stay comparable. |
| Ajar | 3° to 70°; +4 m, blocks sight; Relay push 0.4 s; Relay OPEN 30°, unlock 10° (11B) | The LD door state machine. |
| Held door / contact episode | break at 0.6 s on a held leaf (3A); one verb per contact episode (ends 0.5 s or 0.5 m after the body leaves); lean 0.12 / 0.30 / 0.40 s (estimates) | Holding buys one break, not a wall; inching never doubles a noise. |
| Broken door | permanent for the run; Open passage, 0 m; E gives `UseResult.Broken`, no noise, 550 ms retrigger guard; HUD B·4, build 800 ms (complete at 440 ms), leave 300 ms; zone lock void | Red 2026-10-14: a broken door can't be shut. |
| Rehang | dropped (Red, Q9, 2026-10-14) | A broken door stays broken for the run. |
| Pry | latch, hold 4 s, 8 m, +8, banks progress | A tall zone is never a forced call. |
| Plain windows | ≥ 1 per tall border; ≥ min(2, count) per tall zone | Pure, per-zone, stable. |
| Stamina | landed winded rule; held Shift resumes; first noise at 0.3 s; ≥ 0.5 m per step | No beacon, no dead controls. |
| Sanctuary | ≤ 12 cells, one entrance, ≈ 1 per 3–4 zones, watch 6 s | RE2's save rooms. |

**Sources.** Sharp, DX:IW (doors and windows set attenuation); Vandal, RE2 Mr. X (save rooms; he waits outside); Walsh (teach explicitly, then subtly); Couvidou (readable rules invite luring); Thompson, TLOU (noise grows with speed); GameCritics, Amnesia: Rebirth (islands of safety).

---

## 11. Withdraw and relax

**Rules.**
- **Withdraw starts** when a look or search ends with nothing, FADE ends, a sanctuary watch ends, a sweep's time runs out, or a cut-off investigation gives up at a WALL door. An unbuilt cell goes straight to Away.
- **Sequence:** the give-up beat (2.0 s, head canvass, no cue); from T3 and not after FADE, a patrol of patrolSeconds in its zone (W ≥ 21 m when planned, no shut doors, counted against onMapCap); then the walk out at 2.6 m/s.
- **Exit, in order:**
  1. the entry it arrived by;
  2. the Relay entry farthest from the player;
  3. the build edge on the far side;
  4. the best unseen cell ≥ 10 cells of F from the player.
  Options 1–2: every route cell > 15 m of W from the player when planned, ≥ 4 cells inside the built window, no shut door — or, failing that, with **one OPEN** on its own route.
  5. **Terminal fallback:** if nothing qualifies within 2 s, walk to the reachable cell with the largest F that the player cannot see, and go Away there on the first frame it is occluded by geometry.
- **Timeout:** 20 s after Withdraw starts, the terminal fallback applies from wherever it is. Invariant test: Withdraw reaches Away within 25 s.
- **Senses on the way out:** hears at half range (one cautious look under FADE rules, counted toward lockOnCap, no re-dispatch); sight is the forward cone, spot ×2, lock-on only within 6 m. A lock-on here runs under FADE rules, then the withdraw resumes. Past onMapCap + 15 s it ignores lock-on.
- **Being seen while leaving** (`PlayerSeesRelay`): seen 2 s → re-pick the nearest exit that is unseen and away from you; watched 6 s → Away on the first frame it is **occluded by geometry** (both rays blocked, not merely off-frustum) **and** W ≥ 21 m or a door or corner lies between. It never vanishes in view, and never because you glanced away.
- **On Away:** `Withdrew(pos)`; Restore if earned; Attention 20; Pressure 0; RELAX.
- **RELAX:** relaxSeconds[tier]; noise adds nothing; devices call at once; no dry clock.
  - **Countable RELAX (2026-10-22, 系统设计).** Red asked in the 游戏视觉 chat for wall clocks and computers that run on real time, so a player can now time RELAX in the world (a phone always could). The rule stays as decided (C01), with no jitter, because counting it buys little: when RELAX ends Attention sits at 20 of the 60 threshold (T1) and decays, so about 4 s of sprinting still won't call it. Devices call at once even in RELAX, so RELAX only ever covers noise. The start is not always known (RESTORE plays only if stage 1 was felt; Away happens out of sight), the length shrinks with the tier, and an unbuilt-cell Away halves it. Revisit if bots or playtests show sprinting on a countdown: a per-seed ±15 s jitter (SP) is a one-line director change. **Red confirmed on 10-22 in the 系统设计 chat: "安全时间照旧，不加随机" (A25).** The old reason for freezing the terminal clock at 10:08 (`research/computer_ui/10_research.md`:556) no longer applies.
- For the narrative: "it leaves the way it came when that way keeps clear of you, otherwise by the farthest way out."

**Numbers.**

| Parameter | Value (SP) | Why |
|---|---|---|
| Give-up beat | 2.0 s, no cue | A visible, audible stand-down when close. |
| patrolSeconds T1..T5 | 0 / 0 / 15 / 25 / 35 s | Tiers stretch the hunt within the cap. |
| Exit route | > 15 m of W; ≥ 4 cells inside; one OPEN allowed | The walk out never re-enters stage 2. |
| Fallback / timeout | 2 s / 20 s; invariant 25 s; one clock from the first entry, a look never restarts it | No soft-lock, no endless stage 1. |
| Seen while leaving | 2 s re-pick; 6 s → occluded Away | A follower can't pin it. |
| Withdraw hearing | half range | Noise is never free. |
| relaxSeconds | 100 / 90 / 80 / 70 / 60 s | §4. |

**Sources.** Thompson, *Revisiting the AI of Alien: Isolation* (retreat parameters, never despawns in view); Couvidou (give-up beat); Booth (Relax); Leonard, Thief (audible stand-down); Shacknews, Evolve; GameCritics, Amnesia: Rebirth; GamingBolt, Outlast.

---

## 12. Tiers and escalation

**Rules.**
- **Counting:** tier = 1 + floor(unique `GridCoord`s stood in outside the start area / 150), capped at 5. A HashSet of coordinates: regenerated chunks never count twice; backtracking can't farm tiers. The tier never falls; catches never count. The 120 s stall rise is deleted (Game.cs:910-917); the dry-spell sweep answers stalling.
- **Stored first-generation tier:** each chunk coordinate and each zone stores the tier at its first generation (a zone at its first `ZoneOf` query). Lamps, devices, trigger kinds, the budget and foil read it, so a revisit shift never makes an area look worse or changes a border. Sanctuaries and trigger rooms are placed by coordinate (§10).
- **What scales:** call threshold and decay; RELAX (shorter); dry spell (shorter); sweep (longer); peak and onMapCap (longer); re-dispatch budget; lockOnCap; chaseCap; arrive delay; spotMul; hearing (to 1.3); chase speed (to 4.4 in v2.0); break time (to 1.9 s); search; patrol; trigger kinds and density; lamp odds.
- **What never scales (fixed):** the warning bands and holds; burst shapes and gaps; the lock-on cue and the **0.7 s hold** (and C37's 1.7 s); the **2.0 s lose threshold**; the G3 gate; calm sight 12 m, chase sight 15 m; touch 1.5 m; Arrive W ≥ 42 m; the 24 m chase exit; walk and sprint; ease loudness; sanctuary density. *The tiers make the Relay better, never the warnings shorter.*
- **HUD:** the always-on line becomes `ZONE nn / <height>` (the ceiling-height readout stays). TIER moves into the off-by-default Relay readout assist, and off the CAUGHT overlay (Q5c).
- **In-world tells, silent:** newly generated zones carry the new tier's devices (one more trigger kind per tier after Red's pick; the budget rises from one device per 3 zones to one per 1.5), plus harmless **non-detector** fire-alarm hardware (annunciator plates, more magnetic door-holders, zone labels on panels). No tier chime.
- **Lamp odds** are capped at every tier: stutter ≤ 20 %, failing ≤ 12 %, with the excess going to steady. A cap on T5 alone would leave T4 worse than T5 (ruled by 系统设计 on 2026-10-29 for 关卡设计's V1). T1 is unchanged and T2–T5 all change; an earlier note here said only T4 and T5, which was wrong. As built in V1 (steady / stutter / failing / dead / dim): T1 .62 / .20 / .10 / .05 / .03, T2 .58 / .20 / .12 / .06 / .04, T3 .56 / .20 / .12 / .08 / .04, T4 .54 / .20 / .12 / .10 / .04, T5 .51 / .20 / .12 / .12 / .05.
- **Sight-breaking cover (validator measure):** every cell's path distance to an edge or corner that breaks a 12 m sight line is reported per zone; target ≤ 15 m in tall and large carved rooms. If Step 0 shows open-hall catches, the visual chat adds partitions or the map adds a door. *(For V7, from V4b's staged rows on 2026-10-30: an open row of cells alongside a corner did not break the chase; a wall all along it did. So the measure has to use the sight test, not count corners.)*
- **One tier table** (`FrontRoomsTierRules`) holds every per-tier value; every field in `CopyFrom`.

**Numbers.**

| Parameter | T1 / T2 / T3 / T4 / T5 (SP) | Why |
|---|---|---|
| Tier step | 150 unique GridCoords (T5 at 600) | Zones are too small to count. |
| Trigger budget | one device per 3 / 2.5 / 2 / 1.75 / 1.5 zones | Escalation you can see. |
| breakDoorSeconds | 2.5 / 2.3 / 2.1 / 1.9 / 1.9 s | A shut door still buys time at T5. |
| chaseSpeed | 4.2 / 4.3 / 4.4 / 4.4 / 4.4 m/s | Escape holds at T5 (§8). |
| Summary row | threshold 60→45; relax 100→60 s; dry spell 240→140 s; peak 100→120; onMapCap 75→110 s; arrive delay 3.0→2.0 s; spotMul 1.0→0.8; hearing 1.0→1.3; search 15→18 s | All read by the director and hunter. |

**Sources.** PC Gamer, Kadoi (senses sharpen, capped); Thompson, *The Perfect Organism* (unlocks; deaths never count); Wikipedia, Hello Neighbor (invisible adaptation feels unfair); Wikipedia, Hitman (2016) (readable behaviour over a meter).

---

**As built (Relay v2 step V0, 2026-10-29 19:03, inert):** every per-tier number lives in one table, `FrontRoomsTierV2` in `FrontRoomsLevelProfile` (6d2c6d03; `DirectorRules()` builds the director's rules from it, and a test checks they equal the policy defaults). 系统设计 checked it against this section and §4, §6 (sweep), §8 (full search) and §11 (patrol): every value given here matches. Where this document gives only the end points, 关卡设计's steps are now the reference: threshold 60 / 56 / 52 / 48 / 45, dry spell 240 / 210 / 180 / 160 / 140 s, attention decay 3 / 2.75 / 2.5 / 2.25 / 2.

**As built (Relay v2 step V1, 2026-10-29 20:11, on today's Relay):** the tier is 1 + the unique (floor, cell) pairs stood in ÷ 150, not counting start rooms, stairwells, X and the station; cap 5, it never falls, and the 120 s stall rise is deleted (C04 a + b). A chunk keeps its first tier through revisit shifts. On seed 2554 a quiet bot reached T2 at 150 cells (165 s), and a 75 s run stays T1; nothing replaces the stall rise until V3's dry-spell sweep.

## 13. Implementation map by owner

Steps are ordered so the game always has a working Relay between landings. A scripting define `FRONTROOMS_RELAY_V2` keeps today's timed release and leashes compiled and default until step 4 is green; the sound chat gates its removals on a hunter property `UsesArrive`, so either chat can land first.

| # | Owner | Change | Days (SP) |
|---|---|---|---|
| 0 | 关卡设计 | **Step 0 baseline, no gameplay change** (after Red's yes on Q8, and Q2 asked first). Seeded route RNG. Bot modes: quiet, noisy, evader (reaction 0.3 / 0.6 s), staller, follower, shift-holder, door-spammer, relax-sprinter, build-edge runner, closed-zone (shuts its zone's doors, then sprints), sanctuary-camper (v2.1). Each at T1 and T5. Report (§14). Profile the path field on desktop and WebGL | 1.5 |
| 1 | 关卡设计 | **Landed measurement slice:** path field F (octile, own storage, rebuilt on cell or edge change), W, one-off source and Relay-rooted fields, `PathDistanceToPlayer`, `PathOpeningCost`, `WarningDistance`, `WarnStage`/`WarnStageChanged`, and `PlayerSeesRelay` (10 Hz). Event/log consumers and runtime warning use remain later slices. | 2 |
| 2 | 关卡设计 (+ 声音设计 ping) | Behind the define: `FrontRoomsRelayDirector` (phases incl. PENDING, Attention with `Disturb(kind, point, source)`, Pressure, budgets and caps, RELAX, first-run grace, queued trigger, `Called`/`Restore`, the dry clock and the sweep if Q2 = yes); `HunterState` Away 7, Arrive 8, Withdraw 9; `Arm`/`Dispatch`/`Sweep`/`SendAway`; Armed/OnMap/Released alias; Arrive hard and soft rules, PENDING fallback, step-in re-check, `Arrived` at step-in; handoff; OPEN/BREAK/WALL door licences, `Follow` keeps `throughDoors`, `TickBreak` resumes its origin; Withdraw exits, fallback, timeout; both leashes deleted. Tier columns in `FrontRoomsTierRules`; legacy fields kept `[HideInInspector]`; scene re-serialized (check Codex first); glass into tuning. Autopilot: a debug Summon 20 s after Armed; PASS = reached OnMap at least once | 4 |
| 3 | 关卡设计 | Hearing: sense links, error, side-correct estimate, margin, re-target limit, repeats, BreakDoor queue, half-range Withdraw hearing, walking loudness T3+; `DebugPlace(feet, facing)` resets. Sight: `LookYaw`, cones, touch (Open passage + capsule), meter with freeze and drain, per-lock-on G3 gate and its look fallback, fixed hold, ramp, lose meter, 24 m exit, chase-cap backstop, cautious look and full search, catch rules. Nav door-rule rewrite; interaction tests updated (release → call-driven Arrive; tier checks) | 3.5 |
| 4 | 关卡设计 | Flip the define after Step-0 bots, nav, map 100/100 and fixture parity pass. Remove v1 paths in a later clean-up | 0.5 |
| 5 | 关卡设计 | `FrontRooms3DGame`: stamina (landed winded rule kept; `stepTime` reset; 0.5 m step test); ease/barge/slam from input velocity with `Disturb` sources; swing lock; CalmHint, RESTORE line, pause card; tier by unique GridCoords; stall rule deleted; HUD line and CAUGHT overlay without TIER; `TierChanged` (exists) unchanged. Check the captions session's diff first | 1.5 |
| 6 | 关卡设计 (+ 声音设计, camera rig) | Doors and windows: `Passage.Ajar` with its own branch in `Follow` and Search; Relay OPEN and push; `UseResult.Broken` and the broken prompt kind (§10, no rehang); the 0.3 s fast swing (ping 声音设计 for its Foley; `FrontRoomsShotTimings`, `FrontRoomsDoorSound`, `DOOR_FOLEY_SEGMENTS` are dependencies); the sash-latch collider and pry with banked progress and tap mode; Relay window frame step; interaction tests incl. "4 s on the latch never raises GlassBroken" and "player behind a shut door, Relay at 1.0 m: no TargetAcquired" | 4.5 |
| 7 | 关卡设计 (logic) + 游戏视觉 (look) | Lamps on the landed layer: room set, Relay exclusion, live-lamp count in `lightRadius`, widening, burst scheduler with explicit envelope, `SetLampMode(Steady)` suspension, `WarnBurst`, `LampOverrideStarted`; per-room-set and per-fixture limiters; mode 1 and 2 rewrite; stored first-generation tier per chunk and zone; T5 odds cap; 60 Hz test | 2.5 + look |
| 8 | 关卡设计 | Level content v2.0: validator rules first (articulation point, keys, alarm door, plain windows per border and zone, ≥ 2 entries per zone ≥ 10 cells apart, cover measure); foiled windows in the budget; Red's first trigger room (Q6) with `RoomTriggered` → director; auto entries | 2.5 |
| 9 | 声音设计 | **Audio clean-up and new cues** (below). Verify with `fmod_check contract` and a traced autopilot run | 4 |
| 10 | 游戏视觉 | Warn burst look (default, REDUCE FLASHING); props: the evacuation-plan footer at the start door (map side), foil on glass perimeter and sash contact, sash latch, ceiling detector with red-banded base and ALARM ZONE card, push-bar alarm door, electrical-room sign, glass-floor decal, non-detector tier hardware, dead-circuit kit (v2.1) | 3 |
| 11 | wallpaper chat | Ink Dip and Sag meet the stage-0 invariant (own envelope ≥ 1.5 s or ≤ 1 lamp of the room set); burst gate re-checked on the explicit Warn envelope; wake reprint out of v2; `20_level_design_phosphor.md` Warn table matched to §9.2 (2–3 dips at 0.55–0.70, not 2–4 at 0.3–0.65); note that the Relay now OPENs doors (its "the Relay never shuts doors" line still holds) | 1 |
| 12 | narrative chat | One stage-1 reading; withdraw wording; EAR GROUND and ALARM ROUTE out; chase wave centred on the player; checked the 待核 items (done 2026-10-03; see §2.3); update `30_narrative.md` | 0.5 |
| 13 | 关卡设计 + 声音设计 | Settings and assists: Warn sag under REDUCE FLASHING; LAMPS STILL; cue volume slider; caption classes; Visual sound cues (if Q3e); lock-on rumble or vignette | 1.5 |
| 14 | 关卡设计 | v2.1 after Red's answers: sanctuaries (module type, never-enter cells, watch, dry-clock pause, shift-stable placement); remaining trigger kinds by tier with the rising budget; chase 4.6 at T4–T5 only if G5 at T5 still passes | 3 |
| 15 | 关卡设计 | Docs: this file into `Documentation/RELAY_PURSUIT_REDESIGN.md`; `20_level_design.md` (player-rooted octile field, no omen or herald, one 20-cell handoff, zone-local validator, windows no longer forced calls); Figma section 2441:3804 to v2 | 0.5 |
| 16 | 关卡设计 + Red | Acceptance (§14) | 2.5 |
| — | Red | Answer §16 (Q2 and Q8 before step 0) and approve v2 | 0.5 |

Total ≈ 35 working days across chats; the map chat's share ≈ 26 (v1 said 9–11; the door extensions, the director and the tests were under-counted).

**Audio clean-up list for 声音设计** (all gated on `UsesArrive` in the original plan; since C10 and C30, items 1–5 land with the W2 pass on v1, and item 6 is W2 itself; **landed 2026-10-22 15:23**: SoundDirector e39d3dd0, RelaySound d5b9b3ab):
1. Remove the 2D Hunt, Search, Lost and Chase `RelayStinger`s (`OnRelayState`, SoundDirector.cs:541-548).
2. Remove the `RelayClicks` one-shot on release (:549-553); no replacement.
3. The always-on presence drone (RelaySound.cs:59, :114) becomes the stage-2 coil hum.
4. Remove the straight-line 2D heartbeat (SoundDirector.cs:421-422); heartbeat from exertion and Chase only.
5. Remove the tension state weights and the post-release floor (:378-396); tension by stage.
6. Relay footsteps: stage-gated, path-driven (F, `PathOpeningCost`), 24 m, gain floor.
7. Replace every `Vector3.Distance` proximity with the hunter's path properties.
8. Drop door blows heard past F 45 m.
9. Bank change: flatten distance attenuation on RelayFootstep and RelayPresence; add `PathGain`.
10. Fix the misleading comment at RelaySound.cs:88-89.
11. New: ballast groan on HumBed (from `WarnBurst` only), lock-on cue (full and short), scuff-and-turn, CALLED tick (+ buzz ×3), RESTORE hum return, device sounds (door horn chirp, detector chirp, foil bell tap), fast-swing door Foley, Relay OPEN latch and push, captions posted to `FrontRoomsCaptions`.

**Hooks handed to 声音设计.** New on the hunter: `WarnStage`, `WarnStageChanged(int)`, `PathDistanceToPlayer`, `PathOpeningCost`, `Spotting`, `LockingOn`, `TargetAcquired(Vector3)`, `GaveUp(Vector3)`, `Withdrew(Vector3)`, `RelayDoorOpened(Vector3)`, `OnMap`, `Armed`, `UsesArrive`, `PlayerSeesRelay`. Changed: `Arrived(pos, tag)` now fires at step-in. From the map: `WarnBurst(Vector3, int)`, `LampOverrideStarted(GridCoord, Vector3, LampFx)` (new); `LampDipped`, `FixtureChanged` (exist). From the director: `Called(cause, explicit, pos)`, `Restore()`. From the game: `TierChanged(int)` (exists).

---

## 14. Acceptance tests

**Step 0 report** (per bot mode, T1 and T5; run before any change and after each step): warning-stage-0 share and Away share; time to first call; calls per minute by cause; PENDING seconds and dropped calls; queued triggers; encounter length and how it ended (search, peak, cap, lock-on cap, sanctuary, unbuilt, timeout); stage-1 share of on-map time; stage before every lock-on and every gate hold; chases per encounter; heard re-targets per encounter; chase-cap fires; catches; Withdraw time to Away; field CPU per rebuild.

The editor-only harness lives in `Assets/Scripts/FrontRooms3DGame.Baseline.cs`; it does not alter the legacy hunter when no bot arguments are present. One case can be run from the project root with `Tools/relay_baseline_run.sh 2554 quiet 1 4`. The serial matrix is `Tools/relay_baseline_matrix.sh` (54 cases: seeds `2554 20388 7`, current nine modes, T1/T5); set `SEEDS`, `MODES`, or `TIERS` for a smoke subset. Reports are written to `Verification/relay-baseline/` and should be copied into an evidence folder before starting Step 1.

**Step 0 evidence (2026-10-04):** the independent clean-clone matrix produced **52 PASS / 2 FAIL**; the two seed-7 `edgerunner` cases were rerun after the bot was made to clear one full door cell before selecting a lateral edge route, bringing the reconciled result to **54 PASS / 0 FAIL**. All 54 JSON reports are retained in `Verification/relay-baseline/`. **Audit (2026-10-07):** PASS did not check mode fidelity, sprint noise skipped the counters, and door-break resumes were counted as hunts. The trusted numbers and the 15 harness fixes needed before these bots can grade v2 are in `Verification/relay-baseline/summary.md` and §2.6. **Harness fixed (2026-10-08, 关卡设计调研, in main):**
- Every report carries provenance: git SHA, dirty flag, and the hunter and harness hashes.
- Logs are kept, with a repeat check.
- Unknown-cause hunts fail the run.
- There is a hunt log and a call log, and chases are linked to calls.
- Every mode is checked for doing its job (glass broken, zone door shut, one door at ≥ 30 toggles per minute, edge reached, evaded, tier locked).
- The §9.1 sampler sits beside the hunter's own WarnStage.
- Shares are reported censored, and stage-1 entries per 10 min are counted.
- A new evaderv2 mode runs G5 conditions (0.6 s reaction, 2 s bar, 4.4 m/s cap).
- W comes from the game's own path field.

The tier-lock and no-capture guards in Game.cs belong to 关卡设计. The smoke run (8 runs) ran on 10-22 and passed 8 of 8 (`Verification/relay-baseline/step1-20261022-0935-smoke`; C05 = B). The full matrix will not run (Red, 10-22, in the 关卡设计调研 chat: "不跑直接合"), and Step 0 (10-08) stays the v1 reference. v2's gates are absolute thresholds, so they need no v1 rerun.

| Test (SP) | Pass |
|---|---|
| G1 | warning-stage-0 share ≥ 60 % at T1, ≥ 35 % at T5 (noisy bot) |
| G2 | every call logged with a cause; queued and dropped calls logged |
| G3 | 100 % of lock-ons and re-acquisitions after ≥ 3 s continuous stage ≥ 1 and ≥ 1 s continuous stage 2; `StateChanged(Chase)` never before the cue's end |
| Stage-1 share | ≤ 40 % of on-map time for the walk-away bot |
| G5 | evader bot (0.6 s reaction, 2 s bar) escapes ≥ 50 % of chases at T1, ≥ 35 % at T5, corners and eased doors only; "shut the door and walk away" ends an investigation |
| G6 | every encounter ends in Away; Withdraw → Away ≤ 25 s; RESTORE exactly when felt and truly Away |
| G7 invariants | no stage while not OnMap; no Warn override or `WarnBurst` at stage 0; no burst lamp within 2 cells of the Relay; stage-2 gap ≤ 1.2 s; no 2D stinger calls; no wake reprint at stage 0; no TargetAcquired through a shut door (touch test); wallpaper cue: every cell at state 0 or retracting at stage 0 with no chase, and no cell starts a turn within 2 cells of the Relay outside Chase (§9.6) |
| G8 | quiet bot: ≥ 1 stage-1 encounter per 10 min at T1, ≥ 2 at T5 (with the sweep) |
| Closed-zone bot | no call PENDING > 10 s; no Withdraw soft-lock |
| Regression | nav test 60 trials with the door rule rewritten, incl. breaks from both sides; map 100/100 incl. foil and plain windows identical across rebuild and shift; fixture parity; interaction tests (pry latch, touch through doors, Ajar, OPEN); autopilot PASS = OnMap reached |
| **Photosafety** | 60 Hz `LampLevel` sampling in `FrontRoomsFixtureTickTests` for every mode, Warn, REDUCE FLASHING, every tier, both stages, per lamp and room mean: fail on > 3 flashes in any 1 s or an episode > 5 s. A frame-luminance probe on a worst-case **T5** autopilot capture (stuttering room, stage-2 bursts, the lock-on, the chase wave, the ink gasp), desktop and WebGL. **Harding FPA or PEAT** on that capture before any WebGL or public build, recorded in Documentation |
| **Tier 5** | Step 0 and acceptance runs at T5 for every bot; open-hall catches reported against the cover measure (§12) |
| Playtest, 10 players | ≥ 8 name the cause; ≥ 7 read a burst as "it is near" unprompted; ≥ 8 recognise the lock-on cue on its second play, none call it a jump scare; an A/B listening test: each cue in the cue sheet identified by ≥ 8/10, and the CALLED tick never confused with lock-on or RESTORE |

---

## 15. What changed from v1, and why

### 15.1 v1 critic items

| Item | Resolution |
|---|---|
| D1 · A11 HUD readout said unbuilt; TIER on HUD | A11 rewritten as landed (assist, off by default). TIER moves to the assist and off the CAUGHT overlay; height readout stays (Q5c). |
| D2 · A7 missed the unbuilt-cell leash; 45 s clock from release | Both leashes deleted; A7b added; an unbuilt cell means Away (half RELAX). |
| D3 · A6: `Follow` breaks doors in any state; replans through doors; `TickBreak` → Hunt | OPEN / BREAK / WALL licences; replans keep `throughDoors`; `TickBreak` resumes its origin; asserted in the nav test. |
| D4 · A1 timing not reproducible | Timed release deleted; Armed at door shut + 60 s RELAX; A1 restated; legacy field kept hidden. |
| D5 · A2 Arrive through shut doors; behind-less fallback | Fallback removed; W ≥ 42 m with doors at +9; shut doors passable for routing via OPEN. |
| D6 · A9/A10 tier formula, stall rise, worse lamps on backtrack | Unique GridCoords / 150; stall rise deleted; stored first-generation tier per chunk and zone. |
| D7 · A12 hint timing, untiered speeds, walking untaught | Corrected; chase capped 4.4 m/s; placard, CalmHint at Armed, RESTORE line, pause card. |
| D8 · LoseTrack's live door feed | Deleted; perceived doors only; no intuition window. |
| D9 · field root and omen/herald rows in the LD chapter | Player-rooted octile field; LD chapter to be updated (§13 step 15). |
| D10 · ambient lamps already break ≤ 3/s; Reduce Flashing said built | REDUCE FLASHING exists since `aba5f77`; modes 1–2 rewritten for defaults; limiters; Harding/PEAT in acceptance. |
| D11 · lamp override written as if built | **Now true: it landed in `ef061ae`.** v2 builds on it unchanged (base × MIN); stutter suppression via `SetLampMode(Steady)`; explicit Warn envelope from the caller. |
| D12 · spot time with no tier term; ±70° frame | T(d) × spotMul; cone ±60° round `LookYaw`, head ±70° of body; sight range fixed. |
| D13 · Released vs Arrive; sound announces arrivals | OnMap/Armed split; Arrive backstage; removal list gated on `UsesArrive`. |
| D14 · narrative withdraw rule, EAR, ALARM ROUTE, stage-1 reason | One rule each; EAR and ALARM ROUTE out; narrative chapter to be updated. |
| D15 · hearing serialized in the scene; glass a const | Scene re-serialized; glass into tuning; legacy fields kept for compilation. |
| E1 · a quiet player never meets it | Sweep along the player's heading (v2.0 if Q2 = yes), walking heard on-map from T3, G8 floor. Open until Q2. |
| E2 · triggers and windows can be mandatory | Validator rules; quiet pry on its own latch target; plain windows per border and per zone. |
| E3 · it can arrive next to you | W ≥ 42 m, step-in re-check, per-lock-on gate incl. stage 2. |
| E4 · stage 1 a radar; stage 2 silent when still | Two fixed gaps, hysteresis; cautious looks; coil hum; stage-1 share target. |
| E5 · no-lamp rooms | Live-lamp count in 16 m, widening, audio-only groan; T5 odds cap. |
| E6 · Attention exploits | Landed winded rule; `stepTime` reset; source flags; RELAX gains 0; reset points defined. |
| E7 · no encounter cap | Pressure, onMapCap (+15 s hard end), budget, lockOnCap (≥ 5 s chases), chaseCap. |
| E8 · Withdraw/Away edge cases | Exit rules, OPEN on exit, terminal fallback, 20 s timeout, occluded-only Away, local RESTORE. |
| E9 · escape unproven at T5 | Fixed 0.7 s hold and 2.0 s lose threshold; chase 4.4; cone ±110°; worked estimate with reaction delay; G5 at T5 without sanctuaries. |
| E10 · stalling and the tier counter | Unique cells; stall rule deleted; sweep answers stalling. |
| E11 · audio vs AI distance models | One field; FMOD attenuation flattened; `PathGain`. |
| E12 · keys and door verbs vs Attention | Ease/barge/slam; unlock = ease; shut door = barrier. |
| Judges · nav 60/60 would fail | Touch off at sightRange 0; k = 0 at radius 1000; `DebugPlace` resets; door rule rewritten. |
| Judges · autopilot PASS; reveal clicks | Armed predicate; debug Summon; PASS = OnMap reached; clicks removed with states. |
| Judges · tier-dependent borders break 100/100 | Foil from the tall zone's stored tier only; validator. |
| Judges · peak slowdown reads scripted | Speed never changes; FADE uses Withdraw sight; chase-cap backstop logged. |
| Judges · threshold − 1 clamp; cancelled calls | RELAX gains 0; PENDING with a 10 s fallback and threshold − 20 on drop. |
| Judges · stale field; shared scratch; coupled ambient lamps | Own storage, edge-change rebuild; no neighbour coupling. |

### 15.2 v2 review round (blockers and majors)

| Finding | Resolution |
|---|---|
| **Blocker** · sealed zones make calls pend forever | Shut doors passable for Arrive routing via OPEN; ≥ 2 entries per zone; PENDING phase with 10 s fallback, then drop at threshold − 20; device calls queued. |
| **Blocker** · step order: no Relay between landings; step 2 needs steps 4–5 | Reordered (field → director/states behind a define → senses → flip); `UsesArrive` gate; autopilot debug Summon. |
| **Blocker** · lamp layer and winded rule already landed, conflicting | Rebased on `ef061ae`: MIN kept, Steady mode for stutters, explicit envelope; landed winded rule adopted, fresh-press dropped; escape maths redone. |
| **Blocker** · pry and smash share hold E | Separate targets: sash latch (pry, 4 s, banked) and pane (smash, 1 s). Test. |
| Withdraw soft-lock; Hunt cut off by a door | Exit 5, 20 s timeout, 25 s invariant; WALL door → listen 2 s → give up. |
| T5 hopelessness | Hold fixed 0.7 s; lose fixed 2.0 s; chase 4.4 in v2.0; reaction-delay bots; cover measure. |
| G3 gate cumulative, not per chase; partition stare | Continuous, per lock-on; stage 2 required; held > 1.5 s → cautious look. |
| Cue timbres collide; tier chime vs lock-on | Cue sheet: lock-on the only chime; CALLED non-tonal; RESTORE hum only; no give-up cue; no tier sound. |
| FADE not a ceiling; farming FADE | FADE uses Withdraw sight; hard end at cap + 15 s; lockOnCap counts ≥ 5 s chases; cautious look after a FADE loss. |
| Touch through doors | Open passage + capsule cast; test. |
| Sanctuary catch, lock-on, vanish, dead-circuit lamps | No catch or fill inside; watch in "almost" pose; always give-up + Withdraw; audio-only stage 1 inside. |
| Revisit shift moves sanctuaries; two-zone foil tier | Placed by coordinate, shift-stable; foil from the tall zone's tier. |
| Forced call via foiled border | ≥ 1 plain window per tall border. |
| Harmless detector props | Removed; ALARM ZONE signature on trigger rooms; non-detector tier hardware. |
| Quiet player bored; sweep deferred | Sweep in v2.0 if Q2 = yes, along the heading; walk heard on-map from T3; G8. |
| "Away on next unseen frame" | Geometry occlusion only, plus W ≥ 21 m or a door/corner; one `PlayerSeesRelay` test. |
| Held Shift dead mid-chase | No fresh press; held Shift resumes after the winded state. |
| F diagonal overestimate skips stage 2; chase exit while seen | Octile field; W; stage 2 at 18/24 m; gate needs stage 2; exit requires "unseen". |
| Handoff ran Away hooks | Direct OnMap → Arrive; explicit Away reasons. |
| Burst cadence vs ≥ 2.5 s steady; merged dips | Gap measured after the burst; 0.55 s spacing > dip length; episode defined; mode 1 on 0.5 s slots; room-set limiter. |
| Truth invariant broken by ink and fixture hums | Groan on HumBed from `WarnBurst` only; `LampOverrideStarted` with kind; ink envelope rule. |
| On-map hearing too short to track sound | Sprint 27 m, slam 27, barge 18. |
| Triggers dropped or delayed silently | Queued slot; CALLED tick when it goes out; no RELAX floor for devices. |
| Foil vs plain-count purity | Rank the tall zone's windows by hash; stored zone tier. |
| Director/hunter interface undefined; nav margin bug | `Arm`/`Dispatch`/`Sweep`/`SendAway`; placement in the hunter; named in-between beats; `DebugPlace` resets. |
| Door extension cost | Ease keeps 0.55 s; only a fast swing added; `Passage.Ajar`; dependencies listed; 4.5 days. |
| Lamps at the Relay's own cell; chase wave origin | Exclusion within 2 cells / its room; chase wave player-centred. |
| Stage-2 first steps inaudible | Gain floor 0.55 and a low-pass; dB acceptance check. |
| Cue overlaps the chase start | Hold = cue + 0.1 s; invariant. |
| Lamps mean three things | Lamps mean only "near"; RESTORE audio-only; no steady snap at lock-on. |
| "Almost" reads as de-escalation | Positional scuff-and-turn, captioned. |
| Withdraw deaf | Half-range hearing, one cautious look. |
| Wake reprint off-ladder | Out of v2; stage-0 invariant. |
| Deferred device call untraceable | No floor; queued calls play the CALLED tick. |
| v2.0 relied on v2.1 | G5 at T5 without sanctuaries; E1 open until Q2. |
| Q2 wording | Reworded (§16). |
| Captions lack a lock-on class; "relay" | Classes per cue sheet; no "relay" in player text. |

**Minors applied:** relax-sprinter (RELAX gains 0); triggers during Chase (noise only); slammed door ends a chase (licensed doors at 0, "unseen"); window chase trap (0.6 s frame step); pull step read as slam (input velocity); limiter desync and dark-hall lamps (room-set limiter, 16 m count); legacy compile (hidden fields); rig snap and shot cancel; `PlayerSeesRelay` defined once; FMOD attenuation; estimate in a wall (snap) and side-picking field; autopilot PASS; sweep scope and existing hooks; FADE termination and "almost" Pressure; worked example labelled; calm metric = stage 0; Ajar and re-shut readability, freeze taught; sanctuaries taught; question bundling (lettered items); thin-wall silence (W); foil facts 待核; stale lines → symbols; free sprinting on the map (half RELAX after an unbuilt Away). **Applied differently:** the audio-only stage-1 fallback is the brown-out groan on the room-tone bed, not a fixture tick (a tick is lost among ambient ticks).

---

## 16. Open questions for Red

**Answered by Red, 2026-10-04:** Q2 = **yes** (the quiet-player sweep is in v2.0); Q8 = **yes** (run the Step 0 baseline first; 关卡设计 has the brief). **Q9 answered 2026-10-14:** broken doors stay broken.

**All answered on 2026-10-21.** Red approved v2 and took every recommendation below ("系统设计这边也全部按推荐（包括更正）"): Q1, keep 100 s; Q3 a to e, all, with e (the edge marker) an assist that is off by default; Q4, yes; Q5 a, b and c, all three; Q6, the alarm push-bar door; Q7 a and b, yes, and c, yes, in v2.1. Their ids in `system_design/systems.json` are C01, C06/C07, C03, C04, C16, C12, C13 and C17.

Lettered items are separate yes/no decisions.

1. **Relax.** After each withdraw you get 100 s of guaranteed calm at tier 1 (60 s at tier 5): noise cannot call it. Glass and alarm devices still do, at once, because you chose to trip them. Keep 100 s? (yes, or a number from 60 to 120)
2. **Quiet player** — **answered yes (2026-10-04).** After 240 s with no call at tier 1 (140 s at tier 5), the panel sends it to patrol a zone next to yours, in the direction you are heading, close enough that your lamps flicker but planned to stay out of footstep range. It is aimed at your area, never at your exact spot. (yes/no; if no, quiet players meet it only through devices, which get denser with the tier, and goal G8 is dropped)
3. **Cues outside the three stages** (each tells cause or stand-down, not position):
   a. the tripped device's own local sound;
   b. a dry ceiling latch tick when your noise calls it (with a buzz the first 3 times);
   c. the room hum returning when it has truly left, only if you felt stage 1;
   d. a faint coil hum with the steps at stage 2, so a still Relay stays audible;
   e. an off-by-default assist: a small edge marker pointing at heard steps and device trips.
4. **Panel meter.** Keep it (sprinting, barging and slamming add up; walking and easing doors are almost free), alongside glass and devices? (yes; no means only devices call it)
5. **Tiers.**
   a. Count unique cells explored, one tier per 150?
   b. Delete the 120 s stall rise?
   c. Move TIER off the always-on HUD and the CAUGHT screen into the off-by-default readout (ZONE and ceiling height stay)?
6. **First trigger room** beside windows: 1 alarm push-bar door, 2 detector room, 3 electrical room, 4 glass floor? The others unlock one per tier.
7. **New verbs.**
   a. A quiet window pry (hold E on the sash latch, 4 s) on plain windows?
   b. Foil-taped windows that always alarm?
   c. Dead-circuit sanctuary rooms it will not enter (v2.1)?
8. **Baseline first** — **answered yes (2026-10-04):** the map chat adds the seeded bots and runs Step 0 (no gameplay change) before any of this lands.
9. **Rehang broken doors** — **answered (2026-10-14): keep them broken** ("门一直坏着"). A door the Relay breaks stays broken for the rest of the run; the v2 rehang is dropped.

---

## 17. Sources

All marked [verified] were fetched by the research pass; [unverified] were seen only as search snippets or abstracts.

| Source | URL | Status |
|---|---|---|
| Booth, *The AI Systems of Left 4 Dead*, AIIDE 2009 (text mirror) | https://www.readkong.com/page/the-ai-systems-of-left-4-dead-michael-booth-valve-9664541 | verified |
| Shacknews, *How Evolve learned from Left 4 Dead's AI director* | https://shacknews.com/article/82787/how-evolve-assures-action-peaks-and-valleys | verified |
| Thompson, *The Perfect Organism: The AI of Alien: Isolation*, Game Developer 2017 | https://www.gamedeveloper.com/design/the-perfect-organism-the-ai-of-alien-isolation | verified |
| Thompson, *Revisiting the AI of Alien: Isolation*, Game Developer 2020 | https://www.gamedeveloper.com/design/revisiting-the-ai-of-alien-isolation | verified |
| MCV/Develop, *A tiger in the office* | https://www.mcvuk.com/a-tiger-in-the-office-how-alien-isolations-xenomorph-took-shape/ | verified |
| MCV/Develop, *18 things we learned about Alien: Isolation* | https://www.mcvuk.com/development-news/18-things-we-learned-about-alien-isolation-last-night/ | verified |
| PC Gamer, Kadoi on Mr. X's AI and footsteps | https://www.pcgamer.com/resident-evil-2s-director-talks-mr-xs-ai-scary-footsteps-and-the-dmx-mod/ | verified (the /uk/ mirror's "footsteps never faked" line is snippet-only: unverified) |
| GamingBolt, *Seven Years Later, Mr. X Is Still Resident Evil's Scariest Stalker* | https://gamingbolt.com/seven-years-later-mr-x-is-still-resident-evils-scariest-stalker | verified |
| Vandal, *RE2 Remake: how to escape Mr. X* | https://vandal.elespanol.com/en/resident-evil-2-remake/resident-evil-2-remake-how-to-escape-mr-x-and-stop-him-chasing-you.html | verified |
| Frictional wiki, HPL2 Amnesia script functions | https://wiki.frictionalgames.com/index.php/hpl2:amnesia:script_functions | verified |
| GamingBolt, *Amnesia: The Bunker interview* | https://gamingbolt.com/amnesia-the-bunker-interview-semi-open-world-structure-stalker-and-more | verified (the tiered-noise detail is from an unfetched secondary source: unverified) |
| GameCritics, *Amnesia: Rebirth review* | https://gamecritics.com/sparky-clarkson/amnesia-rebirth-review/ | verified |
| GamingBolt, Outlast detailed (Morin) | https://gamingbolt.com/upcoming-first-person-survival-horror-outlast-finally-gets-detailed | verified |
| Dark Deception wiki, *Murder Monkeys* | https://darkdeception.fandom.com/wiki/Murder_Monkeys | verified |
| Wikipedia, *Hello Neighbor* | https://en.wikipedia.org/wiki/Hello_Neighbor | verified |
| Automaton, *The Exit 8* development | https://automaton-media.com/en/news/20240214-27192 | verified |
| W3C, *Understanding WCAG 2.1 SC 2.3.1* | https://www.w3.org/WAI/WCAG21/Understanding/three-flashes-or-below-threshold.html | verified |
| Microsoft, Xbox Accessibility Guideline 118 | https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/118 | verified |
| Game Accessibility Guidelines, *Avoid flickering images…* | https://gameaccessibilityguidelines.com/avoid-flickering-images-and-repetitive-patterns/ | verified |
| Cambridge Research Systems, HardingFPA | https://www.hardingfpa.com/ | verified |
| games.gg, Phasmophobia ghost behaviours | https://games.gg/phasmophobia/guides/phasmophobia-ghost-behaviors-secret-abilities-guide/ | verified (Fandom details: unverified) |
| Steam, Phasmophobia hunt warning signs thread | https://steamcommunity.com/app/739630/discussions/0/2956040588014783432 | verified |
| DBD Wiki, *Terror Radius* | https://deadbydaylight.wiki.gg/wiki/Terror_Radius | verified |
| DBD Wiki, *Chase* | https://deadbydaylight.wiki.gg/wiki/Chase | verified |
| GosuGamers, *Silent Hill's creepy radio static* | https://www.gosugamers.net/entertainment/news/77521-halloween-gaming-an-ode-to-silent-hill-s-unsung-hero-creepy-radio-static | verified |
| Leonard, *Postmortem: Thief: The Dark Project* (1999) | https://www.gamedeveloper.com/design/postmortem-i-thief-the-dark-project-i- | verified |
| Leonard, *Building an AI Sensory System* (2003) | https://www.gamedeveloper.com/programming/building-an-ai-sensory-system-examining-the-design-of-i-thief-the-dark-project-i- | verified |
| Wikipedia, *Dark Engine* | https://en.wikipedia.org/wiki/Dark_Engine | verified |
| Sharp, *Deus Ex: Invisible War Dev Diary #2: Sound Propagation* (2004) | http://www.gamebanshee.com/ka3h4 | verified |
| Walsh, *Modeling Perception and Awareness in Splinter Cell Blacklist*, Game AI Pro 2 ch. 28 | http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter28_Modeling_Perception_and_Awareness_in_Tom_Clancy's_Splinter_Cell_Blacklist.pdf | verified |
| Welsh, *Looking for Trouble*, Game AI Pro 2 ch. 27 | http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter27_Looking_for_Trouble_Making_NPCs_Search_Realistically.pdf | verified |
| Couvidou, *Flooding the Influence Map for Chase in Dishonored 2*, Game AI Pro Online 2021 ch. 6 | http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter06_Flooding_the_Influence_Map_for_Chase_in_Dishonored_2.pdf | verified |
| Thompson, *Endure and Survive: the AI of The Last of Us* | https://www.gamedeveloper.com/design/endure-and-survive-the-ai-of-the-last-of-us | verified |
| Push Square, TLOU2 listen mode | https://www.pushsquare.com/guides/the-last-of-us-2-can-listen-mode-be-disabled | verified |
| CritPoints, *Stealth Game Spotting Deconstruction* | https://critpoints.net/2015/03/30/stealth-game-spotting-deconstruction/ | verified |
| Metal Gear Informer, MGSV Reflex Mode | https://www.metalgearinformer.com/metal-gear-solid-v-will-reward-you-for-not-using-reflex-mode/ | verified |
| Wikipedia, *Hitman (2016 video game)* | https://en.wikipedia.org/wiki/Hitman_(2016_video_game) | verified |
| Thompson, *The AI of Hitman (2016)* | https://www.gamedeveloper.com/design/the-ai-of-hitman-2016- | verified (consulted, not leaned on) |
| Switchblade Gaming, Lethal Company monster sounds | https://www.switchbladegaming.com/co-op-games/lethal-company-monster-sounds/ | verified, low authority (consulted, not leaned on) |
| Isla, *Third Eye Crime: Building a Stealth Game Around Occupancy Maps*, AIIDE 2013 | https://ojs.aaai.org/index.php/AIIDE/article/view/12663 | abstract only: unverified body (consulted, not leaned on) |

Fire-alarm facts used in the fiction were checked by the narrative chat on 2026-10-03 (`research/relay_pursuit/30_narrative.md` §7, each with a URL). §2.3 lists which hold for 1990 and which stay unverified (pre-alarm on 1990 US panels, the exact ALARM WILL SOUND and WALK, DO NOT RUN wordings, silver foil). The door-holder 'thunk' is a Foley choice, not a historical sound.

Project sources: `relay_v2_brief.md` §A–§H and `wf1.json` (workflow wf_4f02221c-e1c); `Documentation/AUDIO_CONTRACT.md`; `Documentation/DISPLAY_SETTINGS.md`; git `aba5f77` (12:26) and `ef061ae` (12:56), 2026-10-03; `research/relay_pursuit/20_level_design.md` and `30_narrative.md` (out of date, see header); `research/wallpaper_motion/20_level_design_phosphor.md`.
