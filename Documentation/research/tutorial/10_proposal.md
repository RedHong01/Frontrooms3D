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
- **Gaits (L4):** **A36.** Hold Shift to go slow, Ctrl to run, otherwise walk, on the same noise rule on every platform; walking is heard at short range. "WALK, DO NOT RUN." stays true as a comparison, but "walking is silent" is not. Since 12-09 (TR4, in the game) the plan's line 1 reads "WALK SLOWLY AND QUIETLY. DO NOT RUN.", true under A36.
- **Beacon:** built, but with the station as the first room and no stations below LEVEL 0 (A35), the far muffled band is rarely heard in normal play: see `20_requests.md`, "Open after the 10-30 audit". **B-floor stations are scheduled** (Red 10-30, "排进下一批"; `20_requests.md` BS1–BS13), which is where the far band gets played.
- **Arrows (L10):** they turn only at warning stage ≥ 1 or in a chase. With A40 a prompt player sees none on Floor 1.
- **EXIT:** 4 cells straight north of the room's opening E1 (7–8 cells from the start).
- **Arrows stay honest:** Red, 2026-10-30, 教程设计 chat: "维持说实话" (C29 stands, after the teacher's note). The playtest measures trust; it does not test a lie.

**2026-11-22: the reception gate (§3a).** Red asked for a forced, unskippable read of the evacuation plan in the first room before play, and for two keys: the reception doors' key on the security desk, the stair key on its hook as before. §3a is the design. **D1 decided:** the close-up open 5 s in all (Red, 11-22 about 15:00 in 总控's chat, relayed by 总控: "特写累计 5 秒"). **D3 decided:** once per launch (Red, 11-22, 教程设计 chat: "每次启动一次"). Asks RG1–RG9 are in `20_requests.md`, "Reception gate".

**2026-12-09: the reception becomes the introduction (§3b), and a whole-game teaching review (§14).** Red (12-06, 12-09): the terminal in the reception signs the player in, says where the keys are, and is where the phone is first got; every key is in the wall key cabinet, which the terminal opens. Red also asked for a review of everything the game does not teach. §3b is the reception's order of beats. §14 is the review: every lesson, where it is taught today in the build's code, on which platforms, and the gaps ranked. Asks RT1–RT9 and the review's rows are in `20_requests.md`.

**2026-12-17: a second whole-game teaching review (§15).** Red (总控's chat): "去 review 整个我们这个游戏的 tutorialization 还有什么样的缺陷和问题，然后去对其进行 critique 以及思考能补充的 aspects". It reads the build after the 12-16/17 round (the set piece, the guarantee, Run! by floor, W7, the anomalies, hiding, forged arrows, RULES and RECORD) against Brian's 12-16 grade and the 12-06 and 12-07 playtests: what each new sign teaches or mis-teaches, which 12-09 gaps closed, and what to add (F11–F24). Asks TR14–TR29 in `20_requests.md`. Where §15 and an older section differ, §15 wins.

**2026-12-18: the floor-1 opening, one lesson per segment (§3c).** Red's round of 12-18 (via the course line) and, in this line's chat, research first (`01_research.md` §10), then "继续写方案". The room keeps only its steps (one door); the phone teaches its arrow; the raise is the terminal's sign-in; the stair key comes off the plate before the terminal releases the door; the set piece, armed at the take, teaches hiding in a reception closet. Asks OP1–OP7 in `20_requests.md`. A plan: nothing is built before Red's 批准落地 in each owner's chat.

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

*Since 2026-12-09 the key spots below (door key on the counter, stair key on the plate) are replaced by §3b: both keys hang in the wall key cabinet, which the terminal opens, and the terminal lends the phone. The read gate, the doors, D1, D3 and A40's anchor stand.*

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

## 3b. The reception, 2026-12-09: the terminal, the guard's phone, the key cabinet

**Status, 2026-12-09 at about 10:10.** 关卡设计 landed the room at 09:56 (LANDINGS; `FrontRoomsMap/FrontRoomsMapWorld.ReceptionDesk.cs`) and at about 10:05 sent the version it is building now, which takes this section's order without a cradle (Red: no cradle). Red answered Q1 in this line's chat, and 关卡设计 built the answer into its v2 staging (message of about 10:13: gate OK, landing after a code review). The beats below are that version; the Status column says what is built, being built, or asked. The first version of this section (a cradle that unlatched at sign-in, a cabinet that opened at the phone's lift) is replaced.

**Red's words.**
- 2026-12-09, this line's chat (transcript f5f861e6), answering Q1: "Q1应该是去操作电脑之后，电视机就关掉声音，以及钥匙箱子最开始是上锁的，操作电脑（在电脑里需要玩家进行交互并且操作"解锁"相关的流程之后钥匙箱子解锁玩家获得钥匙箱子，手机就在桌子上随时都可以拿"
- 2026-12-09, side chat 钥匙箱逻辑设计 (checked in its transcript 8d144557): "不应该有充电座，这个手机本质上是之前一个security留下来的，如果要是有充电座但是没办法拿走的话会导致玩家觉得很奇怪，因此只要一个手机即可。"
- 2026-12-06, side chat 交互式小电脑的游戏时机 (local_db0b8579): "这个应该和关卡设计结合，并且它应该放在接待室，作为用来登记并且offer信息的 introducing material" and "应该把所有钥匙都放在一旁的锁着钥匙的墙壁上的铁盒子里，然后操作电脑来解锁钥匙。"
- 2026-12-09, side chat 钥匙箱逻辑设计 (local_6d3db2ae): "目前我希望从关卡设计的角度来说，把所有钥匙都放在钥匙箱子里。因为现在的钥匙逻辑不是特别合理，之前我也说过可以在最开始的security放一个我们之前做的电脑，然后让电脑作为告诉玩家钥匙在哪里，以及最开始获得手机的station，否则玩家从流程航压根不知道手机是从哪来的。"
- 2026-12-09, same chat, asking for this review: "现在在游戏最开始的时候，没有一个introducing的过程，以至于玩家知道如何拿出手机，以及手机是做什么的。我的游戏需要教程设计…" (Red means the player does NOT know how to take the phone out or what it is for.)

**What it replaces.** Decision 11 of 11-22 (the door key on the counter, the stair key on the key-switch plate): both keys now hang in the wall key cabinet (`Kit_KeyCabinet_Putty`, x 11.25, z 9.9), and the terminal opens it. Also replaced: the phone carried from the first frame (`FrontRoomsPhoneBinding`; spec §1; `../narrative/97_player_phone.md` §1.8): until the guard's phone is taken the run has no phone (`FrontRoomsPhoneLink.IssueHeld`). Moved by the build: the forced read (D1, 5 s in all) now gates the terminal's sign-in instead of the door key. Unchanged: once per launch (D3), the two reception doors on one lock, A40's clock from their unlock, the events. The room, the terminal's place, the cabinet and the code are 关卡设计's, in the chat 钥匙箱逻辑设计. This section says what the room teaches, and in what order. The beats were sent to that chat on 12-09.

**What the room must teach, one thing at a time.**
1. Look + E on a thing does it (the terminal is the first verb).
2. Where the phone comes from: the last guard left it on this desk (Red).
3. How to bring the phone up and put it away, in the player's own device words.
4. What the phone is for: it copies the plans you read, and it lights the room you are in.
5. Phone up, hands full: a slow walk, and nothing opened or taken.
6. The keys are in the cabinet, each named for what it opens.
7. Read the plan (D1).
8. Doors: unlock, walk in.

**Order, as 关卡设计 is building it (message of about 10:05) with Red's Q1 answer on top.** The sign-in needs the phone in hand, so the player takes the guard's phone at the terminal first. The first raise shows only the reception. The terminal then signs them in, and Red's unlock procedure opens the cabinet. The door key refuses until the plan is read, so the read comes last, with the phone in hand: the plan and the route fill the map just before the player leaves. That is a promise and then its payoff, in the one room where nothing can come (`40` §2.1–§2.2: maps that arrive from a fixed object; devices handed over at the start). It is also this section's first order: phone, cabinet, plan, door key, door.

**The beats.** A player may do things in any order. The gates only make sure nothing is missed.

| # | The player does or meets | What the build shows (words are PLACEHOLDERS for 叙事设计) | Teaches | Status |
|---|---|---|---|---|
| R0 | Through the start door, which shuts (`NO REENTRY`). In view: the SECURITY counter facing the door, its top in the room's light, with the tent card on its ledge; the wall TV above the back door, lit and playing; the plan on the north wall; E1, with the lit EXIT through its panel. The terminal, the guard's phone and the key cabinet are all behind the counter (Red 12-09: the terminal faces the guard's seat; the phone "放电脑旁边") | The tent card points the way: `AFTER HOURS · SIGN IN AT THE TERMINAL BEHIND THE DESK →`, the arrow toward the counter's open east end (done, VL571). The locked doors' `KEY AT SECURITY DESK` points the same way | Where to go first: the counter, by its letters, its light and its card; the TV marks the north wall | Room built; the card done; the desk asked (游戏视觉). **The card reads in play** (游戏视觉, 12-09 about 15:3x): the dark frames were a harness artifact that held the reception's lamps at 0. With the lamps up, the card's face is about 0.2 linear Y and its words read plainly at 0.7 and 1.2 m, so no plate and no lamp byte are needed. The desk landed 12-09 18:44 as version A, without the lamp (关卡设计) |
| R1 | The terminal before the phone is taken (behind the counter) | 平面视觉's power-on: the terminal stays dark until the player first steps behind the counter, then boots in front of them (5.6 s to MAIN, seen at 0.75-1.5 m); E is never dead (READ from 0.6 s, then the rest of the boot in the close-up, or any terminal key jumps to MAIN). Then `E  ·  SIGN IN`. The close-up opens and the world pauses; row 25 names the player's own keys (PC, Mac, pad, touch). Set 20: the sign-in page, and its `Unlock key cabinet` page, say to pick up the handset beside the terminal. Red: the first time the close-up opens on floor 1 the TV's sound fades out (0.4 s) and stays off; the picture plays on (`FrontRoomsScreenSound.BeaconMuted`, event `tv muted`; never on other floors) | Look + E; how the terminal works; where the phone is | Being built (v2 staging). **The boot's trigger (平面视觉's T1, 12-10; Red decides):** the built rule (the eye within 2.0 m of the glass and in front of its plane) fires at the plane's edge, 90° off the axis, so the player turns to the screen 0.5-1 s into the boot and misses the tube's power-on (游戏视觉's capture). B: the boot starts the first time READ's aim lands on the terminal (within 2.0 m, at any angle READ allows), held while a close-up is open, the phone is raised or a camera shot runs; E · READ from the boot's first frame (`power_on/20_design.md` §1 T1). This line's two conditions are met: the glass is never dark where E · READ is offered, and nothing starts behind a close-up. The two boots may overlap (aim, then take within 5.6 s): allowed, on this line's condition, taken 12-10 into 20_design §4 and sent to 声音设计: the terminal's POST beep does not sound while the phone is raised, and the phone's boot is silent (no self-test chirp, no NO SVC blip), since the phone's only beep is its low-battery tone (40, one meaning per cue). If Red picks B, this row's words follow |
| R2 | The guard's phone beside the terminal, on the guard's desk, at any time (Red 12-09: "放电脑旁边") | `E  ·  TAKE PHONE`, never refused (Red: a thing lying there that cannot be taken reads as wrong). Until it is taken the run has no phone: no raise, no hint, no `NO CHARGER` | Where the phone came from (Red: the last guard's) | Built: by the keyboard on the guard desk since 12-09 18:44 (关卡设计's `reception_guard_desk`, version A, no lamp) |
| R2.1 | The first take of the launch | The hand-off close-up through `FrontRoomsMapWorld.LoosePhonePresenter` (the charging set's grammar): the phone, its card (below), and the raise row, `TAB  ·  PHONE`, a pad's `Y  ·  PHONE` (A90), the touch pill. Until 游戏视觉 builds it: the take raises the phone on the map at once, on desktop and pad, with the N30 hints. Asked: the same on touch, so `»» PUT AWAY` and then the edge mark teach the swipe | The raise input on this device; what the phone is for | Hook built; the close-up asked (RT3); touch asked (RT1) |
| R2.2 | The first raise | The phone on floor 1's map: only the reception, lit; 4 segments, `NO SVC` and the 1990 date. The key hints, PHONE first; on touch `»» PUT AWAY` on its left side Before the Map, each run's first raise plays the phone's cold boot (2.38 s: lamp test, HALVERSON / VISITOR, memory rows, search, NO SVC; 平面视觉's power-on). During the boot, in TOGGLE, a second press of the phone key skips to the Map and never lowers the phone; so does any other phone key (交互设计's rule, 12-09: a first-timer pressing Tab again lands on the Map, not in the pocket). RUN still puts the phone away (A79), and so does a touch push. In HOLD, releasing the key lowers it, as that mode's contract says. The boot plays only at the run's first raise. The hints and `»» PUT AWAY` wait until the Map is up. The memory rows are the phone's live counts (1 plan if it was read before the take). Under REDUCE SCREEN EFFECTS, REDUCE FLASHING or iOS Reduce Motion there is no lamp test at all: the wake, then the first screen | P1, P2 (it knows only this room for now), P4 (segments); a period device waking up, with nothing in it yet | Built; the cold boot asked (平面视觉) |
| R3 | The terminal with the phone in hand | Set 21 (the terminal registers the handset by its infrared window, 97 §1.4). MAIN: `Your pass` (memo 0) and `Unlock key cabinet` (memo 1). The pass page: `VISITOR`, `DATE`, `TIME IN`, `Next: Unlock key cabinet`, and the goal line `Evacuation: on every floor find Stair A and go down.`; opening it signs in. Opening `Unlock key cabinet` is Red's unlock step: it unlocks the cabinet (and signs in). No confirm page: the memo reader has no SELECT, and a true yes/no would need 游戏视觉's panel machine (optional, RT3). If the player spends 30 s on set 21 without it, the cabinet unlocks anyway, so no one is shut in. Since the terminal faces the guard's seat, the cabinet is behind the reader. So (关卡设计's review, 12-09) the unlatch sounds at once from the cabinet as the close-up shuts, and the door swings ajar the first time its face is in view (or 8 s later). The sound says something changed behind you; the swing shows what (built 12-09 13:46, `reception_cabinet_unlatch`: the autopilot was behind the counter at 5.3 s, unlocked at 6.4 s, saw the swing 0.3 s later; the sound waits on 声音设计). Set 21's line "Its door opens when you leave the terminal" stays | The computer unlocks the keys (Red 12-06, 12-09); the goal in one line (the 12-06 playtest, §14.5) | Being built (v2 staging) |
| R3.1 | The terminal after the unlock | Set 22: `Your pass`, `Key cabinet 1` (open, hooks 8 and 11), the two building memos (D.K. After hours, R.M. Fire alarm procedure), the key register (with the row saying that on lower floors the stair keys hang at each floor's security post). Asked: keep the night shift note (09:56's memo 2: what the handset is for, and the charger at the security post downstairs) until the phone's card exists | The building's rules and the floors below, for players who read; nothing gated on them | Being built. Not offered here: 游戏视觉's FLOOR PLAN page (N5, 12-09 14:20, for the office terminals). D1 is the placard's rule panel, which that page lacks; R7's payoff stays at the placard; and seven items would bury the unlock. Office terminals store their plan at the same 5 s count as every plan (PH2) |
| R4 | The cabinet | Shut: `LOCKED  ·  UNLOCK AT TERMINAL` (words alone, E swallowed). Open: STAIR A on hook 11, LOBBY DOORS on hook 8; `E  ·  TAKE KEY`; the key panel's `STAIR KEY` / `OPENS THE STAIR DOOR` and `DOOR KEY` / `OPENS THE LOBBY DOORS`. With the phone up no prompt shows until it is put away; the PHONE hint or `»» PUT AWAY` says how | Keys are named for their doors; P3, hands full, a metre from where it matters | Built; hook labels asked (平面视觉, RT7) |
| R5 | STAIR A's take | The TV powers off, and its power-off still sounds; the Relay is sent (M6), held on floor 1 by A40 | The stair key's consequence, rehearsed safely, as at every B-floor station | Built |
| R6 | LOBBY DOORS before the read | `READ THE EVACUATION PLAN`, then `E  ·  TAKE KEY` once read (D1, back on the door key) | Reading is part of getting out | Building |
| R7 | The plan on the north wall | `E  ·  READ PLAN`, 5 s in all. With the phone held, the plan copies at the count and the row offers the raise: floor 1's plan, the red route to STAIR A, the reception lit; the first note is struck. A read before the take is copied at the take itself, with no second read | The goal; what the phone is for, paid off | Building |
| R8 | E1 with the door key | `E  ·  UNLOCK`; the leaf springs 10 degrees open; walk in, and it opens (body doors). Asked: `WALK INTO DOOR` on the ajar leaf, and no `STEP BACK TO SHUT` there (TR8) | Doors; A40 starts | Built; TR8 asked |

**Decided by Red on 12-09: the guard's phone lies beside the terminal** ("放电脑旁边", answering "保安的手机放到柜台后面电脑旁边吗？"). It goes in the clear spot by the keyboard on 游戏视觉's new guard desk (Red, the same afternoon: "这里应该换一张新桌子，然后把键盘和鼠标等都fit到上面"), away from the corded desk phone. One spot for the phone, the sign-in and the unlock, with the cabinet behind; set 20's place word "on the security desk" stays true. R0 no longer shows the phone from the entrance: the counter, its tent card, the lock chain and the TV lead behind the desk.

**The phone's card** (PLACEHOLDER words; 叙事设计 writes them, as it wrote the charger card, A70, and chooses its form: the handset's own label, or a note the last guard left with it). Four items at most (R6). Chosen for what a player cannot learn safely by feel (code audit 12-09: none of these is said anywhere today):
- Title: `HALVERSON VISITOR` (the model's name; 叙事设计 may keep it for the guard's handset).
- 1: Hold it up to read. It runs only while held up. (Drain only while raised; the fiction's tilt switch, 97 §1.5.)
- 2: Read a posted floor plan with it in hand: the plan copies to MAP. (This is the note, struck at floor 1's copy. That needs a new `noteUse`, for example `plan:1`, posted by 关卡设计.)
- 3: Held up, it fills your hands: put it away to open, take or use anything. (Today nothing says why E does nothing with the phone up.)
- 4: Its low-battery tone carries about 20 ft (6 m). (Today only the charger card says so, and it comes after the first warning for most players.)
- Left to feel: that MAP lights the room you are in (the first raise shows it, and walking moves it), the slow walk, and RUN putting the phone away.
- The card names no keys. The prompt row under it names the player's own input.

**The read and the copy.** The read counts for the gate with or without the phone in hand (D1). With it in hand, the plan copies at the count and the prompt row offers the raise. A read before the take is copied at the take itself (关卡设计's version), with no second read.

**Never missable.** The phone is free at any time (Red), and the sign-in needs it in hand: the terminal registers the handset. The sign-in opens the cabinet, the keys open the doors, so nobody leaves floor 1 without the phone (C22; T98; FNaF: Security Breach had to patch the same risk, T90). No refusal is put on the phone itself.

**Precedents** (`40` §2.1–§2.2, sources there). FNaF: Security Breach hands Gregory his flashlight from a wall charger at a security desk (T73), and had to patch players who left that area without it (T90). Alien: Isolation hands over its motion tracker while the player is still safe, one step before the first threat (T91). Firewatch updates the player's own map from a map printed in the world, with no card and no cutscene (T86). The reception does all three: a device lent at a desk, in safety, whose map fills from a plan on the wall.

**Later runs in the same launch (D3).** The read and the sign-in are remembered for the launch: taking the phone signs in at once, the cabinet opens, and the terminal shows set 22 (关卡设计's version). The phone's close-up does not repeat. A run after a catch starts again in this reception.

**The first raise, per platform** (what tells the player the input before the phone has ever been up):
- Desktop: `TAB  ·  PHONE` in the phone's close-up and again in the plan's close-up after the read. Then the hint beside the raised phone until Tab has put it away once. The pause legend should list the phone too (`20_requests.md` RT8).
- Pad: the same with `Y  ·  PHONE`.
- iPhone and iPad: the PHONE chip in both close-ups. Since A78 there is no phone button, and the bring-back is a swipe in from the right edge. So the edge groove `‹ PHONE` should show from the take until the first raise, not only after the first set-aside (交互设计, RT2).

**Fiction.** The phone is the last guard's, left on the desk (Red, above). `../narrative/97_player_phone.md` §1.8 ("The player starts at the desk with one in hand", a handset lent to visitors) is replaced. The terminal (`VISITOR REGISTER`) and the cabinet can still carry the Halverson name, so the player links the three (97 §1.1 makes Halverson a maker of building systems) (叙事设计, RT4).

**Asks:** RT1–RT9 in `20_requests.md`, "Reception, 2026-12-09" (rewritten at about 10:10 to 关卡设计's current version and Red's answer). Red's answer was sent to 钥匙箱逻辑设计 at about 10:00, and its two open parts again at about 10:10.

## 3c. The floor-1 opening, one lesson per segment (Red 2026-12-18; a plan, nothing built)

**Status.** Written 12-18 on Red's "继续写方案" in this line's chat, after the research he asked for first (`01_research.md` §10). Agreed with 关卡设计 (local_d0c0c368, then its fork local_9109f949, its note §11.7), 交互设计 · 躲藏 (local_43f753ec), 交互设计 · 手机地图 (local_432644ec) and 声音设计 (local_526c4166, item 8 of its 12-18 proposal); asks are with 游戏视觉 (local_e781f716). The course line (周志 · 课程交付, local_bfb187e4) lines the four lines' plans up against each other. Nothing is built until Red says 批准落地 in each owner's chat. Once built, §3c replaces §3b's cabinet, door key and forced read; the rest of §3b stands.

**Build status, 12-19 01:0x (关卡设计's fork local_9109f949, its note §11.5e):** stage 1 landed 00:59 on Red's word in its chat: one door, 14 props out, the lesson closet, TR25; its interaction tests passed (958/0). Not built: the release hold through the beat (`FLOOR CHECK IN PROGRESS`; it needs the game's Describe hunk and 游戏视觉's HUD), so until it lands a player can release E1 and walk out mid-beat, and S3 can be missed. Stage 2 waits for the new 叙事设计 session's signed words (Red: 「等叙事设计签字」). **Deferred from this round (12-19 02:0x, the fork's §11.5d, relayed by 叙事设计 local_36726157):** the raise as the sign-in and the release hold. In stage 2, opening memo 0 still signs in (set 20's "Pick it up first… Then sign in here." stays true). So until they land, the terminal does not teach the phone's raise (on keys and pads the way back stays untaught unless TR18 lands: Jinqi's "我怎么打开手机？"), and S3 can be skipped by walking out mid-beat. 叙事设计 signs their words when they are built; their first CJK drafts need glyphs the faces lack (zh 确 验, ja 証 検, ko 증 검 점). HIDE and LEAVE, the closet's control words, are signed in nine languages and offered to the fork's stage 2. **Red, 2026-12-19 08:00 PST, this line's chat (transcript 3386a05b), the button answer to "要把"举起手机登录"和"演出期间门暂不放行"排进下一包吗？": "排进下一包"**: both go into the fork's next package. That schedules them; it is not 批准落地: they land on Red's 批准落地 in the fork's chat, and until then the two gaps above stand. **Stage 2 is in main (12-19 08:06:53, `first_room_s2`, 57 files; on Red's "都批准落地" in the fork's chat, 08:01:54 PST, transcript 9109f949, a button answer, checked):** E1 unlocks at the terminal, memo 1 `Unlock lobby door` only with the stair key in hand (refused otherwise, `Locked. Take the stair key first.`); floor 1 has no door key and no cabinet; the stair key hangs on its switch plate; the sign-in puts the station plan on the phone; the tables carry HIDE and LEAVE. Read against §3c (code, read only, 12-19 08:1x): the stair key's take still arms the set piece (`map.DoorKeyTaken || map.StationKeyIsTaken`, SetPiece.cs:226; the floor key's take calls `TakeStationKey`, MapWorld.cs:8632); the refusal is logged at Reception.cs:400. Also in main this morning: 一楼遭遇's sag hold through Turn and ToPhone (08:02, `tr14_sag_hold`), 躲藏's lesson window (08:04, `land_hide_lesson_window`: `E · HIDE` at the lesson closet only Stand..Leave) and the fork's sound hooks for 声音设计's part two (08:04, `sound_hooks`). Still not built: the raise as the sign-in and the release hold (stage 3, on Red's "排进下一包"). 一楼遭遇's 11-stage test row is in main (12-19 08:16, `lesson_window_test`, FrontRoomsSetPieceTests.cs de34d5b9->f918a105, proj5 4266/0; on Red's "批准落地" in its chat, 08:14:00 PST, transcript 28910c27, checked). Stage 3's words are signed (叙事设计, 12-19 08:1x, ten languages, no re-cut; rows at `~/FrontRoomsNarrativeWork/first_room/raise_and_hold/rows/`, sent to the fork): `HOLD UP THE VISITOR PHONE`, `Authenticating... VISITOR confirmed.`, `FLOOR CHECK IN PROGRESS` on E1, and a third {LOBBY_DOOR} state for memo 1 during the hold, `Floor check in progress.`; the CJK floor check reads as a round (zh 本层巡查中), naming no one. **Stage 3 is in main (12-19 09:55:19, 55 files, LANDINGS rows 4451-4452; on Red's "批准落地" in the fork's chat, 08:51:29 PST, transcript 9109f949 line 9692, a button answer to "第三步这 55 个文件，批准落地吗？", checked; it waited for 游戏视觉's OK on FrontRoomsKeyHud.cs):** the raise signs in (E before it is refused with `HOLD UP THE VISITOR PHONE`; then `Authenticating... VISITOR confirmed.`); the unlock waits while the beat plays (`Floor check in progress.` on the terminal, `FLOOR CHECK IN PROGRESS` as E1's prompt line), cap 30 s from the press (`ReleaseHoldCap`, ReceptionDesk.cs:365) until CS1 (50 s). Stage 3b (E1's lamp and crack) is to come. Still open: the skip before the pane (OP8, asks Red).

**Red's words.**
- 2026-12-18 about 23:00 PST, voice-typed in the course chat (transcript 0adf68aa; relayed by local_bfb187e4 and in `briefs/tutorial.md` 23:12): "从教程设计的角度来说，应该它去比如说每一个部分就教玩家一件事儿，比如说在玩家获得手机的时候，就应该去教玩家如何去使用这个手机如何对应着这个游戏的不同的方位。然后第一次获得这个电脑的时候呢，玩家应该就是去使用这个电脑，教玩家去使用这个电脑。" … "然后目前也应该教玩家去如何使用这个柜子去进行躲避，这样子玩家就能够学习这个规则。" To 关卡设计 in the same round: one door in the first room, opened from the computer, no key for it; the key only for the EXIT; the desk's notebooks and the empty key hooks "not necessarily helping…会干扰玩家的这个行动…会给玩家额外的信息".
- 2026-12-18, this line's chat (transcript 3386a05b): research first (§5 item 16 of the state file), then "继续写方案".
- TR25 is decided: Red in 关卡设计's fork, 「等玩家出门再派」 (relayed by the course line): floor 1's first send never steps in while the player is in the reception.

**Why** (`Documentation/Course/PLAYTEST_DIFFICULTIES.md`). Rita read the room's props as clues 17 times, 11 in the first five minutes (the outlet, the register, "我想把这个钥匙拿出来", the clock, the key rules, the start door's plate), said "我记不住啊" right after the forced plan read, did not know how to open the map ("需要提前让我了解"), and at minute 10 named her goal as "探索整个区域". Jinqi asked how to open the phone at 8:16, how to read the map at 8:58, what the circle meant at 10:24. Nobody hid in either video. Red's own learning (12-17): players read every object and treat it as progress material.

**What the research says** (`01_research.md` §10). A device that opens a door is taught in seven steps that Breath of the Wild, Fallout 4, Metroid Prime and Dark Deception share: the barrier first; the device in a calm, empty place, with a reason; one target; the instruction at the moment of use, inside the fiction; a confirmation seen and heard ("Authenticating... Sheikah Slate confirmed."); the door opening in view; the same act repeated soon. A new mechanic around a chase is taught the way Dark Deception's Gold Watchers and The Exit 8's one rule are: shown working once where it cannot hurt, named in one line in the world, tested first with few threats by fair rules, with loud cues that change with distance; a chase asks only for a verb already learned, and a mistake is cheap while the player learns.

**The rule for every segment.** One lesson; one trigger; one thing the player does; a sign the game can see that they learned it; and what is taken out of the room or the screen for that segment. Nothing pops up (T5): words only on a control, in a close-up the player opened, or on the phone's own glass.

| # | Segment | Trigger | The one lesson | What the player does | Learned when (the game can see it) | Taken out for this segment |
|---|---|---|---|---|---|---|
| S0 | The room | The start door shuts | "Start at the desk." | Walks to the one lit place: the terminal behind the counter, the phone by its keyboard, the tent card `SIGN IN AT THE TERMINAL BEHIND THE DESK →` | Steps behind the counter | The register book, the post-orders binder, both clipboards, the blotter, the ashtray, the corded desk phone and its jack, the notice board, the stopped wall clock, the key cabinet with its empty hooks, the heavy hook and the sign-out clipboard, the start door liner's plate (`THIS DOOR TO REMAIN UNLOCKED DURING BUSINESS HOURS`), the outlet, the warm coffee (it starts on B1). E2 becomes wall on floor 1 (E1 only). Kept: the counter and SECURITY letters, the guard's desk, chair, keyboard, mouse, terminal and phone, the TV, the fire annunciator, the key plate holding the stair key, the placard (optional), the tent card, the gallery pane, the lesson closet |
| S1 | The phone | `E · TAKE PHONE` | "The phone is a map, and the arrow is you." | The take flies the phone to the hand (Red's 12-11 pick, unchanged); the map shows the reception lit and the arrow; they turn with it up, then put it away with their own input | The legend's first row `ARROW = YOU` retires on a summed turn of 90° with the map up (not on its 30 s); `PUT AWAY` used | The soft keys' trio until a document is filed |
| S2 | The terminal | `E · SIGN IN` | "A terminal works with the phone, and it does things in the building." | E is refused with `HOLD UP THE VISITOR PHONE` (the raise input named on the control). The phone raised within reach of the reader for about 0.5 s: the CRT shows `Authenticating… VISITOR confirmed.`, the player is signed in and this floor's route is stored on the phone. Lowered, E opens the menu: `Take the stair key from the plate behind the desk`; the take (the annunciator ticks, TR19); `Unlock lobby door`, which works only with the stair key in hand | E1's clunk is heard at the desk (the reader faces south, E1 behind them); when they turn, E1 stands cracked open and its frame lamp is green; the phone shows the way to the EXIT | The cabinet; the door key; the two plan-read lines. Settled 12-19 with 叙事设计 and 关卡设计's fork (its §11.2): set 21's memos and ext. 214 (its 6th item) stay in the menu from the sign-in, below memo 0 (the pass) and memo 1 (`Unlock lobby door`), as pages the player opens; so the call (tr14_dial, Red's 「要做」) can ring the far phone while the beat plays |
| S3 | Hiding | The stair key's take starts the set piece as play resumes (OP8, in main 12-19 10:45; before, it waited for the pane's view) | "When the lights flicker, hide." (12-19: flicker is the only lamp warning) | The warden walks the gallery behind the sealed pane, its steps heard through it; the reception's lamps flicker (12-19: flicker is the only lamp warning); a player it can see is charged at the glass (12-19, "S3 with the chase signals" below); the lesson closet's leaf swings wider; `E · HIDE` at 1.4 m as everywhere; inside, the louvre's slits; the far phone rings by itself; it walks to it and leaves; the lamps come back | Hidden during the sag: the HIDE rule is learned (TR15's set-piece exception), its words shown at the first landing | The release is held only while the beat plays (Walk..Leave; cap 50 s from the press since CS1, 12-19 10:19), the door reading `FLOOR CHECK IN PROGRESS`; since OP8 the beat starts at the take, so the hold runs from there |
| S4 | The way down | Through E1 | "The stair key opens only the EXIT." | Follows the route on the phone four cells north and unlocks the EXIT | The EXIT unlocked | The forced 5 s plan read as a gate (Red 12-18: "去掉") |

**S1 in detail.** The map stays north-up (A66). The arrow is on by default since TR17; it sits at the room's centre and snaps to 8 directions, so the lesson is "the lit room is where you are, the arrow is the way you face". A turning map (forward-up in quarter turns, 0.5-1 d) would match the lost-player sheets, which draw the reader's forward up, but changing A66 is 系统设计's and Red's, and a first view that differs from the rest would teach two conventions; not proposed here. The legend row's words fit two lines in double type (`ARROW = YOU`); with PHONE MAP ARROW off it falls back to `YOU ARE HERE`.

**S2 in detail.** A raised phone blanks every aim and prompt (`FrontRooms3DGame.Phone.cs:262-279`), so the raise itself is the sign-in, as holding the slate up is in Breath of the Wild; nothing is raised inside a close-up. `ReceptionDesk.cs`'s check becomes "the phone raised within reach of the reader" (交互设计's Raised state) and sets ReceptionSignedIn, which tr14_dial's stand keys off. E1's status lamp (游戏视觉's plan, 12-19): a 1990 door-status indicator by E1's latch, two round 25 mm lenses one above the other, the upper red while the terminal holds E1, the lower green after `Unlock lobby door`, both steady, never blinking; their position tells them apart as well as their colour (red-green colour blindness); 关卡设计 drives it with one call, `SetLocked(bool)`. The route stored at the sign-in replaces the placard read's effect (today floor 1's phone holds only the reception room, `FrontRoomsMapWorld.Phone.cs:412`). Every office terminal below rehearses the same act: a terminal gives the phone a floor's plan.

**S3 in detail.** The reception's sag is built (TR14, `SetPieceWarnStage`; VL601 measured the lamps at 0.64) and runs on the warning lamps' own path, so it teaches whichever look Red gives W1 (游戏视觉's A or B). The closet is 游戏视觉's FrontRoomsHideCloset placed by 关卡设计's module marker facing the pane, 3-6 m from the glass; station props hang under the Station set root, which 躲藏's lesson-spot hook reads (today a reception closet would never be offered: the station is excluded, and the chunk the player stands in is not read). E stays at 1.4 m (a 3 m offer would slide the body through the counter); the draw-in is the sag plus the closet's leaf. 游戏视觉's plan (12-19): the closet gets one call, `Nudge` (about 10° more over about 0.6 s, eased, then held; under Reduce Motion half the angle over 1 s), made by the set piece's sag step; its creak is 声音设计's; the closet is 0.9 m wide, and the free wall and the counter's sight lines are 关卡设计's to check. W1's look is Red's choice between 游戏视觉's A and B; A is not colour alone (the room stays darker by stage, x0.85 / x0.65 / x0.45, the grade dims the whole view, the first burst stammers, the tint comes on top), so it reads without comparing brightness over time, which is what the 12-06 and 12-07 players lacked; the reception's sag teaches whichever Red picks. **游戏视觉's v2 (12-19, filmed in its clone, nothing landed; Red decides):** every lamp follows its own distance to the Relay (the nearest flicker most and go nearly out), ambient flicker is gone (any flicker means the Relay), and the wall arrows glow pale green in the dark by the placard's phosphor rule. For teaching: one sign, one meaning, and a change seen without comparing brightness. Three consequences. (1) The set piece's sag already passes the staged Relay's feet to the warning lamps (`SetPieceWarnFrom`), so v2 can read it there. (2) Rule 11: lamps graded by distance show which side it is on; Red's 12-09 amendment says anything that shows its live position is still a radar, so v2 needs his explicit ruling. (3) Placard line 3 ("IF ALL THE LIGHTS DIM AT ONCE…") would no longer describe v2 and would be reworded in the same reprint as "… OR HIDE" (OR HIDE is decided, 12-19 07:57; the first half waits on v2). Asked of 游戏视觉: whether the forged (HOLLOW) arrows glow; if not, that is TR20's missing tell. (4) v2's side effect (lamp_warn/10_lamp_look_check.md P8): within about 6 m the Relay hides in its own dark, so the warden behind the glass could vanish and S3 lose "see it first". Of 游戏视觉's two fixes this line prefers its lens light showing it: the first sighting keeps its shape and lit lens (§6), and in play a Relay hidden at its most dangerous range makes "it came from nowhere" catches; a lit lens seen in line of sight is not a radar. The ×0.12 floor on the nearest lamps is the fallback. 游戏视觉 agreed (P8.1, A106): the lens light is v2's default, the ×0.12 floor Red's option; v2's field reads Tick's position, so the reception sag shows with no new hook; A106 asks Red to rule on rule 11 before any look; forged arrows unlit (TR20's tell). If v2 is chosen, S3's words become "when the lights around you flicker and go out, hide". **The offer's timing (12-19, with 关卡设计's fork and 躲藏):** `E · HIDE` is offered from the sag (Stand) until the beat leaves; for a west pane the closet sees the pane about 17° off its axis and the hall's north wall within about 9 m, so a hider sees neither the warden (13.5 m) nor the far phone (17.5-23.5 m), and with the ring silent (Red 「先不出铃声」) a hider does not file IT GOES TO A RINGING PHONE that run. Accepted: S3's one lesson is the hide; the hider hears its steps through the glass and sees the reception's lamps come back, which says it has gone; the phone's rule is learned by a player who watches instead, or at the next ringing phone. Rejected: offering the hide only from its turn to the phone (it would withhold the hide during the sag itself and teach hiding while it walks away). **The sag's length (12-19, 一楼遭遇's fact via 关卡设计's fork):** today `SetPieceWarnStage` holds W1 stage 1 only through Stand and Ring (0.3 s), so the lamps come home as it turns, still 13.5 m away; the real warning keeps a room dimmed while it is near (stage 1 within 30 m of walking) and lets go when it is far or gone. So the sag holds through Turn and ToPhone, until it reaches the phone (3-7 s longer by the gallery's length; one condition in `FrontRooms3DGame.SetPiece.cs`, no new photosafety case), and the lamps come back as it leaves: the teaching sag behaves as the real one does. The puppet cannot find anyone, so the lesson is the act and its trigger; the danger comes with the first real hide below, and the rule's words name it: "HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN." (叙事设计 signs; "A RAISED PHONE GIVES YOU AWAY." too if Red keeps option B). The going-in sound is planned (声音设计 item 8), so the rule is heard before it can punish. The player's own act (the key's take) starts the beat, as Dark Deception's chase starts only when the player breaks the boards, and it rehearses safely what every B-floor take does for real (§14.1 row 28).

**Words (叙事设计's new session local_36726157, 12-19 draft `~/FrontRoomsNarrativeWork/first_room/words_en.txt`, checked by this line):** one verb, UNLOCK, on the door (`LOCKED · UNLOCK AT TERMINAL`, an existing signed row) and in the menu (`Unlock lobby door`, the shape players met as `Unlock key cabinet`); the tent card's one line; set 21 memo 0 loses the two plan-read lines (D1 off) and gains one route line where the route is stored; memo 1 gives the gate's reason ("The lobby door unlocks only while you hold the stair key."; "The stair key is the only key on this floor. It opens only the EXIT.") with a `{LOBBY_DOOR}` state token; still to add: `HOLD UP THE VISITOR PHONE` and `Authenticating… VISITOR confirmed.` (the raise is the sign-in, so memo 0 becomes the pass page). Settled with 关卡设计's fork (§11.2): the route lands at the sign-in (memo 0, or memo 1 opened first); memo 1's `{LOBBY_DOOR}` reads "Locked. Take the stair key first." until E1 is unlocked, then "Unlocked.". Staged, not landed (each on Red's 批准落地 in its own chat): 一楼遭遇's `tr14_sag_hold` (the sag holds Stand..ToPhone; FrontRoomsSetPieceTests 4265/0) and 躲藏's `land_hide_lesson_window`; the window's test row goes into FrontRoomsSetPieceTests once 躲藏's package is in.

**S4 in detail.** The key panel already reads `STAIR KEY` / `OPENS EXIT · STAIR A` and the EXIT's refusal says where the key is (TR16, landed 12-17). The terminal's release waits for the key, so nobody leaves the reception without it. **Red decided the key gate** (Red, 2026-12-19 00:01 PST, in the course chat "PPT 修改与视频分析" (local_bfb187e4, transcript 0adf68aa, a plain user turn, checked): "有钥匙才放行第一扇门，可以"): the terminal's `Unlock lobby door` works only with the stair key in hand.

**Against §15 and TR14-TR29.** Covered and reused: TR14 (the set piece's sound, sag and 214 call), TR15 (rules at safe moments; the set-piece exception is new), TR16 (one goal name), TR17 (the map's arrow and legend), TR19 (the take's tick), TR22 (the hiding words). New here: one lesson per segment; the room's props; one door; the raise as the sign-in; the route at the sign-in; the stair key on the plate; the release gated on the key and held through the beat; the lesson closet; the set piece armed at the take. TR24's B-floor parts and TR26 are untouched.

**Risks.**
- A quieter room loses some mood: the big pieces stay, and the TV and the pane carry it.
- S3 can still be missed if the pane never comes into view: 关卡设计 places the pane in view of the plate and the desk; the show stop teaches the sag later; the first hide waits for B1.
- The puppet cannot catch anyone: the lesson teaches the act; the stakes are named in words and met on B1.
- The hold is a wait of up to 30 s, filled by the beat; nobody waits for a beat that has not started.
- New words in ten languages (the terminal's three lines, the refusals, `FLOOR CHECK IN PROGRESS`, the tent card, the legend row, the HIDE words, the closet captions): 叙事设计 signs, localization edits the tables.
- Placard line 3 says "IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA." while S3 teaches hiding at the same sign: the line should read "… LEAVE THE AREA OR HIDE." (Red approved the line 12-09, so the change is his; 叙事设计 signs nine languages, localization edits the tables, the printed sheet is 平面视觉's, paused by Red). **Red decided it** (2026-12-19 07:57 PST, in 叙事设计's chat (transcript 84646d2e, a button answer, checked), to "平面图第 3 行要不要加「或躲起来」？": 「同意加「或躲起来」」): 叙事设计 signed the nine languages and staged them with the table rows, not landed (research/narrative/40 §12). If v2 is chosen, the first half changes too (S3's note (3)). Red's lighting direction (2026-12-19 07:57 PST, course chat, transcript 0adf68aa, checked): 「…变成所有区域默认常亮，并且如果没有怪物则不会闪烁，只有怪物迫近之后才会闪烁。」 makes flicker the one warning; 游戏视觉's plan says whether the warning dims or flickers, and line 3's first half and S3's words follow it. **Red decided the timing** (2026-12-19 08:21 PST, course chat "PPT 修改与视频分析", transcript 0adf68aa, a plain user turn, checked): 「第 3 行等灯光定了再一起落」. 叙事设计 holds line 3 (12-19 08:2x): the print is paused, so nothing of it shows before the bake; once Red picks the warning (A106 or the lighting direction) it re-signs the whole line once in ten languages; localization holds the rows and 平面视觉 asks it for the final line before baking.

**S3 with the chase signals (2026-12-19, this line's call on Red's delegation).** Red, 12-19 in the chase-signals chat (local_b658e16e, transcript 5d0a7098, each a plain user turn, checked): 08:51:21 「rule 11 改，墙面变化选 W1」; 09:00:10 「全部按推荐」 (five items, among them "安全演示放在 S3，由教程设计确认"); 09:13:31 「暗电路交给 W1 的痕迹」; and 09:28:02 in the course chat (0adf68aa) 「改，用 W1」. The research: `Documentation/Course/CHASE_SIGNALS_RESEARCH.md` §3.4 and §4.4 (sha1 5bdae484). The course line asked this line to settle three things; settled here:
- **The safe demonstration: one beat, two branches, each the true consequence.** It walks in and the reception's lamps flicker (it is near); it stands at 13.5 m and `E · HIDE` is offered, as now. At Stand's end a player it can see through the pane (not hidden, in its line of sight through the glass) is charged: it runs at the glass at its chase speed; on the charge's first frame its body trigger sound plays once (B3, from its body, muffled by the pane as by a door, with a caption) and W1's live change starts round it (through `SetPieceWarnFrom(relay.Position)`, the lamps' hook); it stops at the sealed glass, holds about 1.5 s, then the far phone rings and it turns, goes to the phone and leaves. A player already hidden is never charged: it stands, the phone rings, it goes. So hiding before it sees you is shown to work, and the watcher meets the chase signals in their real order (flicker when near, the wall within 12 m, the sound at the charge) where nothing can reach them; the beat never pairs the sound with hiding (the codex keeps "HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN."). The new stages sit inside Walk..Leave, so the hold (stage 3) and the lesson window cover the charge. (Settled with 一楼遭遇 12-19 09:5x, CS1: the stages Charge and AtGlass between Stand and Ring; "can see" has no range limit, a staged exception so every watcher gets the demonstration; the beat runs up to about 44 s with a charge, so the hold's cap becomes 50 s in CS1's package, covering the walk to the ringing phone in both branches.) **CS1 is in main (12-19 10:19, `s3_charge`, LANDINGS row 4460; on Red's 批准落地 in 一楼遭遇's chat, 10:19:02 PST, transcript 28910c27 line 8774, a button answer to "把 S3 冲刺包落地吗？", checked; SetPiece 4269/0, MIT 963/0).** CS2 (the wall), CS3 (the sound) and the notice's print are open, so until they land the charge plays silent and leaves no trace; OP8 (the beat at the take) follows as its own package. A40: the charge is behind sealed glass and reaches no one; it is not a chase. Rule 11 as changed (08:51): the change is seen through the pane, in line of sight, nothing on the HUD.
- **Where it stood stays marked; A99's show stop goes into S3.** Where it stood, and where it stopped at the glass, the gallery wall keeps a fresh W1 trace when it goes (fresh 45-90 s), seen through the pane: the first trace, seen safely and made in view (S3's traces reach only the gallery cells near each spot (G0-G2 at the glass, G3-G6 at the stand), with no 4-cell minimum, read from `SetPieceLeftSpot` (12-19 10:5x, this line's call on 一楼遭遇's question; the look's extent inside them is 游戏视觉's): an S3 exception to "a room or a 12 m block", because the block would mark 9-12 maze cells beyond the gallery's walls where the puppet never walked, and on an east-wall or a short west gallery would leave no trace at the glass, the one seen from closest; the scene that teaches "it has been here" must never mark a cell it never walked; in main 12-19 15:25, `s3_gallery_trace`, drawn once 游戏视觉's W1 look lands). That is A99's lesson (watch it linger, see its mark), so where S3 plays no show stop is needed. A run whose gallery does not fit keeps A99, re-purposed: it stands its 4 s at 15-30 m and leaves a trace instead of shedding a circuit, once traces exist (in main 12-19 11:34, `cs5_show_trace`: it reads the wall traces and runs only in a run with no S3 gallery).
- **Flicker is the only lamp warning; the teaching follows.** S3's words: "When the lights flicker, hide."; placard line 3's first half names flicker (叙事设计's words, e.g. `IF THE LIGHTS FLICKER, LEAVE THE AREA OR HIDE.`, landing whole with the lighting, Red 08:21); the arrow legend `WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM` reads "... WHEN THE LIGHTS FLICKER" (the arrows turn after the first flicker; the print is 平面视觉's, paused); codex rule 2 becomes a trace rule, signed `WHERE THE WALLS ARE FRESHLY TORN, IT HAS BEEN.` (叙事设计, ten languages; TORN is the trace look's own word (游戏视觉's painted peel: paint and paper torn; re-signed by 叙事设计 12-19 11:45, it was CRACKED); CS6), filed when the player sees S3's trace; L6 and §6's "lamps dip together" read "lamps flicker" once the lighting lands.
- **The short line** (research §3.4): one in-world line naming the charge, on a surface seen from the reception during the beat (a printed notice beside the pane), at most 8 words, never a pop-up (T5); the body sound's caption in the captions table (opt-in, Q3). Words: 叙事设计. **Placed and chosen (12-19 09:4x):** the notice hangs on the reception side of the gallery wall, beside the pane on the side toward E1, at eye height, so it is read while the glass is watched; its words `DURING A FLOOR CHECK, STAY OUT OF SIGHT.` (叙事设计's draft, unsigned), the caption `[MUFFLED ELECTRIC CLANG: IT GIVES CHASE]` (signed 12-19 10:1x by 叙事设计 as one family with 声音设计's B3 sound: `[ELECTRIC CLANG: IT GIVES CHASE]` for a chase start, `[ELECTRIC CLANG]` for a repeat in the same encounter, the muffled one through the pane; ten languages in `~/FrontRoomsNarrativeWork/chase_signals/rows/`; so S3 teaches the caption the real chase uses); "When the lights flicker, hide." stays the table's lesson, carried in the game by line 3 and the notice.
- **Still open:** the beat waits for the pane to be in view and the hold covers only the beat, so a player who unlocks E1 without looking at the glass skips S3 (asked of Red 12-19 09:2x in this line's chat: "要我出个方案，补上"不看玻璃就开门"这个缺口吗？"; Red: "出方案"; the plan: "Closing the skip before the pane" below, OP8; Red 10:19: "按这个改"; in main 12-19 10:45).
- **Territory lamps off (Red, 2026-12-19 09:56:24 PST, chase-signals, transcript 5d0a7098 line 1311, checked: 「确认 (c)，关掉 territoryShed」; the switch is 关卡设计's, `territoryShed` is on in FrontRoomsLevel0.asset today).** S3 as planned here does not lean on their dark: its warning is the reception's own (`SetPieceWarnStage`, W1's warn path, not the territory lamps) and "where it has been" is the trace (CS2). What goes with the switch: the gallery's circuits no longer go out behind it in the walk and the stand (`FrontRoomsTerritoryLamps.ShedNow` is inert when off); no set-piece test counts the sheds (一楼遭遇 checked, 12-19 10:0x), and the one test that reads the switch, MIT's TerritorySwitch row (`FrontRoomsMapInteractionTests.Territory.cs`), changes in the fork's territory_off package, which lands with 游戏视觉's always-lit package; codex rule 2 (`DarknessWhereItWas`) is no longer learned anywhere (`FrontRoomsCodexWatch.cs:62` learns it only from a shed in view) until the trace rule takes its place (CS4, CS6), and a machine that learned it keeps showing the old words (RULES persist per machine, TR26); A99's show stop goes quiet with it (it needs a shed; CS5 later).
- **Who:** 一楼遭遇 (the branch, the charge and its stop at the glass, the "seen" test, the calls; its test row: both branches, the hold covering the charge), 游戏视觉 (W1's change and the trace on the gallery wall, read through the glass while the reception flickers; with its 区域破坏 research local_56577af2), 声音设计 (the body sound callable from the set piece, its caption), 叙事设计 (the line, the caption, line 3, the legend, rule 2), 关卡设计 (A99's re-purpose, later). Rows CS1-CS5 in `20_requests.md`.

**Closing the skip before the pane (12-19, on Red's "出方案" in this line's chat, 09:51 PST).** Now: the stair key's take arms the beat, and the beat starts only once the pane is in the player's view (`SetPiecePaneInView`: in the frustum, within 50° of the look and 16 m, the line clear; `UpdateSetPieceArmed`, SetPiece.cs:238-246); it is skipped after 90 s without that view or when floor 1 is left, and stage 3's hold refuses the unlock only while the beat plays. The room turns a player away from the pane: taking the key at the plate (yaw 270) faces east, the pane about 163° off; using the terminal faces south, about 80° off; turning for E1 leaves it about 56° off. So key, terminal, E1 can skip S3 whole.
- **The change (recommended): the beat starts at the take.** In `UpdateSetPieceArmed`, start the beat as soon as play resumes after the stair key's close-up instead of waiting for the view; keep the view test only to stamp what the player saw (`setPieceSeenAt`, and `setPieceSawToPhone` for the phone rule). The hold then runs from the take, and the unlock needs the key, so no path leaves the reception before the beat ends. The 90 s pending skip goes (nothing waits any more); the other skips stay (the Relay out, the first send first, floor 1 left).
- **With it, the warning starts with the walk-in.** Under Red's new lighting the reception should flicker as soon as it comes within 30 m, as the real warning does, not only from its stand (today `SetPieceWarnStage` starts at Stand): with the take about 10 m from the glass and the gallery 18-24 m long, that is within seconds of the take.
- **What pulls the eye instead of the trigger:** that flicker; its steps through the glass (声音设计's A+B); the refused unlock's `Floor check in progress.` on the terminal and `FLOOR CHECK IN PROGRESS` on E1; with CS1, the charge's sound for anyone it can see. Red's 12-17 words put the glimpse right after the key ("玩家拿到钥匙后，隔着玻璃看到敌人走过"), which this keeps.
- **Cost and risk:** a player facing away may miss the walk-in (the stand, the charge and the walk to the phone are still there to see); everyone now waits out the beat after the take: about 16-20 s today, about 36-44 s with CS1 (cap 30 s, then 50 s); one condition and the warning's start in SetPiece.cs, and one test row (the 90 s skip row becomes "starts at the take"), 一楼遭遇's: it can ride with CS1 (same file) or land first on its own.
- **Not chosen:** keeping the view trigger and holding the door while it waits (a player who never looks is held for nothing until a timeout, with more states for the same result); turning the plate or the desk toward the glass (moves stage 2's props, the fork's, and the terminal's close-up hides the pane anyway); refusing the unlock until the beat has been seen (stalls a player who never looks).
- **Decision: Red, 2026-12-19 10:19:06 PST, this line's chat (transcript 3386a05b), the button answer to "按 OP8 改，让拿钥匙就开演吗？": "按这个改".** Forwarded to 一楼遭遇 (OP8; it lands on Red's 批准落地 in its chat), the fork (its hold now runs from the take) and the course line. **In main 12-19 10:45** (`s3_op8`, LANDINGS row 4465; on Red's 批准落地 in 一楼遭遇's chat, 10:44:48 PST, transcript 28910c27 line 9165, a button answer to "把 OP8（拿钥匙就开演）落地吗？", checked): the beat starts as play resumes after the take; the view only stamps what was seen; the 90 s skip is gone; the reception's warning starts at 30 m in the walk-in (the real stage-1 band, latched) and holds to the phone; rows "op8: starts at the take" and "op8: the warning from 30 m to the phone", SetPiece 4271/0; the fork's ReceptionGate rows build no game, so they never meet the hold. S3 can no longer be skipped.

**Checked against main, 2026-12-19 16:3x** (this line's read-only fact check for the two plan pages: workflow `floor1-plan-facts`, run wf_e09f2979-0c2, four checkers with file:line). What the player meets on floor 1 today, where it differs from what this section assumed:
- **The sign-in (found 12-19 18:3x, §3d P2).** Every take raises the phone at 1.10 s, and at the desk that raise signs in by itself about 0.5 s later (`FrontRoomsPhoneTakeShot.cs:50-53`; `ReceptionDesk.cs:363, 578-602`): S1's "flies to the hand" and S2's "raised within reach for about 0.5 s" together mean the take signs in, so `HOLD UP THE VISITOR PHONE` almost never shows. Also: the hide offer opens only at Stand, 4-8 s after OP8's warning starts (§3d H1).
- **The hide lesson does not show in the west layouts (Red's D1, 12-19 19:1x: the closet moves into the strip; placement proposed 20:4x, TW8: the hider then sees the whole beat).** The set piece charges only a player its eye can see through the pane (`SetPieceSeesPlayer`: feet in the reception, not hiding, the line from its eye 1.6 m up at the 13.5 m spot to the player's camera blocked by nothing but the seal; no range, no cone): the strip straight back from the pane, 1.4 m wide at the glass, about 2.5 m at the far wall. In the usual layout (pane in the west wall at z 6-9) the closet's HIDE spot (10.2, 4.0) and the key plate (10.3, 10.4) both lie outside it, so a player standing there is not charged whether or not they hide; only in the east layout (pane at z 3-6 in the east wall) is the HIDE spot inside it. "Hide and it does not charge" is never seen as a consequence where it matters most.
- **The stand and the call.** A signed-in player (the intended order) gets a stand of up to 12 s, 2.6 s otherwise; the terminal's Call hall desk (ext. 214) ends it at once (the charge check still runs); called during the walk-in, it skips the stand: no stand, no charge, no trace.
- **Sounds.** The far phone's ring makes no sound in main (a red lamp and a rattling handset); it does not pick up but stands 1.6 s at the desk. The charge has no sound of its own (CS3); its steps through the glass go on, muffled, captioned [MUFFLED HEAVY STEPS].
- **Lamps.** With `territoryShed` still on, the gallery's lamps go out behind it as it walks in and where it stands (the 3 cells by the glass stay lit), which can file the old rule 2 (`WHERE THE LIGHTS ARE OUT, IT HAS BEEN.`). The reception's warning is the whole-room sag (0.30-0.40 of the lamps' level for 1-1.5 s every 3-6.5 s, a groan, [LIGHTS DIP]).
- **E1.** Not held by itself: `Unlock lobby door` pressed during the beat is held (`Floor check in progress. The door unlocks after the check.`) and unlocks E1 when the beat ends or 50 s of play after the press; before the press E1 reads LOCKED · UNLOCK AT TERMINAL.
- **Smaller.** The stair key's take is a 0.95 s presentation in live play, not a pausing close-up; the start door is a 2.4 m double door that shuts for good; every take of the phone plays the take shot and raises it on the floor map (the reception only, until the sign-in); floor 1's first patrol needs the player 2 walking cells out of the reception, the beat's hold over (20 s after the beat) and 150 cells explored or 90 s after E1 unlocks; the placard's line 3 reads `3 IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA.`

**Owners and rough cost.** 关卡设计: one door, the plate, the raise sign-in, the route at the sign-in, the key gate, the hold, the props and the closet marker, about 1-1.5 d. 一楼遭遇 (through 关卡设计): the arm at the take, the coffee off floor 1, about 0.25 d. 交互设计 · 手机地图: the legend row retired by a turn, about 0.25 d. 交互设计 · 躲藏: the lesson-spot hook and the exception, about 0.5 d. 游戏视觉: the closet in the reception, its leaf, E1's frame lamp, the CRT's confirmation, dressing out the props and the plate, about 0.5-1 d. 声音设计: the closet's sounds (Red chose A + B, 12-19 00:40), about 0.5 d. 叙事设计 and localization: the words, about 0.5 d. Rows OP1-OP7 in `20_requests.md`.

**Red decided D1** (Red, 2026-12-18 23:52 PST, this line's chat (transcript 3386a05b), the button answer to "「强制读平面图 5 秒」这一步，去掉吗？": "去掉"): the forced 5 s read is dropped as a gate; the placard stays on the wall, optional, and still stores itself when read; the sign-in stores the route. This replaces D1 of 11-22 ("特写累计 5 秒"). Line 3's OR HIDE went to Red with 叙事设计's sign-off and is decided (12-19 07:57, above).

---

## 3d. Teaching the phone, hiding and the warning, floor 1 to B2 (Red 2026-12-19 17:17; a plan, nothing built)

**Status.** Written 12-19 evening on account A from `01_research.md` §11 (the references) and three read-only audits of main (`~/FrontRoomsVisualWork/tutorial/teach_phone_hide_warning/audit_phone.md`, `audit_hide.md`, `audit_warning.md`, 12-19 18:1x-18:3x, file:line for every claim). Nothing is built. Red decided D1-D4 below (12-19 19:1x, all as recommended); each owner lands its part on Red's 批准落地 in its own chat. It carries §3c (floor 1's segments) down to B1 and B2, so that each of the three gets one safe first time, one real first time and one line that names it.

**Red's words.** 2026-12-19 17:17:57, this line's chat on account E (transcript 3386a05b): 「目前从教程设计上来说，没有教学玩家使用手机，使用躲藏以及了解怪物迫近之后整个游戏的变色整套逻辑。我希望你思考这些应该怎么安排，以及其他3A游戏是怎么处理的」. "整个游戏的变色" is the zone look Red is choosing in the lighting chat (`~/FrontRoomsVisualWork/lighting_zones/README.md`): lamps fail by their path distance to the Relay in three rings (R4: core 7.5 m, near 15 m, alert 27 m) and the walls drain from colour to grey by ring, with signal-row edges (D3), square lamps (Q2) and bold arrows in the near ring; picked 12-19 18:12 as R4.Bn2hD3.Q2 and still being tuned (Red 18:17-18:19); nothing of it is in main.

**What main teaches today** (the audits; the same on desktop, pad and touch unless said).
- **The phone: half.** Every take raises it into the hand at 1.10 s (`Rendering/Phone/FrontRoomsPhoneTakeShot.cs:50-53, 404-415`), and at the desk that raise signs in by itself about 0.5 s later (`FrontRoomsMap/FrontRoomsMapWorld.ReceptionDesk.cs:363, 578-602`): OP3's `HOLD UP THE VISITOR PHONE` almost never shows, and the raise is never the player's own on floor 1. Keys and pads are never shown how to bring it back: the hint row names only PUT AWAY, and only while it is up (TR18 not built). What it is for is said only in optional memos; the legend calls the terminal's stored plan `PLAN YOU READ`; the stored route stops just past E1, though memo 0 promises "the way to the EXIT"; that it drains only while up and that its tone is heard are said nowhere before a catch names them (TR5's `ALARM: LOW-BATTERY TONE`).
- **Hiding: the prompt alone.** `E · HIDE` within 1.4 m is the only teacher. In S3 the closet offers nothing for the warning's first 4-8 s (the window opens at Stand, while OP8's warning starts at 30 m in the walk-in, `FrontRooms3DGame.SetPiece.cs:122-123, 398-403`). In the west layouts, tried first, the closet's HIDE spot lies outside the strip the warden sees, so hiding and not hiding look the same (`SetPiece.cs:588-592`). A hider sees neither the warden nor the phone through the louvre, and the charge it avoided is silent, so success reads as "nothing happened". Going in makes no sound (nothing listens to `HideEntering`); the rule reads `HIDE WHEN IT COMES.` (`Input/FrontRoomsCodex.cs:219`); a catch in a spot reads `LOCATED: BY SIGHT`; placard line 3 says LEAVE THE AREA.
- **The warning: untaught, and not yet the sign Red chose.** No colour change is in main: the zone look, the v2 look, the snow TV and the wall look are clone-only, and their prototypes switch on only while the hunter is released (`lighting_zones/FrontRoomsZoneLookProto.cs:429-431`), so S3's dormant puppet could not show them. Main warns with the 12-11 brownout: within 30 m the room's lamps sag to x0.30-0.40 every 3-6.5 s (`FrontRoomsMap/FrontRoomsWarnLamps.cs:34-41`). Lamps still flicker with no monster (`Assets/Levels/FrontRoomsLevel0.asset:81-84`) and, until 12-19 19:00, `territoryShed` blacked out circuits behind it (`:69`), which S3 showed through the glass and could file as the retired rule `WHERE THE LIGHTS ARE OUT, IT HAS BEEN.` (off since 19:00: 关卡设计 · 第一间房 on Red's 「批准落地」 18:57:42; codex rule 2 stays unfiled until CS6). Nothing names what the warning means; the wall change and its traces are counted but drawn by nothing; the chase start is silent; captions are off by default.

**The arrangement: three ladders on one route, one lesson per step.** Each row is a moment the player meets; "Needs" is what main lacks for it.

| # | Where and when | The one lesson | What the player does | Learned when (the game can see it) | Needs (owner) |
|---|---|---|---|---|---|
| P1 | Floor 1, S1: the take | "This is the last guard's phone; it shows where you are." | Takes it; it flies to the hand (Red 12-11); the hand-off card names what it is for and this device's raise (RT3); puts it away with their own input (the PUT AWAY hint) | `PUT AWAY` used | RT3's card (游戏视觉's close-up, 叙事设计's words; not built) |
| P2 | Floor 1, S2: the sign-in | "Raise it yourself: a terminal works with it." | `E · SIGN IN` is refused with `HOLD UP THE VISITOR PHONE` and this device's raise named (touch: the gesture); they raise it with their own input; `Authenticating... VISITOR confirmed.` | A sign-in by the player's own raise (an events row) | The take's own raise never signs in; any raise the player makes after the phone has been down does, refused first or not, per run (关卡设计 · 第一间房与追逐信号's option B, 12-19 19:2x: arming only after a refused E would strand a player who follows set 20's own "Hold the VISITOR phone up to this terminal to sign in."); the touch refusal names the gesture (交互设计) |
| P3 | From the first put-away on: the way back | "It comes back with your phone input, any time." | Raises it again by themselves | Two raises by their own input | While the phone is down, the hint row reads `TAB · PHONE` (`Y · PHONE`; touch keeps the edge mark), retired after two own raises (TR18, RT8; 交互设计) |
| P4 | Floor 1, S4: the way down | "It shows the way out of the station." | Follows the stored route out through E1, then finds the EXIT | The EXIT unlocked | Settled 12-19 18:5x with 关卡设计 · 第一间房 (local_61ba45b3): the words change, not the route. The sign-in stores the reception placard's plan, whose route runs to E1 and on (`routeContinues`), with the EXIT beyond the paper's break; a full route at the first desk would undo the wall arrows' job and the map's seen-only rule. Set 21's memo 0 and memo 1's route line say the station's way out, through the lobby door, is on the VISITOR (叙事设计's words, ten languages) |
| P5 | B1: the first office terminal, the first rule | "Terminals and readings fill it, one thing at a time." | Gets B1's plan at a terminal; sees the DOCS dot when the first rule is filed | A plan stored on B1; RULES opened | Built (the plans; the DOCS dot, TR15). `PLAN YOU READ` becomes `PLAN STORED` where a terminal stored it (叙事设计, 交互设计 · 手机地图) |
| P6 | The first low-battery warning (about 75 s raised, mostly on B1) | "It drains while it is up; its tone carries; charge at an outlet." | Puts it away; charges at the next outlet | A charge started after the first warning | One line on the phone's glass at the first warning naming the remedy, in the era's words (叙事设计, 交互设计); the tone's reach stays on the charger card and the caught card (TR5) |
| H1 | Floor 1, S3: the hide shown | "When the lights flicker, hide." | Hides in the lesson closet while it is near; from inside sees the lamps come back as it goes (the hidden view: H-A's crack or louvres, Red decides on 游戏视觉's renders; R1-R3 below the table) | Hidden during the beat (HIDE filed, TR15) | `E · HIDE` from the first flicker in the walk-in, not from Stand (交互设计 · 躲藏; in main 12-19 19:46, TW7); the closet inside the warden's sight strip in every layout, so a visible player there is charged and a hidden one is not (D1; 关卡设计 · 第一间房's placement 20:4x, TW8: the charge stops 4.1-4.8 m from the player, behind the glass; the hider sees the whole beat); a reception lamp inside the louvre's view (关卡设计, 游戏视觉); the going-in sound (声音设计, A + B decided 12-19 00:40) |
| H2 | B1: the first real warning (the guarantee's first perceivable encounter, inside the learning window) | "Hide before it sees you. If it hears you go in, it looks." | Hides at the first flicker; watches it come in, search the room and leave | Hidden while it passed within 12 m, and not found | The first perceivable encounter comes when an offered hide spot is within reach (D2; 关卡设计's guarantee), and the closets in the chunk in view are offered on B1 (交互设计 · 躲藏) |
| H3 | After H2, at the next landing | The rule in words | Reads it on RULES | RULES opened | `HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN.` replaces `HIDE WHEN IT COMES.` (TR22; 叙事设计 signs, 交互设计's codex); a catch in a spot says how it found them, e.g. `LOCATED: HEARD GOING IN` (TR5's family; 关卡设计, 叙事设计) |
| W1 | Floor 1, S3: the warning shown start to end | "Flicker and grey mean it is near; when the lamps steady and the colour returns, it has gone." | Watches the reception flicker and drain as it comes, the warden behind the glass, then the lamps steady and the colour come back as it leaves | The beat seen (`setPieceSeenAt`) | Always lit, no ambient flicker (游戏视觉, Red 07:57); `territoryShed` off (in main 12-19 19:00); the zone look reading the staged warden (`SetPieceWarnFrom`) so it plays while the hunter is dormant (D3; the look's owner, 一楼遭遇); the notice beside the pane and line 3 (叙事设计, 平面视觉; held for the lighting) |
| W2 | Filed in S3; named at B1's landing | "When the lights flicker, it is near." | Reads it on RULES | RULES opened | A codex rule filed when S3's flicker was seen with the warden in view (叙事设计's words, 交互设计's codex); line 3 names flicker (叙事设计, held for the lighting) |
| W3 | B1 and B2: the grades, each with one verb | Flicker and grey: near, leave or hide. Steps: closer, hide now, do not run. The clang: it has seen you, run. The hum back and the lamps steady: it has gone. | Does the verb | The guarantee's `perceived` row; a hide or a getaway after it | Each grade named on RULES at its first occurrence (TR15; 叙事设计); the clang (CS3, 声音设计); the all-clear shown once in S3 (W1) |
| W4 | Everywhere | One sign, one meaning, never faked | — | — | No flicker without the Relay, scripted beats included (Phasmophobia's rule; 游戏视觉, 关卡设计); the arrows' two meanings taught (D4 as Red ruled at 19:27: in the grey they point at it, outside the way out; TW13); REDUCE FLASHING turns flicker into a steady dimming, never into nothing (游戏视觉) |

**The hidden view (12-19 20:5x, with 游戏视觉 · 藏人柜子).** Red picked the H-A steel wardrobe (18:37:51 in that chat): solid doors, a 30 mm crack at the moving door's edge, no louvres on period steel wardrobes. What the hider must see: **R1** (every hide) the room's light change, flicker while it is near and steady when it has gone; **R2** (B1's first real hide, D2) the Relay in the room in front, about 3-6 m, across about ±25° at the eye, coming in, checking and leaving (the references' payoff: Alien's grille, Outlast's slats); **R3** (S3 with TW8) the pane and, through it, the warden's stand about 18 m away and its turn to the phone (R1 alone is acceptable in S3). Never more than a person could see through the opening. 游戏视觉's renders (a) as built, (b) a wider crack, (c) no lip, (d) ventilating louvres at the crouched eye go to Red; (b) or (d) look likeliest to meet R2.

**Why this order** (`01_research.md` §11). Floor 1 is the safe first time for all three, as Silent Hill's café (the cue on, the threat, the threat gone, the cue off), Dark Deception's statue and Alien: Isolation's quiet tracker room are. The phone's raise is asked for by the world and checked by its result, as in GTA IV and Outlast. B1 is the first real time, small and survivable, as Outlast's security room and Phasmophobia's training hunt are; the learning window already keeps it fair (no lock-on beyond 9 m). Each rule is named once at its first occurrence, as Minecraft's captions and Dead by Daylight's tutorial line do, and each grade carries one verb, as the Odradek's tiers do.

**Decisions for Red.** Red decided all four as recommended (2026-12-19 19:1x PST, this line's chat on account A, transcript f5f861e6, the button answer to "四个问题（D1–D4）都按推荐吗？": "全部按推荐").
- **D1. The hide's contrast in S3.** Today only the east layout shows that hiding stops the charge. Recommended: in every layout the lesson closet stands inside the warden's sight strip, so a player at it is charged unless hidden. Or: leave it. Cost: 关卡设计, about 0.25 d.
- **D2. B1's first real hide.** Recommended: the guarantee's first perceivable encounter on B1 comes when an offered hide spot is within reach, and the closets in view are offered on B1, so the first real hide can happen where the player watches it search and leave (Outlast's security room, Alien's sniff). Or: leave B1 to chance, as today. Cost: 关卡设计 and 交互设计 · 躲藏, about 0.5-1 d.
- **D3. The colour change in S3.** Recommended: once the zone look lands, it also plays in S3 from the staged warden, so the first grey the player sees has the warden in view and ends when it leaves. Or: the first colour change comes on B1, unnamed. Cost: the look's owner and 一楼遭遇, about 0.25-0.5 d, after the look.
- **D4. What the arrows mean near it.** The zone look's bold arrows in the near ring point at the Relay (Red's call in the lighting chat, 12-19), while the chase-signals rule, the placard legend and the guard hint say the arrows point the way out (and B2's hollow arrows lie). Recommended: the arrows always point the way out, and the grey itself shows where it is (where it is greyest). Or: keep both, and teach the bold arrows in S3 (needs D3). Cost: none either way; one switch in the look. (The zone-look chat, 12-19 19:2x: D4 reverses Red's 10:41 words there, 「我希望在附近的时候，所有被影响区域的箭头应该都指向怪物。」, so it puts the two side by side to Red in its chat and lands what Red confirms.) **Red there, 12-19 19:27 (relayed by the zone-look chat, not checked here), asked "灰色区域里的箭头：指向怪物，还是指向出路？": 「指向怪物」.** So in the zone look the near ring's and the core's arrows point one step along the path toward the Relay (toward the warden in S3); outside the grey they point the way out, and B2's hollow ones lie. The teaching follows (TW13): S3 shows it where it cannot hurt (D3: through the glass the gallery greys round the warden and its arrows, on Level 0 paper, point at it; the reception carries no print, so no arrows there; the reception flickers and greys, no lamp goes out, and it steadies about 4 s after Answer; agreed with the zone-look chat 12-19 21:2x); one codex rule names it; the placard legend and the guard hint stop telling a player to follow the arrows without saying "not in the grey".

**Fixes that need no decision** (they deliver what Red already decided): P2's sign-in; P3's way back (TR18); H1's offer window; the going-in sound; the signed rule (TR22); always-lit (`territoryShed` off is in main since 19:00); RT3's card; P4's route or words.

**Open, not proposed here.** The cost of a catch while learning: AAA makes the first failures cheap (Outlast's three or four hits, Dark Deception's checkpoints, Phasmophobia's replayed stage), while ours sends the player to LEVEL 0 in a new building (`01_research.md` §10.3). That is 系统设计's and Red's.

**Owners and rough cost.** 关卡设计 · 第一间房与追逐信号: P2 (TW1), about 0.25 d (`territoryShed` off landed 19:00; P4 became words, TW4). 关卡设计: D1, D2's guarantee, the lamp in the louvre's view, about 0.5-1 d. 交互设计 (躲藏, 手机地图): H1's window, D2's closets in view, P3, P5's legend word, the codex rows, about 0.75 d. 游戏视觉 and the lighting chat: always-lit, D3 with 一楼遭遇, W4, after the look lands. 声音设计: the going-in sound, CS3. 叙事设计 and localization: the words (memo 0, P6's line, H3, W2, line 3, the notice). Rows TW1-TW12 in `20_requests.md`.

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
| Footer `WALK, DO NOT RUN.` / `CLOSE DOORS BEHIND YOU.` | Walk; shut doors | Sprint steps are a 26 m noise and walking is silent at T1. A shut door adds 9 m to its hearing path and stops a wander. On v1, shutting a door is itself a 14 m noise | True enough, and v2's lesson. Keep, merged into the instructions. Line 1 reworded on 12-09 for A36: `WALK SLOWLY AND QUIETLY. DO NOT RUN.` (TR4) |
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

**Update 2026-12-09: the show stop (A99) replaces this section's E1–E3 as the first lesson.** Red decided the lamp redesign in 系统设计's chat 灯光怪物指示逻辑: "全部按推荐" (A97–A99; spec `../relay_pursuit/50_lamp_territory.md`, by 系统设计). In that redesign, your room's lamps sagging together means it is near; a block whose lamps are all out, with two warm emergency beams, is its ground; a single bad tube is only an old tube. The run's first encounter opens with a show stop (spec §4.1): the Relay stands 4 s, in a circuit the player can see 15–30 m away, while that circuit clacks off to emergency light and the player's own room sags. A 10-minute learning window follows (§4.2). A40 stands: a sighting, not a chase. Below, this line's part, asked by 系统设计 on 12-09 for 关卡设计.

**What the player must take from it** (the beat's intent):
1. **"That is it, over there."** Its shape, its lit lens, and its stance are seen whole, at a distance where it cannot see the player (beyond its 12 m calm sight). No camera move, no cutscene, no words (R8): the clack draws the eye, and it comes from where it stands.
2. **"Where it works, the lights go out."** The block goes dark while the player watches it stand there. Cause and effect have to be seen together, so the dark block is learned as its ground, not as a failure. Lit cells between the player and the block let the hole read.
3. **"When my own lights sag, it is near."** The player's room sags in the same few seconds, paired with a Relay they can see. The placard's new line 3 names the act: `IF ALL THE LIGHTS DIM AT ONCE, LEAVE THE AREA.`
4. **"I can leave."** The route away stays open: the show circuit lies off the FLOW route, on its far side (C32). Nothing chases, and no lock-on happens beyond 9 m in the window.

What the player should be able to say afterwards: "It was over there; the lights went out where it stood; my lights dipped while it was near." The round-1 questions (`30_playtest_plan.md` §6, "Round 1 of the lamp build") check exactly this.

What it must never teach:
- that darkness hides you or it (the shed block is its ground: keep out);
- that one flickering tube means it (single tubes are decay);
- that it is safe because it is far away (after the 4 s it goes about its real call).

If the player misses the show stop (looking away, a menu), the window's further pairings teach the same lesson again, and the next encounter tries the show again (at most 3; spec §4.1).

**The legend line for its ground** (on the evacuation plan's legend, beside `YOU ARE HERE`, `STAIR (EXIT)`, `SECURITY DESK (KEY)`; words are 叙事设计's, print 平面视觉's after Red lifts the 11-10 hold):
- Proposed: `EMERGENCY LIGHTS ONLY: AREA BEING CHECKED. KEEP OUT.` (zh-Hans draft: `只亮应急灯：正在检查的区域，请勿进入。`)
- It ties to the placard's own fiction, `ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.`, and to 系统设计's proposal that the panel puts the compartment being checked on emergency power. It never says or implies that darkness hides anyone.
- With a glyph: the two emergency beams, drawn as the map's other legend glyphs are.
- The arrow legend (TR4, Red yes on 12-09) fits the same set: `WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM`. Line 3, the ground and the arrows then make one system on one sheet: dim means leave; the arrows show where; emergency light means its area. TR4's two lines went in line 3's reprint (in the game 12-09: 16:57 code, 16:59 art). The ground's line waits until the shed circuits are built, so the sheet never promises what the game does not do.

**Older text of this section (superseded by A40 on 10-30, and by A99 on 12-09), kept for reference:**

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

## 14. Whole-game teaching review (2026-12-09)

**Red's request** (2026-12-09, side chat 钥匙箱逻辑设计): "现在在游戏最开始的时候，没有一个introducing的过程，以至于玩家知道如何拿出手机，以及手机是做什么的。我的游戏需要教程设计，我需要你让总控呼唤出教程设计对话对我的这个游戏进行review，思考那些部分的内容是没有被教学的" (Red means: the player does not know how to take the phone out or what it is for).

**How it was checked.** Five read-only reads of the build's code (main as of 12-09), one per area: controls; world verbs and prompts; the threat, its cues and death; the run from launch to B1; the phone. The design docs were used only to find code; nothing was run. The notes, with file and line for every claim, are in `~/FrontRoomsVisualWork/tutorial/whole_game_review/` (`controls.md`, `world_verbs.md`, `threat_sound.md`, `run_structure.md`, `phone_built.md`), in the line's work folder, outside the repo.
- **T, taught:** a normal first run shows it, in words or on a named control, before it is needed.
- **H, half:** it is shown late (after the player already did it), only in a menu, only on some platforms, without words, or in words that are wrong.
- **U, untaught:** nothing shows it.
- D is the desktop with keyboard and mouse (Mac, Windows, WebGL). P is a pad. Touch is iPhone and iPad.

### 14.1 What a first-time player must know, and where the build teaches it

| # | Lesson | D | P | Touch | Today (evidence in the notes) |
|---|---|---|---|---|---|
| 1 | How to start the run | U | U | T | Touch shows `TAP TO START`. The desktop title has no start line, and a click does not start but removes the legend |
| 2 | Move, look, slow, run, use | H | H | T | One title line on desktop, gone at the first key or click. Pad names show only after the pad is used. Touch has a legend and stick words |
| 3 | Pause, and where to read the controls again | U | U | H | The pause is the settings sheet, opening on GRAPHICS. The PAUSED card with its legend is never shown |
| 4 | Captions and the threat readout exist | U | U | U | ASSIST tab, both off by default. There is no volume row |
| 5 | Who you are, where you are, why you leave, what is here | U | U | U | Nothing, until the plan's fine print `ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.` |
| 6 | The goal: the EXIT stair; locked; its key at the desk | T | T | T | The forced read, the lit EXIT, `NEEDS STAIR KEY`, the key panel |
| 7 | The run has no end, and a catch sends you back to LEVEL 0 in a new building | U | U | U | Every sign says "one floor down"; the caught card says `TRY AGAIN` |
| 8 | The start door locks behind you | H | H | H | `LOCKED` after; `NO REENTRY` is printed on the plan only |
| 9 | Two keys: which is which, and where | H | H | H | The key on the counter is the door key; both lines say `SECURITY DESK`; the stair key hangs behind the counter. §3b fixes this |
| 10 | Read the plan for 5 s | H | H | H | The refusal names the plan, not where it hangs or how long. No progress; a rule draws at 5 s, inside the close-up only |
| 11 | You have a phone, and where it came from | U | U | U | Carried from the first frame; nothing says so. §3b |
| 12 | How to raise the phone | H | H | H | Named only by `TAB  ·  PHONE` / `Y  ·  PHONE` / a pill in a stored plan's close-up, 5.0–7.5 s in. Touch: no button; the edge swipe works from the first frame with no mark |
| 13 | What the phone is for: plans you read, the room you are in; Notes; Documents | U | U | U | §3b's card and the transfer at the read |
| 14 | Phone up: hands full (no E), slow walk; RUN puts it away | U | U | U | Felt only. §3b's card item 3 and beat R4 |
| 15 | The phone drains only while up, and starts under half | U | U | U | §3b's card item 1 |
| 16 | Doors open by walking into them | T | T | T | `WALK INTO DOOR` and the title legend |
| 17 | After an unlock, walk into the ajar door | U | U | U | The leaf stands 10 degrees open with no words, and a second E shows `STEP BACK TO SHUT` |
| 18 | Shutting a door: look at its free half from close, step back | H | H | H | The legend says "step back". The prompt waits for a hidden condition (the latch half, within 1.4 m, 0.3 s). On touch the 1 s hint can never show |
| 19 | Why shut doors; which ones it breaks; never brace one | U | U | U | Plan line 2 says to shut them, not why |
| 20 | A barge and a slam are loud | U | U | U | Different sounds, no words |
| 21 | Slow is silent, a walk is heard, a run is loud | H | H | H | Desktop and pad: the keys are named, the reasons only on the key-map page. Touch: `SLOW · QUIET STEPS` only. Plan line 1 `WALK, DO NOT RUN.` was half wrong from A36 (a walk is heard at 9 m); **since 12-09** (TR4, in the game) it reads `WALK SLOWLY AND QUIETLY. DO NOT RUN.` |
| 22 | Noise calls it from afar (one full sprint is enough); glass and the stair key call it at once | U | U | U | No cue when a call goes out. C07's panel tick (decided 10-21) is not built |
| 23 | It comes anyway: on LEVEL 0 after 150 cells or 180 s, later every few quiet minutes | U | U | U | Hidden by design; nothing says that silence is not safety |
| 24 | The warnings: your room's lamps dip together, then steps and hum, then the lock-on chime | H | H | H | Plan line 3. The chime is explained only by a caption, off by default. Muted, only the lamps and arrows warn |
| 25 | In a chase: run 5 s, break its sight, shut a door; the arrows lead to a door | U | U | U | Arrows flow on desktop, turn only on phones, none on WebGL |
| 26 | The stairwell is safe | H | H | H | Shown by the world, only to a player chased there |
| 27 | Below LEVEL 0 the station is off the route, and the TV's sound leads to it | U | U | U | Nothing prepares it; LEVEL 0 shows the TV and the key in one room |
| 28 | Below LEVEL 0 it is out from the start, and the key take calls it at once | U | U | U | LEVEL 0 never shows a warning or a call to a prompt player |
| 29 | The plan copy on each floor below | H | H | H | It hangs outside the stair, facing away, behind the player walking out; some floors have none |
| 30 | The wall arrows | H | H | H | The plan's legend said `WALL ARROWS, POINT THE WAY OUT`; **since 12-09** (TR4, in the game) it says `WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM`. They turn only in a warning or chase, and lead to the station before the key |
| 31 | The charging set, outlets, docking | T | T | T | `NO CHARGER`, `TAKE CHARGER` and its card, `CHARGE PHONE`. On touch the USE disc reads `TAKE` there |
| 32 | The low-battery tone carries | H | H | H | The charger card only, read after the first warning by most players |
| 33 | What caught you, and what to do next time | U | U | U | The card shows numbers, no cause |
| 34 | END RUN in the pause does not ask | U | U | U | The key map's note only |
| 35 | First-time hints are saved per machine | — | — | — | Stick words, phone cues and key hints never come back on that machine: a second playtester sees none |

### 14.2 The gaps, worst first (how much each hurts the first run)

1. **The opening explains nothing, and the phone has no origin and no lesson** (rows 5, 11–15). The map is the player's main help below LEVEL 0, and 8 of 9 first testers got lost. On touch there is not even a button. → F1.
2. **B1 changes the rules without a word, and LEVEL 0 never shows the threat** (rows 22–23, 27–29). A prompt player meets the first call, the first warning and the first chase on B1, with nothing rehearsed. → F2, F3, and since 12-09 the show stop (A99, §6): the run's first encounter is a staged sighting, followed by a 10-minute learning window.
3. **The noise rules, the core lesson, are never said in play on desktop or pad, and plan line 1 is now wrong** (rows 21–22). Deaths feel random because calls give no feedback. → F2, F4.
4. **A catch teaches nothing, and the stakes are unstated** (rows 7, 33). → F5.
5. **Muted or deaf play loses half the warnings** (rows 4, 24). Captions are off by default, and phones are often played muted. Red decided on 12-09 that captions stay opt-in in ASSIST and never turn on by themselves (F6), so this gap stays open by design.
6. **On desktop the first screen and the pause hide the controls** (rows 1–3, 34): no start line, a legend that vanishes at the first key, a pause that opens on GRAPHICS, and END RUN with no question. Red decided on 12-09 not to change these (F7).
7. **Doors after an unlock, and the hidden pull** (rows 17–20). → F8.
8. **Two keys, and the stair key's consequence** (rows 9, 22). → §3b, F2.
9. **The read's 5 s** (row 10). → F9.
10. **The wall-arrow legend promises more than the arrows do** (row 30), against Red's 10-30 "维持说实话". → F4, decided yes by Red on 12-09.
11. **The phone's other rules** (rows 14, 15, 32). → §3b's card.
12. **Playtests: a second tester sees no first-time hints** (row 35). → F10.

### 14.3 Fixes, as tutorial design

Rows TR1–TR11 in `20_requests.md`, "Whole-game review". Red's decisions are marked "Red" and asked in the 12-09 reply.
- **F1. The reception (§3b).** The last guard's phone lies on the desk; its first take opens a close-up whose card says what it is for and whose row names the raise input; the plan read fills its map; the terminal's sign-in and unlock procedure open the key cabinet (Red's Q1 answer, 12-09). RT1–RT9.
- **F2. Make the call heard: build C07** (decided 10-21: "device sounds, panel tick, hum returning"; the director raises its Called and Restore events, and nothing listens). When a call goes out: a dry tick from the ceiling of the player's room, caption `[ALARM PANEL CLICKS]`. When it leaves after a felt warning: the hum returns, caption `[HUM RETURNS]`. On LEVEL 0 the stair key's take ticks the reception's own annunciator at once, though A40 holds the send. So the first call is heard in safety, and every later call speaks the same way. TR1.
- **F3. The plan copy below LEVEL 0 faces the player stepping out** (or hangs inside the safe landing), on every floor below. Its 5 s read stores the floor's plan, with the station, on the phone, so the phone becomes the guide to B1's station (P2 again). The terminal's key register says that on lower floors the stair key hangs at each floor's security post (RT4). TR2.
- **F4. True words where the keys are named, and on the plan.** The gait words in the legends carry the reason (desktop `SHIFT  SLOW · QUIET`, `CTRL  SPRINT · LOUD`; pad likewise; touch `PAST THE RING · RUN · LOUD`) (TR3). The plan's line 1 becomes `1 WALK SLOWLY AND QUIETLY. DO NOT RUN.` and its arrow legend `WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM`, in the same reprint as line 3: **Red decided yes on 12-09 ("改")**. Words 叙事设计, the re-bake 平面视觉. TR4: **in the game 12-09** (16:57 code, 16:59 art); the gait words (TR3) are not.
- **F5. The caught card says why it came and how it found you,** in the building's alarm-log voice: why (`ALARM: RUNNING HEARD`, `DOOR SLAMMED`, `GLASS BROKEN`, `STAIR KEY REMOVED`, `ROUTINE PATROL`...), how (`LOCATED: BY SIGHT`, `BY CONTACT`), and what next (`NEXT: LEVEL 0 · NEW BUILDING`). The hunter knows why it came. The card is after the run, not the HUD, so rule 11 holds. **Red decided yes on 12-09: "加，用报警记录的口吻".** TR5.
- **F6. Captions: not changed.** Red decided on 12-09: "字母由assit 选项里开，永远不要自动开" (captions are turned on in ASSIST, never automatically). Captions stay off by default on every platform and never follow the device's own setting. TR6.
- **F7. The desktop title and pause: not done.** Red decided on 12-09, "不做": no start line on the desktop title, the pause still opens on GRAPHICS, END RUN still acts at once. TR7.
- **F8. Doors.** `WALK INTO DOOR` on an unlocked, ajar leaf. No `STEP BACK TO SHUT` where a step back shuts nothing (the EXIT, a leaf just unlocked). The pull prompt shows for any open leaf aimed within 1.4 m, not only its latch half. E1, the first door the player passes, is where the pull is first offered. TR8.
- **F9. The read's progress.** The read cue grows over the 5 s, as RG4 first asked: the underline under `KEY AT SECURITY DESK.` draws while the close-up stays open, and is whole at 5 s. A player who leaves early sees how far it got. No countdown and no chime. TR9.
- **F10. Playtests.** The moderator sets STICK HINTS and PHONE HINTS to ON and relaunches between testers (`30_playtest_plan.md`, this line). A RESET HINTS row, or a `-freshPlayer` switch, would make that one step. TR10.
- **Small, for their owners:** the close-up's TEXT key exists only on a handheld (desktop and pad cannot read the plan as text); the desk monitors' hidden E toggle (keyboard only, no prompt); on touch the USE disc reads `TAKE` on the refused door key and on `CHARGE PHONE`. TR11.

### 14.4 Where this line's own docs promised more than the build

- §3 row 0: the title TV that teaches the tune was removed on 11-12.
- §3 rows 8–9, §6–§7: the first send no longer follows the key (A40). §3 row 11: no floor number is painted on the landing (`StencilPainter` is never set), and the plan copy hangs outside the stair, facing away.
- §1 L4 ("walking is silent"): A36 made a walk heard. §1 L10 and the plan's arrow legend: the arrows turn only in a warning or chase.
- §3a: the tent card prints `PLEASE SIGN IN` (which now fits §3b); the door key's tag words exist only on the HUD panel; there is no tag close-up; "T shows the text" works on a handheld only.
- `40_phone_teaching.md`: corrected in its §0 on 12-09 (Y not RB; no touch button since A78; no legend or key-map entry for the phone; the first warning after 75 s raised, not 90 s; stairwell receptacles built).

### 14.5 Playtest evidence, 2026-12-06 (two players; QA/Playtest review's report)

Source: `/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsPlaytestWork/2026-12-06/REPORT_zh.md` (QA/Playtest review, local_668298d8, sent to this line on 12-09). Player 1 used an iPad with a pad and the Chinese interface, on site. Player 2 used an iPhone by touch and the English interface, remotely. Times are recording times. The report is evidence, and Red decides the changes. Against §14.2:
- **Gap 1 (the phone).** Player 1 never noticed `RB  ·  PHONE` in the plan's close-up. Red taught it aloud at 8:18–8:52 ("这个是有说的，你忽略他了"), and the phone was never used again. Player 2 twice could not find themselves on the phone's map. Red, 12:36: "用了一次手机之后就不用了，没什么存在感". §3b's first-take raise and TR12 answer this.
- **Goal (row 6 is less "taught" than the code suggests).** Player 2 learned from Red at 9:01 that the goal is each floor's stair. Asked at 11:00, they gave something like "listen to the music for clues" (an uncertain transcript). Player 1, 9:19: "感觉就是无垠的空间，但是又什么都没法做". At 13:50 player 1 stood about 10 m from the red EXIT door with the stair key in hand, and walked away. The key says STAIR, the door says EXIT. → TR13, and the pass's destination line (RT4).
- **Gap 3 (noise).** Player 1 broke two windows at 22:48 and was caught about 20 s later; only afterwards did Red tell them that sound draws it. Red explained the lamps and sounds aloud at 6:39. → TR1, TR3.
- **Gap 7 (doors).** Red taught the door pull aloud at 20:40. → TR8.
- **Outlets on LEVEL 0.** Player 1 at 1:30: "插座是干什么呢？为什么要插电？" The charger only comes on B1. Since 12-09 `NO CHARGER` is inert until the phone is taken. After that, the night shift note says the charger is at the security post downstairs (RT1).
- **Controls.** Red explained the pad's buttons aloud at the start. At 4:28 player 1 needed to be told to aim the crosshair at the TV. → TR7; and §3b's terminal is now the first, brightest thing to aim at.
- **Language.** In Chinese mode, `KEY AT SECURITY DESK`, `DOOR KEY` / `OPENS THE LOBBY DOORS` and the lost-player sheets were English, and player 1 said at 4:10 that part of the plan "还没翻译成中文". Passed to the session localization.

## 15. Whole-game teaching review, second pass (2026-12-17)

**Red's request** (2026-12-17 08:59 PST, 总控's chat, checked in its transcript 0fa45c6f): "我希望你让一个子对话来打开，就是去 review 整个我们这个游戏的 tutorialization 还有什么样的缺陷和问题，然后去对其进行 critique 以及思考能补充的 aspects。" Done by account E (session local_484f72f6) on the build in main at 12-17 09:01 (nothing committed since the 12-16 23:35 to 12-17 09:01 landings).

**Why now.** Brian's P2 Alpha grade (Canvas, 12-16 20:59, read only): "I spent about 30 minutes lost in the maze and never encountered the enemy, so I left unsure where to go and never felt any tension. Getting lost is part of the intent, but players need enough guidance and pressure to feel the chase. Consider making sure players have an encounter with the enemy the first few minutes to establish it's presence." Two complaints: **guidance** (where to go) and **pressure** (meet it early). The 12-17 round (Red's 「就这么改」, 12-16 23:47 and 23:48 PST in 总控's chat) answered pressure with a batch of systems in one night: the first sighting (territory lamps on), the director guarantee, Run! rooms by floor, W7 screen interference, the floor-1 set piece, three anomalies with one meaning each (ringing desk phone, warm coffee, the CRT showing your back), hiding, forged (HOLLOW) arrows from B2, and the phone's RULES page and RECORD. Apart from the set piece, none was designed with a teaching beat; each was given a meaning in its doc.

**How it was checked.** Four read-only code audits of main (the threat and its cues; the phone, reception and codex; world verbs and the new signs; the run, goal and floors), file and line for every claim, appended to the 12-09 notes in `~/FrontRoomsVisualWork/tutorial/whole_game_review/` (section "2026-12-17 second pass" in threat_sound.md, phone_built.md, world_verbs.md, run_structure.md). Player evidence read again: the 12-06 report (§14.5), the Jinqi session (recorded 12-07 on that day's build, subtitled 12-16: `~/FrontRoomsVisualWork/iconography/playtest_recording/discord_jinqi_1216/Subtitles/Jinqi_reviewed_events.json`, 221 lines, and frames from the source), the teacher's six 12-16 comments, and the bots (the Relay off the map about 88 % of the time; with Relay v1 players were caught in 62-131 s).

**The Jinqi session, 12-07 build (desktop, mouse, Chinese, ASSIST captions on).** Read the plan at 3:04 and took the door key; never knew a second key existed; 16:51 on LEVEL 0 with one key, caught at 1011 s ("40 zones, 1 key"); on the retry Red told him aloud to read the plan, he found the stair key and B1's station within two minutes, and was caught on B1 after 322 s. Moments that bear on teaching:
- 3:38 "我能蹲下前进吗？": the gaits taught aloud (Shift slow, Ctrl fast); 3:57 the door pull taught aloud.
- 5:15 Red: "你觉得你现在要做什么？" Jinqi: "有什么能交互的东西。" (no goal at minute 5).
- 5:32 and 11:04: the lamp flashes read as a puzzle to investigate, "我得研究一下这闪光是哪儿来的", then "我觉得是裂开的墙纸的东西". A warning learned as a clue: he walks toward it.
- 7:02-7:26: with ASSIST captions on he followed its states by the captions ("它猎杀", "它撤离"); "如果我不开字幕，是不是就不知道它来了？" Red: "对…就是靠听".
- 8:16 "我怎么打开手机？" (taught aloud at minute 8); 8:58 "这个地图我怎么看？我应该去哪里？"; 10:31 "圆圈是什么意思？".
- 11:20 "我觉得可以加一个雷达，它来了手机会响…不出声，但是手机闪屏之类的" (he had no warning he trusted); 11:40 Red: "我发现很多人都看不懂这个平面图".
- 12:55-12:58 "我是不是错过了很多东西？…感觉我失败了".
- 14:29 "有没有那种可以发出声响的小东西？" and 15:02 "距离不是危险，声音才是": the noise rule learned at minute 15, from captions and talk.
- 19:59 "它会把我引导到怪物那个方向吗？" (the arrows); 20:38 Red: "你刚刚迷路很久，小箭头一直都没有"; 20:53 "在我眼中，它只是一个墙纸".

### 15.1 Closed or better since 12-09 (checked in code)

- **Where the phone comes from, and nobody leaves without it** (RT1 mostly): set 20 says to pick up the guard's VISITOR phone first; no sign-in or unlock while it lies on the desk (`FrontRoomsMap/FrontRoomsMapWorld.ReceptionDesk.cs:471`); the TV goes silent at the first terminal use.
- **Two keys, one place:** both keys hang in the cabinet; the unlock page names hook 8 (lobby doors) and hook 11 (Stair A); the key panel names the key in hand (§14.1 row 9: H to T). The 12-07 failure (the stair key hidden on a plate behind the counter, 17 minutes on LEVEL 0 with one key) is much less likely, but see 15.2 item 1.
- **The goal in one line** on the terminal pass: "Evacuation: on every floor find Stair A and go down." (row 5: U to H).
- **TR4** (plan lines 1 and 3, the arrow legend) and **TR5** (the caught card's alarm log, desktop and touch: WHY, HOW, NEXT; row 33: U to H).
- **Exposure to the Relay:** territory lamps and the show stop live (`territoryShed: 1`), the learning window on, the director guarantee, the floor-1 set piece. A player now meets it, or its ground, far more often in the first minutes.
- **The last guard's memos** (B1-B6) carry a per-floor hint (`{GUARD_HINT}`) and pay exploring players; **RECORD** gives depth a score; the **RULES** page keeps what was learned.
- Small: a mouse sensitivity row (25-200 %, the 12-07 tester could not turn it down); A88 took the HUD room label out; the phone on the key map; the lost-player arrow on the raised phone's map; a known EXIT pinned to the map's edge.

### 15.2 The critique, worst first (how much each hurts a first run)

Status words: **open** (a 12-09 gap still there), **new** (a risk the 12-16/17 landings brought), **partly closed**. Evidence paths are in the four "2026-12-17 second pass" notes.

1. **Where to go is still the biggest hole, and two of today's changes make it worse** (open + new). Brian's first complaint ("unsure where to go"). What the player fails to learn:
   - floor 1: the door key alone opens the reception (`FrontRooms3DGame.Reception.cs:369-376`), and the EXIT's refusal `LOCKED · NEEDS STAIR KEY` never says where the key is (`Rendering/UI/FrontRoomsKeyHud.cs:122-123`); the goal has four names (EXIT, Stair A, stair door, STAIR KEY; TR13), and the 6 in STAIR A plate is about 10 px at 10 m;
   - the phone's map draws the plan's YOU ARE HERE ring where the paper hangs, not where the player is (`FrontRoomsMap/FrontRoomsMapWorld.Phone.cs:432`), with no legend: "圆圈是什么意思" (Jinqi 10:31), "我不知道我在哪" (12-06, twice);
   - below LEVEL 0 (TR2 open): the plan copy hangs behind a player walking out, is a generic TYPICAL FLOOR sheet, its north arrow is 180 deg off on walkable-stair floors (walkableStair is on), and its read stores a schematic with no station on the phone;
   - honest arrows turn only at warning stage 1-2, in a chase or after 90 lost metres (12-06: none on screen for 16 minutes; Jinqi: "在我眼中，它只是一个墙纸").
   - Worse since 12-17: with Run! rooms on, the lost-player re-plan is refused on every floor (`FrontRooms3DGame.LostHelp.cs:126-136`); from B2 about 35 % of arrow turns, lost leans included, are forged (item 5).
   - Why it matters: being lost is the game's only tension until the Relay is understood (8 of 9 in October; 2 of 2 on 12-06; Jinqi; Brian). A lost player who also meets the Relay without understanding it reads the game as unfair.
2. **The Relay is now shown, but nothing names what the player sees** (partly closed + new). Exposure is not understanding.
   - The set piece is a silent film: no steps (the rig sounds only while Released), no ring (`FrontRoomsAnomalies.RingHeard` is never set), the phone 18-24 m from the glass with a 3 x 2 mm lamp, no W1 sag in the reception (warning stage stays 0). The Relay faces the pane for 2.6 s and walks away for no visible reason (`FrontRooms3DGame.SetPiece.cs:39`). Likely read: "it saw me and did nothing; glass keeps me safe". It never ties to the player's own noise. It is missed if the pane is not looked at within 90 s of the first key, or if no gallery fits the seed; and the codex's lights-out rule probably cannot be learnt from it (the seal box blocks the shed's line test, `FrontRoomsTerritoryLamps.cs:745`).
   - The other cues have no words at the moment they appear: the room's sag (paired with the Relay only at the show stop, about one first send in two), steps, hum and the lock-on chime (words only in opt-in captions), the W7 screen tear on CRTs and the phone (no words anywhere), the shed circuit (words in the B2 and B6 memos), the ringing desk phone (silent; words on B3), the Run! room's alarm (its ALARM ZONE card, then the rule only after the first trip).
   - Evidence: Jinqi read the lamp flashes as a puzzle and went to find their source (5:32, 11:04), then asked for a radar (11:20): he had no warning he trusted. With ASSIST captions on he followed it by the captions; without them, "那我怎么知道它什么时候会来？". On 12-06 Red explained the lamps and sounds aloud.
   - Why it matters: Brian asked for an encounter "to establish its presence". A presence the player cannot read does not make tension, it makes noise; and seven new signs at once make it worse (items 7, 8).
3. **"It comes to sound" still has no feedback, and the guarantee now seems to contradict it** (open + new).
   - C07's call tick (TR1, decided 10-21) is still not built: `Relay/Clicks` and `Relay/Stinger` have no caller; the moment a call goes out shows nothing.
   - The guarantee brings sweeps to 10-14 m ahead of a quiet player with no word (`FrontRoomsRelayDirectorPolicy.cs`), so plan line 1 (`WALK SLOWLY AND QUIETLY. DO NOT RUN.`) looks false. The only words are `ALARM: ROUTINE PATROL` on the caught card. "Perceived" counts what the game played (a brownout in a shed cell where the sag shows nothing; stage 2 while muted), not what the player understood.
   - A ringing desk phone (B1+) is a real call from a cause the player cannot see or hear, and can be the run's first send. The stair key's take says its consequence nowhere before or at the take on any floor; on floor 1 the `SILENT ALARM` plate now hangs by an empty hook.
   - Evidence: Jinqi said "距离不是危险，声音才是" at minute 15, from captions and Red's talk; on 12-06 a tester broke two windows and was caught 20 s later, and learned why only afterwards.
   - Why it matters: the noise rule is the game's core decision (quiet and slow, or fast and loud). If silence is punished like noise, players stop believing it.
4. **The phone is the main teacher, but the game raises it for the player and never says how** (partly closed: its origin; open: the raise).
   - The first take raises it (`FrontRooms3DGame.Reception.cs:450-455`); the hand-off card with the raise row (RT3) is not built; after the first put-away a keyboard or pad sees nothing until a stored plan's close-up shows `TAB · PHONE` (touch gets the edge mark); the title and pause legends do not list it (RT8); TR12 (the lost watch names the phone) is not built; lessons 14 (hands full), 15 (drains while up) and 32 (the tone carries) are untaught.
   - RULES is a DOCUMENTS entry: a rule is learned silently, shown as `1 NEW` inside DOCUMENTS only. The memos that carry the stairwell, Run! and phone lessons wait on office terminals the player may never read.
   - Evidence: Jinqi at 8:16 "我怎么打开手机？", at 8:58 "这个地图我怎么看？我应该去哪里？"; 12-06 "用了一次手机之后就不用了".
   - Why it matters: since 12-17 most of the written teaching lives in the phone (plans, memos, RULES); the less the phone is used, the less of it is ever seen.
5. **Lying arrows arrive before honest arrows were ever learned** (new). Red's choice stands (12-17: 「同时不可信的箭头应该不一样」, then 「空心，批准落地」); what is missing is the teaching. From B2, 35 % of turn episodes start a forged set (each stage-1 entry and each lean rising from 0, at most 3 a floor) that leads 3-12 cells into a dead end, with no check of which side the Relay is on (`FrontRoomsWayCueDriver.cs:97-101, 700, 724`). Nothing says hollow means false; a room never shows both styles at once; the printed legend `WALL ARROWS, POINT THE WAY WHEN THE LIGHTS DIM` is now false a third of the time; the guard's hint says to follow the arrows. A forged set at a stage-1 entry can lead a warned player into a dead end while it comes. Evidence: 12-06 read the arrows as "only when chased"; Jinqi asked "它会把我引导到怪物那个方向吗？". Precedent: Dark Souls lets its messages lie only after its tutorial's messages were honest.
6. **Hiding is taught the wrong way round** (new). The only teacher is the prompt `E · HIDE`. The codex line `HIDE WHEN IT COMES.` names the moment when going in is heard (6 m of path) or seen (0.1 s), either of which sends it for a look that catches (`FrontRoomsMapHunter.Hide.cs:557-579`); the rule is filed at the first hide even with no Relay out. Going in plays no sound (the caption `[DESK CREAKS]` plays alone), `[IT CROUCHES]` posts through walls within 20 m (a rule-11 leak), raising the phone inside gives the spot away untaught, and a catch in a spot reads `LOCATED: BY SIGHT`.
7. **One look, two meanings, in three places** (new), against "one sign, one meaning": a tripped Run! room (run through it) and a shed circuit (keep out) share the mains-out look with twin-head pools, while the B2 memo says to keep out of emergency-lit rooms; the CRT that shows the player's back (meant: you have been here) also breaks up for W7 (it is near), and a grey camera behind the shoulder reads first as "something is behind me"; the phone's W7 bands reuse PlanGarbled's rows. And the phone's YOU ARE HERE ring (item 1).
8. **Signs come before their words** (new). The phone rings from B1, its words are on B3; the coffee from floor 1, on B4; the stairwell is safe from floor 1, said on B5; the first Run! room is dealt on B1 and B1's memo has no Run! line; the CRT's words are only on B1's guard terminal. And the codex can file a rule the player never perceived (the silent set piece files IT GOES TO A RINGING PHONE).
9. **The calm start is thinner, and A40 has a gap** (new; Red decides). The floor-1 gate's fallback is now 90 s after the reception's unlock (was 180 s after the start door). The first send hunts to the reception's take point and may step 12 s after the stair-key take with the player still inside (`FrontRooms3DGame.RelayV2.cs:286, 305-307`); the V2 first-send grace does nothing. A player reading the terminal's memos after the unlock can be chased inside the reception about 90-110 s after it. Meanwhile a brisk player can leave floor 1 before the gate, so their first live warning comes after B1's key take (about 4-6 min), and the set piece is their only early sighting.
10. **Playtests do not test the default game** (open + new). ASSIST captions and the threat readout work as a radar (the readout shows `IT 23 M / TIER 2`; Jinqi read "32 米，31 米" aloud; Red at 7:02: "因为你开了那个辅助字幕，相当于随时就能知道它在哪"). Hints, RULES and RECORD persist per machine with no reset (TR10), so a second tester starts with the first tester's rules and record.
11. **Verbs still taught aloud** (open): gaits name keys without reasons on desktop and pad (TR3), the door pull and the ajar leaf after an unlock (TR8; the EXIT, which cannot be pulled, still flashes `STEP BACK TO SHUT`), glass not marked loud (TR3), the read's 5 s without progress (TR9). On 12-06 and 12-07 Red taught gaits and doors aloud.
12. **Small** (TR29): the touch caught card says "Caught in Level 4 / Office." on LEVEL 0 or B floors (the zone kind's old name); the first run to reach B1 gets no landing flash; neither caught card shows the RECORD; "the run has no end" is never said; MAP_GENERATION.md says the show stop and walkableStair are off (both on).

### 15.3 What to add (F11-F24; rows TR14-TR29 in 20_requests.md)

The pattern behind most of 15.2: a sign is given a meaning in a doc, then shipped without the three steps a player needs (**see it paired with its cause, in safety; hear or read its name at that moment or the next safe one; use it once before it is tested**). Every new sign should get those three, on the floor where it first appears. Order below: what to do before the next playtest, then next, then after P2.

**Before the next playtest (cheap, high value). Red, 12-17 18:08 PST, this line's chat: "先做这 6 条" (F11-F16 = TR14-TR17, TR24, TR26 go first; 总控 arranges them).**
- **F11 · The set piece with sound and a seen cause** (TR14, P0; 关卡设计, 声音设计, 游戏视觉; about 1 d). The ring heard and the far phone visibly ringing; its steps through the glass; the Relay turns on the ring's first burst; the reception's own lamps sag while it stands (pairing "my lights sag" with "it is near", safely); the lights-out rule learnable through the seal. Option for Red: the player rings the phone from the terminal, so the cause is theirs. Reference: A Plague Tale: Innocence teaches its distraction (a stone thrown at metal pulls a guard away) in a staged, safe space before any stealth test. A40 holds: the Relay behind sealed glass cannot chase.
- **F12 · Name each rule at the next safe moment** (TR15, P0; 交互设计, 关卡设计; about 0.5 d). A rule learned since the last landing shows on the next stairwell's flash; the caught card names the rule the catch taught; a dot on the phone's strip until RULES is opened; learn conditions tightened (hiding with the Relay out; the ringing phone only when heard or seen). Rule 11 holds: nothing at the moment of a Relay event. References: Resident Evil's save rooms (the safe room is where you take stock); Hollow Knight's Hunter's Journal (an entry after the fight, read when safe); Spelunky's death recap (the killer named).
- **F13 · One name for the goal, and the lock says where its key is** (TR16, P0; 叙事设计, 关卡设计, 游戏视觉; about 0.5 d). Reference: Resident Evil 2 (2019): a locked door and the map show which key it needs.
- **F14 · The phone's map shows the player, and has a legend** (TR17, P0; 交互设计, 信息设计; about 0.5-1 d).
- **F15 · Words on the floor where the sign first appears** (TR24, P1; 叙事设计, 关卡设计; about 0.5 d). The last guard's memos are the right device: Five Nights at Freddy's has the previous guard explain each night's new rule in a recorded call on the night it starts.
- **F16 · A fresh player for every playtest** (TR26, P1; 设置菜单, 交互设计; this line's kit; about 0.5 d).

**Next**
- **F17 · Make the call heard, and say it patrols** (TR19 with TR1, P0; 声音设计, 关卡设计, 叙事设计; about 1-1.5 d). Reference: Mark of the Ninja draws every sound's reach as a ring, so the player sees which noises an enemy heard; the panel tick is this game's period version.
- **F18 · The way back to the phone on keys and pads** (TR18, P1; 交互设计; about 0.5 d). Reference: Alien: Isolation hands over its motion tracker in safety and prompts its first use before it is needed (T91).
- **F19 · Honest arrows first, then the lie with its tell** (TR21 and TR20, P1; 游戏视觉, 关卡设计, 系统设计, 叙事设计, 平面视觉; about 1-1.5 d). References: Dark Souls (the first area's messages are honest; messages that can lie come later); Portal (the Rat Man's scrawls are a second voice beside the official signs, first met in a quiet den); Half-Life 2 (the resistance's lambda marks are learned early as the safe way).
- **F20 · Hiding said as it works, and offered once** (TR22, P1; 交互设计 · 躲藏, 叙事设计, 声音设计; about 0.5-1 d). Reference: Alien: Isolation introduces lockers and desks before the alien hunts in earnest, and adds the lean-back prompt only when it inspects your locker.
- **F21 · One look, one meaning** (TR23, P1; 游戏视觉, 关卡设计, 交互设计; about 1 d). Reference for the CRT: P.T. tells you that you are looping by showing the same hallway again, slightly changed; a stamped recording of your first pass says "you were here", not "it is behind you".
- **F22 · A curriculum by floor** (within TR24 and the per-floor flags, P1; 系统设计, 关卡设计; about 1 d). One new sign per floor, its first time staged in safety and named there: floor 1 its look, its ground and "my lights sag"; B1 the call (tick) and the first Run! room with its card; B2 hiding and the ringing phone; B3 the CRT loop marker and the first forged arrows; deeper, the mixes. Today B1 opens ringing phones, Run! rooms, hide spots, W7, the coffee and the CRT at once. References: Celeste and Portal (one new element at a time, safe first, then combined); Alien: Isolation (the alien's behaviours unlock over the game).
- **F23 · No first send into the reception** (TR25, P1, Red decides; 关卡设计; about 0.25 d).

**After P2**
- **F24 · A lure** (TR28, Red decides; 系统设计, 关卡设计; about 2 d). Players ask for "a small thing that makes noise" (Jinqi 14:29); the desk phones already pull the Relay. A phone the player can ring turns the noise rule into a tool. References: A Plague Tale: Innocence, The Last of Us (bottles and bricks).

### 15.4 Rule 11 and A40

No proposal above bends either. The review found these existing bends or edges, for Red and 系统设计 (TR25, TR27): the ASSIST threat readout shows the Relay's distance in metres and its state; captions name its states and directions; `[IT CROUCHES]` posts through walls (fixed by TR22); W7 on the phone is Relay state on the phone, chosen by Red on 12-17 (「重新打开 W7：敌人靠近时，办公室的 CRT 和你的手机屏出现干扰」) while `system_design/player_phone.md:9` and systems.json still say the phone never varies with the Relay, and under Reduce Flashing its snow is a three-step meter; a RULES card can slide in at a Relay event while DOCUMENTS is up (fixed by TR15); the floor-1 first send can step into the reception (A40, TR25).

### 15.5 How the next playtest checks it

Add to `30_playtest_plan.md` §6's round questions (no hints on lights, sounds, arrows, phone or hiding; ASSIST at defaults; a fresh player, TR26):
- Q8: "Was there a moment you first saw it? What was it doing, and why did it go where it went?" Target: at least 6 of 9 name a sound as the reason (the set piece's purpose).
- Q9: "What makes it come to you?" Target: at least 7 of 9 name noise; and "Does staying quiet keep you safe?" at least 5 of 9 say "for a while; it makes rounds".
- Q10: "When the screens or the phone broke up, what did that mean?" and "Did you ever see yourself on a screen? What did that mean?" Report the readings; target 0 who read the screen feed as the Relay.
- Q11: "Did the arrows ever lead you wrong? How could you tell?" (B2 and deeper only.)
- Q12: "How do you take out the phone? What does the circle on its map mean?"
- Events: time to the first `perceived` row, `setpiece` seen or skipped, the first hide, the first RULES opened, the floor reached in 15 minutes.
