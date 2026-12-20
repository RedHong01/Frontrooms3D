using UnityEngine;

/// <summary>
/// The wall cue's visual half (A + M4 + V1; Documentation/research/cue_driver/CUE_DRIVER_INTERFACE.md
/// sections 1, 2 and 5 items 11 and 14). It owns the cue array _FR_Cue and the switch _FR_CueReady that
/// FrontRooms/Surface's CueInk reads. The map's FrontRoomsWayCueDriver (the map line's file) writes the cells
/// (_FR_WayCells, _FR_WayOrigin) and the print hold (FrontRoomsPrintDriver.SetHold "cue") itself; it only
/// calls Bind and Unbind here. Nothing in this class loads anything on its own (no MonoBehaviour), so until a
/// driver calls Bind the array is never loaded and every wall shows the print exactly as before.
///
/// Call order (Documentation/research/cue_driver/CUEINK_CONTRACT_README.md):
///   1. The driver's Bind (FrontRooms3DGame.MapRunStarted): FrontRoomsCueInk.Bind(). The array loads in the
///      background; the shader shows the cue from the frame it is bound (Ready). Until then, and wherever
///      Bind returns false (WebGL, no print driver), the walls keep the plain print whatever the
///      cells say, so the driver can run its state machine everywhere (the beacon path reads the same field).
///   2. Each LateUpdate: the driver writes its cells and _FR_WayOrigin (w = 1), as it does today.
///   3. The driver's Unbind (MapRunEnded, OnDestroy): FrontRoomsCueInk.Unbind(). The array stays loaded for
///      the next run; Release() also unloads it.
/// Texel addressing is toroidal: texel (cellX &amp; 63, cellZ &amp; 63) of the map's grid cell, the origin being the
/// map root (cell (0, 0)'s corner), so 64 x 3 m = 192 m = ModuleUnits.WorldPeriod.
/// </summary>
public static class FrontRoomsCueInk
{
    /// <summary>Resources path of the cue array (FrontRoomsPrintArray.BuildCue).</summary>
    public const string DefaultCue = "Print/FR_Cue_HardEdge";
    /// <summary>_FR_WayCells is Cells x Cells texels, one per map cell.</summary>
    public const int Cells = 64;
    /// <summary>Map cell size in metres (MapGrid.CellSize).</summary>
    public const float CellSize = 3f;
    /// <summary>Cells x CellSize = 192 m = ModuleUnits.WorldPeriod: the toroidal period.</summary>
    public const float Period = Cells * CellSize;

    /// <summary>State 0: the live print exactly (the array is never sampled).</summary>
    public const int StateBaseline = 0;
    /// <summary>States 1..3: the M4 turn 30 / 60 / 90 degrees (3 = fitted = flow click 0).</summary>
    public const int StateTurned = 3;
    /// <summary>States 4..8: the V1 flow clicks 1..5 (click 6 is state 3 again).</summary>
    public const int StateMax = 8;
    /// <summary>Route directions in world axes (the map root is never rotated).</summary>
    public const int DirPlusX = 0, DirPlusZ = 1, DirMinusX = 2, DirMinusZ = 3;

    static readonly int CueId = Shader.PropertyToID("_FR_Cue");
    static readonly int ReadyId = Shader.PropertyToID("_FR_CueReady");

    /// <summary>
    /// Forged sets (C29 reopened: Red 2026-12-17, "深层再出现"不完全可信"的箭头" -> "就这么改", and "同时不可信的箭头应该不一样"): the
    /// forged turn slices F1..F8 (FrontRoomsWayCueDriver's message 2, from B2 down), a 4 x 2 sheet built like the cue's
    /// (Tools/print/ink/art_from_graphic/cue_states/cue_forged.py; FrontRoomsPrintArray's importer gives it the cue's tabs and print
    /// mips). slice = state - 1 (+4 on -u faces); F4 / F8 repeat F3 / F7 (the importer's 4 columns).
    /// </summary>
    public const string DefaultForged = "Print/FR_Cue_Forged_HardEdge";
    static readonly int ForgedId = Shader.PropertyToID("_FR_CueForged");
    static readonly int ForgedReadyId = Shader.PropertyToID("_FR_CueForgedReady");
    static Texture2DArray forged;
    static ResourceRequest forgedLoading;

    /// <summary>The forged array is bound and _FR_CueForgedReady is 1: forged cells draw from it (else the plain print).</summary>
    public static bool ForgedReady { get; private set; }

    /// <summary>
    /// T2 (Red 2026-12-19 18:24 in 关卡设计 · 第一间房与追逐信号, after the T0 film: 「做 T2」; Documentation/Course/CHASE_SIGNALS_RESEARCH.md
    /// 2.2 T2): FrontRooms/Surface draws every arrow group of a true route at the cell's continuous turn (_FR_WayTurn, written by the
    /// map's FrontRoomsWayCueDriver with _FR_WayTurnOn) from this array: slice 0 the tile without its field and motif arrows (B the
    /// field-arrow mask, A the motif-arrow mask), 1 / 2 the upper / lower field stack, 3 the motif arrow, 4 / 5 the two stacks as a
    /// forged set draws them (hollow), each over ground with its coverage in A (Tools/print/ink/art_from_graphic/cue_states/cue_t2.py;
    /// a 6 x 1 RGBA sheet the importer gives the cue's tabs in BC7 and the print mips). A forged set turns on T2 as well (Red
    /// 2026-12-19 20:3x, on the slices' cross-fade: 「这几帧是不行的，我希望它的变化是没有这种模糊帧的」). Loaded with the cue by
    /// Bind; _FR_CueT2Ready 1 once bound. Until then, or where it is missing, every cell keeps the slices.
    /// </summary>
    public const string DefaultT2 = "Print/FR_Cue_T2_HardEdge";
    static readonly int T2Id = Shader.PropertyToID("_FR_CueT2");
    static readonly int T2ReadyId = Shader.PropertyToID("_FR_CueT2Ready");
    static Texture2DArray t2;
    static ResourceRequest t2Loading;
    static bool t2UnloadWhenLoaded;

    /// <summary>The T2 array is bound and _FR_CueT2Ready is 1: true routes draw their arrows at the driver's turn.</summary>
    public static bool T2Ready { get; private set; }

    /// <summary>The T2 array once it has loaded (null before).</summary>
    public static Texture2DArray T2Array => t2;

    static Texture2DArray cue;
    static ResourceRequest loading;
    static bool wanted, unloadWhenLoaded;

    /// <summary>Between a Bind that returned true and Unbind.</summary>
    public static bool Bound => wanted;

    /// <summary>The array is bound and _FR_CueReady is 1: the shader shows what the cells say.</summary>
    public static bool Ready { get; private set; }

    /// <summary>The cue array once it has loaded (null before).</summary>
    public static Texture2DArray Array => cue;

    /// <summary>
    /// Whether the cue can show here. WebGL: no (its own track: the shader compiles CueInk out and the WebGL
    /// import tab is a 32 px stub). Phones: yes since C34 (Red 10-29): the iOS and Android tabs are 1024 px per
    /// slice (21.3 MiB once bound) and the driver keeps them turn-only (FrontRoomsWayCueDriver.TurnOnly).
    /// Everywhere it needs the print driver: the cue shares _FR_Print's sampler, and the driver holds the
    /// ambient print on K00 while cells are turned (the slices are authored on K00).
    /// </summary>
    public static bool Supported
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return false;
#else
            return FrontRoomsPrintDriver.Instance != null;
#endif
        }
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void ResetForPlay()
    {
        // Enter Play Mode without a domain reload keeps statics: start every Play unbound. Loads nothing.
        wanted = unloadWhenLoaded = false;
        loading = null;
        Ready = false;
        Shader.SetGlobalFloat(ReadyId, 0f);
        forgedLoading = null;
        ForgedReady = false;
        Shader.SetGlobalFloat(ForgedReadyId, 0f);
        t2Loading = null;
        t2UnloadWhenLoaded = false;
        T2Ready = false;
        Shader.SetGlobalFloat(T2ReadyId, 0f);
    }

    /// <summary>
    /// Forged sets: loads the forged array in the background (synchronous for tools and captures) and binds it with
    /// _FR_CueForgedReady = 1 once there. Where the cue is not supported (WebGL) it does nothing; once bound it stays bound for
    /// the run (Unbind keeps the cue's own switch only; Release drops both). The driver starts no forgery before it is ready.
    /// </summary>
    public static bool BindForged(bool synchronous = false)
    {
        if (!Supported) return false;
        if (forged == null && synchronous)
        {
            forged = Resources.Load<Texture2DArray>(DefaultForged);
            forgedLoading = null;
            if (forged == null) Debug.LogWarning("[CueInk] Resources/" + DefaultForged + " is missing; no forged sets");
        }
        if (forged != null) { SetForgedReady(true); return true; }
        if (synchronous) return false;
        if (forgedLoading == null)
        {
            forgedLoading = Resources.LoadAsync<Texture2DArray>(DefaultForged);
            if (forgedLoading == null) return false;
            forgedLoading.completed += OnForgedLoaded;
        }
        return true;
    }

    static void OnForgedLoaded(AsyncOperation op)
    {
        if (op != forgedLoading) return;
        forged = forgedLoading.asset as Texture2DArray;
        forgedLoading = null;
        if (forged == null) Debug.LogWarning("[CueInk] Resources/" + DefaultForged + " is missing; no forged sets");
        SetForgedReady(forged != null);
    }

    static void SetForgedReady(bool on)
    {
        ForgedReady = on;
        if (on) Shader.SetGlobalTexture(ForgedId, forged);
        Shader.SetGlobalFloat(ForgedReadyId, on ? 1f : 0f);
    }

    /// <summary>
    /// Starts the cue for a run: loads the array (in the background unless synchronous; tools and captures
    /// pass true) and binds it with _FR_CueReady = 1 once it is there. Returns false where the cue is not
    /// supported or the array is missing; the walls then stay on the plain print.
    /// </summary>
    public static bool Bind(bool synchronous = false)
    {
        wanted = Supported;
        unloadWhenLoaded = false;
        if (!wanted) { SetReady(false); return false; }
        LoadT2(synchronous);
        if (cue == null && synchronous)
        {
            cue = Resources.Load<Texture2DArray>(DefaultCue);
            loading = null;
            if (cue == null) Debug.LogWarning("[CueInk] Resources/" + DefaultCue + " is missing; cue off");
        }
        if (cue != null) { SetReady(true); return true; }
        if (synchronous) { wanted = false; return false; }
        if (loading == null)
        {
            loading = Resources.LoadAsync<Texture2DArray>(DefaultCue);
            if (loading == null) { wanted = false; return false; }
            loading.completed += OnLoaded;
        }
        return true;
    }

    static void OnLoaded(AsyncOperation op)
    {
        if (op != loading) return;
        cue = loading.asset as Texture2DArray;
        loading = null;
        if (cue == null) { Debug.LogWarning("[CueInk] Resources/" + DefaultCue + " is missing; cue off"); wanted = false; }
        if (unloadWhenLoaded) { unloadWhenLoaded = false; Release(); return; }
        SetReady(wanted && cue != null);
    }

    /// <summary>Stops the cue: _FR_CueReady = 0 (every wall back on the plain print). The array stays loaded.</summary>
    public static void Unbind()
    {
        wanted = false;
        SetReady(false);
    }

    /// <summary>Unbind, then unloads the array (after the load, if one is still running).</summary>
    public static void Release()
    {
        Unbind();
        SetForgedReady(false);
        if (forged != null && forgedLoading == null) { Resources.UnloadAsset(forged); forged = null; }
        if (t2Loading != null) t2UnloadWhenLoaded = true;
        else if (t2 != null) { Resources.UnloadAsset(t2); t2 = null; }
        if (loading != null) { unloadWhenLoaded = true; return; }
        if (cue == null) return;
        Resources.UnloadAsset(cue);
        cue = null;
    }

    static void SetReady(bool on)
    {
        Ready = on;
        if (on) Shader.SetGlobalTexture(CueId, cue);
        // the forged slot always holds a valid array (FrontRooms/Surface taps it beside _FR_Cue and keeps one): the cue's own until
        // the forged array is bound (_FR_CueForgedReady 0 keeps forged cells on the plain print meanwhile)
        if (on && !ForgedReady) Shader.SetGlobalTexture(ForgedId, cue);
        Shader.SetGlobalFloat(ReadyId, on ? 1f : 0f);
        // T2 follows the cue: on once both are here (the T2 slot holds the cue's array until then, so it is never unbound)
        if (on && t2 == null) Shader.SetGlobalTexture(T2Id, cue);
        SetT2Ready(on && t2 != null);
    }

    // T2: loads the glyph array beside the cue (synchronous for tools and captures); a missing array leaves the T0 slices.
    static void LoadT2(bool synchronous)
    {
        t2UnloadWhenLoaded = false;
        if (t2 != null) return;
        if (synchronous)
        {
            t2 = Resources.Load<Texture2DArray>(DefaultT2);
            t2Loading = null;
            if (t2 == null) Debug.LogWarning("[CueInk] Resources/" + DefaultT2 + " is missing; T2 off (the T0 slices stay)");
            return;
        }
        if (t2Loading != null) return;
        t2Loading = Resources.LoadAsync<Texture2DArray>(DefaultT2);
        if (t2Loading != null) t2Loading.completed += OnT2Loaded;
    }

    static void OnT2Loaded(AsyncOperation op)
    {
        if (op != t2Loading) return;
        t2 = t2Loading.asset as Texture2DArray;
        t2Loading = null;
        if (t2 == null) Debug.LogWarning("[CueInk] Resources/" + DefaultT2 + " is missing; T2 off (the T0 slices stay)");
        if (t2UnloadWhenLoaded)
        {
            t2UnloadWhenLoaded = false;
            if (t2 != null) { Resources.UnloadAsset(t2); t2 = null; }
            return;
        }
        SetT2Ready(Ready && t2 != null);
    }

    static void SetT2Ready(bool on)
    {
        T2Ready = on;
        if (on) Shader.SetGlobalTexture(T2Id, t2);
        Shader.SetGlobalFloat(T2ReadyId, on ? 1f : 0f);
    }

    /// <summary>Index into a Cells x Cells Color32 array (rows bottom-up) for a map grid cell, toroidally.</summary>
    public static int TexelIndex(int cellX, int cellZ) => (cellZ & (Cells - 1)) * Cells + (cellX & (Cells - 1));

    /// <summary>
    /// One texel of _FR_WayCells: R from-state, G to-state (0..8), B cross-fade from -> to (0..1), A route dir +
    /// 4 x message (flow = message 1 FLOW; message 0 keeps the plain print whatever the states say).
    /// </summary>
    public static Color32 Encode(int fromState, int toState, float crossFade, int dir, bool flow)
    {
        return new Color32((byte)Mathf.Clamp(fromState, 0, StateMax), (byte)Mathf.Clamp(toState, 0, StateMax),
            (byte)Mathf.RoundToInt(Mathf.Clamp01(crossFade) * 255f), (byte)((dir & 3) + (flow ? 4 : 0)));
    }
}
