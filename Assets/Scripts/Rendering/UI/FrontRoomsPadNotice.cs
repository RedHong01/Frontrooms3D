using System;
using UnityEngine;
using UnityEngine.UI;
using M = FrontRoomsPadNoticeMotion;
using G = FrontRoomsPadNoticeGlyph;

/// <summary>
/// The connected-pad card (A89 piece 2). Red 2026-12-06 13:16:07 in 系统设计's chat: "之前我有让你做过，如果玩家连接上了手柄，所有虚拟
/// 摇杆将会直接消失（也要做motion transition）并且提示玩家现在是用手柄在进行游戏。"; narrowed at 13:20:45 (系统设计's record, 2026-12-06b):
/// the touch controls keep hiding on the pad's first use, with a transition (piece 1, 交互设计, landed 13:24), and a MOTION ICON for a
/// connected pad (this). It is the 11-01 notice grown up (Red: "应该显示一个手柄以链接的状态"): today the flash line says "XBOX
/// CONTROLLER CONNECTED" for 2.5 s (FrontRooms3DGame.UpdateDeviceChange, FrontRoomsInput.ChangeLine and NoticeSeconds).
/// Agreed with 关卡设计 on 12-06 (handoff/map.md 0a; handoff/system.md): one card, the icon and the draft words beside it, in the
/// flash line's place, on connect only (a disconnect keeps the text line), the same card on the desktop (parity); this line ships
/// the card and its seam, 关卡设计 swaps the Flash call in UpdateDeviceChange for Show and keeps "never over a flash already up".
///
/// THE SEAM. <see cref="Show"/>(family, words, seconds) deals the card in and takes it away after <paramref name="seconds"/>;
/// <see cref="Showing"/> is true from that call until the card has gone; <see cref="Hide"/> lifts it early (from where it stands).
/// Nothing exists until the first Show: no object, no subscription, no texture (the card is inert until something calls it). The
/// words are the caller's, already in the player's language (ChangeLine goes through FrontRoomsLanguage.F / FamilyName's T, as the
/// HUD's other strings; they are drafts until 叙事设计 signs); a "\n" splits them into the key panel's two lines (Bayon, then Plex Mono).
///
/// THE LOOK, the key HUD's family (FrontRoomsKeyHud's key panel, so the two read as siblings): the brand yellow rule on the left
/// (#F4DF3B on screen, RULES 9; the panel's 4 x 48 rule), the glyph in the key glyph's 72 x 48 box (FrontRoomsPadNoticeGlyph: a
/// generic controller, paper with ink marks and the shared 1 unit keyline outside its silhouette, its family told by its button
/// grammar at most, no brand's logo), and the words at the panel's x 104 in the panel's faces and sizes (Bayon 20 / 17 in the HUD
/// paper, a second line Plex Mono 13 / 11 tracked 0.2) on the shared keyline (FrontRoomsHudStyle). No dark backing card (RULES 9;
/// Red 10-14 "我不希望有背后的这个黑色底"). Everything at rest sits on whole screen pixels and the glyph's masks are drawn at the
/// card's own pixel size, so it is crisp at rest. Handheld: the panel's scale 0.85 (pS) and its handheld sizes.
///
/// THE PLACE: the flash line's (it grows from that existing element, RULES 9: the card replaces the line, in its slot). Desktop: the
/// slot's column (the screen's centre) on the key panel's band, 118 to 166 px up at 1080p (the map's key panel "HUD / Key" at
/// bottom-left (72, 118), the rule above it), so the card and the key panel sit level. Handheld: the band's foot where the flash
/// line's last line sits, 8 pt above the bleed safe area's bottom (FrontRooms3DGame.ApplyMobileSafeAreaLayout's bottomHint), centred
/// in the safe area, giving way sideways to a cutout or a rounded corner (FrontRoomsHandheld.ClearRect, as the line does). Its own
/// overlay canvas, sorted just under the HUD's (SortingOrder -2): the HUD's own cards over it (the desktop pause and caught cards
/// live on the HUD canvas), the touch layer (490), the raised phone (50) and its key hints (-1) over it, as they are over the flash
/// line; only the world (and the close-up's surround, -50) under it.
///
/// THE MOTION: the every-screen rule (ESC 2, DESIGN.md section 11; FrontRoomsPadNoticeMotion): dealt in from the right as one card,
/// held, gone right in a 0.05 s flick, so it is off the screen when the flash line would have been (2.5 s after the call); a Show
/// while it leaves turns it back from where it stands; Reduce Motion (read when it is dealt) fades only. Keylines come in after the
/// paper (from 60 % alpha, FrontRoomsKeyHud.LabelKeylineFrom, O-42 (b)), so the fade never draws a dark ghost of the card.
///
/// WHEN IT GOES AT ONCE: the run pauses (FrontRooms3DGame.Paused), a close-up opens (FrontRooms3DGame.InspectingNow: the flash line
/// hides there and its notice would be stale after it), the player is caught (FrontRoomsMobileInteractionEvents' Caught, raised on
/// every platform), or the run is torn down (MapRunEnded); a scene load destroys it with the scene and the next Show builds it again.
/// All motion runs on unscaled time. Nothing allocates per frame; the masks are made once per family and size for the run.
/// Editor, macOS and Windows change only once the game calls Show (关卡设计's swap); no WebGL branch (a browser takes the desktop path).
/// </summary>
public sealed class FrontRoomsPadNotice : MonoBehaviour
{
    // ------------------------------------------------------------------ the seam

    /// <summary>
    /// Deals the card in for a pad of <paramref name="family"/> (its glyph's grammar) with <paramref name="words"/> beside it (one
    /// line, or two split by "\n"), and lifts it so it has gone <paramref name="seconds"/> after this call (the flash line's
    /// FrontRoomsInput.NoticeSeconds, 2.5 s). Called again while it shows, it takes the new family and words in place and holds
    /// <paramref name="seconds"/> from then; while it leaves, it turns back. Empty words or no time: nothing happens.
    /// </summary>
    public static void Show(FrontRoomsInput.PadFamily family, string words, float seconds)
    {
        if (seconds <= 0f || string.IsNullOrEmpty(words)) return;
#if UNITY_EDITOR
        // the Editor can switch the handheld preview (or a harness its forced device) between two calls: build for the device now
        if (instance != null && instance.handheld != FrontRoomsHandheld.Active) EditorReset();
#endif
        if (instance == null) Build();
        instance.Begin(family, words, seconds);
    }

    /// <summary>The card is on the screen or on its way (from a Show until it has gone): 关卡设计's "the card is up".</summary>
    public static bool Showing => instance != null && instance.live;

    /// <summary>Lifts the card now, right from where it stands (the leave), e.g. when a flash line takes the slot. Nothing if none.</summary>
    public static void Hide()
    {
        if (instance == null || !instance.live || instance.leaving) return;
        instance.Leave(SwitchClock());
    }

    // ------------------------------------------------------------------ the place, the sizes, the colours

    /// <summary>The card's overlay canvas sorts just under the HUD's (the map's "Minimal HUD", order 0) and the phone's key hints
    /// (FrontRoomsPhoneHints.SortingOrder, -1; two overlay canvases on one order draw in no promised order): see the class note.</summary>
    public const int SortingOrder = -2;
    /// <summary>Desktop: the band's foot in canvas units up from the bottom (the map's key panel at bottom-left (72, 118); 1080p px).</summary>
    public const float DesktopBandFoot = 118f;
    /// <summary>Handheld: the band's foot above the bleed safe area's bottom, in points (ApplyMobileSafeAreaLayout's bottomHint).</summary>
    public const float HandheldBandLift = 8f;
    /// <summary>Handheld: the key panel's scale (FrontRoomsKeyHud's pS).</summary>
    public const float HandheldScale = .85f;
    /// <summary>The key panel's grammar, design units: the rule's width, the glyph's x, the words' x (FrontRoomsKeyHud.Build and Slot).</summary>
    public const float RuleWidth = 4f, GlyphAt = 18f, WordsAt = 104f;
    /// <summary>Two lines: the key panel's baselines down from the band's top, design units (label 22, meta 41).</summary>
    public const float Line1Down = 22f, Line2Down = 41f;
    /// <summary>One line: its capitals are centred on the band; Bayon's cap height as a share of its size (measured, the Shot tool's CAP).</summary>
    public const float CapShare = .70f;

    static readonly Color Yellow = new Color(244f / 255f, 223f / 255f, 59f / 255f, 1f);   // the brand accent on screen (RULES 9), the key panel's rule
    const int UiLayer = 5;

    // ------------------------------------------------------------------ the editor clock and hooks (harness only)
#if UNITY_EDITOR
    /// <summary>Harness only: the clock (seconds) the card reads instead of Time.unscaledTime; a frame is then 1/60 s.</summary>
    public static Func<float> EditorClock;
    /// <summary>Harness only: -1 = the game's setting, 0 = off, 1 = on (read when the card is dealt).</summary>
    public static int EditorReduceMotion = -1;
    /// <summary>Harness only: the card's canvas (null before the first Show), so a capture can render it with its own camera.</summary>
    public static Canvas EditorCanvas => instance != null ? instance.canvas : null;
    /// <summary>Harness only: one frame of the card, as LateUpdate runs it (an Edit Mode capture has no player loop).</summary>
    public static void EditorStep() { if (instance != null) instance.Step(); }
    /// <summary>Harness only: the card and its subscriptions gone, so the next Show builds it again (another device, a clean run).</summary>
    public static void EditorReset()
    {
        if (instance == null) return;
        instance.Unsubscribe();
        var go = instance.gameObject;
        instance = null;
        if (Application.isPlaying) Destroy(go); else DestroyImmediate(go);
    }
#endif

    static float Now
    {
        get
        {
#if UNITY_EDITOR
            if (EditorClock != null) return EditorClock();
#endif
            return Time.unscaledTime;
        }
    }

    static float Delta
    {
        get
        {
#if UNITY_EDITOR
            if (EditorClock != null) return 1f / 60f;
#endif
            return Time.unscaledDeltaTime;
        }
    }

    // The switch clock: it starts a frame early (at most 1/60 s), so the frame that answers already draws its first step (SPEC 7.1).
    static float SwitchClock() => Now - Mathf.Min(Delta, 1f / 60f);

    /// <summary>Reduce Motion (the OS switch on touch, or CAMERA MOTION 0 %), read when the card is dealt, as the key HUD reads it.</summary>
    static bool ReduceMotion
    {
        get
        {
#if UNITY_EDITOR
            if (EditorReduceMotion >= 0) return EditorReduceMotion > 0;
#endif
            return FrontRoomsHandheld.ReduceMotion;
        }
    }

    // ------------------------------------------------------------------ state
    static FrontRoomsPadNotice instance;

    bool handheld, subscribed;
    Canvas canvas;
    CanvasGroup group;
    RectTransform card, rule, glyph;
    RawImage keylineImage, fillImage, marksImage;
    Text line1, line2;
    FrontRoomsUITextLayout line1Layout, line2Layout;
    Outline line1Keyline, line2Keyline;

    FrontRoomsInput.PadFamily family;
    string words1 = string.Empty, words2 = string.Empty;
    bool live, leaving, turning, reduced;
    float dealtAt, leaveAt, leftAt, turnedAt, x0, a0, x, a;
    float width;                                  // the card's width, canvas units (its deal distances are shares of it)
    float cardLeft, cardFoot;                     // the card's place at rest, canvas units from the canvas's bottom-left
    float laidScale = -1f; Vector2 laidPixels;    // the screen the layout was made for
    float keylineWeight = -1f;

    // ------------------------------------------------------------------ build (on the first Show)
    static void Build()
    {
        var go = new GameObject("Pad notice", typeof(RectTransform));
        go.layer = UiLayer;
        instance = go.AddComponent<FrontRoomsPadNotice>();
        instance.Init();
    }

    // Everything is made here, not in Awake, so an Edit Mode capture (no Awake there) builds the same card.
    void Init()
    {
        handheld = FrontRoomsHandheld.Active;
        canvas = gameObject.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = SortingOrder;
        canvas.pixelPerfect = false;   // the deal moves by fractions of a pixel; the rest pose is put on whole pixels instead
        group = gameObject.AddComponent<CanvasGroup>();
        group.alpha = 0f;
        group.blocksRaycasts = false;
        group.interactable = false;
        var bayon = Resources.Load<Font>("Fonts/Bayon-Regular");
        var plex = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        card = NewRect("Card", transform);
        var ruleImage = NewRect("Rule", card).gameObject.AddComponent<Image>();
        ruleImage.color = Yellow;
        ruleImage.raycastTarget = false;
        rule = ruleImage.rectTransform;
        glyph = NewRect("Glyph", card);
        // the keyline ring under the paper, the marks over it (the masks never overlap the ring: it lies outside the silhouette)
        keylineImage = Mask("Keyline", glyph);
        fillImage = Mask("Fill", glyph);
        marksImage = Mask("Marks", glyph);
        fillImage.color = FrontRoomsHudStyle.TextPaper;
        marksImage.color = FrontRoomsHudStyle.KeylineColor;   // the HUD chip's ink (FrontRoomsKeyHud.EnsureChip), opaque
        var pS = handheld ? HandheldScale : 1f;
        line1 = NewText("Words", card, bayon, handheld ? 17 : 20, 0f, out line1Layout);
        line2 = NewText("Words 2", card, plex, handheld ? 11 : 13, .2f * pS, out line2Layout);
        line1Keyline = AddKeyline(line1);
        line2Keyline = AddKeyline(line2);
        SetKeylines(0f);
        card.gameObject.SetActive(false);
        Subscribe();
        enabled = false;   // LateUpdate runs only while the card is live
    }

    static RectTransform NewRect(string name, Transform parent)
    {
        var go = new GameObject(name, typeof(RectTransform));
        go.layer = parent.gameObject.layer;
        var rt = (RectTransform)go.transform;
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = Vector2.zero;
        rt.pivot = Vector2.zero;
        rt.sizeDelta = Vector2.zero;
        rt.anchoredPosition = Vector2.zero;
        return rt;
    }

    static RawImage Mask(string name, RectTransform parent)
    {
        var image = NewRect(name, parent).gameObject.AddComponent<RawImage>();
        var rt = image.rectTransform;
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.offsetMin = rt.offsetMax = Vector2.zero;
        image.raycastTarget = false;
        return image;
    }

    // One line laid out as the key HUD lays its lines (FrontRoomsKeyHud.NewText): the line starts at its local x 0 and sits on its
    // local y 0 (FrontRoomsUITextLayout), then the language's face (FrontRoomsLanguage.Style: Bayon has Basic Latin only).
    static Text NewText(string name, RectTransform parent, Font font, int size, float tracking, out FrontRoomsUITextLayout layout)
    {
        var rt = NewRect(name, parent);
        rt.pivot = new Vector2(.5f, .5f);
        rt.sizeDelta = new Vector2(800f, 60f);
        var t = rt.gameObject.AddComponent<Text>();
        t.font = font;
        t.fontSize = size;
        t.color = FrontRoomsHudStyle.TextPaper;   // both lines the HUD's text paper; a second line is quieter by face and size only (T5)
        t.raycastTarget = false;
        t.supportRichText = false;
        t.alignment = TextAnchor.MiddleCenter;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.verticalOverflow = VerticalWrapMode.Overflow;
        layout = rt.gameObject.AddComponent<FrontRoomsUITextLayout>();   // before the Outline, so the keyline follows the moved glyphs
        layout.tracking = tracking;
        layout.centre = false;
        FrontRoomsLanguage.Style(t);
        return t;
    }

    // The shared text keyline (FrontRoomsHudStyle: 1 unit; Outline's four taps at OutlineTapAlpha), as the key panel's two lines.
    static Outline AddKeyline(Text t)
    {
        var o = t.gameObject.AddComponent<Outline>();
        o.effectColor = FrontRoomsHudStyle.KeylineColor;
        o.effectDistance = new Vector2(FrontRoomsHudStyle.KeylineDistance, -FrontRoomsHudStyle.KeylineDistance);
        o.useGraphicAlpha = true;
        return o;
    }

    void Subscribe()
    {
        if (subscribed) return;
        subscribed = true;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        FrontRoomsMobileInteractionEvents.Raised += OnInteraction;
    }

    void Unsubscribe()
    {
        if (!subscribed) return;
        subscribed = false;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        FrontRoomsMobileInteractionEvents.Raised -= OnInteraction;
    }

    void OnDestroy()
    {
        Unsubscribe();
        if (instance == this) instance = null;
    }

    void OnPaused(bool on) { if (on) Drop(); }

    void OnRunEnded() { Drop(); }

    void OnInteraction(FrontRoomsMobileInteractionEvents.Kind kind, bool state, float value)
    {
        if (kind == FrontRoomsMobileInteractionEvents.Kind.Caught) Drop();
    }

    // ------------------------------------------------------------------ show, leave, drop
    void Begin(FrontRoomsInput.PadFamily padFamily, string words, float seconds)
    {
        var start = SwitchClock();
        var cut = words.IndexOf('\n');
        var one = (cut < 0 ? words : words.Substring(0, cut)).Trim();
        var two = cut < 0 ? string.Empty : words.Substring(cut + 1).Trim();
        if (!live)
        {
            // a fresh deal: Reduce Motion is read now, for this card's whole life (in, a turn back, out)
            reduced = ReduceMotion;
            live = true;
            leaving = turning = false;
            dealtAt = start;
            leaveAt = start + M.LeaveAt(seconds, reduced);
        }
        else if (leaving)
        {
            // turned back from where it stands (DESIGN.md 4.1, mid-motion), and held for the new time from now
            leaving = false;
            turning = true;
            turnedAt = start;
            x0 = x;
            a0 = a;
            leaveAt = start + Mathf.Max(M.BackSeconds(reduced), M.LeaveAt(seconds, reduced));
        }
        else leaveAt = Mathf.Max(leaveAt, start + M.LeaveAt(seconds, reduced));   // still arriving or held: it stays, and holds on
        if (padFamily != family || one != words1 || two != words2 || laidScale < 0f)
        {
            family = padFamily;
            words1 = one;
            words2 = two;
            line1.text = words1;
            line2.text = words2;
            line2.enabled = words2.Length > 0;
            laidScale = -1f;   // laid out again on its next frame, in Step (the glyph and the words' width)
        }
        if (!card.gameObject.activeSelf) card.gameObject.SetActive(true);
        enabled = true;
    }

    void Leave(float at)
    {
        leaving = true;
        turning = false;
        leftAt = at;
        x0 = x;
        a0 = a;
    }

    // Gone at once, no motion (a pause, a close-up, a catch, the run's end), or at the end of its leave.
    void Drop()
    {
        live = leaving = turning = false;
        x = a = 0f;
        if (group != null) group.alpha = 0f;
        if (card != null && card.gameObject.activeSelf) card.gameObject.SetActive(false);
        enabled = false;
    }

    // ------------------------------------------------------------------ per frame
    void LateUpdate() { Step(); }

    void Step()
    {
        if (!live) { if (enabled) enabled = false; return; }
        // the flash line is not drawn in a close-up (FrontRooms3DGame.UpdateHud: play only), and a notice after it would be stale
        if (FrontRooms3DGame.InspectingNow) { Drop(); return; }
        // the canvas's pixels (the screen for this overlay canvas; a capture camera's target in a harness), the screen itself while a
        // canvas made this frame has none yet
        var px = canvas.pixelRect.size;
        if (px.x < 2f || px.y < 2f) px = handheld ? FrontRoomsHandheld.ScreenPixels : new Vector2(Screen.width, Screen.height);
        if (laidScale < 0f || px != laidPixels || (handheld && !Mathf.Approximately(FrontRoomsHandheld.PointScale, laidScale))) Layout(px);
        var now = Now;
        // the hold's end is a time, not a frame: the leave starts at leaveAt whatever the frame rate, and catches up from there
        if (!leaving && !turning && now >= leaveAt) Leave(leaveAt);
        float nx, na;
        if (leaving)
        {
            // gone once its leave is over (a tenth of a millisecond early: the clock's float rounding must not keep an invisible
            // card "showing" for one more frame past the flash line's 2.5 s)
            var u = now - leftAt;
            if (u >= M.OutSeconds(reduced) - 1e-4f) { Drop(); return; }
            M.Out(u, width, reduced, x0, a0, out nx, out na);
        }
        else if (turning)
        {
            var u = now - turnedAt;
            M.Back(u, reduced, x0, a0, out nx, out na);
            if (u >= M.BackSeconds(reduced))
            {
                turning = false;
                dealtAt = now - 60f;   // at rest from here (the deal's own curve is long over)
                nx = 0f;
                na = 1f;
            }
            if (!turning && now >= leaveAt) Leave(leaveAt);
        }
        else M.In(now - dealtAt, width, reduced, out nx, out na);
        Apply(nx, na);
    }

    void Apply(float nx, float na)
    {
        x = nx;
        a = na;
        group.alpha = na;
        card.anchoredPosition = new Vector2(cardLeft + nx, cardFoot);
        SetKeylines(Mathf.Clamp01((na - FrontRoomsKeyHud.LabelKeylineFrom) / (1f - FrontRoomsKeyHud.LabelKeylineFrom)));
    }

    // O-42 (b) for the whole card: the keylines come in from LabelKeylineFrom of the card's alpha up (none below it), written only
    // when their weight changes (an Outline's colour rebuilds the line's mesh).
    void SetKeylines(float w)
    {
        if (Mathf.Abs(w - keylineWeight) < .002f && (w > 0f || keylineWeight == 0f) && (w < 1f || keylineWeight == 1f)) return;
        keylineWeight = w;
        var ink = FrontRoomsHudStyle.KeylineColor;
        keylineImage.color = new Color(ink.r, ink.g, ink.b, FrontRoomsHudStyle.KeylineAlpha * w);
        var tap = new Color(ink.r, ink.g, ink.b, FrontRoomsHudStyle.OutlineTapAlpha * w);
        line1Keyline.effectColor = tap;
        line2Keyline.effectColor = tap;
    }

    // ------------------------------------------------------------------ layout (on a Show and when the screen changes)
    void Layout(Vector2 px)
    {
        px = new Vector2(Mathf.Max(1f, px.x), Mathf.Max(1f, px.y));
        // the HUD's canvas units: desktop as its CanvasScaler (ScaleWithScreenSize 1920 x 1080, match 0.5), handheld one point a unit
        // (ConstantPixelSize at the point scale, as ApplyMobileSafeAreaLayout sets the HUD)
        var scale = handheld ? Mathf.Max(.01f, FrontRoomsHandheld.PointScale) : Mathf.Sqrt(px.x / 1920f * (px.y / 1080f));
        canvas.scaleFactor = scale;
        laidScale = scale;
        laidPixels = px;
        var pS = handheld ? HandheldScale : 1f;
        // every part a whole number of screen pixels from the card's corner, so at rest nothing is resampled
        var bandPx = Mathf.Max(6, Mathf.RoundToInt(G.Height * pS * scale));
        var glyphPx = Mathf.Max(8, Mathf.RoundToInt(G.Width * pS * scale));
        var rulePx = Mathf.Max(1, Mathf.RoundToInt(RuleWidth * pS * scale));
        var glyphAtPx = Mathf.RoundToInt(GlyphAt * pS * scale);
        var wordsAtPx = Mathf.RoundToInt(WordsAt * pS * scale);
        var band = bandPx / scale;
        rule.sizeDelta = new Vector2(rulePx / scale, band);
        rule.anchoredPosition = Vector2.zero;
        glyph.sizeDelta = new Vector2(glyphPx / scale, band);
        glyph.anchoredPosition = new Vector2(glyphAtPx / scale, 0f);
        var masks = G.For(family, glyphPx, bandPx);
        keylineImage.texture = masks.Keyline;
        fillImage.texture = masks.Fill;
        marksImage.texture = masks.Marks;
        // the words: one line with its capitals centred on the band; two on the key panel's baselines
        var wordsX = wordsAtPx / scale;
        float base1, base2 = 0f;
        if (words2.Length > 0)
        {
            base1 = Mathf.Round((G.Height - Line1Down) * pS * scale) / scale;
            base2 = Mathf.Round((G.Height - Line2Down) * pS * scale) / scale;
        }
        else base1 = Mathf.Round(bandPx * .5f - CapShare * .5f * line1.fontSize * scale) / scale;
        line1.rectTransform.anchoredPosition = new Vector2(wordsX, base1);
        line2.rectTransform.anchoredPosition = new Vector2(wordsX, base2);
        var w1 = line1.preferredWidth + line1Layout.tracking * words1.Length;
        var w2 = words2.Length > 0 ? line2.preferredWidth + line2Layout.tracking * words2.Length : 0f;
        width = wordsX + Mathf.Max(w1, w2);
        card.sizeDelta = new Vector2(width, band);
        // the place: centred on the flash line's column, on its band (see the class note)
        var frame = px / scale;
        float left, foot;
        if (handheld)
        {
            var area = FrontRoomsHandheld.BleedSafeAreaPixels;
            if (area.width <= 0f || area.height <= 0f) area = new Rect(0f, 0f, px.x, px.y);
            var centre = Mathf.Clamp(frame.x * .5f, area.xMin / scale, area.xMax / scale);
            foot = area.yMin / scale + HandheldBandLift;
            left = FrontRoomsHandheld.ClearRect(new Rect(centre - width * .5f, foot, width, band)).x;
        }
        else
        {
            left = frame.x * .5f - width * .5f;
            foot = DesktopBandFoot;
        }
        cardLeft = Mathf.Round(left * scale) / scale;
        cardFoot = Mathf.Round(foot * scale) / scale;
        card.anchoredPosition = new Vector2(cardLeft + x, cardFoot);
    }
}
