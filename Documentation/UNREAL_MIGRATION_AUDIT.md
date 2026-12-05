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

在移植目标活动期间，每四小时在 Windows 映射工作树执行一次 `git fetch origin main`。记录检查时间和远端 SHA，与已纳入映射的 Unity 源版本比较。发现新提交时，先保留本地未提交工作，核对整个提交范围，把新源整合到 `unreal-mapping`，再继续移植。受影响的导出和验收使用新的源 SHA，历史报告保留原 SHA。遇到冲突时保留双方内容。整个过程保留 `main` 原工作树，由项目所有者负责提交和推送。

2026-12-05 18:35 UTC，Windows 映射分支已从 `25746aff` 快进到 `ba1e6b100a266e824ca433e37c52952123f20eb6`，与本次获取的 `origin/main` 一致。新提交改动 162 个文件，包括标题房间的空气与灰尘、接待区门和钥匙、手机手势与阅读提示。30 个原有的本地受跟踪文件改动全部保留。逐个比对 Git 原始内容后，162 个文件均一致，其中 126 个在 Unity 项目目录。下述使用 `25746aff` 的验收对应上一版源。

新版导出器测试通过 24 项。UE 5.8.4 导入了 11 组新增 FBX，产出 42 个原生包。隔离材质工厂加载了 1,745 张纹理、461 个材质，绑定了 5,918 个网格槽位，错误数为零。新模型的未匹配槽位为零。仍由独立标题流程处理的 137 个槽位分属 TitleDoors（29 个）和 TitleVignettes（108 个）。新模型与夹丝玻璃经文件哈希核对已放回映射工程。接待区钥匙、门与灯光的游戏内对照另行验收。

Windows 在同一源版本上完成了双门、触控和办公室玻璃候选的验收。接待区入口两扇叶片独立碰撞，使用原模型和 BUSINESS HOURS 铭牌。慢步接触会按原时序停顿、限速和缓慢推门。锁门的两次镜头偏移通过实际 DX12 试玩，键盘交互射线与输入角度保持稳定。办公室玻璃淡化使用原纹理和原生着色器，实际 SM6 检查通过。开局、接待、楼层与窗户各自通过命令行验收。Editor 预览以通过验收的资源包和模块文件打开，仍以该进程的 SDR 输出显示。

随后修复了连续换图时，墙纸和插座面板的临时材质使旧关卡无法回收的问题。开局、接待、13 层路线和破窗验收可在一个 UE 进程顺序跑完。单独复验的 DX12 壁纸读数与修复前一致，墙面设备的区块和原生外观测试通过。

Run! 在这版 Unity 的主战役中默认关闭，Scene 4 中保留独立试验场。移植中的布局和退墙都按原规则校验。普通走廊与已编译 Unity 原程序集对比了 320 次卡组抽取、5,184 次选址、126 条绕路，以及 252 个受影响区块。T1 和 T2 的退墙时序比对了 177,786 个时间样本，另用原 C# 状态机验证了 12,000 帧和 448 条有位置的声音信号。Scene 4 的 Unreal 关卡接线和实际游玩仍待验收。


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

### Handoff between agents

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
| Room surfaces and fixtures | The native preview uses the imported Lobby and Office surfaces and three authored fixture families. The desktop shadow selection uses 16 spots, a 9 m radius and 1.5 m hold. Streamed fog and the start-door lamp envelopes pass engine tests. The source-seeded troffer dust uses an additive material and a 32³ volume texture. DX12 verified 89 lamp rows across 576 occupied cells, with a 256-row atlas and 32 rows per solver batch. The same unquantized rows drive room tone. The Unity probe was exported in 26 directions, then used for native surface and fog ambient. DX12 verified Low analytic air and High desktop air in real occupied map cells. The High pass uses the original 16-step march, 35% render scale, and drifting 32³ noise. High uses a separate 96-row air-light table. Low reads the nearest 32 primary lamps. A real loaded scene used 87 authored fixtures with zero fallback volumes. Tests measured six-metre extinction, a red lens beyond slot 31, wall occlusion, and room-tone ambient applied before air. Authored worlds without suitable High inputs retain their existing fallback. Independent world motes use the 3,000-particle seeded field in High, Low and haze-off. All three paths passed DX12 depth, near-fade and visible-particle checks. Office pendant ceiling glow and pre-hang ceiling soil use the original imported overlays and real fixture state. A DX12 ceiling capture verified the lamp's 4%, 40% and full RGB emission while surrounding ceiling pixels remained stable. | Compare the authored WallBox beam, dust and surface response in the pool district. |
| Start and reception | The Floor 1 planner matched the root and hash f958b4b47ceb8fb4 from seed 20656951. UE verified the 29 station props, one-way entrance, read gate, unique reception key, shared door commit and streaming persistence. Direct3D verified the handoff, three title warmup views, and the original station video decoding and powering off at the stair key take. The project opens directly into the campaign preview. The closed wired title door passes both render directions with 80.23% LIVE and roughly 0.24% DARK backlight transmission. The authored tempered pool porthole measured 85.09–85.38% LIVE and 0.07–0.10% DARK through the actual round opening. | Verify remote station audio routing and the full key-turn presentation. |
| EXIT and walkable stairs | UE 5.8.4 passed all nine descents from Floor 1 through Floor 10 against a Unity 6000.6.3f1 export from seed 20656951, with Tier 1 fixed. It compared floor seeds, EXIT faces and Waiting and Office station layouts, then verified key state, door timing, both ramp collisions and the 3.50 m rebase. Relay still armed on Floor 10 after the incoming stair had streamed out. The source seed 20656953 passed a second complete Floor 1–10 route starting with the one-cell fallback. The real key and floor collision, 1.40 m seal, 0.30 s blackout, zero rebase, replacement Office station and four-metre north-door latch matched the source route. Relay armed after the vestibule unloaded. The original EXIT chain passed the imported mesh, lock, key-shot lift and cancellation, release, timed fall and physical door crack gates. | Verify additional stair dressing, vestibule wall and audio presentation, and safe-door pursuit cases. |
| Instanced preview materials | Set and saved the InstancedStaticMeshes usage on 14 generated surface and fixture materials. The DX12 gameplay startup showed no missing usage warnings. The material factory records the flag for future rebuilds. | Complete the remaining specialized effect slot bindings. |
| Phone art and behavior | UE 5.8.4 verified initial charge, charger pickup and card, low-battery warning, room trail, stored plan, and all five phone events through the game-side interfaces. The imported handset follows the desktop sway and LCD timing from 25746aff. In DX12, AUTO follows the player's room when held and samples 30 cm into the accessible side of the outlet when docked. The real campaign gate verified logical lamp modes, dock and undock, and the one-second refresh. | Verify the entire charging cycle on screen. Verify the remaining map controls and reader cues. |
| Office terminal | UE 5.8.4 DX12 verified the imported CRT, actual Unity memo, and phone filing that triggers B3. It also verified first-ACTIVE assignment across all four original content files and remembered the assigned content and read state after the CRT streamed out. Ordinary Office chunks now use the approved Setup A placement, and DX12 verified that the real CRT mounts, activates, unloads and returns at its original pose with its assigned content. | The native near-read sweep, 15 cm destination clearance, front-facing frustum and viewport activation budget passed. Measure the approved placement coverage target and sample live rooms across additional seeds. |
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

The Windows HDR viewport uses Standard ACES with the original ACES 1
output transform. On UE 5.8.4 the default Filmic path requests an inverse
that returns magenta. The Standard ACES setting was verified by switching
the affected Editor viewport live.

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
