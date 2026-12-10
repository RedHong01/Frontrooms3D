# Player data · 10 · A run log that answers Red's questions, and feedback from TestFlight players

Line 玩家数据与遥测调研 (`telemetry`), a sub-chat of 交互设计. Round 1, 2026-12-09.
- This round is research only. Nothing here is built.
- Sources are in `SOURCES.md`. Red's page, in Chinese, is `30_for_red_zh.md`.
- The lost watch's own design stays in `research/interaction/wayfinding/20_design.md` (交互设计). This doc only says what data the watch needs.

## 0. In short

- **Today's run log says what happened. It does not say where the player was, where they looked, or how it felt.**
  - It logs 41 event kinds at about 20 rows a minute (0.74 KB a minute).
  - It has no position or heading trace, no settings, device, build or frame rate, and no run summary.
  - It never leaves the device.
- **Red's questions in the line chats are the requirements (§2).** 25 questions are listed. Only 2 can be answered from today's log, 11 in part, and 12 not at all.
- **Proposal: run log v2 (§3).** Each run gets one folder holding three files:
  - `events.csv`: today's six columns plus eight more.
  - `trace.csv`: 2 samples a second, 35 columns.
  - `run.json`: the run's summary and the player's answers.
  - Size: about 15 KB a minute raw, about 300 KB for a 20-minute run, and under 100 KB zipped.
- **Asking the player (§4).**
  - Before the first run of each build: two questions.
  - After every run: three fixed questions and one rotating question.
  - All questions can be skipped and take under 20 seconds. The answers go into the same `run.json`.
- **Getting the data off the device (§5).** Red chose an automatic upload (D1, 12-09).
  - After a one-time consent card, each run is sent when it ends to this line's own Cloudflare Worker, stored in Workers KV (free plan, no payment method).
  - No third-party SDK.
- **Privacy (§6).**
  - Nothing is sent before the player agrees, and nothing from the App Store version: only TestFlight builds collect (D5).
  - No names are recorded.
  - Player files never go into the public repo.
- **Built 12-09.**
  - The run-log core: `Assets/Scripts/RunLog/`, owned by this line on Red's D6.
  - The Worker and the pull tool: `Tools/runlog/`.
  - The other lines' parts are routed (§7).
- **Each line's asks are in §7, and the phases in §8.** Red's decisions are in §9.

## 1. What Red asked, and how this doc reads it

Red, 2026-12-09 09:49:54 PST, in 交互设计's chat (a plain user turn, verbatim):
"同时给予我在每一个对话里面询问的问题，我认为你开启一个子对话去进行research，思考玩家的的游戏日志能够如何精度更高，比如说提供更多数据让我们这些游戏设计师来review。以及我也需要你思考比如说如何在testflight每一局游戏结束之后/或者游戏开始之前让玩家可以发送他们的体验数据去供我分析，大部分主流的游戏厂商都是怎么做这部分的，以及这些数据怎么和我的游戏玩法，还有以优化我的游戏体验为目标高度相关"

This doc reads the first clause as 基于 ("based on"). It covers both senses:
1. The design questions Red asks in each line's chat are the requirements. Every field below answers at least one of them (the §2 table).
2. For each line, §7 says which of Red's questions its data answers and what it would have to log or build.

If Red meant something else, the Chinese page asks.

## 2. Red's questions, and the data that answers them

**Where the questions come from:**
- Red's own chat turns from 12-05 to 12-09.
- Sections 4 and 5 of every line's state file.
- `RED_ACTIONS.md`.
- The playtest instruments already on disk: `research/tutorial/30_playtest_plan.md` §6 and `Documentation/Course/DIARY12.md`.

**How to read the table:**
- "Today" says whether today's log answers the question: yes, partly or no.
- Fields are named as in §3: `events.csv` rows look like `kind`, trace columns are bare names, and `run.json` keys are dotted.
- "Builds it" follows RULES rule 3. M, I and S refer to the per-line asks in §7.

**The lost watch changed during this round.** 交互设计 landed v2 at 12-09 10:13, on Red's "全部按推荐" (LANDINGS).
- Every metre walked now adds to `LostMetres`, and each gain on the leg's best route pays back 1.5 times the gain.
- The stages start at 90, 180 and 600 lost metres (v1: 180, 360, 600).
- Near the goal (12 m by route) nothing counts and the stage holds.
- The wall leans 30° at stage 1 and 60° at stage 2.
- The fields below follow v2. They log the watch's inputs as well as its outputs, so later versions can be replayed on the same runs.

**What the 12-06 review had to rebuild by hand.** QA/Playtest review's report (`/Volumes/Mac2026/Projects/FrontRooms/Work/FrontRoomsPlaytestWork/2026-12-06/REPORT_zh.md`, outside the repo; its §3-§5 read 12-09) worked these out from the videos, frame by frame. v2 gives each one directly:

| Worked out from video | How | v2 field |
|---|---|---|
| Stage 2 did fire about 7 min after the stair key, but nobody read the evacuation plan as help | watching for the plan on walls | `lost`, the `sheet` rows (exist), `seen` |
| The player walked about 0.8 m/s on average, mostly at the slow gait | lost metres against the clock | `speed`, `gait` |
| Times per floor and per leg: key 5:10, out of the reception 5:54, nearest the EXIT at 13:50-13:58, caught 23:14 | reading the clock in the video | `floors[].milestones_s`, `legs[]`, `route_m` |
| No turned arrows before 21:52 | a frame every 6 s | `arrows`, `vis` |
| 21 % of the wandering was in blue office areas with no wallpaper, where arrows cannot show | the same frames | `zone` (new trace column) |
| Phone use: player 1 once (8:44-8:56), player 2 twice (about 24 s each) | phone screen detected every 2 s | `phone`, `page`, `phone` rows |
| Close-ups that hold the world | reading the frames | `phase` |
| Player 1 played outdoors in daylight with one earbud at first, so dimming and sound cues were hard to catch | the recording | `run.json` `screen.brightness`, the first-launch hearing question |
| Player 2's frame rate was low | the recording | `fps`, `ft_max` |
| English strings showed in Chinese mode | what the player said | `loc miss` |

**QA/Playtest review's answer by message (12-09, just after this doc's 10:15 landing).** P1 played on an iPad with a pad, in Chinese, outdoors in daylight, with one earbud at first; times are the iPad's screen recording. P2 played remotely on an iPhone by touch, in English, while screen-recording into Zoom; times are Zoom time.

Moments where QA wanted a number the CSV lacks:

| Moment (QA) | What would have answered it | v2 field |
|---|---|---|
| P1 13:50-13:58: the EXIT door in view about 10 m away, stair key in hand, and P1 turned away | the target on screen, its distance and seconds | `vis`, `seen` (distance), the derived turn-away (§3.7) |
| P1 passed the "RB · 手机" row three times | each prompt shown, used, or gone unused | `prompt` (new) |
| P2 sat on the title for 1:36 ("I can't move", "can't skip") | launch, title ready, first input, start | `title` (new) |
| P1 went to the home screen before the run; P2 left the app at 13:30 | the app to background and back, from launch | `app`, `rt` from the scene load |
| P1's picture froze for 3 s at 21:48.75; P2: "only about 15 fps", "the phone lags" | frame time and hitches, the frame rate with the phone up | `fps`, `ft_max`, `hitch`, `phone` |
| P1 swore at 19:20 with nothing on screen, maybe at a sound | cue sounds that reached the player, with distance | `sound` (new, phase 2) |
| Close-ups: `inspect` logs only the open, and `read plan` counts only the placard | each close-up's open and close, with seconds | `inspect end` (new) |
| The lost watch's hold within 12 m of the goal | the hold starting and ending | `lost` hold rows (new) |
| Output route (speaker or headphones), volume, screen brightness | iOS: the AVAudioSession route and output volume; `UIScreen.brightness` | `run.json` `audio`, `screen` |
| Red's three questions at the 10-minute mark (what the game is about, the goal, the next step); P1's answers were inaudible | a slot for those three after the run | the rotating question (§4.2) |

QA's checks against today's CSV:

| Check | Today (QA) | v2 |
|---|---|---|
| The stage-2 sheet appeared | partly: a `lost` stage-2 row. The code has logged `sheet` rows (hang, move, seen, withdraw, re-hang) since 12-03, but no Mac log holds one yet | `sheet`, `vis` S, `inspect end` |
| Leg times (floor, key, EXIT) | yes, from the floor, station, key, unlock and exit sealed rows | `legs[]`, `floors[].milestones_s` |
| The longest stretch without getting nearer | partly | `route_m`, `best_m` |
| The Relay near | yes for the Relay; no for whether the arrows could be seen | `vis` A, `zone` |
| Phone use | partly: the first raise only | `phone` rows, `phone`, `page` |
| Reader and close-up time | partly | `inspect end`, `phase` |
| EXIT seen but not taken | partly: the phone's mark row, with no distance and no turn-away | `vis` E, `seen` distance, the derived turn-away |
| Input, settings, frame rate, brightness, volume, headphones, app pauses | no | `input`, `settings`, `fps`, `run.json` `audio` and `screen`, `app` |

What the players said, as QA paraphrased it, against §2's questions:
- A1: P2 at 11:40-12:09: "the arrows change sharply only when chased… can you only get out when chased?" P1 at 22:18-22:30 does not dare to follow the arrows.
- A2 and C1: P1 at 10:14: "already lost, can't find north". At 12:38: "this map is like not looking". P2 at 6:10 and 13:00 cannot find themselves on the phone's map.
- E1: P2 at 7:06-7:15 begs it to stop chasing.
- Fatigue: P1 at 18:49: "never mind, I don't care, I want to go home". This feeds the quiet stretches in §3.7.

| ID | Red's question (where, when) | The data that answers it | Fields | Today | Builds it |
|---|---|---|---|---|---|
| **A** | **Lost, and the wall arrows.** 交互设计's chat, 12-09 09:17-09:20 PST: "墙纸箭头变换到底是什么时候会被触发…像是一个无头苍蝇一样乱转", and "如何合理的去判断玩家是否已经迷路了" | | | | |
| A1 | When do the arrows turn, and were they there while the player was lost? | Each turn or lean, with its cause (warning, chase, lost stage), place and pointing direction; whether a turned wall was on screen; whether the player stood where walls have wallpaper at all; the lost stage at the same moment | `arrows` (extended), `arrows`, `vis`, `zone`, `lost`, `warn` | partly: why only | 关卡设计 (M3, M5) |
| A2 | When is a player lost, and how should the game judge it? | Per leg, at 2 Hz: the route metres to the goal, the best so far and the watch's lost metres; the cells entered; the player's own "how lost" (1-5); QA's video moments as labels | `route_m`, `best_m`, `lost_m`, `lost`, `legs[]`, `survey.lost` | no: `lost` rows only on a stage change | 交互设计 (I-1), 关卡设计 (M2), this line (T2) |
| A3 | Why did nobody reach stage 2 in a 20-minute playtest? (On video, QA found stage 2 did fire, but went unread.) | When the watch was counting and why it held (close-up, warning, chase, goal near, not playing); when legs reset (new floor, key, re-plan); whether the stage-2 plan was seen and opened | `lost_on`, `lost_why`, `leg start` / `leg end`, `sheet` rows, `seen` | partly | 交互设计 (I-1), 关卡设计 (M1, M3) |
| **B** | **The light as the warning.** 系统设计's sub-chat 灯光怪物指示逻辑, 12-09 09:22 and 09:27 PST: "灯光灭掉/灯光扇动本质上是怪正在迫近的indicator" is not felt by players; "玩家…似乎完全不会走到完全黑暗的区域" | | | | |
| B1 | Do players notice the lamp dips and read them as the Relay coming? | Warning stage and the lamp state around the player over time; the burst's lamps in view; the player's speed and heading in the 5 s after a burst against the 5 s before; their answer to "what warned you" | `w1 burst` (extended), `probe`, `stage`, `lamps_dim`, `lamp_mean`, `speed`, `yaw_rate`, `gait`, `survey.warned_by` | partly: bursts are logged | 关卡设计 (M4), 交互设计 (I-4) |
| B2 | Do players ever stand in real darkness, and is darkness tied to danger? | Share of play time with few lit lamps near the player, inside and outside warnings; optionally a rendered light level | `lamps_lit`, `warn` (later a luminance probe) | no | 关卡设计 (M4), Lighting (later) |
| **C** | **The reception, the keys and the phone's introduction.** 关卡设计's 钥匙箱逻辑设计 sub-chat, 12-09 09:12 PST: "否则玩家从流程上压根不知道手机是从哪来的"; 教程设计's Q1 and Q5; DIARY12 objective 1; 30_playtest_plan Q1 and Q2 | | | | |
| C1 | Do players know where the phone came from, how to take it out and what it is for? | Time to the first raise; raises before the first key; the rotating question "What is the phone for?" | `phone` raise rows, `floors[].milestones_s.first_raise`, `survey.rotating` | no: only the first raise after a stored plan | 关卡设计 (M8) on 交互设计's events, 教程设计 |
| C2 | Which reception order (tutorial Q1: A, B or C) gets players out fastest with the fewest wrong tries? | The floor-1 funnel and its wrong tries per variant | `floors[0].milestones_s`, `floors[0].tries`, a variant flag | partly: the reception rows exist | 关卡设计 (M6), 教程设计 |
| C3 | Can a new player get from the reception to the floor-1 EXIT without help? How long does it take, and where do they stop? | Floor 1's times; the outcome of every run, including a quit; where the player was when the run ended | `outcome`, `floors[0]`, the trace's last rows | partly: `exit sealed` only | 关卡设计 (M1, M6) |
| C4 | Do players read the evacuation plan, and long enough (tutorial Q5)? | Close-up seconds per plan | `read plan counted` (exists) | yes | (exists) |
| **D** | **The phone.** DIARY12 objective 2 and remaining issue 1; 系统设计's chat, 12-06 13:44 PST: "从屏幕右侧往中间滑动的区域判定有一些严格，以至于玩家很多时候容易滑动不出来手机" | | | | |
| D1 | Do players raise the phone with the Relay near, and what does it cost them (Player Takeaway 1)? | Each raise and lower, with the warning stage, the Relay's distance and the seconds raised; catches while raised | `phone` raise and lower rows, `phone`, `phone.raised_in_danger_s` | no | 关卡设计 (M8), 交互设计 (I-2) |
| D2 | Are the battery numbers right ("guesses until someone plays")? | The charge curve against time raised; deaths; docks | `charge`, PH10 rows (exist), `phone.*` | partly | 交互设计 (I-2) |
| D3 | Is the right-edge swipe that brings the phone back too strict on iPad? | Every swipe attempt: how far from the edge it started, travel, speed, and result; the success rate per device | `swipe` | no | 交互设计 (I-3) |
| **E** | **The Relay's pacing and fairness.** 总控's open asks (Relay v2 first-play timing; C44 "用 v2，测试过了才用"); 教程设计's Q2 (a cause line on the caught card); 30_playtest_plan Q4; DIARY12 objective 3 | | | | |
| E1 | Do catches feel fair: was the player warned, and did they see the Relay first? | Time from the first warning to the catch; seconds the Relay was on screen before the catch; chase length; the rotating question "Did you see it coming?" | `fair catch`, `lock-on`, `seen` relay rows, `catches[]`, `vis`, `survey.rotating` | partly | 关卡设计 (M1, M3) |
| E2 | When should the Relay first come? | First call and arrival against the player's progress (cells, plan, key) | `relay`, `dispatch`, `tier` (exist), `relay.first_call_s` | yes, mostly | (exists) |
| E3 | Do real players escape chases on v2 as often as the bots did (C44)? | The outcome of each chase | `chase end` | partly: no escaped row | 关卡设计 (M1) |
| **F** | **Performance and settings.** 设置菜单与画质预设 (RT glass at LOW and MEDIUM, ULTRA vs HIGH, 40 and 120 FPS on the Duo, the air tiers waiting on device timings); 着色器预加载优化 (record IOS_Metal); 关卡设计 (title-time loading on the slowest iPhone) | | | | |
| F1 | Does each preset hold its frame rate on each device? | Frame rate and worst frame each half second, hitches, the preset, the device | `fps`, `ft_max`, `hitch`, `settings.*`, `device` | no | 关卡设计 trace (M2) to 设置菜单's spec (S3) |
| F2 | Where do shader stalls happen on iPhone and iPad? | Frames of 100 ms or more, with place and what was loading | `hitch` rows, `x`, `z` | no | 关卡设计 (M2), 着色器预加载优化 |
| F3 | How long does each title loading step take on a slow device? | Step times | `load` rows | no | 关卡设计 (M7) |
| **G** | **Localization.** Red, 12-09 09:56 PST, in 教程设计's chat: "现在很多内容没有被翻译成对应语言，很多部分还是保持多语言混用" | | | | |
| G1 | Which strings show untranslated in the player's language? | The first fallback per key per run, with the language | `loc miss`, `loc_missing` | no | 设置菜单与画质预设 (S2) |
| **H** | **The course record.** 周志 · 课程交付: DIARY10-12 need "who played (seen the game before?), date, build, device; where they got stuck; favourite / least favourite" | | | | |
| H1 | Who played what, on which device and build, and where did they stop? | The run summary, the first-launch question and the optional note | `run.json` (build, device, start_local, floors, outcome, survey) | partly: the date in the file name only | 关卡设计 (M1), this line (T1) |
| **I** | **Controls and defaults.** 交互设计 (device glyphs, three-platform parity); 教程设计 Q3 (captions on by default) and Q4 (the desktop title and pause) | | | | |
| I1 | Which input do players use, and do they switch? | Input device per sample; device changes | `input`, `input` rows, `input_s` | no | 交互设计 (I-2, I-3) |
| I2 | Do players keep the defaults (captions on, phone hints, sensitivity)? | Settings at the start and every change | `settings` rows, `settings.*` | no | 设置菜单与画质预设 (S1) |
| I3 | Do players use pause and END RUN as designed? | Pause opened and closed; END RUN | `pause` rows, `outcome` quit | no | 关卡设计 (M7) |
| **J** | **The run's shape.** 关卡设计's card 7 (where the pool and the well come in a run); Run! rooms | | | | |
| J1 | Where do players spend their time, and which rooms do they remember? | Time per zone kind per floor; Run! rows (exist); the free note | `zone` rows, trace positions, `survey.note` | partly | 关卡设计 (M2) |
| **K** | **The playtest review.** QA/Playtest review's chat, 12-09 09:32 PST: "具体迷路时来自于什么，有什么问题，应该分发给那几个对话" | | | | |
| K1 | Line the video up with the log, so each moment in the video has its numbers | The run's wall-clock start to the second; the real clock on every row; a visible sync moment (the start door opening) | `start_local`, `rt`, `start door opens` | partly: the file name gives the start to the second, but `time_s` stops in pauses | this line (T1), QA/Playtest review |

## 3. Run log v2

### 3.1 Today (v1), measured 12-09

**The writer.**
- `FrontRooms3DGame.Event` and `SaveEvents` are at `FrontRooms3DGame.cs` 5559-5586. There are 98 call sites.
- One CSV is written per scene load, which is one run. `session` is the launch count, kept in PlayerPrefs.
- The file is saved at a floor change, at a catch, when the app pauses, at quit and when the scene is destroyed.

**The columns.**
- `time_s,event,detail,relay_m,floor,session`.
- `time_s` is the game clock. It stops in pause, on the title and while the reader holds.
- `relay_m` is the straight-line distance to the Relay, and -1 before the Relay is released.

**Red's Mac, 12-09.**
- 660 files, 528 of them from October (mostly harness runs). They hold 41 event kinds.
- The 135 files of 2 minutes or more have a median of 20.4 rows and 0.74 KB a minute.
- Since 11-12 there are only 9 files, the longest 4.8 minutes.
- The 12-06 iPad playtest's log is still on the iPad. The iPad's Documents folder is shared from the next iOS build on (`land_ioslogs`, `TOUCH_CONTROLS.md` §3.3).

**Gaps.**
- No position or heading trace. Place comes only from `zone` rows, door positions and the cells in some details.
- No input device, platform, build, settings, language or frame time.
- No run summary and no per-leg rows.
- Run endings are incomplete:
  - An escape has no `outcome` row, only `exit sealed`.
  - A quit, a background kill or a crash leaves no outcome at all.
- Phone raises and lowers are not logged, only the first raise after a stored plan.
- The lost watch logs a row only when its stage changes. It does not log the walk and route numbers it judges by, or when it is paused.
- Nothing says whether a cue (the arrows, the lamps, the Relay) was on screen.
- No consent and no player id.

**Hooks that exist but are not logged.**
- `FrontRoomsPhone.RaiseStarted`, `LowerStarted`, `Lowered`, `AsideDragStarted`, `AsideDragCancelled` and `ScreenChanged`.
- `FrontRoomsSettings.Changed` and `FrontRoomsQuality.Changed`.

### 3.2 Files, saving and the version

**One folder per run:** `<persistentDataPath>/runs/<yyyyMMdd-HHmmss>-<run_id>/`, holding `events.csv`, `trace.csv` and `run.json`.
- On iOS this is the app's Documents folder, which Files and Finder show.
- On the Mac it is `~/Library/Application Support/Red Wang/FRONTROOMSSS/runs/`.
- v1 files stay where they are, and readers accept both.

**Saving.**
- Rows are appended and flushed every 10 s, and at today's save points (floor, catch, pause, quit, destroy).
- `run.json` is rewritten at each save point.
- A crash then loses at most 10 s, and a run with no `outcome` row reads as a crash or a kill.

**The version.**
- `schema` is 2.
- A new optional column or a new event kind keeps 2, and readers skip what they do not know.
- Renaming or removing a field, or changing a unit, raises the number.
- This keeps the schema version apart from the app version, as the AWS game-analytics schema does.

**Ids.**
- `run_id` is 8 random hex characters per run.
- `install_id` is a random UUID per install, kept in PlayerPrefs. A settings row resets it.
- `session` stays as today.
- No name, email, IDFA or IDFV is used.

### 3.3 `events.csv` (sparse, for people)

**Columns.** The six of v1 come first, in the same order, so old readers still work. Eight columns are added after them:

| Column | Unit | Answers |
|---|---|---|
| `rt` | real seconds since the run's scene loaded (the title counts), 0.1 | K1: the video clock; time on the title |
| `x`, `z` | metres, 0.1 | the place of every row: heatmaps of doors, catches, inspects and turns |
| `leg` | 1, 2, … within the run | groups rows by leg (A2, A3) |
| `relay` | `HunterState` name | what the Relay was doing at that row (E1) |
| `warn` | 0-2 | the warning stage (A1, B1) |
| `lost` | 0-3 | the lost stage (A1-A3) |
| `phone` | 0 down, 1 raised, 2 aside | D1 |

**New kinds, and old kinds that change.** Every v1 kind stays.

| Kind | Detail | When | Answers |
|---|---|---|---|
| `run` | `schema=2;run=…;install=…;build=0.1.1 (25) 7bc67fd7;platform=…;device=…;lang=…;quality=…;fps=…;input=…` | first row | all; H1 |
| `leg start` / `leg end` | goal (station, EXIT), route metres at the start, metres walked, cells entered, end (reached, new floor, caught, re-planned) | each leg | A2, A3, C3 |
| `outcome` | `escaped floor N`, `caught`, `quit`; extended at a catch with seconds since the first warning, seconds the Relay was seen, chase length | each end | C3, E1, I3 |
| `chase end` | escaped, caught or gave up; seconds | each chase | E3 |
| `seen` | `exit door`, `lost sheet`, `arrows`, `relay`, `station tv`, `key cabinet`: the first sight per floor (the Relay: per approach), with distance; `seen end` with the seconds in view | 2 Hz probe | A1, A3, C3, E1 |
| `phone` | `raise` (charge, warning stage, Relay metres); `lower after N s`; `aside drag` started or cancelled | each one | C1, D1, D2 |
| `swipe` | edge, start distance from the edge in points, travel, peak speed, result (out, cancelled, too short, too slow) | each attempt on handhelds | D3 |
| `input` | the new device (touch, pad, keys) | on change | I1 |
| `settings` | `key=value` | on change | F1, I2 |
| `pause` / `app` | pause opened or closed; the app to background or foreground, from launch | each one | I3; explains gaps |
| `title` | `launch`, `ready`, `first input`, `start`, each with seconds | the title | F3; P2's 1:36 on the title |
| `inspect end` | the close-up's id, seconds open, full view used | each close | C4; close-up time |
| `prompt` | `shown <id>`, `used <id>`, `gone <id> after N s` (the plan's `RB · PHONE` row, phone hints, door hints) | each one | C1: prompts passed by |
| `audio` | the output route (speaker, headphones, Bluetooth) and the volume, on iOS | start and each change | B1: a muted player, one earbud |
| `sound` (phase 2) | a cue sound that reached the player: its name and distance | each one | B1; 30_playtest_plan Q5; unexplained frights |
| `hitch` | frame milliseconds (100 or more) and what was loading | each one | F2 |
| `load` | title step and milliseconds | title | F3 |
| `loc miss` | key, language | first per key per run | G1 |
| `survey` | the answers in one row (also in `run.json`) | after the run | A2, B1, C1, E1 |
| `arrows` (extended) | why; the room set's cells; the direction they point | each turn | A1 |
| `stage` | the new warning stage, W (the hunter's `WarningDistance`), the flat metres | each change | A1, B1, E1 |
| `lock-on` | sight or touch, straight metres, the stage, the hunter's G3 runs, the hold (v2) | each lock-on | E1 |
| `seen` / `seen end` (the Relay) | the Relay in view (`PlayerSeesRelay`) with `RelayLit` and metres; `seen end` with the seconds in view | edges, at most two rows a second | E1 |
| `probe` | `burst N` or `control N`, +0 to +3 s: speed, yaw change since the onset, pitch, gait, phone, in the room set; `contaminated` | each burst onset; controls every 20-40 s of play | B1 |
| `fair catch` | yes, no or unknown; G3 runs; bursts in the encounter; seconds seen lit in the 5 s before; the failed parts | each catch | E1 |
| `lost` (extended) | also `hold` and `hold end`, when the goal comes within 12 m by route and when it leaves | each one | A2, A3 |
| `w1 burst` (extended) | lamps; dipped lamps in view; Reduce Flashing on or off | each burst | B1 |

### 3.4 `trace.csv` (dense, for tools)

**When it samples.**
- 2 samples a second on the real clock, from the start door to the end of the run. The title is left out.
- One extra sample is taken at each event row, so a row and the trace line up exactly.

**Why 2 Hz.**
- The walk is 3.2 m/s, so 2 Hz puts samples 1.6 m apart, closer than one 3 m cell.
- Kane & Lynch sampled every second (Drachen, Canossa and Sørensen, ch. 14).
- `yaw_rate` keeps the quick looks that 2 Hz would miss.
- 1 Hz halves the size but cuts corners. 5 Hz is 2.5 times the size for little gain.

| Column | Format | From | Answers |
|---|---|---|---|
| `t` | game seconds, 0.1 | core | joins with `events.csv` |
| `rt` | real seconds, 0.1 | core | K1 |
| `phase` | P playing, Z paused, I inspect, R reader, C caught | core | I3; time in menus and close-ups |
| `floor` | 1, 2, … | core | all |
| `x`, `z` | metres, 0.1 | core | heatmaps; lostness; where they stopped (C3) |
| `y` | metres, 0.01 | core | stairs |
| `yaw`, `pitch` | degrees, whole | core | where they looked |
| `yaw_rate` | the largest turn rate in the half second, deg/s | core | looking around; the reaction to a warning (B1) |
| `speed` | m/s, 0.1 | core | stops and reactions (B1) |
| `gait` | 0 still, s slow, w walk, r run | 交互设计 | B1, D1 |
| `input` | t touch, p pad, k keys and mouse | 交互设计 | I1 |
| `leg` | 1, 2, … | core | A2, A3 |
| `zone` | the zone kind the player stands in (for example a wallpapered Level 0 room or a blue office area) | 关卡设计 | A1: arrows can only show on wallpaper; J1 |
| `route_m` | route-field metres from the player's cell to the leg's goal, 0.1 | 关卡设计 (`FrontRoomsWayfinding`) | A2: the input the watch judges |
| `best_m` | the least `route_m` so far in the leg | 交互设计 (the watch) | A2 |
| `lost_m` | the watch's own measure: v2's `LostMetres` (metres walked while counting, less 1.5 times each gain on the best) | 交互设计 (the watch) | A2, A3 |
| `lost` | 0-3 | 交互设计 (the watch) | A1-A3 |
| `lost_on`, `lost_why` | 1 counting or 0 held; c close-up, w warning, h chase, g goal near, n not playing | 交互设计 (the watch) | A3 |
| `relay` | `HunterState` as a number | core | E1-E3 |
| `relay_m` | straight-line metres (v1's) | core | E1 |
| `warn` | 0-2 | core | A1, B1, D1 |
| `arrows` | 1 if turned arrows show in the player's room set | 关卡设计 (`FrontRoomsWayCueDriver`) | A1 |
| `vis` | the key targets on screen and not hidden, as letters: E the EXIT door, S the lost sheet, A turned arrows, R the Relay, T the station TV, K the key cabinet (empty when none) | 关卡设计 | A1, A3, C3, E1 |
| `lamps_lit` | lamps within 8 m at level 0.15 or more, not dipped and not Failing, Dead, Dim or Off | the run log (`LampLevel`, `LampBaseLevel`, `LampModeOf`) | B2 |
| `lamps_dim` | the other lamps within 8 m (dipped, failing, dead, dim or off) | the run log | B1, B2 |
| `lamp_mean` | the mean level of the lamps within 8 m, 0-1 | the run log | B2: how dark it is where the player walks |
| `phone` | 0 down, 1 raised, 2 aside | 交互设计 | D1 |
| `page` | map, notes, docs, reader | 交互设计 | C1, D1 |
| `charge` | % | 交互设计 | D2 |
| `fps` | frames in the interval divided by its length, 0.1 | core | F1 |
| `ft_max` | the worst frame in the interval, ms | core | F1, F2 |
| `hitch` | frames of 50 ms or more in the interval | core | F1, F2 |
| `thermal` | 0-3 on iOS (needs a small native call, so phase 2), else empty | 交互设计 or 设置菜单 | F1 |

### 3.5 `run.json` (the run's summary)

It is written at every save point and completed at the end. It is about 3-6 KB. Example values:

```json
{
  "schema": 2,
  "run_id": "7f3a9c21",
  "install_id": "a random UUID, resettable in settings",
  "session": 112,
  "build": {"version": "0.1.1", "number": 25, "sha": "7bc67fd7"},
  "platform": "iPadOS", "os": "iPadOS 18.6", "device": "iPad14,1",
  "screen": {"w": 2388, "h": 1668, "brightness_start": 0.62, "brightness_min": 0.55},
  "start_local": "2026-12-12T15:02:11-08:00",
  "lang": "en",
  "settings": {"quality": "HIGH", "fps": 60, "captions": true, "reduce_flashing": false, "text_size": 100, "phone_hints": true},
  "input_s": {"touch": 812.4, "pad": 0, "keys": 0},
  "gait_s": {"still": 210.5, "slow": 640.2, "walk": 300.1, "run": 109.4},
  "audio": {"route": "headphones", "volume_start": 0.5, "volume_min": 0.5},
  "outcome": "caught", "floor_max": 2, "game_s": 1260.2, "real_s": 1402.9,
  "floors": [
    {"floor": 1, "seed": 1261159027, "s": 66.9,
     "milestones_s": {"start_door": 17.6, "plan_read": 45.2, "first_raise": 46.0, "key": 53.8,
                      "reception_unlocked": 59.1, "exit_seen": 60.6, "exit_unlocked": 64.1, "sealed": 66.9},
     "tries": {"reception_locked": 3, "key_before_read": 0, "exit_locked": 0}}
  ],
  "legs": [
    {"leg": 1, "floor": 1, "goal": "station", "start_s": 20.2, "end_s": 53.8, "end": "reached",
     "route_m_start": 48.0, "walked_m": 61.5, "efficiency": 1.28, "cells": 22, "cell_entries": 27,
     "lostness": 0.21, "lost_max": 0, "lost_s": [0, 0, 0], "arrows_s": 0, "warn_s": 0}
  ],
  "relay": {"first_call_s": 212.0, "chases": 2, "chases_escaped": 1, "catches": 1,
            "warned_before_catch": true, "seen_before_catch_s": 2.5},
  "danger": {"danger_s": 184.5, "near_unwarned_s": 22.0, "relay_seen_lit_s": 6.5},
  "probes": {"bursts": 9, "controls": 31},
  "catches": [{"t": 1260.2, "floor": 2, "fair": "no", "failed": ["never seen"], "g3": true, "stage1_s": 7.5,
               "stage2_s": 2.1, "g3_source": "hunter", "touch": false, "bursts_in_encounter": 2, "seen_lit_s": 0.0}],
  "phone": {"raises": 9, "raised_s": 74.0, "raised_in_danger_s": 12.5, "charge_start": 44, "charge_end": 12, "died": 0, "docks": 1},
  "perf": {"fps_p5": 41.0, "fps_median": 59.8, "hitches_100ms": 3},
  "loc_missing": 0,
  "consent": {"version": 1, "given": "2026-12-12T14:58:40-08:00"},
  "survey": {"asked": true, "lost": 4, "scared": 3, "warned_by": ["sound"],
             "rotating": {"id": "phone_for", "answer": "map"}, "note": "", "skipped": false},
  "sent": null
}
```

### 3.6 Sizes and rates

**How the sizes were measured, 12-09:**
- `events.csv`: the eight new columns were added to Red's 135 real logs of 2 minutes or more.
- `trace.csv`: a synthetic 20-minute trace with 30 of the 35 columns, written at 2 Hz.
- The synthetic trace is random noise. Real traces change smoothly, so they compress better than this.

| File | Rate | Raw per minute | 20-min run, raw | Zipped |
|---|---|---|---|---|
| `events.csv` v1 | about 20 rows a minute | 0.74 KB (measured) | 15 KB | n/a |
| `events.csv` v2 | about 25 rows a minute | about 1.6 KB (1.33 KB measured with the eight new columns, plus the new kinds) | about 32 KB | about 12 KB (2.7 times smaller, measured) |
| `trace.csv` | 2 Hz | about 14 KB (11.6 KB measured for 30 columns) | about 280 KB | about 80 KB (3.6 times smaller on noise) |
| `run.json` | at save points | n/a | 3-6 KB | n/a |
| **A run folder** | | **about 15 KB** | **about 300 KB** | **under 100 KB** |

**At other rates:** the trace is about 6 KB a minute at 1 Hz and about 29 KB at 5 Hz.

**At our scale:** 18 testers with 10 runs each come to about 54 MB.

### 3.7 What the tools work out (offline; this line in round 2, T2)

- **Heatmaps per floor** (1 m bins on the cell grid). They show where players walk, stand still (speed 0 for over 3 s), are lost (`lost` 1 or more), raise the phone, are caught and hitch.
  - Ch. 14 warns that heatmaps are "deceptively easy" to misread. Read them with the run's video or answers.
- **A funnel per floor, across runs.**
  - The steps are start, plan read, key, reception unlocked (floor 1), EXIT seen, EXIT unlocked and sealed.
  - It gives the share of runs that reach each step and the median time between steps.
  - Time to the key and time to the EXIT per floor fall out of it.
- **Per leg.**
  - Metres walked.
  - Path efficiency: walked metres divided by the route metres at the leg's start (1.0 is the shortest route).
  - Excess distance: (walked − shortest) / shortest.
- **Lostness per leg on cells (Smith 1996).**
  - N is the number of distinct cells entered, S all cell entries, and R the cells on the shortest route at the leg's start.
  - L = √((N/S − 1)² + (R/N − 1)²), where 0 means the player went straight there.
  - No standard cut-off exists, so calibrate one on our own runs.
- **Revisits and dwell.**
  - Backtracking: `route_m` rising while the player walks.
  - Dwell: still for more than 3 s.
  - Looking around: `yaw_rate` over 120 deg/s.
- **Lost-watch replay.** This is the main use for A2.
  - Run today's rule (v2), and any candidate rule, over the recorded `route_m`, `lost_on` and position series. Candidates include other thresholds, a time rule, a lostness rule or heading spread. The recorded `lost_m` and `lost` check that the replay matches the game.
  - This is `sim_stage2.py`, but on real runs.
  - Score each rule against the player's "how lost" answer and QA/Playtest review's coded moments.
- **The Relay.**
  - Catches per floor and chase escapes.
  - Time from the first warning to the catch.
  - Seconds the Relay was on screen before a catch.
  - Behaviour after a warning or a lamp burst: speed and heading change in the next 5 s, against the 5 s before (B1).
- **The phone.** Raises and seconds per floor, seconds raised in danger, the charge curve against the battery model, and catches while raised.
- **From the 12-06 moments (QA's message).**
  - Turned away: the EXIT door on screen within 15 m with the key in hand, then `route_m` rising for 10 s (P1 13:50-13:58).
  - Arrows followed or not: after a turn or a lean, does `route_m` fall in the next 20 s? (P1 did not dare, 22:18-22:30.)
  - Did the map help: after the map page closes, does `route_m` fall in the next 30 s? (P2: "where am I on the map?")
  - Quiet stretches: time with no new cell, no warning and no pickup. Long ones go with fatigue (P1 18:49).
- **Performance.** Frame rate (5th percentile and median) per device and preset, the frame rate with the phone up against down (P2: "the phone lags"), and the places where hitches happen.

## 4. Asking the player

### 4.1 What studios and researchers do

**Telemetry plus video plus a short prompt, read together.** This is the TRUE pattern.
- Microsoft's Halo 3 lab:
  - It logged player location, deaths (where and how), weapons and vehicles.
  - It recorded video of every session and linked each clip to the progress report.
  - It showed pop-up prompts every few minutes rating how engaged, interested or frustrated the tester felt.
  - Testers thought aloud. The lab ran over 3,000 hours with about 600 players.
- Microsoft's later slides mention an opt-in panel of about 18,000 volunteers.

**Valve (GDC 2009).**
- Designs are hypotheses and playtests are experiments: "get data early, get data often".
- Valve logged deaths, level times and friendly fire. Its slides include a death heatmap of TF2's Dustbowl.
- Its survey example asks about L4D enemy difficulty on a 1-7 scale and has players rank 12 weapons.
- The slides warn that averages hide extremes. Observation is what catches navigation problems, and thinking aloud disturbs play.
- Steam Playtest has no survey tool, so developers collect feedback themselves. Steam's hardware survey is opt-in and asks a random sample (SUMMARY).

**Drachen, Canossa and Sørensen (Game Analytics, ch. 14).**
- Kane & Lynch sampled every 1 s: position, avatar and camera vectors, health, movement mode, crouch and cover. Checkpoints, pickups, kills and deaths were logged as events.
- Traces were read with screen and face video to find frustration. Signs were repeated deaths at one spot and rushed runs.
- Tomb Raider: Underworld divided its levels into map units and drew death heatmaps by cause (falling, traps, drowning).
- In Fragile Alliance 2, most "suicides" turned out to be a train. A warning signal on the train fixed it.
  - This is the same shape of problem as B1: a threat players did not read, fixed by a clearer warning.
- The chapter's own caution: metrics show what, not why.

**Post-match prompts.**
- Apex Legends asks one yes/no question ("did you enjoy the match?") at random after a death. It can be dismissed. Players say it follows bad deaths.
- Modern Warfare 2 asked about time-to-kill on a 5-point scale, and about match enjoyment.
- Overwatch removed "Rate This Match" in 2017. New players used it more, ratings rose after wins, and it cluttered the screen.
- No studio publishes how often its prompt appears.

**Questionnaires.**
- GEQ:
  - The core has 33 items on a 0-4 scale. The in-game version has 14 items, made for intervals during a session, and there is a post-game module.
  - Its terms rule out commercial use.
  - A 2018 review (73 papers; validation with N=633) did not support its seven-factor structure.
- PENS: 21 items on a 7-point scale. It is licensed: academic use is allowed, and commercial use needs permission. Its Relatedness items suit multiplayer.
- miniPXI: 11 items, one per construct, on a 7-point scale. Test-retest agreement over three weeks is .37-.70, so it is useful for groups, not for one player.
- No validated horror fear scale was found. A VR horror study used PANAS-X's fear items.

**What this means for FrontRooms.**
- Long standard questionnaires do not fit a 10-20 minute horror run on a phone.
- Studios ask 1-3 short questions at the end of a match.
- Ratings follow the outcome, so the outcome has to be stored with every answer.

### 4.2 The FrontRooms cards (a proposal; 叙事设计 writes the final words, 信息设计 the layout)

**Before the first run of each build**, after the consent card (§6.3). Both questions can be skipped.
1. "Have you played FRONTROOMSSS before?" NEVER · ONCE · SEVERAL TIMES.
   - This separates first-time learning (the tutorial measures) from repeat play.
   - It is also the course diary's "seen the game before?".
2. "How are you hearing the game?" HEADPHONES · SPEAKER · MUTED.
   - The warnings and the station TV's far band are sound. A muted player cannot be judged on them (B1; 30_playtest_plan Q5).

**After every run.** This covers a catch, an escape and END RUN, but not a crash. Every question can be skipped, and the card takes under 20 s.
1. "How lost did you feel?" 1 never – 5 always.
   - DIARY12 Q6 uses the same words. These answers are the ground truth for A2.
2. "How scared were you?" 1 not at all – 5 very. This feeds the Relay's pacing and B1.
3. "What warned you?" Tap any: LIGHTS · SOUND · WALL ARROWS · PHONE · I SAW IT · NOTHING · NOTHING CAME. This answers B1 and 30_playtest_plan Q4.
4. **The rotating question:** one per build, picked by Red from the lines' asks. Examples:
   - "What is the phone for?" MAP · LIGHT · CALLS · NOT SURE (C1).
   - "Did you see the catch coming?" YES · NO (E1).
   - "Which helped you most?" PLAN · TV · ARROWS · EXIT SIGN · PHONE · NOTHING (30_playtest_plan Q2).
   - "What were you trying to do?" A free line (30_playtest_plan Q1).
   - Red's three questions from the 10-minute mark of the 12-06 sessions, whose answers were lost to the recording: "What is the game about?", "What is your goal?", "What would you do next?" Free lines. Suggested for the first build that carries the card.
5. Optional and last: "One thing you would change." Free text that can stay empty.

**Rules for the cards.**
- **Scales:** 1-5, like the paper form FR-PT 05 and DIARY12, so paper and screen compare.
- **Outcome:** store it with every answer (Overwatch: ratings follow wins).
- **Every run:** ask after every run, not only after catches. Apex shows that asking after bad moments skews the answers.
- **Sample size:** with 18 testers there is nothing to sample away.
- **Never during play.** The Halo lab's in-play prompts fit long observed sessions, not a short horror run.
- **Languages:** the strings go through the localization table (9 languages).

**Later (phase 2):** "Tap where you felt lost" on the run's own map, drawn the way the phone's map is. This gives the lost judgment places as well as ratings.

### 4.3 Video, log and answers together

- `run.json` holds the start time to the second, and every row carries `rt`. The start door's `opens` row is both on screen and in the log.
- Together these let QA/Playtest review line a recording up with the log.
- Its coded moments (lost, scared, confused) go into a small CSV (`run_id, rt, label`). The lost-watch replay reads that CSV.

## 5. Getting the data off the device

### 5.1 The options

**Notes on the table:**
- Costs are for 20 and 200 players.
- Setup days are for one Unity developer.
- "Leaves the device" is what leaves by default.

| Option | Cost 20 / 200 | Setup | Leaves the device | App Privacy label | Mac build | Fit |
|---|---|---|---|---|---|---|
| TestFlight screenshot and crash feedback | free / free | none | the tester's screenshot or crash, comment, device and OS | Apple's own | yes | bugs and comments, never our files |
| App Store Connect feedback API (`betaFeedbackScreenshotSubmissions`, `betaFeedbackCrashSubmissions`) | free | half a day for a pull script; Red makes the API key | the same, by script; screenshot links expire | none | yes | later: pull feedback into the playtest folder |
| SEND through the share sheet (not chosen) | free / free | 1-2 line-days | only what the player sends, to where they choose | none while it stays out of the App Store version | needs a Finder reveal, or our own bridge later | the recommended option, not chosen |
| **Own endpoint: Cloudflare Worker + Workers KV (chosen, D1)** | free / free (Workers: 100,000 requests a day; KV: 1,000 writes a day, 1 GB) | 2-3 days, a Cloudflare account, a privacy policy page | only what we send | yes, once it reaches the App Store version | yes | **built 12-09** |
| Unity Analytics (UGS) | free under 50,000 MAU | 1-2 days | IP, install id, user id and IDFV by default; 13-month retention | yes | not confirmed | aggregate dashboards; raw rows only through Snowflake |
| GameAnalytics | free (no MAU cap); raw export from $499 a month | 1-2 days | not documented | yes | not confirmed | aggregate dashboards |
| Firebase Analytics | free | 1-2 days | app instance id; IDFA off with the Core pod; IDFV switchable | yes | **no**: Analytics is not in the desktop SDK | iPhone and iPad only |
| PlayFab | 1,000 lifetime accounts free in Development Mode (this mode's future is unclear) | 2-3 days | not documented | yes | not confirmed | not a fit |

### 5.2 Chosen: an automatic upload to our own Worker (Red, 12-09, D1)

Red, 12-09, in this line's chat, quoting D1's second option: "自动上传：玩家只点一次同意，之后不会再感觉到它。约 2–3 天，还需要你的 Cloudflare 账号和一个隐私政策页面。"

**How it works.** It was built 12-09: the game side is `Assets/Scripts/RunLog/FrontRoomsRunLog.Upload.cs`, and the receiver is `Tools/runlog/worker/worker.js`.
- **Who sends.** Only a TestFlight build:
  - on iOS, the install's App Store receipt is a sandbox receipt;
  - on the Mac, the build clone sets `playtest=1` in the config.
  - The Editor never sends.
- **Consent.** The player agrees once on the consent card (§6.3) and can stop in settings.
- **When.** A finished run is sent once its post-run card is answered or skipped. If that does not happen, it goes at the next run's start or 5 s after the next launch.
- **What.** One gzipped container per run (FRRUN1), at most 4 MB, with headers for the run, the install, the build and the platform.
- **Retries.** A failed send is retried at the next chance and given up after 20 tries.
- **The receiver.** A Cloudflare Worker writes into Workers KV.
  - KV's free plan allows 1,000 writes a day, 100,000 reads a day, 1 GB stored and 25 MiB a value (Cloudflare's KV limits page).
  - KV is used instead of R2 because R2 asks for a payment method even on its free tier.
  - The Worker also serves the privacy notice at `/privacy`, in English and 简体中文.
  - The sender's IP address is never stored.
- **Reading.** Red pulls the runs with `Tools/runlog/pull.py`, using a read key only Red holds, into `~/FrontRoomsPlaytest/testflight/`.
- **Red's setup.** About 15 minutes in the Cloudflare dashboard, with nothing to install (`Tools/runlog/README.md`).
  - The line then writes the Worker's URL into `Resources/FrontRoomsRunLogConfig.txt`.
  - Until then the game records but never sends.

**TestFlight's own screenshot feedback** stays for bugs. The What to Test note says so.

### 5.3 Not chosen

- **SEND through the share sheet** (one tap per run, no server). It stays a fallback idea. Red's own devices can always copy the `runs/` folder through Files or Finder.
- **A third-party SDK.**
  - It sends an IP address and device ids by default.
  - Its dashboards are built for retention and funnels, not traces and heatmaps.
  - Raw rows are paid or hard to reach: UGS gives them only through Snowflake, and GameAnalytics from $499 a month.
  - Firebase has no Mac support.

## 6. Privacy, consent and Apple's rules

### 6.1 Apple

**Guideline 5.1.1.**
- Every app needs a privacy policy link in App Store Connect and inside the app (5.1.1(i)).
- Collecting usage data needs the user's consent, and withdrawing must be easy.
- Collect only what the purpose needs (5.1.1(iii)). The guideline's own example is about reading the user's data: use pickers and the share sheet instead of asking for full access to Photos or Contacts.
- **Ask:** App Store · 构建 checks that the app has the in-app link today.

**What counts as collecting.**
- Apple: data is collected when it is "transmitted off the device" so that "you and/or your third-party partners" can reach it "for a period longer than necessary to service the transmitted request in real time".
- A tester mailing a run to Red plausibly counts. That is our reading; Apple has not said it.
- The optional-disclosure route needs, among other things:
  - the user to provide the data in the app's interface;
  - their name to be shown in the form;
  - an affirmative choice each time.
- The automatic upload is collection by this definition. It stays in TestFlight builds (D5), so the App Store label does not change.

**The App Store version.**
- The cards and the upload stay out of it (Red, D5: "只放在 TestFlight 版本里"). No product page shows TestFlight builds, so the label stays as it is.
- On iOS, the runtime check (the sandbox receipt, in `FrontRoomsRunLogNative.mm`) keeps an App Store install from ever sending, even if the same binary is submitted.
- On the Mac, the build clone's `playtest=1` must never reach a build that goes to App Review.
- **If Red ever wants the upload in the App Store version:** answer App Privacy first.
  - Usage Data › Product Interaction.
  - Diagnostics › Performance Data.
  - Identifiers › Device ID, if `install_id` is sent.
  - Not used for tracking.

**App Tracking Transparency.**
- Not needed.
- Apple's tracking means linking our data with other companies' data for advertising or ad measurement, or sharing it with data brokers.
- None of this does that, and no IDFA is read.

**Privacy manifest.**
- Unity 6 declares the required-reason APIs the engine uses: UserDefaults (CA92.1), file timestamps (C617.1 and 0A2A.1), system boot time (35F9.1) and disk space (E174.1).
- The run log's own file calls fall under the same categories.
- No third-party code is added. The native file uses only Foundation and AVFoundation, and none of the required-reason APIs.

**TestFlight external testing.**
- The first build of a group goes through Beta App Review.
- Only the Beta App Description is marked as required in Test Information.
- Builds expire after 90 days.
- Store hold (RULES 12): nothing here asks for an upload. Any build that carries this waits for Red's yes, as every build does.

### 6.2 Where the files live once they reach Red

- Keep them in `~/FrontRoomsPlaytest/<date>/`, outside the repo, as 30_playtest_plan §8 already says.
- The GitHub repo is public.
- Players are P01, P02 and so on, and the key that links names to numbers is not kept.
- The analysis tools read from that folder and write their reports there too.

### 6.3 The consent card (a draft; 叙事设计 puts it in the game's voice)

The elements follow GDPR Articles 7 and 13: who collects, what, why, where it is kept, for how long, that it is voluntary, how to withdraw or delete, a contact, an age floor, and plain words set apart from other text.

> **PLAYTEST RECORDING**
> This test build records each run: where you walk and look, what you open, when the threat is near, how you use the phone, your settings, your device model, the frame rate, the sound output and the screen brightness.
> It records no name, no contacts, no location, no camera and no microphone.
> If you agree, each run is sent to the developer's server when it ends. If not, nothing is sent.
> \<developer name\> reads it only to improve the game, for an ArtCenter course project. It is kept until \<date\> and deleted if you ask: \<contact\> (quote your install number, \<install8\>). Privacy notice: \<privacy url\>.
> You must be 18 or older. Every question is optional. You can stop sending at any time in settings.
> [ SEND MY RUNS ]   [ DON'T SEND ]

**What the choices do.**
- **DON'T SEND.** Nothing is sent and no post-run card appears. The run files stay on the device, as v1's log always has.
- **The record of consent.** `run.json` stores the consent version and state, because Art. 7 asks that consent can be shown.
- **Changing it later.** A settings row changes the choice at any time (S4).
- **Red's fill-ins.** Red chose, D5, 12-09: "构建里的开发者名，保存到本学期结束，用 TestFlight 里的反馈邮箱，只放在 TestFlight 版本里".
  - The values: the developer name as on the build, until the end of the Fall 2026 term, and the TestFlight feedback address.
  - They are set in the Worker's `DEVELOPER`, `KEEP_UNTIL` and `CONTACT`, and in the card's strings.

## 7. Asks per line

**Status (12-09):**
- Red decided D1-D6, T1 is built and landed, and the asks below are routed to each line's `briefs/<line>.md`.
- D1 made it an automatic upload, so there is no SEND button: the cards only call `SetConsent`, `SubmitIntro` and `SubmitSurvey` (CONTRACT.md §5).
- What the core already reads by itself is struck from the asks.

**Sizes** are line-days, assuming T1 is in place. Ownership follows RULES rule 3.

**Why a shared run-log core (T1).** Today `Event()` is a private method of `FrontRooms3DGame`, which 关卡设计 owns, so every other line has to ask 关卡设计 for each row. With T1:
- every line logs through `FrontRoomsRunLog.Row(kind, detail)`;
- every line adds trace columns through `FrontRoomsRunLog.Column(name, getter)`;
- every line adds `run.json` blocks through `FrontRoomsRunLog.Block(name, getter)`.

Every ask below then touches only its own line's files. This follows the audio contract's pattern ("game code only posts events").

**This line, 玩家数据与遥测调研.** On D6 it owns `Scripts/RunLog/*`, `Plugins/iOS/FrontRoomsRunLogNative.mm` and `Tools/runlog/*`.
- **T1, built 12-09.** `Assets/Scripts/RunLog/` holds:
  - the run folder, appending, the 10 s flush and the 2 Hz sampler on the real clock;
  - the Row, Column and Block registries;
  - the 31 built-in columns, read from other lines' public events and getters (CONTRACT.md §3);
  - `run.json` with floors, legs, lostness, the Relay, the phone, frame rates, settings, input and gait;
  - the consent, first-question and post-run survey API;
  - the upload and the iOS native file (TestFlight receipt, thermal state, audio route and volume, build number).
  - Without any other line it already covers most of the old M2, M8, I-1, I-2 and S1, the `audio` rows and the brightness.
- **T2.**
  - Done: `Tools/runlog/pull.py` (download, unpack, a table of runs).
  - To do: the per-run report, the floor funnels, the heatmaps and the lost-watch replay.
- **T3.** This doc's §3 and CONTRACT.md are the spec.
- **Next:**
  - Write the Worker's URL into the config once Red has set the Worker up.
  - Test the receiver with a synthetic run.

**关卡设计 (map).** Answers A1, A3, B1, B2, C2-C4, E1, E3, F3 and J1.
- **M1** (size 0.25):
  - Forward `FrontRooms3DGame.Event(kind, detail)` to `FrontRoomsRunLog.Row(kind, detail)`. It is one line, and v1's rows then land in `events.csv` too.
  - Add `chase end` rows: escaped, caught or gave up, with seconds.
- **M3:** the `vis` column and the `seen` rows, at 2 Hz. Size: 0.5.
  - A target counts when it is on screen, not hidden and within 40 m; the distance is logged too.
  - The targets are the EXIT door, the lost sheet, turned arrows, the Relay (each approach), the station TV and the key cabinet.
- **M4:** done by the core on 12-09 at 11:41: `lamps_lit`, `lamps_dim` and `lamp_mean` from `LampLevel`. Nothing is asked.
- **The lamp spec (§6 item 3):** nothing to add now.
  - W, `PlayerSeesRelay`, `RelayLit`, `TargetAcquired` and `LastLockOn*` are public, and the core reads them (CONTRACT §7).
  - Later, `FrontRoomsTerritoryLamps` raises `CircuitShed` and `CircuitRelit` (circuit, centre, lamps, in view). This line then writes the `shed` and `relit` rows.
- **M5:** the `arrows` column, and the `arrows` detail with the room set's cells and the direction the arrows point. Size: 0.25.
- **M6:** a `floor_milestones` block (Block) or rows. Size: 0.25.
  - The milestones are plan read, reception unlocked, EXIT seen, EXIT unlocked, sealed and the wrong tries.
  - The key cabinet and terminal come when they are built.
  - The core already has the key (goal switch), the first raise and the first warning.
- **M7:** `load` rows for the title steps. The core writes boot, scene, first input and start. Size: 0.25.

**交互设计 (interaction).** Answers C1, D1, D3 and I1, and builds the handheld cards.
- The core reads the lost watch, gait, input, phone, page and charge through public getters. Nothing is asked there.
- **I-2b (optional):** a public "phone aside" state, so `phone` can be 2. Size: 0.1.
- **I-3:** `swipe` rows from `FrontRoomsPhoneGesture`: edge, start distance from the edge in points, travel, peak speed and result. Size: 0.25.
- **I-4:** the cards on handhelds, calling the API in CONTRACT.md §5. Size: 1.
  - The cards are the consent card, the two first questions and the post-run card (3 + 1).
  - `TOUCH_CONTROLS.md` §3.3 gains the `runs/` folder.
- **I-5 (phase 2):** "tap where you felt lost" on the run's map.
- **I-6:** `prompt` rows: each on-screen prompt or hint shown, used, or gone unused. Size: 0.25.
  - This covers the plan's `RB · PHONE` row (which P1 passed three times), phone hints and door hints.

**设置菜单与画质预设 (settings_quality).** Answers F1, G1 and I2.
- The core reads the settings snapshot and its changes itself. Nothing is asked there.
- **S2:** `loc miss` rows: the first time in a run that a key falls back to English in another language. Size: 0.25.
- **S3:** say which numbers decide RT glass, ULTRA vs HIGH and the air tiers. The trace's `fps`, `ft_max` and `hitch` columns serve them. Size: 0.1.
- **S4:** the cards on the desktop, in the settings sheet's motion. Size: 0.75.
  - The settings rows: SEND MY RUNS on or off, the install number shown, and a reset.

**着色器预加载优化 (shader_prewarm).** Answers F2.
- Tag `hitch` rows with what was warming or loading. Size: 0.25.
- Read hitch places from ordinary device runs where that is enough, instead of a dedicated iOS development build.

**教程设计 (tutorial).** Answers C1-C4, I2 and I3. Size: 0.5.
- The milestone list for M6.
- Map 30_playtest_plan §6's measures onto v2 fields, so its "CSV" rows fill themselves.
- The rotating-question bank, with 叙事设计. The first build carries `red_10min`.
- A variant flag, if Red wants Q1's A, B and C compared on players.

**系统设计 (system).** Answers B1, E1 and E2. Size: 0.1.
- Define a "danger" sample: warning 1 or more, or the Relay within 30 m.
- Define a "fair catch": warned, and the Relay on screen at least N s before the catch.
- Keep the cross-line view of the warnings: lamps, sound and arrows.

**叙事设计 (narrative).** The consent card and the questions in the game's voice, in 9 languages through the localization table. Size: 0.5.

**平面视觉 · 信息设计 (graphic_info).** The cards' type and layout on every format (RULES rule 9). Size: 0.5.

**声音设计 (sound), phase 2.** `sound` rows from the sound director, with the distance. Size: 0.5.
- Each cue sound that reaches the player above a set level: the station TV's far band, the Relay's steps, doors, glass.
- This answers 30_playtest_plan Q5 and frights with nothing on screen (P1 19:20).

**Lighting, phase 2 and optional.** A rendered light probe (the mean brightness the camera sees, at 1 Hz), to test B2 beyond lamp counts. Size: 0.5.

**App Store · 构建 (store).** Size: 0.25.
- **Mac TestFlight build clone only:** set `playtest=1`, `build_number=` and `sha=` in `Assets/Scripts/RunLog/Resources/FrontRoomsRunLogConfig.txt`. Never in main, and never in a build that goes to App Review. iOS needs nothing.
- **What to Test:** say that the build asks to send runs, that each run is then sent by itself, and that the privacy notice is at the Worker's `/privacy`.
- **The in-app privacy link:** check it is there (5.1.1(i)).
- **No App Privacy change** while the upload stays in TestFlight builds.

**周志 · 课程交付 (course).** Answers H1.
- Read `run.json` for the diaries: device, build, where players stopped, and their answers.
- The department playtest uses the same cards.

**关卡设计调研 (map_research).** Answers A2 and A3. Size: 0.5.
- The bots write the v2 trace and `run.json`.
- Run the lost watch over bot runs:
  - shortest-path bots must never reach stage 1 (false alarms);
  - wandering bots should (misses).
- Compare bot and player efficiency.

**QA/Playtest review (playtest).** Answers K1, A2 and A3.
- Line video up with logs using `start_local` and `rt`.
- Code lost, scared and confused moments as `run_id, rt, label`.

**总控 (coordinator).** Nothing to route: this line routed the asks itself on 12-09, and RULES rule 3 carries T1's owner on Red's words.

**No ask now:**
- 游戏视觉, 平面视觉, 印刷与演示 and 广告.
- 动画和动态图形, 浴室房间调研, 夸张结构, 光影水反, 技术美术调研, 3D建模, 灯具适配 and 仓库.
- WebGL: the log is off in WebGL players. Later it needs its own path.

## 8. Phases and cost

| Phase | What | Lines | Players see |
|---|---|---|---|
| **1 (Red, D4: "两部分现在都做")** | T1 (landed 12-09); M1, M3-M7; I-3, I-4, I-6; S2-S4; the strings and the layout; What to Test and the Mac `playtest=1` in the TestFlight clone; Red's Worker setup | this line, 关卡设计, 交互设计, 设置菜单, 叙事, 信息设计, 构建, Red | the consent card, the first questions, the post-run card |
| 2 | T2 reports; `sound` rows; the light probe; "tap where you felt lost"; the App Store Connect feedback pull | this line, 声音, Lighting, 交互设计 | the map tap |

**Course dates** (from DIARY12; Canvas was not checked this round):
- The Alpha playtest is on 12-10.
- The final window closes on 12-17.
- Features froze on 12-07.

Red chose to do both parts now (D4). The cards are the only part players see.

## 9. Red's decisions (12-09, this line's chat)

Red answered by quoting options (a plain user turn, about 10:30 PST):
> * 自动上传：玩家只点一次同意，之后不会再感觉到它。约 2–3 天，还需要你的 Cloudflare 账号和一个隐私政策页面。
> * 每秒 2 次（推荐），玩家感觉不到。
> * 两部分现在都做：玩家马上能看到问卷，但会占用修试玩问题的时间。
> * 需要你填三样：署名、数据保存到哪天、联系邮箱。
> * 我的推荐：构建里的开发者名，保存到本学期结束，用 TestFlight 里的反馈邮箱，只放在 TestFlight 版本里。
> * 新建一个独立模块，归本线（推荐）：各线只调用它，不用改彼此的文件。

| # | Decision | Red's pick |
|---|---|---|
| D1 | How the data comes back | an automatic upload to our own Worker after one consent (not the recommended SEND) |
| D2 | What to ask after a run | not picked: the line goes on with the recommendation (3 + 1 after every run, skippable) until Red says otherwise |
| D3 | How fine | 2 Hz |
| D4 | When | both parts now |
| D5 | The consent card | the build's developer name, until the end of the term, the TestFlight feedback address; TestFlight only |
| D6 | The core's owner | this line, a new module (RULES rule 3 updated 12-09 10:31) |
