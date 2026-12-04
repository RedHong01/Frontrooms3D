# 10 · FrontRooms tutorial proposal (v1)

Written 2026-10-22 by 教程设计.

**Status: APPROVED by Red, 2026-10-22,** in the 教程设计 chat (`local_c160c950-9b0e-4f15-ad77-95c2e4930c87`): "全部按推荐（T1=A，T2=E1，T3 静止屏，T5 去掉文字卡，T6 标题电视带声音）".
- T4 (the placard sheet) is Red's pick through 平面视觉's TP04 calls, not this doc.
- The C24 amendment for Floor 2+ arrows (§7) is 系统设计's question to Red.
- Everything lands after the Alpha (handed in at class on 10-22).
- **Amended 2026-10-22 15:3x (first room).** Red, in the 叙事设计 chat at 15:24: "按推荐，第一个房间选方案 1" (option 1 of `research/station/NOTE_1022_first_room_tutorial.md` §4). It follows Red's 15:14 direction in the 游戏视觉 chat: the reception/guard room has its own walls, not Level 0, and is the first room the player enters. **On Floor 1 the station is the first room**, with the locked EXIT in view through a doorway 3–6 cells away. The first send waits until the player has left that room. Floor 2+ is unchanged. Sections changed: §0, §3, §4.2, §4.3, §5.3, §6, §7, §10.
- The answers are in §12.

**State on 2026-10-30 (audit by 教程设计, checked in main). Where this overrides a section below, this block wins:**
- **The first send (§3 rows 8–9, §6, §7):** replaced by **A40** (Red 10-30, 关卡设计 chat). The take no longer triggers the first send; the TV still dies, and a Relay already out is still called to the station (§4.7: a hunt on v1, a device call on v2). Floor 1 sends nothing until 150 explored cells outside the station, or 3 min after the start door shut. The run's first send keeps C32's gentle arrival wherever it happens, so usually on B1. An arrow-follower reaches the EXIT 16.6 s after Space.
- **Gaits (L4):** **A36.** Hold Shift to go slow, Ctrl to run, otherwise walk, on the same noise rule on every platform; walking is heard at short range. "WALK, DO NOT RUN." stays true as a comparison, but "walking is silent" is not.
- **Beacon:** built, but with the station as the first room and no stations below LEVEL 0 (A35), the far muffled band is rarely heard in normal play: see `20_requests.md`, "Open after the 10-30 audit". **B-floor stations are scheduled** (Red 10-30, "排进下一批"; `20_requests.md` BS1–BS13), which is where the far band gets played.
- **Arrows (L10):** they turn only at warning stage ≥ 1 or in a chase. With A40 a prompt player sees none on Floor 1.
- **EXIT:** 4 cells straight north of the room's opening E1 (7–8 cells from the start).
- **Arrows stay honest:** Red, 2026-10-30, 教程设计 chat: "维持说实话" (C29 stands, after the teacher's note). The playtest measures trust; it does not test a lie.

**2026-11-22: the reception gate (§3a).** Red asked for a forced, unskippable read of the evacuation plan in the first room before play, and for two keys: the reception doors' key on the security desk, the stair key on its hook as before. §3a is the design. **D1 decided:** the close-up open 5 s in all (Red, 11-22 about 15:00 in 总控's chat, relayed by 总控: "特写累计 5 秒"). **D3 decided:** once per launch (Red, 11-22, 教程设计 chat: "每次启动一次"). Asks RG1–RG9 are in `20_requests.md`, "Reception gate".

**Inputs.**
- Red's request (10-22, after the class): no text pop-ups; Idea A is the TV beacon; Idea B is the evacuation plan as the tutorial; plus a survey of AAA horror tutorials.
- Research: `01_research.md`, with rules R1–R10 in its §7. Sources: `SOURCES.md`.
- Decided system rules, from systems.json 2026-10-22c:
  - C14: look + E keys;
  - C15: about 1 door in 3 locked after L5;
  - C18: first-key close-up;
  - C22: one EXIT per floor, a stairwell one floor down, a run ends only when caught;
  - C23: a LIT EXIT sign over the EXIT door;
  - C24: the route points at the EXIT, which sits 14–22 cells of walking from the start door.
- Hard rules (COMMON §4):
  - cues are never a radar;
  - no cue points at glass;
  - darkness is never cover;
  - no Relay state on the HUD;
  - photosafety;
  - era lock 1990;
  - the audio contract.

**Tags.**
- **SP**: a starting value to tune in playtest.
- **ESTIMATE**: my guess, for the owner to confirm.
- **LIVE / BUILT / DESIGN**: as in systems.json.

---

## 0. The short version

- **Recommendation: Option A, "the TV keeps the stair key".**
  - Every floor's EXIT is a stair door, and it is **locked**.
  - Its key hangs in the **one room on the floor where a TV is playing**: an attendant's station.
  - The TV's broadcast is heard through the building: muffled and bassy far away, clearer through each doorway, clear in the room.
  - Taking the key switches the TV off. That dying set is the device's own sound (RELAY §6): something has been sent to that room.
  - The player walks to the EXIT (on Floor 1 it is in view from the first room's doorway), unlocks it, and goes down a floor.
- **The evacuation plan is the rule sheet:** on Floor 1 it hangs in the first room by the desk, in the first sightline (§5.3); on later floors it is the copy on the stairwell landing:
  - one plan, four short imperatives and a floor number;
  - true in play from the first second;
  - repeated on every stairwell landing.
- **Floor 1 is the tutorial version of the same floor:**
  - **the station is the first room** (amended 10-22): the building's front desk with its own walls. The locked stair door is in view through a doorway 3–6 cells away, so the player sees the lock before taking the key;
  - the hunter is not sent until the key is taken **and the player has left the first room**, so the first minute is safe;
  - its first approach is announced by the room's lamps (W1, already live).
- **Nothing pops up.**
  - Verbs keep their crosshair prompts (E · TAKE KEY, E · UNLOCK).
  - The 9 s "Shift to sprint…" card goes.
  - Direction never comes from text.

---

## 1. What the tutorial has to teach (the curriculum)

| # | Lesson | Why it matters | Taught by | Live today? |
|---|---|---|---|---|
| L1 | **There is one way on: the EXIT stair, one per floor** | 8 of 9 testers could not name a goal | Placard plan + the LIT EXIT sign (C23) + the route (C24) | EXIT: DESIGN (N1, 关卡设计 building) |
| L2 | **The stair door is locked; its key is where the TV plays** | Gives keys a purpose; gives the floor a centre | Placard line 4 + the beacon + lock-before-key on Floor 1 | DESIGN (this doc) |
| L3 | **Look + E does things** (take, open, read) | Every verb | Crosshair prompts (C14, EXAMINE) | LIVE |
| L4 | **Walk. Running is heard** | Sprint steps are a 26 m noise; walking is silent at T1 (**desktop only**: on phones a walk is heard, 9 m, and only the slow gait is silent; `TOUCH_CONTROLS.md`; phone lesson = X2's `SLOW · UNHEARD` legend entry, Q9 desktop parity queued for Red by 交互设计) | Placard line 1 | Noise LIVE; lesson today = text card |
| L5 | **Shut doors slow it; it breaks them when hunting** | Doors are the main defence | Placard line 2 (`CLOSE DOORS BEHIND YOU.`). Since body doors (Red's 1C, 10-31) the how is the pull, the only shut. It is taught by the title and pause legend `WALK INTO DOORS  ·  STEP BACK TO SHUT` (D4; `20_requests.md` "Door lesson"), the 1.0 s `STEP BACK TO SHUT` hint on E at a latched door (D3, landed 11-01 13:57), the start door as the first body door (6B; open item O2) and floor 1's station as the safe school (A40: no hunter before 150 cells or 3 min). Hearing it break a door | Body doors LIVE (10-31 21:01), D3 LIVE; the legend line is not built |
| L6 | **Your lamps dipping together means it is near** | The first warning | Placard line 3; Floor 1's first approach | W1 LIVE (10-22) |
| L7 | **If it sees you, it runs you down; being caught ends the run** | The rule of the game | The first chase, after the warnings | LIVE |
| L8 | **Glass breaks with a held E and is loud** | A loud shortcut | Systemic (glass is not on the critical path) | LIVE |
| L9 | **The building goes down, floor after floor** | The run's shape (C22) | Stairwell + the floor number on each landing | LIVE (C22, 10-22 15:39) |
| L11 | **The stairwell is safe: it never comes in** (Red, 游戏视觉 chat 15:47: "选择这套，同时这种楼梯间其实是安全区") | The one place to breathe; it gives the chase an end the player can reach | The world, not text: the steel door's crash bar and closer shut behind the player with a heavy latch; inside, the lights hold steady and no warning plays (no W1 dips, the hunt sounds fall away); **the hunter visibly and audibly gives up at the stair door when it chases the player there** (it stops, it never clips through or vanishes); the stairwell copy of the plan. No placard line is added (R6: four imperatives) | Map rule (关卡设计, C22 keep-out), sound (声音设计), visual (look A, 游戏视觉) |
| L10 | (later) **In the dark, the wallpaper points the way** | The ink cue (W6) | Placard glow legend, first-dark beat | CLONE_ONLY |

L1, L2, L6 and L7 are the core. L10 waits for W6, and the placard must not promise it before then (§5.1).

---

## 2. Three options

| | **A · The TV keeps the stair key (recommended)** | **B · A TV in every key zone** | **C · Tutorial floor only** |
|---|---|---|---|
| The goal | The EXIT stair, **locked**; its key at the floor's one playing TV | The EXIT stair, unlocked; zone keys open locked doors (C15 as decided) | The EXIT stair, unlocked; zone keys (C15) |
| TVs playing | One per floor, until its key is taken | The TV of the zone you stand in, until its key is taken | Floor 1's only |
| Keys | One **floor key**: opens the EXIT and any locked door on that floor. Replaces zone keys (a C15 change for 系统设计 to record) | Zone keys as decided | Zone keys; Floor 1's key opens Floor 1's EXIT |
| The placard says | "Stair door locked. Key at the attendant's station (TV)." | "Locked doors open with this zone's key. The key is by the zone's TV." | Floor 1 only |
| Strengths | One rule, true on every floor. Lock before key. Every key matters. The TV room is a real level space, not idle space (Red's aim) | Keeps every decided rule | Cheapest |
| Weaknesses | Changes C15. One more step per floor | Zones are about one chunk (8 × 8 cells), so a playing TV every ~24 m: beacons overlap and become routine. With 1 door in 3 locked, many keys are never needed | Teaches a rule that stops being true on Floor 2. Later TV rooms become idle space again |
| Cost, ESTIMATE | Map 2–3 d, visual 2 d, sound 1.5–2 d, graphic 1 d, narrative 0.5 d | Map 3–4 d, visual 2 d, sound 2 d, graphic 1 d | Map 1.5 d, visual 1.5 d, sound 1.5 d, graphic 1 d |

**Why A.**
- It turns Red's Idea A into the game's goal loop, not a one-off:
  - hear the TV, take the key;
  - the building reacts (it is sent to that room);
  - get to the stair, go down.
- It follows the research:
  - R1 goal first;
  - R2 rehearse once;
  - R5 lock before key;
  - R6 one sign, repeated;
  - R7 loud state change.
- Option B keeps today's rules but makes beacons constant, and Outer Wilds shows that several signals at once confuse players (`01` §3.4).
- Option C breaks R6: a lesson has to stay true.

---

## 3. Floor 1, step by step (Option A)

Times are for a first-time player who walks. Owner and status are at the end of each row.

| # | When | What the player sees and hears | What it teaches | Who builds it |
|---|---|---|---|---|
| 0 | Title loop | The title corridor's TV plays the WTCZ ad **with sound**: the FRONT ROOMS jingle, clear and close | "This tune comes from a TV." Outer Wilds' fix: teach the source once (`01` T3) | Sound (event), visual (title TV) · DESIGN |
| 1 | Space | Control in place **in the first room** (amended 10-22): the building's front desk at the main entrance, with its own walls (not Level 0). On the desk the TV plays the WTCZ ad **with sound**, clear and close. The desk faces the locked main entrance (solid or with a vestibule, never glass to an outside; plate `THIS DOOR TO REMAIN UNLOCKED DURING BUSINESS HOURS`, `narrative/40` §9) | "This tune comes from that TV; this is where I start" (R3: the source taught up close) | Map (first room = a forced station stamp at the start: map cells, not a reserved start area), visual (room, V1), sound |
| 2 | 0:00–0:20 | **The placard** hangs in the first sightline after control returns (mount moved into the first room; `YOU ARE HERE` at the desk, a short route to `STAIR A` · `EXIT`; §5.3). E on it opens EXAMINE, and the game pauses | L1, L2, L4–L6 in four lines; the floor number | Graphic (art + mount), narrative (strings); the prop and EXAMINE are LIVE |
| 3 | 0:10–0:30 | **Through a doorway, 3–6 cells away: the lit EXIT** sign over a steel door (C23). If they try it: the locked rattle and the padlock on the crosshair (LIVE grammar) | Lock before key (R5): "I need something for this door" | Map (placement rule, M4) |
| 4 | 0:20–0:40 | Back at the desk: the key rack beside the TV, one key lit by the screen. The plate `STAIR KEY` / `SILENT ALARM: REMOVAL SIGNALS PANEL` reads close up or in EXAMINE (§4.7) | "Something is going on here" (Red's words); the key is the thing | Visual (room look), map (KeySpot), narrative (plate) |
| 5 | — | (Folded into rows 1–4 on Floor 1. On Floor 2+ the station is still a room found by its sound, as in the original rows 1–5: the jingle through doorways, the cold light spilling from one doorway ahead, §4.5–§4.6) | Floor 2+ practises following the sound (R3, R4) | Sound, map (beacon data), visual |
| 6 | Take | E · TAKE KEY. First key of the run: the hand-off close-up (C18) shows the tag: `STAIR A` (placeholder; narrative) | Why this key: it is the stair's | LIVE close-up; tag string DESIGN |
| 7 | +0.4 s | **The TV switches off**: the picture collapses to a dot, the power-off zip, the jingle stops. The room drops to its dim lamps. No panel tick: on a device call the device's own sound replaces it (RELAY §6), and here the dying set is that sound | A loud change of state (R7): "I set something off" | Visual (collapse), sound (zip) |
| 8 | On leaving the first room | Nothing visible. **The hunter is sent to the station when the player has left the first room** (when the player's cell first leaves the first room's cells (through any opening; the start door's 4 m shut never counts) and they are **2 cells out** (N = 2, with the key already taken; Red, 游戏视觉 chat 21:11: "N = 2，留钥匙条件"); fallback 150 s after control returns). It arrives out of sight at **22–30 m of walking from the player**, on the far side from the player's route to the EXIT, never within 2 cells of it (C32 as amended by Red's option 1, 10-22; §6) | — (unseen) | Map / Relay code (M7) |
| 9 | On the walk to the EXIT | The first burst: the lamps of the player's room set **dip together** (W1 stage 1, LIVE) as it nears the station behind them. Tuning target for M7 (SP): the send fires within the first 1–2 cells out of the first room, so the first burst lands on the rest of the 3–6-cell walk or during the unlock. M4 guarantees ≥ 2 live (Steady) lamps in the room set(s) along that walk | L6: "lamps dip → it's near → I leave → I'm safe"; placard line 3 pays off | LIVE; M7 tuning |
| 10 | At the EXIT | E · UNLOCK: the head-dip unlock shot (LIVE), then the door opens on a stairwell. It shuts and locks behind them (C22) | L2 closes | Map (C22 minimum) |
| 11 | Stairwell | **Safe: it cannot come in (L11, Red 15:47).** The door shuts and latches behind them, the lights hold steady and the warnings stop. The floor number is painted on the landing wall (NYC LL5 floor numerals, `stairwell/01` S4) and **a copy of the plan, the next sheet**, hangs by the far door | L9: progress number (Exit 8 pattern); a re-read | Visual + graphic |
| 12 | Floor 2 | Same rules: hear the TV, take the key, reach the stair. The station is farther and off the EXIT route; the hunter is already out | Rehearsed → tested (R2) | Map |

**If the player lingers or wanders.**
- **They dawdle in the station after the take.** It arrives there. Lamps dip first (W1), then steps (W2, once 声音设计 delivers), then the chase. The first catch always follows a warning.
- **They never take the key, or stay in the first room.** The hunter is released anyway 150 s (SP) after control returns, or when they enter a third zone, whichever comes first. The game does not wait forever. (Floor 2+: the same fallback if they never find the TV.)
- **They take the key before trying the EXIT.** That is fine: the EXIT is in view from the doorway, and lesson 2 pays off at the door. The placard already said the stair is locked.
- **They break glass.** Glass is never on the critical path (C22 placement rule: the EXIT is reachable without glass), and L5 also checks that the station is reachable without glass and without keys.

## 3a. The reception gate: read the plan, then the door key (Red, 2026-11-22)

**Red's request.**
- Relayed by 关卡设计调研 (account E) on 11-22, a paraphrase, not Red's own words: in the first room (the reception, 接待室) the player must read the evacuation plan, besides taking the key, before play starts; it is forced and never skippable. Then: come close to the placard, open the full reading view, and 5 s of reading opens the door. Then: two keys at the start, one for the reception's door, one for the stair door.
- In the 教程设计 chat, 11-22: the button "Yes, look gate" (the answer to my look-gate question, asked before the full-view relay arrived), then in Red's words: "用来开这个接待室的门的钥匙是放在security的台子上，然后用来开逃生梯的门的钥匙是像是之前那样放在挂钥匙的位置不变。"

**The room today** (main, read 11-22; `Assets/Levels/Modules/Station_FrontDesk_4x4.asset`, 4 × 4 cells, 12 × 12 m):
- The start door on the south wall (StationEntrance marker, x 7.5) shuts and locks behind the player once they are 4 m in (`NO REENTRY`).
- Two archways into Level 0, no doors: north (cell 2, the opening E1; the EXIT stands 4 cells straight north of it) and west (cell 1).
- The SECURITY counter at z 7.5 faces the start door. Its transaction top (y 1.07) carries the register book (x 9.55) and the tent card (x 10.2).
- The stair key hangs on the key-switch plate (KeySpot marker, x 10.23, y 1.42), lit by the TV (north wall, x 9.35).
- The placard hangs on the north wall (Placard marker, x 5.5, centre 1.56 m), left of E1, in the first sightline from the start door.
- Its close-up is shipped: `E  ·  READ PLAN` (`FrontRoomsInspectCatalog.cs:22`), T shows the text, E or S goes back, touch USE; the game pauses (A07). The use reach is 2.4 m (`FrontRooms3DGame.cs:412`).

**The design.**
1. **Two keys, two jobs.**
   - **Door key (new):** on the counter's transaction top beside the register book, on the visitor's side, lit and readable from the start door. It opens the reception's doors. Its tag words are 叙事's (placeholder `LOBBY DOORS`).
   - **Stair key:** unchanged. It stays on its hook on the key-switch plate, lit by the TV, and opens the EXIT; its take still kills the TV (§4.7). The read gate never touches it.
2. **The reception's ways out become doors.** Both archways become doors on one lock, and the door key unlocks both at once, so the room keeps its two exits once open (station rule: no pocket).
   - Each door has a narrow wired-glass vision panel (a 1990 fire door), so the lit EXIT stays in view through E1 and the lock is still met before the key (R5). The panel cannot be broken into a passage.
   - There is no other way out: the start door stays `NO REENTRY` and the room has no window.
   - Body doors (1C): USE unlocks with the key, then walking in opens. The first door the player pushes is now in a safe room, which teaches D4's legend at once.
   - At the unlock the door key stays in the lock and leaves the key panel.
3. **The read gate sits on the door key, not on the doors.** A padlocked door must open for a player who holds its key: one lock, one key is the placard's own grammar, and a door that refuses its key-holder reads as a broken rule. So:
   - before the read, aiming at the door key shows `READ THE EVACUATION PLAN` where `E  ·  TAKE KEY` would be. It is a crosshair prompt like every verb (§0), so nothing pops up;
   - the tent card beside the key states the visitor rule in the world (a Floor 1 variant; words 叙事, print 平面视觉);
   - the locked doors say where the key is (placeholder `LOCKED  ·  KEY AT SECURITY DESK`).
4. **What counts as read (D1, decided by Red on 11-22 at about 15:00 in 总控's chat, relayed by 总控: "特写累计 5 秒").** The placard's close-up is open for 5 s in all, in any of its views (the plan, the full view, T's text).
   - It is counted in real time, because the close-up pauses the game. Visits add up, and there is no countdown on screen.
   - Once 5 s are in, the key's prompt turns to `E  ·  TAKE KEY`.
   - The player can tell the read counted without a countdown: a cue that grows from an existing element of the close-up (a proposal for the close-up's owner and 交互设计), never a chime.
   - **Not chosen as the rule: the look gate** (the button Red clicked first): facing the placard within 2.4 m for 2 s. It is weak, because the placard faces the start door in the first sightline, so walking in can fill the 2 s without reading, and at 2.4 m the four lines are small.
   - The map worker keeps the look only as a build fallback until the close-up's count (RG4) is wired, so the gate never deadlocks. Once RG4 is in, a look alone must never open the gate (a combined-test line).
   - My answer of 11-22 that the full view breaks "no pop-ups" was wrong. The full view is the shipped close-up (Red 10-30: square on, one more tap shows the content alone). The player opens it with E, and §0's rule is about text cards that appear by themselves.
5. **A40 re-anchored.** The onboarding fallback (180 s, `FrontRooms3DGame.cs:1608` `StationFallbackClock`, today from the start door's shut) counts from the reception doors' unlock. No hunter is out while the player is still shut in the reception (Red, 10-30: "最开始的阶段应该是玩家开始熟悉游戏的阶段"). The 150-cell count is unchanged.
6. **How often (D3, decided by Red on 11-22 in the 教程设计 chat: "每次启动一次"): once per launch.** The first run after the game starts needs the read; later runs in the same launch keep the door key free, while the tent card and the plan stay. For a playtest, quitting and relaunching between testers resets it.
   - **Not chosen: every run.** Strict, but a returning player would reread after every catch.
   - **Not chosen: once per device.** Smoothest, but a second playtester on the same Mac would skip it unless the moderator reset it.
7. **Parity.** The same close-up and prompts on desktop (E), touch (USE) and pad.
8. **Tools.** The autopilot and the touch playtest driver do the read (close-up 5 s) and the take. Relay baselines and other bots can switch the gate off (`-readGateOff`; a profile flag, Floor 1's first room only).
9. **Events CSV (PT1).** `read plan` (opened; counted at 5 s), `tried key before read`, `took door key`, `tried reception locked`, `reception unlocked`.
10. **How the player finds the door key** (for 游戏视觉's two-key design, asked 11-22; workflow wf_8cf0eef1-82f):
    - **Staging and light only.** No outline, glow, sparkle, beacon or HUD marker: cues are never a radar, and nothing pops up. No camera move either. The player keeps the camera; the only camera moves are close-ups the player opens (`E  ·  READ PLAN`, the key's hand-off close-up).
    - **Sightline.** The key lies flat on the counter's transaction top (y 1.07) beside the register book, on the visitor's side. The counter faces the start door, so the key is in the first sightline, about 7.5 m away. From there it must read as a key, by silhouette and by contrast with the counter top.
    - **Light.** The counter top sits in a pool of the room's own light, with no new small lamp (station rule: small lamps stay dark). The stair key keeps its own light, the TV's cold spill (G5).
    - **Never confused.** The two keys differ in posture (door key flat on the counter, stair key hanging on its hook on the key-switch plate), in fob and tag, and in the colour of the light on them. 游戏视觉 designs the look.
    - **Prompts.** Crosshair only, from one predicate (`computer_ui/30_crosshair_grammar.md` §1). A lying key shows `E  ·  TAKE KEY` and never the EXAMINE eye (`FrontRoomsInteractableKit.Key.cs:9`, DECISIONS #18).
      - Before the read: the line `READ THE EVACUATION PLAN`, no eye, and E is swallowed. This adds no new refusal vocabulary; 系统设计 adds the row to the grammar.
      - After the read: `E  ·  TAKE KEY`.
      - At the take: the hand-off close-up shows the tag (`FrontRoomsShots/FrontRoomsDoorShot.cs`). The first take of each key in a run gets it, so the stair key keeps its close-up when the door key came first.
    - **The world says why.** The tent card beside the key gives the visitor rule, and the locked reception doors point at the desk (`LOCKED  ·  KEY AT SECURITY DESK`).
    - **Order.** Read the plan, take the door key, open the reception doors. The stair key can be taken any time in the room (it is not gated), and the EXIT needs it. The order is not "door key, then read, then door".

**A first-timer's minute** (SP):

| # | What the player does and meets | What it teaches |
|---|---|---|
| 1 | Through the start door, which shuts behind. Ahead: the SECURITY counter with a key on it, the TV playing, the plan on the north wall, two shut doors; through E1's panel, the lit EXIT sign | This room is the start; there is a way out, and it is shut |
| 2 | Tries a door: the locked rattle, the padlock, `LOCKED  ·  KEY AT SECURITY DESK` | Lock before key (R5) |
| 3 | At the counter, aims at the key: `READ THE EVACUATION PLAN`; the tent card says why | Reading is part of getting in, and the rule is the building's |
| 4 | At the plan: `E  ·  READ PLAN`, the close-up, the four lines and the floor number; after 5 s the read has counted | L1, L2, L4–L6 (§5.2), now surely read |
| 5 | Takes the door key: the hand-off close-up shows its tag | Keys open named doors |
| 6 | Unlocks a door (`E  ·  UNLOCK`) and walks into it: it opens | The door lesson (D4) in a safe room |
| 7 | Leaves; the A40 clock starts. The stair key is on its hook if not taken yet | §3 rows 3–12, unchanged |

**Owners** (asks RG1–RG9 in `20_requests.md`, "Reception gate"): 关卡设计 (the doors, the door key's spot, the gate, A40's anchor, the flag, the events), the close-up's owner (`Scripts/Rendering/Inspect`, 游戏视觉 by rule 3) with 交互设计 (open time, the read cue), 交互设计 (the touch driver), 游戏视觉 (the key, the doors and panels, the two-key panel in `FrontRoomsKeyHud.cs`), 叙事设计 (strings), 平面视觉 (the tent card), 系统设计 (record), 关卡设计调研 (baselines).

**The phone (2026-12-03).** The player's phone stores floor 1's plan at this read, and the close-up then offers the phone's input: `40_phone_teaching.md` beat 1 (PH2, PH3). The rest of the phone's teaching (warning, charger, first dock) falls on B1: same file, §3–§4.

---

## 4. Idea A: the TV beacon

### 4.1 Fiction
- **The station is the floor's attendant post.** A 1990 office floor's keys hang at the guard or reception desk. UBC 1991 and NYC LL5 make stair doors that lock and are released from a control station period-true (`stairwell/01` §0).
- The attendant is gone, but their set is still on: WTCZ-TV 61, `STAY TUNED.`, airing the Front Rooms Furniture ad (`screens/30_screen_strings.md` §1–3). (The game has shown Ad_03 with the WTCZ card since 10-22 10:03: `Assets/StreamingAssets/FrontRooms_Ad_01.mp4` sha1 8bde2101, swapped by 游戏视觉 on Red's OK in 平面视觉 · 广告's chat.)
- **Taking the stair key from the rack is an alarm condition**, in EGRESS terms: a device trips, and the panel sends its responder to that device, never to you (`relay_pursuit/30_narrative.md` §1). The TV dies because the panel drops the station's non-emergency circuit.
- **No new fiction is invented beyond the station.** Station, set, ad and panel already exist in the canon.

### 4.2 The room (Level Designer modules)
- **Two modules** (ESTIMATE 2–3 cells a side, Standard height):
  - **Station · Waiting** (Level 0 theme): two short rows of chairs facing a TV on a rolling stand; a reception counter; the key rack on the wall behind it.
  - **Station · Desk** (Office theme): a guard desk with the TV on its end; a desk lamp; the key rack beside it.
- **Floor 1's first room (amended 10-22):** a third variant, **Station · Front Desk**, the building's front desk at the main entrance, with **its own wall design, distinct from Level 0** (Red, 游戏视觉 chat 15:14). It needs a new module theme and a seam rule where it meets Level 0 (`LEVEL_MODULE_SPEC.md`, 关卡设计; kit and look, 游戏视觉). Fiction and strings: `station/NOTE_1022_first_room_narrative.md`, `narrative/40` §9. Floor 2+ keep the two modules above.
- **Kits that exist:** `Kit_CRTTV` (screen anchor), `Kit_KeyHookBoard` ("key rack", A09), `Kit_KeyRing`, `Kit_KeyTag_*`, `Kit_TableLampPleated`, the chair and desk kits.
- **One KeySpot marker** on the rack (host: the rack); everything else is ordinary props.
- **Lamps.** The TV side's lamps are Dim or Off in the module (Level Designer lamp modes), so the TV's light is the brightest thing in the room (L4D's single focal light, Rogers' squint test). **At least two Steady lamps (not Dim) on the entrance side** (changed 10-22). W1 needs ≥ 2 live lamps in the player's room set, a dip on a Dim lamp barely shows, and the ballast groan is not built yet. The TV corner stays Dim or Off, so the set is still the focal light near it.
- **Doors.** Modules cannot author doors (the map makes them). Not needed: the sound path and the light spill work through arches and open edges.

### 4.3 Placement (map side; rules for 关卡设计)
- **One station per floor.** It keeps its room through revisit shifts, as keys do.
- **Floor 1 (amended 10-22, Red's option 1):** **the station is the first room**: **the first map room behind the start door** (关卡设计's working pick (b), `station/NOTE_1022_first_room_map.md` §3; confirmed in `station/61_*`). It must be **map, not a reserved start area** (a forced station stamp tested in `MapRootFor`), because the hunter is sent to it, the beacon field and the take's Noise are seeded in it, and the player can walk back to read the plate. The EXIT is **3–6 cells of walking from the station's doorway and visible through it** (a straight sight line to the lit sign). C24's 14–18-cell band does not apply on Floor 1. The beacon field still runs (the station is the source), but on Floor 1 it is near-field.
  - Superseded: "2–6 cells past the EXIT, EXIT at 14–18 cells" (the path-A/path-B cycle). Lock before key now comes from the sight line instead (R5).
  - Start geometry constraints: `station/NOTE_1022_first_room_map.md` (关卡设计).
- **Floor 2 on:** 10–20 cells of walking from the stairwell arrival, off the shortest route to the EXIT (a branch), so the floor makes you explore.
- **Never in a Tall zone.** Reachable without glass and without keys: L5's key check, with the station as "the key".
- **Not within 6 cells of the EXIT on Floor 2+,** so the two landmarks do not compete (R10).

### 4.4 Only one TV plays
- Red's rule: until the key is taken, the station's room is the only room with a TV playing (sound and light).
- **Desk monitors** (I6, today all playing the ad silently): they show a **still, dim office screen** instead. Since 10-22 (平面视觉 · 广告's v2, after 信息设计's review against `computer_ui/20_design.md` §3.5 / AT-T19) that is a **dark field with one still block cursor, or a blanked field, with no text**: `desk_cursor`, `desk_cursor_low`, `desk_blank` in `Tools/screens/out/still_desk/` (README there). The old text frames (`C:\>_`, `PLAN SHEET A-3 OF 4`, `SYSTEM IDLE / OCCUPANT LOAD 1`) are superseded: body-size text faked a READ terminal. Optional glance frames stay empty until 叙事设计 signs era-checked words. Nothing moves on them, and they make no sound.
- **The title corridor TV** keeps the ad and gains sound (step 0). It is gone once the start rooms are destroyed.
- **After the key:** the station TV is off for good. Desk monitors stay still. A new floor brings a new station TV.
- **So T3 retires I6 in the maze.** The desk monitors never play the ad there again (Red approved I6 on 10-14, A05). The ad stays on the title corridor TV and on each floor's station TV. The alternative is desk monitors that resume the silent ad after the take; I do not recommend it, because moving pictures across the floor right after the take would read as "another TV".

### 4.5 The sound

**Content.**
- One WTCZ loop matched to the 16 s ad: the station ident, then the FRONT ROOMS jingle.
- Neither ad file has an audio track (P9), so the loop is new.
- 平面视觉 · 广告 already made an original, synthesised jingle (120 BPM, cuts on the beat), an ident and CRT set sounds for the promo, with nothing downloaded (`Tools/screens/promo_audio.py`). That is the starting material.
- Mix it so the tune survives a low-pass: a strong bass line and kick for far away; a mid-range hook (whistle, organ or voice) that turns clear near.
- **No bell, glockenspiel or chime timbres**, because the lock-on chime must stay the only tonal chime in the game (RELAY §9.4).

**Distance from the path, not the straight line.**
- **A beacon field seeded at the TV's cell**, the same machinery as C24's field seeded at the EXIT door. It reaches about 90 m (SP), so the TV is audible from the stairwell arrival on Floor 2+ (station 10–20 cells of walking away, §4.3). On Floor 1 the player starts in the room, so the field is near-field there.
  - The player-rooted 45 m field the Relay's hearing uses (`FrontRoomsMapPathField`) is too short for this.
  - The field changes only with the station, built topology or an opening state, so it is not rebuilt per frame.
- **From the player's cell it gives:**
  - path distance P;
  - the number of shut doors on the path (hearing's rule: 9 m per shut opening);
  - the next cell toward the TV.
- **It treats glass as impassable,** as C24's route does, so the sound never seems to come through a window.
- **Beyond the built map:** use the nearest built border doorway that lowers the distance, as C24 does.

| Band | P | Gain vs in-room | Low-pass | Reverb | What you hear |
|---|---|---|---|---|---|
| In the room, or in sight ≤ 6 m | ≤ 6 m | 0 dB | none; the set's 15.7 kHz whine faintly within 2 m | dry | words, tune, the set's hum |
| Next room | 6–15 m | −6 to −12 dB | 6 → 2.5 kHz | some | the tune; words blurred |
| Two rooms away | 15–30 m | −12 to −20 dB | 2.5 kHz → 800 Hz | more | rhythm and bass; no words |
| Far | 30–60 m | −20 to −28 dB | 800 → 350 Hz | mostly wet | a thump through the walls |
| Very far | 60–90 m | −28 to −32 dB | 250 Hz | wet | barely there: "a TV somewhere" |
| Beyond the field | > 90 m | silent | — | — | — |

All values are SP. 声音设计 sets the absolute level against the room tone; the far bands must stay audible over the HumBed.

**Per shut door on the path:** −5 dB and the cut-off × 0.6 (SP). A wall loses about 6 dB per doubling of frequency (mass law, `01` T17), so a door is a low-pass, not just a volume step. Parameters slew over 0.5 s, so **opening a door audibly "opens" the sound**: a state change the player feels.

**Where the sound comes from.**
- In the room or in sight: the TV itself.
- Otherwise: **the doorway the sound leaks through**. That is the first opening on the path from the player's room toward the TV: follow the beacon field's next-cell links from the player's cell until the path leaves the player's room set. When that doorway changes, the position crossfades over 0.3–0.5 s.
- This is how TLOU, Rainbow Six Siege and Wwise portals let a sound lead the player through rooms (`01` T2, T14, T15).

**Mix priority.**
- The beacon ducks −6 dB under every Relay cue: the W1 ballast groan, W2 steps and hum, the lock-on chime.
- It ducks −12 dB during a chase.
- It pauses with the game (Esc, EXAMINE).
- **A warning is never masked by the beacon.**

**Accessibility.**
- Captions (an assist, off by default):
  - `[TV, muffled]` with AHEAD / LEFT / RIGHT / BEHIND from the doorway position, at most once per 20 s;
  - `[TV]` in the room;
  - `[TV switches off]`.
- The "Visual sound cues" assist (P3) may show the beacon like a stage-2 cue.

**Phones.** Phone speakers lose the bass that carries the far bands. Behind `FrontRoomsHandheld.Active` only, raise the far bands' cut-off floor to about 600 Hz and their gain by about 4 dB (SP). Desktop is unchanged (COMMON rule 5).

**It is not a noise source.**
- The Relay never hears the TV.
- The TV does not mask the player's steps.
- The beacon's only cost is the key take (§6). That keeps one meaning per cue (C09's reasoning).

### 4.6 The light
- One light at the screen. Its colour is the video's mean colour and its intensity follows mean luminance, sampled every 0.1 s and low-passed (τ 0.12 s, SP). Range about 6 m.
- Soft shadows of the chairs on the desktop tier (highest spec, COMMON rule 6); shadows off on WebGL.
- **Photosafety.** No more than 3 luminance swings of 10 % or more per second (WCAG 2.3.1, as RELAY §9.5). With Reduce flashing, τ 0.5 s.
- The spill through the doorway is the beacon's short-range visual. In a lit corridor it reads as a moving cold glow in one doorway.
- **Accepted 10-22 (station critic, `research/station/50_critic_fixes.md` §7a):** the spill runs along the doorway's axis so the player sees it from outside the room, before entering. 游戏视觉 places the set and light for that.

### 4.7 The take
1. **E · TAKE KEY** (desktop look + E, C14). **Phones (since 10-22 16:4x):** look + USE (TAKE), or a tap on the key or within 22 pt of it. Walking over a key no longer takes it on any platform (`KeyPickupNeedsE` true everywhere; 关卡设计 Game fc76109d), so the take is always a deliberate act.
2. **First key of the run:** the EXAMINE hand-off (C18) shows the tag.
3. **+0.4 s:** the picture collapses to a bright dot that fades (0.6 s); the power-off zip; silence. The room light drops to its dim lamps.
4. **No panel tick.** RELAY §6: a device call plays the device's own sound instead of the CALLED tick. Here the device is the station, and its sound is the dying set (step 3). (Changed 10-22 after 系统设计's review.)
5. **The HUD key panel** shows the key (HUD B family, already designed).
- **Accepted 10-22 (station critic §7b):** at the moment of the take, the frame's subject is the light on the key, not the TV picture. The picture's collapse (step 3, +0.4 s) follows it.
6. **The hunter is sent to the station** (§6).
- **Same on every floor**, so the rule stays true: taking the station key always calls it to the station.

**The warning plate over the rack (decided 2026-10-22 by 教程设计, at 叙事设计's request).**
- 叙事's plate (`research/station/01_research.md` §6), **wording settled 10-22:** `STAIR KEY` / `SILENT ALARM: REMOVAL SIGNALS PANEL`. The first draft was `ALARMED: REMOVAL SOUNDS ALARM AT PANEL`; it was changed because it could read as "a bell will ring here".
- **Decision: keep the plate, on the close-reading layer only.**
  - It is readable from about 1 m or in EXAMINE (E · READ on the plate), and **not legible from the counter or from where the player first sees the rack**.
  - The first-time player who walks up and presses E still gets the cause and effect in one frame (R7).
  - The careful reader is told the truth before the take, which keeps the beat fair and EGRESS-honest: the building is honest about itself and blind to the hunter.
- **The plate stays after the take.** A player who wonders "what did I do?" can walk back and read it, so the effect is explained after the fact as well as before. The conduit from the plate to the annunciator (`station/30_look.md` §4.3) says "this key is wired" without words, at any distance.
- **Constraints:**
  - The plate's EXAMINE aim box must not take the aim from the key: aiming at the key always gives E · TAKE KEY.
  - Type size is 平面视觉's call, against the EXAMINE readability rule (`inspect/10_design.md` §3.4), so it reads in the close-up and not at walk-up distance.
  - The words are 叙事's. `SILENT ALARM` tells the reader that nothing rings here and that the panel is told, which matches the take beat: the set dies and the dispatch is silent.
  - Same on every floor: the plate never glows, never tells the hunter's position and never changes.
- **Rejected:** the pure surprise (no plate). It is less fair, and it leaves nothing to explain the dispatch afterwards. A plate legible from the counter was rejected too, because it turns the first take into "I knew".

### 4.8 Rules check (beacon)

| Rule | How the beacon keeps it |
|---|---|
| Never a radar | It marks a fixed room and never reads the Relay |
| No cue points at glass | Its path field treats glass as impassable; its doorway position is never a window |
| Darkness is never cover | The station's dim lamps are décor; nothing implies hiding |
| No Relay state on the HUD | None |
| Photosafety | §4.6 limits; Reduce flashing |
| Era lock 1990, no brands | CRT set, WTCZ (fictional call sign; it replaced WXRM on 10-22 because WXRM-LP is a real licensed LPFM station, FCC facility 197239; `screens/30_screen_strings.md` v2.1, rule 11), Front Rooms Furniture, synthesised jingle |
| Audio contract | FMOD events only; `FrontRoomsScreenVideo` keeps `audioOutputMode None` |
| The only tonal chime | No chime timbres in the jingle |
| Artlist | Not used (P8 is synthesised) |

---

## 5. Idea B: the evacuation plan as the rule sheet

**Owner of the sheet's design: 平面视觉** (the tutorial-placard session).
- It made three options on 10-22, with layouts, type, legibility and guarantees: `research/placard/50_tutorial_placard.md`, Figma `3459:7280`, VL332.
- **Red picks the sheet there** (its four calls, TP04). This section does not ask Red again. **Picked 2026-10-22: sheet A** (Red in 平面视觉's chat: "A 先上"), shipping as drawn; Phase 0 art is `sheetA_phase0/`, Option A art is `sheetA/`.
- It says what the tutorial needs from the sheet and how that fits 平面视觉's T1–T10. Where we differ, §5.2 says so.

### 5.1 The current placard (art v3) against today's game

| Part | What it tells the player | What the game does | Verdict |
|---|---|---|---|
| `EVACUATION PLAN` | A real plan | — | Keep |
| `YOU ARE HERE` inside the start room | You are in that room | The reader stands **outside** it, on the map side. The start rooms are destroyed once the door shuts | Misleading. Also against NYC LL5 (1973), which asks the diagram to show **where it is posted** (placard `10_spec.md` S13). **Move the dot to the posting spot and turn the plan to the reader** (平面视觉's rule 2, ISO 23601) |
| The start door labelled `EXIT`, with the dashed red route to it | The way out is the door you came through | That door shut and locked behind you. After C22 the EXIT is a stair 14–22 cells away | **Wrong after C22.** The start door becomes `NO RE-ENTRY` (平面视觉's rule 1); the route leads to the stair, labelled EXIT |
| Match line, `SEE SHEET A-3` | The rest is not on this sheet | True: the floor is generated, and the walls' stamp is A-3 | Keep: it honestly explains a partial plan |
| Column grid, north arrow, scale | Period detail | — | Keep |
| Glow legend `IN POWER FAILURE`: `WAY ON` / `EXIT` / `NO EXIT` | The wallpaper points the way in the dark | The wall arrows (W6) are CLONE_ONLY, not in main (N4) | A promise the game cannot keep yet. **Keep it only in a build that ships W6;** until then print it without the glow, or drop it (D17 kill switch) |
| Footer `WALK, DO NOT RUN.` / `CLOSE DOORS BEHIND YOU.` | Walk; shut doors | Sprint steps are a 26 m noise and walking is silent at T1. A shut door adds 9 m to its hearing path and stops a wander. On v1, shutting a door is itself a 14 m noise | True enough, and v2's lesson. Keep, merged into the instructions |
| Title block `LEVEL 0` · `SHEET A-2 OF 4` · `PRINTED 11/89` | Which floor | Floors exist after C22 | **Make it the floor**: `LEVEL 0`, then `B1`, `B2`, … (C28, decided 10-22); each stairwell copy carries its own. Date `PRINTED 11/89` since 10-22 (叙事 `40` §3, live-clock rule: printed dates ≤ 1989; the shipped v3 placard keeps 03/90 until replaced) |
| (missing) the key, the station, the lamps | — | W1 is live; keys are about to matter | **Add** |

### 5.2 What the plan must teach (contract for 平面视觉 and 叙事)

**How 平面视觉's T1–T10 (`50` §1) fit this proposal.**
- They cover L1–L7 and L10 already.
- Under Option A, three of their rows tighten:
  - **`50`'s T3 / G4 / A1:** the locked door on the route **is the EXIT door itself**, and **one floor key** opens it, not a zone key. Their A1 ("the EXIT sits behind at least one locked door whose key hangs in a TV room") always holds.
  - **`50`'s T4 / A2:** **one TV room per floor**, not one per zone.
  - **`50`'s T6 / G5:** print a signal only when it is live. Today that is the lamps (W1) only. Steps (W2) and the chime (W3) join when 声音设计 delivers them.
- **One string to settle with 叙事:** the DRAFT `CHIME: IT HAS SEEN YOU. RUN.` breaks the existing writing rule "never RUN or HIDE" (`screens/30_screen_strings.md` §5) and sits next to `WALK, DO NOT RUN`. W3 is not live, so the row is cut for now anyway (G5).

**The minimum the tutorial needs from any option:** at most four short imperatives plus a progress number (The Exit 8 pattern, `01` §5). Then:

1. **Plan.**
   - `YOU ARE HERE` at the posting spot: on Floor 1 at the desk in the first room, the same spot as the legend's `SECURITY DESK (KEY)` (`narrative/40` §9); on the stairwell copies, by the far door. (Interim Phase 0 sheet: beside the start door, with G1; 20_requests M2 note.)
   - The start door labelled `NO REENTRY` (signed, `narrative/40` §3).
   - A short dashed route from the desk to the stair (sheet A, not to scale).
   - At the far end, the **stair** symbol labelled EXIT.
2. **Legend.**
   - STAIR (EXIT).
   - The attendant station (a desk-and-TV pictogram with a key).
   - YOU ARE HERE.
   - Plus the glow rows only with W6 (§5.1).
3. **Instructions, four lines.** Exact wording is 叙事's; these are placeholders:
   1. `WALK. DO NOT RUN.` (L4)
   2. `CLOSE DOORS BEHIND YOU.` (L5)
   3. `IF THE LIGHTS DIM, LEAVE THE AREA.` (L6: tells you something is near, not where)
   4. `STAIR DOORS ARE LOCKED. KEY AT ATTENDANT STATION.` (L1 + L2)
4. **Progress number.** `LEVEL` = the floor, also painted in the stairwell.

**Writing rules** (from RELAY §9.4 and `screens/30` §5):
- never `RUN` or `HIDE`;
- nothing that implies darkness hides you;
- never the word "relay";
- no live threat information.

**Decided (Red, 2026-10-22 12:15 in 叙事设计's chat: "全部按推荐（Q1–Q7、照片下载、LOBBY 改名）"; strings `research/narrative/40_floors_exit_tutorial_strings.md` v1.1 §3):**
- **A fine-print line, not numbered:** `ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.` The four lines are unchanged.
  - It names the role only; the warden is never drawn.
  - It adds one lesson: the hunter checks every room, so hiding in one is no plan (it searches rooms, MAP_GENERATION §5).
  - 平面视觉 regenerates sheet A and the Phase 0 sheet.
- **Floors:** `LEVEL 0`, then `B1`, `B2`, … (C28) on the placard's title block, the stairs, the HUD and CAUGHT. Every "LEVEL n" / "floor number" in this doc means that sequence.
- **CAUGHT** gets `OCCUPANT ACCOUNTED FOR` under it.

### 5.3 Where and how it is read
- **Mount (amended 10-22): in the first room, in the first sightline after control returns,** with `YOU ARE HERE` at the desk (`narrative/40` §9). 平面视觉 redraws the route and the mount. A turned plan still needs one fixed mount for the dot to be true. Superseded: G1's P1 west of the start door.
  - Superseded: P1 west of the start door (G1) and the earlier P2, except as the interim Phase 0 mount (G1 + the Phase 0 sheet in one landing, until the first room lands; 20_requests M2 note). The final mount is one fixed wall of the first room, near the desk, facing the way in, the same wall on every seed, with the EXIT's side fixed by the stamp (`station/NOTE_1022_first_room_placard.md`). If the stamp cannot fix that side, Floor 1 needs sheet C's run-time sheet (Phase 2).
- **It is lit:** the start group's lamps are forced on once the door shuts (`20_level_design_phosphor.md` §4).
- **EXAMINE** (E · READ, the look-eye) frames it and pauses the game (A07). Reading is safe here because the hunter is not out yet on Floor 1. On later floors the stairwell copy is inside the safe stairwell.

### 5.4 Repeats
- **A copy hangs on each stairwell landing:** the next floor's sheet, with its LEVEL number. One prop, one art swap (D17). Every floor starts with the rules.
- **Later (Phase 2), a station plan** beside the key rack: `YOU ARE HERE` at the station and a block plan of the floor's zones with the STAIR marked.
  - Zones and borders survive revisit shifts (MAP_GENERATION "Revisits shift"), so a zone-level plan stays true.
  - It answers "where now?" right after the key: Silent Hill 2's and RE2's room maps (`01` §5).
  - Cost: a texture drawn at run time.

### 5.5 Phase 0 can ship first
The prop takes new art of the same size with no mesh or code change (D17). So the plan's fixes can land before any of §4:
- the dot;
- the EXIT;
- the floor number;
- the four lines;
- the glow legend held back.

Until the EXIT is locked, line 4 must read without the key (for example `EXIT BY STAIR`), and the key line joins once Option A lands.

---

## 6. The first encounter with the hunter

| | **E1 · Sent by the key (recommended)** | E2 · Seen on a monitor first (later) | E3 · Today's timing |
|---|---|---|---|
| When it comes | Floor 1: not sent until the station key is taken (fallback 150 s, or a third zone). Floors 2+: out as today; every key take sends it to the station | As E1, plus a one-time black-and-white security monitor at the station that shows it crossing a corridor for a few seconds before the take | Released 3 s after the start door shuts, 9–15 cells away |
| What the player learns first | The rules (placard), the goal (TV, key, stair), then **lamps dip → it is near** | Its look and gait, safely | Often nothing: round-two runs ended at about 165 s |
| Research | Alien: Isolation holds the hunter back and unlocks its behaviours in stages; RE2's Mr. X comes after a build; hear it before you see it (`01` §2) | Evil Within watches the butcher first; RE7's tapes (`01` T26, T38) | Outlast's early scare (but Outlast has a goal first) |
| Cost, ESTIMATE | Map 0.5–1 d on v1 (the key take is a large noise at the station; Floor 1 release gate) | +1.5–2 d (render-texture camera, monitor look); the hunter's look must be final; one-time only, or it becomes a radar | 0 |

**E1 in detail (Floor 1).**
- **The send (C32, Red 2026-10-22 in 系统设计's chat: "C32 选 1：第 1 层第一次派怪物改到拿钥匙后 1 秒、在 22–30 m 处出现").** Floor 1's first send only:
  - **when the player has left the first room** (amended 10-22 by Red's option 1; was "1 s after the take"): when the player's cell first leaves the first room's cells (through any opening; the start door's 4 m shut never counts) and they are **2 cells out** (N = 2, with the key already taken; Red, 游戏视觉 chat 21:11: "N = 2，留钥匙条件"). It arrives out of sight at **22–30 m of walking from the player**, just inside stage 1;
  - on the station's **far side from the EXIT**, in map cells reached through the first room's second opening (G2), never through the start side and never inside the first room, never within 2 cells of the walk from the doorway to the EXIT, at a Relay entry if a module has one. M4 places the stamp so that such cells exist at 22–30 m on every seed;
  - its first leg walks to the station: a Hunt, at hunt speed, never a chase.
  - If no cell qualifies, 关卡设计's fallback ladder applies: 18–34 m, then ≥ 14 cells; M8 logs which rung was used.
  - On v1 this is the existing Noise → Hunt with an unlimited radius at the station. On v2 it is a device call (B2 director, L2 devices).
  - Recorded as systems.json 2026-10-22v (RELAY decisions block).
- **Floor 2+** keeps v2's Arrive rule: ≥ 14 cells (42 m) from the player (RELAY §5).
- **Why not 42 m on Floor 1** (found 10-22 by 叙事设计 via 系统设计). From ≥ 42 m, sent 3 s after the take, the hunter (2.6 m/s) never closes on a prompt player walking to the EXIT (3.2 m/s). The walk back plus the unlock takes about 3.5–7.5 s, so the first burst would come after the player has left, and from the far side it never comes at all.
- **The first approach is announced.** On Floor 1 the first burst lands on the walk from the first room's doorway to the EXIT, as soon as the send arrives just inside stage 1 (C32's 22–30 m, retimed by A26), on the lamps of the player's room set on that walk (≥ 2 live lamps there, M4). The distance then grows as the player walks on: "lamps dip → it's near → I keep going → I'm safe". If the player stays in the first room until the 150 s fallback, the burst lands in the station on its ≥ 2 Steady lamps (§4.2).
- **Rejected alternatives:** a station farther past the EXIT (the gap still never closes); W1 taught by the placard only (breaks R2); a scripted burst (lamps would lie).
- **First-approach grace (Floor 1 only; v1 bridge).** Its first chase cannot start until the player has had at least one W1 burst, unless they are within 6 m.
  - It is invisible, and the same idea as v2's G3 gate (warnings first).
  - Alien: Isolation's early, limited behaviours are the precedent (`01` T8).
  - Off on Floor 2+.
- **If they linger** they meet the full ladder: lamps, then steps (W2, when delivered), then sight, then chase. The first catch is earned.

**No cutscene.** The camera stays with the player (`01` §6). The hunter is introduced by its warnings and then its body, in play.

---

## 7. What changes after the key

| | Before the take | After the take |
|---|---|---|
| Station TV | Plays, sound and light; the only moving screen on the floor | Off for good: collapse, zip, silence |
| Hunter | Floor 1: not sent. Floor 2+: out | Sent to the station (Floor 1: once the player has left the first room, A26; §6); staged warnings as it nears |
| EXIT | Locked (rattle, padlock) | E · UNLOCK opens it (head-dip shot, LIVE) |
| HUD | — | Key panel shows the key |
| Route (C24 / W6, when built) | Points at the station (reads the beacon's station field; A20) | Points at the EXIT |
| Desk monitors | Still screens | Still screens |
| Floor end | — | Through the EXIT, the door locks behind; stairwell; next floor |

On Floor 1 the EXIT is in view from the station's doorway (amended 10-22), so the route after the take is short and cannot pull against the beacon.

**Floor 2+: settled by A20 (Red, 2026-10-22, in 系统设计's chat: "选 1：拿钥匙前箭头指向值班台，拿到后指向 EXIT").**
- The W6 wall arrows turn at stages 1–2 whenever the hunter nears (RELAY §9.6), and on Floor 2+ it is out before the take.
- So before the take, the arrows would point at the locked EXIT while the beacon pulls toward a station ≥ 6 cells off that route. That breaks R10.
- **The fix (A20, amends C24; systems.json 2026-10-22g, RELAY §9.6):** before the take, the calm route reads the beacon's station field (M5); after the take, the EXIT field. So the arrows and the beacon never pull two ways.
- W6 is not in main yet, so nothing conflicts today.

---

## 8. Later floors and escalation

- **The loop is the same on every floor:** placard, beacon, key, call, stair. What escalates is the hunter (tiers, as decided) and the distance (stations farther from Floor 2).
- **From Floor 2, locked interior doors** (C15's about 1 in 3) can return, opened by the floor key. Before the key they shape the route; after it the floor opens up. **Floor 1 has none.**
- **The beacon never lies.**
  - EGRESS forges FLOW marks from tier 4, but the beacon is the tutorial's anchor and keeps its meaning.
  - Recommendation: no fake TVs, no TV that plays after its key is gone.
- Tiers make the hunter better, never the hints fewer (RELAY §9.6).

---

## 9. What goes

- **The 9 s text card** "Shift to sprint. About 5 seconds, and it hears every step." (`CalmHint`).
  - Placard line 1 carries the lesson (the run part on every platform; on phones the silent slow gait is taught by X2's legend entry, since a phone walk is heard).
  - The controls move to the title screen and the pause card, as one small legend: WASD · MOUSE · SHIFT · E (current wording: `20_requests.md` M1 status, `placard/50_tutorial_placard.md` §11).
  - The touch hints are 交互设计's call.
- **The placard's start-door EXIT** (§5.1).
- **Any `Flash()` text that gives direction.** Verb feedback such as "GLASS BROKEN / WALK INTO THE FRAME" is a verb hint, not direction, so it can stay.

---

## 10. How we will know it works (next playtest)

**Superseded by `30_playtest_plan.md` §6** (2026-10-30): the same measures, updated for A40, plus arrows, trust and the beacon on B floors.

| Measure | Target | Today |
|---|---|---|
| Can name the goal after Floor 1, unprompted | ≥ 7 of 9 | 1 of 9 |
| Reach the EXIT within 60 s (SP) of the take (Floor 1; amended 10-22, the station is the first room) | ≥ 70 % | — |
| Unlock the EXIT on the first try (Floor 1) | ≥ 80 % (SP) | — |
| Open the placard (EXAMINE) on Floor 1 | ≥ 50 % | — |
| Clear Floor 1 on the first run | ≥ 60 % | — |
| First catch comes after at least one W1 burst | ≥ 90 % | — |
| Can say what dipping lamps mean after the run | ≥ 5 of 9 | — |
| Ever confuse the TV with the hunter's sounds | 0 | — |
| Phones only (L4): can say that a slow creep is unheard and a walk is heard, after the run *(DRAFT, added 10-22 by 总控 after the X2 review; 交互设计's X2 log can time the first deliberate creep after the first release)* | ≥ 5 of the phone players | — |

关卡设计's autopilot report can log the timed ones (Space → take, take → leaving the first room, leaving → EXIT, take → unlock, EXIT tried before the take, EXAMINE opened, the send's ladder rung and N).

---

## 11. Phases (all after the Alpha)

| Phase | What | Needs |
|---|---|---|
| 0 | The new placard sheet (平面视觉's option, Red's TP04 pick; §5.5); drop the `CalmHint` card; controls on title and pause | 平面视觉, 叙事, 游戏视觉 (pack), 关卡设计 (HUD; the interim G1 mount with the Phase 0 sheet, G2); no new systems |
| 1 | Option A core: locked EXIT + floor key, station modules and placement, beacon sound and light, the take beat, Floor 1 send (E1), still desk screens, title TV sound. Floor 1 first room (A26): Station · Front Desk with the Post Room walls (map per-cell skin override + 游戏视觉 surface set), a forced station stamp at the start (`MapRootFor` test), the send gate on leaving the room, the placard mount in the room (final M2) | After C22's stairwell minimum (关卡设计, in progress) |
| 2 | Stairwell placard copies and floor numbers; station plan; C23 chevron signs; W6 arrows; W2 steps; CCTV glimpse (E2) if wanted | Each on its own line |

---

## 12. Decisions for Red (answered 2026-10-22: all as recommended)

| # | Question | Recommendation |
|---|---|---|
| T1 | Which option: A (the TV keeps the stair key), B (a TV per key zone) or C (Floor 1 only)? | **A** |
| T2 | First encounter: E1 (sent by the key, Floor 1 calm until then) or E3 (today's 3 s release)? | **E1** |
| T3 | Desk monitors in the maze show still office screens (this **retires the live I6 ads in the maze**; the ad stays on the title TV and the station TVs), go dark, or keep playing the ad silently? | **Still screens** |
| T4 | The placard: **not asked here.** Red picks the sheet through 平面视觉's four calls (TP04 in `placard/50_tutorial_placard.md`): option A for the next build, then C; no drawn enemy; the v3 wall legend off until W6; DRAFT strings until 叙事. This proposal fits their A and C (§5.2) | — |
| T5 | Remove the 9 s "Shift to sprint" card and put the controls on the title and pause screens? | **Yes** |
| T6 | The title corridor TV plays the ad with sound, so players learn the tune before the maze? | **Yes** |

**Answered.** Red: "全部按推荐（T1=A，T2=E1，T3 静止屏，T5 去掉文字卡，T6 标题电视带声音）" (2026-10-22, this chat). So T1 = A, T2 = E1, T3 = still screens (I6 retired in the maze), T5 = remove the card, T6 = title TV with sound.

**Because T1 = A,** two system rules change, and 系统设计 records them; Red is not asked again.
- C15: zone keys become one floor key, which opens the EXIT and any locked door on its floor; Floor 1 has no locked interior doors.
- New: "taking the station key sends the hunter to the station".

## 13. Risks

- **The beacon is missed.** Players might not notice a quiet, far sound.
  - Floor 1 cannot miss it: the player starts beside the set (R3). On Floor 2+, stack the cues: sound + the light spill along the doorway axis (§4.6) + A20's route to the station.
  - The title TV teaches the tune.
  - Measure it (§10); if missed, raise the far band.
- **It gets confused with the hunter.** Keep the families apart: broadcast music and voice vs steps, hum and the one chime. The beacon ducks under every warning. Measure it.
- **Phones.** Speaker bass loss; mitigated in §4.5.
- **The key take feels like a punishment.** It is the floor's one decision point, and it is fair: warnings first (E1), and the EXIT is close on Floor 1.
- **Scope.** Phase 1 was about 7–9 line-days across five lines (ESTIMATE, before the 10-22 first room). The Front Desk module and wall skin, the forced start stamp and the light-layer fix are not in it yet; 关卡设计 and 游戏视觉 re-estimate M4/V1. Phase 0 (the Phase 0 sheet with G1) removes the v3 sheet's wrong EXIT, now that C22 is in main.
