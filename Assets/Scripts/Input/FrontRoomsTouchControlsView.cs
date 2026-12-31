using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;
using Ease = FrontRoomsTouchMotion.Ease;
using MotionValue = FrontRoomsTouchMotion.Value;

/// <summary>
/// The touch layer's picture and motion (Documentation/TOUCH_CONTROLS.md §5, §10;
/// Figma TK touch kit masters 2528:5495 and TS screen masters 2530:5061).
///
/// Drawn from the desktop HUD kit's parts: the stick and USE's hold ring are the
/// hold ring (paper 30 % track, 3.5 pt yellow arc), USE and pause are the keycap
/// (2 pt paper outline), a press turns yellow like the key chip, and the menus
/// are the desktop's pause wash, dark settings card and yellow chips.
///
/// The canvas is point-true: one unit is one point (iOS) or dp (Android) on
/// every device, so a control keeps its physical size on a phone or a tablet.
/// Positions come from <see cref="FrontRoomsTouchLayout"/>, the same layout the
/// state machine hit-tests, and every change of state is a timed transition on
/// unscaled time (menus keep moving while the game is paused). With Reduce
/// Motion (iOS / Android, or CAMERA MOTION off) transitions are short fades.
/// </summary>
[DefaultExecutionOrder(-450)]
[RequireComponent(typeof(FrontRoomsTouchControls))]
public sealed class FrontRoomsTouchControlsView : MonoBehaviour
{
    // The desktop HUD palette (UI_SYSTEM.md, Figma HUD kit).
    static readonly Color Paper = Hex(0xF4F1E8);
    static readonly Color Muted = Hex(0xBDBAB0);
    static readonly Color Accent = Hex(0xF4DF3B);
    static readonly Color Ink = Hex(0x0A0A0A);
    static readonly Color Media = Hex(0x141414);
    static readonly Color CardColor = Hex(0x0E0E0D);
    static readonly Color WashColor = new Color(.93f, .92f, .88f, 1f);
    /// <summary>Settings is one black frosted sheet (Red, 2026-10-24): the veil turns black at this alpha, so the frozen
    /// room shows through faintly while paper text keeps ≥ 4.5 : 1 even over a blurred ceiling light (linear blend).</summary>
    const float SettingsVeil = .86f;
    readonly MotionValue settingsDark = new MotionValue();
    Image settingsCardImage;
    FrontRoomsLanguageStrip languageStrip;
    // A tablet's picture column with LANGUAGE's grid out: the game's words in the language under the finger (设置菜单's).
    FrontRoomsLanguagePreview languagePreview;
    // The list's mask in frame points (TickSettings), where LANGUAGE's strip lives.
    Rect listMaskRect;
    // CONTROLLER's map on touch (E4c): made once its row is listed, still folded, under its own clip in the list's mask; its words
    // at the touch sheet's sizes (Bayon 17, Plex 11 for the desktop's 22, 13); 8 pt over and under the drawing, as the desktop's
    // MapPad.
    RectTransform padClip;
    FrontRoomsKeyMapView padMap;
    // Where the map's drawing stands across the list, and whether its row was open in the last frame.
    readonly MotionValue padMapX = new MotionValue();
    bool padMapSettled;
    bool padMapShown;
    // The list's width, height and bottom inset the map was last fitted to; on an unfold its scale is checked again.
    Vector3 padMapFitRoom;
    bool padMapRecheck;
    // The map's scale on touch: at most 1.45x (the desktop's 58 px pitch), at least .3x.
    const float PadMapMaxScale = 1.45f, PadMapMinScale = .3f;
    // The phone's map shows its callouts' action words alone; the chosen one's note is this line under the drawing (VL498).
    Text padCaption;
    const float PadCaptionGap = 6f, PadCaptionH = 14f;
    object padMapFitLang;
    const float PadMapTextScale = 17f / 22f, PadMapPad = 8f;
    readonly Dictionary<FrontRoomsTouchControls.Button, float> chipWords = new Dictionary<FrontRoomsTouchControls.Button, float>();


    FrontRoomsTouchControls controls;
    Canvas canvas;
    CanvasScaler scaler;
    RectTransform root;
    CanvasGroup controlsGroup;
    RectTransform controlsRoot;
    // A89 (Red 2026-12-06 13:16:07 / 13:20:45, 系统设计): the pad's switch keeps today's rule (hide on the pad's first use, back on a
    // touch) and moves as the every-screen rule says (esc/design/DESIGN.md section 11): the layer leaves right as one card, comes
    // back dealt from the right; Reduce Motion fades only. The live stick is counter-shifted so it stays under the finger.
    bool controlsShownWas;
    float controlsSwitchAt = -1f, controlsA0, controlsX0, controlsX;
    RectTransform menuLayer;
    Font bayon, plex, serif;
    // The prompt bar (D3, research/interaction/device_prompts/10_research.md §3; Red 2026-11-01 18:5x: the iconography follows the
    // pad or the keyboard in hand, a press presses its icon, select and back stay one constant pair): with a pad or a keyboard
    // in use the sheet's foot shows its glyph chips, confirm and back first, read as NavigateSheet reads them; touch alone has
    // none. The full-screen preview shows its way back the same way. Plex 11 pt, the sheet's captions.
    FrontRoomsPromptBar promptBar, peekBar, retryBar;
    readonly FrontRoomsPromptBar.Prompt[] retryPrompt = new FrontRoomsPromptBar.Prompt[1];
    readonly List<FrontRoomsPromptBar.Prompt> barPrompts = new List<FrontRoomsPromptBar.Prompt>();
    const float BarScale = 11f / 13f;

    float builtDensity = -1f;
    float builtScale = -1f;

    // ------------------------------------------------------------ the stick
    sealed class StickView
    {
        public RectTransform Root, Thumb, RunLine, Label;
        public Image BaseDisc, BaseRing, SlowRingDashed, SlowRingLit, RunLineDashed, RunLineLit, ThumbDisc;
        public Text LabelText;
        public Outline LabelKeyline;
        public CanvasGroup Group;
    }

    StickView ghost, live;
    readonly MotionValue ghostAlpha = new MotionValue(1f);
    readonly MotionValue liveAlpha = new MotionValue();
    readonly MotionValue liveScale = new MotionValue(1f);
    readonly MotionValue thumbReturn = new MotionValue(1f);
    readonly MotionValue runPop = new MotionValue();
    readonly MotionValue runTint = new MotionValue();
    readonly MotionValue slowTint = new MotionValue();
    readonly MotionValue labelAlpha = new MotionValue();
    readonly MotionValue windTint = new MotionValue();
    bool wasTouched, wasRunning, wasWinded;
    Vector2 releasedThumb, lastOrigin;

    // The stick's slot words (X2 spec v3.3 §3.3–§3.4): one Text, one fade. The enum order is the priority.
    enum SlotWord { None, Slow, Preview, Run, Winded }
    enum SlotPlace { Hidden, Above, Below }
    readonly SlotPlace[] slotPlaces = new SlotPlace[5];
    readonly List<Rect> slotKeepOut = new List<Rect>();
    SlotWord slotShown;
    bool slotLeaving;
    Vector2 slotFrozen;
    // Whether this touch may teach a word: decided at touch-down, so a word that retires leaves from the next touch.
    bool slotTeachSlow, slotTeachRun, slotSlowDwelled;
    float slotSlowFor, slotSlowOutFor, slotCreepFor;
    const float SlotIn = .14f, SlotOut = .10f;

    // ------------------------------------------------------------------ USE
    RectTransform useRoot, useLabelA, useLabelB;
    CanvasGroup useGroup;
    Image useDisc, useRing, usePressed, holdTrack, holdArc;
    Text useTextA, useTextB;
    readonly MotionValue useAlpha = new MotionValue();
    readonly MotionValue useScale = new MotionValue(1f);
    readonly MotionValue usePress = new MotionValue();
    readonly MotionValue holdTrackAlpha = new MotionValue();
    readonly MotionValue labelSwap = new MotionValue(1f);
    readonly MotionValue lockedShake = new MotionValue(1f);
    readonly MotionValue brokenSwing = new MotionValue(1f);
    float brokenSwingSeen = float.NegativeInfinity;
    readonly MotionValue useTakeover = new MotionValue();
    string useLabelShown = string.Empty;
    bool useLabelOnA = true;
    bool wasUseHeld;
    float holdShown;
    // Localization's ask 4 (12-11): a verb wider than the disc shrinks until its ink clears the disc's ring (FitUseVerb). The
    // floor follows Bayon 11's caps in each face (平面视觉 VL581: Oswald Bold 9's caps are 7.3 pt, Bayon 11's 7.65, iOS's 11 pt
    // minimum's 7.75); the CJK gothic keeps 12.
    const float UseRingWidth = 2f, UseVerbClear = 2f;
    const int UseVerbFloorBayon = 11, UseVerbFloorOswald = 9, UseVerbFloorCjk = 12;
    sealed class VerbFit
    {
        public string Word;
        public float Radius = -1f;
        public FrontRoomsLanguage.Language Language;
        public int Base;
    }
    readonly VerbFit useFitA = new VerbFit(), useFitB = new VerbFit();
    readonly TextGenerator useFitGenerator = new TextGenerator();

    // ---------------------------------------------------- pause, sprint toggle
    RectTransform pauseRoot, sprintToggleRoot;
    // In a close-up only USE (as BACK) stays: the stick, pause and RUN button ease out (EXAMINE, contract T1).
    CanvasGroup pauseGroup, sprintToggleGroup;
    readonly MotionValue outsideInspect = new MotionValue();
    Image pauseKeycapFill, pauseKeycapLine, sprintToggleDisc, sprintToggleRing;
    Text sprintToggleText;
    readonly MotionValue pausePress = new MotionValue();
    // Pause shown (1) or hidden under the phone (0, FrontRoomsTouchControls.PauseHidden; 2026-12-11), eased.
    readonly MotionValue pauseShown = new MotionValue(1f);
    // How far each control has given way to a camera or a rounded corner, eased (GiveWay).
    readonly MotionValue pauseGiveX = new MotionValue(), pauseGiveY = new MotionValue();
    readonly MotionValue useGiveX = new MotionValue(), useGiveY = new MotionValue();
    readonly MotionValue sprintGiveX = new MotionValue(), sprintGiveY = new MotionValue();
    readonly MotionValue restGiveX = new MotionValue(), restGiveY = new MotionValue();
    readonly MotionValue textChipGiveX = new MotionValue(), textChipGiveY = new MotionValue();
    readonly MotionValue headingGive = new MotionValue();
    readonly MotionValue toggleOn = new MotionValue();
    readonly MotionValue controlsAlpha = new MotionValue();

    // ------------------------------------------------------ A78's first-time cues (交互设计, GESTURE_SPEC section 16)
    // No PHONE button any more (Red, 2026-12-04 20:39): the phone is pushed aside from its own body and brought back from the right
    // edge. Two marks teach the two strokes until learned (Red's question 2, option 3, 2026-12-05 00:39 "全部按推荐"): words on the
    // control, no disc, no fill, no card (VISUAL_STANDARD 1.2), in the stick's ghost vocabulary (ApplyStickStyle).
    // L2, the edge mark while the phone is down: a groove 5 x 44 pt (MEDIA .30) round a paper core 2 x 36 pt (.55), both x CONTROLS
    //   OPACITY, 6.5 pt in from the view's right edge; an inward chevron 10 pt tall, 15.5 pt in; PHONE right-aligned 23.5 pt in (X2's
    //   slot word: Bayon 17 with the HUD keyline), 4 s at its first coming and after each set-aside, 2 s after a tap on the mark. Born
    //   at each set-aside as an ACCENT line the glass's height where the phone left, shrinking into the groove over 0.4 s. A finger in
    //   the band lights the core (.95, 56 pt); a bring-back fades it out (0.10 s). With PHONE BY TAP on the groove stays (question 3).
    // L3, PUT AWAY with three chevrons beside the raised phone, 0.3 s after it stands up, until the first set-aside by touch or 60 s
    //   shown; it fades out as a push starts. Since 2026-12-11 on L2's row (the first-take guide's place, 游戏视觉's design 17.5 and
    //   17.12): the word right-aligned 8 pt left of the shell, the trio at 1.25 x on the left plastic from 4 pt inside the shell.
    // The first-take guide (FrontRoomsPhoneGuide; Red 12-11 17:50:29 "为什么不直接引用PHONE字样位置的箭头去做现在做的motion
    //   transition而是新添加一个下方的箭头组合呢？"): dealt by the take, beat A runs L3's trio under the lit panel and out past the
    //   screen's edge, beat B runs a trail of three out of L2's chevron along L2's row; both draw nothing of their own.
    RectTransform markRoot, markGroove, markChevronNode, cueRoot, cueClipLeft, cueClipRight;
    CanvasGroup markGroup, cueGroup;
    Image markSlot, markCore, markFlash;
    readonly Image[] markChevron = new Image[2];
    // Beat B's trail (three left chevrons at 1.25 x, keylined) and L3's trio, each chevron drawn in the left and the right plastic's
    // clips (arms: chevron i's two in 2i, 2i + 1; the right clip's from 6).
    readonly RectTransform[] markTrail = new RectTransform[3];
    readonly Image[] markTrailArms = new Image[6];
    readonly Outline[] markTrailLines = new Outline[6];
    readonly RectTransform[] cueTrioLeft = new RectTransform[3], cueTrioRight = new RectTransform[3];
    readonly Image[] cueArms = new Image[12];
    readonly FrontRoomsPhoneGuide.Mark[] guideTrio = new FrontRoomsPhoneGuide.Mark[3], guideTrail = new FrontRoomsPhoneGuide.Mark[3];
    /// <summary>游戏视觉's second film (design 17.12, ACROSS): beat A's trio runs across the glass on L3's row instead of under it.
    /// Off in the game; the film harness turns it on.</summary>
    public static bool GuideAcross;
    Text markWord, cueWord;
    readonly MotionValue markShown = new MotionValue();
    readonly MotionValue markLit = new MotionValue();
    readonly MotionValue markWordAlpha = new MotionValue();
    readonly MotionValue markNudge = new MotionValue(1f);
    readonly MotionValue markComing = new MotionValue(1f);
    readonly MotionValue cueAlpha = new MotionValue();
    // The mark has come this run (the first stored plan or the first raise); PHONE shows until; the last set-aside bore it, with the
    // glass (points) where the phone left; the last tap on the mark seen; when the phone last stood up (L3 waits 0.3 s).
    bool markCame;
    float markWordUntil = -1f, markBornAt = -10f, markTapSeen = float.NegativeInfinity, cueUpSince = -1f;
    Rect markBornGlass;
    const float MarkGrooveIn = 6.5f, MarkChevronIn = 15.5f, MarkWordIn = 23.5f, MarkBirthSeconds = .4f, MarkReducedIn = .15f,
        MarkWordSeconds = 4f, MarkTapWordSeconds = 2f, MarkNudgeSeconds = .3f, MarkNudgePoints = 4f, CueWait = .3f, CueRetireSeconds = 60f;
    // A chevron 10 pt tall with a 2 pt stroke: its arms 4.2 pt across and 5 pt up or down, so 6.53 pt long at 50 degrees (the mocks'
    // chevron, runs/a78/design/guided/mocks_guided.py). L3's clips are 24 pt tall round L2's row (the 1.25 x chevron's 15 pt and its
    // keyline); its rect for a push after a rest runs from the shell's edge to the screen's, the row +- 21 (design 17.5; review C5).
    const float ChevronArm = 6.53f, ChevronTurn = 50f, CueClipHeight = 24f, CueRectHalf = 21f;

    // ------------------------------------------------------ EXAMINE text (T6, T7)
    RectTransform textChipRoot, panelRoot, panelViewport, panelContent;
    Image textChipFill, panelSurface, panelFadeTop, panelFadeBottom;
    Text textChipLabel;
    Outline textChipKeyline;
    CanvasGroup textChipGroup, panelGroup;
    readonly MotionValue textChipAlpha = new MotionValue();
    readonly MotionValue panelAlpha = new MotionValue();
    // The TEXT chip's button, left of its word while a pad or a keyboard is in hand (part 2, Red 12-20): one glyph of the HUD's
    // solid chip, T on the keys (FrontRoomsInput binds it and no page moves it), on a pad the button SLOW is bound to, which TEXT
    // rides on. The bar compares the paths' arrays by reference, so the pad's is made again only when SLOW moves: a steady frame
    // makes nothing, a rebind redraws.
    FrontRoomsPromptBar textKeyBar;
    readonly FrontRoomsPromptBar.Prompt[] textKeyPrompt = new FrontRoomsPromptBar.Prompt[1];
    static readonly string[] TextKeys = { "<Keyboard>/t" };
    string textPadPath;
    // SLOW's button is one a terminal reads itself, so in a terminal it does not turn the words (FrontRoomsTouchControls).
    bool textPadTaken;
    readonly MotionValue textKeyAlpha = new MotionValue();
    // The chip's paper: past the word's caps on each side and over and under them (G10); past the button on its left.
    const float TextChipPadX = 10f, TextChipPadY = 7f, TextKeyPad = 7f;
    // The word's caps and what they were read for: Caps makes a string for its cache's key on every call, and the chip is placed
    // every frame of a close-up.
    Vector4 textChipCaps;
    string textChipCapsWord;
    Font textChipCapsFace;
    float textChipCapsPpu;

    // ------------------------------------------------------ PH3's PHONE chip (教程设计 40 beat 1.1; 关卡设计's PhoneChipOffered)
    RectTransform phoneChipRoot;
    CanvasGroup phoneChipGroup;
    Image phoneChipFill, phoneChipRing;
    Text phoneChipLabel;
    readonly MotionValue phoneChipAlpha = new MotionValue();
    readonly MotionValue phoneChipLit = new MotionValue();
    readonly MotionValue phoneChipX = new MotionValue();
    float phoneChipSince = -1f, phoneChipQuietSince = -1f;
    // The chip: its height; how long after it shows it takes taps; how long the hint row stays quiet before it shows; its
    // glide when TEXT reframes (the reframe's 0.40 to 0.55 s, met in the middle); the band past its sides that is its own.
    const float PhoneChipHeight = 30f, PhoneChipArm = .25f, PhoneChipQuiet = .3f, PhoneChipTravel = .475f, PhoneChipBand = 12f;
    // What the panel's words were laid out for.
    string[] panelLines;
    bool panelGlow;
    int panelWide;
    float panelContentHeight;
    /// <summary>The placard's phosphor ink (平面视觉 G9): a glow line's colour and its 2 pt rule.</summary>
    static readonly Color Phosphor = Hex(0xD6DEBD);
    /// <summary>Glow lines show only below the ink gate, as FrontRoomsInspect.TranscriptText shows them.</summary>
    const float GlowGate = .15f;
    /// <summary>The panel's type: G9 on the phone (heads Plex Mono 11/14, lines Source Serif 4 17/20); on the iPad the touch ramp's
    /// iPad row for the same roles (meta 12/15, caption 19/22; TOUCH_CONTROLS §4).</summary>
    static int HeadSize => FrontRoomsHandheld.IsTablet ? 12 : 11;
    static float HeadPitch => FrontRoomsHandheld.IsTablet ? 15f : 14f;
    static int LineSize => FrontRoomsHandheld.IsTablet ? 19 : 17;
    static float LinePitch => FrontRoomsHandheld.IsTablet ? 22f : 20f;
    /// <summary>Natural lines in em: Source Serif 4 1.371 (hhea 1036 + 335 of 1000; 23.31 pt at 17), IBM Plex Mono 1.3 (1025 + 275).</summary>
    const float SerifLineEm = 1.371f, PlexLineEm = 1.3f;

    // ---------------------------------------------------------------- menus
    sealed class Item
    {
        public RectTransform Rect;
        public CanvasGroup Group;
        public Vector2 Base;
        public readonly MotionValue Alpha = new MotionValue();
        public readonly MotionValue Rise = new MotionValue();
        public readonly MotionValue Scale = new MotionValue(1f);
        /// <summary>How far it has given way to a camera or a rounded corner (chips).</summary>
        public readonly MotionValue GiveX = new MotionValue(), GiveY = new MotionValue();
        /// <summary>ESC 2 on the menu cards: how far right of its place it stands while dealt; its x and alpha at the deal's press.</summary>
        public readonly MotionValue X = new MotionValue();
        public float X0, A0;
        public bool Shown;
    }

    // The frost behind the pause, settings and caught cards (Red, 2026-10-07): the paused frame itself, blurred,
    // under a light paper veil and the wallpaper's own paper and print, tone on tone. The cards sit on top.
    CanvasGroup frostGroup;
    RawImage frostFrame, frostPaper;
    Image frostVeil;
    // The frost's first child, under the frozen frame: card black at alpha 1, drawn only in a frame where the Settings sheet
    // or CAUGHT is whole over a frozen frame (CoversScreen; LateUpdate's finally turns it on and off), so the card then hides
    // the game camera's screen in every pixel (游戏视觉's warm pass, 12-05 10:08: a re-warm poses that camera under the cover;
    // H10, 12-11: on handhelds that screen render is skipped then). The frame alone cannot promise it: its ARGB32 target keeps
    // whatever alpha the camera wrote, and the RawImage multiplies by it. Never drawn in a fade, a peek or the pause card, so
    // each of those frames is today's to the pixel. Under a whole sheet it shows only where the frame's alpha a is below 1, by
    // at most .14 x (1 - a) toward card black under the 86 % veil, under a whole CAUGHT by at most .70 x (1 - a) under its
    // 30 % paper veil; today's frames have none (the camera's post pass writes alpha 1).
    Image frostBase;
    RenderTexture frostTexture;
    // This opening froze no frame because the warm pass had the game camera at the press (FrontRoomsWarmPass.Running): its
    // no-frost veil is opaque, the paper .98 -> 1 and Settings' black .86 -> 1, as the desktop sheet's Ink veil at 1
    // (游戏视觉 12-05 10:08). Set by the skipped capture, cleared by the next capture or release.
    bool veilOpaque;
    // This view wrote FrontRoomsWarmPass.ScreenCovered true and has not cleared it since (HoldScreenCover).
    bool screenCoverHeld;
    /// <summary>Paper over the blurred frame, blended linear like all UI here: the room shows, the ink still reads (≥ 6 : 1).</summary>
    const float FrostVeil = .30f;
    /// <summary>Bayon's cap height in em (平面视觉, measured; Figma's glyph bounds agree at 12.17 pt for 17 pt).</summary>
    const float BayonCapHeightEm = .714f;
    // The sheet's head (Red 12-11, option b; points down from the card's top): SETTINGS' caps from 12.9 to 37.2 (Bayon 34), the
    // keyline 8 under its baseline, the tabs' middle 63 (their caps 12 under the keyline), the list from 88
    // (FrontRoomsTouchLayout.SettingsHeadHeight). Each tab's target is 44 pt tall and reaches half a gap either side.
    const int HeadTitleSize = 34;
    const float HeadTitleCapsMiddle = 25.07f, HeadRuleDown = 45.2f, HeadTabsMiddle = 63f, HeadTabTarget = 44f, HeadRuleChipGap = 12f;
    /// <summary>IBM Plex Mono's cap height in em (698 / 1000 units).</summary>
    const float PlexCapHeightEm = .698f;
    /// <summary>Source Serif 4's cap height in em (670 / 1000 units): the LANGUAGE strip's names.</summary>
    const float SerifCapHeightEm = .67f;
    /// <summary>One wallpaper roll tile (0.75 × 1.125 m) is drawn this many points wide.</summary>
    const float FrostTileWidth = 280f;
    readonly MotionValue washAlpha = new MotionValue();
    Item pauseTitle, pauseMeta, legendA, legendB, confirmText, titlePrompt, caughtTitle, caughtSubtitle, caughtRule, caughtLine, settingsCard;
    Text titlePromptText;
    // The deepest record under the title legend (交互设计, 2026-12-17; FrontRoomsRecord): empty until some run got below LEVEL 0.
    Text titleRecordText;
    Text pauseMetaText, confirmTextText, caughtLineText;
    // TR5, the alarm log (平面视觉 FIX_CARD_VL217 §F2, §F4): up to four lines (TR15 added RULE before NEXT), one card each; how
    // many this catch shows, the rows each takes (a long translation wraps) and the block's width (its widest row).
    readonly Item[] caughtLogs = new Item[4];
    readonly Text[] caughtLogTexts = new Text[4];
    readonly int[] caughtLogRows = new int[4];
    int caughtLogCount;
    float caughtLogWidth;
    // The lines as aligned (before any wrap), their colon column (-1: none, so a wrap starts at the block's left edge) and the
    // text block width they were last wrapped for. IBM Plex Mono's advance is 0.6 em, so a row holds width / (0.6 × size) columns.
    readonly string[] caughtLogLines = new string[4];
    int caughtLogColumn = -1;
    float caughtLogWrapWidth = -1f;
    const float PlexAdvanceEm = .6f;

    // One legend, word for word on the pause card (ink on the frost) and the title (paper with the keyline): X2 §3.2.
    sealed class Legend
    {
        public RectTransform RowA, RowB;
        public Text Move, Drag, Slow, Sprint, Use, Hold;
        public Image SprintGlyph;
        public int RowsA = 1, RowsB = 1;
        public readonly Dictionary<Text, Image> Glyphs = new Dictionary<Text, Image>();
    }

    Legend pauseLegend, titleLegend;
    readonly Dictionary<FrontRoomsTouchControls.Button, Item> chips = new Dictionary<FrontRoomsTouchControls.Button, Item>();
    readonly Dictionary<FrontRoomsTouchControls.Button, Image> chipFills = new Dictionary<FrontRoomsTouchControls.Button, Image>();
    readonly Dictionary<FrontRoomsTouchControls.Button, Text> chipLabels = new Dictionary<FrontRoomsTouchControls.Button, Text>();
    readonly Item[] caughtNumbers = new Item[4];
    readonly Item[] caughtLabels = new Item[4];
    readonly Text[] caughtNumberTexts = new Text[4];
    readonly int[] caughtTargets = new int[4];
    float caughtStart;
    float titleShownAt = -1f;
    FrontRoomsTouchControls.MenuState lastState = (FrontRoomsTouchControls.MenuState)(-1);
    bool lastConfirm;

    // ---------------------------------------------------------- settings card
    sealed class RowView
    {
        public RectTransform Rect;
        public CanvasGroup Group;
        public Text Label, ValueA, ValueB, ChevronLeft, ChevronRight;
        public Image Divider, Pressed;
        public string ShownValue;
        public bool OnA = true;
        public readonly MotionValue Swap = new MotionValue(1f);
        public readonly MotionValue Press = new MotionValue();
        public readonly MotionValue RuleAlpha = new MotionValue();
        public readonly MotionValue Alpha = new MotionValue();
        public readonly MotionValue Rise = new MotionValue();
        /// <summary>How far the row has narrowed from each side for a camera or a rounded corner, where it is scrolled to.</summary>
        public readonly MotionValue GiveLeft = new MotionValue(), GiveRight = new MotionValue();
        public int Id = int.MinValue;
        public bool Header;
        // The row's control (FrontRoomsSettingsMenu: switch, segments, slider, meter, button), rebuilt when its shape changes.
        public RectTransform Control;
        public string ControlSig;
        public readonly List<Image> Cells = new List<Image>();
        public readonly List<Text> CellTexts = new List<Text>();
        public readonly List<Image> Bits = new List<Image>();
        public Image Knob, Fill, Thumb, Changed;
        public Text Word;
        // SETTINGS_MOTION.md: its own bar (no bar travels) and underlay; its name at the open size, drawn while it is open or
        // moving (Label rests closed); the second line under the first: the sentence, a note under each choice (NoteOf: the
        // option or stop it belongs to; -1, a switch's current state), a short rule under the default's, the default; on a sheet
        // without the picture a picture row's TAP HERE line; FRAME RATE NOW's live line against its target. Built when its
        // words or its width change.
        public Image Bar, Underlay, NoteRule, Target;
        public Text LabelOpen, Sentence, Default, Tap, TargetWord;
        public readonly List<Text> Notes = new List<Text>();
        public readonly List<int> NoteOf = new List<int>();
        public readonly List<Image> Trace = new List<Image>();
        public RectTransform Line;
        public int RuleSlot;
        public FrontRoomsSettingsMenu.Row LineRow;
        public string LineExplain;
        public string[] LineNotes;
        public float LineWidth;
        public int LineTarget;
        public bool LineTap;
        public string LineSig;
        // A group switch (4 · RE-DEAL, SPEC §8.3): its top on screen as last laid out (frame points, y up), which gives its beat
        // when it leaves; whether it draws LANGUAGE (the strip follows its card); as a card of the old hand, its x and alpha where
        // the press found it, and its beat (s after the press).
        public float Top, X0, A0, Delay;
        public bool IsLanguage;
    }

    RectTransform cardRoot, cardViewportLeft, cardViewportRight, scrollBar;
    Image scrollBarImage;
    Text cardHeading;
    // The head's keyline under SETTINGS (Red 12-11, option b): 1 pt paper at 20 %.
    Image cardHeadRule;
    readonly List<RowView> rows = new List<RowView>();
    readonly MotionValue scrollBarAlpha = new MotionValue();
    // Tabs beside SETTINGS, the explanation column, the GRAPHICS preview and the full-screen preview (Red, 2026-10-24).
    readonly Text[] tabTexts = new Text[4];
    readonly Image[] tabRules = new Image[4];
    RectTransform detailRoot;
    Text previewCaption, previewFrameWord, previewFrameLine, sentenceProbe;
    readonly Image[] previewDashes = new Image[10];
    RawImage preview;
    Image previewKeyline;
    Image[] previewEdges;
    RenderTexture previewRt;
    CanvasGroup menuGroup;
    RectTransform peekLayer;
    Text peekTitle, peekLine;
    readonly Image[] peekDashes = new Image[10];
    readonly MotionValue peekAlpha = new MotionValue();
    bool previewWanted;
    // 交互设计's touch preview of the phone rows (IA §8.3; runs/touchpreview/final), the desktop's phoneNode and peekPhoneNode
    // (DV:337, DV:394-399): FrontRoomsPhoneView.Preview over the column's live picture while a phone row is the picture row,
    // and over the whole screen in its peek, where the game raises the phone. One static preview: phoneAt is its parent now
    // (null: none up), with the rect and page last passed (TickPhonePreview, its one call site).
    RectTransform columnPhone, peekPhone, phoneAt;
    CanvasGroup detailGroup, peekPhoneGroup;
    Rect phoneRect;
    FrontRoomsPhonePage phonePage;
    // The column's phone page this frame (TickDetailColumn); kept through a peek, so the column takes the phone back after it.
    FrontRoomsPhonePage? columnPage;
    // A phone row's picture arrives as a new column does: 0.16 s OutCubic, at once under Reduce Motion (the desktop's detailFade).
    readonly MotionValue columnFade = new MotionValue(1f);
    // A phone row's peek keeps its words clear of what the preview drew (and of play's raised handset where there is room),
    // read every frame from the drawn parts, never worked out here: Measure's place (today's, D21's, A78's) comes with it.
    readonly List<Graphic> phoneParts = new List<Graphic>();
    readonly Vector3[] partCorners = new Vector3[4];
    readonly List<string> titleParts = new List<string>(3), nameParts = new List<string>(3);
    // The title's and the card name's lines are laid again only when their words or their width change (no garbage a frame).
    string titleOf, cardNameOf, cardNameText;
    float titleWidth = -1f, cardNameWidth = -1f;
    int titleSize = 17, cardNameSize = 17, cardNameLines = 1;
    FrontRoomsLanguage.Language cardNameLanguage;
    readonly Text[] peekTitleMore = new Text[2];
    const string PeekTitleText = "PREVIEW  ·  TAP ANYWHERE TO RETURN";
    const float TitlePitch = 22f, TitleGap = 10f, WordsGap = 12f, WordsColumnMax = 320f;
    static readonly FrontRoomsPromptBar.Prompt[] PeekBack = { new FrontRoomsPromptBar.Prompt(FrontRoomsPromptBar.Role.Back, "{0}  BACK") };
    static readonly FrontRoomsPromptBar.Prompt[] PeekChange = { new FrontRoomsPromptBar.Prompt(FrontRoomsPromptBar.Role.Change, "{0}  CHANGE") };
    // ← → CHANGE, while the ROW CARD shows or a pictures sheet's peek steps its row with no card (agreed with 设置菜单,
    // 2026-12-05), is a bar of its own: a bar never drops its first two chips (PromptBar's Layout), so BACK and CHANGE side
    // by side could cross the phone in a narrow column. Beside BACK at PromptBar's own chip gap where the column holds both,
    // else one band above it; both from the column's outer edge.
    FrontRoomsPromptBar peekBarChange;
    const float PeekChipGap = 32f * BarScale, PeekBarStack = 28f;
    // D-TP1 (Red, 12-04 21:13: "D-TP1 a 开卡片"): the ROW CARD in a narrow sheet's phone-row peek, the open row's choices
    // beside the phone, one tap apart; with 设置菜单's Q-b (← → in the desktop's peek), so the peek stays one system on every
    // platform. False makes the peek look only, as GRAPHICS'. Its parts and metrics (pt): runs/touchpreview/final/FINAL_DESIGN.md §3.4.
    static readonly bool PeekRowCard = true;
    const float CardMax = 260f, CardPadL = 14f, CardPadR = 8f, CardPadV = 10f, CardNameH = 22f, CardNameGap = 8f, CellOne = 44f,
        CellTwo = 52f, CellIn = 9f, CellNoteGap = 12f;

    sealed class RowCardView
    {
        public RectTransform Root;
        public CanvasGroup Group;
        public Image Body, Wash, Bar;
        public Text Name;
        public readonly Image[] Fill = new Image[5], Rule = new Image[5], Mark = new Image[5], Edge = new Image[3];
        public readonly Text[] Label = new Text[5], Note = new Text[5];
    }

    RowCardView rowCard;
    float lastScroll;
    float settingsOpenedAt;
    // An open row's second line (SETTINGS_MOTION.md, touch metrics in pt): the name 17 -> 24 Bayon, the sentence Source Serif 14 at
    // a 1.24 em pitch, the notes and the default Plex Mono 11; note, rule and default centres under the first line, as the desktop's.
    const int OpenLabelSize = 24, SentenceSize = 14, NoteSize = 11;
    const float SentencePitch = .905f, NoteDY = 14f, DefaultDY = 32.5f, SentenceMin = 160f, TapH = 18f;
    readonly Dictionary<FrontRoomsSettingsMenu.Row, Vector4> openHeights = new Dictionary<FrontRoomsSettingsMenu.Row, Vector4>();
    readonly Dictionary<FrontRoomsSettingsMenu.Row, string> openHeightTexts = new Dictionary<FrontRoomsSettingsMenu.Row, string>();
    // FRAME RATE NOW's live line: the mean frame time of every 0.1 s, the last 48 (4.8 s), while the sheet is open.
    readonly float[] frameTimes = new float[48];
    int frameTimeHead, frameTimeCount, frameTimeFrames;
    float frameTimeSum, frameTimeAt;
    // Its strokes' sprite at the device's density (ApplyGeometry; H8): 1.5 pt, square ends, its edges the texture's.
    Sprite traceStroke;

    // ------------------------------------------------------------ the group switch (Q / E): 4 · RE-DEAL
    // Red, 2026-12-05 12:21 (交互设计's chat: "选4redeal"), of 交互设计's four directions: the touch half of
    // settings_motion/final/SPEC.md §8, on §7's clock and curves (motion.py's numbers, the ones the final clips were drawn with),
    // as 设置菜单's desktop sheet built them (FrontRoomsDesktopSettingsView a18ae0d2, SetTab and DealOut). The rows are cards. The
    // new group's are dealt in from the key's side, top first: each from 2.34 % of the list's width out (16 pt on a 694 pt list)
    // over 0.14 s (ease-out quart), its alpha 1 - (1 - u/0.10)^3 as written, the first 0.04 s after the press and each next Δ
    // later, Δ = min(0.014, 0.06 / (slots - 1)); a leading section header comes with the first row, and a tablet's picture
    // column is card 0. The old cards slide 1.75 % of the width the other way (12 pt) over 0.05 s at alpha (1 - u/0.05)^2.5,
    // each starting a beat (0.04 s) ahead of the new card at its height, in a viewport of their own where the list's mask was
    // last drawn (its clip a little wider, up to the card's edges); an unfolded CONTROLLER map leaves with its list as one card,
    // one still folding is cut. The yellow bar stands apart from the cards at the focused row and cuts; each landing row's
    // divider ticks (0.07 s after its card starts, +0.30 decaying as (1 - τ/0.16)^2); LANGUAGE's charms swing as their row lands
    // (FrontRoomsLanguageStrip.Deal). A press while a group is still arriving turns its cards round from where they are (newest
    // wins; the old hand still leaving is dropped). Reduce Motion: one hand-over, no stagger, no move, no tick, no swing: old seen
    // a0 (1 - OutCubic(t/0.06)), new seen OutCubic((t - 0.02)/0.10), done by 0.12 s. The clock starts a frame early, 1/60 s at
    // most (TC's SettingsGroupSwitched), so the press frame already draws the switch's first frame and never runs past the clips'
    // press frame. The tabs, the rule, the chips and the hint bar cut as before, and the sheet opening keeps its own entrance.
    const float DealInShare = 24f / 1026f, DealOutShare = 18f / 1026f, DealInAt = .04f, DealInX = .14f, DealInA = .10f,
        DealOutS = .05f, DealSpread = .06f, DealStep = .014f, TickAt = .07f, TickS = .16f, TickA = .30f, SwingAt = .10f,
        HandIn = .02f, HandInS = .10f, HandOutS = .06f, DividerAlpha = .08f;
    // The press TC raised this frame (SettingsGroupSwitched), taken by TickSettings before it moves a row: its side and clock.
    bool dealPending;
    int pendingSide = 1;
    float pendingAt;
    // The switch on screen: its clock's zero, its step, when its deal and its old hand end, the list's width its distances are a
    // share of (this frame's: a fold mid-deal deals on at the new width); the side its cards come from; Reduce Motion as read at
    // the press; whether an old hand is out.
    float switchAt = -10f, switchStep, dealEnd = -10f, ghostEnd = -10f, dealWidth = FrontRoomsTouchLayout.SettingsListWidest;
    int switchSide = 1;
    bool switchReduced, handOut;
    // The old hand: its viewport (made once, before the list's, so the new rows draw over it; placed at each press where the
    // list's mask was last drawn, widened up to the card's edges) and its content, which keeps the mask's rect and leaves as one
    // card with an unfolded map (oneCard); the row views it holds; the spare views, hidden and kept for the next switch, taken by
    // kind (header or row).
    RectTransform ghostViewport, ghostContent;
    CanvasGroup ghostGroup;
    bool oneCard;
    readonly List<RowView> oldHand = new List<RowView>();
    readonly List<RowView> spareRows = new List<RowView>();
    // What the old hand borrows until its card ends: LANGUAGE's strip (the view whose card it follows, and its x at the press),
    // CONTROLLER's map clip, the picture column's parts (a column of their own, card 0: its x and alpha at the press).
    RowView stripView;
    float stripX0, columnX0, columnA0;
    bool mapHeld, columnLent;
    CanvasGroup stripGroup, ghostColumnGroup;
    RectTransform ghostColumn;
    RectTransform[] columnParts;
    // The yellow bar while cards are dealt, apart from them at the focused (or open) row; card 0's alpha this frame, for the
    // column (TickPhonePreview); a switch into ASSIST swings the charms once the strip is up (its SetActive snaps them).
    Image dealBar;
    float columnDealAlpha = 1f;
    bool stripDealPending;
    // ESC 2 · FROST, THEN DEAL (交互设计, account B, 2026-12-05; Red 16:06:21 "同时按下ESC之后我也希望能有对应的motion transition，而不是直接就
    // 啪的一下显示整套设置UI", 18:00:40 variant 2 with a slower frost, 18:37:43 "可以，就这个" at 0.32 s, 18:43:46 every screen on this
    // logic, layouts unchanged; settings_motion/esc/design/DESIGN.md §4.2, §7, §11, renderer slowfrost/tools/esc.py). The sheet
    // opening is a deal from the right with no old hand, its close that hand going back right. Open: the glass (the frost and its
    // black) fades in over 0.32 s, alpha OutCubic(t/0.32), on the switch clock (t = 1/60 s on the press frame); the frame (SETTINGS,
    // the tabs and their rules, RESUME and END RUN, the prompt bar) fades in place, seen OutCubic((t - 0.03)/0.09); the rows and the
    // column are dealt as E deals them, the yellow bar cutting on when its row lands. Close: the rows go back right in a fast wave
    // (1.75 % over 0.05 s, card k from k min(0.008, 0.04/(n - 1))), the frame seen 1 - OutCubic(t/0.05), the glass holds on the
    // press frame and lifts a0 (1 - u/0.32)^2.5. Reduce Motion: nothing moves, content seen OutCubic((t - 0.02)/0.10), out in 0.06 s,
    // the glass as above. The warm-pass cover keeps land_warmcover's rule (CoversScreen): the slower glass claims it later.
    const float GlassIn = .32f, GlassOut = .32f, OutSpread = .04f, OutStep = .008f, FrameInAt = .03f, FrameIn = .09f, FrameOut = .05f;
    // The glass's clock (washAlpha follows it by Snap, so every reader of washAlpha sees it): 0 none (washAlpha's own tween: the
    // pause card <-> the sheet, as before), 1 coming in, 2 lifting; its value at the press, its zero. The sheet, the pause card and
    // CAUGHT to and from play all run on it (DESIGN §11.1, §11.4).
    int glassMode;
    float glassFrom, glassAt;
    // The frame's seen value (OutCubic from frameFrom to frameTo, frameDur long from frameAt), and whether it drives the sheet's two
    // chips (only while it moves after the sheet's own way in or out).
    float frameFrom, frameTo, frameAt = -10f, frameDur = .0001f;
    bool chipsByFrame;
    // The old hand's own clock, direction of travel and Reduce Motion as read at its press (a close's wave goes right while a reopen
    // deals from the right); a close's step; an opening's deal and a close's wave waiting for TickSettings (TC's slots; the rows as
    // the last frame drew them); an opening's bar, held until its row lands unless the focus moves.
    float handAt = -10f, openAt = -10f, closeAt = -10f, closeStep;
    int handDir = -1, openFocusRow = -1;
    bool handReduced, openPending, closePending, closing, openBarHeld;
    // ESC 2 on the menu cards (交互设计, account B, 2026-12-05; Red 18:43:46 "吧所有都改了，手机的还有其他screen得也是按照这个底层motion
    // design 逻辑（板式照旧"; DESIGN §11): the pause card, CAUGHT and TAP TO START on the sheet's machinery, no clock of their own: the
    // backdrop on the glass's clock (GlassAlpha), the frame on the frame's (FrameSeen), the cards on the deal's zeros (openAt in,
    // closeAt out) with the re-deal's numbers. The screen it drives (0 none, 1 the pause card, 2 CAUGHT, 3 TAP TO START), which
    // way, its step; each screen's frame and its cards in slot order (made once, on first use: nothing per frame).
    int menuScreen;
    bool menuIn;
    float menuStep;
    Item[] pauseFrame, caughtFrame, pauseCards, caughtCards, promptCards;
    int[] pauseSlots, caughtSlots, promptSlots;
    Item tryAgainChip;

    bool Reduced => FrontRoomsHandheld.ReduceMotion;
    float Dur(float seconds) => Reduced ? Mathf.Min(seconds, .12f) * .9f : seconds;

    /// <summary>
    /// Red (2026-10-24): what has to give way to a camera or a rounded corner moves there with a motion transition, and
    /// back once it no longer has to (after a rotation, a fold, or a settings row scrolling past the camera). A new
    /// target eases in over 0.28 s (OutCubic); it snaps while the element is off screen and under Reduce Motion.
    /// </summary>
    void GiveWay(MotionValue value, float target, bool snap)
    {
        if (snap || Reduced) { if (!Mathf.Approximately(value.Target, target) || !value.Done) value.Snap(target); return; }
        value.To(target, .28f, Ease.OutCubic);
    }

    void Awake()
    {
        controls = GetComponent<FrontRoomsTouchControls>();
        bayon = LoadFont("Fonts/Bayon-Regular");
        plex = LoadFont("Fonts/IBMPlexMono-Regular");
        serif = LoadFont("Fonts/SourceSerif4-Variable");
        BuildCanvas();
        // The phone rows' preview draws from here on (IA §8.3; 设置菜单 12-04 14:56): their rows are Visual on a handheld now.
        FrontRoomsSettingsMenu.TouchPhonePreview = true;
        FrontRoomsSettings.Changed += OnSettingsChanged;
        FrontRoomsLanguage.Changed += OnLanguageChanged;
        // The sheet's group switch by a press (Q / E / Tab, LB / RB, a tab tap): the re-deal (SPEC §8.1).
        controls.SettingsGroupSwitched += OnGroupSwitched;
        // A78's edge mark comes with the run's first stored plan or first raise, and is born again at each set-aside (L2).
        FrontRoomsPhone.PlanStored += OnPlanStored;
        FrontRoomsPhone.RaiseStarted += OnPhoneRaised;
        FrontRoomsPhone.Lowered += OnPhoneLowered;
    }

    // The touch layer turned off mid-run, the scene unloading: the warm pass never keeps a cover this view no longer draws,
    // and a canvas left standing without this view draws as it would without the base.
    void OnDisable()
    {
        HoldScreenCover(false);
        ShowFrostBase(false);
    }

    void OnDestroy()
    {
        FrontRoomsSettings.Changed -= OnSettingsChanged;
        FrontRoomsLanguage.Changed -= OnLanguageChanged;
        if (controls != null) controls.SettingsGroupSwitched -= OnGroupSwitched;
        FrontRoomsPhone.PlanStored -= OnPlanStored;
        FrontRoomsPhone.RaiseStarted -= OnPhoneRaised;
        FrontRoomsPhone.Lowered -= OnPhoneLowered;
        ReleaseFrost();
        DropPhonePreview();
        ReleasePreview();
        HoldScreenCover(false);
    }

    void OnLanguageChanged() => chipWords.Clear();

    // TC's press, inside its Update (it runs first, -500): kept for TickSettings, which takes the rows the last frame drew as the
    // old hand before it moves any. Two presses in one frame: the newest side (the group between was never drawn).
    void OnGroupSwitched(int side, float at)
    {
        dealPending = true;
        pendingSide = side < 0 ? -1 : 1;
        pendingAt = at;
    }

    // L2's comings (GESTURE_SPEC section 16): the first stored plan or the first raise, whichever is first, shows PHONE for 4 s; each
    // set-aside (each lower: a stroke, a key, RUN) bears the mark again where the phone left, with PHONE for 4 s.
    void OnPlanStored(int floor) => MarkComes();

    void OnPhoneRaised() => MarkComes();

    void MarkComes()
    {
        if (markCame) return;
        markCame = true;
        markWordUntil = FrontRoomsTouchMotion.Now + MarkWordSeconds;
    }

    void OnPhoneLowered()
    {
        markCame = true;
        markBornAt = FrontRoomsTouchMotion.Now;
        markWordUntil = markBornAt + MarkWordSeconds;
        var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        var glass = FrontRoomsTouchControls.PhoneGlassPx();
        markBornGlass = new Rect(glass.x / scale, glass.y / scale, glass.width / scale, glass.height / scale);
    }

    // Measured once per language: the hit test asks for it every frame.
    float ChipWordWidth(FrontRoomsTouchControls.Button button)
    {
        if (chipWords.TryGetValue(button, out var width)) return width;
        if (!chipLabels.TryGetValue(button, out var word)) return 0f;
        width = Mathf.Ceil(word.preferredWidth);
        chipWords[button] = width;
        return width;
    }

    void OnSettingsChanged()
    {
        controls.ApplySavedSettings();
        builtScale = -1f;
    }

    static Font LoadFont(string path) => Resources.Load<Font>(path) ?? Resources.GetBuiltinResource<Font>("LegacyRuntime.ttf");

    void LateUpdate()
    {
        // 游戏视觉's ScreenCovered and the opaque base, decided last (CoversScreen): after TickMenus and TickPeek have set this
        // frame's alphas, before the canvases are built and the camera renders this frame. Both are off while the canvas is
        // off, and set in a finally, so a throw in any tick leaves them off, never stale.
        var covered = false;
        try
        {
            var active = FrontRoomsHandheld.Active;
            if (canvas.gameObject.activeSelf != active) canvas.gameObject.SetActive(active);
            if (!active) { DropPhonePreview(); return; }
            var density = FrontRoomsHandheld.PointScale;
            if (!Mathf.Approximately(scaler.scaleFactor, density)) scaler.scaleFactor = density;
            var L = controls.Layout;
            if (!Mathf.Approximately(builtDensity, density) || !Mathf.Approximately(builtScale, L.Scale))
            {
                ApplyGeometry(L);
                builtDensity = density;
                builtScale = L.Scale;
            }
            TickControls(L);
            TickExamineText(L);
            TickPhoneChip(L);
            TickMenus(L);
            TickPeek(L);
            RenderPreview();
            covered = CoversScreen();
        }
        finally
        {
            // Off: the bit goes before the base. On: the base is up before the bit. The bit never stands without its layer.
            if (!covered) HoldScreenCover(false);
            ShowFrostBase(covered && frostTexture != null);
            if (covered) HoldScreenCover(true);
        }
    }

    // =================================================================== build

    void BuildCanvas()
    {
        var go = new GameObject("Handheld touch UI", typeof(RectTransform), typeof(Canvas), typeof(CanvasScaler));
        go.transform.SetParent(transform, false);
        canvas = go.GetComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = 490;
        canvas.pixelPerfect = false;
        scaler = go.GetComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ConstantPixelSize;
        scaler.scaleFactor = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        scaler.referencePixelsPerUnit = 100f;
        root = go.GetComponent<RectTransform>();

        var controlsLayer = Layer("Controls");
        controlsRoot = controlsLayer;
        controlsGroup = controlsLayer.gameObject.AddComponent<CanvasGroup>();
        controlsGroup.alpha = 0f;
        controlsGroup.blocksRaycasts = false;
        // The close-up's TEXT chip and its words have a layer of their own (2026-12-24): a pad's or a keyboard's first use sends the
        // controls away whole (TickControlsSwitch), and TEXT is theirs as much as a finger's. In the controls' layer the panel they
        // opened left with the stick: the camera made room for words that never showed.
        var closeUpText = Layer("Close-up text");
        menuLayer = Layer("Menus");
        menuGroup = menuLayer.gameObject.AddComponent<CanvasGroup>();

        ghost = BuildStick(controlsLayer, "Stick / rest");
        live = BuildStick(controlsLayer, "Stick / live");
        BuildUse(controlsLayer);
        BuildPause(controlsLayer);
        BuildSprintToggle(controlsLayer);
        BuildEdgeMark(controlsLayer);
        BuildAsideCue(controlsLayer);
        BuildExamineText(closeUpText);
        BuildPhoneChip(controlsLayer);
        BuildMenus();
        BuildPeek();
        canvas.gameObject.SetActive(FrontRoomsHandheld.Active);
    }

    RectTransform Layer(string name)
    {
        var go = new GameObject(name, typeof(RectTransform));
        var rt = go.GetComponent<RectTransform>();
        rt.SetParent(root, false);
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.offsetMin = rt.offsetMax = Vector2.zero;
        return rt;
    }

    /// <summary>An element in a full-frame layer: its anchoredPosition is its centre in points from the bottom-left.</summary>
    static RectTransform Node(string name, Transform parent, Vector2 size, bool frameAnchored = true)
    {
        var go = new GameObject(name, typeof(RectTransform));
        var rt = go.GetComponent<RectTransform>();
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = frameAnchored ? Vector2.zero : new Vector2(.5f, .5f);
        rt.pivot = new Vector2(.5f, .5f);
        rt.sizeDelta = size;
        return rt;
    }

    static Image Img(string name, Transform parent, Vector2 size, Color color, bool frameAnchored = false)
    {
        var rt = Node(name, parent, size, frameAnchored);
        var img = rt.gameObject.AddComponent<Image>();
        img.color = color;
        img.raycastTarget = false;
        return img;
    }

    /// <summary>An arc sprite (its texture holds only the arc) placed with its ring's centre on the parent's centre.</summary>
    static void PlaceArc(Image image, Sprite sprite)
    {
        image.sprite = sprite;
        var rt = image.rectTransform;
        rt.sizeDelta = FrontRoomsTouchSprites.PointSize(sprite);
        rt.pivot = FrontRoomsTouchSprites.PivotOf(sprite);
        rt.anchoredPosition = Vector2.zero;
    }

    Text Txt(string name, Transform parent, string value, Font font, int size, Color color, TextAnchor anchor, Vector2 box, bool frameAnchored = false)
    {
        var rt = Node(name, parent, box, frameAnchored);
        var t = rt.gameObject.AddComponent<Text>();
        t.font = font;
        t.fontSize = size;
        t.fontStyle = FontStyle.Normal;
        t.text = FrontRoomsLanguage.T(value);
        t.color = color;
        t.alignment = anchor;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.verticalOverflow = VerticalWrapMode.Overflow;
        t.supportRichText = false;
        t.raycastTarget = false;
        // Its language's face and size; a word fixed here follows a language change by itself.
        FrontRoomsLanguage.Style(t, string.IsNullOrEmpty(value) ? null : value);
        return t;
    }

    StickView BuildStick(Transform parent, string name)
    {
        var s = new StickView();
        s.Root = Node(name, parent, Vector2.zero);
        s.Group = s.Root.gameObject.AddComponent<CanvasGroup>();
        s.BaseDisc = Img("base", s.Root, Vector2.zero, Media);
        s.BaseRing = Img("base ring", s.Root, Vector2.zero, Paper);
        // The slow ring (36 pt): dashed while walking, solid while creeping (Red, 2026-10-08; Figma Touch / Stick).
        s.SlowRingDashed = Img("slow ring", s.Root, Vector2.zero, Paper);
        s.SlowRingLit = Img("slow ring lit", s.Root, Vector2.zero, Paper);
        // The run line, 24 pt past the ring and only ahead: dashed paper that firms up as the thumb nears it, yellow
        // once it runs, the same rule as USE's hold ring.
        s.RunLine = Node("run line", s.Root, Vector2.zero, false);
        s.RunLineDashed = Img("run line dashed", s.RunLine, Vector2.zero, Paper);
        s.RunLineLit = Img("run line lit", s.RunLine, Vector2.zero, Accent);
        s.Thumb = Node("thumb", s.Root, Vector2.zero, false);
        s.ThumbDisc = s.Thumb.gameObject.AddComponent<Image>();
        s.ThumbDisc.color = Paper;
        s.ThumbDisc.raycastTarget = false;
        // The slot word has a keyline, no chip (平面视觉 for X2, 2026-10-22; Red's no-dark-card rule): Bayon 17 with a
        // 1 pt #141414 outline from FrontRoomsHudStyle, scaled with the stick.
        s.LabelText = Txt("state label", s.Root, string.Empty, bayon, 17, Accent, TextAnchor.MiddleCenter, new Vector2(160f, 20f));
        s.LabelKeyline = Keyline(s.LabelText, 1f);
        s.Label = s.LabelText.rectTransform;
        return s;
    }

    /// <summary>The HUD's keyline under a word or glyph (FrontRoomsHudStyle): Unity's Outline at one tap's alpha, fading with the graphic.</summary>
    static Outline Keyline(Graphic graphic, float distance)
    {
        var outline = graphic.gameObject.AddComponent<Outline>();
        var ink = FrontRoomsHudStyle.KeylineColor;
        outline.effectColor = new Color(ink.r, ink.g, ink.b, FrontRoomsHudStyle.OutlineTapAlpha);
        outline.effectDistance = new Vector2(distance, -distance);
        outline.useGraphicAlpha = true;
        return outline;
    }

    /// <summary>The TEXT chip with its button and the transcript panel of a close-up (EXAMINE T6/T7; 平面视觉 G9/G10).</summary>
    void BuildExamineText(Transform parent)
    {
        textChipRoot = Node("TEXT chip", parent, new Vector2(48f, 26f));
        textChipGroup = textChipRoot.gameObject.AddComponent<CanvasGroup>();
        textChipGroup.alpha = 0f;
        textChipFill = Img("chip", textChipRoot, new Vector2(48f, 26f), WithAlpha(Paper, 0f));
        textChipFill.sprite = FrontRoomsTouchSprites.Solid();
        textChipLabel = Txt("label", textChipRoot, "TEXT", bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(80f, 22f));
        textChipKeyline = Keyline(textChipLabel, FrontRoomsHudStyle.KeylineDistance);
        // Its button (TickTextKey), over the chip's paper: the HUD's solid chip, right-anchored, so whatever its shape it ends where
        // the word's own paper begins.
        textKeyBar = FrontRoomsPromptBar.Create(textChipRoot, plex, Paper, FrontRoomsHudStyle.KeylineColor, BarScale);
        textKeyBar.Root.anchorMin = textKeyBar.Root.anchorMax = new Vector2(.5f, .5f);
        textKeyBar.RightToLeft = true;
        textKeyBar.Hud = true;
        textKeyBar.Keyline = true;
        textKeyBar.Group.alpha = 0f;

        panelRoot = Node("Transcript panel", parent, new Vector2(270f, 216f));
        panelGroup = panelRoot.gameObject.AddComponent<CanvasGroup>();
        panelGroup.alpha = 0f;
        // A reading surface, like settings (G9): #0E0E0D at 97 %, no rule.
        panelSurface = Img("surface", panelRoot, new Vector2(270f, 216f), WithAlpha(CardColor, .97f));
        panelSurface.sprite = FrontRoomsTouchSprites.Solid();
        panelViewport = Node("viewport", panelRoot, new Vector2(270f, 216f), false);
        panelViewport.gameObject.AddComponent<RectMask2D>();
        panelContent = Node("content", panelViewport, new Vector2(270f, 0f), false);
        panelContent.anchorMin = panelContent.anchorMax = panelContent.pivot = new Vector2(.5f, 1f);
        // A 12 pt fade where the text is cut, no scroll bar (G9).
        panelFadeTop = Img("fade top", panelRoot, new Vector2(270f, 12f), WithAlpha(CardColor, 0f));
        panelFadeTop.sprite = FrontRoomsTouchSprites.FadeUp();
        panelFadeTop.rectTransform.localEulerAngles = new Vector3(0f, 0f, 180f);
        panelFadeBottom = Img("fade bottom", panelRoot, new Vector2(270f, 12f), WithAlpha(CardColor, 0f));
        panelFadeBottom.sprite = FrontRoomsTouchSprites.FadeUp();
    }

    /// <summary>PH3's PHONE chip (教程设计 40 beat 1.1): the RUN button's make as a pill, its dark fill, paper ring and word (A78: no
    /// PHONE button any more; the chip keeps its pill, GESTURE_SPEC section 14).</summary>
    void BuildPhoneChip(Transform parent)
    {
        var size = new Vector2(PhoneChipHeight * 3f, PhoneChipHeight);
        phoneChipRoot = Node("PHONE chip", parent, size);
        phoneChipGroup = phoneChipRoot.gameObject.AddComponent<CanvasGroup>();
        phoneChipGroup.alpha = 0f;
        phoneChipFill = Img("fill", phoneChipRoot, size, CardColor);
        phoneChipFill.type = Image.Type.Sliced;
        phoneChipRing = Img("ring", phoneChipRoot, size, Paper);
        phoneChipRing.type = Image.Type.Sliced;
        phoneChipLabel = Txt("label", phoneChipRoot, "PHONE", bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(200f, 22f));
        phoneChipRoot.gameObject.SetActive(false);
    }

    /// <summary>
    /// PH3's PHONE chip: in a stored plan's close-up (关卡设计's FrontRooms3DGame.PhoneChipOffered), on touch, once the close-up's
    /// own hints are done, fading in as a hint does, as TAB · PHONE does in the prompt row on desktop and pad; not in the full
    /// view. A tap is the PHONE input: the close-up shuts and the phone rises on this floor's map, coming in from the right on a
    /// handheld (A78). It lights yellow under the finger, as RUN does while it runs. It takes taps 0.25 s after it starts to show:
    /// a tap meant for the full view as the chip appears is not a PHONE. A swipe in from the right edge does the same here
    /// (FrontRoomsTouchControls.BandLive; GESTURE_SPEC section 14).
    /// </summary>
    void TickPhoneChip(FrontRoomsTouchLayout L)
    {
        var inspect = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Inspect && FrontRoomsInspect.Active && !FrontRoomsInspect.Closing;
        var full = FrontRoomsInspect.FullView || FrontRoomsInspectFullView.Showing;
        var now = FrontRoomsTouchMotion.Now;
        // The close-up's hints first, every one: on touch the first is BACK's glyph on its button, with no words, so HintText is
        // empty for its whole 3.6 s slot while HintAlpha runs, and TAP · CLOSER then takes this row (review 12-04: the chip came,
        // went and came back). The row is quiet once neither has shown for a moment; two slots meet at alpha 0 for one frame.
        var hinting = !string.IsNullOrEmpty(FrontRoomsInspect.HintText) || FrontRoomsInspect.HintAlpha > 0f;
        if (!inspect || full || hinting) phoneChipQuietSince = -1f;
        else if (phoneChipQuietSince < 0f) phoneChipQuietSince = now;
        var shown = inspect && FrontRooms3DGame.PhoneChipOffered && !controls.ExternalInput && !full
            && phoneChipQuietSince >= 0f && now - phoneChipQuietSince >= PhoneChipQuiet;
        if (!shown) phoneChipSince = -1f;
        else if (phoneChipSince < 0f) phoneChipSince = now;
        var fadeIn = FrontRoomsSettings.ReduceFlashing ? FrontRoomsInspectCatalog.HintFadeCalm : FrontRoomsInspectCatalog.HintFadeIn;
        phoneChipAlpha.To(shown ? 1f : 0f, Dur(shown ? fadeIn : .12f), shown ? Ease.OutCubic : Ease.InCubic);
        var visible = shown || phoneChipAlpha.Current > .001f;
        var appearing = visible && !phoneChipRoot.gameObject.activeSelf;
        if (phoneChipRoot.gameObject.activeSelf != visible) phoneChipRoot.gameObject.SetActive(visible);
        controls.PhoneChipShown = shown && now - phoneChipSince >= PhoneChipArm;
        controls.PhoneChipVisible = visible;
        if (!visible) return;
        phoneChipGroup.alpha = phoneChipAlpha;
        // The pill fits its word in every language, at least twice as wide as it is tall; the word's caps sit on its centre.
        var caps = Caps(phoneChipLabel);
        var size = new Vector2(Mathf.Round(Mathf.Max(PhoneChipHeight * 2f, caps.z + 32f)), PhoneChipHeight);
        // It travels with the plan when TEXT reframes the close-up (FrontRoomsInspect's reframe: 0.40 to 0.55 s, sine in-out,
        // 1.5 times as long at half CAMERA MOTION, at once with none; review 12-04: it jumped 135 pt ahead of the plan). It
        // snaps as it appears and under Reduce Motion.
        var place = L.PhoneChipCenter;
        var motion = FrontRoomsSettings.CameraMotionScale;
        var travel = motion <= 0f ? 0f : PhoneChipTravel * (motion < 1f ? FrontRoomsShotTimings.Inspect.HalfMotionTimeScale : 1f);
        if (appearing || Reduced || travel <= 0f) { if (!Mathf.Approximately(phoneChipX.Target, place.x) || !phoneChipX.Done) phoneChipX.Snap(place.x); }
        else if (!Mathf.Approximately(phoneChipX.Target, place.x)) phoneChipX.To(place.x, travel, Ease.InOutSine);
        var centre = new Vector2(Mathf.Round(phoneChipX.Current), place.y);
        phoneChipRoot.anchoredPosition = centre;
        phoneChipRoot.sizeDelta = size;
        phoneChipFill.rectTransform.sizeDelta = phoneChipRing.rectTransform.sizeDelta = size;
        phoneChipLabel.rectTransform.anchoredPosition = new Vector2(-caps.x, -caps.y);
        // Its touch area: at least 88 x 44 pt round the pill, then 12 pt more each side and down to the frame's bottom, where the
        // hidden stick's floating origin would turn a near miss into the pull-back (BACK) at once (review 12-04).
        var hit = new Vector2(Mathf.Max(88f, size.x + 16f), Mathf.Max(44f, size.y + 14f));
        controls.PhoneChipHit = Rect.MinMaxRect(centre.x - hit.x * .5f - PhoneChipBand, 0f, centre.x + hit.x * .5f + PhoneChipBand, centre.y + hit.y * .5f);
        var pressed = controls.PressedButton == FrontRoomsTouchControls.Button.PhoneChip;
        phoneChipLit.To(pressed ? 1f : 0f, Dur(pressed ? .06f : .12f), Ease.OutCubic);
        phoneChipFill.color = Color.Lerp(WithAlpha(CardColor, .92f), Accent, phoneChipLit);
        phoneChipRing.color = WithAlpha(Color.Lerp(Paper, Accent, phoneChipLit), .8f + .2f * phoneChipLit);
        phoneChipLabel.color = Color.Lerp(Paper, Ink, phoneChipLit);
        phoneChipRoot.localScale = Vector3.one * (Reduced || !pressed ? 1f : .94f);
    }

    /// <summary>
    /// The TEXT chip shows in a close-up whose target has a transcript; while it is on, the panel shows the transcript: region
    /// heads (lines starting U+0002, 游戏视觉's format) in IBM Plex Mono 11/14 caps, lines in Source Serif 4 17/20, glow lines
    /// (U+0001) in phosphor ink with a 2 pt rule, only below the ink gate. A drag on the panel scrolls it. The chip and the panel
    /// show with a finger, a pad or a keyboard in hand.
    /// </summary>
    void TickExamineText(FrontRoomsTouchLayout L)
    {
        var inspect = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Inspect && FrontRoomsInspect.Active && !FrontRoomsInspect.Closing;
        var target = inspect ? FrontRoomsInspect.Current : null;
        var id = target != null && target.Def != null ? target.Def.transcript : null;
        var lines = string.IsNullOrEmpty(id) ? null : FrontRoomsInspectCatalog.Transcript(id);
        // A43: TEXT means reading, so it comes only with a pause: a live close-up never offers it.
        var hasText = lines != null && lines.Length > 0 && FrontRoomsInspect.CurrentPauses && !FrontRoomsInspect.FullView;
        var on = hasText && FrontRoomsInspect.ShowTranscript;
        controls.TextChipShown = hasText;
        controls.TranscriptShown = on;

        // The chip stays whatever is in hand (Red 12-20): it is what says that this close-up has words, and beside its word stands
        // the button that turns them (TickTextKey). It answers a tap with a pad in hand too.
        textChipAlpha.To(hasText ? 1f : 0f, Dur(hasText ? .18f : .12f), hasText ? Ease.OutCubic : Ease.InCubic);
        textChipGroup.alpha = textChipAlpha;
        if (hasText || textChipAlpha.Current > .001f) TickTextChip(L, hasText, on);

        // The panel (G9): the right 36 % of the safe area, a reading surface.
        panelAlpha.To(on ? 1f : 0f, Dur(on ? .18f : .12f), on ? Ease.OutCubic : Ease.InCubic);
        panelGroup.alpha = panelAlpha;
        var rect = L.TranscriptPanel;
        panelRoot.anchoredPosition = rect.center;
        panelRoot.sizeDelta = rect.size;
        panelSurface.rectTransform.sizeDelta = rect.size;
        panelViewport.sizeDelta = rect.size;
        panelContent.sizeDelta = new Vector2(rect.width, panelContentHeight);
        var glow = FrontRoomsInspectLook.OwnLight < GlowGate;
        if (on)
        {
            // By content: a terminal writes its words again for every page and every step of its bar, often with as many lines as the last
            // (its next memo stood beside the words of the one before).
            var wide = Mathf.RoundToInt(rect.width);
            if (glow != panelGlow || wide != panelWide || !SameWords(lines, panelLines))
            {
                BuildTranscript(lines, glow, rect.width);
                panelGlow = glow;
                panelWide = wide;
            }
            panelLines = lines;
        }
        controls.TranscriptScrollMax = Mathf.Max(0f, panelContentHeight - rect.height);
        var scroll = Mathf.Clamp(controls.TranscriptScroll, 0f, controls.TranscriptScrollMax);
        panelContent.anchoredPosition = new Vector2(0f, scroll);
        panelFadeTop.rectTransform.anchoredPosition = new Vector2(0f, rect.height * .5f - 6f);
        panelFadeTop.rectTransform.sizeDelta = new Vector2(rect.width, 12f);
        panelFadeBottom.rectTransform.anchoredPosition = new Vector2(0f, -rect.height * .5f + 6f);
        panelFadeBottom.rectTransform.sizeDelta = new Vector2(rect.width, 12f);
        panelFadeTop.color = WithAlpha(CardColor, scroll > .5f ? .97f : 0f);
        panelFadeBottom.color = WithAlpha(CardColor, scroll < controls.TranscriptScrollMax - .5f ? .97f : 0f);
    }

    /// <summary>The TEXT chip while it shows or fades (G10): off, the paper word with the HUD keyline and no fill; on, a paper chip with
    /// the word in ink. With a button beside the word the paper takes both in, so the two stay one control.</summary>
    void TickTextChip(FrontRoomsTouchLayout L, bool shown, bool on)
    {
        var ppu = textChipLabel.pixelsPerUnit;
        if (ppu != textChipCapsPpu || textChipLabel.text != textChipCapsWord || textChipLabel.font != textChipCapsFace)
        {
            textChipCaps = Caps(textChipLabel);
            // Nothing measured yet: again next frame.
            if (textChipCaps.z > 0f) { textChipCapsPpu = ppu; textChipCapsWord = textChipLabel.text; textChipCapsFace = textChipLabel.font; }
        }
        var caps = textChipCaps;
        // It gives way to a rounded corner or a cutout as the HUD does: eased, snapped while hidden.
        var textChipGive = L.TextChipCenter - L.TextChipCenterBase;
        GiveWay(textChipGiveX, textChipGive.x, textChipAlpha.Current < .01f);
        GiveWay(textChipGiveY, textChipGive.y, textChipAlpha.Current < .01f);
        textChipRoot.anchoredPosition = L.TextChipCenterBase + new Vector2(textChipGiveX, textChipGiveY);
        textChipRoot.localScale = Vector3.one * (controls.PressedButton == FrontRoomsTouchControls.Button.TextChip ? .94f : 1f);
        var reach = TickTextKey(shown, new Vector2(caps.x - caps.z * .5f - TextChipPadX, caps.y));
        // The button is pressed with the word. Held while a finger is on the chip: that touch has just sent the glyph away.
        if (controls.PressedButton != FrontRoomsTouchControls.Button.TextChip)
            controls.TextChipReach = reach > 0f ? Mathf.Max(0f, reach + caps.z * .5f + TextChipPadX - caps.x - L.TextChipHitSize * .5f) : 0f;
        textChipFill.rectTransform.anchoredPosition = new Vector2(caps.x - reach * .5f, caps.y);
        textChipFill.rectTransform.sizeDelta = new Vector2(caps.z + 2f * TextChipPadX + reach, caps.w + 2f * TextChipPadY);
        textChipFill.color = WithAlpha(Paper, on ? 1f : 0f);
        textChipLabel.color = on ? Ink : Paper;
        textChipKeyline.enabled = !on;
    }

    /// <summary>
    /// The button that turns TEXT, beside its word (part 2, plan 5.5): T with a keyboard in hand, with a pad SLOW's button as the
    /// player bound it. None by touch, and none in a terminal that reads that button itself (A, B, X, LB, RB, MENU, the d-pad: the
    /// touch layer drops TEXT's press there, FrontRoomsTouchControls.TerminalReads). It stands as the HUD's USE chip does beside its
    /// verb, 10 pt from the word's caps, and never moves for a press or for the words: the glyph itself answers its button (the
    /// accent, the wider keyline, the drop). The chip hangs at the screen's top right corner and has already cleared a rounded
    /// corner or a camera there, so to the left of it the glyph is further into the safe area, inside the height of the chip's
    /// paper and so clear of the words' panel under it.
    /// <paramref name="edge"/>: the word's own paper's left edge and the caps' middle, from the chip's centre. Returns how far the
    /// chip's paper reaches past that edge to hold the glyph, 0 without one.
    /// </summary>
    float TickTextKey(bool shown, Vector2 edge)
    {
        var slow = FrontRoomsInput.PathOf(FrontRoomsInput.Bind.PadSlow);
        if (slow != textPadPath)
        {
            textPadPath = slow;
            textPadTaken = FrontRoomsTouchControls.TerminalReads(slow);
            textKeyPrompt[0] = FrontRoomsPromptBar.Prompt.Paths(TextKeys, new[] { slow }, null);
        }
        if (shown)
        {
            var taken = controls.Mode == FrontRoomsTouchControls.InputMode.Gamepad && textPadTaken && FrontRoomsInspectTerminal.Owns;
            var there = controls.ExternalInput && !taken;
            // There from the chip's first frame, so the two fade in as one; on its own when the device in hand changes under it.
            if (textChipAlpha.Current < .01f) textKeyAlpha.Snap(there ? 1f : 0f);
            else textKeyAlpha.To(there ? 1f : 0f, Dur(there ? .18f : .12f), there ? Ease.OutCubic : Ease.InCubic);
        }
        var alpha = textKeyAlpha.Current;
        textKeyBar.Group.alpha = alpha;
        if (alpha <= .001f && textKeyAlpha.Target < .5f) return 0f;
        // Fading out for a finger it keeps the glyph it had: by touch the bar would draw the keys' T on its way out.
        if (textKeyAlpha.Target > .5f && controls.ExternalInput)
        {
            textKeyBar.Set(textKeyPrompt);
            textKeyBar.Tick();
        }
        var width = textKeyBar.Width;
        if (width <= 0f) return 0f;
        // Its left end and its band's foot on whole px, as the HUD's chip stands (FrontRoomsKeyHud.LayoutChipLine).
        var px = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        var at = textChipRoot.anchoredPosition;
        var half = textKeyBar.Root.sizeDelta.y * .5f;
        var left = Mathf.Round((at.x + edge.x - width) * px) / px - at.x;
        var foot = Mathf.Round((at.y + edge.y - half) * px) / px - at.y;
        textKeyBar.Root.anchoredPosition = new Vector2(left + width, foot + half);
        return (width + TextKeyPad) * alpha;
    }

    static bool SameWords(string[] a, string[] b)
    {
        if (ReferenceEquals(a, b)) return true;
        if (a == null || b == null || a.Length != b.Length) return false;
        for (var i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
        return true;
    }

    /// <summary>Lays the transcript out top-down as on the board (EX01): 16 pt padding, 12 pt between regions, 4 pt between lines (G9).
    /// Each text sits on its design line box (17/20, 11/14 on the phone). Unity's preferred height gives a first line its natural height
    /// and hangs it one ascent below the top, so the box is sized from the line count and raised by half the difference, as Figma
    /// centres a line.</summary>
    void BuildTranscript(string[] lines, bool glow, float width)
    {
        for (var i = panelContent.childCount - 1; i >= 0; i--) Destroy(panelContent.GetChild(i).gameObject);
        const float pad = 16f, rule = 2f, ruleGap = 6f;
        var inner = width - pad * 2f;
        var y = pad;
        var first = true;
        string lastHead = null;
        foreach (var raw in lines)
        {
            if (string.IsNullOrEmpty(raw)) continue;
            var head = raw[0] == '\u0002';
            var isGlow = raw[0] == '\u0001';
            if (isGlow && !glow) continue;
            var text = head || isGlow ? raw.Substring(1) : raw;
            // A region whose first printed line is its own head (IN CASE OF ALARM on the evacuation plan) says it once, as the head.
            if (!head && !isGlow && lastHead != null && string.Equals(text.Trim(), lastHead, System.StringComparison.OrdinalIgnoreCase)) { lastHead = null; continue; }
            lastHead = head ? text.Trim() : null;
            if (head && !first) y += 12f - 4f;
            var indent = isGlow ? rule + ruleGap : 0f;
            var size = head ? HeadSize : LineSize;
            var pitch = head ? HeadPitch : LinePitch;
            var natural = size * (head ? PlexLineEm : SerifLineEm);
            var t = Txt(head ? "head" : isGlow ? "glow line" : "line", panelContent, head ? text.ToUpperInvariant() : text, head ? plex : serif, size,
                isGlow ? Phosphor : Paper, TextAnchor.UpperLeft, new Vector2(inner - indent, 0f));
            t.horizontalOverflow = HorizontalWrapMode.Wrap;
            t.lineSpacing = pitch / natural;
            var rt = t.rectTransform;
            rt.anchorMin = rt.anchorMax = rt.pivot = new Vector2(0f, 1f);
            rt.sizeDelta = new Vector2(inner - indent, 0f);
            _ = t.preferredHeight; // lays the text out at this width, so the layout generator holds its line count
            var h = Mathf.Max(1, t.cachedTextGeneratorForLayout.lineCount) * pitch;
            rt.sizeDelta = new Vector2(inner - indent, h);
            rt.anchoredPosition = new Vector2(pad + indent, -y + (natural - pitch) * .5f);
            if (isGlow)
            {
                var bar = Img("glow rule", panelContent, new Vector2(rule, h), Phosphor);
                bar.sprite = FrontRoomsTouchSprites.Solid();
                var br = bar.rectTransform;
                br.anchorMin = br.anchorMax = br.pivot = new Vector2(0f, 1f);
                br.anchoredPosition = new Vector2(pad, -y);
            }
            y += h + 4f;
            first = false;
        }
        panelContentHeight = y - 4f + pad;
    }

    void BuildUse(Transform parent)
    {
        useRoot = Node("USE", parent, Vector2.zero);
        useGroup = useRoot.gameObject.AddComponent<CanvasGroup>();
        holdTrack = Img("hold track", useRoot, Vector2.zero, Paper);
        holdArc = Img("hold progress", useRoot, Vector2.zero, Accent);
        holdArc.type = Image.Type.Filled;
        holdArc.fillMethod = Image.FillMethod.Radial360;
        holdArc.fillOrigin = (int)Image.Origin360.Top;
        holdArc.fillClockwise = true;
        useDisc = Img("button", useRoot, Vector2.zero, Media);
        usePressed = Img("pressed fill", useRoot, Vector2.zero, Accent);
        useRing = Img("keycap ring", useRoot, Vector2.zero, Paper);
        useTextA = Txt("verb A", useRoot, string.Empty, bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(80f, 22f));
        useTextB = Txt("verb B", useRoot, string.Empty, bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(80f, 22f));
        useLabelA = useTextA.rectTransform;
        useLabelB = useTextB.rectTransform;
        useGroup.alpha = 0f;
    }

    void BuildPause(Transform parent)
    {
        pauseRoot = Node("Pause", parent, new Vector2(32f, 32f));
        pauseGroup = pauseRoot.gameObject.AddComponent<CanvasGroup>();
        outsideInspect.Snap(1f);
        pauseKeycapFill = Img("keycap fill", pauseRoot, new Vector2(32f, 32f), Media);
        pauseKeycapFill.type = Image.Type.Sliced;
        pauseKeycapLine = Img("keycap line", pauseRoot, new Vector2(32f, 32f), Paper);
        pauseKeycapLine.type = Image.Type.Sliced;
        var bar1 = Img("bar", pauseRoot, new Vector2(3f, 12f), Paper);
        bar1.rectTransform.anchoredPosition = new Vector2(-4f, 0f);
        var bar2 = Img("bar", pauseRoot, new Vector2(3f, 12f), Paper);
        bar2.rectTransform.anchoredPosition = new Vector2(4f, 0f);
        bar1.sprite = bar2.sprite = FrontRoomsTouchSprites.Solid();
    }

    void BuildSprintToggle(Transform parent)
    {
        sprintToggleRoot = Node("Sprint toggle", parent, Vector2.zero);
        sprintToggleGroup = sprintToggleRoot.gameObject.AddComponent<CanvasGroup>();
        sprintToggleDisc = Img("button", sprintToggleRoot, Vector2.zero, Media);
        sprintToggleRing = Img("ring", sprintToggleRoot, Vector2.zero, Paper);
        sprintToggleText = Txt("label", sprintToggleRoot, "RUN", bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(60f, 22f));
    }

    /// <summary>L2, the edge mark (A78, GESTURE_SPEC section 16): the birth line, the groove (slot and core), the inward chevron and the
    /// word PHONE, all from its root at the view's right edge on the mark's row.</summary>
    void BuildEdgeMark(Transform parent)
    {
        markRoot = Node("Edge mark", parent, Vector2.zero);
        markGroup = markRoot.gameObject.AddComponent<CanvasGroup>();
        markGroup.alpha = 0f;
        markFlash = Img("birth line", markRoot, new Vector2(3f, 44f), Accent);
        markFlash.type = Image.Type.Sliced;
        markGroove = Node("groove", markRoot, Vector2.zero, false);
        markSlot = Img("slot", markGroove, new Vector2(5f, 44f), Media);
        markSlot.type = Image.Type.Sliced;
        markCore = Img("core", markGroove, new Vector2(2f, 36f), Paper);
        markCore.type = Image.Type.Sliced;
        // The inward chevron "‹": its tip toward the screen's middle, its arms back toward the edge (no keyline: a mark at the edge).
        markChevronNode = Chevron("chevron", markRoot, false, markChevron, 0, 1f, false);
        markChevronNode.anchoredPosition = new Vector2(-MarkChevronIn, 0f);
        // Beat B's trail: three left chevrons at 1.25 x, keylined, out of the resting one (shown only while the guide draws).
        for (var i = 0; i < 3; i++)
        {
            markTrail[i] = Chevron("trail", markRoot, false, markTrailArms, i * 2);
            markTrail[i].gameObject.SetActive(false);
        }
        for (var i = 0; i < markTrailArms.Length; i++) markTrailLines[i] = markTrailArms[i].GetComponent<Outline>();
        markWord = Txt("word", markRoot, "PHONE", bayon, 17, Paper, TextAnchor.MiddleRight, new Vector2(160f, 22f));
        Keyline(markWord, FrontRoomsHudStyle.KeylineDistance);
        markRoot.gameObject.SetActive(false);
    }

    /// <summary>L3, PUT AWAY (A78, GESTURE_SPEC section 16; its place since 2026-12-11 the first-take guide's, 游戏视觉's design 17.5
    /// and 17.12): the word right-aligned 8 pt left of the raised phone's shell, its caps on L2's row, keylined as the HUD's words;
    /// three right chevrons at 1.25 x on the left plastic from 4 pt inside the shell, each drawn in two clips, one on the left plastic
    /// (to the lit panel's left edge) and one on the right (from the panel's right edge to the screen's), so beat A's run passes under
    /// the panel (a RectMask2D clip, H15) and comes out past it.</summary>
    void BuildAsideCue(Transform parent)
    {
        cueRoot = Node("PUT AWAY cue", parent, Vector2.zero);
        cueGroup = cueRoot.gameObject.AddComponent<CanvasGroup>();
        cueGroup.alpha = 0f;
        cueClipLeft = CueClip("left plastic");
        cueClipRight = CueClip("right plastic");
        for (var i = 0; i < 3; i++)
        {
            cueTrioLeft[i] = Chevron("chevron", cueClipLeft, true, cueArms, i * 2);
            cueTrioRight[i] = Chevron("chevron", cueClipRight, true, cueArms, 6 + i * 2);
        }
        cueWord = Txt("word", cueRoot, "PUT AWAY", bayon, 17, Paper, TextAnchor.MiddleRight, new Vector2(240f, 22f));
        Keyline(cueWord, FrontRoomsHudStyle.KeylineDistance);
        cueRoot.gameObject.SetActive(false);
    }

    /// <summary>One of L3's clips: its left edge and its middle at its place (set each frame), CueClipHeight tall.</summary>
    RectTransform CueClip(string name)
    {
        var rt = Node(name, cueRoot, new Vector2(0f, CueClipHeight));
        rt.pivot = new Vector2(0f, .5f);
        rt.gameObject.AddComponent<RectMask2D>();
        return rt;
    }

    /// <summary>A78's chevron as a node of two round-capped arms (2 pt strokes, 50 degrees each side of the tip), anchored at its
    /// parent's left middle, pointing right (L3: where the phone goes) or left (L2: in from the edge), at <paramref name="size"/>
    /// (the guide's 1.25 x by default) with the HUD keyline kept at 1 unit. Its arms go into <paramref name="arms"/> from
    /// <paramref name="at"/>; their sprites are ApplyGeometry's.</summary>
    RectTransform Chevron(string name, Transform parent, bool right, Image[] arms, int at, float size = FrontRoomsPhoneGuide.Size, bool keyline = true)
    {
        var node = Node(name, parent, Vector2.zero);
        node.anchorMin = node.anchorMax = new Vector2(0f, .5f);
        node.localScale = Vector3.one * size;
        for (var i = 0; i < 2; i++)
        {
            var upper = i == 0;
            var arm = Img("arm", node, new Vector2(ChevronArm + 2f, 2f), Paper);
            arm.type = Image.Type.Sliced;
            if (keyline) Keyline(arm, FrontRoomsHudStyle.KeylineDistance / size);
            arm.rectTransform.anchoredPosition = new Vector2(0f, upper ? 2.5f : -2.5f);
            arm.rectTransform.localEulerAngles = new Vector3(0f, 0f, (upper == right ? -1f : 1f) * ChevronTurn);
            arms[at + i] = arm;
        }
        return node;
    }

    void ApplyGeometry(FrontRoomsTouchLayout L)
    {
        var k = L.Scale;
        foreach (var s in new[] { ghost, live })
        {
            var d = L.StickRadius * 2f;
            s.BaseDisc.sprite = FrontRoomsTouchSprites.Disc(d);
            s.BaseDisc.rectTransform.sizeDelta = new Vector2(d, d);
            s.BaseRing.sprite = FrontRoomsTouchSprites.Ring(d, 2f);
            s.BaseRing.rectTransform.sizeDelta = new Vector2(d, d);
            var sr = L.SlowRadius * 2f;
            PlaceArc(s.SlowRingDashed, FrontRoomsTouchSprites.Arc(sr, 1.5f, 180f, 4f, 4f));
            s.SlowRingLit.sprite = FrontRoomsTouchSprites.Ring(sr, 1.5f);
            s.SlowRingLit.rectTransform.sizeDelta = new Vector2(sr, sr);
            var rl = L.RunLineRadius * 2f;
            PlaceArc(s.RunLineDashed, FrontRoomsTouchSprites.Arc(rl, 2f, FrontRoomsTouchControls.RunHalfAngle, 6f, 6f));
            PlaceArc(s.RunLineLit, FrontRoomsTouchSprites.Arc(rl, 3.5f, FrontRoomsTouchControls.RunHalfAngle, 0f, 0f));
            var td = L.ThumbRadius * 2f;
            s.ThumbDisc.sprite = FrontRoomsTouchSprites.Disc(td);
            s.Thumb.sizeDelta = new Vector2(td, td);
            var kl = FrontRoomsHudStyle.KeylineDistance * k;
            s.LabelKeyline.effectDistance = new Vector2(kl, -kl);
        }
        var ud = L.UseRadius * 2f;
        useDisc.sprite = usePressed.sprite = FrontRoomsTouchSprites.Disc(ud);
        useDisc.rectTransform.sizeDelta = usePressed.rectTransform.sizeDelta = new Vector2(ud, ud);
        useRing.sprite = FrontRoomsTouchSprites.Ring(ud, UseRingWidth);
        useRing.rectTransform.sizeDelta = new Vector2(ud, ud);
        var hr = (L.HoldRingRadius + 1.75f) * 2f;
        holdTrack.sprite = FrontRoomsTouchSprites.Ring(hr, 3f);
        holdArc.sprite = FrontRoomsTouchSprites.Ring(hr, 3.5f);
        holdTrack.rectTransform.sizeDelta = holdArc.rectTransform.sizeDelta = new Vector2(hr, hr);
        pauseKeycapFill.sprite = FrontRoomsTouchSprites.RoundRect(4f, 0f);
        pauseKeycapLine.sprite = FrontRoomsTouchSprites.RoundRect(4f, 2f);
        phoneChipFill.sprite = FrontRoomsTouchSprites.RoundRect(PhoneChipHeight * .5f, 0f);
        phoneChipRing.sprite = FrontRoomsTouchSprites.RoundRect(PhoneChipHeight * .5f, 1.5f);
        var sb = L.SprintButtonRadius * 2f;
        sprintToggleDisc.sprite = FrontRoomsTouchSprites.Disc(sb);
        sprintToggleRing.sprite = FrontRoomsTouchSprites.Ring(sb, 2f);
        sprintToggleDisc.rectTransform.sizeDelta = sprintToggleRing.rectTransform.sizeDelta = new Vector2(sb, sb);
        // A78's cues: rounded ends at the device's density (the slot's 2.5 pt, the core's 1 pt, the birth line's 1.5).
        markSlot.sprite = FrontRoomsTouchSprites.RoundRect(2.5f, 0f);
        markCore.sprite = FrontRoomsTouchSprites.RoundRect(1f, 0f);
        markFlash.sprite = FrontRoomsTouchSprites.RoundRect(1.5f, 0f);
        // H8 (技术美术 2026-12-11, iOS's 1-sample screen): the chevrons' turned arms are 2 pt capsules whose edges are their texture's
        // (FrontRoomsTouchSprites.Stroke), each on a quad grown by its clear margin round the same centre and turn, so an arm reads at
        // 1 sample as at 4. Until then each was RoundRect(1, 0) filling its 2 pt quad, its long edges the quad's own.
        var armStroke = FrontRoomsTouchSprites.Stroke(2f, true);
        var armQuad = FrontRoomsTouchSprites.StrokeQuad(armStroke, ChevronArm + 2f);
        foreach (var arm in markChevron) { arm.sprite = armStroke; arm.rectTransform.sizeDelta = armQuad; }
        foreach (var arm in markTrailArms) { arm.sprite = armStroke; arm.rectTransform.sizeDelta = armQuad; }
        foreach (var arm in cueArms) { arm.sprite = armStroke; arm.rectTransform.sizeDelta = armQuad; }
        traceStroke = FrontRoomsTouchSprites.Stroke(1.5f, false);
        frostBase.sprite = frostVeil.sprite = FrontRoomsTouchSprites.Solid();
        foreach (var fill in chipFills.Values) fill.sprite = FrontRoomsTouchSprites.Solid();
        ApplyMenuSprites();
    }

    // ============================================================= gameplay

    void TickControls(FrontRoomsTouchLayout L)
    {
        var playing = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Playing;
        var inspect = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Inspect;
        // A pad or a keyboard in use hides the stick, USE, RUN and pause (Red, 2026-10-29); a touch brings them back.
        var shown = (playing || inspect) && !controls.ExternalInput;
        TickControlsSwitch(L, shown);
        outsideInspect.To(inspect ? 0f : 1f, Dur(inspect ? .12f : .18f), inspect ? Ease.InCubic : Ease.OutCubic);
        // The phone up: RUN stays, since its tap puts the phone away (A79; it stepped away under A72 until then).
        // Pause at the right bleed (2026-12-11) hides while the phone covers its corner: it fades out as the phone starts to rise
        // (0.12 s, the close-up's ease) and back in once the phone is gone (0.18 s); its hit goes with it (PauseHidden).
        var pauseHidden = controls.PauseHidden;
        pauseShown.To(pauseHidden ? 0f : 1f, Dur(pauseHidden ? .12f : .18f), pauseHidden ? Ease.InCubic : Ease.OutCubic);
        pauseGroup.alpha = outsideInspect * pauseShown;
        sprintToggleGroup.alpha = outsideInspect;
        var opacity = Mathf.Clamp(FrontRoomsSettings.TouchOpacityPercent / 34f, .5f, 1.9f);

        TickStick(L, opacity);
        TickUse(L, opacity);

        // Pause keycap: at the right bleed again since 2026-12-11 (the left bleed from A91, 2026-12-06), giving way to a camera or a
        // rounded corner with a motion transition (the give-way is in L.PauseCenter, so the drawing eases to where the hit already
        // is). It never moves for the phone: where the phone's box would meet it, it fades instead (pauseShown above).
        var pauseGive = L.PauseCenter - L.PauseCenterBase;
        var controlsOff = controlsGroup.alpha < .01f;
        GiveWay(pauseGiveX, pauseGive.x, controlsOff);
        GiveWay(pauseGiveY, pauseGive.y, controlsOff);
        pauseRoot.anchoredPosition = L.PauseCenterBase + new Vector2(pauseGiveX, pauseGiveY);
        var pausePressed = controls.PressedButton == FrontRoomsTouchControls.Button.Pause;
        pausePress.To(pausePressed ? 1f : 0f, Dur(pausePressed ? .07f : .16f), pausePressed ? Ease.OutCubic : Ease.OutBackSoft);
        pauseRoot.localScale = Vector3.one * (Reduced ? 1f : Mathf.LerpUnclamped(1f, .9f, pausePress));
        pauseKeycapFill.color = WithAlpha(Color.Lerp(Media, Paper, pausePress * .35f), Mathf.Min(1f, (.35f + .35f * pausePress) * opacity));
        pauseKeycapLine.color = WithAlpha(Paper, Mathf.Min(1f, .9f * opacity));

        // RUN button (only when Settings › RUN is BUTTON).
        var showToggle = !controls.RunStickMode;
        sprintToggleRoot.gameObject.SetActive(showToggle);
        if (showToggle)
        {
            var sprintGive = L.SprintButtonCenter - L.SprintButtonCenterBase;
            GiveWay(sprintGiveX, sprintGive.x, controlsOff);
            GiveWay(sprintGiveY, sprintGive.y, controlsOff);
            sprintToggleRoot.anchoredPosition = L.SprintButtonCenterBase + new Vector2(sprintGiveX, sprintGiveY);
            toggleOn.To(controls.Running ? 1f : 0f, Dur(.12f), Ease.OutCubic);
            var toggleWinded = controls.Winded;
            // It carries a word, so its disc is solid whatever CONTROLS OPACITY says.
            sprintToggleDisc.color = Color.Lerp(CardColor, Accent, toggleOn);
            sprintToggleRing.color = WithAlpha(toggleWinded ? Muted : Color.Lerp(Paper, Accent, toggleOn), Mathf.Min(1f, (toggleWinded ? .4f : .8f) * opacity + toggleOn));
            sprintToggleText.color = toggleWinded ? Muted : Color.Lerp(Paper, Ink, toggleOn);
            var pressed = controls.PressedButton == FrontRoomsTouchControls.Button.SprintToggle;
            sprintToggleRoot.localScale = Vector3.one * (Reduced || !pressed ? 1f : .92f);
        }

        // A78's first-time cues (GESTURE_SPEC section 16): the edge mark while the phone is down, PUT AWAY on the raised phone.
        TickEdgeMark(L, opacity);
        TickAsideCue(L);
    }

    /// <summary>
    /// L2, the edge mark, each frame: shown in play with touch in hand while the band is live (the phone away, docked, or leaving
    /// after a set-aside) until two bring-backs from the band teach it, or always with PHONE BY TAP on; on the row
    /// FrontRoomsPhoneGesture.MarkRect gives (USE's row, under a centred island, or above USE's hit where PHONE would meet USE's
    /// disc: reviews C8, F12). It hands the touch layer its rect for its taps (review m3).
    /// </summary>
    void TickEdgeMark(FrontRoomsTouchLayout L, float opacity)
    {
        var now = FrontRoomsTouchMotion.Now;
        var playing = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Playing;
        // The first-take guide's beat B (FrontRoomsPhoneGuide): with touch in hand while the way back is unlearned; a take that
        // left the phone away deals it with no raise before, so it brings the mark too.
        var hold = FrontRoomsSettings.PhoneHoldToRaise;
        FrontRoomsPhoneGuide.Tick(hold);
        var gateB = !controls.ExternalInput && FrontRoomsTouchControls.PhoneCues && !FrontRoomsTouchControls.TaughtPhoneEdge;
        var dealtB = gateB && FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.BringBack && !FrontRoomsPhoneGuide.Halted;
        var teach = FrontRoomsTouchControls.PhoneCues && !FrontRoomsTouchControls.TaughtPhoneEdge && (markCame || dealtB);
        var want = playing && !controls.ExternalInput && controls.BandLive && (teach || FrontRoomsSettings.TouchPhoneByTap);
        // In over 0.15 s under Reduce Motion (no birth line), with the birth's 0.14 s otherwise; out in 0.10 s.
        markShown.To(want ? 1f : 0f, Dur(want ? (Reduced ? MarkReducedIn : SlotIn) : SlotOut), want ? Ease.OutCubic : Ease.InCubic);
        // A bring-back moving the phone in fades the mark out (0.10 s); a spring-back brings it back (review m1).
        var coming = controls.BringBackDriving;
        markComing.To(coming ? 0f : 1f, Dur(.10f), coming ? Ease.InCubic : Ease.OutCubic);
        var visible = want || markShown.Current > .001f;
        if (markRoot.gameObject.activeSelf != visible) markRoot.gameObject.SetActive(visible);
        // The row is judged on PHONE as drawn here, in the language's word (GESTURE_SPEC 16's L2: 4 pt clear of USE's disc).
        controls.EdgeMarkWordWidth = markWord.preferredWidth;
        var y = controls.MarkPlace.center.y;
        var reach = Mathf.Max(44f, MarkWordIn + markWord.preferredWidth + 4f);
        controls.EdgeMarkShown = want;
        controls.EdgeMarkRect = Rect.MinMaxRect(L.Frame.x - reach, y - 26f, L.Frame.x, y + 26f);
        if (!visible) return;
        markGroup.alpha = markShown * markComing;
        markRoot.anchoredPosition = new Vector2(L.Frame.x, y);

        // A finger held in the band lights the core: .95, 56 pt (from .55, 36 pt).
        var lit = controls.BandTouched;
        markLit.To(lit ? 1f : 0f, Dur(lit ? .08f : .16f), Ease.OutCubic);
        // A tap on the mark: the groove nudges 4 pt inward and back over 0.3 s (none under Reduce Motion), PHONE for 2 s.
        if (controls.MarkTappedAt != markTapSeen)
        {
            markTapSeen = controls.MarkTappedAt;
            markWordUntil = Mathf.Max(markWordUntil, now + MarkTapWordSeconds);
            if (!Reduced) markNudge.Restart(0f, 1f, MarkNudgeSeconds, Ease.Linear);
        }
        var nudge = Reduced ? 0f : MarkNudgePoints * Mathf.Sin(Mathf.Clamp01(markNudge.Current) * Mathf.PI);
        // Born where the phone left: an ACCENT line the glass's height at the edge, shrinking into the groove over 0.4 s and
        // turning paper as the groove comes up under it (VISUAL_STANDARD 1.2: motion grows from what is on screen).
        var t = (now - markBornAt) / MarkBirthSeconds;
        var birth = !Reduced && t >= 0f && t < 1f && markBornGlass.height > 1f;
        var e = birth ? FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, t) : 1f;
        markFlash.gameObject.SetActive(birth);
        if (birth)
        {
            var rt = markFlash.rectTransform;
            rt.anchoredPosition = new Vector2(-MarkGrooveIn, Mathf.Lerp(markBornGlass.center.y - y, 0f, e));
            rt.sizeDelta = new Vector2(Mathf.Lerp(3f, 2f, e), Mathf.Lerp(markBornGlass.height, 44f, e));
            markFlash.color = WithAlpha(Color.Lerp(Accent, Paper, e), Mathf.Lerp(.85f, Mathf.Min(1f, .55f * opacity), e));
        }

        var light = markLit.Current;
        markGroove.anchoredPosition = new Vector2(-MarkGrooveIn - nudge, 0f);
        var core = 36f + 20f * light;
        markSlot.rectTransform.sizeDelta = new Vector2(5f, core + 8f);
        markCore.rectTransform.sizeDelta = new Vector2(2f, core);
        markSlot.color = WithAlpha(Media, Mathf.Min(1f, (.30f + .20f * light) * opacity) * e);
        markCore.color = WithAlpha(Paper, Mathf.Min(1f, (.55f + .40f * light) * opacity) * e);
        var chevron = WithAlpha(Paper, Mathf.Min(1f, (.55f + .40f * light) * opacity));

        // Beat B: a trail of three out of the resting chevron along the row (游戏视觉 12-11 19:0x): the resting one hands its place to
        // the lead (the trail's first, its colour and size blending to the guide's 1.25 x paper as it leaves) and fades back in after
        // the trail; PHONE goes out once a period and stands in its still. The run keeps 4 pt off USE's disc (FrontRoomsPhoneGuide.RunB).
        var guide = dealtB && want && !coming && FrontRoomsPhoneGuide.Clock >= 0f;
        var restAlpha = 1f;
        var guideWord = true;
        if (guide)
        {
            FrontRoomsPhoneGuide.Draws(0);
            var run = FrontRoomsPhoneGuide.RunB(L.Frame.x, y, MarkChevronIn, L.UseCenter, L.UseRadius);
            FrontRoomsPhoneGuide.PoseB(FrontRoomsPhoneGuide.Clock, hold, Reduced, FrontRoomsSettings.ReduceFlashing, -MarkChevronIn, run,
                guideTrail, out restAlpha, out guideWord);
        }
        for (var i = 0; i < 3; i++)
        {
            var m = guideTrail[i];
            var on = guide && m.Alpha > .001f;
            if (markTrail[i].gameObject.activeSelf != on) markTrail[i].gameObject.SetActive(on);
            if (!on) continue;
            markTrail[i].anchoredPosition = new Vector2(m.X, 0f);
            markTrail[i].localScale = Vector3.one * m.Size;
            // The lead leaves at the resting chevron's look and is the guide's paper at 1.25 x by the end of its growth.
            var grown = Mathf.Clamp01((m.Size - 1f) / (FrontRoomsPhoneGuide.Size - 1f));
            var ink = m.Accent ? Accent : Color.Lerp(chevron, Paper, grown);
            var c = WithAlpha(ink, (m.Accent ? 1f : Mathf.Lerp(chevron.a, 1f, grown)) * m.Alpha);
            markTrailArms[i * 2].color = markTrailArms[i * 2 + 1].color = c;
            // Its keyline comes with its growth (平面视觉 12-11: the resting chevron has none, so a keyline at once would pop).
            var lineInk = FrontRoomsHudStyle.KeylineColor;
            var lineColor = new Color(lineInk.r, lineInk.g, lineInk.b, FrontRoomsHudStyle.OutlineTapAlpha * grown);
            markTrailLines[i * 2].effectColor = markTrailLines[i * 2 + 1].effectColor = lineColor;
        }
        var restChevron = WithAlpha(chevron, chevron.a * restAlpha);
        foreach (var arm in markChevron) arm.color = restChevron;

        // PHONE: X2's slot word, solid (a word on the control), its caps on the row, its right edge 23.5 pt in. Beat B takes it out
        // once a period (0.10 s) and brings it back with the still (0.14 s).
        var wordOn = guide ? guideWord : now < markWordUntil;
        markWordAlpha.To(wordOn ? 1f : 0f, Dur(wordOn ? SlotIn : SlotOut), wordOn ? Ease.OutCubic : Ease.InCubic);
        var caps = Caps(markWord);
        markWord.rectTransform.anchoredPosition = new Vector2(-MarkWordIn - 80f, -caps.y);
        markWord.color = WithAlpha(Paper, markWordAlpha);
    }

    /// <summary>
    /// L3, PUT AWAY, each frame: 0.3 s after the raised phone stands up (N30's wait), in play with touch in hand, until the first
    /// set-aside by touch or 60 s shown in all; it fades as a push starts (0.10 s) and arrives as X2's words do (0.14 s, a 6 pt rise;
    /// the fade alone under Reduce Motion); gone at once while the phone is not live. On L2's row since 2026-12-11 (design 17.5): the
    /// word right-aligned 8 pt left of the shell (FrontRoomsPhoneBody.ShellRect), the trio at rest on the left plastic. When the take
    /// deals the guide's beat A (FrontRoomsPhoneGuide) it runs 17.6's periods instead: the trio under the lit panel
    /// (FrontRoomsPhoneBody.PanelRect) and out past the screen's edge, the lead in accent as it comes out; a push ends it. It hands
    /// the touch layer its rect, where a push after a rest counts as on the glass (review C5): the shell's edge to the screen's edge,
    /// the row +- 21.
    /// </summary>
    void TickAsideCue(FrontRoomsTouchLayout L)
    {
        var now = FrontRoomsTouchMotion.Now;
        var playing = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Playing;
        var up = playing && FrontRoomsPhone.Live && FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up;
        if (!up) cueUpSince = -1f;
        else if (cueUpSince < 0f) cueUpSince = now;
        var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        var shellPx = FrontRoomsTouchControls.PhoneShellPx();
        var panelPx = FrontRoomsTouchControls.PhonePanelPx();
        var placed = shellPx.width > 0f && panelPx.width > 0f;
        var moving = FrontRoomsPhone.LiftAside && FrontRoomsPhone.Lift < 1f;
        FrontRoomsPhoneGuide.Tick(FrontRoomsSettings.PhoneHoldToRaise);
        var gate = !controls.ExternalInput && FrontRoomsTouchControls.PhoneCues && !FrontRoomsTouchControls.TaughtPhoneAside;
        var dealt = gate && FrontRoomsPhoneGuide.Current == FrontRoomsPhoneGuide.Beat.PutAway && !FrontRoomsPhoneGuide.Halted;
        var ready = dealt ? FrontRoomsPhoneGuide.Clock >= 0f && !FrontRoomsPhoneGuide.Pushing : now - cueUpSince >= CueWait;
        var want = up && placed && ready && gate && !controls.SetAsideDriving && !moving;
        if (!FrontRoomsPhone.Live) cueAlpha.Snap(0f);
        else cueAlpha.To(want ? 1f : 0f, Dur(want ? SlotIn : .10f), want ? Ease.OutCubic : Ease.InCubic);
        controls.AsideCueShown = want;
        if (want && cueAlpha.Current > .5f)
        {
            FrontRoomsTouchControls.AsideCueShownFor += FrontRoomsTouchMotion.Delta;
            if (FrontRoomsTouchControls.AsideCueShownFor >= CueRetireSeconds) FrontRoomsTouchControls.SetPhoneTaught(false, true);
        }
        var visible = want || cueAlpha.Current > .001f;
        if (cueRoot.gameObject.activeSelf != visible) cueRoot.gameObject.SetActive(visible);
        if (!visible || !placed) return;
        if (dealt) FrontRoomsPhoneGuide.Draws(0);

        var shell = new Rect(shellPx.x / scale, shellPx.y / scale, shellPx.width / scale, shellPx.height / scale);
        var panel = new Rect(panelPx.x / scale, panelPx.y / scale, panelPx.width / scale, panelPx.height / scale);
        var row = controls.MarkPlace.center.y;
        var track = new FrontRoomsPhoneGuide.TrackA
        {
            TrioLeft = shell.xMin + FrontRoomsPhoneGuide.ShellClip, PanelLeft = panel.xMin, PanelRight = panel.xMax, ScreenRight = L.Frame.x,
            Across = GuideAcross
        };
        float wordAlpha, wordDrop;
        if (dealt) FrontRoomsPhoneGuide.PoseA(FrontRoomsPhoneGuide.Clock, track, Reduced, FrontRoomsSettings.ReduceFlashing, out wordAlpha, out wordDrop, guideTrio);
        else
        {
            // L3 as always: the word and the trio at rest, the word's 6 pt rise with its arrival.
            wordAlpha = 1f;
            wordDrop = Reduced ? 0f : 6f * (1f - cueAlpha.Current);
            for (var j = 0; j < 3; j++) guideTrio[j] = new FrontRoomsPhoneGuide.Mark { X = FrontRoomsPhoneGuide.RestX(track, j), Alpha = 1f, Size = FrontRoomsPhoneGuide.Size };
        }
        cueGroup.alpha = cueAlpha;
        cueRoot.anchoredPosition = new Vector2(0f, row);

        // The clips: the left plastic from 4 pt inside the shell to the lit panel's left edge, the right plastic from its right edge to
        // the screen's (ACROSS: one clip from the shell to the screen's edge, over the glass).
        var leftEnd = GuideAcross ? L.Frame.x : panel.xMin;
        cueClipLeft.anchoredPosition = new Vector2(track.TrioLeft, 0f);
        cueClipLeft.sizeDelta = new Vector2(Mathf.Max(0f, leftEnd - track.TrioLeft), CueClipHeight);
        var rightShown = !GuideAcross;
        if (cueClipRight.gameObject.activeSelf != rightShown) cueClipRight.gameObject.SetActive(rightShown);
        cueClipRight.anchoredPosition = new Vector2(panel.xMax, 0f);
        cueClipRight.sizeDelta = new Vector2(Mathf.Max(0f, L.Frame.x - panel.xMax), CueClipHeight);
        for (var j = 0; j < 3; j++)
        {
            var m = guideTrio[j];
            var c = WithAlpha(m.Accent ? Accent : Paper, m.Alpha);
            cueArms[j * 2].color = cueArms[j * 2 + 1].color = c;
            cueArms[6 + j * 2].color = cueArms[6 + j * 2 + 1].color = c;
            cueTrioLeft[j].anchoredPosition = new Vector2(m.X - track.TrioLeft, 0f);
            cueTrioRight[j].anchoredPosition = new Vector2(m.X - panel.xMax, 0f);
        }

        // PUT AWAY: right-aligned 8 pt left of the shell, its caps on the row (X2's slot word, keylined).
        var caps = Caps(cueWord);
        var wordRight = shell.xMin - FrontRoomsPhoneGuide.WordGap;
        cueWord.rectTransform.anchoredPosition = new Vector2(wordRight - caps.x - caps.z * .5f, -caps.y - wordDrop);
        cueWord.color = WithAlpha(Paper, wordAlpha);
        controls.AsideCueRect = Rect.MinMaxRect(shell.xMin, row - CueRectHalf, L.Frame.x, row + CueRectHalf);
    }

    // A89: one card for the whole layer. In: from hidden it starts at 0.04 s, x = 2.34 % of the frame x (1 - OutQuart(u / 0.14)),
    // alpha OutCubic(u / 0.10); caught mid-exit it turns round from where it is. Out: x0 + 1.75 % of the frame over 0.05 s, alpha
    // a0 (1 - u / 0.05)^2.5. Reduce Motion: no movement, in OutCubic((t - 0.02) / 0.10), out over 0.06 s. Switch clock: the press
    // frame draws t = min(dt, 1/60 s), as the settings sheets do. Hit tests read the layout, never this layer, so input is unaffected.
    void TickControlsSwitch(FrontRoomsTouchLayout L, bool shown)
    {
        var now = FrontRoomsTouchMotion.Now;
        if (shown != controlsShownWas)
        {
            controlsShownWas = shown;
            controlsSwitchAt = now - Mathf.Min(Time.unscaledDeltaTime, 1f / 60f);
            controlsA0 = controlsGroup.alpha;
            controlsX0 = controlsX;
        }
        float a, x;
        if (controlsSwitchAt < 0f) { a = shown ? 1f : 0f; x = 0f; }
        else
        {
            var t = now - controlsSwitchAt;
            var w = Mathf.Max(1f, L.Frame.x);
            if (Reduced)
            {
                x = 0f;
                a = shown ? controlsA0 + (1f - controlsA0) * OutCubic01((t - .02f) / .10f) : controlsA0 * (1f - Mathf.Clamp01(t / .06f));
            }
            else if (shown)
            {
                var fresh = controlsA0 <= .003f;
                var delay = fresh ? .04f : 0f;
                var xs = fresh ? .0234f * w : controlsX0;
                var p = Mathf.Clamp01((t - delay) / .14f);
                x = xs * Mathf.Pow(1f - p, 4f);
                a = controlsA0 + (1f - controlsA0) * OutCubic01((t - delay) / .10f);
            }
            else
            {
                var u = Mathf.Clamp01(t / .05f);
                x = controlsX0 + .0175f * w * u;
                a = controlsA0 * Mathf.Pow(1f - u, 2.5f);
            }
        }
        controlsX = x;
        controlsGroup.alpha = a;
        if (controlsRoot != null) controlsRoot.anchoredPosition = new Vector2(x, 0f);
    }

    static float OutCubic01(float p)
    {
        p = Mathf.Clamp01(p);
        var q = 1f - p;
        return 1f - q * q * q;
    }

    void TickStick(FrontRoomsTouchLayout L, float opacity)
    {
        var touched = controls.StickTouched;
        var running = controls.Running;
        var winded = controls.Winded;

        if (touched != wasTouched)
        {
            if (touched)
            {
                // The stick appears under the thumb; the resting ghost steps aside.
                liveAlpha.To(1f, Dur(.09f), Ease.OutCubic);
                if (!Reduced) liveScale.Restart(.88f, 1f, .14f, Ease.OutBackSoft);
                ghostAlpha.To(0f, Dur(.09f), Ease.OutCubic);
                thumbReturn.Snap(1f);
                DecideSlot(L);
            }
            else
            {
                // The thumb springs home while the stick fades; the ghost comes back to rest.
                releasedThumb = live.Thumb.anchoredPosition;
                thumbReturn.Restart(0f, 1f, Dur(.16f), Reduced ? Ease.OutCubic : Ease.OutBackSoft);
                liveAlpha.To(0f, Dur(.18f), Ease.InCubic);
                ghostAlpha.To(1f, Dur(.22f), Ease.OutCubic, Reduced ? 0f : .06f);
            }
            wasTouched = touched;
        }

        if (running != wasRunning)
        {
            if (running)
            {
                runTint.To(1f, Dur(.12f), Ease.OutCubic);
                // The click you feel, seen once: the thumb and the line pop as the thumb crosses.
                if (!Reduced) runPop.Restart(1f, 0f, .22f, Ease.OutCubic);
                // The first real stick crossing retires the RUN preview (a RUN-button run never does).
                if (touched && controls.RunStickMode && !FrontRoomsTouchControls.TaughtRun) FrontRoomsTouchControls.SetTaught(false, true);
            }
            else runTint.To(0f, Dur(.15f), Ease.InCubic);
            wasRunning = running;
        }

        if (winded != wasWinded)
        {
            windTint.To(winded ? 1f : 0f, Dur(.2f), Ease.OutCubic);
            wasWinded = winded;
        }

        var slow = touched && controls.CurrentGait == FrontRoomsGait.Slow;
        slowTint.To(slow ? 1f : 0f, Dur(slow ? .1f : .14f), Ease.OutCubic);

        // The resting ghost (floating stick) or the fixed stick at rest, giving way like the other controls.
        var restGive = L.StickRest - L.StickRestBase;
        GiveWay(restGiveX, restGive.x, controlsGroup.alpha < .01f);
        GiveWay(restGiveY, restGive.y, controlsGroup.alpha < .01f);
        ghost.Root.anchoredPosition = L.StickRestBase + new Vector2(restGiveX, restGiveY);
        ghost.Thumb.anchoredPosition = Vector2.zero;
        ghost.Group.alpha = ghostAlpha * outsideInspect;
        ApplyStickStyle(ghost, 0f, 0f, 0f, 0f, windTint, opacity, false);
        ghost.LabelText.text = string.Empty;

        // The live stick under the thumb.
        if (touched) lastOrigin = controls.StickOrigin;
        live.Root.anchoredPosition = lastOrigin - new Vector2(controlsX, 0f);
        live.Root.localScale = Vector3.one * liveScale;
        live.Group.alpha = liveAlpha * outsideInspect;
        var thumb = touched ? controls.StickThumb - controls.StickOrigin : Vector2.LerpUnclamped(releasedThumb, Vector2.zero, thumbReturn);
        live.Thumb.anchoredPosition = thumb;
        live.Thumb.localScale = Vector3.one * (1f + .15f * runPop);
        live.RunLine.localScale = Vector3.one * (1f + .04f * runPop);
        TickSlot(L, touched, running, winded, thumb);
        ApplyStickStyle(live, 1f, runTint, controls.RunReach, slowTint, windTint, opacity, controls.RunStickMode);
    }

    // ------------------------------------------------------ the slot words (X2)

    static string SlotText(SlotWord word) => FrontRoomsLanguage.T(SlotEnglish(word));

    static string SlotEnglish(SlotWord word)
    {
        switch (word)
        {
            case SlotWord.Winded: return "WINDED";
            case SlotWord.Run:
            case SlotWord.Preview: return "RUN";
            case SlotWord.Slow: return FrontRooms3DGame.BodyDoorsActive ? "SLOW · QUIET STEPS" : "SLOW · UNHEARD";
            default: return string.Empty;
        }
    }

    /// <summary>
    /// Where each word may draw for this touch (X2 §3.3), decided once at touch-down: above the thumb when the
    /// word's rectangle, swept over every thumb position it can show at (settled scale 1), clears the screen's edges
    /// and insets, the HUD's top band and captions, pause and, in BUTTON mode, the RUN button; else hung under the
    /// ring; else hidden for this touch. The x is never clamped.
    /// </summary>
    void DecideSlot(FrontRoomsTouchLayout L)
    {
        slotTeachSlow = !FrontRoomsTouchControls.TaughtSlow;
        slotTeachRun = controls.RunStickMode && !FrontRoomsTouchControls.TaughtRun;
        slotKeepOut.Clear();
        controls.Host?.HudKeepOut(slotKeepOut);
        var pause = L.PauseCenter;
        var hit = L.PauseHitSize;
        slotKeepOut.Add(new Rect(pause.x - hit * .5f, pause.y - hit * .5f, hit, hit));
        // A word never draws over a camera (12 pt clear, like everything that gives way to one).
        foreach (var cut in FrontRoomsHandheld.Shape.Cutouts) slotKeepOut.Add(new Rect(cut.xMin - 12f, cut.yMin - 12f, cut.width + 24f, cut.height + 24f));
        var origin = controls.StickOrigin;
        var s = L.Scale;
        var ahead = FrontRoomsTouchControls.RunHalfAngle * Mathf.Deg2Rad;
        for (var w = SlotWord.Slow; w <= SlotWord.Winded; w++)
        {
            if ((w == SlotWord.Run || w == SlotWord.Preview) && !controls.RunStickMode) { slotPlaces[(int)w] = SlotPlace.Hidden; continue; }
            // The thumb positions this word shows at, from the stick's centre.
            Rect reach;
            if (w == SlotWord.Slow) reach = Rect.MinMaxRect(-38f * s, -38f * s, 38f * s, 38f * s);
            else if (w == SlotWord.Preview) reach = Rect.MinMaxRect(-88f * s * Mathf.Sin(ahead), 60f * s * Mathf.Cos(ahead), 88f * s * Mathf.Sin(ahead), 88f * s);
            else if (w == SlotWord.Run) reach = Rect.MinMaxRect(-88f * s, 0f, 88f * s, 88f * s);
            else reach = Rect.MinMaxRect(-60f * s, -60f * s, 60f * s, 60f * s);
            var half = SlotHalfSize(w, L);
            var lift = 33f * s + 14f;
            var above = Rect.MinMaxRect(origin.x + reach.xMin - half.x, origin.y + lift + reach.yMin - half.y,
                origin.x + reach.xMax + half.x, origin.y + lift + reach.yMax + half.y);
            // Under the ring: the cap top at origin − 60·Scale − 14, the keyline round it.
            var top = origin.y - 60f * s - 14f + (half.y - 17f * BayonCapHeightEm * .5f);
            var below = Rect.MinMaxRect(origin.x - half.x, top - 2f * half.y, origin.x + half.x, top);
            slotPlaces[(int)w] = SlotClear(above, L) ? SlotPlace.Above : SlotClear(below, L) ? SlotPlace.Below : SlotPlace.Hidden;
        }
    }

    /// <summary>Half the word's drawn size: Bayon 17's width and cap height, plus the keyline (× L.Scale) all round.</summary>
    Vector2 SlotHalfSize(SlotWord word, FrontRoomsTouchLayout L)
    {
        var t = live.LabelText;
        var width = t.cachedTextGeneratorForLayout.GetPreferredWidth(SlotText(word), t.GetGenerationSettings(Vector2.zero)) / Mathf.Max(.01f, t.pixelsPerUnit);
        var keyline = FrontRoomsHudStyle.KeylineDistance * L.Scale;
        return new Vector2(width * .5f + keyline, 17f * BayonCapHeightEm * .5f + keyline);
    }

    bool SlotClear(Rect r, FrontRoomsTouchLayout L)
    {
        var left = Mathf.Max(L.SafeLeft, L.EdgeGuard);
        var right = L.Frame.x - Mathf.Max(L.SafeRight, L.EdgeGuard);
        if (r.xMin < left || r.xMax > right || r.yMin < L.SafeBottom || r.yMax > L.Frame.y - L.SafeTop) return false;
        foreach (var k in slotKeepOut) if (k.Overlaps(r)) return false;
        if (!controls.RunStickMode)
        {
            // The RUN button's disc, at its hit radius.
            var c = L.SprintButtonCenter;
            var nearest = new Vector2(Mathf.Clamp(c.x, r.xMin, r.xMax), Mathf.Clamp(c.y, r.yMin, r.yMax));
            if ((nearest - c).sqrMagnitude < L.SprintButtonHitRadius * L.SprintButtonHitRadius) return false;
        }
        return true;
    }

    /// <summary>
    /// The slot's word this frame (X2 §3.3): WINDED, then the running RUN (STICK only), then the RUN preview and SLOW ·
    /// UNHEARD while they still teach. A higher word cuts in at once and fades in over 0.14 s; anything else waits for
    /// the current word to fade out (0.10 s) where it stands. The preview turns into the running RUN in place.
    /// </summary>
    void TickSlot(FrontRoomsTouchLayout L, bool touched, bool running, bool winded, Vector2 thumb)
    {
        var dt = Time.deltaTime;
        // SLOW · UNHEARD's dwell: in after 0.25 s of continuous Slow, out after 0.20 s without (walk starts pass Slow). The
        // slow the raised phone forces is not the inner ring's: it neither shows the word nor retires it (review 12-03).
        if (touched && controls.CurrentGait == FrontRoomsGait.Slow && !FrontRoomsPhone.Raised)
        {
            slotSlowOutFor = 0f;
            slotSlowFor += dt;
            if (slotSlowFor >= .25f) slotSlowDwelled = true;
        }
        else
        {
            slotSlowFor = 0f;
            slotSlowOutFor += dt;
            if (slotSlowOutFor >= .20f) slotSlowDwelled = false;
        }

        var want = SlotWord.None;
        if (touched)
        {
            if (winded) want = SlotWord.Winded;
            else if (running && controls.RunStickMode) want = SlotWord.Run;
            else if (slotTeachRun && !running && controls.RunReach > 0f) want = SlotWord.Preview;
            else if (slotTeachSlow && slotSlowDwelled) want = SlotWord.Slow;
            if (slotPlaces[(int)want] == SlotPlace.Hidden) want = SlotWord.None;
        }

        if (want != slotShown)
        {
            if (slotShown == SlotWord.Preview && want == SlotWord.Run && !slotLeaving) slotShown = SlotWord.Run;
            else if (want > slotShown)
            {
                slotShown = want;
                slotLeaving = false;
                labelAlpha.Snap(0f);
                labelAlpha.To(1f, Dur(SlotIn), Ease.OutCubic);
            }
            else
            {
                if (!slotLeaving)
                {
                    slotLeaving = true;
                    slotFrozen = live.Label.anchoredPosition;
                    labelAlpha.To(0f, Dur(SlotOut), Ease.InCubic);
                }
                if (labelAlpha.Current <= .001f)
                {
                    slotLeaving = false;
                    slotShown = want;
                    if (want != SlotWord.None) { labelAlpha.Snap(0f); labelAlpha.To(1f, Dur(SlotIn), Ease.OutCubic); }
                }
            }
        }
        else if (slotLeaving && want != SlotWord.None)
        {
            slotLeaving = false;
            labelAlpha.To(1f, Dur(SlotIn), Ease.OutCubic);
        }

        live.LabelText.text = SlotText(slotShown);
        // WINDED and the words that teach in paper; only the running RUN is yellow.
        live.LabelText.color = WithAlpha(slotShown == SlotWord.Run ? Accent : Paper, labelAlpha);
        Vector2 at;
        if (slotLeaving) at = slotFrozen;
        else if (slotPlaces[(int)slotShown] == SlotPlace.Below)
        {
            // Hung under the ring, out of the thumb's way; it does not follow the thumb.
            var caps = Caps(live.LabelText);
            at = new Vector2(0f, -60f * L.Scale - 14f - caps.w * .5f - caps.y);
        }
        else at = thumb + new Vector2(0f, 33f * L.Scale + 14f - (Reduced ? 0f : 6f * (1f - labelAlpha)));
        live.Label.anchoredPosition = at;

        // Retiring (X2 §3.4): the flag is set when met; the word leaves from the next touch.
        var host = controls.Host;
        var slowShowing = slotShown == SlotWord.Slow && !slotLeaving && labelAlpha.Current > .5f;
        if (slowShowing && host != null && host.RelayEverReleased && host.CreepCounts && !FrontRoomsPhone.Raised) slotCreepFor += dt;
        else slotCreepFor = 0f;
        if (slotCreepFor >= 1.5f && !FrontRoomsTouchControls.TaughtSlow) FrontRoomsTouchControls.SetTaught(true, true);
        if (slotShown == SlotWord.Preview && !slotLeaving) FrontRoomsTouchControls.PreviewShownFor += dt;
        if (FrontRoomsTouchControls.PreviewShownFor >= 4f && !FrontRoomsTouchControls.TaughtRun) FrontRoomsTouchControls.SetTaught(false, true);
    }

    /// <summary>
    /// The Figma stick states (Touch / Stick): rest (the ghost), slow (the inner ring lit), walk, run (yellow thumb
    /// past the yellow line) and winded (muted). The rings and lines are text-free ghosts, so CONTROLS OPACITY
    /// thins them; the running thumb and line are the state itself and stay solid.
    /// </summary>
    static void ApplyStickStyle(StickView s, float activeness, float run, float reach, float slow, float winded, float opacity, bool runLine)
    {
        var baseFill = Mathf.Lerp(.18f, .28f, activeness);
        var ring = Mathf.Lerp(.35f, .6f, activeness);
        var thumb = Mathf.Lerp(.30f, .9f, activeness);
        s.BaseDisc.color = WithAlpha(Media, Mathf.Min(1f, baseFill * opacity));
        s.BaseRing.color = WithAlpha(Paper, Mathf.Min(1f, ring * opacity));
        s.SlowRingDashed.color = WithAlpha(Paper, Mathf.Min(1f, .25f * activeness * (1f - slow) * (1f - run) * opacity));
        s.SlowRingLit.color = WithAlpha(Paper, Mathf.Min(1f, .6f * activeness * slow * opacity));
        var line = runLine ? activeness : 0f;
        var lineColor = Color.Lerp(Paper, Muted, winded);
        s.RunLineDashed.color = WithAlpha(lineColor, Mathf.Min(1f, Mathf.Lerp(.35f, .75f, reach * (1f - winded)) * line * (1f - run) * opacity));
        s.RunLineLit.color = WithAlpha(Accent, line * run);
        var thumbColor = Color.Lerp(Color.Lerp(Paper, Accent, run), Muted, winded);
        s.ThumbDisc.color = WithAlpha(thumbColor, Mathf.Min(1f, Mathf.Lerp(thumb, 1f, run) * Mathf.Lerp(1f, .85f, winded) * (run > .5f ? 1f : opacity)));
    }

    void TickUse(FrontRoomsTouchLayout L, float opacity)
    {
        var prompt = controls.CurrentUsePrompt;
        var state = controls.CurrentMenuState;
        // The phone up: no USE in the world (A72); BACK in its place while the phone offers one (the reader, a picked stamp).
        var phoneUp = state == FrontRoomsTouchControls.MenuState.Playing && FrontRoomsPhone.Raised;
        var phoneBack = controls.PhoneBackShown;
        var visible = (phoneBack || prompt.Visible && !phoneUp) && (state == FrontRoomsTouchControls.MenuState.Playing || state == FrontRoomsTouchControls.MenuState.Inspect);
        if (visible && useAlpha.Target < .5f)
        {
            useAlpha.To(1f, Dur(.16f), Ease.OutCubic);
            if (!Reduced) useScale.Restart(.86f, 1f, .2f, Ease.OutBack);
        }
        else if (!visible && useAlpha.Target > .5f)
        {
            useAlpha.To(0f, Dur(.12f), Ease.InCubic);
            if (!Reduced) useScale.To(.94f, .12f, Ease.InCubic);
        }
        // A broken door's answer (the map's Broken, for the door USE names): USE swings once round its top point, as
        // the leaf hangs from its hinge, the bottom inward. LOCKED shakes sideways instead (a rattle). Reduce Motion:
        // no swing; the press's ring flash and the knock say it.
        if (controls.BrokenTriedAt != brokenSwingSeen)
        {
            brokenSwingSeen = controls.BrokenTriedAt;
            if (!Reduced) brokenSwing.Restart(0f, 1f, FrontRoomsShotTimings.BrokenDoor.Duration, Ease.Linear);
        }
        var swing = Reduced ? 0f : -BrokenSwing(brokenSwing.Current);
        var hang = new Vector2(Mathf.Sin(swing * Mathf.Deg2Rad), 1f - Mathf.Cos(swing * Mathf.Deg2Rad)) * L.UseRadius;
        var useGive = controls.UseCenterNow - controls.UseCenterNowBase;
        GiveWay(useGiveX, useGive.x, controlsGroup.alpha < .01f);
        GiveWay(useGiveY, useGive.y, controlsGroup.alpha < .01f);
        useRoot.anchoredPosition = controls.UseCenterNowBase + new Vector2(useGiveX, useGiveY) + new Vector2(Reduced ? 0f : Shake(lockedShake.Current), 0f) + hang;
        useRoot.localRotation = Quaternion.Euler(0f, 0f, swing);
        // A camera takeover fades USE with the desktop HUD (关卡设计, 2026-10-08), except under a holding thumb:
        // the glass hold is a takeover too, and its ring is the hold's feedback. Visual only; presses still go to the rig.
        useTakeover.To(controls.UseHeld ? 0f : controls.Takeover, Dur(.12f), Ease.OutCubic);
        useGroup.alpha = useAlpha * (1f - useTakeover);

        var held = controls.UseHeld || phoneBack && controls.PressedButton == FrontRoomsTouchControls.Button.PhoneBack;
        if (held != wasUseHeld)
        {
            usePress.To(held ? 1f : 0f, Dur(held ? .07f : .14f), Ease.OutCubic);
            if (!Reduced) useScale.Restart(useScale.Current, held ? .92f : 1f, held ? .07f : .18f, held ? Ease.OutCubic : Ease.OutBack);
            if (held && !phoneBack && prompt.Kind == FrontRoomsTouchControls.UseKind.Locked && !Reduced) lockedShake.Restart(0f, 1f, .24f, Ease.Linear);
            wasUseHeld = held;
        }
        useRoot.localScale = Vector3.one * (Reduced ? 1f : useScale.Current);

        var label = phoneBack ? FrontRoomsLanguage.T("BACK") : UseVerb(prompt);
        if (visible && label != useLabelShown)
        {
            // The verb changes by crossfade (OPEN ↔ SHUT) instead of a jump.
            if (string.IsNullOrEmpty(useLabelShown) || useAlpha.Current < .05f)
            {
                (useLabelOnA ? useTextA : useTextB).text = label;
                labelSwap.Snap(1f);
            }
            else
            {
                useLabelOnA = !useLabelOnA;
                (useLabelOnA ? useTextA : useTextB).text = label;
                labelSwap.Restart(0f, 1f, Dur(.12f), Ease.OutCubic);
            }
            useLabelShown = label;
        }
        FitUseVerb(useTextA, useFitA, L.UseRadius, L.Scale);
        FitUseVerb(useTextB, useFitB, L.UseRadius, L.Scale);
        // LOCKED and BROKEN are refusals: the verb in muted ink, and a press says no instead of "go".
        var refused = !phoneBack && (prompt.Kind == FrontRoomsTouchControls.UseKind.Locked || prompt.Kind == FrontRoomsTouchControls.UseKind.Broken || prompt.Locked);
        var press = usePress.Current;
        var textColor = refused ? Muted : Color.Lerp(Paper, Ink, press);
        var current = useLabelOnA ? useTextA : useTextB;
        var previous = useLabelOnA ? useTextB : useTextA;
        current.color = WithAlpha(textColor, labelSwap);
        previous.color = WithAlpha(textColor, 1f - labelSwap);
        current.rectTransform.anchoredPosition = new Vector2(0f, Reduced ? 0f : -4f * (1f - labelSwap));
        previous.rectTransform.anchoredPosition = new Vector2(0f, Reduced ? 0f : 4f * labelSwap);

        // A control that carries a word is solid (平面视觉, 2026-10-07): the verb reads on any room, and
        // CONTROLS OPACITY only thins the text-free ghosts (its ring here, the stick, the keycap).
        useDisc.color = CardColor;
        // A refused press never fills (no yellow "go", and no paper tint either: it greyed the solid disc and took
        // LOCKED to 2.6 : 1 in run 15). The text-free ring flashes to full paper instead; the shake and the rattle
        // say no to LOCKED, the swing and the knock to BROKEN.
        usePressed.color = refused ? WithAlpha(Accent, 0f) : WithAlpha(Accent, press);
        useRing.color = WithAlpha(Paper, refused ? Mathf.Lerp(.3f, 1f, press) : Mathf.Min(1f, .9f * opacity + .3f));

        // The hold ring sits outside the thumb, so the progress stays visible under a pressing thumb.
        var hold = visible && !phoneBack && prompt.Hold;
        holdTrackAlpha.To(hold ? 1f : 0f, Dur(.12f), Ease.OutCubic);
        holdShown = Mathf.MoveTowards(holdShown, hold ? prompt.Progress : 0f, FrontRoomsTouchMotion.Delta / .06f);
        holdTrack.color = WithAlpha(Paper, .3f * holdTrackAlpha);
        holdArc.color = WithAlpha(Accent, holdTrackAlpha);
        holdArc.fillAmount = holdShown;
    }

    readonly Dictionary<string, Vector4> capsCache = new Dictionary<string, Vector4>();

    /// <summary>
    /// The caps of a Text's word (pt), for the ink chip: x, y = where their middle sits from the centre of the
    /// line box, z = their width, w = their height. Laid out once per word and density from the glyph quads, so
    /// the chip hugs the letters rather than Bayon's line metrics or side bearings.
    /// </summary>
    Vector4 Caps(Text t)
    {
        if (string.IsNullOrEmpty(t.text)) return Vector4.zero;
        var key = t.text + "@" + t.pixelsPerUnit + "@" + (t.font != null ? t.font.name : string.Empty) + t.fontSize;
        if (capsCache.TryGetValue(key, out var caps)) return caps;
        if (!ReadCaps(t, out caps, out _)) return Vector4.zero;
        capsCache[key] = caps;
        return caps;
    }

    /// <summary>Caps' reading, uncached: the caps of a Text's words as its rect sets them now, from the glyph quads (x, y from its
    /// rect's pivot), and how many lines they take. False with nothing drawn.</summary>
    static bool ReadCaps(Text t, out Vector4 caps, out int lines)
    {
        caps = Vector4.zero;
        var generator = new TextGenerator();
        generator.Populate(t.text, t.GetGenerationSettings(t.rectTransform.rect.size));
        lines = generator.lineCount;
        float low = float.MaxValue, high = float.MinValue, left = float.MaxValue, right = float.MinValue;
        foreach (var v in generator.verts)
        {
            low = Mathf.Min(low, v.position.y);
            high = Mathf.Max(high, v.position.y);
            left = Mathf.Min(left, v.position.x);
            right = Mathf.Max(right, v.position.x);
        }
        var ppu = Mathf.Max(.01f, t.pixelsPerUnit);
        // The quads (and the rasterised glyph bounds) carry the same padding on every side: their middle is the
        // caps' middle; the height is Bayon's cap height, 0.714 em (平面视觉's figure; runs 11-12 drew 21.3 pt
        // chips from raster bounds); that padding, read off the height, comes off the width too (run 14 measured
        // the advance width 0.7-1.5 pt wide).
        if (generator.vertexCount == 0) return false;
        var capHeight = t.fontSize * BayonCapHeightEm;
        var padding = Mathf.Max(0f, ((high - low) / ppu - capHeight) * .5f);
        caps = new Vector4((left + right) * .5f / ppu, (low + high) * .5f / ppu, (right - left) / ppu - 2f * padding, capHeight);
        return true;
    }

    static float Shake(float t) => t >= 1f ? 0f : Mathf.Sin(t * Mathf.PI * 6f) * 4f * (1f - t);

    const float BrokenSwingDegrees = 4f;

    /// <summary>
    /// B·4's won't-shut on the crosshair (Red, 10-14), on the disc, t 0..1 over BrokenDoor.Duration: out to
    /// BrokenSwingDegrees in BrokenKnockSeconds, then it meets the frame and falls back, a 2.6 Hz swing with
    /// damping 0.3 that is all but still by the end.
    /// </summary>
    static float BrokenSwing(float t)
    {
        if (t >= 1f) return 0f;
        var s = t * FrontRoomsShotTimings.BrokenDoor.Duration;
        var knock = FrontRoomsTouchControls.BrokenKnockSeconds;
        if (s < knock)
        {
            var u = 1f - s / knock;
            return BrokenSwingDegrees * (1f - u * u * u);
        }
        var w = 2f * Mathf.PI * 2.6f;
        var after = s - knock;
        return BrokenSwingDegrees * Mathf.Exp(-.3f * w * after) * Mathf.Cos(w * Mathf.Sqrt(1f - .3f * .3f) * after);
    }

    static string UseVerb(FrontRoomsTouchControls.UsePrompt prompt) => FrontRoomsLanguage.T(UseEnglish(prompt));

    static string UseEnglish(FrontRoomsTouchControls.UsePrompt prompt)
    {
        switch (prompt.Kind)
        {
            case FrontRoomsTouchControls.UseKind.Open: return "OPEN";
            case FrontRoomsTouchControls.UseKind.Shut: return "SHUT";
            case FrontRoomsTouchControls.UseKind.Take: return "TAKE";
            case FrontRoomsTouchControls.UseKind.Locked: return "LOCKED";
            case FrontRoomsTouchControls.UseKind.Broken: return "BROKEN";
            case FrontRoomsTouchControls.UseKind.Read: return "READ";
            case FrontRoomsTouchControls.UseKind.Examine: return "EXAMINE";
            case FrontRoomsTouchControls.UseKind.Watch: return "WATCH";
            case FrontRoomsTouchControls.UseKind.Peek: return FrontRoomsInspectCatalog.PromptPeekTouch;
            case FrontRoomsTouchControls.UseKind.Unlock: return "UNLOCK";
            case FrontRoomsTouchControls.UseKind.Back: return "BACK";
            case FrontRoomsTouchControls.UseKind.Hold: return prompt.TapMode ? "TAP" : "BREAK";
            case FrontRoomsTouchControls.UseKind.Tap: return "TAP";
            case FrontRoomsTouchControls.UseKind.Hide: return "HIDE";
            case FrontRoomsTouchControls.UseKind.Leave: return "LEAVE";
            default: return string.Empty;
        }
    }

    // A verb Text's size for its word on the disc (UseVerbSize from UseVerbTarget, with its face's floor), made again only when
    // the word, the disc (its radius follows Scale) or the language changes. A language change re-dresses the Text at that
    // language's own size (FrontRoomsLanguage.Dress): the size the target starts from, read once per language.
    void FitUseVerb(Text text, VerbFit fit, float radius, float scale)
    {
        var language = FrontRoomsLanguage.Current;
        if (fit.Language != language)
        {
            fit.Language = language;
            fit.Base = text.fontSize;
            fit.Word = null;
        }
        if (fit.Word == text.text && Mathf.Abs(fit.Radius - radius) < .01f) return;
        fit.Word = text.text;
        fit.Radius = radius;
        var floor = UseVerbFloorOf(text.font, language != null && language.MetaFace != null);
        text.fontSize = UseVerbSize(text, text.text, UseVerbTarget(fit.Base, scale), radius, floor, useFitGenerator);
    }

    /// <summary>
    /// 平面视觉 VL581 (12-11): the verb's size before the fit. Up to CONTROLS SIZE 100 % (Scale 1) the language's own size; above
    /// it the verb grows with the disc, the language's size x Scale, rounded (Bayon 20 / 24, Oswald 17 / 20, CJK 18 / 21 at
    /// 120 / 140 % on a phone; a tablet's Scale carries its 1.4).
    /// </summary>
    static int UseVerbTarget(int languageSize, float scale) => scale > 1f ? Mathf.RoundToInt(languageSize * scale) : languageSize;

    /// <summary>The smallest size a verb shrinks to in its face (VL581): Bayon 11, Oswald Bold 9, the CJK gothic 12.</summary>
    static int UseVerbFloorOf(Font font, bool cjk) =>
        cjk ? UseVerbFloorCjk : font != null && font.name.StartsWith("Oswald", System.StringComparison.Ordinal) ? UseVerbFloorOswald : UseVerbFloorBayon;

    /// <summary>
    /// Localization's ask 4 (12-11): the size <paramref name="text"/> draws <paramref name="word"/> at on a USE disc of
    /// <paramref name="radius"/> pt. The target <paramref name="size"/> (UseVerbTarget) while every glyph quad stays inside the ring's inner
    /// edge less UseVerbClear; else the largest size under it that does, never under <paramref name="floor"/> (a word too long even
    /// there spills over the ring: its language needs a shorter word). Glyph quads from Unity's own layout of the Text, from its
    /// pivot, the disc's centre (the verb's box is centred on it); a press or a swing scales and turns both together.
    /// </summary>
    static int UseVerbSize(Text text, string word, int size, float radius, int floor, TextGenerator generator)
    {
        if (text == null || string.IsNullOrEmpty(word) || size <= floor) return size;
        var room = radius - UseRingWidth - UseVerbClear;
        var corner = VerbCorner(text, word, size, generator);
        if (corner <= room) return size;
        var fit = Mathf.Clamp(Mathf.FloorToInt(size * room / corner), floor, size - 1);
        while (fit > floor && VerbCorner(text, word, fit, generator) > room) fit--;
        return fit;
    }

    // The farthest glyph-quad corner of word at size from the Text's pivot, in pt.
    static float VerbCorner(Text text, string word, int size, TextGenerator generator)
    {
        var settings = text.GetGenerationSettings(text.rectTransform.rect.size);
        settings.fontSize = size;
        generator.Populate(word, settings);
        var verts = generator.verts;
        var farthest = 0f;
        for (var i = 0; i < verts.Count; i++)
        {
            var p = verts[i].position;
            farthest = Mathf.Max(farthest, p.x * p.x + p.y * p.y);
        }
        return Mathf.Sqrt(farthest) / Mathf.Max(.01f, text.pixelsPerUnit);
    }

    // ================================================================= menus

    static void Stretch(RectTransform rt)
    {
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.offsetMin = rt.offsetMax = Vector2.zero;
    }

    void BuildFrost()
    {
        var frost = Node("Frost", menuLayer, Vector2.zero);
        Stretch(frost);
        frostGroup = frost.gameObject.AddComponent<CanvasGroup>();
        frostGroup.alpha = 0f;
        frostGroup.blocksRaycasts = false;
        frostGroup.interactable = false;
        // First, so under the frame: the opaque base (frostBase), card black at 1, drawn only under a whole sheet (LateUpdate).
        frostBase = Img("Opaque base", frost, Vector2.zero, CardColor);
        Stretch(frostBase.rectTransform);
        frostBase.enabled = false;
        frostFrame = Node("Paused frame (blurred)", frost, Vector2.zero).gameObject.AddComponent<RawImage>();
        Stretch(frostFrame.rectTransform);
        frostFrame.raycastTarget = false;
        frostFrame.enabled = false;
        frostVeil = Img("Paper veil", frost, Vector2.zero, WithAlpha(WashColor, FrostVeil));
        Stretch(frostVeil.rectTransform);
        frostPaper = Node("Wallpaper paper + print", frost, Vector2.zero).gameObject.AddComponent<RawImage>();
        Stretch(frostPaper.rectTransform);
        frostPaper.raycastTarget = false;
        var paper = Resources.Load<Texture2D>("UI/Touch/TouchFrostPaper");
        if (paper != null && paper.wrapMode != TextureWrapMode.Repeat) paper.wrapMode = TextureWrapMode.Repeat;
        frostPaper.texture = paper;
        frostPaper.enabled = paper != null;
    }

    static bool Washed(FrontRoomsTouchControls.MenuState s) =>
        s == FrontRoomsTouchControls.MenuState.Paused || s == FrontRoomsTouchControls.MenuState.Settings || s == FrontRoomsTouchControls.MenuState.Caught;

    /// <summary>
    /// Freezes the frame under the frost: the game camera alone (no HUD), at half resolution, halved down to
    /// 1/16 of the screen and back up to 1/4 with bilinear steps (frosted, not just out of focus). Once per
    /// pause, so it costs one extra camera render on the press. None while 游戏视觉's warm pass has the camera:
    /// that opening's veil is opaque instead (veilOpaque).
    /// </summary>
    void CaptureFrost()
    {
        ReleaseFrost();
        // The warm pass moves the game camera itself (its startup pass, or a re-warm under a cover): freeze nothing while
        // FrontRoomsWarmPass.Running reads true, and make this opening's veil opaque, as the desktop sheet does (游戏视觉
        // 12-05 10:08: "for TouchControlsView.RenderPreview and CaptureFrost to skip while it is true"; the pass's header).
        if (FrontRoomsWarmPass.Running) { veilOpaque = true; return; }
        var cam = controls.Host != null ? controls.Host.BackdropCamera : null;
        if (cam == null || !cam.isActiveAndEnabled) return;
        var px = FrontRoomsHandheld.ScreenPixels;
        var w = Mathf.Max(64, Mathf.RoundToInt(px.x * .5f));
        var h = Mathf.Max(32, Mathf.RoundToInt(px.y * .5f));
        var src = RenderTexture.GetTemporary(w, h, 24, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
        var previous = cam.targetTexture;
        try
        {
            cam.targetTexture = src;
            cam.Render();
        }
        finally
        {
            cam.targetTexture = previous;
        }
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
        frostTexture = src;
        frostFrame.texture = frostTexture;
    }

    void ReleaseFrost()
    {
        veilOpaque = false;
        if (frostFrame != null) frostFrame.texture = null;
        if (frostTexture == null) return;
        RenderTexture.ReleaseTemporary(frostTexture);
        frostTexture = null;
    }

    /// <summary>
    /// The Settings sheet drawn whole this frame: the canvas on and drawn over the screen (an overlay; the Editor's touch
    /// playtest turns it into a camera canvas drawn into a texture), Settings with no END RUN question and no peek, and the
    /// menus' group, the frost and the black exactly 1 as this frame draws them (TickPeek, TickMenus; Now is fixed within a
    /// frame). Exactly 1, not near it: a MotionValue's Current lands on its target once its time is up (Evaluate gives 1,
    /// and from + (1 - from) x 1 is 1 in floats) and stays there, and a fade keeps its old value in the frame it starts.
    /// </summary>
    bool SheetWhole() =>
        canvas.isActiveAndEnabled && canvas.renderMode == RenderMode.ScreenSpaceOverlay
        && controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Settings
        && !controls.RestartConfirmationOpen && !controls.SettingsPeek
        && menuGroup.alpha == 1f && frostGroup.alpha == 1f && settingsDark.Current == 1f;

    /// <summary>
    /// Whether this sheet hides the game camera's screen image in every pixel this frame: 游戏视觉's
    /// FrontRoomsWarmPass.ScreenCovered (12-05 10:08: "Set it true only while your opaque cover is fully up to allow a short
    /// in-place re-warm after a pipeline key change"). While it reads true, from a second after such a change, the pass
    /// poses the game camera round itself inside that camera's own screen renders (six views; the pass's header and
    /// TourStep), and those are views the player must never see. So: the sheet whole (SheetWhole) over an opaque layer at
    /// alpha 1, the base under a frozen frame (LateUpdate's finally draws it in exactly these frames) or an opening's opaque
    /// veil; the screen image then adds nothing to any pixel. CAUGHT covers too once it is whole over its frozen frame
    /// (CaughtWhole; H10, 游戏视觉's ask of 2026-12-11 05:1x: on handhelds FrontRoomsCoverRender skips the game camera's screen
    /// render while ScreenCovered reads true). The pause card never covers. Any frame with an alpha below 1 reads false,
    /// and every way out that stays in the scene (RESUME, a peek; the pause card and the END RUN question, neither of which a
    /// touch run opens today) reads false a frame before that: its fade starts from 1 in the
    /// frame it is seen, so the pass unposes and stops at that frame's screen render, under a cover still whole. END RUN and
    /// R reload the scene (ReturnToTitle), and so do CAUGHT's TRY AGAIN (ReloadForRetry) and RETURN TITLE: the cover stays whole
    /// until the unload, where OnDisable clears the bit before the new scene's first render. A way out of CAUGHT that stays in
    /// the scene would read false in its press frame all the same (the state leaves Caught there), as RESUME does for the sheet.
    /// </summary>
    bool CoversScreen() =>
        (SheetWhole() && (frostTexture != null || (veilOpaque && frostVeil.enabled && frostVeil.color.a == 1f)))
        || CaughtWhole();

    /// <summary>CAUGHT drawn whole over its own frozen frame (H10, 游戏视觉 2026-12-11): the overlay canvas, the caught card, the
    /// frost exactly 1 as this frame draws it (the glass's 0.32 s, GlassAlpha: exactly 1 once its time is up), and a frozen
    /// frame (the opaque base goes under it in exactly these frames, as for the sheet). An opening whose capture the warm pass
    /// skipped (veilOpaque, no frame) does not cover.</summary>
    bool CaughtWhole() =>
        canvas.isActiveAndEnabled && canvas.renderMode == RenderMode.ScreenSpaceOverlay
        && controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Caught
        && frostGroup.alpha == 1f && frostTexture != null;

    /// <summary>The opaque base: on exactly while CoversScreen holds over a frozen frame (LateUpdate), off otherwise.</summary>
    void ShowFrostBase(bool on)
    {
        if (frostBase != null && frostBase.enabled != on) frostBase.enabled = on;
    }

    /// <summary>
    /// ScreenCovered, written on a change only: true when it reads false (it is then this view's), false only if this view
    /// set it, so another owner's true (设置菜单's desktop sheet, FrontRoomsDesktopSettingsView.SetCover, in main 12-05
    /// 10:19) is never cleared here; ours goes with the canvas off, OnDisable, OnDestroy and a throw in LateUpdate.
    /// </summary>
    void HoldScreenCover(bool covered)
    {
        if (covered)
        {
            if (FrontRoomsWarmPass.ScreenCovered) return;
            FrontRoomsWarmPass.ScreenCovered = true;
            screenCoverHeld = true;
            return;
        }
        if (!screenCoverHeld) return;
        screenCoverHeld = false;
        if (FrontRoomsWarmPass.ScreenCovered) FrontRoomsWarmPass.ScreenCovered = false;
    }

    void BuildMenus()
    {
        BuildFrost();

        // Pause card (Figma TS 6 · PAUSE).
        pauseTitle = MakeItem("PAUSED", Txt("PAUSED", menuLayer, "PAUSED", bayon, 48, Ink, TextAnchor.MiddleCenter, new Vector2(600f, 48f), true).rectTransform);
        pauseMetaText = Txt("Pause meta", menuLayer, string.Empty, plex, 11, Ink, TextAnchor.MiddleCenter, new Vector2(700f, 16f), true);
        pauseMeta = MakeItem("meta", pauseMetaText.rectTransform);
        legendA = MakeItem("legend 1", Node("Legend 1", menuLayer, new Vector2(700f, 24f)));
        legendB = MakeItem("legend 2", Node("Legend 2", menuLayer, new Vector2(700f, 24f)));
        pauseLegend = BuildLegend(legendA.Rect, legendB.Rect, Ink, false);
        confirmTextText = Txt("Restart question", menuLayer, "END THIS RUN?", bayon, 17, Ink, TextAnchor.MiddleCenter, new Vector2(400f, 22f), true);
        confirmText = MakeItem("confirm", confirmTextText.rectTransform);

        foreach (var b in new[] { FrontRoomsTouchControls.Button.Resume, FrontRoomsTouchControls.Button.Settings, FrontRoomsTouchControls.Button.Restart, FrontRoomsTouchControls.Button.ReturnTitle,
                     FrontRoomsTouchControls.Button.RestartCancel, FrontRoomsTouchControls.Button.RestartConfirm, FrontRoomsTouchControls.Button.TryAgain,
                     FrontRoomsTouchControls.Button.SettingsClose })
            BuildChip(b);
        // TRY AGAIN's button as a glyph left of its chip while a pad or the keys are in use (D3): ink on the caught card's paper.
        retryBar = FrontRoomsPromptBar.Create(chips[FrontRoomsTouchControls.Button.TryAgain].Rect, plex, Ink, Paper, BarScale);
        retryBar.Root.anchorMin = retryBar.Root.anchorMax = new Vector2(0f, .5f);
        // At the card's own strength beside the full-ink chip (at the sheet's .5 / .8 it read as disabled).
        retryBar.Solid = true;
        retryBar.Group.alpha = 0f;

        // Caught card (Figma TS 8 · CAUGHT).
        caughtTitle = MakeItem("CAUGHT", Txt("CAUGHT", menuLayer, "CAUGHT", bayon, 48, Ink, TextAnchor.MiddleCenter, new Vector2(600f, 48f), true).rectTransform);
        // The subtitle under CAUGHT (叙事设计 40 §6; 平面视觉 FIX_CARD_VL217 A7: Bayon 17 ink, 600 × 22, centred).
        caughtSubtitle = MakeItem("OCCUPANT ACCOUNTED FOR", Txt("Caught subtitle", menuLayer, "OCCUPANT ACCOUNTED FOR", bayon, 17, Ink, TextAnchor.MiddleCenter, new Vector2(600f, 22f), true).rectTransform);
        // C04 took TIER off CAUGHT; the third number is the keys taken (叙事设计 40 §6).
        var labels = new[] { "SURVIVED", "ZONES CROSSED", "KEYS TAKEN", "DOORS IT BROKE" };
        for (var i = 0; i < 4; i++)
        {
            caughtNumberTexts[i] = Txt("stat " + i, menuLayer, "0", serif, 26, Ink, TextAnchor.MiddleCenter, new Vector2(180f, 30f), true);
            caughtNumbers[i] = MakeItem("stat", caughtNumberTexts[i].rectTransform);
            caughtLabels[i] = MakeItem("stat label", Txt("stat label " + i, menuLayer, labels[i], bayon, 17, Ink, TextAnchor.MiddleCenter, new Vector2(180f, 20f), true).rectTransform);
        }
        var rule = Img("Caught rule", menuLayer, new Vector2(718f, 1f), WithAlpha(Ink, .2f), true);
        rule.sprite = FrontRoomsTouchSprites.Solid();
        caughtRule = MakeItem("rule", rule.rectTransform);
        caughtLineText = Txt("Caught line", menuLayer, string.Empty, serif, 20, Ink, TextAnchor.MiddleCenter, new Vector2(700f, 24f), true);
        caughtLine = MakeItem("line", caughtLineText.rectTransform);
        // TR5, the alarm log under the sentence (平面视觉 FIX_CARD_VL217 §F4): IBM Plex Mono 15 on phones and tablets alike, ink, a
        // 21 pt pitch; each line's Text as wide as the block and left-aligned in it, the block centred by its widest line (§F2).
        for (var i = 0; i < caughtLogTexts.Length; i++)
        {
            caughtLogTexts[i] = Txt("Caught log " + (i + 1), menuLayer, string.Empty, plex, 15, Ink, TextAnchor.MiddleLeft,
                new Vector2(700f, FrontRoomsTouchLayout.CaughtLogPitch), true);
            caughtLogTexts[i].horizontalOverflow = HorizontalWrapMode.Wrap;
            caughtLogs[i] = MakeItem("log " + (i + 1), caughtLogTexts[i].rectTransform);
        }

        // Title lockup (X2, 平面视觉's board 3564:7362, option c): TAP TO START in paper with the keyline, no chip, and
        // the legend under it, word for word the pause card's, also paper with the keyline. Static once in (no alpha
        // ramp on words); it goes with the title at the first input.
        var promptRoot = Node("Title prompt", menuLayer, new Vector2(300f, 22f));
        titlePromptText = Txt("TAP TO START", promptRoot, "TAP TO START", bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(300f, 22f));
        Keyline(titlePromptText, FrontRoomsHudStyle.KeylineDistance);
        titleLegend = BuildLegend(Node("Title legend 1", promptRoot, new Vector2(700f, 24f), false), Node("Title legend 2", promptRoot, new Vector2(700f, 24f), false), Paper, true);
        // the record, one legend row under it: the legend's face, size, paper and keyline, in the same card
        titleRecordText = Txt("Title record", promptRoot, string.Empty, plex, LegendSize, Paper, TextAnchor.MiddleCenter, new Vector2(700f, 16f));
        Keyline(titleRecordText, FrontRoomsHudStyle.KeylineDistance);
        titlePrompt = MakeItem("TAP TO START", promptRoot);

        BuildSettingsCard();
        // BACK sits on the card: draw it above the card (it was built first and the opaque card hid it).
        chips[FrontRoomsTouchControls.Button.SettingsClose].Rect.SetAsLastSibling();
    }

    Item MakeItem(string name, RectTransform rt)
    {
        var item = new Item { Rect = rt, Group = rt.gameObject.AddComponent<CanvasGroup>() };
        item.Group.alpha = 0f;
        item.Group.blocksRaycasts = false;
        return item;
    }

    /// <summary>
    /// The legend (X2 §3.2): row A MOVE / DRAG · LOOK / SLOW · UNHEARD / PAST THE RING · RUN (or RUN BUTTON), row B
    /// USE · DOOR / HOLD USE · BREAK GLASS. With body doors (DL2) SLOW · QUIET STEPS, and row B leads with the door lesson,
    /// WALK INTO DOORS  ·  STEP BACK TO SHUT, on the stick's glyph. IBM Plex Mono 11 caps (iPad 12) beside 22 pt glyphs, ink on the pause frost,
    /// paper with the keyline on the title (平面视觉).
    /// </summary>
    Legend BuildLegend(RectTransform rowA, RectTransform rowB, Color color, bool keyline)
    {
        var l = new Legend { RowA = rowA, RowB = rowB };
        l.Move = LegendEntry(l, rowA, FrontRoomsTouchSprites.Glyph.Move, "MOVE", color, keyline, out _);
        l.Drag = LegendEntry(l, rowA, FrontRoomsTouchSprites.Glyph.Drag, "DRAG · LOOK", color, keyline, out _);
        l.Slow = LegendEntry(l, rowA, FrontRoomsTouchSprites.Glyph.Slow, FrontRooms3DGame.BodyDoorsActive ? "SLOW · QUIET STEPS" : "SLOW · UNHEARD", color, keyline, out _);
        l.Sprint = LegendEntry(l, rowA, FrontRoomsTouchSprites.Glyph.Run, "PAST THE RING · RUN", color, keyline, out l.SprintGlyph);
        l.Use = LegendEntry(l, rowB, FrontRoomsTouchSprites.Glyph.Use, "USE · DOOR", color, keyline, out _);
        l.Hold = LegendEntry(l, rowB, FrontRoomsTouchSprites.Glyph.Hold, "HOLD USE · BREAK GLASS", color, keyline, out _);
        return l;
    }

    int LegendSize => FrontRoomsHandheld.IsTablet ? 12 : 11;

    Text LegendEntry(Legend l, RectTransform row, FrontRoomsTouchSprites.Glyph glyph, string label, Color color, bool keyline, out Image glyphImage)
    {
        glyphImage = Img("glyph " + glyph, row, new Vector2(22f, 22f), color);
        glyphImage.name = "glyph:" + glyph;
        var t = Txt("legend " + label, row, label, plex, LegendSize, color, TextAnchor.MiddleLeft, new Vector2(300f, 16f));
        if (keyline)
        {
            Keyline(glyphImage, FrontRoomsHudStyle.KeylineDistance);
            Keyline(t, FrontRoomsHudStyle.KeylineDistance);
        }
        l.Glyphs[t] = glyphImage;
        return t;
    }

    /// <summary>The run entry follows the RUN setting; the hold entry follows TAP mode. With a pad or a keyboard in use the six
    /// entries name its controls as bound (2026-11-01: the T5 pairs, glyphs hidden; a keyboard keeps DRAG · LOOK and its glyph,
    /// as the finger still looks). Then both rows are laid out. The title and the pause card call it every frame, so a device
    /// change shows at once.</summary>
    void UpdateLegend(Legend l, float availableWidth)
    {
        // DL2: set every time the card shows. Built once at start-up, when BodyDoorsActive is still false, these went stale.
        var doors = FrontRooms3DGame.DoorLessonShown;
        var touch = controls.Mode == FrontRoomsTouchControls.InputMode.Touch;
        if (touch)
        {
            l.Move.text = FrontRoomsLanguage.T("MOVE");
            l.Drag.text = FrontRoomsLanguage.T("DRAG · LOOK");
            l.Sprint.text = FrontRoomsLanguage.T(controls.RunStickMode ? "PAST THE RING · RUN" : "RUN BUTTON");
            l.Hold.text = FrontRoomsLanguage.T(FrontRoomsSettings.TapToBreak ? "TAP USE · BREAK GLASS" : "HOLD USE · BREAK GLASS");
            l.Slow.text = FrontRoomsLanguage.T(doors ? "SLOW · QUIET STEPS" : "SLOW · UNHEARD");
            l.Use.text = FrontRoomsLanguage.T(doors ? FrontRooms3DGame.DoorLessonLine : "USE · DOOR");
        }
        else
        {
            var pad = controls.Mode == FrontRoomsTouchControls.InputMode.Gamepad;
            l.Move.text = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Move, pad);
            l.Drag.text = pad ? FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Look, true) : FrontRoomsLanguage.T("DRAG · LOOK");
            l.Slow.text = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Slow, pad);
            l.Sprint.text = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, pad);
            l.Use.text = doors ? FrontRoomsLanguage.T(FrontRooms3DGame.DoorLessonLine) : FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Use, pad);
            var use = pad ? FrontRoomsInput.ControlName(FrontRoomsInput.Bind.PadUse) : FrontRoomsInput.UseKey;
            l.Hold.text = FrontRoomsLanguage.F(FrontRoomsSettings.TapToBreak ? "TAP {0}" : "HOLD {0}", use) + "  " + FrontRoomsLanguage.T("BREAK GLASS");
        }
        // Touch shows every glyph; a pad none; a keyboard only DRAG · LOOK's.
        foreach (var pair in l.Glyphs) pair.Value.enabled = touch || (pair.Key == l.Drag && controls.Mode == FrontRoomsTouchControls.InputMode.Keyboard);
        l.SprintGlyph.sprite = FrontRoomsTouchSprites.GlyphSprite(controls.RunStickMode ? FrontRoomsTouchSprites.Glyph.Run : FrontRoomsTouchSprites.Glyph.SprintButton);
        if (l.Glyphs.TryGetValue(l.Use, out var useGlyph))
            useGlyph.sprite = FrontRoomsTouchSprites.GlyphSprite(doors ? FrontRoomsTouchSprites.Glyph.Move : FrontRoomsTouchSprites.Glyph.Use);
        l.RowsA = LayoutLegendRow(l, availableWidth, l.Move, l.Drag, l.Slow, l.Sprint);
        l.RowsB = LayoutLegendRow(l, availableWidth, l.Use, l.Hold);
    }

    // A shown glyph's slot before its label (a hidden one leaves none, 2026-11-01).
    static float GlyphSlot(Legend l, Text entry) => l.Glyphs.TryGetValue(entry, out var glyph) && glyph.enabled ? 28f : 0f;

    int LayoutLegendRow(Legend l, float availableWidth, params Text[] entries)
    {
        // Wrap whole glyph/label pairs; controls keep their point size when the view narrows.
        var widths = new float[entries.Length];
        var lines = new List<List<int>> { new List<int>() };
        var lineWidth = 0f;
        for (var i = 0; i < entries.Length; i++)
        {
            widths[i] = GlyphSlot(l, entries[i]) + entries[i].preferredWidth;
            if (lines[lines.Count - 1].Count > 0 && lineWidth + 26f + widths[i] > availableWidth)
            {
                lines.Add(new List<int>());
                lineWidth = 0f;
            }
            if (lineWidth > 0f) lineWidth += 26f;
            lines[lines.Count - 1].Add(i);
            lineWidth += widths[i];
        }
        for (var row = 0; row < lines.Count; row++)
        {
            var line = lines[row];
            var total = 26f * (line.Count - 1);
            foreach (var i in line) total += widths[i];
            var x = -total * .5f;
            var y = ((lines.Count - 1) * .5f - row) * 28f;
            foreach (var i in line)
            {
                var entry = entries[i];
                var slot = GlyphSlot(l, entry);
                var labelWidth = widths[i] - slot;
                if (l.Glyphs.TryGetValue(entry, out var glyph)) glyph.rectTransform.anchoredPosition = new Vector2(x + 11f, y);
                entry.rectTransform.sizeDelta = new Vector2(labelWidth + 2f, 16f);
                entry.rectTransform.anchoredPosition = new Vector2(x + slot + labelWidth * .5f, y - Caps(entry).y);
                x += widths[i] + 26f;
            }
        }
        return lines.Count;
    }

    void ApplyMenuSprites()
    {
        foreach (var img in menuLayer.GetComponentsInChildren<Image>(true))
        {
            if (img.name.StartsWith("glyph:"))
            {
                var name = img.name.Substring(6);
                if (System.Enum.TryParse<FrontRoomsTouchSprites.Glyph>(name, out var g)) img.sprite = FrontRoomsTouchSprites.GlyphSprite(g);
            }
        }
        if (scrollBarImage != null) scrollBarImage.sprite = FrontRoomsTouchSprites.Solid();
        // Every row view: the list's, a group switch's old hand and the spare pool (SPEC §8.3), and the deal bar.
        foreach (var r in rows) RowSprites(r);
        foreach (var r in oldHand) RowSprites(r);
        foreach (var r in spareRows) RowSprites(r);
        if (dealBar != null) dealBar.sprite = FrontRoomsTouchSprites.Solid();
        if (previewEdges != null) foreach (var edge in previewEdges) if (edge != null) edge.sprite = FrontRoomsTouchSprites.Solid();
    }

    static void RowSprites(RowView r)
    {
        if (r == null) return;
        if (r.Divider != null) r.Divider.sprite = FrontRoomsTouchSprites.Solid();
        if (r.Pressed != null) r.Pressed.sprite = FrontRoomsTouchSprites.Solid();
        if (r.Bar != null) r.Bar.sprite = FrontRoomsTouchSprites.Solid();
        if (r.Underlay != null) r.Underlay.sprite = FrontRoomsTouchSprites.Solid();
        if (r.NoteRule != null) r.NoteRule.sprite = FrontRoomsTouchSprites.Solid();
        if (r.Target != null) r.Target.sprite = FrontRoomsTouchSprites.Solid();
        foreach (var t in r.Trace) t.sprite = FrontRoomsTouchSprites.Solid();
    }

    void BuildChip(FrontRoomsTouchControls.Button button)
    {
        var label = ChipLabel(button);
        var rt = Node("Chip " + label, menuLayer, new Vector2(80f, FrontRoomsTouchLayout.ChipHeight));
        var fill = rt.gameObject.AddComponent<Image>();
        var dark = DarkChip(button);
        var keyline = KeylineChip(button);
        fill.color = dark ? CardColor : keyline ? WithAlpha(Paper, 0f) : Accent;
        fill.raycastTarget = false;
        fill.sprite = FrontRoomsTouchSprites.Solid();
        if (keyline)
        {
            // A 1 pt keyline round the chip, stretched with it (平面视觉 SETTINGS_KIT_REVIEW_1024 fix 2).
            foreach (var edge in new[] { new Vector4(0f, 1f, 1f, 1f), new Vector4(0f, 0f, 1f, 0f), new Vector4(0f, 0f, 0f, 1f), new Vector4(1f, 0f, 1f, 1f) })
            {
                var e = Img("keyline", rt, Vector2.zero, WithAlpha(Paper, .5f));
                e.sprite = FrontRoomsTouchSprites.Solid();
                var ert = e.rectTransform;
                ert.anchorMin = new Vector2(edge.x, edge.y); ert.anchorMax = new Vector2(edge.z, edge.w);
                ert.sizeDelta = new Vector2(edge.x == edge.z ? 1f : 0f, edge.y == edge.w ? 1f : 0f);
                ert.anchoredPosition = new Vector2(edge.x == edge.z ? (edge.x == 0f ? .5f : -.5f) : 0f, edge.y == edge.w ? (edge.y == 0f ? .5f : -.5f) : 0f);
            }
        }
        var word = Txt("label", rt, label, bayon, 17, dark || keyline ? Paper : Ink, TextAnchor.MiddleCenter, new Vector2(140f, 22f));
        word.rectTransform.anchoredPosition = new Vector2(0f, 1f);
        var item = MakeItem(label, rt);
        chips[button] = item;
        chipFills[button] = fill;
        chipLabels[button] = word;
    }

    /// <summary>The title's prompt in the player's own terms: TAP, the pad's south button (A or CROSS), or SPACE.</summary>
    string TitlePromptWords() =>
        controls.Mode == FrontRoomsTouchControls.InputMode.Gamepad ? FrontRoomsLanguage.F("PRESS {0} TO START", FrontRoomsInput.PadName(FrontRoomsInput.PadButton.South))
        : FrontRoomsLanguage.T(controls.Mode == FrontRoomsTouchControls.InputMode.Keyboard ? "PRESS SPACE TO START" : "TAP TO START");

    /// <summary>An exit, not a go: QUIT TO TITLE sits on the solid ink chip with paper caps, so it never weighs as much as RESUME (平面视觉, 2026-10-08).</summary>
    static bool DarkChip(FrontRoomsTouchControls.Button b) => b == FrontRoomsTouchControls.Button.ReturnTitle;

    /// <summary>Settings BACK is a keyline chip, paper word, no fill: on a settings page yellow means focus only, since
    /// changes apply at once and there is no single primary action (平面视觉, SETTINGS_KIT_REVIEW_1024 fix 2).</summary>
    static bool KeylineChip(FrontRoomsTouchControls.Button b) => b == FrontRoomsTouchControls.Button.SettingsClose || b == FrontRoomsTouchControls.Button.Restart;

    static string ChipLabel(FrontRoomsTouchControls.Button b)
    {
        switch (b)
        {
            case FrontRoomsTouchControls.Button.Resume: return "RESUME";
            case FrontRoomsTouchControls.Button.Settings: return "SETTINGS";
            case FrontRoomsTouchControls.Button.Restart: return "END RUN";
            case FrontRoomsTouchControls.Button.ReturnTitle: return "QUIT TO TITLE";
            case FrontRoomsTouchControls.Button.RestartCancel: return "CANCEL";
            case FrontRoomsTouchControls.Button.RestartConfirm: return "RESTART";
            case FrontRoomsTouchControls.Button.TryAgain: return "TRY AGAIN";
            case FrontRoomsTouchControls.Button.SettingsClose: return "RESUME";
            default: return string.Empty;
        }
    }

    void BuildSettingsCard()
    {
        cardRoot = Node("Settings card", menuLayer, new Vector2(742f, 369f));
        var card = cardRoot.gameObject.AddComponent<Image>();
        settingsCardImage = card;
        // Opaque on touch: 3 % of a textured frost showing through would read as dirt, and the scroll fade must match it.
        // Black glass: keep the game/frost layer visible underneath while
        // preserving enough contrast for the settings text.
        card.color = new Color(CardColor.r, CardColor.g, CardColor.b, .88f);
        card.sprite = FrontRoomsTouchSprites.Solid();
        card.raycastTarget = false;
        settingsCard = MakeItem("card", cardRoot);
        // SETTINGS on its own line at Bayon 34 over a keyline, the tabs under it (Red 12-11: option b of the header sheet, after
        // "移动端的settings没能和其他的分开"; 平面视觉's scale: the tabs Bayon 17, the title twice their size).
        cardHeading = Txt("SETTINGS", cardRoot, "SETTINGS", bayon, HeadTitleSize, Paper, TextAnchor.MiddleLeft, new Vector2(420f, 44f));
        cardHeadRule = Img("head keyline", cardRoot, new Vector2(100f, 1f), WithAlpha(Paper, 0f));
        cardHeadRule.sprite = FrontRoomsTouchSprites.Solid();
        cardViewportLeft = Node("Left column", cardRoot, Vector2.zero, false);
        // A group switch's old hand (4 · RE-DEAL, SPEC §8.3): its rows in a viewport of their own, made once, before the list's so
        // the new rows draw over them, placed at each press where the list's mask was last drawn, widened up to the card's edges
        // (the list's is placed anew every frame for the group it shows); its content keeps the mask's rect and leaves as one card
        // with an unfolded map. It takes no input (this canvas has no raycaster; TC hit-tests the new list's slots).
        ghostViewport = Node("Old hand", cardRoot, Vector2.zero, false);
        ghostViewport.gameObject.AddComponent<RectMask2D>();
        ghostGroup = ghostViewport.gameObject.AddComponent<CanvasGroup>();
        ghostGroup.blocksRaycasts = false;
        ghostGroup.interactable = false;
        ghostContent = Node("Rows", ghostViewport, Vector2.zero, false);
        Stretch(ghostContent);
        ghostViewport.gameObject.SetActive(false);
        cardViewportRight = Node("Touch column", cardRoot, Vector2.zero, false);
        cardViewportRight.gameObject.AddComponent<RectMask2D>();
        // The yellow bar while cards are dealt: apart from them, at the focused row's place at rest (TickSettings).
        dealBar = Img("deal bar", cardViewportRight, new Vector2(4f, FrontRoomsTouchLayout.SettingsRowHeight), Accent);
        dealBar.sprite = FrontRoomsTouchSprites.Solid();
        dealBar.gameObject.SetActive(false);
        scrollBarImage = Img("scroll bar", cardRoot, new Vector2(2f, 40f), WithAlpha(Muted, 0f));
        scrollBar = scrollBarImage.rectTransform;
        // The tabs, beside SETTINGS (Figma 3688:7842): Bayon 17, the open one in full paper over a 2 pt rule.
        for (var i = 0; i < tabTexts.Length; i++)
        {
            tabTexts[i] = Txt("tab " + FrontRoomsSettingsMenu.TabEnglish(FrontRoomsSettingsMenu.Tabs[i]), cardRoot,
                FrontRoomsSettingsMenu.TabEnglish(FrontRoomsSettingsMenu.Tabs[i]), bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(80f, 22f));
            tabRules[i] = Img("tab rule", cardRoot, new Vector2(40f, 2f), WithAlpha(Paper, 0f));
            tabRules[i].sprite = FrontRoomsTouchSprites.Solid();
        }
        // The picture column (a tablet's sheet): on GRAPHICS a live picture of the game at the current settings; a tap on it
        // shows the game full screen. What a row does is in the row (SETTINGS_MOTION.md).
        // ASSIST's first row (Red, 2026-10-30): in the list's mask, which now ends where the list does (E4a), so the strip and its
        // grid scroll with their row and never over the sheet's head.
        languageStrip = FrontRoomsLanguageStrip.Create(cardViewportRight, serif);
        languageStrip.SetActive(false);
        // Its card's alpha in a group switch: it follows its row's card in and out (TickLanguageStrip, TickOldHand), as the
        // desktop's stripGroup.
        stripGroup = languageStrip.Root.gameObject.AddComponent<CanvasGroup>();
        stripGroup.blocksRaycasts = false;
        stripGroup.interactable = false;
        // Its words for the list's edges (TickEdgeWords): every one it sets, made with it and kept for its life.
        AddEdgeWords(gridWords, languageStrip.Root.GetComponentsInChildren<Text>(true), null, null, null);
        controls.LanguageStrip = languageStrip;
        controls.ChipWordWidth = ChipWordWidth;
        // A group switch's leaving column (card 0, SPEC §8.6): the picture's parts lent to it for 0.05 s, before the column so an
        // arriving one draws over it. It takes no input.
        ghostColumn = Node("Old column", cardRoot, Vector2.zero, false);
        ghostColumnGroup = ghostColumn.gameObject.AddComponent<CanvasGroup>();
        ghostColumnGroup.blocksRaycasts = false;
        ghostColumnGroup.interactable = false;
        ghostColumn.gameObject.SetActive(false);
        detailRoot = Node("Explanation", cardRoot, Vector2.zero, false);
        // The column fades up as a phone row's picture arrives (TickPhonePreview); it takes no input (this canvas has no raycaster).
        detailGroup = detailRoot.gameObject.AddComponent<CanvasGroup>();
        detailGroup.blocksRaycasts = false;
        languagePreview = FrontRoomsLanguagePreview.Create(detailRoot, serif, plex);
        languagePreview.SetActive(false);
        previewKeyline = Img("preview keyline", detailRoot, Vector2.zero, WithAlpha(Paper, .35f));
        previewKeyline.sprite = FrontRoomsTouchSprites.Solid();
        // Its ring as four 1 pt edges, drawn alone while a picture is live; the 35 % card only while there is none: a fill under the
        // picture veiled it milky while the column dealt as card 0 (交互设计's combined test 12-05; 设置菜单's desktop ring, DV 76abfb48
        // FramePicture). Children of the keyline, so they go where it goes (a leaving column's parts).
        previewEdges = new Image[4];
        for (var e = 0; e < 4; e++)
        {
            var edge = previewEdges[e] = Img("preview edge", previewKeyline.rectTransform, Vector2.zero, WithAlpha(Paper, .35f));
            edge.sprite = FrontRoomsTouchSprites.Solid();
            var er = edge.rectTransform;
            var vertical = e < 2;
            er.anchorMin = vertical ? new Vector2(e, 0f) : new Vector2(0f, e - 2);
            er.anchorMax = vertical ? new Vector2(e, 1f) : new Vector2(1f, e - 2);
            er.offsetMin = vertical ? new Vector2(-e, 0f) : new Vector2(1f, -(e - 2));
            er.offsetMax = vertical ? new Vector2(1 - e, 0f) : new Vector2(-1f, 1 - (e - 2));
            edge.enabled = false;
        }
        preview = Node("preview", detailRoot, Vector2.zero, false).gameObject.AddComponent<RawImage>();
        preview.raycastTarget = false;
        // A RawImage with no texture draws a flat white card: clear until a frame has rendered into it (the desktop's, DV:335-336).
        preview.color = Color.clear;
        // The phone over the picture on a phone row (IA §8.3), as the desktop's phoneNode (DV:337): after the picture, before the
        // words under it.
        columnPhone = Node("Phone preview (column)", detailRoot, Vector2.zero, false);
        columnPhone.gameObject.SetActive(false);
        previewCaption = Txt("preview caption", detailRoot, "TAP THE PICTURE TO SEE IT FULL SCREEN", plex, 11, WithAlpha(Paper, .75f), TextAnchor.UpperLeft, new Vector2(256f, 14f));
        // FRAME RATE NOW in the picture's bottom-right corner (Red, 2026-11-01), keylined like the HUD; no card behind it.
        previewFrameWord = Txt("preview frame word", detailRoot, "FRAME RATE NOW", plex, 11, WithAlpha(Paper, .75f), TextAnchor.LowerRight, new Vector2(256f, 14f));
        Keyline(previewFrameWord, FrontRoomsHudStyle.KeylineDistance);
        previewFrameLine = Txt("preview frame line", detailRoot, string.Empty, plex, 11, Paper, TextAnchor.LowerRight, new Vector2(256f, 14f));
        Keyline(previewFrameLine, FrontRoomsHudStyle.KeylineDistance);
        for (var i = 0; i < previewDashes.Length; i++)
        {
            previewDashes[i] = Img("preview frame dash", detailRoot, new Vector2(14f, 4f), WithAlpha(Paper, .2f));
            previewDashes[i].sprite = FrontRoomsTouchSprites.Solid();
            Keyline(previewDashes[i], FrontRoomsHudStyle.KeylineDistance);
        }
        // The picture's parts in their drawing order, lent whole to a group switch's leaving column and given back in that order,
        // after LANGUAGE's preview (the desktop's columnParts).
        columnParts = new RectTransform[6 + previewDashes.Length];
        columnParts[0] = previewKeyline.rectTransform;
        columnParts[1] = preview.rectTransform;
        columnParts[2] = columnPhone;
        columnParts[3] = previewCaption.rectTransform;
        columnParts[4] = previewFrameWord.rectTransform;
        columnParts[5] = previewFrameLine.rectTransform;
        for (var i = 0; i < previewDashes.Length; i++) columnParts[6 + i] = previewDashes[i].rectTransform;
        // An open row's sentence is measured here for the list (its open height), never drawn.
        sentenceProbe = Txt("sentence probe", cardRoot, string.Empty, serif, SentenceSize, WithAlpha(Paper, 0f), TextAnchor.UpperLeft, new Vector2(300f, 40f));
        sentenceProbe.horizontalOverflow = HorizontalWrapMode.Wrap;
        sentenceProbe.lineSpacing = SentencePitch;
        sentenceProbe.enabled = false;
        controls.SettingsOpenHeight = OpenHeight;
        // Last, so it draws over the list's mask; anchored to the card's bottom-left.
        promptBar = FrontRoomsPromptBar.Create(cardRoot, plex, Paper, Ink, BarScale);
        promptBar.Group.alpha = 0f;
    }

    // The chips as NavigateMenus and NavigateSheet read a pad or the keys: confirm and back first, then the sheet's own; a
    // button that does nothing on the focused row keeps its chip at 40 %, so the pair never moves.
    List<FrontRoomsPromptBar.Prompt> SheetPrompts()
    {
        barPrompts.Clear();
        var map = controls.PadMap;
        if (FrontRoomsBindCapture.Busy) { CapturePrompts(FrontRoomsBindCapture.State == FrontRoomsBindCapture.Phase.Asking, FrontRoomsInput.IsPad(FrontRoomsBindCapture.Target)); return barPrompts; }
        if (map != null && map.Capturing) { CapturePrompts(map.State == FrontRoomsKeyMapView.CaptureState.Asking, true); return barPrompts; }
        var chip = controls.FocusChip;
        if (chip == FrontRoomsTouchControls.Button.Restart || chip == FrontRoomsTouchControls.Button.SettingsClose)
        {
            // The header's END RUN and RESUME: A presses the one chosen, ← → go between them, ↓ back to the rows.
            Chip(FrontRoomsPromptBar.Role.Confirm, chip == FrontRoomsTouchControls.Button.Restart ? "{0}  END RUN" : "{0}  RESUME");
            Chip(FrontRoomsPromptBar.Role.Back, "{0}  RESUME");
            Chip(FrontRoomsPromptBar.Role.Change, "{0}  CHOOSE");
            return barPrompts;
        }
        var row = controls.ActiveRow;
        // With the keys, Esc is the game's pause key on touch: it resumes from anywhere on the sheet (only a pad's B goes back a
        // level); DEFAULTS is a pad's alone, PREVIEW Y's or Space's (ReadMenuNav). Captures 2026-11-03.
        var keys = controls.Mode == FrontRoomsTouchControls.InputMode.Keyboard;
        var back = keys ? "{0}  RESUME" : "{0}  BACK";
        if (controls.LanguageUnfolded && row != null && row.Kind == FrontRoomsSettingsMenu.Kind.Language)
        {
            Chip(FrontRoomsPromptBar.Role.Confirm, "{0}  SET");
            Chip(FrontRoomsPromptBar.Role.Back, back);
            Chip(FrontRoomsPromptBar.Role.ChooseAll, "{0}  CHOOSE");
            return barPrompts;
        }
        if (controls.MapUnfolded && map != null && row != null && row.Key == FrontRoomsSettingsMenu.Key.PadMap)
        {
            // The CONTROLLER map listens only for a pad's button.
            Chip(FrontRoomsPromptBar.Role.Confirm, "{0}  CHANGE", UnityEngine.InputSystem.Gamepad.current != null);
            Chip(FrontRoomsPromptBar.Role.Back, back);
            Chip(FrontRoomsPromptBar.Role.Change, "{0}  CHOOSE");
            Chip(FrontRoomsPromptBar.Role.Reset, "{0}  DEFAULT");
            if (!keys) Chip(FrontRoomsPromptBar.Role.Defaults, "{0}  ALL DEFAULTS", !map.AllDefault);
            return barPrompts;
        }
        var confirm = ConfirmVerb(row, out var live);
        Chip(FrontRoomsPromptBar.Role.Confirm, confirm, live);
        // B or Esc closes the open row first, then resumes (NavigateSheet).
        Chip(FrontRoomsPromptBar.Role.Back, !keys && controls.OpenSettingsRow >= 0 ? "{0}  BACK" : "{0}  RESUME");
        Chip(FrontRoomsPromptBar.Role.Choose, "{0}  CHOOSE");
        Chip(FrontRoomsPromptBar.Role.Change, "{0}  CHANGE", row != null && Steps(row));
        Chip(FrontRoomsPromptBar.Role.Tabs, "{0}  GROUP");
        Chip(FrontRoomsPromptBar.Role.Reset, "{0}  DEFAULT", row != null && Steps(row) && row.Kind != FrontRoomsSettingsMenu.Kind.Language);
        // Y, or Space with the keys, shows a picture row full screen: GRAPHICS' and a phone row's (the desktop's, DV:147). After
        // ← → CHANGE, not last: a touch sheet's bar drops chips from the end (PromptBar; every phone and the Duo inner in some
        // languages), and this is the only cue for a picture on a keyboard or on a switch row, so GROUP and DEFAULT give way first.
        if (controls.PictureFor(row) && confirm != "{0}  PREVIEW")
            barPrompts.Insert(Mathf.Min(4, barPrompts.Count), new FrontRoomsPromptBar.Prompt(FrontRoomsPromptBar.Role.Extra, "{0}  PREVIEW"));
        return barPrompts;
    }

    void Chip(FrontRoomsPromptBar.Role role, string verb, bool live = true) => barPrompts.Add(new FrontRoomsPromptBar.Prompt(role, verb, live));

    // Listening: any button binds, so only the words and the way out (MENU or Esc for a pad's control; Esc or B for a key's);
    // asking: SWAP or CANCEL.
    void CapturePrompts(bool asking, bool pad)
    {
        if (asking)
        {
            Chip(FrontRoomsPromptBar.Role.Confirm, "{0}  SWAP");
            Chip(FrontRoomsPromptBar.Role.Back, "{0}  CANCEL");
            return;
        }
        Chip(FrontRoomsPromptBar.Role.Text, pad ? "PRESS A BUTTON" : "PRESS A KEY");
        Chip(pad ? FrontRoomsPromptBar.Role.Menu : FrontRoomsPromptBar.Role.Back, "{0}  CANCEL");
    }

    // What A (Enter) does on the focused row, in NavigateSheet's order; not live where it does nothing (segments and sliders
    // change with ← →).
    string ConfirmVerb(FrontRoomsSettingsMenu.Row row, out bool live)
    {
        live = true;
        if (row == null) { live = false; return "{0}  CHANGE"; }
        if (row.Key == FrontRoomsSettingsMenu.Key.PadMap) return "{0}  OPEN";
        // A pad's A on a picture row that is not a switch shows it full screen, open or closed, as the desktop's (DV:159); Enter
        // never does: with the keys such a row says OPEN, then CHANGE dimmed (Enter does nothing on segments or a slider).
        if (controls.Mode == FrontRoomsTouchControls.InputMode.Gamepad && row.Visual && row.Kind != FrontRoomsSettingsMenu.Kind.Switch) return "{0}  PREVIEW";
        if (FrontRoomsTouchControls.Opens(row) && controls.OpenSettingsRow != controls.ActiveSettingsRow) return "{0}  OPEN";
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Language)
            return languageStrip != null && languageStrip.HighlightedLanguage != FrontRoomsLanguage.Current ? "{0}  SET" : "{0}  OPEN";
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Switch || row.Target != null) return "{0}  CHANGE";
        if (row.Key == FrontRoomsSettingsMenu.Key.PadDefaults || row.Key == FrontRoomsSettingsMenu.Key.KeyDefaults
            || (row.Kind == FrontRoomsSettingsMenu.Kind.Action && row.Key == FrontRoomsSettingsMenu.Key.ResetGraphics)) return "{0}  ALL DEFAULTS";
        live = false;
        return "{0}  CHANGE";
    }

    // ← → change this row: a switch, segments, a slider, LANGUAGE's rail.
    static bool Steps(FrontRoomsSettingsMenu.Row r) => r.Kind == FrontRoomsSettingsMenu.Kind.Switch || r.Kind == FrontRoomsSettingsMenu.Kind.Segments
        || r.Kind == FrontRoomsSettingsMenu.Kind.Slider || r.Kind == FrontRoomsSettingsMenu.Kind.Language;

    /// <summary>The full-screen preview: the game at the new settings, a quiet line at the HUD's corner, no backing card. On a
    /// phone row (交互设计's touch preview, IA §8.3; runs/touchpreview/final) the phone raised over the game exactly where play
    /// raises it, its title beside it and, on a sheet without the picture column, the ROW CARD: the row's choices.</summary>
    void BuildPeek()
    {
        peekLayer = Layer("Settings preview");
        // Under the words: the phone, its rect the whole screen, so it stands where the game raises it (the desktop's
        // peekPhoneNode, DV:394-399). The layer has no group: this one fades it with the peek.
        peekPhone = Node("Phone preview (full screen)", peekLayer, Vector2.zero);
        Stretch(peekPhone);
        peekPhoneGroup = peekPhone.gameObject.AddComponent<CanvasGroup>();
        peekPhoneGroup.alpha = 0f;
        peekPhoneGroup.blocksRaycasts = false;
        peekTitle = Txt("preview title", peekLayer, "PREVIEW  ·  TAP ANYWHERE TO RETURN", bayon, 17, Paper, TextAnchor.UpperLeft, new Vector2(320f, 22f), true);
        // A phone row's title in two or three lines (rule W): the lines after the first.
        for (var i = 0; i < peekTitleMore.Length; i++)
        {
            peekTitleMore[i] = Txt("preview title " + (i + 2), peekLayer, string.Empty, bayon, 17, Paper, TextAnchor.MiddleLeft, new Vector2(320f, 22f), true);
            peekTitleMore[i].enabled = false;
        }
        peekLine = Txt("preview frame", peekLayer, string.Empty, plex, 11, Paper, TextAnchor.UpperLeft, new Vector2(320f, 14f), true);
        // Words over the game itself: the HUD's keyline, as the bar's (contract P8).
        Keyline(peekTitle, FrontRoomsHudStyle.KeylineDistance);
        foreach (var t in peekTitleMore) Keyline(t, FrontRoomsHudStyle.KeylineDistance);
        Keyline(peekLine, FrontRoomsHudStyle.KeylineDistance);
        for (var i = 0; i < peekDashes.Length; i++)
        {
            peekDashes[i] = Img("frame dash", peekLayer, new Vector2(14f, 4f), WithAlpha(Paper, .2f), true);
            peekDashes[i].sprite = FrontRoomsTouchSprites.Solid();
        }
        BuildRowCard();
        peekBar = FrontRoomsPromptBar.Create(peekLayer, plex, Paper, Ink, BarScale);
        peekBar.Set(PeekBack);
        // Over the game itself: the HUD's keyline.
        peekBar.Keyline = true;
        peekBar.Group.alpha = 0f;
        peekBarChange = FrontRoomsPromptBar.Create(peekLayer, plex, Paper, Ink, BarScale);
        peekBarChange.Set(PeekChange);
        peekBarChange.Keyline = true;
        peekBarChange.Group.alpha = 0f;
        peekLayer.gameObject.SetActive(false);
    }

    // The ROW CARD (FINAL_DESIGN.md §3.4): black glass .88, the open row's 7 % paper wash and 4 pt yellow bar, its name, its
    // choices as a list of cells, the current one paper with ink words, the default's note underlined; laid in frame points.
    void BuildRowCard()
    {
        var c = new RowCardView { Root = Node("Row card", peekLayer, Vector2.zero) };
        c.Group = c.Root.gameObject.AddComponent<CanvasGroup>();
        c.Group.alpha = 0f;
        c.Group.blocksRaycasts = false;
        c.Body = Img("card", c.Root, Vector2.zero, WithAlpha(CardColor, .88f));
        c.Wash = Img("open wash", c.Root, Vector2.zero, WithAlpha(Paper, .07f));
        c.Bar = Img("open bar", c.Root, Vector2.zero, Accent);
        c.Name = Txt("name", c.Root, string.Empty, bayon, 17, Paper, TextAnchor.MiddleLeft, new Vector2(200f, 22f));
        for (var i = 0; i < c.Fill.Length; i++)
        {
            c.Fill[i] = Img("cell", c.Root, Vector2.zero, Paper);
            c.Rule[i] = Img("cell rule", c.Root, Vector2.zero, WithAlpha(Paper, .5f));
            c.Label[i] = Txt("cell label", c.Root, string.Empty, bayon, 17, Paper, TextAnchor.MiddleLeft, new Vector2(200f, 22f));
            c.Note[i] = Txt("cell note", c.Root, string.Empty, plex, 11, Paper, TextAnchor.MiddleRight, new Vector2(200f, 14f));
            c.Mark[i] = Img("default mark", c.Root, Vector2.zero, Paper);
        }
        for (var i = 0; i < c.Edge.Length; i++) c.Edge[i] = Img("list keyline", c.Root, Vector2.zero, WithAlpha(Paper, .5f));
        foreach (var image in c.Root.GetComponentsInChildren<Image>(true)) image.sprite = FrontRoomsTouchSprites.Solid();
        c.Root.gameObject.SetActive(false);
        rowCard = c;
    }

    void TickPeek(FrontRoomsTouchLayout L)
    {
        var on = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Settings && controls.SettingsPeek;
        if (!Mathf.Approximately(peekAlpha.Target, on ? 1f : 0f)) peekAlpha.To(on ? 1f : 0f, Dur(on ? .22f : .16f), on ? Ease.OutCubic : Ease.InCubic);
        menuGroup.alpha = 1f - peekAlpha.Current;
        var show = peekAlpha.Current > .001f;
        if (peekLayer.gameObject.activeSelf != show) peekLayer.gameObject.SetActive(show);
        // The phone preview's one call site, now that the peek layer is set for this frame: the column, the peek or none.
        TickPhonePreview();
        controls.PeekCardRect = default;
        controls.PeekCellCount = 0;
        if (!show) return;
        var frame = L.Frame;
        // A phone row's peek: the phone where play raises it, its words beside it, no frame meter (the desktop's, DV:465).
        var phone = phoneAt == peekPhone;
        peekLine.enabled = !phone;
        foreach (var d in peekDashes) d.enabled = !phone;
        var right = false;
        var col = phone ? LayPhoneWords(L, frame, out right) : default;
        if (!phone)
        {
            // The line keeps the HUD's place: 16 pt from the edges, and 16 pt from a rounded corner's curve.
            rowCard.Root.gameObject.SetActive(false);
            TitleOneLine();
            var block = FrontRoomsHandheld.ClearCornerBlock(new Rect(16f, frame.y - 16f - 46f, 320f, 46f));
            var fps = FrontRoomsQuality.MeasuredFps;
            var target = Mathf.Max(1, FrontRoomsQuality.TargetFps);
            peekTitle.rectTransform.anchoredPosition = new Vector2(block.x + 160f, block.yMax - 11f);
            peekLine.text = FrontRoomsLanguage.T("FRAME RATE NOW") + "   " + Mathf.RoundToInt(fps) + " FPS  ·  " + (1000f / Mathf.Max(1f, fps)).ToString("0.0") + " MS";
            peekLine.rectTransform.anchoredPosition = new Vector2(block.x + 160f, block.yMax - 32f);
            var lit = Mathf.Clamp(Mathf.RoundToInt(10f * fps / target), 0, 10);
            for (var i = 0; i < peekDashes.Length; i++)
            {
                peekDashes[i].rectTransform.anchoredPosition = new Vector2(block.x + 7f + i * 17f, block.yMax - 44f);
                peekDashes[i].color = WithAlpha(Paper, (i < lit ? 1f : .2f) * peekAlpha.Current);
            }
        }
        peekTitle.color = WithAlpha(Paper, peekAlpha.Current);
        foreach (var t in peekTitleMore) t.color = WithAlpha(Paper, peekAlpha.Current);
        peekLine.color = WithAlpha(Paper, .8f * peekAlpha.Current);
        rowCard.Group.alpha = peekAlpha.Current;
        // With a pad or the keys, the way back as a chip at the foot, in the HUD's corner rule (a pad's B, A and Y return too); on
        // a phone row at its words' column's foot, from the column's outer edge, with ← → CHANGE while the card shows (chosen by
        // the card itself, so CHANGE fades out with it): beside BACK where the column holds both, else one band above it, so the
        // bar never reaches the phone. A pictures sheet's phone-row peek steps its row with no card (agreed with 设置菜单,
        // 2026-12-05: controls.PicturesPeekSteps, which holds through the fade-out), so there CHANGE shows by the step, laid alike.
        var change = false;
        if (controls.ExternalInput)
        {
            if (col.width > 0f)
            {
                change = rowCard.Root.gameObject.activeSelf || controls.PicturesPeekSteps;
                peekBar.RightToLeft = right;
                peekBar.Tick();
                if (change) { peekBarChange.RightToLeft = right; peekBarChange.Tick(); }
                var cw = change ? peekBarChange.Width : 0f;
                var side = change && peekBar.Width + PeekChipGap + cw <= col.width;
                var w = Mathf.Min(col.width, side ? peekBar.Width + PeekChipGap + cw : peekBar.Width);
                var foot = FrontRoomsHandheld.ClearCornerBlock(new Rect(right ? col.xMax - w : col.xMin, L.SafeBottom + 12f, w, 20f));
                if (side && (foot.xMin < col.xMin - .5f || foot.xMax > col.xMax + .5f))
                {
                    // A rounded corner or a camera pushed the pair past the column (the Duo's outer display): CHANGE goes up after all.
                    side = false;
                    w = Mathf.Min(col.width, peekBar.Width);
                    foot = FrontRoomsHandheld.ClearCornerBlock(new Rect(right ? col.xMax - w : col.xMin, L.SafeBottom + 12f, w, 20f));
                }
                var ax = right ? foot.xMax : foot.xMin;
                // A right-anchored pair reads BACK then CHANGE, CHANGE at the edge (PromptBar's own order); stacked, both at the edge.
                peekBar.Root.anchoredPosition = new Vector2(side && right ? ax - cw - PeekChipGap : ax, foot.center.y);
                if (change)
                {
                    var uw = Mathf.Min(cw, col.width);
                    var up = side ? foot : FrontRoomsHandheld.ClearCornerBlock(new Rect(right ? col.xMax - uw : col.xMin, foot.y + PeekBarStack, uw, 20f));
                    peekBarChange.Root.anchoredPosition = new Vector2(side ? (right ? ax : ax + peekBar.Width + PeekChipGap) : right ? up.xMax : up.xMin, up.center.y);
                }
            }
            else
            {
                var foot = FrontRoomsHandheld.ClearCornerBlock(new Rect(16f, L.SafeBottom + 12f, 240f, 20f));
                peekBar.RightToLeft = false;
                peekBar.Root.anchoredPosition = new Vector2(foot.x, foot.center.y);
                peekBar.Tick();
                // No column beside the phone (a safety net: each listed pictures sheet keeps a column at LARGE, FINAL_DESIGN.md §4.2;
                // the upright Duo inner pose is a narrow sheet, 653 pt < 700, §8): the step still says CHANGE, one band above BACK.
                change = controls.PicturesPeekSteps;
                if (change)
                {
                    peekBarChange.RightToLeft = false;
                    peekBarChange.Tick();
                    var up = FrontRoomsHandheld.ClearCornerBlock(new Rect(16f, foot.y + PeekBarStack, 240f, 20f));
                    peekBarChange.Root.anchoredPosition = new Vector2(up.x, up.center.y);
                }
            }
        }
        peekBar.Group.alpha = controls.ExternalInput ? peekAlpha.Current : 0f;
        peekBarChange.Group.alpha = change ? peekAlpha.Current : 0f;
    }

    /// <summary>The phone rows' preview, as the desktop's DrawPhone (DV:1716-1729): over the whole screen while the peek's layer
    /// shows a phone row's peek (its page latched as it began); else over the column's picture while a phone row is the picture
    /// row, held while the card fades out; else down. The column never shows its picture without its phone: empty while the
    /// peek has it, fading up 0.16 s as it takes it back or as a phone row's picture arrives (at once under Reduce Motion).
    /// Preview is called only when the place, its rect or the page changes: the preview draws itself every frame.</summary>
    void TickPhonePreview()
    {
        var settings = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Settings;
        var peekShown = peekLayer.gameObject.activeSelf;
        RectTransform at = null;
        var page = default(FrontRoomsPhonePage);
        if (peekShown && controls.PeekPhonePage.HasValue) { at = peekPhone; page = controls.PeekPhonePage.Value; }
        else if (!peekShown && columnPage.HasValue && settingsCard.Alpha.Current > .001f) { at = columnPhone; page = columnPage.Value; }
        if (at == peekPhone) columnFade.Snap(0f);
        else if (at == columnPhone && phoneAt != columnPhone && settings)
        {
            if (Reduced) columnFade.Snap(1f); else columnFade.Restart(0f, 1f, .16f, Ease.OutCubic);
        }
        else if (at == null && columnFade.Target < 1f) columnFade.Snap(1f);
        if (at == null)
        {
            // A group switch's leaving column keeps its phone while it leaves (the desktop's DrawPhone): it goes once the
            // column's parts are home (SPEC §8.6).
            if (!columnLent || phoneAt != columnPhone) DropPhonePreview();
        }
        else if (at != phoneAt || at.rect != phoneRect || page != phonePage)
        {
            FrontRoomsPhoneView.Preview(at, at.rect, page);
            phoneAt = at;
            phoneRect = at.rect;
            phonePage = page;
        }
        peekPhoneGroup.alpha = peekAlpha.Current;
        // While a group switch deals a tablet's column in, card 0's alpha over a phone row's own arrival fade (the desktop's
        // detailFade times the deal in AnimateSwitch; SPEC §8.6).
        detailGroup.alpha = (columnPage.HasValue ? columnFade.Current : 1f) * columnDealAlpha;
    }

    // Preview(null) only on a change, as the desktop's phoneUp guard (DV:1724-1728): never every frame.
    void DropPhonePreview()
    {
        if (phoneAt == null) return;
        FrontRoomsPhoneView.Preview(null, default);
        phoneAt = null;
    }

    // A phone row's peek (FINAL_DESIGN.md §3.3): the title and the ROW CARD in the free column beside the phone, 12 pt from what
    // the preview drew solid and, where the column then still holds them, from play's handset raised in the paused world (a phone
    // up at the pause, contract A13); else they may cross that handset's plastic, never a glass. Returns the column (empty: none).
    Rect LayPhoneWords(FrontRoomsTouchLayout L, Vector2 frame, out bool right)
    {
        var row = controls.PeekRow;
        var card = PeekRowCard && !L.SettingsPictures && row != null && row.Visual && row.PhonePage.HasValue
            && row.Key != FrontRoomsSettingsMenu.Key.PhoneReduce && row.Options != null && row.Options.Length >= 2;
        var need = card ? RowCardNeed(row) : 100f;
        var keep = PreviewKeepOut(frame);
        var col = WordsColumn(L, frame, keep, out right);
        if (FrontRoomsPhone.Active && !FrontRoomsPhoneView.DrawBezel && FrontRoomsPhone.Lift > .001f && !FrontRoomsPhone.Docked)
        {
            var k = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
            var body = FrontRoomsPhone.BodyRect;
            var both = keep.width > 0f
                ? Rect.MinMaxRect(Mathf.Min(keep.xMin, body.xMin / k), keep.yMin, Mathf.Max(keep.xMax, body.xMax / k), keep.yMax)
                : Rect.MinMaxRect(body.xMin / k, 0f, body.xMax / k, frame.y);
            var wide = WordsColumn(L, frame, both, out var bothRight);
            if (wide.width >= need) { col = wide; right = bothRight; }
        }
        if (col.width < 44f)
        {
            rowCard.Root.gameObject.SetActive(false);
            TitleOneLine();
            var corner = FrontRoomsHandheld.ClearCornerBlock(new Rect(16f, frame.y - 16f - 46f, 320f, 46f));
            peekTitle.rectTransform.anchoredPosition = new Vector2(corner.x + 160f, corner.yMax - 11f);
            return default;
        }
        var under = LayPhoneTitle(col, right);
        if (card && col.width >= need) LayRowCard(row, col, under - TitleGap, right);
        else rowCard.Root.gameObject.SetActive(false);
        return col;
    }

    // What the preview drew under the peek's node, frame points: its solid parts (alpha .5 or more: the plastic, the antenna, the
    // glass; not the .42 shadow under them), read from their rects, so Measure's place and the body's box come with them.
    Rect PreviewKeepOut(Vector2 frame)
    {
        var min = new Vector2(float.MaxValue, float.MaxValue);
        var max = new Vector2(float.MinValue, float.MinValue);
        peekPhone.GetComponentsInChildren(false, phoneParts);
        var origin = root.rect.min;
        foreach (var g in phoneParts)
        {
            if (!g.enabled || g.color.a < .5f) continue;
            g.rectTransform.GetWorldCorners(partCorners);
            for (var i = 0; i < 4; i++)
            {
                var p = (Vector2)root.InverseTransformPoint(partCorners[i]) - origin;
                min = Vector2.Min(min, p);
                max = Vector2.Max(max, p);
            }
        }
        if (min.x > max.x) return default;
        return Rect.MinMaxRect(Mathf.Max(0f, min.x), Mathf.Max(0f, min.y), Mathf.Min(frame.x, max.x), Mathf.Min(frame.y, max.y));
    }

    // The free column beside the phone: left or right of keep (12 pt off), the wider (ties within 1 pt: left), from the HUD's corner block
    // (16 pt from the edges, a curve or a camera), inside the bleed safe area sideways, at most 320 pt; empty under 44 pt.
    Rect WordsColumn(FrontRoomsTouchLayout L, Vector2 frame, Rect keep, out bool right)
    {
        right = false;
        var y = frame.y - 16f - 46f;
        var lb = FrontRoomsHandheld.ClearCornerBlock(new Rect(16f, y, WordsColumnMax, 46f));
        var rb = FrontRoomsHandheld.ClearCornerBlock(new Rect(frame.x - 16f - WordsColumnMax, y, WordsColumnMax, 46f));
        var safe = L.SafeRect;
        var lx = Mathf.Max(lb.xMin, safe.xMin);
        var rx = Mathf.Min(rb.xMax, safe.xMax);
        var lw = Mathf.Min(WordsColumnMax, (keep.width > 0f ? keep.xMin - WordsGap : frame.x) - lx);
        var rw = Mathf.Min(WordsColumnMax, rx - (keep.width > 0f ? keep.xMax + WordsGap : 0f));
        if (Mathf.Max(lw, rw) < 44f) return default;
        var bottom = L.SafeBottom + 12f;
        if (lw >= rw - 1f) return Rect.MinMaxRect(lx, bottom, lx + lw, lb.yMax);
        right = true;
        return Rect.MinMaxRect(rx - rw, bottom, rx, rb.yMax);
    }

    // GRAPHICS' title, and a phone row's with no room beside it: one line, 17 pt, its box 320 x 22 (TV's own since 10-24).
    void TitleOneLine()
    {
        SetTitleLine(peekTitle, FrontRoomsLanguage.T(PeekTitleText), 17, TextAnchor.UpperLeft, new Vector2(320f, 22f));
        foreach (var t in peekTitleMore) t.enabled = false;
    }

    // Rule W: the title on one line where the column holds it; else PREVIEW over TAP ANYWHERE TO RETURN (split where every table
    // has its "  ·  "), 17 pt down to 14; the second part wraps only past that. To the column's outer edge. Returns the y under it.
    float LayPhoneTitle(Rect col, bool right)
    {
        var full = FrontRoomsLanguage.T(PeekTitleText);
        if (full != titleOf || !Mathf.Approximately(col.width, titleWidth))
        {
            titleOf = full;
            titleWidth = col.width;
            titleSize = 17;
            titleParts.Clear();
            if (FrontRoomsSettingsMenu.TextWidth(full, 17f, false) <= col.width) titleParts.Add(full);
            else
            {
                var cut = full.IndexOf("  ·  ", System.StringComparison.Ordinal);
                var head = cut >= 0 ? full.Substring(0, cut) : full;
                var tail = cut >= 0 ? full.Substring(cut + 5) : string.Empty;
                titleSize = 14;
                for (var s = 17; s > 14; s--)
                    if (Mathf.Max(FrontRoomsSettingsMenu.TextWidth(head, s, false), FrontRoomsSettingsMenu.TextWidth(tail, s, false)) <= col.width) { titleSize = s; break; }
                titleParts.Add(head);
                if (tail.Length > 0) WrapInto(titleParts, tail, titleSize, col.width);
            }
        }
        var size = titleSize;
        var pitch = TitlePitch * size / 17f;
        var anchor = right ? TextAnchor.MiddleRight : TextAnchor.MiddleLeft;
        var lines = Mathf.Min(titleParts.Count, peekTitleMore.Length + 1);
        for (var i = 0; i <= peekTitleMore.Length; i++)
        {
            var t = i == 0 ? peekTitle : peekTitleMore[i - 1];
            t.enabled = i < lines;
            if (i >= lines) continue;
            SetTitleLine(t, titleParts[i], size, anchor, new Vector2(col.width, pitch));
            t.rectTransform.anchoredPosition = new Vector2(col.center.x, col.yMax - pitch * (i + .5f));
        }
        return col.yMax - pitch * lines;
    }

    // A line of the title at a size in pt: the language's face at its label scale (FrontRoomsLanguage.Dress), no wrap.
    static void SetTitleLine(Text t, string text, int size, TextAnchor anchor, Vector2 box)
    {
        var px = Mathf.Max(1, Mathf.RoundToInt(size * FrontRoomsLanguage.Current.LabelScale));
        if (t.text != text) t.text = text;
        if (t.fontSize != px) t.fontSize = px;
        t.alignment = anchor;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.rectTransform.sizeDelta = box;
    }

    // Greedy lines of a label at a size: broken after a space or a hyphen where it has them (the space dropped, the hyphen kept:
    // TELEFON- / TEXTGRÖSSE), never inside a word; else between characters (CJK). Its measure is the sheet's own.
    static void WrapInto(List<string> lines, string s, int size, float width)
    {
        var words = s.IndexOf(' ') >= 0 || s.IndexOf('-') >= 0;
        var cur = string.Empty;
        var i = 0;
        while (i < s.Length)
        {
            var j = i + 1;
            if (words)
            {
                j = i;
                while (j < s.Length && s[j] != ' ' && s[j] != '-') j++;
                if (j < s.Length && s[j] == '-') j++;
            }
            var piece = s.Substring(i, j - i);
            i = j < s.Length && s[j] == ' ' ? j + 1 : j;
            if (piece.Length == 0) continue;
            var glue = cur.Length == 0 || !words || cur[cur.Length - 1] == '-' ? string.Empty : " ";
            var next = cur + glue + piece;
            if (cur.Length > 0 && FrontRoomsSettingsMenu.TextWidth(next, size, false) > width) { lines.Add(cur); cur = piece; }
            else cur = next;
        }
        if (cur.Length > 0) lines.Add(cur);
    }

    // The sheet's label rule (FitText 17 to 13) for a name with room below it: one line at the largest size from max down to
    // min that holds it; else two lines at the largest size that holds two (WrapInto); else min, in as many lines as it takes.
    // Returns the size; lines holds the lines.
    static int FitLines(List<string> lines, string s, float width, int max, int min)
    {
        lines.Clear();
        for (var size = max; size >= min; size--)
            if (FrontRoomsSettingsMenu.TextWidth(s, size, false) <= width) { lines.Add(s); return size; }
        for (var size = max; size >= min; size--)
        {
            lines.Clear();
            WrapInto(lines, s, size, width);
            if (lines.Count <= 2) return size;
        }
        return min;
    }

    static string NoteOf(FrontRoomsSettingsMenu.Row row, int i) =>
        row.Notes != null && i >= 0 && i < row.Notes.Length && row.Notes[i] != null ? row.Notes[i] : string.Empty;

    // The narrowest card that holds the row's choices in two-line cells (label over note): under it, no card.
    static float RowCardNeed(FrontRoomsSettingsMenu.Row row)
    {
        var w = 0f;
        for (var i = 0; i < row.Options.Length; i++)
        {
            w = Mathf.Max(w, FrontRoomsSettingsMenu.TextWidth(row.Options[i], 17f, false));
            var note = NoteOf(row, i);
            if (note.Length > 0) w = Mathf.Max(w, FrontRoomsSettingsMenu.TextWidth(note, 11f, true));
        }
        return Mathf.Max(100f, Mathf.Ceil(CardPadL + CellIn + w + CellIn + CardPadR));
    }

    // A text's lines at a pitch in pt whatever its language's face (Bayon's own line is 1.81 em, Oswald's 1.48, Noto's 1.45).
    static void SetLinePitch(Text t, float pitch)
    {
        var f = t.font;
        var natural = f != null && f.fontSize > 0 ? f.lineHeight * t.fontSize / (float)f.fontSize : t.fontSize * 1.2f;
        t.lineSpacing = natural > .01f ? pitch / natural : 1f;
    }

    static void PlaceRect(Graphic g, Rect r)
    {
        g.rectTransform.sizeDelta = r.size;
        g.rectTransform.anchoredPosition = r.center;
    }

    // The ROW CARD for the peek's row under its title, laid every frame from the row as it is now (its value, kind and options can
    // change while it shows: a Duo fold reads PHONE TEXT SIZE again); its cells go to the touch hit test while the peek is up.
    void LayRowCard(FrontRoomsSettingsMenu.Row row, Rect col, float top, bool right)
    {
        var c = rowCard;
        var n = Mathf.Min(row.Options.Length, c.Fill.Length);
        var cw = Mathf.Min(col.width, CardMax);
        var inner = cw - CardPadL - CardPadR;
        var two = false;
        for (var i = 0; i < n; i++)
        {
            var note = NoteOf(row, i);
            if (note.Length > 0 && CellIn + FrontRoomsSettingsMenu.TextWidth(row.Options[i], 17f, false) + CellNoteGap
                + FrontRoomsSettingsMenu.TextWidth(note, 11f, true) + CellIn > inner) two = true;
        }
        // The name as the sheet's labels: one line from 17 down to 13 pt, else two at the largest size that holds two (never
        // broken inside a word), else 13; its lines at the title's pitch for its size, and the card grows with them.
        if (row.Label != cardNameOf || !Mathf.Approximately(inner, cardNameWidth) || FrontRoomsLanguage.Current != cardNameLanguage)
        {
            cardNameOf = row.Label;
            cardNameWidth = inner;
            cardNameLanguage = FrontRoomsLanguage.Current;
            cardNameSize = FitLines(nameParts, row.Label, inner, 17, 13);
            cardNameLines = Mathf.Max(1, nameParts.Count);
            cardNameText = cardNameLines == 1 ? row.Label : string.Join("\n", nameParts);
        }
        var namePitch = CardNameH * cardNameSize / 17f;
        var nameH = Mathf.Max(CardNameH, cardNameLines * namePitch);
        var h = CardPadV + nameH + CardNameGap + CardPadV;
        for (var i = 0; i < n; i++) h += two && NoteOf(row, i).Length > 0 ? CellTwo : CellOne;
        // It gives way to a camera or a corner as the sheet's blocks do.
        var card = FrontRoomsHandheld.ClearRect(new Rect(right ? col.xMax - cw : col.xMin, top - h, cw, h), false, 12f, FrontRoomsHandheld.HudCornerGap);
        c.Root.gameObject.SetActive(true);
        PlaceRect(c.Body, card);
        PlaceRect(c.Wash, card);
        PlaceRect(c.Bar, new Rect(card.x, card.y, 4f, card.height));
        var il = card.x + CardPadL;
        var y = card.yMax - CardPadV;
        SetTitleLine(c.Name, cardNameText, cardNameSize, TextAnchor.MiddleLeft, new Vector2(inner, nameH));
        SetLinePitch(c.Name, namePitch);
        PlaceRect(c.Name, new Rect(il, y - nameH, inner, nameH));
        y -= nameH + CardNameGap;
        var listTop = y;
        var pressed = controls.PressedPeekCell;
        for (var i = 0; i < c.Fill.Length; i++)
        {
            var shown = i < n;
            c.Fill[i].enabled = shown;
            c.Rule[i].enabled = shown;
            c.Label[i].enabled = shown;
            c.Note[i].enabled = shown;
            c.Mark[i].enabled = false;
            if (!shown) continue;
            var note = NoteOf(row, i);
            var tall = two && note.Length > 0;
            var cell = new Rect(il, y - (tall ? CellTwo : CellOne), inner, tall ? CellTwo : CellOne);
            var current = i == row.Index;
            var ink = current ? Ink : Paper;
            c.Fill[i].color = WithAlpha(Paper, current ? 1f : pressed == i ? .12f : 0f);
            PlaceRect(c.Fill[i], cell);
            PlaceRect(c.Rule[i], new Rect(il, cell.yMax - 1f, inner, 1f));
            if (c.Label[i].text != row.Options[i]) c.Label[i].text = row.Options[i];
            c.Label[i].color = WithAlpha(ink, current ? 1f : .75f);
            PlaceRect(c.Label[i], new Rect(il + CellIn, tall ? cell.yMax - 28f : cell.y, inner - 2f * CellIn, tall ? 22f : cell.height));
            if (c.Note[i].text != note) c.Note[i].text = note;
            c.Note[i].alignment = tall ? TextAnchor.MiddleLeft : TextAnchor.MiddleRight;
            c.Note[i].color = WithAlpha(ink, current ? .75f : .5f);
            var noteY = tall ? cell.yMax - 37f : cell.center.y;
            PlaceRect(c.Note[i], new Rect(il + CellIn, noteY - 7f, inner - 2f * CellIn, 14f));
            // The default's note underlined, as on the sheet's second line.
            if (i == row.DefaultIndex && note.Length > 0)
            {
                var nw = Mathf.Ceil(FrontRoomsSettingsMenu.TextWidth(note, 11f, true));
                c.Mark[i].enabled = true;
                c.Mark[i].color = WithAlpha(ink, current ? .5f : .6f);
                PlaceRect(c.Mark[i], new Rect(tall ? il + CellIn : il + inner - CellIn - nw, noteY - 8.5f, nw, 1f));
            }
            controls.PeekCellRects[i] = cell;
            y = cell.y;
        }
        PlaceRect(c.Edge[0], new Rect(il, y, 1f, listTop - y));
        PlaceRect(c.Edge[1], new Rect(il + inner - 1f, y, 1f, listTop - y));
        PlaceRect(c.Edge[2], new Rect(il, y, inner, 1f));
        if (!controls.SettingsPeek) return;
        controls.PeekCardRect = card;
        controls.PeekCellCount = n;
    }

    /// <summary>The GRAPHICS preview: the game camera alone (no HUD) into a texture, at the current settings.</summary>
    void RenderPreview()
    {
        var cam = controls.Host != null ? controls.Host.BackdropCamera : null;
        if (!previewWanted || cam == null || !cam.isActiveAndEnabled)
        {
            // Held, not freed, while the card or the menus fade out over it (the sheet closing, a peek starting): its last frame
            // fades with them instead of an empty or white card; freed once they are gone.
            var fading = settingsCard.Alpha.Current > .001f && menuGroup.alpha > .001f
                && (controls.CurrentMenuState != FrontRoomsTouchControls.MenuState.Settings || controls.SettingsPeek);
            // Held too while a group switch's leaving column has the picture's parts: it leaves with the last frame drawn
            // (SPEC §8.6, the desktop's DrawDetail).
            if (!fading && !columnLent) ReleasePreview();
            return;
        }
        // The warm pass moves the game camera itself (its startup pass, or a re-warm under the sheet): while
        // FrontRoomsWarmPass.Running reads true the picture keeps its last frame, no render and no release (游戏视觉 12-05
        // 10:08, read directly; the desktop sheet's RenderPreview holds its picture the same way).
        if (FrontRoomsWarmPass.Running) return;
        var size = preview.rectTransform.sizeDelta * Mathf.Max(1f, FrontRoomsHandheld.PointScale);
        var w = Mathf.Clamp(Mathf.RoundToInt(size.x), 32, 960);
        var h = Mathf.Clamp(Mathf.RoundToInt(size.y), 18, 720);
        var urp = UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline as UnityEngine.Rendering.Universal.UniversalRenderPipelineAsset;
        var msaa = urp != null ? Mathf.Max(1, urp.msaaSampleCount) : 1;
        if (previewRt == null || previewRt.width != w || previewRt.height != h || previewRt.antiAliasing != msaa)
        {
            ReleasePreview();
            previewRt = new RenderTexture(w, h, 24, RenderTextureFormat.ARGB32) { name = "Settings preview", antiAliasing = msaa };
            previewRt.Create();
            preview.texture = previewRt;
        }
        var previous = cam.targetTexture;
        try
        {
            cam.targetTexture = previewRt;
            cam.Render();
            // A frame is in it: the picture shows (clear until then).
            preview.color = Color.white;
        }
        finally
        {
            cam.targetTexture = previous;
        }
    }

    void ReleasePreview()
    {
        if (preview != null) { preview.texture = null; preview.color = Color.clear; }
        if (previewRt == null) return;
        previewRt.Release();
        Destroy(previewRt);
        previewRt = null;
    }

    RowView MakeRow(bool header)
    {
        var r = new RowView { Header = header };
        r.Rect = Node(header ? "Section" : "Row", cardRoot, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, header ? 18f : FrontRoomsTouchLayout.SettingsRowHeight), false);
        r.Group = r.Rect.gameObject.AddComponent<CanvasGroup>();
        if (header)
        {
            r.Label = Txt("label", r.Rect, string.Empty, plex, 11, Muted, TextAnchor.MiddleLeft, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, 16f));
            return r;
        }
        r.Pressed = Img("pressed", r.Rect, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth + 16f, FrontRoomsTouchLayout.SettingsRowHeight), WithAlpha(Paper, 0f));
        r.Pressed.sprite = FrontRoomsTouchSprites.Solid();
        // An open row's paper underlay (7 %), from its bar to its right end.
        r.Underlay = Img("underlay", r.Rect, Vector2.zero, WithAlpha(Paper, 0f));
        r.Underlay.sprite = FrontRoomsTouchSprites.Solid();
        r.Divider = Img("divider", r.Rect, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, 1f), WithAlpha(Paper, .08f));
        r.Divider.sprite = FrontRoomsTouchSprites.Solid();
        r.Divider.rectTransform.anchoredPosition = new Vector2(0f, -FrontRoomsTouchLayout.SettingsRowHeight * .5f + .5f);
        r.Label = Txt("label", r.Rect, string.Empty, bayon, 17, Paper, TextAnchor.MiddleLeft, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, 22f));
        r.ValueA = Txt("value A", r.Rect, string.Empty, bayon, 17, Paper, TextAnchor.MiddleRight, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, 22f));
        r.ValueB = Txt("value B", r.Rect, string.Empty, bayon, 17, Paper, TextAnchor.MiddleRight, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, 22f));
        r.ChevronLeft = Txt("chevron left", r.Rect, "‹", bayon, 17, Muted, TextAnchor.MiddleCenter, new Vector2(12f, 22f));
        r.ChevronRight = Txt("chevron right", r.Rect, "›", bayon, 17, Muted, TextAnchor.MiddleCenter, new Vector2(12f, 22f));
        // The second line hangs from the row's top, so the row grows under it and nothing in it moves.
        r.Line = Node("second line", r.Rect, Vector2.zero, false);
        r.Line.anchorMin = new Vector2(0f, 1f);
        r.Line.anchorMax = new Vector2(1f, 1f);
        r.Line.pivot = new Vector2(.5f, 1f);
        r.Line.sizeDelta = Vector2.zero;
        r.Line.anchoredPosition = Vector2.zero;
        r.Line.gameObject.SetActive(false);
        // The name at the open size, waiting beside the resting one: it grows from its left end on the first line's centre line.
        r.LabelOpen = Txt("label open", r.Rect, string.Empty, bayon, OpenLabelSize, Paper, TextAnchor.MiddleLeft, new Vector2(FrontRoomsTouchLayout.SettingsColumnWidth, 30f));
        var lt = r.LabelOpen.rectTransform;
        lt.anchorMin = lt.anchorMax = new Vector2(0f, 1f);
        lt.pivot = new Vector2(0f, .5f);
        r.LabelOpen.enabled = false;
        // Its own 4 pt bar at its left, over everything in it: it leads the open and folds with the row.
        r.Bar = Img("bar", r.Rect, new Vector2(4f, FrontRoomsTouchLayout.SettingsRowHeight), WithAlpha(Accent, 0f));
        r.Bar.sprite = FrontRoomsTouchSprites.Solid();
        return r;
    }

    void TickMenus(FrontRoomsTouchLayout L)
    {
        var state = controls.CurrentMenuState;
        var confirm = controls.RestartConfirmationOpen;
        var entered = state != lastState;
        var confirmChanged = confirm != lastConfirm;
        var now = FrontRoomsTouchMotion.Now;

        // The wash: the desktop pause wash, over the room.
        var washed = state == FrontRoomsTouchControls.MenuState.Paused || state == FrontRoomsTouchControls.MenuState.Settings || state == FrontRoomsTouchControls.MenuState.Caught;
        if (entered)
        {
            var caught = state == FrontRoomsTouchControls.MenuState.Caught;
            // From play into a card: freeze this frame under the frost (pause ↔ settings keeps the one it has). ESC 2: a reopen
            // while the glass is still lifting keeps the frost it has (no new capture, nothing changes under the glass: the sheet
            // or the pause card); CAUGHT in that lift still freezes its own frame, as before (land_escsheet check, 12-05).
            var glassUp = washAlpha.Current > .001f && (frostTexture != null || veilOpaque) && !caught;
            if (washed && !Washed(lastState) && !glassUp) CaptureFrost();
            if (washed && !Washed(lastState))
            {
                // ESC 2: the sheet, the pause card or CAUGHT from play: the glass in over 0.32 s, OutCubic, from where it stands,
                // on the switch clock (DESIGN §11.1; the pause card's 0.24 s and CAUGHT's 0.42 s are gone).
                glassMode = 1;
                glassFrom = washAlpha.Current;
                glassAt = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
            }
            else if (!washed && Washed(lastState))
            {
                // ESC 2: back to play (or the title): the glass holds on the press frame (the cover drops first), then lifts
                // a0 (1 - u/0.32)^2.5 (DESIGN §11.4).
                glassMode = 2;
                glassFrom = washAlpha.Current;
                glassAt = now;
            }
            else if (washed)
            {
                // One washed screen to another (the pause card ↔ the sheet): as before.
                glassMode = 0;
                washAlpha.To(1f, Dur(caught ? .42f : .24f), Ease.OutCubic);
            }
        }
        if (glassMode != 0) washAlpha.Snap(GlassAlpha(now));
        // The frost fades in over the live frame it froze, so it reads as the room frosting over.
        frostGroup.alpha = washAlpha;
        frostFrame.enabled = frostTexture != null;
        // No frame to freeze (no camera): the opaque paper wash it replaces. Settings turns the frost into black glass:
        // the paper veil and its texture crossfade to black over the frozen room, and the card dissolves into it.
        var settingsNow = state == FrontRoomsTouchControls.MenuState.Settings && !confirm;
        // ESC 2: the sheet from play brings the black glass itself in, on the glass's 0.32 s (the approved clip's glass is the frozen
        // frame under 86 % black, no paper: a paper veil cross-fading under a 0.32 s dissolve would read as a pale fog first); back
        // to play the black holds while the glass lifts, and turns back to paper once the glass is gone (the pause card's, CAUGHT's).
        var sheetToPlay = entered && !washed && lastState == FrontRoomsTouchControls.MenuState.Settings;
        if (entered && settingsNow && !Washed(lastState)) settingsDark.Snap(1f);
        else if ((entered || confirmChanged) && !sheetToPlay) settingsDark.To(settingsNow ? 1f : 0f, Dur(.24f), settingsNow ? Ease.OutCubic : Ease.InCubic);
        if (!washed && washAlpha.Current <= .001f && settingsDark.Target != 0f) settingsDark.Snap(0f);
        // No frame because the warm pass had the camera at the press (veilOpaque): both ends of the crossfade opaque.
        frostVeil.color = Color.Lerp(WithAlpha(WashColor, frostTexture != null ? FrostVeil : veilOpaque ? 1f : .98f),
            WithAlpha(CardColor, veilOpaque ? 1f : SettingsVeil), settingsDark);
        frostPaper.color = WithAlpha(Color.white, 1f - settingsDark);
        // ESC 2: through the frame's fade too, so a sheet opening over the paper (from the pause card) never shows its card on the
        // press frame before the frame has begun (1 at rest: as before).
        if (settingsCardImage != null) settingsCardImage.color = WithAlpha(CardColor, .88f * (1f - settingsDark) * Pa(FrameSeen(now)));
        var frame = L.Frame;
        frostPaper.uvRect = new Rect(0f, 0f, frame.x / FrostTileWidth, frame.y / (FrostTileWidth * 1.5f));
        if (!washed && washAlpha.Current <= .001f && (frostTexture != null || veilOpaque)) ReleaseFrost();

        var paused = state == FrontRoomsTouchControls.MenuState.Paused;
        if (entered || confirmChanged)
        {
            // Pause: title, meta, legend, chips rise into place, staggered (alpha only under Reduce Motion).
            // The sheet is the pause (Red, 2026-10-24); END RUN's question brings the old card's title, run line and chips back
            // over the frost: CANCEL · RESTART, QUIT TO TITLE under them.
            var settings = state == FrontRoomsTouchControls.MenuState.Settings;
            var asking = (paused || settings) && confirm;
            var caughtState = state == FrontRoomsTouchControls.MenuState.Caught;
            // ESC 2 · the menu cards (DESIGN §11, layouts unchanged): the pause card and CAUGHT to and from play are dealt: the frame
            // (PAUSED, its meta line and legends; CAUGHT and its subtitle) fades in place, the chips and lines come from the right as
            // cards and go back right on the way out (StartMenuMotion, TickMenuMotion), over the glass above. Any other change (the
            // pause card ↔ the sheet, the END RUN question) takes their items as before, from where they stand (EndMenuMotion).
            var menuIn = entered && !Washed(lastState) && ((paused && !confirm) || caughtState);
            var menuOut = entered && !Washed(state) && ((lastState == FrontRoomsTouchControls.MenuState.Paused && !lastConfirm)
                || lastState == FrontRoomsTouchControls.MenuState.Caught);
            var menuMoves = menuIn || menuOut;
            if (caughtState && entered) StartCaught();
            if (menuMoves)
                StartMenuMotion(menuIn ? (paused ? 1 : 2) : lastState == FrontRoomsTouchControls.MenuState.Paused ? 1 : 2, menuIn, now);
            else if (menuScreen == 1 || menuScreen == 2) EndMenuMotion();
            if (!menuMoves)
            {
                Show(pauseTitle, paused || asking, .04f, 18f);
                Show(pauseMeta, paused || asking, .07f, 12f);
                Show(legendA, paused && !confirm, .10f, 10f);
                Show(legendB, paused && !confirm, .13f, 10f);
                ShowChip(FrontRoomsTouchControls.Button.Resume, paused && !confirm, .16f);
                ShowChip(FrontRoomsTouchControls.Button.Settings, paused && !confirm, .19f);
            }
            Show(confirmText, asking, .04f, 8f);
            // ESC 2: the sheet's own way in and out, any of them (the pause button, a keyboard's Esc, a pad's Menu or B, RESUME, a
            // tap on the frost): its two chips fade in place with the frame (TickSettings), no rise, no pop; the END RUN question's
            // and the pause card's chips as before.
            var sheetIn = settings && entered && !confirm;
            var sheetOut = !settings && entered && lastState == FrontRoomsTouchControls.MenuState.Settings;
            var sheetChips = sheetIn || (sheetOut && !paused && !lastConfirm);
            if (!sheetChips) chipsByFrame = false;
            if (sheetChips) SheetChip(FrontRoomsTouchControls.Button.Restart, sheetIn);
            else if (!menuMoves) ShowChip(FrontRoomsTouchControls.Button.Restart, (paused || settings) && !confirm, settings ? .1f : .22f);
            // QUIT TO TITLE sits under the row so it cannot be confused with RESTART.
            if (!menuMoves) ShowChip(FrontRoomsTouchControls.Button.ReturnTitle, (paused && !confirm) || asking, asking ? .11f : .25f);
            ShowChip(FrontRoomsTouchControls.Button.RestartCancel, asking, .05f);
            ShowChip(FrontRoomsTouchControls.Button.RestartConfirm, asking, .08f);

            // ESC 2: the sheet opening is a deal from the right with no old hand (a close's old hand still leaving finishes: the
            // switch's ordinary case), its close that hand going back right (TickSettings). The card neither dissolves nor scales:
            // it is there from the press frame and stays until its rows and its frame are gone. The END RUN question as before.
            if (settings && entered) settingsOpenedAt = now;
            if (sheetIn) OpenSheet(now);
            else if (sheetOut) CloseSheet(now, sheetChips);
            else
            {
                Show(settingsCard, settings && !confirm, 0f, 0f, settings ? .97f : 1f);
                if (settings && !confirm) frameFrom = frameTo = 1f;
            }
            if (sheetChips) SheetChip(FrontRoomsTouchControls.Button.SettingsClose, sheetIn);
            else ShowChip(FrontRoomsTouchControls.Button.SettingsClose, settings && !confirm, .08f);

            if (!menuMoves)
            {
                Show(caughtTitle, caughtState, .08f, -12f);
                // 80 ms after the title, with the same drop.
                Show(caughtSubtitle, caughtState, .16f, -12f);
                for (var i = 0; i < 4; i++)
                {
                    Show(caughtNumbers[i], caughtState, .18f + i * .04f, 8f);
                    Show(caughtLabels[i], caughtState, .2f + i * .04f, 8f);
                }
                Show(caughtRule, caughtState, .3f, 0f);
                Show(caughtLine, caughtState, .34f, 6f);
                // TR5: the alarm log's lines after the sentence, before TRY AGAIN (§F4).
                for (var i = 0; i < caughtLogs.Length; i++) Show(caughtLogs[i], caughtState && i < caughtLogCount, .38f + i * .04f, 6f);
                // TRY AGAIN waits: a thumb still pressed from the chase must not restart by accident.
                ShowChip(FrontRoomsTouchControls.Button.TryAgain, caughtState, .6f);
            }

            if (state == FrontRoomsTouchControls.MenuState.Title && entered) titleShownAt = now + 3f;
            // ESC 2: TAP TO START leaves the title as one card going back right (DESIGN §11.3, §11.4).
            if (state != FrontRoomsTouchControls.MenuState.Title && titlePrompt.Shown)
            {
                if (entered && lastState == FrontRoomsTouchControls.MenuState.Title) StartMenuMotion(3, false, now);
                else Show(titlePrompt, false, 0f, 0f);
            }
            lastState = state;
            lastConfirm = confirm;
        }

        // Positions (Figma screen masters, centred on the frame).
        Place(pauseTitle, L.FromMaster(437f, 74f));
        Place(pauseMeta, L.FromMaster(437f, 114f));
        Place(legendA, L.FromMaster(437f, 161f));
        Place(legendB, L.FromMaster(437f, 197f));
        Place(confirmText, L.FromMaster(437f, 180f));
        if (paused)
        {
            pauseMetaText.text = controls.Host != null ? controls.Host.PauseMeta : string.Empty;
            UpdateLegend(pauseLegend, L.MenuWidth);
            if (L.CompactMenus)
            {
                Place(legendA, L.FromMaster(437f, 151f + (pauseLegend.RowsA - 1) * 14f));
                Place(legendB, L.FromMaster(437f, 151f + pauseLegend.RowsA * 28f + 8f + (pauseLegend.RowsB - 1) * 14f));
            }
        }
        // TR5: the caught sentence and its alarm log as drawn, before the chips: TRY AGAIN sits under the log (TC's Caught chip).
        MeasureCaught(L);
        foreach (var pair in chips)
        {
            if (controls.TryGetChipBase(pair.Key, out var center, out var size) && controls.TryGetChip(pair.Key, out var cleared, out _))
            {
                pair.Value.Base = center;
                var hidden = pair.Value.Alpha.Current < .01f && !pair.Value.Shown;
                GiveWay(pair.Value.GiveX, cleared.x - center.x, hidden);
                GiveWay(pair.Value.GiveY, cleared.y - center.y, hidden);
            }
            if (size.x > 0f) pair.Value.Rect.sizeDelta = size;
            var pressed = controls.PressedButton == pair.Key;
            pair.Value.Scale.To(pressed ? .94f : 1f, Dur(pressed ? .07f : .16f), pressed ? Ease.OutCubic : Ease.OutBackSoft);
            // A pad's or a keyboard's focus is yellow with the word in ink, as on the desktop sheet.
            var focused = controls.FocusChip == pair.Key;
            chipFills[pair.Key].color = focused ? Accent
                : DarkChip(pair.Key) ? (pressed ? Color.Lerp(CardColor, Paper, .12f) : CardColor)
                : KeylineChip(pair.Key) ? WithAlpha(Paper, pressed ? .12f : 0f)
                : (pressed ? Color.Lerp(Accent, Ink, .08f) : Accent);
            if (chipLabels.TryGetValue(pair.Key, out var label)) label.color = focused ? Ink : DarkChip(pair.Key) || KeylineChip(pair.Key) ? Paper : Ink;
        }
        // Four columns on the authored phone master, down to a 600 pt column; two readable rows under it (平面视觉 FIX_CARD_VL217 §F4).
        // TR5: every place through the card's own centre and scale (FrontRoomsTouchLayout.Caught); the log's lines 21 pt apart from
        // its top, each as wide as the block and centred, so the block is centred by its widest line.
        var card = L.Caught(controls.CaughtSentenceHeight, controls.CaughtLogRows);
        Place(caughtTitle, card.At(437f, 64f));
        Place(caughtSubtitle, card.At(437f, 97f));
        var statColumns = L.CaughtTwoRows ? 2 : 4;
        var statWidth = L.MenuWidth / statColumns;
        for (var i = 0; i < 4; i++)
        {
            var x = 437f - L.MenuWidth * .5f + statWidth * (i % statColumns + .5f);
            var row = i / statColumns;
            Place(caughtNumbers[i], card.At(x, 135f + row * 60f));
            Place(caughtLabels[i], card.At(x, 164f + row * 60f));
            caughtNumbers[i].Rect.sizeDelta = new Vector2(statWidth - 8f, 30f);
            caughtLabels[i].Rect.sizeDelta = new Vector2(statWidth - 8f, 20f);
            FitText(caughtLabels[i].Rect.GetComponent<Text>(), 17, 14);
        }
        Place(caughtRule, card.At(437f, L.CaughtTwoRows ? 256f : 196f));
        Place(caughtLine, new Vector2(card.X, card.Sentence));
        caughtRule.Rect.sizeDelta = new Vector2(Mathf.Min(718f, L.MenuWidth - 16f), 1f);
        var logTop = card.LogTop;
        for (var i = 0; i < caughtLogs.Length; i++)
        {
            var height = FrontRoomsTouchLayout.CaughtLogPitch * Mathf.Max(1, caughtLogRows[i]);
            caughtLogs[i].Rect.sizeDelta = new Vector2(caughtLogWidth, height);
            Place(caughtLogs[i], new Vector2(card.X, logTop - height * .5f));
            if (i < caughtLogCount) logTop -= height;
        }
        foreach (var item in new[] { pauseTitle, pauseMeta, confirmText, caughtTitle, caughtSubtitle })
        {
            item.Rect.sizeDelta = new Vector2(Mathf.Min(item == pauseMeta ? 700f : 600f, L.MenuWidth), item.Rect.sizeDelta.y);
            FitText(item.Rect.GetComponent<Text>(), item == pauseTitle || item == caughtTitle ? 48 : item == pauseMeta ? 11 : 17,
                item == pauseTitle || item == caughtTitle ? 36 : item == pauseMeta ? 10 : 14);
        }
        // Up 14 pt from 320 (board option c), so row B clears the iPhone's home inset.
        Place(titlePrompt, L.FromMaster(437f, 306f));
        titlePromptText.text = TitlePromptWords();
        if (state == FrontRoomsTouchControls.MenuState.Caught) TickCaught(now);

        // Settings card.
        cardRoot.sizeDelta = L.SettingsCardSize;
        settingsCard.Base = L.SettingsCardCenter;
        TickSettings(L, now);

        TickMenuMotion(now, L.MenuWidth);
        TickItems();
        TickTitle(now, state, L);
    }

    void Show(Item item, bool on, float delay, float rise, float fromScale = 1f)
    {
        if (on == item.Shown) return;
        item.Shown = on;
        if (on)
        {
            item.Alpha.Restart(item.Alpha.Current, 1f, Dur(.26f), Ease.OutCubic, Reduced ? 0f : delay);
            if (!Reduced && rise != 0f) item.Rise.Restart(rise, 0f, .26f, Ease.OutCubic, delay); else item.Rise.Snap(0f);
            if (!Reduced && fromScale != 1f) item.Scale.Restart(fromScale, 1f, .22f, Ease.OutCubic, delay); else item.Scale.Snap(1f);
        }
        else
        {
            item.Alpha.Restart(item.Alpha.Current, 0f, Dur(.14f), Ease.InCubic);
            item.Rise.Snap(0f);
        }
    }

    void ShowChip(FrontRoomsTouchControls.Button button, bool on, float delay)
    {
        if (!chips.TryGetValue(button, out var item)) return;
        if (on && !item.Shown && !Reduced) item.Scale.Restart(.96f, 1f, .2f, Ease.OutBackSoft, delay);
        Show(item, on, delay, 12f);
    }

    static void Place(Item item, Vector2 position) => item.Base = position;

    void TickItems()
    {
        Apply(pauseTitle); Apply(pauseMeta); Apply(legendA); Apply(legendB); Apply(confirmText);
        Apply(caughtTitle); Apply(caughtSubtitle); Apply(caughtRule); Apply(caughtLine); Apply(titlePrompt);
        foreach (var log in caughtLogs) Apply(log);
        for (var i = 0; i < 4; i++) { Apply(caughtNumbers[i]); Apply(caughtLabels[i]); }
        foreach (var chip in chips.Values) Apply(chip);
        Apply(settingsCard);
        var retry = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Caught && controls.ExternalInput;
        if (retry)
        {
            // Dim until TRY AGAIN takes a press (TryAgainDelay: a thumb still pressed from the chase must not restart).
            retryPrompt[0] = new FrontRoomsPromptBar.Prompt(FrontRoomsPromptBar.Role.Confirm, null, controls.TryAgainReady);
            retryBar.Set(retryPrompt);
            retryBar.Tick();
            retryBar.Root.anchoredPosition = new Vector2(-retryBar.Width - 10f, 0f);
        }
        retryBar.Group.alpha = retry ? 1f : 0f;
    }

    static void Apply(Item item)
    {
        var a = item.Alpha.Current;
        item.Group.alpha = a;
        var active = a > .001f || item.Shown;
        if (item.Rect.gameObject.activeSelf != active) item.Rect.gameObject.SetActive(active);
        // ESC 2: a card put away goes home, so its next deal or fade starts from its place.
        if (!active && item.X.Target != 0f) item.X.Snap(0f);
        item.Rect.anchoredPosition = item.Base + new Vector2(item.GiveX.Current + item.X.Current, item.GiveY.Current) + Vector2.down * item.Rise.Current;
        item.Rect.localScale = Vector3.one * item.Scale.Current;
    }

    void StartCaught()
    {
        caughtStart = FrontRoomsTouchMotion.Now;
        var stats = controls.Host != null ? controls.Host.CaughtStats : default;
        caughtTargets[0] = stats.Seconds;
        caughtTargets[1] = stats.Zones;
        caughtTargets[2] = stats.Keys;
        caughtTargets[3] = stats.DoorsBroken;
        caughtLineText.text = string.IsNullOrEmpty(stats.Where) ? string.Empty : FrontRoomsLanguage.F("Caught in {0}.", stats.Where);
        // TR5: the alarm log as the run knows it, a line each, its colons in one column (§F2); none: the card as before.
        var lines = AlignColons(stats.Alarm, out caughtLogColumn);
        caughtLogCount = Mathf.Min(lines.Length, caughtLogTexts.Length);
        for (var i = 0; i < caughtLogTexts.Length; i++)
        {
            caughtLogLines[i] = i < caughtLogCount ? lines[i] : string.Empty;
            caughtLogTexts[i].text = caughtLogLines[i];
        }
        // MeasureCaught wraps them for the frame's width.
        caughtLogWrapWidth = -1f;
        CaughtDeal();
    }

    // The colons a log label ends at (FrontRoomsCaughtCause's rule): ASCII and fullwidth.
    static readonly char[] LogColons = { ':', '：' };

    /// <summary>
    /// TR5 (平面视觉 FIX_CARD_VL217 §F2): the alarm log's lines, the empty ones left out, with their colons in one column by the one
    /// rule both cards share, 关卡设计's FrontRoomsCaughtCause.AlignedLines (each led with spaces up to the longest label, only with
    /// two lines or more, every one with a colon, and MonospacedLogFace: Plex Mono's role with no language face; otherwise as
    /// given). The game already hands them over aligned (FrontRooms3DGame.Mobile.cs), so here that changes nothing; any other host
    /// (the tests' stub) gets the same rule. <paramref name="column"/>: the index of every line's colon once aligned, the one
    /// HangRows hangs next rows past; -1 when the lines stay as given (or their colons do not share one index).
    /// </summary>
    static string[] AlignColons(string[] given, out int column)
    {
        column = -1;
        var known = new List<string>(3);
        if (given != null)
            foreach (var line in given)
                if (!string.IsNullOrEmpty(line)) known.Add(line);
        var monospaced = FrontRoomsCaughtCause.MonospacedLogFace;
        var lines = FrontRoomsCaughtCause.AlignedLines(known.ToArray(), monospaced);
        if (!monospaced || lines.Length < 2) return lines;
        for (var i = 0; i < lines.Length; i++)
        {
            var at = lines[i].IndexOfAny(LogColons);
            if (at < 0 || (i > 0 && at != column)) { column = -1; break; }
            column = at;
        }
        return lines;
    }

    /// <summary>
    /// TR5 (§F2, 平面视觉 12-11 12:04 and 12:14): a line longer than <paramref name="columns"/> broken into rows, each next row led
    /// with spaces to one past the colon <paramref name="column"/>, so it hangs under the value and the labels stay one clean column.
    /// A row that must break breaks after the last middle dot that fits (each item, such as NEW BUILDING, stays whole), else at the
    /// last space that fits. A middle dot rides with the word before it, so a row may end on one but never starts with one. A word
    /// longer than a row stays whole.
    /// </summary>
    static string HangRows(string line, int columns, int column)
    {
        if (string.IsNullOrEmpty(line) || line.Length <= columns || column < 0 || column >= line.Length) return line;
        var words = new List<string>();
        foreach (var word in line.Substring(column + 1).Split(' '))
        {
            if (word.Length == 0) continue;
            if (word == "·" && words.Count > 0) words[words.Count - 1] += " " + word;
            else words.Add(word);
        }
        if (words.Count == 0) return line;
        // Each row is its lead (the label through its colon, then as many spaces), a space and its words.
        var rows = new System.Text.StringBuilder(line.Length + 16);
        var lead = line.Substring(0, column + 1);
        var row = new List<string>();
        var width = lead.Length;
        foreach (var word in words)
        {
            while (row.Count > 0 && width + 1 + word.Length > columns)
            {
                var keep = row.Count;
                for (var k = row.Count - 1; k >= 0; k--)
                {
                    if (row[k][row[k].Length - 1] != '·') continue;
                    keep = k + 1;
                    break;
                }
                rows.Append(lead).Append(' ').Append(string.Join(" ", row.GetRange(0, keep))).Append('\n');
                row.RemoveRange(0, keep);
                lead = new string(' ', column + 1);
                width = lead.Length;
                foreach (var kept in row) width += 1 + kept.Length;
            }
            row.Add(word);
            width += 1 + word.Length;
        }
        return rows.Append(lead).Append(' ').Append(string.Join(" ", row)).ToString();
    }

    /// <summary>ESC 2's CAUGHT cards for this catch (§F4): the numbers (each with its label), the rule with its sentence, the alarm
    /// log's lines one card each, then TRY AGAIN.</summary>
    void CaughtDeal()
    {
        MenuCards();
        var cards = new List<Item>(16);
        var slots = new List<int>(16);
        for (var i = 0; i < 4; i++)
        {
            cards.Add(caughtNumbers[i]);
            cards.Add(caughtLabels[i]);
            slots.Add(i);
            slots.Add(i);
        }
        cards.Add(caughtRule);
        cards.Add(caughtLine);
        slots.Add(4);
        slots.Add(4);
        for (var i = 0; i < caughtLogCount; i++)
        {
            cards.Add(caughtLogs[i]);
            slots.Add(5 + i);
        }
        cards.Add(tryAgainChip);
        slots.Add(5 + caughtLogCount);
        caughtCards = cards.ToArray();
        caughtSlots = slots.ToArray();
    }

    /// <summary>TR5: the caught sentence as drawn (pt) and the alarm log in rows at this frame's width, for the card's layout and TRY
    /// AGAIN's touch (FrontRoomsTouchLayout.Caught through TC's CaughtSentenceHeight and CaughtLogRows). A log line longer than the
    /// card's text block wraps: with a colon column into rows hanging under the value (HangRows), without one where Unity breaks it,
    /// from the block's left edge; the rows CaughtLogPitch apart. The block is as wide as its widest row. An empty sentence keeps a
    /// line.</summary>
    void MeasureCaught(FrontRoomsTouchLayout L)
    {
        var width = Mathf.Min(700f, L.MenuWidth - 16f);
        var two = L.CaughtTwoRows;
        caughtLine.Rect.sizeDelta = new Vector2(width, two ? 48f : 24f);
        caughtLineText.horizontalOverflow = two ? HorizontalWrapMode.Wrap : HorizontalWrapMode.Overflow;
        controls.CaughtSentenceHeight = string.IsNullOrEmpty(caughtLineText.text) ? caughtLineText.fontSize * SerifLineEm : caughtLineText.preferredHeight;
        var hang = caughtLogColumn >= 0;
        if (caughtLogCount > 0 && width != caughtLogWrapWidth)
        {
            caughtLogWrapWidth = width;
            for (var i = 0; i < caughtLogCount; i++)
            {
                var text = caughtLogTexts[i];
                text.horizontalOverflow = hang ? HorizontalWrapMode.Overflow : HorizontalWrapMode.Wrap;
                text.text = hang ? HangRows(caughtLogLines[i], Mathf.FloorToInt(width / (PlexAdvanceEm * text.fontSize)), caughtLogColumn)
                    : caughtLogLines[i];
            }
        }
        var widest = 0f;
        for (var i = 0; i < caughtLogCount; i++)
        {
            var text = caughtLogTexts[i];
            // Rows CaughtLogPitch apart in any face: Unity's own line for this face, size and density, measured (NaturalLine).
            text.lineSpacing = FrontRoomsTouchLayout.CaughtLogPitch / NaturalLine(text);
            widest = Mathf.Max(widest, text.preferredWidth);
        }
        // A point over the widest row, so float rounding never wraps it.
        caughtLogWidth = Mathf.Min(width, Mathf.Ceil(widest) + 1f);
        var rows = 0;
        for (var i = 0; i < caughtLogTexts.Length; i++)
        {
            caughtLogRows[i] = 0;
            if (i >= caughtLogCount) continue;
            var text = caughtLogTexts[i];
            var generator = text.cachedTextGeneratorForLayout;
            generator.Populate(text.text, text.GetGenerationSettings(new Vector2(caughtLogWidth, 0f)));
            caughtLogRows[i] = Mathf.Max(1, generator.lineCount);
            rows += caughtLogRows[i];
        }
        controls.CaughtLogRows = rows;
    }

    // Unity's natural line for a face at a size and pixel density (pt), measured once each: two rows at line spacing 1. A TextGenerator
    // is a native object, so it is made on first use, not in a field initializer.
    TextGenerator lineProbe;
    readonly Dictionary<string, float> naturalLines = new Dictionary<string, float>();

    /// <summary>TR5: the distance Unity puts between two rows of <paramref name="text"/> at line spacing 1 (pt): Plex Mono 15 measured
    /// 19.2 pt on a 3x screen, not the 19.5 of its 1.3 em, so the log's rows take their CaughtLogPitch from this, not from the em.</summary>
    float NaturalLine(Text text)
    {
        if (text.font == null) return PlexLineEm * text.fontSize;
        var key = text.font.name + "@" + text.fontSize + "@" + text.pixelsPerUnit;
        if (naturalLines.TryGetValue(key, out var line)) return line;
        if (lineProbe == null) lineProbe = new TextGenerator();
        var settings = text.GetGenerationSettings(new Vector2(1000f, 0f));
        settings.lineSpacing = 1f;
        settings.horizontalOverflow = HorizontalWrapMode.Overflow;
        settings.verticalOverflow = VerticalWrapMode.Overflow;
        settings.resizeTextForBestFit = false;
        line = PlexLineEm * text.fontSize;
        if (lineProbe.Populate("X\nX", settings) && lineProbe.lineCount >= 2)
        {
            var rows = lineProbe.lines;
            var measured = (rows[0].topY - rows[1].topY) / Mathf.Max(.01f, text.pixelsPerUnit);
            if (measured > 1f) line = measured;
        }
        naturalLines[key] = line;
        return line;
    }

    void TickCaught(float now)
    {
        // The numbers count up as the card settles (instantly under Reduce Motion).
        var t = Reduced ? 1f : FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (now - caughtStart - .2f) / .6f);
        for (var i = 0; i < 4; i++)
        {
            var v = Mathf.RoundToInt(caughtTargets[i] * t);
            caughtNumberTexts[i].text = i == 0 ? FrontRoomsLanguage.F("{0} s", v.ToString()) : v.ToString();
        }
    }

    void TickTitle(float now, FrontRoomsTouchControls.MenuState state, FrontRoomsTouchLayout L)
    {
        if (state != FrontRoomsTouchControls.MenuState.Title) return;
        // A cold start shows the logo, then the room; the prompt and legend come 1 s after everything is loaded (Red,
        // 2026-10-24: "if the rest isn't loaded, don't show TAP TO START and the small text").
        var loaded = FrontRoomsHandheld.StartupReady && now >= FrontRoomsHandheld.StartupReadyAt + 1f;
        if (titleShownAt > 0f && now >= titleShownAt && loaded && !titlePrompt.Shown)
        {
            // ESC 2 (DESIGN §11.3): when it comes is unchanged; it comes as one card dealt from the right (0.04 s after it is due,
            // 2.34 % of the menu's width out, OutQuart over 0.14 s, alpha OutCubic(u/0.10); Reduce Motion: in place, seen
            // OutCubic((t - 0.02)/0.10)), no longer a 0.6 s fade. The prompt and its legend are one block: one card.
            StartMenuMotion(3, true, now);
        }
        // Static once in: the corridor already moves. If a "waiting" signal ever returns, it is a hard on/off of a
        // solid element (a block cursor, 0.6 s / 0.6 s, off under REDUCE FLASHING), never an alpha ramp on the words.
        // TAP TO START's caps are centred on the lockup's point; row A's cap top sits 16 pt under its baseline and
        // row B follows at the glyph box + 8 pt.
        titlePromptText.rectTransform.anchoredPosition = new Vector2(0f, -Caps(titlePromptText).y);
        UpdateLegend(titleLegend, L.MenuWidth);
        var rowA = -(17f * BayonCapHeightEm * .5f + 16f + LegendSize * PlexCapHeightEm * .5f);
        titleLegend.RowA.anchoredPosition = new Vector2(0f, rowA - (titleLegend.RowsA - 1) * 14f);
        titleLegend.RowB.anchoredPosition = new Vector2(0f, rowA - titleLegend.RowsA * 28f - 2f - (titleLegend.RowsB - 1) * 14f);
        // The deepest record: one row pitch under row B's last line, once some run got below LEVEL 0.
        var record = FrontRoomsRecord.Shown ? FrontRoomsRecord.Line(FrontRoomsRecord.Deepest) : string.Empty;
        if (titleRecordText.text != record) titleRecordText.text = record;
        var rowRecord = titleLegend.RowB.anchoredPosition.y - (titleLegend.RowsB - 1) * 14f - 28f;
        titleRecordText.rectTransform.anchoredPosition = new Vector2(0f, rowRecord);
        // The expanded legend (and the record) must clear the home indicator after a live resize.
        var bottom = (record.Length > 0 ? rowRecord : titleLegend.RowB.anchoredPosition.y - (titleLegend.RowsB - 1) * 14f) - 11f;
        var basePoint = titlePrompt.Base;
        basePoint.y = Mathf.Max(basePoint.y, L.SafeBottom + 8f - bottom);
        titlePrompt.Base = basePoint;
        titlePrompt.Rect.anchoredPosition = basePoint + new Vector2(titlePrompt.X.Current, -titlePrompt.Rise.Current);
    }

    // ---------------------------------------------------------------- settings

    void TickSettings(FrontRoomsTouchLayout L, float now)
    {
        var card = L.SettingsCardSize;
        var cardCenter = L.SettingsCardCenter;
        // Card-local coordinates (the card's centre is 0, 0).
        Vector2 Local(Vector2 frame) => frame - cardCenter;
        var settingsOpen = controls.CurrentMenuState == FrontRoomsTouchControls.MenuState.Settings;
        // A group switch pressed this frame (TC's SettingsGroupSwitched): the rows as the last frame drew them become the old hand,
        // before anything here moves one or places the list's mask for the new group (SPEC §8.3). A sheet already closing takes
        // no deal: its rows fade with the card.
        if (dealPending)
        {
            dealPending = false;
            if (settingsOpen) DealOut(L);
        }
        // ESC 2: an opening's deal once TC has the new list (its slots), a close's wave from the rows as the last frame drew them;
        // the frame's alpha this frame (seen, as the eye reads it), and the sheet's two chips on it while it moves.
        // The press frame has no slots yet (TC lists them in its own Update, at -500, before the game opens the sheet: SetMenuState
        // lists nothing), so the deal is laid again, on its press clock, on the first frame that has them: before then no row
        // exists, and Δ and the deal's end need the list's last slot (land_escsheet check, 12-05).
        if (openPending)
        {
            if (settingsOpen) DealIn(L);
            openPending = settingsOpen && controls.SettingsSlots.Count == 0 && now - openAt < .25f;
        }
        if (closePending)
        {
            closePending = false;
            if (!settingsOpen) DealOut(L, true);
        }
        var fa = Pa(FrameSeen(now));
        if (chipsByFrame)
        {
            SheetChipAlpha(FrontRoomsTouchControls.Button.Restart, fa);
            SheetChipAlpha(FrontRoomsTouchControls.Button.SettingsClose, fa);
            if (now >= frameAt + frameDur) chipsByFrame = false;
        }

        // SETTINGS and the tabs give way together, sideways, to a camera or a rounded corner (Red, 2026-10-24: the outer
        // camera at the top left pushes them right, with a motion transition), keeping the HUD's 16 pt from a curve
        // (rounded-corner option 1, research/interaction/duo/rounded_corners).
        var headingW = Mathf.Max(1f, cardHeading.preferredWidth);
        var stripLeft = cardCenter.x - card.x * .5f + 24f;
        var midY = cardCenter.y + card.y * .5f - 27f;
        var widths = tabWidths;
        var tabsWidth = 0f;
        for (var i = 0; i < tabTexts.Length; i++)
        {
            widths[i] = Mathf.Ceil(tabTexts[i].preferredWidth);
            tabsWidth += widths[i];
        }
        // Option b (Red 12-11): SETTINGS on its own line, the chips on that line at the right; the tabs on the line under the
        // keyline, which runs under the chips' foot, so they may use the list's width; a long language closes their gaps.
        midY = cardCenter.y + card.y * .5f - HeadTabsMiddle;
        var chipsLeft = controls.TryGetChipBase(FrontRoomsTouchControls.Button.Restart, out var endRun, out var endSize) ? endRun.x - endSize.x * .5f : stripLeft + card.x;
        var listRight = controls.SettingsScrollViewport.xMax;
        var room = listRight - stripLeft;
        var gaps = tabTexts.Length - 1;
        var tabGap = Mathf.Clamp((room - tabsWidth) / gaps, 6f, 18f);
        cardHeading.enabled = true;
        cardHeading.color = WithAlpha(Paper, fa);
        var tabsTotal = tabsWidth + tabGap * gaps;
        var cardTop = cardCenter.y + card.y * .5f;
        var stripBase = Rect.MinMaxRect(stripLeft, midY - HeadTabTarget * .5f, stripLeft + Mathf.Max(headingW, tabsTotal), cardTop - HeadTitleCapsMiddle + 13f);
        var stripClear = FrontRoomsHandheld.ClearRect(stripBase, false, 12f, FrontRoomsHandheld.HudCornerGap);
        GiveWay(headingGive, stripClear.x - stripBase.x, settingsCard.Alpha.Current < .01f);
        var titleCaps = Caps(cardHeading);
        cardHeading.rectTransform.anchoredPosition = new Vector2(-card.x * .5f + 24f + 210f + headingGive, card.y * .5f - HeadTitleCapsMiddle - titleCaps.y);
        // The keyline: from SETTINGS' left to 12 pt short of the chips, 8 pt under the title's baseline.
        var ruleLeft = stripLeft + headingGive;
        var ruleRight = Mathf.Max(ruleLeft + headingW, chipsLeft - HeadRuleChipGap);
        cardHeadRule.rectTransform.sizeDelta = new Vector2(ruleRight - ruleLeft, 1f);
        cardHeadRule.rectTransform.anchoredPosition = Local(new Vector2((ruleLeft + ruleRight) * .5f, cardTop - HeadRuleDown - .5f));
        cardHeadRule.color = WithAlpha(Paper, .20f * fa);
        var x = stripLeft + headingGive;
        for (var i = 0; i < tabTexts.Length; i++)
        {
            var selected = FrontRoomsSettingsMenu.Tabs[i] == controls.SettingsTab;
            tabTexts[i].rectTransform.sizeDelta = new Vector2(widths[i] + 4f, 22f);
            tabTexts[i].rectTransform.anchoredPosition = Local(new Vector2(x + widths[i] * .5f, midY));
            // The open tab in the brand yellow, its word and its 2 pt rule (Red 12-11 in 交互设计's chat: "然后我希望所有的UI在被选中的
            // 这个 section应该变成品牌黄色"); the others stay paper at 60 %.
            tabTexts[i].color = selected ? WithAlpha(Accent, fa) : WithAlpha(Paper, .6f * fa);
            tabRules[i].rectTransform.sizeDelta = new Vector2(widths[i], 2f);
            tabRules[i].rectTransform.anchoredPosition = Local(new Vector2(x + widths[i] * .5f, midY - 15f));
            tabRules[i].color = WithAlpha(Accent, (selected ? 1f : 0f) * fa);
            // A 44 pt target (Apple's minimum; Red 12-11 on targets), reaching half a gap either side.
            controls.SettingsTabRects[i] = settingsOpen ? new Rect(x - tabGap * .5f, midY - HeadTabTarget * .5f, widths[i] + tabGap, HeadTabTarget) : default;
            x += widths[i] + tabGap;
        }

        var slots = controls.SettingsSlots;
        var viewport = controls.SettingsScrollViewport;
        // The list's mask reaches 16 pt left of it for an open row's bar and underlay, and 16 pt right (8 for a pressed row until
        // 4 · RE-DEAL), so neither a card dealt in from the right (2.34 % of the list, 16 pt on 694) nor an old row leaving to the
        // right (12 pt) is cut; still clear of a tablet's 20 pt gap to the picture column (SPEC §8.2).
        var mask = Rect.MinMaxRect(viewport.xMin - 16f, viewport.yMin, viewport.xMax + 16f, viewport.yMax);
        // The list's foot clips it (平面视觉, 2026-11-04), a pad's or a keyboard's band's edge or the sheet's own: a row or a header it
        // cuts shows down to the edge while at least half the height of its words' caps is over it (the edge past their middle),
        // the upper half of its words saying the list goes on; with less it is clipped whole, the list ending at its top, so no
        // control's keyline, box or thumb and no tops of letters come back in a sliver at the edge (11-04: RESET's keyline 0.94 pt
        // over it on an iPad with the keys; the top 3.5 pt of LOOK's caps on an iPad with a pad). An open or unfolded row goes by
        // its head's words (CapsMiddle); the words in its map or grid, each by its own (TickEdgeWords). Both edges, with a band or
        // without, under a finger and in a follow alike (11-04: the rule is what the list's edge looks like, not what moved it). A
        // slot keeps what it shows until its line is half a point past the edge the other way (EdgeHold).
        var cut = -1;
        for (var i = 0; i < slots.Count; i++)
        {
            var s = slots[i];
            var top = s.Rect.yMax + controls.SettingsScroll;
            if (top <= mask.yMin || s.Rect.yMin + controls.SettingsScroll >= mask.yMin) continue;
            if (top - mask.yMin < CapsMiddle(i, s) + (i == footCut ? EdgeHold : -EdgeHold)) { mask.yMin = top; cut = i; }
            break;
        }
        footCut = cut;
        // The list's top edge clips it by the same line, what is over the edge measured from the row's top (11-04: at the end of
        // an iPad's keys list, the map out, the edge cut BREAK GLASS 11 pt over its foot, the last 4 pt of its chosen cell a
        // bright sliver under the tabs): more than the upper half of its caps over the edge and its first line is clipped whole;
        // an open or unfolded row keeps what is under its head.
        cut = -1;
        for (var i = 0; i < slots.Count; i++)
        {
            var s = slots[i];
            var top = s.Rect.yMax + controls.SettingsScroll;
            if (top <= mask.yMax || s.Rect.yMin + controls.SettingsScroll >= mask.yMax) continue;
            var over = top - mask.yMax;
            if (over > CapsMiddle(i, s) + (i == topCut ? -EdgeHold : EdgeHold) && over < s.Rest) { mask.yMax = top - s.Rest; cut = i; }
            break;
        }
        topCut = cut;
        listMaskRect = mask;
        cardViewportRight.anchoredPosition = Local(mask.center);
        cardViewportRight.sizeDelta = mask.size;
        cardViewportLeft.sizeDelta = Vector2.zero;

        // The prompt bar in the band at the sheet's foot while a pad or a keyboard is in use (D3); it fades with the card.
        var barShown = (settingsOpen || closing) && L.SettingsFooter > 0f;
        if (barShown && settingsOpen)
        {
            promptBar.Root.anchoredPosition = new Vector2(24f, L.SafeBottom + FrontRoomsTouchLayout.SettingsFooterBand * .5f);
            promptBar.MaxWidth = card.x - 48f;
            promptBar.Set(SheetPrompts());
            promptBar.Tick();
        }
        promptBar.Group.alpha = barShown ? settingsCard.Alpha.Current * fa : 0f;

        previewWanted = false;
        if (!settingsOpen)
        {
            controls.SettingsPreviewRect = default;
            // ESC 2: the close's wave (its old hand) and, with no picture to lend, the column itself as card 0; the card is put away
            // once they and the frame are gone (0.09 s at most), and is then cleared as before.
            if (closing)
            {
                TickOldHand(now);
                // LANGUAGE's strip home before the last card has gone (its row's card ends first) stays hidden: no TickLanguageStrip
                // runs for a closed sheet to place it (a reopen's does, and sets its alpha again; EndSwitch puts it back to 1).
                if (stripView == null && languageStrip.Root.gameObject.activeSelf) stripGroup.alpha = 0f;
                var t = now - handAt;
                if (!columnLent && detailRoot.gameObject.activeSelf)
                {
                    detailRoot.anchoredPosition = new Vector2(CardOutX(0f, t), 0f);
                    columnDealAlpha = CardOutAlpha(1f, t);
                }
                if (!handOut && t >= (handReduced ? HandOutS : DealOutS) && FrameSeen(now) <= 0f)
                {
                    closing = false;
                    settingsCard.Alpha.Snap(0f);
                }
            }
            // Closing: the rows fade with the card, and so does a group switch's old hand, where the close found it. Once the
            // card is gone the rows, the old hand and the spare views are cleared, and what the old hand borrowed is home (SPEC
            // §8.3, T14).
            if (settingsCard.Alpha.Current <= .001f && (rows.Count > 0 || handOut || spareRows.Count > 0))
            {
                EndSwitch();
                foreach (var dead in rows) if (dead != null) Destroy(dead.Rect.gameObject);
                rows.Clear();
                foreach (var dead in spareRows) Destroy(dead.Rect.gameObject);
                spareRows.Clear();
            }
            return;
        }
        var m = FrontRoomsSettingsMenu.Touch;
        var motionNow = FrontRoomsTouchMotion.Now;
        SampleFrameTime();
        // A group switch's distances are a share of this frame's list (SPEC §8.5); while its cards are dealt, each row stands where
        // its card is, and the bar stands apart at the focused row (the deal bar, placed after the rows).
        dealWidth = L.SettingsListRect.width;
        var dealing = Dealing(now);
        var barAlpha = 0f;
        var barRect = default(Rect);
        var barSlot = 0;
        var barPath = false;
        while (rows.Count < slots.Count) rows.Add(null);
        for (var i = 0; i < slots.Count; i++)
        {
            var s = slots[i];
            var r = rows[i];
            if (r == null || r.Header != s.Header)
            {
                // A view of the other kind goes to the spare pool and the slot takes a spare of its own kind, made only when none
                // is left (SPEC §8.3; both were destroyed and made again here before).
                if (r != null) Spare(r);
                r = TakeRow(s.Header);
                rows[i] = r;
            }
            if (r.Rect.parent != cardViewportRight) r.Rect.SetParent(cardViewportRight, false);
            var pos = s.Rect.center - mask.center + new Vector2(0f, controls.SettingsScroll);

            // Each row gives way where it is now, scrolled (Red, 2026-10-24): it narrows from the side that meets a camera
            // or a rounded corner, with a motion transition, and widens back once it has passed. A new row starts there.
            var onScreen = s.Rect;
            onScreen.y += controls.SettingsScroll;
            var clear = FrontRoomsHandheld.ClearRect(onScreen, true);
            var fresh = r.Id != s.Id;
            GiveWay(r.GiveLeft, clear.xMin - onScreen.xMin, fresh);
            GiveWay(r.GiveRight, onScreen.xMax - clear.xMax, fresh);
            pos.x += (r.GiveLeft.Current - r.GiveRight.Current) * .5f;

            if (r.Id != s.Id)
            {
                r.Id = s.Id;
                r.ShownValue = null;
                // A group switch deals its cards (below). Otherwise rows rise in, 24 ms apart, when the card opens, and so does a
                // slot that changes with no press (the list growing or shrinking).
                if (dealing) { r.Alpha.Snap(1f); r.Rise.Snap(0f); }
                else
                {
                    var delay = Mathf.Max(0f, (fresh && now - settingsOpenedAt < .5f ? settingsOpenedAt + .06f : now) + i * .024f - now);
                    r.Alpha.Restart(0f, 1f, Dur(.2f), Ease.OutCubic, Reduced ? 0f : delay);
                    if (!Reduced) r.Rise.Restart(8f, 0f, .2f, Ease.OutCubic, delay); else r.Rise.Snap(0f);
                }
            }
            // A dealt card (SPEC §8.2, §7.2): its x where the rise went, its alpha as written, by its slot (a leading section
            // header shares the first row's); under Reduce Motion in place, every card at once (§7.11).
            var u = dealing ? SinceDealt(SlotOf(i), now) : 0f;
            var cardAlpha = dealing ? DealtAlpha(u) : r.Alpha.Current;
            r.Rect.anchoredPosition = pos + new Vector2(dealing ? DealtX(u) : 0f, -r.Rise.Current);
            r.Group.alpha = cardAlpha;
            r.Top = s.Rect.yMax + controls.SettingsScroll;
            r.IsLanguage = s.Row != null && s.Row.Kind == FrontRoomsSettingsMenu.Kind.Language;
            var width = Mathf.Max(44f, s.Rect.width - r.GiveLeft.Current - r.GiveRight.Current);
            var h = s.Rect.height;
            r.Rect.sizeDelta = new Vector2(width, h);
            if (s.Header)
            {
                r.Label.text = s.Label;
                r.Label.rectTransform.anchoredPosition = new Vector2(0f, -SectionLabelDrop);
                r.Label.rectTransform.sizeDelta = new Vector2(width, 16f);
                continue;
            }
            var row = s.Row;
            // The first line holds still at the row's top while the row opens under it (SETTINGS_MOTION.md).
            var firstY = (h - s.Rest) * .5f;
            r.Label.text = row != null && row.Kind == FrontRoomsSettingsMenu.Kind.Language && L.SettingsSingleColumn ? string.Empty : s.Label;
            r.Pressed.rectTransform.sizeDelta = new Vector2(width + 16f, h);
            r.Divider.rectTransform.sizeDelta = new Vector2(width, 1f);
            r.Divider.rectTransform.anchoredPosition = new Vector2(0f, -h * .5f + .5f);
            // A landing card's divider ticks (SPEC §7.6, §8.4): paper at 8 %, 30 % more 0.07 s after its card starts, falling
            // as (1 - τ/0.16)^2, through the card's alpha as the clips lay it over the card (the desktop's AnimateSwitch); 8 %
            // at rest.
            r.Divider.color = WithAlpha(Paper, dealing ? TickedDivider(u, cardAlpha) : DividerAlpha);
            r.ValueA.text = string.Empty;
            r.ValueB.text = string.Empty;
            r.ChevronLeft.gameObject.SetActive(false);
            r.ChevronRight.gameObject.SetActive(false);
            // A map row (CONTROLLER on touch, E4c): its › at the row's right end turns to ⌄ as its map unfolds.
            if (row != null && row.Kind == FrontRoomsSettingsMenu.Kind.Page)
            {
                r.ChevronRight.gameObject.SetActive(true);
                r.ChevronRight.rectTransform.anchoredPosition = new Vector2(width * .5f - 8f, firstY);
                r.ChevronRight.rectTransform.localRotation = Quaternion.Euler(0f, 0f, -90f * s.Fold);
            }

            // The control against the row's right edge; the label owns the rest, so a narrow view never overprints it.
            var controlW = row != null ? FrontRoomsSettingsMenu.ControlWidth(row, m) : 0f;
            EnsureControl(r, row);
            if (row != null) LayoutControl(r, row, width, m);
            if (r.Control != null) r.Control.anchoredPosition = new Vector2(0f, firstY);
            var labelWidth = Mathf.Max(1f, width - controlW - 22f);
            r.Label.rectTransform.sizeDelta = new Vector2(labelWidth, 22f);
            r.Label.rectTransform.anchoredPosition = new Vector2((labelWidth - width) * .5f, firstY);
            FitText(r.Label, 17, 13);
            r.Label.color = Paper;

            var pressedNow = controls.PressedSettingsRow == s.Id;
            r.Press.To(pressedNow ? 1f : 0f, Dur(pressedNow ? .06f : .2f), Ease.OutCubic);
            r.Pressed.color = WithAlpha(Paper, .07f * r.Press);
            // Its own bar, as tall as the row: it leads the open and folds with it, and a row in a pad's or a keyboard's focus keeps
            // it at rest (yellow = focus and choice, no bar travels). Under it all, a paper underlay at 7 % while it is open.
            var focus = controls.ExternalInput && controls.FocusChip == FrontRoomsTouchControls.Button.None && controls.ActiveSettingsRow == s.Id;
            // While cards are dealt the bar cuts (SPEC §7.5): its strength snaps, so the row's own bar takes over from the deal bar
            // at the same strength.
            if (dealing) r.RuleAlpha.Snap(focus ? 1f : 0f); else r.RuleAlpha.To(focus ? 1f : 0f, Dur(.12f), Ease.OutCubic);
            // LANGUAGE's bar stays at its head while its grid is out (its cells are the choice, as a map's callouts are).
            var barA = Mathf.Max(r.RuleAlpha.Current, Mathf.Min(1f, Mathf.Max(s.Open, s.Fold) * 4f));
            var rowBarH = s.Fold > 0f ? s.Rest : h;
            var barAt = new Vector2(-width * .5f - 14f, s.Fold > 0f ? firstY : 0f);
            // While cards are dealt every row's own bar is at 0 and one deal bar stands at the focused (or open) row, apart from
            // the cards, where the row's bar is at rest (SPEC §8.4).
            // Option B (Red 12-20, spec 1.1 and 5.1): CONTROLLER's bar is the path, not the cursor, while its map is out: a 2 pt paper
            // bar at the same left edge (and while the map folds away with the cursor gone); the 4 pt yellow bar once the row has the
            // focus back. The open tab stays yellow.
            var mapPath = row != null && row.Kind == FrontRoomsSettingsMenu.Kind.Page && s.Fold > 0f && (controls.MapUnfolded || !focus);
            r.Bar.color = WithAlpha(mapPath ? Paper : Accent, dealing ? 0f : barA);
            r.Bar.rectTransform.sizeDelta = new Vector2(mapPath ? 2f : 4f, rowBarH);
            r.Bar.rectTransform.anchoredPosition = mapPath ? barAt - new Vector2(1f, 0f) : barAt;
            if (dealing && barA > barAlpha)
            {
                barAlpha = barA;
                // As the row's own bar is at rest: the open map's row has the path's, 2 pt from the same left edge.
                barPath = mapPath;
                barRect = new Rect(pos + barAt - new Vector2(2f, rowBarH * .5f), new Vector2(mapPath ? 2f : 4f, rowBarH));
                barSlot = SlotOf(i);
            }
            r.Underlay.color = WithAlpha(Paper, .07f * Mathf.Min(1f, s.Open * 1.5f));
            r.Underlay.rectTransform.sizeDelta = new Vector2(width + 16f, h);
            r.Underlay.rectTransform.anchoredPosition = new Vector2(-8f, 0f);
            if (FrontRoomsTouchControls.Opens(row) && (s.Open > 0f || s.IsOpen)) AnimateOpen(r, s, row, width, labelWidth, motionNow);
            else RestClosed(r);
            if (row != null && row.Kind == FrontRoomsSettingsMenu.Kind.Page) GrowFoldLabel(r, s, labelWidth);
        }
        for (var i = slots.Count; i < rows.Count; i++)
        {
            if (rows[i] != null) Spare(rows[i]);
        }
        if (rows.Count > slots.Count) rows.RemoveRange(slots.Count, rows.Count - slots.Count);
        // The deal bar: over the rows, at the strength the row's own bar would have (a pad's or the keys' focus at full from the
        // press frame), never moving with a card.
        // ESC 2: an opening's bar cuts on when its row lands (its card at rest), at once if the focus moves meanwhile (the player
        // asked for it); a switch's cuts on the press frame as before (DealOut lets it go).
        // TC opens the sheet with no focus (-1) and gives a pad or the keys the first row on its next pass (TC FocusFirstRow): that
        // first focus is the sheet's own, not a key moving it, so it is taken as the opening's focus.
        if (openBarHeld && openFocusRow < 0) openFocusRow = controls.ActiveSettingsRow;
        if (openBarHeld && (!dealing || controls.ActiveSettingsRow != openFocusRow
            || now >= switchAt + (switchReduced ? HandIn + HandInS : DealInAt + barSlot * switchStep + DealInX))) openBarHeld = false;
        var barOn = barAlpha > 0f && !openBarHeld;
        if (dealBar.gameObject.activeSelf != barOn)
        {
            dealBar.gameObject.SetActive(barOn);
            if (barOn) dealBar.rectTransform.SetAsLastSibling();
        }
        if (barOn)
        {
            dealBar.rectTransform.sizeDelta = barRect.size;
            dealBar.rectTransform.anchoredPosition = barRect.center;
            dealBar.color = WithAlpha(barPath ? Paper : Accent, barAlpha);
        }
        // A tablet's picture column is card 0 (SPEC §8.6): dealt with the first row, its x on the column, its alpha on detailGroup
        // (TickPhonePreview).
        var cu = dealing ? SinceDealt(0, now) : 0f;
        var cx = dealing ? DealtX(cu) : 0f;
        if (detailRoot.anchoredPosition.x != cx) detailRoot.anchoredPosition = new Vector2(cx, 0f);
        columnDealAlpha = dealing ? DealtAlpha(cu) : 1f;
        // The old hand first, so a card that ends gives back what it held before the three ticks look (SPEC §8.4).
        TickOldHand(now);
        TickLanguageStrip(L, card, cardCenter);
        TickPadMap(L);
        TickEdgeWords();
        TickDetailColumn(L, Local);
        // The switch is over once its last card has landed and ticked and its old hand is gone.
        if (switchAt > -5f && !handOut && now >= dealEnd) switchAt = dealEnd = -10f;

        // The list's scroll: a thin bar while it moves. The rows run on under the bottom edge (Red, 2026-10-24: no fade
        // there, full bleed), so a row cut by the edge is what says the list goes on.
        var max = controls.SettingsScrollMax;
        var scroll = controls.SettingsScroll;
        if (Mathf.Abs(scroll - lastScroll) > .1f) { scrollBarAlpha.Restart(scrollBarAlpha.Current, 1f, .08f, Ease.OutCubic); }
        else if (scrollBarAlpha.Done && scrollBarAlpha.Target > .5f) scrollBarAlpha.To(0f, .4f, Ease.InCubic, .6f);
        lastScroll = scroll;
        if (max > .5f)
        {
            var shown = viewport.height - L.SettingsBottomInset;
            var content = shown + max;
            var barH = Mathf.Max(24f, shown * shown / content);
            var t = scroll / max;
            var travel = viewport.height - L.SettingsBottomInset;
            var y = viewport.yMax - barH * .5f - t * (travel - barH);
            scrollBar.sizeDelta = new Vector2(2f, barH);
            // The bar steps aside for a camera or a corner too (it only shows while the list moves, so it does not ease).
            var bar = FrontRoomsHandheld.ClearRect(new Rect(viewport.xMax + 9f, y - barH * .5f, 2f, barH));
            scrollBar.anchoredPosition = Local(bar.center);
            scrollBarImage.color = WithAlpha(Muted, .6f * scrollBarAlpha);
        }
        else scrollBarImage.color = WithAlpha(Muted, 0f);
    }

    // ---------------------------------------------------------------- the group switch: 4 · RE-DEAL (SPEC §8)

    bool Dealing(float now) => switchAt > -5f && now < dealEnd;

    // A card's slot: the list's items top to bottom, a leading section header sharing the first row's (SPEC §7.2).
    int SlotOf(int i)
    {
        var slots = controls.SettingsSlots;
        return Mathf.Max(0, slots.Count > 1 && slots[0].Header ? i - 1 : i);
    }

    // A dealt card's time since it started: 0.04 s and its slot's beats after the press; at once under Reduce Motion.
    float SinceDealt(int slot, float now) => now - switchAt - (switchReduced ? 0f : DealInAt + slot * switchStep);

    // Where a dealt card stands (SPEC §7.2, §8.2): 2.34 % of the list out on the key's side (16 pt on 694), eased in over 0.14 s
    // (ease-out quart); under Reduce Motion in place.
    float DealtX(float u) => switchReduced ? 0f : switchSide * DealInShare * dealWidth * (1f - FrontRoomsTouchControls.OutQuart(u / DealInX));

    // Its alpha: 1 - (1 - u/0.10)^3 as written, the alpha itself (SPEC §7.2, §7.12); under Reduce Motion seen
    // OutCubic((u - 0.02)/0.10), every card at once (§7.11).
    float DealtAlpha(float u) => switchReduced ? Pa(FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (u - HandIn) / HandInS))
        : FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u / DealInA);

    // A picture the new group wants takes the column's parts back once its card 0 starts to show (at once with no switch): until
    // then the leaving column keeps them (SPEC §7.8, the desktop's ColumnDue).
    bool ColumnDue(float now) => switchAt < -5f || DealtAlpha(SinceDealt(0, now)) > 0f;

    // An old card's x and alpha, u after its beat (SPEC §7.3, §8.3): 1.75 % of the list against the key (12 pt on 694) over 0.05 s,
    // linear, at a0 (1 - u/0.05)^2.5 as written; it holds where it was until its beat. Under Reduce Motion it stays where it was,
    // seen a0 (1 - OutCubic(u/0.06)) from the press (§7.11).
    float CardOutX(float x0, float u) => handReduced ? x0 : x0 + handDir * DealOutShare * dealWidth * Mathf.Clamp01(u / DealOutS);

    float CardOutAlpha(float a0, float u) => handReduced
        ? Pa(Mathf.Pow(Mathf.Clamp01(a0), 1f / 2.2f) * (1f - FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u / HandOutS)))
        : a0 * Mathf.Pow(1f - Mathf.Clamp01(u / DealOutS), 2.5f);

    // What the eye reads, as an alpha: Unity blends the sheet in linear light (SPEC §2.6, §7.12).
    static float Pa(float seen) => Mathf.Pow(Mathf.Clamp01(seen), 2.2f);

    // A dealt card's divider, its alpha under the card's alpha a (SPEC §7.6): the tick laid over the 8 % divider as the clips draw
    // it, 1 - (1 - 0.08 a)(1 - tick), seen through the card; none under Reduce Motion.
    float TickedDivider(float u, float a)
    {
        var tau = u - TickAt;
        if (switchReduced || tau < 0f || tau >= TickS) return DividerAlpha;
        var tick = TickA * (1f - tau / TickS) * (1f - tau / TickS);
        return Mathf.Min(1f, (1f - (1f - DividerAlpha * a) * (1f - tick)) / Mathf.Max(a, .001f));
    }

    /// <summary>
    /// The old hand at the press, under the new one (SPEC §8.3, §7.3, §7.4): every row view as the last frame drew it, at rest or
    /// still arriving, each a card in the old hand's viewport where the list's mask was last drawn (cardViewportRight as this
    /// frame found it), so none jumps on the press frame or is cut by the new group's edges, its clip widened by the in-distance
    /// up to the card's edges so a card turned round leaves whole; with a map unfolded as last drawn the whole list and the map
    /// are one card (one still folding is cut). A card not shown yet is dropped into the spare pool; the old hand has no bar
    /// (the deal bar stands at the new focused row) and no tick (motion.py:678). LANGUAGE's strip goes with its row's card, the
    /// picture column's parts to a column of their own, card 0. Then the clock, the step from the new list (TC has it from the
    /// press on: its slots and its scroll) and each old card's beat against it. Re-parented, never cloned: nothing is made here.
    /// </summary>
    void DealOut(FrontRoomsTouchLayout L, bool close = false)
    {
        DropOldHand();
        openBarHeld = false;
        var lead = rows.Count > 1 && rows[0] != null && rows[0].Header;
        if (close)
        {
            // ESC 2's close (12-05): no new hand; the old hand goes back right (one level out, the way Q's leaves) on its own clock
            // from the close's press, a frame early, card k from k min(0.008, 0.04/(n - 1)), n the cards shown (a leading header
            // shares the first row's slot); its distance a share of the list as last drawn.
            switchAt = dealEnd = -10f;
            stripDealPending = false;
            handAt = closeAt;
            handDir = 1;
            handReduced = Reduced;
            var shown = 0;
            for (var i = 0; i < rows.Count; i++)
                if (rows[i] != null && rows[i].Group.alpha > .003f) shown = Mathf.Max(shown, lead ? i - 1 : i);
            closeStep = Mathf.Min(OutStep, OutSpread / Mathf.Max(1, shown));
        }
        else
        {
            switchAt = pendingAt;
            switchSide = pendingSide;
            switchReduced = Reduced;
            dealWidth = L.SettingsListRect.width;
            var last = SlotOf(controls.SettingsSlots.Count - 1);
            switchStep = switchReduced ? 0f : Mathf.Min(DealStep, DealSpread / Mathf.Max(1, last));
            dealEnd = switchAt + (switchReduced ? HandIn + HandInS : DealInAt + last * switchStep + Mathf.Max(DealInX, TickAt + TickS));
            stripDealPending = !switchReduced;
            handAt = switchAt;
            handDir = -switchSide;
            handReduced = switchReduced;
        }
        ghostEnd = handAt;
        if (dealBar.gameObject.activeSelf) dealBar.gameObject.SetActive(false);
        // Its clip: the list's mask as last drawn, widened by the in-distance on each side as the desktop's ghost container (SPEC
        // §7.3, §7.13; motion.py:661), so a card turned round toward the side it came from leaves whole; but never past the card's
        // own edges (8 pt more: its 24 pt margin less the mask's 16), where nothing of the sheet draws; a turned-round card is
        // under 0.3 % alpha by the time it gets there. The content keeps the mask's own rect, so nothing in it moves (the rows and
        // the map's clip by its centre, the strip by its top-left).
        var mask = cardViewportRight.anchoredPosition;
        var maskSize = cardViewportRight.sizeDelta;
        var reach = Mathf.Clamp(L.SettingsCardSize.x * .5f - Mathf.Abs(mask.x) - maskSize.x * .5f, 0f, DealInShare * dealWidth);
        ghostViewport.anchoredPosition = mask;
        ghostViewport.sizeDelta = maskSize + new Vector2(2f * reach, 0f);
        ghostContent.offsetMin = new Vector2(reach, 0f);
        ghostContent.offsetMax = new Vector2(-reach, 0f);
        ghostGroup.alpha = 1f;
        // Only a map unfolded as last drawn leaves as one card (padMapShown: MapUnfolded as TickPadMap last drew it, still true on
        // the press frame though CloseAllRows has shut the map); one still folding is cut, its rows dealt out one by one, as the
        // desktop's closingPage (SPEC §7.9, §8.3).
        oneCard = padMapShown && padMap != null && padMap.Root.gameObject.activeInHierarchy;
        var strip = languageStrip.Root.gameObject.activeSelf;
        var outS = handReduced ? HandOutS : DealOutS;
        var index = -1;
        foreach (var r in rows)
        {
            index++;
            if (r == null) continue;
            var a = r.Group.alpha;
            if (!oneCard && a <= .003f) { Spare(r); continue; }
            r.Rect.SetParent(ghostContent, false);
            if (r.Bar != null) r.Bar.color = WithAlpha(Accent, 0f);
            if (r.Divider != null) r.Divider.color = WithAlpha(Paper, DividerAlpha);
            r.X0 = r.Rect.anchoredPosition.x;
            r.A0 = a;
            r.Delay = oneCard || handReduced ? 0f : close ? closeStep * Mathf.Max(0, lead ? index - 1 : index) : switchStep * BeatAt(r.Top);
            ghostEnd = Mathf.Max(ghostEnd, handAt + r.Delay + outS);
            oldHand.Add(r);
            if (oneCard || !strip || !r.IsLanguage) continue;
            stripView = r;
            stripX0 = languageStrip.Root.anchoredPosition.x;
            languageStrip.Root.SetParent(ghostContent, false);
        }
        rows.Clear();
        if (oneCard)
        {
            padClip.SetParent(ghostContent, false);
            mapHeld = true;
        }
        handOut = oldHand.Count > 0;
        if (handOut) ghostViewport.gameObject.SetActive(true);
        // A tablet's column with its picture (card 0, beat 0): its parts lent while it leaves, the picture the last frame drawn,
        // its phone kept (SPEC §8.6, §7.8).
        if (detailRoot.gameObject.activeSelf && preview.gameObject.activeSelf && detailGroup.alpha > .003f)
        {
            columnX0 = detailRoot.anchoredPosition.x;
            columnA0 = detailGroup.alpha;
            ghostColumn.anchoredPosition = new Vector2(columnX0, 0f);
            ghostColumnGroup.alpha = columnA0;
            foreach (var part in columnParts) part.SetParent(ghostColumn, false);
            ghostColumn.gameObject.SetActive(true);
            columnLent = handOut = true;
            ghostEnd = Mathf.Max(ghostEnd, handAt + outS);
        }
    }

    // An old card's beat: the slot of the new list's lowest card whose top is at or above the old card's top (within 0.5 pt),
    // tops on screen; 0 above the first (SPEC §7.3).
    int BeatAt(float top)
    {
        var slots = controls.SettingsSlots;
        var best = 0;
        for (var i = 0; i < slots.Count; i++)
            if (slots[i].Rect.yMax + controls.SettingsScroll >= top - .5f) best = Mathf.Max(best, SlotOf(i));
        return best;
    }

    // A view out of use (left by a slot, out of the old hand, a card not shown at a press): hidden and kept, taken again by kind;
    // destroyed only with the sheet (SPEC §8.3).
    void Spare(RowView r)
    {
        r.Rect.gameObject.SetActive(false);
        r.Id = int.MinValue;
        spareRows.Add(r);
    }

    RowView TakeRow(bool header)
    {
        for (var i = spareRows.Count - 1; i >= 0; i--)
        {
            var r = spareRows[i];
            if (r.Header != header) continue;
            spareRows.RemoveAt(i);
            r.Rect.gameObject.SetActive(true);
            return r;
        }
        return MakeRow(header);
    }

    /// <summary>
    /// Each frame while the old hand leaves (SPEC §8.3): each card from where the press found it, against the new key, from its
    /// beat on; a card that is out goes hidden into the spare pool, LANGUAGE's strip home with its row's card (it follows that
    /// card's x and alpha, folded, a swing it had running on), the column's parts home with the column; with an unfolded map
    /// the whole list moves as one card. Nothing in it is laid out again: it is frozen as drawn.
    /// </summary>
    void TickOldHand(float now)
    {
        if (!handOut) return;
        var t = now - handAt;
        var outS = handReduced ? HandOutS : DealOutS;
        if (oneCard)
        {
            ghostContent.anchoredPosition = new Vector2(CardOutX(0f, t), 0f);
            ghostGroup.alpha = CardOutAlpha(1f, t);
        }
        else
        {
            for (var i = oldHand.Count - 1; i >= 0; i--)
            {
                var r = oldHand[i];
                var u = t - r.Delay;
                if (u >= outS)
                {
                    if (r == stripView) ReturnStrip();
                    Spare(r);
                    oldHand.RemoveAt(i);
                    continue;
                }
                var x = CardOutX(r.X0, u);
                var a = CardOutAlpha(r.A0, u);
                r.Rect.anchoredPosition = new Vector2(x, r.Rect.anchoredPosition.y);
                r.Group.alpha = a;
                if (r != stripView) continue;
                languageStrip.Root.anchoredPosition = new Vector2(stripX0 + x - r.X0, languageStrip.Root.anchoredPosition.y);
                stripGroup.alpha = a;
            }
            // Its grid shut at the press (CloseAllRows' snap): drawn folded from the press frame on.
            if (stripView != null) languageStrip.Animate();
        }
        if (columnLent)
        {
            if (t >= outS) ReturnColumn();
            else
            {
                ghostColumn.anchoredPosition = new Vector2(CardOutX(columnX0, t), 0f);
                ghostColumnGroup.alpha = CardOutAlpha(columnA0, t);
            }
        }
        if (now >= ghostEnd) DropOldHand();
    }

    // The old hand gone: its last card out, a new press (a ghost of a ghost is never drawn), the sheet opening or gone. Its views
    // hidden into the spare pool; what it borrowed home: the strip, the map's clip (the map hidden unless unfolded again), the
    // column's parts (as the desktop's DropGhosts).
    void DropOldHand()
    {
        foreach (var r in oldHand) Spare(r);
        oldHand.Clear();
        ReturnStrip();
        if (mapHeld)
        {
            mapHeld = false;
            padClip.SetParent(cardViewportRight, false);
            if (!controls.MapUnfolded) { padMap.SetActive(false); padMapShown = false; }
        }
        ReturnColumn();
        oneCard = handOut = false;
        ghostContent.anchoredPosition = Vector2.zero;
        ghostGroup.alpha = 1f;
        if (ghostViewport.gameObject.activeSelf) ghostViewport.gameObject.SetActive(false);
        ghostEnd = -10f;
    }

    // The strip home in the list's viewport, hidden unless the list has LANGUAGE again (TickLanguageStrip places it then).
    void ReturnStrip()
    {
        if (stripView == null) return;
        stripView = null;
        languageStrip.Root.SetParent(cardViewportRight, false);
        stripGroup.alpha = 1f;
        var slots = controls.SettingsSlots;
        for (var i = 0; i < slots.Count; i++)
            if (slots[i].Row != null && slots[i].Row.Kind == FrontRoomsSettingsMenu.Kind.Language) return;
        languageStrip.SetActive(false);
    }

    // The picture's parts home in the column, in their order (TickDetailColumn shows them for the group shown).
    void ReturnColumn()
    {
        if (!columnLent) return;
        columnLent = false;
        foreach (var part in columnParts) part.SetParent(detailRoot, false);
        ghostColumn.gameObject.SetActive(false);
    }

    // A switch cut short (the sheet opening, or gone after a close): the old hand dropped, every card at rest, as the desktop's
    // EndSwitch from SetOpen.
    void EndSwitch()
    {
        DropOldHand();
        dealPending = stripDealPending = false;
        switchAt = dealEnd = -10f;
        columnDealAlpha = 1f;
        detailRoot.anchoredPosition = Vector2.zero;
        stripGroup.alpha = 1f;
        if (dealBar.gameObject.activeSelf) dealBar.gameObject.SetActive(false);
    }

    /// <summary>
    /// ESC 2 (交互设计, 12-05): the sheet's way in, any of them. The frame fades in place from where it stands, seen
    /// OutCubic((t - 0.03)/0.09) (Reduce Motion: (t - 0.02)/0.10), on the switch clock (t = 1/60 s on the press frame, as TC's
    /// SettingsGroupSwitched); the card is there at once, no dissolve, no scale; the rows' deal waits for TickSettings (DealIn).
    /// A close's old hand still leaving is kept: it finishes while the new hand is dealt (DESIGN §4.1-§4.2, mid-motion).
    /// </summary>
    void OpenSheet(float now)
    {
        var c = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        var reduced = Reduced;
        // From where the frame stood at the clock's zero, as the desktop's OpenSheet (DV f7013a46, FrameAt(c)).
        frameFrom = FrameSeen(c);
        frameTo = 1f;
        frameAt = c + (reduced ? HandIn : FrameInAt);
        frameDur = reduced ? HandInS : FrameIn;
        chipsByFrame = true;
        closing = closePending = false;
        dealPending = false;
        openAt = c;
        openPending = true;
        settingsCard.Shown = true;
        settingsCard.Alpha.Snap(1f);
        settingsCard.Rise.Snap(0f);
        settingsCard.Scale.Snap(1f);
    }

    /// <summary>
    /// ESC 2: the sheet's way out, any of them: the frame seen 1 - OutCubic(t/0.05) from where it stands (Reduce Motion 0.06 s),
    /// the rows' wave from TickSettings (DealOut's close), the card kept until both are gone; the yellow bar off on the press
    /// frame (the old hand has none). <paramref name="chips"/>: whether the frame takes the two chips with it.
    /// </summary>
    void CloseSheet(float now, bool chips)
    {
        var c = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        frameFrom = FrameSeen(c);
        frameTo = 0f;
        frameAt = c;
        frameDur = Reduced ? HandOutS : FrameOut;
        chipsByFrame = chips;
        closeAt = c;
        closing = closePending = true;
        openPending = openBarHeld = false;
        settingsCard.Shown = false;
        if (dealBar.gameObject.activeSelf) dealBar.gameObject.SetActive(false);
    }

    /// <summary>
    /// ESC 2: an opening is a deal from the right (E's side) with no old hand, on the re-deal's numbers (SPEC §8.2, §7.2): first
    /// card 0.04 s after the press, Δ = min(0.014, 0.06/(slots - 1)), each 2.34 % of the list out, the column card 0, the dividers
    /// ticking, LANGUAGE's charms swinging as their row lands; its bar held until its row lands (TickSettings).
    /// </summary>
    void DealIn(FrontRoomsTouchLayout L)
    {
        switchAt = openAt;
        switchSide = 1;
        switchReduced = Reduced;
        dealWidth = L.SettingsListRect.width;
        var last = SlotOf(controls.SettingsSlots.Count - 1);
        switchStep = switchReduced ? 0f : Mathf.Min(DealStep, DealSpread / Mathf.Max(1, last));
        dealEnd = switchAt + (switchReduced ? HandIn + HandInS : DealInAt + last * switchStep + Mathf.Max(DealInX, TickAt + TickS));
        stripDealPending = !switchReduced;
        openBarHeld = true;
        openFocusRow = controls.ActiveSettingsRow;
        columnDealAlpha = 0f;
        if (dealBar.gameObject.activeSelf) dealBar.gameObject.SetActive(false);
    }

    /// <summary>ESC 2: the frame's seen value now; exactly its target once its time is up.</summary>
    float FrameSeen(float now)
    {
        var u = (now - frameAt) / frameDur;
        return u >= 1f ? frameTo : frameFrom + (frameTo - frameFrom) * FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u);
    }

    /// <summary>ESC 2: the glass's alpha while the sheet drives it: in OutCubic(t/0.32) from where it stood, exactly 1 once whole
    /// (CoversScreen asks for exactly 1); lifting a0 (1 - u/0.32)^2.5 from the press frame (u = 0 there: it holds), then 0.</summary>
    float GlassAlpha(float now)
    {
        if (glassMode == 1)
        {
            var u = (now - glassAt) / GlassIn;
            return u >= 1f ? 1f : glassFrom + (1f - glassFrom) * FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u);
        }
        var v = (now - glassAt) / GlassOut;
        return v >= 1f ? 0f : glassFrom * Mathf.Pow(1f - Mathf.Clamp01(v), 2.5f);
    }

    /// <summary>ESC 2: one of the sheet's chips on its way in or out: shown or not, no rise, no pop (its alpha is the frame's).</summary>
    void SheetChip(FrontRoomsTouchControls.Button button, bool on)
    {
        if (!chips.TryGetValue(button, out var item)) return;
        item.Shown = on;
        item.Rise.Snap(0f);
        item.Scale.Snap(1f);
    }

    void SheetChipAlpha(FrontRoomsTouchControls.Button button, float alpha)
    {
        if (chips.TryGetValue(button, out var item)) item.Alpha.Snap(alpha);
    }

    /// <summary>
    /// ESC 2 on the menu cards (DESIGN §11): <paramref name="screen"/> (1 the pause card, 2 CAUGHT, 3 TAP TO START) dealt in or
    /// leaving, from where everything stands, on the switch clock (t = 1/60 s on the press frame). In: the frame seen
    /// OutCubic((t - 0.03)/0.09); card k from the right at 0.04 + k Δ, Δ = min(0.014, 0.06/(slots - 1)), 2.34 % of the menu's
    /// width out, OutQuart over 0.14 s, alpha OutCubic(u/0.10); a card still showing at the press turns round at once from its x
    /// and alpha. Out: the frame 1 - OutCubic(t/0.05); card k back right from k min(0.008, 0.04/(n - 1)), 1.75 % over 0.05 s at
    /// a0 (1 - u/0.05)^2.5. Reduce Motion: no movement, no stagger, seen OutCubic((t - 0.02)/0.10) in, out in 0.06 s.
    /// </summary>
    void StartMenuMotion(int screen, bool dealIn, float now)
    {
        MenuCards();
        if (menuScreen != 0 && menuScreen != screen) EndMenuMotion();
        CutSheetClose();
        var c = now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        var reduced = Reduced;
        menuScreen = screen;
        menuIn = dealIn;
        var frameItems = MenuFrame(screen);
        if (frameItems != null)
        {
            // From where it stands (while it moves its items' alpha is the frame's Pa); the frame's clock is the menu's until rest.
            frameFrom = Mathf.Pow(Mathf.Clamp01(frameItems[0].Alpha.Current), 1f / 2.2f);
            frameTo = dealIn ? 1f : 0f;
            frameAt = c + (dealIn ? (reduced ? HandIn : FrameInAt) : 0f);
            frameDur = dealIn ? (reduced ? HandInS : FrameIn) : (reduced ? HandOutS : FrameOut);
            // Each item from its own alpha (an old fade's stagger may have them apart): seen from its own, on the frame's clock.
            foreach (var item in frameItems)
            {
                item.A0 = item.Alpha.Current;
                Hold(item, dealIn);
            }
        }
        var cards = MenuCardsOf(screen, out var slots);
        // The wave's last slot: in, the screen's own (TRY AGAIN keeps its own time, below); out, the highest card still showing.
        var last = 0;
        for (var i = 0; i < cards.Length; i++)
        {
            var item = cards[i];
            item.X0 = item.X.Current;
            item.A0 = item.Alpha.Current;
            Hold(item, dealIn);
            if (dealIn ? item != tryAgainChip : item.A0 > .003f) last = Mathf.Max(last, slots[i]);
        }
        if (dealIn) openAt = c;
        else closeAt = c;
        menuStep = dealIn ? Mathf.Min(DealStep, DealSpread / Mathf.Max(1, last)) : Mathf.Min(OutStep, OutSpread / Mathf.Max(1, last));
    }

    /// <summary>ESC 2 on the menu cards: this frame's frame alpha and each card's x and alpha; at rest exactly 1 (or 0, home), the
    /// frame's clock handed back at its rest, 0 (the sheet's own: a sheet opening next starts its frame from 0, as before).</summary>
    void TickMenuMotion(float now, float width)
    {
        if (menuScreen == 0) return;
        var reduced = Reduced;
        var moving = false;
        var frameItems = MenuFrame(menuScreen);
        if (frameItems != null)
        {
            // Each from its own seen at the press to the frame's target, on the frame's clock; exactly the target once it is up.
            moving = now < frameAt + frameDur;
            var e = moving ? FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (now - frameAt) / frameDur) : 1f;
            foreach (var item in frameItems)
            {
                var s0 = Mathf.Pow(Mathf.Clamp01(item.A0), 1f / 2.2f);
                item.Alpha.Snap(moving ? Pa(s0 + (frameTo - s0) * e) : Pa(frameTo));
            }
        }
        var cards = MenuCardsOf(menuScreen, out var slots);
        for (var i = 0; i < cards.Length; i++)
        {
            var item = cards[i];
            float x, a;
            if (menuIn)
            {
                // A card still showing turns round at once (input never waits); the others on their beats.
                var at = openAt + (reduced || item.A0 > .003f ? 0f : DealInAt + slots[i] * menuStep);
                // TRY AGAIN comes when it takes a press (TC's TryAgainDelay: a thumb still pressed from the chase).
                if (item == tryAgainChip) at = Mathf.Max(at, caughtStart + FrontRoomsTouchControls.TryAgainDelay);
                var u = now - at;
                var s0 = Mathf.Pow(Mathf.Clamp01(item.A0), 1f / 2.2f);
                var x0 = item.A0 > .003f ? item.X0 : DealInShare * width;
                x = reduced ? 0f : x0 * (1f - FrontRoomsTouchControls.OutQuart(u / DealInX));
                a = reduced ? Pa(s0 + (1f - s0) * FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, (u - HandIn) / HandInS))
                    : item.A0 + (1f - item.A0) * FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u / DealInA);
                if (u < (reduced ? HandIn + HandInS : DealInX)) moving = true;
                else { x = 0f; a = 1f; }
            }
            else
            {
                var u = now - closeAt - (reduced ? 0f : slots[i] * menuStep);
                x = reduced ? item.X0 : item.X0 + DealOutShare * width * Mathf.Clamp01(u / DealOutS);
                a = reduced ? Pa(Mathf.Pow(Mathf.Clamp01(item.A0), 1f / 2.2f) * (1f - FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u / HandOutS)))
                    : item.A0 * Mathf.Pow(1f - Mathf.Clamp01(u / DealOutS), 2.5f);
                if (u < (reduced ? HandOutS : DealOutS)) moving = true;
                else { x = 0f; a = 0f; }
            }
            item.X.Snap(x);
            item.Alpha.Snap(a);
        }
        if (moving) return;
        if (frameItems != null)
        {
            frameFrom = frameTo = 0f;
            frameAt = -10f;
        }
        menuScreen = 0;
    }

    /// <summary>ESC 2: the menu cards' motion handed over (the sheet, the END RUN question or another screen takes the items, as
    /// before): each eases on from where it stands with the old fade (shown: to 1 and home; hidden: to 0 where it is), and the
    /// frame's clock goes back to its rest, 0, so the sheet opening from the pause card starts its frame from 0 (land_escsheet).</summary>
    void EndMenuMotion()
    {
        if (menuScreen == 0) return;
        var frameItems = MenuFrame(menuScreen);
        if (frameItems != null)
        {
            foreach (var item in frameItems) Settle(item);
            frameFrom = frameTo = 0f;
            frameAt = -10f;
        }
        foreach (var item in MenuCardsOf(menuScreen, out _)) Settle(item);
        menuScreen = 0;
    }

    void Settle(Item item)
    {
        item.Alpha.Restart(item.Alpha.Current, item.Shown ? 1f : 0f, Dur(.14f), item.Shown ? Ease.OutCubic : Ease.InCubic);
        if (item.Shown) item.X.Restart(item.X.Current, 0f, Dur(.14f), Ease.OutCubic);
    }

    static void Hold(Item item, bool on)
    {
        item.Shown = on;
        if (!on) return;
        item.Rise.Snap(0f);
        item.Scale.Snap(1f);
    }

    /// <summary>ESC 2: a menu card taking the frame's clock while the sheet is still closing ends that close at once (newest wins; 0.09 s
    /// of it at most was left): the card put away with its two chips, then cleared as after any close (TickSettings).</summary>
    void CutSheetClose()
    {
        if (!closing) return;
        closing = closePending = false;
        settingsCard.Alpha.Snap(0f);
        if (!chipsByFrame) return;
        chipsByFrame = false;
        if (chips.TryGetValue(FrontRoomsTouchControls.Button.Restart, out var restart) && !restart.Shown) restart.Alpha.Snap(0f);
        if (chips.TryGetValue(FrontRoomsTouchControls.Button.SettingsClose, out var close) && !close.Shown) close.Alpha.Snap(0f);
    }

    /// <summary>ESC 2: each menu screen's frame and its cards in slot order, made once. The pause card: RESUME, SETTINGS, RESTART,
    /// RETURN TITLE (reading order, the old stagger's); CAUGHT: its four numbers (each with its label, one card each), the rule
    /// with its line (one card), TRY AGAIN (each catch deals TR5's alarm log lines between them: CaughtDeal); TAP TO START with its
    /// legend: one card.</summary>
    void MenuCards()
    {
        if (pauseCards != null) return;
        pauseFrame = new[] { pauseTitle, pauseMeta, legendA, legendB };
        caughtFrame = new[] { caughtTitle, caughtSubtitle };
        tryAgainChip = chips[FrontRoomsTouchControls.Button.TryAgain];
        pauseCards = new[]
        {
            chips[FrontRoomsTouchControls.Button.Resume], chips[FrontRoomsTouchControls.Button.Settings],
            chips[FrontRoomsTouchControls.Button.Restart], chips[FrontRoomsTouchControls.Button.ReturnTitle],
        };
        pauseSlots = new[] { 0, 1, 2, 3 };
        caughtCards = new[]
        {
            caughtNumbers[0], caughtLabels[0], caughtNumbers[1], caughtLabels[1], caughtNumbers[2], caughtLabels[2],
            caughtNumbers[3], caughtLabels[3], caughtRule, caughtLine, tryAgainChip,
        };
        caughtSlots = new[] { 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5 };
        promptCards = new[] { titlePrompt };
        promptSlots = new[] { 0 };
    }

    Item[] MenuFrame(int screen) => screen == 1 ? pauseFrame : screen == 2 ? caughtFrame : null;

    Item[] MenuCardsOf(int screen, out int[] slots)
    {
        slots = screen == 1 ? pauseSlots : screen == 2 ? caughtSlots : promptSlots;
        return screen == 1 ? pauseCards : screen == 2 ? caughtCards : promptCards;
    }

    /// <summary>A section's words sit this far under its middle.</summary>
    const float SectionLabelDrop = 4f;

    /// <summary>How far past an edge the other way a slot's or a word's line has to go before it changes what it shows (pt). At rest
    /// nothing moves, so nothing changes; but a finger held still on the list moves it by its touch's wander, a pixel or so (0.33 pt
    /// on a phone, 0.5 on an iPad), and the map's words step by whole points with it (TickPadMap), so a line resting on an edge could
    /// cross it and back every few frames: half a point either way, a change of more than a point, before it shows or hides.</summary>
    const float EdgeHold = .5f;

    // The slot each edge clipped whole last frame (its place in the list), or -1.
    int footCut = -1, topCut = -1;

    /// <summary>How far under a slot's top the middle of its words' caps sits (pt), the line the list's edges cut it by
    /// (TickSettings): a section's words SectionLabelDrop under its middle, a row's on its first line's centre line, at the open
    /// size while it is open or unfolded (its head's words); the caps read off the label's own quads (Caps, cached), so the line
    /// follows the face, the size and the language. A slot without its row yet (made later this frame, it fades in from
    /// nothing): its line's centre.</summary>
    float CapsMiddle(int i, FrontRoomsTouchControls.SettingsSlot s)
    {
        var line = s.Rest * .5f + (s.Header ? SectionLabelDrop : 0f);
        var r = i < rows.Count ? rows[i] : null;
        if (r == null || r.Header != s.Header) return line;
        var label = r.LabelOpen != null && r.LabelOpen.enabled ? r.LabelOpen : r.Label;
        return line - Caps(label).y * label.rectTransform.localScale.y;
    }

    // A word inside CONTROLLER's map or LANGUAGE's grid (TickEdgeWords): its Text, the bar its label stands on (a callout's) and that
    // callout's leader (the map's own list of its runs), what stands beside it (an action word's changed dot and padlock), the middle
    // of its caps as last read off its quads, held from the point its alignment sets it by, and what it was read for.
    sealed class EdgeWord
    {
        public Text Text;
        public Image Bar;
        public IReadOnlyList<Image> Leader;
        public Image[] Marks;
        public string ReadText;
        public Font ReadFont;
        public int ReadSize;
        public float ReadPpu;
        public TextAnchor ReadAlignment;
        public Vector2 Middle;
        public bool Line, Hidden;
    }

    // The map's words (its callouts' action words and notes, its legends, the phone's caption) and the strip's, listed once each is
    // made; whether the edges hide any of them now.
    readonly List<EdgeWord> mapWords = new List<EdgeWord>();
    readonly List<EdgeWord> gridWords = new List<EdgeWord>();
    bool mapWordsHeld, gridWordsHeld;
    // The strip's face's caps in a grid name's box (GridLine): the size, density, box height and alignment they were read for, and
    // their middle from the point the alignment sets them by.
    int gridFaceSize = -1;
    float gridFacePpu, gridFaceHeight, gridFaceMiddle;
    TextAnchor gridFaceAlignment;
    bool gridFaceRead;

    static void AddEdgeWords(List<EdgeWord> list, IList<Text> words, IList<Image> bars, IList<Image[]> marks, IList<IReadOnlyList<Image>> leaders)
    {
        for (var i = 0; i < words.Count; i++)
            list.Add(new EdgeWord { Text = words[i], Bar = bars != null ? bars[i] : null, Leader = leaders != null ? leaders[i] : null, Marks = marks != null ? marks[i] : null });
    }

    /// <summary>
    /// The words inside CONTROLLER's map and LANGUAGE's grid at the list's edges (平面视觉, 2026-11-04: the rows' rule, per line of
    /// words; later: both edges, always, with a band or without): a word an edge leaves less than half its caps of, the middle of its
    /// caps past the list's foot or its top edge (listMaskRect, as TickSettings set it), is hidden whole; with more it clips at the
    /// edge. An action word's changed dot and padlock go with it (11-04: they annotate the word; one standing alone beside a hidden
    /// word reads as a stray icon), and a callout's bar and its leader once no word on it shows (on the phone its action word alone;
    /// on a tablet its note keeps them while it shows, its type ink on the bar; later: a leader is its callout's, not the drawing's,
    /// and one running into the band or the top with no word at its end reads as a stray line). The grid goes by its lines
    /// (GridLines). The drawing (the pad's outline, buttons and sticks, a trigger's fill without its legend), a shown callout's
    /// leader, the flags and their prints clip by the mask, and a row's head goes by its own line (CapsMiddle). Hidden through the
    /// CanvasRenderer, which nothing else here sets, so each owner keeps its colours and motion. Every word here sets one line
    /// (no wrap, no break): one that ever took more is left to the mask, since its other lines may show whole.
    /// </summary>
    void TickEdgeWords()
    {
        var edges = cardViewportRight.rect;
        var toList = cardViewportRight.worldToLocalMatrix;
        // A map the old hand of a group switch holds keeps its words as they were, under its own page's edges (SPEC §8.3).
        if (!mapHeld) EdgeWords(mapWords, ref mapWordsHeld, padMap != null && padMap.Root.gameObject.activeInHierarchy, edges, toList);
        GridLines(languageStrip.Root.gameObject.activeInHierarchy, edges, toList);
    }

    // One set: each word hidden or shown by where its caps stand at the edges (a word keeps what it shows until its line is EdgeHold
    // past the other way), with what it carries; with the edges off, what it hid shown again, once.
    static void EdgeWords(List<EdgeWord> words, ref bool held, bool on, Rect edges, Matrix4x4 toList)
    {
        if (!on && !held) return;
        held = on;
        for (var i = 0; i < words.Count; i++)
        {
            var w = words[i];
            w.Hidden = on && w.Text.isActiveAndEnabled && CapsLine(w, toList, out var y) && Past(y, edges, w.Hidden ? -EdgeHold : EdgeHold);
            Show(w, !w.Hidden);
        }
        for (var i = 0; i < words.Count; i++)
        {
            var bar = words[i].Bar;
            if (bar == null || (i > 0 && words[i - 1].Bar == bar)) continue;
            var shows = !on;
            for (var j = i; j < words.Count && words[j].Bar == bar; j++) if (words[j].Text.isActiveAndEnabled && !words[j].Hidden) shows = true;
            SetShown(bar, shows);
            // Its callout's leader with it: every run the map draws for it, those a new route adds too (the map's live list).
            var leader = words[i].Leader;
            if (leader == null) continue;
            for (var j = 0; j < leader.Count; j++) SetShown(leader[j], shows);
        }
    }

    // LANGUAGE's grid by its lines (平面视觉, 11-04: "A LANGUAGE grid row is one line", its names hiding or showing together; read
    // off each name's own glyphs, the phone's second line spanned 1.3 pt and an edge between them left Deutsch alone): a line is the
    // names the strip sets on one top in its cells; its first name reads where the line's caps stand (GridLine: the strip's face, so
    // no descender and no script's own face moves it) and the line hides whole past an edge, by EdgeHold as a word. The strip's
    // other words stand on its head (the current name, the tokens by the rail), which goes by its row's line (CapsMiddle), and a
    // charm's own token (its art missing) is the charm's: they clip, as the flags do.
    void GridLines(bool on, Rect edges, Matrix4x4 toList)
    {
        if (!on && !gridWordsHeld) return;
        gridWordsHeld = on;
        for (var i = 0; i < gridWords.Count; i++)
        {
            var w = gridWords[i];
            var hidden = false;
            if (on && GridName(w.Text))
            {
                var first = i;
                for (var j = 0; j < i && first == i; j++)
                    if (GridName(gridWords[j].Text) && Mathf.Abs(gridWords[j].Text.rectTransform.anchoredPosition.y - w.Text.rectTransform.anchoredPosition.y) < .5f) first = j;
                hidden = first < i ? gridWords[first].Hidden : GridLine(w.Text, toList, out var y) && Past(y, edges, w.Hidden ? -EdgeHold : EdgeHold);
            }
            w.Hidden = hidden;
            Show(w, !hidden);
        }
    }

    // One of the grid's names: a word the strip sets itself (a charm's token is the charm's), its box under the strip's head.
    bool GridName(Text t) => t.isActiveAndEnabled && t.transform.parent == languageStrip.Root && -t.rectTransform.anchoredPosition.y >= LanguageMetrics.Row;

    // Where a grid line's caps stand, in the list's own space (y up): the line's cap top + 1/2 the face's cap height, from the
    // baseline the strip's own face (Source Serif 4 at the names' size, in the name's box) takes there, whatever the name's case or
    // its script's face. Read again only when the size, the density, the box's height or the alignment change, and held from the
    // point the alignment sets it by, so the line moving with the list needs no new reading.
    bool GridLine(Text t, Matrix4x4 toList, out float y)
    {
        var box = t.rectTransform.rect;
        var ppu = t.pixelsPerUnit;
        if (gridFaceSize != t.fontSize || gridFacePpu != ppu || gridFaceHeight != box.height || gridFaceAlignment != t.alignment)
        {
            gridFaceSize = t.fontSize;
            gridFacePpu = ppu;
            gridFaceHeight = box.height;
            gridFaceAlignment = t.alignment;
            gridFaceRead = FaceMiddle(t, serif, SerifCapHeightEm, out var middle);
            gridFaceMiddle = middle - AlignedAt(box, t.alignment).y;
        }
        y = gridFaceRead ? toList.MultiplyPoint3x4(t.rectTransform.TransformPoint(AlignedAt(box, t.alignment) + new Vector2(0f, gridFaceMiddle))).y : 0f;
        return gridFaceRead;
    }

    // The middle of a face's caps on the line a Text's box sets (pt from its rect's pivot, y up): the baseline under a capital H, its
    // quad's foot less the glyph's own minY at the size the generator draws it (FrontRoomsKeyHud.MapLineBaseline's reading), then half
    // the face's cap height. False with nothing drawn.
    static bool FaceMiddle(Text t, Font face, float capHeightEm, out float middle)
    {
        middle = 0f;
        if (face == null) return false;
        var settings = t.GetGenerationSettings(t.rectTransform.rect.size);
        settings.font = face;
        settings.fontStyle = FontStyle.Normal;
        var generator = new TextGenerator();
        generator.Populate("H", settings);
        if (generator.vertexCount < 4) return false;
        var verts = generator.verts;
        var foot = Mathf.Min(Mathf.Min(verts[0].position.y, verts[1].position.y), Mathf.Min(verts[2].position.y, verts[3].position.y));
        var ppu = Mathf.Max(.01f, t.pixelsPerUnit);
        var size = Mathf.RoundToInt(t.fontSize * ppu);
        face.RequestCharactersInTexture("H", size, FontStyle.Normal);
        if (!face.GetCharacterInfo('H', out var glyph, size, FontStyle.Normal))
        {
            size = Mathf.FloorToInt(t.fontSize * ppu);
            face.RequestCharactersInTexture("H", size, FontStyle.Normal);
            if (!face.GetCharacterInfo('H', out glyph, size, FontStyle.Normal)) return false;
        }
        middle = (foot - glyph.minY) / ppu + t.fontSize * capHeightEm * .5f;
        return true;
    }

    // The middle of a word's caps in the list's own space (y up), as Caps reads them off its quads: read again only when its words,
    // face, size, density or alignment change, and held from the point its alignment sets it by in its rect, so a legend's pop or a
    // label's new width moves it with no new reading. False with no caps, or with more than one line.
    static bool CapsLine(EdgeWord w, Matrix4x4 toList, out float y)
    {
        var t = w.Text;
        var box = t.rectTransform.rect;
        var ppu = t.pixelsPerUnit;
        if (!string.Equals(w.ReadText, t.text) || !ReferenceEquals(w.ReadFont, t.font) || w.ReadSize != t.fontSize || w.ReadPpu != ppu || w.ReadAlignment != t.alignment)
        {
            w.ReadText = t.text;
            w.ReadFont = t.font;
            w.ReadSize = t.fontSize;
            w.ReadPpu = ppu;
            w.ReadAlignment = t.alignment;
            var caps = Vector4.zero;
            var lines = 0;
            w.Line = !string.IsNullOrEmpty(t.text) && ReadCaps(t, out caps, out lines) && lines == 1;
            w.Middle = w.Line ? new Vector2(caps.x, caps.y) - AlignedAt(box, t.alignment) : Vector2.zero;
        }
        y = w.Line ? toList.MultiplyPoint3x4(t.rectTransform.TransformPoint(AlignedAt(box, t.alignment) + w.Middle)).y : 0f;
        return w.Line;
    }

    // The point a text's alignment sets it by in its rect (from the pivot): its top, middle or foot, at its left, centre or right.
    static Vector2 AlignedAt(Rect r, TextAnchor a)
    {
        var column = (int)a % 3;
        var row = (int)a / 3;
        return new Vector2(column == 0 ? r.xMin : column == 1 ? r.center.x : r.xMax, row == 0 ? r.yMax : row == 1 ? r.center.y : r.yMin);
    }

    // A word or a bar hidden or shown by its CanvasRenderer's alpha; its colour stays its owner's.
    static void SetShown(Graphic g, bool shown)
    {
        var alpha = shown ? 1f : 0f;
        if (g.canvasRenderer.GetAlpha() != alpha) g.canvasRenderer.SetAlpha(alpha);
    }

    // A word hidden or shown with what it carries.
    static void Show(EdgeWord w, bool shown)
    {
        SetShown(w.Text, shown);
        if (w.Marks == null) return;
        for (var i = 0; i < w.Marks.Length; i++) SetShown(w.Marks[i], shown);
    }

    // A line past the list's top edge or its foot by more than <paramref name="by"/> (pt; the list's own space, y up).
    static bool Past(float y, Rect edges, float by) => y > edges.yMax + by || y < edges.yMin - by;

    readonly float[] tabWidths = new float[4];

    static FrontRoomsLanguageStrip.Metrics LanguageMetrics => FrontRoomsTouchLayout.LanguageMetrics;

    /// <summary>Where the row's word ends. A single-column sheet gives the word's room to the strip, so the charms keep their
    /// spec gaps: the key at the strip's head says what the row is, as it does for a player who can't read the word. Touch
    /// picks by slide and lift (FrontRoomsTouchControls.Move), so charms under 44 pt apart stay safe (2026-10-31).</summary>
    float LanguageLabelEnd(string label) =>
        controls.Layout.SettingsSingleColumn ? -FrontRoomsLanguageStrip.MarkGap
            : FrontRoomsLanguageStrip.LabelWidth(FrontRoomsSettingsMenu.TextWidth(label, FrontRoomsSettingsMenu.Touch.Label, false), FrontRoomsSettingsMenu.Touch.Label);

    /// <summary>The LANGUAGE strip over its row, in the list's mask: from past the row's word to the list's right end. With its grid
    /// out (E4b, the desktop's E3 on touch) the cells stand under the row's head, five a line across the row from where its word
    /// starts; the model hit-tests them on LanguageRowRect.</summary>
    void TickLanguageStrip(FrontRoomsTouchLayout L, Vector2 card, Vector2 cardCenter)
    {
        controls.LanguageStripRect = default;
        controls.LanguageRowRect = default;
        var showing = false;
        var row = default(FrontRoomsTouchControls.SettingsSlot);
        var at = -1;
        var slots = controls.SettingsSlots;
        for (var i = 0; i < slots.Count; i++)
            if (slots[i].Row != null && slots[i].Row.Kind == FrontRoomsSettingsMenu.Kind.Language) { row = slots[i]; at = i; showing = true; }
        if (!showing || controls.SettingsPeek)
        {
            // Out of ASSIST by a group switch the strip follows its old row's card out, and hides as that card ends (TickOldHand,
            // SPEC §8.4); a swing waiting for a LANGUAGE row is dropped.
            if (stripView == null) languageStrip.SetActive(false);
            stripDealPending = false;
            return;
        }
        // A new ASSIST takes the strip back from the old hand at once (the desktop's PlaceLanguageStrip).
        if (stripView != null) ReturnStrip();
        var m = LanguageMetrics;
        var list = L.SettingsListRect;
        var left = row.Rect.x + FrontRoomsLanguageStrip.StartAfter(m, LanguageLabelEnd(row.Label));
        var top = row.Rect.yMax + controls.SettingsScroll;
        var rect = new Rect(left, top - m.Row, list.xMax - left, m.Row);
        rect = FrontRoomsHandheld.ClearRect(rect, true);
        controls.LanguageStripRect = rect;
        controls.LanguageRowRect = new Rect(row.Rect.x, top - row.Rect.height, row.Rect.width, row.Rect.height);
        languageStrip.Layout(m, rect.width);
        // While a group switch deals it in, the strip moves as its row's card: that card's x here, its alpha on the strip's group
        // (SPEC §8.4); its taps stay where the row is at rest, as every row's.
        var now = FrontRoomsTouchMotion.Now;
        var dealing = Dealing(now);
        var u = dealing ? SinceDealt(SlotOf(at), now) : 0f;
        languageStrip.PlaceAt(rect.x - listMaskRect.xMin + (dealing ? DealtX(u) : 0f), listMaskRect.yMax - rect.yMax);
        // The grid's cells: 60 px at the charms' .6 scale on the desktop, so 50 pt on a phone and 55 on a tablet; two lines and the
        // gap under them make the row's unfolded height.
        var cellH = Mathf.Round(60f * m.Scale / .6f);
        controls.LanguageGridHeight = 2f * cellH + Mathf.Round(14f * m.Scale / .6f);
        languageStrip.PlaceGrid(row.Rect.x - rect.x, m.Row, row.Rect.width / FrontRoomsLanguageStrip.GridColumns, cellH);
        languageStrip.Root.SetAsLastSibling();
        languageStrip.SetActive(true);
        stripGroup.alpha = dealing ? DealtAlpha(u) : 1f;
        // LANGUAGE dealt in: its charms swing once as its card lands, at the card's start + 0.10 s, against the side it came from
        // (SPEC §7.7, §8.4; FrontRoomsLanguageStrip.Deal draws it, never under Reduce Motion). After SetActive, whose Snap
        // clears it.
        if (stripDealPending)
        {
            stripDealPending = false;
            languageStrip.Deal(switchSide, switchAt + DealInAt + SlotOf(at) * switchStep + SwingAt - now);
        }
        languageStrip.DrawRule(list.xMax - rect.x, rect.xMax - list.xMax);
        var pressed = controls.PressedButton == FrontRoomsTouchControls.Button.LanguageRow ? controls.PressedSettingsRow : -1;
        languageStrip.Pressed = pressed >= 0 ? pressed : -1;
        if (controls.ActiveSettingsRow != row.Id) languageStrip.Reset();
        languageStrip.Animate();
    }

    /// <summary>The picture column (a tablet's sheet; SETTINGS_MOTION.md: the right column keeps only pictures): on GRAPHICS the
    /// live game at the current settings, the frame rate in its corner, a tap on it the game full screen; on a phone row (IA
    /// §8.3, the desktop's DrawDetail, DV:1686-1705) the live game with the phone over it, at its in-game share and place, a tap
    /// on it the phone full screen; with LANGUAGE's grid out the game's words in the language under the finger, before it is
    /// picked (设置菜单's FrontRoomsLanguagePreview, as the desktop's). Other rows and tabs leave it empty.</summary>
    void TickDetailColumn(FrontRoomsTouchLayout L, System.Func<Vector2, Vector2> local)
    {
        var rect = L.SettingsDetailRect;
        var graphics = controls.SettingsTab == FrontRoomsSettingsMenu.Tab.Graphics;
        var language = controls.SettingsTab == FrontRoomsSettingsMenu.Tab.Assist && controls.LanguageUnfolded;
        // The picture row: the focused row with a pad or the keys, the open row with touch (TC PictureRow).
        var row = rect.width > 1f && !graphics ? controls.PictureRow : null;
        var phone = row != null && row.Visual ? row.PhonePage : null;
        var picture = graphics || phone.HasValue;
        columnPage = null;
        // A group switch's leaving column has the picture's parts for 0.05 s and nothing here touches them (SPEC §8.4, §8.6). A
        // phone row's picture wanted meanwhile takes them back at once; GRAPHICS' waits for its card 0 to show, so the leaving
        // card keeps its frames (the desktop's DrawDetail and ColumnDue since 设置菜单's 14:11 landing, SPEC §7.8).
        if (columnLent && picture && rect.width > 1f && (phone.HasValue || ColumnDue(FrontRoomsTouchMotion.Now))) ReturnColumn();
        detailRoot.gameObject.SetActive(rect.width > 1f && (picture || language));
        controls.SettingsPreviewRect = default;
        if (!columnLent)
        {
            preview.gameObject.SetActive(picture);
            previewKeyline.gameObject.SetActive(picture);
            previewCaption.gameObject.SetActive(picture);
            // FRAME RATE NOW is GRAPHICS' alone (the desktop's, DV:1695).
            previewFrameWord.gameObject.SetActive(graphics);
            previewFrameLine.gameObject.SetActive(graphics);
            foreach (var d in previewDashes) d.gameObject.SetActive(graphics);
            columnPhone.gameObject.SetActive(phone.HasValue);
        }
        languagePreview.SetActive(language && rect.width > 1f && !controls.SettingsPeek);
        if (rect.width <= 1f) return;
        // The peek has the phone: the column keeps its page, to take it back once the peek is gone.
        if (controls.SettingsPeek) { columnPage = phone; return; }
        var w = rect.width;
        var top = rect.yMax - 8f;
        if (language)
        {
            // The preview fills the column down to the home indicator's clearance, stepping aside as a whole for a camera or a corner.
            var h = Mathf.Max(120f, rect.height - 8f - L.SettingsBottomInset);
            var area = new Rect(rect.x, top - h, w, h);
            var x = rect.x + FrontRoomsHandheld.ClearRect(area, false, 12f, FrontRoomsHandheld.HudCornerGap).x - area.x;
            languagePreview.Layout(w, h);
            languagePreview.Root.anchoredPosition = local(new Vector2(x, top));
            var under = languageStrip.HighlightedLanguage;
            languagePreview.Show(under != FrontRoomsLanguage.Current ? under : null);
            languagePreview.Animate();
            return;
        }
        if (!picture) return;
        var frame = L.Frame;
        var ph = Mathf.Round(w * frame.y / Mathf.Max(1f, frame.x));
        // The column steps aside as a whole for a camera or a corner (16 pt from a curve).
        var block = new Rect(rect.x, top - ph - 36f, w, ph + 36f);
        var left = rect.x + FrontRoomsHandheld.ClearRect(block, false, 12f, FrontRoomsHandheld.HudCornerGap).x - block.x;
        var pr = new Rect(left, top - ph, w, ph);
        // GRAPHICS wanted while the leaving column still has the parts (a phone row's picture leaving straight into GRAPHICS):
        // they stay as they are until its card 0 shows, the picture rendering on into them, at most two frames (SPEC §7.8).
        if (columnLent) { controls.SettingsPreviewRect = pr; previewWanted = settingsCard.Alpha.Current > .5f; return; }
        if (graphics) TickPreviewFrame(pr, local);
        preview.rectTransform.sizeDelta = pr.size;
        preview.rectTransform.anchoredPosition = local(pr.center);
        previewKeyline.rectTransform.sizeDelta = pr.size + Vector2.one * 2f;
        previewKeyline.rectTransform.anchoredPosition = local(pr.center);
        controls.SettingsPreviewRect = pr;
        previewWanted = settingsCard.Alpha.Current > .5f;
        previewCaption.rectTransform.sizeDelta = new Vector2(w, 14f);
        previewCaption.rectTransform.anchoredPosition = local(new Vector2(left + w * .5f, top - ph - 6f - 7f));
        // A live picture is framed by its ring alone (nothing under it to show through while it deals); the 35 % card only while
        // there is no picture (设置菜单's FramePicture, 12-05).
        var live = preview.color.a > 0f;
        previewKeyline.enabled = !live;
        foreach (var edge in previewEdges) edge.enabled = live;
        if (!phone.HasValue) return;
        // The phone's rect is the picture's, which keeps the screen's shape: the whole screen scaled into it, the phone keeps its
        // in-game share and place (PV DrawPreview).
        columnPhone.sizeDelta = pr.size;
        columnPhone.anchoredPosition = local(pr.center);
        columnPage = phone;
    }

    /// <summary>CONTROLLER's map in its row (E4c; SETTINGS_MOTION.md: "On the phone the controller fills the 710 pt list"): made
    /// once the row is listed, folded and hidden, under its own clip in the list's mask, as wide as that mask, its words at the touch
    /// sizes; the clip is the part of the row unfolded so far, so the graph fades in only there (as the desktop's, VL487 D-3). It
    /// plays its reveal as the model unfolds it and its fade as it folds; the model reads where it is for taps and the list's
    /// follow.</summary>
    void TickPadMap(FrontRoomsTouchLayout L)
    {
        controls.PadMapRect = default;
        controls.PadMapChosenRect = default;
        var slot = default(FrontRoomsTouchControls.SettingsSlot);
        var found = false;
        foreach (var s in controls.SettingsSlots)
            if (!s.Header && s.Row != null && s.Row.Key == FrontRoomsSettingsMenu.Key.PadMap) { slot = s; found = true; }
        if (!found || controls.SettingsPeek)
        {
            // An unfolded map leaving CONTROLS by a group switch stays with the old hand, one card with its list, until that card
            // ends (SPEC §8.3, §8.4); one still folding is cut here, on the press frame, as the desktop's (§7.9).
            if (!mapHeld && padMap != null && padMap.Root.gameObject.activeSelf) padMap.SetActive(false);
            padMapShown = false;
            return;
        }
        // Made and fitted while the row is still folded (11-04): the model follows the row to its unfolded height in the frame it
        // unfolds (FollowRow), before this tick, so PadMapHeight has to be the map's by then. Made on the first unfold, the map
        // was followed at the model's 300 pt default: an iPad's first unfolded map ran 55 pt past the list's foot, its grips cut
        // by the footer band and the row over it sliced by the list's top.
        if (padMap == null)
        {
            padClip = Node("controller map clip", cardViewportRight, Vector2.zero, false);
            padClip.gameObject.AddComponent<RectMask2D>();
            padMap = FrontRoomsKeyMapView.CreatePad(padClip, bayon, plex, Paper, Ink, Accent, PadMapTextScale);
            // The phone fits the whole drawing in the list (平面视觉 VL498): its callouts read the action word alone, the chosen
            // one's note goes under the drawing. A tablet keeps both lines on every callout.
            padMap.ShowNotes = FrontRoomsHandheld.IsTablet;
            padCaption = Txt("controller map caption", padClip, string.Empty, plex, 11, WithAlpha(Paper, .8f), TextAnchor.UpperCenter, new Vector2(400f, PadCaptionH));
            var ct = padCaption.rectTransform;
            ct.anchorMin = ct.anchorMax = new Vector2(0f, 1f);
            ct.pivot = new Vector2(.5f, 1f);
            controls.PadMap = padMap;
            // Its words, what they carry, their callouts' leaders, and the caption for the list's edges (TickEdgeWords).
            var words = new List<Text>();
            var bars = new List<Image>();
            var marks = new List<Image[]>();
            var leaders = new List<IReadOnlyList<Image>>();
            padMap.ListWords(words, bars, marks, leaders);
            words.Add(padCaption);
            bars.Add(null);
            marks.Add(null);
            leaders.Add(null);
            AddEdgeWords(mapWords, words, bars, marks, leaders);
        }
        var want = controls.MapUnfolded || slot.Fold > 0f;
        if (want && controls.MapUnfolded != padMapShown)
        {
            padMapShown = controls.MapUnfolded;
            if (padMapShown) { padMap.SetActive(true); padMapRecheck = true; padMap.PlayOpen(); }
            else padMap.PlayClose();
        }
        var list = L.SettingsListRect;
        var view = controls.SettingsScrollViewport;
        // The phone fits the height too (VL498): the drawing, its pads and its caption within the list under the row's head.
        var caption = padMap.ShowNotes ? 0f : PadCaptionGap + PadCaptionH;
        var shown = view.height - L.SettingsBottomInset - slot.Rest;
        var tall = padMap.ShowNotes ? float.PositiveInfinity : shown - 2f * PadMapPad - caption;
        // Again whenever the list's size (a pad's footer band coming or going) or the language changes; on an unfold the scale
        // it has is checked against its words as they are now.
        var room = new Vector3(list.width, view.height, L.SettingsBottomInset);
        var changed = room != padMapFitRoom || !ReferenceEquals(padMapFitLang, FrontRoomsLanguage.Current);
        if (changed || padMapRecheck)
        {
            padMapFitRoom = room;
            padMapFitLang = FrontRoomsLanguage.Current;
            padMapRecheck = false;
            FitPadMap(list, tall, !changed);
            // The phone's row ends where the list's view does, whatever height its drawing fitted to (11-04: ending under its
            // drawing, its foot moved with that height, and the row under it put its RESET keyline 1 pt, then 0.01 pt, over the
            // footer band's edge); TickSettings clips the list at its foot. A tablet's row is as tall as its drawing, the rows under
            // it in view.
            var h = Mathf.Ceil(padMap.Bounds.height + 2f * PadMapPad + caption);
            controls.PadMapHeight = padMap.ShowNotes ? h : Mathf.Max(h, shown);
        }
        if (!want)
        {
            if (padMap.Root.gameObject.activeSelf) padMap.SetActive(false);
            padMapShown = false;
            return;
        }
        var b = padMap.Bounds;
        // The row's top on screen; the clip is its unfolded part, from under its head down to its foot as it is now.
        var top = slot.Rect.yMax + controls.SettingsScroll;
        var shownH = Mathf.Max(0f, slot.Rect.height - slot.Rest);
        // As wide as the list's mask, 16 pt past the list on both sides: the drawing is fitted to the list by its labels at rest,
        // and a wider bar (the cursor's hint, a socket, a frame) has this much beside it before it stands in over its leader
        // (KeyMapView's Room, which reads this clip). Not on into a tablet's picture column, empty while the map is out: the mask
        // is the group switch's old hand's too (DealOut), and a listening label on the right would gain only what it steps in (14 pt
        // in English).
        var clip = new Rect(list.x - 16f, top - slot.Rest - shownH, list.width + 32f, shownH);
        padClip.anchoredPosition = clip.center - listMaskRect.center;
        padClip.sizeDelta = clip.size;
        // Centred on the list on whole points, and inside it at both sides wherever it fits (FitPadMap). The Bounds are the labels at
        // rest, each under its own note (option B, 12-20), so neither the choice, a flash, listening nor asking moves the drawing or
        // its scale; a bind that sends a label to the other column can change them.
        var x = Mathf.Round(list.x + (list.width - b.width) * .5f - b.x);
        var xFrom = Mathf.Ceil(list.x - b.x - .001f);
        var xTo = Mathf.Floor(list.xMax - b.xMax + .001f);
        if (xFrom <= xTo) x = Mathf.Clamp(x, xFrom, xTo);
        // A swap that sends a longer label to the other column moves the drawing: in 0.22 s, never in one frame (USE with SLOW was a jump of
        // 30 pt on an iPad); at once under Reduce Motion, and on an unfold, a new list size or another language.
        if (padMapSettled && !changed && slot.Fold >= 1f && !Reduced) padMapX.To(x, .22f, Ease.OutCubic);
        else padMapX.Snap(x);
        padMapSettled = slot.Fold >= 1f;
        var origin = new Vector2(Mathf.Round(padMapX.Current), Mathf.Round(top - slot.Rest - PadMapPad + b.y));
        padMap.PlaceAt(origin.x - clip.xMin, clip.yMax - origin.y);
        padMap.Animate();
        // The chosen callout's note under the drawing on the phone, brighter while it listens: centred on the pad's middle, half
        // the map's width (KeyMapView.Pad draws the body, triggers, shoulders, VIEW and MENU about it), as far as the list allows
        // (11-04: centred on the list, it sat 16 pt left of the pad).
        padCaption.enabled = !padMap.ShowNotes;
        if (padCaption.enabled)
        {
            var note = padMap.ChosenNote;
            if (padCaption.text != note) padCaption.text = note;
            padCaption.color = WithAlpha(Paper, padMap.Capturing ? 1f : .8f);
            var half = Mathf.Min(padCaption.preferredWidth, list.width) * .5f;
            var axis = Mathf.Clamp(origin.x + FrontRoomsKeyMapView.Width * .5f * padMap.Scale, list.x + half, list.xMax - half);
            padCaption.rectTransform.sizeDelta = new Vector2(2f * Mathf.Min(axis - list.x, list.xMax - axis), PadCaptionH);
            padCaption.rectTransform.anchoredPosition = new Vector2(axis - clip.xMin, -(clip.yMax - (origin.y - (b.y + b.height)) + PadCaptionGap));
        }
        controls.PadMapRect = Rect.MinMaxRect(clip.xMin, Mathf.Max(clip.yMin, view.yMin), clip.xMax, Mathf.Min(clip.yMax, view.yMax));
        controls.PadMapOrigin = origin;
        var cr = padMap.ChosenRect;
        controls.PadMapChosenRect = new Rect(origin.x + cr.x, origin.y - cr.yMax, cr.width, cr.height);
    }

    /// <summary>Sets the map to the largest scale, at most 1.45x and at least .3x, at which its Bounds (every label with its resting
    /// bar where Declutter put it, every part) lie inside the list's width with the drawing on whole points, and on the phone within
    /// <paramref name="tall"/>. The words keep their size while the drawing scales, so the Bounds grow along a line that does not
    /// start at 0, and the scale times room over size falls short of it (11-04: three such passes left an iPad's map 6 pt wider than
    /// its list, the USE bar 2.6 pt past its right edge and MOVE's 3.6 pt past its left). From 1x each try aims where the line
    /// through the last two meets the room, half a point inside it, the first from that ratio; the largest scale that fits is kept,
    /// between the two that bound it, until it is within 1.5 pt of the room (or at 1.45x, or the two are .0002 apart). Always from
    /// 1x, so one room gives one scale whatever came before; <paramref name="recheck"/> keeps the scale it has while that still fits
    /// as closely.</summary>
    void FitPadMap(Rect list, float tall, bool recheck)
    {
        if (recheck && PadMapFits(list, tall, padMap.Scale, out var held) && held < 1.5f) return;
        var fit = 0f;
        var over = PadMapMaxScale + 1f;
        var k = 1f;
        var lastK = 0f;
        var lastSlack = 0f;
        for (var i = 0; i < 10; i++)
        {
            var fits = PadMapFits(list, tall, k, out var slack);
            var b = padMap.Bounds;
            if (fits) fit = k;
            else over = k;
            if (fits && (slack < 1.5f || k >= PadMapMaxScale)) return;
            var floor = fit > 0f ? fit : PadMapMinScale;
            if (over <= PadMapMinScale || Mathf.Min(over, PadMapMaxScale) - floor < .0002f) break;
            var next = i == 0 || Mathf.Abs(slack - lastSlack) < .001f
                ? k * Mathf.Min((list.width - .5f) / Mathf.Max(1f, b.width), (tall - .5f) / Mathf.Max(1f, b.height))
                : k + (slack - .5f) * (k - lastK) / (lastSlack - slack);
            next = Mathf.Clamp(next, PadMapMinScale, PadMapMaxScale);
            // Outside the two that bound it: halfway between them.
            if (next >= over || (fit > 0f && next <= fit)) next = (floor + Mathf.Min(over, PadMapMaxScale)) * .5f;
            lastK = k;
            lastSlack = slack;
            k = next;
        }
        k = fit > 0f ? fit : PadMapMinScale;
        if (!Mathf.Approximately(padMap.Scale, k)) padMap.SetScale(k);
    }

    /// <summary>The map laid out at scale <paramref name="k"/> (again at the scale it has: its words may be another language's now):
    /// whether its Bounds lie inside the list's width with the drawing on whole points and within <paramref name="tall"/>, and how
    /// near the closer of the two comes to its room.</summary>
    bool PadMapFits(Rect list, float tall, float k, out float slack)
    {
        if (Mathf.Approximately(padMap.Scale, k)) padMap.Refresh(false);
        else padMap.SetScale(k);
        var b = padMap.Bounds;
        slack = Mathf.Min(list.width - b.width, tall - b.height);
        return b.height <= tall + .001f && Mathf.Ceil(list.x - b.x - .001f) <= Mathf.Floor(list.xMax - b.xMax + .001f);
    }

    /// <summary>A map row unfolding: its name grows as an open row's does (1.4x, never into the row's right end; the resting Label
    /// while it is folded).</summary>
    void GrowFoldLabel(RowView r, FrontRoomsTouchControls.SettingsSlot s, float labelWidth)
    {
        var moving = s.Fold > .0005f;
        r.Label.enabled = !moving;
        r.LabelOpen.enabled = moving;
        if (!moving) return;
        if (r.LabelOpen.text != s.Label) r.LabelOpen.text = s.Label;
        var gen = r.Label.cachedTextGenerator;
        var restSize = r.Label.resizeTextForBestFit && gen != null && gen.fontSizeUsedForBestFit > 0
            ? gen.fontSizeUsedForBestFit / Mathf.Max(.01f, r.Label.pixelsPerUnit) : r.Label.fontSize;
        var openSize = (float)Mathf.Max(1, r.LabelOpen.fontSize);
        var k = restSize * (1f + FrontRoomsTouchControls.TitleGrow * s.Fold) / openSize;
        var full = r.LabelOpen.preferredWidth;
        if (full > 1f) k = Mathf.Min(k, Mathf.Max(restSize / openSize, (labelWidth - 24f) / full));
        var lt = r.LabelOpen.rectTransform;
        lt.sizeDelta = new Vector2(Mathf.Max(labelWidth, full + 4f), 30f);
        lt.anchoredPosition = new Vector2(0f, -s.Rest * .5f);
        lt.localScale = new Vector3(k, k, 1f);
        r.LabelOpen.color = Paper;
    }

    /// <summary>The frame rate in the picture's bottom-right corner, 8 pt in: the word and the reading over the dashes.</summary>
    void TickPreviewFrame(Rect picture, System.Func<Vector2, Vector2> local)
    {
        const float inset = 8f, dash = 14f, pitch = 17f, gap = 12f;
        var fps = FrontRoomsQuality.MeasuredFps;
        var lit = Mathf.Clamp(Mathf.RoundToInt(10f * fps / Mathf.Max(1, FrontRoomsQuality.TargetFps)), 0, 10);
        var right = picture.xMax - inset;
        var dashY = picture.y + inset + 2f;
        for (var i = 0; i < previewDashes.Length; i++)
        {
            previewDashes[i].rectTransform.anchoredPosition = local(new Vector2(right - (previewDashes.Length - i) * pitch + (pitch - dash) + dash * .5f, dashY));
            previewDashes[i].color = WithAlpha(Paper, i < lit ? 1f : .2f);
        }
        // Its numbers in fixed columns, so the corner holds still as they change.
        previewFrameLine.text = Mathf.RoundToInt(fps).ToString().PadLeft(3) + " FPS  ·  " + (1000f / Mathf.Max(1f, fps)).ToString("0.0").PadLeft(5) + " MS";
        var lineW = FrontRoomsSettingsMenu.TextWidth("000 FPS  ·  000.0 MS", 11f, true);
        var lineY = dashY + 4f + 9f;
        previewFrameLine.rectTransform.sizeDelta = new Vector2(picture.width - 2f * inset, 14f);
        previewFrameLine.rectTransform.anchoredPosition = local(new Vector2(right - (picture.width - 2f * inset) * .5f, lineY));
        // A picture too small for the word keeps the reading.
        var wordW = picture.width - 2f * inset - lineW - gap;
        previewFrameWord.enabled = previewFrameWord.preferredWidth <= wordW;
        previewFrameWord.rectTransform.sizeDelta = new Vector2(Mathf.Max(1f, wordW), 14f);
        previewFrameWord.rectTransform.anchoredPosition = local(new Vector2(picture.xMin + inset + wordW * .5f, lineY));
    }

    // ------------------------------------------------------------ a row opens in place (SETTINGS_MOTION.md, E4 touch)

    // An open row's second line, below its first line (touch pt): the sentence's block centred 19 below it in a 2x row (from 4
    // below it when taller), the notes at NoteDY, the default's rule under its note, the default (and a picture row's TAP HERE line
    // beside it) as far above the row's bottom as DefaultDY is below the first line's bottom in a 2x row; FRAME RATE NOW's trace
    // between 8 below the first line and 12 above the 2x row's bottom.
    const float SentenceDY = 19f, TraceTop = 8f, TraceBottom = 12f;

#if UNITY_EDITOR || DEVELOPMENT_BUILD
    static readonly HashSet<string> warnedNotes = new HashSet<string>();
#endif

    /// <summary>A picture row on a sheet without the picture (the phone): its second line shows the game full screen.</summary>
    bool TapLine(FrontRoomsSettingsMenu.Row row) => row != null && row.Visual && !controls.Layout.SettingsPictures;

    static string TapWords => FrontRoomsLanguage.T("TAP HERE TO SEE IT FULL SCREEN");

    // The second line's right end, DEFAULT  BALANCED; QUALITY names this device, as the explanation column did.
    static string DefaultLineOf(FrontRoomsSettingsMenu.Row row) => row.Key == FrontRoomsSettingsMenu.Key.Quality && row.DefaultText.Length > 0
        ? FrontRoomsLanguage.F("DEFAULT  {0}", row.DefaultText + " " + FrontRoomsLanguage.T("ON THIS DEVICE")) : row.DefaultLine;

    // The centre of the note under option or stop i, from the row's left end.
    static float NoteCentre(FrontRoomsSettingsMenu.Row row, int i, float w, FrontRoomsSettingsMenu.Metrics m)
    {
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Slider)
        {
            FrontRoomsSettingsMenu.TrackSpan(m, out var low, out _);
            return w - low + Mathf.Round(m.Track * FrontRoomsSettingsMenu.StopPosition(row, i));
        }
        if (row.Options == null || i >= row.Options.Length) return w;
        var x = w - FrontRoomsSettingsMenu.ControlWidth(row, m);
        for (var k = 0; k < i; k++) x += FrontRoomsSettingsMenu.CellWidth(row, k, m);
        return x + FrontRoomsSettingsMenu.CellWidth(row, i, m) * .5f;
    }

    /// <summary>The room left of a row's control, its notes and its default, where its sentence wraps: 28 pt clear of them, at
    /// least SentenceMin. FRAME RATE NOW's sentence takes the left half; its trace is the right.</summary>
    float SentenceRoom(FrontRoomsSettingsMenu.Row row, float w)
    {
        var m = FrontRoomsSettingsMenu.Touch;
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Meter) return Mathf.Max(SentenceMin, Mathf.Round(w * .48f));
        var left = w - FrontRoomsSettingsMenu.ControlWidth(row, m);
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Keys) left = w - FrontRoomsSettingsMenu.TextWidth(row.ValueText, m.Label, true);
        var notes = row.Notes;
        if (notes != null && row.Kind == FrontRoomsSettingsMenu.Kind.Switch)
            foreach (var n in notes) left = Mathf.Min(left, w - FrontRoomsSettingsMenu.TextWidth(n, NoteSize, true));
        else if (notes != null && (row.Kind == FrontRoomsSettingsMenu.Kind.Segments || row.Kind == FrontRoomsSettingsMenu.Kind.Slider))
            for (var i = 0; i < notes.Length; i++)
                if (!string.IsNullOrEmpty(notes[i])) left = Mathf.Min(left, NoteCentre(row, i, w, m) - FrontRoomsSettingsMenu.TextWidth(notes[i], NoteSize, true) * .5f);
        var line = DefaultLineOf(row);
        if (line.Length > 0) left = Mathf.Min(left, w - FrontRoomsSettingsMenu.TextWidth(line, NoteSize, true));
        return Mathf.Max(SentenceMin, Mathf.Floor(left - 28f));
    }

    // The sentence's height at a width (Source Serif 14, never cut), measured on the probe once per words and width.
    float SentenceBlock(FrontRoomsSettingsMenu.Row row, float room)
    {
        var words = row.Explain ?? string.Empty;
        if (words.Length == 0 || sentenceProbe == null) return 0f;
        var key = words + "\n" + room.ToString("0");
        if (openHeightTexts.TryGetValue(row, out var seen) && seen == key && openHeights.TryGetValue(row, out var known)) return known.x;
        if (openHeights.Count > 256) { openHeights.Clear(); openHeightTexts.Clear(); }
        sentenceProbe.text = words;
        sentenceProbe.rectTransform.sizeDelta = new Vector2(room, 40f);
        var block = Mathf.Ceil(sentenceProbe.preferredHeight);
        openHeightTexts[row] = key;
        openHeights[row] = new Vector4(block, room, 0f, 0f);
        return block;
    }

    // The second line measured at a row width: the sentence's room and height, whether a picture row's TAP HERE line shares the
    // default's line or, too long for it, takes its own under the sentence; returns the second line's height.
    float SecondLineHeight(FrontRoomsSettingsMenu.Row row, float w, float rest, out float room, out float block, out bool stacked)
    {
        room = SentenceRoom(row, w);
        block = SentenceBlock(row, room);
        stacked = false;
        if (!TapLine(row)) return block <= rest + .5f ? rest : block + 13f;
        stacked = FrontRoomsSettingsMenu.TextWidth(TapWords, NoteSize, true) + 24f + FrontRoomsSettingsMenu.TextWidth(DefaultLineOf(row), NoteSize, true) > w;
        return Mathf.Max(rest, Mathf.Ceil(4f + block + 4f + (stacked ? TapH + 4f : 0f) + 7f + (rest - DefaultDY)));
    }

    /// <summary>FrontRoomsTouchControls.SettingsOpenHeight: a row's open height at a list width (twice its first line, or taller
    /// for a long sentence or a TAP HERE line).</summary>
    float OpenHeight(FrontRoomsSettingsMenu.Row row, float listWidth)
    {
        var rest = FrontRoomsTouchLayout.SettingsRowHeightOf(row);
        if (row == null || sentenceProbe == null) return 2f * rest;
        return rest + SecondLineHeight(row, listWidth, rest, out _, out _, out _);
    }

    // What the second line was built for: the row, its words, its choices, the width and the TAP HERE line.
    string LineSignature(FrontRoomsSettingsMenu.Row row, float w) =>
        row.Key + "|" + row.Kind + "|" + row.Label + "|" + row.Explain + "|" + (row.Notes != null ? string.Join("|", row.Notes) : "-") + "|"
        + (row.Options != null ? string.Join("|", row.Options) : "-") + "|" + row.DefaultIndex + "|" + row.Compact + "|" + Mathf.Round(w) + "|" + TapLine(row);

    /// <summary>The open row's second line (SETTINGS_MOTION.md, "What the second line holds"), built hidden under its first line
    /// when the row, its words or its width change; AnimateOpen fades it. Left: what the row does (Source Serif 14 at 88 %, two
    /// lines in the 2x row; a longer sentence makes the row taller, never cut). Under the control: what each choice means (Plex
    /// Mono 11, the current one at 95 %, the rest at 50 %, a 12 pt rule under the default's; a switch says what its current state
    /// does). Right: the default (45 %). A picture row on the phone: TAP HERE TO SEE IT FULL SCREEN beside the default, or under
    /// the sentence when both do not fit. FRAME RATE NOW on the phone: the last 4.8 s of frame times against its target.</summary>
    void BuildSecondLine(RowView v, FrontRoomsSettingsMenu.Row row, float w, float rest)
    {
        foreach (Transform child in v.Line) Destroy(child.gameObject);
        v.Notes.Clear();
        v.NoteOf.Clear();
        v.Trace.Clear();
        v.Sentence = v.Default = v.Tap = v.TargetWord = null;
        v.NoteRule = v.Target = null;
        v.RuleSlot = -1;
        v.LineRow = row;
        v.LineExplain = row.Explain;
        v.LineNotes = row.Notes;
        v.LineWidth = w;
        v.LineTap = TapLine(row);
        v.LineTarget = -1;
        v.LineSig = LineSignature(row, w);
        var m = FrontRoomsSettingsMenu.Touch;
        var h2 = SecondLineHeight(row, w, rest, out var room, out var block, out var stacked);
        var half = w * .5f;
        // The sentence: centred in a 2x row; from the second line's top when it is taller or a TAP HERE line follows it.
        v.Sentence = Txt("sentence", v.Line, string.Empty, serif, SentenceSize, WithAlpha(Paper, 0f), TextAnchor.MiddleLeft, new Vector2(room, rest));
        v.Sentence.text = row.Explain ?? string.Empty;
        v.Sentence.horizontalOverflow = HorizontalWrapMode.Wrap;
        v.Sentence.lineSpacing = SentencePitch;
        if (block <= rest + .5f && !v.LineTap) v.Sentence.rectTransform.anchoredPosition = new Vector2(-half + room * .5f, -(rest + SentenceDY));
        else
        {
            v.Sentence.alignment = TextAnchor.UpperLeft;
            v.Sentence.rectTransform.sizeDelta = new Vector2(room, block + 2f);
            v.Sentence.rectTransform.anchoredPosition = new Vector2(-half + room * .5f, -(rest + 4f + (block + 2f) * .5f));
        }
        var notes = row.Notes;
        if (notes != null && row.Kind == FrontRoomsSettingsMenu.Kind.Switch) AddNote(v, -1, half - 200f, 400f, TextAnchor.MiddleRight, rest);
        else if (notes != null && (row.Kind == FrontRoomsSettingsMenu.Kind.Segments || row.Kind == FrontRoomsSettingsMenu.Kind.Slider))
        {
            var count = row.Kind == FrontRoomsSettingsMenu.Kind.Slider ? (row.Stops != null ? row.Stops.Length : 0) : (row.Options != null ? row.Options.Length : 0);
            for (var i = 0; i < count && i < notes.Length; i++)
            {
                if (string.IsNullOrEmpty(notes[i])) continue;
                var c = Mathf.Round(NoteCentre(row, i, w, m)) - half;
                var note = AddNote(v, i, c, 160f, TextAnchor.MiddleCenter, rest);
                note.text = notes[i];
#if UNITY_EDITOR || DEVELOPMENT_BUILD
                // A note wider than its choice goes back to the strings, never cut with "…" (SETTINGS_MOTION.md).
                if (row.Kind == FrontRoomsSettingsMenu.Kind.Segments && FrontRoomsSettingsMenu.TextWidth(notes[i], NoteSize, true) > FrontRoomsSettingsMenu.CellWidth(row, i, m) + 1f && warnedNotes.Add(notes[i]))
                    Debug.LogWarning("[settings] touch note wider than its choice (" + row.Label + "): " + notes[i]);
#endif
                if (i != row.DefaultIndex) continue;
                // The default's mark spans its whole note, 1 pt, 4 pt under the note's baseline (VL488 D-1); Plex Mono's baseline
                // sits .375 em under the middle of a centred line.
                v.NoteRule = Img("default rule", v.Line, new Vector2(Mathf.Ceil(note.preferredWidth), 1f), WithAlpha(Paper, 0f));
                v.NoteRule.sprite = FrontRoomsTouchSprites.Solid();
                v.NoteRule.rectTransform.anchoredPosition = new Vector2(c, -(rest + NoteDY + .375f * note.fontSize + 4.5f));
                v.RuleSlot = v.Notes.Count - 1;
            }
        }
        // The default and a TAP HERE line keep their distance from the row's bottom, as a taller row grows.
        var bottomY = -(rest + h2 - (rest - DefaultDY));
        var line = DefaultLineOf(row);
        if (line.Length > 0)
        {
            v.Default = Txt("default", v.Line, string.Empty, plex, NoteSize, WithAlpha(Paper, 0f), TextAnchor.MiddleRight, new Vector2(600f, 14f));
            v.Default.text = line;
            v.Default.rectTransform.anchoredPosition = new Vector2(half - 300f, bottomY);
        }
        if (v.LineTap)
        {
            v.Tap = Txt("tap here", v.Line, "TAP HERE TO SEE IT FULL SCREEN", plex, NoteSize, WithAlpha(Paper, 0f), TextAnchor.MiddleLeft, new Vector2(w, 14f));
            v.Tap.rectTransform.anchoredPosition = new Vector2(0f, stacked ? -(rest + 4f + block + 4f + TapH * .5f) : bottomY);
        }
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Meter) BuildTrace(v, w);
    }

    // A note of the second line, its anchor's centre at x, hidden until the row opens.
    Text AddNote(RowView v, int of, float x, float width, TextAnchor anchor, float rest)
    {
        var t = Txt("note", v.Line, string.Empty, plex, NoteSize, WithAlpha(Paper, 0f), anchor, new Vector2(width, 14f));
        t.rectTransform.anchoredPosition = new Vector2(x, -(rest + NoteDY));
        v.Notes.Add(t);
        v.NoteOf.Add(of);
        return t;
    }

    // FRAME RATE NOW's live line (SETTINGS_MOTION.md, METER): 47 strokes between the last 48 frame times across the right 44 % of
    // the row, the target as a yellow rule with its milliseconds beside it.
    void BuildTrace(RowView v, float w)
    {
        v.Target = Img("target", v.Line, new Vector2(Mathf.Round(w * .44f), 1f), WithAlpha(Accent, 0f));
        v.Target.sprite = FrontRoomsTouchSprites.Solid();
        v.TargetWord = Txt("target ms", v.Line, string.Empty, plex, NoteSize, WithAlpha(Paper, 0f), TextAnchor.MiddleRight, new Vector2(60f, 14f));
        for (var i = 0; i < frameTimes.Length - 1; i++)
        {
            var stroke = Img("trace", v.Line, new Vector2(1f, 1.5f), WithAlpha(Paper, 0f));
            stroke.sprite = traceStroke != null ? traceStroke : FrontRoomsTouchSprites.Solid();
            stroke.type = Image.Type.Sliced;
            stroke.rectTransform.pivot = new Vector2(0f, .5f);
            v.Trace.Add(stroke);
        }
    }

    // The trace, each frame while the row shows: the newest frame time at the right end; a sheet opened a moment ago draws what it
    // has. The scale runs to 40 ms, or to twice the target's frame time at a low target.
    void TickTrace(RowView v, float w, float rest, float alpha)
    {
        var half = w * .5f;
        var gx1 = half;
        var gx0 = half - Mathf.Round(w * .44f);
        var top = -(rest + TraceTop);
        var bottom = -(rest + rest - TraceBottom);
        var fps = Mathf.Max(1, FrontRoomsQuality.TargetFps);
        var target = 1000f / fps;
        var scale = Mathf.Max(40f, 2f * target);
        var ty = Mathf.Round(Mathf.Lerp(bottom, top, target / scale)) + .5f;
        v.Target.rectTransform.anchoredPosition = new Vector2((gx0 + gx1) * .5f, ty);
        v.Target.color = WithAlpha(Accent, .9f * alpha);
        if (v.LineTarget != fps) { v.LineTarget = fps; v.TargetWord.text = target.ToString("0.0"); }
        v.TargetWord.rectTransform.anchoredPosition = new Vector2(gx0 - 8f - 30f, ty);
        v.TargetWord.color = WithAlpha(Paper, .6f * alpha);
        var n = frameTimes.Length;
        var step = (gx1 - gx0) / (n - 1);
        // H8: each stroke 1.5 pt with its edges its texture's (traceStroke), on a quad grown by the sprite's clear margin round the
        // same line: from p, 0.5 pt past q as before, so the joins overlap by 0.5 pt (a pixel or more at 2x and 3x: no seam).
        var sprite = traceStroke != null ? traceStroke : FrontRoomsTouchSprites.Solid();
        var margin = FrontRoomsTouchSprites.StrokeMargin(traceStroke);
        var thick = traceStroke != null ? FrontRoomsTouchSprites.PointSize(traceStroke).y : 1.5f;
        for (var i = 0; i < v.Trace.Count; i++)
        {
            var stroke = v.Trace[i];
            var a = Sample(n - 1 - i);
            var b = Sample(n - 2 - i);
            if (a < 0f || b < 0f || alpha <= .001f) { stroke.enabled = false; continue; }
            stroke.enabled = true;
            var p = new Vector2(gx0 + i * step, Mathf.Lerp(bottom, top, Mathf.Clamp01(a / scale)));
            var q = new Vector2(gx0 + (i + 1) * step, Mathf.Lerp(bottom, top, Mathf.Clamp01(b / scale)));
            var d = q - p;
            var length = d.magnitude;
            var along = length > 1e-4f ? d / length : Vector2.right;
            stroke.sprite = sprite;
            stroke.rectTransform.anchoredPosition = p - along * margin;
            stroke.rectTransform.sizeDelta = new Vector2(length + .5f + 2f * margin, thick);
            stroke.rectTransform.localRotation = Quaternion.Euler(0f, 0f, Mathf.Atan2(d.y, d.x) * Mathf.Rad2Deg);
            stroke.color = WithAlpha(Paper, alpha);
        }
    }

    // The frame time <paramref name="back"/> samples before the newest, in ms; -1 before the sheet has it.
    float Sample(int back)
    {
        if (back < 0 || back >= frameTimeCount) return -1f;
        var i = frameTimeHead - 1 - back;
        if (i < 0) i += frameTimes.Length;
        return frameTimes[i];
    }

    // FRAME RATE NOW's samples: the mean frame time of every 0.1 s while the sheet is open, the last 48 (4.8 s); a gap (the sheet
    // was shut) starts again.
    void SampleFrameTime()
    {
        var now = Time.unscaledTime;
        if (now - frameTimeAt > 1f)
        {
            frameTimeAt = now;
            frameTimeCount = frameTimeFrames = 0;
            frameTimeSum = 0f;
            return;
        }
        frameTimeSum += Time.unscaledDeltaTime;
        frameTimeFrames++;
        if (now - frameTimeAt < .1f) return;
        frameTimeAt = now;
        frameTimes[frameTimeHead] = 1000f * frameTimeSum / Mathf.Max(1, frameTimeFrames);
        frameTimeHead = (frameTimeHead + 1) % frameTimes.Length;
        frameTimeCount = Mathf.Min(frameTimeCount + 1, frameTimes.Length);
        frameTimeSum = 0f;
        frameTimeFrames = 0;
    }

    // A second-line element's alpha, 0..1 (FrontRoomsDesktopSettingsView.Reveal): slot 0 is the sentence, then the notes left to
    // right, then the default; each fades in 0.18 s from 0.09 s, 0.035 s after the one before, where it stays; a closing row's
    // fade out together in 0.09 s. Reduced motion: all fade in 0.12 s.
    static float Reveal(FrontRoomsTouchControls.SettingsSlot s, int slot, float now)
    {
        if (FrontRoomsHandheld.ReduceMotion) return s.IsOpen ? Mathf.Clamp01((now - s.OpenAt) / FrontRoomsTouchControls.ReducedFadeS) : 0f;
        var shown = FrontRoomsTouchControls.OutQuart(((s.IsOpen ? now : s.CloseAt) - s.OpenAt - FrontRoomsTouchControls.RevealAt - slot * FrontRoomsTouchControls.Stagger) / FrontRoomsTouchControls.RevealS);
        return s.IsOpen ? shown : shown * (1f - Mathf.Clamp01((now - s.CloseAt) / FrontRoomsTouchControls.CloseFadeS));
    }

    static void FadePaper(Text t, float alpha)
    {
        if (t != null) t.color = WithAlpha(Paper, alpha);
    }

    /// <summary>An open (or moving) row: its name 1.4x from its left end on the first line's centre line (the resting Label while
    /// closed, so both rests are drawn at their own size; never into the control), its second line's alphas, FRAME RATE NOW's
    /// trace. The bar and the underlay are TickSettings'.</summary>
    void AnimateOpen(RowView r, FrontRoomsTouchControls.SettingsSlot s, FrontRoomsSettingsMenu.Row row, float width, float labelWidth, float now)
    {
        if (r.Line == null) return;
        if (r.LineSig != LineSignature(row, width)) BuildSecondLine(r, row, width, s.Rest);
        if (!r.Line.gameObject.activeSelf) r.Line.gameObject.SetActive(true);
        var moving = s.Open > .0005f;
        r.Label.enabled = !moving;
        r.LabelOpen.enabled = moving;
        if (moving)
        {
            if (r.LabelOpen.text != s.Label) r.LabelOpen.text = s.Label;
            // The size best fit settled on is in canvas pixels (points x pixelsPerUnit: 3 on an iPhone, 2 on an iPad), the
            // label's in points (VL488 T-1: the name grew 4.2x on an iPhone).
            var gen = r.Label.cachedTextGenerator;
            var restSize = r.Label.resizeTextForBestFit && gen != null && gen.fontSizeUsedForBestFit > 0
                ? gen.fontSizeUsedForBestFit / Mathf.Max(.01f, r.Label.pixelsPerUnit) : r.Label.fontSize;
            var openSize = (float)Mathf.Max(1, r.LabelOpen.fontSize);
            var k = restSize * (1f + FrontRoomsTouchControls.TitleGrow * FrontRoomsTouchControls.OutQuart(s.Open)) / openSize;
            var full = r.LabelOpen.preferredWidth;
            if (full > 1f) k = Mathf.Min(k, Mathf.Max(restSize / openSize, labelWidth / full));
            var lt = r.LabelOpen.rectTransform;
            lt.sizeDelta = new Vector2(Mathf.Max(labelWidth, full + 4f), 30f);
            lt.anchoredPosition = new Vector2(0f, -s.Rest * .5f);
            lt.localScale = new Vector3(k, k, 1f);
            r.LabelOpen.color = Paper;
        }
        FadePaper(r.Sentence, .88f * Reveal(s, 0, now));
        // A switch's note says what its current state does.
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Switch && r.Notes.Count > 0)
        {
            var said = row.Notes != null && row.Index >= 0 && row.Index < row.Notes.Length ? row.Notes[row.Index] : string.Empty;
            if (r.Notes[0].text != said) r.Notes[0].text = said;
        }
        for (var n = 0; n < r.Notes.Count; n++)
            FadePaper(r.Notes[n], (r.NoteOf[n] < 0 ? .8f : r.NoteOf[n] == row.Index ? .95f : .5f) * Reveal(s, 1 + n, now));
        if (r.NoteRule != null) r.NoteRule.color = WithAlpha(Paper, .6f * Reveal(s, 1 + r.RuleSlot, now));
        var last = Reveal(s, 1 + r.Notes.Count, now);
        FadePaper(r.Default, .45f * last);
        FadePaper(r.Tap, .75f * last);
        if (row.Kind == FrontRoomsSettingsMenu.Kind.Meter && r.Target != null) TickTrace(r, width, s.Rest, Reveal(s, 1, now));
    }

    // A closed row: its resting name, no second line.
    static void RestClosed(RowView r)
    {
        if (r.Label != null) r.Label.enabled = true;
        if (r.LabelOpen != null) r.LabelOpen.enabled = false;
        if (r.Line != null && r.Line.gameObject.activeSelf) r.Line.gameObject.SetActive(false);
    }


    /// <summary>Builds the row's control once per shape (kind, options and stops); LayoutControl places it every frame.</summary>
    void EnsureControl(RowView v, FrontRoomsSettingsMenu.Row row)
    {
        var sig = row == null ? string.Empty : row.Kind + ":" + (row.Options != null ? string.Join("|", row.Options) : string.Empty) + ":" + (row.Stops != null ? row.Stops.Length : 0) + ":" + row.DefaultIndex + ":" + controls.Layout.SettingsSingleColumn;
        if (sig == v.ControlSig) return;
        v.ControlSig = sig;
        if (v.Control != null) Destroy(v.Control.gameObject);
        v.Cells.Clear(); v.CellTexts.Clear(); v.Bits.Clear();
        v.Knob = v.Fill = v.Thumb = v.Changed = null;
        v.Word = null;
        if (row == null) return;
        v.Control = Node("control", v.Rect, Vector2.zero, false);
        Image Part(string name) { var i = Img(name, v.Control, Vector2.zero, WithAlpha(Paper, 1f)); i.sprite = FrontRoomsTouchSprites.Solid(); return i; }
        v.Changed = Part("changed");
        switch (row.Kind)
        {
            case FrontRoomsSettingsMenu.Kind.Switch:
                v.Word = Txt("word", v.Control, string.Empty, bayon, 17, Paper, TextAnchor.MiddleRight, new Vector2(40f, 22f));
                for (var i = 0; i < 4; i++) v.Bits.Add(Part("keyline"));
                v.Knob = Part("knob");
                break;
            case FrontRoomsSettingsMenu.Kind.Segments:
            case FrontRoomsSettingsMenu.Kind.Action:
            {
                var n = row.Kind == FrontRoomsSettingsMenu.Kind.Action ? 1 : row.Options.Length;
                for (var i = 0; i < n; i++)
                {
                    v.Cells.Add(Part("cell"));
                    v.CellTexts.Add(Txt("cell label", v.Control, string.Empty, row.Mono ? plex : bayon, 17, Paper, TextAnchor.MiddleCenter, new Vector2(40f, 22f)));
                }
                for (var i = 0; i < 4 + n - 1; i++) v.Bits.Add(Part("keyline"));
                break;
            }
            case FrontRoomsSettingsMenu.Kind.Slider:
                for (var i = 0; i < 1 + row.Stops.Length; i++) v.Bits.Add(Part(i == 0 ? "track" : "tick"));
                v.Fill = Part("fill");
                v.Thumb = Part("thumb");
                v.Word = Txt("value", v.Control, string.Empty, plex, 17, Paper, TextAnchor.MiddleRight, new Vector2(58f, 22f));
                break;
            case FrontRoomsSettingsMenu.Kind.Keys:
                // A gesture's name, read only (CONTROLS › GESTURES, the old pause legend), set like a value.
                v.Word = Txt("gesture", v.Control, string.Empty, plex, 17, Paper, TextAnchor.MiddleRight, new Vector2(200f, 22f));
                break;
            case FrontRoomsSettingsMenu.Kind.Language:
                // Nothing in the row itself: the strip is on the card (TickLanguageStrip), headed by its key (平面视觉, 2026-10-31).
                break;
            case FrontRoomsSettingsMenu.Kind.Meter:
                v.Word = Txt("frame rate", v.Control, string.Empty, plex, 11, Paper, TextAnchor.MiddleRight, new Vector2(170f, 14f));
                for (var i = 0; i < 10; i++) v.Bits.Add(Part("dash"));
                break;
        }
    }

    static void Put(Graphic g, float x, float y, float w, float h)
    {
        g.rectTransform.sizeDelta = new Vector2(w, h);
        g.rectTransform.anchoredPosition = new Vector2(x + w * .5f, y);
    }

    /// <summary>Places the control against the row's right edge (row-local, centre origin) and shows the row's value.</summary>
    void LayoutControl(RowView v, FrontRoomsSettingsMenu.Row row, float width, FrontRoomsSettingsMenu.Metrics m)
    {
        if (v.Control == null) return;
        v.Control.sizeDelta = row.Kind == FrontRoomsSettingsMenu.Kind.Language ? new Vector2(width, FrontRoomsTouchLayout.SettingsRowHeightOf(row)) : Vector2.zero;
        v.Control.anchoredPosition = Vector2.zero;
        var right = width * .5f;
        var cw = FrontRoomsSettingsMenu.ControlWidth(row, m);
        var x0 = right - cw;
        // A changed row says so by shape (a dot before its control), not by colour alone (R3 rule 11).
        Put(v.Changed, x0 - 12f, 0f, 5f, 5f);
        v.Changed.color = WithAlpha(Paper, row.Changed ? .8f : 0f);
        switch (row.Kind)
        {
            case FrontRoomsSettingsMenu.Kind.Keys:
                v.Word.text = row.ValueText;
                v.Word.rectTransform.sizeDelta = new Vector2(200f, 22f);
                v.Word.rectTransform.anchoredPosition = new Vector2(right - 100f, 0f);
                break;
            case FrontRoomsSettingsMenu.Kind.Switch:
            {
                var on = row.Index == 1;
                v.Word.text = FrontRoomsLanguage.T(on ? "ON" : "OFF");
                v.Word.color = WithAlpha(Paper, on ? 1f : .7f);
                v.Word.rectTransform.sizeDelta = new Vector2(40f, 22f);
                v.Word.rectTransform.anchoredPosition = new Vector2(right - m.SwitchW - m.WordGap - 20f, 0f);
                var bx = right - m.SwitchW;
                var a = on ? 1f : .5f;
                Put(v.Bits[0], bx, m.SwitchH * .5f - .5f, m.SwitchW, 1f);
                Put(v.Bits[1], bx, -m.SwitchH * .5f + .5f, m.SwitchW, 1f);
                Put(v.Bits[2], bx, 0f, 1f, m.SwitchH);
                Put(v.Bits[3], right - 1f, 0f, 1f, m.SwitchH);
                for (var i = 0; i < 4; i++) v.Bits[i].color = WithAlpha(Paper, a);
                var inset = (m.SwitchH - m.Knob) * .5f;
                Put(v.Knob, on ? right - m.Knob - inset : bx + inset, 0f, m.Knob, m.Knob);
                v.Knob.color = WithAlpha(Paper, on ? 1f : .3f);
                break;
            }
            case FrontRoomsSettingsMenu.Kind.Segments:
            case FrontRoomsSettingsMenu.Kind.Action:
            {
                var action = row.Kind == FrontRoomsSettingsMenu.Kind.Action;
                // RESET GRAPHICS, a list's DEFAULTS asking, a bind row listening or asking (2026-11-01): the Accent cell, ink words.
                var armed = action && FrontRoomsSettingsMenu.Armed(row);
                var x = x0;
                for (var i = 0; i < v.Cells.Count; i++)
                {
                    var cell = action ? cw : FrontRoomsSettingsMenu.CellWidth(row, i, m);
                    var sel = !action && i == row.Index;
                    Put(v.Cells[i], x, 0f, cell, m.SegH);
                    v.Cells[i].color = armed ? Accent : WithAlpha(Paper, sel ? 1f : 0f);
                    var t = v.CellTexts[i];
                    t.text = action ? row.ValueText : row.Options[i];
                    t.color = sel || armed ? Ink : WithAlpha(Paper, action ? 1f : .75f);
                    t.rectTransform.sizeDelta = new Vector2(cell - 4f, 22f);
                    t.rectTransform.anchoredPosition = new Vector2(x + cell * .5f, 0f);
                    FitText(t, 17, 11);
                    if (i > 0) { Put(v.Bits[4 + i - 1], x, 0f, 1f, m.SegH); v.Bits[4 + i - 1].color = WithAlpha(Paper, .5f); }
                    x += cell;
                }
                Put(v.Bits[0], x0, m.SegH * .5f - .5f, cw, 1f);
                Put(v.Bits[1], x0, -m.SegH * .5f + .5f, cw, 1f);
                Put(v.Bits[2], x0, 0f, 1f, m.SegH);
                Put(v.Bits[3], right - 1f, 0f, 1f, m.SegH);
                for (var i = 0; i < 4; i++) v.Bits[i].color = WithAlpha(Paper, .5f);
                break;
            }
            case FrontRoomsSettingsMenu.Kind.Slider:
            {
                FrontRoomsSettingsMenu.TrackSpan(m, out var low, out _);
                var tx = right - low;
                Put(v.Bits[0], tx, 0f, m.Track, 1f);
                v.Bits[0].color = WithAlpha(Paper, .35f);
                for (var i = 0; i < row.Stops.Length; i++)
                {
                    // The default's tick stands taller (R3 rule 4).
                    var tall = i == row.DefaultIndex ? 12f : 6f;
                    Put(v.Bits[1 + i], tx + Mathf.Round(m.Track * FrontRoomsSettingsMenu.StopPosition(row, i)) - .5f, 0f, 1f, tall);
                    v.Bits[1 + i].color = WithAlpha(Paper, .35f);
                }
                var px = Mathf.Round(m.Track * FrontRoomsSettingsMenu.StopPosition(row, row.Index));
                Put(v.Fill, tx, 0f, Mathf.Max(0f, px), 3f);
                Put(v.Thumb, tx + Mathf.Clamp(px - m.ThumbW * .5f, 0f, m.Track - m.ThumbW), 0f, m.ThumbW, m.ThumbH);
                v.Word.text = row.ValueText;
                v.Word.rectTransform.sizeDelta = new Vector2(m.ValueW, 22f);
                v.Word.rectTransform.anchoredPosition = new Vector2(right - m.ValueW * .5f, 0f);
                break;
            }
            case FrontRoomsSettingsMenu.Kind.Meter:
            {
                var fps = FrontRoomsQuality.MeasuredFps;
                var target = Mathf.Max(1, FrontRoomsQuality.TargetFps);
                var lit = Mathf.Clamp(Mathf.RoundToInt(10f * fps / target), 0, 10);
                for (var i = 0; i < 10; i++)
                {
                    Put(v.Bits[i], right - 10f * 17f + i * 17f + 3f, 0f, 14f, 4f);
                    v.Bits[i].color = WithAlpha(Paper, i < lit ? 1f : .2f);
                }
                v.Word.text = Mathf.RoundToInt(fps) + " FPS  ·  " + (1000f / Mathf.Max(1f, fps)).ToString("0.0") + " MS";
                v.Word.rectTransform.sizeDelta = new Vector2(170f, 14f);
                v.Word.rectTransform.anchoredPosition = new Vector2(right - 10f * 17f - 12f - 85f, 0f);
                break;
            }
        }
    }

    static void FitText(Text text, int maximum, int minimum)
    {
        if (text == null) return;
        // Best fit starts from the language's own size (FrontRoomsLanguage.Style: Oswald x 0.85, the CJK gothic x 0.9), never from
        // English's: best fit ignores fontSize, so another face drew at the English size, larger than every measure and than the
        // desktop draws it (平面视觉 VL587, 12-11: German BEIM BERUHREN wrapped onto two lines in GYRO LOOK's middle cell on an iPad,
        // its row label drawn larger than English's). English keeps its sizes.
        if (!FrontRoomsLanguage.IsEnglish && text.fontSize > 0 && text.fontSize < maximum)
        {
            maximum = text.fontSize;
            minimum = Mathf.Min(minimum, maximum);
        }
        text.resizeTextForBestFit = true;
        text.resizeTextMinSize = minimum;
        text.resizeTextMaxSize = maximum;
        text.horizontalOverflow = HorizontalWrapMode.Wrap;
    }

    static bool HasDigit(string s)
    {
        if (string.IsNullOrEmpty(s)) return false;
        foreach (var c in s) if (c >= '0' && c <= '9') return true;
        return false;
    }

    static Color WithAlpha(Color c, float a)
    {
        c.a = Mathf.Clamp01(a);
        return c;
    }

    static Color Hex(int rgb) => new Color(((rgb >> 16) & 255) / 255f, ((rgb >> 8) & 255) / 255f, (rgb & 255) / 255f, 1f);
}
