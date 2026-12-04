using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.UI;

/// <summary>
/// The raised phone on screen (交互设计, 2026-12-03; research/interaction/phone/20_design.md D6-D8): a screen-space layer at a
/// fixed size at the bottom centre, drawn at the display's native resolution after upscaling, never shrinking with field of
/// view, its text the XAG 101 body height scaled by PHONE TEXT SIZE. A flat placeholder handset frames it until 游戏视觉's 3D
/// body does (DrawBezel = false). The screen: a status line (eight battery segments; LOW BATTERY or RECHARGE beside them;
/// the fixed NO SVC; the clock's date, today's month and day in 1990 as MM-DD-90), the content (Map, Notes, Documents, the
/// reader), soft keys MAP · NOTES · DOCS at the bottom. A backlit monochrome LCD: the colours and type are placeholders
/// until 平面视觉 · 信息设计 sets them.
///
/// Above the HUD (sorting order 50), under the touch controls (490) and every menu (100 and up); hidden under the pause
/// sheet and in a close-up. Nothing here reads, shows or varies with the Relay (rule 11).
/// </summary>
[AddComponentMenu("")]
public sealed class FrontRoomsPhoneView : MonoBehaviour
{
    // =================================================================== the contract's statics

    /// <summary>The placeholder handset around the screen. 游戏视觉 sets it false once its 3D body frames ScreenRect.</summary>
    public static bool DrawBezel = true;
    /// <summary>Reserved for an in-world screen (游戏视觉's choice, spec section 14): not drawn into yet.</summary>
    public static RenderTexture Target;
    /// <summary>The canvas order: above the HUD, under the touch controls and the menus.</summary>
    public const int SortingOrder = 50;

    static FrontRoomsPhoneView live;
    static FrontRoomsPhoneView preview;

    // =================================================================== palette (placeholder: a backlit monochrome LCD)

    internal static readonly Color LcdLit = new Color32(198, 218, 205, 255);
    internal static readonly Color LcdUnlit = new Color32(40, 48, 45, 255);
    internal static readonly Color LcdInk = new Color32(20, 32, 29, 255);
    static readonly Color BodyColor = new Color32(27, 28, 27, 255);
    static readonly Color BodyRim = new Color32(66, 68, 65, 255);
    static readonly Color WellColor = new Color32(7, 8, 8, 255);
    static readonly Color SlotColor = new Color32(11, 12, 11, 255);
    static Color InkA(float a) => new Color(LcdInk.r, LcdInk.g, LcdInk.b, a);

    static readonly float[] ZoomSteps = { .45f, .8f, 1.35f };
    const float StandStillSeconds = 1.5f;
    const float ReaderBlendSeconds = .2f;

    // =================================================================== metrics

    struct Metrics
    {
        public int fs, line, pad, statusH, softH, side, top, rule;
        public float charW;
        public Rect screen, body, antenna;
        public Vector2 view;
    }

    static float PointsPerInch()
    {
#if UNITY_ANDROID && !UNITY_EDITOR
        return 160f;
#else
#if UNITY_IOS && !UNITY_EDITOR
        // The player's own panel (contract section 4, review 12-03): Screen.dpi is its native pixels per inch and the
        // display scale its native pixels per point, so an iPad mini (326 ppi at 2x: 163 pt per inch) and a 326-ppi iPhone get
        // XAG 101's height too, not a full-size iPad's or a Pro's.
        var dpi = Screen.dpi;
        var scale = FrontRoomsHandheld.DisplayScale;
        if (dpi > 0f && scale > 0f) return dpi / scale;
#endif
        // Editor profiles, or a panel Unity cannot name: iPhone 460 ppi at 3x (153 pt per inch); iPad 264 ppi at 2x (132).
        // D7: 27.6 pt and 24 pt at 100 %.
        return FrontRoomsHandheld.IsTablet ? 132f : 153f;
#endif
    }

    /// <summary>100 % text in pixels: XAG 101's body height, 18 px at 1080 on desktop (with the height), 0.18 in on a handheld.</summary>
    static float BaseTextPixels(Vector2 view)
    {
        if (FrontRoomsHandheld.Active) return .18f * PointsPerInch() * Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        return 18f * view.y / 1080f;
    }

    static Metrics Measure(Vector2 view, Rect safe, bool reader, bool wide) =>
        Measure(view, safe, reader, wide, FrontRoomsPhoneSettings.TextPercent, FrontRoomsPhoneSettings.SizePercent);

    static Metrics Measure(Vector2 view, Rect safe, bool reader, bool wide, int textPercent, int sizePercent)
    {
        var m = new Metrics();
        m.view = view;
        m.fs = Mathf.Max(9, Mathf.RoundToInt(BaseTextPixels(view) * textPercent / 100f));
        // Dense Chinese, Japanese and Korean stay clear from 16 px on a desktop (FrontRoomsLanguage's MetaFloor).
        if (wide && !FrontRoomsHandheld.Active) m.fs = Mathf.Max(m.fs, 16);
        m.line = Mathf.RoundToInt(m.fs * 1.34f);
        m.pad = Mathf.Max(3, Mathf.RoundToInt(m.fs * .6f));
        m.charW = m.fs * .6f;
        m.rule = Mathf.Max(1, Mathf.RoundToInt(m.fs * .07f));
        m.statusH = m.line;
        m.softH = Mathf.RoundToInt(m.line * 1.25f);
        // D7: ten lines' worth at 100 % or 36 % of the view, whichever is more; PHONE SIZE scales it; the reader takes more.
        var want = Mathf.Max(m.statusH + m.softH + 7 * m.line + m.pad, .36f * view.y) * sizePercent / 100f;
        if (reader) want = Mathf.Max(want, m.statusH + m.softH + 16 * m.line + 2 * m.pad);
        var minW = 19f * m.charW + 2f * m.pad;
        var w0 = Mathf.Max(.75f * want, minW);
        m.side = Mathf.Clamp(Mathf.RoundToInt(w0 * .05f), 4, 48);
        m.top = Mathf.RoundToInt(m.side * 1.9f);
        var bottomGap = m.side + Mathf.RoundToInt(view.y * .012f);
        var maxH = safe.height - m.top - bottomGap - Mathf.RoundToInt(view.y * .02f);
        // The handset's screen keeps 3 : 4, so 游戏视觉's body frames it: when 19 columns need more width than 3 : 4 gives, the
        // phone comes closer (taller) rather than wider. It widens only where the safe height stops it, and never passes it
        // (status line, soft keys and one line at the least).
        var h = Mathf.Round(Mathf.Max(m.statusH + m.softH + m.line, Mathf.Min(Mathf.Max(Mathf.Max(want, minW / .75f), m.line * 6f), maxH)));
        var maxW = safe.width * .92f - 2f * m.side;
        var w = Mathf.Round(Mathf.Min(Mathf.Max(.75f * h, minW), maxW));
        m.screen = new Rect(Mathf.Round(safe.center.x - w * .5f), Mathf.Round(safe.yMin + bottomGap), w, h);
        m.body = Rect.MinMaxRect(m.screen.xMin - m.side, -m.side * 4f, m.screen.xMax + m.side, m.screen.yMax + m.top);
        var aw = Mathf.Max(4f, Mathf.Round(w * .075f));
        // The placeholder's antenna rises only as far as the safe area leaves above the body (on an iPhone the body reaches it).
        var ah = Mathf.Min(Mathf.Round(h * .13f), Mathf.Max(0f, Mathf.Round(safe.yMax - m.body.yMax - 2f)));
        m.antenna = new Rect(m.body.xMax - m.side - Mathf.Round(w * .12f) - aw, m.body.yMax - m.side, aw, ah + m.side);
        return m;
    }

    static Rect LerpRect(Rect a, Rect b, float t) =>
        Rect.MinMaxRect(Mathf.Round(Mathf.Lerp(a.xMin, b.xMin, t)), Mathf.Round(Mathf.Lerp(a.yMin, b.yMin, t)),
            Mathf.Round(Mathf.Lerp(a.xMax, b.xMax, t)), Mathf.Round(Mathf.Lerp(a.yMax, b.yMax, t)));

    // =================================================================== build

    sealed class SoftKey
    {
        public RectTransform rt;
        public Image bg, dot;
        public Text label;
    }

    sealed class Row
    {
        public RectTransform rt;
        public Image bg, dot;
        public readonly List<Text> lines = new List<Text>();
        public readonly List<Image> strikes = new List<Image>();
        public float y, h;
        public FrontRoomsPhoneDocument doc;
    }

    sealed class Tag
    {
        public RectTransform rt;
        public Image bg;
        public Text label;
        public GridCoord room;
        public int stamp;
    }

    sealed class Finger
    {
        public int id;
        public Vector2 start, last;
        public float startTime;
        public int target;
        public int index;
        public bool moved;
        // Part of a two-finger pinch: its lift is never a tap, even when this finger stayed still (review 12-03).
        public bool gesture;
        public float scrollStart;
        public Vector2 centreStart;
    }

    // Touch and pointer targets.
    const int TNone = 0, TBezel = 1, TSoft = 2, TFloorLeft = 3, TFloorRight = 4, TFloorLabel = 5, TZoomMinus = 6, TZoomPlus = 7,
        TStamp = 8, TMap = 9, TList = 10, TReader = 11;
    const int PointerId = -100;

    bool isPreview;
    FrontRoomsPhoneRecords records;
    RectTransform root, phone, screen;
    Canvas canvas;
    // Plex Mono, or the language's face for Plex Mono's role (FrontRoomsLanguage.MetaFaceOf: Noto for Chinese, Japanese,
    // Korean); every Text is kept with its weight so a change of language re-dresses it.
    Font plexRegular, plexMedium, regular, medium;
    FrontRoomsLanguage.Language builtLanguage;
    bool wideFace;
    readonly Dictionary<Text, bool> textBold = new Dictionary<Text, bool>();
    Image shadow, rim, body, slot, antennaRim, antennaBody, well, field;
    Image batTop, batBottom, batLeft, batRight, batNub, statusRule, softRule;
    readonly Image[] segs = new Image[FrontRoomsPhone.SegmentCount];
    Text dateText, warnText, svcText;
    Image warnBg;
    float statusX0, statusX1;
    // What the status line was last fitted for, compared field by field (review 12-03: no key string made every frame).
    bool statusValid;
    string statusWord, statusDate, statusSvc;
    bool statusWrong;
    float statusRoom;
    readonly SoftKey[] keys = new SoftKey[3];
    readonly Image[] keySeps = new Image[2];
    RectTransform mapPage, mapViewport, mapOverlay, tagLayer;
    FrontRoomsPhoneMapGraphic mapGraphic;
    Image floorLeft, floorRight, arrow;
    Text floorLabel, mapEmpty;
    Image zoomMinusBg, zoomMinusBar, zoomPlusBg, zoomPlusH, zoomPlusV;
    Image zoomMinusEdge, zoomPlusEdge;
    readonly SoftKey[] stampKeys = new SoftKey[4];
    readonly List<Tag> tags = new List<Tag>();
    int tagsUsed;
    RectTransform listPage, listViewport, listContent;
    Text listTitle, listCount, listEmpty;
    Image listRule, listBar;
    readonly List<Row> rows = new List<Row>();
    int rowsUsed;
    RectTransform readerPage, readerViewport, readerContent;
    readonly List<Text> readerHead = new List<Text>();
    readonly List<Text> readerLines = new List<Text>();
    Image readerRule, readerBar;
    RectTransform toast;
    Image toastBg;
    readonly List<Text> toastLines = new List<Text>();
    RectTransform pointer;
    Image pointerEdge, pointerFill;
    Image scan, glare, dim, dead, deadGlare;
    CanvasGroup screenGroup;
    // The ink's opacity over 游戏视觉's panel (its 12-03 split).
    const float InkOnlyAlpha = .92f;

    // state
    Metrics m, mNormal, mReader;
    bool metricsValid;
    Vector2 lastView;
    Rect lastSafe;
    int lastSettings = -1;
    FrontRoomsPhonePage page = FrontRoomsPhonePage.Map;
    int mapFloor = 1;
    bool follow = true;
    Vector2 centre;
    int zoom = 1;
    int stampArmed = -1;
    int selNotes, selDocs;
    float scrollNotes, scrollDocs;
    bool navKeys;
    FrontRoomsPhoneDocument readerDoc;
    float readerScroll, readerContentH, readerViewH, readerHeadH;
    float readerBlend;
    float toastUntil = -10f;
    string toastText = string.Empty;
    float drawLift;
    float lowerStartLift, lowerStartAt = -10f;
    bool wasRaised;
    bool laidBezel = true;
    int builtListVersion = -1, builtListPage = -1, builtListWidth = -1, builtListSel = -1, builtListFs = -1;
    bool builtListNav;
    int builtReaderFs = -1, builtReaderWidth = -1;
    FrontRoomsPhoneDocument builtReaderDoc;
    float listContentH, listViewH;
    readonly List<FrontRoomsPhoneDocument> items = new List<FrontRoomsPhoneDocument>();
    readonly List<int> floorsShown = new List<int>();
    readonly List<string> wrap = new List<string>();
    readonly List<string> wrapMeta = new List<string>();
    readonly Dictionary<int, Finger> fingers = new Dictionary<int, Finger>();
    float pinchSpread;
    float clockAt = -10f;
    // the desktop pointer (hold the right mouse button)
    bool pointerOn;
    Vector2 pointerPos;
    float rmbDownAt;
    float rmbTravel;
    bool lmbDown;
    // wheel and d-pad stepping
    bool wheelArmed = true;
    float wheelAt = -10f;
    int padHeldDir;
    float padRepeatAt;
    // the low warning and phone events
    static float warnAt = -10f;
    static int warnFrame = -10;
    static bool pendingEvent;
    static FrontRoomsPhoneEvent pendingKind;
    static float pendingSeconds, pendingAt;
    static string pendingText;
    bool eventOn;
    FrontRoomsPhoneEvent eventKind;
    float eventUntil;
    string eventText;
    int garbleSeed;
    int garbleAnchoredSeed = -1;
    Vector2 garbleAnchor, garbleSpread;
    // the preview (设置菜单's picture column)
    RectTransform previewParent;
    Rect previewRect;
    float previewStarted;
    int previewPage = -1;
    FrontRoomsLanguage.Language sampleLanguage;

    // =================================================================== lifetime (the host)

    internal void Begin()
    {
        live = this;
        isPreview = false;
        records = FrontRoomsPhone.Records;
        var go = new GameObject("Phone view", typeof(RectTransform));
        go.transform.SetParent(transform, false);
        canvas = go.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = SortingOrder;
        var scaler = go.AddComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ConstantPixelSize;
        scaler.scaleFactor = 1f;
        scaler.referencePixelsPerUnit = 100f;
        root = (RectTransform)go.transform;
        Build();
        mapFloor = records.CurrentFloor;
        canvas.enabled = false;
    }

    internal void Finish()
    {
        if (live == this) live = null;
        fingers.Clear();
        if (canvas != null) Destroy(canvas.gameObject);
        canvas = null;
    }

    void OnDestroy()
    {
        if (live == this) live = null;
        if (preview == this) preview = null;
    }

    internal void FloorChanged(int floor)
    {
        mapFloor = floor;
        follow = true;
        stampArmed = -1;
    }

    /// <summary>A raise begins (FrontRoomsPhone.Raise): the map opens on the floor the player is on (spec: "The map opens on
    /// the current floor"; review 12-03: it reopened on the last floor browsed). The pan stays while the floor does.
    /// RaiseOnMap's own floor follows in the same call and wins.</summary>
    internal static void RaiseBegins()
    {
        var v = live;
        if (v == null || v.records == null) return;
        var floor = v.records.CurrentFloor;
        if (v.mapFloor == floor) return;
        v.mapFloor = floor;
        v.follow = true;
        v.stampArmed = -1;
    }

    // =================================================================== the preview (设置菜单, CONTRACT section 4)

    /// <summary>设置菜单's preview (IA section 8): the raised phone at the current settings on a fixed sample screen (a stored
    /// plan on the Map with the facing arrow, a long note, the documents), reading and changing nothing of the run: no drain,
    /// no events, no input, no sound. <paramref name="rect"/>, in <paramref name="parent"/>'s local space, stands for the
    /// player's whole screen: the screen is scaled into it and stands at its bottom centre, so the phone keeps its in-game
    /// share and PHONE SIZE shows; with the whole screen as rect the phone sits exactly where the game draws it. Nothing
    /// opaque is drawn behind it. The three screens take turns every 2.6 s (the Map only with reduced motion). A second call
    /// replaces the first; <c>Preview(null, default)</c> removes it.</summary>
    public static void Preview(RectTransform parent, Rect rect) => PreviewOn(parent, rect, -1);

    /// <summary>The preview holding one screen: Notes (the long note) suits PHONE TEXT SIZE, the Map the other rows.</summary>
    public static void Preview(RectTransform parent, Rect rect, FrontRoomsPhonePage screen) => PreviewOn(parent, rect, (int)screen);

    static void PreviewOn(RectTransform parent, Rect rect, int screenIndex)
    {
        if (parent == null)
        {
            if (preview != null) Destroy(preview.gameObject);
            preview = null;
            return;
        }
        if (preview == null || preview.previewParent != parent)
        {
            if (preview != null) Destroy(preview.gameObject);
            var go = new GameObject("Phone preview", typeof(RectTransform));
            var rt = (RectTransform)go.transform;
            rt.SetParent(parent, false);
            rt.anchorMin = rt.anchorMax = new Vector2(.5f, .5f);
            rt.pivot = Vector2.zero;
            go.AddComponent<RectMask2D>();
            preview = go.AddComponent<FrontRoomsPhoneView>();
            preview.isPreview = true;
            preview.previewParent = parent;
            preview.root = rt;
            preview.records = SampleRecords();
            preview.sampleLanguage = FrontRoomsLanguage.Current;
            preview.mapFloor = 1;
            preview.previewStarted = Time.unscaledTime;
            preview.Build();
        }
        preview.previewRect = rect;
        preview.previewPage = screenIndex;
        // Placed now, not at the next LateUpdate: a call made after this frame's LateUpdate (or a moving picture column)
        // would otherwise show one frame of the unplaced build (review 12-03). LateUpdate draws it again, harmlessly.
        preview.DrawPreview();
    }

    static FrontRoomsPhoneRecords SampleRecords()
    {
        var r = new FrontRoomsPhoneRecords();
        var plan = new FrontRoomsPhonePlan { floor = 1, source = "preview" };
        var cells = new List<FrontRoomsPhoneCell>();
        // Three rooms and a corridor, as a read plan shows them.
        AddRoom(cells, 0, 0, 4, 3, new GridCoord(0, 0));
        AddRoom(cells, 4, 1, 5, 1, new GridCoord(1, 0));
        AddRoom(cells, 9, 0, 3, 4, new GridCoord(2, 0));
        AddRoom(cells, 0, 3, 4, 3, new GridCoord(3, 0));
        Door(cells, new GridCoord(3, 1), 0);
        Door(cells, new GridCoord(8, 1), 0);
        Door(cells, new GridCoord(1, 2), 1);
        Window(cells, new GridCoord(10, 3), 1);
        plan.cells = cells.ToArray();
        plan.route = new[] { new GridCoord(1, 4), new GridCoord(1, 3), new GridCoord(1, 2), new GridCoord(2, 1), new GridCoord(3, 1),
            new GridCoord(4, 1), new GridCoord(6, 1), new GridCoord(8, 1), new GridCoord(9, 1), new GridCoord(10, 2) };
        plan.exits = new[] { new GridCoord(11, 3) };
        plan.hasYouAreHere = true;
        plan.youAreHere = new GridCoord(1, 4);
        r.StorePlan(plan);
        r.EnterRoom(1, new GridCoord(3, 0), "ROOM", null);
        r.EnterRoom(1, new GridCoord(0, 0), "OFFICE", null);
        r.ToggleStamp(1, new GridCoord(2, 0), FrontRoomsPhoneStamp.Key);
        // Two real sheets, every word from the language tables (review 12-03), their notes copied as 97 section 4.1 copies
        // a plan's: the LEVEL, then item 4. The B1 sheet's is the long note PHONE TEXT SIZE reflows.
        r.FileDocument(new FrontRoomsPhoneDocument
        {
            id = "preview:plan0", kind = FrontRoomsPhoneDocKind.Plan, title = FrontRoomsLanguage.T("EVACUATION PLAN · LEVEL 0"),
            floor = 1, roomName = "STAIR A", note = PlanNote(1, "4 EXIT BY STAIR, ONE FLOOR DOWN.")
        });
        r.FileDocument(new FrontRoomsPhoneDocument
        {
            id = "preview:plan1", kind = FrontRoomsPhoneDocKind.Plan, title = FrontRoomsLanguage.T("EVACUATION PLAN · LEVEL B1"),
            floor = 2, roomName = "LANDING", note = PlanNote(2, "4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.")
        });
        return r;
    }

    /// <summary>A plan's note as 97 section 4.1 copies it: its LEVEL, " · ", then its item 4 without the "4 ".</summary>
    static string PlanNote(int floor, string itemRow)
    {
        var item = FrontRoomsLanguage.T(itemRow);
        if (item.StartsWith("4 ", StringComparison.Ordinal)) item = item.Substring(2);
        return FrontRooms3DGame.FloorLabel(floor) + " · " + item;
    }

    static void AddRoom(List<FrontRoomsPhoneCell> cells, int x0, int y0, int w, int h, GridCoord room)
    {
        for (var y = y0; y < y0 + h; y++)
            for (var x = x0; x < x0 + w; x++)
                cells.Add(new FrontRoomsPhoneCell(new GridCoord(x, y), room,
                    x == x0 + w - 1 ? EdgeKind.Wall : EdgeKind.Open, y == y0 + h - 1 ? EdgeKind.Wall : EdgeKind.Open,
                    x == x0 ? EdgeKind.Wall : EdgeKind.Open, y == y0 ? EdgeKind.Wall : EdgeKind.Open));
    }

    static void Door(List<FrontRoomsPhoneCell> cells, GridCoord at, int side) => SetEdge(cells, at, side, EdgeKind.Door);

    static void Window(List<FrontRoomsPhoneCell> cells, GridCoord at, int side) => SetEdge(cells, at, side, EdgeKind.Window);

    static void SetEdge(List<FrontRoomsPhoneCell> cells, GridCoord at, int side, EdgeKind kind)
    {
        for (var i = 0; i < cells.Count; i++)
        {
            var c = cells[i];
            if (c.cell != at) continue;
            if (side == 0) c.east = kind; else if (side == 1) c.north = kind; else if (side == 2) c.west = kind; else c.south = kind;
            cells[i] = c;
        }
    }

    // =================================================================== build

    static RectTransform Node(string name, Transform parent)
    {
        var go = new GameObject(name, typeof(RectTransform));
        var rt = (RectTransform)go.transform;
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = Vector2.zero;
        rt.pivot = Vector2.zero;
        return rt;
    }

    static RectTransform Stretch(string name, Transform parent)
    {
        var rt = Node(name, parent);
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.pivot = new Vector2(.5f, .5f);
        rt.offsetMin = rt.offsetMax = Vector2.zero;
        return rt;
    }

    static Image Img(string name, Transform parent, Color color, Sprite sprite = null)
    {
        var rt = Node(name, parent);
        var img = rt.gameObject.AddComponent<Image>();
        img.sprite = sprite != null ? sprite : FrontRoomsPhoneSprites.Solid;
        img.color = color;
        img.raycastTarget = false;
        return img;
    }

    Text Txt(string name, Transform parent, bool bold, TextAnchor anchor)
    {
        var rt = Node(name, parent);
        var t = rt.gameObject.AddComponent<Text>();
        t.font = bold ? medium : regular;
        textBold[t] = bold;
        t.supportRichText = false;
        t.raycastTarget = false;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.verticalOverflow = VerticalWrapMode.Overflow;
        t.alignment = anchor;
        t.color = LcdInk;
        return t;
    }

    static void Place(RectTransform rt, float x, float y, float w, float h)
    {
        rt.anchoredPosition = new Vector2(Mathf.Round(x), Mathf.Round(y));
        rt.sizeDelta = new Vector2(Mathf.Max(0f, Mathf.Round(w)), Mathf.Max(0f, Mathf.Round(h)));
    }

    static void Place(Graphic g, float x, float y, float w, float h) => Place(g.rectTransform, x, y, w, h);

    static void Place(RectTransform rt, Rect r) => Place(rt, r.x, r.y, r.width, r.height);

    static void Place(Graphic g, Rect r) => Place(g.rectTransform, r);

    static void Round(Image img, float radiusPx)
    {
        var tex = Mathf.Clamp(Mathf.RoundToInt(Mathf.Max(2f, radiusPx)), 2, 32);
        img.sprite = FrontRoomsPhoneSprites.Rounded(tex);
        img.type = Image.Type.Sliced;
        img.pixelsPerUnitMultiplier = tex / Mathf.Max(.5f, radiusPx);
    }

    void Build()
    {
        plexRegular = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        plexMedium = Resources.Load<Font>("Fonts/IBMPlexMono-Medium");
        if (plexRegular == null) plexRegular = Resources.GetBuiltinResource<Font>("LegacyRuntime.ttf");
        if (plexMedium == null) plexMedium = plexRegular;
        PickFaces();

        phone = Node("Phone", root);
        shadow = Img("shadow", phone, new Color(0f, 0f, 0f, .42f));
        antennaRim = Img("antenna rim", phone, BodyRim);
        antennaBody = Img("antenna", phone, BodyColor);
        rim = Img("body rim", phone, BodyRim);
        body = Img("body", phone, BodyColor);
        slot = Img("earpiece", phone, SlotColor);
        well = Img("screen well", phone, WellColor);

        screen = Node("Screen", phone);
        screen.gameObject.AddComponent<RectMask2D>();
        screenGroup = screen.gameObject.AddComponent<CanvasGroup>();
        field = Img("lcd", screen, LcdLit);

        // pages
        mapPage = Node("Map", screen);
        floorLeft = Img("floor left", mapPage, LcdInk, FrontRoomsPhoneSprites.Triangle);
        floorLeft.rectTransform.pivot = new Vector2(.5f, .5f);
        floorLeft.rectTransform.localRotation = Quaternion.Euler(0f, 0f, 180f);
        floorRight = Img("floor right", mapPage, LcdInk, FrontRoomsPhoneSprites.Triangle);
        floorRight.rectTransform.pivot = new Vector2(.5f, .5f);
        floorLabel = Txt("floor", mapPage, true, TextAnchor.MiddleCenter);
        mapViewport = Node("Map view", mapPage);
        mapViewport.gameObject.AddComponent<RectMask2D>();
        var graphicRt = Stretch("plan", mapViewport);
        mapGraphic = graphicRt.gameObject.AddComponent<FrontRoomsPhoneMapGraphic>();
        mapGraphic.raycastTarget = false;
        mapGraphic.color = Color.white;
        mapGraphic.Ink = LcdInk;
        mapGraphic.Field = LcdLit;
        mapOverlay = Stretch("marks", mapViewport);
        tagLayer = Stretch("stamps", mapOverlay);
        arrow = Img("facing", mapOverlay, LcdInk, FrontRoomsPhoneSprites.Triangle);
        arrow.rectTransform.anchorMin = arrow.rectTransform.anchorMax = new Vector2(.5f, .5f);
        arrow.rectTransform.pivot = new Vector2(.5f, .5f);
        mapEmpty = Txt("empty", mapViewport, false, TextAnchor.MiddleCenter);
        zoomMinusEdge = Img("zoom - edge", mapViewport, LcdInk);
        zoomMinusBg = Img("zoom -", mapViewport, LcdLit);
        zoomMinusBar = Img("zoom - bar", mapViewport, LcdInk);
        zoomPlusEdge = Img("zoom + edge", mapViewport, LcdInk);
        zoomPlusBg = Img("zoom +", mapViewport, LcdLit);
        zoomPlusH = Img("zoom + h", mapViewport, LcdInk);
        zoomPlusV = Img("zoom + v", mapViewport, LcdInk);
        for (var i = 0; i < stampKeys.Length; i++) stampKeys[i] = MakeKey("stamp " + i, mapPage);

        listPage = Node("List", screen);
        listTitle = Txt("title", listPage, true, TextAnchor.MiddleLeft);
        listCount = Txt("count", listPage, false, TextAnchor.MiddleRight);
        listRule = Img("rule", listPage, InkA(.4f));
        listViewport = Node("rows", listPage);
        listViewport.gameObject.AddComponent<RectMask2D>();
        listContent = Node("content", listViewport);
        listContent.anchorMin = listContent.anchorMax = new Vector2(0f, 1f);
        listContent.pivot = new Vector2(0f, 1f);
        listEmpty = Txt("empty", listPage, false, TextAnchor.MiddleCenter);
        listBar = Img("scroll", listPage, InkA(.55f));

        readerPage = Node("Reader", screen);
        readerViewport = Node("text", readerPage);
        readerViewport.gameObject.AddComponent<RectMask2D>();
        readerContent = Node("content", readerViewport);
        readerRule = Img("rule", readerContent, InkA(.45f));
        readerBar = Img("scroll", readerPage, InkA(.55f));

        // status line
        batTop = Img("battery top", screen, LcdInk);
        batBottom = Img("battery bottom", screen, LcdInk);
        batLeft = Img("battery left", screen, LcdInk);
        batRight = Img("battery right", screen, LcdInk);
        batNub = Img("battery nub", screen, LcdInk);
        for (var i = 0; i < segs.Length; i++) segs[i] = Img("segment " + (i + 1), screen, LcdInk);
        warnBg = Img("warning", screen, LcdInk);
        warnText = Txt("warning word", screen, true, TextAnchor.MiddleCenter);
        warnText.color = LcdLit;
        svcText = Txt("no service", screen, false, TextAnchor.MiddleLeft);
        dateText = Txt("date", screen, false, TextAnchor.MiddleRight);
        statusRule = Img("status rule", screen, InkA(.4f));

        // soft keys
        softRule = Img("soft rule", screen, InkA(.55f));
        for (var i = 0; i < keys.Length; i++) keys[i] = MakeKey("soft key " + i, screen);
        for (var i = 0; i < keys.Length; i++)
        {
            keys[i].dot = Img("unread", keys[i].rt, LcdInk);
            keys[i].dot.enabled = false;
        }
        for (var i = 0; i < keySeps.Length; i++) keySeps[i] = Img("soft sep", screen, InkA(.4f));

        toast = Node("toast", screen);
        toastBg = Img("bg", toast, LcdInk);

        pointer = Node("pointer", screen);
        pointerEdge = Img("edge", pointer, LcdLit, FrontRoomsPhoneSprites.Pointer(true));
        pointerFill = Img("fill", pointer, LcdInk, FrontRoomsPhoneSprites.Pointer(false));
        pointer.gameObject.SetActive(false);

        scan = Img("scanlines", screen, InkA(.06f));
        scan.type = Image.Type.Tiled;
        glare = Img("glare", screen, new Color(1f, 1f, 1f, .1f), FrontRoomsPhoneSprites.Glare);
        dim = Img("backlight", screen, new Color(0f, .01f, .01f, 0f));
        dead = Img("dead", screen, LcdUnlit);
        deadGlare = Img("dead glare", dead.rectTransform, new Color(1f, 1f, 1f, .05f), FrontRoomsPhoneSprites.Glare);
        dead.enabled = false;
        deadGlare.enabled = false;
        metricsValid = false;
    }

    void PickFaces()
    {
        builtLanguage = FrontRoomsLanguage.Current;
        regular = FrontRoomsLanguage.MetaFaceOf(builtLanguage, plexRegular);
        wideFace = regular != plexRegular;
        medium = wideFace ? regular : plexMedium;
        foreach (var pair in textBold) if (pair.Key != null) pair.Key.font = pair.Value ? medium : regular;
    }

    SoftKey MakeKey(string name, Transform parent)
    {
        var k = new SoftKey();
        k.rt = Node(name, parent);
        k.bg = Img("bg", k.rt, LcdInk);
        k.label = Txt("label", k.rt, true, TextAnchor.MiddleCenter);
        return k;
    }

    // =================================================================== layout

    void Layout(Metrics mm)
    {
        m = mm;
        var fs = m.fs;
        Place(phone, 0f, 0f, m.view.x, m.view.y);
        // The settings preview always shows the placeholder handset: 游戏视觉's 3D body is not in the settings page. With the
        // body in, its 3D panel is the LCD (系统设计 21:26: the body, the LCD and backlight in 3D, glare and scanlines are
        // 游戏视觉's): the layer draws the ink alone (DrawFrame).
        var drawBody = DrawBezel || isPreview;
        laidBezel = DrawBezel;
        field.enabled = drawBody;
        shadow.enabled = rim.enabled = body.enabled = slot.enabled = antennaRim.enabled = antennaBody.enabled = well.enabled = drawBody;
        var radius = m.side * 1.35f;
        var shadowGrow = Mathf.Round(m.side * .7f);
        Place(shadow, m.body.x - shadowGrow + m.side * .25f, m.body.y - shadowGrow - m.side * .35f, m.body.width + 2f * shadowGrow, m.body.height + 2f * shadowGrow);
        Round(shadow, radius + shadowGrow);
        Place(rim, m.body);
        Round(rim, radius);
        var edge = Mathf.Max(1f, Mathf.Round(m.side * .12f));
        Place(body, m.body.x + edge, m.body.y, m.body.width - 2f * edge, m.body.height - edge);
        Round(body, Mathf.Max(1f, radius - edge));
        Place(antennaRim, m.antenna);
        Round(antennaRim, m.antenna.width * .5f);
        Place(antennaBody, m.antenna.x + edge, m.antenna.y, m.antenna.width - 2f * edge, m.antenna.height - edge);
        Round(antennaBody, Mathf.Max(1f, m.antenna.width * .5f - edge));
        var slotW = Mathf.Round(m.screen.width * .22f);
        var slotH = Mathf.Max(2f, Mathf.Round(m.side * .32f));
        Place(slot, m.screen.center.x - slotW * .5f, m.screen.yMax + (m.top - slotH) * .5f, slotW, slotH);
        Round(slot, slotH * .5f);
        var wellGrow = Mathf.Max(2f, Mathf.Round(m.side * .28f));
        Place(well, m.screen.x - wellGrow, m.screen.y - wellGrow, m.screen.width + 2f * wellGrow, m.screen.height + 2f * wellGrow);
        Round(well, Mathf.Max(2f, m.side * .45f));

        Place(screen, m.screen);
        var W = m.screen.width;
        var H = m.screen.height;
        Place(field, 0f, 0f, W, H);
        Round(field, Mathf.Max(1f, m.side * .25f));

        // status line
        var b = Mathf.Max(1f, Mathf.Round(fs * .07f));
        var g = Mathf.Max(1f, Mathf.Round(fs * .08f));
        var segW = Mathf.Max(2f, Mathf.Round(fs * .3f));
        var battH = Mathf.Max(6f, Mathf.Round(fs * .64f));
        var battW = 2f * b + 2f * g + segs.Length * segW + (segs.Length - 1) * g;
        var bx = m.pad;
        var by = Mathf.Round(H - m.statusH + (m.statusH - battH) * .5f);
        Place(batTop, bx, by + battH - b, battW, b);
        Place(batBottom, bx, by, battW, b);
        Place(batLeft, bx, by, b, battH);
        Place(batRight, bx + battW - b, by, b, battH);
        var nubW = Mathf.Max(2f, b * 2f);
        var nubH = Mathf.Round(battH * .44f);
        Place(batNub, bx + battW, by + (battH - nubH) * .5f, nubW, nubH);
        for (var i = 0; i < segs.Length; i++) Place(segs[i], bx + b + g + i * (segW + g), by + b + g, segW, battH - 2f * (b + g));
        // The words after the battery's nub and the date at the right edge: DrawStatus fits them.
        statusX0 = bx + battW + nubW;
        statusX1 = W - Mathf.Round(m.pad * .6f);
        dateText.fontSize = warnText.fontSize = svcText.fontSize = fs;
        statusValid = false;
        Place(statusRule, 0f, H - m.statusH - m.rule, W, m.rule);

        LayoutSoftKeys();

        // the content between them
        var c0 = m.softH + m.rule;
        var c1 = H - m.statusH - m.rule;
        Place(mapPage, 0f, c0, W, c1 - c0);
        Place(listPage, 0f, c0, W, c1 - c0);
        Place(readerPage, 0f, c0, W, c1 - c0);
        LayoutMap(W, c1 - c0);
        LayoutList(W, c1 - c0);
        LayoutReader(W, c1 - c0);

        Place(toast, 0f, c0, W, c1 - c0);
        toastBuiltFor = null;
        var pointerSize = Mathf.Round(fs * 1.1f);
        pointerEdge.rectTransform.pivot = pointerFill.rectTransform.pivot = new Vector2(3f / 48f, 1f - 3f / 48f);
        Place(pointerEdge, 0f, 0f, pointerSize, pointerSize);
        Place(pointerFill, 0f, 0f, pointerSize, pointerSize);

        // effects: scanlines every few pixels at the LCD's own pitch, the glare across the top-left
        var pitch = Mathf.Clamp(Mathf.RoundToInt(fs / 7f), 2, 12);
        scan.sprite = FrontRoomsPhoneSprites.Scanlines(pitch, Mathf.Max(1, pitch / 3));
        scan.pixelsPerUnitMultiplier = 1f;
        Place(scan, 0f, 0f, W, H);
        Place(glare, 0f, Mathf.Round(H * .3f), Mathf.Round(W * .8f), Mathf.Round(H * .7f));
        Place(dim, 0f, 0f, W, H);
        Place(dead, 0f, 0f, W, H);
        Place(deadGlare, 0f, Mathf.Round(H * .3f), Mathf.Round(W * .8f), Mathf.Round(H * .7f));

        builtListVersion = -1;
        builtReaderDoc = null;
    }

    bool softReaderLayout;

    // The soft keys: equal thirds while each word fits its third with a column to spare; else each key's share follows its
    // word (叙事设计 12-03: the longest is 7 letters, de NOTIZEN and ru ЗАМЕТКИ, which equal thirds clipped at 19 columns).
    // The words come from the tables once per layout and the labels once per change of keys (review 12-03: none a frame).
    readonly float[] keyX = new float[4];
    readonly string[] softWords = new string[3];
    readonly string[] softLabels = new string[3];
    int softLabelsFor = -1;
    bool softLabelsHints;
    string readerLabel = string.Empty;
    int readerLabelFor = -1, readerLabelColumns = -1, readerLabelMode = -9;

    void LayoutSoftKeys()
    {
        var W = m.screen.width;
        Place(softRule, 0f, m.softH, W, m.rule);
        softWords[0] = FrontRoomsLanguage.T("MAP");
        softWords[1] = FrontRoomsLanguage.T("NOTES");
        softWords[2] = FrontRoomsLanguage.T("DOCS");
        var third = Mathf.Floor(W / keys.Length);
        var even = true;
        var total = 0f;
        for (var i = 0; i < keys.Length; i++)
        {
            var need = (Width(softWords[i]) + 1) * m.charW;
            if (need > third) even = false;
            total += need;
        }
        keyX[0] = 0f;
        for (var i = 0; i < keys.Length; i++)
            keyX[i + 1] = i == keys.Length - 1 ? W
                : even ? (i + 1) * third : Mathf.Round(keyX[i] + W * (Width(softWords[i]) + 1) * m.charW / Mathf.Max(1f, total));
        for (var i = 0; i < keys.Length; i++)
        {
            var x = keyX[i];
            var w = keyX[i + 1] - x;
            keys[i].rt.gameObject.SetActive(true);
            Place(keys[i].rt, x, 0f, w, m.softH);
            Place(keys[i].bg, 0f, 0f, w, m.softH);
            keys[i].label.fontSize = m.fs;
            Place(keys[i].label, 0f, 0f, w, m.softH);
            var dotS = Mathf.Max(3f, Mathf.Round(m.fs * .3f));
            Place(keys[i].dot, w - dotS - m.pad * .5f, m.softH - dotS - m.pad * .4f, dotS, dotS);
        }
        for (var i = 0; i < keySeps.Length; i++) Place(keySeps[i], keyX[i + 1], Mathf.Round(m.softH * .2f), m.rule, Mathf.Round(m.softH * .6f));
        softReaderLayout = false;
        softLabelsFor = -1;
        readerLabelFor = -1;
    }

    int SoftKeyAt(float x)
    {
        for (var i = 0; i < keys.Length - 1; i++) if (x < keyX[i + 1]) return i;
        return keys.Length - 1;
    }

    Rect mapView, zoomMinusRect, zoomPlusRect, floorLeftRect, floorRightRect, floorLabelRect, stampBarRect;
    readonly Rect[] stampRects = new Rect[4];
    bool stampInitials;
    // Made once per layout (review 12-03): the stamp bar's words or initials, the placed tags' initials, the floor's name
    // and the empty map's words.
    readonly string[] stampLabel = new string[4];
    readonly string[] stampInitialText = new string[4];
    int floorLabelFor = int.MinValue;
    bool mapEmptyBuilt;

    void LayoutMap(float W, float H)
    {
        var fs = m.fs;
        var line = m.line;
        // the floor switcher on top
        var tri = Mathf.Round(fs * .62f);
        var headY = H - line;
        floorLeftRect = new Rect(0f, headY, m.pad * 2f + tri, line);
        floorRightRect = new Rect(W - m.pad * 2f - tri, headY, m.pad * 2f + tri, line);
        floorLabelRect = new Rect(floorLeftRect.xMax, headY, floorRightRect.xMin - floorLeftRect.xMax, line);
        floorLeft.rectTransform.anchoredPosition = new Vector2(Mathf.Round(m.pad + tri * .5f), Mathf.Round(headY + line * .5f));
        floorLeft.rectTransform.sizeDelta = new Vector2(tri, tri);
        floorRight.rectTransform.anchoredPosition = new Vector2(Mathf.Round(W - m.pad - tri * .5f), Mathf.Round(headY + line * .5f));
        floorRight.rectTransform.sizeDelta = new Vector2(tri, tri);
        floorLabel.fontSize = fs;
        Place(floorLabel, floorLabelRect);

        // the stamps along the bottom: DOOR KEY NOTE ?, or their initials when the screen is narrow
        var barH = line + Mathf.Round(m.pad * .3f);
        stampBarRect = new Rect(0f, 0f, W, barH);
        string[] words = { StampWord(0), StampWord(1), StampWord(2), StampWord(3) };
        var gap = Mathf.Round(m.pad * .5f);
        var total = 0f;
        for (var i = 0; i < 4; i++) total += (Width(words[i]) + 1) * m.charW;
        total += 3f * gap;
        stampInitials = total > W - 2f * m.pad;
        for (var i = 0; i < 4; i++)
        {
            stampInitialText[i] = Initial(words[i]);
            stampLabel[i] = stampInitials ? stampInitialText[i] : words[i];
        }
        floorLabelFor = int.MinValue;
        mapEmptyBuilt = false;
        float x = m.pad;
        if (stampInitials)
        {
            var each = Mathf.Floor((W - 2f * m.pad - 3f * gap) / 4f);
            for (var i = 0; i < 4; i++) { stampRects[i] = new Rect(x, Mathf.Round(m.pad * .15f), each, line); x += each + gap; }
        }
        else
        {
            var spare = Mathf.Max(0f, (W - 2f * m.pad - total) / 4f);
            for (var i = 0; i < 4; i++)
            {
                var w = Mathf.Round((Width(words[i]) + 1) * m.charW + spare);
                stampRects[i] = new Rect(Mathf.Round(x), Mathf.Round(m.pad * .15f), w, line);
                x += w + gap;
            }
        }
        for (var i = 0; i < 4; i++)
        {
            var k = stampKeys[i];
            Place(k.rt, stampRects[i]);
            Place(k.bg, 0f, 0f, stampRects[i].width, stampRects[i].height);
            Round(k.bg, Mathf.Max(1f, fs * .12f));
            k.label.fontSize = fs;
            Place(k.label, 0f, 0f, stampRects[i].width, stampRects[i].height);
        }

        // the plan between them
        var vy = barH + Mathf.Round(m.pad * .25f);
        mapView = new Rect(Mathf.Round(m.pad * .5f), vy, W - 2f * Mathf.Round(m.pad * .5f), headY - Mathf.Round(m.pad * .2f) - vy);
        Place(mapViewport, mapView);
        mapEmpty.fontSize = fs;
        Place(mapEmpty, 0f, 0f, mapView.width, mapView.height);

        var zb = line;
        var inset = Mathf.Round(m.pad * .3f);
        var e = m.rule;
        zoomPlusRect = new Rect(mapView.width - inset - zb, inset, zb, zb);
        zoomMinusRect = new Rect(zoomPlusRect.x - zb - inset, inset, zb, zb);
        Place(zoomPlusEdge, zoomPlusRect);
        Place(zoomPlusBg, zoomPlusRect.x + e, zoomPlusRect.y + e, zb - 2f * e, zb - 2f * e);
        Place(zoomMinusEdge, zoomMinusRect);
        Place(zoomMinusBg, zoomMinusRect.x + e, zoomMinusRect.y + e, zb - 2f * e, zb - 2f * e);
        var bar = Mathf.Max(1f, Mathf.Round(fs * .1f));
        var bl = Mathf.Round(zb * .5f);
        Place(zoomMinusBar, zoomMinusRect.center.x - bl * .5f, zoomMinusRect.center.y - bar * .5f, bl, bar);
        Place(zoomPlusH, zoomPlusRect.center.x - bl * .5f, zoomPlusRect.center.y - bar * .5f, bl, bar);
        Place(zoomPlusV, zoomPlusRect.center.x - bar * .5f, zoomPlusRect.center.y - bl * .5f, bar, bl);
    }

    static string StampWord(int i)
    {
        switch (i)
        {
            case 0: return FrontRoomsLanguage.T("DOOR");
            // 设置菜单 12-03: the plain KEY row is the key map's keyboard key; the stamp is a door key.
            case 1: return FrontRoomsLanguage.IsEnglish ? "KEY" : FrontRoomsLanguage.T("KEY (door key)");
            case 2: return FrontRoomsLanguage.T("NOTE");
            default: return "?";
        }
    }

    /// <summary>A stamp word's first letter (a surrogate pair kept whole).</summary>
    static string Initial(string w)
    {
        if (string.IsNullOrEmpty(w)) return "?";
        return w.Length > 1 && char.IsHighSurrogate(w[0]) ? w.Substring(0, 2) : w.Substring(0, 1);
    }

    Rect listView;
    // The count and the empty words, made when they change (review 12-03).
    int listCountFor = -1, listEmptyFor = -1;

    void LayoutList(float W, float H)
    {
        var line = m.line;
        listTitle.fontSize = listCount.fontSize = listEmpty.fontSize = m.fs;
        Place(listTitle, m.pad, H - line, W - 2f * m.pad, line);
        Place(listCount, m.pad, H - line, W - 2f * m.pad, line);
        Place(listRule, m.pad * .5f, H - line - m.rule, W - m.pad, m.rule);
        listView = new Rect(0f, 0f, W, H - line - m.rule);
        Place(listViewport, listView);
        Place(listEmpty, m.pad, 0f, W - 2f * m.pad, listView.height);
        builtListVersion = -1;
        listCountFor = -1;
        listEmptyFor = -1;
    }

    Rect readerView;

    void LayoutReader(float W, float H)
    {
        readerView = new Rect(0f, 0f, W, H);
        builtReaderDoc = null;
    }

    // =================================================================== text helpers (Plex Mono is monospaced: wrap by columns)

    /// <summary>A full-width glyph (Chinese, Japanese, Korean, full-width forms): two columns of the mono grid.</summary>
    static bool Wide(char c) => c >= '\u1100' && (c <= '\u115f' || (c >= '\u2e80' && c <= '\ua4cf') || (c >= '\uac00' && c <= '\ud7a3')
        || (c >= '\uf900' && c <= '\ufaff') || (c >= '\ufe30' && c <= '\ufe4f') || (c >= '\uff00' && c <= '\uff60') || (c >= '\uffe0' && c <= '\uffe6'));

    /// <summary>Columns <paramref name="s"/> takes on the mono grid.</summary>
    static int Width(string s)
    {
        if (string.IsNullOrEmpty(s)) return 0;
        var w = 0;
        for (var i = 0; i < s.Length; i++) w += Wide(s[i]) ? 2 : 1;
        return w;
    }

    static readonly System.Text.StringBuilder wrapLine = new System.Text.StringBuilder();

    /// <summary>Lines of at most <paramref name="columns"/> (Width): Latin breaks at spaces, a full-width glyph anywhere, a word
    /// longer than a line is cut.</summary>
    static void Wrap(string text, int columns, List<string> into)
    {
        into.Clear();
        columns = Mathf.Max(4, columns);
        if (string.IsNullOrEmpty(text)) return;
        var paragraphs = text.Replace("\r", "").Split('\n');
        var line = wrapLine;
        for (var p = 0; p < paragraphs.Length; p++)
        {
            var s = paragraphs[p];
            line.Length = 0;
            var lineW = 0;
            var space = false;
            var i = 0;
            while (i < s.Length)
            {
                if (s[i] == ' ') { space = line.Length > 0; i++; continue; }
                int j;
                int unitW;
                if (Wide(s[i])) { j = i + 1; unitW = 2; }
                else
                {
                    j = i;
                    while (j < s.Length && s[j] != ' ' && !Wide(s[j])) j++;
                    unitW = j - i;
                }
                var gap = space ? 1 : 0;
                if (lineW + gap + unitW <= columns)
                {
                    if (gap > 0) line.Append(' ');
                    line.Append(s, i, j - i);
                    lineW += gap + unitW;
                    space = false;
                    i = j;
                    continue;
                }
                if (line.Length > 0)
                {
                    into.Add(line.ToString());
                    line.Length = 0;
                    lineW = 0;
                    space = false;
                    continue;
                }
                // A word longer than a whole line: cut at the line's width.
                var take = Mathf.Min(columns, j - i);
                into.Add(s.Substring(i, take));
                i += take;
            }
            into.Add(line.ToString());
        }
    }

    static string Clip(string s, int columns)
    {
        if (string.IsNullOrEmpty(s)) return string.Empty;
        columns = Mathf.Max(2, columns);
        if (Width(s) <= columns) return s;
        var w = 0;
        var n = 0;
        while (n < s.Length)
        {
            var cw = Wide(s[n]) ? 2 : 1;
            if (w + cw > columns - 1) break;
            w += cw;
            n++;
        }
        return s.Substring(0, n).TrimEnd() + "\u2026";
    }

    Text PooledText(List<Text> pool, int index, Transform parent, bool bold)
    {
        while (pool.Count <= index) pool.Add(Txt("line", parent, bold, TextAnchor.MiddleLeft));
        var t = pool[index];
        t.font = bold ? medium : regular;
        textBold[t] = bold;
        t.gameObject.SetActive(true);
        return t;
    }

    // =================================================================== per frame: input (the host calls it before the game)

    internal void TickInput(FrontRoomsInput.FrameSnapshot raw, bool liveNow)
    {
        if (isPreview) return;
        var usable = liveNow && FrontRoomsPhone.Raised && !FrontRoomsPhone.Dead && FrontRoomsPhone.RaiseProgress >= FrontRoomsPhone.ReadableLift && metricsValid;
        if (!usable)
        {
            PointerOff();
            if (!FrontRoomsPhone.Raised) { stampArmed = -1; fingers.Clear(); }
            FrontRoomsPhone.BackOffered = FrontRoomsPhone.Raised && (FrontRoomsPhone.ReaderOpen || stampArmed >= 0);
            return;
        }
        var kb = Keyboard.current;
        var mouse = Mouse.current;
        var pad = Gamepad.current;
        var touchMode = FrontRoomsHandheld.Active && FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Touch;
        if (!touchMode) TickPointer(mouse);
        var padInUse = FrontRoomsInput.PadInUse;
        var padDir = PadStep(pad);

        if (FrontRoomsPhone.ReaderOpen)
        {
            // The reader: E, S (or the pad's B) or a right click go back; the wheel and the d-pad scroll. The pause input (Esc,
            // Start) goes back too while the host's reading pause holds the world: the game hands it to the page then, as a
            // close-up's Esc exits (关卡设计, C6). Without that hold the game's own pause takes it and the page waits under it.
            if (raw.UseDown || raw.ShotBackDown || (raw.PauseDown && FrontRoomsPhone.HostHoldsWorld)) { Back(); }
            else
            {
                // In proportion to the wheel: about 3 lines a notch (the Input System gives about 1 a notch), a trackpad's
                // small steps stay small (review 12-03: a floor of half a line a frame raced through a memo).
                var wheel = mouse != null && !touchMode ? mouse.scroll.y.ReadValue() : 0f;
                if (Mathf.Abs(wheel) > .001f) readerScroll -= Mathf.Clamp(wheel * 3f, -6f, 6f) * m.line;
                if (padDir != 0) readerScroll -= padDir * m.line * 3f;
                if (kb != null && kb.pageDownKey.wasPressedThisFrame) readerScroll += readerViewH * .85f;
                if (kb != null && kb.pageUpKey.wasPressedThisFrame) readerScroll -= readerViewH * .85f;
            }
            FrontRoomsPhone.BackOffered = true;
            return;
        }

        // Screens: 1 2 3 on a keyboard, Y (north) on a pad; each of the phone's keys, or the key it moved to (Shortcuts).
        EnsureShortcuts(kb, pad);
        if (Pressed(KeyPage1)) Show(FrontRoomsPhonePage.Map);
        else if (Pressed(KeyPage2)) Show(FrontRoomsPhonePage.Notes);
        else if (Pressed(KeyPage3)) Show(FrontRoomsPhonePage.Documents);
        if (Pressed(PadPage)) Show((FrontRoomsPhonePage)(((int)page + 1) % 3));

        var wheelStep = WheelStep(mouse, touchMode);
        var padBack = padInUse && raw.ShotBackDown;
        if (page == FrontRoomsPhonePage.Map)
        {
            if (wheelStep != 0) Zoom(wheelStep);
            if (padDir != 0) Zoom(padDir);
            var floorStep = 0;
            if (Pressed(KeyFloorDown) || Pressed(PadFloorDown)) floorStep = -1;
            if (Pressed(KeyFloorUp) || Pressed(PadFloorUp)) floorStep = 1;
            if (floorStep != 0) StepFloor(floorStep);
            var cycle = Pressed(KeyCycle) || Pressed(PadCycle);
            if (cycle) stampArmed = stampArmed >= 3 ? -1 : stampArmed + 1;
            if (raw.UseDown && stampArmed >= 0) PlaceStampOnCurrent();
            if (padBack && stampArmed >= 0) stampArmed = -1;
        }
        else
        {
            var step = wheelStep != 0 ? -wheelStep : -padDir;
            if (step != 0) MoveSelection(step);
            if (raw.UseDown) OpenSelected();
        }
        FrontRoomsPhone.BackOffered = stampArmed >= 0;
    }

    int WheelStep(Mouse mouse, bool touchMode)
    {
        if (mouse == null || touchMode) return 0;
        var y = mouse.scroll.y.ReadValue();
        var now = Time.unscaledTime;
        if (Mathf.Abs(y) <= .01f)
        {
            if (now - wheelAt > .2f) wheelArmed = true;
            return 0;
        }
        wheelAt = now;
        if (!wheelArmed) return 0;
        wheelArmed = false;
        navKeys = true;
        return y > 0f ? 1 : -1;
    }

    /// <summary>The d-pad's up (+1) and down (-1), again after 0.35 s held, then every 0.12 s.</summary>
    int PadStep(Gamepad pad)
    {
        if (pad == null) { padHeldDir = 0; return 0; }
        var dir = pad.dpad.up.isPressed ? 1 : pad.dpad.down.isPressed ? -1 : 0;
        var now = Time.unscaledTime;
        if (dir == 0) { padHeldDir = 0; return 0; }
        navKeys = true;
        if (dir != padHeldDir) { padHeldDir = dir; padRepeatAt = now + .35f; return dir; }
        if (now >= padRepeatAt) { padRepeatAt = now + .12f; return dir; }
        return 0;
    }

    // ------------------------------------------------------------------ the phone's own keys (review 12-03)

    // The phone's fixed keys: 1 2 3, Q, [ and ] on a keyboard; a pad's Y (north), X (west) and the d-pad's left and right.
    // The key map leaves them free, so a binding the world still reads with the phone up can sit on one: the walk, END RUN,
    // and USE and BACK, which the phone takes. One press then did two things (USE on X armed a stamp and placed it at once).
    // Such a key stays the binding's, and the phone's action moves to the key that binding left, following the chain when
    // that key is taken too: USE on X, so X places and A cycles the stamps. With no key left on the device the action stays
    // on the pointer and the touch screen.
    const int KeyPage1 = 0, KeyPage2 = 1, KeyPage3 = 2, KeyCycle = 3, KeyFloorDown = 4, KeyFloorUp = 5, PadPage = 6, PadCycle = 7,
        PadFloorDown = 8, PadFloorUp = 9, ShortcutCount = 10;
    static readonly string[] ShortcutHome = { "<keyboard>/1", "<keyboard>/2", "<keyboard>/3", "<keyboard>/q", "<keyboard>/leftbracket",
        "<keyboard>/rightbracket", "<gamepad>/buttonnorth", "<gamepad>/buttonwest", "<gamepad>/dpad/left", "<gamepad>/dpad/right" };
    // What the world reads with the phone up (FrontRoomsInput.PhoneLocked passes the walk and END RUN; the phone reads USE
    // and BACK raw). SPRINT, SLOW and ZOOM are zeroed or held while it is up, so a phone key on one of them does one thing.
    static readonly FrontRoomsInput.Bind[] LiveKeyBinds = { FrontRoomsInput.Bind.Forward, FrontRoomsInput.Bind.Back,
        FrontRoomsInput.Bind.Left, FrontRoomsInput.Bind.Right, FrontRoomsInput.Bind.Use, FrontRoomsInput.Bind.Restart };
    static readonly FrontRoomsInput.Bind[] LivePadBinds = { FrontRoomsInput.Bind.PadUse, FrontRoomsInput.Bind.PadBack };
    static readonly string[] shortcutPath = new string[ShortcutCount];
    static readonly UnityEngine.InputSystem.Controls.ButtonControl[] shortcutControl =
        new UnityEngine.InputSystem.Controls.ButtonControl[ShortcutCount];
    static readonly string[] boundSeen = new string[8];
    static bool shortcutsResolved;
    static Keyboard shortcutKb;
    static Gamepad shortcutPad;
    /// <summary>Counts changes of the phone's keys: the soft keys' and the reader's hints follow it.</summary>
    static int shortcutsVersion;

    static bool Pressed(int k)
    {
        var c = shortcutControl[k];
        return c != null && c.wasPressedThisFrame;
    }

    /// <summary>Follows the bindings (compared by reference, so an unchanged frame costs nothing) and the devices in hand.</summary>
    static void EnsureShortcuts(Keyboard kb, Gamepad pad)
    {
        var changed = !shortcutsResolved;
        for (var i = 0; i < LiveKeyBinds.Length + LivePadBinds.Length; i++)
        {
            var b = i < LiveKeyBinds.Length ? LiveKeyBinds[i] : LivePadBinds[i - LiveKeyBinds.Length];
            var path = FrontRoomsInput.PathOf(b);
            if ((object)path == (object)boundSeen[i]) continue;
            boundSeen[i] = path;
            changed = true;
        }
        if (changed)
        {
            for (var k = 0; k < ShortcutCount; k++) shortcutPath[k] = ResolveShortcut(k);
            shortcutsResolved = true;
            shortcutsVersion++;
        }
        if (!changed && kb == shortcutKb && pad == shortcutPad) return;
        shortcutKb = kb;
        shortcutPad = pad;
        for (var k = 0; k < ShortcutCount; k++)
        {
            InputDevice device = k >= PadPage ? (InputDevice)pad : kb;
            var path = shortcutPath[k];
            shortcutControl[k] = device != null && path.Length > 0
                ? InputControlPath.TryFindControl<UnityEngine.InputSystem.Controls.ButtonControl>(device, path) : null;
        }
    }

    /// <summary>The key the phone's action <paramref name="k"/> is on: its own, or the one the binding that took it left
    /// (lower case; empty when the chain leaves the device or runs in a circle).</summary>
    static string ResolveShortcut(int k)
    {
        var binds = k >= PadPage ? LivePadBinds : LiveKeyBinds;
        var device = k >= PadPage ? "<gamepad>/" : "<keyboard>/";
        var path = ShortcutHome[k];
        for (var hop = 0; hop <= binds.Length; hop++)
        {
            var taker = -1;
            for (var b = 0; b < binds.Length && taker < 0; b++)
                if (FrontRoomsInput.Normalise(FrontRoomsInput.PathOf(binds[b])) == path) taker = b;
            if (taker < 0) return path.StartsWith(device, StringComparison.Ordinal) ? path : string.Empty;
            path = FrontRoomsInput.Normalise(FrontRoomsInput.DefaultPathOf(binds[taker]));
        }
        return string.Empty;
    }

    /// <summary>The page key's name for the soft keys' hint: the digit at home, else the key it moved to; null for none.</summary>
    static string PageKeyName(int k)
    {
        var path = shortcutPath[k];
        if (string.IsNullOrEmpty(path)) return null;
        return path == ShortcutHome[k] ? (k + 1).ToString(System.Globalization.CultureInfo.InvariantCulture) : FrontRoomsInput.KeyName(path);
    }

    void TickPointer(Mouse mouse)
    {
        if (mouse == null) { PointerOff(); return; }
        var held = mouse.rightButton.isPressed;
        if (held && !pointerOn)
        {
            pointerOn = true;
            rmbDownAt = Time.unscaledTime;
            rmbTravel = 0f;
            pointerPos = ScreenOrigin() + new Vector2(m.screen.width * .5f, m.screen.height * .55f);
        }
        if (!pointerOn) return;
        FrontRoomsPhone.PointerActive = true;
        if (held)
        {
            var d = mouse.delta.ReadValue() * Mathf.Max(.5f, m.view.y / 1080f);
            rmbTravel += d.magnitude;
            var o = ScreenOrigin();
            pointerPos = new Vector2(Mathf.Clamp(pointerPos.x + d.x, o.x, o.x + m.screen.width - 1f), Mathf.Clamp(pointerPos.y + d.y, o.y, o.y + m.screen.height - 1f));
            if (mouse.leftButton.wasPressedThisFrame) { lmbDown = true; Down(PointerId, pointerPos); }
            else if (lmbDown && mouse.leftButton.isPressed) Drag(PointerId, pointerPos);
            if (lmbDown && mouse.leftButton.wasReleasedThisFrame) { lmbDown = false; Up(PointerId, pointerPos, false); }
            return;
        }
        // Released: a quick right click with no travel is BACK.
        var quick = Time.unscaledTime - rmbDownAt < .25f && rmbTravel < 6f;
        PointerOff();
        if (quick) Back();
    }

    void PointerOff()
    {
        if (lmbDown) Up(PointerId, pointerPos, true);
        lmbDown = false;
        pointerOn = false;
        FrontRoomsPhone.PointerActive = false;
    }

    Vector2 ScreenOrigin() => new Vector2(m.screen.x, m.screen.y + LiftOffset());

    float LiftOffset()
    {
        if (isPreview) return 0f;
        // (1 - Lift) x the travel below its place: the same for the layer and 游戏视觉's body.
        var e = FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.OutCubic, Mathf.Clamp01(drawLift));
        return -(1f - e) * LiftTravel(m);
    }

    // 游戏视觉's body A around the screen (12-03): 1.179 x the screen's height wide around a 3 : 4 screen, its antenna knob
    // 0.430 x the height above the screen's top; it runs off the bottom of the frame.
    const float BodyKnobAbove = .430f, BodySideOfHeight = .2145f;

    /// <summary>How far below its place the raise starts: until the phone's top has left the frame. With 游戏视觉's body
    /// (DrawBezel false) its top is the antenna knob, and the layer slides by that same amount, so screen and body stay in
    /// register.</summary>
    static float LiftTravel(Metrics mm) =>
        DrawBezel ? mm.body.yMax + mm.antenna.height + 8f : mm.screen.yMax + BodyKnobAbove * mm.screen.height;

    /// <summary>The raised phone's whole body, screen pixels, bottom-left origin, at Lift 1: the placeholder's, or with
    /// 游戏视觉's body its box (the screen plus 0.2145 x its height each side, the frame bottom to the knob's top).</summary>
    static Rect BodyBox(Metrics mm)
    {
        if (DrawBezel) return Rect.MinMaxRect(mm.body.xMin, Mathf.Max(0f, mm.body.yMin), mm.body.xMax, mm.body.yMax);
        var side = Mathf.Round(BodySideOfHeight * mm.screen.height);
        return Rect.MinMaxRect(mm.screen.xMin - side, 0f, mm.screen.xMax + side, Mathf.Round(mm.screen.yMax + BodyKnobAbove * mm.screen.height));
    }

    // =================================================================== actions

    void Show(FrontRoomsPhonePage s)
    {
        if (s != FrontRoomsPhonePage.Map) stampArmed = -1;
        if (page == s) return;
        page = s;
        if (!isPreview) FrontRoomsPhone.SetShowing(s);
    }

    void Zoom(int step)
    {
        zoom = Mathf.Clamp(zoom + step, 0, ZoomSteps.Length - 1);
    }

    void StepFloor(int step)
    {
        records.FloorsShown(floorsShown);
        var i = floorsShown.IndexOf(mapFloor);
        if (i < 0) i = 0;
        var j = Mathf.Clamp(i + step, 0, floorsShown.Count - 1);
        if (j == i) return;
        mapFloor = floorsShown[j];
        follow = true;
        stampArmed = -1;
    }

    void PlaceStampOnCurrent()
    {
        var f = records.Floor(mapFloor);
        if (f != null && f.HasCurrent && mapFloor == records.CurrentFloor) records.ToggleStamp(mapFloor, f.CurrentRoom, (FrontRoomsPhoneStamp)stampArmed);
        stampArmed = -1;
    }

    void MoveSelection(int step)
    {
        navKeys = true;
        BuildItems();
        if (items.Count == 0) return;
        if (page == FrontRoomsPhonePage.Notes) selNotes = Mathf.Clamp(selNotes + step, 0, items.Count - 1);
        else selDocs = Mathf.Clamp(selDocs + step, 0, items.Count - 1);
    }

    void OpenSelected()
    {
        BuildItems();
        var i = page == FrontRoomsPhonePage.Notes ? selNotes : selDocs;
        if (i >= 0 && i < items.Count) Open(items[i]);
    }

    void Open(FrontRoomsPhoneDocument d)
    {
        if (d == null || isPreview) return;
        if (d.kind == FrontRoomsPhoneDocKind.Plan)
        {
            // A stored plan never pauses (A67): it shows on the map, at its floor.
            records.MarkOpened(d);
            mapFloor = d.floor;
            follow = true;
            Show(FrontRoomsPhonePage.Map);
            return;
        }
        if (!ReaderMayOpenNow(FrontRoomsInput.RawFrame()))
        {
            toastText = FrontRoomsLanguage.T("STAND STILL TO READ");
            toastUntil = Time.unscaledTime + StandStillSeconds;
            return;
        }
        records.MarkOpened(d);
        readerDoc = d;
        readerScroll = 0f;
        builtReaderDoc = null;
        FrontRoomsPhone.SetReader(true);
    }

    /// <summary>关卡设计's gate when it is set (FrontRoomsPhone.ReaderMayOpen), else the phone's own: no move input, under
    /// 0.35 m/s.</summary>
    static bool ReaderMayOpenNow(FrontRoomsInput.FrameSnapshot raw)
    {
        var gate = FrontRoomsPhone.ReaderMayOpen;
        if (gate != null)
        {
            try { return gate(); }
            catch (Exception e) { Debug.LogException(e); }
        }
        return raw.Move.sqrMagnitude < .01f && FrontRoomsPhoneHost.PlayerSpeed < .35f;
    }

    /// <summary>FrontRoomsPhone.RaiseOnMap: the Map at <paramref name="floor"/>, following the player there.</summary>
    internal static void ShowMapFloor(int floor)
    {
        if (live == null) return;
        live.mapFloor = floor;
        live.follow = true;
        live.stampArmed = -1;
        live.Show(FrontRoomsPhonePage.Map);
    }

    /// <summary>BACK (the touch button in USE's place, the pad's B, E or S in the reader, a right click): closes the reader,
    /// or puts a picked stamp back.</summary>
    public static void Back()
    {
        if (live != null) live.BackHere();
    }

    void BackHere()
    {
        if (FrontRoomsPhone.ReaderOpen)
        {
            FrontRoomsPhone.SetReader(false);
            readerDoc = null;
            return;
        }
        stampArmed = -1;
    }

    // =================================================================== touch and the pointer (the touch layer forwards fingers)

    /// <summary>A finger at <paramref name="px"/> (screen pixels, bottom-left) is on the raised phone: the touch layer gives it here.</summary>
    public static bool TouchesPhone(Vector2 px)
    {
        if (live == null || !live.metricsValid || !FrontRoomsPhone.Raised || !FrontRoomsPhone.Live) return false;
        var o = live.ScreenOrigin();
        var box = BodyBox(live.m);
        var bodyTop = box.yMax + live.LiftOffset();
        return px.x >= box.xMin && px.x <= box.xMax && px.y <= bodyTop && px.y >= 0f && o.y < live.m.view.y;
    }

    public static void TouchBegan(int id, Vector2 px) { if (live != null) live.Down(id, px); }

    public static void TouchMoved(int id, Vector2 px) { if (live != null) live.Drag(id, px); }

    public static void TouchEnded(int id, Vector2 px, bool cancelled) { if (live != null) live.Up(id, px, cancelled); }

    public static void TouchCancelAll() { if (live != null) live.fingers.Clear(); }

    float Slop => Mathf.Max(8f, m.fs * .55f);

    void Down(int id, Vector2 px)
    {
        if (!metricsValid || !FrontRoomsPhone.Raised || FrontRoomsPhone.Dead) return;
        var f = new Finger { id = id, start = px, last = px, startTime = Time.unscaledTime };
        var local = px - ScreenOrigin();
        f.target = TargetAt(local, out f.index);
        // A finger lets the list go where it drags; the desktop pointer too once it takes the list (review 12-03: keeping
        // the wheel's selection in view stopped a pointer drag at the viewport's edge).
        if (id != PointerId || f.target == TList) navKeys = false;
        if (f.target == TList) f.scrollStart = page == FrontRoomsPhonePage.Notes ? scrollNotes : scrollDocs;
        if (f.target == TReader) f.scrollStart = readerScroll;
        f.centreStart = centre;
        fingers[id] = f;
        // A second finger on the plan: a pinch steps the zoom, and neither finger's lift is a tap (a resting thumb would
        // otherwise place the armed stamp, or take one off, at the new zoom).
        if (f.target == TMap)
        {
            Finger other = null;
            foreach (var pair in fingers) if (pair.Key != id && pair.Value.target == TMap) other = pair.Value;
            if (other != null)
            {
                pinchSpread = (other.last - px).magnitude;
                other.gesture = true;
                f.gesture = true;
            }
        }
    }

    void Drag(int id, Vector2 px)
    {
        Finger f;
        if (!fingers.TryGetValue(id, out f)) return;
        var delta = px - f.last;
        f.last = px;
        if (!f.moved && (px - f.start).magnitude > Slop) f.moved = true;
        if (!f.moved) return;
        switch (f.target)
        {
            case TMap:
            {
                Finger other = null;
                foreach (var pair in fingers) if (pair.Key != id && pair.Value.target == TMap) other = pair.Value;
                if (other != null)
                {
                    var spread = (other.last - px).magnitude;
                    if (pinchSpread > 1f && spread / pinchSpread > 1.35f) { Zoom(1); pinchSpread = spread; }
                    else if (pinchSpread > 1f && spread / pinchSpread < .74f) { Zoom(-1); pinchSpread = spread; }
                    break;
                }
                var cell = CellPx();
                if (cell > .5f) { centre -= delta / cell; follow = false; }
                break;
            }
            case TList:
                if (page == FrontRoomsPhonePage.Notes) scrollNotes = f.scrollStart + (px.y - f.start.y);
                else scrollDocs = f.scrollStart + (px.y - f.start.y);
                break;
            case TReader:
                readerScroll = f.scrollStart + (px.y - f.start.y);
                break;
        }
    }

    void Up(int id, Vector2 px, bool cancelled)
    {
        Finger f;
        if (!fingers.TryGetValue(id, out f)) return;
        fingers.Remove(id);
        // A screen that died under the finger takes no tap (it would open a page behind the dead glass and hold the world).
        if (cancelled || f.moved || f.gesture || !metricsValid || !FrontRoomsPhone.Raised || FrontRoomsPhone.Dead) return;
        var local = px - ScreenOrigin();
        int index;
        var target = TargetAt(local, out index);
        if (target != f.target || index != f.index) return;
        switch (target)
        {
            case TSoft:
                if (FrontRoomsPhone.ReaderOpen) BackHere();
                else Show((FrontRoomsPhonePage)index);
                break;
            case TFloorLeft: StepFloor(-1); break;
            case TFloorRight: StepFloor(1); break;
            case TFloorLabel:
                follow = true;
                break;
            case TZoomMinus: Zoom(-1); break;
            case TZoomPlus: Zoom(1); break;
            case TStamp: stampArmed = stampArmed == index ? -1 : index; break;
            case TMap: TapMap(local); break;
            case TList:
            {
                var i = RowAt(local) - ForeignOffset(page == FrontRoomsPhonePage.Notes);
                if (i >= 0 && i < items.Count)
                {
                    if (page == FrontRoomsPhonePage.Notes) selNotes = i; else selDocs = i;
                    Open(items[i]);
                }
                break;
            }
        }
    }

    int TargetAt(Vector2 local, out int index)
    {
        index = -1;
        if (local.x < 0f || local.y < 0f || local.x >= m.screen.width || local.y >= m.screen.height) return TBezel;
        if (local.y < m.softH)
        {
            index = FrontRoomsPhone.ReaderOpen ? 0 : SoftKeyAt(local.x);
            return TSoft;
        }
        if (FrontRoomsPhone.ReaderOpen) return TReader;
        var c = local - new Vector2(0f, m.softH + m.rule);
        if (page == FrontRoomsPhonePage.Map)
        {
            if (floorLeftRect.Contains(c)) return TFloorLeft;
            if (floorRightRect.Contains(c)) return TFloorRight;
            if (floorLabelRect.Contains(c)) return TFloorLabel;
            for (var i = 0; i < 4; i++)
                if (Grow(stampRects[i], m.pad * .25f).Contains(c)) { index = i; return TStamp; }
            var v = c - mapView.position;
            if (Grow(zoomMinusRect, m.pad * .3f).Contains(v)) return TZoomMinus;
            if (Grow(zoomPlusRect, m.pad * .3f).Contains(v)) return TZoomPlus;
            if (mapView.Contains(c)) return TMap;
            return TNone;
        }
        if (listView.Contains(c)) return TList;
        return TNone;
    }

    static Rect Grow(Rect r, float by) => new Rect(r.x - by, r.y - by, r.width + 2f * by, r.height + 2f * by);

    // The plan's scale is the zoom's alone (IA section 8.2: PHONE TEXT SIZE scales the words and icons, "Map zoom stays
    // separate"; review 12-03): cells at 100 % text, whatever the text size; the labels, stamps and arrow grow with it.
    float CellPx() => Mathf.Round(Mathf.Max(9f, BaseTextPixels(m.view)) * ZoomSteps[Mathf.Clamp(zoom, 0, ZoomSteps.Length - 1)] * 4f) / 4f;

    void TapMap(Vector2 local)
    {
        var f = records.Floor(mapFloor);
        if (f == null) return;
        var v = local - new Vector2(0f, m.softH + m.rule) - mapView.position;
        // A placed stamp under the finger comes off.
        for (var i = 0; i < tagsUsed; i++)
        {
            var t = tags[i];
            var r = new Rect(t.rt.anchoredPosition + mapView.size * .5f - t.rt.sizeDelta * .5f, t.rt.sizeDelta);
            if (!Grow(r, m.pad * .2f).Contains(v)) continue;
            if (stampArmed < 0 || stampArmed == t.stamp) { records.ToggleStamp(mapFloor, t.room, (FrontRoomsPhoneStamp)t.stamp); stampArmed = -1; return; }
        }
        if (stampArmed < 0) return;
        var cellPx = CellPx();
        var mpos = centre + (v - mapView.size * .5f) / Mathf.Max(.5f, cellPx);
        var cell = new GridCoord(Mathf.FloorToInt(mpos.x), Mathf.FloorToInt(mpos.y));
        FrontRoomsPhoneCell known;
        if (!f.Cells.TryGetValue(cell, out known)) return;
        records.ToggleStamp(mapFloor, known.room, (FrontRoomsPhoneStamp)stampArmed);
        stampArmed = -1;
    }

    int RowAt(Vector2 local)
    {
        var c = local - new Vector2(0f, m.softH + m.rule) - listView.position;
        var scroll = page == FrontRoomsPhonePage.Notes ? scrollNotes : scrollDocs;
        var fromTop = listView.height - c.y + scroll;
        for (var i = 0; i < rowsUsed; i++)
            if (fromTop >= rows[i].y && fromTop < rows[i].y + rows[i].h) return i;
        return -1;
    }

    // =================================================================== phone events (A73) and the low warning

    internal static void QueueEvent(FrontRoomsPhoneEvent e, float seconds, string text)
    {
        pendingEvent = true;
        pendingKind = e;
        pendingSeconds = seconds;
        pendingText = text;
        pendingAt = Time.unscaledTime;
    }

    /// <summary>A run's start and end drop a queued event and the last warning: neither carries into the next run (statics
    /// outlive the scene reload of TRY AGAIN).</summary>
    internal static void ClearEvents()
    {
        pendingEvent = false;
        pendingText = null;
        warnAt = -10f;
        warnFrame = -10;
    }

    internal static void NoteLowWarning()
    {
        warnAt = Time.unscaledTime;
        warnFrame = Time.frameCount;
    }

    // 叙事设计 97 section 6: DateWrong when the phone is up, PlanGarbled when the Map shows, ForeignNote when Notes shows; the
    // phone never turns a page for an event. Never with a document open or the screen dead; lowering ends one.
    bool EventPageShown(FrontRoomsPhoneEvent e) =>
        e == FrontRoomsPhoneEvent.PlanGarbled ? page == FrontRoomsPhonePage.Map :
        e == FrontRoomsPhoneEvent.ForeignNote ? page == FrontRoomsPhonePage.Notes : true;

    void TickEvents()
    {
        var now = Time.unscaledTime;
        if (pendingEvent && now - pendingAt > FrontRoomsPhone.EventWaitSeconds) pendingEvent = false;
        var up = FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up && FrontRoomsPhone.Live && !FrontRoomsPhone.Dead && !FrontRoomsPhone.ReaderOpen;
        if (pendingEvent && up && EventPageShown(pendingKind))
        {
            pendingEvent = false;
            eventOn = true;
            eventKind = pendingKind;
            eventText = pendingText;
            eventUntil = pendingSeconds > 0f ? now + pendingSeconds : float.PositiveInfinity;
            // PlanGarbled: one still wrong picture, then right (two changes, never a loop; the same with REDUCE SCREEN EFFECTS).
            if (eventKind == FrontRoomsPhoneEvent.PlanGarbled) garbleSeed++;
            if (eventKind == FrontRoomsPhoneEvent.ForeignNote) { selNotes = 0; scrollNotes = 0f; }
            builtListVersion = -1;
            statusValid = false;
        }
        if (eventOn && (now >= eventUntil || !FrontRoomsPhone.Raised || FrontRoomsPhone.Dead || FrontRoomsPhone.ReaderOpen || !EventPageShown(eventKind)))
        {
            eventOn = false;
            builtListVersion = -1;
            statusValid = false;
        }
    }

    float Backlight()
    {
        if (isPreview) return 1f;
        if (FrontRoomsPhoneSettings.WarningSteady)
        {
            // One smooth dim: 0.3 s down to 60 %, 0.6 s, 0.3 s back.
            var t = Time.unscaledTime - warnAt;
            if (t < 0f || t > 1.2f) return 1f;
            if (t < .3f) return Mathf.Lerp(1f, .6f, t / .3f);
            if (t < .9f) return .6f;
            return Mathf.Lerp(.6f, 1f, (t - .9f) / .3f);
        }
        // One flicker: two frames down to 35 %.
        var frames = Time.frameCount - warnFrame;
        return frames >= 0 && frames < 2 ? .35f : 1f;
    }

    // =================================================================== per frame: drawing

    void LateUpdate()
    {
        if (root == null) return;
        if (isPreview) { DrawPreview(); return; }
        TickEvents();
        var raised = FrontRoomsPhone.Raised;
        var now = Time.unscaledTime;
        // The drawn pose: up over the raise's 0.35 s, down in 0.15 s (control is the player's at once).
        if (raised) drawLift = FrontRoomsPhone.RaiseProgress;
        else
        {
            if (wasRaised) { lowerStartLift = drawLift; lowerStartAt = now; }
            var k = Mathf.Clamp01((now - lowerStartAt) / FrontRoomsPhone.LowerDrawSeconds);
            drawLift = lowerStartLift * (1f - FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InCubic, k));
            if (k >= 1f) drawLift = 0f;
        }
        wasRaised = raised;
        if (FrontRoomsHandheld.ReduceMotion) drawLift = raised ? (drawLift > 0f ? 1f : 0f) : 0f;
        // Lift is the eased pose the layer stands at (CONTRACT section 2): 游戏视觉's body uses it as it is.
        FrontRoomsPhone.Lift = FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.OutCubic, Mathf.Clamp01(drawLift));

        // Hidden under the pause sheet and in a close-up; in the cradle the phone is not in hand.
        var shown = drawLift > .001f && FrontRoomsPhone.Live && !FrontRoomsPhone.Docked;
        if (canvas != null && canvas.enabled != shown) canvas.enabled = shown;
        EnsureMetrics();
        PublishRects();
        if (!shown) return;
        DrawFrame(Time.unscaledDeltaTime);
    }

    void EnsureMetrics()
    {
        var view = new Vector2(Screen.width, Screen.height);
        var safe = FrontRoomsHandheld.Active ? FrontRoomsHandheld.SafeAreaPixels : new Rect(0f, 0f, view.x, view.y);
        var reader = !isPreview && FrontRoomsPhone.ReaderOpen;
        var target = reader ? 1f : 0f;
        var dt = Time.unscaledDeltaTime;
        var blendBefore = readerBlend;
        readerBlend = FrontRoomsHandheld.ReduceMotion ? target : Mathf.MoveTowards(readerBlend, target, dt / ReaderBlendSeconds);
        if (FrontRoomsLanguage.Current != builtLanguage)
        {
            PickFaces();
            metricsValid = false;
        }
        // 游戏视觉's body takes the placeholder's place, or gives it back, at any moment (DrawBezel).
        if (laidBezel != DrawBezel) metricsValid = false;
        if (!metricsValid || view != lastView || safe != lastSafe || lastSettings != FrontRoomsPhoneSettings.Version)
        {
            mNormal = Measure(view, safe, false, wideFace);
            mReader = Measure(view, safe, true, wideFace);
            lastView = view;
            lastSafe = safe;
            lastSettings = FrontRoomsPhoneSettings.Version;
            metricsValid = false;
        }
        if (!metricsValid || readerBlend != blendBefore)
        {
            var mm = mNormal;
            var e = FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InOutCubic, readerBlend);
            mm.screen = LerpRect(mNormal.screen, mReader.screen, e);
            mm.body = LerpRect(mNormal.body, mReader.body, e);
            mm.antenna = LerpRect(mNormal.antenna, mReader.antenna, e);
            Layout(mm);
            metricsValid = true;
        }
    }

    void PublishRects()
    {
        if (isPreview || !metricsValid) return;
        FrontRoomsPhone.ScreenRect = m.screen;
        FrontRoomsPhone.BodyRect = BodyBox(m);
    }

    void DrawFrame(float dt)
    {
        phone.anchoredPosition = new Vector2(0f, Mathf.Round(LiftOffset()));
        var deadNow = !isPreview && FrontRoomsPhone.Dead;
        var reading = !isPreview && FrontRoomsPhone.ReaderOpen && readerDoc != null;
        mapPage.gameObject.SetActive(!reading && page == FrontRoomsPhonePage.Map);
        listPage.gameObject.SetActive(!reading && page != FrontRoomsPhonePage.Map);
        readerPage.gameObject.SetActive(reading);
        if (reading) DrawReader();
        else if (page == FrontRoomsPhonePage.Map) DrawMap();
        else DrawList();
        DrawStatus();
        DrawSoftKeys(reading);
        DrawToast();
        DrawPointer();
        var effects = !FrontRoomsPhoneSettings.EffectsOff;
        // With 游戏视觉's body (DrawBezel false) its panel is the LCD: the backlight, dot grid, glass, glare, the low warning's
        // flicker and the unpowered screen are its. This layer then draws the ink alone, at 92 %, and nothing while dead.
        var inkOnly = !DrawBezel && !isPreview;
        scan.enabled = effects && !inkOnly;
        glare.enabled = effects && !inkOnly;
        var light = Backlight();
        dim.enabled = !inkOnly;
        dim.color = new Color(0f, .01f, .01f, (1f - light) * .9f);
        dead.enabled = deadNow && !inkOnly;
        deadGlare.enabled = deadNow && effects && !inkOnly;
        screenGroup.alpha = inkOnly ? (deadNow ? 0f : InkOnlyAlpha) : 1f;
    }

    string todayText = string.Empty;
    int todayMonth, todayDay;

    // The status line (spec section 4: battery segments and a clock showing the 1990 date; 教程设计 40 PH4 a and c; 叙事设计
    // 97 section 4). Left of the date, after the battery: the warning word as an inverse annunciator (LOW BATTERY from the
    // warning until docked, RECHARGE in the last 5 raised seconds), then the fixed NO SVC; the date at the right, MM-DD-90.
    // No time of day: the spec's clock shows the date, and NO SVC keeps its place at 100 %. When the line is short the
    // lowest goes first: NO SVC, then the date, then LOW BATTERY; RECHARGE and a DateWrong date stay longest. What shows is
    // always a run from the top of that order.
    void DrawStatus()
    {
        var charge = isPreview ? .75f : FrontRoomsPhone.Charge01;
        var lit = FrontRoomsPhone.SegmentsOf(charge);
        for (var i = 0; i < segs.Length; i++) segs[i].color = i < lit ? LcdInk : InkA(.12f);

        var now = Time.unscaledTime;
        if (now - clockAt >= .5f || todayText.Length == 0)
        {
            clockAt = now;
            // The game's clock (a harness may fix it: FrontRoomsTerminalContent.ClockOverride) and calendar: today's month
            // and day in 1990, 29 February reading the 28th as the terminals and the station paper do (review 12-03).
            var t = FrontRoomsTerminalContent.Now;
            var day = t.Month == 2 && t.Day == 29 ? 28 : t.Day;
            if (t.Month != todayMonth || day != todayDay || todayText.Length == 0)
            {
                todayMonth = t.Month;
                todayDay = day;
                var inv = System.Globalization.CultureInfo.InvariantCulture;
                todayText = t.Month.ToString("00", inv) + "-" + day.ToString("00", inv) + "-90";
            }
        }
        var recharge = !isPreview && FrontRoomsPhone.RechargeShown;
        var low = !isPreview && !recharge && FrontRoomsPhone.LowBatteryShown;
        var wrongDate = !isPreview && eventOn && eventKind == FrontRoomsPhoneEvent.DateWrong && !string.IsNullOrEmpty(eventText);
        var date = wrongDate ? eventText : todayText;
        var word = recharge ? FrontRoomsLanguage.T("RECHARGE") : low ? FrontRoomsLanguage.T("LOW BATTERY") : null;
        var svc = FrontRoomsLanguage.T("NO SVC");
        if (statusValid && (object)word == (object)statusWord && (object)date == (object)statusDate && (object)svc == (object)statusSvc
            && wrongDate == statusWrong && statusX1 == statusRoom) return;
        statusValid = true;
        statusWord = word;
        statusDate = date;
        statusSvc = svc;
        statusWrong = wrongDate;
        statusRoom = statusX1;

        var cw = m.charW;
        var padX = Mathf.Max(1f, Mathf.Round(cw * .3f));
        var gap = Mathf.Round(cw * .6f);
        var x0 = statusX0 + Mathf.Round(m.pad * .35f);
        var room = statusX1 - x0;
        var wordW = word != null ? Mathf.Round(Width(word) * cw + 2f * padX) : 0f;
        var dateW = Mathf.Round(Width(date) * cw);
        var svcW = Mathf.Round(Width(svc) * cw);
        // The order of giving way, from the last kept: [RECHARGE] [a wrong date] [LOW BATTERY] [the date] [NO SVC].
        var used = 0f;
        var stop = false;
        var showWord = false;
        var showDate = false;
        var showSvc = false;
        for (var step = 0; step < 5 && !stop; step++)
        {
            float w;
            switch (step)
            {
                case 0: if (!recharge) continue; w = wordW; break;
                case 1:
                    if (!wrongDate) continue;
                    w = dateW;
                    // A wrong date with a time that does not fit gives up the time first ("12-03-90 2:00 AM" -> "12-03-90").
                    var cut = date.IndexOf(' ');
                    if (used + (used > 0f ? gap : 0f) + w > room && cut > 0)
                    {
                        date = date.Substring(0, cut);
                        dateW = Mathf.Round(Width(date) * cw);
                        w = dateW;
                    }
                    break;
                case 2: if (!low) continue; w = wordW; break;
                case 3: if (wrongDate) continue; w = dateW; break;
                default: w = svcW; break;
            }
            var need = used + (used > 0f ? gap : 0f) + w;
            if (need > room) { stop = true; break; }
            used = need;
            if (step == 0 || step == 2) showWord = true;
            else if (step == 1 || step == 3) showDate = true;
            else showSvc = true;
        }

        var y = m.screen.height - m.statusH;
        var x = x0;
        warnBg.enabled = warnText.enabled = showWord;
        if (showWord)
        {
            var bh = Mathf.Min(m.statusH, Mathf.Round(m.fs * 1.12f));
            Place(warnBg, x, y + Mathf.Round((m.statusH - bh) * .5f), wordW, bh);
            Place(warnText, x, y, wordW, m.statusH);
            warnText.text = word;
            x += wordW + gap;
        }
        svcText.enabled = showSvc;
        if (showSvc)
        {
            Place(svcText, x, y, svcW + cw, m.statusH);
            svcText.text = svc;
        }
        dateText.enabled = showDate;
        if (showDate)
        {
            Place(dateText, statusX1 - dateW - cw, y, dateW + cw, m.statusH);
            dateText.text = date;
        }
    }

    void DrawSoftKeys(bool reading)
    {
        var keyHints = !FrontRoomsHandheld.Active || FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Keyboard;
        var padInUse = FrontRoomsInput.PadInUse;
        EnsureShortcuts(Keyboard.current, Gamepad.current);
        if (reading)
        {
            var k = keys[0];
            Place(k.rt, 0f, 0f, m.screen.width, m.softH);
            Place(k.bg, 0f, 0f, m.screen.width, m.softH);
            Place(k.label, 0f, 0f, m.screen.width, m.softH);
            k.bg.color = LcdInk;
            k.label.color = LcdLit;
            // The page shuts on USE or BACK as bound: the hint names the pad's BACK as bound (review 12-03: the menus' Back
            // button by place named a button that did nothing once BACK moved) or the keyboard's USE.
            var columns = Mathf.FloorToInt(m.screen.width / Mathf.Max(1f, m.charW));
            var mode = padInUse ? 1 + FrontRoomsInput.PadNames : keyHints ? 0 : -1;
            if (readerLabelFor != shortcutsVersion || readerLabelColumns != columns || readerLabelMode != mode)
            {
                readerLabelFor = shortcutsVersion;
                readerLabelColumns = columns;
                readerLabelMode = mode;
                var back = FrontRoomsLanguage.T("BACK");
                string hint = null;
                if (padInUse) hint = FrontRoomsInput.ControlName(FrontRoomsInput.Bind.PadBack);
                else if (keyHints) hint = FrontRoomsInput.UseKey;
                readerLabel = string.IsNullOrEmpty(hint) || Width(hint) + 2 + Width(back) > columns ? Clip(back, columns) : hint + "  " + back;
            }
            k.label.text = readerLabel;
            k.dot.enabled = false;
            keys[1].rt.gameObject.SetActive(false);
            keys[2].rt.gameObject.SetActive(false);
            keySeps[0].enabled = keySeps[1].enabled = false;
            softReaderLayout = true;
            return;
        }
        if (softReaderLayout) LayoutSoftKeys();
        // The page keys before the words (1 MAP, or the key a page moved to) when a keyboard is in use and every key has room.
        var hints = keyHints && !padInUse;
        if (softLabelsFor != shortcutsVersion || softLabelsHints != hints)
        {
            softLabelsFor = shortcutsVersion;
            softLabelsHints = hints;
            var named = hints;
            for (var i = 0; i < keys.Length && named; i++)
            {
                var name = PageKeyName(i);
                if (name == null || (Width(name) + 2 + Width(softWords[i])) * m.charW > keyX[i + 1] - keyX[i]) named = false;
            }
            for (var i = 0; i < keys.Length; i++)
                softLabels[i] = named ? PageKeyName(i) + " " + softWords[i]
                    : Clip(softWords[i], Mathf.FloorToInt((keyX[i + 1] - keyX[i]) / Mathf.Max(1f, m.charW)));
        }
        for (var i = 0; i < keys.Length; i++)
        {
            var k = keys[i];
            k.rt.gameObject.SetActive(true);
            var on = (int)page == i;
            k.bg.color = on ? LcdInk : new Color(0f, 0f, 0f, 0f);
            k.label.color = on ? LcdLit : LcdInk;
            k.label.text = softLabels[i];
            k.dot.enabled = i == 2 && records.UnreadCount > 0;
            k.dot.color = on ? LcdLit : LcdInk;
        }
        // A rule between two keys neither of which is lit (a lit key is its own edge).
        keySeps[0].enabled = page == FrontRoomsPhonePage.Documents;
        keySeps[1].enabled = page == FrontRoomsPhonePage.Map;
    }

    string toastBuiltFor;
    int toastBuiltColumns = -1;

    void DrawToast()
    {
        var on = Time.unscaledTime < toastUntil;
        toast.gameObject.SetActive(on);
        if (!on) return;
        var W = m.screen.width;
        var columns = Mathf.FloorToInt((W - 4f * m.pad) / Mathf.Max(1f, m.charW));
        // Laid out when its words or the layout change, not every frame it shows (review 12-03).
        if ((object)toastBuiltFor == (object)toastText && toastBuiltColumns == columns) return;
        toastBuiltFor = toastText;
        toastBuiltColumns = columns;
        Wrap(toastText, columns, wrap);
        var h = wrap.Count * m.line + m.pad;
        var area = toast.sizeDelta;
        var w = 0;
        for (var i = 0; i < wrap.Count; i++) w = Mathf.Max(w, Width(wrap[i]));
        var bw = Mathf.Round(w * m.charW + 2f * m.pad);
        var bx = Mathf.Round((W - bw) * .5f);
        var by = Mathf.Round((area.y - h) * .5f);
        Place(toastBg, bx, by, bw, h);
        for (var i = 0; i < toastLines.Count; i++) toastLines[i].gameObject.SetActive(false);
        for (var i = 0; i < wrap.Count; i++)
        {
            var t = PooledText(toastLines, i, toast, true);
            t.alignment = TextAnchor.MiddleCenter;
            t.fontSize = m.fs;
            t.color = LcdLit;
            t.text = wrap[i];
            Place(t, bx, by + h - m.pad * .5f - (i + 1) * m.line, bw, m.line);
        }
    }

    void DrawPointer()
    {
        var on = pointerOn && !isPreview;
        if (pointer.gameObject.activeSelf != on) pointer.gameObject.SetActive(on);
        if (!on) return;
        var local = pointerPos - ScreenOrigin();
        pointer.anchoredPosition = new Vector2(Mathf.Round(local.x), Mathf.Round(local.y));
    }

    // ------------------------------------------------------------------ the map

    void DrawMap()
    {
        records.FloorsShown(floorsShown);
        if (!floorsShown.Contains(mapFloor)) mapFloor = records.CurrentFloor;
        var f = records.Floor(mapFloor);
        var i = floorsShown.IndexOf(mapFloor);
        floorLeft.color = i > 0 ? LcdInk : InkA(.18f);
        floorRight.color = i >= 0 && i < floorsShown.Count - 1 ? LcdInk : InkA(.18f);
        if (floorLabelFor != mapFloor)
        {
            floorLabelFor = mapFloor;
            floorLabel.text = Clip(FrontRooms3DGame.FloorLabel(mapFloor), Mathf.FloorToInt(floorLabelRect.width / Mathf.Max(1f, m.charW)));
        }
        var here = mapFloor == records.CurrentFloor;
        floorLabel.color = LcdInk;

        var cellPx = CellPx();
        if (follow && f != null)
        {
            Vector2 c;
            RectInt bounds;
            if (here && f.HasCurrent && f.TryRoomCentre(f.CurrentRoom, out c)) centre = c;
            else if (f.HasYouAreHere && !here) centre = new Vector2(f.YouAreHere.x + .5f, f.YouAreHere.y + .5f);
            else if (f.TryBounds(out bounds)) centre = bounds.center;
        }
        var garble = eventOn && eventKind == FrontRoomsPhoneEvent.PlanGarbled && !isPreview ? 1f : 0f;
        // The wrong picture's stray lines stand where the map stood when the event began.
        if (garble > 0f && garbleAnchoredSeed != garbleSeed)
        {
            garbleAnchoredSeed = garbleSeed;
            garbleAnchor = centre;
            garbleSpread = mapView.size * .4f / Mathf.Max(.5f, cellPx);
        }
        var g = mapGraphic;
        var dirty = g.Floor != f || g.Centre != centre || Mathf.Abs(g.CellPx - cellPx) > .01f || g.ShowCurrent != here || g.Garble != garble
            || g.GarbleSeed != garbleSeed || f != null && f.Version != drawnFloorVersion || mapView.size != drawnMapSize;
        if (dirty)
        {
            g.Floor = f;
            g.Centre = centre;
            g.CellPx = cellPx;
            g.ShowCurrent = here;
            g.Garble = garble;
            g.GarbleSeed = garbleSeed;
            g.GarbleAnchor = garbleAnchor;
            g.GarbleSpread = garbleSpread;
            drawnFloorVersion = f != null ? f.Version : -1;
            drawnMapSize = mapView.size;
            g.SetVerticesDirty();
        }
        var empty = f == null || f.Empty;
        mapEmpty.enabled = empty;
        if (empty && !mapEmptyBuilt)
        {
            mapEmptyBuilt = true;
            mapEmpty.text = WrapJoin(FrontRoomsLanguage.T("NO PLAN STORED"), Mathf.FloorToInt(mapView.width / Mathf.Max(1f, m.charW)) - 2);
        }

        // the zoom buttons: the end of the range greys out
        zoomMinusBar.color = zoom > 0 ? LcdInk : InkA(.25f);
        zoomPlusH.color = zoomPlusV.color = zoom < ZoomSteps.Length - 1 ? LcdInk : InkA(.25f);

        // the stamps along the bottom
        for (var s = 0; s < 4; s++)
        {
            var k = stampKeys[s];
            var armed = stampArmed == s;
            k.bg.color = armed ? LcdInk : InkA(.1f);
            k.label.color = armed ? LcdLit : LcdInk;
            k.label.text = stampLabel[s];
        }

        DrawRoomStamps(f, cellPx);
        DrawArrow(f, here, cellPx);
    }

    int drawnFloorVersion = -1;
    Vector2 drawnMapSize;

    string WrapJoin(string text, int columns)
    {
        Wrap(text, columns, wrap);
        return string.Join("\n", wrap.ToArray());
    }

    void DrawRoomStamps(FrontRoomsPhoneFloorRecord f, float cellPx)
    {
        tagsUsed = 0;
        if (f != null)
        {
            var size = TagSize();
            foreach (var pair in f.Stamps)
            {
                Vector2 c;
                if (!f.TryRoomCentre(pair.Key, out c)) continue;
                var p = (c - centre) * cellPx;
                var n = 0;
                for (var s = 0; s < 4; s++) if ((pair.Value & (1 << s)) != 0) n++;
                var x = p.x - (n * size.x + (n - 1) * 2f) * .5f + size.x * .5f;
                var lit = f.HasCurrent && f.CurrentRoom == pair.Key && mapFloor == records.CurrentFloor;
                for (var s = 0; s < 4; s++)
                {
                    if ((pair.Value & (1 << s)) == 0) continue;
                    var t = TagAt(tagsUsed++);
                    t.room = pair.Key;
                    t.stamp = s;
                    t.rt.anchoredPosition = new Vector2(Mathf.Round(x), Mathf.Round(p.y + size.y * .6f));
                    t.rt.sizeDelta = size;
                    t.bg.rectTransform.sizeDelta = size;
                    t.label.rectTransform.sizeDelta = size;
                    t.bg.color = lit ? LcdLit : LcdInk;
                    t.label.color = lit ? LcdInk : LcdLit;
                    t.label.fontSize = m.fs;
                    t.label.text = stampInitialText[s];
                    x += size.x + 2f;
                }
            }
        }
        for (var i = 0; i < tags.Count; i++) tags[i].rt.gameObject.SetActive(i < tagsUsed);
    }

    Tag TagAt(int i)
    {
        while (tags.Count <= i)
        {
            var t = new Tag();
            t.rt = Node("stamp", tagLayer);
            t.rt.anchorMin = t.rt.anchorMax = new Vector2(.5f, .5f);
            t.rt.pivot = new Vector2(.5f, .5f);
            t.bg = Img("bg", t.rt, LcdInk);
            t.bg.rectTransform.anchorMin = t.bg.rectTransform.anchorMax = new Vector2(.5f, .5f);
            t.bg.rectTransform.pivot = new Vector2(.5f, .5f);
            t.label = Txt("label", t.rt, true, TextAnchor.MiddleCenter);
            t.label.rectTransform.anchorMin = t.label.rectTransform.anchorMax = new Vector2(.5f, .5f);
            t.label.rectTransform.pivot = new Vector2(.5f, .5f);
            tags.Add(t);
        }
        return tags[i];
    }

    void DrawArrow(FrontRoomsPhoneFloorRecord f, bool here, float cellPx)
    {
        // PHONE MAP ARROW (IA section 8.2): which way the player faces, in the lit room's middle, never where in the room
        // they stand: the phone knows the room, not the spot (97; review 12-03). The preview faces it 30 degrees.
        var on = FrontRoomsPhoneSettings.MapArrow && f != null && f.HasCurrent && (isPreview || here && FrontRoomsPhoneHost.HasPlayer);
        Vector2 c;
        if (!on || !f.TryRoomCentre(f.CurrentRoom, out c)) { arrow.enabled = false; return; }
        var p = (c - centre) * cellPx;
        // Under the room's stamp tags when it has any: they stand just above its middle (DrawRoomStamps).
        int mask;
        if (f.Stamps.TryGetValue(f.CurrentRoom, out mask) && mask != 0)
        {
            var tag = TagSize();
            p.y = Mathf.Min(p.y, p.y + Mathf.Round(tag.y * .6f) - tag.y * .5f - 1f - ArrowSize(cellPx) * .5f);
        }
        PlaceArrow(p, isPreview ? 30f : FrontRoomsPhoneHost.PlayerYaw, true, cellPx);
    }

    Vector2 TagSize() => new Vector2(Mathf.Round(m.charW * 1.6f), Mathf.Round(m.line * .9f));

    float ArrowSize(float cellPx) => Mathf.Round(Mathf.Max(m.fs * .75f, cellPx * .7f));

    void PlaceArrow(Vector2 p, float yaw, bool onLit, float cellPx)
    {
        arrow.enabled = true;
        var s = ArrowSize(cellPx);
        arrow.rectTransform.sizeDelta = new Vector2(s, s);
        arrow.rectTransform.anchoredPosition = new Vector2(Mathf.Round(p.x), Mathf.Round(p.y));
        arrow.rectTransform.localRotation = Quaternion.Euler(0f, 0f, 90f - yaw);
        arrow.color = onLit ? LcdLit : LcdInk;
    }

    // ------------------------------------------------------------------ Notes and Documents

    void BuildItems()
    {
        items.Clear();
        var docs = records.Documents;
        for (var i = docs.Count - 1; i >= 0; i--)
        {
            var d = docs[i];
            if (page == FrontRoomsPhonePage.Notes && (string.IsNullOrEmpty(d.note) || d.NoteRepeats)) continue;
            items.Add(d);
        }
        items.Sort((a, b) => b.FiledOrder.CompareTo(a.FiledOrder));
    }

    void DrawList()
    {
        var notes = page == FrontRoomsPhonePage.Notes;
        var W = m.screen.width;
        var sel = notes ? selNotes : selDocs;
        if (builtListVersion != records.Version || builtListPage != (int)page || builtListWidth != (int)W || builtListSel != sel || builtListNav != navKeys
            || builtListFs != m.fs)
        {
            BuildItems();
            BuildRows(notes, W);
            builtListVersion = records.Version;
            builtListPage = (int)page;
            builtListWidth = (int)W;
            builtListSel = sel;
            builtListNav = navKeys;
            builtListFs = m.fs;
        }
        listTitle.text = notes ? FrontRoomsLanguage.T("NOTES") : FrontRoomsLanguage.T("DOCUMENTS");
        var unread = notes ? 0 : records.UnreadCount;
        if (unread != listCountFor)
        {
            listCountFor = unread;
            listCount.text = unread > 0 ? FrontRoomsLanguage.F("{0} NEW", unread.ToString(System.Globalization.CultureInfo.InvariantCulture)) : string.Empty;
        }
        var foreign = notes && eventOn && eventKind == FrontRoomsPhoneEvent.ForeignNote && !string.IsNullOrEmpty(eventText);
        listEmpty.enabled = items.Count == 0 && !foreign;
        var emptyFor = notes ? 1 : 2;
        if (listEmpty.enabled && listEmptyFor != emptyFor)
        {
            listEmptyFor = emptyFor;
            listEmpty.text = WrapJoin(notes ? FrontRoomsLanguage.T("NO NOTES") : FrontRoomsLanguage.T("NO DOCUMENTS"), Mathf.FloorToInt((W - 2f * m.pad) / Mathf.Max(1f, m.charW)));
        }

        // Scroll: clamp, and keep the focused row in view while a pad or the keys move it.
        listViewH = listView.height;
        var max = Mathf.Max(0f, listContentH - listViewH);
        var scroll = notes ? scrollNotes : scrollDocs;
        if (navKeys && sel >= 0 && sel < rowsUsed)
        {
            var r = rows[ForeignOffset(notes) + Mathf.Min(sel, rowsUsed - 1 - ForeignOffset(notes))];
            if (r.y < scroll) scroll = r.y;
            if (r.y + r.h > scroll + listViewH) scroll = r.y + r.h - listViewH;
        }
        scroll = Mathf.Clamp(scroll, 0f, max);
        if (notes) scrollNotes = scroll; else scrollDocs = scroll;
        listContent.anchoredPosition = new Vector2(0f, Mathf.Round(scroll));
        listContent.sizeDelta = new Vector2(W, Mathf.Round(listContentH));
        listBar.enabled = max > .5f;
        if (listBar.enabled)
        {
            var barH = Mathf.Max(m.fs, listViewH * listViewH / Mathf.Max(1f, listContentH));
            var y = (listViewH - barH) * (1f - scroll / max);
            Place(listBar, W - Mathf.Max(2f, m.rule * 2f) - 1f, y, Mathf.Max(2f, m.rule * 2f), barH);
        }
    }

    int ForeignOffset(bool notes) => notes && eventOn && eventKind == FrontRoomsPhoneEvent.ForeignNote && !string.IsNullOrEmpty(eventText) ? 1 : 0;

    Row RowAtPool(int i)
    {
        while (rows.Count <= i)
        {
            var r = new Row();
            r.rt = Node("row", listContent);
            r.rt.anchorMin = r.rt.anchorMax = new Vector2(0f, 1f);
            r.rt.pivot = new Vector2(0f, 1f);
            r.bg = Img("bg", r.rt, LcdInk);
            r.dot = Img("unread", r.rt, LcdInk);
            rows.Add(r);
        }
        var row = rows[i];
        row.rt.gameObject.SetActive(true);
        return row;
    }

    void BuildRows(bool notes, float W)
    {
        rowsUsed = 0;
        var y = 0f;
        var gapIn = Mathf.Round(m.pad * .25f);
        var sel = notes ? selNotes : selDocs;
        var dotS = Mathf.Max(3f, Mathf.Round(m.fs * .4f));
        var textX = notes ? m.pad : m.pad + dotS + Mathf.Round(m.pad * .6f);
        var columns = Mathf.Max(4, Mathf.FloorToInt((W - textX - m.pad) / Mathf.Max(1f, m.charW)));
        if (ForeignOffset(notes) == 1)
        {
            // 叙事设计's ForeignNote (A73): a note the player did not write, at the top while it lasts.
            Wrap(eventText, columns, wrap);
            y = AddRow(null, wrap, null, false, false, false, y, W, textX, dotS, gapIn);
        }
        for (var i = 0; i < items.Count; i++)
        {
            var d = items[i];
            var focus = navKeys && i == sel;
            if (notes)
            {
                // Every word, however long (IA section 8.2: reflowed, never truncated; review 12-03): the list scrolls.
                Wrap(d.note, columns, wrap);
                y = AddRow(d, wrap, null, records.NoteStruck(d), focus, false, y, W, textX, dotS, gapIn);
            }
            else
            {
                Wrap(string.IsNullOrEmpty(d.title) ? FrontRoomsLanguage.T("UNTITLED") : d.title, columns, wrap);
                Wrap(MetaOf(d, true), columns, wrapMeta);
                y = AddRow(d, wrap, wrapMeta, false, focus, !d.Opened, y, W, textX, dotS, gapIn);
            }
        }
        for (var i = rowsUsed; i < rows.Count; i++) rows[i].rt.gameObject.SetActive(false);
        listContentH = y;
    }

    /// <summary>A document's floor and room ("LEVEL B1 · LANDING"), PLAN first for a plan in the list. Each " · " holds
    /// to the word before it, so a wrapped line ends on the dot and the next starts on a word.</summary>
    static string MetaOf(FrontRoomsPhoneDocument d, bool kind)
    {
        var meta = FrontRooms3DGame.FloorLabel(d.floor);
        if (!string.IsNullOrEmpty(d.roomName)) meta += "\u00a0· " + FrontRoomsLanguage.T(d.roomName);
        if (kind && d.kind == FrontRoomsPhoneDocKind.Plan) meta = FrontRoomsLanguage.T("PLAN") + "\u00a0· " + meta;
        return meta;
    }

    float AddRow(FrontRoomsPhoneDocument d, List<string> lines, List<string> subs, bool struck, bool focus, bool unread, float y, float W, float textX, float dotS, float gapIn)
    {
        var r = RowAtPool(rowsUsed++);
        r.doc = d;
        var n = lines.Count + (subs != null ? subs.Count : 0);
        var h = n * m.line + 2f * gapIn;
        r.y = y;
        r.h = h;
        r.rt.anchoredPosition = new Vector2(0f, -Mathf.Round(y));
        r.rt.sizeDelta = new Vector2(Mathf.Round(W), Mathf.Round(h));
        Place(r.bg, Mathf.Round(m.pad * .3f), 0f, W - 2f * Mathf.Round(m.pad * .3f), h);
        Round(r.bg, Mathf.Max(1f, m.fs * .12f));
        r.bg.enabled = focus;
        var ink = focus ? LcdLit : LcdInk;
        r.dot.enabled = unread;
        r.dot.color = ink;
        Place(r.dot, m.pad, h - gapIn - m.line * .5f - dotS * .5f, dotS, dotS);
        foreach (var t in r.lines) t.gameObject.SetActive(false);
        foreach (var s in r.strikes) s.enabled = false;
        var strikeH = Mathf.Max(1f, Mathf.Round(m.fs * .08f));
        for (var i = 0; i < n; i++)
        {
            var isSub = i >= lines.Count;
            var t = PooledText(r.lines, i, r.rt, false);
            t.fontSize = m.fs;
            t.alignment = TextAnchor.MiddleLeft;
            t.text = isSub ? subs[i - lines.Count] : lines[i];
            t.color = isSub ? new Color(ink.r, ink.g, ink.b, .62f) : struck ? new Color(ink.r, ink.g, ink.b, .55f) : ink;
            var ty = h - gapIn - (i + 1) * m.line;
            Place(t, textX, ty, W - textX - m.pad * .5f, m.line);
            if (struck && !isSub)
            {
                while (r.strikes.Count <= i) r.strikes.Add(Img("strike", r.rt, LcdInk));
                var s = r.strikes[i];
                s.enabled = true;
                s.color = new Color(ink.r, ink.g, ink.b, .8f);
                Place(s, textX, ty + Mathf.Round(m.line * .5f), Mathf.Round(Width(lines[i]) * m.charW), strikeH);
            }
        }
        return y + h;
    }

    // ------------------------------------------------------------------ the reader

    void DrawReader()
    {
        var W = m.screen.width;
        var H = readerView.height;
        var d = readerDoc;
        if (builtReaderDoc != d || builtReaderFs != m.fs || builtReaderWidth != (int)W)
        {
            builtReaderDoc = d;
            builtReaderFs = m.fs;
            builtReaderWidth = (int)W;
            var columns = Mathf.Max(4, Mathf.FloorToInt((W - 2f * m.pad) / Mathf.Max(1f, m.charW)));
            // The title, the floor and room and the rule scroll with the body, and every word is there (IA section 8.2:
            // reflowed, never truncated; review 12-03): a long title at 200 % no longer takes the body's room.
            readerViewH = Mathf.Max(m.line, H);
            Place(readerViewport, 0f, 0f, W, readerViewH);
            foreach (var t in readerHead) t.gameObject.SetActive(false);
            foreach (var t in readerLines) t.gameObject.SetActive(false);
            Wrap(d.body, columns, wrap);
            for (var i = 0; i < wrap.Count; i++)
            {
                var t = PooledText(readerLines, i, readerContent, false);
                t.fontSize = m.fs;
                t.color = LcdInk;
                t.text = wrap[i];
            }
            var bodyLines = wrap.Count;
            Wrap(string.IsNullOrEmpty(d.title) ? FrontRoomsLanguage.T("UNTITLED") : d.title, columns, wrap);
            Wrap(MetaOf(d, false), columns, wrapMeta);
            var gap = Mathf.Round(m.pad * .4f);
            readerHeadH = gap + (wrap.Count + wrapMeta.Count) * m.line + gap + m.rule + gap;
            readerContentH = readerHeadH + bodyLines * m.line + m.pad;
            var top = gap;
            var head = 0;
            for (var i = 0; i < wrap.Count + wrapMeta.Count; i++)
            {
                var title = i < wrap.Count;
                var t = PooledText(readerHead, head++, readerContent, title);
                t.fontSize = m.fs;
                t.color = title ? LcdInk : InkA(.62f);
                t.text = title ? wrap[i] : wrapMeta[i - wrap.Count];
                top += m.line;
                Place(t, m.pad, readerContentH - top, W - 2f * m.pad, m.line);
            }
            top += gap;
            Place(readerRule, m.pad * .5f, readerContentH - top - m.rule, W - m.pad, m.rule);
        }
        var max = Mathf.Max(0f, readerContentH - readerViewH);
        readerScroll = Mathf.Clamp(readerScroll, 0f, max);
        Place(readerContent, 0f, readerViewH + Mathf.Round(readerScroll) - readerContentH, W, readerContentH);
        var shown = 0;
        for (var i = 0; i < readerLines.Count; i++)
        {
            var t = readerLines[i];
            if (!t.gameObject.activeSelf) continue;
            var top = readerHeadH + (i + 1) * m.line;
            // Only the lines in view are drawn.
            var visible = top >= readerScroll - m.line && top - m.line <= readerScroll + readerViewH + m.line;
            t.enabled = visible;
            if (visible) Place(t, m.pad, readerContentH - top, W - 2f * m.pad, m.line);
            shown++;
        }
        readerBar.enabled = max > .5f;
        if (readerBar.enabled)
        {
            var barH = Mathf.Max(m.fs, readerViewH * readerViewH / Mathf.Max(1f, readerContentH));
            var y = (readerViewH - barH) * (1f - readerScroll / max);
            Place(readerBar, W - Mathf.Max(2f, m.rule * 2f) - 1f, y, Mathf.Max(2f, m.rule * 2f), barH);
        }
    }

    // ------------------------------------------------------------------ the preview

    void DrawPreview()
    {
        if (previewParent == null) { Destroy(gameObject); return; }
        // The samples are words from the language tables: a change of language while the page shows rebuilds them.
        if (sampleLanguage != FrontRoomsLanguage.Current)
        {
            records = SampleRecords();
            sampleLanguage = FrontRoomsLanguage.Current;
            builtListVersion = -1;
        }
        EnsureMetrics();
        // One screen when asked; else map, notes and documents in turn, slowly, so each setting shows on each.
        var t = Time.unscaledTime - previewStarted;
        if (previewPage >= 0) page = (FrontRoomsPhonePage)Mathf.Clamp(previewPage, 0, 2);
        else page = FrontRoomsHandheld.ReduceMotion ? FrontRoomsPhonePage.Map : (FrontRoomsPhonePage)(Mathf.FloorToInt(t / 2.6f) % 3);
        drawLift = 1f;
        // rect is the player's whole screen: the screen in pixels, scaled to fit it, stands at its bottom centre. The root is
        // the screen's size in pixels; its mask cuts the body below the bottom edge, as the game's screen does.
        var canvasRoot = previewParent.GetComponentInParent<Canvas>();
        var k = canvasRoot != null ? Mathf.Max(.01f, canvasRoot.rootCanvas.scaleFactor) : 1f;
        var view = m.view;
        var fit = Mathf.Min(previewRect.width * k / Mathf.Max(1f, view.x), previewRect.height * k / Mathf.Max(1f, view.y));
        var s = Mathf.Max(.0001f, fit) / k;
        root.localScale = new Vector3(s, s, 1f);
        root.sizeDelta = view;
        root.localPosition = new Vector3(previewRect.center.x - view.x * s * .5f, previewRect.yMin, 0f);
        DrawFrame(Time.unscaledDeltaTime);
    }

    // =================================================================== PHONE SIZE's end (设置菜单, IA section 8)

    static readonly int[] SizeSteps = { 80, 90, 100, 115, 130 };
    static Font plexProbe;

    /// <summary>The largest PHONE SIZE step that still makes the phone taller on this screen (its pixels and safe area, desktop
    /// or handheld; the touch controls do not narrow it) at the current PHONE TEXT SIZE. Past it the phone is at its tallest.
    /// 设置菜单's slider ends here and keeps the stored value; the view caps the phone itself either way. Static: it works on
    /// the title screen.</summary>
    public static int LargestSizePercent => LargestSizePercentFor(FrontRoomsPhoneSettings.TextPercent);

    /// <summary>LargestSizePercent at a given PHONE TEXT SIZE (100 to 200).</summary>
    public static int LargestSizePercentFor(int textPercent)
    {
        var view = new Vector2(Mathf.Max(1, Screen.width), Mathf.Max(1, Screen.height));
        var safe = FrontRoomsHandheld.Active ? FrontRoomsHandheld.SafeAreaPixels : new Rect(0f, 0f, view.x, view.y);
        var wide = WideFaceNow();
        // The first step at the tallest height. Below it a step may grow or, at large text where the 19 columns set the
        // height, stand still; past it nothing grows.
        var best = SizeSteps[0];
        var tallest = -1f;
        for (var i = 0; i < SizeSteps.Length; i++)
        {
            var h = Measure(view, safe, false, wide, Mathf.Clamp(textPercent, 50, 400), SizeSteps[i]).screen.height;
            if (h <= tallest + .5f) continue;
            best = SizeSteps[i];
            tallest = h;
        }
        return best;
    }

    static bool WideFaceNow()
    {
        if (plexProbe == null) plexProbe = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        return plexProbe != null && FrontRoomsLanguage.MetaFaceOf(FrontRoomsLanguage.Current, plexProbe) != plexProbe;
    }

    // =================================================================== the docked screen (教程设计 40 PH4 b and PH7)

    const int DockW = 48, DockH = 80;
    static Texture2D dockedScreen;
    static int dockedDrawn = -1;
    static Color32[] dockedPixels;

    /// <summary>The docked phone's screen, for the handset model in the cradle (游戏视觉 / 关卡设计 put it on the model's screen):
    /// a point-filtered 48 x 80 backlit LCD with one big battery, read from standing height and without words. The stored
    /// segments; while charging the segments above them fill in turn to the top and start again (FrontRoomsPhone.SegmentsShown);
    /// with REDUCE SCREEN EFFECTS or REDUCE FLASHING they stand still and the one being filled shows in half tone; all eight
    /// still at full. One texture for the whole session; FrontRoomsPhoneHost redraws it while the phone is docked.</summary>
    public static Texture2D DockedScreen
    {
        get
        {
            UpdateDockedScreen();
            return dockedScreen;
        }
    }

    internal static void UpdateDockedScreen()
    {
        if (dockedScreen == null)
        {
            dockedScreen = new Texture2D(DockW, DockH, TextureFormat.RGBA32, false);
            dockedScreen.filterMode = FilterMode.Point;
            dockedScreen.wrapMode = TextureWrapMode.Clamp;
            dockedScreen.hideFlags = HideFlags.HideAndDontSave;
            dockedScreen.name = "Phone docked screen";
            dockedDrawn = -1;
        }
        var stored = FrontRoomsPhone.Segments;
        var shown = Mathf.Clamp(FrontRoomsPhone.SegmentsShown, stored, FrontRoomsPhone.SegmentCount);
        var half = FrontRoomsPhone.Charging && FrontRoomsPhoneSettings.MotionOff && stored < FrontRoomsPhone.SegmentCount ? stored : -1;
        var key = shown | ((half + 1) << 4);
        if (key == dockedDrawn) return;
        dockedDrawn = key;
        DrawDockedScreen(shown, half);
    }

    static Color32 Mix(Color under, Color over, float a)
    {
        var c = Color.Lerp(under, over, a);
        return new Color32((byte)Mathf.RoundToInt(c.r * 255f), (byte)Mathf.RoundToInt(c.g * 255f), (byte)Mathf.RoundToInt(c.b * 255f), 255);
    }

    // Texels, y up: the battery's case 26 x 62 with a 2-texel wall at x 11..36, y 7..68; its nub 12 x 4 on top; eight
    // segments 18 x 5, 2 apart, inside a 2-texel margin, the first at the bottom.
    static void DrawDockedScreen(int lit, int half)
    {
        if (dockedPixels == null) dockedPixels = new Color32[DockW * DockH];
        var px = dockedPixels;
        var field = Mix(LcdLit, LcdLit, 0f);
        var ink = Mix(LcdLit, LcdInk, 1f);
        var ghost = Mix(LcdLit, LcdInk, .12f);
        var halfTone = Mix(LcdLit, LcdInk, .45f);
        for (var i = 0; i < px.Length; i++) px[i] = field;
        for (var y = 7; y <= 68; y++)
            for (var x = 11; x <= 36; x++)
                if (x <= 12 || x >= 35 || y <= 8 || y >= 67) px[x + y * DockW] = ink;
        for (var y = 69; y <= 72; y++)
            for (var x = 18; x <= 29; x++) px[x + y * DockW] = ink;
        for (var s = 0; s < FrontRoomsPhone.SegmentCount; s++)
        {
            var c = s < lit ? ink : s == half ? halfTone : ghost;
            var y0 = 11 + s * 7;
            for (var y = y0; y < y0 + 5; y++)
                for (var x = 15; x <= 32; x++) px[x + y * DockW] = c;
        }
        dockedScreen.SetPixels32(px);
        dockedScreen.Apply(false, false);
    }
}
