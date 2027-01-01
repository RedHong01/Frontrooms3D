# Office level and furniture piles: research and how it lands

Research and decisions on 2026-10-02 (visual chat). This replaces the earlier
Codex version of this file. The full reports, with every source, are in
[`research/office_and_film/`](research/office_and_film/):

| Report | What it covers |
|---|---|
| [01 film production](research/office_and_film/01_film_production.md) | How A24's *Backrooms* (2026) sourced, built and lit its furniture; 32 sources |
| [02 film shots](research/office_and_film/02_film_shots.md) | 34 shots, including Red's two stills and timestamped trailer frames, clustered into 8 tableau archetypes with game recipes |
| [03 IP canon](research/office_and_film/03_ip_canon.md) | Kane Pixels' series, the wiki's office levels, the 2002 photo, Backrooms games, licensing |
| [04 model sourcing](research/office_and_film/04_model_sourcing.md) | Downloadable models for 31 furniture types, each license checked against the source page |
| [05 texture sourcing](research/office_and_film/05_texture_sourcing.md) | CC0 materials for every furniture surface; what to download vs generate |
| [06 distortion techniques](research/office_and_film/06_distortion_tech.md) | Why Codex's "memory bleed" failed and the design of the pile generator |
| [10 synthesis](research/office_and_film/10_synthesis.md) | The decision document: decomposition, make-vs-download, shot→game plan, layout rules, per-asset spec, lighting and grade, plus critic notes |

## What the research established

- **The film's "copy-paste" furniture is real duplication.** The set decorator
  bought 20 identical sofas and 40+ identical oak slat-back chairs from a hotel
  liquidator. Nothing post-dates the early 1990s. The piles are built around
  many copies of one object, pieces are intact, and they escalate from
  "merely drab" to ceiling-sweeping towers. The idea came from video-game
  clipping. Some pieces were 3D-scanned so VFX could distort them.
- **The film's offices are emptied offices.** They have dividers that go
  nowhere and full-length cabinets. There are no cubicle farms or desk CRTs, so
  Red's target office is FrontRooms' own design. The film's vocabulary becomes
  the anomaly layer.
- **Lighting is practical troffers with flat opal lenses at 4000 K.** The
  lenses are not prismatic or louvred: the Office already uses opal, and Level
  0 is open (question 3). Lenses are 18 mm or wider. The film was shot
  digitally (Venice 2), so grain is a stylistic choice, not a fact about the
  film.
- **Kane Pixels' canon distorts furniture in four ways:** stretching, sinking
  into walls and floors, repeating, and mounding. The founding 2002 photo has no
  furniture at all, and was taken on a Sony Cyber-shot, not a Nikon.
- **Licensing.** We use the concepts only. Wiki text and images are CC BY-SA,
  and the film and Kane's series are all rights reserved, so no stills or wiki
  text are in the project.

## Decisions (Red approved 2026-10-02)

1. **One consistent kit.** Every office and pile piece is modelled by our own
   Blender scripts (`Tools/Blender/frontrooms_kit`) and textured with CC0
   scans. Still A's pink chair, `Kit_BergereChair`, was first a downloaded one:
   Poly Haven *Green Chair 01*, re-slotted onto the kit's velvet and walnut.
   Phones still draw that one (`Assets/PhoneKits`); elsewhere it is a model of
   our own now (see "Models shared with the Unreal build").
2. **Downloads.** Red approved 37 CC0 items. 35 were fetched (256 MB, MD5
   checked) into `Tools/lookdev/cc0_src`, which is git-ignored, and logged in
   `cc0_src/SOURCES.txt`. The two cgbookcase sets are hotlink-protected, so they
   were skipped. ambientCG masks cover the same uses. Fetcher:
   `Tools/lookdev/fetch_cc0.py`; packer: `Tools/lookdev/import_cc0_textures.py`.
3. **Columns.** Red: pillars are allowed, but their modular size and placement
   are planned and audited by the level-design chat. That chat's rule v1: a 6 m
   structural lattice, 0.9 m drywall columns plus bulkheads in the Office, and
   0.6 m wallpapered columns in Level 0. The map places them and passes them to
   `Dress` as `obstacles`.
4. **Piles are deterministic analytic solves, not physics.** They use intact
   pieces, rest states quantised to upright, side, back, exact 180° or a 30–52°
   edge-lean, exact copy-paste duplicates, and centred landmarks up to 0.95 × the
   ceiling.
5. **Office look.** Flat frosted lens, 4000 K lamps, and a local Office grade
   volume: cooler, greener and less saturated. Level 0 keeps its warm grade.

## Where it lives in the project

| Piece | File |
|---|---|
| Office layout (pods, wall rows, wall units, keepClear connectivity) | `Assets/Scripts/Office/FrontRoomsOfficeKit.cs` |
| Furniture piles | `Assets/Scripts/Office/FrontRoomsFurniturePile.cs` |
| Kit loader (FBX + sidecar, slot materials, colliders, LOD, shadows) | `Assets/Scripts/Office/FrontRoomsKitLibrary.cs` |
| Import settings, LODGroup heights | `Assets/Editor/Rendering/FrontRoomsKitImporter.cs` |
| Look-dev (office room, pile hall, line-up, per-asset close-ups) | `Assets/Editor/Rendering/FrontRoomsKitLookdev.cs` → `Verification/kit_lookdev` |
| Office zone grade | `FrontRoomsPostStack.EnsureZoneVolume(parent, "Office", bounds)` + `Resources/Rendering/FrontRoomsPost_Office.asset` |
| Prop materials (scanned) | `Resources/Surfaces/Prop_*.mat`, made by `FrontRoomsRenderSetup` |
| Asset sources | `Tools/Blender/frontrooms_kit/assets/*.py` (one module per asset), `ingest_cc0.py` for the downloaded chair that phones keep |
| The phone tier's former models | `Assets/PhoneKits` |
| Checks of the shared models | `Assets/Editor/Rendering/FrontRoomsSharedKitTests.cs` |

### Models shared with the Unreal build

The kits whose sidecar names `unreal-mapping` as its `source` are the Unreal
build's: 127 of the models above, three end tiles of the bumper rail and 20
further forms.
`Tools/UnrealMigration` on the branch `unreal-mapping` (`gen_unreal_props.py`
and its `unreal_*.py` modules, on this project's `kitlib`) builds them from
the real objects, and both branches hold the same FBX files. **Do not run
their old module in `Tools/Blender/frontrooms_kit`: it would put the former
model back.** Change them on that branch and copy the FBX over. The sidecar
stays this project's; only `slots`, the triangle counts and `lodDistances`
follow the model.

32 pictures in `Resources/Surfaces/Textures` come from there too: the
plastics, the black, brown and putty steel, `PaintedMetal_N`,
`DoorVeneer_S`, `Run_SoffitPaint`, `Prop_PaperAtlas` and `Prop_CopierPanel`.
The boards, the flip chart and the name cards in the atlas carry drawings and
a running hand that nobody can read, no words, times or sums
(`research/narrative/95_world_text_localization.md`).
`gen_structures_g3a2.py` would write the old paper atlas back under the new
models and `gen_props.py` the old copier sheet; `import_cc0_textures.py`,
`gen_surfaces.py` and `gen_door_wood.py` do the same to the others.

- **Finishes.** A slot `Prop_X_Worn` takes the plain `Prop_X`. The shader
  that draws wear, labels, key legends and carton print is only in the
  Unreal build. The models that need it (cartons, paper stacks, keyboards,
  notice boards, open files) are not here yet.
- **Further forms.** `Kit_X__B`, `__C` and `__D` stand in for `Kit_X`. The
  place in the map picks one, by the same hash as in Unreal
  (`FrontRoomsKitLibrary.FormAt`; no random number is drawn). Only the map
  and the dressing ask for it (`anyForm: true`); everything else that names
  `Kit_X` gets `Kit_X`.
- **Levels.** A level ends where nobody sees the change to the next one: under
  6 pixels or 1 % of the model's box on 1280 x 720, at LOD bias 1 and 2.
  Where it shows all the way, the nearest level stays until the cull.
  `Kit_ChairDolly8` keeps its 4 and 20 m, which `FrontRoomsRunRigTests`
  holds.
- **Phones.** Where the new model is clearly heavier, an import for iOS,
  Android or WebGL draws the former one from `Assets/PhoneKits`, so the
  phone tier weighs what it did. Delete a model there and phones get the
  new one. `Prop_CopierPanel_Former` is the former copier's own print sheet.
  `phoneLodDistances` in a sidecar are the distances that phones keep.

The unit sizes and the map contract (`Dress` and `Build` signatures,
keepClear, budgets) are in `LEVEL_MODULE_SPEC.md`, which the level-design chat
owns.

## Open questions for Red

From synthesis §7. The ones that remain open:

- **Level 0 lens.** Should Level 0 also switch to the film's flat opal lens?
  The film's behind-the-scenes photos show opal. Level 0 is prismatic today.
- **Camera field of view.** Should it be 72° vertical (about 14 mm, matching
  the film's lens) instead of 76°? The map chat owns the camera.
- **Piles in Office halls.** Should 15% of Office halls get a pile? The film
  never shows cubicles and piles together.
- **Revisits.** When the player re-enters a room, should it keep its layout
  with one prop swapped?
