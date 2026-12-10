# Help for a lost player: options (交互设计, 2026-11-12)

Status: **v2 after the 12-06 playtest (§10): Red 12-09, chat 墙纸箭头引导机制, "全部按推荐": A is built after all (the wall leans at lost stage 1 and 2), the watch counts lost metres with credit (90/180/600 m), C and the phone map get fixed.** Before that: **Red picked C + D (11-12 21:26:16 PST, this chat: "C+D").** A and B are not built. The shared lost watch is LANDED (`Assets/Scripts/Input/FrontRoomsLostWatch.cs` 5bfebaec, 21:33, inert: it judges and logs). C and D are build contracts for their owners in §8 and §9. Red's page in Chinese: `30_for_red_zh.md`. Sources: `SOURCES.md` (W1-W8). Picture: `images/a_wallpaper_lean_states.jpg`.

## 0. Red's words

- 11-12 18:52:32 PST, 交互设计's chat (account B, plain user turn): "目前我需要你给我解释一下，当前的箭头指引系统会在什么情况下出现？它如何判定玩家迷路？比如说如果玩家走的距离离出口（地下门的位置，以及接待室的位置等）过远，是否随着玩家向前或者向左任意方向探索，地图生成器会基于玩家已经离开原本的出口太远生成一个新的出口（如果玩家没有拾取钥匙，则在远处生成一个新的接待室带有钥匙？）"
- B answered at 19:11 that nothing judges "lost" today and that no EXIT, station or key ever moves, and offered options. Red, 11-12 20:23:25 PST, this chat (the reply button): "出方案".

## 1. What exists (B's code reading of 11-12 19:06; line numbers from then)

- **The wallpaper arrows** turn only for the Relay. Stage 1 or 2 of its warning (path distance within about 30 m) turns the chevrons in the player's room set in three 30-degree clicks (FrontRoomsWayCueDriver 430-465, FrontRoomsCueTiming 5-9). A chase sends a wave over every routed cell and steps the rows (desktop only). They show only on the Level 0 wallpaper print: no arrows in Office zones, on the station's walls, or on WebGL. Floor 1 holds the Relay for 150 explored cells or 180 s, so a prompt player there never sees them (教程设计's gap L10).
- **The route field** (FrontRoomsWayfinding) is one Dijkstra pass over built cells in a 64 x 64-cell window. Its target is the station's TV cell until the floor key is taken, then N, the cell in front of the EXIT. A target that is far or unbuilt is reached through the "frontier rule": built cells next to unbuilt ones start at their straight distance to it (up to 150 m of walking). So every routed cell holds **the metres left to walk to the goal**. That is exactly Left 4 Dead's "flow distance" turned around (W1, slide 58: travel distance through the nav mesh, used to tell "ahead or behind").
- **The TV beacon** (BeaconPath, FrontRoomsScreenSound 236-251): until the key is taken, the station TV is heard from the doorway where the route leaves the player's room, attenuated by route metres up to about 95-100 m. It needs no threat. After the key there is no sound toward the EXIT.
- **Floor bands** (MAP_GENERATION.md "Floor bands"; on in FrontRoomsLevel0 since Red's "现在打开", 11-12 19:5x): on floors 2+ with a station, lamps stay steady near the arrival door and go dim toward N. Light already has a rule: darker means nearer the EXIT. Cells outside the planner's walks are Mid (normal lamps), so the bands say nothing to a player far away.
- **The EXIT and the station are planned once per floor** and never move (PlanExit; the station's chunks are pinned). Floor 1: station = the first room, EXIT about 21-24 m from the start door. Floors 2+: station 10-20 walking cells from the arrival door, EXIT 14-22 (up to 40). The map is endless (5 x 5 chunks of 24 m kept around the player), and a chunk left for 30 s is rebuilt with a new layout when the player returns, except the station's and X's.
- **Other cues:** the EGRESS evacuation-plan placard at the start door (平面视觉, `research/placard/50_tutorial_placard.md`) and on stairwell landings (BS6); EXIT chevron hanging signs in the exit zone, spec only (`research/exit_sign/chevrons/10_spec.md`). Red's earlier rules that bind any answer: the walls never glow ("Q4 保持 B：墙不发光"); no HUD map or radar; cues never point at windows or glass (RULES 11); the same systems on desktop, iPhone and iPad.

## 2. Judging "lost" (the same detector for every option)

A player is lost when they keep walking but never get nearer the goal than they have already been. This is W1's flow distance used as Hunicke and Chapman's "flailing" test (W5: notice when the player can no longer reach their immediate ends, then step in to help them progress). It needs no eye tracking and no HUD. Why it matters here: wayfinding fails where rooms look alike and circulation is ambiguous (W7), which is this building by design, and searching a large virtual world without added structure is hard (W2).

- **Goal** = the route field's target: the station TV before the key, N after it (the same target as the arrows).
- **d** = the route field's metres at the player's cell (the calm field, frontier rule included). No value (the start area, X, an unbuilt cell): nothing counts.
- **best** = the smallest d since the leg began (run start, floor change, key taken).
- **Progress** = d at least 6 m (two cells) below best. Then best = d and the walked count goes back to 0.
- **Walked** = metres the body moved on the ground (not the camera) while playing, with no close-up, shot, pause, climb or EXIT seal, and while the Relay is at warning stage 0 and not chasing (its own arrows show then, and escaping comes first).
- **Stage 1** at 180 m walked without progress (about 1 min at the walk's 3.2 m/s); **stage 2** at 360 m (about 2 min). Starting values: the Week 12 playtest tunes them (§6).
- **Once a stage starts it holds** until the player is within 12 m (four cells) of the goal by route, or the leg ends. Help that went away as soon as you followed it would flicker on and off; this way the building never plays games with a lost player.
- **The revisit shift** can lengthen d under a player who stands still. best is not reset: they have still not been nearer, and the help is exactly for that case.
- **Log:** an `Event("lost", ...)` line per stage change (stage, d, best, walked, floor, zone kind). The playtest logs then show how often and where players get lost, which is what §5's open questions need.

## 3. Options

### A. The wallpaper leans the way (pattern-native, recommended)

- Stage 1: the chevrons of the player's room set turn **one click (30 degrees, cue slice C01) toward the route and stay there**. Stage 2: **two clicks (60 degrees, C02)**. The room set follows the player, as for the warning. See `images/a_wallpaper_lean_states.jpg`.
- **The full arrow (C03) and the stepping stay the Relay's.** A warning or a chase takes the cells as today; when it ends they go back to the lean, not to upright. So a lean says "the way is that side", a full arrow still says "it is near".
- Feel: after a minute of wandering, the print beside you looks slightly wrong, all of it leaning one way. A second minute and it leans hard. Nothing is written, nothing glows, and it fits the cue's grammar of "quantized print errors" (`research/wallpaper_motion/32_pattern_native_hints.md`). Players who notice it learn to read the walls, which is also how they learn the Relay's warning. It is the Runner Vision idea (W4: the world itself marks the way) in this game's own print, and it comes by itself rather than on a button (W3, Dead Space's locator line), so a lost player does not need to know a help exists.
- Gaps: no print, no lean (Office zones, the station's walls, WebGL). B covers them.
- Phones: the same (the lean has no stepping, so turn-only changes nothing).
- Build:
  - 关卡设计: the detector (§2; FrontRooms3DGame or FrontRoomsWayfinding: one accessor for a cell's calm metres) and a held stage in FrontRoomsWayCueDriver: the room set clicks to state 1 or 2 on StageTurnAt's beats and holds; warn and chase override; their end returns to the hold; stage 0 turns back on TurnBackStep. No shader change: states 1 and 2 are the ratchet's own.
  - 游戏视觉: the ambient HoldAndJump driver holds K00 while any cell leans, as it does for a warning (every cue slice is authored on K00). Look check with 平面视觉: a held C01 must read as a lean, not as a broken print; their call whether stage 1 is C01 or already C02.
  - 交互设计: this spec, the values, the combined-test rows.
  - Size: small to medium; no new art.

### B. Sound leads (recommended with A)

- Before the key, the TV beacon exists. Stage 1 lifts it a little, stage 2 a little more (less muffled, a few dB): 声音设计's values.
- After the key, a lost player gets the same thing toward the EXIT: one quiet, diegetic sound heard from the doorway where the route leaves their room, attenuated by route metres, only from stage 1 on. 声音设计 picks it; candidates: the lit EXIT sign's ballast hum, or air moving in the stairwell behind the door.
- Feel: in a quiet office, something you can walk toward. It works everywhere A cannot (Office zones, the station, WebGL) and on every device.
- **No lamps.** The floor bands, on since tonight, already give light its meaning (dimmer toward the EXIT). A second light rule for lost players would contradict it.
- Build: 关卡设计 opens BeaconPath to N after the key (today it answers only TargetIsStation); 声音设计 adds the event and the stage gain. Size: medium.

### C. An evacuation plan on the wall

- At stage 2, the next room the player enters has an EGRESS-style evacuation plan on a wall facing them. READ shows YOU ARE HERE, the rooms around and the route to the goal, drawn from the route field at that moment. A later revisit shift can make it wrong, which suits the place.
- Feel: the most 1990-office answer and a real "now I know" moment, like Alien: Isolation's map stations (W6). But it is a map: much more help than a lean, and the player has to stop and read.
- Build: 平面视觉 a plan face drawn live from cells (today's placard art is a static generator outside the repo); 游戏视觉 the prop and its catalog entry; 关卡设计 placement; READ already exists. Size: large.

### D. The way out comes to you (Red's idea)

- When the player is very lost (for example 600 m walked without progress, about 3 min) **and** more than 90 m from the goal in a straight line (its chunks already unloaded, so no one sees it go), the floor plans the goal again around where the player is now: the EXIT with X, and before the key the station with its key, at the normal distances. The old ones are forgotten. Help then points to the new ones.
- Feel: a truly lost player is spared the long walk back, and the building feels as if it rearranged itself around them. But a player who learns the rule gets the best strategy for free: walk away until the floor resets. A player who knew where the EXIT was and comes back finds it gone, and from then on the floor plan means less. Hunicke and Chapman (W5) warn that changes the player can see risk breaking the suspension of disbelief, while changes made "in the wings" are less likely to. Moving the goal out of sight is the second kind only until a player learns the rule.
- To keep it fair if Red wants it: only past stage 2, never while the old goal is built, new goal at the full normal distance and in a seeded direction (not simply ahead), and the key keeps its meaning (after the key only the EXIT and X move).
- Build: 关卡设计's core planning, made for once per floor (PlanExit, pinned station chunks, X and the walkable stair, the floor bands, the Relay's placement, foil and alarm budgets, the route target, the beacon, the autopilot tests). Size: large, with regression risk on every floor.
- **D2, a softer version: the way back straightens.** The goal never moves. When a very lost player heads back toward it, the chunks they re-enter (which the revisit shift rebuilds anyway) are rebuilt with an open lane toward the goal. Feel: the maze lets you go home. Build: a lane constraint in the chunk rebuild (关卡设计's generator). Size: medium to large, but nothing else in the game has to learn that a goal can move.

### E. Considered, not recommended: the Relay brings the arrows

- Lost long enough, the director moves the Relay near, so its warning turns the room's arrows. It costs little and it is scary, but it punishes being lost with danger, a chase points to the pressure route (doors away from the Relay) and not to the goal, and floor 1 holds the Relay anyway.

## 4. Recommendation

**A + B together, as one ladder**, then decide C and D with data:
1. Stage 1 (about 1 min of walking without getting nearer): the wallpaper leans 30 degrees, the goal's sound lifts (TV) or starts (EXIT).
2. Stage 2 (about 2 min): the lean goes to 60 degrees, the sound a little clearer. Where there is no print, sound alone.
3. Both hold until the player is close to the goal. The full arrow stays the Relay's.
4. Log every stage change; after the Week 12 playtest, look at how many players reach stage 2, where, and on which floors, then decide C (the plan) and D or D2.

Why: it uses the game's own language (the print and the TV), costs little, adds no art, and does not touch the planning that every other line relies on. It answers Red's worry ("the player wanders far away") with help that grows the longer they are lost, without teaching anyone that walking away is rewarded.

## 5. Open questions for the owners (after Red's pick)

- 游戏视觉 + 平面视觉: does a held C01 read as a lean? C01 or C02 for stage 1? Ambient K00 hold while leaning.
- 声音设计: the EXIT-side sound and the stage gains.
- 关卡设计: the accessor for a cell's metres; the cue driver's held stage; BeaconPath to N; whether the floor-1 Relay hold (L10) changes anything for the detector.
- 教程设计 + 平面视觉: whether the placard's wall legend (kept off "until the wall arrows are live") should teach the lean.

## 6. Values to tune (playtest)

| Value | Start | Notes |
|---|---|---|
| Progress step | 6 m (2 cells) | below the best so far |
| Stage 1 | 180 m walked | about 56 s at 3.2 m/s |
| Stage 2 | 360 m walked | about 1 min 53 s |
| Help ends | within 12 m of the goal by route | or the leg ends |
| D trigger (if chosen) | 600 m walked and over 90 m straight from the goal | goal chunks unloaded |

## 7. Red's pick and the lost watch (LANDED)

- Red, 11-12 21:26:16 PST, this chat: "C+D". Call 3 (the values) had no answer, so §6's start values stand until the playtest logs tune them. With A and B not picked, stage 1 does nothing visible; stage 2 is C, stage 3 is D.
- **`Assets/Scripts/Input/FrontRoomsLostWatch.cs`** (交互设计, LANDED 21:33, 5bfebaec + meta; gate mac + iOS 0 errors, 1 override; not run in Unity, rule 25). Made after the first scene loads (kept across scene loads); binds on MapRunStarted, FloorChanged and MapRunEnded; reads `FrontRoomsWayCueDriver.Current.Way` in LateUpdate: TryGetTarget, MetresAt at the player's cell, and `map.IsBuilt(goal)`.
  - Stages 1, 2, 3 at 180, 360, 600 m walked without a new best (6 m nearer than ever on the leg). The walk counts only where the field reaches the player, while time runs, with no close-up and no Relay warning, Chase or BreakDoor. A frame's move over 1.5 m is a teleport, not a walk. Within 12 m of the goal by route the stage drops to 0. A new goal (the key taken, a new floor, a re-plan) starts a new leg.
  - Read by the consumers: `FrontRoomsLostWatch.Current` (Stage, Metres, Best, WalkedSinceProgress, Goal, GoalIsStation, GoalStraightMetres, GoalBuilt, Counting), the static events `StageChanged(int)` and `ReplanWanted()` (once per leg: stage 3, the goal over 90 m away in a straight line, its chunk not built).
  - Until C and D listen it only logs each change (`[FR lost] ...`, Player.log and the console). For the run's event log, 关卡设计 may add one line in its file: `FrontRoomsLostWatch.StageChanged += s => Event("lost", ...)`.

## 8. C: an evacuation plan of where you are (build contract)

What the player meets:
1. **When.** The watch reaches stage 2 (about 2 min of walking without getting nearer). Then one more each further 360 m walked without a new best, while still lost. None is hung while the Relay warns or chases; it waits until after.
2. **Where.** On a wall of a room the player is about to enter: a room next to theirs, out of their sight when the sheet is hung (behind a shut or ajar door, or round a corner). A plain wall that faces someone coming in (within 45 degrees of the way in), 1.5-4 m from the opening, at the title placard's height. Never beside glass, a window, an arch or a door's sweep; never in the station, X or the start area. If the player turns another way before seeing it, it moves to the next candidate that is out of sight (never while seen). Once seen (in view within 6 m) it stays. A sheet whose print is not ready yet counts as unseen (游戏视觉's frame stays hidden until `sheet.Ready`, normally the next frame).
3. **What it shows.** The A.12 EGRESS sheet's look (432 x 279 mm frame, the Prop_EvacPlan kit, `Tools/print/ink/art_from_graphic/placard/README.md`), drawn once at the hang from the map round it: **15 x 9 cells (45 x 27 m) centred on the reader's cell, the reader's forward (into the wall) up on the sheet** (游戏视觉's API, accepted by 交互设计 11-12 21:5x: A.12's landscape plan area at 1/16" = 1'-0", a cell 15.6 mm; heads-up as ISO 23601 asks; more of the route shows before a MATCH LINE). 9 x 9 stays the minimum. The route handed over is 4-neighbour: FrontRoomsWayfinding.BestDir picks one of four directions per cell, so following Route() from the sheet's cell is safe (diagonals only shorten the field's values). API: `W/structures_assets/kits/egress_live/API_FOR_MAP.md`.
   - poché walls from the cells' edges, doors with their swing arcs, the 6 m grid, the north arrow, the title block LEVEL n | SHEET A-x;
   - YOU ARE HERE in safety red at the sheet's own spot;
   - the route field's calm route from that spot as A.12's dashed red route, to the goal's symbol (EXIT, or the attendant station) when the goal is on the sheet. Otherwise it runs to a MATCH LINE where it leaves the sheet ("MATCH LINE — SEE SHEET A-n", A.12's own convention: the way goes on, the rest is on another sheet).
4. **Reading.** As every placard: E · READ PLAN, the close-up, T for the text. Touch USE reads READ (CloseUpUseKind for a face: nothing new for the phone). The transcript is made with the sheet, for example "YOU ARE HERE. EXIT: through the door on your left, then two rooms north." (the words are 叙事设计's).
5. **A snapshot.** A later revisit shift can make it wrong, and it stays as drawn: a plan going stale suits the building. It goes with its wall's chunk (dropped, or rebuilt without the wall), as the landing copies do.
6. The same on desktop, iPhone and iPad; WebGL draws it the way the landing copy does there (a RenderTexture).

Owners:
- **关卡设计:** choosing and moving the wall (rule 2; the landing copy and FrontRoomsExitPlanner already find mount walls by cell edges), the keep-clear rect, the hang, move and seen logic, and handing the cells, the route and the goal's kind to the sheet maker.
- **游戏视觉:** the sheet drawn at runtime into a texture from those cells, the route and pre-rendered word patches (as FrontRoomsLandingPlacard composites its token patches), with A.12's face, line weights and red; the frame and glow (Prop_EvacPlan, FrontRoomsPlacardGlow); the catalog entry and the made transcript (FrontRoomsInspectCatalog.SetTranscript).
- **平面视觉** (stopped by Red; inbox): a look check of the first live sheet against A.12 when it runs. Until then 游戏视觉 follows A.12 as delivered.
- **叙事设计** (inbox): the words. A.12's are reused (YOU ARE HERE, EXIT, the MATCH LINE line, the title block) with the landing copy's name for the station; new: the transcript's direction template.
- **交互设计:** these rules, the values, the combined-test rows.

## 9. D: the way out comes to you (build contract, 关卡设计)

What the player meets:
1. **When.** On `ReplanWanted`: about 3 min of walking (600 m) without getting nearer, the goal over 90 m away in a straight line, and its chunk not built.
2. **Nobody sees anything go or appear.** The old goal's chunks are not built. The new goal goes only into chunks that are not built at that moment (outside the 5 x 5 kept round the player, so at least about 50 m away).
3. **What moves.** Before the floor key: the station (its key at KeySpot) and the EXIT with X. After the key: only the EXIT with X, so the key in hand keeps its meaning. The old ones are forgotten, as after NextFloor; the new ones are pinned as usual.
4. **How far and which way.** As near a normal floor's distances as rule 2 allows, measured from the player's cell as if it were the arrival door, with today's rules (station first and off the shortest walk to the EXIT, reachable with no glass and no key, never in a Tall zone). The direction comes from the floor seed and a re-plan count, not from the player's heading, so walking away is never the strategy.
5. **Everything that reads the plan follows:** the route field's target (the Relay-time arrows, the TV beacon before the key), the stairwell X and the walkable stair at the new EXIT, the Relay director's own uses of the EXIT, foil and alarm budgets where they depend on it. The floor bands were drawn from the arrival door and mean nothing after a re-plan: off for the rest of that floor.
6. **Again if needed.** The watch sees the new target and starts a new leg, so a player lost again needs another 600 m; D may repeat on a floor. Log each re-plan (old and new cells, distances).
7. **Floor 1.** Its station and EXIT belong to the start group. If moving them is not safe, floor 1 keeps them and C alone helps there (they are 21-24 m from the start door, so a player far from them on floor 1 is rare). 关卡设计's call; tell 交互设计.
8. The same on every platform.

Build: large, in the core planning (PlanExit, the station planner, the pins, X and the walkable stair, the floor bands, the Relay director, the route target, the beacon, autopilot X10, X11, X16). Behind a profile switch, on for Level 0 once its autopilot rows pass, so a playtest can compare. Combined-test rows (rule 25): an autopilot walk away from the goal for 600 m and more: exactly one ReplanWanted and one re-plan; the new goal reachable; the arrows and the TV lead to it; nothing changed inside the kept chunks; the floor change still works from the new EXIT.

## 10. v2 after the 12-06 playtest (Red 12-09 "全部按推荐")

Evidence: QA/Playtest review's analysis of the 12-06 videos (`/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsPlaytestWork/2026-12-06/REPORT_zh.md`, §二 ③④⑤).
- **Subject 1** (iPad with a pad, floor 1 only):
  - took the stair key in the reception, then looked for the EXIT from 5:54 to 23:14 (17 min 20 s) and never found it;
  - at 13:50 faced the EXIT about 10 m away and turned away;
  - said "已经迷路了，找不着北" at 10:14;
  - stage 2 sheets came at 12:30, 18:42 and about 23:00, the first 6 min 36 s after the reception, and were unusable;
  - no wall arrows in 16 minutes, until the Relay came at 21:54.
- **Subject 2** (iPhone) read the arrows as "难道只有被追的时候才能跑出去？", and twice could not find themself on the phone map.

Reading against the code (交互设计, 12-09):
- The floor key is taken in the reception, so the stale-field read fixed today (land_lostwatch_stale) very likely set Best to about 0 there. That made every metre count, and the first sheet came at exactly 360 m.
- At 13:50 the 12 m goal-near rule dropped the stage to 0. The next sheet came 360 m later (18:42).
- With the fix alone, a lucky 6 m best restarts the count again, so on the same play the help would have come later still.

Red's pick, 12-09, verbatim: "全部按推荐", to the four proposals:

1. **A, the wall leans, LANDED 12-09 10:24** as `land_walllean` (FrontRoomsWayCueDriver f296b355 -> df56f0f2; 关卡设计's file, landed by 交互设计 on their "land it", 10:2x).
   - While the Relay is at warning stage 0 with no wave, the lost stage leans the room set on the calm route and holds it: stage 1 one click (30 degrees), stage 2 and 3 two clicks (60 degrees).
   - A rise sweeps out from the player: the first click 0.20 s on, then 0.12 s per cell of Manhattan distance, the second click 0.30 s after the first. So the first turn reads as a change, not as the print.
   - The full arrow and the stepping stay the Relay's. A warning raises the leaning cells to 3 from where they stand; its end lowers them back to the lean. A wave steps them, and its retract lands them on the lean.
   - A new leg (lost stage 0) turns them back. Turn only, so the same on every platform.
   - The ambient print holds on K00 while any cell leans (the driver's "cue" hold).
2. **The watch, v2** (FrontRoomsLostWatch, LANDED 12-09 as `land_lostwatch_v2`, 73a2d0c6).
   - LostMetres adds every metre walked while counting; every new best pays back 1.5 times its gain.
   - Stages come at 90, 180 and 600 lost metres; v1's were 180, 360 and 600 metres without a 6 m best.
   - Within 12 m of the goal by route nothing counts and the stage holds; v1 dropped it to 0. A new leg is still the only way back to 0.
   - `WalkedSinceProgress` keeps v1's meaning for the sheet's cadence. `GoalNear` is new: D's cancel in `FrontRooms3DGame.LostHelp.cs` should read it (asked of 关卡设计).
   - Simulated (`~/FrontRoomsInteractionWork/lost/sim_stage2.py`, a grid maze of 3 m cells, clueless wanderers): stage 1 after a median of about 105 m walked (p90 about 160 m) and stage 2 after about 205 m (p90 about 270 m). v1 needed about 450 m (p90 about 800 m) for stage 2.
   - In play, at the 12-06 subject's pace (about 0.9 counted metres a second), that is about 2 minutes to the lean and 3.5-4 minutes to the sheet.
3. **C, the sheet** (changes to §8; asks to 关卡设计, 游戏视觉, 叙事设计, 信息设计):
   - the sheet's words follow the game's language, as A62 asks of world text (it was English under the Chinese UI);
   - the reader's forward is up, as §8 item 3 already says (it was drawn north-up);
   - YOU ARE HERE and the goal sit inside the window. If the goal cannot, the route stops at the next key door on it and the sheet marks that door, never ending at a MATCH LINE alone (18:42's did);
   - a sheet is stored into the phone's records once it is seen (§8 item 2's seen test), not only after its close-up has been open 5 s. The phone then shows its route.
4. **The phone map**, LANDED 12-09 10:22 as `land_phonemap_lost` (FrontRoomsPhoneView 07a938c2 -> fa4cf241, FrontRoomsPhoneMapDots aea1f85e -> 15ea0cfa). It is 交互设计's view; the look is 信息设计's (paused), so it reuses the map's own glyphs until they review it.
   - **A clear "you":** while the player is lost (stage 1 and up), the facing arrow shows even with PHONE MAP ARROW off, where the map language puts it (the current room's row). It blinks at 1 Hz, steady under REDUCE SCREEN EFFECTS or REDUCE FLASHING.
   - **Centred on raise:** the map is centred on the player at every raise; a pan lasts until the phone goes down.
   - **The EXIT pinned:** a known EXIT (a plan's glyph, or a seen EXIT) that lies outside the view is pinned at the view's edge, on the line from the view's centre toward it.
   - **信息设计's review (12-09 11:0x, PHONE_SCREEN_SPEC 7.4), LANDED 11:09 as `land_phonemap_review`** (PhoneView 5ca5ff62, MapDots 48fc254b, Screens 752d57ae):
     - the arrow keeps its slot in the row while it blinks off (laid out in both halves, only not drawn), so nothing else in the row moves;
     - the pinned EXIT carries the route's arrowhead (6 / 4 / 2 dots; diagonals a 4 x 4 corner wedge) on its outer side, pointing along the centre-to-EXIT line snapped to 8 directions;
     - the glyph sits 5 dots further in, and the glyph and the arrowhead share one 1-dot clear box.
   - **Still to build: one backlight pulse** when the lost stage reaches 1, at most once a floor. It needs 游戏视觉's phone body, which can listen to `FrontRoomsLostWatch.StageChanged` (asked in briefs/visual.md). Where the phone is set aside on a touch device, the right-edge groove (the touch layer) could pulse with it.

QA/Playtest review's second pass (12-09 10:2x, same report), for tuning:
- **P1's timeline:** the floor key from the reception's key box at about 5:10, the door key at 5:46, out by the far lobby door at 5:54. Back in the reception at 13:18, out by the other door at 13:42. The EXIT was in view about 10 m off at 13:50-13:58, and P1 turned away at 14:00. Caught at 23:14.
- **Counting speed:** with Best poisoned, the 360 m came within about 7:20, so P1 counted about 0.8 m a second (a slow walk most of the run).
- **v2's thresholds at that pace:** about 1:50 to the lean and 3:45 to the sheet.
- **The gap the lean cannot cover:** 21 % of P1's wandering frames were in Office rooms with no wallpaper print (6:26-6:50, 9:08-9:28, 10:48-11:18, 19:32-20:02). Neither the Relay's arrows nor the lean show there. Option B (sound, §3) is the one that covers it; it was not picked.
- **The Relay:** no turned arrows before 21:52, so the watch had about 16 minutes of Relay-free time.


## 11. Office guidance: the terminals and their floor plan (Red 12-09, build contract)

Red, 12-09 in chat 墙纸箭头引导机制, verbatim: "目前办公室的引路逻辑只有电脑". Then, on two of 交互设计's findings ("办公区域的电脑……程序已经写好了，但还没有放进地图" and "电脑上的楼层平面图页……还停留在设计阶段"): "开始让对应对话推进这两个".

Why: QA's second pass found 21 % of P1's lost frames in Office rooms. Those rooms have no wallpaper print, so neither the Relay's arrows nor the lean (§10) show there. The office computers are the office's guidance. In map runs today the only placed one is floor 1's reception terminal (FrontRoomsMapWorld.ReceptionDesk.cs). The Office zones' readable terminals (I3, 游戏视觉's FrontRoomsTerminalScreen, built 10-30) are never placed, and their floor-plan page (N5) is a design line only.

What the player meets:
1. **A readable computer in every Office zone** (关卡设计, I3's placement, their parked L2 "host desks").
   - One per Office zone: a desk CRT (`Kit_CRTMonitor`) in a room of the zone, nearest the zone's site, with `FrontRoomsTerminalScreen.Attach` as the reception does.
   - Its pages stay as built: OFFICE MEMO with MAIN, DOC, LIST and HELP, the memo sets, and filing into the phone.
   - Reachable without glass or a locked door from the zone's other rooms; never in the station, X, the start area or a Run! room.
   - Rebuilt with its chunk like other props; a revisit shift may move it inside its zone.
2. **A FLOOR PLAN page** (N5; 游戏视觉's terminal program, drawn from 关卡设计's input).
   - A new item on MAIN, FLOOR PLAN, in the program's lightbar menu (C19, `research/computer_ui/41_c19_period_interaction.md`).
   - Drawn in the terminal's own text mode (80 x 25, the C20 face) at the moment it opens, as a snapshot.
   - The map: the lost sheet's input (§8, FrontRoomsLostSheet's builder) from the terminal's cell: cells, edges, doors, arches, and the route by the field's own steps. The goal is the station's TV before the floor key, else the EXIT.
   - Oriented with the reader's forward up (the reader faces the monitor). YOU ARE HERE at the terminal's cell; the goal's glyph when it lies on the page.
   - When the goal is off the page, the route ends at the page's edge with an arrow and the goal's word (EXIT ->), never at a MATCH LINE alone.
   - The words (the item, the title, the legend) are 叙事设计's in the nine languages. The CJK terminal face is under Red's 11-10 hold on graphic work ("目前先别做平面视觉相关的工作"), so English text mode comes first unless Red lifts it.
3. **Into the phone** (关卡设计's FrontRoomsPhoneLink, as for a placard): a FLOOR PLAN page open 1 s or more is stored in the phone's records (StorePlan: the cells shown, the route, YOU ARE HERE). The phone map then shows that route.
4. **The lost hook** (交互设计's timing, 游戏视觉's screen).
   - At lost stage 1 or more, the terminal in the player's room set or the room ahead wakes (ACTIVE) on the FLOOR PLAN page.
   - At most one at a time; never while the Relay warns, chases or breaks a door.
   - It is seen from the doorway as the only lit screen showing a plan. The crosshair on it reads READ as for any terminal.
5. **Look:** 平面视觉 · 信息设计 (paused) reviews the text-mode legend when back; until then the C19 / C20 conventions stand.

Order: 1 first (nothing shows without it), then 2 with 3, then 4. Combined-test rows come from each landing.
