using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using FrontRooms.Map;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Jobs.LowLevel.Unsafe;
using Unity.Profiling;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Per-lamp WALL ROWS and ROOM TONE (the Lighting line; research/light_design/20_light_leaks.md 4.1 option 1, 4.2 D2, 8, 8.1).
/// Red chose both on 2026-12-04 for phones and every setting without ray tracing, saw the clone prototype's A/B the same day
/// and asked to land it with that look. This is the prototype's C# part (lighting/proto/FrontRoomsWallRows.cs, W1-W4), made the
/// map's own: it reads the map's fields directly (built, BuiltChunk.fixtures and doors, Fixture.light, Door, ArchOpening,
/// EffectiveEdge, ZoneOf), never changes them, and computes the rows in a Burst job.
///
/// WALL ROWS. Every lit map lamp keeps one polar row of 512 angle bins (atan2(dz, dx) in [0, 2 pi) round its Light): the
/// horizontal distance to the near face of the first full-height obstruction (+0.05 m, capped at range + 1) and to the first
/// opening crossed before it, with that opening's head and sill (world y). 1536 rays a row (4 sub-rays a bin, boundaries
/// shared), Amanatides-Woo over the cell lines of a window of up to 15 x 15 cells round the lamp, each line a 0.16 m slab; a
/// lattice point is a solid 0.16 m square wherever an edge that is not open meets it; an edge into a cell that is not built
/// (or is reserved: the start area, X, pool cells) is a wall. In a bin, sub-rays on one continuous face form a group and
/// wallDist is the least of the groups' farthest hits (a face seen at a grazing angle keeps its far end lit; across wall ends,
/// jambs and corners it is the least, so an error darkens). The first opening of a bin wins, its head the lowest and its sill
/// the highest of the sub-rays that cross it. FrontRooms/Surface multiplies each map lamp's attenuation by the row's verdict.
///
/// ROOM TONE. A toroidal 128 x 128 table of WORLD cells (floor(world xz / 3) mod 128, what the shader computes) holds, per
/// cell: lamp row + 1 (0 while the cell has no ENABLED lamp with a row), fill 0..1, the zone theme, built 0/1 (2: built and shed,
/// A97 item 7's A1a; readers test built as > 0.5). The fill of a
/// built cell c is clamp01(sum over lit lamps L with a row within 2 cells (Chebyshev) of share(L) x fall x vis(L, c) / 1.6):
/// share = clamp01(intensity / base intensity), fall 1 / 0.5 / 0.25 by ring, vis the row's own verdict on c's centre at 1.0 m.
/// The shader scales the ambient by lerp(_FR_RoomToneFloor, 1, fill) x the theme's tint. While room tone is on, this partial
/// holds the scene's shadowless directional fill ("Soft ambient direction", FrontRooms3D.unity; by that name, else the first
/// directional light, none tolerated) disabled through FrontRoomsFillHold, the one hold it shares with the title stream's room
/// tone (Lighting, T1_title_audit.md 5.4), and lets go the moment room tone goes off: the fill comes back, enabled or not as it
/// was found, once nobody holds it. The scene and FrontRooms3DGame.ApplySceneLighting keep the fill enabled.
///
/// When. Both are on in the game whenever this map is active (begun) on desktop, iPhone and iPad. WebGL players default to
/// both off (WallRowsPlatformDefault): FrontRooms/Surface compiles both out on WebGL, so WebGL keeps today's look and its fill
/// and runs no rows. WallRowsForTools and RoomToneForTools switch them for A/B captures, WallRowsForQuality and
/// RoomToneForQuality for a quality preset. A switch reads 1 only after a step that made and bound both textures. With no map,
/// a map not begun, disabled or destroyed, and on quit, both globals are 0, the cell table is cleared and the map lets go of
/// the fill, so the title renders as before (its own room tone holds the fill there). While the map runs, the fill is off
/// everywhere, also where room tone does not reach (the stream rooms, the stairwell, the station: their cells are not built).
/// A prebuilt slot (Prebuilding) counts as not begun, except while the warm pass lights it (WarmLamps): with WallRowsCamera set
/// (the pass's hidden twin) its rows and room tone reach that camera's renders only (the twin's bracket, below), and the title
/// keeps its bindings (the textures and params bound as they were), its switches at 0 and its fill. The textures are one pair
/// for every map, so their contents are the slot's while the twin runs: a reader that ignores the switches would see them (the
/// air's room tone outside the stream box; Lighting guards it in the air). Without WallRowsCamera they run globally: the tools'
/// camera tour under the curtain and the game's cover re-warm (FrontRoomsWarmPass.BeginTour).
///
/// Events, not polling: TouchPassageRevision (chunk built, dropped or rebuilt, a reseed, every door crossing
/// DoorPassableDegrees or breaking) marks the chunks and doors for the next step; the lamp tick reports every lamp whose Light
/// it switches. Hooks only record; the work runs in LateUpdate, after the map's Update and before rendering.
///
/// Jobs. One IJobParallelFor a frame, one dirty row per index, scheduled at the end of LateUpdate and completed at the start of
/// the next (it runs on the workers while the frame renders); its rows are copied into the row texture and only dirty rows are
/// uploaded. The plan the job reads is a blittable snapshot (per cell: key, built, east and north edge with kind, opening span,
/// head, sill, half depth, door open) written only while no job runs. Where there are no job workers (WebGL) or
/// WallRowsUseJobs is false, the same Execute runs on the main thread, nearest lamp first under WallRowBudgetMs a frame.
/// ASCII only.
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    // ================================================================================================ switches

    /// <summary>Tools (A/B captures): -1 the game's choice (WallRowsPlatformDefault), 0 off, 1 on. Wins over WallRowsForQuality.</summary>
    public static int WallRowsForTools = -1;
    /// <summary>Tools (A/B captures): -1 the game's choice (WallRowsPlatformDefault), 0 off, 1 on. Wins over RoomToneForQuality.</summary>
    public static int RoomToneForTools = -1;
    /// <summary>A quality preset's say: -1 (the presets leave it) the game's choice (WallRowsPlatformDefault), 0 off, 1 on. Tools win.</summary>
    public static int WallRowsForQuality = -1;
    /// <summary>A quality preset's say: -1 (the presets leave it) the game's choice (WallRowsPlatformDefault), 0 off, 1 on. Tools win.</summary>
    public static int RoomToneForQuality = -1;

    /// <summary>The game's choice for both wall rows and room tone where neither tools nor a quality preset say: on for desktop,
    /// iPhone and iPad; off in WebGL players, where FrontRooms/Surface compiles both out (WebGL keeps today's look and its fill,
    /// and spends no CPU on rows).</summary>
    public static bool WallRowsPlatformDefault
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return false;
#else
            return true;
#endif
        }
    }

    /// <summary>Wall rows wanted: tools, then quality, else WallRowsPlatformDefault.</summary>
    public static bool WallRowsWanted => WallRowsForTools >= 0 ? WallRowsForTools > 0 : WallRowsForQuality >= 0 ? WallRowsForQuality > 0 : WallRowsPlatformDefault;
    /// <summary>Room tone wanted: tools, then quality, else WallRowsPlatformDefault.</summary>
    public static bool RoomToneWanted => RoomToneForTools >= 0 ? RoomToneForTools > 0 : RoomToneForQuality >= 0 ? RoomToneForQuality > 0 : WallRowsPlatformDefault;

    /// <summary>_FR_RoomToneFloor: the ambient factor in a cell no live lamp lights (the prototype's 0.3).</summary>
    public static float RoomToneFloor = .3f;
    /// <summary>_FR_RoomToneTint0, the ambient's RGB multiplier on Level 0 cells (the prototype's 1.05, 0.95, 0.72).</summary>
    public static Vector4 RoomToneTint0 = new Vector4(1.05f, .95f, .72f, 0f);
    /// <summary>_FR_RoomToneTint1, the ambient's RGB multiplier on Office cells (the prototype's 0.92, 0.97, 1.0).</summary>
    public static Vector4 RoomToneTint1 = new Vector4(.92f, .97f, 1f, 0f);
    /// <summary>The main-thread path (no job workers: WebGL; or WallRowsUseJobs false): rows a frame, nearest lamp first, until this much time is spent (always one).</summary>
    public static float WallRowBudgetMs = 1.5f;
    /// <summary>Tools: false computes every row on the main thread (the WebGL path) instead of in the Burst job.</summary>
    public static bool WallRowsUseJobs = true;
    /// <summary>Upload dirty rows through a small staging texture and Graphics.CopyTexture where the device can (else the whole row texture).</summary>
    public static bool WallRowsPartialUpload = true;
    /// <summary>One line of wall-row stats in the log every second (WallRowsDescribe).</summary>
    public static bool WallRowsVerbose;

    /// <summary>Angle bins a row (the row texture's width), lamp slots (its height), the cell table's side.</summary>
    public const int WallRowBins = 512, WallRowSlots = 256, WallRowTableSide = 128;

    /// <summary>The row texture (512 x 256 RGBAHalf, texel (bin, slot) = wallDist, openDist, openHead, openSill) and the cell table
    /// (128 x 128 RGBAHalf, texel (world cell mod 128) = lamp row + 1, fill, theme, built: 0 / 1, 2 shed), for tools' read-backs. Null before the first step.</summary>
    public static Texture WallRowsTexture => wrRowsTex;
    public static Texture LampCellsTexture => wrCellsTex;

    // ================================================================================================ constants

    const int WrK = WallRowBins, WrMaxRows = WallRowSlots, WrT = WallRowTableSide;
    const int WrRays = WrK * 3;                                // bin k owns rays 3k .. 3k+3 (4 sub-rays, boundaries shared)
    const int WrMaxW = 15;                                     // the largest window, in cells
    const int WrEdgeCap = (WrMaxW + 1) * WrMaxW;               // edges of one direction in the largest window
    const int WrPostCap = (WrMaxW + 1) * (WrMaxW + 1);         // lattice points of the largest window
    const int WrJobRows = 32;                                  // rows a job (a teleport's ~90 rows take 3 frames)
    const int WrStagingRows = WrJobRows;                      // one job's rows go up through the staging rows in one frame
    const float WrCellSize = MapGrid.CellSize;
    const float WrH = ModuleUnits.WallHalf;                    // half the thickness of every wall slab (0.08)
    const float WrBias = .05f;                                 // added to wallDist
    const float WrNoOpening = 10000f, WrNoHead = 10000f, WrNoSill = -10000f;
    const float WrFillNorm = 1.6f, WrFillEpsilon = 1f / 128f, WrFillProbeHeight = 1f;
    const float WrOpenSoftHalf = .015f;                        // an opening's soft edge, +-0.015 m round its sill and head (the shader's 0.03)
    const float WrInf = float.PositiveInfinity, WrNegInf = float.NegativeInfinity;
    // Edge kinds in the snapshot.
    const byte WrEdgeUnknown = 0, WrEdgeOpen = 1, WrEdgeOpening = 2, WrEdgeWall = 3, WrEdgeDoor = 4;
    // What a lamp's window sees on an edge.
    const byte WrBOpen = 0, WrBOpening = 1, WrBSolid = 2;

    static readonly int WrRowsId = Shader.PropertyToID("_FR_WallRows");
    static readonly int WrCellsId = Shader.PropertyToID("_FR_LampCells");
    static readonly int WrParamsId = Shader.PropertyToID("_FR_WallRowParams");
    static readonly int WrRowsOnId = Shader.PropertyToID("_FR_WallRowsOn");
    static readonly int WrToneOnId = Shader.PropertyToID("_FR_RoomToneOn");
    static readonly int WrToneFloorId = Shader.PropertyToID("_FR_RoomToneFloor");
    static readonly int WrTint0Id = Shader.PropertyToID("_FR_RoomToneTint0");
    static readonly int WrTint1Id = Shader.PropertyToID("_FR_RoomToneTint1");
    static readonly ProfilerMarker WrStepMarker = new ProfilerMarker("FrontRooms.WallRows.Step");

    // ================================================================================================ shared state

    // The two textures and the staging rows are shared by every map (one map runs at a time: wrOwner).
    static Texture2D wrRowsTex, wrCellsTex, wrStagingTex;
    static int wrTexGen;
    static FrontRoomsMapWorld wrOwner;
    // The switch values last written (-1: unknown, write the next one).
    static float wrRowsOnSet = -1f, wrToneOnSet = -1f;
    // The map's hold on the scene's fill (FrontRoomsFillHold, Assets/Scripts/Lighting: one hold shared with the title stream's
    // room tone, which finds the light, records it and gives it back): this token holds it while room tone is on. Static, as
    // the switches are (one map writes them at a time).
    static readonly WrFillToken WrFillOwner = new WrFillToken();

    sealed class WrFillToken
    {
        public override string ToString() => "the map's room tone";
    }

    WallRowsCore wallRows;

    // ================================================================================================ the warm pass's camera

    /// <summary>
    /// The hidden twin of 游戏视觉's warm pass (FrontRoomsWarmPass.Twin; title_warm_twin, 2026-12-05 13:29), or null. While a
    /// prebuilt slot lights its lamps for the pass (<see cref="Prebuilding"/> and <see cref="WarmLamps"/>) with this set, the
    /// slot's wall rows and room tone are made as in a begun map but reach this camera's renders only: the slot's tables, their
    /// params and both switches are bound when a render's cameras hold this camera (RenderPipelineManager.beginContextRendering
    /// of the twin's Camera.Render, which URP raises before every camera's beginCameraRendering, FrontRoomsAir's among them, so
    /// the air sees the rows on), and what was bound before goes back at that render's endContextRendering (and at the next
    /// WallRowsStep, if an end never came). Every other render, the title camera's above all, finds both switches 0 and the same
    /// bindings as before, and the map takes no hold on the scene's fill, though the slot stands one toroidal period (384 m) from
    /// the title, so its cells alias onto the title's. The bracket keeps bindings, not contents: the shared tables hold the slot's
    /// rows and cells meanwhile, which only a reader that ignores the switches could see (the air's room tone; Lighting's guard).
    /// Without it, WarmLamps keeps its global meaning: the tools' camera tour under the curtain and the game's cover re-warm
    /// (FrontRoomsWarmPass.BeginTour). Set it before WarmLamps and clear it after WarmLamps goes off (the twin's finally does
    /// both); a camera destroyed while set lights nothing. The twin's steps run on visible title frames: its chunks are read
    /// WallRowsTwinScanMs a step and its rows come a job a frame (no full step there). [Preserve]: the twin found it by name before it was in main.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public static Camera WallRowsCamera { get; set; }

    // The bracket's state (static, as the switches are: one map writes them at a time): the camera it serves and the switch
    // values its renders get, whether the context hooks are on, and what a render's begin put aside for its end.
    static Camera wrCamera;
    static bool wrCameraRows, wrCameraTone, wrCameraHooked, wrCameraInside;
    // The twin's steps until its first scan is read, and the longest of them (one log line a twin run).
    static int wrTwinSteps;
    static double wrTwinMaxMs;
    static bool wrTwinScanLogged;
    static Texture wrSavedRows, wrSavedCells;
    static Vector4 wrSavedParams, wrSavedTint0, wrSavedTint1;
    static float wrSavedFloor, wrSavedRowsOn, wrSavedToneOn;

    // The camera's renders get these switch values from the next one on (the step that called this made both textures).
    static void WrCameraServe(Camera camera, bool rows, bool tone)
    {
        wrCamera = camera;
        wrCameraRows = rows;
        wrCameraTone = tone;
        if (wrCameraHooked) return;
        RenderPipelineManager.beginContextRendering += WrBeginContext;
        RenderPipelineManager.endContextRendering += WrEndContext;
        wrCameraHooked = true;
    }

    // No camera served any more: the hooks off (a render still inside gets its values back first).
    static void WrCameraEnd()
    {
        WrCameraRestore();
        wrCamera = null;
        wrCameraRows = wrCameraTone = false;
        if (!wrCameraHooked) return;
        RenderPipelineManager.beginContextRendering -= WrBeginContext;
        RenderPipelineManager.endContextRendering -= WrEndContext;
        wrCameraHooked = false;
    }

    // A render whose cameras hold the served camera (the twin is disabled and never in the camera loop: only its own
    // Camera.Render holds it): the slot's tables and switches for this render, what was bound before put aside.
    static void WrBeginContext(ScriptableRenderContext context, List<Camera> cameras)
    {
        if (wrCameraInside || wrCamera == null || cameras == null || !cameras.Contains(wrCamera)) return;
        if ((!wrCameraRows && !wrCameraTone) || wrRowsTex == null || wrCellsTex == null) return;
        wrSavedRows = Shader.GetGlobalTexture(WrRowsId);
        wrSavedCells = Shader.GetGlobalTexture(WrCellsId);
        wrSavedParams = Shader.GetGlobalVector(WrParamsId);
        wrSavedFloor = Shader.GetGlobalFloat(WrToneFloorId);
        wrSavedTint0 = Shader.GetGlobalVector(WrTint0Id);
        wrSavedTint1 = Shader.GetGlobalVector(WrTint1Id);
        wrSavedRowsOn = Shader.GetGlobalFloat(WrRowsOnId);
        wrSavedToneOn = Shader.GetGlobalFloat(WrToneOnId);
        wrCameraInside = true;
        WrBindTables();
        Shader.SetGlobalFloat(WrRowsOnId, wrCameraRows ? 1f : 0f);
        Shader.SetGlobalFloat(WrToneOnId, wrCameraTone ? 1f : 0f);
    }

    static void WrEndContext(ScriptableRenderContext context, List<Camera> cameras) => WrCameraRestore();

    // What the render's begin put aside, back as it was (unset included): the title's switches 0 and its tables. The switch cache
    // (wrRowsOnSet, wrToneOnSet) stays right: the values put back are the ones it holds.
    static void WrCameraRestore()
    {
        if (!wrCameraInside) return;
        wrCameraInside = false;
        Shader.SetGlobalTexture(WrRowsId, wrSavedRows);
        Shader.SetGlobalTexture(WrCellsId, wrSavedCells);
        Shader.SetGlobalVector(WrParamsId, wrSavedParams);
        Shader.SetGlobalFloat(WrToneFloorId, wrSavedFloor);
        Shader.SetGlobalVector(WrTint0Id, wrSavedTint0);
        Shader.SetGlobalVector(WrTint1Id, wrSavedTint1);
        Shader.SetGlobalFloat(WrRowsOnId, wrSavedRowsOn);
        Shader.SetGlobalFloat(WrToneOnId, wrSavedToneOn);
        wrSavedRows = wrSavedCells = null;
    }

    // The tables and their params as globals: every step of a map that runs globally (SetGlobals), and inside the twin's renders.
    static void WrBindTables()
    {
        Shader.SetGlobalTexture(WrRowsId, wrRowsTex);
        Shader.SetGlobalTexture(WrCellsId, wrCellsTex);
        Shader.SetGlobalVector(WrParamsId, new Vector4(WrCellSize, WrT, WrK, WrMaxRows));
        Shader.SetGlobalFloat(WrToneFloorId, RoomToneFloor);
        Shader.SetGlobalVector(WrTint0Id, RoomToneTint0);
        Shader.SetGlobalVector(WrTint1Id, RoomToneTint1);
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void WallRowsResetStatics()
    {
        // FrontRoomsFillHold resets its own statics (nobody holding) at the same point.
        wrOwner = null;
        wrRowsOnSet = wrToneOnSet = -1f;
        wrRowsTex = wrCellsTex = wrStagingTex = null;
        // The twin's bracket: no camera and no hooks (static events outlive a Play session without a domain reload).
        RenderPipelineManager.beginContextRendering -= WrBeginContext;
        RenderPipelineManager.endContextRendering -= WrEndContext;
        wrCameraHooked = wrCameraInside = wrCameraRows = wrCameraTone = false;
        wrCamera = null;
        wrTwinSteps = 0;
        wrTwinMaxMs = 0d;
        wrTwinScanLogged = false;
        wrSavedRows = wrSavedCells = null;
        WallRowsCamera = null;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void WallRowsBoot()
    {
        // A 1 left over from an earlier Play session (the globals outlive it in the editor) never reaches the title.
        WallRowsWriteSwitches(false, false);
        Application.quitting -= WallRowsQuitting;
        Application.quitting += WallRowsQuitting;
    }

    static void WallRowsQuitting()
    {
        WrCameraEnd();
        wrRowsOnSet = wrToneOnSet = -1f;
        WallRowsWriteSwitches(false, false);
        WrDestroy(ref wrRowsTex);
        WrDestroy(ref wrCellsTex);
        WrDestroy(ref wrStagingTex);
    }

    static void WrDestroy(ref Texture2D t)
    {
        if (t != null) Destroy(t);
        t = null;
    }

    // Every switch write of the map goes through here (a step, not begun, both off, the tools' rebuild, release, quit, boot), with
    // the values the shader may use now; the scene's fill follows the room tone value written.
    static void WallRowsWriteSwitches(bool rows, bool tone)
    {
        var r = rows ? 1f : 0f;
        var t = tone ? 1f : 0f;
        if (r != wrRowsOnSet) { wrRowsOnSet = r; Shader.SetGlobalFloat(WrRowsOnId, r); }
        if (t != wrToneOnSet) { wrToneOnSet = t; Shader.SetGlobalFloat(WrToneOnId, t); }
        WallRowsFill(tone);
    }

    // Room tone replaces the scene's shadowless directional fill. Tone 1: the map holds it off through FrontRoomsFillHold, every
    // step (the first holder takes it, found by name, else the first directional light, none tolerated, and records its enabled
    // state; each holder's step disables it again if anything enabled it). Tone 0 (not begun, both off, a step that bound
    // nothing, the map disabled or destroyed, the tools' 0, quit): the map lets go, and the fill gets back exactly the enabled
    // state it was taken with once nobody holds it (the title stream's room tone may still hold it: it stays off until that
    // ends too). A 0 from a map that does not hold it changes nothing. Held in Play mode only, so an edit-mode tool never changes
    // a scene Light that could be saved.
    static void WallRowsFill(bool tone)
    {
        if (tone)
        {
            if (!Application.isPlaying) return;
            FrontRoomsFillHold.Hold(WrFillOwner);
        }
        else FrontRoomsFillHold.Release(WrFillOwner);
    }

    static string WrFillText() => FrontRoomsFillHold.Describe();

    static bool WrHasDevice => SystemInfo.graphicsDeviceType != GraphicsDeviceType.Null;

    static void WrEnsureTextures()
    {
        var made = false;
        if (wrRowsTex == null) { wrRowsTex = WrNewTexture("FrontRooms wall rows", WrK, WrMaxRows, TextureWrapMode.Clamp); made = true; }
        if (wrCellsTex == null) { wrCellsTex = WrNewTexture("FrontRooms lamp cells", WrT, WrT, TextureWrapMode.Repeat); made = true; }
        if (wrStagingTex == null) wrStagingTex = WrNewTexture("FrontRooms wall rows staging", WrK, WrStagingRows, TextureWrapMode.Clamp);
        if (made) wrTexGen++;
    }

    static Texture2D WrNewTexture(string name, int w, int h, TextureWrapMode wrap)
    {
        var t = new Texture2D(w, h, TextureFormat.RGBAHalf, false, true);
        t.name = name;
        t.filterMode = FilterMode.Point;
        t.wrapMode = wrap;
        t.anisoLevel = 0;
        t.hideFlags = HideFlags.DontUnloadUnusedAsset;
        var data = t.GetPixelData<ushort>(0);
        for (var i = 0; i < data.Length; i++) data[i] = 0;
        if (WrHasDevice) t.Apply(false, false);
        return t;
    }

    /// <summary>
    /// The wall rows' one-off costs, paid early: FrontRooms3DGame calls it under the startup curtain (技术美术's final probe, 12-05
    /// 16:1x: the warm twin's first wall-rows step took 11-13 ms on a visible title frame). The shared row and cell textures are made
    /// and uploaded, and on the Mono player the wall rows' methods are compiled (RuntimeHelpers.PrepareMethod; nothing under
    /// IL2CPP). Nothing is bound and no switch is written. Not on WebGL players (no rows there).
    /// </summary>
    public static void WallRowsPrewarm()
    {
#if !(UNITY_WEBGL && !UNITY_EDITOR)
        try { WrEnsureTextures(); }
        catch (Exception e) { Debug.LogException(e); }
        try
        {
            const System.Reflection.BindingFlags all = System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.Static
                | System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.DeclaredOnly;
            foreach (var m in typeof(WallRowsCore).GetMethods(all)) WrPrepare(m);
            foreach (var m in typeof(FrontRoomsMapWorld).GetMethods(all))
                if (m.Name.StartsWith("WallRows", StringComparison.Ordinal) || m.Name.StartsWith("Wr", StringComparison.Ordinal)) WrPrepare(m);
        }
        catch (Exception e) { Debug.LogException(e); }
#endif
    }

    static void WrPrepare(System.Reflection.MethodInfo m)
    {
        if (m == null || m.IsAbstract || m.ContainsGenericParameters) return;
        try { System.Runtime.CompilerServices.RuntimeHelpers.PrepareMethod(m.MethodHandle); }
        catch (Exception) { }
    }

    // No dead map's cells stay bound: the table goes back to all zero (no lamp, not built).
    static void WallRowsClearCells()
    {
        if (wrCellsTex == null) return;
        var data = wrCellsTex.GetPixelData<ushort>(0);
        for (var i = 0; i < data.Length; i++) data[i] = 0;
        if (WrHasDevice) wrCellsTex.Apply(false, false);
    }

    // ================================================================================================ lifecycle and hooks

    // The map has no other LateUpdate: the wall rows run after every Update (the lamp tick, the doors, the streaming) and
    // before rendering.
    void LateUpdate() => WallRowsStep();

    void WallRowsStep()
    {
        // One map at a time holds the textures (the game's; a second live map waits until the first is gone).
        if (wrOwner != null && wrOwner != this && wrOwner.isActiveAndEnabled) return;
        wrOwner = this;
        // A twin render whose endContextRendering never came (a later subscriber that threw: Unity invokes the handlers with no
        // try/catch) would leave the slot's tables and switches bound for the title: put back here, after the frame's renders and
        // before the next (Lighting's review 12-05, A1). A no-op whenever the bracket closed.
        WrCameraRestore();
        var rows = WallRowsWanted;
        var tone = RoomToneWanted;
        // The warm pass's twin (WallRowsCamera), only for a slot it lights: the slot's rows and room tone reach its renders only.
        var twin = Prebuilding && WarmLamps ? WallRowsCamera : null;
        var perCamera = !ReferenceEquals(twin, null);
        if (!begun || Cache == null || (Prebuilding && !WarmLamps) || (perCamera && twin == null))
        {
            // Not begun (the title, a floor between NextFloor and Begin): nothing of this map is lit yet. A prebuilt slot
            // (Prebuilding: begun round a stand-in during the title) is treated the same, so the title keeps its look and the map
            // takes no fill hold. Only while the warm pass lights the slot (WarmLamps, 384 m from the title) does it run as a begun
            // map, so the pass draws the rows, room tone and the air (FrontRoomsAir draws only while _FR_WallRowsOn or
            // _FR_StreamGateOn is 1): for the hidden twin's renders only while WallRowsCamera is set (the twin's bracket), else
            // globally (the tools' camera tour and the game's cover re-warm, FrontRoomsWarmPass.BeginTour: the game camera inside
            // the slot under a cover). A twin destroyed while set (its scene unloaded) lights nothing. The step after WarmLamps goes
            // off writes 0 again.
            WrCameraEnd();
            WallRowsWriteSwitches(false, false);
            if (wallRows != null) wallRows.Suspend(false);
            return;
        }
        if (!rows && !tone)
        {
            // Both off (tools, a quality preset, a WebGL player): no work; the next step that wants either rebuilds everything at once.
            WrCameraEnd();
            WallRowsWriteSwitches(false, false);
            if (wallRows != null) wallRows.Suspend(true);
            return;
        }
        if (wallRows == null) wallRows = new WallRowsCore(this);
        // A switch reads 1 only after a step that made and bound both textures: a step that failed before that (the first one
        // above all) writes 0 and lets go of the fill, so the maze renders today's look, never dark over unbound textures.
        var firstTwinStep = perCamera && !wrCameraHooked;
        var stepFrom = perCamera ? System.Diagnostics.Stopwatch.GetTimestamp() : 0L;
        var bound = wallRows.Step(false, !perCamera);
        if (perCamera)
        {
            // The twin: the step made both textures and bound nothing. The title keeps its bindings, its switches at 0 and its fill
            // (the map lets go of it); the twin's next renders get the slot's tables and these switch values (WrBeginContext).
            // Its steps are on visible title frames: the chunks are read a budget a step (WallRowsTwinScanMs), the rows follow a job a
            // frame; one line once the slot's chunks are all read.
            var ms = (System.Diagnostics.Stopwatch.GetTimestamp() - stepFrom) * 1000.0 / System.Diagnostics.Stopwatch.Frequency;
            if (firstTwinStep)
            {
                wrTwinSteps = 0;
                wrTwinMaxMs = 0d;
                wrTwinScanLogged = false;
            }
            if (!wrTwinScanLogged)
            {
                wrTwinSteps++;
                if (ms > wrTwinMaxMs) wrTwinMaxMs = ms;
                if (wallRows.ScanDone)
                {
                    wrTwinScanLogged = true;
                    Debug.Log("[FrontRoomsMap] wall rows: the warm twin read the slot's chunks in " + wrTwinSteps + " steps on visible title frames, the longest "
                        + wrTwinMaxMs.ToString("0.0", CultureInfo.InvariantCulture) + " ms (" + WallRowsTwinScanMs.ToString("0.#", CultureInfo.InvariantCulture)
                        + " ms of chunks a step; the rows follow a job a frame)");
                }
            }
            WallRowsWriteSwitches(false, false);
            WrCameraServe(twin, rows && bound, tone && bound);
            return;
        }
        WrCameraEnd();
        WallRowsWriteSwitches(rows && bound, tone && bound);
    }

    /// <summary>
    /// The warm pass's camera tour under a cover (FrontRoomsWarmPass.EndTour, 游戏视觉 12-05 15:3x): it ends inside the game camera's
    /// beginCameraRendering when 设置菜单's cover lifts, while WallRowsStep runs only in LateUpdate, so the uncovered frame would draw
    /// the title with the slot's switches at 1. Call it right after WarmLamps goes off: both switches 0 and the map's hold on the
    /// fill let go at once, so that frame draws the title as before. Only a prebuilt slot (Prebuilding) that holds the textures is
    /// touched; a begun map's rows stay as they are. The next WallRowsStep finds it already off.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public void WallRowsOffNow()
    {
        if (!Prebuilding || (wrOwner != null && wrOwner != this)) return;
        WrCameraEnd();
        WallRowsWriteSwitches(false, false);
    }

    // Hook (TouchPassageRevision): a chunk was built, dropped or rebuilt, the map was reseeded, or a door crossed
    // DoorPassableDegrees or broke. The next step rescans the built chunks and the doors' light state.
    void WallRowsPassageTouched()
    {
        if (wallRows != null) wallRows.passageDirty = true;
    }

    // Hook (the lamp tick, where f.lightOn changes): the lamp takes or frees its row slot at the next step.
    void WallRowsLampSwitched(Fixture f)
    {
        if (wallRows != null && f != null) wallRows.LampSwitched(f);
    }

    /// <summary>
    /// A97 item 7 (the game visual line's ask A1a, 2026-12-11): the cell's shed state (<see cref="IsShed"/>) changed; its room-tone record is
    /// written again at the wall rows' next step, so the cell table's alpha reads 2 for a built shed cell (1 built, 0 not built) and
    /// Lighting's room tone can darken a shed ceiling. FrontRoomsTerritoryLamps calls it as each Shed override is set or removed.
    /// Nothing without the wall rows; a cell not in the table is read with its chunk, as every cell is.
    /// </summary>
    public void TouchRoomToneCell(GridCoord cell)
    {
        if (wallRows != null) wallRows.TouchCell(cell);
    }

    // Hook (OnDisable, OnDestroy): the job finished and its memory freed; if this map held the textures, both switches off,
    // the cell table cleared and the map's hold on the scene's fill let go, so whatever renders next (the title, another map)
    // sees no row, no room tone and the fill as it was (or as the title stream's room tone holds it).
    void WallRowsRelease()
    {
        if (wallRows != null)
        {
            wallRows.Dispose();
            wallRows = null;
        }
        if (wrOwner == this || wrOwner == null)
        {
            wrOwner = null;
            WrCameraEnd();
            WallRowsWriteSwitches(false, false);
            WallRowsClearCells();
        }
    }

    /// <summary>
    /// Tools (A/B captures): everything now, in this call: the built chunks rescanned (a chunk new or rebuilt since is read, cells
    /// and edges), every door, every lamp's Light, every lit lamp's row from its Light's position now (the job completed at once,
    /// or the main-thread path), fill, full upload, globals. The switches as WallRowsForTools / RoomToneForTools say (the data
    /// is made even with both off; a switch reads 1 only if this step bound both textures), and the scene's fill with the room
    /// tone switch (held off at 1, the map's hold let go at 0: FrontRoomsFillHold). Set the tools' values and call this; never
    /// write the switch globals directly (the map caches what it wrote). Returns the milliseconds it took on this thread, or -1
    /// when this map is not begun or another live map holds the textures.
    /// </summary>
    public float WallRowsRebuildForTools()
    {
        // A prebuilt slot is refused: this binds globally, and the slot's cells alias onto the title's (Lighting's review 12-05, F4).
        if (!begun || Cache == null || Prebuilding) return -1f;
        if (wrOwner != null && wrOwner != this && wrOwner.isActiveAndEnabled) return -1f;
        wrOwner = this;
        if (wallRows == null) wallRows = new WallRowsCore(this);
        var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
        var bound = wallRows.Step(true);
        WallRowsWriteSwitches(WallRowsWanted && bound, RoomToneWanted && bound);
        return (float)((System.Diagnostics.Stopwatch.GetTimestamp() - t0) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
    }

    /// <summary>Rows that belong to lit lamps and hold data now (0 before the first step).</summary>
    public int WallRowCount => wallRows != null ? wallRows.RowCount : 0;

    /// <summary>One line of wall-row stats (tools, logs; WallRowsVerbose prints it every second).</summary>
    public string WallRowsDescribe() => wallRows != null ? wallRows.Describe() : "wall rows: not running";

    // ================================================================================================ records

    sealed class WrChunk
    {
        public GridCoord coord;
        public BuiltChunk obj;
        public int seen;
        public bool alive;
        public float minX, minZ, maxX, maxZ;      // world XZ footprint
        public readonly List<WrLamp> lamps = new List<WrLamp>();
        public readonly List<WrDoor> doors = new List<WrDoor>();
    }

    sealed class WrLamp
    {
        public Fixture fixture;
        public Light light;
        public float baseIntensity;
        public WrChunk chunk;
        public Vector3 world;                      // the Light's world position
        public float lx, ly, lz;                   // map-local
        public int ci, cj;                         // the map cell under the Light
        public int cellSlot;
        public bool offCentre;
        public int row = -1;                       // the slot held (lit, or kept while dark), -1 none
        public bool on, rowValid, hasRow, queued, inFlight, pending, waiting;
        public int lastChange, blockedUntil, version;
        public float distance;                     // squared XZ metres to the player (queue order)
        public float cap;                          // the row's cap (range + 1)
        public float share;
        public readonly float[] vis = new float[25];   // the row's verdict on the 5 x 5 cell centres at 1.0 m
    }

    sealed class WrDoor
    {
        public Door door;
        public bool open;
    }

    sealed class WrByDistance : IComparer<WrLamp>
    {
        public int Compare(WrLamp a, WrLamp b) => a.distance.CompareTo(b.distance);
    }

    static readonly WrByDistance wrDistanceOrder = new WrByDistance();

    // Chunks nearest a centre chunk first (Chebyshev), for the twin's budgeted scan.
    sealed class WrByChunkDistance : IComparer<GridCoord>
    {
        public GridCoord center;
        public int Compare(GridCoord a, GridCoord b) => D(a).CompareTo(D(b));
        int D(GridCoord c) => Mathf.Max(Mathf.Abs(c.x - center.x), Mathf.Abs(c.y - center.y));
    }

    /// <summary>The warm twin's steps run on visible title frames: they read new chunks for this long a step at most (at least one
    /// chunk), nearest the streaming centre first; the rest at the next step (技术美术's combined probe, 12-05: the twin's first step
    /// read the whole slot in 13.6-15.3 ms). A map that binds globally reads every new chunk in its step, as before.</summary>
    public static float WallRowsTwinScanMs = 1f;

    static readonly float[] WrFall = WrBuildFall();

    static float[] WrBuildFall()
    {
        var f = new float[25];
        for (var dy = -2; dy <= 2; dy++)
        for (var dx = -2; dx <= 2; dx++)
        {
            var ring = Mathf.Max(Mathf.Abs(dx), Mathf.Abs(dy));
            f[(dy + 2) * 5 + dx + 2] = ring == 0 ? 1f : ring == 1 ? .5f : .25f;
        }
        return f;
    }

    // ================================================================================================ the job's data (blittable)

    /// <summary>One cell of the plan snapshot the job reads: its map cell (the key), built, and its east (e) and north (n) edge:
    /// kind, opening span from the edge's west / south end, head, sill, half depth (map-local metres), door open (1: passes light).</summary>
    internal struct WrCellRec
    {
        public int keyX, keyY;
        public float eLo, eHi, eHead, eSill, eHalf;
        public float nLo, nHi, nHead, nSill, nHalf;
        public byte built, eK, nK, eOpen, nOpen;
    }

    /// <summary>One row's window: its size (cells), south-west map cell, the lamp in window metres, its map-local height, the cap.</summary>
    internal struct WrRowIn
    {
        public int w, oi, oj;
        public float x0, z0, ly, cap;
    }

    internal struct WrWin
    {
        public int w, oi, oj, kb, fb, pb;
        public float x0, z0, ly, cap;
    }

    // One ray: its direction, the nearest hit (distance, the plane hit: axis 0 x = plane along z, axis 1 z = plane along x,
    // window metres; the hit's position along that plane) and the first opening passed (distance, head, sill).
    internal struct WrRay
    {
        public float dx, dz;
        public float hit, plane, u;
        public int axis;
        public float open, head, sill;
    }

    [StructLayout(LayoutKind.Explicit)]
    internal struct WrBits
    {
        [FieldOffset(0)] public float f;
        [FieldOffset(0)] public uint u;
    }

    /// <summary>
    /// The rows (the prototype's CastRay / CrossLine / FirstSolid / Opening / Connected / CombineBins, line for line). Index i
    /// computes rows[i] into outBins (wall, open, head, sill; map-local, for the fill) and outHalves (the texture's half bits,
    /// heads and sills in world y). Burst on the workers; on the main thread (WebGL, tools) the same Execute runs managed.
    /// </summary>
    [BurstCompile(FloatPrecision.Standard, FloatMode.Strict)]
    internal struct WallRowJob : IJobParallelFor
    {
        [ReadOnly] public NativeArray<WrCellRec> cells;
        [ReadOnly] public NativeArray<float> rayCos;
        [ReadOnly] public NativeArray<float> raySin;
        [ReadOnly] public NativeArray<WrRowIn> rows;
        [NativeDisableParallelForRestriction] public NativeArray<byte> bakeK;
        [NativeDisableParallelForRestriction] public NativeArray<float> bakeF;
        [NativeDisableParallelForRestriction] public NativeArray<byte> bakeP;
        [NativeDisableParallelForRestriction] public NativeArray<float> outBins;
        [NativeDisableParallelForRestriction] public NativeArray<ushort> outHalves;
        public int rcx, rcy;
        public float rootY;

        public void Execute(int index)
        {
            var r = rows[index];
            var win = new WrWin
            {
                w = r.w, oi = r.oi, oj = r.oj, x0 = r.x0, z0 = r.z0, ly = r.ly, cap = r.cap,
                kb = index * 2 * WrEdgeCap, fb = index * 10 * WrEdgeCap, pb = index * WrPostCap
            };
            Bake(ref win);
            var ob = index * WrK * 4;
            // Rays in order, bin by bin: bin k takes rays 3k .. 3k+3; ray 3k+3 is the next bin's first, ray 1536 is ray 0.
            var first = Cast(ref win, 0);
            var a = first;
            for (var k = 0; k < WrK; k++)
            {
                var j0 = 3 * k;
                var b = Cast(ref win, j0 + 1);
                var c = Cast(ref win, j0 + 2);
                var d = k == WrK - 1 ? first : Cast(ref win, j0 + 3);
                Combine(ref win, ref a, ref b, ref c, ref d, ob + k * 4);
                a = d;
            }
        }

        static int FloorToInt(float f) => (int)Math.Floor(f);
        static int CeilToInt(float f) => (int)Math.Ceiling(f);
        static int RoundToInt(float f) => (int)Math.Round(f);

        int Slot(int i, int j) => ((i + rcx) & (WrT - 1)) + ((j + rcy) & (WrT - 1)) * WrT;

        byte Kind(ref WrWin win, bool vertical, int idx) => bakeK[win.kb + (vertical ? 0 : WrEdgeCap) + idx];
        // field: 0 lo, 1 hi, 2 head, 3 sill, 4 half.
        float Field(ref WrWin win, bool vertical, int field, int idx) => bakeF[win.fb + ((vertical ? 0 : 5) + field) * WrEdgeCap + idx];
        bool Post(ref WrWin win, int idx) => bakeP[win.pb + idx] != 0;

        // What the window sees on map cell (i, j)'s east (north false) or north edge: open, an opening, or solid (either cell
        // not built or not in the snapshot, a wall, a shut door, an edge not known).
        byte Lookup(bool north, int i, int j, out float lo, out float hi, out float head, out float sill, out float half)
        {
            lo = 0f; hi = 0f; head = 0f; sill = 0f; half = WrH;
            var ca = cells[Slot(i, j)];
            if (ca.keyX != i || ca.keyY != j || ca.built == 0) return WrBSolid;
            int bi = north ? i : i + 1, bj = north ? j + 1 : j;
            var cb = cells[Slot(bi, bj)];
            if (cb.keyX != bi || cb.keyY != bj || cb.built == 0) return WrBSolid;
            var k = north ? ca.nK : ca.eK;
            if (k == WrEdgeOpen) return WrBOpen;
            if (k == WrEdgeDoor)
            {
                if ((north ? ca.nOpen : ca.eOpen) == 0) return WrBSolid;
            }
            else if (k != WrEdgeOpening) return WrBSolid;
            if (north) { lo = ca.nLo; hi = ca.nHi; head = ca.nHead; sill = ca.nSill; half = ca.nHalf; }
            else { lo = ca.eLo; hi = ca.eHi; head = ca.eHead; sill = ca.eSill; half = ca.eHalf; }
            return WrBOpening;
        }

        // The window's edges and corner posts from the snapshot (outside it: solid).
        void Bake(ref WrWin win)
        {
            var w = win.w;
            float lo, hi, hd, sl, hf;
            for (var lx = 0; lx <= w; lx++)
            for (var r = 0; r < w; r++)
            {
                var idx = lx * w + r;
                bakeK[win.kb + idx] = Lookup(false, win.oi + lx - 1, win.oj + r, out lo, out hi, out hd, out sl, out hf);
                var f = win.fb + idx;
                bakeF[f] = lo;
                bakeF[f + WrEdgeCap] = hi;
                bakeF[f + 2 * WrEdgeCap] = hd;
                bakeF[f + 3 * WrEdgeCap] = sl;
                bakeF[f + 4 * WrEdgeCap] = hf;
            }
            for (var lz = 0; lz <= w; lz++)
            for (var c = 0; c < w; c++)
            {
                var idx = lz * w + c;
                bakeK[win.kb + WrEdgeCap + idx] = Lookup(true, win.oi + c, win.oj + lz - 1, out lo, out hi, out hd, out sl, out hf);
                var f = win.fb + 5 * WrEdgeCap + idx;
                bakeF[f] = lo;
                bakeF[f + WrEdgeCap] = hi;
                bakeF[f + 2 * WrEdgeCap] = hd;
                bakeF[f + 3 * WrEdgeCap] = sl;
                bakeF[f + 4 * WrEdgeCap] = hf;
            }
            var pw = w + 1;
            for (var px = 0; px <= w; px++)
            for (var pz = 0; pz <= w; pz++)
            {
                // A wall's end reaches half a thickness past its corner: any edge that is not open makes the lattice point solid.
                var solid = pz == 0 || Kind(ref win, true, px * w + pz - 1) != WrBOpen
                    || pz == w || Kind(ref win, true, px * w + pz) != WrBOpen
                    || px == 0 || Kind(ref win, false, pz * w + px - 1) != WrBOpen
                    || px == w || Kind(ref win, false, pz * w + px) != WrBOpen;
                bakeP[win.pb + px * pw + pz] = solid ? (byte)1 : (byte)0;
            }
        }

        // Ray j: every cell-line crossing in order (vertical lines x = 3v and horizontal lines z = 3h of the window), until no
        // crossing left can have its slab entry before the nearest hit (or the cap).
        WrRay Cast(ref WrWin win, int j)
        {
            var ray = new WrRay();
            float dx = rayCos[j], dz = raySin[j];
            ray.dx = dx;
            ray.dz = dz;
            ray.hit = WrInf;
            ray.axis = -1;
            ray.plane = 0f;
            ray.u = 0f;
            ray.open = WrInf;
            ray.head = 0f;
            ray.sill = 0f;
            bool xz = dx > -1e-6f && dx < 1e-6f, zz = dz > -1e-6f && dz < 1e-6f;
            float invX = xz ? 0f : 1f / Math.Abs(dx), invZ = zz ? 0f : 1f / Math.Abs(dz);
            int stepX = dx > 0f ? 1 : -1, stepZ = dz > 0f ? 1 : -1;
            int cx = FloorToInt(win.x0 / WrCellSize), cz = FloorToInt(win.z0 / WrCellSize);
            int nv = dx > 0f ? cx + 1 : cx, nh = dz > 0f ? cz + 1 : cz;
            var tX = xz ? WrInf : (nv * WrCellSize - win.x0) / dx;
            var tZ = zz ? WrInf : (nh * WrCellSize - win.z0) / dz;
            var dtX = xz ? WrInf : WrCellSize * invX;
            var dtZ = zz ? WrInf : WrCellSize * invZ;
            for (var guard = 0; guard < 96; guard++)
            {
                var limit = ray.hit < win.cap ? ray.hit : win.cap;
                var eX = xz ? WrInf : tX - WrH * invX;
                var eZ = zz ? WrInf : tZ - WrH * invZ;
                bool okX = eX < limit, okZ = eZ < limit;
                if (!okX && !okZ) break;
                if (okX && (!okZ || tX <= tZ))
                {
                    CrossLine(ref win, ref ray, true, nv, tX, invX);
                    nv += stepX;
                    tX += dtX;
                }
                else
                {
                    CrossLine(ref win, ref ray, false, nh, tZ, invZ);
                    nh += stepZ;
                    tZ += dtZ;
                }
            }
            if (!(ray.open < ray.hit)) ray.open = WrInf;
            return ray;
        }

        static void SetHit(ref WrRay ray, float t, int axis, float plane, float u)
        {
            ray.hit = t;
            ray.axis = axis;
            ray.plane = plane;
            ray.u = u;
        }

        // The ray crosses line `line` (vertical: x = 3 line, rows along z; else z = 3 line, columns along x) at tc. Its passage
        // through the line's 0.16 m slab runs from the slab entry to the exit; the first solid point on it is the hit. A hit at
        // the entry lies on the line's near face (plane x or z = 3 line -+ 0.08); one inside the slab lies on a plane across the
        // line (a jamb, or the side of a corner post, which is coplanar with the near face of the wall that meets there).
        void CrossLine(ref WrWin win, ref WrRay ray, bool vertical, int line, float tc, float inv)
        {
            var tin = tc - WrH * inv;
            if (tin < 0f) tin = 0f;
            var dAlong = vertical ? ray.dz : ray.dx;
            var dAcross = vertical ? ray.dx : ray.dz;
            var uOrigin = vertical ? win.z0 : win.x0;
            var vOrigin = vertical ? win.x0 : win.z0;
            var nearPlane = line * WrCellSize - (dAcross > 0f ? WrH : -WrH);
            if (line < 0 || line > win.w)
            {
                if (tin < ray.hit) SetHit(ref ray, tin, vertical ? 0 : 1, nearPlane, uOrigin + tin * dAlong);
                return;
            }
            var tout = tc + WrH * inv;
            var ua = uOrigin + tin * dAlong;
            var ub = uOrigin + tout * dAlong;
            float uHit;
            bool jamb;
            if (FirstSolid(ref win, vertical, line, ua, ub, out uHit, out jamb))
            {
                if (!jamb)
                {
                    if (tin < ray.hit) SetHit(ref ray, tin, vertical ? 0 : 1, nearPlane, ua);
                }
                else
                {
                    var th = dAlong > 1e-6f || dAlong < -1e-6f ? tin + (uHit - ua) / dAlong : tin;
                    if (th < ray.hit) SetHit(ref ray, th, vertical ? 1 : 0, uHit, vOrigin + th * dAcross);
                }
            }
            else Opening(ref win, ref ray, vertical, line, ua, ub, tc, inv);
        }

        // The first solid position met going from a to b along the line's slab: the rows' wall pieces (an opening's edge is solid
        // outside its span) and the corner posts. jamb: the entry itself was open, so the solid met is a perpendicular face.
        bool FirstSolid(ref WrWin win, bool vertical, int line, float a, float b, out float hitPos, out bool jamb)
        {
            var w = win.w;
            float lo = a < b ? a : b, hi = a < b ? b : a;
            var asc = b >= a;
            var best = asc ? WrInf : WrNegInf;
            int r0 = FloorToInt(lo / WrCellSize), r1 = FloorToInt(hi / WrCellSize);
            // Fast path (most crossings): the passage lies inside one row of the window, clear of both corner posts.
            if (r0 == r1 && r0 >= 0 && r0 < w && lo > r0 * WrCellSize + WrH && hi < r0 * WrCellSize + WrCellSize - WrH)
            {
                var fi = line * w + r0;
                var fk = Kind(ref win, vertical, fi);
                jamb = false;
                hitPos = a;
                if (fk == WrBOpen) return false;
                if (fk == WrBSolid) return true;
                float olo = r0 * WrCellSize + Field(ref win, vertical, 0, fi), ohi = r0 * WrCellSize + Field(ref win, vertical, 1, fi);
                if (lo > olo && hi < ohi) return false;      // through the opening
                if (a <= olo || a >= ohi) return true;      // entered on the wall beside it: the near face
                jamb = true;                                 // entered in the opening, left it through a reveal
                hitPos = asc ? ohi : olo;
                return true;
            }
            for (var r = r0; r <= r1; r++)
            {
                var u0 = r * WrCellSize;
                var k = r < 0 || r >= w ? WrBSolid : Kind(ref win, vertical, line * w + r);
                if (k == WrBSolid) Consider(u0, u0 + WrCellSize, lo, hi, asc, ref best);
                else if (k == WrBOpening)
                {
                    var idx = line * w + r;
                    Consider(u0, u0 + Field(ref win, vertical, 0, idx), lo, hi, asc, ref best);
                    Consider(u0 + Field(ref win, vertical, 1, idx), u0 + WrCellSize, lo, hi, asc, ref best);
                }
            }
            int p0 = CeilToInt((lo - WrH) / WrCellSize), p1 = FloorToInt((hi + WrH) / WrCellSize);
            var pw = w + 1;
            for (var p = p0; p <= p1; p++)
            {
                var solid = p < 0 || p > w || (vertical ? Post(ref win, line * pw + p) : Post(ref win, p * pw + line));
                if (solid) Consider(p * WrCellSize - WrH, p * WrCellSize + WrH, lo, hi, asc, ref best);
            }
            if (asc ? best == WrInf : best == WrNegInf)
            {
                hitPos = 0f;
                jamb = false;
                return false;
            }
            hitPos = best;
            jamb = best != a;
            return true;
        }

        static void Consider(float s0, float s1, float lo, float hi, bool asc, ref float best)
        {
            if (s1 - s0 <= 1e-5f || s1 < lo || s0 > hi) return;
            var c = asc ? (s0 > lo ? s0 : lo) : (s1 < hi ? s1 : hi);
            if (asc ? c < best : c > best) best = c;
        }

        // The ray passed the slab: through an opening's span (arch, open door, portal, window) or a plain open edge.
        void Opening(ref WrWin win, ref WrRay ray, bool vertical, int line, float a, float b, float tc, float inv)
        {
            var w = win.w;
            float lo = a < b ? a : b, hi = a < b ? b : a;
            int r0 = FloorToInt(lo / WrCellSize), r1 = FloorToInt(hi / WrCellSize);
            var any = false;
            float head = WrInf, sill = WrNegInf, half = 0f;
            for (var r = r0; r <= r1; r++)
            {
                if (r < 0 || r >= w) continue;
                var idx = line * w + r;
                if (Kind(ref win, vertical, idx) != WrBOpening) continue;
                any = true;
                var hd = Field(ref win, vertical, 2, idx);
                var sl = Field(ref win, vertical, 3, idx);
                var hf = Field(ref win, vertical, 4, idx);
                if (hd < head) head = hd;
                if (sl > sill) sill = sl;
                if (hf > half) half = hf;
            }
            if (!any) return;
            // The near face of the header: where the descending ray is highest under it.
            var t = tc - half * inv;
            if (t < 0f) t = 0f;
            if (t < ray.open)
            {
                ray.open = t;
                ray.head = head;
                ray.sill = sill;
            }
        }

        // Two neighbouring sub-rays hit one continuous face: the same plane, solid all the way between the two hits.
        bool Connected(ref WrWin win, ref WrRay a, ref WrRay b)
        {
            if (a.hit == WrInf || b.hit == WrInf) return false;
            if (a.axis != b.axis || a.plane != b.plane) return false;
            return FaceContinuous(ref win, a.axis, a.plane, a.u, b.u);
        }

        bool FaceContinuous(ref WrWin win, int axis, float plane, float ua, float ub)
        {
            float lo = ua < ub ? ua : ub, hi = ua < ub ? ub : ua;
            if (hi - lo < 1e-4f) return true;
            // The near face of a line (3 line -+ 0.08): solid unless an opening or an open edge lies between.
            var line = RoundToInt(plane / WrCellSize);
            var off = plane - line * WrCellSize;
            if ((off > WrH - 1e-4f && off < WrH + 1e-4f) || (off > -WrH - 1e-4f && off < -WrH + 1e-4f))
                return NearFaceContinuous(ref win, axis == 0, line, lo, hi);
            // A jamb or a post side: a face no deeper than one slab.
            return hi - lo <= 2f * WrH + 1e-3f;
        }

        bool NearFaceContinuous(ref WrWin win, bool vertical, int line, float lo, float hi)
        {
            var w = win.w;
            if (line < 0 || line > w) return true;
            var pw = w + 1;
            int r0 = FloorToInt(lo / WrCellSize), r1 = FloorToInt(hi / WrCellSize);
            for (var r = r0; r <= r1; r++)
            {
                if (r < 0 || r >= w) continue;
                var idx = line * w + r;
                var k = Kind(ref win, vertical, idx);
                var u0 = r * WrCellSize;
                float g0, g1;
                if (k == WrBOpen)
                {
                    var p0 = vertical ? Post(ref win, line * pw + r) : Post(ref win, r * pw + line);
                    var p1 = vertical ? Post(ref win, line * pw + r + 1) : Post(ref win, (r + 1) * pw + line);
                    g0 = u0 + (p0 ? WrH : 0f);
                    g1 = u0 + WrCellSize - (p1 ? WrH : 0f);
                }
                else if (k == WrBOpening)
                {
                    g0 = u0 + Field(ref win, vertical, 0, idx);
                    g1 = u0 + Field(ref win, vertical, 1, idx);
                }
                else continue;
                if (g0 < hi && g1 > lo) return false;
            }
            return true;
        }

        // Bin k from its rays a..d (3k .. 3k+3): sub-rays on one continuous face form a group; wallDist = the least over groups of
        // the group's farthest hit, + bias, capped. The first opening before it: its distance, the lowest head, the highest sill.
        void Combine(ref WrWin win, ref WrRay a, ref WrRay b, ref WrRay c, ref WrRay d, int o)
        {
            var binMin = WrInf;
            var gMax = a.hit;
            if (Connected(ref win, ref a, ref b)) { if (b.hit > gMax) gMax = b.hit; }
            else { if (gMax < binMin) binMin = gMax; gMax = b.hit; }
            if (Connected(ref win, ref b, ref c)) { if (c.hit > gMax) gMax = c.hit; }
            else { if (gMax < binMin) binMin = gMax; gMax = c.hit; }
            if (Connected(ref win, ref c, ref d)) { if (d.hit > gMax) gMax = d.hit; }
            else { if (gMax < binMin) binMin = gMax; gMax = d.hit; }
            if (gMax < binMin) binMin = gMax;
            var wall = binMin + WrBias;
            if (wall > win.cap) wall = win.cap;
            float od = WrInf, hd = WrInf, sl = WrNegInf;
            Fold(ref a, wall, ref od, ref hd, ref sl);
            Fold(ref b, wall, ref od, ref hd, ref sl);
            Fold(ref c, wall, ref od, ref hd, ref sl);
            Fold(ref d, wall, ref od, ref hd, ref sl);
            float open, head, sill;
            if (od < WrInf) { open = od; head = hd; sill = sl; }
            else { open = WrNoOpening; head = WrNoHead; sill = WrNoSill; }
            outBins[o] = wall;
            outBins[o + 1] = open;
            outBins[o + 2] = head;
            outBins[o + 3] = sill;
            var has = open < WrNoOpening;
            outHalves[o] = ToHalf(wall);
            outHalves[o + 1] = ToHalf(open);
            outHalves[o + 2] = ToHalf(has ? head + rootY : WrNoHead);
            outHalves[o + 3] = ToHalf(has ? sill + rootY : WrNoSill);
        }

        static void Fold(ref WrRay r, float wall, ref float od, ref float hd, ref float sl)
        {
            var o = r.open;
            if (o >= wall) return;
            if (o < od) od = o;
            if (r.head < hd) hd = r.head;
            if (r.sill > sl) sl = r.sill;
        }

        /// <summary>float -> IEEE half, round to nearest even (what the GPU reads back as the stored value).</summary>
        public static ushort ToHalf(float value)
        {
            var bits = default(WrBits);
            bits.f = value;
            var x = bits.u;
            var sign = (x >> 16) & 0x8000u;
            var ax = x & 0x7fffffffu;
            if (ax >= 0x7f800000u) return (ushort)(sign | (ax > 0x7f800000u ? 0x7e00u : 0x7c00u));
            if (ax >= 0x477ff000u) return (ushort)(sign | 0x7c00u);
            if (ax < 0x38800000u)
            {
                var e = (int)(ax >> 23);
                if (e < 102) return (ushort)sign;
                var mant = (ax & 0x7fffffu) | 0x800000u;
                var shift = 126 - e;
                var h = mant >> shift;
                var rem = mant & ((1u << shift) - 1u);
                var halfway = 1u << (shift - 1);
                if (rem > halfway || (rem == halfway && (h & 1u) != 0u)) h++;
                return (ushort)(sign | h);
            }
            var am = ax - 0x38000000u;
            return (ushort)(sign | ((am + 0x0fffu + ((am >> 13) & 1u)) >> 13));
        }
    }

    // ================================================================================================ the map side (main thread)

    sealed class WallRowsCore
    {
        readonly FrontRoomsMapWorld map;

        // Identity: a new cache (new run, NextFloor), a moved root or new textures reset everything.
        FrontRoomsMapCache cache;
        Vector3 root;
        float rootY;
        int rcx, rcy;                              // the world cell of the map's cell (0, 0)
        bool misaligned;
        int seenTexGen = -1;
        public bool passageDirty = true;
        bool needFull, suspended;
        int stamp, scanStamp, fillStamp;
        float nextSecond, nextErrorLog;

        readonly Dictionary<GridCoord, WrChunk> chunks = new Dictionary<GridCoord, WrChunk>();
        readonly Dictionary<Fixture, WrLamp> lamps = new Dictionary<Fixture, WrLamp>();
        readonly Dictionary<Door, WrDoor> doors = new Dictionary<Door, WrDoor>();
        readonly List<GridCoord> tmpCoords = new List<GridCoord>();
        readonly List<GridCoord> tmpNew = new List<GridCoord>();
        readonly WrByChunkDistance tmpNearFirst = new WrByChunkDistance();
        readonly List<Door> tmpDoors = new List<Door>();
        readonly List<WrLamp> queue = new List<WrLamp>();
        readonly List<WrLamp> pending = new List<WrLamp>();     // lamps the tick switched since the last step
        readonly List<WrLamp> waiting = new List<WrLamp>();     // lit lamps with no slot yet (all slots lit, or a cell conflict)
        readonly HashSet<GridCoord> toneTouched = new HashSet<GridCoord>();   // cells whose shed state changed since the last step (A1a)

        // Cell table (main thread): slot = (wx & 127) + (wy & 127) * 128 for the world cell (wx, wy); keyed by the map cell.
        readonly int[] keyX = new int[WrT * WrT], keyY = new int[WrT * WrT];
        readonly bool[] cellBuilt = new bool[WrT * WrT];
        readonly byte[] cellTheme = new byte[WrT * WrT];
        readonly float[] cellCeil = new float[WrT * WrT];
        readonly float[] cellFill = new float[WrT * WrT];
        readonly WrLamp[] cellLamp = new WrLamp[WrT * WrT];
        readonly WrDoor[] eDoor = new WrDoor[WrT * WrT], nDoor = new WrDoor[WrT * WrT];
        readonly int[] accStamp = new int[WrT * WrT];
        readonly float[] acc = new float[WrT * WrT];
        List<int> touchedNow = new List<int>(1024), touchedLast = new List<int>(1024);

        // Row slots.
        readonly WrLamp[] slotOwner = new WrLamp[WrMaxRows];
        readonly int[] freeSlots = new int[WrMaxRows];
        int freeCount;
        readonly bool[] rowDirty = new bool[WrMaxRows];
        readonly List<int> dirtyRows = new List<int>(WrMaxRows);
        bool rowsFullUpload, cellsDirty, noSlotThisFrame;

        // The textures' own CPU data, taken once a step and again after every Apply.
        NativeArray<ushort> rowData, cellData;
        bool haveRowData, haveCellData;

        // The job's memory (persistent, this map's; freed in Dispose) and the job in flight.
        NativeArray<WrCellRec> snap;
        NativeArray<float> rayCos, raySin;
        NativeArray<WrRowIn> jobIn;
        NativeArray<byte> bakeK, bakeP;
        NativeArray<float> bakeF, outBins;
        NativeArray<ushort> outHalves;
        bool allocated;
        JobHandle handle;
        bool inFlight;
        int jobCount;
        readonly WrLamp[] jobLamp = new WrLamp[WrJobRows];
        readonly int[] jobSlot = new int[WrJobRows], jobVersion = new int[WrJobRows];
        readonly float[] jobCap = new float[WrJobRows];

        // Stats (this second, and the last whole second).
        int secRows, secJobs, secUploads, secPartial, secCells, lastRows, lastJobs, lastUploads, lastPartial, lastCells;
        double secMainMs, secMainMax, lastMainMs, lastMainMax;
        int statOverflow, statConflicts, statOffCentre, statDoorChanges, statAlias, statResets, statErrors;

        public WallRowsCore(FrontRoomsMapWorld map)
        {
            this.map = map;
        }

        public int RowCount
        {
            get
            {
                var n = 0;
                for (var s = 0; s < WrMaxRows; s++)
                {
                    var l = slotOwner[s];
                    if (l != null && l.on && l.hasRow) n++;
                }
                return n;
            }
        }

        // ------------------------------------------------------------------------------------------------ lifecycle

        void Allocate()
        {
            if (allocated) return;
            snap = new NativeArray<WrCellRec>(WrT * WrT, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            rayCos = new NativeArray<float>(WrRays, Allocator.Persistent, NativeArrayOptions.UninitializedMemory);
            raySin = new NativeArray<float>(WrRays, Allocator.Persistent, NativeArrayOptions.UninitializedMemory);
            for (var j = 0; j < WrRays; j++)
            {
                var a = j * (2.0 * Math.PI / WrRays);
                rayCos[j] = (float)Math.Cos(a);
                raySin[j] = (float)Math.Sin(a);
            }
            jobIn = new NativeArray<WrRowIn>(WrJobRows, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            bakeK = new NativeArray<byte>(WrJobRows * 2 * WrEdgeCap, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            bakeF = new NativeArray<float>(WrJobRows * 10 * WrEdgeCap, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            bakeP = new NativeArray<byte>(WrJobRows * WrPostCap, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            outBins = new NativeArray<float>(WrJobRows * WrK * 4, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            outHalves = new NativeArray<ushort>(WrJobRows * WrK * 4, Allocator.Persistent, NativeArrayOptions.ClearMemory);
            allocated = true;
        }

        public void Dispose()
        {
            FinishJob();
            for (var i = 0; i < WrJobRows; i++) jobLamp[i] = null;
            jobCount = 0;
            if (allocated)
            {
                snap.Dispose();
                rayCos.Dispose();
                raySin.Dispose();
                jobIn.Dispose();
                bakeK.Dispose();
                bakeF.Dispose();
                bakeP.Dispose();
                outBins.Dispose();
                outHalves.Dispose();
                allocated = false;
            }
            chunks.Clear();
            lamps.Clear();
            doors.Clear();
            queue.Clear();
            pending.Clear();
            waiting.Clear();
            toneTouched.Clear();
            haveRowData = haveCellData = false;
            cache = null;
        }

        // No work while not wanted: the job is finished (its rows kept); rebuild: the next step does everything at once.
        public void Suspend(bool rebuild)
        {
            Collect();
            haveRowData = haveCellData = false;
            if (rebuild) needFull = true;
            suspended = true;
        }

        void FinishJob()
        {
            if (!inFlight) return;
            handle.Complete();
            inFlight = false;
        }

        // ------------------------------------------------------------------------------------------------ the step

        // One step. True once SetGlobals has bound both textures in it: only then may the caller write a switch as 1. With bind
        // false (the warm pass's twin) nothing is bound: true once both textures exist after the step, for the twin's bracket; and
        // a reset's full step (every due row at once on the main thread) is not taken, since the twin's steps run on visible title
        // frames (Lighting's review 12-05, C): its rows come a job a frame, as a lamp's that lights later, and only the twin's
        // offscreen renders could see them missing. needFull waits for the first step that binds.
        public bool Step(bool full, bool bind = true)
        {
            var bound = false;
            using (WrStepMarker.Auto())
            {
                var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
                try
                {
                    Allocate();
                    haveRowData = false;
                    haveCellData = false;
                    // Last frame's job: its rows into the texture data (nothing below writes the snapshot while it runs).
                    Collect();
                    if (!CheckIdentity()) return false;
                    if (needFull || suspended)
                    {
                        if (bind) { full |= needFull; needFull = false; }
                        suspended = false;
                    }
                    stamp++;
                    noSlotThisFrame = false;
                    // The built chunks (by reference) and the doors' light state: on a passage event, or if the count disagrees.
                    if (full || passageDirty || map.built.Count != chunks.Count)
                    {
                        passageDirty = false;
                        // The twin (bind false) reads new chunks a budget a step (WallRowsTwinScanMs); a bound map reads them all.
                        ScanChunks(bind ? float.PositiveInfinity : WallRowsTwinScanMs);
                        PollDoors();
                    }
                    // A full step reads every lamp's Light again. Cells and edges of a chunk are read when it is added and stay as
                    // its geometry was built (a start area given back keeps its hole and walls until the chunk is rebuilt).
                    if (full)
                        foreach (var rec in chunks.Values)
                            for (var n = 0; n < rec.lamps.Count; n++) MarkPending(rec.lamps[n]);
                    ProcessPending();
                    RetryWaiting();
                    TouchedCells();
                    if (full)
                    {
                        for (var s = 0; s < WrMaxRows; s++)
                        {
                            var l = slotOwner[s];
                            if (l == null) continue;
                            l.version++;
                            l.rowValid = false;
                            if (l.on) Enqueue(l);
                        }
                        RowsNow();
                    }
                    else if (!UseJobs) RowsOnMainThread();
                    UpdateFill();
                    if (full)
                    {
                        rowsFullUpload = true;
                        cellsDirty = true;
                    }
                    Upload();
                    bound = bind ? SetGlobals(full) : wrRowsTex != null && wrCellsTex != null;
                    // The next rows go to the workers last, so they run while the frame renders.
                    if (!full && UseJobs) ScheduleJob();
                }
                catch (Exception e)
                {
                    statErrors++;
                    if (Time.unscaledTime >= nextErrorLog)
                    {
                        nextErrorLog = Time.unscaledTime + 1f;
                        Debug.LogWarning("[FrontRoomsMap] wall rows: step failed: " + e);
                    }
                    haveRowData = false;
                    haveCellData = false;
                    // A batch cut short on this thread: its lamps may be scheduled again.
                    if (!inFlight)
                    {
                        for (var i = 0; i < WrJobRows; i++)
                        {
                            if (jobLamp[i] != null) jobLamp[i].inFlight = false;
                            jobLamp[i] = null;
                        }
                        jobCount = 0;
                    }
                }
                var ms = (System.Diagnostics.Stopwatch.GetTimestamp() - t0) * 1000.0 / System.Diagnostics.Stopwatch.Frequency;
                secMainMs += ms;
                if (ms > secMainMax) secMainMax = ms;
                var now = Time.unscaledTime;
                if (now >= nextSecond)
                {
                    nextSecond = now + 1f;
                    lastRows = secRows; lastJobs = secJobs; lastUploads = secUploads; lastPartial = secPartial; lastCells = secCells;
                    lastMainMs = secMainMs; lastMainMax = secMainMax;
                    secRows = 0; secJobs = 0; secUploads = 0; secPartial = 0; secCells = 0; secMainMs = 0; secMainMax = 0;
                    if (WallRowsVerbose) Debug.Log("[FrontRoomsMap] " + Describe());
                }
            }
            return bound;
        }

        bool CheckIdentity()
        {
            var c = map.Cache;
            if (c == null) return false;
            WrEnsureTextures();
            var r = map.transform.position;
            if (!ReferenceEquals(c, cache) || r != root || seenTexGen != wrTexGen) ResetAll(c, r);
            return true;
        }

        void ResetAll(FrontRoomsMapCache c, Vector3 r)
        {
            FinishJob();
            for (var i = 0; i < WrJobRows; i++) jobLamp[i] = null;
            jobCount = 0;
            statResets++;
            haveRowData = false;
            haveCellData = false;
            chunks.Clear();
            lamps.Clear();
            doors.Clear();
            queue.Clear();
            pending.Clear();
            waiting.Clear();
            toneTouched.Clear();   // every cell is written again as its chunk is read
            for (var s = 0; s < WrMaxRows; s++)
            {
                slotOwner[s] = null;
                freeSlots[s] = WrMaxRows - 1 - s;
                rowDirty[s] = false;
            }
            freeCount = WrMaxRows;
            dirtyRows.Clear();
            var empty = new WrCellRec { keyX = int.MinValue, keyY = int.MinValue };
            for (var s = 0; s < WrT * WrT; s++)
            {
                keyX[s] = int.MinValue;
                keyY[s] = int.MinValue;
                cellBuilt[s] = false;
                cellTheme[s] = 0;
                cellCeil[s] = 0f;
                cellFill[s] = 0f;
                cellLamp[s] = null;
                eDoor[s] = null;
                nDoor[s] = null;
                accStamp[s] = 0;
                snap[s] = empty;
            }
            touchedNow.Clear();
            touchedLast.Clear();
            var cd = CellData();
            for (var i = 0; i < cd.Length; i++) cd[i] = 0;
            cellsDirty = true;
            cache = c;
            root = r;
            rootY = r.y;
            seenTexGen = wrTexGen;
            rcx = Mathf.RoundToInt(r.x / WrCellSize);
            rcy = Mathf.RoundToInt(r.z / WrCellSize);
            misaligned = Mathf.Abs(r.x - rcx * WrCellSize) > 1e-3f || Mathf.Abs(r.z - rcy * WrCellSize) > 1e-3f;
            if (misaligned)
                Debug.LogWarning("[FrontRoomsMap] wall rows: the map root " + r + " is not on the 3 m lattice: the shader's world cells do not match the map's");
            passageDirty = true;
            ScanDone = false;
            // The lamps lit now get their rows in this step, so a new map or floor never shows a frame of floor-level ambient
            // round lamps whose rows are still on the way (lamps that light later get theirs one frame after they light).
            needFull = true;
        }

        int Slot(int i, int j) => ((i + rcx) & (WrT - 1)) + ((j + rcy) & (WrT - 1)) * WrT;

        NativeArray<ushort> RowData()
        {
            if (!haveRowData) { rowData = wrRowsTex.GetPixelData<ushort>(0); haveRowData = true; }
            return rowData;
        }

        NativeArray<ushort> CellData()
        {
            if (!haveCellData) { cellData = wrCellsTex.GetPixelData<ushort>(0); haveCellData = true; }
            return cellData;
        }

        // ------------------------------------------------------------------------------------------------ chunks, cells, edges

        // The built chunks by reference: a new or replaced chunk is added, a missing one dropped.
        // The built chunks against the records: new and rebuilt chunks read, gone ones dropped. With maxMs (the warm twin's steps, on
        // visible title frames) new chunks are read nearest the streaming centre first until maxMs is spent (at least one a step);
        // the rest wait for the next step (passageDirty stays set), and nothing is dropped from a pass that did not read every chunk.
        void ScanChunks(float maxMs = float.PositiveInfinity)
        {
            scanStamp++;
            tmpNew.Clear();
            foreach (var kv in map.built)
            {
                var obj = kv.Value;
                if (obj == null) continue;
                if (chunks.TryGetValue(kv.Key, out var known) && ReferenceEquals(known.obj, obj))
                {
                    known.seen = scanStamp;
                    continue;
                }
                tmpNew.Add(kv.Key);
            }
            var budgeted = !float.IsPositiveInfinity(maxMs);
            if (budgeted && tmpNew.Count > 1)
            {
                tmpNearFirst.center = map.ChunkOf(map.StreamCenter);
                tmpNew.Sort(tmpNearFirst);
            }
            var from = System.Diagnostics.Stopwatch.GetTimestamp();
            var limit = budgeted ? (long)(Mathf.Max(0f, maxMs) * .001 * System.Diagnostics.Stopwatch.Frequency) : long.MaxValue;
            for (var n = 0; n < tmpNew.Count; n++)
            {
                if (n > 0 && System.Diagnostics.Stopwatch.GetTimestamp() - from >= limit)
                {
                    passageDirty = true;
                    ScanDone = false;
                    return;
                }
                var coord = tmpNew[n];
                var obj = map.built[coord];
                if (chunks.TryGetValue(coord, out var old))
                {
                    DropChunk(old);
                    chunks.Remove(coord);
                }
                var rec = AddChunk(coord, obj);
                rec.seen = scanStamp;
                chunks[coord] = rec;
            }
            tmpCoords.Clear();
            foreach (var kv in chunks)
                if (kv.Value.seen != scanStamp) tmpCoords.Add(kv.Key);
            for (var n = 0; n < tmpCoords.Count; n++)
            {
                DropChunk(chunks[tmpCoords[n]]);
                chunks.Remove(tmpCoords[n]);
            }
            ScanDone = true;
        }

        /// <summary>True once a scan has read every built chunk (false after a reset, and while a budgeted scan is part way).</summary>
        public bool ScanDone { get; private set; }

        WrChunk AddChunk(GridCoord coord, BuiltChunk obj)
        {
            var rec = new WrChunk { coord = coord, obj = obj, alive = true };
            var o = MapGrid.ChunkOrigin(coord);
            rec.minX = root.x + o.x * WrCellSize;
            rec.minZ = root.z + o.y * WrCellSize;
            rec.maxX = rec.minX + MapGrid.ChunkSize;
            rec.maxZ = rec.minZ + MapGrid.ChunkSize;
            FillCells(rec);
            RecomputeEdges(rec);
            for (var n = 0; n < obj.fixtures.Count; n++)
            {
                var f = obj.fixtures[n];
                if (f == null || f.light == null) continue;
                var lamp = new WrLamp { fixture = f, light = f.light, chunk = rec, baseIntensity = f.baseIntensity };
                PlaceLamp(lamp);
                if (lamp.offCentre) statOffCentre++;
                rec.lamps.Add(lamp);
                lamps[f] = lamp;
                MarkPending(lamp);   // its Light's state now (f.lightOn) is read in ProcessPending
            }
            for (var n = 0; n < obj.doors.Count; n++)
                if (obj.doors[n] != null) rec.doors.Add(DoorRecFor(obj.doors[n]));
            InvalidateNear(rec.minX - WrCellSize, rec.minZ - WrCellSize, rec.maxX + WrCellSize, rec.maxZ + WrCellSize);
            return rec;
        }

        void DropChunk(WrChunk rec)
        {
            rec.alive = false;
            for (var n = 0; n < rec.lamps.Count; n++)
            {
                var l = rec.lamps[n];
                ReleaseLamp(l);
                if (l.fixture != null && lamps.TryGetValue(l.fixture, out var cur) && cur == l) lamps.Remove(l.fixture);
            }
            for (var n = 0; n < rec.doors.Count; n++)
                if (rec.doors[n] != null && rec.doors[n].door != null) doors.Remove(rec.doors[n].door);
            var o = MapGrid.ChunkOrigin(rec.coord);
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                int x = o.x + i, y = o.y + j;
                var s = Slot(x, y);
                if (keyX[s] != x || keyY[s] != y) continue;
                ReleaseCell(s);
                WriteCell(s);
            }
            InvalidateNear(rec.minX - WrCellSize, rec.minZ - WrCellSize, rec.maxX + WrCellSize, rec.maxZ + WrCellSize);
        }

        void ReleaseCell(int s)
        {
            cellLamp[s] = null;
            keyX[s] = int.MinValue;
            keyY[s] = int.MinValue;
            cellBuilt[s] = false;
            cellTheme[s] = 0;
            cellCeil[s] = 0f;
            cellFill[s] = 0f;
            eDoor[s] = null;
            nDoor[s] = null;
            snap[s] = new WrCellRec { keyX = int.MinValue, keyY = int.MinValue };
        }

        // Built flag (reserved cells are not), theme and ceiling of every cell of a chunk. ZoneOf only on built cells: on any
        // other it could meet a zone (fixing its tier) or generate a chunk, which would change the game.
        void FillCells(WrChunk rec)
        {
            var o = MapGrid.ChunkOrigin(rec.coord);
            MapChunk data;
            if (!cache.TryGetGenerated(rec.coord, out data)) data = null;
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var cell = new GridCoord(o.x + i, o.y + j);
                var s = Slot(cell.x, cell.y);
                if (keyX[s] != cell.x || keyY[s] != cell.y)
                {
                    if (keyX[s] != int.MinValue) statAlias++;
                    ReleaseCell(s);
                }
                keyX[s] = cell.x;
                keyY[s] = cell.y;
                var b = map.IsBuilt(cell);
                cellBuilt[s] = b;
                var zone = b ? map.ZoneOf(cell) : default(ZoneInfo);
                cellTheme[s] = b ? (byte)zone.theme : (byte)0;
                cellCeil[s] = data != null ? MapGrid.CeilingHeight(data.height[MapGrid.LocalIndex(i, j)])
                    : b ? MapGrid.CeilingHeight(zone.height) : ModuleUnits.StandardCeiling;
                cellFill[s] = 0f;
                var c = snap[s];
                c.keyX = cell.x;
                c.keyY = cell.y;
                c.built = b ? (byte)1 : (byte)0;
                snap[s] = c;
                WriteCell(s);
            }
        }

        // The east and north edges of a chunk's cells, and its neighbours' edges on its west and south borders.
        void RecomputeEdges(WrChunk rec)
        {
            var o = MapGrid.ChunkOrigin(rec.coord);
            var n = MapGrid.ChunkCells;
            for (var j = 0; j < n; j++)
            for (var i = 0; i < n; i++)
            {
                ComputeEdge(false, o.x + i, o.y + j);
                ComputeEdge(true, o.x + i, o.y + j);
            }
            for (var j = 0; j < n; j++) ComputeEdge(false, o.x - 1, o.y + j);
            for (var i = 0; i < n; i++) ComputeEdge(true, o.x + i, o.y - 1);
        }

        // The east (north false) or north edge of map cell (i, j), kept in that cell's slot. Needs both cells built.
        void ComputeEdge(bool north, int i, int j)
        {
            var sa = Slot(i, j);
            if (keyX[sa] != i || keyY[sa] != j) return;
            int bi = north ? i : i + 1, bj = north ? j + 1 : j;
            var sb = Slot(bi, bj);
            var kind = WrEdgeUnknown;
            float lo = 0f, hi = 0f, head = 0f, sill = 0f, half = WrH;
            WrDoor door = null;
            if (cellBuilt[sa] && keyX[sb] == bi && keyY[sb] == bj && cellBuilt[sb])
            {
                var a = new GridCoord(i, j);
                var b = new GridCoord(bi, bj);
                switch (map.EffectiveEdge(a, b))
                {
                    case EdgeKind.Open:
                        if (cellTheme[sa] != cellTheme[sb])
                        {
                            // A theme border: the transition kit's portal (pilasters, header one bulkhead deep).
                            kind = WrEdgeOpening;
                            lo = ModuleUnits.PortalPilaster;
                            hi = WrCellSize - ModuleUnits.PortalPilaster;
                            head = Mathf.Min(cellCeil[sa], cellCeil[sb]) - ModuleUnits.PortalHeaderDrop;
                            half = Mathf.Max(WrH, ModuleUnits.PortalDepth * .5f);
                        }
                        else kind = WrEdgeOpen;
                        break;
                    case EdgeKind.Arch:
                        // ArchSpan's numbers: a is the west / south cell, its north edge runs along x.
                        float width, at;
                        map.ArchOpening(a, north, out width, out at);
                        if (width > .05f)
                        {
                            kind = WrEdgeOpening;
                            lo = at - width * .5f;
                            hi = at + width * .5f;
                            head = Mathf.Min(ModuleUnits.ArchTop, Mathf.Max(cellCeil[sa], cellCeil[sb]) - ModuleUnits.ArchHeaderMin);
                        }
                        else kind = WrEdgeWall;
                        break;
                    case EdgeKind.Door:
                        kind = WrEdgeDoor;
                        lo = (WrCellSize - ModuleUnits.DoorWidth) * .5f;
                        hi = lo + ModuleUnits.DoorWidth;
                        half = WrH + ModuleUnits.TrimProud;
                        var d = map.DoorBetween(a, b);
                        // RG7 A8 (Red 2026-12-05 01:15:35; the map and lighting lines OK 01:5x): each door's own top (the reception's 2.438 m
                        // openings), 2.1 m where no door object stands
                        head = d != null ? map.DoorOpeningTopOf(d) : ModuleUnits.DoorHeight;
                        door = d != null ? DoorRecFor(d) : null;
                        break;
                    case EdgeKind.Window:
                        kind = WrEdgeOpening;
                        lo = (WrCellSize - ModuleUnits.WindowWidth) * .5f;
                        hi = lo + ModuleUnits.WindowWidth;
                        head = ModuleUnits.WindowTop;
                        sill = ModuleUnits.WindowSill;
                        half = WrH + ModuleUnits.TrimProud;
                        break;
                    default:
                        kind = WrEdgeWall;
                        break;
                }
            }
            var open = door != null && door.open ? (byte)1 : (byte)0;
            var c = snap[sa];
            if (north)
            {
                c.nK = kind; c.nLo = lo; c.nHi = hi; c.nHead = head; c.nSill = sill; c.nHalf = half; c.nOpen = open;
                nDoor[sa] = door;
            }
            else
            {
                c.eK = kind; c.eLo = lo; c.eHi = hi; c.eHead = head; c.eSill = sill; c.eHalf = half; c.eOpen = open;
                eDoor[sa] = door;
            }
            snap[sa] = c;
        }

        // ------------------------------------------------------------------------------------------------ doors

        // A door passes light from DoorPassableDegrees on, or broken (the passability rule, so every change of it touches the
        // passage revision); shut or ajar short of it, it is a wall. A wedge of light appears at 70 deg, as in the prototype.
        static bool DoorOpen(Door d) => d.broken || d.angle >= DoorPassableDegrees;

        WrDoor DoorRecFor(Door d)
        {
            WrDoor rec;
            if (doors.TryGetValue(d, out rec)) return rec;
            rec = new WrDoor { door = d, open = DoorOpen(d) };
            doors[d] = rec;
            return rec;
        }

        void PollDoors()
        {
            tmpDoors.Clear();
            foreach (var kv in doors)
            {
                var rec = kv.Value;
                var d = rec.door;
                if (d == null || d.hinge == null)
                {
                    tmpDoors.Add(kv.Key);
                    continue;
                }
                var open = DoorOpen(d);
                if (open == rec.open) continue;
                rec.open = open;
                statDoorChanges++;
                SetDoorFlag(rec);
                InvalidateDoor(d.position);
            }
            for (var n = 0; n < tmpDoors.Count; n++) doors.Remove(tmpDoors[n]);
        }

        // The door's edge in the snapshot, if it is still this door's.
        void SetDoorFlag(WrDoor rec)
        {
            var d = rec.door;
            var lo = d.b.x < d.a.x || d.b.y < d.a.y ? d.b : d.a;
            var hi = lo == d.a ? d.b : d.a;
            var north = lo.x == hi.x;
            var s = Slot(lo.x, lo.y);
            if (keyX[s] != lo.x || keyY[s] != lo.y) return;
            if ((north ? nDoor[s] : eDoor[s]) != rec) return;
            var c = snap[s];
            if (north) c.nOpen = rec.open ? (byte)1 : (byte)0;
            else c.eOpen = rec.open ? (byte)1 : (byte)0;
            snap[s] = c;
        }

        // Rows of the lamps within max(12, cap + 0.25) m of a door that changed: recomputed (in flight ones too).
        void InvalidateDoor(Vector3 p)
        {
            for (var s = 0; s < WrMaxRows; s++)
            {
                var l = slotOwner[s];
                if (l == null || (!l.rowValid && !l.inFlight)) continue;
                var reach = Mathf.Max(12f, (l.cap > 0f ? l.cap : 13f) + .25f);
                float dx = l.world.x - p.x, dz = l.world.z - p.z;
                if (dx * dx + dz * dz > reach * reach) continue;
                Invalidate(l);
            }
        }

        void InvalidateNear(float minX, float minZ, float maxX, float maxZ)
        {
            for (var s = 0; s < WrMaxRows; s++)
            {
                var l = slotOwner[s];
                if (l == null || (!l.rowValid && !l.inFlight)) continue;
                var reach = (l.cap > 0f ? l.cap : 13f) + .5f;
                var cx = Mathf.Max(Mathf.Max(minX - l.world.x, 0f), l.world.x - maxX);
                var cz = Mathf.Max(Mathf.Max(minZ - l.world.z, 0f), l.world.z - maxZ);
                if (cx * cx + cz * cz > reach * reach) continue;
                Invalidate(l);
            }
        }

        void Invalidate(WrLamp l)
        {
            l.version++;
            l.rowValid = false;
            if (l.on) Enqueue(l);
        }

        // ------------------------------------------------------------------------------------------------ lamps and slots

        public void LampSwitched(Fixture f)
        {
            WrLamp l;
            if (!lamps.TryGetValue(f, out l)) return;   // its chunk is added at the next scan, which reads its state then
            MarkPending(l);
        }

        // A97 item 7 (A1a): the cell's shed state changed; its record is written again at the next step (TouchedCells), where the
        // cell texture's data is taken, as a switched lamp waits for it. A set, so a cell shed and relit before a step counts once.
        public void TouchCell(GridCoord cell) => toneTouched.Add(cell);

        // The cells touched since the last step: each one still in the table written again (WriteCell reads IsShed now); one not
        // in it is read with its chunk.
        void TouchedCells()
        {
            if (toneTouched.Count == 0) return;
            foreach (var c in toneTouched)
            {
                var s = Slot(c.x, c.y);
                if (keyX[s] == c.x && keyY[s] == c.y) WriteCell(s);
            }
            toneTouched.Clear();
        }

        void MarkPending(WrLamp l)
        {
            if (l.pending) return;
            l.pending = true;
            pending.Add(l);
        }

        void ProcessPending()
        {
            for (var n = 0; n < pending.Count; n++)
            {
                var l = pending[n];
                l.pending = false;
                if (l.chunk == null || !l.chunk.alive) continue;
                Switch(l, l.fixture != null && l.fixture.lightOn && l.light != null);
            }
            pending.Clear();
        }

        void RetryWaiting()
        {
            if (waiting.Count == 0) return;
            var w = 0;
            for (var n = 0; n < waiting.Count; n++)
            {
                var l = waiting[n];
                if (!l.on || l.row >= 0 || l.chunk == null || !l.chunk.alive) { l.waiting = false; continue; }
                TryAllocate(l);
                if (l.row >= 0) { l.waiting = false; continue; }
                waiting[w++] = l;
            }
            if (w < waiting.Count) waiting.RemoveRange(w, waiting.Count - w);
        }

        void PlaceLamp(WrLamp l)
        {
            var w = l.light.transform.position;
            l.world = w;
            var p = map.transform.InverseTransformPoint(w);
            l.lx = p.x;
            l.ly = p.y;
            l.lz = p.z;
            l.ci = Mathf.FloorToInt(p.x / WrCellSize);
            l.cj = Mathf.FloorToInt(p.z / WrCellSize);
            l.cellSlot = Slot(l.ci, l.cj);
            float ox = p.x - (l.ci + .5f) * WrCellSize, oz = p.z - (l.cj + .5f) * WrCellSize;
            l.offCentre = ox * ox + oz * oz > .05f * .05f;
        }

        // A lamp's Light went on or off (the tick), or its chunk was just added.
        void Switch(WrLamp l, bool on)
        {
            if (on != l.on)
            {
                l.on = on;
                l.lastChange = stamp;
                if (on && l.row >= 0)
                {
                    if (!l.rowValid) Enqueue(l);
                    TakeCell(l);
                }
                else if (!on && cellLamp[l.cellSlot] == l)
                {
                    // A cell shows lampRow 0 while it has no ENABLED lamp with a row, so no other light standing in a dark lamp's
                    // cell is masked with its row. The row stays in its slot (no recompute, no upload when the lamp comes back).
                    cellLamp[l.cellSlot] = null;
                    WriteCell(l.cellSlot);
                }
            }
            if (on && l.row < 0) TryAllocate(l);
        }

        void TryAllocate(WrLamp l)
        {
            if (l.blockedUntil > stamp) { Wait(l); return; }
            var cs = l.cellSlot;
            if (keyX[cs] != l.ci || keyY[cs] != l.cj) return;
            // Two lit lights in one cell: the cell can show one row, so the second keeps today's light.
            var owner = cellLamp[cs];
            if (owner != null && owner != l && owner.on)
            {
                statConflicts++;
                l.blockedUntil = stamp + 30;
                Wait(l);
                return;
            }
            var s = -1;
            if (freeCount > 0) s = freeSlots[--freeCount];
            else if (!noSlotThisFrame)
            {
                // The kept row of the lamp that went dark longest ago (never one in the job).
                int best = -1, bestAge = int.MaxValue;
                for (var k = 0; k < WrMaxRows; k++)
                {
                    var o = slotOwner[k];
                    if (o != null && !o.on && !o.inFlight && o.lastChange < bestAge)
                    {
                        bestAge = o.lastChange;
                        best = k;
                    }
                }
                if (best >= 0)
                {
                    Evict(best);
                    s = best;
                }
                else noSlotThisFrame = true;
            }
            if (s < 0)
            {
                statOverflow++;
                Wait(l);
                return;
            }
            slotOwner[s] = l;
            l.row = s;
            l.rowValid = false;
            l.hasRow = false;
            l.version++;
            Enqueue(l);
        }

        void Wait(WrLamp l)
        {
            if (l.waiting) return;
            l.waiting = true;
            waiting.Add(l);
        }

        void Evict(int s)
        {
            var o = slotOwner[s];
            slotOwner[s] = null;
            if (o == null) return;
            if (cellLamp[o.cellSlot] == o)
            {
                cellLamp[o.cellSlot] = null;
                WriteCell(o.cellSlot);
            }
            o.row = -1;
            o.rowValid = false;
            o.hasRow = false;
        }

        void ReleaseLamp(WrLamp l)
        {
            var slot = l.row;
            if (slot >= 0 && slotOwner[slot] == l)
            {
                Evict(slot);
                freeSlots[freeCount++] = slot;
            }
            if (cellLamp[l.cellSlot] == l)
            {
                cellLamp[l.cellSlot] = null;
                WriteCell(l.cellSlot);
            }
            l.row = -1;
            l.on = false;
            l.rowValid = false;
            l.hasRow = false;
            l.queued = false;
        }

        // The cell under a lamp shows its row once it has one (unless another lit lamp shows there).
        void TakeCell(WrLamp l)
        {
            if (!l.hasRow || l.row < 0) return;
            var s = l.cellSlot;
            if (keyX[s] != l.ci || keyY[s] != l.cj) return;
            var owner = cellLamp[s];
            if (owner != l)
            {
                if (owner != null && owner.on)
                {
                    statConflicts++;
                    return;
                }
                cellLamp[s] = l;
            }
            WriteCell(s);
        }

        void Enqueue(WrLamp l)
        {
            if (l.queued) return;
            l.queued = true;
            queue.Add(l);
        }

        // ------------------------------------------------------------------------------------------------ rows: schedule, collect

        // Needs a row now: lit, holds a slot, its row not current, its chunk built.
        static bool Due(WrLamp l) => l.on && l.row >= 0 && !l.rowValid && l.chunk != null && l.chunk.alive && l.light != null;

        // Drop what no longer needs a row and order the rest nearest the player first (lamps in the job stay queued, untouched).
        void SortQueue()
        {
            var player = map.player;
            var pp = player != null ? player.position : root;
            var w = 0;
            for (var n = 0; n < queue.Count; n++)
            {
                var l = queue[n];
                if (!Due(l)) { l.queued = false; continue; }
                float dx = l.world.x - pp.x, dz = l.world.z - pp.z;
                l.distance = dx * dx + dz * dz;
                queue[w++] = l;
            }
            if (w < queue.Count) queue.RemoveRange(w, queue.Count - w);
            if (queue.Count > 1) queue.Sort(wrDistanceOrder);
        }

        // Up to max due lamps from the head of the queue into the job's inputs; returns how many.
        int Batch(int max)
        {
            var n = 0;
            var w = 0;
            for (var q = 0; q < queue.Count; q++)
            {
                var l = queue[q];
                if (n < max && Due(l) && !l.inFlight)
                {
                    Prepare(l, n++);
                    l.queued = false;
                    continue;
                }
                queue[w++] = l;
            }
            if (w < queue.Count) queue.RemoveRange(w, queue.Count - w);
            jobCount = n;
            return n;
        }

        // One row's inputs at index i. The Light's position is read again (a tool may move it); a move into another cell frees
        // the old cell.
        void Prepare(WrLamp l, int i)
        {
            var oldSlot = l.cellSlot;
            PlaceLamp(l);
            if (oldSlot != l.cellSlot && cellLamp[oldSlot] == l)
            {
                cellLamp[oldSlot] = null;
                WriteCell(oldSlot);
            }
            var cap = Mathf.Max(1f, l.light.range) + 1f;
            var radius = Mathf.Clamp(Mathf.CeilToInt((cap + .5f) / WrCellSize) + 1, 2, (WrMaxW - 1) / 2);
            cap = Mathf.Min(cap, radius * WrCellSize - 1f);
            int oi = l.ci - radius, oj = l.cj - radius;
            jobIn[i] = new WrRowIn
            {
                w = 2 * radius + 1, oi = oi, oj = oj,
                x0 = l.lx - oi * WrCellSize, z0 = l.lz - oj * WrCellSize, ly = l.ly, cap = cap
            };
            jobLamp[i] = l;
            jobSlot[i] = l.row;
            jobVersion[i] = l.version;
            jobCap[i] = cap;
            l.inFlight = true;
        }

        WallRowJob Job() => new WallRowJob
        {
            cells = snap, rayCos = rayCos, raySin = raySin, rows = jobIn,
            bakeK = bakeK, bakeF = bakeF, bakeP = bakeP, outBins = outBins, outHalves = outHalves,
            rcx = rcx, rcy = rcy, rootY = rootY
        };

        static bool UseJobs => WallRowsUseJobs && JobsUtility.JobWorkerCount > 0;

        // This frame's rows on the workers: up to WrJobRows, nearest first, collected at the next step.
        void ScheduleJob()
        {
            if (queue.Count == 0) return;
            SortQueue();
            var n = Batch(WrJobRows);
            if (n == 0) return;
            handle = Job().Schedule(n, 1);
            JobHandle.ScheduleBatchedJobs();
            inFlight = true;
            secJobs++;
        }

        // No job workers (WebGL) or WallRowsUseJobs off: the same Execute here, nearest first, until WallRowBudgetMs is spent
        // (always one row), as the prototype did.
        void RowsOnMainThread()
        {
            if (queue.Count == 0) return;
            SortQueue();
            var start = System.Diagnostics.Stopwatch.GetTimestamp();
            var budget = (long)(Mathf.Max(0f, WallRowBudgetMs) * .001 * System.Diagnostics.Stopwatch.Frequency);
            var job = Job();
            while (Batch(1) == 1)
            {
                job.Execute(0);
                TakeResult(0);
                jobCount = 0;
                if (System.Diagnostics.Stopwatch.GetTimestamp() - start >= budget) break;
            }
        }

        // Every due row now (RebuildForTools, a resume), in batches: the job completed at once, or the main-thread path.
        void RowsNow()
        {
            SortQueue();
            var jobs = UseJobs;
            var job = Job();
            for (var guard = 0; guard < WrMaxRows; guard++)
            {
                var n = Batch(WrJobRows);
                if (n == 0) break;
                if (jobs) job.Schedule(n, 1).Complete();
                else for (var i = 0; i < n; i++) job.Execute(i);
                for (var i = 0; i < n; i++) TakeResult(i);
                jobCount = 0;
            }
        }

        // The job of the last step: complete it (it had a frame on the workers) and take its rows.
        void Collect()
        {
            if (!inFlight) return;
            handle.Complete();
            inFlight = false;
            for (var i = 0; i < jobCount; i++) TakeResult(i);
            jobCount = 0;
        }

        // Row i of the job's output into its lamp's slot of the texture data, unless the lamp lost that slot or its chunk meanwhile.
        // A row whose plan changed while it ran (a door, a chunk) is shown (the best there is) and stays queued.
        void TakeResult(int i)
        {
            var l = jobLamp[i];
            jobLamp[i] = null;
            if (l == null) return;
            l.inFlight = false;
            var slot = jobSlot[i];
            if (l.row != slot || slot < 0 || slotOwner[slot] != l || l.chunk == null || !l.chunk.alive) return;
            NativeArray<ushort>.Copy(outHalves, i * WrK * 4, RowData(), slot * WrK * 4, WrK * 4);
            if (!rowDirty[slot])
            {
                rowDirty[slot] = true;
                dirtyRows.Add(slot);
            }
            ComputeVis(l, i * WrK * 4);
            l.cap = jobCap[i];
            l.hasRow = true;
            if (l.version == jobVersion[i]) l.rowValid = true;
            else if (l.on) Enqueue(l);
            if (l.on) TakeCell(l);
            secRows++;
        }

        // The row's verdict on the 5 x 5 cell centres round the lamp at 1.0 m, for the fill.
        void ComputeVis(WrLamp l, int b)
        {
            for (var dy = -2; dy <= 2; dy++)
            for (var dx = -2; dx <= 2; dx++)
            {
                var n = (dy + 2) * 5 + dx + 2;
                var cx = (l.ci + dx + .5f) * WrCellSize - l.lx;
                var cz = (l.cj + dy + .5f) * WrCellSize - l.lz;
                var dh = Mathf.Sqrt(cx * cx + cz * cz);
                if (dh < 1e-3f)
                {
                    l.vis[n] = 1f;
                    continue;
                }
                var a = Mathf.Atan2(cz, cx);
                if (a < 0f) a += 2f * Mathf.PI;
                var bin = (int)(a * (WrK / (2f * Mathf.PI)));
                if (bin >= WrK) bin = WrK - 1;
                if (bin < 0) bin = 0;
                l.vis[n] = VisAt(b + bin * 4, dh, WrFillProbeHeight, l.ly);
            }
        }

        // The shader's test (FRWallRowVis), in map-local heights; the opening's soft edge 0.03 m in total, centred on sill and head.
        float VisAt(int o, float dh, float py, float ly)
        {
            var w = outBins[o];
            var v = 1f - Smooth(w - .02f, w + .06f, dh);
            var op = outBins[o + 1];
            if (v > 0f && dh > op)
            {
                var h = ly + (py - ly) * op / dh;
                var sill = outBins[o + 3];
                var head = outBins[o + 2];
                v *= Smooth(sill - WrOpenSoftHalf, sill + WrOpenSoftHalf, h) * (1f - Smooth(head - WrOpenSoftHalf, head + WrOpenSoftHalf, h));
            }
            return v;
        }

        static float Smooth(float e0, float e1, float x)
        {
            var t = (x - e0) / (e1 - e0);
            if (t <= 0f) return 0f;
            if (t >= 1f) return 1f;
            return t * t * (3f - 2f * t);
        }

        // ------------------------------------------------------------------------------------------------ cells and fill

        void WriteCell(int s)
        {
            var l = cellLamp[s];
            var row = l != null && l.row >= 0 && l.hasRow ? l.row + 1 : 0;
            var b = cellBuilt[s];
            var r = WallRowJob.ToHalf(row);
            var g = WallRowJob.ToHalf(b ? cellFill[s] : 0f);
            var bl = WallRowJob.ToHalf(b ? cellTheme[s] : 0f);
            // A97 item 7 (the game visual line's ask A1a): 2 = built and shed (the room tone may darken a shed ceiling), 1 = built, 0 = not built.
            // Every reader tests built as alpha > 0.5 (FrontRoomsLightVis.hlsl, FrontRoomsAir.shader), so 2 reads built too.
            var a = WallRowJob.ToHalf(b ? (map.IsShed(new GridCoord(keyX[s], keyY[s])) ? 2f : 1f) : 0f);
            var data = CellData();
            var o = s * 4;
            if (data[o] == r && data[o + 1] == g && data[o + 2] == bl && data[o + 3] == a) return;
            data[o] = r;
            data[o + 1] = g;
            data[o + 2] = bl;
            data[o + 3] = a;
            cellsDirty = true;
            secCells++;
        }

        // fill(c) = clamp01(sum over lit lamps L with a row within 2 cells of c of share(L) x fall x vis(L, c) / 1.6),
        // share(L) = clamp01(intensity / base intensity). Built cells only.
        void UpdateFill()
        {
            fillStamp++;
            touchedNow.Clear();
            for (var s = 0; s < WrMaxRows; s++)
            {
                var l = slotOwner[s];
                if (l == null || !l.on || !l.hasRow || l.light == null) continue;
                var share = l.baseIntensity > 1e-4f ? Mathf.Clamp01(l.light.intensity / l.baseIntensity) : 1f;
                l.share = share;
                if (share <= 0f) continue;
                for (var dy = -2; dy <= 2; dy++)
                for (var dx = -2; dx <= 2; dx++)
                {
                    var n = (dy + 2) * 5 + dx + 2;
                    var v = l.vis[n];
                    if (v <= 0f) continue;
                    int i = l.ci + dx, j = l.cj + dy;
                    var cs = Slot(i, j);
                    if (keyX[cs] != i || keyY[cs] != j || !cellBuilt[cs]) continue;
                    if (accStamp[cs] != fillStamp)
                    {
                        accStamp[cs] = fillStamp;
                        acc[cs] = 0f;
                        touchedNow.Add(cs);
                    }
                    acc[cs] += share * WrFall[n] * v;
                }
            }
            for (var n = 0; n < touchedNow.Count; n++)
            {
                var cs = touchedNow[n];
                SetFill(cs, Mathf.Clamp01(acc[cs] / WrFillNorm));
            }
            for (var n = 0; n < touchedLast.Count; n++)
            {
                var cs = touchedLast[n];
                if (accStamp[cs] != fillStamp) SetFill(cs, 0f);
            }
            var t = touchedLast;
            touchedLast = touchedNow;
            touchedNow = t;
        }

        void SetFill(int s, float v)
        {
            var old = cellFill[s];
            if (v == old) return;
            var snapTo = (v == 0f) != (old == 0f) || (v == 1f) != (old == 1f);
            if (!snapTo && Mathf.Abs(v - old) < WrFillEpsilon) return;
            cellFill[s] = v;
            WriteCell(s);
        }

        // ------------------------------------------------------------------------------------------------ upload and globals

        void Upload()
        {
            var gpu = WrHasDevice;
            if (dirtyRows.Count > 0 || rowsFullUpload)
            {
                if (gpu)
                {
                    var canCopy = WallRowsPartialUpload && (SystemInfo.copyTextureSupport & CopyTextureSupport.Basic) != 0;
                    if (rowsFullUpload || !canCopy || dirtyRows.Count > WrStagingRows)
                    {
                        wrRowsTex.Apply(false, false);
                        haveRowData = false;
                    }
                    else
                    {
                        var src = RowData();
                        var st = wrStagingTex.GetPixelData<ushort>(0);
                        for (var n = 0; n < dirtyRows.Count; n++) NativeArray<ushort>.Copy(src, dirtyRows[n] * WrK * 4, st, n * WrK * 4, WrK * 4);
                        wrStagingTex.Apply(false, false);
                        for (var n = 0; n < dirtyRows.Count; n++) Graphics.CopyTexture(wrStagingTex, 0, 0, 0, n, WrK, 1, wrRowsTex, 0, 0, 0, dirtyRows[n]);
                        secPartial++;
                    }
                    secUploads++;
                }
                for (var n = 0; n < dirtyRows.Count; n++) rowDirty[dirtyRows[n]] = false;
                dirtyRows.Clear();
                rowsFullUpload = false;
            }
            if (cellsDirty)
            {
                if (gpu)
                {
                    wrCellsTex.Apply(false, false);
                    haveCellData = false;
                }
                cellsDirty = false;
            }
        }

        // True when both textures exist and are bound now (the switches may read 1 after this).
        bool SetGlobals(bool force)
        {
            if (wrRowsTex == null || wrCellsTex == null) return false;
            // Every step: cheap, and nothing else may have rebound them since (a scene load keeps globals; a texture remade does not).
            WrBindTables();
            if (force) wrRowsOnSet = wrToneOnSet = -1f;   // the caller writes the switches again
            return true;
        }

        // ------------------------------------------------------------------------------------------------ stats

        public string Describe()
        {
            int active = 0, kept = 0, lampCount = 0, lit = 0;
            for (var s = 0; s < WrMaxRows; s++)
            {
                var l = slotOwner[s];
                if (l == null) continue;
                if (l.on && l.hasRow) active++;
                else if (!l.on) kept++;
            }
            foreach (var rec in chunks.Values)
            {
                lampCount += rec.lamps.Count;
                for (var n = 0; n < rec.lamps.Count; n++) if (rec.lamps[n].on) lit++;
            }
            var ci = CultureInfo.InvariantCulture;
            return "wall rows: map " + map.name + " root cell " + rcx + "," + rcy + (misaligned ? " MISALIGNED" : "")
                + " | chunks " + chunks.Count + " lamps " + lampCount + " lit " + lit
                + " | rows lit " + active + " kept " + kept + " queued " + queue.Count + " free " + freeCount + " waiting " + waiting.Count
                + " | path " + (UseJobs ? "job (workers " + JobsUtility.JobWorkerCount + ")" : "main thread")
                + " | last s: " + lastRows + " rows in " + lastJobs + " jobs, main thread " + lastMainMs.ToString("0.000", ci)
                + " ms (frame max " + lastMainMax.ToString("0.000", ci) + "), row uploads " + lastUploads + " (partial " + lastPartial + "), cell texels " + lastCells
                + " | doors " + doors.Count + " changed " + statDoorChanges + " | overflow " + statOverflow + " conflicts " + statConflicts
                + " offCentre " + statOffCentre + " alias " + statAlias + " resets " + statResets + " errors " + statErrors
                + " | switches wanted rows " + (WallRowsWanted ? 1 : 0) + " tone " + (RoomToneWanted ? 1 : 0)
                + ", written rows " + wrRowsOnSet.ToString("0", ci) + " tone " + wrToneOnSet.ToString("0", ci)
                + (wrCamera != null ? ", for " + wrCamera.name + "'s renders only (rows " + (wrCameraRows ? 1 : 0) + " tone " + (wrCameraTone ? 1 : 0) + ")" : "")
                + " | fill " + WrFillText();
        }
    }
}
