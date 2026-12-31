using System.Collections.Generic;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.Controls;
using UnityEngine.UI;
using PadButton = FrontRoomsInput.PadButton;

/// <summary>
/// The prompt bar (D, research/interaction/device_prompts/10_research.md §3). Red, 交互设计 2026-11-01 18:5x: "如果要是玩家已经使用
/// 手柄进行游戏的话，下面的这些iconography应该变成手柄套系，并且在按下按钮的时候应该对应inconography也会有对应的映射，这样玩家在进行菜单
/// 设置的时候就能一直有一个恒定用来选择/回退的按钮套系。对于键盘也是一样的".
/// One row of glyph + verb chips at the foot of a menu: confirm and back first, always, then the screen's own (D3). The glyphs
/// follow the device in hand (D1): a key is the desktop kit's keycap (Set·D: a 24 px square keyline, IBM Plex Mono 13); a pad
/// button is its own shape: a disc with A B X Y (a PlayStation pad's ✕ ○ □ △ drawn as strokes, a Nintendo pad's letters by its
/// places), pills for the shoulders, triggers, a d-pad with the arms in use filled, MENU as a pill with three lines (a Nintendo
/// pad's + in a disc), and a stick pressed in (2026-12-24: a click of the left stick is SPRINT) as the face buttons' disc, the cap
/// seen from above, with the pad's own name for it (LS, RS; L3, R3 on PlayStation) a little low under its press mark, a filled
/// wedge that hangs from the rim and points down into the cap. Never a pill: LS in one stood beside LB as a third shoulder and
/// read as the stick pushed. Monochrome paper on the sheet's ink: on the sheets colour is never the cue.
/// A press fills its glyph, legend in ink, and drops it 1 px (D4; Reduce Motion keeps the fill, not the drop) while the button
/// is held and for at least 0.12 s; the screen acts on the same press as it always has, so nothing waits for the chip. A chip
/// whose button does nothing here is drawn at 40 % and keeps its place, so the pair never moves. A hold fills a ring round the
/// glyph (Hold). Over the lit world (Hud) a chip is solid, the bar's third strength: filled paper with ink marks, the accent
/// and a 2 px keyline while pressed (under Reduce Motion the keyline is the cue that is not colour). Geometry is in the
/// parent's units at <c>scale</c> (1 on the desktop sheet's 1080 canvas).
/// </summary>
public sealed class FrontRoomsPromptBar
{
    /// <summary>What a chip's glyph stands for; the bar draws it for the device in hand.</summary>
    public enum Role
    {
        Confirm,   // ENTER · A (CROSS; a Nintendo pad's A, east)
        Back,      // ESC · B (CIRCLE; a Nintendo pad's B, south)
        Reset,     // BACKSPACE · X (SQUARE; a Nintendo pad's X, north)
        Extra,     // SPACE · Y (TRIANGLE; a Nintendo pad's Y, west)
        Defaults,  // DELETE · Y (TRIANGLE; a Nintendo pad's Y, west)
        Tabs,      // Q E · LB RB (L1 R1; L R)
        TabPrev,   // Q · LB (L1; L): a tab row's own keycap, no words
        TabNext,   // E · RB (R1; R)
        Choose,    // ↑ ↓ · the d-pad's up and down
        Change,    // ← → · the d-pad's left and right
        ChooseAll, // ↑ ↓ ← → · the whole d-pad
        Menu,      // ESC · MENU (OPTIONS; +)
        Restart,   // the END RUN key as bound · no chip on a pad
        Bound,     // a gameplay action's control as bound: Prompt.KeyBind on the keys, Prompt.PadBind on a pad (FrontRoomsInput)
        Text,      // no glyph: the verb alone ("PRESS A BUTTON")
        Paths      // the phone's key hints (N30): a glyph a control path, Prompt.KeyPaths on the keys, Prompt.PadPaths on a pad
    }

    /// <summary>A chip: its role, its words as a table key with the glyph's place as {0} ("{0}  OPEN"; a Text chip's plain
    /// key), and whether its button does something here (false: drawn at 40 %).</summary>
    public struct Prompt
    {
        public Role Role;
        public string Verb;
        public bool Live;
        public FrontRoomsInput.Bind KeyBind, PadBind; // Role.Bound only
        public string[] KeyPaths, PadPaths;           // Role.Paths only: compared by reference, so the owner keeps its arrays

        public Prompt(Role role, string verb, bool live = true)
        {
            Role = role;
            Verb = verb;
            Live = live;
            KeyBind = PadBind = default(FrontRoomsInput.Bind);
            KeyPaths = PadPaths = null;
        }

        /// <summary>A gameplay action's chip: its control as the player bound it on the keys (<paramref name="key"/>) or on a pad
        /// (<paramref name="pad"/>), e.g. Bound(Bind.Use, Bind.PadUse, "{0}  USE").</summary>
        public static Prompt Bound(FrontRoomsInput.Bind key, FrontRoomsInput.Bind pad, string verb, bool live = true) =>
            new Prompt(Role.Bound, verb, live) { KeyBind = key, PadBind = pad };

        /// <summary>The phone's key hints (N30): a glyph for each control path the phone's action is on now, the keys'
        /// (<paramref name="keys"/>) or a pad's (<paramref name="pads"/>); a new array redraws, the same one costs nothing.</summary>
        public static Prompt Paths(string[] keys, string[] pads, string verb, bool live = true) =>
            new Prompt(Role.Paths, verb, live) { KeyPaths = keys, PadPaths = pads };

        public bool Same(Prompt o) => Role == o.Role && Verb == o.Verb && Live == o.Live && KeyBind == o.KeyBind && PadBind == o.PadBind
            && KeyPaths == o.KeyPaths && PadPaths == o.PadPaths;
    }

    // ---------------------------------------------------------------- the geometry (desktop px at scale 1; the mock's)

    const float Band = 24f;          // every glyph sits in one 24 px band (the kit's keycap)
    const float KeyPad = 8f;         // a keycap's word is 8 px from each side
    const float GlyphGap = 4f;       // between two glyphs of one chip (↑ ↓, Q E, LB RB)
    const float VerbGap = 8f;        // glyph to word
    const float ChipGap = 32f;       // chip to chip
    const float PillW = 38f, PillH = 18f, MenuW = 30f, TriggerW = 32f;
    // A stick pressed in: its press mark's point, this far over the cap's middle (a half, so the mark's 45 degree sides step by
    // whole px at 1x: 6, 4, 2), and how far its name hangs below the others', 3.4 px of air under the point. Picked from drawn
    // variants at 1x, 2x and the handhelds' scales on the sheet, the light stair door and dark wallpaper (W/pad_remap/glyph).
    const float PressTip = 6.5f, StickDrop = 1f;
    const float DimAlpha = .4f;      // a chip whose button does nothing here
    const float EdgeAlpha = .5f, LegendAlpha = .8f, VerbAlpha = .75f, ArmAlpha = .45f;
    const float PressHold = .12f;    // a tap shows its press at least this long (D4)
    const int TextSize = 13;
    // A press over the world (Hud): the accent #F4DF3B, the yellow of FrontRooms3DGame's hold bar (BuildHud's accent, a local).
    static readonly Color Accent = new Color(244f / 255f, 223f / 255f, 59f / 255f, 1f);
    // ...and its keyline 2 px wide, not the HUD's 1: the accent is 1.2:1 on the paper, one grey without colour, and Reduce
    // Motion keeps no drop, so the ring is the press's cue that is not colour (平面视觉 2026-11-04; D1: colour is never the
    // only cue).
    const float PressKeyline = 2f;

    enum Shape { Keycap, Face, Pill, Trigger, Dpad, Menu, NintendoMenu, Stick }

    // A glyph to draw and what presses it: keys by Key, a pad button by place, or d-pad arms (with the left stick past half a tilt).
    sealed class GlyphSpec
    {
        public Shape Shape;
        public string Legend;         // a keycap's or a pill's word, a disc's letter; null for drawn marks
        public int Mark = -1;         // 0-3 ✕ ○ □ △ on a face disc; d-pad arms: 1 vertical, 2 horizontal, 3 all
        public Key[] Keys;
        public PadButton? Button;
        public string Path;           // the END RUN key as bound; a bound key's, or a pad control's with no PadButton (a stick's press)
        public bool OnPad;            // Path is a pad's: read on the pad in hand, as Button is
        public ButtonControl Control; // Path's control, found once (again if its device went, or another pad is in hand)
        public int Arms;              // Role.Paths' d-pad: the arms that press it (up 1, down 2, left 4, right 8), never the stick
    }

    // One glyph on screen.
    sealed class GlyphView
    {
        public RectTransform Rect;
        public RawImage Fill, Edge, Mark;
        public RawImage Keyline;      // the solid chip's ring outside the shape (Hud), made when first needed
        public RawImage KeylinePressed; // the same ring PressKeyline wide, shown instead while pressed, made with it
        public Text Legend;
        public Image Ring;
        public GlyphSpec Spec;
        public float W, X;
        public float BoxW, BoxH;      // the rect drawn: W x the band, or a PixelDensity bar's whole px (Dress)
        public float PressedAt = float.NegativeInfinity;
        public bool WasDown;
    }

    sealed class ChipView
    {
        public Prompt Prompt;
        public readonly List<GlyphView> Glyphs = new List<GlyphView>();
        public Text Before, After;
        public float X, W;
        public bool Shown;
    }

    readonly Font mono;
    readonly Color paper, ink;
    readonly float scale;
    readonly List<Prompt> prompts = new List<Prompt>();
    readonly List<ChipView> chips = new List<ChipView>();
    readonly List<GlyphView> glyphPool = new List<GlyphView>();
    readonly List<Text> textPool = new List<Text>();
    int glyphsUsed, textsUsed;
    bool dirty = true;
    // What the glyphs were drawn for: a pad in use, its name set (FrontRoomsInput.PadNames), the END RUN key, the language.
    bool drawnPad;
    int drawnNames = -1;
    string drawnRestart, drawnBound;
    FrontRoomsLanguage.Language drawnLanguage;
    // The bound chips' paths as last read (BoundPaths) and what they were read for: a pad in use, the rebinds seen. Read again
    // only when one of these moves or Set brings new chips or binds.
    string boundPaths;
    bool boundDirty = true, boundPad;
    int boundRebinds;

    /// <summary>The bar's node: its pivot is the left end of its centre line (the right end when <see cref="RightToLeft"/>).</summary>
    public RectTransform Root { get; }

    /// <summary>For the owner's fades.</summary>
    public CanvasGroup Group { get; }

    /// <summary>The laid-out width in the parent's units.</summary>
    public float Width { get; private set; }

    /// <summary>Extras past this width are left out, last first; confirm and back never are.</summary>
    public float MaxWidth
    {
        get => maxWidth;
        set { if (!Mathf.Approximately(value, maxWidth)) { maxWidth = value; dirty = true; } }
    }

    /// <summary>Anchored at its right end: the extras come first and confirm and back sit nearest the anchor, so the pair keeps its
    /// place whatever the extras are (left-anchored bars put the pair first for the same reason).</summary>
    public bool RightToLeft
    {
        get => rightToLeft;
        set { if (value != rightToLeft) { rightToLeft = value; dirty = true; } }
    }

    float maxWidth = float.PositiveInfinity;
    bool rightToLeft;

    /// <summary>On a paper card (ink glyphs, a caught card): glyphs and words at the card's own strength, not the dark sheet's
    /// quieter keylines (at .5 and .8 they read as a disabled control beside a full-ink chip).</summary>
    public bool Solid;

    /// <summary>The HUD's USE line over the lit world (游戏视觉's, device_prompts/20_contracts.md G8, with Keyline on): the solid
    /// chip, a third strength after the sheets' and Solid's (平面视觉 2026-11-04 07:3x, "one drawn set with a context rule": on a
    /// white door, L* 76, an unfilled chip's paper edge and legend melt into the paint). At rest the shape is filled paper,
    /// its own paper edge, and every mark ink (the legend in Plex Mono Bold, ✕ ○ □ △ at a 2 px stroke, the d-pad's arms in
    /// use and a stick's press mark 1 px inside that edge, MENU's lines, an arrow: 平面视觉 2026-11-04, Regular's 1 px stroke
    /// read grey beside the Bayon verb). The keyline is a 1 px ring of its own outside the shape, not an Outline, so nothing lies
    /// under the paper: at 40 % or in its owner's fade the paper reads as one layer, edge included. A press fills it with the
    /// accent, the marks still ink, widens the keyline to 2 px and drops it 1 px (Reduce Motion keeps the fill and the keyline, not
    /// the drop, so a press never shows by its colour alone). The words stay paper at full strength. Wins over Solid. A chip
    /// whose button does nothing here keeps its 40 %.</summary>
    public bool Hud
    {
        get => hud;
        set { if (value != hud) { hud = value; dirty = true; } }
    }

    bool hud;

    /// <summary>Over the lit world with no sheet behind (the full-screen preview): the HUD's keyline round every glyph and
    /// word (FrontRoomsHudStyle), so bright wallpaper never washes a chip out.</summary>
    public bool Keyline
    {
        get => keyline;
        set { if (value != keyline) { keyline = value; dirty = true; } }
    }

    bool keyline;

    /// <summary>The canvas's px per unit, set by the phone's key hints (N30) only, until 平面视觉 and 设置菜单 agree: where the
    /// chips come out under 1 px a unit (720p, 768p, 4:3) their masks are drawn at one texel a screen px with a one-px edge, so
    /// the 1 unit keyline is an even ring instead of 0 to 1 px round one keycap (design C, proof 10); at any density each glyph
    /// is drawn on whole px (its x, its box and a press's drop; the layout's widths are kept). 0, the default: off.</summary>
    public float PixelDensity
    {
        get => pixelDensity;
        set { if (!Mathf.Approximately(value, pixelDensity)) { pixelDensity = value; dirty = true; } }
    }

    float pixelDensity;
    float EdgeA => Solid ? .85f : EdgeAlpha;
    float LegendA => Solid ? 1f : LegendAlpha;
    float VerbA => Hud || Solid ? 1f : VerbAlpha;

    FrontRoomsPromptBar(RectTransform parent, Font mono, Color paper, Color ink, float scale)
    {
        this.mono = mono;
        this.paper = paper;
        this.ink = ink;
        this.scale = scale;
        Root = new GameObject("Prompt bar", typeof(RectTransform)).GetComponent<RectTransform>();
        Root.SetParent(parent, false);
        Root.anchorMin = Root.anchorMax = new Vector2(0f, 0f);
        Root.pivot = new Vector2(0f, .5f);
        Root.sizeDelta = new Vector2(0f, Band * scale);
        Group = Root.gameObject.AddComponent<CanvasGroup>();
        Group.blocksRaycasts = false;
        Group.interactable = false;
        // Rebinds reach every bar through one static handler (removed first, so a second bar does not add it twice).
        FrontRoomsInput.BindingsChanged -= OnBindingsChanged;
        FrontRoomsInput.BindingsChanged += OnBindingsChanged;
    }

    /// <summary>A bar under <paramref name="parent"/>, empty until <see cref="Set"/>; the owner anchors and places
    /// <see cref="Root"/> and calls <see cref="Tick"/> each frame it shows.</summary>
    public static FrontRoomsPromptBar Create(RectTransform parent, Font mono, Color paper, Color ink, float scale = 1f) =>
        new FrontRoomsPromptBar(parent, mono, paper, ink, scale);

    /// <summary>The chips, confirm and back first. Cheap when nothing changed: owners may call it every frame.</summary>
    public void Set(IList<Prompt> list)
    {
        var same = list.Count == prompts.Count;
        for (var i = 0; same && i < list.Count; i++) same = list[i].Same(prompts[i]);
        if (same) return;
        // Only a chip's Live changed: its alphas follow in Tick, the layout stands.
        var layoutSame = list.Count == prompts.Count;
        for (var i = 0; layoutSame && i < list.Count; i++)
            layoutSame = list[i].Role == prompts[i].Role && list[i].Verb == prompts[i].Verb
                && list[i].KeyPaths == prompts[i].KeyPaths && list[i].PadPaths == prompts[i].PadPaths;
        var bindsSame = layoutSame;
        for (var i = 0; bindsSame && i < list.Count; i++) bindsSame = list[i].KeyBind == prompts[i].KeyBind && list[i].PadBind == prompts[i].PadBind;
        prompts.Clear();
        prompts.AddRange(list);
        // New chips or new binds: their bound paths are read again; a chip's Live alone never moves a path.
        if (!bindsSame) boundDirty = true;
        if (layoutSame) { for (var i = 0; i < chips.Count && i < prompts.Count; i++) chips[i].Prompt = prompts[i]; return; }
        dirty = true;
    }

    /// <summary>The chips, confirm and back first.</summary>
    public void Set(params Prompt[] list) => Set((IList<Prompt>)list);

    /// <summary>A hold's progress round chip <paramref name="chip"/>'s first glyph, 0 (none) to 1 (the HOLD USE · BREAK GLASS
    /// ring, D4).</summary>
    public void Hold(int chip, float amount)
    {
        if (chip < 0 || chip >= chips.Count || chips[chip].Glyphs.Count == 0) return;
        var g = chips[chip].Glyphs[0];
        if (g.Ring == null)
        {
            if (amount <= 0f) return;
            g.Ring = NewRing(g);
        }
        g.Ring.fillAmount = Mathf.Clamp01(amount);
        g.Ring.enabled = amount > 0f;
    }

    /// <summary>Each frame while shown: the glyphs follow the device in hand, and each answers its button.</summary>
    public void Tick()
    {
        var pad = FrontRoomsInput.PadInUse;
        var names = FrontRoomsInput.PadNames;
        var restart = FrontRoomsInput.PathOf(FrontRoomsInput.Bind.Restart);
        var bound = BoundPaths(pad);
        if (pad != drawnPad || names != drawnNames || restart != drawnRestart || bound != drawnBound || FrontRoomsLanguage.Current != drawnLanguage) dirty = true;
        if (dirty) { drawnBound = bound; Build(pad, names, restart); }
        var now = Time.unscaledTime;
        var reduced = FrontRoomsHandheld.ReduceMotion;
        foreach (var chip in chips)
        {
            if (!chip.Shown) continue;
            var dim = chip.Prompt.Live ? 1f : DimAlpha;
            foreach (var g in chip.Glyphs)
            {
                var down = Down(g.Spec);
                if (down && !g.WasDown) g.PressedAt = now;
                g.WasDown = down;
                var pressed = down || now - g.PressedAt < PressHold;
                PaintGlyph(g, pressed, dim, reduced);
            }
            if (chip.Before != null) chip.Before.color = Alpha(paper, VerbA * dim);
            if (chip.After != null) chip.After.color = Alpha(paper, VerbA * dim);
        }
    }

    // The bound chips' paths for the device in hand, one string (null when there are none): a rebind redraws. Read again only
    // on a rebind anywhere, the other device in use or new chips or binds (Set); a frame with none of these compares three
    // values and makes no string (游戏视觉 2026-11-04: 57.5 B a Tick while a Bound chip showed). No path names a pad, so
    // another pad in hand, or another family, never reads them again: a family's glyph names redraw on Tick's names test.
    string BoundPaths(bool pad)
    {
        if (!boundDirty && pad == boundPad && rebinds == boundRebinds) return boundPaths;
        boundDirty = false;
        boundPad = pad;
        boundRebinds = rebinds;
        string paths = null;
        foreach (var p in prompts)
            if (p.Role == Role.Bound) paths += FrontRoomsInput.PathOf(pad ? p.PadBind : p.KeyBind) + "|";
        // The same paths keep the string drawn, so Tick's redraw test stays a reference compare.
        if (paths != boundPaths) boundPaths = paths;
        return boundPaths;
    }

    // Rebinds so far (FrontRoomsInput.BindingsChanged: an assignment, a swap, a reset), counted by one static handler that
    // holds no bar, so a bar its owner drops is never kept alive by the event; each bar compares the count in BoundPaths.
    static int rebinds;

    static void OnBindingsChanged() => rebinds++;

    // ---------------------------------------------------------------- building

    void Build(bool pad, int names, string restart)
    {
        dirty = false;
        drawnPad = pad;
        drawnNames = names;
        drawnRestart = restart;
        drawnLanguage = FrontRoomsLanguage.Current;
        glyphsUsed = textsUsed = 0;
        chips.Clear();
        foreach (var p in prompts)
        {
            var chip = new ChipView { Prompt = p };
            var specs = p.Role == Role.Text ? null : Specs(p, pad, restart);
            // A chip with no glyph for this device (END RUN on a pad) is left out; a Text chip is its words alone.
            if (p.Role != Role.Text && (specs == null || specs.Count == 0)) { chip.Shown = false; chips.Add(chip); continue; }
            SplitVerb(p, out var before, out var after);
            if (!string.IsNullOrEmpty(before)) chip.Before = TakeText(before);
            if (specs != null) foreach (var s in specs) chip.Glyphs.Add(TakeGlyph(s));
            if (!string.IsNullOrEmpty(after)) chip.After = TakeText(after);
            chip.Shown = true;
            chips.Add(chip);
        }
        for (var i = glyphsUsed; i < glyphPool.Count; i++) glyphPool[i].Rect.gameObject.SetActive(false);
        for (var i = textsUsed; i < textPool.Count; i++) textPool[i].gameObject.SetActive(false);
        Layout();
    }

    // The words round the glyph: the table's "{0}  OPEN" puts the glyph first; a language may put it later.
    static void SplitVerb(Prompt p, out string before, out string after)
    {
        var words = FrontRoomsLanguage.T(p.Verb ?? string.Empty);
        if (p.Role == Role.Text) { before = words.Trim(); after = null; return; }
        var at = words.IndexOf("{0}", System.StringComparison.Ordinal);
        if (at < 0) { before = null; after = words.Trim(); return; }
        before = words.Substring(0, at).Trim();
        after = words.Substring(at + 3).Trim();
    }

    void Layout()
    {
        // Widths first, then drop extras from the end until the bar fits (never the first two).
        float ChipWidth(ChipView c)
        {
            var w = 0f;
            if (c.Before != null) w += c.Before.preferredWidth + (c.Glyphs.Count > 0 || c.After != null ? VerbGap * scale : 0f);
            for (var i = 0; i < c.Glyphs.Count; i++) w += c.Glyphs[i].W + (i > 0 ? GlyphGap * scale : 0f);
            if (c.After != null) w += (c.Glyphs.Count > 0 || c.Before != null ? VerbGap * scale : 0f) + c.After.preferredWidth;
            return w;
        }
        var total = 0f;
        var shown = 0;
        for (var i = 0; i < chips.Count; i++)
        {
            var c = chips[i];
            if (!c.Shown) continue;
            c.W = ChipWidth(c);
            var next = total + (shown > 0 ? ChipGap * scale : 0f) + c.W;
            if (i >= 2 && next > MaxWidth) { Hide(c); continue; }
            total = next;
            shown++;
        }
        Width = total;
        // Left to right, or the pair nearest a right-hand anchor.
        var order = new List<ChipView>();
        foreach (var c in chips) if (c.Shown) order.Add(c);
        if (RightToLeft && order.Count > 2)
        {
            var pair = order.GetRange(0, 2);
            order.RemoveRange(0, 2);
            order.AddRange(pair);
        }
        var x = RightToLeft ? -total : 0f;
        foreach (var c in order)
        {
            c.X = x;
            var cx = x;
            if (c.Before != null) { PlaceText(c.Before, cx); cx += c.Before.preferredWidth + VerbGap * scale; }
            for (var i = 0; i < c.Glyphs.Count; i++)
            {
                if (i > 0) cx += GlyphGap * scale;
                var g = c.Glyphs[i];
                // PixelDensity: each glyph on a whole px (FINAL_DESIGN 2.2); the pen stays unrounded, so Width does not move.
                g.X = pixelDensity > 0f ? Mathf.Round(cx * pixelDensity) / pixelDensity : cx;
                cx += g.W;
            }
            if (c.After != null) { if (c.Glyphs.Count > 0) cx += VerbGap * scale; PlaceText(c.After, cx); }
            x += c.W + ChipGap * scale;
        }
        Root.sizeDelta = new Vector2(total, Band * scale);
        Root.pivot = new Vector2(RightToLeft ? 1f : 0f, .5f);
        // Pivot moved: children are placed from the root's own left edge.
        var shift = RightToLeft ? total : 0f;
        foreach (var c in order)
        {
            if (c.Before != null) Nudge(c.Before.rectTransform, shift);
            if (c.After != null) Nudge(c.After.rectTransform, shift);
            foreach (var g in c.Glyphs) PlaceGlyph(g, g.X + shift);
        }
    }

    static void Nudge(RectTransform rt, float dx) => rt.anchoredPosition += new Vector2(dx, 0f);

    void Hide(ChipView c)
    {
        c.Shown = false;
        if (c.Before != null) c.Before.gameObject.SetActive(false);
        if (c.After != null) c.After.gameObject.SetActive(false);
        foreach (var g in c.Glyphs) g.Rect.gameObject.SetActive(false);
    }

    void PlaceText(Text t, float x)
    {
        var rt = t.rectTransform;
        rt.anchorMin = rt.anchorMax = new Vector2(0f, .5f);
        rt.pivot = new Vector2(0f, .5f);
        rt.anchoredPosition = new Vector2(x, 0f);
        rt.sizeDelta = new Vector2(t.preferredWidth + 2f, Band * scale);
    }

    void PlaceGlyph(GlyphView g, float x)
    {
        var rt = g.Rect;
        rt.anchorMin = rt.anchorMax = new Vector2(0f, .5f);
        rt.pivot = new Vector2(0f, .5f);
        rt.anchoredPosition = new Vector2(x, 0f);
        rt.sizeDelta = new Vector2(g.BoxW, g.BoxH);
    }

    Text TakeText(string value)
    {
        Text t;
        if (textsUsed < textPool.Count) t = textPool[textsUsed];
        else
        {
            t = new GameObject("prompt word", typeof(RectTransform)).AddComponent<Text>();
            t.transform.SetParent(Root, false);
            t.font = mono;
            t.fontSize = Mathf.RoundToInt(TextSize * scale);
            t.alignment = TextAnchor.MiddleLeft;
            t.horizontalOverflow = HorizontalWrapMode.Overflow;
            t.verticalOverflow = VerticalWrapMode.Overflow;
            t.raycastTarget = false;
            t.supportRichText = false;
            // The verbs take this language's face (a CJK language's gothic at its floor); key names in keycaps stay Plex Mono.
            FrontRoomsLanguage.Style(t);
            textPool.Add(t);
        }
        textsUsed++;
        t.gameObject.SetActive(true);
        t.text = value;
        t.color = Alpha(paper, VerbA);
        KeylineOf(t);
        return t;
    }

    GlyphView TakeGlyph(GlyphSpec s)
    {
        GlyphView g;
        if (glyphsUsed < glyphPool.Count) g = glyphPool[glyphsUsed];
        else
        {
            g = new GlyphView { Rect = new GameObject("prompt glyph", typeof(RectTransform)).GetComponent<RectTransform>() };
            g.Rect.SetParent(Root, false);
            g.Fill = Raw(g.Rect, "fill");
            g.Edge = Raw(g.Rect, "edge");
            g.Mark = Raw(g.Rect, "mark");
            g.Legend = new GameObject("legend", typeof(RectTransform)).AddComponent<Text>();
            g.Legend.transform.SetParent(g.Rect, false);
            g.Legend.font = mono;
            g.Legend.fontSize = Mathf.RoundToInt(TextSize * scale);
            g.Legend.alignment = TextAnchor.MiddleCenter;
            g.Legend.horizontalOverflow = HorizontalWrapMode.Overflow;
            g.Legend.verticalOverflow = VerticalWrapMode.Overflow;
            g.Legend.raycastTarget = false;
            g.Legend.supportRichText = false;
            glyphPool.Add(g);
        }
        glyphsUsed++;
        g.Rect.gameObject.SetActive(true);
        g.Spec = s;
        g.WasDown = Down(s);
        g.PressedAt = float.NegativeInfinity;
        if (g.Ring != null) { Object.Destroy(g.Ring.sprite); Object.Destroy(g.Ring.gameObject); g.Ring = null; }
        Dress(g);
        return g;
    }

    static RawImage Raw(RectTransform parent, string name)
    {
        var r = new GameObject(name, typeof(RectTransform)).AddComponent<RawImage>();
        r.transform.SetParent(parent, false);
        r.raycastTarget = false;
        Stretch(r.rectTransform);
        return r;
    }

    static void Stretch(RectTransform rt)
    {
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.offsetMin = rt.offsetMax = Vector2.zero;
    }

    // The solid chip's legend face (Hud), IBM Plex Mono Bold, read from Resources once; the bar's mono if it is not there.
    static Font boldMono;
    static bool boldMonoRead;

    static Font BoldMono(Font fallback)
    {
        if (!boldMonoRead) { boldMono = Resources.Load<Font>("Fonts/IBMPlexMono-Bold"); boldMonoRead = true; }
        return boldMono != null ? boldMono : fallback;
    }

    // A glyph's size and masks for its shape.
    void Dress(GlyphView g)
    {
        var s = g.Spec;
        // PixelDensity (the phone's key hints): under 1 px a unit, the masks at one texel a screen px, kept apart by name.
        var density = pixelDensity * scale;
        var fine = density > 0f && density < 1f;
        maskTpu = fine ? Mathf.Max(1f / 64f, Mathf.Round(density * 64f) / 64f) : Super;
        maskTag = fine ? " @" + Mathf.RoundToInt(maskTpu * 64f) : string.Empty;
        // The solid chip's legend is Plex Mono Bold, at the same 13 px (平面视觉 2026-11-04: Regular's 1 px stroke reads grey
        // in the paper beside the Bayon verb). Set here, before a keycap's width is read: a pooled glyph follows Hud.
        g.Legend.font = Hud ? BoldMono(mono) : mono;
        g.Legend.text = s.Legend ?? string.Empty;
        g.Legend.enabled = s.Legend != null;
        // Every shape's legend is stretched over the glyph, and a stick's then hangs a little lower, under its press mark: set on
        // each Dress, so a pooled glyph is back in the middle for its next shape.
        Stretch(g.Legend.rectTransform);
        if (s.Shape == Shape.Stick) g.Legend.rectTransform.offsetMin = g.Legend.rectTransform.offsetMax = new Vector2(0f, -LegendDrop(g));
        float w, h;
        switch (s.Shape)
        {
            case Shape.Keycap:
                w = Mathf.Max(Band, Mathf.Round(g.Legend.preferredWidth / scale + 2f * KeyPad));
                h = Band;
                break;
            case Shape.Pill: w = Mathf.Max(PillW, Mathf.Round(g.Legend.preferredWidth / scale + 2f * KeyPad + 2f)); h = PillH; break;
            case Shape.Menu: w = MenuW; h = PillH; break;
            case Shape.Trigger: w = TriggerW; h = Band; break;
            default: w = Band; h = Band; break;
        }
        g.W = w * scale;
        // PixelDensity: the box drawn, masks and rect, a whole number of px (a pill's top and bottom whole px in the band), so
        // pixel snapping moves the fill and its rings alike; the layout keeps w, so Width does not move.
        var bw = w;
        var bh = h;
        var bb = Band;
        if (pixelDensity > 0f)
        {
            bw = Mathf.Max(1f, Mathf.Round(w * density)) / density;
            bb = Mathf.Max(1f, Mathf.Round(Band * density)) / density;
            bh = bb - 2f * Mathf.Round((bb - h) * .5f * density) / density;
        }
        g.BoxW = bw * scale;
        g.BoxH = bb * scale;
        // The shape's masks fill a box of bw x bh centred in the band (a pill is thinner than the band).
        var key = s.Shape + " " + bw + "x" + bh;
        g.Fill.texture = ShapeMask(key, s.Shape, bw, bh, false);
        g.Edge.texture = ShapeMask(key, s.Shape, bw, bh, true);
        var inset = (bb - bh) * .5f * scale;
        g.Fill.rectTransform.offsetMin = g.Edge.rectTransform.offsetMin = new Vector2(0f, inset);
        g.Fill.rectTransform.offsetMax = g.Edge.rectTransform.offsetMax = new Vector2(0f, -inset);
        // Marks: ✕ ○ □ △ on a disc (the solid chip's at a 2 px stroke, beside its bold legend), the d-pad's arms in use (the
        // solid chip's 1 px inside the plus, so its paper edge stays round the ink), MENU's three lines, a Nintendo pad's +.
        Texture2D mark = null;
        if (s.Shape == Shape.Face && s.Mark >= 0) mark = Hud ? MarkMask("solid ps" + s.Mark, 4 + s.Mark) : MarkMask("ps" + s.Mark, s.Mark);
        else if (s.Shape == Shape.Dpad) mark = Hud ? MarkMask("solid arms" + s.Mark, 14 + s.Mark) : MarkMask("arms" + s.Mark, 10 + s.Mark);
        else if (s.Shape == Shape.Menu) mark = MarkMask("menu", 20);
        // The solid chip's + and arrows at 2 px too, so every mark the HUD can draw sits with the bold legend (平面视觉 11-04);
        // MENU's three lines stay 1 px (at 2 px their 3 px pitch closes up, and the HUD never draws MENU).
        else if (s.Shape == Shape.NintendoMenu) mark = Hud ? MarkMask("solid plus", 22) : MarkMask("plus", 21);
        else if (s.Shape == Shape.Keycap && s.Mark >= 30) mark = Hud ? MarkMask("solid arrow" + s.Mark, s.Mark + 4) : MarkMask("arrow" + s.Mark, s.Mark);
        // A stick's press mark is one filled wedge in every strength: 1 px inside the rim on the solid chip too, as the d-pad's
        // arms are, so the paper goes round it (cut through the rim it left a bitten disc on dark wallpaper).
        else if (s.Shape == Shape.Stick) mark = MarkMask("press", 40);
        g.Mark.texture = mark;
        g.Mark.enabled = mark != null;
        // The solid chip (Hud): no part has an Outline. Its keyline is a ring of its own 1 px outside the shape, under the
        // fill: the fill's Outline lays 4 dark copies of the whole shape under the paper, and a chip at 40 % or in its owner's
        // fade shows them through it; a mark's would thicken the ink. Made with the first solid glyph (the sheets have none).
        // Pressed, a ring PressKeyline wide from the same edge shows instead (PaintGlyph): the press widens it outward.
        var line = Hud && keyline;
        if (line && g.Keyline == null)
        {
            g.Keyline = Raw(g.Rect, "keyline");
            g.Keyline.transform.SetAsFirstSibling();
            g.KeylinePressed = Raw(g.Rect, "keyline pressed");
            g.KeylinePressed.transform.SetAsFirstSibling();
        }
        if (g.Keyline != null) g.Keyline.enabled = g.KeylinePressed.enabled = line;
        if (line)
        {
            // PixelDensity: each ring's quad a whole number of px outside the fill's, so pixel snapping rounds the two alike
            // at every density; the ring stays its 1 or PressKeyline units, drawn inside that margin.
            var km = pixelDensity > 0f ? Mathf.Ceil(FrontRoomsHudStyle.KeylineDistance * density) / density : FrontRoomsHudStyle.KeylineDistance;
            g.Keyline.texture = KeylineMask(key, s.Shape, bw, bh, FrontRoomsHudStyle.KeylineDistance, km);
            var k = km * scale;
            g.Keyline.rectTransform.offsetMin = new Vector2(-k, inset - k);
            g.Keyline.rectTransform.offsetMax = new Vector2(k, k - inset);
            var kpm = pixelDensity > 0f ? Mathf.Ceil(PressKeyline * density) / density : PressKeyline;
            g.KeylinePressed.texture = KeylineMask(key, s.Shape, bw, bh, PressKeyline, kpm);
            var kp = kpm * scale;
            g.KeylinePressed.rectTransform.offsetMin = new Vector2(-kp, inset - kp);
            g.KeylinePressed.rectTransform.offsetMax = new Vector2(kp, kp - inset);
        }
        KeylineOf(g.Fill, !Hud);
        KeylineOf(g.Edge, !Hud);
        KeylineOf(g.Mark, !Hud);
        KeylineOf(g.Legend, !Hud);
        if (mark != null)
        {
            g.Mark.rectTransform.offsetMin = new Vector2(0f, inset);
            g.Mark.rectTransform.offsetMax = new Vector2(0f, -inset);
        }
        maskTpu = Super;
        maskTag = string.Empty;
    }

    // How far a stick's name hangs below the others', in the parent's units: StickDrop, a whole number of screen px and at least
    // one, so the name is as sharp as the names beside it at every density (a fraction would blur its foot and its cap line).
    float LegendDrop(GlyphView g)
    {
        var canvas = pixelDensity > 0f ? null : g.Legend.canvas;
        var density = pixelDensity > 0f ? pixelDensity : canvas != null ? Mathf.Max(.01f, canvas.scaleFactor) : 1f;
        return Mathf.Max(1f, Mathf.Round(StickDrop * scale * density)) / density;
    }

    void PaintGlyph(GlyphView g, bool pressed, float dim, bool reduced)
    {
        var drop = pressed && !reduced ? -1f * scale : 0f;
        // PixelDensity (the phone's key hints): the drop a whole number of px, at least 1, as the box (Dress); a fractional
        // drop let pixel snapping part the pressed fill from its ring by up to 1 px.
        if (pressed && !reduced && pixelDensity > 0f) drop = -Mathf.Max(1f, Mathf.Round(scale * pixelDensity)) / pixelDensity;
        var p = g.Rect.anchoredPosition;
        if (!Mathf.Approximately(p.y, drop)) g.Rect.anchoredPosition = new Vector2(p.x, drop);
        if (g.Ring != null) g.Ring.color = Alpha(paper, dim);
        if (Hud)
        {
            // Hud, the solid chip: one layer of paper (the accent pressed), its own edge, with every mark ink on it, pressed
            // or not, the d-pad's arms in use too (on the sheets they vanish into a press). The edge stays clear: a second
            // paper layer on the rim would light a ring round a chip at 40 % or in a fade.
            g.Fill.color = Alpha(pressed ? Accent : paper, dim);
            g.Edge.color = Alpha(paper, 0f);
            if (g.Keyline != null)
            {
                // Pressed, the 2 px ring in the 1 px ring's place, Reduce Motion or not: a press is never the colour alone.
                var ring = FrontRoomsHudStyle.KeylineAlpha * dim;
                g.Keyline.color = Alpha(FrontRoomsHudStyle.KeylineColor, pressed ? 0f : ring);
                g.KeylinePressed.color = Alpha(FrontRoomsHudStyle.KeylineColor, pressed ? ring : 0f);
            }
            g.Legend.color = Alpha(ink, dim);
            if (g.Mark.enabled) g.Mark.color = Alpha(ink, dim);
            return;
        }
        g.Fill.color = Alpha(paper, pressed ? dim : 0f);
        g.Edge.color = Alpha(paper, (pressed ? 1f : EdgeA) * dim);
        var legend = pressed ? Alpha(ink, 1f) : Alpha(paper, LegendA * dim);
        g.Legend.color = legend;
        if (g.Mark.enabled)
        {
            // The d-pad's arms in use are a fill of their own; pressed, the whole plus is paper and the arms vanish into it.
            var arms = g.Spec.Shape == Shape.Dpad;
            g.Mark.color = arms ? Alpha(paper, pressed ? 0f : ArmAlpha * dim) : legend;
        }
    }

    static Color Alpha(Color c, float a) => new Color(c.r, c.g, c.b, a);

    // The HUD's keyline (FrontRoomsHudStyle: one Outline tap at OutlineTapAlpha, 4 diagonal copies) round a graphic, or none.
    void KeylineOf(Graphic g, bool on = true)
    {
        if (g == null) return;
        var o = g.GetComponent<Outline>();
        if (!keyline || !on) { if (o != null) o.enabled = false; return; }
        if (o == null) o = g.gameObject.AddComponent<Outline>();
        o.enabled = true;
        var k = FrontRoomsHudStyle.KeylineColor;
        o.effectColor = new Color(k.r, k.g, k.b, FrontRoomsHudStyle.OutlineTapAlpha);
        o.effectDistance = new Vector2(FrontRoomsHudStyle.KeylineDistance * scale, -FrontRoomsHudStyle.KeylineDistance * scale);
        o.useGraphicAlpha = true;
    }

    // ---------------------------------------------------------------- the glyphs for a role and a device

    static readonly Key[] EnterKeys = { Key.Enter, Key.NumpadEnter };

    static List<GlyphSpec> Specs(Prompt p, bool pad, string restart)
    {
        var role = p.Role;
        var list = new List<GlyphSpec>(4);
        if (role == Role.Bound) { list.Add(BoundSpec(FrontRoomsInput.PathOf(pad ? p.PadBind : p.KeyBind))); return list; }
        if (role == Role.Paths) { PathSpecs(pad ? p.PadPaths : p.KeyPaths, list); return list; }
        if (!pad)
        {
            switch (role)
            {
                case Role.Confirm: list.Add(Keycap(FrontRoomsLanguage.T("ENTER"), EnterKeys)); break;
                case Role.Back: case Role.Menu: list.Add(Keycap(FrontRoomsLanguage.T("ESC"), Key.Escape)); break;
                case Role.Reset: list.Add(Keycap(FrontRoomsLanguage.T("BACKSPACE"), Key.Backspace)); break;
                case Role.Extra: list.Add(Keycap(FrontRoomsLanguage.T("SPACE"), Key.Space)); break;
                case Role.Defaults: list.Add(Keycap(FrontRoomsLanguage.T("DELETE"), Key.Delete)); break;
                case Role.Tabs: list.Add(Keycap("Q", Key.Q)); list.Add(Keycap("E", Key.E)); break;
                case Role.TabPrev: list.Add(Keycap("Q", Key.Q)); break;
                case Role.TabNext: list.Add(Keycap("E", Key.E)); break;
                case Role.Choose: list.Add(Arrow(0, Key.UpArrow)); list.Add(Arrow(1, Key.DownArrow)); break;
                case Role.Change: list.Add(Arrow(2, Key.LeftArrow)); list.Add(Arrow(3, Key.RightArrow)); break;
                case Role.ChooseAll:
                    list.Add(Arrow(0, Key.UpArrow)); list.Add(Arrow(1, Key.DownArrow));
                    list.Add(Arrow(2, Key.LeftArrow)); list.Add(Arrow(3, Key.RightArrow));
                    break;
                case Role.Restart: list.Add(KeyGlyph(restart)); break;
            }
            return list;
        }
        switch (role)
        {
            case Role.Confirm: list.Add(Face(FrontRoomsInput.ConfirmButton)); break;
            case Role.Back: list.Add(Face(FrontRoomsInput.BackButton)); break;
            case Role.Reset: list.Add(Face(FrontRoomsInput.ResetButton)); break;
            case Role.Extra: case Role.Defaults: list.Add(Face(FrontRoomsInput.ExtraButton)); break;
            case Role.Tabs:
                list.Add(new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.PadName(PadButton.LeftShoulder), Button = PadButton.LeftShoulder });
                list.Add(new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.PadName(PadButton.RightShoulder), Button = PadButton.RightShoulder });
                break;
            case Role.TabPrev: list.Add(new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.PadName(PadButton.LeftShoulder), Button = PadButton.LeftShoulder }); break;
            case Role.TabNext: list.Add(new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.PadName(PadButton.RightShoulder), Button = PadButton.RightShoulder }); break;
            case Role.Choose: list.Add(new GlyphSpec { Shape = Shape.Dpad, Mark = 1 }); break;
            case Role.Change: list.Add(new GlyphSpec { Shape = Shape.Dpad, Mark = 2 }); break;
            case Role.ChooseAll: list.Add(new GlyphSpec { Shape = Shape.Dpad, Mark = 3 }); break;
            case Role.Menu:
                list.Add(new GlyphSpec { Shape = FrontRoomsInput.NintendoPad && !FrontRoomsInput.PlayStationPad ? Shape.NintendoMenu : Shape.Menu, Button = PadButton.Menu });
                break;
        }
        return list;
    }

    // K6 (localization 12-11): the named keys read their rows (ENTER, ESC, BACKSPACE, SPACE, DELETE: KeyName's rows), so the
    // bar names them as the prompts and the settings do; the chip grows with its word.
    static GlyphSpec Keycap(string legend, params Key[] keys) => new GlyphSpec { Shape = Shape.Keycap, Legend = legend, Keys = keys };

    // An arrow key: the kit's keycap with its arrow drawn at the type's stroke (Plex Mono's ← → are 8 x 5 px of ink at 13 px,
    // captures 2026-11-03). 0 up, 1 down, 2 left, 3 right.
    static GlyphSpec Arrow(int dir, Key key) => new GlyphSpec { Shape = Shape.Keycap, Mark = 30 + dir, Keys = new[] { key } };

    // A bound key or mouse button: a keycap with its name, or its arrow drawn.
    static GlyphSpec KeyGlyph(string path)
    {
        var name = FrontRoomsInput.KeyName(path);
        var arrow = name != null && name.Length == 1 ? "↑↓←→".IndexOf(name[0]) : -1;
        return arrow >= 0 ? new GlyphSpec { Shape = Shape.Keycap, Mark = 30 + arrow, Path = path } : new GlyphSpec { Shape = Shape.Keycap, Legend = name, Path = path };
    }

    // A bound control's glyph: a key or a mouse button as a keycap with its name; a pad's face buttons, shoulders, triggers,
    // d-pad and MENU by their shapes; a stick pressed in as its cap with the press mark, named as the pad in hand prints it (LS;
    // L3 on PlayStation) and pressed by that stick's own button; anything else on a pad (VIEW, a stick) as a pill with its name.
    static GlyphSpec BoundSpec(string path)
    {
        var n = FrontRoomsInput.Normalise(path ?? string.Empty);
        const string pad = "<gamepad>/";
        if (!n.StartsWith(pad, System.StringComparison.Ordinal)) return KeyGlyph(path);
        switch (n.Substring(pad.Length))
        {
            case "buttonsouth": return Face(PadButton.South);
            case "buttoneast": return Face(PadButton.East);
            case "buttonwest": return Face(PadButton.West);
            case "buttonnorth": return Face(PadButton.North);
            case "leftshoulder": return new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.PadName(PadButton.LeftShoulder), Button = PadButton.LeftShoulder };
            case "rightshoulder": return new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.PadName(PadButton.RightShoulder), Button = PadButton.RightShoulder };
            case "lefttrigger": return new GlyphSpec { Shape = Shape.Trigger, Legend = FrontRoomsInput.PadName(PadButton.LeftTrigger), Button = PadButton.LeftTrigger };
            case "righttrigger": return new GlyphSpec { Shape = Shape.Trigger, Legend = FrontRoomsInput.PadName(PadButton.RightTrigger), Button = PadButton.RightTrigger };
            case "start": return new GlyphSpec { Shape = FrontRoomsInput.NintendoPad && !FrontRoomsInput.PlayStationPad ? Shape.NintendoMenu : Shape.Menu, Button = PadButton.Menu };
            // Pressed by its own arm alone: without Arms it read as the menus' d-pad does, and an action on the left or right arm lit up as
            // the player strafed.
            case "dpad/up": case "dpad/down": case "dpad/left": case "dpad/right": return new GlyphSpec { Shape = Shape.Dpad, Mark = ArmAxis(DpadArm(n)), Arms = DpadArm(n) };
            case "leftstickpress": case "rightstickpress": return new GlyphSpec { Shape = Shape.Stick, Legend = FrontRoomsInput.KeyName(path), Path = path, OnPad = true };
            default: return new GlyphSpec { Shape = Shape.Pill, Legend = FrontRoomsInput.KeyName(path), Path = path, OnPad = true };
        }
    }

    // The phone's key hints (Role.Paths, N30): a glyph a path, as a bound control's (BoundSpec); a path given twice drawn once;
    // the brackets by the character the keyboard prints there and PageUp and PageDown by short legends, so each fits a keycap;
    // d-pad arms in a row as one plus with those arms marked, pressed by those arms only (the phone's d-pad keys are the arms,
    // never the stick: FrontRoomsPhoneView.PadStep).
    static void PathSpecs(string[] paths, List<GlyphSpec> list)
    {
        if (paths == null) return;
        for (var i = 0; i < paths.Length; i++)
        {
            var path = paths[i];
            if (string.IsNullOrEmpty(path)) continue;
            var n = FrontRoomsInput.Normalise(path);
            var seen = false;
            for (var j = 0; j < i && !seen; j++) seen = !string.IsNullOrEmpty(paths[j]) && FrontRoomsInput.Normalise(paths[j]) == n;
            if (seen) continue;
            var arm = DpadArm(n);
            if (arm != 0)
            {
                var last = list.Count > 0 ? list[list.Count - 1] : null;
                if (last != null && last.Arms != 0) { last.Arms |= arm; last.Mark |= ArmAxis(arm); continue; }
                list.Add(new GlyphSpec { Shape = Shape.Dpad, Mark = ArmAxis(arm), Arms = arm });
                continue;
            }
            var spec = BoundSpec(path);
            var legend = PathLegend(path, n);
            if (legend != null && spec.Shape == Shape.Keycap && spec.Mark < 0) spec.Legend = legend;
            list.Add(spec);
        }
    }

    // A d-pad arm's bit (up 1, down 2, left 4, right 8), or 0.
    static int DpadArm(string n)
    {
        switch (n)
        {
            case "<gamepad>/dpad/up": return 1;
            case "<gamepad>/dpad/down": return 2;
            case "<gamepad>/dpad/left": return 4;
            case "<gamepad>/dpad/right": return 8;
            default: return 0;
        }
    }

    // The bar's d-pad mark for an arm: 1 the vertical arms, 2 the horizontal.
    static int ArmAxis(int arm) => arm <= 2 ? 1 : 2;

    // Short legends for keys KeyName spells out: the brackets as the keyboard in use prints them (a US board "[", a German one
    // "Ü", as KeyName does for letters), PageUp and PageDown as PG UP and PG DN.
    static string PathLegend(string path, string n)
    {
        if (n == "<keyboard>/pageup") return "PG UP";
        if (n == "<keyboard>/pagedown") return "PG DN";
        if (n != "<keyboard>/leftbracket" && n != "<keyboard>/rightbracket") return null;
        var key = InputSystem.FindControl(path) as KeyControl;
        var shown = key != null ? key.displayName : null;
        if (!string.IsNullOrEmpty(shown) && shown.Length == 1 && !char.IsWhiteSpace(shown[0])) return shown.ToUpperInvariant();
        return n == "<keyboard>/leftbracket" ? "[" : "]";
    }

    // A face button: its letter, or on a PlayStation pad its shape drawn (✕ south, ○ east, □ west, △ north).
    static GlyphSpec Face(PadButton button)
    {
        var s = new GlyphSpec { Shape = Shape.Face, Button = button };
        if (FrontRoomsInput.PlayStationPad)
            s.Mark = button == PadButton.South ? 0 : button == PadButton.East ? 1 : button == PadButton.West ? 2 : 3;
        else s.Legend = FrontRoomsInput.PadName(button);
        return s;
    }

    // ---------------------------------------------------------------- presses

    static bool Down(GlyphSpec s)
    {
        if (s == null) return false;
        if (s.Keys != null)
        {
            var kb = Keyboard.current;
            if (kb == null) return false;
            foreach (var k in s.Keys) if (kb[k].isPressed) return true;
            return false;
        }
        var pad = Gamepad.current;
        if (s.Path != null)
        {
            // A pad's own control is the pad's in hand, as the face buttons are: with two pads in, FindControl gives the first's.
            if (s.Control == null || !s.Control.device.added || (s.OnPad && s.Control.device != pad))
                s.Control = (!s.OnPad ? InputSystem.FindControl(s.Path) : pad != null ? InputControlPath.TryFindControl(pad, s.Path) : null) as ButtonControl;
            return s.Control != null && s.Control.isPressed;
        }
        if (pad == null) return false;
        if (s.Shape == Shape.Dpad)
        {
            // The phone's key hints (Role.Paths): the arms named, never the stick.
            if (s.Arms != 0)
                return ((s.Arms & 1) != 0 && pad.dpad.up.isPressed) || ((s.Arms & 2) != 0 && pad.dpad.down.isPressed)
                    || ((s.Arms & 4) != 0 && pad.dpad.left.isPressed) || ((s.Arms & 8) != 0 && pad.dpad.right.isPressed);
            // The d-pad, or the left stick past half a tilt along the arms in use (the menus take both).
            var stick = pad.leftStick.ReadValue();
            var vertical = (s.Mark & 1) != 0 && (pad.dpad.up.isPressed || pad.dpad.down.isPressed || Mathf.Abs(stick.y) > .5f);
            var horizontal = (s.Mark & 2) != 0 && (pad.dpad.left.isPressed || pad.dpad.right.isPressed || Mathf.Abs(stick.x) > .5f);
            return vertical || horizontal;
        }
        if (s.Button == null) return false;
        var button = FrontRoomsInput.PadControl(pad, s.Button.Value);
        return button != null && button.isPressed;
    }

    // ---------------------------------------------------------------- masks (made once per run of the game, as the key map's)

    const int Super = 4;
    // The texels a unit of the masks being drawn (Super; a PixelDensity bar under 1 px a unit, its own px a unit) and the name
    // suffix that keeps such masks apart: Dress sets them round its masks and puts Super back after.
    static float maskTpu = Super;
    static string maskTag = string.Empty;
    static readonly Dictionary<string, Texture2D> masks = new Dictionary<string, Texture2D>();

    // A shape's fill, or its 1 px inside keyline, w x h in px at scale 1, drawn at 4x (maskTpu) and anti-aliased from the
    // signed distance.
    static Texture2D ShapeMask(string key, Shape shape, float w, float h, bool edge)
    {
        var name = key + (edge ? " edge" : " fill") + maskTag;
        if (masks.TryGetValue(name, out var cached) && cached != null) return cached;
        var tex = Draw(name, w, h, p =>
        {
            var d = ShapeDistance(shape, p, w, h);
            var a = Mathf.Clamp01(.5f - d * maskTpu);
            if (edge) a -= Mathf.Clamp01(.5f - (d + 1f) * maskTpu);
            return a;
        });
        masks[name] = tex;
        return tex;
    }

    // The solid chip's keyline (Hud): a ring k px wide OUTSIDE the shape (the HUD's KeylineDistance; PressKeyline while
    // pressed), in a box margin larger on each side (k; a PixelDensity bar's whole px), so none of it lies under the fill.
    static Texture2D KeylineMask(string key, Shape shape, float w, float h, float k, float margin)
    {
        var name = key + " keyline " + k + (margin != k ? " in " + margin : string.Empty) + maskTag;
        if (masks.TryGetValue(name, out var cached) && cached != null) return cached;
        var tex = Draw(name, w + 2f * margin, h + 2f * margin, p =>
        {
            var d = ShapeDistance(shape, p - new Vector2(margin, margin), w, h);
            return Mathf.Clamp01(.5f - (d - k) * maskTpu) - Mathf.Clamp01(.5f - d * maskTpu);
        });
        masks[name] = tex;
        return tex;
    }

    static float ShapeDistance(Shape shape, Vector2 p, float w, float h)
    {
        switch (shape)
        {
            case Shape.Face:
            case Shape.NintendoMenu:
            case Shape.Stick:
                return (p - new Vector2(w * .5f, h * .5f)).magnitude - w * .5f;
            case Shape.Pill:
            case Shape.Menu:
                return RoundBox(p, w, h, h * .5f, h * .5f);
            case Shape.Trigger:
                return RoundBox(p, w, h, 10f, 3f);
            case Shape.Dpad:
            {
                // A plus of 8 px arms: the union of two boxes.
                var c = new Vector2(w * .5f, h * .5f);
                var q = p - c;
                var v = Box(q, new Vector2(4f, h * .5f));
                var hz = Box(q, new Vector2(w * .5f, 4f));
                return Mathf.Min(v, hz);
            }
            default:
                return Box(p - new Vector2(w * .5f, h * .5f), new Vector2(w * .5f, h * .5f));
        }
    }

    // The signed distance to a box of half size b about the origin.
    static float Box(Vector2 q, Vector2 b)
    {
        var dx = Mathf.Abs(q.x) - b.x;
        var dy = Mathf.Abs(q.y) - b.y;
        return new Vector2(Mathf.Max(dx, 0f), Mathf.Max(dy, 0f)).magnitude + Mathf.Min(Mathf.Max(dx, dy), 0f);
    }

    // A w x h box (y down from the top-left) with top corners of radius top and bottom corners of radius bottom.
    static float RoundBox(Vector2 p, float w, float h, float top, float bottom)
    {
        var r = p.y < h * .5f ? top : bottom;
        var c = new Vector2(w * .5f, h * .5f);
        var q = p - c;
        var b = new Vector2(w * .5f - r, h * .5f - r);
        return Box(q, b) - r;
    }

    // A mark in a 24 px band: 0-3 ✕ ○ □ △ (10 px, 1.1 px strokes; 4-7 the solid chip's, 2 px), 11-13 the d-pad's arms in
    // use (1 vertical, 2 horizontal, 3 all; 15-17 the solid chip's, 1 px inside the plus), 20 MENU's three lines (in the
    // 30 x 18 pill), 21 a Nintendo pad's + (in the disc; 22 the solid chip's, 2 px), 30-33 an arrow key's arrow (34-37 the
    // solid chip's, 2 px), 40 a stick's press mark, a filled wedge (the solid chip's too).
    static Texture2D MarkMask(string name, int kind)
    {
        name += maskTag;
        if (masks.TryGetValue(name, out var cached) && cached != null) return cached;
        var w = kind == 20 ? MenuW : Band;
        var h = kind == 20 ? PillH : Band;
        var c = new Vector2(w * .5f, h * .5f);
        var solid = (kind >= 4 && kind <= 7) || kind == 22 || (kind >= 34 && kind <= 37);
        var stroke = solid ? 1f : .55f; // half of a 1.1 px stroke, or of the solid chip's 2 px
        // The shape the solid kinds draw: ✕ ○ □ △, the +, an arrow.
        var shape = kind >= 4 && kind <= 7 ? kind - 4 : kind == 22 ? 21 : kind >= 34 && kind <= 37 ? kind - 4 : kind;
        var tex = Draw(name, w, h, p =>
        {
            float d;
            var q = p - c;
            switch (shape)
            {
                case 0: d = Mathf.Min(Segment(q, new Vector2(-4.25f, -4.25f), new Vector2(4.25f, 4.25f)), Segment(q, new Vector2(4.25f, -4.25f), new Vector2(-4.25f, 4.25f))) - stroke; break;
                case 1: d = Mathf.Abs(q.magnitude - 4.75f) - stroke; break;
                case 2: d = Mathf.Abs(Box(q, new Vector2(4f, 4f))) - stroke; break;
                case 3:
                {
                    var top = new Vector2(0f, -4.75f);
                    var left = new Vector2(-5f, 3.75f);
                    var right = new Vector2(5f, 3.75f);
                    d = Mathf.Min(Segment(q, top, right), Mathf.Min(Segment(q, right, left), Segment(q, left, top))) - stroke;
                    break;
                }
                case 20:
                    d = Mathf.Min(Segment(q, new Vector2(-5f, -3f), new Vector2(5f, -3f)), Mathf.Min(Segment(q, new Vector2(-5f, 0f), new Vector2(5f, 0f)), Segment(q, new Vector2(-5f, 3f), new Vector2(5f, 3f)))) - .5f;
                    break;
                case 21:
                    d = Mathf.Min(Segment(q, new Vector2(-4.5f, 0f), new Vector2(4.5f, 0f)), Segment(q, new Vector2(0f, -4.5f), new Vector2(0f, 4.5f))) - stroke;
                    break;
                case 30:
                case 31:
                case 32:
                case 33:
                {
                    // An arrow 9 px long with a 3.5 px head each side (y is down: up is -y).
                    var dir = shape == 30 ? new Vector2(0f, -1f) : shape == 31 ? new Vector2(0f, 1f) : shape == 32 ? new Vector2(-1f, 0f) : new Vector2(1f, 0f);
                    var side = new Vector2(-dir.y, dir.x);
                    var tip = dir * 4.5f;
                    d = Mathf.Min(Segment(q, -dir * 4.5f, tip), Mathf.Min(Segment(q, tip, tip - dir * 3.5f + side * 3.5f), Segment(q, tip, tip - dir * 3.5f - side * 3.5f))) - stroke;
                    break;
                }
                case 40:
                    // The stick pressed in: a wedge that points down into the cap, its sides at 45 degrees from a point PressTip
                    // over the middle, its top the keyline's inner edge, 1 px inside the rim: on the sheets it hangs from the
                    // ring and the two never lie over each other, and a pressed cap or the solid chip keeps its paper round it.
                    d = Mathf.Max((Mathf.Abs(q.x) + q.y + PressTip) * .70710678f, q.magnitude - (Band * .5f - 1f));
                    break;
                default:
                {
                    // The arms in use, inside the plus's keyline: up and down 8 x 8 above and below the centre square, left
                    // and right beside it. The solid chip's (15-17) end 1 px inside the plus, where its paper is their edge.
                    var arms = kind > 13 ? kind - 14 : kind - 10;
                    d = float.PositiveInfinity;
                    if ((arms & 1) != 0) d = Mathf.Min(d, Mathf.Min(Box(q - new Vector2(0f, -8f), new Vector2(4f, 4f)), Box(q - new Vector2(0f, 8f), new Vector2(4f, 4f))));
                    if ((arms & 2) != 0) d = Mathf.Min(d, Mathf.Min(Box(q - new Vector2(-8f, 0f), new Vector2(4f, 4f)), Box(q - new Vector2(8f, 0f), new Vector2(4f, 4f))));
                    if (kind > 13) d = Mathf.Max(d, ShapeDistance(Shape.Dpad, p, w, h) + 1f);
                    break;
                }
            }
            return Mathf.Clamp01(.5f - d * maskTpu);
        });
        masks[name] = tex;
        return tex;
    }

    static float Segment(Vector2 p, Vector2 a, Vector2 b)
    {
        var ab = b - a;
        var t = Mathf.Clamp01(Vector2.Dot(p - a, ab) / Vector2.Dot(ab, ab));
        return (p - (a + ab * t)).magnitude;
    }

    // A white mask w x h px at 4x (maskTpu); alpha from coverage(p), p in px with y down from the top-left. The texel centres
    // spread over exactly w x h, as the quad stretches the texture: where w x maskTpu is not whole (a PixelDensity bar) the
    // shape would otherwise shrink toward the top-left; at 4x and a whole w this is (i + .5) / 4, as before.
    static Texture2D Draw(string name, float w, float h, System.Func<Vector2, float> coverage)
    {
        var tw = Mathf.CeilToInt(w * maskTpu);
        var th = Mathf.CeilToInt(h * maskTpu);
        var tex = new Texture2D(tw, th, TextureFormat.RGBA32, false) { name = "prompt " + name, wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear, hideFlags = HideFlags.HideAndDontSave };
        var pixels = new Color32[tw * th];
        for (var j = 0; j < th; j++)
        for (var i = 0; i < tw; i++)
        {
            var p = new Vector2((i + .5f) * w / tw, (th - j - .5f) * h / th);
            pixels[j * tw + i] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(Mathf.Clamp01(coverage(p)) * 255f));
        }
        tex.SetPixels32(pixels);
        tex.Apply(false, true);
        return tex;
    }

    // The hold ring: 2 px, 3 px outside the glyph's shape, filled clockwise from the top.
    Image NewRing(GlyphView g)
    {
        var s = g.Spec;
        var w = g.W / scale + 6f;
        var h = (s.Shape == Shape.Pill || s.Shape == Shape.Menu ? PillH : Band) + 6f;
        var name = "ring " + s.Shape + " " + w + "x" + h;
        if (!masks.TryGetValue(name, out var tex) || tex == null)
        {
            var shape = s.Shape;
            tex = Draw(name, w, h, p =>
            {
                var d = ShapeDistance(shape, p, w, h);
                return Mathf.Clamp01(.5f - d * Super) - Mathf.Clamp01(.5f - (d + 2f) * Super);
            });
            masks[name] = tex;
        }
        var ring = new GameObject("hold ring", typeof(RectTransform)).AddComponent<Image>();
        ring.transform.SetParent(g.Rect, false);
        ring.raycastTarget = false;
        ring.sprite = Sprite.Create(tex, new Rect(0f, 0f, tex.width, tex.height), new Vector2(.5f, .5f), 100f, 0, SpriteMeshType.FullRect);
        ring.type = Image.Type.Filled;
        ring.fillMethod = Image.FillMethod.Radial360;
        ring.fillOrigin = (int)Image.Origin360.Top;
        ring.fillClockwise = true;
        var rt = ring.rectTransform;
        rt.anchorMin = rt.anchorMax = new Vector2(.5f, .5f);
        rt.pivot = new Vector2(.5f, .5f);
        rt.anchoredPosition = Vector2.zero;
        rt.sizeDelta = new Vector2(w * scale, h * scale);
        return ring;
    }
}
