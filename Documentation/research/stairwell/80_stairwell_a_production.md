# 80 · Stairwell A production, step 1 (look A + the safe zone) · build + one test round, 2026-10-30

**Status: see the RESULT block at the end (filled from the test round).**
- Package: `W/apply/stairwell_a.sh` (convention v2; layout of `a13_exit_chain.sh`). Dry run + rehearsal: see the end.
- Clone: `W/proj_stairA2` = main 3ea3d7bb (synced 10-29 21:25; main unchanged since) + the payload + clone-only harnesses
  (`Assets/Editor/Audit/StairA/FrontRoomsStairAProbe.cs`, A13's `Assets/Editor/Audit/A13/` with one line: the dresser attached).
- Source: the rescued 10-22 code (`W/stairwell_a/rescued_1022_1603`, copied, the folder untouched), re-based on main,
  A13 (landed 10-29 18:54) and D1.6 (landed 10-29 20:07). Unity 6000.6.3f1. ASCII, no tuples, no GetInstanceID, LF.
- Red's decisions it implements: 10-22 13:00 look A ("全部按推荐"); 19:59 the remaining five items; 22:47 on VL325
  "选择这套，同时这种楼梯间其实是安全区" + "也就是说怪物是进不来的" (the safe zone).

## 1. What it is (what the stairwell looks like now)

The one-cell C22 stairwell X (the map line's `FrontRoomsStairwell`) and the EXIT door's stair side, dressed in look A:
- **Shell:** 8 in block in warm putty eggshell (#DACFBC, `Run_Block` 0.4 m world tile) over a tan semi-gloss band to
  1.1 m (#A39A86) with its 12 mm dark cut-in line (#4A4238); painted slab (#D2CEC4); grey porch-enamel landing fill
  (#BDBEB8); hollow-metal frames (#5F5A50).
- **EXIT door (map leaf + frame, finishes only):** putty steel enamel leaf (#B7B09E, L* 72) and frame (#5F5A50);
  three ball-bearing hinge knuckles; 10 in brushed kick plate and the STAIR A letter plate on the push (maze) face; on
  the pull (stair) face the regular-arm closer (solved every frame from the swing) and NO REENTRY / NEAREST REENTRY ON
  LEVEL {next}. The crossbar, the LIT sign and A13's chain stay the map's and `FrontRoomsExitChain`'s (not duplicated).
- **Signs (information-design line's art, SPEC v1.2/v1.3):** stair ID signs on the latch-side walls (south: LEVEL
  token(k); north: LEVEL token(k + 1); both LEVELS token(k) TO token(k + 1), NO ROOF ACCESS), tokens baked per floor
  from the glyph atlases (0, B1, B2 ... condensed from B10); **sign 7 AREA OF RESCUE ASSISTANCE** (#004A8C, white legend
  + ISA) in its white steel box over the south ID sign, box bottom 1.753 m, lit steady on the emergency circuit (stays
  lit through the floor change's blackout); the far (north) door: REENTRY ON THIS FLOOR + a lever on its stair face,
  **NOT AN EXIT** (black on white, never red) on its corridor face; the sealed south leaf: knuckles, closer, NO REENTRY.
- **Light:** a 4 ft two-lamp wraparound (Run! B kit) on the slab with two soft-shadowed spots (2.2 each, range 4.2 m);
  the twin-head battery unit (Run! B kit) high on the hinge-side wall, heads dark, red AC pilot lit (mains: it goes
  dark in the blackout); EMT feed to the slab. The map's unshadowed stairwell lamp is switched off on desktop; phones
  and WebGL keep it (no extra light, half-resolution plates, a fixed reflection cube).
- **Reflection:** the stairwell's own probe (realtime, rendered once when first lit; a fixed cube on the reduced tier),
  importance 10, so X no longer takes Level 0's reflection.

## 2. The safe zone (Red 10-22): how it reads protected

1. **Its lights follow only the stairwell's LampLevel** (the C22 blackout at the floor change, 0.3 s each way after the
   door has latched) and Visible (X's chunk built). They are not map fixtures, so `FrontRoomsWarnLamps` never selects
   them: W1 bursts pick the player's room's map fixtures (`LiveLampsOf` -> `world.LampLevel(c)`), and X has no fixture
   (SetExitArea leaves its lamp out). No WarnBurst, no M1 hold, no M2 strike hold can reach them.
2. **The map's lamps no longer light the inside.** They are unshadowed 10-12 m spots and lit X straight through its walls
   (C22 note item 1), so a W1 dip in N showed inside. URP light layers are off (FrontRooms_URP.asset; Red's station
   call: off unless a leak is seen), and with them off URP writes no light layer mask (ForwardLights.cs:697), so a
   rendering-layer split cannot work today. Instead `FrontRoomsSurface.shader` gets a material keyword `_FR_OWN_LIGHTS`
   (shader_feature, only the Stair_*Inside / planar Stair_* materials): additional punctual lights with range over 6 m
   are skipped (URP 17 stores 1/range^2 in attenuation.x on every platform). Every other material compiles and renders
   exactly as before. The two leaves get a 0.8 mm own-lights skin on their stair face (the cube leaf is one renderer).
3. **No CueInk** inside: no stair surface has the print layer (CueInk lives in `_FR_PRINT`).
4. **Threshold:** the heavy putty steel door, its closer and latch; no vision panel in either door, so no Relay
   sightline in. The map side (A27) keeps the Relay out; nothing here changes that.
- Proof numbers: section 5.

## 3. Budgets (desktop, per stairwell, measured in play)

See the RESULT block.

## 4. Left for the walkable stair (60_walkable_stair_for_map.md) and after

- The walkable two-level shell (`FrontRoomsStairShell`, flights, landings, pickets, rails, standpipe + hose valve,
  turn-landing light) is not built: this package dresses today's one-cell X. Everything here is reusable there: the
  materials, the own-lights gate, the plates and their per-floor bake, sign 7, the closer, the skins, the wraparound
  and twin-head. The dresser keys on `FrontRoomsStairwell` part names; the walkable shell replaces that hook.
- **Not done here:** the painted stencil floor tokens (Heros stencil 15 in, `out/stencil`, needs a runtime rasteriser
  or a baked set per token); the LEVEL B1+ evac-plan placard by the far door (A35: sheetA_phase0_B1 per floor; needs
  the PlacardMount per-floor pick); EXAMINE's CellLightAt for the stair (`StairwellLampAt` is public for Rendering/Inspect).

## 5. RESULT (2026-10-30 10:58) · READY, not applied

**Package:** `W/apply/stairwell_a.sh` 3b152507 (bases ab1b5586, expected 1184b87a, keep d590bffd, diff e62e131b), 147 paths
(146 new + `FrontRoomsSurface.shader` replaced, its .meta kept), payload 8.9 MB. Bases = main at 10:57 (Game c931f58e,
MapWorld 77489d77, Stairwell ceafb945, ExitChain 28a6d000, shader 51e43465). Main moved overnight only in files the
package does not touch (Settings, ScreenVideo, Input, Game): no rebase needed.
- `bash /Users/redwang/FrontRoomsVisualWork/apply/stairwell_a.sh` -> **DRY RUN OK** (147 bases, 1 kept .meta, 147 payload
  files, 74 new GUIDs unused in Assets/, section 5 API all declared).
- Rehearsal on a cp -Rc scratch of main (`W/stairwell_a/work/scratch_main`): **MANIFEST OK** (147 paths, 1 kept .meta
  unchanged); a second run says ALREADY APPLIED.
- Apply: `bash /Users/redwang/FrontRoomsVisualWork/apply/stairwell_a.sh --apply`
- Key sha1s: Dresser 3f562e96, Kit 9768419b, Signs 4d57aaa3, DressOwner a1affcea, shader d748e5d3.

**Roslyn (main + the 4 C# files):** macOS COMPILE OK, iOS COMPILE OK, 0 errors, no warning from the new files
(`W/stairwell_a/work/roslyn_main_{mac,ios}/`).

**Test round** (clone W/proj_stairA2, Unity 6000.6.3f1, silent; logs `W/logs/stairA2/`):
- r1 (setup): the clone had no FMOD banks (FMOD/FrontRooms/Build/Desktop): the only error, so the verdict FAILed with
  exits 27/27, station 15/15, doors 2/2 ok. Banks copied from proj_titletv (= main's, md5 checked).
- r2: `-autopilotExit -autopilotStation 4 -autopilotSeed 2554` **PASS** (errors 0; EXIT checks 27/27, station 15/15,
  doors 2/2), floors 1 -> 4 (LEVEL 0 -> B3): every floor's EXIT built and dressed (4 builds, 4 shells), sealed, changed
  and the next floor started in the stairwell.
- One fix (rule 23): plate uploads 4 -> 2 px/mm on desktop, 2 -> 1 px/mm reduced (memory, see 3) + the leaves' stair-face
  skins (found by r1's trace). r4 = the same exit run after it: **PASS** (errors 0, 27/27, 15/15, 2/2, floors 1 -> 4,
  changes 61 / 50 / 45 ms).
- A13's own ladder (its harness, hall, poses and `measure_ladder.py`; only the dresser attached): PASS 3/3.
- MapInteractionTests / MapVerification not run: the dresser attaches only at FrontRooms3DGame.MapRunStarted, which no
  edit-mode suite raises; the exit run is the covering suite.

**Safe-zone proof (r4):**
- The stair's own lights: sum 4.40 (2 x 2.2) on every one of 6,976 lit stairwell-frames; 0 changes not explained by
  LampLevel. The only level changes are the two floor-change blackouts (frames 422-441, 1929-1948: 1.0 -> 0 in 0.3 s
  after the latch, then back), as C22 D9 designs; the map's point lamp was never on while the spots stood.
- The game's own W1 burst ran while the player stood in X (62 frames, t 21.47-22.49 on floor 1): the own lights read
  4.40 on all 44 full-level frames, then the blackout.
- Our W1 trace (FrontRoomsWarnLamps at stage 2 in N's room, 5 bursts, N's lamps down to 0.55 of base) with an inside
  camera, t 4.2-19.9 s, 102 samples per gate state: **inside, as shipped: 0.14910-0.14920 mean Y (0.07 % spread; 14
  samples inside dips 0.14910-0.14920)**; the same frames with the gate off (main's shader path): 0.14910-0.18280
  (21 %), following the maze in N (control 0.021-0.184). Samples outside the window were camera-state artefacts (the
  title glide, the unlock shot), listed in the TSV.
- Lights reaching X's centre: only the two own spots (range 4.2 m, passing the gate); the map's lamps (10-12 m) are gated out.

**Lock contrast (A13's ladder, desktop LOCKED, leaf / lock):** 5 m 3.97, 8.6 m 4.65, 12 m 4.22, 20 m 5.23, 20 m 45 deg
5.26, 30 m 5.53 (A13 on main's veneer: 2.01 / 2.41 / 2.11 / 2.77 / 3.11 / 3.24; study A: 4.77 / 4.77 / 5.04 / 4.91 /
6.00 / 3.22). Phone: 3.93 / 5.38 / 4.26 / 5.50 / 6.96 / 5.12. Leaf mean Y 0.27-0.29 (study A's putty .29). Lock pixels
unchanged (781 / 242 / 124 / 46 / 40 / 19 desktop). In play, floor 1's EXIT is a dark dead end: same-pose putty vs
veneer there +38 % leaf Y (whole-leaf means, `probe_report.txt`).

**Budgets (desktop, one stairwell + its EXIT door's dressing, before the seal):** 54 renderers (28 dress), LOD0
31,729 tris (21,657 dress; the biggest: the twin-head unit 10.5k, the far door lever + rose 6.7k, the closer 6.2k), 2 realtime soft-shadowed spots
(the map's point lamp off), 1 realtime reflection probe (64 px, rendered once), 28 materials. After the seal the sealed
leaf's dress adds ~6.3k tris. Plates: ~21 MB a stair at 2 px/mm (6 sets x 3 RGBA32 + mips), two stairs live on floors 2+
~37 MB; 4 px/mm would have been ~86 / ~150 MB. Reduced tier: the map's unshadowed 1.5 m lamp, no probe render, 1 px/mm
plates (~5 MB a stair).

**Images (Shot format):** `W/stairwell_a/images/` stairA_from_exit_door.jpg, stairA_door_from_inside.jpg,
stairA_signs_reading.jpg, stairA_lock_contrast.jpg, stairA_safe_zone_lamp_trace.jpg. Raw: `W/proj_stairA2/Verification/stairA/`
(play_station_on_r4/, a13_ladder/ladder/). VL rows: batched by the line (not placed).

## 6. Step 2 · the walkable stair (stages STAIR author, package and render, 2026-11-10)

**Status: landed 15:57 with 关卡设计's map half (15:55), `walkableStair` off; rendered in Unity 16:18-16:32 (6.9); a follow-up package
of ours is staged (6.10).** Sections 6.1-6.8 are the author's and package stages' record, kept as written. Red, 2026-11-10 11:44:30 (with
`images/stair_dir_a_far_approach.jpg`): "之前在做的这个楼梯间去哪了？为什么没有继续推进了"; 12:02:49: "现在就开"; 11:11:45: "目前先别做平面视觉相关的工作，
把额度用在所有3d视觉相关的" (3D only: the stencil numeral and the B1+ placard wait). The map half is 关卡设计's (`60` v1.1, their
interface `FrontRooms.Map.IFrontRoomsStairShell`, agreed 12:1x); ours is the shell. Contract for them:
`W/apply/stairwell_walkable_contract/README.md` (rendered). Section 4 above listed what this step builds; it is built here.

### 6.1 The shell (`Assets/Scripts/Rendering/Stairwell/FrontRoomsStairShell.cs`)
- A new builder, not a dresser: the map calls `FrontRoomsStairShellHost.Create(game root, X1's door-edge centre, +z)` (registered at
  load; behind the profile flag `walkableStair`, default off: with it off nothing of this exists and C22's vestibule is dressed by
  step 1 exactly as before). It implements `IFrontRoomsStairShell` and `IFrontRoomsStairShellVisible`, plus `SetLampLevel` / `LightAt`
  (agreed, not yet in their staged file) and the static `LightAtAny` for EXAMINE.
- Frame (Root-local): origin X1's door-edge centre on the exit floor, +z into the stair, +x the EXIT's latch side. Exit landing y 0,
  turn -1.75, far -3.50; inner faces x +-1.33, z 0.17 .. 5.83 (inset 0.11, 0.06 thick: C22's vestibule numbers, so step 1's EXIT
  closer shoe lands on this exit frame); clear 2.66 x 5.66 m; landings 1.57 m; flight 1 on x 0.21 .. 1.33 down +z, flight 2 on
  x -1.33 .. -0.21 down -z; well 0.42 m; slab at +3.30; seal plane z 1.40 (60 s3, s4, s6.1).
- Walls: CMU in `Stair_BlockWalk` over `Stair_BandWalk` to 1.1 m over the walking line, following both flights and wrapping the landings
  (BSS 120 fig. 2.7.5; 10_directions 2.1), the 12 mm cut-in line on top; built as one mesh per material with planar metre UVs in the
  shell's own frame. **Why new materials:** step 1's Stair_Block / Stair_Band project in world space and carry world-space macro wear,
  so the variant-B move (+3.50 m with the player) would slide the CMU courses half a course (17.5 courses of 0.20 m) and shift the
  tone in the frame of the change; the Walk pair is the same material in mesh UV with no macro wear, so nothing on the walls moves.
- The far-door wall: the far opening (1.00 m) right under the exit opening (1.12 m, C22's south doorway); its corridor thickening
  (z -0.08 .. 0.11, to 3.06 m over the far landing) closes X1's south line on the new floor as C22's JoinNextFloor end wall does, its
  faces take N-prime's paper (`SetFarWallPaper`), its reveal framed on the corridor side in the map's trim.
- Doors: the static shut EXIT leaf on C22's south-hinge frame (Kit_DoorLeaf_StairWide, knuckles, closer, NO REENTRY; shown by
  `ShowExitLeafShut`); the far door hinged on the +x jamb, the landed Kit_DoorLeaf_StairNorth unmirrored (pulled from the stair),
  95 deg into the stair over the far landing (60 s6.6), levers both faces (the stair one moves for the hold pose), closer on the stair
  face, REENTRY / NOT AN EXIT plates; Open / Hold / Close on FrontRoomsShotTimings.Open as C22's north door, the leaf yields at a
  body (交互设计 11-10). Its hinge is named "Door hinge stairwell ..." so the sound layer attaches its door sound as on C22's.
- Colliders (60 s6.3): one ramp per flight on the nosing line (3.30 m at 32 deg, run one going past the last nosing so it meets the
  landing at its level), boxes for both landings (the exit one reaches under the EXIT's line: the doorway has floor), sloped guard boxes
  on the well-side stringers, the 42 in landing guard and the well guard, the barrier, the hose stations and the riser; the walls and
  the shaft floor (far landing) from the shell's boxes. The visible steps carry none.
- Light (safe zone): three Run! B 4 ft wraparounds (on the slab over the exit landing, on the far wall at 2.55 m over the turn landing,
  under the exit landing over the far landing), two soft-shadowed spots 0.6 m apart each (170 / 120 deg, range 5.6 m under the 6 m
  own-lights gate; 60 s6.7's six), one plain spot each on the reduced tier; the twin-heads at both door landings (red pilot = mains);
  all follow only `SetLampLevel` and the camera's distance (off beyond 14 m); no map fixture, so no warn burst reaches them. Two box
  probes (realtime once on desktop, the fixed cube on phones and WebGL). Every inside surface own-lights.
- Signs: the stair ID plates (step 1's FrontRoomsStairSigns, per floor from `SetFloor`: token(k) at the exit landing, token(k + 1) at
  the far landing) and sign 7 at both door landings; the stencil numeral is a hook only (`StencilPainter` + anchors on the hinge side
  of both doors) for 平面视觉.

### 6.2 The kits (Blender, `Tools/Blender/frontrooms_kit/assets/_struct_stair.py` + `structures_stair_*.py`; frames in the module)

| Kit | 1988-91 construction (cited) | Size | LOD0 / LOD1 / LOD2 |
|---|---|---|---|
| Kit_StairFlight_SteelPan x2 | steel pan stair: C10 x 15.3 channel stringers (254 x 66, toes out), 12 ga formed pans with 38 mm concrete fill, the pan's turned lip as the nosing, closed plate risers (01_research 1.1; NAAMM pan detail); UBC 1991 3306(c) rise <= 7 in, run >= 11 in; 3306(b) 44 in | 10 x 175 / 9 x 280, 1.12 m | 4,636 / 704 / 356 |
| Kit_StairLanding_SteelPan x2 | 50 mm fill on a 3 mm pan, C10 header on the flight edge, C6 joists | 2.66 x 1.57 m | 540 / 120 / 36 |
| Kit_StairGuard_Flight x2 | UBC 1991 1712: guard at handrail height along flights (34-38 in, 3306(i)), 1/2 in square pickets closing a 4 in sphere, bottom rail 2 in over the nosing line (6 in triangle); 1-1/4 in NPS top rail (42.2 mm), 1-1/2 in newels; hand-worn bare-steel top | 0.91 m over the nosings | 4,108 / 536 / 72 |
| Kit_StairGuard_Landing_1540 / _420 | UBC 1991 1712: 42 in (1,067 mm) at landings | 1.54 / 0.42 m | 2,848 / 432 / 96; 588 / 84 / 24 |
| Kit_StairRail_Wall x2 | UBC 3306(i) / ADAAG 1991 4.26: grip 1-1/4 to 2 in, 1-1/2 in clear of the wall, ends returned; ADAAG 4.9.4(2) 12 in level at the top, a tread + 12 in at the bottom; G1's bracket and return (P4) | 0.91 m | 8,396 / 2,504 / 864 |
| Kit_StandpipeHoseValve x2 | UBC 1991 3805(c) / NFPA 14-1990 Class I: a 4 in riser, a 2-1/2 in angle hose valve at every floor-level landing, outlet 3-5 ft over the floor; reducing tee, grooved couplings, red handwheel, NST cap and chain | outlet 1.37 m | 9,564 / 2,272 / 788 |
| Kit_StairBarrier_2660 | ADAAG 1991 4.4.2: a cane-detectable barrier where the headroom under the stair drops below 80 in (z 3.72) | 2.66 m wall to wall | 2,304 / 496 / 192 |

The riser runs between the valve kits (C#, 114.3 mm, sleeved through the exit landing and the slab, wall straps); a sprinkler head at
the top of the shaft (NFPA 13-1989).

### 6.3 Materials (`Resources/Surfaces`, FrontRooms/Surface, `_FR_OWN_LIGHTS`, mesh UV, no world macro wear)
`Stair_SteelEnamel` #47443E, `Stair_RailEnamel` #3E3B36, `Stair_RedEnamel` #8E1E17 on main's PaintedMetal A/N/S (colour = target over
the map's mean, the rule of Stair_DoorSteelInside; normal 0.30-0.35 and a roughness floor for the 11-10 09:52 speckle note);
`Stair_RailWorn` #A8A9A4 metallic 0.85; `Stair_ValveBrass` tarnished cast brass (factor .51 / .43 / .29, smoothness .38);
`Stair_PrimerChip` #6A3323; `Stair_BlockWalk` / `Stair_BandWalk` (6.1). Textures +0 MB. No `_Phone` materials: the maps are main's
shared PaintedMetal / Stair_Block maps phones already load for step 1; the phone and WebGL tier is the kits' LODs by distance, three
plain spots, fixed probes and 1 px/mm plates. Generator: `W/structures_assets/stairwell/
tools/make_stair_walk_mats.py`.

### 6.4 Look (the author's own looks, Blender Cycles of LOD0; Unity frames come with the render stage)
`images/stair_walk_kits.jpg` (+ `_fit.txt`, ALL LABELS FIT): five assembled views at 3 m, four heroes at 0.35 m (nosing, guard top,
rail end, hose valve), six kits alone at 3-4.4 m, COST / PERIOD / STATE. Fixed on the way: r1 the nosing chips read as flat orange
rectangles and the valve as new yellow brass; r2 the chips (2-5 cm flakes) read as stickers; r3 = thin bare-steel wear streaks under
the lip's top edge along both walk lines with 1-5 mm primer flecks, tarnished brass; the look-dev's CMU courses run horizontal.

### 6.5 Cost (desktop, one shell)
LOD0 about 117 k tris (new kits 60.2 k; landed kits it places 54.6 k: wraparounds, twin-heads, door leaves and frames, locks, closers);
our estimate was 85-95 k: the wall rails (8.4 k each, G1's brackets 5.8 k) and the hose stations (9.6 k each) are over their plan
lines and kept at hero detail (both are passed within a metre). LOD1 34 k. Textures +0 MB; 8 materials. Lights: desktop 6 soft-shadowed
spots, reduced 3 plain; probes 2. Draws and frame time: measured at the render stage.

### 6.6 Gate, files, next (resume)
- Gate 14:5x on main eb220af8: `W/structures_assets/stairwell/gate` (shell + STAND-IN interface = 关卡设计's 0def9eda + the two agreed
  members), `gate_theirs` (their file verbatim), `gate_harness` (+ harness): FR GATE OK, macOS + iOS 0 errors each.
- Package `W/structures_assets/pkg/stairwell_walkable` (60 files, `GUIDS.txt`); it needs their `IFrontRoomsStairShell.cs` in main
  first. Clone-only harness `W/structures_assets/stairwell/harness/Assets/Editor/StairWalk/FrontRoomsStairWalkHarness.cs`.
- Next (render stage, on AC power, slot order G2-d, STAIR, G3, G4): apply package + their interface + harness in the clone; stills,
  walk (3.2 / 5.3 m/s down, 3.2 up), door, change, light film, reduced; NEW off = today (flag off: the vestibule frames equal main's);
  flash_check of the change and the turn light; drop the DRAFT marks; then the package stage.

### 6.7 Package (stage STAIR package, 2026-11-10 15:1x; the render stage was blocked on power, so no Unity frame yet)
- **Render blocked (15:08):** the MacBook has been on battery since 14:19 (pmset: USB-C unplugged); our Unity runs only on AC, so the
  render stage started no Unity, took no slot and left the clone alone. Everything below is file work and Roslyn; the look is the
  Blender sheet of 6.4 only.
- **`W/apply/stairwell_walkable`** (convention v2, `W/tools/mkapply.py`, 15:14): 59 paths, all new (bases ABSENT), 25 new GUIDs
  (unique, none of main's 4,288), no CR. Step 5 of its script is the land-order lock: it refuses, writing nothing, until
  `Assets/Scripts/FrontRoomsMap/IFrontRoomsStairShell.cs` (关卡设计's) is in main with `IFrontRoomsStairShell`,
  `IFrontRoomsStairShellVisible` and `FrontRoomsStairShellHost.Create`. Dry run on main 15:14: steps 1-4 OK, step 5 REFUSED (by design).
  Rehearsal `W/_rehearsal/stairwell_walkable_151443` (main's metas + their 0def9eda, read only): DRY RUN OK, MANIFEST OK 59, ALREADY APPLIED.
  Their file moved to 548ed75f at 15:17 (S1 in it, the three guard strings unchanged): `gate_theirs` re-run 15:20 on main eb220af8,
  FR GATE OK macOS + iOS 0 errors, 2 overrides.
- **Metas without an import:** `W/structures_assets/stairwell/tools/make_full_kit_metas.py` writes the full importer metas by main's
  `FrontRoomsKitImporter` rule (template = a fresh kit meta of this Unity; `externalObjects` = the sidecar slots with a Surfaces material,
  sorted by name; LOD screen percentages by LOD count) after proving it on five of main's kits (byte-equal). The 8 FBX metas keep the
  author's GUIDs; the guid-only originals are in `W/_partial/stair_pkg_metas_guidonly_20261110_1513`.
- **Gate 15:15-15:16 on main eb220af8 (main_fp ec612c2cdb15, moved since 14:57):** `gate_theirs` (their file verbatim) and `gate`
  (stand-in with S1) FR GATE OK, macOS + iOS 0 errors, 2 overrides each; `gate_harness` OK at 14:58.
- **Land order (agreed with 关卡设计 15:1x):** their `IFrontRoomsStairShell.cs` + host, then `stairwell_walkable`, then their map half
  with `walkableStair` off; our render stage on AC; `walkableStair` on together in the combined test. Contract:
  `W/apply/stairwell_walkable_contract/README.md` (still DRAFT: it drops the mark after the render).

### 6.8 Combined-test rows (the one test at the stopping point, rule 25; flag on in a test profile)
| # | Where | Do | Expect |
|---|---|---|---|
| ST1 | any floor, flag OFF | reach the EXIT, open it | C22's vestibule as today (stairwell_a's dress, its light); no shell (`FrontRoomsStairShell.Alive` 0) |
| ST2 | EXIT, flag ON | open the EXIT, step in | the exit landing in look A: CMU over the tan band, dark pan flight going down +z, picket guard, wall rail, red standpipe + valve by the door, wraparound on the turn wall |
| ST3 | flight 1 + 2 | walk down at walk speed, then run (Shift = slow walk) | no stick, no hop, no fall through; head clears the slab; the feet follow the nosings |
| ST4 | turn landing | stand under the wraparound | steady light, no flicker, no warn burst in the stair (safe zone, own lights only) |
| ST5 | the change | keep walking past flight 2's foot | nothing on the walls slides or pops at the +3.50 move (no black frame unless the map half's seal asks for one) |
| ST6 | far landing | step onto it | the far door opens by itself, silent hold, no USE prompt, the leaf waits at the body and never pushes; the new floor beyond |
| ST7 | far door | walk out, look back | the leaf closes and latches; the corridor face papered as the floor (thickening, no gap at X1's south line) |
| ST8 | iPhone / iPad | ST2-ST6 | same systems (three-platform parity); 3 plain spots, no hitch at the change |
| ST9 | walk back up | turn round on flight 2 before the change | climbs without a stall (the harness checks 3.2 m/s up) |

### 6.9 Render (Unity, 2026-11-10 16:18-16:31)

Clone `W/proj_unlock` = main with both landings (关卡设计's map half 15:55, our `stairwell_walkable` 15:57), synced by a targeted copy
(the 75 landed files, sha1-checked; all 455 main .cs equal), Unity 6000.6.3f1 edit-mode batch, silent, private product name, 0 error CS.
Clone-only harnesses in `W/structures_assets/stairwell/harness/` (map harness on a real map floor: TODAY = C22's vestibule, NEW = the
walkable stair from the factory; walk harness: the shell between plain cells). Renders `W/structures_assets/stairwell/renders/unity/`.

- **NEW off = today:** the map harness on C before the landings and after them (flag off): 0 px over 1/255 in the vestibule at all 8
  cameras, desktop and reduced (`renders/unity/newoff.tsv`).
- **Walk:** at the game's own grounded stick (-1 m/s, `FrontRooms3DGame.cs`) the player is airborne 0.22 s (Walk 3.2) and 0.50 s (Run 5.5)
  at the top of each flight; with -6 m/s every walk passes (0.05 s). Up passes at every stick. Suggestion S4 to 关卡设计 (README 4.7).
- **Guards** hold (4 pushes), **far door** passes 交互设计's rules (silent 1.5 mm hold, no prompt, 95 deg, latch, body yield).
- **Change:** no blackout on desktop; with the camera moved with the shell 0.3-1.3 % of pixels move by more than 2/255 (edges); the film
  shows no pop. A harness artefact was found and fixed by the look: plain-cell lamps of 5 m range passed the 6 m own-lights gate and lit
  the shell's walls through them (map lamps are 10-12 m and are skipped).
- **flash_check** (area rule, worst second): SetLampLevel film 0.0, turn film 2.0, film of the change 4.0 in the stair part (3.5 with the
  stair stick), caused by the turn landing's wraparound on the far end wall in the line of sight down flight 1: a follow-up moves it
  (slab underside or side wall) and re-measures. The far door opening onto the harness's plain lit cell also counts 4.0; the game's
  N-prime is re-measured in the combined test.
- **Look:** look A reads in Unity (CMU + band and its cut-in along the flights, pan treads with the dark lip, picket guards with newels,
  rails on returned G1 brackets, red riser and brass valve, plates); the nosing hero at 0.35 m framed a riser plate and is re-rendered on
  AC (camera fixed). Import changed no landed .meta.
- **Sheets:** `images/stair_walk_then_now.jpg` (PASS), `images/stair_walk_heroes.jpg` (PARTIAL), `images/stair_walk_gate.jpg` (FLAG);
  film `W/structures_assets/stairwell/renders/unity/walk2/stair_walk_change_film.mp4` (silent, 60 fps).
- **Follow-up package (ours):** the turn light's position, the far-door thickening's top from `FarCeiling` (关卡设计's ask), the nosing hero: 6.10.

### 6.10 Follow-up package (staged 2026-11-10 16:54, not landed)

`W/apply/stairwell_walkable_light_farwall.sh` (convention v2, `W/tools/mkapply.py`): one path, `Assets/Scripts/Rendering/Stairwell/
FrontRoomsStairShell.cs` f69ba1cd (main) -> 5eed32cd, its .meta kept; dry run on main OK; fr gate `W/structures_assets/stairwell/gate_fix`
FR GATE OK macOS + iOS 0 errors, 1 override. 关卡设计's interface and files are untouched; the landed package is not rebuilt.
- **The turn landing's light (ours, from 6.9's flash count).** The wraparound leaves the far end wall for the +x side wall (flight 1's
  outer wall) over the turn landing: 2.55 m over the landing as before, its lamp along the landing (z 4.38-5.62), its lens toward the
  well, the two spots 0.6 m apart along the lamp, aimed down and out over the landing and a little toward the far wall, which they wash
  (the 10-22 rule: the wall you walk toward is washed). Walking down flight 1 now shows the fixture's end and the far wall washed from
  the side, where the first build put the whole 1.2 m lens face in the line of sight and left the end wall dark round it. The look of the
  10-22 frames changes there: the light at the end of flight 1 is a raking wash on the end wall, not the lamp face-on. The slab's
  underside was ruled out: 5.05 m over the turn landing, and the stair's spots stay under the 6 m own-lights range. Where the flashes
  came from (my look at the stick -6 film): the worst second held three events at the end of flight 1 (the lamp leaving the top of the
  frame, bright side walls against the dark end wall) and four in the turn on the landing (the harness camera turns at up to 150 deg/s,
  twice the LW0 check's 76); a second window over the limit, 0.0-0.7 s, is the step from the EXIT onto the exit landing (3.5 at S4's
  stick, 4.0 at the game's), where the camera yaws toward flight 1 across the dark end wall and the face-on lamp. Both are the same
  contrast; the AC render films four placements side by side (built: +x wall aimed at the far wall; +x wall aimed at the flights; the -x
  wall; the landed far end wall) and the built one stays only if its stair part counts 3 or fewer.
- **The far-door wall's top (关卡设计's ask a).** `FarWallTopFor(ceiling) = max(ceiling + 0.16, door head + 0.05)`; `BuildFarWall()`
  builds the three boxes with the shell and again whenever `FarCeiling` is set to a new height: the same renderer takes a new mesh
  (N-prime's paper and its `_CeilingHeight` block stay), the same three box colliders are resized. A Standard N-prime gives 3.06 m as
  before, so nothing moves on a Standard floor.
- **Not rendered yet (the Mac on battery since 16:35; our Unity runs on AC only).** On AC: `zsh W/structures_assets/stairwell/tools/
  run_stair_fix_chain.sh` (nosing hero on the landed shell; the follow-up shell and the clone-only variant harness into the clone; the
  film of the change at the game's stick and at S4's, and the turn film, for the new placement and the landed one side by side; stills
  of both; the flash count on the stair part). It is offered for landing only if the stair part counts 3 or fewer.

### 6.11 Package (stage STAIR package, 2026-11-10 17:06-17:1x; the Mac on battery, no Unity)

- **In main, inert:** 关卡设计's map half (15:55, their `IFrontRoomsStairShell.cs` 4efde379 with `FarCeiling` and
  `IFrontRoomsStairShellVisible`) and our `stairwell_walkable` (15:56, 59 paths). `bash W/apply/stairwell_walkable.sh` on main 17:06:
  ALREADY APPLIED (every path holds the payload; the step-5 guards find their file). `walkableStair` stays off until the combined test.
- **Their side since the render:** S4 landed 17:00 (`stair_ground_stick`: `StairStickSpeed = -6f` while grounded with the feet in
  X1-X2 or the start shell, -1 elsewhere; `FrontRooms3DGame.WalkableStair.cs` b33bdd19, `FrontRooms3DGame.cs` 05ce8bb5 line 2494):
  the harness's -6 row (PASS, 0.05 s airborne at Walk and Run) is now the game's stair row. S2 is in (`SetLampLevel` where C22 drives
  its vestibule's level) and the game sets `FarCeiling` from N-prime's zone at every change.
- **The follow-up (6.10) is held:** `W/apply/stairwell_walkable_light_farwall.sh` (shell f69ba1cd -> 5eed32cd): dry run on main 17:06
  OK; fr gate re-run 17:08 on main after S4 (main_fp 9fbdd81bb246): FR GATE OK, macOS + iOS 0 errors, 1 override. It is offered for
  landing only after the AC re-measure counts its stair part at 3 or fewer.
- **Flash, recounted on the render's frames (no new render):** the stair part of the film of the change is over 3 in two windows, not
  one: 0.0-0.7 s (stepping from the EXIT onto the exit landing as the camera yaws toward flight 1) and 1.5-2.2 s (the end of flight 1
  into the turn); 3.5 each at S4's stick, 4.0 at -1. Both come from the same contrast, the dark end wall round the face-on turn wrap
  against the lit side walls, which the follow-up takes away (the lamp on the +x wall, its spots washing the end wall). The harness
  camera turns at up to 150 deg/s (the LW0 check films 76).
- **Static EXIT leaf:** no vision lite. On seed 20261001 TODAY's sealed leaf shows the dead wired lite (the map's EXIT has one), the
  NEW frames the plain static leaf; if a walkable floor's EXIT carries a lite, the static leaf takes the same dead lite
  (stairwell_a's `ExitLiteHole` / `HangExitLite`) in a later follow-up (read in the combined test).
- **Sheets (staged in `images/`, each with `_fit.txt`, ALL LABELS FIT, looked at whole):** `stair_walk_then_now.jpg` PASS (TODAY |
  NEW at the 10-22 cameras on a real map, phone row, COST, CAMERAS); `stair_walk_heroes.jpg` PARTIAL (the 0.35 m nosing re-render
  waits for AC; its tile is the map NEW detail at 1 m, cropped x2); `stair_walk_gate.jpg` FLAG, rebuilt 17:11 (walk with S4 landed,
  the two flash windows, a NEXT tile: what is held and what runs on AC); `stair_walk_kits.jpg` (Blender, 6.4).
- **Combined-test rows (6.8 stays; changed and new rows, flag on in a test profile):**

| # | Where | Do | Expect |
|---|---|---|---|
| ST3 (with S4) | flight 1 + 2 | walk down at Walk, then Run (Shift = slow walk) | no hop at either flight's top (S4's -6 m/s stick), no stick, no fall through; the camera follows the nosings |
| ST10 | flight 1, turn landing | walk down, turn on the landing | no flashing (photosensitive limit 3 in any second): the follow-up's turn light, filmed and counted on AC before it lands |
| ST11 | far landing | let the far door open onto the real N-prime | film it and count (the harness's plain cell counted 4.0); the new floor's lamps round N-prime as the map half holds them |
| ST12 | a floor whose N-prime is not a Standard zone (SeedForStair fallback) | look back at the far door from N-prime | with the follow-up landed: the papered thickening reaches that zone's ceiling, no gap over it |
| ST13 | exit landing, looking back | read the static EXIT leaf | if the map's EXIT has a vision lite, note it (the static leaf has none yet) |
| ST14 | desktop, iPhone, iPad | stand at the exit landing, the turn and the far landing | draws and frame time read in play (the render was an edit-mode batch); desktop 6 soft-shadowed spots, phones 3 plain |

- **To land (docs, the parent; copy from `W/structures_assets/stairwell/to_main/`):** this file (main's 5beb3d10 = lines 1-124 of
  the staged copy) and 8 new image files; sha1s in `W/structures_assets/stairwell/docs_manifest.txt`.
- **Resume on AC (the parent's Unity queue):** `cd W/structures_assets/stairwell && zsh tools/run_stair_fix_chain.sh` (nosing hero on
  the landed shell; the follow-up shell and the clone-only variant harness into the clone; films of the change at the game's stick and
  at S4's, and the turn film, for four placements; stills; the stair-part flash count in `walk3/flash_summary.tsv`); then the heroes
  sheet (`STAIR_NOSING_FIXED=1 STAIR_HEROES_STATUS=PASS`), the gate sheet with walk3's numbers, the follow-up's land decision.

### 6.12 Re-measure on AC (stage STAIR REMEASURE, 2026-11-10 17:51-18:2x)

Clone `W/proj_unlock` synced from main at 17:59 by a targeted copy (no iCloud placeholder read): our follow-up `FrontRoomsStairShell.cs`
5eed32cd (landed 17:17, 6.10), 关卡设计's S4 (`FrontRooms3DGame.WalkableStair.cs` b33bdd19, `FrontRooms3DGame.cs` 05ce8bb5, 17:00) and
the day's LW3 / key I files; all 456 main .cs equal in the clone. Unity 6000.6.3f1 edit-mode batch, silent, private product name,
0 error CS, four jobs 18:04-18:18 (the Mac went on battery at 18:18:15; a fifth job, below, waits for AC). Clone-only harness changes
(`W/structures_assets/stairwell/harness/`, Roslyn on the clone's whole tree 0 errors): the walk uses the game's body (1.75 m) and the
game's own stick rule `s4` (StairGroundStick: `StairStickSpeed`, read from `FrontRooms3DGame` by reflection = -6.0, while the feet are in
X1-X2 or the start area, -1 elsewhere); the far door's hold is held 3 s and watched as the sound layer watches a "Door hinge"
(`FrontRoomsDoorSound`: Quaternion.Angle from shut, MoveStart read by reflection); the map harness asks the real map for a prompt on
the far door; an option holds N-prime's lamp dark until the far door opens and brings it up over 0.6 s (the game's StartLampsNorth);
two more nosing cameras. Renders `renders/unity/walk4` (walk harness) and `renders/unity/remeasure` (map harness).

| Check | Result |
|---|---|
| Film of the change, stair part (0-3.47 s), flash_check area rule, worst second, limit 3 | **3.0 PASS** at the game's S4 stick (3.5 before the follow-up); 2.5 at the old -1 stick (4.0 before). The same frames as the 16:32 film: the camera path equals it to 0.000 m at all 321 frames. Window A (the EXIT onto the exit landing): the face-on lens is gone, 7 -> 1 events; window B (the end of flight 1 into the turn): the far wall is washed, 7 -> 3. The worst second is now 2.30-3.27 s, turning onto flight 2 (the riser and the upper +x corner): the same 6 events as before the follow-up, so not the moved light |
| Film of the change, whole (to 5.35 s) | 4.0 with N-prime lit from the start, 4.5 with N-prime's lamp held dark and brought up over 0.6 s from the open (the game's sequence). Its window, 3.27-4.13 s, is the approach to the far door (the closer, the REENTRY plate, the rescue-area sign and the STAIR A B1 placard crossing the upper middle while the eye turns toward the door) and the dark leaf swinging across the lit opening; the same events as 16:32. Not ours to move in the harness: filmed on the real N-prime in the combined test (ST11) |
| Walk 3.2 / 5.5 m/s down, 3.2 / 5.5 up, the game's S4 | PASS: airborne 0.05 s at most, no stuck, no progress drop, on the far landing at the end. Reference, -1 everywhere: down FAIL 0.22 / 0.50 s (as at 16:32) |
| Guards (4 pushes, 1.5 s at 3.2 m/s) | PASS: exit landing edge 0.10 m, flights stop at x +-0.56, turn landing 0.05 m, drops <= 0.04 m |
| Far door: silent hold | PASS: held 3.0 s, FarDoorMoved 0 and FarDoorLatched 0 (the game's StairFarDoorMoved / Latched come only from these); the hinge reads 0.000 deg to FrontRoomsDoorSound (the 0.088 deg give moves at 0.87 deg/s at most, MoveStart 6 deg/s): no swing loop, no unlatch one-shot. Open 95 deg, latch, one beat each as C22's north door (open Moved 1, shut Moved 1 + Latched 1; the hinge is named "Door hinge stairwell far (walkable)", so the sound layer's door sound takes it); the leaf waits for a body (36 deg) and goes on |
| Far door: no USE prompt | PASS on the real map (seed 20261001, X1 (3, -4)): 28 shell colliders, map Describe words 0, Kind none; 9 aim rays from the far landing at the leaf and lever within the game's Reach 2.4 m hit the shell, 0 words, FrontRoomsInspect hits 0; no FrontRoomsInspectable, AudioSource or FMOD emitter on the shell. Control: the map's own EXIT door, aimed from N, says "E . OPEN DOOR" |
| NEW off = today | 0 px over 1/255 at all 8 cameras on desktop; reduced 0 px in the vestibule, the maze view of the EXIT 2 px at 2/255 (as at 16:27) |
| Change (+3.50 m, the camera moved with the shell) | 1,815-6,347 px of 518,400 over 2/255 (0.35-1.2 %, edges) |
| Turn on the turn landing, 76 deg/s | 2.5 (2.0 before): the pickets against the wall the moved wrap now lights; under 3 |
| SetLampLevel 1-0-1 film | 0.0 |

- **The follow-up holds:** its land condition (the stair part 3 or under) is met on main's code; no further package. 关卡设计's S4 is
  the game's row now.
- **Look (my own, every frame):** the exit landing and flight 1 show the turn wrap edge-on on the +x wall over the turn landing, washing
  the far wall's top (look A's lamp on the wall you walk toward is now its light on that wall, not its lens); the +x wall right under the
  wrap is darker than before (its own light reaches it at a grazing angle): the 0.45 m rail end shows its upper wall dark. The 0.35 m
  nosing re-render with the 16:35 camera shows the tread tops from above and behind, the lip a thin line; two front views added: the
  centre line (0.39 m) and the +x walk line (0.35 m), where the kit wears the lip's face through to bare steel. The fill reads with its
  trowel swirl; the lip, riser and stringers read dark (the stair's dark brown-grey enamel, #47443E, at the game's exposure), and the
  worn streaks read darker than the enamel, not brighter: bare steel (metallic 0.85) shows its probe, and this edit-mode batch probably
  never renders the shell's box probes (the shell renders them once at runtime from its Tick). A harness job that renders each probe
  with a cube camera (`STAIRWALK_PROBES=cube`, gated) waits for AC; until then the worn lips are read in play (ST15).
- **Sheets re-made (`images/`, ALL LABELS FIT, looked at whole):** `stair_walk_gate.jpg` FLAG (the film at its events, windows A and B
  before and after the move at the same frames, the turn, NEW off, walk / flash / next panels; FLAG = the far-door part over 3 in the
  harness, for the combined test), `stair_walk_heroes.jpg` FLAG (the nosing above and on the walk line, the hardware heroes, the 3 m
  views with the moved wrap, phone frames; FLAG = the worn lips read dark here), `stair_walk_then_now.jpg` PASS (its NEW column
  re-rendered: the 16:32 frames showed the wrap on the far wall).
- **Combined-test rows (changes and new; the rest of 6.8 / 6.11 stays):**

| # | Where | Do | Expect |
|---|---|---|---|
| ST10 (measured) | flight 1, turn landing | walk down, turn on the landing | measured on AC in the harness: stair part 3.0, turn 2.5 (limit 3); in play nothing flashes |
| ST11 (sharpened) | far landing | arrive, let the far door open onto the real N-prime, walk out | count it (harness 4.0 lit / 4.5 with the game's lamp rise: the approach to the signed door + the leaf over the opening) |
| ST15 | flights, close | look at the nosings on the walk lines (0.3 m in from each side) | the worn streaks read as bright bare steel against the dark enamel, not as dark marks |
| ST16 | turn landing, +x wall | stand under the turn wrap, look at the wall rail | the wall under the wrap is not a dark band (its scallop, the bounce from the landing) |

- **Resume (Unity, on AC only):** `cd W/structures_assets/stairwell && LABEL=STAIR-remeasure METHOD=FrontRoomsStairWalkHarness.RunBatch
  TAG=stair_rm_e STAIRWALK_OUT=$PWD/renders/unity/walk4 STAIRWALK_DO=stills,reduced STAIRWALK_ONLY=hero_nosing_walk,hero_nosing_front,hero_nosing,hero_rail_end,hero_valve,hero_guard_top,exit_landing,turn_landing
  STAIRWALK_PROBES=cube STAIRWALK_TURNLIGHTS=built STAIRWALK_NONOISE=1 zsh tools/run_stair_unity.sh` (stills prefixed `probecube_`;
  if the worn lips read bright with the probes rendered, the heroes sheet takes them and loses its FLAG).

### 6.13 Probe re-render and the far door's lamp rise (2026-11-11 12:53-13:06, on AC)

Clone `W/proj_unlock` = main for all 457 .cs (its one stale file, `FrontRoomsStructuresAssets.cs`, copied from main at 12:52). Unity 6000.6.3f1 edit-mode batch, silent, private product name, 0 error CS in every job.

- **The heroes with the shell's probes rendered** (`STAIRWALK_PROBES=cube`, 180 s). The harness renders both box probes with `RenderToCubemap` (64 px, HDR) before the stills, because the edit-mode batch never renders them itself.
  - The walk-line nosing's worn streaks now read as bright bare steel against the dark enamel, with red-oxide specks beside them. They read dark on 11-10.
  - 0.08 % of the frame changes, at most 22 / 255: the streaks are small, but their read flips.
  - The phone tier already read bright (its fixed reflection texture) and does not change (0 px).
  - `stair_walk_heroes.jpg` is re-made with these stills (`probecube_*`), and its two walk-line tiles are cropped x1.9 to the lip: the FLAG is cleared, PASS.
  - ST15 holds in the harness. In play the shell renders its probes once, from its Tick.
- **The far door with N-prime's lamp rise** (关卡设计's ask, 11-11). The film of the change with the game's S4 stick; N-prime held dark until `OpenFarDoor`, then up over the rise (`STAIRWALK_NPRIME_RAMP`).
  - Every run hit the same events: seal 0.900, latch 1.917, change 2.233, far door open 3.450, out 4.850 s (321 frames, to 5.35 s).
  - Counted by `W/structures_assets/tools/g2light_flash_all.py` (flash_check.py's area rule, worst second, limit 3).

| rise | whole film | worst window |
|---|---|---|
| 0.6 s (the game's `StartLampsRiseSeconds`; control) | 4.5 | far door (8, 2), as on 11-10 |
| 1.0 s | 4.0 | far door (7, 1), the same count as N-prime lit from the start (11-10) |
| 1.5 s | **3.0 PASS** | the stair part (0, 0), 2.32-3.27 s |
| 2.5 s | **3.0 PASS** | the stair part (0, 0) |

  - From 1.5 s the far-door part is no longer the worst second. Counted alone (3.17-5.35 s) it reads 3.0 at 1.5 and 2.5 s and 4.0 at 1.0 and 0.6 s; this count can read about 0.5 low, because it starts mid-history.
  - Held dark with a slow rise beats lit from the start: the leaf swings over a dark opening, and the rise adds no transition.
  - This fits 关卡设计's option (a), a stair-only rise with its own constant (C22 keeps 0.6 s), at 1.5 s or slower. ST11 is still counted in play on the real N-prime (its door row and the area south of it).
  - Frames: `W/structures_assets/stairwell/renders/unity/ramp/{0.6s,1.0s,1.5s,2.5s}`.
- **ST8:** in the Editor with the handheld tier forced for the switch-on. The device rows go with the consolidated build's test (rule 12; agreed with 关卡设计 11-11).
- **The switch-on:** `walkableStair: 1` in `Assets/Levels/FrontRoomsLevel0.asset` (关卡设计's file), after the stair slice of the combined test on 总控's word.
- **Box projection (LW4):** FrontRooms/Surface declares neither `_REFLECTION_PROBE_BOX_PROJECTION` nor `_REFLECTION_PROBE_BLENDING`, and both URP assets have those flags off. So the shell's two box probes act as plain, unprojected probes today. LW4's A/B includes the stairwell (夸张结构's finding, checked against URP 17.6 on 11-11).

### 6.14 Combined test, our in-play rows (2026-11-11)

The real game, not a harness: the main scene's autopilot (`FrontRoomsMainScenePlaytest.RunBatch -autopilotExit -autopilotWalkableStair
-autopilotBodyDoors -autopilotSeed 20261001`) walks three floors down by the walkable stair in Editor play mode (batch, Unity 6000.6.3f1,
clone `W/proj_unlock` = main for every game and stair file, silent, private product name). 总控's word (relayed by 关卡设计 11-11 13:1x): the
stair's slice of the combined test, the flag on only inside the tests. A clone-only editor hook,
`W/structures_assets/stairwell/harness/Assets/Editor/StairWalk/FrontRoomsStairPlayLook.cs` (idle without `-stairPlayLook`), reads the game's
stair by reflection and asks the game's own capture for frames at fixed beats of every stair; it never moves the player. It also renders
an A/B without post at three shell-relative poses on the last frame before the change and the first two after it, writes a per-frame track
(feet in the shell's frame, the ground gap, the far door, the lamp level, the prompt) and times the player's view at the exit landing, the
turn and the far landing. `-stairPlayHandheld` forces `FrontRoomsHandheld.IPhonePro` from the first frame (ST8: the handheld tier in the
Editor; the device rows go with the consolidated build's test, rule 12).

- **Runs (slot STAIR-play, on AC):** desktop 14:43-14:47 **PASS · ended by exits** (three changes 26-37 ms, every exit check ok);
  handheld 14:47-14:51 ended by exits, its FAIL verdict only from the autopilot's HUD-on-screen check under the forced iPhone profile in a
  640 x 480 batch screen (not the stair). Both with `-autopilotExitTimeout 1500` (the playtest deadline only). Two first runs, 13:43-13:57,
  are kept for stair 1 (`renders/play/desktop_deadline`: first-use shader compiles in batch stalled frames for 12-85 s and the 600 s deadline
  fell at stair 2; `renders/play/handheld_hookfault`: the first hook faulted after stair 2's change). Frames, tracks, logs:
  `W/structures_assets/stairwell/renders/play/desktop`, `handheld`.
- **Timeline (desktop stair 1, game s):** exit landing 19.81, latch 20.75, change 21.05 (0.30 s after the latch, near the foot of flight 1),
  turn 21.15, far landing 22.72 = far door open (the map ready: no hold on any of the six stairs), out 24.24, far door latched 26.04.
- **Sheet:** `images/stair_play_st.jpg` (+ `_fit.txt`, ALL LABELS FIT, looked at whole): **FLAG**.

| # | Result | What I saw (my look at every stair frame; numbers from the track and the A/B) |
|---|---|---|
| ST2 | PASS | Look A on all three stairs, desktop and handheld: CMU over the band with its cut-in, the dark pan flights, picket guards with newels, wall rails on returned brackets, the red riser and brass valve by the door, the rescue-assistance sign and the plates (LEVEL 0, B1, B2, B3 by floor); the turn wrap edge-on on the +x wall with its wash on the end wall (the follow-up's light) |
| ST3 | PASS | At Walk (3.2 m/s; the autopilot does not run, the Run row stays the harness's): 0 frames off the ground in 1,018 desktop and 1,043 handheld tracked frames; the feet 0.084 m over the ramp (the nosing line) on every flight frame, never over 0.15 m; no progress drop, no frame without a move, lowest -3.47 m (the far landing); no clipping in any frame |
| ST4 | PASS | Lamp level 1.000 in every frame of every walk, the shell never hidden; the turn wrap steady in every frame. No warn burst happened during the walks (the Relay parked at the seal), so the isolation itself stays the design's row |
| ST5 | FLAG | The walls never change: the A/B at the player's eye on the last frame before the change and the first after is 0 on the CMU, the next frame again 0 (the noise floor). But (1) kits on map materials step darker in the frame of the change: the turn wrap's end cap -9..-13/255 desktop, -36..-44 handheld, in view at that moment; seen from the turn landing, the twin-heads, hinges and levers on the exit door wall -28..-39 desktop and -16..-21 handheld (mean of the changed pixels), on the far door wall -9..-19; (2) on stair 2 (desktop map) the whole view's grade snaps from green to warm (G-R +6 -> -8, B-R -13 -> -32), stairs 1 and 3 hold one warm grade; (3) the static leaf's lite (ST13). The environment (zone reflection cube, ambient) is logged identical before and after, so (1) is light, not reflection. Faint and desktop only: the tread fill dims 2-8/255 (the old floor's six forced-shadow lamps leave the shadow atlas) |
| ST6 | PASS | The far door opens by itself on arrival (0.00 s; the map round it ready), swings to 95 deg with NOT AN EXIT on its corridor face; the game's prompt is empty in every tracked stair frame; the walker stands outside the sweep (no yield needed: the body yield and the silent hold stay the harness's PASS rows of 6.12); the new floor's corridor lit beyond |
| ST7 | PASS | From N' 0.5 s out the open door shows the stair through N''s paper; at 3 s the leaf is shut and latched (1.78-1.80 s after walking out on every stair); the papered thickening runs round the door to the 2.90 m ceiling, corners clean, no gap at X1's south line (desktop and handheld maps) |
| ST8 look | FLAG | Handheld tier forced in the Editor: 3 unshadowed spots, both probes Custom, no forced exit shadows, the same look A on all three stairs; the change shows ST5's kit step at its strongest here (no forced shadows: every old-floor lamp reaches the kits) |
| ST12 | NOT RUN | Every N' of both runs (six) was Level0 Standard on seed 20261001; FarCeiling 2.90 each time |
| ST13 | FLAG | The map's EXIT carries a wired vision lite (seen from N on every floor). The static leaf has an open lite cut without glass: before the change it frames the map leaf's lite and the lit corridor, after it the dark space over the new floor; a player who looks back sees the corridor go dark at the change |
| ST14 | PASS | Recorded in play, "Editor play mode, not a device": one synchronised render of the player's camera at 1920 x 1080 with the game's post (M3 Max), median of 5, stairs 1 / 2 / 3: desktop exit landing 24.2 / 18.5 / 21.1 ms, turn 17.6 / 15.7 / 15.4, far landing 32.2 / 22.0 / 21.1; handheld 19.2 / 18.7 / 17.9, 14.0 / 11.4 / 11.0, 18.7 / 24.3 / 15.7. Renderers drawn (camera and shadow passes): desktop 1288-1427 / 753-834 / 1400-1605 (tris 218-262 k at the exit, 237-330 k at the far landing); handheld 1036-1209 / 519-627 / 1158-1177. Lights: desktop 6 soft-shadowed spots (+ 6 forced exit-shadow map lamps at the exit), handheld 3 unshadowed; probes desktop 2 Realtime rendered, handheld 2 Custom. UnityStats and the Render profiler counters do not follow an explicit render in a batch play session (the same values with and without it), so draws are read from the drawn renderers |
| ST16 | PASS | The +x wall under the turn wrap: a lit scallop at the top fading to the band, no dark band, on every stair, desktop and handheld |

**Follow-ups (ours, for a package; re-measure with the same hook):**
1. **Own-lights for the kits placed in the shell.** Every shell surface that held still is on `_FR_OWN_LIGHTS` (Stair_Fill, SteelEnamel,
   RailWorn, Block/BlockWalk/BandWalk, RedEnamel, ValveBrass, DoorSteelInside, DoorFrameInside). The parts that step darker use the map's
   shared materials: Painted_Metal, Run_WrapLens, Prop_SteelAlmond (wrap housings, twin-heads), Prop_PlasticBlack, Stair_Hinge,
   Prop_ChromeSatin. The old floor's lamps (10-12 m, shadowless but the six forced ones on desktop) light them through the walls and slabs
   until the change takes the old floor away. Fix: the shell's kit placement swaps those slots to own-lights variants inside the shell (as the
   Inside materials do); the far leaf's and frame's corridor faces stay map-lit.
2. **The stair's own grade.** Stair 2's green comes with B1's grade round N (its EXIT seen from N: G-R +18) and leaves with the old floor.
   Fix to check: a local post volume of the stair's grade on the shell (above the zone volumes, moving with it), so the stair reads the same
   on every floor and the change cannot flip it; the blend at the EXIT and far door keeps the corridors' own grade.
3. **The dead lite** in the static EXIT leaf (stairwell_a's `HangExitLite`, named in 6.11), so its lite never looks through after the change.
- Not ours: the handheld FAIL is the autopilot's HUD-on-screen check under a forced profile in a 640 x 480 batch screen (交互设计, if the check
  should know the forced profile).
- **Resume:** after a fix, `cd W/structures_assets/stairwell && MODES="desktop handheld" EXITTIMEOUT=1500 zsh tools/run_stair_play.sh` (slot,
  hook into the clone, Roslyn on the clone's tree, both runs, files moved to `renders/play/`), then `W/venv/bin/python -B
  tools/stair_play_analyse.py renders/play/desktop renders/play/handheld` (expect the three A/B poses at the noise floor, no grade step) and
  `tools/make_stair_play_sheet.py renders/sheet_tiles_play/stair_play_st_spec.json`.

### 6.15 The in-play fixes: the change's three pops and the approach flash (2026-11-11)

Stage ST FIX of 游戏视觉 (workflow stages of local_a9a1dce2, account B, 15:13-20:58 in four passes). Red's words that bind it: 11-10
11:11:45 "目前先别做平面视觉相关的工作，把额度用在所有3d视觉相关的" (3D only: no lettering), 11-10 12:02:49 "现在就开", 10-22 "这种楼梯间其实是安全区"
(the stair is a safe zone: bright and steady). It folds 6.14's three FLAGs (ST5, ST8 look, ST13) and 关卡设计's ST11 FAIL in play into one
package, measured in the real game as 6.14 was (the main scene's autopilot, `-autopilotExit -autopilotWalkableStair -autopilotBodyDoors`,
Editor batch play in `W/proj_unlock` = main for every game and stair file, silent, private product name, never `-audioCapture`), with
关卡设计's film harness beside our hook (`FrontRoomsStairFilm.cs` d8129ad4 in `Assets/MapCloneOnly/`, clone only, inert without `-stairFilm`:
every frame at a fixed 1/60 s). ST11 is 总控's (11-11 17:3x, under Red's standing word): the stair's own stretch, from the first step down
flight 1 to the far door shut + 0.5 s, desktop and handheld, seed 2554, the same walker, at most 3 flashes in any second; counted with
关卡设计's `count.py` b6e8a8e7 (window '(c) ST11', flash_check.py's own functions, the 1 s before as history); if the worst second sits on a
walker turn (the turn landing at 300 deg/s), it is counted once more with the walker capped at 160 deg/s (`-autopilotTurnRate 160`, the
right stick at full tilt).

**The fixes (package `W/apply/stair_change_seams.sh`, overlay `W/structures_assets/stairwell/overlay_change_seams`):**
1. **Own lights for every kit inside the shell** (ST5 / ST8: the kits stepped darker at the change). `FrontRoomsStairShell.OwnLightsInside`:
   every renderer the shell placed takes the own-lights twin of each map material it still carried; 13 twins
   `Resources/Surfaces/<name>_StairInside.mat` (`tools/make_stair_inside_twins.py`: the source byte for byte with `_FR_OWN_LIGHTS` on,
   `_OwnLights 1`, `_MacroTone 0`, `_MacroDirt 0`: world macro wear would slide on a kit at the +3.50 m move, the walk materials' rule). One
   twin per source, shared by every shell and floor, SRP Batcher-compatible (the same shader); a material without a twin would get one
   runtime copy, logged (none did). Kept map-lit because they face a corridor: N''s paper on the far wall's corridor face, the far door's
   corridor frame (the map's trim), the lever and rose on the far leaf's corridor face. The far leaf's and frame's corridor materials
   (`Stair_DoorSteel`, `Stair_DoorFrame`, which also cover their edges and the frame's throat seen from the stair) take their twins until the
   far door opens and their map materials from `OpenFarDoor` on: until then they face the void under the old floor and then N' with its
   lamps held dark, so the swap cannot be seen. In play 304 of 317 slots are on own lights; left on a shader without the toggle: the dead
   lite's wired pane (FrontRooms/Glass, its look is its probe reflection) - it does not step.
2. **The stair's own grade** (ST5, stair 2: the view snapped green to warm at the change). `FrontRoomsStairShell.BuildGrade`: three local
   volumes of the film look itself (`Resources/Rendering/FrontRoomsPost`, the global volume's profile, which sets every parameter a zone
   grade can set) at priority 1.5 (over the zone grades' 1, whose 2.5 m blend reaches in through the walls and doorways; under the event
   looks 2-3 and the quality override 100, which keep working in the stair): the inside (inner faces, EXIT leaf to far wall, shaft floor to
   slab; blend 0.5 m, which never reaches a corridor through the walls) and one per doorway (blend 1.2 m: walking through a stair door
   blends one space into the other). Children of the shell (they move with it and go with it), BoxCollider triggers on Ignore Raycast with
   no script, so no ray, prompt, seal trigger or body meets them. The camera reads volumes there: `FrontRoomsPostStack.ConfigureCamera` adds
   layer 2 to its volume mask (the scene camera's mask was Default only; nothing else carries a volume on layer 2) - the one line in
   `FrontRoomsPostStack.cs`, named because the volumes need it. The same effects as the global film look on every tier: the handheld path
   gains nothing.
3. **The static EXIT leaf's lite** (ST13: an open cut, corridor then void). `FrontRoomsStairwellDresser.HangDeadExitLite` (with
   `ExitLiteRect`, C22 unchanged): where the map's EXIT carries its rated wired lite, the static leaf's F13 cut takes the same kit, dead,
   both faces in Stair_DoorSteelInside, as the sealed leaf does; where it carries none (lites off: WebGL), a blank of the leaf's steel closes
   the cut (`BlankExitLeafCut`). Nothing is ever seen through it. The NO REENTRY plate moved to 0.5 m from the hinge as on C22's sealed leaf
   (centred on the leaf it overlapped the lite's bead by 3 cm; the open cut had hidden it).
4. **The far landing's and the turn landing's light** (ST11). `FrontRoomsStairShell.FarLight`: the wraparound under the exit landing
   hangs across the landing at z 1.40 (it hung at 0.99, 0.80 m from the door wall), its spots aimed 25 deg toward the flight (they aimed
   straight down), its lens at 0.35 of the other two wraps' (`FarLightZ`, `FarSpotTilt`, `FarLensScale`); the landing's dark underside
   stays as look A has it. On the reduced tier the turn landing's one spot aims a little away from the end wall (`TurnAimZReduced`
   -0.2, about 16 deg; it aimed +0.1, toward it), so its scallop beside the fixture is smaller and softer and the end wall stays washed;
   the desktop tier's two spots keep look A's aim (`TurnAimZ` +0.1): pooled over every film of the stage, the aim away lowered the walk
   from the exit landing to the turn (ST10) on the reduced tier (2.4 on average against 2.9) and raised it on desktop (2.85 against 2.6).
   Sign 7's lit face on the reduced
   tier at half its emission (`RescueReducedScale`; the handheld frame is darker, 关卡设计's attribution of the handheld door part). The exit
   landing's wrap and every lamp's intensity are as they were; only the far wrap moved.

**Calibration on today's code (15:22-15:41; the clone = main after copying 关卡设计's two 15:07 files; our hook and their film in one run,
seed 20261001, all three EXITs stairs):** the two captures do not disturb each other: the film holds the frame clock at 1/60 s
(Time.captureFramerate), so our hook's extra renders (the game's captures, the A/B, the ST14 timings) cost wall time only; every segment's
events fall on the frames of 关卡设计's films (exit landing 1.000, seal 1.467, latch 2.000, change 2.300, far landing 3.983, far door 4.067,
out 5.517, latch 7.300 s) and the approach reads their 4.5. So both ran together from then on. Recounted with count.py b6e8a8e7: '(c) ST11'
desktop 5.0 / 5.0 / 4.5, handheld 4.0 / 3.5 / 4.0; the approach (far landing - 1 s) desktop 4.5 / 4.5 / 4.0, handheld 4.0 / 3.5 / 4.0; the
door part 2.5 / 2.5 / 3.0 and 2.5 / 2.5 / 3.5; ST10 2.5 everywhere in the window (fed 3.0-4.0). On seed 2554 (关卡设计's films B and D,
recounted by them): desktop 4.0 / 4.5, handheld 4.0 / 3.5 / 4.5.

**Fix 4, found in play, one variant per stair** (count.py b6e8a8e7, window reading; `tools/stair_film_parts.py` cuts the stretch into its
parts: descent = flight 1 -> change + 0.5 s, approach = far landing - 1 s -> far landing, door = far landing -> shut + 0.5 s). What the films
show: every event is a full-width edge crossing the 18 block rows one after another while the eye drops 2 m/s with a level camera
(`tools/stair_film_events.py` prints their masks). On the way down flight 2: the exit landing's dark underside and front band, the lens (a
thin bright bar face-on), and the hot band the far spots 0.8 m from the door wall burnt into its top. At the foot of flight 1: the turn
landing's scallop on the end wall and on the +x wall next to the fixture (blocks 0.09 -> 0.41-0.49) entering the middle of the frame at
2.1-2.3 s, right before the walker's 300 deg/s turn sweeps the same scallop through the frame.

| variant (seed 20261001 unless named) | desktop approach | desktop (c) ST11 | handheld approach | handheld (c) ST11 |
|---|---|---|---|---|
| today: the far wrap at z 0.99, spots straight down, lens 1.0 | 4.5 / 4.5 / 4.0 | 5.0 / 5.0 / 4.5 | 4.0 / 3.5 / 4.0 | 4.0 / 3.5 / 4.0 |
| V1-V3: a painted soffit with an up-light; the wrap along the flight / across at z 1.40 | 4.0 / 4.0 / 5.0 | 4.0 / 4.0 / 5.0 | - | - |
| V4-V6: soffit + narrow up-light, the wrap across at z 1.40, spots tilted 15 deg, lens 1.0 / 0.6 / 0.6 | 3.5 / 3.5 / 4.0 | 3.5 / 3.5 / 4.5 | 2.5 / 2.5 / 2.0 | 3.5 / 4.0 / 3.5 |
| V7 / V10 / V11: an even emissive board + across z 1.40 + tilt + lens 0.35 (V10-V11: the turn spots moved 0.3 m back) | 4.5 / 4.0 / 4.5 | 4.5 / 4.0 / 4.5 | 3.0 / 3.0 / 3.5 | 3.0 / 4.5 / 3.5 |
| V12 / **V13** / V14: the board as a 4-strip ramp / **no board** / a lower ramp + lens 0.25 | 5.0 / **3.0** / 3.5 | 4.5 / **3.0** / 3.5 | 3.5 / **2.5** / 3.0 | 4.0 / **3.5** / 4.5 |
| V13 + sign 7 x0.5 (reduced tier), seed 2554 | 3.0 / 3.0 | 3.5 / 3.5 | 2.0 / 3.0 / 2.0 | 3.5 / 4.0 / 4.5 |
| V16 = V13 + the turn spots aimed z -0.2 + sign / V21 = V16 spots straight down / V20 = V16 tilted 8 deg, seed 2554 | 3.0 (V16) / 4.0 (V21) | 3.5 / 4.0 | 2.5 (V16) / 4.0 (V21) / 3.5 (V20) | 3.5 / 4.0 / 3.5 |
| V16 as a baked final, seed 2554 (desktop floors 2 / 3) | 3.0 / 3.0 | 3.5 / 3.0 | - | - |
| V22 = V16 with the far spots tilted 25 deg / V23 = V16 at 0.85 intensity, seed 2554 desktop, each on both floors | 2.0 / 2.0 (V23 3.0 / 2.5) | 3.0 / 3.0 (V23 3.0 / 3.5) | - | - |
| V22 as a baked final, seeds 2554 / 20261001 | 2.0 / 2.0, 2.5 / 2.0 / 2.0 | 3.5 / 3.0, 4.0 / 4.0 / 3.5 | 1.5 / 1.5 / 2.0, 1.5 each | 3.0 / 3.0 / 3.5, 3.5 / 3.5 / 3.0 |
| V24 = V22 with the turn spots at 0.85 on both tiers: not run (the V22 films with the turn landing's seconds dimmed 12 % in the display read the same sum over 11 floors) | - | - | - | - |
| **V25** = V22 with the turn aim by tier (desktop +0.1 = look A's, reduced -0.2 = V22's), the final; seeds 2554 / 20261001 | **2.0 / 2.0, 2.5 / 2.0 / 2.0** | **3.0 / 3.5, 3.5 / 3.5 / 3.0** | 1.5 / 1.5 / 2.0, (= V22) | 3.5 / 2.5 / 3.0, (= V22) |

What a player sees, and why V22: every board put a lit, full-width plane right under the exit landing's dark front band (0.02-0.04), and
the eye swept that edge row by row (desktop events of 19-30 blocks at 3.48-3.65 s); the ramp's strip edges each added one more and read
as bands on the ceiling; and a board at the wall's level inverts the fixture's hierarchy (a glowing ceiling over a grey lens). The
up-lit soffits threw a spotlit circle with dark corners. V13 keeps look A's dark underside and moves only the light: the wrap 0.41 m back
toward the landing's front edge, its spots turned 15 deg toward the flight, so the door wall is washed evenly instead of burnt at its top,
and the lens at 0.35 reads as a soft lit diffuser rather than a white bar; without the tilt (V21) or with 8 deg (V20) the hot band comes
back (approach 3.5-4.0). Moving the turn landing's spots back along the lamp (V10, V11) put the scallop on the +x wall in front of the eye at
the foot of flight 1 (handheld stair 2 4.5) and a turn lens at 0.35 read dead: dropped. Aiming them away from the end wall instead (V16,
z -0.2; the irradiance model: the end wall's peak -40 %, the floor unchanged) takes the foot of flight 1 down on both tiers (handheld 2554
descent 2.0 / 2.0 / 2.5 against V13's 2.5 / 3.0 / 3.5; desktop 2.5 / 3.0 against 3.0 / 3.5) and with it the walker-turn seconds that sat on
it (V13 handheld floors 2-3: 4.0 / 4.5 from 2.12 s). The end wall stays washed (its mean -30 %, the floor and the side walls as before):
ST16's scallop at the top of the +x wall is still there. On desktop floor 2 of seed 2554 V16 still read 3.5: one second at the end of the
turn and down flight 2 where the door frame's dark head, the leaf's top and closer and flight 1's stringer cross the rows against the lit
door and side walls (15-17-block events, at the threshold). Turning the far spots 25 deg toward the flight (V22) takes that light off the
door wall (its middle 0.17 -> 0.10 linear Y) and the approach to 2.0 on both floors; at 0.85 of their intensity (V23) the approach read
3.0 / 2.5 and floor 3's foot of flight 1 3.5. The walker's path in two runs of one floor matches to 0.3 mm, yet such seconds read half a
count apart: the events sit at the area rule's threshold, so a variant is judged across floors. What V22 costs, seen and stated: the door
wall round the far door reads about 40 % darker than V16 (still lit; the door, sign 7 and the ID plate read), the side walls near the eye as
bright; the far landing is quieter, not dark.

Why V25 (pass 4, 20:06-20:58): the turn aim splits by tier. Pooled over every film of the stage (all variants, both seeds), the walk from
the exit landing to the turn (ST10) read 2.61 on average on desktop with the spots aimed toward the end wall (14 floors) and 2.85 aimed
away (13), on the reduced tier 2.9 toward (15) against 2.4 away (9); the foot of flight 1 alone 2.6 / 2.85 and 2.9 / 2.4; the worst second
that starts in the descent (1.6-2.45 s) on desktop 3.12 / 3.15, no difference. Desktop's two shadowed spots aimed toward the end wall leave
one concentrated scallop beside the fixture that the eye passes once; the reduced tier's one unshadowed spot aimed there burns a scallop
into its darker frame that the walker's turn sweeps. So V25 keeps V22's far light and gives the desktop turn landing back look A's aim.
V24 (the turn spots at 0.85 on both tiers) was not run: the V22 films with the turn landing's seconds dimmed 12 % in the display read the
same sum over 11 floors (37.5 against 37.5; desktop 20261001 4.0 / 4.0 / 3.5 -> 3.5 / 4.0 / 3.5, handheld 2554 3.0 / 3.0 / 3.5 -> 3.0 /
4.0 / 3.0): a uniform dim moves threshold events both ways, it does not remove them. The noise behind half a count, measured: V22 ran
twice on desktop 2554 floor 2 with the walker's path equal to 0.4 mm and 0.01 deg and the film's block means within 0.026 linear Y over
the whole segment (mean difference under 0.003), and its walk-out window read 2.5 and 3.5 (5 against 7 onsets of 15-20 blocks, the
threshold 15); the same window read 2.5 with V13, V16 and V25. The five stairs of a run are the same to the millimetre in the shell's
frame; what differs between them is world-hashed surface detail (Stair_Fill's cells) and the post's grain and dither, whose offsets URP
seeds from the frame number (PostProcessUtils.GetRandomOffset2D), which differs between runs at the same film frame.

**Final re-measure in play** (`W/apply/stair_change_seams.sh`'s overlay in the clone, V25, shell 0b0587e2; Roslyn macOS + iOS 0 errors
on the clone's tree; slots STAIR-v9 / STAIR-cap / STAIR-fin 20:17-20:52: seed 2554 desktop and handheld, seed 20261001 desktop, and seed
2554 desktop once more at -autopilotTurnRate 160 for the exception; the reduced tier's scene is V22's line for line, so V22's final runs
(STAIR-fin 19:12-19:44) stand for seed 20261001 handheld and seed 2554 handheld at 160 deg/s; our hook and the film together; frames
`renders/play_v9/<mode>[_seed2554[_t160]]` and `renders/play_fix/handheld[_seed2554_t160]`, films `renders/film/v9_*` and
`renders/film/fix_handheld*`):

| ST11, the stair's own stretch (count.py b6e8a8e7 '(c)', window reading, limit 3) | today | fixed (V25, 300 deg/s) | where the worst second sits | 160 deg/s (the exception) |
|---|---|---|---|---|
| seed 2554 desktop floor 2 | 4.0 | **3.0** | - (V22's final run read 3.5 here, its walk-out; 2.5 in four other runs) | 4.5 |
| seed 2554 desktop floor 3 | 4.5 | 3.5 | the foot of flight 1 and the turn landing's 300 deg/s turn, from 1.98 s (4 of 7 onsets on the turn) | 4.0: the capped turn's sweeps fall in the same second as the foot of flight 1 |
| seed 2554 handheld floor 1 | 4.0 | 3.5 | the walker's turn on the turn landing, from 2.03 s (5 of 7 onsets on it) | **3.0** (V22's capped run, the same scene) |
| seed 2554 handheld floor 2 | 3.5 | **2.5** | - | 3.5 (V22's capped run: a turn in N' after the walk-out) |
| seed 2554 handheld floor 3 | 4.5 | **3.0** | - (V22's run: 3.5 on the turn, 3.0 capped) | 3.0 |
| seed 20261001 desktop floors 1 / 2 / 3 | 5.0 / 5.0 / 4.5 | 3.5 / 3.5 / 3.0 | floor 1 the end of the turn and the top of flight 2 (4 of 7 onsets on the turn) and its walk-out into N'; floor 2 the walk-out (light / passage) | - |
| seed 20261001 handheld floors 1 / 2 / 3 (V22's run, the same scene) | 4.0 / 3.5 / 4.0 | 3.5 / 3.5 / 3.0 | the walker's turn (7 of 7, 5 of 7 onsets on it) | not run |

The parts (V25, seed 2554 | 20261001): the approach down flight 2, the old FAIL, desktop 2.0 / 2.0 | 2.5 / 2.0 / 2.0 (today 4.0-4.5),
handheld 1.5 / 1.5 / 2.0 | 1.5 / 1.5 / 1.5 (today 3.5-4.0); the foot of flight 1 (flight 1 -> change + 0.5 s) desktop 3.0 / 3.5 | 2.5 / 2.5 /
3.0, handheld 2.5 / 2.5 / 2.0 | 2.5 everywhere; the door part desktop 2.5 / 2.5 | 3.5 / 3.5 / 2.5, handheld 3.0 / 2.5 / 2.0 | 2.0 / 3.0 / 3.0;
ST10 desktop 3.0 / 3.5 | 2.5 / 2.5 / 3.0 (today 2.5 / 3.0 and 2.5; V22 2.5 / 3.0 and 3.0 / 3.5 / 3.0), handheld 2.5 everywhere. Over the
five desktop floors V25 sums 16.5 (ST11) and 14.5 (ST10) against V22's 18.0 and 15.0. Grade at the change: G-R -0.1 and B-R -0.2 to -0.5
on desktop (the walk's own frame steps up to 0.4), 0.0-0.2 on handheld; the stair holds one warm grade (G-R -6.8, B-R -27; stair 2's green
N of 6.14 moved to a Level0 corridor on desktop after the map's 17:23 EXIT planner; the green case is handheld floor 2: N G-R +10.8, the
stair -7.5, step 0.0 at the change). Thresholds: into the stair over 16-22 frames, out into N' over 17-19.

| # | Result | What I saw (my look at every stair frame of the final runs; numbers from the hook's A/B and track, the film's count) |
|---|---|---|
| ST5 | PASS | The change shows nothing at the eye: 1-33 px over 2/255 of 1.44 M on every stair of the V25 runs (2 / 1 / 1 desktop 20261001, 18 / 7 desktop 2554, 33 / 3 / 3 handheld 2554: single pixels on the fixture's outline and the tread fill's speckle; the next frame 0; today 152-341 desktop, 1,637-1,845 handheld); the wrap's end cap, the twin-heads, hinges, levers and closers hold their light. The two turn-landing poses keep only the tread fill's speckle (zero-mean, 0.3-0.4 % / 3.8-4.4 % of the pixels over 2/255, the walls 0) and 1-px moves of the closer arms and outlines (they move between any two frames at rest) |
| ST8 look | PASS | The handheld tier forced in the Editor: 3 unshadowed spots, the same clean change (the end cap's step gone: 0-4 px); sign 7 at half emission still reads as a lit sign |
| ST13 | PASS | The static leaf carries the map EXIT's dead wired lite: the same dark pane after the latch and after the change; nothing is ever seen through it; NO REENTRY at 0.5 m from the hinge, clear of the bead |
| ST11 approach desktop | PASS | The approach down flight 2: 2.0 / 2.0 (2554), 2.5 / 2.0 / 2.0 (20261001); today 4.0-4.5. The lens is a soft lit bar near the landing's front edge, the door wall washed without a hot band |
| ST11 approach handheld | PASS | 1.5 / 1.5 / 2.0 (2554), 1.5 each (20261001); today 3.5-4.0 |
| ST11 stretch (official, 2554) | FAIL by 0.5 | Desktop 3.0 / 3.5 (floor 3: the foot of flight 1 and the turn landing's turn; 4.0 at 160 deg/s), handheld 3.5 / 2.5 / 3.0 (floor 1 on the walker's turn, 3.0 at 160 deg/s): the handheld passes with the exception, desktop floor 3 does not; on 20261001 desktop 3.5 / 3.5 / 3.0, handheld 3.5 / 3.5 / 3.0. Every second left over 3 sits at the area threshold (15-20 blocks of 60): two runs of one scene read 2.5 and 3.5 |
| ST11 door windows | FLAG | Desktop 2.5 / 2.5 (2554), 3.5 / 3.5 / 2.5 (20261001); handheld 3.0 / 2.5 / 2.0 (2554), 2.0 / 3.0 / 3.0: the walk-out past the latch-side jamb's dark face and throat into N' (its lamps rising), the walker's turns in N' |
| ST10 | FLAG | Desktop 3.0 / 3.5 (2554), 2.5 / 2.5 / 3.0 (20261001; today 2.5 / 3.0 and 2.5; V22 2.5 / 3.0 and 3.0 / 3.5 / 3.0); handheld 2.5 everywhere: desktop floor 3 of 2554 reads 3.5 with the aim toward the end wall twice (V13, V25), 3.0 aimed away |
| ST2 | PASS | Look A on every stair, both modes, both seeds: CMU over the band, the dark pan flights, picket guards, rails, the red riser and valve, sign 7 and the plates by floor; at the far landing the wrap now hangs nearer the landing's front edge with a soft lens and the door wall is washed evenly (no hot band at its top); at the turn landing the desktop tier keeps look A's scallop beside the fixture, the handheld one a smaller, softer scallop |
| ST3 | PASS | 0 frames off the ground; the feet 0.084 m over the ramp on every flight frame; eye height constant 1.62 m; no progress drop |
| ST4 | PASS | Lamp level 1.000 in every tracked frame of every walk; the shell never hidden |
| ST6 | PASS | The far door opens by itself on arrival (0.00 s) on every floor, swings to 95 deg; no prompt in the stair (the hook's track shows WALK INTO DOOR on one floor per run in N' after the walk-out: the map's start door, as in V22's runs) |
| ST7 | PASS | Latched 1.78 s after walking out on every stair; the papered thickening round the door intact |
| ST16 | PASS | The +x wall under the turn wrap: the lit scallop at the top fading to the band, no dark band, on desktop (look A's aim) and handheld (aimed away) |
| ST12 | NOT RUN | No slot time for a seed search; every N' of the runs (seeds 2554 and 20261001, both modes) was Level0 Standard (FarCeiling 2.90) |
| tread dim | FLAG | Not a shadow resolution (the stair spots keep 1024 in an 8192 atlas before and after the change); the zero-mean speckle on the treads and landings is Stair_Fill's world-cell surface detail and macro wear sampling another place after the +3.50 m move; cure: a mesh-UV walk twin of Stair_Fill (follow-up, changes the treads' look) |

**The faint tread dim (6.14; item 5): not a shadow resolution, left as it is.** The hook logged 18 / 25 / 21 shadowed lights before the
change (the shell's 6, the old floor's forced and near lamps) and 6 after, with the additional atlas at 8192 (tiers 256 / 512 / 1024):
64 tiles of 1024 hold them all, and URP's AdditionalLightsShadowAtlasLayout scales every request by one factor only when they do not fit,
so the stair spots keep 1024 in both states; no light of 6 m or less from outside reaches in. Per-light settings could only feed that one
factor: nothing to set on our spots. What the A/B shows on the treads is a zero-mean speckle on the fill of every tread and landing
(the two turn-landing poses: 0.4 % and 3.3-3.7 % of the pixels over 2/255, the walls 0): Stair_Fill is step 1's world-projected material
with world macro wear and `_FR_DETAIL`, whose surface detail hashes world positions, so after the +3.50 m move it samples another place,
as the walls did before Stair_BlockWalk. The cure is a walk twin of Stair_Fill in mesh UV for the shell's treads and floors (as
Stair_BlockWalk); it changes the treads' look, so it waits for its own look round (follow-up).

**Not ours, seen on the way:** the closer arms are solved again whenever the shell's transform changes (SolveCloser compares the kit root's
world pose), so they move by a pixel between frames even at rest (the A/B noise floor shows it); the handheld run's FAIL verdict is the
autopilot's HUD-on-screen check under a forced iPhone profile in the 640 x 480 batch screen (6.14). The walker's own pace: its 300 deg/s turn
on the turn landing yaws 182 deg in 0.75 s; 关卡设计's flag-off baseline (BUILD_LOG 17:15) reads C22's own north-door passage 3.5 and the maze
walk 4.0-5.0 with this walker, so ST11 is counted on the stair's stretch only, as 总控 set it.

**What is left, and what to try (for the parent and 总控):** with V25 the official stretch reads 3.0 / 3.5 on desktop and 3.5 / 2.5 / 3.0
on handheld, handheld floor 1 3.0 at 160 deg/s (the exception); desktop floor 3's second (the foot of flight 1 and the turn landing's turn)
reads 4.0 at 160 deg/s, because the capped turn's sweeps (the end wall's scallop, the corner, the band) land in the same second as the foot
of flight 1 and split into more onsets: the exception cannot carry it (关卡设计's T160 films read the same way). Every second left over 3, on
both seeds, is an area-rule event train at its threshold (15-20 blocks of the window's 60): one scene and one path read 2.5 and 3.5 in two
runs, and the five stairs of a run, the same to the millimetre in the shell's frame, read 2.5-3.5 in the same second. One run per floor
cannot tell 3.0 from 3.5; a count over several runs per floor, or a fixed grain and dither offset in the film harness (关卡设计's), would.
What would move these seconds by a whole count rather than half: at the turn landing, the fixture higher on the +x wall so the eye never
passes its height on flight 1 (look A's 2.55 m mount: a look change for Red), or one broad soft source in place of two spots 9 cm off the
wall; at the walk-out, the latch-side frame's dark face and throat against N''s rising lamps (the frame's paint, and 关卡设计's rise). The
package's light knobs are spent; the rest is a decision for 总控 (several runs per floor, or the look change).

**Files.** Overlay `W/structures_assets/stairwell/overlay_change_seams/` (= the package's payload, V25). Tools in
`W/structures_assets/stairwell/tools/`: `run_stair_play.sh` (slot, sync, hook, film, overlay, Roslyn on the clone's tree, runs; `RUNS`
mode:seed[:variants[:turn]], `OUTROOT`, `FILMPREFIX`, `COUNTPY`; the overlay back to main at the end), `stair_film_st11.py` (the stretch
and its seconds over 3, walker turn or light), `stair_film_parts.py` (descent / turn / approach / door), `stair_film_events.py` (the event
masks), `stair_film_grade.py`, `stair_film_subwindows.py`, `stair_play_analyse.py`, `stair_fix_final_analyse.sh`, `stair_fix_v9_analyse.sh`
(pass 4), `make_stair_inside_twins.py`, `bake_stair_change_seams.py` (a variant shell to a final without test knobs), `make_change_seams_tiles.py` /
`_spec.py` (PF_D / FF_D / FF2_D ... point it at the final's runs) / `_sheet.py`. Variant shells (f5c164eb V7-V11, 07a3af26 V12-V14,
46432db6 V15-V18), the moved-aside finals (0f69b4ad V13, 0fa94a1f V16, 1048b44f and 8323210d V22, d4f427a0 V24, never run) and the board
material: `W/_partial/stair_fix_variant_overlay/`; the round 7 / 8 / 9 overlays `W/structures_assets/stairwell/overlay_var7`, `overlay_var8`,
`overlay_var9` (shells 416b569e, 76551a26, 0b0587e2). Frames: V25 `renders/play_v9/<mode>[_seed2554[_t160]]`, films `renders/film/v9_*`;
V22 `renders/play_fix/<mode>[_seed2554[_t160]]`, films `renders/film/fix_*` (each film with `count.txt` / `count.json` from count.py
b6e8a8e7, `st11.txt`, `subwindows.txt`); the variant runs `renders/play_var*`, `renders/film/var*`; today's `renders/play_base`,
`renders/film/base_*`. V22's sheet: `W/_partial/stair_change_seams_sheet_v22/`.

**Resume:** `W/apply/stair_change_seams.sh` (V25, a307dce4, dry run OK at 20:39 and 20:59) **landed 2026-11-11 21:06** (the parent: `--apply`,
MANIFEST OK for all 29 paths, FR GATE OK on main before and after, backup `W/backup/stair_change_seams_2026-11-11_210555`). It takes the change's three pops away and halves the approach; the
stair's own stretch reads 2.5-3.5 per floor, at the area threshold, so 关卡设计's switch (walkableStair: 1) waits for 总控's call on the
rows above. To re-measure: `cd W/structures_assets/stairwell && LABEL=STAIR-fix JTAG="ST FIX" SYNC=1 FILM=1 FILMPREFIX=v9_
OVERLAY=$PWD/overlay_change_seams OUTROOT=$PWD/renders/play_v9 EXITTIMEOUT=1800 RUNS="desktop:2554 handheld:2554 desktop:20261001
handheld:20261001" zsh tools/run_stair_play.sh`, then `zsh tools/stair_fix_v9_analyse.sh`.

### 6.16 The far door's evacuation plan (2026-11-11)

**The gap** (关卡设计, 11-10 and again 11-11 15:2x). `FrontRoomsLandingPlacard` looked only for a C22 `FrontRoomsStairwell` in the start
area. With the walkable stair on, every floor from 2 on that starts from the stair hung no BS6 evacuation plan. 6.14's run logged it on all
three stair floors: "no start stairwell on the map; no copy this floor".

**The truth rule.** Checked on the prints `Assets/Resources/Surfaces/Textures/Prop_EvacPlan_A_Landing.png` and `..._LandingPhase0.png`
(4096 x 2048, used as delivered). Both sheets are drawn heads-up for a reader who faces the stair door from the maze:

- the NO REENTRY door is on the plan's top wall;
- YOU ARE HERE sits just right of that door;
- the north arrow points down.

| floor | the reader | right hand | true mount |
|---|---|---|---|
| C22 (today) | in D, facing -z at the stairwell's north door | west | P1 west (`StairDoorPlacardWest`), unchanged |
| walkable stair | in N', facing +z at the shell's far door (it faces -z, turned round) | east | **east of N'**: floor 1's rule turned 180 degrees |

Until 17:23 the map line's planner preferred `FarDoorPlacardWest` (`FrontRoomsExitPlanner.cs` 863-872: N''s west edge Open, a wall on the
north edge of the cell west of N'). That spot is the mirror: there YOU ARE HERE would sit on the wrong side of the door.

**The code** (package `stair_far_placard`, ours: `Assets/Scripts/Rendering/FrontRoomsLandingPlacard.cs` 08ca6f7e -> c9f65d04, `.meta` kept;
nothing of the map's or the game's; the runs carried 0751529d, the same code before a comment update for the planner's 17:23 landing):

- `Hang`: a floor that began on the walkable stair (`map.StartIsStair`) goes to `HangFarDoor`. Every other floor runs the C22 path.
- `StartShell`: the `FrontRoomsStairShell` whose far door has its stair side (X1 and X2) in the start area and its map side (N') outside it.
  This floor's EXIT shell and the shell from two floors back never match. N' is the cell half a cell south of `FarDoorPoint`, X1 the cell
  half a cell north.
- `FarDoorPlacardEast` (public static): our own copy of the edge test, `FarDoorPlacardWest`'s mirror. 关卡设计 landed the same test in the
  planner at 17:23 (`FrontRoomsExitPlanner.FarDoorPlacardEast`, now SeedForStair's preference); the mount keeps its own copy. It holds when N''s
  east edge is Open and the cell east of N' (E) has a wall on its north edge, the stair's own wall line. The mount hangs only where it holds.
  Elsewhere the floor hangs none, with `NoSheetReason = "FarDoorPlacardEast false (east ..., wall over it ...)"` and one log line, as a
  C22 floor does.
- `FarDoorSpot` (public static): `FrontRoomsPlacard.Resolve`'s P1 west, turned 180 degrees about the far door's point:
  - the frame's inner edge on the cell line (half a cell plus half the frame = 1.7334 m, Resolve's P1 offset);
  - its centre at `CentreHeight` 1.56 m;
  - its back on the wall's south face (the line - `WallHalf`), `StationProud` (0.5 mm) off it, facing -z (yaw 180);
  - the glow gated by E's lamp;
  - the keep-clear rect Resolve's, turned: 1.35 .. 2.117 m along, 0.90 m deep on N''s side.
- `Place`: the hang both mounts share (keep-clear, kit and lens, shadows off, glow, print, EXAMINE), moved out of `Hang` unchanged.
- Show, hide and retire: `Update` and `WallStands` read `sideCell`, `openCell` and `acrossCell`. Each chunk builds its cells' east and north
  edges, so at the far door the frame shows while E's chunk (its own north edge, the frame's wall) and N''s chunk (its east edge, the open
  side) stand. It goes when the start area is given back (the shell removed) or when a rebuilt chunk loses the wall. On a C22 floor the three
  cells take today's values (W; W; the cell south of W), so its cells, pose, expressions and log lines are today's.
- One log line per floor: `[Placard] landing LEVEL B1 (floor 2): far door (walkable stair), P1 east (floor 1's P1 west turned 180 deg),
  sheet ..., print ..., door cell ..., glow cell ..., at (...) facing -z`.
- The sheet per floor (full or Phase 0, the LEVEL token, the patches, the EXAMINE transcript) is chosen exactly as before.

**Gate and package.** `fr gate --override` (1 override) on main after the 17:23 landing: FR GATE OK, macOS + iOS 0 errors
(`W/structures_assets/stairwell/logs/gate_far_placard.txt`). `W/apply/stair_far_placard.sh` (mkapply, rebuilt for c9f65d04; the 0751529d
package moved aside into `W/_partial/stair_far_placard_pkg_0751529d/`): DRY RUN OK on base 08ca6f7e (`logs/dryrun_far_placard.txt`).
**Landed 2026-11-11 17:44** by the parent (`--apply`, MANIFEST OK; FR GATE OK on main after 关卡设计's 17:36 landing).

**In play** (slot PLACARD 16:27-16:33 and 17:28-17:36, on AC, clone `W/proj_unlock` = main for every .cs / .shader / .mat, the overlay in,
silent, private product name; Roslyn on the clone's tree macOS + iOS 0 errors). `FrontRoomsMainScenePlaytest.RunBatch -autopilotExit -autopilotWalkableStair
-autopilotBodyDoors -autopilotExitTimeout 1500 -autopilotSeed <seed> -placardLook`: seed 20261064 (220 s), seed 20261015 (265 s), and seed
20261001 without `-autopilotWalkableStair` (the C22 control, 210 s).

- The clone-only hook `W/structures_assets/stairwell/harness/Assets/Editor/PlacardLook/FrontRoomsPlacardLook.cs` stays idle without
  `-placardLook`. It reads the copy on every floor and computes the rule's spot on its own, measures the frame, and asks the game's own capture
  (`AutopilotLookFrom`) for six frames per floor. It never moves the player.
- The seed came from its data-only probe (`-executeMethod FrontRoomsPlacardLook.Probe`). The probe follows the game's chain at tier 1, and
  reproduces seed 20261001's logged floors exactly (floor seeds 1517773225 / -1007941154 / -1781621906, start doors (85,17) / (84,11) /
  (75,16), the EXITs). On that seed the east rule fails on all three stair floors: N'-E Wall, Wall, and Open with E's north edge Open.
- **Seed 20261064 (the planner before 17:23): 3 of 3 stair floors hung a sheet.** The hook's spot matched the copy to 0.000 mm and 0.000 deg
  on every floor.

| floor | N' | edges | copy |
|---|---|---|---|
| B1 (2) | (149,-47) | N'-E Open, E north Wall (west rule too) | sheetA_B1, print base, at (258.2334, 1.5600, 53.9195), glow cell (150,-47) |
| B2 (3) | (148,-44) | N'-E Open, E north Wall | sheetA_B2, print blocks (the LEVEL B2 composite) |
| B3 (4) | (141,-46) | N'-E Open, E north Wall | sheetA_B3, print blocks; E in another zone, its lamp Dead |

What I saw (every frame of the three runs, 54):

- The frame sits right of the far door as the reader in N' faces it. YOU ARE HERE reads true against the door.
- Measured on all three floors:
  - the frame's origin 1.7334 m from the door's centreline, 0.0805 m out, its centre 1.560 m up;
  - flush: the wall face reads 0.0800 m by raycasts on both sides, so the frame stands 0.5 mm proud;
  - bounds 1.5000 .. 1.9668 m along and 1.4031 .. 1.7169 m up;
  - clearances: 0.080 m past the thickening's end (+-1.42 m) and 0.93 m past the corridor trim.
- The far leaf swings into the stair, away from the frame. Nothing touches the trim, the thickening or N''s paper round the door.
- The lens is on and the glow is bound, as on C22 floors.
- Lit by the corridor's lamps on B1 and B2. On B3, E's lamp was Dead (the map's lamp state): the ink glowed (shown 0.78), and the sheet read by
  its glow and N''s spill. On B3 E's wall is another zone's (textured paint, tile floor), so the paper changes 8 cm left of the frame, at the
  thickening's end. That is the map's zone edge, and the same offset as on a C22 floor.
- Show and hide: B1 was hidden at the hang (t 20.96) and shown at 21.06, once E's and N''s chunks stood. B2 and B3 showed at the hang. Each copy
  was retired at the next floor's change. The start area was not given back within the run.
- The run's FAIL verdict is not ours. It is the autopilot's floor-3 station key-take aim check (BS2 / M3), 12 cells from the door, 35 s after
  the frames.

- **Seed 20261015 (the planner after 17:23):** floor 2 began in a C22 stairwell (floor 1's X failed StairCellsFit). Its copy hung P1 west
  at main's spot, D (149,83), at (254.7666, 1.5600, 57.0805), 0.000 mm. Floors 3 and 4 began on the stair, N' (149,90) and (155,99): east
  PASS, the west mirror FAIL on both (the planner now picks for the east wall). **2 of 2 stair floors hung a sheet.** Verdict PASS.

**Coverage.** Under the planner before 17:23 the probe ran 160 run seeds from 20261001 at tier 1, over the floors 2-4 that begin on the stair
(433). The east rule held on 81 (19 %), because SeedForStair preferred `FarDoorPlacardWest`, which held on 430 (99 %). Per run seed: 90 hung
no sheet on floors 2-4, 60 hung one, 9 two, 1 three. 关卡设计's 17:23 landing makes SeedForStair prefer `FarDoorPlacardEast`, the same test as
the mount's. In play after it, 2 of 2 stair floors hung (seed 20261015). The same search found its preferred wall on 99 % of floors. Not
re-probed: the slot was taken.

**The north arrow.** On the sheet it points down. That is true for the C22 reader, who faces -z. On a stair floor the reader faces +z, so it
reads 180 degrees off. The art is used as delivered (Red 11-10, "目前先别做平面视觉相关的工作，把额度用在所有3d视觉相关的"): a later patch
for 平面视觉, noted, not touched.

**C22 unchanged.** Seed 20261001 with the walkable stair off (the shipping case): three C22 floors, D (85,19), (73,18), (68,26).
`StairDoorPlacardWest` PASS on each, and each copy hung P1 west at the spot main's own `FrontRoomsPlacard.Resolve` gives, to 0.000 mm and 0.000
deg. The same glow cells, keep-clear rects and log lines as today; verdict PASS. With the mixed run's floor 2 that makes 4 C22 copies in
play, all equal to main's rule. Their frames match the stair floors': the frame right of the door, at the same height and offset.
Seen and left: on C22 B2 the corner post shows the next zone's paint, 8 cm left of the frame. That is the map's zone edge, today's look.
The hook's `graze` camera stands inside the open C22 north leaf's sweep, so on C22 floors those frames show the leaf. The stair's far leaf
swings into the stair, so its `graze` frames show the wall.

**Incident, fixed.** The clone-only hook was left in the clone (allowed, idle without its flag), and it still called
`FrontRoomsExitPlanner.FarDoorPlacardWest` after 关卡设计 removed it at 17:23. The clone's editor assembly stopped compiling: ST FIX's gate at
17:25 and LW4-PROOF's three jobs at 17:26 failed on it. Fixed at 17:27: the hook now tests the west mirror by hand, and Roslyn on the clone's
tree reads 0 errors since 17:28. A clone-only tool should not call another line's methods.

**Sheet:** `images/stair_far_placard.jpg` (+ `_fit.txt`, 1920 x 3065, ALL LABELS FIT, looked at whole and in parts): **FLAG** for the north
arrow; the mount itself passes. Shot-format key frames: `W/structures_assets/stairwell/renders/placard/key/`. Frames and logs:
`W/structures_assets/stairwell/renders/placard/` (`stair_seed20261064/`, `stair_seed20261015/`, `c22_seed20261001/`, `rule_plan.png`, the
print crops), `logs/placard_probe.tsv` and `.txt`, `logs/unity_placard_*.log`. Tools: `tools/run_placard_play.sh` (slot, sync, hook, overlay, gate, probe, runs, revert),
`tools/placard_probe_stats.py`, `tools/make_far_placard_rule.py`, `tools/make_far_placard_sheet.py` (`renders/placard/sheet_spec.json`).

**Resume:**

- Landed 17:44 (`W/apply/stair_far_placard.sh --apply`, MANIFEST OK). With `walkableStair` off no floor starts on the stair, so only the
  unchanged C22 path runs.
- 平面视觉: the stair floors' north arrow, when the 2D hold lifts.
- Re-measure: `cd W/structures_assets/stairwell && SYNC=1 OVERLAY=$PWD/overlay_far_placard MODES="stair:20261015 c22:20261001" zsh
  tools/run_placard_play.sh`. Add `PROBE="20261001 160" SEED=auto MODES=stair` to probe again (coverage under today's planner).

### 6.17 The turn landing's last half count, with a count that repeats (2026-11-11)

Stage TURN SOFT of 游戏视觉 (workflow wf_44447e03 of local_a9a1dce2, account B, 2026-11-11 21:57 - 11-12 00:4x). Red's words that bind it: 11-10
11:11:45 "目前先别做平面视觉相关的工作，把额度用在所有3d视觉相关的" (3D only), 11-10 12:02:49 "现在就开" (the walkable stair), 10-22 "这种楼梯间其实是安全区"
(a safe zone: bright and steady), and look A at the turn landing (section 1): the bright scallop beside the fixture, the +x wall lit at the top
and fading to the band. The reduced tier and the far landing's light stay exactly as V25 has them (6.15). Result: **no light change tried
passes; nothing to land.** The deterministic numbers below are for 总控's choice between (a) and (b).

**What was over.** 关卡设计's official ST11 re-measure (proj5 = main 21:10, count.py b6e8a8e7 '(c) ST11', seed 2554, 300 deg/s): desktop
3.0 / 3.5, handheld 3.0 / 3.0 / 3.0; at 160 deg/s desktop 3.5 / 3.5. The stair stays off. Desktop floor 3's [2.067, 3.067) holds 7 onsets in
one 10 x 6 window of the lower middle (rows 10-15, cols 15-24): three on the straight walk down flight 1, four in the walker's 300 deg/s
turn. One fewer reads 3.0.

**A count that repeats: URP's QA switch.** URP 17.6 offsets the film grain and the dither by `Random.InitState(Time.frameCount)`
(`PostProcessUtils.GetRandomOffset2D`, which puts the game's random state back) and steps the dither texture every rendered frame
(`PostProcess.GetNextDitherIndex`, `PostProcessUtils.ConfigureDithering`). The same film frame carries another frame count in every run,
so two runs of one scene differ by the grain alone. The scripting define `LWRP_DEBUG_STATIC_POSTFX` ("Used by QA for automated testing")
zeroes both offsets and holds the dither index at 0.
- Where else it acts: STP (`StpUtils`) and the upscaler pass turn motion scaling off; STP's jitter still follows `Time.frameCount`
  (`TemporalAA.CalculateTaaFrameIndex`). The game runs neither on desktop: the camera's antialiasing is None
  (`FrontRoomsPostStack.ConfigureCamera`), the desktop asset draws at render scale 1 with no upscaler, and `FrontRoomsQuality` picks STP
  only on a handheld under 100 % with RESOLUTION AUTO (`SharpIsTemporal`), where a static count would still carry STP's jitter.
- URP's other frame-indexed source is SSAO's blue noise (`SSAOUtils.GetR2Offset`, `AdvanceBlueNoiseIndex`; the game's renderer has SSAO
  on with AOMethod BlueNoise). Both read `UNITY_INCLUDE_TESTS`, which the Editor sets on every assembly (URP runtime's rsp in the clone),
  so in Editor play they are already static. GTAO (its temporal rotation by frame) is not in use.
- How it was set: a Player scripting define in the clone only (`ProjectSettings.asset`, Standalone group = the active target of
  `-buildTarget OSXUniversal`), added by `tools/run_stair_play.sh` with `STATIC=1` after it takes the slot and put back to the clone's
  resting copy before the slot reads FREE, journalled every time (8cccaf3f -> 7119b14f -> 8cccaf3f; 8cccaf3f = main's 9dbc5e1d with the
  private product name, bundle id and Unity's reserialisation, the copy every stage of the line runs with). URP's runtime recompiled with
  `-define:LWRP_DEBUG_STATIC_POSTFX` in its rsp. A measuring switch only: it never goes into a package.
- Proof: the hook's static probe (`-stairStaticProbe`, clone-only hook 7f59ed66): the game's own look capture (AutopilotLookFrom, the
  player's lens and post) at two fixed shell poses (flight 1 at the film's 2.00 s, the turn landing at 2.60 s), twice, two frames apart,
  with the walker on the far landing. Without the define the pairs differ in 274-428 k of 1.44 M pixels by more than 2/255 (max 10-12/255; six normal runs);
  with it they are byte-equal (0 px, max 0) on both floors of all ten static runs (40 pairs).
- Does the count repeat? Two static runs of today's main (s1, s2) read ST11 3.0 / 3.5 both times. On floor 3 the walker's path matched
  within 0.5 mm and 0.23 deg: 26 % of the film's block-frames are bit-equal, the rest differ by 0.0003 on average, and the stretch's
  whole-second counts are the same ([3.0 3.0 1.0 2.0 0.5 1.0]). The walk itself is not bit-equal between runs: at floor 2's start door the
  walker stands in one of two places 3.6 cm apart (mode A: x 292.607; mode B: x 292.571; 4 of 17 runs at 300 deg/s took B), decided before
  the stair (by the walk up to that door; its cause is not traced here), with the define and without it. So the static count repeats for one walk; a count over the
  two walks needs both.

**Today's main (V25), desktop seed 2554, ST11 floors 2 / 3.** Normal: 3.0 / 3.5 in all three runs (ours 20:30 and 22:26, 关卡设计's
21:14, all walk mode A). Static: 3.0 / 3.5 twice (floor 2 once in mode A, once in mode B). At 160 deg/s (static): 3.0 / 4.0 (8 onsets
from 2.150 s, 6 on the capped turn, whose sweeps fall in the same second as flight 1's foot). Floor 3's 3.5 is not grain: its second from
1.983 s holds 7 onsets in 13 different 1 s spans of the windows in both static runs (`tools/stair_turn_soft_margin.py`). **(a) alone (several
runs per floor, or a fixed grain and dither) does not pass today's main.**

**Variants (static, desktop seed 2554, both stair floors; a clone-only variant shell, `overlay_turn_soft` 542161b2 = main 0b0587e2 + one
TESTS ONLY field the hook sets per stair; the desktop turn wrap only, `tools/make_stair_turn_soft.py variant`).**

| variant | ST11 floor 2 / 3 | descent | ST10 | what moves |
|---|---|---|---|---|
| V25 (look A: both spots aim z +.1, inner 120, 9 cm off the wall) | 3.0 / 3.5 (x2) | 2.5-3.0 / 3.5 | 2.5-3.0 / 3.5 | the lit band under the fixture on the +x wall: its edge toward flight 1 crosses rows 5-15 at once as the eye nears it (2.10-2.13 s), then its lower edge three times (2.27-2.33 s), then the turn |
| T1 both spots aim z -.2 (V22's desktop aim) | 3.0 / **2.5** | 2.5 / 2.5 | 2.5 / 2.5 | the band's edge becomes a long ramp; floor 2's worst second moves to the end of the turn and flight 2's top (6 spans at 6 onsets). V22's normal runs (6.15, the same desktop scene) read floor 2 3.0 and 3.5 (its walk-out) |
| T2a inner 90 | 3.5 / 3.5 | 3.0 / 2.5 | 3.0 / 2.5 | a wider penumbra puts mid-tones where the edge was: new seconds on floor 2's descent and floor 3's flight 2 |
| T2b inner 60 | 3.5 / 3.5 | 3.0 / 3.0 | 3.0 / 3.0 | as T2a; floor 2's walk-out 3.5 too |
| T3a 16 cm off the wall (floor 2 in walk mode B) | 3.0 / 3.5 | 3.0 / 3.0 | 3.0 / 3.0 | the wall's hot strip spreads lower: the ramp toward flight 1 steeper (the irradiance model) |
| T4 split aim: the spot nearer flight 1 z -.2, the other +.1 | 3.0 / 3.0 | 2.5 / 3.0 | 2.5 / 3.0 | the band's edge goes; 9 spans of floor 3 still at 6 onsets |
| **T4c** split aim: the spot nearer flight 1 z -.2, the other +.2 | **3.0 / 3.0** | 2.5 / 3.0 | 2.5 / 3.0 | the band's edge goes; 3 spans of floor 3 at 6 onsets; what is left is the scallop's own curved top, the fixture (rows 1-8) and the corner in the turn |

T3b (24 cm) and T3c (one broad spot) were not run: T3a read worse on floor 3 and the irradiance model makes the ramp on the +x wall
steeper still at 24 cm. Every variant kept the change clean (the A/B at the eye 0-7 px over 2/255 of 1.44 M: single outline pixels, the
noise floor), the approach (2.0-2.5) and the door parts (2.5-3.0; T2b 3.5 on floor 2).

**The candidate in normal runs.** T4c, the closest to look A of the static passes, baked without knobs (`overlay_stair_turn_soft`
`FrontRoomsStairShell.cs` 0540a912 = main + `TurnAimZ` .2 for the spot nearer the end wall and `TurnAimZFlight` -.2 for the one nearer
flight 1, desktop only; `tools/make_stair_turn_soft.py split`; fr gate --override: FR GATE OK macOS + iOS, 0 errors), the define off:

| run (the baked T4c, normal) | floor 2's walk | ST11 floor 2 / 3 | floor 2's worst second |
|---|---|---|---|
| N1 00:03 | A | 3.0 / 3.0 | 2.150 s, 6 onsets |
| N2 00:11 | A | 3.0 / 3.0 | 2.150 s, 6 onsets |
| N3 00:16 | B | **3.5** / 3.0 | 2.033 s, 7 onsets in rows 5-10: the +x wall in front of the fixture, now lit by the spot nearer flight 1, crossing as the eye drops (2.07-2.13 s), the scallop's top (2.27), the corner in the turn (2.37, 2.68), the dark corner after it (3.03) |
| N4 00:29 | B | **3.5** / 3.0 | 2.033 s, 7 onsets (the same) |
| N5 00:36 | A | 3.0 / 3.0 | 2.150 s, 6 onsets |
| static, 160 deg/s | B-like (x 292.584) | 3.0 / 3.5 | floor 3: 7 onsets from 2.150 s, 4 on the capped turn (V25 4.0) |

T4c takes floor 3 to 3.0 in every run but moves the over to floor 2 whenever the walk takes mode B: **the bar (three runs, every stretch
<= 3.0) is not met**, so no package was made. With (a) as a rule over several runs, T4c would still read floor 2 3.5 in the runs that take
mode B (2 of 5): not a margin either.

**What a player sees** (my look at every turn-landing frame of the runs: the hook's frames at the walker's poses, which match between runs of
one walk mode, and the static probe's fixed shell poses; the irradiance model `tools/stair_turn_irradiance.py`, URP's spot falloff without
shadows or bounce):
- T4c: the scallop beside the fixture keeps its place and its curved top; its hot core is about a quarter softer (the model: the end wall's
  scallop centre -26 %, its top edge +6 %) and a little broader; seen down flight 1 it is dimmer. The +x wall stays lit at the top and
  fading to the band; its lit top reaches further toward flight 1 (the spot nearer flight 1 washes the wall in front of the fixture). On
  desktop a step from look A, said plainly: the hot core is softer.
- T4: the same with the scallop's top edge a little lower (-20 %).
- T1: a bigger step: the scallop softer and lower, its top edge mostly gone (-82 %), the end wall more evenly lit.
- T2a / T2b: the hot strip under the fixture halves and the scallop's outline blurs (-17 % / -36 % at its centre, the far walls 0 / -23 %).

**For 总控.** (a) with the static define (or several runs per floor) does not pass today's main: floor 3 reads 3.5 in every run, static or
normal. Inside our remit, keeping look A's composition, the best light change (T4c) passes three of five normal runs and fails the two whose
walker takes floor 2's second start; every change tried moves a threshold event rather than removing one. The edge the walk down flight 1
sweeps is the lit wall round the fixture itself, so **(b), the turn landing's fixture above look A's 2.55 m (Red's call: a look change), is
the only margin left**; it was not built or measured here. Sheet: `images/stair_turn_soft.jpg` (+ `_fit.txt`, ALL LABELS FIT, every tile
looked at): look A vs T4c at the same poses, the event masks of floor 3's worst second (V25, T4c) and of floor 2's in walk mode B, the counts.
By a quarter of the whole screen (EA IRIS's default flash area, 6.18) the same films read 1.5 / 1.5 (V25 normal n1 and static s1),
1.0 / 1.0 (V25 static at 160 deg/s) and 1.5 / 1.5 (T4c N3): the half count over is WCAG's 10-degree window alone.

**Files.** Tools in `W/structures_assets/stairwell/tools/`: `run_stair_play.sh` (51cd1b66: `STATIC=1`, `FILMH` = 关卡设计's 1ada1cb4 by
default with the clone's old copy moved aside, a fifth RUNS field for repeated runs), `make_stair_turn_soft.py` (variant / split / bake),
`stair_turn_soft_compare.py` (films: path and block means of two films; probe: the static pairs; table), `stair_turn_soft_margin.py` (onsets
and near misses per span), `stair_turn_soft_analyse.sh`, `stair_turn_soft_look.py`, `stair_turn_irradiance.py`, `make_turn_soft_spec.py`;
the hook `harness/Assets/Editor/StairWalk/FrontRoomsStairPlayLook.cs` 7f59ed66 (790bf9b5 + `-stairStaticProbe`; the old copy in
`W/_partial/stair_turn_soft_before/`). Overlays: `overlay_turn_soft` (the variant shell 542161b2), `overlay_stair_turn_soft` (T4c baked,
0540a912, gated, not packaged). Frames `renders/play_turn_soft/desktop_seed2554_<tag>`, films `renders/film/ts_desktop_seed2554_<tag>`
(tags n1, s1, s2, t160_s, T4, T2a, T1, T4c, T2b, T3a, T4cN1-N5, t160_T4c; each film with count.txt / count.json / st11.txt /
subwindows.txt), analysis `renders/film/ts_analysis.txt`, tiles `renders/sheet_tiles_turn_soft/`. The clone `W/proj_unlock` was left as
main for every game and stair file (the shell 0b0587e2, ProjectSettings 8cccaf3f), with the clone-only hook 7f59ed66 and 关卡设计's film
1ada1cb4 (the BASELINE stage swapped it in at 22:07; d8129ad4 in `W/_partial/stair_film_harness_d8129ad4/`).

**Resume.** Nothing waits on our side. If 总控 picks (b): a variant shell knob for the turn fixture's height (`TurnLightHeight`, today
2.55) on both tiers, then the same static count (`cd W/structures_assets/stairwell && LABEL=TURN-static JTAG="TURN SOFT" STATIC=1 SYNC=1
FILM=1 FILMPREFIX=ts_ OUTROOT=$PWD/renders/play_turn_soft OVERLAY=<overlay> UNITYEXTRA="-stairStaticProbe"
RUNS="desktop:2554:<v,v,v>:-:<label> handheld:2554:<v,v,v>:-:<label>" zsh tools/run_stair_play.sh`), then normal runs that catch both of
floor 2's walk modes (check each film's seg1.csv start x: A 292.607, B 292.571). If 总控 wants T4c with (a) anyway:
`W/venv/bin/python W/tools/mkapply.py stair_turn_soft --src W/structures_assets/stairwell/overlay_stair_turn_soft --why "..."`, then its dry
run (it is gated; the comment in its constant names the counts and would need the mode-B result added).

### 6.18 The maze at a human pace (总控's flag-off baseline)

Stage BASELINE of 游戏视觉 (workflow wf_44447e03-ba2 of local_a9a1dce2, account B, 2026-11-11 21:57-23:08). 总控 asked the photosafety
owner (11-11 17:3x, under Red's standing word) for one human-paced, flag-off baseline walk once the stair fix had landed (it landed 21:06,
6.15). The question: with the walkable stair off (the shipping game, C22 vestibules), does the maze itself flash more than 3 times in a
second at a human pace, a game-wide finding for Red, or did the autopilot walker's 300 deg/s turns make the over-3 seconds of 关卡设计's
baseline (walkable_stair/BUILD_LOG.md, Test stage result 11-11 17:15: desktop door 0.0 / 3.5 / 3.5 / 3.0, walk 3.0 / 4.0 / 4.5 / 0.0;
handheld door 0.5 / 0.0 / 2.5 / 3.0, walk 4.0 / 5.0 / 4.5 / 0.5), a note?

**The runs.** 关卡设计's walk baseline replicated in the clone `W/proj_unlock` with one change, `-autopilotTurnRate 160` (main's Editor-only
walker cap since 17:36; it caps every walker turn, AutoSteerAt included; 160 = `FrontRoomsInput.StickLookRate.x`, the right stick at full
tilt; every capped run logs "AUTOPILOT TURN RATE 160 deg/s - every walker turn capped"). The command is theirs with our paths:
`Unity -batchmode -buildTarget OSXUniversal -projectPath W/proj_unlock -executeMethod FrontRoomsMainScenePlaytest.RunBatch -autopilotExit
-autopilotBodyDoors -autopilotExitTimeout 1800 -autopilotSeed 2554 -autopilotTurnRate 160 -stairFilmWalk <film> -stairFilmWalkFrom opens
[-stairHandheld]`, never `-audioCapture` (`W/structures_assets/stairwell/tools/run_maze_baseline.sh`, slot label BASE-walk, three holds
shared with the TURN SOFT stage). At every slot take: every file under main's Assets equal to the clone's by sha1 (`tools/maze_baseline_sync.py`;
the first take copied the stair fix's 29 paths, the clone had kept main's old copies; ten WorldText `rescue_face` metas keep Unity's
non-overridden platform blocks, as every sync since 11-10), `FrontRoomsLevel0.asset` 11d34761 with no walkableStair line,
`ProjectSettings.asset` the clone's standing copy 8cccaf3f (main's 9dbc5e1d with the private product name, bundle id and Unity's
re-serialization, nothing else), silent (m_DisableAudio 1; "[CloneOnlySilence] FMOD output COREAUDIO -> NOSOUND: OK"), Roslyn macOS +
iOS on the clone's tree 0 errors. The film harness is 关卡设计's `FrontRoomsStairFilm.cs` 1ada1cb4 (their official re-measure's; it adds
`-stairFilmWalk`), installed at the first take with the clone's d8129ad4 moved aside into `W/_partial/stair_film_harness_d8129ad4/`; the
TURN SOFT stage films with the same file.

| run (seed 2554, flag off) | Unity | verdict | rows |
|---|---|---|---|
| desktop, turns capped at 160 | 22:07-22:25 (1065 s) | PASS · ended by exits | AUTOPILOT EXIT 27 ok / 0 FAIL; 0 error CS; 0 'STAIR ·' lines |
| handheld (forced, `-stairHandheld`), 160 | 22:32-22:43 (675 s) | FAIL · ended by exits · HUD off screen (the batch canvas 213 x 160 pt against the handheld layout) only, the same line as 关卡设计's | 27 ok / 0 FAIL; 0 error CS; 0 'STAIR ·' |
| desktop, no cap (300, like for like) | 22:50-22:59 (580 s) | PASS · ended by exits | 27 ok / 0 FAIL; 0 error CS; 0 'STAIR ·'; no turn-rate line (the walker's default) |

The maps are theirs: the floor seeds match on both tiers (desktop -1440829785 / -1045786616 / 998163855, handheld -233220847 / 1793202475 /
727829390, the handheld floor 1 X (21, 10)). The capped walker takes the same route a little later at every corner (desktop floor 2's walk
62.8 s against 61.9 s, floor 3's 52.5 s against 50.4 s).

**The counts** (关卡设计's `count.py` b6e8a8e7, the window reading, area rule, limit 3; door = start door opens -> shut + 0.5 s, walk = shut
+ 1 s -> the feet at N with the floor key; in brackets the separate seconds over 3; floor 4 ends with Play mode, partial):

| desktop floor | 关卡设计 300: door | walk | ours 300: door | walk | ours 160: door | walk |
|---|---|---|---|---|---|---|
| F1 | 0.0 | 3.0 (0) | 0.0 | 3.0 (0) | 0.0 | **4.5 (2)** |
| F2 | 3.5 (1) | 4.0 (8) | 3.0 | 4.0 (7) | 3.0 | **4.5 (11)** |
| F3 | 3.5 (1) | 4.5 (4) | 3.5 (1) | 4.5 (4) | 3.0 | **5.5 (12)** |
| F4 (partial) | 3.0 | 0.0 | 3.0 | 0.0 | 3.0 | 0.0 |
| walk seconds over 3 | | 12 (5.2 a minute) | | 11 (4.7) | | **25 (10.5)** |
| whole seconds over 3 | | 6 of 138 | | 2 of 138 | | 17 of 141 |

| handheld floor | 关卡设计 300: door | walk | ours 160: door | walk |
|---|---|---|---|---|
| F1 | 0.5 | 4.0 (1) | 0.5 | **4.0 (2)** |
| F2 | 0.0 | 5.0 (5) | 0.0 | **5.0 (9)** |
| F3 | 2.5 | 4.5 (9) | 2.0 | **5.0 (10)** |
| F4 (partial) | 3.0 | 0.5 | 3.0 | 0.0 |
| walk seconds over 3 | | 15 (6.5 a minute) | | **21 (8.8)** |
| whole seconds over 3 | | 6 of 137 | | 12 of 142 |

Our own 300 run in the same clone walks 关卡设计's path frame for frame (its segments are 496 / 3918 / 3229 frames, as theirs) and reads
as theirs within half a count (the door passage of floor 2 3.0 against 3.5, a threshold event); the red metrics read 0.0 everywhere.

**What moves in each second over 3.** `tools/maze_baseline_analyse.py` rebuilds every second that count.py names with count.py's own
functions on the same fed slice (its count at the second's first onset checked equal to count.py's, and the window's worst 1 s equal to
its area count) and describes the onsets of its worst 10 x 6 window: the walker's yaw over the second from the film's csv (the share of
frame steps over 30 deg/s, mean and peak deg/s), each onset's yaw and pitch rate, the luminance ratio of every block 3 frames after to 3
frames before (a lamp's dip moves most lit blocks one way by a similar factor, edges moving with the view move a few both ways), and the
event masks drawn on the film's frames (`renders/baseline/tiles/`). `tools/maze_baseline_compare.py` names each second: turn (most onsets
on a walker turn), key take (the turn to the floor key, the look down and back up), lamp (a frame-wide step and the opposite step within
1 s that undoes it), walk (a level walk: the maze's edges moving with it), door (the start door's passage).

| seconds over 3, by kind | turn | key take | turn + look | lamp | walk | door | all |
|---|---|---|---|---|---|---|---|
| desktop, 关卡设计 300 | 3 | 2 | 1 | 1 | 5 | 2 | 14 |
| desktop, ours 300 | 4 | 1 | 1 | 0 | 5 | 1 | 12 |
| desktop, ours 160 | **16** | 3 | 0 | 1 | 5 | 0 | 25 |
| handheld, 关卡设计 300 | 2 | 2 | 3 | 1 | 7 | 0 | 15 |
| handheld, ours 160 | **12** | 3 | 0 | 0 | 6 | 0 | 21 |

- **Turns at the stick's rate.** A turn at 160 deg/s lasts about twice as long as at 300 and keeps the room's edges sweeping through a
  whole second: Level 0's chevron wallpaper, dark wooden doors and frames on lit walls, troffer lenses in the ceiling, the Office's door
  frames and pendants. The area rule merges only consecutive event frames, so a slow front that hovers at the window's 25 % need splits
  into several onsets: at 160, 55 of the 188 desktop onsets in the seconds over 3 (44 of 158 handheld) come 2 frames or less after the one
  before in the same window, against 17 of 101 (24 of 113) at 300. That is why the cap raised the count. Worst: desktop floor 3, 5.5
  from 26.98 s, a Level 0 room with a NOT AN EXIT door and troffers (11 onsets, all on the turn); handheld floor 2, 5.0 from 39.42 s,
  the key take's turn and look at the station's desks (10 onsets, all on the turn).
- **Straight walks.** At 3.15 m/s (the game's Walk is 3.2 m/s), no turn: desktop floor 2 under the Office's lensed-indirect pendants, the
  tube and its lit ceiling glow (a 3.4 x 2.2 m quad) crossing the top third of the view, and the doorway heads, at 29.9-31.6 s and
  51.9-54.3 s in every desktop run (3.5-4.0; the same corridor at the same moment at both turn rates),
  a door passage at 56.9 s (4.0, half its onsets on a turn); handheld floor 3 the Level 0 paper's stripes on a near wall in the wide
  2622 x 1206 view (58.0 s, 4.0; four of its onsets are one front split 2 frames apart) and a wooden door opening in front of the walker
  (32.8 s, 5.0, the floor's worst).
- **A Stutter lamp.** Desktop floor 2 at 31.3 s in 2 of the 3 desktop runs (关卡设计's 300 and our 160; our 300 walked the same frames
  and saw no dip: a lamp's episode time is not fixed by the seed): the Office corridor's pendant in Stutter mode lights both walls; it
  dips the whole frame (the median of the lit blocks) to x0.62 / x0.63 at 300 and x0.77 / x0.52 at 160, about 0.5 s apart (`StutterSlot`
  0.55 s), each back within 0.2 s, while a doorway's outline looms in the same window: 4.0 at 300, 3.5 from 31.28 s at 160 (4.0 from
  31.60 s inside it). One lamp alone stays at the M2 design's 2 flashes a second; the walk's edges in the same window take it over.
- **The key take.** The walker turns to the floor key at the station (at 160 now), looks down at 120 deg/s and back up at 60 deg/s
  (pitch is not under `-autopilotTurnRate`): 3 seconds a run, 3.5-5.0. A walker's move more than a player's.
- **The C22 north-door passage** (the floor's start door, a straight walk out of the lit stairwell, the leaf swinging away): 3.0-3.5 at
  either turn rate on desktop floors 2-4 (3.5 in 3 of the 6 floor 2-3 passages at 300, 3.0 in all 3 at 160; no turn in it, so this is the
  half-count spread of a threshold event between runs), handheld 0.0-3.0: at the limit, over by half a count in a third of the desktop
  passages.

**Verdict: (2), the maze itself counts over 3 at a human pace; the 300 deg/s walker did not make it.** Capping every turn at 160 deg/s
took no complete floor under the limit on either tier: desktop walk 4.5 / 4.5 / 5.5 and handheld 4.0 / 5.0 / 5.0 at 160, against 3.0 /
4.0 / 4.5 and 4.0 / 5.0 / 4.5 at 300; the walk seconds over 3 rose from 12 to 25 (desktop) and 15 to 21 (handheld). Like for like in our
clone the same walk at 300 reads 3.0 / 4.0 / 4.5 (11 seconds over 3), as 关卡设计's: the cap is the only difference, and it made the count
higher, not lower. The seconds that are not turns stay where they were: the straight walks under the Office pendants come back at the same
moments in every desktop run, the Stutter lamp in two of three, and the C22 door passage reads 3.0-3.5 at either rate.

**Sources, where, how often, owners** (one seed, four floors, about 143 s of counted walk a tier: a sample, not the game's rate):

| source | in this seed at 160 (desktop / handheld) | where in the game | owner |
|---|---|---|---|
| turning at the stick's full tilt past high-contrast edges (no light changes: the scene holds still) | 16 / 12 seconds, 3.5-5.5 | every floor: Level 0 rooms and corridors (the chevron wallpaper, wooden doors and frames, troffers), Office rooms (door frames, pendants) | the Level 0 wallpaper: 动画和动态图形模型技术 (wall_material, wallpaper); maze surfaces and door kits: 游戏视觉 (Resources/Surfaces, Scripts/Rendering); the layout: 关卡设计 |
| walking straight under bright fixtures and past door frames and near walls | 5 / 6 seconds, 3.5-5.0 | Office floors (the lensed-indirect pendant ZL_PEND with its additive ceiling glow, Red's O-C pick 10-31); Level 0 corridors on handheld (the wide view's near walls) | the pendant and its glow: 灯具适配 (zone lamps; the kit in `FrontRoomsLampKit.cs`); paper and doors as above |
| a Stutter lamp episode in view | 1 / 0 seconds, 3.5-4.0 (in 2 of 3 desktop and 1 of 2 handheld runs of this seed) | Stutter lamps are 20 % of Auto lamps at every tier (the RELAY 12 cap), each with an episode of 2-3 dips every 5-20 s; Failing lamps 10-12 % | lamp modes and the M2 limiter: 关卡设计 (`FrontRoomsMapWorld`); the odds' caps: 系统设计 (P6); Reduce Flashing: 设置菜单与画质预设 |
| the walker's key take (turn, look down, look up) | 3 / 3 seconds, 3.5-5.0 | one station key a floor | 关卡设计 (the autopilot) |
| the C22 north-door passage | 0 / 0 at 160 (3.0); 3.5 in 3 of 6 desktop passages at 300 | every floor's start | 游戏视觉 (the stairwell, look A; the safe zone, Red 10-22) |

At 160 that is 10.5 (desktop) and 8.8 (handheld) separate seconds over 3 a minute of walking (4.7-5.2 and 6.5 at 300), 17 of 141 and 12 of
142 whole seconds. With the split fronts merged (onsets 2 frames apart as one: a diagnostic only, `flash_check.py` keeps the strict side
so a real 30 Hz flicker is never glued into one) 4 of 25 desktop and 4 of 21 handheld seconds would stay over 3 at 160 (3.5-4.0: a
straight walk under the pendants, turns), 7 of 14 (关卡设计's) and 4 of 12 (ours) desktop and 4 of 15 handheld at 300.

**Options for Red (the parent's ask, via 总控), as a player would feel them, each with its cost; nothing was changed:**

1. **Count light, not the view's motion.** The project's count takes the view's own motion through the still maze out (turns, walking
   past fixed walls and fixtures) and counts what the light does (lamp modes, events, effects). The player sees no change. Cost: a
   criterion for 总控 and Red, a light-only reading in `flash_check.py` and `count.py`, the stair's ST11 counted the same way; WCAG's
   area rule names no exception for camera motion, so a Harding FPA or PEAT pass on these films (RELAY_PURSUIT_REDESIGN's acceptance
   already asks for one before any WebGL or public build) has to back it.
2. **Calm the lamps.** A Stutter dip becomes a slow sag (ramps of 0.25 s or more, about x0.75 deep), or Reduce Flashing starts on (it
   already turns strobes into soft dips); the pendant's ceiling glow gets a softer edge. Lamps still fail, as a breathing dim instead of
   a snap. Cost: 关卡设计's M2 modes and their fixture tests, 灯具适配's glow (Red's O-C pick); it takes out the lamp seconds (1 of 25 here),
   not the motion.
3. **Lower the contrast where the view sweeps.** The Level 0 paper's stripe contrast, the dark wooden doors and frames on lit walls, the
   pendant's glow. A flatter, less striped Level 0 and Office. Cost: look changes on approved surfaces (动画和动态图形模型技术, 游戏视觉,
   灯具适配) and a full re-measure; the events sit at the area threshold (15-20 blocks of 60), so a sweep can still read 3.5.

**For 总控 and the stair (ST11).** At a human pace the shipping maze reads 4.0-5.5 per floor (above); the stair's own stretch reads 3.5 /
3.5 on desktop at 160 (关卡设计's desktop_160, 21:3x). The stair is not the outlier: ST11's limit of 3 is stricter than what the maze around
it meets at the same pace, whichever of (a) or (b) 总控 picks.

**The same films by a quarter of the whole screen (the parent, 2026-11-12 00:4x-00:5x).** `flash_check.py` counts WCAG's area rule: a
concurrent event needs 25 % of a window a third of the frame each way (the 10-degree field). EA's open-source IRIS (BSD-3-Clause; its
`config/appsettings.json` read 11-12: `Luminance.RelativeLuminanceFlashThreshold` 0.1, `RelativeDarkLuminanceThreshold` 0.8,
`FlashDetection.AreaProportion` 0.25 "screen display flashing area"; a failure at more than 3 flashes in any second, an extended failure
at 2-3 flashes a second for `ExtendedFailSeconds` 4 of `ExtendedFailWindow` 5 s; its pattern check `PatternDetectionEnabled` is off by
default) takes the same luminance steps over a quarter of the screen. `W/structures_assets/stairwell/tools/screen_area_reading.py` keeps
every step of FC and count.py b6e8a8e7 (the same transitions on the same fed slices; its WCAG reading is checked equal to every
count.json window it reads) and changes only the window, to the whole frame; `tools/screen_area_extended.py` adds IRIS's extended rule.
These are our block means (30 x 18) read by IRIS's flash rules, not IRIS itself (`renders/baseline/analysis/screen_area.txt`, `.json`,
`screen_area_extended.txt`):

| film (seed 2554, general metric) | WCAG window: walk F1 / F2 / F3 | whole screen: walk F1 / F2 / F3 | door, whole screen | most of the frame changing together |
|---|---|---|---|---|
| maze desktop, turns at 160 | 4.5 / 4.5 / 5.5 | 0.5 / 1.5 / 1.5 | 0.0-1.0 | walks 30-33 %; the C22 door's leaf once a floor 92-93 % |
| maze desktop, 300 (ours) | 3.0 / 4.0 / 4.5 | 0.5 / 2.5 / 3.0 | 0.0-1.0 | walks 34-44 % |
| maze handheld, 160 | 4.0 / 5.0 / 5.0 | 0.5 / 1.0 / 1.5 | 0.0-0.5 | walks 26-32 % |

The stair (ST11, floors 2 / 3, desktop): V25 normal (n1) WCAG 3.0 / 3.5, whole screen 1.5 / 1.5; static (s1) 3.0 / 3.5, 1.5 / 1.5;
static at 160 deg/s 3.0 / 4.0, 1.0 / 1.0; T4c N3 3.5 / 3.0, 1.5 / 1.5; the turn landing's sweep at 2.40 s moves about half the frame at
once at 300 deg/s (35 % at 160), one event. IRIS's extended rule: at most 0.87 s of any 5 s held 2 or more flashes a second (desktop F3
at 300), against 4 s to fail; 0 s at 160 and on the stair. So by the area EA's tool applies by default, the shipping maze (worst 3.0, at
the limit, desktop at 300 deg/s; a mouse turns faster, and the share grows with the turn rate) and the walkable stair (1.0-1.5) both pass;
only WCAG's 10-degree window counts the view's sweeps. A quarter of the screen is a larger patch of the eye on a phone held close or a
monitor at arm's length than WCAG's web rule allows: it is the more lenient rule. The choice is Red's: the parent put it to him in its
chat on 11-12 (A: count by the whole screen's area, the per-lamp tests and Reduce Flashing unchanged, the window count kept as a warning
in every report; B: keep the window rule, so (b) at the stair and options 2-3 above for the maze).

**Files.** Sheet `images/maze_baseline.jpg` (+ `_fit.txt`, ALL LABELS FIT, looked at whole and tile by tile; its source
`W/structures_assets/stairwell/renders/baseline/maze_baseline.jpg`). Films (count.py's `count.txt` / `count.json` in each): `renders/baseline/film/walk_desktop_t160`, `walk_handheld_t160`,
`walk_desktop_t300`; the autopilot's frames and report.json: `renders/baseline/report_walk_*`; logs `logs/baseline/unity_walk_*.log`,
`run_hold1-3.txt`; analyses `renders/baseline/analysis/` (theirs_* read 关卡设计's films in place, read only); event-mask tiles
`renders/baseline/tiles/`. Tools in `tools/`: `run_maze_baseline.sh`, `maze_baseline_sync.py`, `maze_baseline_analyse.py`,
`maze_baseline_compare.py`, `make_maze_baseline_tables.py`, `make_maze_baseline_tiles.py`, `make_maze_baseline_spec.py`,
`make_maze_baseline_sheet.py`.

**Resume.** Nothing to land. A re-count of the same films: `cd W/structures_assets/stairwell && /usr/bin/python3 -B tools/maze_baseline_analyse.py
renders/baseline/film/<film> --json renders/baseline/analysis/ours_<film>.json` then `tools/maze_baseline_compare.py --run ...`; new runs:
`LABEL=BASE-walk JTAG=BASELINE RUNS="desktop:160 handheld:160 desktop:-" zsh tools/run_maze_baseline.sh` (slot, sync, harness, gate, runs,
count). Another seed is a question of `SEED=`.

### 6.19 The flash rule Red chose: a quarter of the whole screen (2026-11-12)

This is stage FLASH-A of 游戏视觉 (workflow wf_f8584299-e15 of local_a9a1dce2, account B), run 2026-11-12 from 09:59 to 10:46.
It ran no Unity and made no renders. Every number below is read from films and count.json files that already exist.

#### Red's decision

Red, in 游戏视觉's chat, 2026-11-12 09:54:12 PST (plain user turn): "全部按推荐". This was the button answer to
'两件待定的事都按推荐做吗？'.

One of the two items was §6.18's flash criterion. The recommendation put to Red was A:

- Count a flash only when it covers a quarter of the WHOLE screen's area. This is the broadcast rule: ITU-R BT.1702 and
  Ofcom, Harding FPA, and EA IRIS's default AreaProportion of 0.25.
- The per-lamp tests and Reduce Flashing stay as they are.
- The window reading stays as a warning. That is WCAG 2.3.1's 10-degree field, which `flash_check.py` used as its general
  rule after Red's pick of 2026-11-04, "用我们自己的检查".

A is therefore the rule.

总控 restated ST11 on it, 2026-11-12 ~10:0x (a peer's words, quoted):

> "the same stretch (flight 1 → far door shut + 0.5 s), desktop + handheld, seed 2554, the same walker. The bar is an
> absolute <= 3 per second, where a flash counts when it covers a quarter of the whole frame, counted by count.py's
> whole-screen reading (your drop-in). The 10-degree window reading is reported as a warning only. The b1/b2
> turn-landing look ask is withdrawn: look A stays."

#### What counts now

Only the area changes. Everything else is as before:

- The image is cut into 30 x 18 blocks of the displayed picture in linear light.
- A general transition is a change of at least 0.1 in relative luminance from the last extreme, with the darker side
  under 0.8.
- A red transition is WCAG 2.2's u'v' step to or from a saturated red, or a step in the older (R - G - B) x 320 metric.
- A flash is a pair of opposing transitions. The limit is 3 flashes in any 1 s.

The area rule is new. A frame is a concurrent event when one block transitions on it and at least 25 % of ALL the frame's
blocks transition within one frame of it. That is 135 of 540 blocks.

- Event frames on consecutive frames make one event. 11-11's strict side stays: a gap of one frame starts a new event.
- The broadcast texts say "more than a quarter". This count starts at exactly a quarter: 135 blocks fail, 134 pass.
- The window reading (25 % of any window a third of the frame each way) is printed beside the count. It is marked
  WARNING when it is over 3, and it never fails anything.
- IRIS's extended failure (2-3 flashes a second for 4 s of any 5 s) is not part of the rule. §6.18's
  `screen_area_extended.txt` found at most 0.87 s of any 5 s on these films.

#### What stays

- The per-lamp tests:
  - 关卡设计's `FrontRoomsFixtureTickTests` and the M2 limiter in `FrontRoomsMapWorld`
  - our `FrontRoomsRunRigTests` R2 / R11
  - the per-lamp limiter of the structures lamp modes
- Reduce Flashing.
- The limit of 3 and the transition rules.
- The window reading, as a warning in every report. Both `flash_check.py` and the drop-in `count.py` print it.

#### The tool

The file is `Tools/lookdev/flash_check.py` (ours). It is staged in `W/structures_assets/kits/flash_screen/stage`:
base cb555f94, new 449c6631. The `fr land` dry run said "FR LAND DRYRUN OK"; there is no code in it, so no gate is
needed.

What it adds:

- New functions `screen_counts`, `screen_onsets`, `screen_events`, `screen_peak` and `readings`.
- A `--rule screen|window` switch, screen by default.
- The verdict and the exit code follow the screen reading.
- The window reading (marked WARNING when over 3) and the per-block count are printed beside it.
- The docstring states the rule, its sources, Red's words and the place they were said.

What keeps working:

- Every older function is unchanged byte for byte. `check()` still returns (window, per block), and `area_events` still
  returns the window count.
- Its importers keep working:
  - 关卡设计's `count.py` b6e8a8e7, `attrib.py` and `blocks.py`
  - our W tools, which use `check`, `lin`, `Y`, `transitions_general`, `LIMIT`, `area_events` and `max_per_second`
  - `ll_media.py`, which loads it by runpy and uses `load_film`, `check` and the three transition functions
- The parsers of its printed output read the new output:
  - `tools/lw4ab/lw4ab_stair_flash.py`'s regex `general\s+([0-9.]+) flashes.*?per block ([0-9.]+)`. It now reads the
    screen number.
  - `g1r_films.sh` / `g1x_films.sh`'s `grep -i PASS|FAIL`, and the sheets that check for "exit 0".

**Proof.** Everything ran with python -B; outputs are in `W/structures_assets/kits/flash_screen/`.

**(a) On every film the model has read** (`proof/tool_proof.txt`). That is 10 films: our seven in
`renders/baseline/analysis/screen_area.json` (three maze walks, four stair films) and 关卡设计's three re-measure films.
Across 84 windows and 27 whole segments:

- The new screen reading equals `screen_area_reading.py`'s whole-screen number, and so do its worst second and its peak
  share.
- The new window warning equals the old general reading: main's cb555f94 `area_events`, the model's WCAG reading and
  count.json, metric by metric.

All equal.

**(b) Synthetic films** (`cases/`: `make_cases.py`, then `prove_cases.py` writes `result.txt`). Nine films, each a 60 fps
capture; three are also lossless MP4s, to test the `--blocks` form.

| case | screen rule | window warning |
|---|---|---|
| full frame, 4 Hz | FAIL (4.0; 4.5 as MP4) | FAIL |
| one window-sized patch (10 x 6 blocks, 11 %), 4 Hz | PASS (0.0) | 4.0, WARNING |
| 30 % patch, 4 Hz | FAIL | FAIL |
| full frame, 2 Hz | PASS (2.0) | PASS |
| red on 40 % of the frame, 4 Hz | FAIL (4.0), as the old tool | FAIL |
| red on 40 % of the frame, 2.5 Hz | PASS (3.0), as the old tool | PASS |
| red patch, 11 %, 4 Hz | PASS | FAIL |
| 25.0 % patch (135 blocks) | FAIL | FAIL |
| 24.8 % patch (134 blocks) | PASS | FAIL |
| a real stair segment (ts n1 seg2) | 1.5 | 3.5, the old tool's 3.5 |

In every case the new window reading and its verdict equal the old tool's.

**(c) The command lines the docs show** both run in (b): `<capture.bin> --json <capture.json>` and
`<film.mp4> --blocks 30x18`.

#### The drop-in for 关卡设计

It lives in `W/structures_assets/stairwell/tools/count_screen_dropin/`, with a `README.md`. `count_screen.patch` applies to
`count.py` b6e8a8e7: `patch -p1` gives da1cb0ae, and `make_dropin.py` rebuilds it.

What it changes:

- Every reading also carries the screen reading, from FC.screen_onsets / screen_events: the count, the worst second, the
  seconds over the limit and the peak share.
- Every verdict and the exit code follow the screen reading. `--rule window` brings back b6e8a8e7's verdicts.
- The 10-degree reading keeps its keys. It is printed as area*, with `areaVerdict` as a warning.
- The summary lines keep their heads and the "; over 3 in N separate s, N of N whole s" clause, so the journals' grep and
  sed still work.
- `FR_FLASH_LOOKDEV` points at another Tools/lookdev until proj5 has the new `flash_check.py`. Without one, the script
  stops with exit 2.

How it was proved: on a patched copy, with every output under W, run on a symlink mirror of 52 films. These are all our
stair films with counts and three maze walks, plus 关卡设计's re-measure, baseline and combined films. Across 492 windows:

- The 10-degree numbers equal b6e8a8e7's, key by key.
- The screen numbers equal `screen_area_reading.py`'s: the count, the worst second and the peak share.
- The self-test passes, including a new window-sized patch case (screen 0.0, area* 4.5).

#### The stair rows under A

Every cell: screen [window], general metric, count.py's window reading (the 1 s before as history). screen = a quarter of the whole
frame (the rule); [window] = WCAG's 10-degree window (b6e8a8e7's count, a warning). The red metrics read 0.0 in every film below.

**Table 1. The official ST11 films (关卡设计's re-measure 11-11 21:14-21:44, proj5 = main 21:10, harness 1ada1cb4, seed 2554).**

| run | floors | (c) ST11 | worst second by screen | walk mode (floor 2 start x) | (b) ST10 | (c0) far-1s | descent | turn | approach | door |
|---|---|---|---|---|---|---|---|---|---|---|
| desktop, 300 deg/s | 2 / 3 | **1.5 [3.0] / 1.5 [3.5]** | from 2.367 s / 2.383 s | A (x 292.6072) | 1.0 [3.0] / 1.5 [3.5] | 1.0 [2.5] / 0.0 [2.5] | 1.0 [3.0] / 1.5 [3.5] | 1.0 [1.0] / 1.0 [1.5] | 0.0 [2.0] / 0.0 [2.0] | 1.0 [2.5] / 0.0 [2.5] |
| handheld, 300 deg/s | 1 / 2 / 3 | **1.5 [3.0] / 1.5 [3.0] / 1.0 [3.0]** | from 6.300 s / 6.350 s / 2.383 s | - | 0.5 [2.5] / 0.5 [2.5] / 0.5 [2.5] | 1.5 [3.0] / 1.5 [2.5] / 1.0 [2.0] | 0.5 [2.5] / 0.5 [2.5] / 0.5 [2.0] | 0.5 [1.0] / 0.5 [1.0] / 0.5 [1.5] | 0.0 [1.5] / 0.0 [1.5] / 0.0 [2.0] | 2.0 [3.0] / 1.5 [2.5] / 1.0 [2.0] |
| desktop, 160 deg/s | 2 / 3 | **1.0 [3.5] / 1.0 [3.5]** | from 2.417 s / 2.417 s | B-like (x 292.5855) | 0.5 [3.0] / 0.5 [3.0] | 0.0 [2.5] / 0.0 [3.0] | 0.5 [3.0] / 0.5 [3.0] | 1.0 [2.5] / 1.0 [3.0] | 0.0 [1.5] / 0.0 [1.5] | 0.0 [2.5] / 0.0 [3.0] |

**Table 2. 6.15's in-play rows (ST11, ST10, far-1s and the parts), today, V22 and V25.**

| film | scene | floors | (c) ST11 | (b) ST10 | (c0) far-1s | approach | door |
|---|---|---|---|---|---|---|---|
| L_combined_B | today (before the fix), seed 2554 desktop (关卡设计's film B) | 2 / 3 | 1.5 [4.0] / 1.5 [4.5] | 1.0 [3.0] / 1.5 [3.0] | 1.0 [4.5] / 1.0 [4.5] | 0.0 [4.5] / 0.0 [4.5] | 1.0 [2.5] / 1.5 [2.5] |
| L_combined_D | today, seed 2554 handheld (关卡设计's film D) | 1 / 2 / 3 | 1.5 [4.0] / 1.5 [3.5] / 1.5 [4.5] | 0.5 [2.5] / 1.0 [3.0] / 1.0 [3.0] | 1.5 [3.5] / 0.5 [3.5] / 0.5 [4.0] | 0.0 [3.5] / 0.0 [3.5] / 0.0 [4.0] | 2.0 [3.5] / 0.5 [2.5] / 0.5 [3.5] |
| base_desktop | today, seed 20261001 desktop | 1 / 2 / 3 | 1.5 [5.0] / 1.5 [5.0] / 1.5 [4.5] | 1.0 [2.5] / 1.0 [2.5] / 1.0 [2.5] | 1.0 [5.0] / 1.0 [5.0] / 1.5 [4.5] | 0.0 [4.5] / 0.0 [4.5] / 0.0 [4.0] | 1.0 [2.5] / 1.0 [2.5] / 1.5 [3.0] |
| base_handheld | today, seed 20261001 handheld | 1 / 2 / 3 | 1.0 [4.0] / 1.0 [3.5] / 1.5 [4.0] | 0.5 [3.0] / 0.5 [2.5] / 1.0 [2.5] | 0.5 [4.0] / 0.5 [3.5] / 0.5 [4.0] | 0.0 [4.0] / 0.0 [3.5] / 0.0 [4.0] | 0.5 [2.5] / 0.5 [2.5] / 0.5 [3.5] |
| fix_desktop_seed2554 | V22 final, seed 2554 desktop | 2 / 3 | 1.5 [3.5] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [3.0] | 1.0 [3.5] / 0.0 [2.5] | 0.0 [2.0] / 0.0 [2.0] | 0.5 [3.5] / 0.0 [2.5] |
| fix_handheld_seed2554 | V22 final, seed 2554 handheld (= V25's reduced tier) | 1 / 2 / 3 | 1.5 [3.0] / 1.5 [3.0] / 1.0 [3.5] | 0.5 [2.5] / 0.5 [2.5] / 0.5 [2.5] | 1.5 [3.0] / 1.5 [2.5] / 1.0 [2.0] | 0.0 [1.5] / 0.0 [1.5] / 0.0 [2.0] | 2.0 [3.0] / 1.5 [2.5] / 1.0 [2.0] |
| fix_handheld_seed2554_t160 | V22 final, seed 2554 handheld at 160 deg/s | 1 / 2 / 3 | 1.5 [3.0] / 0.5 [3.5] / 1.0 [3.0] | 0.5 [2.0] / 0.5 [2.5] / 1.0 [2.5] | 1.5 [3.0] / 0.0 [3.5] / 0.0 [2.0] | 0.0 [1.5] / 0.0 [1.5] / 0.0 [1.5] | 1.5 [3.0] / 0.0 [3.5] / 0.0 [2.0] |
| fix_desktop | V22 final, seed 20261001 desktop | 1 / 2 / 3 | 1.5 [4.0] / 1.5 [4.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.5] / 1.0 [3.0] | 1.0 [3.5] / 1.0 [3.0] / 1.0 [2.5] | 0.0 [2.5] / 0.0 [2.0] / 0.0 [2.0] | 1.0 [3.5] / 1.0 [3.0] / 1.0 [2.5] |
| fix_handheld | V22 final, seed 20261001 handheld (= V25's reduced tier) | 1 / 2 / 3 | 1.0 [3.5] / 1.0 [3.5] / 1.0 [3.0] | 0.5 [2.5] / 0.5 [2.5] / 0.5 [2.5] | 0.5 [2.0] / 0.5 [3.0] / 0.5 [3.0] | 0.0 [1.5] / 0.0 [1.5] / 0.0 [1.5] | 0.5 [2.0] / 0.5 [3.0] / 0.5 [3.0] |
| v9_desktop_seed2554 | **V25 (main), seed 2554 desktop** | 2 / 3 | 1.5 [3.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.5] | 1.0 [2.5] / 0.0 [2.5] | 0.0 [2.0] / 0.0 [2.0] | 1.0 [2.5] / 0.0 [2.5] |
| v9_handheld_seed2554 | **V25 (main), seed 2554 handheld** | 1 / 2 / 3 | 1.5 [3.5] / 1.5 [2.5] / 1.0 [3.0] | 0.5 [2.5] / 0.5 [2.5] / 0.5 [2.5] | 1.5 [3.0] / 1.5 [2.5] / 1.0 [2.0] | 0.0 [1.5] / 0.0 [1.5] / 0.0 [2.0] | 2.0 [3.0] / 1.5 [2.5] / 1.0 [2.0] |
| v9_desktop_seed2554_t160 | V25, seed 2554 desktop at 160 deg/s | 2 / 3 | 1.0 [4.5] / 1.0 [4.0] | 0.5 [3.5] / 0.5 [3.5] | 0.5 [3.0] / 0.0 [3.0] | 0.0 [2.0] / 0.0 [1.5] | 0.5 [3.0] / 0.0 [3.0] |
| v9_desktop | V25, seed 20261001 desktop | 1 / 2 / 3 | 1.5 [3.5] / 1.5 [3.5] / 1.5 [3.0] | 1.5 [2.5] / 1.0 [2.5] / 1.5 [3.0] | 1.0 [3.5] / 1.0 [3.5] / 1.0 [2.5] | 0.0 [2.5] / 0.0 [2.0] / 0.0 [2.0] | 1.0 [3.5] / 1.0 [3.5] / 1.0 [2.5] |

**Table 3. 6.15's light variants, one per stair (the variant per floor in the film's order; (c) ST11).**

| film | variants by stair | floors | (c) ST11 | (c0) far-1s (the approach and door) |
|---|---|---|---|---|
| var1_desktop | V1 / V2 / V3, seed 20261001 | 1 / 2 / 3 | 1.5 [4.0] / 1.5 [4.0] / 1.5 [5.0] | 1.0 [4.0] / 0.5 [4.0] / 1.0 [5.0] |
| var2_desktop | V4 / V5 / V6 | 1 / 2 / 3 | 1.5 [3.5] / 1.5 [3.5] / 1.5 [4.5] | 0.5 [3.5] / 0.5 [3.5] / 1.0 [4.0] |
| var2_handheld | V4 / V5 / V6 | 1 / 2 / 3 | 1.0 [3.5] / 1.0 [4.0] / 1.5 [3.5] | 0.0 [3.0] / 0.5 [3.0] / 0.5 [3.0] |
| var4_desktop | V7 / V10 / V11 | 1 / 2 / 3 | 1.5 [4.5] / 1.5 [4.0] / 1.5 [4.5] | 1.0 [4.5] / 1.0 [4.0] / 1.0 [4.5] |
| var4_handheld | V7 / V10 / V11 | 1 / 2 / 3 | 1.0 [3.0] / 1.0 [4.5] / 1.0 [3.5] | 0.5 [3.0] / 0.5 [3.0] / 1.0 [3.5] |
| var4_desktop_seed2554 | V10 / V11, seed 2554 | 2 / 3 | 1.5 [4.0] / 1.5 [3.5] | 1.0 [4.0] / 1.0 [3.5] |
| var4_handheld_seed2554 | V10 / V11 / V11, seed 2554 | 1 / 2 / 3 | 1.5 [3.5] / 1.5 [3.5] / 1.0 [3.5] | 1.5 [3.5] / 1.5 [3.0] / 1.0 [3.0] |
| var5_desktop | V12 / V13 / V14 | 1 / 2 / 3 | 1.5 [4.5] / 1.5 [3.0] / 1.5 [3.5] | 1.0 [5.0] / 1.0 [3.0] / 1.0 [3.5] |
| var5_handheld | V12 / V13 / V14 | 1 / 2 / 3 | 1.0 [4.0] / 1.0 [3.5] / 1.5 [4.5] | 0.5 [4.0] / 0.5 [3.0] / 0.5 [3.0] |
| var7_desktop_seed2554 | V16 / V21, seed 2554 | 2 / 3 | 1.5 [3.5] / 1.5 [4.0] | 1.0 [3.5] / 0.5 [4.0] |
| var7_handheld_seed2554 | V16 / V21 / V20, seed 2554 | 1 / 2 / 3 | 1.5 [3.5] / 1.5 [4.0] / 1.0 [3.5] | 1.5 [3.5] / 1.5 [4.0] / 1.0 [3.5] |
| var8_desktop_seed2554 | V23 / V22, seed 2554 | 2 / 3 | 1.5 [3.0] / 1.5 [3.0] | 1.0 [3.0] / 0.0 [2.5] |

**Table 4. 6.17's turn variants (desktop, seed 2554, floors 2 / 3).**

| film | what | walk mode | (c) ST11 | (b) ST10 | descent (parts) |
|---|---|---|---|---|---|
| ts_desktop_seed2554_n1 | V25 normal (main) | A (x 292.6071) | 1.5 [3.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.5] |
| ts_desktop_seed2554_s1 | V25 static | B (x 292.5708) | 1.5 [3.0] / 1.5 [3.5] | 1.0 [2.5] / 1.5 [3.5] | 1.0 [2.5] / 1.5 [3.5] |
| ts_desktop_seed2554_s2 | V25 static | A (x 292.6073) | 1.5 [3.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.5] |
| ts_desktop_seed2554_t160_s | V25 static at 160 deg/s | B-like (x 292.5879) | 1.0 [3.0] / 1.0 [4.0] | 0.5 [2.5] / 0.5 [3.5] | 0.5 [2.5] / 0.5 [3.5] |
| ts_desktop_seed2554_T1 | T1 both spots z -.2 | A (x 292.6066) | 1.5 [3.0] / 1.5 [2.5] | 1.0 [2.5] / 1.5 [2.5] | 1.0 [2.5] / 1.5 [2.5] |
| ts_desktop_seed2554_T2a | T2a inner 90 | A (x 292.6077) | 1.5 [3.5] / 1.5 [3.5] | 1.0 [3.0] / 1.0 [2.5] | 1.0 [3.0] / 1.0 [2.5] |
| ts_desktop_seed2554_T2b | T2b inner 60 | A (x 292.6021) | 0.5 [3.5] / 1.0 [3.5] | 0.5 [3.0] / 1.0 [3.0] | 0.5 [3.0] / 1.0 [3.0] |
| ts_desktop_seed2554_T3a | T3a 16 cm off the wall | B (x 292.5707) | 1.5 [3.0] / 1.5 [3.5] | 1.0 [3.0] / 1.5 [3.0] | 1.0 [3.0] / 1.5 [3.0] |
| ts_desktop_seed2554_T4 | T4 split aim -.2 / +.1 | A (x 292.6072) | 1.5 [3.0] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [3.0] |
| ts_desktop_seed2554_T4c | T4c split aim -.2 / +.2 (static) | A (x 292.6069) | 1.5 [3.0] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [3.0] |
| ts_desktop_seed2554_T4cN1 | T4c baked, normal N1 | A (x 292.6067) | 1.5 [3.0] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [2.5] | 1.0 [2.5] / 1.5 [2.5] |
| ts_desktop_seed2554_T4cN2 | T4c N2 | A (x 292.6071) | 1.5 [3.0] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [2.5] | 1.0 [2.5] / 1.5 [2.5] |
| ts_desktop_seed2554_T4cN3 | T4c N3 | B (x 292.5689) | 1.5 [3.5] / 1.5 [3.0] | 1.0 [3.0] / 1.5 [2.5] | 1.0 [3.0] / 1.5 [2.5] |
| ts_desktop_seed2554_T4cN4 | T4c N4 | B (x 292.5706) | 1.5 [3.5] / 1.5 [3.0] | 1.0 [3.0] / 1.5 [2.5] | 1.0 [3.0] / 1.5 [2.5] |
| ts_desktop_seed2554_T4cN5 | T4c N5 | A (x 292.6065) | 1.5 [3.0] / 1.5 [3.0] | 1.0 [2.5] / 1.5 [2.5] | 1.0 [2.5] / 1.5 [2.5] |
| ts_desktop_seed2554_t160_T4c | T4c static at 160 deg/s | B-like (x 292.5837) | 1.0 [3.0] / 1.0 [3.5] | 0.5 [3.0] / 0.5 [3.0] | 0.5 [2.5] / 0.5 [3.0] |

**Table 5. 6.18's flag-off maze walks (seed 2554; floors 1-4, floor 4 partial).**

| film | door F1 / F2 / F3 / F4 | walk F1 / F2 / F3 / F4 | walk seconds over 3: screen [window] | worst walk second by screen; that window's largest share changing together |
|---|---|---|---|---|
| 关卡设计 desktop, 300 deg/s | 0.0 [0.0] / 1.0 [3.5] / 1.0 [3.5] / 1.0 [3.0] | 1.0 [3.0] / 2.5 [4.0] / 3.0 [4.5] / 0.0 [0.0] | 0 [12] | 3.0, floor 3 from 25.53 s; 39 % at 37.25 s |
| ours desktop, 300 | 0.0 [0.0] / 1.0 [3.0] / 1.0 [3.5] / 1.0 [3.0] | 0.5 [3.0] / 2.5 [4.0] / 3.0 [4.5] / 0.0 [0.0] | 0 [11] | 3.0, floor 3 from 25.52 s; 39 % at 37.25 s |
| ours desktop, 160 | 0.0 [0.0] / 1.0 [3.0] / 1.0 [3.0] / 1.0 [3.0] | 0.5 [4.5] / 1.5 [4.5] / 1.5 [5.5] / 0.0 [0.0] | 0 [25] | 1.5, floor 2 from 57.12 s; 30 % at 57.52 s |
| 关卡设计 handheld, 300 | 0.0 [0.5] / 0.0 [0.0] / 1.0 [2.5] / 1.0 [3.0] | 2.0 [4.0] / 1.5 [5.0] / 2.0 [4.5] / 0.0 [0.5] | 0 [15] | 2.0, floor 1 from 4.43 s; 34 % at 5.42 s |
| ours handheld, 160 | 0.0 [0.5] / 0.0 [0.0] / 0.5 [2.0] / 0.0 [3.0] | 0.5 [4.0] / 1.0 [5.0] / 1.5 [5.0] / 0.0 [0.0] | 0 [21] | 1.5, floor 3 from 33.18 s; 32 % at 33.27 s |

**ST11 passes under A on every film.** That holds for desktop and handheld, both walk modes, and both turn rates. The
worst is 1.5, half the limit; to fail, a second would need 7 whole-screen events.

**The official stretch.** On 关卡设计's films, ST11 reads:

| run | floors | ST11 |
|---|---|---|
| desktop, 300 deg/s | 2 / 3 | 1.5 / 1.5 |
| handheld, 300 deg/s | 1 / 2 / 3 | 1.5 / 1.5 / 1.0 |
| desktop, 160 deg/s | 2 / 3 | 1.0 / 1.0 |

What makes the worst seconds:

- **Desktop floor 3.** The worst whole-screen second starts at 2.383 s and holds three events, at 2.383, 2.533 and
  2.783 s. This is the walker's 300 deg/s sweep across the turn landing, with 26-27 % of the frame changing at each onset.
  The largest share in the stretch is 49 % at 2.417 s, inside one event.
- **Desktop floor 2.** The same sweep, at 2.367, 2.517 and 2.800 s.
- **Handheld floors 1 and 2.** The worst second is in N' after the walk-out (from 6.30 and 6.35 s; the door part reads
  2.0 and 1.5).
- **At 160 deg/s.** The capped turn makes two events a second.

**What counted 3.5 by the window and no longer counts.** The edges that cross one window as the eye drops: the
turn-landing scallop's lit band down flight 1, and the far landing's band and lens down flight 2. They cover 15-20 of a
window's 60 blocks, under a tenth of the screen.

- The approach (far landing - 1 s -> far landing), 11-11's FAIL, reads 0.0 by the screen on every floor of every film,
  before the fix too.
- The descent reads 0.5-1.5.

**Walk modes do not matter.**

- Mode A (n1, s2, v9, 关卡设计's 300 run) reads 1.5 / 1.5.
- Mode B (s1, T4c N3 and N4) also reads 1.5 / 1.5. The mode-B floor 2 that read 3.5 by the window reads 1.5.
- The B-like 160 runs read 1.0 / 1.0.

**The variants.** Every turn variant of §6.17 reads 0.5-1.5. So does every light variant of §6.15 that was filmed (V1-V25).

**Today's main before the fix** (关卡设计's combined films B and D; base_*) reads 1.0-1.5. By A the stair would have passed
before the fix too. The fix is still what took away the change's three pops and the hot band at the far door (§6.15).

**The other windows** are all at or under 2.0:

- ST10: 0.5-1.5
- far-1s: 0.0-1.5
- the door part: up to 2.0 (handheld floor 1, N' after the walk-out)

**关卡设计 has already given ST11's verdict.** This comes from their `walkable_stair/st11_screen/RESULT.txt`, a peer's
report, read but not re-run:

- They took the drop-in while this stage ran: `count.py` da1cb0ae, run from `count_screen_dropin/` with `FR_FLASH_LOOKDEV`
  set to our overlay (`flash_check.py` 449c6631). Its self-test passed.
- They filmed fresh runs on proj5 = main 39742f96, 10:05-10:34, with the walker at its normal rate. Desktop floor 2
  started in walk mode A.
- Official ST11 under A: desktop 1.5 / 1.5, handheld 1.5 / 1.5 / 1.0, PASS on every floor. The 10-degree warning reads
  3.0 everywhere.
- Their cross-check against b6e8a8e7 and the model found 0 differences.
- They landed the switch-on at 10:37: `FrontRoomsLevel0.asset` 11d34761 -> fb1bf936 (walkableStair: 1) and
  `FrontRoomsMapInteractionTests.WalkableStair.cs`, LANDINGS rows 2631-2632.

That count reads our overlay until `flash_screen` lands. Their harness copy stays b6e8a8e7 until main carries
`screen_onsets`. The flag-on combined test row is ST11-A in `visual_combined_test.md`.

#### The maze under A (Table 5)

Every flag-off walk reads 3.0 or under, and no walk second is over 3 by the screen (11-25 seconds were over 3 by the
window).

| walk | worst by the screen |
|---|---|
| desktop at 300 deg/s, ours and 关卡设计's | floor 3 3.0, at the limit; floor 2 2.5 |
| desktop at 160 deg/s | 1.5 |
| handheld at 300 deg/s | 2.0 |
| handheld at 160 deg/s | 1.5 |

The door passages read 0.0-1.0.

The one 3.0 second starts at 25.5 s on desktop floor 3. It is a walker turn at 300 deg/s: 73 % of the frame steps turn
faster than 30 deg/s, mean 212 deg/s. The whole view sweeps, and the same turns capped at 160 deg/s read 1.5.

§6.18's verdict (2), "the maze itself counts over 3", was by the window. By A the shipping maze passes, but it sits at the
limit when the view turns at 300 deg/s. A mouse turns that fast, and the whole-frame share grows with the turn rate.
§6.18's options 2-3 stay the margin if a future count reads over.

#### Follow-ups

1. **The parent lands `flash_screen`** (dry run OK, base cb555f94). This is now the one open step behind the stair.
   关卡设计's official ST11 count and the switch-on of 10:37 rest on our overlay `flash_check.py` 449c6631. Once it lands,
   proj5 syncs from main and 关卡设计 can patch their harness copy of `count.py` (b6e8a8e7 -> da1cb0ae) without
   `FR_FLASH_LOOKDEV`.
2. **The stripe-pattern check** runs in another stage of ours (wf_7c38b228-453: `tools/pattern_check.py`, staged
   `pattern.md`). The pattern rules of Ofcom, Harding and IRIS are separate from the flash rule, and IRIS's pattern check
   is off by default.
3. **IRIS itself** runs only with Red's OK to download it (RULES rule 7). Our block means read by IRIS's flash rules are
   not IRIS.
4. **The other open photosafety rows were counted by the window**: LW0's SP1 / SP6 stops, LW3, the title stream's door
   swings at 3.0, the double doors, the G2-G4 films. They can be re-read by the screen rule from their films, with
   `flash_check.py` in a separate stage, keeping the window readings as warnings.
5. **The places that still state the old rule** are listed below. Ours (8 places in 4 files) can go as one small text
   package; the comments in two .cs files need the Roslyn gate. The others go to their owners.

#### Files

All in W. In `W/structures_assets/kits/flash_screen/`:

- `overlay/Tools/lookdev/flash_check.py` (449c6631; the same file as `stage/files/...`)
- `stage/` (`base/SHA1S.txt`: cb555f94)
- `base_flash_check_cb555f94.py`
- `logs/fr_land_dryrun.txt`
- `cases/`
- `proof/`: `make_mirror.py`, `run_counts.sh`, `run_with_fc.py`, `prove_tool.py`, `prove_films.py`, `parts_screen.py`,
  `gen_tables.py`, `other_places.py`, and their outputs `tool_proof.txt`, `films_proof.txt`, `films_reread.tsv/json`,
  `parts_screen.txt`, `tables.md`, `other_places.md/json`. Also `films/<tag>/` (symlinks plus each film's `count_b6`,
  `count_screen` and `sar` outputs) and `selftest/`.

In `W/structures_assets/stairwell/tools/count_screen_dropin/`: `README.md`, `count_screen.patch`, `count.py`,
`count_b6e8a8e7.py` and `make_dropin.py`.

#### Resume

**Land** (the parent, after this dry run; main must still have base cb555f94):

```
python3 W/tools/fr.py land W/structures_assets/kits/flash_screen/stage --line "游戏视觉 (account B, local_a9a1dce2)" --apply
```

**Re-prove** after any change, with `K = W/structures_assets/kits/flash_screen`:

```
/usr/bin/python3 -B $K/cases/prove_cases.py
cd $K/proof && /usr/bin/python3 -B make_mirror.py
cat tags.txt | xargs -P 4 -I{} zsh run_counts.sh {}
/usr/bin/python3 -B prove_tool.py && /usr/bin/python3 -B prove_films.py && /usr/bin/python3 -B gen_tables.py
```

#### Other places that state the rule

Grep of main (`Frontrooms3D`, without Library, Logs, Temp, Builds, .git, json, meta and Unity assets) and of `Documentation/Takeover_2026-10-18`
for flash_check, 10 degree, 10-degree, 10°, WCAG 2.3.1, 2.3.1, three flashes, 3 flashes (case-insensitive): 482 hits in 158 files. `Tools/lookdev/flash_check.py` (this landing) and this stage's own workflow script are left out. Nothing here was edited.

**(1) Places that state the old rule as the rule now: a proposed new text each** (M = Frontrooms3D, T = Documentation/Takeover_2026-10-18).

| # | place | owner | old text (exact) | proposed new text |
|---|---|---|---|---|
| 1 | M Assets/Editor/Rendering/FrontRoomsRunRigTests.cs:76 | 游戏视觉 (Editor/Rendering; comment, lines 76-77) | the default look is B (it passed the project's own WCAG 2.3.1 check, Tools/lookdev/flash_check.py, Red 11-04 in 60_production_66.md C3.10; A is the fallback) | the default look is B (it passed the project's own flash check, Tools/lookdev/flash_check.py, Red 11-04 in 60_production_66.md C3.10, and passes its whole-screen rule of 2026-11-12; A is the fallback) |
| 2 | M Assets/Editor/Rendering/FrontRoomsRunRigTests.cs:2146 | 游戏视觉 (Editor/Rendering; a test message string: the Roslyn gate when it lands) | ", not B (B passed the WCAG 2.3.1 check, flash_check.py)" | ", not B (B passed the project's flash check, flash_check.py)" |
| 3 | M Assets/Scripts/Rendering/FrontRoomsRunRig.cs:694 | 游戏视觉 (Scripts/Rendering; a comment: the Roslyn gate when it lands) | since it passed the project's own WCAG 2.3.1 check, Tools/lookdev/flash_check.py; A is the fallback | since it passed the project's own flash check, Tools/lookdev/flash_check.py (WCAG 2.3.1's window on 11-04; a quarter of the whole screen since 2026-11-12); A is the fallback |
| 4 | M Assets/Scripts/Rendering/FrontRoomsRunRig.cs:735 | 游戏视觉 (Scripts/Rendering; comment, lines 735-736) | Tools/lookdev/flash_check.py, WCAG 2.3.1's general and red flash rules with the area rule, on the harness's T9 capture of B | Tools/lookdev/flash_check.py, WCAG 2.x's general and red flash rules counted by WCAG 2.3.1's 10-degree window (since 2026-11-12 by a quarter of the whole screen, the window a warning), on the harness's T9 capture of B |
| 5 | M Documentation/research/room_visuals/run_b_production/60_production_66.md:999 | 游戏视觉 (research/room_visuals) | The verdict uses WCAG's area rule: transitions within one frame of each other on at least 25 % of any window a third of the frame each way (a 10 degree field) are one concurrent event; PASS when the worst second holds 3 flashes or fewer. | Keep the 11-04 paragraph as written (it is C3.10's record) and add after it: "**Since 2026-11-12** (Red, 游戏视觉's chat, 09:54:12: "全部按推荐", criterion A; 80_stairwell §6.19) the verdict counts a quarter of the WHOLE frame: transitions within one frame of each other on at least 25 % of all the blocks are one concurrent event (the broadcast rule: ITU-R BT.1702 / Ofcom, Harding FPA, EA IRIS's AreaProportion 0.25); WCAG's window (25 % of a third of the frame each way) is printed beside it as a warning, and `--rule window` gives the 11-04 verdict. It is the project's own count, not a Harding, PEAT or IRIS verdict." |
| 6 | M Documentation/research/room_visuals/run_b_production/60_production_66.md:1116 | 游戏视觉 (research/room_visuals; the same open row as visual_combined_test.md line 286) | at most 3 flashes a second by WCAG's area rule | at most 3 flashes a second by flash_check.py's rule (a quarter of the whole frame since 2026-11-12; WCAG's 10-degree window reported beside it as a warning) |
| 7 | T handoff/visual_combined_test.md:286 | 游戏视觉 (our combined-test list) | at most 3 flashes a second by WCAG's area rule | at most 3 flashes a second by flash_check.py's rule (a quarter of the whole frame since 2026-11-12; WCAG's 10-degree window reported beside it as a warning) |
| 8 | T handoff/visual_combined_test.md:671 | 游戏视觉 (our combined-test list) | photosafety, LW0 (`flash_check.py`, area rule, worst second, 76 deg/s, game lamp modes) | photosafety, LW0 (`flash_check.py`, the 10-degree window rule then, worst second, 76 deg/s, game lamp modes; to be re-read by the whole-screen rule of 2026-11-12, the window numbers below kept as warnings) |
| 9 | M Documentation/research/computer_ui/30_crosshair_grammar.md:89 | 动画和动态图形模型技术 (research/computer_ui) | It is also a small target, under WCAG 2.3.1's area threshold. | Still true; optionally "under WCAG 2.3.1's area threshold and far under the project's whole-screen rule (2026-11-12)". |
| 10 | M Documentation/research/computer_ui/41_c19_period_interaction.md:343 | 动画和动态图形模型技术 (research/computer_ui) | a quarter of WCAG's flash-area threshold (341 × 256 px at 1024 × 768, scaled), so it is not a flash. | Still true; optionally add "(and far under the project's whole-screen rule of 2026-11-12)". |
| 11 | M Documentation/research/exit_sign/10_spec.md:418 | 平面视觉 (research/exit_sign) | and within about 4 m the sign covers more than a quarter of a 10° field. | and within about 4 m the sign covers more than a quarter of a 10° field (WCAG's window, a warning since 2026-11-12; the project's rule counts a quarter of the whole screen, far more than the sign covers at walking distance). |
| 12 | M Documentation/research/level_space/71_run_room.md:487 | 夸张结构调研与设计 (research/level_space) | The limits ([LS250]): WCAG 2.2 SC 2.3.1, no more than three general and three red flashes in any 1 s unless the combined flashing area is under 0.006 sr (25 % of any 10° field); | Add at the paragraph's end: "The project counts that area by a quarter of the whole screen since 2026-11-12 (Red, 游戏视觉's chat: "全部按推荐"; ITU-R BT.1702 / Ofcom / EA IRIS's AreaProportion 0.25); WCAG's 10° field is reported beside it as a warning (80_stairwell §6.19)." |
| 13 | M Documentation/research/level_space/72_unreachable_end.md:902 | 夸张结构调研与设计 (research/level_space; a combined-test row still to run) | at most 3 flashes a second by WCAG's area rule; | at most 3 flashes a second by flash_check.py's rule (a quarter of the whole screen since 2026-11-12; WCAG's 10-degree window reported beside it as a warning); |
| 14 | M Documentation/research/level_space/74_corridor_distortion.md:371 | 夸张结构调研与设计 (research/level_space) | **It fails** when more than 3 happen in any second over about 20 % of the screen (XAG) or over 25 % of any 10° field, about a 341 × 256 box at 1024 × 768 (WCAG). | Add: "The project's count (`flash_check.py`, since 2026-11-12) fails it over 25 % of the whole screen (the broadcast rule), with WCAG's 10° field reported as a warning." |
| 15 | M Documentation/research/light_design/10_research.md:181 | 光影水反 (research/light_design) | photosafety with `Tools/lookdev/flash_check.py` (WCAG 2.3.1, at most 3 flashes in any second). | photosafety with `Tools/lookdev/flash_check.py` (at most 3 flashes in any second, a flash counted when it covers a quarter of the whole screen since 2026-11-12; the WCAG 2.3.1 10-degree window reading printed beside it as a warning). |
| 16 | M Documentation/research/ui_key_icon/hud_build/20_build.md:547 | 平面视觉 (research/ui_key_icon) | the dot is far under WCAG 2.3.1's area. | Still true; optionally "far under WCAG 2.3.1's area and the project's whole-screen rule (2026-11-12)". |

**(2) Records under the old rule, kept as written.** Counts and checks made by the 10-degree window (results, logs, history, landing rows, measurement comments in code): no new text; their numbers stand as the window reading, now a warning, and the stair's are re-read under A in this section. 150 hits in 41 files.

| place: lines | owner |
|---|---|
| M Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.cs: 4347 | 关卡设计 (RULES rule 3) |
| M Assets/Scripts/FrontRoomsMap/Structures/FrontRoomsStructuresMesh.cs: 52 | 关卡设计 (RULES rule 3) |
| M Assets/Scripts/FrontRoomsMap/Structures/FrontRoomsStructuresPoolTerrain.cs: 622 | 关卡设计 (RULES rule 3) |
| M Assets/Scripts/FrontRoomsMap/Structures/FrontRoomsStructuresRunEndLightLeaves.cs: 218 | 关卡设计 (RULES rule 3) |
| M Assets/Scripts/Rendering/FrontRoomsDoubleDoorKit.Zones.cs: 64 | 游戏视觉 |
| M Assets/Scripts/Rendering/FrontRoomsTrofferKit.cs: 48 | 游戏视觉 |
| M Documentation/VERIFICATION_LOG.md: 599, 612 | shared, append only |
| M Documentation/research/bathroom_rooms/70_look_build.md: 631, 765, 932, 1025, 1395 | 浴室房间调研 |
| M Documentation/research/door_inventory/10_inventory.md: 233 | 游戏视觉 |
| M Documentation/research/double_doors/30_build.md: 254, 447, 568 | 游戏视觉 |
| M Documentation/research/lamp_warn/10_lamp_look_check.md: 23, 25, 34, 43, 44, 51, 60, 62, 67, 76, 77, 79, 91, 96, 99, 102, 125, 129, 134, 140, 144, 259, 261, 287 | 游戏视觉 |
| M Documentation/research/lamp_warn/20_m2_recheck.md: 12, 21, 35, 104, 105, 112 | 游戏视觉 |
| M Documentation/research/lamp_warn/prefix_1f631b10/analysis_prefix/10_lamp_look_check.md: 13, 21, 25, 31, 52, 185 | 游戏视觉 |
| M Documentation/research/level_space/71_run_room.md: 495 | 夸张结构调研与设计 |
| M Documentation/research/level_space/72_unreachable_end.md: 644, 1042, 1150, 1152 | 夸张结构调研与设计 |
| M Documentation/research/level_space/73_pool_glaze.md: 408 | 夸张结构调研与设计 |
| M Documentation/research/room_visuals/11_run_dir_house_lights.md: 154 | 游戏视觉 |
| M Documentation/research/room_visuals/run_b_production/20_build.md: 379 | 游戏视觉 |
| M Documentation/research/room_visuals/run_b_production/tools/measure_capture.py.txt: 6 | 游戏视觉 |
| M Documentation/research/room_visuals/run_b_production/tools/sheets_capture.py.txt: 188 | 游戏视觉 |
| M Documentation/research/stairwell/80_stairwell_a_production.md: 213, 264, 359, 412, 493, 494, 928, 1068, 1076, 1091, 1092, 1094, 1095, 1113 | 游戏视觉 |
| M Documentation/research/stairwell/images/maze_baseline_fit.txt: 135 | 游戏视觉 |
| M Documentation/research/station/50_critic_fixes.md: 49, 150 | 游戏视觉 |
| M Documentation/research/station/data/measure_station.py.txt: 527, 537 | 游戏视觉 |
| M Documentation/research/structures_assets/20_research.md: 1144 | 游戏视觉 |
| M Documentation/research/structures_assets/30_plan.md: 430 | 游戏视觉 |
| M Documentation/research/structures_assets/60_build.md: 141, 161, 197, 229, 251, 308, 331, 372, 430, 552, 627, 709, 802, 852, 932, 945, 1004, 1012, 1134, 1151, 1357, 1426, 1467, 1704, 1774, 1839, 1947 | 游戏视觉 |
| M Documentation/research/structures_assets/sheets/structures_g2_sp1_fit.txt: 16 | 游戏视觉 |
| M Documentation/research/structures_assets/sheets/structures_g2_sp2_fit.txt: 26 | 游戏视觉 |
| M Documentation/research/structures_assets/sheets/structures_g2_sp6_fit.txt: 29 | 游戏视觉 |
| M Documentation/research/surface_detail/60_build.md: 339, 495, 530, 531, 698 | 游戏视觉 |
| M Documentation/research/zone_lamps/20_design.md: 238, 248 | 灯具适配 |
| T LANDINGS.md: 250, 257, 379, 2257, 2258, 2409, 2412, 2441, 2603, 2604 | shared, append only |
| T briefs/map.md: 316, 317 | line map |
| T briefs/sound.md: 383 | line sound |
| T handoff/archive/coordinator_history.md: 520 | line coordinator |
| T handoff/archive/visual_history.md: 244, 295, 1197, 1211, 1212, 1213 | 游戏视觉 |
| T handoff/level_space.md: 16, 24 | line level_space |
| T handoff/visual.md: 24, 53 | 游戏视觉 |
| T handoff/water.md: 13 | line water |
| T sync/PROGRESS_LOG.md: 3420, 3498, 3568, 4159 | shared, append only |

**(3) Unchanged by rule A.** The per-lamp tests and the limiter, the flash and transition definitions, the limit of 3, sources quoted as research, wording that is already whole-screen (wallpaper_motion), the rule as already restated under A (handoff/coordinator.md, map.md, visual.md 0zh, ST11-A), and plans, gates, test rows and workflow prompts that call flash_check.py without naming its area (the tool applies A by itself): 134 hits in 52 files.

| place: lines | owner |
|---|---|
| M Assets/Editor/FrontRoomsMap/FrontRoomsFixtureTickTests.cs: 23, 26, 33, 269, 564, 618 | 关卡设计 (RULES rule 3) |
| M Assets/Editor/Rendering/FrontRoomsExitSignTests.cs: 117 | 游戏视觉 |
| M Assets/Editor/Rendering/FrontRoomsRunRigTests.cs: 19, 31, 38 | 游戏视觉 |
| M Assets/Scripts/FrontRoomsMap/FrontRoomsMapWorld.cs: 4352, 4354 | 关卡设计 (RULES rule 3) |
| M Assets/Scripts/FrontRoomsRoomStream.TitleRooms.cs: 680 | 游戏视觉 |
| M Assets/Scripts/Rendering/FrontRoomsLampKit.cs: 88 | 游戏视觉 |
| M Assets/Scripts/Rendering/Structures/FrontRoomsStructuresLampModes.cs: 11 | 游戏视觉 |
| M Documentation/RELAY_PURSUIT_REDESIGN.md: 228, 548, 552, 615, 857, 1002 | 系统设计 |
| M Documentation/TITLE_SEQUENCE.md: 206, 207 | not in LINES.json (its photosafety paragraph is 游戏视觉's title-stream work) |
| M Documentation/research/computer_ui/10_research.md: 650, 1206 | 动画和动态图形模型技术 |
| M Documentation/research/computer_ui/20_design.md: 683, 804, 1210 | 动画和动态图形模型技术 |
| M Documentation/research/door_inventory/10_inventory.md: 205, 277 | 游戏视觉 |
| M Documentation/research/double_doors/10_research.md: 58, 197, 510, 550, 732, 836 | 游戏视觉 |
| M Documentation/research/double_doors/20_design.md: 391, 462, 773 | 游戏视觉 |
| M Documentation/research/exit_sign/integrate/code/FrontRoomsExitSignTests.cs.txt: 101 | 平面视觉 |
| M Documentation/research/exit_sign/integrate/code/es_analysis.py.txt: 79 | 平面视觉 |
| M Documentation/research/interaction/settings/SOURCES.md: 264 | 交互设计 |
| M Documentation/research/interaction/settings/reports/R3_access_components.md: 86, 95, 165, 166, 167, 169, 568 | 交互设计 |
| M Documentation/research/level_space/71_run_room.md: 911 | 夸张结构调研与设计 |
| M Documentation/research/level_space/72_unreachable_end.md: 102, 1033 | 夸张结构调研与设计 |
| M Documentation/research/level_space/74_corridor_distortion.md: 199, 372, 406, 477 | 夸张结构调研与设计 |
| M Documentation/research/level_space/SOURCES.md: 330 | 夸张结构调研与设计 |
| M Documentation/research/light_design/10_research.md: 185 | 光影水反 |
| M Documentation/research/placard/10_spec.md: 482 | 平面视觉 |
| M Documentation/research/room_visuals/03_run_research.md: 267, 383 | 游戏视觉 |
| M Documentation/research/room_visuals/SOURCES.md: 75 | 游戏视觉 |
| M Documentation/research/room_visuals/run_b_production/10_plan.md: 449 | 游戏视觉 |
| M Documentation/research/room_visuals/run_b_production/60_production_66.md: 444 | 游戏视觉 |
| M Documentation/research/station/30_look.md: 188, 505 | 游戏视觉 |
| M Documentation/research/structures_assets/10_survey.md: 40 | 游戏视觉 |
| M Documentation/research/structures_assets/20_research.md: 28, 274, 374, 1236 | 游戏视觉 |
| M Documentation/research/structures_assets/30_plan.md: 54, 102, 103, 107, 127, 201, 277, 281, 283, 284 | 游戏视觉 |
| M Documentation/research/tutorial/10_proposal.md: 240 | 教程设计 |
| M Documentation/research/wallpaper_motion/10_synthesis.md: 228 | 动画和动态图形模型技术 |
| M Documentation/research/wallpaper_motion/20_level_design_phosphor.md: 567, 905 | 动画和动态图形模型技术 |
| T briefs/visual.md: 512, 518 | 游戏视觉 |
| T handoff/coordinator.md: 34 | line coordinator |
| T handoff/map.md: 13, 35 | line map |
| T handoff/visual.md: 20, 33 | 游戏视觉 |
| T handoff/visual_combined_test.md: 329, 498, 500, 555, 561, 715, 772 | 游戏视觉 |
| T sync/workflows/map-bevel-dark-core.workflow.js: 48 | the line that runs it |
| T sync/workflows/surface-bevels-wet-band.workflow.js: 29, 52 | the line that runs it |
| T sync/workflows/title-stream-renovation.workflow.js: 25, 26, 27, 41 | the line that runs it |
| T sync/workflows/visual-c22-g5-pattern.workflow.js: 77, 89, 94 | 游戏视觉 |
| T sync/workflows/visual-demo.workflow.js: 21, 33, 71 | 游戏视觉 |
| T sync/workflows/visual-lw8-cost-lw4-ab.workflow.js: 98 | 游戏视觉 |
| T sync/workflows/visual-stair-change-seams.workflow.js: 72 | 游戏视觉 |
| T sync/workflows/visual-stairwell-walkable.workflow.js: 6, 31, 59 | 游戏视觉 |
| T sync/workflows/visual-structures-build-g1.workflow.js: 36, 97, 102 | 游戏视觉 |
| T sync/workflows/visual-structures-build-g2.workflow.js: 7, 29, 33, 61, 62, 67 | 游戏视觉 |
| T sync/workflows/visual-structures-build-g3g4.workflow.js: 6, 32, 83, 86 | 游戏视觉 |
| T sync/workflows/visual-zone-doors-refine.workflow.js: 8, 155, 174, 199 | 游戏视觉 |

**(4) Not about the flash rule** (angles of 10 degrees, section numbers, a URL field): 169 hits in 83 files, e.g. M Assets/Editor/FrontRoomsMap/FrontRoomsBodyDoorTests.cs; M Assets/Editor/FrontRoomsMap/FrontRoomsDoorShotTests.cs; M Assets/Scripts/FrontRooms3DGame.BodyDoorBot.cs; M Assets/Scripts/FrontRooms3DGame.BodyDoors.cs; M Assets/Scripts/FrontRoomsMap/FrontRoomsLevelProfile.cs; M Assets/Scripts/FrontRoomsMap/Structures/FrontRoomsStructuresKit.cs; M Assets/Scripts/FrontRoomsShots/FrontRoomsDoorShot.cs; M Assets/Scripts/Rendering/Doors/FrontRoomsDoorRig.cs.

### 6.20 Stripe patterns (2026-11-12)

Stage PATTERN of 游戏视觉 (workflow of local_a9a1dce2, account B), 2026-11-12 06:56 to 08:2x. This is the follow-up the flash work named (6.18): regular light and dark stripes are a seizure risk of their own, apart from flashes. Red's words it follows: 2026-11-10 11:11:45 "目前先别做平面视觉相关的工作，把额度用在所有3d视觉相关的" (a measurement of 3D views; no 2D art). Nothing here decides the flash criterion (A whole screen / B window, with Red since 11-12) or LW4 step 4; nothing in the game was changed; no Unity run (every view measured already existed); nothing played aloud; no git; nothing written to main.

**What the published texts say** (read 11-12 from public pages through the fetch tool; nothing kept; no code taken from IRIS):

| source | what counts as a pattern | pairs | area | contrast of the bars | motion | time |
|---|---|---|---|---|---|---|
| ITU-R BT.1702-3 (11/2023), Guideline 2 and Annex 1, Attachment 1 ("informative", "used by some administrations") | light and dark pairs of clearly discernible stripes in any orientation; parallel or radial, curved or straight, or rows of repeated elements such as polka dots | more than 5 | over 40 % of the displayed screen when stationary; over 25 % when the stripes change direction, oscillate, flash or reverse in contrast | the same difference as a harmful flash (Guideline 1): 20 cd/m2 or more with the darker under 160 cd/m2; SDR measured with white at 200 cd/m2 (Note 3), so 0.10 and 0.80 of white | an obvious smooth flow across, into or out of the screen in one direction is exempt | none |
| Ofcom's guidance note (UK broadcast) | as ITU | as ITU | as ITU | as ITU | as ITU | none |
| EFA expert consensus (Harding, Wilkins, Erba, Barkley, Fisher; Epilepsia 46(9), 2005) | as ITU | no more than 5 if changing, 8 if unchanging or smoothly drifting | over 0.006 sr at the minimal viewing distance (a quarter of the central 10 degrees; "25 % of a television screen" at 2 m or more) | lightest stripe over 50 cd/m2 (0.25 of white) | drifting counts as stationary | 0.5 s or more |
| Xbox Accessibility Guideline 118 (Microsoft) | alternating bands with high contrast | no count | about 20 % of the screen or more | a contrast difference over 10 % | not distinguished | none |
| EA IRIS (BSD-3, `config/appsettings.json` and `src/PatternDetection.cpp` read 11-12) | the periodic part of the frame (FFT peaks kept, the frame rebuilt from them, contours grouped by shape) | 6 or more components (stripes, so 3 pairs) | the group's rotated bounding box 25 % of the frame or more | the light parts' mean 0.25 or more | not distinguished | a harmful pattern for 0.5 s fails; pattern detection is off by default (`PatternDetectionEnabled` false) |
| Wilkins, "Pattern-Sensitive Epilepsy" (ITU's reference 10) | most provocative: stripes, a large visual angle, bright (mean over 100 cd/m2) and high contrast, regular spacing, near 3 cycles per degree (stripes of about 15 minutes of arc) | | | | a pattern drifting continuously in one direction is not epileptogenic; one alternating in phase at 10 to 20 Hz, or vibrating across its stripes, is worse | |

Ofcom's own pages refused the fetch tool (HTTP 403 on the guidance PDF, the Section Two guidance notes and the Section Two page); its numbers above are the search index's excerpts of the Ofcom-hosted ITC guidance note (rev. 2001), the same as ITU's Attachment 1. Its current Annex 1 was not read.

**The criterion we use (PAT, `W/structures_assets/tools/pattern_check.py`).** A view exceeds when its regular stripes, with a bar difference of at least 0.10 of white (dark bars under 0.80) and more than five light and dark pairs across the pattern, cover more than 40 % of the displayed picture (letterbox excluded), or more than 25 % while the stripes move back and forth, flash or reverse. Luminance is flash_check.py's (exact sRGB decode, Rec. 709 weights), so 0.10 here is the 0.10 of the flash count. Because a player can stop in front of any wall, every view is held against 40 %; a film frame is held against 25 % when the camera reverses within half a second either side (a turn back, a look down and up), or, in a film without a camera csv, when the stripes flicker or reverse (in the maze films a lamp flickering on the paper is not separated from the walk: the flash count covers it). A smooth one-direction flow (a straight walk, a steady turn) stays under 40 % here, not exempt: EFA counts drifting as stationary. Readings beside it, never the verdict: **B (window)**, the same stripes over 25 % of a window a third of the frame each way (flash_check.py's 10-degree field, EFA's 0.006 sr); XAG 118 (20 %, at least 2 pairs); IRIS's numbers on our regions (at least 3 pairs, light bars 0.25, 25 %); EFA (light bars over 0.25, more than 5 / 8 pairs, over 25 % of the window). Red's pending flash question maps onto this one: A = the screen shares (40 / 25 %), B = the window.

**Where the texts are ambiguous** (and what PAT does):
1. *Area or angle.* ITU, Ofcom, XAG and IRIS count a share of the screen; EFA counts 0.006 sr, which its authors equate to 25 % of a television screen at 2 m (true for a screen of about 18 inches at 2 m). On a 24-inch 16:9 monitor at 60 cm (0.39 sr) 0.006 sr is 1.5 % of the screen; on an iPhone 16 Pro at 30 cm (0.10 sr) it is 5.8 %. The same split as the flash criterion: PAT counts the screen (A) and reports the window (B).
2. *Pairs.* ITU and Ofcom: more than 5. EFA: 5 changing, 8 unchanging, but its summary says "no more than eight stripes" where its text says eight pairs. IRIS: 6 components (stripes, not pairs). XAG: no count. PAT: more than 5 pairs, the 90th percentile of the light-dark alternations over the lines that cross a region.
3. *Contrast.* ITU and Ofcom are absolute (20 cd/m2 below 160 cd/m2), so the same frame on a phone at full brightness differs by several times 20 cd/m2; PAT assumes BT.1702's 200 cd/m2 white (0.10 / 0.80). XAG's "difference in contrast greater than 10 percent" does not say Michelson or a difference of luminance; read here as 0.10. EFA and IRIS also ask the light bars to be bright (0.25 of white).
4. *Motion in a game.* "Change direction" and "oscillate" were written for broadcast pictures. In first person the stripes move because the camera moves: a straight walk is a smooth flow out of the screen (ITU exempt; EFA stationary; Wilkins not epileptogenic), a turn back or a look down and up reverses it, a Stutter or Failing lamp on a papered wall flashes it. PAT: reversing within 0.5 s or flicker = 25 %, everything else 40 %.
5. *Time.* EFA and IRIS ask 0.5 s; ITU and Ofcom ask none. PAT reports frames, and in films the runs (10 frames a second).
6. *"Clearly discernible."* Not defined; PAT takes the luminance condition as its measure. Thin lines depend on resolution (below).
7. *One pattern or all.* "The pattern occupies": PAT adds every counted pattern in the frame (the union) and reports the largest one.
8. *Interactive media.* EFA: for games the recommendations "apply to typical pathways of play but cannot cover every eventuality of play".

**The tool.** `tools/pattern_check.py` (W/venv/bin/python, numpy; nothing taken from IRIS). Along parallel lines in four directions (0, 45, 90, 135 degrees; one line per 1/640 of the width) it runs flash_check.py's own transition rule across space: a change of 0.10 from the last extreme with the darker side under 0.80. A transition counts only when the stripe continues across neighbouring lines for 1/48 of the picture width, so ripple glints, noise and lettering edges drop out. Along each line the counted transitions form runs (a gap of more than 1/12 of the width starts a new one; a paper's plain column stays inside its run), the runs form regions, and a region's pairs are the 90th percentile of its runs' transitions over two. Rows of separate elements (polka dots), which no single stripe continues through, are read by a second, spectral detector on square patches (four sizes, FFT peaks with their harmonics or lattice, the phase fold for the bar levels); its families join the union. Per region: share of the picture, pairs, bar levels (median maxima and minima of the alternations), the median light-dark spacing in native pixels and in cycles per degree on the desktop or the phone, its solid angle there. Films: the frame series plus the camera csv of `FrontRoomsStairFilm` (yaw and pitch rate, speed: still / flow / reversing within plus or minus 0.5 s) or, without a csv, the stripes' own phase between frames (still / drift / oscillating / flicker).

*Proof* (`tools/make_pattern_cases.py` -> `tools/pattern_check_cases/`, 21 cases, `pattern_check.py cases`: ALL CASES AS EXPECTED; sheet `renders/pattern/pattern_proof.jpg`): must pass and read 0 %: uniform grey, 1/f noise of high contrast, one strong edge with flat boxes, 24 pairs at dY 0.06, 4 pairs at dY 0.50, a checker of 3 x 2, bars with dark parts at 0.85; must stay under 25 %: 25 pairs over 18 % of the picture (read 19 %); must exceed 40 %: 20 vertical bars (100 %, read 19.5-22 pairs of the 20), 30-degree stripes over 56 % (60 %), a 1 px grout grid every 32 px (100 %), polka dots (100 %), two perspective walls over about 46 % (44 %), chevron bands (100 %), dY 0.13 with noise (100 %), a sine grating (100 %); must exceed 25 % only: bars over 32 % (34 %); films of a 32 % box: still and drifting stay under 40 %, oscillating and contrast-reversing exceed 25 %. *Area:* on the boxes the share reads within -3 to +14 % of the true area (about one fine cell, 1/160 of the width, per edge; the +14 % at 640 px). *Film stills:* `FrontRoomsStairFilm` keeps 640 x 360 box means of the 8-bit frame (3 x 3 on desktop, about 4.1 x on handheld); the same scene-4 frames box-reduced to 640 read the Level 0 paper 13 % lower (SP3 s00 30.8 -> 26.7 %, the game's paper 29.7 -> 26.5 %) and lose the pool's fine grout (SP1 s02 15.6 -> 0.5 %, SP6 s07 10.3 -> 0 %). The films below are therefore a floor; the full-size stills carry the numbers. *Not covered:* a stack of unrelated parallel edges (a slide's lip, a platform edge, a pool lip and their reflection in SP1 s02) counts as stripes, the conservative side; colour is not used (the guidance has no colour rule for patterns).

**What was measured** (no Unity: every view already existed; `tools/pattern_run.py` -> `renders/pattern/data/*.json`, marked frames under `renders/pattern/marked/<group>/`): 59 full-size stills (scene 4's stops from LW4-AB's TODAY state 11-12 02:40 with paper C; SP3 s00 with the game's paper, `lw4_g3r_main3` 11-11; the Play control room; the walkable stair's 16 fixed cameras; KIT s00-s05 from `fr5_main`; 16 phone-size stills of 11-06 to 11-11, the looks of their day), 204 game stills of the autopilot at 1600 x 900 (`report_walk_desktop_t160`, `lw4ab_play_today`), and the films: 6.18's flag-off maze walks (desktop at 160 and 300 deg/s, handheld at 160; 4,666 film stills), the walkable stair's (desktop TODAY of LW4-AB, handheld `fix_handheld_seed2554_t160`) and scene 4's SP3 s00 film (a still camera). Every frame reported here and every tile of the sheets was looked at.

*Scene 4, desktop (A = share of the picture; B = worst window; XAG; IRIS's numbers on our regions):*

| stop | A | B | XAG | IRIS | what is counted |
|---|---|---|---|---|---|
| SP3 s00, paper C | **30.8 %** | 99.9 % | 31.3 % | 30.8 % | the lit lower half of both papered walls (22 pairs, bars 0.14 / 0.30, dY 0.16, 2.3 c/deg on the desktop), the receding troffer row |
| SP3 s00, the game's paper | **29.7 %** | 100 % | 30.1 % | 29.7 % | the same (21 pairs, dY 0.16): paper C's lot shades change nothing here |
| SP2 s06 (spiral stair from F0) | **27.1 %** | 84.0 % | 44.4 % | 42.6 % | the treads' dark nosings, the shaft's tile grid near the lamps |
| SP6 s01 (arcade terrace) | **26.0 %** | 92.5 % | 33.5 % | 3.1 % | the column's and the deck's tile grids, close |
| SP6 s04 | 19.9 % | 84.0 % | 23.0 % | 15.1 % | deck tile grid |
| SP4 s11 | 16.2 % | 60.9 % | 21.4 % | 21.3 % | stair treads |
| SP1 s02 | 15.6 % | 68.1 % | 30.1 % | 26.1 % | floor grout and the gutter grate near; the slide's lip, a platform edge, the pool lip and their reflection (a stack of parallel edges, not a repeat) |
| SP2 s08, SP6 s07, SP5 s00 TODAY / NEW, SP2 s05 | 12.4 / 10.3 / 6.0 / 2.0 / 0 % | 0-59 % | | | |
| Play control room (down, far wall, grazing) | 0 % | 0 % | 0.7-5.9 % | | the floor tiles stay under dY 0.10 |

*Elsewhere, stills:* the walkable stair's fixed cameras 0-7.1 % (flights 0-4.7 %: the treads reach 5 pairs at most; exit landings 6-7 %); KIT s00 29.9 % (paper), s01 25.6 % (paper and KIT's little stair), s05 24.95 % NEW (deck tiles at the glass guard, just under), the rest 0-16.6 %; phone size (2622 x 1206): **KIT s00 39.5 %** (paper both sides and the KIT board's lines of text), **SP6 s07 35.0 %** (11-10: tile grid and pool steps), **SP3 s00 25.2 % / 25.9 %** (today / NEW then; 18 pairs at about 3.6 c/deg on the phone, close to the 3 c/deg Wilkins names as the most provocative), SP6 s04 20.5-24.4 %, SP4 s00 22.5-22.7 %, SP1 s02 5 %, SP2 s08 0 %. None of these 59 is over 40 %; 12 are over 25 %.

*Game stills (1600 x 900):* 3 over 40 %: the walker standing at a Level 0 wall at close range (play 100 / 109 / 118 s: **50.0-51.2 %**, 35 pairs, dY 0.17); 35 more over 25 % (25.5-39.2 %): Level 0 rooms and the paper round the stairwell's doors, and the walkable stair's stairwell views, where the wall lamp's pool of light lifts the block courses over dY 0.10 (6 pairs). Median 0.1 %; the Office (0-17 %) and the stair flights stay low.

*Films* (640 px box means: a floor of the full frame; 10 stills a second):

| film | length | over 40 % | over 25 % | over its own limit (longest run) | B over 25 % |
|---|---|---|---|---|---|
| maze walk desktop, 160 deg/s | 156.4 s | **25.3 s** | 33.5 s | **27.0 s** (12.6 s) | 96.3 s (62 %) |
| maze walk desktop, 300 deg/s | 152.9 s | 24.9 s | 31.5 s | 25.8 s (12.6 s) | 98.9 s (65 %) |
| maze walk handheld, 160 deg/s | 157.3 s | 2.1 s | **86.4 s** | 5.9 s (0.7 s) | 119.4 s (76 %) |
| walkable stair desktop (TODAY) | 28.8 s | 2.4 s | 4.0 s | 3.5 s (1.4 s) | 18.8 s |
| walkable stair handheld | 29.9 s | 0 s | 0.3 s | 0.3 s (0.1 s) | 10.2 s |
| scene 4 SP3 s00 film (960 px, still camera) | 5.0 s | 0 s | 0 s | 0 s | 5.0 s |

Where it happens: on desktop floor 3 the walker stands still for 22 s at a Level 0 wall at close range (50-54 %, both turn rates; 21.9 s of the 25 s over 40 %); the worst frame, at a papered corner, reads 58.9 % (25.6 s). Floors 1, 2 and 4: at most 0.3 s over the limit. Handheld's wide view keeps both papered walls in the frame: over 25 % for 86 s, 2.6 times the desktop's 33 s, 67 s of it in the walker's 22 s pauses (33-40 %); it seldom reaches 40 % (2.1 s; worst 54.9 % on a turn back on floor 3). The walkable stair: 2.9 s on floor 1, Level 0 paper close after leaving the stairwell; the worst stair frame is the STAIR A door seen from Level 0 on a turn (43.7 %).

**Which views exceed, and by how much.** By A (the screen): (1) **a Level 0 wall held close**, 50-59 % of the picture against the 40 % stationary limit, 1.25 to 1.5 times; it is where a player stops at a wall, as the walker did for 22 s; (2) **Level 0 halls, corridors and rooms**, 25-39 % (paper C and the game's paper alike; phone 25-40 %), under 40 % but over the 25 % that applies while the view swings back and forth (a turn back, the key take's look down and up) or a Stutter / Failing lamp flickers on the paper; (3) scene 4's pool tile grids and the spiral stair's treads, 26-35 % (desktop 26-27 %, the phone still of SP6 s07 35 %), the same 25 % case; (4) the walkable stair's stairwell views (block courses round the lamp), 27-30 %, the same, and only with the stair switched on. The control room, the Office (0-17 %) and the stair flights pass. By B (the window, EFA's angle) nearly every view with lit paper or tile in it exceeds: 92-100 % of the worst window in the Level 0 stills on the sheet, 46-100 % at scene 4's SP1, SP2 s06 / s08, SP3, SP4 s11 and SP6, the Office 0-70 %, and 62-76 % of the maze walks' time. XAG 118 (no count, 20 %) flags more than A: SP1 s02 30.1 %, SP2 s05 38.9 %, SP5 s00 34-40 %, SP4 s11 21.4 %, SP6 s04 / s07 23 % (patterns of 2 to 5 pairs). IRIS's numbers on our regions (3 pairs, light bars 0.25) read higher where shorter patterns are lit (SP2 s05 33.9 %, SP2 s06 42.6 %, SP5 30-32 %) and lower where the bars are dim (SP6 s01 3.1 %). The paper's stripe spacing reads 1.6-2.3 c/deg on the desktop and about 3.6 c/deg on the phone held at 30 cm.

**For Red: options, as a player would feel them, with their cost** (nothing was changed; the verdict depends on the flash answer: A = the screen shares above, B = the window):

1. **Lower the paper's bar contrast** (the dark bands and chevrons lifted toward the paper, about a third in the lit range). The player sees a softer, more faded Level 0 paper, the chevrons still there; a held wall then reads under the stationary limit and halls and rooms under 25 % (estimate on these frames, `tools/pattern_whatif.py`, luminance pulled toward its local mean: 25-51 % -> 0-20 % at a third, 0-2 % at half; by the window a third still leaves the held wall at 99 %, half clears every Level 0 view measured, the troffer row leaving 18.5 % of a window in the hall). Cost: a tone pass on the wallpaper texture (`wall_material` / wallpaper, 动画和动态图形模型技术's), scene 4's paper following, a look change on an approved surface, and one re-measure with this tool. **Recommended** if Red wants the game to pass by either reading: it is the only lever that moves the count.
2. **A different repeat** (larger chevrons, fewer bands). The player sees bolder, sparser motifs. Cost: re-authoring the texture and its UV scale. Effect: small; in perspective a corridor still packs more than five pairs and the area stays; not a fix by itself.
3. **Paper C's lot shades** (scene 4's default since 11-11). Walls differ by 1.5-2.5 % in tone. Cost: none. Effect: none on this check (30.8 % against the game's 29.7 %): each wall keeps its own stripe contrast.
4. **Nothing.** Level 0 stays as approved. The record then says that by the broadcast guidance's stationary rule a Level 0 wall held close exceeds (1.25-1.5 times) and halls exceed the moving rule; a Harding FPA pass on the release films (it tests patterns as well as flashes; RELAY_PURSUIT_REDESIGN's acceptance already asks one for flashes before any WebGL or public build) or IRIS with its pattern check on would be the check of record, and EFA's consensus asks games to meet the limits on typical paths, not every eventuality.

Smaller, scene 4 only: the pool grout's contrast near the lamps (SP2, SP6), the tiles reading less graphic (the tile surface, 游戏视觉 and 夸张结构调研与设计; a re-measure). The stairwell's block courses matter only when the walkable stair ships.

**Files.** Tools (`W/structures_assets/tools/`): `pattern_check.py` (the check; `frames`, `film`, `cases`), `make_pattern_cases.py` and `pattern_check_cases/` (21 cases, `cases.json`), `pattern_run.py` (this run), `pattern_report.py` (film tables and their worst frames), `pattern_whatif.py` (the contrast estimate), `make_pattern_sheet.py` with `pattern_captions.json` (the sheets). Sheets (Shot format, ALL LABELS FIT, each tile looked at): `renders/pattern/pattern_proof.jpg` (+ `_fit.txt`), `renders/pattern/pattern_views.jpg` (+ `_fit.txt`); for main: `Frontrooms3D/Documentation/research/stairwell/images/`. Data: `renders/pattern/data/` (`stills.json`, `game.json`, `film_*.json`, `report.json`, `cases.json`, `whatif.json`, `films_run.log`); marked frames `renders/pattern/marked/`.

**Resume.** Nothing to land. A re-measure after a paper change: `cd W/structures_assets && W/venv/bin/python -B tools/pattern_run.py stills game films` then `tools/pattern_report.py` (about 12 minutes on 12 workers, no Unity); a single frame: `tools/pattern_check.py frames <png> --marked <dir>`; a film with its camera csv: `tools/pattern_check.py film <seg dir> --csv <seg.csv> --meta <seg.json>`. If Red picks A for flashes, the pattern verdict is the A column here; if B, the window column, and option 1 at about half the contrast is what passes.

**The parent, 2026-11-12 10:5x.** Red chose A for flashes at 09:54:12 (§6.19), so this check's verdict is its A column: a Level 0 wall held close covers 50-59 % of the picture, over the 40 % stationary limit (1.25-1.5 times), and Level 0 halls and rooms 25-39 %, over the 25 % that applies while the view swings back or a lamp flickers. Since 10:37 the walkable stair is on in main (关卡设计's `stair_switch_on`), so its stairwell views (26.6-30.4 %, the block courses under the wall lamp) now ship. The sheets are in main as `images/pattern_views.jpg` and `images/pattern_proof.jpg` (+ `_fit.txt`). The wallpaper's contrast is a look change on an approved surface owned by 动画和动态图形模型技术, so it goes to Red with a rendered A/B from the clone (the numbers here are an estimate from existing frames).

### 6.21 The paper's contrast, rendered for Red (2026-11-12)

Stage PAPER-AB of 游戏视觉 (workflow of local_a9a1dce2, account B), 2026-11-12 11:14 to 13:40. The follow-up 6.20 named: by Red's rule A
the Level 0 paper is the regular stripe pattern that exceeds, and its light-dark contrast is the one lever that moves it; 6.20 had
only an estimate on existing frames. Here every number comes from a render. Red's words it follows (verbatim, this line's chat):
2026-11-12 09:54:12 "全部按推荐" (rule A: a quarter of the whole screen, the window a warning), 2026-11-10 11:11:45
"目前先别做平面视觉相关的工作，把额度用在所有3d视觉相关的" (3D only), 2026-11-11 12:45:31 "选 C（推荐）" (scene 4's paper C).
Nothing in main changed; no package for the paper (its look is 动画和动态图形模型技术's); every render in the clone W/proj_unlock
(main's files, synced and sha1-checked at each slot take, plus a clone-only hook); nothing played aloud; no git; no download.

**The decision for Red.** Which light-dark contrast the Level 0 chevron paper keeps: today's, or the print pulled toward its own mean
by a quarter, a third or a half. Rendered in the game (desktop and the phone tier), in scene 4 and in a walk film, every variant in the
same frames.

**The paper and who owns it.** The game's Level 0 wall is `Assets/Resources/Surfaces/L0_Wallpaper.mat` (and its twins
`L0_Wallpaper_Shift`, `Exit_Wallpaper` in the cold palette, the floor scraps and peeled strips `Paper_Scrap` / `Paper_Peel`) on
FrontRooms/Surface with `_FR_PRINT`: a static paper layer (`Wallpaper_Paper_M/N/S`, the substrate, the hung-paper strips and seams of
`research/wall_material`) multiplied by a print. The print is Red's "Hard edge" chevron (10-03; `Tools/print/patterns/hard_edge.py`):
frame K00 as `_PrintTex` (`Wallpaper_Print_P.png`, 2048 x 2048, R = ink density, G = cream), the seven live keyframes with K00 in
`Print/FR_Print_HardEdge` (the ambient flipbook, FrontRoomsPrintDriver) and the sixteen wall-cue slices in `Print/FR_Cue_HardEdge`. The
colours are not in the textures: the shader mixes four inks per material, `colour = lerp(InkRamp(R), _InkCream, 0.55 G)` with
`InkRamp` ground -> mid -> deep in linear light (Lobby: ground #D2C27C, mid #AC9A52, deep #766A34, cream #E3D594), written into the
materials by FrontRoomsRenderSetup's `LobbyPrint` / `ColdPrint`. Scene 4's paper C (structures_paper_default) is the same material with
a lot shade per wall. Owner of the paper's look: 动画和动态图形模型技术 (`LINES.json` wallpaper: wall_material, wallpaper, Tools/print);
the materials, the print array, the setup script and the shader sit in 游戏视觉's paths (their state file: "send contracts, never edit").

**The transform.** Asked: pull each texel's luminance toward the paper's local mean by a factor k, keeping hue, mean brightness, grain
and the print's character. Every print texel's colour is an affine mix of the four inks with weights that depend only on its (R, G):
w_cream = 0.55 G, s = 1 - w_cream; R < 0.5: w_ground = s (1 - 2R), w_mid = s 2R; R >= 0.5: w_mid = s (2 - 2R), w_deep = s (2R - 1).
So moving the four inks toward one colour by k, X' = M + k (X - M), moves every texel's colour toward M by exactly k, in linear light.
With M the print's own mean colour (the mean weights over K00's repeat: ground 0.457, mid 0.394, deep 0.080, cream 0.069; the tile is
strictly periodic, so a box of one repeat gives this mean everywhere: it is the local mean), the wall's mean albedo stays; the four
inks sit at one hue (CIE L*a*b* hue 94-98 deg: the pull changes their lightness, not their hue); the ink order (cream lightest, deep
darkest) and every shape of the print stay; the paper layer (fibre, mottle, tobacco, foxing, the strips, seams and wear) is not
touched, so the grain stays. The same pull, with each palette's own mean, serves Lobby, Shift and Exit and the scraps and peels, and
covers K00, the live keyframes, the cue slices and every mip (the print's mips average the composed colour). `kits/paper_ab/ink_pull.py`
works it out on main's textures: the print alone (no paper, no light) spreads 0.180-0.584 in luminance (5th to 95th percentile) today,
0.242-0.546 at -25 %, 0.262-0.534 at -33 %, 0.305-0.507 at -50 %, the mean 0.431 every time. What one M cannot keep: the live
keyframes K04-K06 and the cue slices have means of their own (K06 0.19 darker than K00, the cue slices 0.013-0.028 lighter), and their
difference from K00 shrinks by the same k: the wall's motion and the cue arrows read softer by the same factor.

**Against the reference the paper was built from.** The print redraws the paper of the founding Backrooms photo (Bob Mazza's
DSC00161, 2002-03; CC0 1.0, https://archive.org/details/backrooms-photos; a copy outside the repo in W/reference/print_reference/media/C/;
hard_edge.py keeps the stripes "as measured from the CC0 ikat recreation"; the paper a beige 1990s ikat chevron with pink and slate
bands, its yellow the camera's white balance, VISUAL_RESEARCH_LOOKDEV.md). Measured the same way on the photo's near right-hand wall and
on the game's paper square on at 1 m (`kits/paper_ab/ref_contrast2.py`: linear luminance divided by its own mean over one pattern
repeat, so the light falling across the wall drops out, then Michelson of the 10th and 90th percentiles): the photo's paper 0.115;
today's 0.29-0.30, 2.5-2.6 times it; -25 % 1.9-2.0 times; -33 % 1.7-1.8 times; -50 % 1.3-1.4 times. Lowering the contrast moves the
paper toward its reference, not away. (The photo is a 640 x 480 JPEG of 2002: its lens and compression soften fine lines, its tone
curve stiffens mid-tones; the comparison is of the coarse bands, which both resolve. PAT reads the photo's paper as no pattern: 0.2 %
of the picture, no stripe pair reaching dY 0.10.) The A24 film's set made the same call for its camera: "up to 50 camera tests to
avoid striation on camera" (VISUAL_RESEARCH_LOOKDEV.md).

**How it was rendered: one walk, every variant in the same frame.** A clone-only hook (`Assets/Scripts/CloneOnly/PaperAB/
FrontRoomsPaperAB.cs` in W/proj_unlock, master `kits/paper_ab/FrontRoomsPaperAB.cs`, Editor-only, inert without `-paperAB`; never
landed) rides main's autopilot (FrontRoomsMainScenePlaytest.RunBatch, seed 2554, `-autopilotTurnRate 160`, the walkable stair on as in
main since 10:37) and renders each capture once per variant in the same frame: before each render it sets the variant's inks on every
print material in memory (each material's own today inks pulled by k toward its own mean), renders the game camera (its lens, post,
MSAA 4, the game's render path), reads it back, and puts today's inks back before the frame goes on; so the variants differ by the
paper alone. Numbers frames have film grain and dithering off (a global volume with FilmGrain 0, the camera's dithering off, as the
survey's NoNoise); look frames keep the game's grain. Captures: stills every 2.5 s of game time on floors 1-3 (a look every third), a
film from floor 2's exit stair through floor 3 (60 fps under Time.captureFramerate, block means as FrontRoomsStairFilm writes them,
a 640 x 360 still every 6th frame, a full PNG every 2 s, a look every 6 s), and probes: from the eye the most square-on wall 5-9 m away
(16 directions) and a camera 1.0 m off that wall facing it. The same game with `-paperABHandheld` (the iPhone 16 Pro profile, 2622 x
1206, the handheld tier; stills every 0.3 s inside a stair) gives the phone frames; a third run takes desktop stills only inside the
stairs (every 0.3 s, today and the stair options). Scene 4 (SP3 s00, KIT s00) comes from the survey (FrontRoomsStructuresAssetSurvey,
noise off, placards off) once per variant with the five print materials' inks written by `kits/paper_ab/mat_variant.py`, main's files
back after every run (sha1-checked). The walker's floor-3 stop of 6.20 does not come back as a held wall: with the walkable stair on,
floor 3 begins at the stair's far door and the walker's 23 s stop (film 6.5-29.7 s) faces down a papered corridor (today 7-13 %, every
lower contrast 0 %); the held-wall row is the probes' lit wall at 1.0 m, a stricter view than 6.20's (67-71 % today against 50-51 %).
Every frame reported here was looked at.

**What PAT reads (Red's rule A: the share of the whole picture; 40 % held still, 25 % while the view swings back or a lamp
flickers; B = the worst window, a warning).** Numbers on the frames without grain; every tile on the sheet is the same instant.

*Desktop, the game (1920 x 1080):*

| view | TODAY | -25 % | -33 % | -50 % |
|---|---|---|---|---|
| a papered wall square on at 1.0 m under a lamp (probes 1-2, two moments, the live print on two keyframes) | **71.3 / 67.5 %** | **52.3 / 47.9 %** | **42.5 / 41.4 %** | 4.6 / 19.8 % |
| another wall at 1.0 m (probe 4) | **43.2 %** | 24.9 % | 16.1 % | 0.7 % |
| a Level 0 room with a door, 5.7 m (probe 1, far) / another far wall, 8 m (probe 4) | 19.0 / 25.0 % | 5.1 / 11.2 % | 0 / 2.2 % | 0 / 0 % |
| a Level 0 room (film 60 s) | **32.4 %** | 7.0 % | 4.0 % | 0 % |
| a Level 0 hall (still 21) | 20.8 % | 8.4 % | 2.8 % | 0 % |
| a corridor to a stair door (still 9) | **27.5 %** | 11.8 % | 3.5 % | 0 % |
| the 38 stills and film stills where the paper counts (today 10 % or more): max / median | 39.3 / 21.8 % | 23.6 / 8.3 % | 21.2 / 0 % | 5.1 / 0 % |
| of those over 25 % | 15 | 0 | 0 | 0 |
| B (the window, a warning): median, and how many over 25 % | 88 %, 38 | 50.5 %, 32 | 0 %, 15 | 0 %, 2 |

All 82 desktop still moments: none over 40 % in any variant (the held wall is a probe); over 25 %: 15 today, none at any lower
contrast. At -33 % the highest left (21.2 %) are the stairwell's block wall (below) and a C22 stair door on a papered wall (its frame
and push bar counted with the paper beside them); at -50 % only the block wall (21.2 %) and that door's hardware (5.1 %).

*The phone tier, the game (2622 x 1206):*

| view | TODAY | -25 % | -33 % | -50 % |
|---|---|---|---|---|
| a papered wall at 1.0 m under a lamp (probes 2-4 one pose, 7, 14, 15) | **37.8, 66.5, 59.3, 52.5 %** | 21.1, **45.2, 45.8**, 31.1 % | 18.6, 28.9, 36.0, 24.2 % | 4.9, 3.5, 14.5, 1.5 % |
| a Level 0 hall (still 150) | **28.8 %** | 18.2 % | 14.6 % | 0.4 % |
| a C22 stair door on the paper (still 6) | **29.2 %** | 20.9 % | 19.5 % | 8.5 % |
| the 34 phone stills where the paper counts: max / median, over 25 % | 39.4 / 18.0 %, 12 | 26.6 / 6.6 %, 2 | 19.5 / 0 %, 0 | 8.5 / 0 %, 0 |
| B: median, over 25 % | 84 %, 34 | 53.3 %, 29 | 0 %, 13 | 0 %, 1 |

(The phone run's playtest verdict is FAIL for a HUD check alone, "HUD off screen: room panel ... on a screen (-107, -80)": the forced
profile in a batch Editor without a screen; the run ended by its exits and every capture is the game camera's own render.)

*Scene 4 (the survey, noise off, placards off):*

| stop | TODAY | -25 % | -33 % | -50 % |
|---|---|---|---|---|
| SP3 s00, paper C (newpaper2), desktop | **30.4 %** | 10.9 % | 6.4 % | 2.5 % |
| SP3 s00, the game's paper (today mode), desktop | **29.7 %** | 10.0 % | 6.6 % | 2.1 % |
| KIT s00, paper C / today mode, desktop | **29.9 / 29.9 %** | 1.7 % | 1.7 % | 1.7 % |
| KIT s00 phone (2622 x 1206), paper C / today mode | **39.9 / 40.4 %** | 18.9 / 21.8 % | 0 % | 0 % |
| SP3 s00 phone, paper C / today mode | **25.7 / 25.2 %** | 6.8 / 6.4 % | 5.1 / 5.3 % | 0.2 % |

*The film (desktop, floor 2's exit stair, the change, floor 3 to its exit; 66.7 s, 4003 frames at 60 fps; PAT on the 640-px
box-mean stills every 6th frame, a floor of the full frame; the camera csv for still / flow / reversing):*

| film | TODAY | -25 % | -33 % | -50 % |
|---|---|---|---|---|
| PAT: worst frame | 51.2 % (a Level 0 room, flowing) | 26.9 % | 22.1 % (a tiled room, no paper) | 22.1 % (the same) |
| over its own limit (longest run) | **2.2 s** (0.6 s) | 0 s | 0 s | 0 s |
| over 40 % / over 25 % | 1.1 s / 12.7 s | 0 / 0.1 s | 0 / 0 s | 0 / 0 s |
| B over 25 % | 52.1 s | 20.4 s | 14.1 s | 6.9 s |
| flash_check.py (main, 449c6631): screen rule / window warning / per block | 1.5 / 4.5 / 7.5 | 1.5 / 4.5 / 7.5 | 1.5 / 4.5 / 6.5 | 1.5 / 4.5 / 6.5 |

The paper's contrast does not move the flash count: the worst second by the screen rule is 1.5 in every variant and the window's 4.5
(a warning) is the same lamps and edges; only the per-block count falls a step at -33 % and -50 %.

**At 1 m and at 6 m: is it still the Level 0 paper?** On the probes (the paper's own spread with the light taken out, and its mean
colour over the wall; `renders/paper_ab/data/paper_stats.json`, `ref_match.json`), looked at at full size:

| | TODAY | -25 % | -33 % | -50 % |
|---|---|---|---|---|
| print spread at 1 m, desktop (Michelson of Y over its local mean; probes 1 and 4) | 0.29 / 0.30 | 0.22 / 0.23 | 0.20 / 0.21 | 0.15 / 0.16 |
| the same against the founding photo's paper (0.115) | 2.5-2.6 x | 1.9-2.0 x | 1.7-1.8 x | 1.3-1.4 x |
| the wall at 1 m, desktop probe 1: L*, hue angle, chroma | 61.5, 94.5 deg, 33.1 | 61.9, 94.6, 33.2 | 62.0, 94.6, 33.2 | 62.2, 94.6, 33.2 |
| the wall at 1 m, phone probe 7: L*, hue, chroma | 50.2, 93.6, 30.4 | 50.5, 93.6, 30.5 | 50.6, 93.6, 30.6 | 50.7, 93.6, 30.6 |

The yellow, the wall's brightness and its chroma do not move (hue within 0.1 degree, L* within 0.7); only the print's spread does.
At 1 m every step is plainly the same chevron: the bands, diamonds, hairlines and field chevrons all there, the paper's fibre, mottle
and tobacco stains showing more as the print quietens; -50 % reads as the same paper printed fainter or sun-faded. At 5.7-8 m (the
probes' far views, the hall and room stills) today and -25 % read as a bold chevron, -33 % as a clear, calmer one; at -50 % the
chevrons are still there and still read as the Level 0 paper, but as a quiet texture rather than a graphic: the honest cost of -50 %
is that far walls lose the print's punch. The lamps, the ceiling and the carpet do not change, so the room reads as Level 0 at every
step.

**The stairwell's block courses (the walkable stair, ours: Resources/Surfaces, Scripts/Rendering/Stairwell).** Since 10:37 the stair
ships; 6.20 counted its painted block walls under the turn landing's wall lamp at 26.6-30.4 % (6 pairs: the joint lines, their lit
lower lips and shadowed upper edges lifted over dY 0.10 where the lamp grazes the wall). Two options, rendered by the same hook in the
same frames as today, only while the player is inside a stair:
- **S1, the joints' relief at half:** `Stair_BlockWalk.mat` `_BumpScale` 1 -> 0.5 (the walkable shell's own block material; the
  albedo, the pores and the light unchanged). The joints stay drawn lines; their grooves catch half the light and shadow.
- **S2, the turn lamp off its wall:** the turn landing's two spots 0.25 m further from the +x wall (9 cm -> 34 cm off the fixture
  face), so they graze it less.

| stair views (desktop, 115 stills inside the stair, both transits, every 0.3 s) | TODAY | S1 relief half | S2 lamp 0.25 m out |
|---|---|---|---|
| PAT: max / mean | **32.0** / 5.4 % | 17.0 / 2.8 % (the 17.0 is not the blocks: the same view reads 17.0 in all three) | **37.8** / 5.5 % |
| over 25 % / over 10 % | 6 / 15 | 0 / 2 | 5 / 16 |
| B: median, over 25 % | 32 %, 59 | 0 %, 46 | 32 %, 59 |
| the turn landing's wall under the lamp (still 74) / the far wall from flight 1 (still 20) | 32.0 / 25.4 % | 0 / 0 % | 0 / 31.9 % |
| the stair stretch of the film (the first 323 frames): flash screen rule / window warning | 0.5 / 4.5 | 0.5 / 3.5 | 1.0 / 3.5 |

S1 takes every block-course view to 0 %: the joints stay drawn lines, a little shallower; at 1-2 m the wall still reads as painted
block (looked at against today at full size). S2 trades one wall for another: the turn landing's own wall goes quiet, the far wall
takes more of the spots' light and its courses read stronger (31.9 %, the worst 37.8 %). The phone tier (one unshadowed spot) shows no
block-course pattern in 100 stair stills; S1 and S2 change nothing there.

**What a player sees, step by step** (the sheet's tiles):
- **TODAY.** The bold Hard edge print: olive bands and chevrons with crisp light and dark edges, the pattern first, the room second.
  Held close the wall is all stripes (a lit wall at 1 m: 67-71 % of the picture on the desktop, 52-67 % on the phone; limit 40);
  halls, rooms and corridors 20-32 %, over the 25 % that applies whenever the view swings back or a lamp flickers; the film is over
  its limit for 2.2 s.
- **-25 %.** The same paper with the dark bands lifted a little: calmer at a distance, but up close the stripes still fill the
  picture (45-52 % at 1 m). Halls and rooms 5-24 % on the desktop; two phone views at 26-27 %.
- **-33 %.** Visibly softer, the chevron still crisp at 1 m and clear at 6 m. A lit wall held at 1 m sits on the line on the desktop
  (41-43 %, over 40 by 1-3 points), under it on the phone (19-36 %); every other view 0-21 %.
- **-50 %.** A fainter, older print: the same shapes, softer, the paper's grain and stains showing through. Plainly the Level 0
  chevron at 1 m (0.7-20 %, under even the moving limit); from 6 m on the chevron is a quiet texture rather than a graphic. Closest
  to the founding photo (1.3-1.4 times its print contrast; today 2.5-2.6 times).

**For Red: the options as a player feels them, with their cost** (nothing changed in main; the paper's look is 动画和动态图形模型技术's,
its files sit in 游戏视觉's paths):

| option | what the player feels | Red's rule A | the cost |
|---|---|---|---|
| TODAY | the bold chevron, the pattern first | a lit wall held close 43-71 % (limit 40); halls, rooms, corridors 20-32 % (limit 25 while the view swings); film 2.2 s over | none |
| -25 % | the same paper a little calmer; up close still all stripes | held lit wall 45-52 % (over 40); walking views up to 24 % desktop, 27 % phone; film 0 s | the change below |
| -33 % | softer, the chevron crisp at 1 m and clear at 6 m | held lit wall 41-43 % on the desktop (over 40 by 1-3 points), 19-36 % on the phone; everything else 0-21 %; film 0 s | the change below |
| **-50 % (REC)** | a fainter, older print, plainly the same chevron at 1 m, a quiet texture at 6 m and beyond | every view under 25 %: held wall 0.7-20 %, walking views 0-8.5 %, scene 4 0-2.5 %, film 0 s | the change below |

The change, whichever step: **a palette change, as rendered here**. The four inks of `LobbyPrint` and `ColdPrint` in
`Assets/Editor/Rendering/FrontRoomsRenderSetup.cs` and the five print materials it writes (L0_Wallpaper, L0_Wallpaper_Shift,
Exit_Wallpaper, Paper_Scrap, Paper_Peel) take the pulled values (`kits/paper_ab/ink_pull.json`; at -50 % Lobby ground #C9B974, mid
#B6A560, deep #A09255, cream #D2C382 for today's #D2C27C / #AC9A52 / #766A34 / #E3D594; Exit #A6B7AD / #93A49A / #808F87 / #B2C2B8);
`Tools/lookdev/gen_surfaces.py`'s LOBBY_PALETTE / COLD_PALETTE follow for its previews. No texture, no import, memory unchanged, the
shader unchanged; every print frame, the cue and every mip follow, scene 4's paper C too. Made on the wallpaper line's word and Red's
pick, then one re-measure with this chain (the game run, the survey, PAT and the flash count: about 25 minutes of Unity). Or **a tone
pass on their print texture** (Tools/print: the eight keyframes K00-K07 re-toned by the same pull in density and cream, re-encoded
through print_encode, the array and `_PrintTex` rebuilt by FrontRooms > Rendering > Build Print Array): the same look within the
encoding's rounding, more work, memory unchanged; its one gain is a choice the palette cannot make, keeping the sixteen cue slices at
today's contrast so the wall cue stands out more against a quieter paper (a question for the cue's owners). The flash count does not
change either way (1.5 by the screen rule in every variant).

**Recommendation: -50 %.** It is the only rendered step that keeps every view under Red's rule A, the wall held close included and
with a margin, on the desktop and the phone, and it moves the print toward the paper of the founding photo instead of away from it,
while the yellow, the wall's brightness, its grain and the print's shapes stay. Its honest flaw: from 6 m on the chevron reads as
texture more than graphic. If Red wants more of the print's punch, -33 % passes every walking view, the phone and the film and misses
only a lit wall held at 1 m on the desktop by 1-3 points; a step between the two (about -40 %) was not rendered and needs one more run.
For the stairwell: **S1** (one value in our `Stair_BlockWalk.mat`, `_BumpScale` 1 -> 0.5; the look keeps the block, the joints a
little shallower close up). Staged as `W/apply/stair_block_relief` (mkapply from `stairwell/overlay_block_relief`; Stair_BlockWalk.mat
5c53d577 -> 86e6d7cd, its .meta kept; DRY RUN OK on main, FR GATE OK with no code, 0 overrides; not applied). It is ours and needs no
other line; it changes no flash count by the screen rule (0.5 in the stair stretch) and lowers the window's warning there (4.5 -> 3.5).

**Files.** Kit (`W/structures_assets/kits/paper_ab/`): `ink_pull.py` (+ `ink_pull.json`: the mean weights, every variant's inks per
material, the print's own spread), `ref_contrast.py` / `ref_contrast2.py` (the photo against the game), `FrontRoomsPaperAB.cs` (+ `.meta`,
`PaperAB.folder.meta`: the clone-only hook, master), `paper_ab_config.txt` (the variants), `mat_variant.py` (a variant's inks into the
clone's five print materials, or main's back), `run_paper_ab.sh` / `run_paper_ab_stair.sh` (the Unity jobs under the slot rule),
`paper_ab_measure.py` (PAT, flash_check, the paper's spread and colour), `make_paper_ab_captions.py` + `paper_ab_views.json` ->
`paper_ab_captions.json` -> `make_paper_ab_sheet.py` (the sheet). Renders `renders/paper_ab/`: `game_desktop/` (stills, look, film with
seg1.bin / json / csv per variant, probes, probes_look, autopilot), `game_handheld/`, `stair_desktop/`, `scene4_<variant>_{desktop,look,
phone}/`; data `renders/paper_ab/data/` (stills.json, probes.json, scene4.json, films.json, film_<variant>.json, paper_stats.json,
ref_match.json). Logs `logs/paper_ab/`. Sheet (Shot format, FOR RED, ALL LABELS FIT, every tile looked at):
`to_main/Documentation/research/stairwell/images/paper_contrast_ab.jpg` (+ `_fit.txt`), for main's `research/stairwell/images/`. The
clone: main's files everywhere (synced at each take, sha1-checked, journalled); the five print materials put back to main's after every
job (Unity re-saved them at the end of each Play run: sha1-checked and restored); the hook left in the clone-only folder
`Assets/Scripts/CloneOnly/PaperAB/` (inert without -paperAB).

**Resume.** Nothing landed. For the paper nothing to land from this line until Red picks; then a small palette package in our paths on
the wallpaper line's word, and one re-measure: `JOBS="game_desktop survey" zsh kits/paper_ab/run_paper_ab.sh` with the new inks as
today's in the materials (about 25 minutes of Unity under the slot), `W/venv/bin/python -B kits/paper_ab/paper_ab_measure.py`, the sheet
(`make_paper_ab_captions.py`, `make_paper_ab_sheet.py`). For the stair: land `W/apply/stair_block_relief` (`bash W/apply/stair_block_relief.sh --apply` after the parent's CLAIM; one value) and add a combined-test row (the stair's block walls by PAT under the turn lamp, desktop).

**The parent, 2026-11-12 13:4x.** The sheet is in main as `images/paper_contrast_ab.jpg` (+ `_fit.txt`). The paper's contrast goes to Red with it; the stairwell's S1 (`W/apply/stair_block_relief`, ours) waits for the same answer.

**Red's answer (2026-11-12, this line's chat, plain user turns): 14:20:14 "降三分之一", then 14:21:14 "别降三分之一，降四分之一把".** So the paper goes **-25 %** (the P25 column above). Landed 14:24 (`fr land`, FR GATE OK, 1 override): `Assets/Editor/Rendering/FrontRoomsRenderSetup.cs` LobbyPrint #D2C27C / #AC9A52 / #766A34 / #E3D594 -> **#CEBE78 / #B1A059 / #8D8047 / #DBCC8B** and ColdPrint #AFC0B6 / #87998F / #56655E / #C5D3C9 -> **#ABBCB2 / #8D9F95 / #6D7C75 / #BCCBC1**, and the same inks in `Resources/Surfaces/` L0_Wallpaper, L0_Wallpaper_Shift, Paper_Scrap, Paper_Peel and Exit_Wallpaper (.mat; within 1/255 of the rendered P25, which used unrounded inks). The print texture, the paper layer and the shader are unchanged; the cue and the live keyframes soften by the same quarter. What -25 % leaves over the pattern limits, from the renders above (Red chose it knowing them): a lit wall held still at 1 m reads 47.9-52.3 % of the picture on desktop and 21-46 % on the phone (limit 40 %); phone walking views up to 26.6 % (25 % while the view swings back); desktop walking views at most 23.6 %; the film 0 s over its limit (2.2 s today); scene 4's SP3 with paper C 10.9 %. The flash count does not change (1.5 by the screen rule). The stairwell's S1 (`W/apply/stair_block_relief`, Stair_BlockWalk `_BumpScale` 1 -> 0.5) landed 14:22 with it, as offered at 13:5x. The wallpaper line (动画和动态图形模型技术) is told; combined test rows paper-25 and S1.

### 6.22 Our photosafety rows under the whole-screen rule (2026-11-12)
<!-- staged for Frontrooms3D/Documentation/research/stairwell/80_stairwell_a_production.md as 6.22, after 6.21 (PAPER-AB's staged paper_ab.md; after 6.20 if 6.21 has not landed) -->

This is stage REREAD of 游戏视觉 (workflow wf_8e1761f9-e05 of local_a9a1dce2, account B), run 2026-11-12 10:56-11:40. It ran no
Unity and made no renders. Every number below is read from films and captures that were already on disk. It is 6.19's
follow-up 4: "The other open photosafety rows were counted by the window ... They can be re-read by the screen rule from
their films, with `flash_check.py` in a separate stage, keeping the window readings as warnings."

#### The rule

Red, in 游戏视觉's chat, 2026-11-12 09:54:12 PST (plain user turn): "全部按推荐". This was the button answer to
'两件待定的事都按推荐做吗？', and its first item was criterion A: a flash counts when it covers a quarter of the WHOLE
screen; the per-lamp tests and Reduce Flashing stay as they are; the window reading (WCAG 2.3.1's 10-degree field, the rule
from 2026-11-04 to 11-12) stays as a warning. 6.19 has the count in full.

#### How the films were read

- **The tool** is main's `Tools/lookdev/flash_check.py` 449c6631 (landed 10:49), through its own `readings()`: the screen
  reading is the rule, the window reading is the warning, and the per-block count is printed beside them. It ran with
  python -B and read main only.
- **Each film was loaded the way it was counted then**, so that the window reading can be checked against the record:
  - scene 4's frame folders as `tools/g2light_flash_all.py` loads them (30 x 18 block means of linear light, 60 fps);
  - the door captures as zone_doors' `bb_flash.py` loads them (640 x 360, 30 fps), with the same door windows (1.5 s
    before the latch to 4.5 s after) and the same 84-92 s window;
  - MP4 films at full size, streamed (the arithmetic of `load_film`, without holding a whole film in memory);
  - the Run! T9 captures and the stair segments with `load_bin`.
- **The LW4 stair films** were counted by 关卡设计's `count.py` with our drop-in (da1cb0ae; a copy in
  `kits/flash_reread/count_dropin`), with `FR_FLASH_LOOKDEV` set to main's `Tools/lookdev`. Nothing was written under
  `~/FrontRoomsMapWork`.
- **What was read:** 790 reads of 785 films and captures, 978 windows, and 68 `count.py` windows in 6 stair films.
- **The check:** the window reading now equals the reading recorded then on all 695 of scene 4's films, both the general
  window and the per-block count (0 differences). The Run! captures, the title films, the ride, the door windows and the
  look demo's master give their recorded numbers back too. Three numbers differ, and each has a reason (see "Where a record
  does not come back" below).
- **Worst second:** where the screen reading is above 0, the cell gives the start of the 1 s that holds the most
  whole-screen events (`max_per_second`'s own test). Where it is 0, the notes give the largest share of the frame that
  changes together, and when. An event needs 25 %.

#### The rows

Scene 4's films are under `W/structures_assets` (`g2_light/renders/...`, `renders/...`, `stairwell/renders/...`); "main's"
means `Frontrooms3D/Documentation/research/...`. Every number is the general reading unless it says red. "window then" is
the record, which the window reading now repeats; "screen now" is the rule.

| row | place | film | window then | screen now | verdict | what it unlocks | owner |
|---|---|---|---|---|---|---|---|
| 1. LW0, image 1 today | scene 4: SP1 s00-s04 and the court, SP2 s00 / s08, SP6 s00 / s04 / s07, KIT s02 / s05; the game's lamp modes, the pool grid lens at 0.4, placards out, 152 deg in 3 s (76 deg/s) | `W/structures_assets/g2_light/renders/g5_flash_a` (13 films, 11-12 07:4x) and G5's state B (`g5_flash_b` to `_b_4`, 52) | SP1 5.5 (s00), 5.0 (s03), 4.0 (s01), 3.0 (court, s04), 2.5 (s02 eye); SP6 4.5 (s00), 4.0 (s07); SP2 1.5; KIT s05 4.5 | 0.0 at every stop, both states | PASS | §5 0zd's "Key I stays OFF until all three stops are <= 3" is met: SP1, SP2 and SP6 all read 0.0 | 光影水反: nothing to flip (key I is already Recommended: `FrontRoomsStructuresWater.cs` cfcb434f, `GlowDefault = 5`) |
| 2. LW0 key I pairs | every SP1 / SP2 / SP6 stop, key I Off and Recommended, the game's modes and every lamp steady | `g2_light/renders/lw0_keyi` (64, 11-10 15:53, lens 0.4) | SP1 5.5 (s03), 5.0 (s01; the court with key I on), s02 eye 2.0-3.5; SP2 3.0 (s09); SP6 4.5 (s00, s07 eye) | 0.0 in all 64 | PASS; key I adds no event by either count | the owners' open rows of §5 0ze close: the grid edge and the wall boxes' scallops, the slide channel, the tile jambs, B2's treads. They stay as window warnings | 灯具适配, 夸张结构调研与设计: nothing to do |
| 3. LW0 before the dim | the same stops: G2rd.3 (lens 1.8), G2dr.2 (lens 0.2), G2-d (G2dr.6) | `g2r_gate` and `g2r_diag` to `_diag3` (86), `g2d_lw0` (40), `g2d_flash` to `_flash4` (97) | SP1 7.0 (s00, the placard in view); s02 eye 5.5 / 6.0 steady; SP6 4.5-5.0; s02 eye at 0.2: 4.0 | 0.0 in all 223 | PASS | rows 4-6 | - |
| 4. The pool grid's L03 lens at 0.4 | SP1 s02 at eye level | `g2r_diag` base / steady (lens 1.8) and `_l03_0.5`; `g2d_lw0` (0.2); `lw0_keyi` (0.4) | 5.5 / 6.0 at 1.8; 3.0 at x 0.5; 4.0 at 0.2; 3.0 at 0.4 | 0.0 at every lens level | the dim was set by the window count alone | a question for Red: the pool grid's L03 back to Level 0's 1.8, or kept at 0.4. It was his 方案A, so nothing changes without him | 灯具适配 (`FrontRoomsTrofferKit.cs` 3082fe72 :57, `PoolGridLensDefault = .4f`) + Red |
| 5. B2's step and landing lights at half; a pool room's one or two boxes held steady | SP6 s07, the dome hall deck by B2 | `l2`, `l3`, `l4`, `g2a_b2` to `_b2v5` (B2 full, half, off, wide; 76 and 120 deg/s) | full 4.0, half 3.0, off 2.0 (the review); the variants 3.0-5.0 | 0.0 in every variant | both were set by the window count alone | B2 back to full, and the boxes' modes, are the owners' look call now, not a photosafety one | 夸张结构调研与设计 (+ 关卡设计): `FrontRoomsStructuresPoolTerrain.cs` 294de4c1 :621-623 (`b2 = kit.New ? .5f : 1f`), `FrontRoomsStructuresKit.cs` 51ec8024 :1721-1722 |
| 6. Scene 4's placards out of the count | SP1 s00 | `g2r_gate` s00, `g2r_diag3` | 7.0 in view, 4.5 hidden | 0.0 either way | the exclusion (§5 0zd (2)) no longer changes a verdict | nothing | - |
| 7. The pool fluorescents steady until 0d | 0d is the look demo's walk in the map's pool hall (image 2's); image 1's beach water; the pool troffers forced to Stutter (LC-2) | `W/demo/edit/flash/p1_from_master.mp4` (0d's own clip), `W/demo/segments/pool_p1.mp4`, `l4` and `g2a_light*` (beach water), `l2` / `l3` / `g2a_light` (lc2) | 0d 4.0 (11.47-12.22 s); the segment 3.5; beach water 0.0-1.0; LC-2 0.0 | 0d 0.5 (one cut, 14.2 s), its turn back 0.0; beach water 0.0; LC-2 0.0 | 0d is closed by the rule | ask 5's condition ("the pool districts' fluorescent lamps stay steady until ... (0d) is fixed") is met: the pool districts' troffers may roll the game's lamp modes like every other district, after one film per pool stop with the modes on | 夸张结构调研与设计 + 关卡设计 (`FrontRoomsStructuresLook.cs` bc0ab1fd :647: steady in districts 1, 2 and 6); ours: the film, and the comment in `FrontRoomsStructuresLampModes.cs` da7d7407 |
| 8. LW3 lens A/B | SP1 s02 / court / s03, SP2 s08 / s09, SP6 s00 / beach / s07, SP3 s00, SP5 s02, SP4 s06 | `g2_light/renders/lw3ab` (66: Today, Tied 0.55, Tied 1.0; game and steady) | the tied states 5.0-5.5 at SP1 s02 eye (Today 2.0 / 3.0) | 0.0 in all 66 | the tie's photosafety FAIL was the window's | nothing: Red kept Today (§5 0zg), and the look was half of that pick. If LW3 is ever reopened, flashes no longer separate the states | 光影水反 (their A/B key), ours |
| 9. The G2 light review, G2-a, G2-b | SP1 / SP2 / SP6: the beach water, the falls, the flume, the cascade, the court, B2's variants | `l1` to `l4` (83), `g2a_*` (91), `g2b_*` (15) | up to 5.0 (B2's deck at 120 deg/s; SP1's eye and court) | 0.0 in all 189 | PASS | nothing | - |
| 10. The ride (G2rd.5) | SP1's slide, E to the catch pool | `renders/g2r_films/ride_SP1.mp4` (30 fps) and both frame runs | 3.0 | 1.5, from 3.03 s | PASS | nothing | - |
| 11. G1's lamp modes and walks | HUB, KIT, SP3, SP4, SP5 | `renders/g1r_k1b`, `renders/g1x_k1` (19 MP4s) | up to 2.0 (SP5 s00) | 0.0 | PASS | nothing | - |
| 12. G3's lamp modes and LC-2 | SP3, SP4 | `renders/g3r_films`, `g3r_films2` (12) | up to 2.0 (the pair nearest the camera, SP3 s00) | 0.0 | PASS | nothing | - |
| 13. G4: SP5's lamp modes, the HPS dips, the trip | SP5 | `renders/g4r_films` (7) | up to 2.0 (s00) | up to 0.5 (one step: both heads out at 2.0 s; the trip and power back) | PASS | nothing | - |
| 14. LW4 step 1 (surface_detail 6.8) | scene 4's 5 s films OFF / ON; the game's stair films OFF / ON | `renders/lw4p_g3r_off`, `_on` (8); `renders/lw4p_film_off`, `_on` (count.py, and each segment whole) | 0 / 0; the stair whole / ST10 / ST11 / far-1s 4.5-5.0 / 2.5 / 4.5-5.0 / 4.5-5.0 | 0.0; the stair 1.5 / 1.0 / 1.5 / 1.0-1.5 | PASS | nothing | - |
| 15. LW4 step 3 and C22's vestibule (6.9, 6.10) | scene 4's 5 s films TODAY / BOX / BOTH; the game's stair films; the vestibule dolly | `renders/lw4ab_g3r_*` (12), `renders/lw4ab_film_*` (4 films, 11 segments), `renders/lw4c22_hook_*` (3) | 0 / 0; the stair 3.0-3.5 by window, each whole segment 3.5; the vestibule 0.5 | 0.0; the stair 1.5 at most; the vestibule 0.0 | PASS in every state | nothing (BOX landed 10:43) | - |
| 16. LW8's wet deck | SP1 and SP6: the splash, the walks drive off / on | `renders/lw8_look` (6) | 0.0 | 0.0 | PASS | nothing | - |
| 17. The stair's early films (6.9, 6.12) | the change, the turn, the light, the ramps (states since replaced) | `stairwell/renders/unity/walk`, `walk2`, `walk4`, `ramp/*` (21) | 2.0-4.5 | 1.5 at most (the floor change, from 3.38 s) | PASS | nothing; the stair's rows today are 6.19's | - |
| 18. Run!'s alarm, look B (C3.10) | the trip, B's 12 pulses, Reduce Flashing, the film's walk, sprint, turn and reset | `W/run_red/renders/t9` (six T9 captures) | the film 3.0 general, 3.0 red (R-G-B), 1.0 red WCAG 2.2; B's train 1.0, red (R-G-B) 1.5 | the film 1.0 general (from 1.43 s, the trip), 2.0 red (R-G-B), 0.0 red WCAG 2.2; the train 0.5, red 0.0 | PASS, with a margin | C3.10's "if the trip or the sprint goes over 3, soften the band's edge (frontSpeed or the 0.06 s drop) for every look" does not arise | ours (the combined-test T9 row stays, read by the screen) |
| 19. The title stream's renovation (TITLE_SEQUENCE.md) | Tour and Descent, desktop and phone: the pool reveal, the waiting room, Run! B's ELECTRICAL ROOM door | `W/level_space/title_pool/films`: `after_*` (round 4, as landed), `after1_*` to `after3_*`, `now_tour_desktop` (main before) | Tour desktop 2.5, phone 3.0; Descent desktop 3.0, phone 2.0; the uncapped pool reveal 3.5 (AFTER-2, 70-85 s); main before 4.0 (77.2 s) | 0.0 in every landed film and window; the uncapped and older films 0.5 at most (one event at the pool reveal: 77.97 s desktop, 78.63 s phone, 25-29 % of the frame) | PASS | `StrikeCapped` (one flick a lamp in the pool rooms and the waiting room) was set by the window count alone; keeping it is now a look call | ours (`FrontRoomsRoomStream.TitleRooms.cs` d86034d7 :104-111, :685-689) |
| 20. The title's door swings and the look demo (surface_detail 5.3) | title door 1 (the Office) and door 8 (into the pool room); the demo film | `W/demo/renders/film_title` (the 11-05 title at 60 fps, before the renovation), `W/demo/edit/flash/titles_from_master.mp4`, `W/demo/master/look_demo_master.mp4` and its 640 x 360 decode, main's `research/surface_detail/video/look_demo.mp4` | door 1 2.5-3.0; door 8 3.0 (4.0 on the raw title frames); the demo 3.0 on the master | doors 1 and 8 0.0; the demo 0.5 (one cut, 13.18 s) | PASS | B7's "doors 1 and 8 already sit at the 3.0 limit" closes | ours |
| 21. The double doors, Part A (A11.3) | Tour doors 0-8, Descent door 3, the swings | `W/zone_doors/captures/ra`, `fa`; main's `research/double_doors/video` | Tour 2.5; door 4 (Run!) 2.0; Descent door 3 0.0; the deliverables 2.5 at most | 0.5 at most (a film's first frames; in the station swing, the leaves clearing both halves at 2.1 s) | PASS | nothing | - |
| 22. The double doors, Build B (B7) | door 8 (the pool to Level 0 room 9), door 7, Descent doors 5 / 6 / 7 | `W/zone_doors/captures/bb1`, `bb2`, `bb3` | door 8: PD-A 3.5, V2 3.5, V3 3.0, PD-B 3.0, PD-C 3.0, TODAY 2.5; door 7 2.0; Descent 2.5 / 2.0 / 1.0 | door 8: PD-A 3.0 (V1-V3), PD-C 3.0, PD-B 1.5, TODAY 0.0; door 7 0.5; Descent 0.0 | at the limit when room 9 strikes as today | row 23 | - |
| 23. The pool doors go live (B13.4, B14.7) | Tour door 8, PD-A | `captures/bb2/tour_v1` (room 9 as today), `rb1/tour_pda` (room 9 with the title's one-flick cap), `rb1/tour_pda_c0` and `fb1/tour_pda_c0` (no flick; Fix B's F1 frame), main's `video/double_doors_tour_all.mp4` | 3.5; capped 3.0; no flick 1.0; Fix B 2.0 (its 87-88 s 3.0); the film 2.0 | 3.0 (six events 88.00-88.87 s); capped 1.0 (88.03 s); no flick 0.0; Fix B 0.0 (87-88 s 0.0); the film 0.0 | under 3.0 only once room 9's strike is bounded | §5 0z's sequence stands: the no-flick rule, door 8 re-measured on the real code, then `PoolDoorsLive = true`. B14.7's "if it is 3.0 or more, Red picks between the F1 frame and Build B's course aqua" does not arise (0.0). These doors are not image 2's (§5 0zb) | ours (`FrontRoomsRoomStream.TitleRooms.cs`; `FrontRoomsDoubleDoorKit.Zones.cs` ac4633d3 :68) |
| 24. The double-door films (B13.3, B14.7) | the four films in `video/` (Fix B's re-shoots) | main's `research/double_doors/video` | tour 2.0; descent 2.0 (Renders B's file 3.0); swings 1.0 / 0.0 | tour 0.0; descent 0.5 (its first frames); swings 0.0 | PASS | nothing | - |
| 25. Rows with no film left | the W1 warning lamps (lamp_warn C10 and the M2 re-check, 10-22), the station TV with W1 (VL331, VL358, G14), run_b's T9 / T10 (48 x 27 grids, 10-2x), the Run! house lights' flasher (a pixel count on a still) | gone: `W/lamp_warn_c10`, the station and run_b captures | PASS (W1 2.0 a lamp at most; G14 2.0; run_b's corridor reset C1 4 with Reduce Flashing off, map only) | needs a render | - | the per-lamp tests (M2's limiter) are what rule A keeps; run_b's reset is replaced by C3.10's film, whose reset (14 s) reads 1.0 by the screen | ours, a render only if a screen number is asked for |

#### What the rule settles

- **Nothing that was read counts over 3 by the screen.** That holds for all 790 reads, all 978 windows and all 68 stair
  windows (row 25's rows have no film left to read).
  The highest reading is 3.0: door 8 with PD-A's white leaves (or PD-C's aqua) while room 9's lamps strike as today, in
  12 windows of 5 films. The second highest is 1.5: the ride, the LW4 stair films and the stair's early films.
- **319 films counted over 3 by the window.** They all stay in the record as warnings, marked as such.
- **Scene 4 reads 0.0 in every turn film** (582 of them). At 76 deg/s the largest share of the frame changing together is
  20.0 % (SP1 s03); at 120 deg/s it is 23.7 % (SP6 s01). The hall's contrast sweeping past covers less than a quarter of
  the screen at these speeds. Faster turns move more of the frame at once (6.19: the stair's 300 deg/s walker reached
  26-27 %). A 300 deg/s turn in image 1's pools has not been filmed.
- **Red flashes:** the WCAG 2.2 red reading is 0.0 everywhere. The older (R - G - B) x 320 reading is 2.0 in the Run!
  film (45 % of the frame at the reset, 14.0 s) and 0.5 in the look demo; every other film reads 0.0.
- **The single events of 0.5** in the edited films are cuts between shots. I looked at the frames on either side: pool
  into pool ceiling at 13.18 s on the demo's master; the title's Office into its Run! room at 15.08 s on the old master's
  titles; 0d's clip at 14.2 s. The title's frame run has one splice at 91.6 s (the walk after Space into GlassRT's first
  stand). In the door captures, 0.5 is a film's first frames; in the station swing film it is the dark leaves leaving the
  frame edges of both halves as the pair opens (2.1 s).

#### Red's earlier conditions, read by the screen

- **§5 0zd** (2026-11-10 12:23:46, "方案A（推荐）"; the condition as §5 records it: "Key I stays OFF until all three stops
  are <= 3"): **met.** SP1, SP2 and SP6 read 0.0 at every stop, on main's code of 11-10 (key I pairs) and of 11-12 (G5's
  state A). The stops the condition was written about: SP1 s02 at eye level 0.0 (2.0-3.5 by the window), SP6 s07 0.0
  (4.0-4.5), SP2 s08 0.0 (1.0-2.0) and SP2's worst, s09, 0.0 (3.0). Key I has been on since 11-10 16:22, when 光影水反 set
  its Recommended default under §5 0ze ("key I is judged by the flashes it adds"). That default now meets 0zd as written,
  so there is nothing to flip.
- **§5 0z** (2026-11-07 21:52:22, "全部按推荐"; recorded there as "PoolDoorsLive goes true only after room 9's strike
  flicker is removed and door 8 re-measures under 3.0"): **not met by the rule alone.** With room 9 striking as today, door
  8 reads exactly 3.0 by the screen. That passes the rule but is not "under 3.0": six whole-screen events from 88.00 s,
  with 63 % of the frame changing at 88.17 s as the white leaves carry every flick. The one-flick cap that the title already
  uses in its pool rooms, applied to room 9, takes it to 1.0, and no flick takes it to 0.0. Red's words name the flicker
  removed, so the order stays:
  1. the no-flick reveal for a room entered through a live pool door (`TitleRooms`, beside `StrikeCapped`; B13.4's REC);
  2. door 8 re-measured on the real code, by the screen (expected 0.0, as `tour_pda_c0` reads on both shoots);
  3. `PoolDoorsLive = true`.
- **§5 0zb** (2026-11-07 21:58:37): the pool doors are not image 2's pool group. They are the title stream's pool-room
  doors: `FrontRoomsDoubleDoorKit`'s Pool zone, built only by `FrontRoomsRoomStream` and its `TitleRooms` (no map caller).
  0zb does not hold them back. 0d's own place, the map's pool hall that the look demo walked on 11-05, belongs to image 2's
  family; it stays as it is.
- **§5 0z, ask 5** (the structures plan's recommendation Red took: "the pool districts' fluorescent lamps stay steady until
  the glint photosafety finding (0d) is fixed", structures_assets 20_research.md): **met.** 0d's own clip reads 0.5 by the
  screen (one cut), its turn back 0.0, image 1's beach water 0.0, and the pool troffers forced to Stutter 0.0.
- **§5 0zg** (2026-11-11 12:54:32, "保持现在（推荐）"; "neither tied state (x0.55 / x1.0, both over 3 at SP1 s02) becomes the
  default"): the "over 3" was the window's (5.0-5.5). By the screen all three states read 0.0. Red's pick stands on the
  look: Today shows the tubes and the prism lines.
- **§5 0ze** (2026-11-10 15:49:04, "保持现在亮度"; "the remaining SP1 / SP2 / SP6 flashes go to their owners as open
  photosafety rows"): those rows close (rows 1-3). The exposure stays as Red kept it.
- **§5 0zd (2)** (the placards stay out of the count): the placard view reads 0.0 either way.
- **§5 0n** (2026-11-04 20:0x, "用我们自己的检查"; B ships): B keeps a margin by the screen. The film reads 1.0 general and
  2.0 red (R-G-B), where the window gave 3.0 and 3.0.

#### Lamps that were limited only by the window count

Each of these was set to bring a window reading to 3 or under. By the screen, every case reads 0.0 with or without the
limit. None is changed here.

1. **The pool grid's L03 lens** at 0.4 of the drive (`FrontRoomsTrofferKit.cs` 3082fe72 :57). This is Red's 方案A item
   (1), so it is Red's to undo. At 1.8 the s02 eye view reads 0.0, with 13 % of the frame changing at most.
2. **B2's step and landing lights at half** in NEW (`FrontRoomsStructuresPoolTerrain.cs` 294de4c1 :621-623). The
   comment there gives LW0's window count as the reason.
3. **A pool room's only one or two boxes held steady** (`FrontRoomsStructuresKit.cs` 51ec8024 :1721-1722: "SP6's dome
   hall: a failing south box made its B2 deck flash, LW0"). The owners may also keep it for the look: no hall left dark by
   a failing box.
4. **The pool districts' troffers held steady** (`FrontRoomsStructuresLook.cs` bc0ab1fd :647), until 0d. 0d is closed.
5. **The title's `StrikeCapped`** in the pool rooms and the waiting room (`FrontRoomsRoomStream.TitleRooms.cs` d86034d7).
   Main's reveal before the cap reads 0.0 by the screen (4.0 by the window), and AFTER-2's uncapped reveal 0.0 (3.5 by
   the window).

These are not window-only, and they stay:

- room 9's no-flick rule for the pool doors (Red's condition);
- the per-lamp limiters: `FrontRoomsMapWorld`'s M2, `FrontRoomsStructuresLampModes`, and the FixtureTick and RunRig tests;
- Reduce Flashing.

#### Actions, each with its owner (no flag was changed here)

1. Close §3 item 5's LW0 line in `handoff/visual.md` and mark the owners' rows closed: **the parent (游戏视觉)**.
2. Tell 光影水反 that §5 0zd's condition is met by the screen, so key I needs nothing: **the parent**.
3. Tell 灯具适配 and 夸张结构调研与设计 that their LW0 rows close by the screen, and stay as window warnings: **the parent**.
4. Ask Red whether the pool grid's L03 goes back to 1.8 or stays at 0.4: **the parent**, with **灯具适配**.
5. B2's lights back to full, and a one- or two-box room's modes: **夸张结构调研与设计** (+ 关卡设计), as a look call, with one
   film of ours after.
6. The pool districts' troffers on the game's modes (`Look.cs` :647): **夸张结构调研与设计 + 关卡设计**, by contract; one film
   per pool stop with the modes on: **ours**, one Unity job.
7. The pool doors: the no-flick rule, door 8 re-measured by the screen, then `PoolDoorsLive = true`: **ours**, a small
   package and one Unity job.
8. `StrikeCapped`: keep it (the look) or lift it: **ours**, only if someone asks.
9. The combined test's T9 row (Run!, 60 fps, the phone tier), read by the screen: **ours**.
10. Optional renders, **ours**: LW0's turns under BOX (step 5 landed after these films; 6.9 found the pools unchanged
    under BOX, and its SP1 s02 film reads 0.0 by both counts), and a 300 deg/s turn in image 1's pools.
11. A line in surface_detail 5.3 that main's 30 fps copy of the demo reads 3.5 by the window (a warning) and 0.5 by the
    screen: **ours**, only if wanted.

#### Where a record does not come back

- **Main's `research/surface_detail/video/look_demo.mp4`** is the 1080p30 repository encode (b17c2742). Its window
  reading is 3.5, and its screen reading 0.5. 5.3's 3.0 was read on the 60 fps master (3586d8ef) and on its 640 x 360
  decode (`W/demo/edit/flash/look_demo_640.mp4`), and both still read 3.0.
- **The title's raw frames** (`W/demo/renders/film_title`, 60 fps, recorded before the renovation) read 4.0 by the window
  at door 8's swing and the pool reveal behind it. The demo's 3.0 was read on its proxy. TITLE_SEQUENCE.md also gives
  main's pool reveal before the renovation as 4.0.
- **Main's `double_doors_descent_all.mp4`** is Fix B's re-shoot. It reads 2.0 by the window, which is B14.7's number;
  B13.3's 3.0 was Renders B's file.
- Not a record, but worth knowing: a fresh 640 x 360 decode of the demo's master (area scaling) reads 3.5 by the window,
  where the record's own decode reads 3.0. The window reading sits on its threshold in that film; the screen reads 0.5 in
  every version.

#### Files

All in `W/structures_assets/kits/flash_reread/`:

- `reread.py`: one film, read by main's `readings()`, with the loader of its own record.
- `build_manifest.py` and `manifest.tsv`: every film, its loader, its windows, and the reading recorded then.
- `run_all.py`, `run_stair.sh`, `count_dropin/count.py` (da1cb0ae).
- `results/` (one JSON a film) and `stair/` (`count.py`'s JSON and text per stair film).
- `gen_tables.py`, giving `reread.tsv` (every film and window), `groups.tsv` and `stair.tsv`.
- `extract.py` and `per_stop.py`, giving `summary.txt` and `per_stop.txt`.
- `logs/run_all.log`.

The journal lines are tagged REREAD in `W/structures_assets/journal.txt`.

#### Resume

To read a film again:

```
W/venv/bin/python -B reread.py <id> <kind> <path> <fps> [windows]
```

To rebuild everything, from `W/structures_assets/kits/flash_reread`:

```
W/venv/bin/python -B build_manifest.py
W/venv/bin/python -B run_all.py 7
zsh run_stair.sh
W/venv/bin/python -B gen_tables.py && W/venv/bin/python -B extract.py && W/venv/bin/python -B per_stop.py
```

`run_all.py` skips a film whose result exists.

**The parent, 2026-11-12 15:5x: rows closed since.** R23 (door 8): the pool doors are live since 15:55 (`pool_doors_live`; room 9 without the flick; door 8 0.0 by the screen, window 2.0; research/double_doors/30_build.md B16). R4 (the pool grid lens): rendered at 0.4 and 1.8 (research/structures_assets/60_build.md "LW0 lens under the whole-screen rule"): both 0.0 by the screen; 0.4 stays for the look (1.8 washes the lens to one flat white panel under SP1's grade). R5: B2's lights back to full (夸张结构, b2_full 13:47); the wall boxes stay steady by their owner's call. R7: the pool troffers' lamp modes wait for our films (TROFFER-MODES).
