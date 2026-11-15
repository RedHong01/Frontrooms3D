# FrontRooms shader prewarm: the standard for the Editor and for every build

Line 着色器预加载优化 (`shader_prewarm`). Why: `00_research.md`. Sources: `SOURCES.md`. One rule above all, as in shipped games: **no shader is compiled while the game is being played** — not in the Editor's Play mode, not in a player.

## 1. What runs where

| When | What happens | File |
|---|---|---|
| Editor, edit mode, after a shader, include or set changes, after the active scene changes and after each domain reload | every variant of every set that is not compiled is requested with `ShaderUtil.CompilePass` (asynchronous): all compiler processes in parallel, a "FrontRooms shaders" item in the status bar; the active scene's own set first (the shipped set for the game scene, its scene set for any other scene) | `Assets/Editor/ShaderPrewarm/FrontRoomsShaderPrecompile.cs` |
| Editor, Play pressed while the active scene's variants are still compiling | that Play is cancelled, the Game view shows how many are left, Play starts by itself when the last one is in; pressing Play again starts at once (what is left then compiles on first use). Variants of other scenes never hold Play | same |
| Editor and players, before the first scene loads | the game's own warm-up: the platform's shipped set is warmed on worker threads (`GraphicsStateCollection.WarmUp`, asynchronous), so the pipelines exist before the title is shown; in the Editor also the active scene's own set, each only once the Editor has compiled it | `Assets/Scripts/ShaderPrewarm/FrontRoomsShaderPrewarm.cs` (+ `FrontRoomsShaderPrewarmRunner.cs`) |
| Players, after the warm-up | each variant still uploaded at draw time is logged: `[FrontRooms] SHADERS - first use at draw time, N ms: ...` (40 lines, then a sum each minute) | same |
| Editor, end of each Play | the Play's whole trace is merged (each variant and state kept once) into `Library/FrontRoomsShaderPrewarm/` and, in the main project's interactive Editor, into the set of the scene that was played: the shipped set from build scenes (today FrontRooms3D only; the Editor's IMGUI is left out of it), `Assets/Editor/ShaderPrewarm/Scenes/<scene>/` from any other scene. A clone or batch run writes `Library/FrontRoomsShaderPrewarm/Routed/<Shipped or scene>/` instead | `FrontRoomsShaderPrecompile.cs` |
| Development player of a platform without a collection | traces its own run; saved on pause and quit to `persistentDataPath/ShaderPrewarm/<name>_trace.graphicsstate` and sent to a connected Editor | `FrontRoomsShaderPrewarm.cs` |
| Every player build | one log line: which collection the player warms (variants, states, date), or a warning that this platform has none | `Assets/Editor/ShaderPrewarm/FrontRoomsShaderPrewarmBuild.cs` |
| Clone, batch | `fr test <clone> FrontRoomsShaderPrewarmTrace --method RunBatch --graphics --no-quit`: compiles the sets, plays the main scene on the autopilot while drawing and tracing. `--method RunStructuresBatch`: scene 4, every district (keys 0-9) at each stop and on a 3 x 3 grid inside its box, four headings each; pass 1 compiles asynchronously (placeholders, all variants queued at once), pass 2 draws for real and is traced | `Assets/Editor/ShaderPrewarm/FrontRoomsShaderPrewarmTrace.cs` |

## 2. Collections

- One per platform and graphics API, named `<Platform>_<GraphicsDeviceType>.graphicsstate`: `OSX_Metal` (Mac Editor and Mac player), `IOS_Metal` (iPhone and iPad), `Windows_Direct3D11` / `Windows_Direct3D12`. WebGL is its own track (RULES 5): `FrontRoomsShaderPrewarm` does nothing in WebGL players until the WebGL line adds `WebGL_OpenGLES3` / `WebGL_WebGPU` and lifts the `UNITY_WEBGL` guard in `Boot` (there Unity falls back to plain variant warm-up, S4).
- Shipped from `Assets/Resources/ShaderPrewarm/` (Resources puts them in every build; the player loads the one for its device): what the build scenes draw.
- Editor-only scene sets in `Assets/Editor/ShaderPrewarm/Scenes/<scene>/` (an Editor folder never ships): what scene 4 (FrontRoomsStructures), the Level Designer and the other non-build scenes draw. The Editor precompiles and warms them; players never see them, so structures stay inert for the build (RULES 5b) until they move into the game and the game scene traces them.
- Per machine extras in `Library/FrontRoomsShaderPrewarm/` (never in git).
- The file is JSON (LF), imported by Unity's GraphicsStateCollectionImporter. It names each variant (shader, pass, keywords) with the pipeline states it was drawn with (vertex layout, render targets, blend, depth).
- It grows by itself: each Play in the main project's Editor adds what it met for the first time (Editor-only shaders left out). Red commits it with the rest.

## 3. Rules for every line

1. Nothing extra for a new shader, material or keyword: the next Play in the main Editor traces it, the next build warms it. For a build before anyone has played the new content, run the trace tool in a clone and land the collection it grew.
2. A landing that changes a shader restarts that shader's variants: the Editor recompiles them in the background as soon as it imports the change; Play waits for them. FrontRooms/Surface is the long one (section 5).
3. Read the build log's `[FrontRooms] SHADERS - build` line. A warning means that platform warms nothing.
4. iPhone, iPad (and Windows) need their own collection, traced on the device: play a development build for a few minutes; land `persistentDataPath/ShaderPrewarm/IOS_Metal_trace.graphicsstate` as `Assets/Resources/ShaderPrewarm/IOS_Metal.graphicsstate`. Until then those players behave as before and log their first uses.
5. Check a player with its Player.log: `[FrontRooms] SHADERS - prewarm OSX_Metal: a/b pipeline states (c variants) built in d ms` at boot, and no `first use at draw time` line afterwards. Each such line names a gap.
6. Do not use ShaderVariantCollection warm-up, Graphics settings' "Preload Shaders" or `Shader.WarmupAllShaders` on Metal: they build the wrong pipelines (S3).
7. Settings, per machine, menu **FrontRooms › Shaders**: Compile the game's shaders now, Status, Wait for shaders before Play (on), Trace each Play (on), Save traces into the project collection (on).

## 4. Owners

- This line: the files in section 1 and the collections.
- 游戏视觉: the shaders and `Editor/Rendering/FrontRoomsPlayModeShaderCompile.cs` (synchronous compiles in Play mode stay: with the precompile they only fire for a variant nobody traced yet).
- 关卡设计: the title and start flow; `FrontRoomsShaderPrewarm.Done` / `Progress` / `Completed` are there if the start prompt should wait for the warm-up.
- App Store · 构建: `snapshot_build.sh`; the build log line in section 1 is what to check.

## 5. Measured (2026-11-12, M-series Mac, clone with a cold cache)

| Case | Time |
|---|---|
| Play, synchronous compile of the title's first frame | 88.9 s |
| Edit mode, synchronous compile of one view of the game scene | 373.9 s |
| One FrontRooms/Surface ForwardLit variant, synchronous | 10.2 s |
| Ten fresh ForwardLit variants, asynchronous in parallel | 16-44 s each; the two with `_FR_TILE` 164-169 s; all ten in 169 s |
| Autopilot run with the collection warmed (Editor Play) | precompile 0.6 s from the disk cache, warm-up of 147 states 1.3 s, 0 compiles in the 75 s walk |
| Scene 4 sweep (all ten districts, 151 views, 4 headings) | pass 1 604 frames, compilers idle after 188 s, pass 2 traced: 189 variants, 299 states |
| Scene 4 Play with its set compiled | warm-up of 299 states 625 ms; 0 compiles while every district is built and visited |

Why `_FR_TILE` was slow (游戏视觉, `research/surface_detail/60_build.md` §7.10): the Metal leg is FXC itself, and LW8's wet-deck code (06:47) triggers an FXC pathology: the pool tile compiles in about 15 s without it and 140-154 s with it. 游戏视觉 is moving those terms behind a keyword that only scene 4's wet-deck drive enables (DECKWET-KEYWORD); the game's variants then compile in about 15 s again. Scene 4's keyword-on variants stay slow, which is what the structures sweep is for.

## 6. Other warm-ups in the project (checked 2026-11-12, so nobody builds a second system)

- `FrontRoomsInspectLook.Prewarm` (desktop): one frame of the DOF volume at `MapRunStarted`, so the Bokeh passes exist before the first object close-up (`research/inspect/10_design.md` §3.7). Kept: the frame is identical to the base, and the collection holds the same Bokeh passes from the traces.
- CPU warm-ups, not shaders: `FrontRoomsMapWorld.Prewarm` (with `FrontRoomsDressJob.WarmUp`, `FrontRoomsKitLibrary.Prewarm` and the station planner), `FrontRoomsGlassBreakable.StartWarmUp` (Mono JIT of the fracture code), `FrontRoomsGlassDebrisWorld.Prewarm` (shard pool).
- Run! B's planned ShaderVariantCollection warm-up (`research/room_visuals/run_b_production/10_plan.md`, row "Variant prewarm") was never built (no ShaderVariantCollection anywhere in `Assets`). Do not build it: on Metal it makes the wrong pipelines (S3). Its `_LIGHT_COOKIES` and `RunBeamCone` variants join the collection the first time a Run! room trips in the main Editor; for a build before that, trace a Run! room in a clone.
- `research/inspect/10_design.md` §3.7 calls the GraphicsStateCollection warm-up "UNVERIFIED on 6000.3". Verified on 6000.6.3f1 on 2026-11-12: tracing in Editor Play, the `.graphicsstate` import, `Resources.Load`, `WarmUp` (`00_research.md` §4).
- `research/tech_art/20_ranked_changes.md` has no boot-cost row. The warm-up runs on worker threads and never blocks the main thread (147 states in 1.3-1.5 s in the Editor).
