# 07 · 可交互物 vs 摆设：3A 游戏怎样在视觉上把它们分开

状态：调研完成，2026-12-19，账号 E，会话 `local_ddd51495`（台账行 `research_interactable_cues`）。只读网上资料，没有改项目里的任何东西。

**起因。** Red 12-17 的第一条 learning（Final Presentation · WHAT I LEARNED 第 1 条 "EVERY OBJECT LOOKED LIKE A CLUE"）："玩家会仔细阅读游戏环境里的所有摆设，不管它们有没有实际意义和内容；也会把游戏里的 objects 当作潜在的任务 progress material。" 证据在 `Documentation/Course/PLAYTEST_DIFFICULTIES.md`：Rita 把摆设当线索 17 次（插座、登记簿、柜里的钥匙、不走的钟、门上的告示……）；Jinqi 两次去追粒子的闪光，又把真正的线索（墙纸箭头）当成墙纸。

**Red 12-19 的问题（本对话）：** 生化危机等 3A 游戏里，能交互的部分和不能交互的部分，在视觉上具体有什么区别，才不会让玩家以为每个 part 都能交互、在海量的环境和模型面前不知所措。

**姊妹文档（这里不重复）：** `03_readability_placement_shots.md`（钥匙怎样在 6–12 m 被看见；P5 不加闪光精灵）；`../tutorial/01_research.md` §3.5（黄漆 vs 世界内提示）；`../tutorial/10_proposal.md` §3c S0（接待处已拿走 14 件摆设）。

**可信度标记：** [读] = 读过原文；[摘] = 只读到搜索摘要或标题；[社] = 社区、攻略或评论者的说法，不是开发者。

---

## 0. 结论先说

3A 游戏不是只靠"把可交互的东西做得更显眼"。它们同时做三件事：

1. **给可交互物一套固定的"语法"，整局不改。** 同一种颜色或记号、同一种形状、同一种光、同一种靠近才出现的提示。玩家学一次，之后只扫这一种信号。
2. **把不可交互的东西主动"压下去"或"否定掉"，不留中间地带。** 低对比、和背景同色调、圆或斜的轮廓；看起来像能用、其实不能用的东西，要么换掉，要么加一个一眼就懂的"封死"信号。Naughty Dog 的 Emilia Schatz："There cannot be any middle ground."（S6）
3. **给玩家一个便宜的"是 / 不是"确认。** 准星对准或走近才出现的提示、地图记住你看过的东西、按需高亮。玩家不用一件件去试。

还有两条贯穿所有例子：

- **两种策略都行，中间那种不行。** 要么"能交互的很少，而且都有标记"（生化危机、Silent Hill 2 重制、Edith Finch），要么"某一类东西全部能交互"（Gone Home 里所有散放的小物件、Half-Life: Alyx 几乎什么都能拿）。失败的是中间状态：摆设很多、很精细，只有少数能用，又没有标记。12-06/12-07 两场 playtest 的 FrontRooms 就在这个中间状态。
- **"放的方式"本身就是信号。** Gone Home 的规则：单独放着的书能拿，插在书架一排里的书不能拿（S20）。孤立的、被光照着的、和周围不一样的东西读作"给我的"；成排的、重复的、融进背景的东西读作"布景"。

生化危机系列从 2002 年到 2026 年一直在这几件事之间调比例：早期靠物品发光、光和贴图色调；2017–2023 年加黄胶带和黄漆；2026 年的 Requiem 把黄漆换成故事里本来就有的东西（运输封条、货运标签、扎带），再用光打出落脚点。

---

## 1. 生化危机系列，逐作

| 作品 | 可交互物怎么标 | 不可交互 / 已用完的怎么处理 | 来源 |
|---|---|---|---|
| RE（2002 重制） | 物品**发光**，一眼就能找到；少数在抽屉里或不发光的，要走过去按键查看 | 查看摆设会给一句描述（比如墙上的肖像画）。但描述也会误导：壁炉房间的文字特别强调"火灭了"，玩家以为有谜题，其实没有（S19） | S18 [读·评论]，S19 [读] |
| RE4（2005） | 可破坏的箱子和桶靠**光照和贴图色调**和场景区分，每个都长得一样，一眼就知道"能打" | 其余场景和它们色调不同 | S4 [读] |
| RE7（2017） | 可破坏的箱子用**黄色胶带** | — | S1 [读]（只有这一家的说法） |
| RE2 重制（2019） | 物品提示（只能和整个 HUD 一起关，S10） | **地图**：看到没拿的物品会以缩略图画在地图上；房间红 = 还有东西，蓝 = 拿完了；谜题用 "!" | S10，S21 [读·攻略] |
| RE3 重制（2020） | **两段式提示**：远处有物品指示，走到跟前才变成可按的提示；搜完一处还有"已搜完"的指示（S22 说的 mod 就是把远处那一段去掉） | 地图：红 = 还有战利品，蓝 = 清空，灰 = 没去过；文件和小雕像不算 | S22 [读·社]，S23 [读·攻略] |
| RE Village（2021） | 墙上、天花板高处的**闪光**（一个一闪一闪的小白点）= 可以打下来的宝物 | 地图房间红 / 蓝 / 灰；通道蓝 = 开着，红 = 封着 | S24 [读·攻略]，S25 [读·攻略] |
| RE4 重制（2023） | **黄漆**：梯子、可破坏的箱子和桶、拉杆、部分路线；外加**很淡的小图标**，走到跟前才明显 | 城堡里的陶瓷花瓶**也能打碎、也掉东西，但不刷漆**，贴图做成大理石花纹、融进背景。Dread Central 的解读：玩家这时已经学会了，信号就不用那么强 | S3 [读]，S4 [读]，S1 [读] |
| RE Requiem（2026） | 黄胶带换成**故事里本来就有的东西**：运输封条、货运标签、扎带，"在背景里仍然跳得出来"；**灯光当落脚点**引导路线；容器走近后标到地图上 | — | S1 [读]，S26 [读·攻略] |

VICE 解释了为什么 2005 年的办法到重制版不够用（S4）：现代 3A 的细节密度处处一样高，可交互物不加记号就会淹没在背景里；靠"光和色调不同"的办法，在高保真画面里不再管用。Dread Central 也说黄漆是用来对抗新画面技术带来的"细节和视觉噪声"（S3）。

**图标的具体形状和颜色**（白点？圆圈？物品、门、调查是否用不同图标？）没有找到任何可读的来源描述，见 §5。

---

## 2. 手段一览

每类写：是什么、谁在用、代价。

### A. 约定色 / 约定记号（Schatz 叫 "defined affordance"）
- **生化危机**：RE7 黄胶带、RE4 重制黄漆、Requiem 封条 / 标签 / 扎带（§1）。
- **Uncharted**：所有能攀的把手都刷黄（S6）。
- **Horizon Zero Dawn**：能藏身的草是全世界**唯一的红草**，高度一定够藏住蹲下的 Aloy；夜里红色看不清，就加萤火虫（S5）。
- **God of War（2018）**：金色手印、Freya 的金色饰边；Ragnarök 用红色记号（S1）。
- **Bulletstorm**：可爆炸的桶起初是绿色，玩家完全无视；改成红色后，"形状和颜色就够了"（Arcade Berg，S12 [摘]）。
- **Alan Wake 2**：大多数梯子就是"梯子本来的颜色"；某些收集品用一个反复出现的物件标记，偶尔用箭头指路（S27）。
- **Still Wakes the Deep**：黄漆照搬现实海上平台的安全标识，开发商说要怪就去找职业安全法规（S13 [摘·标题]）。和 Requiem 是同一个思路：**记号本来就属于这个世界**。
- **代价**：最直接，也最破坏沉浸感。Schatz 把"明示"和"约定"两类都算作**后备方案**（S6）。Control Resonant 导演 Mikael Kasurinen 不用黄漆，理由是 "Somebody already decided for you."（S14）UI 设计师 Edd Coates 指出，玩家已经学会"有黄 = 能爬，没黄 = 不能爬"（S14）：**一旦用了约定色，没有约定色本身也成了信号**，所以必须一贯。

### B. 光和材质（不加记号，靠渲染）
- **RE（2002 重制）**：物品发光（S18）。**RE4（2005）**：可破坏物的光照和色调不同（S4）。
- **Half-Life: Alyx**：关键物品身上有**很微弱的光**来吸引注意，而不是很多 VR 游戏用的黄色描边；重力手套瞄准的东西会发光，表示"选中的是它"（S28）。
- **Dead Space 重制**：能交互、能打开、能拿的东西是**青绿色**的光；门的全息屏按状态换颜色、文字、数字和图标：锁着是红色，能开是蓝色；按键提示贴在物体旁边，不在固定的 HUD 上（S29 [读·UX 分析，不是开发者]）。Rolling Stone 说是绿色（S29 [摘]），颜色说法不一，但"发光"一致。
- **The Last of Us**：用黄、红点缀标出可交互物和前进方向；用定向光照亮通道或重要物件；探照灯的冷光标出危险区（Peter Tunik，S7）。正常游玩时物品**没有**闪光或描边，靠声音提示（S30）。
- **Silent Hill 2 重制**：制作人冈本基明说"物品不发光"，靠**摆放位置和光**让玩家猜到哪里有东西（S31）。
- **Requiem**：灯光当落脚点（S1）。
- 会动的"光泽"（sheen）是常见的可交互标记之一（S5）；生存恐怖游戏也常用描边 shader（S3）。
- **闪光的约定。** 在这个类型里，"一闪"几乎就等于"这里有东西"：RE 2002 重制的物品发光，Village 的宝物就是一个闪烁的小白点（S18，S24）。**这正是 Jinqi 两次去追粒子闪光的原因**：装饰性的闪光会被读成道具。

### C. 形状语言（Schatz，S6）
- **方形读作"能用"，圆形读作"没有用途"，斜的、尖的读作"否定"。** Uncharted 4 里，能攀的把手是附近**唯一的矩形**，周围的细节都是尖的或斜的。
- 可交互物的剪影要保持完整，不能被别的东西切断。
- **缓冲区**：Uncharted 能跳上 3.5 m 以内的边缘，3.25–4 m 之间不放任何边缘；可走的坡小于 35°，30–45° 之间不做坡；矮掩体 0.9–1.25 m，上下 0.5 m 内不放类似高度的东西。意思是：**能和不能之间留一段明显的空白，不让玩家猜。**

### D. 否定信号（让不能用的东西一眼就是"不能用"）
- **Dishonored（Arkane）**：能进的门有视觉重点、高亮、按键提示和文字标签；不能进的门加**符合故事的封锁**（戒严时期的夹具、支撑）；最基本的是一扇平淡无奇的百叶窗，玩家看一眼就不再去试（S5）。起因：建筑外面的门远多于能进的门，玩家会一扇扇去试。
- **Schatz 的"否定 affordance"清单（S6）**：降低对比；用更圆或更斜的形状；用别的形状盖住边缘；用灌木挡住看起来能攀的地方；墙上做锯齿边；不让爬的窗户加板条和碎玻璃。还有一条 **"Don't tease the player"**：看起来一碰就破、却不能破的障碍最糟。
- **背景压低**：可读性失败大多是明暗失败，背景的细节要先压低明度和饱和度；可交互物周围留一圈"清空区"，附近容易被误认的东西拿走（S8 [摘]）。
- **先教会，再减弱**：RE4 重制城堡的花瓶照样能打碎掉东西，却不刷漆（§1）。这只在规则已经教会之后才成立，而且同一类东西的行为不能变。

### E. 一致性（同一种东西，整局同一种行为）
- **Assassin's Creed（初代）**：边缘、横梁、梯子都是统一的样子，遇到一次就永远认得；梯子没有缺的横档，也没有装饰性的布（S9）。
- **Ratchet & Clank**：箱子远处就能认出来，打它的反应永远一样，碎了掉出发光的螺丝和固定的音效（S5）。
- **Gone Home**：所有**散放的小物件**都能拿起来；门、抽屉、柜子都能开；家具不能动。开发者 Steve Gaynor 把"单独放着的书能拿，插在书架里的书不能拿"称为对玩家的一个隐含承诺（S20）。
- **反例 Uncharted 2**：每段关卡的结构都不一样，玩家无法立刻看出哪部分能交互，只能猜（S9）。
- Schatz：不能爬的梯子会让玩家不再相信这个世界，之后的规则都显得随意（S6）。Koncewicz："a more basic but consistent setting can actually appear more elegant and believable."（S9）

### F. 走近 / 对准才出现的提示（便宜的确认）
- **RE3 重制**：远处一个指示，走到跟前才是按键提示（S22）。**RE4 重制**：小图标平时很淡，走到跟前才明显（S3）。
- **Silent Hill 2 重制**：能拿的物品出现一个圆形图标；玩家可以选择显示哪些图标，或全部关掉（S31）。
- **Amnesia**：准星平时是点，对准能交互的东西变成一只手；简化模式下是一个会变大的白点；物品、普通物体、重物的手势不一样（S11 [社]）。
- **Dead Space 重制**：提示贴在物体旁边（S29）。
- **角色的视线**：Silent Hill 2 原版和重制版里，James 会把头转向附近的物品（S31）。
- **作用**：玩家不用真的去按，扫一眼准星或图标有没有变，就知道"是 / 不是"。

### G. 按需高亮 / 辅助模式（默认关）
- **点击冒险游戏**：按一个键高亮画面里所有热点，解决"像素搜寻"（S15 [摘]）。
- **The Last of Us Part II 高对比显示**：官方说法是压暗环境颜色，给盟友、敌人、物品、可交互物各自的对比色（S30）。社区描述：环境变灰，敌人红，盟友蓝，物品和可交互物黄（S32 [社]）。
- **Silent Hill 2 重制 "High Contrast Visuals"**：让角色、敌人、物品和可交互物更容易看见（S33）。
- **代价**：作为默认关的选项，几乎没有代价。

### H. 系统记住你看过什么
- **RE2 重制**：没拿的物品画在地图上，房间红 / 蓝（S21）。**RE3 重制**、**Village**：红 / 蓝 / 灰（S23，S25）。**Requiem**：容器走近后标到地图上（S26）。
- **作用**：玩家不用回头再扫一遍同一个房间的每件摆设。房间变蓝，就等于告诉玩家"剩下的都是布景"。

### I. 摆设的数量和意图
- **Silent Hill 2 重制**：故意平衡藏起来的和明摆着的物品，免得变成"翻货架游戏"；在镇上放倒下的垃圾桶和白布，标出值得探索的地方；保留血迹和路障（S31）。用盖着布的墙、上锁的门、开着的通风口、能打破的墙来引导路线（S34）。
- **What Remains of Edith Finch**：只有少数几件东西能查看；漂浮在世界里的日记文字把玩家引向重要的地方和物件（S35 [评论]）。
- 没有意图的摆设就是噪声（S8 [摘]）。接待处 §3c S0 已经拿走 14 件摆设，是同一个方向。

---

## 3. 争议：黄漆的两边

- **支持**：重度引导往往来自痛苦的 playtest。Sucker for Love 的开发者 Joseph Hunter 说，看着一个测试者卡了约 20 分钟，之后才加了漆（S16 [摘]）。Left 4 Dead 的 Chet Faliszek 调侃批评者没坐过 playtest（S16 [摘]）。
- **反对**：破坏沉浸；替玩家做了选择（Kasurinen，S14）。
- **中间**：Witcher 4 的设计负责人说问题在于不自然：有人恰好在这一点刷了一道黄线，不可信（S17 [摘·标题]）。Coates："make sure it makes sense in the narrative."（S14）
- **Requiem 和 Still Wakes the Deep 走的就是这条中间路线**：记号保留，换成这个世界本来就会有的东西。

---

## 4. 对照 FrontRooms 的 playtest（调研结论，不是决定）

每个案例对应上面哪一类。哪些要做、怎么做，是 Red 和各条线的事。

| playtest 里发生的事 | 为什么会这样 | 3A 的常见处理 |
|---|---|---|
| Rita："我想把这个钥匙拿出来"（钥匙柜里有拿不了的钥匙） | **D · Don't tease**：和真正的道具长得一模一样，却拿不了，是最糟的一种 | 永远不放"拿不了的道具副本"。§3c S0 已拿走钥匙柜 |
| Rita：插座、时钟、登记簿、告示、打印机、售卖机 | **I + 放的方式**：每件都是独一无二的、带字的、单独放着、和可交互物一样亮 | 拿走（S0 已做一部分）；或成排、重复、压低对比、不给单独的光；或给一句"查看"回答（RE 2002 的做法，但小心壁炉房间式的误导） |
| Rita："这怎么只能推一边门？" | **D**：能开和不能开的门（门扇）看起来一样 | Arkane：不能开的门加一眼就懂、符合故事的封锁；Dead Space：门自己显示状态 |
| Jinqi 两次追粒子的闪光 | **B · 闪光的约定**：类型里闪光 = 有东西 | 装饰性的效果不做成"一闪"；闪光只留给真正的道具，或完全不用（03 P5 的建议）。灯光线 12-19 正在把 air glint 调亮半档（Red 的要求），这一条和它有关，由 Red 决定 |
| Jinqi 把墙纸箭头当墙纸 | 反方向的失败：**真信号用了摆设的语言**（黄墙纸上的黄色记号，03 引用的 IR04 "Yellow by accident"） | 真信号要用摆设**没有**的东西：对比、光、运动（Ellis：会动的东西比静态的更抓眼，S5） |
| Jinqi："看不见任何能交互的位置" | **F** 缺失：没有便宜的确认 | 对准时准星或提示变化；走近才出现的淡图标；房间"搜完"的标记 |

**一个可以借的方向（只是选项）。** Requiem 和 Still Wakes the Deep 的思路放到 1990 年的办公楼里，就是这个世界本来就有的标记：资产标签、彩色圆点贴纸、"PROPERTY OF" 标牌、安全黄的警示条。用同一种标记、只贴在能用的东西上、整局不变，就是 A + E；再配上 Gone Home 式的"放的方式"规则（能用的单独放、在灯下；布景成排、重复、在暗处），就是 D + I。要不要、用哪一种，是 Red 和游戏视觉的事。

---

## 5. 没核实到的

- 生化危机 RE Engine 各作**提示图标的形状和颜色**，以及物品、门、调查是否用不同图标：没有找到可读的来源。要定这一点，最可靠的是自己截图。
- RE2 重制、RE7、Village、Requiem 是否也是"远处一个点、近处变提示"的两段式：只确认了 RE3 重制和 RE4 重制。
- RE7 黄胶带的具体用法：只有 Gfinity 一家的说法。
- RE4 重制、Requiem 地图有没有红 / 蓝房间。
- Village、RE4 重制的普通物品有没有闪光（只确认了 Village 的宝物）。
- Dead Space 重制发光的颜色：青绿色（UX 分析）还是绿色（Rolling Stone 摘要）。
- Silent Hill 2 重制里碎玻璃、白色爬行通道作为提示；Bloober Team 本身的说法（上面的引述是 Konami 制作人的）。
- Half-Life: Alyx 手靠近时有没有高亮或描边。
- 1996 年原版 RE 查看摆设的文字。
- GamesRadar 的几篇（S16、S17）和 PC Gamer 的两篇（S13 和 "5 alternatives"）抓不到正文，只用了标题或搜索摘要。

---

## 6. 来源

- S1 Gfinity，Miguel Carpena，2026-04-03，"How Resident Evil Requiem Solves the Yellow Paint Discourse"：https://www.gfinityesports.com/article/how-resident-evil-requiem-solves-the-yellow-paint-discourse
- S3 Dread Central，Rosy Joan，2023-04-13，"Why Does Resident Evil 4 Remake have Yellow Paint?"：https://www.dreadcentral.com/horror-gaming/492159/why-does-resident-evil-4-remake-have-yellow-paint/
- S4 VICE，Renata Price，2023-03-17，"Resident Evil 4's yellow boxes are not a betrayal, they're a symptom"：https://vice.com/en/article/5d9zbx/resident-evil-4s-yellow-boxes-are-not-a-betrayal-theyre-a-symptom
- S5 Game Developer，Mike Ellis，2017-06-29，"Why good interactive language matters"：https://www.gamedeveloper.com/design/why-good-interactive-language-matters
- S6 80.lv，Emilia Schatz（Naughty Dog），2017-06-27，"Defining Environment Language for Video Games"：https://80.lv/articles/defining-environment-language-for-video-games/
- S7 80.lv，2025-05-23，Peter Tunik 谈 The Last of Us 的关卡灯光：https://80.lv/articles/see-how-level-design-lighting-helped-make-the-last-of-us-more-immersive
- S8 bugnet，"Readable game art: why clarity beats detail"：https://bugnet.io/blog/readable-game-art-why-clarity-beats-detail ；pulsegeek，"Use props and set dressing to convey lore"：https://pulsegeek.com/articles/use-props-and-set-dressing-to-convey-lore/
- S9 Game Developer，Radek Koncewicz，2010-04-30，"The consistency of game worlds"：https://www.gamedeveloper.com/design/the-consistency-of-game-worlds
- S10 GameRevolution，RE2 重制关闭 HUD 和物品提示：https://www.gamerevolution.com/guides/485635-resident-evil-2-turn-off-hud-item-prompts
- S11 Frictional Games 论坛（2011）：https://forum.frictionalgames.com/printthread.php?tid=7000 ；Steam 讨论：https://steamcommunity.com/app/57300/discussions/0/846957366843930839
- S12 The Escapist，Bulletstorm 的红桶：https://escapistmagazine.com/?p=80934
- S13 PC Gamer，Elie Gould，2024-05-30，Still Wakes the Deep 的黄漆：https://www.pcgamer.com/games/horror/were-on-solid-moral-ground-if-you-dont-like-still-wakes-the-deeps-use-of-yellow-paint-then-take-it-up-with-osha-and-the-hse
- S14 Game Developer，Bryant Francis，2026-09-29，Control Resonant 导演谈不用黄漆：https://www.gamedeveloper.com/design/control-resonant-director-lays-out-case-for-avoiding-excessive-yellow-paint-
- S15 MobyGames，"Game feature: Hotspot highlighting"：https://mobygames.com/group/17620/game-feature-hotspot-highlighting
- S16 GamesRadar：https://www.gamesradar.com/debate-over-resident-evil-4-remakes-yellow-paint-resurfaces-as-devs-explain-just-how-much-players-really-need-realism-is-less-immersive ；Kotaku：https://kotaku.com/resident-evil-4-remake-design-crate-signposting-obvious-1850238136 ；Know Your Meme：https://knowyourmeme.com/news/game-devs-remind-gamers-that-they-are-very-dumb-after-signposting-discourse-erupts
- S17 GamesRadar，Witcher 4 设计负责人：https://www.gamesradar.com/games/the-witcher-4-design-lead-says-the-problem-with-yellow-paint-in-games-is-subtlety-someone-went-into-this-specific-spot-and-painted-a-yellow-line-at-that-point-its-not-necessarily-believable
- S18 videogamesblogger，Josh Romero，2009-03-12，RE 2002 重制评测：https://www.videogamesblogger.com/2009/03/12/resident-evil-1-gamecube-remake-review-re-reinvents-itself-with-near-photorealism-in-this-classic-reborn.htm ；PopMatters，Nick Dinicola，2015-02-06：https://popmatters.com/190312-the-undead-mansion-of-resident-evil-2495563106.html
- S19 Game Developer，Gerald Sword Jr.，2015-08-24，"Usability issues: Resident Evil and Resident Evil 0"：https://www.gamedeveloper.com/design/usability-issues-resident-evil-and-resident-evil-0
- S20 Game Developer，Steve Gaynor，2012-09-28，"Gone Home: a non-violent immersive sim"：https://gamedeveloper.com/design/gone-home-a-non-violent-immersive-sim-
- S21 Newsweek，Andrew Whalen，RE2 重制攻略：https://www.newsweek.com/entertainment/video-games/resident-evil-2-strategy-guide-gameplay-tips-ammo-health-1304494 ；Push Square：https://pushsquare.com/guides/resident-evil-2-remake-tips-and-tricks-for-beginners
- S22 GameWatcher，RE3 重制 "Exploration Mode" mod：https://www.gamewatcher.com/resident-evil-3-remake-exploration-mode-mod
- S23 GamePressure，RE3 重制地图颜色：https://www.gamepressure.com/resident-evil-3-remake/colors-on-the-map-what-do-they-mean/zed1de
- S24 Zatu，Tristan Pike，2021-10-14：https://zatu.com/blogs/how-to-play/top-5-tips-for-resident-evil-village ；guides4gamers：https://guides4gamers.com/resident-evil-village/pois/crystals/ ；GamerTweak：https://gamertweak.com/rooftop-items-re-village/
- S25 GamePressure，Village 地图：https://www.gamepressure.com/resident-evil-village/using-maps/z8e667
- S26 PowerPyx，Requiem 收集品：https://www.powerpyx.com/resident-evil-requiem-all-collectible-locations-guide/
- S27 Den of Geek，Matthew Byrd，2023-10-31，Alan Wake 2 与"黄梯子"：https://www.denofgeek.com/?p=921065
- S28 Road to VR，Ben Lang，Half-Life: Alyx 的设计细节：https://www.roadtovr.com/these-details-make-half-life-alyx-unlike-any-other-vr-game-inside-xr-design/
- S29 Quest for UX，Anna Wikstroem，2025-12-17，Dead Space 重制 UX 分析：https://questforux.beehiiv.com/p/game-ux-case-study-dead-space-remake-422b ；Rolling Stone 评测（付费墙，只读到摘要）：https://www.rollingstone.com/culture/culture-features/dead-space-horror-2023-game-review-1234663883/
- S30 PlayStation Blog，Matthew Gallant（Naughty Dog），2020-06-09，TLOU Part II 无障碍功能：https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed ；Part I 列表，2022-08-26：https://blog.playstation.com/2022/08/26/the-last-of-us-part-i-full-list-of-accessibility-features/
- S31 Silent Hill Memories，冈本基明 Famitsu 访谈英译，2024-06-06：https://www.silenthillmemories.net/creators/interviews/2024.06.06_okamoto_famitsu_en.htm
- S32 Push Square，2020-06-02：https://www.pushsquare.com/news/2020/06/hands_on_the_last_of_us_2_may_be_the_most_accessible_action_game_ever_made ；Can I Play That，Steve Saylor，2020-06-12：https://caniplaythat.com/2020/06/12/our-the-last-of-us-2-discussion-on-accessibility-and-blind-impressions/
- S33 PlayStation 商店页，Silent Hill 2：https://www.playstation.com/en-us/games/silent-hill-2/
- S34 Game Developer，Michel Sabbagh，2024-10-23，"Fog of woe"：https://gamedeveloper.com/design/fog-of-woe-what-the-silent-hill-2-remake-gets-right-about-immersing-players-in-its-world
- S35 MobileSyrup，Bradly Shankar，2017-12-16：https://mobilesyrup.com/2017/12/16/what-remains-of-edith-finch-ps4-xbox-one-pc-review/ ；RPGFan，Aleks Franiczek，2024-12-15：https://www.rpgfan.com/feature/narrative-design-analysis-what-remains-of-edith-finch/
