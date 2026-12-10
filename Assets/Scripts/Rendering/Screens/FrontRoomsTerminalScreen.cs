using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// An interactable office terminal on a desk CRT (game visual, 2026-10-30; research/computer_ui/41 + 20_design sections
/// 4.1, 9.2, 15.2). It owns the 80 x 25 grid, the panel machine and, while ACTIVE, one pooled text-mode picture, and puts
/// that picture on the monitor's own CRT tube (FrontRoomsScreenVideo.ShowTerminal; the ad, V4's still mix and the E power
/// switch step aside for a terminal). INERT until something calls <see cref="Attach"/>: no desk in main does yet (level
/// design picks the desks, L2), so nothing in play changes.
/// States (20_design section 4.1, budget section 9.2 with 41 section 3.1's raster):
///   TELL     not wanted, or over the budget: one shared tiny texture, the program's field and title band, no text;
///   ACTIVE   in view within r_A = min(8 m, 0.9 x the monitor's LOD cull distance): a live 1440 x 800 picture showing MAIN;
///   READING  the close-up is open (<see cref="BeginReading"/> .. <see cref="EndReading"/>): always live.
/// Live pictures come from a pool of <see cref="LiveBudget"/> (2 on desktop, 1 on handheld and WebGL), 5.9 MiB each; a
/// terminal keeps its picture until another one needs the slot. A picture renders only when its grid changed (a key, the
/// clock's minute, a face swap), while a screen change moves (41 section 4.2a: one render per step, at most 14 in 0.24 s;
/// <see cref="FrontRoomsTerminalMotion"/>) or when the GPU lost it: idle frames cost no draw and no allocation.
/// READ (TB2): a terminal carries a READ target built like the station TV's (ReadTarget; Q3 / A38: the E.1 eye and
/// "E . READ SCREEN" on readable terminals only), framed per class: desktop and WebGL as today's close-up (0.251 m, 70 %),
/// a phone full bleed (0.265 m, 95 % of the full height, no TEXT), an iPad at 70 %. FrontRoomsInspectTerminal joins the
/// close-up to the panel machine: it calls BeginReading / Apply / Press / Tap / EndReading and names the player's controls
/// with <see cref="SetControlNames"/>.
/// Each memo opened in Read Memo is filed into the player phone (FrontRoomsTerminalPhoneFiling, I7).
/// N5 (2026-12-09; Red, chat 墙纸箭头引导机制: "目前办公室的引路逻辑只有电脑", "开始让对应对话推进这两个"; research/interaction/wayfinding/
/// 20_design.md section 11): MAIN offers FLOOR PLAN while the map's hook is set (FrontRoomsTerminalPlan.Source) and this terminal
/// does not keep it off (<see cref="OffersFloorPlan"/>); the page asks the hook as it opens. <see cref="WakeOnFloorPlan"/> is the
/// lost hook's wake (交互设计 calls it): the glance on the FLOOR PLAN page, ACTIVE wherever the camera is, the monitor coming on
/// with the tube's own power-on when it was off (power_on 20_design section 3.4c, MONITOR WAKE). <see cref="FloorPlanOpened"/>
/// tells the level line a page opened in the close-up (its phone storing, section 11 item 3).
/// The power-on (2026-12-09; Red 10:28: "让平面视觉做一个手机最开始开机的界面和电脑开机的界面（界面指的不只是一个静帧，也是开机的motion
/// transition）"; 平面视觉's research/power_on/20_design.md section 3 and its build data, Resources/Terminal/Boot/script.json):
/// BOOT is a state before the panel machine. <see cref="StartBoot(TerminalBootKind)"/> plays the full boot (the tube's own
/// power-on, the BIOS, DOS 4.01, the program painting MAIN in) or one of the two short wakes into the tube's cells on the tube's
/// clock (FrontRoomsTerminalBoot), then hands over to the machine's page; <see cref="BootDone"/> says when, <see cref="BootSound"/>
/// passes the script's sound events on (nothing plays here). READ is offered from 0.6 s, the picture open; the close-up opened
/// mid-boot shows the rest of it on the close-up's own clock (FrontRoomsInspect.Dt), the tube's warm-up included
/// (FrontRoomsScreenVideo's tube tick); any terminal key jumps to the ready MAIN (FrontRoomsTerminal.BootKey); leaving and coming
/// back resumes. The raster draws the PC's one cursor under the BIOS and DOS lines (TerminalCursor). INERT: nothing in the game
/// calls StartBoot until Red has settled the triggers (section 1 T1, T2) and seen the motion; nothing changes until then.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsTerminalScreen : MonoBehaviour
{
    public const float ActiveRadiusMax = 8f;
    /// <summary>A terminal keeps wanting its picture this far past r_A (no flicker at the edge).</summary>
    const float RadiusSlack = .5f;
    const int TellW = 90, TellH = 50;

    static readonly List<FrontRoomsTerminalScreen> all = new List<FrontRoomsTerminalScreen>();
    static readonly List<FrontRoomsTerminalRaster> freeRasters = new List<FrontRoomsTerminalRaster>();
    static readonly List<FrontRoomsTerminalScreen> ranked = new List<FrontRoomsTerminalScreen>();
    static readonly Plane[] planes = new Plane[6];
    static int rastersMade, tickFrame = -1, lastMinute = -1;
    static float clockWait;
    static Texture2D tellTexture;
    static bool faceHooked;
    static Camera fallbackCamera;

    /// <summary>A refused request (41 section 4.3) on this terminal: sound design's TerminalRefused (O-1: no tone in v1).</summary>
    public static event Action<FrontRoomsTerminalScreen, TerminalRefusal> TerminalRefused;
    /// <summary>An accepted key, tap or swipe: sound design's TerminalKey (41 section 4.5).</summary>
    public static event Action<FrontRoomsTerminalScreen> TerminalKey;
    /// <summary>A memo opened in Read Memo on this terminal (I7), with its index in the terminal's content set. The player
    /// phone has filed it by then (FrontRoomsTerminalPhoneFiling.File); sound, tutorial or level code may listen.</summary>
    public static event Action<FrontRoomsTerminalScreen, int> MemoRead;
    /// <summary>N5: a FLOOR PLAN page opened in this terminal's close-up (from MAIN's line, or E on a woken glance), with the plan it
    /// shows (null when the map had none). The level line stores a page that stays open 1 s or more into the phone (20_design
    /// section 11 item 3: while Reading and Machine.Panel is Plan); nothing here files it.</summary>
    public static event Action<FrontRoomsTerminalScreen, FrontRoomsTerminalPlan> FloorPlanOpened;
    /// <summary>The power-on: a boot or a wake on this terminal reached its ready page, with its kind and whether a terminal key
    /// skipped to it (true). Raised after the frame's terminals are ticked; a listener's failure is logged.</summary>
    public static event Action<FrontRoomsTerminalScreen, TerminalBootKind, bool> BootDone;
    /// <summary>The power-on's sound events by name, as the boot plays them (power_on 20_design section 4: TerminalPowerOn at the
    /// switch, TerminalPostBeep at 2.45 s, TerminalDiskSeek at 2.55 s): 声音设计 decides what each sounds like; nothing here plays.
    /// Raised after the frame's terminals are ticked, in the script's order.</summary>
    public static event Action<FrontRoomsTerminalScreen, string> BootSound;

    // N5: the one terminal woken on its FLOOR PLAN page (the lost hook's, at most one at a time)
    static FrontRoomsTerminalScreen woken;

    // the power-on's events of this frame, raised once every terminal is ticked (no listener ever runs inside the tick's loop)
    struct BootNote
    {
        public FrontRoomsTerminalScreen terminal;
        public string sound;
        public TerminalBootKind done;
        public bool skipped;
    }
    static readonly List<BootNote> bootNotes = new List<BootNote>(8);
    // the last frame whose cameras began rendering: the tube ticks there (FrontRoomsScreenVideo), so a boot started after it in the
    // same frame takes its first step with the tube's, next frame
    static int renderFrame = -1;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookRender()
    {
        renderFrame = -1;
        UnityEngine.Rendering.RenderPipelineManager.beginContextRendering -= OnBeginRendering;
        UnityEngine.Rendering.RenderPipelineManager.beginContextRendering += OnBeginRendering;
    }

    static void OnBeginRendering(UnityEngine.Rendering.ScriptableRenderContext context, List<Camera> cameras) => renderFrame = Time.frameCount;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        all.Clear();
        foreach (var r in freeRasters) r?.Dispose();
        freeRasters.Clear();
        ranked.Clear();
        rastersMade = 0;
        tickFrame = -1;
        lastMinute = -1;
        clockWait = 0f;
        faceHooked = false;
        fallbackCamera = null;
        TerminalRefused = null;
        TerminalKey = null;
        MemoRead = null;
        FloorPlanOpened = null;
        BootDone = null;
        BootSound = null;
        bootNotes.Clear();
        woken = null;
    }

    public static IReadOnlyList<FrontRoomsTerminalScreen> All => all;

    /// <summary>Live pictures at once: 2 on desktop, 1 on handheld and WebGL (20_design section 9.2, 41 section 3.1).</summary>
    public static int LiveBudget
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return 1;
#else
            return FrontRoomsHandheld.Active ? 1 : 2;
#endif
        }
    }

    /// <summary>Pictures created so far (never more than the budget) and their bytes.</summary>
    public static int PicturesMade => rastersMade;

    /// <summary>The TELL picture: the program's field with its title band, no text (shared, 90 x 50, about 24 KiB).</summary>
    public static Texture2D TellTexture
    {
        get
        {
            if (tellTexture != null) return tellTexture;
            var t = new Texture2D(TellW, TellH, TextureFormat.RGBA32, true, false)
            {
                name = "FrontRooms terminal TELL", filterMode = FilterMode.Bilinear, wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.DontSave,
            };
            var px = new Color32[TellW * TellH];
            var field = FrontRoomsTerminalPalette.Bg(FrontRoomsTerminalPalette.Field);
            var title = FrontRoomsTerminalPalette.Bg(FrontRoomsTerminalPalette.Title);
            var band = TellH / FrontRoomsTerminalGrid.Rows;   // one text row
            for (var y = 0; y < TellH; y++)
                for (var x = 0; x < TellW; x++)
                    px[y * TellW + x] = y >= TellH - band ? title : field;
            t.SetPixels32(px);
            t.Apply(true, true);
            tellTexture = t;
            return t;
        }
    }

    FrontRoomsScreenVideo screen;
    FrontRoomsTerminalGrid grid;
    /// <summary>What the tube shows: the grid itself, or a step of the move from the screen before it (41 section 4.2a).</summary>
    FrontRoomsTerminalGrid shown;
    FrontRoomsTerminalMotion motion;
    FrontRoomsTerminal machine;
    FrontRoomsTerminalRaster raster;
    int renderedVersion = -1, composedVersion = -1;
    bool reading, initialised, wanted;
    float distance, lodHeight = -1f, lodSize;
    Texture bound;

    // ---------------------------------------------------------------- the READ target (the EXAMINE terminal extension)

    /// <summary>The close-up a READ target is framed for: desktop and WebGL, a phone (full bleed), an iPad.</summary>
    public enum ReadClass { Desktop, Phone, Tablet }
    /// <summary>The lit text-mode picture on the glass (20_design 9.4; the tube's 276 x 207 mm underscan): the framed face.</summary>
    public static readonly Vector2 ReadSize = new Vector2(.276f, .207f);
    /// <summary>Desktop and WebGL: 0.251 m from the glass at the close-up's 61 degrees, the picture at 70 % of the height (20_design 2.4; today's framing).</summary>
    public const float DesktopReadDistance = .251f;
    /// <summary>
    /// Phone (Red 10-30, 交互设计 chat 11:00 and 游戏视觉 chat 11:1x; mock EC03 v3): 0.265 m from the glass, the picture at 95 % of
    /// the screen's full height, centred, the field of view narrowed to fit; no TEXT chip, no transcript panel.
    /// </summary>
    public const float PhoneReadDistance = .265f, PhoneFill = .95f;
    /// <summary>iPad: the picture at 70 % of the height (41 section 3.6), at the close-up's drawn field of view.</summary>
    public const float TabletFill = .70f;
    /// <summary>The close-up's field-of-view change on desktop (EXAMINE's flat default).</summary>
    const float FlatFovDelta = -15f;
    /// <summary>The aim box's depth behind the glass (the station TV's).</summary>
    const float ReadBoxDepth = .02f;

    FrontRoomsInspectable readTarget;
    InspectDef readDef;
    ReadClass readClass = (ReadClass)(-1);
    float readAspect = -1f, readBaseFov = -1f;
    Func<bool> readable;

    /// <summary>This terminal's READ target (null until its picture surface exists).</summary>
    public FrontRoomsInspectable ReadTarget => readTarget;
    /// <summary>The class its READ target is framed for now.</summary>
    public ReadClass ReadClassNow => readClass;
    /// <summary>The words row 25 was last named with (FrontRoomsInspectTerminal.Names; -1 = never).</summary>
    public int NamesApplied { get; set; } = -1;
    /// <summary>
    /// The eye and E . READ SCREEN show on it (Q3 / A38: readable terminals only; dark or still desk screens never): a terminal
    /// whose CRT is enabled, powered and showing the terminal's picture. A woken terminal (N5) is readable once the tube's own
    /// power-on is over (MONITOR WAKE: "READ from 1.8 s", power_on 20_design section 3.4c; FrontRoomsScreenVideo.TubeAnimating,
    /// 1.5 s at screen effects Off). A booting one from 0.6 s, the picture open (section 1 T4: "E is never dead during the boot"),
    /// a monitor wake from its ready time (FrontRoomsTerminalBoot.Readable).
    /// </summary>
    public bool Readable => initialised && screen != null && screen.isActiveAndEnabled && screen.ShowsTerminal && screen.IsPoweredOn && !screen.IsOffForGood
        && !(woken == this && screen.TubeAnimating) && (boot == null || boot.Readable);

    /// <summary>The terminal whose READ target this is (null for any other target).</summary>
    public static FrontRoomsTerminalScreen Of(FrontRoomsInspectable target)
    {
        if (target == null) return null;
        for (var i = 0; i < all.Count; i++) if (all[i] != null && all[i].readTarget == target) return all[i];
        return null;
    }

    public int ContentKey { get; private set; }
    public FrontRoomsScreenVideo Screen => screen;
    public FrontRoomsTerminal Machine => machine;
    public FrontRoomsTerminalGrid Grid => grid;
    /// <summary>The cells on the tube now: <see cref="Grid"/>, or a step of the move to it.</summary>
    public FrontRoomsTerminalGrid Shown => shown;
    /// <summary>The screen change moving now, if any (41 section 4.2a).</summary>
    public FrontRoomsTerminalMotion Motion => motion;
    /// <summary>The live picture's raster (null in TELL).</summary>
    public FrontRoomsTerminalRaster Raster => raster;
    public bool Live => raster != null;
    public bool Reading => reading;
    /// <summary>What the tube shows now.</summary>
    public Texture Picture => raster != null ? raster.Picture : TellTexture;

    /// <summary>
    /// Make a desk CRT a terminal (level design, L2: which desks). The monitor needs its FrontRoomsScreenVideo first
    /// (FrontRoomsOfficeKit's AttachDesk). contentKey picks the content set (FrontRoomsTerminalContent.Load).
    /// </summary>
    public static FrontRoomsTerminalScreen Attach(GameObject monitor, int contentKey)
    {
        if (monitor == null) return null;
        var screen = monitor.GetComponent<FrontRoomsScreenVideo>();
        if (screen == null)
        {
            Debug.LogWarning("[FrontRoomsTerminalScreen] " + monitor.name + " has no FrontRoomsScreenVideo; not a terminal.");
            return null;
        }
        var t = monitor.GetComponent<FrontRoomsTerminalScreen>();
        if (t == null) t = monitor.AddComponent<FrontRoomsTerminalScreen>();
        t.Init(screen, contentKey);
        return t;
    }

    void Init(FrontRoomsScreenVideo s, int contentKey)
    {
        if (initialised && ContentKey == contentKey && screen == s) return;
        screen = s;
        ContentKey = contentKey;
        grid = new FrontRoomsTerminalGrid(FrontRoomsTerminalFace.Current);
        shown = new FrontRoomsTerminalGrid(grid.Face);
        motion = new FrontRoomsTerminalMotion(grid.Face);
        composedVersion = -1;
        if (machine != null) Unhook();
        if (woken == this) woken = null;             // a new machine (another set): a wake on the old one is over
        machine = new FrontRoomsTerminal(FrontRoomsTerminalContent.Load(contentKey), grid, contentKey);
        machine.Refused += OnRefused;
        machine.KeyAccepted += OnKey;
        machine.MemoOpened += OnMemoOpened;
        machine.PlanOpened += OnPlanOpened;
        machine.BootKey += OnBootKey;
        // the power-on: an Attach while it plays (the reception's 20 -> 21 swap at the phone take) neither restarts nor skips it; the
        // new machine's page is the one it hands over to
        machine.Booting = Booting;
        if (takePlan == null) takePlan = TakePlan;
        machine.PlanSource = takePlan;
        machine.PlanOffered = OffersPlanNow;
        var group = s.GetComponent<LODGroup>();
        if (group != null)
        {
            var lods = group.GetLODs();
            if (lods.Length > 0)
            {
                lodHeight = lods[lods.Length - 1].screenRelativeTransitionHeight;
                var ls = s.transform.lossyScale;
                lodSize = group.size * Mathf.Max(Mathf.Abs(ls.x), Mathf.Max(Mathf.Abs(ls.y), Mathf.Abs(ls.z)));
            }
        }
        initialised = true;
        renderedVersion = -1;
        NamesApplied = -1;
        Bind();
        RefreshRead();
    }

    /// <summary>
    /// The READ target, built like the playing station TV's (FrontRoomsScreenVideo.MakeInspectTarget): a flat "read" face on the
    /// picture surface, the terminal's own 276 x 207 mm, shipped, plastic, no zoom step (dist[1] = dist[0]; 20_design 9.4).
    /// Rebuilt per class (desktop / phone / iPad) when the class, the view's aspect or the player's FOV changes, never while
    /// reading (the open close-up keeps its solve).
    /// </summary>
    void RefreshRead()
    {
        if (!initialised || screen == null) return;
        if (readTarget == null && !MakeReadTarget()) return;
        if (reading) return;
        var cls = !FrontRoomsHandheld.Active ? ReadClass.Desktop : FrontRoomsHandheld.IsTablet ? ReadClass.Tablet : ReadClass.Phone;
        var cam = ViewCamera();
        var aspect = cam != null && cam.aspect > 0f ? cam.aspect : 16f / 9f;
        var baseFov = FrontRoomsInspect.RigBaseFov;
        if (cls == readClass && Mathf.Abs(aspect - readAspect) < 1e-3f && Mathf.Abs(baseFov - readBaseFov) < 1e-3f) return;
        readClass = cls;
        readAspect = aspect;
        readBaseFov = baseFov;
        var d = readDef;
        d.bleed = false;
        d.margin = 0f;
        d.fovDelta = 0f;
        d.transcript = FrontRoomsInspectCatalog.TerminalTranscript;
        var dist = DesktopReadDistance;
        if (cls == ReadClass.Phone)
        {
            // the FOV that puts the 207 mm picture at 95 % of the full height from 0.265 m, as drawn; handed over authored
            var drawn = 2f * Mathf.Atan(ReadSize.y / (PhoneFill * 2f * PhoneReadDistance)) * Mathf.Rad2Deg;
            d.fovDelta = AuthoredFov(drawn, aspect) - baseFov;
            d.margin = .01f;                 // composition B's margin, so the 95 % picture fits the full screen
            d.bleed = true;                  // the whole screen, not the safe area: centred, a thin dark margin top and bottom
            d.transcript = null;             // no TEXT chip, no transcript panel (Red 11:00)
            dist = PhoneReadDistance;
        }
        else if (cls == ReadClass.Tablet)
        {
            var drawn = FrontRoomsHandheld.AspectFov(baseFov + FlatFovDelta, aspect);
            dist = ReadSize.y / (TabletFill * 2f * Mathf.Tan(drawn * .5f * Mathf.Deg2Rad));
        }
        d.dist[0] = dist;
        d.dist[1] = dist;                    // the zoom step is never offered on a screen (no CLOSER hint, the wheel is MOVE)
    }

    static float AuthoredFov(float drawn, float aspect)
    {
        if (!FrontRoomsHandheld.Active || aspect <= 0f || aspect >= FrontRoomsHandheld.FovReferenceAspect) return drawn;
        return 2f * Mathf.Atan(Mathf.Tan(drawn * .5f * Mathf.Deg2Rad) * aspect / FrontRoomsHandheld.FovReferenceAspect) * Mathf.Rad2Deg;
    }

    bool MakeReadTarget()
    {
        var surface = screen.PictureSurface;
        if (surface == null) return false;
        var go = new GameObject("Terminal READ target");
        go.transform.SetParent(surface, false);
        // the surface's own scale never stretches the face
        var ls = surface.lossyScale;
        go.transform.localScale = new Vector3(ls.x != 0f ? 1f / ls.x : 1f, ls.y != 0f ? 1f / ls.y : 1f, ls.z != 0f ? 1f / ls.z : 1f);
        var w = ReadSize.x * .5f;
        var h = ReadSize.y * .5f;
        var info = new FrontRoomsKitLibrary.Info { boundsMin = new[] { -w, -h, -ReadBoxDepth }, boundsMax = new[] { w, h, 0f } };
        readDef = ReadDef();
        readTarget = go.AddComponent<FrontRoomsInspectable>();
        if (readable == null) readable = () => Readable;
        readTarget.Available = readable;
        readTarget.Configure(FrontRoomsInspectCatalog.TerminalKit, readDef, info);
        readTarget.EnsureRegistered();
        readClass = (ReadClass)(-1);
        return true;
    }

    /// <summary>
    /// The READ is found up to 70 degrees off the screen's normal, not the default 60 (关卡设计's review of the reception move,
    /// 2026-12-09 13:0x, confirmed by two checks). On the counter's work top (Red 2026-12-09: "应该摆在security的桌子上") the glass sat
    /// 0.632 m under the eye, and a player pressed against the set (0.31-0.34 m in front of the glass) stood 61.7-63.9 degrees off
    /// its normal: no E · SIGN IN until they stepped back 3-6 cm. Since the guard desk (Red 2026-12-09 13:52: "这里应该换一张新桌子，
    /// 然后把键盘和鼠标等都fit到上面") the glass is still 0.632 m under the eye (the desk's top is 0.74 m, as the work top was), but the
    /// desk's front edge (0.293 m in front of the glass) and the body's 0.3 m radius keep the eye at least about 0.59 m off the glass,
    /// about 47 degrees off its normal at most; 70 stays as the margin (it is reached only 0.23 m off the glass, nearer than any body).
    /// </summary>
    public const float ReadApproachAngle = 70f;

    /// <summary>
    /// The READ close-up may drop the camera 0.75 m under the eye (the default Inspect.MaxDrop is 0.55), so it faces a text screen
    /// square on wherever it stands: on the guard's desk (top 0.74 m) the picture's centre is about 0.988 m high, 0.63 m under a standing
    /// eye, and with 0.55 the camera stopped at 1.10 m and looked down 26 degrees, the picture keystoned to 72 % (平面视觉's
    /// measure of our 12-09 capture; 关卡设计 agreed to keep the close-up square to the glass with no tilt). A text page is read
    /// square on, as on the visitor ledge before the move (976 vs 968 px).
    /// </summary>
    public const float ReadMaxDrop = .75f;

    /// <summary>
    /// The terminal's READ block (a fresh one per terminal; RefreshRead sets its distance per device). A43: explicitly a pause
    /// (InspectDef.PauseAlways): terminal pages are careful reading (系统设计, 2026-10-30), and its transcript is written only
    /// while it is read (and never on a phone), so the derived rule could not tell. Found up to ReadApproachAngle; framed square
    /// on down to ReadMaxDrop under the eye.
    /// </summary>
    public static InspectDef ReadDef() => new InspectDef
    {
        kind = "flat", verb = "read", ship = true, sound = "plastic", size = new[] { ReadSize.x, ReadSize.y },
        dist = new[] { DesktopReadDistance, DesktopReadDistance }, transcript = FrontRoomsInspectCatalog.TerminalTranscript,
        pause = InspectDef.PauseAlways, approachAngle = ReadApproachAngle, maxDrop = ReadMaxDrop,
    };

    void Unhook()
    {
        machine.Refused -= OnRefused;
        machine.KeyAccepted -= OnKey;
        machine.MemoOpened -= OnMemoOpened;
        machine.PlanOpened -= OnPlanOpened;
        machine.BootKey -= OnBootKey;
    }

    void OnRefused(TerminalRefusal kind) => TerminalRefused?.Invoke(this, kind);
    void OnKey() => TerminalKey?.Invoke(this);

    // ---------------------------------------------------------------- N5: the FLOOR PLAN page and the lost hook's wake

    Func<FrontRoomsTerminalPlan> takePlan;

    /// <summary>
    /// This terminal offers FLOOR PLAN on MAIN while the map's hook is set (FrontRoomsTerminalPlan.Source); the map can keep it off
    /// here (false: e.g. the reception's VISITOR REGISTER, whose MAIN would go to seven items). Default true.
    /// </summary>
    public bool OffersFloorPlan { get; set; } = true;

    bool OffersPlanNow => FrontRoomsTerminalPlan.Source != null && OffersFloorPlan;

    // The map's plan for this terminal now: its hook is another line's code, so a throw is logged and there is no plan.
    FrontRoomsTerminalPlan TakePlan()
    {
        var source = FrontRoomsTerminalPlan.Source;
        if (source == null) return null;
        try { return source(this); }
        catch (Exception e) { Debug.LogException(e); return null; }
    }

    // The machine raises it from inside its key handling (or the close-up's open): a listener's failure is logged, never thrown into it.
    void OnPlanOpened(FrontRoomsTerminalPlan plan)
    {
        try { FloorPlanOpened?.Invoke(this, plan); } catch (Exception e) { Debug.LogException(e); }
    }

    /// <summary>The terminal woken on its FLOOR PLAN page now (N5's lost hook), or null.</summary>
    public static FrontRoomsTerminalScreen Woken => woken;

    /// <summary>
    /// N5's lost hook (交互设计's timing, 游戏视觉's screen; 20_design section 11 item 4: "At lost stage 1 or more, the terminal in the
    /// player's room set or the room ahead wakes (ACTIVE) on the FLOOR PLAN page. At most one at a time; never while the Relay
    /// warns, chases or breaks a door": the caller's rules). The form is 平面视觉's MONITOR WAKE (power_on 20_design section 3.4c,
    /// W/iconography/power_on/out/build/term_boot/script.json "wakes.monitor": the PC never stopped, the monitor was off; at 0 s
    /// the tube's own power-on over the program's current page as it is, READ from 1.8 s):
    ///   - the map's plan is taken now (a snapshot, never redrawn while it waits; a second call on the same terminal keeps it) and
    ///     the glance shows the FLOOR PLAN page; E opens on it (FrontRoomsTerminal.GlancePlan); MAIN's bar goes to its line;
    ///   - the terminal is ACTIVE wherever the camera is: it wants its live picture and is ranked right after a terminal being read
    ///     (one picture on handheld and WebGL: it waits while another is read);
    ///   - a monitor that is off comes on through FrontRoomsScreenVideo.ShowTerminal, which powers it with SetPower(true): the tube's
    ///     own power-on (dot, line, picture, the 1.8 s warm-up; EvaluateTube) plays when seen, the page cut in under it; READ waits
    ///     until it is over (Readable);
    ///   - a monitor that is already on cannot take the tube's power-on from here (SetPower is private to FrontRoomsScreenVideo and
    ///     a set that is on has no off that is not for good; a member is asked of its owner): its page is written in from the top
    ///     as the program does (two rows a tick, 0.22 s, the BLANK wake's paint), or cuts in when the terminal was not live yet.
    /// One woken terminal at a time: a wake on another ends this one first (EndWake). A close-up opened and closed on it ends the
    /// wake (read). False, nothing changed: no terminal, not attached, being read, off for good, FLOOR PLAN not offered on it, the
    /// map has no plan for it now, or its PC is booting or waking (StartBoot; the page comes after). A blanked screen wakes into it
    /// (the page paints in over the blanker's black).
    /// One whole-screen change (photosafe: the tube's attack is 1.5 s or more; the paint is the program's page motion).
    /// </summary>
    public static bool WakeOnFloorPlan(FrontRoomsTerminalScreen terminal)
    {
        var t = terminal;
        if (t == null || !t.initialised || t.machine == null || t.screen == null || t.reading) return false;
        if (t.screen.IsOffForGood || !t.OffersPlanNow || t.Booting) return false;
        if (woken == t) return true;
        if (woken != null) EndWake();
        var plan = t.TakePlan();
        if (plan == null) return false;              // nothing to show: no wake (the map has no plan for it now)
        var wasOff = !t.screen.IsPoweredOn;
        var wasLive = t.raster != null;
        t.machine.PlanOffered = true;
        if (!t.machine.GlancePlan(plan, !wasOff && wasLive)) return false;
        woken = t;
        if (t.boot != null) t.boot.Blanked = false;  // the blanker gives way: the page paints in over its black
        t.EnsureLive();
        t.Flush();
        if (wasOff)
        {
            // MONITOR WAKE: ShowTerminal powers the set on through FrontRoomsScreenVideo.SetPower (the tube's own power-on)
            t.bound = null;
            t.Bind();
        }
        return true;
    }

    /// <summary>The wake ends unread (the lost hook's call: a new leg, the Relay, a terminal it prefers): the glance cuts back to
    /// MAIN and the terminal follows the usual ACTIVE rules again. The monitor stays on.</summary>
    public static void EndWake()
    {
        var t = woken;
        woken = null;
        if (t == null || t.machine == null) return;
        t.machine.EndGlance();
        t.Flush();
    }

    // I7: the phone files the memo first, then anyone listening hears it. The machine raises it from inside its key
    // handling (the page is built, not yet laid out), so neither may throw into it: a failure is logged, the terminal goes on.
    void OnMemoOpened(int memo)
    {
        try { FrontRoomsTerminalPhoneFiling.File(machine.Content, memo); } catch (Exception e) { Debug.LogException(e); }
        try { MemoRead?.Invoke(this, memo); } catch (Exception e) { Debug.LogException(e); }
    }

    void OnEnable()
    {
        if (!all.Contains(this)) all.Add(this);
        if (!faceHooked)
        {
            faceHooked = true;
            FrontRoomsTerminalFace.Changed += OnFaceChanged;
        }
    }

    void OnDisable()
    {
        all.Remove(this);
        if (woken == this) woken = null;
        ReleaseRaster();
        if (all.Count == 0) DisposePool();
    }

    void OnDestroy()
    {
        if (woken == this) woken = null;
        ReleaseRaster();
        if (machine != null) Unhook();
        if (screen != null) screen.ClearTerminal();
        // the READ target goes with the terminal (an open close-up on it aborts through FrontRoomsInspect.Unregister)
        if (readTarget != null) Destroy(readTarget.gameObject);
        readTarget = null;
        if (all.Count == 0) DisposePool();
    }

    // The face changed: a tool's Use, or the terminals' language (W18), which also brings that language's content set into the
    // same machine (panel, bar and page kept: FrontRoomsTerminal.SetContent).
    static void OnFaceChanged()
    {
        foreach (var t in all)
        {
            if (t.grid == null) continue;
            t.grid.Face = FrontRoomsTerminalFace.Current;
            if (t.machine.Content.Language != FrontRoomsTerminalFace.TerminalLanguage)
                t.machine.SetContent(FrontRoomsTerminalContent.Load(t.ContentKey));
            t.machine.Refresh();
            t.renderedVersion = -1;
            t.Flush();
        }
    }

    // While a page is read the faceplate's reflections sit under the text; the glance keeps them (平面视觉, 2026-10-30).
    const float ReadingReflection = .08f, ReflectionFadeSeconds = .25f;
    float faceReflection = 1f;

    void StepFaceReflection(float dt)
    {
        var target = reading ? ReadingReflection : 1f;
        if (faceReflection == target || screen == null) return;
        faceReflection = Mathf.MoveTowards(faceReflection, target, (1f - ReadingReflection) * dt / ReflectionFadeSeconds);
        screen.SetFaceplateReflection(faceReflection);
    }

    // ---------------------------------------------------------------- reading (the EXAMINE terminal extension, next stage)

    /// <summary>The close-up opened on this terminal: it goes live at once and the machine opens on MAIN. A boot or wake on its way
    /// goes on inside the close-up, on its clock; a blanked screen wakes (the player at the keyboard: BLANK WAKE).</summary>
    public void BeginReading(float lockout = FrontRoomsTerminal.OpenLockout)
    {
        if (!initialised) return;
        reading = true;
        EnsureLive();
        machine.Open(lockout);
        if (Blanked) BeginBoot(TerminalBootKind.BlankWake, false);
        Flush();
    }

    /// <summary>The close-up ended: back to MAIN (the glance).</summary>
    public void EndReading()
    {
        if (!initialised) return;
        reading = false;
        if (woken == this) woken = null;             // a woken FLOOR PLAN has been read (the machine's Close ends its glance)
        machine.Close();
        Flush();
    }

    public void Apply(in TerminalInput keys, float unscaledDt)
    {
        if (!initialised) return;
        machine.Apply(keys, unscaledDt);
        Flush();
    }

    public void Press(TerminalVerb verb)
    {
        if (!initialised) return;
        machine.Press(verb);
        Flush();
    }

    public void Tap(int col, int row)
    {
        if (!initialised) return;
        machine.Tap(col, row);
        Flush();
    }

    public bool WantsExit => machine != null && machine.WantsExit;
    public string Footer => machine != null ? machine.Footer : "";
    public string PanelTranscript => machine != null ? machine.PanelTranscript : "";

    /// <summary>
    /// The current panel's lines in language <paramref name="code"/> (the iPad's TEXT panel, FrontRoomsInspectTerminal; research/
    /// localization/README.md section 10.2 row 1): the screen's own when it shows that language, else the same set's copy in it
    /// (FrontRoomsTerminalContent.LoadSet) laid out by the machine's twin (FrontRoomsTerminal.TranscriptIn), else (no copy in that
    /// language yet: the reception's sets 20 and 21 today) the screen's own.
    /// </summary>
    public string PanelTranscriptIn(string code)
    {
        if (machine == null) return "";
        var shown = machine.Content;
        if (string.IsNullOrEmpty(code) || shown == null || code == shown.Language) return machine.PanelTranscript;
        var copy = FrontRoomsTerminalContent.LoadSet(code, shown.Source);
        if (copy == null || copy.Language != code) return machine.PanelTranscript;
        return machine.TranscriptIn(copy);
    }

    /// <summary>Row 25 and HELP name the player's real controls (41 section 5.2): namer per action, soft keys on touch.</summary>
    public void SetControlNames(TerminalNamer namer, bool softKeys)
    {
        if (!initialised) return;
        machine.SoftKeys = softKeys;
        machine.Namer = namer;
        Flush();
    }

    // ---------------------------------------------------------------- the power-on (power_on 20_design section 3, 2026-12-09)

    FrontRoomsTerminalBoot boot;
    Action<string> bootSound;
    TerminalCursor renderedCursor;
    int bootFrame = -1;
    float blankAge;

    /// <summary>What the PC plays now before the program's page (None: the page is on the tube, or the blanker's black).</summary>
    public TerminalBootKind Boot => boot != null ? boot.Kind : TerminalBootKind.None;
    /// <summary>A boot or a wake is on its way (the tube shows it; keys skip it).</summary>
    public bool Booting => boot != null && boot.Running;
    /// <summary>Seconds since the boot's switch or the wake (0 when none plays; below 0 while a blank wake waits out 0.34 s).</summary>
    public float BootClock => boot != null && boot.Running ? (float)boot.Clock : 0f;
    /// <summary>The program's blanker has the screen black (<see cref="Blank"/>) and no wake plays yet.</summary>
    public bool Blanked => boot != null && boot.Blanked && !boot.Running;
    /// <summary>A full boot has started on this terminal (the flag lives on the terminal, never in a static: section 1 T1 (2), the
    /// run's terminal is the one that boots). Its trigger's caller reads it for "once per run".</summary>
    public bool HasBooted { get; private set; }
    /// <summary>The picture's one cursor now (lit only under the BIOS and DOS lines of a full boot).</summary>
    public TerminalCursor PictureCursor => boot != null ? boot.Cursor : TerminalCursor.Off;

    /// <summary>The static form of <see cref="StartBoot(TerminalBootKind)"/> (false for no terminal).</summary>
    public static bool StartBoot(FrontRoomsTerminalScreen terminal, TerminalBootKind kind) => terminal != null && terminal.StartBoot(kind);

    /// <summary>
    /// The power-on (power_on 20_design section 3; W/iconography/power_on/out/build/term_boot/script.json as
    /// Resources/Terminal/Boot/script.json, played by FrontRoomsTerminalBoot):
    ///   Full         the PC switched on: the tube's own power-on (dot, line, picture; the warm-up's 1.8 s; FrontRoomsScreenVideo
    ///                EvaluateTube, unchanged) with the script under it: black, text mode at 0.45 s, the BIOS, DOS 4.01, AUTOEXEC's nine
    ///                lines, the program's field at 5.40 s and MAIN painted top first, ready at 5.62 s. The machine goes back to
    ///                MAIN (the bar on the run's last item) under it. On a monitor that is on (there is no other power-off than for
    ///                good today) the script plays from black on the lit tube, without the tube's power-on.
    ///   MonitorWake  the monitor was off, the PC never stopped: the tube's own power-on over the page as it is; READ and the ready
    ///                page at 1.8 s. Refused when the monitor is on (nothing to wake).
    ///   BlankWake    the program's blanker had the screen black (<see cref="Blank"/>), the tube on: the page repaints top first,
    ///                two rows a tick, ready at 0.22 s; within 0.34 s of the blanking it waits black until then (one whole-screen
    ///                change per 0.34 s). Refused when the monitor is off.
    /// READ from 0.6 s (a full boot), the close-up's clock while read, any terminal key to the ready page, BootDone when it is
    /// there. False, nothing changed: not attached, being read, off for good, a boot or wake already playing (never restarted),
    /// the kind refused as above, or a full boot with no script (Resources missing). Nothing in the game calls it yet.
    /// </summary>
    public bool StartBoot(TerminalBootKind kind)
    {
        if (!initialised || machine == null || screen == null || reading || screen.IsOffForGood) return false;
        if (kind == TerminalBootKind.None || Booting) return false;
        var off = !screen.IsPoweredOn;
        if (kind == TerminalBootKind.MonitorWake && !off) return false;
        if (kind == TerminalBootKind.BlankWake && off) return false;
        if (kind == TerminalBootKind.Full && !FrontRoomsTerminalBoot.HasScript) return false;
        return BeginBoot(kind, off);
    }

    /// <summary>
    /// The program's own screen blanker (1990's answer to burn-in; power_on 20_design section 3.4c): the screen goes black (attribute
    /// 0x00), the tube stays on, until <see cref="StartBoot(TerminalBootKind)"/> with BlankWake or the close-up opens on it (the
    /// player at the keyboard). One whole-screen change. False: not attached, being read, off or off for good, or a boot or wake
    /// playing. True when it is blanked already.
    /// </summary>
    public bool Blank()
    {
        if (!initialised || machine == null || screen == null || reading || !screen.IsPoweredOn || screen.IsOffForGood || Booting) return false;
        EnsureBoot();
        if (boot.Blanked) return true;
        if (woken == this) EndWake();
        boot.Blanked = true;
        blankAge = 0f;
        motion.Stop();
        Flush();
        return true;
    }

    /// <summary>The ready page now, as a terminal key gets it (tools and harnesses; in the close-up the key goes through the machine,
    /// FrontRoomsTerminal.BootKey). BootDone says skipped. Nothing when no boot or wake plays.</summary>
    public void SkipBoot()
    {
        if (!Booting) return;
        FinishBoot(true);
        Flush();
    }

    void EnsureBoot()
    {
        if (boot != null) return;
        boot = new FrontRoomsTerminalBoot();
        bootSound = OnBootSound;
        boot.Sound = bootSound;
    }

    bool BeginBoot(TerminalBootKind kind, bool powerOn)
    {
        EnsureBoot();
        if (woken == this) EndWake();                 // a boot or a wake takes the tube from the FLOOR PLAN glance
        // a blank wake right after the blanking waits out the photosafe window, black (FrontRoomsTerminalBoot.Begin below 0)
        var start = kind == TerminalBootKind.BlankWake && boot.Blanked ? -Mathf.Max(0f, FrontRoomsTerminal.MinInterval - blankAge) : 0f;
        if (!boot.Begin(kind, start)) return false;
        // the program starts again on MAIN, the bar on the run's last item (unseen until the hand-over: it cuts)
        if (kind == TerminalBootKind.Full) machine.Close();
        machine.Booting = true;
        if (kind == TerminalBootKind.Full) HasBooted = true;
        motion.Stop();
        EnsureLive();
        // One clock for the tube and the script: the tube's first tick after the switch already draws its first step
        // (FrontRoomsScreenVideo.TickTube adds that frame's dt at once, as the cameras begin rendering), so a boot that switches the
        // tube on takes its first step in the same frame: this one when its cameras have not rendered yet (now, if this frame's
        // TickAll has already run), else the next. One that does not switch the tube on shows its own start first, as the machine's
        // moves do.
        bootFrame = Time.frameCount;
        if (powerOn && renderFrame != Time.frameCount)
        {
            bootFrame = -1;
            if (tickFrame == Time.frameCount) AdvanceBoot(BootDt);
        }
        Flush();
        if (powerOn)
        {
            // ShowTerminal switches the set on (FrontRoomsScreenVideo.SetPower): the tube's own power-on, when it is seen
            bound = null;
            Bind();
        }
        return true;
    }

    // The boot's clock is the tube's: game time, held while the world is held (FrontRoomsScreenVideo's tube tick), and the
    // close-up's own while this terminal is read (the tube's tick gives the read terminal's screen the same).
    float BootDt => reading ? FrontRoomsInspect.Dt : (FrontRoomsScreenVideo.WorldHeld ? 0f : Time.deltaTime);

    // The program's page paints in on the GPU raster with Camera motion on; else it cuts (FrontRoomsTerminalMotion's own rule).
    bool PaintsBoot => raster != null && raster.Gpu && FrontRoomsTerminalMotion.Enabled;

    // Once a frame from TickAll: the boot's clock, or the blanker's age (the blank wake's wait).
    void TickBoot()
    {
        if (boot == null) return;
        if (boot.Running)
        {
            if (bootFrame != Time.frameCount) AdvanceBoot(BootDt);
        }
        else if (boot.Blanked) blankAge += BootDt;
    }

    void AdvanceBoot(float dt)
    {
        bootFrame = Time.frameCount;
        boot.Paint = PaintsBoot;
        if (boot.Advance(dt)) FinishBoot(false);
    }

    // The ready page: the machine's own, composed as it is (a cut; the paint, if any, is over or skipped). BootDone after the tick.
    void FinishBoot(bool skipped)
    {
        if (boot == null || !boot.Running) return;
        var kind = boot.Kind;
        boot.Stop();
        if (machine != null) machine.Booting = false;
        motion.Stop();
        composedVersion = -1;
        bootNotes.Add(new BootNote { terminal = this, done = kind, skipped = skipped });
    }

    // A terminal key during the boot (the machine raises it from its key handling; Apply / Press / Tap flush after it).
    void OnBootKey() => FinishBoot(true);

    void OnBootSound(string name) => bootNotes.Add(new BootNote { terminal = this, sound = name });

    // The frame's power-on events, after every terminal is ticked; a listener's failure is logged, never thrown into the tick.
    static void RaiseBootNotes()
    {
        for (var i = 0; i < bootNotes.Count; i++)
        {
            var n = bootNotes[i];
            if (n.terminal == null) continue;
            try
            {
                if (n.sound != null) BootSound?.Invoke(n.terminal, n.sound);
                else BootDone?.Invoke(n.terminal, n.done, n.skipped);
            }
            catch (Exception e) { Debug.LogException(e); }
        }
        bootNotes.Clear();
    }

    // ---------------------------------------------------------------- live pictures

    void Flush()
    {
        // a change that moves starts from what the tube shows now; on the CPU raster or with Camera motion Off it cuts
        var m = machine != null ? machine.TakeMotion() : default;
        if (boot != null && (boot.Running || boot.Blanked))
        {
            // the power-on (or the blanker) owns the tube's cells; the machine's moves in the meantime are dropped, and the page is
            // composed as it is when it ends (a cut)
            motion.Stop();
            boot.Paint = PaintsBoot;
            boot.Compose(grid, shown);
            composedVersion = -1;
        }
        else
        {
            if (m.kind != TerminalMotionKind.Cut)
            {
                if (raster != null && raster.Gpu && FrontRoomsTerminalMotion.Enabled) motion.Begin(shown, m);
                else motion.Stop();
            }
            if (motion.Running || grid.Version != composedVersion || shown.Face != grid.Face)
            {
                motion.Compose(grid, shown);
                composedVersion = motion.Running ? -1 : grid.Version;
            }
        }
        if (raster == null) return;
        // the picture's one cursor is a render's input too: its blink is one render a state
        var cursor = PictureCursor;
        if (raster.Lost || shown.Version != renderedVersion || !cursor.Same(renderedCursor))
        {
            raster.Render(shown, shown.Face, cursor);
            renderedVersion = shown.Version;
            renderedCursor = cursor;
        }
        Bind();
    }

    void Bind()
    {
        if (screen == null) return;
        var p = Picture;
        if (p == bound && screen.ShowsTerminal) return;
        bound = p;
        screen.ShowTerminal(p);
    }

    void EnsureLive()
    {
        if (raster != null) return;
        var r = TakeRaster(this);
        if (r == null) return;
        raster = r;
        renderedVersion = -1;
        Flush();
    }

    void ReleaseRaster()
    {
        if (raster == null) return;
        freeRasters.Add(raster);
        raster = null;
        renderedVersion = -1;
        Bind();
    }

    static FrontRoomsTerminalRaster TakeRaster(FrontRoomsTerminalScreen forWhom)
    {
        if (freeRasters.Count > 0)
        {
            var r = freeRasters[freeRasters.Count - 1];
            freeRasters.RemoveAt(freeRasters.Count - 1);
            return r;
        }
        if (rastersMade < LiveBudget)
        {
            rastersMade++;
            return new FrontRoomsTerminalRaster();
        }
        // steal from the live terminal that wants it least: not reading, not wanted, farthest
        FrontRoomsTerminalScreen victim = null;
        foreach (var t in all)
        {
            if (t == forWhom || t.raster == null || t.reading) continue;
            if (victim == null || (victim.wanted && !t.wanted) || (victim.wanted == t.wanted && t.distance > victim.distance)) victim = t;
        }
        if (victim == null) return null;
        var stolen = victim.raster;
        victim.raster = null;
        victim.renderedVersion = -1;
        victim.Bind();
        return stolen;
    }

    static void DisposePool()
    {
        foreach (var r in freeRasters) r?.Dispose();
        freeRasters.Clear();
        rastersMade = 0;
    }

    /// <summary>r_A for this monitor and camera: min(8 m, 0.9 x the LOD cull distance at the current quality level).</summary>
    public float ActiveRadius(Camera cam)
    {
        if (lodHeight <= 0f || cam == null || cam.orthographic) return ActiveRadiusMax;
        var tan = Mathf.Tan(cam.fieldOfView * .5f * Mathf.Deg2Rad);
        var cull = lodSize * QualitySettings.lodBias / (2f * tan * lodHeight);
        return Mathf.Min(ActiveRadiusMax, .9f * cull);
    }

    bool Wants(Camera cam)
    {
        if (reading || woken == this) return true;  // N5: a woken FLOOR PLAN is ACTIVE wherever the camera is
        if (cam == null || screen == null || !screen.isActiveAndEnabled) return false;
        var centre = screen.PictureCentre;
        var eye = cam.transform.position;
        distance = Vector3.Distance(eye, centre);
        var radius = ActiveRadius(cam) + (raster != null ? RadiusSlack : 0f);
        if (distance > radius) return false;
        if (Vector3.Dot(screen.transform.forward, eye - centre) <= 0f) return false;   // its back or side
        return GeometryUtility.TestPlanesAABB(planes, new Bounds(centre, new Vector3(.35f, .35f, .35f)));
    }

    void LateUpdate()
    {
        if (all.Count > 0 && all[0] == this) TickAll();
    }

    /// <summary>Once per frame for every terminal: the clock's minute, the live set, renders of changed grids.</summary>
    static void TickAll()
    {
        if (Time.frameCount == tickFrame) return;
        tickFrame = Time.frameCount;
        clockWait -= Time.unscaledDeltaTime;
        if (clockWait <= 0f)
        {
            clockWait = 1f;
            var now = FrontRoomsTerminalContent.Now;
            var minute = now.Hour * 60 + now.Minute;
            if (minute != lastMinute)
            {
                lastMinute = minute;
                foreach (var t in all) if (t.machine != null) t.machine.Refresh();
            }
        }
        var cam = ViewCamera();
        if (cam != null) GeometryUtility.CalculateFrustumPlanes(cam, planes);
        ranked.Clear();
        foreach (var t in all)
        {
            if (!t.initialised) continue;
            t.wanted = t.Wants(cam);
            if (!t.wanted) continue;
            var i = 0;
            while (i < ranked.Count && Before(ranked[i], t)) i++;
            ranked.Insert(i, t);
        }
        var budget = LiveBudget;
        for (var i = 0; i < ranked.Count && i < budget; i++) ranked[i].EnsureLive();
        foreach (var t in all)
        {
            if (!t.initialised) continue;
            t.machine.PlanOffered = t.OffersPlanNow;      // N5: the item follows the map's hook (re-laid only on a change)
            t.RefreshRead();
            t.StepFaceReflection(Time.unscaledDeltaTime);
            t.motion.Advance(FrontRoomsInspect.Dt);         // the close-up's unscaled clock (a capture's fixed step too)
            t.TickBoot();                                   // the power-on: the tube's clock (the close-up's while read)
            t.Flush();
        }
        RaiseBootNotes();
        // the EXAMINE terminal extension: an aborted close-up ends the reading; the phone's surround follows the picture
        FrontRoomsInspectTerminal.Watch(Time.unscaledDeltaTime);
    }

    /// <summary>
    /// The player's view camera (Land fix, 2026-10-30): the EXAMINE rig's camera once known, else main's view camera
    /// (FrontRoomsHeldItem.ViewCamera: enabled, no target texture, the highest depth), else Camera.main, else any camera.
    /// The game's first-person camera is not tagged MainCamera, so Camera.main is null in play, and a bare Find could
    /// return another camera (a capture or preview camera): the glance would then never go ACTIVE.
    /// </summary>
    static Camera ViewCamera()
    {
        var cam = FrontRoomsInspect.RigCamera;
        if (cam != null && cam.isActiveAndEnabled) return cam;
        cam = FrontRoomsHeldItem.ViewCamera;
        if (cam != null) return cam;
        cam = Camera.main;
        if (cam != null) return cam;
        if (fallbackCamera == null || !fallbackCamera.isActiveAndEnabled) fallbackCamera = FindAnyObjectByType<Camera>();
        return fallbackCamera;
    }

    static bool Before(FrontRoomsTerminalScreen a, FrontRoomsTerminalScreen b)
    {
        if (a.reading != b.reading) return a.reading;
        if ((a == woken) != (b == woken)) return a == woken;
        if (a.Booting != b.Booting) return a.Booting;     // a boot or wake on its way: the moving picture keeps its slot first
        return a.distance <= b.distance;
    }
}
