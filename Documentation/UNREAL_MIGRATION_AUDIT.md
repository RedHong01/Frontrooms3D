# FrontRooms Unity → Unreal 全量迁移审计

## Current Unity–Unreal mapping specification

Use this section for active work. The October audit below records an earlier
version of the project. Unity continues on `main`. The `unreal-mapping`
branch carries the Unreal implementation and a selected Unity revision for each
mapping run. The existing Mac `FRONTROOMSSS` directory is the mapping
worktree. Windows checks out the same remote branch in a separate worktree.

### Source revision and workspace

| Work | Owner and location | Acceptance rule |
| --- | --- | --- |
| Unity assets, C# gameplay and FMOD project | Unity line on `main` | Capture a committed Unity SHA. Unity-side adjustments go through the owner of the affected gameplay or asset. |
| Exporters, schema and UE bindings | Mac mapping worktree | Read the selected commit, write the input manifest with relative paths and SHA-256 hashes, and implement the Unreal mapping. Run Unity exports in the mapping worktree. |
| Import, compile and verify | Windows mapping worktree, UE **5.8.4** | Verify the frozen export, build the Win64 Editor, import and reimport, and retain the report with the source revision and UE implementation fingerprint. |

在移植目标活动期间，每四小时在 Windows 映射工作树执行一次 `git fetch origin main`。记录检查时间和远端 SHA，与已纳入映射的 Unity 源版本比较。发现新提交时，先保留本地未提交工作，核对整个提交范围，把新源整合到 `unreal-mapping`，再继续移植。受影响的导出和验收使用新的源 SHA，历史报告保留原 SHA。遇到冲突时保留双方内容。整个过程保留 `main` 原工作树，由项目所有者负责提交和推送。 Windows 的同步入口保存在本地 Saved/RuntimeParity/sync-source-main.ps1。它依据上次检查的 UTC 时间触发，逐文件核对源 Git blob，并保存当次凭据。 本地资源流水线按该凭据核对 Unity 实际素材与材质 GUID。58356626 的完整计划读取了 587 个网格源、1,745 张纹理和五个原版音库。

2026-12-06 06:08 UTC 再次向远端确认 GitHub Desktop 已取得的 Unity 源提交 `2472238a264878a0605becb3e54d2cc5e88e6bca`。映射工作树在预检后同步了全部 121 个改动文件，逐一核对 Git blob。映射分支和原 main 的本地引用保持原位。涉及标题预热、手机、门窗、楼梯间和反射源的规则与原生资产按新版分别重验。Structures 的两组 C# 目录在两个源提交间一致，相关候选按各自实际验收源保留报告。同步证据见 Saved/RuntimeParity/source-sync-2472238a/report.json。同日 06:35 UTC 和 10:35 UTC 的四小时检查确认远端 main 仍为 2472238a。最近检查结果、远端 SHA 和下次时间见 Saved/RuntimeParity/source-main-last-check.json。

同步入口已用两个隔离的 Git 检出验证。远端测试提交同时修改文本和二进制、新增文件并删除文件。正常检出逐项核对新源并保留本地未提交编辑。重叠检出识别同文件冲突并保留本地与远端记录。两个场景均核对本地 Git 分支、索引和未提交文件，真实仓库没有产生测试提交。

2026-12-05 18:35 UTC，Windows 映射分支已从 `25746aff` 快进到 `ba1e6b100a266e824ca433e37c52952123f20eb6`，与本次获取的 `origin/main` 一致。新提交改动 162 个文件，包括标题房间的空气与灰尘、接待区门和钥匙、手机手势与阅读提示。30 个原有的本地受跟踪文件改动全部保留。逐个比对 Git 原始内容后，162 个文件均一致，其中 126 个在 Unity 项目目录。下述使用 `25746aff` 的验收对应上一版源。

2026-12-05 21:51 UTC，GitHub Desktop 已获取新的源提交 `5835662609ebb839afa85991ed8c54ed3c0c53c1`。映射分支当前指向项目所有者的独立提交 `a4a3fcfb`，所以在工作树预检后同步了 52 个源文件（Unity 资产和脚本 39 个，文档 7 个，工具 6 个）。所有文件的 Git blob 均和源提交一致。同步使用未提交的工作树改动，保留分支历史和现有编辑。下一轮从本地 `Saved/RuntimeParity/current-unity-source.json` 的源版本记录继续。下列 `ba1e6b10` 报告仍对应上一批源；新版需要重验破门资产、标题预构建、手机悬停和设置。
源 `58356626` 的灯光候选通过 Win64 Editor、真实 DX12、常规战役和三项 WallBox 验收。Unity 和 UE 以同一 14.0625 cm 中性受光区域对照分开的两束灯。线性灰阶 .25/.50/1 一致，UE 两束灯的 RGB 最大相对差约 0.6%。标题、Level 0／Office、池区、楼梯和破门射灯使用各自原版色值的线性表示；灯罩发光和电视 RGB 驱动沿用各自的材质路径。报告为 `Saved/RuntimeParity/main-58356626-lighting-and-run-art/report.json`。

可选普通 Run! 使用原版告警牌、探测器和真实白／红灯，靠近规定阈值会经实际 Relay 产生调用，Away 后恢复设防。DX12 复验通过；当时战役默认关闭该选项，现在按楼层投放，见“规则与 Unity 主线的对应”。SP7 独立关卡使用原版 16 个应急灯头。C42 的线性像素验收确认走廊面发光，释放厅侧透过玻璃，相邻钢板零变化。SP7 手机和桌面游玩均已复验。

桌面及三种移动设备点密度（iPhone、Android、iPad）在 Windows 实际触屏预览通过。iPhone 尺寸下用触摸抬手开启标题、进入接待区、读图并返回。7,200 帧的 2,223 次触觉脉冲与原版一致，DX12 验证了跑步、读图和暂停时的节奏。Windows 预览验证事件与绘制，实体手机的马达、安全区域变化和系统手势需在对应平台验证。
新版导出器测试通过 24 项。UE 5.8.4 导入了 11 组新增 FBX，产出 42 个原生包。隔离材质工厂加载了 1,745 张纹理、461 个材质，绑定了 5,918 个网格槽位，错误数为零。新模型的未匹配槽位为零。仍由独立标题流程处理的 137 个槽位分属 TitleDoors（29 个）和 TitleVignettes（108 个）。新模型与夹丝玻璃经文件哈希核对已放回映射工程。接待区钥匙、门与灯光的游戏内对照另行验收。

Windows 在同一源版本上完成了双门、触控和办公室玻璃候选的验收。接待区入口两扇叶片独立碰撞，使用原模型和 BUSINESS HOURS 铭牌。慢步接触会按原时序停顿、限速和缓慢推门。锁门的两次镜头偏移通过实际 DX12 试玩，键盘交互射线与输入角度保持稳定。办公室玻璃淡化使用原纹理和原生着色器，实际 SM6 检查通过。开局、接待、楼层与窗户各自通过命令行验收。Editor 预览以通过验收的资源包和模块文件打开，仍以该进程的 SDR 输出显示。

随后修复了连续换图时，墙纸和插座面板的临时材质使旧关卡无法回收的问题。开局、接待、13 层路线和破窗验收可在一个 UE 进程顺序跑完。单独复验的 DX12 壁纸读数与修复前一致，墙面设备的区块和原生外观测试通过。

Run! 在当时那版 Unity 的主战役中默认关闭，Scene 4 中保留独立试验场。移植中的布局和退墙都按原规则校验。普通走廊与已编译 Unity 原程序集对比了 320 次卡组抽取、5,184 次选址、126 条绕路，以及 252 个受影响区块。T1 和 T2 的退墙时序比对了 177,786 个时间样本，另用原 C# 状态机验证了 12,000 帧和 448 条有位置的声音信号。独立关卡 `Structures_SP7_RunStudy` 已保存为原生 `.umap`。真实 DX12 试玩从 FD1 走入，等待退墙，再按 E 打开释放门。原版 ZL_STRIP 的触发、白灯和红灯曲线已接线。桌面 69 块砖的三档细节以及手机 28 条简化几何均通过实机试玩。

源 58356626 的联合实机验收已通过。原版进门流程、接待区、两扇门和退墙保持可玩。手机的右侧玻璃、触摸手势、点按召回和收起、停留取消、按住模式，以及在 3 倍像素密度下的正前方慢走均通过实际视口。暂停设置页验证了 Q／E 正反切换。可选 Run! 的 RN-K 电气间、储物间和保洁间使用原版玻璃图集，DX12 记录了三个玻璃随视角变化的信号及熄灯基线。Relay 的设备再派遣和战役追逐均通过。报告为 Saved/RuntimeParity/main-58356626-settings-gesture/report.json。

2026-12-05 22:35 UTC 的定时 Fetch 成功。远端 main 与已纳入映射的 58356626 一致，记录在 Saved/RuntimeParity/source-main-last-check.json，下一次检查为 02:35 UTC。

手机大字号已通过真实视口的文档点击、打开和返回。四套原版中日韩字图保留 288×384 半点阵，游戏玻璃和触摸仍使用同一块 144×192 逻辑屏。Windows DX12 验证了四套字图、简体中文视口和英文对照视口。iOS 安全区、圆角和摄像头避让在固定源的 10 组 C# 数据中与原版一致，iOS 实体设备验收待进行。

Relay 的静默设备重试、五档追逐上限、安静玩家巡查和现有入场追逐均通过 Windows Editor。普通 Run! 的原版 EMT 配线在 7–14 格范围共比对了 492 个部件、169 个弯管点和 288 个三角面。实际 UE 验证了配线挂接、位置和来源。普通应急灯在默认纹理流送下通过 Unity 的四个轴心和侧翼采样。原图生成的 256×256 线性灰度贴图常驻，泛光轴心透光率 UE 为 0.96931，Unity 为 0.96967。验收记录在 Saved/RuntimeParity/main-58356626-candidate-win64/ordinary-emergency-fixtures/editor.log。

Win64 Development 已完成构建、烘焙、打包，并从独立包启动。实际游戏通过战役触控、接待区世界物体触控及 SP7 桌面和手机版四项检查。游戏从包内加载五个原版 FMOD 音库。玻璃破碎库和四个退墙动画数据文件与原始输入的 SHA-256 一致。验收在本地 `Saved/RuntimeParity/main-ba1e6b10-package-win64-restack/report.json`。

源 58356626 的 Win64 Development 预览已在六个独立客户端验收中通过。新的版本化默认设置让 Windows 在创建窗口时采用 SDR，支持的设备可以从 GRAPHICS 页开启 HDR。独立包以全新用户配置运行，未加关闭 HDR 参数。真实窗口记录了举起手机前、持机和放下手机后三帧，房间绘制均可见。包内核对了五个原版 FMOD 音库、四套中日韩字图、VISITOR 字图和断词词典，以及 36 份办公室终端源文本。包和报告位于 Saved/RuntimeParity/main-58356626-package-win64-sdr/。

在固定 Unity 源下，Scene4 的 Pool、PoolDead、PoolLevel 六面线性 HDR 实际导入 Unreal。两次烘焙验证可复用，DX12 以真实 Single Layer Water 检查了原版立方反射及移除后的对照。场景级的变体和客户端清理另有验证入口。当前平面反射已对照原版的选面、镜像和斜投影数学，正在验证游戏中的实际采集与水面合成。

普通 Run! 已挂接原版喷淋主管、线槽与支架、三组 EMT 和 P20 通风件。17 组固定条件中的 4,371 个挂点和 619 个生成构件已与 Unity 核对，真实 Win64 DX12 通过原版部件、关卡生成与默认战役三项检查。后续验收接入了 11 套、共 30 个原版 LOD。真实 DX12 在同一处验证一支渐隐只覆盖部分像素，两支重叠的颜色和像素覆盖与完整实体一致。运行时可逐实例切换，折返和卸载清理均已验收。报告为 Saved/RuntimeParity/main-58356626-run-overhead/report.json。

普通 Run! 的原版打卡机、拖把架、三类推车、铃、拉站和入口告示已接入。原版的 25 个走廊用例核对 210 个摆放、135 个独立碰撞盒。DX12 验证了原版材质槽、近远 LOD 与物理挡位。Run B 的本体和两个门口都使用原版三维距离权重，在门外 50 cm 时贡献 75%，长墙及门口的距离之外贡献为零。原生后期和卸载后的局部状态已验收。SP7 桌面和紧凑灯条版均通过实际进门、触发和出口。报告为 Saved/RuntimeParity/main-58356626-run-post-services/report.json。

可选 D9 走廊环境光在 DX12 验证了低处墙地、高处管线和应急灯的通道遮罩，并在各自的同一个采样点与 Unity 线性辐照度比较。低处和高处色差为零，应急灯最大差 0.0000543。普通战役保持现有入口，D9 继续按独立开关验收。Scene4 平面反射的材质试验中，蓝色原生探针由 0.188269 降为 0，红色平面反射到达 0.507915，并保持绿色水下棋盘的采样和对比度。Scene4 双高度采集已接入独立开关，实际 DX12 在 A/B 的 Hall 站位各选中 12 张水面。A 的 Leisure 岸边在 Ultra 同时采集 −30 mm 与 −450 mm 两个水位。High 生成一幅 491 × 276 反射，保持中间一帧并每隔两帧更新。切换变体和退出时回收旧采集，并通过原版 5 mm 剪裁面、覆盖不足时的原版探针回退检查。第二次 Win64 Cook 通过了全部材质编译检查。五个水面和焦散材质改用引擎按着色阶段选择的纹理采样，保留原版图案、参数和栅格采样。修正后的包通过九项实际启动与输入验收，包括 Scene4 双高度和原版探针。报告为 Saved/RuntimeParity/main-58356626-package-win64-water-fixed/report.json。

同一 Win64 候选通过接待区疏散图阅读、锁门与开放译文、走失求助图和默认战役开局、接待、出口、窗户验收。联合报告为 Saved/RuntimeParity/main-58356626-d9-plan-water/report.json。

独立 Win64 包已核对 Scene4 和三张原版反射立方图的 IoStore 条目，实际 DX12 两次启动同一关卡。种子 20261001 的 A 方案都生成 35 间房和计划哈希 1f6361e0。开启原版反射时加载 8 个探针。对应包内报告为 Saved/RuntimeParity/main-58356626-package-win64-sdr/pool-reflection/report.json。

暂停页使用原版十种语言钥匙扣、当前语言的钥匙、疏散图原画及所选译文。在真实 Win64 DX12 试玩中，通过 Slate 键盘焦点预览日文，再按确认切换并恢复英语。手机和暂停页使用同一份原版疏散图文本。求助图归档固定挂图时的出口、桌标和路线，只有真正越出图纸时才写续页。备注反映归档时的锁状态。原版 C# 对照正文的 26 份图纸、356 行一致。实际纸面的图例、贴图与发光遮罩仍在移植。联合报告为 Saved/RuntimeParity/main-58356626-language-layout/report.json。

同一 Win64 候选的舒适度菜单验证了关、50% 和 100% 三档镜头动效及保存。语言名称使用原版四套专用名称字体。重新从 20261001 源计划生成的 Scene4 通过 A/B 启动、碰撞、反射和默认战役检查。联合报告为 Saved/RuntimeParity/main-58356626-run-overhead-lod/report.json。

连续种子 20261001–20261100 的实际 Unity 6000.6.3f1 导出与 Win64 Unreal 比较了 2,500 个区块、344 处原版模块放置和 1,299,716 个字段，差异为零。报告为 Saved/RuntimeParity/main-58356626-map-100-seeds/ue-win64-authored-comparison.json。

随后使用 Unity 自带验证器的正式清单 20261001 + i × 7919。Unity 6000.6.3f1 在原版 8×8 检查中通过 100 个种子，记录 924 处模块摆放，另通过 300 个楼层出口和 1,600 个接待区开场组合。采用同一正式种子清单的实际 Unity 导出与 Unreal 逐字段对拍了 2,500 个半径为 2 的区块、371 处模块摆放、1,299,743 个字段，差异为零。原版验证和跨引擎报告为 Saved/RuntimeParity/main-58356626-map-100-seeds/official-unity-report.json 和 ue-win64-official-authored-comparison.json。

独立 Win64 原生回归逐例对齐了官方的 300 个出口和 1,600 个接待区开场，另复现这 1,600 个接待区后续两层的官方汇总。原生 8×8 统计与 Unity 已发布的 1,500 个字段一致。相邻边与柱接缝检查 190,400 项，位移后的边界检查 28,800 项，失败数为零。记录为 Saved/RuntimeParity/main-58356626-map-100-seeds/official-native-exits/report.json 和 official-native-map-aggregate/report.json。

正式清单随后扩展到原版的完整 8×8 窗口及九个 revision 1 位移样点。两次 Win64 Unreal 原生对拍分别为 6,400 个区块、924 处模块摆放、3,335,096 个字段，以及 900 个样点、110 处模块摆放、456,342 个字段，差异均为零。样点导出使用固定 Unity 程序数据。隔离的 Unity 导出因 FXC 编译无关场景空气着色器超时后复跑，原着色器和 .meta 随后按 SHA-256 恢复。整体验收记录为 Saved/RuntimeParity/main-58356626-map-100-seeds/official-window-export-recovered/unreal-comparison.json。

破门原版碎片资源通过主资产流水线的原生材质与包检查后，用已有专用导出器同步原始运行时数据。源 58356626 的十个文件经 141 个分件网格的验证并逐文件进行 SHA-256 核对。记录为 Saved/RuntimeParity/main-58356626-door-debris-source/report.json。

源 58356626 的原版走失求助图已在 Win64 Editor DX12 的实际挂图、阅读和手机流程中通过。Unity 的 18 个纸面用例与移植实现逐阶段核对了 198 个哈希及 36 条 Mip 链。UE 实际墙面用原版字形、纸面和发光遮罩渲染 RGBA 与 BC1 两条路径。Scene4 在 Windows DX12 SM6 按画质默认选择反射。低和中画质使用原版立方探针，高画质单面隔帧，超高画质在 Leisure 岸边可同时反射 −30 mm 与 −450 mm 两层水面。七项 Editor 验收通过，包括只用探针的回退、接待区原疏散图及默认战役。报告为 Saved/RuntimeParity/main-58356626-live-paper-pool-default/report.json。

Windows 设置页已在真实视口验证自动／固定分辨率、50% 至 100% 比例、帧率和垂直同步、原生上采样与抗锯齿、AO、阴影和泛光。实际用户配置保留手动 85% 的值。960×540 客户端使用键盘焦点使最后一项滚入视口，实测滚动 356.4 个 Slate 单位。报告为 Saved/RuntimeParity/main-58356626-graphics-compact/validation-005429/graphics-focus/index.json。

1920×1080 的锁门取景已显示原版门叶、推杆、门链、钥匙提示与壁纸。测试在瞬移后等待原生曝光稳定，接近白色的采样像素为 798 个中的 2 个。Windows 采用 32 个灯的 VSM 完整滤波上限，实机对照消除了出口和 Relay 的单次滤波超限。项目保留原版灯具范围、光强与阴影选择。大型非 Nanite 标记队列偶尔走 UE 的逐页回退。相关实机证据为 Saved/RuntimeParity/main-58356626-graphics-stable/validation-005043/report.json。

独立 Win64 DX12 预览通过了 12 项实际运行验收，包括原版挂图的纸面和手机记录、图形设置、960×540 实际滚动、Scene4 反射和 SP7 双显示路径。独立冷启动读取并应用十一项已保存或固定平台的实际变量。包中的五个 FMOD 音库、原版门碎片十份数据、原版求助图三份图集输入与 Office 终端 36 份文档均通过 SHA-256 核对。预览和报告为 Saved/RuntimeParity/main-58356626-package-win64-native-graphics/。

SP7 的可选「别回头」在实际 DX12 客户端通过。视线离开触发退墙，尾砖逐块落位，释放门通往安静的短房间。真实灯具照明和碰撞通过 T 重启、Y 重置以及原版标准与紧凑两条路径回归。独立不锈钢推杆和侧边密封条已通过实际材质、0.08 秒闭合与门铰链动作验收。灰粒使用原版线性遮罩，并在 Unreal 单采样延迟渲染中保留原版 4× MSAA 的覆盖量。960×540 和 816×459 实测都绘制了 640 颗发射数据中的可见颗粒。前景遮挡范围内的颗粒全部消失，寿命结束后读回也归零。标准模式和「别回头」的实际输入均通过。灰粒 DX12 记录为 Saved/RuntimeParity/main-58356626-sp7-grit-source-coverage/report.json。五金及标准模式回归见 Saved/RuntimeParity/main-58356626-sp7-hardware-sp3-spiral/hardware-and-input-report.json。报告为 Saved/RuntimeParity/main-58356626-sp7-look-back-native/report.json。

SP3 的 Plate、V1、V2 路段和灯具分配通过独立 Win64 Editor 的原生碰撞与组件测试（NullRHI）。Unity 实际路线提供 15 个取样位置、六条物理视线、175 个碰撞体与 233 个网格绑定。在后续 DX12 Editor 中，机房斜坡、L 形折梯与原版螺旋梯通过实时碰撞和灯具回归。螺旋梯具有 120 个原版行走碰撞三角形，并验证玩家与 Relay 的不同阻挡。完整 SP3 路线仍在移植。DX12 记录为 Saved/RuntimeParity/main-58356626-sp7-hardware-sp3-spiral/spiral-report.json。报告为 Saved/RuntimeParity/main-58356626-sp3-v1-v2-lighting-native/report.json。

Unity 6000.6.3f1 在独立工程验证了 Assets、Packages 与 ProjectSettings 的 9,668 个输入均对应源 58356626，然后用 Windows DX12 从原版 Lookdev 拍下 Lobby、Shift、Office、Run 和 Exit 各两帧。该批画面来自编辑模式，作为美术参考保存。两引擎间的运行中灯光比较使用同位置、同视角和同曝光条件。原版参考见 Saved/RuntimeParity/main-58356626-unity-lookdev-exact-dx12/report.json。

破损门扇已在 1920×1080 的真实渲染客户端验证原版 L0、L1、L2、重载恢复和碰撞。TallP 已按 Unity 6000.6.3f1 从源模型核对尺寸与 LOD 阈值。两种受击方向保留夹丝玻璃材质。D1 的 192×192 原生遮罩读取中，8,284 个有效像素完整覆盖，缺口、重叠和线性色差均为零。报告为 Saved/RuntimeParity/main-58356626-door-leaf-tallp-and-pixels/report.json。接待区用实际点密度的 22 点环在 720p 与 1080p 通过取钥匙和遮挡验证。

上一个已发行 Win64 包实测 1080p DX12 标题、接待区和 Scene4 各 1,500 帧。跳过前 120 帧后的 p95 分别为 7.01、10.90 与 7.13 ms。每个独立冷启动出现一次 1 秒以上的起始帧。接待场景的原计时测试也暴露了平面投影使旧像素夹具失效，现有候选已在两种分辨率真实复验通过。原 CSV 与 GPU 时间见 Saved/RuntimeParity/main-58356626-native-release-frame-timing/report.json。

Unity 6000.6.3f1 与 Unreal 5.8.4 已在实际 DX12 运行中对照 1920×1080 标题五处取景。Lobby 的嵌灯位置已对齐 Unity 的单精度格点，标题相机采用原版手动曝光和各场景的体积权重。Lobby、Office、Run、RunTail 和 Waiting 的灯数为 11、12、4、4、11，五处显示亮度误差均下降。两段 Run 仍有材质和灯罩发光差异。隔离 Unity 采集仅关闭该会话的 Shader 优化，已回查所有输入的 Git blob。接待区的真实 1080p 触控流程回归通过。记录为 Saved/RuntimeParity/main-58356626-title-source-exposure/unity-vs-unreal.json 和 Saved/RuntimeParity/main-58356626-sp3-eastern-training-bowl/corrected-title-handoff/index.json。

SP3 高房间和主区的 Unity HDR 反射立方体已作为两个原生 TextureCube 保存。两份原版输入各含九级 Mip，原版读取与 Unreal 原生重新加载的六面坐标及有效 HDR 数据一致。SP3 相机穿越高房间时的原版背景反射切换与运行中局部盒探针需单独验收。原生资产报告为 Saved/RuntimeParity/main-58356626-native-grit-atlas-and-reflections/reflection-report.json。SP3 已有自己的原生 Editor 地图入口 Structures_SP3。完整候选以 1920×1080 DX12 通过全部 15 个原版停驻点的键盘、站立和视线验收。F7、下沉休息区和 F8 的碰撞路线另行通过。训练室原版瞬时镜头与实际落地位置均已记录，训练室低区和档案夹层 Relay 路线的连续碰撞仍在复验。记录为 Saved/RuntimeParity/main-58356626-sp3-full-route-grade/sp3-report.json。

SP3 的原版灯具强度已按实测的坎德拉比例迁移，独立相机采用原版固定曝光。九处取景均完成原生 DX12 复拍。采样中 F7 的全白裁剪从 50.49% 降至 0，F8 从 86.28% 降至 0。SP3 的 Level0 和 Tall 背景反射按玩家脚下位置切换，实际角色输入已通过；14 个局部探针的 HDR 源数据已从原版 Unity Play Mode 导出，正逐项绑定。两档 Far Shore 的实际移动、报警和两张原版 HDR 反射面核对通过。已验收的代码、独立 SP3 地图及生成材质合入映射工作树。实机报告为 Saved/RuntimeParity/main-58356626-scene-optics-photometry/report.json；曝光数据为同目录 photometry-display-comparison.json。

Scene4 的三个水面材质和两种焦散材质已修正 Win64 打包时的硬件光追采样。普通栅格路径仍按原有过滤采样，光追命中着色器使用显式 Mip。重新烘焙的实际 Cook 全程没有材质回退。打包记录为 Saved/RuntimeParity/main-58356626-water-cook-ray-compat/BuildCookRun.log。

独立 Win64 包补齐了 30 个已验证的 Unreal 生成资产，其中包括 SP7 灯具原生材质、Scene4 三组 HDR 立方体和三组平面水面。对同一个 Game 二进制逐项重跑后，标题五个取景、接待区交互、85% 内部渲染比例的灰尘像素、SP7 默认路线、1080p Scene4 两个反射取景均通过。五个音库、运行时字体和原生库随包校验。记录为 Saved/RuntimeParity/main-58356626-win64-generated-assets/report.json。

SP3 控制灯壳与透镜的实际网格上边界确认在原吊顶上方 20.5 mm。已按 Unity 原规则下移 21.5 mm，使透镜顶端低于吊顶 1 mm，发光点仍保留在原位置。实际导入的标准和 Tall 灯具通过边界及无碰撞断言，15 站 DX12 路线复验并拍到可见灯具。V4 的灯具状态已改用每帧时间增量。原生 GameMode 在相同 0.25 秒确认原版两盏故障灯的直射和透镜发光均为零，并通过各自首次闪亮帧。其他墙面亮度仍在对照。截图与验证保存在 Saved/RuntimeParity/main-58356626-sp3-ceiling-lenses。

14 个 Unity 局部 HDR 探针已用原生 TextureCube 导入。八个 256 像素探针各九级 Mip，六个 128 像素探针各八级 Mip，面方向和所有浮点通道逐位校验通过。导入入口和资产已纳入映射工作树。运行时逐接收者绑定单独验收，当前预览继续使用已验证的区域背景反射。原生导入记录为 Saved/RuntimeParity/main-58356626-light-leaves-local-probes/sp3-local-probes.log。 128 和 256 两组 Unreal 原生 Cube Array 也完成 DX12 命令行烘焙和重导入。两次保存的资产 SHA-256 一致，运行平台使用 RGBA32F 和完整的原版 Mip。记录为 Saved/RuntimeParity/main-58356626-native-frame-clock-and-view/sp3-array-repeat-import.json。

SP3 培训室和档案夹层的连续路线通过 Unreal 实际碰撞复验。培训室路径按原版家具边界绕行并登上六级出口楼梯。档案夹层对准实际门洞，用 2.05 m 的 Relay 胶囊验证净空。Dream Run 的七种原生地面角色已完成烘焙，长短两档均在 DX12 验证门、玩家移动、地面抬升、传送带和控制。Dream Run 的原版灯带光晕、三盏最近亮灯的阴影选择，以及按警报和玩家脚下位置切换的间接光和反射，均用真实客户端进行组件和状态验证。亮度和色调仍需同原版逐像素复核。两档路线复跑通过。另见 Saved/RuntimeParity/main-58356626-dream-run-optics/report.json。记录为 Saved/RuntimeParity/main-58356626-sp7-dream-run-combined/first-hardware-report.json。

Light Leaves 的 Living Side 原版采集已通过。真实 Unity 场景包含 1,974 个渲染对象、1,302 个夹具钉扎区间和 3,164 块原版墙砖，其中 1,511 块固定。原版隐藏的四处饰面及支撑关系已与移植逻辑逐项比对。 Light Leaves 现使用同一帧的玩家视野处理触发，避免上一帧的朝向使走廊提前显露。长短两档和减少闪烁模式均在 DX12 通过。Let Go 与 Living Head 的原版模型位置、无碰撞渲染和时序另行通过。记录为 Saved/RuntimeParity/main-58356626-native-frame-clock-and-view/live-report.json 和 Saved/RuntimeParity/main-58356626-sp3-ceiling-lenses/report.json。实际 Unreal 墙体接入另行验收。报告与对照为 Saved/RuntimeParity/main-58356626-sp7-living-side-source/source-report.json 和 native-differential.log。

标题五个同机位的运行中对照已重新拍摄。Run 两段的试验性色调降低了色偏，平均绝对亮度误差从 39.07 和 40.13 上升到 41.93 和 43.09，因此保留已验收的标题曝光和灯具设置。试验数据为 Saved/RuntimeParity/main-58356626-title-run-color-grade/dx12-matched/unity-vs-unreal.json。 单独调整 Run 灯带的单位换算后，两段上墙原版亮度 Y′ 为 157–166，现有 Unreal 为 120–126，试验值升到 220–223。该强度未加入默认预览。下一步用实测亮度校准原灯具，随后单独验证原版反射。记录为 Saved/RuntimeParity/main-58356626-title-run-direct-photometry/matched-photometry.json。

手机 HDR 合成已在真实 DX12 验收中通过 PQ 和 scRGB 两种输出。实体 HDR 显示器和系统交换链的验证仍待完成。Windows 已从实际映射工作树重编 UE 5.8.4 Editor，确认窗口加载 SP3，独立 Win64 包仍可运行已验收的战役和 SP7。实际 Editor 启动记录与包验收入口见 Saved/RuntimeParity/main-58356626-current-editor-preview/report.json。


UE 5.8.4 DX12 verified both Scene 4 layouts against the Unity WallBox sample captured at `25746aff`. Each route installs eight original WallBoxes and sixteen spot lights. At 14.5 metres the upper and lower lights reach 50% and 15.3% of their near intensity. Beyond 16 metres both spots are off and the lens and ceiling glow keep the authored lamp state. The source layout, optics and receiver assets match `ba1e6b10`. The reference and UE captures agree on relative falloff and the change during a power dip. Absolute direct illuminance across engines still needs calibration.

Unity 6000.6.3f1 at `ba1e6b10` exported the upper and lower station, 486 authored chunks across three seeds and two generation revisions, and 13 consecutive floors. The upper station export puts the brass O-bow and the white disc on the security ledge and changes station lamp (3,2) from Dim to Steady. The lower station export supplies the nickel-silver stair key and its long white fob. The first isolated DX12 key test passed with no warnings. The station broadcast decode also passed and reported missing FMOD banks in that isolated copy. The following integrated run includes the original banks and tests the dedicated door models and HUD against the new source.

The pinned `ba1e6b10` candidate passed 486 procedural chunks across two
generator revisions, 13 walkable floors, the real reception interaction and
the streamed breakable-window flow. Reception uses the new tall authored
E1/E2 leaves and hardware, the two original fobs and separate paper insert
finishes. The reception key occupies the home HUD slot alone or the second
slot above the stair key. At unlock it fades out over 0.15 seconds while the
stair key stays visible. The headless reception run exercised the actual trace,
five-second reading requirement, key consumption, two door locks and persistence
across streaming. Native DX12 verified the two-sided 0.46 mm wire in the
1.25 cm grid and the steady station fixture, along with the title TV's 0.60 s
shutoff. The station DX12 run emitted UE's VSM full-filter light-count warning,
also observed in a previous normal campaign entry.

Unity D3D11 confirmed sRGB encoding for the two replacement placard emission
textures and linear encoding for the base sheet. Both replacement masks
are tagged as emission inputs in the factory while preserving their original
import encoding. With the adjusted sampler, the combined material factory
passes all 461 profiles. The title-air and right-side handset complete
separate real DX12 checks. The phone's live scene-LUT inverse currently uses
a 3D tonemapping LUT with SDR sRGB desktop output. The working copy's Windows
HDR settings are preserved. On a test copy, an omitted Unreal display
setting inherited Windows HDR and selected the phone's fallback rather than
the SDR grade, so the SDR pixel comparison explicitly opts into SDR in
that test project's settings. The SDR live viewport gate passed, capturing
both the held 3D phone and the rightward sit-aside motion. The working
Win64 Editor opened this accepted source revision in
`Level0_CampaignPreview` with a process-local SDR launch setting and
loaded all five original Windows FMOD banks. The isolated
`FrontRooms Win64 Development` target also compiled and linked on UE
5.8.4. Cooking and packaging remain separate gates. Native HDR-display
parity is still open. Separate DX12 runs passed handset touch with
the real Windows game viewport and the reception's inspection read cue,
including the shared original printed art. Those changes are outside
this already-open preview. The integration run then verified the
reception's 30.5 cm VCT border, rubber base and wall rail on the original
assets, including a rendered first-person entry from seed 20656951. The
FMOD run read back the game's actual reading and pause buses from the
five Windows banks. Physical close-ups hold the broadcast, while
the phone reader preserves playback with the reading audio mix.

The later Win64 integration passed the complete borrowed title strip
handoff, reception and 13-floor commandlets. Its terminal shell survives
the original 1.2-second fade and one-by-one room disposal. When the
one-cell ring around the strip unloads, the station liner switches
to the data wall, and revisiting the entrance traces a solid wall at
the original 8 cm face. The same build passed the original FMOD station
broadcast check and both viewport touch flows. Windows reopened the
verified build in the real mapping Editor with the same asset packages.
A later isolated bake imported the station's authored double door and
business-hours plate. DX12 checked its original visible pieces, near/far
LOD, two plate positions and the solid data wall after return. The
opening commandlet also traced both individual locked leaves and
verified their first response and repeat guard. The isolated viewport
test opened a placard outside the centre aim, found an actual key on
the source's 22-point ring, and rejected it while an obstacle was
closer. This newer group is undergoing combined acceptance.

The reception VSM comparison reproduced the full-filter light-count
warning at 16 and cleared it at 32. In two matched renders, the stable
difference was under 0.11/255 average luminance and was concentrated near
the security desk feet and the adjacent floor. The preview uses the existing
VSM setting. The portable station audio comparison covered 14,520 desktop
and handheld path cases and matched the source within 0.00001 dB and 0.004 Hz.
The path adds four dB starting at 15 m on handhelds, with the original 600 Hz
cut-off floor. Actual FMOD output on handheld hardware is still unverified.

The PhoneCradle pilot ran all seven steps against the pinned `ba1e6b10`
bundle. It succeeded after waiting for the Win64 UBT lock held by a concurrent
build. The pilot script now uses UBT's wait option.

The previous Windows mapping verification used Unity 6000.6.3f1 at
25746afff7215058a14c85d45b912aa9634d74aa, verified against the fetched
origin/main. The local unreal-mapping branch advanced by fast-forward to
this revision. The main checkout was already at that revision. The sync
brought in all three existing main commits, including 62 design documents
and reference files that were still missing or outdated in the worktree.
It preserved 17 local Unreal implementation and tooling files that overlap
the upstream changes. There were no new commits or pushes.

A raw Git blob audit checked all 9,608 tracked files under Assets, Packages
and ProjectSettings. All 86 paths changed since f91d5bb7 match the source
revision, including all new lighting scripts, shaders and their .meta files.
The only byte difference in that tree is the tracked Unity Editor chunk
exporter used by the mapping. Additional mapping exporters and oracles are
Unity Editor tools. The gameplay/rendering changes in 25746aff itself are
the phone body, LCD and display shader. Use 0ae6d85e for the provenance of
the lights, station and module inputs that generated the earlier six
procedural fixtures and ambient probe.

UE 5.8.4 DX12 verifies gameplay wall occlusion, room tone, air scattering
and motes, title ambient light and office pendant rendering. The Windows
primary atlas now has the source's 256-row capacity. The DX12 campaign
test scene bound 89 primary lights across 576 occupied cells. An isolated
73-light test verified indices across three native solver batches and
confirmed ambient contribution and stable brightness changes after binding.
Full Structures material and fixture coverage, the phone LCD's
compositing and distant pixel behavior, and mobile/WebGL rendering parity
still require separate comparison.

The title's L03 fixtures use the imported housing and driven lens. The lens
hangs 1 mm below the ceiling by its imported bounds. The Office EXIT pendant
turns along the wall and keeps its emitter over the cell centre. The rendered
stair checks cover the walkable and C22 route fixtures. Runtime verification
for seed 20656951 matched the Floor 7 Desk station's nine Office light cells,
nine air cells, two steady lamps, six dim lamps and one off cell. Four reserved
stair cells have no map lighting. The 13-floor run compared 126,720 source
fields with zero mismatches.

Unreal's ordinary Surface materials now share Unity's base texture transform
and metre tile size across albedo, normal, mask and emission. World-projected
surfaces use the geometric frame. The native graphs convert authored sRGB
swatches to linear values and apply the two-scale wear, wall grime and damp
terms. A DX12 station-floor probe held pixels constant through a mesh UV
remap and verified the 1.2 m texture period. The title door's visible raster
sections resolve the authored veneer and walnut without the default shader
fallback. The factory binds the generated glow, soil and door leak card
materials to their 18 authored mesh slots. The title catalog bake checked
114 door and 205 vignette mesh renderer slots. It keeps the previous
runtime manifest if a visible embedded section has no material mapping.
The project waits for the visible material's shader and texture resources
in the Editor. DX12 readback confirmed original carpet and ceiling colors
without the editor checkerboard. All 22 focused checks passed in the
Windows mapping project.

Drywall detail and VCT wear now feed nine source materials before wetness.
DX12 readbacks verified distinct changes in base color, world normals and
roughness for the reception and Office walls and the reception floor.
Thirty-seven enabled door materials use the original linear RGBA wear masks
with their left, right or streamed metre rectangles. The four streamed masks
mirror U. Scene 4 water uses the original Turquoise absorption for every
horizontal water body. Two full material bakes reused the unchanged
128-frame niche caustic texture without rewriting it.

The 46 general PoolTile profiles now decode their authored data, specular,
normal and finish maps. DX12 tested five profiles across model and world
UVs, and the texture import retained the vertical clamp on all 42 source
trim maps. The Scene 4 map uses its own plain nosing material and stepped
ceramic profile. The native check matched the original positions, UVs and
normals for 2,300 triangles on route A and 2,016 on route B. The existing
step and slope collision and the water-contact tests passed for these routes.

Office furniture reads the original LOD thresholds and preserves the desk's
sockets and collision across visual changes. The Win64 Editor verified the
desk's 46 m LOD switch, 48.8 m cull and the half-second complementary fade.
The fade uses UE's scalar blue-noise texture.

The Win64 renderer also verified the ordinary Office columns against a generated
Unity layout. Each column has a 10 cm rubber cove projecting 6 mm on each
side. The Office bulkheads between columns are 35 cm deep and share their
wall finish. The native streaming check unloaded and rebuilt the wall cove
with the same triangle count and its original rubber material.

For Floor 1, seed 2554, the Windows Unity editor exported the original
runtime walls and fixtures from 25 streamed chunks following the room-2
title handoff. The independently generated UE world matched all 3,114
wall faces and all 853 fixture records, including pose, finish, extra
floor feeds and the single furniture-occluded device. Strict pod-lane
clearance uses the source arithmetic before storing the bay offsets as
floats. Twelve additional source Office layouts matched node order,
poses, sockets and colliders in the portable planner.

Five Unity FrameKit portal samples cover finished and renovated bays with
wall ends, open ends and a free post. DX12 checks matched the source mesh
profiles, normals, UVs and finishes. A standing player capsule collided
with the independent post and passed beside it. On seed 2554, chunk (20,-5),
the combined cove mesh had 2,176 triangles in each engine. Streaming
released the trim and its collision. Printed wall plates and their wall
now share a live cue texture and print clock through separate instances
of the original material. The actual outlet readback and stream checks
passed without a dynamic-parent warning.

On the independent Scene 4 A/B routes, the square panels and twin strips use
the `Troffer_Lens` coating with authored local metre UVs. The socketed L03
fixtures retain their own lens. Unity's HDR property-block color conversion
gives the blue off/on ratio about 0.001458. The rendered UE ratios were
0.001473 for the square and 0.001481 for the strip. Translating each whole
fixture preserved the texture phase in both engines. Route A contains 68
squares and 12 strips, and route B contains 56 squares and 12 strips.

The Assist tab's Captions option drives directional sound captions in the
campaign. In the Win64 client an FMOD window crack at 4 m drew a right-hand
caption. The original 22 m range gate suppressed a crack at 23 m. Pause held
the remaining time, and switching captions off emptied the queue. The English
and Simplified Chinese client screenshots used the same sound path.

Unity 6000.6.3f1 recorded 66 fully raised phone frames, including standing,
turning and the three-frame settling interval. The normal route used the opaque
2D LCD overlay over the physical handset throughout. In the UE DX12 client,
Space started the campaign and Tab raised and lowered the registered display.
The average green channel in the sampled field was 198.23 with the live
inverse tonemapping correction, 226.97 with it off and approximately 196.13
in the Unity capture. The test covers a desktop SDR output using UE's internal
HDR color grading LUT. External PQ and scRGB outputs still need device checks.

Scene 4's horizontal water uses both original desktop ripple loops, a
64-slice 512 px fine band and a 128-slice 128 px long band. The source
mip chains and 19 x 19 footprint table determine how much slope a
pixel resolves. In an offscreen UE 5.8.4 DX12 capture the same water
showed normal RMS 0.02515 at 1.04 mm/pixel and 0.00330 at 66.67 mm/pixel.
Native perceptual roughness increased from 0.11914 to 0.18528. Single
Layer Water uses the trace of the Unity covariance for its one roughness
input. The source's custom directional reflection lobe remains open.

The saved Scene 4 route walker produced a shallow-water step in cell
(14,42) and a reflected wave after 0.750 s. The gameplay test also
exercised reduced motion and switching route variants. The original
Unity contact rule and native port agreed on 25 emissions over 182
position reports. DX12 showed the wave on the originating and neighboring
registered sheets. An unregistered sheet and a sheet at the wrong height
had zero normal change across 6,400 pixels each. Above-water niche
radiance has a separate fixture and receiver test.

The native door damage graph uses the original RGBA onset and separate
normal on 36 stage materials. The actual imported veneer leaf showed
changes on both faces and zero change outside their source rectangles.
Runtime tests covered the four stages in Lobby, Office and BackOfHouse,
the intact body finish, handed replacement cassettes and restored damage
after streaming. Per-light detail micro-shadow remains open.

With the same source revision, UE rendered the original Office quarter-turn carpet
tiles, Level 0 broadloom seams, and both suspended ceilings. The Office desk and
filing cabinet retained their original relief and wear. Two instances of the
same mesh reproduced their individual finish at the same pivots when rendered
independently. The six Run B and stair masonry finishes use 0.40 m by 0.20 m
courses and 9.5 mm joints. DX12 measured mean roughness differences of 0.04085
on the stair block and 0.03176 on the Run B lower block with that detail on.
Both title pool surfaces use the original ripple clock. Each had 7,056 valid
normal samples and zero frame-to-frame change with camera motion disabled.

A new 13-floor campaign run matched 126,720 Unity fields on 243 chunks. It
also exercised the reception placard, physical key, both door locks, stair
travel, windows and title handoff. The phone D-pad follows Unity's map zoom,
list and reader directions, including the 350 ms initial delay and 120 ms
repeat. The pause menu freezes the four Unity FMOD buses. In UE the three
existing HumBed, AirBed and Fixture timelines all held at 0.000 s elapsed
during pause and advanced again on resume. These checks used the five
existing source banks.

The first candidate uses Unity commit `f91d5bb7aa02f5e46ea577de5ec88c4d73c8410a`
(Unity 6000.6.3f1, URP 17.6.0). The UE project and initial importer come from
`archive/branches/unreal-migration` at `e086bc89`. The Mac worktree currently
holds the earlier Unity snapshot `994a37f` in detached HEAD state. Its historical
contents are a separate snapshot from the source of this mapping run.
When switching the existing worktree, close its editors and keep its local
files. If Git reports a collision, move the conflicting local file to a
verified backup before retrying the switch. The existing worktree also has
numbered local FMOD bank and metadata copies under `Assets/StreamingAssets/FMOD/`.
Preserve those in a backup outside the Unity project before opening the editor.
The Git-based pilot exporter reads only the four committed cradle files.

For the first publish, run these commands from the Mac `FRONTROOMSSS`
worktree. The patch path points to the extracted mapping bundle.

```bash
git status --short --branch
git switch --no-overwrite-ignore -c unreal-mapping f91d5bb7aa02f5e46ea577de5ec88c4d73c8410a
git apply --check "/path/to/Frontrooms_Unreal_Integration.patch"
git apply "/path/to/Frontrooms_Unreal_Integration.patch"
```

Review the patch's file list and stage only those paths. The project owner
commits and publishes `unreal-mapping`. After publication, run the following
from the Windows clone to create its independent checkout.

```powershell
git fetch origin
git worktree add -b unreal-mapping ../Frontrooms3D-unreal origin/unreal-mapping
```

Keep any existing Windows validation edits in their original checkout while
creating the new worktree. Compare their diff with the published implementation.
Carry over only the missing changes, after checking them against this run's
Unity input and Unreal paths.

For later runs, fetch and merge the chosen Unity commit into
`unreal-mapping`. Record that exact Unity SHA in the export. Keep the chosen
input fixed for the duration of Windows validation. If `main` advances, use
the manifest's `files` and `unityVersion` to compare input revisions. Rerun
the affected checks for changes in source data, import code, settings or the
engine. A run in progress keeps its original revision and report.

源 58356626 的 Structures 大厅已在隔离 Win64 DX12 客户端验收。实际按键和踏板交互走通 SP3、Scene4 泳池和 SP7 并返回。SP2 的楼板、井洞和折返楼梯通过引擎碰撞测试，三层隔墙、栏杆和台步另有 53 条源规则逐项对拍。SP3 用 Unity 实际运行导出的 3,422 条接收记录核对 422 组 L03 灯具放置，其中 357 组灯壳和灯罩确认挂到各自的原版探针。实际 DX12 验证探针响应随真实遮挡变化，原有 SP3 路线也通过。验收对应隔离候选，见 Saved/RuntimeParity/main-58356626-structures-hub/report.json、main-58356626-sp2-collision-and-render-diagnostics/report.json 与 main-58356626-sp3-all-l03-ownership/report.json。

Windows 正式映射工程已构建 Win64 Editor，并以 Structures 大厅打开。1080p DX12 实测大厅按键与踏板连接 SP1、SP3、Scene4 泳池和 SP7，均可返回。SP1 由实际玩家输入验证原始鼠标增量、七十度视线限幅、取消和抵达。SP2 验证 66 个原版螺旋行走碰撞三角形、两侧 64 段护带和两个分体型限制。SP4 两条三层楼梯使用实际 Walker 通过。大厅、SP1 以及映射工程本身保留实际截图、模块哈希与四项报告，见 Saved/RuntimeParity/main-58356626-mapped-structures-gallery-preview/report.json。生成的地图、材质和运行数据延用既有 Git ignore。

隔离候选另外通过 SP4 三层板面的真实 Walker 行走，覆盖原版下沉区、B1/B7/B9、会议室与三楼东区，原有双楼梯复验通过。SP2 池区大厅对拍了 179 个原版盒碰撞和两条楼梯请求，实际引擎验证原拱门门洞与曲面上方遮挡、8.7 米吊顶和矩形采光口。拱廊第一次探测落在原版相邻分段的接缝，复验改在被比对分段的中心。完整板面和拱廊仍在隔离候选，记录见 Saved/RuntimeParity/main-58356626-sp4-full-plate-and-sp2-hall/。

正式映射工程的大厅 4 号入口已开放。SP4 办公区从大厅进入并返回，三层原版布局的 16 个停靠点、切换、复位和 Relay 体型通过实际 DX12，保留六个办公区和三个大厅流程取景。SP2 实际映射模块同时通过 F0 拱廊、井口、原厚度玻璃、办公室桥和设备层护栏。记录见 Saved/RuntimeParity/main-58356626-mapped-sp4-and-sp2-upper-preview/report.json。SP5 已在隔离 DX12 的实际 Walker 验证目标门、断电与复供电、检查点和返回大厅保存门状态，原版灯具接入正在进行；记录见 Saved/RuntimeParity/main-58356626-sp5-dry-and-sp2-upper/report.json。

隔离 Win64 DX12 工程用固定源 58356626 验证了 SP2 十个可走动的停靠点、22 盏 Office L03、53 盏 Level 0 L03、玻璃砖下侧的原版灯，以及 B3 折返楼梯和 F3 原装护栏。四份 1080p 取景显示 Level 0 局部墙面过曝，作为原生光影调整基线。SP5 已用真实 33 个发光位置、18 组应急灯模型、原版卸货臂灯和壁包检验开门、断路及复电。SP6 胶囊保持直立，镜头独立俯仰，实测 Relay 高 205 厘米、半径 30 厘米、眼高 162 厘米，原先两个体型限制和两条楼梯路线通过。验收记录见 Saved/RuntimeParity/main-58356626-sp2-sp5-sp6-fixture-validation/report.json。正式 Windows 映射工程已重新构建并打开 Structures 大厅，Play 后的 2 号、5 号分别进入 SP2 干区和 SP5 Run，两处均可按 0 返回。SP2 接入下层 47 个与大圆梯 15 个原版光源、F1 网栏、F3 720 块玻璃砖，保留十个原版停靠点。SP5 补齐共享的白色和红色灯条材质后，实际查验 33 个发光位置和开门、断路及复电。三项实机证据和可见窗口的装载日志见 Saved/RuntimeParity/main-58356626-mapped-well-and-run-verified/report.json。SP6 的原走廊、Beach、Island、Weir 到 DomeGallery 连通路线也通过了隔离 DX12 实际步行，见 Saved/RuntimeParity/main-58356626-sp2-lower-sp6-contiguous-routes/report.json。正式工程的 6 号入口现已接入 SP6 原版干区路线与 D4 穹顶，14 盏壁灯、8 盏跟随补光和 23 个独立光源以实机验证。穹顶的 L 键可按原版行为切换 A/B，天窗灯和楼梯灯的共享状态经过实测。8 号入口进入 KIT 两个展厅，保留六个停靠点、六档台阶、独立 12 级楼梯、73 盏灯、原标牌、网格、量尺和瓷砖墙脚等干区构件。实测 KIT 视角可读出中文说明，瓷砖厅顶面局部高光过曝，留给 UE 原生光影线校准。SP2 同版加入两间种子办公家具、F2 桥栏五金、F1 Relay 标尺与网栏法线对齐。九个入口与实际可见 Editor 状态见 Saved/RuntimeParity/main-58356626-mapped-nine-districts-preview/report.json。

隔离工程继续验收了 SP6 C8 的原版东拱门、覆盖池检修地板、三处开孔、98 个原版碰撞体及第 10 个停靠点。实际玩家走进干区，复查主路线可通行。SP4 E5b 的原版交替屏风通道、天窗模块、六张取景与已有停靠流程均有实机记录。C8 与 SP4 的当前增量见 Saved/RuntimeParity/main-58356626-sp6-c8-and-original-sp4-aisles/report.json，天窗与屏风单项见 Saved/RuntimeParity/main-58356626-sp4-original-laylight-and-e5b/report.json。

UE 5.8.4 Windows 映射工作树已用 2472238a 重新构建并打开 Structures 大厅。正式工程七项专项通过，两组原生实际按键测试覆盖全部九个入口。大厅汇总测试后来修正为核对原有 22 盏与新增 14 盏，并在最新构建中通过。4 号 SP4 接入四组下沉工位、44 块原隔板、52 根立柱、20 块天窗灯罩、12 盏天窗灯和交替屏风，保留 16 个原站点。6 号 SP6 接入 C8 东拱干区和 Casbah。实际输入走过原版台阶、桥与平台，第 9 及第 10 停靠点均可切换。Casbah 保留原版 14 个干区光源。第 8 停靠点的原路径需要涉水 1.17 米，水体内容暂缓。第 7 停靠点保留从干脚位置看原洞口的取向。大厅 C 键体型跨区延续，包含 SP7 与既有泳池路线，实际通过两处旋梯限制和净空复查。正式可见预览、实机取景与日志见 Saved/RuntimeParity/main-2472238a-mapped-structures-continuous/report.json。隔离九项报告见 Saved/RuntimeParity/main-2472238a-sp6-casbah-dry/report.json。

SP4 从 F2 俯看工位时出现 Unreal 非 Nanite 虚拟阴影图标记队列溢出提示。对应取景和引擎日志保留为原生光影视觉线的诊断。此前源 58356626 的 Win64 游戏目标通过编译，记录在 Saved/RuntimeParity/main-58356626-win64-game-after-nine-districts/report.json。新版独立游戏验证使用 2472238a 的目标重新构建。

源 2472238a 的十个门框、门叶和替换件 FBX 在独立 Unreal 5.8.4 工程完成导入及重导入，生成 108 个可重复定位的原生网格包。实际读取的逐 LOD 网格节、位置、切线、法线、UV0、三角面和原材质槽完全一致。生成包字节随重导入改变。新门专用损伤图、原 sidecar 与工程内碰撞需对应实际使用方验收。见 Saved/RuntimeParity/main-2472238a-door-assets/fbx-report.json 和 geometry-report.json。
隔离 UE 5.8.4 候选在 2472238a 下通过 11 项实机检查。标题正常就绪时实际提交两次门体预热。从 Space 到战役接管保留同一个 25 区块对象和原版地图种子，随后实际响应 W。普通门更新手推、身体推门和 Relay 的曲线，真实固定种子慢推和接待区触控回归通过。Relay 被抓测试验证真实拾取、冻结统计和重试恢复的运行时数据，UI 线使用该接口。SP4 补齐三处中庭墙面、七段原楼板封边及两组抬高工位。源规则碰撞复验与六处 DX12 取景通过，坑底取景原先裸露的黑色区域显示实际墙面及灯光。候选实机见 Saved/RuntimeParity/main-2472238a-doors-title-and-upper-office-fixed-seed/report.json。独立 Win64 Development 已重新构建、Cook 并归档两个 IoStore 容器，包内 EXE 的 SHA-256 与实际编译产物一致。独立 Game 在 DX12 真实通过两次门体预热、Space 接管同一 25 区块的开场区和 W 行走，机器可读报告记 1 项成功和 0 项失败。引擎 HTML 模板在该归档中缺席，验收使用正常生成的 JSON。独立包记录见 Saved/RuntimeParity/main-2472238a-native-title-win64/report.json。
最新正式 Windows 映射工程重新构建并以 Structures 大厅打开，42 项安装输入都核对了各自散列。七项实机验收通过，覆盖九入口、SP4 原版完整中庭及坑底替身、真实标题 Space 接管、接待区读图及钥匙、Relay 被抓统计和四阶段接待门卡匣。四档棕钢损伤材质和原生 LOD 遮罩完成两次定向烘焙。实机同时验证 frame 在 D2／TORN 才替换，其棕钢与黑塑料沿用原来源。正式日志和 13 张 1080p 取景见 Saved/RuntimeParity/main-2472238a-mapped-door-title-and-office/report.json。
Unity 6000.6.3f1 从 2472238a 重新导出了两个 13 层对照。Unreal 实际跨层测试分别核对了混合路线种子 20656951 与先走 C22 门厅的种子 20656953。原版远门受玩家胶囊阻挡时冻结当前动作，到位闭合才落闩，两条原版钢扶手按挂点显示。手机抬起不足 72% 时的键鼠与手柄按键在实际客户端复验，达到阈值后正常切页、读档和返回，触摸独立规则走既有回归。SP5 两个原版 Relay 替身通过笼边遮挡、坡道支撑、实体碰撞和两个原观察站的 1080p 取景，目标门和断电实测复验通过。该批隔离记录见 Saved/RuntimeParity/main-2472238a-stair-transition-phone-and-c22-verified/report.json，Unity 原始输入见对应 main-2472238a-thirteen-floors-unity/report.json。

正式映射工程按隔离验收结果重新构建 22 个输入，七项专门测试与两个 13 层路径对照均通过。编辑器重新打开 Structures 大厅，可用 5 进入 SP5 的笼区与坡道。两处 1080p 画面、Unity 输入、原生日志及正式窗口启动记录见 Saved/RuntimeParity/main-2472238a-mapped-stair-and-phone/report.json。

Unity 6000.6.3f1 使用 NotoSansSC-Bold 采集了 SP5 吊牌标题的原生排列。35 像素的 13 个字形合计推进 396 像素。按原版 63 毫米字号换算为 0.7128 米。背板标题按原规则向右移动 0.217400014 米。实际 DX12 视口看到了正反两面的原版字样。用 W 沿坡道前进再回望可确认背板朝向、字距和原版位移。落地说明牌按原版 NEW 和 TODAY 两种行宽与高度排版，隔离版通过 90 厘米实际近读取景。背面吊牌和说明牌近读中仍能看到非 Nanite 虚拟阴影图标记溢出提示，保留原截图与日志供光影工作线复查。Unity 字宽记录为 Saved/RuntimeParity/main-2472238a-sp5-blade-type-oracle/blade-advances.txt。落地牌验收记录见 Saved/RuntimeParity/main-2472238a-sp5-full-placard/report.json。

对照正式工程的原门包后确认 46 个门框及门叶的最新渲染内容有变化，其中 38 个修改实际几何，另 8 个钢框更新与原 FBX 法线变化一致。62 个渲染一致的原包保持原字节。新导入保存了 189 个原生材质槽引用，重新读取验证覆盖 108 个包、285 个槽和 33 个挂点。正式网格构建选项、各级 LOD、材质 UV0 和既有碰撞契约均保持。Unity FBX 只含 UV0。因此实际差异中 UV1 的变化来自 UE 重新生成光照图。验收和两个 13 层路径实测见 Saved/RuntimeParity/main-2472238a-formal-door-fbx-preserve/asset-verification.json 和 play/report.json。

UE 5.8.4 正式映射工程按散列安装 93 个输入并打开 Structures 大厅。新内容包含开场的两块原版固定护板、五个原版楼梯护栏、A75 插座和 SP7 第 22 项侧廊。A75 步行楼梯的实体随场景重定位，之后才注册为可充电目标。C22 前室创建时即可充电。隔离测试用正常取充电器和使用动作验证，原版导管、插座面和变压器姿态已校准。SP7 第 22 项侧廊复验了 3,164 块砖、1,302 个固定区间和隐藏承托碰撞。正式启动记录见 Saved/RuntimeParity/main-2472238a-mapped-fbx-stair-sp5-and-sp7/preview.json。

本次正式开场 Lobby 在真实 1920×1080 DX12 视口可见墙纸、嵌灯、地面与完整门框，32,400 处像素采样中没有高饱和洋红色。记录与取景见 Saved/RuntimeParity/main-2472238a-mapped-fbx-stair-sp5-and-sp7/campaign-title-background/report.json。

正式验收共 13 项通过。新大厅窗口保持可用，正式回归涵盖开场护板与 Space 交接、SP5 吊牌视口和测量切换、SP7 第 22 项侧廊、原版护栏和 A75、门框门叶破损与重载、接待区读图及取钥匙。两个实际 13 层路线分别从 20656951 和 20656953 运行。正式报告见 Saved/RuntimeParity/main-2472238a-mapped-fbx-stair-sp5-and-sp7/report.json。该版 Win64 Development 已从正式工程构建和 Cook，生成两个 IoStore 容器。真实 DX12 从包内验收了开场 Space 接管、SP5 双面吊牌与 SP7 第 22 项侧廊。包内五个 FMOD 音库与原版 SHA-256 一致并由实际游戏加载。正式 Editor 另核对了 95 个原版事件的 3D 与单次播放属性、监听者、三个全局参数及暂停总线。报告见 Saved/RuntimeParity/main-2472238a-fbx-gallery-current-win64/report.json 和 Saved/RuntimeParity/main-2472238a-mapped-sp5-placard-stair-plates-and-sp7/authored-fmod-events/report.json。

后续正式工程安装 104 个已校验输入并重新打开 Structures 大厅。SP5 的说明牌在真实 90 厘米视口通过，楼梯远门的英中两套在实际铰链与无碰撞检查中通过。SP7 第 22 至 24 项各有正式 DX12 记录，第 24 项对照 4,329 个原 C# 相机时序采样。两条 13 层完整路线再次通过。唯一未通过的用例是在标题前进较远才按 Space 的一次开场。程序正常进入战役，但当时重建了关卡。日志显示预建的 24 米覆盖与约 48 米的真实回溯范围不一致，实际出生点位于预建范围内的相邻区块。见 Saved/RuntimeParity/main-2472238a-mapped-sp5-placard-stair-plates-and-sp7/report.json。

带目的楼层文字的动态 EXIT 门牌已在隔离 Unreal 工程验证挂在真实门铰链、步行楼梯回层封门与 C22 封门。英语和简体中文的真实原生纹理像素检查通过。10 种语言的 300 张生成贴图此前与原版 C# 对照，100 组样本逐字节一致。修正后的真实 DX12 夹具从普通标题进入 C22，在实际北门距玩家约 206 厘米的位置拍下了原版门牌。取景为 Saved/RuntimeParity/main-2472238a-r18-closet-and-c22-viewport/actual-c22-or-far-door-campaign/frames/campaign-c22-north-plate.png，画面仍提示非 Nanite 虚拟阴影图标记队列溢出。

后续正式工程安装 90 个已校验输入并启动 Structures 大厅。隔离 DX12 复验了正常启动和延迟按 Space，后者复用同一个走廊对象，保留重叠区块的原有对象，并按正常流送补齐新一圈。预建跨度按 Unity 的 20 行设为 60 米。SP7 的本地 F 实际通过启用、禁用和返回展厅，保留原版全局与本地设置的合并规则。

同一批隔离客户端中，SP5 的 NEW／TODAY 门厅杂物间使用各自的原版说明牌、道具、尺寸和碰撞。SP7 第 25 项分别跑通 42 米与 36 米走廊，并实测退墙时的视野展开与距门恢复。原 C# 12,165 帧对照的最大视野差为 0°。正式窗口见 Saved/RuntimeParity/main-2472238a-mapped-title-exit-and-gallery/preview.json。 正式映射工程的 15 项回归已通过，涵盖两种启动时机、SP5 两档、SP7 本地 F 与第 24／25 项、英中动态楼梯出口牌、C22 实际取景和两条 13 层路线。Structures 大厅已保持打开。正式回归见 Saved/RuntimeParity/main-2472238a-mapped-title-exit-and-gallery/report.json。独立验收见 Saved/RuntimeParity/main-2472238a-title-late-reuse-and-local-f/runtime-verified/report.json 和 Saved/RuntimeParity/main-2472238a-r18-closet-and-c22-viewport/report.json。

Unity 6000.6.3f1 已为 20656951 与 20656953 分别导出 60 层的实际源规划结果。两条路线的前 13 层与已经通过的输入逐字段相同，20656953 保留首层 C22。原版的 60 层数据见 Saved/RuntimeParity/main-2472238a-sixty-floors-unity/report.json。 同一正式 UE 5.8.4 构建已通过这两条 60 层路线。每层核对原版种子、出口及接待区布局，实测上下行门锁、碰撞、重定位、充电器保留和 Relay 到达延迟。每条路线附带 126,720 个地图字段对照，差异均为 0。正式运行记录见 Saved/RuntimeParity/main-2472238a-sixty-floors-unreal/report.json。 两条路线随后在同一 Win64 Editor 模块完成 200 层，覆盖首层正常楼梯与首层 C22。原版前 60 层输入保持逐字段一致。到达第 200 层时，20656951 的楼层种子为 1672787970，20656953 的楼层种子和站点散列也已核对原版。原版记录见 Saved/RuntimeParity/main-2472238a-two-hundred-floors-unity/report.json，Unreal 记录见 Saved/RuntimeParity/main-2472238a-two-hundred-floors-unreal/report.json。

这批正式版重新构建、Cook 并通过 Win64 Development 包验收。包内实测延迟按 Space 后复用预建、SP5 双面吊牌与 TODAY 杂物间、SP7 本地 F 和短廊第 25 项。动态楼梯牌的十种语言原字形数据随包并逐文件核对。包内五个 FMOD 音库逐字节与原版一致，并由实际游戏加载。原音库校验见 Saved/RuntimeParity/main-2472238a-title-exits-r18-win64/original-fmod-banks.json。其报告见 Saved/RuntimeParity/main-2472238a-title-exits-r18-win64/report.json。

后续隔离 UE 通过九项玩法。手机从两个实际战役种子进入，处于相机背后或被实体挡住时保持空记录，面向真实关闭的出口才标记原单元格。充电接入、两秒嗡声和低电提示经过真实 Relay 听觉图，验证原听距和楼梯隔绝。SP5 按分号重建杂物间和装卸道具，保持脚点、视角、测量和 Relay 体型。SP7 的长短走廊都通过同一关卡内的 X／Shift+X 双向切换，保持各做法的选项和本地 F。SP5 千斤顶探针移到原碰撞盒中心后，测试在无生产改动下通过。九项记录见 Saved/RuntimeParity/main-2472238a-sp5-sp7-switch-and-phone/qualified.json。 同批 28 个输入已安装到正式工程并重开 Structures 大厅。两个实际种子、原版电话声学、两个实体切换及两条 13 层路线的 11 项正式测试通过。正式 Editor 同版重新验证 95 个原 FMOD 事件。见 Saved/RuntimeParity/main-2472238a-mapped-sp5-sp7-switch-and-phone/report.json 及该目录下 authored-fmod-events/report.json。

动态楼梯出口的字形、底图和遮罩由现有素材管线的 stair-exit-content 步骤从已固定的 Unity 源生成。最初的 51 个输出按 SHA-256 与正式运行版完全一致，重复执行无需改写文件。同一步骤现在还生成楼层编号牌和 EXIT 门上的楼梯字母牌，三块牌子、十种语言共 150 个图文文件，外加一份清单。原有的 50 个图文文件里，巴西葡萄牙语 EXIT 门牌的三张图随 Unity 主线改了措辞，其余逐字节不变。它们继续使用 RuntimeData 忽略规则。清单和记录见 Saved/RuntimeParity/main-2472238a-stair-exit-content-pipeline/report.json。

正式工作树随后通过两轮原游戏流程复验。接待台和楼层钥匙使用各自原模型，拿到钥匙时先保留原互动和 Relay 通知，0.25 秒提交收取反馈，0.75 秒交给现有 HUD，0.95 秒结束。原版在视角 30° 内最多 6° 的俯仰辅助通过 Windows 实际 E 和鼠标输入验收，主动转视角会结束剩余辅助。测试同时核对真实 Relay 破门只计一次、被抓时冻结结果、同帧换层更新楼层，以及保留累计计数。

SP3 的原版机房恢复了 36 个设备和家具实例、27 个固体碰撞及按原锚点放置的 4 个卷盘；从原门口能走上 30 厘米架高地板并进入机柜间。V1 楼板下的四件原家具和 V2 原 Relay 已在上层视口、真实碰撞和既有护栏一起复验。SP4 西画廊和 B9 南坡的 13 扇隔板使用原模型及独立碰撞。SP5 原版 TODAY 干区的储物笼、卷帘门、防火门和装卸道具跟随原按键切换。SP7 返回展厅保持做法、选项和本地 F，导轨发射逻辑与 HAUL 三行实测了触发延迟、墙体运动及走近后直滑。

两份正式报告分别见 Saved/RuntimeParity/main-2472238a-mapped-original-keys-and-dry-areas/report.json 和 Saved/RuntimeParity/main-2472238a-mapped-floor-key-sp3-and-haul/report.json。两版均走完两个固定种子的 200 层路线。后者另对照原样字形在两个有效 Unity 源版本中的读取输出，并保持 Structures 大厅开启。SP3 实际 1920 × 1080 取景见同目录 actual-sp3-computer-cold-aisle 和 actual-sp3-original-v1-v2-furniture。

下一正式版本的 SP1 带回原值守凳、调度台、规则板和大厅静态 Relay，经实测保持原滑行。干塔恢复四圈共 48 级，以真实按键走到原 +9 米出口。SP7 的 B、H、L 保留原输入顺序与复位时机，释放厅 E 返回入口时保留门开角、退墙终点和正在进行的警报。正式报告的七项专项与两次 200 层验收见 Saved/RuntimeParity/main-2472238a-mapped-sp1-tower-and-sp7-controls/report.json。

隔离版增加了 SP1 西侧原承重墙、行走拱与观察洞。走过西拱后站位、真实通路和门洞碰撞通过。共用的 SP1 原米制 UV 已按项目既有原生材质约定上传 V。SP7 的 V 重现四个静态长度和两段退墙长度。六档独立门、警报、碰撞与实际按键循环都通过，跨展厅继续保留原选择。记录见 Saved/RuntimeParity/main-2472238a-sp1-spine-and-sp7-lengths/report.json。

正式 Editor 在 Structures 大厅装入经隔离验证的 SP1 西拱和东庭、SP6 B4-M 盘梯和 Casbah、SP7 六档长度和入口。SP1 东庭三段原砖栏、五组阶梯和两侧 +2.4 米台面保持原走位；西拱与干塔继续可通。SP6 B4-M 从原梯进入 A5，用真实胶囊通过，Casbah 干区保留原连接。SP7 按 O 切换正门，以真实胶囊通过开启门洞，报警距离在实机复验。隔离报告见 Saved/RuntimeParity/main-2472238a-east-court-b4m-and-sp7-entrance/report.json。同一正式二进制通过 11 项专项和两条原版种子的 200 层路线。Relay 复验包含 SafeDoor、追逐实机取景和被抓后完整重试换图。首次启动参数未命中两个 Relay 界面测试的前置条件，保留原记录。修正起始地图和固定重试选项后，同一个模块文件通过。正式报告见 Saved/RuntimeParity/main-2472238a-mapped-sp1-sp6-and-sp7-entrance/report.json。

正式 Editor 新版恢复了 SP7 七个停靠点与 R／方括号操作，真实按键越过原入口 Relay，并确认脚部严格低于地面 3 米后回入口，保留警报和已落座墙体。战役用原 E1 和 EXIT 实测慢速静默、离门再走近时响一次、两扇门保持闭锁。手机记录两侧的锁门格和实际 EXIT，同格多个图标移位绘制时仍使用登记格的房间颜色。八项专项、两条原版 200 层路线及可见预览见 Saved/RuntimeParity/main-2472238a-mapped-sp7-stops-and-lock-contacts/report.json。

正式版展区可用主键盘与数字小键盘直达，SP3 的 R 回到当前观察点。SP4 工位与 F1 窗在玩家原地按分号切换，连续玻璃与三格窗共用同一 12 毫米碰撞。项目移除默认分号调试相机绑定，修正后在真实玩家视角拍摄两档。SP1 上层根据档位切换钢凳、CRT、告示板与原模型，共用原凳和层板碰撞。SP7 默认长短两档和显式 Living Side 均复验原 +10° 视野变化。八项专项、两条 200 层路线、当前正式窗口和取景见 Saved/RuntimeParity/main-2472238a-mapped-office-guard-and-gallery-keys/report.json；首次 F1 取景偏移与 SP1 外层少计一张截图的证据仍保留。

隔离版 SP6 D4 的两档穹顶、竖井及顶盖经过原版模型、槽和同一接触面检查。SP2 在真键盘输入下完成成人胶囊连续上行与下行，并在两端以原 Relay 体型复验限制；同帧数字和站点优先级也通过。D4 两档取景仍可见顶部过曝。在同一组 1080p 取景中，每隔四像素采样，三个色道均达到 248 的像素占 TODAY 的 23.8% 和 NEW 的 33.7%，供原生光影线核对。几何和行为证据见 Saved/RuntimeParity/main-2472238a-sp6-dome-assets-and-sp2-stairs/report.json。
B1 两种楼梯到达均装上原版疏散图。实际从 C22 前室和可走楼梯进入，均在墙上找到原框，读满一秒记录图纸，累计五秒解锁手机地图。English 首次读图把该原纹理由 7 级驻留 mip 补齐到 13 级，简体中文图集用实际 GPU 像素对照。原镜片恢复单面预乘透明，近读背板遮住场景眩光。原 20 种图面和 36 张语言图集按提交 2472238a 生成。第 59 层的 Phase 0 原版没有值守站，B10+ 的印刷编号与手机实际楼层分别保留。正式 B1 两张 1080p 近读图与六项专项、两条 200 层路径见 Saved/RuntimeParity/main-2472238a-mapped-b1-paper-and-dry-stairs/report.json。独立的 B2 与 B10+ 色图、发光图共 15 个 GPU 像素对照见 Saved/RuntimeParity/main-2472238a-real-b1-transition-atlas-proof/atlas-pixel-report.json。B1 取景仍记录现有的 VSM 非 Nanite 队列溢出警告。

SP2 原 B4-L 两档螺旋梯共用成人实体路线及两端 Relay 限制，F3 TODAY 复原原发光玻璃盒与 13 根钢格，NEW 沿用原镜面玻璃砖布局，两档实际脚点共用承托。SP6 D4 和 B4-M 的原模型可用同一键在 TODAY／NEW 切换。B4-M 从原起点实际走上 A5，核对两档独立外观及同一接触面。默认资产流水线按原版参数生成 F3 材质，首次生成与重复烘焙后的原生包哈希一致。记录见 Saved/RuntimeParity/main-2472238a-mapped-b1-paper-and-dry-stairs/default-f3-pipeline.json 及 Saved/RuntimeParity/main-2472238a-sp6-b4m-and-charger-live-aim/report.json。

战役普通 F1 门接入两侧的原版窥视。E 把镜头移到玻璃前 10 厘米，玩家胶囊留在原来的位置，关门时门扇仍阻挡实体射线。进入后世界继续运行，玩家与 Relay 分别沿各自原可见性规则计算。实际 E 与退出按键复验返回，另一侧设为真实锁定后复验探视和门锁。C22 与正常楼梯两条 B1 路线都可用原充电器卡槽和三点镜头拾取、关闭并归档，手机按实际原房间登记。正式模块的四项 DX12 专项、两条 200 层路径以及可见 Structures 预览见 Saved/RuntimeParity/main-2472238a-mapped-f1-peek-and-station-charger/report.json。旧充电验收在读卡暂停时按普通手机交互可用性等待，改为观察实际镜头与卡片后通过，原日志仍保留。

普通玻璃窗接入原版按住 E 的近身镜头。真实输入按住时利用扫掠站到窗前 55 厘米，松键退回并保留原裂纹进度。相机动效关闭时保留原地和持键期间的移动锁，继续按住可实际破碎。独立验收配置曾让工程默认 DLL 的输出路径随用户配置切换，修正后重新调用同一原版 ABI。原碎片网格、动态碎片与实际破窗均通过。独立记录见 Saved/RuntimeParity/main-2472238a-ordinary-window-with-native-fracture/report.json。

Relay 活跃锁定或追逐时，站图、楼梯墙图和相应读图入口使用原版威胁判定。实际 B1 的 E 与触控读图均在威胁期间拒绝进入，解除后可继续，普通 F1 探视保持原版开启条件。原 C# 与原生判定的 24 项输入轨迹逐一一致。SP2 干甲板的 NEW 恢复两枚原地漏，在实机材料槽、基色取景、十条支承射线和角色双向扫掠中通过，TODAY 复现原无地漏甲板。标准验收、两组 200 层源对照和正式窗口见 Saved/RuntimeParity/main-2472238a-mapped-real-windows-and-dry-deck/report.json。原版地漏支承报表和隔离取景见 Saved/RuntimeParity/main-2472238a-ordinary-window-and-deck-drains/。

B1 实体近读接回原版镜头。E 首先靠近真实挂墙图纸，经过 0.25 秒后可以用原鼠标输入切入高清全图，再回到同次近读。退出立即恢复世界时钟和输入，按原读龄写入手机。镜头在普通、减半与关闭动效档分别回位，遵循原 0.30 秒重读窗口。暂停只冻结游戏，实体阅读的渲染历史继续更新并在退出后恢复原状态。英中两条路线重新取景，墙面版和全图版均可读。测试对照退出过程当前玩家基础相机，因为重新进入运算后胶囊和眼位可随有效世界步进移动。默认帧率有一轮未采到 C22 中间帧。用同一个正式模块固定 60 帧补测，实际采到离实时眼位 67.432 厘米的中间帧，之后返回实时眼位。原始日志仍保留。镜头证据见 Saved/RuntimeParity/main-2472238a-b1-native-camera-history/report.json、Saved/RuntimeParity/main-2472238a-b1-return-live-eye-regression/report.json 和正式目录的 c22-verification-retry/report.json。

手机到达下层时在来路门的房间侧登记真实楼梯标记。原 C22 单格前室与两格可步行楼梯分别按实体门坐标复验，正确保留上一层 EXIT 便签的划销事件，Level 0 开场没有来路标记。SP1 主厅八盏和连通厅两盏恢复原 NEW P1-A 灯壳、镜片及槽绑定，以及原 TODAY 不锈钢灯盒。实机校验十对原位置、两处视图内各档的实物深度轮廓与轮廓之外背景，并核对现有 26 个光源。正式八项、两组 200 层源对照和可见 Editor 见 Saved/RuntimeParity/main-2472238a-mapped-landing-and-wall-fixtures/report.json。

SP1 新档接入原版 Home 掉电和重燃。真实键盘验证十盏线路灯降到 15% 暖光，重燃后逐步升回原态。第 1 盏的自然故障和第 6 盏恒定 60% 来自原版同一 HID 模型。三处干区天花接收面随第 4、9、10 盏灯，共同切换石英和回升，原放置和材质采用 Unity 实测点位。TODAY 恢复旧灯盒的源表现，同区分号重建保留仍有效的掉电时刻。Home 的隔离实机和 Unity 36 个时序样本见 Saved/RuntimeParity/main-2472238a-sp1-home-original-dip/report.json 和 pinned-unity-36-samples.log。

B1 手持转录沿原版 TEXT 控件切换。Win64 手持模拟使用真实触控，复验简中标题、正文、暗处磷光行、全图暂时隐藏与返回保留。新读图默认关闭。文字按钮按当前语言使用对应现成字体，消除了原始简中字形告警。桌面近读维持原键位。正式七项、两条 200 层源对照和当前窗口见 Saved/RuntimeParity/main-2472238a-mapped-handheld-and-sp1-mains/report.json。独立中文取景见 Saved/RuntimeParity/main-2472238a-touch-localization-and-return-sampling/touch-ready-chinese-text-chip-and-transcript/frames/landing-b1-handheld-transcript.png。

SP1 的 L 与 N 已接入原版昼夜切换。25 个大厅光源在夜间为日间的 20%，12 个原 SL-A 点光按夜间状态开启。补齐六个原网格灯发光点和三个补光，逐个核过 Unity 源坐标。原 26 盏聚光灯和新增九盏在同一正式工程注册。真实往返大厅复验时，东庭面层和碰撞附着于同一静态场景根，首次隔离回归中出现的挂接警告已消除。

SP2 和 SP6 的 Home 进入原版 0.60 供电、15% 石英灯、约 8 秒重燃和 24 秒预热。SP2 保留原 12 盏干区壁灯及原有主灯驱动的补光。SP6 的真实展区测试逐盏核对了 21 盏 P1-A 和 15 盏干区补光，穹顶 B 独立运行，回到 A 显示原来仍在恢复的壁灯。原版 HID 灯弧恢复为 1.000000，最后发布的 0.998614 在 Unity 0.004 的写回阈值内。同图 TODAY／NEW 切换保存仍有效的供电期限。正式大厅的句点键接入原版 Game／Steady 并在实际展区间保留偏好。

以上覆盖九项原生验收。正式 UE 5.8.4 重新构建并打开 Structures 大厅，复验地形挂接、灯态、真实战役 Space 接管和两条各 200 层的源地图。证据见 Saved/RuntimeParity/main-2472238a-gallery-dry-light-controls-native-accepted/report.json 和 Saved/RuntimeParity/main-2472238a-mapped-gallery-light-controls/report.json。隔离验收使用自正式映射工程复制的独立目录，光影实验使用自己的工程副本。水体游戏内容继续暂缓。

干区灯态跨地图以 Unreal 游戏会话保存。SP1、SP2、SP6 的实机往返证明活动区才推进灯弧，大厅等待仍让供电下陷到期，回到原区才继续冷却。SP6 测得离开前约 7.5667 秒，回来约 7.5333 秒。P 区恢复已接受的种子和 A／B 路线。实机原输入请求 25 并接受 26，往返保持 B 路线哈希 6c35a007，独立启动采用原默认 A。句点 Game／Steady 的实际 SP5、Kit Row 和 P 输入均保留。

Kit Row 的格线、量表灯和量表标记三份原生材质持久化实例网格用法。真实 DX12 往返复验没有默认材质替换或缺字。字体组合只补正原版牌面正文的木、橡、铝，其他字形保持原来源。36 个原牌面完成字形覆盖复核，原版字体许可证随 Windows 包的 NonUFS 字体目录保存。输入清单、字形覆盖和三套原材质重新加载证据见 Saved/RuntimeParity/main-2472238a-dry-migration-accepted-native/。

Relay 的撤退沿用原入口和原最远合格入口优先级，满足条件时最多打开一扇合法普通门。实际门扇跨越和离场实测通过。抵门约 0.6 秒触发破门，只有实际破门甩动与玩家胶囊相碰才被抓。实际保持和及时让开两种分支均通过，楼梯和 EXIT 保持原安全规则。破门结束后使用保存的撤退路径、游标、计时和开门额度。开局 NO REENTRY 实际启动双门各自的开闭音，并在封闭后于门轴中点上方 105 厘米启动一次 FMOD StreamLock。B1 原插座实机按 E 放入手机，使用红灯快充和 75% 起绿灯慢充，在约 67.53 游戏秒充满。真实 W 行走超过 270 厘米后自动取回一次，保存满电和原记事划销。另从实际可通行楼梯进入 B1，在楼梯插座按 E 后使用同一充电状态机。站台与楼梯线缆各自保留原生材质与光照设定，分别复载确认 Unreal 样条网格用法。

正式映射工程验证 Kit Row、抵门和开局双门声，并复跑原版两条各 200 层的对照。原 Unity 参考、模拟差异诊断、相同生产源的继承通过记录和当前 Editor 见 Saved/RuntimeParity/main-2472238a-dry-migration-accepted-native/report.json 及 Saved/RuntimeParity/main-2472238a-mapped-dry-campaign-and-gallery/report.json。个别取景保留 Unreal 非 Nanite 虚拟阴影图标记队列的性能提示。水体暂缓，原生光影与反射由独立对话继续处理。

C22 前室插座保留随预热关卡平移的真实组件坐标，清掉旧坐标上的交互残留。实际从初次开场进入 C22 的 B1 和从重试进入普通楼梯的 B1 流程都用 E 接电，接待区完整充电再通过。楼梯灯组仍照亮原版充电组件，LCD 沿用 Unity 原来独立的材质规则。固定窗、活动窗以及撕裂后恢复的线缆分别使用原版的 PVC 和铜段。

同一源提交用 Unity 6000.6.3f1 导出桌面与轻量窗箔网格，包含五金盒、簧片开关、磁体、端子和夹。源共输出 10 份网格与 5,484 个三角形，包含仅用于缓存而实际不挂载的轻量夹。Unreal Win64 使用原版实际可见的 9 套几何，共 5,292 个三角形。验收核对了网格身份、LOD、原材质槽、无碰撞和状态恢复。Unity 原 .0016 屏幕阈值的最远裁剪留待原生渲染核对。原版导出里极小螺槽及模具细节的缺失法线，由转换后的三角面法线补足。原始导出随验收记录保留。桌面磁铁使用源网格边界，台面测试的朝下静置为 36.09 厘米。两根窗扇轨道在固定步进的 0.425 秒同帧发出落地声并使用同一位置。导出证据见 Saved/RuntimeParity/main-2472238a-window-foil-unity-source/report.json，重复烘焙与原件实测见 Saved/RuntimeParity/main-2472238a-authored-window-foil-native/。正常资产流程读取相同 Unity 源的窗户导出，可传入 -WindowFoilCapture 或把原捕获保存到 UE 项目的 Saved/UnityFoilExport/window-foil-meshes.json。

正式映射工程以 UE 5.8.4 打开 Structures 大厅，两条各 200 层的 Unity 对照仍为零差异。Win64 实包测试从无参数启动进入默认标题，完成实际键盘接管、固定源 C22 和楼梯充电、双门原音、干区与窗户五金用例。五个原窗户资产、原版槽材质等 IoStore 内容另行核对。见 Saved/RuntimeParity/main-2472238a-mapped-authored-window-foil/report.json 及 Saved/RuntimeParity/main-2472238a-authored-window-foil-win64/report.json。

含 SP3 原机房的 Win64 成品重新构建、打包并启动实测。除开场和展厅，新增五项包内验收包括手机出口发现、接待钥匙视角、机房、SP7 三行 HAUL 和 SP5 的原 TODAY 干区。包内楼梯字形及原五个 FMOD 音库逐字节一致。报告见 Saved/RuntimeParity/main-2472238a-sp3-and-campaign-win64/report.json 和同目录 original-fmod-banks.json。

同一固定源的后续 Win64 Development 包包含七个停靠点、跌落恢复、SP1 东庭及 SP6 B4-M。包内实测玩家碰锁、手机从门两侧记锁和发现 EXIT、SP7 横移退墙后的七站与跌落、SP1 东庭和 SP6 原盘梯。楼梯字形布局和五个 FMOD 音库逐字节通过。报告及可执行文件的位置见 Saved/RuntimeParity/main-2472238a-stops-and-dry-win64/report.json。

新的 Win64 Development 包实测根层启动器零参数启动，启动前没有该应用的 Windows 游戏配置。游戏通过 D3D12 从 GameDefaultMap 加载原标题。包内同一二进制另开独立测试配置，从默认地图接入原本的预热区块，用实际 Space 和 W 进入并移动。当时的碎片 DLL 在普通窗交互中真实装入，SHA 与工程原版完全相同。B1 实体图、全图、退出回位和 SP1 壁灯两档也通过包内四项回归。日志保留 VSM 与 ConsoleManager 性能告警，正式 Editor 在首次启动期间仍运行。验收报告和启动程序见 Saved/RuntimeParity/main-2472238a-native-default-launch-win64/report.json。这个 DLL（NativeAOT 编译的 GlassNative）后来退役了：碎玻璃改由 `Migration/UnrealCore` 里不依赖引擎的 `FrontRoomsGlassFracture.hpp` 和 `FrontRoomsGlassFractureMesh.hpp` 计算，`FrontRooms.Windows.FractureRecords` 拿原版存下的记录核对它。仓库的 Win64 打包脚本不再检查这个库，仍会重新收集装包依赖，并确认归档里有启动器和游戏程序。`Migration/UnrealGlass` 是旧库的源码，游戏和打包都不用它。

Unity 6000.6.3f1 实际执行原楼梯牌烘焙，输出两种远门牌、十种语言、60 张色彩／法线／遮罩图。全部图像按源报告重新核对 SHA-256。记录见 Saved/RuntimeParity/main-2472238a-stair-door-plates-unity/report.json。SP7 第 23 项另从实际 Unity Scene4 导出。待触发时同一砖块位移为 0，触发后所选砖向内移动 7.8488 厘米并转 4.7093 度。站立两秒的位移是 1.4581 厘米，五秒后低于 0.01 厘米。收束后精确归位。记录见 Saved/RuntimeParity/main-2472238a-sp7-sees-r16-unity/report.json。

### 规则与 Unity 主线的对应

移植版的规则写在 `Migration/UnrealCore`，不依赖引擎，现在跟随 Unity `c6fbf18f`：封闭房间、可步行到达的 EXIT、追逐节奏、Run! 投放、灯的含义、墙面箭头与痕迹、跨局记录。上文的旧记录对应它们各自写明的版本。

- **一条规则一个开关。** 开关都在 `FrontRoomsGameRules.h`。直接放进关卡的世界默认用 `37b356f8` 的旧规则，战役和标题开局使用 `Current()`，也就是全部打开。命令行 `-FrontRoomsRulesOff=all` 关掉全部，`-FrontRoomsRulesOff=DoorRooms+RunRooms` 只关其中几条，用来和旧楼层比较画面。
- **第一层的第一个房间。** `OneDoor`、`DeskTerminal`、`RaiseSignsIn`、`HallScene` 四个开关合起来是 Unity 主线的开局。房间只剩北墙一扇门，没有门钥匙和钥匙柜，摆设是 `RuntimeData/first-room-art.json` 里的 18 件（由 `c6fbf18f` 导出的 `station-art.json` 改名而来；旧的 `station-art.json` 留给旧房间，不能覆盖）。访客手机躺在柜台后面的桌上，旁边的电脑负责签到，手里有楼梯钥匙时能开这扇门。拿到楼梯钥匙后，追逐者在玻璃后面的走廊里走一遍，看得见玩家就冲到玻璃前，远处桌上的座机闪着红光响起来，它再走回去。灯、黑白画面和规则记录都把它当成真的追逐者。门等它离开才放行，最多等 50 秒。规则在 `FrontRoomsFirstRoom.hpp` 和 `FrontRoomsHallScene.hpp`。四个开关一起关掉就是原来的两扇门和门钥匙，旧流程的测试这样运行；桌牌、疏散图、钥匙面板等处的文字和印刷不跟着退回。约六分之一的地图没有玻璃走廊，那一局没有这一幕，门一要就开。正式开局按标题的门格 (85, 6) 放房间，单独打开的世界按 (85, 2)，所以同一个种子在两处可能一处有走廊、一处没有。还没有移植的是教学用的柜子、它站过的地方剥落的墙纸、冲到玻璃前的金属声、拿手机的特写和电脑的开机过程。
- **电脑。** 日语、韩语、简体和繁体中文现在用 Unity 各自的全角点阵字，以前这四种语言的电脑显示英文。`Tools/UnrealMigration/stage_unreal_terminal_content.ps1` 从 Unity 工程搬页面和字形。桌牌和两种疏散图的十种语言从 Unity 的成图导入：材质工厂命令行加 `-FirstRoomPrints=<文件夹>`，文件夹里每种语言一个子文件夹。墙上疏散图在暗处的荧光层也换成同一种语言。 屏幕按玩家手里的设备写按键名：电脑键盘、苹果键盘、平板外接的键盘、两种手柄；触屏上底部的按键可以点，点一行先选中、再点打开，左右或上下划翻页。第一个房间的两套页面在十种语言、六种设备下，按一整圈键或点一整圈，每一步的画面都与 Unity 逐点相同（`first-room-pages.txt`，测试 `FrontRooms.FirstRoom.Pages`）。
- **手机地图。** 画法在 `FrontRoomsPhoneMapDots.hpp`，逐点对照 Unity。疏散图的位置画成平面图标记，不画圆圈，因为玩家会把圆圈当成自己；玩家所在的房间是实心的，里面的箭头指着面朝的方向，默认打开，迷路时一秒闪一次；知道了却不在画面里的 EXIT 钉在地图边上，带一个指路的箭头。头几次看地图时，楼层切换下面有三行图例说明这些标记，累计出现 30 秒后不再出现，设置里的 PHONE HINTS 关掉再打开会让它回来。每次举起手机，地图都回到玩家所在的房间。对照用的图在 `phone-map.txt`：八个真实楼层从保安台一路走进走廊，另有七十个编出来的楼层。`run_core_tests.py phone_map` 不装编辑器就能比地图，测试 `FrontRooms.Phone.Map.Pictures` 在引擎里把整页连文字一起比，十种语言、两种字号。手机上还缺 Unity 的这些，对照图里也没有：第一次低电量时警告条下面的 CHARGE AT AN OUTLET；学到新规则后 DOCS 键上的圆点；换页、换楼层、打开文件时，新的一页从按键那一边逐条写进来（`FrontRoomsPhoneView.cs` 的 `DealBegin`），这里是直接切换；追逐者靠近时屏幕上的干扰条纹（`FrontRoomsPhoneNoise.cs`，办公室显示器上的那一半也没有）；举着手机走路时的轻微晃动；举起手机时周围暗到八成。机身没有照 Unity 沿视线错切（`FrontRoomsPhoneBody.cs` 的 `Shear`），所以左侧面露在外面，按键提示压在它上面，放下时最后还有一条边留在画面里才消失。在设置里全屏预览手机字号时，后面举着的手机要等游戏继续才换大小。RAISE PHONE 设成 HOLD 时，手机每一帧都看按键还按着没有，中途读文件、开设置也不会漏掉松手。箭头什么时候开始闪，跟着移植版的迷路计数走，它还是旧规则：走 180 米没有进展才算迷路，Unity 现在是 90 米。
- **怎样证明一致。** `Assets/Editor/UnrealMigration/FrontRoomsUnrealRuleGoldens*.cs` 在 Unity 里运行原版代码，把标准答案写进 `Migration/UnrealCore/Goldens/c6fbf18f`。不装编辑器也能比对：`python Tools/UnrealMigration/run_core_tests.py goldens`。自动化测试 `FrontRooms.Rules` 在引擎里读同一份答案，`Descent` 还会从第 1 层一路走下去，`Relay.World` 在搭好的楼层里看完一次来访，`Relay.Minutes` 不叫它，让时钟按新旧两种节奏各走十二分钟，看它是否按时来、按时走。标准答案用 MSVC 和 clang 17 各编译比对过，记录都相同。Mac 的编译器同属 clang，真机上还没有跑过。
- **Unity 更新之后。** 用新版本的 Unity 工程运行 `-executeMethod FrontRoomsUnrealRuleGoldens.ExportCommandLine -frontRoomsGoldenOut <文件夹> -frontRoomsExportSourceCommit <完整提交号>`，要导出的部分用 `-frontRoomsGoldenParts` 指定，第一个房间是 `room+pages`，手机地图是 `phonemap`。先比对，看哪些记录不同，再改规则，最后把新的标准答案放进以提交号命名的文件夹。
- **浮点必须精确。** 模块使用 `FPSemantics = Precise`。引擎默认的快速浮点会让同一个种子在发布版里得到另一层楼，738 层里有 3 层如此。在 Development 安装包的控制台输入 `FrontRooms.Rules.SelfCheck`，日志里应写着 `equal`。Shipping 版没有控制台，但用同一个模块设置编译。
- **不想等它自己来。** 开发版的控制台输入 `FrontRooms.Relay.Call 12`，追逐者会走到玩家前方 12 米处，和那里有响动一样。拍灯光和箭头时很方便。
- **看着像旧毛病、其实是规则的地方。** 坏掉的灯固定发暗，不再闪；追逐者不在时，任何灯都不闪。EXIT 门前 5×5 格的灯总是稳定。Run! 房间打开时，迷路帮助不再搬动 EXIT。
- **痕迹目前只有规则，没有画面。** 世界在追逐者久留的地方记下痕迹，经 `OnRelayTrace` 通知一次。Unity 的破墙图稿（`Assets/Resources/WallDamage`）和声音还没有移植。
- **跨局记录存在哪里。** 最深楼层和学到的规则写在用户设置的 `[FrontRooms.RunRecords]`，无人值守的运行既不读也不写。落地提示、桌面版被抓画面、标题页和手机的 RULES 页会用到它们。这几句的译文只在 `c6fbf18f` 及以后的 `Assets/Resources/Language` 里，语言表更旧时会显示英文。

### Mapping contract

| Input | Unreal representation and required checks |
| --- | --- |
| FBX and Unity `.meta` | Keep the committed FBX and original GUID sidecar together. Identify inputs by repository-relative source path and GUID, verify bytes by SHA-256, and bind each source asset to a stable UE package path. Reimport updates the same package. |
| Mesh axes and anchors | For this pilot importer's FBX settings, Unity metres `(x, y, z)` map to UE local centimetres `(100z, 100x, 100y)`. Store named anchors as sockets. Use `seat_front - seat` and `seat_up - seat` for the seat rotation. Check coordinates, handedness and the physical match on the imported mesh. |
| Collision and LOD | Honor explicit `noCollider` and remove generated collision shapes for those assets. Carry distances as metres in metadata. Apply UE screen-size thresholds only when the contract supplies ratios. Verify the saved mesh after reload and exercise gameplay collision when the interaction is implemented. |
| Textures and materials | Resolve each authored slot to a UE Material Instance by slot name. Record source texture, channel packing, sRGB/compression, UV tiling and parameter values per binding. Maintain UE-specific shading in the mapping branch and validate against the same lighting setup. The geometry pilot leaves texture and material import disabled. |
| Scene and procedural level | Export the level profile, modules, placements, transform/marker IDs and fixed seeds as JSON. Verify map generation using seeds `2554`, `20388`, and `20261001`. Compare chunk and connector outputs before investigating presentation. |
| Gameplay and FMOD | Map Unity events and states to explicit UE C++/Blueprint behavior, with matching input and event traces. Use the committed FMOD bank set and record its hashes. Confirm event resolution and start/stop timing in Unreal for the same Unity commit. |

Store generated `.uasset` files, build products, logs and machine-specific
paths locally. Version the import code, shared schema, material bindings and
small reproducible fixtures. A material or scene mapping is complete when
the relevant Windows checks have run and the result is linked to its inputs.

Unreal 画面以原版的灯具位置、光色、开关时序、材质分区和空间氛围为基准。Windows DX12／SM6 使用 Unreal 的动态光照与反射，显卡支持光追时由 Lumen 和 MegaLights 计算反弹光与柔和阴影，否则回到原版的画法。原版探针用于明确需要的艺术补光、局部反射与较低画质路径，逐场景检查能量、遮挡与原生反射的叠加。

以同一位置、镜头、分辨率、曝光和画质设定比较 Unreal 候选画面。重点检查实际照明与灯罩自发光、阴影接触、间接光、镜面反射及粗糙度、金属度、法线、透明度的区分。对每组可见改动保留实机画面和 GPU 帧时间，再按关卡选择运行时画质及回退路径。Unity 对照用于校验源意图和行为。

#### 灯光、反弹光与调色的规则

以下规则适用于全部场景，改灯光、自发光或曝光之前先看这里。

- **只有一个光度换算。** Unity 的 1 个强度单位等于 2.984 坎德拉，写在 `FrontRoomsPhotometry.h`。所有灯都用其中的 `SpotLumens`、`RectLumens` 或 `PointLumens`。URP 按 `albedo × I / d²` 着色，Unreal 按 `albedo / π × cd / d²`，两者差 π 倍，再乘两条色调曲线之间 0.95 的曝光差。自发光、雾和环境光都沿用 Unity 的场景数值，灯换成别的比例就会和它们对不上。
- **固定曝光，分区外观。** `FrontRoomsGrade` 把原版各区的后期资产 `Assets/Resources/Rendering/FrontRoomsPost*.asset` 换算成固定曝光、Filmic 曲线、白平衡、调色、泛光和暗角。要改就改 `Profiles` 表，表里写原版的数。行走中的外观只来自 `UFrontRoomsGradeVolume`，不写在相机上，因为相机设置会盖掉所有体积。
- **两档灯光。** `FrontRoomsTracedLight::IsLive()` 为真时走光追档：灯罩大小的面光源加光型贴图，每盏灯都有柔和阴影，Lumen 提供反弹光，画上去的环境光只留 10%。为假时走原版的画法：带遮罩的聚光灯、近处的虚拟阴影图、画上去的环境光。运行中可用 `r.MegaLights.Allowed 0` 切换。没有灯罩网格的灯在两档里都用原版的画法。
- **按世界坐标写的灯光函数不能交给 MegaLights。** 用 `FrontRoomsTracedLight::SetLightFunction` 设置，它会把这盏灯排除在外。
- **运行时拼出的网格要让 Lumen 看得见。** 走静态绘制路径，并按墙段拆开。SP3 这样处理后，没有表面缓存的面积从 88.1% 降到 0.2%，约多 0.03 毫秒。运行时生成的静态网格没有表面缓存。
- **会移动的网格没有层级淡入淡出。** 手写的细节切换要等 Nanite 接上以后才能删。

种子 `20656951` 的九个固定机位和 Unity `37b356f8` 原版相比，平均亮度差都在 5 级以内（满级 255）。1080p 下显卡每帧平均 7.5 毫秒（光追档）和 10.8 毫秒（原版画法），只在一台 RTX 5090 笔记本上测过。已知差别：标题等候室墙面偏平偏暗、饮水机上的电视没有亮，标题 Run! 走廊的管道底面发黑，前台 SECURITY 字样偏重，Scene4 等试验场景的天花没有反弹光。

### 重建、升级与保留的判断

按“Unreal 能不能做得明显更好、玩家看不看得见、会不会破坏与 Unity 的一致”逐项判断，共 161 项。重建指换一种做法，升级指换上引擎里更好的部件，补齐指追上 Unity 主线或修毛病，保留指不动，退役指删除。

| 范围 | 重建（10） | 升级（37） | 补齐（58） | 保留（47） | 退役（9） |
| --- | --- | --- | --- | --- | --- |
| 地图与房间 | — | 区块流式生成；换楼层时的生成；区块拆除与刷新；房间外壳：墙、拱、柱、地、顶；潮湿、磨损、剥落的墙纸 | 移植之后 Unity 新增的规则；发布版的浮点精度；家具摆放数据的读取；寻路、墙面箭头、信标路线；迷路帮助与疏散图；灯具概率与闪烁的含义；外壳碰撞；踢脚线、门套、拱边线条；前台与休息站房间；标题画面切入游戏 | 地图生成器（同种子同迷宫）；楼层规划与重建规则；起始组、休息站、EXIT、楼梯规划；房间模块与关卡数据；家具布置规则；插座与开关布置；家具堆；出口装置、标牌、插座、门牌 | — |
| 楼梯与门窗 | — | 楼层之间的步行楼梯；开锁特写 | 单格楼梯间；门的开合、上锁、碰撞；破门的加载；玻璃碎裂 | 门扇与身体接触；破门的大块碎片；窗户规则、撬窗、翻越；推拉窗、报警箔、裂纹、碎片 | — |
| 灯光与画面 | 地图灯具；间接光（墙面、天花的反弹）；输出曲线、曝光、各区调色 | 标题画面的五个房间；固定场景的灯具；灯下的灰尘与雾；玻璃与反射；接触阴影与家具落地感 | 空气渲染插件 | 着色模型 | — |
| 材质与模型 | — | 简化过的家具、隔板、纸箱；道具网格；门、灯、道具的细节层级；一次性生成的表面材质 | 少数偏糊的贴图；贴图压缩格式；网格生成选项 | 导入流程与来源校验；墙纸、地毯、印刷品等贴图 | 手写的细节切换；手写的层级渐变；运行时拼出的小零件与旧替身 |
| 追逐者与玩家 | 追逐者身体模型；被抓住的瞬间；躲藏、搜查、拖出 | 追逐者动画；帽绳、钥匙串、布袋；碎屑、玻璃粉、门灰 | 追逐的节奏与投放；绕开家具行走；弯腰过门、转身、砸门；会滚动的办公椅；镜头震动；阅读、充电等特写 | 追逐者的听觉、视觉、决策；被抓卡片；玩家移动与体力；家具堆与办公室布置；手持电话 | 展示场景里的胶囊替身 |
| Run! 走廊与泳池 | 泳池家具、玻璃砖、天窗 | Run! 走廊外壳与管线；泳池房间外壳；泳池水面与涟漪；泳池灯具；水滑梯管道；滑梯厅、深井、穹顶的水；水花与湿地面 | Run! 房间规则与报警；Run! 在地图中的投放；Run! 应急灯；平面水镜；SP1–SP6 房间外壳；玻璃护栏、玻璃砖、灯罩 | 后退的走廊尽头、活墙、回头看；Far Shore、Dream Run 两种结尾；Run 试验房间；泳池路线生成与检查；泳池规则；行走水波与水下灯光；泳池瓷砖与反射探针；展示厅与标牌；固定场景的规则与碰撞；写在 C++ 里的场景几何 | D9 试验与手写渐变 |
| 声音 | — | 房间混响；隔墙隔门的闷声；耳机方位感；菜单声与音量设置；泳池与走廊场景的声音 | FMOD 连接层；FMOD 事件与录音；房间底噪、楼梯间环境声；灯管的嗡鸣与起辉；九个没触发的声音；追逐者的远近声；休息站电视信标；切出窗口时暂停；声音测试 | 脚步、衣料、呼吸、心跳；门锁、玻璃、窗户；声音传播与听觉距离；声音字幕；手机与平板的声音 | 旧事件名与备用文件 |
| 界面与输入 | 画质档位、缩放、抗锯齿 | HDR 显示；显示器、窗口、分辨率；DLSS、FSR、Reflex；手柄振动 | 手柄右摇杆转视角；场景提示文字；语言表与首次启动的语言；鼠标、键盘、改键；电话屏幕合成；字幕与无障碍选项；Windows 掌机；电话页面、点阵、地图 | 电话机身与手部动作；电话手势与按键；暂停页、设置行、语言选择；磨砂玻璃与 HDR 界面转换；体力条、威胁提示、图例；十种语言的场景印刷字；触屏界面；安卓与 iOS 层 | 进不去的设置分支与旧界面 |
| 工程与发布 | — | 着色器预编译 | 提示与办公室终端；跨局记录；与 Unity 的对比工具；绑定旧画面数值的测试；Windows 打包 | 规则库里的表现代码；规则与流程测试；拍照、冒烟、对比命令；本地化图、字体、音频、视频 | 早期切片的替身；旧地图与重复资源 |
| Unity 主线新增，移植版还没有 | 追逐者周围变黑白的画面；方形顶灯 | 玩家在反射里的身体 | 一层的新开场；准星与钥匙的反馈；追逐者留在墙上的痕迹；反常的小事件；装修中的办公室边界；开始提示卡与试玩记录 | — | — |

需要重建的项目：

- **地图灯具**：移植版把一套灯当成三种强度。已按真实光度统一，并改成灯罩大小的面光源，柔和阴影由光追计算。做法：MegaLights 加面光源。
- **间接光（墙面、天花的反弹）**：用真实反弹取代画上去的环境光，显卡不支持光追时自动回到原来的画法。做法：Lumen。
- **输出曲线、曝光、各区调色**：移植版偏黄过亮、灯管发灰，办公室丢了青绿色调。已按原版各区重新拟合。做法：固定曝光加分区后期体积。
- **画质档位、缩放、抗锯齿**：行名和存档键保留，每一档做什么要重写：低档只是拉伸、没有抗锯齿，所有人一开始都是最高档。做法：TSR 与引擎画质分级。
- **追逐者周围变黑白的画面**：项目所有者 12 月 20 日定稿的标志画面：27 米内的灯开始闪，7.5 米内熄灭，3 米见方的地面和墙变黑白。做法：色调映射之后的一道渲染。
- **方形顶灯**：Unity 已把每格的长灯换成两盏 0.6 米方灯，光照按光追结果拟合；Unreal 直接用两个真实面光源就对。做法：MegaLights 面光源。
- **追逐者身体模型**：玩家一直盯着看的主角只有 11,497 个三角形，手像方块。用同一套脚本按 6 万–8 万重出，骨骼保持不变。做法：高细节蒙皮网格。
- **被抓住的瞬间**：现在直接暂停并弹出卡片。Unity 已换成项目所有者认可的旧电视演出；文字、时序照搬，画面用 Unreal 自己拍。做法：场景捕捉加电影镜头。
- **躲藏、搜查、拖出**：移植版缺少的最大一块玩法，约 6,900 行规则和镜头数据要搬。先做椅子和新身体。做法：规则照搬，表现重做。
- **泳池家具、玻璃砖、天窗**：两边都是灰盒占位，迟早要正式建模；等项目所有者确定泳池是否进入正式流程。做法：正式模型。

先后顺序：先追上 Unity 主线、换上方形顶灯和追逐者周围的黑白画面、消除卡顿，同时做楼梯、玻璃、画质档位和显示设置；再做追逐者的身体与动画、被抓演出、开锁特写、墙纸剥落、近处家具和 Run! 外壳；最后做一层新开场、躲藏、整套声音、水和着色器预编译。预编译必须等画面定稿。

等项目所有者决定：泳池路线和试验场景是否进入正式流程；水体是否继续暂缓；灯下灰尘减弱多少（原版同样明显）；FMOD 署名与授权档位；休息站循环音乐的公开发布授权。

### Handoff between agents

#### 三条工作线的分工

- UI/UX 与二维视觉由平面视觉对话负责。范围包括标题字标和屏幕转场、HUD 和互动提示、暂停和设置、结算界面、触控控件、字幕、手机界面、本地化、字体、图标，以及标牌和疏散图等二维图稿的内容与排版。游戏事件和状态由 Unreal 现有接口提供。
- 原迁移对话继续负责关卡、原版资产与材质槽绑定、灯具位置和状态、碰撞、实体交互、游戏状态、音频事件和整体构建。标牌三维模型、支架和交互判定归这条线，平面视觉交付模型所用图稿。
- Unreal 原生光影线已交付光度换算、两档灯光和分区外观，规则见上文。水体游戏内容移植继续暂缓。SP3 壳体的缓存覆盖诊断见 Saved/RuntimeParity/main-58356626-sp3-native-lumen-shell/。后续按下表分工，每个板块只改自己的文件，由总负责对话合并、重新烘焙材质并复测。
- 三条工作线共用已同步的 Unity 源 SHA。原迁移对话保留每四小时一次的远端 source main 检查及同步，其他两条线读取同一份同步凭据。共享源文件以符号或局部范围认领，跨界修改先核对对应工作线的范围。

| 板块 | 工作 | 归它改的文件 |
| --- | --- | --- |
| 规则同步 | 从 Unity `37b356f8` 追到 `c6fbf18f`：封闭房间、可步行到达的 EXIT、追逐节奏、Run! 投放、灯的含义、墙面箭头与痕迹 | `Migration/UnrealCore`、导出与对比工具、Run! 房间文件 |
| 流式加载 | 区块边界、换层、开始和重来时的卡顿 | `FrontRoomsProceduralWorld*`、`FrontRoomsProceduralOpening*`、`FrontRoomsOfficeDressingRuntime*`、`FrontRoomsTitleWarmup*` |
| 表面 | 步行楼梯、办公室饰面、贴图格式、细条、Nanite、天花原型 | `FrontRoomsWalkableStair*`、`FrontRoomsStair*`、`FrontRoomsVestibule*`、`FrontRoomsOffice*` 饰面、材质与导入命令 |
| 玻璃与空气 | 玻璃、反射中的身体、接触阴影、水面折射、破门粉尘、灯下灰尘 | `FrontRoomsWindow*`、`FrontRoomsStreamedWindow*`、`FrontRoomsGlass*`、`FrontRoomsDoorDebris*`、`FrontRoomsPoolRouteWater*`、`FrontRoomsFixtureDust*`、空气插件 |
| 选项 | 切出窗口暂停、鼠标与手柄、画质档位、显示页、HDR、音量、发布打包 | `FrontRoomsDesktop*`、`FrontRoomsHandheldGraphics*`、`FrontRoomsFmodRuntime*`、`Config` |
| 总负责 | 方形顶灯、追逐者周围的黑白画面、合并与复测 | `FrontRoomsProceduralLighting*`、`FrontRoomsTracedLight*`、`FrontRoomsGrade*`、`FrontRoomsWallRows*` |

当前 UI 切片认领 `FrontRoomsCampaignCaught.cpp` 的屏幕显示、`FrontRoomsCaptions` 的字幕几何，以及构建清单中的原版 UI 字体条目。被抓画面的纸色、墨色、字型、原版译文、重试标记和可点击范围由 UI 负责；触发被抓和重试的现有行为由运行时提供。运行时的 GetCaughtRunStats 已提供被抓时冻结的当前楼层、经过秒数、访问区域数、拿到钥匙数和 Relay 破门数，跨楼层保留该局累计。正式结算屏已读取上述冻结统计，用原版词条处理时间与各项单复数。手持布局、地点文本与重试动效分开验收。标题认领 `UFrontRoomsTitleWidget` 的绘制和第一扇门开合的只读接口。原版三层 SVG 已接到战役标题，标题相机、流程和灯具状态仍由原迁移线负责，标题渲染由原生光影线验收。
在冻结的 `58356626` 上，UE 5.8.4 DX12 验收通过了英文和简体中文结算页的 1080p 字形、配色和排版，以及字幕的手机抬起避让和手持版布局。记录见 `Saved/RuntimeParity/main-58356626-ui-caught-card/verified-layout/report.json` 和 `Saved/RuntimeParity/main-58356626-ui-caught-card/retest/mapped-captions.json`。三层字标的静止、开门拖尾及加载黄通过像素验收，真实关卡视口也已抓到三层字标。记录见 `Saved/RuntimeParity/main-58356626-ui-title-wordmark/retest/report.json` 和 `Saved/RuntimeParity/main-58356626-ui-title-wordmark/campaign/viewport.json`。桌面操作说明和手持提示已在独立工程完成 `58356626` 的 DX12 视口验收，包含键盘说明淡出以及英文和简体中文下的触摸、手柄、键盘切换和切回触摸。图标与 Unity 源在 13 种像素密度逐字节一致。记录见 `Saved/RuntimeParity/main-58356626-ui-title-prompt/verified-layout/report.json`。代码仅更改标题界面及读取输入类型，保留当前战役启动行为。这批候选随后随同新版入场动画接入正式工作树。

共享 Unity 源已同步到 `2472238a`。新源调整了桌面标题的两行入场及退出动画、暂停和设置动画，并将就绪条件接到新的预热阶段。标题弹出条件由原迁移线继续负责，界面线消费同一就绪信号并适配动效。上面的手持截图仍以 `58356626` 为证据。`2472238a` 新桌面两行文字的入场、短暂错开、退场和减少动态效果通过 31 项定时数值检查，独立 UE 的真实战役视口通过显示及按键退场验收，记录见 `Saved/RuntimeParity/main-2472238a-ui-title-prompt/report.json`。新版动效使用原迁移线提供的原生就绪信号。标题现已接入正式 `unreal-mapping` 工程，按同一源版本用 UE 5.8.4 DX12 验证桌面退场、英文手持触屏 / 手柄 / 键盘切换以及简中相同切换，记录见 `Saved/RuntimeParity/main-2472238a-mapped-title-controls-and-settings/viewport-report.json`。

接待区疏散图已从该固定版本重建九种语言的锁定与打开两种图面，每种都有颜色与发光源。独立 Unreal 命令行两次验收了 36 张贴图，重跑时复用全部资产，36 个包的散列一致。记录见 `Saved/RuntimeParity/main-58356626-ui-station-plan/import-validation/report.json`。接待区近看与语言预览的绑定由界面线负责，墙面材质绑定与受光分别沿用各自工作线的分工。独立工程已验证简体中文战役近看、日语两种锁状态及原有读图流程，记录见 `Saved/RuntimeParity/main-58356626-ui-station-plan/reception-viewport/verified/report.json`。正式映射工程现已导入全部 36 张贴图，第二次完整导入写入为零且资产校验值一致。`Tools/UnrealMigration/run_unreal_station_prints.ps1` 按同步的 Unity Git 输入重建。真实战役简中近看及拿钥匙、日语开锁前后图面的资产身份和读图流程均已验证。近看提示已使用译文和设备键名，手持设备由独立返回按钮显示；真实手柄键名和触屏返回的完整视觉仍待专项验收。Unity 2472238a 本身仍按锁状态用同一组下划线坐标，Unreal 的译图沿用该规则。验收见 `Saved/RuntimeParity/main-2472238a-mapped-station-ui/repeat-import-report.json` 和 `Saved/RuntimeParity/main-2472238a-mapped-station-ui/report.json`。

`2472238a` 的桌面设置页首次入场已在独立原生 Slate 测试中验证，包括逐行位移、首行与标题同步、减少动态效果时的原地淡入，以及原有手持端打开状态。记录见 `Saved/RuntimeParity/main-2472238a-ui-settings-open/report.json`。减少动态效果现已读取 iOS 的 UIKit 设置和 Android 的动画时长比例，并与游戏内 Camera Motion 0% 使用同一界面规则。正式工作树随后用实际战役视口触发 Esc，正常设置与 Camera Motion 0% 均按逐帧读数验收实际设置行和关闭后恢复游玩。中英文结算统计与标题、副标题间距同时通过，证据见同一正式 UI 报告。桌面结算的入场和重试退场已接入正式映射工程。实际 DX12 战役视口逐帧验证了普通模式的错峰滑入及 Camera Motion 0% 的原地淡入。两种模式均通过按 R 退场、重新加载同一种子的战役；简体中文画面和由 Relay 实际触发的追捕与重试回归也通过。记录见 Saved/RuntimeParity/main-2472238a-caught-desktop-motion/report.json。手持结算布局、纸纹和四项统计已接入正式 Slate 视口。Windows 手持模拟通过简体中文画面、过早确认拦截、触控松手重试和重开后恢复游戏输入。原版地点分类与一次性相机磨砂已接入，UE 5.8.4 的 DX12 视口核实简中地点、两种叠层的排除、冻结纹理散列恒定和触控重开。记录见 Saved/RuntimeParity/main-2472238a-mobile-frost-venue-and-lcd/caught-frost-report.json。记录见 Saved/RuntimeParity/main-2472238a-caught-handheld/report.json。 本轮已将通过正式验收的原生模块和资源复制到独立 Editor 预览。已在 Level0_CampaignPreview 启动 Play In Editor 并目视确认标题及操作说明。预览凭据见 Saved/RuntimeParity/main-2472238a-mapped-station-ui/preview.json。

充电器说明卡的原版译图已绑定桌面与近看两张网格的正面。UE 5.8.4 连续两次生成的九份材质校验值一致，自动化已复验正面槽、英文回退、实际取卡和入档。B1 默认亮度导致桌面和近看截图过曝，图面可读性仍待验收。记录见 Saved/RuntimeParity/main-2472238a-charger-card/report.json。手持结算也已追加简中两列布局和松手重试的 Windows 视口验收。

手机 LCD 的十种原版状态栏版式已接入手持、底座及 Slate 备用界面，保留各语言原版的状态字形与日期数字位置。DX12 三项自动化验证了 CJK、手持与底座缓存、德文日期位置及简中／法文代表像素。战役现场拿起手机的截图和验证记录见 Saved/RuntimeParity/main-2472238a-mobile-frost-venue-and-lcd/lcd-report.json。手机的减少效果设置与全局减少闪烁已按固定源分别接入。全局选项稳住充电轮廓和低电量警示，手机选项还改变 LCD 的光学处理。UE 5.8.4 DX12 验证了实际底座材质、底座点阵、手持面板和 CJK 字图。报告见 Saved/RuntimeParity/main-2472238a-phone-screen-preferences/report.json。

桌面设置页的冻结背景、页签与页脚入场已接入。DX12 实际战役验收通过关闭时立即回到游戏、磨砂淡出途中按 W 移动、按 Esc 重开承接同一背景，以及第二次关闭清理。普通和减少动态效果均通过，原有设置行入场另做了回归。简中 B1 真瞄准验证了触控「拾取」、键盘画面「E · 拾取充电器」及原有取卡入档。记录见 Saved/RuntimeParity/main-2472238a-desktop-settings-glass-and-charger-prompt/report.json。

手机简中地图页的裁切已查明来自旧版手持与底座材质的固定点阵尺寸。已用原生 FrontRoomsMaterialFactory 的 PhoneDockedPanelOnly 入口重建，两个材质读取实际点阵尺寸。中英文均走过实际拿起与收起手机，两帧均通过楼层箭头、标题、空图提示与工具栏的像素复核。重建后底座与手持状态栏的三项 DX12 回归均通过。记录见 Saved/RuntimeParity/main-2472238a-handset-dot-density/report.json。

在固定源 2472238a 上，UE 5.8.4 的独立 DX12 视口通过了手持设置的遮罩轻触、拖动取消、第二触点、手柄先收起语言面板和 Android 返回事件。系统减少动态效果在 Windows 模拟中保留游戏内相机动效设置，桌面结算逐帧观察到淡入且无横移或错开。iOS 和 Android 实体设备仍待复验。战役 C22 的真实钥匙拾取到解锁前，核对了简体中文、德语和英语的 HUD 标题与说明。九种语言表和原版字体已接入。现场实体钥匙牌的九种译图已接入命名材质槽，英文沿用原材质。Win64 Development 归档通过默认标题冷启动、手持设置输入、简中真实拾取和桌面减少动态效果。UAT 输出为平铺的 archive 目录，包内游戏与本次构建的 SHA-256 一致，原生玻璃 DLL 和凭据也已复核。记录见 Saved/RuntimeParity/main-2472238a-ui-handheld-and-stair-key/report.json。

战役 C22 实体楼梯钥匙牌使用固定源的九份译图和原版英文牌面。原生生成器核对十张源图与已导入贴图的像素，复制材质图并仅置换原版印刷贴图。首次生成九份材质，第二次写入为零，英文材质和九份译图材质的 SHA-256 一致。UE 5.8.4 DX12 实际拾取通过十种启动语言，另通过同一网格、同一材质槽的英文到简中即时切换。Win64 Development 包复验了英文、简中及同场切换，归档的程序和原生玻璃库与构建输出一致。标题 Waiting 独立安装的夜班岗钥匙牌也已复用本地化材质。UE 5.8.4 的默认桌面标题流程实测英文与简中，确认三档网格各自采样对应原图，现场只绘制一档。标题结果见 Saved/RuntimeParity/main-2472238a-title-waiting-key-plate/report.json。同一版本已从独立快照打开新的 Editor 窗口并进入 Play in Editor，保留此前的预览。记录见 Saved/RuntimeParity/main-2472238a-station-key-plate/report.json。

固定源 2472238a 的消防报警面板已在接待区和 Waiting 标题接入原版十语言牌面。接待区默认 DX12 逐语言验收，并在同一块实体面板上完成英文到简中的即时切换。标题的两档带字网格按原版采样，远档沿用原版的无文字网格。消防面板和楼梯钥匙牌的 20 张贴图保留 MIP，并按 Unity 设置关闭这 20 张贴图的流送。近看文字恢复清晰，重跑对贴图和材质均写入为零。Win64 Development 包复验了实体面板、Waiting 标题和真实拾钥匙。独立快照已在可见 Editor 进入试玩，其他预览继续运行。详细结果见 Saved/RuntimeParity/main-2472238a-station-annunciator/report.json。

固定源 2472238a 的营业时间牌已在入口换场前后的两处实体牌面接入英文本体和九份译图，保留 A／N／S 的实际原图采样。已恢复原版 MIP，重复导入对贴图和材质均写入为零。Waiting 标题与 B1 Waiting 的禁烟牌和杂志封面使用原版材质槽与译图。手机 N30 提示通过真实键盘、手柄和阅读器暂停验收。A78 触屏提示在 Windows 手持模拟中通过教学点按、两次唤回和实际收起的学习记录，设置切换后仍可使用独立的点按手机功能。Win64 Development 包复验上述入口、图稿和手机功能。新版已在独立 Editor 窗口进入试玩。证据见 Saved/RuntimeParity/main-2472238a-touch-cues-and-waiting-prints/report.json。

固定源 2472238a 的 ALARM ZONE 牌面使用原版颜色和发光贴图。在真实 Run 的入口与目标门、以及标题 Run 的原版网格档位上核对了英中图稿和实际材质槽。原生生成器验证 20 张输入和九份译图材质，第二次运行写入为零。手持 Controls 的浮动／固定摇杆、摇杆／按钮跑步、尺寸和透明度通过 Windows 视口实际输入及重启恢复，A78 同时通过回归。Win64 Development 包复验手持设置落盘与重启，以及英中标题 Run。记录见 Saved/RuntimeParity/main-2472238a-alarm-zone-card/report.json。

固定源 2472238a 的接待台、Waiting 和 Desk 纸本已接入原版英文本体、德语、西语、法语、巴西葡语整张置换和简中 4096 片区合成。日语、韩语、俄语和繁中按原版回退。UE 5.8.4 DX12 核对了八处实际材质挂点、简中／德语／日语和原版 MacroWear 绑定。重导入时贴图和材质写入均为零。三个动态日期的像素生成和五个边界日期通过原版十五份结果对照。三处 LOD0 日期已在实际关卡验收，覆盖本地 07:00 前后、交班日期、原版挂点与底层译图。Win64 Development 包复验了简中、德语日期以及疏散图提示和桌面设置快捷键。接待区门和充电卡通过 Editor 回归。记录见 Saved/RuntimeParity/main-2472238a-station-paper/report.json。

B1 疏散图的 PH3 提示已验证真实键盘、手柄输入和纯触控。完整视图会暂停提示时序，返回后承接，手机已存图后才显示独立提示。英中 THREAT READOUT 在实际 Relay 出现时绘制状态、平面距离和等级，暂停时隐藏并在继续后恢复。桌面 Settings 已通过 Esc、O 和 R 的实际输入。完整疏散图清晰可读，首次拉近时暂有过曝，保留截图供相机与灯光核对。新独立工程通过 Play in Editor。截图、日志和预览见 Saved/RuntimeParity/main-2472238a-ph3-threat-readout/report.json。

手持摇杆 X2 提示已核对实际左侧和偏中触点。原生视口截图验证 SLOW 文案、越过内圈的 RUN 预览、跨线后的活动 RUN，以及真实跨线学习后新触点不再预览。首帧直接读取已捕获摇杆中心。29 项独立 C++ 核对涵盖连续移动、Relay 门控和累计预览时长。Win64 Development 包通过英文和简中的实际手持提示、触屏 STICK HINTS 关开关及两个学习标记的独立存档，PHONE HINTS 状态同时保留。记录见 Saved/RuntimeParity/main-2472238a-x2-stick-hints/report.json。

键鼠与手柄原版 1176×716 面板已绘制为 Slate，独立实际窗口验证 AZERTY、等待输入、PlayStation 和 Nintendo 四种帧。两个面板已在实际桌面 Settings 中验证键盘打开、折叠及返回。键盘 USE 已从 E 改为 F 并通过实际接待区疏散图验证，旧键没有触发，提示显示新键，新进程读取该设置后同样通过。其他游戏动作继续移植。记录见 Saved/RuntimeParity/main-37b356f8-exit-art-and-desktop-use/desktop-use-report.json。救援面板与报警门文字材质核对了 30 张原图、两套共 18 份本地化材质及报警门三档材质槽。当前楼梯运行时尚无 Unity 原版救援牌面的专用组件，报警门原版侧牌网格已导入，现有运行场景尚无按报警边筛选并创建牌面两侧的挂接。二维材质入口为 StairRescue::Load 和 AlarmDoor::Apply，待三维迁移线提供相应牌面组件与原版挂点后接入语言刷新与 LOD。记录见 Saved/RuntimeParity/main-2472238a-controls-boards/report.json 和 Saved/RuntimeParity/main-2472238a-secondary-safety-prints/report.json。

读取本地同步凭据和 origin/main 37b356f8 后，A88 保持原版移除位置 HUD 的决定。A87 手持标题、暂停遮罩和被捕入场已在 UE 5.8.4 的普通和减少动态效果下实测。暂停继续时实际输入立即恢复，关闭中重开复用同一份冻结相机图，真实被捕重试也通过。被捕重试的冻结遮罩在实际新关卡中按 0.32 秒退场，普通与减少动态效果均通过，保留同一冻结相机图和重试种子。实体移动设备仍在验收。重试记录见 Saved/RuntimeParity/main-37b356f8-a87-caught-outbound/report.json。B1 疏散图等待真实楼梯复亮和曝光稳定，键鼠、手柄及触屏两张返回帧通过纸面与墨迹对比阈值。手柄从真实手柄按键开始显示对应提示。早读过曝留有独立诊断。新版已从独立项目进入 Play in Editor。见 Saved/RuntimeParity/main-37b356f8-a87-and-desktop-controls/report.json 和 Saved/RuntimeParity/main-2472238a-ph3-threat-readout/report.json。

手持 GYRO LOOK 的关闭、触控时开启、始终开启已通过 UE 5.8.4 实际战役视口中的模拟传感器验收，同时验证了触点、俯仰反转和暂停屏蔽。原生 Android 接口通过 Java 编译。真机方向和移动端打包仍待验证。记录见 Saved/RuntimeParity/main-37b356f8-exit-art-and-desktop-use/handheld-gyro-report.json。

固定 Unity 源 `37b356f8` 的 Settings 已按桌面、iPad 和 iPhone 的原版视口重建。桌面四页、图形说明展开、语言展开与收起、实际疏散图样张和手柄确认均通过 UE 5.8.4 DX12。iPad 在 2360×1640 实测点图、全屏、返回同一页。iPhone 在 2622×1206 实测打开手机样张、切换深色、写入当前设置并返回展开行。Windows 的手持输入预览还通过遮罩捕获、手柄先折叠再恢复、键盘 Esc 直接恢复、键盘 USE 实际重绑与手柄 USE／BACK 事务。视口和游戏输入证据见 Saved/RuntimeParity/main-37b356f8-settings-parity/dx12-settings-layout-and-input/ 与 dx12-bindings-power-and-terminal/ 下各项验收目录。iOS 低功耗使用系统与 Unreal 原生帧率接口，设备打包和实机验收仍待进行。
桌面的普通动效、系统减少动效、游戏内摄像机动效关闭已分别用三个独立进程通过。开关与逐帧位置由同一实际 Settings 模态读取。办公室 CRT 以固定原版 720×400 光栅核对四份内容的标题、C20 和 W18 字格，覆盖十种语言选择；日语、韩语和两种中文的 CRT 画面按原版回退到英语。挂接的原 CRT 通过阅读入口、记为已读、暂停时切换显示语言并保留阅读状态。对应 Editor/DX12 结果见 Saved/RuntimeParity/main-37b356f8-settings-parity/dx12-bindings-power-and-terminal/ 下的 desktop-normal-motion、desktop-os-reduced、desktop-camera-motion-off、office-crt-source-raster 和 office-crt-reader-path。
语言切换的原版挂件飞行、钥匙与挂件落位摆动，已在正常和系统减少动效两种 DX12 进程逐帧实测。普通视口读到挂件最大倾角 12.00°、钥匙 1.91°、落位挂件 5.74°。减少动效时三个角度均为零且无飞行。键鼠四方向依原版顺序重绑，松键生效，冲突需确认，Esc 保留进度，Backspace 恢复整组。独立回归确认 K 保留给接待遇拾取动作。桌面手柄通过 USE、SPRINT、BACK、ZOOM 四槽的绑定、交换、固定键拒绝和恢复默认，并读取旧版 USE/BACK 偏好。接待疏散图的中点使用 Unity 原版指定的 IBM Plex Mono 回退。记录见 Saved/RuntimeParity/main-37b356f8-settings-parity/ 下的 dx12-settings-motion-sampled、dx12-four-pad-and-graphics-defaults 和 dx12-settings-charm-and-motion。Win64 归档的启动器和游戏两个 EXE 均包含与原稿逐尺寸散列一致的图标，见 Win64-settings-motion-sampled/windows-icon-report.json。
COMFORT 切页首帧黄条已与 Unity 原图按像素对照。两边均在 x72–75、y264–311，共 192 像素。首次打开的错峰入场与控制图 DEFAULTS 二次确认均通过。桌面九槽键鼠共用一次配置事务，验证冲刺与前进跨槽交换、慢走锁定键、鼠标中键绑定 USE 和整组恢复。新旧偏好均经过重启取得真实 Interact 绑定，然后打开接待疏散图。END RUN、阅读缩放、原默认读图和被抓后重试已通过。Windows 独立 1080p 新档截图选中 ULTRA 和 VSYNC，另一个档的 60 FPS 上限仍能读取。程序记录见 dx12-settings-redeal-and-defaults-corner、dx12-settings-unified-keyboard 与 dx12-settings-keyboard-camera-and-auto。
iPad 2360×1640 的窗口验收分别通过普通和减少动效。全屏手机独占绘制，返回时右栏按原版 160 毫秒淡入，减少动效时立即恢复。iPad 图形全屏和 iPhone 手机流程均完成回归，分别见 dx12-settings-tablet-phone-handoff 与 dx12-settings-tablet-graphics-retake。Win64 Development 的真实战役入口通过语言挂件切换与复原，记录见 Win64-settings-motion-sampled/smoke-language-motion/index.json。手机和平板的录制来自 Windows 设备尺寸模拟。

手持展开行按 Unity 的 16pt 外侧边距绘制黄条与底板，正文起点保留。DX12 实拍的两端像素与 Unity 一致，iPhone 为 x222–233、起点 y672，iPad 为 x96–103、起点 y448。校正展开高度后的复拍给出 iPhone y672–995 共 324 像素、iPad y448–623 共 176 像素，均与 Unity 原图一致。iPad 的 SETTINGS 字形范围 y61–84 也与原图相同。iPhone 的字形范围为 y93–127，原图为 y91–126。正常与减少动效的手机回环、平板图形样张和手机触控均通过，见 dx12-settings-handheld-final-geometry/report.json。iPhone 手机、iPad 图形及普通与减少动效的 iPad 手机回环四项通过，见 dx12-settings-handheld-expanded-rail-retake/report.json。2360×1640 的真实 Slate 触控也通过场景缓冲 FloatRGBA → RGBA8 → FloatRGBA，实际保存场景选择并保留五项显示器设置，见 dx12-settings-windows-touch-scene-hdr-retake/report.json。独立的真实 PIE 验收确认 SDR 测试档在进入时使用 RGBA8，退出后恢复 Editor 的 FloatRGBA，见 pie-scene-hdr-lifetime/report.json。

桌面右下角恢复了原版末行、RESUME、END RUN 和返回的顺序。真实键盘和 Slate 手柄均通过，手柄还通过左摇杆向上恢复展开行和返回游戏。游戏状态保持原有入口。真实 Gamepad 活动后四页实拍通过，上栏 38px 肩键和首按帧的纸色填充与下移经过像素检查。完整全屏手机样张已通过 D-pad 首按、按住后的重复、重开仍按住时的抑制和左摇杆改变实际选项，见 dx12-settings-corner-and-tab-press/desktop-phone-real-input/index.json 与 dx12-settings-footer-motion-and-corners/report.json。独立 Editor 预览已在真实战役中打开 Graphics 设置，见 interactive-settings-preview.log。

桌面快捷提示改为从同步 Unity 的原版短语模板读取九种译文，再按占位符绘制对应键帽。Unity 源的 117 个已译短语均已核对。十种语言的桌面四页均通过 UE 实际 DX12 视口验收。德语实拍的右下角使用 FORTSETZEN，页脚使用 WEITER 和 WÄHLEN。对应证据见 dx12-settings-localized-hdr-retake/report.json 与 dx12-settings-remaining-languages/report.json。

UE 5.8.4 安装版在本机真实 DXGI 窗口通过 HDR scRGB 取帧，日志确认 RGB_FULL_G10_NONE_P709，原生交换链纹理为 FP16，纸白 300 nit。暂停背景与图形样张各有实际 GPU 回读，分别为 480×268 和 576×324，亮度方差大于零。正常 SDR 的菜单流程也已复验。证据见 physical-hdr-settings-editor/report.json。同一版 Win64 Development 在实际 DXGI 窗口通过 PQ／Rec.2020，交换链为 10 位 RGB10A2。暂停背景与 Graphics 样张通过 GPU 回读。包内游戏也通过语言挂件切换动效，启动器和游戏本体的七档图标与原稿散列一致。见 Win64-settings-layout-motion/settings-package-report.json。本轮汇总见 Saved/RuntimeParity/main-37b356f8-settings-parity/report.json。
桌面图形样张在 16:9 使用同一眼位与约 76° 的垂直视角。4:3 和 16:10 的 Unreal 窗口仍会裁窄小图的垂直取景，待核对保留相同渲染设置且不改变世界可见性计时的独立视图。Windows 游戏内 HDR RENDER 已接入场景色彩缓冲，普通 DX12 入口实测 FloatRGBA → RGBA8 → FloatRGBA，并保留显示器 HDR 和纸白配置。保存关闭后，以真实菜单、物理手机、水面平面反射和楼梯灯光稳定后的读图复验。较早时序的楼梯暗帧及对照仍保留。记录见 dx12-settings-production-scene-hdr-and-peek、dx12-settings-sdr-reopen-and-render 和 dx12-settings-sdr-landing-stable-lights。iOS 与 Android 的原生场景缓冲开关尚需实体设备验证。
EXIT 指示牌直接使用原版十种语言的贴图级别和两套实物网格。已根据原稿核对并校正 Unity DX12 读出行序。UE 5.8.4 两个实景帧分别显示 EXIT 和「出口」，双灯和透光像素测试通过，复烘焙 100 份资产哈希一致。暂停中切换十种语言已通过 UE 5.8.4 DX12 的 SignWorldText，见 Saved/RuntimeParity/main-37b356f8-settings-parity/dx12-bindings-power-and-terminal/exit-sign-paused-locales/index.json。STAIR A 钥匙牌在原出口挂钩和下层接待处通过十语言挂接验收，简中显示「楼梯 A」，其余九种语言按原版回退英语。两项记录见 Saved/RuntimeParity/main-37b356f8-exit-art-and-desktop-use/exit-sign-report.json 和 Saved/RuntimeParity/main-37b356f8-exit-art-and-desktop-use/stair-key-tag-report.json。

Use the project handoff and file claims before editing any shared paths. At the
start of a mapping slice, check the branch history and prior report against
the requested Unity SHA. Claim one slice at a time. Record scope, owner,
Unity SHA, Unreal commit or patch hash, input hash, engine version, exact
paths, result and next action. The Windows operator owns the acceptance run
while it is in progress. Other agents can work on different slices.

| Slice | State | Next action |
| --- | --- | --- |
| Kit_PhoneCradle geometry | Passed on UE 5.8.4 from f91d5bb7 and again from 25746aff. The latest run passed initial import, repeat import and both saved-asset reloads with sizes, anchors and collision verified. | Keep the pilot report with its input manifest and implementation fingerprint. |
| Bulk visual content | The current bridge manifest was verified against every imported static source. Unreal resolved all 576 FBX sources and 1,745 textures. Applied and reloaded 505 compatible sidecars. Generated 460 native materials and bound 5,808 slots. The Windows Editor release rebuilt 64 material profiles and passed 35 DX12 checks, including lamp metal, laylight prisms, both EXIT signs, door wear and pool water. The title base-color test reported a D3D12 virtual allocation budget warning in the full run and passed without warnings on its isolated repeat. These checks cover the named surfaces. The 15 original door leak meshes use a dedicated runtime material. The three deferred lamp slots are now bound to their native materials. | Review the remaining specialized sidecars. Integrate the WallBox's complete pool-room layout and lamp states. |
| Scene snapshot | Captured the initial 25 Unity chunks for seed 2554 and reopened the UE preview with 12,640 visible meshes. | Use this placement reference for visual checks. Three date overlays and 22 material bindings remain open. |
| Procedural runtime | UE 5.8.4 matched 486 chunks and 253,431 field comparisons, with zero differences, across three seeds and two revisions freshly exported from 25746aff. The opening and lower station use the current authored bindings, including 45 lower-station bindings. | Extend the fixtures to include Office Bullpen and controlled fallback cases. |
| Dynamic furniture | Runtime rooms use original office furnishings and records, and place furniture piles with their original meshes, collision boxes and room-marker avoidance. Native Office streaming and a 24-piece pile test using imported meshes and authored collision boxes passed. The pile solver matched 19,549 comparisons against the 140 Unity cases and physical builds. | Compare additional rendered rooms, wall receptacles, mesh LODs and office media. |
| Unlocked doors | The focused native test exercised the 0.12 s body lean, passable swing, chunk retirement, and the same open rest angle and direction on reload. Natural motion includes open swing and aimed pull. The two ordinary door variants use the imported veneer leaf, wood or steel casing, and hardware. During Relay damage, UE verifies the original M, D1 and D2 leak cards, their 0.12 s pulse, zero emission from a dark source fixture, and the original steel and wood frame replacements. The native E impact, Venezia fragments, and settled stream restoration also passed. The back-of-house rule selects the original free steel-louvre door, which retains its louvre in its dedicated damaged body and releases the correct shared steel debris. The crack's spotlight follows the original dark gate, 50 ms rise, 0.30 s flare end and one-second fade. | Compare additional damage families, dust and player-input traces. |
| Room surfaces and fixtures | The native preview uses the imported Lobby and Office surfaces and three authored fixture families. The desktop shadow selection uses 16 spots, a 9 m radius and 1.5 m hold. Streamed fog and the start-door lamp envelopes pass engine tests. The source-seeded troffer dust uses an additive material and a 32³ volume texture. DX12 verified 89 lamp rows across 576 occupied cells, with a 256-row atlas and 32 rows per solver batch. The same unquantized rows drive room tone. The Unity probe was exported in 26 directions, then used for native surface and fog ambient. DX12 verified Low analytic air and High desktop air in real occupied map cells. The High pass uses the original 16-step march, 35% render scale, and drifting 32³ noise. High uses a separate 96-row air-light table. Low reads the nearest 32 primary lamps. A real loaded scene used 87 authored fixtures with zero fallback volumes. Tests measured six-metre extinction, a red lens beyond slot 31, wall occlusion, and room-tone ambient applied before air. Authored worlds without suitable High inputs retain their existing fallback. Independent world motes use the 3,000-particle seeded field in High, Low and haze-off. All three paths passed DX12 depth, near-fade and visible-particle checks. Office pendant ceiling glow and pre-hang ceiling soil use the original imported overlays and real fixture state. A DX12 ceiling capture verified the lamp's 4%, 40% and full RGB emission while surrounding ceiling pixels remained stable. An L corner and a free wall end are closed by a drawn 8 cm piece (`FrontRoomsWallCorners`), as in Unity; the colliders keep their length. `FrontRoomsRenovation` dresses the renovated office borders with the original building-site finishes, slabs and tools. A ceiling grid with depth and rounded wall corners exist as a trial behind `-shellRelief`. | Compare the authored WallBox beam, dust and surface response in the pool district. |
| Start and reception | The Floor 1 planner matched the root and hash f958b4b47ceb8fb4 from seed 20656951. UE verified the 29 station props, one-way entrance, read gate, unique reception key, shared door commit and streaming persistence. Direct3D verified the handoff, three title warmup views, and the original station video decoding and powering off at the stair key take. The 29 props, the read gate and the reception key belong to the earlier opening, with the four first-room switches off; the campaign now opens on the 18 props and the one door of the Unity main line. The project opens directly into the campaign preview. The closed wired title door passes both render directions with 80.23% LIVE and roughly 0.24% DARK backlight transmission. The authored tempered pool porthole measured 85.09–85.38% LIVE and 0.07–0.10% DARK through the actual round opening. | Verify remote station audio routing and the full key-turn presentation. |
| EXIT and walkable stairs | UE 5.8.4 passed all nine descents from Floor 1 through Floor 10 against a Unity 6000.6.3f1 export from seed 20656951, with Tier 1 fixed. It compared floor seeds, EXIT faces and Waiting and Office station layouts, then verified key state, door timing, both ramp collisions and the 3.50 m rebase. Relay still armed on Floor 10 after the incoming stair had streamed out. The source seed 20656953 passed a second complete Floor 1–10 route starting with the one-cell fallback. The real key and floor collision, 1.40 m seal, 0.30 s blackout, zero rebase, replacement Office station and four-metre north-door latch matched the source route. Relay armed after the vestibule unloaded. The original EXIT chain passed the imported mesh, lock, key-shot lift and cancellation, release, timed fall and physical door crack gates. The stair and the vestibule are drawn from the original steel flights, landings, painted block walls, hose valves, riser, closers, hinges and signs over unchanged colliders, heights and timing. `FrontRooms.Stair.ShellFinish` and `.VestibuleFinish` compare what is drawn with what stops the player. | Verify audio presentation and safe-door pursuit cases. |
| Instanced preview materials | Set and saved the InstancedStaticMeshes usage on 14 generated surface and fixture materials. The DX12 gameplay startup showed no missing usage warnings. The material factory records the flag for future rebuilds. | Complete the remaining specialized effect slot bindings. |
| Phone art and behavior | UE 5.8.4 verified initial charge, charger pickup and card, low-battery warning, room trail, stored plan, and all five phone events through the game-side interfaces. The imported handset follows the desktop sway and LCD timing from 25746aff. In DX12, AUTO follows the player's room when held and samples 30 cm into the accessible side of the outlet when docked. The real campaign gate verified logical lamp modes, dock and undock, and the one-second refresh. | Verify the entire charging cycle on screen. Verify the remaining map controls and reader cues. |
| Office terminal | UE 5.8.4 DX12 verified the imported CRT, actual Unity memo, and phone filing that triggers B3. It also verified first-ACTIVE assignment across all four original content files and remembered the assigned content and read state after the CRT streamed out. Ordinary Office chunks now use the approved Setup A placement, and DX12 verified that the real CRT mounts, activates, unloads and returns at its original pose with its assigned content. | The native near-read sweep, 15 cm destination clearance, front-facing frustum and viewport activation budget passed. The pinned Unity campaign attaches no Office terminals. Its museum and touch test do. UE retains its campaign extension. The design target AT-T01 remains open. Across the original 100 seeds, Unity and UE geometry agree on 821 potential host rooms for 1,019 Office zones (80.57% upper bound before Setup A fit). The native selector held one host and a stable content key through 16,994 equivalent shift-order states. See Saved/RuntimeParity/main-2472238a-office-terminal-att01/report.json. |
| Windows | UE verifies crack memory, pane and frame collision, moving and resting Chaos fragments, the altered-neighbourhood overlap filter, foil hardware, and exact-section fallback window frames. The original solver yielded 20 matching fracture records. | Compare the finished glass look and contact behavior in a rendered playthrough. |
| Relay | The Night Shift mesh has three imported LODs and 36 authored bones. The 26 Unity rig cases and UE body, gait and sight tests passed. The live seed-20656951 map delayed first dispatch until the station gate, concealed the actor, then released at a rechecked stage after 3 seconds. The V4b pursuit fixture matched 57,620 comparisons across 2,880 Unity frames. An actual campaign run verified the generated barge heard by Relay, the player crossing the door, sight, pursuit and capture. Retrying through engine travel reloaded the real campaign map with the same seed and opening plan. The new run began before the title camera moved, cleared the prior keys and phone records, reset Relay and restored movement input. | Repeat the full sequence from additional seeds. |
| FMOD | A DX12 campaign PIE session loaded all five stock banks. Windows also loaded those banks for the native audio gate, resolved all 95 events in the versioned Unity cache, and matched their spatial and one-shot flags. The gate exercised the live listener, three global parameters, root bus pause and resume, Relay hum ownership and a spatial footstep. | Verify world mixes, device events and the complete Relay sound sequence during a campaign playthrough. |
| Lost help | UE 5.8.4 passed the live sheet read and the Floor 2 station and EXIT relocation. The route shortened from 240 m to 105 m. | Verify the full map update and guidance presentation during a playthrough. |

The live Scene 4 Structures pool preview stores the authored module library
and original map catalog. Unreal ranks candidate blocks, builds and repairs
the graph, applies the region and border overrides to its chunk cache and
recreates the 17 guide points when Play starts. The Windows commandlet
compared the full interior and outside cache for both variants at Unity
6000.6.3f1 seeds 20261001 and 20261002, and at seed 26 after Unity and Unreal
both rejected request 25. The same saved map also accepted the seed override
and actually started variant B at seed 26 through the ordinary game entry.

The portable C++ planner matched the ordered room recipe, 6,480 edges at
each of the initial and repaired stages, 15 repaired openings and all six
Unity hashes. Win64 matched 2,176 interior floor probes across the six
fixtures, including 315 stair-ramp probes, with zero height differences.
The source capsule passed the unlocked classic EXIT into its single-cell
well. The default live layout emitted 558 and 542 water-surface triangles
for A and B respectively, plus the original eight drop triangles for A.
The seven DX12 checks passed, covering the original player movement, wall
boxes, finishes, water and caustics, 24 dressing kits, and moving or
shortening valances to clear openings. The real A/B switch registered 37
then 40 valance housings, each with two oppositely aimed lights. It
retired the A lights and kept all 726 live floor probes at the source
height after adding the prop collision volumes.

Every view uses the Filmic curve with the values in `FrontRoomsGrade`. On an
HDR display the engine extends it through its ACES 2 output transform
(`r.HDR.Aces.Version=2`); version 1 has no inverse on UE 5.8.4 and shows
magenta. Changing the HDR settings while the display stays in SDR no longer
turns the picture black. A picture on a real HDR display is still unchecked.

The DX12 pool route subsequently verified all five interior fixture
families, with 127 registered fixtures in A and 115 in B. Each layout
keeps 12 dead troffers physically mounted. Shadow eligibility applies to
117 spots in A and 105 in B, with a maximum of 16 selected at runtime.
Both layouts also mount 42 underwater niches from the imported P2-A
kits. The two spa-step lights use the smaller housing and shorter cone.
The assembly test verified the rings, aimed spots, driven lenses and
component retirement when switching layouts.

The title's L03 housing and lens now sit beneath the ceiling plane by the
source mesh's upper bound plus 1 mm. The native title capture shows the
lit lenses after this adjustment. The source ceiling soil and housing LODs
follow the title hold until the entrance seals. The Office EXIT pendant
turns 90 degrees to clear the exit sign. DX12 verified that the housing
and its glow turn together and that the direct emitter remains centered.

The main campaign still passed 28 DX12 checks after the shared map cache
change. A separate runtime comparison of 243 chunks validated 126,720
fields without mismatches and exercised reception, title, windows,
revisited vestibules and the route through floor 13 with the Unity
reference.

The 25746aff Windows build matched all 486 procedural fixture chunks
and 253,431 comparisons across both revisions freshly exported from
25746aff in Unity 6000.6.3f1. It passed 33 headless UE tests. Direct3D 12 decoded
the station clip, opened the native WATCH interaction and released it
when the stair key was taken. Five DX12 tests also verified the map
room-tone field and surface ambient on the same pixels, including the
0.30 dark-room floor, title overlap and unchanged unbuilt cells. The
title lamp clock matched 90,000 Unity lamp frames across 15 cases.

The campaign wallpaper uses the original 8 ambient and 16 directional
print frames. The source comparison matched 110,592 chase grid slots,
70 cue timing checkpoints, and 37 ambient print timing checkpoints.
The live campaign emitted its first wallpaper chase wave in the Relay
pursuit gate. DX12 distinguished both directional orientations and the
ambient frame on the actual wall material. Across-route walls retained
their baseline pigment. The phone gate passed both the held and docked
LCD paths with the authored meshes and coverage textures.
Native lamps and imported lenses use these clocks through the opening
and handoff, and DX12 rendered the default Tour with all three warmup
views. The generated title lens set has nine materials.
The Windows preview uses the authored desktop Tour after verifying its required
packages. All 11 authored families, 624 meshes, 917 LOD groups and 159
materials are bound. Direct3D 12 confirmed the desktop default, Pool and Dock
passage, and three rendered warmup views. The title still allows explicit
programme selection.

Windows writes the cradle `report.json` and stage logs under
`Migration/Unreal/Saved/PhoneCradlePilot/`. The campaign report and Editor automation logs are under `Migration/Unreal/Saved/RuntimeParity/`. Use the existing pilot runner for repeat import.
The detailed commands are in [Unreal migration tools](../Tools/UnrealMigration/README.md).
Report the actual UE patch version. Update this handoff from the result so
another agent continues with the first unfinished check.

---

审计日期：2026-10-04（PDT）  
审计对象：`Frontrooms3D/`  现有 Unity 工程  
Unity：`6000.3.10f1`；渲染：URP `17.3.0`  
Git HEAD：`70644f0`（与 `origin/main` 同步；工作树另有未提交改动）

## 结论先行

这个项目可以迁移到 Unreal，但不能通过“导入 Unity 场景”完成。它的场景、房间、地图、道具碰撞、Relay、HUD 和大部分音频触发都是运行时代码生成的；真正需要迁移的是一套确定性游戏系统和一批原始资产。

你已选择 **桌面优先（macOS/Windows）**，并要求 **行为等价，同时利用 Unreal 把视觉升级到更高纹理和电影质感**。因此目标不是逐像素复刻 URP，而是把玩法、节奏、可读性、状态时序和交互保持在 golden baseline 内，再用 UE 的材质、灯光、反射、雾和后期建立更高规格的画面。建议建立独立的 UE5 项目，用 **C++ 保留确定性核心，Blueprint/UMG/Data Asset 负责编辑和表现**。Unity 工程继续作为行为基线，直到 UE 版完成逐层验收。当前机器没有发现 Unreal Editor/UnrealEditor 可执行文件，只有 `/Applications/Epic Games Launcher.app`，因此本轮完成的是源审计、迁移规格和验收契约；没有虚构一个已经导入或打包成功的 Unreal 项目。

“完整迁移”必须先锁定发行目标：UE 适合 Windows/macOS/Linux 桌面和移动端；现有 WebGL 不能直接作为 UE 的同一目标继续交付。若浏览器版本是硬要求，应保留 Unity WebGL 或另做 WebGPU/Pixel Streaming 路线，不应把它写成 UE WebGL 已完成。

## 1. 审计边界和当前状态

### 1.1 权威源

- 当前唯一 Unity 源工程：`Frontrooms3D/`。
- 启动场景：`Assets/Scenes/FrontRooms3D.unity`，`EditorBuildSettings.asset` 只启用这一场景。
- 关卡配置：`Assets/Levels/FrontRoomsLevel0.asset` 和四个 `Assets/Levels/Modules/*.asset`。
- 运行逻辑入口：`Assets/Scripts/FrontRooms3DGame.cs`、`FrontRoomsRoomStream.cs`、`FrontRoomsMap/`。
- 不能把根目录的 `Builds/`、`Library/`、`Temp/`、WebGL 输出或旧的 2D MVP 当作源。

### 1.2 工作树风险

`git status` 当前不是干净状态。已修改/未跟踪内容包含：

- `FrontRooms3DGame.cs` 的 InputSystem、移动端、自动基线和 Relay 噪声路径；
- `FrontRooms3DGame.Baseline.cs`、`FrontRooms3DGame.Mobile.cs`；
- `FrontRoomsMap/FrontRoomsRelayDirectorPolicy.cs` 及测试；
- `Scripts/Input/`、移动端计划和基线脚本；
- Relay、触控、可视聊天和交互研究文档。

审计后工作树又出现了 `Assets/Scripts/Office/FrontRoomsOfficeKit.cs`、`Packages/manifest.json` 的修改，以及 `Assets/Scripts/Media/`、`Assets/StreamingAssets/FrontRooms_Ad_01.mp4` 等新内容；最终迁移清单必须以冻结时重新执行的 `git status` 为准。`com.unity.modules.video` 和 MP4 不能漏进媒体清单。

迁移前必须把这批差异标为 `migration-freeze`，逐项决定进入 UE 的版本。不能只 checkout HEAD，也不能把所有未提交实验代码自动并入。当前工作树状态的证据是 `git -C Frontrooms3D status --short`。

### 1.3 已有证据和不能过度宣称的内容

已有自动证据：

- `Logs/FrontRooms/level-verification.json`：8/8 关卡数据检查通过；
- `Verification/map-verification-latest.json`：100/100 seed 的网格/可达性检查通过；
- `Verification/relay-nav-test.json`：60/60 Relay 导航试验通过；
- `Verification/race-slice-latest.json`：抽象竞速图的结构检查通过；
- `Verification/main-autopilot/report.json`：seed 2554 的自动流程被捕获，平均约 58.7 FPS，但存在约 1440 ms 的地图交接尖峰；
- `VALIDATION.md` 明确写着，headless 第一人称路线不能可靠退出，人工完整游玩和 Windows 构建没有完成。

这说明数据层和一部分测试层可迁移，不能证明 Unity 当前产品已完成，也不能直接当作 UE 运行时通过。`Documentation/VERIFICATION_LOG.md` 仍记录了玻璃、门、钥匙、Relay 破门、G14 RT 等 FAIL/FLAG/WAIT-RED 项；这些应作为 UE 的回归清单，而不是被当成已完成内容。

### 1.4 已发现的陈旧入口

- 根目录 `Verification/project-import.log` 仍指向已经弃用的 `FrontRooms3DMVP`，不能作为当前工程导入证据；
- `README.md`、`LEVEL_DESIGN_GUIDE.md`、`UNITY_EDITOR_WORKFLOW.md` 的部分段落仍引用不存在的 `Assets/Scripts/FrontRoomsLevel.cs`；当前实际关卡入口是 `FrontRoomsLevelProfile`/`FrontRoomsMapWorld`；
- `ProjectSettings/ProjectSettings.asset` 仍有旧 2D template metadata 和不存在的 `Assets/Scenes/RedScene.unity`；
- `Assets/Editor/FrontRooms3DBuild.cs` 的旧 macOS 路径会把 URP pipeline 置空，只有 CloudBuild 路径保持 URP；迁移基线应以 CloudBuild 配置或修正后的构建脚本为准；
- `Documentation/WEBGL_BUILD.md` 仍含旧本机路径，不能作为可复现的发布命令。

这些陈旧入口不改变 UE 目标，但会让“从哪里迁移、哪个 build 是基准”产生误判，应在 P0 冻结时单独清理或标注。

## 2. 工程规模和资源盘点

### 2.1 代码和工具

| 区域 | 当前规模 | 迁移含义 |
|---|---:|---|
| `Assets/Scripts` | 63 个 `.cs`，约 26,249 行（含 `.meta`/其余文件约 135 个） | 需要 C++ 核心重写；不能按 MonoBehaviour 一对一机械翻译 |
| `Assets/Editor` | 45 个 `.cs`（含 `.meta`/其余文件约 116 个），约 14,921 行 | Level Designer、验证器、构建器要改为 UE Editor Utility/Commandlet/Automation |
| `Packages/manifest.json` | InputSystem 1.18、uGUI 2.0、Physics、JSON、URP 17.3 等 | 没有 Addressables、VFX Graph、Cinemachine 或网络包；迁移面集中但运行时自建系统很多 |
| 场景 | 3 个当前作者场景，另有 `_Recovery/0.unity` 恢复场景 | 场景本身很薄；主要内容运行时生成 |
| 运行生成 | Title 房间池、地图 chunk、灯、门、窗、道具、钥匙、Relay | 必须先迁移数据和生成器，再做 UE Level/Blueprint 表现 |

### 2.2 资产

`Assets` 中约 2,154 个文件（含 `.meta`）。无 `.prefab`、`.anim`、`.controller`；这点很关键，因为不存在可直接批量转换的 prefab/Animator 图。

| 类型 | 数量/内容 | UE 处理 |
|---|---:|---|
| FBX | 123（10 个 Office 模型、约 113 个 Kit 道具） | 按 FBX 2020.2、单位/轴向、LOD、碰撞重新导入；不能只拖入 Content Browser |
| JSON sidecar | 114 | 解析为 `UPrimaryDataAsset` 或导入后的 DataTable，保留 bounds、collider boxes、anchors、supports、pile、LOD 元数据 |
| PNG | 209；其中约 166 张表面纹理 | 按 A/N/S/E/M/P 后缀分组设置 sRGB、法线和通道语义；A/N/S 不能批量按同一规则导入 |
| MAT | 91 | 84 个使用 `FrontRooms/Surface`，4 个 `FrontRooms/Glass`，另有 URP Lit/builtin；全部重建为 Material Function + Material Instance |
| EXR | 4 个 zone reflection cubemap | 转为 UE Reflection Capture/Lumen 输入，并重写跨 zone 混合 |
| 字体 | Resources 中 3 个运行时字体；Assets/Fonts 另有参考字体集合 | UE Composite Font/Slate 字体资产；保留 OFL 许可和 fallback |
| SVG/PNG 品牌 | 14 个 glyph/lockup SVG、logo PNG | UMG/Slate 分层 logo，重做 trailing-S 动画和白色材质 |
| Shader | Surface、Glass、Reflection、Volumetric、WhiteLogo、RT prepass/composite 等 | URP shader 不能自动变成 UE 材质；逐项重写节点/Custom HLSL |

`FrontRoomsKitLibrary` 的真实材质映射来自 FBX 子材质名和 `Resources/Surfaces/<slot>.mat`，而 `materials_manifest.json` 当前为空数组；UE 导入脚本不能依赖这个 manifest，应该以 FBX slot + JSON sidecar 建立显式映射。

当前 `FrontRoomsSurface` 还引用 `_FR_Print` Texture2DArray，但 checkout 中没有 `Assets/Resources/Print/`、`FR_Print_HardEdge.asset` 或 `.print.json`；相关 staging 只在 `Tools/print/unity_staging`。迁移前必须固定 print slice、编码、mip 和 BC5/R8G8 规则，否则“更高纹理”会建立在缺失源数据上。

`Tools/Blender` 仍保存 Blender 源文件和导出脚本；`Tools/lookdev/cc0_src` 本地约 245 MB、65 个 ZIP 且未被 Git 跟踪。若迁移要求可重建高规格 lookdev，P0 必须把这些外部源、许可证和导出版本固定成独立资产包，不能只把已经导出的 FBX/PNG 视为完整源。

Office/Kit 的部分实例会在 Unity 运行时强制 `scale * 100`。UE 使用厘米单位（1 m = 100 uu），必须通过导入预设和一组尺⼨ golden test 验证，不可凭肉眼修正。

## 3. 当前运行时架构

### 3.1 主流程

`FrontRooms3DGame` 是 2,789 行的 orchestrator，工作树还有 Baseline/Mobile partial。Phase 为 `Title → Playing → Paused → Caught`。Awake 创建字体、HUD、音频、标题房间和预热地图；Update 读输入、驱动 Player、地图、Relay、镜头、HUD 和事件。

UE 拆为：

- `AFrontRoomsGameMode`：run phase、seed、胜负和重试；
- `AFrontRoomsPlayerController` + `AFrontRoomsCharacter`：鼠标/键盘/触控、移动、冲刺、体力、眼高；
- `UGameInstanceSubsystem`：设置、日志和未来存档 schema；
- `UFrontRoomsInteractionComponent`：line trace、门/窗/钥匙交互；
- `UFrontRoomsCameraDirector`：base eye、head-dip、glass/vault/caught shots；
- `UGameplayMessageSubsystem` 或项目内 typed dispatcher：替代 C# static events。

### 3.2 Title 房间流

源码当前固定房间池以 `FrontRoomsRoomStream` 为准（读取源码中的 `MaxRooms`，不要沿用旧 README 的 3-room 描述）。流程是 Lobby → Shift → Office → Run → Exit，门约 0.9 秒，长距离时做约 192 m 的坐标 rebase，Space/Enter 后在门口把控制交给玩家。

UE 实现为 `AFrontRoomsRoomStreamActor` + 五个可回收 slot。C++ 决定 readiness、序列、rebase、handoff；Level Sequence/Timeline 只负责门、灯和 logo 表现。必须先写 title lifecycle 测试，再制作美术版本。

### 3.3 Level 0 地图和模块

`FrontRoomsMap` 是 3 m cell、24 m chunk（8×8）的 deterministic infinite grid；`FrontRoomsMapWorld` 按 budget 生成 shell、地板、天花、碰撞、灯、门、窗、钥匙和 Office/pile dressing。四个模块是：

- `Low_Storage_2x3`；
- `L0_WaitingRoom_4x3`；
- `Office_Bullpen_4x4`；
- `Tall_PillarHall_6x5`。

UE 结构：

- `FGridCoord/FMapHash/FMapChunk/FZoneInfo` 等纯数据结构；
- `UFrontRoomsLevelProfile` / `UFrontRoomsRoomModule`（Primary Data Asset）；
- `UFrontRoomsWorldSubsystem` 负责 seed、chunk 生命周期和状态表；
- `AFrontRoomsChunkManager` 负责 ring/buildRadius、异步生成、Drop/Rebuild/Shift；
- 静态 shell 优先 Static Mesh/HISM，必要时 ProceduralMesh；道具优先 HISM；碰撞按 sidecar 生成 simple boxes；
- PCG 仅用于装饰，不能让 PCG 改变 gameplay graph 或 seed 结果。

要保留 `MapHash` 的 salt/revision、模块 rotation、tier 权重、KeySpot/RelayEntry marker 和 lamp override。每个 seed 的 JSON golden 输出必须在 Unity/UE 之间一致。

### 3.4 玩家、交互、镜头

当前合同：眼高 1.62 m，walk 3.2 m/s，run 5.5 m/s，Reach 2.4 m，冲刺约 5 秒，恢复延迟 1 秒；WASD/arrows + mouse、Shift、E、Space/Enter、Esc、O、R、S；门/玻璃/钥匙/笔记/暂停/结果页都由同一输入 facade 读入。

UE 使用 Enhanced Input：`IA_Move`、`IA_Look`、`IA_Sprint`、`IA_Use`、`IA_Start`、`IA_Pause`、`IA_Settings`、`IA_Restart`、`IA_ShotBack`，桌面和触控分别用 Mapping Context。不要把旧的 `Input.GetKey*` 式散读逻辑搬过去。

门、窗、钥匙分别做 `AFrontRoomsDoor`、`AFrontRoomsWindow`、`AFrontRoomsKey`。门的单向/锁定/钥匙/Relay 破门状态机要保留；玻璃的 hold/tap、crack stage、0.6 s vault 和运行内 break record 要保留。Motion Warping/Montage 可作为表现层，曲线和碰撞状态仍由 C++ 驱动。

### 3.5 Relay

当前活跃路径是 `FrontRoomsMapHunter`（约 1,109 行）+ `FrontRoomsRelayRig`；旧 `FrontRoomsHunter` 线性 brain 与 `FrontRoomsMaze`/`FrontRoomsRace` 需要先标 legacy。Relay 状态包含 Dormant、Listen、Wander、Hunt、Search、Chase、BreakDoor；路径是自定义 cell BFS + 0.25 m detour，含 sight/hearing、door rule、wall/glass、body-fit、leash 和 relay entry。

UE 第一版必须保留这套自定义逻辑为可测试的 `UFrontRoomsHunterBrain`，由 `AFrontRoomsRelayCharacter` 执行移动。Behavior Tree/StateTree/EQS/NavMesh 只能做表现或优化；直接换成 NavMesh 会改变穿门、听声、失去视线和卡位行为。现有 primitive rig 没有 Animator/clip，需用 Skeletal Mesh + Control Rig/Anim Blueprint 或先用组件化 primitive 复刻 procedural gait；最终生产 rig 的 24–36 bone、Idle_Listen/Walk/Run/Stagger 目标属于后续资产阶段。

### 3.6 UI、字体、输入设备

Unity UI 是运行时 UGUI + UI Toolkit 混合，包含 room/threat HUD、crosshair、prompt、hold bar、stamina、key、captions、pause/settings/caught、触控 safe-area 和分层 logo。UE 用 UMG/CommonUI（Slate 只用于底层字体/矢量支持）拆成 `WBP_Title`、`WBP_GameHUD`、`WBP_PauseSettings`、`WBP_Caught`、`WBP_TouchControls`。字体和 1920×1080 / 72 px margin / 12-column rhythm 作为设计 token，不要在迁移时把 HUD 改成默认 UE 样式。

### 3.7 音频

FMOD 是实际音频路径；Unity `AudioManager.m_DisableAudio=1`，legacy AudioSource 不应迁移。源项目有 `FMOD/FrontRooms/FrontRooms.fspro`、5 个 banks（Master/Ambience/Music/SFX 等）以及 31 个事件、3 个全局参数（Tension/Zone/Tier）、多路局部参数和总线。

优先使用 FMOD Studio UE plugin：保留 `.fspro`/源素材，按 UE 平台重建 banks，再由 `UFrontRoomsAudioSubsystem` 把 typed gameplay events 接到 `StudioEventInstance`。不能把 Unity 的 `.bank` 当普通音频拖入 UE，也不能搬 Unity FMOD native binaries。若改用 MetaSounds，必须手工重建 31 个 event、bus、参数、衰减、遮挡、loop 和 snapshot，工作量单独估算。

### 3.8 渲染和原生插件

URP Forward+、HDR/MSAA、fog、post、zone cubemap、Surface/Glass/Reflection/Volumetric shader 要全部重做为 UE Material/Material Function、PostProcessVolume、Reflection Capture/Lumen 等。

`NativePlugin/FrontRoomsMetalGlassRT` 是 macOS 专用 Objective-C++/Metal + dylib，不是可移植的 UE plugin。审计记录它在当前 Unity main 中对窗口玻璃 coverage 为 0，却增加了约 1.56 ms p50 / 5.66 ms p99 主线程和 1,271 次 mesh/BLAS 上传（`VERIFICATION_LOG.md` VL086/VL087）。UE 基线不要依赖它；先用 Lumen/Reflection Capture/屏幕空间方案完成玻璃可读性，再把硬件 RT 作为可选质量档并重新测量。

## 4. Unity → Unreal 映射表

| Unity | Unreal | 迁移方式 |
|---|---|---|
| `MonoBehaviour` orchestrator | GameMode/GameState/Character/Subsystem/ActorComponent | 拆职责，保留事件合同 |
| `ScriptableObject` profile/module | `UPrimaryDataAsset` / DataTable | C# 字段导出 JSON，再由 Editor Utility 生成资产 |
| `Resources.Load` | SoftObjectPath / Asset Manager / Primary Asset | 显式注册，不能继续隐式按字符串搜索 |
| `FrontRoomsMapWorld` | WorldSubsystem + ChunkManager | 先 C++ 确定性，再 HISM/ProceduralMesh 表现 |
| `FrontRoomsRoomStream` | 五 slot RoomStream Actor + Level Instances | 固定池、门 readiness、rebase、handoff 全部由代码控制 |
| CharacterController | Character + CharacterMovementComponent | 单位、碰撞半径、step offset 逐项对齐 |
| 自定义 hunter BFS/A* | 可测试 C++ brain + Relay Character | NavMesh 仅优化，不替换 golden 行为 |
| UGUI/UI Toolkit | UMG/CommonUI/Slate | 保持 HUD 信息层级、字体和安全区 |
| InputSystem facade | Enhanced Input | 输入 trace 作为跨引擎 golden |
| FMOD Unity | FMOD Studio UE plugin | 重建 UE banks；不搬 Unity plugin binaries |
| URP Surface/Glass | UE Material Functions/Instances | 按 A/N/S/E/M/P 语义导入纹理 |
| URP post/fog/reflection | PostProcessVolume/Lumen/Reflection Capture | 区域过渡需要自定义 blend |
| Metal dylib | UE optional renderer path | 不进入 baseline；重做并单独验收 |
| macOS/WebGL build scripts | UE packaging/automation | WebGL 需保留 Unity 或另做浏览器路线 |

## 5. 分阶段完整迁移路线

### P0：冻结和基线（必须先做）

1. 把 Unity 工作树提交或打 tag，命名为 `unity-migration-freeze`；列出 HEAD 与未提交差异。
2. 排除 `Library/Temp/Logs/UserSettings/Builds` 等生成物，只保留源码、资产、FMOD 源、验证报告和工具。
3. 固定 golden seeds：`2554`、`20388`、默认 profile seed `20261001`；导出 8×8 chunk JSON、module selection、edge/key/lamp state、title lifecycle、input trace、Relay state trace、门/玻璃 trace、FMOD event trace。
4. 把现有 FAIL/FLAG/WAIT-RED 分为“必须等价”和“明确重做”，不要在迁移中掩盖问题。

### P1：UE 空项目和数据层

1. 安装并锁定团队 UE5 版本；建立独立 `FrontRoomsUE.uproject`，不覆盖 Unity。
2. 创建 `Source/FrontRooms` C++ 模块、`Content/FrontRooms/{Core,Maps,Modules,Props,Materials,UI,Audio,FX}` 目录。
3. 写 JSON 导出器：`FrontRoomsLevelProfile`、四个 `RoomModuleData`、114 个 sidecar、Race spec、设置和运行时常量。
4. 写 UE Data Asset importer，建立 asset name → mesh/material/collider/anchor/support 的显式索引。
5. 先跑 Commandlet/Automation：同 seed 的地图 JSON 必须逐字段一致。

### P2：地图、Title 和玩家

1. 先完成 deterministic grid/chunk/generator/validator，再做视觉。
2. 用 HISM/Static Mesh 建 shell、灯、门、窗、key；用 Level Instance 或自定义 chunk pool 做 streaming。
3. 完成五 slot Title、门 0.9 s、rebase、Space/Enter handoff、map readiness/close。
4. 完成 Character、Enhanced Input、sprint/stamina、line trace、pause/retry/caught。
5. 用 Functional Test 复现 door/window/key/vault/locked prompt。

### P3：Relay 和镜头

1. 直译 `FGridCoord`/route/sight/hearing/door break/leash/search 等纯逻辑到 C++。
2. 以相同 seed + 相同输入 trace 对齐 state transition、route cells、catch distance、door blow 时间。
3. 先用组件化 primitive rig 达到行为等价，再导入生产 skeletal rig/Control Rig/AnimBP。
4. 迁移 CameraRig 的 base eye、head dip、glass shot、caught shot 和 FOV/shake。

### P4：资产、材质、音频和 UI

1. FBX 以 1 m = 100 uu、UE 坐标/法线/LOD 预设批量导入；先做 10 个代表 kit 的尺寸和碰撞验收，再批量导入其余 113 个。
2. 重建 Material Functions：world-projected surface、packed A/N/S、emissive lens、glass/grime、zone tint、logo。
3. 导入三套运行时字体和 logo 分层，完成 UMG 状态页面和 touch safe-area。
4. 接入 FMOD UE plugin，重建 banks 并验证 31 events、3 globals、local parameters、3D occlusion/listener。
5. 重新做 zone reflection、fog、post、volumetric beam；不要把 Unity RT 当硬依赖。

### P5：平台、性能和发布

1. 桌面首发：Windows 优先打包，macOS 开发/打包；UE 官方打包文档覆盖 Windows/macOS/Linux 桌面目标。
2. 移动端只在触控 UI、FMOD bank、内存、纹理和动态灯预算通过后做 iOS/Android。
3. 浏览器目标单独决策：保留 Unity WebGL，或做 Pixel Streaming/WebGPU 客户端；不把“UE WebGL”列为默认交付。
4. 用 Unreal Insights、Stat Unit、GPU Visualizer 和 FMOD profiler 建立桌面/移动预算：目标 60 FPS，交接和 chunk build 不得出现秒级尖峰。

### P6：并行验收和弃用 Unity

1. 同 seed、同输入 trace、同 resolution 分别截图 Unity/UE；行为允许按帧容差，地图/数据要求字节级一致。
2. 人工逐项走 Title → Shift → Office → Run → Exit、钥匙门、玻璃、Relay 听声/追逐/破门、pause/retry/caught、字幕和触控。
3. 只有 UE 桌面包、音频、性能、崩溃日志和回归套件全部通过，才把 Unity 标成 legacy；不要先删除 Unity 源。

## 6. 验收标准

### 数据和确定性

- 同一 seed 的 zone、chunk、module、rotation、edge、key、lamp、marker、branch 输出逐字段一致；
- 100 seed validator 通过：可达性、钥匙/门顺序、无非法边角穿越、模块边界和灯状态；
- streaming 的 Build/Drop/Rebuild/Shift 不改变已记录的 gameplay state；
- title 五 slot、handoff、rebase 事件顺序一致。

### 行为

- 同一输入 trace 的 phase、position、zone、tier、stamina、door/window/key 状态一致；
- Relay state、听声半径、失去视线、search、chase、break-door、catch distance 与 Unity golden trace 在约定帧容差内一致；
- 碰撞、门缝、玻璃 hold/tap/crack/vault、prompt 和镜头锁定均有 functional test。

### 视觉和声音

- 1920×1080 桌面截图至少覆盖 title、五类房间、Office、Run、Exit、door/key/window/Relay；
- 纹理色彩空间、法线方向、单位、LOD、碰撞尺寸、字体 fallback 通过代表 kit 和代表房间检查；
- FMOD 31 event、3 global parameter、bus routing、3D attenuation/occlusion 全部 resolve；
- 玻璃反射以 UE baseline 方案验收，RT 作为可选档；不得以 Unity 当前 RT coverage=0 的路径作为“已迁移”证据。

### 发布和平台

- Windows/macOS 桌面包可以启动、读取 bank、进入完整 route、退出并生成日志；
- 触控 UI 在至少一台真实设备上验证；
- Web 目标明确写成 Unity WebGL 保留、Pixel Streaming 或另做 WebGPU，不能标称 UE WebGL 已完成。

## 7. 当前不可自动迁移/需要人工重做的项目

1. Unity YAML 场景中的运行时生成内容：没有一个安全的“场景导入即完成”路径。
2. C# gameplay/AI/editor code：需要 C++/Blueprint/UMG/Editor Utility 重写。
3. URP custom shaders、UI Toolkit SVG logo 动画、zone reflection blend。
4. Metal Objective-C++/Metal RT dylib。
5. FMOD Unity integration、platform binaries、bank 加载桥接。
6. Procedural Relay rig 和不存在的 Animator clips。
7. Resources.Load 隐式资源系统、JSON sidecar 碰撞和 kit material remap。
8. 现有 WebGL 发布链；UE 不能直接承担同一 WebGL 交付承诺。

## 8. 电影质感升级的边界

视觉升级应发生在行为基线通过之后，并有单独的“表现层预算”，避免用更重的资产掩盖地图或 AI 回归。建议顺序是：

1. 先保留 3 m cell、门/窗/钥匙/Relay 的 gameplay collision 和镜头 framing；
2. 再把灰盒 shell 换成高规格模块化墙、地毯、天花、门五金和 Office kit，补齐真实碰撞、LOD、Nanite/非 Nanite 质量档；
3. 用高分辨率 A/N/S/E/M/P 纹理、Material Functions、局部污渍/湿度/磨损和 decal 层重建墙、地面、玻璃和金属；
4. 用 Lumen/Reflection Capture、体积雾、局部 fluorescent flicker、contact shadow、Post Process 和可选硬件 RT 提升镜头质感；
5. 用 Control Rig/AnimBP 做 Relay 的 Idle_Listen、Walk、Run、Stagger 和门破坏动作；
6. 每一次升级都必须通过“同一输入 trace 下的状态/碰撞/交互不变”和“Windows/macOS 目标帧率、内存、加载尖峰不超预算”两组门槛。

UE 版的电影质感不等于把所有灯改成动态、把所有几何都设成最高档。标题流和地图的 24 m chunk、五 slot pool、16 m light radius、阴影范围、材质实例数、LOD/HLOD 和异步 chunk build 要先形成明确预算；否则会重现 Unity 当前 Office dress 交接约 1.44 s 的尖峰。

## 9. 首个可交付切片

真正开始 UE 实现时，第一切片应限定为：**一个可运行的 UE 桌面 build，保留五房 Title、一个固定 seed 的 Level 0 chunk、第一人称移动/冲刺、一个可开门、一个可拾 key、Relay Listen→Chase、UMG HUD 和一条 FMOD footstep/door 事件**。它通过 P0/P1/P2 的 golden tests 后，再并入其余模块、玻璃、Office dressing、移动端和高质量反射。

这样可以把“完整迁移”拆成可审查的行为闭环；在没有 Unreal Editor、且 Unity 工作树仍有未提交差异时，直接声称已经全部迁移是不可靠的。
