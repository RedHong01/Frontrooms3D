using System;
using System.Collections.Generic;
using System.Globalization;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.UI;
using Ease = FrontRoomsTouchMotion.Ease;

/// <summary>
/// The words of one catch: beside the set (A), under it (B), on its glass (C), and the click on TRY AGAIN. The strings are the touch
/// caught card's, all through FrontRoomsLanguage; places, sizes and strengths are the approved films' (caughtTva_11, b_4, c_4).
/// A and B stand on an overlay canvas laid by the HUD's own rules (its scale, its content frame). C's stand on a texture that the
/// stage's glass mixes into its picture. Each row is a card (Red 2026-12-20: "更阶梯性一些"): they come down a staircase, one after
/// another from the right, and leave with the game's own lift. How a row is set and broken: FrontRoomsCaughtTvWords.Type.cs.
/// </summary>
internal sealed partial class FrontRoomsCaughtTvWords
{
    // The staircase, seconds and units: each card starts a step after the one above it, slides in and is whole before it lands.
    const float DealAt = .04f, DealStep = .13f, DealStepLeast = .09f, DealSpread = 1.9f, DealFrom = 28f, DealX = .34f, DealSeen = .24f;
    // The hairline answers its card as that lands: a short rise of its strength.
    const float RuleA = .07f, TickAt = .18f, TickS = .36f, TickA = .30f;
    // Reduce Motion: one hand-over, every card at once.
    const float StillAt = .6f, StillS = .10f;
    // The lift: FrontRooms3DGame's own (CardOut and its steps), so our last card is gone on the frame its last one is.
    const float OutS = .05f, OutStep = .008f, OutSpread = .04f, OutShare = 18f / 1026f, OutStillS = .06f;
    const float AtRest = 1e6f;      // long after the last card landed
    const float SheetW = 1920f, SheetH = 1080f;

    // One set's type as its film has it at 1920 x 1080: sizes, baselines (y down), and strengths as its sheet blends them: a canvas in
    // linear light (A, B), the glass's shader by eye (C).
    sealed class Look
    {
        public bool Centred;                    // the rows stand round a middle, else on a left edge
        public float At;                        // that middle or edge, of the content frame's width
        public int Title, Subtitle, Number, Label, Word;
        public float TitleY, SubtitleY, NumberY, LabelY, WordY;
        public float TitleA, SubtitleA, NumberA, LabelA, LogA;
        public int InRow;                       // numbers in a row
        public float Pitch, RowPitch;           // from one to the next, and from row to row
    }

    static readonly Look Beside = new Look
    {
        At = .6296f, Title = 118, TitleY = 304f, TitleA = .93f, Subtitle = 30, SubtitleY = 364f, SubtitleA = .52f,
        Number = 46, NumberY = 451f, NumberA = .89f, Label = 21, LabelY = 493f, LabelA = .41f, InRow = 2, Pitch = 268f, RowPitch = 104f,
        LogA = .41f, Word = 34
    };

    static readonly Look Under = new Look
    {
        Centred = true, At = .472f, Title = 105, TitleY = 829f, TitleA = .93f, Subtitle = 30, SubtitleY = 881f, SubtitleA = .59f,
        Number = 41, NumberY = 943f, NumberA = .89f, Label = 22, LabelY = 984f, LabelA = .52f, InRow = 4, Pitch = 250f,
        Word = 34, WordY = 1026f
    };

    static readonly Look OnItsGlass = new Look
    {
        Centred = true, At = .5f, Title = 230, TitleY = 334f, TitleA = 1f, Subtitle = 54, SubtitleY = 450f, SubtitleA = .80f,
        Number = 64, NumberY = 564f, NumberA = .95f, Label = 30, LabelY = 623f, LabelA = .75f, InRow = 4, Pitch = 300f,
        LogA = .85f, Word = 60, WordY = 912f
    };

    sealed class Card
    {
        public RectTransform Rect;
        public CanvasGroup Group;
        public float X, Seen;       // as it stands: units right of its place, what the eye sees of it
        public float X0, Seen0;     // where the lift took it
    }

    readonly FrontRoomsCaughtTvPlan plan;
    readonly FrontRoomsTouchCaught stats;
    readonly bool still, glass;
    readonly Look look;
    readonly Font bayon, serif, mono;
    readonly List<string> labels = new List<string>(), values = new List<string>();   // the alarm log, a label and a value a line
    readonly GameObject root;
    readonly Canvas screen;         // over the picture: the words of A and B, and TRY AGAIN's click in every set
    readonly Image hit;
    readonly Canvas sheet;          // where the words stand: the screen's canvas, C: the texture's
    readonly Camera eye;            // C: draws its sheet, by hand
    readonly FrontRoomsPromptBar.Prompt[] prompt = new FrontRoomsPromptBar.Prompt[1];
    readonly List<Card> cards = new List<Card>();
    RenderTexture texture;          // C

    // The page for this frame (Lay).
    Vector2Int frame;
    float k = 1f;                   // pixels a unit on the sheet
    RectTransform page;
    Image rule;                     // A's hairline
    int ruleCard;
    FrontRoomsPromptBar bar;
    Text word;
    float barWidth, wordX, wordWidth, wordBaseline, outX;
    Rect line;                      // the cap and TRY AGAIN, in units from the page's top left, y down

    bool started, rest, lifted, stale;
    float liftAt;

    // ---------------------------------------------------------------- the contract

    /// <summary>Lays the words out, unseen. stats = game.CaughtStats, read once by the caller; frame = the frame in pixels; still = Reduce
    /// Motion. Null, with one warning, when a face or the texture is missing.</summary>
    internal static FrontRoomsCaughtTvWords Build(Transform parent, FrontRoomsCaughtTvPlan plan, FrontRoomsTouchCaught stats, Vector2Int frame, bool still)
    {
        var words = new FrontRoomsCaughtTvWords(parent, plan, stats, frame, still);
        if (words.bayon != null && words.serif != null && words.mono != null && words.Lay(frame)) return words;
        Debug.LogWarning("[caught tv] no words: a face of Resources/Fonts or the glass's texture is missing: today's card stays");
        words.Dispose();
        return null;
    }

    /// <summary>C: the words' texture (its alpha is the ink; one object for the whole catch). Null for A and B.</summary>
    internal Texture OnGlass => texture;

    /// <summary>C: the stage's FromGlass, so the click area follows the glass.</summary>
    internal Func<Vector2, Vector2> FromGlass;

    /// <summary>TRY AGAIN was clicked (left button). The caller sends the game its RESTART press.</summary>
    internal event Action Clicked;

    /// <summary>The first card has begun to show.</summary>
    internal bool Started => started;

    /// <summary>Every LateUpdate while the catch lasts: the staircase, the hairline's tick, the key cap's state, C's texture.</summary>
    internal void Tick(float since)
    {
        TickCap();
        if (lifted) Leave();
        else Deal(rest ? AtRest : since - (still ? StillAt : plan.WordsAt));
        PlaceHit();
        if (glass && (stale || !texture.IsCreated())) Draw();
    }

    /// <summary>TRY AGAIN was pressed: the cards leave with the game's own lift; before they came: nothing.</summary>
    internal void Lift()
    {
        if (lifted) return;
        lifted = true;
        // The game's clock, and its first step on the frame of the press (LiftDesktopCard).
        liftAt = FrontRoomsTouchMotion.Now - Mathf.Min(FrontRoomsTouchMotion.Delta, 1f / 60f);
        foreach (var c in cards)
        {
            c.X0 = c.X;
            c.Seen0 = c.Seen;
        }
        Leave();
        PlaceHit();
    }

    /// <summary>The way back (Red 12-20: "the whole thing in reverse"): r seconds after TRY AGAIN, the cards leave as they came, the last one first.</summary>
    internal void Undeal(float r)
    {
        const float step = .028f, slide = .17f;
        if (!lifted)
        {
            lifted = true;
            foreach (var c in cards)
            {
                c.X0 = c.X;
                c.Seen0 = c.Seen;
            }
            PlaceHit();
        }
        for (var i = 0; i < cards.Count; i++)
        {
            var u = Mathf.Clamp01((r - (cards.Count - 1 - i) * step) / slide);
            Show(cards[i], cards[i].X0 + DealFrom * u * u * u, cards[i].Seen0 * (1f - u * u));
        }
    }

    /// <summary>The window changed: the same words for the new shape, at once and at rest if they had come.</summary>
    internal void Resize(Vector2Int frame)
    {
        rest = started;
        Lay(frame);
    }

    internal void Dispose()
    {
        Clicked = null;
        if (eye != null) eye.targetTexture = null;
        if (root != null) Drop(root);
        if (texture != null)
        {
            texture.Release();
            Destroy(texture);
            texture = null;
        }
        ((IDisposable)probe).Dispose();
    }

    // ---------------------------------------------------------------- the canvases

    FrontRoomsCaughtTvWords(Transform parent, FrontRoomsCaughtTvPlan plan, FrontRoomsTouchCaught stats, Vector2Int frame, bool still)
    {
        this.plan = plan;
        this.stats = stats;
        this.still = still;
        glass = plan.Set == FrontRoomsCaughtTvSet.Office;
        look = glass ? OnItsGlass : plan.Set == FrontRoomsCaughtTvSet.Station ? Under : Beside;
        bayon = Resources.Load<Font>("Fonts/Bayon-Regular");
        serif = Resources.Load<Font>("Fonts/SourceSerif4-Variable");
        mono = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        ReadLog(stats.Alarm);

        root = new GameObject("Caught TV words");
        root.transform.SetParent(parent, false);
        // Not pixelPerfect as the HUD is: the cards glide between pixels, and Snap rests them on whole ones.
        screen = NewCanvas("screen");
        screen.renderMode = RenderMode.ScreenSpaceOverlay;
        screen.sortingOrder = FrontRoomsCaughtTv.WordsOrder;
        screen.gameObject.AddComponent<GraphicRaycaster>();
        sheet = screen;
        if (glass)
        {
            var rows = RowsFor(frame);
            texture = new RenderTexture(rows * 16 / 9, rows, 24, RenderTextureFormat.ARGB32)
            {
                name = "Caught TV words", useMipMap = true, autoGenerateMips = false, filterMode = FilterMode.Trilinear, wrapMode = TextureWrapMode.Clamp
            };
            eye = NewEye();
            sheet = NewCanvas("sheet");
            sheet.gameObject.layer = FrontRoomsCaughtTv.Layer;
            sheet.renderMode = RenderMode.ScreenSpaceCamera;
            sheet.worldCamera = eye;
            sheet.planeDistance = 1f;
        }

        hit = Block(screen.transform, "try again hit", 0f);
        hit.raycastTarget = true;
        // A culled (fully transparent) mesh gets no depth, and GraphicRaycaster skips a graphic with none.
        hit.canvasRenderer.cullTransparentMesh = false;
        var click = new EventTrigger.Entry { eventID = EventTriggerType.PointerClick };
        click.callback.AddListener(e => { if (((PointerEventData)e).button == PointerEventData.InputButton.Left) Clicked?.Invoke(); });
        hit.gameObject.AddComponent<EventTrigger>().triggers.Add(click);
        hit.gameObject.SetActive(false);
    }

    Canvas NewCanvas(string name)
    {
        var go = new GameObject(name);
        go.transform.SetParent(root.transform, false);
        return go.AddComponent<Canvas>();
    }

    // C's camera: off (it draws when asked), far under the map and the stage, and it sees this layer only.
    Camera NewEye()
    {
        var go = new GameObject("eye") { layer = FrontRoomsCaughtTv.Layer };
        go.transform.SetParent(root.transform, false);
        go.transform.SetPositionAndRotation(new Vector3(0f, -5000f, 0f), Quaternion.identity);
        var c = go.AddComponent<Camera>();
        c.enabled = false;
        c.orthographic = true;
        c.nearClipPlane = .1f;
        c.farClipPlane = 10f;
        c.clearFlags = CameraClearFlags.SolidColor;
        c.backgroundColor = Color.clear;
        c.cullingMask = 1 << FrontRoomsCaughtTv.Layer;
        c.allowHDR = false;
        c.allowMSAA = false;
        c.targetTexture = texture;
        var data = go.AddComponent<UniversalAdditionalCameraData>();
        data.renderPostProcessing = false;
        data.renderShadows = false;
        data.requiresColorOption = CameraOverrideOption.Off;
        data.requiresDepthOption = CameraOverrideOption.Off;
        // The renderer without features where the tier's asset has one (the water mirror's): a full-screen pass would write over the ink.
        var urp = GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;
        for (var i = 0; urp != null && i < urp.rendererDataList.Length; i++)
        {
            var renderer = urp.rendererDataList[i];
            if (renderer == null || renderer.rendererFeatures.Count > 0) continue;
            data.SetRenderer(i);
            break;
        }
        return c;
    }

    // C: 1080 rows do up to 1440 lines of screen (the glass is at most .72 of them high), half as many again above.
    static int RowsFor(Vector2Int frame) => frame.y > 1440 ? 1620 : 1080;

    bool FitTexture()
    {
        var rows = RowsFor(frame);
        if (texture.height != rows)
        {
            texture.Release();
            texture.width = rows * 16 / 9;
            texture.height = rows;
        }
        return texture.IsCreated() || texture.Create();
    }

    // C: the sheet as it stands now, into the texture.
    void Draw()
    {
        stale = false;
        Canvas.ForceUpdateCanvases();
        // The tier's render scale holds for every game camera; the ink keeps the texture's own rows.
        var urp = GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;
        var scale = urp != null ? urp.renderScale : 1f;
        try
        {
            if (urp != null) urp.renderScale = 1f;
            eye.Render();
        }
        finally
        {
            if (urp != null) urp.renderScale = scale;
        }
        texture.GenerateMips();
    }

    void Stale() => stale = true;

    // ---------------------------------------------------------------- the page

    // Every card for this frame, unseen, or at rest when they had come. False when C has no texture.
    bool Lay(Vector2Int size)
    {
        frame = Vector2Int.Max(size, new Vector2Int(320, 180));   // a minimised window has no size
        // The HUD's scale (FrontRooms3DGame.UpdateHudMatch): by the height wider than 16:9, else by both sides alike.
        var wide = (long)frame.x * 9 > (long)frame.y * 16;
        screen.scaleFactor = wide ? frame.y / SheetH : Mathf.Sqrt(frame.x / SheetW * (frame.y / SheetH));
        if (glass)
        {
            if (!FitTexture()) return false;
            sheet.scaleFactor = texture.height / SheetH;
        }
        k = sheet.scaleFactor;
        if (page != null) Drop(page.gameObject);
        cards.Clear();
        rule = null;
        page = Node("page", sheet.transform);

        // Where the rows stand and how wide they may be. C's sheet is the same for every frame; A and B keep to the HUD's content frame,
        // their 1080 lines round the frame's middle, where the stage keeps its set.
        var x = look.At * SheetW;
        var width = look.InRow * look.Pitch;
        var top = 0f;
        if (!glass)
        {
            var f = FrontRooms3DGame.HudFramePixels(frame.x, frame.y);
            x = Snap((f.xMin + look.At * f.width) / k);
            if (!look.Centred) width = f.xMax / k - 70f - x;
            top = frame.y / k * .5f - SheetH * .5f;
        }
        outX = OutShare * width;

        var title = Write(NewCard("title"), "title", bayon, look.Title, look.TitleA, FrontRoomsLanguage.T("CAUGHT"));
        // Type this large shows its side bearing: on an edge it is the ink that stands there.
        Put(title, look.Centred ? x : x - Bearing(title), top + look.TitleY, look.Centred);
        var subtitle = Write(NewCard("subtitle"), "subtitle", bayon, look.Subtitle, look.SubtitleA, FrontRoomsLanguage.T("OCCUPANT ACCOUNTED FOR"));
        Put(subtitle, x, top + look.SubtitleY, look.Centred);
        RectTransform row = null;
        for (var i = 0; i < 4; i++)
        {
            var column = i % look.InRow;
            if (column == 0) row = NewCard("numbers " + i / look.InRow);
            var at = look.Centred ? x + (column - 1.5f) * look.Pitch : x + column * look.Pitch;
            var down = top + i / look.InRow * look.RowPitch;
            Put(Write(row, "number " + i, serif, look.Number, look.NumberA, Number(i)), at, down + look.NumberY, look.Centred);
            Put(Write(row, "label " + i, bayon, look.Label, look.LabelA, Label(i)), at, down + look.LabelY, look.Centred);
        }
        var middle = top + look.WordY;
        if (plan.Set == FrontRoomsCaughtTvSet.Cart) middle = Log(x, width, 20, Sentence(x, width, top), 64f, 31f) + 75f;
        else if (glass)
        {
            // Up to three rows as filmed. A RULE line makes more: the whole log then at A's size on the screen, and TRY AGAIN gives way.
            var few = MeasureLog(36, width, out _, out _) <= 3;
            var last = few ? Log(x, width, 36, 673f, 64f, 51.5f) : Log(x, width, 28, 673f, 59f, 40f);
            middle = Mathf.Max(middle, last + 60f);
        }
        TryAgain(x, middle);

        foreach (var c in cards) c.Group.alpha = 0f;
        if (rest && !lifted) Deal(AtRest);
        if (glass) Draw();
        return true;
    }

    // A: the hairline and "Caught in ...", one card. Returns the sentence's last baseline.
    float Sentence(float x, float width, float top)
    {
        var card = NewCard("sentence");
        ruleCard = cards.Count - 1;
        rule = Block(card, "hairline", RuleA);
        rule.rectTransform.anchoredPosition = new Vector2(x, -Snap(top + 634f));
        rule.rectTransform.sizeDelta = new Vector2(Snap(Mathf.Min(496f, width)), Mathf.Max(1f, Mathf.Round(k)) / k);
        var words = string.IsNullOrEmpty(stats.Where) ? string.Empty : FrontRoomsLanguage.F("Caught in {0}.", stats.Where);
        return Paragraph(card, "sentence", serif, 27, .69f, words, x, width, top + 686f, 36f);
    }

    // The colons a log label ends at: ASCII and full width (FrontRoomsCaughtCause's rule).
    static readonly char[] Colons = { ':', '：' };

    // The game leads its labels with spaces until the colons stand in one column. Here the labels stand on the left edge (Red 2026-12-20,
    // on the film's log: "left aligned"), so each line comes apart into its label and its value.
    void ReadLog(string[] lines)
    {
        if (lines == null) return;
        foreach (var given in lines)
        {
            if (string.IsNullOrWhiteSpace(given)) continue;
            var s = given.Trim();
            var at = s.IndexOfAny(Colons) + 1;
            labels.Add(s.Substring(0, at));
            values.Add(s.Substring(at).Trim());
        }
    }

    // The log at one size: where its values start (the widest label and one space), how wide the block is, and its rows in all.
    int MeasureLog(int size, float width, out float valueX, out float block)
    {
        var t = Write(page, "ruler", mono, size, 0f, string.Empty);
        var space = Pen(t, "H H");
        valueX = 0f;
        foreach (var s in labels) valueX = Mathf.Max(valueX, Width(t, s));
        valueX += space[2] - space[1];
        block = valueX;
        var count = 0;
        foreach (var s in values)
        {
            var rows = Rows(t, s, width - valueX);
            count += rows.Count;
            foreach (var r in rows) block = Mathf.Max(block, valueX + Width(t, r));
        }
        Drop(t.gameObject);
        return count;
    }

    // The alarm log, two left-aligned columns, a line a card whatever its rows, the first row `gap` under `above`; C's block stands round its
    // middle. Returns the last baseline (`above` when there is no log).
    float Log(float x, float width, int size, float above, float gap, float pitch)
    {
        if (labels.Count == 0) return above;
        MeasureLog(size, width, out var valueX, out var block);
        if (look.Centred) x -= block * .5f;
        var y = above + gap - pitch;
        for (var i = 0; i < labels.Count; i++)
        {
            y += pitch;
            var card = NewCard("log " + i);
            Put(Write(card, "log label " + i, mono, size, look.LogA, labels[i]), x, y, false);
            y = Paragraph(card, "log value " + i, mono, size, look.LogA, values[i], x + valueX, width - valueX, y, pitch);
        }
        return y;
    }

    // The last card: the game's own key cap (FrontRoomsPromptBar: the key as bound, or the pad's button) and the word, caps on its middle.
    void TryAgain(float x, float middle)
    {
        var card = NewCard("try again");
        // An even number of pixels high, so its lines stand on whole ones; 24 is the bar's own height.
        var cap = 2f * Mathf.Round(look.Word * .95f * k * .5f) / k;
        bar = FrontRoomsPromptBar.Create(card, mono, Paper(1f), new Color(.04f, .04f, .04f), cap / 24f);
        bar.Solid = true;
        bar.Root.anchorMin = bar.Root.anchorMax = new Vector2(0f, 1f);
        word = Write(card, "word", bayon, look.Word, 1f, FrontRoomsLanguage.T("TRY AGAIN"));
        Stand(word, out _, out var caps);
        wordX = x;
        wordWidth = word.preferredWidth;
        wordBaseline = Snap(middle) + caps * .5f;
        line = new Rect(0f, Snap(middle) - cap * .5f, 0f, cap);
        barWidth = -1f;
        TickCap();
        if (!glass) return;
        // Whatever the cap draws anew (a press, another device) asks for the texture again. Its parts come on layer 0.
        foreach (var t in bar.Root.GetComponentsInChildren<Transform>(true)) t.gameObject.layer = FrontRoomsCaughtTv.Layer;
        foreach (var g in bar.Root.GetComponentsInChildren<Graphic>(true)) g.RegisterDirtyVerticesCallback(Stale);
    }

    // The cap follows the device in hand and answers its button; it grows with its key's name, and the line is set again with it.
    void TickCap()
    {
        prompt[0] = new FrontRoomsPromptBar.Prompt(FrontRoomsInput.PadInUse ? FrontRoomsPromptBar.Role.Confirm : FrontRoomsPromptBar.Role.Restart, null);
        bar.Set(prompt);
        bar.Tick();
        if (bar.Width == barWidth) return;
        barWidth = bar.Width;
        var gap = look.Word * .38f;
        line.width = barWidth + gap + wordWidth;
        line.x = Snap(look.Centred ? wordX - line.width * .5f : wordX);
        bar.Root.anchoredPosition = new Vector2(line.x, -line.center.y);
        Put(word, line.x + barWidth + gap, wordBaseline, false);
        stale = true;
    }

    // TRY AGAIN's click: the line with half a cap of air round it, once it has come; in C where the glass shows it now.
    void PlaceHit()
    {
        var on = !lifted && cards[cards.Count - 1].Seen >= 1f && (!glass || FromGlass != null);
        if (hit.gameObject.activeSelf != on) hit.gameObject.SetActive(on);
        if (!on) return;
        var air = line.height * .5f;
        var r = Rect.MinMaxRect(line.xMin - air, line.yMin - air, line.xMax + air, line.yMax + air);
        if (glass)
        {
            var w = new Vector2(frame.x, frame.y) / screen.scaleFactor;
            var a = FromGlass(new Vector2(r.xMin / SheetW, 1f - r.yMin / SheetH));
            var b = FromGlass(new Vector2(r.xMax / SheetW, 1f - r.yMax / SheetH));
            r = Rect.MinMaxRect(Mathf.Min(a.x, b.x) * w.x, (1f - Mathf.Max(a.y, b.y)) * w.y, Mathf.Max(a.x, b.x) * w.x, (1f - Mathf.Min(a.y, b.y)) * w.y);
        }
        var at = new Vector2(r.x, -r.y);
        if (hit.rectTransform.anchoredPosition != at) hit.rectTransform.anchoredPosition = at;
        if (hit.rectTransform.sizeDelta != r.size) hit.rectTransform.sizeDelta = r.size;
    }

    // ---------------------------------------------------------------- the numbers

    string Number(int i)
    {
        switch (i)
        {
            case 0: return FrontRoomsLanguage.F("{0} s", stats.Seconds.ToString(CultureInfo.InvariantCulture));
            case 1: return stats.Zones.ToString(CultureInfo.InvariantCulture);
            case 2: return stats.Keys.ToString(CultureInfo.InvariantCulture);
            default: return stats.DoorsBroken.ToString(CultureInfo.InvariantCulture);
        }
    }

    static string Label(int i)
    {
        switch (i)
        {
            case 0: return FrontRoomsLanguage.T("SURVIVED");
            case 1: return FrontRoomsLanguage.T("ZONES CROSSED");
            case 2: return FrontRoomsLanguage.T("KEYS TAKEN");
            default: return FrontRoomsLanguage.T("DOORS IT BROKE");
        }
    }

    // ---------------------------------------------------------------- the motion

    // The staircase, t seconds after the words' start.
    void Deal(float t)
    {
        var step = Mathf.Clamp(DealSpread / (cards.Count - 1), DealStepLeast, DealStep);
        for (var i = 0; i < cards.Count; i++)
        {
            var u = still ? t : t - DealAt - i * step;
            Show(cards[i], still ? 0f : DealFrom * Mathf.Pow(1f - Mathf.Clamp01(u / DealX), 4f),
                FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u / (still ? StillS : DealSeen)));
            if (still || rule == null || i != ruleCard) continue;
            var d = u < TickAt ? 0f : 1f - Mathf.Clamp01((u - TickAt) / TickS);
            rule.color = Paper(1f - (1f - RuleA) * (1f - TickA * d * d));
        }
        started |= cards[0].Seen > 0f;
    }

    // The lift: to the right, where the cards came from, in the game's own wave from the first card to the last.
    void Leave()
    {
        var t = FrontRoomsTouchMotion.Now - liftAt;
        var wave = still ? 0f : Mathf.Min(OutSpread, OutStep * (1 + labels.Count));
        for (var i = 0; i < cards.Count; i++)
        {
            var c = cards[i];
            var u = Mathf.Clamp01((t - wave * i / (cards.Count - 1)) / (still ? OutStillS : OutS));
            // The game's (1 - u)^2.5 is a canvas's alpha; Show takes what is seen.
            Show(c, still ? c.X0 : c.X0 + outX * u, c.Seen0 * (still ? 1f - FrontRoomsTouchMotion.Evaluate(Ease.OutCubic, u) : Mathf.Pow(1f - u, 2.5f / 2.2f)));
        }
    }

    // What the eye reads, as this sheet blends it: the glass mixes its ink by eye, a canvas blends in linear light.
    void Show(Card c, float x, float seen)
    {
        if (x == c.X && seen == c.Seen) return;
        c.X = x;
        c.Seen = seen;
        c.Rect.anchoredPosition = new Vector2(x, 0f);
        c.Group.alpha = glass ? seen : Mathf.Pow(seen, 2.2f);
        stale = true;
    }
}
