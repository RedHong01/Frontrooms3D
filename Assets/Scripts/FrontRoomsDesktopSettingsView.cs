using System.Collections.Generic;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using Tab = FrontRoomsSettingsMenu.Tab;
using Kind = FrontRoomsSettingsMenu.Kind;
using Row = FrontRoomsSettingsMenu.Row;
using PadButton = FrontRoomsInput.PadButton;
using Prompt = FrontRoomsPromptBar.Prompt;
using PromptRole = FrontRoomsPromptBar.Role;

/// <summary>
/// The desktop settings sheet (Mac, Windows), drawn over the pause card. Figma: section 3688:7842, S1–S3 (1920 × 1080,
/// 12 columns, 72 px margin): SETTINGS, a tab row (Q / E), the list in columns 1–7 and pictures only in columns 9–12: on
/// GRAPHICS a live preview of the game at the current settings, and on COMFORT and ASSIST, while a phone row has the focus,
/// the same picture with the phone raised over it as the game draws it (IA section 8.3). A chosen row opens in place to twice
/// its height and says what its choice means in its own second line, and a map row unfolds its graph under it
/// (SETTINGS_MOTION.md, Red 2026-11-01). Q and E deal the next group's rows in as cards (4 · RE-DEAL, Red 2026-12-05: SetTab).
/// Clicking the preview (or SPACE)
/// leaves the sheet to show the game full screen; a click (or SPACE, ESC) brings it back (Red, 2026-10-24).
/// A pad works it too, with the touch sheet's buttons (2026-10-31: HandleKeys), and its words follow the device in use.
/// Rows and values come from FrontRoomsSettingsMenu; faces and sizes are the desktop masters' (Bayon 20, IBM Plex Mono
/// 13, Source Serif 24, at tracking 0).
/// </summary>
[DefaultExecutionOrder(100)] // after the game's HandleKeys and the EventSystem: a switch takes the cards as last drawn
public sealed class FrontRoomsDesktopSettingsView : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler, IPointerMoveHandler, IScrollHandler
{
    static readonly Color Paper = new Color(.957f, .945f, .91f, 1f);
    static readonly Color Ink = new Color(.055f, .055f, .051f, 1f);
    static readonly Color Accent = new Color(.957f, .875f, .231f, 1f);
    const float M = 72f, ListTop = 256f, DetailW = 576f, PreviewH = 324f;
    // A row opening in place (SETTINGS_MOTION.md; the constants are W/settings_motion/mock.py's): 1x -> 2x in 0.24 s, ease-out
    // quart, led by its bar; its second line from 0.09 s, each element in 0.18 s, 0.035 s after the one before; a closing row's
    // second line fades in 0.09 s, then the row folds in 0.18 s, ease-in-out cubic; the list follows in 0.32 s; the name grows
    // 1.4x. Reduced motion: heights jump and the second line fades in 0.12 s.
    const float OpenS = .24f, CloseFadeS = .09f, CloseS = .18f, RevealAt = .09f, RevealS = .18f, Stagger = .035f, ScrollS = .32f,
        TitleGrow = .4f, ReducedFadeS = .12f;
    // A map row unfolding: in 0.26 s + 1 s per 1500 units, at most 0.52 s, ease-out quart; folding, the graph fades in 0.12 s, then
    // the row folds in 0.22 s, ease-in-out cubic. The graph is 1.45x the 10-29 page at most (a 58 px key pitch), and fits the list.
    const float UnfoldMin = .26f, UnfoldMax = .52f, UnfoldPerUnit = 1f / 1500f, FoldFadeS = .12f, FoldS = .22f, MapMaxScale = 1.45f, MapMinScale = .6f, MapPad = 8f;
    // The second line, centres from the row's top: Source Serif 18 (two lines at a 1.24 em pitch), Plex Mono 12 notes, the
    // default's rule, the default. The cost column sits 462 px left of the row's end (columns 1-7 at 1920).
    const int SentenceSize = 18, NoteSize = 12, OpenLabelSize = 28;
    const float SentenceY = 68.6f, NoteY = 63.2f, RuleY = 71.7f, DefaultY = 83.5f, SentencePitch = .905f, CostFromRight = 462f;
    static FrontRoomsSettingsMenu.Metrics Mx => FrontRoomsSettingsMenu.Desktop;

    Font bayon, mono, serif;
    Camera cam;
    RectTransform root, listMask, listContent, detail, peekLayer, tabsRoot;
    CanvasGroup overlayGroup;
    Image sheet, preview2Frame, veil;
    // The centred content frame (Red 12-11 22:59): the HUD's frame when the game passes it, the backing that carries the root's
    // opaque Ink out to the screen's edges, the layers that stay full screen, and the inset last applied.
    RectTransform contentFrame;
    Image backing;
    readonly List<RectTransform> fullScreen = new List<RectTransform>(3);
    float frameInset = -1f;
    Image[] frameEdges; // the picture frame's 1 px ring, drawn alone under a live picture (FramePicture)
    // ESC's open and close (OpenSheet, CloseSheet): the glass, the frame fading in place, the rows dealt as E deals them.
    const float GlassS = .32f, FrameInAt = .03f, FrameInS = .09f, FrameOutS = .05f, CloseSpread = .04f, CloseStep = .008f;
    Transform menu;
    CanvasGroup sheetGroup, titleGroup, tabsGroup, ruleGroup;
    float glassAt = -10f, glassFrom, frameAt = -10f, frameFrom, openBarAt = -10f, glass, frameSeen;
    bool glassUp, closing, glassReduced, openDeal;
    int openBarFocus = -1;
    RawImage preview, frost;
    RenderTexture previewRt, frostRt;
    // A phone row's picture (IA section 8.3): FrontRoomsPhoneView.Preview over the live picture in the column while the row has
    // the focus, and over the whole screen in its peek. phoneRowPage: the page for the focused row, null when it is no phone
    // row; phoneUp: this sheet has a preview up.
    RectTransform phoneNode, peekPhoneNode, peekMeter;
    FrontRoomsPhonePage? phoneRowPage;
    bool phoneUp;
    // The window the rows were last built for: PHONE TEXT SIZE's steps follow it.
    int shownW, shownH;
    Text title, previewCaption, frameText, peekText, hints, backText, restartText;
    Image back, restart;
    // CONTROLS' maps (Red, 2026-10-29), which unfold under their rows in the list: KEYBOARD & MOUSE, and its BACK.
    FrontRoomsKeyMapView keyMap;
    // Each map unfolds inside its own clip, as tall as its row has unfolded (VL487 D-3): the graph fades in only where the row has
    // grown to, never over the rows still moving down under it. Two, so a map folding and the other unfolding each keep theirs.
    RectTransform keyClip, padClip;
    // The CONTROLLER map beside it (2026-10-31), made on its row's first open (null until then); page: the map open now,
    // or the last one open.
    FrontRoomsKeyMapView padMap, page;
    Text pageBackText;
    Image pageBack, pageDefaults;
    Text pageDefaultsText;
    bool pageOpen;
    // ASSIST's first row (Red, 2026-10-30). It outlives the rows, which are rebuilt when a pick changes their words.
    FrontRoomsLanguageStrip languageStrip;
    // LANGUAGE unfolded into its grid (SETTINGS_MOTION.md, E3), two lines of 60 under the row; the right column previews the
    // game's words in the language under the pointer.
    bool langOpen;
    FrontRoomsLanguagePreview languagePreview;
    const float LangCellH = 60f, LangGridH = 2f * LangCellH + 14f;
    float defaultsArmedUntil = -1f;
    // The corner's buttons with keys or a pad (2026-10-31): ↓ past the last row focuses RESUME, ← END RUN, ↑ the rows again.
    enum Corner { None, EndRun, Resume }
    Corner corner;
    // What the words were last drawn for: a pad in use, which pad, a PlayStation pad, a pad in, a pad's notice and its moment
    // (Update).
    bool padShown, playStationShown, connectedShown, noticeShown;
    int namesShown = -1;
    float noticeAt = float.NegativeInfinity;
    UnityEngine.InputSystem.Gamepad padDevice;
    // The prompt bar (D, research/interaction/device_prompts/10_research.md §3; Red 2026-11-01 18:5x: the iconography follows the
    // device in hand, a press presses its icon, and select and back stay one constant pair in every menu): glyph + verb chips in
    // the hint line's place, confirm and back first; the hint line keeps the pad notices. The tab row's Q and E (LB and RB) are
    // chips of their own, and the full-screen preview shows its way back as one.
    FrontRoomsPromptBar bar, peekBar, tabPrev, tabNext, captionBar;
    static readonly TextGenerator inkProbe = new TextGenerator();
    readonly List<Prompt> prompts = new List<Prompt>();

    // The chips for the state the keys are in, read as HandleKeys reads them: confirm and back first, then this screen's own. A
    // button that does nothing here keeps its chip, at 40 %, so the pair never moves. Every frame (Set does nothing when nothing
    // changed).
    void DrawPrompts()
    {
        if (bar == null) return;
        prompts.Clear();
        if (pageOpen) PagePrompts();
        else if (DisplayHolds) DisplayPrompts();
        else if (LanguageGridHasKeys)
        {
            // LANGUAGE's grid (VL487 D-7): its own CHOOSE (← → and ↑ ↓ through its 5 x 2) and SET, and the way out of it.
            prompts.Add(new Prompt(PromptRole.Confirm, "{0}  SET"));
            prompts.Add(new Prompt(PromptRole.Back, "{0}  BACK"));
            prompts.Add(new Prompt(PromptRole.ChooseAll, "{0}  CHOOSE"));
        }
        else if (corner != Corner.None)
        {
            // RESUME or END RUN has the focus: Enter (A) presses it, ← → go between them, ↑ back to the rows.
            prompts.Add(new Prompt(PromptRole.Confirm, corner == Corner.Resume ? "{0}  RESUME" : "{0}  END RUN"));
            prompts.Add(new Prompt(PromptRole.Back, "{0}  RESUME"));
            prompts.Add(new Prompt(PromptRole.Change, "{0}  CHOOSE"));
        }
        else SheetPrompts();
        bar.Set(prompts);
        // The bar stops short of the corner's buttons (RESUME and END RUN, or BACK and DEFAULTS on a map).
        var cornerW = pageOpen ? pageBack.rectTransform.sizeDelta.x + 12f + pageDefaults.rectTransform.sizeDelta.x
            : back.rectTransform.sizeDelta.x + 12f + restart.rectTransform.sizeDelta.x;
        bar.MaxWidth = root.rect.width - 2f * M - cornerW - 48f;
        // A pad that came or went says so here for a moment, in place of the chips (2026-11-01).
        var notice = FrontRoomsInput.NoticeLive;
        hints.text = notice ? FrontRoomsInput.ChangeLine() : string.Empty;
        if (bar.Root.gameObject.activeSelf == notice) bar.Root.gameObject.SetActive(!notice);
    }

    // The top level: Enter (A) works the focused row, Esc (B) closes an open row (or LANGUAGE's grid) first and then resumes the
    // run (ConsumeEscape), ↑ ↓ choose, ← → change, Q E (LB RB) the tabs, Backspace (X) the default, Space (Y) the picture's preview,
    // R ends the run (a pad has no button for it: the corner's END RUN).
    void SheetPrompts()
    {
        var row = rows != null && Focus >= 0 && Focus < rows.Count ? rows[Focus] : null;
        var confirm = ConfirmVerb(row, FrontRoomsInput.PadInUse, out var live);
        prompts.Add(new Prompt(PromptRole.Confirm, confirm, live));
        prompts.Add(new Prompt(PromptRole.Back, openRow >= 0 || langOpen ? "{0}  BACK" : "{0}  RESUME"));
        prompts.Add(new Prompt(PromptRole.Choose, "{0}  CHOOSE"));
        prompts.Add(new Prompt(PromptRole.Change, "{0}  CHANGE", row != null && Steps(row)));
        prompts.Add(new Prompt(PromptRole.Tabs, "{0}  GROUP"));
        // DISPLAY's rows have no default (12-11): their DEFAULT chip stays at 40 %.
        prompts.Add(new Prompt(PromptRole.Reset, "{0}  DEFAULT", row != null && Steps(row) && row.Kind != Kind.Language && !IsDisplayRow(row)));
        if (PictureShown && confirm != "{0}  PREVIEW") prompts.Add(new Prompt(PromptRole.Extra, "{0}  PREVIEW"));
        prompts.Add(new Prompt(PromptRole.Restart, "{0}  END RUN"));
    }

    // What Enter (A) does on the focused row, in HandleKeys' order; not live where it does nothing (segments and sliders change
    // with ← →).
    string ConfirmVerb(Row row, bool pad, out bool live)
    {
        live = true;
        if (row == null) { live = false; return "{0}  CHANGE"; }
        if (row.Kind == Kind.Page) return "{0}  OPEN";
        if (row.Kind == Kind.Language) return languageStrip.HighlightedLanguage != FrontRoomsLanguage.Current ? "{0}  SET" : "{0}  OPEN";
        if (pad && row.Visual && row.Kind != Kind.Switch) return "{0}  PREVIEW";
        if (Opens(row) && openRow != Focus) return "{0}  OPEN";
        // APPLY DISPLAY works while the draft differs from the screen (12-11).
        if (row.Key == FrontRoomsSettingsMenu.Key.ApplyDisplay) { live = FrontRoomsDisplay.DraftDiffers; return "{0}  APPLY"; }
        if (row.Kind == Kind.Switch || row.Target != null) return "{0}  CHANGE";
        if (row.Key == FrontRoomsSettingsMenu.Key.PadDefaults || row.Key == FrontRoomsSettingsMenu.Key.KeyDefaults
            || (row.Kind == Kind.Action && row.Key == FrontRoomsSettingsMenu.Key.ResetGraphics)) return "{0}  ALL DEFAULTS";
        live = false;
        return "{0}  CHANGE";
    }

    // ← → change this row: a switch, segments, a slider, a picker, LANGUAGE's rail.
    static bool Steps(Row r) => r.Kind == Kind.Switch || r.Kind == Kind.Segments || r.Kind == Kind.Slider || r.Kind == Kind.Picker || r.Kind == Kind.Language;

    // A map has the keys: listening (any button binds, so only the way out), asking (SWAP or CANCEL), or choosing its actions.
    void PagePrompts()
    {
        if (page.State == FrontRoomsKeyMapView.CaptureState.Listening)
        {
            // The keyboard page's words are its table line's first hint: "PRESS A KEY OR A MOUSE BUTTON".
            prompts.Add(new Prompt(PromptRole.Text, page.IsPad ? "PRESS A BUTTON" : FirstHint(FrontRoomsLanguage.T("PRESS A KEY OR A MOUSE BUTTON     ESC  CANCEL"))));
            prompts.Add(new Prompt(page.IsPad ? PromptRole.Menu : PromptRole.Back, "{0}  CANCEL"));
            return;
        }
        if (page.State == FrontRoomsKeyMapView.CaptureState.Asking)
        {
            prompts.Add(new Prompt(PromptRole.Confirm, "{0}  SWAP"));
            prompts.Add(new Prompt(PromptRole.Back, "{0}  CANCEL"));
            return;
        }
        // The CONTROLLER page listens only for a pad's button: with no pad in, Enter does nothing.
        prompts.Add(new Prompt(PromptRole.Confirm, "{0}  CHANGE", !page.IsPad || UnityEngine.InputSystem.Gamepad.current != null));
        prompts.Add(new Prompt(PromptRole.Back, "{0}  BACK"));
        // ← → choose the actions; ↑ ↓ fold the map and go on (HandlePageKeys).
        prompts.Add(new Prompt(PromptRole.Change, "{0}  CHOOSE"));
        prompts.Add(new Prompt(PromptRole.Reset, "{0}  DEFAULT"));
        prompts.Add(new Prompt(PromptRole.Defaults, "{0}  ALL DEFAULTS", !page.AllDefault));
    }

    // A translated table line's first hint: its words up to the five-space gap.
    static string FirstHint(string line)
    {
        var gap = line.IndexOf("     ", System.StringComparison.Ordinal);
        return gap > 0 ? line.Substring(0, gap) : line;
    }

    // A tab row's Q or E (LB or RB): a chip without words, anchored to the row's top-left.
    FrontRoomsPromptBar TabChip(PromptRole role)
    {
        var chip = FrontRoomsPromptBar.Create(tabsRoot, mono, Paper, Ink);
        chip.Root.anchorMin = chip.Root.anchorMax = new Vector2(0f, 1f);
        chip.Set(new Prompt(role, null));
        return chip;
    }
    readonly List<Image> frameDashes = new List<Image>(), peekDashes = new List<Image>();
    // The frame rate in the picture's bottom-right corner (Red, 2026-11-01), shown with the picture: its word, its reading.
    RectTransform frameOsd;
    Text frameLabel;
    float pictureH = -1f, frameReadW;
    // Page motion (Red, 2026-11-01): a phone row's picture fades up as a new column does; the corner buttons and the hint line
    // fade up with their new words as a map unfolds or folds; a map going back is animated until it has hidden itself. (A group
    // switch deals cards instead: SetTab.)
    CanvasGroup detailGroup;
    readonly List<CanvasGroup> cornerGroups = new List<CanvasGroup>();
    readonly FrontRoomsTouchMotion.Value detailFade = new FrontRoomsTouchMotion.Value(1f), cornerFade = new FrontRoomsTouchMotion.Value(1f);
    FrontRoomsKeyMapView closingPage;
    // What the open map was last fitted to (FitMap).
    FrontRoomsKeyMapView mapFitPage;
    float mapFitView, mapFitW;
    Text peekFrameText;
    readonly List<Text> tabTexts = new List<Text>();
    readonly List<Image> tabRules = new List<Image>();
    readonly List<RowView> views = new List<RowView>();
    List<Row> rows;
    string signature;
    // FrontRoomsDisplay.Revision as last drawn: a phase, the countdown's second or a change made outside the menu redraws (12-11).
    int displayRevision = -1;
    // The list width the rows were built for, the width laid out last and since when (12-11 review): a window edge dragged with
    // the sheet open rebuilds the rows once the width has rested 0.1 s, not every frame of the drag.
    int builtWidth = -1, laidWidth = -1;
    float laidSince;
    float scroll, contentH;
    int dragRow = -1;
    bool open;
    // The open row (SETTINGS_MOTION.md), -1 none, and its key, so a rebuild keeps it open. Armed: the next ↑ ↓ opens the focused
    // row where it is (a fresh sheet or tab); after that ↑ ↓ move and open. The row under the pointer only reads brighter.
    int openRow = -1, hoverRow = -1;
    FrontRoomsSettingsMenu.Key openKey;
    bool armed;
    // The scroll follows the open row in 0.32 s, a wheel moves it at once; the rows are laid out every frame until animateUntil.
    float scrollFrom, scrollTo, scrollAt = -100f, animateUntil;

    public Tab CurrentTab { get; private set; } = Tab.Graphics;
    public int Focus { get; private set; } = 1;
    public bool Peeking { get; private set; }
    public bool Open => open;

    sealed class RowView
    {
        public RectTransform Rect;
        // Its card's alpha in a group switch (4 · RE-DEAL); 1 at rest.
        public CanvasGroup Group;
        public Text Label, Value;
        public Image Changed, Divider;
        public readonly List<Image> Cells = new List<Image>();
        public readonly List<Text> CellTexts = new List<Text>();
        public readonly List<Image> Bits = new List<Image>();
        public Image Knob, Fill, Thumb;
        public float Y, H;
        // A Page row's scheme word (ACTIVE, CONNECTED, 2026-11-01) and where its keycaps start.
        public Text Tag;
        public float TagLimit;
        // SETTINGS_MOTION.md: its own bar (no bar travels) and underlay; its name at the open size, drawn while the row is open or
        // moving (Label rests closed, so both rests are drawn at their own size); the second line: the sentence, a note under each
        // choice (the option or stop it belongs to; -1, a switch's current state), a rule under the default's note, the default.
        public Image Bar, Underlay, Rule;
        public Text LabelOpen, Sentence, Default;
        public readonly List<Text> Notes = new List<Text>();
        public readonly List<int> NoteOf = new List<int>();
        public int RuleSlot;
        public bool Opens, IsOpen;
        public float OpenAt = -100f, CloseAt = -100f, OpenFrom, CloseFrom, OpenH, RestH;
        // A map row: its › turning to ⌄, its keycaps (gone while it is unfolded), how far it is unfolded and how tall its graph is.
        public RectTransform Chevron;
        public CanvasGroup Caps;
        public bool Unfolds, IsUnfolded;
        public float UnfoldAt = -100f, FoldAt = -100f, UnfoldFrom, FoldFrom, FoldH;
    }

    // ------------------------------------------------------------- build

    /// <param name="contentFrame">The HUD's centred content frame (FrontRooms3DGame.HudContentFrame, 关卡设计 12-11): on a view wider than
    /// 16:9 the sheet's content stands inside its width. Optional: without it the sheet computes the same rule.</param>
    public static FrontRoomsDesktopSettingsView Create(Transform overlay, Transform canvasRoot, Font bayon, Font mono, Font serif, Camera cam,
        RectTransform contentFrame = null)
    {
        var go = new GameObject("Settings sheet (desktop)", typeof(RectTransform));
        // Beside the game's 'Menu' overlay, not in it (ESC 2): the game switches 'Menu' off on the close's press frame and the
        // sheet lifts after that over the live run. Just above 'Menu', where it drew inside it.
        go.transform.SetParent(canvasRoot, false);
        go.transform.SetSiblingIndex(overlay.GetSiblingIndex() + 1);
        var v = go.AddComponent<FrontRoomsDesktopSettingsView>();
        v.menu = overlay;
        v.bayon = bayon; v.mono = mono; v.serif = serif; v.cam = cam;
        v.contentFrame = contentFrame;
        // (Not ??: a missing component is Unity's fake null.)
        v.overlayGroup = overlay.GetComponent<CanvasGroup>();
        if (v.overlayGroup == null) v.overlayGroup = overlay.gameObject.AddComponent<CanvasGroup>();
        v.Build(canvasRoot);
        go.SetActive(false);
        return v;
    }

    void Build(Transform canvasRoot)
    {
        root = (RectTransform)transform;
        root.anchorMin = Vector2.zero; root.anchorMax = Vector2.one; root.offsetMin = root.offsetMax = Vector2.zero;
        // The handheld sheet's look (Red, 2026-10-24: one black frosted sheet): the paused frame, frosted, under black at
        // 86 %. The root Image takes the pointer and backs the frost in opaque Ink, so the sheet hides the game camera's
        // screen even where the frost's alpha is not 1: a re-warm poses that camera under it (SetCover). (A translucent sheet
        // over the light pause wash reads grey: UI blends in linear light.)
        sheet = gameObject.AddComponent<Image>();
        sheet.color = Ink;
        // Its own group: the peek hides the sheet with it (it no longer sits in 'Menu'), and a close lifts with no raycasts.
        sheetGroup = gameObject.AddComponent<CanvasGroup>();
        // The root's opaque Ink carried to the screen's edges, behind the frost, for when the content stands in its centred frame
        // (12-11 22:59): the margins take the pointer and hide the game camera's screen as the frame does.
        backing = Img(root, Ink, 1f);
        backing.raycastTarget = true;
        backing.rectTransform.anchorMin = Vector2.zero; backing.rectTransform.anchorMax = Vector2.one; backing.rectTransform.offsetMin = backing.rectTransform.offsetMax = Vector2.zero;
        fullScreen.Add(backing.rectTransform);
        frost = new GameObject("Paused frame (frosted)", typeof(RectTransform)).AddComponent<RawImage>();
        frost.transform.SetParent(root, false);
        frost.raycastTarget = false;
        frost.color = Color.white;
        frost.rectTransform.anchorMin = Vector2.zero; frost.rectTransform.anchorMax = Vector2.one; frost.rectTransform.offsetMin = frost.rectTransform.offsetMax = Vector2.zero;
        veil = Img(root, Ink, .86f);
        veil.rectTransform.anchorMin = Vector2.zero; veil.rectTransform.anchorMax = Vector2.one; veil.rectTransform.offsetMin = veil.rectTransform.offsetMax = Vector2.zero;
        fullScreen.Add(frost.rectTransform);
        fullScreen.Add(veil.rectTransform);
        FitContentFrame();
        title = Txt(root, "SETTINGS", bayon, 88, Paper, TextAnchor.UpperLeft);
        Place(title.rectTransform, M, 56f, 900f, 96f);
        titleGroup = title.gameObject.AddComponent<CanvasGroup>();
        tabsRoot = Node(root, "Tabs");
        Place(tabsRoot, M, 184f, 1200f, 40f);
        tabsGroup = tabsRoot.gameObject.AddComponent<CanvasGroup>();
        var rule = Img(root, Paper, .16f);
        ruleGroup = rule.gameObject.AddComponent<CanvasGroup>();
        rule.rectTransform.anchorMin = new Vector2(0f, 1f); rule.rectTransform.anchorMax = new Vector2(1f, 1f);
        rule.rectTransform.pivot = new Vector2(0f, 1f);
        rule.rectTransform.offsetMin = new Vector2(M, -233f); rule.rectTransform.offsetMax = new Vector2(-M, -232f);
        // A group switch's old hand (SetTab), under the new one: its rows in a mask of their own, 24 px wider than the list's
        // each side, and the picture column's parts while they leave.
        ghostMask = Node(root, "Old hand");
        ghostMask.gameObject.AddComponent<RectMask2D>();
        ghostGroup = ghostMask.gameObject.AddComponent<CanvasGroup>();
        ghostGroup.blocksRaycasts = false;
        ghostGroup.interactable = false;
        ghostContent = Node(ghostMask, "Rows");
        ghostMask.gameObject.SetActive(false);
        listMask = Node(root, "List");
        listMask.gameObject.AddComponent<RectMask2D>();
        listContent = Node(listMask, "Rows");
        Place(listContent, 0f, 0f, 1026f, 10f);
        // The yellow bar while cards are dealt: apart from them, at the focused row (LayoutRows).
        dealBar = Img(listContent, Accent, 1f);
        dealBar.gameObject.SetActive(false);
        ghostColumn = Node(root, "Old column");
        ghostColumn.anchorMin = ghostColumn.anchorMax = new Vector2(1f, 1f); ghostColumn.pivot = new Vector2(0f, 1f);
        ghostColumn.sizeDelta = new Vector2(DetailW, 760f);
        ghostColumnGroup = ghostColumn.gameObject.AddComponent<CanvasGroup>();
        ghostColumnGroup.blocksRaycasts = false;
        ghostColumnGroup.interactable = false;
        ghostColumn.gameObject.SetActive(false);
        detail = Node(root, "Detail");
        detail.anchorMin = detail.anchorMax = new Vector2(1f, 1f); detail.pivot = new Vector2(0f, 1f);
        detail.sizeDelta = new Vector2(DetailW, 760f);
        detailGroup = detail.gameObject.AddComponent<CanvasGroup>();
        // Pictures only (SETTINGS_MOTION.md): the GRAPHICS picture, and LANGUAGE's preview of the game's words.
        languagePreview = FrontRoomsLanguagePreview.Create(detail, serif, mono);
        languagePreview.SetActive(false);
        // The live preview (GRAPHICS): the game camera at the current settings; a click shows it full screen.
        preview2Frame = Img(detail, Paper, .35f);
        // Its ring as four 1 px edges, drawn alone while a picture is live, so no fill sits under the picture to show through
        // it while the column deals (交互设计's combined test 12-05: the 35 % paper veiled the dealt picture grey).
        frameEdges = new Image[4];
        for (var e = 0; e < 4; e++)
        {
            var r = (frameEdges[e] = Img(preview2Frame.transform, Paper, .35f)).rectTransform;
            var vertical = e < 2;
            r.anchorMin = vertical ? new Vector2(e, 0f) : new Vector2(0f, e - 2);
            r.anchorMax = vertical ? new Vector2(e, 1f) : new Vector2(1f, e - 2);
            r.offsetMin = vertical ? new Vector2(-e, 0f) : new Vector2(1f, -(e - 2));
            r.offsetMax = vertical ? new Vector2(1 - e, 0f) : new Vector2(-1f, 1 - (e - 2));
        }
        preview = new GameObject("Preview", typeof(RectTransform)).AddComponent<RawImage>();
        preview.transform.SetParent(detail, false);
        preview.raycastTarget = false;
        // A RawImage with no texture draws a flat white card (VL487 QA, 2026-11-03): clear until a frame has rendered into it.
        preview.color = Color.clear;
        FramePicture(false);
        phoneNode = PhoneNode(detail, "Phone preview (column)");
        previewCaption = Txt(detail, "CLICK THE PICTURE OR PRESS SPACE TO SEE IT FULL SCREEN", mono, 13, new Color(Paper.r, Paper.g, Paper.b, .75f), TextAnchor.UpperLeft);
        // With a pad in use the line is a chip (D): the pad's PREVIEW button and its word.
        captionBar = FrontRoomsPromptBar.Create(detail, mono, Paper, Ink);
        captionBar.Root.anchorMin = captionBar.Root.anchorMax = new Vector2(0f, 1f);
        captionBar.Set(new Prompt(PromptRole.Extra, "{0}  PREVIEW"));
        captionBar.Root.gameObject.SetActive(false);
        // FRAME RATE NOW lives in the picture's bottom-right corner (Red, 2026-11-01: as a list row and again under the picture
        // it said the same thing twice, and the line under the picture met END RUN): the word and the reading over the dashes,
        // right-aligned, keylined like the HUD so it reads on the lit floor (PlacePicture).
        frameOsd = Node(detail, "Frame rate (in the picture)");
        frameLabel = Txt(frameOsd, "FRAME RATE NOW", mono, 13, new Color(Paper.r, Paper.g, Paper.b, .75f), TextAnchor.LowerRight);
        Keyline(frameLabel);
        frameText = Txt(frameOsd, "", mono, 13, Paper, TextAnchor.LowerRight);
        Keyline(frameText);
        for (var i = 0; i < 10; i++)
        {
            var d = Img(frameOsd, Paper, .2f);
            Keyline(d);
            frameDashes.Add(d);
        }
        frameOsd.gameObject.SetActive(false);
        // In the order they were made, so lent and returned they keep their stacking.
        columnParts = new[] { preview2Frame.rectTransform, preview.rectTransform, phoneNode, previewCaption.rectTransform, captionBar.Root, frameOsd };
        hints = Txt(root, "", mono, 13, new Color(Paper.r, Paper.g, Paper.b, .75f), TextAnchor.LowerLeft);
        hints.rectTransform.anchorMin = hints.rectTransform.anchorMax = Vector2.zero; hints.rectTransform.pivot = Vector2.zero;
        hints.rectTransform.anchoredPosition = new Vector2(M, M - 8f); hints.rectTransform.sizeDelta = new Vector2(1200f, 20f);
        // RESUME (the old BACK) and END RUN: keyline buttons, paper word, no fill (on a settings page yellow means the focus, and
        // since 2026-12-11 the open tab; 平面视觉 fix 2). The desktop pause is this page (Red, 2026-10-24), so they carry the
        // PAUSED card's two actions; END RUN (the phone's word) goes to the title at once (Red, 2026-10-30).
        back = KeylineButton("RESUME", 0f, out backText);
        restart = KeylineButton("END RUN", back.rectTransform.sizeDelta.x + 12f, out restartText);
        cornerGroups.Add(hints.gameObject.AddComponent<CanvasGroup>());
        cornerGroups.Add(back.gameObject.AddComponent<CanvasGroup>());
        cornerGroups.Add(restart.gameObject.AddComponent<CanvasGroup>());
        // The prompt bar (D) in the hint line's place, its glyphs on the corner buttons' centre line (their 38 px box from M - 16).
        bar = FrontRoomsPromptBar.Create(root, mono, Paper, Ink);
        bar.Root.anchoredPosition = new Vector2(M, M + 3f);
        cornerGroups.Add(bar.Group);
        // The map unfolds in the list, across columns 1–12; BACK takes the corner from RESUME and END RUN while it is open
        // (Figma 3688:7842, K2).
        keyClip = Node(listContent, "keyboard map clip");
        keyClip.gameObject.AddComponent<RectMask2D>();
        padClip = Node(listContent, "controller map clip");
        padClip.gameObject.AddComponent<RectMask2D>();
        keyMap = FrontRoomsKeyMapView.Create(keyClip, bayon, mono, Paper, Ink, Accent);
        page = keyMap;
        pageBack = KeylineButton("BACK", 0f, out pageBackText);
        pageBack.gameObject.SetActive(false);
        // DEFAULTS asks first (DEFAULTS?): a second press within 3 s puts every key back.
        pageDefaults = KeylineButton("DEFAULTS?", pageBack.rectTransform.sizeDelta.x + 12f, out pageDefaultsText);
        pageDefaults.gameObject.SetActive(false);
        FitCorner();
        cornerGroups.Add(pageBack.gameObject.AddComponent<CanvasGroup>());
        cornerGroups.Add(pageDefaults.gameObject.AddComponent<CanvasGroup>());
        languageStrip = FrontRoomsLanguageStrip.Create(listContent, serif);
        languageStrip.SetActive(false);
        // Its card's alpha in a group switch: it lives in the list, so it follows its row's card in and out (AnimateSwitch).
        stripGroup = languageStrip.Root.gameObject.AddComponent<CanvasGroup>();
        stripGroup.blocksRaycasts = false;
        stripGroup.interactable = false;
        FrontRoomsLanguage.Changed += OnLanguageChanged;

        // PEEK: the game full screen, only a quiet line at the margin (no backing card), like the HUD.
        peekLayer = Node(canvasRoot, "Settings preview (full screen)");
        Stretch(peekLayer);
        // Under the words: the phone raised over the game, for a phone row's peek.
        peekPhoneNode = PhoneNode(peekLayer, "Phone preview (full screen)");
        Stretch(peekPhoneNode);
        peekText = Txt(peekLayer, "PREVIEW", bayon, 20, Paper, TextAnchor.UpperLeft);
        Place(peekText.rectTransform, M, M, 600f, 24f);
        // FRAME RATE NOW over the game: GRAPHICS' peek only.
        peekMeter = Node(peekLayer, "Frame rate");
        Stretch(peekMeter);
        peekFrameText = Txt(peekMeter, "", mono, 13, Paper, TextAnchor.UpperLeft);
        Place(peekFrameText.rectTransform, M + 220f, M + 36f, 400f, 20f);
        var pl = Txt(peekMeter, "FRAME RATE NOW", mono, 13, new Color(Paper.r, Paper.g, Paper.b, .75f), TextAnchor.UpperLeft);
        Place(pl.rectTransform, M, M + 36f, 200f, 20f);
        for (var i = 0; i < 10; i++)
        {
            var d = Img(peekMeter, Paper, .2f);
            Place(d.rectTransform, M + 220f + i * 19f, M + 56f, 16f, 4f);
            peekDashes.Add(d);
        }
        // The way back as a chip (D): Esc, or a pad's B (A and Y return too, and a click, Space or Enter).
        peekBar = FrontRoomsPromptBar.Create(peekLayer, mono, Paper, Ink);
        peekBar.Root.anchoredPosition = new Vector2(M, M + 3f);
        peekBar.Set(PeekLook);
        // Over the game itself, so the HUD's keyline keeps it readable on bright wallpaper.
        peekBar.Keyline = true;
        peekLayer.gameObject.SetActive(false);
    }

    // ------------------------------------------------------------- state

    public void SetOpen(bool value)
    {
        if (value) OpenSheet(); else CloseSheet();
        SetCover();
    }

    // ESC's open and close (Red 2026-12-05 18:00:40 picked 交互设计's 2 · 先结霜再发牌, settings_motion/esc/design/DESIGN.md
    // variant B; 18:37:43 "可以，就这个" for the glass at 0.32 s). Opening, the glass (frost and veil) dissolves in over the paused
    // frame, OutCubic over 0.32 s; the frame (title, tabs, rule, hint bar, corner) fades up in place, seen OutCubic((t - 0.03)/0.09);
    // the rows and the column are dealt from the right exactly as E deals them, and the yellow bar cuts on when its row lands (at
    // once if a key moves the focus first). Pressed again while the sheet still lifts, everything turns back from where it stands:
    // the leaving rows finish leaving, a full hand is dealt again, the glass rises from its alpha on the frost it has. The clocks
    // start a frame early, as the switch's (SPEC §7.1), so the press frame already answers.
    void OpenSheet()
    {
        var now = FrontRoomsTouchMotion.Now;
        var c = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        var reopening = closing;
        var glassNow = GlassAt(now);
        var frameNow = FrameAt(c);
        var lastAt = switchAt;
        if (!reopening) EndSwitch();
        closing = false;
        open = true;
        gameObject.SetActive(true);
        transform.SetSiblingIndex(menu.GetSiblingIndex() + 1);
        // The game's 'Menu' (its pause wash) stays clear while the sheet is up: under the dissolving glass is the game itself.
        if (overlayGroup != null) overlayGroup.alpha = 0f;
        sheetGroup.alpha = 1f;
        sheetGroup.blocksRaycasts = true;
        if (!reopening) CaptureFrost();
        pageOpen = false;
        StopPageMotion();
        keyMap.SetActive(false);
        if (padMap != null) padMap.SetActive(false);
        page = keyMap;
        corner = Corner.None;
        if (FrontRoomsLanguage.Current != wordsIn) Reword();
        signature = null;
        ResetOpen();
        // DISPLAY reads the displays and the screen again and starts a new draft (12-11).
        FrontRoomsDisplay.SheetOpened();
        displayRevision = FrontRoomsDisplay.Revision;
        // CONTROLS puts the scheme in hand first as the sheet opens (Red, 2026-11-01), so it has the focus there.
        FrontRoomsSettingsMenu.LatchControlsOrder();
        rows = ListRows();
        Focus = FirstSelectable();
        glassReduced = FrontRoomsHandheld.ReduceMotion;
        glassUp = true;
        glassAt = frameAt = c;
        glassFrom = glassNow;
        frameFrom = frameNow;
        switchAt = c;
        switchSide = 1;
        switchReduced = glassReduced;
        var last = LastSlot();
        switchStep = switchReduced ? 0f : Mathf.Min(DealStep, DealSpread / Mathf.Max(1, last));
        dealEnd = switchAt + (switchReduced ? HandIn + HandInS : DealInAt + last * switchStep + Mathf.Max(DealInX, TickAt + TickS));
        animateUntil = Mathf.Max(animateUntil, dealEnd + .05f);
        openDeal = true;
        openBarFocus = Focus;
        openBarAt = switchAt + (switchReduced ? HandIn + HandInS : DealInAt + SlotOf(Mathf.Max(0, Focus)) * switchStep + DealInX);
        // A reopen's leaving rows keep their own beats on the new clock.
        if (reopening) foreach (var g in ghosts) g.Delay += lastAt - switchAt;
        Refresh();
        for (var i = 0; !switchReduced && i < rows.Count && i < views.Count; i++)
            if (rows[i].Kind == Kind.Language) languageStrip.Deal(switchSide, switchAt + DealInAt + SlotOf(i) * switchStep + SwingAt - now);
        AnimateSwitch(now);
        AnimateGlass(now);
    }

    // ESC again, a pad's B or Start, RESUME, or any phase change: the run resumes on the press frame. The rows, an open map and the
    // column leave to the right from where they are, top first in a quicker wave (card k at k x min(0.008, 0.04 / (n - 1)) s);
    // the frame fades, 1 - OutCubic(t/0.05); the glass holds that one frame, so the cover drops under a whole sheet, then lifts
    // over the live run as a0 (1 - u/0.32)^2.5. Clear, the sheet goes off and lets go of the frost and the picture (FinishClose).
    // Every phase change calls this: with nothing open it does nothing (a close already lifting goes on).
    void CloseSheet()
    {
        if (!open)
        {
            if (!closing && overlayGroup != null) overlayGroup.alpha = 1f;
            return;
        }
        var now = FrontRoomsTouchMotion.Now;
        var c = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        var glassNow = GlassAt(now);
        var frameNow = FrameAt(c);
        // Closed by any route, DISPLAY's unanswered question goes back and its draft is dropped (12-11).
        FrontRoomsDisplay.SheetClosed();
        open = false;
        if (Peeking) SetPeek(false);
        // 'Menu' back as it was: the game switches it off in this same call (SetPhase), so its wash is never drawn.
        if (overlayGroup != null) overlayGroup.alpha = 1f;
        sheetGroup.blocksRaycasts = false;
        closing = true;
        glassReduced = FrontRoomsHandheld.ReduceMotion;
        glassUp = false;
        glassAt = now;
        frameAt = c;
        glassFrom = glassNow;
        frameFrom = frameNow;
        if (cornerSwapAt > -5f) SwapCorner(1f);
        if (closingPage != null) { closingPage.SetActive(false); closingPage = null; }
        var fromPage = pageOpen;
        switchAt = dealEnd = c;
        switchReduced = glassReduced;
        openDeal = false;
        DealOut(fromPage);
        pageOpen = false;
        // Both maps shut but one leaving as a card (a capture ends with them), and the END RUN key reads again (2026-10-31).
        if (!fromPage || page != keyMap) keyMap.SetActive(false);
        if (padMap != null && (!fromPage || page != padMap)) padMap.SetActive(false);
        FrontRoomsInput.SuspendRestart = false;
        var top = 0;
        foreach (var g in ghosts) top = Mathf.Max(top, g.Slot);
        var step = switchReduced ? 0f : Mathf.Min(CloseStep, CloseSpread / Mathf.Max(1, top));
        ghostEnd = switchAt;
        foreach (var g in ghosts)
        {
            g.Delay = step * g.Slot;
            g.Dir = 1f;
            ghostEnd = Mathf.Max(ghostEnd, switchAt + g.Delay + (switchReduced ? HandOutS : DealOutS));
        }
        dealBar.gameObject.SetActive(false);
        AnimateClose(now);
    }

    // The glass's alpha at a time: rising OutCubic over 0.32 s from where it stood, or held on the close's press frame and lifting
    // as a0 (1 - u/0.32)^2.5 (the old hand's own curve, SPEC §7.3); still at either end.
    float GlassAt(float now)
    {
        if (glassAt < -5f) return glass;
        var t = (now - glassAt) / GlassS;
        if (glassUp) return t >= 1f ? 1f : glassFrom + (1f - glassFrom) * OutCubic(t);
        return t >= 1f ? 0f : glassFrom * Mathf.Pow(1f - Mathf.Clamp01(t), 2.5f);
    }

    // The frame's seen at a time: up OutCubic((t - 0.03)/0.09), down 1 - OutCubic(t/0.05) (the corner's word timings, SPEC §7.10);
    // under Reduce Motion with the rows, up OutCubic((t - 0.02)/0.10), down 1 - OutCubic(t/0.06) (§7.11).
    float FrameAt(float now)
    {
        if (frameAt < -5f) return frameSeen;
        var t = now - frameAt;
        if (glassUp) return frameFrom + (1f - frameFrom) * (glassReduced ? OutCubic((t - HandIn) / HandInS) : OutCubic((t - FrameInAt) / FrameInS));
        return frameFrom * (1f - OutCubic(t / (glassReduced ? HandOutS : FrameOutS)));
    }

    // Each frame of an opening or a closing, and on its press frame: the glass and the frame. The frost takes 0.14a / (1 - 0.86a)
    // and the veil 0.86a, which together are the flattened dissolve game (1 - a) + glass a in linear light; the root's opaque Ink
    // comes on only at a = 1 (no pixel changes then: the frost is opaque), so only then can the cover go up (SetCover). With no
    // frost (the warm pass had the camera at the press) the opaque veil alone takes a.
    void AnimateGlass(float now)
    {
        if (glassAt < -5f && frameAt < -5f) return;
        glass = GlassAt(now);
        frameSeen = FrameAt(now);
        var whole = glass >= 1f;
        sheet.color = new Color(Ink.r, Ink.g, Ink.b, whole ? 1f : 0f);
        backing.color = sheet.color;
        if (frost.enabled)
        {
            frost.color = new Color(1f, 1f, 1f, whole ? 1f : .14f * glass / (1f - .86f * glass));
            veil.color = new Color(Ink.r, Ink.g, Ink.b, .86f * glass);
        }
        else veil.color = new Color(Ink.r, Ink.g, Ink.b, glass);
        var chrome = Pa(frameSeen);
        if (glassUp && whole && now - frameAt >= (glassReduced ? HandIn + HandInS : FrameInAt + FrameInS))
        {
            // At rest: whole, the frame up.
            glassAt = frameAt = -10f;
            glass = frameSeen = 1f;
            chrome = 1f;
        }
        titleGroup.alpha = tabsGroup.alpha = ruleGroup.alpha = chrome;
        foreach (var g in cornerGroups) g.alpha = cornerFade.Current * chrome;
    }

    // Each frame while the sheet lifts: the glass and the frame, the old hand leaving right. The column and LANGUAGE's strip the
    // old hand gives back as it goes stay hidden; clear, the sheet goes off.
    void AnimateClose(float now)
    {
        AnimateGlass(now);
        AnimateSwitch(now);
        detailGroup.alpha = 0f;
        if (stripCard == null) stripGroup.alpha = 0f;
        if (now - glassAt >= GlassS && ghosts.Count == 0) FinishClose();
    }

    void FinishClose()
    {
        closing = false;
        if (ghosts.Count > 0) DropGhosts();
        glassAt = frameAt = -10f;
        glass = frameSeen = 0f;
        switchAt = dealEnd = -10f;
        detailGroup.alpha = detailFade.Current;
        stripGroup.alpha = 1f;
        sheetGroup.blocksRaycasts = true;
        phoneRowPage = null;
        gameObject.SetActive(false);
        ReleaseFrost();
        ReleasePreview();
        DrawPhone();
    }

    void SetPeek(bool value)
    {
        Peeking = value;
        if (sheetGroup != null) sheetGroup.alpha = value ? 0f : 1f;
        SetCover();
        if (peekLayer != null) peekLayer.gameObject.SetActive(value);
        if (peekMeter != null) peekMeter.gameObject.SetActive(phoneRowPage == null);
        if (value && peekBar != null) peekBar.Set(PeekStepRow() != null ? PeekStep : PeekLook);
        DrawPhone();
    }

    // A peek's bar: BACK, and CHANGE where ← → step the row (a phone row's peek, PeekStepRow).
    static readonly Prompt[] PeekLook = { new Prompt(PromptRole.Back, "{0}  BACK") };
    static readonly Prompt[] PeekStep = { new Prompt(PromptRole.Back, "{0}  BACK"), new Prompt(PromptRole.Change, "{0}  CHANGE") };

    /// <summary>The row a peek steps (Red's D-TP1 a with Q-b, 2026-12-04 21:1x: the iPhone peek's ROW CARD and this, so a pad
    /// does the same on every platform): the focused phone row with two choices or more, as 交互设计's card takes it; never
    /// REDUCE SCREEN EFFECTS, whose effects live on the 3D handset only. Null in GRAPHICS' peek, which only looks.</summary>
    Row PeekStepRow()
    {
        if (phoneRowPage == null || rows == null || Focus < 0 || Focus >= rows.Count) return null;
        var r = rows[Focus];
        return r.PhonePage.HasValue && r.Key != FrontRoomsSettingsMenu.Key.PhoneReduce && r.Options != null && r.Options.Length >= 2 ? r : null;
    }

    // ------------------------------------------------------------- the group switch (Q / E): 4 · RE-DEAL

    // Red, 2026-12-05 12:21 (交互设计's chat: "选4redeal"), of 交互设计's four directions (settings_motion/final/SPEC.md §4 · 4; its
    // numbers are the ones the final clips were drawn with, settings_motion/fix/tools/motion.py). The rows are cards. The new
    // group's are dealt in from the key's side, top first: each from 24 px out over 0.14 s (ease-out quart), its alpha
    // 1 - (1 - u/0.10)^3, the first 0.04 s after the press and each next Δ later, Δ = min(0.014, 0.06 / (slots - 1)); a leading
    // section header comes with the first row, and the picture column is card 0. The old cards slide 18 px the other way over
    // 0.05 s at alpha (1 - u/0.05)^2.5, each starting a beat (0.04 s) ahead of the new card at its height: they leave in the
    // deal's wave, top first, and the list is never empty. An open map leaves as one card. The yellow bar is drawn apart from
    // the cards and cuts to the new focused row on the press frame; each landing row's divider ticks (0.07 s after its card
    // starts, +0.30 decaying as (1 - τ/0.16)^2); LANGUAGE's charms swing as their row lands (FrontRoomsLanguageStrip.Deal). The
    // tab words, the rule and the chips cut; out of a map the corner's boxes stay and only their words fade through. A press
    // while a group is still arriving turns its cards round from where they are (newest wins; the old hand still leaving is
    // dropped). Reduce Motion: one hand-over, no stagger, no move, no tick, no swing: old seen a0 (1 - OutCubic(t/0.06)), new
    // seen OutCubic((t - 0.02)/0.10). The clock starts a frame early, 1/60 s at most, so the press frame already draws the
    // switch's first frame and never runs past the clips' press frame (SPEC §7.1). The distances are shares of the list's
    // width, 24 and 18 px of the 1026 px list (§7.14). The switch and the strip's swing both run on FrontRoomsTouchMotion.Now.
    const float DealInPx = 24f, DealInAt = .04f, DealInX = .14f, DealInA = .10f, DealOutPx = 18f, DealOutS = .05f, DealSpread = .06f,
        DealStep = .014f, TickAt = .07f, TickS = .16f, TickA = .30f, SwingAt = .10f, HandIn = .02f, HandInS = .10f, HandOutS = .06f,
        WordOutS = .05f, WordInAt = .03f, WordInS = .09f, DividerAlpha = .08f;
    float switchAt = -10f, switchStep, dealEnd = -10f, ghostEnd = -10f;
    int switchSide = 1;
    bool switchReduced;

    // A card of the old hand: a row, the whole list with an open map, or the picture column. Top: its top on screen (list-local),
    // until the new list is laid out and gives it its beat, Delay.
    sealed class Card
    {
        public RectTransform Rect;
        public CanvasGroup Group;
        public float BaseX, X0, A0 = 1f, Top, Delay, Dir = -1f;
        public int Slot;
    }

    readonly List<Card> ghosts = new List<Card>();
    readonly List<RowView> ghostRows = new List<RowView>();
    RectTransform ghostMask, ghostContent, ghostColumn;
    CanvasGroup ghostGroup, ghostColumnGroup, stripGroup;
    // The picture column's parts, lent to the old hand while it leaves (a held frame: nothing renders into the picture then).
    RectTransform[] columnParts;
    bool columnLent;
    // The open map the old hand took; LANGUAGE's strip, which stays in the list and follows its old row's card out.
    FrontRoomsKeyMapView ghostMap;
    Card stripCard;
    float stripLeft, stripTop;
    Image dealBar;
    // Out of a map: BACK · DEFAULTS hand the corner back to RESUME · END RUN (SwapCorner), their words' alphas at the press.
    float cornerSwapAt = -10f, pageBackWord = 1f, pageDefaultsWord = 1f;
    // The language the corner's buttons were last fitted in (FitCorner): another one in force came without
    // FrontRoomsLanguage.Changed.
    FrontRoomsLanguage.Language wordsIn;
    readonly Dictionary<Image, List<Image>> keylineEdges = new Dictionary<Image, List<Image>>();

    static float OutCubic(float t) { t = Mathf.Clamp01(t); var u = 1f - t; return 1f - u * u * u; }

    // What the eye reads, as an alpha: Unity blends the sheet in linear light (SPEC §2.6).
    static float Pa(float seen) => Mathf.Pow(Mathf.Clamp01(seen), 2.2f);

    bool Dealing(float now) => switchAt > -5f && now < dealEnd;

    // The deal's distances scale with the list (SPEC §7.14): 24 and 18 px on the 1026 px list, 15 and 11 px at its narrowest
    // (640 px, a window narrower than 16:9), as the touch sheet scales its own.
    float ListShare => Mathf.Clamp(listContent.sizeDelta.x, 640f, 1026f) / 1026f;

    // A card's slot: the list's items top to bottom, a leading section header sharing the first row's.
    int SlotOf(int i) => rows != null && rows.Count > 1 && rows[0].Kind == Kind.Header ? Mathf.Max(0, i - 1) : i;

    int LastSlot() => rows == null || rows.Count == 0 ? 0 : SlotOf(rows.Count - 1);

    // The slot of the new list's lowest card whose top is at or above y (0 above the first).
    int SlotAt(float y)
    {
        var best = 0;
        for (var i = 0; i < views.Count && i < rows.Count; i++)
            if (views[i] != null && views[i].Y <= y + .5f) best = Mathf.Max(best, SlotOf(i));
        return best;
    }

    // An arriving card's time since it started: 0.04 s and its slot's beats after the press (at once under Reduce Motion).
    float SinceDealt(int slot, float now) => now - switchAt - (switchReduced ? 0f : DealInAt + slot * switchStep);

    float DealtX(float u) => switchReduced ? 0f : switchSide * DealInPx * ListShare * (1f - OutQuart(u / DealInX));

    float DealtAlpha(float u) => switchReduced ? Pa(OutCubic((u - HandIn) / HandInS)) : OutCubic(u / DealInA);

    // Where a row of the new hand (or the column, slot 0) stands: 0 at rest.
    float DealX(int slot, float now) => Dealing(now) ? DealtX(SinceDealt(slot, now)) : 0f;

    /// <summary>Shows group <paramref name="index"/> (wrapping), dealt in from <paramref name="side"/>: -1 from the left (Q, LB,
    /// the Q chip, a tab left of this one), +1 from the right (E, Tab, RB, the E chip, a tab to the right). The tab already shown
    /// does nothing.</summary>
    void SetTab(int index, int side)
    {
        var n = FrontRoomsSettingsMenu.Tabs.Length;
        var next = FrontRoomsSettingsMenu.Tabs[(index % n + n) % n];
        if (next == CurrentTab) return;
        var now = FrontRoomsTouchMotion.Now;
        switchAt = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        switchSide = side < 0 ? -1 : 1;
        switchReduced = FrontRoomsHandheld.ReduceMotion;
        openDeal = false;
        // The old hand: every card on screen, at rest or still arriving, from where the last frame drew it. A map leaves with its
        // list as one card, and the corner goes back to RESUME · END RUN with its words fading through.
        var fromPage = pageOpen;
        DealOut(fromPage);
        if (fromPage)
        {
            pageOpen = false;
            pageBackWord = pageBackText.color.a;
            pageDefaultsWord = pageDefaultsText.color.a;
            cornerFade.Snap(1f);
            cornerSwapAt = switchAt;
        }
        if (closingPage != null) { closingPage.SetActive(false); closingPage = null; }
        corner = Corner.None;
        dragRow = -1;
        CurrentTab = next;
        ResetOpen();
        signature = null;
        FrontRoomsSettingsMenu.LatchControlsOrder();
        rows = ListRows();
        var last = LastSlot();
        switchStep = switchReduced ? 0f : Mathf.Min(DealStep, DealSpread / Mathf.Max(1, last));
        dealEnd = switchAt + (switchReduced ? HandIn + HandInS : DealInAt + last * switchStep + Mathf.Max(DealInX, TickAt + TickS));
        animateUntil = Mathf.Max(animateUntil, dealEnd + .05f);
        Focus = FirstSelectable();
        Refresh();
        // The old cards' beats against the new list, laid out now; LANGUAGE's charms swing as their row lands.
        ghostEnd = switchAt;
        foreach (var c in ghosts)
        {
            c.Delay = switchReduced ? 0f : switchStep * SlotAt(c.Top);
            c.Dir = -switchSide;
            ghostEnd = Mathf.Max(ghostEnd, switchAt + c.Delay + (switchReduced ? HandOutS : DealOutS));
        }
        for (var i = 0; !switchReduced && i < rows.Count && i < views.Count; i++)
            if (rows[i].Kind == Kind.Language) languageStrip.Deal(switchSide, switchAt + DealInAt + SlotOf(i) * switchStep + SwingAt - now);
        AnimateSwitch(now);
    }

    // The old hand at the press, under the new one: the rows in a mask 24 px wider than the list's each side, at the scroll they
    // had, each a card (with an open map, the whole list one card); the picture column's parts lent to a card of their own.
    void DealOut(bool mapOpen)
    {
        DropGhosts();
        var scrolled = listContent.anchoredPosition.y;
        var reach = DealInPx * ListShare;
        Place(ghostMask, listMask.anchoredPosition.x - reach, -listMask.anchoredPosition.y, listMask.sizeDelta.x + 2f * reach, listMask.sizeDelta.y);
        Place(ghostContent, reach, -scrolled, listContent.sizeDelta.x, listContent.sizeDelta.y);
        ghostGroup.alpha = 1f;
        for (var i = 0; i < views.Count; i++)
        {
            var v = views[i];
            if (v == null) continue;
            var x = v.Rect.anchoredPosition.x;
            var a = v.Group != null ? v.Group.alpha : 1f;
            v.Rect.SetParent(ghostContent, false);
            // The bar cuts to the new focused row: the old hand has none, and no tick (its divider back to 8 %, SPEC §7.6).
            if (v.Bar != null) v.Bar.color = Color.clear;
            if (v.Divider != null) v.Divider.color = new Color(Paper.r, Paper.g, Paper.b, DividerAlpha);
            ghostRows.Add(v);
            if (mapOpen) continue;
            if (a <= .003f) { v.Rect.gameObject.SetActive(false); continue; }
            var card = new Card { Rect = v.Rect, Group = v.Group, X0 = x, A0 = a, Top = v.Y - scrolled, Slot = rows != null && i < rows.Count ? SlotOf(i) : i };
            ghosts.Add(card);
            if (rows != null && i < rows.Count && rows[i].Kind == Kind.Language && languageStrip.Root.gameObject.activeSelf)
            {
                stripCard = card;
                stripTop = v.Y - scrolled;
            }
        }
        views.Clear();
        if (mapOpen)
        {
            ghostMap = page;
            ClipOf(page).SetParent(ghostContent, false);
            ghosts.Add(new Card { Rect = ghostContent, Group = ghostGroup, BaseX = reach });
        }
        ghostMask.gameObject.SetActive(ghostRows.Count > 0);
        if (!PictureShown) return;
        var at = -M - DetailW;
        ghostColumn.anchoredPosition = new Vector2(at, -ListTop);
        foreach (var part in columnParts) part.SetParent(ghostColumn, false);
        columnLent = true;
        ghostColumn.gameObject.SetActive(true);
        ghosts.Add(new Card { Rect = ghostColumn, Group = ghostColumnGroup, BaseX = at, X0 = detail.anchoredPosition.x - at, A0 = detailGroup.alpha });
    }

    // The old hand gone: its rows destroyed; what it borrowed home (LANGUAGE's strip, the open map, the picture column's parts).
    void DropGhosts()
    {
        if (stripCard != null)
        {
            stripCard = null;
            stripGroup.alpha = 1f;
            if (!HasRow(Kind.Language)) languageStrip.SetActive(false);
        }
        if (ghostMap != null)
        {
            var clip = ClipOf(ghostMap);
            clip.SetParent(listContent, false);
            clip.SetAsFirstSibling();
            if (!pageOpen || page != ghostMap) ghostMap.SetActive(false);
            ghostMap = null;
        }
        foreach (var v in ghostRows) if (v != null && v.Rect != null) Destroy(v.Rect.gameObject);
        ghostRows.Clear();
        ghosts.Clear();
        ghostMask.gameObject.SetActive(false);
        if (columnLent) { ReturnColumn(); DrawDetail(); }
        ghostColumn.gameObject.SetActive(false);
        ghostEnd = -10f;
    }

    void ReturnColumn()
    {
        if (!columnLent) return;
        columnLent = false;
        foreach (var part in columnParts) part.SetParent(detail, false);
    }

    // A picture the new page wants takes the column's parts back once its card 0 starts to show (at once with no switch):
    // until then the old column keeps them and leaves with its frames (SPEC §7.8).
    bool ColumnDue(float now) => switchAt < -5f || DealtAlpha(SinceDealt(0, now)) > 0f;

    bool HasRow(Kind kind)
    {
        if (rows != null) foreach (var r in rows) if (r.Kind == kind) return true;
        return false;
    }

    // Each frame while a switch runs, and on its press frame: the new cards' alphas and ticks (LayoutRows places them), the
    // column and LANGUAGE's strip; the old hand; the corner out of a map.
    void AnimateSwitch(float now)
    {
        if (switchAt < -5f) return;
        var t = now - switchAt;
        var dealing = now < dealEnd;
        var lang = -1;
        for (var i = 0; i < views.Count && i < rows.Count; i++)
        {
            var v = views[i];
            if (v == null) continue;
            var u = SinceDealt(SlotOf(i), now);
            var a = dealing ? DealtAlpha(u) : 1f;
            if (v.Group != null) v.Group.alpha = a;
            if (rows[i].Kind == Kind.Language) lang = i;
            if (v.Divider == null) continue;
            // The tick lies over the divider as the clips draw it, 1 - (1 - 0.08 a)(1 - tick), seen through the card's alpha.
            var tau = u - TickAt;
            var tick = dealing && !switchReduced && tau >= 0f && tau < TickS ? TickA * (1f - tau / TickS) * (1f - tau / TickS) : 0f;
            v.Divider.color = new Color(Paper.r, Paper.g, Paper.b, tick > 0f ? Mathf.Min(1f, (1f - (1f - DividerAlpha * a) * (1f - tick)) / Mathf.Max(a, .001f)) : DividerAlpha);
        }
        var cu = SinceDealt(0, now);
        // GRAPHICS' picture, wanted while the old hand still has the column's parts (a phone row's picture leaving straight
        // into GRAPHICS), takes them back as its own card starts to show.
        if (open && columnLent && PictureShown && ColumnDue(now)) { ReturnColumn(); DrawDetail(); }
        detail.anchoredPosition = new Vector2(-M - DetailW + (dealing ? DealtX(cu) : 0f), -ListTop);
        detailGroup.alpha = detailFade.Current * (dealing ? DealtAlpha(cu) : 1f);
        if (lang >= 0) stripGroup.alpha = dealing ? DealtAlpha(SinceDealt(SlotOf(lang), now)) : 1f;
        foreach (var c in ghosts)
        {
            var u = t - c.Delay;
            var x = switchReduced ? c.X0 : c.X0 + c.Dir * DealOutPx * ListShare * Mathf.Clamp01(u / DealOutS);
            var a = switchReduced ? Pa(Mathf.Pow(c.A0, 1f / 2.2f) * (1f - OutCubic(u / HandOutS))) : c.A0 * Mathf.Pow(1f - Mathf.Clamp01(u / DealOutS), 2.5f);
            c.Rect.anchoredPosition = new Vector2(c.BaseX + x, c.Rect.anchoredPosition.y);
            if (c.Group != null) c.Group.alpha = a;
            if (c != stripCard) continue;
            languageStrip.PlaceAt(stripLeft + x, stripTop + listContent.anchoredPosition.y);
            stripGroup.alpha = a;
        }
        if (ghosts.Count > 0 && now >= ghostEnd) DropGhosts();
        if (cornerSwapAt > -5f) SwapCorner(now - cornerSwapAt);
        if (!dealing && ghosts.Count == 0 && cornerSwapAt < -5f) FinishSwitch();
    }

    // The switch over: every card at rest, the bars back in their rows.
    void FinishSwitch()
    {
        switchAt = dealEnd = -10f;
        openDeal = false;
        foreach (var v in views)
        {
            if (v == null) continue;
            if (v.Group != null) v.Group.alpha = 1f;
            if (v.Divider != null) v.Divider.color = new Color(Paper.r, Paper.g, Paper.b, DividerAlpha);
        }
        stripGroup.alpha = 1f;
        detail.anchoredPosition = new Vector2(-M - DetailW, -ListTop);
        detailGroup.alpha = detailFade.Current;
        if (!open || rows == null) return;
        LayoutRows();
        if (HasRow(Kind.Language)) PlaceLanguageStrip();
    }

    // A switch cut short: the sheet opening or closing.
    void EndSwitch()
    {
        DropGhosts();
        if (cornerSwapAt > -5f) SwapCorner(1f);
        FinishSwitch();
    }

    // Out of a map (SPEC §7.4): a box at the same place stays at full strength and only its word fades through (old seen
    // 1 - OutCubic(t/0.05), new OutCubic((t - 0.03)/0.09)), so no frame shows both words above 11 %; a box that moves or changes
    // size (another language's words) fades through with its word. Done by 0.12 s.
    void SwapCorner(float t)
    {
        var done = t >= WordInAt + WordInS;
        var gone = Pa(1f - OutCubic(t / WordOutS));
        var come = Pa(OutCubic((t - WordInAt) / WordInS));
        SwapButton(pageBack, pageBackText, pageBackWord, back, backText, gone, come, done);
        SwapButton(pageDefaults, pageDefaultsText, pageDefaultsWord, restart, restartText, gone, come, done);
        if (!done) return;
        cornerSwapAt = -10f;
        PaintCorner(back, backText, corner == Corner.Resume);
        PaintCorner(restart, restartText, corner == Corner.EndRun);
        ShowPage();
    }

    void SwapButton(Image from, Text fromWord, float fromAlpha, Image to, Text toWord, float gone, float come, bool done)
    {
        var a = from.rectTransform;
        var b = to.rectTransform;
        var same = (a.anchoredPosition - b.anchoredPosition).sqrMagnitude < .25f && (a.sizeDelta - b.sizeDelta).sqrMagnitude < .25f;
        if (keylineEdges.TryGetValue(from, out var edges))
            foreach (var e in edges) e.color = new Color(Paper.r, Paper.g, Paper.b, done || !same ? .5f : 0f);
        var fromGroup = from.GetComponent<CanvasGroup>();
        var toGroup = to.GetComponent<CanvasGroup>();
        if (done)
        {
            fromWord.color = new Color(Paper.r, Paper.g, Paper.b, fromAlpha);
            if (fromGroup != null) fromGroup.alpha = cornerFade.Current;
            if (toGroup != null) toGroup.alpha = cornerFade.Current;
            return;
        }
        fromWord.color = new Color(Paper.r, Paper.g, Paper.b, fromAlpha * (same ? gone : 1f));
        var w = toWord.color;
        toWord.color = new Color(w.r, w.g, w.b, same ? come : 1f);
        if (fromGroup != null) fromGroup.alpha = same ? 1f : gone;
        if (toGroup != null) toGroup.alpha = same ? 1f : come;
    }

    int FirstSelectable()
    {
        rows = ListRows();
        for (var i = 0; i < rows.Count; i++) if (Selectable(rows[i])) return i;
        return 0;
    }

    static bool Selectable(Row r) => r.Kind != Kind.Header && r.Kind != Kind.Meter && r.Kind != Kind.Keys;

    /// <summary>The keys while the sheet is open (the game keeps Esc, H and T), and a pad's menu buttons (2026-10-31: the touch
    /// sheet's, "三端保持一致"): the d-pad or the left stick, A, B, X, Y, LB / RB.</summary>
    public void HandleKeys()
    {
        if (!open) return;
        var pad = FrontRoomsInput.ReadPadMenu();
        if (Peeking)
        {
            if (Input.GetKeyDown(KeyCode.Space) || Input.GetKeyDown(KeyCode.Return) || pad.Confirm || pad.Back || pad.Defaults) { SetPeek(false); return; }
            // A phone row's peek: ← → (or ↑ ↓, as the iPhone's card, a list, takes them) step the row's choice, clamped as the
            // card's step, and the phone redraws at once (DrawPhone through Refresh). Keys and a pad alike.
            var peekRow = PeekStepRow();
            if (peekRow == null) return;
            var d = Input.GetKeyDown(KeyCode.LeftArrow) || Input.GetKeyDown(KeyCode.A) || Input.GetKeyDown(KeyCode.UpArrow) || Input.GetKeyDown(KeyCode.W) ? -1
                : Input.GetKeyDown(KeyCode.RightArrow) || Input.GetKeyDown(KeyCode.D) || Input.GetKeyDown(KeyCode.DownArrow) || Input.GetKeyDown(KeyCode.S) ? 1
                : pad.Dir.x != 0 ? pad.Dir.x : pad.Dir.y > 0 ? -1 : pad.Dir.y < 0 ? 1 : 0;
            if (d == 0) return;
            var to = Mathf.Clamp(peekRow.Index + (d > 0 ? 1 : -1), 0, peekRow.Options.Length - 1);
            if (to != peekRow.Index) { FrontRoomsSettingsMenu.Set(peekRow, to); Refresh(); }
            return;
        }
        if (pageOpen) { HandlePageKeys(pad); return; }
        rows = ListRows();
        // B goes back as Esc does: the sheet's top level resumes the run. The press is swallowed for the rest of the frame, so
        // the game, which reads this frame after the sheet, does not take it for the pad's BACK out of a shot (2026-10-31).
        if (pad.Back) { if (!ConsumeEscape()) { FrontRoomsInput.ConsumeFrame(); FrontRoomsDesktopSettingsHost.RequestClose?.Invoke(); } return; }
        // DISPLAY's APPLYING and KEEP THIS DISPLAY? hold the keys until they are done (12-11).
        if (DisplayHolds) { HandleDisplayKeys(pad); return; }
        var tab = Input.GetKeyDown(KeyCode.Q) ? -1 : Input.GetKeyDown(KeyCode.E) || Input.GetKeyDown(KeyCode.Tab) ? 1 : pad.Tab;
        if (tab != 0) { SetTab((int)CurrentTab + tab, tab); return; }
        var move = Input.GetKeyDown(KeyCode.UpArrow) || Input.GetKeyDown(KeyCode.W) ? -1 : Input.GetKeyDown(KeyCode.DownArrow) || Input.GetKeyDown(KeyCode.S) ? 1
            : pad.Dir.y > 0 ? -1 : pad.Dir.y < 0 ? 1 : 0;
        var step = Input.GetKeyDown(KeyCode.LeftArrow) || Input.GetKeyDown(KeyCode.A) ? -1 : Input.GetKeyDown(KeyCode.RightArrow) || Input.GetKeyDown(KeyCode.D) ? 1 : pad.Dir.x;
        var press = Input.GetKeyDown(KeyCode.Return) || Input.GetKeyDown(KeyCode.KeypadEnter) || pad.Confirm;
        // The corner (RESUME, END RUN) has the focus: only ↑, ← → and a press reach it; X, Y and Space do nothing.
        if (corner != Corner.None) { HandleCorner(move, step, press); return; }
        // LANGUAGE unfolded: ← → and ↑ ↓ go through its grid, ↑ ↓ past its edge leave it, Enter picks (SETTINGS_MOTION.md, E3).
        if (langOpen && Focus >= 0 && Focus < rows.Count && rows[Focus].Kind == Kind.Language)
        {
            if (move != 0) { if (!languageStrip.StepRow(move)) { CloseLanguage(); MoveFocus(move); } return; }
            if (step != 0) { languageStrip.Step(step); return; }
            if (press || Input.GetKeyDown(KeyCode.Space)) { languageStrip.PickHighlighted(); return; }
        }
        if (move != 0) { MoveFocus(move); return; }
        if ((Input.GetKeyDown(KeyCode.Space) || pad.Defaults) && PictureShown) { SetPeek(true); return; }
        var row = Focus >= 0 && Focus < rows.Count ? rows[Focus] : null;
        if (row == null) return;
        var enter = press || Input.GetKeyDown(KeyCode.Space);
        if (row.Kind == Kind.Page && (enter || step > 0)) { OpenPage(); return; }
        if (row.Kind == Kind.Language)
        {
            // Folded: ← → go along the rail and change nothing; Enter, Space or A picks the charm chosen there, or on the current
            // one unfolds the grid.
            if (step != 0) languageStrip.Step(step);
            else if (enter && languageStrip.HighlightedLanguage != FrontRoomsLanguage.Current) languageStrip.PickHighlighted();
            else if (enter) OpenLanguage();
            return;
        }
        // A on a row with a picture previews it, as the touch sheet's A does (Enter keeps doing nothing there).
        if (pad.Confirm && row.Visual && row.Kind != Kind.Switch) { SetPeek(true); return; }
        // A row ESC closed opens again before Enter works its control.
        if (enter && Opens(row) && openRow != Focus) { armed = false; SetOpenRow(Focus); Refresh(); return; }
        if (step != 0) { FrontRoomsSettingsMenu.Step(row, step); Refresh(); return; }
        if (enter) { FrontRoomsSettingsMenu.Activate(row); Refresh(); return; }
        if (Input.GetKeyDown(KeyCode.Backspace) || Input.GetKeyDown(KeyCode.Delete) || pad.Reset) { FrontRoomsSettingsMenu.ResetRow(row); Refresh(); }
    }

    // ↑ ↓ through the selectable rows without wrapping, opening each in place (SETTINGS_MOTION.md); on a fresh sheet or tab the
    // first opens the focused row where it is. ↓ past the last reaches the corner's RESUME, as a pad reaches the touch sheet's
    // chips (2026-10-31), and ↑ from there comes back.
    void MoveFocus(int move)
    {
        if (move == 0 || rows == null) return;
        CloseLanguage();
        if (armed && Focus >= 0 && Focus < views.Count && views[Focus] != null && views[Focus].Opens && openRow != Focus)
        {
            armed = false;
            SetOpenRow(Focus);
            Refresh();
            return;
        }
        armed = false;
        for (var j = Focus + move; j >= 0 && j < rows.Count; j += move)
            if (Selectable(rows[j])) { Focus = j; languageStrip.Reset(); SetOpenRow(j); Refresh(); return; }
        if (move > 0) { corner = Corner.Resume; languageStrip.Reset(); SetOpenRow(-1); Refresh(); }
    }

    // The corner's buttons with keys or a pad: ← END RUN, → RESUME, ↑ back to the rows; Enter or A presses.
    void HandleCorner(int move, int step, bool press)
    {
        if (corner == Corner.None) return;
        if (move < 0) { corner = Corner.None; SetOpenRow(Focus); Refresh(); return; }
        if (step != 0) { corner = step < 0 ? Corner.EndRun : Corner.Resume; Refresh(); return; }
        if (!press) return;
        // The press that resumes or ends the run is swallowed for the rest of the frame (2026-10-31): A is the pad's USE (and
        // Enter may be the player's), and the game reads this frame after the sheet, so A on RESUME would open the door ahead.
        FrontRoomsInput.ConsumeFrame();
        if (corner == Corner.Resume) FrontRoomsDesktopSettingsHost.RequestClose?.Invoke();
        else FrontRoomsDesktopSettingsHost.RequestRestart?.Invoke();
    }

    /// <summary>ESC: out of the preview, a second-level page or an open row first, then the game closes the sheet.</summary>
    public bool ConsumeEscape()
    {
        // Esc (B) on DISPLAY's question goes back at once and keeps the sheet (12-11); while it lands, once it has. A revert in
        // flight, or one already asked for, cannot be asked for again: Esc closes the sheet then (12-11 review), and it lands.
        if (DisplayHolds)
        {
            if (!FrontRoomsDisplay.CanRevert) return false;
            FrontRoomsDisplay.Revert();
            Refresh();
            return true;
        }
        if (pageOpen && page.Capturing) { page.CancelCapture(); DrawPageDetail(); return true; }
        if (pageOpen) { ClosePage(); return true; }
        if (Peeking) { SetPeek(false); return true; }
        // An open row (or LANGUAGE's grid) closes first, then ESC goes back (SETTINGS_MOTION.md).
        if (langOpen) { CloseLanguage(); return true; }
        if (openRow < 0) return false;
        SetOpenRow(-1);
        Refresh();
        return true;
    }

    /// <summary>The unfolded map's keys: ← → or A D (a pad's d-pad or left stick) choose the next action left to right; ↑ ↓ or W S
    /// leave the graph for the rows above and below, which folds it; Q / E (LB / RB) change tab; Enter (A) listens, Backspace (X)
    /// resets the action, Delete (Y) DEFAULTS, B folds it.</summary>
    void HandlePageKeys(FrontRoomsInput.PadMenu pad)
    {
        // The map's y runs down the page, so up is -y: Vector2.down is the up key.
        var dir = Input.GetKeyDown(KeyCode.UpArrow) || Input.GetKeyDown(KeyCode.W) ? Vector2.down
            : Input.GetKeyDown(KeyCode.DownArrow) || Input.GetKeyDown(KeyCode.S) ? Vector2.up
            : Input.GetKeyDown(KeyCode.LeftArrow) || Input.GetKeyDown(KeyCode.A) ? Vector2.left
            : Input.GetKeyDown(KeyCode.RightArrow) || Input.GetKeyDown(KeyCode.D) ? Vector2.right
            : pad.Dir.x > 0 ? Vector2.right : pad.Dir.x < 0 ? Vector2.left : pad.Dir.y > 0 ? Vector2.down : pad.Dir.y < 0 ? Vector2.up : Vector2.zero;
        // Listening or asking: the view reads its own devices (Esc, MENU, B, A, Enter, a click). A direction held meanwhile (a
        // d-pad direction being bound) waits for its release, so it never moves the choice once the capture ends (2026-10-31).
        if (page.Capturing) { page.UpdateCapture(); FrontRoomsInput.HoldPadMenu(); DrawPageDetail(); return; }
        if (pad.Back) { ClosePage(); return; }
        if (dir.y != 0f) { var leave = dir.y < 0f ? -1 : 1; ClosePage(); MoveFocus(leave); return; }
        if (dir.x != 0f) { page.Step(dir.x > 0f ? 1 : -1); KeepChosenVisible(); DrawPageDetail(); return; }
        var tab = Input.GetKeyDown(KeyCode.Q) ? -1 : Input.GetKeyDown(KeyCode.E) || Input.GetKeyDown(KeyCode.Tab) ? 1 : pad.Tab;
        if (tab != 0) { SetTab((int)CurrentTab + tab, tab); return; }
        if (Input.GetKeyDown(KeyCode.Return) || Input.GetKeyDown(KeyCode.KeypadEnter) || Input.GetKeyDown(KeyCode.Space) || pad.Confirm) { page.BeginCapture(); DrawPageDetail(); return; }
        if (Input.GetKeyDown(KeyCode.Backspace) || pad.Reset) { page.ResetChosen(); DrawPageDetail(); return; }
        if (Input.GetKeyDown(KeyCode.Delete) || pad.Defaults) PressDefaults();
    }

    /// <summary>DEFAULTS (Delete, a pad's Y): the first press asks, a second within 3 s puts the open page's device back
    /// (every key on KEYBOARD &amp; MOUSE, every button on CONTROLLER; 2026-10-31).</summary>
    void PressDefaults()
    {
        if (page.AllDefault) return;
        if (Time.unscaledTime < defaultsArmedUntil)
        {
            defaultsArmedUntil = -1f;
            page.ResetAll();
        }
        else defaultsArmedUntil = Time.unscaledTime + 3f;
        DrawPageDetail();
    }

    /// <summary>Unfolds the focused Page row: CONTROLS' KEYBOARD &amp; MOUSE map, or its CONTROLLER map (2026-10-31). Only one row is
    /// open: a row open in place closes as it unfolds.</summary>
    void OpenPage()
    {
        if (pageOpen || rows == null || Focus < 0 || Focus >= views.Count || views[Focus] == null || !views[Focus].Unfolds) return;
        SetOpenRow(-1);
        var padRow = rows != null && Focus >= 0 && Focus < rows.Count && rows[Focus].Key == FrontRoomsSettingsMenu.Key.PadMap;
        // The CONTROLLER map is drawn on its first open (2026-10-31): its masks cost every launch otherwise. It sits right
        // after the keyboard's map, where Build put that one.
        if (padRow && padMap == null)
        {
            padMap = FrontRoomsKeyMapView.CreatePad(padClip, bayon, mono, Paper, Ink, Accent);
        }
        page = padRow ? padMap : keyMap;
        if (closingPage == page) closingPage = null;
        corner = Corner.None;
        armed = false;
        defaultsArmedUntil = -1f;
        pageOpen = true;
        page.SetActive(true);
        mapFitPage = null;
        FitMap();
        var now = FrontRoomsTouchMotion.Now;
        var v = views[Focus];
        v.UnfoldFrom = FoldAmount(v, now);
        v.IsUnfolded = true;
        v.UnfoldAt = now;
        animateUntil = now + 1f;
        FollowFocus();
        FadeUpCorner(FrontRoomsHandheld.ReduceMotion, .08f);
        Refresh();
        page.PlayOpen();
    }

    void ClosePage()
    {
        if (!pageOpen) return;
        pageOpen = false;
        // The whole graph fades out, then the row folds.
        page.PlayClose();
        closingPage = page;
        var now = FrontRoomsTouchMotion.Now;
        foreach (var v in views)
        {
            if (v == null || !v.Unfolds || !v.IsUnfolded) continue;
            v.FoldFrom = FoldAmount(v, now);
            v.IsUnfolded = false;
            v.FoldAt = now;
        }
        animateUntil = now + 1f;
        FollowFocus();
        FadeUpCorner(FrontRoomsHandheld.ReduceMotion, .1f);
        defaultsArmedUntil = -1f;
        Refresh();
    }

    /// <summary>Unfolds LANGUAGE into its grid under the row (E3); only one row is open.</summary>
    void OpenLanguage()
    {
        if (langOpen || rows == null || Focus < 0 || Focus >= views.Count || views[Focus] == null || rows[Focus].Kind != Kind.Language) return;
        SetOpenRow(-1);
        langOpen = true;
        armed = false;
        var now = FrontRoomsTouchMotion.Now;
        var v = views[Focus];
        v.FoldH = LangGridH;
        v.UnfoldFrom = FoldAmount(v, now);
        v.IsUnfolded = true;
        v.UnfoldAt = now;
        languageStrip.SetGrid(true);
        animateUntil = now + 1f;
        FollowFocus();
        Refresh();
    }

    // Folds LANGUAGE's grid: the cells fade, then the row folds and the rail comes back.
    void CloseLanguage()
    {
        if (!langOpen) return;
        langOpen = false;
        var now = FrontRoomsTouchMotion.Now;
        for (var i = 0; i < views.Count && i < rows.Count; i++)
        {
            var v = views[i];
            if (v == null || rows[i].Kind != Kind.Language || !v.IsUnfolded) continue;
            v.FoldFrom = FoldAmount(v, now);
            v.IsUnfolded = false;
            v.FoldAt = now;
        }
        languageStrip.SetGrid(false);
        animateUntil = now + 1f;
        FollowFocus();
        Refresh();
    }

    // The corner buttons and the hint line change their words at once; they fade up with the new ones.
    void FadeUpCorner(bool reduced, float delay)
    {
        if (reduced) { cornerFade.Snap(1f); return; }
        cornerFade.Restart(0f, 1f, .2f, FrontRoomsTouchMotion.Ease.OutCubic, delay);
    }

    // Everything where it rests, with no motion: the sheet opening.
    void StopPageMotion()
    {
        if (closingPage != null) closingPage.SetActive(false);
        closingPage = null;
        detailFade.Snap(1f);
        cornerFade.Snap(1f);
    }

    // Per frame: the list, the detail column, the corner buttons and the hint line follow the motion; a map folding fades out.
    void AnimatePageMotion()
    {
        detailGroup.alpha = detailFade.Current;
        foreach (var g in cornerGroups) g.alpha = cornerFade.Current;
        if (closingPage != null)
        {
            closingPage.Animate();
            if (!closingPage.Closing) closingPage = null;
        }
    }

    // A pick changes the whole sheet at once (README §7.2). Fixed words already set themselves
    // (FrontRoomsLanguage.Style); the buttons follow their words' widths.
    void OnLanguageChanged()
    {
        Reword();
        Refresh();
    }

    // What the words size, sized again: the corner now; the rows, the picture and an open map at the next Refresh. Also for a
    // language that came in without FrontRoomsLanguage.Changed (FrontRoomsLanguage.PreviewForTest, as the K6 captures do):
    // OpenSheet and Update find wordsIn behind and come here, so such a capture shows what a player's pick shows (VL582).
    void Reword()
    {
        FitCorner();
        signature = null;
        pictureH = -1f;
        mapFitPage = null;
    }

    // The corner's two pairs, RESUME · END RUN and BACK · DEFAULTS, fitted to this language's words (VL582, 平面视觉 2026-12-11):
    // each keyline button as wide as its word plus English's side padding (13 px a side, 64 px at least), the pair right-aligned
    // with its 12 px gap. DEFAULTS takes the wider of its two words, so the press that arms it (DEFAULTS?) leaves it in place.
    void FitCorner()
    {
        wordsIn = FrontRoomsLanguage.Current;
        FitKeyline(back, backText, 0f);
        FitKeyline(restart, restartText, back.rectTransform.sizeDelta.x + 12f);
        FitKeyline(pageBack, pageBackText, 0f);
        pageDefaultsText.text = FrontRoomsLanguage.T("DEFAULTS");
        var idle = pageDefaultsText.preferredWidth;
        pageDefaultsText.text = FrontRoomsLanguage.T("DEFAULTS?");
        if (pageDefaultsText.preferredWidth < idle) pageDefaultsText.text = FrontRoomsLanguage.T("DEFAULTS");
        FitKeyline(pageDefaults, pageDefaultsText, pageBack.rectTransform.sizeDelta.x + 12f);
        pageDefaultsText.text = FrontRoomsLanguage.T(Time.unscaledTime < defaultsArmedUntil ? "DEFAULTS?" : "DEFAULTS");
    }

    // The tab's rows without FRAME RATE NOW: on the desktop its reading sits in the GRAPHICS picture (Red, 2026-11-01).
    List<Row> ListRows() => FrontRoomsSettingsMenu.Rows(CurrentTab).FindAll(r => r.Kind != Kind.Meter);

    /// <summary>A map is unfolded and has the keys (Esc folds it before it closes the sheet).</summary>
    public bool PageOpen => pageOpen;

    void ShowPage()
    {
        // While a map is open the END RUN key reads nothing (browsing it with R must not end the run; the END RUN button still does).
        FrontRoomsInput.SuspendRestart = pageOpen;
        back.gameObject.SetActive(!pageOpen);
        restart.gameObject.SetActive(!pageOpen);
        // Out of a map by Q / E the old pair stays until its words have faded (SwapCorner).
        var leaving = cornerSwapAt > -5f;
        pageBack.gameObject.SetActive(pageOpen || leaving);
        pageDefaults.gameObject.SetActive(pageOpen || leaving);
        DrawPrompts();
    }

    // LANGUAGE's grid has the keys: the line is the grid's own, one CHOOSE, SET and how to fold it (VL487 D-7: not the sheet's
    // ← → CHANGE beside a CHOOSE, nor GRAPHICS' SPACE PREVIEW).
    bool LanguageGridHasKeys => langOpen && corner == Corner.None && rows != null && Focus >= 0 && Focus < rows.Count && rows[Focus].Kind == Kind.Language;

    /// <summary>The open map's size: at most 1.45x (the spec's 58 px pitch), as large as the list's height under its row and columns
    /// 1–12 allow (again whenever the window or the words change). The drawing as laid out, labels included (Bounds), is what
    /// must fit, both ways: UnitsTall is only the first guess. At 32:9 the canvas is 764 units tall and the callouts under the
    /// keyboard (SPRINT, START, MOVE) fell past the list's edge (交互设计 12-11, the settings line's aspect check). A few passes,
    /// since a label's words keep their size in px while the drawing scales; never under MapMinScale.</summary>
    void FitMap()
    {
        var view = listMask.rect.height;
        var wide = root.rect.width - 2f * M;
        if (page == mapFitPage && Mathf.Approximately(view, mapFitView) && Mathf.Approximately(wide, mapFitW)) return;
        mapFitPage = page;
        mapFitView = view;
        mapFitW = wide;
        var room = view - Mx.Row - 2f * MapPad;
        var k = Mathf.Clamp(room / page.UnitsTall, MapMinScale, MapMaxScale);
        page.SetScale(k);
        for (var pass = 0; pass < 4 && k > MapMinScale; pass++)
        {
            var drawn = page.Bounds;
            var fit = Mathf.Min(drawn.height > room ? room / drawn.height : 1f, drawn.width > wide ? wide / drawn.width : 1f);
            if (fit >= .995f) break;
            k = Mathf.Max(MapMinScale, k * fit);
            page.SetScale(k);
        }
        for (var i = 0; i < views.Count && i < rows.Count; i++)
            if (views[i] != null && views[i].Unfolds && IsRowOf(rows[i], page)) views[i].FoldH = Mathf.Ceil(page.Bounds.height + 2f * MapPad);
    }

    static bool IsRowOf(Row r, FrontRoomsKeyMapView map) => r.Key == (map.IsPad ? FrontRoomsSettingsMenu.Key.PadMap : FrontRoomsSettingsMenu.Key.KeyMap);

    // The chips and DEFAULTS while a map has the keys; the words of the chosen action are on its own label.
    void DrawPageDetail()
    {
        DrawPrompts();
        var asking = Time.unscaledTime < defaultsArmedUntil;
        pageDefaultsText.text = FrontRoomsLanguage.T(asking ? "DEFAULTS?" : "DEFAULTS");
        pageDefaultsText.color = new Color(Paper.r, Paper.g, Paper.b, page.AllDefault ? .4f : 1f);
    }

    // The list follows the chosen action when the graph is taller than the list (0.32 s, as it follows a row).
    void KeepChosenVisible()
    {
        var y = -ClipOf(page).anchoredPosition.y - page.Root.anchoredPosition.y;
        var chosen = page.ChosenRect;
        var view = listMask.rect.height;
        var target = scrollTo;
        if (y + chosen.y - MapPad < target) target = y + chosen.y - MapPad;
        else if (y + chosen.yMax + MapPad > target + view) target = y + chosen.yMax + MapPad - view;
        target = Mathf.Clamp(target, 0f, Mathf.Max(0f, contentH - view));
        if (Mathf.Approximately(target, scrollTo)) return;
        scrollFrom = scroll;
        scrollTo = target;
        scrollAt = FrontRoomsTouchMotion.Now;
        animateUntil = Mathf.Max(animateUntil, scrollAt + ScrollS + .05f);
    }

    // ------------------------------------------------------------- rows that open in place (SETTINGS_MOTION.md)

    static float OutQuart(float t) { t = Mathf.Clamp01(t); var u = 1f - t; return 1f - u * u * u * u; }
    static float InOutCubic(float t) => FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InOutCubic, t);

    /// <summary>The rows that open in place. A map row and LANGUAGE unfold instead; FRAME RATE NOW lives in the picture.</summary>
    static bool Opens(Row r) => r.Kind == Kind.Segments || r.Kind == Kind.Switch || r.Kind == Kind.Slider || r.Kind == Kind.Action || r.Kind == Kind.Picker;

    // No row open, the list at its top, and the first ↑ ↓ opening the focused row where it is: a fresh sheet or tab.
    void ResetOpen()
    {
        openRow = hoverRow = -1;
        openKey = FrontRoomsSettingsMenu.Key.None;
        langOpen = false;
        languageStrip.SetGrid(false, true);
        armed = true;
        scroll = scrollFrom = scrollTo = 0f;
        scrollAt = -100f;
    }

    /// <summary>Opens row <paramref name="index"/> in place and closes the one open before it (only one row is open); -1, or
    /// a row that unfolds instead, closes it.</summary>
    void SetOpenRow(int index)
    {
        if (index < 0 || index >= views.Count || views[index] == null || !views[index].Opens) index = -1;
        var now = FrontRoomsTouchMotion.Now;
        for (var i = 0; i < views.Count; i++)
        {
            var v = views[i];
            if (v == null || !v.Opens || v.IsOpen == (i == index)) continue;
            var amount = OpenAmount(v, now);
            v.IsOpen = i == index;
            if (v.IsOpen) { v.OpenAt = now; v.OpenFrom = amount; }
            else { v.CloseAt = now; v.CloseFrom = amount; }
        }
        openRow = index;
        openKey = index >= 0 ? rows[index].Key : FrontRoomsSettingsMenu.Key.None;
        animateUntil = now + 1f;
        FollowFocus();
    }

    // How far a row is open, 0..1: it opens in 0.24 s, ease-out quart, from wherever it was; closing, it waits for its second
    // line to fade (0.09 s), then folds in 0.18 s, ease-in-out cubic. Reduced motion: it jumps.
    static float OpenAmount(RowView v, float now)
    {
        if (!v.Opens) return 0f;
        if (FrontRoomsHandheld.ReduceMotion) return v.IsOpen ? 1f : 0f;
        if (v.IsOpen) return Mathf.Lerp(v.OpenFrom, 1f, OutQuart((now - v.OpenAt) / OpenS));
        return v.CloseFrom * (1f - InOutCubic((now - v.CloseAt - CloseFadeS) / CloseS));
    }

    // A second-line element's alpha, 0..1. Slot 0 is the sentence, then the notes left to right, then the default: each fades in
    // 0.18 s from 0.09 s, 0.035 s after the one before, where it stays (nothing drops or pushes, Red 20:5x); a closing row's fade
    // out together in 0.09 s. Reduced motion: all fade in 0.12 s.
    static float Reveal(RowView v, int slot, float now)
    {
        if (FrontRoomsHandheld.ReduceMotion) return v.IsOpen ? Mathf.Clamp01((now - v.OpenAt) / ReducedFadeS) : 0f;
        var shown = OutQuart(((v.IsOpen ? now : v.CloseAt) - v.OpenAt - RevealAt - slot * Stagger) / RevealS);
        return v.IsOpen ? shown : shown * (1f - Mathf.Clamp01((now - v.CloseAt) / CloseFadeS));
    }

    // How far a map row is unfolded, 0..1: in 0.26 s + 1 s per 1500 units, at most 0.52 s, ease-out quart, from wherever it was;
    // folding, it waits for the graph to fade (0.12 s), then folds in 0.22 s, ease-in-out cubic. Reduced motion: it jumps.
    static float FoldAmount(RowView v, float now)
    {
        if (!v.Unfolds) return 0f;
        if (FrontRoomsHandheld.ReduceMotion) return v.IsUnfolded ? 1f : 0f;
        if (v.IsUnfolded) return Mathf.Lerp(v.UnfoldFrom, 1f, OutQuart((now - v.UnfoldAt) / Mathf.Min(UnfoldMax, UnfoldMin + v.FoldH * UnfoldPerUnit)));
        return v.FoldFrom * (1f - InOutCubic((now - v.FoldAt - FoldFadeS) / FoldS));
    }

    // The list follows to show the whole focused row, with the section header it heads (0.32 s, ease-in-out), measured on the
    // heights the rows are going to: it only ever moves as far as the open row needs.
    void FollowFocus()
    {
        if (rows == null || Focus < 0 || Focus >= views.Count || Focus >= rows.Count || views[Focus] == null) return;
        var y = 8f;
        var top = 0f;
        var height = 0f;
        for (var i = 0; i < views.Count && i < rows.Count; i++)
        {
            var v = views[i];
            var h = v == null ? 0f : v.Opens && v.IsOpen ? v.OpenH : v.Unfolds && v.IsUnfolded ? v.RestH + v.FoldH : v.RestH;
            if (i == Focus) { top = y; height = h; }
            y += h;
        }
        var view = listMask.rect.height;
        // The header goes with its row, unless a graph needs the room.
        if (Focus > 0 && rows[Focus - 1].Kind == Kind.Header && views[Focus - 1] != null && height + views[Focus - 1].RestH <= view)
        {
            top -= views[Focus - 1].RestH;
            height += views[Focus - 1].RestH;
        }
        var target = scrollTo;
        if (top < target) target = top;
        else if (top + height > target + view) target = Mathf.Min(top, top + height - view);
        target = Mathf.Clamp(target, 0f, Mathf.Max(0f, y + 8f - view));
        scrollFrom = scroll;
        scrollTo = target;
        scrollAt = FrontRoomsTouchMotion.Now;
        animateUntil = Mathf.Max(animateUntil, scrollAt + ScrollS + .05f);
    }

    // On every Refresh and each frame while anything moves: each row's height from how far it is open, every row below it, its
    // bar, its underlay, its name and its second line; then the list's scroll.
    void LayoutRows()
    {
        if (rows == null) return;
        var now = FrontRoomsTouchMotion.Now;
        var w = listContent.sizeDelta.x;
        // While cards are dealt (SetTab) each row stands where its card is, and the bar stays out of the cards: one bar, drawn
        // apart at the focused row from the press frame.
        var dealing = Dealing(now);
        var dealt = false;
        var y = 8f;
        for (var i = 0; i < views.Count && i < rows.Count; i++)
        {
            var v = views[i];
            if (v == null) continue;
            var o = OpenAmount(v, now);
            var f = FoldAmount(v, now);
            v.H = v.Opens ? Mathf.Lerp(v.RestH, v.OpenH, o) : v.RestH + f * v.FoldH;
            v.Y = y;
            PlaceIn(v.Rect, DealX(SlotOf(i), now), y, w, v.H);
            y += v.H;
            if (rows[i].Kind == Kind.Header) continue;
            PlaceIn(v.Divider.rectTransform, 0f, v.H - 1f, w, 1f);
            // Its own bar, as tall as the row: it leads the open and folds with the row; a focused row at rest keeps it (while the
            // corner has the focus no row's bar shows and the focused button is yellow, 2026-10-31).
            var focus = i == Focus && corner == Corner.None;
            // A map row's bar stays at its name: its graph has its own bars.
            var barH = v.Unfolds ? v.RestH : v.H;
            // Interaction option B (Red 12-20): the open map row's bar is the path, not the cursor: a 2 px paper bar while the cursor
            // is inside its map (and while the map folds away with the cursor gone), the 4 px yellow bar again once the row has the
            // list's focus back. The open tab stays brand yellow (Red 12-11).
            var path = rows[i].Kind == Kind.Page && v.Unfolds && ((pageOpen && IsRowOf(rows[i], page)) || !focus);
            var hue = path ? Paper : Accent;
            var barW = path ? 2f : 4f;
            v.Bar.color = new Color(hue.r, hue.g, hue.b, dealing ? 0f : focus ? 1f : Mathf.Min(1f, Mathf.Max(o, f) * 4f));
            PlaceIn(v.Bar.rectTransform, 0f, 0f, barW, barH);
            // Opening, the bar waits for its row to land, or for a key that moves the focus (DESIGN.md §3).
            if (dealing && focus && (!openDeal || now >= openBarAt || Focus != openBarFocus))
            {
                dealBar.color = hue;
                PlaceIn(dealBar.rectTransform, 0f, v.Y, barW, barH);
                dealt = true;
            }
            if (v.Opens) AnimateOpen(v, rows[i], o, now, w, i == Focus || i == hoverRow);
            if (v.Unfolds && rows[i].Kind == Kind.Page) AnimateFold(v, rows[i], f, i == Focus || i == hoverRow);
        }
        if (dealBar.gameObject.activeSelf != dealt) dealBar.gameObject.SetActive(dealt);
        if (dealt) dealBar.rectTransform.SetAsLastSibling();
        // LANGUAGE's strip follows its row while rows move.
        if (CurrentTab == Tab.Assist && FrontRoomsTouchMotion.Now < animateUntil) PlaceLanguageStrip();
        contentH = y + 8f;
        listContent.sizeDelta = new Vector2(w, contentH);
        var s = FrontRoomsHandheld.ReduceMotion ? scrollTo : Mathf.Lerp(scrollFrom, scrollTo, InOutCubic((now - scrollAt) / ScrollS));
        scroll = Mathf.Clamp(s, 0f, Mathf.Max(0f, contentH - listMask.rect.height));
        listContent.anchoredPosition = new Vector2(0f, scroll);
    }

    // An open (or moving) row: its paper underlay at 7 %; its name 1.4x from its left end on its own centre line (the resting
    // Label while closed, so both rests are drawn at their own size); its second line's alphas.
    void AnimateOpen(RowView v, Row r, float o, float now, float w, bool bright)
    {
        v.Underlay.color = new Color(Paper.r, Paper.g, Paper.b, .07f * Mathf.Min(1f, o * 1.5f));
        PlaceIn(v.Underlay.rectTransform, 0f, 0f, w, v.H);
        var moving = o > .0005f;
        v.Label.enabled = !moving;
        v.LabelOpen.enabled = moving;
        var k = v.Label.fontSize * (1f + TitleGrow * OutQuart(o)) / Mathf.Max(1, v.LabelOpen.fontSize);
        v.LabelOpen.rectTransform.localScale = new Vector3(k, k, 1f);
        v.LabelOpen.color = new Color(Paper.r, Paper.g, Paper.b, bright ? 1f : .9f);
        Fade(v.Sentence, .88f * Reveal(v, 0, now));
        for (var n = 0; n < v.Notes.Count; n++)
            Fade(v.Notes[n], (v.NoteOf[n] < 0 ? .8f : v.NoteOf[n] == r.Index ? .95f : .5f) * Reveal(v, 1 + n, now));
        if (v.Rule != null) v.Rule.color = new Color(Paper.r, Paper.g, Paper.b, .6f * Reveal(v, 1 + v.RuleSlot, now));
        if (v.Default != null) Fade(v.Default, .45f * Reveal(v, 1 + v.Notes.Count, now));
    }

    // A map row unfolding: its name grows as an open row's does, its › turns to ⌄, its keycaps go (the graph has them), and its
    // graph sits under it, centred across columns 1–12.
    void AnimateFold(RowView v, Row r, float f, bool bright)
    {
        var moving = f > .0005f;
        v.Label.enabled = !moving;
        v.LabelOpen.enabled = moving;
        var k = v.Label.fontSize * (1f + TitleGrow * f) / Mathf.Max(1, v.LabelOpen.fontSize);
        v.LabelOpen.rectTransform.localScale = new Vector3(k, k, 1f);
        v.LabelOpen.color = new Color(Paper.r, Paper.g, Paper.b, bright ? 1f : .9f);
        v.Chevron.localRotation = Quaternion.Euler(0f, 0f, -90f * f);
        v.Caps.alpha = 1f - Mathf.Clamp01(f * 2.5f);
        v.Caps.gameObject.SetActive(f < .999f);
        var x = 24f + Mathf.Ceil(v.Label.preferredWidth) * (1f + TitleGrow * f) + Mx.WordGap;
        PlaceIn(v.Tag.rectTransform, x, 0f, Mathf.Max(0f, listContent.sizeDelta.x - 40f - x), Mx.Row);
        // A long label in a long language keeps the keycaps clear: the tag steps aside until they have gone.
        v.Tag.enabled = v.Tag.text.Length > 0 && (f > .5f || x + v.Tag.preferredWidth <= v.TagLimit - 12f);
        var map = pageOpen && IsRowOf(r, page) ? page : closingPage != null && IsRowOf(r, closingPage) ? closingPage : null;
        if (map == null) return;
        var b = map.Bounds;
        // Its clip is the part of the row unfolded so far, as wide as the list's mask; the graph sits in it where it rests.
        var top = Mathf.Round(v.Y + v.RestH);
        PlaceIn(ClipOf(map), 0f, top, Mathf.Max(listContent.sizeDelta.x, root.rect.width - 2f * M) + 24f, Mathf.Max(0f, Mathf.Round(v.Y + v.H) - top));
        map.PlaceAt(Mathf.Round(Mathf.Max(0f, (root.rect.width - 2f * M - b.width) * .5f) - b.x), Mathf.Round(v.Y + v.RestH + MapPad - b.y) - top);
    }

    RectTransform ClipOf(FrontRoomsKeyMapView map) => map.IsPad ? padClip : keyClip;

    static void Fade(Text t, float alpha)
    {
        if (t != null) t.color = new Color(Paper.r, Paper.g, Paper.b, alpha);
    }

    /// <summary>A keyline button at the bottom right, <paramref name="rightInset"/> left of the margin, sized for <paramref name="widest"/>.</summary>
    Image KeylineButton(string widest, float rightInset, out Text word)
    {
        var b = Img(root, Paper, 0f);
        b.rectTransform.anchorMin = b.rectTransform.anchorMax = new Vector2(1f, 0f); b.rectTransform.pivot = new Vector2(1f, 0f);
        word = Txt(b.rectTransform, widest, bayon, 20, Paper, TextAnchor.MiddleCenter);
        FitKeyline(b, word, rightInset);
        word.rectTransform.anchorMin = Vector2.zero; word.rectTransform.anchorMax = Vector2.one; word.rectTransform.offsetMin = word.rectTransform.offsetMax = Vector2.zero;
        var edges = new List<Image>(4);
        keylineEdges[b] = edges;
        foreach (var edge in new[] { new Vector4(0f, 1f, 1f, 1f), new Vector4(0f, 0f, 1f, 0f), new Vector4(0f, 0f, 0f, 1f), new Vector4(1f, 0f, 1f, 1f) })
        {
            var e = Img(b.rectTransform, Paper, .5f);
            edges.Add(e);
            var ert = e.rectTransform;
            ert.anchorMin = new Vector2(edge.x, edge.y); ert.anchorMax = new Vector2(edge.z, edge.w);
            ert.sizeDelta = new Vector2(edge.x == edge.z ? 1f : 0f, edge.y == edge.w ? 1f : 0f);
            ert.anchoredPosition = new Vector2(edge.x == edge.z ? (edge.x == 0f ? .5f : -.5f) : 0f, edge.y == edge.w ? (edge.y == 0f ? .5f : -.5f) : 0f);
        }
        return b;
    }

    void FitKeyline(Image b, Text word, float rightInset)
    {
        b.rectTransform.anchoredPosition = new Vector2(-M - rightInset, M - 16f);
        b.rectTransform.sizeDelta = new Vector2(Mathf.Max(64f, Mathf.Ceil(word.preferredWidth) + 26f), 38f);
    }

    void Update()
    {
        if (closing) { AnimateClose(FrontRoomsTouchMotion.Now); return; }
        if (!open) return;
        if (FrontRoomsLanguage.Current != wordsIn) OnLanguageChanged();
        if (Screen.width != shownW || Screen.height != shownH) { shownW = Screen.width; shownH = Screen.height; Refresh(); }
        // The list's width follows the canvas, which can settle a frame after the window does; DISPLAY's state moved (12-11); a new
        // width waits to be built for (Refresh).
        if (!Mathf.Approximately(ListWidth, listContent.sizeDelta.x) || FrontRoomsDisplay.Revision != displayRevision || laidWidth != builtWidth)
        {
            displayRevision = FrontRoomsDisplay.Revision;
            Refresh();
        }
        var fps = FrontRoomsQuality.MeasuredFps;
        var target = Mathf.Max(1, FrontRoomsQuality.TargetFps);
        var text = Mathf.RoundToInt(fps) + " FPS  ·  " + (1000f / Mathf.Max(1f, fps)).ToString("0.0") + " MS  ·  " + FrontRoomsLanguage.T("TARGET") + " " + target;
        var lit = Mathf.Clamp(Mathf.RoundToInt(10f * fps / target), 0, 10);
        // Its numbers in fixed columns, so the corner holds still as they change.
        frameText.text = Mathf.RoundToInt(fps).ToString().PadLeft(3) + " FPS  ·  " + (1000f / Mathf.Max(1f, fps)).ToString("0.0").PadLeft(5) + " MS  ·  " + FrontRoomsLanguage.T("TARGET") + " " + target;
        peekFrameText.text = text;
        for (var i = 0; i < 10; i++)
        {
            frameDashes[i].color = new Color(Paper.r, Paper.g, Paper.b, i < lit ? 1f : .2f);
            peekDashes[i].color = frameDashes[i].color;
        }
        if (FrontRoomsSettingsMenu.ResetArmedUntil > 0f && !FrontRoomsSettingsMenu.ResetArmed) { FrontRoomsSettingsMenu.ResetArmedUntil = -1f; Refresh(); }
        languageStrip.Animate();
        if (langOpen && CurrentTab == Tab.Assist)
        {
            var under = languageStrip.HighlightedLanguage;
            languagePreview.Show(under != FrontRoomsLanguage.Current ? under : null);
            languagePreview.Animate();
        }
        // The words follow the device in use and the pad in hand (another pad, or a PlayStation pad for an Xbox one). A pad
        // coming or going redraws the scheme words and the hint line's notice, and the notice's end brings the hints back
        // (2026-11-01).
        var pad = FrontRoomsInput.PadInUse;
        var device = UnityEngine.InputSystem.Gamepad.current;
        var playStation = FrontRoomsInput.PlayStationPad;
        var names = FrontRoomsInput.PadNames;
        var connected = FrontRoomsInput.PadConnected;
        var notice = FrontRoomsInput.NoticeLive;
        var at = FrontRoomsInput.LastChangeAt;
        if (pad != padShown || device != padDevice || playStation != playStationShown || names != namesShown || connected != connectedShown || notice != noticeShown || at != noticeAt)
        {
            padShown = pad; padDevice = device; playStationShown = playStation; namesShown = names; connectedShown = connected; noticeShown = notice; noticeAt = at;
            Refresh();
        }
        AnimatePageMotion();
        // The chips follow the state and the device in hand, and answer their presses (D4).
        DrawPrompts();
        bar.Tick();
        if (tabPrev != null) { tabPrev.Tick(); tabNext.Tick(); }
        if (captionBar.Root.gameObject.activeSelf) captionBar.Tick();
        if (Peeking) peekBar.Tick();
        // While a map is open every frame: a resized window keeps it on the grid.
        if (pageOpen) { LayoutFrame(); FitMap(); }
        if (FrontRoomsTouchMotion.Now < animateUntil || pageOpen) LayoutRows();
        AnimateSwitch(FrontRoomsTouchMotion.Now);
        PlacePicture();
        if (pageOpen)
        {
            page.Animate();
            if (defaultsArmedUntil > 0f && Time.unscaledTime >= defaultsArmedUntil) { defaultsArmedUntil = -1f; DrawPageDetail(); }
        }
        // Interaction option B (Red 12-20): the sheet behind an open map dims while it listens or asks (DimSheet, below).
        DimSheet();
        AnimateGlass(FrontRoomsTouchMotion.Now);
        RenderPreview();
        // The cover is decided last, after this frame's glass (SetCover).
        SetCover();
    }

    // Interaction option B (Red 12-20): while the open map listens or asks, one ink layer read at .66 covers the sheet behind it (the
    // tabs, the rows, the corner's buttons), with a window where the map's clip shows (the map dims its own drawing round the
    // socket, FrontRoomsKeyMapView) and under the prompt line, which stays bright with today's words; in 0.12 s, at once under
    // Reduce Motion. Self-contained: this block and its call in Update come out together.
    SheetDim sheetDim;
    readonly FrontRoomsTouchMotion.Value sheetDimIn = new FrontRoomsTouchMotion.Value();
    static readonly Vector3[] dimCorners = new Vector3[4];

    void DimSheet()
    {
        var on = pageOpen && page != null && page.Capturing;
        if (sheetDim == null)
        {
            if (!on) return;
            var rt = Node(root, "Sheet dim (a map listening)");
            rt.anchorMin = Vector2.zero; rt.anchorMax = Vector2.one;
            rt.offsetMin = new Vector2(-Mathf.Max(0f, frameInset), 0f); rt.offsetMax = new Vector2(Mathf.Max(0f, frameInset), 0f);
            fullScreen.Add(rt);
            sheetDim = rt.gameObject.AddComponent<SheetDim>();
            sheetDim.raycastTarget = false;
            sheetDim.color = new Color(Ink.r, Ink.g, Ink.b, 0f);
            rt.gameObject.SetActive(false);
        }
        sheetDimIn.To(on ? 1f : 0f, FrontRoomsHandheld.ReduceMotion ? 0f : .12f, FrontRoomsTouchMotion.Ease.OutCubic);
        var a = sheetDimIn.Current;
        var shown = a > .001f && page != null;
        if (sheetDim.gameObject.activeSelf != shown)
        {
            sheetDim.gameObject.SetActive(shown);
            // Over every part of the sheet, under the prompt line and its notices (they keep their place: nothing overlaps them).
            if (shown) { sheetDim.transform.SetAsLastSibling(); hints.transform.SetAsLastSibling(); bar.Root.SetAsLastSibling(); }
        }
        if (!shown) return;
        // What the eye reads, as an alpha (Pa): ink over the sheet, in linear light, as the map's own dim.
        sheetDim.color = new Color(Ink.r, Ink.g, Ink.b, (1f - Pa(1f - .66f)) * a);
        // The window: the open map's clip as the list's mask shows it, in the dim's own space.
        var clip = Inside(ClipOf(page), sheetDim.rectTransform);
        var list = Inside(listMask, sheetDim.rectTransform);
        sheetDim.Window = Rect.MinMaxRect(Mathf.Max(clip.xMin, list.xMin), Mathf.Max(clip.yMin, list.yMin), Mathf.Min(clip.xMax, list.xMax), Mathf.Min(clip.yMax, list.yMax));
    }

    // A rect's corners in another's local space (both axis-aligned on the canvas).
    static Rect Inside(RectTransform r, RectTransform space)
    {
        r.GetWorldCorners(dimCorners);
        var a = space.InverseTransformPoint(dimCorners[0]);
        var b = space.InverseTransformPoint(dimCorners[2]);
        return Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.y, b.y), Mathf.Max(a.x, b.x), Mathf.Max(a.y, b.y));
    }

    // Ink over its whole rect but a window (in its own local space): one layer, the map's clip left clear. A Graphic of its own names its
    // CanvasRenderer, as Image does: without one it draws nothing in the Editor (12-24, the first captures).
    [RequireComponent(typeof(CanvasRenderer))]
    sealed class SheetDim : MaskableGraphic
    {
        Rect window;

        public Rect Window
        {
            get => window;
            set { if (value == window) return; window = value; SetVerticesDirty(); }
        }

        protected override void OnPopulateMesh(VertexHelper vh)
        {
            vh.Clear();
            var r = rectTransform.rect;
            var w = Rect.MinMaxRect(Mathf.Max(window.xMin, r.xMin), Mathf.Max(window.yMin, r.yMin), Mathf.Min(window.xMax, r.xMax), Mathf.Min(window.yMax, r.yMax));
            if (w.width <= 0f || w.height <= 0f) { Quad(vh, r); return; }
            Quad(vh, Rect.MinMaxRect(r.xMin, w.yMax, r.xMax, r.yMax));
            Quad(vh, Rect.MinMaxRect(r.xMin, r.yMin, r.xMax, w.yMin));
            Quad(vh, Rect.MinMaxRect(r.xMin, w.yMin, w.xMin, w.yMax));
            Quad(vh, Rect.MinMaxRect(w.xMax, w.yMin, r.xMax, w.yMax));
        }

        void Quad(VertexHelper vh, Rect q)
        {
            if (q.width <= 0f || q.height <= 0f) return;
            var i = vh.currentVertCount;
            Color32 c = color;
            vh.AddVert(new Vector3(q.xMin, q.yMin), c, Vector2.zero);
            vh.AddVert(new Vector3(q.xMin, q.yMax), c, Vector2.zero);
            vh.AddVert(new Vector3(q.xMax, q.yMax), c, Vector2.zero);
            vh.AddVert(new Vector3(q.xMax, q.yMin), c, Vector2.zero);
            vh.AddTriangle(i, i + 1, i + 2);
            vh.AddTriangle(i + 2, i + 3, i);
        }
    }

    // ------------------------------------------------------------- draw

    public void Refresh()
    {
        if (!open) return;
        rows = ListRows();
        if (Focus >= rows.Count || Focus < 0 || !Selectable(rows[Focus])) Focus = FirstSelectable();
        LayoutFrame();
        DrawTabs();
        ShowPage();
        if (pageOpen) page.Refresh();
        // The list's width too (12-11): a 16:10, 21:9 or 32:9 change made from this sheet, or a window dragged narrower, moves it,
        // and the controls, notes and keylines stood where the old width put them while the clicks used the new one. A new sheet or
        // tab takes the width at once; a width that moves waits until it has rested 0.1 s (12-11 review).
        var laid = Mathf.RoundToInt(listContent.sizeDelta.x);
        if (laid != laidWidth) { laidWidth = laid; laidSince = Time.unscaledTime; }
        if (signature == null || Time.unscaledTime - laidSince >= .1f) builtWidth = laid;
        var sig = CurrentTab + "|" + builtWidth;
        foreach (var r in rows) sig += "|" + r.Key + r.Kind + (r.Options != null ? string.Join(",", r.Options) : "") + r.Label + r.Explain;
        if (sig != signature) { signature = sig; RebuildRows(); }
        HoldQuestion();
        UpdateRows();
        DrawDetail();
        if (pageOpen) DrawPageDetail();
    }

    // Columns 1–7 at 1920, narrower on a window narrower than 16:9.
    float ListWidth => Mathf.Clamp(root.rect.width - M - DetailW - M - 96f, 640f, 1026f);

    // Red 12-11 22:59: on a view wider than 16:9 the sheet's content stands in a centred content container, the 16:9 of the view's
    // height, so nothing flies to the edges; the frost, veil and backing still cover the screen. The phone's and the HUD's rule
    // (信息设计 PHONE_SCREEN_SPEC §3.3, FrontRooms3DGame.HudContentFrame): right edge = min(view right, floor(view.x / 2 + 8/9 view.y)).
    // At 16:9 and narrower the frame is the whole view and nothing moves. The root is the frame; the full-screen layers reach out.
    void FitContentFrame()
    {
        var view = root.parent as RectTransform;
        if (view == null) return;
        var w = view.rect.width;
        var inset = contentFrame != null && contentFrame.rect.width > 1f
            ? Mathf.Max(0f, (w - contentFrame.rect.width) * .5f)
            : Mathf.Max(0f, w - Mathf.Min(w, Mathf.Floor(w * .5f + 8f / 9f * view.rect.height)));
        if (Mathf.Approximately(inset, frameInset)) return;
        frameInset = inset;
        root.offsetMin = new Vector2(inset, 0f);
        root.offsetMax = new Vector2(-inset, 0f);
        foreach (var layer in fullScreen)
        {
            layer.offsetMin = new Vector2(-inset, 0f);
            layer.offsetMax = new Vector2(inset, 0f);
        }
    }

    void LayoutFrame()
    {
        FitContentFrame();
        var w = root.rect.width;
        var listW = ListWidth;
        // CONTROLS has no picture: its list has the right column too, for a map, and runs to just over the hint line.
        var controls = CurrentTab == Tab.Controls;
        Place(listMask, M, ListTop, controls ? Mathf.Max(listW, w - 2f * M) + 24f : listW + 24f, Mathf.Max(200f, root.rect.height - ListTop - (controls ? 96f : 120f)));
        listContent.sizeDelta = new Vector2(listW, listContent.sizeDelta.y);
        detail.anchoredPosition = new Vector2(-M - DetailW + DealX(0, FrontRoomsTouchMotion.Now), -ListTop);
        var read = FrontRoomsSettingsMenu.TextWidth("000 FPS  ·  000.0 MS  ·  " + FrontRoomsLanguage.T("TARGET") + " " + Mathf.Max(1, FrontRoomsQuality.TargetFps), 13f, true);
        if (read != frameReadW) { frameReadW = read; pictureH = -1f; }
        PlacePicture();
    }

    // The picture, its caption and its frame rate, kept clear of the corner's buttons whatever the window's shape (Red,
    // 2026-11-01: 版式错误, the column ran into END RUN): the column has until the buttons' top, and on a wide, short window the
    // picture gives way, keeping its proportions and its left edge.
    void PlacePicture()
    {
        // The picture heads the column: the words went into the rows (SETTINGS_MOTION.md).
        const float top = 0f, caption = 32f, clear = 4f, inset = 12f, dash = 16f, pitch = 19f;
        var buttonsTop = root.rect.height - ListTop - (M - 16f + 38f);
        var h = Mathf.Clamp(buttonsTop - clear - caption - top, 120f, PreviewH);
        if (Mathf.Approximately(h, pictureH)) return;
        pictureH = h;
        var w = Mathf.Round(h * DetailW / PreviewH);
        PlaceIn(preview2Frame.rectTransform, -1f, top - 1f, w + 2f, h + 2f);
        PlaceIn(preview.rectTransform, 0f, top, w, h);
        PlaceIn(phoneNode, 0f, top, w, h);
        if (phoneUp && !Peeking) DrawPhone();
        PlaceIn(previewCaption.rectTransform, 0f, top + h + 12f, DetailW, 20f);
        captionBar.Root.anchoredPosition = new Vector2(0f, -(top + h + 12f + 10f));
        PlaceIn(frameOsd, 0f, top, w, h);
        var dashes = h - inset - 4f;
        for (var i = 0; i < frameDashes.Count; i++) PlaceIn(frameDashes[i].rectTransform, w - inset - (frameDashes.Count - i) * pitch + (pitch - dash), dashes, dash, 4f);
        var line = dashes - 6f - 18f;
        PlaceIn(frameText.rectTransform, 0f, line, w - inset, 18f);
        PlaceIn(frameLabel.rectTransform, 0f, line, w - inset - frameReadW - 16f, 18f);
        // A picture too small for the word keeps the reading.
        frameLabel.enabled = frameLabel.preferredWidth + 16f + frameReadW + 2f * inset <= w;
    }

    void DrawTabs()
    {
        var names = FrontRoomsSettingsMenu.Tabs;
        while (tabTexts.Count < names.Length + 2)
        {
            // Q and E (a pad's LB and RB while one is in use) are prompt chips (D), their Text kept, empty, as the click target;
            // the rest are words: set once, so a language's face is not undone on every draw.
            var keycap = tabTexts.Count == 0 || tabTexts.Count == names.Length + 1;
            var t = Txt(tabsRoot, "", keycap ? mono : bayon, keycap ? 13 : 20, Paper, TextAnchor.UpperLeft);
            tabTexts.Add(t);
            tabRules.Add(Img(tabsRoot, Paper, 0f));
        }
        if (tabPrev == null)
        {
            tabPrev = TabChip(PromptRole.TabPrev);
            tabNext = TabChip(PromptRole.TabNext);
        }
        var x = 0f;
        for (var i = 0; i < names.Length + 2; i++)
        {
            var key = i == 0 || i == names.Length + 1;
            var t = tabTexts[i];
            t.text = key ? string.Empty : FrontRoomsSettingsMenu.TabName(names[i - 1]);
            var selected = !key && names[i - 1] == CurrentTab;
            // The open tab, word and rule, in the brand yellow (Red 2026-12-11 17:55, with a screenshot of the open tab: the
            // selected section in the brand yellow on every sheet; 交互设计 does the touch sheet's). The other tabs stay paper at
            // 60 %, Q and E keep their chips.
            t.color = selected ? Accent : new Color(Paper.r, Paper.g, Paper.b, .6f);
            var tw = key ? 24f : FrontRoomsSettingsMenu.TextWidth(t.text, 20f, false) + 2f;
            if (key)
            {
                // The desktop kit's keycap (Set·D) for Q and E, a pad's shoulder pill for LB and RB, drawn for the device in hand
                // by the prompt bar, which presses it with its button; centred on the old keycap's box (y -2 to 22).
                var chip = i == 0 ? tabPrev : tabNext;
                chip.Tick();
                tw = Mathf.Max(24f, chip.Width);
                chip.Root.anchoredPosition = new Vector2(x, chip.Root.anchoredPosition.y);
            }
            t.alignment = key ? TextAnchor.MiddleCenter : TextAnchor.UpperLeft;
            PlaceIn(t.rectTransform, x, key ? -2f : 0f, key ? tw : tw + 4f, 24f);
            var u = tabRules[i];
            PlaceIn(u.rectTransform, x, 28f, tw, 2f);
            u.color = selected ? Accent : Color.clear;
            x += tw + (key ? 24f : 40f);
        }
        // Both chips on the tab words' eye line.
        var eye = InkMiddle(tabTexts[1]);
        tabPrev.Root.anchoredPosition = new Vector2(tabPrev.Root.anchoredPosition.x, -eye);
        tabNext.Root.anchoredPosition = new Vector2(tabNext.Root.anchoredPosition.x, -eye);
    }

    // The middle of a Text's ink, y down from its rect's top: the glyph quads the text generator lays out (a word in capitals:
    // its caps; a CJK face: its own), so a chip beside the words sits on their eye line in every face (captures 2026-11-03:
    // centred on the old keycap box the Q/E chips sat 7 px above Bayon's caps, 4 px in zh-Hans).
    static float InkMiddle(Text t)
    {
        if (t == null || string.IsNullOrEmpty(t.text)) return 12f;
        var rect = t.rectTransform.rect;
        inkProbe.Populate(t.text, t.GetGenerationSettings(rect.size));
        var verts = inkProbe.verts;
        float top = float.NegativeInfinity, bottom = float.PositiveInfinity;
        for (var i = 0; i + 3 < verts.Count; i += 4)
        {
            var a = verts[i].position.y;
            var c = verts[i + 2].position.y;
            if (Mathf.Approximately(a, c)) continue;
            top = Mathf.Max(top, Mathf.Max(a, c));
            bottom = Mathf.Min(bottom, Mathf.Min(a, c));
        }
        if (top < bottom) return 12f;
        var unit = 1f / Mathf.Max(.0001f, t.pixelsPerUnit);
        return rect.yMax - (top + bottom) * .5f * unit;
    }

    void RebuildRows()
    {
        foreach (var v in views) if (v != null) Destroy(v.Rect.gameObject);
        views.Clear();
        var y = 8f;
        var w = listContent.sizeDelta.x;
        foreach (var r in rows)
        {
            var v = new RowView { Y = y };
            v.Rect = Node(listContent, "row · " + r.Label);
            v.Group = v.Rect.gameObject.AddComponent<CanvasGroup>();
            if (r.Kind == Kind.Header)
            {
                v.H = v.RestH = 32f;
                PlaceIn(v.Rect, 0f, y, w, v.H);
                v.Label = Txt(v.Rect, r.Label, mono, 13, new Color(Paper.r, Paper.g, Paper.b, .75f), TextAnchor.MiddleLeft);
                PlaceIn(v.Label.rectTransform, 24f, 8f, 400f, 20f);
                views.Add(v);
                y += v.H;
                continue;
            }
            // LANGUAGE is taller: its charms hang below the key (LANGUAGE_CHARMS.md, 80 px).
            v.H = v.RestH = r.Kind == Kind.Language ? Mathf.Max(Mx.Row, FrontRoomsLanguageStrip.Desktop.Row) : Mx.Row;
            PlaceIn(v.Rect, 0f, y, w, v.H);
            v.Opens = Opens(r);
            v.Unfolds = r.Kind == Kind.Page || r.Kind == Kind.Language;
            // An open row's paper underlay, under everything in it.
            if (v.Opens) v.Underlay = Img(v.Rect, Paper, 0f);
            v.Label = Txt(v.Rect, r.Label, bayon, 20, Paper, TextAnchor.MiddleLeft);
            PlaceIn(v.Label.rectTransform, 24f, 0f, 480f, v.H);
            v.Divider = Img(v.Rect, Paper, .08f);
            PlaceIn(v.Divider.rectTransform, 0f, v.H - 1f, w, 1f);
            v.Changed = Img(v.Rect, Paper, 0f);
            BuildControl(v, r, w);
            if (v.Opens) BuildSecondLine(v, r, w);
            if (v.Unfolds) BuildOpenLabel(v, r);
            // Its own bar, over everything in it.
            v.Bar = Img(v.Rect, Accent, 0f);
            views.Add(v);
            y += v.H;
        }
        contentH = y + 8f;
        listContent.sizeDelta = new Vector2(w, contentH);
        PlaceCost(w);
        // A rebuild (a language, a pad's words) keeps the open row open, at rest.
        openRow = -1;
        for (var i = 0; i < rows.Count && i < views.Count; i++)
        {
            var v = views[i];
            if (openKey == FrontRoomsSettingsMenu.Key.None || rows[i].Key != openKey || v == null || !v.Opens) continue;
            v.IsOpen = true;
            openRow = i;
            break;
        }
        if (openRow < 0) openKey = FrontRoomsSettingsMenu.Key.None;
        // A rebuild (a pick, a language's words) keeps LANGUAGE unfolded, at rest.
        for (var i = 0; langOpen && i < rows.Count && i < views.Count; i++)
        {
            if (views[i] == null || rows[i].Kind != Kind.Language) continue;
            views[i].IsUnfolded = true;
            views[i].UnfoldFrom = 1f;
            views[i].FoldH = LangGridH;
        }
        // A rebuild (a key changed, a pad's words) keeps the open map unfolded, at rest.
        for (var i = 0; pageOpen && i < rows.Count && i < views.Count; i++)
        {
            if (views[i] == null || !views[i].Unfolds || !IsRowOf(rows[i], page)) continue;
            views[i].IsUnfolded = true;
            views[i].UnfoldFrom = 1f;
            views[i].FoldH = Mathf.Ceil(page.Bounds.height + 2f * MapPad);
        }
    }

    // The name at the open size, 1.4x, waiting beside the resting one.
    void BuildOpenLabel(RowView v, Row r)
    {
        v.LabelOpen = Txt(v.Rect, r.Label, bayon, OpenLabelSize, Paper, TextAnchor.MiddleLeft);
        var lt = v.LabelOpen.rectTransform;
        lt.anchorMin = lt.anchorMax = new Vector2(0f, 1f);
        lt.pivot = new Vector2(0f, .5f);
        lt.anchoredPosition = new Vector2(24f, -Mx.Row * .5f);
        lt.sizeDelta = new Vector2(640f, Mx.Row);
        v.LabelOpen.enabled = false;
    }

    // An open row's second line (SETTINGS_MOTION.md, "What the second line holds"), built hidden. Left: what the row does
    // (Source Serif 18 at 88 %, two lines at most; a longer sentence makes the row taller and is never cut). Under the control:
    // what each choice means (Plex Mono 12, the current one at 95 %, the rest at 50 %, a short rule under the default's). Right:
    // the default (45 %).
    void BuildSecondLine(RowView v, Row r, float w)
    {
        BuildOpenLabel(v, r);
        // What sits right of the sentence starts at the control, or at a note or the default reaching further left.
        var left = w - FrontRoomsSettingsMenu.ControlWidth(r, Mx);
        var notes = r.Notes;
        if (notes != null && r.Kind == Kind.Switch)
        {
            // One note, the current state's (UpdateRows), at the row's right end.
            AddNote(v, -1, w - 400f, 400f, TextAnchor.MiddleRight);
            foreach (var n in notes) left = Mathf.Min(left, w - FrontRoomsSettingsMenu.TextWidth(n, NoteSize, true));
        }
        else if (notes != null && (r.Kind == Kind.Segments || r.Kind == Kind.Slider))
        {
            FrontRoomsSettingsMenu.TrackSpan(Mx, out var low, out _);
            // RENDER SCALE's one note follows the thumb (FollowStop): room for it over the low end too, and no rule (12-11).
            var follows = r.Key == FrontRoomsSettingsMenu.Key.RenderScale;
            var count = r.Kind == Kind.Slider ? (r.Stops != null ? r.Stops.Length : 0) : r.Options.Length;
            var x = w - FrontRoomsSettingsMenu.ControlWidth(r, Mx);
            for (var i = 0; i < count; i++)
            {
                // Under its segment's middle, or under its stop on the track.
                var cell = r.Kind == Kind.Segments ? FrontRoomsSettingsMenu.CellWidth(r, i, Mx) : 0f;
                var c = r.Kind == Kind.Segments ? x + cell * .5f : w - low + Mathf.Round(Mx.Track * FrontRoomsSettingsMenu.StopPosition(r, i));
                x += cell;
                if (i >= notes.Length || string.IsNullOrEmpty(notes[i])) continue;
                var nw = FrontRoomsSettingsMenu.TextWidth(notes[i], NoteSize, true);
                var note = AddNote(v, i, Mathf.Round(c) - 120f, 240f, TextAnchor.MiddleCenter);
                note.text = notes[i];
                left = Mathf.Min(left, (follows ? w - low : c) - nw * .5f);
#if UNITY_EDITOR || DEVELOPMENT_BUILD
                // A note wider than its choice goes back to the strings, never cut with "…" (SETTINGS_MOTION.md).
                if (r.Kind == Kind.Segments && nw > cell + 1f && warnedNotes.Add(notes[i]))
                    Debug.LogWarning("[settings] note wider than its choice (" + r.Label + "): " + notes[i]);
#endif
                // DISPLAY's rows have no default (DefaultIndex follows the choice), so no default's mark (12-11 review).
                if (i != r.DefaultIndex || follows || IsDisplayRow(r)) continue;
                // The default's mark spans its whole note, 1 px, 4 px under the note's baseline (RuleY; VL487 D-1).
                var rw = Mathf.Ceil(note.preferredWidth);
                v.Rule = Img(v.Rect, Paper, 0f);
                PlaceIn(v.Rule.rectTransform, Mathf.Round(c - rw * .5f), RuleY, rw, 1f);
                v.RuleSlot = v.Notes.Count - 1;
            }
        }
        else if (notes != null && r.Kind == Kind.Picker)
        {
            // One note under the value, the current choice's (UpdateRows): NATIVE, or a display's own size (12-11).
            var c = w - Mx.SegH - FrontRoomsSettingsMenu.PickerCell(r, Mx) * .5f;
            AddNote(v, -1, Mathf.Round(c) - 120f, 240f, TextAnchor.MiddleCenter);
            foreach (var n in notes) left = Mathf.Min(left, c - FrontRoomsSettingsMenu.TextWidth(n, NoteSize, true) * .5f);
        }
        else if (notes != null && r.Kind == Kind.Action)
        {
            // KEEP THIS DISPLAY?'s countdown, centred under its two answers (12-11).
            var c = w - FrontRoomsSettingsMenu.ControlWidth(r, Mx) * .5f;
            AddNote(v, -1, Mathf.Round(c) - 120f, 240f, TextAnchor.MiddleCenter);
            foreach (var n in notes) left = Mathf.Min(left, c - FrontRoomsSettingsMenu.TextWidth(n, NoteSize, true) * .5f);
        }
        // APPLY DISPLAY's sentence keeps the room KEEP THIS DISPLAY? leaves it in every phase, so it never rewraps, and the rows
        // below never jump, as the row turns into the question and back (12-11 review).
        if (r.Key == FrontRoomsSettingsMenu.Key.ApplyDisplay) left = Mathf.Min(left, w - QuestionWidth());
        var line = DefaultLineOf(r);
        if (line.Length > 0)
        {
            v.Default = Txt(v.Rect, "", mono, NoteSize, Paper, TextAnchor.MiddleRight);
            v.Default.text = line;
            v.Default.color = new Color(Paper.r, Paper.g, Paper.b, 0f);
            PlaceIn(v.Default.rectTransform, w - 600f, DefaultY - 10f, 600f, 20f);
            left = Mathf.Min(left, w - FrontRoomsSettingsMenu.TextWidth(line, NoteSize, true));
        }
        // The sentence, in the room left of all that, centred in the second line; a third line makes the row taller.
        v.Sentence = Txt(v.Rect, "", serif, SentenceSize, Paper, TextAnchor.MiddleLeft);
        v.Sentence.text = r.Explain ?? "";
        v.Sentence.horizontalOverflow = HorizontalWrapMode.Wrap;
        v.Sentence.lineSpacing = SentencePitch;
        v.Sentence.color = new Color(Paper.r, Paper.g, Paper.b, 0f);
        var width = Mathf.Max(180f, left - 28f - 24f);
        PlaceIn(v.Sentence.rectTransform, 24f, SentenceY - Mx.Row * .5f, width, Mx.Row);
        v.OpenH = 2f * Mx.Row;
        var block = v.Sentence.preferredHeight;
        if (block <= Mx.Row + .5f) return;
        v.OpenH = Mx.Row + Mathf.Ceil(block) + 14f;
        v.Sentence.alignment = TextAnchor.UpperLeft;
        PlaceIn(v.Sentence.rectTransform, 24f, Mx.Row + 4f, width, Mathf.Ceil(block) + 2f);
        if (v.Default != null) PlaceIn(v.Default.rectTransform, w - 600f, v.OpenH - 2f * Mx.Row + DefaultY - 10f, 600f, 20f);
    }

#if UNITY_EDITOR || DEVELOPMENT_BUILD
    static readonly HashSet<string> warnedNotes = new HashSet<string>();
#endif

    // A note of the second line, hidden until the row opens.
    Text AddNote(RowView v, int of, float x, float width, TextAnchor anchor)
    {
        var t = Txt(v.Rect, "", mono, NoteSize, Paper, anchor);
        t.color = new Color(Paper.r, Paper.g, Paper.b, 0f);
        PlaceIn(t.rectTransform, x, NoteY - 10f, width, 20f);
        v.Notes.Add(t);
        v.NoteOf.Add(of);
        return t;
    }

    // The second line's right end, DEFAULT  HIGH; QUALITY names this computer, as the column did. DISPLAY's rows have no
    // default to go back to (12-11).
    static string DefaultLineOf(Row r) => IsDisplayRow(r) ? string.Empty : r.Key == FrontRoomsSettingsMenu.Key.Quality && r.DefaultText.Length > 0
        ? FrontRoomsLanguage.F("DEFAULT  {0}", FrontRoomsLanguage.F("{0} ON THIS COMPUTER", r.DefaultText)) : r.DefaultLine;

    // FRAME COST as three bars of rising height in a column of the list (the mock's COST column; the right column keeps only
    // pictures), headed on the section header above the first costed row. Left out where the window is too narrow for it.
    void PlaceCost(float w)
    {
        var first = -1;
        var labelEnd = 0f;
        var controlLeft = w;
        for (var i = 0; i < rows.Count; i++)
        {
            if (rows[i].Kind == Kind.Header || rows[i].Cost <= 0) continue;
            if (first < 0) first = i;
            labelEnd = Mathf.Max(labelEnd, 24f + FrontRoomsSettingsMenu.TextWidth(rows[i].Label, Mx.Label, false) * (1f + TitleGrow));
            controlLeft = Mathf.Min(controlLeft, w - FrontRoomsSettingsMenu.ControlWidth(rows[i], Mx));
        }
        if (first < 0) return;
        var x = Mathf.Round(Mathf.Max(w - CostFromRight, labelEnd + 24f));
        // Clear of every control and of the changed dot before it.
        if (x + 13f + 12f > controlLeft - 18f) return;
        for (var i = first - 1; i >= 0; i--)
        {
            if (rows[i].Kind != Kind.Header) continue;
            var head = Txt(views[i].Rect, "FRAME COST", mono, 13, new Color(Paper.r, Paper.g, Paper.b, .75f), TextAnchor.MiddleLeft);
            PlaceIn(head.rectTransform, x - 4f, 8f, 240f, 20f);
            break;
        }
        for (var i = 0; i < rows.Count; i++)
        {
            if (rows[i].Kind == Kind.Header || rows[i].Cost <= 0) continue;
            for (var b = 0; b < 3; b++)
            {
                var tall = 3f + 2f * b;
                var bar = Img(views[i].Rect, Paper, b < rows[i].Cost ? 1f : .3f);
                PlaceIn(bar.rectTransform, x + 5f * b, Mx.Row * .5f + 4f - tall, 3f, tall);
            }
        }
    }

    void BuildControl(RowView v, Row r, float w)
    {
        var cw = FrontRoomsSettingsMenu.ControlWidth(r, Mx);
        var x0 = w - cw;
        var mid = Mx.Row * .5f;
        switch (r.Kind)
        {
            case Kind.Switch:
            {
                v.Value = Txt(v.Rect, "", bayon, 20, Paper, TextAnchor.MiddleRight);
                PlaceIn(v.Value.rectTransform, x0 - 40f, 0f, cw - Mx.SwitchW - Mx.WordGap + 40f, Mx.Row);
                Keyline(v, w - Mx.SwitchW, mid - Mx.SwitchH * .5f, Mx.SwitchW, Mx.SwitchH, .5f);
                v.Knob = Img(v.Rect, Paper, 1f);
                break;
            }
            case Kind.Segments:
            case Kind.Action:
            {
                var x = x0;
                // An action is one cell; KEEP THIS DISPLAY? is two, a segment row's (12-11).
                var single = r.Kind == Kind.Action && (r.Options == null || r.Options.Length < 2);
                var n = single ? 1 : r.Options.Length;
                for (var i = 0; i < n; i++)
                {
                    var cell = single ? cw : FrontRoomsSettingsMenu.CellWidth(r, i, Mx);
                    var fill = Img(v.Rect, Paper, 0f);
                    PlaceIn(fill.rectTransform, x, mid - Mx.SegH * .5f, cell, Mx.SegH);
                    v.Cells.Add(fill);
                    var t = Txt(v.Rect, single ? r.ValueText : r.Options[i], r.Mono ? mono : bayon, 20, Paper, TextAnchor.MiddleCenter);
                    PlaceIn(t.rectTransform, x, mid - Mx.SegH * .5f, cell, Mx.SegH);
                    v.CellTexts.Add(t);
                    if (i > 0) { var d = Img(v.Rect, Paper, .5f); PlaceIn(d.rectTransform, x, mid - Mx.SegH * .5f, 1f, Mx.SegH); v.Bits.Add(d); }
                    x += cell;
                }
                Keyline(v, x0, mid - Mx.SegH * .5f, cw, Mx.SegH, .5f);
                break;
            }
            case Kind.Slider:
            {
                FrontRoomsSettingsMenu.TrackSpan(Mx, out var low, out var high);
                var tx = w - low;
                var track = Img(v.Rect, Paper, .35f);
                PlaceIn(track.rectTransform, tx, mid, Mx.Track, 1f);
                v.Bits.Add(track);
                for (var i = 0; i < r.Stops.Length; i++)
                {
                    var tick = Img(v.Rect, Paper, .35f);
                    var tall = i == r.DefaultIndex ? 12f : 6f;
                    PlaceIn(tick.rectTransform, tx + Mathf.Round(Mx.Track * FrontRoomsSettingsMenu.StopPosition(r, i)), mid - tall * .5f, 1f, tall);
                    v.Bits.Add(tick);
                }
                v.Fill = Img(v.Rect, Paper, 1f);
                v.Thumb = Img(v.Rect, Paper, 1f);
                v.Value = Txt(v.Rect, "", mono, 20, Paper, TextAnchor.MiddleRight);
                PlaceIn(v.Value.rectTransform, w - Mx.ValueW - 8f, 0f, Mx.ValueW + 8f, Mx.Row);
                break;
            }
            case Kind.Page:
            {
                // The keys the graph shows as the kit's keycaps (Plex Mono 13 in a 1 px keyline), then ›, which turns to ⌄ as the
                // row unfolds: Enter unfolds it. CONTROLLER's are its pad buttons (2026-10-31), in FrontRoomsInput.PadBinds' order.
                var arrow = Txt(v.Rect, "›", mono, 13, new Color(Paper.r, Paper.g, Paper.b, .8f), TextAnchor.MiddleCenter);
                v.Chevron = arrow.rectTransform;
                PlaceIn(v.Chevron, w - 16f, 0f, 14f, Mx.Row);
                v.Chevron.pivot = new Vector2(.5f, .5f);
                v.Chevron.anchoredPosition = new Vector2(w - 9f, -mid);
                var caps = Node(v.Rect, "keycaps");
                PlaceIn(caps, 0f, 0f, w, Mx.Row);
                v.Caps = caps.gameObject.AddComponent<CanvasGroup>();
                var right = w - 2f - 8f - 12f;
                var tokens = r.Options[0].Split('|');
                for (var i = tokens.Length - 1; i >= 0; i--)
                {
                    var capW = FrontRoomsSettingsMenu.TextWidth(tokens[i], 13f, true) + 12f;
                    var x = right - capW;
                    var cap = Txt(caps, tokens[i], mono, 13, new Color(Paper.r, Paper.g, Paper.b, .8f), TextAnchor.MiddleCenter);
                    PlaceIn(cap.rectTransform, x, mid - 12f, capW, 24f);
                    // Interaction part 2 (Red 12-20, the new pad layout): a stick pressed in (SPRINT's LS, L3) wears the press mark the
                    // prompts and the map give it, a wedge pointing down from its cap's edge, or LS reads as the stick pushed.
                    if (r.Key == FrontRoomsSettingsMenu.Key.PadMap && i < FrontRoomsInput.PadBinds.Length
                        && FrontRoomsInput.IsStickPress(FrontRoomsInput.PathOf(FrontRoomsInput.PadBinds[i])))
                    {
                        PlaceIn(cap.rectTransform, x, mid - 11f, capW, 24f);
                        var wedge = new GameObject("press mark", typeof(RectTransform)).AddComponent<RawImage>();
                        wedge.transform.SetParent(caps, false);
                        wedge.raycastTarget = false;
                        wedge.texture = FrontRoomsKeyMapView.PressWedge;
                        wedge.color = new Color(Paper.r, Paper.g, Paper.b, .8f);
                        PlaceIn(wedge.rectTransform, Mathf.Round(x + capW * .5f - 4.5f), mid - 11f, 9f, 5f);
                    }
                    foreach (var e in new[] { new Rect(x, mid - 12f, capW, 1f), new Rect(x, mid + 11f, capW, 1f), new Rect(x, mid - 12f, 1f, 24f), new Rect(x + capW - 1f, mid - 12f, 1f, 24f) })
                        PlaceIn(Img(caps, Paper, .5f).rectTransform, e.x, e.y, e.width, e.height);
                    right = x - 6f;
                }
                // The scheme's word after the label (UpdateRows), never past the first keycap.
                v.TagLimit = right + 6f;
                v.Tag = Txt(v.Rect, "", mono, 13, Paper, TextAnchor.MiddleLeft);
                break;
            }
            case Kind.Picker:
            {
                // ‹ value › (12-11): three cells in the segments' keyline, the chevrons square, the value in Plex Mono 20 as wide as
                // the widest choice. UpdateRows writes the value and dims a chevron at the end of the list (no wrap).
                var x = x0;
                var value = FrontRoomsSettingsMenu.PickerCell(r, Mx);
                for (var i = 0; i < 3; i++)
                {
                    var cell = i == 1 ? value : Mx.SegH;
                    var t = Txt(v.Rect, i == 0 ? "‹" : i == 2 ? "›" : "", mono, 20, Paper, TextAnchor.MiddleCenter);
                    PlaceIn(t.rectTransform, x, mid - Mx.SegH * .5f, cell, Mx.SegH);
                    v.CellTexts.Add(t);
                    if (i > 0) { var d = Img(v.Rect, Paper, .5f); PlaceIn(d.rectTransform, x, mid - Mx.SegH * .5f, 1f, Mx.SegH); v.Bits.Add(d); }
                    x += cell;
                }
                Keyline(v, x0, mid - Mx.SegH * .5f, cw, Mx.SegH, .5f);
                break;
            }
            case Kind.Language:
                // The strip draws the row, its key at the head (PlaceLanguageStrip).
                break;
            case Kind.Keys:
            {
                // A key's name, read only, set like a value (IBM Plex Mono 20).
                v.Value = Txt(v.Rect, r.ValueText, mono, 20, Paper, TextAnchor.MiddleRight);
                PlaceIn(v.Value.rectTransform, w - 320f, 0f, 320f - 8f, Mx.Row);
                break;
            }
        }
    }

    void Keyline(RowView v, float x, float y, float w, float h, float alpha)
    {
        foreach (var r in new[] { new Rect(x, y, w, 1f), new Rect(x, y + h - 1f, w, 1f), new Rect(x, y, 1f, h), new Rect(x + w - 1f, y, 1f, h) })
        {
            var i = Img(v.Rect, Paper, alpha);
            PlaceIn(i.rectTransform, r.x, r.y, r.width, r.height);
        }
    }

    void UpdateRows()
    {
        for (var i = 0; i < rows.Count && i < views.Count; i++)
        {
            var r = rows[i];
            var v = views[i];
            if (r.Kind == Kind.Header) continue;
            var focus = i == Focus || i == hoverRow;
            v.Label.color = new Color(Paper.r, Paper.g, Paper.b, focus ? 1f : .9f);
            var w = listContent.sizeDelta.x;
            var cw = FrontRoomsSettingsMenu.ControlWidth(r, Mx);
            // A changed row says so by shape (a dot before its control), not by colour (R3 rule 11).
            v.Changed.color = new Color(Paper.r, Paper.g, Paper.b, r.Changed ? .8f : 0f);
            PlaceIn(v.Changed.rectTransform, w - cw - 18f, Mx.Row * .5f - 3f, 6f, 6f);
            switch (r.Kind)
            {
                case Kind.Switch:
                {
                    var on = r.Index == 1;
                    v.Value.text = FrontRoomsLanguage.T(on ? "ON" : "OFF");
                    v.Value.color = new Color(Paper.r, Paper.g, Paper.b, on ? 1f : .7f);
                    var inset = (Mx.SwitchH - Mx.Knob) * .5f;
                    PlaceIn(v.Knob.rectTransform, on ? w - Mx.Knob - inset : w - Mx.SwitchW + inset, Mx.Row * .5f - Mx.Knob * .5f, Mx.Knob, Mx.Knob);
                    v.Knob.color = new Color(Paper.r, Paper.g, Paper.b, on ? 1f : .3f);
                    // The open row's note says what the current state does.
                    if (v.Notes.Count > 0) v.Notes[0].text = r.Notes != null && r.Index >= 0 && r.Index < r.Notes.Length ? r.Notes[r.Index] : "";
                    break;
                }
                case Kind.Segments:
                    for (var c = 0; c < v.Cells.Count; c++)
                    {
                        var sel = c == r.Index;
                        v.Cells[c].color = new Color(Paper.r, Paper.g, Paper.b, sel ? 1f : 0f);
                        v.CellTexts[c].color = sel ? Ink : new Color(Paper.r, Paper.g, Paper.b, .75f);
                    }
                    RefreshNotes(v, r);
                    break;
                case Kind.Picker:
                {
                    // The draft's choice, the chevrons at 40 % where the list ends, and its one note (12-11).
                    var last = r.Options != null ? r.Options.Length - 1 : 0;
                    v.CellTexts[0].color = new Color(Paper.r, Paper.g, Paper.b, r.Index > 0 ? .75f : .4f);
                    v.CellTexts[1].text = r.ValueText;
                    v.CellTexts[2].color = new Color(Paper.r, Paper.g, Paper.b, r.Index < last ? .75f : .4f);
                    if (v.Notes.Count > 0) v.Notes[0].text = r.Notes != null && r.Index >= 0 && r.Index < r.Notes.Length ? r.Notes[r.Index] : string.Empty;
                    break;
                }
                case Kind.Action:
                    if (r.Key == FrontRoomsSettingsMenu.Key.ApplyDisplay) { PaintApply(v, r); break; }
                    v.CellTexts[0].text = r.ValueText;
                    v.Cells[0].color = FrontRoomsSettingsMenu.Armed(r) ? Accent : new Color(0f, 0f, 0f, 0f);
                    v.CellTexts[0].color = FrontRoomsSettingsMenu.Armed(r) ? Ink : Paper;
                    break;
                case Kind.Page:
                {
                    // The scheme in use says so beside its name; CONTROLLER says CONNECTED while a pad is in and idle (Red,
                    // 2026-11-01: "在一旁应该有一个indicator"), by the pad's family, or that none is in. The KEYS header's face, Plex
                    // Mono 13: ACTIVE in paper, the rest at .75. Placed with the row's motion (AnimateFold).
                    var pad = r.Key == FrontRoomsSettingsMenu.Key.PadMap;
                    var active = FrontRoomsSettingsMenu.SchemeInUse == (pad ? FrontRoomsSettingsMenu.Scheme.Pad : FrontRoomsSettingsMenu.Scheme.Keyboard);
                    var state = active ? FrontRoomsLanguage.T("ACTIVE") : pad && FrontRoomsInput.PadConnected ? FrontRoomsLanguage.T("CONNECTED") : "";
                    if (pad && FrontRoomsInput.PadConnected) state += "  ·  " + FrontRoomsInput.FamilyName(FrontRoomsInput.Family);
                    else if (pad && !active) state = FrontRoomsLanguage.T(Application.platform == RuntimePlatform.WebGLPlayer ? "PRESS A BUTTON" : "CONNECT A CONTROLLER");
                    v.Tag.text = state;
                    v.Tag.color = new Color(Paper.r, Paper.g, Paper.b, active ? 1f : .75f);
                    break;
                }
                case Kind.Slider:
                {
                    FrontRoomsSettingsMenu.TrackSpan(Mx, out var low, out _);
                    var tx = w - low;
                    var px = Mathf.Round(Mx.Track * FrontRoomsSettingsMenu.StopPosition(r, r.Index));
                    PlaceIn(v.Fill.rectTransform, tx, Mx.Row * .5f - 1f, Mathf.Max(0f, px), 3f);
                    PlaceIn(v.Thumb.rectTransform, tx + Mathf.Clamp(px - Mx.ThumbW * .5f, 0f, Mx.Track - Mx.ThumbW), Mx.Row * .5f - Mx.ThumbH * .5f, Mx.ThumbW, Mx.ThumbH);
                    v.Value.text = r.ValueText;
                    if (r.Key == FrontRoomsSettingsMenu.Key.RenderScale) FollowStop(v, r, tx);
                    break;
                }
            }
        }
        LayoutRows();
        PlaceLanguageStrip();
        PaintCorner(back, backText, corner == Corner.Resume);
        PaintCorner(restart, restartText, corner == Corner.EndRun);
        if (cornerSwapAt > -5f) SwapCorner(FrontRoomsTouchMotion.Now - cornerSwapAt);
    }

    // A corner button with the focus: an Accent fill with the word in ink, as focus is everywhere in settings; else the
    // keyline alone, its word in paper.
    static void PaintCorner(Image button, Text word, bool focused)
    {
        button.color = focused ? Accent : new Color(Paper.r, Paper.g, Paper.b, 0f);
        word.color = focused ? Ink : Paper;
    }

    // At least the English word's width, so the strip starts at one x in every language (Red, 2026-11-01).
    float LanguageLabelEnd(Row r) => 24f + FrontRoomsLanguageStrip.LabelWidth(FrontRoomsSettingsMenu.TextWidth(r.Label, Mx.Label, false), Mx.Label);

    /// <summary>The strip runs from past the row's mark to the row's right edge, where every control ends.</summary>
    void PlaceLanguageStrip()
    {
        var at = -1;
        for (var i = 0; i < rows.Count && i < views.Count; i++) if (rows[i].Kind == Kind.Language) at = i;
        // Out of ASSIST by Q / E the strip follows its old row's card out (AnimateSwitch), unless the new list has the row again.
        if (at < 0) { if (stripCard == null) languageStrip.SetActive(false); return; }
        stripCard = null;
        var left = FrontRoomsLanguageStrip.StartAfter(FrontRoomsLanguageStrip.Desktop, LanguageLabelEnd(rows[at]));
        stripLeft = left;
        languageStrip.Layout(FrontRoomsLanguageStrip.Desktop, listContent.sizeDelta.x - left);
        languageStrip.PlaceAt(left + DealX(SlotOf(at), FrontRoomsTouchMotion.Now), views[at].Y);
        // Its grid (E3): five cells across the row from where its name starts, under the row's head.
        var cells = listContent.sizeDelta.x - 24f;
        languageStrip.PlaceGrid(24f - left, views[at].RestH, cells / FrontRoomsLanguageStrip.GridColumns, LangCellH);
        languageStrip.Root.SetAsLastSibling();
        languageStrip.SetActive(true);
    }

    void DrawDetail()
    {
        // The right column keeps only pictures (SETTINGS_MOTION.md): a row says what it does in its own second line, a map row and
        // LANGUAGE unfold; LANGUAGE's grid has the game's words in the language under the pointer beside it.
        var pad = FrontRoomsInput.PadInUse;
        var language = CurrentTab == Tab.Assist && langOpen;
        languagePreview.SetActive(language);
        if (language) languagePreview.Layout(DetailW, Mathf.Max(120f, root.rect.height - ListTop - (M - 16f + 38f) - 12f));
        var graphics = CurrentTab == Tab.Graphics;
        // A phone row on COMFORT or ASSIST brings the picture in with the phone over it (IA section 8.3).
        var phone = FocusedPhonePage();
        var arrives = phone != null && phoneRowPage == null;
        phoneRowPage = phone;
        var picture = PictureShown;
        // The old hand of a group switch has the picture's parts for 0.05 s. A phone row's picture wanted meanwhile takes them
        // back at once; GRAPHICS' waits for its card to show (AnimateSwitch), so a phone row's leaving picture keeps its frames.
        if (columnLent && picture && (phone != null || ColumnDue(FrontRoomsTouchMotion.Now))) ReturnColumn();
        if (!columnLent)
        {
            preview.gameObject.SetActive(picture);
            preview2Frame.gameObject.SetActive(picture);
            previewCaption.gameObject.SetActive(picture);
            frameOsd.gameObject.SetActive(graphics);
            phoneNode.gameObject.SetActive(phone != null);
            // The picture's line names the device in use: a pad's Y opens it (2026-10-31), drawn as its chip (D); the keys keep the words.
            previewCaption.text = FrontRoomsLanguage.T("CLICK THE PICTURE OR PRESS SPACE TO SEE IT FULL SCREEN");
            previewCaption.enabled = !pad;
            if (captionBar.Root.gameObject.activeSelf != (picture && pad)) captionBar.Root.gameObject.SetActive(picture && pad);
            if (!picture) ReleasePreview();
        }
        DrawPhone();
        // The phone's picture arrives as a new column does.
        if (arrives && !FrontRoomsHandheld.ReduceMotion) detailFade.Restart(0f, 1f, .16f, FrontRoomsTouchMotion.Ease.OutCubic);
    }

    // The right column's picture: GRAPHICS', or a phone row's.
    bool PictureShown => CurrentTab == Tab.Graphics || phoneRowPage != null;

    // The phone page for the focused row, while the rows (not the corner, a map or LANGUAGE's grid) have the keys.
    FrontRoomsPhonePage? FocusedPhonePage() =>
        pageOpen || langOpen || corner != Corner.None || rows == null || Focus < 0 || Focus >= rows.Count ? null : rows[Focus].PhonePage;

    // The phone preview where it belongs now: over the whole screen while peeking at a phone row, in the column while one has
    // the focus, else gone. A call again draws the current settings at once.
    void DrawPhone()
    {
        if (open && phoneRowPage != null)
        {
            var at = Peeking ? peekPhoneNode : phoneNode;
            FrontRoomsPhoneView.Preview(at, at.rect, phoneRowPage.Value);
            phoneUp = true;
        }
        else if (phoneUp && !columnLent)
        {
            // (A group switch's old hand keeps it while it leaves: DropGhosts draws this again.)
            FrontRoomsPhoneView.Preview(null, default);
            phoneUp = false;
        }
    }

    // 游戏视觉's warm pass (技术美术's title loading, research/tech_art/40_title_loading.md §4) moves the game camera itself,
    // so while FrontRoomsWarmPass.Running reads true (its startup pass, or a re-warm under this sheet) the picture keeps its
    // last frame and an opening takes no frost (游戏视觉, 2026-12-05 00:1x; a direct read since the class reached main, 10:08).
    static bool WarmPassRunning() => FrontRoomsWarmPass.Running;

    // The other half of their contract (游戏视觉 12-05 10:1x): while this sheet covers the screen (open, not peeking) it says so
    // in FrontRoomsWarmPass.ScreenCovered, and a pipeline key changed here (a preset, ANTI-ALIASING, BLOOM, HDR RENDER) is
    // re-warmed under it a second after it settles: six views round the camera, posed only inside the game camera's own
    // screen renders, which the opaque root hides, so play after the sheet closes meets no first-use pipeline builds. A peek
    // shows the live game, so it lifts the cover and the tour stops. Written on a change only, so this sheet never clears
    // another owner's cover (the touch sheet's, 交互设计's).
    bool coverSet;

    void SetCover()
    {
        // Only once the glass is whole and at rest (ESC 2): a fading sheet shows the game camera's screen, which a re-warm poses.
        var covered = open && !Peeking && isActiveAndEnabled && !closing && glassAt < -5f && glass >= 1f;
        if (covered == coverSet) return;
        coverSet = covered;
        FrontRoomsWarmPass.ScreenCovered = covered;
    }

    void OnEnable() => SetCover();

    void OnDisable()
    {
        if (!coverSet) return;
        coverSet = false;
        FrontRoomsWarmPass.ScreenCovered = false;
    }

    void RenderPreview()
    {
        if (Peeking || !PictureShown || cam == null || !cam.isActiveAndEnabled || WarmPassRunning()) return;
        var canvas = root.GetComponentInParent<Canvas>();
        var scale = canvas != null ? canvas.scaleFactor : 1f;
        var w = Mathf.Clamp(Mathf.RoundToInt(DetailW * scale), 64, 1280);
        var h = Mathf.Clamp(Mathf.RoundToInt(w * PreviewH / DetailW), 36, 720);
        var urp = UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline as UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset;
        var msaa = urp != null ? Mathf.Max(1, urp.msaaSampleCount) : 1;
        if (previewRt == null || previewRt.width != w || previewRt.height != h || previewRt.antiAliasing != msaa)
        {
            ReleasePreview();
            previewRt = new RenderTexture(w, h, 24, RenderTextureFormat.ARGB32) { name = "Settings preview", antiAliasing = msaa };
            previewRt.Create();
            preview.texture = previewRt;
        }
        // The game camera alone (no HUD), at the current settings: render scale, MSAA, shadows, AO, bloom, HDR.
        var previous = cam.targetTexture;
        var aspect = cam.aspect;
        try
        {
            cam.targetTexture = previewRt;
            cam.aspect = w / (float)h;
            cam.Render();
            preview.color = Color.white;
            FramePicture(true);
        }
        finally
        {
            cam.targetTexture = previous;
            cam.aspect = aspect;
            cam.ResetAspect();
        }
    }

    // A live picture hides the frame's middle, so only the ring is drawn under it: no fill to show through when the column's
    // group fades in a deal. With no picture yet the frame is the 35 % paper card it stands in for. At rest it looks the same.
    void FramePicture(bool live)
    {
        if (preview2Frame == null) return;
        preview2Frame.enabled = !live;
        foreach (var edge in frameEdges) if (edge != null) edge.enabled = live;
    }

    void ReleasePreview()
    {
        if (preview != null) { preview.color = Color.clear; preview.texture = null; FramePicture(false); }
        if (previewRt == null) return;
        previewRt.Release();
        Destroy(previewRt);
        previewRt = null;
    }

    /// <summary>The paused frame, frosted like the handheld sheet's: the game camera at half size, halved to 1/16 and back
    /// up to 1/4 with bilinear steps. Once per opening.</summary>
    void CaptureFrost()
    {
        ReleaseFrost();
        if (cam == null || !cam.isActiveAndEnabled || WarmPassRunning()) { frost.enabled = false; veil.color = new Color(Ink.r, Ink.g, Ink.b, 1f); return; }
        var w = Mathf.Max(64, Screen.width / 2);
        var h = Mathf.Max(32, Screen.height / 2);
        var src = RenderTexture.GetTemporary(w, h, 24, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
        var previous = cam.targetTexture;
        try { cam.targetTexture = src; cam.Render(); }
        finally { cam.targetTexture = previous; }
        for (var i = 0; i < 5; i++)
        {
            if (i < 3) { w = Mathf.Max(1, w / 2); h = Mathf.Max(1, h / 2); }
            else { w *= 2; h *= 2; }
            var next = RenderTexture.GetTemporary(w, h, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
            next.filterMode = FilterMode.Bilinear;
            Graphics.Blit(src, next);
            RenderTexture.ReleaseTemporary(src);
            src = next;
        }
        frostRt = src;
        frost.texture = frostRt;
        frost.enabled = true;
        veil.color = new Color(Ink.r, Ink.g, Ink.b, .86f);
    }

    void ReleaseFrost()
    {
        if (frost != null) frost.texture = null;
        if (frostRt == null) return;
        RenderTexture.ReleaseTemporary(frostRt);
        frostRt = null;
    }

    void OnDestroy()
    {
        FrontRoomsInput.SuspendRestart = false;
        FrontRoomsLanguage.Changed -= OnLanguageChanged;
        if (open) FrontRoomsDisplay.SheetClosed();
        open = false;
        DrawPhone();
        ReleasePreview();
        ReleaseFrost();
        if (peekLayer != null) Destroy(peekLayer.gameObject);
    }

    // ------------------------------------------------------------- DISPLAY (display group, 12-11)

    static bool IsDisplayRow(Row r) => r.Key == FrontRoomsSettingsMenu.Key.Monitor || r.Key == FrontRoomsSettingsMenu.Key.WindowMode
        || r.Key == FrontRoomsSettingsMenu.Key.AspectRatio || r.Key == FrontRoomsSettingsMenu.Key.DisplayResolution
        || r.Key == FrontRoomsSettingsMenu.Key.ApplyDisplay;

    int DisplayRow()
    {
        if (rows != null) for (var i = 0; i < rows.Count; i++) if (rows[i].Key == FrontRoomsSettingsMenu.Key.ApplyDisplay) return i;
        return -1;
    }

    // APPLYING and KEEP THIS DISPLAY? hold GRAPHICS until the screen has landed and the question is answered.
    bool DisplayHolds => FrontRoomsDisplay.Phase != FrontRoomsDisplay.State.Idle && CurrentTab == Tab.Graphics && DisplayRow() >= 0;

    // The question keeps the focus on its row, open, and the corner out of it.
    void HoldQuestion()
    {
        if (!DisplayHolds) return;
        var at = DisplayRow();
        corner = Corner.None;
        if (Focus != at) Focus = at;
        if (openRow != at) { armed = false; SetOpenRow(at); }
    }

    // Its keys: ← → between KEEP and REVERT, Enter (A) answers with the focused one, Esc (B) goes back (ConsumeEscape). Q, E, Tab,
    // ↑ ↓, Space and the rest wait until it is answered; APPLYING waits for the screen. Enter (A) waits 0.4 s more (AnswerReady),
    // so a second press of the one that applied does not KEEP a screen not seen yet (12-11 review).
    void HandleDisplayKeys(FrontRoomsInput.PadMenu pad)
    {
        if (FrontRoomsDisplay.Phase != FrontRoomsDisplay.State.Asking) return;
        var at = DisplayRow();
        var step = Input.GetKeyDown(KeyCode.LeftArrow) || Input.GetKeyDown(KeyCode.A) ? -1 : Input.GetKeyDown(KeyCode.RightArrow) || Input.GetKeyDown(KeyCode.D) ? 1 : pad.Dir.x;
        if (step != 0) { FrontRoomsSettingsMenu.Step(rows[at], step); Refresh(); return; }
        if ((Input.GetKeyDown(KeyCode.Return) || Input.GetKeyDown(KeyCode.KeypadEnter) || pad.Confirm) && FrontRoomsDisplay.AnswerReady) { FrontRoomsSettingsMenu.Activate(rows[at]); Refresh(); }
    }

    // The two answers on the bar: the focused one on Enter (A), REVERT on Esc (B), ← → between them. APPLYING keeps the pair (12-11
    // review): KEEP dead until the question, and Esc (B) asks for the way back while it still can, else it closes the sheet.
    void DisplayPrompts()
    {
        if (FrontRoomsDisplay.Phase == FrontRoomsDisplay.State.Asking)
        {
            prompts.Add(new Prompt(PromptRole.Confirm, FrontRoomsDisplay.Answer == 1 ? "{0}  REVERT" : "{0}  KEEP", FrontRoomsDisplay.AnswerReady));
            prompts.Add(new Prompt(PromptRole.Back, "{0}  REVERT"));
            prompts.Add(new Prompt(PromptRole.Change, "{0}  CHOOSE"));
            return;
        }
        prompts.Add(new Prompt(PromptRole.Confirm, "{0}  KEEP", false));
        prompts.Add(new Prompt(PromptRole.Back, FrontRoomsDisplay.CanRevert ? "{0}  REVERT" : "{0}  RESUME"));
        prompts.Add(new Prompt(PromptRole.Text, "APPLYING"));
    }

    // A click while the question stands: on one of its cells it answers; RESUME and END RUN still close the sheet, which goes back.
    // Only the question as drawn answers, and only once it has stood 0.4 s: a click on APPLYING, or the apply's click doubled, never
    // KEEPs or REVERTs a screen not seen yet (12-11 review).
    void PointDisplay(PointerEventData e)
    {
        if (InRect(back.rectTransform, e)) { FrontRoomsDesktopSettingsHost.RequestClose?.Invoke(); return; }
        if (InRect(restart.rectTransform, e)) { FrontRoomsDesktopSettingsHost.RequestRestart?.Invoke(); return; }
        if (!FrontRoomsDisplay.AnswerReady) return;
        rows = ListRows();
        var row = RowAt(e, out var fromRight, out var down);
        if (row < 0 || row != DisplayRow() || down >= Mx.Row || row >= views.Count || views[row] == null || views[row].Cells.Count != 2
            || rows[row].Options == null || rows[row].Options.Length != 2) return;
        var answer = AnswerAt(rows[row], fromRight);
        if (answer == 0) FrontRoomsDisplay.Keep();
        else if (answer == 1) FrontRoomsDisplay.Revert();
        else return;
        Refresh();
    }

    static readonly string[] AnswerWords = { "KEEP", "REVERT" };

    // KEEP THIS DISPLAY? as BuildControl lays it, from the row's right edge: its two answers' cells (CellWidth's rule, in the
    // current language), or the countdown centred under them where that reaches further left.
    static float QuestionWidth()
    {
        var cells = 0f;
        foreach (var o in AnswerWords) cells += Mathf.Max(Mx.MinCell, Mathf.Ceil(FrontRoomsSettingsMenu.TextWidth(FrontRoomsLanguage.T(o), Mx.Label, false)) + 2f * Mx.SegPad);
        var note = FrontRoomsSettingsMenu.TextWidth(FrontRoomsLanguage.F("GOES BACK IN {0} S", "20"), NoteSize, true);
        return Mathf.Max(cells, (cells + note) * .5f);
    }

    // The answer cell under x (from the row's right edge), laid out as BuildControl lays the cells; -1 off them.
    static int AnswerAt(Row r, float fromRight)
    {
        var right = 0f;
        for (var i = r.Options.Length - 1; i >= 0; i--)
        {
            var cell = FrontRoomsSettingsMenu.CellWidth(r, i, Mx);
            if (fromRight >= right && fromRight < right + cell) return i;
            right += cell;
        }
        return -1;
    }

    // APPLY DISPLAY: lit only while the draft differs from the screen (40 % otherwise, as DEFAULTS dims); APPLYING as it runs. As
    // KEEP THIS DISPLAY? its focused answer in Accent with ink, as focus is everywhere in settings, and its countdown note.
    void PaintApply(RowView v, Row r)
    {
        var phase = FrontRoomsDisplay.Phase;
        var asking = phase == FrontRoomsDisplay.State.Asking;
        var lit = phase != FrontRoomsDisplay.State.Idle || FrontRoomsDisplay.DraftDiffers;
        for (var c = 0; c < v.Cells.Count && c < v.CellTexts.Count; c++)
        {
            var focused = asking && c == r.Index;
            v.Cells[c].color = focused ? Accent : new Color(0f, 0f, 0f, 0f);
            if (r.Options != null && c < r.Options.Length) v.CellTexts[c].text = r.Options[c];
            v.CellTexts[c].color = focused ? Ink : new Color(Paper.r, Paper.g, Paper.b, lit ? 1f : .4f);
        }
        if (v.Notes.Count > 0)
        {
            var note = r.Notes != null && r.Notes.Length > 0 ? r.Notes[0] : string.Empty;
            // The countdown's figure space (U+2007) where the face has one, else a plain space (12-11).
            if (note.IndexOf('\u2007') >= 0 && v.Notes[0].font != null && !v.Notes[0].font.HasCharacter('\u2007')) note = note.Replace('\u2007', ' ');
            v.Notes[0].text = note;
        }
    }

    // A segment row's notes as the row has them now: RENDER RESOLUTION's drawn pixels follow the window and RENDER SCALE, ASPECT
    // RATIO's AUTO the monitor, and the line was built once. The default's rule keeps to its note's width.
    void RefreshNotes(RowView v, Row r)
    {
        if (r.Notes == null) return;
        for (var n = 0; n < v.Notes.Count; n++)
        {
            var of = v.NoteOf[n];
            if (of < 0 || of >= r.Notes.Length || v.Notes[n].text == r.Notes[of]) continue;
            v.Notes[n].text = r.Notes[of];
            if (v.Rule == null || n != v.RuleSlot) continue;
            var rw = Mathf.Ceil(v.Notes[n].preferredWidth);
            var c = v.Notes[n].rectTransform.anchoredPosition.x + 120f;
            PlaceIn(v.Rule.rectTransform, Mathf.Round(c - rw * .5f), RuleY, rw, 1f);
        }
    }

    // RENDER SCALE's one note, the pixels drawn at the current stop, follows the thumb (the line was built at the stop it had then).
    void FollowStop(RowView v, Row r, float trackX)
    {
        if (v.Notes.Count == 0 || r.Notes == null || r.Index < 0 || r.Index >= r.Notes.Length) return;
        var c = trackX + Mathf.Round(Mx.Track * FrontRoomsSettingsMenu.StopPosition(r, r.Index));
        v.Notes[0].text = r.Notes[r.Index];
        // Centred under the thumb, but never past the track's ends at the first and last stops (平面视觉 12-11).
        var half = Mathf.Ceil(v.Notes[0].preferredWidth) * .5f;
        if (half * 2f < Mx.Track) c = Mathf.Clamp(c, trackX + half, trackX + Mx.Track - half);
        PlaceIn(v.Notes[0].rectTransform, Mathf.Round(c) - 120f, NoteY - 10f, 240f, 20f);
        v.NoteOf[0] = r.Index;
    }

    // ------------------------------------------------------------- pointer

    Vector2 Local(PointerEventData e)
    {
        RectTransformUtility.ScreenPointToLocalPointInRectangle(root, e.position, e.pressEventCamera, out var p);
        // Top-left origin, y down, in canvas units.
        return new Vector2(p.x - root.rect.xMin, root.rect.yMax - p.y);
    }

    bool InRect(RectTransform rt, PointerEventData e)
    {
        return rt != null && rt.gameObject.activeInHierarchy && RectTransformUtility.RectangleContainsScreenPoint(rt, e.position, e.pressEventCamera);
    }

    int RowAt(PointerEventData e, out float fromRight, out float down)
    {
        fromRight = 0f;
        down = 0f;
        if (!InRect(listMask, e)) return -1;
        RectTransformUtility.ScreenPointToLocalPointInRectangle(listContent, e.position, e.pressEventCamera, out var p);
        // listContent's pivot is its top-left: x from the left, y down from the top.
        var x = p.x + listContent.pivot.x * listContent.rect.width;
        var y = -(p.y - (1f - listContent.pivot.y) * listContent.rect.height);
        for (var i = 0; i < views.Count; i++)
        {
            var v = views[i];
            if (y < v.Y || y >= v.Y + v.H) continue;
            fromRight = listContent.sizeDelta.x - x;
            down = y - v.Y;
            // Past the rows' right end, only an unfolded graph is under the pointer.
            if (fromRight < -4f && !(v.Unfolds && down >= v.RestH)) return -1;
            return Selectable(rows[i]) ? i : -1;
        }
        return -1;
    }

    /// <summary>A pointer along the LANGUAGE strip, from <see cref="RowAt"/>'s distance to the row's right edge.</summary>
    float StripPoint(float fromRight) => languageStrip.Root.sizeDelta.x - fromRight;

    /// <summary>A pointer on the map, in its own units (top-left origin, y down).</summary>
    Vector2 MapPoint(PointerEventData e)
    {
        RectTransformUtility.ScreenPointToLocalPointInRectangle(page.Root, e.position, e.pressEventCamera, out var p);
        return new Vector2(p.x, -p.y) / page.Scale;
    }

    public void OnPointerMove(PointerEventData e)
    {
        if (!open || Peeking || dragRow >= 0) return;
        if (pageOpen && page.FocusAt(MapPoint(e))) DrawPageDetail();
        var i = RowAt(e, out var fromRight, out var down);
        // Hover never opens a row and never moves a bar (a list must not move under a pointer, SETTINGS_MOTION.md): the row under
        // the pointer only reads brighter.
        if (i != hoverRow) { hoverRow = i; Refresh(); }
        if (i >= 0 && rows[i].Kind == Kind.Language && langOpen)
        {
            if (down >= views[i].RestH) languageStrip.HoverCell(new Vector2(StripPoint(fromRight), down));
            else languageStrip.Reset();
        }
        else if (i >= 0 && rows[i].Kind == Kind.Language) languageStrip.Hover(StripPoint(fromRight));
        else languageStrip.Reset();
    }

    public void OnPointerDown(PointerEventData e)
    {
        if (!open) return;
        if (Peeking) { SetPeek(false); return; }
        // DISPLAY's question takes only its answers and the corner until it is answered (12-11).
        if (DisplayHolds) { PointDisplay(e); return; }
        if (pageOpen && page.Capturing) return;
        if (pageOpen && InRect(pageBack.rectTransform, e)) { ClosePage(); return; }
        if (pageOpen && InRect(pageDefaults.rectTransform, e)) { PressDefaults(); return; }
        if (InRect(back.rectTransform, e)) { FrontRoomsDesktopSettingsHost.RequestClose?.Invoke(); return; }
        if (InRect(restart.rectTransform, e)) { FrontRoomsDesktopSettingsHost.RequestRestart?.Invoke(); return; }
        if (PictureShown && InRect(preview.rectTransform, e)) { SetPeek(true); return; }
        for (var i = 0; i < FrontRoomsSettingsMenu.Tabs.Length; i++)
            if (InRect(tabTexts[i + 1].rectTransform, e) || InRect(tabRules[i + 1].rectTransform, e)) { SetTab(i, i < (int)CurrentTab ? -1 : 1); return; }
        if (InRect(tabTexts[0].rectTransform, e)) { SetTab((int)CurrentTab - 1, -1); return; }
        if (InRect(tabTexts[tabTexts.Count - 1].rectTransform, e)) { SetTab((int)CurrentTab + 1, 1); return; }
        if (pageOpen)
        {
            var at = page.ActionAt(MapPoint(e));
            if (at >= 0)
            {
                if (at == page.Focus) page.BeginCapture();
                else page.FocusAt(MapPoint(e));
                DrawPageDetail();
                return;
            }
            // Its row's name folds it and the graph's blanks do nothing; another row folds it and takes the click below.
            var under = RowAt(e, out _, out var below);
            if (under == Focus) { if (below < Mx.Row) ClosePage(); return; }
            if (under < 0) return;
            ClosePage();
        }
        var row = RowAt(e, out var fromRight, out var down);
        if (row < 0) return;
        corner = Corner.None;
        armed = false;
        var r = rows[row];
        // A click opens its row (hover never does) and works the control under it: on the row's first line, or under a choice on
        // its second. A click on the open row's name closes it (SETTINGS_MOTION.md).
        var wasOpen = openRow == row;
        Focus = row;
        var used = false;
        switch (r.Kind)
        {
            case Kind.Page: SetOpenRow(-1); OpenPage(); return;
            case Kind.Language:
            {
                // Unfolded: a cell picks and the row's head folds it. Folded: a charm on the rail picks; the key, the name or the
                // rest of the row unfolds it.
                SetOpenRow(-1);
                if (langOpen)
                {
                    if (down >= views[row].RestH) languageStrip.Pick(languageStrip.AtCell(new Vector2(StripPoint(fromRight), down)));
                    else CloseLanguage();
                }
                else
                {
                    var at = languageStrip.At(StripPoint(fromRight));
                    if (at >= 0 && FrontRoomsLanguage.ListedLanguages[at] != FrontRoomsLanguage.Current) languageStrip.Pick(at);
                    else OpenLanguage();
                }
                Refresh();
                return;
            }
            case Kind.Switch:
            case Kind.Action:
                used = down < Mx.Row && fromRight <= FrontRoomsSettingsMenu.ControlWidth(r, Mx) + 4f;
                if (used) FrontRoomsSettingsMenu.Activate(r);
                break;
            case Kind.Segments:
            {
                var seg = FrontRoomsSettingsMenu.SegmentAt(r, fromRight, Mx);
                used = seg >= 0;
                if (used && seg != r.Index) FrontRoomsSettingsMenu.Set(r, seg);
                break;
            }
            case Kind.Slider:
            {
                var stop = FrontRoomsSettingsMenu.StopAt(r, fromRight, Mx, 12f);
                used = stop >= 0;
                if (used) { dragRow = row; if (stop != r.Index) FrontRoomsSettingsMenu.Set(r, stop); }
                break;
            }
            case Kind.Picker:
            {
                // ‹ steps down, › and the value step up, without wrapping (12-11).
                var step = down < Mx.Row ? FrontRoomsSettingsMenu.PickerAt(r, fromRight, Mx) : 0;
                used = step != 0;
                if (used) FrontRoomsSettingsMenu.Step(r, step);
                break;
            }
        }
        if (!wasOpen) SetOpenRow(row);
        else if (!used && down < Mx.Row) SetOpenRow(-1);
        Refresh();
    }

    public void OnDrag(PointerEventData e)
    {
        if (dragRow < 0 || rows == null || dragRow >= rows.Count) return;
        RectTransformUtility.ScreenPointToLocalPointInRectangle(listContent, e.position, e.pressEventCamera, out var p);
        var x = p.x + listContent.pivot.x * listContent.rect.width;
        var r = rows[dragRow];
        var stop = FrontRoomsSettingsMenu.StopAt(r, listContent.sizeDelta.x - x, Mx, 10000f);
        if (stop >= 0 && stop != r.Index) { FrontRoomsSettingsMenu.Set(r, stop); Refresh(); }
    }

    public void OnPointerUp(PointerEventData e) => dragRow = -1;

    public void OnScroll(PointerEventData e)
    {
        // DISPLAY's question keeps its row in view until it is answered (12-11 review).
        if (!open || Peeking || DisplayHolds) return;
        scroll = Mathf.Clamp(scroll - e.scrollDelta.y * 48f, 0f, Mathf.Max(0f, contentH - listMask.rect.height));
        scrollFrom = scrollTo = scroll;
        scrollAt = -100f;
        listContent.anchoredPosition = new Vector2(0f, scroll);
    }

    // ------------------------------------------------------------- helpers

    static RectTransform Node(Transform parent, string name)
    {
        var rt = new GameObject(name, typeof(RectTransform)).GetComponent<RectTransform>();
        rt.SetParent(parent, false);
        return rt;
    }

    static void Stretch(RectTransform rt)
    {
        rt.anchorMin = Vector2.zero; rt.anchorMax = Vector2.one;
        rt.offsetMin = rt.offsetMax = Vector2.zero;
    }

    // The phone preview's parent (its own materials draw in it); it takes no clicks, so the sheet under it still does.
    static RectTransform PhoneNode(Transform parent, string name)
    {
        var rt = Node(parent, name);
        var group = rt.gameObject.AddComponent<CanvasGroup>();
        group.blocksRaycasts = false;
        group.interactable = false;
        return rt;
    }

    static void Place(RectTransform rt, float x, float y, float w, float h)
    {
        rt.anchorMin = rt.anchorMax = new Vector2(0f, 1f);
        rt.pivot = new Vector2(0f, 1f);
        rt.anchoredPosition = new Vector2(x, -y);
        rt.sizeDelta = new Vector2(w, h);
    }

    static void PlaceIn(RectTransform rt, float x, float y, float w, float h) => Place(rt, x, y, w, h);

    // The HUD's keyline (FrontRoomsHudStyle), for words and marks drawn over the live picture.
    static void Keyline(Graphic graphic)
    {
        var outline = graphic.gameObject.AddComponent<Outline>();
        var k = FrontRoomsHudStyle.KeylineColor;
        outline.effectColor = new Color(k.r, k.g, k.b, FrontRoomsHudStyle.OutlineTapAlpha);
        outline.effectDistance = new Vector2(FrontRoomsHudStyle.KeylineDistance, -FrontRoomsHudStyle.KeylineDistance);
    }

    Image Img(Transform parent, Color c, float alpha)
    {
        var i = new GameObject("img", typeof(RectTransform)).AddComponent<Image>();
        i.transform.SetParent(parent, false);
        i.color = new Color(c.r, c.g, c.b, alpha);
        i.raycastTarget = false;
        return i;
    }

    Text Txt(Transform parent, string value, Font font, int size, Color color, TextAnchor anchor)
    {
        var t = new GameObject("text", typeof(RectTransform)).AddComponent<Text>();
        t.transform.SetParent(parent, false);
        t.font = font; t.fontSize = size; t.color = color; t.alignment = anchor; t.text = FrontRoomsLanguage.T(value);
        FrontRoomsLanguage.Style(t, value);
        t.horizontalOverflow = HorizontalWrapMode.Overflow; t.verticalOverflow = VerticalWrapMode.Overflow;
        t.raycastTarget = false; t.supportRichText = false;
        return t;
    }
}

/// <summary>What the desktop sheet asks of the game (closing goes through the game's own pause logic).</summary>
public static class FrontRoomsDesktopSettingsHost
{
    /// <summary>RESUME or Esc: the game resumes the run (the desktop pause is this page).</summary>
    public static System.Action RequestClose;
    /// <summary>END RUN (or R): the game ends the run and goes straight to the title (Red, 2026-10-30: no question).</summary>
    public static System.Action RequestRestart;
    /// <summary>The old restart question's state. The sheet no longer reads it (END RUN asks nothing); kept so the game's
    /// hook still compiles.</summary>
    public static System.Func<bool> RestartAsking;
}
