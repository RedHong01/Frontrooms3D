# Shader loading: how shipped games avoid first-use hitches, and what FrontRooms does

Line 着色器预加载优化 (`shader_prewarm`), 2026-11-12. Sources in `SOURCES.md` (S1 ...). The FrontRooms standard that follows from this is `10_spec.md`.

Red, 2026-11-12: "我需要你解决shader加载不出来这个问题，是否可以预加载，避免每一次我点击一次play就从头加载一次，同时对于未来新生成的build也是，我希望每一次都在开头直接把着色器加载完，避免进入游戏之后会因为没有加载好着色器再碰到门的时候卡顿一下，我需要你搜索专业的3A游戏如何处理着色器加载的问题，然后去对editor里的游戏包括未来的build打包规范都进行优化"

## 1. Why the hitch happens

- On Metal, Vulkan and Direct3D 12 the GPU code is finished when a **pipeline state object (PSO)** is built: one shader variant plus the state it is drawn with (vertex layout, render-target formats and sample count, blend, depth, cull). The engine only learns it needs a PSO when a draw call asks for it; if the PSO does not exist yet, the frame waits while the driver compiles it (S1, S4, S9). Unity's profiler names the two steps `Shader.CreateGPUProgram` (the variant goes to the driver) and `CreateGraphicsPipelineImpl` (the PSO) (S2).
- An uber-shader multiplies this: every combination of keywords is a separate variant. FrontRooms/Surface splits on lighting keywords the renderer sets at run time (`_SHADOWS_SOFT`, `_SCREEN_SPACE_OCCLUSION`, `_ADDITIONAL_LIGHT_SHADOWS`, `LOD_FADE_CROSSFADE`, `_FR_MESH_UV`) times material keywords (`_FR_TILE`, `_FR_SHEEN`, `_FR_TRANSLUCENT`, `_EMISSION`, `_FR_DETAIL`, `_FR_PRINT`, ...). A door that reveals a new light, a shadowed lamp or a new material meets a variant that was never drawn: that is the hitch at the door.
- The Unity Editor adds a third, much slower step: it compiles the HLSL itself (FXC, then HLSLcc to Metal) the first time a variant is drawn, caching the result in `Library/ShaderCache` (S5). FrontRooms/Surface is 211 KB of source; one ForwardLit variant is about 470 KB of Metal code.

## 2. What shipped games do

1. **Consoles**: fixed hardware, so shaders and PSOs are compiled offline and ship as binaries. Nothing compiles at run time.
2. **Recorded PSO caches** (PC and mobile): play-test runs log every PSO the game used; the list ships with the game and is compiled at startup or behind a loading screen. This was Unreal Engine's recommended practice up to 5.2 ("bundled PSO cache") and is still used for the global, full-screen PSOs created in the first frames (S9, S10, S13).
3. **Load-time precaching**: when an object loads, the engine works out every PSO its materials can need (each mesh pass: base, depth, shadow, velocity, ...) and compiles them on background threads before the object is drawn; an object whose PSO is late waits a frame or uses a default material instead of stalling the frame (Unreal 5.2+, S9). Global PSO compilation runs while the main menu shows, and Epic's guidance is to hold the loading screen until the precompile count is zero (S9).
4. **A first-launch "compiling shaders" step**: many PC releases compile the whole set before the menu with a progress bar; later launches hit the driver's cache. Epic gives "less than a minute on medium spec CPUs" for an empty driver cache (S9). Digital Foundry's position is that compilation must never be tied to the frame being rendered (S11).
5. **Driver and OS caches** keep compiled PSOs across launches (D3D12 and Vulkan driver caches, Apple's Metal shader cache; Valve pre-builds them per GPU and driver for Steam, S11). Apple's Metal binary archives let a game keep or ship compiled pipelines explicitly instead of relying on the system cache, which can be purged (S12).
6. **Validation**: shipped games count PSO misses at run time (Unreal `r.PSOPrecache.Validation`, `stat PSOPrecache`; a runtime PSO compile over 20 ms counts as a hitch) and test smoothness with cleared driver caches (S9).

## 3. The Unity 6 tools for the same jobs

- **GraphicsStateCollection** (S1-S4, S8): trace the variants and their graphics states while the game plays (development builds and the Editor; not release builds), save a `.graphicsstate` file (JSON, imported as an asset that `Resources.Load` returns), and warm it at startup with `WarmUp` or `WarmUpProgressively`, both returning a JobHandle (asynchronous unless completed at once). `traceCacheMisses` records what the warm-up missed into `cacheMissCollection`, which can be appended to the collection. Best practice: one collection per graphics API and platform, warmed during loading. On DX11, OpenGL and WebGL it falls back to plain variant warm-up.
- `ShaderVariantCollection.WarmUp`, `Shader.WarmupAllShaders` and Graphics settings' "Preload Shaders" build the **wrong PSOs** on Metal, Vulkan and D3D12 (no graphics state) and are not recommended there (S3).
- **Editor**: asynchronous shader compilation draws a cyan placeholder while a variant compiles (S5); `ShaderUtil.CompilePass(material, pass, forceSync)` requests a variant, `ShaderUtil.IsPassCompiled` and `ShaderUtil.anythingCompiling` report progress (Unity 6000.6 API docs).
- **Players**: `Shaders.VariantsUploadedToGpuLastFrame` lists each variant uploaded to the driver in the last frame with its milliseconds: a miss detector that works without tracing.

## 4. FrontRooms findings (2026-11-12, measured)

- Red's Editor (started 11:00): 79 shader compiles in 12 minutes, 66 distinct; 50 were FrontRooms/Surface ForwardLit. `FrontRoomsSurface.shader` had changed at 06:48, so its cache (277 files from 11-04 to 11-08) no longer matched: every landing on that shader or its includes restarts the cost.
- `Editor/Rendering/FrontRoomsPlayModeShaderCompile.cs` turns asynchronous compilation off for Play mode (so nothing draws cyan). Each missing variant then compiles **synchronously, one after another, on the main thread**: the black frozen window with "Compiling shader" in Red's screenshot.
- Clone `proj_alarmtell` (same shaders, cold cache), probe runs 11:31-11:47: the title's first Play frame took **88.9 s**; one Edit-mode view of the game scene took **373.9 s** (both synchronous). Ten fresh ForwardLit variants requested asynchronously all compiled in parallel, each 16-44 s, about 45 s for all ten.
- Tracing works in Editor Play mode on Metal: the title view alone is 25 variants and 29 pipeline states (FrontRooms/Surface, Glass, ScreenVideo, URP Lit and Unlit, SSAO, Bloom, UberPost, LUT).
- The first autopilot trace (title, start room, floor 1 with the Relay; cut at the playtest's 240 s by the synchronous compiles it was measuring) held 106 variants and 129 pipeline states: FrontRooms/Surface 61 (ForwardLit 30, DepthNormals 24, ShadowCaster 7), Glass 10, URP Lit/Unlit 9, the rest post-processing and blits. Warming all 129 in a fresh Editor took 278 ms.
- With the collection warmed, the second autopilot run compiled 1 variant during the whole 75 s walk (run 1: 28 in its first two minutes). The warm-up's `cacheMissCollection` stayed empty in the Editor although that variant was new, so FrontRooms traces whole runs and merges them instead.
- `GraphicsStateCollection.WarmUp` does not check the file's platform or API fields: copies marked OSXPlayer, Direct3D11 or Null all warmed every state in the Editor. A collection traced in the Mac Editor is therefore usable by the Mac player (same Metal API, S8); the fields are still written correctly (a new collection starts with platform 54 / API Null until set).
- Nothing warmed shaders before: `m_PreloadedShaders: []`, no ShaderVariantCollection or GraphicsStateCollection in the project; the existing warm-ups (glass fracture JIT, map Prewarm, DressJob) are CPU only.

- In use (16:35): Red's own Plays grew the shipped set from 113 to 295 variants and 452 states with no one touching it. They also carried scene 4's shaders (Water, WaterFlow, LampPool, Structures/Placard Text, RunB/SoffitHalo) and the Editor's own IMGUI into the shipped set, so traces are now routed by scene: build scenes feed the shipped set, other scenes their own Editor-only set (`10_spec.md` §2).
- Scene 4 builds each district on its first visit, and the pool tile variants compile in about 150 s each (FXC on LW8's wet-deck code). A sweep that visits every district and stop, pass 1 asynchronous (it queues every variant it meets on all compiler processes) and pass 2 traced, records scene 4 without waiting variant by variant.

## 5. What FrontRooms adopts

The recorded-cache approach (2) with Unity's GraphicsStateCollection, plus the Editor-side precompile, plus the miss validation (6). Details, the upkeep and the build rules: `10_spec.md`.
