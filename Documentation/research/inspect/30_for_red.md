# EXAMINE: close-ups that pause the game (for Red)

## RG4 · 读完疏散图的提示：三个选项，等你选（2026-11-22，游戏视觉）

**状态：只有选项，什么都没有合进 main。** 三个选项都已经在游戏里真实渲染过（克隆里跑 Unity，电脑和手机两种画面，0 失败）。

**怎么看、怎么回复。** 先看总图 `sheets/inspect_read_cue_options.jpg`：第一块是电脑 1080p 的平面图特写，每行一个选项，每列一个时间点（0、2.5、5.0、5.3、6.0 秒）；往下是全屏查看、手机三种视图、每个视图的整帧、减少动态、第二次打开和开销。再看四段无声短片 `video/readcue_{today,A,B,C}_desktop.mp4`（每段约 7 秒：走进特写，读 5 秒，提示长出来）。回复一个字母就行：A、B 或 C；也可以直接回“全部按推荐”，那就是 B。

**背景。** 你在总控的对话里定了 D1：“特写累计 5 秒”。一楼前台的疏散图，特写打开累计 5 秒才算读过；读过之后，柜台上的门钥匙才能拿（之前它的提示是 READ THE EVACUATION PLAN）。计时是地图那边做的，16:00 已经在 main 里。我们只做“读够了”的那一下提示。要求：不能有倒计时，不能有提示音，只能从特写里已有的东西长出来。

**三个选项（玩家看到什么）。** 5 秒之前三个都和今天一模一样，画面什么都不变。到第 5 秒那一帧（也就是钥匙解锁的同一帧；渲染里 27 次读图全部在第 300 帧、5.000 秒触发），提示开始，0.6 秒长完，之后一直留着。

| | A · DONE | B · 钥匙那一行（推荐） | C · 指示灯 |
|---|---|---|---|
| 玩家看到 | 屏幕下方的 `E · BACK` 变成 `E · DONE`：BACK 往上淡出，DONE 升上来。手机上是右下角的 BACK 圆键改成 DONE | 疏散图底部红色警示栏里，第 4 条第二行 `KEY AT SECURITY DESK.` 下面，一条和栏里原有白线同样油墨的细线，从 K 画到句号 | `E · BACK` 中间的小圆点，长大成一颗黄色（品牌色 #F4DF3B）的灯。手机上是 BACK 圆键的外圈变黄、变粗一点 |
| 感觉 | 最直白：“这里看完了” | 像图自己确认了一下，同时指向下一步：钥匙在保安台 | 像复印机的 READY 灯亮了，但意思最模糊 |
| 全屏查看时 | 看不到（全屏只看内容，HUD 隐藏），退出全屏后才变 | **看得到**，因为它就在图上 | 看不到，退出后才亮 |
| 三端 | 电脑、手柄、手机都有，手机靠圆键 | 三端完全一样（在图上） | 都有，手机靠圆键外圈 |
| 减少动态 | 0.15 秒淡入淡出 | 不画，直接出现 | 0.15 秒淡入 |
| 第二次打开 | 直接是 DONE | 线一直在图上 | 灯直接亮着 |
| 开销（实测） | 每帧约 0.002 毫秒，0 字节分配 | 每帧约 0.001 毫秒，长出来那 0.6 秒约 0.01 毫秒，0 字节分配 | 每帧约 0.003 毫秒，0 字节分配 |
| 代价 | 多一个词 DONE，要九种语言；要动关卡设计的提示行和交互设计的圆键 | 只动我们自己的代码；一个小四边形，用疏散图自己的材质；不加字 | 要动别人两处文件；不加字 |

**推荐 B，和它诚实的缺点。** 推荐 B，因为它是唯一在全屏查看里也看得到的；它就在玩家正在读的那几行旁边；三端完全一致；不加新字，不用翻译；只改我们自己的文件。缺点要说清楚：
- 线很细：电脑 1080p 平面图里渲染出来约 2 像素（0.5 毫米），全屏和手机上 2 到 3 像素。画出来那 0.6 秒的动作容易被注意到，但如果玩家正盯着右边的图例，可能会错过。
- 电脑全屏查看里，游戏自己的提示行（`SCROLL · CLOSER`，一次启动里前两次特写的 3.6 到 7.2 秒）正好压在第 4 条第二行上，会挡住这条线的中间一段，直到提示淡出。这是今天就有的问题，已经修好并合入 main（见下面“顺带发现”），这一条缺点现在没有了。
- 冻结的世界里，玻璃后面的纸上自己多出一条线，有人会觉得诡异（叙事可能喜欢，也可能不喜欢）。
- 它在强调一行字，教程设计 §0 说“方向不靠文字”，需要教程设计确认这算不算。
- 线的粗细（0.5 毫米，还是警示栏原有的 0.35 毫米）属于平面视觉，你在管这条线。

**选了之后谁还要看。** 选 B：平面视觉（你）定线宽；以后重画疏散图（拱门改成门）时，生成器要把第 4 条的位置导出来，线才不会错位。选 A 或 C：交互设计要同意“这一张图的退出提示整段都在”（平时只在前两次特写出现 3.6 秒）和圆键 0.6 秒的变化；关卡设计要在提示行里画出它；A 还要叙事定 DONE 这个词和九种语言。

**顺带发现（今天就有，不是这次的提示）。** 全屏查看里，游戏还是把特写的提示行（`E · BACK`、`SCROLL · CLOSER`）画在图上：电脑上正压在第 4 条第二行，手机上压在警示栏顶部。这和你 10-30 定的不一致（交互设计 对话：“然后如果再点一次，用户可以直接看到full bleed的只有显示内容的版本，而不是带有四周环境。”，以及全屏里不显示 BACK 的 “Keep it hidden”）。**已经修好，并在 23:22 单独合入 main，不需要你回复**，因为它只是落实你 10-30 的决定：全屏查看和四周暗边在的时候，提示行完全不显示，电脑、手柄、手机都一样；提示的计时这时也停住，退回特写后从停下的地方接着走，用它自己原有的淡入出现，所以每次启动前两次的提示不会因为全屏被白白用掉。只改了我们自己的一个文件，mac 和 iOS 编译检查 0 错误。总图和短片是在修之前渲染的，所以图上还看得到这行字；修好之后，B 的那条缺点（电脑全屏里提示行压住线的中间）也就没有了。

**这次做了什么、没做什么。** 三个选项都写进了游戏代码（默认关闭：不选就什么都不显示），在 main 和克隆两边都过了 mac / iOS 编译检查。渲染跑了两次：第一次是试跑，发现的三个问题都在渲染脚本里（开始的门要用身体推开、减少动态之后按 E 落在冷却里、手机画质要按路径加载），修好后第二次全部通过。四段短片都过了闪烁检查（0 次闪烁）。推荐的 B 已经单独准备好，过了编译检查和合并演练（在上面那个修复之后重新检查过），你选定后改一行就能合。三个提示选项本身都还没有合进 main。

**还卡着什么。** 只等你选。

---

**DECIDED 2026-10-21 (Red, "全部按推荐" in the 游戏视觉 chat): D1–D12 keep their defaults (C18).** D1 was already settled 10-14 (paused + ThreatPerceivable). `inspect.sh` still waits for the map's step 1.

Visual chat (游戏视觉), 2026-10-14. Your ask (10-07): every asset worth a look, starting with the evacuation plan, can be walked up to and seen in a close-up, and the game pauses while you look.

Built and tested in a clone of main 0a9ee7f. Nothing in your project's `Assets/` was written. Details: `20_prototype.md` (tests), `10_design.md` (design), `contracts/` (other chats).

## 1. What it looks like

Walk to 1.6 m of the plan: `E · READ PLAN` shows. Press E: the world freezes on that frame, and the camera moves to the plan in 0.43 s. It frames the plan the way your render did (the plan on the left 62 %, the real wallpaper on the right). E, S or Esc gives control back at once; the view swings home in 0.13 s and the body in 0.40 s.

| Frame | Shows | Figma |
|---|---|---|
| `images/h_01_closeup_placard_1080p.jpg` | the plan close-up in game, 1080p | VL246 |
| `images/h_02_closeup_legend_4k_crop.jpg` | the legend at 4K, native pixels | VL246 |
| `images/h_03_closeup_key_turned_1080p.jpg` | the key on its tag (direction B), turned by mouse | VL246 |
| `images/h_05_transition_sheet.jpg` | walk up, in, hold 10 s, out (10 frames) | VL247 |
| `images/f_01_lamp_states_P2_vs_red.jpg` | your frame vs lit / own lamp off / dead area | VL249 |
| `images/f_02_zoom_legend_framed.jpg` | the zoom step (off in v1, see D3) | VL250 |
| `images/f_04_key_fill_v1_vs_fix.jpg` | key close-up: 29 % → 46 % of the frame | VL252 |
| `images/h_06_pause_summary_chart.jpg` | the pause test in one chart | VL248 |

All slides are in Figma, FRONTROOMS · VISUAL VERIFICATION LOG, VL246–254.

Numbers at 1080p: plan title 37 px; the 4.2–4.4 mm lines 10.5–11 px; the 2.4–3.6 mm lines 6–9 px (they need the zoom). In a dark cell the close-up lifts exposure up to +2.25 EV: the paper reads sRGB 115–124 instead of about 70, and the glow legend shows (1.54–1.61:1). Lit, the legend stays faint (1.14:1), as the placard spec intends.

## 2. How the pause works

- From the E press until the camera starts home, the game is in a new phase, `Inspect`, with `Time.timeScale = 0`. The Relay, lamps, doors, stamina, timers and the director all stop.
- The mix freezes with it: steps, doors, stingers and the heartbeat pause; the Relay's hum stays 6 dB down; the room tone stays 10 dB down.
- **Tested:** a 10 s close-up and a 0.25 s close-up leave the game in exactly the same state 40 s later (same player and Relay positions, 1,557 lamps, 115 doors). During a Relay warning: the Relay moved 0.0 mm in 5 s, then carried on the moment you left.
- Focus loss in a close-up opens the pause card; resume goes back to the close-up. R does nothing in a close-up.

**Chase rule (D1):** no prompt while the Relay chases you, breaks a door, or is in your view. Only cues you can perceive count. The silent "it sees you" flag is never used, so the prompt can't be used as a Relay detector. A stage 1–2 warning still allows a close-up, and it freezes with the world.

## 3. Which assets get it

| When | Asset | Note |
|---|---|---|
| **Now (v1)** | Evacuation plan `Kit_EvacPlacard` | The only one that ships (`ship: true`) |
| With D1.5 | The first key of a run, on its tag (direction B) | All 9 key-tag kits carry the data now (`ship: false`); the hand-off waits for D1.5's key rig |
| Test bed only | door sign, key on its tag, clock, vending machine, copier, desk phone | Editor and dev builds (`DevTargets`) |
| Read in place, no close-up | door sign, door number plate, EXIT sign, scratch-throughs | Large enough to read by stepping up |
| Later | office CRTs as a "panel" target with the 1990 office UI (系统设计's computer-screen track), TVs in piles, key boards and cabinets, memo pages, sanctuary placard copies | The `panel` kind exists in code; the cursor layer is not built |

## 4. Merge (in order)

| Step | Who | Command or file | State |
|---|---|---|---|
| 0 | visual chat | `bash /Users/redwang/FrontRoomsVisualWork/apply/inspect_data.sh`, then `--apply` | **READY**: dry run OK today. 17 text files (Blender kit modules and 11 sidecars with the close-up data). No behaviour change |
| 1 | map chat | `contracts/map_inspect_1_rig.diff` | dry run OK on main |
| 2 | visual chat | `bash /Users/redwang/FrontRoomsVisualWork/apply/inspect.sh`, then `--apply` | **WAITING** for step 1 (prints `WAITING`, exit 3, writes nothing) |
| 3 | map chat | `contracts/map_inspect_3_game.diff` | dry run OK on main |
| 4 | sound chat | `contracts/sound_inspect.diff` | dry run OK on main |
| later | touch session, 平面视觉 | `contracts/touch_inspect.md`, `contracts/graphic_inspect.md` | requests, not started |

Read-me files for each chat: `contracts/map_inspect.md`, `sound_inspect.md`, `touch_inspect.md`, `graphic_inspect.md`.

## 5. Your decisions

Each has a recommended default. If you say nothing, the default stands.

| # | Question | Default (recommended) | Other option |
|---|---|---|---|
| D1 | Close-ups near the Relay | No prompt during a chase, a door break, or with the Relay in view; warnings allowed and frozen | Always allowed and paused; or a setting that keeps time running |
| D2 | When does control come back? | When the camera starts home (at once) | When it is home (0.40 s with no control) |
| D3 | Zoom before the touch zoom input (T3) exists | No zoom in v1; the smallest lines stay 6–9 px at 1080p | W / stick forward = closer, until T3 |
| D4 | Exposure lift in a dark cell | Up to +2.25 EV (0 when lit) | Less (the design's first guess was 1.0 EV; a dark plan then reads darker) |
| D5 | The plan's spot P2 sits under a dead lamp at this seed | Keep it: a dark mount fits the place, and the close-up now reads | Ask the map side to keep that lamp alive |
| D6 | Angle on prints seen from the side | Keep up to 25° of the side view | Square up to 10–12° (a faster swing in) |
| D7 | Door sign and number plate | Read in place, no close-up | A sign close-up after one rattle, reach 1.2 m |
| D8 | Keys | First key of a run only, the key on its tag | Every key (slower pickups) |
| D9 | Should the Esc pause also stop time? | Yes (today a door still swings under Esc and makes noise) | Keep today's Esc |
| D10 | Other props (clock, vending, copier, phone, key boards) | None in v1; test bed only | Pick any |
| D11 | Who fixes the CRT screens (they must pause and ignore E in a close-up) | The visual chat, in its next CRT package (its COV-4 fix to that file is already in main) | The map chat |
| D12 | Fetch research clips (`media_candidates.md` §D) | Yes for rows 1–2 (Silent Hill 2 wall photo, Gone Home note lift; official Steam media) | Also row 3 (RE Village; needs your YouTube sign-in) |

## 6. Still open

- Phone capture and the touch requests T1–T7 are not done. On a phone today (after step 3) you tap the plan to open it and use the stick pull-back, the pause button or Android Back to leave.
- The first-key hand-off (C21) needs D1.5's key rig first.
- CRT screens (D11) must be fixed before any build where a CRT can be in a close-up.
- Blank faces: the door sign's text and the tag digits (`Prop_SignEngraved`, `Prop_KeyTagNo`) do not exist yet.
- 平面视觉 still owns the prompt words, the hint style, and the transcript panel (G1–G13). The door-sign prompt is 2.2:1 on a light sign, below 3:1 (G6).
- Clones that can be removed (about 31.6 GB): `proj_inspect_fix`, `proj_inspect_fix_base`, `proj_inspect_play`, `proj_inspect_v1`, `proj_inspect_v1_play`, `proj_inspect_v1_warn`, `proj_inspect_v1_base2`, `proj_inspect_v1_now`. Kept: `proj_inspect`, `proj_inspect_base`. Nothing was deleted.
