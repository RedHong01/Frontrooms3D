using System.Collections.Generic;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.UI;
using Bind = FrontRoomsInput.Bind;
using BindCheck = FrontRoomsInput.BindCheck;
using Ease = FrontRoomsTouchMotion.Ease;
using PadButton = FrontRoomsInput.PadButton;
using Tween = FrontRoomsTouchMotion.Value;

/// <summary>
/// CONTROLS / KEYBOARD &amp; MOUSE (Red, 2026-10-29: a mapping graph under CONTROLS, in the settings type and grid, where
/// players remap their keys; since 2026-11-01 it unfolds under its row in the list, SETTINGS_MOTION.md). A keyline keyboard and
/// mouse across columns 1–12: keys in use are paper, free keys a 25 % keyline, the chosen action yellow (focus, as everywhere in
/// settings). Each action is a Bayon 22 label with an IBM Plex Mono 13 note and a 1 px leader through the key gutters; a key
/// moved off its default gets a leader routed around every keycap. The keys in use and the bound keys come from FrontRoomsInput,
/// so the map shows what the game listens to.
/// Geometry is in map units (a 40-unit key pitch, the 10-29 page's), drawn at a scale k in px (1.45 for the spec's 58 px pitch):
/// it lays itself out rather than scaling its root, so type stays sharp at its own size and every keyline stays 1 px.
/// Motion (SETTINGS_MOTION.md): the board fades in where it stays; a chosen action is covered by a yellow bar, full bleed, its
/// type in ink, as its key and leader cross-fade to yellow, and no bar travels; C1 the key being changed empties, D1 the new key
/// settles and its leader is drawn again. Reduce Motion: short fades only.
/// CONTROLS / CONTROLLER (2026-10-31) is the same view drawn on a pad: its board lives in FrontRoomsKeyMapView.Pad.cs.
/// Option B (Red 12-20 picked B, in place; W/pad_remap/spec_b.txt): Red could not tell the cursor, the listening and the swap
/// question apart, so one yellow fill on screen is the cursor and its bar says what A does; a fixed action is never a stop; while
/// it listens the chosen label becomes a dark socket in a breathing accent frame with [now] -> [?] and the rest of the page dims;
/// a taken button frames its owner and asks under the socket; a change shows [old] -> [new] for 2 s. The drawing never moves
/// when the state changes: Bounds reads the labels at rest, and a state's wider bar keeps inside the page's own clip (Room). No
/// countdown: it listens until a press or a cancel.
/// </summary>
public sealed partial class FrontRoomsKeyMapView
{
    /// <summary>The map's size in canvas units at 1920 × 1080: columns 1–8, from the list's top.</summary>
    public const float Width = 1176f, Height = 716f;
    // Keys 35 on a 40 pitch (Red, 2026-10-30: a line between keys sits in the middle): every gutter and row gap is 5 units
    // and every key an odd width, so a 1-unit leader has 2 units on each side in a gutter and lands on a key's middle.
    const float U = 40f, KeySize = 35f, KX = 228f, KY = 176f, MX = 1016f, MY = 192f;
    static readonly float[] RowY = { KY, KY + 56f, KY + 96f, KY + 136f, KY + 176f, KY + 216f };
    const string LeftClick = "<Mouse>/leftButton", RightClick = "<Mouse>/rightButton", Wheel = "<Mouse>/scroll/y", MouseLook = "<Mouse>/delta";
    static readonly string MouseLookPath = FrontRoomsInput.Normalise(MouseLook);

    struct KeyDef
    {
        public string Label, Path;
        public float X, W;
        public int Row;
    }

    sealed class KeyView
    {
        public KeyDef Def;
        // Its path, normalised once (Animate reads it every frame).
        public string Norm;
        public Rect Home;
        // The centre it is drawn about on touch: its cluster's (the d-pad's), so a cluster stays even at any scale (Snap).
        public Vector2 Axis;
        public Image Fill;
        public readonly Image[] Edges = new Image[4];
        public Text Legend;
        // Option B (Red 12-20): no key empties any more (C1's drain and the asked keyline); while the map listens the key being
        // changed is lifted over the dim in paper with a dashed ring (LayoutStates).
        public readonly Tween Chosen = new Tween();
        public readonly Tween Pop = new Tween(1f);
    }

    sealed class MousePart
    {
        public string Path, Norm;
        public RawImage Image;
        public Rect Rect;
        // Its corners (map units, as Mask takes them), for the dashed ring of a button being changed.
        public Vector4 Radii;
        public bool Outline;
        public readonly Tween Chosen = new Tween();
    }

    sealed class Callout
    {
        public string Action, Note, Explain, FixedNote;
        // The yellow bar under a chosen action, full bleed (Red, 2026-11-01), and how far it is in.
        public Image Under;
        public readonly Tween Bar = new Tween();
        public Bind[] Binds;
        public string[] Fixed;
        public string DefaultTarget;
        // Where the label and leader are drawn now (the slot it holds), and its own slot (the default key's geometry).
        public float LabelX, LabelY;
        public bool OnRight;
        public Vector2 From, To;
        public Callout Slot;
        public float OwnX, OwnY;
        public bool OwnOnRight;
        public Vector2 OwnFrom, OwnTo;
        public Text ActionText, NoteText;
        public Image Dot;
        public readonly List<Image> Lock = new List<Image>();
        public readonly List<Image> Segs = new List<Image>();
        public readonly List<Rect> SegRects = new List<Rect>();
        public float Length;
        public readonly Tween Grow = new Tween(1f);
        // Its bar at rest (the words of its own note, 14 px a side), in map units: hit tests, the layout's walls and the leaders'
        // routes read it, so no state (a socket, a flash) ever moves another label or a leader.
        public Rect Hit;
        // Option B (Red 12-20): its bar as drawn now, in px: the cursor's bar holds what A does, the socket its equation, an
        // owner's frame its own. Slide: how far a socket or a frame too wide for the page's clip stands in from its label's place
        // (px, its words with it); HintParts: what of A's hint the bar has room for (HintNone, HintGlyphOnly, HintWhole).
        public Rect Shown;
        public float Slide;
        public int HintParts;
        // Where its equation stands while it is the socket or an owner's frame (StateBar).
        public int Equation;
        // Under the line or the question of the label that listens or asks: its words and its leader go while they stand there, so no
        // word is cut in half (LayoutCovered).
        public readonly Tween Covered = new Tween();
        // A change it was given (4.2): from and to, shown as glyphs in its note's place for ChangeSeconds from ChangedAt; and
        // whether it is off its defaults (its dot), read when the bindings can change (Refresh), not every frame.
        public string ChangedFrom, ChangedTo, ChangeCaption;
        public float ChangedAt = -100f;
        public bool IsChanged;
        // Its padlock, or where its changed dot shows, in map units (touch: Bounds holds it).
        public Rect Mark;
        public string RoutedTo;
        public bool IsFixed => Binds.Length == 0;
    }

    public enum CaptureState { Idle, Listening, Asking }

    readonly Color paper, ink, accent;
    readonly Font bayon, mono;
    // The CONTROLLER board (2026-10-31): a pad drawn instead of the keyboard and the mouse.
    readonly bool padBoard;
    readonly RectTransform root;
    // The host's clip round the map (null in a test): what the page shows of it (Room).
    readonly RectMask2D clip;
    float roomLeft = float.NegativeInfinity, roomRight = float.PositiveInfinity;
    // The desktop's extent at rest, held while the page stays open (Bounds).
    Rect rest;
    bool restKnown;
    readonly CanvasGroup group;
    readonly List<KeyView> keys = new List<KeyView>();
    readonly List<MousePart> mouse = new List<MousePart>();
    readonly List<Callout> callouts = new List<Callout>();
    readonly Tween fade = new Tween(1f);
    // The drawing's scale, px per map unit; the action's label and note sizes, which do not scale.
    float k = 1f;
    const int ActionSize = 22, NoteSize = 13;
    // The words' scale, 1 on the desktop; the touch sheet's map sets its labels at the touch sizes (17 / 11 pt), and their pads and
    // offsets with them.
    readonly float ts;
    // Touch: from a label's ink to its padlock's or changed dot's, at either side: a word space as the labels' own words stand
    // (Bayon's .26 em with the bearings round it: ZOOM to STEP is .317 em, 5.40 pt at 17 pt), 5.41 pt.
    const float MarkGap = 7f;
    bool showNotes = true;

    /// <summary>Each callout's note line (what the button does; PRESS A BUTTON while it listens), or the action word alone with
    /// the note read elsewhere (ChosenNote): the iPhone's map fits the list's height that way (平面视觉 VL498).</summary>
    public bool ShowNotes
    {
        get => showNotes;
        set
        {
            if (showNotes == value) return;
            showNotes = value;
            restKnown = false;
            foreach (var c in callouts) LayoutLabel(c);
            Refresh(false);
        }
    }

    /// <summary>The chosen callout's note as its label shows it (a flash, PRESS A BUTTON while it listens). On the phone, whose
    /// labels have no note line, also a change's [old] -> [new] for its 2 s (option B, 4.2) as names, and for a moment the note of
    /// a fixed action the player tapped (PeekAt). A flash wins over both.</summary>
    public string ChosenNote
    {
        get
        {
            var now = FrontRoomsTouchMotion.Now;
            if (!showNotes && !Flashing)
            {
                if (now < peekUntil && peekNote != null) return peekNote;
                if (Chosen.ChangedFrom != null && now < Chosen.ChangedAt + ChangeSeconds) return Chosen.ChangeCaption;
            }
            return Chosen.Note ?? string.Empty;
        }
    }

    // A flash (FIXED, X IS FIXED, CONNECT A CONTROLLER) is up on the chosen label.
    bool Flashing => message != null && FrontRoomsTouchMotion.Now < messageUntil;
    // The reveal's clock and where it stands (UpdateReveal).
    float revealAt = -100f, keysIn = 1f, fillsIn = 1f, leadersIn = 1f, calloutsIn = 1f;
    HashSet<string> bound = new HashSet<string>();
    bool armed;
    int step;
    Bind askOwner;
    string askPath, message;
    // listenStarted is the socket frame's breathing clock (option B), never a deadline: listening waits for a press or a cancel
    // (Red 12-20, spec 2.4: 2024-2026 games run no countdown; B's mock-up drew a draining line, dropped).
    float messageUntil, listenStarted;
    // The phone's peek at a fixed action (PeekAt): its words and until when.
    string peekNote;
    float peekUntil = -100f;
    // The label the cursor has just left: its bar keeps its width and its hint while it fades out (0.12 s), then rests.
    Callout leaving;
    // The frame a click or a tap answered in (PointerAnswer), and the one a capture began in.
    int answeredFrame = -1, beganFrame = -1;

    public int Focus { get; private set; }
    public CaptureState State { get; private set; }
    /// <summary>Listening for a control or asking about one. Also true to the end of the frame a click or a tap answered in, so the
    /// host never reads that same press as a click on the list or the map under the answer.</summary>
    public bool Capturing => Live || answeredFrame == Time.frameCount;
    bool Live => State != CaptureState.Idle;
    public RectTransform Root => root;
    /// <summary>Folding: still drawn, fading out, until it hides itself.</summary>
    public bool Closing { get; private set; }
    /// <summary>The drawing's scale, px per map unit.</summary>
    public float Scale => k;
    /// <summary>How tall the drawing is, labels included, in map units (what the host fits to the list's height).</summary>
    public float UnitsTall => padBoard ? 510f : 460f;
    Callout Chosen => callouts[Focus];
    static bool Reduced => FrontRoomsHandheld.ReduceMotion;

    FrontRoomsKeyMapView(RectTransform parent, Font bayon, Font mono, Color paper, Color ink, Color accent, bool pad, float textScale = 1f)
    {
        this.bayon = bayon; this.mono = mono; this.paper = paper; this.ink = ink; this.accent = accent;
        ts = textScale > 0f ? textScale : 1f;
        padBoard = pad;
        clip = parent != null ? parent.GetComponent<RectMask2D>() : null;
        root = Node(parent, pad ? "Key map (CONTROLS / CONTROLLER)" : "Key map (CONTROLS / KEYBOARD & MOUSE)");
        root.anchorMin = root.anchorMax = new Vector2(0f, 1f);
        root.pivot = new Vector2(0f, 1f);
        root.sizeDelta = new Vector2(Width, Height);
        group = root.gameObject.AddComponent<CanvasGroup>();
        group.interactable = false;
        group.blocksRaycasts = false;
        if (pad) { BuildPad(); BuildPadCallouts(); }
        else { BuildKeys(); BuildMouse(); BuildCallouts(); }
        // Option B (Red 12-20, spec 1.3): the first stop is the first action in reading order a player can change (USE on the
        // pad, W A S D's MOVE on the keyboard), never a fixed one.
        Focus = FirstChoice();
        callouts[Focus].Bar.Snap(1f);
        // The states' layer last, over the whole drawing (the dim, the socket, the question).
        BuildStates();
        root.gameObject.SetActive(false);
    }

    /// <summary>Builds the map under <paramref name="parent"/>, hidden; the settings page places, shows and feeds it.</summary>
    public static FrontRoomsKeyMapView Create(RectTransform parent, Font bayon, Font mono, Color paper, Color ink, Color accent, float textScale = 1f) =>
        new FrontRoomsKeyMapView(parent, bayon, mono, paper, ink, accent, false, textScale);

    // ------------------------------------------------------------- layout data

    static IEnumerable<KeyDef> Layout()
    {
        KeyDef K(string label, string path, float x, float w, int row) => new KeyDef { Label = label, Path = "<Keyboard>/" + path, X = x, W = w, Row = row };
        // An Apple keyboard prints option and command where a PC prints Alt and the Windows key (OPTION is too wide for the cap).
        var alt = FrontRoomsInput.AppleKeys ? "OPT" : "ALT";
        var meta = FrontRoomsInput.AppleKeys ? "CMD" : "";
        yield return K("ESC", "escape", 0f, 1f, 0);
        for (var i = 0; i < 12; i++) yield return K("F" + (i + 1), "f" + (i + 1), 2f + i + (i >= 4 ? .5f : 0f) + (i >= 8 ? .5f : 0f), 1f, 0);
        var num = new[] { "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=" };
        var numPath = new[] { "backquote", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "minus", "equals" };
        for (var i = 0; i < num.Length; i++) yield return K(num[i], numPath[i], i, 1f, 1);
        yield return K("BACKSPACE", "backspace", 13f, 2f, 1);
        yield return K("TAB", "tab", 0f, 1.5f, 2);
        const string top = "QWERTYUIOP";
        for (var i = 0; i < top.Length; i++) yield return K(top[i].ToString(), char.ToLowerInvariant(top[i]).ToString(), 1.5f + i, 1f, 2);
        yield return K("[", "leftBracket", 11.5f, 1f, 2);
        yield return K("]", "rightBracket", 12.5f, 1f, 2);
        yield return K("\\", "backslash", 13.5f, 1.5f, 2);
        yield return K("CAPS", "capsLock", 0f, 1.75f, 3);
        const string home = "ASDFGHJKL";
        for (var i = 0; i < home.Length; i++) yield return K(home[i].ToString(), char.ToLowerInvariant(home[i]).ToString(), 1.75f + i, 1f, 3);
        yield return K(";", "semicolon", 10.75f, 1f, 3);
        yield return K("'", "quote", 11.75f, 1f, 3);
        yield return K("ENTER", "enter", 12.75f, 2.25f, 3);
        yield return K("SHIFT", "leftShift", 0f, 2.25f, 4);
        const string low = "ZXCVBNM";
        for (var i = 0; i < low.Length; i++) yield return K(low[i].ToString(), char.ToLowerInvariant(low[i]).ToString(), 2.25f + i, 1f, 4);
        yield return K(",", "comma", 9.25f, 1f, 4);
        yield return K(".", "period", 10.25f, 1f, 4);
        yield return K("/", "slash", 11.25f, 1f, 4);
        yield return K("SHIFT", "rightShift", 12.25f, 2.75f, 4);
        yield return K("CTRL", "leftCtrl", 0f, 1.25f, 5);
        yield return K(alt, "leftAlt", 1.25f, 1.25f, 5);
        yield return K(meta, "leftMeta", 2.5f, 1.25f, 5);
        yield return K("SPACE", "space", 3.75f, 6.25f, 5);
        yield return K(meta, "rightMeta", 10f, 1.25f, 5);
        yield return K(alt, "rightAlt", 11.25f, 1.25f, 5);
        yield return K("", "contextMenu", 12.5f, 1.25f, 5);
        yield return K("CTRL", "rightCtrl", 13.75f, 1.25f, 5);
        yield return K("↑", "upArrow", 16.5f, 1f, 4);
        yield return K("←", "leftArrow", 15.5f, 1f, 5);
        yield return K("↓", "downArrow", 16.5f, 1f, 5);
        yield return K("→", "rightArrow", 17.5f, 1f, 5);
    }

    static Rect KeyRect(KeyDef k) => new Rect(KX + k.X * U, RowY[k.Row], k.W * U - (U - KeySize), KeySize);

    // ------------------------------------------------------------- build

    void BuildKeys()
    {
        foreach (var k in Layout())
        {
            var v = new KeyView { Def = k, Norm = FrontRoomsInput.Normalise(k.Path), Home = KeyRect(k), Axis = KeyRect(k).center };
            v.Fill = Img(root, paper, 0f);
            for (var e = 0; e < 4; e++) v.Edges[e] = Img(root, paper, .25f);
            if (k.Label.Length > 0) v.Legend = Txt(root, LegendFor(k), mono, 13, paper, TextAnchor.MiddleCenter);
            keys.Add(v);
            PlaceKey(v, v.Home, 1f);
        }
    }

    /// <summary>A key's legend: a letter as this keyboard prints it (the map shows physical keys: an AZERTY board reads A on Q's
    /// key). Outside English (K6, Red L3 12-09: named keys follow the language) a named key reads KeyName's row (LEERTASTE,
    /// RÜCKTASTE, 回车) and a symbol key the character the board prints (de ß on the minus key; its row without a keyboard);
    /// the arrows keep their drawn marks, the digits and F-keys their own, and ALT / OPT / CMD stay as the cap prints them.</summary>
    static string LegendFor(KeyDef k)
    {
        if (k.Label.Length == 1 && char.IsLetter(k.Label[0])) return FrontRoomsInput.KeyName(k.Path);
        if (FrontRoomsLanguage.IsEnglish) return k.Label;
        switch (k.Label)
        {
            case "ESC": case "TAB": case "CAPS": case "SHIFT": case "CTRL": case "ENTER": case "BACKSPACE": case "SPACE":
                return FrontRoomsInput.KeyName(k.Path);
        }
        return k.Label.Length == 1 && "`-=[]\\;',./".IndexOf(k.Label[0]) >= 0 ? FrontRoomsInput.KeyName(k.Path) : k.Label;
    }

    // K6: the language the legends were last written in (null until the first Refresh writes and fits them).
    FrontRoomsLanguage.Language legendLanguage;

    // The legends in the language now (LegendFor; a pad's names through UpdatePadLegends), then one size that every cap holds
    // (FitLegends): on the desktop too, where an English legend always holds 13 and a longer word lowers the board's size together.
    void RelabelLegends()
    {
        legendLanguage = FrontRoomsLanguage.Current;
        foreach (var v in keys) if (v.Legend != null && v.Def.Label.Length > 0) v.Legend.text = LegendFor(v.Def);
        if (padBoard) UpdatePadLegends();
        FitLegends();
    }

    void PlaceKey(KeyView v, Rect r, float scale)
    {
        if (!Mathf.Approximately(scale, 1f))
        {
            var c = r.center;
            r = new Rect(c.x - r.width * scale * .5f, c.y - r.height * scale * .5f, r.width * scale, r.height * scale);
        }
        // Whole px, so every key's keyline is 1 px whatever the scale; on touch about its cluster's centre (Snap).
        var x0 = Mathf.Round(r.x * k);
        var y0 = Mathf.Round(r.y * k);
        var w = Mathf.Round(r.xMax * k) - x0;
        var h = Mathf.Round(r.yMax * k) - y0;
        if (ts < 1f) { var s = Snap(r, v.Axis); x0 = s.x; y0 = s.y; w = s.width; h = s.height; }
        Place(v.Fill.rectTransform, x0, y0, w, h);
        Place(v.Edges[0].rectTransform, x0, y0, w, 1f);
        Place(v.Edges[1].rectTransform, x0, y0 + h - 1f, w, 1f);
        Place(v.Edges[2].rectTransform, x0, y0, 1f, h);
        Place(v.Edges[3].rectTransform, x0 + w - 1f, y0, 1f, h);
        if (v.Legend != null) Place(v.Legend.rectTransform, x0, y0, w, h);
    }

    /// <summary>A rect of map units, in whole px at the drawing's scale.</summary>
    void PlaceUnits(RectTransform rt, Rect r)
    {
        var x0 = Mathf.Round(r.x * k);
        var y0 = Mathf.Round(r.y * k);
        Place(rt, x0, y0, Mathf.Round(r.xMax * k) - x0, Mathf.Round(r.yMax * k) - y0);
    }

    /// <summary>As PlaceUnits; on touch about <paramref name="axis"/> (Snap).</summary>
    void PlaceUnits(RectTransform rt, Rect r, Vector2 axis)
    {
        if (ts >= 1f) { PlaceUnits(rt, r); return; }
        var s = Snap(r, axis);
        Place(rt, s.x, s.y, s.width, s.height);
    }

    /// <summary>
    /// Touch: a rect of map units in whole px, its size rounded on its own and its centre's offset from <paramref name="axis"/> (its
    /// cluster's centre: the d-pad's, the face buttons', the pad's middle) rounded from an axis on a px's middle for an odd size and on
    /// a px's edge for an even one, so parts of one size are one size and a cluster stays even at any scale (11-04 r0: rounding each
    /// edge at k .35 drew the d-pad's gutters 2 and 1 px, the face buttons' 4 and 5, LB 38 px and RB 39, the left stick 19 × 20).
    /// </summary>
    Rect Snap(Rect r, Vector2 axis)
    {
        var w = Mathf.Max(1f, Mathf.Round(r.width * k));
        var h = Mathf.Max(1f, Mathf.Round(r.height * k));
        var x = About(axis.x, w) + Mathf.Round((r.center.x - axis.x) * k) - w * .5f;
        var y = About(axis.y, h) + Mathf.Round((r.center.y - axis.y) * k) - h * .5f;
        return new Rect(x, y, w, h);
    }

    float About(float axis, float size) => Mathf.RoundToInt(size) % 2 == 1 ? Mathf.Floor(axis * k) + .5f : Mathf.Round(axis * k);

    void BuildMouse()
    {
        // Two buttons over a body, the wheel between them (Figma K2): anti-aliased masks made once, tinted per state.
        // LEFT CLICK is filled like the right button (2026-10-31): the close-up's full-view tap since 10-30 21:38, ZOOM's locked key.
        mouse.Add(Part(LeftClick, MX, MY, 55f, 72f, new Vector4(55f, 0f, 0f, 0f), false));
        // Symmetric about the 1-unit split at MX + 55 (the LOOK and ZOOM STEP leaders' column): two 55-unit buttons, a
        // 111-unit body, the ring and the wheel odd-wide and centred on it; every part has a middle column.
        mouse.Add(Part(RightClick, MX + 56f, MY, 55f, 72f, new Vector4(0f, 55f, 0f, 0f), false));
        mouse.Add(Part(MouseLook, MX, MY + 73f, 111f, 103f, new Vector4(0f, 0f, 55.5f, 55.5f), true));
        var ring = Part("ring", MX + 47f, MY + 14f, 17f, 34f, new Vector4(8.5f, 8.5f, 8.5f, 8.5f), false);
        ring.Image.color = ink;
        // One of the mouse's parts, so a new scale places it with the rest (VL487 D-4: left out, it stayed at the 1x place over
        // F10-F11 and the wheel lost its ring); Animate tints it, the hit tests pass over it.
        mouse.Add(ring);
        mouse.Add(Part(Wheel, MX + 49f, MY + 16f, 13f, 30f, new Vector4(6.5f, 6.5f, 6.5f, 6.5f), false));
    }

    MousePart Part(string path, float x, float y, float w, float h, Vector4 radii, bool outline)
    {
        var img = new GameObject("mouse · " + path, typeof(RectTransform)).AddComponent<RawImage>();
        img.transform.SetParent(root, false);
        img.raycastTarget = false;
        img.texture = Mask(w, h, radii, outline);
        PlaceUnits(img.rectTransform, new Rect(x, y, w, h));
        return new MousePart { Path = path, Norm = FrontRoomsInput.Normalise(path), Image = img, Rect = new Rect(x, y, w, h), Radii = radii, Outline = outline };
    }

    void BuildCallouts()
    {
        var space = KeyRect(FindDef("<Keyboard>/space"));
        var down = KeyRect(FindDef("<Keyboard>/downArrow"));
        // A leader is one unit wide: its column is a key's middle column (odd widths: x + (w - 1) / 2), which over W, E and R
        // is also the middle of the gutters above them.
        var spx = Mathf.Floor(space.center.x);
        var dnx = Mathf.Floor(down.center.x);
        var ctrl = KeyRect(FindDef("<Keyboard>/leftCtrl"));
        var ctx = Mathf.Floor(ctrl.center.x);
        // Reading order: the keyboard top to bottom, then the mouse. Leaders run through the gutters (Figma K2).
        Add("MOVE", false, 337f, 104f, new Vector2(345f, 114f), new Vector2(345f, RowY[2]), "<Keyboard>/w",
            "W walks forward, S back, A and D to the sides. In a close-up the BACK key also steps out of it.", null,
            new[] { Bind.Forward, Bind.Left, Bind.Back, Bind.Right }); // reading order: the note says W A S D
        Add("USE", false, 377f, 40f, new Vector2(385f, 50f), new Vector2(385f, RowY[2]), "<Keyboard>/e",
            "Keys, locks and anything you can read. At a window, hold it to break the glass; BREAK GLASS on the CONTROLS page can make that a tap.", null,
            new[] { Bind.Use });
        // END RUN (Red, 2026-10-30): no question any more; the caught card keeps TRY AGAIN on the same key.
        Add("END RUN", true, 433f, 72f, new Vector2(425f, 82f), new Vector2(425f, RowY[2]), "<Keyboard>/r",
            "In the pause, ends the run and goes straight back to the title; nothing asks first. Once you are caught, the same key is TRY AGAIN.", null,
            new[] { Bind.Restart });
        Add("SETTINGS", false, 196f, 183f, new Vector2(204f, 193f), new Vector2(KX, 193f), "<Keyboard>/escape",
            "Pauses the run and opens this page; Esc again goes back to the game. In a close-up it steps back; on a page like this one it goes back a level.",
            "ESC ALWAYS PAUSES AND GOES BACK", new Bind[0], "<Keyboard>/escape");
        // Red, 2026-10-30: Shift walks slowly (the phone's SLOW · UNHEARD) and takes SPRINT's old place; Ctrl runs, labelled
        // under the board like START, so the left column keeps its rhythm. SPRINT's locked key is Right Option on Apple keyboards.
        // PHONE on Tab (2026-12-11, research §5 item 14: rebindable, as every action but Esc), between SETTINGS and SLOW in the left
        // column, its leader on Tab's middle row (RowY[2] + 17.5 = 289) to the board's edge. Only with the phone in the build.
        if (FrontRoomsPhone.Exists)
            Add("PHONE", false, 196f, 279f, new Vector2(204f, 289f), new Vector2(KX, 289f), "<Keyboard>/tab",
                "Raises the phone and puts it away again. RAISE PHONE on the CONTROLS page can make it a hold.", null, new[] { Bind.Phone });
        Add("SLOW", false, 196f, 359f, new Vector2(204f, 369f), new Vector2(KX, 369f), "<Keyboard>/leftShift",
            "Hold it to walk slowly. Slow steps are not heard; a normal walk is. A door still makes a sound.", null,
            new[] { Bind.Slow }, "<Keyboard>/rightShift");
        Add("SPRINT", true, ctx + 8f, 460f, new Vector2(ctx, ctrl.yMax), new Vector2(ctx, 470f), "<Keyboard>/leftCtrl",
            "Hold it to run, forward only. Running is loud: it carries further than a walk.", null,
            new[] { Bind.Sprint }, FrontRoomsInput.SprintLockPath);
        Add("START", true, spx + 8f, 460f, new Vector2(spx, space.yMax), new Vector2(spx, 470f), "<Keyboard>/space",
            "On the title screen, starts the run.", "THE TITLE ALWAYS STARTS WITH SPACE OR ENTER", new Bind[0], "<Keyboard>/space", "<Keyboard>/enter");
        Add("MOVE", true, dnx + 8f, 460f, new Vector2(dnx, down.yMax), new Vector2(dnx, 470f), "<Keyboard>/downArrow",
            "The arrow keys walk too, whatever W A S D become, so the walk can never be lost.", "THE ARROWS ALWAYS WALK", new Bind[0],
            "<Keyboard>/upArrow", "<Keyboard>/leftArrow", "<Keyboard>/downArrow", "<Keyboard>/rightArrow");
        // ZOOM meets the right button on its middle column (MX + 83), just inside its curved top. LEFT CLICK is its locked
        // second key (2026-10-31: the close-up's tap, read outside the bindings), lit with it as Right Shift is with SLOW.
        Add("ZOOM", false, MX + 75f, 40f, new Vector2(MX + 83f, 50f), new Vector2(MX + 83f, 200f), RightClick,
            "In a close-up, this fills the screen with what you are looking at, and again goes back.", null, new[] { Bind.Zoom }, LeftClick);
        Add("ZOOM STEP", false, MX + 47f, 104f, new Vector2(MX + 55f, 114f), new Vector2(MX + 55f, MY + 16f), Wheel,
            "In a close-up, each turn of the wheel zooms one step.", "THE WHEEL ALWAYS STEPS THE ZOOM", new Bind[0], Wheel);
        Add("LOOK", true, MX + 63f, 400f, new Vector2(MX + 55f, MY + 176f), new Vector2(MX + 55f, 410f), MouseLook,
            "Turn your head. The game holds the mouse while you play; Esc lets it go.", "THE MOUSE ALWAYS LOOKS", new Bind[0], MouseLook);
    }

    void Add(string action, bool onRight, float x, float y, Vector2 from, Vector2 to, string defaultTarget, string explain, string fixedNote, Bind[] binds, params string[] fixedPaths)
    {
        var c = new Callout
        {
            Action = action, Explain = explain, FixedNote = fixedNote, Binds = binds, Fixed = fixedPaths, DefaultTarget = defaultTarget,
            LabelX = x, LabelY = y, OnRight = onRight, From = from, To = to, OwnX = x, OwnY = y, OwnOnRight = onRight, OwnFrom = from, OwnTo = to,
        };
        c.Slot = c;
        var anchor = onRight ? TextAnchor.UpperLeft : TextAnchor.UpperRight;
        // Under its words and over the keys and the leaders before it.
        c.Under = Img(root, accent, 0f);
        c.ActionText = Txt(root, FrontRoomsLanguage.T(action), bayon, Mathf.RoundToInt(ActionSize * ts), paper, anchor);
        FrontRoomsLanguage.Style(c.ActionText, action);
        c.NoteText = Txt(root, "", mono, Mathf.Max(11, Mathf.RoundToInt(NoteSize * ts)), new Color(paper.r, paper.g, paper.b, .75f), anchor);
        FrontRoomsLanguage.Style(c.NoteText);
        // The changed mark: a 6 px round dot (option B, 1.5; the 6 px square read as a stray pixel).
        c.Dot = Img(root, paper, 0f);
        c.Dot.sprite = DotSprite;
        if (c.IsFixed)
        {
            // A padlock (research: fixed keys carry one): a 5 × 3 shackle in a keyline over a 7 × 5 body.
            foreach (var r in new[] { new Rect(1f, 0f, 5f, 1f), new Rect(1f, 0f, 1f, 4f), new Rect(5f, 0f, 1f, 4f), new Rect(0f, 4f, 7f, 5f) })
                c.Lock.Add(Img(root, paper, .75f));
        }
        callouts.Add(c);
        LayoutLabel(c);
    }

    void LayoutLabel(Callout c)
    {
        c.Note = NoteFor(c);
        c.NoteText.text = c.Note;
        c.NoteText.enabled = showNotes;
        var anchor = c.OnRight ? TextAnchor.UpperLeft : TextAnchor.UpperRight;
        c.ActionText.alignment = anchor;
        c.NoteText.alignment = anchor;
        var aw = FrontRoomsSettingsMenu.TextWidth(FrontRoomsLanguage.T(c.Action), ActionSize * ts, false) + 2f;
        var nw = showNotes ? FrontRoomsSettingsMenu.TextWidth(c.Note, NotePx, true) + 2f : 0f;
        // Its own note at rest (option B, 1.2): the bar's resting width, Hit, never follows a transient note (PRESS A BUTTON, a
        // flash), so the layout's walls, the leaders' routes and the host's centring never move with one (Red 12-20: listening
        // moved the whole pad 23 px right).
        var rest = RestNote(c);
        var rw = !showNotes ? 0f : rest == c.Note ? nw : FrontRoomsSettingsMenu.TextWidth(rest, NotePx, true) + 2f;
        // The label's anchor scales with the drawing; its words stay their size.
        var x = Mathf.Round(c.LabelX * k);
        var y = Mathf.Round(c.LabelY * k);
        var ax = c.OnRight ? x : x - aw;
        Place(c.ActionText.rectTransform, ax, y, aw, 26f * ts);
        Place(c.NoteText.rectTransform, c.OnRight ? x : x - nw, y + 25f * ts, nw, 18f * ts);
        // The bar: 14 px past the words at each side, 6 over and 8 under them (the mock's pads, around Bayon's own leading); on
        // touch with the action word alone, even about its caps (BarTop). Hit is the bar at rest.
        var top = BarTop(y);
        var restW = Mathf.Max(aw, rw);
        var hit = new Rect((c.OnRight ? x : x - restW) - 14f * ts, top, restW + 28f * ts, BarHeight);
        c.Hit = new Rect(hit.x / k, hit.y / k, hit.width / k, hit.height / k);
        // As drawn now (option B): its words (a change's glyphs may stand in its note's place, 4.2), then on its outer side, past a
        // 24 px gap, what A does on the cursor's bar (1.4), or the socket's or an owner's equation (2.3, 3.2).
        var words = Mathf.Max(aw, Mathf.Max(nw, ChangeShowing(c) ? ChangeWidth(c.ChangedFrom, c.ChangedTo) : 0f));
        c.HintParts = HintNone;
        c.Equation = EqPast;
        if (c.IsFixed) SetShown(c, words + 28f * ts);
        else if (c == Chosen && Live)
        {
            // The socket is the cursor's bar grown to fit its equation (2.1): never narrower than the bar it was, unless the page
            // has no room for that.
            var need = StateBar(c, aw, words, CurrentPath, State == CaptureState.Asking ? askPath : null);
            SetShown(c, Mathf.Max(need, Mathf.Min(BarWidth(restW, HintWidth(HintWhole), 12f * ts), OpenRoom(c))));
        }
        else if (c == AskedOwner) SetShown(c, StateBar(c, aw, words, askPath, CurrentPath));
        else if (c == Chosen || c == leaving) SetShown(c, CursorBar(c, aw, words));
        else SetShown(c, words + 28f * ts);
        // The changed dot (settings' rule: a changed row shows a dot before its control) and the padlock sit before the action word.
        var dot = c.OnRight ? ax + aw + 8f * ts : ax - 12f * ts;
        var padlock = c.OnRight ? ax + aw + 8f * ts : ax - 13f * ts;
        // On touch both stand MarkGap from the word's ink at either side, measured on its glyphs as they draw (平面视觉, 11-04: set
        // from its advance, an iPad's padlock stood 3.95-5.70 pt from a left label's ink and 7.52-7.97 from a right one's).
        if (ts < 1f && InkSpan(c.ActionText, out var inkLeft, out var inkRight))
        {
            dot = c.OnRight ? ax + inkRight + MarkGap * ts : ax + inkLeft - MarkGap * ts - 6f;
            padlock = c.OnRight ? ax + inkRight + MarkGap * ts : ax + inkLeft - MarkGap * ts - 7f;
        }
        Place(c.Dot.rectTransform, dot, y + 8f * ts, 6f, 6f);
        var shapes = new[] { new Rect(1f, 0f, 5f, 1f), new Rect(1f, 0f, 1f, 4f), new Rect(5f, 0f, 1f, 4f), new Rect(0f, 4f, 7f, 5f) };
        for (var i = 0; i < c.Lock.Count; i++)
            Place(c.Lock[i].rectTransform, padlock + shapes[i].x, y + 6f * ts + shapes[i].y, shapes[i].width, shapes[i].height);
        c.Mark = c.Lock.Count > 0 ? new Rect(padlock / k, (y + 6f * ts) / k, 7f / k, 9f / k) : new Rect(dot / k, (y + 8f * ts) / k, 6f / k, 6f / k);
    }

    /// <summary>Touch: where a label's words have ink, in px from their rect's left edge: the outer edges of the glyphs' boxes as the
    /// text draws them (each glyph at the size it renders, on its whole-pixel advance; 11-04: an iPad drew ZOOM STEP 0.73 pt wider
    /// than its advances, the phone 0.94 narrower). False with nothing to measure.</summary>
    static bool InkSpan(Text t, out float left, out float right)
    {
        left = right = 0f;
        if (string.IsNullOrEmpty(t.text) || t.font == null) return false;
        // The text's own pixels per point (a dynamic font draws at its canvas's scale), the canvas looked up past a folded, hidden map.
        var scale = t.pixelsPerUnit;
        if (t.canvas == null && t.font.dynamic)
        {
            var canvas = t.GetComponentInParent<Canvas>(true);
            if (canvas != null) scale = canvas.scaleFactor;
        }
        var rect = t.rectTransform.rect;
        var settings = t.GetGenerationSettings(rect.size);
        settings.scaleFactor = scale;
        var gen = t.cachedTextGeneratorForLayout;
        if (!gen.Populate(t.text, settings)) return false;
        // Four vertices a glyph; a space's (or a line end's) box is empty and says nothing of the ink.
        var verts = gen.verts;
        var min = float.MaxValue;
        var max = float.MinValue;
        for (var i = 0; i + 3 < verts.Count; i += 4)
        {
            var from = Mathf.Min(Mathf.Min(verts[i].position.x, verts[i + 1].position.x), Mathf.Min(verts[i + 2].position.x, verts[i + 3].position.x));
            var to = Mathf.Max(Mathf.Max(verts[i].position.x, verts[i + 1].position.x), Mathf.Max(verts[i + 2].position.x, verts[i + 3].position.x));
            if (to - from < .01f) continue;
            min = Mathf.Min(min, from);
            max = Mathf.Max(max, to);
        }
        if (!(max > min)) return false;
        // The vertices are in px about the rect's pivot.
        left = min / scale - rect.xMin;
        right = max / scale - rect.xMin;
        return true;
    }

    string NoteFor(Callout c)
    {
        // A flash shows in every state (2026-10-31: one made while Idle, FIXED or CONNECT A CONTROLLER, used to be lost).
        if (c == Chosen && message != null && FrontRoomsTouchMotion.Now < messageUntil) return message;
        if (c == Chosen && State == CaptureState.Listening) return ListenNote(c, step);
        // Option B (Red 12-20, 3.1): the socket says whose button was pressed (B IS BACK'S); the box under it asks SWAP WITH BACK?.
        if (c == Chosen && State == CaptureState.Asking)
            return FrontRoomsLanguage.F("{0} IS {1}'S", FrontRoomsInput.KeyName(askPath)).Replace("{1}", FrontRoomsLanguage.T(ActionOf(askOwner)));
        return RestNote(c);
    }

    // The socket's note while it listens for step i: PRESS A BUTTON or PRESS A KEY; MOVE's four steps name theirs
    // (PRESS A KEY \u00B7 FORWARD 1/4, today's words).
    string ListenNote(Callout c, int i) => c.Binds.Length > 1
        ? FrontRoomsLanguage.T("PRESS A KEY") + " \u00B7 " + PartWord(c.Binds[i]) + " " + (i + 1) + "/" + c.Binds.Length
        : FrontRoomsLanguage.T(padBoard ? "PRESS A BUTTON" : "PRESS A KEY");

    // A label's own note, what its action does: what it reads whenever nothing happens to it.
    string RestNote(Callout c)
    {
        if (padBoard) return PadNote(c);
        if (c.Action == "MOVE" && !c.IsFixed)
        {
            var names = new List<string>();
            foreach (var b in c.Binds) names.Add(FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(b)));
            return string.Join(" ", names.ToArray());
        }
        switch (c.Action)
        {
            case "USE": return FrontRoomsLanguage.T(FrontRoomsSettings.TapToBreak ? "TAP AT GLASS: BREAK IT" : "HOLD AT GLASS: BREAK IT");
            case "END RUN": return FrontRoomsLanguage.T("STRAIGHT TO THE TITLE");
            case "SETTINGS": return FrontRoomsLanguage.T("PAUSE · BACK");
            case "PHONE": return PhoneNote;
            case "SPRINT": return SprintNote;
            case "SLOW": return SlowNote;
            case "START": return FrontRoomsLanguage.T("SPACE OR ENTER · TITLE");
            case "MOVE": return FrontRoomsLanguage.T("ARROW KEYS");
            case "ZOOM": return FrontRoomsLanguage.T("CLOSE-UPS");
            case "ZOOM STEP": return FrontRoomsLanguage.T("WHEEL · CLOSE-UPS");
            case "LOOK": return FrontRoomsLanguage.T("THE MOUSE");
        }
        return "";
    }

    static string Part(Bind b) => b == Bind.Forward ? "FORWARD" : b == Bind.Back ? "BACK" : b == Bind.Left ? "LEFT" : b == Bind.Right ? "RIGHT" : b.ToString().ToUpperInvariant();

    // The direction a capture step asks for, in the player's language. The walk back reads from a row of its own, BACKWARD
    // (localization's N8, 12-11): every table translates BACK as go back / return (RETOUR, 戻る, 返回), never as the step
    // back. English keeps BACK, as the step's help line says it ("then LEFT, BACK and RIGHT").
    static string PartWord(Bind b) => b == Bind.Back && !FrontRoomsLanguage.IsEnglish ? FrontRoomsLanguage.T("BACKWARD") : FrontRoomsLanguage.T(Part(b));

    /// <summary>The map's name for a target's action (the label players read).</summary>
    public static string ActionOf(Bind b)
    {
        switch (b)
        {
            case Bind.Sprint: return "SPRINT";
            case Bind.Slow: return "SLOW";
            case Bind.Use: return "USE";
            case Bind.Restart: return "END RUN";
            case Bind.Zoom: return "ZOOM";
            // The pad's targets (CONTROLS / CONTROLLER, 2026-10-31).
            case Bind.PadSprint: return "SPRINT";
            case Bind.PadUse: return "USE";
            case Bind.PadBack: return "BACK";
            case Bind.PadZoom: return "ZOOM";
            case Bind.PadSlow: return "SLOW";
            case Bind.Phone: case Bind.PadPhone: return "PHONE";
            default: return "MOVE " + Part(b);
        }
    }

    // ------------------------------------------------------------- state

    public void SetActive(bool on)
    {
        Closing = false;
        if (!on) CancelCapture();
        root.gameObject.SetActive(on);
        restKnown = false;
        if (on) Refresh(true);
    }

    /// <summary>Places the map at (x, y) of its parent, in px (top-left, y down). Where that leaves the wider bars another room, they
    /// are laid out again (Room).</summary>
    public void PlaceAt(float x, float y)
    {
        root.anchoredPosition = new Vector2(x, -y);
        if (ReadRoom()) Relayout();
    }

    // What the host's clip shows of the map, x in px from root's left edge, 2 px inside it (a socket's frame is 2 px wide). The
    // drawing is fitted and centred by its labels at rest, so a bar that a state makes wider has only what is left beside them: it
    // keeps inside this instead of shrinking or moving the drawing (12-24: reserving every label's widest state in Bounds drew an
    // iPad's controller 40 % smaller). True when it changed.
    bool ReadRoom()
    {
        var left = float.NegativeInfinity;
        var right = float.PositiveInfinity;
        if (clip != null)
        {
            var w = clip.rectTransform.rect.width;
            if (w > 1f)
            {
                left = Mathf.Ceil(-root.anchoredPosition.x) + 2f;
                right = Mathf.Floor(w - root.anchoredPosition.x) - 2f;
            }
        }
        if (left == roomLeft && right == roomRight) return false;
        roomLeft = left;
        roomRight = right;
        return true;
    }

    // The edge a label's bar grows out from, px: 14 past its words' side toward the drawing, in whole px so a frame's 1 or 2 px
    // lines stay sharp; and how wide its bar can be from there inside the page.
    float InnerEdge(Callout c) => Mathf.Round(Mathf.Round(c.LabelX * k) + (c.OnRight ? -14f : 14f) * ts);
    float RoomOf(Callout c) => c.OnRight ? roomRight - InnerEdge(c) : InnerEdge(c) - roomLeft;

    // The same up to the next label on its side whose leader or words stand on its rows, 8 px clear (SPRINT's bar under the keyboard, with
    // START beside it: Spanish ran over its first letters). A bar's form follows it (CursorBar, StateBar); only the page's edge moves one.
    float OpenRoom(Callout c)
    {
        var inner = InnerEdge(c);
        var room = RoomOf(c);
        var top = BarTop(Mathf.Round(c.LabelY * k));
        foreach (var o in callouts)
        {
            if (o == c || o.OnRight != c.OnRight || Mathf.Abs(BarTop(Mathf.Round(o.LabelY * k)) - top) >= BarHeight) continue;
            var near = c.OnRight ? Mathf.Min(InnerEdge(o), o.From.x * k) - inner : inner - Mathf.Max(InnerEdge(o), o.From.x * k);
            if (near > 14f * ts) room = Mathf.Min(room, near - 8f * ts);
        }
        return room;
    }

    // A label's bar as drawn, w px wide, out from its inner edge; one too wide for the page stands in by what is missing.
    void SetShown(Callout c, float w)
    {
        w = Mathf.Ceil(w - .01f);
        var inner = InnerEdge(c);
        var over = Mathf.Max(0f, Mathf.Ceil(w - RoomOf(c)));
        c.Slide = c.OnRight ? -over : over;
        var top = BarTop(Mathf.Round(c.LabelY * k));
        var y = Mathf.Round(top);
        c.Shown = new Rect((c.OnRight ? inner : inner - w) + c.Slide, y, w, Mathf.Round(top + BarHeight) - y);
        Place(c.Under.rectTransform, c.Shown.x, c.Shown.y, c.Shown.width, c.Shown.height);
    }

    // The cursor's bar: its words with what A does past them (the approved sheet's); where the page has less room, the hint beside
    // the short action word over the note, then its glyph alone, then none. The bar at rest always fits, so the words never move.
    float CursorBar(Callout c, float aw, float words)
    {
        var plain = words + 28f * ts;
        var room = OpenRoom(c);
        c.HintParts = HintWhole;
        var w = BarWidth(words, HintWidth(HintWhole), 12f * ts);
        if (w <= room) return w;
        w = Mathf.Max(plain, BarWidth(aw, HintWidth(HintWhole), 12f * ts));
        if (w <= room) return w;
        c.HintParts = HintGlyphOnly;
        w = Mathf.Max(plain, BarWidth(aw, HintWidth(HintGlyphOnly), 12f * ts));
        if (w <= room) return w;
        c.HintParts = HintNone;
        return plain;
    }

    // The socket's or an owner's bar with its equation [from] -> [to]: past its words (2.3, 3.2), and where the page has less room, as
    // CursorBar puts A's hint, on the title line beside the short action word, over the note; there in a change's small glyphs; and last in
    // the note's own line, as a change stands (4.2). A frame that stood in from the page's edge instead covered the very control it is
    // about (12-24: SLOW's lay on Shift, BACK's on B). The phone's labels have no note, so theirs is always past the word.
    float StateBar(Callout c, float aw, float words, string from, string to)
    {
        c.Equation = EqPast;
        var w = BarWidth(words, EquationWidth(from, to), 14f * ts);
        var room = OpenRoom(c);
        if (w <= room || !showNotes) return w;
        c.Equation = EqOnTitle;
        w = Mathf.Max(words + 28f * ts, BarWidth(aw, EquationWidth(from, to), 14f * ts));
        if (w <= room) return w;
        // The small glyphs stand 10 px from the word.
        c.Equation = EqSmall;
        w = Mathf.Max(words + 28f * ts, aw + ChangeWidth(from, to) + 38f * ts);
        // A flash answers the key just pressed (2.2: X IS FIXED): for its 1.4 s it keeps the note's line, the bar standing in if it must.
        if (w <= room || (c == Chosen && Flashing)) return w;
        c.Equation = EqAsNote;
        return Mathf.Max(aw, ChangeWidth(from, to)) + 28f * ts;
    }

    /// <summary>The drawing's scale, px per map unit (1.45 is the spec's 58 px pitch): lays everything out again.</summary>
    public void SetScale(float scale)
    {
        if (Mathf.Approximately(k, scale)) return;
        k = scale;
        restKnown = false;
        ReadRoom();
        root.sizeDelta = new Vector2(Width * k, Height * k);
        foreach (var m in mouse) PlaceUnits(m.Image.rectTransform, m.Rect);
        foreach (var part in padParts) if (part.Decoration) PlaceUnits(part.Edge.rectTransform, part.Home, part.Axis);
        foreach (var c in callouts) LayoutLabel(c);
        // Touch: where the smaller drawing makes labels meet they go down, and their leaders are routed again (Declutter); the
        // legends take the size their caps hold (FitLegends).
        if (ts < 1f) { FitLegends(); Refresh(false); return; }
        // The desktop's legends too: RelabelLegends fits them at the scale of that moment, and a smaller drawing later (a short
        // list: 32:9 before the HUD scaler's match 1, 12-11) left BACKSPACE's word over its cap.
        FitLegends();
        LayoutStates();
        Animate();
    }

    /// <summary>What the drawing covers, labels included, in px from its origin: each label at rest, under its own note (option B,
    /// 1.2), so the hosts, which fit the map to it and centre it every frame, never move it when the state, the choice or a flash
    /// changes. On the desktop it is held while the page stays open: a swap that sends a longer label to the other column does not
    /// move the drawing either; and the pad's page counts as far on one side of the pad's middle as on the other, so the pad stands
    /// in the middle of the page (the approved sheets) whatever its labels say. Touch, fitted to a narrow list, takes the labels as
    /// they are.</summary>
    public Rect Bounds
    {
        get
        {
            if (ts < 1f) return Extent();
            if (!restKnown)
            {
                rest = Extent();
                if (padBoard)
                {
                    var half = Mathf.Max(PadMiddle * k - rest.xMin, rest.xMax - PadMiddle * k);
                    rest = new Rect(PadMiddle * k - half, rest.y, 2f * half, rest.height);
                }
                restKnown = true;
            }
            return rest;
        }
    }

    // The middle column of the pad's drawing, map units (BuildPad mirrors the shoulders, triggers, VIEW and MENU about it).
    const float PadMiddle = 588f;

    Rect Extent()
    {
        var xMin = float.MaxValue; var yMin = float.MaxValue; var xMax = float.MinValue; var yMax = float.MinValue;
        void Add(Rect r) { xMin = Mathf.Min(xMin, r.xMin); yMin = Mathf.Min(yMin, r.yMin); xMax = Mathf.Max(xMax, r.xMax); yMax = Mathf.Max(yMax, r.yMax); }
        foreach (var c in callouts) Add(c.Hit);
        // Touch: each label's padlock or changed dot too, which can stand past its bar (11-04: an OnRight padlock ended 2.36 pt
        // past it with the notes off, the phone's LOOK 0.92 pt past the map the sheet fitted).
        if (ts < 1f) foreach (var c in callouts) Add(c.Mark);
        foreach (var v in keys) Add(v.Home);
        foreach (var m in mouse) Add(m.Rect);
        foreach (var part in padParts) Add(part.Home);
        return new Rect(xMin * k, yMin * k, (xMax - xMin) * k, (yMax - yMin) * k);
    }

    /// <summary>The chosen action's label as drawn (its bar with what A does, or the socket), in px from the drawing's origin (the
    /// list follows it).</summary>
    public Rect ChosenRect => Chosen.Shown;

    /// <summary>Touch: the words the map sets, for the touch sheet's list edges (FrontRoomsTouchControlsView.TickEdgeWords, 平面视觉
    /// 11-04: a word an edge leaves less than half its caps of is hidden whole, its drawing clipped): each callout's action word and
    /// note line, each with its label's bar in <paramref name="bars"/>, then every legend, with none. In <paramref name="marks"/>
    /// what a word carries: the action word its changed dot and, on a fixed action, its padlock's four parts (11-04: they annotate
    /// the word, so they hide and show with it); a note and a legend carry none. A PlayStation pad's marks are drawn, as the parts
    /// are. In <paramref name="leaders"/> the word's callout's leader, every run, bend and stub of it, which goes with its bar
    /// (11-04, later: a leader is its callout's, not the drawing's; it points at a word, so it hides once no word of its callout
    /// shows); a legend has none. It is the callout's own list, so a run added when the leader is routed again (Declutter, a moved
    /// key) goes too. The map keeps these for its life, so its host lists them once and reads their caps itself.</summary>
    public void ListWords(List<Text> words, List<Image> bars, List<Image[]> marks, List<IReadOnlyList<Image>> leaders)
    {
        foreach (var c in callouts)
        {
            var carried = new Image[1 + c.Lock.Count];
            carried[0] = c.Dot;
            for (var i = 0; i < c.Lock.Count; i++) carried[1 + i] = c.Lock[i];
            words.Add(c.ActionText); bars.Add(c.Under); marks.Add(carried); leaders.Add(c.Segs);
            words.Add(c.NoteText); bars.Add(c.Under); marks.Add(null); leaders.Add(c.Segs);
        }
        foreach (var v in keys) if (v.Legend != null) { words.Add(v.Legend); bars.Add(null); marks.Add(null); leaders.Add(null); }
        foreach (var part in padParts) if (part.Legend != null) { words.Add(part.Legend); bars.Add(null); marks.Add(null); leaders.Add(null); }
    }

    /// <summary>Chooses the action named <paramref name="action"/> (the first one a player can change, for MOVE): false, and the
    /// choice kept, for a fixed one, which is never a stop (option B, Red 12-20).</summary>
    public bool Choose(string action)
    {
        for (var i = 0; i < callouts.Count; i++) if (callouts[i].Action == action && !callouts[i].IsFixed) { SetFocus(i, true); return true; }
        return false;
    }

    // The first action in reading order the cursor can stop on: a fixed one never is (spec 1.3).
    int FirstChoice()
    {
        for (var i = 0; i < callouts.Count; i++) if (!callouts[i].IsFixed) return i;
        return 0;
    }

    void SetFocus(int i, bool snap)
    {
        if (i < 0 || i >= callouts.Count || callouts[i].IsFixed) return;
        // A flash belongs to the action it was made on: it never follows the focus.
        message = null;
        peekUntil = -100f;
        // The bar it leaves fades where it is, as wide as it was, its hint with it (the one it came from before that just rests).
        leaving = snap || Reduced || i == Focus ? null : Chosen;
        Focus = i;
        // Its bar fades in under it in 0.16 s; the one it leaves fades back in 0.12 s. No bar travels (Red, 2026-11-01).
        foreach (var c in callouts)
        {
            var chosen = c == callouts[i];
            if (snap || Reduced) c.Bar.Snap(chosen ? 1f : 0f);
            else c.Bar.To(chosen ? 1f : 0f, chosen ? .16f : .12f, Ease.OutCubic);
        }
        Refresh(false);
    }

    /// <summary>The unfold's reveal, fades only, all in place (SETTINGS_MOTION.md; Red 20:5x: no top-down push, nothing travels):
    /// the keys and the mouse fade in, then the keys in use fade to paper, then the leaders and the callouts.</summary>
    public void PlayOpen()
    {
        Closing = false;
        restKnown = false;
        // Option B (spec 1.3): an opening page starts on its first action a player can change (USE), whatever was chosen before.
        var first = FirstChoice();
        if (Focus != first) SetFocus(first, true);
        revealAt = FrontRoomsTouchMotion.Now;
        fade.Snap(1f);
        // This frame too: the first open would otherwise draw one frame at full strength.
        Animate();
    }

    /// <summary>The fold's first half: the whole graph fades out in 0.12 s and hides itself (the host keeps animating it until
    /// then, and folds the row after it).</summary>
    public void PlayClose()
    {
        CancelCapture();
        Closing = true;
        fade.Restart(fade.Current, 0f, .12f, Ease.OutCubic);
    }

    // Keys from 0.10 s for 0.28 s; the keys in use fill from 0.22 s; leaders from 0.30 s; callouts from 0.36 s; 0.26 s each. Reduce
    // Motion: all in a 0.12 s fade.
    void UpdateReveal()
    {
        var t = FrontRoomsTouchMotion.Now - revealAt;
        if (Reduced) { keysIn = fillsIn = leadersIn = calloutsIn = Mathf.Clamp01(t / .12f); return; }
        keysIn = RevealIn(t, .1f, .28f);
        fillsIn = RevealIn(t, .22f, .26f);
        leadersIn = RevealIn(t, .3f, .26f);
        calloutsIn = RevealIn(t, .36f, .26f);
    }

    static float RevealIn(float t, float at, float seconds)
    {
        var u = 1f - Mathf.Clamp01((t - at) / seconds);
        return 1f - u * u * u * u;
    }

    // A key's or a button's word: ink on its fill, else paper, fading in with the keys.
    Color WordOn(float fillAlpha)
    {
        var word = Color.Lerp(new Color(paper.r, paper.g, paper.b, .35f), new Color(ink.r, ink.g, ink.b, 1f), Mathf.Clamp01((fillAlpha - .3f) / .4f));
        word.a *= keysIn;
        return word;
    }

    public void Refresh(bool reread = false)
    {
        if (legendLanguage != FrontRoomsLanguage.Current) { RelabelLegends(); restKnown = false; }
        // Another pad's names before the states copy them (the lifted controls' legends).
        else if (padBoard && FrontRoomsInput.PadNames != legendsNames) UpdatePadLegends();
        ReadRoom();
        bound = padBoard ? FrontRoomsInput.PadBoundPaths() : FrontRoomsInput.DesktopBoundPaths();
        // Option B (Red 12-20, 1.1): the chosen action's keys are yellow while the cursor rests on it. While it listens or asks the
        // one yellow is the socket's frame, the key being changed is lifted over the dim in paper (LayoutStates), and nothing
        // refills yellow (it did while asking: only listening held it empty).
        var chosen = new HashSet<string>();
        if (State == CaptureState.Idle) foreach (var p in PathsOf(Chosen)) chosen.Add(FrontRoomsInput.Normalise(p));
        foreach (var v in keys)
            v.Chosen.To(chosen.Contains(FrontRoomsInput.Normalise(v.Def.Path)) ? 1f : 0f, Reduced ? 0f : .16f, Ease.OutCubic);
        foreach (var m in mouse)
        {
            if (m.Path == "ring") continue;
            m.Chosen.To(chosen.Contains(FrontRoomsInput.Normalise(m.Path)) ? 1f : 0f, Reduced ? 0f : .16f, Ease.OutCubic);
        }
        if (padBoard) RefreshPads(chosen);
        // The states come and go in 0.12 s, the question with them; under Reduce Motion at once (spec 6.3).
        captureIn.To(Live ? 1f : 0f, Reduced ? 0f : StateFade, Ease.OutCubic);
        askIn.To(State == CaptureState.Asking ? 1f : 0f, Reduced ? 0f : StateFade, Ease.OutCubic);
        var moved = AssignSlots();
        if (ts < 1f && Declutter()) moved = true;
        // Every label in its new place, and every leader about to move cleared, before any leader is routed: the router
        // walls in labels and leaders as they will be, never as they were (USE on F right after the E/R swap: END RUN's
        // old label and leader still sat in USE's slot, walled its start in, and USE fell back to an L through E and D).
        var pending = new List<Callout>();
        var grow = new List<bool>();
        foreach (var c in callouts)
        {
            c.IsChanged = Changed(c);
            // A change whose control the action no longer has says nothing true (the touch sheet's DEFAULTS resets the bindings itself).
            if (c.ChangedTo != null && !Has(c, c.ChangedTo)) c.ChangedAt = -100f;
            LayoutLabel(c);
            var routeTo = LeaderTarget(c);
            if (!reread && !moved && c.RoutedTo == routeTo) continue;
            pending.Add(c);
            grow.Add(!reread && c.RoutedTo != null && c.RoutedTo != routeTo);
            c.SegRects.Clear();
        }
        // Straight leaders (a key in its own slot) first, then the routed ones around them; on touch the level ones before the
        // bent ones, the least bend first, so a bend keeps off every leader already drawn (LeaderTo).
        if (ts < 1f) ByBend(pending, grow);
        for (var pass = 0; pass < 2; pass++)
            for (var i = 0; i < pending.Count; i++)
            {
                var routeTo = LeaderTarget(pending[i]);
                if ((routeTo == FrontRoomsInput.Normalise(pending[i].Slot.DefaultTarget)) == (pass == 0)) Route(pending[i], routeTo, grow[i]);
            }
        LayoutStates();
        Animate();
    }

    /// <summary>
    /// Labels follow keys: each slot (a label place with its leader) belongs to a default key, so an action bound to
    /// another action's default key takes that slot (E and R swapped: USE and END RUN trade places and both leaders stay
    /// straight). An action on a key with no slot keeps its own slot, or takes one another action left. True when a slot changed.
    /// </summary>
    bool AssignSlots()
    {
        var used = new HashSet<Callout>();
        var next = new Dictionary<Callout, Callout>();
        foreach (var c in callouts)
        {
            if (c.IsFixed) { next[c] = c; used.Add(c); continue; }
            var t = LeaderTarget(c);
            foreach (var o in callouts)
            {
                if (o.IsFixed || used.Contains(o) || FrontRoomsInput.Normalise(o.DefaultTarget) != t) continue;
                next[c] = o; used.Add(o);
                break;
            }
        }
        foreach (var c in callouts)
        {
            if (next.ContainsKey(c)) continue;
            if (!used.Contains(c)) { next[c] = c; used.Add(c); continue; }
            foreach (var o in callouts)
            {
                if (o.IsFixed || used.Contains(o)) continue;
                next[c] = o; used.Add(o);
                break;
            }
            if (!next.ContainsKey(c)) next[c] = c;
        }
        var moved = false;
        foreach (var c in callouts)
        {
            var s = next[c];
            if (s != c.Slot) moved = true;
            c.Slot = s;
            c.LabelX = s.OwnX; c.LabelY = s.OwnY; c.OnRight = s.OwnOnRight; c.From = s.OwnFrom; c.To = s.OwnTo;
        }
        return moved;
    }

    // A label's bar, 6 over and 8 under its words: two lines (the action, its note) or the action alone.
    float BarHeight => (showNotes ? 53f : 36f) * ts;

    // Touch: where the action word's caps' middle sits under its words' top, in em of its size (Bayon's caps run from .509 to
    // 1.215 em: 8.65 to 20.65 pt at the touch 17 pt, measured on the 11-04 frames). A leader meets its label there, and the bar
    // of the action word alone is even about its caps.
    const float CapMiddle = .862f;
    float CapMiddlePx => ActionSize * ts * CapMiddle;

    /// <summary>Touch: the leader's row under its label's words' top, in whole px: the 1 px line on the caps' middle.</summary>
    float LeaderEntry => Mathf.Round(CapMiddlePx - .5f);

    // Touch: where a control's edge is not square on its label's own row (a pill's round end), a label within this many px of the
    // control's middle row keeps a level leader on that row, which still meets its caps (12 pt tall); further, the leader bends
    // (LeaderTo).
    const float LeaderSlack = 3f;

    /// <summary>A label's bar top, its words' top at px <paramref name="y"/>: 4·ts over the words, or on touch with the action word
    /// alone (the phone, VL498) even about its caps, 7.9 pt over and under them (11-04 r0: 11.8 over and 4.4 under).</summary>
    float BarTop(float y) => ts < 1f && !showNotes ? y + CapMiddlePx - BarHeight * .5f : y - 4f * ts + NoteDrop;

    // Chinese, Japanese and Korean set the note at 16 px or more, 3 px further down than Plex Mono 13: the bar hangs that much lower, so a
    // frame's 2 px line keeps off the note (12-24: 1 px was left under it) and the words stand in its middle.
    float NoteDrop => showNotes && FrontRoomsLanguage.Current.MetaFace != null ? 3f : 0f;

    // The middle of the title's line in a bar with a note (a glyph there keeps off the frame over it: with NoteDrop it stands 2 px lower
    // than the words went up), and of the note's, where a change's glyphs stand, px.
    float TitleLine(Rect bar) => bar.y - NoteDrop / 3f + 17f * ts;
    float NoteLine(Rect bar) => bar.y - NoteDrop + 40f * ts;

    /// <summary>
    /// Touch (ts < 1, 平面视觉 VL498 and 11-04): the words keep their size while the drawing shrinks, so labels can meet. From the
    /// slots' own places (AssignSlots), at the drawing's scale now: a label on a level leader first sits with its caps' middle on
    /// that leader's row (11-04 r0: on the phone the leaders met the labels 4-5 pt over their caps, SETTINGS' 6 pt). Then every
    /// label, top to bottom, goes down to at least the bar foot + 4·ts of each label above it whose bar shares some of its width
    /// (Stack: a side's column, and SETTINGS over the pad against ZOOM once the words sit on their leaders at a small scale); a
    /// label against a drawn part goes off it (OffParts) and the labels are stacked again: four stackings at most, and a stacking
    /// always last. The type stays its size. Each leader's label end (From) then sits on its words' caps' middle, and the leaders
    /// are routed after this, from there to their own parts (LeaderTo). Every label stays in Bounds, which the touch sheet fits to
    /// its list (the whole map, no scroll). True when a label is not at its slot's own place.
    /// </summary>
    bool Declutter()
    {
        foreach (var c in callouts)
            if (Level(c.Slot)) c.LabelY = (PartRow(c.Slot.DefaultTarget, c.From.y) - LeaderEntry) / Mathf.Max(.01f, k);
        for (var round = 0; ; round++)
        {
            Stack();
            if (round == 3 || !OffParts()) break;
        }
        var moved = false;
        foreach (var c in callouts)
        {
            c.From = new Vector2(c.From.x, (Mathf.Round(c.LabelY * k) + LeaderEntry) / Mathf.Max(.01f, k));
            if (!Mathf.Approximately(c.LabelY, c.Slot.OwnY) || c.From != c.Slot.OwnFrom) moved = true;
        }
        return moved;
    }

    // A slot whose own leader is level (a side's label to its control; not SETTINGS' from above).
    static bool Level(Callout slot) => Mathf.Abs(slot.OwnFrom.y - slot.OwnTo.y) < .01f;

    // Every label, top to bottom: at least the bar foot + 4·ts of each label above it whose bar shares some of its width, in whole
    // px, its leader's label end with it. True when one moved.
    bool Stack()
    {
        var moved = false;
        foreach (var c in callouts) LayoutLabel(c);
        var order = new List<Callout>(callouts);
        order.Sort((a, b) =>
        {
            var by = Mathf.Round(a.LabelY * k).CompareTo(Mathf.Round(b.LabelY * k));
            return by != 0 ? by : callouts.IndexOf(a).CompareTo(callouts.IndexOf(b));
        });
        for (var i = 0; i < order.Count; i++)
        {
            var c = order[i];
            var y = Mathf.Round(c.LabelY * k);
            var need = 0f;
            for (var j = 0; j < i; j++)
                if (Shares(c, order[j])) need = Mathf.Max(need, BarTop(Mathf.Round(order[j].LabelY * k)) + BarHeight + 4f * ts - BarTop(y));
            if (need <= .001f) continue;
            var to = (y + Mathf.Ceil(need - .001f)) / Mathf.Max(.01f, k);
            c.From = new Vector2(c.From.x, c.From.y + to - c.LabelY);
            c.LabelY = to;
            moved = true;
        }
        return moved;
    }

    // Two labels' bars share some width (as last laid out).
    static bool Shares(Callout a, Callout b) => a.Hit.xMin < b.Hit.xMax && b.Hit.xMin < a.Hit.xMax;

    /// <summary>
    /// Touch (平面视觉 VL498: on the phone SETTINGS' foot sat under RT's paper): a label whose bar meets a drawn part, or comes
    /// within 4·ts of it above or below, goes off it. Up when its bar's middle is above the part's, its foot 4·ts over the part, if
    /// it stays off every part there and 4·ts clear of every label whose bar shares its width; else down, its top 4·ts under the
    /// part. In whole px, its leader's label end with it. True when one moved.
    /// </summary>
    bool OffParts()
    {
        var moved = false;
        foreach (var c in callouts)
        {
            // Its bar's width as it will be drawn: a slot or a note may have changed since it was last laid out.
            LayoutLabel(c);
            var y = Mathf.Round(c.LabelY * k);
            for (var tries = 0; tries < 8; tries++)
            {
                if (!PartAt(c, y, out var part)) break;
                // Its words' top where the bar's top is 4·ts under the part, or its foot 4·ts over it.
                var ny = Mathf.Ceil(part.yMax + 4f * ts - BarTop(0f));
                var up = Mathf.Floor(part.yMin - 4f * ts - BarTop(0f) - BarHeight);
                if (BarTop(y) + BarHeight * .5f < part.center.y && !PartAt(c, up, out _) && ClearOfLabels(c, up)) ny = up;
                var to = ny / Mathf.Max(.01f, k);
                c.From = new Vector2(c.From.x, c.From.y + to - c.LabelY);
                c.LabelY = to;
                y = ny;
                moved = true;
            }
        }
        return moved;
    }

    // The label's bar, its words' top at px y, 4·ts clear of the bar of every other label that shares its width.
    bool ClearOfLabels(Callout c, float y)
    {
        var top = BarTop(y);
        foreach (var o in callouts)
        {
            if (o == c || !Shares(c, o)) continue;
            var other = BarTop(Mathf.Round(o.LabelY * k));
            if (other < top + BarHeight + 4f * ts - .01f && top < other + BarHeight + 4f * ts - .01f) return false;
        }
        return true;
    }

    // The first drawn part the label's bar meets, its words' top at px y, or comes within 4·ts of above or below: in whole px
    // as drawn, sharing some of the bar's width.
    bool PartAt(Callout c, float y, out Rect part)
    {
        var top = BarTop(y);
        var foot = top + BarHeight;
        var x0 = c.Hit.x * k;
        var x1 = c.Hit.xMax * k;
        foreach (var r in DrawnParts())
        {
            part = r;
            if (x1 > part.xMin && x0 < part.xMax && foot + 4f * ts > part.yMin + .01f && top - 4f * ts < part.yMax - .01f) return true;
        }
        part = default;
        return false;
    }

    // What a label and a leader stay off on touch, in whole px as drawn: the pad's controls and the keycaps (the d-pad's, the
    // keyboard's keys), the mouse's buttons and body; never a decoration (the pad's body and stick wells, a 25 % keyline under it
    // all) or the wheel's ring.
    IEnumerable<Rect> DrawnParts()
    {
        foreach (var v in keys) yield return Snap(v.Home, v.Axis);
        foreach (var m in mouse) if (m.Path != "ring") yield return Whole(m.Rect);
        foreach (var part in padParts) if (!part.Decoration) yield return Snap(part.Home, part.Axis);
    }

    // A rect of map units in whole px, each edge rounded (as PlaceUnits draws it).
    Rect Whole(Rect r) => Rect.MinMaxRect(Mathf.Round(r.x * k), Mathf.Round(r.y * k), Mathf.Round(r.xMax * k), Mathf.Round(r.yMax * k));

    /// <summary>Touch: a target's control in whole px as drawn (its keycap, mouse part or pad control), with the well round it for
    /// a stick (<paramref name="ring"/>: a bend keeps outside it) and its corners' <paramref name="radius"/> in px (a keycap's none,
    /// a mouse part's taken as round); false for none.</summary>
    bool DrawnAt(string path, out Rect drawn, out Rect ring, out float radius)
    {
        foreach (var v in keys) if (FrontRoomsInput.Normalise(v.Def.Path) == path) { drawn = ring = Snap(v.Home, v.Axis); radius = 0f; return true; }
        foreach (var m in mouse)
            if (m.Path != "ring" && FrontRoomsInput.Normalise(m.Path) == path) { drawn = ring = Whole(m.Rect); radius = Mathf.Min(drawn.width, drawn.height) * .5f; return true; }
        foreach (var part in padParts)
        {
            if (part.Decoration || !part.Has(path)) continue;
            drawn = ring = Snap(part.Home, part.Axis);
            radius = part.Radius * k;
            foreach (var d in padParts)
            {
                if (!d.Decoration || !d.Home.Contains(part.Home.center) || d.Home.width * d.Home.height >= 4f * part.Home.width * part.Home.height) continue;
                var well = Snap(d.Home, d.Axis);
                ring = Rect.MinMaxRect(Mathf.Min(ring.xMin, well.xMin), Mathf.Min(ring.yMin, well.yMin), Mathf.Max(ring.xMax, well.xMax), Mathf.Max(ring.yMax, well.yMax));
            }
            return true;
        }
        drawn = ring = default;
        radius = 0f;
        return false;
    }

    // Touch: the row (px) of a target's control as drawn that a leader at map units y meets, where its label's caps sit (Declutter):
    // its middle row, and as far off it as y is off the control's own middle row (SPRINT over MOVE on the left stick); else the row
    // of map units y.
    float PartRow(string target, float y)
    {
        var path = FrontRoomsInput.Normalise(target);
        if (!DrawnAt(path, out var r, out _, out _)) return Mathf.Round(y * k);
        return r.y + Mathf.Floor((r.height - 1f) * .5f) + Mathf.Round((y - Mathf.Floor(TargetRect(path).center.y)) * k);
    }

    /// <summary>Touch: how far inside its drawn rect (whole px, corners of <paramref name="radius"/> px) a control's edge stands on
    /// px row <paramref name="y"/>, at the row's middle: 0 where the edge runs straight, MaxValue on a row outside it.</summary>
    static float EdgeInset(Rect part, float radius, float y)
    {
        var t = Mathf.Min(y + .5f - part.yMin, part.yMax - (y + .5f));
        if (t <= 0f) return float.MaxValue;
        var r = Mathf.Min(radius, Mathf.Min(part.width, part.height) * .5f);
        if (t >= r) return 0f;
        var d = r - t;
        return r - Mathf.Sqrt(r * r - d * d);
    }

    /// <summary>
    /// Touch (ts < 1, 平面视觉 VL498 and 11-04: a legend fits its part at any scale, and one under a 5 pt cap height is not drawn):
    /// the legends keep one size across the board, as the desktop's Plex Mono 13 do, never more than a drawn one's cap holds: the
    /// largest whole size, at most 13, at which each legend shown fits its cap as drawn (LegendFit). A legend whose cap cannot hold a
    /// legible size drops out and binds no other (the shoulders' 23-unit pills go first: 8 pt at the phone's k ≈ .35, out below
    /// k ≈ .32). A PlayStation pad's ✕ ○ □ △ are its face buttons' legends: drawn at the same size (PlacePad; the ✕ stands .69 of
    /// its box, as the caps .698 em), in the same fit, dropping out the same way (11-04 fix1: drawn with the drawing, 13 units, at
    /// the phone's k ≈ .35 the ✕ stood 3.5 pt). Again at each scale, and whenever the pad's names change.
    /// </summary>
    void FitLegends()
    {
        var size = 13;
        foreach (var v in keys)
            if (v.Legend != null) { var fit = LegendFit(v.Legend.text, Snap(v.Home, v.Axis), 0f); if (Legible(fit)) size = Mathf.Min(size, fit); }
        foreach (var part in padParts)
        {
            if (part.Legend != null && LegendShown(part)) { var fit = LegendFit(part.Legend.text, Snap(part.Home, part.Axis), part.Radius); if (Legible(fit)) size = Mathf.Min(size, fit); }
            if (part.Glyph != null && legendsPlayStation) { var fit = GlyphFit(Snap(part.Home, part.Axis)); if (Legible(fit)) size = Mathf.Min(size, fit); }
        }
        // VL582 (平面视觉 12-11): a CJK board keeps the language's token floor in its own gothic (CjkLegendFloor), whatever the
        // fit; a cap that cannot hold it drops out, as one under a legible size does.
        var floor = CjkLegendFloor;
        size = Mathf.Max(size, floor);
        legendSize = size;
        foreach (var v in keys)
        {
            if (v.Legend == null) continue;
            v.Legend.fontSize = size;
            v.Legend.enabled = Holds(LegendFit(v.Legend.text, Snap(v.Home, v.Axis), 0f, size), size, floor);
        }
        foreach (var part in padParts)
        {
            if (part.Legend != null)
            {
                part.Legend.fontSize = size;
                part.Legend.enabled = LegendShown(part) && Holds(LegendFit(part.Legend.text, Snap(part.Home, part.Axis), part.Radius, size), size, floor);
            }
            if (part.Glyph != null) part.Glyph.enabled = legendsPlayStation && Legible(GlyphFit(Snap(part.Home, part.Axis)));
        }
    }

    // Touch: the legends' one size (FitLegends), a PlayStation pad's marks' too (PlacePad).
    int legendSize = 13;

    // The least legend (平面视觉 11-04): a cap height under 5 pt (15 px at @3, 10 at @2), rounded down, is not drawn. Plex Mono's
    // caps are .698 em, so 8 pt is the least size drawn (7 pt's caps are 4.9 pt); a PlayStation mark's ✕ (9 of its 13 units) is
    // as tall to within .006 em, so the same size holds for the marks.
    const float LegendCaps = 5f, PlexCaps = .698f;
    static bool Legible(int size) => size * PlexCaps >= LegendCaps;

    // A PlayStation mark's farthest ink from its middle, in its box's size: the triangle's lower corners, with the half-unit stroke
    // and the anti-aliased edge (GlyphMask: 7.07 of 13 units).
    const float GlyphReach = 7.07f / 13f;

    /// <summary>The largest whole size, at most 13, at which a PlayStation mark drawn about the middle of the button at
    /// <paramref name="px"/> (whole px; half a px off it where their sizes' parities differ) keeps 1 px inside its edge (a keyline
    /// lies in that px); 0 when none does.</summary>
    static int GlyphFit(Rect px)
    {
        var room = Mathf.Min(px.width, px.height) * .5f - 1f;
        for (var size = 13; size > 0; size--)
        {
            var off = (Mathf.RoundToInt(px.width) - size) % 2 != 0 || (Mathf.RoundToInt(px.height) - size) % 2 != 0 ? .5f : 0f;
            if (size * GlyphReach + off <= room) return size;
        }
        return 0;
    }

    /// <summary>The largest whole size, at most 13, at which a Plex Mono legend's glyph box (0.6 em a character, its advance; 0.71 em
    /// tall, the caps' 0.698 and the round letters' and arrows' 0.012 overshoot) sits centred in the cap drawn at <paramref name="px"/>
    /// (whole px, with corners of <paramref name="radius"/> map units) 1 px inside its edge and clear of its rounded corners (a
    /// keyline lies in that px); 0 when none does. Rounded down: never a size that would not fit.</summary>
    // VL582: the CJK token floor (LANGUAGE_MARKS.md: 14 px on the desktop at 1080p, 13 pt on a tablet, 12 pt on a phone); 0 outside
    // CJK, whose language swaps Plex Mono for its own gothic (Noto Sans Regular).
    static int CjkLegendFloor => FrontRoomsLanguage.Current == null || FrontRoomsLanguage.Current.MetaFace == null ? 0
        : !FrontRoomsHandheld.Active ? 14 : FrontRoomsHandheld.IsTablet ? 13 : 12;

    // A legend is drawn when its cap holds a legible size, and on a CJK board the board's size itself.
    static bool Holds(int fit, int size, int floor) => Legible(fit) && (floor == 0 || fit >= size);

    // A legend's width in ems: Plex Mono's .6 a character; a CJK, kana or Hangul character, in the language's gothic, a whole em.
    static float Ems(string text)
    {
        var ems = 0f;
        foreach (var c in text) ems += c >= '\u1100' ? 1f : .6f;
        return ems;
    }

    int LegendFit(string text, Rect px, float radius, int max = 13)
    {
        var w = px.width - 2f;
        var h = px.height - 2f;
        var r = Mathf.Clamp(radius * k - 1f, 0f, Mathf.Max(0f, Mathf.Min(w, h) * .5f));
        var ems = Ems(text);
        for (var size = max; size > 0; size--)
        {
            // Half the glyph box, and how far it reaches into a corner's square.
            var bw = ems * size * .5f;
            var bh = .71f * size * .5f;
            var ex = bw - (w * .5f - r);
            var ey = bh - (h * .5f - r);
            if (bw <= w * .5f && bh <= h * .5f && (ex <= 0f || ey <= 0f || ex * ex + ey * ey <= r * r)) return size;
        }
        return 0;
    }

    static bool Has(Callout c, string path)
    {
        foreach (var b in c.Binds) if (FrontRoomsInput.Normalise(FrontRoomsInput.PathOf(b)) == FrontRoomsInput.Normalise(path)) return true;
        return false;
    }

    static bool Changed(Callout c)
    {
        foreach (var b in c.Binds) if (!FrontRoomsInput.IsDefault(b)) return true;
        return false;
    }

    /// <summary>The control paths an action shows now: its bound keys, then its fixed ones.</summary>
    static List<string> PathsOf(Callout c)
    {
        var list = new List<string>();
        foreach (var b in c.Binds) list.Add(FrontRoomsInput.PathOf(b));
        list.AddRange(c.Fixed);
        return list;
    }

    static string LeaderTarget(Callout c) => FrontRoomsInput.Normalise(c.Binds.Length > 0 ? FrontRoomsInput.PathOf(c.Binds[0]) : c.Fixed.Length > 0 ? c.DefaultTarget : "");

    /// <summary>Per frame while the page is open: the tweens. Nothing in it allocates (option B, spec 6.4): its strings, sets and
    /// shapes are made when the state changes (Refresh, LayoutStates).</summary>
    public void Animate()
    {
        if (!root.gameObject.activeInHierarchy) return;
        if (Closing && fade.Done) { Closing = false; root.gameObject.SetActive(false); return; }
        group.alpha = fade.Current;
        UpdateReveal();
        var now = FrontRoomsTouchMotion.Now;
        foreach (var v in keys)
        {
            var inUse = bound.Contains(v.Norm) || v.Chosen.Current > .001f;
            var chosen = v.Chosen.Current;
            // A key in use shows its keyline until its fill has come in.
            var fillAlpha = (inUse ? 1f : 0f) * fillsIn;
            var fill = Color.Lerp(paper, accent, chosen);
            v.Fill.color = new Color(fill.r, fill.g, fill.b, fillAlpha);
            var edge = new Color(paper.r, paper.g, paper.b, (inUse ? 1f - fillsIn : 1f) * .25f * keysIn);
            foreach (var e in v.Edges) e.color = edge;
            if (v.Legend != null) v.Legend.color = WordOn(fillAlpha);
            PlaceKey(v, v.Home, v.Pop.Current);
        }
        foreach (var m in mouse)
        {
            if (m.Path == "ring") { m.Image.color = new Color(ink.r, ink.g, ink.b, keysIn); continue; }
            var inUse = bound.Contains(m.Norm) || m.Norm == MouseLookPath;
            var c = Color.Lerp(paper, accent, m.Chosen.Current);
            var alpha = m.Outline ? (inUse ? .5f : .25f) : inUse ? Mathf.Lerp(.25f, 1f, fillsIn) : .25f;
            if (m.Chosen.Current > .5f) alpha = 1f;
            m.Image.color = new Color(c.r, c.g, c.b, alpha * keysIn);
        }
        if (padBoard) AnimatePads();
        // Option B: while the map listens or asks the chosen label is the socket over the dim, and an asked owner its frame
        // (AnimateStates); their own bar, words and dot fade out under them, as the socket fades in.
        var cap = captureIn.Current;
        var ask = askIn.Current;
        var owner = AskedOwner;
        foreach (var c in callouts)
        {
            // The label fades in as one (bar, word, note, padlock, changed dot); on its bar the type is ink. A fixed action is
            // never a stop (spec 1.3): its words and the padlock that says why read at 55 %.
            var hot = c.Bar.Current;
            var type = Color.Lerp(paper, ink, hot);
            var seen = (1f - c.Covered.Current) * calloutsIn;
            var under = (c == Chosen ? 1f - cap : 1f) * (c == owner ? 1f - ask : 1f) * seen;
            // Under the dim it is as bright as the rest: quieted twice, its words all but went while its leader and its control stayed.
            var quiet = c.IsFixed ? Mathf.Lerp(FixedStrength, 1f, cap) : 1f;
            c.Under.color = new Color(accent.r, accent.g, accent.b, hot * under);
            // A change's glyphs stand in its note's place for 2 s (4.2); under the dim they go and the note is back (a walk key
            // swapped while MOVE goes on to its next one).
            var note = (ChangeShowing(c) ? cap : 1f) * Mathf.Lerp(.8f, 1f, hot) * quiet;
            c.NoteText.color = new Color(type.r, type.g, type.b, note * under);
            c.ActionText.color = new Color(type.r, type.g, type.b, quiet * under);
            foreach (var l in c.Lock) l.color = new Color(type.r, type.g, type.b, quiet * seen);
            c.Dot.color = new Color(type.r, type.g, type.b, c.IsChanged ? under : 0f);
            DrawLeader(c);
        }
        // A flash (FIXED, CONNECT A CONTROLLER, X IS FIXED) is drawn while it lasts, in any state, and cleared once; a change's
        // glyphs give the note back after 2 s. Each lays its label out once when it ends, never every frame.
        if (message != null && now >= messageUntil) { message = null; Relayout(); }
        if (changeUntil > 0f && now >= changeUntil) { changeUntil = 0f; Relayout(); }
        // The bar the cursor left has faded: its label rests again.
        if (leaving != null && leaving.Bar.Current <= .001f) { leaving = null; Relayout(); }
        AnimateStates(now, cap, ask);
    }

    // ------------------------------------------------------------- capture (remapping)

    /// <summary>Enter on the chosen action: start listening for its new key; false (and a FIXED note) for a fixed one, and on
    /// the CONTROLLER page with no pad (CONNECT A CONTROLLER: only a pad's buttons are captured there).</summary>
    public bool BeginCapture()
    {
        if (Chosen.IsFixed) { Flash(FrontRoomsLanguage.T("FIXED")); return false; }
        if (padBoard && Gamepad.current == null) { Flash(FrontRoomsLanguage.T(BrowserPads ? "PRESS A BUTTON" : "CONNECT A CONTROLLER")); return false; }
        State = CaptureState.Listening;
        beganFrame = Time.frameCount;
        step = 0;
        armed = false;
        message = null;
        listenStarted = FrontRoomsTouchMotion.Now;
        // A change still showing its glyphs gives its note back: the socket is the one thing that speaks now.
        ClearChanges();
        peekUntil = -100f;
        FrontRoomsInput.SuspendGameplay = true;
        Refresh();
        return true;
    }

    public void CancelCapture()
    {
        if (State == CaptureState.Idle) return;
        message = null;
        State = CaptureState.Idle;
        FrontRoomsInput.SuspendGameplay = false;
        Refresh();
    }

    void Flash(string text)
    {
        message = text;
        messageUntil = FrontRoomsTouchMotion.Now + 1.4f;
        Relayout();
    }

    // The labels laid out again where their words changed with no binding or state behind it (a flash, a change's glyphs
    // ending) or the page's room did, and the states drawn from them: Hit, the label at rest, stays, so nothing else moves.
    void Relayout()
    {
        foreach (var c in callouts) LayoutLabel(c);
        LayoutStates();
    }

    /// <summary>
    /// One frame of listening (the page calls it instead of its own keys): Esc cancels; a key or mouse button (on the
    /// CONTROLLER page a pad button) is checked and bound, or (taken by another action) asked about: Enter, Space or a pad's
    /// confirm swaps, Esc, a pad's MENU or its back cancels, and a click does what the answer under it says (SWAP, CANCEL, the
    /// CANCEL line; anywhere else it answers nothing: before option B drew them any click swapped). A pad's MENU (never bound)
    /// cancels on both pages, B too on the keyboard page, where no pad button binds; these cancel at once, also before
    /// listening starts. Listening starts only once the
    /// key, click or button that opened it is released (research: never capture the opening press; on the keyboard page only
    /// a pad's A counts). The pad unplugged while the CONTROLLER page listens or asks ends it.
    /// </summary>
    public void UpdateCapture()
    {
        if (State == CaptureState.Idle) return;
        var kb = Keyboard.current;
        var ms = Mouse.current;
        var gp = Gamepad.current;
        // The pad was unplugged while the pad page listened or asked: clicks are ignored while capturing and no pad button
        // can answer, so the capture ends and says why (2026-10-31).
        if (padBoard && gp == null) { CancelCapture(); Flash(FrontRoomsLanguage.T("CONNECT A CONTROLLER")); return; }
        // Esc or a pad's MENU (never bound) cancels; so does B while asking, and on the keyboard page, where no pad button binds.
        // Before the opening press is released too (2026-10-31): none of them can be that press (Esc and MENU go to the sheet's
        // ConsumeEscape, B closes an idle page), and a pad held down must never leave Esc unheard.
        var padBack = gp != null && FrontRoomsInput.PadControl(gp, FrontRoomsInput.BackButton).wasPressedThisFrame && (!padBoard || State == CaptureState.Asking);
        if ((kb != null && kb.escapeKey.wasPressedThisFrame) || (gp != null && gp.startButton.wasPressedThisFrame) || padBack) { CancelCapture(); return; }
        // A click on an answer counts too while something is still held (a pad resting on a trigger); the click that opened this is none.
        if (ms != null && ms.leftButton.wasPressedThisFrame && beganFrame != Time.frameCount && PointerAnswer(MousePoint(ms))) return;
        if (!armed)
        {
            // The pad page waits for every pad button; the keyboard page only for the pad's A that may have opened it, so a pad
            // resting on a trigger never keeps the keys from being heard (2026-10-31).
            var padDown = padBoard ? FrontRoomsInput.PadButtonHeld(gp) : gp != null && FrontRoomsInput.PadControl(gp, FrontRoomsInput.ConfirmButton).isPressed;
            var held = (kb != null && kb.anyKey.isPressed) || (ms != null && (ms.leftButton.isPressed || ms.rightButton.isPressed || ms.middleButton.isPressed)) || padDown;
            if (!held) armed = true;
            return;
        }
        if (State == CaptureState.Asking)
        {
            var yes = (kb != null && (kb.enterKey.wasPressedThisFrame || kb.numpadEnterKey.wasPressedThisFrame || kb.spaceKey.wasPressedThisFrame))
                || (gp != null && FrontRoomsInput.PadControl(gp, FrontRoomsInput.ConfirmButton).wasPressedThisFrame);
            if (yes) { Commit(true); }
            return;
        }
        var path = padBoard ? FrontRoomsInput.PressedPadPath(gp) : FrontRoomsInput.PressedKeyPath(kb, ms);
        if (path == null) return;
        var b = Chosen.Binds[step];
        var check = FrontRoomsInput.CheckBind(b, path, out var owner, out var lockedName);
        switch (check)
        {
            case BindCheck.Reserved: Flash(FrontRoomsLanguage.F("{0} IS FIXED", FrontRoomsInput.KeyName(path))); return;
            case BindCheck.Locked: Flash(FrontRoomsLanguage.F("{0} IS {1}'S", FrontRoomsInput.KeyName(path)).Replace("{1}", FrontRoomsLanguage.T(lockedName))); return;
            case BindCheck.Taken:
            {
                // A swap would hand this action's key to the owner, and a locked key (ZOOM's LEFT CLICK, the pad PHONE's VIEW)
                // may not go to it (2026-10-31): no question; the flash says whose key it is, and nothing changes.
                var mine = FrontRoomsInput.PathOf(b);
                if (FrontRoomsInput.CheckBind(owner, mine, out _, out var holder) == BindCheck.Locked)
                {
                    Flash(FrontRoomsLanguage.F("{0} IS {1}'S", FrontRoomsInput.KeyName(mine)).Replace("{1}", FrontRoomsLanguage.T(holder)));
                    return;
                }
                // The question replaces a flash still showing.
                message = null;
                askOwner = owner; askPath = path;
                State = CaptureState.Asking;
                listenStarted = FrontRoomsTouchMotion.Now;
                Refresh();
                return;
            }
            case BindCheck.Same: Advance(); return;
            default: askPath = path; Commit(false); return;
        }
    }

    void Commit(bool swap)
    {
        var b = Chosen.Binds[step];
        var was = FrontRoomsInput.PathOf(b);
        var owner = swap ? AskedOwner : null;
        if (swap) FrontRoomsInput.SwapInto(b, askPath); else FrontRoomsInput.Assign(b, askPath);
        // Option B (4.2): for 2 s the changed label shows its change in its note's place, [old] -> [new]; a swap's owner its own.
        ShowChange(Chosen, was, askPath);
        if (owner != null) ShowChange(owner, askPath, FrontRoomsInput.PathOf(askOwner));
        // D1: the new key settles (a 0.92 → 1 pop) and its leader is drawn again; a swapped key does the same.
        Settle(askPath);
        if (swap) Settle(FrontRoomsInput.PathOf(askOwner));
        Advance();
    }

    void Settle(string path)
    {
        if (Reduced) return;
        var p = FrontRoomsInput.Normalise(path);
        foreach (var v in keys) if (FrontRoomsInput.Normalise(v.Def.Path) == p) v.Pop.Restart(.92f, 1f, .1f, Ease.OutBack);
        foreach (var part in padParts) if (!part.Decoration && part.Has(p)) part.Pop.Restart(.92f, 1f, .1f, Ease.OutBack);
    }

    void Advance()
    {
        step++;
        State = CaptureState.Listening;
        message = null;
        if (step >= Chosen.Binds.Length) { State = CaptureState.Idle; FrontRoomsInput.SuspendGameplay = false; step = 0; }
        else { armed = false; listenStarted = FrontRoomsTouchMotion.Now; }
        Refresh();
    }

    /// <summary>Backspace: the chosen action's keys back to their defaults (a key another action holds now is swapped back).</summary>
    public bool ResetChosen()
    {
        if (Chosen.IsFixed || !Changed(Chosen)) return false;
        foreach (var b in Chosen.Binds) { FrontRoomsInput.ResetBind(b); Settle(FrontRoomsInput.PathOf(b)); }
        ClearChanges();
        Refresh();
        return true;
    }

    // No label shows a change any more: a reset within its 2 s would leave [old] -> [new] standing over a binding gone back.
    void ClearChanges()
    {
        changeUntil = 0f;
        foreach (var c in callouts) c.ChangedAt = -100f;
    }

    // ------------------------------------------------------------- the detail column

    public string Title => FrontRoomsLanguage.T(Chosen.Action);

    public string Body
    {
        get
        {
            if (padBoard) return PadBody();
            var c = Chosen;
            if (State == CaptureState.Asking)
                return FrontRoomsLanguage.F("{0} is {1}'s key. Swap them? {2} takes {0} and {1} takes {3}.", FrontRoomsInput.KeyName(askPath))
                    .Replace("{1}", FrontRoomsLanguage.T(ActionOf(askOwner))).Replace("{2}", FrontRoomsLanguage.T(ActionOf(c.Binds[step])))
                    .Replace("{3}", FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(c.Binds[step])));
            if (State == CaptureState.Listening)
                return c.Binds.Length > 1
                    ? FrontRoomsLanguage.F(step == 0 ? "Press the key for {0}, then LEFT, BACK and RIGHT. Esc stops; the keys already set stay." : "Press the key for {0}. Esc stops; the keys already set stay.", PartWord(c.Binds[step]))
                    : FrontRoomsLanguage.F("Press the key or mouse button you want for {0}. Esc cancels; it keeps {1}.", FrontRoomsLanguage.T(c.Action)).Replace("{1}", FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(c.Binds[0])));
            return FrontRoomsLanguage.T(GaitExplain(c) ?? c.Explain);
        }
    }

    // SPRINT and SLOW as their CONTROLS rows set them (HOLD or TOGGLE, 2026-12-11), on both boards.
    public static string SprintNote => FrontRoomsLanguage.T(FrontRoomsSettings.SprintToggle ? "TOGGLE · FORWARD ONLY" : "HOLD · FORWARD ONLY");
    /// <summary>PHONE's note on both boards, as RAISE PHONE sets it (its own notes: STAYS UP, IF HELD).</summary>
    public static string PhoneNote => FrontRoomsLanguage.T(FrontRoomsSettings.PhoneHoldToRaise ? "HOLD · UP IF HELD" : "TOGGLE · STAYS UP");
    public static string SlowNote => FrontRoomsLanguage.T(FrontRooms3DGame.BodyDoorsActive
        ? (FrontRoomsSettings.SlowToggle ? "TOGGLE · QUIET STEPS" : "HOLD · QUIET STEPS")
        : (FrontRoomsSettings.SlowToggle ? "TOGGLE · UNHEARD" : "HOLD · UNHEARD"));

    /// <summary>TOGGLE's sentence for SPRINT or SLOW in place of HOLD's (null: the callout's own). On the pad the callout's own is
    /// the stick's click (2026-12-20); SPRINT moved to a button reads as the keyboard's, HOLD or TOGGLE.</summary>
    string GaitExplain(Callout c)
    {
        if (c.Action == "SPRINT" && padBoard && StickSprint) return null;
        if (c.Action == "SPRINT" && FrontRoomsSettings.SprintToggle)
            return "Press it to run, forward only, and again to walk; stopping walks too. Running is loud: it carries further than a walk.";
        if (c.Action == "SPRINT" && padBoard) return "Hold it to run, forward only. Running is loud: it carries further than a walk.";
        if (c.Action == "SLOW" && FrontRoomsSettings.SlowToggle)
            return padBoard
                ? "Press it to walk slowly at any tilt, and again to walk; a run ends it too. Slow steps are not heard; a normal walk is. A door still makes a sound."
                : "Press it to walk slowly, and again to walk; a run ends it too. Slow steps are not heard; a normal walk is. A door still makes a sound.";
        return null;
    }

    /// <summary>A row of the detail column's monospaced table: the label through the table, the value's column kept (a CJK
    /// label by its measured width, 2026-10-31).</summary>
    static string Row(string label) => FrontRoomsLanguage.MetaColumn(FrontRoomsLanguage.T(label));

    // The detail column's key words for the device in use (a pad's buttons while one is in use, 2026-10-31).
    // The menus' own buttons (D6: a Nintendo pad confirms on its A, east, and goes back on its B, south).
    static string ConfirmName => FrontRoomsInput.PadInUse ? FrontRoomsInput.PadName(FrontRoomsInput.ConfirmButton) : FrontRoomsLanguage.T("ENTER");
    static string CancelName => FrontRoomsInput.PadInUse ? FrontRoomsInput.PadName(FrontRoomsInput.BackButton) : FrontRoomsLanguage.T("ESC");
    static string ResetName => FrontRoomsInput.PadInUse ? FrontRoomsInput.PadName(FrontRoomsInput.ResetButton) : FrontRoomsLanguage.T("BACKSPACE");
    static string Col(string control) => FrontRoomsLanguage.MetaColumn(control);

    public string Meta
    {
        get
        {
            if (padBoard) return PadMeta();
            var c = Chosen;
            if (State == CaptureState.Asking) return Col(ConfirmName) + FrontRoomsLanguage.T("SWAP") + "\n" + Col(CancelName) + FrontRoomsLanguage.T("CANCEL");
            if (State == CaptureState.Listening) return Row("NOW") + FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(c.Binds[step]));
            if (c.IsFixed) return Row("FIXED") + FrontRoomsLanguage.T(c.FixedNote);
            var now = new List<string>();
            var defaults = new List<string>();
            foreach (var b in c.Binds) { now.Add(FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(b))); defaults.Add(FrontRoomsInput.KeyName(FrontRoomsInput.DefaultPathOf(b))); }
            var meta = Row(c.Binds.Length > 1 ? "KEYS" : "KEY") + string.Join(" ", now.ToArray());
            if (c.Action == "SPRINT") meta += "\n" + Row("ALSO") + FrontRoomsLanguage.F("RIGHT {0} (LOCKED)", FrontRoomsInput.KeyName(FrontRoomsInput.SprintLockPath));
            if (c.Action == "SLOW") meta += "\n" + Row("ALSO") + FrontRoomsLanguage.T("RIGHT SHIFT (LOCKED)");
            if (c.Action == "MOVE") meta += "\n" + Row("ALSO") + FrontRoomsLanguage.T("THE ARROW KEYS (LOCKED)");
            if (c.Action == "ZOOM") meta += "\n" + Row("ALSO") + FrontRoomsLanguage.F("{0} (LOCKED)", FrontRoomsInput.KeyName(LeftClick));
            if (c.Action == "USE") meta += "\n" + Row("IN A CLOSE-UP") + FrontRoomsLanguage.F("{0} OR ESC BACK", FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(Bind.Use)) + ", " + FrontRoomsInput.KeyName(FrontRoomsInput.StepBackPath));
            meta += Changed(c) ? "\n" + Row("DEFAULT") + string.Join(" ", defaults.ToArray()) + "\n" + Col(ResetName) + FrontRoomsLanguage.T("BACK TO DEFAULT") : "\n" + Col(ConfirmName) + FrontRoomsLanguage.T("CHANGE");
            return meta;
        }
    }

    // ------------------------------------------------------------- choosing

    /// <summary>← →: the next action left to right, by the key or button each one names (Red: "从左往右"), stopping at the ends.</summary>
    public void Step(int direction)
    {
        // Option B (spec 1.3): a fixed action is not a stop; the cursor steps over it to the next action a player can change.
        var order = new List<int>();
        for (var i = 0; i < callouts.Count; i++) if (!callouts[i].IsFixed || i == Focus) order.Add(i);
        order.Sort((a, b) =>
        {
            var by = TargetRect(LeaderTarget(callouts[a])).center.x.CompareTo(TargetRect(LeaderTarget(callouts[b])).center.x);
            return by != 0 ? by : a.CompareTo(b);
        });
        var at = order.IndexOf(Focus) + direction;
        while (at >= 0 && at < order.Count && callouts[order[at]].IsFixed) at += direction;
        if (at >= 0 && at < order.Count) SetFocus(order[at], false);
    }

    /// <summary>Arrows, W A S D: the nearest action that way (reading the labels as points on the map); a fixed one is no stop.</summary>
    public void Navigate(Vector2 direction)
    {
        var here = NavPoint(Chosen);
        var best = -1;
        var bestCost = float.MaxValue;
        for (var i = 0; i < callouts.Count; i++)
        {
            if (i == Focus || callouts[i].IsFixed) continue;
            var d = NavPoint(callouts[i]) - here;
            var along = Vector2.Dot(d, direction);
            if (along <= 1f) continue;
            var across = Mathf.Abs(d.x * direction.y - d.y * direction.x);
            var cost = along + 2f * across;
            if (cost < bestCost) { bestCost = cost; best = i; }
        }
        if (best >= 0) SetFocus(best, false);
    }

    // A label as a point for choosing: its centre; on the pad board the edge its column hangs from (left texts end at x 308,
    // right ones start at 868), so ← and → cross to the other column instead of to a narrower note in the same one (2026-10-31).
    Vector2 NavPoint(Callout c) => padBoard ? new Vector2(c.LabelX, c.Hit.center.y) : c.Hit.center;

    /// <summary>The action under a point of the map (its label, or one of its keys or buttons), or -1. A fixed action is never a
    /// stop (option B, spec 1.3): its label and its controls choose nothing, so hovering or clicking them leaves the choice where
    /// it is. The chosen label counts as drawn (its bar with what A does reaches past its rest).</summary>
    public int ActionAt(Vector2 mapPoint)
    {
        var px = mapPoint * k;
        if (!Chosen.IsFixed && Chosen.Shown.Contains(px)) return Focus;
        for (var i = 0; i < callouts.Count; i++) if (!callouts[i].IsFixed && callouts[i].Hit.Contains(mapPoint)) return i;
        string path = null;
        foreach (var v in keys) if (v.Home.Contains(mapPoint)) { path = v.Def.Path; break; }
        if (path == null) foreach (var m in mouse) if (m.Path != "ring" && m.Rect.Contains(mapPoint)) { path = m.Path; break; }
        // The pad board (2026-10-31): a part's paths in order, primary first, and the first action a player can change among them
        // (2026-12-20): the left stick is SPRINT's, whose click it is by default, since MOVE, its tilt, is fixed; the right stick
        // whatever R3 holds; VIEW is PHONE's.
        if (path == null && padBoard)
            foreach (var part in padParts)
            {
                if (part.Decoration || !part.Home.Contains(mapPoint)) continue;
                foreach (var n in part.Paths)
                    for (var i = 0; i < callouts.Count; i++)
                    {
                        if (callouts[i].IsFixed) continue;
                        foreach (var q in PathsOf(callouts[i]))
                            if (FrontRoomsInput.Normalise(q) == n) return i;
                    }
                return -1;
            }
        if (path == null) return -1;
        // A key: the first action a player can change that it serves (Space is START's and may be ZOOM's too).
        var p = FrontRoomsInput.Normalise(path);
        for (var i = 0; i < callouts.Count; i++)
        {
            if (callouts[i].IsFixed) continue;
            foreach (var q in PathsOf(callouts[i]))
                if (FrontRoomsInput.Normalise(q) == p) return i;
        }
        return -1;
    }

    /// <summary>While it listens or asks: a click or a tap at a point of the map (map units) on one of the answers drawn there, SWAP,
    /// CANCEL or the line under the socket. True when it answered; anywhere else nothing happens.</summary>
    public bool PointerAnswer(Vector2 mapPoint)
    {
        if (!Live) return false;
        var px = mapPoint * k;
        // A finger takes 10 pt round an answer (its chip is 23 pt tall), a pointer 2 px.
        var slop = ts < 1f ? 10f : 2f;
        var swap = State == CaptureState.Asking && Near(swapAt, px, slop);
        var cancel = Near(cancelAt, px, slop);
        // On the question's box but beside its answers: nothing, and nothing under it either.
        if (!swap && !cancel && !(State == CaptureState.Asking && Near(questionAt, px, 0f))) return false;
        answeredFrame = Time.frameCount;
        if (swap) Commit(true); else if (cancel) CancelCapture();
        return true;
    }

    static bool Near(Rect r, Vector2 p, float slop) =>
        r.width > 0f && p.x >= r.xMin - slop && p.x <= r.xMax + slop && p.y >= r.yMin - slop && p.y <= r.yMax + slop;

    // The pointer on the map, map units (top-left origin, y down); far off it where the map has no canvas.
    Vector2 MousePoint(Mouse ms)
    {
        var canvas = root.GetComponentInParent<Canvas>();
        if (canvas == null) return new Vector2(-1e6f, -1e6f);
        canvas = canvas.rootCanvas;
        var eye = canvas.renderMode == RenderMode.ScreenSpaceOverlay ? null : canvas.worldCamera;
        RectTransformUtility.ScreenPointToLocalPointInRectangle(root, ms.position.ReadValue(), eye, out var p);
        return new Vector2(p.x, -p.y) / Mathf.Max(.01f, k);
    }

    /// <summary>The phone, whose labels have no note line: a tap on a fixed action's label or control shows its note under the drawing
    /// for a moment (ChosenNote), and the choice stays. Nothing where the notes are drawn.</summary>
    public void PeekAt(Vector2 mapPoint)
    {
        if (showNotes || Live) return;
        foreach (var c in callouts)
        {
            if (!c.IsFixed || !(c.Hit.Contains(mapPoint) || HoldsPoint(c, mapPoint))) continue;
            // Made once here, not each frame the host reads it.
            peekNote = FrontRoomsLanguage.T(c.Action) + "  \u00B7  " + RestNote(c);
            peekUntil = FrontRoomsTouchMotion.Now + ChangeSeconds;
            return;
        }
        peekUntil = -100f;
    }

    // One of an action's own controls lies under a point of the map.
    bool HoldsPoint(Callout c, Vector2 mapPoint)
    {
        foreach (var path in PathsOf(c))
        {
            var n = FrontRoomsInput.Normalise(path);
            foreach (var v in keys) if (v.Norm == n && v.Home.Contains(mapPoint)) return true;
            foreach (var part in padParts) if (!part.Decoration && part.Has(n) && part.Home.Contains(mapPoint)) return true;
        }
        return false;
    }

    public bool FocusAt(Vector2 mapPoint)
    {
        if (Capturing) return false;
        var i = ActionAt(mapPoint);
        if (i < 0 || i == Focus) return false;
        SetFocus(i, false);
        return true;
    }

    // ------------------------------------------------------------- leaders

    void Route(Callout c, string target, bool animate)
    {
        c.RoutedTo = target;
        c.SegRects.Clear();
        // A key with its own slot's default: the drawn straight leader of that slot; on touch from wherever Declutter put its label
        // (LeaderTo).
        if (target == FrontRoomsInput.Normalise(c.Slot.DefaultTarget)) { if (ts < 1f) LeaderTo(c, target); else Seg(c, c.From, c.To); }
        else
        {
            var path = FindRoute(c, target) ?? Orthogonal(new List<Vector2> { c.From, Centre(target) });
            for (var i = 1; i < path.Count; i++) Seg(c, path[i - 1], path[i]);
        }
        c.Length = 0f;
        foreach (var r in c.SegRects) c.Length += Mathf.Max(r.width, r.height);
        while (c.Segs.Count < c.SegRects.Count) c.Segs.Add(Img(root, paper, .6f));
        // A new run goes on top of root: the states' layer stays over it (the dim covers every leader but the socket's).
        if (layer != null && c.Segs.Count > 0 && c.Segs[c.Segs.Count - 1].transform.GetSiblingIndex() > layer.GetSiblingIndex()) layer.SetAsLastSibling();
        for (var i = c.SegRects.Count; i < c.Segs.Count; i++) c.Segs[i].enabled = false;
        if (animate && !Reduced) c.Grow.Restart(0f, 1f, .16f, Ease.OutCubic);
        DrawLeader(c);
    }

    static void Seg(Callout c, Vector2 a, Vector2 b) =>
        c.SegRects.Add(new Rect(Mathf.Min(a.x, b.x), Mathf.Min(a.y, b.y), Mathf.Max(1f, Mathf.Abs(b.x - a.x)), Mathf.Max(1f, Mathf.Abs(b.y - a.y))));

    /// <summary>
    /// Touch (平面视觉 11-04: every leader starts at its own part and ends at its own label, re-routed after Declutter's pushes, and
    /// no label or its bar crosses another label's leader; 11-04 r0: on the phone USE's and LOOK's leaders stayed on their buttons'
    /// rows, so A's ended by BACK and the right stick's ran into USE's bar): a slot's leader in whole px, from its label end (From,
    /// the words' caps middle) to its control's edge, or to its middle column for one from above (SETTINGS to MENU). Level on the
    /// label's own row where the control's edge stands square to it there (within a px of the drawn rect's: a keycap's whole
    /// height, a button's middle; 11-04 fix1: ZOOM STEP, moved 2 px down, kept its leader on the d-pad's middle row, over its
    /// caps' middle); else on the control's middle row, within LeaderSlack of the label's; else bent near the control: out of it
    /// along its row, past its well, down (or up) to the label's row and across into the label, at the first column from the
    /// control out where no run meets another control, another label's bar or another leader, nor the bend or the stub its own bar.
    /// With no such column, the A* route (FindRoute), as a moved key's.
    /// </summary>
    void LeaderTo(Callout c, string target)
    {
        if (!DrawnAt(target, out var part, out var ring, out var radius)) { Seg(c, c.From, c.To); return; }
        var q = new Vector2(Mathf.Round(c.From.x * k), Mathf.Round(c.From.y * k));
        if (Mathf.Abs(c.From.x - c.To.x) < .01f)
        {
            var col = part.x + Mathf.Floor((part.width - 1f) * .5f);
            var edge = q.y < part.y ? part.y : part.yMax;
            AddRun(c, new Rect(col, Mathf.Min(q.y, edge), 1f, Mathf.Max(1f, Mathf.Abs(q.y - edge))));
            return;
        }
        var right = q.x > part.center.x;
        // The row it meets the control on: the middle one, or its own where two labels share a control (SPRINT's click and MOVE's
        // tilt on the left stick), and the control's edge there, in from the drawn rect's on a round cap.
        var row = PartRow(c.Slot.DefaultTarget, c.Slot.OwnTo.y);
        var edgeIn = Mathf.Min(EdgeInset(part, radius, row), Mathf.Max(0f, radius));
        var side = right ? part.xMax : part.x;
        var px = right ? side - Mathf.Round(edgeIn) : side + Mathf.Round(edgeIn);
        // On its own row the run reaches into the px the edge stands in, so it meets the control's ink.
        var inset = EdgeInset(part, radius, q.y);
        if (inset <= Mathf.Max(1f, edgeIn) && LevelRun(c, part, q, right ? side - Mathf.Round(inset) : side + Mathf.Round(inset), q.y)) return;
        if (Mathf.Abs(q.y - row) <= LeaderSlack && LevelRun(c, part, q, px, row)) return;
        var bar = new Rect(c.Hit.x * k, c.Hit.y * k, c.Hit.width * k, c.Hit.height * k);
        // The stub out of the control: as many px clear of it (and of a stick's well) before the bend, and the bend as many px
        // short of its own bar.
        var stub = Mathf.Max(3f, Mathf.Round(6f * ts));
        var first = right ? Mathf.Max(px, ring.xMax) + stub : Mathf.Min(px, ring.x) - 1f - stub;
        var last = right ? Mathf.Floor(bar.x) - 1f - stub : Mathf.Ceil(bar.xMax) + stub;
        for (var e = first; right ? e <= last : e >= last; e += right ? 1f : -1f)
        {
            var runs = Bent(q, px, row, e, right);
            if (!RunsClear(c, part, runs, true)) continue;
            foreach (var r in runs) AddRun(c, r);
            return;
        }
        var path = FindRoute(c, target) ?? Orthogonal(new List<Vector2> { c.From, Centre(target) });
        for (var i = 1; i < path.Count; i++) Seg(c, path[i - 1], path[i]);
    }

    // A level leader in whole px from the label end q to the control's edge at x, on row y: drawn when it runs clear (RunsClear).
    bool LevelRun(Callout c, Rect part, Vector2 q, float x, float y)
    {
        var run = new[] { new Rect(Mathf.Min(x, q.x), y, Mathf.Abs(q.x - x), 1f) };
        if (!RunsClear(c, part, run, false)) return false;
        AddRun(c, run[0]);
        return true;
    }

    /// <summary>An elbow in whole px from the label end <paramref name="q"/> to the control's edge <paramref name="px"/> on its
    /// <paramref name="row"/>, bent at column <paramref name="e"/>: the run from the label, the bend, the stub out of the control.
    /// Every px once (the line is drawn at .6: a px drawn twice would show as a dot), the corners included.</summary>
    static Rect[] Bent(Vector2 q, float px, float row, float e, bool right)
    {
        var down = q.y > row;
        if (right)
            return new[]
            {
                // The corner on the label's row is the run's (from e), the one on the control's row the bend's.
                new Rect(e, q.y, q.x - e, 1f),
                down ? new Rect(e, row, 1f, q.y - row) : new Rect(e, q.y + 1f, 1f, row - q.y),
                new Rect(px, row, e - px, 1f),
            };
        return new[]
        {
            // The corner on the label's row is the bend's, the one on the control's row the stub's (from e).
            new Rect(q.x, q.y, e - q.x, 1f),
            down ? new Rect(e, row + 1f, 1f, q.y - row) : new Rect(e, q.y, 1f, row - q.y),
            new Rect(e, row, px - e, 1f),
        };
    }

    // A run of whole px into the leader's segments, in map units as Seg's (DrawLeader draws it back at these px): a horizontal one
    // 1 px tall, a vertical one 1 px wide.
    void AddRun(Callout c, Rect px) =>
        c.SegRects.Add(px.width >= px.height ? new Rect(px.x / k, px.y / k, px.width / k, 1f) : new Rect(px.x / k, px.y / k, 1f, px.height / k));

    // True when no run (px) of a leader meets another control (a bend 2 px clear of it; its own control only where the last run
    // starts at its edge), another label's bar (1 px clear) or another leader (2 px clear), and, bent, its bend and stub keep out
    // of its own bar.
    bool RunsClear(Callout c, Rect own, Rect[] runs, bool bent)
    {
        for (var i = 0; i < runs.Length; i++)
        {
            var run = runs[i];
            var bend = bent && i == 1;
            foreach (var p in DrawnParts())
                if (!(i == runs.Length - 1 && p == own) && Meets(run, p, bend ? 2f : 0f)) return false;
            foreach (var o in callouts)
            {
                var bar = new Rect(o.Hit.x * k, o.Hit.y * k, o.Hit.width * k, o.Hit.height * k);
                if (o == c) { if (bent && i > 0 && Meets(run, bar, 1f)) return false; continue; }
                if (Meets(run, bar, 1f)) return false;
                foreach (var s in o.SegRects) if (Meets(run, Drawn(s), 2f)) return false;
            }
        }
        return true;
    }

    // Two px rects overlap, or come within clear px of each other.
    static bool Meets(Rect a, Rect b, float clear) =>
        a.xMin < b.xMax + clear && b.xMin - clear < a.xMax && a.yMin < b.yMax + clear && b.yMin - clear < a.yMax;

    // A leader segment in px as DrawLeader draws it at full length.
    Rect Drawn(Rect r)
    {
        var x = Mathf.Round(r.x * k);
        var y = Mathf.Round(r.y * k);
        return r.width > r.height ? new Rect(x, y, Mathf.Max(1f, Mathf.Round(r.xMax * k) - x), 1f) : new Rect(x, y, 1f, Mathf.Max(1f, Mathf.Round(r.yMax * k) - y));
    }

    // Touch: the pending leaders, level ones first, then by how far each label's row is from its control's (Refresh).
    void ByBend(List<Callout> pending, List<bool> grow)
    {
        var order = new List<int>();
        for (var i = 0; i < pending.Count; i++) order.Add(i);
        order.Sort((a, b) =>
        {
            var by = Bend(pending[a]).CompareTo(Bend(pending[b]));
            return by != 0 ? by : a.CompareTo(b);
        });
        var callout = new List<Callout>();
        var grows = new List<bool>();
        foreach (var i in order) { callout.Add(pending[i]); grows.Add(grow[i]); }
        pending.Clear(); pending.AddRange(callout);
        grow.Clear(); grow.AddRange(grows);
    }

    float Bend(Callout c)
    {
        // From above (SETTINGS to MENU): straight down, no bend.
        if (Mathf.Abs(c.Slot.OwnFrom.x - c.Slot.OwnTo.x) < .01f) return 0f;
        var y = Mathf.Round(c.From.y * k);
        // Level on its label's own row (LeaderTo): no bend.
        if (DrawnAt(FrontRoomsInput.Normalise(c.Slot.DefaultTarget), out var part, out _, out var radius) && EdgeInset(part, radius, y) <= 1f) return 0f;
        var gap = Mathf.Abs(y - PartRow(c.Slot.DefaultTarget, c.Slot.OwnTo.y));
        return gap <= LeaderSlack ? 0f : gap;
    }

    void DrawLeader(Callout c)
    {
        // Drawn from the label towards the key, as far as the grow tween has reached.
        var left = c.Length * c.Grow.Current;
        for (var i = 0; i < c.SegRects.Count; i++)
        {
            var r = c.SegRects[i];
            var len = Mathf.Max(r.width, r.height);
            var img = c.Segs[i];
            if (left <= 0f) { img.enabled = false; continue; }
            img.enabled = true;
            var hue = Color.Lerp(paper, accent, c.Bar.Current);
            img.color = new Color(hue.r, hue.g, hue.b, Mathf.Lerp(.6f, .9f, c.Bar.Current) * leadersIn * (1f - c.Covered.Current));
            var show = Mathf.Min(len, left);
            left -= len;
            var horizontal = r.width > r.height;
            var startsAtMin = SegmentStartsAtMin(c, i);
            var x = r.x; var y = r.y; var w = r.width; var h = r.height;
            if (horizontal) { w = Mathf.Max(1f, show); if (!startsAtMin) x = r.xMax - w; }
            else { h = Mathf.Max(1f, show); if (!startsAtMin) y = r.yMax - h; }
            // Whole px, and always 1 px wide across its run.
            var px = Mathf.Round(x * k);
            var py = Mathf.Round(y * k);
            Place(img.rectTransform, px, py, horizontal ? Mathf.Max(1f, Mathf.Round((x + w) * k) - px) : 1f, horizontal ? 1f : Mathf.Max(1f, Mathf.Round((y + h) * k) - py));
        }
    }

    // A segment grows from the end nearer the label: the previous segment's end (or the leader's start).
    static bool SegmentStartsAtMin(Callout c, int i)
    {
        var r = c.SegRects[i];
        var start = i == 0 ? c.From : PreviousEnd(c, i);
        return Mathf.Abs(start.x - r.xMin) + Mathf.Abs(start.y - r.yMin) <= Mathf.Abs(start.x - r.xMax) + Mathf.Abs(start.y - r.yMax);
    }

    static Vector2 PreviousEnd(Callout c, int i)
    {
        var p = c.SegRects[i - 1];
        var q = c.SegRects[i];
        // The shared corner of two orthogonal segments.
        var x = Mathf.Abs(p.xMin - q.xMin) < 1.5f || Mathf.Abs(p.xMin - q.xMax) < 1.5f ? p.xMin : p.xMax;
        var y = Mathf.Abs(p.yMin - q.yMin) < 1.5f || Mathf.Abs(p.yMin - q.yMax) < 1.5f ? p.yMin : p.yMax;
        return new Vector2(x, y);
    }

    Vector2 Centre(string path)
    {
        foreach (var v in keys) if (FrontRoomsInput.Normalise(v.Def.Path) == path) return v.Home.center;
        foreach (var m in mouse) if (FrontRoomsInput.Normalise(m.Path) == path) return m.Rect.center;
        foreach (var part in padParts) if (!part.Decoration && part.Has(path)) return part.Home.center;
        return new Vector2(Width * .5f, Height * .5f);
    }

    Rect TargetRect(string path)
    {
        foreach (var v in keys) if (FrontRoomsInput.Normalise(v.Def.Path) == path) return v.Home;
        foreach (var m in mouse) if (FrontRoomsInput.Normalise(m.Path) == path) return m.Rect;
        foreach (var part in padParts) if (!part.Decoration && part.Has(path)) return part.Home;
        return new Rect(Width * .5f, Height * .5f, 1f, 1f);
    }

    /// <summary>
    /// A leader for a key moved off its default: A* on a 2-unit grid from the leader's start to the key's edge, with every
    /// other keycap, the mouse, every label and every other leader as walls and a cost on each turn, so the line runs
    /// through the gutters and never crosses a key or another leader. Null when no way is found (the caller draws an L).
    /// </summary>
    List<Vector2> FindRoute(Callout c, string target)
    {
        const float Cell = 2f;
        var w = Mathf.CeilToInt(Width / Cell);
        var h = Mathf.CeilToInt(Height / Cell);
        var blocked = new bool[w * h];
        var goal = TargetRect(target);
        // A cell is a wall when its centre lies in the rect (plus pad). Keys with a 1-unit pad leave one cell in each 5-unit
        // gutter and row gap: its middle, so a routed line sits centred between keys like the straight ones.
        void Block(Rect r, float pad)
        {
            var x0 = Mathf.Max(0, Mathf.CeilToInt((r.xMin - pad - Cell * .5f) / Cell));
            var x1 = Mathf.Min(w - 1, Mathf.FloorToInt((r.xMax + pad - Cell * .5f) / Cell));
            var y0 = Mathf.Max(0, Mathf.CeilToInt((r.yMin - pad - Cell * .5f) / Cell));
            var y1 = Mathf.Min(h - 1, Mathf.FloorToInt((r.yMax + pad - Cell * .5f) / Cell));
            for (var y = y0; y <= y1; y++) for (var x = x0; x <= x1; x++) blocked[y * w + x] = true;
        }
        foreach (var v in keys) if (FrontRoomsInput.Normalise(v.Def.Path) != target) Block(v.Home, 1f);
        foreach (var m in mouse) if (m.Path != "ring" && FrontRoomsInput.Normalise(m.Path) != target) Block(m.Rect, 2f);
        foreach (var part in padParts) if (!part.Decoration && !part.Has(target)) Block(part.Home, 2f);
        foreach (var o in callouts) if (o != c) Block(o.Hit, 2f);
        // Other leaders are walls too, so two routed leaders never share a gutter and stay readable (a swap of E and R).
        foreach (var o in callouts) if (o != c) foreach (var r in o.SegRects) Block(r, 2f);
        var sx = Mathf.Clamp(Mathf.FloorToInt(c.From.x / Cell), 0, w - 1);
        var sy = Mathf.Clamp(Mathf.FloorToInt(c.From.y / Cell), 0, h - 1);
        // Goal cells: 1–4 units outside one of the target's edges, on its middle column or row (within a unit: the grid's
        // centres are odd, a 1.25-unit key's middle column even; the last stretch is moved onto it below).
        var colX = Mathf.Floor(goal.center.x);
        var rowY = Mathf.Floor(goal.center.y);
        bool IsGoal(int x, int y)
        {
            var px = x * Cell + Cell * .5f; var py = y * Cell + Cell * .5f;
            var dx = Mathf.Max(goal.xMin - px, 0f, px - goal.xMax);
            var dy = Mathf.Max(goal.yMin - py, 0f, py - goal.yMax);
            if (dx < .01f && dy >= 1f && dy <= 4f) return Mathf.Abs(px - colX) <= 1f;
            if (dy < .01f && dx >= 1f && dx <= 4f) return Mathf.Abs(py - rowY) <= 1f;
            return false;
        }
        var cost = new Dictionary<int, float>();
        var came = new Dictionary<int, int>();
        var open = new List<KeyValuePair<float, int>>();
        int State(int x, int y, int dir) => (y * w + x) * 4 + dir;
        void Push(float f, int s)
        {
            open.Add(new KeyValuePair<float, int>(f, s));
            var i = open.Count - 1;
            while (i > 0) { var p = (i - 1) / 2; if (open[p].Key <= open[i].Key) break; var t = open[p]; open[p] = open[i]; open[i] = t; i = p; }
        }
        KeyValuePair<float, int> Pop()
        {
            var top = open[0];
            open[0] = open[open.Count - 1];
            open.RemoveAt(open.Count - 1);
            var i = 0;
            while (true)
            {
                var l = i * 2 + 1; var r = l + 1; var m = i;
                if (l < open.Count && open[l].Key < open[m].Key) m = l;
                if (r < open.Count && open[r].Key < open[m].Key) m = r;
                if (m == i) break;
                var t = open[m]; open[m] = open[i]; open[i] = t; i = m;
            }
            return top;
        }
        float Heuristic(int x, int y)
        {
            var px = x * Cell + Cell * .5f; var py = y * Cell + Cell * .5f;
            return (Mathf.Max(goal.xMin - px, 0f, px - goal.xMax) + Mathf.Max(goal.yMin - py, 0f, py - goal.yMax)) / Cell;
        }
        var dirsX = new[] { 1, -1, 0, 0 };
        var dirsY = new[] { 0, 0, 1, -1 };
        for (var d = 0; d < 4; d++) { var s0 = State(sx, sy, d); cost[s0] = 0f; Push(Heuristic(sx, sy), s0); }
        var found = -1;
        var guard = 0;
        while (open.Count > 0 && guard++ < 400000)
        {
            var cur = Pop().Value;
            var cell = cur / 4; var dir = cur % 4;
            var cx = cell % w; var cy = cell / w;
            if (IsGoal(cx, cy) && (cx != sx || cy != sy)) { found = cur; break; }
            var g = cost[cur];
            for (var nd = 0; nd < 4; nd++)
            {
                var nx = cx + dirsX[nd]; var ny = cy + dirsY[nd];
                if (nx < 0 || ny < 0 || nx >= w || ny >= h || blocked[ny * w + nx]) continue;
                var ns = State(nx, ny, nd);
                var ng = g + 1f + (nd != dir ? 12f : 0f);
                if (cost.TryGetValue(ns, out var old) && old <= ng) continue;
                cost[ns] = ng;
                came[ns] = cur;
                Push(ng + Heuristic(nx, ny), ns);
            }
        }
        if (found < 0) return null;
        var cells = new List<Vector2>();
        for (var s = found; ; )
        {
            var cell = s / 4;
            cells.Add(new Vector2((cell % w) * Cell + Cell * .5f, (cell / w) * Cell + Cell * .5f));
            if (!came.TryGetValue(s, out var prev)) break;
            s = prev;
        }
        cells.Reverse();
        cells.Insert(0, c.From);
        // The last stretch reaches the key's edge straight on, on its middle column (or row).
        var end = cells[cells.Count - 1];
        var vertical = end.x >= goal.xMin && end.x <= goal.xMax;
        for (var i = cells.Count - 1; i >= 1; i--)
        {
            if (vertical ? Mathf.Abs(cells[i].x - end.x) > .01f : Mathf.Abs(cells[i].y - end.y) > .01f) break;
            cells[i] = vertical ? new Vector2(colX, cells[i].y) : new Vector2(cells[i].x, rowY);
        }
        end = cells[cells.Count - 1];
        cells.Add(vertical ? new Vector2(end.x, end.y < goal.yMin ? goal.yMin : goal.yMax) : new Vector2(end.x < goal.xMin ? goal.xMin : goal.xMax, end.y));
        // Keep the corners only.
        var corners = new List<Vector2> { cells[0] };
        for (var i = 1; i < cells.Count - 1; i++)
        {
            var a = corners[corners.Count - 1]; var b = cells[i]; var n = cells[i + 1];
            var straight = (Mathf.Abs(a.x - b.x) < .01f && Mathf.Abs(b.x - n.x) < .01f) || (Mathf.Abs(a.y - b.y) < .01f && Mathf.Abs(b.y - n.y) < .01f);
            if (!straight) corners.Add(b);
        }
        corners.Add(cells[cells.Count - 1]);
        // A run along the wide gap under the F-row sits on its middle row too (the narrow gaps allow nothing else). Keyboard
        // only: on the pad board that band is the shoulders, and the run would be moved into LB or RB.
        var gapTop = RowY[0] + KeySize;
        var gapMid = gapTop + Mathf.Floor((RowY[1] - gapTop) * .5f);
        if (!padBoard)
            for (var i = 1; i < corners.Count - 2; i++)
            {
                var a = corners[i]; var b = corners[i + 1];
                if (Mathf.Abs(a.y - b.y) > .01f || a.y <= gapTop || a.y >= RowY[1]) continue;
                corners[i] = new Vector2(a.x, gapMid);
                corners[i + 1] = new Vector2(b.x, gapMid);
            }
        return Orthogonal(corners);
    }

    /// <summary>Every step square: a step that moves both ways (the leader's start off the grid) becomes an L.</summary>
    static List<Vector2> Orthogonal(List<Vector2> points)
    {
        var o = new List<Vector2> { points[0] };
        for (var i = 1; i < points.Count; i++)
        {
            var a = o[o.Count - 1]; var b = points[i];
            if (Mathf.Abs(a.x - b.x) > 1.5f && Mathf.Abs(a.y - b.y) > 1.5f) o.Add(new Vector2(a.x, b.y));
            o.Add(b);
        }
        return o;
    }

    KeyDef FindDef(string path)
    {
        foreach (var v in keys) if (v.Def.Path == path) return v.Def;
        return default;
    }

    // ------------------------------------------------------------- the states (option B, Red 12-20; W/pad_remap/spec_b.txt)

    // The states come and go in 0.12 s (at once under Reduce Motion); a change's glyphs show for 2 s.
    const float StateFade = .12f, ChangeSeconds = 2f;
    // Strengths as the eye reads them on the approved sheets, turned into alphas: the game blends its UI in linear light (the
    // sheet's own Pa, SETTINGS_MOTION.md), where paper at .55 reads .76 and ink at .66 leaves 62 % of the paper under it. A light
    // mark over the dark takes Pa, ink over anything Ia.
    static float Pa(float seen) => Mathf.Pow(Mathf.Clamp01(seen), 2.2f);
    static float Ia(float seen) => 1f - Pa(1f - seen);
    // The dim is ink read at .66, the socket's and the question's fill ink at .94 (spec, COLOURS); a fixed action's words read at
    // 55 %; the free controls' marks are the mock's paper (232, 229, 220); the socket's glow starts at a tenth, measured on it.
    static readonly float DimAlpha = Ia(.66f), SocketAlpha = Ia(.94f), FixedStrength = Pa(.55f), FreeAlpha = Pa(.92f), GlowAlpha = Pa(.11f);
    // The glow's reach past the socket, px (its sprite's border).
    const float GlowReach = 24f;
    // What of A's hint a cursor's bar has room for (Callout.HintParts): nothing, the button alone, or the button and CHANGE.
    const int HintNone = 0, HintGlyphOnly = 1, HintWhole = 2;
    // Where a frame's equation stands (Callout.Equation): past its words, on the title line, there in small glyphs, or in the note's place.
    const int EqPast = 0, EqOnTitle = 1, EqSmall = 2, EqAsNote = 3;
    // Ink on the accent (A CHANGE, SWAP, the pressed control's name, a change on the cursor's bar) is set in the medium weight: in linear
    // light dark type on a bright ground thins out, and SWAP read fainter than CANCEL beside it (12-24, against the approved sheets). Its
    // letters are as wide as the regular's.
    static Font monoMedium;
    Font InkMono
    {
        get
        {
            if (monoMedium == null) monoMedium = Resources.Load<Font>("Fonts/IBMPlexMono-Medium");
            return monoMedium != null ? monoMedium : mono;
        }
    }
    readonly Tween captureIn = new Tween(), askIn = new Tween();
    float changeUntil;

    // A control's glyph in the states' words (option B): a ring or a disc round the control's name (a PlayStation pad's face
    // buttons their marks, a stick pressed in its name under a wedge from the rim, a long name a pill), a keycap on the keyboard page,
    // or the dashed ring of the control to come with its "?"; MENU as the prompt bar draws it (a pill with three lines; a Nintendo
    // pad's + in a ring).
    sealed class GlyphView
    {
        public RawImage Shape, Mark;
        public Image Box;
        public readonly Image[] Edges = new Image[4];
        public Text Word;
        // A keycap (the keyboard page), a disc filled with the accent (the pressed control), MENU's pill.
        public bool Keycap, Filled, Menu;
    }

    // A label drawn over the dim: the socket (2.1, the chosen label while it listens or asks) or an asked owner's frame (3.2).
    sealed class LabelFrame
    {
        public Image Fill, Dot;
        public readonly Image[] Edges = new Image[4];
        public Text Title, Note;
        public GlyphView From, To;
        public RawImage Arrow;
        // Its leader over the dim, made in Leaders (under every frame, so a frame covers the stub inside a label).
        public readonly List<Image> Leader = new List<Image>();
        public Transform Leaders;
        public bool Changed;
    }

    // A control lifted over the dim: its own drawing again, undimmed (a free one as it is, the one being changed in paper, the one
    // pressed in the accent), with its dashed outline and its FREE label.
    sealed class Lift
    {
        public RawImage Fill, Edge, Glyph, Well, Dash;
        public Image Box;
        public readonly Image[] Edges = new Image[4];
        public Text Legend, Label;
        public PadPart Part, WellPart;
        public KeyView Key;
        public MousePart Mouse, Wheel;
        // What it takes on the page, its dashed outline with it, px: the question and the line under the socket keep off it. Round: that
        // is a circle (a face button's ring, a stick's well).
        public Rect Around;
        public bool Round;
    }

    // An answer under the question (3.3): its glyph and word, filled accent where A acts now, else outlined.
    sealed class Chip
    {
        public Image Fill;
        public readonly Image[] Edges = new Image[4];
        public GlyphView Glyph;
        public Text Word;
    }

    // A change's glyphs in a label's note line (4.2).
    sealed class ChangeView
    {
        public GlyphView From, To;
        public RawImage Arrow;
        public Callout Of;
    }

    // What A does on a cursor's bar (1.4).
    sealed class HintView
    {
        public GlyphView Glyph;
        public Text Word;
        public Callout Of;
    }

    RectTransform layer, captureNode, idleNode;
    Image dim, glow;
    LabelFrame socket, ownerFrame;
    bool ownerShown;
    readonly List<Lift> freeLifts = new List<Lift>();
    Lift nowLift, pressedLift;
    RawImage swapArrow;
    // The swap's arrow in short pieces, px, its heads and 1 px round it with them: what must keep off it keeps off the curve, not off the
    // whole box a long diagonal spans.
    readonly List<Rect> swapParts = new List<Rect>();
    // The line under the socket while it listens (2.4), on a strip of the socket's ink so no label under it runs through its words,
    // and the question box while it asks (3.3).
    Image cancelBack;
    GlyphView cancelGlyph;
    Text cancelWord, freeWords;
    Image askFill;
    readonly Image[] askEdges = new Image[4];
    Text askTitle;
    Chip swapChip, cancelChip;
    // Where a click or a tap answers, px (PointerAnswer): the SWAP chip; the CANCEL chip, or the CANCEL line while it listens; and the
    // question's box round them.
    Rect swapAt, cancelAt, questionAt;
    // What a box beside the socket must not hide (Beside).
    readonly List<Rect> keep = new List<Rect>();
    // What A does, on the cursor's bar and on the bar it has just left while that fades.
    readonly HintView[] hints = new HintView[2];
    // A swap changes two labels; the walk's four keys can each swap with another within their 2 s.
    readonly ChangeView[] changes = new ChangeView[5];
    // Shapes that follow the drawing's scale (the controls' dashed rings, the swap's arrow), made when a state needs them, shared
    // by the maps as the pad's masks are (a sheet is built again with every scene), and dropped once there are many: a window
    // dragged through sizes leaves none behind.
    static readonly Dictionary<string, Texture2D> drawn = new Dictionary<string, Texture2D>();

    // The words' sizes: the states' glyphs on the cursor's bar 20 px tall (r 10), in an equation 22 (r 11), in a note line 16;
    // their names in Plex Mono at about half that; the hint's and the labels' words 11, the line's 12, the answers' 13.
    float HintGlyph => Mathf.Round(20f * ts);
    float EqGlyph => Mathf.Round(22f * ts);
    float NoteGlyph => Mathf.Round(16f * ts);
    int NotePx => Mathf.Max(11, Mathf.RoundToInt(NoteSize * ts));
    int TinyPx => Mathf.Max(9, Mathf.RoundToInt(11f * ts));
    int SmallPx => Mathf.Max(9, Mathf.RoundToInt(12f * ts));
    int ChipPx => Mathf.Max(10, Mathf.RoundToInt(13f * ts));
    static int GlyphPx(float h) => Mathf.Max(8, Mathf.RoundToInt(h * .55f));

    // The step being listened for: its control now.
    string CurrentPath => Chosen.Binds.Length > 0 ? FrontRoomsInput.PathOf(Chosen.Binds[Mathf.Min(step, Chosen.Binds.Length - 1)]) : null;

    /// <summary>The callout the asked button belongs to (askOwner's), when it is another label than the socket (MOVE's own other
    /// keys are the socket's): drawn framed (3.2). Null otherwise.</summary>
    Callout AskedOwner
    {
        get
        {
            if (State != CaptureState.Asking) return null;
            foreach (var c in callouts)
            {
                if (c == Chosen) continue;
                foreach (var b in c.Binds) if (b == askOwner) return c;
            }
            return null;
        }
    }

    // The page can listen now: the keyboard page always, the CONTROLLER page with a pad in (the hint reads at 40 % without one,
    // as the prompt bar's CHANGE chip does).
    bool CanListen => !padBoard || Gamepad.current != null;

    // A flash on the chosen label speaks before its change does (CONNECT A CONTROLLER within the 2 s).
    bool ChangeShowing(Callout c) => showNotes && c.ChangedFrom != null && FrontRoomsTouchMotion.Now < c.ChangedAt + ChangeSeconds && !(c == Chosen && Flashing);

    void ShowChange(Callout c, string from, string to)
    {
        c.ChangedFrom = from;
        c.ChangedTo = to;
        // The phone's caption (ChosenNote) says it in names, made once here rather than each frame it is read.
        c.ChangeCaption = FrontRoomsInput.KeyName(from) + "  \u2192  " + FrontRoomsInput.KeyName(to);
        c.ChangedAt = FrontRoomsTouchMotion.Now;
        changeUntil = c.ChangedAt + ChangeSeconds;
    }

    // A label's bar with something on its outer side: 14 px, its words, a 24 px gap, that, and its pad (spec 1.4).
    float BarWidth(float words, float extra, float pad) => 14f * ts + words + 24f * ts + extra + pad;

    // What A does on the cursor's bar: the confirm glyph (an ENTER keycap on the keyboard page), 5 px, CHANGE letter-spaced 1; or
    // the glyph alone.
    float HintWidth(int parts)
    {
        if (parts == HintNone) return 0f;
        var w = GlyphWidth(ConfirmPath, HintGlyph, false);
        return parts == HintWhole ? w + 5f * ts + Tracked(FrontRoomsLanguage.T("CHANGE"), TinyPx, 1f) : w;
    }

    // [from] -> [to] (to null: the dashed "?"): 12 px either side of a 20 px arrow (the mock's 88 px at r 11).
    float EquationWidth(string from, string to) => GlyphWidth(from, EqGlyph, false) + 44f * ts + GlyphWidth(to, EqGlyph, to == null);

    // A change in a note line, [old] -> [new]: smaller glyphs, 6 px either side of a 14 px arrow.
    float ChangeWidth(string from, string to) => GlyphWidth(from, NoteGlyph, false) + 26f * ts + GlyphWidth(to, NoteGlyph, false);

    // Words letter-spaced by space px (Tracking), as wide as they draw.
    static float Tracked(string s, int px, float space) =>
        string.IsNullOrEmpty(s) ? 0f : FrontRoomsSettingsMenu.TextWidth(s, px, true) + space * Mathf.Max(0, s.Length - 1);

    // A control's name in a glyph, as wide as it draws: Plex Mono in every language, .6 em a letter (a Chinese key's name falls back to a
    // full em). TextWidth measures the language's own face at its least size: in Chinese an iPad's B came out a pill, on CANCEL's word.
    static float NameWidth(string name, float h)
    {
        var ems = 0f;
        foreach (var ch in name ?? string.Empty) ems += ch >= '\u2E80' ? 1f : .6f;
        return ems * NamePx(name, h);
    }

    // Its size: a Chinese, Japanese or Korean key's name never under the board's own floor for one (VL582).
    static int NamePx(string name, float h)
    {
        foreach (var ch in name ?? string.Empty) if (ch >= '\u2E80') return Mathf.Max(GlyphPx(h), CjkLegendFloor);
        return GlyphPx(h);
    }

    float KeycapWidth(string name, float h) => Mathf.Max(h, Mathf.Round(NameWidth(name, h) + 14f * ts));

    // A glyph's width at height h: a ring or a disc is round unless its name needs a pill; a key is a keycap as wide as its name.
    // A stick pressed in is always its round cap: a pill is a shoulder's, and LS beside LB must not look alike.
    float GlyphWidth(string path, float h, bool question)
    {
        if (question || string.IsNullOrEmpty(path)) return h;
        if (!FrontRoomsInput.IsPadPath(path)) return KeycapWidth(FrontRoomsInput.KeyName(path), h);
        if (PadMark(path) >= 0 || FrontRoomsInput.IsStickPress(path)) return h;
        var w = NameWidth(PadWord(path), h);
        return w + 8f * ts <= h ? h : Mathf.Round(w + 14f * ts);
    }

    // ---------------------------------------------------------------- building

    /// <summary>The states' layer, last over the drawing: under it all that the dim covers; over the dim the controls lifted
    /// out of it, the leaders and frames, the socket, its line or its question; apart from them, while the cursor rests, what A
    /// does and a change's glyphs. Made once; everything in it is placed when the state changes (LayoutStates).</summary>
    void BuildStates()
    {
        layer = Layer(root, "States (option B)");
        captureNode = Layer(layer, "listening and asking");
        idleNode = Layer(layer, "the cursor's words");
        // The dim (2.5): ink over everything the map draws, as far as its clip shows (the host's own covers the sheet round it).
        dim = Img(captureNode, ink, 0f);
        Place(dim.rectTransform, -8192f, -8192f, 16384f, 16384f);
        var lifts = Layer(captureNode, "controls over the dim");
        for (var i = 0; i < 8; i++) freeLifts.Add(NewLift(lifts));
        nowLift = NewLift(lifts);
        pressedLift = NewLift(lifts);
        swapArrow = Raw(captureNode, "swap arrow");
        var leaders = Layer(captureNode, "leaders over the dim");
        cancelBack = Img(captureNode, ink, 0f);
        glow = Img(captureNode, accent, 0f);
        glow.sprite = GlowSprite;
        glow.type = Image.Type.Sliced;
        glow.fillCenter = false;
        ownerFrame = NewFrame(captureNode, leaders);
        socket = NewFrame(captureNode, leaders);
        cancelGlyph = NewGlyph(captureNode);
        cancelWord = Word(captureNode, SmallPx, 1f);
        freeWords = Word(captureNode, SmallPx, .5f);
        askFill = Img(captureNode, ink, 0f);
        for (var e = 0; e < 4; e++) askEdges[e] = Img(captureNode, paper, 0f);
        askTitle = Txt(captureNode, "", bayon, Mathf.RoundToInt(ActionSize * ts), paper, TextAnchor.UpperLeft);
        FrontRoomsLanguage.Style(askTitle);
        swapChip = NewChip(captureNode, InkMono);
        cancelChip = NewChip(captureNode, mono);
        for (var i = 0; i < hints.Length; i++) hints[i] = new HintView { Glyph = NewGlyph(idleNode), Word = Word(idleNode, TinyPx, 1f, InkMono) };
        for (var i = 0; i < changes.Length; i++)
            changes[i] = new ChangeView { From = NewGlyph(idleNode), Arrow = Raw(idleNode, "change arrow"), To = NewGlyph(idleNode) };
        captureNode.gameObject.SetActive(false);
    }

    // A node at its parent's origin: anchor and pivot at the top-left, no size, so Place puts things in it as in root.
    static RectTransform Layer(Transform parent, string name)
    {
        var rt = Node(parent, name);
        rt.anchorMin = rt.anchorMax = new Vector2(0f, 1f);
        rt.pivot = new Vector2(0f, 1f);
        rt.anchoredPosition = Vector2.zero;
        rt.sizeDelta = Vector2.zero;
        return rt;
    }

    static RawImage Raw(Transform parent, string name)
    {
        var r = new GameObject(name, typeof(RectTransform)).AddComponent<RawImage>();
        r.transform.SetParent(parent, false);
        r.raycastTarget = false;
        r.color = Color.clear;
        r.enabled = false;
        return r;
    }

    // A Plex Mono word of the states' (CHANGE, CANCEL, FREE), letter-spaced, in the language's face.
    Text Word(Transform parent, int size, float space, Font face = null)
    {
        var t = Txt(parent, "", face != null ? face : mono, size, paper, TextAnchor.MiddleLeft);
        FrontRoomsLanguage.Style(t);
        t.gameObject.AddComponent<Tracking>().Space = space;
        t.enabled = false;
        return t;
    }

    GlyphView NewGlyph(Transform parent)
    {
        var g = new GlyphView { Shape = Raw(parent, "glyph"), Box = Img(parent, paper, 0f) };
        for (var e = 0; e < 4; e++) g.Edges[e] = Img(parent, paper, 0f);
        g.Mark = Raw(parent, "glyph mark");
        // A control's name stays Plex Mono in every language, as the legends do.
        g.Word = Txt(parent, "", mono, 12, paper, TextAnchor.MiddleCenter);
        g.Box.enabled = false;
        foreach (var e in g.Edges) e.enabled = false;
        g.Word.enabled = false;
        return g;
    }

    LabelFrame NewFrame(Transform parent, Transform leaders)
    {
        var f = new LabelFrame { Fill = Img(parent, ink, 0f), Leaders = leaders };
        for (var e = 0; e < 4; e++) f.Edges[e] = Img(parent, paper, 0f);
        f.Title = Txt(parent, "", bayon, Mathf.RoundToInt(ActionSize * ts), paper, TextAnchor.UpperLeft);
        f.Note = Txt(parent, "", mono, NotePx, paper, TextAnchor.UpperLeft);
        f.Dot = Img(parent, paper, 0f);
        f.Dot.sprite = DotSprite;
        f.From = NewGlyph(parent);
        f.Arrow = Raw(parent, "equation arrow");
        f.To = NewGlyph(parent);
        return f;
    }

    Lift NewLift(Transform parent)
    {
        // The dashed ring under the control's own drawing: a mouse button's runs behind the wheel, whose slot cuts the button.
        var l = new Lift { Well = Raw(parent, "lifted well"), Dash = Raw(parent, "dashed ring"), Fill = Raw(parent, "lifted fill"), Box = Img(parent, paper, 0f) };
        for (var e = 0; e < 4; e++) l.Edges[e] = Img(parent, paper, 0f);
        l.Edge = Raw(parent, "lifted edge");
        l.Legend = Txt(parent, "", mono, 13, ink, TextAnchor.MiddleCenter);
        l.Glyph = Raw(parent, "lifted glyph");
        l.Label = Word(parent, TinyPx, 1f);
        l.Box.enabled = false;
        foreach (var e in l.Edges) e.enabled = false;
        l.Legend.enabled = false;
        return l;
    }

    Chip NewChip(Transform parent, Font face)
    {
        var c = new Chip { Fill = Img(parent, accent, 0f) };
        for (var e = 0; e < 4; e++) c.Edges[e] = Img(parent, paper, 0f);
        c.Glyph = NewGlyph(parent);
        c.Word = Word(parent, ChipPx, 1f, face);
        return c;
    }

    // ---------------------------------------------------------------- laying out (when the state, the choice or the scale changes)

    /// <summary>Where the states draw, laid out when the state, the choice, the words or the scale change, never per frame. While
    /// it listens or asks: the socket and the line or the question under it, an asked owner's frame, the controls lifted over the
    /// dim, the swap's arrow. A state that ends keeps its last layout while it fades. While the cursor rests: what A does on its
    /// bar, a change's glyphs.</summary>
    void LayoutStates()
    {
        if (layer == null) return;
        if (drawn.Count > 48)
        {
            // Everything that may show one of them goes dark first, and is drawn again below if it is still needed.
            foreach (var l in freeLifts) l.Dash.enabled = false;
            nowLift.Dash.enabled = pressedLift.Dash.enabled = swapArrow.enabled = false;
            foreach (var t in drawn.Values)
            {
                if (t == null) continue;
                if (Application.isPlaying) Object.Destroy(t); else Object.DestroyImmediate(t);
            }
            drawn.Clear();
        }
        layer.SetAsLastSibling();
        swapAt = cancelAt = questionAt = default(Rect);
        if (Live)
        {
            var c = Chosen;
            var now = CurrentPath;
            var asking = State == CaptureState.Asking;
            var owner = AskedOwner;
            // Two frames in one column stand at one width with their equations in one place, so those line up (the approved sheet's B -> A
            // over A -> B).
            if (OneColumn(c, owner))
            {
                if (c.Equation != EqAsNote && owner.Equation != EqAsNote) c.Equation = owner.Equation = Mathf.Max(c.Equation, owner.Equation);
                // Only as wide as the page has room for, or the one that fits would stand in over its control for the other.
                var w = Mathf.Min(Mathf.Max(c.Shown.width, owner.Shown.width), RoomOf(c));
                SetShown(c, Mathf.Max(c.Shown.width, w));
                SetShown(owner, Mathf.Max(owner.Shown.width, w));
            }
            // The control being changed first: while it listens the socket's leader ends at the ring round it.
            LiftControl(nowLift, now, true);
            LayoutFrame(socket, c, now, asking ? askPath : null, !asking, asking);
            var bar = c.Shown;
            Place(glow.rectTransform, bar.x - GlowReach, bar.y - GlowReach, bar.width + 2f * GlowReach, bar.height + 2f * GlowReach);
            if (owner != null) LayoutFrame(ownerFrame, owner, askPath, now, false, false);
            if (asking)
            {
                // MOVE's own keys ask with no other label: no frame (it keeps its last place while a past one fades).
                ownerShown = owner != null;
                // Its ring only fades out now: the question keeps off the control itself.
                nowLift.Around = LiftedPx(nowLift);
                LiftControl(pressedLift, askPath, false);
                LayoutSwapArrow(now, askPath, owner);
                LayoutQuestion(c, owner);
            }
            else
            {
                LayoutFree();
                LayoutCancel(c);
            }
            LayoutCovered(asking ? PlacedRect(askFill) : PlacedRect(cancelBack));
        }
        else LayoutCovered(default(Rect));
        LayoutHints();
        LayoutChanges();
    }

    static bool OneColumn(Callout a, Callout b) => b != null && a.OnRight == b.OnRight && Mathf.Abs(a.LabelX - b.LabelX) < .5f;

    static Rect PlacedRect(Image i)
    {
        var rt = i.rectTransform;
        return new Rect(rt.anchoredPosition.x, -rt.anchoredPosition.y, rt.sizeDelta.x, rt.sizeDelta.y);
    }

    // The labels whose words the line or the question (over) or one of the two frames stands on go with their leaders while it does, and
    // come back with it; no rect, none.
    void LayoutCovered(Rect over)
    {
        var owner = AskedOwner;
        foreach (var o in callouts)
        {
            var words = new Rect(o.Hit.x * k + 14f * ts, o.Hit.y * k + 4f * ts, o.Hit.width * k - 28f * ts, o.Hit.height * k - 8f * ts);
            var hidden = over.width > 0f && o != Chosen && o != owner && (words.Overlaps(over) || words.Overlaps(Chosen.Shown) || (owner != null && words.Overlaps(owner.Shown)));
            o.Covered.To(hidden ? 1f : 0f, Reduced ? 0f : StateFade, Ease.OutCubic);
        }
    }

    // The socket (2.1) or an owner's frame (3.2): the callout's bar as drawn now, its words where its own are, its dot, its
    // equation on its outer side, centred on the bar or where StateBar found room for it, and its leader over the dim, cut at the frame.
    void LayoutFrame(LabelFrame f, Callout c, string from, string to, bool question, bool pressed)
    {
        var bar = c.Shown;
        Place(f.Fill.rectTransform, bar.x, bar.y, bar.width, bar.height);
        var edge = f == socket ? Mathf.Max(1f, Mathf.Round(2f * ts)) : 1f;
        Frame(f.Edges, bar, edge);
        CopyWords(f.Title, c.ActionText, c.Slide);
        CopyWords(f.Note, c.NoteText, c.Slide);
        f.Note.enabled = showNotes && c.Equation != EqAsNote;
        f.Changed = c.IsChanged;
        var d = c.Dot.rectTransform;
        Place(f.Dot.rectTransform, d.anchoredPosition.x + c.Slide, -d.anchoredPosition.y, d.sizeDelta.x, d.sizeDelta.y);
        var small = c.Equation >= EqSmall;
        var wide = small ? ChangeWidth(from, question ? null : to) : EquationWidth(from, question ? null : to);
        var x = c.OnRight ? bar.xMax - 14f * ts - wide : bar.x + 14f * ts;
        var cy = c.Equation == EqPast ? bar.center.y : TitleLine(bar);
        if (c.Equation == EqAsNote)
        {
            // Where the note starts, as a change does.
            var words = Mathf.Round(c.LabelX * k) + c.Slide;
            x = c.OnRight ? words : words - wide;
            cy = NoteLine(bar);
        }
        LayoutEquation(f.From, f.Arrow, f.To, from, to, question, pressed, x, cy, small ? NoteGlyph : EqGlyph, (small ? 6f : 12f) * ts, (small ? 14f : 20f) * ts, small);
        // A label's leader runs to the first of its controls: while MOVE asks for its second, third and fourth key the ring alone marks
        // it. While it listens the line ends at that ring.
        var leads = f != socket || FrontRoomsInput.Normalise(from ?? string.Empty) == LeaderTarget(c);
        CopyLeader(c, f, bar, leads, f == socket && question ? nowLift : null);
    }

    // A label's words again where they are, dx px along with a frame that stands in from the page's edge (Callout.Slide).
    static void CopyWords(Text to, Text from, float dx)
    {
        to.font = from.font;
        to.fontSize = from.fontSize;
        to.alignment = from.alignment;
        to.text = from.text;
        var a = from.rectTransform;
        Place(to.rectTransform, a.anchoredPosition.x + dx, -a.anchoredPosition.y, a.sizeDelta.x, a.sizeDelta.y);
    }

    // [from] -> [to] from x (px) on the line cy, glyphs h tall, gap either side of an arrow length long; to the dashed "?"
    // (question) or filled with the accent (pressed).
    void LayoutEquation(GlyphView a, RawImage arrow, GlyphView b, string from, string to, bool question, bool pressed, float x, float cy, float h, float gap, float length, bool small)
    {
        x += SetGlyph(a, from, h, false, false, x, cy) + gap;
        arrow.texture = ArrowTexture(length, small);
        var aw = arrow.texture.width / (float)Texel;
        var ah = arrow.texture.height / (float)Texel;
        Place(arrow.rectTransform, Mathf.Round(x), Mathf.Round(cy - ah * .5f), aw, ah);
        arrow.enabled = true;
        x += length + gap;
        SetGlyph(b, to, h, question, pressed, x, cy, pressed && !question);
    }

    // A glyph for path at x (its left), centred on cy, h tall: a ring, or a disc where filled; its name in the medium weight where it is
    // ink on the accent (inked); returns its width. Its colours are painted per frame (PaintGlyph).
    float SetGlyph(GlyphView g, string path, float h, bool question, bool filled, float x, float cy, bool inked = false)
    {
        var w = GlyphWidth(path, h, question);
        x = Mathf.Round(x);
        var y = Mathf.Round(cy - h * .5f);
        var low = 0f;
        g.Keycap = !question && !string.IsNullOrEmpty(path) && !FrontRoomsInput.IsPadPath(path);
        g.Filled = filled && !question;
        g.Menu = false;
        g.Box.enabled = false;
        foreach (var e in g.Edges) e.enabled = false;
        g.Shape.enabled = !g.Keycap;
        g.Mark.enabled = false;
        if (g.Keycap)
        {
            Place(g.Box.rectTransform, x, y, w, h);
            Frame(g.Edges, new Rect(x, y, w, h), 1f);
            g.Word.text = FrontRoomsInput.KeyName(path);
        }
        else
        {
            g.Shape.texture = question ? RoundShape(w, h, h * .5f, Mathf.Max(1f, Mathf.Round(2f * ts)), 4f, 3f) : RoundShape(w, h, h * .5f, g.Filled ? 0f : 1f, 0f, 0f);
            Place(g.Shape.rectTransform, x, y, w, h);
            var mark = question ? -1 : PadMark(path);
            if (mark >= 0)
            {
                // A PlayStation pad's face button: its mark, about 12 of a 22 px ring, as the prompt bar's.
                var m = Mathf.Round(h * .58f);
                g.Mark.texture = GlyphMask(mark);
                Place(g.Mark.rectTransform, Mathf.Round(x + (w - m) * .5f), Mathf.Round(cy - m * .5f), m, m);
                g.Mark.enabled = true;
            }
            else if (!question && FrontRoomsInput.IsStickPress(path))
            {
                // A stick pressed in: the prompt bar's glyph, its name a whole px or so low under a wedge that hangs from the rim.
                g.Mark.texture = PressMark(h);
                Place(g.Mark.rectTransform, x, y, w, h);
                g.Mark.enabled = true;
                low = Mathf.Max(1f, Mathf.Round(h / 24f));
            }
            g.Word.text = question ? "?" : mark >= 0 ? string.Empty : PadWord(path);
        }
        g.Word.font = inked ? InkMono : mono;
        g.Word.fontSize = NamePx(g.Word.text, h);
        Place(g.Word.rectTransform, x, y + low, w, h);
        g.Word.enabled = g.Word.text.Length > 0;
        return w;
    }

    // MENU as the prompt bar draws it (2.4): a 30 x 18 pill with three lines, a Nintendo pad's + in the 24 px disc; on the
    // keyboard page ESC's keycap. Returns its width.
    float SetCancelGlyph(GlyphView g, float x, float cy)
    {
        x = Mathf.Round(x);
        if (!padBoard)
        {
            var name = FrontRoomsLanguage.T("ESC");
            var h = Mathf.Round(18f * ts);
            var w = KeycapWidth(name, h);
            var y = Mathf.Round(cy - h * .5f);
            g.Keycap = true;
            g.Filled = false;
            g.Menu = false;
            g.Shape.enabled = false;
            g.Mark.enabled = false;
            g.Box.enabled = false;
            Place(g.Box.rectTransform, x, y, w, h);
            Frame(g.Edges, new Rect(x, y, w, h), 1f);
            g.Word.font = mono;
            g.Word.fontSize = NamePx(name, h);
            g.Word.text = name;
            Place(g.Word.rectTransform, x, y, w, h);
            g.Word.enabled = true;
            return w;
        }
        var nintendo = NintendoMenu;
        var pw = nintendo ? Mathf.Round(24f * ts) : Mathf.Round(30f * ts);
        var ph = nintendo ? pw : Mathf.Round(18f * ts);
        var top = Mathf.Round(cy - ph * .5f);
        g.Keycap = false;
        g.Filled = false;
        g.Menu = true;
        g.Box.enabled = false;
        g.Word.enabled = false;
        g.Mark.enabled = false;
        g.Shape.texture = RoundShape(pw, ph, ph * .5f, 1f, 0f, 0f);
        Place(g.Shape.rectTransform, x, top, pw, ph);
        g.Shape.enabled = true;
        var mid = Mathf.Round(cy - .5f);
        var line = Mathf.Round(10f * ts);
        var lx = Mathf.Round(x + (pw - line) * .5f);
        if (nintendo)
        {
            var arm = Mathf.Round(9f * ts);
            var ax = Mathf.Round(x + (pw - arm) * .5f);
            Place(g.Edges[0].rectTransform, ax, mid, arm, 1f);
            Place(g.Edges[1].rectTransform, Mathf.Round(x + pw * .5f - .5f), Mathf.Round(cy - arm * .5f), 1f, arm);
            g.Edges[0].enabled = g.Edges[1].enabled = true;
            g.Edges[2].enabled = g.Edges[3].enabled = false;
            return pw;
        }
        var pitch = Mathf.Max(2f, Mathf.Round(3f * ts));
        for (var i = 0; i < 3; i++)
        {
            Place(g.Edges[i].rectTransform, lx, mid + (i - 1) * pitch, line, 1f);
            g.Edges[i].enabled = true;
        }
        g.Edges[3].enabled = false;
        return pw;
    }

    // Four edges, t px, inside r, each px drawn once (a frame at .6 shows no darker corners).
    static void Frame(Image[] edges, Rect r, float t)
    {
        Place(edges[0].rectTransform, r.x, r.y, r.width, t);
        Place(edges[1].rectTransform, r.x, r.yMax - t, r.width, t);
        Place(edges[2].rectTransform, r.x, r.y + t, t, Mathf.Max(0f, r.height - 2f * t));
        Place(edges[3].rectTransform, r.xMax - t, r.y + t, t, Mathf.Max(0f, r.height - 2f * t));
        foreach (var e in edges) e.enabled = true;
    }

    // The callout's leader over the dim, at full length, in px as DrawLeader draws it, less what lies inside its frame (the
    // leader starts inside its label: on a dark socket the stub would cross the frame) and inside the ring round its control, where one is
    // given; none at all where it leads elsewhere (leads).
    void CopyLeader(Callout c, LabelFrame f, Rect frame, bool leads, Lift ring)
    {
        var n = 0;
        for (var i = 0; leads && i < c.SegRects.Count; i++)
        {
            var px = Drawn(c.SegRects[i]);
            if (!Outside(ref px, frame) || (ring != null && !Outside(ref px, RingOver(ring, px)))) continue;
            if (n == f.Leader.Count) f.Leader.Add(Img(f.Leaders, paper, 0f));
            Place(f.Leader[n].rectTransform, px.x, px.y, px.width, px.height);
            f.Leader[n].enabled = true;
            n++;
        }
        for (var i = n; i < f.Leader.Count; i++) f.Leader[i].enabled = false;
    }

    // What a lifted control's ring takes of a run crossing it: its box, or the chord of a round one on the run's row or column, so the line
    // ends on the ring itself.
    static Rect RingOver(Lift l, Rect run)
    {
        var r = l.Around;
        if (!l.Round) return r;
        var level = run.width >= run.height;
        var d = level ? run.center.y - r.center.y : run.center.x - r.center.x;
        var half = Mathf.Sqrt(Mathf.Max(0f, r.width * r.width * .25f - d * d));
        if (half < .5f) return default(Rect);
        return level ? new Rect(r.center.x - half, r.y, 2f * half, r.height) : new Rect(r.x, r.center.y - half, r.width, 2f * half);
    }

    // A 1 px run (px) less the part of it inside hole: the longer piece left; false when nothing is.
    static bool Outside(ref Rect run, Rect hole)
    {
        if (!run.Overlaps(hole)) return true;
        if (run.width >= run.height)
        {
            var left = hole.x - run.x;
            var right = run.xMax - hole.xMax;
            if (left <= 0f && right <= 0f) return false;
            run = left >= right ? new Rect(run.x, run.y, left, run.height) : new Rect(hole.xMax, run.y, right, run.height);
            return true;
        }
        var up = hole.y - run.y;
        var down = run.yMax - hole.yMax;
        if (up <= 0f && down <= 0f) return false;
        run = up >= down ? new Rect(run.x, run.y, run.width, up) : new Rect(run.x, hole.yMax, run.width, down);
        return true;
    }

    // ---------------------------------------------------------------- the controls over the dim

    /// <summary>The pad's controls no action holds that the step listening now could take (spec 2.4, 2.5), in the FREE line's
    /// order: computed from the bindings and CheckBind, never listed by hand (by default X, LB, RB, RS's press, the d-pad's left
    /// and right).</summary>
    List<string> FreePadPaths()
    {
        var list = new List<string>();
        if (!padBoard || Chosen.Binds.Length == 0) return list;
        var b = Chosen.Binds[Mathf.Min(step, Chosen.Binds.Length - 1)];
        foreach (var path in CapturedPadPaths)
        {
            if (bound.Contains(FrontRoomsInput.Normalise(path))) continue;
            if (FrontRoomsInput.CheckBind(b, path, out _, out _) != BindCheck.Ok) continue;
            list.Add(path);
        }
        return list;
    }

    // Every pad control a capture can take (FrontRoomsInput.PressedPadPath), faces, shoulders, triggers, presses, VIEW, d-pad.
    static readonly string[] CapturedPadPaths =
    {
        "<Gamepad>/buttonSouth", "<Gamepad>/buttonEast", "<Gamepad>/buttonWest", "<Gamepad>/buttonNorth", "<Gamepad>/leftShoulder",
        "<Gamepad>/rightShoulder", "<Gamepad>/leftTrigger", "<Gamepad>/rightTrigger", "<Gamepad>/leftStickPress", "<Gamepad>/rightStickPress",
        "<Gamepad>/select", "<Gamepad>/dpad/up", "<Gamepad>/dpad/down", "<Gamepad>/dpad/left", "<Gamepad>/dpad/right",
    };

    // The free controls kept bright over the dim, each in a dashed paper outline 6 px out (a ring) or 5 (the rest), 1 px, dash 4
    // gap 3, with its FREE label: under a face button, outside a shoulder or a trigger, "RS FREE" under a stick's well; the
    // d-pad's keys and VIEW are outlined alone (2.5). A label that would touch a control, a ring or a word there takes another side.
    void LayoutFree()
    {
        var free = FreePadPaths();
        var used = 0;
        lifted.Clear();
        foreach (var path in free)
        {
            if (used == freeLifts.Count) break;
            var l = freeLifts[used];
            if (!LiftControl(l, path, false)) continue;
            used++;
            lifted.Add(path);
            var n = FrontRoomsInput.Normalise(path);
            var press = n.EndsWith("stickpress", System.StringComparison.Ordinal);
            // A stick's press: its cap and its well, the well outlined.
            var shape = press && l.WellPart != null ? Px(l.WellPart) : LiftedPx(l);
            var round = press || n.Contains("button");
            var off = RingOff(round ? 6f : 5f);
            var ring = new Rect(shape.x - off, shape.y - off, shape.width + 2f * off, shape.height + 2f * off);
            l.Dash.texture = DrawnShape(ring.width, ring.height, Corners(l, press, off), 1f, 4f, 3f);
            Place(l.Dash.rectTransform, ring.x, ring.y, ring.width, ring.height);
            l.Dash.enabled = true;
            l.Around = ring;
        }
        for (var i = used; i < freeLifts.Count; i++) HideLift(freeLifts[i]);
        // Their words, once every ring stands. On a drawing under half its size (a phone's, an iPhone Duo's) there is no room for them: the
        // line under the socket names the same list.
        freeNamed = ts >= 1f || k >= .5f;
        keep.Clear();
        foreach (var r in DrawnParts()) keep.Add(r);
        foreach (var o in callouts) if (o != Chosen) keep.Add(new Rect(o.Hit.x * k + 14f * ts, o.Hit.y * k, o.Hit.width * k - 28f * ts, o.Hit.height * k));
        keep.Add(Chosen.Shown);
        keep.Add(nowLift.Around);
        for (var i = 0; i < used; i++) keep.Add(freeLifts[i].Around);
        for (var i = 0; i < used && freeNamed; i++) freeNamed = NameFree(freeLifts[i], lifted[i]);
        if (!freeNamed) foreach (var l in freeLifts) l.Label.enabled = false;
        // The same list under the socket, right-aligned (LayoutCancel).
        freeNames.Clear();
        foreach (var path in free) freeNames.Add(path);
    }

    // The word of one free control, in the first place clear of keep; false when it has none. True with no word for a d-pad key and VIEW.
    bool NameFree(Lift l, string path)
    {
        var n = FrontRoomsInput.Normalise(path);
        if (n.Contains("dpad") || n.EndsWith("select", System.StringComparison.Ordinal)) return true;
        var press = FrontRoomsInput.IsStickPress(path);
        var word = press ? FrontRoomsInput.KeyName(path) + " " + FrontRoomsLanguage.T("FREE") : FrontRoomsLanguage.T("FREE");
        var w = Tracked(word, TinyPx, 1f);
        var h = Mathf.Round(14f * ts);
        var ring = l.Around;
        // Beside a shoulder or a trigger, on its outer side first; under the rest first.
        var beside = n.Contains("shoulder") || n.Contains("trigger");
        var right = ring.center.x > PadMiddle * k;
        for (var i = beside ? 1 : 0; i < 4; i++)
        {
            var side = i == 1 == right;
            var at = i == 0 ? new Rect(Mathf.Round(ring.center.x - w * .5f), ring.yMax + 4f * ts, w, h)
                : i == 3 ? new Rect(Mathf.Round(ring.center.x - w * .5f), ring.y - 4f * ts - h, w, h)
                : new Rect(side ? ring.xMax + 8f * ts : ring.x - 8f * ts - w, Mathf.Round(ring.center.y - h * .5f), w, h);
            // 3 px clear of everything but its own ring, which it stands 4 or 8 from.
            var clear = true;
            var round = Grown(at, 3f * ts);
            foreach (var r in keep) clear &= r == ring || !r.Overlaps(round);
            if (!clear) continue;
            l.Label.text = word;
            Place(l.Label.rectTransform, at.x, at.y, w + 4f, h);
            l.Label.enabled = true;
            keep.Add(at);
            return true;
        }
        return false;
    }

    // How far a ring stands out from its control, px: with a small drawing (a phone's is .3 of the page's) nearer, or the rings of the face
    // buttons, the shoulders and the d-pad run into each other.
    float RingOff(float px) => ts >= 1f ? px : Mathf.Max(3f, Mathf.Round(px * Mathf.Min(1f, k / .65f)));

    readonly List<string> freeNames = new List<string>();
    // The free controls lifted now, in the order of freeLifts; whether the drawing names each of them.
    readonly List<string> lifted = new List<string>();
    bool freeNamed;

    // A lifted control's corner radii for its dashed outline, px, grown by off (a square corner stays square).
    Vector4 Corners(Lift l, bool well, float off)
    {
        Vector4 r;
        if (well && l.WellPart != null) r = l.WellPart.Radii * k;
        else if (l.Part != null) r = l.Part.Radii * k;
        else if (l.Mouse != null) r = l.Mouse.Radii * k;
        else r = Vector4.zero;
        return new Vector4(r.x > 0f ? r.x + off : 0f, r.y > 0f ? r.y + off : 0f, r.z > 0f ? r.z + off : 0f, r.w > 0f ? r.w + off : 0f);
    }

    // A pad part as drawn, whole px (PlaceUnits; on touch about its cluster's axis).
    Rect Px(PadPart part) => ts < 1f ? Snap(part.Home, part.Axis) : Whole(part.Home);

    Rect LiftedPx(Lift l) => l.Part != null ? Px(l.Part) : l.Key != null ? (ts < 1f ? Snap(l.Key.Home, l.Key.Axis) : Whole(l.Key.Home)) : l.Mouse != null ? Whole(l.Mouse.Rect) : default;

    /// <summary>Lifts the drawn control of path over the dim (a pad part, a keycap or a mouse button): false where the map draws
    /// none (a numpad key). now: the control being changed, paper with a dashed accent ring 7 px out on the pad (3 on a key), round
    /// the well where the control is a stick's press.</summary>
    bool LiftControl(Lift l, string path, bool now)
    {
        HideLift(l);
        if (string.IsNullOrEmpty(path)) return false;
        var n = FrontRoomsInput.Normalise(path);
        foreach (var part in padParts)
        {
            if (part.Decoration || !part.Has(n)) continue;
            l.Part = part;
            l.Fill.texture = part.Fill.texture;
            PlaceUnits(l.Fill.rectTransform, part.Home, part.Axis);
            l.Fill.enabled = true;
            l.Edge.texture = part.Edge.texture;
            PlaceUnits(l.Edge.rectTransform, part.Home, part.Axis);
            l.Edge.enabled = true;
            if (part.Legend != null)
            {
                CopyLegend(l.Legend, part.Legend);
                PlaceUnits(l.Legend.rectTransform, part.Home, part.Axis);
            }
            if (part.Glyph != null && part.Glyph.enabled)
            {
                l.Glyph.texture = part.Glyph.texture;
                var g = part.Glyph.rectTransform;
                Place(l.Glyph.rectTransform, g.anchoredPosition.x, -g.anchoredPosition.y, g.sizeDelta.x, g.sizeDelta.y);
                l.Glyph.enabled = true;
            }
            // A stick: its well too (its press is a free control's ring round it).
            foreach (var d in padParts)
            {
                if (!d.Decoration || !d.Home.Contains(part.Home.center) || d.Home.width * d.Home.height >= 4f * part.Home.width * part.Home.height) continue;
                l.WellPart = d;
                l.Well.texture = d.Edge.texture;
                PlaceUnits(l.Well.rectTransform, d.Home, d.Axis);
                l.Well.enabled = true;
            }
            l.Around = Px(part);
            if (now) Ring(l, RingOff(7f), FrontRoomsInput.IsStickPress(n));
            return true;
        }
        foreach (var v in keys)
        {
            if (v.Norm != n) continue;
            l.Key = v;
            var r = ts < 1f ? Snap(v.Home, v.Axis) : Whole(v.Home);
            Place(l.Box.rectTransform, r.x, r.y, r.width, r.height);
            l.Box.enabled = true;
            Frame(l.Edges, r, 1f);
            if (v.Legend != null)
            {
                CopyLegend(l.Legend, v.Legend);
                Place(l.Legend.rectTransform, r.x, r.y, r.width, r.height);
            }
            l.Around = r;
            if (now) Ring(l, 3f, false);
            return true;
        }
        foreach (var m in mouse)
        {
            if (m.Path == "ring" || m.Norm != n) continue;
            l.Mouse = m;
            l.Fill.texture = m.Image.texture;
            PlaceUnits(l.Fill.rectTransform, m.Rect);
            l.Fill.enabled = true;
            // The wheel sits in a slot cut out of the two buttons: its ink ring and the wheel come up with a button, over it.
            foreach (var o in mouse)
            {
                if (m.Outline || m.Path == Wheel) break;
                if (o.Path == "ring")
                {
                    l.Edge.texture = o.Image.texture;
                    PlaceUnits(l.Edge.rectTransform, o.Rect);
                    l.Edge.enabled = true;
                }
                else if (o.Path == Wheel)
                {
                    l.Wheel = o;
                    l.Glyph.texture = o.Image.texture;
                    PlaceUnits(l.Glyph.rectTransform, o.Rect);
                    l.Glyph.enabled = true;
                }
            }
            l.Around = Whole(m.Rect);
            if (now) Ring(l, 3f, false);
            return true;
        }
        return false;
    }

    // The dashed accent ring round the control being changed, off px out (the mock's 2 px, dash 5, gap 4); a stick's press rings
    // its well, as a free one does.
    void Ring(Lift l, float off, bool press)
    {
        press &= l.WellPart != null;
        var r = press ? Px(l.WellPart) : LiftedPx(l);
        var ring = new Rect(r.x - off, r.y - off, r.width + 2f * off, r.height + 2f * off);
        l.Dash.texture = DrawnShape(ring.width, ring.height, Corners(l, press, off), Mathf.Max(1f, Mathf.Round(2f * ts)), 5f, 4f);
        Place(l.Dash.rectTransform, ring.x, ring.y, ring.width, ring.height);
        l.Dash.enabled = true;
        l.Around = ring;
        l.Round = l.Part != null && (press || l.Part.Radius * 2f >= Mathf.Max(l.Part.Home.width, l.Part.Home.height) - .1f);
    }

    static void CopyLegend(Text to, Text from)
    {
        to.font = from.font;
        to.fontSize = from.fontSize;
        to.alignment = from.alignment;
        to.text = from.text;
        to.enabled = from.enabled;
    }

    static void HideLift(Lift l)
    {
        l.Part = l.WellPart = null;
        l.Key = null;
        l.Mouse = l.Wheel = null;
        l.Around = default(Rect);
        l.Round = false;
        l.Fill.enabled = l.Edge.enabled = l.Glyph.enabled = l.Well.enabled = l.Dash.enabled = false;
        l.Box.enabled = false;
        foreach (var e in l.Edges) e.enabled = false;
        l.Legend.enabled = false;
        l.Label.enabled = false;
    }

    // The swap (3.4): a curved double-headed accent arrow, 2 px with 9 px heads, from one control to the other, 4 px off each,
    // bulging outwards: away from the face buttons' middle for two of them (the mock's A and B), else from the drawing's (the
    // pad's body, the keyboard's keys). Two controls with no room for it between them (E and R, Ctrl and Shift, LB and LT) get it
    // over the gap: from the outer edge of one to the outer edge of the other. Where a frame stands on that side and would cover
    // it (SLOW's label right beside Shift) it bulges the other way.
    void LayoutSwapArrow(string from, string to, Callout owner)
    {
        swapArrow.enabled = false;
        swapParts.Clear();
        if (!ControlAt(from, out var ra, out var roundA) || !ControlAt(to, out var rb, out var roundB)) return;
        var a = ra.center;
        var b = rb.center;
        var chord = b - a;
        var length = chord.magnitude;
        if (length < 1f) return;
        var dir = chord / length;
        var normal = new Vector2(-dir.y, dir.x);
        var faces = FrontRoomsInput.Normalise(from).Contains("/button") && FrontRoomsInput.Normalise(to).Contains("/button");
        var middle = (padBoard ? faces ? new Vector2(702.5f, 307.5f) : new Vector2(PadMiddle, 418f) : new Vector2(KX + 7.5f * U, RowY[3])) * k;
        if (Vector2.Dot(normal, (a + b) * .5f - middle) < 0f) normal = -normal;
        var head = 9f * ts;
        Bow(ra, roundA, rb, roundB, dir, normal, out var p0, out var control, out var p1);
        var covered = Covered(p0, control, p1, Chosen.Shown) + (owner != null ? Covered(p0, control, p1, owner.Shown) : 0);
        if (covered > 0)
        {
            Bow(ra, roundA, rb, roundB, dir, -normal, out var q0, out var other, out var q1);
            if (Covered(q0, other, q1, Chosen.Shown) + (owner != null ? Covered(q0, other, q1, owner.Shown) : 0) < covered) { p0 = q0; control = other; p1 = q1; }
        }
        var stroke = Mathf.Max(1f, Mathf.Round(2f * ts));
        var points = new List<Vector2>(25);
        for (var i = 0; i <= 24; i++)
        {
            var t = i / 24f;
            var u = 1f - t;
            points.Add(u * u * p0 + 2f * u * t * control + t * t * p1);
        }
        var box = Rect.MinMaxRect(float.MaxValue, float.MaxValue, float.MinValue, float.MinValue);
        foreach (var p in points) box = Rect.MinMaxRect(Mathf.Min(box.xMin, p.x), Mathf.Min(box.yMin, p.y), Mathf.Max(box.xMax, p.x), Mathf.Max(box.yMax, p.y));
        var x0 = Mathf.Floor(box.xMin - head - 2f);
        var y0 = Mathf.Floor(box.yMin - head - 2f);
        var w = Mathf.Ceil(box.xMax + head + 2f) - x0;
        var h = Mathf.Ceil(box.yMax + head + 2f) - y0;
        var segs = new List<Vector2>();
        for (var i = 1; i < points.Count; i++) { segs.Add(points[i - 1] - new Vector2(x0, y0)); segs.Add(points[i] - new Vector2(x0, y0)); }
        Head(segs, points[2], points[0], head, x0, y0);
        Head(segs, points[points.Count - 3], points[points.Count - 1], head, x0, y0);
        var key = "swap " + x0 + " " + y0 + " " + w + " " + h + " " + Mathf.Round(p0.x) + " " + Mathf.Round(p0.y) + " " + Mathf.Round(control.x) + " " + Mathf.Round(control.y) + " " + stroke;
        if (!drawn.TryGetValue(key, out var tex) || tex == null) drawn[key] = tex = StrokeTexture(w, h, segs, stroke);
        swapArrow.texture = tex;
        Place(swapArrow.rectTransform, x0, y0, w, h);
        swapArrow.enabled = true;
        var by = stroke * .5f + 1f;
        for (var i = 0; i + 3 < segs.Count; i += 4)
        {
            var min = Vector2.Min(Vector2.Min(segs[i], segs[i + 1]), Vector2.Min(segs[i + 2], segs[i + 3]));
            var max = Vector2.Max(Vector2.Max(segs[i], segs[i + 1]), Vector2.Max(segs[i + 2], segs[i + 3]));
            swapParts.Add(Rect.MinMaxRect(x0 + min.x - by, y0 + min.y - by, x0 + max.x + by, y0 + max.y + by));
        }
    }

    // The swap arrow's curve (its two ends and the point it bends toward, px) bulging along normal: between the two controls where
    // two heads and 8 px fit there, else over the gap, its top a head and 8 px past its ends.
    void Bow(Rect ra, bool roundA, Rect rb, bool roundB, Vector2 dir, Vector2 normal, out Vector2 p0, out Vector2 control, out Vector2 p1)
    {
        var head = 9f * ts;
        var off = 4f * ts;
        p0 = ra.center + dir * (EdgeFrom(ra, roundA, dir) + off);
        p1 = rb.center - dir * (EdgeFrom(rb, roundB, dir) + off);
        var clear = Vector2.Dot(p1 - p0, dir);
        var bulge = Mathf.Clamp(clear * .55f, 10f * ts, 40f * ts);
        if (clear < 2f * head + 8f * ts)
        {
            p0 = ra.center + normal * (EdgeFrom(ra, roundA, normal) + off);
            p1 = rb.center + normal * (EdgeFrom(rb, roundB, normal) + off);
            bulge = 2f * (head + 8f * ts);
        }
        control = (p0 + p1) * .5f + normal * bulge;
    }

    // How much of that curve a frame would cover, in steps of a 24th.
    static int Covered(Vector2 p0, Vector2 control, Vector2 p1, Rect frame)
    {
        var n = 0;
        for (var i = 0; i <= 24; i++)
        {
            var t = i / 24f;
            var u = 1f - t;
            if (frame.Contains(u * u * p0 + 2f * u * t * control + t * t * p1)) n++;
        }
        return n;
    }

    // An arrow's head at tip, coming from from: two strokes back at .45 rad either side (the mock's).
    static void Head(List<Vector2> segs, Vector2 from, Vector2 tip, float head, float x0, float y0)
    {
        var angle = Mathf.Atan2(tip.y - from.y, tip.x - from.x);
        var o = new Vector2(x0, y0);
        for (var s = -1; s <= 1; s += 2)
        {
            segs.Add(tip - o);
            segs.Add(tip - o - head * new Vector2(Mathf.Cos(angle + s * .45f), Mathf.Sin(angle + s * .45f)));
        }
    }

    // A control as drawn (px), and whether it is round (a face button, a stick's cap).
    bool ControlAt(string path, out Rect drawnAt, out bool round)
    {
        drawnAt = default(Rect);
        round = false;
        if (string.IsNullOrEmpty(path)) return false;
        var n = FrontRoomsInput.Normalise(path);
        foreach (var part in padParts)
        {
            if (part.Decoration || !part.Has(n)) continue;
            drawnAt = Px(part);
            round = part.Radius * 2f >= Mathf.Max(part.Home.width, part.Home.height) - .1f;
            return true;
        }
        foreach (var v in keys)
            if (v.Norm == n) { drawnAt = ts < 1f ? Snap(v.Home, v.Axis) : Whole(v.Home); return true; }
        // A mouse button by its top, over the wheel: from its middle the arrow would end on the wheel.
        foreach (var m in mouse)
            if (m.Path != "ring" && m.Norm == n) { drawnAt = Whole(m.Outline || m.Path == Wheel ? m.Rect : new Rect(m.Rect.x, m.Rect.y, m.Rect.width, 14f)); return true; }
        return false;
    }

    // From a control's middle to its edge along dir (a unit vector), px.
    static float EdgeFrom(Rect r, bool round, Vector2 dir)
    {
        if (round) return r.width * .5f;
        var x = Mathf.Abs(dir.x) > .001f ? r.width * .5f / Mathf.Abs(dir.x) : float.MaxValue;
        var y = Mathf.Abs(dir.y) > .001f ? r.height * .5f / Mathf.Abs(dir.y) : float.MaxValue;
        return Mathf.Min(x, y);
    }

    // ---------------------------------------------------------------- under the socket

    // Where a line or a box w x h px stands by the socket, clear of all that must stay in sight (keep: an asked owner's frame, the
    // controls in question with their rings, the arrow between them): 8 px under it, its inner edge on the socket's; over it, as
    // when the drawing ends first (the keyboard's bottom row); under or over an owner's frame in the same column (pair), which stands in
    // the way when it is the next label; beside the socket on the outer side, then the inner, its foot or its head level with the
    // socket's. Under or over a frame it stands nearer where the page ends (2 px at least) and up to twice as far where something to keep
    // in sight reaches that far in; last, on the pad's other side, over the dimmed labels there (an iPhone's page with the prompt band up
    // has no more room by the frames). Always inside the page, whose clip would cut it; with no clear place, the one that hides least
    // (clear says which).
    Rect Beside(Rect socketBar, bool onRight, float w, float h, Callout pair, out bool clear)
    {
        var gap = 8f * ts;
        RoomRows(out var top, out var foot);
        var best = new Rect(Mathf.Round(onRight ? socketBar.x : socketBar.xMax - w), Mathf.Round(socketBar.yMax + gap), w, h);
        var least = float.MaxValue;
        for (var i = 0; i < (padBoard ? 9 : 8); i++)
        {
            if (i / 2 == 1 && pair == null) continue;
            var bar = i / 2 == 1 ? pair.Shown : socketBar;
            var r = new Rect(Mathf.Round(onRight ? bar.x : bar.xMax - w), Mathf.Round(i % 2 == 0 ? bar.yMax + gap : bar.y - gap - h), w, h);
            if (i == 8)
            {
                foreach (var o in callouts) if (o.OnRight != onRight) { r.x = onRight ? InnerEdge(o) - w : InnerEdge(o); break; }
                r.y = Mathf.Max(top, Mathf.Min(bar.y, foot - h));
            }
            else if (i > 3)
            {
                r.x = Mathf.Round(i < 6 == onRight ? bar.xMax + gap : bar.x - gap - w);
                r.y = Mathf.Round(i % 2 == 0 ? bar.yMax - h : bar.y);
            }
            else
            {
                // It may shift along the frame to stay on the page.
                r.x = Mathf.Max(roomLeft, Mathf.Min(r.x, roomRight - w));
                var over = i % 2 == 1;
                var past = over ? top - r.y : r.yMax - foot;
                if (past > 0f && past <= gap - 2f) r.y += over ? past : -past;
                var away = 0f;
                foreach (var o in keep)
                {
                    if (o.xMax <= r.x || o.x >= r.xMax || o.yMax <= r.y || o.y >= r.yMax) continue;
                    var into = over ? r.yMax - o.y : o.yMax - r.y;
                    if (into <= gap) away = Mathf.Max(away, Mathf.Ceil(into));
                }
                r.y += over ? -away : away;
            }
            if (r.x < roomLeft || r.xMax > roomRight || r.y < top || r.yMax > foot) continue;
            var hides = 0f;
            foreach (var o in keep)
                hides += Mathf.Max(0f, Mathf.Min(r.xMax, o.xMax) - Mathf.Max(r.x, o.x)) * Mathf.Max(0f, Mathf.Min(r.yMax, o.yMax) - Mathf.Max(r.y, o.y));
            if (hides < least) { least = hides; best = r; }
            if (hides <= 0f) break;
        }
        clear = least <= 0f;
        return best;
    }

    static readonly Vector3[] maskCorners = new Vector3[4];

    // What the page shows of the map up and down, px from root's top edge, 2 px inside the host's clip and the mask of the list it unfolds
    // in (an iPhone's row runs on under the prompt band); without a clip, or while its row still unfolds, the drawing and 4 px round it.
    void RoomRows(out float top, out float foot)
    {
        var b = Bounds;
        top = b.yMin - 4f;
        foot = b.yMax + 4f;
        var h = clip != null ? clip.rectTransform.rect.height : 0f;
        if (h < b.height) return;
        top = Mathf.Ceil(root.anchoredPosition.y) + 2f;
        foot = Mathf.Floor(h + root.anchoredPosition.y) - 2f;
        var list = clip.transform.parent != null ? clip.transform.parent.GetComponentInParent<RectMask2D>() : null;
        if (list == null) return;
        list.rectTransform.GetWorldCorners(maskCorners);
        var from = Mathf.Ceil(-root.InverseTransformPoint(maskCorners[1]).y - .01f) + 2f;
        var to = Mathf.Floor(-root.InverseTransformPoint(maskCorners[0]).y + .01f) - 2f;
        // Not while the list still brings the row in: under half of the drawing in sight says nothing about where it will stand.
        if (to - from < b.height * .5f) return;
        top = Mathf.Max(top, from);
        foot = Mathf.Min(foot, to);
    }

    static Rect Grown(Rect r, float by) => r.width > 0f ? new Rect(r.x - by, r.y - by, r.width + 2f * by, r.height + 2f * by) : r;

    static bool NintendoMenu => FrontRoomsInput.NintendoPad && !FrontRoomsInput.PlayStationPad;

    // Listening (2.4): MENU CANCEL (ESC CANCEL on the keyboard page) at the socket's left, and on the pad page FREE and the free
    // controls' names right-aligned to its right; wider than the socket when the two need more room. Both on a strip of the
    // socket's ink joined to it, so a label the line stands on never shows through it.
    void LayoutCancel(Callout c)
    {
        var bar = c.Shown;
        var h = Mathf.Round((padBoard && NintendoMenu ? 24f : 18f) * ts);
        var word = FrontRoomsLanguage.T("CANCEL");
        var ww = Tracked(word, SmallPx, 1f);
        var gw = padBoard ? h > 20f * ts ? h : Mathf.Round(30f * ts) : KeycapWidth(FrontRoomsLanguage.T("ESC"), h);
        var cancelW = gw + 9f * ts + ww;
        var names = FreeLine();
        // A touch screen draws the small type a little wider than it measures (9 px Plex Mono at 5.5 px a letter): 3 px more there.
        var fw = names.Length > 0 ? Tracked(names, SmallPx, .5f) + (ts < 1f ? 3f : 0f) : 0f;
        // On touch the names stand here where they fit under the socket, and wherever the drawing has no room for its own FREE words.
        if (ts < 1f && freeNamed && cancelW + 24f * ts + fw > bar.width) { names = string.Empty; fw = 0f; }
        // Its strip stands 6 px round it, so that keeps off the lifted controls too.
        var rim = 6f * ts;
        keep.Clear();
        keep.Add(Grown(nowLift.Around, rim));
        foreach (var l in freeLifts) if (l.Around.width > 0f) keep.Add(Grown(l.Around, rim));
        var line = Beside(bar, c.OnRight, Mathf.Ceil(Mathf.Max(bar.width, cancelW + (fw > 0f ? 24f * ts + fw : 0f))), h, null, out var clear);
        if (!clear && fw > 0f && ts < 1f)
        {
            // Too wide to stand clear of the controls: the rings on the drawing say it alone.
            names = string.Empty;
            fw = 0f;
            line = Beside(bar, c.OnRight, Mathf.Ceil(Mathf.Max(bar.width, cancelW)), h, null, out clear);
        }
        var cy = line.center.y;
        // On the keyboard page a leader leaves its label straight up or down at the inner end, across this line: there the line starts at the
        // socket's words, or ends well before the leader, and its strip is only as wide as what it says.
        var x = line.x + (!padBoard && c.OnRight ? 14f * ts : 0f);
        SetCancelGlyph(cancelGlyph, x, cy);
        cancelWord.text = word;
        Place(cancelWord.rectTransform, Mathf.Round(x + gw + 9f * ts), line.y, ww + 4f, h);
        cancelWord.enabled = true;
        freeWords.text = names;
        // Hung from the right edge as it draws (its letters keep whole px, so its measure is a few px off), its letter spacing past it.
        freeWords.alignment = TextAnchor.MiddleRight;
        Place(freeWords.rectTransform, line.xMax - fw - 16f, line.y, fw + 16f - .5f * Mathf.Max(0, names.Length - 1), h);
        freeWords.enabled = fw > 0f;
        cancelAt = new Rect(x, line.y, cancelW, h);
        // The strip: the line with 6 px round it, out to the socket's edge where it stands under or over it, inside the page.
        var end = padBoard ? line.xMax : x + cancelW;
        var strip = Rect.MinMaxRect(Mathf.Max(roomLeft - 2f, x - (Mathf.Approximately(x, bar.x) ? 0f : rim)), line.y - rim,
            Mathf.Min(roomRight + 2f, end + (Mathf.Approximately(end, bar.xMax) ? 0f : rim)), line.yMax + rim);
        var joined = strip;
        if (line.y >= bar.yMax) joined.yMin = bar.yMax;
        else if (line.yMax <= bar.y) joined.yMax = bar.y;
        // Not across a control that reaches in between them.
        var between = joined.Overlaps(nowLift.Around);
        foreach (var l in freeLifts) between |= l.Around.width > 0f && joined.Overlaps(l.Around);
        if (!between) strip = joined;
        Place(cancelBack.rectTransform, strip.x, strip.y, strip.width, strip.height);
    }

    // FREE and the free controls' names as the drawing has them: letters, LB, RS, the d-pad's arrows (one space between those).
    string FreeLine()
    {
        if (!padBoard || freeNames.Count == 0) return string.Empty;
        var s = FrontRoomsLanguage.T("FREE");
        var lastPad = false;
        foreach (var path in freeNames)
        {
            var dpad = FrontRoomsInput.Normalise(path).Contains("dpad");
            s += (dpad && lastPad ? " " : "  ") + PadWord(path);
            lastPad = dpad;
        }
        return s;
    }

    // Asking (3.3): the question box 8 px under the socket, as wide as the socket (wider when its words need it, outward), or where
    // it hides neither control, their arrow nor the owner's frame (Beside): SWAP WITH the owner's action in Bayon 22, then
    // [confirm] SWAP filled accent and [back] CANCEL outlined (ENTER and ESC keycaps on the keyboard page).
    void LayoutQuestion(Callout c, Callout owner)
    {
        var bar = c.Shown;
        var title = FrontRoomsLanguage.F("SWAP WITH {0}?", FrontRoomsLanguage.T(ActionOf(askOwner)));
        askTitle.text = title;
        var tw = FrontRoomsSettingsMenu.TextWidth(title, ActionSize * ts, false) + 2f;
        var confirm = ConfirmPath;
        var back = padBoard ? FaceButtonPath(FrontRoomsInput.BackButton) : "<Keyboard>/escape";
        var swap = FrontRoomsLanguage.T("SWAP");
        var cancel = FrontRoomsLanguage.T("CANCEL");
        var g = HintGlyph;
        var sw = ChipWidth(confirm, swap, g);
        var cw = ChipWidth(back, cancel, g);
        var inner = Mathf.Max(tw, sw + 36f * ts + cw);
        var w = Mathf.Ceil(Mathf.Max(bar.width, inner + 30f * ts));
        // A phone's page is little taller than its drawing: a box 12 px lower there.
        var h = Mathf.Round((showNotes ? 84f : 72f) * ts);
        keep.Clear();
        keep.Add(bar);
        if (owner != null) keep.Add(owner.Shown);
        keep.Add(nowLift.Around);
        keep.Add(pressedLift.Around);
        keep.AddRange(swapParts);
        // The phone's caption under the drawing (ChosenNote: B IS BACK'S), as the touch sheet sets it.
        var note = showNotes ? 0f : FrontRoomsSettingsMenu.TextWidth(c.Note, 11f, true) + 8f;
        if (note > 0f) keep.Add(new Rect(PadMiddle * k - note * .5f, Bounds.yMax + 6f, note, 14f));
        var box = questionAt = Beside(bar, c.OnRight, w, h, OneColumn(c, owner) ? owner : null, out _);
        var x = box.x;
        var y = box.y;
        Place(askFill.rectTransform, box.x, box.y, box.width, box.height);
        Frame(askEdges, box, 1f);
        askFill.enabled = true;
        Place(askTitle.rectTransform, x + 15f * ts, y + 3f * ts, tw + 4f, 26f * ts);
        askTitle.enabled = true;
        var cy = y + (showNotes ? 58f : 50f) * ts;
        swapAt = LayoutChip(swapChip, confirm, swap, x + 15f * ts, cy, sw, g, true);
        cancelAt = LayoutChip(cancelChip, back, cancel, x + 15f * ts + sw + 36f * ts, cy, cw, g, false);
    }

    // The menus' confirm (D6: a Nintendo pad's east A): A's glyph on the pad page, ENTER's keycap on the keyboard page.
    string ConfirmPath => padBoard ? FaceButtonPath(FrontRoomsInput.ConfirmButton) : "<Keyboard>/enter";

    static string FaceButtonPath(PadButton b) => PadPath(b == PadButton.East ? "buttonEast" : b == PadButton.West ? "buttonWest" : b == PadButton.North ? "buttonNorth" : "buttonSouth");

    // An answer: 30 px tall, its glyph's middle 16 px in, its word from 32 (on a keycap 6 past it), 16 px after it.
    float ChipWidth(string path, string word, float g) =>
        (FrontRoomsInput.IsPadPath(path) ? 32f * ts : 10f * ts + KeycapWidth(FrontRoomsInput.KeyName(path), g) + 6f * ts) + Tracked(word, ChipPx, 1f) + 16f * ts;

    // Returns where it stands, px. inked: its words are ink on the accent (SWAP).
    Rect LayoutChip(Chip chip, string path, string word, float x, float cy, float w, float g, bool inked)
    {
        x = Mathf.Round(x);
        var h = Mathf.Round(30f * ts);
        var r = new Rect(x, Mathf.Round(cy - h * .5f), Mathf.Round(w), h);
        Place(chip.Fill.rectTransform, r.x, r.y, r.width, r.height);
        chip.Fill.enabled = true;
        Frame(chip.Edges, r, 1f);
        var pad = FrontRoomsInput.IsPadPath(path);
        var gx = pad ? x + 16f * ts - g * .5f : x + 10f * ts;
        var gw = SetGlyph(chip.Glyph, path, g, false, false, gx, cy, inked);
        var wx = pad ? x + 32f * ts : gx + gw + 6f * ts;
        chip.Word.text = word;
        var ww = Tracked(word, ChipPx, 1f);
        Place(chip.Word.rectTransform, Mathf.Round(wx), r.y, ww + 4f, h);
        chip.Word.enabled = true;
        return r;
    }

    // ---------------------------------------------------------------- while the cursor rests

    // What A does (1.4): on the cursor's bar, on the title line, at its outer end 12 px in: the confirm glyph (r 10, a 1 px
    // ink ring; an ENTER keycap on the keyboard page), 5 px, CHANGE in Plex Mono 11, letter-spaced 1; what of it the bar has room
    // for (CursorBar). Never on a fixed action. The bar the cursor has just left keeps its own while it fades. While the map listens
    // it stands where it was and fades (AnimateStates).
    void LayoutHints()
    {
        if (Live) return;
        LayoutHint(hints[0], Chosen);
        LayoutHint(hints[1], leaving);
    }

    void LayoutHint(HintView hint, Callout c)
    {
        HideGlyph(hint.Glyph);
        hint.Word.enabled = false;
        hint.Of = null;
        if (c == null || c.IsFixed || c.HintParts == HintNone) return;
        hint.Of = c;
        var g = HintGlyph;
        var confirm = ConfirmPath;
        var bar = c.Shown;
        var x = c.OnRight ? bar.xMax - 12f * ts - HintWidth(c.HintParts) : bar.x + 12f * ts;
        // The bar of the action word alone (the phone's) is as tall as its one line.
        var cy = showNotes ? TitleLine(bar) : bar.center.y;
        var gw = SetGlyph(hint.Glyph, confirm, g, false, false, x, cy, true);
        if (c.HintParts != HintWhole) return;
        var word = FrontRoomsLanguage.T("CHANGE");
        var h = Mathf.Round(16f * ts);
        hint.Word.text = word;
        Place(hint.Word.rectTransform, Mathf.Round(x + gw + 5f * ts), Mathf.Round(cy - h * .5f), Tracked(word, TinyPx, 1f) + 4f, h);
        hint.Word.enabled = true;
    }

    // A change (4.2): in the changed labels' note lines, [old] -> [new] in small glyphs where the note starts (its words' anchor).
    void LayoutChanges()
    {
        var n = 0;
        foreach (var c in callouts)
        {
            if (n == changes.Length) break;
            if (!ChangeShowing(c) || (c == Chosen && Live)) continue;
            var v = changes[n++];
            v.Of = c;
            var w = ChangeWidth(c.ChangedFrom, c.ChangedTo);
            var x = Mathf.Round(c.LabelX * k);
            LayoutEquation(v.From, v.Arrow, v.To, c.ChangedFrom, c.ChangedTo, false, false, c.OnRight ? x : x - w, NoteLine(c.Shown), NoteGlyph, 6f * ts, 14f * ts, true);
            // Ink on the cursor's yellow bar, paper on the other label's dark one.
            if (c == Chosen) v.From.Word.font = v.To.Word.font = InkMono;
        }
        for (var i = n; i < changes.Length; i++)
        {
            var v = changes[i];
            v.Of = null;
            HideGlyph(v.From);
            HideGlyph(v.To);
            v.Arrow.enabled = false;
        }
    }

    static void HideGlyph(GlyphView g)
    {
        g.Shape.enabled = g.Mark.enabled = g.Box.enabled = g.Word.enabled = false;
        foreach (var e in g.Edges) e.enabled = false;
    }

    // ---------------------------------------------------------------- per frame (colours only, nothing made)

    void AnimateStates(float now, float cap, float ask)
    {
        var on = cap > .001f || ask > .001f;
        if (captureNode.gameObject.activeSelf != on) captureNode.gameObject.SetActive(on);
        if (on)
        {
            dim.color = new Color(ink.r, ink.g, ink.b, DimAlpha * cap);
            // The socket's frame breathes at 1 Hz, .65 to 1, steady under Reduce Motion (2.1); its glow does not move.
            var breathe = Reduced ? 1f : Mathf.Lerp(BreathLow, 1f, .5f + .5f * Mathf.Cos((now - listenStarted) * Mathf.PI * 2f));
            var labels = cap * calloutsIn;
            glow.color = new Color(accent.r, accent.g, accent.b, GlowAlpha * labels);
            PaintFrame(socket, labels, true, breathe);
            PaintFrame(ownerFrame, (ownerShown ? ask : 0f) * calloutsIn, false, 1f);
            // What only listening shows: gone while it asks, and not back for the fades' overlap as the question ends.
            var listening = Mathf.Max(0f, cap - ask);
            foreach (var l in freeLifts) PaintLift(l, listening, 0);
            PaintLift(nowLift, cap, 1);
            nowLift.Dash.color = new Color(accent.r, accent.g, accent.b, listening);
            PaintLift(pressedLift, ask, 2);
            swapArrow.color = new Color(accent.r, accent.g, accent.b, ask);
            cancelBack.color = new Color(ink.r, ink.g, ink.b, SocketAlpha * listening);
            PaintGlyph(cancelGlyph, paper, paper, paper, SoftAlpha * listening);
            cancelWord.color = new Color(paper.r, paper.g, paper.b, listening);
            freeWords.color = new Color(paper.r, paper.g, paper.b, SoftAlpha * listening);
            askFill.color = new Color(ink.r, ink.g, ink.b, SocketAlpha * ask);
            foreach (var e in askEdges) e.color = new Color(paper.r, paper.g, paper.b, QuestionEdge * ask);
            askTitle.color = new Color(paper.r, paper.g, paper.b, ask);
            PaintChip(swapChip, true, ask);
            PaintChip(cancelChip, false, ask);
        }
        // What A does fades with its bar and goes as the socket comes; at 40 % where A cannot listen (no pad).
        foreach (var h in hints)
        {
            var hint = h.Of == null ? 0f : h.Of.Bar.Current * (1f - cap) * calloutsIn * (CanListen ? 1f : NoPadHint);
            PaintGlyph(h.Glyph, ink, ink, ink, hint);
            h.Word.color = new Color(ink.r, ink.g, ink.b, hint);
        }
        foreach (var v in changes)
        {
            if (v.Of == null) continue;
            // Ink on the cursor's yellow bar, else the note's paper; gone when its 2 s end (Animate lays the note out again).
            var hot = v.Of.Bar.Current;
            var showing = ChangeShowing(v.Of) ? 1f : 0f;
            // Gone under the dim with every other label's words (2.5): a walk key swapped while MOVE listens on for its next.
            var under = (1f - cap) * calloutsIn * showing;
            var col = Color.Lerp(new Color(paper.r, paper.g, paper.b, .8f), new Color(ink.r, ink.g, ink.b, 1f), hot);
            PaintGlyph(v.From, col, col, col, under);
            PaintGlyph(v.To, col, col, col, under);
            v.Arrow.color = new Color(col.r, col.g, col.b, col.a * under);
        }
    }

    // Strengths as read (Pa, Ia), once: an owner's frame and CANCEL's outline .6, the question's .35, the quieter words .84, the
    // hint without a pad .4 of the ink, the frame's breath from .65.
    static readonly float FrameEdge = Pa(.6f), QuestionEdge = Pa(.35f), SoftAlpha = Pa(.84f), NoPadHint = Ia(.4f), BreathLow = Pa(.65f);

    // A frame's colours: the socket's accent frame (breathing), title and dashed "?" or filled pressed glyph; an owner's paper
    // frame at .6, paper title, its note softer, outlined glyphs; both on ink at .94 with an accent arrow and their leaders.
    void PaintFrame(LabelFrame f, float a, bool isSocket, float breathe)
    {
        f.Fill.color = new Color(ink.r, ink.g, ink.b, SocketAlpha * a);
        var edge = isSocket ? new Color(accent.r, accent.g, accent.b, breathe * a) : new Color(paper.r, paper.g, paper.b, FrameEdge * a);
        foreach (var e in f.Edges) e.color = edge;
        f.Title.color = isSocket ? new Color(accent.r, accent.g, accent.b, a) : new Color(paper.r, paper.g, paper.b, a);
        f.Note.color = new Color(paper.r, paper.g, paper.b, (isSocket ? 1f : SoftAlpha) * a);
        f.Dot.color = new Color(paper.r, paper.g, paper.b, f.Changed ? a : 0f);
        PaintGlyph(f.From, paper, paper, paper, a);
        f.Arrow.color = new Color(accent.r, accent.g, accent.b, a);
        // The socket's: listening, the dashed "?" in the accent; asking, the pressed control filled accent, its name ink (3.1).
        if (isSocket) PaintGlyph(f.To, accent, f.To.Filled ? ink : accent, accent, a);
        else PaintGlyph(f.To, paper, paper, paper, a);
        var lead = isSocket ? new Color(accent.r, accent.g, accent.b, .9f * a * leadersIn) : new Color(paper.r, paper.g, paper.b, .6f * a * leadersIn);
        foreach (var s in f.Leader) s.color = lead;
    }

    // A glyph's colours: its ring or keyline, its name, its fill where it is filled, all at alpha a.
    void PaintGlyph(GlyphView g, Color line, Color word, Color fill, float a)
    {
        var filled = g.Filled;
        if (g.Keycap)
        {
            if (g.Box.enabled != filled) g.Box.enabled = filled;
            g.Box.color = new Color(fill.r, fill.g, fill.b, a);
            var e = filled ? new Color(fill.r, fill.g, fill.b, a) : new Color(line.r, line.g, line.b, line.a * a);
            foreach (var x in g.Edges) x.color = e;
        }
        else if (g.Menu)
        {
            g.Shape.color = new Color(line.r, line.g, line.b, line.a * a);
            foreach (var x in g.Edges) x.color = new Color(line.r, line.g, line.b, line.a * a);
        }
        else
        {
            // A filled glyph is its disc; a ring is its keyline (the same mask family, RoundShape).
            g.Shape.color = filled ? new Color(fill.r, fill.g, fill.b, a) : new Color(line.r, line.g, line.b, line.a * a);
        }
        g.Word.color = new Color(word.r, word.g, word.b, word.a * a);
        g.Mark.color = new Color(word.r, word.g, word.b, word.a * a);
    }

    // A lifted control's colours. 0 free: as the map draws it, undimmed, its outline and label paper. 1 the one being changed:
    // paper, its name ink. 2 the one pressed while asking: the accent, its name ink.
    void PaintLift(Lift l, float a, int role)
    {
        if (role == 0)
        {
            if (l.Part != null)
            {
                l.Fill.color = Alpha(l.Part.Fill.color, a);
                l.Edge.color = Alpha(l.Part.Edge.color, a);
                if (l.Part.Legend != null) l.Legend.color = Alpha(l.Part.Legend.color, a);
                if (l.Part.Glyph != null) l.Glyph.color = Alpha(l.Part.Glyph.color, a);
            }
            else if (l.Key != null)
            {
                l.Box.color = Alpha(l.Key.Fill.color, a);
                var e = Alpha(l.Key.Edges[0].color, a);
                foreach (var x in l.Edges) x.color = e;
                if (l.Key.Legend != null) l.Legend.color = Alpha(l.Key.Legend.color, a);
            }
            if (l.WellPart != null) l.Well.color = Alpha(l.WellPart.Edge.color, a);
            l.Dash.color = new Color(paper.r, paper.g, paper.b, FreeAlpha * a);
            l.Label.color = new Color(paper.r, paper.g, paper.b, FreeAlpha * a);
            return;
        }
        var fill = role == 1 ? paper : accent;
        l.Fill.color = new Color(fill.r, fill.g, fill.b, a * fillsIn);
        l.Box.color = new Color(fill.r, fill.g, fill.b, a * fillsIn);
        // A mouse button's edge and glyph are the wheel's ink slot and the wheel itself, in the map's own colour.
        l.Edge.color = l.Wheel != null ? new Color(ink.r, ink.g, ink.b, a) : Color.clear;
        foreach (var x in l.Edges) x.color = new Color(fill.r, fill.g, fill.b, a);
        l.Legend.color = new Color(ink.r, ink.g, ink.b, a);
        l.Glyph.color = l.Wheel != null ? Alpha(l.Wheel.Image.color, a) : new Color(ink.r, ink.g, ink.b, a);
        if (l.WellPart != null) l.Well.color = Alpha(l.WellPart.Edge.color, a);
    }

    static Color Alpha(Color c, float a) => new Color(c.r, c.g, c.b, c.a * a);

    // An answer's colours (3.3): SWAP, where A acts now, filled accent with ink words; CANCEL outlined paper at .6, paper words.
    void PaintChip(Chip chip, bool filled, float a)
    {
        chip.Fill.color = new Color(accent.r, accent.g, accent.b, filled ? a : 0f);
        chip.Fill.enabled = filled;
        foreach (var e in chip.Edges) e.color = filled ? new Color(accent.r, accent.g, accent.b, a) : new Color(paper.r, paper.g, paper.b, FrameEdge * a);
        var words = filled ? ink : paper;
        PaintGlyph(chip.Glyph, words, words, words, a);
        chip.Word.color = new Color(words.r, words.g, words.b, a);
    }

    // ---------------------------------------------------------------- names and marks

    // A pad control's name in a glyph: the face buttons, shoulders, triggers and MENU as the pad prints them, a stick's press as
    // KeyName has it (LS / RS, L3 / R3), the d-pad's directions as the drawing's arrows, VIEW by its name.
    static string PadWord(string path)
    {
        var n = FrontRoomsInput.Normalise(path);
        switch (n)
        {
            case "<gamepad>/dpad/up": return "\u2191";
            case "<gamepad>/dpad/down": return "\u2193";
            case "<gamepad>/dpad/left": return "\u2190";
            case "<gamepad>/dpad/right": return "\u2192";
        }
        return FrontRoomsInput.KeyName(path);
    }

    // A PlayStation pad's face button: its mark's index (GlyphMask), else -1 (its name is a word).
    static int PadMark(string path)
    {
        if (!FrontRoomsInput.PlayStationPad || string.IsNullOrEmpty(path)) return -1;
        switch (FrontRoomsInput.Normalise(path))
        {
            case "<gamepad>/buttonsouth": return GlyphOf(PadButton.South);
            case "<gamepad>/buttoneast": return GlyphOf(PadButton.East);
            case "<gamepad>/buttonwest": return GlyphOf(PadButton.West);
            case "<gamepad>/buttonnorth": return GlyphOf(PadButton.North);
        }
        return -1;
    }

    // ---------------------------------------------------------------- shapes

    // Texels a px for the states' shapes (sharp at a 2x canvas).
    const int Texel = 2;
    static readonly Dictionary<string, Texture2D> stateShapes = new Dictionary<string, Texture2D>();
    static Sprite dotSprite, glowSprite;

    // A shape whose size does not follow the drawing's scale (a glyph's ring, a pill, the arrows): made once for the run.
    static Texture2D RoundShape(float w, float h, float r, float stroke, float dash, float gap)
    {
        var key = w + "x" + h + " r" + r + " s" + stroke + " d" + dash + " g" + gap;
        if (!stateShapes.TryGetValue(key, out var tex) || tex == null) stateShapes[key] = tex = ShapeTexture(w, h, new Vector4(r, r, r, r), stroke, dash, gap);
        return tex;
    }

    // A shape that follows the drawing's scale (a control's dashed ring): the view's own, dropped when there are many.
    Texture2D DrawnShape(float w, float h, Vector4 radii, float stroke, float dash, float gap)
    {
        w = Mathf.Round(w);
        h = Mathf.Round(h);
        var key = w + "x" + h + " " + radii + " s" + stroke + " d" + dash + " g" + gap;
        if (!drawn.TryGetValue(key, out var tex) || tex == null) drawn[key] = tex = ShapeTexture(w, h, radii, stroke, dash, gap);
        return tex;
    }

    // The equation's arrow: 20 px, 2 px, an open head 5 px back and 3.5 either side (the mock's arrow_right); a change's 14 px at
    // 1.5 with a 4 px head.
    Texture2D ArrowTexture(float length, bool small)
    {
        var stroke = small ? Mathf.Max(1f, 1.5f * ts) : Mathf.Max(1f, Mathf.Round(2f * ts));
        var head = (small ? 4f : 5f) * ts;
        var key = "arrow " + length + " " + stroke + " " + head;
        if (stateShapes.TryGetValue(key, out var tex) && tex != null) return tex;
        var w = Mathf.Ceil(length + 2f);
        var h = Mathf.Ceil(head * 1.4f + stroke + 2f);
        var cy = h * .5f;
        var segs = new List<Vector2>
        {
            new Vector2(1f, cy), new Vector2(1f + length - stroke * .5f, cy),
            new Vector2(1f + length - head, cy - head * .7f), new Vector2(1f + length - stroke * .5f, cy),
            new Vector2(1f + length - head, cy + head * .7f), new Vector2(1f + length - stroke * .5f, cy),
        };
        stateShapes[key] = tex = StrokeTexture(w, h, segs, stroke);
        return tex;
    }

    // The press mark of a stick pressed in (LS, L3), one geometry with the prompt bar's glyph (FrontRoomsPromptBar): a filled wedge
    // pointing down from the rim, 45 degrees a side, inside the 1 px keyline of a ring h px tall; its point 6.5 of the bar's 24
    // units over the middle, on a half px so that its steps stay whole.
    static Texture2D PressMark(float h)
    {
        var key = "press " + h;
        if (stateShapes.TryGetValue(key, out var tex) && tex != null) return tex;
        var tip = Mathf.Floor(6.5f * h / 24f) + .5f;
        stateShapes[key] = tex = Shaded(h, h, Texel, p =>
        {
            var q = new Vector2(p.x - h * .5f, p.y - h * .5f);
            return Mathf.Max((Mathf.Abs(q.x) + q.y + tip) * .70710678f, q.magnitude - (h * .5f - 1f));
        });
        return tex;
    }

    /// <summary>The same mark for a square keycap (the settings row's caps, FrontRoomsDesktopSettingsView): the wedge alone, 9 px wide
    /// and 4.5 deep in a box 9 x 5, for the cap's top edge.</summary>
    public static Texture2D PressWedge
    {
        get
        {
            const string key = "press wedge";
            if (stateShapes.TryGetValue(key, out var tex) && tex != null) return tex;
            stateShapes[key] = tex = Shaded(9f, 5f, 4, p => (Mathf.Abs(p.x - 4.5f) + p.y - 4.5f) * .70710678f);
            return tex;
        }
    }

    // A white w x h px shape, anti-aliased from its signed distance in px (negative inside; p in px, y down) at texels a px.
    static Texture2D Shaded(float w, float h, int texels, System.Func<Vector2, float> distance)
    {
        var tw = Mathf.Max(1, Mathf.CeilToInt(w * texels));
        var th = Mathf.Max(1, Mathf.CeilToInt(h * texels));
        var tex = new Texture2D(tw, th, TextureFormat.RGBA32, false) { name = "key map press mark", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
        var pixels = new Color32[tw * th];
        for (var j = 0; j < th; j++)
        for (var i = 0; i < tw; i++)
            pixels[j * tw + i] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(.5f - distance(new Vector2((i + .5f) / texels, (th - j - .5f) / texels)) * texels) * 255f));
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        return tex;
    }

    /// <summary>The changed dot (1.5): a 6 px disc.</summary>
    static Sprite DotSprite
    {
        get
        {
            if (dotSprite != null) return dotSprite;
            var tex = ShapeTexture(6f, 6f, new Vector4(3f, 3f, 3f, 3f), 0f, 0f, 0f);
            dotSprite = Sprite.Create(tex, new Rect(0f, 0f, tex.width, tex.height), new Vector2(.5f, .5f), 100f * Texel, 0, SpriteMeshType.FullRect);
            dotSprite.hideFlags = HideFlags.HideAndDontSave;
            return dotSprite;
        }
    }

    /// <summary>The socket's glow (2.1): the accent falling off over GlowReach px outside a box, sliced so it fits any socket.</summary>
    static Sprite GlowSprite
    {
        get
        {
            if (glowSprite != null) return glowSprite;
            var b = (int)GlowReach;
            var size = 2 * b + 8;
            var tex = new Texture2D(size, size, TextureFormat.RGBA32, false) { name = "key map socket glow", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
            var pixels = new Color32[size * size];
            // A soft edge as the eye reads it, so its alpha is Pa of the falloff (linear light, as every strength here).
            const float sigma = 9f;
            for (var j = 0; j < size; j++)
            for (var i = 0; i < size; i++)
            {
                var dx = Mathf.Max(0f, Mathf.Max(b - (i + .5f), (i + .5f) - (size - b)));
                var dy = Mathf.Max(0f, Mathf.Max(b - (j + .5f), (j + .5f) - (size - b)));
                var d = Mathf.Sqrt(dx * dx + dy * dy);
                var a = Pa(Mathf.Exp(-d * d / (2f * sigma * sigma)));
                pixels[j * size + i] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(a) * 255f));
            }
            tex.SetPixels32(pixels);
            tex.Apply(false, true);
            glowSprite = Sprite.Create(tex, new Rect(0f, 0f, size, size), new Vector2(.5f, .5f), 100f, 0, SpriteMeshType.FullRect, new Vector4(b, b, b, b));
            glowSprite.hideFlags = HideFlags.HideAndDontSave;
            return glowSprite;
        }
    }

    /// <summary>A w x h px box with its own radius per corner (x top-left, y top-right, z bottom-right, w bottom-left, px),
    /// filled (stroke 0) or as an inside keyline stroke px wide, dashed when dash is above 0 (dash and gap px along its edge,
    /// evened out so the pattern closes on itself), white, anti-aliased from the signed distance at Texel texels a px.</summary>
    static Texture2D ShapeTexture(float w, float h, Vector4 radii, float stroke, float dash, float gap)
    {
        var tw = Mathf.Max(1, Mathf.CeilToInt(w * Texel));
        var th = Mathf.Max(1, Mathf.CeilToInt(h * Texel));
        var tex = new Texture2D(tw, th, TextureFormat.RGBA32, false) { name = "key map state shape", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
        var pixels = new Color32[tw * th];
        var r = ClampRadii(w, h, radii);
        var length = Perimeter(w, h, r);
        var period = dash > 0f ? length / Mathf.Max(1f, Mathf.Round(length / (dash + gap))) : 0f;
        var on = dash > 0f ? period * dash / (dash + gap) : 0f;
        for (var j = 0; j < th; j++)
        for (var i = 0; i < tw; i++)
        {
            // Px, y down from the top-left.
            var p = new Vector2((i + .5f) / Texel, (th - j - .5f) / Texel);
            var d = BoxDistance(p, w, h, r);
            var a = Mathf.Clamp01(.5f - d * Texel);
            if (stroke > 0f) a -= Mathf.Clamp01(.5f - (d + stroke) * Texel);
            if (dash > 0f && a > 0f)
            {
                var s = Mathf.Repeat(Along(p, w, h, r), period);
                a *= Mathf.Clamp01(Mathf.Min(s, on - s) * Texel + .5f);
            }
            pixels[j * tw + i] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(a) * 255f));
        }
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        return tex;
    }

    // Strokes stroke px wide along segments (pairs of points, px, y down) in a w x h px box, white, anti-aliased as ShapeTexture.
    // Each segment measures only the texels round it (a long swap arrow across the keyboard is a large box of mostly nothing).
    static Texture2D StrokeTexture(float w, float h, List<Vector2> segs, float stroke)
    {
        var tw = Mathf.Max(1, Mathf.CeilToInt(w * Texel));
        var th = Mathf.Max(1, Mathf.CeilToInt(h * Texel));
        var tex = new Texture2D(tw, th, TextureFormat.RGBA32, false) { name = "key map state stroke", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
        var near = new float[tw * th];
        for (var i = 0; i < near.Length; i++) near[i] = float.MaxValue;
        var reach = stroke * .5f + 1f;
        for (var s = 0; s + 1 < segs.Count; s += 2)
        {
            var a = segs[s];
            var b = segs[s + 1];
            var i0 = Mathf.Max(0, Mathf.FloorToInt((Mathf.Min(a.x, b.x) - reach) * Texel));
            var i1 = Mathf.Min(tw - 1, Mathf.CeilToInt((Mathf.Max(a.x, b.x) + reach) * Texel));
            var j0 = Mathf.Max(0, Mathf.FloorToInt((Mathf.Min(a.y, b.y) - reach) * Texel));
            var j1 = Mathf.Min(th - 1, Mathf.CeilToInt((Mathf.Max(a.y, b.y) + reach) * Texel));
            for (var j = j0; j <= j1; j++)
            for (var i = i0; i <= i1; i++)
            {
                // Px, y down; the texture's rows run up.
                var d = Segment(new Vector2((i + .5f) / Texel, (j + .5f) / Texel), a, b);
                var at = (th - 1 - j) * tw + i;
                if (d < near[at]) near[at] = d;
            }
        }
        var pixels = new Color32[tw * th];
        for (var i = 0; i < pixels.Length; i++)
            pixels[i] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01((stroke * .5f - near[i]) * Texel + .5f) * 255f));
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        return tex;
    }

    // Radii a box can hold: a corner as wide as a whole side (the mouse buttons' quarter circles, as Mask draws them), two on one
    // side never more than it.
    static Vector4 ClampRadii(float w, float h, Vector4 r)
    {
        var m = Mathf.Min(w, h);
        r = new Vector4(Mathf.Clamp(r.x, 0f, m), Mathf.Clamp(r.y, 0f, m), Mathf.Clamp(r.z, 0f, m), Mathf.Clamp(r.w, 0f, m));
        var s = Mathf.Min(Mathf.Min(Fit(w, r.x + r.y), Fit(h, r.y + r.z)), Mathf.Min(Fit(w, r.z + r.w), Fit(h, r.w + r.x)));
        return r * s;
    }

    static float Fit(float side, float sum) => sum > side ? side / sum : 1f;

    // The distance (px) from p to the box's edge, negative inside, its corners cut by their discs (Mask's way: the box's own
    // distance, or a corner's where p lies beyond that corner's centre both ways).
    static float BoxDistance(Vector2 p, float w, float h, Vector4 r)
    {
        var d = Mathf.Max(Mathf.Max(-p.x, p.x - w), Mathf.Max(-p.y, p.y - h));
        if (r.x > 0f && p.x < r.x && p.y < r.x) d = Mathf.Max(d, (p - new Vector2(r.x, r.x)).magnitude - r.x);
        if (r.y > 0f && p.x > w - r.y && p.y < r.y) d = Mathf.Max(d, (p - new Vector2(w - r.y, r.y)).magnitude - r.y);
        if (r.z > 0f && p.x > w - r.z && p.y > h - r.z) d = Mathf.Max(d, (p - new Vector2(w - r.z, h - r.z)).magnitude - r.z);
        if (r.w > 0f && p.x < r.w && p.y > h - r.w) d = Mathf.Max(d, (p - new Vector2(r.w, h - r.w)).magnitude - r.w);
        return d;
    }

    // The box's outline length.
    static float Perimeter(float w, float h, Vector4 r) =>
        2f * (w + h) - 2f * (r.x + r.y + r.z + r.w) + Mathf.PI * .5f * (r.x + r.y + r.z + r.w);

    // Where p lies along the box's outline, px clockwise from the end of its top-left corner: by the corner it is in, else by the
    // edge it is nearest.
    static float Along(Vector2 p, float w, float h, Vector4 r)
    {
        var half = Mathf.PI * .5f;
        var top = w - r.x - r.y;
        var right = h - r.y - r.z;
        var bottom = w - r.z - r.w;
        var left = h - r.w - r.x;
        var a1 = top;
        var a2 = a1 + half * r.y + right;
        var a3 = a2 + half * r.z + bottom;
        var a4 = a3 + half * r.w + left;
        if (r.y > 0f && p.x >= w - r.y && p.y <= r.y) return a1 + r.y * (Mathf.Atan2(p.y - r.y, p.x - (w - r.y)) + half);
        if (r.z > 0f && p.x >= w - r.z && p.y >= h - r.z) return a2 + r.z * Mathf.Atan2(p.y - (h - r.z), p.x - (w - r.z));
        if (r.w > 0f && p.x <= r.w && p.y >= h - r.w) return a3 + r.w * (Mathf.Atan2(p.y - (h - r.w), p.x - r.w) - half);
        if (r.x > 0f && p.x <= r.x && p.y <= r.x)
        {
            var t = Mathf.Atan2(p.y - r.x, p.x - r.x);
            if (t < 0f) t += 2f * Mathf.PI;
            return a4 + r.x * (t - Mathf.PI);
        }
        var toTop = p.y;
        var toBottom = h - p.y;
        var toLeft = p.x;
        var toRight = w - p.x;
        var least = Mathf.Min(Mathf.Min(toTop, toBottom), Mathf.Min(toLeft, toRight));
        if (least == toTop) return Mathf.Clamp(p.x - r.x, 0f, top);
        if (least == toRight) return a1 + half * r.y + Mathf.Clamp(p.y - r.y, 0f, right);
        if (least == toBottom) return a2 + half * r.z + Mathf.Clamp(w - r.z - p.x, 0f, bottom);
        return a3 + half * r.w + Mathf.Clamp(h - r.w - p.y, 0f, left);
    }

    /// <summary>Letter spacing for one line of words (a Text has none): each glyph's quad moved right by Space px for each character
    /// before it. The states' small words (CHANGE, CANCEL, FREE) are letter-spaced 1 (spec 1.4); the owner places them left
    /// aligned and measures them with Tracked, which counts the spaces too. A Text makes no quad for a space
    /// (FrontRoomsUITextLayout), so the quads are matched to the characters that have one.</summary>
    sealed class Tracking : BaseMeshEffect
    {
        public float Space = 1f;
        Text words;

        public override void ModifyMesh(VertexHelper vh)
        {
            if (!IsActive() || Mathf.Approximately(Space, 0f)) return;
            if (words == null) words = GetComponent<Text>();
            var s = words != null ? words.text : null;
            var quads = vh.currentVertCount / 4;
            if (string.IsNullOrEmpty(s) || quads == 0) return;
            var seen = 0;
            foreach (var ch in s) if (!char.IsWhiteSpace(ch)) seen++;
            var spaces = quads >= s.Length && quads != seen;
            var v = new UIVertex();
            var q = 0;
            for (var i = 0; i < s.Length && q < quads; i++)
            {
                if (!spaces && char.IsWhiteSpace(s[i])) continue;
                for (var n = 0; n < 4; n++)
                {
                    vh.PopulateUIVertex(ref v, q * 4 + n);
                    v.position.x += i * Space;
                    vh.SetUIVertex(v, q * 4 + n);
                }
                q++;
            }
        }
    }

    // ------------------------------------------------------------- drawing helpers

    /// <summary>
    /// A white mask of a rectangle with its own radius per corner (x top-left, y top-right, z bottom-right, w bottom-left),
    /// filled or as a 1 px inside keyline, drawn at 3× and anti-aliased from the signed distance.
    /// </summary>
    static Texture2D Mask(float w, float h, Vector4 radii, bool outline)
    {
        const int scale = 3;
        var tw = Mathf.CeilToInt(w * scale);
        var th = Mathf.CeilToInt(h * scale);
        var tex = new Texture2D(tw, th, TextureFormat.RGBA32, false) { name = "key map mask", wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
        var pixels = new Color32[tw * th];
        // A corner as wide as its side (the mouse buttons' quarter circles) is an arc about a centre inside the box, so the
        // shape is the box cut by each corner's disc: the larger of the signed distances.
        var centres = new[] { new Vector2(radii.x, radii.x), new Vector2(w - radii.y, radii.y), new Vector2(w - radii.z, h - radii.z), new Vector2(radii.w, h - radii.w) };
        var r4 = new[] { radii.x, radii.y, radii.z, radii.w };
        for (var j = 0; j < th; j++)
        for (var i = 0; i < tw; i++)
        {
            // Shape units, y down from the top-left.
            var p = new Vector2((i + .5f) / scale, (th - j - .5f) / scale);
            var d = Mathf.Max(Mathf.Max(-p.x, p.x - w), Mathf.Max(-p.y, p.y - h));
            for (var k = 0; k < 4; k++)
            {
                if (r4[k] <= 0f) continue;
                var c = centres[k];
                var beyondX = k == 0 || k == 3 ? p.x < c.x : p.x > c.x;
                var beyondY = k < 2 ? p.y < c.y : p.y > c.y;
                if (beyondX && beyondY) d = Mathf.Max(d, (p - c).magnitude - r4[k]);
            }
            var a = Mathf.Clamp01(.5f - d * scale);
            // .7 of a unit: about 1 px at the drawing's 1.45, the keys' keyline.
            if (outline) a -= Mathf.Clamp01(.5f - (d + .7f) * scale);
            pixels[j * tw + i] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(a) * 255f));
        }
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        return tex;
    }

    static RectTransform Node(Transform parent, string name)
    {
        var rt = new GameObject(name, typeof(RectTransform)).GetComponent<RectTransform>();
        rt.SetParent(parent, false);
        return rt;
    }

    static void Place(RectTransform rt, float x, float y, float w, float h)
    {
        rt.anchorMin = rt.anchorMax = new Vector2(0f, 1f);
        rt.pivot = new Vector2(0f, 1f);
        rt.anchoredPosition = new Vector2(x, -y);
        rt.sizeDelta = new Vector2(w, h);
    }

    static Image Img(Transform parent, Color c, float alpha)
    {
        var i = new GameObject("img", typeof(RectTransform)).AddComponent<Image>();
        i.transform.SetParent(parent, false);
        i.color = new Color(c.r, c.g, c.b, alpha);
        i.raycastTarget = false;
        return i;
    }

    static Text Txt(Transform parent, string value, Font font, int size, Color color, TextAnchor anchor)
    {
        var t = new GameObject("text", typeof(RectTransform)).AddComponent<Text>();
        t.transform.SetParent(parent, false);
        t.font = font; t.fontSize = size; t.color = color; t.alignment = anchor; t.text = value;
        t.horizontalOverflow = HorizontalWrapMode.Overflow; t.verticalOverflow = VerticalWrapMode.Overflow;
        t.raycastTarget = false; t.supportRichText = false;
        return t;
    }
}
