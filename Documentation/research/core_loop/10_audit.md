# FrontRooms 核心循环审计（2026-12-03）

**读法**
- 依据的优先顺序：代码 > 关卡资产 > `Documentation/system_design/systems.json`（2026-11-04b）> 旧文档。
- 代码最后一次改动是 db9d89d0（2026-11-15）；12-03 的 b73c7816 只改了 `.gitignore`。
- 缩写：
  - `Policy :N` 指 `Assets/Scripts/FrontRoomsMap/FrontRoomsRelayDirectorPolicy.cs` 第 N 行；
  - `Game :N` 指 `Assets/Scripts/FrontRooms3DGame.cs`；
  - `40:N` 指 `Documentation/research/narrative/40_floors_exit_tutorial_strings.md`；
  - `RELAY` 指 `Documentation/RELAY_PURSUIT_REDESIGN.md`。
- dev log 页按 Figma Slides「FrontRooms」里的页标题或页码（如 P2 04/06）指代；diary 按设计文件里的 Developer Diary 编号指代。
- 平台：Standalone、WebGL 和 iPhone 编进了 `FRONTROOMS_RELAY_V2`；Android 只有 DOTWEEN，跑的是 v1（`ProjectSettings/ProjectSettings.asset:836-853`）。
- 方法：7 个读者 → 5 个视角（core loop、线性、紧张节奏、onboarding、范围）→ 每个视角一个对抗核查 → 一个完整性评审。43 条结论里 13 条确认、30 条部分成立、0 条被驳回。本报告里承重的代码结论，又逐条在代码里人工复查过。来源见 `SOURCES.md`。

## 0. 结论

1. **循环能跑通，但只有任务，没有代价。** 时间、路线、声音、深度都不花钱，玩家剩下能做的就是走。
2. **"太线性"是经济问题，不是地图问题。** 每条路都免费，而且保证走得通。原本设计好的有价选择（alarm door、sash、foil、Run! 房）全部 BUILT_OFF。
3. **"走路模拟器"是节奏问题。**
   - 每层先给 60 s RELAX，走路不加 Attention。
   - Relay 每次离开后再 RELAX 100 s，之后干旱期要计满 240 s 才来一次（T1）。
   - 一层 bot 实测，Relay 有 85-95 % 的时间不在地图上。
   - 设计目标 G8 本身也只要求"10 分钟 ≥ 1 次 stage-1"。
4. **测试者把噪声当谜题，但被叫来时没有反馈。** Relay 被叫来时，玩家得不到任何信号，所以学不会。
5. **往下走没有意义。** 一局只会以被抓结束，也没有最深纪录。
6. **两周内不加新系统，只做四件事。**
   - 改一张节奏表；
   - 把已建好的 alarm door 打开，作为 B1 规则；
   - 补上 C07 的 CALLED tick；
   - 把深度做成分数。

   引导冻结，onboarding 不再扩。
7. **先停展示线。**
   - db9d89d0（11-15）之后 18 天没有 C# 改动。
   - 11-11 以来，展示类文档 +5,669 行，玩法文档只 +573 行。
   - B2 保留楼层、砍掉新内容。
   - 12-13 23:59 功能冻结。

**一句话的诊断：** 一测里迷路是唯一的紧张来源（8/9 迷路）。10-22 的修复（亮着的 EXIT、station 的钥匙、墙纸箭头、来了又走的 Relay）修好了迷路，却没有补上新的张力来源。

## 1. Core loop 缺什么

**现在的循环：**
1. 进层；
2. 跟着 TV 声和地板色带找到 station；
3. 拿唯一一把楼梯钥匙；
4. 走到唯一上锁的 EXIT；
5. 进安全的楼梯间；
6. 下一层规则不变，只换 seed。

Relay 大多数时间不在场，被抓才结束。

**目标循环：**
1. 每一秒都有代价：Relay 在听，会逼近；
2. 读懂警告和本层规则；
3. 选一条付得起的路：安静绕路，或吵闹的近路；
4. 拿钥匙就是报警，要赶在 Relay 之前到楼梯；
5. 深度就是分数；负责人签字的话，B2 底部是终点。

「WHAT GENRE IS THIS?」页（隐藏页）的 "when to leave" 留到课程之后。

**对照「ONE LOOP, EVERY ROOM」页的循环 "Enter → Read (~1.5 s) → Take or run → Leave"：**
- **Read：** A43 让阅读特写暂停世界（`Game :4615-4619`），原本 1.5 s 的代价没了。
- **Take or run：** 每层只有一把必须拿的钥匙，没有可选的东西。一直走就安全，用不着跑。
- **Leave：** 没有留下来的理由，所以"什么时候走"不构成决定。

下面按优先级列出缺口。

### 缺口 1｜时间没有代价（P0，"走路模拟器"的主因）

- **缺什么：** 「ONE LOOP」页写 "The hunter is the clock"，「LOOKING COSTS TIME.」页写 "TIME LETS THE HUNTER CLOSE IN"。但在游戏里，时间不花钱。
- **证据：**
  - **每层开始的 RELAX：** 每层先给 60 s（`Policy :117`、`:319-329`）。`Policy :331-366` 引用了 10-29 的裁定：每层的到达门都算起始门。RELAX 期间连续冲刺 58.8 s，Attention 仍是 +0.00（`Verification/relay-baseline/v2smoke-20261030/SUMMARY.md`）。
  - **Relay 离开后的 RELAX：** T1 再给 100 s，T5 为 60 s（`Policy :703`；`FrontRoomsLevelProfile.cs:381`）。RELAX 结束后进入 BuildUp，干旱期计满才派一次安静巡查，T1 为 240 s，T5 为 140 s（`Policy :442-463`；`FrontRoomsLevelProfile.cs:382`）。所以只走路的玩家在 T1 大约每 340 s（约 5.7 分钟）才会再见到它一次。
  - **走路不加 Attention：** `Policy :804-816` 的增益表里没有走路，默认是 0；冲刺 +3，摔门 +12。Attention 起点 20，T1 每秒衰减 3，阈值 60（`Policy :107-121`），所以一直走路的玩家永远触发不了 Attention 调用。
  - **一层的派出闸门：** 一层在走满 150 格或 180 s 之前不派 Relay（A40；`FrontRoomsMapHunter.cs:444-456`），而跟着箭头走的 bot 16.6 s 就到了 EXIT（`onboard-20261030/SUMMARY.md`）。
  - **bot 实测：** v4b Finding 1："A plain walker meets almost nothing"。10 分钟里 T1 只有 2 次调用、T5 只有 3 次，Relay 85-95 % 的时间不在图上（`v4b-20261030/SUMMARY.md:34`，一层数据）。v2smoke 的原话是 "one visit, then 4+ minutes of nothing"。
  - **设计目标本身偏低：** G8 只要求安静的 bot 在 T1 每 10 分钟遇到 ≥ 1 次 stage-1（`RELAY:243`）。按 P1「GOALS」页一局 8-12 分钟算，整局大约只有 1 次。
  - **追不上：** Arrive 要求 W ≥ 42 m，追击速度 2.6 m/s（`FrontRoomsHunter.cs:26`），玩家步行 3.2 m/s（`Game :409`）。RELAY :18 的原话是 "from 42 m the gap never closes for a player who walks away"。
  - **玩家的话：** 玩家 9 说 "too empty: no idea when it will come"（diary #3）。
  - **数据空白：** B 层没有任何 v2 数据。bot 停在 B1 的 EXIT 前，`b1/` 下 5 局都是 `"v2": "off"`。
- **为什么会变成走路模拟器：**
  - B 层的 station 离到达门 10-20 格，EXIT 离起始门 14-22 格（`FrontRoomsFloorStation.cs:239`；`FrontRoomsExitPlanner.cs:137`；每格 3 m）。
  - 估算下来，直奔目标的玩家走 25-45 格、1 分钟左右就能过完一层。这段时间大半落在 RELAX 里，威胁根本来不及出现。
- **修法：改一张表。**
  - **一层和 B1：** 保持 60 s RELAX（A40）。直奔目标的玩家在 B1 拿钥匙时，触发的就是全局那次温和的 FirstSend：8-10 格、W ≤ 30 m、立刻进入 stage 1。
  - **从 B2 起：**
    - 每层开始的 RELAX 改为 20 s；
    - 干旱期改为 {120, 105, 90, 80, 70} s；
    - 按深度设最低 tier：B1 ≥ T2，B2 ≥ T3（T3 起有 15 s patrol，见 RELAY §11）。
  - **保持不动：** 走路 0、42 m、各项速度、G3、C37 的 1.7 s、0.7 m 抓取距离。
  - **验收：**
    - 在 ≥ 80 % 的 B2 楼层里，bot 在 60 s 内遇到首次 W1；
    - B 层 Relay 不在图上的时间占 40-60 %；
    - evader 每 3 层被抓不超过 1 次。
  - **备选：** 只在 bot 基线低于 50 % 时启用。从 B2 起，钥匙调用也用 FirstSend 的落点（W ≤ 30 m，不挡箭头指的路）。这会改掉 RELAY §12 的固定项"Arrive W ≥ 42 m"，需要负责人拍板。
- **工作量：** 改表 0.5 d。在此之前，先把 bot 延伸过 B1 的 EXIT，开 v2，跑 6 个 seed × follower / quiet / evader06，需要 1 d。
- **需要负责人拍板：** 修订 A01（B1 以下）、10-29 的"每层 60 s"裁定和 C04(a)；按 C44 的要求重跑 P0 追逐行。

### 缺口 2｜没有带代价的选择（P0，"太线性"的主因）

- **缺什么：** diary #2 设想的经济是 "A door costs a key, a window costs noise, sprint costs breath"。现在这些代价要么是免费的，要么被关掉了。
- **证据：**
  - **锁和钥匙全关：**
    - `doorsNeedKeys: 0`（`Assets/Levels/FrontRoomsLevel0.asset:50`）；
    - `noInteriorLocks = true`（`FrontRoomsMapWorld.cs:1430-1434`："nor have the floors below for now"）；
    - 一层以下不建区域钥匙（`Game :1956-1958`）。
  - **门不算代价：** Open、Arch 和开着的门成本为 0，半开的门 +4 m，关着的门 +9 m（`FrontRoomsWayfinding.cs:14-15`）。门只是寻路权重。
  - **station 和 EXIT 都有保证：** B 层 station "reached on foot with no glass and no key"（`FrontRoomsFloorStation.cs:239-240`）；EXIT "never needs glass"（`FrontRoomsExitPlanner.cs:137-139`）。
  - **窗户这条路也没了：**
    - C33 给每个 Tall 区都开了无门拱口（100 个 seed 中 692/692），窗户选择因此"weighs less"；
    - `sashPry: 0`（`FrontRoomsLevel0.asset:115`），撬窗这个选项不存在；
    - 打碎玻璃是 LIVE（60 m，`FrontRoomsHunter.cs:64`），但从来不需要，箭头也从不指向玻璃。
  - **有价触发器整套没开：** asset 里没有 alarmDoor、foil、runRooms（BUILT_OFF；`FrontRoomsLevelProfile.cs:50-51, 109, 111`）。RELAY §12 设计了"每升一级 tier 多一种触发器，密度从每 3 区 1 个升到每 1.5 区 1 个"，一个都没打开。
  - **玩家的话：** 玩家 7 说 "Free to walk, unsure why"（diary #3）。
  - **需要纠正一点：** P2「THE RAZOR」页（03/06）用"每层一个目标"取代了"三个出口"，这是有意的修订。线性来自经济，不来自拓扑。
- **为什么会线性：** 路线全都免费，引导又告诉你该走哪条，加在一起就是一条走廊。
- **修法：B1 规则用 alarm push-bar door。** C16 是负责人选定的第一种触发器，V7b 已建，A53 已确认 9 条读法。
  - **tell 和 lore：** 门上贴 "ALARM WILL SOUND"；lore 是现实中消防门的报警。
  - **摆放保证：**
    - station → EXIT 之间至少有一条经过 armed door 的路线，比安静路线短 4-8 格（12-24 m）；
    - 再放一扇在去 station 的路上看得见、但不挡路的位置，让玩家在 RELAX 里先看到它。
  - **效果：** 推门会触发 device 调用（45 m，`FrontRoomsHunter.cs:66`），并绕过 RELAX（`Policy :540-561`）。
  - **为什么选它：**
    - 近路能省 4-8 s，代价是一次绕过 RELAX 的调用；安静路线更长，但不会把 Relay 叫来。
    - 这是 diary #2 里 "a window costs noise" 的门版本。
    - 也符合 P2 04/06 风险栏的 "it is taught in the room, before any chase"。
  - **代价：**
    - 要写新的摆放逻辑；
    - validator 要跑 100 个 seed；
    - 要补 A53 的 combined-test 行；
    - alarm door 开着时 lost help D 会被拒绝（`FrontRooms3DGame.LostHelp.cs:127, 137`），只剩 C（360 m）。
- **工作量：** 2-2.5 d。
- **课程之后：** 再合并成一份 spec，包括 B 层强开 EXIT、备用钥匙、Tall 大厅加 sash。

### 缺口 3｜没有赌注，也没有终点（a 为 P0，b 为 P1）

- **证据：**
  - C22 明写 "a run still ends only when caught"。Phase 只有 `{Title, Playing, Paused, Caught, Inspect}`（`Game :35`）。
  - CAUGHT 卡只显示层、秒、区、钥匙、破门数（`Game :4677-4685`），没有死因，也没有最好纪录。
  - PlayerPrefs 只存设置和教学标记（`Game :620`、`:5093-5094` 等），不存任何战绩。
  - 下一层沿用同一个 profile（`Game :1940`、`:1955`），tier 只看格数（RELAY §12）。
  - dev log 和叙事早有说法，游戏里都没落地：
    - P1「GOALS」页写 "Two good endings: a fast escape and a rich escape"；
    - P2 06/06 还在问"做几层""更深是奖励还是威胁"；
    - 叙事 40:60 说 B 层编号 "reads as a score"，但游戏里没有任何地方显示这个分数。
  - diary #2 记录了 10-02 的转向："no ending; it keeps getting harder"。
- **为什么是问题：** 每局都以失败收场，又没有可以比较的数字，往下走一层只是又一段走廊。
- **修法：**
  - **(a) 不改规则，0.5 d：**
    - 按深度设最低 tier（同缺口 1）；
    - CAUGHT 卡加上 "DEEPEST / BEST"，用一个新的 PlayerPrefs 键；
    - UI 表字串出 10 种语言的 AI 初稿。
  - **(b) 需要负责人和叙事签字，1.5-2 d：**
    - 一局三层，B2 的远门真的通到街上，兑现 40:29 的 "as if it opened onto the street"。
    - ESCAPED 卡复用 CAUGHT 卡的版式；Phase 末尾追加 `Escaped`（append only）；在 B2 楼梯门封上时触发。
    - 可以加一个 KEEP DESCENDING 选项，但不要绑 D 键，D 是右移。
    - 不加呼叫盒（40:163 "help never comes"）。
    - (b) 会推翻 C22 和 40 §1（40:44-48）。不签就只做 (a)。
- **验收：** 首局时长中位数 5-9 分钟；≥ 4/6 的玩家在 15 分钟内到达 B2 底部。

### 缺口 4｜噪声谜题没有反馈（P1）

- **证据：**
  - `director.Called` 和 `QueuedCallOut` 只往事件 CSV 里写一行（`FrontRooms3DGame.RelayV2.cs:70`、`:91`；`Game :5087`），没有对应的 Called / Restore 的 FMOD 事件。
  - C07 在 10-21 批准了 "device sounds, panel tick, hum returning"，但只建了 device 声，W4 仍是 DESIGN。
  - 玩家 2 和 6 主动把噪声当谜题、把玻璃当提示（diary #3）。
- **为什么是问题：** 玩家不知道是什么把它叫来的，小心行动和乱来的体验没有区别，噪声玩法就退化成了走路。
- **修法：做 C07 的 CALLED tick。**
  - **声音：** 玩家所在房间的天花板传来一声干的继电器 tick，比 W1 低约 6 dB；本局前 3 次调用再附一段 0.4 s 的蜂鸣。
  - **触发：** 只在 Attention 调用和排队的 device 调用发出时响。拿钥匙仍按 A14 处理：TV 熄灭，不加 tick。
  - **RESTORE：** HumBed 在 1.5 s 内回升 3 dB。
  - **素材：** 用独立的占位音，不要借用 FixtureEvent Tick（那是灯自己的声音）。字幕写 "[alarm panel clicks]"。
- **工作量：** 1 d。
- **验收：** ≥ 4/6 的玩家能说出是什么把它叫来的。

### 缺口 5｜楼层之间没有变化（P1）

- **证据：**
  - 下一层是同一个 profile 换新 seed（`Game :1940-1955`）。
  - P2 03/06 写 "Every floor down keeps the rules you learned and breaks one"。
  - P2 04/06 把 B1 灰盒和规则排在 W10（11-19），没有落地，仓库里没有任何 B1 规则。
  - P2 05/06 第 3 句要求玩家能说出规则变了。
- **修法：12-04 前定下 B1 规则。** 用五条检验：
  - ① 直奔目标的玩家在任何追逐之前就能遇到；
  - ② 有 tell，也有 lore；
  - ③ 不违背印好的规则 1（WALK, DO NOT RUN）和规则 3（IF THE LIGHTS DIM, LEAVE THE AREA）；
  - ④ lost help D 仍然可用；
  - ⑤ 已经建好。

  没有哪个候选五条全过：
  - **alarm door：** 现在过 ②③⑤；① 要靠缺口 2 的摆放保证（新代码）；④ 过不了。即便如此，它仍是代价最低的候选，所以推荐它。
  - **"走路会被听到"：** 不过 ②③。
  - **Tall 大厅加 sash：** 不过 ⑤，要 3 天以上。
  - **色带当规则：** 已经 LIVE，但和规则 3 冲突。

  B2 是考试层：沿用 B1 的规则，最低 T3，用短 RELAX 表，不加新内容。"砍 B2"指的是砍内容，不砍这一层。
- **补充：** P1 的"阅读花时间"已被 A43 推翻（阅读特写会暂停世界）。两周内保留 A43，时间压力交给缺口 1 的节奏表。

## 2. 为什么"太线性"

1. **结构是有意的。** A13 规定一层一把钥匙、一个 EXIT；P2「THE RAZOR」页用"每层一个目标"取代了"三个出口"。这本身没问题，问题在于层内的岔路没有代价。
2. **B 层的路线结构是固定的两段。** 到达门 → station（10-20 格，而且不在任何通往 EXIT 的最短路上）→ EXIT（离起始门 14-22 格）。station 被故意放在绕路上，但绕不绕不由玩家选。
3. **路线全免费。** 层内没有锁门，也没有区域钥匙，门只是 +4 / +9 m 的寻路权重；station 和 EXIT 都保证不需要玻璃、不需要钥匙。
4. **原来的代价全关了。**
   - sash 为 0；foil、alarmDoor、runRooms 都不在 asset 里。
   - C33 给每个 Tall 区开了拱口，"撬 4 s 还是直接打碎"的窗户选择就没了。
   - L8"玻璃很响"是 LIVE，但 "glass is not on the critical path"（`Documentation/research/tutorial/10_proposal.md:80`）。
5. **剩下的选择也被引导替玩家做了。**
   - 引导手段有：TV 90 m、Strong 档色带（`FrontRoomsLevel0.asset:62-64`）、亮着的 EXIT、箭头、lost help C（360 m）和 D（600 m）。
   - 一层的 bot 9.5 s 到 station，13.1 s 拿到钥匙，16.6 s 到 EXIT。
   - 引导要保留，老师评分看它；但得给它一个玩家可以违背的东西。
6. **结果：** 每层唯一的决定就是跟不跟引导走。修法不是加岔路，而是给已有的岔路标上价格（缺口 2）。

## 3. 为什么像"走路模拟器"

1. **动词闲着。** 图例是 "WASD MOVE · MOUSE LOOK · CTRL SPRINT · SHIFT SLOW · E USE"（`Assets/Scripts/Input/FrontRoomsInput.cs:944-962`）。
   - 桌面上 T1 走路几乎是静音的：340-440 步只被听到 0-3 次（onboard SUMMARY；`10_proposal.md:76`），所以 SLOW 几乎没用。
   - SPRINT 只在被追时有意义，而 Relay 只有 5-15 % 的时间在图上（一层数据）。
   - E 只用来开门、拿钥匙和阅读，阅读时世界还会暂停（A43）。
2. **B 层的一分钟。** 全程只要按 W 和 E：
   1. 看落地平面图；
   2. 跟着 TV 声走 10-20 格；
   3. 拿钥匙，TV 熄灭。从 B2 起，Relay 会出现在 ≥ 42 m 外、玩家身后（Arrive 软规则 d/e，见 RELAY §5）；
   4. 跟着箭头走到 EXIT；
   5. 进楼梯间。
3. **威胁不来。** 见缺口 1。一层不追靠的是 A40；ChaseGrace 在 v2 下已经失效（`FrontRoomsMapHunter.cs:620-626, 747-757`）。
4. **来了也躲得掉。** Relay 在 42 m 外出现，追击 2.6 m/s，玩家步行 3.2 m/s，只要往外走，距离就永远拉不近。只有迷路、走进死路、开门耽搁或回头时才危险，而引导几乎消除了迷路。
5. **没有反馈，也没有赌注。** 见缺口 3、4。
6. **人测证据太旧。**
   - 唯一一轮人测是 10-15 的 9 人（diary #3），跑的是 v1，当时还没有警告、station 和 EXIT。
   - 之后仓库里没有任何人测结果（`Documentation/research/tutorial/20_requests.md:33`："No human playtest round yet"）。
   - 现在这个循环还从没被真人验证过。

## 4. Onboarding：哪些做完、哪些简化、哪些砍掉

按 `Documentation/research/tutorial/10_proposal.md:73-83` 列出的课：

| 课 | 状态 | 说明 |
|---|---|---|
| L1 只有一条路：EXIT 楼梯 | LIVE | 亮着的 EXIT、平面图、A13 |
| L2 楼梯门锁着，钥匙在放电视的房间 | LIVE | A13/A14；钥匙牌已印 "SILENT ALARM: REMOVAL SIGNALS PANEL" |
| L3 看着按 E | LIVE | — |
| L4 走路；跑会被听到 | PARTIAL | 只有印刷规则 1；桌面没有局内教学（触屏有 TaughtSlow/TaughtRun，`FrontRoomsTouchControls.cs:855-872`）；没有调用反馈，学不会 |
| L5 关门能拖住它 | PARTIAL | 有规则 2 和图例；门课 DL1-DL4 在 11-01 定了，但没建 |
| L6 灯一起变暗，说明它近了 | LIVE，实际落在 B1 | A40 把第一次接近推到了 B1 |
| L7 被看见就会被追，被抓就结束 | LIVE，实际落在 B1 | C37 1.7 s |
| L8 按住 E 能打碎玻璃，而且很响 | LIVE，但用不上 | 不在任何路线上 |
| L9 楼一层层往下 | LIVE | 缺深度分数 |
| L10 黑暗中墙纸指路 | DROPPED | CLONE_ONLY |
| L11 楼梯间是安全的 | LIVE | A27 |

- **做完的：**
  - 一层用"边做边学"教目标：A40，station 就在第一间房，EXIT 一眼可见；
  - 楼梯间；
  - G3 警告阶梯；
  - 门图例；
  - lost help C 和 D；
  - B 层落地平面图（BS6）；
  - 钥匙牌文字；
  - BS1-BS8 和 BS10（11-01 已进 main）。
- **简化：**
  - BS9 只作为测试行；
  - 钥匙牌不加 EXAMINE；
  - station 上的纸继续当布景；
  - 平面图的北箭头指反了 180°（`FrontRoomsLandingPlacard.cs:15-40`），按 P1 修，或者直接遮掉。
- **砍掉：**
  - L10；
  - C23 step 2 的箭头牌；
  - G3 地面楼层号；
  - terminals / N5（I3 BUILT_OFF）；
  - station 纸张的特写；
  - 一层的教学性追逐。
- **B1 就是威胁教室。** 直奔目标的玩家第一次见到 Relay，是在 B1 拿钥匙的时候（只有一层会 hold，`FrontRooms3DGame.RelayV2.cs:155-172`）。但 B1 现在没有本层规则，见缺口 5。

**B1 教室的顺序（不加文字，全部用已有系统）：**
1. 落地平面图（BS6）重申目标和 4 条印刷规则。
2. 在 60 s RELAX 内，玩家在去 station 的路上先看见一扇 armed door（"ALARM WILL SOUND"）。本层规则在追逐之前出现。
3. 到 station：TV 和钥匙牌 "SILENT ALARM: REMOVAL SIGNALS PANEL"。
4. 拿钥匙 → TV 熄灭 → 全局 FirstSend：W ≤ 30 m，立刻进入 stage 1，灯一起变暗（L6）。
5. 回 EXIT，两条路可选：安静路线，或者经过 armed door、短 4-8 格的近路。
   - 推门会响起门自己的报警声（C07 已建的 device 声）；
   - 如果是冲刺或摔门把它叫来的，会响 CALLED tick。这是 L4 第一次有反馈。
6. 被看见：C37 的 1.7 s → 追击 → 逃进楼梯间（L7、L11）。

**步态：**
- 埋点记录每种步态各用了多少秒。
- 如果有意用 SHIFT 的玩家 ≤ 2/6，就在桌面上复用手机的 X2 提示一次（`10_proposal.md:440`），不改键位。
- 默认开不开字幕，先测再定。

## 5. 应该保留 / 优化 / 增加 / 不应该做

| 项目 | 类型 | 优先级 | 工作量 | 依据 |
|---|---|---|---|---|
| A40：一层不追，一层边做边学教目标 | 保留 | — | 0 | systems.json A40；onboard SUMMARY |
| W1-W3 + G3 + C37 1.7 s + 0.7 m + A27 | 保留 | — | 0 | v4b 配对测试：有 hold 逃脱 6/15，无 hold 1/14 |
| 走路 0 / 门 licence / 打碎玻璃即 device 调用 | 保留 | — | 0 | 印刷规则 1；`Policy :804-816` |
| 全部目标标记 + C29 | 保留 | — | 0 | systems.json C29 |
| A43 阅读时暂停 | 保留 | — | 0 | systems.json A43 |
| 色带 Strong；色带 A/B 测试跨轮合并 | 保留 | — | 0 | `FrontRoomsLevel0.asset:62-64` |
| 引导冻结 | 保留 | P0 | 0 | 老师要听 "how players respond to your guidance system"（`30_playtest_plan.md`） |
| bot 延伸过 B1 EXIT，跑出 B 层基线（含 BS3） | 优化 | P0 | 1 d | B 层没有 v2 数据 |
| 埋点：步态秒数、首次 W1、调用原因、平台和 build | 优化 | P0 | 0.75 d | 事件 CSV 现有的列不够 |
| 节奏表 + 按深度设最低 tier | 优化 | P0 | 0.5 d | 缺口 1 |
| 北箭头遮掉或修正 | 优化 | P1 | ≤ 0.25 d | `FrontRoomsLandingPlacard.cs:15-40` |
| B1 规则：alarm door + 摆放保证 | 增加 | P0 | 2-2.5 d | C16、A53；缺口 2 |
| CAUGHT 卡加 DEEPEST / BEST | 增加 | P0 | 0.5 d | 40:60；缺口 3 |
| C07 CALLED tick + RESTORE | 增加 | P1 | 1 d | `RelayV2.cs:70, 91` |
| B2 底部的 ESCAPED 结局（需签字） | 增加 | P1 | 1.5-2 d | P1「GOALS」页；40:29 |
| 拿钥匙后把 Relay 派到楼梯门 | 不做 | — | — | A14；40:39-40 |
| 一层的教学性追逐 | 不做 | — | — | A40；ChaseGrace 在 v2 下失效 |
| 走路也加 Attention | 不做 | — | — | 与印刷规则 1 冲突 |
| 呼叫盒 | 不做 | — | — | 40:163 |
| 削弱或挪动引导（TV 信标、色带、平面图） | 不做 | — | — | 老师评分看引导 |
| 安全屋、躲藏 | 不做 | — | — | 40:207 "Dark is never cover"；L3/C17 DESIGN_ONLY |
| Run! 房 / pool | 不做 | — | — | BUILT_OFF；打开后 D 会被拒 |
| L10、C23 step 2、G3 字、terminals/N5、station 纸特写 | 不做 | — | — | `20_requests.md:22-34` |
| 默认开字幕 | 先测 | — | — | P2 04/06 "Teach without text" |
| 展示线：GlassRT、标题、scene 4、pool、广告、门/楼梯/表面研究、Unreal 迁移 | 停 | P0 | — | 18 天 0 行 C# |

**回答 P2 06/06（Developer diary #8）的开放问题：**
- 每层都要 Relay，但 B1 是教室。
- 更深既是分数，也更难（按深度设最低 tier）。
- 内容做到 3 层（LEVEL 0、B1、B2），更深的楼层沿用 B2。
- 两周内不做回到上一层。

## 6. 两周计划

对照 P2 04/06 的排期：
- W10 的 B1 灰盒和规则没做；
- W12 的 Playtest #3 改作基线；
- W13 的"B2 + tune"改成"B2 作考试层，不加内容"；
- W14 不变（含 Mac build）。

| 日期 | 工作 | 闸门 |
|---|---|---|
| 12-03 周四（W12） | 如果 Playtest #3 今天跑了，收 CSV 当基线；发冻结通知；定三件事：B1 规则、结局选 a 还是 b、节奏表涉及的 A01 / 10-29 / C04a 修订；开始埋点 | 三件事列出 |
| 12-04 周五 | 中午前拍板；埋点完成；bot 延伸过 B1 EXIT | — |
| 12-05 周六 | 跑 B 层基线（6 seed × 3 种 bot，v2 开）；上节奏表和深度 tier；按 C44 重跑追逐行 | B2 首次 W1 ≤ 60 s 的比例 |
| 12-06 周日 | CALLED tick + RESTORE；DEEPEST / BEST | — |
| 12-07 周一 | alarm door 摆放保证 + validator 100 seed + combined test | 当晚没过 validator，就退回默认摆放 |
| 12-08 周二 | alarm door 收尾；出 Mac 和 Windows build；dry run 一局，≤ 15 min | build 可玩 |
| 12-09 周三 | Playtest #3b：≥ 6 名新玩家，Mac 加耳机，每人约 30 min | CSV + 问卷 |
| 12-10 周四（W13） | 出结果，定 B2：如果第 3 句 ≤ 2/6，或 B1 被抓 ≥ 3/6，一局就在 B1 底部结束，B2 只留给 bot；已签 (b) 的话开始做结局 | **B2 决定** |
| 12-11 / 12-12 | 只调数字（按第 7 节的失败动作）；如果签了，做结局 | — |
| **12-13 周日 23:59** | **功能冻结** | 之后只修 bug |
| 12-14 周一 | 每个平台完整跑 3 局，0 blocker | — |
| 12-15 周二 | 内容冻结；出最终 build；录 walkthrough（1 局到终点 + 1 局 CAUGHT，≤ 10 min） | — |
| 12-16 周三 | 剪辑；更新 P2 的 6 页；12:00 锁 build | — |
| 12-17 周四（W14） | 提交 | — |

- **工作量：** 12-03 到 12-08 的开发量约 6 d，需要连着周末做。
- **砍的顺序：** 时间不够时，先砍结局 (b)，再砍 alarm door 的摆放保证（退回默认摆放）。埋点、bot 基线和节奏表不砍。
- **最大风险：** 12-05 的 B 层基线显示，直奔目标的玩家仍然碰不到 Relay。那就在 12-06 启用缺口 1 的备选方案，需要负责人当天拍板。
- **人测平台：** 只用 Mac、Windows 或 iPhone build（Android 跑的是 v1）。每一局都记下平台和 build。
- **B2：** 不砍楼层，只砍内容。

## 7. 下一次 playtest 测什么

至少 6 人。问卷沿用 `30_playtest_plan.md` 的 Q1-Q5，另加两题："是什么把它叫来的"和"B1 有什么不同"。

| P2 05/06 的话 / 新增 | 测量 | 通过线 | 失败时 |
|---|---|---|---|
| ① "I knew where the stairs were before I ever saw them." | 第一分钟内说出楼梯钥匙或 EXIT；拿到钥匙后 60 s 内到 EXIT | ≥ 5/6（基线 1/9）；≥ 70 % | 先修一层，不碰 B1 |
| ② "AHHHHHHHHH" | B 层出现 chase 或 lock-on 行，且玩家自己说跑了；首次被抓前有 W1 burst；在一层被抓；主动提到害怕或气氛 | ≥ 4/6；≥ 90 %；≤ 1/6；≥ 2/6 | 没有追逐：干旱期 120 → 90 s；B1 被抓 ≥ 3/6：先撤回 B1 ≥ T2 |
| ③ "Down there the rules changed, and I noticed." | 不提示，说出 B1 的规则 | ≥ 4/6 | ≤ 2/6：B2 不加内容，加强 tell |
| ④ 选择（新增） | 每个 B 层至少有一次说得出理由的、有代价的选择 | ≥ 4/6 | 检查摆放保证是否真的生效 |
| 走路模拟器 | B2 首次 W1 的中位时间；B 层 stage ≥ 1 的时间占比；回答"我就是在走"的人数 | ≤ 60 s；10-25 %；≤ 1/6 | 同 ② |
| 噪声反馈 | 说得出是什么把它叫来的；知道自己为什么被抓 | ≥ 4/6；≥ 2/3 | tick 调响，或延长蜂鸣 |
| 终点 / 深度 | 15 分钟内到达 B2 底部；首局时长 | ≥ 4/6；中位数 5-9 min | 见 12-10 的 B2 决定 |
| 引导 Q1-Q5（老师要看） | 打开平面图；说得出灯的意思；先听到 TV；主持人提示次数 | ≥ 50 %；≥ 4/6；≥ 4/6；≤ 1 次 | 引导冻结，只记录 |

- chase 和 lock-on 按日志行判断，不要用 "almost" 行。那是 AlmostSeen（spotting meter 到 0.5），不是差点被抓。
- 测完按 `30_playtest_plan.md` 给老师交一页总结：引导 Q1-Q5、上表、改动前后的对比。

## 附录 A：证据索引

- **代码：**
  - `Assets/Scripts/FrontRoomsMap/FrontRoomsRelayDirectorPolicy.cs`：
    - :107-121 节奏表（阈值、衰减、RELAX、干旱期、60 s、起点 20）；
    - :319-366 Arm / Disarm（含 10-29 裁定）；
    - :442-470 Tick（RELAX 结束后才累计干旱期）；
    - :520-537 Disturb；
    - :540-561 DeviceTrigger；
    - :688-706 Relay 离开后重置并进入 RELAX；
    - :804-816 增益。
  - `Assets/Scripts/FrontRoomsMap/FrontRoomsLevelProfile.cs`：
    - :381-383 v2 的 RELAX、干旱期、巡查时长；
    - :50-51、:107-111 BUILT_OFF 的触发器开关。
  - `Assets/Scripts/FrontRoomsMap/FrontRoomsMapHunter.cs`：
    - :444-456、:484-489 A40 闸门；
    - :620-626、:747-757 ChaseGrace 在 v2 下失效。
  - `Assets/Scripts/FrontRoomsHunter.cs`：
    - :26 追击 2.6；
    - :31 抓取 0.7；
    - :50 冲刺 27 m；
    - :64 玻璃 60 m；
    - :66 device 45 m。
  - `Assets/Scripts/FrontRooms3DGame.cs`：
    - :35 Phase；
    - :409 走 3.2 / 跑 5.5 / 体力 5 s；
    - :620、:5093-5094 PlayerPrefs；
    - :1613-1639 拿钥匙；
    - :1940-1958 下一层（同一 profile，ZoneKeysOff）；
    - :2565-2590 步态噪声；
    - :4615-4619 阅读特写暂停；
    - :4677-4685 CAUGHT 卡；
    - :5087 Event 只写 CSV。
  - `Assets/Scripts/FrontRooms3DGame.RelayV2.cs`：
    - :70、:91 调用只写日志；
    - :155-172 只在一层 hold。
  - `Assets/Scripts/FrontRooms3DGame.LostHelp.cs`：:127、:137 D 被拒的条件。
  - `Assets/Scripts/FrontRoomsMap/` 下：
    - `FrontRoomsMapWorld.cs:1430-1434`；
    - `FrontRoomsWayfinding.cs:14-15`；
    - `FrontRoomsFloorStation.cs:239-240`；
    - `FrontRoomsExitPlanner.cs:137-139`。
  - `Assets/Scripts/Input/`：
    - `FrontRoomsInput.cs:944-962`；
    - `FrontRoomsTouchControls.cs:855-872`。
  - `Assets/Scripts/Rendering/`：
    - `FrontRoomsLandingPlacard.cs:15-40`；
    - `FrontRoomsLandingPlacardSheets.cs:69-78`（印刷规则 1-4）。
- **资产和设置：**
  - `Assets/Levels/FrontRoomsLevel0.asset`：:50、:59、:62-66、:115；
  - `ProjectSettings/ProjectSettings.asset`：:836-853。
- **决策：** `Documentation/system_design/systems.json`：
  - A01 :1541、A13 :1661、A14 :1671、A27 :1856、A40 :2021、A43 :2062、A53 :2254；
  - C04 :1296、C07 :1326、C16 :1421、C22 :1481、C29 :1762、C33 :1866、C37 :2072、C44 :2213。
- **文档：**
  - `Documentation/RELAY_PURSUIT_REDESIGN.md`：:18-19（C32 / A40）、:243（G8）、§5 Arrive、§11 patrol、§12 tier；
  - `Documentation/research/narrative/40_floors_exit_tutorial_strings.md`：:29、:39-40、:44-48、:60、:163、:207；
  - `Documentation/research/tutorial/10_proposal.md`：:73-83、:440；
  - `Documentation/research/tutorial/20_requests.md`：:20-34；
  - `Documentation/research/tutorial/30_playtest_plan.md`。
- **验证：** `Verification/relay-baseline/` 下：
  - `onboard-20261030/SUMMARY.md`；
  - `v4b-20261030/SUMMARY.md`；
  - `v2smoke-20261030/SUMMARY.md`。
- **dev log（Figma Slides「FrontRooms」）：**
  - Project 1：WHO / WHERE / WHY、WHAT GENRE IS THIS?（隐藏页）、LOOKING COSTS TIME.、ONE LOOP, EVERY ROOM、THREE WAYS OUT、Different ROOMS, Different RULES、GOALS / SCOPE / RISKS、WHAT PLAYERS SHOULD SAY；
  - Project 2：01/06 至 06/06（06/06 即 Developer diary #8）。
- **diary（Figma 设计文件）：** diary #1、diary #2（WHAT CHANGED、NEXT）、diary #3（10-15 人测，9 人）、diary #5（AFTER THE PLAYTEST）。
- **git：**
  - db9d89d0（11-15）之后 `Assets` 无改动；
  - 39742f96..HEAD 的文档增量：stairwell +2,090、TITLE_SEQUENCE +1,572、surface_detail +1,094、glass +913；level_space +289、interaction +284。

## 附录 B：未能核实 / 被驳回的判断

**未能核实**
- B 层没有 v2 数据。85-95 % 和"10 分钟 2 次"都来自一层，而且带着 180 s 闸门。
- 今天的 Playtest #3 是否进行过，无法核实。Playtest #2（计划在 11-03/04）和 PT4 都没有结果入库。"走路模拟器"一说出自哪一轮、几个人说的，也无法核实。
- 仓库里没有 B1 规则。
- alarm door 的摆放数量、能满足 4-8 格近路的 seed 比例：没测过。
- station 适配率、拱口绕路、手机帧成本：没测过。
- FMOD wet 层 0.9 和 LockOn 二进制 bank：没核实。
- BS9 从未采集。
- diary #4、#6、#7 缺失；P2 06/06 的 pitch 反馈栏只是占位。
- "72-96 % / 0-11 %" 不在仓库里；"69.9 % 的边可走"没有重新核实。
- 课程文件夹的 `Documentation/Takeover_2026-10-18/START_HERE.md` 不在这台机器上，进度账本和各工作线的 handoff 没读到。

**被驳回或纠正**
- **驳回：** "ChaseGrace 在 v2 下保护一层"。这项检查只在 `#if !FRONTROOMS_RELAY_V2` 里，几条一层追逐提案的"安全"论据因此不成立。
- **纠正：** "不做新的烘焙印刷，所以不修北箭头"。箭头在共享底图上，修它不需要本地化，但要等平面线（负责人 11-10 暂停）。所以定为 P1，或者直接遮掉。
- **已过时：** "只发完成的语言"（A45 D5）。负责人 10-31 已改为 10 种语言都用 AI 初稿发。
- **驳回：** "SoftBehind 只用于首次到达"。它是每次 Arrive 都有的软规则 (e)。
- **驳回：** "W1 需要 2 盏亮灯"。
- **不存在：** "Level 0 有 hum 下降的 tell"。
- **驳回：** "'almost' 行就是差点被抓"。那是 AlmostSeen。
- **驳回：** "钥匙牌需要新印刷"。贴图已经印好。
- **纠正：** "区域钥匙被 A35 挡住"。实际是 M3 / A13 / A49 和 Q1 B。
- **驳回：** "B 层桌面显示器还在放广告"。代码已经切成静帧。
- **驳回：** "TV beacon 有 EXIT 阶段"。
- **仓库里没有：** "60-90 s 迷路上限"。
- **夸大：** "三周只做展示"。db9d89d0 还加了 lost help C 和 D。
- **驳回：** "station 的纸是空白的"。BS7 已印。
- **驳回：** "P2 的 RAZOR 页意外丢掉了三出口"。那是有意的修订。
