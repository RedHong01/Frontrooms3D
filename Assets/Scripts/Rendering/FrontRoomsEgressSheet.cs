using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;

/// <summary>
/// The EGRESS live sheet for a lost player (Red, 2026-11-12 21:26:16: "C+D"; research/interaction/wayfinding/20_design.md
/// section 8, the build contract for C). When the lost watch (FrontRoomsLostWatch, stage 2) asks for help, the level design
/// line chooses a wall in the room the player is about to enter and calls Hang with the map round it: the cells and their
/// edges, the calm route from the sheet's own spot, the goal. This draws A.12's evacuation plan of that place ONCE
/// (FrontRoomsEgressSheetDraw: poche walls, doors with their swings, the 6 m grid, the north arrow, YOU ARE HERE in safety
/// red, the dashed red route to the EXIT or the security desk, or to a MATCH LINE where it leaves the sheet; A.12's legend,
/// alarm block and title block from the words A.12's generator pre-rendered, Prop_EvacPlan_Live_Words), hangs it in the
/// Q16 kit (Kit_EvacPlacard + its lens, not on WebGL) with FrontRoomsPlacardGlow on the given cell, and gives it a READ
/// transcript made with it (DRAFT direction words, the narrative line's to replace: FrontRoomsEgressSheetDraw.Draft*).
///
/// Inert unless called: a hung sheet listens to one thing only, FrontRoomsWorldText.Applied (below). The caller parents the
/// returned root where it should live (the wall's chunk root: it goes with its chunk, as the landing copies do) and destroys
/// it when the chunk drops, a rebuild loses the wall, or the sheet moves (YOU ARE HERE is the sheet's own spot, so a move
/// draws it again). A snapshot of the map: never redrawn for it while it hangs (a later revisit shift may make it wrong; it
/// stays as drawn).
///
/// v2 after the 12-06 playtest (20_design.md section 10 item 3; Red 2026-12-09, chat 墙纸箭头引导机制: "全部按推荐"):
/// - The words follow the game's language, as A62 asks of world text (12-06: English under the 简体中文 UI). The print takes
///   the language's copy of the word atlas when FrontRoomsWorldText lists one (LoadAtlas; 平面视觉 draws the nine copies, A.12),
///   else English; the READ text's composed lines take the language's rows for their whole-clause templates (Say), else
///   English whole. When the language changes while it hangs, the sheet draws itself again from the same Input in the new
///   one (OnLanguage), as the landing copies follow it; the old print stays up until the new one is uploaded, so Ready never
///   drops. Desktop and handhelds: WebGL is English only (its own track), so it never redraws there.
/// - The reader's forward is up (section 8 item 3): the drawing turns the plan to wallDir, the reader's facing, as it always did.
/// - Input.endsAtKeyDoor: the level line ends the route at a key door, which the sheet marks in place of a lone MATCH LINE.
///
/// The print, per platform (one code path, sized per tier): desktop (and any device that samples BC1) 4096 x 2048 BC1 sRGB,
/// the landing print's texel grid, about 5.3 MiB with mips, plus the glow at 2048 x 1024 BC1 (1.3 MiB); a handheld without
/// BC1 2048 x 1024 RGBA32 sRGB (10.7 MiB) and glow 1024 x 512 (2.7 MiB); WebGL (its own track) 1024 x 512 RGBA32, the
/// landing's WebGL size (2.7 + 0.7 MiB): the landing's RenderTexture exists only because WebGL cannot copy compressed
/// blocks, and this print is drawn on the CPU, so it uploads straight into an sRGB texture with the same mips. The drawing
/// runs on a worker thread; on WebGL (no threads there) it runs from Update in short steps, SliceBudgetMs of them a frame,
/// and the upload has a frame of its own. The frame stays hidden until its print is uploaded (Ready): normally the next
/// frame or two, on WebGL a few more. Mips in linear light, trilinear, aniso 16, clamp: as the landing print. Nothing per
/// frame after Ready. The word atlas is loaded at the first Hang in a language and kept (CachedAtlas); on WebGL the
/// drawing's arrays go back to a pool after the upload for the next sheet (FrontRoomsEgressSheetDraw.PoolSets), so a later
/// hang's frame holds little more than the kit.
/// </summary>
[AddComponentMenu("")]
[DisallowMultipleComponent]
public sealed class FrontRoomsEgressSheet : MonoBehaviour
{
    // ================================================================ the call (level design fills it; we only read it)
    public enum GoalKind : byte { None = 0, Exit = 1, Station = 2 }

    /// <summary>Side.door bits (Door edges only), in MAP terms so both cells' copies agree: the hinge at the edge's high end
    /// (the north jamb of an east edge, the east jamb of a north edge; else the low end, south / west).</summary>
    public const byte DoorHingeHigh = 1;
    /// <summary>The leaf opens into the high cell: the east cell of an east edge, the north cell of a north edge (else west / south).</summary>
    public const byte DoorSwingHigh = 2;
    /// <summary>Cell.flags: draw this cell (else it is left blank, "the area beyond is left blank").</summary>
    public const byte CellShown = 1;

    /// <summary>One edge of a cell, as map.EffectiveEdge returns it, with what the plan needs for a door or an arch.</summary>
    [System.Serializable]
    public struct Side
    {
        public EdgeKind kind;
        /// <summary>Door only: DoorHingeHigh | DoorSwingHigh.</summary>
        public byte door;
        /// <summary>Arch only, optional: the opening's centre and width in metres from the edge's west / south end
        /// (FrontRoomsMapWorld.ArchOpening's out values); width 0 draws it centred, 1.4 m.</summary>
        public float at, width;
    }

    [System.Serializable]
    public struct Cell
    {
        /// <summary>CellShown, or 0 (not built, not generated, or reserved and not the EXIT stair).</summary>
        public byte flags;
        public Side east, north, west, south;
    }

    public struct Input
    {
        /// <summary>The window (WindowFor): its south-west cell and size in map cells.</summary>
        public GridCoord min;
        public int width, height;
        /// <summary>width * height cells, index (x - min.x) + (y - min.y) * width.</summary>
        public Cell[] cells;
        /// <summary>The cell the reader stands in, in front of the wall.</summary>
        public GridCoord sheetCell;
        /// <summary>The wall's side of sheetCell: 0 E, 1 N, 2 W, 3 S (FrontRoomsWayfinding.DirX / DirY); the reader faces it.</summary>
        public int wallDir;
        /// <summary>The frame's centre along the wall from the edge's middle, metres, + = the reader's right.</summary>
        public float along;
        /// <summary>The frame's world pose: origin its wall-face centre, +Z out of the wall into sheetCell (as FrontRoomsPlacard.Spot).</summary>
        public Vector3 position;
        public Quaternion rotation;
        /// <summary>The cell whose lamp gates the glow (normally sheetCell).</summary>
        public GridCoord glowCell;
        /// <summary>sheetCell first, then each next cell of the CALM route (4-neighbours) up to the goal cell, or up to and
        /// including the first cell outside the window (the MATCH LINE goes there), or up to and including the cell beyond a
        /// key door (endsAtKeyDoor).</summary>
        public GridCoord[] route;
        public int routeCount;
        /// <summary>
        /// 20_design.md section 10 item 3 (Red 2026-12-09 "全部按推荐"): YOU ARE HERE and the goal sit inside the window; when the
        /// goal cannot, the level line stops the route at the next key door on it and sets this. The route's last step
        /// (route[routeCount - 2] to route[routeCount - 1]) crosses that door, every cell before it inside the window (the
        /// cell beyond may be outside it). The sheet draws the door in safety red with its swing, glowing, stops the route short
        /// of it and draws no MATCH LINE; the READ text says "DOOR MARKED IN RED". A last step that is not a door (or is the EXIT
        /// door) is drawn as if this were false, and logged. False: the route ends at the goal or at a MATCH LINE, as before.
        /// </summary>
        public bool endsAtKeyDoor;
        /// <summary>Exit: N (FrontRoomsExitPlanner.FrontOf(exit)); Station: the route target (the TV cell).</summary>
        public GoalKind goal;
        public GridCoord goalCell;
        /// <summary>Exit: map.ExitCell; exitStair: the walkable stair (X and X + 1 north, map.InExitArea).</summary>
        public GridCoord exitCell;
        public bool exitStair;
        /// <summary>The padlock on the EXIT door (map.ExitLocked).</summary>
        public bool exitLocked;
        /// <summary>The run's floor: 1 = LEVEL 0, 2 = LEVEL B1 ... 11 and deeper = LEVEL B10+ (FrontRooms3DGame.FloorLabel).</summary>
        public int floor;
        /// <summary>The landing's rule, map.FloorHasStation && map.ExitLocked: the legend's SECURITY DESK row, alarm line 4.</summary>
        public bool stationFloor;
        /// <summary>SHEET A-sheet and SEE SHEET A-matchSheet; 0 = ours (this floor's count from A-4; the match is the next).</summary>
        public int sheet, matchSheet;
    }

    /// <summary>The window to fill for a sheet (map cells), centred on the reader's cell: across cells left-right and deep cells
    /// forward-back as the reader faces wallDir. 15 x 9 (45 x 27 m) fills A.12's plan area at 1/16" = 1'-0"; 9 x 9 is drawn centred.</summary>
    public static RectInt WindowFor(GridCoord sheetCell, int wallDir, int across = 15, int deep = 9)
    {
        var d = ((wallDir % 4) + 4) % 4;
        var w = d == 1 || d == 3 ? across : deep;
        var h = d == 1 || d == 3 ? deep : across;
        return new RectInt(sheetCell.x - w / 2, sheetCell.y - h / 2, w, h);
    }

    /// <summary>The component on a root Hang returned (null for anything else).</summary>
    public static FrontRoomsEgressSheet Of(GameObject root) => root != null ? root.GetComponent<FrontRoomsEgressSheet>() : null;

    // ================================================================ assets (ours; another language: a copy of each under WorldText/<code>/)
    public const string ObjectName = "EGRESS live sheet";
    public const string WordsPath = "Surfaces/Textures/Prop_EvacPlan_Live_Words";
    public const string SwatchPath = "Surfaces/Textures/Prop_EvacPlan_Live_Swatch";
    public const string LayoutPath = "Surfaces/Textures/Prop_EvacPlan_Live_Layout";

#if (UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW
    static readonly bool SpawnLens = false;
    static readonly bool WebGLTrack = true;
#else
    static readonly bool SpawnLens = true;
    static readonly bool WebGLTrack = false;
#endif

    /// <summary>Tools and tests only: force the print's tier (0: 4096, 1: 2048, 2: 1024) and BC1 (1 on, 0 off); -1 = the platform's own.</summary>
    public static int ForceTier = -1, ForceBc1 = -1;

    /// <summary>
    /// WebGL only: milliseconds of drawing a frame. The print is drawn over as many frames as that takes (a frame runs steps
    /// until this much is spent, so it costs about this and one step more; the longest step is a fraction of a millisecond in
    /// .NET, up to 3.5 ms in the Editor's Mono), then uploaded in a frame of its own; Ready after both. Tools may change it.
    /// </summary>
    public static float SliceBudgetMs = 4f;

    /// <summary>
    /// The frame's outside size in metres (width, height): Kit_EvacPlacard as on every evacuation placard
    /// (FrontRoomsPlacard.FrameSize). The hung root carries NO collider (the frame and its lens are spawned without
    /// colliders; READ finds the sheet through the inspect registry after the physics ray, as every placard), so a
    /// caller's rays to the frame's points meet only the wall behind it.
    /// </summary>
    public static Vector2 FrameSize => FrontRoomsPlacard.FrameSize;

    /// <summary>Why the last Hang returned null (null after a Hang that hung), for the caller's log; then try the next wall.</summary>
    public static string LastRefusal { get; private set; }

    // ================================================================ state
    static int serial;
    FrontRoomsMapWorld map;
    // One drawing, made on a worker (or in WebGL's steps) into its own job and taken by Update. A newer drawing (the language
    // changed) replaces the job; an older one still running finishes into its own and is dropped with it.
    sealed class Job
    {
        public FrontRoomsEgressSheetDraw.Result made;
        public volatile string failed;
        public volatile bool done;
    }
    Job job;
    bool cancelled;
    float startedAt;
    Texture2D printTex, glow;
    FrontRoomsEgressSheetDraw slices;   // WebGL: the drawing, run in steps from Update
    FrontRoomsEgressSheetDraw lease;    // WebGL: the same drawing until its arrays go back to the pool (ReleaseArrays)
    // The call, kept to draw the sheet again in another language (OnLanguage): its input, tier and format, the language drawn in
    bool hung;
    Input input;
    int tier;
    bool bc1;
    string drawnIn;

    /// <summary>The kit (inactive until Ready), its lens (not on WebGL), its glow driver.</summary>
    public GameObject Frame { get; private set; }
    public GameObject Lens { get; private set; }
    public FrontRoomsPlacardGlow Glow { get; private set; }
    /// <summary>The print is drawn, uploaded and shown.</summary>
    public bool Ready { get; private set; }
    /// <summary>The READ transcript's id (FrontRoomsInspectCatalog.SetTranscript), removed when the sheet goes.</summary>
    public string TranscriptId { get; private set; }
    /// <summary>How it was made: "bc1 4096", "rgba 2048", "rgba 1024 (webgl)"; null until Ready.</summary>
    public string PrintMode { get; private set; }
    public int Sheet { get; private set; }
    public int MatchSheet { get; private set; }
    /// <summary>Milliseconds: drawing (worker), uploading (main thread); bytes of the print and glow with mips.</summary>
    public float DrawMs { get; private set; }
    public float UploadMs { get; private set; }
    public int PrintBytes { get; private set; }
    public int GlowBytes { get; private set; }
    /// <summary>WebGL: the frames the drawing took (the upload's frame not counted), its steps, its longest frame (ms).</summary>
    public int SliceFrames { get; private set; }
    public int SliceSteps { get; private set; }
    public float SliceMaxMs { get; private set; }
    public Texture2D Print => printTex;
    public Texture2D GlowMask => glow;
    /// <summary>The drawing's own notes (layout, scale, labels), for tools.</summary>
    public string Log { get; private set; }
    public string[] Transcript { get; private set; }

    // ================================================================ the entry
    /// <summary>
    /// Hang one live sheet; returns its root (a child of parent, or of the map with none), or null when the input is unusable
    /// (logged). The frame shows once its print is ready (Ready); treat it as unseen until then.
    /// </summary>
    public static GameObject Hang(FrontRoomsMapWorld map, FrontRoomsMapHunter relay, Input input, Transform parent)
    {
        string why;
        LastRefusal = null;
        var plan = ToPlan(input, out why);
        if (plan == null)
        {
            LastRefusal = "input unusable (" + why + ")";
            Debug.LogWarning("[Placard] live sheet: input unusable (" + why + "); none hung");
            return null;
        }
        var atlas = CachedAtlas(out why);
        if (atlas == null)
        {
            LastRefusal = why;
            Debug.LogWarning("[Placard] live sheet: " + why + "; none hung");
            return null;
        }
        var root = new GameObject(ObjectName);
        root.transform.SetParent(parent != null ? parent : map != null ? map.transform : null, false);
        var sheet = root.AddComponent<FrontRoomsEgressSheet>();
        if (!sheet.Place(map, relay, input))
        {
            LastRefusal = FrontRoomsPlacard.KitName + " missing";
            if (Application.isPlaying) Destroy(root); else DestroyImmediate(root);
            return null;
        }
        // the print: BC1 at the landing print's size where the device samples it, else RGBA at the tier's size
        var tier = 0;
        var bc1 = false;
        if (WebGLTrack) tier = 2;
        else if (SystemInfo.SupportsTextureFormat(TextureFormat.DXT1)) bc1 = true;
        else tier = FrontRoomsHandheld.Active ? 1 : 0;
        if (ForceTier >= 0) tier = Mathf.Min(2, ForceTier);
        if (ForceBc1 >= 0) bc1 = ForceBc1 == 1 && !WebGLTrack && SystemInfo.SupportsTextureFormat(TextureFormat.DXT1);
        sheet.input = input;
        sheet.tier = tier;
        sheet.bc1 = bc1;
        sheet.drawnIn = LanguageNow();
        sheet.hung = true;
        sheet.startedAt = Time.realtimeSinceStartup;
        sheet.Draw(plan, atlas);
        return root;
    }

    // A drawing of the plan with the atlas into a new job: on a worker, or on WebGL (no threads) from Update in steps (Slice),
    // into the pool's arrays or ones its first step makes.
    void Draw(FrontRoomsEgressSheetDraw.Plan plan, FrontRoomsEgressSheetDraw.Atlas atlas)
    {
        var j = job = new Job();
        if (WebGLTrack)
        {
            try { slices = lease = FrontRoomsEgressSheetDraw.Begin(plan, atlas, tier, bc1); }
            catch (System.Exception e) { j.failed = e.GetType().Name + ": " + e.Message; j.done = true; }
        }
        else
        {
            var t = tier;
            var b = bc1;
            System.Threading.ThreadPool.QueueUserWorkItem(_ => Run(j, plan, atlas, t, b));
        }
    }

    // Worker: plain C# only, into its own job.
    static void Run(Job j, FrontRoomsEgressSheetDraw.Plan plan, FrontRoomsEgressSheetDraw.Atlas atlas, int tier, bool bc1)
    {
        try { j.made = FrontRoomsEgressSheetDraw.Build(plan, atlas, tier, bc1); }
        catch (System.Exception e) { j.failed = e.GetType().Name + ": " + e.Message; }
        finally { j.done = true; }
    }

    void Update()
    {
        if (slices != null) { Slice(); return; }
        var j = job;
        if (cancelled || j == null || !j.done) return;
        job = null;
        // WebGL: once uploaded (or failed) the drawing's arrays go back to the pool, whatever Upload did
        try { Upload(j); }
        finally { ReleaseArrays(); }
    }

    // ================================================================ the language (A62; 20_design.md section 10 item 3)
    // A hung sheet follows the game's language as the landing copies do (FrontRoomsLandingPlacard.OnWorldTextApplied): desktop
    // and handhelds only, since WebGL is English only (its own track) and never subscribes.
    void OnEnable()
    {
        if (WebGLTrack) return;
        FrontRoomsWorldText.Applied += OnLanguage;
        // back from inactive: the language may have changed meanwhile
        if (hung) OnLanguage();
    }

    void OnDisable()
    {
        if (!WebGLTrack) FrontRoomsWorldText.Applied -= OnLanguage;
    }

    // FrontRoomsWorldText.Applied: the world text has followed a new language. Draw this sheet again from its Input in it (the
    // language's atlas and rows), the old print up until the new one is uploaded, so Ready never drops and the level line's
    // seen test never sees it go; nothing when it was drawn in the language on screen. One drawing per change of language, a
    // prop's texture swapped once: nothing flashes. A redraw that cannot be made leaves the sheet as drawn.
    void OnLanguage()
    {
        try
        {
            if (!hung || cancelled) return;
            var now = LanguageNow();
            if (now == drawnIn) return;
            string why;
            var plan = ToPlan(input, out why);
            var atlas = plan != null ? CachedAtlas(out why) : null;
            if (atlas == null)
            {
                Debug.LogWarning("[Placard] live sheet A-" + Sheet + ": not drawn again in " + now + " (" + why + "); it stays as drawn");
                return;
            }
            drawnIn = now;
            startedAt = Time.realtimeSinceStartup;
            Draw(plan, atlas);
        }
        catch (System.Exception e)
        {
            // never break the other listeners of Applied
            Debug.LogException(e);
        }
    }

    // The language the words follow: the world text's (the atlas: its copy, or English with none) and the game's (the rows).
    static string LanguageNow() => FrontRoomsWorldText.AppliedCode + "/" + FrontRoomsWorldText.CurrentCode;

    void ReleaseArrays()
    {
        if (lease == null) return;
        lease.Release();
        lease = null;
    }

    // WebGL: steps of the drawing until SliceBudgetMs is spent (at least one a frame); once the last is done, Update uploads
    // the print the next frame (a frame of its own). Nothing is allocated here but the one log line at the end.
    void Slice()
    {
        var j = job;
        if (cancelled || j == null) { slices = null; return; }
        var clock = System.Diagnostics.Stopwatch.GetTimestamp();
        var budget = (long)(SliceBudgetMs * 0.001 * System.Diagnostics.Stopwatch.Frequency);
        var complete = false;
        try
        {
            do
            {
                complete = slices.Step();
                SliceSteps++;
            }
            while (!complete && System.Diagnostics.Stopwatch.GetTimestamp() - clock < budget);
        }
        catch (System.Exception e)
        {
            j.failed = e.GetType().Name + ": " + e.Message;
            complete = true;
        }
        var ms = (float)((System.Diagnostics.Stopwatch.GetTimestamp() - clock) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
        SliceFrames++;
        if (ms > SliceMaxMs) SliceMaxMs = ms;
        if (!complete) return;
        if (j.failed == null)
        {
            j.made = slices.Built;
            Debug.Log("[Placard] live sheet (webgl): drawn in " + SliceSteps + " steps over " + SliceFrames + " frames, at most "
                      + SliceMaxMs.ToString("F1") + " ms a frame (budget " + SliceBudgetMs.ToString("F1") + " ms); the upload next frame");
        }
        slices = null;
        j.done = true;
    }

    // Main thread: the textures from a drawing, bound to the kit's material instance; the READ entry; the frame shown. A redraw
    // (OnLanguage, after Ready) swaps in its print and glow, then lets the old ones go, and gives the same READ entry its new
    // lines; one that fails leaves the sheet as it was drawn.
    void Upload(Job j)
    {
        var redraw = Ready;
        if (j.failed != null || j.made == null)
        {
            if (redraw) { Debug.LogWarning("[Placard] live sheet A-" + Sheet + ": drawing it again failed (" + j.failed + "); it stays as drawn"); return; }
            Debug.LogWarning("[Placard] live sheet: drawing failed (" + j.failed + "); the frame stays hidden");
            cancelled = true;
            return;
        }
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var r = j.made;
        j.made = null;
        var printFormat = r.bc1 ? GraphicsFormat.RGBA_DXT1_SRGB : GraphicsFormat.R8G8B8A8_SRGB;
        var glowFormat = r.bc1 ? GraphicsFormat.RGBA_DXT1_UNorm : GraphicsFormat.R8G8B8A8_UNorm;
        var newPrint = MakeTexture(r.print, r.printOffsets, r.width, r.height, r.mips, printFormat, "EGRESS live print A-" + r.sheet);
        var newGlow = MakeTexture(r.glow, r.glowOffsets, r.glowWidth, r.glowHeight, r.glowMips, glowFormat, "EGRESS live glow A-" + r.sheet);
        if (newPrint == null || newGlow == null)
        {
            DestroyTexture(newPrint);
            DestroyTexture(newGlow);
            if (redraw) { Debug.LogWarning("[Placard] live sheet A-" + Sheet + ": no " + printFormat + " texture to draw it again; it stays as drawn"); return; }
            Debug.LogWarning("[Placard] live sheet: no " + printFormat + " texture; the frame stays hidden");
            cancelled = true;
            return;
        }
        var oldPrint = printTex;
        var oldGlow = glow;
        printTex = newPrint;
        glow = newGlow;
        if (Glow != null && Glow.Instance != null)
        {
            Glow.Instance.SetTexture("_BaseMap", printTex);
            Glow.Instance.SetTexture("_EmissionMap", glow);
        }
        // a redraw's old print and glow, now bound nowhere (none before the first upload)
        DestroyTexture(oldPrint);
        DestroyTexture(oldGlow);
        Sheet = r.sheet;
        MatchSheet = r.matchSheet;
        Transcript = r.transcript;
        Log = r.log;
        PrintBytes = r.print.Length;
        GlowBytes = r.glow.Length;
        DrawMs = (float)(r.msRaster + r.msMips + r.msEncode);
        PrintMode = (r.bc1 ? "bc1 " : "rgba ") + r.width + (WebGLTrack ? " (webgl)" : "");
        if (redraw)
        {
            // the same READ entry, its lines in the new language (the regions do not change with the language)
            FrontRoomsInspectCatalog.SetTranscript(TranscriptId, r.transcript);
        }
        else
        {
            // READ: this sheet's transcript and regions (the landing's: plan, legend, alarm, title block)
            TranscriptId = "placard_live_" + (++serial);
            FrontRoomsInspectCatalog.SetTranscript(TranscriptId, r.transcript);
            var inspectable = Frame != null ? Frame.GetComponent<FrontRoomsInspectable>() : null;
            if (inspectable != null && inspectable.Def != null)
            {
                var def = inspectable.Def.Clone();
                def.transcript = TranscriptId;
                def.regions = Regions(r.regions);
                inspectable.Configure(inspectable.Kit, def, FrontRoomsKitLibrary.GetInfo(FrontRoomsPlacard.KitName));
            }
            if (Frame != null) Frame.SetActive(true);
            if (Lens != null) Lens.SetActive(true);
            Ready = true;
        }
        UploadMs = (float)watch.Elapsed.TotalMilliseconds;
        Debug.Log("[Placard] live sheet A-" + r.sheet + (redraw ? " drawn again in " + drawnIn + ": " : " hung: ") + PrintMode + ", print " + (PrintBytes / 1048576f).ToString("F2") + " MiB, glow "
                  + (GlowBytes / 1048576f).ToString("F2") + " MiB, drawn in " + DrawMs.ToString("F0") + " ms, uploaded in " + UploadMs.ToString("F1")
                  + " ms, ready " + ((Time.realtimeSinceStartup - startedAt) * 1000f).ToString("F0") + " ms after the call; " + r.scaleNote
                  + ", match " + r.matchSide);
    }

    static Texture2D MakeTexture(byte[] data, int[] offsets, int w, int h, int mips, GraphicsFormat format, string name)
    {
        Texture2D t;
        try
        {
            t = new Texture2D(w, h, format, mips, TextureCreationFlags.MipChain | TextureCreationFlags.DontInitializePixels)
            {
                name = name,
                filterMode = FilterMode.Trilinear,
                anisoLevel = 16,
                wrapMode = TextureWrapMode.Clamp,
                mipMapBias = 0f,
                hideFlags = HideFlags.DontSave,
            };
        }
        catch (System.Exception e)
        {
            Debug.LogWarning("[Placard] live sheet: " + format + " " + w + " x " + h + ": " + e.Message);
            return null;
        }
        for (var m = 0; m < mips && m < offsets.Length; m++) t.SetPixelData(data, m, offsets[m]);
        // on the GPU only from here (no CPU copy kept)
        t.Apply(false, true);
        return t;
    }

    static InspectDef.Region[] Regions(float[] r)
    {
        var ids = FrontRoomsLandingPlacardSheets.RegionIds;
        var regions = new InspectDef.Region[ids.Length];
        for (var i = 0; i < ids.Length; i++)
        {
            var k = i * 5;
            regions[i] = new InspectDef.Region { id = ids[i], rect = new[] { r[k], r[k + 1], r[k + 2], r[k + 3] }, capMm = r[k + 4] };
        }
        return regions;
    }

    // The kit at the pose, its lens (not on WebGL), shadows off, the glow bound on the given cell; hidden until Ready.
    bool Place(FrontRoomsMapWorld world, FrontRoomsMapHunter relay, Input input)
    {
        map = world;
        Frame = FrontRoomsKitLibrary.Spawn(FrontRoomsPlacard.KitName, transform, Vector3.zero, Quaternion.identity, null, false, "evacuation placard (live)");
        if (Frame == null)
        {
            Debug.LogWarning("[Placard] " + FrontRoomsPlacard.KitName + " is missing; no live sheet");
            return false;
        }
        Frame.transform.SetPositionAndRotation(input.position, input.rotation);
        var renderers = new List<Renderer>(Frame.GetComponentsInChildren<Renderer>(true));
        if (SpawnLens)
        {
            Lens = FrontRoomsKitLibrary.Spawn(FrontRoomsPlacard.LensKitName, transform, Vector3.zero, Quaternion.identity, null, false, "evacuation placard lens (live)");
            if (Lens != null) Lens.transform.SetPositionAndRotation(input.position, input.rotation);
        }
        foreach (var r in GetComponentsInChildren<Renderer>(true))
        {
            r.shadowCastingMode = ShadowCastingMode.Off;
            r.receiveShadows = true;
        }
        Glow = Frame.AddComponent<FrontRoomsPlacardGlow>();
        Glow.Bind(world, relay, input.glowCell, renderers);
        Frame.SetActive(false);
        if (Lens != null) Lens.SetActive(false);
        return true;
    }

    void OnDestroy()
    {
        // the worker, if still drawing, finishes into its own job, which nothing holds now; WebGL's steps stop where they are
        // (their arrays go back to the pool for the next sheet)
        cancelled = true;
        hung = false;
        slices = null;
        job = null;
        ReleaseArrays();
        if (!string.IsNullOrEmpty(TranscriptId)) FrontRoomsInspectCatalog.SetTranscript(TranscriptId, null);
        if (Glow != null && Glow.Instance != null)
        {
            Glow.Instance.SetTexture("_BaseMap", null);
            Glow.Instance.SetTexture("_EmissionMap", null);
        }
        DestroyTexture(printTex);
        DestroyTexture(glow);
        printTex = glow = null;
    }

    static void DestroyTexture(Texture t)
    {
        if (t == null) return;
        if (Application.isPlaying) Destroy(t);
        else DestroyImmediate(t);
    }

    // ================================================================ input -> the drawing's plain plan
    static FrontRoomsEgressSheetDraw.Plan ToPlan(Input input, out string why)
    {
        why = null;
        if (input.width <= 0 || input.height <= 0 || input.width > 64 || input.height > 64) { why = "window " + input.width + " x " + input.height; return null; }
        var n = input.width * input.height;
        if (input.cells == null || input.cells.Length < n) { why = "cells " + (input.cells == null ? "null" : input.cells.Length.ToString()) + " for " + n; return null; }
        if (input.wallDir < 0 || input.wallDir > 3) { why = "wallDir " + input.wallDir; return null; }
        var count = input.route != null ? Mathf.Clamp(input.routeCount, 0, input.route.Length) : 0;
        var plan = new FrontRoomsEgressSheetDraw.Plan
        {
            minX = input.min.x, minY = input.min.y, width = input.width, height = input.height,
            shown = new byte[n], kind = new byte[n * 4], door = new byte[n * 4], at = new float[n * 4], span = new float[n * 4],
            sheetX = input.sheetCell.x, sheetY = input.sheetCell.y, wallDir = input.wallDir, along = input.along,
            routeX = new int[count], routeY = new int[count], routeCount = count,
            goal = (int)input.goal, goalX = input.goalCell.x, goalY = input.goalCell.y, exitX = input.exitCell.x, exitY = input.exitCell.y,
            exitStair = input.exitStair, exitLocked = input.exitLocked, floor = Mathf.Max(1, input.floor), stationFloor = input.stationFloor,
            sheet = input.sheet, matchSheet = input.matchSheet, keyDoorEnd = input.endsAtKeyDoor, say = Say(),
        };
        for (var i = 0; i < n; i++)
        {
            var c = input.cells[i];
            plan.shown[i] = (byte)((c.flags & CellShown) != 0 ? 1 : 0);
            SideTo(plan, i * 4, c.east);
            SideTo(plan, i * 4 + 1, c.north);
            SideTo(plan, i * 4 + 2, c.west);
            SideTo(plan, i * 4 + 3, c.south);
        }
        for (var k = 0; k < count; k++)
        {
            plan.routeX[k] = input.route[k].x;
            plan.routeY[k] = input.route[k].y;
        }
        return plan;
    }

    // The READ text's rows in the language on screen: each whole-clause template of the drawing's that the language's table
    // has (FrontRoomsEgressSheetDraw.Templates; localization README section 10.2 row 6: 叙事设计's whole sentences with {0}),
    // looked up here on the main thread, since the drawing runs on a worker and reads only this. Null in English (WebGL is
    // English only), so nothing is looked up there. A template without a row is left out and the drawing makes that line in
    // English whole; the Editor and development builds list each such template once (FrontRoomsLanguage.Misses).
    static Dictionary<string, string> Say()
    {
        if (FrontRoomsLanguage.IsEnglish) return null;
        var say = new Dictionary<string, string>(System.StringComparer.Ordinal);
        foreach (var english in FrontRoomsEgressSheetDraw.Templates())
        {
            var row = FrontRoomsLanguage.T(english);
            if (!string.IsNullOrEmpty(row) && !string.Equals(row, english, System.StringComparison.Ordinal)) say[english] = row;
        }
        return say;
    }

    static void SideTo(FrontRoomsEgressSheetDraw.Plan plan, int s, Side side)
    {
        plan.kind[s] = (byte)side.kind;
        plan.door[s] = side.door;
        plan.at[s] = side.at;
        plan.span[s] = side.width;
    }

    // ================================================================ the words: A.12's generator's atlas and its layout
    // inkMm: on a language's match line label heads only (mm of ink over and under the baseline; MatchLine places by it)
    [System.Serializable] sealed class LayoutWord { public string key = null, style = null; public int[] rect = null; public float[] origin = null, inkMm = null; public float adv = 0f, cap = 0f, rot = 0f; }
    [System.Serializable] sealed class LayoutBand { public string block = null, ink = null; public int[] rect = null, texel = null; }
    [System.Serializable] sealed class Layout { public int[] wordsAtlas = null, swatchAtlas = null; public LayoutWord[] words = null; public LayoutBand[] bands = null, swatches = null; }

    // The atlas of the language on screen (FrontRoomsWorldText.AppliedCode, the key its loader reads by), loaded on the main
    // thread at the first Hang in that language and kept: read-only once made, so the workers drawing at once all read the
    // one copy (3.7 MB: the 2048 x 1756 words and the swatch). Another language loads its own; the old one goes with the last
    // drawing that holds it.
    static FrontRoomsEgressSheetDraw.Atlas atlasCache;
    static string atlasCode;

    static FrontRoomsEgressSheetDraw.Atlas CachedAtlas(out string why)
    {
        why = null;
        var code = FrontRoomsWorldText.AppliedCode;
        if (atlasCache != null && atlasCode == code) return atlasCache;
        var atlas = LoadAtlas(out why);
        if (atlas == null) return null;
        atlasCache = atlas;
        atlasCode = code;
        return atlas;
    }

    // Play mode without a domain reload keeps statics: the atlas and the pool start empty again (as FrontRoomsWorldText's).
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        atlasCache = null;
        atlasCode = null;
        FrontRoomsEgressSheetDraw.ClearPool();
    }

    // The language on screen's atlas (FrontRoomsWorldText "own"), copied out, its assets unloaded at once (CachedAtlas keeps it).
    static FrontRoomsEgressSheetDraw.Atlas LoadAtlas(out string why)
    {
        why = null;
        var text = FrontRoomsWorldText.Text(LayoutPath);
        if (text == null) { why = LayoutPath + " missing"; return null; }
        Layout layout = null;
        try { layout = JsonUtility.FromJson<Layout>(text.text); }
        catch (System.Exception e) { why = LayoutPath + " unreadable: " + e.Message; }
        FrontRoomsWorldText.Unload(text);
        if (layout == null || layout.words == null || layout.wordsAtlas == null || layout.wordsAtlas.Length < 2) { why = why ?? LayoutPath + " empty"; return null; }
        var words = FrontRoomsWorldText.Texture(WordsPath);
        var swatch = FrontRoomsWorldText.Texture(SwatchPath);
        try
        {
            if (words == null || !words.isReadable || (words.format != TextureFormat.R8 && words.format != TextureFormat.Alpha8)) { why = WordsPath + (words == null ? " missing" : " not a readable one-byte texture (" + words.format + ")"); return null; }
            if (swatch == null || !swatch.isReadable || swatch.format != TextureFormat.RGBA32) { why = SwatchPath + (swatch == null ? " missing" : " not a readable RGBA32 (" + swatch.format + ")"); return null; }
            if (words.width != layout.wordsAtlas[0] || words.height != layout.wordsAtlas[1]) { why = WordsPath + " is " + words.width + " x " + words.height + ", its layout says " + layout.wordsAtlas[0] + " x " + layout.wordsAtlas[1]; return null; }
            var atlas = new FrontRoomsEgressSheetDraw.Atlas
            {
                width = words.width, height = words.height, cov = words.GetPixelData<byte>(0).ToArray(),
                swatchW = swatch.width, swatchH = swatch.height, swatch = swatch.GetPixelData<byte>(0).ToArray(),
            };
            // a texture's rows run from its bottom; the layout's rects are the PNG's rows, from the top
            FrontRoomsEgressSheetDraw.FlipRows(atlas.cov, 0, atlas.width, atlas.height, 1);
            FrontRoomsEgressSheetDraw.FlipRows(atlas.swatch, 0, atlas.swatchW, atlas.swatchH, 4);
            foreach (var w in layout.words)
                if (w != null && w.rect != null && w.rect.Length == 4 && w.origin != null && w.origin.Length == 2)
                    atlas.AddWord(w.key, w.style, w.rect[0], w.rect[1], w.rect[2], w.rect[3], w.origin[0], w.origin[1], w.adv, w.cap, w.rot,
                        w.inkMm != null && w.inkMm.Length == 2 ? new double[] { w.inkMm[0], w.inkMm[1] } : null);
            if (layout.bands != null)
                foreach (var b in layout.bands)
                    if (b != null && b.rect != null && b.rect.Length == 4 && b.texel != null && b.texel.Length == 2)
                        atlas.AddBand(b.block, b.ink, b.rect[0], b.rect[1], b.rect[2], b.rect[3], b.texel[0], b.texel[1]);
            if (layout.swatches != null)
                foreach (var b in layout.swatches)
                    if (b != null && b.rect != null && b.rect.Length == 4 && b.texel != null && b.texel.Length == 2)
                        atlas.AddSwatch(b.block, b.rect[0], b.rect[1], b.rect[2], b.rect[3], b.texel[0], b.texel[1]);
            return atlas;
        }
        finally
        {
            FrontRoomsWorldText.Unload(words);
            FrontRoomsWorldText.Unload(swatch);
        }
    }
}
