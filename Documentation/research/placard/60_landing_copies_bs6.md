# 60 · Evacuation plan on every stairwell landing (BS6, 游戏视觉, 2026-10-31)

Status: **built, compile-gated, not yet run** (Red 10-31 00:47, rule 25: no per-package tests; this lands, then the combined round tests it). Package `W/apply/bs6_landing_placards.sh` (v2, landed 13:1x); token patches (§5, Red 10-31 "(c)") `W/apply/bs6_token_patches.sh` (v2). Row: `research/tutorial/20_requests.md` BS6 (教程设计, "V6 now").

## 1. What the player gets

On every floor below LEVEL 0 the player steps out of the stairwell through its far (north) door and finds the plan on the wall beside it, on the map side, west of the door, at the height and offsets of Floor 1's title placard (P1 west: centre 1.560 m, inner frame edge on the cell line, 0.5 mm off the wall face, facing into the floor). It is the same Q16 kit (frame, lens, phosphor print), the same glow driver (k 0.158, FrontRoomsPhosphor.PeakEmission, unchanged) and the same EXAMINE (E · READ PLAN). The sheet names the floor (LEVEL B1 … B9, then LEVEL B10+ for every floor below B9).

- **Where it hangs:** only where 关卡设计's G1 rule for floors 2+ holds, `FrontRoomsExitPlanner.StairDoorPlacardWest` (the door cell's west edge open, a wall under the west cell to hang it on). That is the spot the sheet's YOU ARE HERE is drawn for (平面视觉 README "The stairwell copy"). Where it does not hold, the floor hangs **no sheet**: a P1 east or P2 copy would put YOU ARE HERE on the wrong side of the door. SeedFor prefers seeds where it holds; the validator counts the rest (`placardWestMissing`).
- **Which sheet (叙事 40 §3, A35):** the floor's own state at the change. A floor with its own station and a locked EXIT (`map.FloorHasStation && map.ExitLocked`, set by 关卡设计's BS2 before `FloorChanged`) hangs the full sheet `sheetA_B<n>` (the security desk, the padlocked stair door, line 4 `STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.`). Every other floor (no station fits: A35) hangs `sheetA_phase0_B<n>`. The sheet is chosen once per floor, like Floor 1's.
- **When:** `FrontRooms3DGame.FloorChanged` (the map reseeded, the EXIT and station planned, Begin called, nothing built yet). The copy shows while the chunks of its wall (the north edge of the cell south of W, which that cell's chunk builds) and of W are built (as the stairwell does, D8), and is taken down when the start area is given back (the stairwell removed: its door, which the sheet's NO REENTRY names, is gone) or if a revisit shift ever rebuilds that chunk without the wall.
- **Platforms:** desktop, iPhone and iPad hang the same copy, lens included; WebGL keeps the title mount's rule (no lens; its textures are 1024 by the importer's WebGL tab).

## 2. What was built

| Path | What |
|---|---|
| `Assets/Scripts/Rendering/FrontRoomsLandingPlacard.cs` (new) | The per-floor mount: one component on the map, FloorChanged hook, P1-west resolve through `FrontRoomsPlacard.Resolve`, keep-clear (`map.KeepClearAtStart`), kit + lens spawn (shadows off), `FrontRoomsPlacardGlow`, the sheet's textures, transcript and regions; visibility (the wall's chunk and W's) and retirement; one floor's textures at a time |
| `Assets/Scripts/Rendering/FrontRoomsLandingPlacardSheets.cs` (new, generated) | The 20 sheets: Resources paths (since §5: the variant's base and the token's patches + rects), EXAMINE transcripts (from each examine.json, with the region heads of `inspect_transcript.py`), regions (B10+ has a 3.2 mm title-block cap) |
| ~~`Assets/Resources/Surfaces/Textures/Prop_EvacPlan_A_B1 … B9, B10plus` (+ `…Phase0`) (new, 20 + .meta)~~ | The prints, packed by `pack_evac_plan.py` unchanged (4096 × 2048, sRGB, CompressedHQ). **Moved out by §5** (to the package's backup under W): replaced by 2 bases + 20 token patches |
| `Assets/Resources/Surfaces/Textures/Prop_EvacPlan_Locked_E.png` (new + .meta) | The full sheets' one glow mask (md5 9d3a9480 in every `sheetA_B*`), linear BC1 (its name ends in `_E`, so the surface importer keeps it linear) |
| `Tools/lookdev/pack_landing_placards.py` (new) | Packs and generates all of the above; `--check` rebuilds in a scratch folder and compares (CHECK OK, 22 outputs, 21 metas, 2026-10-31) |

Not written: the Phase 0 sheets' glow mask (md5 ed18539e in every `sheetA_phase0_B*`) is **byte-identical** when packed to main's `Prop_EvacPlan_E.png` (sha1 81a86c5e, packed from `sheetA_phase0`), so those sheets use it and the tool checks it. No existing file changes: not `FrontRoomsPlacard.cs`, not the title or station mount, not the catalog (transcripts go in at run time through `FrontRoomsInspectCatalog.SetTranscript`), no map file, nothing of sound.

Art: 平面视觉's BS8 folders (2026-10-30 23:40), used as delivered; every print, mask and examine.json md5 matches their README tables.

## 3. Cost

- **Memory:** one print resident at a time (≈ 10.7 MiB with mips, BC7 / ASTC 4×4) plus the full sheets' glow (≈ 5.3 MiB, BC1) or the shared Phase 0 glow (already resident). The last floor's textures are unloaded one frame after its copy goes.
- **Build size:** 20 prints × ≈ 10.7 MiB + 5.3 MiB ≈ **219 MiB more on desktop and on iOS** (the importer's default tab, 4096, as Floor 1's sheets); WebGL ≈ 7 MiB. PNGs in the repo ≈ 16 MB.
- **Since §5 (Red 10-31 "(c)"):** ≈ 28.5 MiB on desktop and on iOS (2 bases 21.3 + 20 patches 1.8 + the Locked glow 5.3), WebGL ≈ 1.9 MiB; PNGs ≈ 1.8 MB. Memory: still one print's worth per floor (the composite is the base's format on desktop and phones).
- **Cheaper, if Red wants it (as offered before (c) was picked):** (b) iOS tab 2048 for these 20 prints: iOS ≈ −160 MiB, the copy slightly soft at the closest EXAMINE zoom, desktop unchanged; (c) the sheets differ only in two token strips (title band x 1717–2466 / y 132–223 px, title block x 1813–2461 / y 1459–1552 px at 6 px/mm): two base prints plus 40 small patches composited once per floor would cut both to ≈ 25 MiB, at the price of a run-time composite.

## 4. What the combined round must check

1. Unity import (mac, iOS, WebGL): the 23 textures (2 bases, 20 patches, the Locked glow) import with their .meta GUIDs unchanged; bases and patches sRGB CompressedHQ (BC7 on desktop, ASTC 4×4 on iOS, every patch a power of two so it compresses), `Prop_EvacPlan_Locked_E` linear Compressed; WebGL tab 1024 (the patches stay full size there). No `Prop_EvacPlan_A_B*` left in Resources.
2. Play 2554 `-autopilotExit` through floors 2–4 (and to floor 11 once, for B10+): per floor one log line `[Placard] landing LEVEL B<n> (floor <f>): P1 west, sheet sheetA[_phase0]_B<n> …` or `… no sheet: StairDoorPlacardWest false …`; no exception; the last floor's copy gone; one print resident (Profiler, Memory).
3. Station floors (bs_on) hang `sheetA_B<n>`; a no-fit floor hangs `sheetA_phase0_B<n>`.
4. Frames (Shot format, `W/vl_pending/bs6_landing_placards.md`): the copy from the stairwell doorway as the far door opens; flush on the wall, no z-fight, its keep-clear free of furniture; dark (cell lamp out): the glow at k 0.158, dark ratio ≥ 1.30 as Q16; desktop | iPhone | WebGL (no lens).
5. EXAMINE (InspectPlaytest or by hand): the transcript is the sheet's examine.json (LEVEL B<n> in the title band and the title block; B10+ on floor ≥ 11), glow lines only when dark, the four regions (title block cap 3.2 mm on B10+).
6. No floating plan: walk away until the stairwell is removed; come back: no copy. The chunk that builds the copy's wall (the cell south of W) or W's dropped and rebuilt: the copy shows only with its wall.
7. G2 (平面视觉): one HUD frame each on B1 and B10, with the HUD's LEVEL tag next to the copy's token.
8. Token patches (§5): see §5.4.
9. `Tools/localization/language_tables.py check`: the new lines (`EVACUATION PLAN · LEVEL B<n>`, `LEVEL B<n> · SHEET A-2 OF 4 · PRINTED 11/89`, n = 1…9 and B10+) have no rows yet; they read in English until 设置菜单与画质预设 adds them.

## 5. Token patches (Red 2026-10-31: "(c)，继续，做完一个合一个")

The 20 per-floor prints (≈ 213 MiB on desktop and on iOS) become **2 base prints + 20 small token patches** (≈ 23 MiB), composited once per floor, same sharpness.

### 5.1 What differs (measured on the 20 packed prints, texels of the 4096 × 2048 print, from the top-left)

- Within each variant the 10 sheets differ only in two bands: the title band (y 160–276) and the title block (y 1782–1900). Outside them all 10 are identical, texel for texel.
- B2 … B9 differ from B1 only at the digit: title band x 3797–3904, title block x 3067–3098 (y 1825–1858). B10+ re-centres both lines: title band x 2710–3896, title block x 2863–3893.
- A token's texels in those bands are the same in its full and Phase 0 sheets (checked over every patch rect), so one set of patches serves both variants. The glow masks do not differ per floor (one per variant already): nothing to patch.

### 5.2 Bases and patches (`Tools/lookdev/pack_landing_placards.py`, CHECK OK 24 outputs, 23 metas)

| Texture | Rect (x, y, w, h) |
|---|---|
| `Prop_EvacPlan_A_Landing` / `…LandingPhase0` | the full / Phase 0 base = `sheetA_B1` / `sheetA_phase0_B1`'s packed print, byte for byte (B1 needs no patch) |
| `Prop_EvacPlan_A_Landing_B<n>_Title0`, n = 2 … 9 | 3712, 128, 256, 256 |
| `Prop_EvacPlan_A_Landing_B<n>_Block0`, n = 2 … 9 | 2944, 1792, 256, 128 |
| `Prop_EvacPlan_A_Landing_B10plus_Title0` / `_Title1` | 2688, 128, 1024, 256 / 3712, 128, 256, 256 |
| `Prop_EvacPlan_A_Landing_B10plus_Block0` / `_Block1` | 2816, 1664, 1024, 256 / 3840, 1664, 128, 256 |

Each rect is the token's differing texels (both variants) grown out to a 128-texel grid and cut into power-of-two pieces (Unity 6 keeps a non-power-of-two texture with mips uncompressed). On that grid a rect stays on the 4 × 4 block grid down to mip 5, and the patch's own box mips equal the print's there. The tool proves, pixel for pixel, that each base with its token's patches is that token's packed print, in both variants (20 of 20); it stops if a token ever differs elsewhere, or between its variants.

### 5.3 Run time (`FrontRoomsLandingPlacard.LoadPrint`, once per floor, nothing per frame)

- B1: the base is the print.
- Desktop, iPhone, iPad (`blocks`): a GPU-only texture in the base's own format (BC7 / ASTC 4×4: the memory of one print), the base copied in (every level), then each patch's compressed blocks copied over its rect, levels 0–5 (`Graphics.CopyTexture`). Below level 5 the print is 64 texels wide and keeps the base's texels (no token is legible there). Identical blocks to the old per-floor print at levels 0–5: the encoder compresses each 4 × 4 block on its own.
- WebGL (`blit`; WebGL 2 cannot copy between compressed textures), and any device without block copies: an sRGB RenderTexture at the base's size (1024 on WebGL, 2.7 MiB), the base blitted in, each patch drawn over its rect (UI/Default, always included; white; the full-size patch is read at its mip 2 = the base's scale), mips regenerated.
- A missing patch, or no path working: the base (LEVEL B1's token, a warning in the log), never a blank. The base and the patches unload one frame after the composite is made; the composite is destroyed (its RenderTexture released) when the copy goes. `PrintMode` says which path ran; the hang's log line carries it (`print blocks`).

### 5.4 What the combined round must check (adds to §4)

1. Each floor's composite equals the old full print: read back the composite (blocks: the levels 0–5 bytes; blit: the RT) on B1, B5, B10 (floor 11) and B11 (floor 12, B10+) against the backed-up `Prop_EvacPlan_A_B<n>[Phase0].png` imported the same way: identical blocks at levels 0–5 on desktop and iPhone; within compression elsewhere; both variants.
2. The log line says `print base` on B1 and `print blocks` on B2+ (desktop, iPhone, iPad), `print blit` on WebGL; no fallback warning, no `Graphics.CopyTexture` error.
3. Phone (iPhone, iPad): same as desktop (ASTC 4×4 4096); the token reads at the closest EXAMINE zoom.
4. WebGL: the composite RT is 1024 × 512 and upright (LEVEL B<n> reads, not mirrored), the token as sharp as the rest of the sheet.
5. Memory (Profiler): one composite per floor (10.7 MiB desktop / iPhone, 2.7 MiB WebGL), the base and patches gone one frame after the hang, the last floor's composite gone at the floor change; one-frame peak at the hang about +21 MiB on desktop and iPhone (base + the new texture's CPU copy until it is uploaded).
6. EXAMINE transcripts and regions unchanged (the generated table's lines and regions are byte-identical to the landed BS6 table).
7. A renamed patch (rehearsal only, in a clone): the copy hangs the base with the warning, never a blank.

## EGRESS live sheet for a lost player (2026-11-12)

Status: **built, compile-gated (Roslyn macOS + iOS 0 errors), looked at in Unity on a seeded floor (two short batches), packaged, LANDED 2026-11-12 23:04 (account E)**
(`W/apply/egress_live.sh`, DRY RUN OK). Inert until 关卡设计's call lands. Why: Red picked "C+D" (11-12 21:26:16 PST, plain user turn
in 交互设计's chat) for a lost player; C is `research/interaction/wayfinding/20_design.md` §8 (the build contract). The call
关卡设计 makes: `W/structures_assets/kits/egress_live/API_FOR_MAP.md` (sent by 游戏视觉 to 关卡设计 and 交互设计).

### What the player gets

When the lost watch (`FrontRoomsLostWatch`, stage 2) asks, 关卡设计 hangs a live copy of this sheet on a wall of the room the
player is about to enter (§8.2: their wall, their keep-clear, their hang / move / seen logic). The sheet is **this floor's own
plan round that wall**, drawn once at the hang in A.12's look (this doc's sheets, `Tools/print/ink/art_from_graphic/placard`:
placard.swift v3 and tutorial_placard.swift sheets A and B, as delivered):

- the cells round the sheet (15 x 9 by default, 45 x 27 m, the reader's way ahead UP on the sheet as on every A.12 sheet) at
  `SCALE: 1/16" = 1'-0"`: poché walls from the cells' edges, doors with their leaves and swing arcs (hinge jamb and swing side as
  built), arches as gaps at their own spans, windows as glass; cells not built left blank;
- the map's own 6 m column grid, dash-dot with bubbles (letters along x, numbers along y, world-anchored, so overlapping sheets
  agree) on the sides away from the match line; the north arrow turned to where north is for this reader;
- YOU ARE HERE (safety red dot and ring) at the reader's spot in front of the frame, its word placed where it covers least of the
  plan; the calm route from there as A.12 v3's dashed red route (0.9 mm, 3.5 / 2) with its head, to the EXIT (the stair in plan,
  treads and DN, the EXIT door shut, the padlock while locked, red EXIT) or the SECURITY DESK pictogram, or to a dash-dot
  MATCH LINE where it leaves the sheet, `MATCH LINE — SEE SHEET A-n`;
- A.12's legend (the landing sheet's own, full or Phase 0 by the floor's state, as the landing copies choose it), its alarm block
  (line 4 by the same state), the notes (`SCALE: …`, `THIS FLOOR MAY DIFFER FROM PLAN`), the title block `LEVEL n | SHEET A-x |
  PRINTED 11/89` and the header;
- the phosphor underprint under the glowing marks (YOU ARE HERE, the route, the EXIT stair and word) and its glow mask, so the way
  reads dark on a glowing band in a blackout, as on the landing sheets (FrontRoomsPlacardGlow, the cell's lamp, k unchanged);
- READ as every placard (E · READ PLAN, the close-up face on; touch USE reads READ) with a transcript made with the sheet: A.12's
  lines and one direction line from the route (**DRAFT words**, 叙事设计's to replace: `FrontRoomsEgressSheetDraw.Draft*`): the
  reader's first move, then the rooms crossed by compass (jogs left out, at most three legs, then `THEN AS SHOWN`). From the seeded
  floor: `EXIT: TURN AROUND, THEN 1 ROOM SOUTH, THEN 1 ROOM EAST.`; `SECURITY DESK: TURN AROUND, THEN 2 ROOMS SOUTH.`;
  `THE WAY GOES ON: GO RIGHT, THEN 2 ROOMS SOUTH, THEN 3 ROOMS EAST, THEN 1 ROOM NORTH, THEN AS SHOWN; SEE SHEET A-5.`

A snapshot: never redrawn while it hangs; a later revisit shift may make it wrong, as §8.5 wants. It goes with its wall's chunk
(关卡设计 parents it there and destroys it on a drop, a lost wall or a move). The same on desktop, iPhone and iPad; WebGL (its own
track) draws it smaller in the call.

### What was built (package `egress_live`, 12 new paths, no existing file changed)

| Path | What |
|---|---|
| `Assets/Scripts/Rendering/FrontRoomsEgressSheet.cs` | The entry `Hang(map, relay, Input, parent)` (pure-data `Input`: the window's cells with their four edges, the sheet's cell and wall, the frame's pose, the route, the goal, the floor), `WindowFor`, `Of`; the kit + lens (shadows off), `FrontRoomsPlacardGlow`, the READ entry; the print drawn on a worker thread, uploaded next frame (frame hidden until Ready); textures released with the root. WebGL (no threads) draws in the call at 1024 into an sRGB texture with its mips: the landing copy's RenderTexture exists only because WebGL cannot copy compressed blocks, and this print is drawn on the CPU |
| `Assets/Scripts/Rendering/FrontRoomsEgressSheetDraw.cs` | The drawing, plain C# (no UnityEngine): layout in the reader's frame, A.12's primitives with exact area coverage, word and block compositing, the underprint and glow mask, mips in linear light, a BC1 encoder |
| `Assets/Resources/Surfaces/Textures/Prop_EvacPlan_Live_Words.png`, `…_Swatch.png`, `…_Layout.json` (+ .meta) | A.12's words and fixed blocks pre-rendered by A.12's own generator at the print's texel grid: 110 words (R8 coverage) and 55 bands of the legend, the alarm block, the desk pictogram and the padlock of both states; the WALL ARROWS swatch (RGBA); the layout (rects, origins, advances; the composed numbers' kerning checked: 0 mm) |
| `Tools/lookdev/egress_live_words.sh`, `egress_live_words.swift` | Remakes the three files: tutorial_placard.swift up to its own command line (read, never edited) + our main |

### Looked at (Unity, W/proj_unlock, two short batches under the slot rule)

A clone-only harness (never packaged) froze the autopilot's seeded floor (`-autopilotExit -autopilotSeed 20261001`, floor 1,
LEVEL 0) and made the three calls the way 关卡设计 will, from the map's own data: `EffectiveEdge` for every edge of a 15 x 9 window,
the built doors' hinge jamb and swing, the arches' spans, the route field's calm route where its target was the goal (the desk) and
a shortest walk otherwise: **EXIT on the sheet** (sheet cell (84, 18), the wall east, 7 cells), **EXIT off the sheet** ((78, 7),
29 cells, MATCH LINE — SEE SHEET A-5 at the top) and **the security desk** ((86, 15), 7 cells). Each was hung on a real wall and
rendered with the player's lens and post: the approach at 2.2 m, 1.5 m and 4 m (eye 1.62 m), the READ close-up face on (0.36 m at
61 deg, the EXAMINE base) and its zoom (0.184 m), then the same at the phone tier (RGBA 2048), and a 48-frame dolly from 4 m to
1 m. The first batch showed two faults in the GPU's own copy of the print, fixed and seen right in the second:
- the sheet hung upside down (a texture's row 0 is its bottom; the drawing works top-down): level 0 of the print and the glow is
  now flipped before the mips;
- the words came from the wrong rows of the atlas (a loaded texture's rows are bottom-up too): the atlas and the swatch are
  flipped on load.
Look against A.12 (`sheetA_phase0_B1`'s print at 6 px/mm): the legend, alarm block, header and border sit on A.12's own pixels
(mean difference 2-4 levels, anti-aliasing only); the alarm block's rule, first cut by the atlas's width, now whole. Flash check
(`Tools/lookdev/flash_check.py`, the screen rule) on the three dollies: PASS, 0 flashes, at most 3.5 % of the frame changing
together; no moire on the plan's grid at 2-4 m (mips in linear light, trilinear, aniso 16). Sheet:
`research/placard/images/egress_live.jpg` (Shot format, FINDING, ALL LABELS FIT): the three sheets as drawn beside A.12's landing
sheet, in place, read, zoomed, and at the phone tier, with their numbers. Unity's own shutdown (its video playback manager) crashed
after each batch had finished and written everything; nothing of ours.

### Cost per hung sheet (Unity batch, seed 20261001, floor 1, Editor on this Mac; the lookdev harness for WebGL)

| Platform | Print | Glow | Drawing (worker thread) | Main thread |
|---|---|---|---|---|
| Desktop, and any device that samples BC1 | 4096 x 2048 BC1 sRGB (the landing print's texel grid), **5.33 MiB** with mips | 2048 x 1024 BC1, 1.33 MiB | 410-450 ms (Mono, in the Editor) | Hang 2-8 ms (the word atlas loaded, copied, unloaded), upload 3-6 ms |
| Handheld without BC1 (iPhone) | 2048 x 1024 RGBA32 sRGB, **10.67 MiB** | 1024 x 512, 2.67 MiB | 57-62 ms here; a phone about 60-120 ms (estimate) | upload 4.5 ms here |
| WebGL (its own track, in the call) | 1024 x 512 RGBA32 sRGB, 2.67 MiB | 512 x 256, 0.67 MiB | about 25 ms (CoreCLR here; WASM slower) | the drawing itself |

The frame: Kit_EvacPlacard as hung at the start door and on the landings, 1754 tris, and its lens (10 tris; not on WebGL).
Against the landing copy (one 10.7 MiB BC7 print per floor): a desktop live sheet costs about 6.7 MiB with its glow. Build size:
the word atlas 2048 x 1636 R8 (3.2 MiB), the swatch and the layout (35 KB); PNGs in the repo about 0.3 MB.

### What the combined round must check (once 关卡设计's call is in)

1. Import (mac, iOS, WebGL): `Prop_EvacPlan_Live_Words.png` a readable one-byte texture (R8), 2048 x 1636 on every tab (not cut
   to 1024 on WebGL), no mips; `Prop_EvacPlan_Live_Swatch.png` readable RGBA32; `Prop_EvacPlan_Live_Layout.json` a TextAsset.
2. Lost on purpose (stage 2): one sheet hangs in the next room, log line `[Placard] live sheet A-<n> hung: bc1 4096, print 5.33 MiB,
   glow 1.33 MiB, drawn <ms>, uploaded <ms>, ready <ms> after the call`; no exception; the frame never appears in view (关卡设计's
   seen logic counts a sheet as seen only once Ready).
3. The plan is the floor: walk the rooms round it; YOU ARE HERE at the frame; the route as the calm route; the EXIT, the desk or the
   MATCH LINE where they are; the north arrow true; a door's swing as built.
4. READ: E · READ PLAN, face on; T shows the transcript with its region heads and the DRAFT way line; touch USE reads it.
5. Dark (the cell's lamp out): the route, YOU ARE HERE and the EXIT stair glow on their band, the plan dark (k 0.158).
6. Memory: no `EGRESS live print` / `glow` texture left after its chunk drops (Profiler, Memory); one sheet costs 6.7 MiB on
   desktop, 13.3 MiB on a phone without BC1.
7. iPhone and iPad: the same sheet (BC1 4096 where the device samples BC1, else RGBA 2048); WebGL: drawn in the call at 1024, no
   lens.
8. A shift after the hang: the sheet stays as drawn (a snapshot), and goes with its chunk.

### Open, and who

- 关卡设计: the call (wall choice, keep-clear, hang / move / seen, the inputs: `API_FOR_MAP.md`), the hang's trigger on
  `FrontRoomsLostWatch.StageChanged(2)` and one more each further 360 m while lost (§8.1).
- 叙事设计: the transcript's direction words (DRAFT); the sheet's plan words are A.12's signed ones.
- 平面视觉 (stopped by Red 11-10 11:11:45, "目前先别做平面视觉相关的工作"): a look check of the first live sheet against A.12 when they
  resume; the words for other languages (the atlas is keyed by its English strings, FrontRoomsWorldText "own": a language's copy of
  the three files under `Resources/WorldText/<code>/`; the generator would take the base's `lang=`), held with their pack.
- 交互设计: the values, the combined-test rows.

**Landed.** 2026-11-12 23:04, account E (local_9cd27fc4): `egress_live` (12 new paths, MANIFEST OK). Added at landing for 关卡设计's hang logic (their asks of 22:2x): `FrontRoomsEgressSheet.FrameSize` (= FrontRoomsPlacard.FrameSize, 0.4668 x 0.3138 m; the hung root carries no collider), `FrontRoomsEgressSheet.LastRefusal` (why the last Hang returned null). Destroy before Ready is safe (OnDestroy cancels; a late worker result is dropped; textures exist only after Upload), and the same Input draws the same print (no time, random or frame state in the drawing; only the transcript id differs). Inert until 关卡设计's call lands.

### EGRESS live sheet on WebGL: drawn over several frames (2026-11-12)

Status: **built, compile-gated (Roslyn macOS + iOS 0 errors; WebGL defines: the player's code 0 errors), proven byte for
byte (.NET and the Editor's Mono, and the GPU's copy), run on the seeded floor in Unity (one batch), packaged
`W/apply/egress_webgl_slice` (2 files replaced, DRY RUN OK), NOT applied.** Why: 关卡设计 (总控 E, 23:1x) asked for the
WebGL draw to be time-sliced so that every frame stays under 10 ms: Red's WebGL line is about stutter, and WebGL drew the
whole sheet inside the Hang call (16-26 ms in the Editor's Mono, guessed at 40-60 ms in a browser), a hitch at every move
of a lost player's sheet. WebGL only (RULES rule 5): the desktop and phone prints are unchanged, byte for byte.

**What the player gets.** The same print. On WebGL the sheet appears a few frames later than before (5 frames after its
hang in the Editor, an estimated 4-7 in a browser: about a tenth of a second, while the caller treats it as unseen), and
no frame on the way gives it more than about 4 ms.

**What was built** (package `egress_webgl_slice`: FrontRoomsEgressSheet.cs 2270c11c -> 48dc5b54, FrontRoomsEgressSheetDraw.cs
892ce148 -> 102036f3; metas kept)

| Path | What |
|---|---|
| `Assets/Scripts/Rendering/FrontRoomsEgressSheetDraw.cs` | WebGL entry: `Begin(plan, atlas, tier, bc1)` makes every buffer the drawing needs (print and glow with their mips, the label grids and tables, the primitives' scratch: 9.95 MB at 1024), `Step()` draws the next piece and returns true once `Built` holds the result; `StepNames` / `StepMs` for tools. `Steps` is Run in pieces: the same parts, in the same order, on the same arrays. So that both paths share every part (no copy of the drawing to drift), five mechanical splits that change no arithmetic: `Labels` -> `Label(k)`, `DrawLegendNotesAlarm` -> four parts, DrawPlan's grids -> `Occupancy()`, Run's tail -> `Describe()`, `MipsSrgb`'s level loop -> `MipRowsSrgb`, `Sat` -> `SatRows`; `BuildSat` leaves the tables to the steps when they own them; `CoverageLayer`, `DrawWordHalo` and `Underprint` take the steps' scratch when there is one (`Scratch`; else they allocate as before). The worker's `Build` / `Run` path is unchanged. |
| `Assets/Scripts/Rendering/FrontRoomsEgressSheet.cs` | WebGL track: `Hang` calls `Begin` and returns; `Update` -> `Slice()` runs steps until `SliceBudgetMs` (public static, default 4 ms; at least one step a frame) is spent; the frame after the last step uploads (`Upload`, unchanged) and the sheet is Ready; `OnDestroy` drops the steps where they are; `SliceFrames`, `SliceSteps`, `SliceMaxMs` for tools; one log line `[Placard] live sheet (webgl): drawn in N steps over F frames, at most M ms a frame (budget 4.0 ms)`. Desktop and phone (the worker) unchanged. |

**The steps** (tier 2, 1024 x 512; the longest of each kind on the three real walls, ms; .NET = CoreCLR optimised, warm,
on the M3 Max; Mono = the Editor):

| Step | Count | .NET | Mono |
|---|---|---|---|
| paper (131 072 texels a step) | 4 | 0.12-0.20 | 0.19-0.20 |
| layout | 1 | < 0.01 | < 0.01 |
| sheet: border, header, title block | 1 | 0.35-0.36 | 0.77-0.80 |
| grid | 1 | 0.08 | 0.34-0.36 |
| edges | 1 | 0.10-0.14 | 0.35-0.58 |
| goal, route, YOU ARE HERE, match line | 1 each | 0.10 at most | 0.21 at most |
| label tables (140 rows of 865 cells a step; 2 tables before each label that needs them) | 8 or 16 | 0.13-0.15 | 0.19-0.20 |
| label (one word: its search, halo and place) | 3 | 0.60-0.70 | 1.05-1.06 |
| legend and its swatch | 1 | 0.34-0.36 | 0.74-0.80 |
| notes and the north arrow | 1 | 0.05 | 0.13-0.14 |
| alarm field / alarm words | 1 / 1 | 0.18 / 0.25-0.28 | 0.65-0.70 / 0.54-0.58 |
| underprint (the glow's band and mask) | 1 | 0.28-0.46 | 1.16-3.48 |
| flip to a texture's rows | 1 | 0.07-0.11 | 0.08 |
| print mips (32 768 texels a step) / glow mips | 13 / 1 | 0.27-0.30 / 0.15 | 0.74-0.77 / 0.25-0.26 |
| transcript and the result | 1 | < 0.01 | 0.01-0.02 |

**Frames** (`SliceBudgetMs` 4 ms; a frame runs steps until 4 ms is spent, so it costs about that and one step more):

| | Drawing | Steps | Drawing frames | Longest / mean frame | Upload (own frame) | Ready |
|---|---|---|---|---|---|---|
| Editor, Mono, the real sheets on their walls (WebGL track forced in the clone's copy of the sheet file only) | 13.9-15.0 ms | 44-52 | 4 | 4.6-5.6 / 3.5-3.8 ms | 1.3-4.1 ms | 5 frames after the hang's frame |
| .NET on this Mac (console) | 5.8-6.7 ms | 44-52 | 2 | 4.1-4.4 / 3.1-3.6 ms | | |
| A browser (WASM), estimate: no WebGL build is ours to make | about 9-20 ms (1.5-3 x .NET) | 44-52 | 3-5 | about 4 ms + one step (est. 1-3.5 ms) | est. 2-5 ms | 4-7 frames |

The Stopwatch is the device's own, so a slower device takes more frames, not longer ones; the only part of a frame that
grows with the device is its last step.

**Byte for byte** (every result field but the timings: print and glow with every mip, offsets, sizes, transcript, READ
regions, sheet numbers, notes, log):
- .NET: main's drawing (892ce148, compiled alongside as OldDraw) one-shot vs the new one-shot vs the new steps, on the three
  real inputs of the egress harness (seed 20261001, floor 1: EXIT on the sheet at (84,18), MATCH LINE (78,7), SECURITY DESK
  (86,15)) and the seven lookdev plans, at BC1 4096 (desktop), RGBA 2048 (phone), RGBA 1024 (WebGL), RGBA 4096, BC1 2048
  and BC1 1024: 60 checks, all the same; three sheets drawn at once, a step of each in turn, at 1024 and 2048: the same as
  drawn one after another. **62 checks, 0 differing.**
- Unity (the Editor's Mono): the three cases made again from the map (the same cells), main's drawing vs the new one-shot
  vs the new steps at BC1 4096, RGBA 2048 and RGBA 1024: **9 checks, 0 differing**; the atlas Unity loads = the console's
  (words sha1 5963418c, swatch 6a5c25fb).
- The GPU: on the WebGL track, the uploaded print (1024 x 512) and glow (512 x 256) read back from the GPU = Build's level 0
  for all three sheets: **identical**.
- Not compared with each other: the console's and Unity's hashes. The console's plans are the harness's JSON, which rounds
  arch positions to 3 decimals; on the A-4 sheet the console's level 0 differs from Unity's GPU copy in 186 texels across
  the plan by at most 2 levels (glow identical), most likely from that rounding.

**Destroy at any time.** Destroyed after its first drawing frame (18 steps in) and destroyed in the frame of its hang: no
exception, no sheet or texture left, nothing drawn after.

**Memory.** Every buffer is made in the Hang call (9.95 MB at 1024, let go after Ready); no step makes one. What is left in
the steps is the drawing's own small objects, as the one-shot drawing makes them (route points, word keys, glow boxes,
the transcript): 15-37 KB a sheet. Before, the same draw made 13-16.6 MB of arrays in one frame (the label tables alone
3.9 MB a time, rebuilt three or four times).

**Gate.** `fr gate --staging`: macOS + iOS COMPILE OK, 0 errors, no warning in the two files. WebGL defines
(`kits/egress_webgl/webgl_gate.py`, roslyn_check.py has no WebGL switch): the Editor's options + FRONTROOMS_WEBGL_PREVIEW
0 errors in both assemblies; a WebGL player's (UNITY_WEBGL, no UNITY_EDITOR, IL2CPP) Assembly-CSharp 0 errors (the
Editor assembly's 167 errors are editor tests that never ship in a player).

**What the combined round must check (WebGL build)**
1. A lost player's sheet hangs: the log shows `[Placard] live sheet (webgl): drawn in 44-52 steps over F frames, at most M
   ms a frame` then `[Placard] live sheet A-n hung: rgba 1024 (webgl) ...`; no exception.
2. The Profiler (or the browser's performance panel) over a hang and a move: no frame of the sheet's over about 6-8 ms;
   note the Hang frame itself (below).
3. The sheet never shows half drawn (hidden until Ready), and reads as on desktop (READ, the glow in the dark).
4. Moving the sheet while it draws (Destroy + Hang): no exception, the new one draws.

**Open, and who**
- 游戏视觉 (a next step, not done here): the Hang frame is now the largest WebGL frame: the word atlas loaded and copied
  (1.9-3.8 ms in the Editor, 3.4 MB), the kit spawned, the drawing's arrays made (1.8-2.2 ms, 9.95 MB). Measured whole at
  11.3-12.8 ms in the Editor right after heavy test garbage (a collection very likely in it). A WebGL-only cache of the
  word atlas and a pool of the drawing's arrays would take the atlas and the arrays out of every hang after the first
  (about 13 MB held on WebGL); not asked here, so not done.
- 关卡设计: nothing new to call; keep the move throttle (one per 1.5 s). Once this lands, the header of
  `FrontRoomsLostSheetDirector.cs` ("WebGL draws the print in the call") is out of date: theirs to reword.
- 游戏视觉 with 关卡设计 (found here, not part of this package): with `Input.sheet` 0 every Hang takes the next number of a
  per-floor counter (A-4, A-5, ...), and the landed caller passes 0 (`FrontRoomsMapWorld.LostSheet.cs`) and hangs a seen
  sheet again with the same Input when its chunk is rebuilt, so it comes back as a new SHEET A-x (and SEE SHEET A-n).
  `API_FOR_MAP.md` section 2 promises numbering by 9-cell block instead. Either the caller keeps `Sheet` / `MatchSheet`
  from the first hang, or 游戏视觉 numbers by block as written (a change to every platform's print: Red's call).

**Landed.** 2026-11-12 23:58, account E (local_9cd27fc4): `egress_webgl_slice` (FrontRoomsEgressSheet.cs 2270c11c -> new, FrontRoomsEgressSheetDraw.cs 892ce148 -> new; MANIFEST OK). Changed by the parent before landing, for the finding on the same Input: an unnumbered sheet (`Input.sheet` 0) now takes SHEET A-4 .. A-98 from a fixed hash of the floor and the sheet's cell (`FrontRoomsEgressSheetDraw.SheetHash`), not a per-floor counter, so the same Input draws the same print on every platform and 关卡设计's re-hang of a seen sheet shows the sheet the player read. Re-gated (mac + iOS 0; WebGL defines 0 in Assembly-CSharp); the change touches only the title block and match-line digits of unnumbered sheets.

#### The WebGL hang frame (2026-11-13)

Status: **built, compile-gated (Roslyn macOS + iOS 0 errors; WebGL defines: the player's code 0 errors), proven byte for
byte (.NET, the Editor's Mono and the GPU's copy), measured in Unity on the seeded floor (one batch), packaged
`W/apply/egress_webgl_hang` (2 files replaced, metas kept, DRY RUN OK), NOT applied.** Why: after the slice
(`egress_webgl_slice`, landed 2026-11-12 23:58) the Hang call itself was the largest WebGL frame, 11.3-12.8 ms in the
Editor, because it loaded the word atlas and made the drawing's 9.95 MB of arrays at every hang. 关卡设计 (总控 E,
23:59) asked for the atlas cache and the array pool: low priority (a hang comes only for a lost player, about every
360 m), but a browser frame over 10 ms is what Red's WebGL line hunted.

**What the player gets.** The same print, byte for byte, at the same moment (Ready 5 frames after the hang's frame). What
changes is the hang's own frame: after the first hang of a session it no longer holds the atlas load or 10 MB of new
arrays, so a lost player's sheet appearing, moving or coming back with its chunk costs the frame about 0.3 ms instead of
11-13 ms (Editor figures).

**What was built** (package `egress_webgl_hang`: FrontRoomsEgressSheet.cs 48dc5b54 -> 67f785a8, FrontRoomsEgressSheetDraw.cs
cd7cba21 -> bffee767; metas kept. Unity ran 3563e33f, which differs from bffee767 in three comment lines only; the .NET
proofs and the gates were run again on bffee767)

| Path | What |
|---|---|
| `Assets/Scripts/Rendering/FrontRoomsEgressSheet.cs` | `CachedAtlas`: the word atlas (the R8 words, the swatch, the parsed layout) loaded on the main thread at the first Hang in a language and kept, keyed by `FrontRoomsWorldText.AppliedCode` (the key its loader reads by; another language loads its own, the old one goes with the last drawing that holds it). Read-only once made, so the desktop and phone workers drawing at once share the one copy; never loaded from a worker. Statics reset at `SubsystemRegistration` (play mode without a domain reload). WebGL: the sheet keeps its drawing (`lease`) until its arrays go back to the pool: after the upload (whatever it did: `try` / `finally`) or in `OnDestroy`. Every platform drops the atlas load from every hang after the first; only WebGL uses the pool. |
| `Assets/Scripts/Rendering/FrontRoomsEgressSheetDraw.cs` | WebGL pool: a set (`Buffers`: the print and the glow with their mips, the two label grids, the two label tables, the route's coverage, the underprint's band and mask, a label's halo, a row for the flips; 9.95 MB at 1024 x 512). `Begin` takes a set of its tier from the pool and makes no large array; a new first step, `arrays`, either makes the set (the pool had none: the session's first sheet, or two sheets drawing at once) or clears in the pool's set what a new array would hold zero and the drawing reads before writing (the label grids whole, the tables' row 0 and column 0, the glow's level 0; the halo grows for a larger word). Everything else in a set is written whole before it is read. `Release()` gives the set back once (a second call does nothing; the pool never holds a set twice); `PoolSets` (1) caps the pool, `PooledSets` / `ClearPool` for tools. The colour tables (`Luts`) moved from Begin into the first mips step. The worker's `Build` is unchanged. |

**The hang's frame** (Editor, Mono, Metal; the WebGL track forced by `#define FRONTROOMS_WEBGL_PREVIEW` in the clone's copy
of the sheet file only; seed 20261001, floor 1, the same three walls as egress_webgl; the Hang called from a player-loop
tick after the behaviours' Update, where the game's own director calls it; each frame timed end to end; the Editor paces
frames at 16.7 ms):

| | The Hang call | Its frame, end to end (median of the 20 before) | Drawing frames, the longest's drawing | Upload (own frame) | Ready |
|---|---|---|---|---|---|
| Before (egress_webgl, 23:47, after heavy test garbage) | 11.3-12.8 ms, every hang | | 4, 4.6-5.6 ms | 1.3-4.1 ms | 5 frames after |
| The session's first hang (no atlas yet, the pool empty) | 10.5 ms (a collection in it, and Mono compiling the hang path on its first call) | 28.1 ms (16.7) | 7, 5.5 ms (the drawing's first run: Mono compiles it as it goes; the arrays made, and a collection, in the first) | 3.7 ms | 8 frames after |
| Every later hang (x6: the atlas kept, the pool's set) | 0.27-0.35 ms, no collection | 16.9-18.1 ms (16.6-16.7) | 4, 4.5-5.7 ms | 1.3-1.4 ms | 5 frames after |

The parts, timed apart in the same session: the kit (Kit_EvacPlacard spawned, its renderers, the glow bound) 0.11-0.30
ms, the root and its component 0.02-0.09, the plan 0.01, the kept atlas under 0.003, Begin 0.002-0.009 ms, the first step
on the pool's set 0.06 ms. Cold: loading the atlas 1.4-1.7 ms (3.2-4.1 with a collection in it); making the arrays 3.9-14.2
ms (two collections in the slowest); main's Begin, which made them in the Hang call, 3.9-8.2 ms. So a hang after the first
is the kit and little else, and the kit is cheap. The first hang of a session keeps the atlas load; in the Editor also a
collection and Mono's compiling. A WebGL build compiles ahead of time (IL2CPP), so there it should be the load (est. 3-8 ms
in a browser) and the kit, plus whatever collection the 3.5 MB of atlas brings on: not measured, no WebGL build is ours.

**Byte for byte** (every result field but the timings: print and glow with every mip, offsets, sizes, transcript, READ
regions, sheet numbers, notes, log):
- .NET (`kits/egress_hang/harness`, identity.txt): main's drawing (cd7cba21, compiled alongside as OldDraw) one-shot against
  the new one-shot and the new steps four ways: the pool empty, the pool's set after another plan's drawing, that set filled
  with random bytes first, and a set whose other drawing stopped half way; the three real inputs and the seven lookdev
  plans at BC1 4096, RGBA 2048, RGBA 1024, RGBA 4096, BC1 2048 and BC1 1024 (60 checks, 6 ways each); three sheets drawing
  at once, a step of each in turn, over 1 or 2 garbage sets at 1024 and 2048 (each its own set and arrays, the pool at its
  cap after, a second Release nothing); a set given back before any step; an atlas with a larger word (the halo grows).
  **66 checks, 0 differing.** A white-box check after the first step over garbage finds the grids, the tables' first row
  and column and the glow's level 0 zero; with any one of the clears taken out (mutation test) the harness fails.
- .NET, the desktop and phone path (workers.txt): the ten plans drawn by Build on ten threads at once from one kept atlas,
  at BC1 4096 and RGBA 2048, against main's drawing one after another: **20 checks, 0 differing.**
- Unity (Mono): the three walls, main's drawing against the new one-shot and the new steps cold / warm / over a garbage set
  at BC1 4096, RGBA 2048 and RGBA 1024: **9 checks, 0 differing.**
- The GPU: the print (1024 x 512) and glow (512 x 256) of all seven real hangs (the first, five later, one drawn into the set
  a destroyed sheet gave back), read back = Build's level 0: **14 identical.**

**Destroy at any time.** Destroyed after its first drawing frame (19 steps in) and in its hang's frame (it had taken the
pool's set): no exception, no sheet left, the set back in the pool; the next hang drew into that set, identical.

**Memory.** After the first hang of a session: the atlas, 3.5 MB on every platform; on WebGL also the pool's one set, 9.95
MB (`PoolSets` 1; 2 would keep a second set for two sheets drawing at once, which the director's one move per 1.5 s makes
rare). Before, the same 13.4 MB were made and dropped at every WebGL hang (3.5 MB elsewhere). Desktop and phone keep no
pool: their worker's arrays are made and dropped as before.

**Gate.** `fr gate --staging kits/egress_hang/staging`: macOS + iOS COMPILE OK, 0 errors, no warning in the two files
(GATE.txt 67f785a8 / bffee767). WebGL defines (`kits/egress_hang/webgl_gate.py`, egress_webgl's with its out dir moved):
the Editor's options + FRONTROOMS_WEBGL_PREVIEW 0 errors in both assemblies; a WebGL player's Assembly-CSharp 0 errors (the
Editor assembly's 189 errors are editor tests that never ship, none in these files).

**What the combined round must check (WebGL build)**
1. A lost player's first sheet and a later one (a move, or a seen sheet coming back with its chunk): the Profiler (or the
   browser's performance panel) on each hang's frame: the later ones should add well under 1 ms; note the first.
2. The log as before: `[Placard] live sheet (webgl): drawn in 45-53 steps over F frames ...` then `[Placard] live sheet A-n
   hung: rgba 1024 (webgl) ...`; no exception; the sheet reads as on desktop.
3. Move a sheet while it draws, and destroy one in its hang's frame (chunk drop): no exception, the next draws whole.

**Open, and who**
- 关卡设计 (optional, theirs to call): the session's first hang still loads the atlas in its frame. A call at a quiet moment
  (the lost watch at stage 1, say) that loads the atlas and makes the pool's set would take that out too; not built,
  since it needs a call from their side.
- 关卡设计: nothing to change; the header of `FrontRoomsLostSheetDirector.cs` stays true.
- 游戏视觉: the browser's own figures (the first hang's load, a collection on a large WASM heap) wait for a WebGL build.

**Landed.** 2026-11-13 00:43, account E (local_9cd27fc4): `egress_webgl_hang` (FrontRoomsEgressSheet.cs, FrontRoomsEgressSheetDraw.cs; MANIFEST OK).
