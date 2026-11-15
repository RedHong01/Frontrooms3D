# 3D title sequence

Line 游戏视觉 (game visual). Rewritten in place on 2026-11-04 by the title_stream workflow (stages Survey, Concepts, Build, Renders,
Package; relayed from account G to B to A). The 10-03 text described a three-room pool, a 256 m rebase and a glide-to-anchor
handoff, none of which exist any more. Sections 1 and 2 describe the title as it ships. Sections 3 to 7 describe the title rooms
package, which is **held for Red's pick**. Section 8 is the question to Red, in Chinese.

Red's ask, 2026-11-04 09:13:40, in this line's chat (verified in transcript 3e92790a, a plain user turn):
"然后我需要你在最开始无限流房间里，去构思新的房间 Office/run/pool/等已经被设计好了之后我希望你在这个无限流房间的里增加上这些不同的房间作为最开始无限流房间的设计"

- **Done:** three title flows, built behind one switch in the clone W/proj_doorlean and filmed from the game camera (MP4s and a
  Shot-format sheet). Packaged as `W/apply/title_stream_rooms`: dry run OK on main, held.
- **Not done:** nothing has landed in main's code. Frame time on a phone has not been measured (it has never been measured for
  today's title either). Two pieces are not built: the club and Descent's Run! trip.
- **Reused:** each family's landed kits, lamps and finishes, the walnut double door, the T6 TV and the logo.

## 1. The title as it ships (main, `FrontRoomsRoomStream.cs` 32482f23)

- **Corridor.** The title is a stream of room copies along one axis. Each room is 11.5 m between wall centres, 12 m long and
  2.9 m high, and room n spans z 12n-6 to 12n+6. The stream keeps a pool of five rooms: at most two behind the camera and at least
  two ahead. The oldest room moves to the front once it is two shut doors behind the camera. When |z| passes 192 m the world
  rebases by a multiple of 192 m, so every world-projected print must divide 192 m.
- **Camera.** The camera crawls at 1.15 m/s at an eye height of 1.62 m (FOV 76), so a room passes every 10.43 s. Door n opens at
  camera z = 12n + 2, about 1.7 + 10.43 n seconds in. At Space the crawl eases out over 0.6 s.
- **Doors.** Every room ends in the walnut double-acting pair (`FrontRoomsDoubleDoorKit`). Red, 10-29: "为什么现在门还是悬空的，
  两处还是有缝隙". It has a real frame, casing and saddle, three spring hinges a leaf and 3 mm gaps. A door opens when the camera is
  within 4 m, swings to 88 deg in 0.9 s and snaps shut 4 m behind the camera. Its wired-glass lites stay dark until the room behind
  is connected. Sound: `FrontRoomsSoundDirector` Mode.Stream finds each door by its hinge names (声音设计).
- **Lamps.** Each room has twelve L03 troffers at lens 1.8 (Red 10-31: "选择L03但是我希望灯罩亮度可以是1.8"). The centre column of
  four casts soft shadows. Every lamp runs the lamp logic: waiting, strike flickers, rise, then steady, unstable or dead. Up to 36
  lights are lit, 12 of them shadowed.
- **Rooms 0 and 1.** Room 0 holds the logo. Room 1 holds the T6 title TV, a Kit_CRTTV on a wall bracket on its end wall (Red 10-22,
  教程设计: "T6 标题电视带声音").
- **Logo.** The 3D title opens in the empty corridor. It has no room labels, instructions, hunter, keys, notes or gameplay panels.
  The brand logo is native SVG `VectorImage` artwork, centred, and it fades in after a short hold (`LogoDelay` 0.7 s, fade 4 s).
  The complete wordmark includes the solid final S. The two offset S paths are separate vector assets that start on top of that S
  and move outward in turn, following `FrontRoomsRoomStream.FirstDoorProgress`, but never over a partly revealed mark. UI Toolkit
  sets opacity per element rather than on the lockup as a group, so the two S stay hidden until the reveal is complete. Then the
  relay clock catches up with the first door at the door's own 0.9 s pace: the first door opens at about 1.7 s, the reveal ends at
  4.7 s, and the relay plays from 4.7 to 5.6 s as the camera crosses the first threshold. The mark fades only at the Space handoff,
  over 0.55 s. The PNG and shader path remain as an older-platform fallback.
- **Handoff in place** (关卡设计's `FrontRooms3DGame.cs`; memory frontrooms-title-handoff):
  1. Space gives control in the room the camera is in. `FirstClosedDoorSequence` names the terminal: the camera's room if its far
     door is shut, else the next shut one.
  2. `EndStreamAt` freezes the stream, and the map attaches behind the terminal door on a Standard Level 0 row. On floor 1 the
     station, Station_FrontDesk_4x4, sits at the door cell.
  3. Once the player is out of the start area and 4 m from the door, `CloseTerminalDoor` shuts and locks it. Red's rule:
     "只有起始房间是锁死不能回头的".
  4. Every stream Light then fades over 1.2 s and is destroyed, and the rooms are disposed one a frame.
- **Boundary recovery.** The camera can cross a room boundary between two frames. The stream advances `currentSequence` through
  every connected room whose `endZ` it has crossed, so the pool stays eligible for recycling and nothing is allocated.

## 2. What today's title costs

Measured 2026-11-04 in the clone on an M3 Max: desktop Ultra at 1080p, medians of 12 frames a view.

- **Desktop:** in the R2-R8 views, at most 0.9k draws, 87 SetPass and 0.18M triangles. From room 1 at the reveal of room 2 it is
  1.03k draws and 0.25M triangles. 36 lights are lit, 12 of them shadowed.
- **Phone tier:** at most 0.8k draws and 0.17M triangles.
- **Start-up:** the title room is ready 36 ms after launch, behind the startup curtain.
- **Space to play:** about 120 ms.

## The logo's fade in the Editor (2026-11-12)

Stage LOGO of 游戏视觉 (workflow of local_a9a1dce2, account B, 18:42-19:37; continued by the workflow of local_9cd27fc4, account E, 19:49-20:00). Unity only in the clone W/proj_unlock, on AC power, through the slot rule (label LOGO-fade); main read only.

**Red, 2026-11-12 18:20:49, in this line's chat (queued message, origin human), with a screenshot of the Editor's title:** "然后在editor里，每次logo的渐变显示都有问题，但是在build里面就没有问题，我需要你定位问题原因并且优化。"

**What was wrong.** The FRONTROOMSSS lockup has two relay S (`Resources/Brand/FrontRoomsLogo_S1.svg`, `_S2.svg`). Each should fade from clear into the ink: S1 from a stop at 0.15 to full white, S2 to 25 % (AD_TYPE_SYSTEM.md section 6). In the Editor both drew as one flat, half-white shape with no ramp, and the white doubled where they overlap. The wordmark's fade itself was fine.
- Red's screenshot measures exactly that. An S over the dark doorway reads 186-190; the S1 / S2 overlap reads 201.
- A never-written atlas texel (205, 205, 205, 205, sampled as sRGB) drawn over that doorway predicts 186.5, and two of them stacked predict 201.6.

**Cause: in the Editor's Library the S's gradient atlas was never written.**
- Unity's SVG importer bakes each gradient into a 128 x 128 atlas. It fills it on the CPU, uploads it and drops the CPU copy (`Texture2D.Apply(false, true)` in Unity 6000.6's `VectorUtils.GenerateAtlas`). The bytes the import saves therefore come back from the graphics device.
- An import without a graphics device saves memory nothing wrote: every texel 0xCD.
- Main's Library (`Library/DataStore`, read only): the only S1 and S2 VectorImage artifacts sit in `UDSData_3.bin`, written between the 10-28 Unity 6000.6 re-import and 10-31. Each carries 65 536 bytes of 0xCD right before the object. The logs no longer show which process wrote them. The clone's artifacts were the same.
- The 11-08 snapshot player (`Builds/Latest`, `resources.assets`) carries the three atlases with the real ramps: S1 0 to 255 from the 0.15 stop, S2 0 to 64, the White lockup both. It has no 0xCD block. So the build is right and the Editor was wrong at every Play.
- The clone shows the mechanism. A re-import of the three SVGs in a `-nographics` batch writes 16 384 / 16 384 texels of 0xCD. A re-import with the Metal device writes the ramp, byte for byte the player's: sha1 `86481155` (S1), `d00785dc` (S2), `8d053003` (White). Even the 4 corner texels the importer never fills match.
- The device Red's Editor draws with imports correctly. His Editor runs Metal on a render thread. A batch on that device mode (`-force-gfx-mt`, logged `kGfxThreadingModeThreaded`) re-imported the three SVGs and wrote the same player bytes.
- So the broken artifacts most likely came from a process without a graphics device, such as a `-nographics` batch run or an import worker without one.

**Checked, not the cause:**
- The fade clock. `FrontRoomsRoomStream.Tick` clamps a frame to 0.1 s, so a slow first frame in the Editor can only slow the fade, never make it jump.
- Async shader compilation. `FrontRoomsPlayModeShaderCompile` turns it off in Play.
- The logo's shader. The OSX_Metal prewarm collection lists `Hidden/Internal-UIRDefault` and `Hidden/Internal-UIRAtlasBlitCopy`, so 着色器预加载优化's prewarm already warms the logo's UI Toolkit shader before the title.
- Per-element opacity. The relay S stay hidden until the wordmark's reveal is complete (`FrontRooms3DGame.AdvanceLogoRelay`).
- The colour space. The Editor and the player blend in the same way.
- In the clone, the fade state is identical before and after the fix in all 480 frames: wordmark opacity, relay clock and both S opacities. The wordmark's alpha follows `LogoVisibility` x 255 exactly (52 / 103 / 154 / 205 / 255 at 1.5 / 2.3 / 3.1 / 3.9 / 4.7 s), and the relay plays from 4.7 to 5.6 s.

**Fix: `FrontRoomsVectorImageAtlasGuard` (`Assets/Editor/Rendering`, ours; package `logo_atlas_guard`, 2 new files, LANDED 2026-11-12 20:00).**
- After every domain reload (`delayCall`), before Play and before a build, it checks the gradient atlas of every VectorImage under Assets.
- An atlas whose every texel is 0xCD is re-imported in process and synchronously when the process has a graphics device. Each SVG is re-imported at most once per domain, so a failing import cannot loop.
- Nothing is written while every atlas is good.
- Red's Editor heals itself on the first reload after the landing. One Console line names the SVGs it re-imported (S1, S2 and White; in the clone also `Brand/FrontRoomsLogo.svg`).
- Players, the SVG files, their import settings and the art are untouched. A build made from a broken Library re-imports first, so a player never ships the flat S.
- Should it ever come back, the same fix by hand: in the Project window right-click `Assets/Resources/Brand/FrontRoomsLogo_S1.svg`, `_S2.svg` and `_White.svg` and choose Reimport.

**Proof.** Clone = main for every file changed today. The batch ran with the Metal device and title time fixed at 60 Hz. The game's own logo panel was rendered into a transparent target and laid over the frame in linear light, as on the back buffer.

| | S1 right stroke | S1 middle | S2 right stroke |
|---|---|---|---|
| the SVG's ramp | 196 | 101 | 51 |
| Editor before (atlas 0xCD) | 205 | 205 | 205 |
| Editor after the guard | 194 | 99 | 52 |

The values are the logo layer's alpha at rest (5.6-8.0 s).
- The editor-load path, the one Red's Editor takes: a `-nographics` re-import first broke all three atlases. Unity then started with the guard in the project and no call of ours. At the first call into the project the atlases were still 0xCD. After the guard's own check that follows the domain load, they were the player's bytes, and the Console held one line: `[FrontRoomsVectorImageAtlasGuard] editor load: FrontRoomsLogo_S1.svg, FrontRoomsLogo_S2.svg, FrontRoomsLogo_White.svg: ... ramp restored.`
- The same held on the threaded device (Red's Editor mode) and on the single-threaded one. There were 0 exceptions and 0 compile errors.
- Logs: `W/structures_assets/logs/logo_fade/` (`atlas_*.txt`, `atlas_*.bin`). Frames: `W/structures_assets/renders/logo_fade/` (`before_*`, `after_*`, `*_fade.tsv`, `*_profile.tsv`). Journal tag LOGO.
- No new player was built. `snapshot_build.sh` builds in its own clone and replaces `Builds/Latest`, so it stays Red's call. The 11-08 player already holds the very bytes the guard restores.

![The relay S in the Editor before and after the guard, Red's screenshot and the S1 atlas (before, after, the player's)](research/title_stream/images/logo_fade_editor.jpg)

**Unchanged and still open:** the linear-light lift of the ramp. In the game the partial alphas read lighter than in Figma; gamma-corrected stops were proposed on 10-22 (AD_TYPE_SYSTEM.md section 6). That call belongs to 平面视觉 and Red, and nothing here changes it.

**Combined test row LOGO-1:** after the landing, Red's Editor logs one `[FrontRoomsVectorImageAtlasGuard]` line, and a second reload logs none. In Play, S1 fades from clear to white and S2 stays faint (25 %). Neither reads as a flat grey S.

## 3. Title rooms (package `title_stream_rooms`, HELD for Red)

### 3.1 The switch

The switch is `FrontRoomsRoomStream.Programme`, a static of type `TitleProgramme { Today, Tour, Drift, Descent }`.

- **Default Today:** every hook returns at once. Today builds no vignettes, keeps every legacy profile variant and adds no new rule
  for lights. Landing the package as it is changes nothing in the shipped title.
- **WebGL** is forced to Today (`UNITY_WEBGL && !UNITY_EDITOR`), because it is a separate track.
- Tools and tests set the switch before the title is built. Other statics:

| Static | Value | What it does |
|---|---|---|
| `PoolStopsReady` | on | The pool look is in main (pool_zone_look, pool_tile and pool_water landed 2026-11-04 12:52-13:03). |
| `DriftSeed` | 0 | A new draw at every launch. |
| `FamilyShadows` | on | 技术美术调研 row 4, per room family. |
| `FamilyShadowsInToday` | off | Applies row 4 to Today's Lobby rooms as well. |

### 3.2 The three flows

Every flow keeps rooms 0 and 1 as today (the logo with its relay-S, then the T6 TV). Room n's door opens at
(12 (n - 1) + 2) / 1.15 s, so R2 is revealed at 12.2 s and R8 at 74.8 s.

| Flow | Rooms after R1 | Loop | Feels like |
|---|---|---|---|
| **TF-1 TOUR (REC)** | OFFICE, L0, RUN!, L0, WAITING, L0, POOL, L0, repeat | 8 rooms, 83.5 s, the same every launch | a guided tour of the building, with a Level 0 breath between stops |
| TF-2 DRIFT | a seeded shuffle bag of OFFICE, RUN!, WAITING, POOL and LOW, with one or two Level 0 rooms between; every family once a bag, never within five rooms of itself. Seed 1, as filmed: R2 POOL, R5 WAITING, R7 LOW, R9 OFFICE, R12 RUN! | a new order every launch | a dream; never the same twice |
| TF-3 DESCENT | OFFICE, RUN!, LOW, WAITING, POOL, DARK POOL, then WAKE (a Level 0 room lit at once as its door opens), repeat; no Level 0 breaths | 7 rooms, 73.0 s | a film going down, then waking |

### 3.3 The vignettes

Each family has one vignette, built once at load into a bank. A vignette is moved into a stream slot while the slot is sealed (two
shut doors ahead) and keeps the slot's shell, its walnut pair and its door wall. Every vignette is drawn at the stream's own
module. It is a vignette of its family, not a new design of it. Code: `Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs`.
Since 2026-11-05 the rooms draw what section 3.6 says (the renovation: the pool rooms, the bases, the rails).

| Family | What the room is | Lamps and shadows |
|---|---|---|
| OFFICE (O-C, Red 10-31 "办公室选择O-C") | The office kit's own cubicle farm (seed 285): 4 pods and 16 stations, 8 a side, round a 1.6 m aisle on the axis. W2 chairs, binders, a cooler, a copier and filing; dark CRT faces; no columns. Office carpet tile and walls. | O-C pendants. At most 4 shadowed, over the furniture. |
| RUN! (Run! B "emergency power", `research/level_space/71_run_room.md`) | A 4-cell corridor from the landed Run! B dress and rig, white tubes and the red tube. Armed and inert: no trip, nothing hunts, and `RoomRule` stays Lobby. Its strips strike cell by cell toward the far door. | The rig's 4 strips, shadowed at 172 deg (F7). |
| WAITING (the BS4 waiting area, station hero 11-03) | Two tandem rows facing across the lane, a magazine rack, a coat stand, a smoking stand, the guard's counter, a wall clock and a dark wall TV. | The slot's L03, shadowed only over the seats. |
| POOL (the pool level: `research/bathroom_rooms` D1, the pool look's PL_Chain) | Floor -0.15 m, ankle water at -0.03 m, the band at 1.2-1.5 m, porcelain tile (Red 10-31 "瓷白"). Dry tiled sills at both doors, so the walnut pair never stands in water. Tile, zone look (PoolLevel) and water (FrontRooms/Water, Ankle) come from the pool look, reached by name. | The slot's L03, one in three dead, no shadows. |
| LOW (Red 10-31 "低矮区按推荐") | A 2.4 m soffit stepping up to the door head, with steel-and-ply storage along the walls. | Eight 4 ft wraps, at most 4 shadowed. |
| DARK POOL (Descent only) | The pool room with every overhead dead. | Four wet niches glowing under the water: stand-in niches (P2-A is still Red's pick). |

**Not built:**

- the club: no locker or bench kits exist yet;
- Descent's Run! trip set piece: photosafety and sound come first;
- the stairwell: it is a 3 m safe zone;
- the Tall and pool halls: they are 5.4 m high and `RoomHeight` is a constant.

### 3.4 What a programme changes (never with Today)

- **The bank:** one vignette per family. The legacy profile variants are not built, which drops 4 hidden variants a slot (up to
  147 MiB on phones).
- **Lights off behind a shut title door:** at most the current room and the next one are lit, so at most 24 lights instead of 36.
  At Space they come back on.
- **Row 4 of 技术美术调研 (`FamilyShadows`):** Level 0 and pool rooms cast no shadows. Office, Low and the waiting room cast only
  from the lamps over their furniture: at most 4 a room, each a tight 120/90 deg, 7 m cone. Run! keeps its rig's strips.
- **Row 16, option D** (Red, 14:14 in the 技术美术调研 chat: "按推荐"): every vignette lamp gets URP's per-light data with
  `softShadowQuality` = Low set explicitly, through the map's `FrontRoomsMapWorld.ShippedShadowFilter` (关卡设计, 14:19), so the
  filter every lamp ships with lives in one place. This is what the shipped player draws.
- **The airlock handoff** (section 3.5).
- **Reflections:** the title camera takes each family's reflection zone as it enters the room.
- **Rebase:** the 192 m rebase waits until only a Level 0 room can be seen.
- **At the start-door shut:** `ReleaseTitleLampData` removes the family lamps' URP data before the game destroys the stream's
  Lights. URP's `RequireComponent` refuses `Destroy(light)` next to that data (tech_art contract G2).

What stays as it is in every programme:

- `RoomRule`: title rooms keep Lobby, so the Hunter's `RuleAt == Run`, the map's Run! finish and the legacy cycle see nothing new.
- The 12 m module and its door lines.
- The walnut pairs and their 0.9 s swing.
- The 1.15 m/s crawl and its ease-out.
- Rooms 0 and 1: the logo, the relay-S and the TV.
- The handoff calls: `StartRunInPlace`, `EndStreamAt`, `CloseTerminalDoor` and the body doors.
- Every sound hook (hinge and lamp names).

### 3.5 The handoff in a family room (the airlock)

1. Space in a family room gives control in that room.
2. The sealed room past it is a Level 0 room. Tour and Drift guarantee this by construction; Descent turns that sealed room to
   Level 0 unseen.
3. That Level 0 room's far door is the start door. The player walks through the family room's door and one Level 0 room (12 m) to
   the start door.

The station, its placard and the facade therefore meet a Level 0 wall, exactly as today. Two checks cover this:

- **Play:** 8 CxPlayRun runs with a 25 s map. All gave rc 0 and 0 errors, and every Space in a family room started the player in a
  Level 0 room.
- **Edit-mode smoke:** 16 Space moments x 7 loops. The start door was always in a Level 0 room, and the start rows never passed 16
  (the strip has 20).

The autopilot cannot push the body-door start door, so no play run reached the start-door shut (Today's runs cannot either).

### 3.6 The renovation of 2026-11-05 (`title_renovation`): what each room draws now

Red, 2026-11-05, in the 夸张结构调研与设计 chat after walking scene 4 (plain turns): 13:1x "我看了一下，这个瓷砖非常work，因此我需要你在
无限流房间里利用这个瓷砖来做新无限流房间的纹理材质和水光。水色需要最深"; 13:3x "我需要你翻新无限流房间然后直接合并到主项目里".
无限流房间 is the whole stream, as in Red's 11-04 "最开始无限流房间". 游戏视觉 agreed at 13:3x; their notes
(`W/level_space/title_pool/visual_reply.txt`) set the rules below. Built by the level_space line (workflow `title_pool`: audit,
design, build), landed on Red's word (no sheet waits for Red). Audit and design: `W/level_space/title_pool/audit.txt`, `design.txt`.

With a programme only. Today, WebGL and the legacy playable cycle are unchanged.

| Room | What it draws now | What changed |
|---|---|---|
| LEVEL 0 (R0 logo, R1 TV, every breath, the terminal / airlock room, Descent's WAKE) | L0 paper, carpet and lay-in ceiling, twelve L03, the Level 0 cube | The stream's raised rails are gone (a dark 16 cm band 10 cm over the carpet). The game's Level 0 walls have no base. |
| OFFICE | As 3.3 | The rails are gone. The game's Office base is laid at the floor: Cove_Base, 0.10 m tall, 6 mm proud, along both long walls and along the end walls from the door casings. |
| RUN! B | As 3.3 | Nothing: it was current. |
| WAITING | As 3.3 | Its look was current. Its lamps now strike with at most one flick each (photosafety, below). |
| LOW | As 3.3 | The rails are gone. The game's Low rooms are Level 0 theme, with no base. |
| POOL | Red's tile (DishDeep at dish tone 1.5, the game's default since 12:49) | The lamps held in the glaze, 游戏视觉's water light, caustic nets and the deepest water (below). Its lamps strike with at most one flick each. |
| DARK POOL (Descent) | As 3.3 | The deepest water. The four niches are wet niches while the water is on, and strike with at most one flick. No probe: its cube Refl_PoolDead holds the niches. |

The pool pieces:

- **Lamps held in the glaze** (`FrontRoomsTitlePoolGlaze`, scene 4's GZ-A). The lit pool vignette carries one realtime box probe:
  512 px, HDR, its box the room's inner faces (3 cm short of the end faces), time-sliced one face a frame. It is captured once
  per attach, the first frame the room is drawn behind its still shut door (row 1: the camera is one room back; in Tour about
  12 s before the reveal). For the probe's own six face renders only, the slot's live L03 are on at their steady output and a
  copy of each live lens glows at (tint.linear x 8).linear. Scene 4 uses 30 for its compact lenses; the L03 lens is about 0.63 m2 and the room hangs twelve. The
  copies are drawn with the L03 lens's own material (made flat), so their shader variant ships in every player; they sit on
  layer 27, out of every other camera, and are on only while a capture renders. The tile and the room's shell faces take the probe
  through `Renderer.probeAnchor` at the room's centre; both walnut door lines are anchored off the axis and keep today's cube.
  Unity gives a renderer every probe whose box its bounds touch, and the neighbouring slots' carpet and ceiling boxes reach 2 cm
  past the door lines. So the box stops 3 cm short of the end faces. With the box on the faces, the Level 0 rooms on both sides
  took the probe in the second loop, and their carpet's damp patches showed bright lamp images. The probe's brightness follows
  the room's lamps (smoothed over 0.25 s): the glaze is dark while the room is dark and comes up with the strike. Desktop High,
  Very High and Ultra only. Medium, iPhone and iPad have realtime probes off and keep Refl_PoolLevel.
- **Water light.** `FrontRoomsWaterSubmerged.SetWaterLight(Recommended)` while any title pool water is on (its room connected).
  It goes back to Today when none is on, when the start door shuts for good, and when the stream goes (a capture run that
  walked on past the start door saw Today the moment it shut). The game's own pool keeps Today until Red picks. The water's
  room now reaches the walls past the sills (`roomMargin`), as scene 4's bodies do, so the end walls take the water light too.
  In calm ankle water this light is a steady wash on the walls and the ceiling: the water and the basin's net move, and the
  mirror's sheen stays under the film grain (a still camera in the pool: temporal spread 1.6 / 255 on the walls, the grain's).
- **Caustic nets** from the two live L03 that light the water's centre most (scene 4's score), radius 0.25 m (the troffer's lens).
- **The deepest water:** `absorbScale` 12 on both pool waters, scene 4's key K 9 ankle value. The bounce follows it.
- **The strike** (`StrikeCapped`): in the two pool rooms and the waiting room each lamp strikes with at most one flick. Its own
  delay, period and rise are unchanged. Under the water light the white basin, the sills and the walls follow every flick of a
  strike.

**Photosafety** (rule 11; the math of `Tools/lookdev/flash_check.py`, general and red rules, on each whole film and again on
windows round its worst seconds; the limit is 3 flashes in any second). Main before the renovation: Tour desktop 4.0 (FAIL) at
the pool reveal (77.2 s) and 3.0 at the waiting room's strike (55.3 s). With it: Tour desktop 2.5 (the pool reveal 2.5 in
three windows, the waiting room 0.5-1.0); Tour phone 3.0 (40.0 s: the camera passing Run! B's ELECTRICAL ROOM door, a room
the renovation does not touch; the pool 2.5, the waiting room 0.5); Descent desktop 3.0 whole and 2.5 in its windows (88.0 s,
the Office pendants' strike in R9; both pools 0.5); Descent phone 2.0 whole, at most 2.5 in a window; a still camera in the
pool after Space 0.0. The red rule reads 0.0 in every film. The deepest water darkens the basin under the strike, and the
capped strike keeps the reveal at 2.5.

**Cost** (Editor batch on the M3 Max, desktop Ultra at 1080p, NOW and NEW bracketed under the same load; rule 25: no player
number). Draws fall by 4-12 a view where the rails go (views that see the Office through a door gain 3-4: six base strips
for two rails); SetPass +2 in the pool (the probe's cube breaks a batch), 0 elsewhere. GPU, synchronised at 7680 x 4320 under
load: the pool views +19-25 ms (+24-32 %, about +1.3 ms at 1080p by pixels: the water light, the caustic nets and the box
probe); every other room stays inside the spread between two NEW runs. The probe: 16.8 MB on desktop (a 512 px HDR cube),
none on phones. One capture per attach behind a shut door (Tour 63.7 s for a reveal at 75.7 s, Descent 42.9 s, the second
loop 147.2 s): the ask 0.2-4.7 ms of CPU, six faces in 8 frames, the worst of those frames 19-28 ms against a 16.7 ms median
in 13 captures without a film (one late frame at most). One capture of 20 stalled the Editor for 2 s (the design stage saw
0.8 s once on a fresh Editor: a first-use shader compile). The logo's contrast over the pool room falls from 3.7 to 3.1:1 (the
far wall behind the lockup takes the water light); the stream's lowest stays Run! at 3.0-3.1:1.

Code: `Scripts/Rendering/Title/FrontRoomsTitlePoolGlaze.cs` (new), `Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs`,
`Scripts/FrontRoomsRoomStream.TitleRooms.cs`. `FrontRoomsRoomStream.cs` is not touched: rows 1 and 9 of 技术美术调研 (door
culling, no beams, dust only through `SetRoomDust`) stay as they are, and no pool room is dusty. Programme stays Tour. Every
vignette lamp still goes through `FrontRoomsMapWorld.ShippedShadowFilter`, and `ReleaseTitleLampData` still strips URP's light data
before the stream's Lights go. The start door still opens from a Level 0 room.

Evidence: `W/level_space/sheets/title_renovation.jpg` (NOW | NEW, with `_fit.txt`), the film
`W/level_space/renders/title_renovation/title_renovation_sbs.mp4` (NOW | NEW, one Tour loop), the renders and flash logs in
`W/level_space/title_pool/` (`renders/after_*`, `logs/flash_after_*.txt`), the build log `W/level_space/title_renovation_build_log.txt`.

## 4. Numbers

Clone W/proj_doorlean on an M3 Max, desktop Ultra at 1080p. Counts are medians of 12 frames a view; a single frame varies by
±10-20 % because of time-sliced work.

| | TODAY | TF-1 TOUR (REC) | TF-2 DRIFT (seed 1) | TF-3 DESCENT |
|---|---|---|---|---|
| Desktop draws, worst R2-R8 view | 0.9k | 3.0k (Office) | 2.5k (Office) | 3.1k (Office) |
| Desktop triangles, worst | 0.18M | 1.03M | 1.01M | 1.12M |
| SetPass, worst | 87 | 75 | 75 | 84 |
| Lights lit (shadowed) | 36 (12) | at most 24 (4) | at most 24 (4) | at most 24 (8 once, in Run!) |
| Phone tier: draws / triangles, worst | 0.8k / 0.17M | 2.6k / 0.63M | 2.3k / 0.62M | 2.8k / 0.64M |
| GPU proxy: median / worst room (ms) | 42 / 44 | 38 / 47 (Run!, +11 % on TODAY) | 37 / 48 (Office, +14 %) | 42 / 49 (Office, +18 %) |
| Vignettes built at load | 0 | 66 ms (Office 6.7, Run! 12.9, waiting 2.5, pool 38.7) | 74 ms | 69 ms |
| Title room ready | 36 ms | 94 ms | 103 ms | 99 ms |
| Space to play (UNDER LOAD) | 120 ms | 166 ms | 105 ms | 121 ms |
| Logo contrast, lowest room (mean over the lockup) | 6.7:1 | 3.1:1 (Run!) | 5.4:1 (pool) | 3.0:1 (Run!) |

Notes on the table:

- **GPU proxy** is a sync render at 7680x4320 taken at load average 20-120 (UNDER LOAD), so it ranks the rooms but is not a frame
  time.
- **Why the Office views peak:** in TF-1's TV room (2.76k draws) the Office and Run! dress behind shut doors is still drawn.
  技术美术调研's row 1 (door culling, approved and packaged as `ta_door_culling`) stops that. The merge with these title rooms is
  ready (section 7).
- **Logo contrast by room:** Level 0 6.7-7.5:1, Office 7.0-7.8, waiting 8.4-8.7, Low 11-12, dark pool 17, pool 3.7 (TF-1) to 5.5,
  Run! 3.0-3.1 (its brightest 10 % about 1.9:1).
- **Not measured:** phone frame time (it has never been measured for today's title), and texture memory per family.

## 5. What the renders show, and how main differs

**Films.** 45.03 s each at 30 fps, silent, from the game camera with the game's own logo. In 45 s the camera reaches rooms 0-4.
They carry the FRONTROOMSSS tone mark (`W/tools/recording_mark`).

**Sheet** (`research/title_stream/images/title_flow_renders.jpg`, WAIT-RED). Columns TODAY | TF-1 | TF-2 | TF-3. Rows:

- R2 reveal behind the logo;
- R2-R8 at +2 m;
- the handoff: Space, then the airlock and start door;
- phone R2;
- COST.

**The package differs from the rendered build** (TitleRooms 090a526e, Vignettes 8a9399d3, RoomStream 1cf9d6d1) in four ways:

- (a) The vignette lamps filter Low explicitly (`FrontRoomsMapWorld.ShippedShadowFilter`). In the renders they carried URP's
  default data, which is the pipeline's High, on at most 4 lamps a room. 技术美术调研 measured High against Low at the noise floor.
- (b) Two hooks were added: `ReleaseTitleLampData` and `TitleVignetteMoved`. They have no effect on any frame shown.
- (c) `PoolStopsReady` is on by default. The renders ran with it on.
- (d) Comments.

**Main's pool look moved after the clone's copy of 12:50:**

- `pool_zone_look_tune` set PoolLevel thrownLight from 0 to 1.
- `water_light` landed; its defaults are the same as before.
- 设置菜单 added the water mirror renderer at 13:23. At Ultra in main the title's pool water draws the planar mirror. The pool look
  measured it at about +1.8 ms at 1440p on desktop (UNDER LOAD). The renders show the probe path.

The combined test frames the pool room in main.

## 6. Files

Package `W/apply/title_stream_rooms`, 6 paths, **held** (`title_stream_rooms_HOLD.txt`; notes for the lander in
`title_stream_rooms_README.txt`):

| Path | Main | Package |
|---|---|---|
| `Assets/Scripts/FrontRoomsRoomStream.cs` | 32482f23 | b67034b1 (hooks: +93 / -14 lines) |
| `Assets/Scripts/FrontRoomsRoomStream.TitleRooms.cs` + `.meta` (GUID 22f7d4c5…) | absent | 7b0eaa69 (743 lines) |
| `Assets/Scripts/Rendering/Title.meta` (GUID 49d302ba…) | absent | feb628d6 |
| `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs` + `.meta` (GUID ededbfe3…) | absent | 0e0c98b8 (849 lines) |

**Gate.** All passed on 2026-11-04 19:15-19:24, after the evening's power loss (the battery ran out; the Mac restarted at 19:03).
Load average 46-89 then: any time taken from these runs is UNDER LOAD.

- `fr gate --staging` macOS + iOS: 0 errors, 3 overrides; both response files list the 3 package files.
- Dry run: `DRY RUN OK` on main.
- Rehearsal on a scratch copy of main: `MANIFEST OK`, then `ALREADY APPLIED`.

The script's API rows (10) check at apply time the map's `FrontRoomsMapWorld.ShippedShadowFilter`, which the vignette lamps call,
and the pool look's names: `FrontRoomsZoneLookVolume.Ensure`, `FrontRoomsWaterSurface.Kind` / `kind` / `roomHeight`,
`FrontRooms/Water`, `Prop_PoolTile_Field`, `FrontRoomsPost_PoolLevel` / `PoolDark` and the PoolLevel / PoolDead reflection zones.

**Once Red answers** (section 8): `zsh W/title_stream/tools/repack.sh Tour|Drift|Descent [--no-run] [--low]` sets the switch's
default (one line; `--no-run` and `--low` are answers 2 and 4), takes the RoomStream that fits main at that time, gates, rebuilds the
package and dry-runs it; then CLAIM, `--apply`, LANDED. Checked in its `--check` mode at 19:20-19:23 for Tour, Tour `--no-run --low`
and Descent `--no-run`: gate OK each.

**技术美术调研's rows in the same file.** `FrontRoomsRoomStream.cs` also carries tech_art's rows 16 (`ta_lamp_lightdata`), 1
(`ta_door_culling`) and 9 (beams, in progress), none landed at 19:3x. The package is built against main's RoomStream as it is now
(32482f23) and rebases over theirs when they land first: over rows 16 + 1 (81a23e5c) it takes `W/title_stream/stacked_on_ta`
(3 conflicts resolved by hand, `TitleVignetteMoved` implemented by the door culling; gated 19:17); row 16 alone merges clean; row 9
gave 5 conflicts in a trial merge and will need the same hand rebase once it is final. `repack.sh` handles the first two and stops on
conflicts.

**Harness.** Clone only, never packaged, in W/proj_doorlean:

- `Editor/TitleStream/FrontRoomsTitleStreamSmoke.cs` (edit-mode smoke, Office seed search);
- `Editor/TitleStream/FrontRoomsTitleCapture.cs` (stills, films, counts, logo mirror, Space and walk injection);
- `Scripts/CloneOnly/FrontRoomsTitleProgrammeArgs.cs` (the `-titleProgramme`, `-titlePool` and `-titleDriftSeed` arguments).

**Evidence** (`research/title_stream/`):

- `images/title_flow_renders.jpg`, with `_fit.txt` (ALL LABELS FIT) and `_numbers.tsv` (every figure);
- `video/title_flow_compare.mp4`: the four flows side by side;
- `video/title_flow_tour.mp4`: TF-1, desktop;
- `video/title_flow_tour_phone.mp4`: TF-1, phone tier 1920x884.

The full-resolution films of TODAY, TF-2 and TF-3 are in W/title_stream/films (`*_mark.mp4`), which is not an archive. The working
record is in W/title_stream: `survey.md`, `concepts.md`, `journal.txt`, `logs/`. The combined-test rows and the VL spec are in
`W/vl_pending/title_stream.md`.

## 7. Contracts and follow-ups (none blocks the landing)

| Owner | What | Where |
|---|---|---|
| 关卡设计 | C1: the start rooms take each stream room's reflection (diff on `FrontRooms3DGame.cs` 030c4a82, `patch` clean, gated with the package, 4 overrides; inert with Today; our package first). C2: no hunk needed now (the player's rings in a pool start room come through pool_water's `ReportBody`, already in main). C3: the HUD keeps LEVEL 0 / FRONT ROOMS. | `W/title_stream/contracts/map.md`, `CONTRACT_map.diff` |
| 声音设计 | S1: footsteps per family. S2: lights go off behind a shut title door. S3: a room tone per family through `TitleRoomConnected`. | `W/title_stream/contracts/sound.md` |
| 平面视觉 · 广告 | The white lockup over Run! (3.05:1 mean, 1.86:1 over its brightest tenth) and the pool (3.65-5.5:1); their call whether it needs anything. | `W/title_stream/contracts/graphic.md` |
| 游戏视觉 (us) | Row 1 door culling with the title rooms: `stacked_on_ta` holds `FrontRoomsRoomStream.cs` merged over `ta_lamp_lightdata` + `ta_door_culling` (3 conflicts resolved, `TitleVignetteMoved` implemented; `fr gate` with the package's other two files OK, 19:17). `W/title_stream/tools/repack.sh` picks it when main's RoomStream is 81a23e5c. Row 9 (beams): a hand rebase when it is final. | `W/apply/title_stream_rooms_README.txt` |
| 游戏视觉 (us) | Direct calls into the pool look instead of names (one hunk); the club once its kits exist. | - |
| App Store · 构建 | Re-record the corridor film after Red's pick (store hold). | `Documentation/AppStore/Video/README.md` |
| WebGL line | WebGL keeps Today. | - |

## 8. 给 Red 的选择：标题无限流里的新房间

**怎么看、怎么回。**

1. 先看对比视频 `research/title_stream/video/title_flow_compare.mp4`。四种标题并排放，同一时刻，45 秒，没有声音。
2. 再看总图 `research/title_stream/images/title_flow_renders.jpg`。它有每个房间的画面、按 Space 之后的画面、手机画质和成本。
3. 回"全部按推荐"就可以。也可以逐条回，比如"1 选 TF-2，其余按推荐"。

你选之前，游戏里什么都不会变。

**背景。** 你 11-04 09:13 说："然后我需要你在最开始无限流房间里，去构思新的房间……增加上这些不同的房间作为最开始无限流房间的设计"。

- **现在的标题：** 一条一直往前走的走廊，每个房间都是空的 Level 0 黄房间。
- **做成标题房间的家族：**
  - 办公室：O-C 吊灯，16 个工位；
  - Run!：B 应急电源走廊，红灯管；
  - 候车室：BS4 等候区；
  - 泳池：瓷白瓷砖，脚踝深的水；
  - 低矮储藏室；
  - 暗泳池。
- **怎么做的：** 每个房间都用已经落地的模型、灯和材质，只是放进标题走廊的房间尺寸（11.5 × 12 × 2.9 米）。
- **不变的东西：** 门，走速（每秒 1.15 米），Logo 和它的 relay-S，第二个房间的电视。
- **还没做的：** 俱乐部更衣室（还没有柜子的模型），TF-3 里的 Run! 警报那一段。
- **WebGL：** 网页版保持现在的标题。

三种流程都做好了，也拍好、打好包了，只等你选一个。

**问题 1：标题怎么走？**

| 选项 | 玩家看到和感觉到的 | 成本 |
|---|---|---|
| **TF-1 巡游（推荐）** | 前 12 秒和现在一样（Logo、电视）。第二扇门打开，是一间暗的办公室，吊灯一盏一盏亮起来。回到黄房间。然后是一条自己一格一格亮起来的白色走廊（Run!）。黄房间，空的候车室，黄房间。1 分 15 秒时，是有水的瓷砖泳池。两个家族房间之间总有一个黄房间"喘口气"。8 个房间一圈，83.5 秒，每次启动都一样。 | 电脑：办公室那一屋的绘制次数大约是现在的 3 倍（3.0k 对 0.9-1.0k），三角形大约 4 到 6 倍。GPU 估算最差多 11%（Run!）。亮着的灯反而比现在少（最多 24 盏，现在 36 盏）。启动多 66 毫秒，在启动遮罩后面，看不到。手机：办公室那一屋 2.6k 次绘制（现在 0.8k）。手机帧率没测过（现在的标题也从没在手机上测过）。 |
| TF-2 漂流 | 前 12 秒一样。之后每扇门后面是随机的家族房间，中间隔一到两个黄房间。每次启动顺序都不一样，像做梦。 | 和 TF-1 差不多，GPU 估算最差多 14%（办公室）。第一个家族房间可能就是泳池或 Run!，也就是最亮、Logo 最难看清的房间。 |
| TF-3 下沉 | 前 12 秒一样。之后不再回到黄房间：办公室、Run!、低矮储藏室、候车室、泳池、暗泳池。最后一扇门打开，是一个已经亮着的黄房间（"醒来"），然后重新开始。7 个房间一圈，73 秒。最像电影。 | 三个里最重：两个有家具的房间会前后同时看到，GPU 估算最差多 18%（办公室），有一屋会有 8 盏投影的灯。 |
| 保持现在（TODAY） | 全是黄房间。 | 零。但没有做到你要的东西。 |

- **推荐 TF-1，原因有三：**
  - 它保住 FrontRooms 的样子：一半时间还是无尽的黄房间，每个家族房间在黄房间的衬托下都像一个惊喜。
  - 顺序固定，所以 App Store 视频在 100 秒内能放完全部四种房间。
  - 三个里面成本最稳。
- **TF-1 的缺点：**
  - 每次启动都是同样四个房间、同样顺序。看几次之后像导游带参观，不像梦。
  - 泳池在很深的地方，1 分 15 秒就在标题里给玩家看到了，有一点剧透。
  - 白色 Logo 在 Run! 白墙前的对比只有约 3:1，在泳池前约 3.7:1（黄房间约 7:1）。还能读，但弱了。要不要处理，交给平面视觉·广告决定。
  - 办公室那一屋在手机上的绘制次数是现在的 3 倍多，手机帧率要在合并测试里实测。技术美术的第 1 行（门没开的房间不绘制，你已经批准）落地后，这个峰值会降下来。
- **TF-2 的缺点：** 没人能保证玩家前 30 秒看到什么。有人第一眼是安静的办公室，有人第一眼就是泳池。
- **TF-3 的缺点：** 黄房间是品牌的房间，在 TF-3 里 12 秒之后就没了，一圈 7 个房间里只在"醒来"时出现一次。它对手机也最重。

**问题 2：标题里放 Run! B 走廊吗？**

- **背景：** 10-31 在系统设计里你回了"全部按推荐"，其中 C40 是"标题的 Run 房间保留 Ward"。这次你要把设计好的房间放进标题，和 C40 不一样，所以要你确认一次。
- **它在标题里是什么样子：** 标题里的 Run! B 是"待命"状态。灯管亮着，不会触发警报，不会有东西追你。房间规则还是 Lobby，所以猎手和地图都不受影响。
- **推荐：** 放。
- **缺点：** 它的白墙最亮，Logo 对比最低（约 3:1）。
- **如果不放：** TF-1 变成办公室、候车室、泳池三站。这要改一行代码。

**问题 3：在家族房间里按 Space，起始门在哪里？**

- **背景：** 按 Space 后，你就在当前房间开始游戏。前面那扇门是"起始门"，走出去以后它会锁上（你说过"只有起始房间是锁死不能回头的"）。门外接的是 1 楼前台，那里的墙、门框和门牌都是按 Level 0 的墙做的。
- **推荐，已经做好："过渡间"。** 比如在办公室或泳池里按 Space，你站在那个房间里。穿过它的门，是一个黄房间，这个黄房间的远门才是起始门。所以起始门永远在 Level 0 房间里，地图那边一点不用改。
  - 缺点：在家族房间按 Space，要多走一个房间（12 米）才到起始门。
- **另一种：家族房间自己的门就是起始门。** 少走 12 米。但门外的墙、门框和门牌要和办公室、泳池的墙对上，需要关卡设计改立面。这个还没做。

**问题 4：TF-1 的第三站放候车室还是低矮储藏室？**

- **背景：** 候车室就是 BS4 的等候区，玩家后面在地图里会真的走到。如果你觉得在标题里先出现一次是重复，可以换成低矮储藏室：天花板压到 2.4 米，4 英尺的环形灯。
- **推荐：** 候车室。空着的一排排座椅，在标题里很有"后室"的感觉。

**你选完之后：**

1. 把默认值改成你选的那个（一行），通过编译检查，然后合进主工程。
2. 在合并测试里看实机，包括手机。
3. App Store 的标题视频等你选完再重录（商店暂停期间不上传）。

## Red's stream feedback: fake doors, a twice-long Run room, no TV (2026-11-12)

Stage STREAM of 游戏视觉 (account B's session from 18:47, account E's from 19:49). Unity only in the clone W/proj_unlock, on AC power, through the slot rule (label STREAM-doors); main read only; nothing applied.

**Red, 2026-11-12, in this line's chat (plain user turns):**
- 18:18:31, with a screenshot of the stream's Run room (block walls, a door signed ELECTRICAL ROOM whose square window shows a flat pale panel): "…2.在run房间目前有这种假门十分穿帮，我需要你找方式优化这个问题，目前玩家进不去的门，我希望从交互上（此处和交互设计一同协作）就是门体现为震动但是不会打开，和没有钥匙时开地下室门锁的逻辑是一样的。3.我希望run房间基于它是一个竖直的通道的情况下，应该让房间纵向两倍长，来强调run房间的纵深感（基于对其没有左右横向宽度的补偿）"
- 18:19:31, with a picture of the stream's small TV: "然后我需要你把无限流房间里的小电视拿掉，不再需要无限流房间里有小电视。"
- 18:46:29, in 交互设计's chat (verified there by the parent): "假门交互的方案已经和交互设计定好，和没钥匙开地下室门的反应完全一致：这里不应该叫做假门，而是任何默认打不开的门。"

### 1. Doors that do not open: what gave them away, and what shipped games do

The giveaway was the vision lite. Its glass was the dead lite (Glass_WiredDark's dust film), and under the Run room's strips, over the Level 0 reflection cube, it read as a flat pale panel: a window onto nothing. How shipped games make a door with nothing behind it believable:
- **A room behind the glass that is not modelled (interior mapping).** The eye's ray through the pane runs on into a box and reads a picture of a room (J. van Dongen, "Interior Mapping", 2008; the building windows of Marvel's Spider-Man; Unreal's InteriorCubemap material function and the City Sample's windows). The room's walls, floor and the objects on its back wall move with true parallax as the player walks by; it costs one texture and a few instructions, no geometry.
- **Glass that promises nothing**: frosted or reeded glass, a paper sign or a blind taped behind it, a dark room with only an exit light's red glow; light leaking under the door; the door's own wear and signage. They hide the room instead of showing one.
- **The try**: a locked door that is tried answers with the handle against the bolt, a jolt of the leaf and LOCKED, never a dead click (Half-Life 2, Resident Evil, The Last of Us, Amnesia). That is the game's keyless basement door already.

Picked for FrontRooms: interior mapping, because a lit back-of-house room seen through 1/4 in wired glass is what these doors are in a real corridor, and the wire 6.8 mm in front of a room metres deep is the strongest depth cue a lite can give. Door vision's rule for doors that open is unchanged (a LIVE lite shows the real room, a DARK one a dark mirror, never a fake room): a door that opens must not promise what is not behind it; a door that never opens has nothing to break the promise.

### 2. The rooms behind the lites (FrontRooms/LiteInterior)

**Why the lite was a pale panel.** The side doors stand 2 mm proud of the corridor's solid block wall (there is no doorway behind them), so the lite's glass, on the leaf's centre plane, is 20 mm inside the wall: the hole in the leaf shows the wall's own face. Main's dead lite was never seen at all; a diagnosis in the clone proved it (the lite's glass slot drawn plain red still showed the wall).

**What it is now.** Each side door draws its room on a pane of its own 1.2 mm in front of the wall's face (between the wall and the leaf's face, over the lite's opening, a child of the leaf so it rattles with it, in every LOD of the leaf so it culls with it). The shader (FrontRooms/LiteInterior) runs the eye's ray on through the pane into a box behind the door and reads a picture of a real room rendered from the box's centre: six faces in one atlas per room, baked in the clone from our own kits by FrontRoomsLiteInteriorBake. ELECTRICAL ROOM is an electrical room (two panelboards, a disconnect, conduit to the deck, a dry-type transformer, a step stool), STAFF ONLY a store (steel shelving, records cartons), NOT AN EXIT a janitor's closet (the mop sink, the mop rack, the floor machine, shelving, the riser). The rooms are dark behind their doors: their light is the corridor's coming in through the lite (the bake puts the strips where the room's own neighbours are), and the pane scales it by the light falling on the glass now, so a room goes dark with the corridor and comes up with its strike. The glass keeps its 1/4 in wire (the wire 6.8 mm in front of a room metres deep is the strongest depth cue a lite can give), a faint dust film and the probe's reflection. Bake: three atlases of 1536 x 1024 (512 px faces, 8 px gutters), exposures 4.44 / 2.06 / 1.70 (p99.7 at 0.92), the pane's irradiance reference 1.01-1.02. WebGL keeps today's dead lite (RunDress.DoorsToday).

### 3. The try: every door that does not open by default rattles like the keyless basement door

Agreed with 交互设计 (18:3x; scope widened by Red's 18:46:29 correction): one component of ours, one entry point of 关卡设计's, nothing new for the phone.
- **FrontRoomsLockedDoor** (ours, Scripts/Rendering): on the leaf of every non-map door that never opens. A non-trigger box proud of the leaf's face (1 mm; 56 mm on a double door's leaf, before its pulls' colliders) that the game's USE ray and the player's capsule both meet first; the lock point (the escutcheon, a pair's push plate, a kit's hasp); the leaf's own rattle, the map's locked rattle on a leaf that cannot swing (two jolts on FrontRoomsShotTimings.Rattle's beats, 2 mm and 0.3 deg about its hinge, the latch away from the trier, a knob's 40 deg turn and return). Three ways to make one: `Attach` (the RN-K kits), `AttachPairLeaf` (a FrontRoomsDoubleDoorKit leaf), `AttachKit` (any door kit, from its sidecar's bounds and anchors).
- **The hook** (关卡设计's, drafted for them: kits/stream_doors/theirs/CONTRACT_locked_doors.diff): the map's `Describe` / `Kind` answer LOCKED / AimKind.Locked for a locked door, `Use` and the body solver call `RattleLockedDoor`, which raises the map's own `DoorLocked` at the lock point (so the camera's two jolts, 声音设计's locked rattle, the phone's two firm ticks and the HUD's NoKey tug come exactly as from the keyless basement door), a new `LockedDoorRattled` (the game: the Relay's noise at the lock under FRONTROOMS_RELAY_V2) and the leaf's rattle; a 0.5 s guard, nothing ever opens, no EXIT stats. Our key HUD shows the padlock and LOCKED with no second line (NEEDS STAIR KEY would send the player for a key that does not open it).
- **Where**: the Run room's three side doors (title and map), the stream's start door once it shuts for good (tried from the map; detached if the Relay breaks it), station D's static entrance (the same door after the clear): ours, in the package. Scene 4's padlocked cage gate: drafted for 关卡设计 (CONTRACT_cage_gate.diff, one call). The sealed EXIT: 关卡设计's call. The museum spawns no door of its own (every door there is a map door).

**The try in the clone** (harness FrontRoomsLockedDoorTry on main with 关卡设计's landed map half and the one HUD line, W/structures_assets/renders/stream/atry/log.txt, by calls and fields, never by sound): 26 of 27 checks PASS: the ELECTRICAL ROOM collider registered with the map (IsLockedDoor, LockedDoorOf); at 0.85 m the prompt LOCKED, AimKind Locked, the HUD's padlock with line 1 LOCKED and no line 2; E once: one DoorLocked exactly at the lock (0.000 m off), one LockedDoorRattled, one leaf rattle (2 mm / 0.24 deg at 0.08 s), the leaf home after; E again at 0.2 s: nothing; at 0.8 s: again; walking into it: one try and the LOCKED bump; a slow press: none; the body stays 0.33 m off its face; no map door opens. Out in the map, the start door shut for good: both leaves registered, their face toward the map, LOCKED, E rattles it once (1.6 mm / 0.24 deg) and it stays shut. The one FAIL is the silent clone itself: 声音设计's FrontRoomsSoundDirector is not bound to the map there (its `map.DoorLocked += OnDoorLocked` is main's code, FrontRoomsSoundDirector.cs:649), so the locked rattle's one-shot is proved by the same DoorLocked call that the keyless basement door raises, not by a handler in the clone. FrontRoomsRunRigTests on the package (W/structures_assets/renders/stream/arig/log.txt): every test PASS, R10 now "3 frames, 3 leaves, 9 interior lite renderers, 3 locked doors (3 registered colliders), 0 closers".

### 4. The Run room twice as long

- **How**: the Run! room takes two stream slots. Its vignette is one 24 m corridor attached to the first slot (the head); the slot after it holds RunTail, a cover with no geometry (its twelve L03 and rails put away, its walls in the Run's upper tone, its far door the Run's exit), and the door line between them is a seam: the pair, frame, door wall pieces and reveals put away, open for good (no swing, no sound, never shut behind the camera, never dimmed). Every slot stays 12 m and every door line stays where it was, so the game's handoff maths and every other family are unchanged; the head and its tail attach together or not at all, and the seam closes when the head leaves its slot. Space in the head sends the camera to the tail's far door (the walk harness: Space at z 45 in R4, terminal R6, out through the start door with no console error).
- **Everything along it, by the map's Corridor(8) rules, not by scaling**: 8 strips (z 1.8 + 3k, each shadowed, striking from the entrance one cell at a time), ELECTRICAL ROOM z 5 right, STAFF ONLY z 17 left, NOT AN EXIT z 20 right, the extinguisher cabinet z 10.2, the T-A units z 3 and z 18, the chair dolly and the janitor cart in the first two pools, the bumper rails, lower tone, cove, VCT and lane, sprinkler main, tray and EMT over both slots; the end walls' lower tone and cove at both ends. The seam is invisible at eye height, on the floor, the soffit and the wall (renders seam_*).
- **Programmes**: Tour 8 -> 9 rooms, 83.5 -> 93.9 s a loop (7 rooms, 73.0 s with the pool off); Descent Office, Run + tail, Low, Waiting, Club, Pool, Dark Pool (its stills at Run z 0 / 12 / 20 and Low 2 m clean); Drift puts the tail after every Run (seed 7 run to 175 s, no error).
- **Budgets (the Run room's shots, desktop Ultra / phone Medium)**: shadowed lights 4 -> 8, the map's own Run! hall shadows 9 (R7: armed 10 / 9); SetPass 57-70 -> 64-85 desktop, 45-48 -> 59-73 phone; triangles 0.22-0.35 M -> 0.34-0.47 M desktop, 0.12-0.22 M -> 0.21-0.26 M phone.
- **Flash and stripes** (main's Tools/lookdev/flash_check.py, the film 31-60 s at 30 fps): rule A (a quarter of the whole screen) 0 flashes a second before and after, over the whole film, the Run's reveal and the walk through it; the 10-degree window warning 2.5 -> 2.5. Regular stripes on the eye-height stills: 3.7 % -> 12.1 % of the picture at most (rule PAT: 40 %).
- **The game's own Run! hall** (FrontRoomsRunRig + FrontRoomsRunDress over RunRigLayout.Corridor(n)) is off today (runRooms false) and takes its length from the map's cell count: Red's words were about the stream's Run room, so it is unchanged; if he wants it longer too, it is 关卡设计's n (the dress already places everything by the rules for any n).

### 5. No small TV in the stream

Two stream rooms hung one: the title TV (tutorial T6, 2026-10-22: Kit_CRTTV on Kit_TVWallBracket high on the second title room's end wall, 4.97 m left of the axis, TitleTV sound role; FrontRoomsRoomStream.BuildTitleTv) and the Waiting vignette's dark wall TV (Kit_TVWallBracket + Kit_CRTTV_Station on the right wall at z 2.7). Both are gone, the first with its build, recycle, teardown and portal steps (no other file read `TitleTv` or `TitleTvSequence`); room 1 stays Level 0 so the Tour starts where it did. The station's TV (FrontRoomsStationDress, on the game's floors) is not the stream's and stays: the log line in Red's screenshot ("[StationDress] set re-seated on Kit_TVWallBracket, attached (Beacon), light on") is that set being built with the map behind the stream.

### 6. Files, merges, follow-ups

- **Package `stream_feedback`** (W/apply/stream_feedback.sh, DRY RUN OK, not applied; fr gate on its payload: Roslyn macOS 0 / iOS 0): 27 paths (19 new, 8 kept .metas). Changed: FrontRoomsRoomStream.cs (the title TV out; the Run room's seam; the start door locked for good at CloseTerminalDoor), FrontRoomsRoomStream.TitleRooms.cs (RunTail, the seam, the programmes), FrontRoomsTitleVignettes.cs (Run 24 m on Corridor(8)'s rules, RunTail, the waiting room's TV out), FrontRoomsRunDress.cs (the rooms behind the lites, every side door a locked door), FrontRoomsStationDress.cs (the static entrance's leaves locked doors), FrontRoomsStairShell.cs (its shut EXIT leaf an ILockedDoor), FrontRoomsKeyHud.cs (SetAimLockedDoor), FrontRoomsRunRigTests.cs (R10). New: FrontRoomsLockedDoor.cs, Doors/FrontRoomsLiteInterior.cs, Resources/Rendering/FrontRoomsLiteInterior.shader, the three atlases (Resources/Rendering/LiteInterior/) and their materials (Resources/Surfaces/Glass_LiteInterior_*.mat).
- **3-way mergeable** on the same bases (FrontRoomsRoomStream.cs 4153e5cf): with DOOR-SWING (door_swing_natural: RoomStream 17 / 6 hunks, StairShell 4 / 5) and STREAM-POOL (TitleRooms 21 / 21, TitleVignettes 23 / 5): no hunks touch, diff3 0 conflicts, and the three merged together pass Roslyn macOS 0 / iOS 0.
- **For 关卡设计** (kits/stream_doors/theirs/README.md): the game's one key HUD line (CONTRACT_keyhud_line.diff: `if (FrontRoomsMapWorld.IsLockedDoor(aimed)) keyHud.SetAimLockedDoor(...)`, after our package) and scene 4's cage gate (CONTRACT_cage_gate.diff: one AttachKit call); the sealed EXIT is theirs to decide (our stair shell already registers its shut leaf, unheard). 交互设计: nothing to add.
- **Sheet**: research/room_visuals/images/stream_run_feedback.jpg (+ _fit.txt, every label FIT).

**Landed.** 2026-11-12 22:44, account E (local_9cd27fc4): `stream_feedback` (27 paths, MANIFEST OK; LANDINGS / MERGED rows). The owners' lines (关卡设计's key HUD line, the scene-4 cage gate) were sent with it.

## The stream's pool room to image 1's standard (2026-11-12)

Line 游戏视觉 (game visual), stage STREAM-POOL of a workflow of session local_a9a1dce2 (account B), 2026-11-12 18:27 on, relaunched at
19:49 from account E (session local_9cd27fc4) after B's weekly limit. Unity only in `W/proj_unlock` under the slot rule (label
POOL-stream; STREAM-pool until 19:57, when STREAM's runner read that want entry as its own), on AC power, silent (`m_DisableAudio` 1 and the silencer, never `-audioCapture`),
a private product name; nothing landed in main, no git, no download, nothing deleted (moved aside into `W/_partial/`). Journal: the
STREAM-POOL lines of `W/structures_assets/journal.txt` (18:45-23:0x).

**Red's words** (this line's chat, 2026-11-12 about 18:2x, a plain user turn, with a screenshot of this room through the open PD-A
porthole doors: tiled walls and ceiling, old prismatic troffers, a flat blue floor where the pool should be, barely under the deck):
"新增加一条任务，在这里的泳池结构特别浅，不像是那种真正的游泳池，可以在两侧增加已经做好的泳圈资产，我需要你对这个无限流房间的泳池结构进行优化，将其合理化。以及泳池的灯具没有真的integrate进来，很多无限流房间的模型和资产还是旧版"
Binding with it: 2026-11-07 21:54:49 (section 5 0za of the line's state file) "我希望保留图1中的水和瓷砖，地形，空间设计等方案，然后保留图2中的灯。然后以后只细化图1"
(image 1 = scene 4's SP1 / SP2 / SP6; image 2's lamps = 灯具适配's P1-A / P2-A); 21:58:37 (0zb) "...滑梯，墙壁等资产需要游戏视觉进行调研review的同时revise和升级";
2026-11-12 09:54:12 (0zh) flash rule A (a quarter of the whole screen).

**What was wrong (TODAY, main d7cbe8ca / 0a96b41d):** the room was a flooded floor, not a pool: the floor 0.15 m down and ankle water
12 cm deep from wall to wall between two 0.9 m sills (`PoolFloor -0.15`, `PoolWater -0.03`), no edge, no steps, no depth to see
through the water, so the "deepest" water colour (absorb 12) read as a flat blue floor; the light was the slot's twelve L03 troffers
tinted cool with one in three dead: Level 0's lamp, not a pool's; no fitting of any pool (drain, inlet, niche, buoy, mark).

### What the room is now
(`Scripts/Rendering/Title/FrontRoomsTitleVignettes.Pool.cs`, new; room space: x across, z from the entrance door line, y up from
the deck; the plan and the long section are drawn to scale on the sheet from the code's own numbers.)

| Part | What it is | Why (image 1, period practice) |
|---|---|---|
| Causeway | a tiled walkway 2.5 m wide on the doors' axis, door to door, at the deck | the title camera's path (x 0) and the player's walk keep their line and are never over water; image 1's walkways between waters (SP6); the doors stay where the stream needs them |
| End decks, side decks | dry decks 1.48 m deep at both doors and 1.17 m wide along both long walls | every basin has deck on all four sides (image 2's hall, SP2's F0 basin); the leaves (walnut or PD-A) never swing over water; the ring buoys and the wall boxes stand over a deck |
| Two basins | 3.2 x 9.0 m each side of the causeway (x 1.25 .. 4.45, z 1.5 .. 10.5) | a real pool for the room's size: a lap lane's width each, the room's 11.24 m shared between decks and water |
| Depth | 1.07 m (3 ft 6 in) at the foot of the entry steps, a 1:15 fall to 1.52 m (5 ft), a flat deep end 1.5 m long | period public-pool numbers (ANSI/NSPI-1 1991: at most 1:12 before 5 ft); the depth reads through Red's water: the floor drops away, the far end bluer |
| Edge | image 1's roll-out edge on all four sides (`FrontRoomsStructureCurveTile.Edge.RollOut`: the tiled curb 50 mm proud with its r 15 bullnose, the flush porcelain finger grate behind it, the pool face down to 0.30 m), water 50 mm under the deck | Red's ask 1 for SP1 and SP2 F0 (roll-out); the curb is the lip a swimmer rolls over |
| Steps | three treads 0.30 deep across each basin's shallow end (risers 0.27-0.28), Red's dark nosing L (10-31) on every nose, no ladder, no handrail | image 1's rule: the ways out are steps (`_struct_pool.py`); image 1's catch pools have no handrails |
| Finish | Red's tile (DishDeep 1.5) on the basins' faces, the 1 in mosaic on the bed, the pool's cove r 50 at every face's foot, a cove base round the room's walls on the decks (G5), the aqua course at 1.05-1.35 m as before; the wet band and meniscus on every face at the water line | image 1's G2-c / G2-d / G5 pieces as scene 4 lays them |
| Marks and fittings | a lane line with T ends and an end-wall target in the dark Lane mosaic; the main drain (Kit_MainDrainGrate) in its Lane square at the deepest point; two return inlets (Kit_ReturnInlet) 0.30 m under the water on each basin's outer face; four deck drains (Kit_FloorDrain) on the side decks; eight framed blank depth inlays against the roll-out edges (0.07 m behind each grate, at the steps' foot and the deep end's break; numerals are the narrative line's words) | image 1's G2-c / G2-d kits (TM 5-662 2-5, S40 fig 3-3) |
| Ring buoys | Kit_RingBuoy (image 1's G2-d kit, 6,204 / 1,668 / 548 tris) either side of the far door, on the deep end's wall over the end deck, each on its basin's axis (x +-2.85), the ring 0.95-1.45 m on the kit's own wall plate | Red's "两侧": one each side, seen framed by the open doors from the room before (his screenshot's view); by the deepest water, reachable from the deck (TM 5-662 2-13c) |
| Lamps | image 2's lamps as 灯具适配 built them (`FrontRoomsLampKit`): P1-A wall boxes, one a 6 m bay on both long walls (z 3 and 9) at 2.05 m, each with its up-light 30 degrees off the wall (110 / 70) and its bounce down from the lit ceiling 1.2 m out (170 / 130), the box's own lit ceiling patch; P2-A wet niches on each basin's outer face at 3 m centres (z 3, 6, 9), the ring 0.70 m under the water, facing the causeway. The slot's twelve L03 are put away | Red's "保留图2中的灯" and "灯具没有真的integrate进来"; the map's pool rig (MapWorld.Pool.cs) and scene 4's K2 placement rules |
| Dark pool (Descent) | the same room; every wall box dead (no light, a dark lens, no lit patch: a dark bay), its six niches the only light (its own cyan, as before) | the dark pool's idea kept; its niches are now the production kit |

**The player** (after Space the player is the game's own body, the `CharacterController` of `FrontRooms3DGame` with gravity; the
stream's analytic `Move` has no caller in main). The first walk test (Space at R8:3.0, then a scripted strafe walk:
`renders/stream_pool/poolwalk_after`) showed what an unfenced deep basin does: the first strafe stepped off the causeway's curb, the
body dropped to the basin's bed (eye 0.53 m over the deck) and walked it with no way out (`POOLWALK FAIL`, 1,862 of 1,886 frames over
water). So every basin is fenced by its **edge guards**: four invisible box colliders standing on the deck on the basin's faces,
2.6 m tall and 0.06 m thick (`PoolGuardHeight`, `PoolGuardThick`, in `Basin`). The player walks the causeway, the end decks and the
side decks, stops on the roll-out curb (the capsule's 0.30 m off the face) and looks down into the water; nobody falls in, nobody
is trapped, nobody walks on the water. `InTitleWater` answers over the basins only (`keepOut` keeps their plans; no player foot is
ever there). Before Space nothing changes: the title camera keeps the doors' axis, the causeway. The guards stand clear of every
door leaf's swing (the leaves sweep the end decks, x within 1.2 m of the axis; the basins start at x 1.25 and z 1.5); the aim ray
(2.4 m) can meet a guard only when it is aimed over the water, where nothing in the room is interactive.

**The lamps in the stream's lamp logic:** both pool rooms bring their own lamps (`ownLamps`; the slot's L03 hidden): the lit pool's
lamps 0-3 are the boxes (their up-lights the channels, the lens the reflector glass, the second renderer the lit patch written the lens's
block), 4-9 the niches; the dark pool's 0-5 its niches. A box's bounce is a second Light that goes with it (`FrontRoomsTitleVignette.follow`,
`TitleRooms.SyncVignetteFollower`: its lamp's state and level as the lamp's own Light has them, with the door-culling fade and the
dimming; counted in the light budget). P1-A is metal halide and P2-A incandescent, so the pool's own lamps strike with no flick
(`PoolLampFlicks` 0; the old cap was one) and never sway; the niches are never dealt dead; a box keeps its dealt dead roll (1 in 10: a
dark bay; none in the Tour's room 8 or Descent's room 6, one in the Tour's second loop, room 16). The wet niches register with the water
by name (`niches`), the caustic nets come from the best bounce each side (one body of water over both basins, so its reflections take
the room's own box), radius 0.6 m (a lit ceiling patch is a broad source). The glaze's probe (`FrontRoomsTitlePoolGlaze`, unchanged)
sees the boxes' up-lights and bounces at their steady output for its faces; no lens copy (P1-A's glass is seen only from above; the
niches are under the water, which the probe leaves out).

**Water colour:** image 1's deep basins under scene 4's water look W-D (Turquoise, absorb 4 for deep water, `PoolAbsorbScale`: the look scene 4 opens on, `FrontRoomsStructuresWater`).
Red's 11-05 "水色需要最深" was for 12 cm of ankle water (absorb 12 x 0.12 m); at 1.07-1.52 m image 1's 4 is already the deeper colour
(4 x 1.3 m), with the floor, the lane line and the steps still seen through it.

### What was checked
Renders in `W/proj_unlock` (Ultra 1920 x 1080 desktop; the phone tier at Medium with `-tcPhone on`), TODAY = main as it was before
stream_feedback landed (TitleRooms d7cbe8ca, TitleVignettes 0a96b41d, RoomStream 4153e5cf), NEW = the package on it; the rebase onto
stream_feedback touches nothing the pool room runs (Run, RunTail, the TV, the locked doors), so these stand for the package as staged.
Every still on the sheet was looked at, and the films through the pool's reveal, the room and its exit (TODAY and NEW).

| Check | TODAY | NEW |
|---|---|---|
| Tour (95.4 s) and Descent (85.0 s) ran through, every run | console errors 0, exceptions 0 | the same |
| Door seconds (doors.tsv: Tour 27 events, Descent 24, the pose runs 69) | - | identical, worst 0.000 s |
| Flash rule A (main's `Tools/lookdev/flash_check.py` 449c6631, a quarter of the whole screen, limit 3 in any 1 s), the pool windows | Tour 0.5, Descent 0.0 (window 2.0 / 2.5) | Tour 0.0, Descent 0.0 (window 1.0 / 1.5); the staged film 0.0, PASS |
| The player after Space (`-tcPoolWalk`: strafe into both causeway curbs, along a curb, the far end deck, the side deck) | (the old room: ankle water wall to wall) | PASS: 1,304 frames, never over water, the eye 1.65 m throughout, never nearer a basin face than 0.33 m |
| The same walk without the edge guards (the first build) | - | FAIL: the first strafe dropped into the basin, eye 0.53 m, no way out |
| Stripe patterns (`tools/pattern_check.py`, whole-screen share; 40 % stationary limit) | Tour film max 33.1 %, mean 3.4 %; looking down at the water 58-86 % | Tour film max 37.8 %, mean 9.5 %; eye 36.1 %, looking back 39.5 %; looking down at the deck or steps 45-63 % |
| Cost in the room (c8: room 8, 5 m in) desktop | draws 287, SetPass 43, tris 41.7 k, lights 12 | draws 309, SetPass 44, tris 62.5 k, lights 14 |
| the same on the phone tier | draws 194, SetPass 32, tris 28.2 k, lights 12 | draws 226, SetPass 37, tris 32.1 k, lights 14 |
| Descent (c6 lit pool / c7 dark pool) desktop | draws 286 / 317, tris 44.2 k / 42.1 k, lights 7 / 4 | draws 344 / 337, tris 83.6 k / 62.9 k, lights 14 / 6 |
| The pool vignette's build (once, at the title's start, into the bank) | 0.3 ms | 4.0 ms (Descent: Pool 4.2 + DarkPool 2.4) |
| The glaze probe (the lit pool, desktop) | 12 lamp copies, 21 tile renderers on the probe | 0 lamp copies, 109 tile renderers on the probe (the boxes' lights do the work) |
| The lamp deal (lamps.tsv) | the slot's 12 L03 strike with 1 flick each (StrikeCapped); Tour room 8 none dead, Descent room 6 five of 12 dead | the pool's own 10 lamps (the dark pool's 6 niches) strike with 0 flicks; none dead in Tour room 8 or Descent rooms 6-7 |

The light level: the boxes' up-lights 2.0, bounces 14, niches 2.4 (the package's defaults) against two variants (up 1.4 / bounce 9,
up 1.4 / bounce 14): the bounce sets the room (the up-light's patch on the ceiling is mostly the kit's own lit patch); at 14 the room's
mean luminance matches TODAY's (0.21 against 0.22 in the doorway), at 9 it is a fifth darker; 14 kept. The stripes along the walk stay
under 40 %; the looks straight down at a tiled deck or the steps go over it, as TODAY's looks down at its water did and as every tiled
floor does (the paper and tile question Red has open since PATTERN, 2026-11-12 08:22).

### Files
- Package `W/apply/stream_pool` (mkapply v2, not applied; `bash W/apply/stream_pool.sh`: DRY RUN OK on main after stream_feedback):
  `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.Pool.cs` (new, 67857135) + `.meta` (new, guid 753579e7ea5741e6a0eb05ea702f9c41),
  `Assets/Scripts/FrontRoomsRoomStream.TitleRooms.cs` 6959f0d9 -> e2276dd8, `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs`
  6f8f94af -> 4d0ffef7; the two metas kept. `FrontRoomsRoomStream.cs` is not touched (the analytic keep-out in `Move` went with the edge
  guards). Roslyn (`fr gate --staging W/structures_assets/kits/stream_pool/gate`): macOS 0 errors, iOS 0 errors.
- Merges: rebased onto stream_feedback (landed 22:44) by a 3-way merge (difflib, touching or abutting changes count as conflicts): 0
  conflicts in both files. DOOR-SWING's package touches neither file any more (its RoomStream / BodyDoors / DoorRig / StairShell /
  DoorSwing do not meet ours).
- No owner's file changed: image 1's builders are used through their public API (`FrontRoomsStructureCurveTile.EdgeSection`,
  `FrontRoomsStructureProfiles`), 灯具适配's lamps through `FrontRoomsLampKit.BuildWallBox` / `Build(Niche)`, 光影水反's water through
  `FrontRoomsWaterSurface`'s fields and `FrontRoomsWaterSubmerged.RegisterNiche`, the kits through `FrontRoomsKitLibrary`.
- Work: `W/structures_assets/kits/stream_pool/` (overlay, gate, base, the clone-only harness with `-tcPoolWalk`, the run script, the plan,
  results, sheet and film scripts), renders `W/structures_assets/renders/stream_pool/<job>/`, readings `kits/stream_pool/results/`.

### Still older elsewhere in the stream (the next step)
- **Office** (Tour room 2): `FrontRoomsOfficeKit.Dress` has none of scene 4's 11-11 records kits (P16: lateral and open-shelf files,
  cartons, stack chairs) or P17's freestanding screens (PORT-AUDIT PA.5 item 2).
- **Run** (Tour room 4, now 24 m since stream_feedback): `FrontRoomsRunDress` has none of P20's services (the duct with its hangers and
  collars, the hose cabinet, the time clock, the mop rack; PA.5 item 1).
- **Waiting / night post** (Tour room 6): the slot's Level 0 lay-in ceiling and twelve L03 over a B-floor post (no lamp of the night
  post's own from the zone lamps line); its TV went with stream_feedback.
- **Low stock room** (Descent): 4 ft wraps and steel-and-ply storage; none of P19 / P20's back-of-house kits (SP5).
- **Club** (Descent): not built (it waits on the pool look's club dress).
- Up to date: the Level 0 rooms (P25 paper, L03, walnut pairs), the zone doors (Office O-1, NightPost S-2, Run C-1, Pool PD-A), and with
  this package both pool rooms.

**Landed.** 2026-11-12 23:06, account E (local_9cd27fc4): `stream_pool` (FrontRoomsTitleVignettes.Pool.cs new, TitleRooms, TitleVignettes; MANIFEST OK; LANDINGS / MERGED rows). Section 3.3's POOL and DARK POOL rows now read as "What the room is now" above. Sheet `research/title_stream/images/stream_pool.jpg`, film `research/title_stream/video/stream_pool_tour.mp4`.

## The Run room's services (2026-11-12)

Line 游戏视觉 (game visual), stage RUN-PORT of a workflow of session local_9cd27fc4 (account E), 2026-11-12 23:14 to 2026-11-13 00:3x.
Unity only in `W/proj_unlock` under the slot rule (label RUN-port; two holds, 23:53-00:04 and 00:12-00:17, OFFICE-port between them), on
AC power, silent (`m_DisableAudio` 1 and the silencer, never `-audioCapture`), a private product name; nothing landed in main, no git, no
download, nothing deleted (moved aside into `W/_partial/`). Journal: the RUN-PORT lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-12 18:18:31, a plain user turn, item 1): "首先这两天游戏视觉做的所有更新我需要你你apply到主项目（所有材质，纹理，模型更新）".
The port audit (research/structures_assets/60_build.md, "Porting the structures upgrades to the game: audit", PA.5 item 1) put this room
first: everything of ours was in main, but scene 4's P20 back-of-house kits (structures_run_service, 60_build G4-b, in main since 11-11)
were built only by scene 4's SP5, so the game's Run room had none of them.

### What the room has now
(`Scripts/Rendering/FrontRoomsRunDress.cs`, the Run room's dress, with `FrontRoomsTitleVignettes.Run`; room space: x across, z from the
entrance door line, y up; the plan and both walls are drawn to scale on the sheet from the package's numbers.)

| Part | What and where | Why (the room's real logic, the map's Corridor(8) rules) |
|---|---|---|
| Supply duct | Kit_Duct_3m (24 x 12 in, 26 ga, 1.5 m sections with S-slips and drive cleats, cross-broken faces), 5 lengths scaled 0.917 (a joint every 1.38 m), z 3.62-17.38 on the right: axis x 0.995, underside 2.445, top 2.750 | services run high along a service corridor: research/level_space/63 RN-SPINE, "along one side of the soffit, >= 2.45 m clear"; on the main's side, its inner edge 78 mm off the 4 in main, its outer 0.12 m off the wall (K4's SP5 spine); between the two T-A units on that wall, 0.45 m off each cabinet (a 12 in duct cannot pass over a unit at 2.35-2.55 m nor through its heads' beams on the map) |
| Its ends | square elbows into the right wall at z 3.93 and 17.07: the trunk capped (a 26 ga cap with its slipped flanges at the raw end, a plate inside the last joint), a Kit_Duct_0500 stub from the trunk's side through the block (its joint at the trunk), Kit_DuctWallCollar (the fire damper sleeve's 1-1/2 in angles) on the wall round it | a duct comes from a wall and goes into one; this room's end walls are the stream's 2.4 x 2.66 m door pairs (casing to 2.72), with no wall above them for a 12 in duct, so both ends turn; on the map's Run! rooms the same rule runs it through an end wall above the 1.4 m arch or the 1.0 m goal door where the angles clear the opening (Corridor(9): z 15.6 to the goal wall), as K4 does at SP5's walls |
| Hangers | 6 Kit_DuctHanger (1 in x 18 ga straps to the soffit, turned under the duct), about every 2.3 m, mid-interval | SMACNA's 8 ft for this size, K4's spacing; the straps reach the soffit exactly (the kit's 0.3024 under a 2.9 m soffit) |
| Hose cabinet | Kit_HoseCabinet on the right wall at z 10.2, opposite the extinguisher cabinet: semi-recessed (tub 0.12 into the block, door 80 mm proud), valve at 1.40, its door 5 mm over the bumper rail as the kit was built | a Class II standpipe station puts every point of the floor within 130 ft (NFPA 14, 1990; 63: one a spine): one station at the extinguisher's z reaches every Corridor(n) (at most 42 m long) and the corridor has one fire point; semi-recessed for the 4 in protrusion limit (ANSI A117.1-1980 4.4.1). The block wall opens round its rough opening (0.90 x 1.05 at 0.98-2.03 m; `BlockWithOpening`: four render pieces, one collider for the whole wall), and so do the dress's finishes |
| Time clock | Kit_TimeClockStation_OneIn on the left wall at z 2.1, its board over the rail; one card standing in IN | the staff's way in is the entrance; the left wall there is free (the pull station, the bell and the entry unit are on the right); 63's event: somebody clocked in |
| Mop rack | Kit_MopRack_OneOut on the right wall beside NOT AN EXIT's casing on its hinge side, its edge 0.35 m off (z 20.9-21.9) | NOT AN EXIT is the janitor's closet; wet mops hang by the closet to dry; one mop out (the janitor's cart is in the corridor) |
| Not ported | FD frames and DA leaves (more doors that never open), the mop sink, the floor machine, the shaft's riser and ladder, the cage, the dock | the brief: the services, the cabinet, the clock, the rack |

Clear of everything the room has: the strips (x 0), the side doors (the angles 0.26 m over their frames, the wall units 0.15 m or more off
their casings), the extinguisher cabinet (the other wall), the T-A units, the seam at z 12 (the duct crosses it as one piece, nothing else
stands there; renders `seam_duct`). Never in the walk line: the duct is overhead, the cabinet 80 mm proud, the clock and the rack stand
against the walls (|x| 1.13-1.42, the lane is |x| < 0.45).

**Shadows.** The overhead parts cast no shadow, as the room's main and tray (F9: a shadowed duct bands the walls). The first build's hose
cabinet cast, and its 1.5 mm tub and trim streaked the wall beside it and the tub's floor in the strips' shadow maps (172 degree cones,
3 m and nearer; the extinguisher cabinet streaks the same way): it casts none now, as the side doors' leaves, and its tub reads clean
(sheet, the two hose tiles). The time clock and the mop rack cast their soft shadows on the desktop (the shelf's band under the mops);
on phones and tablets (`FrontRoomsHandheld.Active`) they cast none, since every caster is drawn into all eight strips' shadow maps.

**Where it applies** (`FrontRoomsRunDress.TakesServices`): rooms whose host builds the shell (`skinShell`): the stream's Run room and the
map's Run! modules once 关卡设计 turns `runRooms` on (the duct, the clock and the rack; the hose cabinet waits for a rough opening in their
Run! walls). Scene 4's SP7 and the rig tests' look-dev corridor keep today's dress (`buildShell`); receding rooms and rooms with
compartment frames too. WebGL keeps today's (`ServicesToday`), as it keeps today's doors.

### What was checked
Renders in `W/proj_unlock`, Ultra 1920 x 1080 (the phone tier at Medium with `-tcPhone on`); TODAY = main (RunDress c5f0e621,
TitleVignettes 4d0ffef7), NEW = the package. Every still on the sheet was looked at, and the films through the room (TODAY and NEW).

| Check | TODAY | NEW |
|---|---|---|
| Tour through the room (title 31-60 s, 870 frames), console | errors 0, exceptions 0 | the same |
| Flash rule A (main `Tools/lookdev/flash_check.py` 449c6631, a quarter of the whole screen, limit 3 in any 1 s) | 0.0 (window 2.5), red 0.0 | 0.0 (window 2.5), red 0.0; the staged film 0.0: PASS |
| Walk (Space 3.0 m into the room, held forward, `-tcWalk`) | (STREAM's: out through the start door) | through the room and the airlock, the start door opens at z 77.7, 2 m into the map, no stop; console errors 0 |
| `FrontRoomsRunRigTests` (R1-R24, W1-W2; the map skin builds carry the services) | 26 PASS | 26 PASS, 0 FAIL |
| Draws / triangles, desktop, the title camera 0.5 m in | 2137 / 466 k (SetPass 83) | 2372 / 528 k (SetPass 83) |
| the same at 8 m / in the tail at 8 m | 1724 / 383 k; 1743 / 466 k | 1860 / 409 k; 1811 / 486 k |
| Phone tier, 0.5 m in / tail 8 m | 1930 / 224 k; 1560 / 261 k | 2047 / 240 k; 1580 / 265 k |

Cost of the kits (their sidecars): the stream's room LOD0 15,662 / LOD1 6,480 triangles (duct 5 x 320, stubs 2 x 172, hangers 6 x 296,
angles 2 x 376, caps 72; hose cabinet 5,520; time clock 3,628; mop rack 1,970); the map's Run! room without the hose cabinet 10,142 /
4,148. LOD as the kits have it (duct, hose cabinet, clock 6 / 18 / 60 m; rack 5 / 15 / 50; hangers and angles 4 / 12 / 40) times the
tier's bias (Ultra 2.0, the phone's Medium 0.7): on the phone the hangers and angles cull at 28 m and the rest at 35-42 m, so nothing culls
inside the 24 m room and its far end shows LOD2. No new file in the build (P20's maps are in main since 11-11); new to the title at run
time: Prop_Canvas (the hose, the mops) about 16 MiB and the duct's galvanised maps about 1 MiB on the desktop (BC with mips, estimated
from the imports), about 8 MiB on the phone; every other slot is already used by the title. Frame time not measured (rule 25).

### Seen and left
- The duct's underside reads olive: the room reflects the Level 0 zone cube (`reflectionZone` Level0, as its tray and main do).
- The pose camera's back views show the seam's door wall pieces at z 12 (TODAY's renders too, STREAM's `run_back`); the title camera's
  own frames, all looking forward, do not. Worth one look in the game after Space, turning round in the tail.
- The map: the hose cabinet waits on a rough opening in the level design line's Run! walls (0.90 x 1.05 m at 0.98-2.03, 0.13 deep, at
  `FrontRoomsRunDress.HoseCabinetAt`); during the trip the T-A heads light the duct's ends 0.45 m from them (the overhead casts no shadow).
  Not rendered here: `runRooms` is off.
- The time card and the cabinet carry no lettering (the graphic line's hold, Red 2026-11-10 11:11).

### Files
- Package `W/apply/run_services` (mkapply v2, not applied; `bash W/apply/run_services.sh`: DRY RUN OK on main; a rehearsal on a scratch
  copy MANIFEST OK, then ALREADY APPLIED): `Assets/Scripts/Rendering/FrontRoomsRunDress.cs` c5f0e621 -> 90906633,
  `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs` 4d0ffef7 -> 36a08acb; both metas kept. Roslyn (`fr gate --staging
  W/structures_assets/kits/run_port/gate`): macOS 0 errors, iOS 0 errors.
- Merges: `FrontRoomsTitleVignettes.cs` is also in OFFICE-PORT's overlay (base 4d0ffef7): their hunks (the Office) and ours (the Run room)
  do not touch; diff3 0 conflicts, and the three files together (our RunDress, the merged Vignettes, their OfficeKit) pass Roslyn macOS 0 /
  iOS 0 (`kits/run_port/gate_with_office`). The second to land rebases with `W/tools/rebase_apply.sh`.
- No owner's file changed: the kits through `FrontRoomsKitLibrary`, the layout's own data (the stream's units and door pair now in its
  `RunRigLayout`: `units`, `archHalf`, `archTop`).
- Work: `W/structures_assets/kits/run_port/` (overlay, base, gate, poses, the run script, the plan, sheet and film scripts, results),
  renders `W/structures_assets/renders/run_port/<job>/`.

**Landed.** 2026-11-13 00:30, account E (local_9cd27fc4): `run_services` (FrontRoomsRunDress.cs, FrontRoomsTitleVignettes.cs; MANIFEST OK). Sheet `research/room_visuals/images/stream_run_services.jpg`, film `research/title_stream/video/stream_run_services_tour.mp4`.

## The Office's records and screens (2026-11-12)

Line 游戏视觉 (game visual), stage OFFICE-PORT of the workflow wf_ad1f8bde-3f2 (session local_9cd27fc4, account E), 2026-11-12
23:15 to 2026-11-13 00:4x. Unity only in `W/proj_unlock` under the slot rule (label OFFICE-port; one batch of eight jobs 00:05-00:12, the
map room's jobs in four short holds 00:17-00:33, RUN-port and EGRESS between them), on AC power, silent (`m_DisableAudio` 1 and the
silencer, never `-audioCapture`), a private product name; main read only, nothing applied, no git, no download, nothing deleted (moved
aside into `W/_partial/`). Journal: the OFFICE-PORT lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-12 18:18:31, a plain user turn, item 1): "首先这两天游戏视觉做的所有更新我需要你你apply到主项目（所有材质，纹理，模型更新）".
The port audit (research/structures_assets/60_build.md, "Porting the structures upgrades to the game: audit", PA.5 item 2) found
scene 4's records kits (G3's P16, SP3's file mezzanine) and freestanding screens (P17, SP4's F3 field) in main but in no room of the
game, and put them into the Office kit, behind a switch, the map's Office zones only after 关卡设计 (level design) confirms its layout
tests and sight lines.

### What the Office keeps now

(`Scripts/Office/FrontRoomsOfficeKit.cs`, ours; the title's Office calls it from `FrontRoomsTitleVignettes.OfficeDress`.)

| Piece | Kit (scene 4's) | Where an office of 1990 keeps it | The kit's rule |
|---|---|---|---|
| Lateral files | `Kit_LateralFile_4` (36 x 18 x 52.5 in), `_5`, `_2` (counter height), `_4_Open` (2nd drawer out 0.38 m, hanging folders) | runs along the walls | where 0.49 m of wall depth and a 1.0 m aisle in front are free; a 2-drawer counter at a run's end now and then; one drawer out a room at most, leaving 0.75 m |
| Open-shelf end-tab files | `Kit_OpenShelfFile` (7 tiers of colour-coded folders, 0.914 x 0.305 x 2.134), `_Gappy` | runs along the walls, the records wall of an insurance or medical office | where only 0.34 m is free (beside pods), and the ceiling clears them by 0.35 m (never in a 2.4 m Low room); a gappy one in four, never two together (scene 4's K3 rule) |
| Records cartons | `Kit_RecordsCarton` on tops (one or two on a lateral, a box with its lid off on a counter, one long side out on a shelf top), `_Stack3` / `_Stack5` / `_Sagging` at a run's open end | waiting for the archive | render only on tops (no collider); stacks keep their bodies |
| Stack chairs | `Kit_StackChair_Stack6` (the room's chair colour: navy, charcoal, now and then teal) | six nested in a free corner, the meeting room's | a corner with a 1.0 m aisle in front |
| Freestanding screens | `Kit_PanelFreestanding_1350` (60 in screen at 53 in on T-feet), sometimes `_1650` (65 in) | across one row's half of a pod's end, or as a wing at a wall row's end (between workstations, as dividers) | 4 cm off the pod's end panels; only where the aisle beyond its feet keeps 1.0 m; two a room, three in a large one |

Every piece keeps a **measured** aisle of 1.0 m (MinAisle) in front of it: the exact footprints of everything already placed, the
floor's edge counting as a wall (the kit's 0.25 m cells could not tell 1.01 m from 0.86 m). Every piece keeps 0.1 m off every
keepClear strip (doorways and the leaves' 1.2 m swing, arches, windows, the key spot, the Relay's entries), off wall units' service
zones and columns' halos, and passes the kit's own flood-fill (every strip stays joined through 1.0 m). The records go last, from
streams of their own (one a wall side), so with the switch off **and** with it on every earlier piece (pods, desks, chairs, CRTs, wall
units, columns, outlets) is exactly what it was. P17's heights are the landed ones; the re-export of the game's 1.52 / 1.65 m panels
with P17's detail waits (PA.4 (c)).

**Switches.** `FrontRoomsOfficeKit.TitleRecords` = true (the title's Office, ours) and `FrontRoomsOfficeKit.MapRecords` = **false**
(the map's Office zones and every caller that does not choose: scene 4's F2 dressing, the look-dev hall, the stream's legacy Level 4
variant). The map binds `Dress` / `BeginDress` by their six parameter types through reflection; they keep their signatures and read
`MapRecords`. The new overloads add `bool records, int recordsSeed = 0`. 关卡设计's one line and what to check before it:
`W/structures_assets/kits/office_port/theirs/README.md`.

**The title's Office** (Tour room 2, Descent's first family room) keeps seed 285 (OfficeDressSeed: four pods round the chase lane,
the copier and the water cooler on the far wall, a filing cabinet by the entrance) and takes the records seed 607
(`FrontRoomsTitleVignettes.OfficeRecordsSeed`), picked from 2,000 in a layout simulator for what the Tour's camera meets: open-shelf
files along the east wall's near half (6) and the west wall's far half (5) and the entrance wall (3), seen over the pods' 1.52 m
panels; a 2-drawer counter and the one open drawer between the copier and the far door; a carton stack at the west run's end and two
cartons on shelf tops; the stack of chairs in the far right corner; two 1.35 m screens on the far pods' near ends, facing the camera
across the cross aisle (one beside the lane).

**The layout simulator** (`W/structures_assets/kits/office_port/sim/`, not in the project): the kit's own C# file compiled with
stand-ins for UnityEngine (Unity's float maths) and main's real kit sidecars, through the .NET 7 SDK's csc, no Unity. Over 49 rooms (the title and 48 map-like rooms of 2 x 2 to
6 x 4 cells with door and arch strips, columns, 2.4 / 2.9 / 5.4 m ceilings) the package with its switches off equals main's kit node
for node (name, parent, position, turn, order); with the default switches only the title differs. The engine's own placement of the
title Office was checked against it (below).

### What was checked

Renders in `W/proj_unlock` (Tour, Ultra 1920 x 1080; the phone tier at Medium with `-tcPhone on`); TODAY = main (FrontRoomsOfficeKit
fac472a0, FrontRoomsTitleVignettes 4d0ffef7), NEW = the package on it. run_services (00:30) changed only the Run vignette in
FrontRoomsTitleVignettes (4d0ffef7 -> 36a08acb); the package was rebased onto it by a 3-way merge with 0 conflicts and our changed lines
identical, so the stills stand for it. Every still on the sheet was looked at, and the films through the Office.

| Check | TODAY | NEW |
|---|---|---|
| The engine's placement against the simulator's plan (`compare_dump.py`: the title Office's top-level pieces in room space, names in order, 2 mm, 0.1 degree) | 7 of 7 | 29 of 29 (22 records kits); the phone run 29 of 29 |
| Door seconds (doors.tsv) and the lamp deal (lamps.tsv) of the Tour | - | identical |
| The Tour ran through (poses, phone, film; title 0-34 s) | console errors 0, exceptions 0 | the same |
| Flash rule A (main's `Tools/lookdev/flash_check.py`, a quarter of the whole screen, limit 3 in any 1 s): the Tour through the Office, title 10-34 s at 30 fps | 0.0 (window 2.0, per block 4.0) | 0.0 (window 2.0, per block 4.0); the TODAY \| NEW film 0.0; PASS |
| Cost at the Tour camera's own frame in the Office (R2:5.0), desktop Ultra | draws 1,392, SetPass 59, tris 521 k, shadow casters 513, lights 12 (4 shadowed) | draws 1,489, SetPass 59, tris 604 k, casters 562, lights 12 (4 shadowed) |
| the same on the phone tier (Medium) | draws 1,152, SetPass 44, tris 304 k | draws 1,239, SetPass 44, tris 343 k |
| The title's records by their sidecars | - | LOD0 57.2 k tris, LOD1 18.8 k; about 51 sub-mesh draws |
| Maps new to the title's memory (estimates from the files' sizes, block-compressed with mips) | - | Prop_PaperAtlas about 8 MiB desktop / 2 MiB phone (its `_Phone` twin), Prop_FabricCharcoal (the chair stack) about 4 MiB; every other slot is already the Office's |
| A seeded map Office room with `MapRecords` forced on (clone only; run seed 2554 in both runs, the player's body moved into the room so the map lights its lamps) | a 12 x 18 m room of chunk (20, -5): two pods, a wall row, vending, filing | the same pieces, plus a lateral run (2-drawer counter with a box, its lid off beside it, 5-drawer, 4-drawer with two cartons on top) between the wall row and the vending machine, and a 1.35 m screen at a pod's end in the 1.6 m gap between the pods |

My look: the records read as a working 1990 records floor: the colour-coded end-tab bands show over the 1.52 m panels from the lane and
hold up at 0.44 m; the open drawer's hanging folders read from the aisle; the screens read as part of the panel system, their T-feet
plain at the cross aisle. Honest flaws: the side aisles are dim under O-C's lensed pendants (as today), so the side-wall files read as a
darker band from the lane; the screen beside the lane hides one CRT station from the Tour camera (what an end screen does); the cartons
and the stack of chairs are seen only from the cross aisle and the side aisles.

### Files

- Package `W/apply/office_props_port` (mkapply v2, not applied; `bash W/apply/office_props_port.sh`: DRY RUN OK on main after
  run_services): `Assets/Scripts/Office/FrontRoomsOfficeKit.cs` fac472a0 -> db2a1ad0, `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs`
  36a08acb -> e0a87c60; both metas kept. `fr gate --staging W/structures_assets/kits/office_port/gate`: Roslyn macOS 0 errors, iOS 0 errors.
- The map's switch: `W/structures_assets/kits/office_port/theirs/README.md` (for 关卡设计: the one line, what to check, the numbers). No file
  of theirs is changed; their reflection binding is unchanged.
- Work: `W/structures_assets/kits/office_port/` (overlay, base, gate, the rebase onto 36a08acb, the clone-only harness
  FrontRoomsOfficePortCapture / FrontRoomsOfficePortArgs, pose files, the run script, the plan / sheet / film / dump-compare scripts),
  renders `W/structures_assets/renders/office_port/<job>/`; the layout simulator in `kits/office_port/sim/` (`zsh build.sh <kit .cs> <name>`, then `dotnet bin/<name>.dll <Resources/Props/Models> <out> [off|default|on|search|rs<seed>]`).
- Sheet `research/room_visuals/images/office_props_port.jpg` (+ _fit.txt), film `research/title_stream/video/office_props_port_tour.mp4`
  (TODAY | NEW at the same title seconds, the tone mark).

**Landed.** 2026-11-13 00:37, account E (local_9cd27fc4): `office_props_port` (FrontRoomsOfficeKit.cs, FrontRoomsTitleVignettes.cs; MANIFEST OK). TitleRecords on (the title's Office); MapRecords off until 关卡设计 checks their layout tests and sight lines (their one line: `W/structures_assets/kits/office_port/theirs/README.md`, sent to them). Sheet `research/room_visuals/images/office_props_port.jpg`, film `research/title_stream/video/office_props_port_tour.mp4`.

## No pop-in in the stream (2026-11-13)

Line 游戏视觉 (game visual), stage STREAM-LOD of the workflow wf_db5ce732-ca4 (session local_9cd27fc4, account E), 2026-11-13 00:45 to 03:00.
Unity only in `W/proj_unlock` under the slot rule (label LODFIX-stream; three holds: 01:17-01:35, 01:53-02:05, 02:12-02:13; FILES, COMPUTER, DOCK and TRAINING between them), on AC power, silent
(`m_DisableAudio` 1 and the silencer, never `-audioCapture`), a private product name; main read only, nothing applied, no git, no download,
nothing deleted (moved aside into `W/_partial/`). Journal: the STREAM-LOD lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-13 00:31:47, a plain user turn): "然后在无限流房间里，我希望不要出现那种只有到摄像机移动到物品面前了之后才会渲染的这种逻辑，因为很多时候远距离比如说已经看到了office的电脑主机和屏幕模型，但是因为距离太远所以以至于模型被低模型代替了，导致了穿帮，我需要你fix it".
In the stream nothing may be drawn only once the camera comes up to it: from afar one already sees the Office's computers and monitors, and at
that distance they were replaced by low models, which gave the game away.

### What made things swap or appear late

Measured by a probe that walks the Tour (title 0-102 s, 6,150 frames, programme Tour with the pool) and, after every frame the game camera
renders, reads every LODGroup under the stream by Unity's own rule (world size / (2 d tan(fov / 2)) x lodBias against each level's
screen-relative height), every renderer that starts to be drawn, and every wall fixture by FrontRoomsWallFixtureRenderer's own distance rule;
each change is logged with its distance and screen share and whether the camera sees it: clear (a ray from the eye reaches one of 9 points of
its box past nothing but itself and glass), door (only through a door leaf: its lite or its gaps; a leaf's box blocks the ray) or hidden. A switch in a room
ahead counts as clear only while every door between is open (the doors' own log): the probe's rays could slip through a shut pair's 3 mm
meeting gap on the corridor's axis.

| Mechanism | Numbers | In the stream today | Now |
|---|---|---|---|
| Kit LODGroups (`Editor/Rendering/FrontRoomsKitImporter.cs`) | LOD1 below 10 % of the screen height, culled below 3 % (under 0.6 m) or 2 %, or the sidecar's metres at FOV 76; times lodBias | 652 groups of 83 kits. CRT monitor (0.52 m): LOD1 at 6.7 m, culled at 22.4 m on Ultra; 3.4 m and 11.2 m in the Editor, on phones and in WebGL; its LOD1 has no tube (a flat bezel and a loose wedge). PC 6.4 / 21.5 m, keyboard 5.9 / 19.6 m (LOD1 98 tris: no keys), task chair 12 / 24 / 60 m, open-shelf files 10 / 30 / 120 m, door frames 8 m, door kick and push plates 5 / 20 / 100 m and 3 / 12 / 80 m (modelled screws at LOD0) | held |
| LODGroups built at run time | the lamp kits' housings (troffer, pendant: 4 / 12 / 46 m), the Run re-stack, the lite panes (FrontRoomsLiteInterior), the station paper | the troffer and pendant housings swap at 8 and 24 m on Ultra in every room | held |
| QualitySettings.lodBias | Very Low 0.3, Low 0.4, Medium 0.7, High 1, Very High 1.5, Ultra 2, Handheld 1; maximumLODLevel 0 in every level | desktop players run Ultra (2); the Editor's current level is High (1); WebGL builds High (1); iPhone and iPad Handheld (1) | unchanged; moot in the stream |
| Wall fixtures (`Scripts/Office/FrontRoomsWallFixtureRenderer.cs`, not LODGroups) | plates: screws go at 1.5 m, LOD2 at 4 m, culled at 12 m; handy boxes and conduit 3 / 8 / 24 m; straps 2 / 6 m; times lodBias; never past 40 m (WebGL 8 m) | on Ultra 3 / 8 / 24 m: 29 wall-fixture switches in sight over the Tour | held: LOD0, no distance cull |
| LOD cross-fade (`Scripts/Rendering/FrontRoomsLodFade.cs`, URP cross-fade on) | each switch dissolves over 0.5 s (blue-noise dither) | the CRTs' and files' switches are seen as a 0.5 s dissolve | no switch left to fade |
| The stream's door culling (`FrontRoomsRoomStream.UpdatePortals`) | a room is drawn while the camera can see any of it; the room past the first shut door too | 4 moments a Tour (392-410 renderers each) are drawn behind a shut pair whose lite is dark; the film's frames there change no more than the camera's own motion changes them (0.5-1.1 % of the box's pixels against 0.45-2.2 % in the frames around) | kept |
| What the handoff adds in sight | the terminal room's facade and placard (EndStreamAt), the start door's station face (MapRunStarted) | the station face's casing switched LOD1 -> 0 at 8 m on the walk to the start door | held |
| Far plane, occlusion, layer culls | the title camera's far plane 80 m; no occlusion data baked (`m_OcclusionCullingData` none); no `layerCullDistances` anywhere | sight lines in the stream end by 40 m | kept: none culls |
| Shadows | URP shadow distance 40 m (25 m at SHADOWS LOW), border 0.2: additional-light shadows fade over 32-40 m | a smooth fade at the far end, no pop | kept |
| Textures and meshes | texture streaming off in every level; global mip limit 0 (Very Low 1); no kit generates Unity 6 mesh LODs (`generateMeshLods` 0 in all 535); GPU Resident Drawer off | nothing | kept |
| The Run rig's light cull (16 m) | the map's Run! halls | the title's Run room is FrontRoomsRunDress with the stream's own lamp logic: no rig | not in the stream |
| Lamp logic | strike, dead, failing, dark behind a shut door, the pool doors' reveal | by design (18 lamp parts seen to change, counted apart) | kept |
| The map | the same kit LODs | the same switches (a 12 x 18 m Office: CRTs at LOD1 from 6.7 m on Ultra) | unchanged (not free there: the map has no occlusion culling, so a hold would draw every far prop) |

### What the stream does now

`Scripts/FrontRoomsRoomStream.cs` (one block beside the door culling, `HoldDetail` / `ReleaseDetail`, and one-line calls):

- **Hold** (desktop, the Editor, phones and tablets): every LODGroup under a stream room or a title vignette has its levels re-set so its top
  level reaches to 0 (no switch and no cull at any distance; the levels below stay in the group, never reached), and every wall-fixture set
  under it draws LOD0 with no distance cull (`FrontRoomsWallFixtureSet.holdScale`, read by FrontRoomsWallFixtureRenderer). A level re-set
  (SetLODs) survives the groups' objects being switched off and on, which a forced LOD does not promise.
- Where: when a room is built (Initialize) or recycled (MaintainPool) and when a vignette attaches (TitleVignetteMoved), all while it is sealed;
  again whenever a room comes into sight (SetPortalDrawn), so a piece spawned since is caught; and the terminal room again for what the handoff
  adds (EndStreamAt, the station face). A family added later (the computer room, the file mezzanine, the training room, the dock) goes through
  the same attach and needs nothing of its own.
- **Release:** when the start door shuts for good (CloseTerminalDoor) every group takes its own levels back (on the renderers it holds then) and
  every set its own distances, so the terminal room that stays facing the map, the map and the game draw exactly as before.
- **Far** (kept, not the default): every level hands over `FarBias` (4) times later than the kit's own and the last never culls, the animated
  cross-fade kept. It is the one-line fallback (`HandheldDetail = Far`) if a device cannot hold the frame rate; at 4 it still left 231 switches
  in clear sight on the phone tier (51 px median at 1,179 px), so it is used nowhere.
- **WebGL players: Today** (the kits' own switches; its own track, the Today programme, the WallFixtureRenderer's 8 m cap): nothing changes there.
- `Today` (`FrontRoomsRoomStream.Detail` / `HandheldDetail`) gives tools the shipped behaviour for an A/B.

### What was checked

Renders in `W/proj_unlock`, the Tour at 1920 x 1080; TODAY = main (RoomStream 40027aab, WallFixtureSet 2e19bc49, WallFixtureRenderer 9085ea1b),
FIXED = the package. Desktop and the Editor's level ran the package's first build (e8b4f3d5: the Tour's code paths are the final package's);
the phone tier and the walk ran 2b855aef (the final package but for comments and the phone default, which the runs set by argument); the
phone tier's Office film for FIXED ran the final package (b86baac3). The phone
tier in the Editor is `-tcQuality High` (lodBias 1, as the iPhone's Handheld level, which the Editor cannot select on the macOS target: a first
attempt started at Very Low and was set aside) with `-tcPhone on` (the phone content: lamp phone meshes, the tile `_Phone` twins); it draws with
the desktop URP asset and without iOS's compile-time ReducedTier, so it is a close but not exact stand-in for a device.

| Check | TODAY | FIXED |
|---|---|---|
| Switches and late draws in sight over the Tour, desktop Ultra (clear + door) | 488 + 248 (LOD switches 462 + 226, appearances 2 + 17, wall fixtures 24 + 5) | 0 + 0 |
| ... of those, pixels changed in the Tour camera's own 1080p frames (at least 1 % of the box and 6 pixels over 16/255, FIXED's same frame as the reference) | 99 (the 488 clear ones by room: Run 287, Level 0 99, Office 52, waiting 21, Run tail 18, pool 11) | - |
| The Editor's level (High), title 0-30 s | 156 + 117 (23 appearing from nothing at 6.9-12 m: CRTs, PCs, keyboards, desk phones, the troffers' soil stains) | 0 + 0 |
| The kits' own levels at lodBias 1 over the whole Tour (the Editor, phones and WebGL, from the Ultra camera path) | 602 + 233 | 0 + 0 |
| Phone tier (High + phone content) | 525 + 202; in the Office (title 10-30 s, the films) 96 of 107 clear ones and 25 of 83 door ones change pixels | 0 + 0 (Far x4: 231 + 185) |
| The walk out through the start door, shut behind, turned round (Ultra) | - | 0 switches; at the shut (title 38.08 s) 655 of 655 groups back on their own levels, 0 of 6 fixture sets held |
| The door culling's 4 draws behind a shut pair | not seen (pixels as camera motion) | the same |
| Flash rule A (main's `Tools/lookdev/flash_check.py`, a quarter of the whole screen, limit 3 in any 1 s): the Tour 0-102 s at 30 fps, desktop Ultra; the phone tier's Office 10-30 s | 0.5 (window 2.5, per block 4.5); phone 0.0 (window 2.5) | 0.5 (window 2.5, per block 4.5); phone 0.0 (window 2.5); PASS |
| Console over every run (12 Unity runs, 9 kept) | errors 0, exceptions 0 | errors 0, exceptions 0 |

**Cost** (the Tour camera's own frames at the shots; counts are exact, times are interleaved):

| | TODAY | FIXED |
|---|---|---|
| Desktop Ultra: draws | 287-2,515 | 373-2,730 (-2 to +30 %) |
| SetPass | 39-144 | 37-135 (equal or fewer: no cross-fade variants) |
| Triangles (all passes) | 0.05-1.00 M | 0.19-1.39 M (x1.4 to x4.2; Office door 1.00 -> 1.39 M, a Level 0 room 0.33 -> 0.83 M) |
| Shadow casters | | within 8 % |
| Interleaved timing: the same frame rendered with the held levels and with the kits' own, alternating, 6 rounds, cross-fade off while it runs (load 29-43, so the ratio holds where absolute numbers do not) | | desktop 1080p -4 to +7 %, 7680 x 4320 -6 to +1 %; phone tier 1080p -5 to +20 % (mean +6 %), 8K -7 to +2 % |
| Phone tier: draws / triangles | 220-2,331 / 0.04-0.70 M | 334-2,667 / 0.18-1.36 M |
| Memory | | no new asset or texture: every LOD0 mesh is already loaded with its kit |

Most added triangles are the door kick and push plates' modelled screws (2,238-2,978 tris at LOD0, 18 at LOD1, 40 plates), task chairs, the
lamp housings above the ceiling, the CRTs and the Run's conduit. On a device iOS's ReducedTier keeps door plates and guards at LOD1 (the held
level is then their LOD1), so a phone adds fewer triangles than this Editor run. Device frame time was not measured: a combined-test row.

My look (every tile of the sheet and the films): the Editor's and the phone's Office door is Red's example exactly: at 4 m the CRT's LOD1 is a
flat bezel with a loose grey wedge where the tube should be and the keyboard a flat slab; held, every CRT has its tube and every keyboard its
keys. On Ultra the switches come later (6-10 m) but are still seen in the Tour camera's own frames as a 0.5 s dissolve (the open lateral file,
the CRTs, the mop rack in the Run room). Held, nothing in the stream changes as the camera comes nearer. Honest flaws: the pose-camera tile
(the Office from its far end) freezes a switch's dither that a player sees only for its 0.5 s; FIXED keeps the triangle count of LOD0 for
objects a few pixels high (door plates at 20 m), which the timing shows costs no frame time on this Mac but is not free on a phone.

### Files

- Package `W/apply/stream_lod` (mkapply v2, not applied; `bash W/apply/stream_lod.sh`: DRY RUN OK on main; rehearsal on a scratch copy
  `W/structures_assets/kits/stream_lod/rehearsal`: MANIFEST OK): `Assets/Scripts/FrontRoomsRoomStream.cs` 40027aab -> b86baac3,
  `Assets/Scripts/Office/FrontRoomsWallFixtureSet.cs` 2e19bc49 -> 0bf73689, `Assets/Scripts/Office/FrontRoomsWallFixtureRenderer.cs`
  9085ea1b -> d8e71563; the three metas kept. `fr gate --staging W/structures_assets/kits/stream_lod/gate`: Roslyn macOS 0 errors, iOS 0
  errors. Small hunks (ten: one block after CollectPortalParts and short calls at seven places), 3-way mergeable with the title-families integration.
- Sheet `research/title_stream/images/stream_lod.jpg` (+ `_fit.txt`); film `research/title_stream/video/stream_lod_ab.mp4` (TODAY | FIXED, the
  whole frames over the middle at 1:1, every pop the camera sees in TODAY boxed for 1 s, the running counts; the Tour 0-102 s on Ultra, then
  the phone tier's Office 10-30 s; 1920 x 1080, 30 fps, 125 s, H.264, no audio track, the FRONTROOMSSS tone mark, 40.7 MB; flash rule A on the file 0.0 (window 1.5), PASS).
- Work: `W/structures_assets/kits/stream_lod/` (overlay, base, gate, rehearsal, the clone-only probe `harness/` FrontRoomsStreamLodProbe +
  FrontRoomsStreamLodArgs, poses, the run script, analyse_lod.py, the film and sheet scripts, `results/` with the counts, the re-read events and
  the pixel test per pop); renders `W/structures_assets/renders/stream_lod/`.
- For the combined test: the Tour on a device (iPhone and iPad) with the package, its frame time against today's; the Editor in Play (the
  Office from the room before it: no CRT may change as the camera nears); the start door walk (release, then the map as before).

**Landed.** 2026-11-13 03:00, account E (local_9cd27fc4): `stream_lod` (FrontRoomsRoomStream.cs, FrontRoomsWallFixtureSet.cs, FrontRoomsWallFixtureRenderer.cs; MANIFEST OK). Sheet `research/title_stream/images/stream_lod.jpg`, film `research/title_stream/video/stream_lod_ab.mp4`. The phone's frame time on a device is not measured: the combined test checks it, and the Far fallback is one line.

### The kits' lower levels (2026-11-13)

Line 游戏视觉 (game visual), stage KIT-LOD1 of the session local_9cd27fc4's workflow (account E), 2026-11-13 04:41 to 05:55. Blender only
in the background (`-b`, Blender 4.3.0, the version that wrote every kit FBX in main); Unity only in `W/proj_unlock` under the slot rule
(label KITLOD-fix: 05:32-05:34, stopped by the stage for a harness fix; 05:35-05:40, jobs today + new; 05:43-05:45, job new2), on AC
power, silent, a private product name; main read only, nothing applied, no git, no download, nothing deleted (moved aside into
`W/_partial/`). Journal: the KIT-LOD1 lines of `W/structures_assets/journal.txt`; work `W/structures_assets/kits/kit_lod1/`.

**Red's words** (2026-11-13 00:31:47, the line's chat): "然后在无限流房间里，我希望不要出现那种只有到摄像机移动到物品面前了之后才会渲染的这种逻辑，因为很多时候远距离比如说已经看到了office的电脑主机和屏幕模型，但是因为距离太远所以以至于模型被低模型代替了，导致了穿帮，我需要你fix it".
The stream holds LOD0 since stream_lod (the section before). The map keeps the kits' own levels (it has no occlusion culling, so holding
LOD0 there is not free), so in the map every lower level has to read as the level before it where it switches, and nothing a player
can see across a room may be culled.

#### What was broken

An audit rendered every kit FBX with levels in main (486; `kits/kit_lod1/tools/audit_lods.py`) in Blender at the size its switch
happens on a 1080-line screen: the LODGroup's size (the largest side of the levels' bounds) spans h x 1080 px, with h from the
sidecar's `lodDistances` (h = size / (2 d tan 38), FrontRoomsKitImporter's own formula) or the importer's defaults (LOD1 at 10 %, the
cull at 3 % under 0.6 m, else 2 %; a third level from the .meta). Six views each (front-quarter, side, back for floor and desk kits;
the front half for wall kits; from below for ceiling kits), three passes (lit slot colours, flat slot IDs, the game's base maps at
their mesh-UV tiling, `_TileSize` and `_BaseMap_ST`). A switch is BROKEN when a slot of 20 px or more vanishes or appears, or the
silhouette moves by 10 % of the kit's pixels; POP above 6 %; MINOR above 2 %.

| | Switches | Worst (pixels changed at the switch, 1080 lines) |
|---|---|---|
| In the map's zones (Office, doors, the map world, pool, Run!, station, the Level 0 piles) | 145 BROKEN, 40 POP | open shelf file 5,165 (the folders' paper remapped), CRT 5,029 (LOD1 a bezel and a loose wedge, no tube), copier 4,063 (the body exploded into sheets), main drain grate 3,496, alarm exit body 3,323, the 70s dresser 3,155, open lateral file 2,864 (its folders a green slab), cable tray LOD2 1,754 (no rungs), janitor cart 1,549 / 536 (LOD2 without bucket and mop), keyboard 465 (98 tris, no keys), PC 326 (its back swapped), desk phone 313 |
| Culls of the desk electronics | 3 % of the screen height | at lodBias 1 (the Editor, iPhone, iPad, WebGL) a CRT went at 11.2 m, a PC at 10.7, a keyboard at 9.8, a desk phone at 6.9: desks across the Office empty |

#### What the kit pipeline does now

`Tools/Blender/frontrooms_kit/kitlod.py` (new) and a hook of five lines in `build_asset.py` (after the module's own LOD step, before the
export). A kit spec opts in with module attributes:

- `LOD_LEVELS = {1: "q", 2: "q"}`: "q" builds the module again with the same parts at that switch's quality: every round section and
  every bevel arc gets the fewest segments within half a pixel of LOD0 where the level is first seen (the switch height times 1,440
  lines), a bevel keeps LOD0's smooth shading at any size (its normals carry into the large faces beside it), a round section 1.5 px
  wide or more keeps it too, glass curves keep 8 segments or more, parts under 0.6 px are left out; UVs come from the same generators,
  so slots, textures and silhouettes stay where LOD0 has them. Hand-built level kits (`_run_b_common.levels`, `fr_lods`) are rebuilt
  from their LOD0 pass; authored LOD1 stand-ins (`_deskgear.lod1_only`) are left out of it. "keep" keeps the module's level, "old1" uses
  the old LOD1 further out.
- `LOD_MOVE = (d01, d12, dcull)`: the sidecar's `lodDistances`, only where a level showed too early (found by a sweep of the switch
  height, `tools/sweep_lods.py`: the largest height from which the old level reads as the one above).
- LOD0 is never touched: rebuilt, every one of the 77 kits' LOD0 is byte-identical in its FBX geometry (vertices, polygon indices,
  normals, UVs, material layers; `tools/fbxread.py`), and so is every kept level. Names, paths, GUIDs, the .meta files and every
  kit's level count are unchanged; sidecars change only `trianglesLod1` / `trianglesLod2` (54 / 40 kits) and `lodDistances` (19).

The desk electronics: the CRT's LOD1 rebuilt (1,456 -> 1,960 tris, the switch at 10 % as before), its cull 3 % -> 1 % (3.4 m / 33.5 m
at lodBias 1, 6.7 m / 67 m on Ultra). The keyboard, the PC and both desk phones keep LOD0 to 3.5 % of the screen height and their old
level after that (the keys are 2 px there), cull 1 % (keyboard 8.4 / 29.4 m at lodBias 1, PC 9.2 / 32.2, phones 5.9 / 20.8). Switches
moved for 19 kits in all: those four and the CRT, door frames and lites, stair flights, landings and guards, the fire annunciator, a
floor drain, a carton stack, the TV bracket, the pleated lamp (its pleats are angular features a coarser lathe would lose), the rolling
cabinet and two recede-room parts. The full list, tris per level and switch distances before and after: `kits/kit_lod1/results/kits_table.tsv`.

#### What was checked

The audit again on the package (`audit/new_r2`): the worst change at each rebuilt kit's switches 65,896 px -> 2,673 px in all.
In Unity, the map (seed 2554, `-tcSpaceAt 2 -tcWalk on` out of the start door, `FrontRoomsKitLodAB` clone-only): the Office room at
(288, 72) in Chunk (20, -5), its CRT at (298.63, 0.88, 81.79), stills at fixed points and a walk of 13.3 m toward the pod at 1.4 m/s,
once per lodBias. Each switch the camera sees during the walk gets a pixel test: the frame drawn with the group at its old level and at
its new one (hidden for a cull), the pixels of its screen box that move by more than 16/255 counted; VISIBLE at 6 px and 1 % of the
box (the stream probe's rule). TODAY = main; NEW = the package (round 2, job new2; the first NEW run, round 1, found the desk, the
cubicle panels and a third CRT level still popping, which round 2 fixed).

| Check | TODAY | NEW |
|---|---|---|
| The importer (FrontRoomsKitImporter) on the re-imported kits | - | all 77 built as their sidecars say, the same level counts, cross-fade on and animated; no .meta rewritten |
| Walk at lodBias 2 (desktop Ultra) | 182 switches in view, 24 seen, 7 VISIBLE (1,486 px): CRT LOD1 at 6.7 m x3 (271-692 px), desk phone, keyboard, a lamp housing | 169 / 22 / 1 VISIBLE (13 px: a desk phone's LOD1 at 11.9 m) |
| Walk at lodBias 1 (the Editor, iPhone, iPad, WebGL) | 240 / 55 / 27 VISIBLE (5,520 px): CRT LOD1 at 3.3 m (1,250-1,616 px), CRTs reappearing at 11.2 m x3, keyboard 714 px, PCs, desks, cubicle panels, chairs, lamp housings | 224 / 49 / 6 VISIBLE (172 px): 5 lamp housings (the troffer kit's run-time LODGroups, not kit FBX) and one desk at 9.8 m (66 px, 1.6 % of its box) |
| Stills at lodBias 1, 3.8 m / 11.8 m; Ultra 7.5 m / 14.5 m | loose grey wedges beside every CRT at LOD1; at 11.8 m no CRT, PC or keyboard on the desks | the tube and back, the keys; at 11.8 m all drawn |
| Console over the Unity runs | errors 0, exceptions 0 | errors 0, exceptions 0 |
| The film (TODAY / NEW walks, both biases, 23 s) | - | flash rule A (main's `flash_check.py`, a quarter of the whole screen) 0.5, PASS |

**Cost.** Triangles summed over the 77 kits: LOD0 204,139 unchanged; LOD1 66,948 -> 136,116; LOD2 13,368 -> 85,646 (a rebuilt level
keeps every part a player reads, so it is heavier than a decimated one; where a rebuilt level saved little the old level was kept and
shown later instead). In an Office: the CRT 1,960 tris to 33.5 m (lodBias 1) instead of 1,456 to 11.2 m and then nothing; the keyboard
1,306 to 8.4 m, then 98; the PC 740 to 9.2 m, then 270; the desk 560 -> 1,262; the task chair 1,601 / 420 -> 4,302 / 4,212; the
cubicle panels draw LOD0 (456-1,460 tris) to their cull. No new texture or material; draw calls rise only where a kit is now drawn
beyond its old cull (the desk electronics past 3 % of the screen height). Frame time on a phone with the heavier far levels was not
measured: a combined-test row.

My look (every tile of the sheet, every still, the film): at 3.8 m on the Editor's level the Office's CRTs in main have the wedges Red saw;
with the package they are whole, and the keyboards keep their keys; at 11.8 m the desks keep their monitors and PCs. The rebuilt
copier, lateral files, open shelf files, janitor cart, cable tray, mop rack, chair stack and the 70s dresser read as LOD0 at their
switches. Honest flaws: the lamp housings still switch (5 pops of 14-36 px at 12 m, lodBias 1; they are the troffer kit's own levels,
not this pipeline); one desk still moves 66 px at 9.8 m in the game though its rebuilt LOD1 reads the same in Blender; the cable tray's
LOD1 is today's (424 px at 461 px); Kit_JacketDraped and Kit_TaskChair_Charcoal were not rebuilt (their specs no longer rebuild main's
files); the far levels are heavier, so the device frame time is the open question.

#### Files

- Package `W/apply/kit_lod1_fix` (mkapply v2, not applied; `bash W/apply/kit_lod1_fix.sh`: DRY RUN OK on main; `fr land` dry run OK
  on `kits/kit_lod1/staging`, `fr gate` mac 0 / iOS 0, no C# in the package): 228 paths, 1 new: `Tools/Blender/frontrooms_kit/kitlod.py`;
  `build_asset.py`; 72 kit specs under `assets/` (`LOD_LEVELS`, `LOD_MOVE` and a comment each); 77 kits' `.fbx` and `.json` under
  `Assets/Resources/Props/Models/` (their 154 .meta files kept).
- Sheet `research/title_stream/images/kit_lod1_fix.jpg` (+ `_fit.txt`); film `research/title_stream/video/kit_lod1_fix_ab.mp4`
  (TODAY | NEW, the whole frames over the middle, the running count of VISIBLE pops, lodBias 2 then 1; 1920 x 1080, 30 fps, 23 s, H.264,
  no audio track, the FRONTROOMSSS tone mark, 7.0 MB).
- Work `W/structures_assets/kits/kit_lod1/`: `pipeline/` (the edited copy of main's kit pipeline), `overlay/`, `staging/`, `tools/`
  (audit_lods.py, sweep_lods.py, fbxread.py, analyse_audit.py, analyse_unity.py), `audit/` (TODAY, NEW and sweep results, ranked.tsv),
  `results/` (kits_table.tsv, unity_summary_new2.txt), the clone-only harness `harness/` (FrontRoomsKitLodAB), `run_kit_lod1.sh`;
  renders `W/structures_assets/renders/kit_lod1/` (today, new, new2).
- For the combined test: the map's Office on an iPhone and an iPad (Handheld, lodBias 1) with the package, frame time against today's;
  the Editor in Play (walk toward a pod from the far end: no CRT may change or vanish); the Run! rooms' cart, mop rack and cable tray.

**Landed.** 2026-11-13 05:56, account E (local_9cd27fc4): `kit_lod1_fix` (228 paths: 77 kits' FBX + JSON, build_asset.py, 72 specs, the new kitlod.py; LOD0 byte-identical; MANIFEST OK). Sheet `research/title_stream/images/kit_lod1_fix.jpg`, film `research/title_stream/video/kit_lod1_fix_ab.mp4`.

#### The smaller kits' levels (2026-11-13)

Line 游戏视觉 (game visual), stage SMALL-LOD of the session local_9cd27fc4's workflow kit_lod2 (account E), 2026-11-13 07:35 to
08:54. Blender only in the background (`-b`, 4.3.0); Unity only in `W/proj_unlock` under the slot rule (label SMALLLOD-fix, taking turns
with LAMP-LOD: 08:04-08:11 jobs today + new, 08:17-08:29 today2 + new2, 08:31-08:43 today3 + new3, 08:47-08:53 new4), on AC power, silent,
a private product name; main read only, nothing applied, no git, no download, nothing deleted (moved aside into
`W/_partial/small_lod/`). Journal: the SMALL-LOD lines of `W/structures_assets/journal.txt`; work `W/structures_assets/kits/small_lod/`.

**What was left** after KIT-LOD1 (the section above): the 35 smaller map-zone kits of its audit (locks and strikes, closers, kick and
push plates, casing guards, stair doors and rails, Run! fittings, station props; up to 111 px changed at a switch), the cable tray's
LOD1 (424 px at a 461 px tray), Kit_JacketDraped and Kit_TaskChair_Charcoal (their specs no longer rebuilt main's files) and one office
desk that still moved 66 px at 9.8 m in the game.

**The specs.** Main's kit pipeline (with KIT-LOD1's kitlod.py) rebuilds 36 of those 38 kits byte for byte at every level
(`tools/fbxread.py`: vertices, polygon indices, normals, UVs, material layers). The jacket's cloth bake read `Kit_TaskChair.fbx`, which
W2 (10-30) turned into the armless office chair; main's jacket (10-29) was baked over the armed chair, whose LOD0 is
`Kit_TaskChair_Charcoal`'s (geometry-identical to the 10-02 chair kept in `W/backup/office_props_w2_2026-10-30_213615`).
`jacket_draped.py` now reads `Kit_TaskChair_Charcoal.fbx`: its LOD0 and LOD1 rebuild byte for byte. `task_chair_charcoal.py` builds
`task_chair_armed.py`'s chair, which W2 gave a hand-built LOD2 and lodDistances; the guard chair drops both and keeps its two levels.

**Why most of these kits keep their old levels.** kitlod's "q" coarsens kitlib's primitives (round sections, bevels). The door
hardware's screws, strike lips and closer bodies are their own meshes, so "q" gave LOD0 again (a kick plate 2,938 tris at every level,
a closer body 3,236), and on phones and WebGL (the ReducedTier of FrontRoomsDoubleDoorKit, FrontRoomsAlarmTell and
FrontRoomsAlarmDoorLook) the plates, the casing guards, the detector and the horn start at LOD1, so a heavier LOD1 lands on the phone at
every distance. The plan (`kits/small_lod/tools/make_plan.py`, `audit/plan_v6.json`), per kit from the audit and a sweep
(`tools/sweep_run.sh`: KIT-LOD1's sweep_lods.py, each old level against LOD0 from the switch's height down):

- "q" where it coarsens a kit and reads as LOD0 (13 kits): the stair leaves and the north frame (the hinge knuckles stay), the alarm
  horn, the Run! door frame, the casing guards (324 tris: LOD0 at every level), the closer shoe, the floor slot, the magnet holder,
  the station TV (fewer tris than before: 4,724 / 4,466 -> 2,986 / 3,134); the conduit run keeps KIT-LOD1's rebuilt LOD1, and the
  desk's LOD1 is rebuilt for its 46 m switch.
- Otherwise the old level shown later (LOD_MOVE, the sidecar's lodDistances in metres at lodBias 1) at the largest screen height where
  it changes at most 6 px or 1 % of LOD0's pixels; for a pop measured in the game, its distance times sqrt(px / 6) if that is further:
  kick plates 2.5 -> 4.9 m (map) and 6.1 m (pairs), push plate 1.5 -> 4.6 m, strikes 1.5 -> 2.9 m, closer body 1.5 -> 7.2 m,
  detector 3 -> 9.1 m, chain staple 2 -> 6.1 m, pipe hanger 2 -> 7.6 m, sprinkler head 1.5 -> 3.7 m, magnet plate 2 -> 6.1 m, heavy
  hook 3 -> 11.5 m, register book 3 -> 9.2 m, ring buoy 2.5 -> 14.9 m, torchiere 8 -> 19.5 m, jacket 4 -> 15.3 m, the guard chair and
  hat stand from 10 % of the screen to 29 m and 44 m, the stair wall rail 4 -> 19.1 m and barrier 4 -> 29.8 m (inside a 7 m shaft:
  LOD0 always).
- "old1" (LOD2 = the old LOD1) for 8 kits whose LOD2 changed what a player reads: the strikes, the closer forearm, the jacket, the
  barrier, the cable tray, the notice board.
- The cable tray: its cables keep LOD0's 8 sides at every level (5 at LOD1 moved their outline and facets along the whole 3 m tile;
  36 tris in all), LOD1 kept, LOD2 = that LOD1.
- Culls of 10 px or more moved to 6 px, or dropped where 6 px lies past the map camera's far plane (46 m: Level 0's build radius 2 x
  24 m - 2): the strikes, the closer body and forearm moved; the floor slot and cable tray (both culled at 69 px), the casing guards
  (28 px), the exit crossbar (25 px), the conduit run, the notice board, the pipe hanger, ring buoy, register book, guard chair and
  ladder chair no longer culled.
- The desk keeps LOD0 to the 46 m far plane (its rebuilt LOD1 saved 104 tris and still moved 66 px in the game's light at 9.8 m).
- Kit_HoseCabinet kept as it is (1 px at its switch).

The Unity walks found more, added between holds: Kit_LadderChair (a Level 0 hotel pile; its LOD1 moved 149-419 px at 6.2 m at lodBias 1
while Blender measured 102 px: LOD0 to the far plane, a rebuilt LOD1 is LOD0), Kit_Lock_Lever and Kit_Lock_Rose (+ their _Brass: LOD2
4 -> 7 m and 5 m), Kit_DeskPhone (+ _Corded through base.LOD_MOVE: LOD0 5.94 -> 9 m, 13 px at 11.9 m on Ultra), and on the corridor
down to the EXIT the station's notice board (37 px), key tag (+ _Blue, _White: LOD2 3 -> 7.5 m, 33 px), key switch plate (8 -> 15.6 m),
conduit run (8 -> 19.5 m) and the EXIT door's crossbar (6 -> 18.3 m), all LOD2 -> LOD1 as the camera came near. In all 51 kits and 43
specs; LOD0 byte-identical in every FBX, 61 lower levels byte-identical, 32 rebuilt; names, paths, GUIDs, .meta files and level counts
unchanged; sidecars change only `lodDistances`, `trianglesLod1` and `trianglesLod2`. The full list with tris and distances before and
after: `kits/small_lod/results/kits_table.tsv`.

**What was checked**

| Check | TODAY | NEW |
|---|---|---|
| Blender audit (KIT-LOD1's audit_lods.py: each switch at its own size on a 1080-line screen, 6 views, slot, look and texture passes) | 93 switches: 30 BROKEN, 9 POP, 22 MINOR, 32 OK | 89 OK, 4 MINOR (the key tags' and the conduit run's first switch, main's) |
| The importer (FrontRoomsKitImporter) on the re-imported kits | - | all 51 built as their sidecars say (level counts unchanged, heights and triangle counts as the sidecar, cross-fade on and animated); no .meta rewritten |
| Office walk (KIT-LOD1's 13.3 m toward the pod), lodBias 2 (desktop Ultra) | 169 switches in view, 22 seen, 1 VISIBLE: the desk phone's LOD1 at 11.9 m, 13 px | 164 / 21 / 0 |
| Office walk, lodBias 1 (the Editor, iPhone, iPad, WebGL) | 157 / 49 / 5, all lamp housings (the desk measured 52 px at 9.8 m in hold 1, under 1 % of its box in holds 2 and 3) | 149 / 44 / 5, the same lamp housings |
| Down the corridor to the stairwell's EXIT door (22.3 m), lodBias 2 | 357 / 47 / 2: the station's heavy hook (15 px) and register book (9 px) at 6 m | 356 / 42 / 0 |
| The same, lodBias 1 | 276 / 62 / 6: key tag 37 px at 4.5 m, notice board 34 px at 8 m, conduit run 17, exit crossbar 15, key switch plate 12 (LOD2 -> LOD1), a lamp housing | 264 / 57 / 1, the lamp housing |
| Inside the stair cell toward the EXIT door's stair face, lodBias 2 / 1 | 20 / 0 / 0; 16 / 8 / 0 | 20 / 0 / 0; 15 / 7 / 0 |
| Door corridor (15.8 m toward 61 door kits), lodBias 2 | 265 / 32 / 0 | 277 / 33 / 0 |
| The same, lodBias 1 | 243 / 53 / 14: 7 ladder chairs LOD1 -> 0 at 6.2 m (196-414 px), lever 12 px and rose 6 px at 4 m, 5 lamp housings | 244 / 45 / 5, the lamp housings |
| VISIBLE pops in kits, every walk | lodBias 2: 3; lodBias 1: 14 | 0; 0 |
| Console over the Unity runs | errors 0, exceptions 0 (today, today2, today3) | errors 0, exceptions 0 (new, new2, new3, new4) |

The walks (seed 2554, `FrontRoomsSmallLodAB`, clone-only): every LODGroup within 45 m followed by Unity's rule each frame; each switch
the camera sees gets the pixel test (the frame with the group at its old and its new level, cross-fade off; VISIBLE at 6 px and 1 % of
its 1280 x 720 screen box, the stream probe's rule). Office: KIT-LOD1's 13.3 m toward the pod. Stairwell: seed 2554's floor 1 keeps
C22's one-cell vestibule (the game's log: the walkable stair's X1 does not fit), so one walk goes 22.3 m down the corridor to its EXIT
door (past the start room's station; the chained stair leaf, its frame, plates and crossbar), the other inside the cell from the far
door toward the EXIT door's stair face (closers, plates). Door corridor: the largest cluster of door kits within 60 m of the player (61
within 7 m of each other, at (265, 69)), the longest clear line toward it (15.8 m, through a Level 0 room with a pile of ladder
chairs). TODAY = main (today3, hold 08:31-08:43), NEW = the final package (new4, hold 08:47-08:53; the take's sync
copied 0 files, so main was the same): the same camera on the same frames.

My look (every tile of the sheet, the walk frames it shows and the strips behind them): in the door corridor at lodBias 1 TODAY the seven
ladder chairs of the Level 0 pile change the shading of their seats and rails at once as the camera passes 6.2 m (the decimated LOD1's
normals in the game's light: 196-414 px each, where Blender's flat light measured 102 px); NEW draws them as LOD0 the whole walk. On the
way to the EXIT the start room station's notice board, key tag and conduit run fill in as the camera nears (TODAY); in NEW nothing on
that wall changes. Inside the stair cell nothing changes in either run. In the Blender strips TODAY's kick and push plates lose their
screws, the stair doors and the north frame their hinge knuckles, the strikes their lips, the cable tray's cables turn 5-sided and the
jacket's LOD2 caves in; NEW's switches come where the old level reads as LOD0 (a few pixels at their smaller size) or keep LOD0's parts.

**Cost.** Triangles summed over the 51 kits: LOD0 120,100 unchanged; LOD1 40,910 -> 43,154; LOD2 14,176 -> 20,988. Most kits keep their
old levels, so the cost is LOD0 (or a LOD0-like LOD1) drawn further: a map kick plate's 2,950 tris to 4.9 m at lodBias 1, 9.8 m on
Ultra; the exit crossbar's 3,588-tri LOD1 to 18.3 m; the ladder chair's 1,778 and the desk's 1,366 to 46 m. On phones the plates and
the detector keep their levels (they start at LOD1 as before; the push plate's LOD2 comes at 12 m instead of 6, the detector's at 12
instead of 9); the horn's LOD1 goes 284 -> 1,972 tris and the casing guards' 28 -> 324.
Dropped or moved culls add draws only past the old culls, inside the 46 m far plane. No new texture or material. Device frame time not
measured: a combined-test row.

**Honest flaws.** The lamp housings remain (FrontRoomsTrofferKit's run-time levels: LAMP-LOD's stage). The walkable stair's wall rail
and barrier were checked in Blender only (no walkable stair on seed 2554's floor 1). Several NEW switches still change 3-8 px at their
(smaller) size; the game's pixel test puts them under VISIBLE. The key tags' and the conduit run's first switch stay MINOR in Blender
(13 and 57 px): moved (1 -> 1.5 m; 3 -> 9.2 m with the LOD1 rebuilt for it) they showed 28 and 19 px in the game (hold 3), so they
stay as main has them. The desk's and the ladder chair's LOD1 never show inside the map's 46 m: LOD0 costs that much more there. Other kits may still pop on walks not taken here (each walk of this stage found a few).

**Files**

- Package `W/apply/kit_lod2_fix` (mkapply v2, not applied; `bash W/apply/kit_lod2_fix.sh`: DRY RUN OK on main; `fr land` dry run OK on
  `kits/small_lod/staging`, `fr gate` mac 0 / iOS 0, no C#): 145 paths, none new: 51 kits' `.fbx` and `.json` under
  `Assets/Resources/Props/Models/` (their 102 .meta files kept) and 43 specs under `Tools/Blender/frontrooms_kit/assets/`
  (`LOD_LEVELS`, `LOD_MOVE` and a comment each; the jacket's chair path, the guard chair's levels, the cable tray's cables).
- Sheet `research/title_stream/images/kit_lod2_fix.jpg` (+ `_fit.txt`).
- Work `W/structures_assets/kits/small_lod/`: `pipeline/` (main's kit pipeline at the start), `v6/` (with the plan), `overlay/`,
  `staging/`, `tools/` (make_plan.py, apply_plan.py, spec_fixes.py, build_shards.sh, compare_main.py, audit_run.sh, sweep_run.sh,
  analyse_small.py, sheet_tiles.py, walk_crops.py, make_captions.py), `audit/` (today, v1-v6, sweeps), `results/` (kits_table.tsv,
  unity_summary_new4.txt), the clone-only harness `harness/` (FrontRoomsSmallLodAB), `run_small_lod.sh`, `make_small_lod_sheet.py`;
  renders `W/structures_assets/renders/small_lod/` (today, new, today2, new2, today3, new3, new4).
- For the combined test: a door-heavy corridor and the start room's station on an iPhone and an iPad (the horn's and the guards'
  heavier LOD1 there, frame time against today's); the Editor in Play: walk down the corridor to the EXIT door and up to a Level 0
  pile of ladder chairs (nothing may change as the camera nears).

**Landed.** 2026-11-13 08:57, account E (local_9cd27fc4): `kit_lod2_fix` (145 paths: 51 kits' FBX + JSON, 43 specs; LOD0 byte-identical; MANIFEST OK). Sheet `research/title_stream/images/kit_lod2_fix.jpg`.

#### The lamp housings' levels (2026-11-13)

Line 游戏视觉 (game visual), stage LAMP-LOD of the session local_9cd27fc4's workflow (account E), 2026-11-13 07:42 to 09:02. Unity
only in `W/proj_unlock` under the slot rule, taking turns with the stage SMALL-LOD (label LAMPLOD-fix: 07:54-07:59, job today;
08:11-08:17, job new; 08:29-08:31, job cost; 08:43-08:47, job hall2), on AC power, silent, a private product name; main read only,
nothing applied, no git, no download, nothing deleted (moved aside into `W/_partial/`). Journal: the LAMP-LOD lines of
`W/structures_assets/journal.txt`; work `W/structures_assets/kits/lamp_lod/`.

**Red's words** (2026-11-13 00:31:47, the line's chat): "然后在无限流房间里，我希望不要出现那种只有到摄像机移动到物品面前了之后才会渲染的这种逻辑，因为很多时候远距离比如说已经看到了office的电脑主机和屏幕模型，但是因为距离太远所以以至于模型被低模型代替了，导致了穿帮，我需要你fix it".
Since kit_lod1_fix the kits' FBX levels read as the level before them where they switch. What still swapped in the map were the lamp
housings: their LODGroups come from the lamp kits' prefabs and are made at run time by `FrontRoomsTrofferKit.Build` (L03) and
`FrontRoomsLampKit.Housing` (the zone lamps), so the kit pipeline never saw them.

##### What switched

| Lamp group | Tris LOD0 / 1 / 2 | Prefab levels at lodBias 1 (desktop Ultra, lodBias 2) | Where |
|---|---|---|---|
| L03 troffer housing | 396 / 216 / 44 | LOD1 at 4 m, LOD2 at 12 m, culled at 46 m (8 / 24 / 92 m) | Level 0, Low and Tall rooms, the start room, the station; the stream |
| L03 soil stain | 8 (one level) | culled at 12 m (24 m) | beside every troffer |
| O-C pendant housing | 770 / 322 / 90 | 4 / 12 / 46 m (8 / 24 / 92) | the Office's Standard rooms |
| strip; remote plate | 2,362 / 874 / 14; 136 / 78 / 38 | 4 / 12 / 46 m | the map's Run! rooms (the plate on every tier) |
| wall box; niche; small niche; flush; globe | 600 / 134 / 40; 2,736 / 714 / 96; 2,064 / 538 / 72; 256 / 88 / 24; 5,436 / 1,788 / 208 | 4 / 12 / 46 m | the map's pool zones, scene 4 |
| wall pack; dock arm | 588 / 276 / 78; 2,836 / 1,746 / 178 | 6 / 20 / 80 m; 6 / 18 / 60 m | scene 4, the title's dock (held there) |

The lens is in none of these groups: it is one renderer with no level, never culled, the one the lamp logic drives.

Measured in the map's own frames by a clone-only probe (`FrontRoomsLampLodAB`, riding the title harness's walk out of the start door
into the map, seed 2554): KIT-LOD1's Office walk; a tall Level 0 hall the probe picked (from under a Level 0 troffer, the straight
stretch along a grid axis with the most troffers in clear sight: (295.5, 55.8) to (313.5, 55.8), +X, ceiling 5.4 m, 48 troffers in
sight from the start); and a hall of the 2.9 m rooms ((274.5, 1.8) to (274.5, 19.8), +Z, 17 troffers, seen down to 3.5 degrees). The
sweep: at points 1 m apart along each walk, every lamp group in view, within the far plane (46 m: the map's SightDistance) and in clear
sight, rendered at 1920 x 1080 with every lamp group at LOD0 (cross-fade off), then this group alone at LOD1, LOD2 and culled; a
level differs (VISIBLE) where 6 px and 1 % of the group's screen box move by more than 16/255, the stream probe's rule. A third render
of the unchanged frame (the control) moved 0 px in all 3,399 rows. The tall hall and the Office (2,650 rows), by distance:

| Against LOD0 | 6-8 m | 8-10 m | 10-12 m | 12-16 m | 16-24 m | 24-32 m |
|---|---|---|---|---|---|---|
| troffer LOD1 | 15 of 38 VISIBLE (163 px) | 0 of 53 (103 px) | 0 of 49 (4 px) | 0 of 134 (4 px) | 0 of 179 (2 px) | 0 of 27 (0 px) |
| troffer LOD2 | 38 of 38 (688 px) | 51 of 53 (990 px) | 28 of 49 (258 px) | 63 of 134 (415 px) | 42 of 179 (201 px) | 7 of 27 (84 px) |
| troffer culled | 38 of 38 (1,388 px) | 52 of 53 (1,433 px) | 49 of 49 (724 px) | 129 of 134 (757 px) | 161 of 179 (314 px) | 21 of 27 (186 px) |
| pendant LOD1 | 0 of 34 (224 px) | 0 of 34 (170 px) | 0 of 33 (77 px) | 0 of 54 (63 px; 18 past 14 m) | 0 of 27 (17 px; 0 past 20 m) | - |
| pendant LOD2 | 14 of 34 (875 px) | 10 of 34 (337 px) | 9 of 33 (191 px) | 16 of 54 (141 px) | 3 of 27 (36 px) | - |
| pendant culled | 30 of 34 (3,990 px) | 32 of 34 (1,350 px) | 31 of 33 (842 px) | 42 of 54 (497 px) | 27 of 27 (229 px) | - |
| soil culled | 0 of 38 (0 px) | 0 of 53 (0 px) | 0 of 50 (0 px) | 0 of 137 (0 px) | 0 of 180 (0 px) | 0 of 25 (0 px) |

The hall of the 2.9 m rooms (749 rows) agrees: troffer LOD1 never VISIBLE (46 px at most within 4 m, 12 px past 10 m, 0 past 16 m),
LOD2 VISIBLE out to 14.4 m (122 px at 12-16 m, 4 px at most past 14.5 m), culled VISIBLE out to 19 m, the soil 0 px.

What it looks like (the sheet's crops, one lamp at one distance, only its level changing): the troffer's LOD1 moves one line, the
door frame's near edge; its LOD2 has no door walls and flat channels, so the lit return of the lens shows along the far edge as a
bright line, with sparks where the flat ring leaves gaps; culled, the lens hangs without its frame. The pendant's LOD2 drops a canopy
and its cable; culled, only the lens strips are left. KIT-LOD1's "five lamp housings at 12 m" in the Office were the pendant's
(LOD2 -> LOD1, 14-36 px); in the tall hall the troffer's LOD2 -> LOD1 at 12 m moved 61-270 px at lodBias 1. The soil's stain is
9/255 at most at any distance: its cull is never over the threshold, so it stays as it is.

##### What the kits do now

`FrontRoomsTrofferKit.SetHousingLevels(group, lod0Metres)` (new, beside `Build`) sets a housing's levels as it is built, before
anything holds it: LOD0 down to the group's relative screen height at `lod0Metres` with lodBias 1 and the game camera's 76 degrees
(size / (2 d tan 38)), LOD1 from there on, every lower level at a relative height of 1e-6 (a 1.2 m housing at 780 km: never reached)
and the last at 0 (never culled); the group's renderers, its fade mode (cross-fade, animated) and FrontRoomsLodFade's widths kept.

- `FrontRoomsTrofferKit.Build`, the L03 housing: `HousingLod0Metres` = 16 m (32 m on Ultra, 24 m at Very High's 1.5). LOD1 reads as
  LOD0 past 10 m, so the switch keeps 6 m of margin at lodBias 1 and still reads at Medium's 0.7 (11.2 m: 12 px at most).
- `FrontRoomsLampKit.Housing` (every zone-lamp housing, through `Build` and `BuildHousing`): the pendant 16 m as well (LOD1 18 px at
  most past 14 m); every other family LOD0 at any distance (`float.PositiveInfinity`): none is in the measured rooms, so no lower
  level of theirs is trusted.
- The soil keeps its prefab's level.

Read back in the game (job new, the census): troffer 0.048958 / 1e-6 / 0 (the prefab's 0.195831 / 0.065277 / 0.017029); pendant
0.097916 / 1e-6 / 0 (0.391662 / 0.130554 / 0.034058); soil 0.071677 (unchanged).

Unchanged: every mesh and prefab (LOD0 included); the lens and its property block, so flicker, dim, dead, the Relay's warning and the
blackout (they write the lens and the Lights, never a housing); the Relay's lamp hash (`RegisterLamp` still takes every level's
renderer); the phone tier and WebGL players (no housing; only the remote plate, built on every tier, now draws its LOD0, 136 tris, at
any distance); the stream's hold (stream_lod: `HoldDetail` keeps the levels a group has when it is first held as its own and gives
them back at the release, so the stream holds as before and the map gets these levels after the start door).

##### What was checked

Jobs today (main) and new (the package), each the title, Space at 2 s, the walk out of the start door into the map and the probe;
job cost (the package, the title harness's back walk so the start door has shut); job hall2 (the package: the hall of the 2.9 m rooms
walked with the package's levels and again with the prefabs' levels set on every lamp group by the probe, main's behaviour in the same
run; the hold check). The walks: the camera 1.62 m over the floor at 1.4 m/s, every LODGroup within 60 m followed by Unity's own rule,
each switch the camera sees given the pixel test at 1280 x 720 (the frame with the group at its old level and its new one), VISIBLE at
6 px and 1 % of its box, as in KIT-LOD1.

| Check | TODAY | NEW |
|---|---|---|
| Visible lamp pops, Office walk, lodBias 2 (Ultra) | 0 (14 lamp switches seen) | 0 (none seen) |
| ... lodBias 1 (the Editor's High) | 4: pendant LOD2 -> LOD1 at 12 m, 14-36 px | 0 (8 pendant switches at 16 m, 0 px) |
| Tall Level 0 hall, lodBias 2 | 2: troffer LOD2 -> LOD1 at 24 m, 19 / 37 px | 0 (7 troffer switches at 32 m, 0 px; 18 soil appearances, 0 px) |
| ... lodBias 1 | 7: troffer LOD2 -> LOD1 at 12 m, 61-270 px (949 px) | 0 (26 troffer switches at 16 m, 1 px at most; 25 soil, 0 px) |
| Hall of the 2.9 m rooms, lodBias 2 / 1 (TODAY = the prefabs' levels, same run) | 0 / 3: troffer LOD2 -> LOD1 at 12 m, 37 / 8 / 8 px | 0 / 0 |
| Every switch in view, kits included, Office and tall hall, lodBias 2 / 1 | Office 1 / 6, hall 2 / 7 | Office 1 / 2 (the desk phone 13 px; the keyboard 22 px and the desk 77 px: SMALL-LOD's), hall 0 / 0 |
| The tall hall's start still, TODAY against NEW (the same pose, cross-fade off) | - | 2,601 px of far troffer edges at lodBias 1 (LOD2 -> LOD1 past 12 m), 451 px at lodBias 2 (past 24 m); two lamps caught at another flicker moment set apart |
| The stream's hold (job hall2) | - | at title 8 s 632 groups held, the lamp groups with the package's levels as their own (troffer 60 x 0.048958 / 1e-6 / 0, pendant 12 x 0.097916 / 1e-6 / 0, strip 8 at LOD0 only; soil 60 as before); after the start door shut the release done and every held group still there (49; lamp groups 24) on those levels |
| Lamp modes (each lens's emission from its property block, 13 samples over 3 s) | tall hall's 197 fixtures: 120 steady, 38 stutter, 18 failing, 16 dead, 5 dim | the same; the low hall's 163: 104 / 30 / 21 / 7 / 1 |
| Console over every Unity run (4) | errors 0, exceptions 0 | errors 0, exceptions 0 |
| Film flash rule A (main's `flash_check.py`, a quarter of the whole screen) | - | 0.5 (window 0.5), PASS |

**Cost.** The lamp housings' triangles in the frustum within the far plane (the map has no occlusion culling, so every floor's lamps in
the frustum count): tall hall start Ultra 20,968 -> 68,756, lodBias 1 12,148 -> 53,808; Office start Ultra 29,098 -> 88,954, lodBias
1 16,114 -> 66,330. The same groups are drawn (no draw call added: within the far plane no housing was culled at lodBias 1 or 2, and the
soil keeps its cull). Interleaved timing, the frame at each pose rendered with the package's levels and with the prefabs', alternating,
24 rounds, lodBias 2, cross-fade off, load 9-10: 1080p 25.39 / 26.30 ms (Office start), 26.11 / 26.65 (tall hall start), 17.55 /
16.98 (its end); 7680 x 4320 108.34 / 111.41, 121.76 / 120.25, 54.55 / 54.62; the low hall 20.13 / 19.68 and 18.20 / 18.09 (8 rounds):
-3.5 % to +3.4 %, inside the noise. No memory: every level's mesh was loaded already.

My look (every tile of the sheet, the stills, the film): the troffer's LOD1 is the troffer; its LOD2 is the frame drawn thinner on the
near side and a bright return line on the far side, which is what flickered in at 12 m in the hall; culled, the lens loses its frame.
The pendant's LOD2 loses the canopy and cable a player sees against the lit ceiling. With the package the far troffers keep their
frames and the pendants their cables at every distance a walk reaches; the walks show no lamp change as the camera comes near.
Honest flaws: the switch distances are set for lodBias 1 and up; the desktop's lower presets bring them nearer by their bias (Medium
0.7: 11.2 m, fine; Low 0.4 and Very Low 0.3: 6.4 m and 4.8 m, where LOD1's door edge can show, as at 4 m today); the families other
than L03 and O-C hold LOD0 without a measurement in the map (strip, plate, pool and structure lamps: a few thousand triangles each on a
desktop); the sweep reaches 30 m (the halls' free stretches) while the far plane is 46 m (the measured differences fall with distance);
the timing is this Mac's, a weaker desktop GPU is a combined-test row; `FrontRoomsTrofferKit.cs` was run as 05c1bbb3, the package's
7bc870e6 differs only in its comment's numbers (`kits/lamp_lod/tested/`).

##### Files

- Package `W/apply/lamp_lod` (mkapply v2, not applied; `bash W/apply/lamp_lod.sh`: DRY RUN OK on main; `fr land` dry run OK on
  `kits/lamp_lod/staging`, `fr gate` mac 0 / iOS 0): `Assets/Scripts/Rendering/FrontRoomsTrofferKit.cs` 3082fe72 -> 7bc870e6,
  `Assets/Scripts/Rendering/FrontRoomsLampKit.cs` 7ca3b087 -> 4cdc45cb; the two metas kept.
- Sheet `research/title_stream/images/lamp_lod.jpg` (+ `_fit.txt`); film `research/title_stream/video/lamp_lod_ab.mp4` (TODAY | NEW,
  the tall hall then the Office at lodBias 2 and 1, the running count of visible lamp pops, each boxed for 1 s in the hall; 1920 x
  1080, 30 fps, 53 s, H.264, no audio track, the FRONTROOMSSS tone mark).
- Work `W/structures_assets/kits/lamp_lod/`: the clone-only probe `harness/` (FrontRoomsLampLodAB), `run_lamp_lod.sh`,
  `office_choice.txt` (KIT-LOD1's), `hall_choice.txt`, `hall2_choice.txt`, `tools/analyse_lamp.py`, `prep_tiles.py`,
  `make_lamp_lod_film.py`, `make_lamp_lod_sheet.py` + `lamp_lod_captions.json`, `overlay/`, `base/`, `gate/`, `staging/`, `tested/`,
  `results/`; renders `W/structures_assets/renders/lamp_lod/` (today, new, cost, hall2: walks, sweeps, crops, stills; tiles).
- For the combined test: the Editor in Play (High) and a desktop player on Ultra: walk down a Level 0 hall and into an Office, no lamp
  frame, canopy or cable may change as the camera nears; the start door walk (the stream holds, then the map's levels); a weaker
  desktop GPU's frame time in a Level 0 hall against today's.

**Landed.** 2026-11-13 09:03, account E (local_9cd27fc4): `lamp_lod` (FrontRoomsTrofferKit.cs, FrontRoomsLampKit.cs; MANIFEST OK). Sheet `research/title_stream/images/lamp_lod.jpg`, film `research/title_stream/video/lamp_lod_ab.mp4`.


## Four new rooms in the stream (2026-11-13)

Line 游戏视觉 (game visual), the title-families workflow wf_6f5340e7-f18 of session local_9cd27fc4 (account E), 2026-11-13 00:2x to 04:2x:
four builder stages (FAM-COMPUTER, FAM-FILES, FAM-TRAINING, FAM-DOCK), then FAM-INTEGRATE (the enum, the switch, the programmes, the
run through every programme). Unity only in `W/proj_unlock` under the slot rule (FAM-INTEGRATE's label INTEGRATE-fam: one hold
03:48-04:07 for the runs, two short ones 04:08-04:12 for the Editor's preview check), on AC power, silent (`m_DisableAudio` 1 and the silencer, never `-audioCapture`), a private product name; main read only,
nothing applied (package `title_families`, below), no git, no download, nothing deleted (moved aside into `W/_partial/`). Journal: the
FAM-* lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, plain user turns, after the ask '场景 4 的哪些房间放进无限流？' with the sheets
`research/structures_assets/sheets/structures_g3_sp3.jpg` and `structures_g4_sp5.jpg`): 2026-11-13 00:06:36 "先加机房（推荐）", then
00:06:52 "每间都加" -> every room of scene 4 the port audit offered (`research/structures_assets/60_build.md`, "Porting the structures
upgrades to the game: audit", PA.4 / PA.5 item 3: SP3's computer room, the file mezzanine, the training room flattened to the slot, SP5's
dock) becomes a room of the title stream, the computer room first. The wish they answer, 2026-11-04 09:13:40 (this file's head):
"...我希望你在这个无限流房间的里增加上这些不同的房间作为最开始无限流房间的设计".

**What the player sees.** The title opens as it did: the logo, then the Office at 12 s, Run! at 33 s, the night post at 64 s and the pool at
85 s, a Level 0 room between every two. Where the Tour used to start again (1:46), it now goes on: through an office door into a machine
room of beige and charcoal cabinets on a raised floor with the reel drives facing the camera, then through a steel back-of-house pair into
the file room's aisle between two banks of mobile shelving, then into a loading dock in painted block with a sodium slot under a half-open
coiling door, then through a walnut pair into a training room set out for a session, and back through Level 0 to the Office (3:10).
Descent goes down through them, and Drift draws them like the other families. (Sections 3.2 and 3.3 describe the programmes and the
families before this section; the tables below are the programmes now.)

### The programmes (TODAY = main e2276dd8, NEW = the package)

| Programme | TODAY | NEW | Loop |
|---|---|---|---|
| Tour (Red's pick, 11-04) | OFFICE, L0, RUN! (2 slots), L0, NIGHT POST, L0, POOL, L0 | the same, then COMPUTER, L0, FILES, L0, DOCK, L0, TRAINING, L0 | 9 rooms, 93.9 s -> 17 rooms, 177.4 s |
| Tour, pool stops off | OFFICE, L0, RUN!, L0, NIGHT POST, L0 | the same, then COMPUTER, L0, FILES, L0, DOCK, L0, TRAINING, L0 | 7 -> 15 rooms, 73.0 -> 156.5 s |
| Descent | OFFICE, RUN!, LOW, NIGHT POST, (CLUB), POOL, DARK POOL, WAKE | OFFICE, TRAINING, COMPUTER, FILES, RUN!, DOCK, LOW, NIGHT POST, (CLUB), POOL, DARK POOL, WAKE | 8 -> 12 rooms, 83.5 -> 125.2 s (the club is not built and is skipped) |
| Drift bag | OFFICE, RUN!, NIGHT POST, POOL, LOW, (CLUB) | + COMPUTER, FILES, TRAINING, DOCK | a seeded shuffle, one or two Level 0 rooms between families; seed 1 now: R2 TRAINING, R4 DOCK, R7 COMPUTER, R9 RUN!, R12 FILES, R14 LOW, R17 POOL |
| The Editor's edit-mode preview | the seven families | + the four | one room each |

Why this order (the pacing):
- **The Tour keeps its first loop as it was.** Office, Run!, the night post and the pool are Red's four stops of 11-04 (section 8: TF-1
  "全部按推荐", the night post as the third stop), the pool keeps its place at room 9 (85 s), and the first 100 s still show the four kinds
  of room the App Store film was planned around. Nothing a player already sees in the first minute and a half changes.
- **The computer room first among the new ones** ("先加机房"): it is the first room after the pool's Level 0 room (its door opens at 106.1 s).
- **A Level 0 room between every two families**, as the Tour always had: every family room is a surprise against Level 0, the airlock rule
  holds by construction (the room past a family room is always Level 0), and the door culling sees one furnished room at a time.
- **The dock between the files and the training room.** Three of the four are furnished Level 0 rooms (SP3 is Level 0's field: paper walls,
  lay-in ceiling, L03); in a row with the Level 0 breaths they would make seven paper rooms running. The dock's block walls, black soffit and
  sodium break the run, as Run! breaks the first half; the training room comes last, so the loop returns to the Office from an office
  floor's room.
- **The loop is longer (177.4 s against 93.9 s), the pace is not**: a room every 10.4 s, a family every second room, as before. Most players
  press Space in the first 30 s and never reach the loop's end either way.
- **Descent** is the way down through the building: the office floor (Office, its training room, its machine room, its records), then the
  back of house (Run!, the dock, the stock room), the night post and the pool level, then WAKE. No Level 0 breaths, as before; the door
  between two family rooms wears the look of the room it opens into.
- **Drift** takes all four into its bag: the rule a family never comes within five rooms of itself is unchanged (one copy in the bank).

The doors (zone doors, D-1 / D-2: every door that touches a family room wears that family's look on both faces, a door opens into the look of
the room behind it; Red 2026-11-05 19:35:21 keeps Level 0's doors):

| Room | Its door look | Why |
|---|---|---|
| Computer room | O-1, the Office's (walnut leaves, the office casing and lites) | an office floor's machine room; B-2's louvre would vent a halon room, which must stay tight |
| File mezzanine | B-2, back of house (painted hollow-metal pair, lite and louvre) | a records store is back of house |
| Loading dock | B-2 | the dock behind the stock room's steel pair (what every render of it shows) |
| Training room | none: Level 0's walnut pair | SP3 is Level 0's field; a zone door would announce an Office that is not there |

The start door's rule is unchanged: the start door always opens from a Level 0 room and is always a Level 0 door (the airlock, section 3.5;
rule S1 of the zone doors): Space in a new room hands over that room and the sealed Level 0 room past it, whose far door is dressed Level 0
unseen when it previewed a family (seed 1's room 3 previewed the dock's B-2; after Space in the training room it was walnut).

What changes in code (package `title_families`): `FrontRoomsRoomStream.TitleRooms.cs` (`TitleFamily` + `Computer, Files, Training, Dock`,
appended, never renumbered: each family's bank seed is 7919 x its number + 104729; the four programme arrays; the preview list;
`DoorZoneOf`; `ConfigureVignetteLamps` calls the dock's `DockLampDeal` before `StrikeCapped`), `FrontRoomsTitleVignettes.cs` (`Available`:
each room's own check of its kits and surfaces, `ComputerAvailable`, `FilesReady()`, `TrainingAvailable`, `DockAvailable()`; `Build`: the
four builders), and the four builders' new partial files. `FrontRoomsRoomStream.cs` is not touched: nothing in it is per family (the no-pop
hold reaches each vignette as it is attached, `TitleVignetteMoved`). Unchanged: Today, WebGL (Today), `RoomRule`
(Lobby), the 12 m module and its door lines, the walnut pairs' 0.9 s, the 1.15 m/s crawl, rooms 0 and 1, the handoff calls, the airlock,
`StrikeCapped`'s list (none of the four needs it), the rebase rule (waits for a Level 0 room), the sound hooks.

### What was checked in the stream (FAM-INTEGRATE, 03:48-04:12)

The clone `W/proj_unlock` = main (every file main changed since 00:00 brought to main's sha1 at the take: RoomStream 40027aab -> b86baac3
and the two wall fixture files, stream_lod's) + the package's ten files; the master title harness (`FrontRoomsTitleCapture`, clone-only,
c76948f1) with its own switches (`-titleProgramme`, `-titleDriftSeed`). Roslyn on the clone's tree with the package's six .cs as overrides:
macOS 0 / iOS 0 before Unity. Desktop Ultra 1920 x 1080; the phone tier at Medium with `-tcPhone on`. Drift's seeds were chosen by
replaying `BuildDrift`'s own draw on Unity's Mono (`tools/drift_orders.cs`; seed 1 of the old bag gives section 3.2's filmed order, R2
POOL, R5 WAITING, R7 LOW, R9 OFFICE, R12 RUN!), so each walk starts with its room as the seed's first family. My look: every still below
and on the sheet, the Tour film through, and contact strips of every film.

| Run | What | Result |
|---|---|---|
| Tour 0-185 s, desktop | the whole first loop and the four new rooms; stills before, in, mid and out of each; film 104-184 s (2,401 frames) | exit 0, console errors 0, exceptions 0 |
| Descent 0-140 s, desktop | one whole loop to WAKE; stills in each new room, Low and WAKE; film 21-59 s (training, computer, files back to back) | exit 0, console errors 0, exceptions 0 |
| Drift seed 1, 0-132 s, desktop | R2 TRAINING, R4 DOCK, R7 COMPUTER, R9 RUN!, R12 FILES | exit 0, console errors 0, exceptions 0 (its bank 49 ms for ten under load 47: the stripe readings and the film encode ran beside it) |
| The walks (Drift seeds 22 / 9 / 1 / 7: the computer room, the files, the training room, the dock as room 2) | Space 2 m into the room (title 17.4 s), the game's body held forward (`-tcWalk`): through the room's far door, the Level 0 room past it, the start door, 2 m into the map | 4 of 4: HANDOFF "Space room R2 <room>, terminal R3 Level0", the start door opening at z 41.67 (25.7 s), out at z 44.02 (26.5 s), no timeout, no stall; exit 0, console errors 0, exceptions 0 each |
| The phone tier (Descent, Medium) | stills in and mid each new room | exit 0, console errors 0, exceptions 0 |
| Door seconds | doors.tsv of every run against the stream's clock (door n opens at title 1.733 + 10.4335 n s on desktop) | the Tour: 17 openings, the worst 0.012 s off the 10.4335 s pitch, doors 0-9 identical to main's Tour (STREAM-LOD's desktop run, 0.000 s); Descent 13 openings, 0.009 s; Drift seed 1 12, 0.009 s; the walks 2 each before Space (0.001 s), then the body pushed R2's far door at 20.75 s and the start door at 25.73 s in all four rooms alike (nothing on the walk line slowed it); the phone tier 8 openings, 0.007 s, its clock 0.72 s behind the desktop's as on main |
| The lamp deals (lamps.tsv) | each room's deal at first sight | the dock: strips 1 flick at most, the PAR and the sodium heads none, the heads with no delay and never dead (Tour R15 `1,1,1,0,0,0,1,1,0 / 0 / 0,0`, Descent R8 the same rule); the computer room and the files on the slot's L03 as the stream deals them (0-3 flicks), the training room's own L03 the same (0-5); the Level 0 room past the pool door still reveals with none |
| The doors' looks (lamps.tsv's door zones) | Tour: R10's far door O-1 (the computer room's preview), R11 O-1 / O-1, R12 B-2, R13 B-2 / B-2, R14 B-2, R15 B-2 / B-2, R16 walnut, R17 walnut / walnut, R18 O-1 (the next loop's Office) | as D-1 / D-2 and the table above; after Space the airlock's far door is a Level 0 door (walnut) every time |
| Flash rule A (main's `Tools/lookdev/flash_check.py`, a quarter of the whole screen, limit 3 in any 1 s) | the staged Tour film (80 s: the four rooms' reveals and crawls), the Descent film (38 s: the training room, the computer room and the files back to back), the four walk films (27 s each: Space, the walk, out; working encodes) | PASS in every film: rule A 0.0, the red rules 0.0, the most of the frame changing together 16-24 %. The 10-degree window reading (a warning since 2026-11-12): the Tour 3.0 (at 135.3 s, the frame's upper right: the files' right bank's satin end panels and their lamp highlights passing the crawling camera; no lamp changes), Descent 2.0, the walks: the computer room 1.5, the files 3.5 (19.1-20.0 s, the upper left: the left bank's open aisle and end panels passing the body at its full walking pace), the training room 3.5 (19.2-20.1 s, the lower left: the rows' light tabletops and dark chairs passing the body at its full pace), the dock 2.5 |
| Stripes (`W/structures_assets/tools/pattern_check.py`, the share of the whole picture; 40 % stationary, 25 % changing) | every 10th frame of each film, one frame a run with a time limit (`stripes_films.py`); a frame past the limit is listed, never guessed | the Tour film (241 frames): mean 1.6 %, max 23.9 % (113.3 s, 4 m into the computer room); the walks (82 frames each): the computer room max 20.1 %, the files 6.7 %, the training room 3.3 %, the dock 3.8 %; the Descent film (115 frames, one not measured: 58.7 s, just inside Run!'s block corridor, over the 90 s limit) mean 2.7 %, max 20.6 % (40.0 s: the computer room); no frame over 25 % |
| The Editor's edit-mode preview (built by `FrontRooms3DGame.OnEnable` whenever the game scene opens in the Editor, so in Red's Editor after every domain reload) | a clone-only check (`harness/FrontRoomsTitleFamiliesPreview`, two short holds 04:08-04:11): the game scene opened in edit mode in batch, then a second preview built on a scratch object as `FrontRoomsExitSignTests.R1Preview` builds it | PREVIEW PASS: 17 rooms, the four new rooms in both (the computer room 458 renderers, the files 379, the training room 475, the dock 477), console errors 0, exceptions 0; the scene's first build of the four 117 ms cold (the Editor loading their assets once), 10.1 ms warm |

Not run: the Tour with the pool stops off (`PoolStopsReady` false, 15 rooms; the switch has been on since 11-04), WebGL (Today), a player
build. Frame time is not measured (rule 25).

**Cost in the stream** (the game camera's counters, medians of 12 frames; the hold of 2026-11-13 keeps every vignette at its top LOD at any
distance; the views include what the door culling draws past the first shut door):

| Room | desktop Ultra: in (+1 m) / mid (+6 m) / out (+10.5 m), draws, SetPass, triangles | phone tier, Descent: in / mid |
|---|---|---|
| Computer room (Tour R11) | 1,316 / 52 / 706 k; 929 / 45 / 506 k; 1,123 / 61 / 609 k | 1,666 / 45 / 554 k; 1,292 / 39 / 461 k |
| File mezzanine (Tour R13) | 1,335 / 52 / 793 k; 905 / 43 / 527 k; 849 / 70 / 549 k | 2,247 / 68 / 915 k; 1,732 / 60 / 720 k |
| Loading dock (Tour R15) | 764 / 52 / 593 k; 519 / 46 / 317 k; 963 / 61 / 472 k | 658 / 69 / 240 k; 483 / 45 / 186 k |
| Training room (Tour R17) | 1,352 / 59 / 650 k; 820 / 50 / 349 k; 1,901 / 59 / 953 k (the next loop's Office drawn behind R18's shut door) | 1,790 / 52 / 489 k; 1,284 / 42 / 369 k |
| For scale: today's Tour on Ultra with the hold (STREAM-LOD) | the Office 1,407 / 53 / 735 k at mid, 2,652 / 79 / 1.37 M at its door; Run! 1,594-2,452 / 0.63-1.04 M; the night post 796 / 486 k; the pool 373-443 / 193-261 k | the Office's door 2,589 / 1.34 M; Run! 2,305 / 920 k |

Descent is the heaviest programme for the four (no Level 0 breaths: two furnished rooms in view through an open door, the files' entrance
2,247 draws on the phone tier); in the Tour each new room is seen with Level 0 rooms only. After Space the frame draws the maze built round
the stream rooms too (4,300-5,500 draws in the walks' frames): the run's frame, not the room's.

**Build at the title's start** (the bank, every family of the programme built once at Initialize; desktop): the Tour 17 ms for nine
vignettes, the four new rooms 5.0 ms of it (computer 0.8, files 0.7, dock 1.9, training 1.6), where today's Tour builds five in 13-21 ms
(STREAM-LOD's runs); Descent 32 ms for eleven (load 20), Drift 16-31 ms for ten (load 7-27). The phone tier (Descent, Medium): 19 ms for
eleven, the four 6.1 ms. The builders' own runs, each room first used alone, measured 3.0-17.3 ms desktop and 8.2-22.6 ms phone for one
room cold: the worst case when a room is the first to load its kits. Maps new to the title (the builders' inventories): the computer room
13.2 MiB (3.3 phone), the files 18.7, the training room 7.5-11.7 (2.9 phone), the dock about 17: about 60 MiB on desktop, loaded with the
bank at the title's start (the audit's "loaded on first use" is the bank's build). Frame time not measured (rule 25).

### The four rooms

Each room is one builder in its own partial file of `FrontRoomsTitleVignettes` (every name in it begins with the room's name, so the four
files cannot collide), a vignette of scene 4's room at the stream's module, never a new design of it: scene 4's kits through
`FrontRoomsKitLibrary`, the zone lamps line's lamps through `FrontRoomsLampKit`, no owner's file touched, no hook missing. Room space as the
pool room's: x across (the side walls' faces at +-5.62), z from the entrance door line (the far door line at 12), y up from the doors'
level. Each was built and looked at on its own first (stages FAM-COMPUTER, FAM-FILES, FAM-TRAINING, FAM-DOCK, 00:2x-03:31, each with a
clone-only harness that lent its room a slot of the Tour or of Drift); the integration above is the first run with all four in their own
families.

#### The computer room (SP3)

`FrontRoomsTitleVignettes.Computer.cs` (`Computer(bank, seed)`): scene 4's SP3 computer room (60_build G3-a1, K3's `ComputerRoomNew`), the
P16 kits in Level 0's own field.

| Part | What it is | Why (scene 4, period practice) |
|---|---|---|
| Access floor | G1's 3 m cells of 600 mm panels over the whole room (`Kit_AccessFloor_Cell_3m`, sixteen, each a seeded quarter turn); the cold aisles' 25 % perforated panels before both cabinet rows (`Kit_AccessFloor_CellPerf_3m`); one cell with a panel out by the console (`Kit_AccessFloor_CellOpen_3m`: the 0.30 m plenum, pedestals, cable bundles, a power whip) and the panel set down beside the hole with the suction-cup lifter on it | scene 4's floor and its open cell; the panels meet the thresholds flush (the slab depressed 0.30 m, as a purpose-built machine room's), so the title camera's eye stays 1.62 m over the floor and the handoff's body lands on it |
| Two cabinet rows | seven 1989 system cabinets a row facing each other across a 6 m operator floor (fronts on x +-3.0, 0.77 m pitch, z 3.40-8.79), a service aisle behind each: PDU, CPU, disk and communications cabinets, the charcoal doors and the 1.83 / 1.52 / 0.95 m units breaking the skyline, a top-loading disk pack drive closing the right row | scene 4's rows A / B, turned to run along the doors' axis so the walk line runs door to door |
| The tape string | on the far wall left of the far door, facing the crawl: two vacuum-column 9-track drives with their file and machine reels (each at its own angle), a third with its reels baked, the cartridge drive; the tape cart before them; the halon pair in the corner | the reel windows meet the title camera face on for its whole crawl |
| The air side | right of the far door: the tape library rack and the downflow unit with its panel; a circular chart recorder on the right wall at 1.5 m | scene 4's north wall |
| The console and the printer | by the entrance: the office desk with two character terminals (dark tubes), their keyboards, a printout stack, the task chair, the wide-carriage console printer on its stand, a second chart recorder; on the right the band printer as an island with its forms carton and a spare carton | scene 4's console and island printer |
| Safety | a power-off station with the halon abort and manual release (`Kit_EPOStation_Halon`) at 1.2 m beside each door | beside each exit |
| Finish, lamps | Level 0's paper walls and lay-in ceiling; the slot's carpet box and raised rails put away; the slot's twelve L03 at Level 0's colour, 5.2 / 10 m, a maintained machine room's odds (2 % dead, 6 % failing), row 4's four tight shadows over the rows and the console; the indicator lenses (`Prop_CompIndicator`) emissive and steady: nothing ticks or blinks | scene 4's room hangs the game's L03 |

Cut or moved to fit the slot: scene 4's +0.30 deck with its step, 1:12 ramp, nosing and edge trim (the floor is flush with the doors); 14
cabinets of scene 4's 15; the rows turned along the axis, the console to the entrance, the tape wall to the far wall. After Space the body
(r 0.30, h 1.75, step 0.30) stands on an invisible deck in the carpet box's place; 30 kit body colliders and three 1.0 m guards (over the open
cell and its panel, over each forms carton) keep it out of the plenum and off the cartons. FAM-COMPUTER's checks: FLOOD PASS (8,577 free
cells, all reached, the walk line clear from z 0.45 to 11.55), WALK PASS (1,711 frames into and along both rows, across the tape end and out,
feet 0.030 m throughout), flash rule A 0.0 for the reveal uncapped (StrikeCapped not needed) and 0.5 for the walk, stripes at most 28.5 % on the
walk film (35.1 % for the two keyboards held at 0.6 m). Cost: LOD0 170.7 k / LOD1 78.7 k / LOD2 14.2 k triangles (62 pieces, 171 renderers,
58 LOD groups, 28 materials, no light of its own); new maps 13.2 MiB desktop / 3.3 MiB phone (`Prop_CompAtlas`, `Prop_AccessFloor`,
`Prop_PerfSteel`, `Prop_CompIndicator`); the open cell's plenum takes `Stair_Slab` (16 MiB, otherwise not loaded at the title). Phone tier:
LOD0 dropped on every kit, the four surfaces on their `_Phone` twins. Sheet `research/title_stream/images/title_family_computer.jpg`.

#### The file mezzanine (SP3)

`FrontRoomsTitleVignettes.Files.cs` (`Files(bank, seed)`, the seed unused: one verified layout): SP3's file mezzanine
(`FrontRoomsStructuresLevel0Beyond.MezzanineNew`, P16 records kits, 60_build G3-a2) as its files floor. SP3's mezzanine is a 5.4 m room with
a gallery at +2.70; 2.9 m cannot hold the gallery, so the room is the records under it at the slot's own ceiling: the gallery, its glass
guards, the B4-S spiral and the B2 flight are cut (a stair into a 2.9 m lid would lead nowhere).

| Part | What it is | Why |
|---|---|---|
| Main aisle | the walk line, door to door: the carriages' laminate end panels at x +-0.85, the hand wheels' knobs 1.44 m apart | the title camera's crawl and the player keep the axis |
| Banks | ten 5-bay mobile carriages a side (`Kit_MobileShelving_5` / `_5_Cartons`, 4.76 x 2.14 x 0.61 m), 0.615 m apart from z 2.10 to 9.15, each from the main aisle to 0.14 m short of its wall, the wheel ends to the aisle; three rails a bank under them | SP3's carriages (US 4,984,737-type), full width as a compact system fills a room |
| Open aisles | one a bank, 0.90 m (left after three carriages, right after nine), each under an L03 row; a file cart in the left one, a lid-off carton and a stack of three in the right | a mobile system opens one aisle at a time; the troffers run across the carriages so whichever aisle opens gets light |
| Entry face | four putty laterals right of the door (the 4-drawer's second drawer out), the incoming cartons left of it (stacks, a sagging four, two movers, a strapped bundle of flats) | SP3's laterals and cartons |
| Far end | open end-tab files either side of the far door (`Kit_OpenShelfFile`, one `_Gappy` each side), the microfiche reader left on at its desk (its page lit, static), the chair pushed back, an empty file cart, a wall clock | SP3's row 1 and its reader desk |
| Finish, lamps | Level 0's paper, carpet and lay-in (null finishes), no base; the slot's twelve L03 at Level 0's colour and output, the night post's odds (4 % dead, 10 % failing), row 4's four tight shadows over the open aisles and the far end | SP3 lights its files floor with Level 0's L03 |

After Space every carriage, lateral, file, desk, chair, cart and carton stack is solid; the hand wheels, the floor cartons and the leaning
flats get boxes taller than the step; the rails (30 mm) are walked over. The entrance pair stays open at 88 degrees when Space comes in the
room's first 4 m; the passage between its leaves' tips and the first carriages is 0.88 m. FAM-FILES's checks: FILESWALK PASS (27 phases,
2,705 frames, no overlap, the eye at 1.650 m throughout, every reach reached and every push stopped), flash rule A 0.0 for the reveal, the
crawl and the walk (StrikeCapped not needed), stripes at most 18.1 % (stills) and 17.0 % (films). Cost: LOD0 139.2 k / LOD1 76.4 k / LOD2 12.5 k
triangles (55 LOD groups, 63 colliders, 19 materials, no light of its own); maps new to the title 18.7 MiB (`Prop_WoodLaminate` 2048 x 3 for
the carriage ends 16.0, `Prop_ProjectionLit` 2.7). Phone tier: every kit at LOD1 from the near plane, the records surfaces' `_Phone` twins.
Seen and left: the hand wheel's rim is 24-sided at LOD0 (faceted at 0.35 m), a re-export of P16's `hand_wheel()` is the kit's. Sheet
`research/title_stream/images/title_family_files.jpg`, film `research/title_stream/video/title_family_files_walk.mp4`.

#### The training room (SP3, flattened)

`FrontRoomsTitleVignettes.Training.cs` (`Training(bank, seed)`): scene 4's SP3 training room (K3 `TrainingNew`, P16 kits, 60_build G3-a2)
flattened to the slot: its four tiers (0 to -0.90 m) with their kerbs and steps, the presenter's tier, the side passage and both arches go
(the floor is the slot's, the stream's doors are the ways in and out); each row's middle table goes (the aisle takes its place); the tall AV
cart and its TV go (Red 2026-11-12 18:19:31: no small TV in a stream room).

| Part | What it is | Why |
|---|---|---|
| Finish | Level 0's paper, carpet and lay-in print, no base, Level 0's reflection zone | SP3 is Level 0's field |
| Rows | two sections of ganged 60 in training tables (`Kit_TrainingTable_Row2`, a `_Dove` pair now and then) either side of a 1.7 m centre aisle on the axis; three rows with their stack chairs pushed in (1.8 m apart) and the session row at z 7.8 (handouts, binders, name tents, cups; its chairs pulled out, each a little turned) | scene 4's rows; the aisle is the camera's line and the walk |
| Front | the 70 in pull-down screen left of the far door, lit by the overhead (the keystoned chart, emissive and steady), the 8 x 4 ft marker board right of it (a diagram, no words), the 1988 overhead on its low cart, the walnut lectern with its lamp on, the instructor's table with modesty panels, the flip chart, a carton of course material | scene 4's presenter's set on a flat front zone |
| Back | a sign-in table by the entrance with the clock over it, a coat stand, six stacked chairs and a notice board on the left wall | a 1990 training room's back wall |
| Lamps | the room's own L03 (`FrontRoomsTrofferKit`, lens 1.8, Level 0's light) on the print's 2 x 4 ft cells: four columns (x +-1.8, +-4.2) by three lit rows (z 3.0, 5.4, 7.8) = the slot's twelve channels; the row over the screen (z 10.2) switched off at the wall (four troffers, no light); dead 3 %, failing 8 %; row 4's four tight shadows | a lit row over a screen washes the projection out; the stream's axis stands on a print cell's centre line, so the columns sit in their cells |

Found and handled: `Kit_TrainingTable_Row2_Tucked` (and `_Charcoal`, `_Teal`) has its four chairs facing away from their table (scene 4's
back rows show it too): not used here (a kit fix for later: with it the room would be LOD0 82.6 k instead of 116.6 k). After Space every floor
piece is solid (the overhead, the bin and the carton on boxes stood to 0.9 m so the step never climbs them); no gap a capsule can enter is
under 0.7 m. FAM-TRAINING's checks: TRAINWALK PASS (17 legs, 49.0 m through both passages, both side aisles, the front zone and out, 4 bumps
stopped short, nothing stuck), flash rule A 0.0 for the reveal with the room's own deal (StrikeCapped not needed) and 1.5 for the walk,
stripes at most 28.4 % (Level 0's paper face-on at 0.6 m). Cost: LOD0 116.6 k / LOD1 50.1 k / LOD2 17.0 k triangles (76 pieces, 246
renderers, 51 colliders, 12 lights, 4 shadowed); maps new to the title 11.7 MiB at most (`Prop_PaperAtlas`, `Prop_LaminateMatte`,
`Prop_ProjectionLit`; the generator's estimate 7.5 MiB desktop / 2.9 MiB phone). Phone tier: every kit at LOD1 from the near plane, the
troffers' phone mesh. Sheet `research/title_stream/images/title_family_training.jpg`.

#### The loading dock (SP5)

`FrontRoomsTitleVignettes.Dock.cs` (`Dock(bank, seed)`, `DockLampDeal`): scene 4's SP5 dock (P19 `structures_dock`, as K4 places it in
`FrontRoomsStructuresRun.BuildDock`; PA.4: "a dock title family of its own").

| Part | What it is | Why (scene 4, period practice) |
|---|---|---|
| Platform | the doors' level over x -5.62..1.70, door to door, Run! B's floor; steel shelving, two stretch-wrapped pallet loads, the pallet jack, the receiving desk by the wall, a hand truck, empty pallets; a third load staged by the leveler | SP5's receiving side |
| Truck well | x 1.70..5.62, z 2..10, 1.20 m down (a 48 in dock), sealed concrete with sawcuts and an area drain, closed at its ends by two block masses up to the soffit | an enclosed well: the truck backs in through the outer wall |
| Dock face | the concrete skin and curb angle, the 6 x 8 ft pit leveler stored on the door's axis, two laminated bumpers, two wheel chocks, the edge guard (yellow stanchions, chains, the self-closing gate), the swing-arm dock light on its post | SP5's dock face, kit for kit |
| Coiling door | `Kit_OverheadCoilingDoor` half up on the outer wall, its bar 1.20 m over the well floor, the hand chain, a bollard at each jamb, a CCTV camera, the front-load dumpster, a platform truck by the stair | SP5's door and guards; never a way out (the gap under the bar is lower than the player) |
| Areaway | outside the door a concrete apron 1.24 m deep closed by block walls (to x 7.34), the two HPS wall packs low on its side walls aimed at the gap: the sodium slot under the door and its spill on the well floor | SP5's yard cut to what fits inside the map's start-area wall (x 7.42 once the run starts) |
| Stair | 8 risers 0.15 / 0.30 down along the near mass, steel nosings, a pipe rail | SP5 has two; one here |
| Lamps | 12 stream channels: 9 Run! B strips (the red tube armed, their soffit halos), the dock light's PAR38 flood, the two sodium heads; `DockLampDeal`: the strips strike with at most one flick, the PAR on its filament (no flick, never sways), the sodium heads burning when the door shows them (no delay, no flick, never dealt dead) | SP5's lamps; row 4: one strip casts tight, the flood and the sodium heads cast theirs |
| Finish | Run! B's upper block on the slot's walls, its lower tone and cove, SP5's dark soffit, the Run_B grade volume | SP5 is Run! B's block |

Fitted: the platform keeps the doors' level and the slot's 2.9 m soffit (SP5: 4.2 m); the well is 3.92 m from the face and 8 m long, a truck's
tail and not a truck; the door's head and hood stand above the soffit; SP5's yard and ramp are cut to the areaway. FAM-DOCK's round 2 found
that at Space the map's start-area walls (x +-7.42) shadowed a yard that stood in the maze's cells; round 3 keeps everything inside x 7.34
(HANDOFF CLEAR, 0.080 m). The rule holds for every family: nothing past x +-7.42 once the run starts. FAM-DOCK's checks: FLOOD PASS, DOCKWALK
PASS (28 legs, 45.0 m: the stock, down the stair, into the curtain (stopped: no way out), the dumpster, the guard and its gate, out the far
door; falls 0, stuck 0), the sodium slot and its spill after the handoff, flash rule A 0.0 for the reveal and the restrike and 1.0 for the
walk; stripes: the eye-level stills 0.0-24.7 %, the curtain held close 49-73 % (open, below). Cost: LOD0 134.0 k / LOD1 46.7 k / LOD2 8.7 k
triangles (62 pieces, 227 renderers, 48 colliders, 35 materials, 12 lights: 4 shadowed on desktop, 2 on the phone tier); maps new to the title
about 17 MiB (SP5's dock set 12.7, `Stair_Fill` 4.0). In the Relay's warning (never played in the title) the heads arc out and restrike over
22 s. Sheet `research/title_stream/images/title_family_dock.jpg`.

### Open, and for Red

- **The dock's curtain held close** (FAM-DOCK, with pattern.md's open decision on a wall held close): the coiling door's slats read
  49-73 % of the picture when the player stands at the curtain and looks at it, over the 40 % stationary stripe limit; from anywhere a
  player stands back, and in every frame of the title camera, the room reads under 25 %. The options are pattern.md's: accept it as Level
  0's wall held close is accepted, or lower the slats' bar contrast in the kit (`Kit_OverheadCoilingDoor`, scene 4's SP5 has the same
  curtain; the structures line's).
- **Where the new rooms stand in the Tour.** As built they follow the pool (the computer room's door opens at 106 s), so the Tour's
  first 94 s are Red's four stops of 11-04 unchanged and the loop is 177.4 s (was 93.9 s). The other way is to bring them forward (for
  example the computer room as the second stop, its door at 33 s), which moves Run!, the night post and the pool later; it is one array.
  Recommended as built.
- Kit follow-ups (none blocks): `Kit_TrainingTable_Row2_Tucked` (+ `_Charcoal`, `_Teal`) with its chairs turned to face their table; P16's
  hand wheel with more sides at LOD0; the computer room's open cell plenum on a cheaper concrete than `Stair_Slab` (16 MiB at the title for a
  0.6 m hole); the two console keyboards read 35 % stripes at 0.6 m (under 40 %).
- 声音设计 (theirs): a machine-room tone, a raised floor's hollow steps, a dock's tone, keyed on the family through `TitleRoomConnected`;
  the stream plays nothing.
- The 10-degree window reading (a warning since Red's rule A of 2026-11-12) is over 3 in two walk films, 3.5 each: the body walking at its
  full pace past the files' banks and past the training room's rows (light against dark furniture sweeping a third of the frame); no lamp
  changes there, and rule A reads 0.0. The title camera's own films read 3.0 at most.
- Not measured: frame time on a phone or an iPad (rule 25: the combined test), the title on a WebGL build (it keeps Today).

### Files

- **Package `W/apply/title_families`** (mkapply v2, not applied; `bash W/apply/title_families.sh`: DRY RUN OK on main; rehearsal on a
  scratch copy `W/structures_assets/kits/title_families/integrate/rehearsal`: MANIFEST OK): new
  `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.Computer.cs` (15200367) + `.meta` (guid 391af053ec664d9db8ae645f91d90e31),
  `.Files.cs` (cb27eee7) + `.meta` (20674cf6ef574fd788806931b35c09f2), `.Training.cs` (8c5f5611) + `.meta`
  (9e403b0947a842c2800e6ef45fd83e4a), `.Dock.cs` (e98a5162) + `.meta` (b32e63e550bb4cd8b3ee4b967ffe1f84);
  `Assets/Scripts/FrontRoomsRoomStream.TitleRooms.cs` e2276dd8 -> 0addbba0, `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs`
  e0a87c60 -> dc47d5b4; the two metas kept. `FrontRoomsRoomStream.cs` (b86baac3, stream_lod 03:00) is not touched. Gate:
  `fr gate --staging W/structures_assets/kits/title_families/integrate/gate` (the six .cs + the four metas): Roslyn macOS 0 errors, iOS 0
  errors, 6 overrides (FR GATE OK); the payload is the gate's files byte for byte. Made on main as it was at 03:43 (TitleRooms e2276dd8,
  TitleVignettes e0a87c60: no landing had moved them since STREAM-POOL and OFFICE-PORT, so nothing to merge); re-checked at 04:1x, main
  unchanged, DRY RUN OK.
- Sheet `research/title_stream/images/title_families.jpg` (+ `_fit.txt`); film `research/title_stream/video/title_families_tour.mp4` (the
  Tour 104-184 s: the four new rooms through the title camera's own frames; 80.0 s, 1920 x 1080, 30 fps, H.264, no audio track, the
  FRONTROOMSSS tone mark, 40.1 MB; flash rule A 0.0, PASS).
- The builders' sheets and film beside them: `research/title_stream/images/title_family_computer.jpg`, `title_family_files.jpg`,
  `title_family_training.jpg`, `title_family_dock.jpg` (each with `_fit.txt`), `research/title_stream/video/title_family_files_walk.mp4`.
- Work: `W/structures_assets/kits/title_families/<room>/` (each builder's overlay, gate, clone-only harness, run script, results, sheet and
  film scripts) and `kits/title_families/integrate/` (overlay, base, gate, rehearsal, `run_integrate.sh`, `tools/drift_orders.cs` (Drift's
  draw replayed on Unity's Mono), the plan, results, stripes, film and sheet scripts, the clone-only preview check `harness/`); renders
  `W/structures_assets/renders/title_families/<room>/` and `renders/title_families/integrate/<job>/` (the working films for the flash readings,
  unmarked: `enc/title_families_{descent,walk_*}_working.mp4`; the Tour film's encode intermediates there, about 280 MB, are Red's to remove).
- For the combined test: the Tour on a device (iPhone and iPad) through its second half, its frame time in the four rooms; Space in each new
  room in the Editor's Play mode; the Editor's edit-mode preview (the four rooms in the profile row).

**Landed.** 2026-11-13 04:20, account E (local_9cd27fc4): `title_families` (the four partial files FrontRoomsTitleVignettes.Computer / Files / Training / Dock.cs, FrontRoomsRoomStream.TitleRooms.cs, FrontRoomsTitleVignettes.cs; MANIFEST OK). Red's words: 2026-11-13 00:06:36 "先加机房（推荐）", 00:06:52 "每间都加". Sheets `research/title_stream/images/title_families.jpg` and `title_family_{computer,files,training,dock}.jpg`, films `research/title_stream/video/title_families_tour.mp4`, `title_family_files_walk.mp4`. Open for Red: the dock's curtain held close, and the four's place in the Tour.

#### The dock's curtain at a quarter less contrast (2026-11-13)

Line 游戏视觉 (game visual), stage DOCK-CURTAIN of the workflow of session local_9cd27fc4 (account E), 2026-11-13 11:20-11:42, relaunched
21:06-21:3x after an API outage stopped its agents. Unity only in `W/proj_unlock` under the slot rule (label DOCKCURTAIN-p25; holds
11:31-11:33 and 11:34-11:37), on AC power, silent, a private product name; main read only, nothing applied, no git, nothing deleted (moved
aside into `W/_partial/`). Journal: the DOCK-CURTAIN lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-13 11:05:27, a plain user turn): "全部按推荐", the answer to two asks; this one: the coiling
door's curtain held close reads as stripes over the 40 % stationary limit (FAM-DOCK, above), so its slats' bar contrast goes a quarter lower,
as Red's own P25 for the Level 0 paper (research/stairwell 6.21: "降四分之一").

**What makes the bars.** Not the maps: `Prop_DoorSlatGalv` (and `_Phone`) draws a spangle, roll streaks along the slat and a little oxide
(`Tools/lookdev/structures_dock/gen_dock_maps.py`, `galv()`), no band at the slat pitch. The bars are the curtain's modelled V joints
(`Tools/Blender/frontrooms_kit/assets/_struct_dock.py`): at LOD0 each 66.7 mm slat rises 4.2 mm over its first 5.5 mm and falls 4.2 mm over
its last 5.5 mm (37 degrees; LOD1 3.5 mm over 6 mm), flat-shaded, so the ramp facing down reads as a black line and the ramp facing up
catches the lamps as a bright lip.

**The change.** `JOINT_K = 0.28` scales both depths (LOD0 1.18 mm, LOD1 0.98 mm); `Kit_OverheadCoilingDoor` and its `_Shut` twin rebuilt:
only the curtain face's LOD0 / LOD1 vertices move, in depth, by at most 3.0 mm; normals follow; triangles unchanged (19,338 / 3,054 / 762;
`_Shut` 19,698 / 3,162 / 798); LOD2 identical; `_Open` identical and not touched; the `.json`, the `.meta`s (importer settings), the material,
its maps, the colour, the wear, the hood, the guides, the bar and the chain as they were. Both places that build the kit take it: the
stream's dock (`FrontRoomsTitleVignettes.Dock.cs`) and scene 4's SP5 (`FrontRoomsStructuresRun`).

**How 0.28 was chosen.** Six depths (1.0, 0.85, 0.70, 0.55, 0.40, 0.25) in the same frames: a clone-only hook swapped the door's meshes per
camera (never landed), 13 views held at the curtain (the stream's 7 at 0.4-1.5 m, square on, looking up, along it, the walk's stop; SP5's
6). The rule fixed before the run read the bars' swing (the light-dark range over 1.3 slat periods, the median over the curtain, the brief's
measure): its mean over the 13 views runs 1.00 / 1.14 / 1.24 / 1.24 / 1.04 / 0.67 and crosses 0.75 at 0.28. The final then rendered the
0.28 build at the real path with main's FBX swapped in beside it, the same frames (desktop Ultra, the phone tier, SP5).

| TODAY -> NEW (tools/pattern_check.py: 40 % of the picture held still, 25 % while the view swings back) | stripes |
|---|---|
| the stream's dock at the curtain, 7 views (0.4-1.5 m) | 51.7-79.4 -> 0.0-60.4 % (over 40: 7 -> 5); 1.0 m 67.1 -> 55.7, 0.4 m 67.5 -> 44.9, 1.5 m 51.7 -> 49.5 |
| scene 4's SP5 at the curtain, 6 views | 50.0-77.6 -> 17.1-60.5 % (over 40: 6 -> 5); 1.0 m 64.5 -> 53.1 |
| the phone tier, the stream's 7 views | 37.5-80.8 -> 0.0-46.3 % (over 40: 6 -> 2); 1.0 m 72.4 -> 37.2 |
| the title camera's eye / mid / far | 1.0 / 0.0 / 0.0 -> 5.0 / 0.0 / 0.0 % (the phone 0 / 0 / 0; mid and far barely show the curtain) |
| across the well; the door's jamb | 14.3 -> 14.3 %; 35.0 -> 21.9 % |
| SP5's stop; SP5 3 m back | 2.0 -> 2.0 %; 50.0 -> 47.3 % (its block walls beside the door count as much as the curtain) |

| bar contrast at the curtain, NEW / TODAY | desktop + SP5 (13 views) | the stream's 7 | SP5's 6 | phone (7) |
|---|---|---|---|---|
| the bars' swing (the brief's measure) | 0.68 | 0.77 (0.40-1.13) | 0.58 (0.49-0.81) | 0.62 |
| 6.21's measure (Michelson of the 10th / 90th percentile of Y over its one-slat mean, as the paper's P25 read 0.76) | 0.45 | 0.45 | 0.44 | 0.50 |
| the slat period's fundamental; RMS | 0.49; 0.55 | 0.48; 0.52 | 0.50; 0.57 | 0.54; 0.57 |
| mean luminance of the curtain | 1.05 | 1.05 | 1.05 | 1.02 |

**What a player sees** (every tile of the sheet looked at full size). Held close the curtain is the same galvanised ribbed slats, spangle
and roll streaks; the black line under each slat goes grey and thin, the lit lip of each joint stays a thin bright line, brightest at the edge
of the lamp's pool. Calmer, still plainly slats. From the well, the jamb and the title camera the ribs read fainter, and from 3 m in SP5 the
curtain is more of one grey sheet with fine lines.

**Not an even quarter, said plainly.** The joint depth is not an even contrast dial: it trades the black line for the lit lip. At 0.55 of
the depth the paper's measure reads 0.72 but the lips shine brighter (swing 1.24) and the stripes read as much as today (-4 to +20 points);
the swing falls under today's only below about 0.4 (1.04 at 0.40, 0.67 at 0.25), and at every depth tried the lips shine where the lamps'
pool fades out. At 0.28 the brief's swing reads 0.68 rendered (the sweep's line said 0.75), about 0.77 at the
stream's curtain and 0.58 at SP5's; the paper's own measure reads about half (0.45). Held close the curtain still reads over 40 % in 10 of
its 13 desktop views (the paper held at 1 m stays over too: 47.9-52.3 % after its P25), and the walk's stop at 0.35 m reads 0.0 % only
because its stripes count exactly five pairs (the rule asks more than five). The title camera's eye went 1.0 -> 5.0 %: the curtain's far
lower right, seen across the dock, now counts its lit lips; every standing-back view stays under 25 % but SP5 at 3 m (its block walls).

**Checks.** The sweep s1 / v1 and the final s2 / s2p / v2 each exit 0, error CS 0, exceptions 0 (the first hold stopped itself at 11:33:
the hook refused every variant on a vertex-count check, which the importer's welding defeats; the check now asks the same mesh names and
submeshes); the FBX `.meta`s not rewritten by Unity; the clone back to main's files at each release. Package `W/apply/dock_curtain_p25`
(mkapply v2): `Kit_OverheadCoilingDoor.fbx` 0207ed7c -> 83a821c3, `Kit_OverheadCoilingDoor_Shut.fbx` 21bad20e -> 4cb95ea5,
`_struct_dock.py` a097fefe -> 34e41c3e (its comment says what the rendering found; the code is the build's), both `.meta`s kept; DRY RUN OK
on main, `fr land` dry run OK (no code: no gate needed); not applied.

**Files.** Sheet `research/title_stream/images/dock_curtain_p25.jpg` (+ `_fit.txt`). Kit `W/structures_assets/kits/dock_curtain/`
(`make_variant.py`, `run_curtain.sh`, `views.py`, `measure.py` (the swing and the choice), `contrast.py` (6.21's measure, the
fundamental, RMS), `summary.py`, `pat_frames.py`, `results/`), renders `W/structures_assets/renders/dock_curtain/{s1,v1,s2,s2p,v2}`.

**Landed.** 2026-11-13 21:30, account E (local_9cd27fc4): `dock_curtain_p25` (Kit_OverheadCoilingDoor.fbx + _Shut.fbx, _struct_dock.py; MANIFEST OK). Red's words: 2026-11-13 11:05:27 "全部按推荐". Sheet `research/title_stream/images/dock_curtain_p25.jpg`.

#### The dock's curtain at a quarter (2026-11-13, Red's second word)

Line 游戏视觉 (game visual), stage DOCK-CURTAIN-Q of the workflow of session local_9cd27fc4 (account E), 2026-11-13 23:22-23:4x. Unity only
in `W/proj_unlock` under the slot rule (label CURTAINQ-fix; one hold, 23:29:49-23:32:02), on AC power, silent, a private product name; main
read only, nothing applied, no git, nothing deleted (moved aside into `W/_partial/`). Journal: the DOCK-CURTAIN-Q lines of
`W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-13 23:21:29, a plain user turn): "改成只降四分之一" (make it come down by only a quarter), the
answer to the line's question whether the curtain stays as landed at 21:30, after being told that 0.28 (above) took about a third (the
bars' swing x0.68) to a half (the paper's 6.21 measure x0.45) off the slats' bar contrast, and that a quarter by the paper's measure would
leave the stripes held close about as they were before 0.28.

**The change.** `JOINT_K = 0.59` in `Tools/Blender/frontrooms_kit/assets/_struct_dock.py` (0.28 landed at 21:30; 1.0 = the 2026-11-10
profile): each slat's V joint 2.48 mm deep at LOD0 (1.18 mm at 0.28, 4.2 mm originally) and 2.06 mm at LOD1 (0.98, 3.5); the comment above
it rewritten to say what the three depths did; no other code. `Kit_OverheadCoilingDoor` and its `_Shut` twin rebuilt (Blender 4.3, `-b`):
only the curtain face's LOD0 / LOD1 vertices move, in depth, by at most 1.30 mm from 0.28's (1.72 mm from the original's); normals follow;
triangles unchanged (19,338 / 3,054 / 762; `_Shut` 19,698 / 3,162 / 798); LOD2 identical; `_Open` identical and not touched; the `.json`,
the `.meta`s, `Prop_DoorSlatGalv` and its maps as they were. The stream's dock and scene 4's SP5 both take it.

**How 0.59 was chosen.** By the paper's own measure, as Red asked: research 6.21's Michelson contrast of the 10th / 90th percentile of
luminance over its one-slat local mean (the Level 0 paper's P25 read 0.76 of its old value), read on the sweep already rendered at
11:34-11:35 (1.0, 0.85, 0.70, 0.55, 0.40, 0.25 of the depth in the same frames; the 13 views held at the curtain, the stream's 7 and SP5's
6). Its mean against 1.0 runs 1.000 / 0.916 / 0.823 / 0.721 / 0.583 / 0.427 and crosses 0.75 at 0.593 (linear between 0.70 and 0.55),
0.59. The same line put 0.28 at 0.46, and 0.28 rendered 0.44-0.45, so the line holds. Then one Unity hold rendered the 0.59 build at the
real path with main's FBX (0.28) and the original (1.0, `0207ed7c`) swapped in beside it by the clone-only hook, the same frames: desktop
Ultra, the phone tier, SP5.

| stripes (tools/pattern_check.py: 40 % of the picture held still, 25 % while the view swings back) | ORIGINAL 1.0 | 0.28 (landed) | QUARTER 0.59 |
|---|---|---|---|
| the stream's dock at the curtain, 7 views (0.4-1.5 m); over 40 % | 51.4-79.5 %; 7 | 0.0-59.8 %; 4 | 52.2-80.1 %; 7 |
| 1.0 m / 0.4 m / 1.5 m | 67.5 / 66.7 / 51.4 | 55.8 / 0.0 / 49.6 | 73.1 / 72.1 / 55.8 |
| scene 4's SP5 at the curtain, 6 views; over 40 % (1.0 m) | 53.7-78.5 %; 6 (64.1) | 17.3-64.0 %; 5 (55.0) | 34.5-74.5 %; 5 (62.8) |
| the phone tier, the stream's 7 views; over 40 % (1.0 m) | 37.5-80.8 %; 6 (72.5) | 0.0-46.2 %; 2 (38.0) | 29.1-67.9 %; 6 (65.1) |
| the title camera's eye / mid / far | 1.0 / 0 / 0 | 5.0 / 0 / 0 (phone 0 / 0 / 0) | 5.1 / 0 / 0 (phone 5.5 / 0 / 0) |
| across the well; the door's jamb | 10.5; 34.7 | 10.3; 21.9 | 10.4; 36.4 |
| SP5's stop; SP5 3 m back | 2.0; 49.8 | 2.0; 47.2 | 2.0; 49.8 (its block walls) |

| bar contrast at the curtain, against ORIGINAL | 0.28 | QUARTER |
|---|---|---|
| 6.21's measure, desktop + SP5 (13 views): the stream's 7; SP5's 6 | 0.44: 0.45; 0.43 | **0.75** (0.55-0.91): 0.78; 0.71 |
| 6.21's measure, the phone (7) | 0.50 | 0.70 |
| the bars' swing (the brief's measure: the light-dark range over 1.3 slats), 13 views: the stream's; SP5's | 0.70: 0.77; 0.62 | 1.16 (0.66-1.69): 1.30; 0.99 |
| the bars' swing, the phone | 0.62 | 0.86 |
| the slat period's fundamental; RMS; mean luminance | 0.49; 0.55; 1.06 | 0.84; 0.94; 1.03 |

The 0.28 column is the landed FBX rendered again in this run: within rounding of the p25 run, but 0.4 m reads 0.0 % here (its stripes count
exactly 5 pairs, the rule asks more than 5) against 44.9 % then (5.5 pairs): that view sits on the rule's edge.

**What a player sees** (every frame looked at, the sheet's 30 tiles at full size). Held close (0.4-1.5 m), QUARTER keeps a black line under
each slat, thinner and lighter than the original's, and the lit lip of each joint, turned further toward the lamps by the shallower ramp,
shines brighter than in either of the others. Together the curtain reads about as striped as the original, plainly more than 0.28. On the
phone tier, whose material has no glinting lip, QUARTER sits between the two: its black lines thinner than the original's, darker than
0.28's. Further back (the well, the title camera, SP5 at 3 m) the ribs read as fine lines, as the original's do; the hood, the guides, the
bar, the chain and the areaway are unchanged.

**Said plainly.** This is a quarter by the paper's measure, as asked (0.75 over the 13 views, 0.70 on the phone). It is not a quarter
fewer stripes: the joint depth trades the black line for the lit lip (as the p25 sweep found), so held close the curtain stays over 40 %
in 12 of its 13 desktop views (the original: 13 of 13; 0.28: 9 of 13). If the stripes held close are what should come down, 0.28 does that
better; if the original's look a quarter calmer by the paper's measure is the aim, this is it. From further off the curtain stays under
25 % (the title camera's eye 5.1 %, across the well 10.4 %) but in SP5 at 3 m (49.8 %, as the original), where the block walls count as
much as the curtain; the jamb view, about a metre from the curtain's edge, reads 36.4 % (the original 34.7, 0.28 21.9).

**Checks.** One hold, 23:29:49-23:32:02: at the take every main file changed since 2026-11-12 00:00 brought into the clone (two: the
landed 0.28 FBX); Roslyn on the clone's tree, macOS and iOS 0 errors; s3 / s3p / v3 each exit 0, error CS 0, exceptions 0; the hook matched
both variants (the same mesh names and submeshes; LOD0 29,686 / 29,658 vertices against the real path's 29,682, the importer's welding);
the FBX `.meta`s not rewritten; at the release the clone back to main's files (its sync also took main's own `OSX_Metal.graphicsstate`,
written by the Editor on main at 23:30:26). The ORIGINAL and 0.28 frames against p25's frames of the same FBX: mean |dY| 0.001-0.014.
`_struct_dock.py`'s final comment rebuilt to identical geometry. Package `W/apply/dock_curtain_q25` (mkapply v2): `Kit_OverheadCoilingDoor.fbx`
83a821c3 -> fdb33b4e, `Kit_OverheadCoilingDoor_Shut.fbx` 4cb95ea5 -> 1d61cf70, `_struct_dock.py` 34e41c3e -> cfc3e6a8, both `.meta`s kept;
DRY RUN OK on main, `fr land` dry run OK (no code: no gate needed); not applied.

**Files.** Sheet `research/title_stream/images/dock_curtain_q25.jpg` (+ `_fit.txt`). Kit `W/structures_assets/kits/dock_curtain/q25/`
(`choose_spread.py` (the depth), `make_quarter.py` (the file), `run_q25.sh` (the hold), `measure_q25.py` (stripes, 6.21's measure, the
swing for the three), `look_q25.py`, `make_sheet_q25.py`, `captions.json`, `results/`, `logs/`, `overlay/`, `staging/`), renders
`W/structures_assets/renders/dock_curtain/q25/{s3,s3p,v3}`.

**Landed.** 2026-11-13 23:4x (local_9cd27fc4): `dock_curtain_q25` (Kit_OverheadCoilingDoor.fbx + _Shut.fbx, _struct_dock.py: JOINT_K 0.59; MANIFEST OK), replacing dock_curtain_p25's 0.28. Red's words: 2026-11-13 23:21:29 "改成只降四分之一". Sheet `research/title_stream/images/dock_curtain_q25.jpg`.


## The Low stock room's back-of-house kits (2026-11-13)

Line 游戏视觉 (game visual), stage LOW-PORT of the workflow wf_349c4cd5-578 (stream_rooms_2; session local_9cd27fc4, account E), 2026-11-13
06:04 to 07:1x. Unity only in `W/proj_unlock` under the slot rule (label STOCKROOM-port; two holds: 06:33-06:42, TODAY and the package's
first build; 06:50-06:56, the final package; WAITROOM-port between them), on AC power, silent (`m_DisableAudio` 1 and the silencer, never
`-audioCapture`), a private product name; main read only, nothing applied, no git, no download, nothing deleted (moved aside into
`W/_partial/`). Journal: the LOW-PORT lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-12 about 18:2x, a plain user turn, the end of the stream-pool turn quoted whole in "The stream's
pool room to image 1's standard"): "...以及泳池的灯具没有真的integrate进来，很多无限流房间的模型和资产还是旧版" (many of the stream's rooms still
have the old models and assets). STREAM-POOL's list of what was still old named this room: "Low stock room (Descent): 4 ft wraps and
steel-and-ply storage; none of P19 / P20's back-of-house kits (SP5)" (the port audit, `research/structures_assets/60_build.md` PA.4). The
lamps stay Red's 2026-10-31 pick for low rooms, "低矮区按推荐" (`research/zone_lamps/30_for_red.md` 2.7: L03 in the low rooms, the 4 ft
wraparound, LO-C, only in back-of-house modules; the map's `FrontRoomsLampKit.ForCell`), and the doors Red's zone doors (B-2, back of house).

**What was old (TODAY, main `FrontRoomsTitleVignettes.cs` dc47d5b4):** the 2.4 m soffit over a near-empty Level 0 hall: two bookcases, a
plywood cabinet, a cherry rolling cabinet, a pallet, two crates, a hand truck and a step stool along the walls (the kits of the map's
Low_Storage_2x3 module), eight wraps in two columns off the lane; none of scene 4's back-of-house kits.

### What the room is now

(`Scripts/Rendering/Title/FrontRoomsTitleVignettes.Low.cs`, new, every name in it beginning with Low; room space as the other family rooms:
x across, the side walls' faces at +-5.62, z from the entrance door line, the far door line at 12, y up from the floor; the body's plan of it
is on the sheet.)

| Part | What and where | Why (a 1990 stock room, the family's rules) |
|---|---|---|
| Kept | the map's Low class: the 2.4 m soffit stepping up to the door heads 1.2 m from each end wall, its two bulkhead faces; Level 0's finish (paper, carpet, the 2 x 2 ft lay-in print, no base) and reflection zone; the B-2 pairs (`DoorZoneOf(Low)`); its place: Descent's room between the dock and the night post, a family of Drift's bag | the game's Low rooms are Level 0 theme; the station's research: the back rooms are Level 0's paper and the stock rooms; Descent goes down through the back of house (Run!, the dock, the stock room) |
| Open stock | three double-faced rows of P9's steel shelving (`Kit_SteelShelving`, 36 x 18 x 84 in, six pan shelves) across the room, three units long, from a 1 m perimeter aisle along the left wall (x -4.62) to the main aisle (x -1.85); spines at z 3.05, 5.85, 8.65, stock aisles 1.87 m; the middle row a beige lot (`_Beige`) | a stock room's double rows with aisles a pallet jack and a platform truck turn in; the row ends face the walk line, so the crawl passes the stacks' ends and glimpses down each aisle |
| Stock on the shelves | about 118 pieces from a fixed seed (`LowDressSeed`): P16's records cartons, one or two a deck, printed end out, a few centimetres behind the deck's edge; fanfold boxes of continuous forms (P16's computer-room boxes); now and then a carton with its lid set down beside it; the decks nearest the aisle fuller; nothing within 10 mm of the soffit (forms stay off the top deck under it); no collider (inside the unit's box) and no shadow of their own (the decks and posts cast; about 400 shadow draws saved) | an office building's stock room of 1990: records cartons and continuous forms |
| Rows' ends | a hand truck of cartons parked at the first row's end, the oak step stool at the second's | where carts and a stool wait between put-aways |
| Receiving (right, by the entrance) | P19's stretch-wrapped load still on its pallet jack (the forks in the pallet's 40 in face, along its stringers, the handle toward the aisle); a tall wrapped load against the right wall; P19's platform truck of cartons; P16's carton stack (five) and a sagging four along the right wall, two plain cartons stacked; a bundle of flats on the floor by the entrance | the stock comes in from the dock (Descent's room before it) on pallets and trucks and waits by the door to be put away; a pallet jack is what a stock room behind a dock has; no dock piece (leveler, bumpers, coiling door, bollards, dock light, sodium heads) is in a stock room |
| The cage (far right corner) | P20's welded-wire partition: its front across the room at z 8.13 from x 2.02 to the right wall (a 2.5 ft panel, the 4 ft door, a 5 ft panel), its side along x 2.02 to the far wall (5 ft, 5 ft, 2.5 ft), seven posts; both runs end on a post against a wall (the kits' own modules between post centres: 0.76, 1.27, 1.52); it runs up through the soffit to the deck (2.83 m under the end band's 2.9 m ceiling); inside: two shelving units of forms against the far wall, a wrapped load, a carton stack and a sagging one, its own wrap | a locked cage for what is worth locking (forms, equipment) is the 1990 stock room's; scene 4's SP5 cage, kit for kit |
| Its door | padlocked at its hasp on the aisle side; a `FrontRoomsLockedDoor` (`AttachKit`: its box 1 mm before the leaf's aisle face, the turn about the kit's hinge anchor, the lock point at the hasp) | Red, 2026-11-12 18:46:29: any door that does not open by default rattles as the keyless basement door; scene 4's padlocked cage gate takes the same call |
| The back | P20's 17 in floor machine stored upright against the far wall left of the far door (clear of the leaves' swing); plain cartons in the far left corner; two empty pallets stacked in the front left corner | the janitor's machine kept in the stock room; the empty pallets back from the dock |
| Lamps | ten LO-C wraps (`FrontRoomsLampKit` Wrap: `Kit_WrapFixture_4ft`, its lens on `ZL_WrapLens_R1`, peak 1.8, Level 0's fluorescent colour), surface-mounted on the soffit over the aisles: one across each stock aisle (the front aisle, aisles 1 and 2, the back aisle), three along the main aisle, two along the receiving side, one across the cage; the back aisle's at the map's Dim level (0.42 of its light and its lens); back-of-house odds (dead 0.04, failing 0.14; TODAY 0.03 / 0.12); row 4: the four wraps over the most stock cast, tight (120 / 90 deg, 7 m), the others light unshadowed at the wrap's 162 / 96 deg, 9 m | a stock room is back of house: Red's LO-C; a stock room lights its aisles; the map's own stock room module (Low_Storage_2x3) keeps one dim lamp; every wrap is a stream channel in the stream's lamp logic (strike, flicker, rise, failing, dead, the lights off behind a shut door, the 1.2 s fade at the start door; the Relay's warning and the blackout are the map's) |

Not used, and why: the dock's own pieces (above); the receiving desk and the time clock (the dock's and Run!'s); the mop sink and rack (the
janitor's closet's); the temporary light string and the tenant-improvement scrap (construction, SP7); signs and labels (the graphic line's
hold).

**After Space** every floor piece is solid: the kits' own boxes (shelving, loads, the jack, both trucks, the stacks, the stool, the floor
machine's base), boxes over the plain cartons and over the floor machine's handle, the cage's body runs either side of its door, the door's
own locked-door box; the soffit's collider over all. The walk line, every aisle, the perimeter aisle and the receiving floor stay open to the
body (capsule r 0.30, h 1.75, step 0.30); the empty pallets (0.29 m) can be stepped onto.

### What was checked

Renders in `W/proj_unlock` with the master title harness (`FrontRoomsTitleCapture`, clone-only, c76948f1) and this stage's clone-only
`FrontRoomsTitleLowLook` (the inventory, the lamp modes, the body's flood, stills at one and four samples); desktop Ultra 1920 x 1080, the phone
tier at Medium with `-tcPhone on`. The room is Drift seed 3's room 2 (Drift's draw replayed on Unity's Mono: room 2 the stock room, room 3 Level 0)
and Descent's room 9. TODAY = main (`FrontRoomsTitleVignettes.cs` dc47d5b4), NEW = the final package (`FrontRoomsTitleVignettes.cs` 423854ad,
`FrontRoomsTitleVignettes.Low.cs` 1ab623b3); the first hold ran its first build (the stills of the first look; the final differs in two things: the
shelf stock casts no shadow, the Low constants stay in the main file). Every tile of the sheet looked at, and the films through.

| Check | TODAY | NEW |
|---|---|---|
| Unity runs | three: poses with the lamp modes and the flood, the phone tier, Descent 0-101.5 s with its film: exit 0, error CS 0, console errors 0, exceptions 0 | eight (the first build's four, the final package's four: poses with MSAA stills, phone, Descent, walk): each exit 0, error CS 0, console errors 0, exceptions 0 |
| The room's place and doors | Drift room 2 and Descent room 9: family Low; its doors B-2 (in Descent the entrance B-2 from the dock, the far door the night post's S-2) | the same (lamps.tsv's door zones) |
| Door seconds (doors.tsv) | Descent 26 events, Drift 8, phone 6 | identical, worst 0.000 s |
| The lamp deal (lamps.tsv) | 8 wraps; Descent: flicks 3,5,2,1,3,4,1,4; failing 1 | 10 wraps, the stream's own deal (the same flicks, delays and rises a channel: 3,5,2,1,3,4,1,4,1,0); failing 1, 7, 9 (back-of-house odds); none dead |
| The lamp modes (stills from one camera) | - | steady (the back aisle's wrap at Dim 0.42), dim (two more at 0.42), dead (a wrap dark, lens and Light), the Relay's first dip (all 0.58), off (before the strike), this loop's deal |
| The walk (Drift seed 3, Space at R2:2.0, `-tcWalk`) | - | HANDOFF "Space room R2 Low, terminal R3 Level0", through the far pair and the Level 0 room, the start door opening at z 41.67 (25.73 s), out at z 44.02 (26.47 s), as the four new rooms' walks; console errors 0 |
| The body's flood (0.1 m cells, capsule r 0.30, h 1.75, step 0.30) | the walk line clear; every free floor cell reached | PASS: the walk line z 0.65-11.35 clear; every free floor cell outside the cage reached; the cage's inside closed (579 free cells, 0 reached); 93 kit tops (the trucks' decks, the stacks) not reached by a 0.30 step, no pocket; the highest floor reached 0.288 m (the empty pallets) |
| Flash rule A (main's `Tools/lookdev/flash_check.py`, a quarter of the whole screen, limit 3 in any 1 s), Descent 83-101 s (door 8 opens on the room at 85.2 s) | 0.0 (window 1.5, per block 2.5), red 0.0, the most of the frame changing together 13.5 % | 0.0 (window 1.5, per block 2.5), red 0.0, 13.5 %; the walk film 17-45 s 0.0 (window 1.5, per block 3.0); the staged TODAY \| NEW film 0.0 (window 1.5, per block 3.0): PASS |
| Stripes (`W/structures_assets/tools/pattern_check.py`, the whole-screen share; 40 % stationary, 25 % changing), every 10th frame | Descent mean 0.0 %, max 1.9 %; the eye-level stills 0.0 % | Descent mean 0.5 %, max 6.5 % (92.0 s, marked: the second row's stacked decks and the step stool's treads 2 m to the left, 7 pairs); the walk mean 0.1 %, max 4.5 %; the stills 0.0-0.2 % (the hasp at 0.38 m 4.5 %); no frame over 25 % |
| MSAA (the cage from the doorway, 8.5 m; the captures draw one sample, the game MSAA 4x by default) | - | one sample: the woven wire a flat grey screen; 4x: a dense fine mesh, the inside faint; from 6 m on both read as wire with the stock behind it |

### Cost

| | TODAY | NEW |
|---|---|---|
| The room's triangles (the bank's vignette) | LOD0 9,026 + 18,178 in no LOD group (the wraps' meshes, the shell) | LOD0 281,166, LOD1 65,752, LOD2 13,962 + 22,196 in no LOD group; the stream holds LOD0 at any distance (STREAM-LOD); the phone draws the kits' LOD1 (about 67 k) |
| Its parts | 20 renderers, 10 colliders, 8 LOD groups, 8 lights (2 shadowed) | 184 renderers (313 sub-mesh draws), 47 colliders, 171 LOD groups, 10 lights (4 shadowed), 1 locked door; 20 shelving units (10,096 tris each at LOD0: most of the room), about 118 pieces of stock |
| Descent, the title camera, desktop Ultra: R9:1.0 / R9:6.0 / R8:8.0 (the dock, the room behind its opening door) | 579 draws, 75 SetPass, 0.34 M tris, 32 casters / 504, 52, 0.30 M, 13 / 798, 55, 0.49 M, 75 | 1,175, 92, 1.24 M, 172 / 763, 65, 0.67 M, 60 / 1,313, 58, 1.04 M, 76 |
| Phone tier, R2:1.0 (Drift) | 441 draws, 58 SetPass, 0.20 M tris, 18 casters | 955, 63, 0.38 M, 118 |
| For scale (the same hold) | the Office door 2,652 draws / 1.37 M tris on the desktop; the file mezzanine's entrance 2,247 draws on the phone tier | |
| Maps | the cherry rolling cabinet's Prop_WoodCherry (three 2048 BC7) and Prop_StencilBlack, used by no other title room: about 33 MiB on the desktop | new to the title: only the woven wire (WireMesh_A / _N, 512 BC7) 1.3 MiB; every other map already the title's (the wraps', the dock's, the files' and the Run room's); net about -32 MiB |
| Build at the title's start (the bank, one room) | 0.4 ms desktop, 0.3 ms phone tier | 2.6-2.8 ms desktop, 3.8 ms phone tier |

The shelf stock casts no shadow of its own (its unit's decks and posts do): in the first build a hundred cartons drawn into each of row 4's
four shadow maps gave R9:1.0 1,396 draws and 393 casters, now 1,175 and 172 (the phone 1,164 -> 955). Frame time not measured (rule 25): a
device's frame in this room is a combined-test row, beside the stream's others.

### Seen and left

- **The cage's woven wire at a distance.** P20's `Prop_WireMesh` is alpha to coverage over coverage-preserving mips: from 6 m on it reads as
  wire with the stock behind it, but from the doorway (8.5 m) as a dense mesh screen at the game's MSAA 4x and as a flat grey one at one sample
  (the captures, and the game wherever MSAA is off: the LOW preset, STP upscaling on a phone). The sheet's two cage tiles. A follow-up for the
  kit's material (scene 4's SP5 shows the same at that distance), not for this room.
- The cage runs up through the soffit to the deck with no trim where it meets the soffit (a cage to the structure, the dropped ceiling built
  round it); under the end band's 2.9 m ceiling its frames show to 2.83 m.
- The hand truck's and the platform truck's white cartons (the kits' `RunB_Carton`) read bright beside the kraft records cartons.
- A pallet jack on Level 0's carpet: the game's Low rooms are Level 0 theme, and the stock room is Level 0's; kept.
- The 10-degree window reading of the stripes check (a warning beside the whole-screen share) reaches 57 % for a second at 92 s: the second
  row's stacked decks and the step stool's treads pass 2 m to the left of the crawling camera (marked frame, 7 pairs, dY 0.16); the
  whole-screen share is 6.5 % there.

### Files

- **Package `W/apply/stream_low`** (mkapply v2, not applied; `bash W/apply/stream_low.sh`: DRY RUN OK on main; a rehearsal on a scratch copy
  `W/structures_assets/kits/low_port/rehearsal`: MANIFEST OK, then ALREADY APPLIED; `fr land` dry run on `kits/low_port/gate`: OK):
  `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.Low.cs` (new, 1ab623b3) + `.meta` (new, guid 4ced7bfd9709442a9cf46f1ab605d922),
  `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs` dc47d5b4 -> 423854ad (the Low builder moved out; its header, `LowSoffit` and
  `LowStep` stay; the class summary's Low row); its .meta kept. `fr gate --staging W/structures_assets/kits/low_port/gate`: Roslyn macOS 0 errors,
  iOS 0 errors, 2 overrides. `FrontRoomsRoomStream.TitleRooms.cs` is not touched (`DoorZoneOf(Low)` is B-2, Low's place in Descent and the Drift
  bag unchanged, no new lamp deal: the stream's own with the room's odds).
- **Merge with WAITING-PORT** (the night post, the same workflow; both edit `FrontRoomsTitleVignettes.cs`, each moving its builder into a partial
  file of its own): macOS `diff3 -m` 0 conflicts and a difflib 3-way merge 0 conflicts (the same 840 lines, `kits/low_port/merge_with_waiting/`);
  `fr gate` on the merged file with both partial files (`kits/low_port/gate_with_waiting`: theirs as packaged in `W/apply/stream_waiting`, FrontRoomsTitleVignettes.cs e8448dc4 and Waiting.cs 762a94e3): macOS 0, iOS 0, 3 overrides. A first payload that cut
  the Low section from its header on gave macOS's FreeBSD diff3 one false conflict (its pairing of the two deleted builders' look-alike lines;
  difflib 0); the payload keeps the header and the constants. The second to land rebases with `W/tools/rebase_apply.sh`.
- Sheet `research/title_stream/images/stream_low.jpg` (+ `_fit.txt`: ALL LABELS FIT, 41 tiles); film `research/title_stream/video/stream_low_descent.mp4`
  (Descent 83-101 s, TODAY | NEW, each half the middle of its frame at 1:1; 1920 x 1080, 30 fps, 18.0 s, H.264, no audio track, the FRONTROOMSSS
  tone mark, 13.7 MB; flash rule A 0.0, PASS).
- Work: `W/structures_assets/kits/low_port/` (overlay, base, gate, gate_with_waiting, merge_with_waiting, rehearsal, the clone-only harness
  `harness/` FrontRoomsTitleLowLook, poses, `run_low_port.sh`, `make_low_films.py`, `make_low_captions.py`, `make_low_sheet.py`, `stripes_low.py`,
  `tools/merge3.py`, results), renders `W/structures_assets/renders/low_port/<job>/` (today_*, new_* the first build, new2_* the final).
- For the combined test: Descent and Drift on a device (iPhone and iPad) through this room, its frame time; Space in the stock room in the
  Editor's Play mode and a try of the cage's door (LOCKED, the rattle, never opens).

**Landed.** 2026-11-13 07:07, account E (local_9cd27fc4): `stream_low` (FrontRoomsTitleVignettes.cs, the new FrontRoomsTitleVignettes.Low.cs; MANIFEST OK). Sheet `research/title_stream/images/stream_low.jpg`, film `research/title_stream/video/stream_low_descent.mp4`.

## The waiting room's own ceiling and lamps (2026-11-13)

Line 游戏视觉 (game visual), stage WAITING-PORT of the workflow wf_349c4cd5-578 (session local_9cd27fc4, account E), 2026-11-13 06:04 to
07:1x. Unity only in `W/proj_unlock` under the slot rule (label WAITROOM-port: two holds, 06:42-06:50 for TODAY and the first NEW, 06:56-07:01
for NEW after the first look; STOCKROOM-port between them), on AC power, silent (`m_DisableAudio` 1 and the silencer, never `-audioCapture`),
a private product name; main read only, nothing applied (package `stream_waiting`, below), no git, no download, nothing deleted (moved aside
into `W/_partial/`). Journal: the WAITING-PORT lines of `W/structures_assets/journal.txt`.

**Red's words** (this line's chat, 2026-11-12 about 18:2x, a plain user turn, the end of the stream-pool turn): "...以及泳池的灯具没有真的integrate进来，很多无限流房间的模型和资产还是旧版".
The stream-pool section's list of what was still older ("Still older elsewhere in the stream") named this room: Tour room 7 (the Tour's third
stop, Descent's NIGHT POST, a Drift family) was the slot's Level 0 lay-in and its twelve L03 at Level 0's full output over a B-floor post, with
no lamp of the night post's own, and plain slab trims (its rail and cove on the long sides only).

### What the room is now

(`Scripts/Rendering/Title/FrontRoomsTitleVignettes.Waiting.cs`, new; room space as the other families': x across, the side faces at +-5.62;
z from the entrance door line, the far door line at 12; y up from the floor. The plan is drawn to scale on the sheet from the code's own
numbers.) Every part is the station's language as the station line built it and Red approved it (`research/station`: station-look-v1, BS4,
BS5); every kit is a landed kit used as it is, none re-modelled.

| Part | What and where | Why (the station's language) |
|---|---|---|
| Ceiling | Level 0's 2 x 4 mineral tile stays (the slot's `L0_Ceiling` print); over both door lines the station's gypsum band (`Station_CeilingBand`, #D9D6CC, 0.06 m deep), centred on the wall line along the opening's 3 m cell edge, the room's own side of it (0.13 m past the 0.04 m door wall) | the station's spec (`research/station/61_for_red_first_room.md` section 5, the section whose walls 2 Red approved on 2026-10-22 15:44, "这个版本可以"): "the same 2 x 4 mineral tile and fixtures as Level 0, the same building, plus a 0.30 m gypsum band over each opening"; the game's station keeps Level 0's ceiling for the same reason (`FrontRoomsMapWorld.StationCeilingSurface`: "the same tiles as Level 0"). The band stays inside the slot because the room beyond the door wall is another slot, drawn apart by the door culling |
| Lamps | the room's own L03 (`FrontRoomsTrofferKit`, lens 1.8, the stream's L03 light: 5.2, range 10, 162 x 96 deg, warm white) on the map's 3 m cell rhythm across the room (x 0 and +-3.0: the axis on a cell's centre line, as the station's door cell) and the stream's four print rows (z 1.8, 4.2, 7.8, 10.2; every troffer in its 2 x 4 ft print cell), in the station's set modes (`WaitingLampPlan` "SDS DDD DDD DOD", rows from the entrance): Steady beside the way in (x +-3.0, z 1.8), Dim everywhere else (`FrontRoomsMapWorld`'s Dim: 0.42 of the lamp's light, and its lens at lerp(0.02, 1.8, 0.42) = 0.77), and the axis cell before the far door switched off at the wall (the troffer there, no light, the lens at the stream's unlit level) | the station's lamp plan (61 section 4.4: "D 两边的两格常亮 ... 电视那一格和轴线那一格关；其他暗档"; the B-floor modules the same, Steady along the way in, one Off cell), the zone lamps' station family (`research/zone_lamps/30_for_red.md` section 2.8: the station keeps L03). The cells beside the way in are the station's warm lamp just inside its opening (G1, `20_layout.md`); the off axis cell before the far door is the station's off axis cell under E1, so the lit next room reads through the far door as the lit EXIT reads through E1 |
| Lamp logic | no lamp dealt dead or failing (odds 0 / 0: the station's lamps are set, never Auto; its G3, "nothing else flickers in view"); the reveal strikes each lamp with at most one flick (`TitleRooms.StrikeCapped`, unchanged); the stream's own lamp logic drives every channel (strike, rise, steady, lights off behind a shut door, the 1.2 s fade at the start door) | 11 lights instead of 12, 4 shadowed as before (row 4: the lamps over the rows and the post). TODAY's deal at Drift seed 6 had three failing tubes in this room |
| Finish | walls 2 Post Room (`Station_Wall`, `Station_Floor` on the slot's shell, as before) with `FrontRoomsStationTrim`'s own profiles round all four sides, from its public constants: the 6 in crash rail (0.78-0.93 m, 28 mm proud, 10 mm bevels), the 4 in black base (6 mm proud, its top eased), the 0.305 m dark VCT border course 4 mm up; the long sides run corner to corner, the end sides from the long runs' fronts to the zone door's casing (S-2's dark-bronze frame and its stainless guards are the door's own) | Red, 2026-10-22 15:44 on station walls 2: "这个版本可以". TODAY had plain slabs: a 25 mm rail and an 8 mm cove on the long sides only, a 0.30 m border round the room |
| The post | the counter (`Kit_StationCounter_Run120` + `_Run075` + the two ends: the grey laminate fascia, the oak visitor ledge at 1.07 m) across the far right of the room, x 2.10-4.05, its visitor side to the way in, its 1.44 m staff strip behind it open at both ends; on the ledge the register and the tent card; on the work surface the post orders binder, the daily activity report, the blotter with the cold cup on it, the glass ashtray, the corded key phone and the empty radio charger, every item at its offset from the counter on Floor 1's desk; the guard's chair pushed back and turned toward the strip's east end, its back with his jacket to the counter | Floor 1's front desk (plan FD-b: "the counter facing D", the one station whose counter meets its way in, as the stream's room is met from its entrance door); the chair's back to the visitors is the station's ("the watcher faces the wrong way") |
| The post side | behind the counter on the far side: the key board (`Kit_KeySwitchPlate`, the STAIR KEY plate, its hook empty) wired by its conduit from below (`Kit_ConduitRun_StationKey`) to the beige annunciator 1.0 m along (`Kit_FireAnnunciator`: zones dark, the green POWER jewel lit, its own emissive: it never dims with the lamps and stays lit in a blackout), an outlet by the charger; on the strip's side (the right face): the putty key cabinet, the sign-out sheet on its nail, the empty watchclock hook; the notice board on the staff side (z 8.6) | the B-floor post's take cluster as BS4 built it (key plate, conduit, annunciator; cabinet, sign-out sheet, the watchclock hook beside it); the key gone from its hook is the station after the take, as the stream has no keys |
| The waiting side | kept: two T-B slate tandem rows a side facing across the lane (the beam table on the right), the magazine rack, the coat stand by the way in, the bin, the water cooler; moved: the smoking stand to the left side under its NO SMOKING plate (`Kit_SignNoSmoking`), the wall clock to the far side left of the far door, facing the way in (the station's clock: on the wall a visitor faces, never over an opening) | BS4's waiting kits (T-B is the pick still open with Red, as in the room today); "an ashtray under a NO SMOKING sign" is the station's period irony (`research/station/01_research.md`) |
| Kept | the room's place in every programme (the Tour's room 7, Descent, Drift), its family and its door zone (S-2 NightPost on both faces), the door pairs and their sweeps (nothing within 1.35 m of the axis less than 1.3 m from either door line), the walk line on the axis, Level 0's reflection zone (the game keeps it for the station: "its Dim and Off lamps are the room's design, not dead lamps"), no TV (Red 2026-11-12 18:19:31) | `FrontRoomsRoomStream.TitleRooms.cs` and `FrontRoomsRoomStream.cs` are not touched |

After the handoff every floor piece is solid (its kit's colliders; the bin, which has none, a box of its footprint stood to 0.9 m so the
body's 0.3 m step never climbs it); the wall pieces are flush and carry none.

### What was checked

Renders in `W/proj_unlock`: TODAY = main (FrontRoomsTitleVignettes.cs dc47d5b4), NEW = the package; Drift seed 6 (its room 2 is the night
post: the poses, the phone tier, the walk) and the Tour (the film through room 7); desktop Ultra 1920 x 1080, the phone tier at Medium with
`-tcPhone on`; the clone-only hook `FrontRoomsTitleWaitingLook` (the lamp modes through the stream's own lamp path, the room's inventory,
the walkability flood). Every still on the sheet was looked at, and the films. The first NEW round showed the guard's chair turned with its
seat to the strip (the jacket away from the room), the key-board hero framed between the plate and the annunciator, and the lamp-mode
views looking down the room where the Steady pair is out of frame; round 2 turned the chair (its back and the jacket to the counter) and
re-aimed the heroes and the lamp-mode views (TODAY re-shot with the same poses).

| Check | TODAY | NEW |
|---|---|---|
| Every Unity run (7 in round 1, 5 in round 2) | exit 0, console errors 0, exceptions 0 | the same |
| Door seconds (doors.tsv: the Tour 58-80 s, 20 events; Drift 6, 8 events) | - | identical to TODAY (door 6 opening at 64.333 s, door 7 at 74.767 s) |
| Flash rule A (main's `Tools/lookdev/flash_check.py` 449c6631, a quarter of the whole screen, limit 3 in any 1 s): the Tour 58-80 s at 30 fps (the night post's reveal at 64.3 s, its room, its far door at 74.8 s) | 0.0 (window 1.5), red 0.0 | 0.0 (window 1.0), red 0.0; the staged TODAY \| NEW film 0.0 (window 0.0): PASS |
| Stripes (`W/structures_assets/tools/pattern_check.py`, whole-picture share, every 10th frame of the film) | mean 0.0 %, max 0.8 % (78.0 s) | mean 0.0 %, max 0.8 % (78.0 s); nothing over 25 % |
| The walk (Drift seed 6: Space 3 m into the night post, the game's body held forward) | - | HANDOFF "Space room R2 Waiting, terminal R3 Level0"; through the far door and the Level 0 room past it, the start door opening at z 41.67 (title 26.3 s), out 2 m into the map at 27.0 s; no stall |
| Walkability flood (capsule r 0.30, h 1.75, step 0.30, every 0.1 m) | 10,545 free cells, all reached | 10,485 free cells, all reached: the lane, the far door, the aisles behind both rows, the cooler side, the post's strip and both its mouths: PASS |
| The lamp deal at first sight | 12 L03 at 5.2, three failing (Drift seed 6) | 2 at 5.2 (Steady), 9 at 2.18 (Dim), 1 off; none dead or failing; flicks at most 1 |
| The lamp modes (stills on the sheet, the same camera each) | normal, dim (every lamp 0.42), a dead tube (x 0, z 4.2), the warning's first dip (0.58), blackout | the same modes; dim takes the Steady pair to 0.42; in the blackout the annunciator's jewel stays lit, the room's only light |

**Cost** (the title camera's own frames; counts are exact; frame time not measured, rule 25):

| | TODAY | NEW |
|---|---|---|
| Desktop Ultra, Drift 6 room 2, 3.3 m / 4.7 m in: draws, SetPass, triangles | 745 / 913, 49 / 52, 463 k / 488 k | 768 / 930, 51 / 54, 536 k / 541 k |
| The Tour's room 7 at 3.3 / 6.0 / 10.4 m: draws, triangles | 753 / 680 / 646, 477 / 384 / 383 k | 775 / 721 / 632, 551 / 439 / 386 k |
| Phone tier (Medium), 3.3 / 4.7 m in: draws, triangles | 688 / 856, 451 / 475 k | 711 / 873, 524 / 528 k |
| The room (the hook's inventory) | LOD0 69.2 k + the slot's twelve L03 8.1 k (phone 0.8 k); LOD1 21.1 k, LOD2 5.0 k; 67 renderers, 21 LOD groups, 12 colliders | LOD0 97.1 k with its own twelve L03; LOD1 38.8 k, LOD2 12.8 k; 149 renderers, 56 LOD groups, 13 colliders |
| Lights | 12 (4 shadowed) | 11 (4 shadowed) |
| Maps the room uses | 54 | 65: the 11 new are the key plate's art 5.3 MiB, the annunciator's labels 5.3, hardboard 8.0, putty steel 8.0, the NO SMOKING plate 2.0 = 28.7 MiB, desktop and phone alike (the station kits' own maps; they have no `_Phone` twins) |
| The bank's build at the title's start (this room) | 0.5-0.6 ms | 1.0-1.3 ms |

The stream holds the room at LOD0 on desktop and phones (stream_lod), so the phone draws its kits at LOD0 as the desktop does.

### Seen and left

- The room is darker than TODAY: the station's after-hours level (2 Steady + 9 Dim + 1 off is half of twelve L03 at full), between two
  fully lit Level 0 rooms. The Dim lenses still read as lit lenses (0.77 against 1.8, as the game's station shows them); the difference
  is in the room's light, not in the lenses.
- The tile is Level 0's, as the station's own spec has it; what the room owns overhead is its lamp plan, its switched-off cell and the
  gypsum bands (a thin lip at the ceiling over each door).
- The guard's chair and jacket stand behind the 1.07 m ledge: from the lane they show over the counter only in the last metres before
  the far door (as Floor 1's chair does from D); the register hero and the walk see them.
- The STAIR KEY plate's hook is empty: the night post after the take, with no key in the stream.
- The 28.7 MiB of new maps are the station kits' own (2048 x 1024 art for small plates); a smaller phone set would be a kit change for
  the station line, not this room's.
- Not run: WebGL (Today), a player build, a device. Frame time not measured (rule 25).

### Files

- Package `W/apply/stream_waiting` (mkapply v2, not applied; `bash W/apply/stream_waiting.sh`: DRY RUN OK on main; rehearsal on a scratch
  copy `W/structures_assets/kits/waiting_port/rehearsal`: MANIFEST OK, then ALREADY APPLIED; `fr land` dry run OK on
  `kits/waiting_port/gate`): new `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.Waiting.cs` (762a94e3) + `.meta` (guid
  3cc5e66f14bd402295c1f1468f5dff82); `Assets/Scripts/Rendering/Title/FrontRoomsTitleVignettes.cs` dc47d5b4 -> e8448dc4 (the class doc's
  Waiting row and the old builder, now a two-line pointer; the unused `WallTv` stays as it was); its .meta kept. `fr gate --staging
  W/structures_assets/kits/waiting_port/gate`: Roslyn macOS 0 errors, iOS 0 errors, 2 overrides.
- Merges: LOW-PORT (the Low stock room) edits the same `FrontRoomsTitleVignettes.cs` (its overlay 423854ad): diff3 of the two on the
  base dc47d5b4, 0 conflicts; the three files together (the merged TitleVignettes, Waiting.cs, Low.cs 1ab623b3) pass Roslyn macOS 0 /
  iOS 0 (`kits/waiting_port/gate_with_low`). The second to land rebases with `W/tools/rebase_apply.sh`.
- No owner's file changed: the station's kits through `FrontRoomsKitLibrary`, its trim's profiles from `FrontRoomsStationTrim`'s public
  constants, the troffer through `FrontRoomsTrofferKit`, the shell's finish through `FrontRoomsSurfaces`.
- Sheet `research/title_stream/images/stream_waiting.jpg` (+ `_fit.txt`, ALL LABELS FIT, 41 tiles); film
  `research/title_stream/video/stream_waiting_tour.mp4` (TODAY | NEW at the same title seconds, the Tour 58-80 s; 1920 x 1080, 30 fps,
  22 s, H.264, no audio track, the FRONTROOMSSS tone mark, 10.4 MB; flash rule A on the file 0.0, PASS).
- Work: `W/structures_assets/kits/waiting_port/` (overlay, base, gate, gate_with_low, rehearsal, the clone-only hook `harness/`
  FrontRoomsTitleWaitingLook, poses, the run scripts `run_waiting_port.sh` and `run_waiting_port_r2.sh`, the plan / sheet / film / stripe
  scripts, results), renders `W/structures_assets/renders/waiting_port/<job>/`.
- For the combined test: the Tour on a device (iPhone and iPad) through room 7, its frame time against today's; Space in the night post in
  the Editor's Play mode (the strip and both mouths walkable, the counter solid); the Editor's edit-mode preview (the night post row).

**Landed.** 2026-11-13 07:12, account E (local_9cd27fc4): `stream_waiting` rebased on stream_low (FrontRoomsTitleVignettes.cs 423854ad -> 3f702d94 by a clean 3-way merge, the new FrontRoomsTitleVignettes.Waiting.cs; fr gate mac + iOS 0; fr land). Sheet `research/title_stream/images/stream_waiting.jpg`.
