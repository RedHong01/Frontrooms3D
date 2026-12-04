# 20 · Tutorial: requests to each line

Written 2026-10-22 by 教程设计. These implement `10_proposal.md`.

**APPROVED by Red, 2026-10-22,** in the 教程设计 chat (`local_c160c950-9b0e-4f15-ad77-95c2e4930c87`): "全部按推荐（T1=A，T2=E1，T3 静止屏，T5 去掉文字卡，T6 标题电视带声音）".
- Every row below is approved, except **V7** (E2 was not chosen).
- A message from me is not Red's approval (COMMON rule 15); each owner checks Red's words in this chat.
- **2026-10-29 evening (总控 A tracking, switch #8): the first room is LIVE in main.** Checked in LANDINGS, with the hashes spot-checked.
  - Switch-on 19:17: Level0 stationModule = Station_FrontDesk_4x4. It brings A26 + M2, M3, M4 (floor 1), M5, M6, M7, Red's Q1 = b and A35 (B floors: EXIT unlocked, no zone keys). MIT 373/373; autopilot exit + station, seed 2554, PASS.
  - Visual side: V1 station-look-v1 19:11, A13 exit chain 18:54, station entrance frame 20:14.
  - C-1 take spot 19:22. C33 Tall-hall arches 19:33 (R7 Tall 41.9 → 5.0 %).
  - crt_tube (title TV, T6 side) 19:59. D1.6 door/lock/key kit 20:07 + C-2 map contract 20:23 (real keys, incl. the station key on its hook).
  - Sound: S2/S3/S5 landed 17:24; S4 waits for V2.
  - Still open: V6/G3 landing copies + floor numbers, the station paper atlas (alarm plate / register), L10 first arrows on floor 1, and stations on B floors (M4 B1+, not planned). (V2's TV collapse and S4 are in: see the 10-30 audit below.)
  - **M7 REPLACED (Red 10-30 11:38, 关卡设计 chat, verified there via AskUserQuestion):** "我不希望在玩家onboarding的时候就被追逐，最开始的阶段应该是玩家开始熟悉游戏的阶段". Floor 1 sends no hunter until 150 explored floor-1 cells OR 3 min after the start door shut, whichever comes first. The run's first real chase keeps the gentle arrival (C32) wherever it happens, B1 included. This replaces the Left (key + 2 cells out) / 150 s / A15 gate. **LANDED 2026-10-30 12:41 as A40** (MapHunter dc88b1df, Game e51939cc, RelayDirector 2c23228d; 系统设计 systems.json 2026-10-30c). Floor-1 copy: research/narrative/60_onboarding_floor1_copy.md (叙事). §10's "EXIT within N s of the take" metric now also needs "time to the first send".
  - **2026-10-31: M4 B1+ (B-floor stations) BS1–BS3 LANDED 00:55 (关卡设计), inert** until 游戏视觉's Waiting/Desk modules fill profile stationWaiting/stationDesk. Once live, B floors get a station with the floor key + a locked EXIT, so the goal is restated below floor 1 (teacher-gap item 7). Station paper atlas bs7 LANDED 01:16 (游戏视觉; 平面视觉 art): the alarm plate, register and tent card are no longer blank (teacher-gap item 8). Rule 25: tested together at the stopping point.
  - **2026-10-31 11:58: B-floor stations SWITCHED ON** (Level0 6fb270d3; 游戏视觉 BS4 modules Station_Waiting_3x2 + Station_Desk_3x3 landed 11:56). B floors now carry a station with the floor key and a locked EXIT. This supersedes Q1 = b's "EXIT unlocked on B floors until their stations exist": the condition is met. Not tested yet (rule 25: combined test at the stopping point).
  - **2026-10-31 13:12: V6 (landing placard copies) LANDED** as 游戏视觉 bs6_landing_placards. From LEVEL B1, every stairwell landing hangs the evac placard at P1 west on the map side. Painted floor numbers (G3): check whether bs6 includes them. Combined test pending.
  - **T6 title TV LANDED 21:15** (Kit_CRTTV on a bracket, title room 1 end wall, Attach TitleTV; RoomStream adb9f3fd).
  - Teacher-notes gap check: `Documentation/Takeover_2026-10-18/reviews/TEACHER_NOTES_GAP_20261029.md`. **§10 metrics need a new measure:** "station within 90 s" is trivial now; use "EXIT within N s of the take".
- **B-floor stations are scheduled** (Red 10-30 "排进下一批"): rows BS1–BS13 at the end of this file.
- **2026-11-22: reception gate (Red).** A forced, unskippable read of the evacuation plan in the first room, and two keys: the reception doors' key on the security counter, the stair key on its hook as before. Design: `10_proposal.md` §3a. Asks RG1–RG9: "Reception gate", below "Door lesson". **D1 decided** (Red, 11-22 about 15:00 in 总控's chat, relayed by 总控: "特写累计 5 秒"): the close-up open 5 s in all. **D3 decided:** once per launch (Red, 11-22, 教程设计 chat: "每次启动一次"). Routed by 总控.
- **2026-11-01: door lesson (D4 legend) decided.** Placement, measure and asks DL1–DL4 are in "Door lesson" below the B-floor rows. Red's door picks 1C and 6B bind. **Built in main by 11-04** (verified by reading, 教程设计 E: `FrontRooms3DGame.BodyDoors.cs:10-13`, `FrontRooms3DGame.cs:3661-3775`, `FrontRoomsTouchControlsView.cs:1395-1434`, nine tables); the combined test is still due.
- **Status 2026-11-01 (教程设计, LANDINGS to 13:58): the B-floor batch is in main, none of it run.** BS1–BS3 00:55 (inert), BS7 station paper 01:16, BS4 modules 11:56 with the switch-on 11:58, BS5 per-floor dress 12:44, BS6 landing placards 13:12 (base print + token patches 14:00), BS8 sheets and BS10 strings 10-30. **Still open:** G3 painted floor numbers (no LANDINGS row says they landed; BS6 hangs the placard with its LEVEL token only), BS3's B1–B2 bot numbers (not sent to 教程设计), BS12 (phone path on a B floor, 交互设计), BS9 (声音设计: no code, a row of its combined test), L10, L6/L7, C23 step 2, S5 on a device. The three bullets below that say B floors lack stations, placards or the paper atlas carry a "Changed 11-01" note.
- **Open after the 10-30 audit (教程设计, checked in main 8d6dd533 + LANDINGS to 23:21):**
  - **Corrected:** V2 and S4 are in. The take calls `FrontRoomsStationDress.OnKeyTaken` → `ScreenVideo.PowerOffForGood` (collapse, stays off), and `FrontRoomsScreenSound.End` plays `Screen/PowerOff` + `[TV SWITCHES OFF]`. Read in code, no dedicated test; the +0.4 s beat is not checked.
  - **The beacon's far band is barely experienced:** Floor 1's TV stands in the first room, and B floors have no stations (A35; M4 B1+ unplanned). Only a player who leaves the room without the key hears it through walls. **Changed 11-01:** B floors now have stations (BS4 switch-on 11:58), so the far band is first heard there; BS9 is 声音设计's combined-test row (no code).
  - **L10:** no arrows on Floor 1 for a prompt player (they turn at stage ≥ 1 or in a chase, and A40 keeps the hunter away). Open since the teacher gap report.
  - **L6/L7 land on B1, not Floor 1,** for a prompt player. Bots: first chases 8 of 8 caught on v1. C37's longer hold is behind `FRONTROOMS_RELAY_V2`, not live until the flip.
  - **B floors:** no placard at all (`FrontRoomsPlacard.Prepare` runs only from the title stream's `EndStreamAt`; art `sheetA_phase0_B1/` waits for V6). Desk monitors still play the ad there (T3 holds on Floor 1 only). The goal is not restated below LEVEL 0. **Changed 11-01:** the placard (BS6) and the restated goal (BS4 stations) are in; desk monitors other than the station TV are unchecked.
  - **Station paper atlas not landed:** the rack's `SILENT ALARM` plate (`10_proposal.md` §4.7) and the register are blank. **Changed 11-01:** BS7 landed 10-31 01:16 (atlas, plate, register).
  - **C23 step 2** chevron signs: not landed.
  - **Not run on a device:** phone turn-only arrows (23:14), the beacon's handheld mix (S5).
  - **No human playtest round yet.** The plan, moderator sheet and form REV wait on Red's answer to `reviews/TEACHER_NOTES_GAP_20261029.md` (trust stance + plan).
- **Amended 2026-10-22 15:3x (first room):** Red, 叙事设计 chat 15:24: "按推荐，第一个房间选方案 1" (option 1 of `research/station/NOTE_1022_first_room_tutorial.md`). Rows M2, M4, M7 and V1 changed (marked). Owners check Red's words in that chat (transcript 23146057).
- **2026-10-22 15:39: C22 LANDED in main** (关卡设计: EXIT + stairwell + floors, C23 step 1, 叙事 strings v1.1; Game 670219ab, MapWorld 10f71ffc, `FrontRoomsExitPlanner.cs`, `FrontRoomsStairwell.cs`; lean suite green incl. EXIT 300/300 and -autopilotExit 2554 over three floors). The EXIT is unlocked until M3. Phase 1 rows (M3–M8) are unblocked on the map side. V1's lens hook `_FR_LampDip` landed 15:40. The phone key-tap line is held: 6 broken-door touch checks fail with it (with 交互设计).
- **2026-10-22 16:3x, L11 (stairwell = safe zone; Red, 游戏视觉 chat 15:47):** taught by the world, not text (`10_proposal.md` §1 L11). Owner asks: 关卡设计: the Relay never enters a stairwell, and when it chases the player to the stair door it **stops at the door in sight or earshot and turns away** (no clipping, no vanishing), so a chased player learns the rule by surviving it once. 声音设计: the hunt sounds fall away once the steel door latches; no warning plays inside. 游戏视觉: steady stairwell light (look A); no dips through the door. No placard line is added.
- **2026-10-22 15:52–16:05, landed in main** (LANDINGS, checked by 教程设计 after switch #4):
  - **G1** (关卡设计 15:52): `MapRootFor` prefers a Standard root whose door cell's west edge is Open, so the placard's P1 west exists; the validator fails a seed without it.
  - **`FrontRoomsHudStyle`** (游戏视觉 15:52): X2's keyline gate.
  - **G1b + stairwell safe zone + L11** (关卡设计 16:05): floors 2+ use the west stair-door placard spot. The Relay walks to its stand at the stair door, stops 1.2 s facing it (`StoppedAtSafeDoor(feet)`), then walks 4 m off (`SafeDoorBeat`, max 8 s), never parking or vanishing meanwhile. The seal waits for that beat. Tests: interaction 279/279, 100 seeds, EXIT 300/300.
  - **L11 sound** (声音设计 17:06, CodeVersion 2026-10-22.4, play-mode check 12/12): in the sealed stairwell the player hears the hunter's real steps reach the EXIT door (muffled by it), one dragged step as it stops, then the steps going away. Hum out, Tension at its floor, no WarnBurst groan or caption. Matches `10_proposal.md` L11.
  - **游戏视觉 17:4x:**
    - the Bayon `·` fallback LANDED 17:44, so X2's last visual gate is cleared;
    - V2 + V3 (CRT beacon mode, light, VL245) are running as wf_baf2df8e-59f;
    - V1 follows 关卡设计's final first-room plan (FD-b; plan §4.9).
    - **平面视觉 18:0x:** the regenerated underprint is in the repo (Phase 0 md5 be0a97b2 / 2654943a; expected dark ratio about 1.5). Its quality call: the sheet **lands at 游戏视觉's repack**, even if the in-game number misses 1.30, which is then recorded as a temporary exception. No hold into the playtest window.
    - **The Phase 0 sheet swap was on HOLD (superseded by the line above):** it fails the dark check (A4 0.920 vs the 1.30 bar; v3 reads 1.430), and 平面视觉 is asked for paler glow ink. 教程设计's input: the live v3 sheet calls the start door EXIT on every run since C22, so if the regen takes more than about an hour, land Phase 0 with a recorded temporary dark-ratio exception and follow up.
  - **M1 LANDED 17:37** (关卡设计 + 交互设计 joint, LANDINGS): the CalmHint card is gone on every platform; desktop `ControlsLegend` "WASD  MOVE    MOUSE  LOOK    SHIFT  SPRINT    E  USE" (Game :186). Verified by 教程设计 in code.
  - **X2 LANDED 20:2x** (交互设计, LANDINGS): phone title/pause legend + stick teaching words (SLOW · UNHEARD; RUN preview), retiring after a counted creep once the Relay is out, or on the first crossing / after 4 s. Settings › STICK HINTS brings them back. All three of 教程设计's build notes are in. iPhone, Android 20:9 and iPad 153/153 each; VL415–VL416; rules in INTERACTION_DESIGN.md "X2 on phones".
  - **Not landed yet:** the Phase 0 sheet swap (lands at 游戏视觉's repack, above), M3–M8, V1–V5, S2–S5.
- **2026-10-22 20:41, V4 LANDED** (游戏视觉, v4_desk_still, 21 paths; Roslyn macOS + iOS 0 errors). Inert until 关卡设计's M4 adds **`FrontRoomsMapWorld.FloorHasStation`**; until then desk CRTs keep Ad_03 and the title TV is unaffected (the staging decided 10-22). Phase 0 placard repack restarted (wf_102c411b-5ed), first-room 61 rev 3 finish restarted (wf_e0585168-580).
- **2026-10-22 21:03, Phase 0 placard LANDED** (游戏视觉): the start-door sheet is now sheet A Phase 0 with G1, so v3's wrong rule (start door = EXIT) is gone. Blackout reading at the usual start spot (277, 6): 1.466 / 1.310 (bar 1.30). At the dimmer spot (85, 2) it landed as the agreed exception; 平面视觉 shipped a 5 % lighter band ink (~1.32 predicted), repacked as a texture swap. The partial-dark case at (85, 2) stays a recorded exception, as with v3. Line 4 stays `EXIT BY STAIR, / ONE FLOOR DOWN.` until M3 locks the EXIT.
- **2026-10-22 21:11, Red's first-room answers** (游戏视觉 chat, all as recommended; recorded at the top of `research/station/61_for_red_first_room.md` and in systems.json z20): (1) **N = 2, with the key condition kept** (M7); (2) **the key-take cluster first, then the Floor 1 first room + start group + M3/M6/M7 land together as one set**, after whole-set verification; (3) the station light layer: test first, turn it on for all platforms if the TV light leaks; (4) Floor 2+ stations: direction B on Level 0 floors, A on Office floors, walls 2 everywhere. §18 downloads were not approved.
- **Order:** Phase 0 rows first; Phase 1 rows after 关卡设计's C22 stairwell minimum. All after the Alpha. Each owner lands through its own claims in LANDINGS.md.

**Columns.**
- **Ph** = phase: 0 needs no new system; 1 is the Option A core; 2 is later.
- **Days** are ESTIMATE, for the owner to correct.
- Everything lands after the Alpha.

## 关卡设计 (map, game loop, Relay code)

| # | Ph | Request | Needs | Days |
|---|---|---|---|---|
| M1 | 0 | Remove the `CalmHint` card ("Shift to sprint…", 9 s). Show the controls once on the title and on the pause card (WASD · MOUSE · SHIFT · E). Touch hints are 交互设计's. **Any option** (T5) | 平面视觉 type | 0.25 |
| M2 | 0 | **(amended 10-22)** Placard mount **in the first room**, in the first sightline after control returns, `YOU ARE HERE` at the desk; 平面视觉 redraws the route and the mount (supersedes G1's P1 west of the start door). G2 unchanged: the start door never shows a padlock or an unlock prompt. The mount code is 游戏视觉's (placard `10_spec.md` §5.3) | 游戏视觉; 平面视觉 art; first-room geometry (M4) | 0.25 |

**M2 interim (decided 10-22 15:5x by 平面视觉, recorded by the tutorial tracker):** until A26's first room lands, Floor 1 shows **sheet A Phase 0** (`Tools/print/ink/art_from_graphic/placard/sheetA_phase0/`, print 9d52bba0) at today's start-door mount, **only in the same landing as G1** (MapRootFor keeps P1 west open, 100-seed check), so the YOU ARE HERE dot is true on every seed. Without G1, keep v3. Phase 0's line 4 `EXIT BY STAIR, / ONE FLOOR DOWN.` holds until M3 locks the EXIT. It retires on Floor 1 when the first room's M2 mount lands with the redrawn sheet. The B1 stairwell copies can go in now (C22 in main).

| M3 | 1 | **Locked EXIT:** the floor's EXIT door is locked; the floor key opens it with the existing unlock shot. **Floor key:** one per floor, at the station's KeySpot; it opens every locked door on its floor. Retires zone keys (C15 change, recorded by 系统设计). No locked interior doors on Floor 1 | C22 minimum; 系统设计 record | 1 |
| M4 | 1 | **Station placement (amended 10-22):** one station per floor; kept through revisit shifts. **Floor 1: the station is the first room**: the first map room behind the start door, module Station · Front Desk, a forced stamp at the start tested in `MapRootFor` (map cells, not a reserved start area), the Post Room walls by the per-cell skin override with 游戏视觉's surface set; the EXIT 3–6 cells from its doorway **in a straight sight line** (C24's 14–22-cell band does not apply on Floor 1). The stamp fixes: the placard mount wall (the same wall on every seed) and the EXIT's side seen from it (otherwise Floor 1 uses sheet C at run time, Phase 2); G2's two openings (not the main entrance), one on the EXIT sight line and one toward map cells that give C32's 22–30 m far-side arrival; ≥ 2 live lamps on the walk to the EXIT; no Arrive cell inside the room; fits one chunk. Floor 2+: 10–20 cells from the arrival, off the EXIT's shortest route, ≥ 6 cells from it. Never Tall; reachable without glass or keys (L5). Expose a "floor has a station" query (V4 gating). Geometry: `station/NOTE_1022_first_room_map.md` | 游戏视觉 modules (V1); L5 | 1 |
| M5 | 1 | **Beacon field:** a path field seeded at the station TV's cell (C24's machinery). Reach about 90 m; glass impassable; counts shut openings; rebuilt only on topology or opening changes. Public read: `BeaconPath(playerCell, out pathMetres, out shutOpenings, out portalPos)`, where `portalPos` is the first opening leaving the player's room set. Beyond the built map: the nearest built border doorway, as C24 Per A20 (Red, 10-22), the C24 calm route reads this station field until the key is taken, then the EXIT field | M4 | 0.75 |
| M6 | 1 | **The take:** `StationKeyTaken(stationCell)` event, which the TV (V2) and the sound (S3, S4) listen to. On v1, a Noise at the station with unlimited radius, so the Relay walks there (Hunt). On v2, a device call | M3, M4 | 0.25 |
| M7 | 1 | **Floor 1 send (E1, amended 10-22):** the Relay is not released until `StationKeyTaken` **and the player has left the first room** (the player's cell first leaves the first room's cells through any opening, the start door's 4 m shut never counts, and they are 2 cells out: N = 2 with the key condition kept, Red 21:11), with a fallback of 150 s (SP) after control returns or entering a third zone. It then arrives out of sight at **22–30 m of walking from the player**, on the far side from the player's route to the EXIT, reached through the first room's second opening (G2), never through the start side, never inside the room and never within 2 cells of the route (C32 as amended by Red's option 1). Tune so the first W1 burst lands on the walk to the EXIT or during the unlock. Fallback ladder: 18–34 m, then ≥ 14 cells, logged in M8. Its first leg is the Hunt to the station. Floor 2+ keeps ≥ 14 cells (42 m), v2's Arrive rule. **First-approach grace, Floor 1 only:** no chase before the player has had ≥ 1 W1 burst, unless within 6 m | M6; T2; 系统设计 records the C32 amendment | 0.5 |
| M8 | 1 | Autopilot report fields (amended 10-22): Space → take, take → leaving the first room (the send gate), leaving → EXIT, take → unlock, whether the EXIT was tried before the take, EXAMINE on the placard, first W1 burst before first chase, the send's ladder rung and N (`10_proposal.md` §10). The baseline bots (C05) log whether E1 and the Floor 1 grace are on, because both change v1's release and sight | — | 0.25 |

**M7 note (C32, answered):** Red, 2026-10-22 in 系统设计's chat: "C32 选 1：第 1 层第一次派怪物改到拿钥匙后 1 秒、在 22–30 m 处出现". Recorded in systems.json 2026-10-22v. M7 above is updated; the station's ≥ 2 Steady lamps are V1's.

**Status from 关卡设计 (10-22):** it checked Red's words in this chat and accepted M1–M8 as specified, with no number changes; all after the Alpha.
- **Phase 0 first:**
  - M1: CalmHint out, plus the T5 controls line in 平面视觉's type;
  - M2: P1 west in `MapRootFor`, and the start door never shows a padlock or an unlock prompt.
  - **Superseded in part by Red's option 1 (15:24, A26):** P1 west is now only the interim Phase 0 mount (G1, landing with the Phase 0 sheet); the final M2 mount is in the first room. M4 is the forced station stamp on Floor 1; M7 gates on leaving the first room; 游戏视觉 ships three station modules (adds Station · Front Desk). 关卡设计 took M2/M4/M7 at 15:4x (re-ack in its handoff).
- **Phase 1 sits on C22,** which is in its clone now: EXIT + stairwell + NextFloor, with the EXIT unlocked and a lock seam kept for M3. Then M3–M8 in order.
- **Module hand-over is settled:** 游戏视觉 ships the two station modules as new files. M4 places them; they never go into the random module pool.
- C24 and M5 share the field code and are built together.
- 关卡设计 reports when C22 lands and as each M row lands.

## 游戏视觉 (3D, kits, CRT and ScreenVideo, merges)

| # | Ph | Request | Needs | Days |
|---|---|---|---|---|
| V1 | 1 | **Station modules (amended 10-22):** **Station · Front Desk** for Floor 1's first room, the building's front desk at the main entrance, **with its own walls (not Level 0)** and a seam rule where it meets Level 0; main entrance doors locked (`narrative/40` §9). Floor 2+: Station · Waiting (Level 0) and Station · Desk (Office).<br>• Kits: `Kit_CRTTV`, `Kit_KeyHookBoard` with `Kit_KeyRing` and a tag, chairs, a desk lamp.<br>• One KeySpot on the rack.<br>• The TV side's lamps Dim or Off; **at least two Steady lamps on the entrance side** (changed 10-22, so a W1 burst shows in the station).<br>• The TV light along the doorway axis (§4.6); the key light is the subject at the take (§4.7) | Key model (D7) on a hook; first-room research `station/61_for_red_first_room.md` | 1.5 |

**V1 walls (Red, 游戏视觉 chat 15:44, "这个版本可以" on `first_room_s4_walls2_post_room.jpg`):** every station module on every floor (Front Desk, Waiting, Desk) uses **walls 2 · Post Room**: cool blue-grey paint #9AA3A6, a 6 in navy-charcoal rubber base, VCT floor, bronze door frames (叙事 R1: one look for the building's post). This replaces the Level 0 / Office themes listed in the row above. 游戏视觉's `research/station/61_*` is now a production spec, not a decision page.

| V2 | 1 | **Beacon mode for the station TV:**<br>• the ad plays with its light (V3);<br>• on `StationKeyTaken`, the picture collapses to a dot and fades (0.4 + 0.6 s), then stays off | M6 | 0.5 |
| V3 | 1 | **TV light:**<br>• colour from the video's mean colour, intensity from its luminance (0.1 s sampling, τ 0.12 s);<br>• range about 6 m; soft shadows on desktop, none on WebGL;<br>• ≤ 3 swings of 10 % or more per second; Reduce flashing τ 0.5 s | — | 0.5 |
| V4 | 1 | **Still desk screens:** on a floor whose key is untaken, Office CRTs show still, dim screens (`screens/30_screen_strings.md` §6) instead of the ad. No motion, no sound (T3) | 平面视觉 · 广告 art | 0.5 |
| V5 | 1 | **Title corridor TV with sound:** route its ad audio to 声音设计's event (T6). The surface keeps `audioOutputMode None` | S1 | 0.1 |
| V6 | 2 | Placard copies on each stairwell landing (same kit, new art per floor); the painted floor number on the landing wall | C22 stairwell look | 0.5 |
| V7 | — | **Not chosen** (T2 = E1). Kept for the record: (E2) a one-time black-and-white security monitor at the station showing the hunter cross a corridor | Hunter look final | 1.5–2 |

**V1 note (教程设计, 10-22):** the rack's warning plate (`10_proposal.md` §4.7) reads only in EXAMINE or within about 1 m. Its EXAMINE aim box must never take the aim from the key (aiming at the key always gives E · TAKE KEY). The plate stays after the take; the conduit to the annunciator (`station/30_look.md` §4.3) carries the wordless hint.

**Status from 游戏视觉 (10-22):** it checked Red's words in this chat and accepted V1–V6, plus the placard mount code for M2 (`FrontRoomsPlacardMount.cs`; P1 west for the interim Phase 0 sheet, then a fixed wall of the first room per `station/NOTE_1022_first_room_placard.md`; G1/G2 and `MapRootFor` stay 关卡设计's). V1 to re-estimate for Station · Front Desk (Post Room walls, surface set, light-layer fix).
- **Order:**
  1. V2 + V3, together with its pending CRT first-frame fix (VL245), as one workflow on `FrontRoomsScreenVideo.cs`. A public `Collapse()` stays inert until M6 calls it, so it can land before M6.
  2. V1 in a clone; the module asset hand-over into `Assets/Levels` goes through 关卡设计. The key on the rack waits for D1.6's KeyAssembly.
  3. The M2 mount code.
  4. V4 after 广告's still-screen art; V5 after S1; V6 after the stairwell look.
- **Days (its ESTIMATE):** V1 1 (+ the key pose); V2 0.5; V3 0.75 (shadowed light cost check + a WebGL tier); V4 0.5; V5 0.1; V6 0.5; M2 mount 0.25.
- Slots start as the machine frees up; 游戏视觉 reports each landing.

## 声音设计 (FMOD; not running: inbox note)

| # | Ph | Request | Needs | Days |
|---|---|---|---|---|
| S1 | 1 | **The WTCZ loop** for the beacon and the title TV: station ident, then the FRONT ROOMS jingle, matched to the 16 s ad. Start from the synthesised promo stems (`Tools/screens/promo_audio.py`). Strong bass and kick for the far bands; a mid-range hook that becomes clear near. **No bell, glock or chime timbres** (the lock-on chime stays the only tonal chime) | 广告 for content | 0.5 |
| S2 | 1 | **`Screen/Beacon` event:**<br>• 3D at `portalPos` (or the TV when in the room or in sight), with a 0.3–0.5 s crossfade when the doorway changes;<br>• parameters `PathMetres` and `ShutOpenings` drive gain, low-pass and wet per `10_proposal.md` §4.5 (−5 dB and cut-off × 0.6 per shut door);<br>• slew 0.5 s;<br>• the set's whine within 2 m | M5 | 0.75 |
| S3 | 1 | **Priority:** the beacon ducks −6 dB under the ballast groan, W2 steps and hum, and the lock-on chime; −12 dB in a chase; it pauses with Esc and EXAMINE | W2 bus | 0.25 |
| S4 | 1 | **Take beat:** the power-off zip at +0.4 s on `StationKeyTaken`. No CALLED tick: on a device call the device's own sound replaces it (RELAY §6) | M6 | 0.25 |
| S5 | 1 | **Captions:** `[TV, muffled]` with a direction tag from the doorway position (at most once per 20 s), `[TV]`, `[TV switches off]`. **Handheld only** (`FrontRoomsHandheld.Active`): far-band cut-off floor about 600 Hz and +4 dB (SP); desktop unchanged | 交互设计 check | 0.25 |

- **2026-10-22 16:2x, S1 content DONE (声音设计):** `~/FrontRoomsSoundWork/tutorial_s1/out/wtcz_loop.wav` (+ README, generator): 16 s seamless loop at 120 BPM cut to Ad_02/Ad_03 (hits on the 3/7/10/14 s cuts, ident 14–16 s), derived from 广告's synthesised promo music, no downloads; no bell/glock/chime, no 520 Hz alarm, no voice; far bands keep the beat (250 Hz line 5× median, 16 dB swing). Blocked: S2 `Screen/Beacon` on M5 BeaconPath; S4 on M6 StationKeyTaken; T6/V5 on 游戏视觉 naming the sounding screen. Open with 游戏视觉: `FrontRoomsScreenAdBank` pauses the shared video when no screen is visible, but the beacon is heard through walls, so the audio must be the clock (picture follows audio time or keeps playing unseen).

## 平面视觉 (the tutorial-placard session)

| # | Ph | Request | Needs | Days |
|---|---|---|---|---|
| G1 | 0 | **Your chosen option** from `placard/50_tutorial_placard.md` (Red's TP04 pick), with three Option A changes from `10_proposal.md` §5.2:<br>• the padlock sits on the EXIT door itself;<br>• one TV room per floor, and its key is the floor key;<br>• signals printed only when live (W1 now).<br>Until Option A lands, the key line reads without the stair lock. Strings are 叙事's | Red's TP04; 叙事 N1 | yours |
| G2 | 1 | Legend pictograms: STAIR (EXIT) and the attendant station (desk + TV + key). The HUD key panel string for one floor key (today it shows a zone number) | T1 = A | 0.5 |
| G3 | 2 | The stairwell copy (next sheet, its LEVEL) and the station plan (zone blocks, YOU ARE HERE at the station, STAIR marked; drawn at run time) | V6, M4 | 1–1.5 |

**Status from 平面视觉 (10-22):**
- **G1:** the v2 boards are done (Figma `3459:7280`, VL337) and already carry the Option A changes. Its options are now called "sheet A/B/C", so they are not confused with this doc's Option A.
- **Phase 0:** sheet TP06 `3471:7309` has no station and no padlock; line 4 reads `EXIT BY STAIR, / ONE FLOOR DOWN.` It becomes TP01 once Option A lands, C22 is in main (15:39); it ships together with the G1 mount as the interim Floor 1 sheet and retires when the first-room mount lands.
- **G2:** the pictograms exist. Proposal for the HUD key panel: the tag's number becomes the floor number, so it matches the placard's LEVEL. **Format picked by 平面视觉 (10-22, C28):** the tag shows the floor token in Courier Prime at the same size and place: `00` on Level 0, then `B1`…`B9`. From `B10` on, three characters at 0.8×, same baseline, centred; the tag does not grow. It matches the placard and the stair signs (LEVEL B1). Specs in `desktop_ui/FIX_CARD_VL217.md` §B and `placard/50_tutorial_placard.md` §11. The interim A-panel label stays `STAIR KEY`. 平面视觉 builds it after T1 = A.
- **G3:** sheet C's grammar, Phase 2.
- **10-22, first room (A26):** the Floor 1 sheet now draws the first room (spec `station/61` §3).
  - YOU ARE HERE is at the north-wall mount; the security desk (key) is at the counter; the start door reads NO REENTRY. The route runs east to STAIR A, which carries the EXIT and the padlock.
  - The four lines are the same; line 4 differs between the Phase 0 sheet and the full sheet.
  - Folders `sheetA_room_phase0/` and `sheetA_room/`; Figma TP07 `3587:7488`; VL411 PASS. 游戏视觉 packs them with A26 (M2). B1 stairwell copies keep the typical-floor sheet.
- **10-22, after C28:** sheet A (79b46369…) and the Phase 0 sheet (1e5d244b…) are regenerated with the warden fine-print line and sent to 游戏视觉 (`50_tutorial_placard.md` §13).
- **Sheet picked:** Red chose sheet A in 平面视觉's chat ("A 先上", 2026-10-22). Calls 2–4 are unanswered, so the sheet ships as drawn: no enemy drawn, no wall legend, DRAFT strings. **G1 is done for the stair copies (`sheetA_B1/`, `sheetA_phase0_B1/`). Reopened for Floor 1 (10-22, option 1):** `YOU ARE HERE` at the desk, `SECURITY DESK (KEY)` at the same spot, a short route to `STAIR A` · `EXIT`, the mount by the desk; `sheetA/` is not final until the first-room geometry exists. `sheetA_phase0/` ships as the interim Floor 1 sheet together with the G1 mount. The art is handed to 游戏视觉 in `Tools/print/ink/art_from_graphic/placard/`, each folder with `examine.json`:
  - `sheetA_phase0/`: swap in once the C22 stairwell and G1 land;
  - `sheetA/`: swap in once the stair lock and the station land.
  G2 waits on KeyHud B; G3 is Phase 2.
- **Later the same day** (specs in `placard/50_tutorial_placard.md` §11):
  - G2 is specified. The HUD tag's two-digit number is the floor (00, 03…) in KeyHud B's Courier Prime. Until KeyHud B, the interim label is `STAIR KEY` (DRAFT, no digits, because Bayon draws 0 and 1 as O and I).
  - The T5 controls line `WASD  MOVE    MOUSE  LOOK    SHIFT  SPRINT    E  USE` is in IBM Plex Mono 13 caps on paper, with a keyline and no dark card, centred under the title prompt. It was sent to 关卡设计 for M1.
  - TP04 line 4 follows Option A, with TP06 as Phase 0.

**平面视觉 · 广告** (not running; inbox note): the WTCZ loop's on-screen content stays Ad_02. The still desk screens (V4) are its art, from `screens/30_screen_strings.md` §6.
  - **2026-10-22 09:02, V4 art LANDED** (平面视觉 · 广告, running again since the account switch): `Tools/screens/out/still_desk/` (six screens, 640 × 480 + @2x, README, generator `still_desk.py` sha1 c6743734). Still, dim, neutral white; amber/green/VGA blue kept for their TM04 meanings. 游戏视觉 told; V4 is unblocked on the art side. 广告 sends 声音设计 an S1 content note (Ad_02's 16 s card timing, ident and jingle cue points).
  - **2026-10-22 16:0x, V4 staging (总控 as tutorial tracker, within Red's T3):** 游戏视觉 wires the three still frames + the seeded mix now, gated on **"this floor has a station"**. Before V1/M4 no floor has one, so desks keep Ad_03. Once V1/M4 land, station floors go still automatically (no second landing). After the take the desks stay still (§4.4). The title corridor TV is unaffected. M4 must expose a "floor has a station" query.
  - The call sign is now **WTCZ-TV 61** (叙事设计 `screens/30_screen_strings.md` v2.1, 10-22, under rule 11 "no real brands": WXRM-LP is a real licensed LPFM station, FCC facility 197239; 广告's FCC check in `AD_TYPE_SYSTEM.md` §7.1).

## 叙事设计 (not running: inbox note)

| # | Ph | Request | Days |
|---|---|---|---|
| N1 | 0 | Placard strings v2: the four instruction lines (L4, L5, L6, L1 + L2 in `10_proposal.md` §5.2), the legend labels, and the start door's label or none. Rules: never RUN or HIDE; nothing that implies darkness hides you; never "relay" | 0.25 |
| N2 | 1 | The key tag (placeholder `STAIR A`); the station's in-world name ("attendant station"?); whether the placard names the hunter's role (for example "floor warden"); the stairwell sheet numbering. **Done 10-22** (Red in 叙事's chat): `STAIR A`; `SECURITY DESK`; fine-print line `ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM.`; floors `LEVEL 0`, `B1`, `B2`, … (C28); CAUGHT adds `OCCUPANT ACCOUNTED FOR` (`narrative/40_floors_exit_tutorial_strings.md` v1.1) | 0.25 |

**N2 note (教程设计, 10-22):** the warning plate over the key rack is kept, on the close-reading layer only (EXAMINE or ≤ 1 m; not legible from the counter), and stays after the take. The wording must keep the alarm "at the panel", not in the room. See `10_proposal.md` §4.7.

## 系统设计 (records decisions; running)

| # | Request |
|---|---|
| D1 | When Red answers T1–T6, record them: verify Red's words in this chat and add the decision rows. If T1 = A, record the two system changes: C15 (zone keys → one floor key that opens the EXIT and any locked door on its floor; none on Floor 1) and "taking the station key sends the hunter to the station" |
| D2 | New systems for the table: Station + TV beacon (groups 6/7), Tutorial floor (group 7), Placard v4 (I1/N4). Edges: beacon ↔ N1 EXIT, beacon ↔ W8 (ducking), take ↔ B1/B2 |
| D3 | Note for C09 (screens join warnings): the beacon is a broadcast and is not a warning; it ducks under every warning, so C09's "one meaning per cue" holds |

**Status from 系统设计 (10-22):** D1–D3 are recorded in systems.json 2026-10-22e, after it checked Red's words in this chat:
- A13–A18: T1, the take, T2 + grace, T3, T5, T6;
- C15 and C22 carry "changed by A13" notes;
- new systems N6 "Station and TV beacon" and N7 "Tutorial floor";
- the C09 note.

T4 is not recorded, because the sheet is 平面视觉's TP04 pick. A20 (the Floor 2+ arrows) was answered by Red on 10-22 (`10_proposal.md` §7). **A26 (option 1)** is recorded (systems.json 2026-10-22z8). Rows it touches: I1 → "in the first room by the desk on Floor 1; on each stairwell landing"; A15 → add "on Floor 1, also not before the player has left the first room (A26)".

## 交互设计 (touch; running)

| # | Request |
|---|---|
| X1 | Phones: the station key is taken by walk-over until the tap path targets keys (C14). Check the beacon's handheld mix (S5) on a phone speaker, and whether the title should suggest headphones |
| X2 | The touch control hint that replaces `CalmHint` on phones (M1) |

**Status from 交互设计 (10-22):** X1 and X2 are taken, after the Alpha, behind A12 (door swing).
- **X1:** ~~phones keep walk-over until the tap path lands~~ **resolved 10-22 16:4x.** Phones take keys on purpose: look + USE (TAKE), a tap on the key, or within 22 pt of it. 关卡设计 set `KeyPickupNeedsE` true on every platform (Game fc76109d, MAP_GENERATION e022e8af), so walk-over is gone everywhere. The touch playtest's key steps pass. The beacon's phone mix check (S5) is still open.
- **X2 (10-22 16:4x):** built and in its test runs. It lands right after 关卡设计's joint M1 batch and 游戏视觉's Bayon `·` fallback.
- **X2 and T5 (R7, Red 2026-10-29 "全部按推荐", 总控's audit):** keep X2. Its words (SLOW · UNHEARD, the RUN preview, WINDED) sit on the controls, retire once learned and come back through Settings › STICK HINTS. They are not pop-ups or cards, so they are consistent with T5 (the text card removed; the controls on the title and pause). X2 landed 10-22 20:2x; no change.
- **The beacon's handheld mix** needs a real phone speaker, so a device build on Red's yes through App Store · 构建. A clone listening pass comes first, then a recommendation on suggesting headphones at the title.
- **X2:** the phone hint grows out of an existing touch element (the stick's legend, the USE disc), with no dark card. **Owners (corrected 10-22, COMMON rule 9):** control-label strings are 交互设计's; any line that tells the player what the hunter perceives (e.g. `SLOW · UNHEARD`) is signed by 叙事设计; type is 平面视觉's (answers in `placard/50_tutorial_placard.md` §11 "X2 type answers", approved by Red 10-22). The spec comes to the tutorial tracker (总控 on this account) before it is built.
  - **2026-10-22 10:3x, X2 spec reviewed by 总控 (tutorial tracker): sent back with changes, not approved to build.** Spec `/Users/redwang/FrontRoomsInteractionWork/x2/X2_PHONE_HINTS_SPEC.md`; review `<作业根>/Documentation/Takeover_2026-10-18/reviews/X2_rereview_v3_20261022.md (section "Merged from X2_review_20261022.md")`. Blockers: RUN: BUTTON mode not covered; SLOW inside the slow ring sits under the thumb; type (Bayon 17) conflicts with 平面视觉's T5 handheld spec (`placard/50_tutorial_placard.md` §11) and goes to 平面视觉. Also: keep the phone-only noise rule (slow unheard, walk heard), deliberate-creep retire rule, land step 1 with M1.
  - **2026-10-22 11:3x, X2 v2/v2.1 re-reviewed: direction approved, one more revision (v3) before build; nothing needs Red.** Review `<作业根>/Documentation/Takeover_2026-10-18/reviews/X2_rereview_v3_20261022.md (section "Merged from X2_rereview_v2_20261022.md")`. Open: the slot overlaps the RUN button in BUTTON mode; one-slot word handover (priority, latch, SLOW dwell); edge rule on the real label rect vs the key panel; a named release signal before M7; a playtest seam for the retire check; keyline legibility on lit ground; 关卡设计's ack of the joint M1 landing and the phone Flash-card hunk.
  - **2026-10-22 12:3x, X2 v3 re-reviewed: approved to build after v3.1** (pin the below-slot anchor so FIXED + BUTTON still shows and retires SLOW; higher-priority words cut the hold short; complete the placement rect: top edge, key panel mid-touch, iPad scale, sideways reach, canvas → points, caption rail; name check 12's route). 总控 checks the v3.1 diff only. Build waits for the Alpha cut-off, M1 and the spec's §8 gates (叙事's sign-off of `SLOW · UNHEARD`, 游戏视觉's KeylineAlpha + Bayon fallback). Review `<作业根>/Documentation/Takeover_2026-10-18/reviews/X2_rereview_v3_20261022.md`.
  - **2026-10-22 11:5x, X2 v3.1 light check by 教程设计 (diff against the v3 review only, no workflow): APPROVED TO BUILD.** Spec `X2_PHONE_HINTS_SPEC.md` v3.1 (sha1 ef2f0cf2). All four fixes hold (anchor + margins; interrupt; full placement rect; check 12 last + `HeldForTools`, EXAMINE step, check 3 ≥ 3 s). Three wording notes go in at build time, with no further review:
    1. **The placement test uses the settled liveScale 1.** At touch-down it is 0.88 (View :459), which would test a rectangle about 12 % short (R3-3 d, not carried into v3.1).
    2. **The iPad margins row** says "Bayon 19, cap 13.6", but §3.3 and today's code use Bayon 17 at every scale (View :321, never rescaled). Either keep 17 (cap 12.1, margin 3.9 pt), or name the tablet size as 平面视觉's and count the 1.4 pt keyline (margin about 2.0 pt). Positive either way.
    3. **Check 10** gets one Android 20:9 run beside the iPad run (R3-4).
    The build still waits for the Alpha cut-off, M1, and the §8 gates (`FrontRoomsHudStyle`, the Bayon → Plex Mono fallback, 平面视觉's sign-off of the Figma states). Recorded in `reviews/X2_rereview_v3_20261022.md` § "v3.1 light check".
  - Note for the record: L4 "walking is silent at T1" (`10_proposal.md` L4 row) is true on desktop only; on phones a walk is heard (9 m), only the slow gait is silent (`TOUCH_CONTROLS.md`).

## B-floor stations (batch approved by Red, 2026-10-30)

**Red, in the 教程设计 chat, 2026-10-30 23:3x**, asked "要把 B1 起每层的值班台排进下一批吗？": "排进下一批". Owners check Red's words there (transcript 8feee395).

**Why.** Floor 1 teaches the loop; below it the loop stops: no TV, no key, no placard, an unlocked EXIT (A35, interim). This batch gives every floor from B1 down its own station, which is what T1 = A approved. It is also the only place the beacon's far, muffled band gets played: on Floor 1 the TV is in the first room.

**What the player gets on each B floor:** arrive from the stairwell, read the plan on the landing, hear the TV through the building, find the station, take the key, the TV dies, reach the locked EXIT, go down.

**Not in this batch:**
- locked inner doors (C15's 1 in 3): they stay off, as on Floor 1;
- station plans drawn at run time (sheet C);
- L10 first arrows on Floor 1;
- C23 step 2 chevrons.

| # | Owner | Request | Needs |
|---|---|---|---|
| BS1 | 关卡设计 | **Placement, floors ≥ 2 (M4's rule):** one station, 10–20 cells of walking from the arrival door, off the EXIT's shortest route, ≥ 6 cells from the EXIT, never Tall, reachable without glass or keys. A pure function of seed and floor; its chunks never shift. Check on 100 seeds × several floors and report the fit rate. **If no room fits, that floor plays as A35 today (no station, unlocked EXIT): never a locked EXIT with no reachable key** | BS4 module sizes |
| BS2 | 关卡设计 | **Per-floor wiring:** `ChangeFloor` calls `SetStation` before `Begin` for that floor, locks its EXIT, puts the floor key at the KeySpot; route + `BeaconPath` to the TV until the take (A20). A held key does not carry down (`NextFloor`). `ZoneKeysOff` stays. Module per floor: BS4 | BS1 |
| BS3 | 关卡设计 + 关卡设计调研 | **The first encounter now sits on a longer floor.** A prompt player's first send is on B1 about 3 s after arrival, and they must now find a station there; first chases were caught 8 of 8 by bots on v1, and C37 is behind the v2 define. The send must never land on the walk to the station. Measure on B1–B2 with bots: station reached, EXIT reached, first-chase outcome, v1 and define on. Send the numbers to 教程设计 before the batch is called done | BS2 |
| BS4 | 游戏视觉 | **Modules:** Red 10-22 21:11: direction B on Level 0 floors, A on Office floors, walls 2 Post Room. Same rules as Floor 1: KeySpot on the rack, beacon + placard markers, ≥ 2 Steady lamps at the entrance, TV corner Dim/Off, rack plate close-reading only. New files, never in the random pool. Tell 关卡设计 the footprints early (BS1) | — |
| BS5 | 游戏视觉 | **StationDress across floors:** the TV, light and take beat must rebuild for each floor's station and go on at that floor's start | BS2 |
| BS6 | 游戏视觉 | **V6 now:** a placard on each stairwell landing, on the map side by the far door, west first (`StairDoorPlacardWest`; no sheet when false), re-placed on `FloorChanged`. `FrontRoomsPlacard.Prepare` runs only from the title stream today. Sheet from that floor's own state (narrative/40 §3): the full sheet with a station, `sheetA_phase0_B1` without; EXAMINE transcript to match | BS2; BS8 |
| BS7 | 游戏视觉 | **Station paper atlas** (rack plate `SILENT ALARM`, register, tent card): blank today, and it now shows on every floor | 平面视觉 art |
| BS8 | 平面视觉 | **Sheets per floor:** LEVEL tokens B1…B9 and what B10+ does, both variants, with `examine.json`. Check the HUD tag token from the floor (G2) | — |
| BS9 | 声音设计 | **Beacon on B floors:** `FrontRoomsScreenSound` holds a Beacon while `StartLampsNorth` is 0; check it starts at each floor's far door. Check far and near bands, ducking and captions by capture (rule 24). The far band is first heard here: tune it against real distances | BS5 |
| BS10 | 叙事设计 | **Done 10-30** (`narrative/80_form_and_station_paper_signoff.md`): `LEVEL B10+` signed for those sheets only (HUD, CAUGHT and stair signs keep the exact floor); key tag `STAIR A` signed; no new strings for B-floor stations; seven station-paper corrections sent to 平面视觉 | — |
| BS11 | 系统设计 | **Done 10-30:** recorded as A49 on N6 (data 2026-10-30z). A14, A40, N6, N7 and RELAY now say the take no longer triggers the first send, and a Relay already out is still called to the station (checked against Red's A40 dialog; no question for Red). Schedule item R5, target 11-03 on the day estimate, 总控 places it | — |
| BS12 | 交互设计 | Run the phone path once on a B floor (take by USE or tap, unlock, arrows) when BS2 lands. S5's device check gains a real far band here | BS2 |
| BS13 | 总控 | **Done 10-30 23:44:** placed. 关卡设计: BS1 + BS2 run beside V5 in their own clones after level_transitions, landing between V steps. 游戏视觉: BS4 footprints now (inline), then BS4–BS7 + V6/V7 looks + Run! ahead of everything except Red's own open asks | — |

**Status (10-30):** 游戏视觉 checked Red's words and accepted BS4–BS7, queued behind its three running jobs as their own package. BS4's footprints go to 关卡设计 first (BS1's fit check needs them); BS5 waits on BS2, BS7 on 平面视觉's art.

**Status (10-30, 平面视觉):** BS8 delivered: `sheetA_B2`…`B9`, `sheetA_B10plus`, `sheetA_phase0_B2`…`B9`, `sheetA_phase0_B10plus` in `art_from_graphic/placard/`, each with print, glow mask and `examine.json`. B10+ is one shared sheet per variant reading `LEVEL B10+` (a new string, for 叙事 to sign); the HUD tag still counts exactly. G2 passes in code and atlas (00, B1–B99, B10+ at 0.8×); the in-game frame check on B1 and B10 waits for BS2. BS7 art delivered in `art_from_graphic/station_paper/` (13 atlas cells + the rack plate); still open: `STAIR A` tag lettering, annunciator labels, magazine covers, `NO SMOKING`. Nothing is in the game yet; 游戏视觉 packs both.

**Done means:** on a clean run, B1 and B2 both play the full loop, on desktop and phone; the fit rate and BS3's numbers are reported; 教程设计 checks them against `10_proposal.md` §10.

## Door lesson (D4 legend, body doors 1C)

**Source.** `narrative/90_alarm_devices_and_door_strings_signoff.md` §5, row D4 (signed 2026-11-01): the legend line is **`WALK INTO DOORS  ·  STEP BACK TO SHUT`**. Never RUN in teaching text: the barge teaches itself the first time you sprint at a door, and the SLAM prompt names its cost. Placement and measure are 教程设计's and 平面视觉's. Record: `interaction/doors/20_design.md` §9 Teaching and §10 row 22. Red's picks that bind (Codex chat, 10-31 16:12-16:13, via 交互设计): 1C (USE never opens or shuts a door; the pull is the only shut), 6B (the start door is the first body door of every run; its build is open item O2, peer-blocked on 游戏视觉).

**The legend** is the controls legend of the title and pause cards (T5, M1, X2), not the placard. Nothing builds the D4 line yet: `WALK INTO DOORS` is in no file under `Assets/Scripts`, `Editor` or `Resources/Language` (checked 2026-11-01; D1's singular `WALK INTO DOOR` is).

**Placement (decided 2026-11-01).**
1. **Desktop and pad: a second row** under the keys row, on the title and on the pause card. The keys row has one grammar (key, two spaces, verb, four spaces between pairs: T5). The door line is two moves joined by `  ·  `, so it does not share that line; joined, the row would be 110 characters, 858 px at 13 px.
2. **Touch: row B of the X2 legend, in place of `USE · DOOR`.** Under 1C that entry is false (USE only unlocks; the phone hides USE on a body door, 交互设计 11-01), and the Settings gesture row already drops it for `DOORS` / `BODY` (`FrontRoomsSettingsMenu.cs:315`). Row B stays two entries, so the X2 lockup does not move (TAP TO START at master y 306, row B 8 pt or more above the safe bottom: driver checks `FrontRoomsTouchPlaytestDriver.cs:3123-3125`). Glyph: the stick's, no new art.
3. **The same words on every device.** `STEP BACK` is one string for S, a stick pulled back and a pad (`90` §5).
4. **Gate: body doors on.** `BodyDoorsCompiled && (levelProfile ?? FrontRoomsLevelProfile.Default).bodyDoors`, read when the card shows. Not `BodyDoorsActive`: it is false on the title (no map yet; `ConfigureBodyDoors` sets it at `FrontRooms3DGame.cs:934` when the run starts and `:4869` clears it). With body doors off the old hand path is live, and the line would be false.
5. **Why here.** The title legend stays until the first input, and the first door of every run is the start door (6B), so the player has read the open and the shut before the first push. It is not a pop-up. The placard's `CLOSE DOORS BEHIND YOU.` stays and now has its how.

**Measure.** IBM Plex Mono Regular (`Assets/Resources/Fonts`): every glyph, the `·` and the space included, advances 0.600 em (read from the font's hmtx, 2026-11-01).

| Line | Chars | Width |
|---|---|---|
| D4 line, desktop, Plex Mono 13 | 37 | **288.6 px** |
| Keys row today, desktop | 66 | 514.8 px (the door row is 56 % of it, centred under it) |
| D4 line, iPhone 11 pt / iPad 12 pt | 37 | 244.2 pt / 266.4 pt |
| Touch row B after the swap (glyph 22 + gap 6, entry gap 26) | | **471.6 pt** iPhone, 506.8 pt iPad |
| Touch row A today (four entries) | | 533.2 pt iPhone, 564.4 pt iPad |

These are the font's design widths; Unity's dynamic text rounds each advance to whole pixels, which can move them by about 3 % (8 px a character at 13 px makes 296 px), so read `preferredWidth` at build, as the touch layout already does. Row B stays the shorter row. It wraps only if `MenuWidth` falls under 472 pt (iPhone) or 507 pt (iPad); the compact iPhone value is 651 (`FrontRoomsTouchLayout.cs:191`). Vertical: the desktop row sits one row pitch below row 1 (24 units, the Text box height; 平面视觉 may set it), and the pause card gains one 13-size slot.

| # | Owner | Request | Needs |
|---|---|---|---|
| DL1 | 关卡设计 (ask via 总控) | **Desktop rows**, `FrontRooms3DGame.cs`. Title: a second `Text` beside `titleLegend` (`:3675`) at `TitleLegendY` (`:212`) minus one pitch, same font, size, paper ink and keyline, same alpha and dismissal as row 1 (`:3869-3885`). Pause: `PauseText()` (`:3602`) gets a second 13-size slot after the legend's; `PauseLegendLine` stays 2, the new line is 3, `PauseFirstActionLine` goes 4 → 5 (`:203`); `LayoutDesktopMenu` (`:3759`) lays the new Text on it, through `FrontRoomsLanguage.T` and `Style` as `menuLegend`. Gate and words as above; expose the gate as a public static beside `BodyDoorsActive` (`FrontRooms3DGame.BodyDoors.cs:7`) so DL2 reads the same one. Keyboard and pad alike | DL3 |
| DL2 | 交互设计 | **Touch row B**, `FrontRoomsTouchControlsView.cs`. The `l.Use` entry (`:1339`) shows the D4 line with body doors on and `USE · DOOR` with them off; set its text in `UpdateLegend` (`:1361`), as `Sprint` and `Hold` already are. This also fixes a defect found by reading (not run): `l.Slow` (`:1337`) is set once at build from `BodyDoorsActive`, false at start-up (`BuildMenus` runs when the view is added, `FrontRooms3DGame.Mobile.cs:133`), and `UpdateLegend` never refreshes it, so the title and pause legends say `SLOW · UNHEARD` in a body-door run while the stick's own slot word (`:834`) is live and right; `narrative/40` §4 signs `SLOW · QUIET STEPS` for it. The driver check `FrontRoomsTouchPlaytestDriver.cs:3126-3127` asserts `SLOW · UNHEARD` on the title and must follow. The hidden handheld copies `FrontRooms3DGame.cs:3601` and `:4422` carry the old `USE · DOOR` too | DL3 |
| DL3 | 叙事设计 (sign-off); the tables go with whoever lands DL1 and DL2, or 设置菜单与画质预设 | **Words.** The string is signed (`90` D4). Nine rows (`Assets/Resources/Language/*.txt`, `KEY<TAB>translation<TAB>note`): key `WALK INTO DOORS  ·  STEP BACK TO SHUT` (two spaces each side of the dot), then `Tools/localization/passed_keys.txt` and `language_tables.py check`. The nine tables, `passed_keys.txt` and the CJK faces are under 设置菜单与画质预设's CLAIM from 11-01 14:03 (D2, PRY SASH rows): take the rows after its LANDED, and check the zh, ja and ko words against the faces it is re-cutting. One line of sign-off that `USE · DOOR` leaves the touch legend under body doors. 教程设计 recommends no bare `USE` entry in its place (desktop's `E  USE` already says it; row B stays two entries) | — |
| DL4 | 平面视觉 | **Confirm the measure**: Plex Mono 13 / 11 / 12 as T5 and X2 Q1 decided, the row pitch, and the touch glyph (reuse the stick's or draw one). No other type call | — |

**Who builds it.** 总控 decides. 交互设计 (account F) landed D1, D3 and the nine tables at 13:57 on a one-time 总控 grant over `FrontRooms3DGame.BodyDoors.cs`; DL1 to DL3 are one small set of hunks of the same kind, so one worker could take all three.

**Combined test line (rule 25).** With body doors on, the title and the pause card show `WALK INTO DOORS  ·  STEP BACK TO SHUT` (desktop: a second row under the keys; touch: row B in place of `USE · DOOR`); touch row A reads `SLOW · QUIET STEPS` on the title; with `-bodyDoors` off the line is absent and `USE · DOOR` returns; nothing wraps on an iPhone-size or iPad-size view.

## Reception gate (Red, 2026-11-22)

**Source.** Red, relayed by 关卡设计调研 (E) on 11-22 (a paraphrase): in the first room the player must read the evacuation plan, besides taking the key, before play starts; forced, never skippable; then two keys, one for the reception's door and one for the stair door. Red in the 教程设计 chat, 11-22: "用来开这个接待室的门的钥匙是放在security的台子上，然后用来开逃生梯的门的钥匙是像是之前那样放在挂钥匙的位置不变。" Design and reasons: `10_proposal.md` §3a. A message from me is not Red's approval (rule 14): owners take the request from Red's words above.

**Decided by design (教程设计).** The read gate sits on the door key, not on the doors: a padlocked door always opens for the player who holds its key (one lock, one key). Both archways become doors on one lock, so the room keeps two exits. A40's fallback starts at the unlock (Red's 10-30 onboarding rule).

**Red's calls (asked 11-22 in the 教程设计 chat).**
- **D1, what counts as read: DECIDED.** The placard's close-up open 5 s in all, in unscaled time, with visits adding up (Red, 11-22 about 15:00 in 总控's chat, relayed by 总控: "特写累计 5 秒"). The look gate (2 s within 2.4 m) stays only as the map worker's fallback until RG4's count is wired, so the gate never deadlocks.
- **D3, how often: DECIDED.** Once per launch (Red, 11-22 in the 教程设计 chat: "每次启动一次"). The first run after the game starts needs the read; later runs in that launch keep the door key free. Not chosen: every run, or once per device.

| # | Owner | Request | Needs |
|---|---|---|---|
| RG1 | 关卡设计 (ask via 总控) | **The reception doors.** `Station_FrontDesk_4x4`'s north (E1) and west archways become doors on one lock. Today only trigger modules author `ModuleEdge.Door` (`FrontRoomsRoomModuleData.cs:11-13`), so the station needs the same right, or the stamp sets the doors. The door key unlocks both at once. Locked-door grammar as the EXIT's (`NeedsKey`, the Describe line at `FrontRoomsMapWorld.cs:5269-5270`), with its own line (RG5). Body doors: USE unlocks, walking in opens, and the key stays in the lock. No other way out: the start door stays NO REENTRY. Check that the EXIT stays in sight through E1's vision panel (M4's placement rule) | RG5, RG7 |
| RG2 | 关卡设计 | **The door key.** A second key spot on the counter's transaction top beside the register book, on the visitor's side: a marker kind appended to `ModuleMarkerKind` (`FrontRoomsRoomModuleData.cs:67-81`) or a module prop. The existing KeySpot stays the stair key (`FrontRoomsMapWorld.cs:1430-1433`). Look + E, then the hand-off close-up with its tag (C18, `FrontRoomsShots/FrontRoomsDoorShot.cs`). The first take of each key in a run gets the close-up, so the stair key keeps its close-up when the door key came first | RG5, RG7 |
| RG3 | 关卡设计 | **The gate.** A run flag `ReceptionReadDone`, set when the placard's close-up has been open 5 s in all (RG4). Until then the door key's take refuses, and its prompt reads `READ THE EVACUATION PLAN` (RG5). Floor 1's first room only, behind a profile flag (`receptionReadGate`, on in the game's profile) and a tools switch `-readGateOff`. Once per launch (D3, decided): use a static that survives a restart, not PlayerPrefs. Until RG4 is wired, the look (2 s within 2.4 m) stands in, and once RG4 is in, the look alone never opens the gate | RG4 |
| RG4 | the close-up's owner (`Scripts/Rendering/Inspect`: 游戏视觉 by rule 3), with 交互设计 | **Open time.** `FrontRoomsInspect` reports how long the Floor 1 placard's close-up has been open, in any view (the plan, the full view, T's text). Use unscaled time, because the close-up pauses the game, and add visits up. Add a cue that the read counted, grown from an existing element of the close-up: no countdown, no chime (交互设计 proposes; Red's eye decides). Same on touch and pad. D1 is decided (close-up 5 s), so this is unblocked | — |
| RG5 | 叙事设计 | **Strings**, all placeholders: the door key's tag (`LOBBY DOORS`); the pre-read prompt (`READ THE EVACUATION PLAN`); the doors' locked line (`LOCKED  ·  KEY AT SECURITY DESK`); the Floor 1 tent card's visitor rule (for example `AFTER HOURS: READ THE EVACUATION PLAN BEFORE TAKING THE KEY.`). Writing rules as `10_proposal.md` §5.2. Then the nine language tables, as DL3 | — |
| RG6 | 平面视觉 | **The tent card,** a Floor 1 variant carrying RG5's rule (station paper atlas, bs7). The pre-read prompt uses the existing crosshair prompt type, with no new face | RG5 |
| RG7 | 游戏视觉 (two-key design running, wf_8cf0eef1-82f) | **The look.** The door key on the counter and its light, readable from the start door, about 7.5 m away, by staging and light only: no outline, glow or marker, and no camera move. It must never be confused with the stair key (posture, fob and tag, the colour of its light; `10_proposal.md` §3a item 10). The reception doors in the Post Room frame (bronze cased frame, stainless guards), each with a narrow wired-glass vision panel that cannot be broken into a passage. The key panel (`FrontRoomsKeyHud.cs`) holds two keys, and the door key leaves it at the unlock (平面视觉 for the look). **Parity (found 11-22 in the landed gate):** the key HUD's locked line on a reception door must show the map's Describe, `LOCKED  ·  KEY AT SECURITY DESK` (`FrontRoomsMapWorld.ReceptionLockedPrompt`), on desktop and pad as touch's USE already does. Today it shows `LOCKED` alone (`FrontRooms3DGame.Reception.cs` `ReceptionHudAim`) | RG1, RG2 |
| RG8 | 关卡设计, then 系统设计 | **A40's anchor.** `StationFallbackClock` (`FrontRooms3DGame.cs:1608`) counts from the reception doors' unlock instead of `startDoorShutAt`; the 150-cell count is unchanged. 系统设计 records the gate and the anchor in systems.json, and adds a row to `computer_ui/30_crosshair_grammar.md` §2 for the key before the read: the line `READ THE EVACUATION PLAN`, no eye, E swallowed, no new refusal vocabulary | — |
| RG9 | 关卡设计, 交互设计, 关卡设计调研 | **Tools and events.** The autopilot's station take and the touch playtest driver do the read and the take. Relay baselines (`Tools/relay_baseline_*.sh`, `FrontRooms3DGame.Baseline.cs`, 关卡设计调研) pass `-readGateOff` **and** take the door key and USE-unlock the reception door: plain baseline bots never take a key (11-04 quiet run: "STATION FAIL the floor key was never taken"), and `-readGateOff` only skips the read (关卡设计调研, 11-22). Events CSV (PT1): `read plan` (opened; counted), `tried key before read`, `took door key`, `tried reception locked`, `reception unlocked` | RG3 |

**Who builds it (总控 E, 2026-11-22).**
- RG1–RG3 and the game halves of RG8 and RG9 go to the map worker, a 总控 sub-agent whose brief was amended to §3a. It builds the gate on the door key and the autopilot's read and take.
- D1 and D3 are switches there. D1 = CLOSEUP-5s is the default since Red's answer (11-22 ~15:00), with LOOK as the fallback until RG4's count is wired. D3 = once per launch, final (Red, 11-22, 教程设计 chat: "每次启动一次").
- RG4 and RG7 go to 游戏视觉; RG4 is no longer blocked (D1 decided).
- RG5, RG6 and the systems.json record in RG8 wait until those lines resume; the placeholders hold until then.
- RG9's baselines go to 关卡设计调研, which waits for the worker's state and event names.
- 总控 relays Red's D1 and D3 to the worker.

**Built 2026-11-22 16:00** (关卡设计 via the map worker: `FrontRooms3DGame.Reception.cs`, `FrontRoomsMapWorld.Reception.cs`, `FrontRoomsMapCarve.SetReceptionDoors`, the profile flags; LANDINGS 16:00 and the NOTE at 16:02). **Checked by reading against §3a by 教程设计, 11-22.**
- **Matches §3a:**
  - E1 and E2 are doors on one lock; the door key unlocks both and stays in the lock, and a key-holder's door always opens.
  - The door key lies on the counter (provisional `DoorKeySpotLocal` 9.12, 1.07, 7.30: left of the register book, on the visitor's side). Before the read it refuses with `READ THE EVACUATION PLAN`: no eye, E swallowed, `tried key before read`.
  - D1 counts the placard's close-up in any view, in `FrontRoomsInspect.Dt` (unscaled), with visits adding up. D3 is a static once per launch.
  - A40 counts from the unlock (`OnboardingClock`). The five PT1 events are in. `-readGateOff` skips only the read. Every autopilot walks the gate, the Relay baselines included.
  - Every key take plays the presentation shot (`KeyPresenter`), so the stair key keeps its close-up.
- **Differs, sent to 总控:**
  1. **FIXED, LANDED 16:11** (关卡设计 via 总控 E local_e91fe10c; `FrontRooms3DGame.Reception.cs` 6b9445f8 -> 09432569, read by 教程设计). The look used to count 2 s in normal play wherever the close-up "is refused now" (`!CanShowInspect` in `CloseUpRefusedWhy`). That branch is gone. The look now stands in only in Look mode, under the harness, or in a station with no placard close-up. In normal play, only looking at the plan never frees the key (combined test, handoff/map.md §7 row 57).
  2. **The locked line on desktop and pad is `LOCKED` alone** until RG7, so only touch says where the key is (three-platform parity). The ask is now in RG7.
  3. **Until RG7:** the doors are today's kit with no vision panel, so the EXIT is not in view through E1 while it is locked (R5). The door key never shows on the key panel. Both are combined-test items after RG7.

**Combined test line (rule 25).** On Floor 1 the reception's two doors are locked, and the EXIT sign reads through E1's panel. The door key refuses with `READ THE EVACUATION PLAN` until the placard's close-up has been open 5 s in all. Then the key takes, both doors unlock, and the key leaves the panel. The hunter's 180 s fallback starts at the unlock. With `-readGateOff` the key takes at once. Desktop, touch and pad all behave the same.

## Phone teaching (系统设计's phone, Red 2026-12-03)

The rows PH1–PH11 live in `40_phone_teaching.md` §6 (one home; not copied here). Owners: 关卡设计 (PH1 the set's place, PH2 the plan store at the read count, PH6 outlet prompts, PH9 landing outlets, PH10 events), 游戏视觉 (PH3 with 关卡设计 and 交互设计: the phone input in a stored plan's close-up; PH7 the set, its lamp, the docked phone's readability), 交互设计 (PH4 `LOW BATTERY`, PH5 the touch button's word), 叙事设计 (PH8 strings, the set's card, the plan-store fiction), 系统设计 (PH11 A75 with this input, start 105 s, A73 reworded, grammar rows). Status 2026-12-03: PLAN; nothing is built until 交互设计's core (`../interaction/phone/CONTRACT.md`) and 关卡设计's A75 placement land. A75 input: the set on the first B-floor station's counter, not on floor 1 (40 §3).

## Playtest (plan 2026-10-30)

Rows PT1–PT6 are in `30_playtest_plan.md` §10. Red's words on the arrows: "维持说实话" (C29 stands). Red approved the plan, 2026-10-30: "按这个做" (11-03/04, 6–9 new players, form REV as drafted). The snapshot still needs Red's yes when it is due.
