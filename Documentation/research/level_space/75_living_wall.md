# Level space · 75 · The living wall: #3's blocks that read alive, and the walls near the runner

- Line: 夸张结构调研与设计 / level_space
- Date: 2026-11-12 (research by accounts B and E; prototype and renders by E)
- Red's ask (verbatim, 2026-11-12 18:54-18:55 PST, this line's chat, plain turns, transcript 13854946 at 02:54:54Z and 02:55:10Z): "同时当前镜头畸变目前是没有的以及，目前砖块裂解和从新合并的效果做的比较机械，我希望能够强调这个空间像是活的一样。比如说这种砖块的reform能够不只是门附近，也会影响前面距离玩家比较近的一些距离的砖块的区域。" / "我需要你做一个对应的research，思考这部分应该怎么优化"
- Context: Run! #3 THE LIGHT LEAVES, REC 离港 (`72` §8-§9; `light_leaves_deepen.md`): at the trip the lamps ahead die like embers, about 90 blocks of the end wall lift out round the door, drift with it as a lit cloud while it glides 9 -> 14 cells, and re-stack at the brake. Red watched it (and the camera preview of page 74's L1 / L2, sent 18:5x) and found the break-up and re-forming mechanical, asked for a space that reads alive, with the re-forming reaching the walls nearer the player, and noted that the camera distortion is absent (74's L3 was never built).
- What was done: two research agents at the highest effort (unit surfaces that read alive and how each was built: `W/level_space/drafts/living_wall/references.md`, 26 works, by B; motion numbers, Unity technique for 500-3000 blocks on three platforms, comfort and photosafety: `motion_tech.md`, 45 KB, by E after B's run was cut by the plan limit), this synthesis, a prototype of every option in scene 4 (SP7, #3's N rows 21-25), renders. Web reading only: nothing downloaded, nothing played aloud. The camera half is on page 74 §10, in place.
- Status: options built in scene 4 and rendered; v6 (2026-11-12 ~22:00) after Red's two notes on the first landing (the side walls read as a texture change; the lens could not be seen); WAIT-RED on §6 (§10 is the Chinese page). Sections: 1 the short answer, 2 why today's version reads as a machine, 3 what makes unit walls read alive, 4 the motion numbers, 5 comfort and photosafety, 6 the options for #3, 7 how it would ship, 8 as built in scene 4, 9 limits, 10 给 Red.

**Sources and marks.** The two drafts keep every source with its mark (READ = page read; EXCERPT = search excerpt or summary only; KNOWN = from memory, not re-checked). This page cites them by the drafts' ids (A1-A11 kinetic art, B12-B16 film, C17-C22 games and real-time, D23-D25 science and technique, E horror; motion_tech §1.1-§3.5); `SOURCES.md` has the rows (LW1-LW40). Numbers marked "est." are the agents' or this page's estimates.

---

## 1. The short answer

**Why it reads mechanical.** Every one of the ~90 blocks runs the same smoothstep, they leave and return in a raster by course (0.15 s, then 0.40 s per row), their depth and turn are dice thrown per block (neighbours uncorrelated), each bobs on its own 1.2-1.8 Hz sine (a heart-rate vibration), the re-stack is a conveyor with no arrival, the blocks are untextured cubes that cast no shadow, and only the end wall moves. Each of those is a named "machine" cue in the research (motion_tech §1.9); the decisive one is the regularity, more than the speed.

**What makes a unit wall read alive** (references §3, from 26 works): fronts that start at an event and travel with a ragged edge (bees, stadium waves, Hylozoic Ground, the Diagon Alley wall), one smooth field shared by neighbours instead of per-unit dice (Ned Kahn's wind facades, Margolin's waves; Big Hero 6 kept per-unit detail to the edges because per-unit cycles everywhere looked noisy), coupling (a block moves because its neighbours did; it seats only on seated blocks), a slow breath under the detail, weight (springs that overshoot and settle), beats with rests, attention toward the viewer, a shiver before the move, light and motion from one driver, irregular but not random.

**What we built (scene 4, SP7, #3's N, rows 21-25):**
- **21 活的尽头 ALIVE END**: the same ~90 end-wall blocks as real chamfered blocks that cast shadows, moved by fields and springs: a shiver at the first clack, the lift spreading from the door frame outward with a ragged edge and a wind-up, the cloud drifting on one shared current, carrying the door's acceleration as inertia (it trails, then surges past at the brake), and growing back from the floor, each block only once the blocks under it are 60 % home.
- **22 活的走廊 ALIVE CORRIDOR (REC)**: 21, and both side walls really split and re-form, as the head wall does but close to the wall: with the leave front from the runner's feet (12 m/s, ragged, jumping) every block comes 2-22 cm out of its bed, turns and slides toward the door, leaving a dark hole and showing its raw concrete sides; the walls hover while the door travels; blocks behind the moving door are drawn after it; after the landing the walls re-form from the door back toward the runner (8 m/s), each block only once the blocks under it are 60 % home. At rest they are the wall, to the pixel.
- **23 它看见你 IT SEES YOU**: 22, and the wall answers the runner: 3-5 m ahead of them (the only distance where a sprinter can read wall motion) blocks shy up to 10 cm into the cavity and turn their faces toward them; standing still, the wall nearest breathes 2 cm at half the alarm's tempo.
- **24 活的走廊 + 呼吸镜头**: 22 with the BREATH lens (74 §10): one inhale with the leave front (lens -0.50, the view 10 deg wider), held through the glide, exhaled as the wall re-forms.
- **25 离港 + 整个镜头畸变**: the REC with the classic dolly zoom by lens and view (74 §10: lens -0.70, the view 25 deg wider across the glide while the runner runs in; let go over the approach).

**Recommendation:** 22 (ALIVE CORRIDOR), with 24's lens if Red wants a visible camera beat; 23 if Red wants the corridor to be openly aware of the player (stronger, with more motion in view). The honest flaws are in §6.

## 2. Why today's let-go reads as a machine

Read from `FrontRoomsStructuresRunEndLightLeaves.cs` (PoseBlocks, bda4ac96) and `FrontRoomsStructuresRunRecede.cs` (BuildBlocks), set against references §1 and motion_tech §1.9:

| today (c2 LET GO) | why it reads as a machine | what the living version does |
|---|---|---|
| one smoothstep for every block (0.10 s lift, 0.25 s land) | every block weighs the same; a symmetric ease has no impact, no settle | second-order springs per block (f, zeta from a field): time follows distance, momentum carries into one rebound |
| stagger by course: top first (0.15 s), land bottom first 0.40 s per row | a raster scan: a printer, a loading bar | lift from the door frame outward with a ragged edge; regrowth gated on the blocks underneath (60 % home), so the front climbs raggedly like growth |
| depth -0.8..+1.4 m, turn 3-12 deg hashed per block | neighbours uncorrelated: static, not a body | depth, spread and turn from smooth fields: lobes and folds that neighbours share |
| sine bob 15 mm at 1.2-1.8 Hz, shimmer 1.5 deg at 0.6 Hz, every block | heart-rate vibration on every unit | one shared slow current (0.13 + 0.28 Hz components over a 1.1 m wavelength) |
| no anticipation, no arrival | things that start and stop on a timer | a shiver at the clack; a wind-up (each block sinks 18 % before it pops); a landing bounce |
| Unity cubes with the painted wall material stretched per face, shadows off | the cloud floats flat in the door's light | chamfered blocks on Run! B's piece materials (mesh UV), shadows on |
| only the end wall moves | the space ignores the runner | the side walls answer the trip and (row 23) the runner |

## 3. What makes unit walls read alive (references.md, 26 works)

The three works closest to our corridor (references §4):
1. **Control (Remedy 2019), the Ashtray Maze and the Oldest House (C17).** A brutalist government building whose architecture moves in view, at large scale, around a player who keeps pushing forward, phrased against a song. It shows big in-view moves stay acceptable when the path forward stays legible. No breakdown of how the moving geometry was authored was found.
2. **Portal 2 (Valve 2011), robot arms and wall panels (C19).** Discrete wall units move in view near the player, and the motion carries a mind's state (hesitant, then sure). Valve's constraint is ours: motion near the player stays on the wall surfaces; big moves happen where the player is known not to be.
3. **Doctor Strange (ILM 2016), the Hong Kong reverse rebuild (B12).** Architecture re-forms around people who keep moving. ILM's rules: hand-tuned tempo and weight, self-contained beats instead of continuous debris, structures legible only at the end when they pop into place. Our guide for the brake and the re-form.

Runners-up: Quantum Break's debris played back at noise- and audio-driven rates (C18); Hyper-Matrix's block-scale units moving in and out around a viewer (A8); Pulse Room's lamps as a queue of heartbeats (A10); a Houdini / UE5 bridge that re-forms by distance to the player (C22).

The ten qualities (references §3), each with its strongest support:

| quality | strongest support | in the prototype |
|---|---|---|
| fronts, not rasters | Mexican wave ~12 m/s over 6-12 m (D23); Hylozoic ripples from touch (A3); Hyper-Matrix sweeps (A8); Diagon Alley's hole widening from one brick (B14) | the wake on the leave front; the radial lift; the recoil |
| fields, not per-unit dice | Kahn's wind (A2); Margolin's summed waves (A5); Perlin (D24); Big Hero 6's warning (B15) | every per-block number comes from a smooth noise field |
| coupling and rest | the wave model's refractory rest (D23); Flylight's flocking (A11); Margolin's pulley matrix | regrowth gated on the blocks underneath |
| breath under the detail | Hylozoic's breathing waves; Margolin's 10-100 s periods; resting breath 0.2-0.33 Hz with a longer exhale | the cloud's slow current; row 23's breath |
| weight and arrival | FELD's speed and acceleration caps (A4); ILM's tempo and pop into place (B12) | springs, inertia, a landing bounce |
| beats and phrasing | ILM's destruction beats; Kinetic Rain's 16 sections; the Ashtray Maze's song | shiver -> wake -> reach -> brake -> recoil -> runway |
| attention toward the viewer | Hyposurface, Rozin, Brixels, Flylight; Hylozoic edges arching toward visitors | row 23 |
| anticipation | the Diagon Alley brick trembling first (book); Portal 2's waking arms (thinner evidence) | the shiver; the wind-ups |
| light and motion from one driver | Quantum Break's audio-driven stutters; Pulse Room; Kahn's dappled light | the wall exhales as its lamp dies |
| irregular but not random | Flylight's rules; Quantum Break's noise playback; Kahn's turbulence | 12 % early blocks; jittered fields; nothing loops |

Not found or not verified (references §5): how Control's moving geometry or Portal 2's panels were authored; Little Nightmares II and the Silent Hill 2 remake have no technical source for this; Layers of Fear 2023's UE5 interview refused automated access. Kept as KNOWN, not relied on.

## 4. The motion numbers (motion_tech.md part 1)

- **Springs (t3ssel8r's second-order system, READ via a code gist; Holden's exact springs, READ).** y + k1 y' + k2 y'' = x + k3 x' with k1 = zeta / (pi f), k2 = 1 / (2 pi f)^2, k3 = r zeta / (2 pi f); the stable step clamps k2 to max(k2, dt^2 / 2 + dt k1 / 2, dt k1). Overshoot by zeta: 0.5 = 16 %, 0.6 = 9.5 %, 0.7 = 4.6 %, 0.8 = 1.5 %. Apple's WWDC23 spring guidance (READ): bounce 0.3 (4.6 %) is "noticeable", caution above 0.4. For blocks: 1-5 % reads heavy, 5-10 % fleshy, above 15 % rubbery (the agent's reading). Note: a step target fed through r below 0 gives no dip at 60 fps (computed for this page), so the wind-ups are written into the targets.
- **Living waves.** Honeybee shimmering (PLoS ONE 2014, READ): flips of 67 ms, waves 0.32-0.51 m/s, 15.8 % of bees "generators" that fire 30-50 ms early and start daughter waves, so the front jumps. Stadium waves about 12 m/s, 20 seats a second (Nature 2002, EXCERPT). Both about 20-30 units a second: 8-12 m/s for 0.40 m blocks. Today's lift stagger was about 19 m/s and perfectly regular: the regularity is the machine cue more than the speed.
- **Ragged fronts.** Arrival = distance / v + A x domain-warped noise (Quilez), A about 0.15 s at 8 m/s, plus 10-15 % early blocks.
- **Rhythms.** Resting breath 12-20 a minute; breathing robots read calm at about 14 a minute and afraid at about 30 (Emotion 2025, EXCERPT). The alarm's 2.5 s sets the grid: breath at 1:2 (5 s) reads calm, 1:1 laboured; heartbeat accents per alarm pulse 1:3 = 72 bpm up to 1:5 = 120.
- **Variation.** Speed differences under 5-8 % are invisible; a direction spread up to about 160-220 deg still reads as one flow (Williams and Sekuler 1984, EXCERPT). Spreads: f +-15-25 %, zeta +-0.05-0.1, delays +-25-40 % of the action, mostly from smooth noise.
- **Where a sprinter can read wall motion (computed, eye on the centre line, wall 1.42 m away, 5.5 m/s):**

| wall point ahead | off-axis | how fast it sweeps | a 20 mm lift subtends |
|---|---|---|---|
| 12 m | 6.7 deg | 3.1 deg/s | 5.7 arcmin |
| 6 m | 13.3 deg | 11.8 deg/s | 10.9 arcmin |
| 4 m | 19.5 deg | 24.8 deg/s | 15.3 arcmin |
| 3 m | 25.3 deg | 40.6 deg/s | 18.7 arcmin |
| 2 m | 35.4 deg | 74.4 deg/s | 22.9 arcmin |
| abeam | 90 deg | 222 deg/s | 0 |

  Motion is legible 3-8 m ahead; nearer than 2 m it streams past. So anything meant for the runner must happen ahead of them: row 23's bow is centred 4 m ahead, and the recoil reaches the runner's pocket of red light from in front.

## 5. Comfort and photosafety (motion_tech.md part 3; page 74 §5 for the camera)

- **Vection.** Peripheral flow drives the feeling of self-motion; walls moved a few cm make adults sway ("swinging room", KNOWN). The sprint already streams the side walls at 12-220 deg/s; a 20 mm lift in 0.1 s at 3 m adds about 4 deg/s, about 10 % of the local flow. The risk is a large area moving IN PHASE (both walls swelling together), not local, incoherent block motion.
- **The sickness band.** ISO 2631-1's weighting peaks near 0.17 Hz (EXCERPT); Golding 2001 fastest at 0.2 Hz (EXCERPT); for purely visual motion Diels and Howarth 2013 advise avoiding 0.2-0.4 Hz (EXCERPT); Apple's HIG (READ): avoid sustained oscillation "around 0.2 Hz", keep a stationary frame of reference. Breath (0.2 Hz) and the alarm (0.4 Hz) sit in the band, so breath is kept local, small and out of phase, and nothing oscillates the whole wall.
- **Envelope used (no published limit for environmental motion on flat screens; the agent's proposal):** at most about 25 % of the screen moving in phase; sustained 0.1-0.5 Hz motion at most 5 mm; at most 30 mm into the walk space; most travel into the wall or into tilt.
- **Flashes.** ITU-R BT.1702 (READ): a flash is an opposing change of 20 cd/m2 with the darker state under 160 cd/m2; a sequence fails only when it is both over a quarter of the screen and over three a second; saturated red counts regardless. WCAG 2.2 (READ): 10 % relative luminance, the red-flash definition. For the wall: spring ringing f x sqrt(1 - zeta^2) under 3 Hz (f at most 2.5 Hz with zeta at least 0.55, which every spring here keeps but the runway's critically damped press); ripples that travel one way rather than courses oscillating in place (a block wall is a stripe pattern; Ofcom exempts patterns flowing smoothly in one direction, KNOWN, page blocked); the project's `flash_check.py` decides (§8).
- **Settings.** Shipped games expose camera motion; switches for environmental motion are rare (XAG 117 exempts "all background movement"; GAG asks for a switch; Apple's Reduced Motion criteria name peripheral and ongoing motion, READ). Proposal for the game (系统设计's and 设置菜单's call, not ours): an "Environment motion" setting Full / Reduced / Off that follows the OS Reduce Motion on all three platforms; Reduced = amplitudes x 0.25, no breath, no bow. In scene 4 F (Reduce Flashing) calms the living wall as it calms the let-go today.

## 6. The options for #3 (lever h on N; the lens is page 74 §10)

All on the REC 离港 (row 1's levers untouched); the door, its frame and its lamp stay whole; the floor never moves; no block has a collider; fixtures pin the blocks behind them; F calms everything. Rows 1-20 are unchanged.

**h0 · 离港 as built (row 1).** For comparison.

**h1 · 21 活的尽头 ALIVE END.**
- *As the player feels it:* at the first clack the wall round the door shivers; then the blocks peel away from the door frame outward, each one sinking a hair before it pops, and they go with the door as one loose body that drifts on a slow current, trailing at the start and surging past the door when it brakes; then the wall grows back up out of the floor, unevenly, a block settling only when the ones under it have, each landing with a small bounce. The side walls stay still.
- *How built:* `FrontRoomsStructuresRunEndLivingWall` (END): the frame's block seats, rebuilt as chamfered blocks (4 mm chamfer) on RunB_BlockUpper_Piece / Lower_Piece with shadows; lift 22-40 mm and 1.5-4.5 deg from fields, spreading from the casing over 0.32 s (+-0.08 s, 12 % early), a spring at 2.8 Hz, zeta 0.55; the cloud's depth -0.55..+1.25 m from a field (behind the door near its column), its place followed at 0.8-1.1 Hz, zeta 0.6-0.75, with the end's acceleration as inertia; the current at 0.13 and 0.28 Hz; regrowth: the bottom course from the jambs outward 0.09 s per block, every block above once those it rests on are 60 % home + 0.02-0.06 s; the approach 1.6 Hz zeta 0.85, the last 3 cm 2.5 Hz zeta 0.58 (a 3-5 mm bounce).
- *Cost:* ~90 blocks posed per frame (as today); shadows add ~90 casters for the goal heads' shadow maps.
- *Risk:* the cloud can still read as magic; fixing the motion does not answer "near the player".

**h2 · 22 活的走廊 ALIVE CORRIDOR. Recommended.**
- *As the player feels it:* as 21, and the corridor itself comes apart. As the lamps ahead die, a ragged front runs down both walls from your feet: block after block pushes out of its bed, some a little, some a hand's width, each turned its own way, holes opening black behind them, their bare concrete sides catching the light. The walls hang like that, loose and slowly drifting, while the door leaves; where the door passes, the blocks behind it lean after it. When the door lands, the walls close again from the door back toward you: course by course from the floor up, each block waiting for the ones under it, the re-forming arriving at your shoulders last. Before the trip nothing moves: the walls are plain painted block.
- *How built (v6):* both side walls as real blocks cut on the wall paint's own grid (0.40 x 0.20 m, edge to edge, the face in the wall's paint at the wall's own UV, the sides and back in Run! B's raw block core: at rest they are the wall; the wall's dark cavity 19.5 cm behind the face; ~3,100 blocks; the dress's flat finishes disabled in these rows only); LOOSEN with a front from the runner's feet at the leave front's 12 m/s (a 1.5 cm wind-up into the bed for 0.08 s; +-0.15 s, 12 % early): out 2-22 cm (a field cubed toward the small end, fuller mid-height), slid 2-8 cm toward the door, -3..+3 cm up, turned up to 9 deg yaw, 7 deg top out and 6 deg in the wall's plane, each from its own smooth field; HOVER: 5 mm and 0.8 deg on two slow components (0.13, 0.27 Hz); the reach (12 cm along the wall, 6 cm out, 8 deg toward the end); RE-FORM: a front from the final line back at 8 m/s after the landing calls each block home once the blocks it rests on are 60 % home (or after 9 s with no landing); every block a spring at 1.4-1.9 Hz, zeta 0.55-0.65, the turns at 0.8 x f; home at 1.5 Hz, zeta 0.85, the last 2 cm at 2.5 Hz, zeta 0.58. Never within 0.5 m of the eye (a block level with the runner comes out at most its wall's distance minus 0.5 m).
- *Cost (desktop, scene 4):* ~3,100 GameObjects, only the awake ones posed (a few hundred at a time); shadows only while a block is out. Not the game's technique (§7).
- *Risk:* it is a big image: a sprinting runner passes blocks a hand's width out of the walls (motion_tech's comfort envelope asked for at most 30 mm into the walk space; this is 22 cm, Red's ask for a visible split; the blocks are still, drifting slowly, while the runner passes, so most of the flow is the runner's own); in the dark the loosening shows only where some light remains; ~1,200 blocks awake at the peak cast shadows (desktop scene 4 only).

**h3 · 23 它看见你 IT SEES YOU.**
- *As the player feels it:* as 22, and while you run, the wall 3-5 m ahead of you shies back into itself and its blocks turn their faces to you, the hollow running ahead of you down both walls; stop, and the blocks beside you breathe toward you, slowly, in, out.
- *How built:* bow up to 10 cm into the cavity and 6 deg toward the runner, centred 4 m ahead over 1.8 m, fuller on the nearer wall, x pace over 2.5 m/s; breath 2 cm within 1.3 m of the eye, 2.0 s in, 3.0 s out (half the alarm's tempo), only while standing.
- *Risk:* the most motion in view and the most uncanny; a tester may read it as a bug rather than intent; motion in the periphery while sprinting (kept small and ahead).

**Lens (page 74 §10):** 24 = 22 + BREATH (lens -0.50 and the view 10 deg wider: one inhale with the leave front, exhaled with the re-form); 25 = the REC + WARP (the classic dolly zoom: lens -0.70 and the view 25 deg wider across the glide, let go over the approach). Both x Camera Motion; none with F. v5's -0.30 / -0.50 lens alone could not be seen (Red 2026-11-12).

## 7. How it would ship in the game (not built; owners named)

- **Technique (motion_tech §2.e).** Recommended A: merged wall chunks (2-4 m) with each block's pivot and index baked into UV2 by our own editor script, block state simulated in Burst on the CPU (est. 0.05 / 0.15 ms at 1,000 / 3,000 blocks) and uploaded to one global GraphicsBuffer with last frame's copy for motion vectors, and one shared vertex hook in FrontRoomsSurface's ForwardLit, ShadowCaster, DepthOnly, DepthNormals and MotionVectors passes. Fewest draws (5-10 per wall), SRP-Batcher compatible, identical on Metal and DX / Vulkan. The shader is 游戏视觉's: a contract to them. Second choice B: BatchRendererGroup + Burst (Unity's sample animates 3,200 cells as one draw at 60 fps on a 2019 Mali phone, READ); it needs DOTS instancing in the shader. Plain GameObjects (the prototype's way) only with the GPU Resident Drawer; otherwise ~3,000 draws a pass, not viable on iPhone. Houdini VAT only for an authored set piece (its control is a playhead).
- **Where it lives.** The game's Run! is 游戏视觉's rig (FrontRoomsRunRig, FrontRoomsRunDress) on 关卡设计's map: the living wall would be a contract package to them after Red picks, with 声音设计's event list (the shiver, the wake, the knock).
- **Settings.** The Environment motion setting (§5) is 系统设计's and 设置菜单's decision.

## 8. As built in scene 4

### 8.1 The package
- `Assets/Scripts/FrontRoomsMap/Structures/FrontRoomsStructuresRunEndLivingWall.cs` (NEW, scene 4 only; guid da57b95e7fbd41da9013235c5ac4a236) and `FrontRoomsStructuresRunEndLightLeaves.cs` (rows 21-25 on N, lever h, lenses g3 / g4; base bda4ac96). Inert for the game and the shipped build (RULES 5b): nothing outside SP7's #3 calls it. Gate: Roslyn macOS + iOS, 0 errors, 2 overrides (`fr gate`).
- **Side walls (rows 22-24):** about 3,100 blocks, each a GameObject with its own mesh (its UV is its place on the wall), the wall's own paint (RunB_BlockLower / Upper copied with `_FR_MESH_UV`), no collider. The dress's flat side-wall finishes (the shell's upper tone and the lower tone, 2 mm proud) are disabled in these rows only; the cove, the bumper rail and every fixture stay. A mortar bed 22 mm behind, a shadow-only proxy behind that (no light leaks in). Asleep blocks cost a few float tests a frame and cast no shadow; awake blocks (a few hundred to about 1,150 at the wake's peak in render 2) are posed and cast shadows while they are out.
- **The grid (Red 2026-11-12: "砖块应该紧密贴合瓷砖，不应该错位的啊").** The wall's paint is world-projected (FrontRoomsSurface `PlanarFrame`: the east face reads (z, y), the west face (-z, y), the head (-x, y)), and `Run_Block_A.png` holds a 0.4 m tile of two 0.2 m courses with the lower course's joints at u 0 and the upper's at u 0.5 (read for this page). So joints lie on world y = 0.2 k, world z (head: x) = 0.4 m, half on in odd courses. Every block is cut on that grid and given the wall's own UV at its seat: at rest it draws exactly what the wall draws, and the paint moves with it. Render 2 proved the grid; its 2 mm seams read as black hairlines (the seam's walls in shadow); render 3's 0.8 mm arris still drew a slightly darker line on every joint (2.2 / 255 mean difference on the wall, all of it at the joints); from render 4 neighbours meet edge to edge with no arris.
- **Fixtures pin** the blocks behind them (every OPAQUE renderer within 0.30 m of a wall plane, +3 cm: the rail tiles, the cabinet, the pull station and bell, the EMT, the remote heads and their units, the FD1 / FD2 frames); the bottom course stays with the cove. Render 3 had let transparent renderers pin too: the remote heads' beam cones froze metres of wall round every head, exactly where the runner looks (a difference map against row 1 showed the near wall unmoved); fixed in render 4.

### 8.2 Renders (proj_levelspace, synced 2026-11-12 20:13 from main 39742f96)
- Walk: `lw_walk2` rows 21-25, walk and sprint: every pass tripped, reached the door at 42, opened it, went through and back; the slowest step 3.20 m/s (the walk itself): FINISHED fail=0. (Render 1's walk had walked the five treatments: the harness capped rows at 20; fixed.)
- Render 1 (v1): doubled joints (the blocks' own UV with a random offset over the paint's drawn joints), black 10 mm joints, no legible wake. Render 2 (v2, the paint's grid): the grid matches; the wake ran (diag: up to 20.5 mm out, 1.6 deg, 1,157 blocks awake at 2.4 s) but a coherent swell does not read at a grazing view, and the head's cloud had barely left the wall at 0.7 s. Render 3 (v3): rest = the wall, the gill tips, a faster cloud from the door frame outward; stills, F1 / F2 films and the FE / FH watch films for rows 1 and 21-25.
- Sheets and films: see 8.4.

### 8.3 What the look rounds changed
- v1 -> v2: the grid and the paint (Red's point). v2 -> v3: no seam at rest; the exhale moved from a 26 mm swell to a 16 mm swell with a 2.3-6.5 deg tip of each block's top edge (the bed joint above opens like a gill); the recoil tips 4 deg; the bow turns 4 deg; the cloud follows at 1.2-1.6 Hz (was 0.8-1.1) and starts at the door frame, spreading out over 0.35 s. v3 -> v4: only opaque renderers pin; no arris; the wake tips 2.5-7 deg with an 8 mm swell (the top edge at most 31 mm out); the recoil tips 6 deg and falls off over 30 m (it reaches the runner's red pocket).
- **v5 -> v6 (Red 2026-11-12 ~21:3x, on the landed v5: "目前墙壁砖块的运动效果有一些奇怪，看起来不像是墙壁在有机的重组，只是单纯的贴图在发生变化"; and "目前镜头畸变我没有看出来").** The gill tips (7 deg, 8 mm) read as the light on the wall changing, not as blocks moving: a few degrees of tip under a dim red light is a change of tone, nothing comes apart. v6 makes the side walls split and re-form for real (LOOSEN 2-22 cm with holes and raw sides, HOVER, RE-FORM from the door back, gated bottom-up: §6 h2) and the lens rows add the view's widening (74 §10). Render 6: up to 1,270 side-wall blocks out at once (2.4 s), the largest 20 cm out and 17 deg turned; the far walls re-formed by 3.4 s while the near ones still hang.
- Why the tip and not the swell (v4-v5, superseded): under the strips the light comes from about 47 deg above the wall's normal; a coherent 20 mm swell changes neither the light on a face nor the relief between neighbours, so at a grazing view it does not read (render 2); tipping a face 7 deg down cuts its light by about 12 % and opens the joint above it, a line the eye catches in motion.

### 8.4 Checks and deliverables
- **Demo (v6, Red 2026-11-12 ~22:1x: "给我把这个录制demo视频"):** `video/living_wall_demo.mp4`, silent, 30 fps, the FRONTROOMSSS tone mark, title cards in Chinese and English: 22 walk, 22 sprint, 22 the east wall from FD1, 21 the door from 19 m, 23 walk, 24 sprint, 25 sprint, 1 (today) sprint for comparison. Renders `W/level_space/renders/scene4/lw_final6` (rows 22 / 25 `lw_render6a`, 21 / 23 / 24 `lw_render6b`, 1 `lw_render3`), both FINISHED fail=0. The v5 films and sheets below are superseded by v6 versions (same names) as they are re-encoded.
- **Sheets (v6, Shot format, ALL LABELS FIT):** `sheets/living_wall_main.jpg` (rows 1 / 21 / 22 / 23 from FD1 down the corridor at 0.07, 0.40, 0.70, 1.40, 2.80, 3.40 s after the trip) and `sheets/living_wall_details.jpg` (the east wall 2-8 m ahead at 2x, rows 1 against 22; the head's cloud from 19 m at 2.7x and 4x, rows 1 against 21). Stills show where things are, not that they move: the films carry it.
- **Films (v6, silent, 30 fps, the FRONTROOMSSS tone mark):** `video/living_wall_sprint.mp4` (2 x 2: rows 1 / 21 / 22 / 23, a sprint from the arrival to the door), `video/living_wall_walk.mp4` (the same, walking from FD1), `video/living_wall_eastwall.mp4` (standing at FD1 looking at the east wall ahead, tripping at the first frame, 8 s), `video/living_wall_door.mp4` (standing at 19 m looking at the door, 8 s), `video/living_wall_lens.mp4` (1 x 3: rows 1 / 24 / 25, the sprint).
- **Rest = the wall (measured):** row 22 against row 1 at 0.07 s after the trip, the east wall: mean difference 1.9 / 255, 99th percentile 8 / 255, all of it on joints (TAA and sub-pixel seams). **The wake beside the walker (measured, render 5):** 15-19 % of the east wall's pixels differ by more than 8 / 255 at 0.20-0.40 s, 11 % at 0.70 s, 3-5 % by 1.0-1.4 s (the wall settles behind the front).
- **Flash check, v6** (`Tools/lookdev/flash_check.py`, the project's rule since 2026-11-12: a quarter of the whole screen, WCAG's 10-degree window a warning; flashes per second, fail above 3; `W/level_space/living_wall/logs/flash_check_v6.tsv`):

| film | general | red (WCAG 2.2) | red (old, (R-G-B) x 320) | verdict | old red, worst 10-degree window (warning) |
|---|---|---|---|---|---|
| 1 REC as built, F1 sprint / F2 walk / F1 with F | 3.0 / 2.5 / 3.0 | 0.5 / 1.0 / 0.5 | 3.0 / **3.5** / **3.5** | PASS / FAIL / FAIL | 4.0 / 3.5 / 4.5 |
| 21 ALIVE END, F1 / F2 | 3.0 / 2.0 | 0.5 / 1.0 | 2.0 / **3.5** | PASS / FAIL | 4.0 / 3.5 |
| **22 ALIVE CORRIDOR (REC), F1 / F2** | 3.0 / 2.5 | 1.0 / 1.0 | 3.0 / 3.0 | **PASS / PASS** | 6.0 / 8.0 |
| 23 IT SEES YOU, F1 / F2 | 3.0 / 2.5 | 1.0 / 1.5 | **3.5** / **3.5** | FAIL / FAIL | 6.0 / 6.0 |
| 24 CORRIDOR + BREATH, F1 / F2 | 3.0 / 2.5 | 0.5 / 1.0 | 3.0 / 3.0 | PASS / PASS | 5.0 / 6.5 |
| 25 REC + DOLLY ZOOM, F1 / F2 | 3.0 / 2.0 | 0.5 / 1.0 | 3.0 / 2.5 | PASS / PASS | 4.5 / 3.5 |
| watch films FE / FH, rows 21-25 | 0.5-1.0 | 0.0 | 1.0-1.5 | PASS | FE 10.5-12.5, FH 1.0-4.5 |

  Read honestly: by the project's rule the living wall passes in 22, 24 and 25; the fails in 1 and 21 are #3's own (the REC's walk and its F film were 3.5 on the old red rule before any wall moved); 23's bow adds 0.5 to the old red count in both films (calm the bow if Red picks 23). The warning column is new with v6: up close (FE, standing at FD1 looking along the east wall) the blocks' moving red-lit edges and shadows flicker 10-12 times a second inside one 10-degree window, as the field of loose blocks drifts; it is far under the quarter-screen rule but is the first thing to soften before any game build (slower hover, fewer loose blocks in one window, softer shadows on the moving blocks).

## 9. Limits

- Evidence is thin on: per-block costs on A15 / A17 (none published), numeric thresholds for "organic" (the agents' judgement anchored on Apple's spring guidance), comfort limits for environmental (non-camera) motion on flat screens, Ofcom's pattern-area numbers (page blocked).
- The prototype is desktop scene 4 only: GameObjects, no iPhone / iPad tier, no WebGL, no sound events. The game's technique (§7) is not built.
- The side walls' blocks replace the dress's flat finish in rows 22-24 only; the ghost bands' wall strips are not drawn on the blocks in those rows.

## 10. 给 Red（中文）

### 你说的三件事（11-12 晚上，这条线的对话）
- 砖块裂开、再合上的效果太机械，希望这个空间像活的一样；砖块的变化不只在门附近，也要影响前面离你近一些的墙。
- 镜头畸变现在没有。
- 看到第一版截图后：“砖块应该紧密贴合瓷砖，不应该错位的啊”。

### 为什么会显得机械（我看了现在的代码）
- 每块砖都走同一条缓动曲线，起的时候按层一排一排起，落的时候每排 0.4 秒一排一排落，像打印机在扫。
- 每块砖往前漂多远、转多少度，是各掷各的随机数，相邻两块互不相干，看起来像噪点，不像一个整体。
- 每块砖都在自己 1.2–1.8 赫兹地上下抖，这是心跳的频率，看起来是震动，不是呼吸。
- 砌回去没有“落地”的分量，不会冲过头，也不会弹一下。
- 砖块是灰盒方块，不投影子，在门的光里像贴在空中的纸片。
- 只有门那面墙在动，两边的墙对这一切毫无反应。

### 活的东西靠什么（查了 26 个作品的做法）
- **从一个点传开，边缘参差。** 体育场的人浪每秒约 12 米；蜜蜂受惊时的“闪浪”里，约 16% 的蜜蜂会提前 30–50 毫秒先动，所以浪头是跳着走的，不是一条直线。
- **相邻的一起动，远的不一样。** 风吹动的金属片墙（Ned Kahn）、迪士尼《超能陆战队》的微型机器人都说明：每个单元各动各的会显得乱，要用一个平滑的“场”带着大家动。
- **有重量。** 用弹簧而不是固定时长的缓动：冲过头一点再回来（过冲 5–10% 读起来像有肉，超过 15% 像橡皮）。
- **有呼吸。** 人静息时每分钟呼吸 12–20 次，呼气比吸气长；墙的“呼吸”要慢、要局部、相邻区域不同步。
- **会对人有反应。** 但冲刺时，墙只有在你前方 3–8 米才看得清；离你 2 米以内的墙每秒从眼角掠过 75–220 度，什么都看不清。所以要“对人有反应”，反应必须发生在你前面。
- 最接近我们的三个参考：《控制》（Remedy）里会在你眼前移动的办公大楼、《传送门 2》墙上会动的面板、《奇异博士》香港街道倒放重建（ILM 的规则：手调节奏和重量，一拍一拍地动，最后“啪”地落定才看得出是什么）。

### 场景 4 里已经做好（SP7，按 N 到第 21–25 种，第 1–20 种不变）
| 第几种 | 冲刺时你会看到什么 | 推荐 |
|---|---|---|
| 21 活的尽头 | 门边的墙先打个颤；砖从门框开始一圈圈往外松开，每块先往里一沉再弹出；整团砖像一个身体跟着门漂，起步时被甩在后面，刹车时冲过头再退回；最后从地面开始一块等下面一块落稳才长回去，每块落地轻轻一弹。两边的墙不动。 | |
| 22 活的走廊 | 21 的全部，再加两边的墙真的拆开、再长回去：灯一盏盏熄灭时，一道参差不齐的浪从你脚下沿两边的墙往前跑，经过的砖一块块从墙里出来，有的出来一点、有的出来一掌宽，各自转一个角度、往门的方向滑一点，后面露出黑的墙洞，砖的侧面是没刷漆的水泥；门在走的时候，这些砖就悬在墙边慢慢浮动，门经过的地方墙朝它追过去；门落定后，墙从门那头开始往你这边一层层长回去，每块砖等下面那块落稳了才归位，最后合上的是你身边的墙。触发前墙完全不动，和现在一模一样。 | **推荐** |
| 23 它看见你 | 22 的全部，再加：你跑的时候，你前面 3–5 米的砖往墙里缩（最多 10 厘米）、砖面转过来朝着你，这个“凹坑”一直跑在你前面；你停下来，身边的墙会慢慢朝你呼吸（2 厘米，吸 2 秒、呼 3 秒）。 | 想更露骨时 |
| 24 活的走廊 + 呼吸镜头 | 22，再加镜头：灯熄灭时整个画面朝门“吸”进去（畸变 -0.50，视野同时变宽 10°），门在走的时候一直憋着，墙长回去时一起“呼”出来。 | 想要看得见的镜头畸变时 |
| 25 整个镜头畸变 | 离港，加经典的推拉镜头：门退走时画面畸变到 -0.70，视野同时变宽 25°，你往前跑、视野却在变宽，整条走廊被拉长，门往远处掉，两边的墙往外拉伸；你走近门的路上慢慢恢复，离门 4 米时完全恢复。 | 想要最明显的镜头畸变时 |

### 你说的“错位”，已经改好
- 原因：原来的墙贴图是按世界坐标铺的，砖缝的位置是固定的；我第一版的砖块用了自己的贴图坐标，还随机挪了位置，所以画出来的砖缝落在砖块中间，每块砖里多一道线；我还留了 1 厘米宽的缝，看起来像黑描边。
- 现在：我量了贴图里砖缝的确切位置（水平缝每 0.2 米一道；竖缝每 0.4 米一道，上下两层错开 0.2 米），砖块就沿着这些缝来切；每块砖用原墙同一个材质，贴图坐标取它在原墙上那一点的值。所以**不动的时候，它就是原来那面墙**，一模一样；只有砖动起来，它的边才露出来。门那面墙的砖也按同样的办法重切。

### 镜头畸变
- 第一版里畸变其实生效了，但只有 -0.30 / -0.50，门本来就在变小，冲刺时根本分辨不出（你说“没看出来”是对的）。
- 现在两种都加上了视野变宽：24 是一口“呼吸”（畸变 -0.50 + 视野宽 10°），25 是经典的推拉镜头（畸变 -0.70 + 视野宽 25°）。你往前跑的同时视野在变宽，走廊被拉长、门往远处掉、两边的墙往外拉，这是这种效果真正读得出来的做法。
- 两种都会让画面自己动，有人会晕；都跟着游戏里的“镜头运动”设置走（设成 0 就没有），开“减少闪烁”时也没有，结束后视野回到原来的 76°。这和 #3 原来定的“不改视野”是故意相反的，你看了再决定要不要。

### 代价
- 场景 4 原型：两边墙约 3,100 块砖，各是一个物体；平时睡着不算，只有在动的那几百块每帧计算；只在动的时候投影子。只适合电脑上的场景 4。
- 真放进游戏：要换成合并网格 + 后台多线程计算 + 在游戏视觉的墙面着色器里加一个小的顶点钩子（每面墙 5–10 次绘制，iPhone 上可行）；这要和游戏视觉一起做，你选定之后再开始。
- 舒适：每次只有一部分墙在动，浪是往一个方向跑的，不在原地来回；呼吸只在局部、很小（4 毫米）。
- 闪烁检测（项目自己的工具，第六版）：推荐的第 22 种、第 24 种、第 25 种全部通过；没通过的第 1、21 种是 #3 原来就有的红色脉冲（现在的离港走路那段在旧版红色规则上就是每秒 3.5 次，上限 3）；第 23 种多了 0.5，选它的话要把“朝你缩”调平。另外一个提醒：近看墙的影片按全屏算每秒 1 次左右，但在一个 10° 的小窗口里（项目规则里只算警告），砖块在红光里移动的边缘和阴影每秒闪 10–12 次。真进游戏前，要把悬浮调慢、阴影调软。

### 诚实的缺点
- 第 22 种的墙拆得很大：冲刺时你会从离墙一掌宽的砖旁边跑过（我设了离你眼睛最近 0.5 米）。这是为了让拆开看得出来；如果觉得太多，可以把出墙的最大距离调小。
- 灯一灭，墙就暗了：拆开的墙只在还有光的地方（熄灭中的琥珀色、你头顶的红光、门的光）看得清。
- 冲刺时侧墙的变化只在前方 3–8 米看得清，很多细节一闪而过；站着看或走着看会明显得多。
- 23 最“像活的”，也最可能被人当成 bug；24、25 是画面自己在动，有人会晕。

### 怎么回
- “按推荐” = 22（活的走廊），镜头不加。
- 或者：“22 + 24 的镜头”、“23”、“21 就够了”、“都不要，保持离港”。
- 第 1 批另外三个问题也可以一起回：#3 尽头选哪种（离港 / 孤灯 / 拖走 / 原版 / 混搭）、门灯下的光柱（留 / 淡一点 / 去掉）、SP6 穹顶（A / B）。
