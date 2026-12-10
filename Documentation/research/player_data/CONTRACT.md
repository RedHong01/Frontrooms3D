# Player data · contract: logging from your line, and the player cards

Owner: 玩家数据与遥测调研 (line `telemetry`).
- RULES rule 3 gives this line `Scripts/RunLog/*`, `Plugins/iOS/FrontRoomsRunLogNative.mm` and `Tools/runlog/*`. Red decided it on 2026-12-09 (D6): "新建一个独立模块，归本线（推荐）：各线只调用它，不用改彼此的文件。"
- Every other line logs through this API and never edits those files.
- The design and schema are in `10_design.md` §3. The receiver and the pull tool are in `Frontrooms3D/Tools/runlog/README.md`.

## 1. What runs today without any other line

**`FrontRoomsRunLog` starts by itself.**
- It hooks in before the first scene loads, on a hidden object that survives scene loads.
- It listens only to public events and getters, and is inert in WebGL players.

**Each run gets a folder:** `persistentDataPath/runs/<yyyyMMdd-HHmmss>-<run>/` holds the following.
- `events.csv`: v1's six columns, then `rt, x, z, leg, relay, warn, lost, phone`.
- `trace.csv`: 2 samples a second, starting with the 31 built-in columns in §3.
- `run.json`: the summary.
- `survey.json`: the player's answers.
- `v1_events.csv`: a copy of v1's own `events-*.csv` for the same run.

**Sending.** Only a TestFlight build sends:
- on iOS, the install's sandbox receipt marks it;
- on the Mac, `playtest=1` is set in the build clone's config.

It sends only after the player agrees, and only when the config has an `endpoint=`. The Editor never sends.

## 2. The API

```csharp
// rows, columns, blocks: main thread only; never throw out of a getter
FrontRoomsRunLog.Row("kind", "detail");                 // an events.csv row in the running run (dropped between runs)
FrontRoomsRunLog.Column("name", () => "value");         // a trace column, read every 0.5 s
FrontRoomsRunLog.Block("name", () => someDictionary);   // a run.json block, read at every save (every 10 s and at the end)
bool  FrontRoomsRunLog.Running;  string FrontRoomsRunLog.RunId;  string FrontRoomsRunLog.RunFolder;
event Action<string> FrontRoomsRunLog.RunStarted;       // the run id
event Action<string> FrontRoomsRunLog.RunEnded;         // "caught" at the catch, else "ended" or "quit"; once per run
```

**Row.**
- `kind` is short lower-case words with no comma, for example `swipe`, `loc miss` or `seen`.
- `detail` is free text and gets quoted.
- Rows cost one short string each, so never call Row every frame. Rate-limit to one row per second for anything continuous.

**Column.**
- Register before the run starts, either in a `[RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]` or in your own boot. The header is fixed when the run opens.
- A name already registered is replaced in place, built-ins included. Replace a built-in only when your line owns the value; tell this line first.
- Return a short value. One containing a comma gets quoted.

**Block.** Return a string, bool, int, long, float, double, an `IDictionary<string, object>` or an `IList` of those. A null getter removes the block.

**Keep the record about play, not the person.** No names, no free text typed by the player (except the survey's note), no device names, no positions outside the game.

## 3. The built-in trace columns (34)

- **Run and clock:** `t, rt, phase, floor`.
- **Body:** `x, z, y, yaw, pitch, yaw_rate, speed, gait, input, zone`.
- **Leg and lost watch:** `leg, route_m, best_m, lost_m, lost, lost_on, lost_why`.
- **Relay:** `relay, relay_m, warn`.
- **Phone:** `phone, page, charge`.
- **Performance:** `fps, ft_max, hitch, thermal`.
- **Lamps round the player** (since 12-09 11:41): `lamps_lit, lamps_dim, lamp_mean`. These are the lamps within 8 m of the player's cell; lit means level 0.15 or more, not dipped, and not Failing, Dead, Dim or Off.

The meaning of each is in `10_design.md` §3.4. 关卡设计 adds two more (M3, M5): `vis` and `arrows`. A built-in never replaces a column another line registered first.

## 4. Row kinds the core writes

- **Run and title:** `run`, `title`, `consent`, `intro`, `survey`.
- **Legs and outcome:** `leg start`, `leg end`, `outcome`.
- **Relay and lamps** (§7):
  - `stage`, with W;
  - `lock-on`;
  - `seen` and `seen end`, for the Relay;
  - `w1 burst` (lamps, distance, Reduce Flashing);
  - `probe`;
  - `fair catch`;
  - later `shed` and `relit`.
- **Phone:** `phone raise`, `phone lower`, `phone aside`, `phone page`.
- **Lost watch:** `lost stage`, `lost hold`, `lost hold end`.
- **Settings and input:** `settings`, `input`.
- **App state:** `pause`, `app`, `inspect end`.
- **Performance and sound:** `hitch` and `audio` (iOS).

v1's own rows (`zone`, `hunter`, `door`, …) stay in `v1_events.csv`. Once 关卡设计 forwards `FrontRooms3DGame.Event` to `Row` (M1, one line), they arrive in `events.csv` too, and the copy stops being needed.

## 5. The player cards (built by the UI lines)

| Card | When | Calls | Built by |
|---|---|---|---|
| Consent | `ConsentNeeded` (a TestFlight build, never asked or asked for an older card): on the title, before the first run | `SetConsent(true/false)`; link `PrivacyUrl`; show `InstallIdShort` | 交互设计 (handhelds), 设置菜单与画质预设 (desktop) |
| First questions | `IntroNeeded` (after consent, once per build version) | `SubmitIntro(playedBefore, hearing)` | the same |
| Post-run | `SurveyWanted`, on `RunEnded` (over the caught card, after END RUN, or on the next title) | `SubmitSurvey(FrontRoomsRunSurvey)` or `SkipSurvey()` | the same |
| Settings rows | always in a TestFlight build | `SetConsent` (send runs on or off), `InstallIdShort` (shown), `ResetInstallId()` | 设置菜单与画质预设 |

**Words, type and motion.**
- 叙事设计 writes the strings, in 9 languages through the localization table.
- 平面视觉 · 信息设计 sets the type and layout (RULES rule 9).
- The motion follows the settings sheet's.

**Codes.** 0 means skipped.
- `playedBefore`: 1 never, 2 once, 3 several times.
- `hearing`: 1 headphones, 2 speaker, 3 muted.
- `lost` ("How lost did you feel?") and `scared` ("How scared were you?"): 1-5.
- `warnedBy` ("What warned you?") is a bit set: 1 lights, 2 sound, 4 wall arrows, 8 phone, 16 saw it, 32 nothing, 64 nothing came.
- `rotatingId` and `rotatingAnswer`: the id comes from `RotatingQuestionId`.
  - The first build's id is `red_10min`: Red's three questions at the 12-06 sessions' 10-minute mark. Its answer is free text, kept as `about=…|goal=…|next=…`.
- `note`: "One thing you would change", optional free text.

**Every card can be skipped,** and the post-run card takes under 20 s.

## 6. Checking it

- In the Editor nothing is sent, but the files appear in `persistentDataPath/runs/`.
- `python3 Frontrooms3D/Tools/runlog/pull.py --table --out <that folder>` lists them.
- On a device, the `runs/` folder shows in Files and Finder (`TOUCH_CONTROLS.md` §3.3).

## 7. The lamp spec's telemetry (`research/relay_pursuit/50_lamp_territory.md` §6 item 3 and §7; LANDED 12-09 11:41)

**What the core reads by itself.** All of these are public on `FrontRoomsMapHunter`, so 关卡设计 has nothing to add for them:
- `WarnStage` and `WarnStageChanged`, and W (`WarningDistance`: min(route metres, 3 × straight metres)).
- `PlayerSeesRelay` and `RelayLit`. They refresh at 10 Hz and have no events, so the core polls them each frame.
- `InChase`.
- In the v2 build only:
  - `LockedOn`;
  - `TargetAcquired`, with `LastLockOnTouch`, `LastLockOnMetres`, `LastLockOnStage`, `LastLockOnStage1Seconds`, `LastLockOnStage2Seconds`, `LastLockOnHoldSeconds` and `LastLockOnReacquired`.
- The room set comes from `FrontRoomsWayfinding.RoomSet`, the same call the bursts make. The lamp counts come from `FrontRoomsMapWorld.LampLevel`, `LampBaseLevel` and `LampModeOf`.

**Rows:**

| Kind | Detail |
|---|---|
| `stage` | the new stage, `W x m`, `relay y m` (flat) |
| `lock-on` | sight or touch, straight metres, the stage, the G3 runs `s1 / s2 s`, the hold, "again" for a re-acquisition |
| `seen`, `seen end` | `relay on, lit yes/no, m`; `relay lit …` when RelayLit flips in view; `seen end`: `relay after N s, lit …, m`. At most two rows a second; the spans behind the fair-catch test are exact |
| `probe` | see below |
| `fair catch` | `yes`, `no` or `unknown`; the G3 runs; bursts in the encounter; seconds seen lit in the 5 s before the catch; `failed: no warning, no burst, never seen` |

A `probe` row reads `burst N +k s` or `control N +k s`, then:
- speed;
- yaw change since the onset (degrees);
- pitch;
- gait;
- phone (0 or 1);
- room set (1, 0, or empty when unknown);
- `contaminated` when a burst fell inside a control.

Probes come at each burst onset and +1, +2, +3 s of game time. Control onsets come every 20-40 s of play, never within 4 s after a burst, so the reaction rate after a burst can be compared with the control rate.

**run.json:**
- `danger`:
  - `danger_s`: a danger sample is stage 1 or more, the latched lock-on, or the chase.
  - `near_unwarned_s`: the Relay within 30 m in a straight line with no stage.
  - `relay_seen_lit_s`.
- `probes`: `bursts`, `controls`.
- `catches[]`: one per catch, with `fair`, `failed[]`, `g3`, `stage1_s`, `stage2_s`, `g3_source` (`hunter` from the lock-on, `log` when reconstructed), `touch`, `lock_on_metres`, `bursts_in_encounter` and `seen_lit_s`.
- The danger and seen seconds count game time, so a reader or close-up hold adds nothing.

**Still to come:**
- `shed` and `relit` rows, and the "player's cell in a shed circuit" term of the danger test. They come once `FrontRoomsTerritoryLamps` raises `CircuitShed(circuit, centre, lamps)` and `CircuitRelit`, plus whether the circuit is in view (关卡设计, spec §6 item 6).
- The core subscribes to those events in the same landing.
