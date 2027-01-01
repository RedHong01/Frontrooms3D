# FrontRooms Unreal migration tools

See the [mapping specification](../../Documentation/UNREAL_MIGRATION_AUDIT.md#current-unityunreal-mapping-specification)
for branch setup, ownership, and the active handoff.

## Pin the Unity inputs

Run the pilot exporter from a Git checkout that contains the source commit.
Resolve the desired revision once, normally from the fetched `origin/main`.
The exporter reads Git blobs at that commit, so local Unity edits and generated
files cannot enter an acceptance run. Use a new output directory outside the
source checkout.

```bash
python3 Tools/UnrealMigration/export_phone_cradle_pilot.py \
  --revision f91d5bb7aa02f5e46ea577de5ec88c4d73c8410a \
  --output ../frontrooms-phone-cradle-input
```

The pilot contains the FBX and JSON, their Unity `.meta` files and
`phone_cradle_manifest.json`. The manifest records the source commit, Unity
Editor version, source hashes, bounds, anchors, collision policy and LOD
distances. Keep the manifest beside the original relative asset paths when
moving the inputs to Windows.

If Unity advances during a test, keep that test's source commit and results
together. Export the newer revision into a new directory. An equal `files` map
and `unityVersion` indicate identical pilot inputs. Run again if they differ,
or if the Unreal importer, project settings or verification tool changed. Use
a clean Windows checkout of the intended Unreal implementation. If applying
an uncommitted integration patch, record the patch hash alongside the checkout
commit.

## Windows geometry acceptance

Use UE 5.8.4 and its Win64 C++ toolchain. Apply the integration to a dedicated
Windows checkout. Start PowerShell in that checkout and run:

```powershell
powershell.exe -NoProfile -File .\Tools\UnrealMigration\run_phone_cradle_pilot.ps1 `
  -InputBundle 'C:\path\to\PhoneCradle' -RepeatImport
```

To export on Windows, use `-UnityRevision <commit>` instead of
`-InputBundle`. Pass `-SourceRepository <checkout>` when the Unity source is
in a separate clone. Pass `-UnrealEditorCmd <path>` for a custom UE install.

The runner verifies the input hashes, builds the Win64 Editor target, imports
the FBX into an isolated package, applies the JSON, then reopens the saved
mesh in a new Unreal Editor process. Check the report and stage logs under
`Migration/Unreal/Saved/PhoneCradlePilot/`. Acceptance covers mesh bounds,
seven runtime sockets, the seat frame, nonblocking collision and reimport.
Keep the report with the Unity SHA and implementation used for the run.

## Bulk content and scene mapping

Run the Windows batch from the dedicated Unreal mapping worktree with UE 5.8.4.
Build the Win64 Editor target before applying sidecars or generating materials.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\run_unreal_asset_pipeline.ps1 -PlanOnly
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\run_unreal_asset_pipeline.ps1 -ImportOnly
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\run_unreal_asset_pipeline.ps1 -FinalizeFrom '<import-only report.json>'
```

The batch reports source counts, missing output packages and deferred records
under `Migration/Unreal/Saved/UnityAssetPipeline/`. The material stage generates
native UE materials and binds mesh slots using the exported profile names and
texture settings. Treat deferred source records and unmapped slots as open
coverage items when reading a batch report.

### Maps that differ from Unity

`Migration/Unreal/SourceArt` holds larger copies of the few maps that are too
coarse at arm's length, under the path of the Unity file they stand in for.
`gen_unreal_maps.py` writes them and checks them against the Unity maps. The
inventory lists such a file as `replacement` and the import takes it instead.
Names, repeats, average colour and average gloss are those of the Unity map.
A map there without a Unity counterpart is listed as `unrealOnly`;
`Metal_Handled_D` gives bare metals their scratches and smears.

`export_unreal_material_factory.mjs` also chooses how a texture is stored: BC7
where Unity uses its high-quality format, RGBA8 for four small relief maps.
Mask maps stay BC1, because the sampler type of every material that reads them
is part of the saved material.

After a change of these maps or formats alone, export the lists again and run
the two short stages (add the project and the usual unattended switches):

```powershell
node .\Tools\UnrealMigration\export_asset_bridge.mjs
node .\Tools\UnrealMigration\export_unreal_import_settings.mjs
node .\Tools\UnrealMigration\export_unreal_material_profiles.mjs
node .\Tools\UnrealMigration\export_unreal_material_factory.mjs
UnrealEditor-Cmd.exe ... -run=ImportAssets -dest=/Game/FrontRooms/UnityImported/Textures -importsettings=<exports>/unreal_source_art_import_settings.json
UnrealEditor-Cmd.exe ... -run=FrontRoomsMaterialFactory -TexturesOnly
```

`-run=FrontRoomsMaterialFactory -Profiles=A,B` bakes only the named surfaces.

Use the Unity version in `ProjectSettings/ProjectVersion.txt` for scene capture.
The batch-mode exporter opens the Unity entry scene, runs the requested seed
until the initial map settles, and records the hierarchy, transforms, mesh
references, generated geometry, material IDs, lights and colliders.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\run_unreal_scene_snapshot.ps1 -Seed 2554 -CaptureOnly
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\run_unreal_scene_snapshot.ps1 -InputSnapshot '<snapshot.json>'
```

Use `-UnityEditor` for an editor outside the usual Hub locations and `-Bindings`
for a JSON object whose `meshes` and `materials` subobjects map source IDs to UE
object paths. The scene importer saves a new map under
`/Game/FrontRooms/UnityMapped` and reports unresolved assets. A partial report
describes a preview map with open mappings. Scene snapshots, reports, generated
packages and editor caches are ignored. Keep the inputs and report for each
reviewed revision together.

## Runtime rules and streaming

The native generator computes the initial procedural Level 0 rule layer from
the seed, profile parameters, revision and tier. The runtime preview calls
that generator as the player moves. It builds and retires chunks and uses UE
mesh instances for the resulting shell. Its map contains the preview game
mode and generates the shell at Play.

The Unity oracle is an acceptance input. Export the procedural fixtures with
the project's exact editor version and the existing golden exporter, passing
`-frontRoomsExportNoModules` and `-frontRoomsExportRevision` as needed. Then run
`FrontRoomsRuntimeParity` in the Win64 Editor build with `-GoldenRoot` and `-Report`
set to absolute paths. Add `-StreamingSmoke` to check chunk load, retire and
reseed behavior. Add `-PreviewLevel` under `/Game/FrontRooms/UnityMapped` to save
a fresh runtime preview map.

The authored fixture export reads the Level 0 generation settings, the ordered
room module library, and exact kit footprints from the installed Unity Editor:

    -executeMethod FrontRoomsUnrealChunkExporter.ExportGoldenChunksCommandLine
    -frontRoomsExportAuthoredModules -frontRoomsExportSourceCommit <full Unity commit>
    -frontRoomsExportRadius 4 -frontRoomsExportSeeds 2554,20388,20261001

Run again with -frontRoomsExportRevision 3 to add the second revision. The
result lives in Migration/exports/unity_chunks/authored_modules. Pass that
directory as -GoldenRoot (or its revision-3 child) and pass its module-catalog.json
as -ModuleCatalog. The verifier compares the four library definitions, all
rotated room data, placements, room edges, lamps, column styles and key anchors.
Chunk JSON is read only by the verifier.

To install the playable preview data, add -InstallModuleCatalog and
-SidecarReport=<sidecar-report.json from the successful apply stage of the bulk
asset pipeline>. The install checks the actual imported static meshes and
writes the ignored Content/FrontRooms/RuntimeData/module-catalog.json. Add
-StreamingSmoke to check live stamps, meshes and collision-bearing doors as they
stream and reload. For a new local map, add
-PreviewLevel=/Game/FrontRooms/UnityMapped/Level0_AuthoredRuntimePreview.
Open the preview in the editor and press Play. When launching with -game, append
?Seed=2554 to the map path to reproduce the seed-2554 smoke.

The procedural preview uses body-contact walk and barge opening. A door's resting side survives stream reload. The campaign exercises the reception lock, station keys, stairs, window break and Relay arrival on the live generated layout. The static scene snapshot remains a placement reference for checking rendered content.

The Unity entry point FrontRoomsUnrealCarveExporter.ExportCommandLine accepts
-frontRoomsExportSourceCommit and writes
Migration/exports/unity_chunks/carve/map-carve.json. Its two cases exercise the
actual cache and start layout, a controlled negative-boundary case, reception
edge switching, room removal and key relocation. The native overlay applies these operations independently of a world actor.

The station export uses the Unity entry point
FrontRoomsUnrealStationExporter.ExportCommandLine with
-frontRoomsExportSourceCommit after the Unreal LOD0 imports. Copy both
station-art.json and lower-station-art.json from
Migration/exports/unity_chunks/station/ to
Migration/Unreal/Content/FrontRooms/RuntimeData/. The first file holds the
reception set and the second holds the Waiting and Desk stations, their
authored kit footprints, collision boxes, anchors, and floor-band settings.

Floor 1's reception has two sets. Every campaign reads first-room-art.json: it is
the station-art.json that an export from Unity c6fbf18f or later writes (18
props, one door, the guard's desk), copied under that name. The file called
station-art.json stays the one of ba1e6b10 (29 props), which the older reception
behind the switches OneDoor, DeskTerminal, RaiseSignsIn and HallScene still needs.
Do not let a new export overwrite it.

Run FrontRoomsRuntimeParity with the authored fixture inputs plus
-TitleSmoke, -ReceptionSmoke, -ExitSmoke and -WindowSmoke. The report checks the title handoff, actual reception
targets and unlock timing, then crosses two walkable stairs by default.
For a longer run, invoke `FrontRoomsUnrealFloorOracle.ExportCommandLine` with
Unity's `-executeMethod`, the pinned `-frontRoomsExportSourceCommit` and the
`-frontRoomsFloorOracleOut` JSON path. Pass that JSON to the UE commandlet's
`-FloorOracle=<path>` alongside `-ExitSmoke`. The Floor 1–10 fixture uses seed
20656951 with Tier 1 fixed and compares floor seeds, exits and station layouts
after each descent. Add Unity's `-frontRoomsFloorOracleFindVestibule` to search
for the authored one-cell fallback, and pass that JSON separately as
`-VestibuleOracle=<path>`. Its seed 20656953 verifies real floor collision,
the 1.40 m seal, the 0.30 s blackout, the in-place reseed and the arrival
door's four-metre closing gate. The same run then takes the original Office
station charger and verifies the next eight walkable descents through Floor 10.

In the default two-descent smoke, Floor 2 uses
the source Waiting station's key and charger. Floor 3 retains the charger
and starts with its own key state. Window smoke checks early crack persistence,
pane and frame collision, and the vault path.

For a new local campaign preview, pass
-CampaignPreviewLevel=/Game/FrontRooms/UnityMapped/Level0_CampaignPreview.
Open it in Win64 Editor and use Play, then Space on the title. E interacts,
E or S closes the placard, and Tab raises or lowers the handset. The handset
records the read station plan and room cells as the player explores.

### Scene 4 Structures pool district

From the mapping worktree, run Unity 6000.6.3f1 in batch mode with
`-executeMethod FrontRoomsUnrealPoolRouteExporter.ExportCommandLine`,
`-frontRoomsExportSourceCommit <full Unity commit>` and
`-frontRoomsPoolRouteOut <acceptance directory>`. Use an ignored acceptance
directory under the Unreal project's `Saved` folder. The exporter produces
`pool-route-a.json` and `pool-route-b.json`, with the original rooms, cells,
edge openings, return and approach paths, stairs, and all 17 inspection points.
It samples floor ramps and visible treads separately. Pass
`-frontRoomsPoolRouteSeed <integer>` to override the source profile seed.
The Unity exporter tries both variants on each candidate and records the
first shared acceptance out of 24 attempts. It also writes
`pool-module-library.json` with the original 15 authored modules.

The exporter also writes `pool-map-catalog.json` with the Scene 4 source
profile, original generation settings and ordinary room modules.

Use `UnrealEditor-Cmd` with `-run=FrontRoomsPoolRoute`,
`-LiveSeed=<requested seed>`, `-ModuleLibrary=<pool-module-library.json>`,
`-MapCatalog=<pool-map-catalog.json>` and a fresh
`-OutputMap=/Game/FrontRooms/PoolRoute/Scene4_Live`. Supply both
`-VariantA=<pool-route-a.json>` and `-VariantB=<pool-route-b.json>`
to compare every generated room, cell, edge, guide stop and approach
against the Unity exports before saving the map. The map stores the two
catalogs. Unreal searches the original candidates and builds both routes
when Play starts. For standalone runs, append `?PoolSeed=25?PoolVariant=B`
to the map URL to request the second-attempt route from the reference test.

Recorded-plan maps use the same commandlet with `-VariantA` and
`-VariantB`. Provide `-ModuleLibrary` to verify both original plan hashes
before saving. Use `-RouteMaterialsOnly` with DX12 and
`-AllowCommandletRendering` to bake the route finishes, water, caustics,
dressing kits, valance materials and classic EXIT palette. The generated
maps and materials are versioned, the acceptance logs are ignored by Git. With
`-PoolRouteMap=/Game/FrontRooms/PoolRoute/Scene4_Live`, add
`-ValidatePoolWaterGeometry` and `-ValidatePoolValances` when running
`FrontRooms.Structures.PoolRouteCollision` to check both variants in
the running game world. Add the `-ValidatePoolFixtures` and `-ValidatePoolNiches` flags to also verify actual mounted lights, small spa-step rings,
aim and lens drive.

In the Editor pool route map, press Play to generate the scene. V switches
variants, the bracket keys visit the guide stops, and E operates the doors.
The main campaign preview opens by default. The opt-in Scene 4 map follows
the original laboratory route through its EXIT well and dark zone.

Run Unreal's Automation panel group `FrontRooms.Phone`, `FrontRooms.Relay`
or `FrontRooms.Windows` for the focused checks. The original Unity fixtures
for the Relay rig and pursuit live under the mapping worktree's ignored
`Saved` directory with the other acceptance artifacts.

## Playable visual checks

The renderer uses Standard ACES with the original ACES 1 transform in the
Windows HDR preview. Bake the held and docked panel with `-run=FrontRoomsMaterialFactory -PhoneDockedPanelOnly`. Use `-PrintedSurfacesOnly` to regenerate the
wallpaper surfaces from the original arrays and an asset-pipeline manifest.
The `FrontRooms.Wallpaper.CuePixels` and `FrontRooms.Phone.Display` automation groups check these
resources in the engine.

The Unity floor oracle accepts the `-frontRoomsFloorOracleLastFloor` option
to extend a run beyond the default tenth floor. Pass the resulting JSON
to the Unreal runtime parity commandlet as `-FloorOracle`.

## Portable checks

```bash
python3 -B -m unittest \
  Tools/UnrealMigration/test_map_hash_reference.py \
  Tools/UnrealMigration/test_sync_unity_unreal.py \
  Tools/UnrealMigration/test_export_phone_cradle_pilot.py
```

`export_contract.py` and `export_kit_manifest.py` still provide whole-project
JSON exports. Their historical saved exports and fixture counts predate the
current Unity tree. The pilot covers one mesh and its explicit sidecar
contract. Expand coverage to phone interactions and audio after the relevant
Unity scripts and FMOD banks are available together at a source commit.

## Wall-row visibility

Compile the wall-row job from the selected Unity source before the Win64 Editor
build. The script uses .NET SDK 10 and stages the library and source hashes in
`Migration/Unreal/Saved/WallRowsNative`. The Editor build stages the library
beside the project binary. Build the material factory after compiling the
project and use `-WallRowsOnly` to rebuild just the light function. The
same solver exposes unquantized rows for the room-tone calculation.

The material factory's `-TitleLightOnly` mode generates the title gate
and the title and map ambient materials. `-RunD9Only` generates the Run's
ambient material, which the complete factory run leaves out. All three
ambient materials also light the strip of wall below the ceiling that a
painted square lamp's spot cannot reach. Use `-TitleLampLensesOnly` for
the driven copies of the authored lens materials in
`FrontRooms/UnityImported/TitleLenses`. These copies retain their source
textures and are regenerated independently of the gameplay fixture
materials.

```powershell
.\Migration\UnrealWallRows\build_native_wall_rows.ps1 -DotNet $DotNet -Runtime win-x64
& $UnrealEditorCmd $Project -run=FrontRoomsMaterialFactory -WallRowsOnly -unattended -nop4
```

Use the bundled .NET executable from the Unreal installation or an installed
.NET SDK 10. A rendered run of `Level0_CampaignPreview` reports actual bound
lamps and occupied cells.

Use the material factory's `-AirAnalyticOnly` mode for the Low air pair. The
normal material factory also builds it. Compile the enabled
`FrontRoomsAirRenderer` project plugin with the Win64 Editor to build the
desktop High shaders. Run `FrontRooms.Air` with DX12 to test haze, world
motes, occlusion, fixture lighting, ambient order and streamed cells. The
Editor accepts `-FrontRoomsAirQuality=1` for Low haze or
`-FrontRoomsAirQuality=0` to keep only the independent world motes.
Add `-FrontRoomsMotes=0` to suppress those motes in any tier. Use
`-LampSpecialOnly` in the material factory to build the pendant and WallBox
glow and the troffer ceiling soil. Run `FrontRooms.Air.LampSpecialMaterials`
after the bake to check the actual mesh bindings, fixture drive and soil cull distance.
Use `-SquareLampOnly` for the square lamp (`Troffer_L11`): its lens, which
draws the lamp's inside from the `LensDepth` and `LensGain` textures, and its
ceiling soil. Import the kit's model and all seven textures first, and pass the
factory manifest that holds its lens material. `FrontRooms.Lamps` checks the
kit, the cells, the painted light and the title rooms. The console variable
`FrontRooms.Lamps.Square 0` hangs the long lamp again.
Use `FrontRooms.Materials.WorldProjectionRender` for the station floor's metre
coordinates and `FrontRooms.Title.DoorRenderedSections` for the actual wood
material in the raster draw. The material factory binds the generated
pendant/WallBox glow, troffer soil and door leak card in their original slots.
Runtime title components resolve materials separately from the static slot
scan. Run `FrontRooms.Lighting.ShadowHandoff` to verify the desktop caster
handoff and `FrontRooms.Stair.Authored` to check the two stair routes after
baking the stair materials with `-StairLightsOnly`.

The Unreal project opens into `Level0_CampaignPreview`. Use the existing smoke
commandlet with `-RuntimeMapOnly` to verify the furniture in the historical
`FrontRoomsRuntime` map through its source mesh redirects. Pass
`-ImportedAssetsOnly -Bridge=<asset_bridge.json>` to check each required
static mesh and texture source in the current bridge manifest.

## Pipelines of a Windows release

Direct3D makes a pipeline for every combination of shaders and render states.
The engine prepares those it can foresee while a level loads. The others are
made when they are first drawn, and that frame waits. A release therefore
carries a recording of them, which the title loads before it offers the start.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\package_unreal_win64.ps1 -ReleaseDirectory '<folder>'
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\record_unreal_pipelines.ps1 -ReleaseDirectory '<folder>'
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\UnrealMigration\package_unreal_win64.ps1
```

The second script plays the first release at every quality level, with and
without ray tracing, and writes one file to
`Migration/Unreal/Build/Windows/PipelineCaches`. The second package picks it up.
Record last, after all changes to shaders, materials and lighting. Older
entries do no harm, but a changed shader is no longer covered by them.

The log of a Development release holds a line with `PSOPrecacheState: Missed`
for every pipeline that was not ready. Start it with
`-dpcvars=r.PSOPrecache.Validation=2` to read the pass and the material of each.
Editor builds never prepare pipelines, so only a packaged game can be judged.

## Hitches

`FrontRooms.StreamingRoute` plays a fixed way through the campaign: the start
click, walking and running across chunk borders, down through the closed lobby,
caught and retry, and down the stairs. `frames.csv` holds the time of every
frame with its phase. `FrontRoomsStreamingRoute.cpp` lists the switches.
Compare two builds on the same route, with nothing else on the graphics card.
In a `-csvCategories=FrStream` profile or an Unreal Insights trace every step of
the map building has a timer of its own. With `-FrontRoomsRouteShots
-Deterministic -FPS=60` the route takes pictures instead, at the same moments in
every build. The frame times of such a run mean nothing.

`FrontRooms.Streaming.SteppedMap` proves that a map built a little every frame
equals one that is built in a single call.

## Authored title doors

In Unity 6000.6.3f1, use the pinned source and invoke
`FrontRoomsUnrealTitleVignetteExporter.ExportDoors` with `-executeMethod`
and `-frontroomsTitleDoorsOut`. The resulting directory contains
`title-doors.json`, the original door meshes, transforms, LOD groups,
collision boxes and pane material parameters.

Run UE's `FrontRoomsScene` with `-TitleDoors=<title-doors.json>`,
`-AssetBridge=<asset_bridge.json>` from the full imported asset run, and
`-TitleRuntime=<project>/Content/FrontRooms/RuntimeData/title-doors.json`.
Use `-AllowCommandletRendering -d3d12 -RenderOffscreen` to compile its
native materials. Verify `FrontRooms.Title.DoorGeometry` and
`FrontRooms.Title.DoorGlassRender` using DX12. The latter measures
actual rear-light transmission through the same authored pane in both
states while the door stays closed.
